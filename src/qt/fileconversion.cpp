#include "cloudstorage.h"
#include <QCheckBox>
#include <QMessageBox>
#include "mainwindow.h"
#include "crumbwriterprogress.h"
#include "documentformats.h"
#include "documentstore.h"
#include "manuscripteditor.h"
#include "manuscriptpath.h"
#include "manuscriptsession.h"
#include "savedestination.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSpinBox>

namespace {
using DocumentFormats::Format;
struct Choice { Format format; const char *label; const char *suffix; bool output; };
constexpr Choice plainText{Format::Text, "Plain text (*.txt)", "txt", true};
const Choice choices[] = {
    {Format::Docx, "Word document (*.docx)", "docx", true},
    {Format::Odt, "OpenDocument text (*.odt)", "odt", true},
    {Format::Pdf, "PDF document (*.pdf)", "pdf", true},
    {Format::Html, "HTML document (*.html *.htm)", "html", true},
    {Format::Markdown, "Markdown (*.md *.markdown)", "md", true},
    {Format::Rtf, "Rich Text Format (*.rtf)", "rtf", false},
    plainText,
    {Format::FixedText, "Fixed-width text (*.txt)", "txt", true},
    {Format::CrumbWriter, "Crumb Writer (*.txt)", "txt", false}
};

bool acceptsSuffix(const Choice &choice, const QString &suffix)
{
    return suffix == choice.suffix || (choice.format == Format::Html && suffix == "htm")
        || (choice.format == Format::Markdown && suffix == "markdown");
}

QString exportName(const Choice &choice, const QString &path, QString *message)
{
    const QString suffix = QFileInfo(path).suffix().toLower();
    if (acceptsSuffix(choice, suffix)) return path;
    const QString ending = QStringLiteral(".") + choice.suffix;
    for (const auto &other : choices) {
        if (!acceptsSuffix(other, suffix)) continue;
        *message = QObject::tr("The selected format uses %1. Use the suggested name or enter another name.").arg(ending);
        return path.chopped(suffix.size() + 1) + ending;
    }
    return path + ending;
}

const Choice *chooseFile(QWidget *owner, bool saving, QString *path, bool* inferFormat = nullptr,
                         const std::function<bool(const QString &)> &isOpen = {})
{
    SaveDestinationDialog picker(owner, saving ? QObject::tr("Export a copy") : QObject::tr("Import a document"));
    if (saving) picker.setOption(QFileDialog::DontUseNativeDialog);
    picker.setAcceptMode(saving ? QFileDialog::AcceptSave : QFileDialog::AcceptOpen);
    picker.setFileMode(saving ? QFileDialog::AnyFile : QFileDialog::ExistingFile);
    QStringList filters;
    if (!saving) filters << QObject::tr("Supported documents (*.docx *.odt *.pdf *.html *.htm *.md *.markdown *.rtf *.txt)");
    for (const auto &choice : choices) if (!saving || choice.output) filters << choice.label;
    if (!saving) filters << QObject::tr("All files (*)");
    picker.setNameFilters(filters);
    if (saving) {
        picker.checkName = [&](const QString &entered, QString *message) {
            for (const auto &entry : choices) {
                if (!entry.output || picker.selectedNameFilter() != entry.label) continue;
                const auto name = exportName(entry, entered, message);
                if (isOpen && isOpen(name))
                    *message = QObject::tr("%1 is open in Pretty Writer. Choose another filename.").arg(name);
                return name;
            }
            *message = QObject::tr("Select a format for the exported copy.");
            return entered;
        };
    }
    if (picker.exec() != QDialog::Accepted || picker.selectedFiles().isEmpty()) return nullptr;
    *path = picker.selectedFiles().first();
    for (const auto &choice : choices) if (picker.selectedNameFilter() == choice.label) return &choice;
    if (inferFormat) *inferFormat = true;
    const auto suffix = QFileInfo(*path).suffix().toLower();
    if (!suffix.isEmpty()) for (const auto &choice : choices) {
        // The shared .txt extension cannot select v1 interpretation.
        if (choice.format == Format::CrumbWriter) continue;
        if (acceptsSuffix(choice, suffix)) return &choice;
    }
    return &plainText;
}

enum class Conversion { Import, Open, Export };

bool textOptions(QWidget* parent, const QByteArray& bytes, Conversion mode,
    DocumentFormats::TextOptions& options, const DocumentFormats::TextInspection& inspection = {})
{
    const bool reading = mode != Conversion::Export;
    QDialog dialog(parent);
    dialog.setWindowTitle(mode == Conversion::Open ? QObject::tr("Open as text") : QObject::tr("Text conversion"));
    auto* form = new QFormLayout(&dialog);
    auto* encoding = new QComboBox(&dialog);
    encoding->setObjectName("textEncoding");
    encoding->setEditable(true);
    const auto hint = QObject::tr("Choose an encoding or type another name your system recognizes.");
    encoding->setToolTip(hint);
    encoding->setAccessibleDescription(hint);
    encoding->addItems({"UTF-8", "UTF-16", "UTF-16LE", "UTF-16BE", "UTF-32", "UTF-32LE", "UTF-32BE",
        "Windows-1252", "ISO-8859-1", "ISO-8859-15", "Windows-1250", "Windows-1251", "MacRoman",
        "CP437", "CP850", "Shift_JIS"});
    encoding->setCurrentText(inspection.encoding.isEmpty() ? options.encoding : inspection.encoding);
    form->addRow(QObject::tr("Encoding"), encoding);
    if (!inspection.encodingReason.isEmpty() || mode == Conversion::Open) {
        auto explanation = inspection.encodingReason;
        if (mode == Conversion::Open)
            explanation += QObject::tr(" Opening preserves the physical lines. Subsequent saves, including live saves after edits, write UTF-8.");
        auto* label = new QLabel(explanation.trimmed(), &dialog);
        label->setWordWrap(true);
        form->addRow(label);
    }
    auto* join = new QCheckBox(QObject::tr("Join lines of wrapped prose"), &dialog);
    join->setChecked(options.fixed);
    if (mode == Conversion::Import) form->addRow(join);
    else join->hide();
    auto* columns = new QSpinBox(&dialog);
    columns->setRange(1, 10000);
    columns->setValue(options.columns);
    if (mode == Conversion::Export && options.fixed) form->addRow(QObject::tr("Columns"), columns);
    else columns->hide();
    auto* preview = new QPlainTextEdit(&dialog);
    preview->setObjectName("textPreview");
    preview->setReadOnly(true);
    if (reading) form->addRow(QObject::tr("Preview"), preview);
    else preview->hide();
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    form->addRow(buttons);
    QString decoded, error;
    auto updatePreview = [&] {
        if (reading) {
            const QString sample = decoded.left(32768);
            preview->setPlainText(error.isEmpty()
                ? (mode == Conversion::Open ? sample : DocumentFormats::importText(sample, join->isChecked())).left(16384)
                : error);
        }
        buttons->button(QDialogButtonBox::Ok)->setEnabled(error.isEmpty() && !encoding->currentText().trimmed().isEmpty());
    };
    auto updateEncoding = [&] {
        if (reading)
            decoded = DocumentFormats::decode(bytes, encoding->currentText().trimmed(), &error);
        updatePreview();
    };
    QObject::connect(join, &QCheckBox::toggled, &dialog, updatePreview);
    QObject::connect(encoding, &QComboBox::currentTextChanged, &dialog, updateEncoding);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    updateEncoding();
    if (dialog.exec() != QDialog::Accepted)
        return false;
    options.encoding = encoding->currentText().trimmed();
    options.columns = columns->value();
    options.fixed = join->isChecked();
    return true;
}

void showConversionWarnings(QWidget *parent, const QString &title, const QString &summary, const QString &warnings)
{
    auto *details = new QMessageBox(QMessageBox::Warning, title, summary, QMessageBox::Close, parent);
    details->setTextFormat(Qt::PlainText);
    details->setDetailedText(warnings);
    details->setWindowModality(Qt::NonModal);
    details->setAttribute(Qt::WA_DeleteOnClose);
    details->show();
}
}

