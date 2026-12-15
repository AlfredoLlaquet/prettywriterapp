#include "documentformats.h"
#include "mainwindow.h"
#include "manuscripteditor.h"
#include "manuscriptpath.h"
#include "preferences.h"
#include "prettytext.h"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QDomDocument>
#include <QElapsedTimer>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QSemaphore>
#include <QTemporaryDir>
#include <QThread>
#include <QThreadPool>
#include <QTimer>
#include <QTreeWidget>
#include <archive.h>
#include <archive_entry.h>
#include <cstdio>
#include <cstdlib>

namespace {
void require(bool ok, const QString& why)
{
    if (!ok) {
        std::fprintf(stderr, "%s\n", qPrintable(why));
        std::exit(1);
    }
}
void same(const QString& actual, const QString& expected, const QString& why)
{
    require(actual == expected, QStringLiteral("%1\nExpected: [%2]\nActual: [%3]").arg(why, expected, actual));
}
void put(const QString& path, const QByteArray& data)
{
    QFile f(path);
    require(f.open(QIODevice::WriteOnly) && f.write(data) == data.size(), path);
}
QByteArray read(const QString& path)
{
    QFile f(path);
    require(f.open(QIODevice::ReadOnly), path);
    return f.readAll();
}
QByteArray utf16(const QString& text)
{
    QByteArray bytes = QByteArray::fromHex("fffe");
    for (QChar ch : text) {
        bytes.append(char(ch.unicode()));
        bytes.append(char(ch.unicode() >> 8));
    }
    return bytes;
}
void detection()
{
    using namespace DocumentFormats;
    const QString wrapped = QString("one ").repeated(17) + "wind"; // 72 display columns.
    QStringList lines;
    for (int i = 0; i < 8; ++i) lines << QString("Short %1.").arg(i);
    for (int i = 0; i < 18; ++i) lines << wrapped;
    const auto full = lines.join(u'\n');
    require(wrapWidth(full) == 72, "18 of 26 lines trigger the 72-column offer");
    lines.clear();
    for (int i = 0; i < 13; ++i) lines << QString("a").repeated(130 + i * 12);
    lines << QString();
    for (int i = 0; i < 13; ++i) lines << wrapped;
    require(!wrapWidth(lines.join(u'\n')), "a tie does not trigger an offer");
    require(!wrapWidth("Apples\nOrange\nCherry\nGrapes\nMelons"), "short label list opens normally");
    const auto bom = inspectText(utf16(full));
    require(bom.encoding == "UTF-16LE" && !bom.encodingReason.isEmpty() && bom.wrapColumns == 72,
        "encoding is identified before counting fixed columns");
    const auto codepage = inspectText(QByteArray("Caf\xe9", 4));
    require(codepage.encoding == "Windows-1252" && !codepage.encodingReason.isEmpty(), "non-UTF8 has a working candidate");
    require(inspectText("Plain ASCII.").encodingReason.isEmpty(), "ASCII is directly readable");
    require(inspectText(QByteArray::fromHex("efbbbf") + "One\r\nTwo\r").encodingReason.isEmpty(), "ordinary UTF-8 BOM and line endings");
    require(inspectText(QByteArray::fromHex("0000feff00000041")).encoding == "UTF-32BE", "big-endian UTF-32 signature");
    require(displayColumns(QStringLiteral("a\t界e\u0301")) == 11, "tab stops, wide characters and combining marks");
    QString error;
    decode(QByteArray::fromHex("c3"), "UTF-8", &error);
    require(!error.isEmpty(), "a truncated UTF-8 sequence fails cleanly");
    same(decode("readable", "UTF-8", &error), "readable", "valid decode after trying an incompatible codec");
    require(error.isEmpty(), "successful decoding clears the previous failure");
    const QString source = QStringLiteral("  First   \n  printed-\nwrap.  \n\nNight Ferry\n----------\nThe boat\nwas empty.\n\n"
        "Uncertain\n=~-__\nTail\n") + PrettyText::rule() + "\nCrumb 2: Tide: Test.";
    same(importText(source, true), QStringLiteral("  First printed- wrap.  \n\n─ Night Ferry ─\nThe boat was empty.\n\n"
        "Uncertain\n=~-__\nTail\n") + PrettyText::rule() + "\nCrumb 2: Tide: Test.",
        "fixed-column import preserves ambiguous separators, real rules, records and padding outside joins");
}

void archiveWith(const QString& path, const QByteArray& part, const QByteArray& xml)
{
    archive* zip = archive_write_new();
    archive_write_set_format_zip(zip);
    require(archive_write_open_filename(zip, QFile::encodeName(path).constData()) == ARCHIVE_OK, "create Office input");
    archive_entry* entry = archive_entry_new();
    archive_entry_set_pathname(entry, part.constData());
    archive_entry_set_filetype(entry, AE_IFREG);
    archive_entry_set_size(entry, xml.size());
    require(archive_write_header(zip, entry) == ARCHIVE_OK && archive_write_data(zip, xml.constData(), xml.size()) == xml.size(),
        "write Office input");
    archive_entry_free(entry);
    require(archive_write_close(zip) == ARCHIVE_OK, "finish Office input");
    archive_write_free(zip);
}

QDomDocument archiveXml(const QString &path, const QByteArray &member)
{
    std::unique_ptr<archive, decltype(&archive_read_free)> zip(archive_read_new(), archive_read_free);
    archive_read_support_format_zip(zip.get());
    require(archive_read_open_filename(zip.get(), QFile::encodeName(path).constData(), 65536) == ARCHIVE_OK, path);
    archive_entry *entry;
    while (archive_read_next_header(zip.get(), &entry) == ARCHIVE_OK) {
        if (archive_entry_pathname(entry) != member) continue;
        QByteArray xml(archive_entry_size(entry), Qt::Uninitialized);
        require(archive_read_data(zip.get(), xml.data(), xml.size()) == xml.size(), "read exported XML");
        QDomDocument doc;
        require(DocumentFormats::readFormattedXml(xml, doc), "parse exported XML");
        return doc;
    }
    require(false, "expected XML part in exported document");
    return {};
}

void exportedParagraphSizes(const QTemporaryDir &tmp)
{
    using namespace DocumentFormats;
    ManuscriptEditor editor;
    auto writing = editor.writingFont();
    writing.setPointSize(20);
    editor.setViewFonts(writing, QFont("monospace", 12));
    TitleSpacing config;
    config.height = {50, 20};
    editor.setTitleSpacing(config);
    const auto source = QStringLiteral("Plain\n\n━  ━\nBelow\nUpper\n─ Words ─\n\n\nPlain");
    editor.loadText(source);
    auto path = tmp.filePath("spacing");
    QString error;
    QByteArray writingHtml;
    for (bool raw : {false, true}) {
        editor.setShowManuscriptMarkup(raw);
        auto doc = formattedDocument(&editor);
        for (auto block = doc->begin(); block.isValid(); block = block.next()) {
            require(block.blockFormat().lineHeightType() != QTextBlockFormat::FixedHeight,
                    "an editable adjacent line gets its height from the font");
        }
        for (auto kind : {Format::Html, Format::Docx, Format::Odt}) {
            require(exportFile(path, kind, {}, &editor, &error), error);
            same(importFile(path, kind, {}, &error), source, "formatted export preserves all editable lines");
            if (kind == Format::Html) {
                if (!raw) writingHtml = read(path);
                require(read(path) == writingHtml, "source view and writing view export identical formatted HTML");
                require(writingHtml.count("font-size:10pt") == 1 && writingHtml.count("font-size:4pt") == 1 &&
                        writingHtml.count("font-size:12pt") == 1,
                        "HTML keeps both adjacency sizes for blank and populated paragraphs");
                continue;
            }
            const bool word = kind == Format::Docx;
            const auto part = archiveXml(path, word ? "word/document.xml" : "content.xml");
            const auto body = part.elementsByTagName(word ? "w:body" : "office:text").at(0);
            QMap<QString, QString> odtSizes;
            const auto styles = part.elementsByTagName("style:style");
            for (int i = 0; i < styles.size(); ++i) {
                const auto style = styles.at(i).toElement();
                odtSizes.insert(style.attribute("style:name"),
                    style.firstChildElement("style:text-properties").attribute("fo:font-size"));
            }
            int line = 0;
            QList<double> sizes;
            for (auto p = body.firstChildElement(); !p.isNull(); p = p.nextSiblingElement()) {
                if (line++ >= 9) break;
                if (word) {
                    const auto mark = p.firstChildElement("w:pPr").firstChildElement("w:rPr");
                    sizes << mark.firstChildElement("w:sz").attribute("w:val").toDouble() / 2;
                } else {
                    sizes << odtSizes.value(p.attribute("text:style-name")).chopped(2).toDouble();
                }
            }
            require(sizes.size() == 9 && sizes[7] == 12 && sizes[8] == 20 && sizes[0] == 20 && sizes[1] == 10 && sizes[3] == 20 &&
                    sizes[4] == 20 && sizes[6] == 4 && sizes[2] > sizes[5] && sizes[5] > sizes[0],
                    word ? "DOCX paragraph mark sizes" : "ODT paragraph style sizes");
        }
    }
}

void formats(const QTemporaryDir& tmp)
{
    using namespace DocumentFormats;
    ManuscriptEditor editor;
    QString error;
    const auto raw = QStringLiteral("━ Book ━\n─ A ◂bold▸ heading ─\n\t◂one▸ ◃two▹.  \n") +
        PrettyText::rule() + "\n" + PrettyText::rule() + "\n\n";
    editor.loadText(raw);
    editor.setShowManuscriptMarkup(true);
    const auto dest = tmp.filePath("export");
    require(exportFile(dest, Format::Text, {}, &editor, &error), error);
    require(read(dest) == raw.toUtf8(), "plain export retains literal tabs, spacing, rules and final paragraphs");
    editor.loadText("No final LF");
    require(exportFile(dest, Format::Text, {}, &editor, &error), error);
    require(read(dest) == "No final LF", "plain export preserves an unterminated final paragraph");
    editor.loadText(QStringLiteral("甲乙丙丁戊"));
    require(exportFile(dest, Format::FixedText, {"UTF-8",4}, &editor, &error), error);
    same(QString::fromUtf8(read(dest)), QStringLiteral("甲乙\n丙丁\n戊"), "fixed export counts display columns");
    for (auto kind : {Format::Docx, Format::Odt, Format::Html}) {
        for (const QString& text : {raw, QStringLiteral("Crumbs // Crumb 1: Genre #1: A ◂bold▸ and ◃italic▹.\nCrumb 2: Night: ◃Again▹.")}) {
            editor.loadText(text);
            require(exportFile(dest, kind, {}, &editor, &error), error);
            same(importFile(dest, kind, {}, &error), text, "export from raw view, then reimport words, whitespace and explicit emphasis");
            require(error.isEmpty(), error);
        }
    }
    put(dest, "<h1>One <b>two</b> <i>three</i></h1><p>Body</p>");
    same(importFile(dest, Format::Html, {}, &error), QStringLiteral("─ One ◂two▸ ◃three▹ ─\nBody"), "external HTML heading and explicit bold");
    put(dest, QByteArray("<html><head><meta charset='Windows-1252'></head><body><p>Caf") +
        char(0xe9) + "</p></body></html>");
    same(importFile(dest, Format::Html, {}, &error), QStringLiteral("Café"), "HTML honors its declared legacy encoding");
    put(dest, "# One **two** *three*\n\nBody");
    same(importFile(dest, Format::Markdown, {}, &error), QStringLiteral("─ One ◂two▸ ◃three▹ ─\nBody"), "Markdown heading and explicit bold");
    put(dest, R"({\rtf1 Plain {\b bold {\i both}}.})");
    same(importFile(dest, Format::Rtf, {}, &error), QStringLiteral("Plain ◂bold ◃both▹▸."), "RTF nested formatting");
    archiveWith(dest, "word/document.xml", R"(<w:document xmlns:w="urn:test"><w:body><w:p><w:pPr><w:pBdr>
        <w:bottom w:val="single"/></w:pBdr></w:pPr><w:r><w:t>Bordered prose</w:t></w:r></w:p>
        <w:p><w:pPr><w:pBdr><w:bottom w:val="single"/></w:pBdr></w:pPr></w:p></w:body></w:document>)");
    same(importFile(dest, Format::Docx, {}, &error), "Bordered prose\n"+PrettyText::rule(), "paragraph border never consumes prose");
}

struct EncodingSample { const char *encoding; const char *text; };
const EncodingSample menuSamples[] = {
    {"UTF-8", "船"}, {"UTF-16", "船"}, {"UTF-16LE", "船"}, {"UTF-16BE", "船"},
    {"UTF-32", "船"}, {"UTF-32LE", "船"}, {"UTF-32BE", "船"},
    {"Windows-1252", "“Café”"}, {"ISO-8859-1", "Café"}, {"ISO-8859-15", "10 €"},
    {"Windows-1250", "Łódź"}, {"Windows-1251", "Книга"}, {"MacRoman", "Piñata"},
    {"CP437", "π"}, {"CP850", "ø"}, {"Shift_JIS", "日本"}
};

void textEncodings(const QTemporaryDir &tmp, bool report)
{
    using namespace DocumentFormats;
    ManuscriptEditor editor;
    QString error;
    const auto path = tmp.filePath("exported-text.txt");
    QJsonArray results;
    auto check = [&](const QString &encoding, const QString &text, const QByteArray &expected = {}) {
        editor.loadText(text);
        const TextOptions options{encoding, 512};
        for (auto format : {Format::Text, Format::FixedText}) {
            const auto description = encoding + (format == Format::Text ? " plain text" : " fixed-width text");
            const bool saved = exportFile(path, format, options, &editor, &error);
            require(saved && error.isEmpty(), description + " export failed. " + error);
            const auto bytes = read(path);
            if (!expected.isEmpty())
                require(bytes == expected, description + " wrote incorrect bytes " + bytes.toHex());
            same(importFile(path, format, options, &error), text, description + " changed on import");
            require(error.isEmpty(), error);
            if (report)
                results.append(QJsonObject{{"encoding", encoding}, {"text", text},
                    {"fixed", format == Format::FixedText}, {"bytes", QString::fromLatin1(bytes.toHex())}});
        }
    };
    for (const auto &sample : menuSamples) check(sample.encoding, sample.text);
    check("ISO-8859-2", "Łódź"); // An encoding entered by hand.
    check("MacRoman", "A", QByteArray::fromHex("41"));
    check("MacRoman", "Café", QByteArray::fromHex("4361668e"));
    QByteArray high;
    for (int i = 128; i <= 255; ++i) high.append(char(i));
    const auto decoded = decode(high, "MacRoman", &error);
    require(error.isEmpty() && decoded.size() == 128 && decoded[0xc6 - 128] == u'\u2206' &&
            decoded[0xf0 - 128] == u'\uf8ff', "MacRoman reads the increment sign and the Apple character");
    check("MacRoman", decoded, high);
    require(decode(QByteArray("a\0b", 3), "MacRoman", &error).isEmpty() && !error.isEmpty(),
            "MacRoman must still reject a NUL in manuscript text");
    same(decode("a\rb\r\nc", "macroman", &error), "a\nb\nc", "MacRoman normalizes both older line endings");

    const QByteArray original("Keep this version.");
    put(path, original);
    for (auto format : {Format::Text, Format::FixedText}) {
        // The two alternate mappings used by some system converters must not
        // silently replace the increment sign or the Apple character.
        for (const EncodingSample failure : {EncodingSample{"MacRoman", "Δ"}, {"MacRoman", "\ue01e"},
                 {"MacRoman", "🌱"}, {"ISO-8859-1", "🌱"}, {"NotAnEncoding", "A"}}) {
            editor.loadText(QStringLiteral("Text before ") + failure.text);
            require(!exportFile(path, format, {failure.encoding}, &editor, &error) &&
                    !error.isEmpty() && read(path) == original,
                    QStringLiteral("A failed %1 export must preserve the previous file").arg(failure.encoding));
        }
    }
    if (report) std::puts(QJsonDocument(results).toJson(QJsonDocument::Compact).constData());
}

void openDialog(const QTemporaryDir& tmp)
{
    Preferences prefs(tmp.filePath("settings.ini"));
    MainWindow window(prefs);
    const QString path = tmp.filePath("encoded.txt");
    const QString source = QStringLiteral("Café\n====\n  Left  \nright\n");
    const auto original = utf16(source);
    put(path, original);
    const auto choose = [](const QString& action, std::function<void(QDialog*)> preview = {}) {
        QTimer::singleShot(0, [=]{
            auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
            require(box, "open should explain alternatives");
            if (preview)
                QTimer::singleShot(0, [=]{
                    auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
                    require(dialog, "open should show a decoder preview");
                    preview(dialog);
                });
            for (auto* button : box->buttons())
                if (button->text().remove(u'&') == action) { button->click(); return; }
            require(false, "missing open choice: "+action);
        });
    };
    const int initialTabs = window.tabCount();
    choose("Cancel");
    require(!window.openDocumentInTab(path) && window.tabCount() == initialTabs, "cancel leaves workspace untouched");
    choose(QStringLiteral("Import…"), [&](QDialog* preview) {
        auto* display = preview->findChild<QPlainTextEdit*>("textPreview");
        auto* join = preview->findChild<QCheckBox*>();
        require(display && join && !join->isHidden(), "import offers fixed columns beside its preview");
        join->setChecked(true);
        same(display->toPlainText(), QStringLiteral("━ Café ━\n  Left right\n"), "preview shows joined paragraphs and converted heading");
        preview->accept();
    });
    require(window.openDocumentInTab(path) && window.path().isEmpty(), "import creates an untitled manuscript");
    same(window.editor()->manuscriptText(), QStringLiteral("━ Café ━\n  Left right\n"), "import matches its preview");
    choose("Open as text", [&](QDialog* preview) {
        auto* display = preview->findChild<QPlainTextEdit*>("textPreview");
        require(display, "literal preview is visible");
        same(display->toPlainText(), source, "Open as text shows exact lines including underline");
        preview->accept();
    });
    require(window.openDocumentInTab(path) && window.path() == path, "open keeps the original manuscript path");
    same(window.editor()->manuscriptText(), source, "open preserves source lines");
    require(read(path) == original, "all open/import decisions preserve the original bytes until an edit is saved");

    const auto mac = tmp.filePath("old-mac.txt");
    const auto macBytes = QByteArray::fromHex("4361668e0dc6f0");
    const auto macText = QStringLiteral("Café\n\u2206\uf8ff");
    put(mac, macBytes);
    auto selectMacRoman = [&](QDialog *dialog) {
        auto *encoding = dialog->findChild<QComboBox *>("textEncoding");
        auto *display = dialog->findChild<QPlainTextEdit *>("textPreview");
        auto *buttons = dialog->findChild<QDialogButtonBox *>();
        require(encoding && encoding->isEditable() && encoding->count() == 16 && display && buttons,
                "The preview lists all 16 encodings and accepts custom names");
        for (const auto &sample : menuSamples)
            require(encoding->findText(sample.encoding) >= 0, QString("Missing encoding %1").arg(sample.encoding));
        auto *ok = buttons->button(QDialogButtonBox::Ok);
        encoding->setCurrentText("NotAnEncoding");
        require(!ok->isEnabled(), "A failed preview blocks conversion");
        encoding->setCurrentText("MacRoman");
        same(display->toPlainText(), macText, "The preview uses MacRoman after an invalid choice");
        require(ok->isEnabled(), "A valid preview clears the error");
        ok->click();
    };
    choose(QStringLiteral("Import…"), selectMacRoman);
    require(window.openDocumentInTab(mac) && window.path().isEmpty(), "Import creates a separate manuscript");
    same(window.editor()->manuscriptText(), macText, "Import matches the MacRoman preview");
    choose("Open as text", selectMacRoman);
    require(window.openDocumentInTab(mac) && window.path() == mac, "Open as text opens the original MacRoman file");
    same(window.editor()->manuscriptText(), macText, "Open as text matches the MacRoman preview");
    require(read(mac) == macBytes, "Opening and importing leave the original MacRoman bytes untouched");

    const auto legacy = tmp.filePath("legacy-encoded.txt");
    const auto oldBytes = utf16(QStringLiteral("Café\r\n=\r\nAt «night»."));
    put(legacy, oldBytes);
    put(legacy + ".bookmarks", R"({"version":1,"bookmarks":[]})");
    QTimer::singleShot(0, [&] {
        auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
        require(dialog && !qobject_cast<QMessageBox*>(dialog), "legacy files request a decoder, not a fresh import");
        auto* display = dialog->findChild<QPlainTextEdit*>("textPreview");
        require(display && display->toPlainText().startsWith(QStringLiteral("Café\n=")), "preview decodes before legacy translation");
        dialog->accept();
    });
    require(window.openDocumentInTab(legacy, false, 2), "open encoded legacy file");
    same(window.editor()->manuscriptText(), QStringLiteral("━ Café ━\nAt ◃night▹."), "legacy matching runs on decoded source");
    require(read(legacy) == oldBytes && !QFile::exists(legacy + ".fmt"), "inspection does not commit a legacy conversion");
}

void trigger(MainWindow &window, const QString &menuTitle, const QString &command)
{
    for (auto *menu : window.findChildren<QMenu *>()) {
        if (menu->title().remove(u'&') != menuTitle) continue;
        for (auto *action : menu->actions()) {
            if (action->text().section(u'\t', 0, 0).remove(u'&') != command) continue;
            require(action->isEnabled(), command + " is enabled");
            action->trigger();
            return;
        }
    }
    require(false, menuTitle + " has command " + command);
}

void waitFor(const std::function<bool()> &condition, const QString &why)
{
    QElapsedTimer clock;
    clock.start();
    while (!condition() && clock.elapsed() < 5000) {
        QApplication::processEvents(QEventLoop::AllEvents, 10);
        QThread::msleep(2);
    }
    require(condition(), why);
}

void chooseImportFile(const QString &path, const QString &filter, bool expectTextOptions = false)
{
    QTimer::singleShot(0, [=] {
        auto *picker = qobject_cast<QFileDialog *>(QApplication::activeModalWidget());
        require(picker && picker->acceptMode() == QFileDialog::AcceptOpen, "File → Import opens a file chooser");
        require(picker->nameFilters().contains(filter), filter);
        picker->selectNameFilter(filter);
        picker->setDirectory(QFileInfo(path).absolutePath());
        auto *filename = picker->findChild<QLineEdit *>("fileNameEdit");
        require(filename, "the file field is available");
        filename->setText(QFileInfo(path).fileName());
        require(picker->selectedFiles() == QStringList{path} && picker->selectedNameFilter() == filter,
                "the file chooser returns the selected file and type");
        if (expectTextOptions) QTimer::singleShot(0, [] {
            auto *options = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            require(options && options->findChild<QPlainTextEdit *>("textPreview"), "ordinary text keeps its preview");
            options->accept();
        });
        static_cast<QDialog *>(picker)->accept();
    });
}

void useImportDialog(MainWindow &window, const QString &path, const QString &filter, bool expectTextOptions = false)
{
    const auto originalTabCount = window.tabCount();
    QTimer deadline;
    deadline.setSingleShot(true);
    QObject::connect(&deadline, &QTimer::timeout, [&] {
        auto *modal = QApplication::activeModalWidget();
        require(false, "Import stalled with " + filter + (modal ? " in " + modal->windowTitle() : QString()));
    });
    deadline.start(10000);
    chooseImportFile(path, filter, expectTextOptions);
    trigger(window, "File", QStringLiteral("Import…"));
    waitFor([&] { return window.tabCount() == originalTabCount + 1; }, "import opens a new tab");
    require(window.path().isEmpty() && !window.editor()->showManuscriptMarkup(), "the import opens unsaved in Writing View");
}

QFileDialog *firstSave(MainWindow &window)
{
    trigger(window, "File", "Save");
    auto *picker = window.editor()->findChild<QFileDialog *>();
    require(picker && picker->isVisible() && picker->acceptMode() == QFileDialog::AcceptSave,
            "first Save asks where to store the converted manuscript");
    return picker;
}

void inspectImportedCompanions(MainWindow &window, int bookmarkLine, bool addWord)
{
    trigger(window, "Navigate", "Search Characters");
    for (const auto &[id, aliases] : QList<QPair<QString,QString>>{
             {"charactersList", "Mara Vale\nMara"}, {"recurringList", "The Ferry\nNight boat"}}) {
        QListView *list = nullptr;
        for (auto *candidate : window.findChildren<QListView *>(id))
            if (candidate->isVisible()) list = candidate;
        require(list && list->model()->rowCount() == 1, "one imported group is visible in " + id);
        const auto group = list->model()->index(0,0);
        same(group.data(Qt::UserRole).toString(), aliases, "the imported group keeps its aliases");
        if (id == "charactersList") require(group.data(Qt::ToolTipRole).toString().contains("Excluded"),
                                            "the imported group retains its autocomplete exclusion");
    }

    trigger(window, "Tools", QStringLiteral("Manuscript dictionary…"));
    auto *words = window.findChild<QListWidget *>("dictionaryWords");
    require(words && words->isVisible() && words->findItems("Tidefruit", Qt::MatchFixedString).size() == 1,
            "the manuscript dictionary includes the imported word");
    if (addWord) {
        auto *field = words->window()->findChild<QLineEdit *>("dictionaryWord");
        require(field, "the unsaved dictionary can be edited");
        field->setText("Dockfruit");
        QKeyEvent enter(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);
        QApplication::sendEvent(field, &enter);
    }
    require(words->findItems("Dockfruit", Qt::MatchFixedString).size() == 1,
            "the word added to the unsaved dictionary is available");
    words->window()->close();

    trigger(window, "Navigate", QStringLiteral("Bookmarks…"));
    auto *tree = window.findChild<QTreeWidget *>("bookmarkResults");
    require(tree && tree->isVisible(), "the bookmark manager opened");
    window.findChild<QComboBox *>("bookmarkViewMode")->setCurrentText("List");
    const auto entries = tree->findItems("Dock", Qt::MatchExactly, 1);
    require(entries.size() == 1 && entries.first()->text(0) == "Routes",
            "the named bookmark retains its category");
    require(entries.first()->text(2).toInt() == bookmarkLine, "the bookmark follows its passage across a rewrapped table");
    tree->setCurrentItem(entries.first());
    QKeyEvent enter(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);
    QApplication::sendEvent(tree, &enter);
    require(window.editor()->textCursor().blockNumber() + 1 == bookmarkLine, "Go to Bookmark lands on the passage");
}

void importCrumbWriter(const QTemporaryDir &tmp)
{
    const QDir directory(tmp.filePath("Original drafts"));
    require(QDir().mkpath(directory.path()), directory.path());
    const auto source = directory.filePath("Novel.draft.txt");
    const auto defaultPath = directory.filePath("Novel.draft.pretty.txt");
    const auto orphan = ManuscriptPath::companion(defaultPath, ".recurring");
    const auto end = QStringLiteral("◂Ship▸ at ◃dawn▹.  ");
    const auto bytes = QByteArray::fromHex("efbbbf") +
        QStringLiteral("━ Night voyage\r\n— Arrival\r\n┌──────┐\r\n│ ▸▸▸▸ │\r\n└──────┘\r\n«Ship» at ‹dawn›.  \r\n\r\n").toUtf8();
    const QMap<QString, QByteArray> originals{
        {"", bytes}, {".characters", ",no-complete, Mara Vale, Mara\n"}, {".recurring", "The Ferry, Night boat\n"},
        {".dictionary", "Tidefruit\n"}, {".bookmarks", R"({"version":2,"lastCategory":"Routes","counters":{"Routes":9},"bookmarks":[{"category":"Routes","name":"Dock","line":6}]})"},
        {".config", "disable-general-title=true\n"}, {".fmt", "old formatting"}
    };
    for (auto it = originals.cbegin(); it != originals.cend(); ++it) put(source + it.key(), it.value());
    const auto originalFiles = directory.entryList(QDir::Files);
    QString destination, converted;
    int bookmarkLine = 0;
    const auto settingsFile = tmp.filePath("crumb-import.ini");
    QJsonObject workspace;
    {
        Preferences prefs(settingsFile);
        prefs.settings().setValue("editor/live-save", true);
        prefs.settings().setValue("editor/save-delay", 1);
        MainWindow window(prefs);
        window.show();
        trigger(window, "Format", "Pretty Text");
        useImportDialog(window, source, "Crumb Writer (*.txt)");
        converted = window.editor()->manuscriptText();
        require(converted.startsWith(QStringLiteral("━ Night voyage ━\n─ Arrival ─\n┌──────┐\n")) &&
                converted.endsWith(end + "\n\n"), "titles, emphasis, table width and authored whitespace survive import");
        bookmarkLine = int(converted.split(u'\n').indexOf(end)) + 1;
        require(bookmarkLine > 6, "literal v2 characters in the four-column cell make the table grow a line");
        require(QDir(directory.path()).entryList(QDir::Files) == originalFiles,
                "viewing the import leaves the source directory untouched");
        inspectImportedCompanions(window, bookmarkLine, true);
        auto *save = firstSave(window);
        require(save->selectedFiles() == QStringList{defaultPath}, "Save suggests the original folder and dotted stem");
        save->reject();
        QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        require(window.path().isEmpty() && !QFile::exists(defaultPath), "canceling Save leaves the import available");
        waitFor([&] {
            workspace = window.workspaceState();
            const auto tab = workspace.value("tabs").toArray().at(workspace.value("active").toInt()).toObject();
            const auto draft = tab.value("draft").toString();
            if (draft.isEmpty() || !QFile::exists(draft)) return false;
            QFile words(ManuscriptPath::companion(draft, ".dictionary"));
            return words.open(QIODevice::ReadOnly) && words.readAll().contains("Dockfruit");
        }, "live save captures the converted manuscript and its edited dictionary for recovery");
    }
    Preferences prefs(settingsFile);
    {
        MainWindow window(prefs);
        require(window.restoreWorkspace(workspace).isEmpty() && window.path().isEmpty(), "the recovered import is still untitled");
        same(window.editor()->manuscriptText(), converted, "workspace recovery keeps the complete imported document");
        inspectImportedCompanions(window, bookmarkLine, false);
        put(orphan, "Unrelated manuscript data\n");
        auto *save = firstSave(window);
        destination = save->selectedFiles().value(0);
        require(QFileInfo(destination).dir() == directory && destination != defaultPath &&
                QFileInfo(destination).fileName().startsWith("Novel.draft") && destination.endsWith(".pretty.txt"),
                "recovery remembers the original folder and dotted base while protecting a standalone companion");
        static_cast<QDialog *>(save)->accept();
        waitFor([&] { return window.path() == destination; }, "the converted family finished saving");
    }
    require(read(destination) == converted.toUtf8(), "the saved source matches the imported Writing View");
    for (const auto *suffix : {".characters", ".recurring"})
        require(read(ManuscriptPath::companion(destination, suffix)) == originals.value(suffix),
                QString("the saved companion retains its original contents: ") + suffix);
    const auto marks = QJsonDocument::fromJson(read(ManuscriptPath::companion(destination, ".bookmarks"))).object();
    const auto entry = marks.value("bookmarks").toArray().at(0).toObject();
    require(marks.value("counters").toObject().value("Routes").toInt() == 9 && marks.value("lastCategory") == "Routes" &&
            entry.value("line").toInt() == bookmarkLine && !entry.value("context").toObject().value("target").toString().isEmpty(),
            "bookmark navigation data and counters survive publication");
    require(!QFile::exists(defaultPath) && read(orphan) == "Unrelated manuscript data\n", "the colliding family was untouched");
    for (auto it = originals.cbegin(); it != originals.cend(); ++it)
        require(read(source + it.key()) == it.value(), "the v1 original survived byte for byte: " + it.key());
    require(QDir(directory.path()).entryList(QDir::Files).size() == originalFiles.size() + 6,
            "only the orphan and the five requested destination files were added");
    MainWindow reopened(prefs);
    require(reopened.openDocumentInTab(destination), "reopen the published manuscript");
    same(reopened.editor()->manuscriptText(), converted, "native reopen preserves the complete conversion");
    inspectImportedCompanions(reopened, bookmarkLine, false);
}

void importTypeAndWarnings(const QTemporaryDir &tmp)
{
    Preferences prefs(tmp.filePath("import-filters.ini"));
    MainWindow window(prefs);
    const QString path = tmp.filePath("Uncertain.txt");
    const auto quote = QStringLiteral("«quoted words»");
    put(path, quote.toUtf8());
    put(path + ".bookmarks", "unreadable bookmark data");
    for (const auto *filter : {"Plain text (*.txt)", "All files (*)"}) {
        useImportDialog(window, path, filter, true);
        same(window.editor()->manuscriptText(), quote, "ordinary text filters leave guillemets alone");
    }
    useImportDialog(window, path, "Crumb Writer (*.txt)");
    same(window.editor()->manuscriptText(), QStringLiteral("◂quoted words▸"), "only the explicit v1 choice translates the quotation");
    const auto *notice = window.findChild<QLabel *>("notice");
    require(notice && notice->isVisible(), "the writer can see the result of the partial import");
    const auto summary = notice->text();
    require(summary.contains("not found", Qt::CaseInsensitive) && summary.contains("Characters", Qt::CaseInsensitive) &&
            summary.contains("Uncertain.txt.bookmarks"), "the summary distinguishes absent companions from the malformed bookmark file: " + summary);
    auto *save = firstSave(window);
    const auto destination = tmp.filePath("Uncertain.pretty.txt");
    require(save->selectedFiles() == QStringList{destination}, "the partial import also suggests the original name");
    static_cast<QDialog *>(save)->accept();
    waitFor([&] { return window.path() == destination; }, "valid text from a partial import saves normally");
    for (const auto *suffix : {".characters", ".recurring", ".dictionary", ".bookmarks"})
        require(!QFile::exists(ManuscriptPath::companion(destination, suffix)), QString("the import did not invent ") + suffix);
    require(read(path + ".bookmarks") == "unreadable bookmark data", "the unreadable source stays intact");
}

void cancelCrumbWriterImport(const QTemporaryDir &tmp)
{
    const QDir dir(tmp.filePath("Canceled import"));
    require(QDir().mkpath(dir.path()), dir.path());
    const auto legacyPath = dir.filePath("Long draft.txt");
    const QByteArray passage = QStringLiteral("At the «western ‹harbor›» the ◂pilot▸ raised a flag.  "
                                              "The ordinary dash — and the old footnote ‹{at dawn}› remain.\n").toUtf8();
    const QByteArray legacy = passage.repeated(60000);
    put(legacyPath, legacy);
    const QByteArray names = "Pilot, Harbor pilot\n";
    put(legacyPath + ".characters", names);
    const auto before = dir.entryList(QDir::Files);

    Preferences prefs(tmp.filePath("cancel-import.ini"));
    prefs.settings().setValue("editor/backup", false);
    prefs.settings().setValue("editor/live-save", false);
    MainWindow window(prefs);
    const auto activePath = tmp.filePath("Active.pretty.txt");
    const QByteArray savedText = "An open manuscript.";
    put(activePath, savedText);
    require(window.openDocumentInTab(activePath), "open a different manuscript before import");
    auto *editor = window.editor();
    editor->textCursor().insertText("Unpublished words. ");
    editor->selectRange(2, 13, false);
    const auto activeText = editor->manuscriptText();
    const auto selection = editor->textCursor();
    const int tabs = window.tabCount();

    // Hold the worker only until the real progress dialog appears. Fast test
    // machines should take the same UI path as a slow disk or a long manuscript.
    auto *pool = QThreadPool::globalInstance();
    const int previousThreads = pool->maxThreadCount();
    pool->setMaxThreadCount(1);
    QSemaphore occupied, release;
    pool->start([&] { occupied.release(); release.tryAcquire(1, 15000); });
    require(occupied.tryAcquire(1, 5000), "reserve the import worker until its progress dialog opens");

    enum class Stage { Waiting, Paused, Resumed, Canceled };
    Stage stage = Stage::Waiting;
    QElapsedTimer elapsed, paused;
    elapsed.start();
    int heldValue = 0;
    QTimer interact;
    QObject::connect(&interact, &QTimer::timeout, [&] {
        require(elapsed.elapsed() < 10000, "a paused import can resume and display progress before cancellation");
        auto *progress = window.findChild<QDialog *>("crumbWriterImportProgress");
        if (!progress || !progress->isVisible()) return;
        auto *pause = progress->findChild<QPushButton *>("pauseImport");
        auto *cancel = progress->findChild<QPushButton *>("cancelImport");
        auto *bar = progress->findChild<QProgressBar *>("importProgress");
        require(pause && cancel && bar, "the slow import exposes its controls");
        if (stage == Stage::Waiting) {
            pause->click();
            require(pause->text().contains("Resume", Qt::CaseInsensitive), "Pause offers Resume");
            stage = Stage::Paused;
            heldValue = bar->value();
            paused.start();
            release.release();
        } else if (stage == Stage::Paused) {
            require(bar->value() == heldValue, "progress holds while the worker is paused");
            if (paused.elapsed() < 60) return;
            pause->click();
            require(pause->text().contains("Pause", Qt::CaseInsensitive), "Resume restores Pause");
            stage = Stage::Resumed;
        } else if (stage == Stage::Resumed && bar->value() > heldValue) {
            pause->click();
            stage = Stage::Canceled;
            cancel->click();
        }
    });
    interact.start(3);
    chooseImportFile(legacyPath, "Crumb Writer (*.txt)");
    trigger(window, "File", QStringLiteral("Import…"));
    interact.stop();
    require(stage == Stage::Canceled, "canceled a real conversion after resuming it");
    pool->setMaxThreadCount(previousThreads);
    require(pool->waitForDone(5000), "cancel releases a paused conversion worker");
    QApplication::processEvents();
    require(window.path() == activePath && window.editor() == editor && window.tabCount() == tabs &&
            editor->manuscriptText() == activeText && editor->textCursor().anchor() == selection.anchor() &&
            editor->textCursor().position() == selection.position(), "cancel keeps the active tab, unsaved edits, and selection");
    const auto *notice = window.findChild<QLabel *>("notice");
    require(notice && notice->text().contains("canceled", Qt::CaseInsensitive), "cancel confirms the import was canceled");
    require(read(activePath) == savedText && read(legacyPath) == legacy && read(legacyPath + ".characters") == names &&
            QDir(dir.path()).entryList(QDir::Files) == before, "cancel preserves every original and publishes no files");
}
}

int main(int argc, char** argv)
{
    QTemporaryDir tmp;
    qputenv("XDG_DATA_HOME", QFile::encodeName(tmp.filePath("data")));
    QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
    QApplication app(argc, argv);
    require(tmp.isValid(), "temporary directory");
    const bool report = app.arguments().contains("--encoding-report");
    textEncodings(tmp, report);
    if (report) return 0;
    detection();
    formats(tmp);
    exportedParagraphSizes(tmp);
    openDialog(tmp);
    importCrumbWriter(tmp);
    importTypeAndWarnings(tmp);
    cancelCrumbWriterImport(tmp);
    return 0;
}
