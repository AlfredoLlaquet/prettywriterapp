#include "mainwindow.h"
#include "commandshortcuts.h"
#include "documentstore.h"
#include "manuscriptpath.h"
#include "buildinfo.h"
#include "editorcolors.h"
#include "manuscripteditor.h"
#include "preferences.h"
#include "statisticsdialog.h"
#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QContextMenuEvent>
#include <QDesktopServices>
#include <QDialog>
#include <QDialogButtonBox>
#include <QListView>
#include <QLockFile>
#include <QProcess>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileDialog>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeyEvent>
#include <QInputMethodEvent>
#include <QLabel>
#include <QLayout>
#include <QMenuBar>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPlainTextEdit>
#include <QPointer>
#include <QPushButton>
#include <QScreen>
#include <QScrollBar>
#include <QSplitter>
#include <QTextDocument>
#include <QTableView>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QTextBlock>
#include <QTextBrowser>
#include <QTextLayout>
#include <QThread>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>
#include <QTreeWidget>
#include <QWindow>
#include <cstdio>
#include <cstdlib>
#include <optional>

namespace {
void require(bool value, const char *expression, int line)
{
    if (!value) {
        std::fprintf(stderr, "Window regression at line %d: %s\n", line, expression);
        std::exit(1);
    }
}
#define CHECK(value) require(bool(value), #value, __LINE__)

bool until(const std::function<bool()> &done)
{
    QElapsedTimer clock;
    clock.start();
    do {
        QApplication::processEvents(QEventLoop::AllEvents, 10);
        if (done()) return true;
        QThread::msleep(2);
    } while (clock.elapsed() < 5000);
    return false;
}

void sendKey(int sourceLine, int code, Qt::KeyboardModifiers mods = {}, const QString &text = {})
{
    require(until([] { return QApplication::focusWidget() != nullptr; }), "a widget has keyboard focus", sourceLine);
    auto *target = QApplication::focusWidget();
    QKeyEvent press(QEvent::KeyPress, code, mods, text);
    QApplication::sendEvent(target, &press);
    QKeyEvent release(QEvent::KeyRelease, code, mods, text);
    QApplication::sendEvent(target, &release);
    QApplication::processEvents();
}

#define key(...) sendKey(__LINE__, __VA_ARGS__)

void write(const QString &path, const QByteArray &bytes)
{
    QFile out(path);
    CHECK(out.open(QIODevice::WriteOnly));
    CHECK(out.write(bytes) == bytes.size());
}

std::optional<QByteArray> readIfAvailable(const QString &path, QString *error = nullptr)
{
    QFile file(path);
    if (file.open(QIODevice::ReadOnly)) {
        const QByteArray data = file.readAll();
        if (file.error() == QFileDevice::NoError) return data;
    }
    if (error) *error = file.errorString();
    return std::nullopt;
}

QByteArray readAt(const QString &path, int line)
{
    QString error;
    auto bytes = readIfAvailable(path, &error);
    if (!bytes) std::fprintf(stderr, "Cannot read %s at test line %d: %s\n",
                             qPrintable(path), line, qPrintable(error));
    require(bytes.has_value(), "read the published file", line);
    return *bytes;
}
#define read(path) readAt(path, __LINE__)

bool published(ManuscriptEditor *editor)
{
    const auto *tabs = editor->window()->findChild<QTabWidget *>("manuscript");
    return !tabs->tabText(tabs->indexOf(editor)).startsWith(QStringLiteral("• "));
}

void pressChoice(MainWindow &window, const QString &choice)
{
    auto *dialog = window.findChild<QMessageBox *>("confirmClose");
    CHECK(dialog && dialog->isVisible());
    for (auto *button : dialog->buttons()) {
        if (button->text() == choice) {
            button->click();
            QApplication::processEvents();
            QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
            return;
        }
    }
    CHECK(false);
}

void fileCommand(MainWindow &window, const QString &name)
{
    auto *bar = window.findChild<QMenuBar *>("manuscriptMenuBar");
    for (auto *action : bar->actions().first()->menu()->actions()) {
        if (action->text().section(u'\t', 0, 0).remove('&') == name) {
            action->trigger();
            return;
        }
    }
    CHECK(false);
}

QFileDialog *fileChooser(MainWindow &window, const QString &command)
{
    QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    window.activateManuscript(false);
    CHECK(until([&] { return window.editor()->hasFocus(); }));
    if (command.isEmpty()) key(Qt::Key_O, Qt::ControlModifier);
    else fileCommand(window, command);
    auto *dialog = window.editor()->findChild<QFileDialog *>();
    CHECK(dialog);
    dialog->activateWindow(); // A headless X server can have no window manager.
    CHECK(until([&] { return dialog->isActiveWindow(); }));
    return dialog;
}

void enterName(QFileDialog *dialog, const QString &name, bool pressEnter)
{
    auto *field = dialog->findChild<QLineEdit *>("fileNameEdit");
    CHECK(field);
    field->setFocus();
    CHECK(until([&] { return field->hasFocus(); }));
    field->selectAll();
    field->insert(name);
    if (pressEnter) {
        key(Qt::Key_Return);
    } else {
        auto *box = dialog->findChild<QDialogButtonBox *>();
        CHECK(box && box->button(QDialogButtonBox::Save) && box->button(QDialogButtonBox::Save)->isEnabled());
        box->button(QDialogButtonBox::Save)->click();
    }
}

void answerReplacement(QFileDialog *picker, const QString &expected, bool replace)
{
    QTimer answer;
    bool asked = false;
    QObject::connect(&answer, &QTimer::timeout, [&] {
        auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
        if (!box) return;
        CHECK(box->text().contains(QFileInfo(expected).fileName()));
        asked = true;
        answer.stop();
        auto *button = box->button(replace ? QMessageBox::Yes : QMessageBox::No);
        CHECK(button);
        button->click();
    });
    answer.start(5);
    static_cast<QDialog *>(picker)->accept();
    CHECK(asked);
}

void testExportDialog(const QTemporaryDir &tmp)
{
    Preferences prefs(tmp.filePath("export-choice.ini"));
    prefs.settings().setValue("editor/live-save", false);
    prefs.settings().setValue("editor/backup", false);
    MainWindow window(prefs);
    window.setAttribute(Qt::WA_DeleteOnClose, false);
    const auto open = tmp.filePath("Book.docx");
    const auto original = tmp.filePath("Book.pdf");
    const auto pages = tmp.filePath("Pages.docx");
    const auto corrected = tmp.filePath("Pages.pdf");
    write(open, "Opened as text.");
    write(original, "Other PDF.");
    write(pages, "Other Word document.");
    write(corrected, "Previous export.");
    CHECK(window.openDocumentInTab(open, false, 1));
    window.newTab();
    window.editor()->insertLiteral("Unsaved paragraphs.");
    CHECK(until([&] { return window.editor()->hasFocus(); }));
    for (bool pdf : {false, true}) {
        QTimer::singleShot(20, &window, [&] {
            auto *picker = qobject_cast<QFileDialog *>(QApplication::activeModalWidget());
            CHECK(picker);
            picker->activateWindow();
            picker->selectNameFilter(pdf ? "PDF document (*.pdf)" : "Word document (*.docx)");
            picker->setDirectory(tmp.path());
            enterName(picker, pdf ? "Pages.docx" : "Book.pdf", false);
            CHECK(picker->isVisible() && picker->selectedFiles() == QStringList{pdf ? corrected : open});
            auto *notice = picker->findChild<QLabel *>("destinationNotice");
            CHECK(notice && notice->isVisible());
            if (pdf) {
                answerReplacement(picker, corrected, false);
            } else {
                CHECK(notice->text().contains(open));
                static_cast<QDialog *>(picker)->accept();
            }
            CHECK(picker->isVisible());
            picker->reject();
        });
        fileCommand(window, "Export…");
        CHECK(read(open) == "Opened as text." && read(original) == "Other PDF.");
        CHECK(read(pages) == "Other Word document." && read(corrected) == "Previous export.");
        CHECK(window.path().isEmpty() && !published(window.editor()));
        CHECK(window.editor()->manuscriptText() == "Unsaved paragraphs.");
    }
    CHECK(!window.close());
    pressChoice(window, "Discard and Close");
    CHECK(until([&] { return !window.isVisible(); }));
}

void testTypedSaveNames(const QTemporaryDir &tmp)
{
    Preferences prefs(tmp.filePath("typed-names.ini"));
    prefs.settings().setValue("editor/live-save", false);
    prefs.settings().setValue("editor/backup", false);
    MainWindow window(prefs);
    window.setAttribute(Qt::WA_DeleteOnClose, false);
    window.activateManuscript(false);
    window.editor()->insertLiteral("At the harbor.");
    const auto sample = tmp.filePath("Sample.pretty.txt");
    const auto dotted = tmp.filePath("Harbor.v2.pretty.txt");
    const auto complete = tmp.filePath("Harbor.v3.PRETTY.TXT");
    auto *dialog = fileChooser(window, "Save");
    dialog->setDirectory(tmp.path());
    enterName(dialog, "Sample", true);
    CHECK(until([&] { return window.path() == sample; }));
    CHECK(read(sample) == "At the harbor." && !QFile::exists(tmp.filePath("Sample")));
    dialog = fileChooser(window, "Save As…");
    enterName(dialog, tmp.filePath("Harbor.v2"), false);
    CHECK(until([&] { return window.path() == dotted; }));
    CHECK(read(dotted) == read(sample) && !QFile::exists(tmp.filePath("Harbor.v2")));
    dialog = fileChooser(window, "Save As…");
    enterName(dialog, complete, true);
    CHECK(until([&] { return window.path() == complete; }));
    CHECK(read(complete) == read(sample) && !QFile::exists(complete + ".pretty.txt"));

    const auto plan = tmp.filePath("Plan.v2");
    const auto normalized = plan + ".pretty.txt";
    write(plan, "Leave the shorter name alone.");
    write(normalized, "Previous manuscript.");
    for (bool replace : {false, true}) {
        dialog = fileChooser(window, "Save As…");
        auto *field = dialog->findChild<QLineEdit *>("fileNameEdit");
        field->setFocus();
        field->selectAll();
        field->insert("Plan.v2");
        answerReplacement(dialog, normalized, replace);
        if (!replace) {
            dialog->reject();
            CHECK(read(normalized) == "Previous manuscript." && window.path() == complete);
        } else {
            CHECK(until([&] { return window.path() == normalized; }));
            CHECK(read(normalized) == read(sample));
        }
        CHECK(read(plan) == "Leave the shorter name alone.");
    }

    const auto south = tmp.filePath("South.pretty.txt");
    const auto list = ManuscriptPath::companion(south, ".recurring");
    const auto marks = ManuscriptPath::companion(south, ".bookmarks");
    const auto next = tmp.filePath("South (2).pretty.txt");
    write(south, "Southern seas.");
    write(list, "Penguins\n");
    write(marks, R"({"version":2,"bookmarks":[]})");
#ifndef Q_OS_WIN
    const auto link = tmp.filePath("Link.pretty.txt");
    CHECK(QFile::link(south, link));
    dialog = fileChooser(window, "Save As…");
    enterName(dialog, "Link", true);
    CHECK(dialog->isVisible() && dialog->selectedFiles() == QStringList{tmp.filePath("Link (2).pretty.txt")});
    CHECK(dialog->findChild<QLabel *>("destinationNotice")->text().contains("symbolic link"));
    dialog->reject();
    CHECK(QFileInfo(link).isSymLink() && read(south) == "Southern seas." && read(list) == "Penguins\n");
#endif
    dialog = fileChooser(window, "Save As…");
    enterName(dialog, "South", true);
    CHECK(dialog->isVisible() && dialog->selectedFiles() == QStringList{next});
    const auto *warning = dialog->findChild<QLabel *>("destinationNotice");
    CHECK(warning && warning->text().contains(list) && warning->text().contains(marks));
    dialog->reject();
    CHECK(!QFile::exists(next) && window.path() == normalized && read(south) == "Southern seas.");
    dialog = fileChooser(window, "Save As…");
    enterName(dialog, "South.pretty.txt", false);
    CHECK(dialog->isVisible() && dialog->selectedFiles() == QStringList{next});
    static_cast<QDialog *>(dialog)->accept();
    CHECK(until([&] { return window.path() == next; }));
    CHECK(read(next) == read(sample) && read(south) == "Southern seas." && read(list) == "Penguins\n");
    CHECK(!QFile::exists(ManuscriptPath::companion(next, ".recurring")));
    auto *groups = window.editor()->findChild<QListView *>("recurringList");
    // Active panels can be parented to the window instead of the editor.
    if (!groups) groups = window.findChild<QListView *>("recurringList");
    CHECK(groups && groups->model()->rowCount() == 0);
    CHECK(window.openDocumentInTab(south));
    auto *terms = window.findChildren<QListView *>("recurringList").last();
    CHECK(terms && terms->model()->rowCount() == 1 &&
          terms->model()->index(0, 0).data(Qt::UserRole).toString() == "Penguins");

    dialog = fileChooser(window, "Save As…");
    enterName(dialog, "South (2)", true);
    CHECK(dialog->isVisible() && dialog->findChild<QLabel *>("destinationNotice")->text().contains("already open"));
    dialog->reject();
    CHECK(window.close());
}

void testOpenDialogFocus(const QTemporaryDir &tmp)
{
    Preferences prefs(tmp.filePath("open-focus.ini"));
    prefs.settings().setValue("editor/live-save", false);
    prefs.settings().setValue("editor/backup", false);
    const QString name = tmp.filePath("Day.pretty.txt");
    CHECK(QDir().mkpath(tmp.filePath("Elsewhere")));
    const QString otherName = tmp.filePath("Elsewhere/Day.pretty.txt");
    write(name, "Dawn.");
    write(otherName, "Night.");
    MainWindow first(prefs), second(prefs);
    first.setAttribute(Qt::WA_DeleteOnClose, false);
    second.setAttribute(Qt::WA_DeleteOnClose, false);
    CHECK(first.openDocumentInTab(name));
    auto *target = first.editor();
    auto *other = second.editor();
    for (bool prose : {false, true}) {
        if (prose) CHECK(second.openDocumentInTab(otherName));
        const auto original = other->manuscriptText();
        for (const auto &command : QStringList{"Open…", ""}) {
            second.activateManuscript(false);
            CHECK(until([&] { return other->hasFocus(); }));
            auto *dialog = fileChooser(second, command);
            const auto before = target->manuscriptText();
            enterName(dialog, name, true);
            CHECK(until([&] { return first.isActiveWindow() && target->hasFocus(); }));
            key(Qt::Key_X, {}, "x");
            key(Qt::Key_Y, {}, "y");
            key(Qt::Key_Z, {}, "z");
            CHECK(target->manuscriptText() == before + "xyz" && other->manuscriptText() == original);
            CHECK(first.tabCount() == 1 && second.tabCount() == 1);
        }
    }
    second.activateManuscript(false);
    other->selectRange(1, 4, false);
    auto *cancel = fileChooser(second, "Open…");
    cancel->reject();
    CHECK(until([&] { return other->hasFocus(); }));
    CHECK(other->textCursor().selectedText() == "igh");
    const auto unfinished = tmp.filePath("Unfinished.pretty.txt");
    write(unfinished, "Keep these bytes.");
    write(unfinished + ".companions-pending", "A damaged recovery record");
    auto *fail = fileChooser(second, "Open…");
    enterName(fail, unfinished, true);
    CHECK(until([&] { return other->hasFocus(); }));
    CHECK(other->textCursor().selectedText() == "igh" && second.path() == otherName);
    CHECK(read(unfinished) == "Keep these bytes.");
    const auto third = tmp.filePath("Last.pretty.txt");
    write(third, "Evening.");
    auto *multiple = fileChooser(second, "Open…");
    multiple->setDirectory(tmp.path());
    enterName(multiple, "\"Day.pretty.txt\" \"Last.pretty.txt\"", true);
    CHECK(until([&] { return second.path() == third && second.editor()->hasFocus(); }));
    CHECK(second.tabCount() == 2 && first.tabCount() == 1);
    auto *single = fileChooser(second, "Open…");
    enterName(single, otherName, true);
    CHECK(until([&] { return other == second.editor() && other->hasFocus(); }));
    CHECK(other->textCursor().selectedText() == "igh");
    // Selecting another tab or window immediately after Open must win over
    // any queued focus repair. Also close the tab that just took focus.
    auto *switchTabs = fileChooser(second, "Open…");
    enterName(switchTabs, third, true);
    CHECK(second.openDocumentInTab(otherName));
    CHECK(until([&] { return other->hasFocus(); }));
    auto *switchWindows = fileChooser(second, "Open…");
    enterName(switchWindows, name, true);
    second.activateManuscript(false);
    CHECK(until([&] { return second.isActiveWindow() && other->hasFocus(); }));
    auto *closeTarget = fileChooser(second, "Open…");
    enterName(closeTarget, third, true);
    second.closeCurrentTab();
    CHECK(until([&] { return other->hasFocus() && second.tabCount() == 1; }));
    CHECK(second.close());
    CHECK(!first.close());
    pressChoice(first, "Discard and Close");
    CHECK(until([&] { return !first.isVisible(); }));
}

void testSaveWarnings(const QTemporaryDir &tmp)
{
    const QString folder = tmp.filePath("Room");
    CHECK(QDir().mkpath(folder));
    const auto path = QDir(folder).filePath("Harbor.pretty.txt");
    write(path, "Original.");
    Preferences prefs(tmp.filePath("warnings.ini"));
    prefs.settings().setValue("editor/live-save", false);
    prefs.settings().setValue("editor/backup", false);
    MainWindow window(prefs);
    window.setAttribute(Qt::WA_DeleteOnClose, false);
    CHECK(window.openDocumentInTab(path));
    auto *editor = window.editor();
    auto *notice = window.findChild<QLabel *>("notice");
    editor->openAtEnd();
    editor->insertLiteral(" First edit.");
    const auto earlier = DocumentStore::recoveryDrafts();
    auto saveAndClose = [&] {
        CHECK(!window.close());
        pressChoice(window, "Save and Close");
        CHECK(until([&] { return notice->isVisible() && notice->text().contains(path); }));
        CHECK(window.editor() == editor && !published(editor) && window.isVisible());
        for (const auto &candidate : DocumentStore::recoveryDrafts())
            if (!earlier.contains(candidate) && notice->text().contains(candidate)) return candidate;
        return QString{};
    };

#ifndef Q_OS_WIN
    // Root can still write after chmod. Probe the actual account first.
    const auto originalPermissions = QFile::permissions(folder);
    CHECK(QFile::setPermissions(folder, QFile::ReadOwner | QFile::ExeOwner));
    QFile probe(QDir(folder).filePath("probe"));
    const bool writable = probe.open(QIODevice::WriteOnly);
    if (writable) probe.remove();
    if (!writable) {
        const auto draft = saveAndClose();
        CHECK(notice->text().contains("permission") && notice->text().contains("Save As"));
        CHECK(read(path) == "Original." && read(draft) == "Original. First edit.");
        CHECK(QFile::setPermissions(folder, originalPermissions));
        fileCommand(window, "Save");
        CHECK(until([&] { return published(editor) && !notice->isVisible(); }));
        CHECK(read(path) == "Original. First edit." && !QFile::exists(draft));
    } else {
        CHECK(QFile::setPermissions(folder, originalPermissions));
    }
#endif
    const auto before = read(path);
    QProcess holder;
    holder.start(QCoreApplication::applicationFilePath(), {"--hold-manuscript-lock", path});
    CHECK(holder.waitForReadyRead(5000) && holder.readLine().trimmed() == "locked");
    editor->insertLiteral(" Second edit.");
    const auto draft = saveAndClose();
    CHECK(notice->text().contains("locked") && !notice->text().contains("permission"));
    CHECK(read(path) == before && read(draft) == "Original. First edit. Second edit.");
    holder.closeWriteChannel();
    CHECK(holder.waitForFinished(5000) && holder.exitCode() == 0);
    const auto otherMessage = QStringLiteral("Another notice for this tab.");
    window.showNotice(otherMessage);
    CHECK(notice->text().contains(path) && notice->text().contains(otherMessage));
    prefs.settings().setValue("editor/live-save", true);
    prefs.settings().setValue("editor/save-delay", 1);
    window.applyPreferences();
    editor->insertLiteral(" Later.");
    CHECK(until([&] { return readIfAvailable(draft) == "Original. First edit. Second edit. Later."; }));
    CHECK(notice->text().contains(path) && read(path) == before);
    fileCommand(window, "Save");
    CHECK(until([&] { return published(editor) && !QFile::exists(draft); }));
    CHECK(read(path) == "Original. First edit. Second edit. Later." && notice->text() == otherMessage);
    window.newTab();
    CHECK(!notice->isVisible());
    CHECK(window.openDocumentInTab(path) && notice->text() == otherMessage);
    CHECK(window.close());
}

void testManuscriptPaths(const QTemporaryDir &tmp)
{
    const QDir files(tmp.filePath("Path fixtures"));
    CHECK(QDir().mkpath(files.absolutePath()));
    const QString sourceA = files.filePath("Original A.txt"), sourceB = files.filePath("Original B.txt");
    const QString missingA = files.filePath("Missing A.txt"), missingB = files.filePath("Missing B.txt");
    const QString newA = files.filePath("New A.pretty.txt"), newB = files.filePath("New B.pretty.txt");
    const QString nativeFile = files.filePath("Harbor.v2.pretty.txt");
    CHECK(ManuscriptPath::nativeName(files.filePath("Harbor.v2")) == nativeFile);
    CHECK(ManuscriptPath::nativeName(nativeFile) == nativeFile);
    CHECK(ManuscriptPath::companion(nativeFile, ".characters") == files.filePath("Harbor.v2.pretty.characters.txt"));
    CHECK(ManuscriptPath::companion(nativeFile, ".recurring") == files.filePath("Harbor.v2.pretty.recurring.txt"));
    CHECK(ManuscriptPath::companion(nativeFile, ".dictionary") == files.filePath("Harbor.v2.pretty.dictionary.txt"));
    CHECK(ManuscriptPath::companion(nativeFile, ".bookmarks") == files.filePath("Harbor.v2.pretty.bookmarks.json"));
    write(sourceA, "Original A.");
    write(sourceB, "Original B.");
    CHECK(!ManuscriptPath::same(missingA, missingB));
    CHECK(ManuscriptPath::same(missingA, files.path() + "/./Missing A.txt"));
    CHECK(!ManuscriptPath::same(sourceA, sourceB));

    namespace fs = std::filesystem;
    const auto native = [](const QString &name) { return QFileInfo(name).filesystemAbsoluteFilePath(); };
    const QString hardLink = tmp.filePath("Hard link.txt");
    std::error_code error;
    fs::create_hard_link(native(sourceA), native(hardLink), error);
    CHECK(!error && ManuscriptPath::same(sourceA, hardLink));
    CHECK(!ManuscriptPath::same(sourceA, hardLink, ManuscriptPath::Identity::Name));
    const QString linkedDirectory = tmp.filePath("Link to originals");
    fs::create_directory_symlink(native(files.path()), native(linkedDirectory), error);
#ifdef Q_OS_WIN
    // Windows can require Developer Mode or an elevated token for symlinks.
    const bool symlinkAllowed = !error;
#else
    CHECK(!error);
    const bool symlinkAllowed = true;
#endif
    if (symlinkAllowed) {
        CHECK(ManuscriptPath::same(sourceA, linkedDirectory + "/Original A.txt"));
        CHECK(ManuscriptPath::same(sourceA, linkedDirectory + "/Original A.txt", ManuscriptPath::Identity::Name));
        CHECK(ManuscriptPath::same(newA, linkedDirectory + "/New A.pretty.txt"));
    }

    Preferences prefs(tmp.filePath("path-identities.ini"));
    prefs.settings().setValue("editor/live-save", false);
    prefs.settings().setValue("editor/backup", false);
    MainWindow window(prefs);
    window.setAttribute(Qt::WA_DeleteOnClose, false);
    CHECK(window.openDocumentInTab(sourceA));
    auto *first = window.editor();
    CHECK(window.openDocumentInTab(hardLink) && window.tabCount() == 1 && window.editor() == first);
    CHECK(window.openDocumentInTab(files.path() + "/./Original A.txt") && window.tabCount() == 1);
    if (symlinkAllowed) CHECK(window.openDocumentInTab(linkedDirectory + "/Original A.txt") && window.tabCount() == 1);
    CHECK(QFile::remove(sourceA));
    CHECK(!window.openDocumentInTab(missingB) && window.tabCount() == 1 && window.editor() == first);
    CHECK(window.openDocumentInTab(sourceB));
    auto *second = window.editor();
    CHECK(window.openDocumentInTab(sourceA) && window.editor() == first);
    first->insertLiteral(" pending A.");
    CHECK(until([&] { return first->hasFocus(); }));
    key(Qt::Key_S, Qt::ControlModifier | Qt::ShiftModifier);
    auto *chooserA = first->findChild<QFileDialog *>();
    CHECK(chooserA);
    chooserA->activateWindow();
    CHECK(until([&] { return chooserA->isActiveWindow(); }));
    CHECK(window.openDocumentInTab(sourceB));
    second->insertLiteral(" pending B.");
    CHECK(until([&] { return second->hasFocus(); }));
    key(Qt::Key_S, Qt::ControlModifier | Qt::ShiftModifier);
    auto *chooserB = second->findChild<QFileDialog *>();
    CHECK(chooserB);

    // Three choices without pumping the GUI event queue. A's Save As is
    // reserved until its worker reports the new path to the application.
    chooserA->fileSelected(newA);
    chooserB->fileSelected(newA);
    CHECK(window.findChild<QLabel *>("notice")->text().contains("already open"));
    chooserB->fileSelected(newB);
    chooserA->reject();
    chooserB->reject();
    CHECK(until([&] { return published(first) && published(second); }));
    CHECK(read(newA).contains("pending A.") && read(newB).contains("pending B."));
    CHECK(!QFile::exists(sourceA));
    CHECK(window.openDocumentInTab(newA) && window.editor() == first && window.tabCount() == 2);
    CHECK(window.close());
}

void testTabsSurviveFailedSave(const QTemporaryDir &tmp)
{
    const QString firstPath = tmp.filePath("First pending.pretty.txt");
    const QString changedPath = tmp.filePath("Second pending.pretty.txt");
    const QString rescuePath = tmp.filePath("Saved version.pretty.txt");
    const QByteArray config("Luna, Moon\n");
    write(firstPath, "First pending text.");
    write(changedPath, "Second pending text.");
    write(ManuscriptPath::companion(changedPath, ".characters"), config);
    Preferences prefs(tmp.filePath("failed-close.ini"));
    prefs.settings().setValue("editor/live-save", false);
    prefs.settings().setValue("editor/backup", false);
    MainWindow window(prefs);
    window.setAttribute(Qt::WA_DeleteOnClose, false);
    CHECK(window.openDocumentInTab(firstPath));
    window.editor()->insertLiteral(" Local first.");
    CHECK(window.openDocumentInTab(changedPath));
    auto *second = window.editor();
    second->insertLiteral(" Local second.");
    write(changedPath, "An external revision.");
    const auto earlierDrafts = DocumentStore::recoveryDrafts();
    CHECK(!window.close());
    pressChoice(window, "Save and Close");
    QString draft;
    CHECK(until([&] {
        for (const auto &candidate : DocumentStore::recoveryDrafts()) {
            if (earlierDrafts.contains(candidate) || !QFile::exists(ManuscriptPath::companion(candidate, ".characters"))) continue;
            auto contents = readIfAvailable(candidate);
            if (contents && contents->contains("Local second.")) { draft = candidate; return true; }
        }
        return false;
    }));
    CHECK(read(ManuscriptPath::companion(draft, ".characters")) == config && read(ManuscriptPath::companion(changedPath, ".characters")) == config);
    CHECK(window.isVisible() && window.tabCount() == 2 && window.editor() == second);
    CHECK(read(firstPath).contains("Local first.") && read(changedPath) == "An external revision.");
    CHECK(second->manuscriptText().contains("Local second."));
    window.activateManuscript(false);
    CHECK(until([&] { return second->hasFocus(); }));
    key(Qt::Key_S, Qt::ControlModifier | Qt::ShiftModifier);
    auto *chooser = second->findChild<QFileDialog *>();
    CHECK(chooser);
    chooser->hide();
    chooser->selectFile(rescuePath);
    chooser->show();
    static_cast<QDialog *>(chooser)->accept();
    CHECK(until([&] { return window.path() == rescuePath && !QFile::exists(ManuscriptPath::companion(draft, ".characters")); }));
    CHECK(!QFile::exists(draft) && read(ManuscriptPath::companion(rescuePath, ".characters")) == config && read(rescuePath).contains("Local second."));
    CHECK(read(changedPath) == "An external revision.");
    CHECK(!window.findChild<QLabel *>("notice")->isVisible());
    CHECK(window.close());
}

void testRecoveredTabCompanions(const QTemporaryDir &tmp)
{
    const QByteArray settings = "Harbor, Port\n";
    const QString draft = tmp.filePath("Recovered tab.pretty.txt");
    const QString entered = tmp.filePath("Recovered.novel.v2");
    const QString promoted = entered + ".pretty.txt";
    write(draft, "Novel\nThe text.\n");
    write(ManuscriptPath::companion(draft, ".characters"), settings);
    Preferences prefs(tmp.filePath("recovery-tabs.ini"));
    prefs.settings().setValue("editor/live-save", false);
    prefs.settings().setValue("editor/backup", false);
    MainWindow window(prefs);
    window.setAttribute(Qt::WA_DeleteOnClose, false);
    CHECK(window.openDocumentInTab(draft, true));
    auto *editor = window.editor();
    CHECK(window.path().isEmpty());
    CHECK(window.openDocumentInTab(draft) && window.tabCount() == 1 && window.editor() == editor);
    CHECK(editor->model().paragraphRole(0) == ParagraphRole::Body);
    CHECK(until([&] { return editor->hasFocus(); }));
    key(Qt::Key_S, Qt::ControlModifier | Qt::ShiftModifier);
    auto *chooser = editor->findChild<QFileDialog *>();
    CHECK(chooser);
    chooser->hide();
    chooser->selectFile(entered);
    chooser->show();
    CHECK(chooser->selectedFiles() == QStringList{entered});
    static_cast<QDialog *>(chooser)->accept();
    CHECK(until([&] { return window.path() == promoted && !QFileInfo::exists(ManuscriptPath::companion(draft, ".characters")); }));
    CHECK(read(ManuscriptPath::companion(promoted, ".characters")) == settings);
    const QString discarded = tmp.filePath("Discarded recovery.pretty.txt");
    write(discarded, "Another draft.\n");
    write(ManuscriptPath::companion(discarded, ".characters"), settings);
    CHECK(window.openDocumentInTab(discarded, true));
    CHECK(read(ManuscriptPath::companion(promoted, ".characters")) == settings);
    window.closeCurrentTab();
    pressChoice(window, "Discard and Close");
    CHECK(until([&] { return window.tabCount() == 1; }));
    CHECK(!QFileInfo::exists(discarded) && !QFileInfo::exists(ManuscriptPath::companion(discarded, ".characters")));
    CHECK(window.close());
}

void testModePanelAndCounts(const QTemporaryDir &tmp)
{
    const auto crumbs = tmp.filePath("Count limits.pretty.txt");
    const auto prose = tmp.filePath("Other mode.pretty.txt");
    write(crumbs, QByteArray("A very long collection title that contributes no words here//Crumb 1: Plain:") + QByteArray(" seed").repeated(117)
        + "\nCrumb 2: Onslaught #1:" + QByteArray(" seed").repeated(30));
    write(prose, "A prose paragraph.");
    Preferences prefs(tmp.filePath("panel-and-counts.ini"));
    prefs.settings().setValue("editor/live-save", false);
    MainWindow window(prefs);
    window.setAttribute(Qt::WA_DeleteOnClose, false);
    window.resize(980, 680);
    CHECK(window.openDocumentInTab(crumbs));
    auto *crumb = window.editor();
    auto *count = window.findChild<QLabel *>("wordCount");
    auto *characters = window.findChild<QWidget *>("charactersSection");
    auto *split = window.findChild<QSplitter *>("synonymSplitter");
    CHECK(count && characters && split && until([&] { return characters->isVisible() && crumb->hasFocus(); }));

    const auto showsCount = [&](int expected, bool heightened) {
        QTextDocument value;
        value.setHtml(count->text());
        const auto text = value.toPlainText().simplified();
        if (text != QString("Words %1").arg(expected)) return false;
        QTextCursor digits(&value);
        digits.movePosition(QTextCursor::End);
        digits.movePosition(QTextCursor::PreviousCharacter, QTextCursor::KeepAnchor);
        const auto format = digits.charFormat();
        const auto red = EditorColors::warning(count->palette().color(QPalette::Window));
        return (format.fontWeight() >= QFont::Bold) == heightened &&
            (format.foreground().color() == red) == heightened;
    };
    for (const int row : {0, 1}) {
        const int limit = row ? 34 : 120;
        const auto block = crumb->document()->findBlockByNumber(row);
        crumb->jumpTo(block.position() + block.length() - 1, false);
        CHECK(until([&] { return showsCount(limit, false); }));
        crumb->insertLiteral(" bird");
        CHECK(until([&] { return showsCount(limit + 1, true); }));
        crumb->undo();
        CHECK(until([&] { return showsCount(limit, false); }));
        crumb->redo();
        CHECK(until([&] { return showsCount(limit + 1, true); }));
        crumb->undo();
        CHECK(until([&] { return showsCount(limit, false); }));
    }

    CHECK(window.openDocumentInTab(prose));
    auto *other = window.editor();
    CHECK(other != crumb && other->model().isGeneric());
    key(Qt::Key_Tab, Qt::ControlModifier | Qt::ShiftModifier);
    CHECK(until([&] { return window.editor() == crumb && characters->isVisible(); }));
    // Move the real handle. A bare setSizes() does not emit a writer's resize.
    auto *handle = split->handle(1);
    const int initial = characters->height();
    const auto origin = handle->mapToGlobal(handle->rect().center());
    const auto destination = origin + QPoint(0, qMax(30, split->height() / 8));
    auto drag = [&](QEvent::Type type, QPoint where, Qt::MouseButton button, Qt::MouseButtons held) {
        QMouseEvent event(type, QPointF(handle->mapFromGlobal(where)), QPointF(where), button, held, {});
        QApplication::sendEvent(handle, &event);
    };
    drag(QEvent::MouseButtonPress, origin, Qt::LeftButton, Qt::LeftButton);
    drag(QEvent::MouseMove, destination, Qt::NoButton, Qt::LeftButton);
    drag(QEvent::MouseButtonRelease, destination, Qt::LeftButton, Qt::NoButton);
    CHECK(until([&] { return qAbs(characters->height() - initial) >= 10; }));
    const int chosen = characters->height();
    for (int visit = 0; visit < 6; ++visit) {
        key(Qt::Key_Tab, Qt::ControlModifier);
        CHECK(until([&] { return window.editor() == other && other->hasFocus() && !characters->isVisible(); }));
        key(Qt::Key_Tab, Qt::ControlModifier | Qt::ShiftModifier);
        CHECK(until([&] { return window.editor() == crumb && characters->isVisible() && characters->height() == chosen; }));
    }
    if (!window.close()) pressChoice(window, "Discard and Close");
    CHECK(until([&] { return !window.isVisible(); }));
}

void testManuscriptTabs(const QTemporaryDir &tmp)
{
    const QString crumbs = tmp.filePath("Tab Crumbs.pretty.txt"), novel = tmp.filePath("Tab Novel.pretty.txt");
    const QString renamed = tmp.filePath("Tab Renamed.pretty.txt");
    write(crumbs, "Project//Note 1: First: red goose.\nNote 2: Last: blue goose.\n");
    QByteArray longNovel = "The Novel\nA red bicycle.\n";
    for (int row = 0; row < 100; ++row) longNovel += "A paragraph near the river.\n";
    write(novel, longNovel + "Final line.\n");
    write(ManuscriptPath::companion(crumbs, ".characters"), "Ferdinand, Fred\n");
    Preferences prefs(tmp.filePath("tabs.ini"));
    prefs.settings().setValue("editor/live-save", false);
    prefs.settings().setValue("editor/backup", false);
    MainWindow window(prefs);
    window.setAttribute(Qt::WA_DeleteOnClose, false);
    CHECK(window.openDocumentInTab(crumbs));
    CHECK(window.tabCount() == 1);
    auto *first = window.editor();
    CHECK(until([&] { return first->hasFocus(); }));
    key(Qt::Key_F, Qt::ControlModifier);
    auto *query = QApplication::focusWidget();
    CHECK(query && query->objectName() == "cw-find");
    static_cast<QLineEdit *>(query)->setText("goose");
    CHECK(until([&] { return first->textCursor().selectedText() == "goose"; }));
    const auto start = first->textCursor();
    CHECK(window.openDocumentInTab(novel));
    auto *second = window.editor();
    CHECK(window.tabCount() == 2 && first != second && second->model().isGeneric());
    CHECK(!query->isVisible());
    const auto passage = second->document()->findBlockByNumber(28);
    second->selectRange(passage.position(), passage.position() + 3, false);
    second->verticalScrollBar()->setValue(23);
    const int novelScroll = second->verticalScrollBar()->value();
    CHECK(novelScroll > 0);
    key(Qt::Key_Tab, Qt::ControlModifier | Qt::ShiftModifier);
    CHECK(window.editor() == first && !first->model().isGeneric() && query->isVisible());
    CHECK(first->textCursor().anchor() == start.anchor() && first->textCursor().position() == start.position());
    CHECK(!window.findChild<QLabel *>("documentMode")->text().contains("Generic"));
    key(Qt::Key_Tab, Qt::ControlModifier);
    CHECK(window.editor() == second);
    CHECK(second->verticalScrollBar()->value() == novelScroll && second->textCursor().selectedText() == "A p");
    second->openAtEnd();
    second->insertLiteral(" EDIT");
    CHECK(!window.openDocumentInTab(tmp.filePath("No such tab")));
    CHECK(window.editor() == second && window.tabCount() == 2 && second->manuscriptText().contains(" EDIT"));
    CHECK(window.openDocumentInTab(crumbs));
    CHECK(window.tabCount() == 2 && window.editor() == first);
    first->openAtEnd();
    first->insertLiteral(" END");
    first->selectRange(4, 8, false);

    // The file dialog belongs to its initiating manuscript throughout a tab switch.
    key(Qt::Key_S, Qt::ControlModifier | Qt::ShiftModifier);
    auto *chooser = first->findChild<QFileDialog *>();
    CHECK(chooser && chooser->isVisible());
    CHECK(window.openDocumentInTab(novel));
    chooser->fileSelected(crumbs); // Saving one's own path is allowed.
    chooser->reject();
    CHECK(until([&] {
        auto contents = published(first) ? readIfAvailable(crumbs) : std::nullopt;
        return contents && contents->contains(" END");
    }));
    CHECK(window.path() == novel && !read(novel).contains(" EDIT"));
    first->insertLiteral("x");

    // One confirmation for the window. Cancel preserves every tab and undo stack.
    CHECK(!window.close());
    auto *box = window.findChild<QMessageBox *>("confirmClose");
    CHECK(box && box->informativeText().contains(crumbs) && box->informativeText().contains(novel));
    pressChoice(window, "Keep Editing");
    CHECK(window.tabCount() == 2 && window.editor() == second);
    second->undo();
    CHECK(!second->manuscriptText().contains(" EDIT"));
    second->redo();
    CHECK(second->manuscriptText().contains(" EDIT"));
    CHECK(window.openDocumentInTab(crumbs));

    // A save targeting a different open manuscript is refused.
    key(Qt::Key_S, Qt::ControlModifier | Qt::ShiftModifier);
    chooser = first->findChild<QFileDialog *>();
    CHECK(chooser);
    chooser->fileSelected(novel);
    chooser->reject();
    CHECK(window.path() == crumbs && !read(novel).contains(" END"));
    CHECK(window.findChild<QLabel *>("notice")->text().contains("already open"));
    first->selectRange(2, 7, false);
    key(Qt::Key_F4, Qt::ControlModifier);
    pressChoice(window, "Save and Close");
    CHECK(until([&] { return window.tabCount() == 1; }));
    key(Qt::Key_T, Qt::ControlModifier | Qt::ShiftModifier);
    CHECK(window.tabCount() == 2 && window.path() == crumbs);
    CHECK(window.editor()->textCursor().anchor() == 2 && window.editor()->textCursor().position() == 7);
    CHECK(window.openDocumentInTab(novel));

    QPointer<MainWindow> moved;
    window.makeWindow = [&] {
        moved = new MainWindow(prefs);
        return moved.data();
    };
    window.moveTabToNewWindow();
    CHECK(moved && moved->editor() == second && moved->tabCount() == 1 && window.tabCount() == 1);
    CHECK(until([&] { return second->hasFocus(); }));
    second->undo();
    CHECK(!second->manuscriptText().contains(" EDIT"));
    second->redo();
    CHECK(second->manuscriptText().contains(" EDIT"));
    CHECK(window.openDocumentInTab(novel));
    CHECK(window.path() == crumbs && moved->path() == novel && window.tabCount() == 1);
    CHECK(!moved->close());
    pressChoice(*moved, "Save and Close");
    CHECK(until([&] { return !moved || !moved->isVisible(); }));
    CHECK(read(novel).contains(" EDIT"));
    window.activateManuscript(false);
    CHECK(until([&] { return window.editor()->hasFocus(); }));
    key(Qt::Key_T, Qt::ControlModifier);
    auto *blank = window.editor();
    CHECK(window.tabCount() == 2 && window.path().isEmpty());
    blank->insertLiteral("An unsaved draft");
    CHECK(!window.close());
    pressChoice(window, "Save and Close");
    CHECK(until([&] { return blank->findChild<QFileDialog *>() != nullptr; }));
    chooser = blank->findChild<QFileDialog *>();
    chooser->reject();
    CHECK(window.tabCount() == 2 && window.isVisible());
    CHECK(!window.close());
    pressChoice(window, "Save and Close");
    CHECK(until([&] { return blank->findChild<QFileDialog *>() != nullptr; }));
    chooser = blank->findChild<QFileDialog *>();
    chooser->hide();
    chooser->selectFile(renamed);
    chooser->show();
    CHECK(chooser->selectedFiles() == QStringList{renamed});
    static_cast<QDialog *>(chooser)->accept();
    CHECK(until([&] { return !window.isVisible(); }));
    CHECK(read(renamed).contains("An unsaved draft"));
}

void testWindow(const QTemporaryDir &tmp)
{
    const auto path = tmp.filePath("Manuscript.pretty.txt");
    const QByteArray bytes = "Book//Note 1: Beginning: A reference to crumb 3 here.\n"
                             "Note 2: Onslaught #1: A middle.\n"
                             "Note 3: Finale: Last passage.\n";
    write(path, bytes);
    Preferences prefs(tmp.filePath("preferences.ini"));
    prefs.settings().setValue("editor/live-save", false);
    prefs.settings().setValue("editor/backup", false);
    MainWindow window(prefs);
    window.setAttribute(Qt::WA_DeleteOnClose, false);
    CHECK(window.loadDocument(path));
    window.activateManuscript(false);
    auto *editor = window.editor();
    CHECK(until([&] { return editor->hasFocus(); }));
    CHECK(!window.windowTitle().startsWith("•"));
    CHECK(editor->textCursor().blockNumber() == 2);
    CHECK(editor->cursorRect(QTextCursor(editor->document())).top() >= 0);
    CHECK(editor->viewport()->rect().contains(editor->cursorRect()));
    const int copyPosition = editor->textCursor().position();
    key(Qt::Key_1, Qt::ControlModifier);
    CHECK(editor->textCursor().position() == copyPosition && !editor->textCursor().hasSelection());
    CHECK(QApplication::clipboard()->text() == "note 3");
    const int origin = bytes.indexOf("crumb 3") + 4;
    editor->jumpTo(origin);
    key(Qt::Key_J, Qt::ControlModifier | Qt::ShiftModifier);
    CHECK(editor->textCursor().blockNumber() == 2);
    key(Qt::Key_F2);
    CHECK(editor->textCursor().position() == origin);
    key(Qt::Key_F2, Qt::ShiftModifier);
    CHECK(editor->textCursor().blockNumber() == 2);

    key(Qt::Key_H, Qt::ControlModifier);
    auto *find = window.findChild<QLineEdit *>("cw-find");
    auto *replace = window.findChild<QLineEdit *>("cw-replacement");
    CHECK(find && replace && find->hasFocus());
    find->setText("middle");
    CHECK(until([&] { return editor->textCursor().selectedText() == "middle"; }));
    const auto before = editor->manuscriptText();
    key(Qt::Key_Y, Qt::ControlModifier);
    CHECK(editor->manuscriptText() == before && find->hasFocus());
    key(Qt::Key_H, Qt::ControlModifier);
    CHECK(replace->hasFocus());
    key(Qt::Key_H, Qt::ControlModifier);
    CHECK(find->hasFocus());
    key(Qt::Key_Escape);
    CHECK(editor->hasFocus() && !editor->textCursor().hasSelection());

    editor->openAtEnd();
    key(Qt::Key_X, {}, "x");
    CHECK(window.windowTitle().startsWith("•"));
    CHECK(!window.close());
    pressChoice(window, "Keep Editing");
    CHECK(window.isVisible() && read(path) == bytes);
    CHECK(!window.close());
    pressChoice(window, "Save and Close");
    CHECK(until([&] { return !window.isVisible(); }));
    CHECK(read(path).endsWith("Last passage.x\n"));
    CHECK(prefs.lastDocument() == path);
}

void testDuplicateHistory(const QTemporaryDir &tmp)
{
    const auto path = tmp.filePath("Duplicates.pretty.txt");
    const QByteArray bytes = "Colors//Crumb 7: Alpha: red.\nCrumb 7: Beta: blue.";
    write(path, bytes);
    Preferences prefs(tmp.filePath("duplicates.ini"));
    prefs.settings().setValue("editor/live-save", false);
    prefs.settings().setValue("editor/backup", false);
    MainWindow window(prefs);
    window.setAttribute(Qt::WA_DeleteOnClose, false);
    CHECK(window.loadDocument(path));
    window.activateManuscript(false);
    auto *ed = window.editor();
    CHECK(until([&] { return ed->hasFocus(); }));
    const int exact = bytes.indexOf("blue") + 2;
    ed->jumpTo(exact);
    ed->jumpTo(bytes.indexOf("red"));
    key(Qt::Key_3, Qt::ControlModifier | Qt::ShiftModifier);
    auto *tree = window.findChild<QTreeWidget *>("visitHistory");
    auto *historySearch = window.findChild<QLineEdit *>("historySearch");
    CHECK(tree && historySearch && historySearch->hasFocus());
    CHECK(tree->columnCount() == 1);
    const auto rows = tree->findItems("Beta", Qt::MatchExactly, 0);
    CHECK(rows.size() == 1);
    tree->setCurrentItem(rows.first());
    key(Qt::Key_Return);
    CHECK(ed->hasFocus() && ed->textCursor().position() == exact);
    key(Qt::Key_F2);
    CHECK(ed->textCursor().position() == bytes.indexOf("red"));
    key(Qt::Key_NumberSign, Qt::ControlModifier | Qt::ShiftModifier);
    key(Qt::Key_B, {}, "b");
    key(Qt::Key_E, {}, "e");
    key(Qt::Key_Return);
    CHECK(ed->textCursor().position() == exact);
    key(Qt::Key_periodcentered, Qt::ControlModifier | Qt::ShiftModifier);
    key(Qt::Key_A, {}, "a");
    key(Qt::Key_L, {}, "l");
    key(Qt::Key_Return);
    CHECK(ed->textCursor().position() == bytes.indexOf("red"));
    key(Qt::Key_F4);
    CHECK(ed->textCursor().selectedText() == "7");
    CHECK(window.findChild<QLabel *>("notice")->text().contains("Expected 2"));
    key(Qt::Key_F4, Qt::ShiftModifier);
    CHECK(ed->textCursor().blockNumber() == 0);
    key(Qt::Key_Escape);
    key(Qt::Key_Y, Qt::ControlModifier);
    CHECK(!ed->manuscriptText().contains("Alpha"));
    CHECK(!window.close());
    pressChoice(window, "Discard and Close");
    CHECK(until([&] { return !window.isVisible(); }));
    CHECK(read(path) == bytes);
}

void testMentionCommands(const QTemporaryDir &tmp)
{
    const auto path = tmp.filePath("Goose.pretty.txt");
    const QByteArray text = "Book//Cranolo 1: Moonglass #1: Inspector Goose writes.\n"
                            "Cranolo 2: Next: The lunar auditor reads Cranolo 1 beside Moonglass.\n"
                            "Cranolo 3: Last: Goose is at the desk.";
    write(path, text);
    write(ManuscriptPath::companion(path, ".characters"), "Inspector Goose, The lunar auditor, Goose\n");
    Preferences prefs(tmp.filePath("mention-shortcuts.ini"));
    prefs.settings().setValue("editor/backup", false);
    prefs.settings().setValue("editor/live-save", false);
    MainWindow window(prefs);
    window.setAttribute(Qt::WA_DeleteOnClose, false);
    CHECK(window.loadDocument(path));
    window.activateManuscript(true);
    auto *editor = window.editor();
    CHECK(until([&] { return editor->hasFocus(); }));
    const int origin = editor->textCursor().position();
    const int first = text.indexOf("Inspector Goose");
    const int second = text.indexOf("The lunar auditor");
    const int third = text.lastIndexOf("Goose");
    auto click = [&](int index, Qt::KeyboardModifiers mods) {
        QTextCursor source(editor->document());
        source.setPosition(index);
        const auto point = editor->cursorRect(source).center() + QPoint(1, 0);
        CHECK(editor->viewport()->rect().contains(point));
        const auto global = editor->viewport()->mapToGlobal(point);
        QMouseEvent press(QEvent::MouseButtonPress, point, global, Qt::LeftButton, Qt::LeftButton, mods);
        QApplication::sendEvent(editor->viewport(), &press);
        QMouseEvent release(QEvent::MouseButtonRelease, point, global, Qt::LeftButton, Qt::NoButton, mods);
        QApplication::sendEvent(editor->viewport(), &release);
    };
    click(second + 3, Qt::ControlModifier);
    CHECK(editor->textCursor().position() == first);
    key(Qt::Key_Left, Qt::AltModifier);
    CHECK(editor->textCursor().position() == origin);
    key(Qt::Key_Right, Qt::AltModifier);
    CHECK(editor->textCursor().position() == first);
    key(Qt::Key_F6); // No earlier mention adds no jump.
    CHECK(editor->textCursor().position() == first);
    key(Qt::Key_F6, Qt::ShiftModifier);
    CHECK(editor->textCursor().position() == second);
    click(second + 3, Qt::ControlModifier | Qt::ShiftModifier);
    CHECK(editor->textCursor().position() == third);
    key(Qt::Key_J, Qt::ControlModifier | Qt::ShiftModifier);
    CHECK(editor->textCursor().position() == second);
    key(Qt::Key_F6);
    CHECK(editor->textCursor().position() == first);
    key(Qt::Key_F2);
    CHECK(editor->textCursor().position() == second);
    click(text.lastIndexOf("Cranolo 1") + 2, Qt::ControlModifier);
    CHECK(editor->textCursor().blockNumber() == 0);
    key(Qt::Key_F2);
    CHECK(editor->textCursor().position() == second);
    const int genreTitle = text.indexOf("Moonglass"), genreBody = text.lastIndexOf("Moonglass");
    editor->jumpTo(genreBody + 2, false);
    key(Qt::Key_F6);
    CHECK(editor->textCursor().position() == genreTitle);
    key(Qt::Key_F6, Qt::ShiftModifier);
    CHECK(editor->textCursor().position() == genreBody);
    key(Qt::Key_4, Qt::ControlModifier | Qt::ShiftModifier);
    auto *genreSearch = window.findChild<QLineEdit *>("genresSearch");
    CHECK(genreSearch && genreSearch->hasFocus());
    genreSearch->setText("moongl");
    key(Qt::Key_Return, Qt::ControlModifier);
    auto *results = window.findChild<QTableView *>("synonymMatches");
    CHECK(results && until([&] { return results->hasFocus() && results->model()->rowCount() == 2; }));
    key(Qt::Key_Return);
    CHECK(editor->textCursor().selectedText() == "Moonglass");
    // Deleting the first-line separator switches modes in the same editor.
    auto mode = editor->textCursor();
    mode.setPosition(4);
    mode.setPosition(6, QTextCursor::KeepAnchor);
    mode.removeSelectedText();
    CHECK(editor->model().isGeneric());
    editor->jumpTo(genreBody, false);
    key(Qt::Key_F6);
    CHECK(editor->textCursor().position() == genreBody);
    key(Qt::Key_Z, Qt::ControlModifier);
    CHECK(!editor->model().isGeneric());
    editor->jumpTo(genreBody + 2, false);
    key(Qt::Key_F6);
    CHECK(editor->textCursor().position() == genreTitle);
    editor->jumpTo(second, false);
    key(Qt::Key_S, Qt::ControlModifier);
    CHECK(until([&] { return !window.windowTitle().startsWith(QStringLiteral("• ")); }));
    key(Qt::Key_U, Qt::ControlModifier);
    auto *picker = window.findChild<QDialog *>("symbolPicker");
    CHECK(picker && until([&] { return picker->findChild<QLineEdit *>("symbolSearch")->hasFocus(); }));
    key(Qt::Key_Escape);
    CHECK(until([&] { return !picker->isVisible(); }));

    const auto generic = tmp.filePath("GooseNovel.pretty.txt");
    write(generic, "The Goose Novel\nInspector Goose writes.\nThe lunar auditor reads.");
    write(ManuscriptPath::companion(generic, ".characters"), "Inspector Goose, The lunar auditor\n");
    CHECK(window.loadDocument(generic));
    window.activateManuscript(false);
    CHECK(until([&] { return editor->hasFocus(); }));
    editor->jumpTo(editor->manuscriptText().indexOf("lunar") + 1);
    key(Qt::Key_J, Qt::ControlModifier | Qt::ShiftModifier);
    CHECK(editor->textCursor().position() == editor->manuscriptText().indexOf("Inspector"));
    key(Qt::Key_F, Qt::ControlModifier);
    auto *find = window.findChild<QLineEdit *>("cw-find");
    find->setText("lunar auditor");
    CHECK(until([&] { return editor->textCursor().selectedText() == "lunar auditor"; }));
    const auto beforeAppend = editor->textCursor();
    const int oldAnchor = beforeAppend.anchor();
    const int oldPosition = beforeAppend.position();
    key(Qt::Key_N, Qt::ControlModifier);
    CHECK(editor->hasFocus() && !find->isVisibleTo(&window));
    key(Qt::Key_Z, Qt::ControlModifier);
    CHECK(editor->textCursor().selectedText() == "lunar auditor");
    CHECK(editor->textCursor().anchor() == oldAnchor && editor->textCursor().position() == oldPosition);
    if (!window.close()) pressChoice(window, "Discard and Close");
}

void testGenreSpelling(const QTemporaryDir &tmp)
{
    const QString path = tmp.filePath("GenreSpelling.pretty.txt");
    const auto manuscript = QStringLiteral("Book//Crumb 1: Qzäß Blepik #1: Here is QZÄSS BLEPIK. "
                                           "Elsewhere: Blepik.\nCrumb 2: Note: Blepik.");
    write(path, manuscript.toUtf8());
    Preferences prefs(tmp.filePath("genre-spelling.ini"));
    prefs.settings().setValue("editor/live-save", false);
    prefs.settings().setValue("editor/spell-check", true);
    MainWindow window(prefs);
    window.setAttribute(Qt::WA_DeleteOnClose, false);
    CHECK(window.loadDocument(path));
    window.activateManuscript(true);
    auto *editor = window.editor();
    auto errors = [&] {
        QList<int> positions;
        for (const auto &sel : editor->extraSelections())
            if (sel.format.underlineStyle() == QTextCharFormat::WaveUnderline)
                positions.append(sel.cursor.selectionStart());
        return positions;
    };
    const int first = int(manuscript.indexOf("Elsewhere: Blepik")) + 11;
    CHECK(until([&] { return errors() == QList<int>{first, int(manuscript.lastIndexOf("Blepik"))}; }));
    editor->jumpTo(0);
    key(Qt::Key_F8);
    auto *review = window.findChild<QDialog *>("spellingReview");
    CHECK(review && until([&] { return editor->textCursor().selectionStart() == first; }));
    review->findChild<QLineEdit *>("spellingReplacement")->setText("reed");
    review->findChild<QPushButton *>("spellingReplaceAll")->click();
    CHECK(until([&] { return editor->manuscriptText().count("reed") == 2; }));
    CHECK(editor->manuscriptText().contains(QStringLiteral("Qzäß Blepik #1: Here is QZÄSS BLEPIK.")));
    review->close();
    editor->undo();
    CHECK(editor->manuscriptText() == manuscript);
    QTextCursor prefix(editor->document());
    prefix.setPosition(6, QTextCursor::KeepAnchor);
    prefix.removeSelectedText();
    CHECK(editor->model().isGeneric() && until([&] { return errors().size() > 2; }));
    editor->undo();
    CHECK(!editor->model().isGeneric() && until([&] { return errors().size() == 2; }));
}

void testWordCommandsAndStatus(const QTemporaryDir &tmp)
{
    Preferences prefs(tmp.filePath("word-shortcuts.ini"));
    CHECK(!prefs.enabled("copy-deleted"));
    prefs.settings().setValue("editor/copy-deleted", true);
    MainWindow window(prefs);
    window.setAttribute(Qt::WA_DeleteOnClose, false);
    window.resize(1050, 650);
    window.activateManuscript(false);
    auto *editor = window.editor();
    editor->loadText("The well-read doctor.");
    editor->jumpTo(7, false);
    CHECK(editor->copiesDeletedText() && until([&] { return editor->hasFocus(); }));
    auto *link = window.findChild<QToolButton *>("crumbsWebsite");
    CHECK(link && until([&] { return link->isVisible(); }));
    CHECK(qAbs(link->mapTo(&window, link->rect().center()).x() - window.rect().center().x()) <= 2);
    QTextBrowser browser;
    QList<QUrl> urls;
    QObject::connect(&browser, &QTextBrowser::sourceChanged, [&](const QUrl &url) { urls << url; });
    QDesktopServices::setUrlHandler("https", &browser, "sourceChanged");
    link->click();
    CHECK(urls.size() == 1 && urls.last() == QUrl("https://www.thecrumbs.org/"));
    editor->setFocus();
    key(Qt::Key_2, Qt::ControlModifier);
    CHECK(editor->textCursor().selectedText() == "well-read");
    for (const int suffix : {Qt::Key_D, Qt::Key_S, Qt::Key_T}) {
        key(Qt::Key_L, Qt::ControlModifier | Qt::ShiftModifier);
        CHECK(!link->isVisible());
        key(suffix);
    }
    CHECK(urls.size() == 4 && urls[1].path() == "/dictionary/well-read"
          && urls[2].fragment() == "synonyms" && urls[3].path() == "/thesaurus/well-read");
    key(Qt::Key_L, Qt::ControlModifier | Qt::ShiftModifier);
    key(Qt::Key_Escape);
    CHECK(link->isVisible() && urls.size() == 4);
    const QString text = "Book.\nA heading.";
    editor->loadText(text);
    editor->jumpTo(text.indexOf("heading") + 2, false);
    const auto position = editor->textCursor().position();
    auto commit = [&](const QString &choice) {
        QInputMethodEvent preedit(choice, {});
        QApplication::sendEvent(editor, &preedit);
        CHECK(editor->textCursor().position() == position);
        QInputMethodEvent done;
        done.setCommitString(choice, -1, 1);
        QApplication::sendEvent(editor, &done);
    };
    auto *status = window.findChild<QLabel *>("documentStatus");
    key(Qt::Key_K, Qt::ControlModifier | Qt::ShiftModifier);
    CHECK(status->text().contains(CommandShortcuts::display(QKeySequence("Ctrl+Shift+K"))) && status->text().contains("1 Title 1"));
    QKeyEvent repeatPrefix(QEvent::KeyPress, Qt::Key_K, Qt::ControlModifier | Qt::ShiftModifier, "K", true);
    QApplication::sendEvent(editor, &repeatPrefix);
    key(Qt::Key_Shift, Qt::ShiftModifier);
    commit("1");
    CHECK(editor->model().headingLevel(2) == 1 && editor->manuscriptText() == "Book.\n\n─ A heading. ─\n");
    CHECK(editor->textCursor().position() == position + 3);
    editor->undo();
    CHECK(editor->manuscriptText() == text);
    editor->jumpTo(position, false);
    const int beforeLookup = urls.size();
    for (const QString &suffix : {QString("d"), QString("s"), QString("T")}) {
        key(Qt::Key_L, Qt::ControlModifier | Qt::ShiftModifier);
        commit(suffix);
        CHECK(editor->manuscriptText() == text && !editor->document()->isUndoAvailable());
    }
    CHECK(urls.size() == beforeLookup + 3);
    CHECK(urls[beforeLookup].path() == "/dictionary/heading" && urls[beforeLookup + 1].fragment() == "synonyms" &&
          urls.last().path() == "/thesaurus/heading");
    key(Qt::Key_K, Qt::ControlModifier | Qt::ShiftModifier);
    key(Qt::Key_Escape);
    key(Qt::Key_1, {}, "1");
    CHECK(editor->manuscriptText() == QString(text).insert(position, '1'));
    window.resize(270, 350);
    CHECK(until([&] { return !link->isVisible(); }));
    QDesktopServices::unsetUrlHandler("https");
}

void testManuscriptLinks(const QTemporaryDir &tmp)
{
    const auto path = tmp.filePath("Links.pretty.txt");
    const QString text = QStringLiteral("Book//Crumb 1: T: Goose writes.\nCrumb 2: www.example.org/Goose: End.");
    write(path, text.toUtf8());
    write(ManuscriptPath::companion(path, ".characters"), "Goose\n");
    Preferences prefs(tmp.filePath("link-shortcuts.ini"));
    prefs.settings().setValue("editor/backup", false);
    MainWindow window(prefs);
    window.setAttribute(Qt::WA_DeleteOnClose, false);
    CHECK(window.loadDocument(path));
    window.activateManuscript(true);
    auto *editor = window.editor();
    CHECK(until([&] { return editor->hasFocus(); }));

    // Qt's URL handler can invoke an existing QUrl signal. Observe the exact
    // target, without launching a browser or issuing a network request.
    QTextBrowser receiver;
    QList<QUrl> opened;
    QObject::connect(&receiver, &QTextBrowser::sourceChanged, [&](const QUrl &url) { opened << url; });
    QDesktopServices::setUrlHandler("https", &receiver, "sourceChanged");
    const QUrl expected("https://www.example.org/Goose");
    const int name = text.lastIndexOf("Goose");
    editor->jumpTo(name + 2);
    auto formatAt = [&](int position) {
        const auto block = editor->document()->findBlock(position);
        for (const auto &span : block.layout()->formats())
            if (position >= block.position() + span.start && position < block.position() + span.start + span.length)
                return span.format;
        return QTextCharFormat();
    };
    CHECK(until([&] { return formatAt(name).fontUnderline(); }));
    CHECK(formatAt(name).fontWeight() == QFont::Bold && !formatAt(name + 5).fontUnderline());
    key(Qt::Key_J, Qt::ControlModifier | Qt::ShiftModifier);
    CHECK(opened.size() == 1 && opened.last() == expected && editor->textCursor().position() == name + 2);

    auto point = editor->cursorRect().center() + QPoint(1, 0);
    auto global = editor->viewport()->mapToGlobal(point);
#ifdef Q_OS_MACOS
    const auto modifier = Qt::MetaModifier;
#else
    const auto modifier = Qt::ControlModifier;
#endif
    QMouseEvent click(QEvent::MouseButtonPress, point, global, Qt::LeftButton, Qt::LeftButton, modifier);
    QApplication::sendEvent(editor->viewport(), &click);
    CHECK(opened.size() == 2 && opened.last() == expected && editor->textCursor().position() == name + 2);

    QTimer::singleShot(0, [&] {
        auto *menu = qobject_cast<QMenu *>(QApplication::activePopupWidget());
        CHECK(menu && !menu->actions().isEmpty());
        auto *action = menu->actions().constFirst();
        CHECK(action->text() == "&Open Link\t" + CommandShortcuts::display(QKeySequence("Ctrl+Shift+J")));
        action->trigger();
        menu->close();
    });
    QContextMenuEvent request(QContextMenuEvent::Mouse, point, global);
    QApplication::sendEvent(editor->viewport(), &request);
    CHECK(opened.size() == 3 && opened.last() == expected);

    const auto generic = tmp.filePath("LinkNovel.pretty.txt");
    write(generic, "A Novel\nRead https://example.org/a_(b).");
    CHECK(window.loadDocument(generic));
    window.activateManuscript(false);
    CHECK(until([&] { return editor->hasFocus(); }));
    const int end = editor->manuscriptText().lastIndexOf(u'.');
    editor->jumpTo(end);
    CHECK(until([&] { return formatAt(end - 1).fontUnderline(); }));
    CHECK(!formatAt(end).fontUnderline());
    key(Qt::Key_J, Qt::ControlModifier | Qt::ShiftModifier);
    CHECK(opened.size() == 4 && opened.last() == QUrl("https://example.org/a_(b)"));
    QDesktopServices::unsetUrlHandler("https");
    CHECK(window.close());
}

void testWritingTools(const QTemporaryDir &tmp)
{
    const auto path = tmp.filePath("Writing.pretty.txt");
    write(path, QStringLiteral("A Book//Crumb 1: T: red—blue / fox.\nCrumb 2: U: end\n").toUtf8());
    write(ManuscriptPath::companion(path, ".characters"), "\"Fox, Captain\", Red Fox\n");
    write(ManuscriptPath::companion(path, ".recurring"), "red, scarlet\n");
    write(ManuscriptPath::companion(path, ".dictionary"), "Zorbo\n");
    Preferences prefs(tmp.filePath("writing.ini"));
    prefs.settings().setValue("editor/live-save", false);
    prefs.settings().setValue("editor/backup", false);
    MainWindow window(prefs);
    window.setAttribute(Qt::WA_DeleteOnClose, false);
    CHECK(window.loadDocument(path));
    window.activateManuscript(false);
    auto *ed = window.editor();
    CHECK(until([&] { return ed->hasFocus(); }));

    key(Qt::Key_I, Qt::ControlModifier | Qt::ShiftModifier);
    auto *stats = window.findChild<QDialog *>("statisticsDialog");
    CHECK(stats && stats->isVisible() && !stats->isModal());
    const auto figure = [&](const char *name) { return stats->findChild<QLabel *>(name)->text(); };
    CHECK(figure("statisticsCrumbs") == "2");
    CHECK(figure("statisticsWords") == "12");
    CHECK(figure("statisticsAverage") == QLocale().toString(6.0, 'f', 2));

    stats->activateWindow();
    CHECK(until([&] { return stats->isActiveWindow(); }));
    window.activateManuscript(false);
    CHECK(until([&] { return ed->hasFocus(); }));
    key(Qt::Key_P, Qt::ControlModifier);
    auto *find = window.findChild<QLineEdit *>("cw-find");
    CHECK(find && find->hasFocus());
    auto *words = window.findChild<QCheckBox *>("cw-search-word");
    auto *wrap = window.findChild<QCheckBox *>("cw-search-wrap");
    const bool oldWords = words->isChecked(), oldWrap = wrap->isChecked();
    key(Qt::Key_W, Qt::ControlModifier);
    key(Qt::Key_W, Qt::AltModifier);
    CHECK(words->isChecked() != oldWords && wrap->isChecked() != oldWrap && window.isVisible());
    ed->setFocus();
    ed->openAtEnd();
    key(Qt::Key_W, Qt::ControlModifier);
    CHECK(!ed->manuscriptText().contains("end"));
    CHECK(figure("statisticsWords") == "11");
    key(Qt::Key_R, Qt::ControlModifier);
    CHECK(find->hasFocus());
    key(Qt::Key_L, Qt::ControlModifier);
    CHECK(window.findChild<QLineEdit *>("cw-crumb-number")->hasFocus());
    key(Qt::Key_N, Qt::ControlModifier);
    CHECK(ed->hasFocus() && ed->textCursor().blockNumber() == 2);
    CHECK(figure("statisticsCrumbs") == "3");
    CHECK(window.findChild<QLabel *>("todayCount")->text().contains("1"));
    key(Qt::Key_Escape);

    key(Qt::Key_Exclam, Qt::ControlModifier | Qt::ShiftModifier);
    CHECK(!ed->hasFocus());
    key(Qt::Key_Return, Qt::ControlModifier);
    auto *names = qobject_cast<QMenu *>(QApplication::activePopupWidget());
    CHECK(names && names->activeAction()->text() == "Fox, Captain");
    QKeyEvent chooseName(QEvent::KeyPress, Qt::Key_Return, {});
    QApplication::sendEvent(names, &chooseName);
    CHECK(until([&] { return ed->hasFocus(); }));
    CHECK(ed->textCursor().block().text().endsWith("Fox, Captain"));

    const int nameStart = ed->manuscriptText().indexOf("Fox, Captain");
    ed->selectRange(nameStart, nameStart + 12, false);
    for (const auto section : {Qt::Key_1, Qt::Key_2}) {
        key(section, Qt::ControlModifier | Qt::ShiftModifier);
#ifdef Q_OS_MACOS
        key(Qt::Key_I, Qt::ControlModifier);
#else
        key(Qt::Key_Insert);
#endif
        auto *form = window.findChild<QDialog *>(section == Qt::Key_1 ? "charactersEditDialog" : "recurringEditDialog");
        CHECK(form && form->isVisible());
        auto *field = form->findChild<QLineEdit *>("synonymText");
        CHECK(until([&] { return field->hasFocus(); }));
        CHECK(field->selectedText() == "\"Fox, Captain\"");
        if (section == Qt::Key_1) {
            key(Qt::Key_Escape);
        } else {
            key(Qt::Key_Return);
            CHECK(read(ManuscriptPath::companion(path, ".recurring")).contains("\"Fox, Captain\""));
        }
        CHECK(ed->textCursor().selectedText() == "Fox, Captain");
        QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        window.activateManuscript(false);
        CHECK(until([&] { return ed->hasFocus(); }));
    }

    const auto copy = tmp.filePath("Copy.pretty.txt");
    key(Qt::Key_S, Qt::ControlModifier | Qt::ShiftModifier);
    auto *chooser = window.findChild<QFileDialog *>();
    CHECK(chooser && chooser->isVisible());
    // Qt preserves whatever the focused filename field currently contains
    // when selectFile() is called on a visible widget dialog.
    chooser->hide();
    chooser->selectFile(copy);
    chooser->show();
    CHECK(chooser->selectedFiles() == QStringList{copy});
    static_cast<QDialog *>(chooser)->accept();
    CHECK(until([&] { return window.path() == copy && QFile::exists(ManuscriptPath::companion(copy, ".dictionary")); }));
    for (auto suffix : {".characters", ".recurring", ".dictionary"})
        CHECK(read(ManuscriptPath::companion(path, suffix)) == read(ManuscriptPath::companion(copy, suffix)));
    CHECK(read(path).endsWith("U: end\n"));
    stats->close();
    window.activateManuscript(false);
    CHECK(until([&] { return ed->hasFocus(); }));
    key(Qt::Key_W, Qt::AltModifier);
    CHECK(until([&] { return !window.isVisible(); }));
}

void testGroupedLiveEdits(const QTemporaryDir &tmp)
{
    const auto path = tmp.filePath("Live.pretty.txt");
    const QByteArray original = "The fox";
    write(path, original);
    Preferences prefs(tmp.filePath("live.ini"));
    prefs.settings().setValue("editor/save-delay", 1);
    prefs.settings().setValue("editor/backup", false);
    MainWindow window(prefs);
    window.setAttribute(Qt::WA_DeleteOnClose, false);
    CHECK(window.loadDocument(path));
    window.activateManuscript(false);
    auto *ed = window.editor();
    CHECK(until([&] { return ed->hasFocus(); }));
    key(Qt::Key_A, {}, "a");
    CHECK(until([&] { return published(ed) && readIfAvailable(path) == original + "a"; }));
    key(Qt::Key_B, {}, "b");
    key(Qt::Key_Z, Qt::ControlModifier);
    CHECK(ed->manuscriptText() == original && !ed->document()->isUndoAvailable());
    key(Qt::Key_Z, Qt::ControlModifier | Qt::ShiftModifier);
    CHECK(ed->manuscriptText() == original + "ab");
    auto *status = window.findChild<QLabel *>("documentStatus");
    key(Qt::Key_Space, Qt::ControlModifier);
    key(Qt::Key_Q, Qt::ShiftModifier, "Q");
    key(Qt::Key_F, {}, "f");
    CHECK(until([&] { return published(ed) && readIfAvailable(path) == original + "ab"; }));
    CHECK(status->text().contains("Qf") && ed->viSelectionActive());
    key(Qt::Key_O, {}, "o");
    key(Qt::Key_X, {}, "x");
    key(Qt::Key_Return);
    CHECK(ed->textCursor().selectedText() == "foxab" && !ed->viSelectionActive());
    CHECK(window.close());
}

void testLiveSaveWhileEditingPrettyText(const QTemporaryDir &tmp)
{
    const auto path = tmp.filePath(QStringLiteral("Cèlia’s log.pretty.txt"));
    const auto characters = ManuscriptPath::companion(path, ".characters");
    const QByteArray names = "Cèlia\nMarina\n";
    QString original;
    for (int line = 1; line <= 200; ++line)
        original += QStringLiteral("Voyage %1 — The ferry returns.\n").arg(line);
    original += QStringLiteral("Last entry.  \n\n\n");
    write(path, original.toUtf8());
    write(characters, names);
    const int insertion = original.indexOf(QStringLiteral("The ferry"), original.indexOf("Voyage 145"));
    CHECK(insertion > 0);
    const QString added = QStringLiteral("◂Cèlia▸ 日本 🐦 ");
    const QString expected = original.left(insertion) + added + original.mid(insertion);
    Preferences prefs(tmp.filePath("editable-pretty-text.ini"));
    prefs.settings().setValue("editor/live-save", true);
    prefs.settings().setValue("editor/save-delay", 1);
    prefs.settings().setValue("editor/backup", false);
    {
        MainWindow window(prefs);
        window.setAttribute(Qt::WA_DeleteOnClose, false);
        CHECK(window.loadDocument(path));
        window.activateManuscript(false);
        auto *editor = window.editor();
        CHECK(until([&] { return editor->hasFocus(); }));
        auto *inspect = window.findChild<QAction *>("prettyTextView");
        auto *edit = window.findChild<QAction *>("editPrettyText");
        CHECK(inspect && edit && inspect->isEnabled());
        inspect->trigger();
        CHECK(editor->showManuscriptMarkup() && editor->isReadOnly() && edit->isVisible());
        edit->trigger();
        CHECK(!editor->isReadOnly() && editor->hasFocus());
        auto caret = editor->textCursor();
        caret.setPosition(insertion);
        editor->setTextCursor(caret);
        editor->centerCursor();
        QInputMethodEvent input;
        input.setCommitString(added);
        QApplication::sendEvent(editor, &input);
        CHECK(editor->manuscriptText() == expected);
        // Select backward so swapping the anchor and caret is observable.
        caret = editor->textCursor();
        const int anchor = insertion + int(added.size());
        CHECK(caret.position() == anchor);
        caret.setPosition(insertion, QTextCursor::KeepAnchor);
        editor->setTextCursor(caret);
        QApplication::processEvents();
        const int scroll = editor->verticalScrollBar()->value();
        const auto location = editor->cursorRect();
        CHECK(!published(editor) && scroll > 0 && editor->viewport()->rect().intersects(location));
        CHECK(until([&] {
            CHECK(editor->hasFocus() && editor->showManuscriptMarkup() && !editor->isReadOnly());
            CHECK(editor->textCursor().position() == insertion && editor->textCursor().anchor() == anchor);
            CHECK(editor->textCursor().selectedText() == added && editor->cursorRect() == location);
            CHECK(editor->verticalScrollBar()->value() == scroll);
            return published(editor) && readIfAvailable(path) == expected.toUtf8();
        }));
        CHECK(read(characters) == names && editor->document()->isUndoAvailable());
        CHECK(window.close());
    }
    MainWindow reopened(prefs);
    reopened.setAttribute(Qt::WA_DeleteOnClose, false);
    CHECK(reopened.loadDocument(path));
    auto *inspect = reopened.findChild<QAction *>("prettyTextView");
    CHECK(inspect && inspect->isEnabled());
    if (!reopened.editor()->showManuscriptMarkup()) inspect->trigger();
    CHECK(reopened.editor()->showManuscriptMarkup() && reopened.editor()->manuscriptText() == expected);
    CHECK(read(path) == expected.toUtf8() && read(characters) == names);
    CHECK(reopened.close());
}

void testKeyboardLayouts(const QTemporaryDir &tmp)
{
    Preferences prefs(tmp.filePath("key-layouts.ini"));
    prefs.settings().setValue("editor/live-save", false);
    MainWindow window(prefs);
    window.setAttribute(Qt::WA_DeleteOnClose, false);
    window.activateManuscript(false);
    auto *editor = window.editor();
    CHECK(until([&] { return editor->hasFocus(); }));
    const auto panel = [&](int keycode, const char *field) {
        key(keycode, Qt::ControlModifier | Qt::ShiftModifier);
        auto *search = window.findChild<QLineEdit *>(field);
        CHECK(search && search->hasFocus());
        editor->setFocus();
    };
    // Qt reports either a digit or the character printed on that shifted
    // key. English and Spanish disagree on the second and third keys.
    panel(Qt::Key_At, "recurringSearch");
    panel(Qt::Key_QuoteDbl, "recurringSearch");
    panel(Qt::Key_NumberSign, "historySearch");
    panel(Qt::Key_periodcentered, "historySearch");
    key(Qt::Key_At, Qt::GroupSwitchModifier, "@");
#ifdef Q_OS_MACOS
    key(Qt::Key_3, Qt::AltModifier, "#");
    key(Qt::Key_W, Qt::AltModifier, QStringLiteral("∑"));
    CHECK(editor->manuscriptText() == QStringLiteral("@#∑") && window.isVisible());
    key(Qt::Key_Space, Qt::ControlModifier | Qt::ShiftModifier);
    CHECK(editor->viSelectionActive());
    key(Qt::Key_Escape);
    key(Qt::Key_A, Qt::MetaModifier);
    CHECK(editor->textCursor().hasSelection());
    key(Qt::Key_C, Qt::MetaModifier);
    CHECK(QApplication::clipboard()->text() == editor->manuscriptText());
#else
    key(Qt::Key_3, Qt::ControlModifier | Qt::AltModifier, "#");
    CHECK(editor->manuscriptText() == "@#" && editor->hasFocus());
#endif
}

void testGenericWindow(const QTemporaryDir &tmp)
{
    const QString path = tmp.filePath("Moon.pretty.txt");
    const QByteArray bytes = "Cartography\n\nThe Arrival\n-----------\nA goose counted twice.\nThe moon waited.\n";
    const QByteArray converted = "Cartography\n\n─ ─ The Arrival\nA goose counted twice.\nThe moon waited.\n";
    write(path, bytes);
    write(ManuscriptPath::companion(path, ".bookmarks"),
          R"({"version":1,"bookmarks":[{"category":"Scenes","name":"Arrival","line":3}]})");
    Preferences prefs(tmp.filePath("generic.ini"));
    prefs.settings().setValue("editor/backup", false);
    prefs.settings().setValue("editor/save-delay", 1);
    MainWindow window(prefs);
    window.setAttribute(Qt::WA_DeleteOnClose, false);
    CHECK(window.openDocumentInTab(path, false, 2));
    window.activateManuscript(false);
    auto *ed = window.editor();
    CHECK(until([&] { return ed->hasFocus(); }));
    auto *mode = window.findChild<QLabel *>("documentMode");
    CHECK(mode && mode->text() == "Generic mode");
    key(Qt::Key_L, Qt::ControlModifier);
    auto *number = window.findChild<QLineEdit *>("cw-crumb-number");
    CHECK(number && number->accessibleName() == "Line number" && number->hasFocus());
    number->setText("2");
    key(Qt::Key_Return);
    CHECK(ed->hasFocus() && ed->textCursor().blockNumber() == 1);
    key(Qt::Key_Dollar, Qt::ControlModifier | Qt::ShiftModifier);
    auto *titles = window.findChild<QLineEdit *>("genresSearch");
    CHECK(titles && titles->hasFocus());
    titles->setText("rri");
    key(Qt::Key_Return, Qt::ControlModifier);
    CHECK(titles->text().isEmpty() && ed->hasFocus() && ed->textCursor().blockNumber() == 2);
    key(Qt::Key_I, Qt::ControlModifier | Qt::ShiftModifier);
    auto *stats = window.findChild<QDialog *>("statisticsDialog");
    auto *count = stats ? stats->findChild<QLabel *>("statisticsCrumbs") : nullptr;
    CHECK(count && count->text() == "4" && count->accessibleName() == "Paragraphs");
    stats->activateWindow();
    CHECK(until([&] { return stats->isActiveWindow(); }));
    window.activateManuscript(false);
    CHECK(until([&] { return ed->hasFocus(); }));
    ed->jumpTo(0);
    ed->insertLiteral("Cranolos//");
    CHECK(mode->text() == "Crumb mode" && count->accessibleName() == "Crumbs");
    ed->undo();
    CHECK(mode->text() == "Generic mode" && count->text() == "4");
    ed->jumpTo(0);
    ed->insertLiteral("Preface.\n");
    auto savedLine = [&] {
        auto bytes = readIfAvailable(ManuscriptPath::companion(path, ".bookmarks"));
        if (!bytes) return 0;
        auto json = QJsonDocument::fromJson(*bytes).object();
        auto rows = json.value("bookmarks").toArray();
        return rows.isEmpty() ? -1 : rows.first().toObject().value("line").toInt();
    };
    CHECK(until([&] { return published(window.editor()) && readIfAvailable(path) == "Preface.\n" + converted && savedLine() == 4; }));
    ed->undo();
    CHECK(until([&] { return published(window.editor()) && readIfAvailable(path) == converted && savedLine() == 3; }));
    stats->close();
    CHECK(window.close());
}

// Run with --statistics on a floating desktop. A new process reads the saved
// position after the last close so an in-memory copy cannot mask a failed save.
void statisticsPlacement(const QString &settingsPath, bool restart)
{
    const QString keyName = "layouts/v1/statisticsDialog/geometry";
    Preferences prefs(settingsPath);
    auto saved = [&] { return prefs.settings().value(keyName).toMap(); };
    MainWindow window(prefs);
    auto *editor = window.editor();
    editor->loadText("Clock");
    window.activateManuscript(false);
    CHECK(until([&] { return editor->hasFocus(); }));
    // A window manager may activate the editor or its dialog before
    // decorating and placing it. Measure the settled frame each time.
    auto settled = [](QWidget *widget) {
        QGuiApplication::sync();
        auto *handle = widget->windowHandle();
        auto frame = handle->frameGeometry();
        QElapsedTimer unchanged;
        unchanged.start();
        CHECK(until([&] {
            if (frame != handle->frameGeometry()) {
                frame = handle->frameGeometry();
                unchanged.restart();
            }
            return handle->isExposed() && handle->size() == widget->size() && unchanged.elapsed() >= 60;
        }));
    };
    settled(&window);
    const auto editorFrame = window.windowHandle()->frameGeometry();
    const auto summary = QStringLiteral("Paragraphs: 1\nTotal words: 1\nAverage words per paragraph: %1")
        .arg(QLocale().toString(1.0, 'f', 2));
    const bool positionsKnown = !QGuiApplication::platformName().startsWith("wayland");
    auto open = [&] {
        window.activateManuscript(false);
        CHECK(until([&] { return editor->hasFocus(); }));
        key(Qt::Key_I, Qt::ControlModifier | Qt::ShiftModifier);
        auto *dialog = window.findChild<QDialog *>("statisticsDialog");
        CHECK(dialog && until([&] { return dialog->isActiveWindow() && dialog->windowHandle()->isExposed(); }));
        settled(dialog);
        return dialog;
    };
    auto close = [&] {
        key(Qt::Key_Escape);
        QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        CHECK(!window.findChild<QDialog *>("statisticsDialog"));
    };
    auto report = [&](int cycle, const char *event, const QPoint &frame, const QSize &size, const QPoint &copy) {
        const auto position = saved().value("position").toPoint();
        std::printf("Statistics %d %s: frame (%d,%d), inside %dx%d, Copy (%d,%d), saved (%d,%d)\n",
                    cycle, event, frame.x(), frame.y(), size.width(), size.height(), copy.x(), copy.y(),
                    position.x(), position.y());
    };
    QPoint originalFrame, originalCopy;
    QSize originalSize;
    bool steady = true;
    for (int cycle = 1; cycle <= (restart ? 1 : 20); ++cycle) {
        const auto previous = saved();
        auto *dialog = open();
        auto *buttons = dialog->findChild<QDialogButtonBox *>();
        CHECK(buttons);
        QPushButton *copy = nullptr;
        for (auto *button : buttons->buttons())
            if (buttons->buttonRole(button) == QDialogButtonBox::ActionRole) copy = qobject_cast<QPushButton *>(button);
        CHECK(copy && copy->isVisible());
        const auto frame = dialog->windowHandle()->frameGeometry().topLeft();
        const auto size = dialog->size();
        const auto corner = copy->mapToGlobal(QPoint());
        report(cycle, restart ? "restarted" : "opened", frame, size, corner);
        if (cycle == 1) {
            originalFrame = frame;
            originalCopy = corner;
            originalSize = size;
        }
        CHECK(window.windowHandle()->frameGeometry() == editorFrame);
        CHECK(size == originalSize);
        if (positionsKnown) steady &= frame == originalFrame && corner == originalCopy;
        QApplication::clipboard()->clear();
        copy->click();
        CHECK(QApplication::clipboard()->text() == summary);
        close();
        report(cycle, "closed", frame, size, corner);
        if (restart || cycle > 1) {
            CHECK(previous.value("size").toSize() == size);
            if (positionsKnown) steady &= previous.value("position").toPoint() == frame && previous == saved();
        }
    }
    CHECK(steady);
    if (restart) return;

    QPointer<QDialog> moved = open();
    const auto screen = moved->screen()->availableGeometry();
    const auto requested = originalSize + QSize(50, 20);
    moved->resize(requested);
    moved->move(screen.topLeft() + QPoint(screen.width()/8, screen.height()/8));
    CHECK(until([&] {
        return moved->size() == requested && moved->windowHandle()->size() == requested &&
            (!positionsKnown || moved->windowHandle()->frameGeometry().topLeft() != originalFrame);
    }));
    settled(moved);
    const auto frame = moved->windowHandle()->frameGeometry().topLeft();
    const auto size = moved->size();
    moved->hide();
    CHECK(saved().value("size").toSize() == size);
    CHECK(!positionsKnown || saved().value("position").toPoint() == frame);
    CHECK(open() == moved && moved->size() == size);
    CHECK(!positionsKnown || moved->windowHandle()->frameGeometry().topLeft() == frame);
    close();
    prefs.settings().sync();
}

void testDialogs(const QTemporaryDir &tmp)
{
    const auto path = tmp.filePath("Stats.pretty.txt");
    QByteArray manuscript = "Birds//";
    for (int i = 1; i <= 1234; ++i)
        manuscript += "Crumb " + QByteArray::number(i) + ": : owl\n";
    write(path, manuscript);
    Preferences prefs(tmp.filePath("dialogs.ini"));
    prefs.settings().setValue("editor/backup", false);
    MainWindow window(prefs);
    window.setAttribute(Qt::WA_DeleteOnClose, false);
    CHECK(window.loadDocument(path));
    window.activateManuscript(false);
    CHECK(until([&] { return window.editor()->hasFocus(); }));
    const QLocale desktop;
    QLocale::setDefault(QLocale::c());
    key(Qt::Key_I, Qt::ControlModifier | Qt::ShiftModifier);
    auto *stats = window.findChild<QDialog *>("statisticsDialog");
    CHECK(stats && until([&] { return stats->isActiveWindow(); }));
    auto *crumbs = stats->findChild<QLabel *>("statisticsCrumbs");
    auto *words = stats->findChild<QLabel *>("statisticsWords");
    auto *average = stats->findChild<QLabel *>("statisticsAverage");
    CHECK(crumbs->text() == "1,234" && words->text() == "4,937" && average->text() == "4.00");
    CHECK(crumbs->alignment().testFlag(Qt::AlignRight));
    CHECK(crumbs->geometry().right() == words->geometry().right() &&
          words->geometry().right() == average->geometry().right());
    CHECK(stats->layout()->contentsMargins().left() >= 20);
    key(Qt::Key_C, Qt::ControlModifier);
    CHECK(QApplication::clipboard()->text().contains("Total words: 4,937"));
    key(Qt::Key_Escape);
    QLocale::setDefault(QLocale("es_ES"));
    {
        StatisticsDialog spanish(window.editor()->model(), &window);
        CHECK(spanish.findChild<QLabel *>("statisticsCrumbs")->text() == "1.234");
        CHECK(spanish.findChild<QLabel *>("statisticsAverage")->text() == "4,00");
    }
    QLocale::setDefault(desktop);
    window.activateManuscript(false);
    CHECK(until([&] { return window.editor()->hasFocus(); }));
    key(Qt::Key_F10);
    auto *menu = qobject_cast<QMenu *>(QApplication::activePopupWidget());
    CHECK(menu);
    menu->hide();
    for (auto *action : window.findChildren<QAction *>())
        if (action->menuRole() == QAction::AboutRole) action->trigger();
    auto *about = window.findChild<QDialog *>("aboutDialog");
    CHECK(about && until([&] { return about->isActiveWindow(); }) && !about->isModal());
    QStringList labels;
    for (auto *label : about->findChildren<QLabel *>()) labels.append(label->text());
    CHECK(labels.contains(QString("Pretty Writer™ %1").arg(PrettyWriter::version)));
    CHECK(labels.join(u' ').contains("Created and directed by <b>Alfredo Llaquet-Alsina</b>. Implemented by <b>ChatGPT</b>."));
    CHECK(labels.join(u' ').contains(qVersion()));
    auto *productNotices = about->findChild<QPlainTextEdit *>("aboutProductNotices");
    QFile noticeSource(":/license/Product-Notices.txt");
    CHECK(noticeSource.open(QIODevice::ReadOnly));
    CHECK(productNotices && productNotices->isReadOnly() &&
          productNotices->toPlainText() == QString::fromUtf8(noticeSource.readAll()));
    auto *link = about->findChild<QLabel *>("repositoryLink");
    CHECK(link && link->hasFocus() && link->text().contains(PrettyWriter::repository));
    // Capture activation without opening the runner's browser.
    QObject::disconnect(link, &QLabel::linkActivated, about, nullptr);
    QString opened;
    QObject::connect(link, &QLabel::linkActivated, about, [&](const QString &url) { opened = url; });
    key(Qt::Key_Return);
    CHECK(opened == PrettyWriter::repository);
    key(Qt::Key_L, Qt::AltModifier);
    CHECK(until([&] { return about->findChild<QDialog *>("licenseDialog"); }));
    auto *license = about->findChild<QDialog *>("licenseDialog");
    CHECK(until([&] { return license->isActiveWindow(); }) && !license->isModal());
    auto *terms = license->findChild<QPlainTextEdit *>();
    QFile original(":/license/LICENSE");
    CHECK(original.open(QIODevice::ReadOnly | QIODevice::Text));
    CHECK(terms && terms->isReadOnly() && terms->toPlainText() == QString::fromUtf8(original.readAll()));
    CHECK(terms->toPlainText().contains("WITHOUT WARRANTY"));
    key(Qt::Key_Escape);
    CHECK(until([&] { return about->isActiveWindow(); }));
    key(Qt::Key_Escape);
    CHECK(window.isVisible() && window.close());
}

void testMenuAccess(const QTemporaryDir &tmp)
{
    Preferences prefs(tmp.filePath("menus.ini"));
    MainWindow window(prefs);
    window.setAttribute(Qt::WA_DeleteOnClose, false);
    window.resize(950, 600);
    window.activateManuscript(false);
    auto *toolbar = window.findChild<QToolBar *>("manuscriptToolbar");
    CHECK(toolbar);
    auto *bar = window.findChild<QMenuBar *>("manuscriptMenuBar");
    CHECK(bar);
    QStringList menus;
    for (auto *entry : bar->actions()) menus << entry->text().remove('&');
    CHECK(menus == QStringList({"File", "Edit", "Insert", "Table", "View", "Format", "Navigate", "Tools", "Window", "Settings", "Help"}));
    auto *fileMenu = bar->actions().front()->menu();
    CHECK(fileMenu && fileMenu->title().contains("File"));
    const auto path = tmp.filePath("menu-manuscript.pretty.txt");
    write(path, "Book//Crumb 1: Bird: Wings.");
    CHECK(window.loadDocument(path));
    auto dismissMenu = [](QMenu *menu) {
        QKeyEvent escape(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
        QApplication::sendEvent(menu, &escape);
        CHECK(until([&] { return !menu->isVisible(); }));
    };
    for (const char *name : {"charactersMenu", "recurringMenu"}) {
        auto *button = window.findChild<QToolButton *>(name);
        CHECK(button && button->menu() && !button->accessibleName().isEmpty());
        // The offscreen plugin can deliver focus-restoration events after a
        // popup has hidden. Establish the editing window before tabbing again.
        window.activateManuscript(false);
        CHECK(until([&] { return window.editor()->hasFocus() && button->isVisible(); }));
        {
            const bool recurring = button->objectName() == "recurringMenu";
            auto *field = window.findChild<QLineEdit *>(recurring ? "recurringSearch" : "charactersSearch");
            key(recurring ? Qt::Key_2 : Qt::Key_1, Qt::ControlModifier | Qt::ShiftModifier);
            CHECK(field && until([&] { return field->hasFocus(); }));
            key(Qt::Key_Backtab, Qt::ShiftModifier);
        }
        if (!until([&] { return button->hasFocus(); })) {
            std::fprintf(stderr, "%s did not receive keyboard focus (policy %d, current widget %s).\n",
                         name, int(button->focusPolicy()), QApplication::focusWidget() ?
                         qPrintable(QApplication::focusWidget()->objectName()) : "none");
            CHECK(false);
        }
        key(Qt::Key_Space);
        CHECK(until([&] { return button->menu()->isVisible() && button->menu()->activeAction(); }));
        dismissMenu(button->menu());
    }

    window.resize(190, 420);
    window.activateManuscript(false);
    CHECK(until([&] { return window.editor()->hasFocus(); }));
    key(Qt::Key_F10);
    CHECK(until([&] { return fileMenu->isVisible(); }));
    dismissMenu(fileMenu);
    CHECK(window.close());
}
}

int main(int argc, char **argv)
{
    if (argc == 3 && QByteArray(argv[1]) == "--hold-manuscript-lock") {
        QCoreApplication process(argc, argv);
        QLockFile lock(process.arguments().at(2) + ".companions-write.lock");
        if (!lock.tryLock(0)) return 1;
        std::puts("locked");
        std::fflush(stdout);
        std::getchar();
        return 0;
    }
    QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
#ifdef Q_OS_MACOS
    QApplication::setAttribute(Qt::AA_MacDontSwapCtrlAndMeta);
#endif
    QTemporaryDir tmp;
    CHECK(tmp.isValid());
    qputenv("XDG_DATA_HOME", QFile::encodeName(tmp.filePath("application-data")));
    QApplication app(argc, argv);
    QApplication::setQuitOnLastWindowClosed(false);
    if (argc == 3 && QByteArray(argv[1]) == "--statistics-restart") {
        statisticsPlacement(app.arguments().at(2), true);
        return 0;
    }
    if (argc == 2 && QByteArray(argv[1]) == "--statistics") {
        const auto path = tmp.filePath("statistics.ini");
        statisticsPlacement(path, false);
        std::fflush(stdout);
        QProcess child;
        child.setProcessChannelMode(QProcess::ForwardedChannels);
        child.start(app.applicationFilePath(), {"--statistics-restart", path});
        CHECK(child.waitForFinished() && child.exitStatus() == QProcess::NormalExit && child.exitCode() == 0);
        return 0;
    }
    testTypedSaveNames(tmp);
    testExportDialog(tmp);
    testOpenDialogFocus(tmp);
    testSaveWarnings(tmp);
    testModePanelAndCounts(tmp);
    testWindow(tmp);
    testManuscriptTabs(tmp);
    testManuscriptPaths(tmp);
    testRecoveredTabCompanions(tmp);
    testTabsSurviveFailedSave(tmp);
    testDuplicateHistory(tmp);
    testMentionCommands(tmp);
    testGenreSpelling(tmp);
    testWordCommandsAndStatus(tmp);
    testManuscriptLinks(tmp);
    testWritingTools(tmp);
    testGroupedLiveEdits(tmp);
    testLiveSaveWhileEditingPrettyText(tmp);
    testKeyboardLayouts(tmp);
    testGenericWindow(tmp);
    testDialogs(tmp);
    testMenuAccess(tmp);
    std::puts("Main window keyboard, reference jump, duplicate history and close choices passed.");
}
