#include <memory>
#include <QEventLoop>
#include <QElapsedTimer>
#include "cloudstorage.h"
#include "cloudpreferences.h"
#include "preferences.h"
#include <QApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QLocale>
#include <QMessageBox>
#include <QPointer>
#include <QProgressDialog>
#include <QSaveFile>
#include <QSet>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QThreadPool>
#include <QTimer>
#include <QUuid>
#include <atomic>

namespace Cloud {
Account current(Preferences &prefs)
{
    auto get = [&](const QString &field) { return prefs.settings().value("cloud/" + field).toString(); };
    return {get("provider"), get("folder"), get("identity"), get("email"), get("space")};
}

bool connected(Preferences &prefs)
{
    return prefs.settings().value("cloud/connected").toBool() && !current(prefs).identity.isEmpty();
}

namespace {
QHash<QString, QString> messages, backupMessages;
QString backupFolder(const QString &path) { return directory(path) + "/.pw-backups"; }
using Job = std::function<bool(Provider &, QString &)>;
using Done = std::function<void(const Account &, const QString &)>;
QString pending(const QString &path) { return directory(path) + "/.pw-pending"; }

QString fingerprint(const QByteArray &bytes)
{
    return QString::fromLatin1(QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex());
}

bool belongs(const QJsonObject &record, const Account &a)
{
    return record["provider"].toString() == a.provider && record["identity"].toString() == a.identity
        && record["folder"].toString() == a.folder;
}

// One worker keeps session refreshes and conditional writes in order. Only
// values cross the thread boundary. The editor owns the settings and windows.
class Transfers final : public QObject {
public:
    explicit Transfers(Preferences &p) : QObject(&p.settings()), prefs(p)
    {
        transfers.setMaxThreadCount(1);
        auto *retry = new QTimer(this);
        connect(retry, &QTimer::timeout, this, [this] { resume(); });
        retry->start(60000);
        auto *watch = new QTimer(this);
        connect(watch, &QTimer::timeout, this, [this] { settingsChanged(); });
        watch->start(2500);
    }

    ~Transfers() override
    {
        ++generation;
        transfers.clear();
        transfers.waitForDone();
    }

    void post(Account account, Job work, Done done, bool interactive = false, bool allowMissing = false, std::shared_ptr<std::atomic_bool> canceled = {})
    {
        const auto token = generation.load();
        transfers.start([this, token, account, work, done, interactive, allowMissing, canceled] {
            QString error;
            Provider drive(account);
            drive.setCancellationCheck([this, token, canceled] {
                return generation.load() != token || (canceled && canceled->load());
            });
            bool exists = false;
            if (token != generation.load()) error = tr("The drive was disconnected.");
            else if (!drive.connectDrive(interactive, exists)) error = drive.error();
            else if (!exists && !allowMissing) error = tr("The folder is missing. Reconnect to choose or create a folder.");
            else if (token != generation.load()) error = tr("The drive was disconnected.");
            else if (!work(drive, error) && error.isEmpty()) error = drive.error().isEmpty()
                    ? tr("Could not complete the transfer. Try again.") : drive.error();
            QMetaObject::invokeMethod(this, [this, token, done, details = drive.account(), error] {
                done(details, token == generation.load() ? error : tr("The drive was disconnected."));
            }, Qt::QueuedConnection);
        });
    }

    void notify()
    {
        for (auto it = observers.begin(); it != observers.end();) {
            if (!it->first) it = observers.erase(it);
            else { it->second(); ++it; }
        }
    }