bool DocumentFormats::chooseDecoder(QWidget* parent, const QByteArray& bytes,
    const TextInspection& inspection, QString* encoding)
{
    TextOptions options;
    if (!textOptions(parent, bytes, Conversion::Open, options, inspection))
        return false;
    *encoding = options.encoding;
    return true;
}

void MainWindow::importDocument()
{
    QString source, error, pictureNotice;
    bool inferFormat = false;
    const auto* choice = chooseFile(this, false, &source, &inferFormat);
    if (!choice) return;
    const auto activity = showActivity(tr("Importing %1…").arg(QFileInfo(source).fileName()));
    if (choice->format == Format::CrumbWriter) {
        importCrumbWriter(source);
        return;
    }
    DocumentFormats::TextOptions options;
    QString text;
    auto format = choice->format;
    if (format == Format::Text || format == Format::FixedText) {
        QFile file(source);
        if (!file.open(QIODevice::ReadOnly)) { showNotice(file.errorString()); return; }
        const auto bytes = file.readAll();
        const auto inspection = DocumentFormats::inspectText(bytes);
        if (inferFormat && inspection.format != Format::Text) {
            text = DocumentFormats::importFile(source, inspection.format, options, &error, &pictureNotice);
        } else {
            options.fixed = format == Format::FixedText || inspection.wrapColumns > 0;
            if (!textOptions(this, bytes, Conversion::Import, options, inspection))
                return;
            text = DocumentFormats::importText(DocumentFormats::decode(bytes, options.encoding, &error), options.fixed);
        }
    } else {
        text = DocumentFormats::importFile(source, format, options, &error, &pictureNotice);
    }
    if (!error.isEmpty()) { showNotice(error); return; }
    newTab();
    editor()->loadText(PrettyTable::normalizeImportedCells(text, editor()->writingSpacing().tabWidth));
    active_->store_->markEdited();
    editor()->jumpTo(0);
    QString summary = tr("Imported %1 into a new manuscript.").arg(QFileInfo(source).fileName());
    if (!pictureNotice.isEmpty()) summary += u'\n' + pictureNotice;
    showNotice(summary);
}

