#include "manuscriptreferences.h"
#include "manuscripteditor.h"
#include "manuscriptspacing.h"
#include "committedpunctuation.h"
#include "manuscripttext.h"
#include "monoblock.h"
#include "prettytext.h"

#include <QScopedValueRollback>
#include <QTextBoundaryFinder>

namespace {
using PrettyTable::Position;
using Located = ManuscriptEditor::LocatedTable;

int lastBlock(const Located& grid)
{
    return grid.firstBlock + int(grid.parsed.layout.lines.size()) - 1;
}

int gridEnd(const QTextDocument* document, const Located& grid)
{
    const auto block = document->findBlockByNumber(lastBlock(grid));
    return block.position() + block.length() - 1;
}

Position cellAt(const Located& grid, const QTextCursor& cursor)
{
    return grid.parsed.layout.position(cursor.blockNumber() - grid.firstBlock, cursor.positionInBlock());
}

int documentPosition(const QTextDocument* document, const Located& grid, Position pos)
{
    const auto target = grid.parsed.layout.source(pos);
    return document->findBlockByNumber(grid.firstBlock + target.line).position() + target.offset;
}

int stringPosition(const QStringList& lines, PrettyTable::Source pos)
{
    int result = pos.offset;
    for (int i = 0; i < pos.line; ++i) result += int(lines[i].size()) + 1;
    return result;
}

QString rawRange(const QTextCursor& cursor)
{
    const int first = cursor.selectionStart(), last = cursor.selectionEnd();
    QString text;
    auto block = cursor.document()->findBlock(first);
    for (; block.isValid() && block.position() <= last; block = block.next()) {
        if (block.position() > first) text += u'\n';
        int left = qMax(0, first - block.position());
        int right = qMin(block.length() - 1, last - block.position());
        text += ManuscriptText::blockText(block).mid(left, right - left);
    }
    return text;
}

int nextStop(const QString& text, int offset, bool backwards, bool word)
{
    if (word) {
        QTextDocument doc;
        ManuscriptText::load(&doc, text);
        QTextCursor cursor(&doc);
        cursor.setPosition(offset);
        cursor.movePosition(backwards ? QTextCursor::PreviousWord : QTextCursor::NextWord);
        return cursor.position();
    }
    QTextBoundaryFinder boundary(QTextBoundaryFinder::Grapheme, text);
    boundary.setPosition(offset);
    const int next = backwards ? boundary.toPreviousBoundary() : boundary.toNextBoundary();
    return next < 0 ? (backwards ? 0 : int(text.size())) : int(next);
}

// A cell owns its emphasis even when its text wraps over several physical
// rows. Work in that logical text and put the caret back after a visible
// character. The same Pretty Text rewrite is used for ordinary prose.
std::optional<QString> replaceCellText(const QString& original, int first, int last, const QString& insertion,
                                       int typingStyle, int& caret, bool rich = false)
{
    if (rich) {
        const auto line = PrettyText::analyze(original, false);
        auto left = PrettyText::joinInline(line.fragment(0, line.visibleOffset(first)), insertion);
        if (!left) return {};
        return PrettyText::joinInline(std::move(*left), line.fragment(line.visibleOffset(last), int(line.words.size())), &caret);
    }
    if (typingStyle <= 0 && !PrettyText::hasPresentation(original, false)) {
        const auto literal = PrettyText::escapeLiteral(insertion);
        caret = first + int(literal.size());
        return original.left(first) + literal + original.mid(last);
    }
    const auto parsed = PrettyText::analyze(original, false);
    const int left = parsed.visibleOffset(first);
    if (parsed.imageAt(parsed.visibleOffset(last)) && (insertion.endsWith(u'\\')
        || (insertion.isEmpty() && left > 0 && parsed.words[left - 1] == u'\\'))) return {};
    const int inherited = last > first && left < parsed.styles.size()
        ? parsed.styles[left] : parsed.styleAtCaret(first);
    const int style = typingStyle < 0 ? inherited : typingStyle;
    const auto result = parsed.replace(original, first, last, insertion, style);
    caret = PrettyText::analyze(result, false).caretAfter(left + int(insertion.size()));
    return result;
}

bool before(Position a, Position b)
{
    return a.row < b.row || (a.row == b.row && (a.column < b.column ||
        (a.column == b.column && a.offset < b.offset)));
}

bool sameCell(Position a, Position b) { return a.row == b.row && a.column == b.column; }

bool bottom(QStringView text)
{
    return !text.isEmpty() && (text.front() == u'└' || text.front() == u'┗' || text.front() == u'╚');
}

}

std::optional<ManuscriptEditor::LocatedTable> ManuscriptEditor::tableAt(const QTextBlock& block) const
{
    if (!block.isValid() || !model_ || !model_->isGeneric() || Monoblock::at(block)) return {};
    const int number = block.blockNumber();
    auto found = tableCache_.upperBound(number);
    if (found != tableCache_.cbegin()) {
        --found;
        if (number <= lastBlock(found.value())) return found.value();
    }
    if (!PrettyTable::isFrameLine(block.text())) return {};
    auto first = block;
    while (!PrettyTable::isOpening(first.text())) {
        first = first.previous();
        if (!first.isValid() || !PrettyTable::isFrameLine(first.text()) || bottom(first.text())) return {};
    }
    QStringList text;
    for (auto line = first; line.isValid(); line = line.next()) {
        const auto value = ManuscriptText::blockText(line);
        if (!PrettyTable::isFrameLine(value) || (line != first && PrettyTable::isOpening(value))) break;
        text.append(value);
        if (bottom(value)) break;
    }
    auto parsed = PrettyTable::parse(text);
    if (!parsed) return {};
    LocatedTable result{first.blockNumber(), std::move(*parsed)};
    tableCache_.insert(result.firstBlock, result);
    return number <= lastBlock(result) ? std::optional<LocatedTable>(result) : std::nullopt;
}

