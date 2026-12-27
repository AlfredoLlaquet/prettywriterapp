#include <QElapsedTimer>
#include <QThread>
#include <QImage>
#include "qt/cloudprovider.h"

#include "qt/cloudstorage.h"
#include "qt/preferences.h"
#include <QApplication>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QProgressDialog>
#include <QPushButton>
#include <QTimer>
#include <QTreeWidget>
#include <QDir>
#include <QFile>
#include <QStandardPaths>
#include <QToolButton>
#include <QFileInfo>
#include <QJsonDocument>
#include <QTemporaryDir>
#include <cstdio>
#include <cstdlib>

namespace {
void require(bool passed, const char *expression, int line)
{
    if (!passed) {
        std::fprintf(stderr, "cloudprovider:%d: %s\n", line, expression);
        std::exit(1);
    }
}
#define CHECK(expression) require(bool(expression), #expression, __LINE__)

#if defined(Q_OS_UNIX) && !defined(Q_OS_MACOS) && !defined(Q_OS_OPENBSD)
void writeFile(const QString &path, const QByteArray &bytes, bool executable = false)
{
    QFile file(path);
    CHECK(file.open(QIODevice::WriteOnly));
    CHECK(file.write(bytes) == bytes.size());
    if (executable) CHECK(file.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner));
}

// These commands run from an empty temporary data directory. They never use
// a signed-in account. Their replies follow Proton's documented JSON format.
const char proton[] = R"script(#!/bin/sh
set -eu
case "$*" in
    "filesystem info /my-files --json")
        echo '{"uid":"root","keyAuthor":{"ok":true,"value":"writer@example.org"}}' ;;
    "filesystem list /my-files --json")
        if [ -e "$XDG_DATA_HOME/folder" ]; then
            echo '[{"uid":"dir","name":{"ok":true,"value":"My drafts"},"type":"folder"}]'
        else
            echo '[]'
        fi ;;
    "filesystem create-folder /my-files My drafts --json")
        [ "$4" = "My drafts" ]
        : > "$XDG_DATA_HOME/folder"
        echo '{"uid":"dir"}' ;;
    "filesystem list /my-files/dir --json")
        case "${SAMPLE_MODE:-}" in
            broken) echo '{' ;;
            empty) echo '[]' ;;
            folders) echo '[{"uid":"other","name":{"ok":true,"value":"Folder.pretty.txt"},"type":"folder"},{"uid":"file","name":{"ok":true,"value":"Two words.pretty.txt"},"type":"file","activeRevision":{"uid":"r1","claimedSize":3,"claimedModificationTime":"2026-10-14T16:07:00.000Z","claimedDigests":{"sha1":"example"}}}]' ;;
            companion) echo '[{"uid":"names","name":{"ok":true,"value":"Two words.pretty.characters.txt"},"type":"file","activeRevision":{"uid":"r2","claimedSize":10}}]' ;;
            *) echo '[{"uid":"file","name":{"ok":true,"value":"Two words.pretty.txt"},"type":"file","activeRevision":{"uid":"r1","claimedSize":3,"claimedModificationTime":"2026-10-14T16:07:00.000Z","claimedDigests":{"sha1":"example"}}}]' ;;
        esac ;;
    "filesystem download /my-files/file "*)
        [ "$5" = "--json" ]
        printf abc > "$4/Two words.pretty.txt"
        echo '{"transferredItems":1,"failedItems":0}' ;;
    "filesystem upload --skip-thumbnails "*)
        if [ "$4" = "--file-conflict-strategy" ]; then
            [ "$5" = "create-new-revision" ]
            shift 2
        else
            [ "${SAMPLE_MODE:-}" = empty ]
        fi
        [ -f "$4" ] && [ "${4##*/}" = "Two words.pretty.txt" ] || exit 1
        [ "$5" = "/my-files/dir" ] && [ "$6" = "--json" ] || exit 1
        echo '{"transferredItems":1,"failedItems":0}' ;;
    "filesystem copy --name Two words.pretty.txt.dated.bak /my-files/file /my-files/dir --json")
        [ "$4" = "Two words.pretty.txt.dated.bak" ]
        if [ "${SAMPLE_MODE:-}" = failure ]; then
            echo '[{"uid":"file","ok":false}]'
        else
            echo '[{"uid":"file","newUid":"backup","ok":true}]'
        fi ;;
    "filesystem trash /my-files/file --json")
        if [ "${SAMPLE_MODE:-}" = failure ]; then
            echo '[{"uid":"file","ok":false}]'
        else
            echo '[{"uid":"file","ok":true}]'
        fi ;;
    *) exit 1 ;;
