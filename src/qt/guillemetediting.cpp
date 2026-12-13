#include "manuscripteditor.h"
#include "manuscriptspacing.h"
#include "manuscripttext.h"
#include "prettytext.h"
#include "monoblock.h"
#include "genericlist.h"
#include <algorithm>
#include <QScopedValueRollback>
#include <QTextLayout>

// The Crumb parser owns the collection prefix, the numbered header and genre
// fields. Adding delimiters there would change their stored identity.
int ManuscriptEditor::emphasisStart(const QTextBlock& block) const
{
    if (model().isGeneric())
        return 0;
    const auto& record = model().record(block.blockNumber());
    if (record.valid)
        return record.bodyStart;
    if (block.blockNumber() == 0 && record.hasWorkSeparator)
        return int(block.text().indexOf(QStringLiteral("//"))) + 2;
    return 0;
}

ManuscriptEditor::EmphasisState ManuscriptEditor::emphasisState(int bits) const
{
    const auto cursor = textCursor();
    if (showManuscriptMarkup_ || (!cursor.hasSelection() && inMonospacedBlock()))
        return {};
    if (!cursor.hasSelection()) {
        if (!rows_) {
            if (const auto grid = tableAt(cursor.block())) return tableEmphasisState(*grid, cursor, bits);
        }
        if (cursor.positionInBlock() < emphasisStart(cursor.block()))
            return {};
        if (typingMask_ >= 0)
            return {typingMask_ & bits, 0};
        const auto text = cursor.block().text();
        if (!PrettyText::hasPresentation(text, model().isGeneric()))
            return {};
        const auto line = PrettyText::analyze(text, model().isGeneric());
        return {line.styleAtCaret(cursor.positionInBlock()) & bits, 0};
    }
    EmphasisState result;
    for (auto b = document()->findBlock(cursor.selectionStart());
        b.isValid() && b.position() < cursor.selectionEnd(); b = b.next()) {
        if (const auto grid = tableAt(b)) {
            const auto cell = tableEmphasisState(*grid, cursor, bits);
            result.present |= cell.present;
            result.absent |= cell.absent;
            b = document()->findBlockByNumber(grid->firstBlock + grid->parsed.layout.lines.size() - 1);
            continue;
        }
        if (Monoblock::at(b)) continue;
        const auto p = PrettyText::analyze(b.text(), model().isGeneric());
        const int start = p.visibleOffset(cursor.selectionStart() - b.position()),
                  end = p.visibleOffset(cursor.selectionEnd() - b.position());
        const int editable = emphasisStart(b);
        for (int i = start; i < end; ++i) {
            // v2 deliberately keeps surrounding whitespace outside its marks.
            // The checkbox describes the selected printable glyphs.
            if (p.words[i].isSpace() || p.source[i] < editable || p.insideFootnote(p.source[i]))
                continue;
            result.present |= p.styles[i] & bits;
            result.absent |= ~p.styles[i] & bits;
            if ((result.present & result.absent) == bits) return result;
        }
    }
    return result;
}

void ManuscriptEditor::toggleGuillemets()
{
    toggleEmphasis(PrettyText::Italic);
}

void ManuscriptEditor::toggleEmphasis(int bit)
{
    auto caret = textCursor();
    if (showManuscriptMarkup_ || isReadOnly() || (!caret.hasSelection() && inMonospacedBlock()))
        return;
    if (!caret.hasSelection() && toggleTableTypingEmphasis(bit)) return;
    finishTyping();
    if (!caret.hasSelection()) {
        const auto line = PrettyText::analyze(caret.block().text(), model().isGeneric());
        const int offset = caret.positionInBlock();
        if (line.horizontal || offset < emphasisStart(caret.block())
            || (offset && line.insideFootnote(offset - 1) && line.insideFootnote(offset)))
            return;
        if (typingMask_ < 0)
            typingMask_ = line.styleAtCaret(offset);
        typingMask_ ^= bit;
        return;
    }
    const bool add = emphasisState(bit).checkState(bit) != Qt::Checked;
    const bool reverse = caret.position() < caret.anchor();
    auto left = at(caret.selectionStart()), right = at(caret.selectionEnd());
    const int firstBlock = left.blockNumber();
    auto view = document()->isUndoRedoEnabled() ? std::make_unique<EditViewUndoItem>(*this) : nullptr;
    bool changed = false;
    QScopedValueRollback<bool> guard(editing_, true);
    caret.beginEditBlock();
    for (auto b = right.block(); b.isValid() && b.blockNumber() >= firstBlock; b = b.previous()) {
        if (const auto grid = tableAt(b)) {
            b = document()->findBlockByNumber(grid->firstBlock);
            changed |= applyTableEmphasis(*grid, bit, add, left, right);
            continue;
        }
        if (Monoblock::at(b)) continue;
        const auto original = ManuscriptText::blockText(b);
        const auto parsed = PrettyText::analyze(original, model().isGeneric());
        const bool first = b == left.block(), last = b == right.block();
        const int start = first ? parsed.visibleOffset(left.positionInBlock()) : 0;
        const int end = last ? parsed.visibleOffset(right.positionInBlock()) : int(parsed.words.size());
        if (end > start) {
            auto styles = parsed.styles;
            const int editable = emphasisStart(b);
            for (int i = start; i < end; ++i) {
                if (parsed.source[i] >= editable && !parsed.insideFootnote(parsed.source[i]))
                    styles[i] = add ? (styles[i] | bit) : (styles[i] & ~bit);
            }
            const auto line = parsed.restyled(original, styles);
            if (original == line) continue;
            changed = true;
            ManuscriptText::updateBlock(b, original, line);
            const auto updated = PrettyText::analyze(line, model().isGeneric());
            if (first) left.setPosition(b.position() + updated.source.value(start, int(line.size())));
            if (last) right.setPosition(b.position() + updated.caretAfter(end));
        }
    }
    caret.setPosition(reverse ? right.position() : left.position());
    caret.setPosition(reverse ? left.position() : right.position(), QTextCursor::KeepAnchor);
    if (view && changed) {
        view->saveSelection(caret);
        document()->appendUndoItem(view.release());
    }
    caret.endEditBlock();
    setTextCursor(caret);
}

