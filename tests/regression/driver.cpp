// A standard Qt generic plugin drives the installed executable through its
// widgets. It does not link to, import, or call Pretty Writer's editor code.
#include <QAction>
#include <QContextMenuEvent>
#include <QListWidget>
#include <QPointer>
#include <QAbstractTextDocumentLayout>
#include <QDesktopServices>
#include <QHelpEvent>
#include <QTextFrame>
#include <QToolButton>
#include <QToolTip>
#include <QAccessible>
#include <QScreen>
#include <QTextDocument>
#include <cmath>
#include <QApplication>
#include <QClipboard>
#include <QCryptographicHash>
#include <QFontInfo>
#include <QTextBrowser>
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
#include <QMenuBar>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPlainTextEdit>
#include <QProcess>
#include <QProcessEnvironment>
#include <QLabel>
#include <QCheckBox>
#include <QSpinBox>
#include <QInputMethodEvent>
#include <QLineEdit>
#include <QFrame>
#include <QDialogButtonBox>
#include <QFontComboBox>
#include <QStyleFactory>
#include <QPushButton>
#include <QScrollBar>
#include <QTabWidget>
#include <QTextBlock>
#include <QThread>
#include <QTimer>
#include <QTreeWidget>
#include <QWindow>
#include <cstdio>
#include "marker-measurement.h"

