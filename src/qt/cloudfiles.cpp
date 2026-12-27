#include "cloudstorage.h"
#include "inlinereferences.h"
#include "manuscriptpath.h"
#include "monoblock.h"
#include "preferences.h"
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QImageReader>
#include <QJsonDocument>
#include <QLockFile>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTemporaryDir>


namespace Cloud {
namespace {
QString digest(const QByteArray &bytes)
{
    return QString::fromLatin1(QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex());
}

bool read(const QString &path, QByteArray &bytes)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return false;
    bytes = file.readAll();
    return file.error() == QFile::NoError;
}

bool store(const QString &path, const QByteArray &bytes)
{
    QSaveFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size() && file.commit();
}

QString key(const Account &account, const QString &name)
{
    return "cloud/copies/" + digest((account.provider + QChar(0) + account.identity + QChar(0)
        + account.folder + QChar(0) + name).toUtf8());
}

bool managedPicture(const QString &name)
{
    static const QRegularExpression pattern("^pw-image-[a-f0-9]{64}\\.[a-z0-9]{1,10}$");
    return pattern.match(name).hasMatch();
}

QStringList pictures(const QByteArray &bytes)
{
    QStringList result;
    for (const auto &ref : InlineReferences::parse(QString::fromUtf8(bytes)))
        if (ref.kind == InlineReferences::Kind::Image && managedPicture(ref.address)
            && !result.contains(ref.address)) result << ref.address;
    return result;
}

bool verifyImage(const QString &path, const QString &name)
{
    QByteArray bytes;
    return read(path, bytes) && digest(bytes) == name.mid(9, 64) && QImageReader(path).canRead();
}

bool revisions(const QList<Entry> &entries, const QStringList &names, QJsonObject &result)
{
    for (const auto &item : entries) {
        if (!names.contains(item.name)) continue;
        if (result.contains(item.name) || item.revision.isEmpty()) return false;
        result.insert(item.name, item.revision);
    }
    return true;
}
}

QString legacyRoot()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + "/prettywriter/cloud/";
}

QString root()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation) + "/prettywriter/temporary/";
}

QString directory(const QString &path) { return QFileInfo(path).absoluteDir().absolutePath(); }

bool isCloud(const QString &path)
{
    if (path.isEmpty() || (!path.startsWith(root()) && !path.startsWith(legacyRoot()))) return false;
    const auto folder = directory(path);
    const auto parent = QFileInfo(folder).absolutePath();
    return (parent == QDir::cleanPath(root()) || parent == QDir::cleanPath(legacyRoot()))
        && QFileInfo::exists(folder + "/.pw-record");
}

QString location(const QString &path)
{
    if (!isCloud(path)) return path;
    const auto record = readRecord(path);
    return record["provider"].toString() + " / " + record["folder"].toString() + " / " + QFileInfo(path).fileName();
}

bool validName(const QString &name)
{
    static const QRegularExpression reserved(R"pattern([\x00-\x1f<>:"/\\|?*]|^(?:con|prn|aux|nul|com[1-9]|lpt[1-9])(?:\.|$))pattern",
                                             QRegularExpression::CaseInsensitiveOption);
    return !name.isEmpty() && name == name.trimmed() && !name.startsWith('.') && !name.endsWith('.')
        && !name.startsWith("pw-image-", Qt::CaseInsensitive) && !reserved.match(name).hasMatch()
        && name.toUtf8().size() <= 210;
}

QStringList members(const QString &name, bool manuscript)
{
    QStringList files;
    if (manuscript)
        for (const auto *suffix : {".characters", ".recurring", ".dictionary", ".bookmarks"})
            files << ManuscriptPath::companion(name, QLatin1String(suffix));
    files << name;
    return files;
}

QJsonObject readRecord(const QString &path)
{
    QByteArray bytes;
    if (!read(directory(path) + "/.pw-record", bytes)) return {};
    return QJsonDocument::fromJson(bytes).object();
}

bool writeRecord(const QString &path, const QJsonObject &record)
{
    return store(directory(path) + "/.pw-record", QJsonDocument(record).toJson(QJsonDocument::Compact));
}

QString workingPath(Preferences &prefs, const QString &name)
{
    return prefs.settings().property(key(current(prefs), name).toUtf8().constData()).toString();
}

void rememberCopy(Preferences &prefs, const QString &path)
{
    const auto record = readRecord(path);
    const Account owner{record["provider"].toString(), record["folder"].toString(), record["identity"].toString(), {}, {}};
    prefs.settings().setProperty(key(owner, QFileInfo(path).fileName()).toUtf8().constData(), path);
}

void forgetCopy(Preferences &prefs, const QString &path)
{
    auto &s = prefs.settings();
    for (const auto &name : s.dynamicPropertyNames())
        if (name.startsWith("cloud/copies/") && s.property(name.constData()).toString() == path)
            s.setProperty(name.constData(), {});
}

