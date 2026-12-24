#include "cloudstorage.h"
#include "manuscriptpath.h"
#include "preferences.h"
#include "promptlineedit.h"

#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFileInfo>
#include <QFormLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLocale>
#include <QMap>
#include <QMessageBox>
#include <QPushButton>
#include <QRegularExpression>
#include <QTreeWidget>
#include <QVBoxLayout>

namespace Cloud {
namespace {
QLabel *description(QVBoxLayout &layout, const QString &text)
{
    auto *label = new QLabel(text);
    label->setTextFormat(Qt::PlainText);
    label->setWordWrap(true);
    layout.addWidget(label);
    return label;
}

bool pending(const QString &path)
{
    return !path.isEmpty() && QFileInfo::exists(directory(path) + "/.pw-pending");
}

bool manuscriptName(const QString &name)
{
    return name.endsWith(".pretty.txt", Qt::CaseInsensitive) && validName(name);
}

bool reservedExport(const QString &name)
{
    static const QRegularExpression companion(
        R"(\.pretty\.(?:(?:characters|recurring|dictionary)\.txt|bookmarks\.json)$)",
        QRegularExpression::CaseInsensitiveOption);
    return manuscriptName(name) || companion.match(name).hasMatch()
        || name.compare("Pretty Writer Settings.json", Qt::CaseInsensitive) == 0;
}

bool listFolder(Preferences &prefs, QWidget *parent, QList<Entry> &entries, bool *canceled = nullptr)
{
    return runDialog(prefs, parent, QObject::tr("Reading the manuscript folder…"),
                     [&entries](Provider &drive, QString &) { return drive.list(entries); }, canceled);
}

enum class Collision { Replace, Rename, Cancel };
Collision confirm(QWidget *parent, const Account &account, const QString &name,
                  const QStringList &existing, bool manuscript)
{
    QMessageBox box(QMessageBox::Question, manuscript ? QObject::tr("Replace Manuscript") : QObject::tr("Replace File"),
                    {}, QMessageBox::Cancel, parent);
    box.setObjectName("cloudReplace");
    box.setTextFormat(Qt::PlainText);
    if (existing.size() == 1)
        box.setText(QObject::tr("“%1” already exists in %2 on %3.").arg(existing.first(), account.folder, account.provider));
    else
        box.setText(QObject::tr("The following files already exist in %1 on %2.").arg(account.folder, account.provider)
                    + "\n\n" + existing.join('\n'));
    box.setInformativeText(manuscript
        ? QObject::tr("Replacing “%1” also replaces its companion files. Pretty Writer will remove old companion files "
                      "that have no counterpart in the new manuscript.").arg(name)
        : QObject::tr("Do you want to replace “%1”?").arg(name));
    auto *replace = box.addButton(QObject::tr("Replace"), QMessageBox::DestructiveRole);
    auto *rename = box.addButton(QObject::tr("Choose Another Name…"), QMessageBox::ActionRole);
    box.setDefaultButton(rename);
    box.setEscapeButton(QMessageBox::Cancel);
    box.exec();
    if (box.clickedButton() == replace) return Collision::Replace;
    if (box.clickedButton() == rename) return Collision::Rename;
    return Collision::Cancel;
}

QString storageLabel(const Account &account)
{
    return QObject::tr("%1  /  %2").arg(account.provider, account.folder);
}

QString unavailable(Preferences &prefs, const IsOpen &isOpen, const QString &name)
{
    const auto copy = workingPath(prefs, name);
    if (!copy.isEmpty() && isOpen && isOpen(copy))
        return QObject::tr("“%1” is open in Pretty Writer. Choose another name.").arg(name);
    if (pending(copy))
        return QObject::tr("“%1” is waiting to upload. Choose another name to keep both copies.").arg(name);
    return {};
}
}

Destination chooseDestination(Preferences &prefs, QWidget *parent, const QString &question, bool preferDrive)
{
    if (!connected(prefs)) return Destination::Local;
    QMessageBox box(QMessageBox::Question, QObject::tr("Choose a Location"), question, QMessageBox::Cancel, parent);
    box.setObjectName("cloudDestination");
    box.setTextFormat(Qt::PlainText);
    auto *local = box.addButton(QObject::tr("This computer"), QMessageBox::AcceptRole);
    auto *cloud = box.addButton(current(prefs).provider, QMessageBox::AcceptRole);
    box.setDefaultButton(preferDrive ? cloud : local);
    box.setEscapeButton(QMessageBox::Cancel);
    box.exec();
    if (box.clickedButton() == local) return Destination::Local;
    if (box.clickedButton() == cloud) return Destination::Drive;
    return Destination::Cancel;
}

QString chooseOutput(Preferences &prefs, QWidget *parent, const QString &suggestion, const IsOpen &isOpen,
                     const QStringList &formats, int *selected, const CheckName &check)
{
    const bool manuscript = formats.isEmpty();
    const auto account = current(prefs);
    QDialog dialog(parent);
    dialog.setObjectName(manuscript ? "cloudSave" : "cloudExport");
    dialog.setWindowTitle(manuscript ? QObject::tr("Save Manuscript") : QObject::tr("Export a Copy"));
    QVBoxLayout layout(&dialog);
    description(layout, storageLabel(account));
    auto *form = new QFormLayout;
    layout.addLayout(form);
    auto *field = new PromptLineEdit(&dialog);
    field->setObjectName("cloudFileName");
    field->setText(QFileInfo(suggestion).fileName());
    form->addRow(QObject::tr("&Filename"), field);
    QComboBox *format = nullptr;
    if (!manuscript) {
        format = new QComboBox(&dialog);
        format->setObjectName("cloudFormat");
        format->addItems(formats);
        if (selected && *selected >= 0 && *selected < formats.size()) format->setCurrentIndex(*selected);
        form->addRow(QObject::tr("F&ormat"), format);
    }
    auto *notice = description(layout, {});
    notice->setObjectName("cloudNameNotice");
    notice->hide();
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel, &dialog);
    auto *save = buttons->button(QDialogButtonBox::Save);
    if (!manuscript) save->setText(QObject::tr("Export"));
    save->setDefault(true);
    layout.addWidget(buttons);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    dialog.setMinimumWidth(410);
    for (;;) {
        field->setFocus();
        field->selectAll();
        if (dialog.exec() != QDialog::Accepted) return {};
        const auto entered = field->text().trimmed();
        const int index = format ? format->currentIndex() : 0;
        QString message;
        QString name;
        if (!validName(entered)) {
            message = QObject::tr("Enter a filename without a folder path or special characters.");
        } else {
            name = check ? check(index, entered, &message) : ManuscriptPath::nativeName(entered);
            if (!validName(name)) message = QObject::tr("Enter a shorter filename without a folder path or special characters.");
            else if (!manuscript && reservedExport(name))
                message = QObject::tr("That filename belongs to a manuscript, companion file, or settings file. Choose another name.");
            else if (message.isEmpty()) message = unavailable(prefs, isOpen, name);
            if (!name.isEmpty()) field->setText(name);
        }
        notice->setText(message);
        notice->setVisible(!message.isEmpty());
        if (!message.isEmpty()) continue;

        QList<Entry> entries;
        if (!listFolder(prefs, parent, entries)) return {};
        QStringList existing;
        const auto names = members(name, manuscript);
        for (const auto &entry : entries) {
            if (!names.contains(entry.name)) continue;
            if (existing.contains(entry.name) || entry.revision.isEmpty()) {
                message = QObject::tr("Pretty Writer cannot identify a unique version of “%1”. Choose another name.").arg(entry.name);
                break;
            }
            existing << entry.name;
        }
        if (message.isEmpty() && !existing.isEmpty()) {
            switch (confirm(parent, account, name, existing, manuscript)) {
            case Collision::Cancel: return {};
            case Collision::Rename: continue;
            case Collision::Replace: break;
            }
        }
        if (message.isEmpty()) message = unavailable(prefs, isOpen, name);
        if (!message.isEmpty()) {
            notice->setText(message);
            notice->show();
            continue;
        }
        const auto path = makeWorkingCopy(prefs, name, entries, manuscript);
        if (path.isEmpty()) {
            QMessageBox::warning(parent, dialog.windowTitle(),
                                 QObject::tr("Pretty Writer could not create the working copy. Check your computer’s available storage."));
            return {};
        }
        if (selected) *selected = index;
        return path;
    }
}

