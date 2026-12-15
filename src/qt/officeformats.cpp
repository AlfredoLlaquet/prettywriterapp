#include "documentformats.h"
#include "referenceformats.h"
#include "officemedia.h"
#include <tuple>
#include <QDir>
#include <QUrl>
#include <climits>
#include "monoblockexport.h"
#include "formattables.h"
#include "officetables.h"
#include "prettytext.h"
#include <QXmlStreamReader>
#include <QBuffer>
#include <QDomDocument>
#include <QtEndian>
#include <cstring>
#include <QFile>
#include <QHash>
#include <QRegularExpression>
#include <QSet>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextTable>
#include <QXmlStreamWriter>
#include <archive.h>
#include <archive_entry.h>

namespace DocumentFormats {
// QDomDocument on Qt 6.4 discards whitespace-only nodes, including a space
// between adjacent emphasized words and w:t elements with xml:space="preserve".
bool readFormattedXml(const QByteArray& data, QDomDocument& doc)
{
    QXmlStreamReader reader(data);
    reader.setNamespaceProcessing(false);
    QDomNode parent = doc;
    while (!reader.atEnd()) {
        switch (reader.readNext()) {
        case QXmlStreamReader::StartElement: {
            auto element = doc.createElement(reader.qualifiedName().toString());
            if (parent.isNull())
                parent = doc;
            for (const auto& a : reader.attributes())
                element.setAttribute(a.qualifiedName().toString(), a.value().toString());
            parent = parent.appendChild(element);
            break;
        }
        case QXmlStreamReader::EndElement:
            parent = parent.parentNode();
            break;
        case QXmlStreamReader::Characters:
            if (!parent.isNull() && !parent.isDocument())
                parent.appendChild(doc.createTextNode(reader.text().toString()));
            break;
        default: break;
        }
    }
    return !reader.hasError() && !doc.documentElement().isNull();
}

namespace {
using Parts = QMap<QString, QByteArray>;
const QString wordNs = QStringLiteral("http://schemas.openxmlformats.org/wordprocessingml/2006/main");

Parts readParts(QFile &input, const QSet<QString> &wanted, qint64 &total, QString *error)
{
    if (!input.seek(0)) { *error = input.errorString(); return {}; }
    std::unique_ptr<archive, decltype(&archive_read_free)> zip(archive_read_new(), archive_read_free);
    archive_read_support_format_zip(zip.get());
    if (archive_read_open_fd(zip.get(), input.handle(), 65536) != ARCHIVE_OK) {
        *error = QObject::tr("Invalid Office archive."); return {};
    }
    Parts parts;
    archive_entry *entry;
    int status;
    while ((status = archive_read_next_header(zip.get(), &entry)) == ARCHIVE_OK) {
        const auto name = QString::fromUtf8(archive_entry_pathname(entry));
        if (!wanted.contains(name)) continue;
        QByteArray data;
        char buffer[32768];
        la_ssize_t count;
        while ((count = archive_read_data(zip.get(), buffer, sizeof(buffer))) > 0) {
            total += count;
            if (total > 128LL * 1024 * 1024) {
                *error = QObject::tr("The Office document exceeds the 128 MiB import limit.");
                return parts;
            }
            data.append(buffer, count);
        }
        if (count < 0) {
            *error = QObject::tr("A compressed Office document part could not be read.");
            continue;
        }
        parts.insert(name, data);
    }
    if (status != ARCHIVE_EOF) *error = QObject::tr("The Office archive is incomplete.");
    return parts;
}

// The ODF type detector in LibreOffice needs a conventional seekable ZIP.
// libarchive emits streaming data descriptors. Its central directory already
// contains the finalized checksums and sizes for building ordinary local headers.
bool finishOdtZip(QIODevice *output, const QByteArray &zip)
{
    constexpr int endSize = 22, centralSize = 46, localSize = 30;
    if (zip.size() < endSize) return false;
    auto end = zip.right(endSize);
    if (!end.startsWith("PK\005\006")) return false;
    const auto u32 = [](const char *p) { return qFromLittleEndian<quint32>(p); };
    const auto u16 = [](const char *p) { return qFromLittleEndian<quint16>(p); };
    const qint64 directoryAt = u32(end.constData() + 16);
    const qint64 directoryBytes = u32(end.constData() + 12);
    if (directoryAt + directoryBytes != zip.size() - endSize) return false;
    auto directory = zip.mid(directoryAt, directoryBytes);
    qsizetype pos = 0;
    while (pos < directory.size()) {
        if (directory.size() - pos < centralSize) return false;
        char *entry = directory.data() + pos;
        if (std::memcmp(entry, "PK\001\002", 4)) return false;
        const qint64 offset = u32(entry + 42), compressed = u32(entry + 20);
        if (offset + localSize > directoryAt) return false;
        const char *local = zip.constData() + offset;
        if (std::memcmp(local, "PK\003\004", 4)) return false;
        const auto headerSize = localSize + u16(local + 26) + u16(local + 28);
        if (offset + headerSize + compressed > directoryAt) return false;
        auto header = zip.mid(offset, headerSize);
        std::memcpy(header.data() + 14, entry + 16, 12);
        const auto flags = quint16(u16(entry + 8) & ~0x0008);
        qToLittleEndian(flags, header.data() + 6);
        qToLittleEndian(flags, entry + 8);
        qToLittleEndian(quint32(output->pos()), entry + 42);
        if (output->write(header) != header.size() ||
            output->write(local + headerSize, compressed) != compressed) return false;
        pos += centralSize + u16(entry + 28) + u16(entry + 30) + u16(entry + 32);
    }
    qToLittleEndian(quint32(output->pos()), end.data() + 16);
    return pos == directory.size() && output->write(directory) == directory.size() &&
           output->write(end) == end.size();
}

bool writeParts(QIODevice *output, const Parts &parts, QString *error)
{
    std::unique_ptr<archive, decltype(&archive_write_free)> zip(archive_write_new(), archive_write_free);
    archive_write_set_format_zip(zip.get());
    archive_write_set_bytes_per_block(zip.get(), 0);
    auto write = [](archive *, void *device, const void *data, size_t size) -> la_ssize_t {
        return static_cast<QIODevice *>(device)->write(static_cast<const char *>(data), size);
    };
    const bool odt = parts.contains("mimetype");
    QBuffer packed;
    if (odt) packed.open(QIODevice::WriteOnly);
    bool ok = archive_write_open(zip.get(), odt ? &packed : output, nullptr, write, nullptr) == ARCHIVE_OK;
    auto names = parts.keys();
    if (names.removeOne("mimetype")) names.prepend("mimetype");
    for (const auto &name : names) {
        if (!ok) break;
        const auto it = parts.constFind(name);
        if (name == "mimetype") archive_write_zip_set_compression_store(zip.get());
        else archive_write_zip_set_compression_deflate(zip.get());
        std::unique_ptr<archive_entry, decltype(&archive_entry_free)> entry(archive_entry_new(), archive_entry_free);
        archive_entry_set_pathname(entry.get(), it.key().toUtf8().constData());
        archive_entry_set_filetype(entry.get(), AE_IFREG);
        archive_entry_set_perm(entry.get(), 0644);
        archive_entry_set_size(entry.get(), it.value().size());
        ok = archive_write_header(zip.get(), entry.get()) == ARCHIVE_OK &&
            archive_write_data(zip.get(), it.value().constData(), it.value().size()) == it.value().size();
    }
    ok = archive_write_close(zip.get()) == ARCHIVE_OK && ok;
    if (ok && odt) ok = finishOdtZip(output, packed.data());
    if (!ok) *error = QObject::tr("Could not write the Office archive.");
    return ok;
}

using OfficeXml::attr;
using OfficeXml::child;
using OfficeXml::local;

int wordHeadingLevel(const QDomElement &outline)
{
    bool ok;
    const int level = attr(outline, "val").toInt(&ok);
    return ok && level >= 0 && level < 9 ? level + 1 : 0;
}

void visit(const QDomElement &node, const std::function<void(const QDomElement &)> &fn)
{
    if (node.isNull()) return;
    fn(node);
    for (auto e = node.firstChildElement(); !e.isNull(); e = e.nextSiblingElement()) visit(e, fn);
}

QDomDocument parse(const QByteArray &data, QString *error)
{
    QDomDocument doc;
    if (!data.isEmpty() && !readFormattedXml(data, doc)) *error = QObject::tr("Invalid XML in the Office document.");
    return doc;
}

struct OfficeStyles {
    QHash<QString,QString> relationships;
    QHash<QString,QString> embeddedPictures, linkedPictures, extractedPictures;
    Parts assets;
    QString inputPath;
    int picturesSaved = 0, picturesMissing = 0;
    OfficeXml::OdtStyles tableStyles, pictureStyles;
    QHash<QString, int> heading;
    QSet<QString> italics, boldStyles, bulletLists;
    QHash<QString, PrettyText::DividerStyle> ruleStyles;
    QHash<QString, QString> listDefinitions;
    QHash<QString, QString> parents;
    QSet<QString> plainWeight, plainSlant;
    QHash<QString, int> counters;
};

// A generated Crumb record style describes its header or title, which the
// writing view supplies independently of explicit Pretty Text emphasis.
bool recordStyle(const QString& name)
{
    return name == "CrumbRecordHeader" || name == "CrumbRecordTitle";
}

void applyCharacterStyle(QString name, const OfficeStyles& styles, bool& italic, bool& bold)
{
    QSet<QString> seen;
    bool foundBold = false, foundItalic = false;
    while (!name.isEmpty() && !seen.contains(name) && !recordStyle(name)) {
        seen.insert(name);
        if (!foundBold && (styles.boldStyles.contains(name) || styles.plainWeight.contains(name))) {
            foundBold = true;
            bold = styles.boldStyles.contains(name);
        }
        if (!foundItalic && (styles.italics.contains(name) || styles.plainSlant.contains(name))) {
            foundItalic = true;
            italic = styles.italics.contains(name);
        }
        name = styles.parents.value(name);
    }
}

bool enabledWordProperty(const QDomElement& element)
{
    const auto value = attr(element, "val").toLower();
    return value != "0" && value != "false" && value != "off";
}

// Part names only select bytes inside the archive. They are never used as
// filenames on the receiving computer.
QString picturePart(const QString &address, bool odt)
{
    const QUrl url(address);
    if (!url.isRelative() || !url.host().isEmpty() || url.path().isEmpty()) return {};
    QString part = url.path();
    if (part.startsWith(u'/')) part.remove(0, 1);
    else if (!odt) part.prepend("word/");
    part = QDir::cleanPath(part);
    if (part == ".." || part.startsWith("../")) return {};
    return part;
}

QString linkedPicture(const QString &address, const QString &archive, bool odt)
{
    if (address.isEmpty()) return {};
    const QUrl url(address);
    if (!url.isRelative() || address.startsWith("www.", Qt::CaseInsensitive)) return address;
    // In OpenDocument the first ".." leaves the package. Word's external
    // relationships already start in the folder containing the document.
    const QFileInfo source(archive);
    const auto base = odt ? QDir(source.absoluteFilePath()) : source.absoluteDir();
    return QDir::cleanPath(base.absoluteFilePath(url.path()));
}

QString extractPicture(OfficeStyles &styles, const QString &part)
{
    if (part.isEmpty()) return {};
    if (!styles.extractedPictures.contains(part))
        styles.extractedPictures.insert(part, OfficeMedia::extract(styles.inputPath, styles.assets.value(part)));
    return styles.extractedPictures.value(part);
}

QString pictureAddress(const QDomElement &image, OfficeStyles &styles, bool odt)
{
    // The writer's old address may point to a different file on this computer.
    // Only an explicit external link can refer outside the archive.
    QString file;
    if (odt) {
        const auto binary = child(image, "binary-data");
        if (!binary.isNull()) {
            file = OfficeMedia::extract(styles.inputPath, QByteArray::fromBase64(binary.text().toLatin1()));
        } else {
            const auto href = attr(image, "href");
            const auto part = picturePart(href, true);
            if (part.isEmpty()) return linkedPicture(href, styles.inputPath, true);
            file = extractPicture(styles, part);
        }
    } else {
        const auto id = attr(image, "embed");
        if (id.isEmpty()) return linkedPicture(styles.linkedPictures.value(attr(image, "link")), styles.inputPath, false);
        file = extractPicture(styles, styles.embeddedPictures.value(id));
    }
    if (!file.isEmpty()) ++styles.picturesSaved;
    return file;
}

QString pictureOptions(const QDomElement &node, const OfficeStyles &styles, bool odt)
{
    if (node.hasAttribute("pw:options")) return node.attribute("pw:options");

    InlineReferences::ImageOptions options;
    QString alignment;
    QSizeF size;
    if (odt) {
        const auto style = attr(node, "style-name");
        const auto property = [&](const QString &name) {
            return OfficeXml::odtProperty(styles.pictureStyles, style, "graphic-properties", name);
        };
        size = {OfficeXml::points(attr(node, "width")) / 0.75, OfficeXml::points(attr(node, "height")) / 0.75};
        alignment = property("horizontal-pos");
        const auto wrap = property("wrap");
        options.wrap = attr(node, "anchor-type") != "as-char" && !wrap.isEmpty() && wrap != "none" && wrap != "run-through";
    } else {
        visit(node, [&](const QDomElement &element) {
            const auto tag = local(element);
            if (tag == "extent")
                size = {attr(element, "cx").toDouble() / 9525., attr(element, "cy").toDouble() / 9525.};
            if (tag == "positionH") alignment = child(element, "align").text();
            if (tag == "wrapSquare" || tag == "wrapTight" || tag == "wrapThrough") options.wrap = true;
        });
    }
    if (!size.isEmpty() && size.width() < INT_MAX && size.height() < INT_MAX && !size.toSize().isEmpty())
        options.pixels = size.toSize();
    if (alignment == "center") options.position = InlineReferences::Placement::Center;
    if (alignment == "right") options.position = InlineReferences::Placement::Right;
    return options.notation();
}

void readOfficeImage(const QDomElement &node, QTextCursor &cursor, OfficeStyles &styles, bool odt)
{
    QDomElement image;
    visit(node, [&](const QDomElement &element) {
        if (image.isNull() && local(element) == (odt ? "image" : "blip")) image = element;
    });
    if (image.isNull() && !node.hasAttribute("pw:address")) return;
    auto address = pictureAddress(image, styles, odt);
    if (address.isEmpty()) {
        // A non-file address keeps the placeholder unavailable even after a
        // Save As next to a different picture with the same original name.
        address = QStringLiteral("Unavailable: picture %1").arg(++styles.picturesMissing);
    } else if (address.contains(" ○") || address.contains(u'\n') || address.contains(u'\r')
               || address.contains(QChar::ParagraphSeparator) || address.contains(QChar::LineSeparator)) {
        const auto url = QDir::isAbsolutePath(address) ? QUrl::fromLocalFile(address) : QUrl(address);
        address = url.toString(QUrl::FullyEncoded);
    }
    QTextImageFormat img;
    img.setName(address);
    img.setProperty(ReferenceFormats::ImageOptionsProperty, pictureOptions(node, styles, odt));
    cursor.insertImage(img);
}

void wordText(const QDomElement& p, QTextCursor& cursor, OfficeStyles& styles, bool italic = false,
              bool bold = false, bool inCell = false, QString link = {}, bool bare = true)
{
    const auto tag = local(p);
    if (tag == "del" || tag == "pPr" || tag == "instrText") return;
    if (tag == "drawing") { readOfficeImage(p,cursor,styles,false); return; }
    if (tag == "hyperlink") {
        link = p.attribute("pw:address");
        if (link.isEmpty()) link = styles.relationships.value(attr(p,"id"));
        if (link.isEmpty() && p.hasAttribute("w:anchor")) link = u'#'+attr(p,"anchor");
        bare = p.attribute("pw:bare","1") == "1";
    }
    if (tag == "r") {
        const auto properties = child(p, "rPr");
        applyCharacterStyle(attr(child(properties, "rStyle"), "val"), styles, italic, bold);
        const auto i = child(properties, "i");
        const auto b = child(properties, "b");
        if (!b.isNull()) bold = enabledWordProperty(b);
        if (!i.isNull()) italic = enabledWordProperty(i);
    }
    QTextCharFormat fmt;
    if (!link.isEmpty()) { fmt.setAnchor(true); fmt.setAnchorHref(link); fmt.setProperty(ReferenceFormats::BareLinkProperty,bare); }
    fmt.setFontItalic(italic);
    fmt.setFontWeight(bold ? QFont::Bold : QFont::Normal);
    if (tag == "t") { cursor.insertText(p.text(), fmt); return; }
    if (tag == "tab" || tag == "br" || tag == "cr") {
        cursor.insertText(QString(tag == "tab" ? u'\t' : inCell ? u'\u2028' : u' '), fmt);
        return;
    }
    for (auto e = p.firstChildElement(); !e.isNull(); e = e.nextSiblingElement())
        wordText(e, cursor, styles, italic, bold, inCell, link, bare);
}

void odtText(const QDomElement& parent, QTextCursor& cursor, OfficeStyles& styles, bool italic = false,
    bool bold = false, bool inCell = false, QString link = {}, bool bare = true)
{
    if (local(parent) == "a") {
        link = parent.attribute("pw:address",attr(parent,"href"));
        bare = parent.attribute("pw:bare","1") == "1";
    }
    if (local(parent) == "span")
        applyCharacterStyle(attr(parent, "style-name"), styles, italic, bold);
    QTextCharFormat fmt;
    if (!link.isEmpty()) { fmt.setAnchor(true); fmt.setAnchorHref(link); fmt.setProperty(ReferenceFormats::BareLinkProperty,bare); }
    fmt.setFontItalic(italic);
    fmt.setFontWeight(bold ? QFont::Bold : QFont::Normal);
    for (auto n = parent.firstChild(); !n.isNull(); n = n.nextSibling()) {
        if (n.isText()) { cursor.insertText(n.nodeValue(), fmt); continue; }
        const auto e = n.toElement();
        const auto tag = local(e);
        if (tag == "s") cursor.insertText(QString(qBound(1, attr(e,"c").toInt(), 65536), u' '), fmt);
        else if (tag == "tab" || tag == "line-break") cursor.insertText(QString(tag == "tab" ? u'\t' : inCell ? u'\u2028' : u' '), fmt);
        else if (tag == "frame") readOfficeImage(e,cursor,styles,true);
        else if (tag != "annotation" && tag != "note")
            odtText(e, cursor, styles, italic, bold, inCell, link, bare);
    }
}

void paragraphs(const QDomElement &node, bool odt, OfficeStyles &styles, QTextCursor &cursor, bool &first,
                const QString &odtPrefix = {}, bool inCell = false)
{
    const auto tag = local(node);
    if (!inCell && tag == (odt ? "table" : "tbl")) {
        const auto readCell = [&](const QDomElement &cell) {
            QTextDocument doc;
            QTextCursor text(&doc);
            bool start = true;
            paragraphs(cell, odt, styles, text, start, {}, true);
            return joinCellParagraphs(fromRichText(doc).replace(QChar::LineSeparator, u'\n').split(u'\n'));
        };
        if (const auto table = OfficeTables::read(node, odt, styles.tableStyles, readCell)) {
            const auto grid = table->render();
            for (const auto &line : grid.lines) {
                if (!first) cursor.insertBlock(QTextBlockFormat(), QTextCharFormat());
                first = false;
                auto native = cursor.blockFormat();
                native.setProperty(NativeTableLineProperty, true);
                cursor.setBlockFormat(native);
                cursor.insertText(line, QTextCharFormat());
            }
            return;
        }
    }
    if (tag == "list" && odt) {
        int number = 0;
        const QString style = attr(node, "style-name");
        for (auto item = node.firstChildElement(); !item.isNull(); item = item.nextSiblingElement()) {
            if (local(item) != "list-item") continue;
            const QString prefix = styles.bulletLists.contains(style) ? QStringLiteral("* ") : QString::number(++number) + ". ";
            bool firstChild = true;
            for (auto p = item.firstChildElement(); !p.isNull(); p = p.nextSiblingElement()) {
                paragraphs(p, odt, styles, cursor, first, firstChild ? prefix : QString(), inCell);
                firstChild = false;
            }
        }
        return;
    }
    if (tag != "p" && !(odt && tag == "h")) {
        if (tag == "del" || tag == "annotation" || tag == "note") return;
        for (auto e = node.firstChildElement(); !e.isNull(); e = e.nextSiblingElement())
            paragraphs(e, odt, styles, cursor, first, {}, inCell);
        return;
    }
    if (!first) cursor.insertBlock();
    first = false;
    QTextBlockFormat fmt;
    QString prefix = odtPrefix;
    bool border = false;
    auto divider = PrettyText::DividerStyle::Fine;
    if (odt) {
        int level = attr(node, "outline-level").toInt();
        if (!level) level = styles.heading.value(attr(node, "style-name"));
        if (attr(node, "style-name") == "CrumbMainTitle")
            fmt.setProperty(MainTitleProperty, true);
        border = styles.ruleStyles.contains(attr(node, "style-name"));
        divider = styles.ruleStyles.value(attr(node, "style-name"), PrettyText::DividerStyle::Fine);
        fmt.setHeadingLevel(qBound(0, level, 6));
    } else {
        const auto properties = child(node, "pPr");
        const QString style = attr(child(properties, "pStyle"), "val");
        if (style == "Title")
            fmt.setProperty(MainTitleProperty, true);
        const auto bottom = child(child(properties, "pBdr"), "bottom");
        border = !bottom.isNull() && attr(bottom, "val") != "nil" && attr(bottom, "val") != "none";
        if (attr(bottom, "val") == "double") divider = PrettyText::DividerStyle::Double;
        else if (attr(bottom, "val") == "thick" || attr(bottom, "sz").toInt() >= 12)
            divider = PrettyText::DividerStyle::Thick;
        int heading = styles.heading.value(style);
        if (!styles.heading.contains(style) && style.compare("Title", Qt::CaseInsensitive) == 0) heading = 1;
        static const QRegularExpression levelPattern("^Heading\\s*([1-9])$", QRegularExpression::CaseInsensitiveOption);
        const auto match = levelPattern.match(style);
        if (!styles.heading.contains(style) && match.hasMatch()) heading = match.captured(1).toInt();
        const auto outline = child(properties, "outlineLvl");
        if (!outline.isNull()) heading = wordHeadingLevel(outline);
        fmt.setHeadingLevel(qBound(0, heading, 6));
        const auto num = child(properties, "numPr");
        if (!num.isNull()) {
            const QString id = attr(child(num, "numId"), "val"), level = attr(child(num, "ilvl"), "val");
            if (id != "0") {
                const QString key = id + "/" + level;
                prefix = styles.bulletLists.contains(styles.listDefinitions.value(id) + "/" + level)
                    ? QStringLiteral("* ") : QString::number(++styles.counters[key]) + ". ";
            }
        }
    }
    if (!inCell) {
        const auto style = odt ? attr(node, "style-name") : attr(child(child(node, "pPr"), "pStyle"), "val");
        MonoblockExport::readOfficeStyle(fmt, style);
    }
    if (inCell) {
        fmt.setHeadingLevel(0);
        fmt.clearProperty(MainTitleProperty);
        border = false;
    }
    cursor.setBlockFormat(fmt);
    if (!prefix.isEmpty()) cursor.insertText(prefix, QTextCharFormat());
    if (odt) odtText(node, cursor, styles, false, false, inCell);
    else wordText(node, cursor, styles, false, false, inCell);
    if (border && cursor.block().text().trimmed().isEmpty()) {
        fmt.setProperty(DividerStyleProperty, int(divider));
        fmt.setProperty(QTextFormat::BlockTrailingHorizontalRulerWidth,
            QVariant::fromValue(QTextLength(QTextLength::PercentageLength, 100)));
        cursor.setBlockFormat(fmt);
    }
}

void property(QXmlStreamWriter &xml, const QString &tag, const QString &value)
{
    xml.writeEmptyElement("w:" + tag);
    xml.writeAttribute("w:val", value);
}
}

QString fromOffice(const QString &path, bool odt, QString *error, QString *pictureNotice)
{
    if (pictureNotice) pictureNotice->clear();
    QFile input(path);
    if (!input.open(QIODevice::ReadOnly)) { *error = input.errorString(); return {}; }
    const QString content = odt ? "content.xml" : "word/document.xml";
    qint64 total = 0;
    const auto parts = readParts(input, {content, "styles.xml", "word/styles.xml", "word/numbering.xml",
                                        "word/_rels/document.xml.rels"}, total, error);
    if (!error->isEmpty()) return {};
    if (!parts.contains(content)) { *error = QObject::tr("This archive does not contain the selected Office document format."); return {}; }
    const auto doc = parse(parts.value(content), error);
    const auto stylesDoc = parse(parts.value(odt ? "styles.xml" : "word/styles.xml"), error);
    const auto numbers = parse(parts.value("word/numbering.xml"), error);
    if (!error->isEmpty()) return {};
    OfficeStyles styles;
    styles.inputPath = path;
    QSet<QString> pictureParts;
    const auto relations = parse(parts.value("word/_rels/document.xml.rels"),error);
    if (!error->isEmpty()) return {};
    visit(relations.documentElement(),[&](const QDomElement& e) {
        if (local(e) != "Relationship") return;
        const auto id = attr(e, "Id"), target = attr(e, "Target");
        styles.relationships.insert(id, target);
        if (!attr(e, "Type").endsWith("/image") || id.isEmpty()) return;
        if (attr(e, "TargetMode") == "External") styles.linkedPictures.insert(id, target);
        else {
            const auto part = picturePart(target, false);
            styles.embeddedPictures.insert(id, part);
            pictureParts.insert(part);
        }
    });
    if (odt) visit(doc.documentElement(), [&](const QDomElement &e) {
        if (local(e) == "image") pictureParts.insert(picturePart(attr(e, "href"), true));
    });
    pictureParts.remove(QString());
    if (!pictureParts.isEmpty()) {
        // A bad or missing picture must not prevent the writer from opening
        // the text. Each drawing without readable bytes gets a placeholder.
        QString pictureError;
        styles.assets = readParts(input, pictureParts, total, &pictureError);
    }
    auto style = [&](const QDomElement &e) {
        const auto tag = local(e);
        if (tag == "style") {
            if (odt) {
                const QString name = attr(e, "name");
                const auto family = attr(e, "family");
                if (family == "table-column" || family == "table-cell")
                    styles.tableStyles.insert(name, e);
                if (family == "graphic") styles.pictureStyles.insert(name, e);
                const auto properties = child(e, "text-properties");
                const auto weight = attr(properties, "font-weight");
                const auto slant = attr(properties, "font-style");
                if (!weight.isEmpty())
                    (weight == "bold" || weight.toInt() >= 700 ? styles.boldStyles : styles.plainWeight).insert(name);
                if (!slant.isEmpty())
                    (slant == "italic" || slant == "oblique" ? styles.italics : styles.plainSlant).insert(name);
                styles.parents.insert(name, attr(e, "parent-style-name"));
                const auto border = attr(child(e, "paragraph-properties"), "border-bottom");
                if (!border.isEmpty() && border != "none") {
                    const auto width = border.section(u' ', 0, 0);
                    const bool thick = width.endsWith("pt") && width.chopped(2).toDouble() >= 1.5;
                    styles.ruleStyles.insert(name, border.contains("double") ? PrettyText::DividerStyle::Double
                        : thick ? PrettyText::DividerStyle::Thick : PrettyText::DividerStyle::Fine);
                }
                const auto level = attr(e, "default-outline-level").toInt();
                if (level) styles.heading[name] = level;
            } else {
                const auto id = attr(e, "styleId");
                const auto props = child(e, "rPr");
                const auto weight = child(props, "b"), slant = child(props, "i");
                if (!weight.isNull())
                    (enabledWordProperty(weight) ? styles.boldStyles : styles.plainWeight).insert(id);
                if (!slant.isNull())
                    (enabledWordProperty(slant) ? styles.italics : styles.plainSlant).insert(id);
                styles.parents.insert(id, attr(child(e, "basedOn"), "val"));
                const auto outline = child(child(e, "pPr"), "outlineLvl");
                if (!outline.isNull()) styles.heading[attr(e, "styleId")] = wordHeadingLevel(outline);
            }
        } else if (tag == "list-style" && !child(e, "list-level-style-bullet").isNull()) styles.bulletLists.insert(attr(e, "name"));
        else if (tag == "num") styles.listDefinitions[attr(e, "numId")] = attr(child(e, "abstractNumId"), "val");
        else if (tag == "abstractNum") {
            for (auto level = e.firstChildElement(); !level.isNull(); level = level.nextSiblingElement())
                if (attr(child(level, "numFmt"), "val") == "bullet") styles.bulletLists.insert(attr(e, "abstractNumId") + "/" + attr(level, "ilvl"));
        }
    };
    visit(stylesDoc.documentElement(), style);
    visit(numbers.documentElement(), style);
    if (odt) visit(child(doc.documentElement(), "automatic-styles"), style);
    const auto body = child(doc.documentElement(), "body");
    if (body.isNull()) { *error = QObject::tr("The document body is missing."); return {}; }
    QTextDocument result;
    QTextCursor cursor(&result);
    bool first = true;
    paragraphs(body, odt, styles, cursor, first);
    if (pictureNotice) {
        const auto folder = QDir::toNativeSeparators(OfficeMedia::pictureFolder(path));
        QStringList notices;
        if (styles.picturesMissing)
            notices << QObject::tr("Pretty Writer could not import all the pictures. Placeholders mark the missing ones. "
                                   "Import an intact copy of the original document in a folder where you can save files.");
        if (styles.picturesSaved)
            notices << QObject::tr("Keep the following folder in place so Pretty Writer can find your pictures.\n%1").arg(folder);
        *pictureNotice = notices.join(u'\n');
    }
    return fromRichText(result);
}

bool writeDocx(QIODevice *target, const QTextDocument &document, QString *error)
{
    OfficeMedia::Writer media(document,false);
    int bookmarkId = 0;
    QByteArray content;
    QXmlStreamWriter xml(&content);
    xml.writeStartDocument();
    xml.writeStartElement("w:document");
    xml.writeNamespace(wordNs, "w");
    media.namespaces(xml);
    xml.writeStartElement("w:body");
    QMap<QString, QString> codeStyles;
    QString titleFamily = document.defaultFont().family();
    auto writeFamily = [](QXmlStreamWriter &writer, const QString &family) {
        writer.writeEmptyElement("w:rFonts");
        for (const auto *attribute : {"w:ascii", "w:hAnsi", "w:eastAsia", "w:cs"})
            writer.writeAttribute(attribute, family);
    };
    auto writeParagraph = [&](const QTextBlock &block) {
        xml.writeStartElement("w:p");
        const auto paragraph = block.blockFormat();
        const int level = paragraph.headingLevel();
        const auto paragraphFont = block.charFormat().font().resolve(document.defaultFont());
        xml.writeStartElement("w:pPr");
        if (MonoblockExport::isCode(paragraph)) {
            const auto code = MonoblockExport::officeStyle(paragraph);
            codeStyles.insert(code, paragraphFont.family());
            property(xml, "pStyle", code);
        }
        if (level) {
            titleFamily = paragraphFont.family();
            property(xml, "pStyle", paragraph.boolProperty(MainTitleProperty)
                ? QStringLiteral("Title") : "Heading" + QString::number(level));
        }
        if (paragraph.hasProperty(QTextFormat::BlockTrailingHorizontalRulerWidth)) {
            xml.writeStartElement("w:pBdr");
            // Word joins equal paragraph borders. "between" keeps stacked
            // Pretty Text rules visible as separate lines.
            for (const auto* edge : {"w:bottom", "w:between"}) {
                xml.writeEmptyElement(edge);
                const auto style = PrettyText::DividerStyle(paragraph.intProperty(DividerStyleProperty));
                xml.writeAttribute("w:val", style == PrettyText::DividerStyle::Double ? "double" : "single");
                xml.writeAttribute("w:sz", style == PrettyText::DividerStyle::Thick ? "18" : "6");
                xml.writeAttribute("w:color", "auto");
            }
            xml.writeEndElement();
        }
        if (level || paragraph.lineHeightType() == QTextBlockFormat::FixedHeight) {
            xml.writeEmptyElement("w:spacing");
            xml.writeAttribute("w:after", QString::number(qRound(paragraph.bottomMargin() * 15)));
            xml.writeAttribute("w:before", QString::number(qRound(paragraph.topMargin() * 15)));
            if (paragraph.lineHeightType() == QTextBlockFormat::FixedHeight) {
                xml.writeAttribute("w:line", QString::number(qRound(paragraph.lineHeight() * 15)));
                xml.writeAttribute("w:lineRule", "exact");
            }
        }
        // The paragraph mark sets the size of an empty line and of text typed into it.
        xml.writeStartElement("w:rPr");
        if (level) writeFamily(xml, titleFamily);
        property(xml, "sz", QString::number(qRound(paragraphFont.pointSizeF() * 2)));
        xml.writeEndElement();
        xml.writeEndElement();
        for (const auto& name : paragraph.property(ReferenceFormats::BookmarksProperty).toStringList()) {
            const auto id = QString::number(++bookmarkId);
            xml.writeEmptyElement("w:bookmarkStart");
            xml.writeAttribute("w:id",id); xml.writeAttribute("w:name",name);
            xml.writeEmptyElement("w:bookmarkEnd"); xml.writeAttribute("w:id",id);
        }
        for (auto it = block.begin(); !it.atEnd(); ++it) {
            const auto run = it.fragment();
            if (!run.isValid()) continue;
            const auto format = run.charFormat();
            if (format.isImageFormat()) {
                for (int i = 0; i < run.length(); ++i) media.image(xml, format.toImageFormat(), block);
                continue;
            }
            if (!format.anchorHref().isEmpty()) {
                xml.writeStartElement("w:hyperlink");
                if (format.anchorHref().startsWith("#PW_")) xml.writeAttribute("w:anchor",format.anchorHref().mid(1));
                else xml.writeAttribute("r:id",media.hyperlink(format.anchorHref()));
                if (format.hasProperty(ReferenceFormats::OriginalAddressProperty))
                    xml.writeAttribute("pw:address",ReferenceFormats::originalAddress(format));
                xml.writeAttribute("pw:bare",format.boolProperty(ReferenceFormats::BareLinkProperty) ? "1" : "0");
            }
            const auto font = format.font().resolve(document.defaultFont());
            xml.writeStartElement("w:r");
            xml.writeStartElement("w:rPr");
            const int record = run.charFormat().intProperty(RecordEmphasisProperty);
            const int emphasis = run.charFormat().intProperty(ExplicitEmphasisProperty);
            if (record) property(xml, "rStyle", record == PrettyText::Bold ? "CrumbRecordTitle" : "CrumbRecordHeader");
            writeFamily(xml, font.family());
            if (emphasis & PrettyText::Bold) {
                xml.writeEmptyElement("w:b");
                if (level && run.charFormat().fontUnderline()) property(xml, "u", "single");
            }
            if (emphasis & PrettyText::Italic) xml.writeEmptyElement("w:i");
            property(xml, "sz", QString::number(qRound(font.pointSizeF() * 2)));
            xml.writeEndElement();
            const auto segments = run.text().split(u'\t');
            for (int i = 0; i < segments.size(); ++i) {
                if (i) xml.writeEmptyElement("w:tab");
                if (!segments[i].isEmpty()) {
                    xml.writeStartElement("w:t");
                    xml.writeAttribute("xml:space", "preserve");
                    xml.writeCharacters(segments[i]);
                    xml.writeEndElement();
                }
            }
            xml.writeEndElement();
            if (!format.anchorHref().isEmpty()) xml.writeEndElement();
        }
        xml.writeEndElement();
    };
    for (const auto &element : documentElements(document)) {
        if (element.table) {
            auto table = prettyTable(*element.table);
            if (!table) { *error = QObject::tr("The table is too large to export."); return false; }
            OfficeTables::writeWord(xml, *element.table, *table, writeParagraph);
        } else writeParagraph(element.paragraph);
    }
    xml.writeEndDocument();
    QByteArray styleBytes;
    QXmlStreamWriter styles(&styleBytes);
    styles.writeStartElement("w:styles");
    styles.writeNamespace(wordNs, "w");
    styles.writeStartElement("w:style");
    styles.writeAttribute("w:type", "paragraph");
    styles.writeAttribute("w:default", "1");
    styles.writeAttribute("w:styleId", "Normal");
    property(styles, "name", "Normal");
    styles.writeStartElement("w:rPr");
    writeFamily(styles, document.defaultFont().family());
    property(styles, "sz", QString::number(qRound(document.defaultFont().pointSizeF() * 2)));
    styles.writeEndElement();
    styles.writeEndElement();
    for (auto it = codeStyles.cbegin(); it != codeStyles.cend(); ++it) {
        styles.writeStartElement("w:style");
        styles.writeAttribute("w:type", "paragraph");
        styles.writeAttribute("w:styleId", it.key());
        property(styles, "name", it.key());
        styles.writeStartElement("w:rPr");
        writeFamily(styles, it.value());
        styles.writeEndElement();
        styles.writeEndElement();
    }
    for (int i = 0; i <= 5; ++i) {
        const QString id = i ? "Heading" + QString::number(i) : QStringLiteral("Title");
        styles.writeStartElement("w:style");
        styles.writeAttribute("w:type","paragraph"); styles.writeAttribute("w:styleId",id);
        property(styles,"name",id);
        styles.writeStartElement("w:pPr");
        property(styles, "outlineLvl", QString::number(qMax(0, i - 1)));
        styles.writeEndElement();
        styles.writeStartElement("w:rPr");
        writeFamily(styles, titleFamily);
        styles.writeEmptyElement("w:b");
        styles.writeEndElement();
        styles.writeEndElement();
    }
    for (auto mask : {PrettyText::Bold, PrettyText::Italic}) {
        styles.writeStartElement("w:style");
        styles.writeAttribute("w:type", "character");
        const QString name = mask == PrettyText::Bold ? "CrumbRecordTitle" : "CrumbRecordHeader";
        styles.writeAttribute("w:styleId", name);
        property(styles, "name", name);
        styles.writeStartElement("w:rPr");
        styles.writeEmptyElement(mask == PrettyText::Bold ? "w:b" : "w:i");
        styles.writeEndElement();
        styles.writeEndElement();
    }
    styles.writeEndDocument();
    const QByteArray types = R"(<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types"><Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/><Default Extension="xml" ContentType="application/xml"/><Default Extension="png" ContentType="image/png"/><Override PartName="/word/document.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"/><Override PartName="/word/styles.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.styles+xml"/></Types>)";
    const QByteArray relStart = R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/)";
    auto parts = media.assets;
    parts.insert("[Content_Types].xml",types);
    parts.insert("word/document.xml",content);
    parts.insert("word/styles.xml",styleBytes);
    parts.insert("_rels/.rels",relStart + R"(officeDocument" Target="word/document.xml"/></Relationships>)");
    parts.insert("word/_rels/document.xml.rels",media.relationships());
    return writeParts(target,parts,error);
}
}

