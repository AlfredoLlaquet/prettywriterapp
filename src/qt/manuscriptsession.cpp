#include "cloudstorage.h"
#include "formatcompanion.h"
#include "manuscriptsession.h"
#include <QAction>
#include "mainwindow.h"
#include "commandshortcuts.h"
#include "bookmarks.h"
#include "commandicons.h"
#include "documentstore.h"
#include "documentformats.h"
#include "manuscripteditor.h"
#include "manuscriptlinks.h"
#include "manuscriptreferences.h"
#include "manuscriptoptions.h"
#include "textcompanion.h"
#include "manuscriptpath.h"
#include "manuscripttext.h"
#include "preferences.h"
#include "searchpanel.h"
#include "savedestination.h"
#include "manuscripttext.h"
#include <QTextBlock>
#include <QScopedValueRollback>
#include <QStandardPaths>
#include "spellcheck.h"
#include "synonympanel.h"
#include "synonymwriting.h"
#include "wordtools.h"

#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QCryptographicHash>
#include <QJsonDocument>
#include <QFileInfo>
#include <QRegularExpression>
#include <QTextBlock>
#include <QScopedValueRollback>
#include <QTimer>

namespace {
// DailyCount uses this path solely to choose a statistics record. A drive
// manuscript should keep its count when it opens in another temporary folder.
QString dailyCountKey(const QString &path)
{
    const auto source = Cloud::reference(path);
    if (source.isEmpty()) return path;
    const auto id = QCryptographicHash::hash(QJsonDocument(source).toJson(QJsonDocument::Compact),
                                              QCryptographicHash::Sha256);
    return Cloud::root() + QString::fromLatin1(id.toHex());
}

QString unusedManuscriptPath(const QString &preferred, const std::function<bool(const QString &)> &available)
{
    if (available(preferred)) return preferred;
    const QString stem = preferred.chopped(QStringLiteral(".pretty.txt").size());
    for (int copy = 2; ; ++copy) {
        const QString name = stem + QStringLiteral(" (%1).pretty.txt").arg(copy);
        if (available(name)) return name;
    }
}

QString importDraftKey(const QString &draft)
{
    return QStringLiteral("imported-drafts/") + QFileInfo(draft).fileName();
}

QWidget *makePanelContainer(ManuscriptEditor *editor, MainWindow *window)
{
    auto *container = new QWidget(editor);
    // Keep document ownership for modeless tools. The parked controls must
    // inherit the window's complete interface font instead of the writing font.
    auto font = window->font();
    font.setResolveMask(QFont::AllPropertiesResolved);
    container->setFont(font);
    return container;
}
}

