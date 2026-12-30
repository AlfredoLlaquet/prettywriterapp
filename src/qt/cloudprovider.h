#pragma once
#include <QDateTime>
#include <QHash>
#include <QSet>
#include <QJsonDocument>
#include <QProcessEnvironment>
#include <QStringList>
#include <QList>
#include <QString>
#include <functional>
#include <utility>

namespace Cloud {
struct Account {
    QString provider; // "Google Drive" or "Proton Drive"
    QString folder;   // relative to the drive root, no leading slash
    QString identity; // stable provider account identifier
    QString email;
    QString space;    // formatted free space if available
};
struct Entry {
    QString name;
    qint64 size = 0;
    QDateTime modified;
    QString revision; // empty for a reserved name that cannot be opened or replaced
};
class Provider {
public:
    explicit Provider(const Account &account, const QString &settings = {})
        : settings_(settings), account_(account) {}
    virtual ~Provider() = default;
    bool resumeSession(const Account &account);
    void setCancellationCheck(std::function<bool()> check) { cancelled_ = std::move(check); }
    // Sign in only when interactive. Otherwise verify the expected account.
    // On success populate account(), report whether the folder exists.
    bool connectDrive(bool interactive, bool &folderExists);
    bool createFolder();
    bool list(QList<Entry> &entries);
    enum class Lookup { Known, Refresh, CheckNames };
    bool lookup(const QStringList &names, QList<Entry> &entries, Lookup mode = Lookup::Known);
    bool downloadGroup(const QStringList &names, const QString &directory);
    bool download(const QString &name, const QString &localPath);
    // An empty revision requires a new file. For an existing file use the
    // target established when the writer opened it or approved replacement.
    QString revision(const QString &name) const { return known_.value(name).entry.revision; }
    bool upload(const QString &name, const QString &localPath, const QString &expectedRevision);
    enum class CopyResult { Copied, Changed, Failed };
    CopyResult copyBackup(const QString &name, const QString &revision, const QString &backup);
    bool trash(const QString &name, const QString &expectedRevision);
    bool hasFolder() const { return !folderId_.isEmpty(); }
    Account account() const { return account_; }
    QString error() const { return error_; }
private:
    struct Item {
        Entry entry;
        QString id;
        bool folder = false;
        bool blocked = false;
    };
    bool cancelled() const;
    std::function<bool()> cancelled_;
    bool fail(const QString &message) { error_ = message; return false; }
    bool google() const { return account_.provider == "Google Drive"; }
    bool verifyIdentity(const QString &identity);
    bool resolveFolder(bool create, bool &exists);
    bool children(const QString &id, QList<Item> &items, const QString &name = {});
    Item protonItem(const QJsonObject &node) const;
    bool googleItem(const QJsonObject &node, Item &item);
    bool inspect(const QString &id, const QString &parent, const QString &name, Item &item);
    QString key(const QString &name) const;
    QString storedId(const QString &name) const;
    void rememberId(const QString &name, const QString &id);
    void index(const QList<Item> &items, const QStringList &names = {});
    bool findFile(const QString &name, Item &file);
    bool runTool(const QStringList &arguments, QByteArray &output, bool login = false,
                 const QProcessEnvironment &environment = QProcessEnvironment::systemEnvironment());
    bool proton(QStringList arguments, QJsonDocument &result, bool login = false);
    bool googleSignIn(bool interactive);
    bool rcloneSignIn(const QString &session, bool interactive);
    bool desktopSignIn(const QString &clientFile, const QString &session, bool interactive);
    bool browserGrant(const QString &client, QByteArray &grant);
    static bool savePrivateFile(const QString &path, const QByteArray &data);
    bool googleChildren(const QString &id, QList<Item> &items, const QStringList &names);
    bool googleCreate(const QString &parent, const QString &name, QString &id);
    bool googleUpload(const QString &id, const QString &name, const QString &path);
    virtual bool googleRequest(const QByteArray &method, const QString &path, QByteArray &result,
                       const QByteArray &body = {}, const QByteArray &contentType = "application/json");
    QString settings_;
    QHash<QString, Item> known_;
    QSet<QString> duplicates_;
    bool listed_ = false;
    qint64 refreshAt_ = 0;
    QString tool_;
    QString folderId_;
    QByteArray googleToken_;
    Account account_;
    QString error_;
};
}