namespace DocumentFormats {
bool writeOdt(QIODevice *output, const QTextDocument &doc, QString *error)
{
    const QByteArray mime = "application/vnd.oasis.opendocument.text";
    OfficeMedia::Writer media(doc,true);
    QByteArray content;
    QXmlStreamWriter xml(&content);
    xml.writeStartDocument();
    xml.writeStartElement("office:document-content");
    media.namespaces(xml);
    const QString ns = "urn:oasis:names:tc:opendocument:xmlns:";
    for (const auto *prefix : {"office", "style", "text", "table"})
        xml.writeNamespace(ns + prefix + ":1.0", prefix);
    xml.writeNamespace(ns + "xsl-fo-compatible:1.0", "fo");
    xml.writeAttribute("office:version", "1.2");
    xml.writeStartElement("office:font-face-decls");
    auto declareFont = [&](const QString &name, const QString &family) {
        xml.writeEmptyElement("style:font-face");
        xml.writeAttribute("style:name", name);
        xml.writeNamespace(ns + "svg-compatible:1.0", "svg");
        xml.writeAttribute("svg:font-family", family);
    };
    auto fontName = [](const QTextBlockFormat &format) {
        if (MonoblockExport::isCode(format)) return QStringLiteral("PrettyTextFont");
        return format.headingLevel() ? QStringLiteral("TitleFont") : QStringLiteral("WritingFont");
    };
    declareFont("WritingFont", doc.defaultFont().family());
    QSet<QString> declaredFonts{QStringLiteral("WritingFont")};
    for (auto block = doc.begin(); block.isValid(); block = block.next()) {
        const auto name = fontName(block.blockFormat());
        if (declaredFonts.contains(name)) continue;
        declareFont(name, block.charFormat().font().resolve(doc.defaultFont()).family());
        declaredFonts.insert(name);
    }
    xml.writeEndElement();
    xml.writeStartElement("office:automatic-styles");
    media.odtStyles(xml);
    const auto elements = documentElements(doc);
    QList<PrettyTable::Table> tables;
    for (const auto &element : elements) {
        if (!element.table) continue;
        auto table = prettyTable(*element.table);
        if (!table) { *error = QObject::tr("The table is too large to export."); return false; }
        tables.append(std::move(*table));
        OfficeTables::writeOdtStyles(xml, tables.last(), tables.size());
    }
    QSet<int> besideTable;
    for (qsizetype i = 1; i < elements.size(); ++i) {
        const auto& previous = elements[i - 1].paragraph;
        if (!elements[i].table || !previous.isValid() || ReferenceFormats::isPictureParagraph(previous)) continue;
        for (auto it = previous.begin(); !it.atEnd(); ++it) {
            const auto format = it.fragment().charFormat();
            if (format.isImageFormat() && ReferenceFormats::options(format.toImageFormat()).wrap)
                besideTable.insert(previous.position());
        }
    }
    auto paragraphKey = [&](const QTextBlock &block) {
        QString alignment;
        if (ReferenceFormats::isPictureParagraph(block)) {
            const auto image = block.begin().fragment().charFormat().toImageFormat();
            const auto position = ReferenceFormats::options(image).position;
            alignment = position == InlineReferences::Placement::Right ? "end"
                      : position == InlineReferences::Placement::Center ? "center" : "start";
        }
        return std::make_tuple(block.blockFormatIndex(), block.charFormatIndex(), alignment,
                               besideTable.contains(block.position()));
    };
    QMap<std::tuple<int, int, QString, bool>, QString> paragraphStyles;
    for (auto block = doc.begin(); block.isValid(); block = block.next()) {
        const auto key = paragraphKey(block);
        if (paragraphStyles.contains(key)) continue;
        const auto format = block.blockFormat();
        const bool rule = format.hasProperty(QTextFormat::BlockTrailingHorizontalRulerWidth);
        const auto divider = PrettyText::DividerStyle(format.intProperty(DividerStyleProperty));
        const auto name = MonoblockExport::isCode(format) ? MonoblockExport::officeStyle(format)
            : rule ? QString("PrettyDivider%1").arg(int(divider)) : format.boolProperty(MainTitleProperty)
            ? QStringLiteral("CrumbMainTitle") : QString("CrumbParagraph%1").arg(paragraphStyles.size() + 1);
        paragraphStyles.insert(key, name);
        xml.writeStartElement("style:style");
        xml.writeAttribute("style:name", name);
        xml.writeAttribute("style:family", "paragraph");
        xml.writeEmptyElement("style:paragraph-properties");
        if (!std::get<2>(key).isEmpty()) xml.writeAttribute("fo:text-align", std::get<2>(key));
        if (std::get<3>(key)) xml.writeAttribute("fo:keep-with-next", "always");
        xml.writeAttribute("fo:margin-top", QString::number(format.topMargin() * 0.75) + "pt");
        xml.writeAttribute("fo:margin-bottom", QString::number(format.bottomMargin() * 0.75) + "pt");
        if (rule) {
            xml.writeAttribute("fo:border-bottom", divider == PrettyText::DividerStyle::Double ? "2.25pt double #000000"
                : divider == PrettyText::DividerStyle::Thick ? "2.25pt solid #000000" : "0.75pt solid #000000");
            xml.writeAttribute("style:join-border", "false");
        }
        if (format.lineHeightType() == QTextBlockFormat::FixedHeight)
            xml.writeAttribute("fo:line-height", QString::number(format.lineHeight() * 0.75) + "pt");
        const auto font = block.charFormat().font().resolve(doc.defaultFont());
        xml.writeEmptyElement("style:text-properties");
        xml.writeAttribute("style:font-name", fontName(format));
        xml.writeAttribute("fo:font-size", QString::number(font.pointSizeF()) + "pt");
        if (format.headingLevel()) xml.writeAttribute("fo:font-weight", "bold");
        xml.writeEndElement();
    }
    for (auto mask : {PrettyText::Bold, PrettyText::Italic}) {
        xml.writeStartElement("style:style");
        xml.writeAttribute("style:name", mask == PrettyText::Bold ? "CrumbRecordTitle" : "CrumbRecordHeader");
        xml.writeAttribute("style:family", "text");
        xml.writeEmptyElement("style:text-properties");
        xml.writeAttribute(mask == PrettyText::Bold ? "fo:font-weight" : "fo:font-style",
            mask == PrettyText::Bold ? "bold" : "italic");
        xml.writeEndElement();
    }
    QMap<int, QString> styles;
    for (auto block = doc.begin(); block.isValid(); block = block.next()) {
        for (auto it = block.begin(); !it.atEnd(); ++it) {
            const auto run = it.fragment();
            if (!run.isValid() || styles.contains(run.charFormatIndex())) continue;
            const auto name = "T" + QString::number(styles.size() + 1);
            styles.insert(run.charFormatIndex(), name);
            const auto font = run.charFormat().font().resolve(doc.defaultFont());
            xml.writeStartElement("style:style");
            xml.writeAttribute("style:name", name);
            xml.writeAttribute("style:family", "text");
            xml.writeEmptyElement("style:text-properties");
            xml.writeAttribute("style:font-name", fontName(block.blockFormat()));
            xml.writeAttribute("fo:font-size", QString::number(font.pointSizeF()) + "pt");
            const int emphasis = run.charFormat().intProperty(ExplicitEmphasisProperty);
            if (emphasis & PrettyText::Bold) {
                xml.writeAttribute("fo:font-weight", font.weight() > QFont::Bold
                    ? QString::number(font.weight()) : QStringLiteral("bold"));
                if (block.blockFormat().headingLevel() && run.charFormat().fontUnderline()) {
                    xml.writeAttribute("style:text-underline-style", "solid");
                    xml.writeAttribute("style:text-underline-type", "single");
                }
            }
            if (emphasis & PrettyText::Italic) xml.writeAttribute("fo:font-style", "italic");
            xml.writeEndElement();
        }
    }
    xml.writeEndElement();
    xml.writeStartElement("office:body");
    xml.writeStartElement("office:text");
    auto writeParagraph = [&](const QTextBlock &block) {
        const int level = block.blockFormat().headingLevel();
        xml.writeStartElement(level ? "text:h" : "text:p");
        xml.writeAttribute("text:style-name", paragraphStyles.value(paragraphKey(block)));
        if (level) xml.writeAttribute("text:outline-level", QString::number(level));
        for (const auto& name : block.blockFormat().property(ReferenceFormats::BookmarksProperty).toStringList()) {
            xml.writeEmptyElement("text:bookmark"); xml.writeAttribute("text:name",name);
        }
        for (auto it = block.begin(); !it.atEnd(); ++it) {
            const auto run = it.fragment();
            if (!run.isValid()) continue;
            const auto format = run.charFormat();
            if (format.isImageFormat()) {
                for (int i = 0; i < run.length(); ++i) media.image(xml, format.toImageFormat(), block);
                continue;
            }
            if (!format.anchorHref().isEmpty()) {
                xml.writeStartElement("text:a");
                xml.writeAttribute("xlink:type","simple");
                xml.writeAttribute("xlink:href",format.anchorHref());
                if (format.hasProperty(ReferenceFormats::OriginalAddressProperty))
                    xml.writeAttribute("pw:address",ReferenceFormats::originalAddress(format));
                xml.writeAttribute("pw:bare",format.boolProperty(ReferenceFormats::BareLinkProperty) ? "1" : "0");
            }
            const int record = format.intProperty(RecordEmphasisProperty);
            if (record) {
                xml.writeStartElement("text:span");
                xml.writeAttribute("text:style-name", record == PrettyText::Bold ? "CrumbRecordTitle" : "CrumbRecordHeader");
            }
            xml.writeStartElement("text:span");
            xml.writeAttribute("text:style-name", styles.value(run.charFormatIndex()));
            const auto t = run.text();
            for (qsizetype start = 0; start < t.size();) {
                if (t.at(start) == u'\t') {
                    xml.writeEmptyElement("text:tab");
                    ++start;
                    continue;
                }
                const bool whitespace = t.at(start) == u' ';
                auto end = start + 1;
                while (end < t.size() && t.at(end) != u'\t' && (t.at(end) == u' ') == whitespace) ++end;
                if (whitespace) {
                    xml.writeEmptyElement("text:s");
                    if (end > start + 1) xml.writeAttribute("text:c", QString::number(end - start));
                } else xml.writeCharacters(t.mid(start, end - start));
                start = end;
            }
            xml.writeEndElement();
            if (record) xml.writeEndElement();
            if (!format.anchorHref().isEmpty()) xml.writeEndElement();
        }
        xml.writeEndElement();
    };
    int tableIndex = 0;
    for (const auto &element : elements) {
        if (element.table) {
            OfficeTables::writeOdt(xml, *element.table, tables[tableIndex], tableIndex + 1, writeParagraph);
            ++tableIndex;
        } else writeParagraph(element.paragraph);
    }
    xml.writeEndDocument();
    auto parts = media.assets;
    parts.insert("mimetype",mime);
    parts.insert("content.xml",content);
    parts.insert("styles.xml", QByteArrayLiteral(R"(<office:document-styles office:version="1.2"
 xmlns:office="urn:oasis:names:tc:opendocument:xmlns:office:1.0"
 xmlns:style="urn:oasis:names:tc:opendocument:xmlns:style:1.0"
 xmlns:fo="urn:oasis:names:tc:opendocument:xmlns:xsl-fo-compatible:1.0">
 <office:automatic-styles>
  <style:page-layout style:name="Page">
   <style:page-layout-properties fo:page-width="210mm" fo:page-height="297mm" fo:margin="20mm" style:print-orientation="portrait"/>
  </style:page-layout>
 </office:automatic-styles>
 <office:master-styles><style:master-page style:name="Standard" style:page-layout-name="Page"/></office:master-styles>
</office:document-styles>)"));
    parts.insert("META-INF/manifest.xml",media.manifest());
    return writeParts(output,parts,error);
}
}
