// A standard Qt generic plugin drives the installed executable through its
// widgets. It does not link to, import, or call Pretty Writer's editor code.
#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileDialog>
#include <QGenericPlugin>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeyEvent>
#include <QMenu>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollBar>
#include <QTabWidget>
#include <QTextBlock>
#include <QThread>
#include <QTimer>
#include <QTreeWidget>
#include <cstdio>

namespace {
QString label(QString text) { return text.section('\t', 0, 0).remove('&'); }
QWidget *manuscriptWindow() {
    for (auto *w : QApplication::topLevelWidgets())
        if (w->isVisible() && w->objectName() == "manuscriptWindow") return w;
    return nullptr;
}
void key(QWidget *w, int value, Qt::KeyboardModifiers modifiers = {}, const QString &text = {}) {
    QKeyEvent down(QEvent::KeyPress, value, modifiers, text);
    QApplication::sendEvent(w, &down);
    QKeyEvent up(QEvent::KeyRelease, value, modifiers, text);
    QApplication::sendEvent(w, &up);
}
template <typename F> bool waitFor(F ready, int ms = 5000) {
    QElapsedTimer clock;
    clock.start();
    do {
        QApplication::processEvents(QEventLoop::AllEvents, 15);
        if (ready()) return true;
        QThread::msleep(2);
    } while (clock.elapsed() < ms);
    return false;
}
void output(const QString &path, const QByteArray &bytes) {
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate) || f.write(bytes) != bytes.size() || !f.flush())
        qFatal("Unable to record test evidence");
}
QPlainTextEdit *editor(QWidget *w) {
    auto *tabs = w->findChild<QTabWidget *>("manuscript");
    return tabs ? qobject_cast<QPlainTextEdit *>(tabs->currentWidget()) : nullptr;
}
QJsonObject snapshot(QWidget *w) {
    const auto *e = editor(w);
    const auto *tabs = w->findChild<QTabWidget *>("manuscript");
    if (!e || !tabs) return {};
    const auto cursor = e->textCursor();
    const auto title = tabs->tabText(tabs->currentIndex());
    return {{"text",e->toPlainText()}, {"position",cursor.position()}, {"anchor",cursor.anchor()},
            {"focus",e->hasFocus()}, {"dirty",title.startsWith(QStringLiteral("• "))},
            {"line",cursor.blockNumber()}, {"scroll",e->verticalScrollBar()->value()},
            {"readonly",e->isReadOnly()}, {"tab",title}, {"tabs",tabs->count()}};
}
QString perform(const QJsonObject &s, QWidget *w) {
    const auto op = s.value("action").toString(), argument = s.value("value").toString();
    auto *e = editor(w);
    if (!e) return "The active tab has no editor.";
    if (op == "inspect") return {};
    if (op == "type") {
        for (const auto c : argument) key(e, c.toUpper().unicode(), {}, QString(c));
    } else if (op == "key") {
        const auto seq = QKeySequence::fromString(argument, QKeySequence::PortableText);
        if (seq.count() != 1) return "Expected one key combination.";
        key(e, seq[0].key(), seq[0].keyboardModifiers());
    } else if (op == "paste") {
        QApplication::clipboard()->setText(argument);
        key(e, Qt::Key_V, Qt::ControlModifier);
    } else if (op == "menu") {
        auto parts = argument.split('|');
        if (parts.size() != 2) return "Specify a menu and an item.";
        for (auto *m : w->findChildren<QMenu *>()) {
            if (label(m->title()) != parts[0]) continue;
            for (auto *a : m->actions()) {
                if (label(a->text()) != parts[1] || !a->isEnabled()) continue;
                m->popup(w->mapToGlobal(QPoint(10,25)));
                QApplication::processEvents();
                m->setActiveAction(a);
                key(m, Qt::Key_Return);
                return {};
            }
        }
        return "Cannot find enabled menu command " + argument;
    } else if (op == "confirm") {
        auto *box = w->findChild<QMessageBox *>("confirmClose");
        if (!box || !box->isVisible()) return "The close confirmation did not open.";
        QStringList found;
        for (auto *b : box->buttons()) found << label(b->text());
        const QStringList expected{"Discard and Close", "Keep Editing", "Save and Close"};
        found.sort();
        if (found != expected || !box->defaultButton() || label(box->defaultButton()->text()) != "Save and Close")
            return "Unexpected close buttons or default: " + found.join(", ");
        if (argument == "Escape") key(box, Qt::Key_Escape);
        else if (argument == "Window close") box->close();
        else {
            for (auto *b : box->buttons())
                if (label(b->text()) == argument) { b->click(); return {}; }
            return "Unknown close decision.";
        }
    } else if (op == "inventory") {
        key(e, Qt::Key_F1);
        QTreeWidget *table = nullptr;
        if (!waitFor([&] {
            for (auto *widget : QApplication::topLevelWidgets())
                if (widget->isVisible() && (table = widget->findChild<QTreeWidget *>("shortcutTable"))) return true;
            return false;
        })) return "Keyboard Shortcuts did not open.";
        QJsonArray rows;
        for (int i=0; i<table->topLevelItemCount(); ++i) {
            const auto *item = table->topLevelItem(i);
            rows.append(QJsonObject{{"id",item->data(0,Qt::UserRole).toString()},
                                    {"name",item->text(0)}, {"context",item->text(3)}});
        }
        output(QDir(QString::fromUtf8(qgetenv("PRETTYWRITER_TEST_DIRECTORY"))).filePath("commands.json"),
               QJsonDocument(rows).toJson());
        table->window()->close();
    } else if (op == "cancel-chooser") {
        for (auto *widget : QApplication::topLevelWidgets())
            if (auto *chooser = qobject_cast<QFileDialog *>(widget); chooser && chooser->isVisible()) {
                chooser->reject(); return {};
            }
        return "No file chooser to cancel.";
    } else return "Unknown editing action: " + op;
    return {};
}
void run() {
    const QDir outputDir(QString::fromUtf8(qgetenv("PRETTYWRITER_TEST_DIRECTORY")));
    if (outputDir.path() == ".") return;
    if (!waitFor([] { auto *w=manuscriptWindow(); return w && editor(w) && editor(w)->hasFocus(); })) {
        output(outputDir.filePath("first-difference.json"), "{\"error\":\"The editor did not receive startup focus.\"}");
        QApplication::exit(2); return;
    }
    auto *w = manuscriptWindow();
    QFile f(outputDir.filePath("steps.json"));
    if (!f.open(QIODevice::ReadOnly)) qFatal("Cannot open the editing steps");
    const auto steps = QJsonDocument::fromJson(f.readAll()).array();
    QFile trace(outputDir.filePath("actual.jsonl"));
    if (!trace.open(QIODevice::WriteOnly | QIODevice::Truncate)) qFatal("Cannot write observed states");
    for (int i=0; i<steps.size(); ++i) {
        const auto step = steps.at(i).toObject();
        auto error = perform(step,w);
        const auto expected = step.value("expect").toObject();
        QJsonObject actual;
        const auto matches = [&] {
            actual = snapshot(w);
            for (auto it=expected.begin(); it!=expected.end(); ++it)
                if (actual.value(it.key()) != it.value()) return false;
            return true;
        };
        bool match = false;
        if (error.isEmpty()) match = waitFor(matches, step.value("wait").toBool() ? 9000 : 140);
        QJsonObject record{{"step",i+1}, {"action",step}, {"observed",actual}};
        if (!error.isEmpty()) record.insert("error",error);
        const auto encoded = QJsonDocument(record).toJson(QJsonDocument::Compact);
        trace.write(encoded + '\n');
        trace.flush();
        if (!match) {
            output(outputDir.filePath("first-difference.json"), QJsonDocument(record).toJson());
            w->grab().save(outputDir.filePath("first-difference.png"));
            QApplication::exit(1); return;
        }
        if (step.value("capture").isString()) w->grab().save(outputDir.filePath(step.value("capture").toString()+".png"));
    }
    output(outputDir.filePath("passed"), QByteArray::number(steps.size()));
    QApplication::exit(0);
}
}
class InstalledEditingPlugin final : public QGenericPlugin {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.qt-project.Qt.QGenericPluginFactoryInterface" FILE "plugin.json")
public:
    QObject *create(const QString &key, const QString &) override {
        if (key != "prettywriter-regression" || qEnvironmentVariableIsEmpty("PRETTYWRITER_TEST_DIRECTORY")) return nullptr;
        QTimer::singleShot(0, run);
        return new QObject;
    }
};
#include "driver.moc"
