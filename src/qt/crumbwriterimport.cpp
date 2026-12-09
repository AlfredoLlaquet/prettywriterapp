#include "crumbwriterimport.h"
#include "crumbwritertable.h"
#include "prettytable.h"
#include "prettytext.h"
#include "crumb.h"
#include <QCoreApplication>
#include <algorithm>
#include <numeric>

namespace CrumbWriterImport {
namespace {

// In 4.1.3 a heading had to start in column one. Exactly one space
// separated the last mark from the wording, including in an empty heading.
int headingLevel(QStringView line)
{
    if (line.startsWith(u"━ ") || line.startsWith(u"— ")) {
        if (line.size() > 2 && line[2].isSpace()) return 0;
        return line.front() == u'━' ? -1 : 1;
    }
    int level = 0;
    while (line.mid(level * 2, 2) == u"– ") ++level;
    if (level < 2 || level > 5) return 0;
    const auto wording = line.sliced(level * 2);
    return !wording.isEmpty() && (wording.front().isSpace() || wording == u"–") ? 0 : level;
}

bool genericManuscript(const QString &firstLine)
{
    CwCrumb first {};
    cw_crumb_parse(firstLine.toUtf8().constData(), true, &first);
    const bool generic = first.record_start == 0;
    cw_crumb_clear(&first);
    return generic;
}

// Mark only the delimiters that 4.1.3 hid. An unmatched closing mark is
// ordinary text. A crossed pair invalidates the pending nesting, but cannot
// undo a complete pair elsewhere in the paragraph.
QVector<qint8> emphasisBoundaries(QStringView text)
{
    QVector<qint8> boundaries;
    QList<int> openings;
    int pending[3] = {};
    const auto lastNoteEnd = text.lastIndexOf(u"}›");
    for (int i = 0; i < text.size(); ++i) {
        const QChar ch = text[i];
        if (ch == u'‹' && i + 2 <= lastNoteEnd && text.mid(i, 2) == u"‹{") {
            i = int(text.indexOf(u"}›", i + 2)) + 1;
            continue;
        }
        if (ch == u'«' || ch == u'‹') {
            openings.append(i);
            ++pending[ch == u'«' ? PrettyText::Bold : PrettyText::Italic];
            continue;
        }
        if (ch != u'»' && ch != u'›') continue;
        const auto style = ch == u'»' ? PrettyText::Bold : PrettyText::Italic;
        if (!pending[style]) continue;
        const int open = openings.last();
        if (text[open] != (ch == u'»' ? u'«' : u'‹')) {
            openings.clear();
            pending[PrettyText::Bold] = pending[PrettyText::Italic] = 0;
            continue;
        }
        openings.removeLast();
        --pending[style];
        if (i > open + 1) {
            if (boundaries.isEmpty()) boundaries.fill(0, text.size());
            boundaries[open] = style;
            boundaries[i] = -style;
        }
    }
    return boundaries;
}

// v2 also recognizes double braces as a footnote. A v1 style change between
// its braces would display the new triangles as literal text. Keep every
// visible character and the styles shared by the whole note in that case.
void keepFootnoteWording(QStringView words, QVector<quint8> &styles)
{
    const auto lastBracedEnd = words.lastIndexOf(u"}}");
    const auto lastAngledEnd = words.lastIndexOf(u"}›");
    for (int i = 0; i + 1 < words.size(); ++i) {
        const auto opening = words.mid(i, 2);
        if (opening != u"{{" && opening != u"‹{") continue;
        if (i + 2 > (opening == u"{{" ? lastBracedEnd : lastAngledEnd)) continue;
        const int close = int(words.indexOf(opening == u"{{" ? u"}}" : u"}›", i + 2));
        auto first = styles.begin() + i;
        auto end = styles.begin() + close + 2;
        quint8 common = *first;
        for (auto it = first + 1; it != end; ++it) common &= *it;
        std::fill(first, end, common);
        i = close + 1;
    }
}

} // namespace

QString inlineText(QStringView source, QVector<int> *visibleSource, bool *footnoteStyleLost)
{
    if (footnoteStyleLost) *footnoteStyleLost = false;
    if (visibleSource) visibleSource->clear();
    QVector<qint8> boundaries;
    if (source.contains(u'«') || source.contains(u'‹'))
        boundaries = emphasisBoundaries(source);
    if (boundaries.isEmpty()) {
        if (visibleSource) {
            visibleSource->resize(source.size());
            std::iota(visibleSource->begin(), visibleSource->end(), 0);
        }
        return PrettyText::escapeLiteral(source);
    }

    QString words;
    QVector<quint8> styles;
    words.reserve(source.size());
    styles.reserve(source.size());
    if (visibleSource) visibleSource->reserve(source.size());
    int depth[3] = {};
    for (int i = 0; i < source.size(); ++i) {
        const int boundary = boundaries[i];
        if (boundary > 0) ++depth[boundary];
        else if (boundary < 0) --depth[-boundary];
        else {
            words += source[i];
            if (visibleSource) visibleSource->append(i);
            styles.append((depth[PrettyText::Bold] ? PrettyText::Bold : 0)
                          | (depth[PrettyText::Italic] ? PrettyText::Italic : 0));
        }
    }
    QString rendered = PrettyText::marked(words, styles);
    if ((words.contains(u"{{") || words.contains(u"‹{"))
        && PrettyText::analyze(rendered, false).words != words) {
        keepFootnoteWording(words, styles);
        rendered = PrettyText::marked(words, styles);
        if (footnoteStyleLost) *footnoteStyleLost = true;
    }
    return rendered;
}

Result convert(const QString &source, int tabWidth)
{
    return *convert(source, tabWidth, {});
}

std::optional<Result> convert(const QString &source, int tabWidth, const Progress &progress)
{
    if (progress && !progress(0, 0)) return {};
    const QStringList oldLines = source.split(u'\n');
    const bool generic = genericManuscript(oldLines.first());
    static const QString divider(25, u'⸺');
    QStringList output;
    Result result;
    output.reserve(oldLines.size());
    result.lines.reserve(oldLines.size());
    bool canceled = false;
    std::function<bool(int)> report;
    if (progress) {
        report = [&](int line) {
            canceled = canceled || !progress(line, int(oldLines.size()));
            return !canceled;
        };
    }
    for (int first = 0; first < oldLines.size();) {
        if (report && first % 32 == 0 && !report(first)) return {};
        const QStringView line(oldLines[first]);
        if (generic && PrettyTable::isOpening(line)) {
            if (auto table = convertTable(oldLines, first, tabWidth, report)) {
                const int preceding = int(output.size());
                for (int mapped : table->lineMap) result.lines.append(preceding + mapped);
                output.append(table->lines);
                result.warnings.append(table->warnings);
                first += int(table->lineMap.size());
                continue;
            }
            if (canceled) return {};
        }
        result.lines.append(int(output.size()) + 1);
        if (generic && (line == divider || line == PrettyText::oldDivider())) {
            output.append(PrettyText::rule());
        } else {
            const int level = generic ? headingLevel(line) : 0;
            bool footnoteStyleLost = false;
            const auto wording = inlineText(line.sliced(PrettyText::prefixSize(level)), nullptr, &footnoteStyleLost);
            output.append(PrettyText::title(level, wording));
            if (footnoteStyleLost)
                result.warnings.append(QCoreApplication::translate("CrumbWriterImport",
                    "Some bold or italic formatting inside the footnote on line %1 could not be imported. Its wording was preserved.").arg(first + 1));
        }
        ++first;
    }
    if (report && !report(int(oldLines.size()))) return {};
    result.text = output.join(u'\n');
    return result;
}

} // namespace CrumbWriterImport
