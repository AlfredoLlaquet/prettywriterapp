#include <QFileDialog>
#include "mainwindow.h"
#include "commandshortcuts.h"
#include "prettytext.h"
#include "manuscriptsession.h"
#include "manuscriptoptions.h"
#include <QTabWidget>
#include <QTabBar>
#include "wordtools.h"
#include "bookmarks.h"
#include "commandicons.h"
#include "manuscripteditor.h"
#include "manuscriptlinks.h"
#include "manuscriptreferences.h"
#include <QHelpEvent>
#include <QToolTip>
#include <QTimer>
#include "manuscripttext.h"
#include "preferences.h"
#include "searchpanel.h"
#include "spellcheck.h"
#include "synonympanel.h"
#include "synonymwriting.h"
#include "textkeys.h"
#include "windowlayout.h"

#include <QApplication>
#include <QDialog>
#include <QKeyEvent>
#include <QLabel>
#include <QMenu>
#include <QMouseEvent>
#include <QMessageBox>
#include <QMenuBar>
#include <algorithm>
#include <QRegularExpression>
#include <QSplitter>
#include <QTextBlock>
#include <QToolBar>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWidgetAction>

namespace {
void groupMainMenus(QMenuBar *bar)
{
    // Match the opening words so changing a mode-dependent suffix leaves its
    // action in the same thematic group. Retain the source order within each.
    const QMap<QString, QList<QStringList>> groups{
        {"File", {{"New File", "Open"}, {"New crumb"}, {"Save"}, {"Import", "Export"}, {"Quit"}}},
        {"Edit", {{"Undo", "Redo"}, {"Cut", "Copy", "Paste", "Select", "Delete word", "Delete current"},
                  {"Continue", "Renumber", "Recalculate", "Remove Extra", "Expand Tabs"}, {"Complete"}}},
        {"View", {{"Show or Hide", "Characters"}, {"Arrange", "Restore"}}},
        {"Format", {{"Style", "Bold", "Italics"}, {"Writing View", "Pretty Text", "Edit Pretty", "Done Editing"}}},
        {"Navigate", {{"Back", "Forward", "Previous Title", "Next Title", "Go to"},
                      {"Find", "Select by movement"}, {"Follow", "Previous Mention", "Next Mention", "Next numbering", "Previous numbering"},
                      {"Add bookmark", "Bookmarks"}, {"Search", "Change genre"}}},
        {"Tools", {{"Command Palette"}, {"Correct", "Next spelling", "Previous spelling", "Manuscript dictionary", "Add word"},
                   {"Offline Thesaurus", "Look Up"}, {"Add selection", "Shuffle"},
                   {"Compare", "Manuscript statistics", "Set Today"}}},
        {"Window", {{"New tab", "Next tab", "Previous tab"}, {"Move tab", "Close tab", "Reopen"}, {"New window", "Close window"}}},
        {"Help", {{"Pretty Writer™ Help", "Pretty Text Format", "Keyboard"},
                  {"Open TheCrumbs"}, {"Licenses", "About"}}}
    };
    for (auto *entry : bar->actions()) {
        auto *menu = entry->menu();
        if (!menu) continue;
        const auto sections = groups.value(QString(menu->title()).remove('&'));
        if (sections.isEmpty()) continue;
        QList<QList<QAction *>> ordered(sections.size() + 1);
        for (auto *action : menu->actions()) {
            menu->removeAction(action);
            if (action->isSeparator()) continue;
            const auto label = QString(action->text()).remove('&');
            int group = 0;
            for (; group < sections.size(); ++group) {
                if (std::any_of(sections[group].cbegin(), sections[group].cend(),
                    [&](const QString &prefix) { return label.startsWith(prefix, Qt::CaseInsensitive); })) break;
            }
            ordered[group].append(action);
        }
        for (const auto &group : ordered) {
            if (group.isEmpty()) continue;
            if (!menu->actions().isEmpty()) menu->addSeparator();
            menu->addActions(group);
        }
    }
}
}

