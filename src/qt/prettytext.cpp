#include "prettytext.h"
#include "inlinereferences.h"
#include <QCoreApplication>
#include <algorithm>
#include <array>

namespace PrettyText {
QString prefix(int style)
{
    if (style == -1) return QStringLiteral("━ ");
    return style >= 1 && style <= 5 ? QStringLiteral("─ ").repeated(style) : QString();
}

QString suffix(int style)
{
    if (style == -1) return QStringLiteral(" ━");
    return style == 1 ? QStringLiteral(" ─") : QString();
}

QString title(int style, QString markedContent)
{
    return markedContent.prepend(prefix(style)).append(suffix(style));
}

int heading(QStringView line)
{
    if (line.size() < 2 || line[1] != u' ') return 0;
    if (line.front() == u'━')
        return line.size() >= 4 && line.endsWith(u" ━") ? -1 : 0;
    if (line.front() != u'─') return 0;
    int level = 1;
    while (line.mid(2 * level, 2) == u"─ ") ++level;
    if (level > 5) return 0;
    if (level == 1 && (line.size() < 4 || !line.endsWith(u" ─"))) return 0;
    return level;
}

const QString& rule(DividerStyle style)
{
    static const std::array<QString, 3> strokes {
        QString(dividerWidth, u'─'), QString(dividerWidth, u'━'), QString(dividerWidth, u'═')
    };
    return strokes[size_t(style)];
}

std::optional<DividerStyle> dividerStyle(QStringView line)
{
    if (line.size() != dividerWidth) return {};
    for (auto style : {DividerStyle::Fine, DividerStyle::Thick, DividerStyle::Double})
        if (line == rule(style)) return style;
    return {};
}

const QString& oldDivider()
{
    static const QString line(40, u'⸺');
    return line;
}

QString upgradeDividers(const QString& text)
{
    QString converted;
    qsizetype copied = 0;
    for (auto at = text.indexOf(oldDivider()); at >= 0; at = text.indexOf(oldDivider(), at + oldDivider().size())) {
        const auto end = at + oldDivider().size();
        if ((at && text[at - 1] != u'\n') || (end < text.size() && text[end] != u'\n')) continue;
        converted += QStringView(text).mid(copied, at - copied);
        converted += rule();
        copied = end;
    }
    if (!copied) return text;
    converted += QStringView(text).mid(copied);
    return converted;
}

bool reserved(QChar ch)
{
    return QStringView(u"─━═◃▹◂▸◖◗●○").contains(ch);
}

QString escapeLiteral(QStringView text)
{
    QString output;
    qsizetype copied = 0;
    for (qsizetype i = 0; i < text.size(); ++i) {
        if (!reserved(text[i])) continue;
        output += text.mid(copied, i - copied);
        output += u'\\';
        copied = i;
    }
    if (output.isEmpty()) return text.toString();
    output += text.mid(copied);
    return output;
}

int Line::visibleOffset(int offset) const
{
    return int(std::lower_bound(source.begin(), source.end(), offset) - source.begin());
}

int Line::caretAfter(int visible) const
{
    return visible > 0 && !source.isEmpty() ? source[qMin(visible, int(source.size())) - 1] + 1
                                           : source.value(0, prefixSize(headingStyle));
}

int Line::styleAtCaret(int offset) const
{
    int result = Plain;
    for (const auto& span : spans)
        if (span.open < offset && offset <= span.close)
            result |= span.style;
    return result;
}

bool Line::insideFootnote(int offset) const
{
    for (const auto& note : footnotes)
        if (offset >= note.first && offset <= note.second) return true;
    return false;
}

bool Line::imageAt(int visibleOffset) const
{
    return std::any_of(references.cbegin(), references.cend(), [visibleOffset](const Reference& ref) {
        return ref.image && ref.first == visibleOffset;
    });
}

QString imageAfterBackslashMessage()
{
    return QCoreApplication::translate("ManuscriptEditor",
        "Place a space or another character between a backslash and a picture. In Pretty Text, "
        "a backslash immediately before the picture’s opening circle turns it into an ordinary circle.");
}

namespace {
bool escaped(QStringView text, int i)
{
    return i > 0 && text[i - 1] == u'\\' && reserved(text[i]);
}

// Treat a protecting backslash and the visible sign it belongs to as one
// character when replacing or formatting a range in Writing View.
int startOfGlyph(QStringView text, int position)
{
    return position - int(position < text.size() && escaped(text, position));
}

QString render(QStringView words, const QVector<quint8>& styles, const QList<Reference>& refs, int first, int last)
{
    QString out;
    auto append = [&](int from, int to) {
        out += marked(words.mid(from, to - from), styles.mid(from, to - from));
    };
    int at = first;
    for (const auto& ref : refs) {
        int from = qMax(first, ref.first), to = qMin(last, ref.last);
        if (from >= to) continue;
        if (!ref.image) {
            // A raw slash just outside an opening mark (or just inside a
            // closing one) quotes it. Keep all visible characters in order.
            while (from > at && words[from - 1] == u'\\') --from;
            while (to > from && words[to - 1] == u'\\') --to;
            if (from == to) continue;
        }
        append(at, from);
        out += ref.opening;
        if (!ref.image) append(from, to);
        out += ref.closing;
        at = to;
    }
    append(at, last);
    return out;
}
}

QString Line::fragment(int first, int last) const
{
    return render(words, styles, references, first, last);
}

std::optional<QString> joinInline(QString left, QStringView right, int* seam)
{
    if (seam) *seam = int(left.size());
    if (!left.endsWith(u'\\') || right.isEmpty() || !reserved(right.front())) {
        left.append(right);
        return left;
    }
    const auto a = analyze(left, false);
    const auto b = analyze(right, false);
    if (b.imageAt(0)) return std::nullopt;
    const int offset = int(a.words.size());
    auto refs = a.references;
    for (auto ref : b.references) {
        ref.first += offset;
        ref.last += offset;
        refs.append(ref);
    }
    const auto words = a.words + b.words;
    const auto joined = render(words, a.styles + b.styles, refs, 0, int(words.size()));
    if (seam) *seam = analyze(joined, false).caretAfter(offset);
    return joined;
}

QString Line::restyled(QStringView original, const QVector<quint8>& desired) const
{
    int first = 0, last = int(styles.size()) - 1;
    while (first <= last && desired[first] == styles[first]) ++first;
    if (first > last) return original.toString();
    if (!references.isEmpty())
        return title(headingStyle, render(words, desired, references, 0, int(words.size())));
    while (desired[last] == styles[last]) --last;
    // A changed span can now meet an existing span of the same style.
    // Include its wording so existing pairs merge across interior spaces.
    while (first && (desired[first] & desired[first - 1])) --first;
    while (last + 1 < desired.size() && (desired[last] & desired[last + 1])) ++last;
    int start = startOfGlyph(original, source[first]), end = source[last] + 1;
    // Matched spans are recorded inside out, so an enclosing pair is
    // visited after its children. Independent source pairs stay intact.
    for (const auto& span : spans) {
        if (span.open < end && span.close >= start) {
            start = qMin(start, span.open);
            end = qMax(end, span.close + 1);
        }
    }
    while (start > prefixSize(headingStyle) && original[start - 1] == u'\\') --start;
    first = visibleOffset(start);
    const int count = visibleOffset(end) - first;
    return original.left(start).toString() + marked(QStringView(words).mid(first, count), desired.mid(first, count))
        + original.mid(end).toString();
}

QString Line::replace(QStringView original, int start, int end, const QString& text, int style) const
{
    const int prefix = prefixSize(headingStyle), limit = int(original.size() - suffix(headingStyle).size());
    start = qBound(prefix, start, limit);
    end = qBound(start, end, limit);
    const int first = visibleOffset(start), last = visibleOffset(end);
    if (!references.isEmpty()) {
        auto updated = words;
        updated.replace(first, last - first, text);
        auto attributes = styles.mid(0, first);
        attributes += QVector<quint8>(text.size(), quint8(style));
        attributes += styles.mid(last);
        QList<Reference> refs;
        const int delta = int(text.size()) - (last - first);
        for (auto ref : references) {
            // Surviving label characters retain their original destination.
            // A replacement across two links belongs only to the label where
            // it started, so adjacent label ranges can never overlap.
            int from = int(updated.size()), to = 0;
            auto include = [&](int left, int right) {
                if (right <= left) return;
                from = qMin(from, left);
                to = qMax(to, right);
            };
            include(ref.first, qMin(ref.last, first));
            include(qMax(ref.first, last) + delta, ref.last + delta);
            if (!ref.image && start > ref.start && start < ref.end
                && first >= ref.first && first <= ref.last)
                include(first, first + int(text.size()));
            if (from < to) {
                ref.first = from;
                ref.last = to;
                refs.append(ref);
            }
        }
        return title(headingStyle, render(updated, attributes, refs, 0, int(updated.size())));
    }
    int lo = start, hi = end;
    if (last > first) {
        lo = startOfGlyph(original, source[first]);
        hi = source[last - 1] + 1;
    } else {
        // A visible caret may sit between an escape and the sign it quotes.
        lo = hi = startOfGlyph(original, start);
    }
    if (text.isEmpty() && first == 0 && last == words.size())
        return title(headingStyle, {});
    const bool slashAtEnd = text.isEmpty() ? first > 0 && words[first - 1] == u'\\' : text.endsWith(u'\\');
    for (const auto& span : spans) {
        if ((span.open < hi || (span.open == hi && slashAtEnd)) && span.close >= lo) {
            lo = qMin(lo, span.open);
            hi = qMax(hi, span.close + 1);
        }
    }
    while (lo > prefix && original[lo - 1] == u'\\') --lo;
    const int from = visibleOffset(lo), to = visibleOffset(hi);
    QString passage = words.mid(from, first - from) + text + words.mid(last, to - last);
    auto attributes = styles.mid(from, first - from);
    attributes += QVector<quint8>(text.size(), quint8(style));
    attributes += styles.mid(last, to - last);
    return original.left(lo).toString() + marked(passage, attributes) + original.mid(hi).toString();
}

Line literalLine(QStringView text)
{
    Line out;
    out.words.reserve(text.size());
    out.source.reserve(text.size());
    for (int i = 0; i < text.size(); ++i) {
        if (text[i] == u'\\' && i + 1 < text.size() && reserved(text[i + 1])) continue;
        out.words += text[i];
        out.source.append(i);
    }
    out.styles.fill(Plain, out.words.size());
    return out;
}

Line analyze(QStringView text, bool generic)
{
    Line out;
    out.horizontal = generic && isRule(text);
    if (out.horizontal) return out;
    out.headingStyle = generic ? heading(text) : 0;
    const int first = prefixSize(out.headingStyle);
    const int last = int(text.size() - suffix(out.headingStyle).size());
    struct Open { int pos, style; };
    QList<Open> stack;
    QVector<bool> hidden(text.size(), false);
    const auto references = InlineReferences::parse(text);
    for (const auto& ref : references) {
        std::fill(hidden.begin() + ref.start, hidden.begin() + ref.labelStart, true);
        std::fill(hidden.begin() + ref.labelEnd, hidden.begin() + ref.end, true);
    }
    QVector<int> bold(text.size() + 1), italic(text.size() + 1);
    for (int i = first; i < last; ++i) {
        if (hidden[i]) continue;
        const QChar ch = text[i];
        if (ch == u'\\' && i + 1 < last && reserved(text[i + 1])) {
            hidden[i++] = true;
            continue;
        }
        if (text.mid(i, 2) == u"{{" || text.mid(i, 2) == u"‹{") {
            const auto close = text.indexOf(ch == u'{' ? u"}}" : u"}›", i + 2);
            if (close >= 0 && close + 2 <= last) {
                out.footnotes.append({i, int(close) + 1});
                for (; i < close + 1; ++i)
                    if (text[i] == u'\\' && reserved(text[i + 1])) hidden[i++] = true;
                i = int(close) + 1;
                continue;
            }
        }
        if (ch == u'◂' || ch == u'◃') {
            stack.append({i, ch == u'◂' ? Bold : Italic});
            continue;
        }
        if (ch != u'▸' && ch != u'▹') continue;
        const int kind = ch == u'▸' ? Bold : Italic;
        if (stack.isEmpty()) continue;
        if (stack.last().style != kind) {
            if (std::any_of(stack.cbegin(), stack.cend(), [kind](Open op) { return op.style == kind; }))
                stack.clear();
            continue;
        }
        const auto open = stack.takeLast();
        if (i == open.pos + 1) continue;
        out.spans.append({open.pos, i, kind});
        hidden[open.pos] = hidden[i] = true;
        auto& changes = kind == Bold ? bold : italic;
        ++changes[open.pos + 1];
        --changes[i];
    }
    int b = 0, it = 0;
    out.words.reserve(last - first);
    for (int i = first; i < last; ++i) {
        b += bold[i];
        it += italic[i];
        if (hidden[i]) continue;
        out.words += text[i];
        out.source.append(i);
        out.styles.append((b ? Bold : 0) | (it ? Italic : 0));
    }
    for (const auto& ref : references) {
        const bool image = ref.kind == InlineReferences::Kind::Image;
        out.references.append({ref.start, ref.end, out.visibleOffset(ref.labelStart), out.visibleOffset(ref.labelEnd),
            image ? text.mid(ref.start, ref.end - ref.start).toString() : text.mid(ref.start, ref.labelStart - ref.start).toString(),
            image ? QString() : text.mid(ref.labelEnd, ref.end - ref.labelEnd).toString(), image});
    }
    return out;
}

QString marked(QStringView words, const QVector<quint8>& styles)
{
    if (words.isEmpty()) return {};
    if (styles.isEmpty() || std::none_of(styles.begin(), styles.end(), [](quint8 mask) { return mask != Plain; }))
        return escapeLiteral(words);
    auto masks = styles;
    // Only keep a space inside pairs that remain open on both sides.
    // When the outer bold pair changes, the inner italic pair also closes.
    // That space must precede the newly opened pair, just like a word's
    // ordinary leading space.
    for (int i = 0; i < masks.size();) {
        if (!words[i].isSpace()) { ++i; continue; }
        const int first = i;
        while (i < masks.size() && words[i].isSpace()) ++i;
        const int left = masks.value(first - 1, Plain), right = masks.value(i, Plain);
        const int shared = left == right ? left : (left & right & Bold);
        for (int gap = first; gap < i; ++gap) masks[gap] &= shared;
    }
    // A native backslash immediately before a syntax mark quotes that mark.
    // Move a style transition to the start of the backslash run. This keeps
    // every typed slash and every letter visible, even at the end of a run.
    for (int i = int(masks.size()) - 1; i >= 0; --i)
        if (words[i] == u'\\') masks[i] = masks.value(i + 1, Plain);
    QString result;
    int active = Plain;
    for (int i = 0; i <= words.size(); ++i) {
        const int next = masks.value(i, Plain);
        // Keep the solid pair outside the hollow pair in combined emphasis.
        if (active != next) {
            const bool boldChanges = (active ^ next) & Bold;
            if ((active & Italic) && (!(next & Italic) || boldChanges)) result += u'▹';
            if ((active & Bold) && !(next & Bold)) result += u'▸';
            if ((next & Bold) && !(active & Bold)) result += u'◂';
            if ((next & Italic) && (!(active & Italic) || boldChanges)) result += u'◃';
            active = next;
        }
        if (i < words.size()) {
            if (reserved(words[i])) result += u'\\';
            result += words[i];
        }
    }
    return result;
}
}
