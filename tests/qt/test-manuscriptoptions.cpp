#include "backupcomparison.h"
#include "documentstore.h"
#include "manuscripteditor.h"
#include "manuscriptoptions.h"
#include "mainwindow.h"
#include "preferences.h"
#include "cloudpreferences.h"
#include <QLineEdit>
#include <QStandardItemModel>
#include <QJsonDocument>
#include <QJsonObject>
#include "prettytext.h"

#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFile>
#include <QGroupBox>
#include <QKeyEvent>
#include <QLabel>
#include <QLayout>
#include <QListWidget>
#include <QMouseEvent>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QStackedWidget>
#include <QTabWidget>
#include <QTemporaryDir>
#include <cstdlib>

namespace {
void check(bool value, const char *message)
{
    if (!value) qFatal("%s", message);
}

QByteArray read(const QString &path)
{
    QFile file(path);
    check(file.open(QIODevice::ReadOnly), "open test file for reading");
    return file.readAll();
}

void write(const QString &path, const QByteArray &bytes)
{
    QFile file(path);
    check(file.open(QIODevice::WriteOnly | QIODevice::Truncate), "open test file for editing");
    check(file.write(bytes) == bytes.size(), "write complete fixture");
}

void testDiff()
{
    using BackupDiff::compare;
    QStringList old{"a", "same", "same", "keep", "end"};
    QStringList now{"new", "same", "keep", "end", "added"};
    auto ranges = compare(old, now);
    for (auto it = ranges.crbegin(); it != ranges.crend(); ++it) {
        for (int i = 0; i < it->oldCount; ++i) old.removeAt(it->oldStart);
        for (int i = 0; i < it->newCount; ++i) old.insert(it->oldStart + i, now[it->newStart + i]);
    }
    check(old == now, "change ranges reconstruct the complete edited document");
    check(compare({}, {}).isEmpty(), "empty backups compare equal");
    QStringList large;
    for (int i = 0; i < 25092; ++i) large.append(QStringLiteral("Paragraph %1").arg(i));
    auto changed = large;
    changed[3] = "New introduction";
    changed[12546] = "Rewritten middle";
    changed.append("Coda");
    check(compare(large, changed).size() == 3, "distant edits in a full-length manuscript are separate passages");
}

QAction *command(MainWindow &window, const QString &caption)
{
    for (auto *action : window.findChildren<QAction *>()) {
        if (action->text().section(u'\t', 0, 0).remove(u'&') == caption) return action;
    }
    qFatal("Missing action: %s", qPrintable(caption));
}

void key(QWidget *widget, int key, Qt::KeyboardModifiers modifiers = {}, const QString &text = {})
{
    QKeyEvent press(QEvent::KeyPress, key, modifiers, text);
    QApplication::sendEvent(widget, &press);
    QKeyEvent release(QEvent::KeyRelease, key, modifiers, text);
    QApplication::sendEvent(widget, &release);
}

void testPortableSettings(const QTemporaryDir &directory)
{
    Preferences source(directory.filePath("first-computer.ini"));
    auto &local = source.settings();
    local.setValue("editor/live-save", false);
    local.setValue("editor/save-delay", 10);
    local.setValue("editor/cloud-save-delay", 20);
    local.setValue("editor/font-family", "A font installed on the other computer");
    local.setValue("editor/theme", "light");
    local.setValue("editor/genre-sort-by-number", true);
    local.setValue("layouts/v1/bookmarkWindow/viewMode", 1);
    local.setValue("symbols/favorites", QStringList{"U+2014"});
    local.setValue("shortcuts/save", QStringList{"Ctrl+Alt+9, C", "F22"});
    local.setValue("shortcuts/mono.copy", QStringList{});
    for (const char *name : {"session/last-document", "cloud/identity", "cloud/provider", "cloud/saveSettings",
                             "editor/maximum-writing-width", "editor/reopen-last", "editor/future-option",
                             "layouts/v1/bookmarkWindow/geometry", "search/history-v2", "commands/recent",
                             "symbols/recent", "workspace/windows", "shortcuts/extra/subkey"})
        local.setValue(name, "private value");
    const auto packed = Cloud::portableSettings(local);
    check(!packed.contains("private value"), "only portable settings are included in the cloud copy");
    check(source.saveDelay(true) == 60, "the minimum cloud interval applies even to manually edited settings");
    Preferences destination(directory.filePath("second-computer.ini"));
    auto &other = destination.settings();
    other.setValue("editor/maximum-writing-width", 431);
    other.setValue("editor/reopen-last", false);
    other.setValue("cloud/folder", "Books");
    other.setValue("shortcuts/obsolete", QStringList{"F18"});
    other.setValue("editor/spell-check", false);
    MainWindow window(destination);
    int refreshes = 0;
    destination.changed = [&] { ++refreshes; window.applyPreferences(); };
    auto record = QJsonDocument::fromJson(packed).object();
    auto values = record.value("values").toObject();
    values.insert("cloud/folder", "Other folder");
    values.insert("editor/maximum-writing-width", 100);
    values.insert("editor/reopen-last", true);
    values.insert("shortcuts/extra/subkey", "Unexpected value");
    record.insert("values", values);
    check(Cloud::applyPortableSettings(destination, QJsonDocument(record).toJson()) && refreshes == 1,
          "portable settings apply together to open windows");
    check(!destination.autoSaveEnabled() && destination.autoSaveEnabled(true) && destination.saveDelay() == 10 &&
          destination.saveDelay(true) == 60, "cloud and local save preferences are independent");
    check(other.value("editor/maximum-writing-width").toInt() == 431 && !destination.enabled("reopen-last") &&
          other.value("cloud/folder").toString() == "Books" && !other.contains("shortcuts/extra/subkey"),
          "unexpected fields cannot alter computer-specific settings");
    check(destination.enabled("spell-check") && !other.contains("shortcuts/obsolete") &&
          other.contains("shortcuts/mono.copy") && other.value("shortcuts/mono.copy").toStringList().isEmpty(),
          "restore defaults while preserving explicitly disabled shortcuts");
    check(Cloud::portableSettings(other) == packed && packed.contains("Ctrl+Alt+9, C") && packed.contains("U+2014") &&
          packed.contains("bookmarkWindow/viewMode") && packed.contains("genre-sort-by-number"),
          "shortcuts, favorite symbols and display preferences survive a round trip");
    values.insert("editor/cloud-save-delay", 59);
    values.insert("editor/save-delay", 123);
    record.insert("values", values);
    check(!Cloud::applyPortableSettings(destination, QJsonDocument(record).toJson()) &&
          !Cloud::applyPortableSettings(destination, "{}") && Cloud::portableSettings(other) == packed && refreshes == 1,
          "invalid preferences leave every existing setting intact");
}

void testSettingsTabs(const QTemporaryDir &directory)
{
    const auto first = directory.filePath("First.pretty.txt"), second = directory.filePath("Second.pretty.txt");
    const auto source = QStringLiteral("1. \"Short\" -- dash...\n3. Another\n• A bullet");
    write(first, source.toUtf8());
    write(second, "Second manuscript.");
    const auto obsolete = QByteArray("obsolete spacing");
    write(first + ".fmt", obsolete);
    const auto settingsFile = directory.filePath("tabs.ini");
    Preferences prefs(settingsFile);
    MainWindow window(prefs);
    prefs.changed = [&window] { window.applyPreferences(); };
    check(window.openDocumentInTab(first), "open first manuscript with an obsolete sidecar");
    auto *firstEditor = window.editor();
    const WritingSpacing defaults;
    check(firstEditor->writingSpacing() == defaults, "the manuscript uses application defaults");
    window.show();
    key(firstEditor, Qt::Key_Comma, Qt::ControlModifier);
    auto *dialog = window.findChild<QDialog *>("preferencesDialog");
    check(dialog && dialog->isVisible(), "the Settings shortcut opens the settings window");
    auto *tabs = dialog->findChild<QTabWidget *>();
    check(tabs->count() == 5 && tabs->tabText(0).remove('&') == "Writing" &&
          tabs->tabText(1).remove('&') == "Terms" && tabs->tabText(2).remove('&') == "Generic mode" &&
          tabs->tabText(3).remove('&') == "Crumb mode", "the mode tabs follow Writing and Terms");
    auto *buttons = dialog->findChild<QDialogButtonBox *>();
    check(buttons->button(QDialogButtonBox::Close)->isVisible() &&
          !buttons->button(QDialogButtonBox::Apply)->isVisible(), "Writing keeps its immediate settings");
    auto *interval = tabs->widget(0)->findChild<QSpinBox *>("liveSaveInterval");
    auto *saving = interval ? qobject_cast<QGroupBox *>(interval->parentWidget()->parentWidget()) : nullptr;
    QCheckBox *live = nullptr;
    if (saving)
        for (auto *option : saving->findChildren<QCheckBox *>())
            if (option->text().remove(u'&') == "Automatically save local manuscripts") live = option;
    check(live && saving->layout()->indexOf(interval->parentWidget()) == saving->layout()->indexOf(live) + 1,
          "the interval is immediately below its live-save switch in the same group");
    const bool liveOn = live->isChecked();
    live->setChecked(false);
    check(!interval->isEnabled(), "the interval is inactive with live saving off");
    live->setChecked(true);
    check(interval->isEnabled() && interval->mapTo(saving, QPoint()).y() > live->mapTo(saving, QPoint()).y(),
          "the active interval is visible beneath live saving");
    live->setChecked(liveOn);
    auto *cloud = tabs->widget(0)->findChild<QCheckBox *>("cloudLiveSave");
    auto *cloudInterval = tabs->widget(0)->findChild<QSpinBox *>("cloudSaveInterval");
    check(cloud && cloudInterval && cloud->isChecked() && cloudInterval->minimum() == 60 &&
          interval->minimum() == 1 && cloudInterval->value() == 300 && interval->value() == 300,
          "automatic saves start at five minutes with a one-minute minimum in the cloud");
    auto *localWarning = saving->findChild<QLabel *>("localIntervalError");
    auto *cloudWarning = saving->findChild<QLabel *>("cloudIntervalError");
    check(localWarning && cloudWarning, "both interval warnings belong to Saving and startup");
    dialog->resize(dialog->minimumWidth(), 1);
    QApplication::processEvents();
    const int minimumHeight = dialog->height();
    localWarning->show();
    cloudWarning->show();
    QApplication::processEvents();
    check(dialog->height() == minimumHeight, "a short saved window already has space for both warnings");
    for (auto *warning : {localWarning, cloudWarning}) {
        check(warning->height() >= warning->heightForWidth(warning->width()) &&
              saving->rect().contains(warning->geometry()), "the entire interval warning fits at minimum size");
        warning->hide();
    }
    cloud->setChecked(false);
    check(!cloudInterval->isEnabled() && interval->isEnabled() && !prefs.autoSaveEnabled(true),
          "turning off cloud saves leaves local saves enabled");
    cloud->setChecked(true);
    interval->setValue(12);
    cloudInterval->setValue(45);
    check(prefs.saveDelay(true) == 60 && prefs.saveDelay() == 12, "cloud saves never use the local interval");
    cloudInterval->setValue(90);
    check(Preferences(settingsFile).saveDelay(true) == 90, "the cloud interval persists");
    tabs->setCurrentIndex(4);
    auto *page = tabs->currentWidget();
    auto *provider = page->findChild<QComboBox *>("cloudProvider");
    auto *folder = page->findChild<QLineEdit *>("cloudFolder");
    auto *saveSettings = page->findChild<QCheckBox *>("cloudSaveSettings");
    auto *connect = page->findChild<QPushButton *>("cloudConnect");
    check(tabs->tabText(4).remove('&') == "Cloud Storage" && provider && folder && connect &&
          saveSettings && !saveSettings->isChecked() && provider->currentText() == "Google Drive" &&
          provider->itemText(1) == "Proton Drive" && folder->text() == "Pretty Writer",
          "new installations leave cloud storage and settings transfer off");
#ifdef Q_OS_OPENBSD
    check(!provider->model()->flags(provider->model()->index(1, 0)).testFlag(Qt::ItemIsEnabled),
          "OpenBSD displays Proton Drive but prevents selection");
#endif
    folder->clear();
    check(!connect->isEnabled(), "the manuscript folder is required");
    folder->setText("Writing/Novels");
    check(connect->isEnabled() && !prefs.settings().value("cloud/connected").toBool() &&
          !prefs.settings().value("cloud/busy").toBool() && prefs.settings().value("cloud/folder") == "Writing/Novels",
          "typing the folder saves text without starting a connection");
    check(prefs.isEditing() && !Cloud::applyPortableSettings(prefs, Cloud::portableSettings(prefs.settings())),
          "a delayed download cannot overwrite edits in the open settings dialog");
    tabs->setCurrentIndex(0);
    auto *generic = tabs->widget(2), *crumb = tabs->widget(3);
    auto *tabWidth = tabs->widget(0)->findChild<QSpinBox *>("tabWidthColumns");
    auto *codeSize = tabs->widget(0)->findChild<QSpinBox *>("prettyTextSize");
    auto *margin = generic->findChild<QSpinBox *>("genericGapPercent");
    check(tabWidth && tabWidth->accessibleDescription().contains("tab stops") &&
          codeSize && codeSize->accessibleDescription().contains("browser") &&
          margin && margin->accessibleDescription().contains("blank line heights"),
          "Settings explains which program controls exported tabs, block sizes and paragraph spacing");
    auto setting = [](QWidget *page, const QString &caption) {
        for (auto *option : page->findChildren<QCheckBox *>())
            if (option->text().remove(u'&') == caption) return option;
        qFatal("Missing setting %s", qPrintable(caption));
    };
    auto *punctuation = setting(tabs->widget(0), "Use smart punctuation");
    punctuation->setChecked(false);
    setting(generic, "Smart lists")->setChecked(false);
    check(generic->findChildren<QSpinBox *>().size() == 4 && crumb->findChildren<QSpinBox *>().size() == 1,
          "Generic has three blank-line heights and a paragraph margin, and Crumb has one paragraph gap");
    auto *before = generic->findChild<QSpinBox *>("beforeTitlePercent");
    auto *after = generic->findChild<QSpinBox *>("afterTitlePercent");
    auto *blank = generic->findChild<QSpinBox *>("blankLinePercent");
    auto *gap = crumb->findChild<QSpinBox *>("crumbGapPercent");
    check(before && after && blank && gap && before->value() == 60 && after->value() == 60 &&
          blank->value() == 60 && gap->value() == 25, "all percentage fields have their factory values");
    for (auto *field : {before, after, blank, gap})
        check(field->suffix() == "%" && !field->accessibleName().isEmpty(), "each height identifies its unit");
    tabs->setCurrentIndex(2);
    auto *automatic = generic->findChild<QCheckBox *>("autoBlankAfterParagraph");
    check(automatic && automatic->isChecked(), "Generic Enter defaults to one intervening real blank");
    check(generic->findChildren<QGroupBox *>().isEmpty() && crumb->findChildren<QGroupBox *>().isEmpty(),
          "mode settings have no local manuscript controls");
    before->setValue(35);
    after->setValue(70);
    blank->setValue(45);
    automatic->setChecked(false);
    tabs->setCurrentIndex(3);
    gap->setValue(10);
    check(firstEditor->writingSpacing() == defaults, "Apply stages the mode settings");
    check(window.openDocumentInTab(second), "open a second manuscript with a pending settings edit");
    auto *secondEditor = window.editor();
    buttons->button(QDialogButtonBox::Apply)->click();
    WritingSpacing expected;
    expected.titles.height = {35, 70};
    expected.blankHeight = 45;
    expected.autoBlank = false;
    expected.crumbGap = 10;
    check(prefs.writingSpacing() == expected && firstEditor->writingSpacing() == expected &&
          secondEditor->writingSpacing() == expected && Preferences(settingsFile).writingSpacing() == expected,
          "Apply updates both open files and persists the app preferences");
    check(!prefs.enabled("smart-punctuation") && !prefs.enabled("smart-lists") &&
          firstEditor->manuscriptText() == source, "Turning off smart punctuation and smart lists preserves existing text");
    punctuation->setChecked(true);
    check(read(first + ".fmt") == obsolete && !QFile::exists(second + ".fmt"),
          "app preferences leave file companions alone");
    gap->setValue(19);
    buttons->button(QDialogButtonBox::Cancel)->click();
    QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    check(prefs.writingSpacing() == expected, "Cancel keeps the applied settings");
    command(window, "Settings…")->trigger();
    dialog = window.findChild<QDialog *>("preferencesDialog");
    tabs = dialog->findChild<QTabWidget *>();
    for (int page : {2, 3}) {
        tabs->setCurrentIndex(page);
        tabs->currentWidget()->findChild<QPushButton *>()->click();
    }
    dialog->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
    check(prefs.writingSpacing() == defaults && firstEditor->writingSpacing() == defaults &&
          secondEditor->writingSpacing() == defaults, "both mode pages restore the factory settings");
    check(prefs.enabled("smart-punctuation") && prefs.enabled("smart-lists") &&
          firstEditor->manuscriptText() == source && read(first) == source.toUtf8(),
          "Turning on automatic punctuation and numbering leaves the manuscript and its saved copy intact");
}

void testEmphasisControls(const QTemporaryDir &directory)
{
    Preferences prefs(directory.filePath("emphasis.ini"));
    MainWindow window(prefs);
    window.resize(1600, 640);
    window.show();
    window.activateWindow();
    auto *editor = window.editor();
    editor->setFocus();
    QApplication::processEvents();
    auto *bold = window.findChild<QCheckBox *>("explicitBold");
    auto *italic = window.findChild<QCheckBox *>("explicitItalic");
    auto *styles = window.findChild<QComboBox *>("lineStyle");
    check(bold && italic && italic->isVisible() && italic->text() == "I" && italic->font().italic() &&
          bold->font().bold() && italic->accessibleName() == "Italics", "both emphasis controls are visible and labeled");
    check(bold->mapTo(&window, bold->rect().topRight()).x() < italic->mapTo(&window, QPoint()).x() &&
          italic->mapTo(&window, italic->rect().topRight()).x() < styles->mapTo(&window, QPoint()).x(),
          "the italic checkbox follows bold with space before Style");
    auto *boldAction = command(window, "Bold"), *italicAction = command(window, "Italics");
    italic->setFocus(Qt::MouseFocusReason);
    check(italic->hasFocus(), "the italic control is keyboard-focusable");
    const QPoint click(8, italic->rect().center().y());
    const QPoint global = italic->mapToGlobal(click);
    QMouseEvent press(QEvent::MouseButtonPress, click, global, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(italic, &press);
    QMouseEvent release(QEvent::MouseButtonRelease, click, global, Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
    QApplication::sendEvent(italic, &release);
    check(italic->isChecked() && italicAction->isChecked() && !bold->isChecked() && editor->hasFocus(),
          "the italic checkbox toggles the next character and returns focus to the manuscript");
    key(editor, Qt::Key_B, Qt::ControlModifier);
    check(bold->isChecked() && boldAction->isChecked() && italic->isChecked(), "bold and italics can be enabled together");
    key(editor, Qt::Key_X, {}, "x");
    key(editor, Qt::Key_K, Qt::ControlModifier);
    check(!italic->isChecked() && !italicAction->isChecked() && bold->isChecked(),
          "Ctrl+K immediately updates the checkbox without clearing bold");
    key(editor, Qt::Key_Y, {}, "y");
    auto parsed = PrettyText::analyze(editor->manuscriptText(), true);
    check(parsed.words == "xy" && parsed.styles[0] == (PrettyText::Bold | PrettyText::Italic) &&
          parsed.styles[1] == PrettyText::Bold, "typed letters receive the independently selected styles");
    const QString mixed = QStringLiteral("◂Bold ◃both▹▸ and ◃italic▹\nPlain");
    editor->loadText(mixed);
    editor->selectAll();
    check(bold->checkState() == Qt::PartiallyChecked && italic->checkState() == Qt::PartiallyChecked,
          "a multiline selection reports each mixed style independently");
    italic->click();
    check(italic->checkState() == Qt::Checked && italicAction->isChecked() && bold->checkState() == Qt::PartiallyChecked,
          "one click makes the mixed selection italic and keeps the existing bold range");
    editor->undo();
    check(editor->manuscriptText() == mixed, "one Undo restores the whole multi-paragraph emphasis edit");
    editor->loadText("selection");
    editor->selectAll();
    italicAction->trigger();
    check(editor->manuscriptText() == QStringLiteral("◃selection▹") && italic->isChecked(), "the Format menu updates the checkbox");
    key(editor, Qt::Key_K, Qt::ControlModifier);
    check(editor->manuscriptText() == "selection" && !italic->isChecked(), "the shortcut removes italics from a selection");
    auto *raw = command(window, "Pretty Text");
    raw->trigger();
    check(!italic->isEnabled() && !bold->isEnabled() && !italicAction->isEnabled(), "raw mode disables both controls and the menu");
    key(editor, Qt::Key_K, Qt::ControlModifier);
    check(editor->manuscriptText() == "selection", "the raw-mode shortcut does not modify the source");
    command(window, "Writing View")->trigger();
    editor->loadText(PrettyText::rule() + "\nBody");
    editor->jumpTo(editor->document()->lastBlock().position(), false);
    editor->jumpTo(0, false);
    check(!italic->isEnabled() && !bold->isEnabled(), "a rule without a text selection disables emphasis");
    editor->jumpTo(editor->document()->lastBlock().position(), false);
    check(italic->isEnabled() && bold->isEnabled() && boldAction->isEnabled(), "prose always supports emphasis");
    for (auto *action : window.findChildren<QAction*>())
        check(!action->text().startsWith("Manuscript settings"), "the obsolete per-file dialogue switch is absent");
}
}

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    testDiff();
    QTemporaryDir directory;
    check(directory.isValid(), "create manuscript directory");
    testPortableSettings(directory);
    testSettingsTabs(directory);
    testEmphasisControls(directory);
    const QString path = directory.filePath("Novel.pretty.txt");
    const QByteArray initial = "Opening\nA paragraph.\n";
    write(path, initial);
    DocumentStore store;
    ManuscriptEditor editor;
    ManuscriptOptions options(&editor, &store, &editor);
    QString text, error;
    check(store.open(path, true, &text, &error), "open manuscript with a startup backup");
    editor.loadText(text);
    for (const char *suffix : {".config", ".conf", ".fmt"})
        check(!QFile::exists(path + suffix), "opening a manuscript creates no configuration companion");
    const QByteArray unrelated("literal-guillemets=true\nfuture-setting=keep\n");
    write(path + ".config", unrelated);
    Preferences prefs(directory.filePath("app-settings.ini"));
    MainWindow reopened(prefs);
    check(reopened.loadDocument(path), "open a manuscript beside a retired configuration file");
    auto *current = reopened.editor();
    current->loadText("━ Explicit. ━\n◂word▸ and «literal»");
    check(current->model().paragraphRole(0) == ParagraphRole::DocumentTitle,
          "an explicit v2 title uses its manuscript marks");
    current->moveCursor(QTextCursor::End);
    auto passage = current->textCursor();
    passage.movePosition(QTextCursor::StartOfBlock, QTextCursor::KeepAnchor);
    current->setTextCursor(passage);
    check(current->selectionText() == QStringLiteral("word and «literal»"),
          "retired configuration cannot change v2 emphasis or ordinary punctuation");
    reopened.newTab();
    check(read(path + ".config") == unrelated && !QFile::exists(path + ".conf") && !QFile::exists(path + ".fmt"),
          "changing tabs preserves unrelated neighboring files");
    editor.loadText("\n====\nBody.");
    options.setLineStyle(0);
    check(editor.manuscriptText() == "\n====\nBody.", "Regular Text preserves a literal marker after a blank line");
    editor.loadText("Opening\nA revised paragraph.\n");
    options.showBackupComparison();
    auto *comparison = editor.findChild<QDialog *>("backupComparisonDialog");
    check(comparison && comparison->findChild<QListWidget *>("backupChanges")->count() == 1, "dialog shows the changed passage");
    const auto panes = comparison->findChildren<QPlainTextEdit *>();
    check(panes.size() == 2 && panes[0]->isReadOnly() && panes[1]->isReadOnly(), "comparison panes are read-only");
    check(read(store.backupPath()) == initial && read(path) == initial, "comparison preserves both files");
    return EXIT_SUCCESS;
}
