#include "manuscriptreferences.h"
#include "manuscripteditor.h"
#include "manuscripttext.h"
#include "monoblock.h"
#include "prettytext.h"
#include "referenceformats.h"
#include <QRegularExpression>
#include <QTextCursor>

using namespace InlineReferences;

namespace ManuscriptReferences {
std::optional<Reference> Selection::reference(Kind kind, bool includeEnd) const
{
    std::optional<Reference> preceding;
    for (const auto& ref : parse(text)) {
        if (ref.kind != kind || first < ref.start || last > ref.end) continue;
        if (first < ref.end) return ref;
        if (includeEnd) preceding = ref;
    }
    return preceding;
}

Selection selection(ManuscriptEditor* editor, const QTextCursor& cursor)
{
    auto doc = editor->document();
    const auto left = doc->findBlock(cursor.selectionStart());
    const auto right = doc->findBlock(cursor.selectionEnd());
    if (!left.isValid() || Monoblock::at(left)) return {};
    if (const auto grid = editor->tableAt(left)) {
        const auto& layout = grid->parsed.layout;
        const auto a = layout.position(left.blockNumber() - grid->firstBlock, cursor.selectionStart() - left.position());
        if (right.blockNumber() >= grid->firstBlock + layout.lines.size()) return {};
        const auto b = layout.position(right.blockNumber() - grid->firstBlock, cursor.selectionEnd() - right.position());
        if (!a.valid() || a.row != b.row || a.column != b.column) return {};
        const auto& cell = grid->parsed.table.rows[a.row][a.column];
        const int start = a.offset ? int(cell.lastIndexOf(u'\n', a.offset - 1)) + 1 : 0;
        int end = int(cell.indexOf(u'\n', a.offset));
        if (end < 0) end = int(cell.size());
        if (b.offset > end) return {};
        return {cell.mid(start, end-start), left, a, a.offset-start, b.offset-start};
    }
    if (left != right || PrettyText::isRule(left.text())) return {};
    return {ManuscriptText::blockText(left), left, {}, cursor.selectionStart() - left.position(), cursor.selectionEnd() - left.position()};
}

bool replace(ManuscriptEditor* editor, const Selection& at, int first, int last, const QString& source,
             QString* error, int caretInSource)
{
    if (!at.valid() || editor->isReadOnly() || editor->showManuscriptMarkup()) return false;
    editor->finishTyping();
    if (at.cell.valid()) {
        const auto grid = editor->tableAt(at.block);
        if (!grid) return false;
        auto table = grid->parsed.table;
        auto pos = at.cell;
        const int paragraph = pos.offset - at.first;
        QString replacement = table.rows[pos.row][pos.column];
        replacement.replace(paragraph + first, last - first, source);
        if (!table.setCell(pos.row, pos.column, replacement, error)) return false;
        const auto doc = editor->document();
        const auto end = doc->findBlockByNumber(grid->firstBlock + grid->parsed.layout.lines.size() - 1);
        pos.offset = paragraph + first + (caretInSource < 0 ? int(source.size()) : caretInSource);
        editor->writeTable(doc->findBlockByNumber(grid->firstBlock).position(), end.position() + end.length() - 1, table, pos);
    } else {
        QTextCursor write(at.block);
        write.setPosition(at.block.position() + first);
        write.setPosition(at.block.position() + last, QTextCursor::KeepAnchor);
        write.beginEditBlock();
        ManuscriptText::insert(write, source);
        write.endEditBlock();
        if (caretInSource >= 0) write.setPosition(at.block.position() + first + caretInSource);
        editor->setTextCursor(write);
    }
    editor->setFocus();
    return true;
}

QString addressAt(ManuscriptEditor* editor, int position, bool includeEnd)
{
    if (position < 0 || position >= editor->document()->characterCount()) return {};
    QTextCursor cursor(editor->document());
    cursor.setPosition(position);
    const auto at = selection(editor, cursor);
    if (!at.valid()) return {};
    const auto line = PrettyText::analyze(at.text, !at.cell.valid() && editor->model().isGeneric());
    const int pos = line.visibleOffset(at.first);
    QString previous;
    for (const auto& target : ReferenceFormats::spans(at.text, line)) {
        if (pos < target.first) break;
        if (pos < target.last)
            return target.ref.kind == Kind::Link ? target.ref.address : QString();
        if (includeEnd && pos == target.last && target.ref.kind == Kind::Link)
            previous = target.ref.address;
    }
    return previous;
}

namespace {
struct Passage { int position, end, level; QString words; };
QStringList openingWords(const QString& words)
{
    return words.simplified().split(u' ', Qt::SkipEmptyParts);
}
bool matches(const Passage& passage, const Anchor& reference)
{
    if (passage.level != reference.level) return false;
    if (reference.level) return passage.words.compare(reference.text, Qt::CaseInsensitive) == 0;
    const auto words = openingWords(passage.words), opener = openingWords(reference.text);
    if (opener.isEmpty() || words.size() < opener.size()) return false;
    for (int i = 0; i < opener.size(); ++i)
        if (words[i].compare(opener[i], Qt::CaseInsensitive) != 0) return false;
    return true;
}
void visitParagraphs(ManuscriptEditor* editor, const std::function<bool(const Passage&)>& visit)
{
    auto doc = editor->document();
    const bool generic = editor->model().isGeneric();
    for (auto block = doc->begin(); block.isValid(); block = block.next()) {
        if (const auto code = Monoblock::at(block)) { block = code->close; continue; }
        if (const auto grid = editor->tableAt(block)) {
            const auto& layout = grid->parsed.layout;
            const auto& rows = grid->parsed.table.rows;
            const auto absolute = [&](int row, int col, int offset) {
                const auto p = layout.source({row, col, offset});
                return doc->findBlockByNumber(grid->firstBlock + p.line).position() + p.offset;
            };
            for (int r = 0; r < rows.size(); ++r) for (int c = 0; c < rows[r].size(); ++c) {
                QTextDocument contents;
                contents.setPlainText(rows[r][c]);
                for (auto p = contents.begin(); p.isValid(); p = p.next()) {
                    const int offset = p.position(), length = p.length()-1;
                    const auto parsed = PrettyText::analyze(p.text(),false);
                    const auto words = parsed.words.mid(parsed.visibleOffset(GenericList::prefixLength(p)));
                    if (!words.trimmed().isEmpty() && !visit({absolute(r,c,offset), absolute(r,c,offset+length), 0, words})) return;
                }
            }
            block = doc->findBlockByNumber(grid->firstBlock + layout.lines.size() - 1);
            continue;
        }
        const auto text = ManuscriptText::blockText(block);
        const auto parsed = PrettyText::analyze(text, generic);
        if (parsed.horizontal || parsed.words.trimmed().isEmpty()) continue;
        QString words = parsed.words;
        if (!parsed.headingStyle && generic) words.remove(0, parsed.visibleOffset(GenericList::prefixLength(block)));
        if (!visit({block.position(), block.position() + block.length() - 1, parsed.headingStyle, words})) return;
    }
}
}

std::optional<Anchor> copiedAnchor(ManuscriptEditor* editor, bool title)
{
    return copiedAnchor(editor, title, editor->textCursor());
}

std::optional<Anchor> copiedAnchor(ManuscriptEditor* editor, bool title, const QTextCursor &cursor)
{
    // Cell text is interleaved in the physical grid. Match the actual cell
    // and paragraph start rather than a range spanning neighboring columns.
    int paragraph = cursor.block().position();
    if (const auto grid = editor->tableAt(cursor.block())) {
        const auto p = grid->parsed.layout.position(cursor.blockNumber() - grid->firstBlock, cursor.positionInBlock());
        const auto& words = grid->parsed.table.rows[p.row][p.column];
        const int offset = p.offset ? words.lastIndexOf(u'\n', p.offset - 1) + 1 : 0;
        const auto origin = grid->parsed.layout.source({p.row,p.column,offset});
        paragraph = editor->document()->findBlockByNumber(grid->firstBlock + origin.line).position() + origin.offset;
    }
    std::optional<Anchor> result;
    visitParagraphs(editor, [&](const Passage& item) {
        if (item.position != paragraph) return true;
        if (bool(item.level) == title) {
            const auto text = title ? item.words : openingWords(item.words).mid(0, 10).join(u' ');
            if (!text.isEmpty()) result = Anchor{{}, text, item.level, 1};
        }
        return false;
    });
    if (result) {
        int count = 0;
        visitParagraphs(editor, [&](const Passage& item) {
            if (matches(item, *result)) ++count;
            return item.position != paragraph;
        });
        result->occurrence = qMax(1, count);
    }
    return result;
}

int findAnchor(ManuscriptEditor* editor, const Anchor& target)
{
    int match = -1, count = 0;
    visitParagraphs(editor, [&](const Passage& item) {
        if (matches(item, target) && ++count == target.occurrence) {
            match = item.position;
            return false;
        }
        return true;
    });
    return match;
}
}
