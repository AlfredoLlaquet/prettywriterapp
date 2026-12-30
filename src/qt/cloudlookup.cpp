#include "cloudprovider.h"

#include <QCryptographicHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSettings>

namespace Cloud {
namespace {
bool safe(const QString &part)
{
    return !part.isEmpty() && part != "." && part != ".." && !part.contains('/')
        && !part.contains('\\') && !part.contains(QChar::Null);
}
}

bool Provider::resumeSession(const Account &account)
{
    if (!hasFolder() || account.provider != account_.provider || account.identity != account_.identity
        || account.folder != account_.folder) return false;
    error_.clear();
    if (google() && refreshAt_ <= QDateTime::currentSecsSinceEpoch() + 120)
        return googleSignIn(false);
    return true;
}

// The index is private to this computer. Never put a document, its contents,
// or credentials in the index. A folder key begins with a slash, which cannot
// occur in a filename. Changing folders also changes the scope of every key.
QString Provider::key(const QString &name) const
{
    const auto scope = account_.provider + QChar(0) + account_.identity + QChar(0)
        + account_.folder + QChar(0) + name;
    return "cloud/identifiers/" + QString::fromLatin1(
        QCryptographicHash::hash(scope.toUtf8(), QCryptographicHash::Sha256).toHex());
}

QString Provider::storedId(const QString &name) const
{
    if (settings_.isEmpty()) return {};
    return QSettings(settings_, QSettings::IniFormat).value(key(name)).toString();
}

void Provider::rememberId(const QString &name, const QString &id)
{
    if (settings_.isEmpty()) return;
    QSettings local(settings_, QSettings::IniFormat);
    const auto field = key(name);
    if (local.value(field).toString() != id) local.setValue(field, id);
}

// An identifier can outlive a rename, move or deletion. Verify the name and
// parent before using an identifier from a previous session.
bool Provider::inspect(const QString &id, const QString &parent, const QString &name, Item &item)
{
    if (!safe(id)) return false;
    if (google()) {
        static const QRegularExpression allowed(R"(\A[A-Za-z0-9_-]+\z)");
        if (!allowed.match(id).hasMatch()) return false;
        QByteArray result;
        auto expected = parent;
        if (parent == "root") {
            if (!googleRequest("GET", "files/root?fields=id", result)) return false;
            expected = QJsonDocument::fromJson(result).object().value("id").toString();
            if (expected.isEmpty()) return false;
        }
        if (!googleRequest("GET", "files/" + id +
                "?fields=id,name,parents,trashed,mimeType,size,modifiedTime,version", result)) return false;
        const auto node = QJsonDocument::fromJson(result).object();
        if (node["trashed"].toBool(true) || !node["parents"].toArray().contains(expected)
            || !googleItem(node, item)) return false;
    } else {
        QJsonDocument result;
        if (!proton({"filesystem", "info", "/my-files/" + id}, result)) return false;
        const auto node = result.object();
        if (node["parentUid"].toString() != (parent.isEmpty() ? account_.identity : parent)
            || !node["trashTime"].toString().isEmpty()) return false;
        item = protonItem(node);
    }
    return item.id == id && item.entry.name == name;
}

void Provider::index(const QList<Item> &items, const QStringList &names)
{
    if (names.isEmpty()) {
        known_.clear();
        duplicates_.clear();
        listed_ = true;
    } else {
        for (const auto &name : names) {
            known_[name] = {};
            duplicates_.remove(name);
        }
    }
    for (const auto &item : items) {
        const auto &name = item.entry.name;
        if (!safe(name)) continue;
        if (!known_.value(name).id.isEmpty()) duplicates_.insert(name);
        known_[name] = item;
    }
}

bool Provider::list(QList<Entry> &entries)
{
    entries.clear();
    if (!hasFolder()) return fail("Connect to a manuscript folder first.");
    QList<Item> items;
    if (!children(folderId_, items)) return false;
    index(items);
    for (const auto &item : items) {
        if (!safe(item.entry.name)) continue;
        entries.append(item.blocked ? Entry{item.entry.name, -1, {}, {}} : item.entry);
    }
    return true;
}

bool Provider::lookup(const QStringList &names, QList<Entry> &entries, Lookup mode)
{
    entries.clear();
    if (!hasFolder()) return fail("Connect to a manuscript folder first.");
    QStringList missing;
    for (const auto &name : names) {
        if (!safe(name)) return fail("Enter a filename without a folder path.");
        if (mode == Lookup::Known && (listed_ || known_.contains(name))) continue;
        if (mode != Lookup::CheckNames) {
            const auto cached = known_.value(name);
            const auto id = cached.id.isEmpty() ? storedId(name) : cached.id;
            // A previous opening also tells us which optional companions were absent.
            if (id == "/" && mode == Lookup::Known) continue;
            if (!id.isEmpty() && id != "/") {
                Item item;
                if (inspect(id, folderId_, name, item)) {
                    known_[name] = item;
                    duplicates_.remove(name);
                    continue;
                }
                if (cancelled()) return fail("The transfer was canceled.");
                error_.clear();
            }
        }
        missing << name;
    }
    if (!missing.isEmpty()) {
        if (google()) {
            while (!missing.isEmpty()) {
                const auto group = missing.mid(0, 10);
                missing.remove(0, group.size());
                QList<Item> items;
                if (!googleChildren(folderId_, items, group)) return false;
                index(items, group);
            }
        } else {
            // Proton has no exact-name query for a group of optional files.
            // One discovery covers the entire group and all its pictures.
            QList<Item> items;
            if (!children(folderId_, items)) return false;
            index(items);
        }
    }
    for (const auto &name : names) {
        if (duplicates_.contains(name)) return fail("Several items have the name “" + name + "”. Rename one on the drive.");
        const auto item = known_.value(name);
        if (!item.id.isEmpty()) {
            entries.append(item.blocked ? Entry{name, -1, {}, {}} : item.entry);
            if (!item.blocked) rememberId(name, item.id);
        } else if (names.size() > 1 && name != names.last() && names.last().endsWith(".pretty.txt", Qt::CaseInsensitive)) {
            rememberId(name, "/");
        }
    }
    return true;
}

bool Provider::findFile(const QString &name, Item &file)
{
    QList<Entry> entries;
    if (!lookup({name}, entries)) return false;
    file = known_.value(name);
    if (file.blocked) return fail("The name “" + name + "” belongs to a folder or an unsupported document.");
    return true;
}
}