void MainWindow::importCrumbWriter(const QString &path)
{
    const auto imported = CrumbWriterImport::prepare(this, path, editor()->writingSpacing().tabWidth);
    if (!imported) { showNotice(tr("Crumb Writer import canceled.")); return; }
    if (!imported->error.isEmpty()) { showNotice(imported->error); return; }

    const auto &companions = imported->companions;
    QString error;
    auto *previous = active_;
    newTab();
    if (!active_->setupCrumbImport(path, imported->text, companions.files, &error)) {
        removeSession(active_);
        selectSession(previous);
        showNotice(error);
        return;
    }

    QStringList summary{tr("Imported %1 as Pretty Text v2.").arg(QFileInfo(path).fileName())};
    if (!companions.imported.isEmpty())
        summary << tr("Companions imported: %1.").arg(companions.imported.join(tr(", ")));
    if (!companions.missing.isEmpty())
        summary << tr("Companions not found: %1.").arg(companions.missing.join(tr(", ")));
    const auto warnings = imported->warnings + companions.warnings;
    if (!warnings.isEmpty()) summary << warnings.first();
    showNotice(summary.join(u' '));
    if (warnings.size() > 1) {
        showConversionWarnings(this, tr("Crumb Writer import summary"),
            tr("%1 import warnings for %2. Choose Show Details to read them.").arg(warnings.size()).arg(QFileInfo(path).fileName()),
            warnings.join(u'\n'));
    }
}

void MainWindow::exportDocument()
{
    QString destination, error, notice;
    const auto where = Cloud::chooseDestination(prefs_, this, tr("Where do you want to export the copy?"), Cloud::isCloud(path()));
    if (where == Cloud::Destination::Cancel) return;
    const auto open = [](const QString &name) { return findOpen(name) != nullptr; };
    const Choice *choice = nullptr;
    if (where == Cloud::Destination::Drive) {
        QStringList formats;
        QList<const Choice *> choicesByIndex;
        for (const auto &entry : choices) if (entry.output) {
            formats << entry.label;
            choicesByIndex << &entry;
        }
        int index = 0;
        QString suggestion = path().isEmpty() ? tr("Manuscript") : QFileInfo(path()).fileName();
        if (suggestion.endsWith(".pretty.txt", Qt::CaseInsensitive)) suggestion.chop(11);
        destination = Cloud::chooseOutput(prefs_, this, suggestion, open, formats, &index,
            [&](int i, const QString &name, QString *message) { return exportName(*choicesByIndex.at(i), name, message); });
        if (destination.isEmpty()) return;
        choice = choicesByIndex.at(index);
    } else choice = chooseFile(this, true, &destination, nullptr, open);
    if (!choice) return;
    const auto releaseExport = qScopeGuard([&] {
        if (where == Cloud::Destination::Drive) Cloud::release(prefs_, destination);
    });
    if (findOpen(destination)) { showNotice(tr("Choose a destination separate from your open manuscripts.")); return; }
    DocumentFormats::TextOptions options;
    options.fixed = choice->format == Format::FixedText;
    if ((choice->format == Format::Text || options.fixed) && !textOptions(this, {}, Conversion::Export, options))
        return;
    const auto activity = showActivity(tr("Exporting %1…").arg(QFileInfo(destination).fileName()));
    editor()->finishTyping();
    if (!DocumentFormats::exportFile(destination, choice->format, options, editor(), &error, &notice)) {
        showNotice(error);
        return;
    }
    const bool cloud = where == Cloud::Destination::Drive;
    if (cloud) {
        cloudExport_ = destination;
        Cloud::published(prefs_, destination);
    }
    QString summary = cloud ? QString() : tr("Exported %1.").arg(destination);
    // A long list of missing pictures or passages could hide the editor.
    if (notice.contains(u'\n') || notice.size() > 240) {
        summary += u' ' + tr("Check the links and pictures in the copy.");
        showConversionWarnings(this, tr("Markdown export summary"),
            tr("Pretty Writer exported %1 with warnings. Choose Show Details to read them.")
                .arg(QFileInfo(destination).fileName()), notice);
    } else if (!notice.isEmpty()) {
        summary += u'\n' + notice;
    }
    showNotice(summary);
}

