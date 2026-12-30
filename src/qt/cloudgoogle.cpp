#include "cloudprovider.h"

#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonObject>
#include <QLocale>
#include <QMimeDatabase>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTimer>
#include <QUrl>
#include <QUuid>

namespace Cloud {
namespace {
constexpr char folderMime[] = "application/vnd.google-apps.folder";

bool validId(const QString &id)
{
    static const QRegularExpression allowed(R"(\A[A-Za-z0-9_-]+\z)");
    return allowed.match(id).hasMatch();
}

QByteArray readSessionToken(const QString &filename, qint64 *expires = nullptr)
{
    // rclone's configuration is an INI file. QSettings would split the
    // unquoted JSON token at commas. Read only the token for our own remote.
    QFile file(filename);
    if (!file.open(QIODevice::ReadOnly)) return {};
    bool ours = false;
    while (!file.atEnd()) {
        const auto line = file.readLine().trimmed();
        if (line.startsWith('[')) ours = line == "[prettywriter]";
        const auto equals = line.indexOf('=');
        if (!ours || equals < 0 || line.left(equals).trimmed() != "token") continue;
        const auto json = QJsonDocument::fromJson(line.mid(equals + 1)).object();
        if (expires) *expires = QDateTime::fromString(json.value("expiry").toString(), Qt::ISODateWithMs).toSecsSinceEpoch();
        return json.value("access_token").toString().toUtf8();
    }
    return {};
}

QByteArray metadata(const QString &parent, const QString &name, const QString &type)
{
    return QJsonDocument(QJsonObject{{"name", name}, {"parents", QJsonArray{parent}},
                                     {"mimeType", type}}).toJson(QJsonDocument::Compact);
}
}

bool Provider::savePrivateFile(const QString &path, const QByteArray &data)
{
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) return false;
#ifdef Q_OS_UNIX
    if (!file.setPermissions(QFile::ReadOwner | QFile::WriteOwner)) return false;
#endif
    return file.write(data) == data.size() && file.commit();
}

bool Provider::googleSignIn(bool interactive)
{
    const auto base = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
    const QDir directory(base + "/prettywriter/google-session");
    if (!QDir::isAbsolutePath(base) || !directory.mkpath(".") || QFileInfo(directory.path()).isSymLink())
        return fail("Could not open the local folder for Google sign-in.");
#ifdef Q_OS_UNIX
    if (!QFile::setPermissions(directory.path(), QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner))
        return fail("Could not protect the local folder for Google sign-in.");
#endif
    const auto client = base + "/prettywriter/tools/google-client.json";
    const bool native = QFileInfo::exists(client);
    const QFileInfo session(directory.filePath(native ? "desktop.json" : "account.conf"));
    if (session.isSymLink() || (session.exists() && !session.isFile()))
        return fail("The Google sign-in file must be a regular file on this computer.");
    if (native) {
        if (!desktopSignIn(client, session.filePath(), interactive)) return false;
    } else if (!rcloneSignIn(directory.path(), interactive)) {
        return false;
    }

    QByteArray output;
    // A damaged local session must never introduce another HTTP header.
    if (googleToken_.isEmpty() || googleToken_.size() > 16384)
        return fail("Sign in to Google Drive again in Cloud Storage.");
    for (const char byte : googleToken_)
        if (byte < 33 || byte > 126) return fail("Sign in to Google Drive again in Cloud Storage.");
    if (!googleRequest("GET", "about?fields=user(permissionId,emailAddress),storageQuota(limit,usage)", output))
        return false;
    const auto about = QJsonDocument::fromJson(output).object();
    const auto user = about.value("user").toObject();
    if (!verifyIdentity(user.value("permissionId").toString())) return false;
    account_.email = user.value("emailAddress").toString();
    const auto storage = about.value("storageQuota").toObject();
    account_.space.clear();
    if (storage.contains("limit") && storage.contains("usage")) {
        const qint64 freeSpace = storage.value("limit").toString().toLongLong()
                               - storage.value("usage").toString().toLongLong();
        account_.space = QLocale().formattedDataSize(qMax<qint64>(freeSpace, 0));
    }
    return true;
}

