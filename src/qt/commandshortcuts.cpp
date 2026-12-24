#include "commandshortcuts.h"
#include "mainwindow.h"
#include "manuscripteditor.h"
#include "manuscriptsession.h"
#include "searchpanel.h"
#include "textkeys.h"
#include "monoblock.h"
#include "prettytext.h"
#include "manuscriptreferences.h"
#include "spellcheck.h"
#include "wordselection.h"

#include <QAbstractButton>
#include <QAbstractItemView>
#include <QAction>
#include <QApplication>
#include <QDialog>
#include <QInputMethodEvent>
#include <QLineEdit>
#include <QTimer>
#include <QKeyEvent>
#include <QMenu>
#include <QMenuBar>
#include <QRegularExpression>
#include <QScopedValueRollback>
#include <QSettings>
#include <QShortcut>
#include <QToolBar>
#include <QToolButton>

using namespace ShortcutContext;

namespace {
QString cleanLabel(QString name)
{
    return name.section(u'\t', 0, 0).remove(u'&').trimmed();
}

QString commandId(const QString &name)
{
    static const QRegularExpression punctuation("[^a-z0-9]+");
    auto id = name.toLower().replace(punctuation, "-");
    if (id.endsWith(u'-')) id.chop(1);
    return id;
}

QKeySequence parse(QString text)
{
    // Enter and Return activate the same command, including on the keypad.
    text.replace("Enter", "Return", Qt::CaseInsensitive);
    return QKeySequence::fromString(text, QKeySequence::PortableText);
}

CommandShortcuts::Bindings parseBindings(const QString &text)
{
    CommandShortcuts::Bindings result;
    for (const auto &part : text.split(" / ", Qt::SkipEmptyParts)) {
        auto key = parse(part);
        if (!key.isEmpty() && !result.contains(key)) result.append(key);
    }
    return result;
}

const QHash<QString, QString> tableSuffixes{
    {"tableInsert","I"}, {"tableAddRow","R"}, {"tableDeleteRow","D"}, {"tableAddColumn","C"},
    {"tableDeleteColumn","X"}, {"tableStyle","S"}, {"tableWidth","W"}, {"tableColumnWidth","L"},
    {"tableConvert","T"}, {"tableDelete","Delete"}
};

bool inWidget(QWidget *widget, const QString &name)
{
    for (; widget; widget = widget->parentWidget())
        if (widget->objectName() == name) return true;
    return false;
}
}

CommandShortcuts::CommandShortcuts(MainWindow &window, QSettings &settings)
    : QObject(&window), window_(window), settings_(settings)
{
    for (auto *action : window_.menuBar_->actions())
        if (auto *menu = action->menu()) collectMenu(menu, cleanLabel(menu->title()));
    addLocalCommands();
    add("switchManuscriptView", tr("Switch Manuscript View"), tr("Manuscript window"), Main,
        "Ctrl+Shift+F9", [this](QWidget *) { window_.toggleManuscriptView(); });
    commands_["switchManuscriptView"].menuPath = tr("Format");
    // Previously the Pretty Text destination owned the toggle key. Move even
    // an empty list once, leaving separately assigned destination keys alone.
    if (!settings_.value("commands/viewShortcutsMigrated").toBool()) {
        const QString old = "shortcuts/prettyTextView", key = "shortcuts/switchManuscriptView";
        if (settings_.contains(old) && !settings_.contains(key)) {
            settings_.setValue(key, settings_.value(old));
            settings_.remove(old);
        }
        settings_.setValue("commands/viewShortcutsMigrated", true);
    }
    load();
    refresh();
}
CommandShortcuts::~CommandShortcuts() = default;

void CommandShortcuts::add(const QString &id, const QString &name, const QString &where,
                           Mask contexts, const QString &defaults, std::function<void(QWidget *)> invoke)
{
    Command command{id, name, where, contexts, parseBindings(defaults), {}, std::move(invoke), true};
    // Commands used only in a local control have no menu. The context names
    // the control in the same registry used by Keyboard Shortcuts.
    if (id.endsWith("-menu")) command.menuPath = tr("Menu bar");
    if (!command.invoke && !command.defaults.isEmpty()) {
        command.nativeDefault = true;
        const auto key = command.defaults.first();
        command.invoke = [this, key](QWidget *widget) { replay(widget, key); };
    }
    commands_.insert(id, std::move(command));
}

