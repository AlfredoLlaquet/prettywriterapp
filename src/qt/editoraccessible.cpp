#include "manuscripteditor.h"
#include "manuscripttext.h"
#include "monoblock.h"

#include <QAccessibleWidget>
#include <QScrollBar>
#include <algorithm>

namespace {
// Qt's default plain-text interface reads the storage blocks. A reader needs
// the words that the writer can select, including a cell split across several
// blocks. Keep a map for one revision, only when an accessibility client asks.
class AccessibleManuscript final : public QAccessibleWidget, public QAccessibleTextInterface,
                                   public QAccessibleEditableTextInterface {
public:
    explicit AccessibleManuscript(ManuscriptEditor* editor)
        : QAccessibleWidget(editor, QAccessible::EditableText), editor_(editor) {}

    void* interface_cast(QAccessible::InterfaceType type) override
    {
        if (type == QAccessible::TextInterface) return static_cast<QAccessibleTextInterface*>(this);
        if (type == QAccessible::EditableTextInterface) return static_cast<QAccessibleEditableTextInterface*>(this);
        return QAccessibleWidget::interface_cast(type);
    }

    QAccessible::State state() const override
    {
        auto result = QAccessibleWidget::state();
        result.multiLine = result.selectableText = true;
        result.readOnly = editor_->isReadOnly();
        result.editable = !result.readOnly;
        return result;
    }

    QString text(QAccessible::Text role) const override
    {
        if (role != QAccessible::Value) return QAccessibleWidget::text(role);
        refresh();
        return words_;
    }

    QString text(int start, int end) const override
    {
        refresh();
        if (start < 0 || start > words_.size() || (end >= 0 && end < start)) return {};
        return words_.mid(start, end < 0 ? -1 : end - start);
    }

    int characterCount() const override { refresh(); return int(words_.size()); }
    int cursorPosition() const override { return visible(editor_->textCursor().position()); }
    void setCursorPosition(int offset) override { editor_->jumpTo(source(offset), false); }
    int selectionCount() const override { return editor_->textCursor().hasSelection() ? 1 : 0; }
    void selection(int index, int* start, int* end) const override
    {
        *start = *end = -1;
        if (index != 0 || !selectionCount()) return;
        const auto cursor = editor_->textCursor();
        *start = visible(cursor.anchor());
        *end = visible(cursor.position());
        if (*start > *end) std::swap(*start, *end);
    }

    void addSelection(int start, int end) override { setSelection(0, start, end); }
    void setSelection(int index, int start, int end) override
    {
        if (index == 0) editor_->selectRange(source(start, start < end), source(end, start > end), false);
    }
    void removeSelection(int index) override { if (index == 0) editor_->clearEditorSelection(); }
    void deleteText(int start, int end) override { replaceText(start, end, {}); }
    void insertText(int offset, const QString& value) override { replaceText(offset, offset, value); }
    void replaceText(int start, int end, const QString& value) override
    {
        if (editor_->isReadOnly() || start < 0 || start > end || end > characterCount()) return;
        const auto first = source(start, start != end);
        const auto last = source(end);
        const auto result = editor_->replaceRangeLiteral(first, last, value);
        editor_->jumpTo(result, false);
    }

    QRect characterRect(int offset) const override
    {
        if (offset < 0 || offset > characterCount()) return {};
        auto cursor = cursorAt(source(offset, true));
        auto box = editor_->characterRect(cursor);
        const bool measured = box.isValid();
        if (!measured) box = editor_->cursorRect(cursor);
        if (!measured && offset < words_.size()) {
            const int next = source(offset + 1);
            if (words_[offset] == QChar::ObjectReplacementCharacter) {
                cursor.setPosition(next, QTextCursor::KeepAnchor);
                box = editor_->cursorRect(cursor);
            } else {
                const auto after = editor_->cursorRect(cursorAt(next));
                if (box.top() == after.top()) box = box.united(after);
            }
        }
        box.moveTopLeft(editor_->viewport()->mapToGlobal(box.topLeft()));
        return box;
    }

    int offsetAtPoint(const QPoint& point) const override
    {
        const auto local = editor_->viewport()->mapFromGlobal(point);
        if (!editor_->viewport()->rect().contains(local)) return -1;
        const int hit = editor_->characterUnderPointer(local);
        if (hit < 0) return visible(editor_->cursorForPosition(local).position());
        const int offset = visible(hit);
        // Qt can report the first letter of a ligature for its entire
        // width. Test the separate caret intervals within that glyph.
        if (!characterRect(offset).contains(point)) {
            const int caret = visible(editor_->cursorForPosition(local).position());
            for (int i : {caret, caret - 1})
                if (i > offset && i < words_.size() && characterRect(i).contains(point)) return i;
        }
        return offset;
    }

    void scrollToSubstring(int start, int end) override
    {
        if (start < 0 || start > end || end > characterCount()) return;
        const auto cursor = cursorAt(source(start, true));
        if (editor_->viewport()->rect().intersects(editor_->cursorRect(cursor))) return;
        auto* bar = editor_->verticalScrollBar();
        bar->setValue(cursor.block().firstLineNumber());
        const auto box = editor_->cursorRect(cursor);
        if (box.bottom() >= editor_->viewport()->height())
            bar->setValue(bar->value() + box.top() / qMax(1, box.height()));
    }

    QString attributes(int offset, int* start, int* end) const override
    {
        *start = *end = -1;
        if (offset < 0 || offset >= characterCount()) return {};
        *start = offset;
        *end = offset + 1;
        const auto cursor = cursorAt(source(offset, true));
        auto font = editor_->font();
        for (const auto& range : cursor.block().layout()->formats())
            if (cursor.positionInBlock() >= range.start && cursor.positionInBlock() < range.start + range.length)
                font = range.format.font().resolve(font);
        return QStringLiteral("font-family:%1;font-weight:%2;font-style:%3;")
            .arg(font.family(), font.bold() ? "bold" : "normal", font.italic() ? "italic" : "normal");
    }

private:
    struct Part {
        int start, block;
        PrettyTable::Position cell;
        std::optional<PrettyText::Line> projection;
    };
    ManuscriptEditor* editor_;
    mutable int revision_ = -1;
    mutable bool raw_ = false;
    mutable QString words_;
    mutable QList<Part> parts_;
    mutable QVector<int> firstPart_;

    QTextCursor cursorAt(int position) const
    {
        QTextCursor cursor(editor_->document());
        cursor.setPosition(position);
        return cursor;
    }

    void refresh() const
    {
        const auto* doc = editor_->document();
        if (revision_ == doc->revision() && raw_ == editor_->showManuscriptMarkup()) return;
        revision_ = doc->revision();
        raw_ = editor_->showManuscriptMarkup();
        parts_.clear();
        firstPart_.clear();
        words_.clear();
        if (raw_) { words_ = editor_->manuscriptText(); return; }
        firstPart_.resize(doc->blockCount());
        const auto append = [&](const QTextBlock& block, PrettyTable::Position cell, const QString& source) {
            if (!parts_.isEmpty()) words_ += cell.column > 0 ? u'\t' : u'\n';
            Part part{int(words_.size()), block.blockNumber(), cell, {}};
            if (cell.valid()) part.projection = PrettyText::analyze(source, false);
            else part.projection = ManuscriptText::writingProjection(block, source);
            if (part.projection) {
                words_ += part.projection->words;
                for (const auto& ref : part.projection->references)
                    if (ref.image) words_[part.start + ref.first] = QChar::ObjectReplacementCharacter;
            } else words_ += source;
            parts_.append(std::move(part));
        };
        for (auto block = doc->begin(); block.isValid(); block = block.next()) {
            const int first = int(parts_.size());
            firstPart_[block.blockNumber()] = first;
            if (!block.isVisible()) continue;
            if (const auto grid = editor_->tableAt(block)) {
                const auto& rows = grid->parsed.table.rows;
                for (int row = 0; row < rows.size(); ++row)
                    for (int column = 0; column < rows[row].size(); ++column)
                        append(block, {row, column, 0}, rows[row][column]);
                const int end = grid->firstBlock + int(grid->parsed.layout.lines.size());
                while (block.blockNumber() + 1 < end) {
                    block = block.next();
                    firstPart_[block.blockNumber()] = first;
                }
            } else append(block, {}, ManuscriptText::blockText(block));
        }
    }

    int visible(int position) const
    {
        refresh();
        if (raw_) return position;
        const auto cursor = cursorAt(position);
        int index = firstPart_.value(cursor.blockNumber(), -1);
        if (index < 0 || index >= parts_.size()) return int(words_.size());
        int offset = cursor.positionInBlock();
        if (!cursor.block().isVisible()) return parts_[index].start;
        if (parts_[index].cell.valid()) {
            const auto grid = editor_->tableAt(cursor.block());
            const auto cell = grid->parsed.layout.position(cursor.blockNumber() - grid->firstBlock, offset);
            index += cell.row * int(grid->parsed.table.widths.size()) + cell.column;
            offset = cell.offset;
        }
        const auto& part = parts_.at(index);
        return part.start + (part.projection ? part.projection->visibleOffset(offset) : offset);
    }

    int source(int offset, bool atCharacter = false) const
    {
        refresh();
        offset = qBound(0, offset, int(words_.size()));
        if (raw_ || parts_.isEmpty()) return offset;
        const auto after = std::upper_bound(parts_.cbegin(), parts_.cend(), offset,
            [](int value, const Part& part) { return value < part.start; });
        const auto& part = *std::prev(after);
        int column = offset - part.start;
        if (part.projection) {
            const auto& line = *part.projection;
            column = atCharacter && column < line.source.size() ? line.source.at(column) : line.caretAfter(column);
        }
        auto block = editor_->document()->findBlockByNumber(part.block);
        if (part.cell.valid()) {
            auto cell = part.cell;
            cell.offset = column;
            const auto target = editor_->tableAt(block)->parsed.layout.source(cell);
            block = editor_->document()->findBlockByNumber(part.block + target.line);
            column = target.offset;
        }
        return block.position() + column;
    }
};
}

void installManuscriptAccessibility()
{
    static const auto installed = [] {
        QAccessible::installFactory([](const QString&, QObject* object) -> QAccessibleInterface* {
            auto* editor = dynamic_cast<ManuscriptEditor*>(object);
            return editor ? new AccessibleManuscript(editor) : nullptr;
        });
        return true;
    }();
    Q_UNUSED(installed);
}
