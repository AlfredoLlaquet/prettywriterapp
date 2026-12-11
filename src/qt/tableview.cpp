#include "tableview.h"
#include "manuscriptlinks.h"
#include <QApplication>
#include <QFontMetricsF>
#include <QPainter>
#include <QPalette>
#include <algorithm>
#include <cmath>
#include <limits>

using namespace TableView;

int Row::Cell::visible(int source, bool composition) const
{
    const int v = content.visibleOffset(source);
    if (draftAt < 0 || v < draftAt) return v;
    if (v == draftAt) return v + (composition ? draftCursor : 0);
    return v + draftSize;
}

int Row::Cell::source(int v) const
{
    if (draftAt >= 0 && v > draftAt) v -= qMin(draftSize, v - draftAt);
    return content.caretAfter(v);
}

int Row::Cell::lineAt(int v, bool trailing) const
{
    auto after = std::upper_bound(lines.cbegin(), lines.cend(), v,
        [](int index, const Line& line) { return index < line.start(); });
    const int i = qMax(0, int(after - lines.cbegin()) - 1);
    if (trailing && i > 0 && lines[i].start() == v && lines[i-1].start() + lines[i-1].length() == v && lines[i-1].picture < 0) return i-1;
    return i;
}

Row::Row(const PrettyTable::Table& table, int row, qreal width, const QFont& font, QPaintDevice* device,
         int blankPercent, PrettyTable::Position fresh, const Draft& draft, int marginPercent, const Media& media)
    : paragraph_(media.paragraph), row_(row), border_(table.border)
{
    const QFontMetricsF metrics(font, device);
    const qreal normal = qMax(1., std::ceil(metrics.height()));
    const qreal padY = paragraph_ ? 0 : 3;
    width = qMax(1., width);
    height_ = normal + 2 * padY;
    // Retain a readable minimum for a very narrow column. Extra width is
    // distributed in manuscript proportions among the remaining columns.
    const qreal padding = qMax(2., metrics.horizontalAdvance(u' '));
    const qreal minimum = std::ceil(qMax(metrics.horizontalAdvance(u'W'), metrics.height()*1.5) + 2*padding);
    qreal remaining = qMax(width, minimum * table.widths.size());
    int units = table.width() - 1;
    QList<int> sorted = table.widths;
    std::sort(sorted.begin(), sorted.end());
    for (int chars : sorted) {
        if (remaining * (chars+3) >= minimum * units) break;
        units -= chars+3;
        remaining -= minimum;
    }
    const qreal unit = units ? remaining / units : 0;
    edges_.append(0);
    for (int col = 0; col < table.widths.size(); ++col) {
        const qreal left = edges_.last();
        const qreal right = left + qMax(minimum, unit * (table.widths[col] + 3));
        edges_.append(right);
        const qreal padX = paragraph_ ? 0 : qMin(qMax(2., metrics.horizontalAdvance(u' ')), (right - left) / 5);
        auto& cell = cells_.emplace_back();
        const auto& source = table.rows[row][col];
        cell.content = PrettyText::analyze(source, media.generic);
        QString words = cell.content.words;
        auto styles = cell.content.styles;
        QList<QTextLayout::FormatRange> ranges = media.fields;
        if (draft.column == col && !draft.text.isEmpty()) {
            cell.draftAt = cell.content.visibleOffset(draft.offset);
            cell.draftSize = draft.text.size();
            cell.draftCursor = draft.cursor;
            words.insert(cell.draftAt, draft.text);
            styles.insert(cell.draftAt, cell.draftSize, cell.content.styleAtCaret(draft.offset));
            for (auto format : draft.formats) {
                format.start += cell.draftAt;
                ranges.append(format);
            }
        }
        QList<InlineReferences::Reference> images;
        for (const auto& ref : InlineReferences::parse(source)) {
            if (ref.kind == InlineReferences::Kind::Image) { images.append(ref); continue; }
            QTextCharFormat ink;
            ink.setFontUnderline(true);
            const int a = cell.visible(ref.labelStart), b = cell.visible(ref.labelEnd);
            ranges.append({a, b-a, ink});
        }
        for (const auto& link : ManuscriptLinks::findAll(words)) {
            QTextCharFormat ink;
            ink.setFontUnderline(true);
            ranges.append({link.start, link.end - link.start, ink});
        }
        for (int i = 0; i < styles.size();) {
            const auto mask = styles[i];
            int end = i + 1;
            while (end < styles.size() && styles[end] == mask) ++end;
            QTextCharFormat format;
            if (mask & PrettyText::Bold) format.setFontWeight(QFont::Bold);
            if (mask & PrettyText::Italic) format.setFontItalic(true);
            if (mask) ranges.prepend({i, end - i, format});
            i = end;
        }
        qreal y = padY;
        if (!images.isEmpty() && media.cache) {
            y = illustrate(cell, words, images, ranges, left + padX, y, qMax(1., right-left-2*padX),
                           normal * marginPercent / 100., font, device, media);
            height_ = qMax(height_, y + padY);
            continue;
        }
        for (int start = 0; start <= words.size();) {
            int end = words.indexOf(u'\n', start);
            if (end < 0) end = words.size();
            auto face = font;
            if (!words.isEmpty() && end == start && !(fresh.row == row && fresh.column == col && cell.visible(fresh.offset) == start)) {
                if (face.pixelSize() > 0) face.setPixelSize(qMax(1, qRound(face.pixelSize() * blankPercent / 100.)));
                else face.setPointSizeF(qMax(1., face.pointSizeF() * blankPercent / 100.));
            }
            auto layout = std::make_unique<QTextLayout>(words.mid(start, end-start), face, device);
            QTextOption options;
            options.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
            options.setFlags(QTextOption::IncludeTrailingSpaces);
            layout->setTextOption(options);
            QList<QTextLayout::FormatRange> local;
            for (const auto& format : ranges) {
                const int a = qMax(start, format.start), b = qMin(end, format.start + format.length);
                if (b > a) local.append({a - start, b - a, format.format});
            }
            layout->setFormats(local);
            layout->setCacheEnabled(true);
            layout->beginLayout();
            for (;;) {
                auto line = layout->createLine();
                if (!line.isValid()) break;
                line.setLeadingIncluded(true);
                line.setLineWidth(qMax(1., right - left - 2 * padX));
                line.setPosition({left + padX, y});
                cell.lines.append({line, start});
                y += line.height();
            }
            layout->endLayout();
            y += normal * marginPercent / 100.;
            cell.paragraphs.push_back({start, std::move(layout)});
            start = end + 1;
        }
        height_ = qMax(height_, y + padY);
    }
    steps_ = qMax(1, qRound(height_ / normal));
}

