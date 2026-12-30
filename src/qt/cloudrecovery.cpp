#include "cloudstorage.h"
#include "formatcompanion.h"
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMap>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QUuid>

namespace Cloud {
namespace {
using Files = QMap<QString, QByteArray>;
constexpr auto contents = QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot;

bool regular(const QFileInfo &info)
{
    return info.isFile() && !info.isSymLink() && !info.isJunction();
}

QByteArray checksum(const QString &path)
{
    QFile file(path);
    QCryptographicHash hash(QCryptographicHash::Sha256);
    if (!regular(QFileInfo(path)) || !file.open(QIODevice::ReadOnly) ||
        !hash.addData(&file) || file.error() != QFile::NoError) return {};
    return hash.result();
}

bool managed(const QString &dir)
{
    const QFileInfo info(dir);
    if (!info.isDir() || info.isSymLink() || info.isJunction() ||
        QFileInfo(info.absolutePath()).isSymLink() || QFileInfo(info.absolutePath()).isJunction() ||
        !regular(QFileInfo(dir + "/.pw-record"))) return false;
    if (info.absolutePath() == QDir::cleanPath(root())) {
        const auto record = readRecord(dir + "/entry");
        const auto prefix = record["name"].toString().left(48) + " - ";
        static const QRegularExpression generated("^[a-zA-Z0-9]{6}$");
        return record["temporary"].toBool() && info.fileName().startsWith(prefix) &&
            generated.match(info.fileName().mid(prefix.size())).hasMatch();
    }
    return info.absolutePath() == QDir::cleanPath(legacyRoot()) &&
        QUuid(info.fileName()).toString(QUuid::WithoutBraces) == info.fileName() &&
        !QUuid(info.fileName()).isNull();
}

bool backupName(const QString &name, const QString &file)
{
    return file.startsWith(name + ".") && file.endsWith(".bak");
}

// Take inventory before moving anything. Never follow a link or recursively
// delete a folder that might contain something Pretty Writer did not create.
bool inventory(const QString &path, Files &data, Files &internal)
{
    const auto dir = directory(path);
    if (!managed(dir)) return false;
    const auto record = readRecord(path);
    const auto name = record["name"].toString();
    if (!validName(name) || name != QFileInfo(path).fileName() || !record["manuscript"].isBool())
        return false;
    const auto group = members(name, record["manuscript"].toBool());
    static const QRegularExpression image("^pw-image-[a-f0-9]{64}\\.[a-z0-9]{1,10}$");
    for (const auto &info : QDir(dir).entryInfoList(contents)) {
        const auto file = info.fileName();
        if (file == ".pw-backups" && info.isDir() && !info.isSymLink() && !info.isJunction()) {
            for (const auto &ticket : QDir(info.filePath()).entryInfoList(contents)) {
                if (!backupName(name, ticket.fileName()) || !regular(ticket)) return false;
                const auto hash = checksum(ticket.filePath());
                if (hash.isEmpty()) return false;
                internal.insert(file + "/" + ticket.fileName(), hash);
            }
            continue;
        }
        if (!regular(info)) return false;
        const auto hash = checksum(info.filePath());
        if (hash.isEmpty()) return false;
        if (file == ".pw-record" || file == ".pw-pending" || file == ".pw-conflict")
            internal.insert(file, hash);
        else if (group.contains(file) || backupName(name, file) || image.match(file).hasMatch())
            data.insert(file, hash);
        else return false;
    }
    return internal.contains(".pw-record");
}

bool removeChecked(const QString &path, const Files &data, const Files &internal)
{
    Files now, markers;
    if (!inventory(path, now, markers) || data != now || markers != internal) return false;
    const QString dir = directory(path);
    // Keep the identification record until the very last step, so an
    // interrupted cleanup can resume without guessing who owns a folder.
    QStringList names = data.keys() + internal.keys();
    names.removeAll(".pw-record");
    for (const auto &file : names)
        if (!QFile::remove(dir + "/" + file)) return false;
    if (QFileInfo::exists(dir + "/.pw-backups") && !QDir().rmdir(dir + "/.pw-backups")) return false;
    if (!QFile::remove(dir + "/.pw-record") || !QDir().rmdir(dir)) return false;
    if (dir.startsWith(legacyRoot())) QDir().rmdir(QDir::cleanPath(legacyRoot()));
    return true;
}

bool sameAccount(const QJsonObject &record, const Account &a)
{
    return !a.identity.isEmpty() && record["identity"].toString() == a.identity &&
           record["provider"].toString() == a.provider && record["folder"].toString() == a.folder;
}

bool equalsRemote(Provider &drive, const QString &file, const QByteArray &hash)
{
    QTemporaryDir scratch;
    if (!scratch.isValid()) return false;
    const auto saved = scratch.filePath("download");
    return drive.download(file, saved) && checksum(saved) == hash;
}

// Compare actual contents, including pictures and every companion. A matching
// name, modification date or recorded revision alone cannot authorize removal.
bool archive(Provider &drive, const QString &path, const Files &data,
             const Progress &progress, QString &destination)
{
    QList<Entry> entries;
    if (!drive.lookup(data.keys(), entries)) return false;
    const auto name = QFileInfo(path).fileName();
    bool identical = true;
    for (auto it = data.cbegin(); it != data.cend(); ++it) {
        if (progress) progress(QObject::tr("Checking %1 on %2").arg(it.key(), drive.account().provider));
        bool found = false;
        for (const auto &entry : entries)
            if (entry.name == it.key() && !entry.revision.isEmpty()) { found = true; break; }
        if (!found || !equalsRemote(drive, it.key(), it.value())) { identical = false; break; }
    }
    if (identical) return true;
    auto account = drive.account();
    const auto dir = directory(path);
    const QString stem = QFileInfo(name).completeBaseName().left(65);
    const QString folder = account.folder + "/Recovered by Pretty Writer/" + stem + " - "
        + QFileInfo(dir).lastModified().toString("yyyy-MM-dd hh-mm-ss") + " - " + QFileInfo(dir).fileName().right(8);
    account.folder = folder;
    Provider recovery(account);
    bool exists = false;
    if (!recovery.connectDrive(false, exists) || (!exists && !recovery.createFolder())) return false;
    QList<Entry> recovered;
    if (!recovery.lookup(data.keys(), recovered)) return false;
    QStringList order = data.keys();
    if (order.removeAll(name)) order.append(name);
    for (const auto &file : order) {
        if (progress) progress(QObject::tr("Saving and checking %1 in %2").arg(file, folder));
        bool present = false;
        for (const auto &item : recovered) if (item.name == file) { present = true; break; }
        if (!present) {
            if (checksum(dir + "/" + file) != data[file]) return false;
            // A lost reply can still mean the upload succeeded. Always read
            // the destination back. Never replace an existing recovery file.
            if (!recovery.upload(file, dir + "/" + file, {})) {
                QList<Entry> retry;
                if (!recovery.lookup({file}, retry, Provider::Lookup::Refresh)) return false;
            }
        }
        if (!equalsRemote(recovery, file, data[file])) return false;
    }
    destination = account.provider + " / " + folder;
    return true;
}

QString saveOrdinaryFiles(const QString &path, const Files &files, bool includeHistory)
{
    const auto name = QFileInfo(path).fileName();
    const auto dir = directory(path);
    const auto stem = QFileInfo(name).completeBaseName().left(65);
    const auto label = QObject::tr("Pretty Writer - %1 - %2").arg(stem, QDateTime::currentDateTime().toString("yyyy-MM-dd hh-mm-ss"));
    for (const auto &base : {QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation), QDir::homePath()}) {
        if (base.isEmpty() || !QDir::isAbsolutePath(base) || !QDir().mkpath(base)) continue;
        QDir parent(base);
        QString folder;
        for (int i = 0; i < 100; ++i) {
            const auto leaf = i ? label + QString(" (%1)").arg(i + 1) : label;
            if (parent.mkdir(leaf)) { folder = parent.filePath(leaf); break; }
            if (!parent.exists(leaf)) break;
        }
        if (folder.isEmpty()) continue;
        bool ok = true;
        QStringList created;
        int previous = 0;
        for (auto it = files.cbegin(); it != files.cend(); ++it) {
            auto target = it.key();
            if (backupName(name, target)) {
                if (!includeHistory || it.value() == files.value(name)) continue;
                target = QObject::tr("Earlier version %1 - %2").arg(++previous).arg(name);
            }
            const auto copy = folder + "/" + target;
            if (!QFile::copy(dir + "/" + it.key(), copy)) { ok = false; break; }
            created << copy;
            if (checksum(copy) != it.value()) { ok = false; break; }
        }
        if (ok && !created.isEmpty()) return files.contains(name) ? folder + "/" + name : folder;
        for (const auto &copy : created) QFile::remove(copy);
        parent.rmdir(folder);
    }
    return {};
}
}