    void copyBackup(const QString &path, const QString &name)
    {
        const auto ticket = backupFolder(path) + "/" + name;
        if (copying.contains(ticket)) return;
        const auto owner = current(prefs);
        const auto record = readRecord(path);
        if (!connected(prefs) || !belongs(record, owner)) {
            backupMessages[path] = tr("Backup saved locally. Reconnect the original drive to copy the manuscript there.");
            notify();
            return;
        }
        QFile marker(ticket);
        if (!marker.open(QIODevice::ReadOnly)) return;
        const auto revision = QString::fromUtf8(marker.readAll());
        const auto source = QFileInfo(path).fileName();
        copying.insert(ticket);
        backupMessages[path] = tr("Backing up %1 on %2…").arg(source, owner.provider);
        notify();
        post(owner, [source, revision, name, ticket](Provider &drive, QString &error) {
            const auto result = drive.copyBackup(source, revision, name);
            if (result == Provider::CopyResult::Failed) {
                error = tr("%1 Pretty Writer will retry the backup.").arg(drive.error());
                return false;
            }
            if (!QFile::remove(ticket)) {
                error = tr("Could not clear the backup request for %1. Check the drive.").arg(name);
                return false;
            }
            return result == Provider::CopyResult::Copied;
        }, [this, path, ticket, name](const Account &details, const QString &error) {
            copying.remove(ticket);
            if (error.isEmpty()) {
                const auto confirmation = tr("Created %1 on %2.").arg(name, details.provider);
                backupMessages[path] = confirmation;
                QTimer::singleShot(4500, this, [this, path, confirmation] {
                    if (backupMessages.value(path) == confirmation) { backupMessages.remove(path); notify(); }
                });
            } else {
                backupMessages[path] = tr("Local backup kept. %1").arg(error);
                prefs.settings().setValue("cloud/status", backupMessages[path]);
            }
            notify();
        });
    }

    void send(const QString &path)
    {
        if (sending.contains(path)) return;
        QFile marker(pending(path));
        if (!marker.open(QIODevice::ReadOnly)) return;
        const auto ticket = marker.readAll();
        const auto owner = current(prefs);
        if (!connected(prefs) || !belongs(readRecord(path), owner)) {
            messages[path] = tr("Saved on this computer. Reconnect the original drive to finish uploading.");
            notify();
            return;
        }
        QFile conflict(directory(path) + "/.pw-conflict");
        if (conflict.open(QIODevice::ReadOnly)) {
            messages[path] = QString::fromUtf8(conflict.readAll());
            notify();
            return;
        }
        sending.insert(path);
        messages[path] = tr("Uploading %1 to %2…").arg(QFileInfo(path).fileName(), owner.provider);
        notify();
        post(owner, [path](Provider &drive, QString &error) { return sendCopy(drive, path, error); },
             [this, path, ticket](const Account &details, const QString &error) {
            sending.remove(path);
            QFile marker(pending(path));
            const bool latest = marker.open(QIODevice::ReadOnly) && marker.readAll() == ticket;
            marker.close();
            if (error.isEmpty() && latest && marker.remove()) {
                messages[path] = tr("Saved %1 to %2.").arg(QFileInfo(path).fileName(), details.provider);
                prefs.settings().setValue("cloud/status", tr("Connected"));
                QTimer::singleShot(4500, this, [this, path] {
                    if (!QFileInfo::exists(pending(path))) { messages.remove(path); notify(); }
                });
            } else if (!latest && QFileInfo::exists(pending(path))) {
                send(path);
                return;
            } else {
                messages[path] = tr("%1 is saved on this computer. %2").arg(QFileInfo(path).fileName(),
                    error.isEmpty() ? tr("Could not clear the pending upload.") : error);
                if (connected(prefs)) prefs.settings().setValue("cloud/status", messages[path]);
            }
            notify();
        });
    }

    void resume()
    {
        if (!connected(prefs)) return;
        const auto account = current(prefs);
        for (const auto &folder : QDir(root()).entryList(QDir::Dirs | QDir::NoDotAndDotDot | QDir::NoSymLinks)) {
            const QString dir = root() + folder + "/";
            const bool upload = QFileInfo::exists(dir + ".pw-pending");
            const QDir backups(dir + ".pw-backups");
            const auto waiting = backups.entryList(QDir::Files | QDir::NoSymLinks);
            if (!upload && waiting.isEmpty()) continue;
            const auto record = readRecord(dir + "entry");
            const auto name = record["name"].toString();
            if (!validName(name) || !belongs(record, account)) continue;
            for (const auto &backup : waiting)
                if (backup.startsWith(name + ".") && backup.endsWith(".bak")) copyBackup(dir + name, backup);
            if (upload) send(dir + name);
        }
    }

