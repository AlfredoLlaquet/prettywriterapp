#include "commandshortcuts.h"
#include "mainwindow.h"
#include "manuscripteditor.h"
#include "manuscriptsession.h"
#include "searchpanel.h"
#include "synonymwriting.h"
#include "windowlayout.h"

#include <QAbstractButton>
#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QInputMethodEvent>
#include <QKeyEvent>
#include <QLineEdit>
#include <QMenu>
#include <QMenuBar>

using namespace ShortcutContext;

void CommandShortcuts::addLocalCommands()
{
    auto simple = [this](const char *id, const char *name, const char *where, Mask scope, const char *keys) {
        add(id, QObject::tr(name), QObject::tr(where), scope, keys);
    };
    auto button = [this](const char *id, const char *name, const char *where, Mask scope, const char *keys) {
        add(id, QObject::tr(name), QObject::tr(where), scope, keys, [this, id, scope](QWidget *widget) {
            QWidget *root = (scope & ShortcutContext::SearchPanel) ? static_cast<QWidget *>(window_.active_->search_) : widget->window();
            if (auto *button = root->findChild<QAbstractButton *>(id); button && button->isVisible() && button->isEnabled())
                button->click();
        });
    };
    auto focus = [this](const char *id, const char *name, const char *where, Mask scope, const char *keys) {
        add(id, QObject::tr(name), QObject::tr(where), scope, keys, [id](QWidget *widget) {
            if (auto *field = widget->window()->findChild<QWidget *>(id)) {
                field->setFocus(Qt::ShortcutFocusReason);
                if (auto *edit = qobject_cast<QLineEdit *>(field)) edit->selectAll();
            }
        });
    };
    for (auto *entry : window_.menuBar_->actions()) {
        auto *menu = entry->menu();
        if (!menu) continue;
        const auto caption = menu->title();
        const auto name = QString(caption).remove('&');
        const auto id = name.toLower() + "-menu";
        const auto mnemonic = QKeySequence::mnemonic(caption).toString(QKeySequence::PortableText);
        QStringList defaults;
        if (menu == window_.fileMenu_) defaults << "F10";
        if (!mnemonic.isEmpty()) defaults << mnemonic;
        add(id, QObject::tr("Open %1 Menu").arg(name), QObject::tr("Manuscript window"), Main,
            defaults.join(" / "), [this, entry, menu](QWidget *) {
                window_.menuBar_->setFocus();
                window_.menuBar_->setActiveAction(entry);
                menu->popup(window_.menuBar_->mapToGlobal(window_.menuBar_->actionGeometry(entry).bottomLeft()));
            });
        entry->setProperty("writerMenuCommand", id);
    }
    focus("writingFont", "Choose Writing Font", "Manuscript window", Main, "");
    focus("writingFontSize", "Change Writing Font Size", "Manuscript window", Main, "");
    add("lineStyle", QObject::tr("Choose Paragraph Style"), QObject::tr("Writing View"), Writing, {},
        [this](QWidget *) { if (window_.lineStyle_->isEnabled()) { window_.lineStyle_->setFocus(); window_.lineStyle_->showPopup(); } });
    window_.editPrettyText_->setProperty("writerHintCommand", "editPrettyText");
    const auto editor = [this] { return window_.editor(); };
    add("cut", QObject::tr("Cut"), QObject::tr("Manuscript"), Manuscript, "Ctrl+X / Shift+Delete",
        [editor](QWidget *) { if (!editor()->isReadOnly()) editor()->cut(); });
    add("copy", QObject::tr("Copy"), QObject::tr("Manuscript"), Manuscript, "Ctrl+C / Ctrl+Insert",
        [editor](QWidget *) { editor()->copy(); });
    add("paste", QObject::tr("Paste"), QObject::tr("Manuscript"), Manuscript, "Ctrl+V / Shift+Insert",
        [editor](QWidget *) { if (!editor()->isReadOnly()) editor()->paste(); });
    add("select-all", QObject::tr("Select All"), QObject::tr("Manuscript"), Manuscript, "Ctrl+A",
        [editor](QWidget *) { editor()->selectAll(); });
#ifdef Q_OS_MACOS
    for (const auto &id : {"cut", "copy", "paste", "select-all"}) {
        const auto key = commands_[id].defaults.first()[0].key();
        commands_[id].defaults.append(QKeySequence(QKeyCombination(Qt::MetaModifier, key)));
    }
#endif
    add("center-line", QObject::tr("Center Current Line"), QObject::tr("Manuscript"), Writing, "Ctrl+Enter",
        [editor](QWidget *) { editor()->centerCurrentLine(); });
    add("align-paragraph", QObject::tr("Align Current Paragraph at Top"), QObject::tr("Manuscript"), Writing, "Alt+Enter",
        [editor](QWidget *) { editor()->topCurrentCrumb(); });
    simple("insert-tab", "Insert Tab", "Manuscript, outside tables", Prose | Source, "Tab");
    simple("table-next-cell", "Next Cell", "Table", Cell, "Tab");
    simple("table-previous-cell", "Previous Cell", "Table", Cell, "Shift+Tab");
    struct Editing { const char *id, *name, *keys; };
    static const Editing edits[]{
        {"paragraph-break","New Paragraph","Enter / Shift+Enter"},
        {"delete-previous","Delete Previous Character","Backspace"}, {"delete-next","Delete Next Character","Delete"},
        {"delete-previous-word","Delete to Start of Word","Ctrl+Backspace"}, {"delete-next-word","Delete to End of Word","Ctrl+Delete"},
        {"character-left","Move Left","Left"}, {"character-right","Move Right","Right"},
        {"word-left","Move One Word Left","Ctrl+Left"}, {"word-right","Move One Word Right","Ctrl+Right"},
        {"line-up","Move Up One Line","Up"}, {"line-down","Move Down One Line","Down"},
        {"line-start","Start of Line","Home"}, {"line-end","End of Line","End"},
        {"previous-paragraph","Previous Nonblank Paragraph","Ctrl+Up"}, {"next-paragraph","Next Nonblank Paragraph","Ctrl+Down"},
        {"paragraph-start","Start of Paragraph","Ctrl+Home"}, {"paragraph-end","End of Paragraph","Ctrl+End"},
        {"manuscript-start","Start of Manuscript","Ctrl+PgUp"}, {"manuscript-end","End of Manuscript","Ctrl+PgDown"},
        {"page-up","Previous Page","PgUp"}, {"page-down","Next Page","PgDown"},
        {"select-character-left","Select One Character Left","Shift+Left"}, {"select-character-right","Select One Character Right","Shift+Right"},
        {"select-word-left","Select One Word Left","Ctrl+Shift+Left"}, {"select-word-right","Select One Word Right","Ctrl+Shift+Right"},
        {"select-line-up","Select One Line Up","Shift+Up"}, {"select-line-down","Select One Line Down","Shift+Down"},
        {"select-line-start","Select to Start of Line","Shift+Home"}, {"select-line-end","Select to End of Line","Shift+End"},
        {"select-previous-paragraph","Select to Previous Nonblank Paragraph","Ctrl+Shift+Up"},
        {"select-next-paragraph","Select to Next Nonblank Paragraph","Ctrl+Shift+Down"},
        {"select-paragraph-start","Select to Start of Paragraph","Ctrl+Shift+Home"},
        {"select-paragraph-end","Select to End of Paragraph","Ctrl+Shift+End"},
        {"select-manuscript-start","Select to Start of Manuscript","Ctrl+Shift+PgUp"},
        {"select-manuscript-end","Select to End of Manuscript","Ctrl+Shift+PgDown"},
        {"select-page-up","Select One Page Up","Shift+PgUp"}, {"select-page-down","Select One Page Down","Shift+PgDown"}
    };
    for (const auto &edit : edits) simple(edit.id, edit.name, "Manuscript", Manuscript, edit.keys);
    add("cancel-writing", QObject::tr("Dismiss Suggestion or Selection"), QObject::tr("Manuscript"), Manuscript, "Esc",
        [this](QWidget *widget) {
            auto *session = window_.active_;
            session->synonymWriting_->dismissHint();
            if (!session->search_->isHidden()) session->search_->closeSearch();
            else if (window_.editor()->hasListProposal()) replay(widget, QKeySequence(Qt::Key_Escape));
            else {
                window_.editor()->clearVirtual();
                window_.editor()->clearEditorSelection();
                window_.showNotice({});
            }
        });
    for (bool reverse : {false, true})
        add(reverse ? "previous-search-match" : "next-search-match",
            reverse ? QObject::tr("Repeat Search in Opposite Direction") : QObject::tr("Repeat Search"),
            QObject::tr("Manuscript or Find panel"), Manuscript | ShortcutContext::SearchPanel, reverse ? "Shift+F3" : "F3",
            [this, reverse](QWidget *) { window_.active_->search_->repeat(reverse); });
    button("cw-search-recent", "Recent Searches", "Find panel", ShortcutContext::SearchPanel, "Alt+Down");
    button("cw-search-case", "Match Case", "Find panel", ShortcutContext::SearchPanel, "Ctrl+M");
    button("cw-search-word", "Match Whole Words", "Find panel", ShortcutContext::SearchPanel, "Ctrl+W");
#ifdef Q_OS_MACOS
    button("cw-search-wrap", "Wrap Search", "Find panel", ShortcutContext::SearchPanel, "Alt+W / Ctrl+Shift+W");
#else
    button("cw-search-wrap", "Wrap Search", "Find panel", ShortcutContext::SearchPanel, "Alt+W");
#endif
    button("cw-search-close", "Close Find", "Find panel", ShortcutContext::SearchPanel, "Esc");
    button("cw-search-previous", "Previous Find Result", "Find panel", ShortcutContext::SearchPanel, "");
    button("cw-search-next", "Next Find Result", "Find panel", ShortcutContext::SearchPanel, "");
    button("cw-replace-all", "Preview or Apply All Replacements", "Find panel", ShortcutContext::SearchPanel, "");
    button("cw-cancel-preview", "Cancel Replacement Preview", "Find panel", ShortcutContext::SearchPanel, "");
    simple("activate-find-field", "Find Next Match", "Find entry", FindQuery, "Enter");
    simple("reverse-find-field", "Find in Opposite Direction", "Find entry", FindQuery, "Shift+Enter");
    button("cw-replace-one", "Replace Current Match", "Replacement field", FindReplace, "Enter");
    simple("recall-search", "Recall Selected Search", "Recent searches", Recent, "Enter");
    simple("dismiss-recent", "Close Recent Searches", "Recent searches", Recent, "Esc");
    simple("panel-up", "Previous Panel Match", "Navigation or term lists", NavigationLists | Terms, "Up");
    simple("panel-down", "Next Panel Match", "Navigation or term lists", NavigationLists | Terms, "Down");
    simple("panel-return", "Return to Manuscript", "Navigation or term lists", NavigationLists | Terms, "Esc");
    simple("open-visit", "Go to Selected Visit", "Visit history", History, "Enter / Ctrl+Enter");
    simple("open-title", "Go to Selected Title", "Titles", Titles, "Enter / Ctrl+Enter");
    simple("append-genre", "Insert Next Crumb in Genre", "Genres", Genres, "Enter");
    simple("genre-mentions", "Find All Genre Occurrences", "Genres", Genres, "Ctrl+Enter");
    simple("read-full-title", "Read Full Crumb Title", "Current crumb title", TitleInfo, "Enter");
    simple("panel-actions", "Open Panel Actions", "Panel menu button", PanelMenu, "Space / Enter / Down");
    simple("terms-find", "Find All Occurrences", "Characters or Recurring", Terms, "Enter");
    simple("terms-insert", "Insert Selected Name at Caret", "Characters or Recurring", Terms, "Ctrl+Enter");
    simple("terms-edit", "Edit Selected Entry", "Characters or Recurring", Terms, "F2");
    simple("terms-reload", "Reload Term List", "Characters or Recurring", Terms, "F5");
#ifdef Q_OS_MACOS
    simple("terms-add", "Add Term Entry", "Characters or Recurring", Terms, "Insert / Ctrl+I");
    simple("terms-remove", "Remove Selected Entry", "Term list", TermList, "Delete / Backspace");
#else
    simple("terms-add", "Add Term Entry", "Characters or Recurring", Terms, "Insert");
    simple("terms-remove", "Remove Selected Entry", "Term list", TermList, "Delete");
#endif
    button("excludeFromAutocomplete", "Exclude from Autocomplete", "Term editor", TermEdit, "Alt+E");
    simple("movement-accept", "Keep Movement Selection", "Movement selection", Movement, "Enter");
    simple("movement-cancel", "Cancel Movement Selection", "Movement selection", Movement, "Esc");
    simple("movement-backspace", "Edit Movement", "Movement selection", Movement, "Backspace");
    simple("movement-paste", "Paste into Movement", "Movement selection", Movement, "Ctrl+V");
    // Motion names are commands. Once a motion is chosen, its find target,
    // phrase, or repetition count is text and goes straight to the editor.
    struct Motion { const char *name, *id, *description, *keys; };
    static const Motion motions[]{
        {"h", "character-left", "Select Left by Character", "H"},
        {"l", "character-right", "Select Right by Character", "L"},
        {"w", "word-start", "Select to Next Word Start", "W"},
        {"W", "big-word-start", "Select to Next Whitespace-Delimited Word", "Shift+W"},
        {"e", "word-end", "Select to Next Word End", "E"},
        {"E", "big-word-end", "Select to End of Whitespace-Delimited Word", "Shift+E"},
        {"b", "word-back", "Select to Previous Word Start", "B"},
        {"B", "big-word-back", "Select to Previous Whitespace-Delimited Word", "Shift+B"},
        {"j", "line-down", "Select Down a Paragraph", "J"},
        {"k", "line-up", "Select Up a Paragraph", "K"},
        {"gj", "row-down", "Select Down a Display Line", "G, J"},
        {"gk", "row-up", "Select Up a Display Line", "G, K"},
        {"gg", "start", "Select to First or Numbered Paragraph", "G, G"},
        {"G", "end", "Select to Last or Numbered Paragraph", "Shift+G"},
        {"0", "line-start", "Select to Paragraph Start", "0"},
        {"^", "first-text", "Select to First Nonblank Character", "^"},
        {"$", "line-end", "Select to Paragraph End", "$"},
        {"f", "find-next", "Select Through Next Character Match", "F"},
        {"F", "find-previous", "Select Through Previous Character Match", "Shift+F"},
        {"t", "till-next", "Select Until Next Character Match", "T"},
        {"T", "till-previous", "Select Until Previous Character Match", "Shift+T"},
        {"q", "phrase-next", "Select Through Next Phrase", "Q"},
        {"Q", "phrase-previous", "Select Through Previous Phrase", "Shift+Q"},
        {";", "repeat-find", "Repeat Character Find", ";"},
        {",", "reverse-find", "Reverse Character Find", ","}
    };
    for (const auto &motion : motions) {
        add("movement-" + QString::fromLatin1(motion.id), QObject::tr(motion.description),
            QObject::tr("At the start of a movement"), MovementStart, motion.keys,
            [name = QString::fromLatin1(motion.name)](QWidget *widget) {
                QInputMethodEvent input;
                input.setCommitString(name);
                QApplication::sendEvent(widget, &input);
            });
    }
    simple("completion-accept", "Insert Name Completion", "Name completions", Completion, "Enter");
    simple("completion-dismiss", "Dismiss Name Completions", "Name completions", Completion, "Esc");
    simple("occurrence-open", "Go to Selected Occurrence", "Occurrences", Results, "Enter / Alt+G");
    simple("bookmark-go", "Go to Selected Bookmark", "Bookmarks", ShortcutContext::Bookmarks, "Enter / Alt+G");
    focus("bookmarkFilter", "Focus Bookmark Filter", "Bookmarks", ShortcutContext::Bookmarks, "Ctrl+F / Alt+F");
    button("moveBookmark", "Move Bookmark to Caret", "Bookmarks", ShortcutContext::Bookmarks, "Alt+M");
    simple("bookmark-rename", "Rename Bookmark or Category", "Bookmark list", BookmarkList, "F2 / Alt+R");
#ifdef Q_OS_MACOS
    simple("bookmark-delete", "Delete Bookmark or Category", "Bookmark list", BookmarkList, "Delete / Backspace / Alt+D");
#else
    simple("bookmark-delete", "Delete Bookmark or Category", "Bookmark list", BookmarkList, "Delete / Alt+D");
#endif
    simple("bookmark-reload", "Reload Bookmarks", "Bookmarks", ShortcutContext::Bookmarks, "F5 / Alt+L");
    simple("bookmark-retry", "Retry Saving Bookmarks", "Bookmarks", ShortcutContext::Bookmarks, "Alt+S");
    simple("bookmark-store", "Save Bookmark", "Bookmark editor", BookmarkEdit, "Enter");
    simple("symbolSearch", "Search Symbols", "Insert Symbol", Symbols, "Alt+S / Ctrl+F");
    simple("symbolTheme", "Choose Symbol Theme", "Insert Symbol", Symbols, "Alt+T / Ctrl+T");
    button("symbolFavorite", "Toggle Favorite Symbol", "Insert Symbol", Symbols, "Ctrl+D / Alt+F");
    button("symbolInsert", "Insert Symbol and Close", "Insert Symbol", Symbols, "Enter / Alt+I");
    simple("symbol-keep-open", "Insert Symbol and Keep Browsing", "Insert Symbol", Symbols, "Ctrl+Enter");
    simple("symbol-grid-focus", "Focus Matching Symbols", "Symbol search", SymbolField, "Down");
    simple("symbol-edit-search", "Edit Symbol Search", "Symbol grid", SymbolGrid, "Backspace");
    simple("thesaurus-copy", "Copy Selected Alternative", "Thesaurus results", ThesaurusList, "Ctrl+C");
    button("thesaurusReplace", "Replace with Selected Alternative", "Thesaurus results", ThesaurusList, "Enter");
    focus("thesaurusQuery", "Focus Thesaurus Lookup", "Thesaurus", Thesaurus, "Ctrl+L / Alt+L");
    simple("thesaurus-results", "Focus Thesaurus Results", "Thesaurus search", ThesaurusField, "Enter / Down");
    button("spellingReplace", "Replace Misspelling", "Spelling review", Spelling, "Enter / Alt+R");
    button("spellingReplaceAll", "Replace All Misspellings", "Spelling review", Spelling, "Alt+A");
    button("spellingIgnore", "Ignore Once", "Spelling review", Spelling, "Alt+I");
    button("spellingIgnoreAll", "Ignore All", "Spelling review", Spelling, "Alt+L");
    button("spellingAdd", "Add Word to Dictionary", "Spelling review", Spelling, "Alt+D");
    button("spellingDictionary", "Open Dictionary Words", "Spelling review", Spelling, "Alt+W");
    button("spellingPrevious", "Review Previous Issue", "Spelling review", Spelling, "Shift+F8 / Alt+P");
    button("spellingNext", "Review Next Issue", "Spelling review", Spelling, "F8 / Alt+N");
    simple("dictionary-add", "Add Dictionary Word", "Manuscript dictionary", Dictionary, "Alt+A / Enter");
#ifdef Q_OS_MACOS
    simple("dictionary-remove", "Remove Dictionary Word", "Dictionary word list", DictionaryList, "Delete / Backspace / Alt+R");
#else
    simple("dictionary-remove", "Remove Dictionary Word", "Dictionary word list", DictionaryList, "Delete / Alt+R");
#endif
    simple("dictionary-reload", "Reload Dictionary", "Manuscript dictionary", Dictionary, "F5 / Alt+L");
    simple("backup-previous", "Previous Backup Difference", "Backup comparison", Comparison, "Shift+F3 / Alt+P");
    simple("backup-next", "Next Backup Difference", "Backup comparison", Comparison, "F3 / Alt+N");
    simple("backup-reload", "Refresh Backup Comparison", "Backup comparison", Comparison, "F5 / Alt+R");
    simple("statistics-copy", "Copy Manuscript Statistics", "Statistics", Statistics, "Ctrl+C / Alt+C");
    simple("reference-find", "Find in Format Specification", "Format specification", FormatHelp, "Ctrl+F");
    simple("reference-next", "Next Specification Match", "Format specification", FormatHelp, "F3 / Enter");
    simple("reference-previous", "Previous Specification Match", "Format specification", FormatHelp, "Shift+F3");
    button("bsdFirstBadge", "Open BSD First", "About", About, "Alt+B");
    button("viewLicense", "View License", "About", About, "Alt+L");
    simple("about-link", "Open Focused Repository Link", "About", About, "Enter");
    button("layoutEarlier", "Move Layout Item Earlier", "Arrange panels and columns", Layout, "Alt+E");
    button("layoutLater", "Move Layout Item Later", "Arrange panels and columns", Layout, "Alt+L");
    button("resetTodayCount", "Reset Today’s Count to Zero", "Set Today's Count", Today, "Alt+R");
    simple("set-count", "Set Today’s Count", "Set Today's Count", Today, "Enter / Alt+S");
    button("removeLink", "Remove Link", "Hyperlink dialog", Hyperlink, "");
    button("chooseLinkFile", "Choose Link Destination File", "Hyperlink dialog", Hyperlink, "");
    button("chooseImageFile", "Choose Image File", "Image dialog", Image, "");
    button("restoreGenericSpacing", "Restore Generic Mode Defaults", "Settings", Settings, "");
    button("restoreCrumbSpacing", "Restore Crumb Mode Defaults", "Settings", Settings, "");
    button("underline-color", "Choose Term Underline Color", "Settings", Settings, "");
    simple("accept-options", "Accept Dialog Settings", "Manuscript options and choosers",
           Hyperlink | Image | Settings | TableSetup | GenericDialog | TermEdit, "Enter");
    add("dialog-close", QObject::tr("Close Dialog"), QObject::tr("Dialogs"), Dialogs & ~Completion, "Esc",
        [](QWidget *widget) { if (auto *dialog = qobject_cast<QDialog *>(widget->window())) dialog->reject(); });
    if (commands_.contains("arrange-panels-and-columns")) {
        // The layout editor belongs to whichever window or dialog owns focus.
        auto &arrange = commands_["arrange-panels-and-columns"];
        arrange.contexts |= ShortcutContext::Bookmarks | Spelling | Comparison | Results | FormatHelp;
        arrange.where = QObject::tr("Window with configurable panels or columns");
        arrange.invoke = [this](QWidget *w) { window_.layouts_->arrange(w->window()); };
    }
}
