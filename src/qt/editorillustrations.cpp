#include "manuscripteditor.h"
#include "manuscripttext.h"
#include "monoblock.h"
#include "manuscriptreferences.h"
#include "manuscriptspacing.h"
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

ManuscriptEditor::ScreenPart ManuscriptEditor::illustrationPart(const QTextBlock& block) const
{
    if (!block.text().contains(u'●')) return {};
    const auto text = ManuscriptText::blockText(block);
    const int first = block.blockNumber();
    auto screen = screenRows_.value(first);
    if (!screen) {
        const auto references = InlineReferences::parse(text);
        if (std::none_of(references.begin(),references.end(),[](const auto& r) { return r.kind == InlineReferences::Kind::Image; }) || Monoblock::at(block)) return {};
        const auto width = qMax(1., viewport()->width() - 2*document()->documentMargin() - 4);
        PrettyTable::Table paragraph;
        paragraph.widths = {100};
        paragraph.rows = {{text}};
        TableView::Media media{imageCache_.get(), manuscriptFile_, true, model_->isGeneric(), {}, wrappedImageSpace()};
        if (!media.generic) {
            const auto& rec = model_->record(first);
            if (rec.valid) {
                const auto parsed = PrettyText::analyze(text, false);
                auto range = [&](int start,int end,bool bold) {
                    QTextCharFormat format;
                    if (bold) format.setFontWeight(QFont::Bold);
                    else format.setFontItalic(true);
                    const int a = parsed.visibleOffset(start), b = parsed.visibleOffset(end);
                    if (b > a) media.fields.append({a,b-a,format});
                };
                range(rec.headerStart,rec.headerEnd,false);
                range(rec.titleStart,rec.titleEnd,true);
            }
        }
        screen = std::make_shared<TableView::Row>(paragraph,0,width,paragraphFont(block),viewport(),100,
                 PrettyTable::Position{}, TableView::Draft{}, 0, media);
        screenRows_.insert(first,screen);
    }
    const int gap = model_->isGeneric() ? spacing_.genericGap : block.next().isValid() ? spacing_.crumbGap : 0;
    const qreal height = screen->height() + qRound(fontMetrics().height() * gap / 100.);
    return {screen, first, first+1, screen->steps(), 0, height, false, true};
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

bool ManuscriptEditor::moveThroughIllustration(int key, Qt::KeyboardModifiers modifiers)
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
    if (horizontal || (part.row && !part.picture)) return false;
    auto next = up ? c.block().previous() : c.block().next();
    while (next.isValid() && !next.isVisible()) next = up ? next.previous() : next.next();
    const auto other = screenPart(next);
    if (!part.picture && !other.picture) {
        // Stop at the end of a vertical traversal that came from an image.
        if (!edge && !next.isValid() && tableGoalX_ >= 0 && !extending && !up && onLastVisualRow())
            return true;
        return false;
    }
    const qreal origin = document()->documentMargin() + 2;
    bool trailing = false;
    int destination = -1;
    qreal x = tableGoalX_;
    if (part.picture) {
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
    else if (!next.isValid()) return true;
    else if (other.picture) destination = other.row->enter(0, up, x, trailing);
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
    if (vertical) tableGoalX_ = x;
    ensureCursorVisible();
    return true;
}
