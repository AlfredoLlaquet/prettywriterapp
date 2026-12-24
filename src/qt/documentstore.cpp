#include "cloudstorage.h"
#include "formatcompanion.h"
#include <QLockFile>
#include "storage.h"
#include "draft.h"
#include "documentstore.h"
#include "livesaveschedule.h"
#include "manuscriptpath.h"
#include "genericparagraph.h"
#include "manuscriptspacing.h"

#include "crumb.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QMetaObject>
#include <QThreadPool>
#include <QTimer>
#include <QElapsedTimer>
#include <climits>

#include <algorithm>
#include <deque>
#include <utility>

namespace {

// Work on the worker's snapshot. A new blank writing row, its caret, undo
// history and live paragraph marks must survive even frequent autosaves.
QByteArray manuscriptBytes(const QString &snapshot, int provisionalMarker, bool literalGuillemets)
{
    Q_UNUSED(provisionalMarker);
    Q_UNUSED(literalGuillemets);
    return snapshot.toUtf8();
}

enum class Operation { Save, SaveAs, Draft, Discard };
enum class Closing { No, Confirming, Saving, KeepingDraft, Discarding, Done };

// A named save can fail after claiming its atomic replacement. Its fallback
// draft needs a separate publication claim so Discard can still cancel it.
struct WritePermission {
    CwWriteGate manuscript{};
    CwWriteGate recovery{};

    void cancel()
    {
        cw_write_gate_cancel(&manuscript);
        cw_write_gate_cancel(&recovery);
    }
};

struct Request {
    Operation operation = Operation::Save;
    QString destination;
    bool backup = false;
    bool automatic = false;
    std::shared_ptr<const CwTargetStamp> stamp = {};
    std::optional<DocumentStore::FormatState> format = {};
    bool requireUnused = false;
    QString refusal = {};
};

struct Result {
    bool ok = false;
    bool canceled = false;
    bool recovered = false;
    bool companionsPublished = false;
    QString error;
    QString path;
    QString backup;
    QString draft;
    QStringList originalLines, portableLines;
};

QString localPath(const char *name)
{
#ifdef Q_OS_WIN
    // GLib filenames are UTF-8 on Windows. Qt's encodeName/decodeName use
    // the legacy system code page there, which can lose manuscript names.
    return name ? QDir::fromNativeSeparators(QString::fromUtf8(name)) : QString();
#else
    return name ? QFile::decodeName(name) : QString();
#endif
}

QByteArray diskPath(const QString &name)
{
#ifdef Q_OS_WIN
    return name.toUtf8();
#else
    return QFile::encodeName(name);
#endif
}

QString takeError(GError *&error)
{
    QString message = error ? QString::fromUtf8(error->message) : QStringLiteral("Unknown file error.");
    g_clear_error(&error);
    return message;
}

// After open, the UI reads only the path copies returned with a completed
// operation. The mutable disk identity, private draft and newline map have a
// single owner even when the UI accepts another edit during a write.
class DiskDocument {
public:
    ~DiskDocument()
    {
        cw_file_free(file);
        g_free(draft);
    }

    CwFile *file = nullptr;
    char *draft = nullptr;
    QString recoveryCompanionPath;
    QHash<QString, QByteArray> recoveryCompanionBytes;

