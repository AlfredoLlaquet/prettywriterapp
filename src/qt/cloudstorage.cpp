#include <memory>
#include <QEventLoop>
#include <QElapsedTimer>
#include <QCloseEvent>
#include <QDialog>
#include <QSystemTrayIcon>
#include <QMap>
#include <QLabel>
#include <QProgressBar>
#include <QVBoxLayout>
#include <QPlainTextEdit>
#include <QDialogButtonBox>
#include <QPushButton>
#include <QDesktopServices>
#include <QUrl>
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
QHash<QString, QString> messages, backupMessages, failures, backupFailures;
QString backupFolder(const QString &path) { return directory(path) + "/.pw-backups"; }
using Job = std::function<bool(Provider &, QString &)>;
using Done = std::function<void(const Account &, const QString &)>;
QString pending(const QString &path) { return directory(path) + "/.pw-pending"; }

QString fingerprint(const QByteArray &bytes)
{
    return QString::fromLatin1(QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex());
}

QByteArray manuscriptKey(const QJsonObject &record)
{
    QJsonObject identity;
    for (const auto *key : {"provider", "identity", "folder", "name"}) identity[key] = record.value(key);
    return QJsonDocument(identity).toJson(QJsonDocument::Compact);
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
        transfers.setExpiryTimeout(-1);
        auto *retry = new QTimer(this);
        connect(retry, &QTimer::timeout, this, [this] { if (!finishing) resume(); });
        retry->start(60000);
        auto *watch = new QTimer(this);
        connect(watch, &QTimer::timeout, this, [this] { if (!finishing) settingsChanged(); });
        watch->start(2500);
    }

    ~Transfers() override
    {
        ++generation;
        transfers.clear();
        transfers.waitForDone();
    }

    void post(Account account, Job work, Done done, bool interactive = false, bool allowMissing = false,
              std::shared_ptr<std::atomic_bool> canceled = {}, QString operation = {})
    {
        const auto token = generation.load();
        const int id = ++nextId;
        if (operation.isEmpty()) operation = tr("Contacting %1").arg(account.provider);
        queue[id] = operation + " — " + account.provider + " / " + account.folder;
        const auto settings = prefs.settings().fileName();
        transfers.start([this, token, account, settings, work, done, interactive, allowMissing, canceled, id] {
            running(id);
            QString error;
            auto stop = [this, token, canceled] {
                return generation.load() != token || (canceled && canceled->load());
            };
            // Only the serial worker touches the signed-in session and index.
            // A new connection or a switch of account discards the old state.
            if (session && !interactive && token == sessionGeneration && !stop()) {
                session->setCancellationCheck(stop);
                if (!session->resumeSession(account)) session.reset();
            } else if (!stop()) session.reset();
            const bool reuse = bool(session);
            if (!session) {
                session = std::make_unique<Provider>(account, settings);
                sessionGeneration = token;
            }
            auto &drive = *session;
            drive.setCancellationCheck(stop);
            bool exists = drive.hasFolder();
            if (stop()) error = tr("The transfer was canceled.");
            else if (!reuse && !drive.connectDrive(interactive, exists)) error = drive.error();
            else if (!exists && !allowMissing) error = tr("The folder is missing. Reconnect to choose or create a folder.");
            else if (token != generation.load()) error = tr("The drive was disconnected.");
            else if (!work(drive, error) && error.isEmpty()) error = drive.error().isEmpty()
                    ? tr("Could not complete the transfer. Try again.") : drive.error();
            QMetaObject::invokeMethod(this, [this, token, done, details = drive.account(), error, id] {
                queue.remove(id);
                detail.clear();
                done(details, token == generation.load() ? error : tr("The drive was disconnected."));
            }, Qt::QueuedConnection);
            if (!error.isEmpty() || !exists || stop()) session.reset();
        });
    }

    void notify()
    {
        for (auto it = observers.begin(); it != observers.end();) {
            if (!it->first) it = observers.erase(it);
            else { it->second(); ++it; }
        }
    }

    void running(int id)
    {
        QMetaObject::invokeMethod(this, [this, id] {
            activeJob = id;
            detail.clear();
        }, Qt::QueuedConnection);
    }

    QString activity() const
    {
        return queue.contains(activeJob) ? queue.value(activeJob) : queue.first();
    }

    Progress progress()
    {
        return [this](const QString &step) {
            QMetaObject::invokeMethod(this, [this, step] { detail = step; }, Qt::QueuedConnection);
        };
    }

    void report(const QString &text)
    {
        if (text.isEmpty()) return;
        auto &settings = prefs.settings();
        auto notes = settings.value("cloud/reports").toStringList();
        if (!notes.contains(text)) notes.append(text);
        settings.setValue("cloud/reports", notes);
        settings.sync();
        if (!finishing) QTimer::singleShot(0, this, [this] {
            if (!finishing && !QApplication::activeModalWidget() && QApplication::activeWindow())
                showReport(prefs, QApplication::activeWindow());
        });
    }

    void tidy(const QString &path, bool previous = false)
    {
        if (!previous && (!closing.contains(path) || sending.contains(path))) return;
        for (const auto &ticket : copying) if (ticket.startsWith(backupFolder(path) + "/")) return;
        closing.remove(path);
        owned.remove(path);
        retried.remove(path);
        forgetCopy(prefs, path);
        auto reason = problem(path);
        if (!reason.isEmpty() && QFileInfo::exists(pending(path)))
            reason = tr("The upload of %1 to %2 did not finish.").arg(QFileInfo(path).fileName(),
                readRecord(path)["provider"].toString());
        const bool emergency = unscheduled.remove(path) || QFileInfo::exists(pending(path));
        const bool preserveBackup = backupFailures.contains(path);
        if (emergency || !failures.value(path).isEmpty()) messages.remove(path);
        failures.remove(path);
        backupMessages.remove(path);
        backupFailures.remove(path);
        const auto owner = connected(prefs) ? current(prefs) : Account{};
        const int id = ++nextId;
        const auto ref = readRecord(path);
        const auto provider = ref["provider"].toString();
        const auto request = previous ? QByteArray{} : waiting.key(path);
        queue[id] = (previous ? tr("Checking earlier copies of %1") : tr("Finishing %1"))
                       .arg(QFileInfo(path).fileName()) + " — " + provider + " / " + ref["folder"].toString();
        transfers.start([this, id, path, owner, previous, emergency, preserveBackup, reason, request, step = progress()] {
            running(id);
            Retirement result;
            if (previous || emergency) result = retire(path, previous, owner, step);
            else {
                result.removed = clearTemporary(path);
                if (!result.removed) result.report = tr("Check %1. Pretty Writer found files it could not safely remove.").arg(directory(path));
            }
            QMetaObject::invokeMethod(this, [this, id, path, result, reason, preserveBackup, request, emergency] {
                if (!request.isEmpty()) {
                    if (emergency) unconfirmed[request] = result.report;
                    waiting.remove(request);
                }
                queue.remove(id);
                detail.clear();
                if (result.removed && prefs.settings().value("session/last-document").toUrl().toLocalFile() == path)
                    prefs.settings().remove("session/last-document");
                if (!result.localFile.isEmpty() && finishing) {
                    const QFileInfo saved(result.localFile);
                    emergencyFolders << (saved.isDir() ? saved.absoluteFilePath() : saved.absolutePath());
                }
                if (!result.report.isEmpty() || preserveBackup)
                    report((reason.isEmpty() ? QString() : reason + "\n") + result.report);
                notify();
            }, Qt::QueuedConnection);
        }, previous ? -1 : 0);
    }

    void copyBackup(const QString &path, const QString &name)
    {
        const auto ticket = backupFolder(path) + "/" + name;
        if (copying.contains(ticket)) return;
        const auto owner = current(prefs);
        const auto record = readRecord(path);
        if (!connected(prefs) || !belongs(record, owner)) {
            backupFailures[path] = tr("The startup backup could not be made. Reconnect the original drive.");
            backupMessages[path] = backupFailures[path];
            notify();
            return;
        }
        QFile marker(ticket);
        if (!marker.open(QIODevice::ReadOnly)) return;
        const auto revision = QString::fromUtf8(marker.readAll());
        const auto source = QFileInfo(path).fileName();
        copying.insert(ticket);
        backupFailures.remove(path);
        backupMessages[path] = tr("Backing up %1 on %2…").arg(source, owner.provider);
        notify();
        const auto original = directory(path) + "/" + name;
        const auto hash = record["uploaded"].toObject().value(source).toString();
        post(owner, [source, revision, name, ticket, original, hash](Provider &drive, QString &error) {
            if (drive.copyBackup(source, revision, name) != Provider::CopyResult::Copied) {
                error = drive.error();
                // The original may have changed, or a previous request may
                // have succeeded without a reply. Never overwrite a backup.
                QTemporaryDir check;
                if (!check.isValid()) return false;
                const auto received = check.filePath("backup");
                auto matches = [&](const QString &file) {
                    QFile input(file);
                    return input.open(QIODevice::ReadOnly) && fingerprint(input.readAll()) == hash
                        && input.error() == QFile::NoError;
                };
                if (!matches(original)) return false;
                QList<Entry> found;
                if (!drive.lookup({name}, found, Provider::Lookup::CheckNames)) return false;
                if (found.isEmpty()) {
                    if (!drive.upload(name, original, {})) return false;
                }
                if (!drive.download(name, received) || !matches(received)) return false;
                error.clear();
            }
            if (!QFile::remove(ticket)) {
                error = tr("Could not clear the backup request for %1. Check the drive.").arg(name);
                return false;
            }
            return true;
        }, [this, path, ticket, name](const Account &details, const QString &error) {
            copying.remove(ticket);
            if (error.isEmpty()) {
                const auto confirmation = tr("Created %1 on %2.").arg(name, details.provider);
                backupMessages[path] = confirmation;
                QTimer::singleShot(4500, this, [this, path, confirmation] {
                    if (backupMessages.value(path) == confirmation) { backupMessages.remove(path); notify(); }
                });
            } else {
                backupFailures[path] = tr("The drive did not confirm the startup backup. %1").arg(error);
                backupMessages[path] = backupFailures[path];
                prefs.settings().setValue("cloud/status", backupMessages[path]);
            }
            tidy(path);
            notify();
        }, false, false, {}, tr("Creating a backup of %1").arg(source));
    }

    void send(const QString &path)
    {
        if (sending.contains(path) || !owned.contains(path)) return;
        QFile marker(pending(path));
        if (!marker.open(QIODevice::ReadOnly)) return;
        const auto ticket = marker.readAll();
        const auto owner = current(prefs);
        if (!connected(prefs) || !belongs(readRecord(path), owner)) {
            failures[path] = messages[path] = tr("Upload paused. Reconnect the original drive or use Save As to save elsewhere.");
            notify();
            return;
        }
        QFile conflict(directory(path) + "/.pw-conflict");
        if (conflict.open(QIODevice::ReadOnly)) {
            failures[path] = messages[path] = QString::fromUtf8(conflict.readAll());
            notify();
            return;
        }
        sending.insert(path);
        failures.remove(path);
        messages[path] = tr("Uploading %1 to %2…").arg(QFileInfo(path).fileName(), owner.provider);
        notify();
        post(owner, [path, step = progress()](Provider &drive, QString &error) { return sendCopy(drive, path, error, step); },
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
                tidy(path);
                return;
            } else {
                const bool conflict = QFileInfo::exists(directory(path) + "/.pw-conflict");
                failures[path] = messages[path] = conflict ? error :
                    tr("Upload of %1 to %2 is unconfirmed. %3 Use Save As to save elsewhere.").arg(
                        QFileInfo(path).fileName(), details.provider,
                        error.isEmpty() ? tr("Could not clear the pending upload.") : error);
                if (connected(prefs)) prefs.settings().setValue("cloud/status", messages[path]);
            }
            if (closing.contains(path) && !error.isEmpty() && !retried.contains(path)) {
                retried.insert(path);
                send(path);
            }
            tidy(path);
            notify();
        }, false, false, {}, tr("Uploading %1").arg(QFileInfo(path).fileName()));
    }

    void resume()
    {
        if (!connected(prefs)) return;
        const auto account = current(prefs);
        // Old working folders are checked separately. They must never be
        // replayed as current uploads when the account reconnects.
        const auto active = owned;
        for (const auto &path : active) {
            if (closing.contains(path)) continue;
            const QString dir = directory(path) + "/";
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
        post(account, [local, previous, incoming, reading = initial](Provider &drive, QString &error) {
            QList<Entry> entries;
            const QString name = "Pretty Writer Settings.json";
            if (!drive.lookup({name}, entries, reading ? Provider::Lookup::Refresh : Provider::Lookup::Known))
                return false;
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
            if (reading && !revision.isEmpty() && (previous.isEmpty() || previous == fingerprint(local))) {
                if (!drive.download(name, file)) return false;
                QFile input(file);
                if (!input.open(QIODevice::ReadOnly)) { error = input.errorString(); return false; }
                const auto bytes = input.readAll();
                if (local == bytes) return true;
                if (bytes.isEmpty()) { error = tr("The settings on the drive are empty."); return false; }
                *incoming = bytes;
                return true;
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
                if (finishing) report(tr("Could not save your settings on the drive. %1").arg(error));
                return;
            }
            s.setValue(key, fingerprint(incoming->isEmpty() ? local : portableSettings(s)));
            s.sync();
            initial = false;
        }, false, false, {}, tr("Checking Pretty Writer settings"));
    }

    Preferences &prefs;
    QThreadPool transfers;
    std::unique_ptr<Provider> session;
    int sessionGeneration = -1;
    std::atomic<int> generation{0};
    QSet<QString> sending, copying, owned, closing, retried, unscheduled;
    QHash<QByteArray, QString> waiting, unconfirmed;
    QMap<int, QString> queue;
    int nextId = 0, activeJob = 0;
    QStringList emergencyFolders;
    QString detail;
    bool finishing = false;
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
        if (jobs.generation.load() != token || jobs.finishing) return;
        s.setValue("cloud/busy", false);
        if (!error.isEmpty()) {
            s.setValue("cloud/status", QObject::tr("Connection failed. %1").arg(error));
            if (interactive) s.setValue("cloud/connected", false);
            else QTimer::singleShot(60000, &jobs, [&prefs, token] {
                if (connected(prefs) && !manager(prefs).finishing && manager(prefs).generation.load() == token)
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
    // Save As wrote the entire group to a different destination. A pending
    // request for this conflicted name must not replace the drive version.
    if (!QFileInfo::exists(directory(path) + "/.pw-conflict")) return;
    if (QFile::remove(pending(path))) {
        messages.remove(path);
        failures.remove(path);
    }
}

QString problem(const QString &path)
{
    QStringList problems;
    if (failures.contains(path)) problems << failures[path];
    if (backupFailures.contains(path)) problems << backupFailures[path];
    return problems.join('\n');
}

void track(Preferences &prefs, const QString &path)
{
    manager(prefs).owned.insert(path);
}

void retirePrevious(Preferences &prefs, const QStringList &paths)
{
    auto &jobs = manager(prefs);
    prefs.settings().remove("cloud/copies");
    for (const auto &path : paths)
        if (!jobs.owned.contains(path)) jobs.tidy(path, true);
}

void release(Preferences &prefs, const QString &path)
{
    if (path.isEmpty() || !path.startsWith(root())) return;
    auto &jobs = manager(prefs);
    if (!jobs.owned.contains(path) || jobs.closing.contains(path)) return;
    jobs.closing.insert(path);
    forgetCopy(prefs, path);
    if (jobs.sending.contains(path) || jobs.unscheduled.contains(path) || QFileInfo::exists(pending(path)))
        jobs.waiting[manuscriptKey(readRecord(path))] = path;
    if (QFileInfo::exists(pending(path)) && !jobs.sending.contains(path)) {
        jobs.retried.insert(path);
        jobs.send(path);
    }
    jobs.tidy(path);
}

void showReport(Preferences &prefs, QWidget *parent)
{
    auto &s = prefs.settings();
    const auto messages = s.value("cloud/reports").toStringList();
    if (messages.isEmpty() || !parent) return;
    const auto window = parent->window();
    auto *dialog = window->findChild<QDialog *>("cloudReport");
    if (!dialog) {
        dialog = new QDialog(window);
        dialog->setObjectName("cloudReport");
        dialog->setWindowTitle(QObject::tr("Where Pretty Writer saved your files"));
        dialog->setAttribute(Qt::WA_DeleteOnClose);
        auto *layout = new QVBoxLayout(dialog);
        auto *body = new QPlainTextEdit(dialog);
        body->setObjectName("savedFiles");
        body->setReadOnly(true);
        layout->addWidget(body);
        auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close, dialog);
        layout->addWidget(buttons);
        QObject::connect(buttons, &QDialogButtonBox::rejected, dialog, &QDialog::accept);
        QObject::connect(dialog, &QDialog::accepted, &s, [&s, body] {
            if (s.value("cloud/reports").toStringList().join("\n\n") == body->toPlainText())
                s.remove("cloud/reports");
        });
        dialog->resize(580, 280);
    }
    dialog->findChild<QPlainTextEdit *>("savedFiles")->setPlainText(messages.join("\n\n"));
    dialog->show();
    dialog->raise();
}

namespace {
class FinishingWindow final : public QWidget {
public:
    FinishingWindow() : QWidget(nullptr, Qt::Dialog | Qt::CustomizeWindowHint | Qt::WindowTitleHint)
    {
        setObjectName("finishingCloudTransfers");
        setAttribute(Qt::WA_QuitOnClose, false);
        setWindowTitle(tr("Closing Pretty Writer"));
        setWindowModality(Qt::ApplicationModal);
        auto *layout = new QVBoxLayout(this);
        layout->setContentsMargins(24, 20, 24, 20);
        layout->setSpacing(12);
        auto *heading = new QLabel(tr("Finishing your cloud transfers"), this);
        auto font = heading->font();
        font.setBold(true);
        heading->setFont(font);
        layout->addWidget(heading);
        for (auto *label : {&activity, &counts}) {
            label->setTextFormat(Qt::PlainText);
            label->setWordWrap(true);
            layout->addWidget(label);
        }
        layout->addWidget(&bar);
        auto *note = new QLabel(tr("Pretty Writer will close automatically when it has finished."), this);
        note->setWordWrap(true);
        layout->addWidget(note);
        setFixedWidth(490);
    }
    void updateStatus(const Transfers &jobs, int elapsed)
    {
        if (jobs.queue.isEmpty()) return;
        const auto task = jobs.activity();
        activity.setText(task + (jobs.detail.isEmpty() || task.startsWith(jobs.detail + " — ")
            ? QString() : "\n" + jobs.detail));
        counts.setText(tr("Operations remaining: %1     Time elapsed: %2 min %3 sec")
            .arg(jobs.queue.size()).arg(elapsed / 60).arg(elapsed % 60));
        bar.setRange(0, 0);
        adjustSize();
    }
protected:
    void closeEvent(QCloseEvent *event) override { event->ignore(); }
private:
    QLabel activity, counts;
    QProgressBar bar;
};
}

void finish(Preferences &prefs, bool exiting)
{
    auto &jobs = manager(prefs);
    if (jobs.finishing) return;
    jobs.finishing = true;
    jobs.settingsChanged();
    if (exiting) {
        const auto files = jobs.owned;
        for (const auto &path : files) release(prefs, path);
    }
    QElapsedTimer clock;
    clock.start();
    // Waiting includes completion callbacks. They can enqueue a newer save
    // or an ordinary copy after a failed transfer.
    if (!jobs.queue.isEmpty()) {
        FinishingWindow window;
        window.updateStatus(jobs, 0);
        window.show();
        int elapsed = -1;
        QString lastStep;
        while (!jobs.queue.isEmpty()) {
            const int seconds = int(clock.elapsed() / 1000);
            const auto step = jobs.activity() + jobs.detail;
            if (seconds != elapsed || step != lastStep) {
                window.updateStatus(jobs, seconds);
                elapsed = seconds;
                lastStep = step;
            }
            // Qt may have already stopped the main event loop. Keep painting
            // and deliver worker replies without admitting another edit.
            QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
            jobs.transfers.waitForDone(25);
        }
    }
    if (!exiting) { jobs.finishing = false; jobs.emergencyFolders.clear(); return; }
    const auto notes = prefs.settings().value("cloud/reports").toStringList();
    if (!notes.isEmpty() && QSystemTrayIcon::isSystemTrayAvailable()) {
        QSystemTrayIcon tray(QApplication::windowIcon());
        tray.show();
        tray.showMessage(QObject::tr("Pretty Writer — check your files"), notes.join("\n\n"),
                         QSystemTrayIcon::Warning);
        QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
    }
    // A desktop may have no notification area. Reveal the saved files
    // without holding the editor open for an acknowledgment.
    if (!jobs.emergencyFolders.isEmpty()) {
        const auto first = jobs.emergencyFolders.first();
        const auto dir = jobs.emergencyFolders.size() == 1 ? first : QFileInfo(first).absolutePath();
        QDesktopServices::openUrl(QUrl::fromLocalFile(dir));
    }
    prefs.settings().sync();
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
        backupFailures[path] = backupMessages[path] = QObject::tr("The drive has not confirmed this version. The startup backup is temporary.");
        jobs.notify();
        return;
    }
    // Never use a later revision for the startup backup.
    QSaveFile marker(backupFolder(path) + "/" + name);
    if (!QDir().mkpath(backupFolder(path)) || !marker.open(QIODevice::WriteOnly) ||
        marker.write(revision) != revision.size() || !marker.commit()) {
        backupFailures[path] = backupMessages[path] = QObject::tr("Could not request the startup backup on the drive.");
        jobs.notify();
        return;
    }
    jobs.copyBackup(path, name);
}

void published(Preferences &prefs, const QString &path)
{
    if (!isCloud(path) || readRecord(path)["name"].toString() != QFileInfo(path).fileName()) return;
    auto &jobs = manager(prefs);
    jobs.owned.insert(path);
    QSaveFile marker(pending(path));
    const auto ticket = QUuid::createUuid().toByteArray();
    if (!marker.open(QIODevice::WriteOnly) || marker.write(ticket) != ticket.size() || !marker.commit()) {
        jobs.unscheduled.insert(path);
        failures[path] = messages[path] = QObject::tr("Could not start the upload. %1 Use Save As to keep your edits.").arg(marker.errorString());
        jobs.notify();
        return;
    }
    jobs.unscheduled.remove(path);
    rememberCopy(prefs, path);
    jobs.send(path);
}

void OpenProgress::show(QWidget *parent, const QString &provider, const QString &message)
{
    if (!window) {
        window = std::make_unique<QProgressDialog>(QString(), QObject::tr("Cancel"), 0, 0, parent);
        window->setObjectName("cloudProgress");
        window->setAttribute(Qt::WA_QuitOnClose, false);
        window->setWindowModality(Qt::ApplicationModal);
        window->setMinimumDuration(0);
        window->setAutoClose(false);
        if (auto *label = window->findChild<QLabel *>()) label->setTextFormat(Qt::PlainText);
        QObject::connect(window.get(), &QProgressDialog::canceled, window.get(), [this] {
            stopped->store(true);
            window->setLabelText(QObject::tr("Canceling…"));
            window->setCancelButton(nullptr);
            window->show();
        });
    }
    window->setWindowTitle(provider);
    window->setLabelText(remaining < 0 ? message :
        message + QObject::tr("\nManuscripts left to open: %1").arg(remaining));
    window->show();
    window->raise();
}

bool waitingForUpload(Preferences &prefs, const QString &name)
{
    const auto account = current(prefs);
    return manager(prefs).waiting.contains(manuscriptKey({{"provider", account.provider}, {"identity", account.identity},
                                                         {"folder", account.folder}, {"name", name}}));
}

bool readyToOpen(Preferences &prefs, QWidget *parent, const QString &name, OpenProgress &progress)
{
    const auto account = current(prefs);
    const auto key = manuscriptKey({{"provider", account.provider}, {"identity", account.identity},
                                    {"folder", account.folder}, {"name", name}});
    auto &jobs = manager(prefs);
    // A transfer can enqueue the next save, its last retry, and recovery.
    // Wait for the close to finish, not just for the current worker request.
    if (jobs.waiting.contains(key)) {
        progress.show(parent, account.provider,
            QObject::tr("Finishing the upload of %1 to %2…").arg(name, account.provider));
        QEventLoop loop;
        QTimer check;
        QObject::connect(&check, &QTimer::timeout, &loop, [&] {
            if (!jobs.waiting.contains(key) || progress.canceled()) loop.quit();
        });
        check.start(25);
        loop.exec();
    }
    if (progress.canceled() || jobs.finishing) return false;
    if (jobs.unconfirmed.contains(key)) {
        if (progress.window) progress.window->hide();
        QMessageBox warning(QMessageBox::Warning, QObject::tr("Upload not confirmed"), {},
                            QMessageBox::Open | QMessageBox::Cancel, parent);
        warning.setTextFormat(Qt::PlainText);
        warning.setText(QObject::tr("The last upload of %1 to %2 did not finish. The drive copy may be out of date.")
                        .arg(name, account.provider));
        warning.setInformativeText(jobs.unconfirmed.value(key));
        warning.button(QMessageBox::Open)->setText(QObject::tr("Open Drive Copy"));
        warning.setDefaultButton(QMessageBox::Cancel);
        if (warning.exec() != QMessageBox::Open) {
            progress.stopped->store(true);
            return false;
        }
        jobs.unconfirmed.remove(key);
    }
    return true;
}

bool runDialog(Preferences &prefs, QWidget *parent, const QString &title, const Job &work, bool *canceled,
               OpenProgress *progress)
{
    OpenProgress single;
    auto &display = progress ? *progress : single;
    if (display.canceled()) return false;
    display.show(parent, current(prefs).provider, title);
    QEventLoop loop;
    bool finished = false;
    QString error;
    // A canceled request can still be queued behind a slow upload. Only the
    // worker that claims the request may use the caller's local variables.
    auto claimed = std::make_shared<std::atomic_bool>(false);
    auto guarded = [claimed, work](Provider &drive, QString &problem) {
        return !claimed->exchange(true) && work(drive, problem);
    };
    manager(prefs).post(current(prefs), guarded, [&, active = QPointer<QEventLoop>(&loop)](const Account &, const QString &problem) {
        if (!active) return;
        error = problem;
        finished = true;
        loop.quit();
    }, false, false, display.stopped, title);
    QObject::connect(display.window.get(), &QProgressDialog::canceled, &loop, [&] {
        if (claimed->exchange(true)) return;
        finished = true;
        loop.quit();
    });
    while (!finished) loop.exec();
    if (canceled) *canceled = display.canceled();
    if (display.canceled()) {
        display.window->hide();
        return false;
    }
    if (!error.isEmpty()) {
        display.window->hide();
        QMessageBox::warning(parent, current(prefs).provider, error);
        return false;
    }
    return true;
}
}
