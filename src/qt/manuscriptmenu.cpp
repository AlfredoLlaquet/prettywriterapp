#include "commandshortcuts.h"
#include "mainwindow.h"
#include "manuscripteditor.h"
#include "manuscriptreferences.h"
#include "manuscripttext.h"
#include "manuscriptsession.h"
#include "spellcheck.h"
#include "monoblock.h"
#include "wordselection.h"

#include <QAction>
#include <QMenu>
#include <QMenuBar>
#include <QRegularExpression>
#include <tuple>

namespace {
bool includes(ManuscriptEditor *editor, const QTextCursor &selection, const QTextCursor &hit)
{
    if (!selection.hasSelection()) return false;
    // The printed order of wrapped columns differs from their source order.
    if (!editor->showManuscriptMarkup()) {
        if (const auto grid = editor->tableAt(hit.block())) {
            const auto [first, last] = grid->selectedCells(selection);
            const auto at = grid->parsed.layout.position(hit.blockNumber() - grid->firstBlock, hit.positionInBlock());
            const auto key = [](PrettyTable::Position p) { return std::make_tuple(p.row, p.column, p.offset); };
            return key(first) <= key(at) && key(at) < key(last);
        }
    }
    return hit.position() >= selection.selectionStart() && hit.position() < selection.selectionEnd();
}

QTextCursor wordAt(ManuscriptEditor *editor, QTextCursor hit, bool keyboard)
{
    const auto select = keyboard ? WordSelection::atCaret : WordSelection::atCharacter;
    if (editor->showManuscriptMarkup()) return select(hit);
    const auto grid = editor->tableAt(hit.block());
    if (!grid) return select(hit);
    const auto &layout = grid->parsed.layout;
    auto cell = layout.position(hit.blockNumber() - grid->firstBlock, hit.positionInBlock());
    QTextDocument text;
    ManuscriptText::load(&text, grid->parsed.table.rows[cell.row][cell.column]);
    QTextCursor local(&text);
    local.setPosition(cell.offset);
    const auto word = select(local);
    auto source = [&](int offset) {
        cell.offset = offset;
        const auto p = layout.source(cell);
        return hit.document()->findBlockByNumber(grid->firstBlock + p.line).position() + p.offset;
    };
    hit.setPosition(source(word.anchor()));
    hit.setPosition(source(word.position()), QTextCursor::KeepAnchor);
    return hit;
}
}

