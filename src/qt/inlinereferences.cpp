#include "inlinereferences.h"
#include "prettytext.h"
#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>

namespace InlineReferences {
namespace {
bool escaped(QStringView text, int at)
{
    return at > 0 && text[at - 1] == u'\\';
}

int closeAddress(QStringView text, int first)
{
    int depth = 1;
    for (int i = first; i < text.size(); ++i) {
        const auto ch = text[i];
        if (ch == u'\n' || ch == QChar::ParagraphSeparator) return -1;
        if (ch == u'#' && depth == 1) {
            const auto fragment = text.mid(i);
            int quoted = 0;
            if (fragment.startsWith(u"#main\"")) quoted = 6;
            else if (fragment.startsWith(u"#p\"")) quoted = 3;
            else if (fragment.startsWith(u"#tit") && fragment.size() >= 6 && fragment[4] >= u'1'
                     && fragment[4] <= u'5' && fragment[5] == u'"') quoted = 6;
            if (quoted) {
                // Only a closing quote followed by the optional occurrence and the
                // link's final parenthesis ends an anchor. All earlier quotes and
                // parentheses belong to the writer's actual title or opening words.
                static const QRegularExpression endOfAnchor(QStringLiteral(R"pw("(?:\[[1-9][0-9]*\])?\))pw"));
                const auto end = endOfAnchor.matchView(fragment, quoted);
                if (end.hasMatch()) {
                    const auto content = fragment.left(end.capturedEnd());
                    if (!content.contains(u'\n') && !content.contains(QChar::ParagraphSeparator))
                        return i + int(end.capturedEnd()) - 1;
                }
                return -1;
            }
        }
        if (ch == u'(') ++depth;
        else if (ch == u')' && --depth == 0) return i;
    }
    return -1;
}
}

std::optional<ImageOptions> parseOptions(QStringView source)
{
    ImageOptions out;
    static const QRegularExpression dimensions(QStringLiteral("^([1-9][0-9]*)x([1-9][0-9]*)$"));
    static const QRegularExpression percentage(QStringLiteral("^([1-9][0-9]*)%$"));
    for (const auto value : source.split(u',')) {
        const auto token = value.trimmed().toString();
        if (token == "<" || token == "|" || token == ">") {
            if (out.explicitPosition) return {};
            out.explicitPosition = true;
            out.position = token == "|" ? Placement::Center : token == ">" ? Placement::Right : Placement::Left;
        } else if (token == "-" || token == "~") {
            if (out.explicitFlow) return {};
            out.explicitFlow = true;
            out.wrap = token == "~";
        } else {
            if (out.pixels.isValid() || out.percent) return {};
            const auto px = dimensions.match(token);
            const auto pct = percentage.match(token);
            if (px.hasMatch()) {
                out.pixels = QSize(px.captured(1).toInt(), px.captured(2).toInt());
                if (out.pixels.isEmpty()) return {};
            } else if (pct.hasMatch()) {
                out.percent = pct.captured(1).toInt();
                if (!out.percent) return {};
            } else return {};
        }
    }
    return out;
}

QString ImageOptions::notation() const
{
    QStringList parts;
    if (pixels.isValid()) parts << QStringLiteral("%1x%2").arg(pixels.width()).arg(pixels.height());
    else if (percent) parts << QString::number(percent) + u'%';
    if (explicitPosition || position != Placement::Left)
        parts << (position == Placement::Center ? QStringLiteral("|") : position == Placement::Right ? QStringLiteral(">") : QStringLiteral("<"));
    if (explicitFlow || wrap) parts << (wrap ? QStringLiteral("~") : QStringLiteral("-"));
    return parts.join(u',');
}

QSizeF ImageOptions::size(QSizeF intrinsic, qreal available) const
{
    if (pixels.isValid()) return pixels;
    if (intrinsic.isEmpty()) intrinsic = {180, 64};
    available = qMax<qreal>(1, available);
    const auto width = percent ? available * percent / 100. : qMin(available, intrinsic.width());
    return {width, intrinsic.height() * width / intrinsic.width()};
}

QList<Reference> parse(QStringView text)
{
    QList<Reference> refs;
    for (int start = 0; start < text.size(); ++start) {
        const auto mark = text[start];
        if ((mark != u'◖' && mark != u'●') || escaped(text, start)) continue;
        Reference ref;
        ref.start = start;
        if (mark == u'◖') {
            int close = start + 1;
            for (; close < text.size(); ++close) {
                if (text[close] == u'\n' || (text[close] == u'◖' && !escaped(text, close))) break;
                if (text[close] == u'◗' && !escaped(text, close)) break;
            }
            if (close == start + 1 || text.mid(close, 3) != u"◗ (") continue;
            const int end = closeAddress(text, close + 3);
            if (end <= close + 3) continue;
            ref.labelStart = start + 1;
            ref.labelEnd = close;
            ref.end = end + 1;
            ref.address = text.mid(close + 3, end - close - 3).toString();
        } else {
            if (text.mid(start, 2) != u"● ") continue;
            int first = start + 2;
            if (first < text.size() && text[first] == u'(') {
                const int close = text.indexOf(u") ", first + 1);
                if (close >= 0) {
                    const auto options = parseOptions(text.mid(first + 1, close - first - 1));
                    if (options) { ref.image = *options; first = close + 2; }
                }
            }
            int close = first;
            while (close < text.size() && text[close] != u'\n' && text.mid(close, 2) != u" ○") ++close;
            if (close <= first || text.mid(close, 2) != u" ○") continue;
            ref.kind = Kind::Image;
            ref.labelStart = start;
            ref.labelEnd = start + 1;
            ref.address = text.mid(first, close - first).toString();
            ref.end = close + 2;
        }
        refs.append(ref);
        start = ref.end - 1;
    }
    return refs;
}

QString plainText(QStringView source)
{
    QString out;
    int first = 0;
    for (const auto& ref : parse(source)) {
        out += source.mid(first, ref.start - first);
        if (ref.kind == Kind::Link) {
            out += PrettyText::analyze(source.mid(ref.labelStart, ref.labelEnd - ref.labelStart), false).words;
            out += QStringLiteral(" (") + ref.address + u')';
        } else out += u'[' + ref.address + u']';
        first = ref.end;
    }
    out += source.mid(first);
    return out;
}

QString link(QStringView markedLabel, QStringView address)
{
    // A literal backslash immediately before the closing half-circle would quote
    // the delimiter. Keep those backslashes visible immediately after the link.
    int end = int(markedLabel.size());
    while (end && markedLabel[end-1] == u'\\') --end;
    if (!end) return markedLabel.toString();
    return QStringLiteral("◖") + markedLabel.left(end).toString() + QStringLiteral("◗ (")
        + address.toString() + u')' + markedLabel.mid(end).toString();
}

QString picture(QStringView address, const ImageOptions& options)
{
    QString result = QStringLiteral("● ");
    auto list = options.notation();
    if (list.isEmpty() && address.startsWith(u'(')) {
        const auto close = address.indexOf(u") ");
        if (close > 0 && parseOptions(address.mid(1, close-1)))
            list = QStringLiteral("-"); // Distinguish a filename such as "(50%) cover.png" from size settings.
    }
    if (!list.isEmpty()) result += u'(' + list + QStringLiteral(") ");
    return result + address.toString() + QStringLiteral(" ○");
}

QUrl resolve(const QString& address, const QString& manuscript)
{
    if (address.startsWith("www.", Qt::CaseInsensitive)) return QUrl(QStringLiteral("https://") + address);
    if (!QDir::isAbsolutePath(address)) {
        const QUrl value(address);
        if (!value.scheme().isEmpty()) return value;
    }
    if (address.isEmpty() || (manuscript.isEmpty() && !QDir::isAbsolutePath(address))) return {};
    QString file = address, fragment;
    const auto hash = file.indexOf(u'#');
    const QDir base = QFileInfo(manuscript).absoluteDir();
    if (hash > 0 && !QFileInfo::exists(base.absoluteFilePath(file))) {
        fragment = file.mid(hash+1);
        file.truncate(hash);
    }
    auto target = QUrl::fromLocalFile(QDir::cleanPath(base.absoluteFilePath(file)));
    if (!fragment.isEmpty()) target.setFragment(fragment);
    return target;
}

QString relative(const QString& file, const QString& manuscript)
{
    return manuscript.isEmpty() ? QFileInfo(file).absoluteFilePath()
        : QFileInfo(manuscript).absoluteDir().relativeFilePath(QFileInfo(file).absoluteFilePath());
}

std::optional<Anchor> anchor(const QString& address)
{
    // Match the entire quoted title, including quotes or # signs in its wording.
    static const QRegularExpression pattern(QStringLiteral(R"PW(^(.*?)#(main|tit[1-5]|p)"(.+)"(?:\[([1-9][0-9]*)\])?$)PW"));
    const auto m = pattern.match(address);
    if (!m.hasMatch()) return {};
    Anchor result;
    result.file = m.captured(1);
    result.text = m.captured(3);
    const auto type = m.captured(2);
    result.level = type == "main" ? -1 : type == "p" ? 0 : type.right(1).toInt();
    result.occurrence = m.captured(4).isEmpty() ? 1 : m.captured(4).toInt();
    if (!result.occurrence) return {};
    return result;
}

QString Anchor::fragment() const
{
    const auto type = level < 0 ? QStringLiteral("main") : level > 0 ? QStringLiteral("tit%1").arg(level) : QStringLiteral("p");
    const auto occurrenceText = occurrence > 1 ? QStringLiteral("[%1]").arg(occurrence) : QString();
    return u'#' + type + u'"' + text + u'"' + occurrenceText;
}
}