QJsonObject reference(const QString &path)
{
    if (!isCloud(path)) return {};
    const auto record = readRecord(path);
    QJsonObject ref;
    for (const auto *key : {"provider", "identity", "folder", "name"}) ref.insert(key, record[key]);
    return ref;
}

QString makeWorkingCopy(Preferences &prefs, const QString &name, const QList<Entry> &entries, bool manuscript)
{
    const auto account = current(prefs);
    QJsonObject expected;
    if (!validName(name) || !revisions(entries, members(name, manuscript), expected)) return {};
    const QFileInfo base(QDir::cleanPath(root()));
    if (base.isSymLink() || base.isJunction() || !QDir().mkpath(root())) return {};
    QTemporaryDir session(root() + name.left(48) + " - XXXXXX");
    if (!session.isValid()) return {};
    session.setAutoRemove(false);
    const auto dir = session.path();
    const auto path = dir + "/" + name;
    if (!writeRecord(path, {{"name", name}, {"provider", account.provider}, {"folder", account.folder},
                            {"identity", account.identity}, {"manuscript", manuscript}, {"versions", expected},
                            {"temporary", true}})) {
        QDir().rmdir(dir);
        return {};
    }
    track(prefs, path);
    return path;
}

bool storePicture(const QString &originalPath, const QString &destination, QString &address, QString &error)
{
    const QUrl url = InlineReferences::resolve(address, originalPath);
    if (!url.isLocalFile()) return true;
    const QString file = url.toLocalFile();
    if (managedPicture(address) && QFileInfo(file).absolutePath() == directory(destination)
        && verifyImage(file, address)) return true;
    QByteArray bytes;
    QImageReader reader(file);
    const QString format = QString::fromLatin1(reader.format()).toLower();
    const QString reason = QObject::tr("Pretty Writer could not copy the picture %1. Check the picture and try again.").arg(address);
    if (!QFileInfo(file).isFile() || !reader.canRead() || !read(file, bytes)) { error = reason; return false; }
    const auto name = "pw-image-" + digest(bytes) + "." + format;
    const auto target = directory(destination) + "/" + name;
    if (!managedPicture(name) || (QFileInfo::exists(target) ? !verifyImage(target, name) : !store(target, bytes))) { error = reason; return false; }
    address = name;
    return true;
}

bool preparePictures(const QString &original, const QString &target, QStringList &lines, QString &error)
{
    const auto ranges = Monoblock::sourceRanges(lines);
    int index = 0;
    for (int i = 0; i < lines.size(); ++i) {
        if (index < ranges.size() && i == ranges[index].start()) {
            i = ranges[index++].last;
            continue;
        }
        auto &line = lines[i];
        if (!line.contains(u'●')) continue;
        const auto refs = InlineReferences::parse(line);
        for (auto it = refs.crbegin(); it != refs.crend(); ++it) {
            if (it->kind != InlineReferences::Kind::Image) continue;
            auto address = it->address;
            if (!storePicture(original, target, address, error)) return false;
            if (address != it->address)
                line.replace(it->start, it->end - it->start, InlineReferences::picture(address, it->image));
        }
    }
    return true;
}

bool loadManuscript(Provider &drive, const QString &path, QString &error)
{
    auto record = readRecord(path);
    auto versions = record["versions"].toObject();
    const auto name = QFileInfo(path).fileName();
    const auto dir = directory(path) + "/";
    auto names = members(name, true);
    for (const auto &file : names) {
        if (versions.contains(file) && !drive.download(file, dir + file)) return false;
    }
    QByteArray text;
    if (!read(path, text)) { error = QObject::tr("Could not read the downloaded manuscript."); return false; }
    for (const auto &image : pictures(text)) {
        if (!drive.download(image, dir + image)) return false;
        if (!verifyImage(dir + image, image)) {
            error = QObject::tr("The downloaded picture does not match the manuscript.");
            return false;
        }
    }
    QList<Entry> entries;
    QJsonObject after;
    if (!drive.list(entries)) return false;
    if (!revisions(entries, names, after) || after != versions) {
        error = QObject::tr("The manuscript changed during the download. Open it again.");
        return false;
    }
    QJsonObject uploaded;
    for (const auto &file : names) {
        QByteArray data;
        if (after.contains(file) && read(dir + file, data)) uploaded.insert(file, digest(data));
    }
    record["uploaded"] = uploaded;
    if (!writeRecord(path, record)) { error = QObject::tr("Could not save the downloaded file information."); return false; }
    return true;
}

