#include "monoblock.h"
#include <QTextDocument>
#include <QVariant>
#include <algorithm>

namespace Monoblock {
QString opening(QStringView language)
{
    if (language == u"Text") language = {};
    if (language.isEmpty()) return QStringLiteral(" ━").repeated(boundaryWidth / 2);
    if (language.contains(u']') || language.contains(u'[') || language.contains(u'\n') || language.contains(u'\r'))
        return {};
    const int labelSize = int(language.toUcs4().size()) + 2;
    if (labelSize > boundaryWidth - 3) return {};
    // An odd label uses the first cell for the stroke; an even one keeps the
    // initial space. The remainder always consists of complete space/stroke pairs.
    QString result = labelSize % 2 ? QStringLiteral("━[") : QStringLiteral(" ━[");
    result += language;
    result += u']';
    return result + QStringLiteral(" ━").repeated((boundaryWidth - labelSize - 1 - int(labelSize % 2 == 0)) / 2);
}

const QString& closing()
{
    static const QString line = QStringLiteral(" ═").repeated(boundaryWidth / 2);
    return line;
}

std::optional<QString> openingLanguage(QStringView source)
{
    if (source.size() < boundaryWidth || source.back() != u'━') return {};
    static const QString plain = opening();
    if (source == plain) return QString();
    const int offset = source.startsWith(u" ━[") ? 3 : source.startsWith(u"━[") ? 2 : 0;
    if (!offset) return {};
    const auto end = source.indexOf(u']', offset);
    if (end <= offset) return {};
    const auto name = source.mid(offset, end - offset);
    return source == opening(name) ? std::optional<QString>(name.toString()) : std::nullopt;
}

namespace {
struct Mark {
    int line;
    bool open;
    QString language;
    bool operator==(const Mark& other) const { return line == other.line && open == other.open && language == other.language; }
};
void recordBoundary(QList<Mark>& marks, int line, QStringView text)
{
    if (text == closing()) marks.append({line, false, {}});
    else if (auto language = openingLanguage(text)) marks.append({line, true, *language});
}

QList<SourceRange> matchBoundaries(const QList<Mark>& marks)
{
    QList<int> openings;
    QList<int> partners(marks.size(), -1);
    for (int i = 0; i < marks.size(); ++i) {
        if (marks[i].open) openings.append(i);
        else if (!openings.isEmpty()) partners[openings.takeLast()] = i;
    }
    // A matched outer pair owns all lines between it, including inner pairs.
    // An unmatched opening leaves later complete blocks available to the reader.
    QList<SourceRange> ranges;
    for (int i = 0; i < marks.size(); ++i) {
        const int end = partners[i];
        if (end < 0) continue;
        ranges.append({marks[i].line, marks[end].line, marks[i].language});
        i = end;
    }
    return ranges;
}

class Index final : public QObject {
public:
    explicit Index(QTextDocument* doc) : QObject(doc), document(doc)
    {
        update(0, document->characterCount());
        connect(doc, &QTextDocument::contentsChange, this, [this](int pos, int removed, int added) {
            if (removed || added) update(pos, added);
        });
    }

    std::optional<Range> range(int line) const
    {
        auto it = std::lower_bound(pairs.cbegin(), pairs.cend(), line,
            [](const SourceRange& pair, int value) { return pair.last < value; });
        if (it == pairs.cend() || it->first > line) return {};
        return Range{document->findBlockByNumber(it->first), document->findBlockByNumber(it->last), it->language};
    }

    int count() const { return 2 * int(pairs.size()); }
    quint64 version = 0;

private:
    // Reparse only the changed physical lines. A large prose manuscript with
    // no boundaries does constant work for an ordinary keystroke.
    void update(int position, int added)
    {
        const int endOfText = document->characterCount() - 1;
        const int delta = document->blockCount() - previousSize;
        auto first = document->findBlock(qBound(0, position, endOfText));
        int end = document->findBlock(int(std::clamp<qint64>(qint64(position) + added, 0, endOfText))).blockNumber() + 1;
        int oldEnd = end - delta;
        if (oldEnd < first.blockNumber() || oldEnd > previousSize || !first.isValid()) {
            first = document->begin();
            end = document->blockCount();
            oldEnd = previousSize;
        }
        previousSize = document->blockCount();
        QList<Mark> found;
        for (auto block = first; block.isValid() && block.blockNumber() < end; block = block.next()) {
            if (block.length() <= boundaryWidth) continue;
            recordBoundary(found, block.blockNumber(), block.text());
        }
        auto byLine = [](const Mark& mark, int line) { return mark.line < line; };
        auto from = std::lower_bound(marks.begin(), marks.end(), first.blockNumber(), byLine);
        auto to = std::lower_bound(from, marks.end(), oldEnd, byLine);
        if (!delta && std::equal(from, to, found.cbegin(), found.cend())) return;
        if (from == marks.end() && found.isEmpty()) return;
        const bool changed = from != to || !found.isEmpty();
        const int insertAt = int(from - marks.begin());
        auto tail = marks.erase(from, to);
        if (delta) for (; tail != marks.end(); ++tail) tail->line += delta;
        for (int i = 0; i < found.size(); ++i) marks.insert(insertAt + i, found[i]);
        pairs = matchBoundaries(marks);
        if (changed) ++version;
    }
    QTextDocument* document;
    QList<Mark> marks;
    QList<SourceRange> pairs;
    int previousSize = 0;
};

Index* index(const QTextDocument* doc)
{
    constexpr auto name = "prettyMonospacedIndex";
    auto* cached = static_cast<Index*>(doc->property(name).value<QObject*>());
    if (!cached) {
        auto* document = const_cast<QTextDocument*>(doc);
        cached = new Index(document);
        document->setProperty(name, QVariant::fromValue(static_cast<QObject*>(cached)));
    }
    return cached;
}
}

QList<SourceRange> sourceRanges(const QStringList& lines)
{
    QList<Mark> marks;
    for (int i = 0; i < lines.size(); ++i)
        if (lines[i].size() >= boundaryWidth) recordBoundary(marks, i, lines[i]);
    return matchBoundaries(marks);
}

std::optional<Range> at(const QTextBlock& block)
{
    return block.isValid() ? index(block.document())->range(block.blockNumber()) : std::nullopt;
}

quint64 structureVersion(const QTextDocument* document) { return index(document)->version; }
int boundaryCount(const QTextDocument* document) { return index(document)->count(); }
}