ManuscriptSession::ManuscriptSession(MainWindow *host, Preferences &preferences, int untitledNumber)
    : QObject(host), host_(host), prefs_(preferences), untitledNumber_(untitledNumber),
      editor_(new ManuscriptEditor), parkedPanels_(makePanelContainer(editor_, host)),
      search_(new SearchPanel(editor_, &prefs_.settings(), parkedPanels_)),
      synonyms_(new SynonymPanel(editor_->document(), parkedPanels_)),
      side_(new NavigationPanel(editor_, &prefs_.settings(), parkedPanels_)),
      store_(new DocumentStore(this))
{
    editor_->setObjectName("manuscript");
    editor_->onOpenLink = [this](const QString& address) { followAddress(address); };
    editor_->onEditImage = [this](const QTextCursor &target) { host_->shortcuts_->invokeAt("editImage", target); };
    editor_->onContextMenu = [this](const QPoint &point, bool keyboard) {
        if (host_->active_ == this) host_->shortcuts_->showContextMenu(point, keyboard);
    };
    editor_->setAccessibleName(tr("Manuscript"));
    editor_->onEditDivider = [this] { host_->chooseDivider(true); };
    editor_->onPasteRefused = [this](const QString& message) { showNotice(message); };
    parkedPanels_->setObjectName("inactiveTabPanels");
    parkedPanels_->hide();
    options_ = new ManuscriptOptions(editor_, store_, this);
    TextCompanion::preparePublication = [](const QString& path, QString*) {
        auto* tab = MainWindow::findOpen(path);
        if (tab && (tab->path().isEmpty() ||
                    (tab->pendingLegacy_ && ManuscriptPath::same(path, tab->path()))))
            return TextCompanion::Publication::Deferred;
        return TextCompanion::Publication::Ready;
    };
    store_->captureFormat = [this] {
        DocumentStore::FormatState format { {}, pendingLegacy_, !suggestedImportPath_.isEmpty() };
        bookmarks_->appendSnapshot(format.companions);
        synonyms_->appendSnapshot(format.companions);
        spelling_->appendSnapshot(format.companions);
        return format;
    };
    store_->onFormatPublished = [this](const QString& name, const DocumentStore::FormatState& format) {
        // Acknowledge only the revision transferred by the worker. New edits
        // made in a dialog during the write remain pending at the new path.
        bookmarks_->adoptSnapshot(name, format.companions);
        synonyms_->adoptSnapshot(name, format.companions);
        spelling_->adoptSnapshot(name, format.companions);
    };
    editor_->onViPrompt = [this](const QString &prompt) {
        setStatusMessage(prompt.isEmpty() ? store_->status() : host_->shortcuts_
            ? host_->shortcuts_->adjustText(prompt, ShortcutContext::Movement) : prompt);
    };
    store_->editInProgress = [this] { return editor_->editInProgress(); };
    store_->setParagraphSnapshotProvider([this] { return editor_->model().snapshotParagraphs(); });
    store_->captureMetadata = [this] {
        bookmarks_->captureForSave();
        return editor_->model().dailySnapshot();
    };
    savedFeedback_.setSingleShot(true);
    connect(&savedFeedback_, &QTimer::timeout, this, [this] {
        if (host_->active_ == this) host_->updateFooter();
    });
    store_->onPublished = [this](const QString &path, const QByteArray &metadata) {
        const QString error = editor_->model().publishDailySnapshot(dailyCountKey(path), metadata);
        if (!error.isEmpty()) showNotice(error);
        if (path == store_->draftPath()) {
            companionDraft_ = path;
            if (!suggestedImportPath_.isEmpty() && !prefs_.settings().contains(importDraftKey(path))) {
                prefs_.settings().setValue(importDraftKey(path), suggestedImportPath_);
                prefs_.settings().sync();
            }
        }
        if (path == store_->path()) {
            // The store completes requests in order. Only publishing a named
            // manuscript resolves a save failure, even if a draft succeeded.
            saveProblem_.clear();
            savedFeedback_.start(1600);
            const bool converted = pendingLegacy_;
            pendingLegacy_ = false;
            legacyLines_.clear();
            legacyPositions_.clear();
            if (ManuscriptPath::same(path, pendingSavePath_)) pendingSavePath_.clear();
            QString error;
            if (!bookmarks_->publishSave(&error)) showNotice(error);
            if (converted)
                updateCompanions(CompanionAction::Flush);
            if (store_->draftPath().isEmpty() && !companionsPending() &&
                !removeDraftCompanions(&error)) showNotice(error);
            if (Cloud::isCloud(path)) Cloud::published(prefs_, path);
        }
    };
    bookmarks_ = new Bookmarks(editor_,
        [this] { return editor_->textCursor().blockNumber() + 1 + editor_->virtualRows(); },
        editor_->document(),
        [this](int line) {
            const auto &model = editor_->model();
            const auto &record = model.record(line - 1);
            return model.isGeneric() ? record.text : record.title;
        },
        [this](int line) {
            const auto block = editor_->document()->findBlockByNumber(line - 1);
            if (block.isValid()) jump(block.position());
        });
    spelling_ = new SpellCheck(editor_, editor_);
    synonymWriting_ = new SynonymWriting(editor_, synonyms_->matcher());
    words_ = new WordTools(editor_);
    words_->onNotice = [this](const QString &message) { showNavigationStatus(message); };
    connectWritingTools();
    editor_->model().onDailyCountError = [this](const QString &error) { showNotice(error); };
    store_->documentLabel = [this] { return label(); };
    store_->onChanged = [this] { changed(); if (host_->workspaceChanged) host_->workspaceChanged(false); };
    store_->onError = [this](const QString &error) {
        if (!store_->hasQueuedSaveAs()) {
            if (pendingSavePath_ != store_->path()) Cloud::release(prefs_, pendingSavePath_);
            pendingSavePath_.clear();
        }
        if (host_->closingSession_ == this) {
            host_->selectSession(this);
            host_->cancelClose();
        }
        saveProblem_ = error;
        if (host_->active_ == this) host_->updateFooter();
    };
    store_->onPicturesCopied = [this](const QStringList &original, const QStringList &portable) {
        QScopedValueRollback<bool> loading(loading_, true);
        const auto current = editor_->model().snapshotParagraphs();
        QTextCursor edit(editor_->document());
        edit.beginEditBlock();
        for (int i = 0; i < original.size(); ++i) {
            if (original[i] == portable[i]) continue;
            // Do not undo edits made while the worker was saving pictures.
            const int row = current.value(i) == original[i] ? i : current.indexOf(original[i]);
            if (row >= 0)
                ManuscriptText::updateBlock(editor_->document()->findBlockByNumber(row), original[i], portable[i]);
        }
        edit.endEditBlock();
    };
    store_->onPathChanged = [this](const QString &previous, const QString &target) {
        editor_->setManuscriptFile(target);
        configureSaving(target);
        pendingSavePath_.clear();
        suggestedImportPath_.clear();
        if (!loading_) {
            const QString dailyError = editor_->model().saveDailyCountAs(dailyCountKey(target));
            if (!dailyError.isEmpty()) showNotice(dailyError);
            if (!updateCompanions(CompanionAction::SaveAs, target)) {
                store_->keepEditing();
                if (host_->closingSession_ == this) host_->cancelClose();
            } else if (previous != target && Cloud::isCloud(previous)) {
                Cloud::resolveConflict(previous);
                Cloud::release(prefs_, previous);
            }
        }
        if (host_->active_ == this && host_->isActiveWindow()) prefs_.remember(target);
        changed();
    };
    store_->onSaveAsNeeded = [this] { chooseFile(true); };
    store_->onReadyToClose = [this] { host_->closeReady(this); };
    side_->jumpTo = [this](int pos, bool alignTop) { jump(pos, alignTop); };
    search_->recordOrigin = [this](const QTextCursor &c) { trail_.remember(c); };
    editor_->model().observe(this, [this](const CrumbChange &change) {
        if ((change.modeChanged || change.titlesChanged) && host_->active_ == this) host_->updateModeControls();
        else if (change.textChanged && !loading_ && host_->active_ == this) host_->updateMediaActions();
        if (!loading_ && (change.textChanged || change.markerConfirmed)) {
            store_->markEdited();
            bookmarks_->refresh();
            if (host_->active_ == this && host_->isActiveWindow()) prefs_.remember(store_->path());
        }
    });
    connect(editor_, &QPlainTextEdit::cursorPositionChanged, this, [this] {
        if (savedFeedback_.isActive()) {
            savedFeedback_.stop();
            if (host_->active_ == this) host_->updateFooter();
        }
        if (host_->active_ == this) host_->syncFormattingTools();
        if (host_->workspaceChanged && !loading_) host_->workspaceChanged(false);
        if (!loading_ && host_->active_ == this && host_->isActiveWindow()) prefs_.remember(store_->path());
    });

    connect(editor_, &QPlainTextEdit::selectionChanged, this, [this] {
        if (host_->active_ == this) host_->syncFormattingTools();
    });

    // A new window can still have the preceding desktop palette while Qt
    // delivers its theme change. Every tab starts with the chosen editor palette.
    applyPreferences(prefs_.applyControlTheme());
    changed();
}