    bool saveRecovery(const QByteArray &text, const std::optional<DocumentStore::FormatState> &format,
                      bool named, CwWriteGate *gate, bool &canceled, QString *error)
    {
        GError *failure = nullptr;
        auto writeText = [&] {
            if (cw_draft_write_guarded(&draft, text.constData(), gate, &failure)) return true;
            canceled = g_error_matches(failure, G_IO_ERROR, G_IO_ERROR_CANCELLED);
            *error = takeError(failure);
            return false;
        };
        if (!format || format->companions.isEmpty()) {
            if (draft && !FormatCompanion::recover(localPath(draft), error)) return false;
            return writeText();
        }
        if (!cw_draft_prepare(&draft, &failure)) {
            *error = takeError(failure);
            return false;
        }
        const QString path = localPath(draft);
        if (path != recoveryCompanionPath) {
            recoveryCompanionPath = path;
            recoveryCompanionBytes.clear();
        }
        auto snapshot = format->companions;
        if (named) {
            // A named tab still owns its original companions. A private copy
            // has an independent disk baseline for each subsequent revision.
            for (auto &entry : snapshot) {
                const auto previous = recoveryCompanionBytes.constFind(entry.suffix);
                entry.opened = previous == recoveryCompanionBytes.cend()
                    ? std::nullopt : std::optional<QByteArray>(*previous);
            }
        }
        QLockFile lock(path + ".companions-write.lock");
        if (!lock.tryLock(0)) {
            *error = ManuscriptPath::lockError(path, lock.error());
            return false;
        }
        if (!FormatCompanion::finish(path, error) ||
            !FormatCompanion::stage(path, text, snapshot, false, error)) return false;
        if (!writeText()) {
            QFile::remove(path + ".companions-pending");
            return false;
        }
        if (!FormatCompanion::finish(path, error)) return false;
        for (const auto &entry : snapshot)
            recoveryCompanionBytes.insert(entry.suffix, entry.value);
        return true;
    }


    Result perform(const Request &request, const QString &snapshot, int provisionalMarker,
                   bool literalGuillemets, bool needRecovery, WritePermission &permission)
    {
        Result result;
        if (request.operation != Operation::Discard &&
            (snapshot.contains(QChar::Null) || !snapshot.isValidUtf16())) {
            result.error = QObject::tr("The manuscript contains a NUL or an invalid Unicode character.");
        } else {
            const QByteArray utf8 = manuscriptBytes(snapshot, provisionalMarker, literalGuillemets);
            const auto source = localPath(cw_file_path(file));
            if (request.operation == Operation::SaveAs &&
                (Cloud::isCloud(request.destination) || Cloud::isCloud(source))) {
                // Keep the original text for recovery. Only a successful Save
                // As can change the addresses shown in the open manuscript.
                const auto original = snapshot.split(u'\n');
                auto portable = original;
                if (Cloud::preparePictures(source, request.destination, portable, result.error)) {
                    result = write(request, portable.join(u'\n').toUtf8(), &permission.manuscript);
                    if (result.ok && original != portable) {
                        result.originalLines = original;
                        result.portableLines = portable;
                    }
                }
            } else result = write(request, utf8, &permission.manuscript);
            if (!result.ok && !result.canceled && needRecovery &&
                (request.operation == Operation::Save || request.operation == Operation::SaveAs)) {
                QString failure;
                result.recovered = saveRecovery(utf8, request.format, file != nullptr, &permission.recovery, result.canceled, &failure);
                result.error += result.recovered ? QObject::tr(" Your edits are in the recovery draft %1.").arg(localPath(draft))
                    : QObject::tr(" Pretty Writer could not save a recovery draft. %1 Your edits are still open. Use Save As to save them in another folder.").arg(failure);
            }
        }
        result.path = localPath(cw_file_path(file));
        result.backup = localPath(cw_file_backup_path(file));
        result.draft = localPath(draft);
        return result;
    }