bool ManuscriptEditor::isTableBlock(const QTextBlock& block) const { return tableAt(block).has_value(); }
bool ManuscriptEditor::tableAtCaret() const { return !rows_ && isTableBlock(textCursor().block()); }

void ManuscriptEditor::repairTables(bool opening)
{
    if (!model_->isGeneric()) return;
    QTextCursor transaction(document());
    bool repairing = false;
    for (auto block = document()->begin(); block.isValid();) {
        if (!PrettyTable::isOpening(block.text())) { block = block.next(); continue; }
        auto grid = tableAt(block);
        if (!grid) { block = block.next(); continue; }
        const auto following = document()->findBlockByNumber(lastBlock(*grid)).next();
        if (grid->parsed.repaired) {
            if (!repairing) { transaction.beginEditBlock(); repairing = true; }
            QTextCursor edit(block);
            edit.setPosition(gridEnd(document(), *grid), QTextCursor::KeepAnchor);
            ManuscriptText::insert(edit, grid->parsed.table.render().lines.join(u'\n'));
        }
        block = following;
    }
    if (repairing) {
        transaction.endEditBlock();
        if (opening) document()->clearUndoRedoStacks();
        if (onPasteRefused) onPasteRefused(tr("The table borders and spacing have been repaired."));
    }
}

void ManuscriptEditor::replaceTableRange(int start, int end, const QString& source, int caretOffset, int anchorOffset,
                                         const TableState* newTable)
{
    if (isReadOnly()) return;
    const bool continuePictureText = typingInCell_ && editRun_ == EditRun::PictureCellTyping;
    finishTyping();
    clearProposal();
    clearAlignment();
    auto edit = at(start);
    edit.setPosition(clampPosition(end), QTextCursor::KeepAnchor);
    const auto old = rawRange(edit);
    int prefix = 0, suffix = 0;
    const int shared = int(qMin(old.size(), source.size()));
    while (prefix < shared && old[prefix] == source[prefix]) ++prefix;
    if (prefix > 0 && prefix < old.size() && old[prefix - 1].isHighSurrogate()) --prefix;
    while (suffix < shared - prefix && old[old.size() - suffix - 1] == source[source.size() - suffix - 1]) ++suffix;
    if (suffix && old[old.size() - suffix].isLowSurrogate()) --suffix;
    std::unique_ptr<EditViewUndoItem> view;
    if (document()->isUndoRedoEnabled()) {
        auto previous = tableAt(document()->findBlock(start));
        if (!previous && start < end) previous = tableAt(document()->findBlock(start + 1));
        const bool coversGrid = previous && !previous->parsed.repaired &&
            start <= document()->findBlockByNumber(previous->firstBlock).position() && end >= gridEnd(document(), *previous);
        const bool cellsChanged = newTable && coversGrid && newTable->table.rows != previous->parsed.table.rows;
        if (old != source || cellsChanged) {
            view = std::make_unique<EditViewUndoItem>(*this);
            if (coversGrid) view->oldTable = TableState{previous->firstBlock, previous->parsed.table};
            if (newTable) view->newTable = *newTable;
        }
    }
    QScopedValueRollback<bool> editing(editing_, true);
    clearVirtual();
    if (continuePictureText) edit.joinPreviousEditBlock();
    else edit.beginEditBlock();
    if (old != source) {
        // A reflow moves disjoint pieces of the same word between physical
        // rows. Qt can track contiguous edits, but its old spelling cursors
        // would briefly underline unrelated neighbors before the next scan.
        if (spellingHighlights_.removeIf([&](const QTextEdit::ExtraSelection& mark) {
                return mark.cursor.selectionStart() < end && mark.cursor.selectionEnd() > start;
            })) refreshExtraSelections();
        edit.setPosition(start + prefix);
        edit.setPosition(end - suffix, QTextCursor::KeepAnchor);
        ManuscriptText::insert(edit, source.mid(prefix, source.size() - prefix - suffix));
    }
    auto caret = at(start + anchorOffset);
    caret.setPosition(clampPosition(start + caretOffset), QTextCursor::KeepAnchor);
    if (view) {
        view->saveSelection(caret);
        document()->appendUndoItem(view.release());
    }
    edit.endEditBlock();
    setTextCursor(caret);
    ensureCursorVisible();
}

void ManuscriptEditor::replaceTableSource(int start, int end, const QString& source, int caretOffset)
{
    replaceTableRange(start, end, source, caretOffset, caretOffset);
}

void ManuscriptEditor::writeTable(int start, int end, const PrettyTable::Table& table, Position caret,
                                  const QString& beforeText, const QString& afterText, Position anchor)
{
    if (isReadOnly() || !model_->isGeneric()) return;
    auto layout = table.render();
    const int position = int(beforeText.size()) + stringPosition(layout.lines, layout.source(caret));
    const int selection = anchor.valid()
        ? int(beforeText.size()) + stringPosition(layout.lines, layout.source(anchor)) : position;
    const auto source = beforeText + layout.lines.join(u'\n') + afterText;
    const TableState state{document()->findBlock(start).blockNumber() + int(beforeText.count(u'\n')), table};
    replaceTableRange(start, end, source, position, selection, &state);
    tableCache_.insert(state.firstBlock, {state.firstBlock, {table, std::move(layout), false}});
}

