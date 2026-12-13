#include "manuscripteditor.h"
#include "manuscripttext.h"
#include "monoblock.h"
#include "manuscriptreferences.h"
#include "manuscriptspacing.h"
#include "editorcolors.h"
#include <QScopedValueRollback>
#include <algorithm>

void ManuscriptEditor::setManuscriptFile(const QString& path)
{
    if (path == manuscriptFile_) return;
    manuscriptFile_ = path;
    screenRows_.clear();
    document()->markContentsDirty(0, document()->characterCount());
    viewport()->update();
}

ManuscriptEditor::ScreenPart ManuscriptEditor::paragraphPart(const QTextBlock& block) const
{
    // Blank rows retain the native spacing metrics. Fixed-width blocks
    // use their literal text, including every escape and formatting sign.
    if (ManuscriptSpacing::blankBlock(block) || Monoblock::at(block)) return {};
    const int first = block.blockNumber();
    auto screen = screenRows_.value(first);
    if (!screen) {
        const auto text = ManuscriptText::blockText(block);
        bool illustrated = false;
        if (text.contains(u'●')) {
            for (const auto& reference : InlineReferences::parse(text))
                if (reference.kind == InlineReferences::Kind::Image) { illustrated = true; break; }
        }
        const auto width = qMax(1., viewport()->width() - 2*document()->documentMargin() - (illustrated ? 4 : 1));
        PrettyTable::Table paragraph;
        paragraph.widths = {100};
        paragraph.rows = {{text}};
        TableView::Media media{imageCache_.get(), manuscriptFile_, true, model_->isGeneric(), {},
                               wrappedImageSpace(), tabStopDistance()};
        if (!media.generic) {
            const auto& record = model_->record(first);
            if (record.valid) {
                QTextCharFormat header, title;
                header.setFontItalic(true);
                title.setFontWeight(QFont::Bold);
                media.fields.append({record.headerStart, record.headerEnd - record.headerStart, header});
                media.fields.append({record.titleStart, record.titleEnd - record.titleStart, title});
            }
            for (const auto& warning : record.warnings) {
                QTextCharFormat mark;
                mark.setFontWeight(QFont::Bold);
                mark.setForeground(EditorColors::warning(palette().base().color()));
                media.fields.append({warning.start, warning.end - warning.start, mark});
            }
        }
        screen = std::make_shared<TableView::Row>(paragraph, 0, width, paragraphFont(block), viewport(), 100,
            PrettyTable::Position{}, draftRowStart_ == first ? draft_ : TableView::Draft{}, 0, media);
        screenRows_.insert(first, screen);
    }
    const int gap = model_->isGeneric() ? spacing_.genericGap : block.next().isValid() ? spacing_.crumbGap : 0;
    const qreal height = screen->height() + qRound(fontMetrics().height() * gap / 100.);
    return {screen, first, first+1, screen->steps(), 0, height, false, true};
}

const QTextLayout* ManuscriptEditor::writingLayout(const QTextBlock& block) const
{
    if (!block.isValid()) return nullptr;
    blockBoundingRect(block);
    const auto part = screenPart(block);
    return part.row ? part.row->paragraphLayout() : block.layout();
}

// Visual movements follow the same lines as the mouse. Keep a single
// horizontal goal across different type sizes and around floating images.
std::optional<int> ManuscriptEditor::writingRowPosition(const QTextCursor& cursor, int distance) const
{
    auto block = cursor.block();
    const qreal goal = cursorRect(cursor).left();
    int offset = cursor.positionInBlock();
    const int step = distance < 0 ? -1 : 1;
    bool entering = false, trailing = false;
    while (distance) {
        const auto part = screenPart(block);
        int target = -1;
        if (part.row) {
            const qreal x = goal - screenRowLeft(part);
            int column = 0;
            PrettyTable::Position cell;
            const auto grid = part.paragraph ? std::nullopt : tableAt(block);
            if (grid) {
                cell = entering ? part.row->hit({x, step < 0 ? part.row->height() : 0})
                                : grid->parsed.layout.position(block.blockNumber() - grid->firstBlock, offset);
                if (!cell.valid()) return {};
                column = cell.column;
                offset = cell.offset;
            }
            if (entering) target = part.row->enter(column, step < 0, x, trailing);
            else target = part.row->move(column, offset, step, x, trailing, trailing);
            if (grid) {
                if (target >= 0) {
                    cell.offset = target;
                    const auto point = grid->parsed.layout.source(cell);
                    block = document()->findBlockByNumber(grid->firstBlock + point.line);
                    target = point.offset;
                } else {
                    block = document()->findBlockByNumber(step < 0 ? part.first : part.end - 1);
                }
            }
        } else {
            const auto* layout = writingLayout(block);
            if (!layout || !layout->lineCount()) return {};
            const int row = entering ? (step < 0 ? layout->lineCount() - 1 : 0)
                                     : layout->lineForTextPosition(offset).lineNumber() + step;
            if (row >= 0 && row < layout->lineCount()) {
                const auto line = layout->lineAt(row);
                target = line.xToCursor(goal - contentOffset().x());
                if (row + 1 < layout->lineCount() && target == line.textStart() + line.textLength())
                    target = layout->previousCursorPosition(target);
            }
        }
        if (target >= 0) {
            offset = target;
            entering = false;
            distance -= step;
        } else {
            do {
                block = ManuscriptText::adjacentVisibleBlock(block, step < 0);
            } while (block.isValid() && screenPart(block).rail);
            if (!block.isValid() || (block == document()->lastBlock() && block.length() == 1)) return {};
            entering = true;
        }
    }
    return block.position() + offset;
}