namespace {
QString label(QString text) { return text.section('\t', 0, 0).remove('&'); }
QWidget *manuscriptWindow() {
    for (auto *w : QApplication::topLevelWidgets())
        if (w->isVisible() && w->objectName() == "manuscriptWindow") return w;
    return nullptr;
}
void key(QWidget *w, int value, Qt::KeyboardModifiers modifiers = {}, const QString &text = {}) {
    QKeyEvent down(QEvent::KeyPress, value, modifiers, text);
    QPointer<QWidget> receiver(w);
    QApplication::sendEvent(w, &down);
    QKeyEvent up(QEvent::KeyRelease, value, modifiers, text);
    if (receiver) QApplication::sendEvent(receiver, &up);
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
QMessageBox *visibleConfirmation(QWidget *window)
{
    for (auto *box : window->findChildren<QMessageBox *>("confirmClose"))
        if (box->isVisible()) return box;
    return nullptr;
}

QFileDialog *visibleSaveAs(QWidget *window)
{
    for (auto *dialog : window->findChildren<QFileDialog *>())
        if (dialog->isVisible() && dialog->acceptMode() == QFileDialog::AcceptSave) return dialog;
    return nullptr;
}

bool dialogReady(QDialog *dialog)
{
    // On Wayland, Qt can show a dialog before the desktop delivers its
    // first frame and keyboard focus. A writer can answer it only then.
    const auto *surface = dialog ? dialog->windowHandle() : nullptr;
    if (!surface || !surface->isExposed()) return false;
    // The X11 test display has no window manager to activate a modeless
    // Save As dialog. Cancel is available by mouse as soon as it appears.
    if (!dialog->isModal() && QGuiApplication::platformName() == "xcb") return true;
    const auto *focused = QApplication::focusWidget();
    return dialog->isActiveWindow() && focused && focused->window() == dialog;
}

void captureWindow(QWidget *window, const QDir &directory, const QString &name)
{
    window->grab().save(directory.filePath(name + ".png"));
    if (auto *box = visibleConfirmation(window))
        box->grab().save(directory.filePath(name + "-dialog.png"));
    if (auto *dialog = visibleSaveAs(window))
        dialog->grab().save(directory.filePath(name + "-save-as.png"));
}

// Wayland needs an input event from the compositor to grant this client a
// popup grab and ownership of the clipboard. Events sent to Qt widgets inside
// the process do not carry the compositor's input serial.
class NativeShiftEvents : public QObject {
public:
    explicit NativeShiftEvents(QWindow *window) : window(window) {}
    bool pressed = false;
    bool released = false;
    quint32 scanCode = 0;
    quint64 pressTime = 0;
    quint64 releaseTime = 0;
protected:
    bool eventFilter(QObject *receiver, QEvent *event) override {
        if (receiver != window || !event->spontaneous() ||
            (event->type() != QEvent::KeyPress && event->type() != QEvent::KeyRelease))
            return false;
        const auto *keyEvent = static_cast<QKeyEvent *>(event);
        if (keyEvent->key() != Qt::Key_Shift || keyEvent->isAutoRepeat()) return false;
        if (event->type() == QEvent::KeyPress) {
            pressed = true;
            scanCode = keyEvent->nativeScanCode();
            pressTime = keyEvent->timestamp();
        } else if (pressed && keyEvent->nativeScanCode() == scanCode) {
            released = true;
            releaseTime = keyEvent->timestamp();
        }
        return false;
    }
private:
    QWindow *window;
};

QString establishWaylandInput(QWidget *window, const QDir &directory)
{
    const auto display = qEnvironmentVariable("PRETTYWRITER_TEST_INPUT_DISPLAY");
    if (display.isEmpty()) return {};
    if (QGuiApplication::platformName() != "wayland") return "The installed editor did not use Wayland.";
    auto *surface = window->windowHandle();
    if (!waitFor([&] { return surface && surface->isExposed(); }))
        return "The compositor did not expose the manuscript window.";
    auto *view = editor(window);
    const auto text = view->toPlainText();
    const int position = view->textCursor().position();
    const int anchor = view->textCursor().anchor();
    const int scroll = view->verticalScrollBar()->value();
    NativeShiftEvents events(surface);
    qApp->installEventFilter(&events);
    auto environment = QProcessEnvironment::systemEnvironment();
    environment.insert("DISPLAY", display);
    QString error;
    int attempts = 0;
    while (!events.released && attempts < 6) {
        ++attempts;
        QProcess input;
        input.setProcessEnvironment(environment);
        input.start("xdotool", {"key","--delay","20","Shift_L"});
        if (!input.waitForFinished(1200) || input.exitStatus() != QProcess::NormalExit || input.exitCode() != 0) {
            error = "Could not send Shift to the compositor. " + input.errorString() +
                    " " + QString::fromUtf8(input.readAllStandardError());
            break;
        }
        waitFor([&] { return events.released; }, 700);
    }
    qApp->removeEventFilter(&events);
    const auto after = view->textCursor();
    if (error.isEmpty() && !events.released)
        error = "The manuscript window did not receive a native Shift press and release.";
    if (error.isEmpty() && (!view->hasFocus() || text != view->toPlainText() ||
        position != after.position() || anchor != after.anchor() ||
        scroll != view->verticalScrollBar()->value()))
        error = "The manuscript, selection, scroll position or focus changed while establishing keyboard input.";
    const QJsonObject evidence{{"platform",QGuiApplication::platformName()},{"display",display},
        {"attempts",attempts},{"nativeShiftPressed",events.pressed},{"nativeShiftReleased",events.released},
        {"nativeScanCode",int(events.scanCode)},{"pressTime",qint64(events.pressTime)},
        {"releaseTime",qint64(events.releaseTime)},{"error",error}};
    output(directory.filePath("native-input.json"),QJsonDocument(evidence).toJson());
    return error;
}

#include "editing-observations.h"
#include "literal-observations.h"

QJsonObject snapshot(QWidget *w, const QJsonObject &expected) {
    auto *e = editor(w);
    const auto *tabs = w->findChild<QTabWidget *>("manuscript");
    if (!e || !tabs) return {};
    const auto *confirmation = visibleConfirmation(w);
    const auto *focused = QApplication::focusWidget();
    const auto cursor = e->textCursor();
    const auto title = tabs->tabText(tabs->currentIndex());
    QJsonObject result{{"text",e->toPlainText()}, {"position",cursor.position()}, {"anchor",cursor.anchor()},
            {"focus",e->hasFocus()}, {"confirmationVisible",confirmation != nullptr},
            {"confirmationFocus",confirmation && focused && focused->window() == confirmation},
            {"saveAsVisible",visibleSaveAs(w) != nullptr},
            {"dirty",title.startsWith(QStringLiteral("• "))},
            {"line",cursor.blockNumber()}, {"horizontalScroll",e->horizontalScrollBar()->value()}, {"scroll",e->verticalScrollBar()->value()},
            {"readonly",e->isReadOnly()}, {"tab",title}, {"tabs",tabs->count()}};
    const auto details = inspectEditing(w,e,expected);
    for (auto it = details.begin(); it != details.end(); ++it) result[it.key()] = it.value();
    return result;
}
void returnToWriter(QWidget *window,QPlainTextEdit *editor)
{
    // Finish the dialog gesture by activating the manuscript surface. No
    // editor command or cursor movement is involved.
    window->activateWindow();
    editor->setFocus(Qt::OtherFocusReason);
}
#include "area-observations.h"
#include "rendering-observations.h"
#include "control-observations.h"
#include "menu-observations.h"

QString perform(const QJsonObject &s, QWidget *w) {
    const auto op = s.value("action").toString(), argument = s.value("value").toString();
    auto *e = editor(w);
    if (!e) return "The active tab has no editor.";
    if (op=="context" || op=="palette" || op=="remember-click") return Menus::run(s,w);
    if (op == "accessible") return Rendering::accessible(e,s);
    if (op == "footer") return Controls::footer(w,e,s);
    if (op == "logo") return Controls::inspectDialog(w,e,s);
    if (op == "list-ink") return Rendering::listNumber(e);
    if (op == "completion-pixels") return Rendering::measure(e,s);
    if (op == "duplicate-colors") {
        auto palette=e->palette();
        palette.setColor(QPalette::PlaceholderText,palette.text().color());
        e->setPalette(palette);
        return {};
    }
    if (op == "inspect") return {};
    if (op == "click-wrapped") return clickWrappedText(e,s["value"].toInt());
    if (op == "measure-end") return measureEnd(e,argument);
    if (op == "measure-area") return measureArea(e,s["value"].toInt(),s["capture"].toString());
    if (op == "picture") return interactWithPicture(w,e,s);
    if (op == "area-preferences") return areaPreferences(w,e,argument);
    if (op == "apply-all") return applyAllReplacements(w,s);
    if (op == "cleanup-report") return cleanupReport(s,w,e);
    if (op == "inspect-numbering-pixels") return inspectNumberingPixels(e,s);
    if (op == "inspect-block-rule") return inspectBlockRule(s,e);
    if (op == "block-copy") {
        key(e,Qt::Key_K,Qt::ControlModifier|Qt::ShiftModifier);key(e,Qt::Key_C,{},"c");return {};
    }
    if (op == "inspect-publication") return inspectPublication(w,e,s);
    if (op == "type") {
        for (const auto c : argument) {
            QWidget *target = s["atFocus"].toBool() ? QApplication::focusWidget() : e;
            if (target != e) return "The next keystroke would miss the manuscript.";
            key(target, c.toUpper().unicode(), {}, QString(c));
        }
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
                if (parts[0] == "Format") return clickViewItem(m,a);
                m->setActiveAction(a);
                key(m, Qt::Key_Return);
                return {};
            }
        }
        return "Cannot find enabled menu command " + argument;
    } else if (op == "open-pretty-source") {
        const auto sibling=QDir::cleanPath(QDir(QString::fromUtf8(qgetenv("XDG_CONFIG_HOME"))+"/..").absoluteFilePath("Source.pretty.txt"));
        QFile source(sibling);
        if (!source.open(QIODevice::WriteOnly) || source.write("Source")!=6) return "Cannot create source fixture.";
        source.close();
        QTimer choose;
        choose.setInterval(15);
        QElapsedTimer opening;
        opening.start();
        QString error;
        QObject::connect(&choose,&QTimer::timeout,[&] {
            auto *picker=qobject_cast<QFileDialog *>(QApplication::activeModalWidget());
            if (!picker) return;
            auto *filename=picker->findChild<QLineEdit *>("fileNameEdit");
            if (opening.elapsed() >= 9000) {
                choose.stop();
                error = dialogReady(picker) ? "Open as Pretty Text could not select the test manuscript."
                                            : "The Open as Pretty Text dialog did not receive keyboard focus.";
                picker->reject();
                return;
            }
            if (!filename || !dialogReady(picker)) return;
            picker->setDirectory(QFileInfo(sibling).absolutePath());
            filename->setText(QFileInfo(sibling).fileName());
            if (picker->selectedFiles()!=QStringList{sibling}) return;
            choose.stop();
            static_cast<QDialog *>(picker)->accept();
        });
        choose.start();
        const auto result = perform({{"action","menu"},{"value","File|Open as Pretty Text…"}},w);
        return error.isEmpty() ? result : error;
    } else if (op == "backup") {
        const auto error=perform({{"action","menu"},{"value","Tools|Compare with startup backup…"}},w);
        if (!error.isEmpty()) return error;
        auto *box=w->findChild<QDialog *>("backupComparisonDialog");
        if (!box || !waitFor([&] { return box->isVisible(); })) return "No startup backup comparison.";
        auto *oldPane=box->findChild<QWidget *>("startupBackup")->findChild<QPlainTextEdit *>();
        auto *nowPane=box->findChild<QWidget *>("currentManuscript")->findChild<QPlainTextEdit *>();
        if (!waitFor([&] { return oldPane->toPlainText()=="Moon" && nowPane->toPlainText()=="NowMoon"; }))
            return "The startup backup comparison did not show the old and edited first line.";
        auto *changes=box->findChild<QListWidget *>("backupChanges");
        if (!changes || !waitFor([&] { return changes->hasFocus() && changes->count()==2; }))
            return "The comparison did not focus the two changed passages.";
        key(changes,Qt::Key_F3);
        if (changes->currentRow()!=1 || oldPane->toPlainText()!="Fin" || nowPane->toPlainText()!="LastFin")
            return "Next Backup Difference did not select the changed last line.";
        key(changes,Qt::Key_F3,Qt::ShiftModifier);
        if (changes->currentRow()!=0 || nowPane->toPlainText()!="NowMoon")
            return "Previous Backup Difference did not select the changed first line.";
        QPersistentModelIndex beforeRefresh(changes->currentIndex());
        key(changes,Qt::Key_F5);
        if (beforeRefresh.isValid() || changes->count()!=2 || nowPane->toPlainText()!="NowMoon")
            return "Refresh Backup Comparison did not rebuild the changed passages.";
        box->close();
        returnToWriter(w,e);
    } else if (op == "settings") {
        const auto error=perform({{"action","menu"},{"value","Settings|Settings…"}},w);
        if (!error.isEmpty()) return error;
        QSpinBox *interval=nullptr;
        if (!waitFor([&] {
            for (auto *widget : QApplication::topLevelWidgets())
                if (widget->isVisible() && (interval=widget->findChild<QSpinBox *>("liveSaveInterval"))) return true;
            return false;
        })) return "Settings did not open the save interval control.";
        auto *dialog=interval->window();
        QCheckBox *live=nullptr;
        for (auto *box : dialog->findChildren<QCheckBox *>())
            if (label(box->text())=="Automatically save local manuscripts") live=box;
        if (!live) return "The Automatically save local manuscripts checkbox is missing.";
        if (argument=="turn on") {
            if (!live->isChecked()) live->click();
            interval->setFocus();
            interval->selectAll();
            key(interval,Qt::Key_1,{},"1");
            key(interval,Qt::Key_Tab);
        }
        if (!live->isChecked() || interval->value()!=1) return "The saved interval or checkbox differs.";
        dialog->close();
        returnToWriter(w,e);
    } else if (op == "compose" || op == "commit") {
        QInputMethodEvent input(op=="compose" ? argument : QString(), {});
        if (op=="commit") input.setCommitString(argument);
        QApplication::sendEvent(e,&input);
    } else if (op == "late-edit") {
        // Model a previously queued edit delivered while confirmation is open.
        auto cursor=e->textCursor();
        cursor.insertText(argument);
        e->setTextCursor(cursor);
    } else if (op == "window-close") {
        w->close();
    } else if (op == "confirm") {
        QMessageBox *box = nullptr;
        if (!waitFor([&] { return (box = visibleConfirmation(w)) != nullptr; }))
            return "The close confirmation did not open.";
        for (const auto &name : s.value("names").toArray())
            if (!box->informativeText().contains(name.toString(),Qt::CaseInsensitive))
                return "The confirmation does not name " + name.toString() + ": " + box->informativeText();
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
    } else if (op == "appearance") {
        const QDir outputDir(QString::fromUtf8(qgetenv("PRETTYWRITER_TEST_DIRECTORY")));
        QApplication::setCursorFlashTime(0);
        w->resize(1400,800);
        QApplication::processEvents();
        for (auto c : QString("the")) key(e, c.toUpper().unicode(), {}, QString(c));
        auto *ghost = e->findChild<QLabel *>("synonymCompletionHint");
        auto *footer = w->findChild<QAbstractButton *>("crumbsWebsite");
        if (!ghost || !waitFor([&] { return ghost->isVisible(); }) || !footer || !footer->isVisible())
            return "The installed window lacks the reference inline suggestion or footer.";
        auto *viewport = e->viewport();
        const QRect rect(ghost->mapTo(viewport,QPoint(0,0))+QPoint(2,-3),ghost->size()+QSize(-2,6));
        auto suffix = [&](const char *name) { viewport->grab(rect).save(outputDir.filePath(name)); };
        const auto ending=ghost->text();
        const auto ghostSize=ghost->size();
        ghost->setFixedSize(ghostSize);
        suffix("suffix-suggested.png");
        ghost->setText({}); suffix("suffix-empty.png"); ghost->setText(ending);
        const auto global=viewport->mapToGlobal(rect.topLeft());
        QJsonObject geometry{{"logical_x",global.x()},{"logical_y",global.y()},
                             {"logical_width",rect.width()},{"logical_height",rect.height()},
                             {"device_pixel_ratio",viewport->devicePixelRatioF()},{"suffix",ending}};
        output(outputDir.filePath("region.json"),QJsonDocument(geometry).toJson());
        key(e,Qt::Key_F5);
        if (!waitFor([&] { return e->toPlainText().contains("the pilot"); })) return "F5 did not accept the measured suffix.";
        key(e,Qt::Key_Home);
        suffix("suffix-accepted.png");
        key(e,Qt::Key_Z,Qt::ControlModifier);
        key(e,Qt::Key_Escape);
        key(e,Qt::Key_Home);
        suffix("suffix-accepted-empty.png");
        footer->setFixedSize(footer->size());
        const auto text=footer->text();
        auto footerPair=[&](const QString& name) {
            footer->setText(text);
            footer->grab().save(outputDir.filePath("footer-"+name+".png"));
            footer->setText("");
            footer->grab().save(outputDir.filePath("footer-"+name+"-blank.png"));
            footer->setText(text);
        };
        footerPair("original");
        footer->setStyleSheet("color:#ffffff;background:#242424;border:0;padding:0;");
        footerPair("readable");
        footer->setStyleSheet("color:#303030;background:#242424;border:0;padding:0;");
        footerPair("unreadable");
        w->grab().save(outputDir.filePath("accepted-window.png"));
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
            QJsonArray shortcuts{item->text(1)}, defaults{item->text(2)};
            for (int j = 0; j < item->childCount(); ++j) {
                shortcuts.append(item->child(j)->text(1));
                defaults.append(item->child(j)->text(2));
            }
            rows.append(QJsonObject{{"id",item->data(0,Qt::UserRole).toString()},
                                    {"shortcuts",shortcuts}, {"defaults",defaults},
                                    {"name",item->text(0)}, {"context",item->text(3)}});
        }
        output(QDir(QString::fromUtf8(qgetenv("PRETTYWRITER_TEST_DIRECTORY"))).filePath("commands.json"),
               QJsonDocument(rows).toJson());
        table->window()->close();
    } else if (op == "cancel-chooser") {
        // A named tab may still be saving when the writer confirms closing
        // the group. The untitled tab's chooser opens after that write.
        QFileDialog *chooser = nullptr;
        if (!waitFor([&] { return dialogReady(chooser = visibleSaveAs(w)); }, 9000))
            return chooser ? "Save Manuscript As did not receive keyboard focus." : "Save Manuscript As did not open.";
        chooser->reject();
    } else return editingAction(s,w,e);
    return {};
}
void run() {
    const QDir outputDir(QString::fromUtf8(qgetenv("PRETTYWRITER_TEST_DIRECTORY")));
    if (outputDir.path() == ".") return;
    output(outputDir.filePath("qt-platform.txt"),QGuiApplication::platformName().toUtf8());
    if (!waitFor([] { auto *w=manuscriptWindow(); return w && editor(w) && editor(w)->hasFocus(); })) {
        output(outputDir.filePath("first-difference.json"), "{\"error\":\"The editor did not receive startup focus.\"}");
        QApplication::exit(2); return;
    }
    auto *w = manuscriptWindow();
    const auto inputError = establishWaylandInput(w,outputDir);
    if (!inputError.isEmpty()) {
        output(outputDir.filePath("first-difference.json"),QJsonDocument(QJsonObject{{"error",inputError}}).toJson());
        QApplication::exit(2); return;
    }
    QFile f(outputDir.filePath("steps.json"));
    if (!f.open(QIODevice::ReadOnly)) qFatal("Cannot open the editing steps");
    const auto steps = QJsonDocument::fromJson(f.readAll()).array();
    QFile trace(outputDir.filePath("actual.jsonl"));
    if (!trace.open(QIODevice::WriteOnly | QIODevice::Truncate)) qFatal("Cannot write observed states");
    for (int i=0; i<steps.size(); ++i) {
        const auto step = steps.at(i).toObject();
        if (step.value("action")=="finish-quit") {
            // A successful close must end the real process through its own
            // application event loop. There is deliberately no artificial quit.
            const auto directory=outputDir.absolutePath();
            QObject::connect(qApp,&QCoreApplication::aboutToQuit,qApp,[directory,i] {
                if (manuscriptWindow()) return;
                output(QDir(directory).filePath("passed"),QByteArray::number(i+1));
            });
            QTimer::singleShot(15000,qApp,[] { QApplication::exit(19); });
            return;
        }
        auto error = perform(step,w);
        if (i+1<steps.size() && steps.at(i+1).toObject().value("action")=="finish-quit" && error.isEmpty()) continue;
        const auto expected = step.value("expect").toObject();
        QJsonObject actual, firstFocusDifference;
        QElapsedTimer elapsed;
        elapsed.start();
        const auto matches = [&] {
            actual = snapshot(w,expected);
            if (expected["focus"].toBool() && !actual["focus"].toBool() && firstFocusDifference.isEmpty()) {
                const auto *focused = QApplication::focusWidget();
                firstFocusDifference = {{"manuscriptWindowActive", w->isActiveWindow()},
                    {"editorIsWindowTarget", w->focusWidget() == editor(w)},
                    {"focusedWidget", focused ? focused->objectName() : QString()},
                    {"focusedClass", focused ? QString::fromLatin1(focused->metaObject()->className()) : QString()}};
            }
            for (auto it=expected.begin(); it!=expected.end(); ++it)
                if (actual.value(it.key()) != it.value()) return false;
            return true;
        };
        bool match = false;
        if (error.isEmpty()) match = waitFor(matches, step.value("wait").toBool() ? 9000 : 140);
        else actual = snapshot(w,expected);
        QJsonObject record{{"step",i+1}, {"action",step}, {"observed",actual}};
        if (!firstFocusDifference.isEmpty()) {
            record.insert("firstFocusDifference", firstFocusDifference);
            record.insert("elapsedMilliseconds", elapsed.elapsed());
        }
        if (!error.isEmpty()) record.insert("error",error);
        const auto encoded = QJsonDocument(record).toJson(QJsonDocument::Compact);
        trace.write(encoded + '\n');
        trace.flush();
        if (!match) {
            output(outputDir.filePath("first-difference.json"), QJsonDocument(record).toJson());
            captureWindow(w,outputDir,"first-difference");
            QApplication::exit(1); return;
        }
        if (step.value("capture").isString()) captureWindow(w,outputDir,step.value("capture").toString());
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
        QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
        QTimer::singleShot(0, run);
        return new QObject;
    }
};
#include "driver.moc"