void CommandShortcuts::collectMenu(QMenu *menu, const QString &section, const QString &parent)
{
    const QString path = parent.isEmpty() ? section : parent + QStringLiteral(" → ") + section;
    for (auto *action : menu->actions()) {
        if (action->isSeparator()) continue;
        if (action->menu()) { collectMenu(action->menu(), cleanLabel(action->menu()->title()), path); continue; }
        QString name = cleanLabel(action->text());
        if (name.isEmpty()) continue;
        auto id = action->objectName();
        if (id.isEmpty()) id = commandId(name);
        if (name == "New File" || name == "New tab") id = "new-tab";
        if (name == "Keyboard Shortcuts…") id = "keyboard-shortcuts";
        if (name == "Back") { id = "go-back"; name = QObject::tr("Go Back"); }
        if (name == "Forward") { id = "go-forward"; name = QObject::tr("Go Forward"); }
        action->setProperty("writerCommand", id);
        connect(action, &QAction::triggered, this, [this, id] {
            rememberCommand(id == "writingView" || id == "prettyTextView" ? QStringLiteral("switchManuscriptView") : id);
        });
        auto &command = commands_[id];
        if (!command.id.isEmpty()) {
            if (!command.actions.contains(action)) {
                action->setShortcutContext(Qt::WidgetShortcut);
                command.actions.append(action);
            }
            continue;
        }
        auto keys = parseBindings(action->text().section(u'\t', 1));
        for (auto key : action->shortcuts()) {
            key = parse(key.toString(QKeySequence::PortableText));
            if (!key.isEmpty() && !keys.contains(key)) keys.append(key);
        }
        if (tableSuffixes.contains(id) && keys.isEmpty())
            keys = parseBindings("Ctrl+Shift+Y, " + tableSuffixes.value(id));
#ifdef Q_OS_MACOS
        // main.cpp asks Qt to preserve the physical Control and Command keys.
        static const QHash<QString, QString> mac{
            {"new-tab","Meta+T"}, {"new-window","Meta+N"}, {"open","Meta+O"}, {"save","Meta+S"},
            {"save-as","Meta+Shift+S"}, {"find-forward","Meta+F"}, {"settings","Meta+,"},
            {"reopen-closed-tab","Meta+Shift+T"}, {"close-window","Meta+W"}, {"quit-pretty-writer","Meta+Q"},
            {"undo","Meta+Z"}, {"redo","Meta+Shift+Z"}, {"editHyperlink","Meta+J"},
            {"copyTitleAddress","Meta+Alt+J"}, {"copyParagraphAddress","Meta+Alt+P"},
            {"arrange-panels-and-columns","Meta+Shift+F10"}
        };
        if (id == "editHyperlink") keys.prepend(parse(mac.value(id)));
        else if (mac.contains(id)) keys.append(parse(mac.value(id)));
#endif
        Mask scope = Main;
        QString where = QObject::tr("Manuscript window");
        const auto scopeTo = [&](Mask m, const QString &s) { scope = m; where = s; };
        if (section == "Style" || section == "Format" || id == "editHyperlink" || id == "editExistingHyperlink" ||
            id.startsWith("mono.") || id == "insertImage" || id == "editImage" ||
            id == "removeExtraSpaces" || id == "expandTabs" || name.contains("divider", Qt::CaseInsensitive) ||
            id == "continue-list" || name.contains("enumber") || name.contains("ecalculate"))
            scopeTo(Writing, QObject::tr("Writing View"));
        if (section == "Table")
            scopeTo((id == "tableInsert" ? Prose : Cell) | Source,
                    id == "tableInsert" ? QObject::tr("Outside tables") : QObject::tr("Table"));
        if (id == "copy" || id == "cut" || id == "paste" || id == "select-all" ||
            section == "Look Up in Merriam-Webster" || id == "go-back" || id == "go-forward" ||
            id == "previousTitle" || id == "nextTitle" || id == "undo" || id == "redo" ||
            id == "copy-lowercase-header" || id == "copy-crumb" || id == "delete-current-crumb" ||
            id == "delete-word-or-space" || id == "select-word-at-caret" || id == "select-by-movement" ||
            id == "offline-thesaurus" || id == "complete-name" || id == "correct-word-at-caret" ||
            name.contains("Mention") || name.contains("spelling issue") || name.contains("numbering warning") ||
            id == "copyTitleAddress" || id == "copyParagraphAddress")
            scopeTo(Manuscript, QObject::tr("Manuscript"));
        if (id == "close-window") scopeTo(Main & ~ShortcutContext::SearchPanel, QObject::tr("Window, outside Find"));
        if (id == "prettyTextView" || id == "writingView") {
            name = id == "prettyTextView" ? tr("Show Pretty Text") : tr("Show Writing View");
            scopeTo(Main, tr("Manuscript window"));
        }
        if (id == "editPrettyText") {
            name = QObject::tr("Edit Pretty Text / Done Editing");
            scopeTo(Source, QObject::tr("Pretty Text"));
        }
        if (id == "keyboard-shortcuts") scopeTo(Main | Dialogs | Movement | Recent, QObject::tr("Application"));
        if (id == "find-plain-text" || id == "find-regular-expression" || id == "go-to-crumb-number")
            scopeTo(Manuscript | ShortcutContext::SearchPanel, QObject::tr("Manuscript or Find panel"));
        command = {id, name, where, scope, keys, {action}, [action](QWidget *) { action->trigger(); }, false};
        command.menuPath = path;
        if (id == "writingView" || id == "prettyTextView")
            command.invoke = [this, id](QWidget *) { window_.showManuscriptView(id == "prettyTextView"); };
        // Every key is dispatched by this registry. Restrict Qt's native menu
        // accelerator to the menu widget so a disabled command cannot escape
        // its writing, table, or panel context.
        action->setShortcutContext(Qt::WidgetShortcut);
        QObject::connect(action, &QAction::changed, this, [this, action] {
            if (!refreshing_) refreshMenuAction(action);
        });
    }
}