bool ManuscriptEditor::renumberTableList()
{
    const auto grid = tableAt(textCursor().block());
    if (!grid || rows_) return false;
    auto table = grid->parsed.table;
    auto position = cellAt(*grid, textCursor());
    const int column = position.column;
    QStringList cells;
    int start = 0;
    for (int row = 0; row < table.rows.size(); ++row) {
        const auto& cell = table.rows[row][column];
        cells.append(cell);
        if (row < position.row) start += int(cell.size()) + 1;
    }
    QTextDocument logical;
    ManuscriptText::load(&logical, cells.join(u'\n'));
    QTextCursor caret(&logical);
    caret.setPosition(start + position.offset);
    GenericList::recalculate(&logical, GenericList::wholeDocument(&logical), false, caret.block());
    const auto lines = ManuscriptText::documentText(&logical).split(u'\n');
    int line = 0;
    bool changed = false;
    for (int row = 0; row < table.rows.size(); ++row) {
        const int count = 1 + cells[row].count(u'\n');
        const auto replacement = lines.mid(line, count).join(u'\n');
        if (row == position.row) {
            const int cellStart = logical.findBlockByNumber(line).position();
            position.offset = caret.position() - cellStart;
        }
        changed |= replacement != cells[row];
        table.rows[row][column] = replacement;
        line += count;
    }
    if (changed) writeTable(document()->findBlockByNumber(grid->firstBlock).position(), gridEnd(document(), *grid), table, position);
    return true;
}

bool ManuscriptEditor::pasteTable(const QString& text)
{
    if (isReadOnly() || showManuscriptMarkup_ || !model_->isGeneric() || !PrettyTable::isOpening(text)) return false;
    const auto cursor = textCursor();
    int start = cursor.selectionStart(), end = cursor.selectionEnd();
    if (!rows_) {
        for (const int pos : {start, end}) {
            const auto existing = tableAt(document()->findBlock(pos));
            if (existing && (start > document()->findBlockByNumber(existing->firstBlock).position() ||
                             end < gridEnd(document(), *existing))) return false;
        }
    }
    QString source = text;
    source.replace(QStringLiteral("\r\n"), QStringLiteral("\n")).replace(u'\r', u'\n');
    const auto lines = source.split(u'\n');
    const auto parsed = PrettyTable::parse(lines);
    if (!parsed) return false;
    const int consumed = int(parsed->layout.lines.size());
    for (int i = consumed; i < lines.size(); ++i)
        if (!lines[i].isEmpty()) return false;
    QString before;
    if (rows_) {
        start = end = document()->characterCount() - 1;
        before = QString(rows_, u'\n');
    } else if (!at(start).atBlockStart()) {
        before = u'\n';
    }
    const int breaks = int(lines.size()) - consumed;
    QString after(qMax(breaks, at(end).atBlockEnd() ? 0 : 1), u'\n');
    const auto removed = removedSelection(cursor);
    writeTable(start, end, parsed->table, {0, 0, 0}, before, after);
    copyRemovedText(removed);
    if (parsed->repaired && onPasteRefused) onPasteRefused(tr("The table borders and spacing have been repaired."));
    return true;
}

// A logical selection can start in a paragraph, pass through complete
// tables, and finish partway through a cell (or the reverse). Replace that
// range in one undo item, retaining both partially selected grids.
bool ManuscriptEditor::editAcrossTableBoundary(const QTextCursor& cursor, const QString& input,
                                               Input kind, bool copyRemoval)
{
    const int first = cursor.selectionStart(), last = cursor.selectionEnd();
    const auto left = at(first), right = at(last);
    auto leftGrid = tableAt(left.block()), rightGrid = tableAt(right.block());
    if (leftGrid && rightGrid && leftGrid->firstBlock == rightGrid->firstBlock) return false;
    const bool keepLeft = leftGrid && first > document()->findBlockByNumber(leftGrid->firstBlock).position();
    const bool keepRight = rightGrid && last < gridEnd(document(), *rightGrid);
    if (!keepLeft && !keepRight) return false;
    if (isReadOnly()) return true;

    const auto removed = copyRemoval ? removedSelection(cursor) : QString();
    QStringList pieces;
    int caret = 0;
    const int from = leftGrid ? document()->findBlockByNumber(leftGrid->firstBlock).position() : left.block().position();
    const int to = rightGrid ? gridEnd(document(), *rightGrid) : right.block().position() + right.block().length() - 1;

    if (keepLeft) {
        auto& table = leftGrid->parsed.table;
        auto pos = cellAt(*leftGrid, left);
        const int cols = table.widths.size(), index = pos.row * cols + pos.column;
        auto& selected = table.rows[pos.row][pos.column];
        const auto text = kind == Input::RichPaste ? cellFragment(input) : input;
        const auto revised = replaceCellText(selected, pos.offset, int(selected.size()), text, -1, pos.offset, kind == Input::RichPaste);
        if (!revised) {
            if (onPasteRefused) onPasteRefused(PrettyText::imageAfterBackslashMessage());
            return true;
        }
        selected = PrettyTable::normalizeCell(*revised, spacing_.tabWidth, &pos.offset);
        for (int i = index + 1; i < table.rows.size() * cols; ++i) table.rows[i / cols][i % cols].clear();
        // Validate width and total size before replacing either endpoint.
        QString error;
        if (!table.setCell(pos.row, pos.column, selected, &error)) {
            if (onPasteRefused) onPasteRefused(error);
            return true;
        }
        const auto rendered = table.render();
        caret = stringPosition(rendered.lines, rendered.source(pos));
        pieces.append(rendered.lines.join(u'\n'));
    } else {
        const auto parsed = PrettyText::analyze(ManuscriptText::blockText(left.block()));
        QString prefix = leftGrid ? QString() : parsed.fragment(0, parsed.visibleOffset(left.positionInBlock()));
        const auto added = kind == Input::RichPaste ? input : PrettyText::escapeLiteral(input);
        if (!prefix.isEmpty() || !added.isEmpty()) {
            if (kind == Input::RichPaste && (PrettyText::heading(added.section(u'\n', 0, 0))
                || PrettyText::isRule(added.section(u'\n', 0, 0)) || PrettyTable::isOpening(added))) {
                if (!prefix.isEmpty()) pieces.append(PrettyText::title(parsed.headingStyle, prefix));
                pieces.append(added);
                caret = pieces.join(u'\n').size();
            } else {
                pieces.append(PrettyText::title(leftGrid ? 0 : parsed.headingStyle, prefix + added));
                caret = int(pieces.first().size() - (leftGrid ? 0 : PrettyText::suffix(parsed.headingStyle).size()));
            }
        }
    }

    if (keepRight) {
        auto& table = rightGrid->parsed.table;
        const auto pos = cellAt(*rightGrid, right);
        const int cols = table.widths.size(), index = pos.row * cols + pos.column;
        for (int i = 0; i < index; ++i) table.rows[i / cols][i % cols].clear();
        auto& cell = table.rows[pos.row][pos.column];
        const auto parsed = PrettyText::analyze(cell, false);
        cell = parsed.fragment(parsed.visibleOffset(pos.offset), int(parsed.words.size()));
        const auto rendered = table.render();
        if (pieces.isEmpty()) caret = stringPosition(rendered.lines, rendered.source({0, 0, 0}));
        pieces.append(rendered.lines.join(u'\n'));
    } else if (!rightGrid) {
        const auto parsed = PrettyText::analyze(ManuscriptText::blockText(right.block()));
        const auto suffix = parsed.fragment(parsed.visibleOffset(right.positionInBlock()), int(parsed.words.size()));
        if (!suffix.isEmpty() || !right.positionInBlock()) pieces.append(PrettyText::title(parsed.headingStyle, suffix));
    }
    replaceTableSource(from, to, pieces.join(u'\n'), caret);
    copyRemovedText(removed);
    return true;
}