esac
)script";

void checkDialogs(const QTemporaryDir &directory)
{
    using namespace Cloud;
    QWidget parent;
    Preferences prefs(directory.filePath("writer.ini"));
    CHECK(chooseDestination(prefs, &parent, "Open from where?", false) == Destination::Local);
    auto &config = prefs.settings();
    config.setValue("cloud/provider", "Proton Drive");
    config.setValue("cloud/identity", "root");
    config.setValue("cloud/folder", "My drafts");
    config.setValue("cloud/connected", true);

    // Advance only after a real dialog has opened. Drive commands run on
    // the same worker as in the editor and can finish between timer ticks.
    QTimer watchdog;
    watchdog.setSingleShot(true);
    QObject::connect(&watchdog, &QTimer::timeout, [] { qFatal("A cloud dialog did not finish."); });
    watchdog.start(60000);
    QTimer answer;
    QStringList steps;
    QObject::connect(&answer, &QTimer::timeout, [&] {
        auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
        if (!dialog || qobject_cast<QProgressDialog *>(dialog)) return;
        CHECK(!steps.isEmpty());
        const auto step = steps.takeFirst();
        if (auto *box = qobject_cast<QMessageBox *>(dialog)) {
            if (box->objectName() == "cloudDestination") {
                CHECK(box->defaultButton() && box->defaultButton()->text() == step);
                box->defaultButton()->click();
            } else if (box->objectName() == "cloudReplace") {
                CHECK(box->defaultButton() && box->defaultButton()->text() == "Choose Another Name…");
                CHECK(box->informativeText().contains("companion files"));
                if (qgetenv("SAMPLE_MODE") == "companion") CHECK(box->text().contains("Two words.pretty.characters.txt"));
                for (auto *button : box->buttons())
                    if (button->text().remove('&') == step) { button->click(); return; }
                qFatal("No such replacement choice.");
            } else {
                CHECK(step == "Offline");
                box->accept();
            }
            return;
        }
        if (dialog->objectName() == "cloudOpen") {
            CHECK(step == "Open");
            auto *list = dialog->findChild<QTreeWidget *>("cloudManuscripts");
            auto *query = dialog->findChild<QLineEdit *>("cloudSearch");
            auto *buttons = dialog->findChild<QDialogButtonBox *>();
            CHECK(list && query && buttons && list->topLevelItemCount() == 1);
            query->setText("absent");
            CHECK(!buttons->button(QDialogButtonBox::Open)->isEnabled());
            query->setText("WORDS");
            CHECK(list->currentItem() && list->currentItem()->text(0).startsWith("Two words.pretty.txt"));
            buttons->button(QDialogButtonBox::Open)->click();
            return;
        }
        auto *name = dialog->findChild<QLineEdit *>("cloudFileName");
        auto *notice = dialog->findChild<QLabel *>("cloudNameNotice");
        CHECK(name && notice);
        if (step == "Blocked") {
            CHECK(notice->isVisible() && !notice->text().isEmpty());
            dialog->reject();
        } else {
            if (auto *format = dialog->findChild<QComboBox *>("cloudFormat")) format->setCurrentIndex(1);
            name->setText(step);
            dialog->accept();
        }
    });
    answer.start(10);

    steps << "This computer" << "Proton Drive";
    CHECK(chooseDestination(prefs, &parent, "Open from where?", false) == Destination::Local);
    CHECK(chooseDestination(prefs, &parent, "Save where?", true) == Destination::Drive);
    steps << "Two words" << "Cancel";
    CHECK(chooseOutput(prefs, &parent, {}, {}).isEmpty());
    steps << "Two words" << "Choose Another Name…" << "Next draft";
    const auto renamed = chooseOutput(prefs, &parent, {}, {});
    CHECK(renamed.endsWith("/Next draft.pretty.txt"));
    steps << "Two words" << "Replace";
    const auto replacement = chooseOutput(prefs, &parent, {}, {});
    CHECK(readRecord(replacement).value("versions").toObject().contains("Two words.pretty.txt"));
    qputenv("SAMPLE_MODE", "companion");
    steps << "Two words" << "Replace";
    const auto orphan = chooseOutput(prefs, &parent, {}, {});
    CHECK(readRecord(orphan).value("versions").toObject().contains("Two words.pretty.characters.txt"));
    qunsetenv("SAMPLE_MODE");
    int type = 0;
    const auto identity = [](int, const QString &name, QString *) { return name; };
    for (const char *name : {"../escape", "Two words.pretty.txt", "Example.pretty.bookmarks.json", "Pretty Writer Settings.json"}) {
        steps << name << "Blocked";
        CHECK(chooseOutput(prefs, &parent, {}, {}, {"Word", "Text"}, &type, identity).isEmpty());
    }
    steps << "File.txt";
    const auto exported = chooseOutput(prefs, &parent, {}, {}, {"Word", "Text"}, &type, identity);
    CHECK(type == 1 && exported.endsWith("/File.txt") && !readRecord(exported).value("manuscript").toBool());
    qputenv("SAMPLE_MODE", "folders");
    steps << "Folder" << "Blocked";
    CHECK(chooseOutput(prefs, &parent, {}, {}).isEmpty());
    steps << "Open";
    const auto opened = chooseManuscript(prefs, &parent, {});
    CHECK(!opened.isEmpty() && !QFileInfo::exists(opened));
    bool completed = false;
    downloadManuscript(prefs, opened, [&](bool ok, const QString &error) {
        CHECK(ok && error.isEmpty());
        completed = true;
    });
    while (!completed) { QApplication::processEvents(); QThread::msleep(5); }
    rememberCopy(prefs, opened);
    qunsetenv("SAMPLE_MODE");
    CHECK(opened.endsWith("/Two words.pretty.txt") && QFileInfo(opened).size() == 3);
    const auto alreadyOpen = [opened](const QString &path) { return path == opened; };
    steps << "Two words" << "Blocked";
    CHECK(chooseOutput(prefs, &parent, {}, alreadyOpen).isEmpty());
    writeFile(Cloud::directory(opened) + "/.pw-pending", "pending");
    steps << "Two words" << "Blocked";
    CHECK(chooseOutput(prefs, &parent, {}, {}).isEmpty());
    steps << "Open";
    auto live = chooseManuscript(prefs, &parent, alreadyOpen);
    CHECK(!live.isEmpty() && live != opened && !QFileInfo::exists(live));
    release(prefs, live);
    finish(prefs);
    CHECK(!QFileInfo::exists(Cloud::directory(live)));
    CHECK(QFile::remove(Cloud::directory(opened) + "/.pw-pending"));
    qputenv("SAMPLE_MODE", "broken");
    steps << "Offline" << "Open";
    CHECK(chooseManuscript(prefs, &parent, alreadyOpen) == opened);
    qunsetenv("SAMPLE_MODE");
    CHECK(steps.isEmpty());
}