    void settingsChanged()
    {
        auto &s = prefs.settings();
        if (syncing || !connected(prefs) || s.value("cloud/busy").toBool()
            || !s.value("cloud/saveSettings").toBool() || prefs.isEditing()) return;
        const auto local = portableSettings(s);
        const auto account = current(prefs);
        const auto key = "cloud/settingsHash/" + fingerprint((account.provider + QChar(0)
            + account.identity + QChar(0) + account.folder).toUtf8());
        const auto previous = s.value(key).toString();
        if (!initial && previous == fingerprint(local)) return;
        if (retryAfter > QDateTime::currentMSecsSinceEpoch()) return;
        syncing = true;
        const auto incoming = std::make_shared<QByteArray>();
        post(account, [local, previous, incoming](Provider &drive, QString &error) {
            QList<Entry> entries;
            if (!drive.list(entries)) return false;
            const QString name = "Pretty Writer Settings.json";
            QString revision;
            for (const auto &entry : entries) if (entry.name == name) {
                if (!revision.isEmpty() || entry.size > 4 * 1024 * 1024 || entry.revision.isEmpty()) {
                    error = tr("Check the size and name of Pretty Writer Settings.json on your drive.");
                    return false;
                }
                revision = entry.revision;
            }
            QTemporaryDir temp;
            if (!temp.isValid()) { error = temp.errorString(); return false; }
            const auto file = temp.filePath(name);
            if (!revision.isEmpty()) {
                if (!drive.download(name, file)) return false;
                QFile input(file);
                if (!input.open(QIODevice::ReadOnly)) { error = input.errorString(); return false; }
                const auto bytes = input.readAll();
                if (local == bytes) return true;
                if (previous.isEmpty() || previous == fingerprint(local)) {
                    if (bytes.isEmpty()) { error = tr("The settings on the drive are empty."); return false; }
                    *incoming = bytes;
                    return true;
                }
                if (previous != fingerprint(bytes)) {
                    error = tr("Settings changed on both computers. Local preferences were kept. Turn cloud settings off and on to use the drive copy.");
                    return false;
                }
            }
            QSaveFile output(file);
            if (!output.open(QIODevice::WriteOnly) || output.write(local) != local.size() || !output.commit()) {
                error = output.errorString(); return false;
            }
            return drive.upload(name, file, revision);
        }, [this, incoming, key, local](const Account &, QString error) {
            syncing = false;
            auto &s = prefs.settings();
            if (!connected(prefs) || !s.value("cloud/saveSettings").toBool()) return;
            if (error.isEmpty() && !incoming->isEmpty()) {
                if (prefs.isEditing() || portableSettings(s) != local) return;
                if (!applyPortableSettings(prefs, *incoming)) error = tr("Pretty Writer could not read the settings on the drive.");
            }
            if (!error.isEmpty()) {
                retryAfter = QDateTime::currentMSecsSinceEpoch() + 60000;
                s.setValue("cloud/status", error);
                return;
            }
            s.setValue(key, fingerprint(incoming->isEmpty() ? local : portableSettings(s)));
            s.sync();
            initial = false;
        });
    }

