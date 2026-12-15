#include "referenceformats.h"
#include "formattables.h"
#include <QPalette>
#include <QTextDocument>
#include <QFontMetricsF>
#include <QTextDocumentFragment>
#include <QTextLayout>
#include <QTextTable>

namespace ReferenceFormats {
namespace {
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
    DocumentFormats::containPicturesBeforePdfTables(doc);
    struct Picture { int position; QTextImageFormat image; };
    QList<Picture> pictures;
    QList<QPair<int, int>> links;
    for (auto block=doc.begin(); block.isValid(); block=block.next()) for (auto it=block.begin(); !it.atEnd(); ++it) {
        const auto fragment = it.fragment();
        if (fragment.charFormat().isImageFormat()) {
            for (int i = 0; i < fragment.length(); ++i)
                pictures.append({fragment.position() + i, fragment.charFormat().toImageFormat()});
        } else if (!fragment.charFormat().anchorHref().isEmpty()) {
            links.append({fragment.position(), fragment.length()});
        }
    }
    // The exported document uses plain text runs for links. Qt draws them
    // with the normal text color unless the run specifies its own ink.
    QTextCharFormat link;
    link.setForeground(printPalette().link());
    for (const auto& range : links) {
        QTextCursor cursor(&doc);
        cursor.setPosition(range.first);
        cursor.setPosition(range.first + range.second, QTextCursor::KeepAnchor);
        cursor.mergeCharFormat(link);
    }
    available = qMax(1.,available-2*doc.documentMargin());
    for (auto it=pictures.crbegin(); it!=pictures.crend(); ++it) {
        QTextCursor cursor(&doc);
        cursor.setPosition(it->position);
        const auto before = cursor.blockFormat();
        auto img = it->image;
        const auto opt = options(img);
        const auto* table = cursor.currentTable();
        const auto width = availableWidth(cursor, available, table ? table->format().cellPadding() : 0);
        const auto size = pictureSize(doc, img, width);
        img.setWidth(size.width());
        img.setHeight(size.height());
        const bool wrap = opt.wrap && !isPictureParagraph(cursor.block());
        cursor.deleteChar();
        if (wrap && opt.position == InlineReferences::Placement::Center) { centeredWrap(cursor,img,width); continue; }
        if (wrap) {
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