ManuscriptSession::~ManuscriptSession()
{
    editor_->onViPrompt = {};
    editor_->model().onDailyCountError = {};
    store_->documentLabel = {};
    store_->editInProgress = {};
    store_->onChanged = {};
    store_->onError = {};
    store_->onSaveAsNeeded = {};
    store_->onReadyToClose = {};
    store_->onPicturesCopied = {};
    store_->onPathChanged = {};
    store_->captureMetadata = {};
    store_->captureFormat = {};
    store_->onFormatPublished = {};
    store_->onPublished = {};
    bookmarks_->onChanged = {};
    synonyms_->onChanged = {};
    delete synonymWriting_; // Disconnect from the matcher while both panels are alive.
    delete spelling_; // Its viewport callbacks belong to the still-live editor.
    // A search or occurrence worker may still reference the document during
    // its teardown. Destroy document clients before deleting their editor.
    delete search_;
    delete side_;
    delete synonyms_;
    delete bookmarks_;
    delete words_;
    delete options_;
    delete editor_;
}

bool ManuscriptSession::load(const QString& name, bool recovery, int interpretation, const QString& encoding)
{
    loading_ = true;
    QString text, error;
    if (!FormatCompanion::recover(name, &error)) {
        loading_ = false;
        showNotice(error);
        return false;
    }
    const bool legacy = !recovery && interpretation >= 2;
    bool ok = recovery ? store_->openDraft(name, &text, &error)
                       : store_->open(name, prefs_.enabled("backup"), &text, &error, encoding);
    // Decode the actual source before an explicitly requested legacy conversion.
    if (!ok && !recovery && encoding.isEmpty()) {
        QFile input(name);
        if (input.open(QIODevice::ReadOnly)) {
            const auto bytes = input.readAll();
            const auto inspection = DocumentFormats::inspectText(bytes);
            if (!inspection.encodingReason.isEmpty()) {
                QString chosen;
                if (DocumentFormats::chooseDecoder(host_, bytes, inspection, &chosen))
                    ok = store_->open(name, prefs_.enabled("backup"), &text, &error, chosen);
                else
                    error.clear();
            }
        }
    }
    if (ok) {
        showNotice({});
        trail_.clear();
        search_->reset();
        words_->closeThesaurus();
        cancelCommand();
        companionDraft_ = recovery ? name : QString();
        suggestedImportPath_ = recovery ? prefs_.settings().value(importDraftKey(name)).toString() : QString();
        options_->closeComparison();
        pendingLegacy_ = false;
        legacyLines_.clear();
        legacyPositions_.clear();
        if (legacy) {
            text = FormatCompanion::convert(text, false, &legacyLines_, &legacyPositions_,
                interpretation == 3 ? FormatCompanion::LegacyTitles::Inferred : FormatCompanion::LegacyTitles::Explicit);
            pendingLegacy_ = true;
        }
        configureSaving(store_->path());
        if (!recovery && !cloudProvider_.isEmpty() && !store_->backupPath().isEmpty())
            Cloud::backUpOnDrive(prefs_, store_->path(), store_->backupPath());
        editor_->loadText(text);
        openingCaret_ = editor_->isVisible() ? -1 : editor_->textCursor().position();
        const QString dailyError = editor_->model().openDailyCount(recovery ? name : dailyCountKey(store_->path()));
        if (!dailyError.isEmpty()) showNotice(dailyError);
        side_->reset();
        updateCompanions(CompanionAction::Open, recovery ? name : store_->path());
        if (recovery) showNotice("Recovered an unsaved manuscript. Use Save As to give it a filename.");
        prefs_.remember(store_->path());
    } else {
        showNotice(error);
    }
    loading_ = false;
    changed();
    return ok;
}

