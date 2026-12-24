#include "mainwindow.h"
#include "commandshortcuts.h"
#include "manuscripteditor.h"
#include "preferences.h"

#include <QApplication>
#include <QComboBox>
#include <QClipboard>
#include <QListView>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFile>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPushButton>
#include <QTemporaryDir>
#include <QTextBrowser>
#include <QTextTable>
#include <QTimer>
#include <QTreeWidget>
#include <cstdio>
#include <cstdlib>

namespace {
void require(bool condition, const char *description)
{
    if (!condition) { std::fprintf(stderr, "Shortcut check failed: %s\n", description); std::exit(1); }
}
void key(QWidget *target, Qt::Key key, Qt::KeyboardModifiers mods = {}, const QString &text = {})
{
    QKeyEvent press(QEvent::KeyPress, key, mods, text);
    QApplication::sendEvent(target, &press);
    QKeyEvent release(QEvent::KeyRelease, key, mods, text);
    QApplication::sendEvent(target, &release);
}
QPushButton *button(QWidget *owner, const char *id)
{
    auto *result = owner->findChild<QPushButton *>(id);
    require(result, id);
    return result;
}
QTreeWidgetItem *row(QTreeWidget *list, const QString &id)
{
    for (int i = 0; i < list->topLevelItemCount(); ++i)
        if (list->topLevelItem(i)->data(0, Qt::UserRole).toString() == id) return list->topLevelItem(i);
    std::fprintf(stderr, "Missing shortcut row %s\n", qPrintable(id));
    std::exit(1);
}
QAction *action(MainWindow &window, const QString &id)
{
    for (auto *a : window.findChildren<QAction *>())
        if (a->property("writerCommand") == id) return a;
    return nullptr;
}
void record(QDialog *editor, const char *control, const QList<QKeyCombination> &steps, bool conflict = false)
{
    QTimer::singleShot(0, editor, [=] {
        auto *capture = editor->findChild<QDialog *>("shortcutRecorder");
        require(capture && capture->isVisible(), "recorder opens");
        auto *field = capture->findChild<QLabel *>("shortcutPreview");
        for (int i = 0; i < steps.size(); ++i) {
            if (i) button(capture, "shortcutAddStep")->click();
            key(field, steps[i].key(), steps[i].keyboardModifiers());
        }
        if (conflict) QTimer::singleShot(0, editor, [editor] {
            auto *box = editor->findChild<QMessageBox *>("shortcutConflict");
            require(box && box->text().contains("Title 2") && box->text().contains("Title 3"),
                    "prefix conflict lists all affected commands");
            for (auto *b : box->buttons()) if (b->text() == "Reassign") { b->click(); return; }
            require(false, "conflict offers Reassign");
        });
        button(capture, "useShortcut")->click();
    });
    button(editor, control)->click();
}

void offlineShortcutLabels(MainWindow &window, CommandShortcuts &registry)
{
    const auto original = registry.active();
    auto edited = original;
    const auto bind = [&](const char *id, Qt::Key key) { edited[id] = {QKeySequence(key)}; };
    bind("commandPalette", Qt::Key_F23);
    bind("nextTitle", Qt::Key_F24);
    bind("cw-search-recent", Qt::Key_F25);
    bind("insert-tab", Qt::Key_F26);
    bind("table-next-cell", Qt::Key_F27);
    bind("paragraph-break", Qt::Key_F28);
    bind("activate-find-field", Qt::Key_F29);
    bind("movement-word-back", Qt::Key_F30);
    bind("open-title", Qt::Key_F31);
    bind("save", Qt::Key_Bar);
    require(registry.apply(edited), "apply focus-specific shortcuts for Help");

    auto *command = action(window, "pretty-writer-help");
    require(command, "Help command is in the registry");
    command->trigger();
    auto *help = window.findChild<QDialog *>("helpBrowser");
    auto *contents = help->findChild<QListWidget *>();
    auto *reader = help->findChild<QTextBrowser *>();
    const auto read = [&](const char *name) {
        const auto entries = contents->findItems(name, Qt::MatchExactly);
        require(entries.size() == 1, name);
        contents->setCurrentItem(entries.front());
        return reader->toPlainText();
    };
    const auto checkTopic = [&](const char *name, const QStringList &expect, const QStringList &absent = {}) {
        const auto actual = read(name);
        const auto check = [&](const QString &value, bool wanted) {
            if (actual.contains(value) == wanted) return;
            std::fprintf(stderr, "Shortcut Help mismatch with Qt %s (%s, %s) in topic [%s].\n"
                         "%s [%s]\nRendered topic:\n%s\n",
                         qVersion(), qPrintable(QGuiApplication::platformName()), qPrintable(QLocale().name()),
                         name, wanted ? "Expected" : "Unexpected", qPrintable(value), qPrintable(actual));
            std::exit(1);
        };
        for (const auto &value : expect) check(value, true);
        for (const auto &value : absent) check(value, false);
    };
    const auto keyFor = [&](const char *id) { return registry.hint(id); };
    require(registry.active().value("save") == CommandShortcuts::Bindings{QKeySequence(Qt::Key_Bar)} &&
            !keyFor("save").isEmpty(), "the physical Bar key has a native display label");
    checkTopic("Write and save a manuscript",
               {"Press " + keyFor("paragraph-break") + " for the next one",
                "Press " + keyFor("save") + " to name and save", "Harbor.v2.pretty.txt"});
    checkTopic("Keyboard shortcuts",
               {keyFor("cw-search-recent") + " opens Recent Searches", keyFor("nextTitle") + " goes to the next title",
                "Ctrl+Shift+K, B", "Tab, Enter, and Escape"});
    checkTopic("Find and replace", {keyFor("activate-find-field"), keyFor("cw-search-recent")}, {keyFor("nextTitle")});
    checkTopic("Tables", {keyFor("table-next-cell") + " and " + keyFor("table-previous-cell")});
    checkTopic("Spaces, tabs, and the end of the manuscript", {keyFor("insert-tab") + " outside a table"});
    checkTopic("Paragraph spacing, tabs, and lists", {"Tab width (columns)"});
    checkTopic("Hyperlinks", {"Enter a web address"});
    checkTopic("Right-click menu", {"Shift+F10", "Edit Image", "Remove Hyperlink"});
    checkTopic("Command Palette", {keyFor("commandPalette"), "column width", "monospace"}, {"Ctrl+Shift+P"});
    const auto saveCell = keyFor("save") + " / " + keyFor("save-as");
    checkTopic("Writing and navigation", {saveCell, "Save / Save As", keyFor("commandPalette"), "Shift+F10"});
    auto description = reader->document()->find("Save / Save As");
    auto *table = description.currentTable();
    require(table && table->columns() == 2 && table->cellAt(description).column() == 1,
            "a rebound Bar does not divide the shortcut table");
    const auto cell = table->cellAt(table->cellAt(description).row(), 0);
    auto value = cell.firstCursorPosition();
    value.setPosition(cell.lastCursorPosition().position(), QTextCursor::KeepAnchor);
    if (value.selectedText() != saveCell) {
        std::fprintf(stderr, "Qt %s: shortcut cell expected [%s], got [%s]\n", qVersion(),
                     qPrintable(saveCell), qPrintable(value.selectedText()));
        std::exit(1);
    }
    checkTopic("From a page of notes to a whole book", {"the B and I checkboxes"});

    auto link = reader->document()->find("All current keyboard shortcuts");
    require(!link.isNull() && link.charFormat().anchorHref() == "#current-keyboard-shortcuts",
            "the topic links to the live command reference");
    reader->anchorClicked(QUrl(link.charFormat().anchorHref()));
    require(contents->currentItem()->text() == "Current Keyboard Shortcuts" &&
            reader->toPlainText().contains(keyFor("cw-search-recent")), "Help opens the live reference inside the application");
    read("Write and save a manuscript");
    bind("paragraph-break", Qt::Key_F32);
    require(registry.apply(edited), "apply a new paragraph binding with Help open");
    require(reader->toPlainText().contains("Press " + keyFor("paragraph-break") + " for the next one"),
            qPrintable("Open Help did not refresh after remapping: " + reader->toPlainText()));

    require(registry.adjustText("Enter a color such as #6688B0.", ShortcutContext::Prose)
                == "Enter a color such as #6688B0.", "an instructional verb is never treated as a key");
    const QString literal = "A document (the Tab key) named A.pretty.txt also mentions f ().";
    require(registry.adjustText(literal, ShortcutContext::Prose) == literal, "ordinary hint text is preserved exactly");
    require(registry.adjustText("<b>Enter or Ctrl+Enter</b> — Go to the selected title", ShortcutContext::Titles)
                == "<b>" + keyFor("open-title") + "</b> — Go to the selected title", "a hint shows a rebound pair of alternates once");
    help->close();
    QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    require(registry.apply(original), "restore this test's bindings");
}
}