bool Provider::rcloneSignIn(const QString &session, bool interactive)
{
    if (tool_.isEmpty())
        return fail("For Google Drive, install rclone or add google-client.json. See Cloud Storage in Help.");
    const QDir directory(session);
    auto environment = QProcessEnvironment::systemEnvironment();
    for (const auto &key : environment.keys())
        if (key.startsWith("RCLONE_", Qt::CaseInsensitive)) environment.remove(key);

    const QString config = directory.filePath("account.conf");
    QByteArray output;
    if (interactive) {
        // Replace the previous session only after Google has authorized the new one.
        QTemporaryDir staging(directory.filePath("signin-XXXXXX"));
        if (!staging.isValid()) return fail("Could not prepare Google sign-in on this computer.");
        const auto pending = staging.filePath("account.conf");
        QByteArray initial = "[prettywriter]\ntype = drive\nscope = drive\n";
        if (!savePrivateFile(pending, initial)) return fail("Could not prepare the Google sign-in file.");
        if (!runTool({"--config", pending, "config", "update", "prettywriter", "config_is_local=true",
                      "config_auth_no_browser=true", "config_shared_client_id=true", "config_change_team_drive=false"},
                     output, true, environment)) return false;
        QFile authorized(pending);
        if (readSessionToken(pending).isEmpty() || !authorized.open(QIODevice::ReadOnly)
            || !savePrivateFile(config, authorized.readAll()))
            return fail("Google sign-in did not finish. Choose Connect again in Cloud Storage.");
    } else {
        // about makes rclone renew an expired token, without opening a browser.
        if (!QFileInfo::exists(config) ||
            !runTool({"--config", config, "--retries", "1", "about", "prettywriter:", "--json"},
                     output, false, environment))
            return fail("Could not reach Google Drive. Check your connection or sign in again in Cloud Storage.");
    }
    googleToken_ = readSessionToken(config, &refreshAt_);
    return true;
}

// Keep authorization on Google's fixed origin. A redirect never receives the
// bearer token. No part of a remote filename becomes a URL path segment.
bool Provider::googleRequest(const QByteArray &method, const QString &path, QByteArray &result,
                             const QByteArray &body, const QByteArray &contentType)
{
    if (cancelled()) return fail("The transfer was canceled.");
    const auto prefix = path.startsWith("upload/") ? "https://www.googleapis.com/upload/drive/v3/"
                                                  : "https://www.googleapis.com/drive/v3/";
    const bool signingIn = path == "token";
    const auto url = signingIn ? QUrl("https://oauth2.googleapis.com/token")
                               : QUrl::fromEncoded(prefix + (path.startsWith("upload/") ? path.mid(7) : path).toUtf8());
    QNetworkRequest request(url);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    if (!signingIn) request.setRawHeader("Authorization", "Bearer " + googleToken_);
    if (method != "GET") request.setRawHeader("Content-Type", contentType);
    if (signingIn) request.setTransferTimeout(90000);
    thread_local QNetworkAccessManager network;
    QNetworkReply *reply = method == "GET" ? network.get(request) : network.sendCustomRequest(request, method, body);
    QEventLoop loop;
    QTimer interrupt;
    QObject::connect(&interrupt, &QTimer::timeout, &loop, [this, reply] {
        if (cancelled()) reply->abort();
    });
    interrupt.start(250);
    QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
    if (!reply->isFinished()) loop.exec();
    reply->deleteLater();
    if (cancelled()) return fail("The transfer was canceled.");
    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (reply->error() != QNetworkReply::NoError || status < 200 || status >= 300) {
        if (signingIn && (status == 400 || status == 401))
            return fail("Google rejected the sign-in. Check google-client.json and reconnect in Cloud Storage.");
        if (status == 401) return fail("Google Drive needs you to sign in again in Cloud Storage.");
        if (status == 403) return fail("Google Drive refused the request. Check the folder permissions and available space.");
        if (status == 404 || status == 412) return fail("The item has changed or moved on Google Drive.");
        return fail("Google Drive did not complete the request. Check your connection and try again.");
    }
    result = reply->readAll();
    return true;
}

