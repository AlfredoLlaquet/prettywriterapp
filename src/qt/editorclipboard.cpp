#include "manuscripteditor.h"
#include "documentformats.h"
#include "formattables.h"
#include "manuscripttext.h"
#include "monoblock.h"
#include "monoblockexport.h"
#include "referenceformats.h"

#include <QClipboard>
#include <QGuiApplication>
#include <QMimeData>
#include <QTextDocument>
#include <QTextTable>

namespace {
constexpr auto nativeType = "application/x-prettywriter-fragment-v2";
constexpr auto continuedCut = "application/x-prettywriter-list-continuation";

using Located = ManuscriptEditor::LocatedTable;

QString tableWords(const PrettyTable::Table& table)
{
    QStringList rows;
    for (const auto& row : table.rows) {
        QStringList cells;
        for (const auto& cell : row) cells.append(PrettyText::analyze(cell, false).words);
        rows.append(cells.join(u'\t'));
    }
    return rows.join(u'\n');
}

// Raw endpoints can be reversed in the middle of a row: a later cell's first
// letter may physically precede the end of the earlier, heavily wrapped cell.
void collectGrid(const Located& grid, const QTextCursor& cursor, QStringList& native, QStringList& plain)
{
    const auto& table = grid.parsed.table;
    const auto* document = cursor.document();
    const auto top = document->findBlockByNumber(grid.firstBlock);
    const auto bottom = document->findBlockByNumber(grid.firstBlock + grid.parsed.layout.lines.size() - 1);
    const int first = cursor.selectionStart(), last = cursor.selectionEnd();
    const bool left = first <= top.position();
    const bool right = last >= bottom.position() + bottom.length() - 1;
    const int cols = table.widths.size();
    const auto [a, b] = grid.selectedCells(cursor);
    if ((left && right) || ((table.rows.size() > 1 || cols > 1) &&
        a.row == 0 && a.column == 0 && a.offset == 0 &&
        b.row == table.rows.size() - 1 && b.column == cols - 1 && b.offset == table.rows.last().last().size())) {
        native.append(grid.parsed.layout.lines.join(u'\n'));
        plain.append(tableWords(table));
        return;
    }
    const int from = a.row * cols + a.column, to = b.row * cols + b.column;
    for (int i = from; i <= to; ++i) {
        const auto& cell = table.rows[i / cols][i % cols];
        const auto parsed = PrettyText::analyze(cell, false);
        const int lo = i == from ? parsed.visibleOffset(a.offset) : 0;
        const int hi = i == to ? parsed.visibleOffset(b.offset) : int(parsed.words.size());
        plain.append(parsed.words.mid(lo, hi - lo));
        if (cell.contains(u'\n')) {
            // Each paragraph in a prose destination needs independently
            // balanced marks, even when one cell style spans a hard break.
            int start = lo;
            for (;;) {
                const auto next = parsed.words.indexOf(u'\n', start);
                const int finish = next < 0 || next >= hi ? hi : int(next);
                native.append(parsed.fragment(start, finish));
                if (finish == hi) break;
                start = finish + 1;
            }
        } else native.append(lo == 0 && hi == parsed.words.size() ? cell : parsed.fragment(lo, hi));
    }
}

bool startsBlock(const QString& text)
{
    return PrettyTable::isOpening(text) || PrettyText::isRule(text) || PrettyText::heading(text) || Monoblock::openingLanguage(text);
}

bool endsBlock(const QString& text)
{
    return (!text.isEmpty() && QStringView(u"└┗╚").contains(text.front()))
        || PrettyText::isRule(text) || PrettyText::heading(text) || text == Monoblock::closing();
}

QString htmlForFragment(const QString& source, const ManuscriptEditor* editor)
{
    const auto lines = source.split(u'\n');
    QTextDocument doc;
    QTextCursor out(&doc);
    const bool generic = editor->model().isGeneric();
    bool unused = true;
    const auto ranges = Monoblock::sourceRanges(lines);
    auto range = ranges.cbegin();
    for (int i = 0; i < lines.size();) {
        const auto& raw = lines[i];
        const bool mono = range != ranges.cend() && i >= range->start();
        if (mono && i == range->last) { ++range; ++i; continue; }
        if (mono && i <= range->first) { ++i; continue; }
        if (generic && !mono && PrettyTable::isOpening(raw)) {
            if (const auto grid = PrettyTable::parse(lines, i)) {
                DocumentFormats::insertFormattedTable(out, *grid, unused, editor);
                unused = true;
                i += grid->layout.lines.size();
                continue;
            }
        }
        ++i;
        if (!unused) out.insertBlock();
        unused = false;
        const auto parsed = mono ? PrettyText::literalLine(raw) : PrettyText::analyze(raw, generic);
        QTextBlockFormat block;
        if (mono) {
            block.setProperty(QTextFormat::BlockCodeLanguage, range->language);
            block.setProperty(MonoblockExport::Group, range->first + 1);
        } else if (parsed.horizontal) {
            block.setProperty(DocumentFormats::DividerStyleProperty, int(*PrettyText::dividerStyle(raw)));
            block.setProperty(QTextFormat::BlockTrailingHorizontalRulerWidth, QVariant::fromValue(QTextLength(QTextLength::PercentageLength, 100)));
        } else if (parsed.headingStyle) {
            block.setHeadingLevel(qMax(1, parsed.headingStyle));
            block.setProperty(DocumentFormats::MainTitleProperty, parsed.headingStyle < 0);
        }
        out.setBlockFormat(block);
        const auto references = mono ? QList<ReferenceFormats::Span>() : ReferenceFormats::spans(raw, parsed);
        for (int start = 0; start < parsed.words.size();) {
            const int mask = parsed.styles[start];
            int end = start + 1;
            while (end < parsed.words.size() && parsed.styles[end] == mask) ++end;
            QTextCharFormat format;
            format.setProperty(DocumentFormats::ExplicitEmphasisProperty, mask);
            if (mask & PrettyText::Bold) format.setFontWeight(QFont::Bold);
            if (mask & PrettyText::Italic) format.setFontItalic(true);
            if (mono) format.setFontFixedPitch(true);
            const auto* ref = ReferenceFormats::at(references, start, end);
            ReferenceFormats::insert(out, parsed.words.mid(start, end - start), format, ref, editor);
            start = end;
        }
    }
    return QString::fromUtf8(DocumentFormats::toHtml(doc));
}

QString fragmentText(const QString& source, bool plain)
{
    const auto lines = source.split(u'\n');
    QStringList result;
    const auto ranges = Monoblock::sourceRanges(lines);
    auto range = ranges.cbegin();
    for (int i = 0; i < lines.size();) {
        if (range != ranges.cend() && i == range->start()) {
            for (int line = range->first + 1; line < range->last; ++line)
                result.append(plain ? lines[line] : PrettyText::escapeLiteral(lines[line]));
            i = range->last + 1;
            ++range;
            continue;
        }
        if (PrettyTable::isOpening(lines[i])) {
            if (const auto grid = PrettyTable::parse(lines, i)) {
                if (plain) result.append(tableWords(grid->table));
                else for (const auto& row : grid->table.rows) result += row;
                i += grid->layout.lines.size();
                continue;
            }
        }
        const auto& raw = lines[i++];
        const auto parsed = PrettyText::analyze(raw);
        if (plain) result.append(parsed.horizontal ? raw : parsed.words);
        else if (parsed.horizontal) result.append(PrettyText::escapeLiteral(raw));
        else if (parsed.headingStyle) result.append(parsed.fragment(0, int(parsed.words.size())));
        else result.append(raw);
    }
    return result.join(u'\n');
}

}