bool ManuscriptEditor::editTableSelection(const QTextCursor& cursor, const QString& input, Input kind,
                                          QString*, bool explicitList, bool copyRemoval)
{
    if (showManuscriptMarkup_ || rows_ || !model_->isGeneric()) return false;
    auto grid = tableAt(cursor.block());
    if (!grid && cursor.hasSelection()) grid = tableAt(document()->findBlock(cursor.anchor()));
    if (!grid) return false;
    if (cursor.hasSelection() && editAcrossTableBoundary(cursor, input, kind, copyRemoval)) return true;
    const int first = document()->findBlockByNumber(grid->firstBlock).position();
    const int end = gridEnd(document(), *grid);
    if (cursor.hasSelection() && cursor.selectionStart() <= first && cursor.selectionEnd() >= end)
        return false; // A selection that covers a whole table is an ordinary manuscript range.
    if (isReadOnly()) return true;
    if (cursor.selectionStart() < first || cursor.selectionEnd() > end) {
        if (onPasteRefused) onPasteRefused(tr("Select the whole table, or edit the text inside its cells."));
        return true;
    }

    auto a = cellAt(*grid, cursor), b = cellAt(*grid, at(cursor.anchor()));
    if (before(b, a)) std::swap(a, b);
    auto table = grid->parsed.table;
    const int cols = int(table.widths.size());
    const QString removed = copyRemoval && copyDeleted_ && cursor.hasSelection() ? selectionText(cursor) : QString();
    QString insertion = kind == Input::RichPaste ? cellFragment(input) : input;
    insertion.replace(QStringLiteral("\r\n"), QStringLiteral("\n")).replace(u'\r', u'\n');
    const bool enter = kind == Input::Typed && input == u"\n";
    QString nextProposal, error;
    Position destination = a;
    if (!sameCell(a, b)) {
        const int lo = a.row * cols + a.column, hi = b.row * cols + b.column;
        for (int i = lo; i <= hi; ++i) {
            const int r = i / cols, c = i % cols;
            const auto& original = table.rows[r][c];
            const int from = i == lo ? a.offset : 0;
            const int to = i == hi ? b.offset : int(original.size());
            int caret;
            const auto revised = replaceCellText(original, from, to, i == lo ? insertion : QString(), -1,
                                                  caret, kind == Input::RichPaste);
            if (!revised) { error = PrettyText::imageAfterBackslashMessage(); break; }
            const auto kept = PrettyTable::normalizeCell(*revised, spacing_.tabWidth, &caret);
            if (i == lo) destination.offset = caret;
            if (!table.setCell(r, c, kept, &error)) break;
        }
    } else {
        const QString original = table.rows[a.row][a.column];
        if (kind == Input::Typed && input.isEmpty() && a.offset == b.offset && !explicitList) return true;
        if (kind == Input::Typed && overwriteMode() && a.offset == b.offset && !enter && !explicitList) {
            const auto line = PrettyText::analyze(original, false);
            int next = line.visibleOffset(a.offset);
            QTextBoundaryFinder typed(QTextBoundaryFinder::Grapheme, insertion);
            while (typed.toNextBoundary() >= 0 && next < line.words.size())
                next = nextStop(line.words, next, false, false);
            b.offset = qMax(a.offset, line.caretAfter(next));
        }
        // A temporary document contains just this column. The existing smart-list grammar
        // can therefore see earlier items in this cell or above it, including intervening
        // blank lines, without interpreting a number in a neighboring column as a sibling.
        QStringList cells;
        int cellStart = 0;
        for (int r = 0; r < table.rows.size(); ++r) {
            cells << table.rows[r][a.column];
            if (r < a.row) cellStart += int(cells.last().size()) + 1;
        }
        QTextDocument column;
        ManuscriptText::load(&column, cells.join(u'\n'));
        QTextCursor local(&column);
        local.setPosition(cellStart + a.offset);
        local.setPosition(cellStart + b.offset, QTextCursor::KeepAnchor);
        auto previous = local.block().previous();
        while (previous.isValid() && previous.text().trimmed().isEmpty()) previous = previous.previous();
        const bool empty = local.block().text().isEmpty() && !local.hasSelection();
        const bool list = explicitList || GenericList::prefixLength(local.block()) > 0
            || (tableProposalAt_.valid() && sameCell(a, tableProposalAt_));
        const bool blank = enter && ManuscriptSpacing::blankWritingLine(local.block(), false);
        const bool addSpace = !blank && (list ? spacing_.autoListBlank : spacing_.autoBlank);
        const auto breaks = QString(addSpace ? 2 : 1, u'\n');
        QString prefix;
        if ((smartLists_ || explicitList) && !local.hasSelection()) {
            if (explicitList || (enter && !blank)) prefix = GenericList::nextPrefix(empty ? previous : local.block(), explicitList);
            else if (!enter && empty && kind != Input::Erase && kind != Input::WholeWord &&
                     !(declinedListParagraph_ == cursor.block() && sameCell(a, declinedTableAt_))) {
                prefix = GenericList::nextPrefix(previous);
            }
        }
        if (tableProposalAt_.valid() && sameCell(a, tableProposalAt_) && a.offset == tableProposalAt_.offset) {
            if (enter && !explicitList) {
                declinedTableAt_ = a;
                declinedListParagraph_ = cursor.block();
                clearProposal();
                prefix.clear();
            } else {
                if (!insertion.isEmpty() && insertion.trimmed().isEmpty() && !enter) return true;
                prefix = proposal_;
            }
        }
        if (explicitList && prefix.isEmpty()) return true;

        if (explicitList) {
            if (!empty) local.movePosition(QTextCursor::EndOfBlock);
            insertion = empty ? QString() : breaks;
            nextProposal = prefix;
        } else if (enter) {
            insertion = breaks;
            if (local.atBlockEnd()) nextProposal = prefix;
            else insertion += prefix;
        } else if (!prefix.isEmpty() && !GenericList::suppliedPrefix(insertion, prefix)) {
            insertion.prepend(prefix);
        }
        const int oldLines = original.count(u'\n') + 1;
        const QString selected = rawRange(local);
        const int newLines = oldLines - selected.count(u'\n') + insertion.count(u'\n');
        const auto membership = GenericList::beforeEdit(local, insertion, smartLists_, 0);
        const int from = local.selectionStart() - cellStart;
        const int to = local.selectionEnd() - cellStart;
        const int style = kind == Input::Typed && !enter && !explicitList ? typingMask_ : -1;
        int caret;
        const auto replaced = replaceCellText(original, from, to, insertion, style, caret, kind == Input::RichPaste);
        if (!replaced) {
            if (onPasteRefused) onPasteRefused(PrettyText::imageAfterBackslashMessage());
            return true;
        }
        const auto revised = PrettyTable::normalizeCell(*replaced, spacing_.tabWidth, &caret);
        local.setPosition(cellStart);
        local.setPosition(cellStart + int(original.size()), QTextCursor::KeepAnchor);
        ManuscriptText::insert(local, revised);
        local.setPosition(cellStart + caret);
        if (smart_ && kind == Input::Typed && !insertion.isEmpty() && !explicitList) {
            if (!tablePunctuation_) tablePunctuation_ = std::make_unique<CommittedPunctuation>();
            // A formatting rewrite can move the input past opening guillemets.
            const int start = local.position() - int(insertion.size());
            auto typed = local;
            typed.setPosition(qMax(0, start), QTextCursor::KeepAnchor);
            if (start >= 0 && rawRange(typed) == insertion)
                tablePunctuation_->feed(&column, start, insertion, false);
            else tablePunctuation_->reset();
        } else if (tablePunctuation_) {
            if (smart_ && (kind == Input::Erase || kind == Input::WholeWord))
                tablePunctuation_->afterDeletion(&column, local.position());
            else tablePunctuation_->reset();
        }
        GenericList::recalculate(&column, membership, false);
        auto block = column.begin();
        for (int r = 0; r < cells.size(); ++r) {
            const int count = r == a.row ? newLines : int(cells[r].count(u'\n')) + 1;
            if (r == a.row) destination.offset = local.position() - block.position();
            QStringList lines;
            for (int n = 0; n < count && block.isValid(); ++n, block = block.next())
                lines << ManuscriptText::blockText(block);
            auto value = lines.join(u'\n');
            if (r == a.row)
                value = PrettyTable::normalizeCell(value, spacing_.tabWidth, &destination.offset);
            if (value != cells[r] && !table.setCell(r, a.column, value, &error)) break;
        }
    }
    if (!error.isEmpty()) {
        if (onPasteRefused) onPasteRefused(error);
        return true;
    }
    freshCell_ = {};
    QScopedValueRollback<bool> typing(typingInCell_, true);
    const bool continuePictureText = editRun_ == EditRun::PictureCellTyping && kind == Input::Typed &&
        !enter && !explicitList && !cursor.hasSelection() && !input.contains(u'\n');
    if (!continuePictureText) editRun_ = EditRun::None;
    writeTable(first, end, table, destination);
    if (continuePictureText) editRun_ = EditRun::PictureCellTyping;
    if ((kind == Input::Typed && input == u"\n") || (explicitList && !nextProposal.isEmpty())) {
        freshCell_ = textCursor();
        screenRows_.clear();
        viewport()->update();
    }
    if (!nextProposal.isEmpty()) {
        setProposal(textCursor().block(), nextProposal);
        tableProposalAt_ = destination;
    }
    if (!removed.isEmpty()) copyRemovedText(removed);
    if (kind == Input::Typed && !input.isEmpty() && onTypedText) onTypedText();
    return true;
}