QRectF Row::picture(int column, int offset) const
{
    for (const auto& image : cells_[column].pictures)
        if (offset == image.source) return image.box;
    return {};
}

QRectF Row::caret(int column, int offset, bool trailing) const
{
    const auto& cell = cells_[column];
    const int v = cell.visible(offset, true);
    const auto& line = cell.lines[cell.lineAt(v, trailing)];
    if (line.picture >= 0) {
        const auto& image = cell.pictures[line.picture];
        const qreal x = offset <= image.source ? image.box.left() : image.box.right();
        return {x, image.box.top(), 1, image.box.height()};
    }
    return {line.text.cursorToX(v - line.paragraphStart), line.text.y(), 1, line.text.height()};
}

PrettyTable::Position Row::hit(QPointF point, bool onCharacter, bool* trailing) const
{
    const auto it = std::upper_bound(edges_.cbegin(), edges_.cend(), point.x());
    const int col = qBound(0, int(it - edges_.cbegin()) - 1, int(cells_.size()) - 1);
    const auto& cell = cells_[col];
    for (const auto& image : cell.pictures) {
        // The pointer addresses a viewport pixel. Qt rounds the picture
        // edges when painting a percentage width, so the first painted
        // pixel can lie just to the left of the fractional layout edge.
        if (image.box.toRect().contains(point.toPoint())) return {row_, col, image.source};
    }
    int low = 0, high = int(cell.lines.size());
    while (low + 1 < high) {
        const int mid = (low + high) / 2;
        if (cell.top(mid) <= point.y()) low = mid;
        else high = mid;
    }
    const int index = cell.spanAt(low, point.x());
    const auto& line = cell.lines[index];
    if (line.picture >= 0) {
        if (onCharacter) return {};
        const auto& image = cell.pictures[line.picture];
        return {row_, col, point.x() < image.box.center().x() ? image.source : image.end};
    }
    if (onCharacter && !line.text.naturalTextRect().contains(point)) return {};
    const int v = line.paragraphStart + line.text.xToCursor(point.x(), onCharacter ? QTextLine::CursorOnCharacter : QTextLine::CursorBetweenCharacters);
    if (trailing) *trailing = cell.lines[cell.lineAt(v)].start() != line.start();
    const int offset = onCharacter ? cell.content.source.value(cell.content.visibleOffset(cell.source(v)), cell.source(v)) : cell.source(v);
    return {row_, col, offset};
}

qreal Row::Cell::top(int index) const
{
    const auto& line = lines[index];
    return line.picture < 0 ? line.text.y() : pictures[line.picture].lineTop;
}