QString ManuscriptEditor::cellFragment(const QString& source)
{
    return fragmentText(source, false);
}

QString ManuscriptEditor::clipboardFragment(const QTextCursor& cursor, QString* plainText) const
{
    if (!cursor.hasSelection()) { if (plainText) plainText->clear(); return {}; }
    const int first = cursor.selectionStart(), last = cursor.selectionEnd();
    const auto end = document()->findBlock(last);
    QStringList native, plain;
    for (auto block = document()->findBlock(first); block.isValid() && block.blockNumber() <= end.blockNumber();) {
        if (const auto grid = tableAt(block)) {
            collectGrid(*grid, cursor, native, plain);
            block = document()->findBlockByNumber(grid->firstBlock + grid->parsed.layout.lines.size());
            continue;
        }
        const auto raw = ManuscriptText::blockText(block);
        const int a = qBound(0, first - block.position(), int(raw.size()));
        const int b = qBound(0, last - block.position(), int(raw.size()));
        const auto mono = Monoblock::at(block);
        if (mono) {
            const bool whole = first <= mono->open.position()
                && last >= mono->close.position() + mono->close.length() - 1;
            if (mono->boundary(block)) {
                if (whole) native.append(raw);
            } else {
                const auto words = raw.mid(a, b - a);
                plain.append(words);
                native.append(whole ? words : PrettyText::escapeLiteral(words));
            }
        } else {
            const auto parsed = PrettyText::analyze(raw, model().isGeneric());
            const int lo = parsed.visibleOffset(a), hi = parsed.visibleOffset(b);
            plain.append(parsed.horizontal && a < b ? raw : parsed.words.mid(lo, hi - lo));
            if (parsed.horizontal) native.append(a < b ? raw : QString());
            else if (lo == 0 && hi == parsed.words.size()) native.append(raw);
            else native.append(parsed.fragment(lo, hi));
        }
        block = block.next();
    }
    if (plainText) *plainText = plain.join(u'\n');
    return native.join(u'\n');
}