bool ManuscriptEditor::insertWithEmphasis(QTextCursor& c, const QString& text)
{
    if (typingMask_ < 0 || c.hasSelection() || text.isEmpty() || text.contains(u'\n'))
        return false;
    const auto block = c.block();
    const int offset = c.positionInBlock();
    const auto original = ManuscriptText::blockText(block);
    const auto parsed = PrettyText::analyze(original, model().isGeneric());
    if (parsed.styleAtCaret(offset) == typingMask_ || offset < emphasisStart(block))
        return false;
    const int target = parsed.visibleOffset(offset) + int(text.size());
    const auto replacement = parsed.replace(original, offset, offset, text, typingMask_);
    ManuscriptText::updateBlock(block, original, replacement);
    const auto revised = PrettyText::analyze(replacement, model().isGeneric());
    c.setPosition(block.position() + revised.source.value(target - 1, int(replacement.size()) - 1) + 1);
    return true;
}

void ManuscriptEditor::clearProposal()
{
    proposalBlock_ = {};
    tableProposalAt_ = {};
    proposalInsertedBlock_ = false;
    proposal_.clear();
    priorList_ = {};
    viewport()->update();
}

void ManuscriptEditor::setProposal(const QTextBlock& block, const QString& value)
{
    proposalBlock_ = block;
    proposal_ = value;
    viewport()->update();
}

void ManuscriptEditor::surroundNewTitle(QTextBlock block)
{
    const auto next = block.next();
    if (spacing_.titles.enabled[TitleSpacing::BlankAfter] &&
        (!next.isValid() || !ManuscriptSpacing::blankBlock(next))) {
        QTextCursor after(block);
        after.movePosition(QTextCursor::EndOfBlock);
        after.insertBlock();
    }
    const auto previous = block.previous();
    if (spacing_.titles.enabled[TitleSpacing::BlankBefore] &&
        (!previous.isValid() || !ManuscriptSpacing::blankBlock(previous))) {
        QTextCursor before(block);
        before.insertBlock();
    }
}