bool ManuscriptEditor::selectPictureAt(const QTextCursor& cursor, bool after)
{
    if (showManuscriptMarkup_ || rows_) return false;
    const auto target = ManuscriptReferences::selection(this, cursor);
    if (!target.valid()) return false;
    for (const auto& image : InlineReferences::parse(target.text)) {
        if (image.kind != InlineReferences::Kind::Image ||
            (after ? image.end : image.start) != target.first) continue;
        if (target.cell.valid()) {
            // Both ends can be in different physical lines of a wrapped cell.
            const auto grid = tableAt(target.block);
            const auto point = [&](int offset) {
                auto pos = target.cell;
                pos.offset += offset - target.first;
                const auto source = grid->parsed.layout.source(pos);
                return document()->findBlockByNumber(grid->firstBlock + source.line).position() + source.offset;
            };
            selectRange(point(image.start), point(image.end), false);
        } else {
            selectRange(target.block.position() + image.start, target.block.position() + image.end, false);
        }
        return true;
    }
    return false;
}

bool ManuscriptEditor::writeBesidePicture(const QString& input, Input kind)
{
    const auto cursor = textCursor();
    if (showManuscriptMarkup_ || !cursor.hasSelection() || rows_ || isReadOnly()) return false;
    const auto target = ManuscriptReferences::selection(this, cursor);
    const auto image = target.reference(InlineReferences::Kind::Image, false);
    if (!image || image->start != target.first || image->end != target.last) return false;
    const bool remove = kind == Input::Erase;
    const bool standalone = model_->isGeneric() && image->start == 0 && image->end == target.text.size();
    if (!remove && !standalone) {
        // Continue ordinary editing immediately after an inline picture.
        setTextCursor(at(cursor.selectionEnd()));
        return false;
    }
    if (!remove && input.isEmpty()) return true;
    const bool enter = kind == Input::Typed && input == u"\n";
    const auto text = ManuscriptSpacing::lineEndings(input);
    QString source;
    if (!remove) {
        source = u'\n';
        if (!enter) {
            if (kind == Input::RichPaste) source += target.cell.valid() ? cellFragment(text) : text;
            else source += PrettyText::escapeLiteral(text);
        }
    }
    const QString removed = remove ? removedSelection(cursor) : QString();
    if (target.cell.valid()) {
        QString error;
        if (!ManuscriptReferences::replace(this, target, remove ? target.first : target.last,
                                           target.last, source, &error)) {
            if (!error.isEmpty() && onPasteRefused) onPasteRefused(error);
            return true;
        }
        if (kind == Input::Typed && !enter) editRun_ = EditRun::PictureCellTyping;
        if (enter) {
            freshCell_ = textCursor();
            screenRows_.clear();
        }
    } else if (kind == Input::Typed && !enter) {
        // Undo returns to the selected picture. Qt knows the end of the
        // entire typing run on Redo, including keys that have yet to arrive.
        finishTyping();
        clearAlignment();
        QScopedValueRollback<bool> guard(editing_, true);
        auto write = at(cursor.selectionEnd());
        write.beginEditBlock();
        if (document()->isUndoRedoEnabled()) {
            auto* view = new EditViewUndoItem(*this);
            view->useTypingCaret = true;
            document()->appendUndoItem(view);
        }
        write.insertBlock();
        replaceAt(write, text, kind);
        write.endEditBlock();
        setTextCursor(write);
        editRun_ = EditRun::Typing;
    } else {
        const int start = remove ? cursor.selectionStart() : cursor.selectionEnd();
        replaceTableSource(start, cursor.selectionEnd(), source, int(source.size()));
        if (enter) freshParagraph_ = textCursor().block();
    }
    if (remove) copyRemovedText(removed);
    if (kind == Input::Typed && onTypedText) onTypedText();
    viewport()->update();
    return true;
}