    Preferences &prefs;
    QThreadPool transfers;
    std::atomic<int> generation{0};
    QSet<QString> sending, copying;
    QList<std::pair<QPointer<QObject>, std::function<void()>>> observers;
    bool initial = true, syncing = false;
    qint64 retryAfter = 0;
};

Transfers &manager(Preferences &prefs)
{
    for (auto *child : prefs.settings().children())
        if (auto *existing = dynamic_cast<Transfers *>(child)) return *existing;
    return *new Transfers(prefs);
}

void establish(Preferences &prefs, QWidget *parent, Account account, bool interactive, bool create)
{
    auto &s = prefs.settings();
    s.setValue("cloud/busy", true);
    s.setValue("cloud/status", QObject::tr("Connecting to %1…").arg(account.provider));
    auto missing = std::make_shared<bool>(false);
    auto &jobs = manager(prefs);
    const auto token = jobs.generation.load();
    jobs.post(account, [missing, create](Provider &drive, QString &) {
        if (create) return drive.createFolder();
        // Existence was checked when the worker connected.
        *missing = !drive.hasFolder();
        return true;
    }, [&prefs, parent = QPointer<QWidget>(parent), interactive, missing, token](const Account &a, const QString &error) {
        auto &s = prefs.settings();
        auto &jobs = manager(prefs);
        if (jobs.generation.load() != token) return;
        s.setValue("cloud/busy", false);
        if (!error.isEmpty()) {
            s.setValue("cloud/status", QObject::tr("Connection failed. %1").arg(error));
            if (interactive) s.setValue("cloud/connected", false);
            else QTimer::singleShot(60000, &jobs, [&prefs, token] {
                if (connected(prefs) && manager(prefs).generation.load() == token)
                    establish(prefs, nullptr, current(prefs), false, false);
            });
            return;
        }
        if (*missing) {
            if (interactive && parent && QMessageBox::question(parent, QObject::tr("Create folder"),
                QObject::tr("Create “%1” on %2?").arg(a.folder, a.provider), QMessageBox::Yes | QMessageBox::Cancel,
                QMessageBox::Yes) == QMessageBox::Yes) {
                establish(prefs, parent, a, false, true);
            } else s.setValue("cloud/status", QObject::tr("The folder is missing. Connect again to create it."));
            return;
        }
        s.setValue("cloud/provider", a.provider);
        s.setValue("cloud/folder", a.folder);
        s.setValue("cloud/identity", a.identity);
        s.setValue("cloud/email", a.email);
        s.setValue("cloud/space", a.space);
        s.setValue("cloud/lastConnection", QLocale().toString(QDateTime::currentDateTime(), QLocale::ShortFormat));
        s.setValue("cloud/status", QObject::tr("Connected"));
        s.setValue("cloud/connected", true);
        s.sync();
        jobs.initial = true;
        jobs.retryAfter = 0;
        jobs.resume();
        jobs.settingsChanged();
    }, interactive, true);
}
}

QString message(const QString &path)
{
    const auto upload = messages.value(path);
    const auto backup = backupMessages.value(path);
    if (backup.isEmpty()) return upload;
    return upload.isEmpty() ? backup : upload + " · " + backup;
}

void observe(Preferences &prefs, QObject *owner, std::function<void()> changed)
{
    manager(prefs).observers.append({QPointer<QObject>(owner), std::move(changed)});
}

void resolveConflict(const QString &path)
{
    // Save As succeeded. Retain the old working files for recovery but
    // release their name so Open can retrieve the other writer’s version.
    if (!QFileInfo::exists(directory(path) + "/.pw-conflict")) return;
    if (QFile::remove(pending(path))) messages.remove(path);
}

void finish(Preferences &prefs)
{
    if (!connected(prefs)) return;
    auto &jobs = manager(prefs);
    jobs.settingsChanged();
    QElapsedTimer clock;
    clock.start();
    // Give a final save time to finish. A slow or unreachable drive must
    // never prevent quitting. The durable queue will resume on startup.
    while ((!jobs.sending.isEmpty() || !jobs.copying.isEmpty() || jobs.syncing) && clock.elapsed() < 5000) {
        jobs.transfers.waitForDone(50);
        QCoreApplication::sendPostedEvents(&jobs, QEvent::MetaCall);
    }
}

void start(Preferences &prefs)
{
    // A shared installation can serve several accounts. Initialize each
    // account's own folder even when cloud storage has never been enabled.
    const auto base = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
    const QDir data(base + "/prettywriter");
    if (!QDir::isAbsolutePath(base) || !QDir().mkpath(data.path()) ||
        (!QFileInfo(data.filePath("tools")).isDir() &&
         !data.mkdir("tools", QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner))) {
        prefs.settings().setValue("cloud/status", QObject::tr("Could not create %1. Check the folder permissions.")
                                  .arg(QDir::toNativeSeparators(data.filePath("tools"))));
    }
    prefs.settings().setValue("cloud/busy", false);
    if (connected(prefs)) establish(prefs, nullptr, current(prefs), false, false);
}

void connectDrive(Preferences &prefs, QWidget *parent, QString provider, QString folder)
{
    establish(prefs, parent, {provider, folder, {}, {}, {}}, true, false);
}

void disconnectDrive(Preferences &prefs)
{
    ++manager(prefs).generation;
    auto &s = prefs.settings();
    s.setValue("cloud/connected", false);
    s.setValue("cloud/status", QObject::tr("Disconnected"));
    for (const auto *key : {"cloud/identity", "cloud/space", "cloud/email"}) s.remove(key);
    s.sync();
}

void syncPreferences(Preferences &prefs)
{
    auto &jobs = manager(prefs);
    jobs.initial = true;
    jobs.retryAfter = 0;
    if (!prefs.settings().value("cloud/saveSettings").toBool()) prefs.settings().remove("cloud/settingsHash");
    jobs.settingsChanged();
}

void backUpOnDrive(Preferences &prefs, const QString &path, const QString &localBackup)
{
    if (!isCloud(path) || !prefs.enabled("backup") || localBackup.isEmpty()) return;
    const auto record = readRecord(path);
    const auto source = QFileInfo(path).fileName();
    if (!record["manuscript"].toBool() || record["name"].toString() != source) return;
    const auto name = QFileInfo(localBackup).fileName();
    const auto revision = record["versions"].toObject().value(source).toString().toUtf8();
    auto &jobs = manager(prefs);
    QFile file(localBackup);
    if (revision.isEmpty() || !file.open(QIODevice::ReadOnly) ||
        fingerprint(file.readAll()) != record["uploaded"].toObject().value(source).toString() ||
        file.error() != QFile::NoError) {
        backupMessages[path] = QObject::tr("Backup saved locally. This version hasn’t been confirmed on the drive.");
        jobs.notify();
        return;
    }
    // Keep the original revision across restarts. A later save must never be
    // copied under the name of an earlier startup backup.
    QSaveFile marker(backupFolder(path) + "/" + name);
    if (!QDir().mkpath(backupFolder(path)) || !marker.open(QIODevice::WriteOnly) ||
        marker.write(revision) != revision.size() || !marker.commit()) {
        backupMessages[path] = QObject::tr("Backup saved locally. Could not queue the drive copy.");
        jobs.notify();
        return;
    }
    jobs.copyBackup(path, name);
}

void published(Preferences &prefs, const QString &path)
{
    if (!isCloud(path) || readRecord(path)["name"].toString() != QFileInfo(path).fileName()) return;
    auto &jobs = manager(prefs);
    QSaveFile marker(pending(path));
    const auto ticket = QUuid::createUuid().toByteArray();
    if (!marker.open(QIODevice::WriteOnly) || marker.write(ticket) != ticket.size() || !marker.commit()) {
        messages[path] = QObject::tr("Only the local copy was saved. Could not queue the upload. %1").arg(marker.errorString());
        jobs.notify();
        return;
    }
    rememberCopy(prefs, path);
    jobs.send(path);
}

std::function<void()> downloadManuscript(Preferences &prefs, const QString &path,
                                         std::function<void(bool, const QString &)> finished)
{
    const auto account = current(prefs);
    auto stopped = std::make_shared<std::atomic_bool>(false);
    manager(prefs).post(account, [path](Provider &drive, QString &error) {
        if (!belongs(readRecord(path), drive.account())) {
            error = QObject::tr("The drive or manuscript folder changed. Open the manuscript again.");
            return false;
        }
        return loadManuscript(drive, path, error);
    }, [stopped, finished](const Account &, const QString &error) {
        finished(!stopped->load() && error.isEmpty(), stopped->load() ? QString() : error);
    }, false, false, stopped);
    return [stopped] { stopped->store(true); };
}

bool runDialog(Preferences &prefs, QWidget *parent, const QString &title, const Job &work, bool *canceled)
{
    QProgressDialog dialog(title, QObject::tr("Cancel"), 0, 0, parent);
    dialog.setWindowTitle(current(prefs).provider);
    dialog.setWindowModality(Qt::ApplicationModal);
    dialog.setMinimumDuration(0);
    dialog.setAutoClose(false);
    QEventLoop loop;
    bool finished = false;
    auto stopped = std::make_shared<std::atomic_bool>(false);
    QString error;
    manager(prefs).post(current(prefs), work, [&](const Account &, const QString &problem) {
        error = problem;
        finished = true;
        loop.quit();
    }, false, false, stopped);
    QObject::connect(&dialog, &QProgressDialog::canceled, &loop, [&] {
        stopped->store(true);
        dialog.setLabelText(QObject::tr("Canceling…"));
        dialog.setCancelButton(nullptr);
        dialog.show();
    });
    dialog.show();
    while (!finished) loop.exec();
    dialog.hide();
    if (canceled) *canceled = stopped->load();
    if (stopped->load()) return false;
    if (!error.isEmpty()) {
        QMessageBox::warning(parent, title, error);
        return false;
    }
    return true;
}
}
