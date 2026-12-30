#include "cloudprovider.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDesktopServices>
#include <QDir>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonObject>
#include <QProcess>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QThread>
#include <QUrl>
#include <QUuid>
#include <memory>

namespace Cloud {
namespace {
QString executable(const QString &name)
{
    const auto data = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
    QStringList paths;
    if (QDir::isAbsolutePath(data)) paths.append(QDir(data).filePath("prettywriter/tools"));
    // Ignore relative entries in PATH. A folder containing a manuscript must
    // never supply the program that handles a writer's credentials.
    for (const auto &path : qEnvironmentVariable("PATH").split(QDir::listSeparator()))
        if (QDir::isAbsolutePath(path)) paths.append(path);
#ifdef Q_OS_UNIX
    paths << "/usr/local/bin" << "/opt/homebrew/bin";
#endif
    if (paths.isEmpty()) return {};
#ifdef Q_OS_WIN
    // Do not run a command script selected by PATHEXT in place of a helper.
    return QStandardPaths::findExecutable(name + ".exe", paths);
#else
    return QStandardPaths::findExecutable(name, paths);
#endif
}

bool validPart(const QString &part)
{
    return !part.isEmpty() && part != "." && part != ".." && !part.contains('/')
           && !part.contains('\\') && !part.contains(QChar::Null);
}

QDateTime fromTime(const QJsonValue &value)
{
    return QDateTime::fromString(value.toString(), Qt::ISODateWithMs);
}

QString protonPath(const QString &id)
{
    return id.isEmpty() ? QString("/my-files") : "/my-files/" + id;
}

QString verifiedValue(const QJsonValue &value)
{
    const auto object = value.toObject();
    return object.value("ok").toBool() ? object.value("value").toString() : QString();
}

bool writeDownload(const QString &path, const QByteArray &bytes)
{
    QSaveFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size() && file.commit();
}
}

bool Provider::cancelled() const
{
    return QThread::currentThread()->isInterruptionRequested() || (cancelled_ && cancelled_());
}

// All provider operations run in the transfer worker. Never send program
// output to the window or logs. It can contain authorization URLs or tokens.
bool Provider::runTool(const QStringList &arguments, QByteArray &output, bool login,
                       const QProcessEnvironment &environment)
{
    if (cancelled()) return fail("The transfer was canceled.");
    QProcess process;
    process.setProcessEnvironment(environment);
    process.setStandardInputFile(QProcess::nullDevice());
    // Older rclone versions print newly issued credentials to standard
    // output. The browser prompt arrives separately on standard error.
    if (login && google()) process.setStandardOutputFile(QProcess::nullDevice());
    process.start(tool_, arguments);
    if (!process.waitForStarted(10000))
        return fail("Could not start " + QDir::toNativeSeparators(tool_) + ". Check the installation.");
    QElapsedTimer clock;
    clock.start();
    bool opened = false;
    QByteArray messages;
    while (!process.waitForFinished(200)) {
        if (process.state() == QProcess::NotRunning) break;
        if (cancelled() || (login && clock.elapsed() > 300000)) {
            process.kill();
            process.waitForFinished(3000);
            if (cancelled()) return fail("The transfer was canceled.");
            return fail(account_.provider + " did not finish. Check your connection and try again.");
        }
        // The Proton helper launches xdg-open on Unix. A sandbox or
        // lightweight desktop may provide only the Qt browser portal.
#if defined(Q_OS_UNIX) && !defined(Q_OS_MACOS)
        if (login && !opened && !google() && executable("xdg-open").isEmpty()) {
            messages += process.readAllStandardOutput();
            const auto response = QJsonDocument::fromJson(messages).object();
            const QUrl url(response.value("signInUrl").toString());
            if (url.scheme() == "https" && url.host() == "account.proton.me") {
                opened = true;
                QMetaObject::invokeMethod(qApp, [url] { QDesktopServices::openUrl(url); }, Qt::QueuedConnection);
            }
        }
#endif
        if (login && !opened && google()) {
            messages += process.readAllStandardError();
            const auto match = QRegularExpression(R"(http://127\.0\.0\.1:53682/auth\?state=[^\s]+\s)")
                                   .match(QString::fromUtf8(messages));
            if (match.hasMatch()) {
                const QUrl url(match.captured().trimmed());
                opened = true;
                QMetaObject::invokeMethod(qApp, [url] { QDesktopServices::openUrl(url); }, Qt::QueuedConnection);
            }
        }
    }
    if (cancelled()) return fail("The transfer was canceled.");
    if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
        if (login && google())
            return fail("Google sign-in failed. Check your browser and the Google client settings in Help.");
        if (login)
            return fail("Proton sign-in failed. Check your browser and unlock your computer’s credential store.");
        return fail(account_.provider + " could not complete the request. Check your connection, "
                    "available storage and permission to use this folder.");
    }
    if (!login) output = process.readAllStandardOutput();
    return true;
}