void ManuscriptEditor::finishCellPunctuation()
{
    if (!tablePunctuation_ || !tablePunctuation_->pending() || isReadOnly()) return;
    const auto cursor = textCursor();
    auto grid = tableAt(cursor.block());
    if (!grid || cursor.hasSelection()) { tablePunctuation_->reset(); return; }
    auto pos = cellAt(*grid, cursor);
    QStringList cells;
    int start = 0;
    for (int r = 0; r < grid->parsed.table.rows.size(); ++r) {
        cells.append(grid->parsed.table.rows[r][pos.column]);
        if (r < pos.row) start += int(cells.last().size()) + 1;
    }
    const auto old = cells.join(u'\n');
    QTextDocument column;
    ManuscriptText::load(&column, old);
    QTextCursor caret(&column);
    caret.setPosition(start + pos.offset);
    tablePunctuation_->finish(&column, false);
    const auto resolved = ManuscriptText::documentText(&column);
    if (resolved == old) return;
    const int size = int(cells[pos.row].size() + resolved.size() - old.size());
    grid->parsed.table.rows[pos.row][pos.column] = resolved.mid(start, size);
    pos.offset = caret.position() - start;
    QScopedValueRollback<bool> typing(typingInCell_, true);
    writeTable(document()->findBlockByNumber(grid->firstBlock).position(), gridEnd(document(), *grid),
               grid->parsed.table, pos);
}

