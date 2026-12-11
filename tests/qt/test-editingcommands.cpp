#include "commandshortcuts.h"
#include "mainwindow.h"
#include "manuscripteditor.h"
#include "monoblock.h"
#include "preferences.h"
#include "prettytable.h"

#include <QAccessible>
#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QComboBox>
#include <QContextMenuEvent>
#include <QDialog>
#include <QDialogButtonBox>
#include <QElapsedTimer>
#include <QFile>
#include <QImage>
#include <QInputDialog>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMenuBar>
#include <QMouseEvent>
#include <QPushButton>
#include <QRadioButton>
#include <QScrollBar>
#include <QSpinBox>
#include <QTemporaryDir>
#include <QTextBlock>
#include <QTextBrowser>
#include <QThread>
#include <QTimer>
#include "manuscriptpath.h"
#include <QTableView>
#include <QTreeWidget>
#include <QToolTip>
#include <cstdio>
#include <cstdlib>

namespace {
const char *scenario;
void require(bool ok, const char *expression, int line)
{
    if (!ok) {
        std::fprintf(stderr, "%s, line %d: %s\n", scenario, line, expression);
        std::exit(1);
    }
}
#define CHECK(condition) require(bool(condition), #condition, __LINE__)

void same(const QString &actual, const QString &expected)
{
    if (actual == expected) return;
    std::fprintf(stderr, "%s: expected [%s], observed [%s]\n", scenario, qPrintable(expected), qPrintable(actual));
    std::exit(1);
}

bool waitFor(const std::function<bool()> &ready, int milliseconds = 3000)
{
    QElapsedTimer clock;
    clock.start();
    do {
        QApplication::processEvents(QEventLoop::AllEvents, 15);
        if (ready()) return true;
        QThread::msleep(3);
    } while (clock.elapsed() < milliseconds);
    return false;
}

void key(QWidget *target, Qt::Key code, Qt::KeyboardModifiers modifiers = {}, const QString &text = {})
{
    CHECK(target);
    QKeyEvent down(QEvent::KeyPress, code, modifiers, text);
    QApplication::sendEvent(target, &down);
    QKeyEvent up(QEvent::KeyRelease, code, modifiers, text);
    QApplication::sendEvent(target, &up);
    QApplication::processEvents();
}

void type(ManuscriptEditor *editor, const QString &word)
{
    for (QChar letter : word) {
        CHECK(editor->hasFocus());
        key(editor, static_cast<Qt::Key>(letter.toUpper().unicode()), {}, QString(letter));
    }
}

void write(const QString &path, const QString &value)
{
    QFile file(path);
    CHECK(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
    CHECK(file.write(value.toUtf8()) == value.toUtf8().size());
}

QString read(const QString &path)
{
    QFile file(path);
    CHECK(file.open(QIODevice::ReadOnly));
    return QString::fromUtf8(file.readAll());
}

QString caption(QAction *action)
{
    return action->text().section(u'\t', 0, 0).remove(u'&');
}

QAction *named(QWidget *owner, const QString &name)
{
    for (auto *action : owner->actions())
        if (!action->isSeparator() && caption(action) == name) return action;
    std::fprintf(stderr, "Could not find %s in %s\n", qPrintable(name), qPrintable(owner->objectName()));
    CHECK(false);
    return nullptr;
}

void mouse(QWidget *widget, QEvent::Type type, QPoint position)
{
    QMouseEvent event(type, QPointF(position), QPointF(widget->mapToGlobal(position)),
        Qt::LeftButton, type == QEvent::MouseButtonRelease ? Qt::NoButton : Qt::LeftButton, {});
    static unsigned long stamp = 1;
    event.setTimestamp(stamp += 150);
    qApp->notify(widget, &event);
}

using DialogAction = std::function<void(QDialog *)>;
void answerNextDialog(DialogAction respond)
{
    auto *poll = new QTimer(qApp);
    QObject::connect(poll, &QTimer::timeout, [poll,respond] {
        auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
        if (!dialog || !dialog->isVisible()) return;
        poll->stop();
        poll->deleteLater();
        respond(dialog);
    });
    poll->start(5);
}

// Move the pointer across the item before the press. Qt ignores clicks
// immediately following a popup when the pointer has not traveled far enough.
void clickItem(QMenu *popup, QAction *action, DialogAction respond = {})
{
    CHECK(action->isVisible() && action->isEnabled());
    const auto center = popup->actionGeometry(action).center();
    CHECK(popup->actionAt(center) == action);
    int count = 0;
    const auto connection = QObject::connect(action, &QAction::triggered, [&] { ++count; });
    for (int distance = 18; distance >= 0; --distance) {
        const auto local = center - QPoint(distance, 0);
        QMouseEvent moved(QEvent::MouseMove, QPointF(local), QPointF(popup->mapToGlobal(local)),
                          Qt::NoButton, Qt::NoButton, {});
        QApplication::sendEvent(popup, &moved);
    }
    if (respond) answerNextDialog(respond);
    mouse(popup,QEvent::MouseButtonPress,center);
    mouse(popup,QEvent::MouseButtonRelease,center);
    CHECK(waitFor([&] { return !popup->isVisible(); }));
    QObject::disconnect(connection);
    CHECK(count == 1);
}

struct Window {
    QTemporaryDir directory;
    Preferences preferences;
    MainWindow window;
    QString path;
    ManuscriptEditor *editor;
    QMenuBar *bar;

    explicit Window(const QString &source) :
        preferences(directory.filePath("settings.ini")), window(configure()),
        path(directory.filePath("Departure.pretty.txt"))
    {
        CHECK(directory.isValid());
        window.setAttribute(Qt::WA_DeleteOnClose, false);
        window.resize(1040, 660);
        write(path, source);
        CHECK(window.loadDocument(path));
        window.activateManuscript(false);
        editor = window.editor();
        bar = window.findChild<QMenuBar *>("manuscriptMenuBar");
        CHECK(bar && waitFor([&] { return editor->hasFocus(); }));
    }

    Preferences &configure()
    {
        preferences.settings().setValue("editor/live-save", false);
        preferences.settings().setValue("editor/backup", false);
        return preferences;
    }

    QMenu *menu(const QString &path)
    {
        QWidget *owner = bar;
        for (const auto &name : path.split('|')) {
            auto *action = named(owner, name);
            CHECK(action->menu());
            owner = action->menu();
        }
        return static_cast<QMenu *>(owner);
    }

    void click(const QString &location, DialogAction respond = {})
    {
        auto *popup = menu(location.section('|', 0, -2));
        popup->popup(window.mapToGlobal(QPoint(20, 32)));
        CHECK(waitFor([&] { return popup->isVisible(); }));
        auto *action = named(popup, location.section('|', -1));
        clickItem(popup, action, respond);
    }

    void select(int position, int anchor = -1)
    {
        QTextCursor cursor(editor->document());
        cursor.setPosition(anchor < 0 ? position : anchor);
        cursor.setPosition(position, QTextCursor::KeepAnchor);
        editor->setTextCursor(cursor);
        editor->ensureCursorVisible();
        QApplication::processEvents();
    }

    void status(const QString &value)
    {
        auto *label = window.findChild<QLabel *>("documentStatus");
        CHECK(label && label->isVisible());
        if (!waitFor([&] { return label->text() == value; })) same(label->text(), value);
    }
};

void registry()
{
    Window w("A calm sea.");
    const auto &commands = w.window.commandRegistry().commands();
    const auto &registry = w.window.commandRegistry();
    QTextDocument unrelated;
    unrelated.setPlainText("A different editor.");
    const QTextCursor foreign(&unrelated);
    for (auto it = commands.cbegin(); it != commands.cend(); ++it) {
        const auto &command = it.value();
        CHECK(!command.id.isEmpty() && command.id == it.key());
        CHECK(!command.name.isEmpty() && !command.where.isEmpty() && command.contexts != 0);
        CHECK(command.invoke || command.handledByWidget || command.nativeDefault);
        CHECK(!registry.availableAt(command.id,foreign));
        CHECK(!registry.availableAt(command.id,QTextCursor()));
        if (command.actions.isEmpty()) continue;
        CHECK(!command.menuPath.isEmpty());
        CHECK(command.actions.constFirst()->property("writerCommand").toString() == command.id);
        CHECK(w.menu(QString(command.menuPath).replace(" → ","|"))->actions().contains(command.actions.constFirst()));
    }
    for (const auto *menu : w.window.findChildren<QMenu *>()) {
        for (auto *action : menu->actions()) {
            const auto id = action->property("writerCommand").toString();
            if (id.isEmpty()) continue;
            CHECK(commands.contains(id) && commands[id].actions.contains(action));
        }
    }
    same(w.editor->manuscriptText(),"A calm sea.");
}

void menusAndBlocks()
{
    Window w("const n = 2;\nconst m = 3;\nAfter");
    auto &registry = w.window.commandRegistry();
    auto *insert = w.menu("Insert");
    auto *format = w.menu("Format");
    CHECK(w.bar->actions().indexOf(w.menu("Table")->menuAction()) == w.bar->actions().indexOf(insert->menuAction()) + 1);
    auto adjacent = [](QMenu *menu, const QString &first, const QString &second) {
        CHECK(menu->actions().indexOf(named(menu, second)) == menu->actions().indexOf(named(menu, first)) + 1);
    };
    adjacent(insert, "Hyperlink…", "Edit Hyperlink…");
    adjacent(insert, "Image…", "Edit Image…");
    adjacent(format, "Writing View", "Pretty Text");
    adjacent(format, "Pretty Text", "Edit Pretty Text");
    for (auto *entry : w.menu("View")->actions())
        CHECK(caption(entry) != "Writing View" && caption(entry) != "Pretty Text");
    CHECK(!named(insert, "Edit Image…")->isEnabled() && !named(insert, "Edit Hyperlink…")->isEnabled());
    auto *blocks = w.menu("Insert|Fixed-Width Block");
    QStringList names;
    for (auto *action : blocks->actions())
        if (!action->isSeparator()) names.append(caption(action));
    const QStringList expected{"Create Fixed-Width Block…", "Change Block Language…", "Copy Block Contents",
                               "Convert Block to Regular Text", "Delete Block"};
    CHECK(names == expected);
    for (const auto &id : {"mono.create", "mono.copy", "mono.delete", "mono.language", "mono.convert"}) {
        const auto command = registry.commands().value(id);
        CHECK(command.menuPath.contains("Insert") && command.menuPath.contains("Fixed-Width Block"));
        CHECK(!command.defaults.isEmpty() && command.defaults.first().count() == 2);
    }
    const auto original = w.editor->manuscriptText();
    w.select(0, int(original.indexOf("\nAfter")));
    const auto language = [](const QString &from, const QString &to) {
        return [=](QDialog *dialog) {
            auto *choices = dialog->findChild<QListWidget *>();
            CHECK(choices && choices->currentItem() && choices->currentItem()->text() == from);
            const auto items = choices->findItems(to, Qt::MatchExactly);
            CHECK(items.size() == 1);
            choices->setCurrentItem(items.front());
            dialog->accept();
        };
    };
    const QString prefix = "Insert|Fixed-Width Block|";
    w.click(prefix + expected[0], language("Text", "Text"));
    CHECK(w.editor->inMonospacedBlock());
    w.status("Fixed-width block · Text");
    w.click(prefix + expected[1], language("Text", "JavaScript"));
    w.status("Fixed-width block · JavaScript");
    CHECK(w.editor->manuscriptText().startsWith(Monoblock::opening(u"JavaScript")));
    w.click(prefix + expected[2]);
    same(QApplication::clipboard()->text(), original.section('\n', 0, 1));
    w.click(prefix + expected[3]);
    same(w.editor->manuscriptText(), original);
    w.select(3);
    w.click(prefix + expected[0], language("Text", "Text"));
    w.click(prefix + expected[4]);
    same(w.editor->manuscriptText(), original.section('\n', 1));
    w.select(1);
    auto *divider = w.menu("Insert|Divider");
    CHECK(!named(divider, "Change Divider Style…")->isEnabled() && !named(divider, "Delete Divider")->isEnabled());
    const auto style = [](const QString &name) {
        return [=](QDialog *dialog) {
            for (auto *radio : dialog->findChildren<QRadioButton *>())
                if (radio->accessibleName() == name) { radio->click(); dialog->accept(); return; }
            CHECK(false);
        };
    };
    w.click("Insert|Divider|Insert Divider…", style("Double line"));
    CHECK(w.editor->onRule() && named(divider, "Delete Divider")->isEnabled());
    w.click("Insert|Divider|Change Divider Style…", style("Thick line"));
    CHECK(w.editor->manuscriptText().contains(PrettyText::rule(PrettyText::DividerStyle::Thick)));
    w.click("Insert|Divider|Delete Divider");
    CHECK(!w.editor->onRule() && !named(divider, "Delete Divider")->isEnabled());
}

void viewTrial(int initial, int choice)
{
    const QString before = QStringLiteral("A short paragraph.\n").repeated(80);
    QString text = before + QStringLiteral("The ferry sails.\n") + before;
    Window w(text);
    auto *editor = w.editor;
    auto &registry = w.window.commandRegistry();
    const auto checkView = [&](bool source, bool readOnly) {
        auto *writing = named(w.menu("Format"), "Writing View");
        auto *pretty = named(w.menu("Format"), "Pretty Text");
        CHECK(pretty->isChecked() == source && writing->isChecked() == !source);
        CHECK(registry.commands().value("writingView").isCurrentDestination() == !source);
        CHECK(registry.commands().value("prettyTextView").isCurrentDestination() == source);
        const auto toggle = registry.hint("switchManuscriptView");
        CHECK(!toggle.isEmpty() && (source ? writing : pretty)->text().contains(toggle));
        CHECK(!(source ? pretty : writing)->text().contains(toggle));
        CHECK(editor->isReadOnly() == readOnly && editor->showManuscriptMarkup() == source);
        CHECK(waitFor([&] { return editor->hasFocus(); }));
    };
    checkView(false, false);
    const int first = int(before.size()) + 4;
    w.select(first);
    editor->centerCursor();
    if (initial) w.click("Format|Pretty Text");
    if (initial == 2) {
        w.click("Format|Edit Pretty Text");
        type(editor, "X");
        text.insert(first, "X");
        same(editor->manuscriptText(), text);
    }
    checkView(initial != 0, initial == 1);
    const int start = first + (initial == 2);
    w.select(start, start + 5);
    const auto top = editor->visibleBlocks().first.blockNumber();
    const auto undo = editor->document()->availableUndoSteps();
    CHECK(top > 0 && editor->textCursor().selectedText() == "ferry");
    if (choice == 0) w.click("Format|Writing View");
    else if (choice == 1) w.click("Format|Pretty Text");
    else key(editor, Qt::Key_F9, Qt::ControlModifier | Qt::ShiftModifier);
    checkView(initial == 0, initial == 0);
    CHECK(editor->textCursor().position() == start && editor->textCursor().anchor() == start + 5);
    CHECK(qAbs(editor->visibleBlocks().first.blockNumber() - top) <= 2);
    CHECK(editor->viewport()->rect().intersects(editor->cursorRect()));
    CHECK(editor->document()->availableUndoSteps() == undo);
    same(editor->manuscriptText(), text);
    if (!initial) w.click("Format|Writing View");
    checkView(false, false);
    type(editor, "ship");
    same(editor->manuscriptText(), text.replace(start, 5, "ship"));
}

void viewsAndShortcuts()
{
    for (int initial = 0; initial < 3; ++initial)
        for (int choice = 0; choice < 3; ++choice) viewTrial(initial, choice);
    const auto text = QStringLiteral("See ◖the ferry◗ (island.pretty.txt) and ◖unfinished◗ (notes");
    Window w(text);
    auto *e = w.editor;
    auto &registry = w.window.commandRegistry();
    w.click("Format|Pretty Text");
    w.click("Format|Edit Pretty Text");
    const int hidden = int(text.indexOf("island")) + 2;
    w.select(hidden, hidden + 4);
    w.click("Format|Done Editing");
    CHECK(e->isReadOnly() && e->showManuscriptMarkup());
    w.click("Format|Writing View");
    CHECK(e->textCursor().position() < text.indexOf("island") || e->textCursor().position() > text.indexOf(".txt"));
    w.click("Format|Pretty Text");
    CHECK(e->textCursor().position() == hidden && e->textCursor().anchor() == hidden + 4);
    same(e->manuscriptText(), text);
    CHECK(!e->document()->isUndoAvailable());
    CHECK(registry.invokeAt("prettyTextView", e->textCursor()));
    CHECK(e->showManuscriptMarkup());
    CHECK(registry.invokeAt("writingView", e->textCursor()));
    CHECK(!e->showManuscriptMarkup());

    QTemporaryDir directory;
    const auto settings = directory.filePath("bindings.ini");
    Preferences prefs(settings);
    prefs.settings().setValue("shortcuts/prettyTextView", QStringList{"F18"});
    prefs.settings().setValue("shortcuts/writingView", QStringList{"F19"});
    prefs.settings().setValue("shortcuts/mono.copy", QStringList{"Ctrl+Alt+9, C"});
    prefs.settings().setValue("shortcuts/mono.delete", QStringList{});
    prefs.settings().setValue("shortcuts/editImage", QStringList{"F21"});
    prefs.settings().setValue("shortcuts/change-divider-style", QStringList{"F22"});
    prefs.settings().sync();
    MainWindow migrated(prefs);
    migrated.setAttribute(Qt::WA_DeleteOnClose, false);
    migrated.activateManuscript(false);
    auto *editor = migrated.editor();
    CHECK(waitFor([&] { return editor->hasFocus(); }));
    auto &bindings = migrated.commandRegistry();
    CHECK(bindings.hint("switchManuscriptView") == "F18" && bindings.hint("writingView") == "F19");
    CHECK(bindings.hint("mono.delete").isEmpty() && bindings.hint("mono.copy").contains("Ctrl+Alt+9"));
    CHECK(bindings.hint("editImage") == "F21" && bindings.hint("change-divider-style") == "F22");
    auto *pretty = migrated.findChild<QAction *>("prettyTextView");
    auto *writing = migrated.findChild<QAction *>("writingView");
    CHECK(pretty->text().contains("F18") && !writing->text().contains("F18"));
    key(editor, Qt::Key_F18);
    CHECK(editor->isReadOnly() && writing->text().contains("F18") && !pretty->text().contains("F18"));
    key(editor, Qt::Key_F19);
    CHECK(!editor->showManuscriptMarkup());
    key(editor, Qt::Key_F19);
    CHECK(!editor->showManuscriptMarkup());
    key(editor, Qt::Key_F9, Qt::ControlModifier | Qt::ShiftModifier);
    CHECK(!editor->showManuscriptMarkup());
    key(editor, Qt::Key_F18);
    migrated.newTab();
    CHECK(!migrated.editor()->showManuscriptMarkup() && pretty->text().contains("F18"));
    key(migrated.editor(), Qt::Key_Tab, Qt::ControlModifier | Qt::ShiftModifier);
    CHECK(migrated.editor() == editor && editor->showManuscriptMarkup() && writing->text().contains("F18"));

    Preferences cleared(directory.filePath("cleared.ini"));
    cleared.settings().setValue("shortcuts/prettyTextView", QStringList{});
    MainWindow empty(cleared);
    empty.setAttribute(Qt::WA_DeleteOnClose, false);
    empty.activateManuscript(false);
    CHECK(empty.commandRegistry().hint("switchManuscriptView").isEmpty());
    key(empty.editor(), Qt::Key_F9, Qt::ControlModifier | Qt::ShiftModifier);
    CHECK(!empty.editor()->showManuscriptMarkup());
}

QStringList announcements;
void recordAccessibilityEvent(QAccessibleEvent *event)
{
    if (!event->object() || event->object()->objectName() != "copyHint") return;
#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
    if (event->type() == QAccessible::Announcement)
        announcements.append(static_cast<QAccessibleAnnouncementEvent *>(event)->message());
#else
    if (event->type() == QAccessible::Alert)
        announcements.append(qobject_cast<QLabel *>(event->object())->text());
#endif
}

void clipboard()
{
    const QString first = QStringLiteral(" Bóci 1: Sea: At the port.");
    const QString last = QStringLiteral("Bóci 42: End: At the lighthouse.");
    QString text = QStringLiteral("A very long collection title//") + first + "\n";
    // Give the page enough wrapped lines to scroll on a large desktop.
    for (int i = 2; i < 42; ++i)
        text += QStringLiteral("Bóci %1: Waves:").arg(i) + QStringLiteral(" Blue.").repeated(54) + "\n";
    text += last + "\n\n";
    Window w(text);
    auto *e = w.editor;
    auto &registry = w.window.commandRegistry();
    auto *board = QApplication::clipboard();
    const auto previous = QAccessible::installUpdateHandler(recordAccessibilityEvent);
    const int start = int(text.indexOf("port"));
    w.select(start);
    key(e, Qt::Key_Q, Qt::ControlModifier);
    same(board->text(), first);
    auto *hint = w.window.findChild<QLabel *>("copyHint");
    CHECK(hint && hint->isVisible() && hint->focusPolicy() == Qt::NoFocus && hint->testAttribute(Qt::WA_TransparentForMouseEvents));
    CHECK(!hint->geometry().intersects(e->cursorRect()) && e->viewport()->rect().contains(hint->geometry()));
    same(hint->text(), "Bóci 1 copied to the clipboard.");
    CHECK(announcements.size() == 1 && announcements.first() == hint->text());
    CHECK(e->textCursor().position() == start && !e->textCursor().hasSelection() && e->hasFocus());
    CHECK(!waitFor([&] { return !hint->isVisible(); }, 650));
    key(e, Qt::Key_1, Qt::ControlModifier);
    QElapsedTimer timer;
    timer.start();
    same(board->text(), "bóci 1");
    same(hint->text(), "Header “bóci 1” copied to the clipboard.");
    CHECK(announcements.size() == 2 && announcements.last() == hint->text());
    CHECK(waitFor([&] { return !hint->isVisible(); }, 3300));
    CHECK(timer.elapsed() >= 1700 && timer.elapsed() < 3000 && announcements.size() == 2);
    type(e,"s");
    same(e->manuscriptText(), QString(text).insert(start, "s"));
    e->undo();

    const int end = int(text.indexOf("lighthouse"));
    w.select(end, end + 5);
    const int scroll = e->verticalScrollBar()->value();
    CHECK(scroll > 0);
    if (board->supportsSelection()) board->setText("Independent X11 selection", QClipboard::Selection);
    key(e, Qt::Key_Q, Qt::ControlModifier);
    same(board->text(), last);
    same(hint->text(), "Bóci 42 copied to the clipboard.");
    CHECK(!hint->geometry().intersects(e->cursorRect()) && e->viewport()->rect().contains(hint->geometry()));
    const auto target = QTextCursor(e->document()->firstBlock());
    CHECK(registry.availableAt("copy-crumb", target) && registry.invokeAt("copy-crumb", target));
    same(board->text(), first);
    same(hint->text(), "Bóci 1 copied to the clipboard.");
    CHECK(e->textCursor().position() == end && e->textCursor().anchor() == end + 5);
    CHECK(e->hasFocus() && e->verticalScrollBar()->value() == scroll);
    if (board->supportsSelection()) same(board->text(QClipboard::Selection), "Independent X11 selection");
    type(e,"boat");
    same(e->manuscriptText(), QString(text).replace(end, 5, "boat"));
    QAccessible::installUpdateHandler(previous);
    w.select(int(e->manuscriptText().size()));
    board->setText("Retain these words");
    e->copyCrumb();
    e->copyHeader();
    CHECK(!hint->isVisible() && !registry.availableAt("copy-crumb", e->textCursor()));
    same(board->text(), "Retain these words");
    e->loadText("A long sentence.\nAnother paragraph.");
    w.select(4,8);
    key(e, Qt::Key_1, Qt::ControlModifier);
    same(board->text(), "Retain these words");
    key(e, Qt::Key_Q, Qt::ControlModifier);
    same(board->text(), "A long sentence.");
    same(hint->text(), "Paragraph copied to the clipboard.");
    CHECK(e->textCursor().position() == 4 && e->textCursor().anchor() == 8);
}

void counts()
{
    QString first = QStringLiteral("Title with many words that do not count toward the limit//Crumb 1: Notes:") + QStringLiteral(" a").repeated(116);
    QString second = QStringLiteral("Crumb 2: Onslaught #1:") + QStringLiteral(" a").repeated(30);
    Window w(first+"\n"+second);
    auto *e = w.editor;
    auto *label = w.window.findChild<QLabel *>("wordCount");
    const auto digits = [label](int number, bool warning) {
        CHECK(label && label->isVisible());
        QTextDocument value;
        value.setHtml(label->text());
        same(value.toPlainText().simplified(), QStringLiteral("Words %1").arg(number));
        QTextCursor digits(&value);
        digits.movePosition(QTextCursor::End);
        digits.movePosition(QTextCursor::PreviousCharacter, QTextCursor::KeepAnchor);
        const auto color = digits.charFormat().foreground().color();
        CHECK((digits.charFormat().fontWeight() >= QFont::Bold) == warning);
        CHECK((color.red() > color.green() + 50 && color.red() > color.blue() + 50) == warning);
        digits.setPosition(1);
        CHECK(digits.charFormat().fontWeight() < QFont::Bold);
    };
    w.select(int(first.size()));
    digits(119, false);
    type(e," a");
    digits(120, false);
    // End the first typing group before the second word.
    key(e,Qt::Key_Left);
    key(e,Qt::Key_Right);
    type(e," b");
    digits(121, true);
    key(e,Qt::Key_Z,Qt::ControlModifier);
    digits(120, false);
    key(e,Qt::Key_Z,Qt::ControlModifier | Qt::ShiftModifier);
    digits(121, true);
    w.select(int(e->manuscriptText().size()));
    digits(34, false);
    type(e," c");
    digits(35, true);
    key(e,Qt::Key_Z,Qt::ControlModifier);
    digits(34, false);
    key(e,Qt::Key_Z,Qt::ControlModifier | Qt::ShiftModifier);
    digits(35, true);
    key(e,Qt::Key_Backspace);
    digits(34, false);
    w.select(10);
    digits(121,true);
    QApplication::clipboard()->setText(" new words");
    w.select(int(first.size()));
    key(e,Qt::Key_V,Qt::ControlModifier);
    digits(123,true);
}

DialogAction linkDialog(const QString &label, const QString &address, const QString &newLabel = {},
                        const QString &newAddress = {}, std::function<void()> whileOpen = {})
{
    return [=](QDialog *dialog) {
        CHECK(dialog->objectName() == "hyperlinkDialog");
        auto *words = dialog->findChild<QLineEdit *>("linkWords");
        auto *url = dialog->findChild<QLineEdit *>("linkAddress");
        CHECK(words && url);
        same(words->text(), label);
        same(url->text(), address);
        if (!newLabel.isEmpty()) {
            CHECK(!words->isReadOnly());
            words->setText(newLabel);
        }
        if (!newAddress.isEmpty()) url->setText(newAddress);
        if (whileOpen) whileOpen();
        if (newAddress.isEmpty() && newLabel.isEmpty()) dialog->reject();
        else dialog->accept();
    };
}

void hyperlinks()
{
    const auto original = QStringLiteral("The ◂red▸ ferry.");
    Window w(original);
    auto *e = w.editor;
    auto &registry = w.window.commandRegistry();
    const auto shortcut = [&](DialogAction respond) {
        answerNextDialog(respond);
#ifdef Q_OS_MACOS
        key(e,Qt::Key_J,Qt::MetaModifier);
#else
        key(e,Qt::Key_J,Qt::ControlModifier);
#endif
    };
    w.select(4,9);
    w.click("Insert|Hyperlink…", linkDialog("red", {}, {}, "island"));
    const QString first = QStringLiteral("The ◖◂red▸◗ (island) ferry.");
    same(e->manuscriptText(), first);
    w.select(7);
    CHECK(registry.availableAt("editExistingHyperlink", e->textCursor()));
    w.click("Insert|Edit Hyperlink…", linkDialog("red", "island", "blue", "coast"));
    const auto blue = QStringLiteral("The ◖◂blue▸◗ (coast) ferry.");
    same(e->manuscriptText(), blue);
    const int start = int(blue.indexOf("blue"));
    w.select(start+1);
    shortcut(linkDialog("blue", "coast"));
    CHECK(e->textCursor().position() == start+1 && !e->textCursor().hasSelection());
    w.select(start, start+4);
    shortcut(linkDialog("blue", "coast"));
    CHECK(e->textCursor().position() == start && e->textCursor().anchor() == start+4);
    w.select(start+1, start+3);
    w.click("Insert|Edit Hyperlink…", linkDialog("blue", "coast"));
    CHECK(e->textCursor().position() == start+1 && e->textCursor().anchor() == start+3);
    shortcut(linkDialog("lu", {}));
    CHECK(e->textCursor().position() == start+1 && e->textCursor().anchor() == start+3);
    same(e->manuscriptText(), blue);

    e->loadText("A ferry.");
    w.select(2);
    shortcut(linkDialog({}, {}, "blue ", "bay"));
    CHECK(e->manuscriptText().contains("blue") && e->manuscriptText().contains("(bay)"));
    e->loadText("See https://example.com/port today.");
    w.select(12);
    shortcut(linkDialog("https://example.com/port", "https://example.com/port", {}, "https://example.org/bay"));
    same(e->manuscriptText(),"See https://example.org/bay today.");
    w.select(12);
    w.click("Insert|Edit Hyperlink…", linkDialog("https://example.org/bay","https://example.org/bay","Harbor",{}));
    same(e->manuscriptText(), "See ◖Harbor◗ (https://example.org/bay) today.");

    const QString overlap = QStringLiteral("◖◂ab▸◗ (west) and ◖◃cd▹◗ (east)");
    e->loadText(overlap);
    w.select(int(overlap.indexOf("ab"))+1, int(overlap.indexOf("cd"))+1);
    CHECK(!registry.availableAt("editExistingHyperlink", e->textCursor()));
    shortcut(linkDialog("b and c", {}, {}, "bridge"));
    const auto expected = QStringLiteral("◖◂a▸◗ (west)◖◂b▸ and ◃c▹◗ (bridge)◖◃d▹◗ (east)");
    same(e->manuscriptText(), expected);
    auto bindings = registry.active();
    bindings["editHyperlink"] = {QKeySequence("Ctrl+Alt+9, J")};
    CHECK(registry.apply(bindings));
    w.select(2);
    key(e, Qt::Key_9, Qt::ControlModifier | Qt::AltModifier);
    CHECK(registry.pending());
    answerNextDialog(linkDialog("a","west"));
    key(e, Qt::Key_J, {}, "j");
    CHECK(!registry.pending());
    same(e->manuscriptText(),expected);
    auto *status = w.window.findChild<QLabel *>("documentStatus");
    CHECK(status && status->text() != "Saved");
    key(e, Qt::Key_S, Qt::ControlModifier);
    // The disk changes before the editor receives the save result.
    CHECK(waitFor([&] { return status->text() == "Saved"; },5000));
    QFile saved(w.path);
    CHECK(saved.open(QIODevice::ReadOnly));
    CHECK(saved.readAll() == expected.toUtf8());
    saved.close();
    w.window.closeCurrentTab();
    CHECK(waitFor([&] { return w.window.path() != w.path; }));
    MainWindow reopened(w.preferences);
    reopened.setAttribute(Qt::WA_DeleteOnClose, false);
    CHECK(reopened.loadDocument(w.path));
    same(reopened.editor()->manuscriptText(), expected);
}

void changedTargets()
{
    Window w("A calm sea.");
    w.select(2,6);
    w.click("Insert|Hyperlink…",linkDialog("calm", {}, {}, "map", [&] {
        w.editor->document()->markContentsDirty(0, 3);
    }));
    same(w.editor->manuscriptText(), "A ◖calm◗ (map) sea.");
    w.editor->undo();
    w.select(2,6);
    w.click("Insert|Hyperlink…",linkDialog("calm", {}, {}, "map", [&] {
        QTextCursor cursor(w.editor->document());
        cursor.setPosition(3);
        cursor.insertText("x");
    }));
    same(w.editor->manuscriptText(), "A cxalm sea.");
    auto *notice = w.window.findChild<QLabel *>("notice");
    CHECK(notice && notice->isVisible() && !notice->text().isEmpty());

    Window other("A safe manuscript.");
    const auto original = other.path;
    const auto another = other.directory.filePath("Second.pretty.txt");
    write(another, "The tide.");
    CHECK(other.window.openDocumentInTab(another));
    other.editor = other.window.editor();
    other.select(4,8);
    other.click("Insert|Hyperlink…",linkDialog("tide", {}, {}, "island", [&] {
        other.window.closeCurrentTab();
        QApplication::processEvents();
        QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    }));
    CHECK(waitFor([&] { return other.window.tabCount() == 1; }));
    same(other.window.path(), original);
    same(other.window.editor()->manuscriptText(),"A safe manuscript.");
    same(read(another), "The tide.");
    notice = other.window.findChild<QLabel *>("notice");
    CHECK(notice && notice->isVisible() && !notice->text().isEmpty());
}
void table()
{
    const auto source = QStringLiteral("┌──────┬──────┐\n│ Ada  │ Tea  │\n├──────┼──────┤\n│ Bob  │ Soup │\n└──────┴──────┘");
    Window w(source);
    auto *e = w.editor;
    auto &registry = w.window.commandRegistry();
    auto *menu = w.menu("Table");
    w.select(int(source.indexOf("Ada")));
    CHECK(menu->isEnabled() && named(menu,"Change Column Width…")->isEnabled());
    CHECK(!named(menu,"Insert Table…")->isEnabled());
    auto target = [&](const QString &word) {
        QTextCursor cursor(e->document());
        const auto start = e->manuscriptText().indexOf(word);
        CHECK(start > 0);
        cursor.setPosition(int(start)+1);
        return cursor;
    };
    const auto separate = target("Soup");
    CHECK(registry.availableAt("tableColumnWidth", separate));
    answerNextDialog([](QDialog *dialog) {
        auto *width = qobject_cast<QInputDialog *>(dialog);
        CHECK(width && width->intValue() == 4);
        width->setIntValue(5);
        dialog->accept();
    });
    CHECK(registry.invokeAt("tableColumnWidth", separate));
    auto parsed = PrettyTable::parse(e->manuscriptText().split('\n'));
    CHECK(parsed && parsed->table.widths == QList<int>({3,5}));
    same(parsed->table.rows[1][1],"Soup");
    w.select(int(e->manuscriptText().indexOf("Ada")));
    CHECK(registry.invokeAt("tableDeleteRow", target("Soup")));
    parsed = PrettyTable::parse(e->manuscriptText().split('\n'));
    CHECK(parsed && parsed->table.rows.size() == 1);
    same(parsed->table.rows[0][0],"Ada");
    same(parsed->table.rows[0][1],"Tea");
    w.click("Format|Pretty Text");
    CHECK(!menu->isEnabled());
    CHECK(!registry.invokeAt("tableDeleteRow", target("Ada")));
    CHECK(!registry.availableAt("tableColumnWidth",target("Tea")));
    w.click("Format|Edit Pretty Text");
    w.select(target("Tea").position());
    CHECK(e->showManuscriptMarkup() && !e->isReadOnly());
    CHECK(menu->isEnabled() && named(menu,"Change Column Width…")->isEnabled());
    CHECK(registry.availableAt("tableColumnWidth",e->textCursor()));
    w.click("Table|Change Column Width…",[](QDialog *dialog) {
        auto *width = qobject_cast<QInputDialog *>(dialog);
        CHECK(width && width->intValue() == 5);
        width->setIntValue(4);
        dialog->accept();
    });
    parsed = PrettyTable::parse(e->manuscriptText().split('\n'));
    CHECK(parsed && parsed->table.widths == QList<int>({4,4}));
    CHECK(e->showManuscriptMarkup() && !e->isReadOnly());
    same(parsed->table.rows[0][0],"Ada");
    same(parsed->table.rows[0][1],"Tea");
    w.click("Format|Writing View");

    auto example = PrettyTable::Table::create(2,2,70,PrettyTable::Border::Fine);
    CHECK(example && example->setCell(0,0,"Ada") && example->setCell(0,1,"◖port◗ (island)"));
    CHECK(example->setCell(1,0,"● CrumbWriter.png ○") && example->setCell(1,1,"Bob"));
    const auto layout = example->render();
    e->loadText(layout.lines.join('\n'));
    auto cell = [&](int row,int column,int offset) {
        const auto p = layout.source({row,column,offset});
        return e->document()->findBlockByNumber(p.line).position()+p.offset;
    };
    w.select(cell(1,0,1));
    w.status("Image · CrumbWriter.png");
    w.select(cell(0,1,3));
    w.status("Link · island");
    w.click("Insert|Edit Hyperlink…",linkDialog("port","island","bay","coast"));
    parsed = PrettyTable::parse(e->manuscriptText().split('\n'));
    CHECK(parsed);
    same(parsed->table.rows[0][1],"◖bay◗ (coast)");
    same(parsed->table.rows[1][0],"● CrumbWriter.png ○");
    same(parsed->table.rows[0][0],"Ada");
    w.select(int(e->manuscriptText().indexOf("Ada")));
    auto *status = w.window.findChild<QLabel *>("documentStatus");
    CHECK(status && !status->text().startsWith("Link") && !status->text().startsWith("Image"));
    e->loadText("Book//Crumb 1: Sea: A ferry.");
    w.select(14);
    CHECK(!menu->isEnabled() && !registry.availableAt("tableInsert",e->textCursor()));
}

void images()
{
    Window w("Before\n\nAfter");
    auto *e = w.editor;
    auto *edit = named(w.menu("Insert"),"Edit Image…");
    CHECK(!edit->isEnabled());
    const QColor ink(239,13,137);
    QImage original(140,90,QImage::Format_RGB32);
    original.fill(ink);
    CHECK(original.save(w.directory.filePath("CrumbWriter.png")));
    int dialogs = 0;
    auto settings = [&](int expected, int replacement) {
        return [&,expected,replacement](QDialog *dialog) {
            ++dialogs;
            CHECK(dialog->objectName() == "imageDialog");
            auto *address = dialog->findChild<QLineEdit *>("imageAddress");
            CHECK(address);
            const auto choices = dialog->findChildren<QComboBox *>();
            CHECK(choices.size() == 3);
            QSpinBox *percent = nullptr;
            for (auto *spin : dialog->findChildren<QSpinBox *>())
                if (spin->suffix() == "%") percent = spin;
            CHECK(percent);
            if (expected) {
                same(address->text(),"CrumbWriter.png");
                CHECK(choices[0]->currentIndex() == 2 && choices[1]->currentIndex() == 2);
                CHECK(choices[2]->currentIndex() == 1 && percent->value() == expected);
            } else {
                CHECK(address->text().isEmpty());
                address->setText("CrumbWriter.png");
                choices[0]->setCurrentIndex(2);
                choices[1]->setCurrentIndex(2);
                choices[2]->setCurrentIndex(1);
            }
            percent->setValue(replacement);
            dialog->accept();
        };
    };
    const auto source = [](int percent) {
        return QStringLiteral("Before\n● (%1%,>,~) CrumbWriter.png ○\nAfter").arg(percent);
    };
    w.select(7);
    w.click("Insert|Image…", settings(0,30));
    same(e->manuscriptText(),source(30));
    w.select(8);
    CHECK(edit->isEnabled());
    w.status("Image · CrumbWriter.png");
    w.click("Insert|Edit Image…",settings(30,35));
    same(e->manuscriptText(),source(35));
    auto *view = e->viewport();
    const auto onPicture = [&] {
        QPoint point;
        CHECK(waitFor([&] {
            const auto image = view->grab().toImage();
            const auto ratio = image.devicePixelRatio();
            QRect painted;
            for (int y=4; y<image.height()-4; y+=6)
                for (int x=4; x<image.width()-4; x+=6)
                    if (image.pixelColor(x,y) == ink)
                        painted = painted.united(QRect(x,y,1,1));
            if (painted.width() < 12 || painted.height() < 12) return false;
            point = painted.center() / ratio;
            return true;
        }));
        return point;
    };
    w.select(2);
    CHECK(!edit->isEnabled());
    // At 35%, the left edge of a right-aligned picture often falls
    // between pixels. Hit the first painted pixel at half its height.
    if (view->devicePixelRatioF() == 1) {
        const int initial = e->width();
        const int minimum = e->minimumWidth(), maximum = e->maximumWidth();
        for (int i = 0; i < 20; ++i) {
            e->setFixedWidth(initial-i);
            QApplication::processEvents();
            const auto middle = onPicture();
            const auto pixels = view->grab().toImage();
            CHECK(pixels.pixelColor(middle) == ink);
            int x = middle.x();
            while (x > 0 && pixels.pixelColor(x-1,middle.y()) == ink) --x;
            const auto center = e->characterUnderPointer(middle);
            const auto edge = e->characterUnderPointer(QPoint(x,middle.y()));
            CHECK(center == source(35).indexOf(u'●'));
            if (edge != center)
                std::fprintf(stderr,"Viewport width %d, first painted pixel %d, expected character %d, observed %d.\n",
                             view->width(),x,center,edge);
            CHECK(edge == center);
        }
        e->setMinimumWidth(minimum);
        e->setMaximumWidth(maximum);
        QApplication::processEvents();
    }
    auto point = onPicture();
    answerNextDialog(settings(35,40));
    mouse(view,QEvent::MouseButtonDblClick,point);
    CHECK(dialogs == 3);
    same(e->manuscriptText(),source(40));
    w.select(2);
    point = onPicture();
    QContextMenuEvent rightClick(QContextMenuEvent::Mouse,point,view->mapToGlobal(point));
    QTimer::singleShot(0, [&] {
        auto *popup = qobject_cast<QMenu *>(QApplication::activePopupWidget());
        CHECK(popup);
        auto *action = named(popup,"Edit Image…");
        clickItem(popup,action,settings(40,45));
    });
    QApplication::sendEvent(view,&rightClick);
    CHECK(dialogs == 4);
    same(e->manuscriptText(),source(45));
}

void location()
{
    const auto url = QStringLiteral("https://example.com/")+QStringLiteral("harbor/").repeated(50)+"pier";
    Window w("A ◖short trip◗ (island) and ◖the ferry◗ ("+url+").");
    auto *e = w.editor;
    auto *status = w.window.findChild<QLabel *>("documentStatus");
    w.select(5);
    w.status("Link · island");
    key(e,Qt::Key_Space,Qt::ControlModifier);
    CHECK(e->viSelectionActive() && !status->text().startsWith("Link") && !status->text().isEmpty());
    key(e,Qt::Key_Escape);
    CHECK(!e->viSelectionActive());
    w.status("Link · island");
    w.select(0);
    CHECK(!status->text().startsWith("Link") && !status->toolTip().contains("island"));
    w.window.resize(720,580);
    w.select(int(e->manuscriptText().indexOf("ferry")));
    CHECK(status->isVisible() && status->text().startsWith("Link · ") && !status->text().contains(url));
    CHECK(status->focusPolicy() & Qt::TabFocus);
    CHECK(status->toolTip().contains(url));
    auto *interface = QAccessible::queryAccessibleInterface(status);
    CHECK(interface && interface->text(QAccessible::Name).contains(url));
    status->setFocus(Qt::TabFocusReason);
    CHECK(waitFor([&] { return status->hasFocus(); }));
    CHECK(waitFor([&] { return QToolTip::text() == status->toolTip(); }));
    e->setFocus();
    w.select(0);
    CHECK(!(status->focusPolicy() & Qt::TabFocus));
    CHECK(!status->toolTip().contains(url) && !interface->text(QAccessible::Name).contains(url));
}

void navigation()
{
    const auto text = QStringLiteral("Ask the doctor.\nA red boat.\nA slow ferry.");
    Window w(text);
    auto *e = w.editor;
    w.select(9);
    key(e,Qt::Key_F7);
    auto *thesaurus = w.window.findChild<QDialog *>("offlineThesaurus");
    CHECK(thesaurus && thesaurus->isVisible());
    auto *matches = thesaurus->findChild<QTreeWidget *>("thesaurusResults");
    CHECK(matches);
    const auto alternatives = matches->findItems("physician",Qt::MatchExactly | Qt::MatchRecursive);
    CHECK(!alternatives.isEmpty());
    matches->setCurrentItem(alternatives.first());
    key(matches,Qt::Key_Return);
    same(e->manuscriptText(),"Ask the physician.\nA red boat.\nA slow ferry.");
    w.window.activateManuscript(false);
    CHECK(waitFor([&] { return e->hasFocus(); }));
    key(e,Qt::Key_Z,Qt::ControlModifier);
    same(e->manuscriptText(),text);
    w.select(int(text.indexOf("red")));
    w.click("Navigate|Add bookmark…");
    auto *form = w.window.findChild<QDialog *>("bookmarkEditWindow");
    CHECK(form && form->isVisible());
    auto *category = form->findChild<QComboBox *>("bookmarkCategory");
    CHECK(category && category->lineEdit());
    category->setEditText("Harbor");
    key(category->lineEdit(),Qt::Key_Return);
    const auto companion = ManuscriptPath::companion(w.path,".bookmarks");
    CHECK(waitFor([&] { return !form->isVisible() && QFile::exists(companion); }));
    CHECK(read(companion).contains("Harbor"));
    w.window.activateManuscript(false);
    w.select(int(text.size()));
    w.click("Navigate|Bookmarks…");
    auto *browser = w.window.findChild<QDialog *>("bookmarkWindow");
    CHECK(browser && browser->isVisible());
    auto *query = browser->findChild<QLineEdit *>("bookmarkFilter");
    CHECK(query);
    query->setText("Harbor");
    key(query,Qt::Key_Return);
    CHECK(waitFor([&] { return !browser->isVisible() && e->textCursor().blockNumber() == 1; }));
    same(e->textCursor().block().text(),"A red boat.");
    same(e->manuscriptText(),text);

    Window list("1. A\n2. B\n3. C\n4. D");
    list.click("Format|Pretty Text");
    list.click("Format|Edit Pretty Text");
    list.select(5,10);
    key(list.editor,Qt::Key_Delete);
    list.click("Format|Writing View");
    same(list.editor->manuscriptText(),"1. A\n3. C\n4. D");
    list.select(3);
    list.click("Edit|Renumber Current List");
    same(list.editor->manuscriptText(),"1. A\n2. C\n3. D");
    key(list.editor,Qt::Key_Z,Qt::ControlModifier);
    same(list.editor->manuscriptText(),"1. A\n3. C\n4. D");
}

void vocabulary()
{
    Window w("Book//Crumb 1: Sea: Ada boards the ferry.\nCrumb 2: Ship: Ada leaves the ferry.");
    auto *e = w.editor;
    const auto source = e->manuscriptText();
    for (const bool recurring : {false,true}) {
        const auto term = recurring ? QStringLiteral("ferry") : QStringLiteral("Ada");
        const auto prefix = recurring ? QStringLiteral("recurring") : QStringLiteral("characters");
        const int position = int(source.indexOf(term));
        w.select(position,position+int(term.size()));
        key(e,recurring ? Qt::Key_R : Qt::Key_C,Qt::ControlModifier | Qt::ShiftModifier);
        auto *items = w.window.findChild<QListView *>(prefix+"List");
        CHECK(items && waitFor([&] { return items->model()->rowCount() == 1; }));
        auto *search = w.window.findChild<QLineEdit *>(prefix+"Search");
        w.window.activateManuscript(false);
        w.select(0);
        key(e,recurring ? Qt::Key_2 : Qt::Key_1,Qt::ControlModifier | Qt::ShiftModifier);
        CHECK(search && waitFor([&] { return search->hasFocus(); }));
        search->setText(term);
        CHECK(items->currentIndex().row() == 0);
        key(search,Qt::Key_Return);
        auto *results = w.window.findChild<QTableView *>("synonymMatches");
        CHECK(results && waitFor([&] { return results->model()->rowCount() == 2; }));
        results->setCurrentIndex(results->model()->index(1,1));
        key(results,Qt::Key_Return);
        CHECK(waitFor([&] { return e->textCursor().selectionStart() == source.lastIndexOf(term); }));
        same(e->textCursor().selectedText(), term);
        same(e->manuscriptText(),source);
        w.window.activateManuscript(false);
        CHECK(waitFor([&] { return e->hasFocus(); }));
    }
    w.preferences.settings().setValue("editor/spell-check", true);
    w.window.applyPreferences();
    e->loadText("Ask the doctor.\nA Blepik.");
    w.select(0);
    key(e,Qt::Key_F8);
    auto *review = w.window.findChild<QDialog *>("spellingReview");
    CHECK(review && waitFor([&] { return e->textCursor().selectedText() == "Blepik"; }));
    auto *correction = review->findChild<QLineEdit *>("spellingReplacement");
    auto *replace = review->findChild<QPushButton *>("spellingReplaceAll");
    CHECK(correction && replace);
    correction->setText("boat");
    replace->click();
    CHECK(waitFor([&] { return e->manuscriptText() == "Ask the doctor.\nA boat."; }));
    review->close();
}

} // namespace

int main(int argc, char **argv)
{
    QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
    QTemporaryDir directory;
    if (!directory.isValid()) return 1;
    qputenv("XDG_DATA_HOME", directory.path().toUtf8());
    qputenv("XDG_CONFIG_HOME", directory.path().toUtf8());
    QApplication app(argc, argv);
    app.setQuitOnLastWindowClosed(false);
    struct Trial { const char *name; void (*run)(); };
    const Trial trials[] = {
        {"registry",registry}, {"menus",menusAndBlocks}, {"views",viewsAndShortcuts},
        {"clipboard",clipboard}, {"counts",counts},
        {"hyperlinks",hyperlinks}, {"targets",changedTargets}, {"table",table},
        {"images",images}, {"location",location},
        {"navigation",navigation}, {"vocabulary",vocabulary},
    };
    bool ran = false;
    for (const auto &trial : trials) {
        if (argc > 1 && QString::fromLocal8Bit(argv[1]) != trial.name) continue;
        scenario = trial.name;
        ran = true;
        trial.run();
        QApplication::sendPostedEvents(nullptr,QEvent::DeferredDelete);
        std::printf("Passed %s\n", scenario);
    }
    return ran ? 0 : 1;
}
