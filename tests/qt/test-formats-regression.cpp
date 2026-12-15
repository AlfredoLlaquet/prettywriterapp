#include "mainwindow.h"
#include "manuscripteditor.h"
#include "preferences.h"
#include <QApplication>
#include <QDialog>
#include <QComboBox>
#include <QFileInfo>
#include <QElapsedTimer>
#include <QFile>
#include <QFileDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QSpinBox>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QThread>
#include <QTimer>
#include <cstdio>

static QAction *fileCommand(MainWindow &window, const QString &name)
{
    for (auto *menu : window.findChildren<QMenu *>())
        if (menu->title().remove('&') == "File")
            for (auto *item : menu->actions())
                if (item->text().section('\t', 0, 0).remove('&') == name) return item;
    return nullptr;
}

static void chooseName(QFileDialog *files, const QString &path)
{
    files->setDirectory(QFileInfo(path).absolutePath());
    auto *field = files->findChild<QLineEdit *>("fileNameEdit");
    field->setFocus();
    field->setText(QFileInfo(path).fileName());
    static_cast<QDialog *>(files)->accept();
}

static bool saveImportedManuscript(MainWindow &window, const QString &name)
{
    auto *saveAs = fileCommand(window, "Save As…");
    if (!saveAs || !window.path().isEmpty()) return false;
    saveAs->trigger();
    auto *picker = window.editor()->findChild<QFileDialog *>();
    if (!picker) return false;
    chooseName(picker, name);
    QElapsedTimer clock;
    clock.start();
    while (window.path().isEmpty() && clock.elapsed() < 5000) {
        QApplication::processEvents(QEventLoop::AllEvents, 15);
        QThread::msleep(2);
    }
    return window.path() == name + ".pretty.txt";
}

int main(int argc, char **argv)
{
    QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
    QApplication app(argc, argv);
    const auto args = app.arguments();
    if (args.size() < 6 || args.size() > 8) return 2;
    const bool titles = args.size() == 8;
    const bool untitled = args[1] == "export-untitled";
    const bool saveImport = args[1] == "import-save";
    const bool useSettings = args[1] == "export-settings";
    const bool setWidth = args[1] == "export-columns";
    if ((untitled || saveImport || useSettings || setWidth) != (args.size() == 7)) return 2;
    const bool notices = args[1] == "export-notices";
    const bool exporting = args[1] == "export" || untitled || useSettings || setWidth || notices;
    const QString baseline = args[2], filter = args[3], selected = args[4], observation = args[5];
    QTemporaryDir directory;
    if (useSettings && !QFile::copy(args[6], directory.filePath("writer.ini"))) return 13;
    Preferences preferences(directory.filePath("writer.ini"));
    preferences.settings().setValue("editor/live-save", false);
    // Each run opens a disposable source. Other tests check startup backups.
    preferences.settings().setValue("editor/backup", false);
    if (titles) {
        auto &settings = preferences.settings();
        settings.setValue("editor/font-family", "DejaVu Sans");
        settings.setValue("editor/use-title-font", true);
        settings.setValue("editor/title-font-family", "DejaVu Serif");
        settings.setValue("editor/image-spacing-percent", args[7].toInt());
    }
    MainWindow window(preferences);
    if (untitled) {
        QFile source(baseline);
        if (!source.open(QIODevice::ReadOnly)) return 3;
        // Make a real edit in an untitled tab. Pasting the whole fixture in
        // Writing View would quote the Pretty Text markers as literal text.
        const auto text = QString::fromUtf8(source.readAll());
        window.editor()->loadText(text.mid(1));
        window.editor()->jumpTo(0);
        window.editor()->insertLiteral(text.left(1));
    } else if (!window.openDocumentInTab(baseline)) return 3;
    window.show();
    window.activateWindow();
    app.processEvents();
    if (titles && args[6]=="pretty-text") {
        auto *view = window.findChild<QAction *>("prettyTextView");
        if (!view || !view->isEnabled()) return 9;
        view->trigger();
        app.processEvents();
        if (!window.editor()->showManuscriptMarkup()) return 10;
    }
    QAction *command = fileCommand(window, exporting ? "Export…" : "Import…");
    if (!command || !command->isEnabled()) return 4;
    QTimer answer;
    answer.setInterval(10);
    bool choseFile = false;
    QObject::connect(&answer,&QTimer::timeout,[&] {
        auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
        if (!dialog) return;
        if (auto *files = qobject_cast<QFileDialog *>(dialog)) {
            if (choseFile || !files->nameFilters().contains(filter)) qFatal("Unexpected file chooser");
            files->selectNameFilter(filter);
            choseFile = true;
            chooseName(files, selected);
        } else if (dialog->findChild<QComboBox *>() || dialog->findChild<QPlainTextEdit *>("textPreview")) {
            if (setWidth) {
                auto *columns = dialog->findChild<QSpinBox *>();
                if (!columns || !columns->isVisible()) qFatal("The Columns field is missing");
                columns->setValue(args[6].toInt());
                if (columns->value() != args[6].toInt()) qFatal("The dialog rejected the column count");
            }
            dialog->accept();
        }
    });
    answer.start();
    command->trigger();
    answer.stop();
    if (!choseFile) return 5;
    if (notices) {
        if (auto *notice = window.findChild<QLabel *>("notice"); notice && notice->isVisible())
            std::puts(notice->text().toUtf8().constData());
        for (auto *box : window.findChildren<QMessageBox *>()) {
            if (!box->isVisible()) continue;
            if (box->isModal()) return 14;
            std::puts(box->detailedText().toUtf8().constData());
        }
    }
    QElapsedTimer clock;
    clock.start();
    while (!exporting && window.tabCount() < 2 && clock.elapsed() < 4000) {
        QApplication::processEvents(QEventLoop::AllEvents, 15);
        QThread::msleep(2);
    }
    if (untitled) {
        auto *tabs = window.findChild<QTabWidget *>("manuscript");
        if (!window.path().isEmpty() || !tabs || !tabs->tabText(tabs->currentIndex()).startsWith("• Untitled"))
            return 11;
    }
    if (saveImport && (window.tabCount() != 2 || !saveImportedManuscript(window, args[6]))) return 12;
    QFile out(observation);
    if (!out.open(QIODevice::WriteOnly)) return 6;
    if (exporting && !QFileInfo::exists(untitled ? args[6] : selected)) return 7;
    const auto bytes=window.editor()->manuscriptText().toUtf8();
    return out.write(bytes)==bytes.size() ? 0 : 8;
}