QString ManuscriptSession::path() const { return store_->path(); }

bool ManuscriptSession::setupCrumbImport(const QString &sourcePath, const QString &convertedText,
                                        const QVector<FormatCompanion::Sidecar> &companions, QString *error)
{
    // All controllers initially belong to a fresh, untitled tab. In-memory edits
    // can only be published to its private draft or a separately chosen destination.
    {
        QScopedValueRollback<bool> loading(loading_, true);
        editor_->setShowManuscriptMarkup(false);
        editor_->loadText(convertedText);
        editor_->jumpTo(0);
        for (const auto &entry : companions) {
            bool ok;
            if (entry.suffix == ".bookmarks") {
                ok = bookmarks_->importBytes(entry.value, error);
            } else if (entry.suffix == ".dictionary") {
                ok = spelling_->importBytes(entry.value, error);
            } else if (entry.suffix == ".characters" || entry.suffix == ".recurring") {
                ok = synonyms_->importBytes(entry.value, entry.suffix == ".recurring", error);
            } else {
                if (error) *error = tr("Unknown manuscript companion %1.").arg(entry.suffix);
                return false;
            }
            if (!ok) return false;
        }
    }
    const QFileInfo source(sourcePath);
    QString name = source.fileName();
    if (!name.endsWith(".pretty.txt", Qt::CaseInsensitive)) {
        if (name.endsWith(".txt", Qt::CaseInsensitive)) name.chop(4);
        name = ManuscriptPath::nativeName(name.isEmpty() ? tr("Manuscript") : name);
    }
    suggestedImportPath_ = source.absoluteDir().filePath(name);
    store_->markEdited();
    return true;
}