bool Provider::proton(QStringList arguments, QJsonDocument &result, bool login)
{
    QByteArray output;
    if (!runTool(arguments << "--json", output, login)) return false;
    if (login) return true;
    result = QJsonDocument::fromJson(output);
    return !result.isNull() || fail("Proton Drive returned an unreadable response. Check your Proton Drive CLI version.");
}

bool Provider::verifyIdentity(const QString &identity)
{
    if (identity.isEmpty()) return fail("Could not identify the account on " + account_.provider + ".");
    if (!account_.identity.isEmpty() && account_.identity != identity)
        return fail("The account on " + account_.provider + " has changed. Reconnect the original account to continue.");
    account_.identity = identity;
    return true;
}

bool Provider::connectDrive(bool interactive, bool &folderExists)
{
    error_.clear();
    known_.clear();
    listed_ = false;
    duplicates_.clear();
    googleToken_.clear();
    folderId_.clear();
    folderExists = false;
    for (const auto &part : account_.folder.split('/'))
        if (!validPart(part)) return fail("Enter a folder path such as Writing/Novels.");
    if (!google() && account_.provider != "Proton Drive") return fail("Choose a storage provider.");
#ifdef Q_OS_OPENBSD
    if (!google()) return fail("Proton Drive is currently unavailable on OpenBSD.");
#endif
    const QString name = google() ? "rclone" : "proton-drive";
    tool_ = executable(name);
    if (google()) {
        if (!googleSignIn(interactive)) return false;
    } else {
        if (tool_.isEmpty()) return fail("Install proton-drive to connect to Proton Drive. See Cloud Storage in Help.");
        QJsonDocument data;
        // Reuse a session established by Proton Drive CLI without replacing it.
        if (!proton({"filesystem", "info", "/my-files"}, data)) {
            if (!interactive) return false;
            error_.clear();
            if (!proton({"auth", "login"}, data, true) ||
                !proton({"filesystem", "info", "/my-files"}, data)) return false;
        }
        const auto root = data.object();
        if (!verifyIdentity(root.value("uid").toString())) return false;
        account_.email = root.value("ownedBy").toObject().value("email").toString();
        if (account_.email.isEmpty()) account_.email = verifiedValue(root.value("keyAuthor"));
        account_.space.clear();
    }
    return resolveFolder(false, folderExists);
}

bool Provider::createFolder()
{
    bool exists = false;
    if (account_.identity.isEmpty() || (google() ? googleToken_.isEmpty() : tool_.isEmpty()))
        return fail("Connect to your drive first.");
    return resolveFolder(true, exists) && exists;
}