bool CommandShortcuts::Command::enabled() const
{
    return actions.isEmpty() || std::any_of(actions.cbegin(), actions.cend(), [](const auto &action) {
        return action && action->isEnabled() && action->isVisible();
    });
}

bool CommandShortcuts::Command::isCurrentDestination() const
{
    return (id == "prettyTextView" || id == "writingView") && !actions.isEmpty()
        && actions.first() && actions.first()->isChecked();
}

ManuscriptSession *CommandShortcuts::sessionAt(const QTextCursor &target) const
{
    if (!target.isNull())
        for (auto *session : window_.sessions_)
            if (session->editor_->document() == target.document()) return session;
    return nullptr;
}

bool CommandShortcuts::availableAt(const QString &id, const QTextCursor &target) const
{
    const auto *session = sessionAt(target);
    const auto command = commands_.constFind(id);
    if (!session || command == commands_.cend() || !command->invoke) return false;
    auto *ed = session->editor_;
    const bool source = ed->showManuscriptMarkup();
    const bool virtualCaret = ed->virtualRows() && target == ed->textCursor();
    const bool cell = !virtualCaret && ed->isTableBlock(target.block());
    if (!(command->contexts & (source ? Source : cell ? Cell : Prose))) return false;
    if (ed->isReadOnly() && (id.startsWith("delete-") || id == "paragraph-break" || id == "insert-tab" ||
        id == "new-crumb" || id == "insert-symbol" || id == "complete-name" || id == "correct-word-at-caret" ||
        id == "add-word-at-caret-to-dictionary" || id == "find-and-replace")) return false;
    if (id == "writingFont" || id == "writingFontSize") return !source;
    if (id == "correct-word-at-caret" || id == "add-word-at-caret-to-dictionary")
        return !source && !virtualCaret && session->spelling_->hasIssueAt(target.position());
    if (id == "add-selection-as-character" || id == "add-selection-as-recurring")
        return target.hasSelection() && target.document()->findBlock(target.selectionStart()) ==
            target.document()->findBlock(target.selectionEnd()) && !ed->selectionText(target).trimmed().isEmpty();
    if (id == "copy-crumb" || id == "copy-lowercase-header")
        return ed->canCopyField(id == "copy-lowercase-header", target);
    if (id == "writingView" || id == "prettyTextView" || id == "switchManuscriptView") return true;
    if (id == "editPrettyText") return source;
    if (id == "copy" || id == "cut") return target.hasSelection() && (id == "copy" || !ed->isReadOnly());
    if (id == "paste") return !ed->isReadOnly() && ed->canPaste();
    if (id == "undo" || id == "redo")
        return !ed->isReadOnly() && (id == "undo" ? ed->document()->isUndoAvailable() : ed->document()->isRedoAvailable());
    if (id == "table-menu" || tableSuffixes.contains(id)) {
        if (!ed->model().isGeneric() || ed->isReadOnly() || virtualCaret || Monoblock::at(target.block())) return false;
        if (cell && (id == "tableDeleteRow" || id == "tableDeleteColumn" || id == "tableAddRow")) {
            const auto grid = ed->tableAt(target.block());
            const auto &table = grid->parsed.table;
            if (id == "tableDeleteColumn") return table.widths.size() > 1;
            return id == "tableDeleteRow" ? table.rows.size() > 1 : table.rows.size() < PrettyTable::Table::maxRows;
        }
        return id == "table-menu" || (id == "tableInsert" ? !cell : cell);
    }
    if (id == "editHyperlink" || id == "editExistingHyperlink" || id == "insertImage" || id == "editImage" ||
        id == "copyTitleAddress" || id == "copyParagraphAddress" || id == "copyImageAddress" ||
        id == "deleteImage" || id == "openLink" || id == "copyLinkAddress" || id == "removeHyperlink")
        return window_.mediaAvailableAt(id, ed, target);
    const bool writable = !ed->isReadOnly() && !virtualCaret;
    if (id == "lineStyle" || command->menuPath == "Format → Style")
        return writable && ed->model().isGeneric() && !cell && !Monoblock::at(target.block()) && !PrettyText::isRule(target.block().text());
    if (id == "renumber-current-list") {
        if (!writable || !ed->model().isGeneric() || Monoblock::at(target.block())) return false;
        if (!cell) return GenericList::prefixLength(target.block()) > 0;
        const auto grid = ed->tableAt(target.block());
        const auto pos = grid->parsed.layout.position(target.blockNumber() - grid->firstBlock, target.positionInBlock());
        QTextDocument words;
        words.setPlainText(grid->parsed.table.rows[pos.row][pos.column]);
        return GenericList::prefixLength(words.findBlock(pos.offset)) > 0;
    }
    if (id == "mono.create") return ed->canCreateMonospacedBlock(target);
    if (id.startsWith("mono.")) return !virtualCaret && Monoblock::at(target.block())
        && (writable || id == "mono.copy");
    if (id == "bold" || id == "italics")
        return writable && !Monoblock::at(target.block()) && (target.hasSelection() || !PrettyText::isRule(target.block().text()));
    if (id == "insert-divider" || id == "change-divider-style" || id == "delete-divider") {
        if (!writable || !ed->model().isGeneric() || cell || Monoblock::at(target.block())) return false;
        return id == "insert-divider" ? ed->titleSpacingSide(target.block()) < 0 : PrettyText::isRule(target.block().text());
    }
    return command->enabled();
}