#include "cloudqueue.h"

void checkTransfers()
{
    QTemporaryDir directory;
    CHECK(directory.isValid());
    qputenv("XDG_DATA_HOME", directory.path().toUtf8());
    qputenv("XDG_CONFIG_HOME", directory.path().toUtf8());
    qputenv("XDG_CACHE_HOME", directory.path().toUtf8());
    qputenv("HOME", directory.path().toUtf8());
    qputenv("PATH", directory.path().toUtf8());
    qunsetenv("SAMPLE_MODE");
    CHECK(QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) == directory.path());
    Preferences firstRun(directory.filePath("initial.ini"));
    Cloud::start(firstRun);
    CHECK(QFileInfo(directory.filePath("prettywriter/tools")).isDir());
    writeFile(directory.filePath("prettywriter/tools/preserve"), "Existing tool");
    Cloud::start(firstRun);
    CHECK(QFileInfo(directory.filePath("prettywriter/tools/preserve")).size() == 13);
    writeFile(directory.filePath("prettywriter/tools/proton-drive"), proton, true);
    writeFile(directory.filePath("prettywriter/tools/rclone"), "#!/bin/sh\necho 'Sign-in declined' >&2\nexit 1\n", true);

    Cloud::Account account{"Proton Drive", "My drafts", {}, {}, {}};
    Cloud::Provider provider(account);
    bool exists = false;
    CHECK(provider.connectDrive(false, exists));
    CHECK(!exists);
    CHECK(provider.account().email == "writer@example.org");
    CHECK(provider.account().identity == "root");
    CHECK(provider.createFolder());
    CHECK(provider.connectDrive(false, exists) && exists);
    QList<Cloud::Entry> entries;
    CHECK(provider.list(entries));
    CHECK(entries.size() == 1);
    const auto file = entries.first();
    CHECK(file.name == "Two words.pretty.txt");
    CHECK(file.modified.isValid() && file.size == 3 && !file.revision.isEmpty());
    const auto local = directory.filePath("different-name");
    CHECK(provider.download(file.name, local));
    QFile saved(local);
    CHECK(saved.open(QIODevice::ReadOnly));
    CHECK(saved.readAll() == "abc");
    saved.close();
    CHECK(!provider.download("../name", local));
    CHECK(!provider.upload(file.name, local, {}));
    CHECK(!provider.upload(file.name, local, "changed"));
    CHECK(provider.upload(file.name, local, file.revision));
    using Result = Cloud::Provider::CopyResult;
    const auto backup = file.name + ".dated.bak";
    CHECK(provider.copyBackup(file.name, "old revision", backup) == Result::Changed);
    CHECK(provider.copyBackup(file.name, file.revision, backup) == Result::Copied);
    CHECK(!provider.trash(file.name, {}));
    CHECK(!provider.trash(file.name, "changed"));
    qputenv("SAMPLE_MODE", "failure");
    CHECK(provider.copyBackup(file.name, file.revision, backup) == Result::Failed);
    CHECK(!provider.trash(file.name, file.revision));
    qunsetenv("SAMPLE_MODE");
    CHECK(provider.trash(file.name, file.revision));
    qputenv("SAMPLE_MODE", "empty");
    CHECK(provider.upload(file.name, local, {}));
    qputenv("SAMPLE_MODE", "broken");
    CHECK(!provider.list(entries) && entries.isEmpty());
    account.identity = "wrong account";
    CHECK(!Cloud::Provider(account).connectDrive(false, exists));
    account.identity.clear();
    account.provider = "Google Drive";
    CHECK(!Cloud::Provider(account).connectDrive(true, exists));
    CHECK(!QFile::exists(directory.filePath("prettywriter/google-session/account.conf")));
    qunsetenv("SAMPLE_MODE");
    writeFile(directory.filePath("prettywriter/tools/google-client.json"), "{}");
    Cloud::Provider bad(account);
    CHECK(!bad.connectDrive(true, exists));
    CHECK(bad.error().contains("google-client.json"));
    writeFile(directory.filePath("prettywriter/tools/google-client.json"),
        R"({"installed":{"client_id":"123456-test.apps.googleusercontent.com","client_secret":"fake"}})");
    Cloud::Provider offline(account);
    CHECK(!offline.connectDrive(false, exists));
    CHECK(offline.error().contains("Sign in"));
    offline.setCancellationCheck([] { return true; });
    CHECK(!offline.connectDrive(true, exists));
    CHECK(offline.error().contains("canceled"));
    checkDialogs(directory);
    checkQueue(directory);
}
#endif
}

int main(int argc, char **argv)
{
    QApplication application(argc, argv);
    application.setQuitOnLastWindowClosed(false);
    bool exists = false;
    Cloud::Account proposed{"Proton Drive", "../other", {}, {}, {}};
    CHECK(!Cloud::Provider(proposed).connectDrive(false, exists));
    proposed.folder = "Pretty Writer";
#ifdef Q_OS_OPENBSD
    CHECK(!Cloud::Provider(proposed).connectDrive(true, exists));
#endif
    proposed.provider = "Unknown";
    CHECK(!Cloud::Provider(proposed).connectDrive(false, exists));
#if defined(Q_OS_UNIX) && !defined(Q_OS_MACOS) && !defined(Q_OS_OPENBSD)
    checkTransfers();
#endif
    return 0;
}