bool Provider::resolveFolder(bool create, bool &exists)
{
    exists = false;
    QString parent = google() ? "root" : QString();
    QString folder;
    for (const auto &part : account_.folder.split('/')) {
        folder += "/" + part;
        const auto id = storedId(folder);
        if (!id.isEmpty()) {
            Item found;
            if (inspect(id, parent, part, found) && found.folder) {
                parent = id;
                continue;
            }
            if (cancelled()) return fail("The transfer was canceled.");
            error_.clear();
        }
        QList<Item> matches;
        if (!children(parent, matches, part)) return false;
        if (matches.size() > 1 || (!matches.isEmpty() && !matches.first().folder))
            return fail("The name “" + part + "” does not identify a single folder on " + account_.provider + ".");
        if (!matches.isEmpty()) {
            parent = matches.first().id;
            rememberId(folder, parent);
            continue;
        }
        if (!create) return true;
        if (google()) {
            QString id;
            if (!googleCreate(parent, part, id)) return false;
            parent = id;
        } else {
            QJsonDocument result;
            if (!proton({"filesystem", "create-folder", protonPath(parent), part}, result)) return false;
            parent = result.object().value("uid").toString();
            if (!validPart(parent)) return fail("Proton Drive did not confirm the new folder.");
        }
        rememberId(folder, parent);
    }
    folderId_ = parent;
    exists = true;
    return true;
}

bool Provider::children(const QString &id, QList<Item> &items, const QString &name)
{
    if (google()) return googleChildren(id, items, name.isEmpty() ? QStringList{} : QStringList{name});
    QJsonDocument result;
    if (!proton({"filesystem", "list", protonPath(id)}, result)) return false;
    if (!result.isArray()) return fail("Proton Drive did not return a folder listing.");
    for (const auto &value : result.array()) {
        const auto item = protonItem(value.toObject());
        if (!validPart(item.id) || item.entry.name.isEmpty())
            return fail("Proton Drive could not identify an item in this folder.");
        if (name.isEmpty() || name == item.entry.name) items.append(item);
    }
    return true;
}

Provider::Item Provider::protonItem(const QJsonObject &node) const
{
    Item item;
    item.id = node.value("uid").toString();
    item.entry.name = verifiedValue(node.value("name"));
    item.folder = node.value("type") == QStringLiteral("folder");
    const auto revision = node.value("activeRevision").toObject();
    item.blocked = node.value("type") != QStringLiteral("file") || revision.isEmpty();
    item.entry.size = revision.value("claimedSize").toInteger(-1);
    item.entry.modified = fromTime(revision.value("claimedModificationTime"));
    if (!item.entry.modified.isValid()) item.entry.modified = fromTime(revision.value("creationTime"));
    if (!item.entry.modified.isValid()) item.entry.modified = fromTime(node.value("creationTime"));
    // Include only stable data. Verification flags can change after a download.
    const auto content = QJsonArray{item.id, revision.value("uid"), revision.value("creationTime"),
                                    revision.value("claimedDigests").toObject().value("sha1"),
                                    revision.value("claimedModificationTime"), item.entry.size};
    item.entry.revision = QString::fromLatin1(QCryptographicHash::hash(
        QJsonDocument(content).toJson(QJsonDocument::Compact), QCryptographicHash::Sha256).toHex());
    return item;
}

bool Provider::downloadGroup(const QStringList &names, const QString &directory)
{
    if (names.isEmpty()) return true;
    QList<Entry> entries;
    if (!lookup(names, entries)) return false;
    const QDir output(directory);
    if (google() || names.size() == 1) {
        for (const auto &name : names)
            if (!download(name, output.filePath(name))) return false;
        return true;
    }
    for (qsizetype first = 0; first < names.size(); first += 32) {
        const auto group = names.mid(first, 32);
        QTemporaryDir scratch(output.filePath(".download-XXXXXX"));
        if (!scratch.isValid()) return fail("Could not prepare the download folder.");
        QStringList args{"filesystem", "download"};
        for (const auto &name : group) {
            Item file;
            if (!findFile(name, file)) return false;
            if (file.id.isEmpty()) return fail("Proton Drive could not find “" + name + "”.");
            args << protonPath(file.id);
        }
        QJsonDocument reply;
        if (!proton(args << scratch.path(), reply)) return false;
        const auto summary = reply.object();
        if (summary["failedItems"].toInt(-1) != 0 || summary["transferredItems"].toInt() != group.size())
            return fail("Proton Drive did not download all the requested files.");
        for (const auto &name : group) {
            const QFileInfo file(scratch.filePath(name));
            const auto size = known_.value(name).entry.size;
            if (file.isSymLink() || !file.isFile() || (size >= 0 && file.size() != size)
                || !QFile::rename(file.filePath(), output.filePath(name)))
                return fail("Could not verify the download of “" + name + "”.");
        }
    }
    return true;
}