bool CommandShortcuts::invokeAt(const QString &id, const QTextCursor &target)
{
    if (!availableAt(id, target)) return false;
    const auto command = commands_.constFind(id);
    auto *session = sessionAt(target);
    auto *ed = session->editor_;
    rememberCommand(id);
    if (id == "copy") {
        ed->copySelection(target);
        return true;
    }
    if (id == "copy-crumb" || id == "copy-lowercase-header")
        return ed->copyField(id == "copy-lowercase-header", target);
    if (session != window_.active_) window_.selectSession(session);
    if (id == "copyImageAddress" || id == "deleteImage" || id == "openLink" ||
        id == "copyLinkAddress" || id == "removeHyperlink") return runObjectCommand(id, target);
    if (tableSuffixes.contains(id)) {
        const auto kind = command->actions.first()->property("tableCommand").toInt();
        window_.runTableCommand(MainWindow::TableCommand(kind), target);
        return true;
    }
    if (id == "copyTitleAddress" || id == "copyParagraphAddress") {
        window_.copyAddress(id == "copyTitleAddress", target);
        return true;
    }
    if (id == "mono.copy") {
        ed->copyMonospacedBlock(target);
        return true;
    }
    if (id == "editImage" || id == "insertImage") {
        window_.editMediaImage(id == "editImage", target);
        return true;
    }
    if (id == "editHyperlink" || id == "editExistingHyperlink") {
        window_.editHyperlink(id == "editHyperlink" ? MainWindow::LinkAction::Create
                                                    : MainWindow::LinkAction::Edit, target);
        return true;
    }
    if (target.position() != ed->textCursor().position() || target.anchor() != ed->textCursor().anchor())
        ed->setTextCursor(target);
    if (!command->enabled()) return false;
    command->invoke(ed);
    return true;
}

QString CommandShortcuts::display(const QKeySequence &sequence)
{
    return sequence.toString(QKeySequence::NativeText).replace("Return", "Enter");
}