    Result write(const Request &request, const QByteArray &utf8, CwWriteGate *gate)
    {
        Result result;
        if (!request.refusal.isEmpty()) {
            result.error = request.refusal;
            return result;
        }
        GError *error = nullptr;
        if (request.operation == Operation::Discard) {
            if (!draft || !QFileInfo::exists(localPath(draft)) || QFile::remove(localPath(draft))) {
                g_clear_pointer(&draft, g_free);
                result.ok = true;
            } else {
                result.error = QStringLiteral("Could not remove the recovery draft %1.").arg(localPath(draft));
            }
        } else {
            const QString source = localPath(cw_file_path(file));
            // The storage layer follows a file link, but the companion names
            // would be based on the link itself. Reject links that appeared
            // after the writer selected a name, too.
            if (request.operation == Operation::SaveAs && QFileInfo(request.destination).isSymLink()) {
                result.error = QObject::tr("%1 is a symbolic link. Choose a new name to keep the manuscript and its companion files together.").arg(request.destination);
                return result;
            }
            const bool copying = request.operation == Operation::SaveAs
                && !ManuscriptPath::same(source, request.destination, ManuscriptPath::Identity::Name);
            const QString target = copying ? request.destination : source;
            const bool named = request.operation != Operation::Draft && !target.isEmpty() && request.format.has_value();
            std::unique_ptr<QLockFile> lock;
            bool transaction = false;
            if (named) {
                lock = std::make_unique<QLockFile>(target + ".companions-write.lock");
                if (!lock->tryLock(0)) {
                    result.error = ManuscriptPath::lockError(target, lock->error());
                    return result;
                }
                // Only an ordinary save can resume an earlier transaction.
                // A new copy must never finish someone else's interrupted save.
                if (!copying && !request.requireUnused && !FormatCompanion::finish(target, &result.error))
                    return result;
                transaction = copying || request.requireUnused || request.format->legacy ||
                    std::any_of(request.format->companions.cbegin(), request.format->companions.cend(),
                        [](const FormatCompanion::Sidecar &entry) { return entry.opened != entry.value; });
                if ((copying || request.format->legacy) &&
                    !FormatCompanion::canCarry(source, request.format->companions, copying, &result.error)) return result;
                if (transaction && !FormatCompanion::stage(target, utf8, request.format->companions,
                                                          copying, &result.error, request.requireUnused)) return result;
            }
            // Adopt a Save As destination only after all of its files are recoverable.
            std::unique_ptr<CwFile, decltype(&cw_file_free)> copy(nullptr, cw_file_free);
            switch (request.operation) {
            case Operation::Save:
                result.ok = cw_file_save_guarded(file, utf8.constData(), gate, &error);
                break;
            case Operation::SaveAs: {
                if (!copying) {
                    result.ok = cw_file_save_guarded(file, utf8.constData(), gate, &error);
                } else {
                    const QByteArray name = diskPath(request.destination);
                    copy.reset(cw_file_save_as_guarded(file, name.constData(), utf8.constData(),
                                                       request.backup, request.stamp.get(), gate, &error));
                    result.ok = bool(copy);
                }
                break;
            }
            case Operation::Draft:
                result.ok = saveRecovery(utf8, request.format, !source.isEmpty(), gate, result.canceled, &result.error);
                break;
            case Operation::Discard:
                break;
            }

            if (transaction) {
                const auto state = result.ok ? FormatCompanion::Completion::Published
                                             : FormatCompanion::Completion::Refused;
                if (!FormatCompanion::finish(target, &result.error, state)) result.ok = false;
            }
            result.companionsPublished = result.ok && transaction;
            if (result.ok && copy) {
                cw_file_free(file);
                file = copy.release();
            }
            if (result.ok && request.operation != Operation::Draft) {
                cw_draft_remove(&draft);
            } else if (error) {
                result.canceled = g_error_matches(error, G_IO_ERROR, G_IO_ERROR_CANCELLED);
                const auto reason = takeError(error);
                result.error = result.error.isEmpty() ? reason : reason + u' ' + result.error;
            }
        }
        return result;
    }
};

} // namespace

class DocumentStore::State {
public:
    State(DocumentStore *owner, std::function<void()> beforeWrite)
        : owner(owner), beforeWrite(std::move(beforeWrite))
    {
        workers.setMaxThreadCount(1);
        elapsed.start();
        timer.setSingleShot(true);
        timer.setTimerType(Qt::PreciseTimer);
        QObject::connect(&timer, &QTimer::timeout, owner, [this] {
            if (!eligible()) return;
            if (timing.delayUntilSave(elapsed.elapsed(), qint64(interval) * 1000) != 0) {
                schedule();
                return;
            }
            if (this->owner->editInProgress && this->owner->editInProgress()) {
                timer.start(50);
                return;
            }
            dispatch({name.isEmpty() || manuscriptFailed ? Operation::Draft : Operation::Save, {}, false, true});
        });
    }