bool Provider::download(const QString &name, const QString &localPath)
{
    Item item;
    if (!findFile(name, item)) return false;
    if (item.id.isEmpty()) return fail("The file “" + name + "” is no longer on " + account_.provider + ".");
    if (google()) {
        QByteArray data;
        if (!googleRequest("GET", "files/" + item.id + "?alt=media", data)) return false;
        if (item.entry.size >= 0 && data.size() != item.entry.size)
            return fail("The download of “" + name + "” has a different size than expected.");
        if (writeDownload(localPath, data)) return true;
    } else {
        QTemporaryDir directory;
        if (!directory.isValid()) return fail("Could not create a temporary folder for the download.");
        QJsonDocument result;
        if (!proton({"filesystem", "download", protonPath(item.id), directory.path()}, result)) return false;
        const auto summary = result.object();
        if (summary.value("failedItems").toInt(-1) != 0 || summary.value("transferredItems").toInt() != 1)
            return fail("Proton Drive did not download “" + name + "”.");
        // The helper may replace characters that the local file system cannot store.
        const auto names = QDir(directory.path()).entryList(QDir::Files | QDir::Hidden | QDir::NoSymLinks);
        if (names.size() != 1) return fail("Could not identify the downloaded file.");
        QFile file(directory.filePath(names.first()));
        if (file.open(QIODevice::ReadOnly)) {
            const auto data = file.readAll();
            if (file.error() == QFile::NoError && (item.entry.size < 0 || data.size() == item.entry.size)
                && writeDownload(localPath, data)) return true;
        }
    }
    return fail("Could not save the download of “" + name + "” to this computer.");
}

bool Provider::upload(const QString &name, const QString &localPath, const QString &expectedRevision)
{
    Item existing;
    if (!findFile(name, existing)) return false;
    if (existing.entry.revision != expectedRevision)
        return fail("The file “" + name + "” changed on " + account_.provider + ". Both copies have been kept.");
    if (google()) return googleUpload(existing.id, name, localPath);

    // The helper uses the local basename. An ordinary save already has a
    // private snapshot with that name. Isolate glob patterns before expansion.
    static const QRegularExpression pattern(R"([*?\[{])");
    const QFileInfo input(localPath);
    if (name.contains(':') || !input.isFile() || input.isSymLink())
        return fail("Could not prepare “" + name + "” for Proton Drive.");
    auto staged = input.absoluteFilePath();
    std::unique_ptr<QTemporaryDir> directory;
    if (input.fileName() != name || staged.contains(pattern)) {
        directory = std::make_unique<QTemporaryDir>();
        staged = directory->filePath(name);
        if (!directory->isValid() || directory->path().contains(pattern) || !QFile::copy(localPath, staged))
            return fail("Could not prepare “" + name + "” for Proton Drive. Check the filename and free space.");
    }
    QStringList args{"filesystem", "upload", "--skip-thumbnails"};
    if (!existing.id.isEmpty()) args << "--file-conflict-strategy" << "create-new-revision";
    args << (name.contains(pattern) ? directory->filePath("*") : staged) << protonPath(folderId_);
    QJsonDocument result;
    if (!proton(args, result)) return false;
    const auto summary = result.object();
    const bool transferred = summary.value("transferredItems").toInt() == 1;
    if (summary.value("failedItems").toInt(-1) == 0) {
        if (transferred) {
            if (existing.id.isEmpty()) {
                // A new upload returns counts, not a node identifier. Resolve
                // just the new name once. Subsequent revisions keep its ID.
                QJsonDocument data;
                if (!proton({"filesystem", "info", protonPath(folderId_) + "/" + name}, data)) return false;
                existing = protonItem(data.object());
                if (existing.blocked || !validPart(existing.id) || existing.entry.name != name
                    || data.object()["parentUid"].toString() != folderId_)
                    return fail("Proton Drive could not identify the new file “" + name + "”.");
                rememberId(name, existing.id);
            } else {
                // This local marker distinguishes the upload from a queued
                // startup backup. It is never sent as a provider revision.
                existing.entry.revision = QUuid::createUuid().toString();
                existing.entry.size = input.size();
            }
            known_[name] = existing;
            return true;
        }
        if (summary.value("skippedItems").toInt() == 1 && !existing.id.isEmpty()) {
            // A skipped upload is only a success when the drive already has
            // exactly the bytes the editor sent.
            QTemporaryDir check;
            if (check.isValid() && download(name, check.filePath("received"))) {
                QFile received(check.filePath("received")), sent(staged);
                if (received.open(QIODevice::ReadOnly) && sent.open(QIODevice::ReadOnly) &&
                    received.readAll() == sent.readAll() && received.error() == QFile::NoError &&
                    sent.error() == QFile::NoError) return true;
            }
        }
    }
    return fail("Proton Drive did not confirm the upload of “" + name + "”.");
}