CommandShortcuts::Bindings CommandShortcuts::effective(const Bindings &bindings)
{
    Bindings result;
    for (const auto &key : bindings) if (!key.isEmpty()) result.append(key);
    return result;
}

bool CommandShortcuts::startsWith(const QKeySequence &value, const QKeySequence &start)
{
    if (start.isEmpty() || start.count() > value.count()) return false;
    for (int i = 0; i < start.count(); ++i) if (value[i] != start[i]) return false;
    return true;
}

QKeyCombination CommandShortcuts::keyStep(const QKeyEvent &event)
{
    int key = event.key();
    auto mods = event.modifiers() & (Qt::ControlModifier | Qt::ShiftModifier | Qt::AltModifier | Qt::MetaModifier);
    if (key == Qt::Key_Enter) key = Qt::Key_Return;
    if (key == Qt::Key_Backtab) { key = Qt::Key_Tab; mods |= Qt::ShiftModifier; }
    // Some layouts deliver the shifted punctuation, rather than the digit,
    // for the four sidebar focus keys. Keep other punctuation independently assignable.
    if (mods == (Qt::ControlModifier | Qt::ShiftModifier)) {
        switch (key) {
        case Qt::Key_Exclam: key = Qt::Key_1; break;
        case Qt::Key_At: case Qt::Key_QuoteDbl: key = Qt::Key_2; break;
        case Qt::Key_NumberSign: case Qt::Key_periodcentered: case Qt::Key_sterling: key = Qt::Key_3; break;
        case Qt::Key_Dollar: key = Qt::Key_4; break;
        }
    }
    if (!key || key == Qt::Key_unknown || key == Qt::Key_AltGr ||
        (key >= Qt::Key_Shift && key <= Qt::Key_ScrollLock)) return {};
    return QKeyCombination(mods, Qt::Key(key));
}

QKeySequence CommandShortcuts::sequence(const QList<QKeyCombination> &steps)
{
    const auto empty = QKeyCombination::fromCombined(0);
    return QKeySequence(steps.value(0, empty), steps.value(1, empty), steps.value(2, empty), steps.value(3, empty));
}

QList<CommandShortcuts::Binding> CommandShortcuts::conflicts(const Assignments &assignments,
                                const Binding &selected, const QKeySequence &sequence) const
{
    QList<Binding> conflicts;
    if (sequence.isEmpty()) return conflicts;
    const auto scope = commands_.value(selected.id).contexts;
    for (const auto &command : commands_) {
        if (!(scope & command.contexts)) continue;
        const auto keys = assignments.value(command.id);
        for (int i = 0; i < keys.size(); ++i) {
            if (command.id == selected.id && i == selected.slot) continue;
            if (startsWith(keys[i], sequence) || startsWith(sequence, keys[i]))
                conflicts.append({command.id, i});
        }
    }
    return conflicts;
}

void CommandShortcuts::load()
{
    active_.clear();
    for (const auto &command : commands_) {
        auto keys = command.defaults;
        const auto key = "shortcuts/" + command.id;
        if (settings_.contains(key)) {
            keys.clear();
            for (const auto &part : settings_.value(key).toStringList()) keys.append(parse(part));
        }
        active_.insert(command.id, keys);
    }
    firstSteps_.clear();
    for (const auto &command : commands_) {
        auto keys = active_.value(command.id);
        keys.append(command.defaults); // displaced widget shortcuts must also be identifiable
        for (const auto &key : keys) {
            if (key.isEmpty()) continue;
            auto &list = firstSteps_[key[0].toCombined()];
            if (!list.contains(&command)) list.append(&command);
        }
    }
}

bool CommandShortcuts::apply(const Assignments &assignments)
{
    for (const auto &command : commands_) {
        const auto keys = assignments.value(command.id);
        const auto name = "shortcuts/" + command.id;
        if (keys == command.defaults) settings_.remove(name);
        else {
            QStringList saved;
            for (const auto &key : keys) saved.append(key.toString(QKeySequence::PortableText));
            settings_.setValue(name, saved);
        }
    }
    settings_.sync();
    if (settings_.status() != QSettings::NoError) return false;
    reloadForWindows(settings_);
    return true;
}