QString chooseManuscript(Preferences &prefs, QWidget *parent, const IsOpen &isOpen)
{
    const auto account = current(prefs);
    QList<Entry> entries;
    bool canceled = false;
    const bool online = listFolder(prefs, parent, entries, &canceled);
    if (canceled) return {};
    QMap<QString, Entry> manuscripts;
    if (online) {
        for (const auto &entry : entries)
            if (!entry.revision.isEmpty() && manuscriptName(entry.name)) manuscripts.insert(entry.name, entry);
    }

    // Pending saves may not have reached the provider yet. A local copy from
    // a different account or folder must never appear in this list.
    QMap<QString, QString> local;
    for (const auto &key : prefs.settings().allKeys()) {
        if (!key.startsWith("cloud/copies/")) continue;
        const auto path = prefs.settings().value(key).toString();
        const QFileInfo info(path);
        const auto name = info.fileName();
        if (!manuscriptName(name) || workingPath(prefs, name) != path || !isCloud(path) ||
            !info.isFile() || info.isSymLink()) continue;
        if (online && !pending(path) && !(isOpen && isOpen(path))) continue;
        local.insert(name, path);
        manuscripts.insert(name, Entry{name, info.size(), info.lastModified(), {}});
    }
    if (!online && manuscripts.isEmpty()) return {};

    QDialog dialog(parent);
    dialog.setObjectName("cloudOpen");
    dialog.setWindowTitle(QObject::tr("Open Manuscript"));
    QVBoxLayout layout(&dialog);
    description(layout, storageLabel(account));
    if (!online) description(layout, QObject::tr("Showing copies on this computer. The drive may have newer versions."));
    auto *find = new PromptLineEdit(&dialog);
    find->setObjectName("cloudSearch");
    find->setAccessibleName(QObject::tr("Search manuscripts"));
    find->setPlaceholderText(QObject::tr("Search manuscripts"));
    find->setClearButtonEnabled(true);
    layout.addWidget(find);
    auto *list = new QTreeWidget(&dialog);
    list->setObjectName("cloudManuscripts");
    list->setAccessibleName(QObject::tr("Manuscripts"));
    list->setRootIsDecorated(false);
    list->setUniformRowHeights(true);
    list->setSelectionMode(QAbstractItemView::SingleSelection);
    list->setHeaderLabels({QObject::tr("Manuscript"), QObject::tr("Last modified"), QObject::tr("Size")});
    list->header()->setStretchLastSection(false);
    list->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    list->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    list->header()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    layout.addWidget(list);
    const QLocale locale;
    for (const auto &entry : manuscripts) {
        const auto name = entry.name;
        const auto date = locale.toString(entry.modified.toLocalTime(), QLocale::ShortFormat);
        const auto size = entry.size >= 0 ? locale.formattedDataSize(entry.size) : QString();
        const auto title = pending(local.value(name)) ? QObject::tr("%1 (waiting to upload)").arg(name) : name;
        auto *item = new QTreeWidgetItem(list, {title, date, size});
        item->setData(0, Qt::UserRole, name);
        item->setToolTip(0, title);
    }
    auto *empty = description(layout, manuscripts.isEmpty() ? QObject::tr("There are no manuscripts in this folder.")
                                                            : QObject::tr("No manuscripts match your search."));
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Open | QDialogButtonBox::Cancel, &dialog);
    layout.addWidget(buttons);
    auto *open = buttons->button(QDialogButtonBox::Open);
    open->setDefault(true);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    QObject::connect(list, &QTreeWidget::itemActivated, &dialog, &QDialog::accept);
    auto filter = [=](const QString &query) {
        QTreeWidgetItem *first = nullptr;
        for (int i = 0; i < list->topLevelItemCount(); ++i) {
            auto *item = list->topLevelItem(i);
            const bool match = item->data(0, Qt::UserRole).toString().contains(query, Qt::CaseInsensitive);
            item->setHidden(!match);
            if (!first && match) first = item;
        }
        list->setCurrentItem(first);
        open->setEnabled(first);
        empty->setVisible(!first);
    };
    QObject::connect(find, &QLineEdit::textChanged, &dialog, filter);
    filter({});
    dialog.resize(640, 430);
    find->setFocus();
    if (dialog.exec() != QDialog::Accepted || !list->currentItem()) return {};
    const auto name = list->currentItem()->data(0, Qt::UserRole).toString();
    if (local.contains(name)) return local.value(name);
    const auto existing = workingPath(prefs, name);
    if (!existing.isEmpty() && (pending(existing) || (isOpen && isOpen(existing)))) return existing;
    const auto path = makeWorkingCopy(prefs, name, entries, true);
    if (path.isEmpty()) {
        QMessageBox::warning(parent, dialog.windowTitle(),
                             QObject::tr("Pretty Writer could not prepare a working copy. Check for duplicate filenames "
                                         "on the drive and available storage on this computer."));
        return {};
    }
    if (!runDialog(prefs, parent, QObject::tr("Downloading %1…").arg(name),
                   [path](Provider &drive, QString &error) { return loadManuscript(drive, path, error); })) return {};
    rememberCopy(prefs, path);
    return path;
}
} // namespace Cloud
