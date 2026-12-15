#include "formattables.h"
#include "documentformats.h"
#include "monoblock.h"
#include "monoblockexport.h"
#include "referenceformats.h"

#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>
#include <QTextDocument>
#include <QTextTable>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>
#include <algorithm>

namespace DocumentFormats {
namespace {
QString bookmarks(const QTextBlock &block)
{
    QString result;
    const auto format = block.blockFormat();
    const auto addresses = format.property(ReferenceFormats::BookmarkAddressesProperty).toMap();
    for (const auto &name : format.property(ReferenceFormats::BookmarksProperty).toStringList()) {
        // Readers use the ID. On import Pretty Writer also needs the
        // original wording and occurrence, which the ID cannot recover.
        result += QStringLiteral("<a id=\"%1\" data-pretty-address=\"%2\"></a>")
            .arg(name.toHtmlEscaped(), addresses.value(name).toString().toHtmlEscaped());
    }
    return result;
}

bool readBookmarks(const QString &line, QHash<QString, QString> &addresses)
{
    static const QRegularExpression marker(QStringLiteral(
        R"pw(<a id="(PW_[0-9a-f]{24})" data-pretty-address="[^"<]*"></a>)pw"));
    bool mainTitle = false;
    qsizetype start = 0;
    while (start < line.size() && line[start] == u'#') ++start;
    if (start && start < line.size() && line[start] == u' ') ++start;
    while (QStringView(line).mid(start).startsWith(u"<a id=\"PW_")) {
        const auto match = marker.match(line, start, QRegularExpression::NormalMatch,
                                        QRegularExpression::AnchorAtOffsetMatchOption);
        if (!match.hasMatch()) break;
        start = match.capturedEnd();
        QXmlStreamReader tag(match.captured());
        if (!tag.readNextStartElement()) continue;
        const auto address = tag.attributes().value("data-pretty-address").toString();
        // Accept exactly one in-manuscript address. A foreign attribute
        // must never turn a local jump into a file or website link.
        const auto target = InlineReferences::anchor(address);
        if (!target || !target->file.isEmpty() || target->fragment() != address
            || address.contains(u'\r') || address.contains(QChar::LineSeparator)) continue;
        const auto refs = InlineReferences::parse(InlineReferences::link(u"x", address));
        if (refs.size() != 1 || refs.first().address != address) continue;
        addresses.insert(u'#' + match.captured(1), address);
        if (target->level == -1 && line.startsWith("# ")) mainTitle = true;
    }
    return mainTitle;
}

QString restoreLinks(const QString &prose, const QHash<QString, QString> &addresses)
{
    QString result;
    qsizetype first = 0;
    for (const auto &ref : InlineReferences::parse(prose)) {
        const auto address = addresses.constFind(ref.address);
        if (ref.kind != InlineReferences::Kind::Link || address == addresses.cend()) continue;
        const auto end = ref.end - 1;
        result += QStringView(prose).mid(first, end - ref.address.size() - first);
        result += address.value();
        first = end;
    }
    return result + prose.mid(first);
}

QString destination(QString address)
{
    // A space or a parenthesis belongs to the address. Angle brackets
    // distinguish the whole address from a link title or closing mark.
    address.replace(u'\\', "%5C").replace(u'<', "%3C").replace(u'>', "%3E");
    address.replace(u'\t', "%09").replace(u'\r', "%0D").replace(u'\n', "%0A");
    if (address.contains(u'&')) {
        // Leave ordinary query strings alone. Prevent a Markdown reader
        // from turning part of a URL such as "&copy;" into a character.
        static const QRegularExpression entity(QStringLiteral("&(?=(?:[a-zA-Z0-9]+|#[xX]?[0-9a-fA-F]+);)"));
        address.replace(entity, QStringLiteral("\\&"));
    }
    if (address.contains(u' ') || address.contains(u'(') || address.contains(u')'))
        return u'<' + address + u'>';
    return address;
}

QString escaped(QStringView words, bool lineStart = false)
{
    QString text;
    text.reserve(words.size());
    bool number = lineStart;
    for (qsizetype i = 0; i < words.size(); ++i) {
        const auto ch = words[i];
        if (lineStart && i == 0 && (ch == u' ' || ch == u'\t')) {
            // Four spaces at the start of a line would turn prose into code.
            text += ch == u' ' ? "&#32;" : "&#9;";
        } else {
            if (QStringView(u"\\`*_[]!<>&~|#").contains(ch)
                || (lineStart && i == 0 && (ch == u'-' || ch == u'+'))
                || (number && i && (ch == u'.' || ch == u')')))
                text += u'\\';
            text += ch;
        }
        number = number && ch.isDigit();
    }
    return text;
}

QString emphasized(const QString &words, const QList<quint8> &styles, bool lineStart)
{
    QString text;
    for (qsizetype i = 0; i < words.size();) {
        const auto style = styles[i];
        qsizetype end = i + 1;
        while (end < words.size() && styles[end] == style) ++end;
        const auto run = QStringView(words).mid(i, end - i);
        const auto body = run.trimmed();
        if (i && !words[i - 1].isSpace() && !words[i].isSpace()
            && ((styles[i - 1] && style) || (style && !words[i].isLetterOrNumber())
                || (styles[i - 1] && !words[i - 1].isLetterOrNumber()))) {
            // Separate touching runs when the asterisks would combine or
            // punctuation inside a word would stop them acting as markers.
            text += "<!---->";
        }
        if (!style || body.isEmpty()) {
            text += escaped(run, lineStart && !i);
        } else {
            // CommonMark requires nonspace characters inside the markers.
            const auto leading = body.data() - run.data();
            const QString markers((style & PrettyText::Bold ? 2 : 0) + (style & PrettyText::Italic ? 1 : 0), u'*');
            text += escaped(run.left(leading), lineStart && !i);
            text += markers + escaped(body) + markers;
            text += run.mid(leading + body.size());
        }
        i = end;
    }
    return text;
}

class MarkdownWriter {
public:
    MarkdownWriter(const QString &path, const QString &manuscript)
        : folder_(QFileInfo(path).absoluteDir()), manuscript_(manuscript) {}

    QString paragraph(const QTextBlock &block)
    {
        const auto level = block.blockFormat().headingLevel();
        QString text;
        if (level) text = QString(level, u'#') + u' ';
        text += bookmarks(block);
        for (auto it = block.begin(); !it.atEnd();) {
            const auto first = it.fragment().charFormat();
            if (first.isImageFormat()) {
                text += picture(first.toImageFormat()).repeated(it.fragment().length());
                ++it;
                continue;
            }

            // Format each complete link label once, even when the words in
            // the label use different styles or the first letter is a target.
            const auto address = first.anchorHref();
            const auto start = first.intProperty(ReferenceFormats::LinkStartProperty);
            QString words;
            QList<quint8> styles;
            for (; !it.atEnd(); ++it) {
                const auto run = it.fragment();
                const auto format = run.charFormat();
                if (format.isImageFormat() || format.anchorHref() != address
                    || start != format.intProperty(ReferenceFormats::LinkStartProperty)) break;
                words += run.text();
                const int style = format.intProperty(ExplicitEmphasisProperty) | format.intProperty(RecordEmphasisProperty);
                styles.append(QList<quint8>(run.length(), quint8(style)));
            }
            const bool missing = first.boolProperty(ReferenceFormats::UnresolvedLinkProperty);
            const bool linked = !address.isEmpty() && !missing;
            const auto label = emphasized(words, styles, text.isEmpty() && !linked);
            if (missing)
                warnings_ << QObject::tr("Pretty Writer kept the link text but could not find %1 in the manuscript.").arg(address);
            if (linked) {
                const auto target = address.startsWith("www.", Qt::CaseInsensitive) ? "https://" + address : address;
                text += u'[' + label + "](" + destination(target) + u')';
            } else text += label;
        }
        return text;
    }

    QString notice()
    {
        warnings_.removeDuplicates();
        return warnings_.join(u'\n');
    }

private:
    QString picture(const QTextImageFormat &image)
    {
        const auto source = ReferenceFormats::imageSource(image);
        const auto location = image.hasProperty(ReferenceFormats::ImageResolvedProperty)
            ? QUrl(image.stringProperty(ReferenceFormats::ImageResolvedProperty))
            : InlineReferences::resolve(source, manuscript_);
        QString address;
        if (location.isLocalFile()) {
            if (image.boolProperty(ReferenceFormats::ImageUnavailableProperty))
                warnings_ << QObject::tr("Pretty Writer kept the link to %1 but could not load the picture.").arg(source);
            auto path = folder_.relativeFilePath(location.toLocalFile());
            if (QDir::isAbsolutePath(path)) {
                // A Windows drive can be unreachable by a relative path.
                address = location.toString(QUrl::FullyEncoded);
            } else {
                if (path.section(u'/', 0, 0).contains(u':')) path.prepend("./");
                QUrl relative;
                relative.setPath(path);
                if (location.hasFragment()) relative.setFragment(location.fragment());
                address = relative.toString().replace(u'&', "%26");
            }
        } else if (location.isEmpty() || location.scheme() == "unavailable") {
            // An untitled manuscript has no folder for a relative address.
            // Never let the Markdown reader pick a namesake beside the copy.
            warnings_ << QObject::tr("Pretty Writer could not locate %1 and put a label in place of the picture.").arg(source);
            return escaped(QObject::tr("[Image unavailable: %1]").arg(source));
        } else {
            address = source.startsWith("www.", Qt::CaseInsensitive) ? "https://" + source : source;
        }
        return "![image](" + destination(address) + u')';
    }

    const QDir folder_;
    const QString manuscript_;
    QStringList warnings_;
};
}

QString tableMarkdown(const QTextDocument &document, const QString &destination,
                      const QString &manuscript, QString *notice)
{
    MarkdownWriter writer(destination, manuscript);
    QStringList parts;
    QStringList code;
    for (const auto &element : documentElements(document)) {
        const auto block = element.paragraph;
        if (block.isValid() && block.blockFormat().hasProperty(DividerStyleProperty)) {
            QString html;
            QXmlStreamWriter xml(&html);
            writeHtmlDivider(xml, PrettyText::DividerStyle(block.blockFormat().intProperty(DividerStyleProperty)));
            xml.writeEndDocument();
            parts.append(html.trimmed());
            continue;
        }
        if (block.isValid() && MonoblockExport::isCode(block.blockFormat())) {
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
            // A text grid cannot hold HTML. Put any destinations in its
            // cells immediately before the fence, leaving the grid intact.
            QString targets;
            for (auto cell = element.table->firstCursorPosition().block();
                 cell.isValid() && cell.position() <= element.table->lastPosition(); cell = cell.next())
                targets += bookmarks(cell);
            if (!targets.isEmpty()) parts.append(targets);
            const auto lines = element.table->format().property(TableSourceProperty).toStringList();
            parts.append(QStringLiteral("```text\n") + lines.join(u'\n') + QStringLiteral("\n```"));
        } else {
            parts.append(writer.paragraph(block));
        }
    }
    if (notice) *notice = writer.notice();
    return parts.join(QStringLiteral("\n\n")) + u'\n';
}

QString fromMarkdown(const QString &text, const QString &sourcePath)
{
    // CommonMark fenced blocks keep the grid's explicit spaces, borders and
    // individual lines, including a one-column table or an empty cell.
    const auto lines = text.split(u'\n');
    QStringList result, prose;
    QHash<QString, QString> addresses;
    QList<qsizetype> linkedProse;
    auto flush = [&](bool boundary, bool mainTitle = false) {
        if (prose.isEmpty()) return;
        QTextDocument chunk;
        const QString content = prose.join(u'\n');
        if (!boundary || !content.trimmed().isEmpty()) {
            chunk.setMarkdown(content);
            chunk.setBaseUrl(QUrl::fromLocalFile(QFileInfo(sourcePath).absoluteFilePath()));
            if (mainTitle) {
                QTextCursor heading(&chunk);
                auto format = heading.blockFormat();
                format.setProperty(MainTitleProperty, true);
                heading.setBlockFormat(format);
            }
            if (content.contains("#PW_")) linkedProse.append(result.size());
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
        const bool mainTitle = readBookmarks(lines[i], addresses);
        if (mainTitle) flush(true);
        prose.append(lines[i]);
        if (mainTitle) flush(true, true);
    }
    flush(!result.isEmpty());
    // A link may precede its target. Wait until we know all destinations
    // and change only prose, never the literal contents of a fenced block.
    for (auto index : linkedProse)
        result[index] = restoreLinks(result[index], addresses);
    return result.join(u'\n');
}
}