int main(int argc, char **argv)
{
#ifdef Q_OS_MACOS
    QApplication::setAttribute(Qt::AA_MacDontSwapCtrlAndMeta);
#endif
    QApplication app(argc, argv);
    QTemporaryDir tmp;
    Preferences prefs(tmp.filePath("settings.ini"));
    MainWindow first(prefs), second(prefs);
    first.setAttribute(Qt::WA_DeleteOnClose, false);
    second.setAttribute(Qt::WA_DeleteOnClose, false);
    first.activateManuscript(false);
    first.editor()->loadText("Book\nWords");
    second.editor()->loadText("Book\nMore");
    first.editor()->moveCursor(QTextCursor::End);
    second.editor()->moveCursor(QTextCursor::End);
    app.processEvents();
    CommandShortcuts *registry = nullptr;
    for (auto *child : first.children())
        if (auto *commands = dynamic_cast<CommandShortcuts *>(child)) registry = commands;
    require(registry, "main window owns its shortcut registry");
    offlineShortcutLabels(first, *registry);
    for (const auto &command : registry->commands())
        for (int i = 0; i < command.defaults.size(); ++i)
            require(registry->conflicts(registry->active(), {command.id, i}, command.defaults[i]).isEmpty(),
                    qPrintable("overlapping factory binding for " + command.name));
    auto *menus = first.findChild<QMenuBar *>("manuscriptMenuBar");
    const auto symbol = registry->commands().value("insert-symbol");
    require(symbol.name == "Symbol…" && symbol.menuPath == "Insert" && symbol.actions.size() == 1,
            "the palette and shortcut editor use the same Insert menu entry for Symbol");
    for (auto *entry : menus->actions()) {
        const auto actions = entry->menu()->actions();
        const auto name = entry->text().remove('&');
        if (name == "Insert")
            require(actions.size() > 2 && actions.last() == symbol.actions.first() &&
                    actions.at(actions.size() - 2)->isSeparator(), "Symbol follows the final Insert divider");
        if (name == "Edit")
            require(!actions.contains(symbol.actions.first()) && !actions.last()->isSeparator(),
                    "Edit has no Symbol entry or trailing divider");
    }
    QStringList editors;
    for (auto *entry : menus->actions()) for (auto *command : entry->menu()->actions())
        if (command->property("writerCommand") == "keyboard-shortcuts") editors << entry->text().remove('&');
    require(editors.contains("Settings") && editors.contains("Help"), "both menus open the editor");

    first.editor()->loadText("─ First ─\nText\n─ Second ─");
    first.editor()->jumpTo(first.editor()->document()->findBlockByNumber(1).position(), false);
    key(first.editor(), Qt::Key_F, Qt::ControlModifier);
    auto *query = first.findChild<QLineEdit *>("cw-find");
    auto *recent = first.findChild<QListView *>("cw-recent-list");
    require(query && query->isVisible(), "Find opens from the manuscript");
    query->setFocus();
    key(query, Qt::Key_Down, Qt::AltModifier);
    require(recent->isVisible(), "Alt+Down in Find opens recent searches");
    key(recent, Qt::Key_Escape);
    first.editor()->setFocus();
    key(first.editor(), Qt::Key_Down, Qt::AltModifier);
    require(first.editor()->textCursor().blockNumber() == 2 && query->isVisible() && !recent->isVisible(),
            "Alt+Down in manuscript visits a title while Find remains open");
    key(first.editor(), Qt::Key_Escape);
    first.editor()->loadText("Book\nWords");
    first.editor()->moveCursor(QTextCursor::End);
    key(first.editor(), Qt::Key_F1);
    auto *dialog = first.findChild<QDialog *>("shortcutHelp");
    require(dialog && dialog->isVisible(), "F1 opens shortcut editor");
    auto *list = dialog->findChild<QTreeWidget *>("shortcutTable");
    auto *symbolRow = row(list, "insert-symbol");
    require(symbolRow->text(0) == "Symbol…" && symbolRow->toolTip(0) == "Insert → Symbol…",
            "Keyboard Shortcuts shows Symbol in the Insert menu");
    const auto label = [](const QString &portable) {
        return CommandShortcuts::display(QKeySequence::fromString(portable, QKeySequence::PortableText));
    };
    auto *style = row(list, "title-1");
    require(style->text(2) == label("Ctrl+Shift+K, 1"), "style has a factory binding");
    require(row(list, "nextTitle")->text(1) == label("Alt+Down") && row(list, "cw-search-recent")->text(1) == label("Alt+Down")
            && row(list, "nextTitle")->text(3) != row(list, "cw-search-recent")->text(3),
            "Find and manuscript use the same shortcut in distinct contexts");
    for (const char *id : {"tableInsert","tableAddRow","tableDeleteRow","tableAddColumn","tableDeleteColumn",
                          "tableStyle","tableWidth","tableColumnWidth","tableConvert","tableDelete"})
        require(!row(list, id)->text(2).isEmpty(), "every Table command has a factory binding");
    list->setCurrentItem(style);
    record(dialog, "replaceShortcut", {Qt::Key_F12});
    require(action(first, "title-1")->shortcut() != QKeySequence(Qt::Key_F12), "recording stages a binding");
    button(dialog, "applyShortcuts")->click();
    require(action(first, "title-1")->shortcut() == QKeySequence(Qt::Key_F12) &&
            action(second, "title-1")->shortcut() == QKeySequence(Qt::Key_F12), "Apply updates both windows");
    auto *combo = first.findChild<QComboBox *>("lineStyle");
    require(combo->itemData(combo->findData(1), Qt::UserRole + 1) == "F12" &&
            combo->itemText(combo->findData(1)) == "Title 1", "only the popup has a shortcut label");
    require(action(first, "title-1")->toolTip().contains("F12"), "menu hint follows current assignment");
    key(second.editor(), Qt::Key_F12);
    require(second.editor()->model().headingLevel(second.editor()->textCursor().blockNumber()) == 1, "new key changes the active manuscript");

    list->setCurrentItem(row(list, "go-back"));
    record(dialog, "replaceShortcut", {Qt::Key_F11});
    require(row(list, "go-back")->child(0)->text(1) == label("Alt+Left"), "replacement preserves alternate");
    list->setCurrentItem(row(list, "statistics-copy"));
    record(dialog, "replaceShortcut", {Qt::Key_F11});
    record(dialog, "findByShortcut", {Qt::Key_F11});
    require(!row(list,"go-back")->isHidden() && !row(list,"statistics-copy")->isHidden() && row(list,"bold")->isHidden(),
            "pressing a key finds all commands assigned in distinct contexts");
    button(dialog,"clearShortcutFilter")->click();
    require(!row(list,"bold")->isHidden(), "shortcut lookup can be cleared without typing a query");
    auto *commandSearch = dialog->findChild<QLineEdit *>("shortcutSearch");
    commandSearch->setText("Title");
    require(!row(list,"title-1")->isHidden() && row(list,"statistics-copy")->isHidden(), "search by command name");
    commandSearch->clear();
    list->setCurrentItem(row(list, "title-1"));
    record(dialog, "addAlternate", {Qt::Key_F14, Qt::Key_Tab, Qt::Key_Return, Qt::Key_Escape});
    require(row(list, "title-1")->child(0)->text(1) == label("F14, Tab, Return, Esc"), "recorder accepts four steps and control keys");

    list->setCurrentItem(row(list, "bold"));
    record(dialog, "replaceShortcut", {Qt::Key_B});
    require(dialog->findChild<QLabel *>("shortcutStatus")->text().contains("Pressing B"), "ordinary typing warning");
    button(dialog, "applyShortcuts")->click();
    require(action(first, "title-1")->toolTip().contains(label("F14, Tab, Return, Esc")) && action(first,"title-1")->text().endsWith("F12"),
            "hints show alternates while menus show the preferred binding");
    key(first.editor(), Qt::Key_F14);
    require(first.findChild<QLabel *>("documentStatus")->text().contains(label("Tab")), "prefix prompt uses the next assigned step");
    key(first.editor(), Qt::Key_Tab);
    key(first.editor(), Qt::Key_Return);
    key(first.editor(), Qt::Key_Escape);
    require(first.editor()->model().headingLevel(first.editor()->textCursor().blockNumber()) == 1,
            "four recorded steps execute and the final assigned Escape is usable");
    first.editor()->loadText("Book\nWords");
    first.editor()->moveCursor(QTextCursor::End);
    const auto text = first.editor()->manuscriptText();
    key(first.editor(), Qt::Key_B, {}, "b");
    require(first.editor()->manuscriptText() == text && action(first,"bold")->isChecked(), "assigned printable key runs the command");
    key(first.editor(), Qt::Key_B, Qt::ControlModifier);
    require(action(first,"bold")->isChecked(), "former hardcoded Ctrl+B no longer toggles bold");
    key(first.editor(), Qt::Key_B, {}, "b");
    auto *changed = dialog->findChild<QComboBox *>("shortcutFilter");
    list->setCurrentItem(row(list, "movement-phrase-next"));
    record(dialog, "replaceShortcut", {Qt::Key_F16});
    button(dialog, "applyShortcuts")->click();
    first.editor()->loadText("Start and target");
    first.editor()->moveCursor(QTextCursor::Start);
    key(first.editor(), Qt::Key_Space, Qt::ControlModifier);
    key(first.editor(), Qt::Key_Q, {}, "q");
    require(first.editor()->awaitingViMovement(), "a displaced movement command no longer selects its old operation");
    key(first.editor(), Qt::Key_F16);
    for (const auto letter : QString("target"))
        key(first.editor(), Qt::Key(letter.toUpper().unicode()), {}, QString(letter));
    key(first.editor(), Qt::Key_Return);
    require(first.editor()->textCursor().selectedText() == "Start and target" && !first.editor()->viSelectionActive(),
            "a rebound movement reads subsequent letters as a literal phrase");
    changed->setCurrentIndex(1);
    require(!row(list,"bold")->isHidden() && row(list,"nextTitle")->isHidden(), "Changed filter follows staged state");
    changed->setCurrentIndex(0);
    list->setCurrentItem(row(list,"bold"));
    record(dialog,"replaceShortcut",{QKeyCombination(Qt::ControlModifier | Qt::ShiftModifier, Qt::Key_K)},true);
    require(row(list,"title-2")->text(1).isEmpty() && row(list,"title-1")->text(1) == "F12", "reassignment clears only overlapping bindings");
    changed->setCurrentIndex(2);
    require(!row(list,"title-2")->isHidden() && row(list,"title-1")->isHidden(), "Unassigned filter honors alternates");
    changed->setCurrentIndex(0);
    list->setCurrentItem(row(list,"title-2"));
    for (bool reassign : {false, true}) {
        QTimer::singleShot(0, dialog, [dialog, reassign] {
            auto *box = dialog->findChild<QMessageBox *>("shortcutConflict");
            require(box && box->text().contains("Bold"), "Restore Default checks a shorter conflicting prefix");
            for (auto *b : box->buttons())
                if (b->text() == (reassign ? "Reassign" : "Choose Another")) { b->click(); return; }
            require(false, "both conflict choices are available");
        });
        button(dialog,"restoreShortcut")->click();
        require(row(list,"title-2")->text(1).isEmpty() != reassign, "Restore Default honors the conflict choice");
    }
    list->setCurrentItem(row(list,"keyboard-shortcuts"));
    record(dialog,"replaceShortcut",{Qt::Key_F15});
    list->setCurrentItem(row(list,"title-1")->child(0));
    button(dialog,"clearShortcut")->click();
    list->setCurrentItem(row(list,"title-1"));
    button(dialog,"clearShortcut")->click();
    button(dialog,"applyShortcuts")->click();
    require(combo->itemData(combo->findData(1),Qt::UserRole+1).toString().isEmpty() && !action(first,"title-1")->text().contains('\t'),
            "clearing last binding removes menu and popup labels");
    QTimer::singleShot(0, dialog, [dialog] {
        auto *box = dialog->findChild<QMessageBox *>("restoreAllConfirmation");
        require(box && box->text().contains("command"), "reset reports affected count");
        for (auto *b : box->buttons()) if (b->text() == "Restore All Defaults") { b->click(); return; }
        require(false,"restore button");
    });
    button(dialog,"restoreAllShortcuts")->click();
    require(row(list,"title-2")->text(1) == row(list,"title-2")->text(2), "factory defaults restored in draft");
    dialog->reject();
    require(action(first,"title-1")->shortcut().isEmpty(), "Cancel discards draft reset");
    key(first.editor(), Qt::Key_I, Qt::ControlModifier | Qt::ShiftModifier);
    auto *statistics = first.findChild<QDialog *>("statisticsDialog");
    require(statistics && statistics->isVisible(), "open a dialog with a previously fixed shortcut");
    QApplication::clipboard()->setText("sentinel");
    key(statistics, Qt::Key_F11);
    require(QApplication::clipboard()->text() != "sentinel", "the dialog dispatches its reassigned binding");
    QApplication::clipboard()->setText("unchanged");
    key(statistics, Qt::Key_C, Qt::ControlModifier);
    require(QApplication::clipboard()->text() == "unchanged", "the displaced native dialog shortcut stays cleared");
    statistics->close();
    QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    key(first.editor(), Qt::Key_F1);
    require(!first.findChild<QDialog *>("shortcutHelp"), "the old editor-opening shortcut is released");
    key(first.editor(), Qt::Key_F15);
    auto *reopenedEditor = first.findChild<QDialog *>("shortcutHelp");
    require(reopenedEditor && reopenedEditor->isVisible(), "the shortcut editor opens with its new binding");
    reopenedEditor->reject();
    QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    {
        QDialog chooser(&first);
        chooser.setModal(true);
        chooser.show();
        key(&chooser, Qt::Key_F15);
        auto *fromModal = chooser.findChild<QDialog *>("shortcutHelp");
        require(fromModal && fromModal->isVisible(), "the shortcut editor opens above a modal chooser");
        fromModal->reject();
    }
    Preferences reopened(tmp.filePath("settings.ini"));
    MainWindow third(reopened);
    third.setAttribute(Qt::WA_DeleteOnClose, false);
    require(action(third,"go-back")->shortcut() == QKeySequence(Qt::Key_F11) && action(third,"title-1")->shortcut().isEmpty(),
            "settings.ini round trip preserves changed and unassigned commands");
    std::puts("Shortcut recording, focus, conflicts, persistence and live display passed.");
}