void MainWindow::buildToolbar(QVBoxLayout *layout)
{
    using CommandIcons::Symbol;
    auto *bar = new QToolBar("Manuscript tools", this);
    bar->setObjectName("manuscriptToolbar");
    bar->setIconSize(QSize(18, 18));
    bar->setMovable(false);
    bar->layout()->setSpacing(1);
    bar->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    auto tool = [&](const QString &name, Symbol symbol, const QString &tip, auto fn) {
        auto *action = bar->addAction(CommandIcons::icon(symbol, bar), name);
        action->setToolTip(tip);
        connect(action, &QAction::triggered, this, fn);
        return action;
    };
    tool("Open", Symbol::Open, "Open manuscripts in tabs (Ctrl+O)",
         [this] { active_->chooseFile(false); });
    tool("Save", Symbol::Save, "Save (Ctrl+S)",
         [this] { active_->save(false); });
    appendTool_ = tool("Crumb", Symbol::Add, "Append a crumb (Ctrl+N)",
                       [this] { active_->appendCrumb(); });
    tool("Find", Symbol::Find, "Find forward (Ctrl+F)",
         [this] { active_->search_->find(false); });
    buildFormattingTools(bar);
    layout->addWidget(bar);
}

void MainWindow::buildMenu()
{
    menuBar_ = new QMenuBar(this);
    menuBar_->setObjectName("manuscriptMenuBar");
    layout()->setMenuBar(menuBar_);
    fileMenu_ = menuBar_->addMenu(tr("&File"));
    auto *edit = menuBar_->addMenu(tr("&Edit"));
    auto *insert = menuBar_->addMenu(tr("&Insert"));
    buildTableMenu();
    auto *view = menuBar_->addMenu(tr("&View"));
    auto *format = menuBar_->addMenu(tr("F&ormat"));
    auto *nav = menuBar_->addMenu(tr("&Navigate"));
    auto *tools = menuBar_->addMenu(tr("&Tools"));
    auto *tabMenu = menuBar_->addMenu(tr("Win&dow"));
    auto *settingsMenu = menuBar_->addMenu(tr("&Settings"));
    auto *help = menuBar_->addMenu(tr("&Help"));
    auto add = [this](QMenu *menu, const QString &name, const QString &keys, auto fn) {
        auto *action = menu->addAction(keys.isEmpty() ? name : name + "\t" + keys);
        connect(action, &QAction::triggered, this, fn);
        return action;
    };
    add(fileMenu_, tr("New File"), "Ctrl+T", &MainWindow::newTab);
    add(fileMenu_, "Open…", "Ctrl+O", [this] { active_->chooseFile(false); });
    add(fileMenu_, tr("Open as Pretty Text…"), {}, [this] {
        const auto path = QFileDialog::getOpenFileName(this, tr("Open manuscript"), {}, tr("Pretty Writer™ manuscripts (*.pretty.txt);;All files (*)"));
        if (!path.isEmpty()) openDocumentInTab(path, false, 1);
    });
    add(tabMenu, "New tab", "Ctrl+T", &MainWindow::newTab);
    add(tabMenu, "New window", "Ctrl+Shift+N", [this] { newWindow()->activateManuscript(false); });
    add(tabMenu, tr("Next tab"), "Ctrl+Tab", [this] { stepTab(1); });
    add(tabMenu, tr("Previous tab"), "Ctrl+Shift+Tab", [this] { stepTab(-1); });
    add(tabMenu, tr("Move tab to new window"), {}, [this] { moveTabToNewWindow(); });
    add(tabMenu, tr("Close tab"), "Ctrl+F4", [this] { closeCurrentTab(); });
    reopenAction_ = add(tabMenu, tr("Reopen closed tab"), "Ctrl+Shift+T", [this] { reopenClosedTab(); });
    reopenAction_->setEnabled(false);
    appendAction_ = add(fileMenu_, "New crumb", "Ctrl+N", [this] { active_->appendCrumb(); });
    add(fileMenu_, "Save", "Ctrl+S", [this] { active_->save(false); });
    add(fileMenu_, "Save As…", "Ctrl+Shift+S", [this] { active_->save(true); });
#ifdef Q_OS_MACOS
    const auto paletteKeys = QStringLiteral("Meta+Shift+P");
#else
    const auto paletteKeys = QStringLiteral("Ctrl+Shift+P");
#endif
    add(tools, tr("Command Palette…"), paletteKeys, [this] { shortcuts_->showPalette(); })
        ->setObjectName("commandPalette");
    const auto undo = add(edit, "Undo", "Ctrl+Z", [this] { active_->editor_->undo(); });
    const auto redo = add(edit, "Redo", "Ctrl+Shift+Z", [this] { active_->editor_->redo(); });
    const auto cut = add(edit, tr("Cut"), "Ctrl+X / Shift+Delete", [this] { editor()->cut(); });
    const auto copy = add(edit, tr("Copy"), "Ctrl+C / Ctrl+Insert", [this] { editor()->copySelection(editor()->textCursor()); });
    const auto paste = add(edit, tr("Paste"), "Ctrl+V / Shift+Insert", [this] { editor()->paste(); });
    const QList<QAction *> editing{undo, redo, cut, copy, paste};
    connect(edit, &QMenu::aboutToShow, this, [this, editing] {
        if (!shortcuts_ || !editor()) return;
        for (auto *action : editing)
            action->setEnabled(shortcuts_->availableAt(action->property("writerCommand").toString(), editor()->textCursor()));
    });
    // The following right-click can target a different word or manuscript.
    connect(edit, &QMenu::aboutToHide, this, [editing] {
        for (auto *action : editing) action->setEnabled(true);
    });
    add(edit, tr("Select All"), "Ctrl+A", [this] { editor()->selectAll(); });
    crumbOnlyActions_ << add(edit, "Copy lowercase header", "Ctrl+1", [this] { active_->editor_->copyHeader(); });
    copyAction_ = add(edit, "Copy crumb", "Ctrl+Q", [this] { active_->editor_->copyCrumb(); });
    deleteAction_ = add(edit, "Delete current crumb", "Ctrl+Y", [this] { active_->editor_->deleteCrumb(); active_->editor_->setFocus(); });
    add(edit, "Delete word or space", "Ctrl+W", [this] { active_->editor_->deleteWord(); active_->editor_->setFocus(); });
    add(edit, "Select word at caret", "Ctrl+2", [this] { active_->words_->selectWord(); });
    add(tools, tr("Correct Word at Caret"), "Ctrl+.", [this] { active_->spelling_->correctAtCaret(); });
    add(tools, "Offline Thesaurus…", "F7", [this] { active_->words_->showThesaurus(); });
    auto *web = tools->addMenu("Look Up in Merriam-Webster");
    add(web, "Dictionary", "Ctrl+Shift+L, D", [this] { active_->words_->openWeb(WordTools::Reference::Dictionary); });
    add(web, "Dictionary synonyms", "Ctrl+Shift+L, S", [this] { active_->words_->openWeb(WordTools::Reference::Synonyms); });
    add(web, "Thesaurus", "Ctrl+Shift+L, T", [this] { active_->words_->openWeb(WordTools::Reference::Thesaurus); });
    add(edit, "Complete Name", "F5", [this] { active_->editor_->setFocus(); active_->synonymWriting_->complete(); });
    add(tools, "Next spelling issue…", "F8", [this] { active_->spelling_->next(false); });
    add(tools, "Previous spelling issue…", "Shift+F8", [this] { active_->spelling_->next(true); });
    add(tools, "Manuscript dictionary…", "Ctrl+Shift+D", [this] { active_->spelling_->showDictionary(); });
#ifdef Q_OS_MACOS
    const QString motionKeys = "Ctrl+Shift+Space";
    const QString bookmarkKeys = "Ctrl+Shift+F7";
#else
    const QString motionKeys = "Ctrl+Space";
    const QString bookmarkKeys = "Alt+B";
#endif
    add(nav, "Select by movement", motionKeys, [this] {
        active_->editor_->setFocus();
        active_->editor_->startViSelection();
    });
    add(nav, "Find forward…", "Ctrl+F", [this] { active_->search_->find(false); });
    add(nav, "Find backward…", "Ctrl+G", [this] { active_->search_->find(true); });
    add(nav, "Find plain text…", "Ctrl+P", [this] { active_->search_->findInMode(cwsearch::Mode::Text); });
    add(nav, "Find regular expression…", "Ctrl+R", [this] { active_->search_->findInMode(cwsearch::Mode::Regex); });
    add(nav, "Find and Replace…", "Ctrl+H", [this] { active_->search_->findReplace(); });
    goToNumberAction_ = add(nav, "Go to crumb number…", "Ctrl+L", [this] { active_->search_->goToNumber(); });
    add(nav, "Back", "F2 / Alt+Left", [this] { active_->goBack(false); });
    add(nav, "Forward", "Shift+F2 / Alt+Right", [this] { active_->goBack(true); });
    add(nav, "Follow Link, Reference, or Mention", "Ctrl+Shift+J", [this] {
        active_->followAt(active_->editor_->textCursor().position(), true);
    });
    add(nav, tr("Previous Title"), "Alt+Up", [this] { editor()->navigateTitle(true); })->setObjectName("previousTitle");
    add(nav, tr("Next Title"), "Alt+Down", [this] { editor()->navigateTitle(false); })->setObjectName("nextTitle");
    add(nav, "Previous Mention", "F6", [this] { active_->synonymWriting_->navigate(true); });
    add(nav, "Next Mention", "Shift+F6", [this] { active_->synonymWriting_->navigate(false); });
    crumbOnlyActions_ << add(nav, "Next numbering warning", "F4", [this] { active_->numberingWarning(false); });
    crumbOnlyActions_ << add(nav, "Previous numbering warning", "Shift+F4", [this] { active_->numberingWarning(true); });
    add(nav, "Add bookmark…", "Ctrl+Shift+B", [this] { active_->bookmarks_->addCurrent(); });
    add(nav, "Bookmarks…", bookmarkKeys, [this] { active_->bookmarks_->showWindow(); });
    add(nav, "Search Characters", "Ctrl+Shift+1", [this] { focusSynonyms(false); });
    add(nav, "Search Recurring", "Ctrl+Shift+2", [this] { focusSynonyms(true); });
    add(nav, "Search visit history", "Ctrl+Shift+3", [this] { focusNavigation(false); });
    indexAction_ = add(nav, "Search genres", "Ctrl+Shift+4", [this] { focusNavigation(true); });
    sortAction_ = add(nav, "Change genre order", "Shift+F7", [this] { active_->side_->toggleGenreOrder(); });
    add(view, "Show or Hide Navigation", "F9", [this] { showSidebar(rightPane_->isHidden()); });
    add(view, "Show or Hide Synonym Lists", "Shift+F9", [this] {
        showPanel(leftPane_, leftPane_->isHidden(), synonymWidth_);
    });
    boldAction_ = add(format, tr("Bold"), "Ctrl+B", [this] {
        editor()->toggleEmphasis(PrettyText::Bold);
        syncFormattingTools();
    });
    italicAction_ = add(format, tr("Italics"), "Ctrl+K", [this] {
        editor()->toggleEmphasis(PrettyText::Italic);
        syncFormattingTools();
    });
    boldAction_->setCheckable(true);
    italicAction_->setCheckable(true);
    buildMediaMenus(edit, insert);
    insert->addSeparator();
    auto *dividers = insert->addMenu(tr("Divider"));
    insertRule_ = add(dividers, tr("Insert Divider…"), "Ctrl+Shift+H", [this] { chooseDivider(false); });
    changeRule_ = add(dividers, tr("Change Divider Style…"), "Ctrl+Shift+K, D", [this] { chooseDivider(true); });
    deleteRule_ = add(dividers, tr("Delete Divider"), {}, [this] { editor()->changeRule(false); });
    continueAction_ = add(edit, tr("Continue list"), "Ctrl+Shift+Enter", [this] { editor()->continueList(); });
    add(edit, tr("Remove Extra and Trailing Spaces"), "Ctrl+Shift+M, S", [this] {
        cleanWhitespace(false);
    })->setObjectName("removeExtraSpaces");
    add(edit, tr("Expand Tabs to Spaces"), "Ctrl+Shift+M, T", [this] {
        cleanWhitespace(true);
    })->setObjectName("expandTabs");
    recalculateBranch_ = add(edit, tr("Renumber Current List"), {}, [this] {
        const auto activity = showActivity(tr("Renumbering the current list…"));
        editor()->recalculateLists(false);
    });
    recalculateDocument_ = add(edit, tr("Recalculate whole document"), {}, [this] {
        const auto activity = showActivity(tr("Recalculating list numbers in the manuscript…"));
        editor()->recalculateLists(true);
    });
    addCharacter_ = add(tools, tr("Add selection as character"), "Ctrl+Shift+C", [this] { addSelectedTerm(false); });
    addRecurring_ = add(tools, tr("Add selection as recurring"), "Ctrl+Shift+R", [this] { addSelectedTerm(true); });
    add(tools, tr("Add word at caret to dictionary…"), "Ctrl+Shift+F8",
        [this] { active_->spelling_->addAtCaret(); });
    shuffleAction_ = add(tools, tr("Shuffle genres"), {}, [this] {
        qApp->setProperty("shuffleGenres", shuffleAction_->isChecked());
        const bool enabled = shuffleAction_->isChecked();
        for (auto *w : QApplication::topLevelWidgets()) {
            if (auto *mw = dynamic_cast<MainWindow *>(w)) {
                mw->shuffleAction_->setChecked(enabled);
                for (auto *session : mw->sessions_) session->side_->setShuffle(enabled);
            }
        }
    });
    shuffleAction_->setCheckable(true);
    writingViewAction_ = add(format, tr("Writing View"), {}, &MainWindow::toggleManuscriptView);
    markupAction_ = add(format, tr("Pretty Text"), {}, &MainWindow::toggleManuscriptView);
    writingViewAction_->setObjectName("writingView");
    markupAction_->setObjectName("prettyTextView");
    writingViewAction_->setCheckable(true);
    markupAction_->setCheckable(true);
    format->addAction(editPrettyText_);

    add(view, "Arrange Panels and Columns…", "Ctrl+Shift+F10", [this] { layouts_->arrange(this); });
    add(view, "Restore Default Layouts", {}, [this] { layouts_->restoreDefaults(); });
    add(tools, tr("Compare with startup backup…"), {}, [this] { active_->options_->showBackupComparison(); });
    add(tools, "Manuscript statistics…", "Ctrl+Shift+I", [this] { active_->showStatistics(); });
    add(tools, "Set Today’s Count…", {}, [this] { active_->side_->showTodayCountDialog(); });
    auto *settings = add(settingsMenu, "Settings…", "Ctrl+,", [this] { showPreferences(); });
    settings->setMenuRole(QAction::PreferencesRole);
    auto *shortcuts = add(settingsMenu, tr("Keyboard Shortcuts…"), "F1", &MainWindow::showKeyboardShortcuts);
    help->addAction(shortcuts);
    add(help, "Open TheCrumbs.org", {}, [this] { openCrumbsWebsite(); });
    add(help, "&About Pretty Writer™…", {}, [this] { showAbout(); })->setMenuRole(QAction::AboutRole);
    add(fileMenu_, tr("Import…"), {}, [this] { importDocument(); });
    add(fileMenu_, tr("Export…"), {}, [this] { exportDocument(); });
    add(help, tr("Pretty Writer™ Help"), {}, [this] { showHelp(); });
    add(help, tr("Pretty Text Format Specification"), {}, [this] { showFormatReference(); });
    add(help, tr("Licenses…"), {}, [this] { showHelp(true); });
    add(tabMenu, tr("Close window"), "Alt+W", [this] { close(); });
    auto *quit = add(fileMenu_, tr("Quit Pretty Writer™"), {}, [this] { if (quitApplication) quitApplication(); else QApplication::closeAllWindows(); });
    quit->setMenuRole(QAction::QuitRole);
    charactersAction_ = add(view, tr("Characters"), {}, [this] {
        const bool generic = editor()->model().isGeneric();
        prefs_.settings().setValue(generic ? "panels/generic-characters" : "panels/crumb-characters", charactersAction_->isChecked());
        if (prefs_.changed) prefs_.changed();
        updateModeControls();
    });
    charactersAction_->setCheckable(true);
    auto* monospaced = insert->addMenu(tr("Fixed-Width Block"));
    auto blockAction = [this, monospaced](const QString& name, const char* id, const char* keys, auto command) {
        auto* action = monospaced->addAction(name);
        action->setObjectName(QString::fromLatin1(id));
        action->setShortcut(QKeySequence(QString::fromLatin1(keys)));
        connect(action, &QAction::triggered, this, [this, command] {
            if (QPointer<ManuscriptEditor> active = editor()) {
                command(active);
                if (!active || active != editor()) return;
                syncFormattingTools();
                restoreEditorFocus();
            }
        });
        monospacedActions_.append(action);
    };
    blockAction(tr("Create Fixed-Width Block…"), "mono.create", "Ctrl+Shift+K, B",
        [this](ManuscriptEditor* e) { e->chooseMonospacedLanguage(true, validateEditingTarget()); });
    blockAction(tr("Change Block Language…"), "mono.language", "Ctrl+Shift+K, L",
        [this](ManuscriptEditor* e) { e->chooseMonospacedLanguage(false, validateEditingTarget()); });
    blockAction(tr("Copy Block Contents"), "mono.copy", "Ctrl+Shift+K, C",
        [](ManuscriptEditor* e) { e->copyMonospacedBlock(); });
    blockAction(tr("Convert Block to Regular Text"), "mono.convert", "Ctrl+Shift+K, R",
        [](ManuscriptEditor* e) { e->convertMonospacedBlock(); });
    blockAction(tr("Delete Block"), "mono.delete", "Ctrl+Shift+K, X",
        [](ManuscriptEditor* e) { e->deleteMonospacedBlock(); });
    insert->addSeparator();
    add(insert, tr("Symbol…"), "Ctrl+U", [this] { active_->openSymbols(); })->setObjectName("insert-symbol");
    auto *styles = format->addMenu(tr("Style"));
    for (int value = -1; value <= 5; ++value) {
        const QString name = value < 0 ? tr("Main Title") : value == 0 ? tr("Regular Text") : tr("Title %1").arg(value);
        const auto key = value < 0 ? QStringLiteral("M") : QString::number(value);
        auto *action = styles->addAction(name + QStringLiteral("\tCtrl+Shift+K, ") + key);
        connect(action, &QAction::triggered, this, [this, value] { applyLineStyle(value); });
        styleActions_.append(action);
    }
    groupMainMenus(menuBar_);

}

