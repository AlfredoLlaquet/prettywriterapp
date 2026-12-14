#pragma once

// Native editing tests share this temporary manuscript and the actual menu,
// dialog, pointer and keyboard gestures. Each test supplies its own results.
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
#include <QPointer>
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
    QPointer<QWidget> receiver(target);
    QApplication::sendEvent(target, &down);
    QKeyEvent up(QEvent::KeyRelease, code, modifiers, text);
    if (receiver) QApplication::sendEvent(receiver, &up);
    QApplication::processEvents();
}

inline void type(ManuscriptEditor *editor, const QString &word)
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
    QPointer<QMenu> openMenu(popup);
    mouse(popup,QEvent::MouseButtonPress,center);
    mouse(popup,QEvent::MouseButtonRelease,center);
    CHECK(waitFor([&] { return !openMenu || !openMenu->isVisible(); }));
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
        resumeAfterPopup();
    }

    void resumeAfterPopup()
    {
        // Qt's offscreen driver can leave a hidden popup active on macOS.
        // Supply the window activation a desktop normally sends. Let the
        // editor decide which child receives focus so the tests can check it.
        if (QApplication::platformName() == "offscreen" && !window.isActiveWindow()
            && !QApplication::activeModalWidget() && !QApplication::activePopupWidget()
            && (!QApplication::activeWindow() || !QApplication::activeWindow()->isVisible())) {
            window.activateWindow();
            CHECK(waitFor([&] { return window.isActiveWindow(); }));
        }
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

} // namespace