// A centered picture can split one visual line into two text spans.
// Moving vertically visits that baseline once, using the nearest span.
int Row::Cell::spanAt(int index, qreal x) const
{
    const qreal y = top(index);
    while (index > 0 && top(index - 1) == y) --index;
    int best = index;
    qreal distance = std::numeric_limits<qreal>::max();
    for (int i = index; i < lines.size() && top(i) == y; ++i) {
        const auto& line = lines[i];
        if (line.picture >= 0) continue;
        const auto rect = line.text.rect();
        const qreal dx = qMax(0., qMax(rect.left() - x, x - rect.right()));
        if (dx < distance) { best = i; distance = dx; }
    }
    return best;
}

int Row::Cell::offsetAt(int index, qreal x, bool& trailing) const
{
    index = spanAt(index, x);
    const auto& line = lines[index];
    if (line.picture >= 0) {
        trailing = false;
        return pictures[line.picture].source;
    }
    const int v = line.paragraphStart + line.text.xToCursor(x);
    trailing = lineAt(v) != index;
    return source(v);
}

int Row::move(int column, int offset, int delta, qreal x, bool trailing, bool& newTrailing) const
{
    const auto& cell = cells_[column];
    const int current = cell.lineAt(cell.visible(offset), trailing);
    int index = current + delta;
    while (index >= 0 && index < cell.lines.size() && cell.top(index) == cell.top(current)) index += delta;
    if (index < 0 || index >= cell.lines.size()) return -1;
    return cell.offsetAt(index, x, newTrailing);
}

int Row::enter(int column, bool bottom, qreal x, bool& trailing) const
{
    const auto& cell = cells_[column];
    return cell.offsetAt(bottom ? int(cell.lines.size()) - 1 : 0, x, trailing);
}

int Row::edge(int column, int offset, bool end, bool trailing) const
{
    const auto& cell = cells_[column];
    const auto& line = cell.lines[cell.lineAt(cell.visible(offset), trailing)];
    return cell.source(line.start() + (end ? line.length() : 0));
}

void Row::stroke(QPainter& painter, QLineF line, bool outer) const
{
    const bool heavy = border_ == PrettyTable::Border::Thick || (outer && border_ == PrettyTable::Border::Mixed);
    auto pen = painter.pen();
    pen.setWidthF(heavy ? 2 : 1);
    pen.setCapStyle(Qt::FlatCap);
    painter.setPen(pen);
    if (border_ == PrettyTable::Border::Double) {
        const bool vertical = line.x1() == line.x2();
        const QPointF d(vertical ? 1.3 : 0, vertical ? 0 : 1.3);
        painter.drawLine(line.translated(d));
        painter.drawLine(line.translated(-d));
    } else painter.drawLine(line);
}

void Row::drawHorizontal(QPainter& painter, QPointF origin, bool first, bool last) const
{
    for (int i = 0; i < edges_.size(); ++i) {
        const auto center = origin + QPointF(edges_[i], 0);
        stroke(painter, {center - QPointF(0, first ? 0 : 2), center + QPointF(0, last ? 0 : 2)}, i == 0 || i + 1 == edges_.size());
    }
    stroke(painter, {origin, origin + QPointF(width(), 0)}, first || last);
}

void Row::draw(QPainter& painter, QPointF origin, const QList<Highlight>& highlights) const
{
    for (int col = 0; col < int(cells_.size()); ++col) {
        const auto& cell = cells_[col];
        painter.save();
        painter.setClipRect(QRectF(origin + QPointF(edges_[col], 0), QSizeF(edges_[col+1]-edges_[col], height_)), Qt::IntersectClip);
        for (const auto& image : cell.pictures) {
            const auto box = image.box.translated(origin);
            ManuscriptImages::draw(painter, box, image.pixels, image.address, QApplication::palette());
            for (const auto& mark : highlights) {
                if (!mark.selection || mark.column != col || mark.first > image.source || mark.last < image.end)
                    continue;
                painter.save();
                painter.setBrush(Qt::NoBrush);
                painter.setPen(QPen(mark.format.foreground(), 4));
                painter.drawRect(box.adjusted(2, 2, -2, -2));
                painter.setPen(QPen(mark.format.background(), 2));
                painter.drawRect(box.adjusted(1, 1, -1, -1));
                painter.restore();
                break;
            }
        }
        for (const auto& p : cell.paragraphs) {
            QList<QTextLayout::FormatRange> ranges;
            for (const auto& mark : highlights) {
                if (mark.column != col) continue;
                const int a = qMax(0, cell.visible(mark.first) - p.start);
                const int b = qMin(int(p.layout->text().size()), cell.visible(mark.last) - p.start);
                if (a < b) ranges.append({a, b-a, mark.format});
            }
            p.layout->draw(&painter, origin, ranges);
        }
        painter.restore();
    }
    if (paragraph_) return;
    for (int i = 0; i < edges_.size(); ++i) {
        QPointF top = origin + QPointF(edges_[i], 0);
        stroke(painter, {top, top + QPointF(0, height_)}, i == 0 || i + 1 == edges_.size());
    }
}
