#include "referenceformats.h"
#include <QTextDocument>
#include <QFontMetricsF>
#include <QTextDocumentFragment>
#include <QTextLayout>
#include <QTextTable>

namespace ReferenceFormats {
namespace {
qreal textWidth(const QTextCursor& cursor, qreal page)
{
    const auto* table = cursor.currentTable();
    if (!table) return page;
    const auto cell = table->cellAt(cursor);
    const auto layout = table->format();
    const auto columns = layout.columnWidthConstraints();
    if (cell.column() < 0 || cell.column() >= columns.size()) return page;
    return qMax(1.,columns[cell.column()].value(page) - 2*layout.cellPadding());
}

void centeredWrap(QTextCursor cursor, const QTextImageFormat& image, qreal available)
{
    const qreal gap = 4;
    const qreal side = (available-image.width())/2;
    const auto font = cursor.document()->defaultFont();
    if (side <= gap + QFontMetricsF(font).horizontalAdvance(u'W')) {
        auto para = cursor.blockFormat();
        if (!cursor.atBlockStart()) cursor.insertBlock();
        auto center = para;
        center.setAlignment(Qt::AlignHCenter);
        cursor.setBlockFormat(center);
        cursor.insertImage(image);
        if (!cursor.atBlockEnd()) cursor.insertBlock(para);
        return;
    }
    const auto block = cursor.block();
    const int start = cursor.positionInBlock();
    int end = block.text().indexOf(QChar::ObjectReplacementCharacter,start);
    if (end < 0) end = block.length()-1;
    const auto spans = centerLines(block,start,end,side-gap,image.height());
    QList<QTextDocumentFragment> halves;
    for (const auto& range : spans) {
        auto part = cursor;
        part.setPosition(block.position()+range.first);
        part.setPosition(block.position()+range.second,QTextCursor::KeepAnchor);
        halves.append(part.selection());
    }
    const int consumed = spans.isEmpty() ? 0 : spans.last().second-start;
    cursor.setPosition(block.position()+start+consumed,QTextCursor::KeepAnchor);
    cursor.removeSelectedText();
    QTextTableFormat table;
    table.setBorder(0);
    table.setCellPadding(0);
    table.setCellSpacing(0);
    table.setWidth(QTextLength(QTextLength::FixedLength,available));
    const auto fixed = [](qreal w) { return QTextLength(QTextLength::FixedLength,w); };
    table.setColumnWidthConstraints({fixed(side),fixed(image.width()),fixed(side)});
    const int rows = qMax(1,int(halves.size()+1)/2);
    auto* frame = cursor.insertTable(rows,3,table);
    if (rows>1) frame->mergeCells(0,1,rows,1);
    frame->cellAt(0,1).firstCursorPosition().insertImage(image);
    for (int i=0; i<halves.size(); ++i) {
        auto cell = frame->cellAt(i/2,i%2 ? 2 : 0);
        auto fmt = cell.format().toTableCellFormat();
        if (i%2) fmt.setLeftPadding(gap);
        else fmt.setRightPadding(gap);
        cell.setFormat(fmt);
        cell.firstCursorPosition().insertFragment(halves[i]);
    }
}
}

void preparePdf(QTextDocument& doc, qreal available)
{
    struct Picture { int position; QTextImageFormat image; };
    QList<Picture> pictures;
    for (auto block=doc.begin(); block.isValid(); block=block.next()) for (auto it=block.begin(); !it.atEnd(); ++it) {
        const auto fragment = it.fragment();
        if (fragment.charFormat().isImageFormat()) pictures.append({fragment.position(),fragment.charFormat().toImageFormat()});
    }
    available = qMax(1.,available-2*doc.documentMargin());
    for (auto it=pictures.crbegin(); it!=pictures.crend(); ++it) {
        QTextCursor cursor(&doc);
        cursor.setPosition(it->position);
        const auto before = cursor.blockFormat();
        auto img = it->image;
        const auto opt = options(img);
        const auto width = textWidth(cursor,available);
        if (!opt.pixels.isValid() && img.width()>0 && img.height()>0) {
            const auto actual = doc.resource(QTextDocument::ImageResource,QUrl(img.name())).value<QImage>();
            const auto size = opt.size(img.boolProperty(ImageUnavailableProperty) ? QSizeF{} : QSizeF(actual.size()),width);
            img.setWidth(size.width());
            img.setHeight(size.height());
        }
        cursor.deleteChar();
        if (opt.wrap && opt.position == InlineReferences::Placement::Center) { centeredWrap(cursor,img,width); continue; }
        if (opt.wrap) {
            cursor.insertImage(img,opt.position == InlineReferences::Placement::Right ? QTextFrameFormat::FloatRight : QTextFrameFormat::FloatLeft);
            continue;
        }
        if (!cursor.atBlockStart()) cursor.insertBlock(before);
        auto illustration = before;
        illustration.setAlignment(opt.position == InlineReferences::Placement::Center ? Qt::AlignHCenter
                                : opt.position == InlineReferences::Placement::Right ? Qt::AlignRight : Qt::AlignLeft);
        cursor.setBlockFormat(illustration);
        cursor.insertImage(img);
        if (!cursor.atBlockEnd()) cursor.insertBlock(before);
    }
}
}
