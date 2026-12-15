#include "formattables.h"
#include <QXmlStreamWriter>
#include "monoblock.h"
#include "monoblockexport.h"
#include "referenceformats.h"
#include "documentformats.h"
#include "prettytext.h"

#include <QTextDocumentFragment>
#include <QTextTable>

namespace DocumentFormats {
namespace {
void markSpacer(QTextCursor cursor)
{
    QTextBlockFormat spacer;
    spacer.setProperty(TableSpacerProperty, true);
    spacer.setLineHeight(1, QTextBlockFormat::FixedHeight);
    cursor.setBlockFormat(spacer);
}

void fillCell(QTextTableCell cell, const QString &text, const ManuscriptEditor* editor, qreal available)
{
    auto cursor = cell.firstCursorPosition();
    const auto line = PrettyText::analyze(text, false);
    const auto refs = ReferenceFormats::spans(text,line);
    for (int start = 0; start < line.words.size();) {
        if (line.words[start] == u'\n') {
            cursor.insertBlock(QTextBlockFormat(), QTextCharFormat());
            ++start;
            continue;
        }
        const auto mask = line.styles[start];
        int end = start + 1;
        while (end < line.words.size() && line.words[end] != u'\n' && line.styles[end] == mask) ++end;
        QTextCharFormat format;
        format.setProperty(ExplicitEmphasisProperty, mask);
        if (mask & PrettyText::Bold) format.setFontWeight(QFont::Bold);
        if (mask & PrettyText::Italic) format.setFontItalic(true);
        const auto* span = ReferenceFormats::at(refs,start,end);
        ReferenceFormats::insert(cursor,line.words.mid(start,end-start),format,span,editor,available);
        start = end;
    }
}

QString richCellText(const QTextTableCell &cell)
{
    QStringList lines;
    for (auto block = cell.firstCursorPosition().block(); block.isValid(); block = block.next()) {
        lines << ReferenceFormats::fromBlock(block);
        if (block == cell.lastCursorPosition().block()) break;
    }
    return joinCellParagraphs(lines).replace(QChar::LineSeparator, u'\n');
}
}

QString joinCellParagraphs(const QStringList &paragraphs)
{
    for (const auto& paragraph : paragraphs)
        if (!InlineReferences::parse(paragraph).isEmpty()) return paragraphs.join(u'\n');
    QString words;
    QVector<quint8> styles;
    for (int i = 0; i < paragraphs.size(); ++i) {
        const auto part = PrettyText::analyze(paragraphs[i], false);
        if (i) {
            // A word processor ends its formatting runs at a paragraph break.
            // Retain common emphasis across the break when rebuilding the cell.
            const auto across = !styles.isEmpty() && !part.styles.isEmpty() ? styles.last() & part.styles.first() : 0;
            words += u'\n';
            styles.append(quint8(across));
        }
        words += part.words;
        styles.append(part.styles);
    }
    return PrettyText::marked(words, styles);
}

QList<ExportElement> documentElements(const QTextDocument &document)
{
    QList<ExportElement> elements;
    for (auto it = document.rootFrame()->begin(); !it.atEnd(); ++it) {
        if (auto *frame = it.currentFrame()) {
            if (auto *table = qobject_cast<QTextTable *>(frame)) elements.append(ExportElement{{}, table});
        } else {
            auto block = it.currentBlock();
            if (block.isValid() && !block.blockFormat().boolProperty(TableSpacerProperty))
                elements.append(ExportElement{block, nullptr});
        }
    }
    return elements;
}

void containPicturesBeforePdfTables(QTextDocument &document)
{
    // Qt can lay a table across the bottom of a floating picture. Place
    // the paragraph in a borderless frame so the height Qt reserves for
    // it includes both the wrapped lines and the entire picture.
    const auto elements = documentElements(document);
    for (qsizetype i = elements.size() - 1; i > 0; --i) {
        const auto& block = elements[i - 1].paragraph;
        if (!elements[i].table || !block.isValid() || ReferenceFormats::isPictureParagraph(block)) continue;
        for (auto it = block.begin(); !it.atEnd(); ++it) {
            const auto format = it.fragment().charFormat();
            if (!format.isImageFormat() || !ReferenceFormats::options(format.toImageFormat()).wrap) continue;
            QTextCursor paragraph(block);
            paragraph.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
            QTextFrameFormat bounds;
            bounds.setWidth(QTextLength(QTextLength::PercentageLength, 100));
            const auto frame = paragraph.insertFrame(bounds);
            // Qt creates an empty block on each side of the frame.
            for (const int offset : {frame->firstPosition() - 1, frame->lastPosition() + 1}) {
                QTextCursor spacer(&document);
                spacer.setPosition(offset);
                if (spacer.block().length() == 1) markSpacer(spacer);
            }
            break;
        }
    }
}

void insertFormattedTable(QTextCursor &cursor, const PrettyTable::Parsed &parsed, bool unusedParagraph, const ManuscriptEditor* editor)
{
    const auto &source = parsed.table;
    QTextTableFormat format;
    format.setProperty(TableSourceProperty, parsed.layout.lines);
    format.setWidth(QTextLength(QTextLength::PercentageLength, 100));
    format.setCellSpacing(0);
    format.setCellPadding(3);
    format.setBorderCollapse(true);
    format.setBorder(0);
    QList<QTextLength> columns;
    const int usable = source.width() - source.widths.size() - 1;
    for (const int width : source.widths)
        columns.append(QTextLength(QTextLength::PercentageLength, (width + 2) * 100. / usable));
    format.setColumnWidthConstraints(columns);
    if (unusedParagraph) markSpacer(cursor);
    auto *table = cursor.insertTable(source.rows.size(), source.widths.size(), format);
    for (int row = 0; row < table->rows(); ++row) {
        for (int col = 0; col < table->columns(); ++col) {
            auto cell = table->cellAt(row, col);
            auto borders = cell.format().toTableCellFormat();
            const bool heavy = source.border == PrettyTable::Border::Thick || source.border == PrettyTable::Border::Double;
            const bool mixed = source.border == PrettyTable::Border::Mixed;
            borders.setBorderStyle(source.border == PrettyTable::Border::Double
                ? QTextFrameFormat::BorderStyle_Double : QTextFrameFormat::BorderStyle_Solid);
            borders.setBorderBrush(Qt::black);
            borders.setTopBorder(heavy || (mixed && !row) ? 3 : 1);
            borders.setBottomBorder(heavy || (mixed && row + 1 == table->rows()) ? 3 : 1);
            borders.setLeftBorder(heavy || (mixed && !col) ? 3 : 1);
            borders.setRightBorder(heavy || (mixed && col + 1 == table->columns()) ? 3 : 1);
            cell.setFormat(borders);
            fillCell(cell, source.rows[row][col], editor,
                ReferenceFormats::pageWidth * (source.widths[col]+2) / usable - 6);
        }
    }
    cursor.setPosition(table->lastPosition() + 1);
    markSpacer(cursor);
}

std::optional<PrettyTable::Table> prettyTable(const QTextTable &table)
{
    const auto original = PrettyTable::parse(table.format().property(TableSourceProperty).toStringList());
    auto value = original && original->table.widths.size() == table.columns() && original->table.rows.size() == table.rows()
        ? std::optional<PrettyTable::Table>(original->table)
        : PrettyTable::Table::create(table.rows(), table.columns(), qMax(PrettyTable::Table::defaultWidth, 4 * table.columns() + 1), PrettyTable::Border::Fine);
    if (!value) return {};
    for (int row = 0; row < table.rows(); ++row)
        for (int col = 0; col < table.columns(); ++col)
            value->rows[row][col] = richCellText(table.cellAt(row, col));
    return value->fitImportedContents() ? value : std::nullopt;
}

QString tableMarkdown(const QTextDocument &document)
{
    if (document.rootFrame()->childFrames().isEmpty()) {
        bool special = false;
        for (auto b = document.begin(); b.isValid() && !special; b = b.next())
            special = MonoblockExport::isCode(b.blockFormat()) || b.blockFormat().hasProperty(DividerStyleProperty);
        if (!special) return document.toMarkdown();
    }
    QStringList parts;
    QTextBlock first, last;
    auto flush = [&] {
        if (!first.isValid()) return;
        QTextCursor prose(first);
        prose.setPosition(last.position() + last.length() - 1, QTextCursor::KeepAnchor);
        QTextDocument chunk;
        QTextCursor(&chunk).insertFragment(QTextDocumentFragment(prose));
        QString md = chunk.toMarkdown();
        // Qt terminates a Markdown paragraph with two newlines. We supply the
        // blank separator between block elements once, including adjacent tables.
        if (md.endsWith("\n\n")) md.chop(2);
        parts.append(md);
        first = {};
    };
    QStringList code;
    for (const auto &element : documentElements(document)) {
        const auto block = element.paragraph;
        if (block.isValid() && block.blockFormat().hasProperty(DividerStyleProperty)) {
            flush();
            QString html;
            QXmlStreamWriter xml(&html);
            writeHtmlDivider(xml, PrettyText::DividerStyle(block.blockFormat().intProperty(DividerStyleProperty)));
            xml.writeEndDocument();
            parts.append(html.trimmed());
            continue;
        }
        if (block.isValid() && MonoblockExport::isCode(block.blockFormat())) {
            flush();
            code.append(block.text());
            if (!block.next().isValid() || !MonoblockExport::same(block.blockFormat(), block.next().blockFormat())) {
                const auto language = MonoblockExport::language(block.blockFormat());
                const QChar mark = language.contains(u'`') ? u'~' : u'`';
                const auto words = code.join(u'\n');
                int longest = 0, run = 0;
                for (const auto ch : words) {
                    run = ch == mark ? run + 1 : 0;
                    longest = qMax(longest, run);
                }
                // Three backticks around a complete plain grid identify an editable
                // table on import. Give a literal grid in a code example its own fence.
                const bool gridExample = (language.isEmpty() || language == u"text") && PrettyTable::isOpening(code.first());
                const QString fence(qMax(gridExample ? 4 : 3, longest + 1), mark);
                parts.append(fence + language + u'\n' + words + u'\n' + fence);
                code.clear();
            }
            continue;
        }
        if (element.table) {
            flush();
            const auto lines = element.table->format().property(TableSourceProperty).toStringList();
            parts.append(QStringLiteral("```text\n") + lines.join(u'\n') + QStringLiteral("\n```"));
        } else {
            if (!first.isValid()) first = element.paragraph;
            last = element.paragraph;
        }
    }
    flush();
    return parts.join(QStringLiteral("\n\n")) + u'\n';
}

QString fromMarkdown(const QString &text)
{
    // CommonMark fenced blocks keep the grid's explicit spaces, borders and
    // individual lines, including a one-column table or an empty cell.
    const auto lines = text.split(u'\n');
    QStringList result, prose;
    auto flush = [&](bool boundary) {
        if (prose.isEmpty()) return;
        QTextDocument chunk;
        const QString content = prose.join(u'\n');
        if (!boundary || !content.trimmed().isEmpty()) {
            chunk.setMarkdown(content);
            result.append(fromRichText(chunk, true));
        }
        prose.clear();
    };
    for (int i = 0; i < lines.size(); ++i) {
        if (lines[i].startsWith(QStringLiteral("<hr data-pretty-divider=\""))) {
            const auto style = lines[i].section(u'"', 1, 1);
            if (style == "fine" || style == "thick" || style == "double") {
                flush(true);
                result.append(PrettyText::rule(style == "double" ? PrettyText::DividerStyle::Double
                    : style == "thick" ? PrettyText::DividerStyle::Thick : PrettyText::DividerStyle::Fine));
                continue;
            }
        }
        if ((lines[i] == u"```text" || lines[i] == u"```") && i + 1 < lines.size() && PrettyTable::isOpening(lines[i + 1])) {
            const auto grid = PrettyTable::parse(lines, i + 1);
            const int end = grid ? i + 1 + grid->layout.lines.size() : i;
            if (grid && end < lines.size() && lines[end] == u"```") {
                flush(true);
                result.append(grid->table.render().lines.join(u'\n'));
                i = end;
                continue;
            }
        }
        const auto line = QStringView(lines[i]);
        int indent = 0;
        while (indent < 3 && indent < line.size() && line[indent] == u' ') ++indent;
        const auto trim = line.mid(indent);
        if (!trim.isEmpty() && (trim[0] == u'`' || trim[0] == u'~')) {
            int length = 0;
            while (length < trim.size() && trim[length] == trim[0]) ++length;
            const auto label = trim.mid(length).trimmed();
            if (length >= 3 && !(trim[0] == u'`' && label.contains(u'`'))) {
                QStringList body;
                int end = i + 1;
                for (; end < lines.size(); ++end) {
                    const auto tail = QStringView(lines[end]).trimmed();
                    if (tail.size() >= length && std::all_of(tail.cbegin(), tail.cend(), [&](QChar ch) { return ch == trim[0]; })) break;
                    int leading = 0;
                    while (leading < indent && leading < lines[end].size() && lines[end][leading] == u' ') ++leading;
                    body.append(lines[end].mid(leading));
                }
                flush(true);
                const auto open = label.compare(u"text", Qt::CaseInsensitive) ? Monoblock::opening(label) : Monoblock::opening();
                result.append(Monoblock::enclose(open.isEmpty() ? Monoblock::opening() : open, body));
                i = end;
                continue;
            }
        }
        prose.append(lines[i]);
    }
    flush(!result.isEmpty());
    return result.join(u'\n');
}
}