bool Provider::googleItem(const QJsonObject &child, Item &item)
{
    item.id = child.value("id").toString();
    item.entry.name = child.value("name").toString();
    const auto type = child.value("mimeType").toString();
    item.folder = type == folderMime;
    item.blocked = type.startsWith("application/vnd.google-apps.");
    const auto version = child.value("version").toString();
    if (!validId(item.id) || item.entry.name.isEmpty() || type.isEmpty() || (!item.blocked && version.isEmpty()))
        return fail("Google Drive returned incomplete information about an item.");
    item.entry.revision = item.id + "/" + version;
    item.entry.size = child.value("size").toString("-1").toLongLong();
    item.entry.modified = QDateTime::fromString(child.value("modifiedTime").toString(), Qt::ISODateWithMs);
    return true;
}

bool Provider::googleChildren(const QString &id, QList<Item> &items, const QStringList &names)
{
    QString query = "'" + id + "' in parents and trashed = false";
    QStringList filters;
    for (auto name : names) {
        name.replace("'", "\\'");
        filters << "name = '" + name + "'";
    }
    if (!filters.isEmpty()) query += " and (" + filters.join(" or ") + ")";
    QString next;
    QSet<QString> pages;
    do {
        QString path = "files?pageSize=1000&fields=nextPageToken,incompleteSearch,files(id,name,mimeType,size,modifiedTime,version)&q="
                     + QString::fromLatin1(QUrl::toPercentEncoding(query));
        if (!next.isEmpty()) path += "&pageToken=" + QString::fromLatin1(QUrl::toPercentEncoding(next));
        QByteArray bytes;
        if (!googleRequest("GET", path, bytes)) return false;
        const auto response = QJsonDocument::fromJson(bytes).object();
        if (!response.value("files").isArray() || response.value("incompleteSearch").toBool())
            return fail("Google Drive did not return the complete folder listing.");
        for (const auto &value : response.value("files").toArray()) {
            Item item;
            if (!googleItem(value.toObject(), item)) return false;
            if (!names.isEmpty() && !names.contains(item.entry.name)) continue;
            items.append(item);
        }
        next = response.value("nextPageToken").toString();
        if (pages.contains(next)) return fail("Google Drive repeated a page of results.");
        pages.insert(next);
    } while (!next.isEmpty());
    return true;
}

bool Provider::googleCreate(const QString &parent, const QString &name, QString &id)
{
    QByteArray bytes;
    if (!googleRequest("POST", "files?fields=id", bytes, metadata(parent, name, folderMime))) return false;
    id = QJsonDocument::fromJson(bytes).object().value("id").toString();
    return validId(id) || fail("Google Drive did not confirm the new folder.");
}

bool Provider::googleUpload(const QString &id, const QString &name, const QString &path)
{
    QFile source(path);
    if (!source.open(QIODevice::ReadOnly)) return fail("Could not open “" + name + "” for upload.");
    const auto data = source.readAll();
    if (source.error() != QFile::NoError) return fail("Could not read all of “" + name + "”.");
    const auto mime = QMimeDatabase().mimeTypeForFile(name, QMimeDatabase::MatchExtension).name();
    QByteArray bytes;
    if (!id.isEmpty()) {
        if (!googleRequest("PATCH", "upload/files/" + id + "?uploadType=media&fields=id,version", bytes, data, mime.toUtf8()))
            return false;
    } else {
        const auto boundary = QUuid::createUuid().toByteArray(QUuid::WithoutBraces);
        const auto body = "--" + boundary + "\r\nContent-Type: application/json; charset=UTF-8\r\n\r\n"
                        + metadata(folderId_, name, mime) + "\r\n--" + boundary + "\r\nContent-Type: "
                        + mime.toUtf8() + "\r\n\r\n" + data + "\r\n--" + boundary + "--\r\n";
        if (!googleRequest("POST", "upload/files?uploadType=multipart&fields=id,version", bytes, body,
                           "multipart/related; boundary=" + boundary)) return false;
    }
    const auto response = QJsonDocument::fromJson(bytes).object();
    const auto saved = response.value("id").toString();
    const auto version = response.value("version").toString();
    if (!validId(saved) || (!id.isEmpty() && id != saved) || version.isEmpty())
        return fail("Google Drive did not confirm the upload of “" + name + "”.");
    known_[name] = {{name, data.size(), {}, saved + "/" + version}, saved};
    rememberId(name, saved);
    return true;
}
}
