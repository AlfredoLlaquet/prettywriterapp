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
#include <QJsonArray>
#include "qt/mainwindow.h"
#include "qt/cloudpreferences.h"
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
    "filesystem info /my-files/dir --json")
        echo '{"uid":"dir","parentUid":"root","name":{"ok":true,"value":"My drafts"},"type":"folder"}' ;;
    "filesystem info /my-files/dir/Two words.pretty.txt --json")
        echo '{"uid":"new","parentUid":"dir","name":{"ok":true,"value":"Two words.pretty.txt"},"type":"file","activeRevision":{"uid":"r3","claimedSize":3}}' ;;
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
    CHECK(!opened.isEmpty() && QFileInfo::exists(opened));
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
    CHECK(live == opened && QFileInfo::exists(live));
    CHECK(QFile::remove(Cloud::directory(opened) + "/.pw-pending"));
    qputenv("SAMPLE_MODE", "broken");
    steps << "Offline" << "Open";
    CHECK(chooseManuscript(prefs, &parent, alreadyOpen) == opened);
    qunsetenv("SAMPLE_MODE");
    CHECK(steps.isEmpty());
    release(prefs, opened);
    finish(prefs);
    CHECK(!QFileInfo::exists(Cloud::directory(opened)));
}

#include "cloudqueue.h"

// Model Google's fixed responses at the request boundary. No browser, client
// secret, sign-in or network access is needed for these tests.
class GoogleDrive final : public Cloud::Provider {
public:
    explicit GoogleDrive(const QString &settings)
        : Provider({"Google Drive", "My drafts", "writer", {}, {}}, settings) {}
    QStringList requests;
    bool moved = false;
private:
    bool googleRequest(const QByteArray &method, const QString &path, QByteArray &result,
                       const QByteArray &body, const QByteArray &) override
    {
        requests << method + ' ' + path;
        const QByteArray folder = R"({"id":"folder","name":"My drafts","mimeType":"application/vnd.google-apps.folder","parents":["home"],"trashed":false})";
        QByteArray file = R"({"id":"novel","name":"Example.pretty.txt","mimeType":"text/plain","version":"1","size":"3","parents":["folder"],"trashed":false})";
        if (path.startsWith("about?")) result = R"({"user":{"permissionId":"writer"}})";
        else if (path == "files/root?fields=id") result = R"({"id":"home"})";
        else if (path.startsWith("files/folder?")) result = folder;
        else if (path == "files/novel?alt=media") result = "abc";
        else if (path.startsWith("files/novel?")) result = moved ? file.replace("folder", "away") : file;
        else if (path.startsWith("files?")) {
            const auto query = QUrl::fromPercentEncoding(path.toUtf8());
            if (query.contains("'root' in parents")) result = "{\"files\":[" + folder + "]}";
            else {
                CHECK(query.contains("'folder' in parents") && query.contains("name = 'Example.pretty.txt'"));
                result = "{\"files\":[" + file + "]}";
            }
        } else if (path == "upload/files/novel?uploadType=media&fields=id,version") {
            CHECK(method == "PATCH" && body == "revised");
            result = R"({"id":"novel","version":"2"})";
        } else return false;
        return true;
    }
};

void checkGoogle(const QTemporaryDir &folder)
{
    using namespace Cloud;
    const auto config = folder.filePath("google.ini");
    const auto name = QStringLiteral("Example.pretty.txt");
    const auto path = folder.filePath(name);
    const auto session = folder.filePath("prettywriter/google-session/desktop.json");
    writeFile(session, R"({"client_id":"123456-test.apps.googleusercontent.com","access_token":"sample","refresh_token":"sample","expires":4102444800})");
    GoogleDrive drive(config);
    bool exists = false;
    CHECK(drive.connectDrive(false, exists) && exists);
    QList<Entry> files;
    CHECK(drive.lookup(members(name, true), files) && files.size() == 1);
    CHECK(drive.requests.filter("files?").size() == 2);
    CHECK(drive.requests.last().contains(".characters.txt"));
    drive.requests.clear();
    CHECK(drive.download(name, path));
    CHECK(drive.requests == QStringList{"GET files/novel?alt=media"});
    writeFile(path, "revised");
    CHECK(drive.upload(name, path, files.first().revision));
    CHECK(drive.requests.size() == 2 && drive.revision(name) == "novel/2");
    GoogleDrive restored(config);
    CHECK(restored.connectDrive(false, exists) && exists);
    CHECK(restored.lookup(members(name, true), files) && files.size() == 1);
    CHECK(restored.requests.filter("files?").isEmpty());
    CHECK(restored.requests.filter("files/novel?").size() == 1);
    restored.moved = true;
    CHECK(restored.lookup({name}, files, Provider::Lookup::Refresh));
    CHECK(restored.requests.filter("files?").size() == 1);
    QSettings local(config, QSettings::IniFormat);
    CHECK(local.allKeys().filter("cloud/identifiers/").size() == 6);
    CHECK(!portableSettings(local).contains("identifiers") && !portableSettings(local).contains("novel"));
}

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
    const auto uploaded = provider.revision(file.name);
    CHECK(!uploaded.isEmpty() && uploaded != file.revision);
    using Result = Cloud::Provider::CopyResult;
    const auto backup = file.name + ".dated.bak";
    CHECK(provider.copyBackup(file.name, "old revision", backup) == Result::Changed);
    CHECK(provider.copyBackup(file.name, uploaded, backup) == Result::Copied);
    CHECK(!provider.trash(file.name, {}));
    CHECK(!provider.trash(file.name, "changed"));
    qputenv("SAMPLE_MODE", "failure");
    CHECK(provider.copyBackup(file.name, uploaded, backup) == Result::Failed);
    CHECK(!provider.trash(file.name, uploaded));
    qunsetenv("SAMPLE_MODE");
    CHECK(provider.trash(file.name, uploaded));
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
    checkGoogle(directory);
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
