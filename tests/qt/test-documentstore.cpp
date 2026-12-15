#include "storage.h"
#include "qt/documentstore.h"
#include "qt/livesaveschedule.h"
#include <QSemaphore>
#include <QDirIterator>
#include "qt/manuscriptpath.h"

#include <QCoreApplication>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QLockFile>
#include <QTemporaryDir>
#include <QThread>
#include <QTimer>

#include <cstdio>
#include <cstdlib>

namespace {

void check(bool passed, const char *where, int line)
{
    if (!passed) {
        std::fprintf(stderr, "documentstore:%d: %s\n", line, where);
        std::exit(1);
    }
}
#define CHECK(condition) check(bool(condition), #condition, __LINE__)

void waitFor(const DocumentStore &store, const QString &error, const std::function<bool()> &done,
             const char *test, int line, const char *condition)
{
    if (done()) return;
    QEventLoop loop;
    QTimer poll, deadline;
    poll.setInterval(10);
    deadline.setSingleShot(true);
    deadline.setTimerType(Qt::PreciseTimer);
    QObject::connect(&poll, &QTimer::timeout, &loop, [&] { if (done()) loop.quit(); });
    QObject::connect(&deadline, &QTimer::timeout, &loop, &QEventLoop::quit);
    poll.start();
    deadline.start(10000);
    loop.exec();
    if (!done()) {
        const auto message = QStringLiteral("documentstore:%1:%2: timed out waiting for %3"
                                             "\n  status=%4, dirty=%5, saving=%6, path=%7, draft=%8, error=%9\n")
            .arg(QString::fromLatin1(test)).arg(line).arg(QString::fromLatin1(condition), store.status())
            .arg(store.isDirty()).arg(store.isSaving()).arg(store.path(), store.draftPath(), error);
        std::fputs(message.toUtf8().constData(), stderr);
        std::exit(1);
    }
}
#define WAIT_FOR(store, error, condition) \
    waitFor(store, error, [&] { return bool(condition); }, __func__, __LINE__, #condition)

void writeFile(const QString &path, const QByteArray &bytes)
{
    QFile file(path);
    CHECK(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
    CHECK(file.write(bytes) == bytes.size());
    CHECK(file.flush());
}

QByteArray contents(const QString &path)
{
    QFile file(path);
    CHECK(file.open(QIODevice::ReadOnly));
    return file.readAll();
}

struct Fixture {
    Fixture(const QString &path, const QByteArray &bytes) : path(path)
    {
        writeFile(path, bytes);
        CHECK(store.open(path, true, &text, &error));
        store.setSnapshotProvider([this] {
            CHECK(QThread::currentThread() == QCoreApplication::instance()->thread());
            ++snapshots;
            return text;
        }, [this] { return provisionalMarker; }, [this] { return literalGuillemets; });
        store.captureMetadata = [this] { return text.toUtf8(); };
        store.onPublished = [this](const QString &name, const QByteArray &metadata) {
            CHECK(QThread::currentThread() == QCoreApplication::instance()->thread());
            published.append({name, metadata});
        };
        store.configureLiveSave(false, 1);
        store.onReadyToClose = [this] { ++closures; };
        store.onError = [this](const QString &failure) { error = failure; };
    }

    void edit(const QString &value) { text = value; store.markEdited(); }

    QString path, text, error;
    int provisionalMarker = -1;
    bool literalGuillemets = false;
    int snapshots = 0, closures = 0;
    QList<std::pair<QString, QByteArray>> published;
    DocumentStore store;
};

void datedBackupAndLatestClose(const QString &path)
{
    const QByteArray original = QByteArray::fromHex("efbbbf") + "Crumb 1: t: A \r\nCrumb 2: t: B\r";
    Fixture f(path, original);
    CHECK(f.text == "Crumb 1: t: A \nCrumb 2: t: B\n");
    CHECK(contents(f.store.backupPath()) == original);
    CHECK(!f.store.needsCloseConfirmation());
    f.edit("Crumb 1: t: Older\nCrumb 2: t: B\n");
    f.store.save();
    CHECK(f.store.isSaving());
    f.edit(QString::fromUtf8("Crumb 1: t: café\nCrumb 2: t: B"));
    f.store.save();
    f.store.save();
    f.store.beginCloseConfirmation();
    CHECK(f.store.needsCloseConfirmation());
    f.store.saveAndClose();
    WAIT_FOR(f.store, f.error, f.closures == 1);
    CHECK(!f.store.isSaving() && !f.store.isDirty());
    CHECK(f.snapshots == 2);
    CHECK(contents(path) == QByteArray("Crumb 1: t: café\r\nCrumb 2: t: B"));
    CHECK(contents(f.store.backupPath()) == original);
}

void oldSnapshotCannotMarkNewEditSaved(const QString &path)
{
    Fixture f(path, "one");
    f.edit("two");
    f.store.save();
    f.edit("three");
    WAIT_FOR(f.store, f.error, !f.store.isSaving());
    CHECK(contents(path) == "two");
    CHECK(f.store.isDirty() && f.store.needsCloseConfirmation());
    CHECK(f.published.size() == 1 && f.published[0].first == QFileInfo(path).canonicalFilePath() && f.published[0].second == "two");
    f.store.beginCloseConfirmation();
    f.store.discardAndClose();
    WAIT_FOR(f.store, f.error, f.closures == 1);
    CHECK(contents(path) == "two");
    CHECK(f.published.size() == 1);
}

void closeWithNewerQueuedEdit(const QString &path)
{
    Fixture f(path, "old");
    f.edit("first write");
    f.store.save();
    f.edit("never publish this edit");
    f.store.save();
    f.store.beginCloseConfirmation();
    f.store.discardAndClose();
    WAIT_FOR(f.store, f.error, f.closures == 1);
    const QByteArray installed = contents(path);
    CHECK(installed == "old" || installed == "first write");
    CHECK(f.snapshots == 1);
    CHECK(f.published.size() == (installed == "old" ? 0 : 1));
    if (!f.published.isEmpty()) CHECK(f.published[0].second == installed);
}

void guardedDiscardBeforePublication(const QString &path)
{
    writeFile(path, "baseline");
    const QByteArray localName = QFile::encodeName(path);
    char *text = nullptr;
    GError *error = nullptr;
    CwFile *file = cw_file_open(localName.constData(), false, &text, &error);
    CHECK(file && text);
    g_free(text);
    CwWriteGate guard{};
    cw_write_gate_cancel(&guard);
    CHECK(!cw_file_save_guarded(file, "unsaved", &guard, &error));
    CHECK(g_error_matches(error, G_IO_ERROR, G_IO_ERROR_CANCELLED));
    g_clear_error(&error);
    cw_file_free(file);
    CHECK(contents(path) == "baseline");
}

void closedDialogSuspendsDeadline(const QString &path)
{
    Fixture f(path, "old");
    f.store.configureLiveSave(true, 1);
    f.edit("initial text");
    f.store.beginCloseConfirmation();
    bool waited = false;
    QTimer::singleShot(1220, [&] { waited = true; });
    WAIT_FOR(f.store, f.error, waited);
    CHECK(contents(path) == "old" && f.snapshots == 0);
    f.store.keepEditing();

    // Continuous typing cannot postpone the first adopted deadline.
    QTimer input;
    int edits = 0;
    QObject::connect(&input, &QTimer::timeout, [&] {
        f.edit(QStringLiteral("ongoing %1").arg(++edits));
    });
    input.start(40);
    WAIT_FOR(f.store, f.error, !f.published.isEmpty() && f.published.last().second.startsWith("ongoing"));
    CHECK(contents(path).startsWith("ongoing"));
    input.stop();
    CHECK(edits > 0);
    f.store.beginCloseConfirmation();
    f.store.saveAndClose();
    WAIT_FOR(f.store, f.error, f.closures == 1);
    CHECK(contents(path) == f.text.toUtf8());
}

void conflictRecoveryAndSaveAs(const QString &path)
{
    Fixture f(path, "original");
    f.edit("the author's new text");
    writeFile(path, "external changes");
    f.store.beginCloseConfirmation();
    f.store.saveAndClose();
    WAIT_FOR(f.store, f.error, !f.error.isEmpty() && !f.store.isSaving());
    CHECK(f.closures == 0 && f.store.isDirty());
    CHECK(contents(path) == "external changes");
    const QString draft = f.store.draftPath();
    CHECK(DocumentStore::recoveryDrafts().contains(draft));
    CHECK(contents(draft) == "the author's new text");
    CHECK(f.published.size() == 1 && f.published[0].first == draft && f.published[0].second == contents(draft));
    const QString newName = path + ".copy";
    writeFile(newName, "the previous destination");
    int pathChanges = 0;
    f.store.onPathChanged = [&](const QString &oldPath, const QString &newPath) {
        CHECK(oldPath == QFileInfo(path).canonicalFilePath());
        CHECK(newPath == QFileInfo(newName).canonicalFilePath());
        ++pathChanges;
        // A bookmark-copy error can veto this close after the new file is safe.
        f.store.keepEditing();
    };
    f.store.saveAs(newName, true, true);
    f.edit("another change while Save As runs");
    WAIT_FOR(f.store, f.error, !f.store.isSaving());
    QCoreApplication::processEvents();
    CHECK(pathChanges == 1 && f.closures == 0 && f.store.isDirty());
    CHECK(contents(newName) == "the author's new text");
    CHECK(f.published.size() == 2 && f.published[1].first == QFileInfo(newName).canonicalFilePath() && f.published[1].second == contents(newName));
    CHECK(contents(f.store.backupPath()) == "the previous destination");
    CHECK(!QFileInfo::exists(draft));
    f.store.saveAndClose();
    WAIT_FOR(f.store, f.error, f.closures == 1);
    CHECK(f.published.size() == 3 && f.published[2].first == QFileInfo(newName).canonicalFilePath() && f.published[2].second == f.text.toUtf8());
}

void laterRecoveryKeepsCurrentCompanions(const QString &path)
{
    Fixture f(path, "opening manuscript");
    QByteArray names("Marina\n");
    QStringList warnings;
    f.store.onError = [&](const QString &message) {
        warnings << message;
        f.error = message;
    };
    f.store.captureFormat = [&] {
        return DocumentStore::FormatState{{{".characters", std::nullopt, names}}};
    };
    f.edit("first local revision");
    writeFile(path, "external manuscript");
    f.store.save();
    WAIT_FOR(f.store, f.error, !f.error.isEmpty() && !f.store.isSaving());
    const QString draft = f.store.draftPath();
    const QString companion = ManuscriptPath::companion(draft, ".characters");
    CHECK(!draft.isEmpty() && contents(companion) == names);
    CHECK(warnings.size() == 1 && warnings.first().contains(QFileInfo(path).fileName()));
    CHECK(warnings.first().contains(draft) && f.store.isDirty());
    CHECK(DocumentStore::recoveryDrafts().contains(draft));
    CHECK(!DocumentStore::recoveryDrafts().contains(companion));

    names += "Nora\n";
    f.store.configureLiveSave(true, 1);
    f.edit("second local revision");
    WAIT_FOR(f.store, f.error, f.published.size() == 2 && !f.store.isSaving());
    CHECK(contents(draft) == f.text.toUtf8());
    CHECK(contents(companion) == names);
    CHECK(contents(path) == "external manuscript" && warnings.size() == 1);

    // Keep the draft busy across two real automatic attempts. Only the first
    // failed recovery attempt should add a warning for this manuscript.
    QLockFile lock(draft + ".companions-write.lock");
    CHECK(lock.tryLock(0));
    for (int attempt = 1; attempt <= 2; ++attempt) {
        const int before = f.snapshots;
        f.edit(QStringLiteral("another revision %1").arg(attempt));
        WAIT_FOR(f.store, f.error, f.snapshots > before && !f.store.isSaving());
        CHECK(warnings.size() == 2 && warnings.last().contains(QFileInfo(path).fileName()));
        CHECK(warnings.last() != warnings.first() && f.store.isDirty());
        CHECK(contents(draft) == "second local revision" && contents(companion) == names);
        CHECK(contents(path) == "external manuscript" && f.published.size() == 2);
    }
    f.store.save();
    WAIT_FOR(f.store, f.error, !f.store.isSaving());
    CHECK(warnings.size() == 3 && warnings.last().contains("edits are still open"));
    CHECK(warnings.last().contains("Save As") && !warnings.last().contains("Your edits are in the recovery draft"));
    CHECK(contents(draft) == "second local revision" && contents(path) == "external manuscript");
    lock.unlock();
    names += "Joana\n";
    f.edit("recovery works again");
    WAIT_FOR(f.store, f.error, f.published.size() == 3 && !f.store.isSaving());
    CHECK(warnings.size() == 3 && contents(path) == "external manuscript");
    CHECK(contents(draft) == f.text.toUtf8() && contents(companion) == names);
}

void closeDuringAutomaticSave(const QString &path)
{
    Fixture f(path, "original");
    f.store.configureLiveSave(true, 1);
    bool requested = false;
    f.store.onChanged = [&] {
        if (requested || !f.store.isSaving()) return;
        requested = true;
        // Dispatch notifies the GUI before its worker completion can run.
        // Canceling here can precede or follow the worker's atomic rename.
        CHECK(f.published.isEmpty());
        f.edit("final edit while the automatic save is in flight");
        f.store.beginCloseConfirmation();
        f.store.saveAndClose();
    };
    f.edit("automatic snapshot");
    WAIT_FOR(f.store, f.error, f.closures == 1);
    CHECK(requested && f.snapshots == 2 && !f.store.isDirty());
    CHECK(contents(path) == f.text.toUtf8());
    CHECK(!f.published.isEmpty() && f.published.last().second == contents(path));
}

void queuedSaveAsRespectsChosenDestination(const QString &source, bool originallyPresent)
{
    Fixture f(source, "original");
    const QString target = source + ".copy";
    if (originallyPresent)
        writeFile(target, "destination at confirmation");
    f.edit("finished manuscript");
    f.store.save();
    // The first job's completion cannot dispatch Save As until the GUI event
    // loop runs. Change its destination after the equivalent of choosing Save.
    f.store.saveAs(target, true);
    writeFile(target, "someone else's newer text");
    WAIT_FOR(f.store, f.error, !f.store.isSaving());
    CHECK(!f.error.isEmpty());
    CHECK(contents(target) == "someone else's newer text");
    CHECK(contents(source) == "finished manuscript" && f.store.path() == QFileInfo(source).canonicalFilePath());
    CHECK(f.store.draftPath().isEmpty() && !f.store.isDirty());
}

void untitledAndRecovered(const QString &target)
{
    QString draft;
    {
        DocumentStore untitled;
        QString error;
        untitled.onError = [&](const QString &failure) { error = failure; };
        untitled.setSnapshotProvider([] { return QString::fromUtf8("Recovered 🙂\t\tword  "); });
        untitled.configureLiveSave(true, 1);
        untitled.markEdited();
        WAIT_FOR(untitled, error, !untitled.draftPath().isEmpty() && !untitled.isSaving());
        draft = untitled.draftPath();
        CHECK(untitled.isDirty() && contents(draft) == QByteArray("Recovered 🙂\t\tword  "));
        // An unplanned exit retains the draft.
    }
    CHECK(DocumentStore::recoveryDrafts().contains(draft));
    DocumentStore recovered;
    QString text, error;
    CHECK(recovered.openDraft(draft, &text, &error));
    CHECK(recovered.path().isEmpty() && recovered.needsCloseConfirmation());
    CHECK(text == QString::fromUtf8("Recovered 🙂\t\tword  "));
    recovered.onError = [&](const QString &failure) { error = failure; };
    recovered.setSnapshotProvider([&] { return text; });
    int choose = 0, closed = 0;
    recovered.onSaveAsNeeded = [&] { ++choose; };
    recovered.onReadyToClose = [&] { ++closed; };
    recovered.beginCloseConfirmation();
    recovered.saveAndClose();
    CHECK(choose == 1 && closed == 0);
    recovered.keepEditing(); // Cancel the first file chooser.
    recovered.beginCloseConfirmation();
    recovered.saveAndClose();
    CHECK(choose == 2);
    recovered.saveAs(target, false);
    WAIT_FOR(recovered, error, closed == 1);
    CHECK(contents(target) == text.toUtf8());
    CHECK(!QFileInfo::exists(draft));
}

void manuscriptOutput(const QString &path)
{
    Fixture f(path, "baseline");
    auto save = [&](const QString &live, const QByteArray &expected) {
        f.edit(live);
        f.store.save();
        WAIT_FOR(f.store, f.error, !f.store.isSaving());
        CHECK(f.error.isEmpty() && contents(path) == expected && f.text == live);
    };
    const QString styled
        = QStringLiteral("━ e\u0301 👩‍🚀!\n\n— Second heading\n\n«Bold» and ‹italic›\n");
    save(styled, styled.toUtf8());
    for (const auto& source : { QString("Book//Leaf 1: A: Body.\n-\n\n"), QString("Heading\n  -\nBody.\n\t\n"),
             QString(" \t \n\n"), QString("\n-\n-\nLast") })
        save(source, source.toUtf8());
    f.store.configureLiveSave(true, 1);
    f.edit("Heading\n== \nChildren\n~\n");
    WAIT_FOR(f.store, f.error, !f.store.isDirty() && !f.store.isSaving());
    CHECK(contents(path) == f.text.toUtf8());
}

void importedFamily(const QString &target)
{
    DocumentStore imported;
    QString error, text = QStringLiteral("─ A title ─\n");
    const auto orphan = ManuscriptPath::companion(target, ".recurring");
    auto sidecars = QVector<FormatCompanion::Sidecar>{{".characters", std::nullopt, {}},
                                                      {".dictionary", std::nullopt, "Westerly\n"}};
    imported.setSnapshotProvider([&] { return text; });
    imported.captureFormat = [&] { return DocumentStore::FormatState{sidecars, false, true}; };
    imported.onFormatPublished = [&](const QString &, const DocumentStore::FormatState &saved) {
        for (int i = 0; i < sidecars.size(); ++i) sidecars[i].opened = saved.companions[i].value;
    };
    imported.onError = [&](const QString &failure) { error = failure; };
    imported.configureLiveSave(true, 1);
    bool queued = false;
    imported.onChanged = [&] {
        if (queued || !imported.isSaving()) return;
        queued = true;
        imported.saveAs(target, false, false, true);
        // A different file appears after the chooser accepted the name and
        // before the queued Save As can start. This suffix is absent in source.
        writeFile(orphan, "another writer's list");
    };
    imported.markEdited();
    WAIT_FOR(imported, error, !error.isEmpty() && !imported.isSaving());
    CHECK(error.contains(QFileInfo(orphan).fileName()));
    CHECK(!QFileInfo::exists(target) && contents(orphan) == "another writer's list");
    CHECK(imported.isDirty() && imported.path().isEmpty());
    const auto draft = imported.draftPath();
    CHECK(contents(draft) == text.toUtf8());
    CHECK(contents(ManuscriptPath::companion(draft, ".characters")).isEmpty());
    CHECK(contents(ManuscriptPath::companion(draft, ".dictionary")) == "Westerly\n");

    sidecars[1].value += "Harborside\n";
    imported.markEdited();
    WAIT_FOR(imported, error, imported.draftIsCurrent());
    CHECK(contents(ManuscriptPath::companion(draft, ".dictionary")) == sidecars[1].value);
    CHECK(QFile::remove(orphan));
    // Even a byte-identical existing companion belongs to the old destination.
    const auto dictionary = ManuscriptPath::companion(target, ".dictionary");
    writeFile(dictionary, sidecars[1].value);
    error.clear();
    imported.saveAs(target, false, false, true);
    WAIT_FOR(imported, error, !error.isEmpty() && !imported.isSaving());
    CHECK(!QFileInfo::exists(target) && contents(dictionary) == sidecars[1].value);
    CHECK(QFile::remove(dictionary));
    error.clear();
    imported.saveAs(target, false, false, true);
    WAIT_FOR(imported, error, !imported.isSaving());
    CHECK(error.isEmpty() && !imported.isDirty() && contents(target) == text.toUtf8());
    CHECK(contents(ManuscriptPath::companion(target, ".characters")).isEmpty());
    CHECK(contents(dictionary) == "Westerly\nHarborside\n");
    CHECK(!QFileInfo::exists(orphan));
}

void saveThroughHardLink(const QTemporaryDir &tmp)
{
    const auto original = tmp.filePath("Original.pretty.txt");
    const auto chosen = tmp.filePath("Other name.pretty.txt");
    const auto list = ManuscriptPath::companion(chosen, ".recurring");
    Fixture writer(original, "First edition.");
    std::error_code error;
    std::filesystem::create_hard_link(QFileInfo(original).filesystemAbsoluteFilePath(),
                                      QFileInfo(chosen).filesystemAbsoluteFilePath(), error);
    CHECK(!error && ManuscriptPath::same(original, chosen));
    writer.edit("Second edition.");
    writeFile(list, "Penguins");
    writer.store.saveAs(chosen, false);
    WAIT_FOR(writer.store, writer.error, !writer.store.isSaving());
    CHECK(writer.error.contains(list) && contents(list) == "Penguins");
    CHECK(contents(original) == "First edition." && contents(chosen) == contents(original));
    CHECK(QFile::remove(list));
    writer.error.clear();
    writer.store.saveAs(chosen, false);
    WAIT_FOR(writer.store, writer.error, !writer.store.isSaving());
    CHECK(writer.error.isEmpty() && writer.store.path() == QFileInfo(chosen).canonicalFilePath());
    CHECK(contents(original) == "First edition." && contents(chosen) == "Second edition.");
}

void copyCollisions(const QTemporaryDir &tmp)
{
    const QString source = tmp.filePath("North.pretty.txt");
    const QString target = tmp.filePath("South.pretty.txt");
    const QString orphan = tmp.filePath("Ship.pretty.txt");
    const auto recurring = ManuscriptPath::companion(target, ".recurring");
    const auto characters = ManuscriptPath::companion(source, ".characters");
    const QString journal = target + ".companions-pending";
    Fixture writer(source, "North");
    writeFile(target, "South");
    writer.store.captureFormat = [] { return DocumentStore::FormatState{}; };
    for (const auto &name : {target, orphan}) {
        for (const auto *suffix : {".characters", ".recurring", ".bookmarks", ".dictionary"}) {
            const auto occupied = ManuscriptPath::companion(name, suffix);
            writeFile(occupied, "Penguins\n");
            writer.error.clear();
            writer.store.saveAs(name, false);
            WAIT_FOR(writer.store, writer.error, !writer.store.isSaving());
            CHECK(writer.error.contains(occupied) && contents(occupied) == "Penguins\n");
            CHECK(writer.store.path() == source && contents(source) == "North");
            CHECK(contents(target) == "South" && !QFile::exists(orphan) && !QFile::exists(journal));
            CHECK(QFile::remove(occupied));
        }
    }

#ifndef Q_OS_WIN
    // A link created after choosing a free name cannot redirect the text
    // to another manuscript while leaving companions beside the link.
    writer.error.clear();
    writer.store.save();
    writer.store.saveAs(orphan, false);
    CHECK(QFile::link(target, orphan));
    WAIT_FOR(writer.store, writer.error, !writer.store.isSaving());
    CHECK(writer.error.contains(orphan) && writer.error.contains("symbolic link"));
    CHECK(writer.store.path() == source && contents(target) == "South" && QFileInfo(orphan).isSymLink());
    CHECK(QFile::remove(orphan));
#endif

    // An earlier interrupted transaction belongs to the destination. A
    // different manuscript's Save As must not finish it or erase its record.
    CHECK(FormatCompanion::stage(target, "Replacement", {}, true, &writer.error));
    const auto pending = contents(journal);
    writer.error.clear();
    writer.store.saveAs(target, false);
    WAIT_FOR(writer.store, writer.error, !writer.store.isSaving());
    CHECK(writer.error.contains(journal) && contents(journal) == pending && contents(target) == "South");
    CHECK(FormatCompanion::recover(target, &writer.error) && !QFile::exists(journal));

    writeFile(characters, "Captain\n");
    writer.store.captureFormat = [] {
        return DocumentStore::FormatState{{{".characters", QByteArray("Captain\n"), "Captain\n"}}};
    };
    const auto conflicting = ManuscriptPath::companion(target, ".characters");
    for (const auto *bytes : {"Captain\n", "Passenger\n"}) {
        writeFile(conflicting, bytes);
        writer.error.clear();
        writer.store.saveAs(target, false);
        WAIT_FOR(writer.store, writer.error, !writer.store.isSaving());
        CHECK(writer.error.contains(conflicting) && contents(conflicting) == bytes);
        CHECK(contents(target) == "South" && contents(characters) == "Captain\n");
        CHECK(QFile::remove(conflicting));
    }

    // Simulate an outside writer arriving between approval and the actual
    // save, while another request still owns the manuscript worker.
    writer.error.clear();
    writer.store.save();
    writer.store.saveAs(target, false);
    writeFile(recurring, "Penguins\n");
    WAIT_FOR(writer.store, writer.error, !writer.store.isSaving());
    CHECK(writer.error.contains(recurring) && contents(recurring) == "Penguins\n");
    CHECK(contents(target) == "South" && !QFile::exists(conflicting) && !QFile::exists(journal));
    CHECK(QFile::remove(recurring));
    writer.error.clear();
    writer.store.saveAs(target, false);
    WAIT_FOR(writer.store, writer.error, !writer.store.isSaving());
    CHECK(writer.error.isEmpty() && writer.store.path() == target && contents(target) == "North");
    CHECK(contents(source) == "North" && contents(characters) == contents(conflicting));
}

void interruptedCopy(const QTemporaryDir &tmp)
{
    const QString path = tmp.filePath("Interrupted copy.pretty.txt");
    const QString journal = path + ".companions-pending";
    const auto received = ManuscriptPath::companion(path, ".dictionary");
    const auto unexpected = ManuscriptPath::companion(path, ".bookmarks");
    const QVector<FormatCompanion::Sidecar> captured{{".dictionary", std::nullopt, "Seasalt\n"}};
    QString error;
    writeFile(path, "Earlier destination");
    CHECK(FormatCompanion::stage(path, "Copy", captured, true, &error));
    const auto record = contents(journal);
    writeFile(received, "Another dictionary");
    CHECK(!FormatCompanion::recover(path, &error) && error.contains(received));
    CHECK(!FormatCompanion::finish(path, &error, FormatCompanion::Completion::Refused));
    CHECK(contents(journal) == record && contents(received) == "Another dictionary");
    CHECK(QFile::remove(received));
    writeFile(unexpected, "Someone else's bookmarks");
    // Interruption before or after replacing the manuscript must preserve
    // both the recovery record and any new file the writer did not approve.
    CHECK(!FormatCompanion::recover(path, &error) && error.contains(unexpected));
    CHECK(!FormatCompanion::finish(path, &error, FormatCompanion::Completion::Refused));
    CHECK(contents(journal) == record && !QFile::exists(received));
    writeFile(path, "Copy");
    CHECK(!FormatCompanion::finish(path, &error));
    CHECK(contents(journal) == record && !QFile::exists(received));
    CHECK(!FormatCompanion::recover(path, &error) && contents(unexpected) == "Someone else's bookmarks");
    CHECK(QFile::remove(unexpected));
    writeFile(received, "Another dictionary");
    CHECK(!FormatCompanion::recover(path, &error) && error.contains(received));
    CHECK(contents(received) == "Another dictionary" && contents(journal) == record);
    CHECK(QFile::remove(received));
    CHECK(FormatCompanion::recover(path, &error) && contents(received) == "Seasalt\n");
    CHECK(contents(path) == "Copy" && !QFile::exists(journal));
    CHECK(FormatCompanion::recover(path, &error));
    // When the previous and proposed text are identical, refusing to write
    // must not turn a failed Save As into a successful companion transfer.
    CHECK(QFile::remove(received));
    CHECK(FormatCompanion::stage(path, "Copy", captured, true, &error));
    CHECK(FormatCompanion::finish(path, &error, FormatCompanion::Completion::Refused));
    CHECK(!QFile::exists(received) && !QFile::exists(journal));
}

void paragraphSnapshotDuringSave(const QString& path)
{
    Fixture f(path, "old");
    QStringList paragraphs{QStringLiteral("━ Heading"), QStringLiteral("\t«word»  "), {}, {}};
    f.store.setParagraphSnapshotProvider([&] { return paragraphs; });
    f.edit(paragraphs.join(u'\n'));
    const auto expected = f.text.toUtf8();
    f.store.save();
    paragraphs[1] = QStringLiteral("A newer edit.");
    paragraphs.append(QStringLiteral("Another paragraph."));
    f.edit(paragraphs.join(u'\n'));
    WAIT_FOR(f.store, f.error, !f.store.isSaving());
    CHECK(contents(path) == expected && f.store.isDirty());
    f.store.save();
    WAIT_FOR(f.store, f.error, !f.store.isSaving());
    CHECK(contents(path) == f.text.toUtf8() && !f.store.isDirty());
}

void oneSecondTargetUsesQuietTimeAndRemainsBounded()
{
    LiveSaveSchedule schedule;
    CHECK(schedule.delayUntilSave(0, 1000) == -1);
    schedule.edited(10);
    CHECK(schedule.delayUntilSave(100, 1000) == 910);
    schedule.edited(920);
    CHECK(schedule.delayUntilSave(1010, 1000) == 210);
    CHECK(schedule.delayUntilSave(1219, 1000) == 1);
    CHECK(schedule.delayUntilSave(1220, 1000) == 0);
    for (qint64 now = 1100; now <= 5900; now += 100) schedule.edited(now);
    CHECK(schedule.delayUntilSave(6000, 1000) == 10);
    schedule.edited(6009);
    CHECK(schedule.delayUntilSave(6010, 1000) == 0);
    schedule.reset();
    CHECK(schedule.delayUntilSave(6010, 1000) == -1);
    schedule.edited(9010);
    CHECK(schedule.delayUntilSave(9010, 1000) == 1000);
}
void automaticSaveWaitsForAnIndivisibleEdit(const QString &path)
{
    Fixture f(path, "Original");
    bool pasteInProgress = true;
    f.store.editInProgress = [&] { return pasteInProgress; };
    f.store.configureLiveSave(true, 1);
    f.edit("Partial paste");
    bool deadlinePassed = false;
    QTimer::singleShot(1350, [&] { deadlinePassed = true; });
    WAIT_FOR(f.store, f.error, deadlinePassed);
    CHECK(f.snapshots == 0 && contents(path) == "Original");
    f.edit(QStringLiteral("Complete paste — including the end.\n\n"));
    pasteInProgress = false;
    WAIT_FOR(f.store, f.error, !f.store.isDirty());
    CHECK(f.snapshots == 1 && contents(path) == f.text.toUtf8());
}

void discardCancelsAnUntitledDraftBeforePublication()
{
    const auto previousDrafts = DocumentStore::recoveryDrafts();
    QSemaphore entered, resume;
    DocumentStore store(nullptr, [&] { entered.release(); resume.acquire(); });
    int published = 0, closed = 0;
    QString error;
    store.setSnapshotProvider([] { return QStringLiteral("Untitled draft to discard"); });
    store.captureFormat = [] {
        DocumentStore::FormatState format;
        format.companions.append({".characters", std::nullopt, "Cèlia, the pilot\n"});
        return format;
    };
    store.onPublished = [&](const QString &, const QByteArray &) { ++published; };
    store.onReadyToClose = [&] { ++closed; };
    store.onError = [&](const QString &message) { error=message; };
    store.configureLiveSave(true,1);
    store.markEdited();
    WAIT_FOR(store,error,entered.available()>0);
    entered.acquire();
    store.beginCloseConfirmation();
    store.discardAndClose();
    // Discard must finish only after the worker can no longer publish.
    resume.release(2);
    WAIT_FOR(store,error,closed==1 && !store.isSaving());
    CHECK(published == 0 && error.isEmpty() && store.draftPath().isEmpty());
    CHECK(DocumentStore::recoveryDrafts()==previousDrafts);
    const QDir stateDir(QDir(QString::fromUtf8(qgetenv("XDG_DATA_HOME"))).filePath("prettywriter/drafts"));
    if (stateDir.exists()) {
        QDirIterator entries(stateDir.path(),QStringList{"*.characters*","*.companions-pending"},QDir::Files,QDirIterator::Subdirectories);
        CHECK(!entries.hasNext());
    }
}

void blockedWriterAndSecondManuscript(const QTemporaryDir &tmp, bool requestManualSave)
{
    const auto kind = requestManualSave ? QStringLiteral("manual") : QStringLiteral("automatic");
    const QString first = tmp.filePath(QStringLiteral("Cèlia %1.pretty.txt").arg(kind));
    const QString second = tmp.filePath(QStringLiteral("Second %1.pretty.txt").arg(kind));
    const auto firstNames = ManuscriptPath::companion(first, ".characters");
    const auto secondNames = ManuscriptPath::companion(second, ".characters");
    writeFile(first, "Original");
    writeFile(firstNames, "Marina\n");
    writeFile(secondNames, "Isabel\n");
    FormatCompanion::Sidecar characters{".characters", QByteArray("Marina\n"), "Marina\nCèlia\n"};
    const auto firstSnapshotNames = characters.value;
    QSemaphore entered, resume;
    DocumentStore blocked(nullptr, [&] { entered.release(); resume.acquire(); });
    QString text, error;
    QStringList publications, errors;
    CHECK(blocked.open(first, false, &text, &error));
    blocked.setSnapshotProvider([&] { return text; });
    blocked.captureMetadata = [&] { return text.toUtf8(); };
    blocked.captureFormat = [&] { return DocumentStore::FormatState{{characters}}; };
    blocked.onFormatPublished = [&](const QString &path, const DocumentStore::FormatState &saved) {
        CHECK(path == first && saved.companions.size() == 1);
        characters.opened = saved.companions.first().value;
    };
    blocked.onPublished = [&](const QString &path, const QByteArray &snapshot) {
        CHECK(path == first);
        publications << QString::fromUtf8(snapshot);
    };
    blocked.onError = [&](const QString &message) { errors << message; };
    blocked.configureLiveSave(true, 1);
    text = "First complete revision";
    blocked.markEdited();
    WAIT_FOR(blocked, error, entered.available() > 0);
    entered.acquire();
    for (int i = 0; i < 20; ++i) {
        text += QChar(u'a' + i);
        characters.value += "Sailor " + QByteArray::number(i) + "\n";
        blocked.markEdited();
    }
    const QString latest = text;
    CHECK(publications.isEmpty() && contents(first) == "Original" && blocked.isDirty());
    CHECK(contents(firstNames) == "Marina\n");
    Fixture other(second, "Other");
    const QByteArray otherNames = "Isabel\nNora\n";
    other.store.captureFormat = [&] {
        return DocumentStore::FormatState{{{".characters", QByteArray("Isabel\n"), otherNames}}};
    };
    other.edit(QStringLiteral("Second manuscript — independent.\n\n"));
    other.store.save();
    WAIT_FOR(other.store, other.error, !other.store.isDirty());
    CHECK(contents(second) == other.text.toUtf8() && contents(secondNames) == otherNames);
    CHECK(other.published.size() == 1 && other.published.first().second == other.text.toUtf8());
    if (requestManualSave) blocked.save();
    resume.release();
    WAIT_FOR(blocked, error, entered.available() > 0);
    entered.acquire();
    CHECK(publications == QStringList{"First complete revision"} && blocked.isDirty());
    CHECK(contents(first) == "First complete revision" && contents(firstNames) == firstSnapshotNames);
    resume.release();
    WAIT_FOR(blocked, error, !blocked.isSaving() && !blocked.isDirty());
    CHECK(publications.size() == 2 && publications.last() == latest && contents(first) == latest.toUtf8());
    CHECK(contents(firstNames) == characters.value && contents(secondNames) == otherNames);
    CHECK(contents(second) == other.text.toUtf8() && other.published.size() == 1);
    CHECK(errors.isEmpty());
    DocumentStore reopened;
    CHECK(reopened.open(first, false, &text, &error) && text == latest);
}
void rejectUnrepresentableSnapshot(const QString &path)
{
    Fixture f(path, "legible");
    f.edit(QString::fromLatin1("first\0second", 12));
    f.store.saveAndClose();
    WAIT_FOR(f.store, f.error, !f.store.isSaving());
    CHECK(f.closures == 0 && !f.error.isEmpty());
    CHECK(f.published.isEmpty());
    CHECK(contents(path) == "legible");
}

} // namespace

int main(int argc, char **argv)
{
    QTemporaryDir work;
    CHECK(work.isValid());
    qputenv("XDG_DATA_HOME", QFile::encodeName(work.filePath("private-data")));
    QCoreApplication application(argc, argv);
    const auto unknown = ManuscriptPath::lockError("Unsure.pretty.txt", QLockFile::UnknownError);
    CHECK(unknown.contains("Unsure.pretty.txt") && unknown.contains("did not report why"));
    oneSecondTargetUsesQuietTimeAndRemainsBounded();
    blockedWriterAndSecondManuscript(work, false);
    blockedWriterAndSecondManuscript(work, true);
    automaticSaveWaitsForAnIndivisibleEdit(work.filePath("long-paste.pretty.txt"));
    discardCancelsAnUntitledDraftBeforePublication();
    datedBackupAndLatestClose(work.filePath(QStringLiteral("Títol 日本 🐦.txt")));
    oldSnapshotCannotMarkNewEditSaved(work.filePath("revisions.txt"));
    closeWithNewerQueuedEdit(work.filePath("discard-queued.txt"));
    guardedDiscardBeforePublication(work.filePath("cancel.txt"));
    closedDialogSuspendsDeadline(work.filePath("deadline.txt"));
    closeDuringAutomaticSave(work.filePath("automatic-close.txt"));
    conflictRecoveryAndSaveAs(work.filePath("conflict.txt"));
    laterRecoveryKeepsCurrentCompanions(work.filePath("recovery.pretty.txt"));
    queuedSaveAsRespectsChosenDestination(work.filePath("new-destination.txt"), false);
    queuedSaveAsRespectsChosenDestination(work.filePath("existing-destination.txt"), true);
    untitledAndRecovered(work.filePath("recovered.txt"));
    importedFamily(work.filePath("From.Crumb.pretty.txt"));
    saveThroughHardLink(work);
    copyCollisions(work);
    interruptedCopy(work);
    manuscriptOutput(work.filePath("canonical.txt"));
    paragraphSnapshotDuringSave(work.filePath("paragraph-snapshot.txt"));
    rejectUnrepresentableSnapshot(work.filePath("invalid.txt"));
    std::puts("Document storage, live-save and close tests passed.");
}