    ~State()
    {
        timer.stop();
        if (gate) gate->cancel();
        workers.waitForDone();
    }

    DocumentStore *owner;
    const std::function<void()> beforeWrite;
    QTimer timer;
    QElapsedTimer elapsed;
    LiveSaveSchedule timing;
    QThreadPool workers;
    DiskDocument disk;
    std::shared_ptr<WritePermission> gate;
    std::function<QStringList()> snapshotProvider;
    std::function<int()> provisionalMarker;
    std::function<bool()> literalGuillemets;
    QString name, backup, draft, message;
    quint64 revision = 0;
    quint64 savedRevision = 0;
    quint64 draftRevision = 0;
    int interval = 300;
    bool live = true;
    bool manuscriptFailed = false;
    std::optional<quint64> failedDraftRevision;
    bool draftFailureReported = false;
    bool awaitingName = false;
    bool activeAutomatic = false;
    Closing closing = Closing::No;
    std::deque<Request> pending;

    bool dirty() const { return savedRevision != revision; }
    bool busy() const { return bool(gate); }

    void notify()
    {
        if (owner->onChanged)
            owner->onChanged();
    }

    bool canOpen(QString *error) const
    {
        if (!busy() && !dirty() && pending.empty() && draft.isEmpty())
            return true;
        if (error)
            *error = QStringLiteral("Finish the current document before opening another in this window.");
        return false;
    }

    void reset(bool recovery)
    {
        timer.stop();
        timing.reset();
        failedDraftRevision.reset();
        draftFailureReported = false;
        closing = Closing::No;
        awaitingName = false;
        manuscriptFailed = false;
        revision = recovery ? 1 : 0;
        savedRevision = 0;
        draftRevision = revision;
        name = localPath(cw_file_path(disk.file));
        backup = localPath(cw_file_backup_path(disk.file));
        draft = localPath(disk.draft);
        message = recovery ? QStringLiteral("Recovered draft") : QStringLiteral("Opened");
        notify();
    }

    bool eligible() const
    {
        if (!live || closing != Closing::No || busy() || !dirty()) return false;
        if (!name.isEmpty() && !manuscriptFailed) return true;
        return draftRevision != revision && failedDraftRevision != revision;
    }

    void schedule()
    {
        if (!eligible() || timer.isActive()) return;
        const auto now = elapsed.elapsed();
        auto delay = timing.delayUntilSave(now, qint64(interval) * 1000);
        if (delay < 0) {
            timing.edited(now);
            delay = qint64(interval) * 1000;
        }
        timer.start(int(qMin<qint64>(INT_MAX, delay)));
    }

    void needName()
    {
        if (!awaitingName && owner->onSaveAsNeeded) {
            awaitingName = true;
            owner->onSaveAsNeeded();
        }
    }

    void finishClose()
    {
        closing = Closing::Done;
        QMetaObject::invokeMethod(owner, [this] {
            if (closing == Closing::Done && owner->onReadyToClose)
                owner->onReadyToClose();
        }, Qt::QueuedConnection);
    }