// Remember each confirmed file until this tab finishes saving.
// If a connection drops after a write, compare the remote bytes before retrying.
bool sendCopy(Provider &drive, const QString &path, QString &error, const Progress &progress)
{
    auto record = readRecord(path);
    const auto account = drive.account();
    const auto name = QFileInfo(path).fileName();
    if (!validName(name) || record["name"].toString() != name || record["identity"].toString() != account.identity
        || record["provider"].toString() != account.provider || record["folder"].toString() != account.folder) {
        error = QObject::tr("Reconnect the original drive and folder to finish saving this copy.");
        return false;
    }
    auto versions = record["versions"].toObject();
    auto hashes = record["uploaded"].toObject();
    const bool manuscript = record["manuscript"].toBool();
    const auto files = members(name, manuscript);
    const auto dir = directory(path) + "/";
    auto stopForConflict = [&](const QString &file) {
        error = QObject::tr("Pretty Writer could not upload %1. The drive copy of %2 changed, disappeared, "
                            "or could not be identified. Your edits are still on this computer. "
                            "Use Cloud details to compare the text or Save As to keep both versions.")
                    .arg(name, file);
        store(dir + ".pw-conflict", error.toUtf8());
        return false;
    };
    if (progress) progress(QObject::tr("Checking %1 on %2").arg(name, account.provider));
    QTemporaryDir snapshot;
    if (!snapshot.isValid()) { error = snapshot.errorString(); return false; }
    // Never mix two local saves in one upload, even when the previous
    // request has been waiting behind a slow transfer.
    QLockFile lock(path + ".companions-write.lock");
    if (manuscript && (!lock.tryLock(0) || QFileInfo::exists(path + ".companions-pending"))) {
        error = QObject::tr("Waiting for the local save to finish.");
        return false;
    }
    QJsonObject local;
    QStringList images;
    for (const auto &file : files) {
        if (file != name && !QFileInfo::exists(dir + file)) continue;
        QByteArray bytes;
        if (QFileInfo(dir + file).isSymLink() || !read(dir + file, bytes) || !store(snapshot.filePath(file), bytes)) {
            error = QObject::tr("Could not prepare %1 for upload.").arg(file);
            return false;
        }
        local[file] = digest(bytes);
        if (file == name && manuscript) images = pictures(bytes);
    }
    if (manuscript) lock.unlock();
    QList<Entry> entries;
    QJsonObject remote;
    if (!drive.list(entries)) return false;
    if (!revisions(entries, files + images, remote)) return stopForConflict(name);
    for (const auto &file : files) {
        if (remote.value(file) == versions.value(file)) continue;
        if (remote.contains(file)) {
            QByteArray bytes;
            const auto temp = snapshot.filePath(".remote-" + file);
            if (!drive.download(file, temp)) return false;
            if (!read(temp, bytes)) return stopForConflict(file);
            const auto actual = digest(bytes);
            // A provider can issue a new revision for unchanged text. Compare
            // the last confirmed bytes as well as a reply lost during upload.
            if (actual != local.value(file).toString() && actual != hashes.value(file).toString()
                && actual != record["inFlight"].toObject().value(file).toString())
                return stopForConflict(file);
            hashes[file] = actual;
            versions[file] = remote.value(file);
        } else if (local.contains(file) || !record["inFlight"].toObject().contains(file)) {
            return stopForConflict(file);
        } else {
            versions.remove(file);
            hashes.remove(file);
        }
    }
    for (const auto &image : images) {
        if (remote.contains(image)) continue;
        if (!verifyImage(dir + image, image)) {
            error = QObject::tr("Pretty Writer could not verify the local picture %1.").arg(image);
            return false;
        }
        if (progress) progress(QObject::tr("Uploading the picture %1").arg(image));
        if (!drive.upload(image, dir + image, {})) return false;
    }
    for (const auto &file : files) {
        const auto expected = versions.value(file).toString();
        if (local.contains(file) ? hashes.value(file) == local.value(file) && !expected.isEmpty() : expected.isEmpty()) continue;
        record["inFlight"] = QJsonObject{{file, local.value(file).toString()}};
        if (!writeRecord(path, record)) { error = QObject::tr("Could not record the pending transfer."); return false; }
        if (progress) progress(local.contains(file) ? QObject::tr("Uploading %1").arg(file)
                                                     : QObject::tr("Removing the old companion %1").arg(file));
        if (!local.contains(file)) {
            if (!drive.trash(file, expected)) return false;
            versions.remove(file);
            hashes.remove(file);
        } else {
            if (!drive.upload(file, snapshot.filePath(file), expected)) return false;
            QList<Entry> updated;
            QJsonObject confirmed;
            if (!drive.list(updated)) return false;
            if (!revisions(updated, {file}, confirmed) || !confirmed.contains(file)) return stopForConflict(file);
            versions[file] = confirmed.value(file);
            hashes[file] = local.value(file);
        }
        record.remove("inFlight");
        record["versions"] = versions;
        record["uploaded"] = hashes;
        if (!writeRecord(path, record)) { error = QObject::tr("Could not record the completed transfer."); return false; }
    }
    record.remove("inFlight");
    record["versions"] = versions;
    record["uploaded"] = hashes;
    if (!writeRecord(path, record)) { error = QObject::tr("Could not update the local copy."); return false; }
    return true;
}
}