bool ManuscriptEditor::moveThroughParagraph(int key, Qt::KeyboardModifiers modifiers)
{
    if (rows_ || modifiers & ~Qt::ShiftModifier) return false;
    const bool extending = modifiers.testFlag(Qt::ShiftModifier);
    const bool vertical = key == Qt::Key_Up || key == Qt::Key_Down;
    const bool edge = key == Qt::Key_Home || key == Qt::Key_End;
    const bool horizontal = key == Qt::Key_Left || key == Qt::Key_Right;
    if (!vertical && !edge && !horizontal) return false;
    auto c = textCursor();
    if (horizontal && (!c.hasSelection() || extending)) return false;
    const auto part = screenPart(c.block());
    const bool up = key == Qt::Key_Up;
    const auto mode = extending ? QTextCursor::KeepAnchor : QTextCursor::MoveAnchor;
    if (part.row && !extending && c.hasSelection()) {
        const auto target = ManuscriptReferences::selection(this, c);
        const auto image = target.reference(InlineReferences::Kind::Image, false);
        if (image && image->start == target.first && image->end == target.last) {
            if (horizontal) {
                setTextCursor(at(key == Qt::Key_Left ? c.selectionStart() : c.selectionEnd()));
                return true;
            }
            c.setPosition(c.selectionStart());
        }
    }
    if (horizontal || (part.row && !part.paragraph)) return false;
    auto next = up ? c.block().previous() : c.block().next();
    while (next.isValid() && !next.isVisible()) next = up ? next.previous() : next.next();
    const auto other = screenPart(next);
    if (!part.paragraph && !other.paragraph) {
        // Stop at the end of a vertical traversal that came from an image.
        if (!edge && !next.isValid() && fromIllustration_ && !extending && !up && onLastVisualRow())
            return true;
        return false;
    }
    const bool illustrated = part.paragraph && !part.row->paragraphLayout();
    const qreal origin = screenRowLeft(part.row ? part : other);
    bool trailing = false;
    int destination = -1;
    qreal x = tableGoalX_;
    if (part.paragraph) {
        const int offset = c.positionInBlock();
        if (x < 0) x = part.row->caret(0, offset, tableTrailing_).left();
        if (edge) {
            trailing = key == Qt::Key_End;
            destination = part.row->edge(0, offset, trailing, tableTrailing_);
        } else destination = part.row->move(0, offset, up ? -1 : 1, x, tableTrailing_, trailing);
    } else {
        if (edge) return false;
        blockBoundingRect(c.block());
        const auto layout = c.block().layout();
        const auto line = layout->lineForTextPosition(c.positionInBlock());
        if (!line.isValid() || line.lineNumber() != (up ? 0 : layout->lineCount() - 1)) return false;
        if (x < 0) x = cursorRect(c).left() - origin;
    }
    if (destination >= 0) next = c.block();
    else if (!next.isValid()) {
        // At the manuscript boundary a picture stays selected. A second
        // Down after leaving a picture also stays on the last line of text.
        if (illustrated || (fromIllustration_ && !up && !extending)) return true;
        if (!up && !extending && !c.hasSelection() && c.block() == visibleEnd().block()) setVirtualRows(1);
        else if (part.paragraph) {
            const int offset = up ? 0 : c.block().length() - 1;
            c.setPosition(c.block().position() + offset, mode);
            setTextCursor(c);
        }
        return true;
    }
    else if (other.paragraph) destination = other.row->enter(0, up, x + origin - screenRowLeft(other), trailing);
    else if (other.row) {
        const auto grid = tableAt(next);
        auto cell = other.row->hit({x, up ? other.row->height() : 0});
        cell.offset = other.row->enter(cell.column, up, x, trailing);
        const auto source = grid->parsed.layout.source(cell);
        next = document()->findBlockByNumber(grid->firstBlock + source.line);
        destination = source.offset;
    } else {
        blockBoundingRect(next);
        const auto layout = next.layout();
        if (!layout->lineCount()) return true;
        const auto line = layout->lineAt(up ? layout->lineCount() - 1 : 0);
        destination = line.xToCursor(origin + x - contentOffset().x());
    }
    const int position = next.position() + destination;
    if (extending || edge || trailing || !selectPictureAt(at(position))) {
        c.setPosition(position, mode);
        setTextCursor(c);
        tableTrailing_ = trailing;
    }
    if (vertical) {
        tableGoalX_ = x;
        fromIllustration_ = illustrated;
    }
    ensureCursorVisible();
    return true;
}