    void dispatch(Request request)
    {
        const bool writing = request.operation != Operation::Discard;
        if (writing && !snapshotProvider) {
            closing = Closing::No;
            message = QStringLiteral("Could not read the manuscript for saving.");
            notify();
            if (owner->onError)
                owner->onError(message);
            return;
        }
        timer.stop();
        timing.reset();
        const quint64 captured = revision;
        // The parsed model already owns the exact UTF-16 for each paragraph.
        // Capture their shared strings and the matching metadata on the GUI
        // thread. Joining, validating and encoding belong to the save worker.
        const QStringList snapshot = writing ? snapshotProvider() : QStringList();
        const int pendingMarker = writing && provisionalMarker ? provisionalMarker() : -1;
        const bool literalQuotes = writing && literalGuillemets && literalGuillemets();
        const QByteArray metadata = writing && owner->captureMetadata ? owner->captureMetadata() : QByteArray();
        if (writing && owner->captureFormat)
            request.format = owner->captureFormat();
        else if (request.operation == Operation::SaveAs)
            request.format.emplace();
        const bool needRecovery = dirty() || request.operation == Operation::Save;
        auto writingGate = std::make_shared<WritePermission>();
        gate = writingGate;
        activeAutomatic = request.automatic;
        message = request.operation == Operation::Discard ? QStringLiteral("Discarding unsaved changes") :
                  request.operation == Operation::Draft ? QStringLiteral("Saving recovery draft") :
                                                         QStringLiteral("Saving");
        workers.start([this, request, snapshot, pendingMarker, literalQuotes, captured, metadata, writingGate, needRecovery] {
            const auto text = snapshot.size() == 1 ? snapshot.first() : snapshot.join(u'\n');
            if (beforeWrite) beforeWrite();
            Result result = disk.perform(request, text, pendingMarker, literalQuotes, needRecovery, *writingGate);
            QMetaObject::invokeMethod(owner, [this, request, captured, metadata, result = std::move(result)] {
                completed(request, captured, result, metadata);
            }, Qt::QueuedConnection);
        });
        notify();
    }

    void pump()
    {
        if (busy() || closing == Closing::Confirming || closing == Closing::Done)
            return;
        if (closing == Closing::Discarding) {
            if (draft.isEmpty())
                finishClose();
            else
                dispatch({Operation::Discard, {}, false, false});
            return;
        }
        if (!pending.empty()) {
            Request next = pending.front();
            pending.pop_front();
            if (next.operation == Operation::Save && name.isEmpty()) {
                needName();
                schedule();
            } else {
                dispatch(next);
            }
            return;
        }
        if (closing == Closing::KeepingDraft) {
            if (draft.isEmpty() || draftRevision != revision) dispatch({Operation::Draft, {}, false, false});
            else finishClose();
            return;
        }
        if (closing == Closing::Saving) {
            if (name.isEmpty())
                needName();
            else if (dirty() || manuscriptFailed)
                dispatch({Operation::Save, {}, false, false});
            else
                finishClose();
            return;
        }
        schedule();
    }

    void completed(const Request &request, quint64 captured, const Result &result, const QByteArray &metadata)
    {
        gate.reset();
        activeAutomatic = false;
        bool reportFailure = !result.ok && !result.canceled;
        const QString oldName = name;
        name = result.path;
        backup = result.backup;
        draft = result.draft;
        if (result.ok && request.operation == Operation::Discard) {
            finishClose();
            return;
        }
        if (result.ok && request.operation == Operation::Draft) {
            failedDraftRevision.reset();
            draftFailureReported = false;
            draftRevision = captured;
            message = name.isEmpty() ? QStringLiteral("Draft saved") :
                                       QStringLiteral("Recovery draft saved · manuscript save paused");
        } else if (result.ok) {
            failedDraftRevision.reset();
            draftFailureReported = false;
            savedRevision = captured;
            draftRevision = 0;
            manuscriptFailed = false;
            message = dirty() ? QStringLiteral("Unsaved changes") : QStringLiteral("Saved");
        } else if (result.canceled) {
            message = QStringLiteral("Unsaved changes");
        } else {
            if (result.recovered)
                draftRevision = captured;
            if (request.operation == Operation::Save) {
                manuscriptFailed = true;
                if (!result.recovered) failedDraftRevision = captured;
            }
            if (request.operation == Operation::Draft) {
                failedDraftRevision = captured;
                reportFailure = !request.automatic || !draftFailureReported;
                draftFailureReported = true;
            }
            message = request.operation == Operation::Draft ? QStringLiteral("Recovery draft failed") :
                                                              QStringLiteral("Save failed");
            if (closing == Closing::Saving || closing == Closing::KeepingDraft || request.operation == Operation::Discard)
                closing = Closing::No;
        }
        const QString publishedPath = result.recovered || (result.ok && request.operation == Operation::Draft)
                                    ? result.draft : result.ok ? result.path : QString();
        if (owner->onFormatPublished && (result.companionsPublished ||
            (!publishedPath.isEmpty() && name.isEmpty() && request.format)))
            owner->onFormatPublished(publishedPath, *request.format);
        if (!result.portableLines.isEmpty() && owner->onPicturesCopied)
            owner->onPicturesCopied(result.originalLines, result.portableLines);
        if (oldName != name && owner->onPathChanged)
            owner->onPathChanged(oldName, name);
        if (!publishedPath.isEmpty() && owner->onPublished)
            owner->onPublished(publishedPath, metadata);
        notify();
        if (reportFailure && closing != Closing::Discarding && owner->onError) {
            const QString target = request.operation == Operation::SaveAs ? request.destination : name;
            const QString label = target.isEmpty() && owner->documentLabel ? owner->documentLabel() : target;
            if (!target.isEmpty() && result.error.contains(target))
                owner->onError(result.error);
            else
                owner->onError(QObject::tr("Pretty Writer could not save %1. %2")
                                   .arg(label.isEmpty() ? QObject::tr("Untitled") : label, result.error));
        }
        pump();
    }

