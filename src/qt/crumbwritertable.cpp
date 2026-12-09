#include "crumbwritertable.h"
#include "crumbwriterimport.h"
#include "prettytable.h"
#include "prettytext.h"
#include <QCoreApplication>
#include <algorithm>

namespace CrumbWriterImport {
namespace {

QString message(const char *text)
{
    return QCoreApplication::translate("CrumbWriterImport", text);
}

std::optional<TableConversion> literalGrid(const QStringList &source, int first, int end, const QString &reason,
                                           const std::function<bool(int)> &advance)
{
    TableConversion result;
    result.warnings.append(message("Line %1: %2 The original grid was kept as text.").arg(first + 1).arg(reason));
    for (int i = first; i < end; ++i) {
        if (advance && (i - first) % 32 == 0 && !advance(i)) return {};
        result.lines.append(PrettyText::escapeLiteral(source[i]));
        result.lineMap.append(i - first + 1);
    }
    if (advance && !advance(end)) return {};
    return result;
}

// A 4.1.3 bookmark stored a physical line, without a column. Anchor it to
// the first cell with writing or an explicit empty paragraph on that line.
struct Anchor {
    int sourceLine, offset;
};

QList<QList<Anchor>> rowAnchors(const PrettyTable::Parsed &grid, int row, const PrettyTable::Checkpoint &checkpoint)
{
    QList<QList<Anchor>> cells(grid.table.widths.size());
    for (int line = grid.layout.rowStarts[row]; line < grid.layout.rowEnd(row); ++line) {
        if (checkpoint && line % 64 == 0 && !checkpoint()) return {};
        const auto &spans = grid.layout.mapping[line].cells;
        int column = 0;
        for (int c = 0; c < spans.size(); ++c) {
            const auto &span = spans[c];
            if (span.length || (span.begin > 0 && grid.layout.lines[line][span.begin - 1] == u'\u00a0')) {
                column = c;
                break;
            }
        }
        cells[column].append({line, spans[column].offset});
    }
    return cells;
}

QString convertCell(const QString &input, int tabWidth, QList<Anchor> &anchors, bool &lostEmphasis,
                    const PrettyTable::Checkpoint &checkpoint)
{
    QString result;
    int first = 0, nextAnchor = 0;
    while (true) {
        if (checkpoint && !checkpoint()) return {};
        int end = input.indexOf(u'\n', first);
        if (end < 0) end = input.size();
        const int beginAnchor = nextAnchor;
        while (nextAnchor < anchors.size() && anchors[nextAnchor].offset <= end) ++nextAnchor;
        const bool hasAnchors = nextAnchor != beginAnchor;
        QVector<int> visibleSource;
        bool footnoteStyleLost = false;
        const QString marked = inlineText(QStringView(input).mid(first, end - first),
                                          hasAnchors ? &visibleSource : nullptr, &footnoteStyleLost);
        lostEmphasis |= footnoteStyleLost;
        QList<int> offsets;
        if (hasAnchors) {
            const auto parsed = PrettyText::analyze(marked, false);
            for (int i = beginAnchor; i < nextAnchor; ++i) {
                const int oldOffset = anchors[i].offset - first;
                const auto visible = std::lower_bound(visibleSource.cbegin(), visibleSource.cend(), oldOffset);
                offsets.append(parsed.source.value(visible - visibleSource.cbegin(), int(marked.size())));
            }
        }
        const QString normalized = PrettyTable::normalizeCell(marked, tabWidth, offsets);
        for (int i = beginAnchor; i < nextAnchor; ++i)
            anchors[i].offset = int(result.size()) + offsets[i - beginAnchor];
        result += normalized;
        if (end == input.size()) return result;
        result += u'\n';
        first = end + 1;
    }
}

bool mapCell(const PrettyTable::Layout &layout, int row, int column, const QList<Anchor> &anchors,
             QVector<int> &lineMap, const PrettyTable::Checkpoint &checkpoint)
{
    int line = layout.rowStarts[row];
    const int end = layout.rowEnd(row);
    for (const Anchor &anchor : anchors) {
        if (checkpoint && anchor.sourceLine % 64 == 0 && !checkpoint()) return false;
        while (line + 1 < end) {
            const auto &next = layout.mapping[line + 1].cells[column];
            if (next.offset > anchor.offset) break;
            const auto &current = layout.mapping[line].cells[column];
            if (!next.length && next.offset == current.offset + current.length) break; // neighbor's filler
            ++line;
        }
        lineMap[anchor.sourceLine] = line + 1;
    }
    return true;
}

} // namespace

std::optional<TableConversion> convertTable(const QStringList &source, int first, int tabWidth,
                                            const std::function<bool(int)> &progress)
{
    if (first < 0 || first >= source.size() || !PrettyTable::isOpening(source[first])) return {};
    int processed = first, checks = 0;
    bool canceled = false;
    std::function<bool(int)> advance;
    PrettyTable::Checkpoint checkpoint;
    if (progress) {
        advance = [&](int line) {
            processed = qMax(processed, line);
            canceled = canceled || !progress(processed);
            return !canceled;
        };
        // The grid is read, converted and rendered in successive passes. Poll
        // within each pass while displaying the last converted source line.
        checkpoint = [&] { return !canceled && (++checks % 32 != 0 || advance(processed)); };
        if (!advance(first)) return {};
    }
    auto grid = PrettyTable::parse(source, first, PrettyTable::SourceFormat::CrumbWriter413, checkpoint);
    if (canceled) return {};
    if (!grid) {
        int end = first + 1;
        while (end < source.size() && PrettyTable::isFrameLine(source[end]) && !PrettyTable::isOpening(source[end])) {
            if (checkpoint && (end - first) % 32 == 0 && !checkpoint()) return {};
            const QChar leading = source[end++].front();
            if (QStringView(u"└┗╚").contains(leading)) break;
        }
        if (end == first + 1 && (source[first].size() < 2 || !QStringView(u"─━═").contains(source[first][1])))
            return {}; // an isolated box corner can be ordinary prose
        return literalGrid(source, first, end, message("The cell boundaries could not be determined."), advance);
    }

    TableConversion result;
    if (grid->repaired) result.warnings.append(message("Line %1: The table borders or padding were repaired.").arg(first + 1));
    QList<QList<QList<Anchor>>> anchors;
    for (int row = 0; row < grid->table.rows.size(); ++row) {
        if (advance && !advance(first + grid->layout.rowStarts[row])) return {};
        anchors.append(rowAnchors(*grid, row, checkpoint));
        if (canceled) return {};
        bool lostEmphasis = false;
        auto &cells = grid->table.rows[row];
        for (int c = 0; c < cells.size(); ++c) {
            cells[c] = convertCell(cells[c], tabWidth, anchors.last()[c], lostEmphasis, checkpoint);
            if (canceled) return {};
        }
        if (lostEmphasis)
            result.warnings.append(message("Some bold or italic formatting inside a footnote in the table row "
                                           "starting on line %1 could not be imported. Its wording was preserved.")
                                       .arg(first + grid->layout.rowStarts[row] + 1));
    }
    const auto widths = grid->table.widths;
    QString error;
    const int end = first + int(grid->layout.lines.size());
    if (advance && !advance(end - 1)) return {};
    if (!grid->table.fitImportedContents(&error, checkpoint) || grid->table.widths != widths) {
        if (canceled) return {};
        if (error.isEmpty()) error = message("The converted text would require a wider column.");
        return literalGrid(source, first, end, error, advance);
    }
    const auto rendered = grid->table.render(checkpoint);
    if (canceled) return {};
    result.lines = rendered.lines;
    result.lineMap.resize(grid->layout.lines.size());
    result.lineMap[0] = 1;
    for (int row = 0; row < anchors.size(); ++row) {
        for (int c = 0; c < anchors[row].size(); ++c)
            if (!mapCell(rendered, row, c, anchors[row][c], result.lineMap, checkpoint)) return {};
        result.lineMap[grid->layout.rowEnd(row)] = rendered.rowEnd(row) + 1;
    }
    if (advance && !advance(end)) return {};
    return result;
}

} // namespace CrumbWriterImport