Provider::CopyResult Provider::copyBackup(const QString &name, const QString &revision, const QString &backup)
{
    if (!validPart(name) || !validPart(backup) || !backup.startsWith(name + ".") ||
        !backup.endsWith(".bak") || revision.isEmpty() || folderId_.isEmpty()) {
        fail("The manuscript or backup name is invalid.");
        return CopyResult::Failed;
    }
    Item original;
    if (!findFile(name, original)) return CopyResult::Failed;
    if (original.id.isEmpty() || original.entry.revision != revision) {
        fail("The drive no longer has the version opened at startup.");
        return CopyResult::Changed;
    }
    const auto source = original.id;
    // Google permits duplicate names. Proton refuses a colliding copy.
    if (google()) {
        QList<Entry> matches;
        if (!lookup({backup}, matches, Lookup::CheckNames)) return CopyResult::Failed;
        if (!matches.isEmpty()) {
            fail("A file named “" + backup + "” already exists on the drive. Check that copy.");
            return CopyResult::Changed;
        }
    }

    if (google()) {
        const auto metadata = QJsonDocument(QJsonObject{{"name", backup}, {"parents", QJsonArray{folderId_}}});
        QByteArray response;
        if (!googleRequest("POST", "files/" + source + "/copy?fields=id,name", response,
                           metadata.toJson(QJsonDocument::Compact))) return CopyResult::Failed;
        const auto copy = QJsonDocument::fromJson(response).object();
        const auto id = copy.value("id").toString();
        if (!id.isEmpty() && id != source && copy.value("name").toString() == backup)
            return CopyResult::Copied;
    } else {
        QJsonDocument response;
        if (!proton({"filesystem", "copy", "--name", backup, protonPath(source), protonPath(folderId_)},
                    response)) return CopyResult::Failed;
        const auto results = response.array();
        if (results.size() == 1) {
            const auto copy = results.first().toObject();
            const auto id = copy.value("newUid").toString();
            if (copy.value("ok").toBool() && !id.isEmpty() && id != source &&
                copy.value("uid").toString() == source) return CopyResult::Copied;
        }
    }
    fail(account_.provider + " did not confirm the backup of “" + name + "”.");
    return CopyResult::Failed;
}

bool Provider::trash(const QString &name, const QString &expectedRevision)
{
    Item existing;
    if (!findFile(name, existing)) return false;
    if (expectedRevision.isEmpty() || existing.entry.revision != expectedRevision)
        return fail("The file “" + name + "” changed on " + account_.provider + ". It was kept.");
    auto removed = [&] {
        known_[name] = {};
        rememberId(name, "/");
        return true;
    };
    if (google()) {
        QByteArray result;
        if (!googleRequest("PATCH", "files/" + existing.id + "?fields=trashed", result, R"({"trashed":true})"))
            return false;
        if (QJsonDocument::fromJson(result).object().value("trashed").toBool()) return removed();
    } else {
        QJsonDocument result;
        if (!proton({"filesystem", "trash", protonPath(existing.id)}, result)) return false;
        const auto items = result.array();
        if (items.size() == 1 && items.first().toObject().value("ok").toBool()) return removed();
    }
    return fail(account_.provider + " did not confirm that “" + name + "” was moved to the trash.");
}
}