    void requestSave(Request request)
    {
        if (closing == Closing::Discarding || closing == Closing::Done)
            return;
        if (!pending.empty() && request.operation == pending.back().operation &&
            request.destination == pending.back().destination && request.backup == pending.back().backup)
            pending.back() = std::move(request);
        else
            pending.push_back(std::move(request));
        pump();
    }
};

DocumentStore::DocumentStore(QObject *parent, std::function<void()> beforeWrite)
    : QObject(parent), state(std::make_unique<State>(this, std::move(beforeWrite))) {}
DocumentStore::~DocumentStore() = default;

bool DocumentStore::load(const QString &path, bool backup, bool recovery, QString *text, QString *error, const QString& encoding)
{
    if (!state->canOpen(error))
        return false;
    char *contents = nullptr;
    GError *failure = nullptr;
    const QByteArray filename = diskPath(path);
    CwFile *file = cw_file_open_encoded(filename.constData(), backup, encoding.toLatin1().constData(), &contents, &failure);
    if (!file) {
        const QString message = takeError(failure);
        if (error)
            *error = message;
        return false;
    }
    cw_file_free(state->disk.file);
    if (recovery) {
        state->disk.draft = g_strdup(filename.constData());
        cw_file_free(file);
        state->disk.file = nullptr;
    } else {
        state->disk.file = file;
    }
    if (text)
        *text = QString::fromUtf8(contents);
    g_free(contents);
    state->reset(recovery);
    return true;
}

bool DocumentStore::open(const QString &path, bool backup, QString *text, QString *error, const QString& encoding)
{
    return load(path, backup, false, text, error, encoding);
}

bool DocumentStore::openDraft(const QString &draftPath, QString *text, QString *error)
{
    return load(draftPath, false, true, text, error);
}

QStringList DocumentStore::recoveryDrafts()
{
    QStringList result;
    GPtrArray *paths = cw_draft_list();
    for (guint i = 0; i < paths->len; ++i)
        result.append(localPath(static_cast<const char *>(g_ptr_array_index(paths, i))));
    g_ptr_array_unref(paths);
    result.sort();
    return result;
}

void DocumentStore::setSnapshotProvider(std::function<QString()> provider,
                                        std::function<int()> provisionalMarker,
                                        std::function<bool()> literalGuillemets)
{
    if (provider)
        state->snapshotProvider = [whole = std::move(provider)] { return QStringList{whole()}; };
    else
        state->snapshotProvider = {};
    state->provisionalMarker = std::move(provisionalMarker);
    state->literalGuillemets = std::move(literalGuillemets);
}

