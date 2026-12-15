#include "officemedia.h"
#include "referenceformats.h"
#include "officetables.h"
#include <QTextCursor>
#include <QBuffer>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QTextDocument>
#include <QUrl>

using namespace InlineReferences;
namespace OfficeMedia {
namespace {
QString position(Placement p)
{
    return p == Placement::Center ? "center" : p == Placement::Right ? "right" : "left";
}
QString wrap(const ImageOptions& o)
{
    return !o.wrap ? "none" : o.position == Placement::Center ? "parallel" : o.position == Placement::Right ? "left" : "right";
}
QString styleKey(const ImageOptions& o, bool onLine)
{
    return onLine ? QStringLiteral("inline") : position(o.position) + u'/' + wrap(o);
}

QString linkedPictureTarget(const QString &address, bool odt)
{
    if (QDir::isAbsolutePath(address)) return QUrl::fromLocalFile(address).toString(QUrl::FullyEncoded);
    if (address.startsWith("www.", Qt::CaseInsensitive)) return "https://" + address;
    if (!QUrl(address).isRelative()) return address;
    QUrl relative;
    relative.setPath((odt ? QStringLiteral("../") : QString()) + QDir::fromNativeSeparators(address));
    return relative.toString(QUrl::FullyEncoded);
}
const auto drawingNs = QStringLiteral("http://schemas.openxmlformats.org/drawingml/2006/");
void element(QXmlStreamWriter& xml, const QString& tag, std::initializer_list<QPair<QString,QString>> attrs)
{
    xml.writeEmptyElement(tag);
    for (const auto& pair : attrs) xml.writeAttribute(pair.first,pair.second);
}
}

Writer::Writer(const QTextDocument& doc, bool odt) : document_(doc), odt_(odt) {}

void Writer::namespaces(QXmlStreamWriter& xml) const
{
    xml.writeNamespace(customNs,"pw");
    if (odt_) {
        xml.writeNamespace("http://www.w3.org/1999/xlink","xlink");
        xml.writeNamespace("urn:oasis:names:tc:opendocument:xmlns:drawing:1.0","draw");
        xml.writeNamespace("urn:oasis:names:tc:opendocument:xmlns:svg-compatible:1.0","svg");
    } else {
        xml.writeNamespace(relationNs,"r");
        xml.writeNamespace(drawingNs + "wordprocessingDrawing","wp");
        xml.writeNamespace(drawingNs + "picture","pic");
        xml.writeNamespace(drawingNs + "main","a");
    }
}

QString Writer::hyperlink(const QString& address)
{
    auto& id = links_[address];
    if (id.isEmpty()) id = QStringLiteral("link%1").arg(links_.size());
    return id;
}

QString Writer::imageFile(const QTextImageFormat& img)
{
    if (img.boolProperty(ReferenceFormats::ImageUnavailableProperty)) return {};
    auto& name = pictures_[img.name()];
    if (!name.isEmpty()) return name;
    auto pixels = document_.resource(QTextDocument::ImageResource,QUrl(img.name())).value<QImage>();
    if (pixels.isNull()) return {};
    QByteArray data;
    QBuffer buffer(&data);
    buffer.open(QIODevice::WriteOnly);
    if (!pixels.save(&buffer,"PNG")) return {};
    name = QStringLiteral("image%1.png").arg(pictures_.size());
    assets.insert((odt_ ? QStringLiteral("Pictures/") : QStringLiteral("word/media/"))+name,data);
    return name;
}

void Writer::odtStyles(QXmlStreamWriter& xml)
{
    for (auto block = document_.begin(); block.isValid(); block = block.next()) for (auto it = block.begin(); !it.atEnd(); ++it) {
        const auto format = it.fragment().charFormat();
        if (!format.isImageFormat()) continue;
        const auto o = ReferenceFormats::options(format.toImageFormat());
        const bool onLine = ReferenceFormats::isPictureParagraph(block);
        const auto key = styleKey(o, onLine);
        if (styles_.contains(key)) continue;
        const QString name = QStringLiteral("Image%1").arg(styles_.size()+1);
        styles_.insert(key,name);
        xml.writeStartElement("style:style");
        xml.writeAttribute("style:name",name);
        xml.writeAttribute("style:family","graphic");
        // A picture by itself occupies a line of its own. For a floating picture,
        // allow text beside it only in its own paragraph. Writer then starts
        // the next paragraph or table below both the picture and the text.
        if (onLine) {
            element(xml,"style:graphic-properties",{{"style:wrap","none"},
                {"style:vertical-pos","top"},{"style:vertical-rel","baseline"}});
        } else {
            xml.writeEmptyElement("style:graphic-properties");
            xml.writeAttribute("style:wrap",wrap(o));
            if (o.wrap) xml.writeAttribute("style:number-wrapped-paragraphs","1");
            xml.writeAttribute("style:horizontal-pos",position(o.position));
            xml.writeAttribute("style:horizontal-rel","paragraph-content");
            xml.writeAttribute("style:vertical-pos","top");
            xml.writeAttribute("style:vertical-rel","char");
        }
        xml.writeEndElement();
    }
}

void Writer::image(QXmlStreamWriter& xml, const QTextImageFormat& img, const QTextBlock& block)
{
    const auto src = ReferenceFormats::imageSource(img);
    const auto o = ReferenceFormats::options(img);
    const auto name = imageFile(img);
    const QString id = QString::number(++count_);
    if (odt_) {
        xml.writeStartElement("draw:frame");
        xml.writeAttribute("pw:address",src);
        xml.writeAttribute("pw:options",o.notation());
        xml.writeAttribute("draw:name","Picture"+id);
        const bool onLine = ReferenceFormats::isPictureParagraph(block);
        xml.writeAttribute("draw:style-name",styles_.value(styleKey(o, onLine)));
        xml.writeAttribute("text:anchor-type",onLine ? "as-char" : "char");
        // Resolve percentages once, against the same A4 margins and cell
        // padding specified in this copy. A second relative width would
        // let the reader stretch the frame without changing its height.
        const auto available = ReferenceFormats::availableWidth(QTextCursor(block), ReferenceFormats::pageWidth,
            DocumentFormats::OfficeTables::cellPaddingPoints * 96. / 72.);
        const auto size = ReferenceFormats::pictureSize(document_, img, available);
        xml.writeAttribute("svg:width",QString::number(size.width()/96.,'f',5)+"in");
        xml.writeAttribute("svg:height",QString::number(size.height()/96.,'f',5)+"in");
        element(xml,"draw:image",{{"xlink:href",name.isEmpty()?linkedPictureTarget(src, true):QStringLiteral("Pictures/")+name},
                {"xlink:type","simple"},{"xlink:show","embed"},{"xlink:actuate","onLoad"}});
        xml.writeTextElement("svg:title",src);
        xml.writeEndElement();
        return;
    }
    const auto cx = QString::number(qRound64(img.width()*9525)), cy = QString::number(qRound64(img.height()*9525));
    xml.writeStartElement("w:r");
    xml.writeStartElement("w:drawing");
    xml.writeAttribute("pw:address",src);
    xml.writeAttribute("pw:options",o.notation());
    xml.writeStartElement("wp:anchor");
    for (const auto& attr : {"distT","distB","distL","distR","simplePos","behindDoc","locked","allowOverlap"})
        xml.writeAttribute(attr,"0");
    xml.writeAttribute("relativeHeight",id);
    xml.writeAttribute("layoutInCell","1");
    element(xml,"wp:simplePos",{{"x","0"},{"y","0"}});
    xml.writeStartElement("wp:positionH");
    xml.writeAttribute("relativeFrom","column");
    xml.writeTextElement("wp:align",position(o.position));
    xml.writeEndElement();
    xml.writeStartElement("wp:positionV");
    xml.writeAttribute("relativeFrom","line");
    xml.writeTextElement("wp:posOffset","0");
    xml.writeEndElement();
    element(xml,"wp:extent",{{"cx",cx},{"cy",cy}});
    if (!o.wrap) xml.writeEmptyElement("wp:wrapTopAndBottom");
    else element(xml,"wp:wrapSquare",{{"wrapText",o.position == Placement::Center ? "bothSides" : wrap(o)}});
    element(xml,"wp:docPr",{{"id",id},{"name","Picture "+id},{"descr",src}});
    xml.writeStartElement("a:graphic");
    xml.writeStartElement("a:graphicData");
    xml.writeAttribute("uri",drawingNs + "picture");
    xml.writeStartElement("pic:pic");
    xml.writeStartElement("pic:nvPicPr");
    element(xml,"pic:cNvPr",{{"id","0"},{"name",src}});
    xml.writeEmptyElement("pic:cNvPicPr");
    xml.writeEndElement();
    xml.writeStartElement("pic:blipFill");
    if (name.isEmpty()) {
        auto& external = externalPictures_[linkedPictureTarget(src, false)];
        if (external.isEmpty()) external = QStringLiteral("externalImage%1").arg(externalPictures_.size());
        element(xml,"a:blip",{{"r:link",external}});
    } else element(xml,"a:blip",{{"r:embed",name.section('.',0,0)}});
    xml.writeStartElement("a:stretch"); xml.writeEmptyElement("a:fillRect"); xml.writeEndElement();
    xml.writeEndElement();
    xml.writeStartElement("pic:spPr");
    xml.writeStartElement("a:xfrm");
    element(xml,"a:off",{{"x","0"},{"y","0"}});
    element(xml,"a:ext",{{"cx",cx},{"cy",cy}});
    xml.writeEndElement();
    xml.writeStartElement("a:prstGeom"); xml.writeAttribute("prst","rect"); xml.writeEmptyElement("a:avLst"); xml.writeEndElement();
    for (int i=0; i<7; ++i) xml.writeEndElement(); // spPr, pic, graphicData, graphic, anchor, drawing, run
}

QByteArray Writer::relationships() const
{
    QByteArray data;
    QXmlStreamWriter xml(&data);
    xml.writeStartElement("Relationships");
    xml.writeDefaultNamespace("http://schemas.openxmlformats.org/package/2006/relationships");
    element(xml,"Relationship",{{"Id","rId1"},{"Type",relationNs+"/styles"},{"Target","styles.xml"}});
    for (auto it=links_.cbegin(); it!=links_.cend(); ++it)
        element(xml,"Relationship",{{"Id",it.value()},{"Type",relationNs+"/hyperlink"},{"Target",it.key()},{"TargetMode","External"}});
    for (auto it=externalPictures_.cbegin(); it!=externalPictures_.cend(); ++it)
        element(xml,"Relationship",{{"Id",it.value()},{"Type",relationNs+"/image"},{"Target",it.key()},{"TargetMode","External"}});
    for (const auto& name : pictures_) if (!name.isEmpty())
        element(xml,"Relationship",{{"Id",name.section('.',0,0)},{"Type",relationNs+"/image"},{"Target","media/"+name}});
    xml.writeEndElement();
    return data;
}

QByteArray Writer::manifest() const
{
    QByteArray data;
    QXmlStreamWriter xml(&data);
    xml.writeStartElement("manifest:manifest");
    xml.writeNamespace("urn:oasis:names:tc:opendocument:xmlns:manifest:1.0","manifest");
    xml.writeAttribute("manifest:version","1.2");
    auto entry = [&](const QString& name,const QString& type) {
        element(xml,"manifest:file-entry",{{"manifest:full-path",name},{"manifest:media-type",type}});
    };
    entry("/","application/vnd.oasis.opendocument.text");
    entry("content.xml","text/xml");
    entry("styles.xml","text/xml");
    for (auto it=assets.cbegin(); it!=assets.cend(); ++it) entry(it.key(),"image/png");
    xml.writeEndElement();
    return data;
}

QString pictureFolder(const QString &archivePath)
{
    const QFileInfo archive(archivePath);
    return archive.absoluteDir().absoluteFilePath(archive.completeBaseName() + ".images");
}

QString extract(const QString& archivePath, const QByteArray& bytes)
{
    if (bytes.isEmpty()) return {};
    QBuffer buffer;
    buffer.setData(bytes);
    buffer.open(QIODevice::ReadOnly);
    QImageReader reader(&buffer);
    const auto suffix = reader.format().toLower();
    // A truncated picture can still have a recognizable header.
    if (suffix.isEmpty() || suffix.contains('/') || suffix.contains('\\') || reader.read().isNull()) return {};
    const auto path = pictureFolder(archivePath);
    if (QFileInfo(path).isSymLink() || !QDir().mkpath(path)) return {};
    const auto digest = QString::fromLatin1(QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex());
    const auto extension = u'.' + QString::fromLatin1(suffix);
    for (int copy = 1; ; ++copy) {
        const auto name = copy == 1 ? digest : digest + u'-' + QString::number(copy);
        QFile picture(QDir(path).filePath(name + extension));
        // A writer may have replaced a previously extracted picture. Never
        // replace it, even if it appeared just as this import started.
        if (picture.open(QIODevice::WriteOnly | QIODevice::NewOnly)) {
            if (picture.write(bytes) == bytes.size() && picture.flush()) return picture.fileName();
            picture.remove();
            return {};
        }
        const QFileInfo existing(picture);
        if (existing.isSymLink()) continue;
        if (!existing.exists()) return {};
        if (existing.isFile() && existing.size() == bytes.size() && picture.open(QIODevice::ReadOnly)
            && picture.readAll() == bytes) return picture.fileName();
    }
}
}