void CommandShortcuts::reloadForWindows(const QSettings &settings)
{
    for (auto *widget : QApplication::topLevelWidgets()) {
        auto *window = dynamic_cast<MainWindow *>(widget);
        if (!window || !window->shortcuts_ || window->shortcuts_->settings_.fileName() != settings.fileName()) continue;
        auto *registry = window->shortcuts_;
        registry->settings_.sync();
        registry->cancelPrefix();
        registry->load();
        registry->refresh();
    }
}

QString CommandShortcuts::hint(const QString &id) const
{
    QStringList text;
    for (const auto &key : effective(active_.value(id))) text << display(key);
    return text.join(" / ");
}

void CommandShortcuts::refreshMenuAction(QAction *action)
{
    const auto id = action->property("writerCommand").toString();
    if (!active_.contains(id)) return;
    QScopedValueRollback<bool> guard(refreshing_, true);
    const bool view = id == "prettyTextView" || id == "writingView";
    const QString keyId = view ? QStringLiteral("switchManuscriptView") : id;
    const auto keys = view && action->isChecked() ? Bindings{} : effective(active_.value(keyId));
    const auto name = action->text().section(u'\t', 0, 0);
    const auto label = keys.isEmpty() ? name : name + u'\t' + display(keys.first());
    if (action->text() != label) action->setText(label);
    const auto preferred = keys.value(0);
    if (action->shortcut() != preferred) action->setShortcut(preferred);
    const auto tip = keys.isEmpty() ? cleanLabel(name) : cleanLabel(name) + " (" + hint(keyId) + ')';
    if (action->toolTip() != tip) action->setToolTip(tip);
}

void CommandShortcuts::refresh()
{
    for (const auto &command : commands_)
        for (const auto &action : command.actions)
            if (action) refreshMenuAction(action);
    for (auto *entry : window_.menuBar_->actions()) {
        const auto id = entry->property("writerMenuCommand").toString();
        if (id.isEmpty()) continue;
        auto title = QString(entry->text()).remove('&');
        for (const auto &key : active_.value(id)) {
            if (key.count() != 1 || key[0].keyboardModifiers() != Qt::AltModifier ||
                key[0].key() < Qt::Key_A || key[0].key() > Qt::Key_Z) continue;
            const auto position = title.indexOf(QChar(char16_t(key[0].key())), 0, Qt::CaseInsensitive);
            if (position < 0) continue;
            title.insert(position, '&');
            break;
        }
        if (entry->text() != title) entry->menu()->setTitle(title);
        const auto keys = hint(id);
        entry->setToolTip(keys.isEmpty() ? commands_[id].name : commands_[id].name + " (" + keys + ')');
    }
    refreshHints(&window_);
    if (window_.lineStyle_ && window_.editor()) window_.syncFormattingTools();
}

CommandShortcuts::Mask CommandShortcuts::context(QWidget *widget) const
{
    const auto *owning = widget;
    while (owning && owning != &window_) owning = owning->parentWidget();
    if (!owning || inWidget(widget, "commandPalette") || inWidget(widget, "shortcutHelp") || inWidget(widget, "shortcutRecorder")) return 0;
    for (auto *w = widget; w && w != &window_; w = w->parentWidget()) {
        const auto id = w->objectName();
        if (id == "cw-recent-list") return Recent;
        if (id == "cw-find" || id == "cw-crumb-number") return FindQuery;
        if (id == "cw-replacement") return FindReplace;
        if (id == "cw-search-panel") return Find;
        if (w == widget && w->property("writerCommand").toString() == "panel-actions") return PanelMenu;
        if (id == "charactersSection" || id == "recurringSection") return qobject_cast<QLineEdit *>(widget) ? TermField : TermList;
        if (id == "crumbTitle") return TitleInfo;
        if (id == "visitHistorySection") return History;
        if (id == "genreListSection") return window_.editor()->model().isGeneric() ? Titles : Genres;
        if (id == "sidebar") return Navigation;
        if (w == window_.editor()) {
            if (window_.editor()->viSelectionActive()) return window_.editor()->awaitingViMovement() ? MovementStart : MovementInput;
            if (window_.editor()->showManuscriptMarkup()) return Source;
            return window_.editor()->tableAtCaret() ? Cell : Prose;
        }
        if (id == "hyperlinkDialog") return Hyperlink;
        if (id == "imageDialog") return Image;
        if (id == "preferencesDialog") return Settings;
        if (id == "insertTableDialog") return TableSetup;
        if (id == "bookmarkWindow") return inWidget(widget, "bookmarkResults") ? BookmarkList : BookmarkField;
        if (id == "bookmarkEditWindow") return BookmarkEdit;
        if (id == "symbolGrid") return SymbolGrid;
        if (id == "symbolSearch") return SymbolField;
        if (id == "symbolPicker") return SymbolControls;
        if (id == "offlineThesaurus") return inWidget(widget, "thesaurusResults") ? ThesaurusList : ThesaurusField;
        if (id == "spellingReview") return Spelling;
        if (id == "manuscriptDictionary") return inWidget(widget, "dictionaryWords") ? DictionaryList : DictionaryField;
        if (id == "backupComparisonDialog") return Comparison;
        if (id == "statisticsDialog") return Statistics;
        if (id == "prettyTextReference") return FormatHelp;
        if (id == "aboutDialog") return About;
        if (id == "synonymOccurrences") return Results;
        if (id == "synonymChoices") return Completion;
        if (id == "charactersEditDialog" || id == "recurringEditDialog") return TermEdit;
        if (id == "layoutEditor") return Layout;
        if (id == "todayCountDialog") return Today;
        if (qobject_cast<QDialog *>(w)) return GenericDialog;
    }
    return Chrome;
}