void ManuscriptEditor::applyHeading(int style)
{
    if (showManuscriptMarkup_ || isReadOnly() || !model().isGeneric() || style < -1 || style > 5
        || inMonospacedBlock() || tableAtCaret() || (rows_ ? !style : onRule()))
        return;
    finishTyping();
    const int virtualLines = rows_;
    auto caret = textCursor();
    const auto text = virtualLines ? QString() : caret.block().text();
    const int prior = PrettyText::heading(text);
    if (prior == style) {
        if (!style)
            clearProposal();
        return;
    }
    auto view = document()->isUndoRedoEnabled() ? std::make_unique<EditViewUndoItem>(*this) : nullptr;
    clearVirtual();
    clearProposal();
    QScopedValueRollback<bool> guard(editing_, true);
    QTextCursor edit(caret.block());
    edit.beginEditBlock();
    if (virtualLines) {
        edit.movePosition(QTextCursor::End);
        ManuscriptText::insert(edit, QString(virtualLines, u'\n'));
        caret = edit;
    }
    const auto block = edit.block();
    auto prefix = PrettyText::prefix(style);
    const int oldPrefix = PrettyText::prefixSize(prior);
    int consumed = oldPrefix;
    QString suggestion;
    if (style && smartLists_ && numberHeadings_) {
        const auto typed = GenericList::decimalLabel(QStringView(text).mid(oldPrefix));
        const auto next = GenericList::headingNumber(block, style);
        if (text.size() == oldPrefix + PrettyText::suffix(prior).size()) {
            suggestion = next;
        } else if (typed.isEmpty()) {
            prefix += next;
        } else if (prior && qMax(1, prior) != qMax(1, style) && !next.isEmpty()) {
            // Moving an already numbered heading into a new sibling sequence.
            // A newly styled line with an explicit number keeps the author's value.
            consumed += int(typed.size()) + 1;
            if (text.mid(consumed, 1) == u" ") ++consumed;
            prefix += next;
        }
    }
    const bool selected = caret.hasSelection();
    auto membership = GenericList::beforeEdit(edit, {}, smartLists_ && numberHeadings_, style ? style : prior);
    if (PrettyText::suffix(prior) != PrettyText::suffix(style)) {
        auto trailer = QTextCursor(block);
        trailer.movePosition(QTextCursor::EndOfBlock);
        trailer.setPosition(trailer.position() - int(PrettyText::suffix(prior).size()), QTextCursor::KeepAnchor);
        caret.setKeepPositionOnInsert(true);
        trailer.insertText(PrettyText::suffix(style));
        caret.setKeepPositionOnInsert(false);
    }
    edit.setPosition(block.position());
    edit.setPosition(block.position() + consumed, QTextCursor::KeepAnchor);
    ManuscriptText::insert(edit, prefix);
    if (!prior && style) {
        // Adding a block at end of the title must leave the caret there,
        // even when the title has no wording beyond its prefix.
        caret.setKeepPositionOnInsert(true);
        surroundNewTitle(edit.block());
        caret.setKeepPositionOnInsert(false);
        if (!selected)
            caret.clearSelection();
        membership.edited = caret.block();
    }
    if (suggestion.isEmpty()) {
        GenericList::recalculate(document(), membership, numberHeadings_);
    } else {
        setProposal(caret.block(), suggestion);
        priorList_ = membership;
    }
    if (view) {
        view->saveSelection(caret);
        document()->appendUndoItem(view.release());
    }
    edit.endEditBlock();
    setTextCursor(caret);
}

bool ManuscriptEditor::onRule() const
{
    const auto block = textCursor().block();
    return model().paragraphRole(block.blockNumber()) == ParagraphRole::HorizontalRule;
}

void ManuscriptEditor::changeRule(bool insert, PrettyText::DividerStyle style)
{
    if (showManuscriptMarkup_ || isReadOnly() || !model().isGeneric()
        || inMonospacedBlock() || tableAtCaret() || (insert && titleSpacingSide(textCursor().block()) >= 0))
        return;
    finishTyping();
    clearProposal();
    auto c = textCursor();
    c.clearSelection();
    const auto block = c.block();
    const auto text = block.text();
    const bool rule = PrettyText::isRule(text);
    if (!insert && !rule)
        return;
    QScopedValueRollback<bool> guard(editing_, true);
    c.beginEditBlock();
    if (!insert) {
        c.movePosition(QTextCursor::StartOfBlock);
        if (block.next().isValid())
            c.movePosition(QTextCursor::NextBlock, QTextCursor::KeepAnchor);
        else {
            c.movePosition(QTextCursor::EndOfBlock);
            c.setPosition(qMax(0, block.position() - 1), QTextCursor::KeepAnchor);
        }
        c.removeSelectedText();
    } else if (std::all_of(text.cbegin(), text.cend(), [](QChar ch) { return ch == u' ' || ch == u'\t'; })) {
        c.movePosition(QTextCursor::StartOfBlock);
        c.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
        c.insertText(PrettyText::rule(style));
    } else {
        blockBoundingRect(block);
        const auto part = screenPart(block);
        bool trailing = false;
        const bool after = rule || (part.paragraph
            ? part.row->move(0, c.positionInBlock(), 1, 0, tableTrailing_, trailing) < 0
            : !block.layout()->lineCount() || block.layout()->lineForTextPosition(c.positionInBlock()).lineNumber()
                == block.layout()->lineCount() - 1);
        c.movePosition(after ? QTextCursor::EndOfBlock : QTextCursor::StartOfBlock);
        if (after) {
            c.insertBlock();
            c.insertText(PrettyText::rule(style));
        } else {
            c.insertText(PrettyText::rule(style));
            c.insertBlock();
            c.movePosition(QTextCursor::PreviousBlock);
        }
    }
    c.endEditBlock();
    if (insert)
        c.movePosition(QTextCursor::StartOfBlock);
    setTextCursor(c);
}

void ManuscriptEditor::setDividerStyle(PrettyText::DividerStyle style)
{
    if (showManuscriptMarkup_ || isReadOnly() || !onRule()) return;
    auto c = textCursor();
    c.clearSelection();
    const auto block = c.block();
    if (block.text() == PrettyText::rule(style)) return;
    c.beginEditBlock();
    ManuscriptText::updateBlock(block, block.text(), PrettyText::rule(style));
    c.endEditBlock();
    setTextCursor(QTextCursor(block));
}

QString ManuscriptEditor::selectionText(const QTextCursor &cursor) const
{
    if (showManuscriptMarkup_) return ManuscriptText::selectedText(cursor);
    QString plain;
    clipboardFragment(cursor, &plain);
    return plain;
}