QMimeData* ManuscriptEditor::createMimeDataFromSelection() const
{
    return selectionMimeData(textCursor());
}

void ManuscriptEditor::copySelection(const QTextCursor &selection) const
{
    if (selection.document() == document() && selection.hasSelection())
        QGuiApplication::clipboard()->setMimeData(selectionMimeData(selection), QClipboard::Clipboard);
}

QMimeData* ManuscriptEditor::selectionMimeData(const QTextCursor &selection) const
{
    auto* mime = new QMimeData;
    if (showManuscriptMarkup_) {
        mime->setText(ManuscriptText::selectedText(selection));
    } else {
        QString plain;
        const auto native = clipboardFragment(selection, &plain);
        mime->setText(plain);
        mime->setData(nativeType, native.toUtf8());
        mime->setHtml(htmlForFragment(native, this));
    }
    return mime;
}

bool ManuscriptEditor::canInsertFromMimeData(const QMimeData* mime) const
{
    return mime && !isReadOnly() && (mime->hasText() || mime->hasHtml() || mime->hasFormat(nativeType)
        || mime->hasFormat("text/rtf") || mime->hasFormat("application/rtf"));
}

void ManuscriptEditor::insertFromMimeData(const QMimeData* mime)
{
    if (!canInsertFromMimeData(mime)) return;
    QString plain = mime->text(), native;
    if (mime->hasFormat(nativeType)) {
        native = QString::fromUtf8(mime->data(nativeType));
        if (!mime->hasText()) plain = fragmentText(native, true);
    } else if (mime->hasHtml()) {
        QTextDocument doc;
        // An external heading already supplies a title level. Only explicitly
        // emboldened parts of that heading should acquire an extra pair of marks.
        doc.setDefaultStyleSheet("h1,h2,h3,h4,h5,h6 { font-weight:normal } b,strong { font-weight:bold }");
        doc.setHtml(mime->html());
        const auto ours = DocumentFormats::fromPrettyHtml(mime->html());
        native = ours ? *ours : DocumentFormats::fromRichText(doc);
        if (!mime->hasText()) plain = ManuscriptText::documentText(&doc).replace(QChar::LineSeparator, u'\n');
    } else {
        const auto type = mime->hasFormat("text/rtf") ? "text/rtf" : "application/rtf";
        if (mime->hasFormat(type)) {
            QString error;
            native = DocumentFormats::fromRtf(mime->data(type), &error);
            if (!error.isEmpty()) native.clear();
            if (!mime->hasText()) plain = fragmentText(native, true);
        }
    }
    if (showManuscriptMarkup_) {
        if (!plain.isEmpty()) insertSelection(plain, Input::Paste);
        return;
    }
    if (editMonospacedSelection(textCursor(), plain, Input::Paste)) return;
    if (!native.isEmpty() && model_->isGeneric())
        native = PrettyTable::normalizeImportedCells(native, spacing_.tabWidth);
    if (smartLists_ && model_->isGeneric() && mime->hasFormat(continuedCut)) {
        if (!native.isEmpty()) native = GenericList::placeCut(std::move(native), textCursor(), proposal_, numberHeadings_);
        plain = GenericList::placeCut(std::move(plain), textCursor(), proposal_, numberHeadings_);
    }
    if (!native.isEmpty() && native != PrettyText::escapeLiteral(plain)) pasteRichFragment(native);
    else if (!plain.isEmpty()) insertSelection(plain, Input::Paste);
}