bool ManuscriptEditor::eraseTableCharacter(bool backward, bool word)
{
    if (rows_ || showManuscriptMarkup_) return false;
    auto c = textCursor();
    auto grid = tableAt(c.block());
    if (!grid) {
        if (c.hasSelection() || !(backward ? c.atBlockStart() : c.atBlockEnd())) return false;
        const auto adjacent = tableAt(backward ? c.block().previous() : c.block().next());
        if (!adjacent) return false;
        // Joining this prose line to the outer rail would destroy the grid.
        const auto& rows = adjacent->parsed.table.rows;
        Position edge{0, 0, 0};
        if (backward) edge = {int(rows.size()) - 1, int(rows.last().size()) - 1, int(rows.last().last().size())};
        c.setPosition(documentPosition(document(), *adjacent, edge));
        setTextCursor(c);
        return true;
    }
    if (c.hasSelection()) return editTableSelection(c, {}, Input::Erase);
    if (tableProposalAt_.valid() && backward) {
        declinedTableAt_ = tableProposalAt_;
        declinedListParagraph_ = c.block();
        clearProposal();
        return true;
    }
    auto pos = cellAt(*grid, c);
    const auto& text = grid->parsed.table.rows[pos.row][pos.column];
    const auto visible = PrettyText::analyze(text, false);
    const int wordOffset = visible.visibleOffset(pos.offset);
    const int target = nextStop(visible.words, wordOffset, backward, word);
    if (target == wordOffset) return true;
    const int left = qMin(target, wordOffset), right = qMax(target, wordOffset);
    pos.offset = visible.source.value(left, int(text.size()));
    c.setPosition(documentPosition(document(), *grid, pos));
    pos.offset = visible.caretAfter(right);
    c.setPosition(documentPosition(document(), *grid, pos), QTextCursor::KeepAnchor);
    return editTableSelection(c, {}, Input::Erase, nullptr, false, false);
}

QPair<Position, Position> ManuscriptEditor::LocatedTable::selectedCells(const QTextCursor& cursor) const
{
    const auto* doc = cursor.document();
    const auto& rows = parsed.table.rows;
    const int first = cursor.selectionStart(), last = cursor.selectionEnd();
    Position a{0, 0, 0}, b{int(rows.size()) - 1, int(rows.last().size()) - 1, int(rows.last().last().size())};
    if (first > doc->findBlockByNumber(firstBlock).position()) {
        const auto block = doc->findBlock(first);
        a = parsed.layout.position(block.blockNumber() - firstBlock, first - block.position());
    }
    if (last < gridEnd(doc, *this)) {
        const auto block = doc->findBlock(last);
        b = parsed.layout.position(block.blockNumber() - firstBlock, last - block.position());
    }
    if (before(b, a)) std::swap(a, b);
    return {a, b};
}

ManuscriptEditor::EmphasisState ManuscriptEditor::tableEmphasisState(const LocatedTable& grid, const QTextCursor& cursor, int bits) const
{
    const auto [a, b] = grid.selectedCells(cursor);
    const auto& table = grid.parsed.table;
    EmphasisState state;
    if (!cursor.hasSelection()) {
        const auto line = PrettyText::analyze(table.rows[a.row][a.column], false);
        state.present = (typingMask_ >= 0 ? typingMask_ : line.styleAtCaret(a.offset)) & bits;
        return state;
    }
    const int cols = table.widths.size();
    const int first = a.row * cols + a.column, last = b.row * cols + b.column;
    for (int i = first; i <= last; ++i) {
        const auto line = PrettyText::analyze(table.rows[i / cols][i % cols], false);
        const int from = i == first ? line.visibleOffset(a.offset) : 0;
        const int to = i == last ? line.visibleOffset(b.offset) : int(line.styles.size());
        for (int j = from; j < to; ++j) {
            if (line.insideFootnote(line.source[j]) || line.words[j].isSpace()) continue;
            state.present |= line.styles[j] & bits;
            state.absent |= ~line.styles[j] & bits;
        }
    }
    return state;
}

bool ManuscriptEditor::toggleTableTypingEmphasis(int bit)
{
    const auto caret = textCursor();
    const auto grid = tableAt(caret.block());
    if (!grid || rows_) return false;
    const auto pos = cellAt(*grid, caret);
    const auto line = PrettyText::analyze(grid->parsed.table.rows[pos.row][pos.column], false);
    if (pos.offset && line.insideFootnote(pos.offset - 1) && line.insideFootnote(pos.offset)) return true;
    if (typingMask_ < 0) typingMask_ = line.styleAtCaret(pos.offset);
    typingMask_ ^= bit;
    return true;
}

