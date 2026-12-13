#pragma once

#include "prettytable.h"
#include "manuscriptimages.h"
#include "prettytext.h"
#include <QTextLayout>
#include <memory>
#include <vector>

class QPainter;

namespace TableView {

// A row in the writing window. All coordinates and soft breaks in this class
// belong to the screen. The manuscript's character grid supplies cell contents
// and relative column widths, never a list of screen lines.
struct Draft {
    int column = -1, offset = 0, cursor = 0;
    QString text;
    QList<QTextLayout::FormatRange> formats;
};

struct Highlight {
    int column, first, last; // logical cell offsets
    QTextCharFormat format;
    bool selection = false;
};

struct Media {
    ManuscriptImages::Cache* cache = nullptr;
    QString manuscript;
    bool paragraph = false, generic = false;
    QList<QTextLayout::FormatRange> fields;
    qreal imageSpacing = 0;
    qreal tabWidth = 0;
};

class Row {
public:
    Row(const PrettyTable::Table& table, int row, qreal width, const QFont& font, QPaintDevice* device,
        int blankPercent, PrettyTable::Position fresh, const Draft& draft, int marginPercent = 0, const Media& media = {});
    qreal height() const { return height_; }
    int steps() const { return steps_; }
    QRectF picture(int column, int offset) const;
    QRectF character(int column, int offset) const;
    QRectF caret(int column, int offset, bool trailing = false) const;
    PrettyTable::Position hit(QPointF point, bool onCharacter = false, bool* trailing = nullptr) const;
    bool onBorder(QPointF point) const;
    int move(int column, int offset, int delta, qreal x, bool trailing, bool& newTrailing) const;
    int enter(int column, bool bottom, qreal x, bool& trailing) const;
    int edge(int column, int offset, bool end, bool trailing) const;
    const QTextLayout* paragraphLayout() const;
    int visualLine(int column, int source, bool trailing = false) const;
    void draw(QPainter& painter, QPointF origin, const QList<Highlight>& highlights,
              const QColor& suggestion = {}) const;
    void drawHorizontal(QPainter& painter, QPointF origin, bool first, bool last) const;
    qreal width() const { return edges_.last(); }
    int number() const { return row_; }

private:
    struct Paragraph {
        int start;
        std::unique_ptr<QTextLayout> layout;
    };
    struct Line {
        QTextLine text;
        int paragraphStart;
        // Picture lines have a source position and a rectangle, but no text run.
        int picture = -1;
        int start() const { return picture < 0 ? paragraphStart + text.textStart() : paragraphStart; }
        int length() const { return picture < 0 ? text.textLength() : 1; }
    };
    struct Cell {
        struct Picture { int source, end; QRectF box; QImage pixels; QString address; qreal lineTop; };
        QList<Picture> pictures;
        PrettyText::Line content;
        std::vector<Paragraph> paragraphs;
        QList<Line> lines;
        int draftAt = -1, draftSize = 0, draftCursor = 0;
        int visible(int source, bool composition = false) const;
        int source(int visible) const;
        int lineAt(int visible, bool trailing = false) const;
        qreal top(int index) const;
        int spanAt(int index, qreal x) const;
        int offsetAt(int line, qreal x, bool& trailing) const;
    };
    qreal illustrate(Cell& cell, const QString& words, const QList<InlineReferences::Reference>& images,
                     const QList<QTextLayout::FormatRange>& ranges, qreal x, qreal y, qreal width,
                     qreal margin, const QFont& font, QPaintDevice* device, const Media& media);
    bool paragraph_ = false;
    void stroke(QPainter& painter, QLineF line, bool outer) const;
    int row_;
    PrettyTable::Border border_;
    QList<qreal> edges_;
    std::vector<Cell> cells_;
    qreal height_ = 0;
    int steps_ = 1;
};
}
