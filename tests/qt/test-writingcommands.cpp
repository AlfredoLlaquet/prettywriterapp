#include "mainwindow.h"
#include "commandshortcuts.h"
#include "manuscripteditor.h"
#include "manuscriptpath.h"
#include "monoblock.h"
#include "preferences.h"
#include "spellwords.h"

#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QDialog>
#include <QElapsedTimer>
#include <QFile>
#include <QFontComboBox>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QTemporaryDir>
#include <QTextBlock>
#include <QThread>
#include <QTimer>
#include <QToolButton>
#include <QTreeWidget>
#include <cstdio>
#include <cstdlib>

namespace {
void require(bool ok, const char *description)
{
    if (!ok) {
        std::fprintf(stderr, "Writing command failed: %s\n", description);
        std::exit(1);
    }
}

bool until(const std::function<bool()> &done)
{
    QElapsedTimer time;
    time.start();
    while (!done() && time.elapsed() < 5000) {
        QApplication::processEvents();
        QThread::msleep(3);
    }
    return done();
}

void write(const QString &path, const QByteArray &bytes)
{
    QFile file(path);
    require(file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size(), "write fixture");
}

QByteArray read(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

void key(QWidget *widget, int code, Qt::KeyboardModifiers modifiers = {}, const QString &text = {})
{
    QKeyEvent press(QEvent::KeyPress, code, modifiers, text);
    QApplication::sendEvent(widget, &press);
    QKeyEvent release(QEvent::KeyRelease, code, modifiers, text);
    QApplication::sendEvent(widget, &release);
}

QAction *action(MainWindow &window, const QString &name)
{
    QAction *found = nullptr;
    for (auto *menu : window.findChildren<QMenu *>()) {
        for (auto *candidate : menu->actions()) {
            if (candidate->text().section(u'\t', 0, 0).remove(u'&') != name) continue;
            require(!found, "each command appears once in the menu bar");
            found = candidate;
        }
    }
    require(found, qPrintable(name));
    return found;
}

void replaceAll(MainWindow &window, const QString &needle, const QString &replacement)
{
    action(window, "Find and Replace…")->trigger();
    window.findChild<QLineEdit *>("cw-find")->setText(needle);
    window.findChild<QLineEdit *>("cw-replacement")->setText(replacement);
    auto *all = window.findChild<QPushButton *>("cw-replace-all");
    require(until([&] { return all->isEnabled(); }), "Replace All enabled");
    all->click();
    require(until([&] { return all->text().contains("Apply"); }), "replacement preview ready");
    all->click();
    key(window.findChild<QLineEdit *>("cw-find"), Qt::Key_Escape);
}

void replaceLiteralExamples(const QTemporaryDir &directory, Preferences &prefs)
{
    const QString cpp = QStringLiteral(" ━[C++] ") + QStringLiteral(" ━").repeated(46);
    const QString script = QStringLiteral(" ━[JavaScript]") + QStringLiteral(" ━").repeated(43);
    const QString plain = QStringLiteral(" ━").repeated(50);
    const QString close = QStringLiteral(" ═").repeated(50);
    for (bool counted : {false, true}) {
        const QString opening = counted ? "@block-lines=3\n" + script + "\n" + plain : script;
        const QString source = "Before\n" + opening + "\nFERRY\nFERRY\n" + close + "\nAfter";
        const QString replacement = counted ? QStringLiteral("first\nsecond") : cpp;
        const QString body = (counted ? plain + "\n" : QString()) + replacement + "\n" + replacement;
        const QString count = counted ? "@block-lines=5" : "@block-lines=2";
        const QString expected = "Before\n" + count + "\n" + script + "\n" + body + "\n" + close + "\nAfter";
        const QString path = directory.filePath(counted ? "Counted.pretty.txt" : "Uncounted.pretty.txt");
        write(path, source.toUtf8());
        MainWindow window(prefs);
        require(window.loadDocument(path), "open the Find and Replace block example");
        window.show();
        window.activateWindow();
        auto *editor = window.editor();
        editor->setFocus();
        require(until([&] { return editor->hasFocus(); }), "focus the literal replacement example");
        replaceAll(window, "FERRY", replacement);
        require(editor->manuscriptText() == expected, "Apply All keeps both matches and their outer block count");
        require(editor->textCursor().document()->blockCount() == expected.count(u'\n')+1, "all physical lines survive Apply All");
        editor->undo();
        require(editor->manuscriptText() == source, "one Undo restores both matches and the original block");
        editor->redo();
        require(editor->manuscriptText() == expected, "one Redo restores both matches and the corrected count");
        action(window, "Save")->trigger();
        require(until([&] { return read(path) == expected.toUtf8(); }), "save all replacement bytes");
    }
}

void saveBulletSuggestion(const QTemporaryDir &directory, Preferences &prefs)
{
    const auto path = directory.filePath("List.pretty.txt");
    const auto first = QStringLiteral("• One").toUtf8();
    write(path, first);
    MainWindow window(prefs);
    require(window.loadDocument(path), "Open the first bullet");
    window.activateManuscript(false);
    auto *editor = window.editor();
    require(until([&] { return editor->hasFocus(); }), "Focus the first bullet");
    editor->setSmartLists(false, false);
    action(window, "Continue list")->trigger();
    require(editor->suggestion() == QStringLiteral("• "), "Continue list proposes the same round bullet");
    const auto pending = editor->manuscriptText().toUtf8();
    require(pending == first + "\n\n", "Only the paragraph breaks are part of the manuscript");
    action(window, "Save")->trigger();
    require(until([&] { return read(path) == pending; }), "Save leaves the pending bullet out of the copy on disk");
    for (QChar ch : QStringLiteral("Two")) key(editor, ch.toUpper().unicode(), {}, QString(ch));
    const auto complete = pending + QStringLiteral("• Two").toUtf8();
    action(window, "Save")->trigger();
    require(until([&] { return read(path) == complete; }), "Save writes the accepted bullet exactly once");
}

void saveCaption(const QTemporaryDir &directory, Preferences &prefs, bool shortcut, bool inside, bool finalBreak)
{
    const auto path = directory.filePath("Caption.pretty.txt");
    const auto block = "Before\n" + Monoblock::opening() + "\nClock\n" + Monoblock::closing();
    const auto ending = finalBreak ? QStringLiteral("\n") : QString();
    const auto expected = block + QStringLiteral("\n◖Caption◗ (https://example.org)") + ending;
    write(path, (block + ending).toUtf8());
    {
        MainWindow window(prefs);
        require(window.loadDocument(path), "Open the final block");
        window.activateManuscript(false);
        auto *editor = window.editor();
        require(until([&] { return editor->hasFocus(); }), "Focus the manuscript before New paragraph");
        auto *status = window.findChild<QLabel *>("documentStatus");
        require(status && status->accessibleName() == QStringLiteral("Fixed-width block · Text"),
                "The status bar identifies the last visible line as Text");
        if (!inside) editor->jumpTo(2, false);
        if (shortcut) key(editor, Qt::Key_N, Qt::ControlModifier);
        else action(window, "New paragraph")->trigger();
        require(!editor->inMonospacedBlock() && !status->accessibleName().contains("Fixed-width block"),
                "New paragraph leaves the block and its status behind");
        for (QChar ch : QStringLiteral("Caption")) key(editor, ch.toUpper().unicode(), {}, QString(ch));
        require(editor->manuscriptText() == block + "\nCaption" + ending,
                "The caption follows the closing line and preserves the final line break");
        editor->selectRange(editor->textCursor().block().position(), editor->textCursor().position(), false);
        QTimer::singleShot(0, &window, [] {
            auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            require(dialog && dialog->objectName() == "hyperlinkDialog", "Hyperlink opens for the caption");
            require(dialog->findChild<QLineEdit *>("linkWords")->text() == "Caption", "Only the caption is selected");
            dialog->findChild<QLineEdit *>("linkAddress")->setText("https://example.org");
            dialog->accept();
        });
        action(window, "Hyperlink…")->trigger();
        require(editor->manuscriptText() == expected, "The caption accepts an ordinary hyperlink");
        action(window, "Save")->trigger();
        require(until([&] { return read(path) == expected.toUtf8(); }), "Save writes the linked caption after the block");
    }
    MainWindow reopened(prefs);
    require(reopened.loadDocument(path) && reopened.editor()->manuscriptText() == expected,
            "The linked caption survives reopening");
    reopened.editor()->jumpTo(block.indexOf("Clock"), false);
    QApplication::clipboard()->clear();
    action(reopened, "Copy Block Contents")->trigger();
    require(QApplication::clipboard()->text() == "Clock", "Copy Block Contents excludes the linked caption");
}

void writingCommands(const QTemporaryDir &dir, Preferences &prefs)
{
    const QString file = dir.filePath("Commands.pretty.txt");
    write(file, QStringLiteral("◂Captain Miró▸, Jr.\n1. Apples\nOther prose").toUtf8());
    MainWindow window(prefs);
    require(window.loadDocument(file), "open manuscript");
    window.show();
    window.activateWindow();
    auto *editor = window.editor();
    editor->setFocus();
    require(until([&] { return editor->hasFocus(); }), "manuscript has keyboard focus before direct-add shortcuts");
    const auto chord = Qt::ControlModifier | Qt::ShiftModifier;
    auto *raw = action(window, "Pretty Text");
    auto *continuation = action(window, "Continue list");
    auto *recalc = action(window, "Recalculate whole document");
    auto *font = window.findChild<QFontComboBox *>("writingFont");
    auto *bold = window.findChild<QCheckBox *>("explicitBold");
    auto *character = action(window, "Add selection as character");
    auto *recurring = action(window, "Add selection as recurring");
    const auto *tools = qobject_cast<QMenu *>(character->parent());
    require(tools && tools->title().remove('&') == "Tools"
            && tools->actions().value(tools->actions().indexOf(character) + 1) == recurring
            && recurring->text().endsWith(CommandShortcuts::display(QKeySequence("Ctrl+Shift+R"))), "the two Tools commands are adjacent and advertise their shortcuts");
    require(continuation->isEnabled() && recalc->isEnabled() && !action(window, "Characters")->isChecked(),
            "a Generic manuscript starts with lists enabled and Characters hidden");
    auto cursor = editor->textCursor();
    cursor.setPosition(0);
    cursor.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
    editor->setTextCursor(cursor);
    auto *recurringList = window.findChild<QListView *>("recurringList");
    if (recurringList->isVisible()) key(editor, Qt::Key_F9, Qt::ShiftModifier);
    QApplication::clipboard()->setText("sentinel");
    key(editor, Qt::Key_C, chord);
    auto *characterList = window.findChild<QListView *>("charactersList");
    require(characterList->isVisible() && characterList->currentIndex().data(Qt::UserRole).toString() == QStringLiteral("Captain Miró, Jr.")
            && characterList->selectionModel()->isSelected(characterList->currentIndex()) && editor->hasFocus(),
            "a hidden Characters list reveals and selects the added entry, with keyboard focus in the manuscript");
    require(until([&] {
        return characterList->visualRect(characterList->currentIndex()).top() == 0;
    }), "the first and only added character sits at the top without empty space above it");
    const auto characters = ManuscriptPath::companion(file, ".characters");
    require(read(characters) == QStringLiteral("\"Captain Miró, Jr.\"\n").toUtf8(), "visible name stored as one CSV field");
    require(QApplication::clipboard()->text() == "sentinel" && editor->textCursor() == cursor, "preserve selection and clipboard");
    key(editor, Qt::Key_C, chord);
    require(read(characters).count('\n') == 1, "duplicate name creates no second entry");
    const QString recurringFile = ManuscriptPath::companion(file, ".recurring");
    require(recurring->isEnabled() && !QFile::exists(recurringFile), "adding a character leaves Recurring untouched");
    key(editor, Qt::Key_F9, Qt::ShiftModifier);
    window.findChild<QLineEdit *>("recurringSearch")->setText("no match");
    key(editor, Qt::Key_R, chord);
    require(read(recurringFile) == read(characters) && recurringList->isVisible() && editor->hasFocus()
            && recurringList->selectionModel()->isSelected(recurringList->currentIndex())
            && recurringList->currentIndex().data(Qt::UserRole).toString() == QStringLiteral("Captain Miró, Jr.")
            && QApplication::clipboard()->text() == "sentinel" && editor->textCursor() == cursor,
            "Ctrl+Shift+R adds the visible selection independently and reveals its row while preserving the clipboard, typing focus and manuscript selection");
    recurring->trigger();
    require(read(recurringFile).count('\n') == 1, "repeating the command from Tools keeps one entry");

    key(editor, Qt::Key_F9, chord);
    QApplication::processEvents();
    require(raw->isChecked() && editor->isReadOnly(), "raw shortcut opens a read-only source view");
    require(!font->isVisible(), "source mode hides font family");
    require(!bold->isEnabled(), "source mode disables emphasis");
    require(raw->isChecked() && !font->isVisible() && !bold->isEnabled() && !continuation->isEnabled() &&
            !recalc->isEnabled() && !action(window, "Italics")->isEnabled(), "raw controls follow the active tab");
    key(editor, Qt::Key_C, chord);
    require(read(characters).contains(QStringLiteral("◂Captain Miró▸, Jr.").toUtf8()), "raw name preserves source characters");
    recurring->trigger();
    require(read(recurringFile) == read(characters), "the menu command stores literal Pretty Text in raw mode");
    const QByteArray savedTerms = read(recurringFile);
    auto extent = editor->textCursor();
    extent.setPosition(editor->document()->findBlockByNumber(1).position() + 1, QTextCursor::KeepAnchor);
    editor->setTextCursor(extent);
    require(!character->isEnabled() && !recurring->isEnabled(), "both commands reject multiline selections");
    key(editor, Qt::Key_R, chord);
    require(read(recurringFile) == savedTerms, "the shortcut cannot bypass the multiline check");
    editor->loadText("   ");
    editor->selectAll();
    require(!character->isEnabled() && !recurring->isEnabled(), "a whitespace-only selection cannot become a term");
    editor->moveCursor(QTextCursor::End);
    key(editor, Qt::Key_R, chord);
    require(!recurring->isEnabled() && read(recurringFile) == savedTerms, "an empty selection leaves the companion alone");

    editor->loadText(QStringLiteral("\tTOKEN  TOKEN  \n\n"));
    window.findChild<QAction *>("editPrettyText")->trigger();
    require(!editor->isReadOnly(), "Edit Pretty Text enables replacement");
    replaceAll(window, "TOKEN", "port");
    require(editor->manuscriptText() == QStringLiteral("\tport  port  \n\n"), "raw replace preserves untouched whitespace");
    editor->undo();
    require(editor->manuscriptText() == QStringLiteral("\tTOKEN  TOKEN  \n\n"), "raw replace is one undo");
    action(window, "Writing View")->trigger();
    QApplication::processEvents();
    require(font->isVisible() && bold->isEnabled(), "writing toolbar is restored");
    editor->loadText(QStringLiteral("─ port ◂north▸ port ─"));
    replaceAll(window, "port", "bay");
    require(editor->manuscriptText() == QStringLiteral("─ bay ◂north▸ bay ─"), "replace preserves title and emphasis between matches");

    editor->loadText(QStringLiteral("1. Apples"));
    editor->moveCursor(QTextCursor::End);
    editor->setFocus();
    key(editor, Qt::Key_Return);
    require(editor->hasListProposal(), "Enter presents a list proposal through the main window");
    key(editor, Qt::Key_Escape);
    require(!editor->hasListProposal(), "Escape dismisses the proposal before the window handles it");
    action(window, "Settings…")->trigger();
    auto *dialog = window.findChild<QDialog *>("preferencesDialog");
    require(dialog, "open Settings");
    QCheckBox *lists = nullptr, *headings = nullptr;
    for (auto *box : dialog->findChildren<QCheckBox *>()) {
        if (box->text() == "Smart lists") lists = box;
        if (box->text() == "Number titles in smart lists") headings = box;
    }
    require(lists && headings, "both list preferences are present");
    lists->click();
    require(!headings->isEnabled() && headings->isChecked(), "master switch preserves and suspends the heading preference");
    auto *interval = dialog->findChild<QSpinBox *>("liveSaveInterval");
    require(interval && interval->maximum() == 2147483647, "interval accepts the specified maximum");
    interval->setValue(7200);
    require(prefs.saveDelay() == 7200, "two-hour interval persists");
    lists->click();
    dialog->close();

    editor->loadText(QStringLiteral("◂Moon▸glazzz—bay"));
    require(until([] { return SpellWords::available(); }), "Hunspell dictionary loads");
    editor->jumpTo(3, false);
    bool prompted = false;
    auto confirm = [&] (bool accept) {
        QTimer::singleShot(0, &window, [&, accept] {
            auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
            if (!box) return;
            prompted = box->text().contains("Moonglazzz");
            if (accept) {
                for (auto *button : box->buttons())
                    if (box->buttonRole(button) == QMessageBox::AcceptRole) { button->click(); return; }
            }
            box->reject();
        });
        key(editor, Qt::Key_F8, chord);
    };
    confirm(false);
    require(prompted && !QFile::exists(ManuscriptPath::companion(file, ".dictionary")), "cancel leaves the dictionary untouched");
    const int pos = editor->textCursor().position();
    prompted = false;
    confirm(true);
    require(prompted && read(ManuscriptPath::companion(file, ".dictionary")) == "Moonglazzz\n" && editor->textCursor().position() == pos,
            "confirmation adds the visible word once and preserves the caret");
}

QStringList order(QTreeWidget *tree, bool onlyVisible = false)
{
    QStringList names;
    for (int i = 0; i < tree->topLevelItemCount(); ++i) {
        auto *item = tree->topLevelItem(i);
        if (!onlyVisible || !item->isHidden()) names << item->text(0);
    }
    return names;
}

void directAddAtTop(const QTemporaryDir &dir, Preferences &prefs)
{
    const QString path = dir.filePath("Term positions.pretty.txt");
    const QString name = QStringLiteral("Term 120");
    write(path, name.toUtf8());
    QByteArray entries;
    for (int i = 0; i < 120; ++i)
        entries += QStringLiteral("Term %1\n").arg(i, 3, 10, QChar('0')).toUtf8();
    write(ManuscriptPath::companion(path, ".characters"), entries);
    write(ManuscriptPath::companion(path, ".recurring"), entries);
    MainWindow window(prefs);
    require(window.loadDocument(path), "open long term lists");
    window.resize(900, 600);
    window.show();
    window.activateManuscript(false);
    auto *editor = window.editor();
    require(until([&] { return editor->hasFocus(); }), "typing focus before adding a term");
    editor->selectRange(0, name.size(), false);
    for (auto listName : {"charactersList", "recurringList"}) {
        const bool character = QString::fromLatin1(listName) == "charactersList";
        auto *list = window.findChild<QListView *>(listName);
        key(editor, character ? Qt::Key_C : Qt::Key_R, Qt::ControlModifier | Qt::ShiftModifier);
        require(until([&] {
            auto index = list->currentIndex();
            const auto row = list->visualRect(index);
            return index.data(Qt::UserRole).toString() == name && list->selectionModel()->isSelected(index) &&
                   row.top() == 0 && index.row() == 120;
        }), "the alphabetically last entry is selected as the first visible row");
        require(editor->hasFocus() && editor->selectionText() == name, "revealing leaves keyboard input and selection in place");
    }
    QApplication::clipboard()->setText("◂word▸");
    editor->paste();
    require(editor->manuscriptText() == QStringLiteral("\\◂word\\▸") && editor->hasFocus(),
            "plain clipboard triangles paste literally and keep writing focus");
}

void shuffledGenres(const QTemporaryDir &dir, Preferences &prefs)
{
    const auto path = dir.filePath("Collection.pretty.txt");
    write(path, "Collection // Crumb 1: Sea #1: Blue\nCrumb 2: Sand #1: Dry\nCrumb 3: Fern #1: Green");
    MainWindow window(prefs);
    require(window.loadDocument(path), "open a Crumb collection");
    window.show();
    auto *genres = window.findChild<QTreeWidget *>("genreList");
    auto *find = window.findChild<QLineEdit *>("genresSearch");
    auto *sort = window.findChild<QToolButton *>("genreOrder");
    require(genres && find && sort, "find Crumb navigation controls");
    if (sort->isChecked()) sort->click();
    const auto alphabetical = order(genres);
    require(alphabetical == QStringList({"Fern", "Sand", "Sea"}), "original genre order");
    auto *shuffle = action(window, "Shuffle genres");
    shuffle->trigger();
    const auto permuted = order(genres);
    auto members = permuted;
    members.sort();
    require(members == alphabetical, "each genre occurs once");
    find->setText("S");
    require(order(genres, true) == permuted.filter("S", Qt::CaseInsensitive), "search filters the same permutation");
    find->clear();
    sort->click(); sort->click();
    require(order(genres) == permuted && window.editor()->manuscriptText().toUtf8() == read(path), "sorting keeps session permutation and manuscript");
    shuffle->trigger();
    require(order(genres) == alphabetical, "clearing Shuffle restores alphabetical order");
}
}

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    QTemporaryDir tmp;
    require(tmp.isValid(), "temporary directory");
    qputenv("XDG_STATE_HOME", tmp.path().toUtf8());
    Preferences prefs(tmp.filePath("settings.ini"));
    prefs.settings().setValue("editor/backup", false);
    require(prefs.enabled("live-save") && !prefs.enabled("copy-deleted") && prefs.saveDelay() == 300, "factory writing defaults");
    saveBulletSuggestion(tmp, prefs);
    for (bool shortcut : {false, true})
        for (bool inside : {false, true})
            for (bool finalBreak : {false, true})
                saveCaption(tmp, prefs, shortcut, inside, finalBreak);
    writingCommands(tmp, prefs);
    replaceLiteralExamples(tmp, prefs);
    directAddAtTop(tmp, prefs);
    shuffledGenres(tmp, prefs);
    return 0;
}
