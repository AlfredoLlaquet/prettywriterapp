#include "monoblock.h"
#include <QTextCursor>
#include <QTextDocument>
#include <QVariant>
#include <algorithm>
#include <limits>

namespace Monoblock {
QString opening(QStringView language)
{
    if (language == u"Text") language = {};
    if (language.isEmpty()) return QStringLiteral(" ━").repeated(boundaryWidth / 2);
    if (language.contains(u']') || language.contains(u'[') || language.contains(u'\n') || language.contains(u'\r'))
        return {};
    const int length = int(language.toUcs4().size());
    if (length > 95) return {};
    QString result = QStringLiteral(" ━[") + language.toString() + u']';
    const int remaining = boundaryWidth - 4 - length;
    if (remaining == 1) return result + u'━';
    if (remaining % 2) result += u' ';
    return result + QStringLiteral(" ━").repeated(remaining / 2);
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
    if (!source.startsWith(u" ━[")) return {};
    constexpr int offset = 3;
    const auto end = source.indexOf(u']', offset);
    if (end <= offset) return {};
    const auto name = source.mid(offset, end - offset);
    return source == opening(name) ? std::optional<QString>(name.toString()) : std::nullopt;
}

namespace {
enum class Kind { Open, Close, Count };
struct Mark {
    int line;
    Kind kind;
    QString language;
    int count = 0;
    bool operator==(const Mark& other) const { return line == other.line && kind == other.kind && language == other.language && count == other.count; }
};

std::optional<int> countValue(QStringView line)
{
    constexpr QStringView prefix = u"@block-lines=";
    if (!line.startsWith(prefix)) return {};
    const auto digits = line.sliced(prefix.size());
    if (digits.isEmpty()) return {};
    int count = 0;
    for (const QChar ch : digits) {
        if (ch < u'0' || ch > u'9') return {};
        const int digit = ch.unicode() - '0';
        if (count > (std::numeric_limits<int>::max() - digit) / 10) return {};
        count = count * 10 + digit;
    }
    return count;
}

void recordBoundary(QList<Mark>& marks, int line, QStringView text)
{
    if (text == closing()) marks.append({line, Kind::Close, {}});
    else if (auto language = openingLanguage(text)) marks.append({line, Kind::Open, *language});
    else if (auto count = countValue(text)) marks.append({line, Kind::Count, {}, *count});
}

QList<SourceRange> matchBoundaries(const QList<Mark>& marks)
{
    QList<int> openings;
    QList<int> partners(marks.size(), -1);
    for (int i = 0; i < marks.size(); ++i) {
        const auto& mark = marks[i];
        if (mark.kind == Kind::Count && i + 1 < marks.size() &&
            marks[i + 1].line == mark.line + 1 && marks[i + 1].kind == Kind::Open) {
            const qint64 end = qint64(mark.line) + mark.count + 2;
            auto close = std::lower_bound(marks.cbegin() + i + 2, marks.cend(), end,
                [](const Mark& item, qint64 line) { return item.line < line; });
            if (close != marks.cend() && close->line == end && close->kind == Kind::Close) {
                partners[i] = int(close - marks.cbegin());
                i = partners[i];
            }
        } else if (mark.kind == Kind::Open) openings.append(i);
        else if (mark.kind == Kind::Close && !openings.isEmpty()) partners[openings.takeLast()] = i;
    }
    QList<SourceRange> ranges;
    for (int i = 0; i < marks.size(); ++i) {
        const int end = partners[i];
        if (end < 0) continue;
        const bool counted = marks[i].kind == Kind::Count;
        const auto& open = marks[i + int(counted)];
        ranges.append({open.line, marks[end].line, open.language, counted});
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
        if (it == pairs.cend() || it->start() > line) return {};
        return Range{document->findBlockByNumber(it->first), document->findBlockByNumber(it->last), it->language, it->counted};
    }

    int count() const { return markers; }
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
            if (block.length() < 15) continue;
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
        auto updated = matchBoundaries(marks);
        // Inserting an ordinary paragraph before a block shifts its line
        // numbers. Only a change in membership requires a document-wide
        // visibility and highlighting update.
        const auto sameRange = [oldEnd, delta](const SourceRange& old, const SourceRange& now) {
            const auto shifted = [oldEnd, delta](int line) { return line < oldEnd ? line : line + delta; };
            return shifted(old.first) == now.first && shifted(old.last) == now.last
                && old.counted == now.counted && old.language == now.language;
        };
        if (changed || !std::equal(pairs.cbegin(), pairs.cend(), updated.cbegin(), updated.cend(), sameRange))
            ++version;
        pairs = std::move(updated);
        markers = 2 * int(pairs.size());
        for (const auto& range : pairs) markers += int(range.counted);
    }
    QTextDocument* document;
    QList<Mark> marks;
    QList<SourceRange> pairs;
    int markers = 0;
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
        recordBoundary(marks, i, lines[i]);
    return matchBoundaries(marks);
}

bool mayAffectPairing(QStringView line)
{
    return line == closing() || openingLanguage(line).has_value() || countValue(line).has_value();
}

QString lineCount(int lines) { return QStringLiteral("@block-lines=") + QString::number(lines); }

bool needsCount(const QStringList& body)
{
    QList<Mark> marks{{0, Kind::Open, {}}};
    for (int i = 0; i < body.size(); ++i) recordBoundary(marks, i + 1, body[i]);
    const int last = int(body.size()) + 1;
    marks.append({last, Kind::Close, {}});
    const auto ranges = matchBoundaries(marks);
    return ranges.size() != 1 || ranges.front().first != 0 || ranges.front().last != last;
}

void preserveBoundaries(const Range& range)
{
    if (!range.open.isValid() || !range.close.isValid() || !openingLanguage(range.open.text())
        || range.close.text() != closing()) return;
    const int lines = range.close.blockNumber() - range.open.blockNumber() - 1;
    if (lines < 0) return;
    if (range.counted) {
        const auto count = range.first();
        const auto text = count.text();
        const auto value = countValue(text);
        if (value && *value != lines) {
            QTextCursor edit(count);
            edit.setPosition(count.position() + int(text.size()), QTextCursor::KeepAnchor);
            edit.insertText(lineCount(lines));
        }
        return;
    }
    // Use the same physical lines the document index examines for boundaries.
    QStringList body;
    for (auto block = range.open.next(); block != range.close; block = block.next())
        body.append(block.text());
    if (!needsCount(body)) return;
    QTextCursor count(range.open);
    count.insertText(lineCount(lines));
    count.insertBlock();
}

QStringList enclose(const QString& openingLine, const QStringList& body, bool keepCount)
{
    QStringList lines;
    if (keepCount || needsCount(body)) lines.append(lineCount(int(body.size())));
    lines.append(openingLine);
    lines.append(body);
    lines.append(closing());
    return lines;
}

std::optional<Range> at(const QTextBlock& block)
{
    return block.isValid() ? index(block.document())->range(block.blockNumber()) : std::nullopt;
}

quint64 structureVersion(const QTextDocument* document) { return index(document)->version; }
int boundaryCount(const QTextDocument* document) { return index(document)->count(); }
}