void CommandShortcuts::showContextMenu(const QPoint &point, bool keyboard)
{
    const Target original = captureTarget();
    auto *editor = original.editor.data();
    if (!editor) return;
    const auto &caret = original.cursor;
    const auto here = keyboard ? (original.virtualRows ? editor->virtualCaretRect() : editor->cursorRect()).bottomLeft() : point;
    const auto global = editor->viewport()->mapToGlobal(here);
    const bool source = original.source;
    const bool locked = original.readOnly;
    bool border = false;
    auto insertion = caret;
    insertion.clearSelection();
    if (!keyboard) {
        const auto projected = editor->tableCursorAt(point, false, nullptr, &border);
        insertion = projected ? *projected : editor->cursorForPosition(point);
    }
    const bool beyond = keyboard ? original.virtualRows > 0 : editor->virtualTop_ ||
        (insertion.block() == editor->visibleEnd().block() && point.y() >= editor->firstVirtualRowTop());
    const int character = beyond || border ? -1 : keyboard ? caret.position() : editor->characterUnderPointer(point);
    const auto hit = character < 0 ? insertion : editor->at(character);
    const bool selected = keyboard ? caret.hasSelection() : character >= 0 && includes(editor, caret, hit);
    const auto object = keyboard && selected ? caret : hit;
    const bool table = !source && !beyond && editor->isTableBlock(hit.block());
    const bool code = !source && !beyond && Monoblock::at(hit.block()).has_value();
    const bool rule = !source && !beyond && !code && !table && PrettyText::isRule(hit.block().text());
    const bool rich = !source && !code && !rule && !border && !beyond;
    const bool picture = rich && character >= 0 &&
        ManuscriptReferences::selection(editor, object).reference(InlineReferences::Kind::Image, keyboard).has_value();
    const bool link = rich && character >= 0 && !picture &&
        !ManuscriptReferences::addressAt(editor, object.selectionStart(), keyboard).isEmpty();
    auto word = character >= 0 && !picture && !rule ? wordAt(editor, hit, keyboard) : hit;
    static const QRegularExpression letters(QStringLiteral(R"([\p{L}\p{M}\p{N}_])"));
    if (!letters.match(word.selectedText()).hasMatch()) word.clearSelection();
    const auto text = selected ? caret : word;
    const auto paste = selected ? caret : insertion;

    // Keep popup actions separate from the menu bar. A command can be enabled
    // for the clicked cell while it is disabled at the editing caret.
    QPointer<CommandShortcuts> owner(this);
    QPointer<QMenu> menu = new QMenu(editor);
    menu->setObjectName("manuscriptContextMenu");
    menu->setFont(window_.menuBar_->font());
    menu->setAccessibleName(tr("Manuscript commands"));
    QHash<QAction *, QTextCursor> destinations;
    auto add = [&](QMenu *parent, const QString &id, const QTextCursor &target,
                   QString name = {}, bool includeDisabled = false) {
        const auto command = commands_.constFind(id);
        if (command == commands_.cend()) return;
        const bool active = availableAt(id, target);
        if (!active && !includeDisabled) return;
        if (name.isEmpty()) {
            const auto *action = command->actions.value(0).data();
            name = action ? action->text().section(u'\t', 0, 0) : command->name;
        }
        auto keys = effective(active_.value(id));
        if (keys.isEmpty() && id == "openLink") keys = effective(active_.value("follow-link-reference-or-mention"));
        if (keys.isEmpty() && id == "writingView") keys = effective(active_.value("switchManuscriptView"));
        if (!keys.isEmpty()) name += u'\t' + display(keys.first());
        auto *action = parent->addAction(name);
        action->setObjectName(id);
        action->setProperty("writerCommand", id);
        action->setEnabled(active);
        destinations.insert(action, target);
    };
    auto item = [&](const QString &id, const QTextCursor &target, const QString &name = {}) {
        add(menu, id, target, name);
    };
    auto separate = [&] {
        if (!menu->isEmpty() && !menu->actions().last()->isSeparator()) menu->addSeparator();
    };
    if (beyond) {
        item("find-forward", caret, tr("Find…"));
        item("select-all", caret);
    } else {
        if (picture) {
            item("editImage", object);
            item("copyImageAddress", object);
            item("deleteImage", object);
        } else if (link) {
            item("openLink", object, tr("&Open Link"));
            item("copyLinkAddress", object);
            item("editExistingHyperlink", object);
            item("removeHyperlink", object);
        } else if (rule) {
            item("change-divider-style", hit);
            item("delete-divider", hit);
        } else if (code) {
            for (const auto *id : {"mono.language", "mono.copy", "mono.convert", "mono.delete"}) item(id, hit);
        }
        if (rich && character >= 0 && !picture) {
            auto current = [owner, original] {
                if (!owner) return false;
                if (owner->targetIsCurrent(original)) return true;
                owner->window_.showNotice(tr("The manuscript or the word changed. Choose the correction again."));
                return false;
            };
            auto *spelling = window_.active_->spelling_->suggestions(menu, character, current);
            if (spelling) add(spelling, "add-word-at-caret-to-dictionary", hit, tr("Add to &Dictionary"));
        }
        if (table) {
            auto *commands = menu->addMenu(tr("Table"));
            commands->setObjectName("contextTable");
            if (!border) {
                for (const auto *id : {"tableAddRow", "tableDeleteRow", "tableAddColumn", "tableDeleteColumn", "tableColumnWidth"})
                    add(commands, id, hit);
                commands->addSeparator();
            }
            for (const auto *id : {"tableWidth", "tableStyle", "tableConvert", "tableDelete"}) add(commands, id, hit);
        }
        if (rich && text.hasSelection() && (!picture || selected)) {
            separate();
            item("bold", text);
            item("italics", text);
            item("editHyperlink", text);
            item("offline-thesaurus", text);
            item("add-selection-as-character", text);
            item("add-selection-as-recurring", text);
        }
        if (rich) {
            separate();
            const auto paragraph = ManuscriptReferences::selection(editor, hit);
            if (paragraph.valid() && paragraph.text.isEmpty()) {
                auto *insert = menu->addMenu(tr("Insert"));
                for (const auto *id : {"editHyperlink", "insertImage", "insert-symbol", "insert-divider", "tableInsert", "mono.create"})
                    add(insert, id, insertion);
            }
            item("add-bookmark", hit, tr("Add Bookmark…"));
            item("copyTitleAddress", hit);
            item("copyParagraphAddress", hit);
            if (editor->model().isGeneric()) {
                if (!table) {
                    auto *styles = menu->addMenu(tr("Style"));
                    for (auto *style : window_.styleActions_) add(styles, style->property("writerCommand").toString(), hit);
                }
                item("renumber-current-list", hit);
            }
            if (!table) {
                item("copy-crumb", hit);
                if (!editor->model().isGeneric()) {
                    item("copy-lowercase-header", hit);
                    item("new-crumb", hit);
                    item("delete-current-crumb", hit);
                }
            }
        }
        if (!locked) {
            separate();
            add(menu, "undo", caret, {}, true);
            add(menu, "redo", caret, {}, true);
        }
        if (!border) {
            separate();
            if (!locked) add(menu, "cut", text, {}, true);
            add(menu, "copy", text, {}, true);
            if (!locked) add(menu, "paste", paste, {}, true);
            if (!locked && word.hasSelection()) item("select-word-at-caret", hit, tr("Select Word"));
        }
        item("select-all", caret);
        item("find-forward", caret, tr("Find…"));
        if (source) {
            separate();
            item("editPrettyText", caret);
            item("writingView", caret, tr("Return to Writing View"));
        }
    }

    // QAction::trigger() also covers accessibility clients that choose an item
    // directly. Wait for the popup to close before opening another dialog.
    QPointer<QAction> chosen;
    connect(menu, &QMenu::triggered, menu, [&](QAction *action) { chosen = action; });
    const auto result = menu->exec(global);
    if (!owner || !menu) return;
    if (!chosen) chosen = result;
    const auto id = chosen ? chosen->property("writerCommand").toString() : QString();
    const auto cursor = destinations.value(chosen);
    delete menu.data();
    if (id.isEmpty() || cursor.isNull()) {
        if (targetIsCurrent(original)) restoreTarget(original);
        else if (original.editor && original.editor == window_.editor()) window_.restoreEditorFocus();
        return;
    }
    auto target = original;
    target.cursor = cursor;
    invokeAt(id, target);
}