void ManuscriptEditor::pasteRichFragment(const QString& native)
{
    if (writeBesidePicture(native, Input::RichPaste)) return;
    const auto cursor = textCursor();
    if (pasteTable(native)) return;
    const bool generic = model().isGeneric();
    QString source = generic ? native : cellFragment(native);
    if (!rows_ && editTableSelection(cursor, source, Input::RichPaste)) return;
    const QString removed = removedSelection(cursor);
    if (rows_) {
        const auto output = QString(rows_, u'\n') + source;
        const int end = document()->characterCount() - 1;
        replaceTableSource(end, end, output, int(output.size()));
        return;
    }
    const auto first = document()->findBlock(cursor.selectionStart());
    const auto last = document()->findBlock(cursor.selectionEnd());
    const auto a = PrettyText::analyze(ManuscriptText::blockText(first), generic);
    const auto b = PrettyText::analyze(ManuscriptText::blockText(last), generic);
    const int from = a.visibleOffset(cursor.selectionStart() - first.position());
    const int to = b.visibleOffset(cursor.selectionEnd() - last.position());
    auto left = a.fragment(0, from), right = b.fragment(to, int(b.words.size()));
    const auto leftStyle = a.headingStyle, rightStyle = b.headingStyle;
    auto parts = source.split(u'\n');
    bool splitLeft = startsBlock(parts.first());
    if (parts.first().startsWith(u"@block-lines=")) {
        const auto blocks = Monoblock::sourceRanges(parts);
        splitLeft = !blocks.isEmpty() && blocks.front().start() == 0;
    }
    const bool splitRight = endsBlock(parts.last());
    const bool hasRight = !right.isEmpty();
    if (splitLeft) {
        if (!left.isEmpty()) parts.prepend(PrettyText::title(leftStyle, left));
    } else {
        const auto joined = PrettyText::joinInline(std::move(left), parts.first());
        if (!joined) {
            if (onPasteRefused) onPasteRefused(PrettyText::imageAfterBackslashMessage());
            return;
        }
        parts.first() = *joined;
    }
    int caret = 0;
    for (const auto& part : parts) caret += int(part.size()) + 1;
    --caret;
    if (splitRight) {
        if (hasRight) parts.append(PrettyText::title(rightStyle, right));
    } else {
        int seam = 0;
        const int length = int(parts.last().size());
        const auto joined = PrettyText::joinInline(std::move(parts.last()), right, &seam);
        if (!joined) {
            if (onPasteRefused) onPasteRefused(PrettyText::imageAfterBackslashMessage());
            return;
        }
        parts.last() = *joined;
        caret += seam - length;
    }
    if (!splitLeft && leftStyle) {
        parts.first() = PrettyText::title(leftStyle, parts.first());
        caret += int(PrettyText::prefix(leftStyle).size());
        if (parts.size() > 1) caret += int(PrettyText::suffix(leftStyle).size());
    }
    if (parts.size() > 1 && !splitRight && hasRight && rightStyle) {
        parts.last() = PrettyText::title(rightStyle, parts.last());
        caret += int(PrettyText::prefix(rightStyle).size());
    }
    replaceTableSource(first.position(), last.position() + last.length() - 1, parts.join(u'\n'), caret);
    copyRemovedText(removed);
}

void ManuscriptEditor::cut()
{
    if (isReadOnly() || !textCursor().hasSelection()) return;
    std::unique_ptr<QMimeData> selection(createMimeDataFromSelection());
    if (!showManuscriptMarkup_ && smartLists_ && model_->isGeneric()
        && GenericList::cutContinuesList(textCursor(), numberHeadings_))
        selection->setData(continuedCut, "1");
    const int revision = document()->revision();
    insertSelection({}, Input::Erase);
    if (document()->revision() != revision)
        QGuiApplication::clipboard()->setMimeData(selection.release());
}
