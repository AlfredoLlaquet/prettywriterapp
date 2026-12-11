#include "documentformats.h"
#include "referenceformats.h"
#include "genericparagraph.h"
#include "prettytext.h"
#include "monoblock.h"
#include "monoblockexport.h"
#include "titleemphasis.h"
#include "manuscripteditor.h"
#include "manuscripttext.h"
#include <QFontInfo>
#include <QFontMetricsF>
#include "formattables.h"
#include <QTextTable>
#include <QTextDocumentFragment>
#include <QDomDocument>
#include <QXmlStreamWriter>
#include <QTextList>

namespace DocumentFormats {
std::unique_ptr<QTextDocument> formattedDocument(ManuscriptEditor *editor)
{
    auto result = std::make_unique<QTextDocument>();
    auto font = editor->showManuscriptMarkup() ? editor->writingFont() : editor->font();
    font.setFamily(QFontInfo(font).family());
    result->setDefaultFont(font);
    auto titleFont = editor->titleFont();
    titleFont.setFamily(QFontInfo(titleFont).family());
    const int heavier = heavierTitleWeight(titleFont);
    QTextCursor cursor(result.get());
    bool unusedParagraph = true;
    for (auto block = editor->document()->begin(); block.isValid(); block = block.next()) {
        if (const auto mono = Monoblock::at(block)) {
            if (mono->boundary(block)) continue;
            if (!unusedParagraph) cursor.insertBlock(QTextBlockFormat(), QTextCharFormat());
            unusedParagraph = false;
            QTextBlockFormat paragraph;
            paragraph.setProperty(QTextFormat::BlockCodeLanguage, mono->language);
            paragraph.setProperty(MonoblockExport::Group, mono->open.blockNumber() + 1);
            cursor.setBlockFormat(paragraph);
            QTextCharFormat style;
            style.setFont(editor->prettyTextFont());
            cursor.setBlockCharFormat(style);
            cursor.insertText(ManuscriptText::blockText(block), style);
            continue;
        }
        const auto &rec = editor->model().record(block.blockNumber());
        const bool generic = editor->model().isGeneric();
        if (generic && rec.role == ParagraphRole::TitleMarker) continue;
        if (generic && rec.tableLine) {
            if (const auto grid = editor->tableAt(block); grid && grid->firstBlock == block.blockNumber()) {
                insertFormattedTable(cursor, grid->parsed, unusedParagraph, editor);
                block = editor->document()->findBlockByNumber(grid->firstBlock + grid->parsed.layout.lines.size() - 1);
                unusedParagraph = true;
                continue;
            }
        }
        if (!unusedParagraph) cursor.insertBlock();
        unusedParagraph = false;
        QTextBlockFormat paragraph;
        QTextCharFormat style;
        style.setFont(font);
        const int level = generic ? rec.headingLevel : 0;
        const int percent = editor->blankLinePercent(block);
        if (percent >= 0)
            style.setFontPointSize(qMax<qreal>(1, font.pointSizeF() * percent / 100.));
        if (level) {
            const qreal scale = rec.role == ParagraphRole::DocumentTitle
                ? GenericParagraph::mainTitleScale : GenericParagraph::titleScales[level - 1];
            style.setFont(titleFont);
            style.setFontPointSize(font.pointSizeF() * scale);
            style.setFontWeight(QFont::Bold);
            paragraph.setHeadingLevel(level);
            paragraph.setProperty(MainTitleProperty, rec.role == ParagraphRole::DocumentTitle);
        }
        cursor.setBlockFormat(paragraph);
        cursor.setBlockCharFormat(style);
        const auto text = ManuscriptText::blockText(block);
        const auto parsed = PrettyText::analyze(text, generic);
        if (parsed.horizontal) {
            paragraph.setProperty(DividerStyleProperty, int(*PrettyText::dividerStyle(text)));
            paragraph.setProperty(QTextFormat::BlockTrailingHorizontalRulerWidth,
                QVariant::fromValue(QTextLength(QTextLength::PercentageLength, 100)));
            cursor.setBlockFormat(paragraph);
        } else {
            const auto links = ReferenceFormats::spans(text, parsed);
            for (int i = 0; i < parsed.words.size();) {
                auto run = style;
                auto recordMask = [&](int pos) {
                    const int source = parsed.source[pos];
                    if (!generic && rec.valid) {
                        if (source >= rec.headerStart && source < rec.headerEnd)
                            return int(PrettyText::Italic);
                        if (source >= rec.titleStart && source < rec.titleEnd)
                            return int(PrettyText::Bold);
                    }
                    return 0;
                };
                const int explicitStyle = parsed.styles[i];
                const int recordStyle = recordMask(i);
                int end = i + 1;
                while (end < parsed.words.size() && parsed.styles[end] == explicitStyle && recordMask(end) == recordStyle)
                    ++end;
                run.setProperty(ExplicitEmphasisProperty, explicitStyle);
                run.setProperty(RecordEmphasisProperty, recordStyle);
                if ((explicitStyle | recordStyle) & PrettyText::Bold)
                    applyExplicitBold(run, level != 0, heavier);
                if ((explicitStyle | recordStyle) & PrettyText::Italic)
                    run.setFontItalic(true);
                const auto* span = ReferenceFormats::at(links,i,end);
                ReferenceFormats::insert(cursor,parsed.words.mid(i,end-i),run,span,editor);
                i = end;
            }
        }
    }
    ReferenceFormats::resolveDestinations(*result,editor->manuscriptFile());
    return result;
}

QString fromRichText(const QTextDocument &document, bool markdown)
{
    QStringList lines;
    const auto elements = documentElements(document);
    for (qsizetype i = 0; i < elements.size(); ++i) {
        const auto& element = elements[i];
        if (element.table) {
            if (const auto grid = prettyTable(*element.table)) {
                lines.append(grid->render().lines);
            } else {
                // A foreign table can be too wide for Pretty Text. Keep the
                // wording in reading order even when its geometry cannot fit.
                QTextCursor cells = element.table->firstCursorPosition();
                cells.setPosition(element.table->lastPosition(), QTextCursor::KeepAnchor);
                lines.append(cells.selection().toPlainText());
            }
            continue;
        }
        const auto block = element.paragraph;
        if (block.blockFormat().boolProperty(NativeTableLineProperty)) {
            lines << block.text();
            continue;
        }
        const auto code = block.blockFormat();
        if (MonoblockExport::isCode(code)) {
            QStringList body{block.text()};
            while (i + 1 < elements.size() && !elements[i + 1].table &&
                   MonoblockExport::same(elements[i + 1].paragraph.blockFormat(), code))
                body.append(elements[++i].paragraph.text());
            lines.append(Monoblock::enclose(Monoblock::opening(MonoblockExport::language(code)), body));
            continue;
        }
        QString line;
        if (const auto *list = block.textList()) {
            const auto kind = list->format().style();
            line = kind == QTextListFormat::ListDisc || kind == QTextListFormat::ListCircle ||
                   kind == QTextListFormat::ListSquare ? QStringLiteral("* ") : list->itemText(block) + u' ';
        }
        const auto format = block.blockFormat();
        if (format.hasProperty(QTextFormat::BlockTrailingHorizontalRulerWidth)) {
            lines << PrettyText::rule(PrettyText::DividerStyle(format.intProperty(DividerStyleProperty)));
            continue;
        }
        const int level = format.headingLevel();
        line += ReferenceFormats::fromBlock(block,markdown);
        lines << PrettyText::title(format.boolProperty(MainTitleProperty) ? -1 : qMin(level, 5), line);
    }
    return lines.join(u'\n');
}
namespace {
void writeHtmlRange(QXmlStreamWriter& xml, const QTextBlock& block, int first, int last)
{
    for (auto it = block.begin(); !it.atEnd(); ++it) {
        const auto run = it.fragment();
        const int from = qMax(first,run.position()-block.position());
        const int to = qMin(last,run.position()+run.length()-block.position());
        if (to <= from) continue;
        const auto format = run.charFormat();
        if (format.isImageFormat()) { ReferenceFormats::writeHtmlImage(xml,format.toImageFormat()); continue; }
        if (!format.anchorHref().isEmpty()) {
            xml.writeStartElement("a");
            xml.writeAttribute("href",format.anchorHref());
            if (format.hasProperty(ReferenceFormats::OriginalAddressProperty))
                xml.writeAttribute("data-pretty-address",ReferenceFormats::originalAddress(format));
            if (format.boolProperty(ReferenceFormats::BareLinkProperty)) xml.writeAttribute("data-pretty-bare","1");
        }
        const int emphasis = run.charFormat().intProperty(ExplicitEmphasisProperty);
        const int recordStyle = run.charFormat().intProperty(RecordEmphasisProperty);
        if (recordStyle) {
            xml.writeStartElement("span");
            xml.writeAttribute("style", recordStyle == PrettyText::Bold ? "font-weight:bold" : "font-style:italic");
        }
        if (emphasis & PrettyText::Bold) {
            xml.writeStartElement("strong");
            if (block.blockFormat().headingLevel()) {
                const auto f = run.charFormat();
                xml.writeAttribute("style", f.fontWeight() > QFont::Bold
                    ? QString("font-weight:%1").arg(f.fontWeight()) : QStringLiteral("text-decoration:underline"));
            }
        }
        if (emphasis & PrettyText::Italic)
            xml.writeStartElement("em");
        xml.writeCharacters(run.text().mid(from-(run.position()-block.position()),to-from));
        if (emphasis & PrettyText::Italic)
            xml.writeEndElement();
        if (emphasis & PrettyText::Bold)
            xml.writeEndElement();
        if (recordStyle)
            xml.writeEndElement();
        if (!format.anchorHref().isEmpty()) xml.writeEndElement();
    }
}

void writeHtmlRuns(QXmlStreamWriter& xml, const QTextBlock& block)
{
    for (const auto& name : block.blockFormat().property(ReferenceFormats::BookmarksProperty).toStringList()) {
        xml.writeStartElement("span");
        xml.writeAttribute("id",name);
        xml.writeEndElement();
    }
    qreal available = ReferenceFormats::pageWidth;
    const QTextCursor cursor(block);
    if (auto* table = cursor.currentTable()) {
        const auto column = table->cellAt(cursor).column();
        const auto widths = table->format().columnWidthConstraints();
        if (column >= 0 && column < widths.size()) available = widths[column].value(available) - 2*table->format().cellPadding();
    }
    const auto words = block.text();
    int start = 0;
    for (auto it = block.begin(); !it.atEnd(); ++it) {
        const auto part = it.fragment();
        if (!part.charFormat().isImageFormat()) continue;
        const auto image = part.charFormat().toImageFormat();
        const auto options = ReferenceFormats::options(image);
        if (!options.wrap || options.position != InlineReferences::Placement::Center) continue;
        const int at = part.position()-block.position();
        const qreal side = (available-image.width())/2 - 4;
        if (side < QFontMetricsF(block.document()->defaultFont()).horizontalAdvance(u'W')) continue;
        int end = words.indexOf(QChar::ObjectReplacementCharacter, at+1);
        if (end < 0) end = words.size();
        const auto spans = ReferenceFormats::centerLines(block,at+1,end,side,image.height());
        writeHtmlRange(xml,block,start,at);
        xml.writeStartElement("span");
        const auto width = options.percent ? QString::number(options.percent)+u'%' : QString::number(image.width())+"px";
        xml.writeAttribute("style",QStringLiteral("display:grid;grid-template-columns:minmax(0,1fr) %1 minmax(0,1fr);column-gap:4px;align-items:start").arg(width));
        xml.writeStartElement("span");
        xml.writeAttribute("style",QStringLiteral("grid-column:2;grid-row:1 / span %1").arg(qMax(1,int(spans.size()+1)/2)));
        ReferenceFormats::writeHtmlImage(xml,image,true);
        xml.writeEndElement();
        for (int i=0; i<spans.size(); ++i) {
            xml.writeStartElement("span");
            xml.writeAttribute("style",QStringLiteral("grid-column:%1;grid-row:%2;overflow-wrap:anywhere").arg(i%2 ? 3 : 1).arg(i/2+1));
            writeHtmlRange(xml,block,spans[i].first,spans[i].second);
            xml.writeEndElement();
        }
        xml.writeEndElement();
        start = spans.isEmpty() ? at+1 : spans.last().second;
    }
    writeHtmlRange(xml,block,start,words.size());
}

QString htmlText(const QDomElement &element)
{
    QTextDocument document;
    QTextCursor cursor(&document);
    const auto read = [&](const auto& self, QDomNode node, QTextCharFormat format) -> void {
        for (auto n = node.firstChild(); !n.isNull(); n = n.nextSibling()) {
            if (n.isText()) { cursor.insertText(n.nodeValue(),format); continue; }
            const auto e = n.toElement();
            const auto name = e.tagName();
            if (name == "img") {
                QTextImageFormat img;
                img.setName(e.attribute("data-pretty-source",e.attribute("src")));
                img.setProperty(ReferenceFormats::ImageOptionsProperty,e.attribute("data-pretty-options"));
                cursor.insertImage(img);
                continue;
            }
            if (name == "br" && (!n.previousSibling().isNull() || !n.nextSibling().isNull()))
                cursor.insertText(QString(QChar::LineSeparator),format);
            auto child = format;
            if (name == "strong") child.setFontWeight(QFont::Bold);
            if (name == "em") child.setFontItalic(true);
            if (name == "a") {
                child.setAnchor(true);
                child.setAnchorHref(e.attribute("data-pretty-address",e.attribute("href")));
                child.setProperty(ReferenceFormats::BareLinkProperty,e.attribute("data-pretty-bare") == "1");
            }
            self(self,n,child);
        }
    };
    read(read,element,QTextCharFormat());
    return ReferenceFormats::fromBlock(document.begin()).replace(QChar::LineSeparator,u'\n');
}

void writeHtmlTable(QXmlStreamWriter &xml, const QTextTable &table)
{
    const auto source = prettyTable(table);
    if (!source) return;
    const auto kind = source->border;
    QString borderName = QStringLiteral("fine");
    if (kind == PrettyTable::Border::Mixed) borderName = QStringLiteral("mixed");
    if (kind == PrettyTable::Border::Double) borderName = QStringLiteral("double");
    if (kind == PrettyTable::Border::Thick) borderName = QStringLiteral("thick");
    xml.writeStartElement("table");
    xml.writeAttribute("data-crumb-border", borderName);
    xml.writeAttribute("style", "border-collapse:collapse;table-layout:fixed;width:100%");
    xml.writeStartElement("colgroup");
    for (const int width : source->widths) {
        xml.writeEmptyElement("col");
        xml.writeAttribute("data-crumb-width", QString::number(width));
        xml.writeAttribute("style", QString("width:%1%").arg(100. * (width + 2) / (source->width() - table.columns() - 1)));
    }
    xml.writeEndElement();
    xml.writeStartElement("tbody");
    for (int r = 0; r < table.rows(); ++r) {
        xml.writeStartElement("tr");
        for (int c = 0; c < table.columns(); ++c) {
            xml.writeStartElement("td");
            const auto cell = table.cellAt(r, c);
            const auto fmt = cell.format().toTableCellFormat();
            xml.writeAttribute("style", QString("vertical-align:top;white-space:pre-wrap;overflow-wrap:anywhere;padding:0.15em 0.4em;"
                "border-color:currentColor;border-style:%1;border-width:%2px %3px %4px %5px")
                .arg(kind == PrettyTable::Border::Double ? "double" : "solid")
                .arg(fmt.topBorder()).arg(fmt.rightBorder()).arg(fmt.bottomBorder()).arg(fmt.leftBorder()));
            const auto last = cell.lastCursorPosition().block();
            for (auto b = cell.firstCursorPosition().block(); b.isValid(); b = b.next()) {
                xml.writeStartElement("p");
                xml.writeAttribute("style", "margin:0");
                writeHtmlRuns(xml, b);
                xml.writeEndElement();
                if (b == last) break;
            }
            xml.writeEndElement();
        }
        xml.writeEndElement();
    }
    xml.writeEndElement();
    xml.writeEndElement();
}

QString readHtmlTable(const QDomElement &table)
{
    const auto rows = table.elementsByTagName("tr");
    QList<QStringList> content;
    int count = 0;
    for (int r = 0; r < rows.size(); ++r) {
        QStringList cells;
        for (auto td = rows.at(r).firstChildElement(); !td.isNull(); td = td.nextSiblingElement()) {
            if (td.tagName() != "td" && td.tagName() != "th") continue;
            QStringList paragraphs;
            for (auto p = td.firstChildElement("p"); !p.isNull(); p = p.nextSiblingElement("p"))
                paragraphs.append(htmlText(p));
            cells.append(paragraphs.isEmpty() ? htmlText(td) : joinCellParagraphs(paragraphs));
        }
        count = qMax(count, int(cells.size()));
        content.append(cells);
    }
    const auto kind = table.attribute("data-crumb-border");
    const auto border = kind == "double" ? PrettyTable::Border::Double : kind == "thick" ? PrettyTable::Border::Thick
        : kind == "mixed" ? PrettyTable::Border::Mixed : PrettyTable::Border::Fine;
    auto model = PrettyTable::Table::create(content.size(), count, qMax(120, count * 4 + 1), border);
    if (!model) return table.text();
    QList<int> widths;
    qint64 total = 1;
    const auto columns = table.firstChildElement("colgroup").elementsByTagName("col");
    for (int c = 0; c < columns.size(); ++c) {
        const int width = columns.at(c).toElement().attribute("data-crumb-width").toInt();
        if (width < 1) break;
        total += qint64(width) + 3;
        widths.append(width);
    }
    if (widths.size() == count && total <= PrettyTable::Table::maxWidth) model->widths = widths;
    for (int r = 0; r < content.size(); ++r)
        for (int c = 0; c < content[r].size(); ++c)
            model->rows[r][c] = content[r][c];
    return model->fitImportedContents() ? model->render().lines.join(u'\n') : model->normalText();
}
}

void writeHtmlDivider(QXmlStreamWriter& xml, PrettyText::DividerStyle style)
{
    xml.writeEmptyElement("hr");
    const bool thick = style == PrettyText::DividerStyle::Thick, twice = style == PrettyText::DividerStyle::Double;
    xml.writeAttribute("data-pretty-divider", twice ? "double" : thick ? "thick" : "fine");
    xml.writeAttribute("style", QString("width:100%;border:0;border-top:%1 currentColor")
        .arg(twice ? "3px double" : thick ? "3px solid" : "1px solid"));
}

QByteArray toHtml(const QTextDocument& document)
{
    QByteArray bytes;
    QXmlStreamWriter xml(&bytes);
    xml.writeDTD("<!DOCTYPE html>");
    xml.writeStartElement("html");
    xml.writeStartElement("head");
    xml.writeEmptyElement("meta");
    xml.writeAttribute("charset", "utf-8");
    xml.writeEmptyElement("meta");
    xml.writeAttribute("name", "generator");
    xml.writeAttribute("content", "Pretty Writer™ Pretty Text v2");
    xml.writeEndElement();
    xml.writeStartElement("body");
    auto fontFamily = [](QString family) {
        family.replace(u'\\', QStringLiteral("\\\\")).replace(u'\'', QStringLiteral("\\'"));
        return QStringLiteral("font-family:'") + family + u'\'';
    };
    xml.writeAttribute("style", fontFamily(document.defaultFont().family()) +
                       QString(";font-size:%1pt").arg(document.defaultFont().pointSizeF()));
    for (const auto &element : documentElements(document)) {
        if (element.table) {
            writeHtmlTable(xml, *element.table);
            continue;
        }
        const auto b = element.paragraph;
        const auto format = b.blockFormat();
        if (MonoblockExport::isCode(format)) {
            if (!b.previous().isValid() || !MonoblockExport::same(b.previous().blockFormat(), format)) {
                xml.writeStartElement("pre");
                xml.writeAttribute("data-language", MonoblockExport::language(format));
                xml.writeAttribute("style", QStringLiteral("white-space:pre;margin:0;") +
                                   fontFamily(b.charFormat().font().family()) + QStringLiteral(",monospace"));
                xml.writeStartElement("code");
            } else xml.writeCharacters(QStringLiteral("\n"));
            xml.writeCharacters(b.text());
            if (!b.next().isValid() || !MonoblockExport::same(b.next().blockFormat(), format)) {
                xml.writeEndElement();
                xml.writeEndElement();
            }
            continue;
        }
        if (format.hasProperty(QTextFormat::BlockTrailingHorizontalRulerWidth)) {
            writeHtmlDivider(xml, PrettyText::DividerStyle(format.intProperty(DividerStyleProperty)));
            continue;
        }
        const int level = format.headingLevel();
        xml.writeStartElement(level ? "h" + QString::number(level) : QStringLiteral("p"));
        if (format.boolProperty(MainTitleProperty))
            xml.writeAttribute("class", "main-title");
        auto first = b.begin();
        const auto font = level || first.atEnd() ? b.charFormat().font() : first.fragment().charFormat().font();
        QString style = QStringLiteral("white-space:pre-wrap;margin:0");
        if (level) style += u';' + fontFamily(font.resolve(document.defaultFont()).family());
        style += QString(";margin-top:%1pt;margin-bottom:%2pt")
                     .arg(format.topMargin() * 0.75)
                     .arg(format.bottomMargin() * 0.75);
        if (font.pointSizeF() > 0)
            style += QString(";font-size:%1pt").arg(font.pointSizeF());
        if (format.lineHeightType() == QTextBlockFormat::FixedHeight)
            style += QString(";line-height:%1pt").arg(format.lineHeight() * 0.75);
        xml.writeAttribute("style", style);
        if (first.atEnd())
            xml.writeEmptyElement("br");
        writeHtmlRuns(xml, b);
        xml.writeEndElement();
    }
    xml.writeEndElement();
    xml.writeEndElement();
    return bytes;
}

std::optional<QString> fromPrettyHtml(const QString& html)
{
    if (!html.contains("Pretty Writer™ Pretty Text v2") && !html.contains("Pretty Writer™ Pretty Text"))
        return {};
    QDomDocument document;
    if (!readFormattedXml(html.toUtf8(), document))
        return {};
    const auto root = document.documentElement();
    const auto markers = root.firstChildElement("head").elementsByTagName("meta");
    bool ours = false;
    for (int i = 0; i < markers.size(); ++i) {
        const auto meta = markers.at(i).toElement();
        ours |= meta.attribute("name") == "generator" && (meta.attribute("content") == "Pretty Writer™ Pretty Text v2"
            || meta.attribute("content") == "Pretty Writer™ Pretty Text");
    }
    if (!ours)
        return {};
    QStringList lines;
    const auto body = root.firstChildElement("body");
    for (auto p = body.firstChildElement(); !p.isNull(); p = p.nextSiblingElement()) {
        const auto tag = p.tagName();
        if (tag == "pre") {
            const auto open = Monoblock::opening(p.attribute("data-language"));
            lines.append(Monoblock::enclose(open.isEmpty() ? Monoblock::opening() : open, p.text().split(u'\n')));
            continue;
        }
        if (tag == "table") {
            lines << readHtmlTable(p);
            continue;
        }
        if (tag == "hr") {
            const auto style = p.attribute("data-pretty-divider");
            lines.append(PrettyText::rule(style == "double" ? PrettyText::DividerStyle::Double
                : style == "thick" ? PrettyText::DividerStyle::Thick : PrettyText::DividerStyle::Fine));
            continue;
        }
        int heading = tag.startsWith(u'h') ? tag.mid(1).toInt() : 0;
        if (heading == 1 && p.attribute("class") == "main-title")
            heading = -1;
        lines << PrettyText::title(heading, htmlText(p));
    }
    return lines.join(u'\n');
}
}