void CommandShortcuts::cancelPrefix()
{
    if (prefix_.isEmpty()) return;
    prefix_ = {};
    prefixWidget_.clear();
    if (window_.active_) window_.active_->changed();
}

void CommandShortcuts::updatePrefix(const QKeySequence &prefix, QWidget *widget, const QStringList &choices)
{
    prefix_ = prefix;
    prefixWidget_ = widget;
    window_.active_->setStatusMessage(QObject::tr("%1 — %2").arg(display(prefix), choices.join(" · ")));
}

bool CommandShortcuts::dispatch(QWidget *widget, QKeyCombination step, bool preview, bool repeated)
{
    if (step.key() == Qt::Key_unknown || !step.toCombined()) return pending();
    if (pending() && repeated) return true;
    if (pending() && prefixWidget_ != widget && !preview) cancelPrefix();
    const auto scope = context(widget);
    QList<QKeyCombination> steps;
    for (int i = 0; i < prefix_.count(); ++i) steps.append(prefix_[i]);
    steps.append(step);
    const auto pressed = sequence(steps);
    const Command *match = nullptr;
    QStringList choices;
    bool displaced = false;
    for (const auto *candidate : firstSteps_.value(pressed[0].toCombined())) {
        const auto &command = *candidate;
        if (!(scope & command.contexts)) continue;
        const auto &keys = active_[command.id];
        if (steps.size() == 1 && (command.handledByWidget || command.contexts & Manuscript))
            for (const auto &key : command.defaults)
                if (key == pressed && !keys.contains(key)) displaced = true;
        const bool available = (scope & Manuscript) && !command.nativeDefault
            ? availableAt(command.id, window_.editor()->textCursor()) : command.enabled();
        for (const auto &key : keys) {
            if (!startsWith(key, pressed)) continue;
            if (key == pressed) {
                if (available) match = &command;
                else if (command.handledByWidget) displaced = true;
            } else if (available) {
                const auto choice = display(QKeySequence(key[pressed.count()])) + " " + command.name;
                if (!choices.contains(choice)) choices.append(choice);
            }
        }
    }
    if (match && !pending() && match->nativeDefault && match->defaults.contains(pressed))
        return false; // Preserve native event text, auto-repeat and input-method details.
    if (match || !choices.isEmpty()) {
        if (!preview) {
            if (match) {
                cancelPrefix();
                if (match->actions.isEmpty() || match->id == "writingView" || match->id == "prettyTextView" || match->id == "editHyperlink")
                    rememberCommand(match->id);
                if (match->id == "editHyperlink")
                    window_.editHyperlink(MainWindow::LinkAction::Shortcut, window_.editor()->textCursor());
                else match->invoke(widget);
            } else updatePrefix(pressed, widget, choices);
        }
        return true;
    }
    if (pending()) {
        if (preview) return true;
        cancelPrefix();
        // Another modified command can start immediately after an unfinished sequence.
        if ((step.keyboardModifiers() & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier)) ||
            (scope == MovementStart && step.key() == Qt::Key_Escape))
            return dispatch(widget, step, false, repeated);
        return true;
    }
    return displaced;
}