void ManuscriptSession::applyPreferences(const QPalette &p)
{
    editor_->setPaperPalette(p);
    editor_->setPaperActive(host_->isActiveWindow());
    const QFont font = prefs_.manuscriptFont();
    editor_->setWritingSpacing(prefs_.writingSpacing());
    editor_->setViewFonts(font, prefs_.rawFont());
    editor_->setSmartLists(prefs_.enabled("smart-lists"), prefs_.enabled("number-headings"));
    editor_->setSmartPunctuation(prefs_.enabled("smart-punctuation"));
    editor_->setCopyDeletedText(prefs_.enabled("copy-deleted"));
    synonymWriting_->applySettings(prefs_.synonymSettings());
    spelling_->setEnabled(prefs_.enabled("spell-check"));
    configureSaving(path());
    side_->updateCurrent();
}

void ManuscriptSession::configureSaving(const QString &name)
{
    const bool cloud = Cloud::isCloud(name);
    cloudProvider_ = cloud ? Cloud::readRecord(name)["provider"].toString() : QString();
    store_->configureLiveSave(prefs_.autoSaveEnabled(cloud), prefs_.saveDelay(cloud));
}

QString ManuscriptSession::label() const
{
    if (!cloudProvider_.isEmpty()) return QFileInfo(path()).fileName() + " · " + cloudProvider_;
    if (!path().isEmpty()) return QFileInfo(path()).fileName();
    return untitledNumber_ == 1 ? tr("Untitled") : tr("Untitled %1").arg(untitledNumber_);
}

bool ManuscriptSession::needsConfirmation() const
{
    return store_->needsCloseConfirmation() || (!pendingLegacy_ && companionsPending());
}

bool ManuscriptSession::removeDraftCompanions(QString *error)
{
    if (companionDraft_.isEmpty()) return true;
    for (const auto* suffix : { ".characters", ".recurring", ".dictionary", ".bookmarks" }) {
        const auto sidecar = ManuscriptPath::companion(companionDraft_, QLatin1String(suffix));
        if (QFileInfo::exists(sidecar) && !QFile::remove(sidecar)) {
            *error = tr("Could not remove the private recovery companion %1.").arg(sidecar);
            return false;
        }
    }
    prefs_.settings().remove(importDraftKey(companionDraft_));
    companionDraft_.clear();
    return true;
}

void ManuscriptSession::changed()
{
    editor_->setManuscriptFile(path());
    if (!editor_->viSelectionActive() && !commandPending())
        statusMessage_ = synonymHint_.isEmpty() ? store_->status() : synonymHint_;
    host_->sessionChanged(this);
}

void ManuscriptSession::setStatusMessage(const QString &message)
{
    statusMessage_ = message;
    if (host_->active_ == this) host_->updateFooter();
}

void ManuscriptSession::showNotice(const QString &message)
{
    if (message.isEmpty()) saveProblem_.clear();
    noticeMessage_ = message;
    if (host_->active_ == this) host_->updateFooter();
}

void ManuscriptSession::showNavigationStatus(const QString &message)
{
    setStatusMessage(message);
    QTimer::singleShot(2500, this, [this, message] {
        if (statusMessage_ == message && !editor_->viSelectionActive() && !commandPending()) changed();
    });
}