void MainWindow::cleanWhitespace(bool expandTabs)
{
    QPointer<ManuscriptEditor> target = editor();
    if (!target || target->isReadOnly()) return;
    QString report;
    {
        const auto activity = showActivity(expandTabs ? tr("Expanding tabs to spaces…") : tr("Removing extra and trailing spaces…"));
        report = target->cleanManuscript(expandTabs);
    }
    const auto title = expandTabs ? tr("Expand Tabs to Spaces") : tr("Remove Extra and Trailing Spaces");
    auto* dialog = new QMessageBox(QMessageBox::Information, title, report, QMessageBox::Ok, this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setEscapeButton(QMessageBox::Ok);
    connect(dialog, &QMessageBox::finished, this, [this, dialog, target] {
        if (target && target == editor()) restoreEditorFocus(dialog);
    });
    dialog->open();
}

// Capture identity and positions by value. Qt can revise text formats while
// a modal dialog runs, even when the manuscript itself has not changed.
std::function<bool()> MainWindow::validateEditingTarget()
{
    QPointer<ManuscriptEditor> target = editor();
    const auto cursor = target->textCursor();
    return [this, target, revision = target->textRevision(), manuscript = path(),
            source = target->showManuscriptMarkup(),
            position = cursor.position(), anchor = cursor.anchor()] {
        if (target && active_ && editor() == target && path() == manuscript &&
            !target->isReadOnly() && target->showManuscriptMarkup() == source &&
            target->textRevision() == revision && target->textCursor().position() == position &&
            target->textCursor().anchor() == anchor)
            return true;
        showNotice(tr("The manuscript closed or the editing location changed. No changes were applied. Choose the command again."));
        return false;
    };
}

void MainWindow::toggleManuscriptView()
{
    if (active_) showManuscriptView(!editor()->showManuscriptMarkup());
}

void MainWindow::showManuscriptView(bool source)
{
    if (!active_) return;
    auto *manuscript = editor();
    if (source != manuscript->showManuscriptMarkup()) {
        manuscript->setShowManuscriptMarkup(source);
        active_->applyPreferences(palette());
    }
    updateModeControls();
    updateFooter();
    manuscript->setFocus(Qt::ShortcutFocusReason);
}

void MainWindow::updateModeControls()
{
    const bool generic = active_->editor_->model().isGeneric();
    const bool visible = prefs_.settings().value(generic ? "panels/generic-characters" : "panels/crumb-characters", !generic).toBool();
    charactersAction_->setChecked(visible);
    active_->synonyms_->showCharacters(visible);
    syncFormattingTools();
    mode_->setText(generic ? "Generic mode" : "Crumb mode");
    mode_->setToolTip("The first line selects Crumb mode when it contains // outside a URL.");
    fitFooter();
    appendTool_->setText(generic ? "Paragraph" : "Crumb");
    const auto appendKeys = shortcuts_ ? shortcuts_->hint("new-crumb") : QString();
    appendTool_->setToolTip((generic ? tr("Append a paragraph") : tr("Append a crumb"))
        + (appendKeys.isEmpty() ? QString() : " (" + appendKeys + ')'));
    appendAction_->setText(generic ? "New paragraph" : "New crumb");
    copyAction_->setText(generic ? "Copy paragraph" : "Copy crumb");
    deleteAction_->setText(generic ? "Delete current paragraph" : "Delete current crumb");
    goToNumberAction_->setText(generic ? "Go to line number…" : "Go to crumb number…");
    indexAction_->setText(generic ? "Search titles" : "Search genres");
    sortAction_->setText(generic ? "Change title order" : "Change genre order");
    shuffleAction_->setVisible(!generic);
    shuffleAction_->setChecked(qApp->property("shuffleGenres").toBool());
    active_->side_->setShuffle(shuffleAction_->isChecked());
    markupAction_->setChecked(active_->editor_->showManuscriptMarkup());
    writingViewAction_->setChecked(!active_->editor_->showManuscriptMarkup());
    for (auto *action : crumbOnlyActions_) action->setVisible(!generic);
}

void MainWindow::focusNavigation(bool titlesOrGenres)
{
    showSidebar(true);
    if (titlesOrGenres) active_->side_->focusGenres();
    else active_->side_->focusHistory();
}

bool MainWindow::eventFilter(QObject *watched, QEvent *e)
{
    if (!active_) return false;
    if (watched == status_ && e->type() == QEvent::FocusIn && !footerLocation_.isEmpty()) {
        // Qt closes the previous tooltip as focus moves. Show the complete
        // destination after that transition, while the status still has focus.
        QTimer::singleShot(0, status_, [this] {
            if (status_->hasFocus() && !footerLocation_.isEmpty())
                QToolTip::showText(status_->mapToGlobal(QPoint(0, 0)), status_->toolTip(), status_);
        });
    }
    if (watched == status_ && e->type() == QEvent::FocusOut) QToolTip::hideText();
    if (watched == tabs_ && e->type() == QEvent::MouseButtonDblClick) {
        const auto *mouse = static_cast<QMouseEvent *>(e);
        if (mouse->button() == Qt::LeftButton && mouse->position().y() <= tabs_->tabBar()->geometry().bottom()) {
            newTab();
            return true;
        }
    }
    if (e->type() == QEvent::WindowActivate) {
        auto *dialog = qobject_cast<QDialog *>(watched);
        if (dialog && dialog->isWindow()) {
            if (auto *session = sessionForDialog(dialog); session && session != active_)
                selectSession(session, false);
        }
    }
    if (watched == qApp && e->type() == QEvent::ApplicationPaletteChange)
        applyPreferences();
    if (watched == editor()->viewport() && !editor()->showManuscriptMarkup()) {
        if (e->type() == QEvent::ToolTip) {
            const auto* hover = static_cast<QHelpEvent*>(e);
            const int pos = editor()->characterUnderPointer(hover->pos());
            const auto address = ManuscriptReferences::addressAt(editor(), pos, false);
            if (!address.isEmpty()) { QToolTip::showText(hover->globalPos(), address, editor()->viewport()); return true; }
        }
    }
    if (e->type() == QEvent::MouseButtonPress && watched == active_->editor_->viewport()
        && !editor()->showManuscriptMarkup()) {
        const auto *click = static_cast<QMouseEvent *>(e);
        const auto mods = click->modifiers() & ~Qt::ShiftModifier;
        bool follow = mods == Qt::ControlModifier;
#ifdef Q_OS_MACOS
        follow |= mods == Qt::MetaModifier;
#endif
        if (click->button() == Qt::LeftButton && follow) {
            const int position = active_->editor_->characterUnderPointer(click->position().toPoint());
            if (active_->followAt(position, !click->modifiers().testFlag(Qt::ShiftModifier), true)) return true;
        }
    }
    return shortcuts_ && shortcuts_->filter(qobject_cast<QWidget *>(watched), e);
}

QString MainWindow::selectedTerm() const
{
    const auto cursor = editor()->textCursor();
    if (!cursor.hasSelection()
        || cursor.document()->findBlock(cursor.selectionStart())
            != cursor.document()->findBlock(cursor.selectionEnd())) return {};
    return editor()->selectionText().trimmed();
}

void MainWindow::addSelectedTerm(bool recurring)
{
    const QString name = selectedTerm();
    if (name.isEmpty()) {
        active_->showNavigationStatus(tr("Select text in a single paragraph."));
        return;
    }
    showTermList(recurring);
    active_->showNavigationStatus(active_->synonyms_->addTerm(name, recurring));
}

void MainWindow::showPreferences()
{
    prefs_.show(this);
}

void MainWindow::showKeyboardShortcuts()
{
    if (shortcuts_) shortcuts_->showEditor();
}