bool MainWindow::offerTextImport(const QString& path, bool& handled)
{
    handled = false;
    // A native manuscript can deliberately contain long runs of equally sized
    // table or code lines. Open it verbatim, without a prose-import heuristic.
    if (path.endsWith(QStringLiteral(".pretty.txt"), Qt::CaseInsensitive)) return true;

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return false;
    const auto bytes = file.readAll();
    const auto inspection = DocumentFormats::inspectText(bytes);
    if (inspection.format == Format::Text && inspection.encodingReason.isEmpty() && !inspection.wrapColumns)
        return true;
    QStringList why;
    if (inspection.format != Format::Text) {
        for (const auto& entry : choices)
            if (entry.format == inspection.format) {
                why << tr("The file contains a %1 document. Import can read its formatted contents.")
                    .arg(QString::fromLatin1(entry.suffix).toUpper());
                break;
            }
    }
    if (!inspection.encodingReason.isEmpty())
        why << inspection.encodingReason;
    if (inspection.wrapColumns)
        why << tr("Most prose lines wrap near %1 columns. Import can join them into paragraphs.").arg(inspection.wrapColumns);
    QMessageBox box(QMessageBox::Question, tr("Open or import?"), why.join(u' '), QMessageBox::Cancel, this);
    auto* import = box.addButton(tr("Import…"), QMessageBox::AcceptRole);
    auto* open = box.addButton(tr("Open as text"), QMessageBox::ActionRole);
    box.setDefaultButton(import);
    box.exec();
    if (box.clickedButton() == open) {
        if (inspection.encodingReason.isEmpty() && inspection.format == Format::Text)
            return true;
        handled = true;
        QString encoding;
        if (!DocumentFormats::chooseDecoder(this, bytes, inspection, &encoding))
            return false;
        return openDocumentInTab(path, false, 1, encoding);
    }
    handled = true;
    if (box.clickedButton() != import)
        return false;
    const auto activity = showActivity(tr("Importing %1…").arg(QFileInfo(path).fileName()));
    DocumentFormats::TextOptions options;
    QString prose, error, pictureNotice;
    if (inspection.format == Format::Text) {
        options.fixed = inspection.wrapColumns > 0;
        if (!textOptions(this, bytes, Conversion::Import, options, inspection))
            return false;
        prose = DocumentFormats::importText(DocumentFormats::decode(bytes, options.encoding, &error), options.fixed);
    } else {
        prose = DocumentFormats::importFile(path, inspection.format, options, &error, &pictureNotice);
    }
    if (!error.isEmpty()) { showNotice(error); return false; }
    newTab();
    editor()->loadText(PrettyTable::normalizeImportedCells(prose, editor()->writingSpacing().tabWidth));
    active_->store_->markEdited();
    editor()->jumpTo(0);
    QString summary = tr("Imported %1 into a new manuscript.").arg(QFileInfo(path).fileName());
    if (!pictureNotice.isEmpty()) summary += u'\n' + pictureNotice;
    showNotice(summary);
    return true;
}
