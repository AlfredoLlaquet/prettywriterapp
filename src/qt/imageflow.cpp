#include "tableview.h"
#include <QFontMetricsF>

using namespace TableView;

// Lay out each text portion between image anchors. A centered float supplies
// two reading spans on the same baseline. Both keep normal source positions
// for selection, keyboard movement, and mouse hit testing.
qreal Row::illustrate(Cell& cell, const QString& words, const QList<InlineReferences::Reference>& images,
                      const QList<QTextLayout::FormatRange>& ranges, qreal x, qreal y, qreal width,
                      qreal margin, const QFont& font, QPaintDevice* device, const Media& media)
{
    const QFontMetricsF metrics(font, device);
    const qreal gap = media.imageSpacing;
    QRectF floated;
    const auto addText = [&](int start, int end) {
        auto layout = std::make_unique<QTextLayout>(words.mid(start, end - start), font, device);
        QTextOption options;
        options.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
        if (media.tabWidth > 0) options.setTabStopDistance(media.tabWidth);
        layout->setTextOption(options);
        QList<QTextLayout::FormatRange> formats;
        for (const auto& mark : ranges) {
            const int a = qMax(start, mark.start), b = qMin(end, mark.start + mark.length);
            if (b > a) formats.append({a-start, b-a, mark.format});
        }
        layout->setFormats(formats);
        layout->beginLayout();
        auto line = layout->createLine();
        while (line.isValid()) {
            QList<QPair<qreal,qreal>> spans;
            if (floated.isValid() && y < floated.bottom()) {
                const auto before = floated.left() - x, after = x + width - floated.right();
                if (before >= metrics.horizontalAdvance(u'W')) spans.append({x,before});
                if (after >= metrics.horizontalAdvance(u'W')) spans.append({floated.right(),after});
                if (spans.isEmpty()) { y = floated.bottom(); continue; }
            } else spans.append({x,width});
            qreal pitch = 0;
            for (const auto& span : spans) {
                if (!line.isValid()) break;
                line.setLeadingIncluded(true);
                line.setLineWidth(span.second);
                line.setPosition({span.first, y});
                cell.lines.append({line, start});
                pitch = qMax(pitch, line.height());
                line = layout->createLine();
            }
            y += pitch;
        }
        layout->endLayout();
        cell.paragraphs.push_back({start,std::move(layout)});
    };
    int imageIndex = 0, start = 0;
    for (;;) {
        int nextImage = int(words.size());
        if (imageIndex < images.size()) {
            nextImage = cell.content.visibleOffset(images[imageIndex].start);
            if (cell.draftAt >= 0 && nextImage >= cell.draftAt) nextImage += cell.draftSize;
        }
        const int newline = words.indexOf(u'\n', start);
        const int end = newline >= 0 ? qMin(newline, nextImage) : nextImage;
        // Only a real, empty paragraph supplies an empty text line. The
        // boundary beside an image is already a complete caret stop.
        if (start < end || ((end == words.size() || end == newline) && (!start || words[start-1] == u'\n')))
            addText(start, end);
        if (end == words.size()) break;
        if (end == newline) {
            if (floated.isValid()) y = qMax(y, floated.bottom());
            floated = {};
            y += margin;
        } else {
            const auto& image = images[imageIndex++];
            const auto pixels = media.cache->load(InlineReferences::resolve(image.address, media.manuscript));
            auto size = image.image.size(pixels.size(), width);
            if (size.width() > width) size *= width / size.width();
            if (floated.isValid()) y = qMax(y, floated.bottom());
            const qreal space = image.image.wrap ? gap : 0;
            qreal left = x;
            if (image.image.position == InlineReferences::Placement::Center) left += (width - size.width()) / 2;
            if (image.image.position == InlineReferences::Placement::Right) left += width - size.width();
            const QRectF box(QPointF(left, y + space), size);
            cell.lines.append({{}, end, int(cell.pictures.size())});
            cell.pictures.append({image.start, image.end, box, pixels, image.address, y});
            if (image.image.wrap) floated = box.adjusted(-space, -space, space, space);
            else { y = box.bottom(); floated = {}; }
        }
        start = end + 1;
    }
    return qMax(y, floated.isValid() ? floated.bottom() : y) + margin;
}
