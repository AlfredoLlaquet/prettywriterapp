#include "referenceformats.h"
#include "documentformats.h"
#include "genericlist.h"
#include "monoblockexport.h"
#include "monoblock.h"
#include "formattables.h"
#include "manuscriptpath.h"
#include <QCryptographicHash>
#include "manuscripteditor.h"
#include "manuscriptlinks.h"
#include <QPainter>
#include <QPalette>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextTable>
#include <QXmlStreamWriter>
#include <QTextLayout>
#include <algorithm>

using namespace InlineReferences;
namespace ReferenceFormats {
QPalette printPalette()
{
    QPalette paper;
    paper.setColor(QPalette::Base, Qt::white);
    paper.setColor(QPalette::AlternateBase, Qt::white);
    paper.setColor(QPalette::Mid, QColor("#727272"));
    paper.setColor(QPalette::Text, Qt::black);
    paper.setColor(QPalette::Link, QColor("#174c88"));
    paper.setColor(QPalette::LinkVisited, QColor("#663577"));
    return paper;
}

bool isPictureParagraph(const QTextBlock& block)
{
    return block.length() == 2 && !block.begin().atEnd() && block.begin().fragment().charFormat().isImageFormat();
}

qreal availableWidth(const QTextCursor& cursor, qreal page, qreal cellPadding)
{
    const auto* table = cursor.currentTable();
    if (!table) return page;
    const int column = table->cellAt(cursor).column();
    const auto columns = table->format().columnWidthConstraints();
    if (column < 0 || column >= columns.size()) return page;
    return qMax(1., columns[column].value(page) - 2 * cellPadding);
}

QSizeF pictureSize(const QTextDocument& document, const QTextImageFormat& image, qreal available)
{
    const auto size = image.boolProperty(ImageUnavailableProperty) ? QSizeF{}
        : QSizeF(document.resource(QTextDocument::ImageResource, QUrl(image.name())).value<QImage>().size());
    return options(image).size(size, available);
}

QList<Span> spans(const QString& source, const PrettyText::Line& parsed)
{
    QList<Span> result;
    for (const auto& ref : parse(source))
        result.append({ref,parsed.visibleOffset(ref.labelStart),parsed.visibleOffset(ref.labelEnd),false});
    for (const auto& bare : ManuscriptLinks::findAll(parsed.words)) {
        if (std::any_of(result.cbegin(),result.cend(),[&](const auto& s) { return s.first < bare.end && s.last > bare.start; })) continue;
        Reference ref;
        ref.kind = Kind::Link;
        ref.address = bare.target.toString();
        result.append({ref,bare.start,bare.end,true});
    }
    std::sort(result.begin(),result.end(),[](const auto& a, const auto& b) { return a.first < b.first; });
    return result;
}

const Span* at(const QList<Span>& values, int offset, int& limit)
{
    const auto it = std::lower_bound(values.cbegin(),values.cend(),offset,[](const auto& s,int i) { return s.last <= i; });
    if (it == values.cend()) return nullptr;
    if (it->first > offset) { limit = qMin(limit,it->first); return nullptr; }
    limit = qMin(limit,it->last);
    return &*it;
}

void insert(QTextCursor& cursor, const QString& words, QTextCharFormat format, const Span* span,
            const ManuscriptEditor* editor, qreal available)
{
    if (!span) { cursor.insertText(words, format); return; }
    const auto& ref = span->ref;
    if (ref.kind == Kind::Link) {
        format.setAnchor(true);
        format.setAnchorHref(ref.address);
        format.setFontUnderline(true);
        format.setProperty(BareLinkProperty,span->bare);
        // A label can span several styles. Two adjacent labels can also
        // share one address. Keep the start of each label to tell them apart.
        format.setProperty(LinkStartProperty, span->first);
        cursor.insertText(words,format);
        return;
    }
    QImage pixels;
    const auto location = resolve(ref.address, editor ? editor->manuscriptFile() : QString());
    if (editor) pixels = editor->imageCache().load(location);
    QTextImageFormat img;
    img.setName(ref.address);
    img.setProperty(ImageAddressProperty,ref.address);
    if (location.isLocalFile()) img.setProperty(ImageResolvedProperty,location.toString());
    img.setProperty(ImageOptionsProperty,ref.image.notation());
    img.setProperty(ImageUnavailableProperty,pixels.isNull());
    const auto size = ref.image.size(pixels.size(),available);
    img.setWidth(size.width());
    img.setHeight(size.height());
    if (pixels.isNull()) {
        pixels = QImage(360,128,QImage::Format_ARGB32_Premultiplied);
        pixels.fill(Qt::white);
        QPainter p(&pixels);
        ManuscriptImages::draw(p,{0,0,360,128},{},ref.address,printPalette());
    }
    cursor.document()->addResource(QTextDocument::ImageResource,QUrl(img.name()),pixels);
    cursor.insertImage(img);
}

QString imageSource(const QTextImageFormat& img)
{
    return img.hasProperty(ImageAddressProperty) ? img.stringProperty(ImageAddressProperty) : img.name();
}

static QString importedPicture(const QTextImageFormat &image, const QUrl &base)
{
    const auto address = imageSource(image);
    if (address.isEmpty() || !base.isLocalFile()) return address;
    // The new tab is untitled. Resolve Markdown pictures against the copy
    // while we still know where the writer opened it.
    const auto location = base.resolved(QUrl(address));
    if (!location.isLocalFile()) return address;
    const auto path = location.toLocalFile();
    if (path.contains(" ○") || path.contains(u'\n') || path.contains(u'\r')
        || path.contains(QChar::ParagraphSeparator) || path.contains(QChar::LineSeparator))
        return location.toString(QUrl::FullyEncoded);
    return path;
}

ImageOptions options(const QTextImageFormat& img)
{
    if (img.hasProperty(ImageOptionsProperty))
        return parseOptions(img.stringProperty(ImageOptionsProperty)).value_or(ImageOptions{});
    ImageOptions result;
    if (img.width() > 0 && img.height() > 0) result.pixels = QSize(qRound(img.width()),qRound(img.height()));
    return result;
}

bool fetchForExport(ManuscriptEditor* editor)
{
    QSet<QUrl> locations;
    const auto collect = [&](const QString& text) {
        if (!text.contains(u'●')) return;
        for (const auto& reference : parse(text)) {
            if (reference.kind != Kind::Image) continue;
            const auto url = resolve(reference.address,editor->manuscriptFile());
            if (!url.isEmpty() && !url.isLocalFile()) locations.insert(url);
        }
    };
    for (auto block=editor->document()->begin(); block.isValid(); block=block.next()) {
        if (const auto code = Monoblock::at(block)) { block = code->close; continue; }
        if (const auto table = editor->tableAt(block)) {
            for (const auto& row : table->parsed.table.rows) for (const auto& cell : row) collect(cell);
            block = editor->document()->findBlockByNumber(table->firstBlock+table->parsed.layout.lines.size()-1);
        } else collect(block.text());
    }
    return editor->imageCache().waitForExport(locations,editor);
}

QString originalAddress(const QTextCharFormat& format)
{
    return format.hasProperty(OriginalAddressProperty) ? format.stringProperty(OriginalAddressProperty) : format.anchorHref();
}

void resolveDestinations(QTextDocument& doc, const QString& manuscript)
{
    struct LinkRun { int from, to; QString address; };
    QList<LinkRun> links;
    for (auto block=doc.begin(); block.isValid(); block=block.next()) for (auto it=block.begin(); !it.atEnd(); ++it) {
        const auto part = it.fragment();
        const QString address = part.charFormat().anchorHref();
        if (!address.isEmpty()) links.append({part.position(),part.position()+part.length(),address});
    }
    QHash<QString,QString> destinations;
    for (const auto& item : links) {
        const auto& address = item.address;
        if (!destinations.contains(address)) {
            const auto target = InlineReferences::anchor(address);
            const auto url = resolve(target ? target->file : address,manuscript);
            const bool local = target && (target->file.isEmpty() || (url.isLocalFile() && ManuscriptPath::same(url.toLocalFile(),manuscript)));
            QString href = address;
            if (local) {
                href.clear();
                int matched = 0;
                for (auto block=doc.begin(); block.isValid(); block=block.next()) {
                    auto format = block.blockFormat();
                    if (format.hasProperty(DocumentFormats::TableSpacerProperty) || MonoblockExport::isCode(format)) continue;
                    const int level = format.boolProperty(DocumentFormats::MainTitleProperty) ? -1 : format.headingLevel();
                    if (level != target->level) continue;
                    QString words = block.text();
                    if (words.isEmpty()) continue;
                    if (level) {
                        if (words.compare(target->text,Qt::CaseInsensitive)) continue;
                    } else {
                        words.remove(0,GenericList::prefixLength(block));
                        const auto phrase = target->text.simplified();
                        words = words.simplified();
                        if (words.compare(phrase,Qt::CaseInsensitive) && !words.startsWith(phrase+u' ',Qt::CaseInsensitive)) continue;
                    }
                    if (++matched != target->occurrence) continue;
                    const auto name = QStringLiteral("PW_")+QString::fromLatin1(QCryptographicHash::hash(address.toUtf8(),QCryptographicHash::Sha256).toHex().left(24));
                    auto names = format.property(BookmarksProperty).toStringList();
                    names.append(name);
                    format.setProperty(BookmarksProperty,names);
                    auto addresses = format.property(BookmarkAddressesProperty).toMap();
                    addresses.insert(name, target->fragment());
                    format.setProperty(BookmarkAddressesProperty, addresses);
                    QTextCursor mark(block);
                    mark.setBlockFormat(format);
                    mark.movePosition(QTextCursor::NextCharacter,QTextCursor::KeepAnchor);
                    QTextCharFormat dest;
                    dest.setAnchor(true);
                    dest.setAnchorNames(names);
                    mark.mergeCharFormat(dest);
                    href = u'#'+name;
                    break;
                }
            } else if (url.isLocalFile() && !manuscript.isEmpty()) {
                auto resolved = url;
                if (target) resolved.setFragment(target->fragment().mid(1));
                href = resolved.toString();
            }
            destinations.insert(address,href);
        }
        const auto href = destinations.value(address);
        if (href == address) continue;
        QTextCursor select(&doc);
        select.setPosition(item.from);
        select.setPosition(item.to,QTextCursor::KeepAnchor);
        QTextCharFormat replacement;
        if (href.isEmpty()) {
            // Keep the original address when there is no matching passage.
            replacement.setProperty(UnresolvedLinkProperty, true);
        } else {
            replacement.setAnchorHref(href);
            replacement.setProperty(OriginalAddressProperty,address);
        }
        select.mergeCharFormat(replacement);
    }
}

QString fromBlock(const QTextBlock& block, bool markdown)
{
    QString out, words, address;
    QVector<quint8> styles;
    bool bare = false;
    auto flush = [&] {
        if (words.isEmpty()) return;
        const auto text = PrettyText::marked(words,styles);
        const bool same = words == address || (words.startsWith("www.",Qt::CaseInsensitive) && QStringLiteral("https://")+words == address);
        const auto source = address.isEmpty() || (bare && same) ? text : link(text,address);
        // This fragment is text or a linked label. An image is handled below.
        out = *PrettyText::joinInline(std::move(out),source);
        words.clear();
        styles.clear();
    };
    for (auto it = block.begin(); !it.atEnd(); ++it) {
        const auto run = it.fragment();
        if (!run.isValid()) continue;
        const auto fmt = run.charFormat();
        if (fmt.isImageFormat()) {
            flush();
            const auto img = fmt.toImageFormat();
            // Foreign rich text can put an actual picture immediately after a
            // literal backslash. A space preserves both when converting to v2.
            if (out.endsWith(u'\\')) out += u' ';
            // Qt can group consecutive identical pictures into one fragment.
            out += picture(importedPicture(img, block.document()->baseUrl()), options(img)).repeated(run.length());
            address.clear();
            continue;
        }
        const auto href = originalAddress(fmt);
        const auto isBare = fmt.hasProperty(BareLinkProperty) ? fmt.boolProperty(BareLinkProperty) : true;
        if (href != address || isBare != bare) flush();
        address = href;
        bare = isBare;
        const bool headingWeight = markdown && block.blockFormat().headingLevel() && fmt.hasProperty(QTextFormat::FontSizeAdjustment);
        const int mask = fmt.hasProperty(DocumentFormats::ExplicitEmphasisProperty) ? fmt.intProperty(DocumentFormats::ExplicitEmphasisProperty)
            : ((fmt.fontWeight() >= QFont::Bold && !headingWeight ? PrettyText::Bold : 0) | (fmt.fontItalic() ? PrettyText::Italic : 0));
        words += run.text();
        styles.append(QVector<quint8>(run.length(),quint8(mask)));
    }
    flush();
    return out;
}

QList<QPair<int,int>> centerLines(const QTextBlock& block, int start, int end, qreal sideWidth, qreal height)
{
    const auto text = block.text().mid(start,end-start);
    QTextLayout layout(text,block.document()->defaultFont());
    QList<QTextLayout::FormatRange> formats;
    for (auto it=block.begin(); !it.atEnd(); ++it) {
        const auto run = it.fragment();
        const int a = qMax(start,run.position()-block.position());
        const int b = qMin(end,run.position()+run.length()-block.position());
        if (b>a) formats.append({a-start,b-a,run.charFormat()});
    }
    layout.setFormats(formats);
    QTextOption wrap;
    wrap.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    layout.setTextOption(wrap);
    layout.beginLayout();
    QList<QPair<int,int>> spans;
    qreal y = 0, pitch = 0;
    for (int i=0; y<height; ++i) {
        auto line = layout.createLine();
        if (!line.isValid() || text.isEmpty()) break;
        line.setLineWidth(qMax(1.,sideWidth));
        const int offset = start+line.textStart();
        spans.append({offset,offset+line.textLength()});
        pitch = qMax(pitch,line.height());
        if (i%2) { y += pitch; pitch = 0; }
    }
    layout.endLayout();
    return spans;
}

void writeHtmlImage(QXmlStreamWriter& xml, const QTextImageFormat& img, bool inCenterGrid)
{
    const auto src = imageSource(img);
    const auto opt = options(img);
    xml.writeEmptyElement("img");
    xml.writeAttribute("src",img.hasProperty(ImageResolvedProperty) ? img.stringProperty(ImageResolvedProperty) : src);
    if (img.hasProperty(ImageResolvedProperty)) xml.writeAttribute("data-pretty-source",src);
    xml.writeAttribute("alt",src);
    xml.writeAttribute("data-pretty-options",opt.notation());
    QStringList css;
    if (opt.pixels.isValid()) {
        css << QStringLiteral("width:%1px").arg(opt.pixels.width()) << QStringLiteral("height:%1px").arg(opt.pixels.height());
    } else css << (opt.percent ? QStringLiteral("width:%1%").arg(opt.percent) : QStringLiteral("max-width:100%")) << "height:auto";
    if (opt.wrap && opt.position != Placement::Center) css << (opt.position == Placement::Right ? "float:right" : "float:left");
    else {
        css << "display:block";
        if (opt.position == Placement::Right) css << "margin-left:auto";
        else if (opt.position == Placement::Center) css << "margin-left:auto" << "margin-right:auto";
    }
    if (inCenterGrid) {
        css.clear();
        css << "display:block" << "width:100%" << (opt.pixels.isValid() ? QStringLiteral("height:%1px").arg(opt.pixels.height()) : QStringLiteral("height:auto"));
    }
    xml.writeAttribute("style",css.join(u';'));
}
}