bool ManuscriptEditor::applyTableEmphasis(const LocatedTable& grid, int bit, bool add, QTextCursor& left, QTextCursor& right)
{
    auto selection = left;
    selection.setPosition(right.position(), QTextCursor::KeepAnchor);
    const auto [a, b] = grid.selectedCells(selection);
    auto table = grid.parsed.table;
    const int cols = int(table.widths.size());
    const int first = a.row * cols + a.column, last = b.row * cols + b.column;
    for (int i = first; i <= last; ++i) {
        auto& cell = table.rows[i / cols][i % cols];
        const auto line = PrettyText::analyze(cell, false);
        const int from = i == first ? line.visibleOffset(a.offset) : 0;
        const int to = i == last ? line.visibleOffset(b.offset) : int(line.styles.size());
        auto styles = line.styles;
        for (int j = from; j < to; ++j) {
            if (!line.insideFootnote(line.source[j]))
                styles[j] = add ? (styles[j] | bit) : (styles[j] & ~bit);
        }
        cell = line.restyled(cell, styles);
    }
    if (table.rows == grid.parsed.table.rows) return false;
    QString error;
    if (!table.fitImportedContents(&error)) {
        if (onPasteRefused) onPasteRefused(error);
        return false;
    }
    const auto layout = table.render();
    const auto top = document()->findBlockByNumber(grid.firstBlock);
    const int start = top.position(), end = gridEnd(document(), grid);
    const auto replacement = layout.lines.join(u'\n');

    // Reflow can place the later logical cell above the earlier one. Track
    // both endpoints by their visible offsets in their original cells.
    auto remapped = [&](const QTextCursor& tip) {
        if (tip.position() < start || tip.position() > end) return -1;
        if (tip.position() == start) return start;
        if (tip.position() == end) return start + int(replacement.size());
        auto pos = cellAt(grid, tip);
        const auto old = PrettyText::analyze(grid.parsed.table.rows[pos.row][pos.column], false);
        const int visible = old.visibleOffset(pos.offset);
        const auto& revised = table.rows[pos.row][pos.column];
        const auto line = PrettyText::analyze(revised, false);
        const bool atStart = sameCell(pos, a) && pos.offset == a.offset;
        pos.offset = atStart ? line.source.value(visible, int(revised.size())) : line.caretAfter(visible);
        return start + stringPosition(layout.lines, layout.source(pos));
    };
    const int newLeft = remapped(left), newRight = remapped(right);
    if (spellingHighlights_.removeIf([&](const QTextEdit::ExtraSelection& mark) {
            return mark.cursor.selectionStart() < end && mark.cursor.selectionEnd() > start;
        })) refreshExtraSelections();
    ManuscriptText::updateBlock(top, grid.parsed.layout.lines.join(u'\n'), replacement);
    if (newLeft >= 0) left.setPosition(newLeft);
    if (newRight >= 0) right.setPosition(newRight);
    return true;
}

bool ManuscriptEditor::navigateTableParagraph(bool backward, bool extend)
{
    if (showManuscriptMarkup_ || !model_->isGeneric()) return false;
    const auto cursor = textCursor();
    auto block = rows_ ? document()->lastBlock() : cursor.block();
    const int step = backward ? -1 : 1;
    auto grid = rows_ ? std::optional<Located>() : tableAt(block);
    bool crossed = bool(grid);
    std::optional<Position> origin;
    if (grid) origin = cellAt(*grid, cursor);
    else if (!rows_) block = backward ? block.previous() : block.next();
    else if (!backward) return false;

    while (block.isValid()) {
        if (!grid) grid = tableAt(block);
        if (!grid) {
            const auto mono = Monoblock::at(block);
            if (mono && mono->boundary(block)) { block = backward ? block.previous() : block.next(); continue; }
            const auto raw = ManuscriptText::blockText(block);
            const auto line = mono ? PrettyText::literalLine(raw) : PrettyText::analyze(raw, true);
            if (!line.words.trimmed().isEmpty() || line.horizontal) {
                if (crossed) moveTo(block.position() + line.caretAfter(0), extend);
                return crossed;
            }
            block = backward ? block.previous() : block.next();
            continue;
        }
        crossed = true;
        const auto& table = grid->parsed.table;
        const int cols = table.widths.size(), cells = int(table.rows.size()) * cols;
        int cell = origin ? origin->row * cols + origin->column : backward ? cells - 1 : 0;
        for (; cell >= 0 && cell < cells; cell += step) {
            const auto line = PrettyText::analyze(table.rows[cell / cols][cell % cols], false);
            int start = backward ? int(line.words.size()) : 0;
            if (origin) {
                const int v = line.visibleOffset(origin->offset);
                int thisStart = v ? int(line.words.lastIndexOf(u'\n', v - 1)) + 1 : 0;
                if (backward) start = thisStart - 1;
                else {
                    const auto end = line.words.indexOf(u'\n', v);
                    start = end < 0 ? int(line.words.size()) + 1 : int(end) + 1;
                }
                origin.reset();
            }
            while (start >= 0 && start <= line.words.size()) {
                const int begin = backward && start ? int(line.words.lastIndexOf(u'\n', start - 1)) + 1 : start;
                const auto next = line.words.indexOf(u'\n', begin);
                const int end = next < 0 ? int(line.words.size()) : int(next);
                if (!QStringView(line.words).mid(begin, end - begin).trimmed().isEmpty()) {
                    moveTo(documentPosition(document(), *grid, {cell / cols, cell % cols, line.caretAfter(begin)}), extend);
                    return true;
                }
                start = backward ? begin - 1 : end + 1;
            }
        }
        block = backward ? document()->findBlockByNumber(grid->firstBlock).previous()
                         : document()->findBlockByNumber(lastBlock(*grid)).next();
        grid.reset();
    }
    return crossed;
}