void ManuscriptSession::chooseFile(bool saving)
{
    if (chooser_) {
        if (saving && chooser_->acceptMode() != QFileDialog::AcceptSave) {
            chooser_->close();
            chooser_.clear();
        } else {
            chooser_->raise();
            chooser_->activateWindow();
            return;
        }
    }
    const auto destination = Cloud::chooseDestination(prefs_, host_,
        saving ? tr("Where do you want to save the manuscript?") : tr("Where do you want to open a manuscript from?"),
        Cloud::isCloud(path()));
    auto cancel = [this] {
        store_->keepEditing();
        if (host_->closingSession_ == this) host_->cancelClose();
    };
    if (destination == Cloud::Destination::Cancel) {
        if (saving) cancel();
        return;
    }
    if (destination == Cloud::Destination::Drive) {
        auto open = [](const QString &file) { return MainWindow::findOpen(file) != nullptr; };
        if (!saving) {
            host_->openFromDrive();
            return;
        }
        const auto suggestion = !suggestedImportPath_.isEmpty() ? QFileInfo(suggestedImportPath_).fileName()
            : !path().isEmpty() ? QFileInfo(path()).fileName()
            : editor_->model().isGeneric() ? QString("Manuscript") : QString("Crumbs");
        const auto name = Cloud::chooseOutput(prefs_, host_, suggestion, open);
        if (name.isEmpty()) { cancel(); return; }
        editor_->finishTyping();
        pendingSavePath_ = name;
        Cloud::rememberCopy(prefs_, name);
        store_->saveAs(name, false, false, true);
        return;
    }
    auto *dialog = new SaveDestinationDialog(editor_, saving ? tr("Save Manuscript As") : tr("Open Manuscript"));
    auto available = [](const QString &name) {
        return !MainWindow::findOpen(name) && FormatCompanion::occupiedMembers(name, true).isEmpty();
    };
    if (saving) {
        dialog->setOption(QFileDialog::DontUseNativeDialog);
        dialog->checkName = [this, available](const QString &entered, QString *message) {
            const QString name = ManuscriptPath::nativeName(entered);
            if (!host_->canWritePath(this, name)) {
                *message = tr("%1 is already open in Pretty Writer. Choose another filename.").arg(name);
                return name;
            }
            if (QFileInfo(name).isSymLink()) {
                *message = tr("%1 is a symbolic link. Choose a new name to keep the manuscript and its companion files together.").arg(name);
                return unusedManuscriptPath(name, available);
            }
            if (!ManuscriptPath::same(path(), name, ManuscriptPath::Identity::Name)) {
                const auto occupied = FormatCompanion::occupiedMembers(name, !suggestedImportPath_.isEmpty());
                if (!occupied.isEmpty()) {
                    *message = tr("These files already exist. Use the suggested name or enter another name to keep them separate.\n%1")
                                   .arg(occupied.join(u'\n'));
                    return unusedManuscriptPath(name, available);
                }
            }
            return name;
        };
    }
    chooser_ = dialog;
    connect(dialog, &QDialog::finished, this, [this, dialog, saving](int result) {
        if (chooser_ == dialog) chooser_.clear();
        // Wait until Qt has hidden Open. Returning focus to the window
        // that launched it can steal the next keystroke from another tab.
        if (!saving && result == QDialog::Accepted) {
            QPointer<ManuscriptSession> last;
            for (const auto &file : dialog->selectedFiles()) {
                auto *open = MainWindow::findOpen(file);
                if (host_->openDocumentInTab(file)) last = open ? open : host_->active_;
            }
            if (last) {
                if (last->host_->active_ == last) last->host_->activateManuscript(false);
                return;
            }
        }
        if (host_->active_ == this) host_->restoreEditorFocus(dialog);
    });
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowModality(Qt::NonModal);
    dialog->setAcceptMode(saving ? QFileDialog::AcceptSave : QFileDialog::AcceptOpen);
    dialog->setFileMode(saving ? QFileDialog::AnyFile : QFileDialog::ExistingFiles);
    dialog->setNameFilters({tr("Pretty Writer™ manuscripts (*.pretty.txt)"), tr("All files (*)")});
    if (saving && !suggestedImportPath_.isEmpty()) {
        dialog->setDirectory(QFileInfo(suggestedImportPath_).absolutePath());
        dialog->selectFile(QFileInfo(unusedManuscriptPath(suggestedImportPath_, available)).fileName());
    } else {
        if (Cloud::isCloud(path())) dialog->setDirectory(QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation));
        else if (!path().isEmpty()) dialog->setDirectory(QFileInfo(path()).absolutePath());
        if (saving) dialog->selectFile(path().isEmpty()
            ? (editor_->model().isGeneric() ? "Manuscript.pretty.txt" : "Crumbs.pretty.txt")
            : QFileInfo(path()).fileName());
    }
    if (saving) connect(dialog, &QFileDialog::fileSelected, this, [this](const QString &chosen) {
        const QString name = ManuscriptPath::nativeName(chosen);
        if (!host_->canWritePath(this, name)) {
            store_->keepEditing();
            if (host_->closingSession_ == this) host_->cancelClose();
            showNotice("That manuscript is already open in another tab or window.");
            return;
        }
        editor_->finishTyping();
        pendingSavePath_ = name;
        store_->saveAs(name, prefs_.enabled("backup"), false, !suggestedImportPath_.isEmpty());
    });
    if (saving) connect(dialog, &QDialog::rejected, this, [this] {
        store_->keepEditing();
        if (host_->closingSession_ == this) host_->cancelClose();
    });
    dialog->show();
    CommandIcons::setFileDialogIcons(dialog);
}