void DocumentStore::setParagraphSnapshotProvider(std::function<QStringList()> provider)
{
    state->snapshotProvider = std::move(provider);
    state->provisionalMarker = {};
    state->literalGuillemets = {};
}

void DocumentStore::markEdited()
{
    const bool wasDirty = isDirty();
    ++state->revision;
    state->timing.edited(state->elapsed.elapsed());
    if (!wasDirty) {
        if (!isSaving())
            state->message = QStringLiteral("Unsaved changes");
        state->notify();
    }
    state->schedule();
}

void DocumentStore::configureLiveSave(bool live, int seconds)
{
    seconds = qMax(seconds, 1);
    if (live == state->live && seconds == state->interval)
        return;
    state->live = live;
    state->interval = seconds;
    state->timer.stop();
    state->schedule();
}

QString DocumentStore::path() const { return state->name; }
QString DocumentStore::backupPath() const { return state->backup; }
QString DocumentStore::draftPath() const { return state->draft; }
QString DocumentStore::status() const { return state->message; }
bool DocumentStore::isDirty() const { return state->dirty(); }
quint64 DocumentStore::editRevision() const { return state->revision; }
bool DocumentStore::isSaving() const { return state->busy(); }
bool DocumentStore::hasQueuedSaveAs() const
{
    return std::any_of(state->pending.cbegin(), state->pending.cend(),
                       [](const Request &request) { return request.operation == Operation::SaveAs; });
}
bool DocumentStore::needsCloseConfirmation() const
{
    return state->closing != Closing::Done && (isDirty() || isSaving() || state->manuscriptFailed ||
                                                !state->pending.empty());
}

void DocumentStore::save() { state->requestSave({Operation::Save, {}, false, false}); }

void DocumentStore::saveAs(const QString &path, bool backup, bool closeAfter, bool requireUnused)
{
    if (path.isEmpty() || state->closing == Closing::Discarding || state->closing == Closing::Done)
        return;
    state->awaitingName = false;
    auto stamp = std::make_shared<CwTargetStamp>();
    GError *failure = nullptr;
    Request request{Operation::SaveAs, path, backup, false, stamp};
    // Queue refusals too. An older in-flight write cannot clear a newer
    // warning, and a failed inspection gets the usual recovery attempt.
    if (!cw_file_stamp_target(diskPath(path).constData(), stamp.get(), &failure))
        request.refusal = takeError(failure);
    else if (requireUnused && stamp->exists)
        request.refusal = tr("%1 already exists. Choose a new name for the imported manuscript.").arg(path);
    if (closeAfter)
        state->closing = Closing::Saving;
    request.requireUnused = requireUnused;
    state->requestSave(std::move(request));
}

void DocumentStore::beginCloseConfirmation()
{
    if (state->closing == Closing::Discarding || state->closing == Closing::Done)
        return;
    state->closing = Closing::Confirming;
    state->timer.stop();
    if (state->activeAutomatic && state->gate) state->gate->cancel();
}

void DocumentStore::keepEditing()
{
    state->closing = Closing::No;
    state->awaitingName = false;
    state->pump();
    state->schedule();
}

bool DocumentStore::draftIsCurrent() const
{
    return !state->draft.isEmpty() && state->draftRevision == state->revision && !state->busy();
}

void DocumentStore::saveAndClose(bool keepDraft)
{
    if (state->closing == Closing::Discarding || state->closing == Closing::Done)
        return;
    state->closing = keepDraft && state->name.isEmpty() ? Closing::KeepingDraft : Closing::Saving;
    state->timer.stop();
    state->pump();
}

void DocumentStore::cancelUnpublishedWrites()
{
    state->timer.stop();
    state->pending.clear();
    if (state->gate) state->gate->cancel();
}

void DocumentStore::discardAndClose()
{
    if (state->closing == Closing::Done) return;
    state->closing = Closing::Discarding;
    cancelUnpublishedWrites();
    state->pump();
}
