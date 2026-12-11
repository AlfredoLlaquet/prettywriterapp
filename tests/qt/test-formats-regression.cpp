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
#include <QTemporaryDir>
#include <QThread>
#include <QTimer>
#include <cstdio>

int main(int argc, char **argv)
{
    QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
    QApplication app(argc, argv);
    const auto args = app.arguments();
    if (args.size() != 6 && args.size() != 8) return 2;
    const bool titles = args.size() == 8;
    const bool exporting = args[1] == "export";
    const QString baseline = args[2], filter = args[3], selected = args[4], observation = args[5];
    QTemporaryDir directory;
    Preferences preferences(directory.filePath("writer.ini"));
    preferences.settings().setValue("editor/live-save", false);
    if (titles) {
        auto &settings = preferences.settings();
        settings.setValue("editor/font-family", "DejaVu Sans");
        settings.setValue("editor/use-title-font", true);
        settings.setValue("editor/title-font-family", "DejaVu Serif");
        settings.setValue("editor/image-spacing-percent", args[7].toInt());
    }
    MainWindow window(preferences);
    if (!window.openDocumentInTab(baseline)) return 3;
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
    QAction *command = nullptr;
    for (auto *menu : window.findChildren<QMenu *>())
        if (menu->title().remove('&') == "File")
            for (auto *item : menu->actions())
                if (item->text().section('\t',0,0).remove('&') == (exporting ? "Export…" : "Import…")) command=item;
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
            files->setDirectory(QFileInfo(selected).absolutePath());
            files->findChild<QLineEdit *>("fileNameEdit")->setText(QFileInfo(selected).fileName());
            choseFile = true;
            static_cast<QDialog *>(files)->accept();
        } else if (dialog->findChild<QComboBox *>() || dialog->findChild<QPlainTextEdit *>("textPreview")) {
            dialog->accept();
        }
    });
    answer.start();
    command->trigger();
    if (!choseFile) return 5;
    QElapsedTimer clock;
    clock.start();
    while (!exporting && window.tabCount() < 2 && clock.elapsed() < 4000) {
        QApplication::processEvents(QEventLoop::AllEvents, 15);
        QThread::msleep(2);
    }
    QFile out(observation);
    if (!out.open(QIODevice::WriteOnly)) return 6;
    if (exporting && !QFileInfo::exists(selected)) return 7;
    const auto bytes=window.editor()->manuscriptText().toUtf8();
    return out.write(bytes)==bytes.size() ? 0 : 8;
}