void ManuscriptSession::save(bool asNew)
{
    if (!pendingSavePath_.isEmpty()) {
        showNotice(tr("Wait for the current Save As operation to finish."));
        return;
    }
    editor_->finishTyping();
    if (asNew || path().isEmpty()) { chooseFile(true); return; }
    if (!pendingLegacy_)
        updateCompanions(CompanionAction::Flush);
    if (pendingLegacy_)
        store_->markEdited();
    store_->save();
}

void ManuscriptSession::jump(int position, bool alignTop)
{
    if (position < 0) return;
    if (position != editor_->textCursor().position()) trail_.remember(editor_->textCursor());
    editor_->jumpTo(position, !alignTop);
    if (alignTop) editor_->topCurrentCrumb();
    editor_->setFocus();
}

void ManuscriptSession::appendCrumb()
{
    editor_->appendCrumb();
    if (!search_->isHidden()) search_->closeSearch(false);
    editor_->setFocus();
}

void ManuscriptSession::goBack(bool forward)
{
    auto target = trail_.move(editor_->textCursor(), forward);
    if (!target.isNull()) {
        editor_->jumpTo(target.position());
        editor_->setFocus();
    } else {
        showNotice(forward ? "No later jump." : "No earlier jump.");
    }
}

void ManuscriptSession::numberingWarning(bool backward)
{
    const auto caret = editor_->textCursor();
    auto warn = editor_->model().nextWarning(caret.selectionStart(), backward);
    if (!warn) { showNotice("No numbering warnings in this manuscript."); return; }
    const auto block = editor_->document()->findBlockByNumber(warn->line);
    if (!block.isValid()) return;
    trail_.remember(caret);
    editor_->selectRange(block.position() + warn->end, block.position() + warn->start);
    editor_->setFocus();
    const QString subject = warn->genre.isEmpty() ? "Crumb number" : warn->genre + " genre number";
    showNotice(QString("%1 on line %2. Expected %3, found %4.")
               .arg(subject).arg(warn->line + 1).arg(warn->expected, warn->actual));
}

bool ManuscriptSession::followAt(int position, bool backward, bool mouse)
{
    if (position < 0) return false;
    QTextCursor c(editor_->document());
    c.setPosition(position);
    const int here = c.positionInBlock();
    const QString line = ManuscriptText::blockText(c.block());
    if (mouse || !editor_->virtualRows()) {
        const auto link = ManuscriptReferences::addressAt(editor_, position, !mouse);
        if (!link.isEmpty()) return followAddress(link);
    }
    const auto &record = editor_->model().record(c.blockNumber());
    if (editor_->model().isGeneric() || (!mouse && editor_->virtualRows())) {
        if ((mouse || !editor_->virtualRows()) && synonymWriting_->follow(position, backward, mouse)) return true;
        if (!mouse) showNavigationStatus("Place the caret on a web link or a name from Characters or Recurring.");
        return false;
    }
    QString labels = "crumb";
    if (!record.label.isEmpty() && record.label.compare("crumb", Qt::CaseInsensitive) != 0)
        labels += "|" + QRegularExpression::escape(record.label);
    const QRegularExpression expression("(?<![\\p{L}\\p{M}\\p{N}_])(?:" + labels +
        ")\\h+([0-9]+)(?![\\p{L}\\p{M}\\p{N}_])",
        QRegularExpression::CaseInsensitiveOption | QRegularExpression::UseUnicodePropertiesOption);
    auto matches = expression.globalMatch(line);
    while (matches.hasNext()) {
        const auto match = matches.next();
        if (here < match.capturedStart() || here > match.capturedEnd() ||
            (mouse && here == match.capturedEnd())) continue;
        bool ok;
        const quint64 number = match.captured(1).toULongLong(&ok);
        const int dest = ok ? editor_->model().findNumber(number, c.position(), false, true) : -1;
        if (dest >= 0) jump(dest);
        else showNotice(QString("Crumb %1 was not found.").arg(match.captured(1)));
        return true;
    }
    if (synonymWriting_->follow(position, backward, mouse)) return true;
    if (!mouse) showNavigationStatus("Place the caret on a web link, a mention, or a reference such as “crumb 200”.");
    return false;
}