QStringList previousCopies()
{
    QStringList paths;
    for (const auto &base : {QDir(legacyRoot()), QDir(root())}) {
        for (const auto &dir : base.entryList(QDir::Dirs | QDir::NoDotAndDotDot | QDir::NoSymLinks)) {
            const auto folder = base.filePath(dir);
            if (!managed(folder)) continue;
            const auto name = readRecord(folder + "/entry")["name"].toString();
            if (validName(name)) paths << folder + "/" + name;
        }
    }
    return paths;
}

bool clearTemporary(const QString &path)
{
    Files data, internal;
    return inventory(path, data, internal) && removeChecked(path, data, internal);
}

Retirement retire(const QString &path, bool recover, const Account &account, const Progress &progress)
{
    Retirement result;
    Files data, internal;
    const auto name = QFileInfo(path).fileName();
    const auto dir = directory(path);
    const auto kept = QObject::tr("Pretty Writer could not safely move every file. The originals remain in %1.").arg(QDir::toNativeSeparators(dir));
    if (!managed(dir)) { result.report = kept; return result; }
    if (QFileInfo::exists(path + ".companions-pending")) {
        QString error;
        if (!regular(QFileInfo(path + ".companions-pending")) || !FormatCompanion::recover(path, &error)) {
            result.report = kept + " " + error;
            return result;
        }
    }
    if (!inventory(path, data, internal)) { result.report = kept; return result; }
    const auto record = readRecord(path);
    QString remote;
    bool safe = data.isEmpty();
    if (!safe && recover && sameAccount(record, account)) {
        Provider drive(account);
        bool exists = false;
        safe = drive.connectDrive(false, exists) && exists && archive(drive, path, data, progress, remote);
        if (safe && !remote.isEmpty())
            result.report = QObject::tr("Pretty Writer saved an earlier copy of %1 and its related files in %2.").arg(name, remote);
    }
    if (!safe) {
        if (progress) progress(QObject::tr("Saving an ordinary copy of %1 on this computer").arg(name));
        result.localFile = saveOrdinaryFiles(path, data, recover);
        if (result.localFile.isEmpty()) { result.report = kept; return result; }
        result.report = QObject::tr("Pretty Writer could not confirm %1 on %2. It saved and checked an ordinary copy and its related files here:\n%3")
            .arg(name, record["provider"].toString(), QDir::toNativeSeparators(result.localFile));
    }
    result.removed = removeChecked(path, data, internal);
    if (!result.removed) result.report += "\n" + kept;
    return result;
}
}