bool ManuscriptEditor::moveTableCaret(int key, Qt::KeyboardModifiers modifiers)
{
    if (showManuscriptMarkup_ || rows_ || modifiers & ~(Qt::ControlModifier | Qt::ShiftModifier)) return false;
    const bool tab = key == Qt::Key_Tab || key == Qt::Key_Backtab;
    const bool horizontal = key == Qt::Key_Left || key == Qt::Key_Right;
    const bool vertical = key == Qt::Key_Up || key == Qt::Key_Down;
    const bool edge = key == Qt::Key_Home || key == Qt::Key_End;
    if ((!tab && !horizontal && !vertical && !edge) || (!horizontal && modifiers.testFlag(Qt::ControlModifier)))
        return false;
    auto c = textCursor();
    if (vertical && c.hasSelection() && !modifiers) {
        const auto selection = ManuscriptReferences::selection(this, c);
        const auto picture = selection.reference(InlineReferences::Kind::Image, false);
        if (picture && picture->start == selection.first && picture->end == selection.last)
            c.setPosition(c.selectionStart());
    }
    auto grid = tableAt(c.block());
    if (!grid) {
        if (!vertical) return false;
        const bool up = key == Qt::Key_Up;
        const auto neighbor = up ? c.block().previous() : c.block().next();
        const auto adjacent = tableAt(neighbor);
        if (!adjacent) return false;
        blockBoundingRect(c.block());
        const auto* prose = c.block().layout();
        const auto line = prose->lineForTextPosition(c.positionInBlock());
        if (!line.isValid() || line.lineNumber() != (up ? 0 : prose->lineCount()-1)) return false;
        const auto other = screenPart(neighbor);
        const auto screen = other.row;
        const qreal x = cursorRect(c).x() - screenRowLeft(other);
        bool trailing = false;
        auto pos = screen->hit({x, up ? screen->height() : 0}, false, &trailing);
        pos.offset = screen->enter(pos.column, up, x, trailing);
        c.setPosition(documentPosition(document(), *adjacent, pos), modifiers.testFlag(Qt::ShiftModifier) ? QTextCursor::KeepAnchor : QTextCursor::MoveAnchor);
        if (modifiers || trailing || !selectPictureAt(c)) setTextCursor(c);
        tableTrailing_ = trailing;
        tableGoalX_ = x;
        ensureCursorVisible();
        return true;
    }
    const auto& table = grid->parsed.table;
    const int cols = int(table.widths.size());
    const bool backward = key == Qt::Key_Left || key == Qt::Key_Up || key == Qt::Key_Backtab ||
                          (tab && modifiers.testFlag(Qt::ShiftModifier));
    const bool extending = !tab && modifiers.testFlag(Qt::ShiftModifier);
    if (c.hasSelection() && horizontal && !extending) {
        const auto anchor = at(c.anchor());
        if (anchor.blockNumber() >= grid->firstBlock && anchor.blockNumber() <= lastBlock(*grid)) {
            const bool caretFirst = before(cellAt(*grid, c), cellAt(*grid, anchor));
            c.setPosition(backward == caretFirst ? c.position() : c.anchor());
        } else c.setPosition(backward ? c.selectionStart() : c.selectionEnd());
        setTextCursor(c);
        return true;
    }
    const auto mode = extending ? QTextCursor::KeepAnchor : QTextCursor::MoveAnchor;
    auto pos = cellAt(*grid, c);
    const auto& text = table.rows[pos.row][pos.column];
    const auto current = screenPart(c.block());
    const auto screen = current.row;
    const qreal goal = tableGoalX_ >= 0 ? tableGoalX_ : screen->caret(pos.column, pos.offset, tableTrailing_).x();
    bool trailing = false;
    auto leave = [&](bool up) {
        auto neighbor = up ? document()->findBlockByNumber(grid->firstBlock).previous()
                           : document()->findBlockByNumber(lastBlock(*grid)).next();
        while (neighbor.isValid() && !neighbor.isVisible()) neighbor = up ? neighbor.previous() : neighbor.next();
        if (!neighbor.isValid()) {
            if (!up && !extending && !vertical) setVirtualRows(1);
            return;
        }
        int destination = up ? neighbor.length() - 1 : 0;
        if (vertical) {
            const auto other = screenPart(neighbor);
            const qreal x = screenRowLeft(current) + goal;
            if (other.paragraph) {
                destination = other.row->enter(0, up, x - screenRowLeft(other), trailing);
            } else if (!other.row) {
                blockBoundingRect(neighbor);
                const auto layout = neighbor.layout();
                if (layout->lineCount())
                    destination = layout->lineAt(up ? layout->lineCount() - 1 : 0).xToCursor(x - contentOffset().x());
            }
        }
        c.setPosition(neighbor.position() + destination, mode);
        if (!vertical || extending || trailing || !selectPictureAt(c)) setTextCursor(c);
        tableTrailing_ = trailing;
        if (vertical) tableGoalX_ = goal;
    };
    if (edge) {
        trailing = key == Qt::Key_End;
        pos.offset = screen->edge(pos.column, pos.offset, trailing, tableTrailing_);
    } else if (vertical) {
        const int step = backward ? -1 : 1;
        const int offset = screen->move(pos.column, pos.offset, step, goal, tableTrailing_, trailing);
        if (offset >= 0) pos.offset = offset;
        else {
            pos.row += step;
            if (pos.row < 0 || pos.row >= table.rows.size()) { leave(backward); return true; }
            const auto dest = document()->findBlockByNumber(grid->firstBlock + grid->parsed.layout.rowStarts[pos.row]);
            const auto other = screenPart(dest).row;
            pos.offset = other->enter(pos.column, backward, goal, trailing);
        }
    } else {
        const auto visible = PrettyText::analyze(text, false);
        const int offset = visible.visibleOffset(pos.offset);
        const int dest = nextStop(visible.words, offset, backward, modifiers.testFlag(Qt::ControlModifier));
        if (tab || dest == offset) {
            const int index = pos.row * cols + pos.column + (backward ? -1 : 1);
            if (index < 0 || index >= table.rows.size() * cols) { leave(backward); return true; }
            pos.row = index / cols;
            pos.column = index % cols;
            pos.offset = backward && !tab ? int(table.rows[pos.row][pos.column].size()) : 0;
        } else {
            pos.offset = visible.source.value(dest, int(text.size()));
        }
    }
    c.setPosition(documentPosition(document(), *grid, pos), mode);
    if (!vertical || extending || trailing || !selectPictureAt(c)) setTextCursor(c);
    tableTrailing_ = trailing;
    if (vertical) tableGoalX_ = goal;
    ensureCursorVisible();
    return true;
}