bool CommandShortcuts::filter(QWidget *widget, QEvent *event)
{
    if (!widget || !window_.active_ || event == replaying_) return false;
    if (event->type() == QEvent::Show && (qobject_cast<QDialog *>(widget) || qobject_cast<QMenu *>(widget))) {
        if (context(widget)) refreshHints(widget);
        return false;
    }
    if (event->type() == QEvent::Paint && (widget->objectName() == "bookmarkNotice" ||
        widget->objectName() == "bookmarkEditNotice" || widget->objectName() == "symbolCount")) {
        if (context(widget)) refreshHints(widget);
        return false;
    }
    if (event->type() == QEvent::ToolTip && context(widget)) {
        refreshHints(widget);
        return false;
    }
    if (event->type() == QEvent::FocusOut && widget == prefixWidget_) {
        QTimer::singleShot(0, this, [this, widget] {
            if (widget == prefixWidget_ && QApplication::focusWidget() != widget) cancelPrefix();
        });
        return false;
    }
    if (event->type() == QEvent::InputMethod && pending() && widget == prefixWidget_) {
        const auto text = static_cast<QInputMethodEvent *>(event)->commitString();
        if (text.isEmpty()) return true;
        if (text.size() == 1) dispatch(widget, QKeyCombination(Qt::Key(text.front().toUpper().unicode())), false, false);
        else cancelPrefix();
        event->accept();
        return true;
    }
    const bool preview = event->type() == QEvent::ShortcutOverride;
    if ((!preview && event->type() != QEvent::KeyPress) || qobject_cast<QMenu *>(widget) || (preview && replaying_)) return false;
    const auto &key = *static_cast<QKeyEvent *>(event);
    auto step = keyStep(key);
    // The Shift position of punctuation varies across keyboard layouts.
    // A movement such as "$" is the printed character unless the writer
    // explicitly assigned the physical shifted combination in this context.
    if (step.keyboardModifiers() == Qt::ShiftModifier && key.text().size() == 1 &&
        QStringLiteral("^$;,").contains(key.text().front()) && context(widget) == MovementStart) {
        const auto candidates = firstSteps_.value(step.toCombined());
        const auto explicitBinding = std::any_of(candidates.cbegin(), candidates.cend(), [this, step](const Command *command) {
            if (!(command->contexts & MovementStart)) return false;
            for (const auto &sequence : active_.value(command->id))
                if (!sequence.isEmpty() && sequence[0] == step) return true;
            return false;
        });
        if (!explicitBinding) step = QKeyCombination(Qt::Key(key.text().front().unicode()));
    }
    if ((!pending() && !firstSteps_.contains(step.toCombined())) || !context(widget)) return false;
    if (isComposedTextKey(key) && (key.modifiers().testFlag(Qt::GroupSwitchModifier) ||
        key.text().size() != 1 || key.text().front().toUpper().unicode() != key.key())) return false;
    if (!dispatch(widget, step, preview, key.isAutoRepeat())) return false;
    event->accept();
    return true;
}

void CommandShortcuts::replay(QWidget *widget, const QKeySequence &command)
{
    if (!widget || command.isEmpty()) return;
    // Local dialogs may implement a command with a QAction, a QShortcut, a
    // button mnemonic, or an input handler. Invoke its original receiver so
    // that editing a binding never duplicates that command's editing logic.
    auto *surface = widget->window();
    if (surface != &window_) {
        for (auto *shortcut : surface->findChildren<QShortcut *>()) {
            if (!shortcut->isEnabled() || !shortcut->keys().contains(command)) continue;
            if (shortcut->context() == Qt::WidgetShortcut && shortcut->parent() != widget) continue;
            shortcut->activated();
            return;
        }
        for (auto *action : surface->actions())
            if (action->shortcuts().contains(command) && action->isEnabled()) { action->trigger(); return; }
        for (auto *button : surface->findChildren<QAbstractButton *>())
            if (button->window() == surface && button->isVisible() && button->shortcut() == command) {
                if (button->isEnabled()) button->click();
                return;
            }
    }
    const auto first = command[0];
    QString text;
    if (first.key() == Qt::Key_Return) text = "\r";
    else if (first.key() == Qt::Key_Tab) text = "\t";
    else if (first.key() == Qt::Key_Space) text = " ";
    const int key = first.key() == Qt::Key_Tab && first.keyboardModifiers().testFlag(Qt::ShiftModifier)
                    ? Qt::Key_Backtab : first.key();
    QKeyEvent event(QEvent::KeyPress, key, first.keyboardModifiers(), text);
    QScopedValueRollback<const QEvent *> guard(replaying_, &event);
    QApplication::sendEvent(widget, &event);
}
