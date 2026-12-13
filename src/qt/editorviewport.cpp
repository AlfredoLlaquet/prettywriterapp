#include "manuscripteditor.h"
#include "tableview.h"
#include "prettytext.h"
#include "editorcolors.h"

#include <QtCore/QScopedValueRollback>
#include <QtCore/QTimer>
#include <QtGui/QAbstractTextDocumentLayout>
#include <QtGui/QMouseEvent>
#include "genericparagraph.h"
#include "monoblock.h"
#include <QtGui/QPainter>
#include <QtGui/QTextBlock>
#include <QtGui/QTextLayout>
#include <QtWidgets/QApplication>
#include <QFontDatabase>
#include <QLabel>
#include <QtWidgets/QScrollBar>
#include <climits>

namespace {
// A separate accessible label keeps the marker outside the manuscript.
class EndMarker final : public QLabel {
public:
    explicit EndMarker(ManuscriptEditor* editor) : QLabel(editor->viewport()), editor_(editor)
    {
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setAccessibleName(tr("End of Manuscript"));
        setObjectName(QStringLiteral("endOfManuscript"));
        hide();
    }

    void paintEvent(QPaintEvent*) override
    {
        QPainter painter(this);
        painter.setPen(palette().color(QPalette::PlaceholderText));
        const auto regular = editor_->showManuscriptMarkup() ? editor_->writingFont() : editor_->font();
        QFont caption = regular;
        const auto small = QFontDatabase::systemFont(QFontDatabase::SmallestReadableFont);
        if (regular.pixelSize() > 0)
            caption.setPixelSize(qMax(QFontInfo(small).pixelSize(), qRound(regular.pixelSize() * .85)));
        else
            caption.setPointSizeF(qMax(QFontInfo(small).pointSizeF(), regular.pointSizeF() * .85));
        const QString label = QStringLiteral("~End~of~Manuscript~");
        painter.setFont(caption);
        const QFontMetricsF metrics(caption, this);
        const qreal left = (width() - metrics.horizontalAdvance(label)) / 2;
        painter.drawText(QPointF(left, (height() - metrics.height()) / 2 + metrics.ascent()), label);
        if (left <= 0) return;
        painter.setFont(editor_->font());
        const QFontMetricsF outer(painter.font(), this);
        const auto run = QString(qCeil(left / qMax(1., outer.horizontalAdvance(u'~'))) + 1, u'~');
        const qreal baseline = (height() - outer.height()) / 2 + outer.ascent();
        painter.setClipRect(QRectF(0, 0, left, height()));
        painter.drawText(QPointF(left - outer.horizontalAdvance(run), baseline), run);
        painter.setClipRect(QRectF(width() - left, 0, left, height()));
        painter.drawText(QPointF(width() - left, baseline), run);
    }
private:
    ManuscriptEditor* editor_;
};

int ruleStrokeY(const QTextBlock& block, qreal top)
{
    const qreal height = qMax(qreal(2 * ManuscriptEditor::ruleSelectionPadding + 1),
                              block.layout()->lineAt(0).height());
    return qRound(top + (height - 1) / 2);
}
}

void ManuscriptEditor::setPaperPalette(const QPalette &palette)
{
    paper_ = palette;
    applyPaper();
}

void ManuscriptEditor::setPaperActive(bool active)
{
    if (activePaper_ != active) {
        activePaper_ = active;
        applyPaper();
    }
}

void ManuscriptEditor::applyPaper()
{
    auto colors = paper_;
    for (auto group : {QPalette::Active, QPalette::Inactive, QPalette::Disabled}) {
        // The inactive cue is relative to the paper the writer was just using.
        // Some desktop palettes already dim both Base and Text on deactivation.
        const auto source = !activePaper_ && group == QPalette::Inactive ? QPalette::Active : group;
        const QColor paper = paper_.color(source, QPalette::Base);
        const QColor base = activePaper_ ? paper : EditorColors::inactivePaper(paper);
        colors.setColor(group, QPalette::Base, base);
        colors.setColor(group, QPalette::Window, base);
        colors.setColor(group, QPalette::Text, paper_.color(source, QPalette::Text));
    }
    setPalette(colors);
    setAutoFillBackground(true);
    viewport()->update();
}

QColor ManuscriptEditor::paperAtCaret() const
{
    return !showManuscriptMarkup_ && activePaper_ && activeLine_ == textCursor().blockNumber()
        ? EditorColors::currentPaper(palette()) : palette().base().color();
}

QPair<QTextBlock, QTextBlock> ManuscriptEditor::visibleBlocks() const
{
    const auto first = firstVisibleBlock();
    auto last = first;
    qreal bottom = contentOffset().y();
    while (last.isValid()) {
        bottom += blockBoundingRect(last).height();
        if (bottom >= viewport()->height() || !last.next().isValid()) break;
        last = last.next();
    }
    return {first, last};
}

void ManuscriptEditor::paintCrumbBackground(QPainter &p)
{
    if (showManuscriptMarkup_ || activeLine_ < 0 || !activePaper_)
        return;
    auto block = firstVisibleBlock();
    if (!block.isValid() || block.blockNumber() > activeLine_ || tableAtCaret())
        return;
    qreal y = contentOffset().y();
    while (block.isValid() && y <= viewport()->height()) {
        const QRectF bounds = blockBoundingRect(block);
        if (block.blockNumber() == activeLine_) {
            auto *layout = block.layout();
            if (model_->paragraphRole(activeLine_) == ParagraphRole::HorizontalRule) {
                const int stroke = ruleStrokeY(block, y);
                p.fillRect(QRect(0, stroke - ruleSelectionPadding, viewport()->width(),
                                 2 * ruleSelectionPadding + 1), EditorColors::currentPaper(palette()));
            } else if (layout->lineCount()) {
                const auto first = layout->lineAt(0).rect();
                const auto last = layout->lineAt(layout->lineCount()-1).rect();
                p.fillRect(QRectF(0, y + first.top(), viewport()->width(), last.bottom() - first.top()),
                           EditorColors::currentPaper(palette()));
            }
            return;
        }
        y += bounds.height();
        block = block.next();
    }
}

void ManuscriptEditor::paintEvent(QPaintEvent *event)
{
    if (rows_ && virtualTop_) {
        QPainter p(viewport());
        p.fillRect(event->rect(), palette().base());
    } else {
        QRegion prose = event->region();
        {
            QPainter p(viewport());
            p.setClipRegion(prose);
            paintCrumbBackground(p);
            if (!showManuscriptMarkup_) paintTables(p, event->rect(), prose);
        }
        if (prose == event->region()) QPlainTextEdit::paintEvent(event);
        else for (const auto& area : prose) {
            QPaintEvent section(area);
            QPlainTextEdit::paintEvent(&section);
        }
        if (!showManuscriptMarkup()) {
            QPainter painter(viewport());
            painter.setClipRect(event->rect());
            painter.setPen(palette().text().color());
            for (auto block = firstVisibleBlock(); block.isValid(); block = block.next()) {
                const auto bounds = blockBoundingGeometry(block).translated(contentOffset());
                if (bounds.top() > event->rect().bottom()) break;
                if (bounds.bottom() < event->rect().top())
                    continue;
                if (const auto range = Monoblock::at(block)) {
                    if (block.isVisible() && !range->boundary(block)) {
                        painter.fillRect(QRectF(contentOffset().x() + document()->documentMargin() - 1,
                                                bounds.top(), 1, bounds.height()), palette().text());
                    }
                    continue;
                }
                if (!model_->isGeneric() || isTableBlock(block)) continue;
                if (model_->paragraphRole(block.blockNumber()) == ParagraphRole::HorizontalRule) {
                    const int margin = qRound(document()->documentMargin());
                    const int stroke = ruleStrokeY(block, bounds.top());
                    if (textCursor().selectionStart() < block.position() + block.length() - 1 &&
                        textCursor().selectionEnd() > block.position()) {
                        painter.fillRect(0, stroke - ruleSelectionPadding, viewport()->width(),
                                         2 * ruleSelectionPadding + 1, palette().highlight());
                    } else if (activePaper_ && activeLine_ == block.blockNumber()) {
                        painter.fillRect(0, stroke - ruleSelectionPadding, viewport()->width(),
                                         2 * ruleSelectionPadding + 1, EditorColors::currentPaper(palette()));
                    }
                    const int width = qMax(0, viewport()->width() - 2 * margin);
                    const auto style = PrettyText::dividerStyle(block.text());
                    if (style == PrettyText::DividerStyle::Double) {
                        painter.fillRect(margin, stroke - 1, width, 1, palette().text());
                        painter.fillRect(margin, stroke + 1, width, 1, palette().text());
                    } else {
                        const int thickness = style == PrettyText::DividerStyle::Thick ? 3 : 1;
                        painter.fillRect(margin, stroke - thickness / 2, width, thickness, palette().text());
                    }
                }
                // A blank line (and a title containing only its hidden prefix)
                // has no visible glyph run to supply the native caret metrics.
                // Use the same measured rectangle as navigation and IME.
                if (!rows_ && hasFocus() && block == textCursor().block() && !textCursor().hasSelection()
                    && proposal_.isEmpty() && block.layout()->preeditAreaText().isEmpty()
                    && (block.length() == 1 || (model_->headingLevel(block.blockNumber()) &&
                        block.text() == PrettyText::title(PrettyText::heading(block.text()), {})))
                    && (QApplication::cursorFlashTime() <= 0 || getPaintContext().cursorPosition >= 0))
                    painter.fillRect(cursorRect(), palette().text());
                if (!rows_ && block == textCursor().block() && block.length() == 1
                    && block.layout()->preeditAreaText().isEmpty()) {
                    const int side = titleSpacingSide(block);
                    if (side >= 0) {
                        const auto caret = cursorRect();
                        const int start = caret.right() + 2;
                        painter.setFont(paragraphFont(block));
                        painter.setPen(EditorColors::titleSpacingHint(paperAtCaret()));
                        painter.drawText(QRect(start, caret.top(), viewport()->width() - start, caret.height()),
                                         Qt::AlignLeft | Qt::AlignVCenter | Qt::TextSingleLine,
                                         tr("Leave this line blank for title spacing."));
                        continue;
                    }
                }
                if (block == proposalBlock_ && !proposal_.isEmpty()) {
                    const auto box = tableProposalAt_.valid() ? cursorRect() : cursorRect(QTextCursor(block));
                    painter.fillRect(box, paperAtCaret());
                    painter.setFont(paragraphFont(block));
                    painter.setPen(suggestionColor());
                    painter.drawText(QRect(box.left(), box.top(), viewport()->width() - box.left(), box.height()),
                                     Qt::AlignLeft | Qt::AlignVCenter | Qt::TextSingleLine, proposal_);
                    if (hasFocus()) painter.fillRect(proposalCaretRect(), palette().text());
                }
            }
        }
    }
    // Bound the lookahead by the viewport's theoretical maximum number of
    // one-pixel lines. Native hit testing includes an active IME preedit,
    // whose displayed characters have no manuscript offsets.
    if (!endMarker_) endMarker_ = new EndMarker(this);
    int markerTop = viewport()->height();
    if (virtualTop_ || visibleEnd().block().firstLineNumber() <= firstVisibleBlock().firstLineNumber() + viewport()->height())
        markerTop = firstVirtualRowTop();
    const bool visible = markerTop < viewport()->height() && markerTop + rowPitch() > 0;
    if (visible) {
        positionEndMarker(markerTop, rowPitch());
        endMarker_->lower();
    }
    endMarker_->setVisible(visible);
    if (rows_ && hasFocus()) {
        QPainter p(viewport());
        p.fillRect(virtualCaretRect(), palette().text());
    }
}

void ManuscriptEditor::positionEndMarker(int top, int height)
{
    const int margin = qRound(document()->documentMargin());
    endMarker_->setGeometry(margin, top, qMax(0, viewport()->width() - 2 * margin), height);
}

int ManuscriptEditor::rowPitch() const
{
    if (model_->isGeneric())
        return qMax(1, QFontMetrics(font(), viewport()).height());
    return qMax(1, cursorRect(visibleEnd()).height());
}

int ManuscriptEditor::firstVirtualRowTop() const
{
    if (virtualTop_)
        return int(qBound(qint64(INT_MIN) / 2, qint64(1 - virtualTop_) * rowPitch(), qint64(INT_MAX) / 2));
    const auto block = visibleEnd().block();
    const auto bounds = blockBoundingGeometry(block).translated(contentOffset());
    return qRound(bounds.bottom() - document()->documentMargin());
}

QRect ManuscriptEditor::virtualCaretRect() const
{
    const int pitch = rowPitch();
    const qint64 y = virtualTop_ ? qint64(rows_ - virtualTop_) * pitch
                                 : firstVirtualRowTop() + qint64(rows_ - 1) * pitch;
    return QRect(qRound(document()->documentMargin()), int(qBound(qint64(INT_MIN)/2, y, qint64(INT_MAX)/2)), 2, pitch);
}

bool ManuscriptEditor::onLastVisualRow() const
{
    const auto c = textCursor();
    if (c.block() != visibleEnd().block())
        return false;
    // Request layout only for the active block, including after a resize.
    blockBoundingRect(c.block());
    const auto part = screenPart(c.block());
    if (part.paragraph) {
        const auto* prose = part.row->paragraphLayout();
        if (prose) return part.row->visualLine(0, c.positionInBlock(), tableTrailing_) + 1 == prose->lineCount();
        bool trailing = false;
        return part.row->move(0, c.positionInBlock(), 1, 0, tableTrailing_, trailing) < 0;
    }
    const auto *layout = c.block().layout();
    const auto row = layout->lineForTextPosition(c.positionInBlock());
    return row.isValid() && row.lineNumber()+1 == layout->lineCount();
}

void ManuscriptEditor::setVirtualRows(int rows)
{
    rows = qMax(0, rows);
    if (rows_ == rows)
        return;
    if (rows && !rows_) {
        freshParagraph_ = {};
        freshCell_ = {};
        finishTyping();
    }
    {
        QScopedValueRollback<bool> guard(editing_, true);
        rows_ = rows;
        virtualTop_ = 0;
        setCursorWidth(rows ? 0 : 1);
        if (rows) {
            auto c = visibleEnd();
            if (textCursor().hasSelection() || textCursor().position() != c.position())
                setTextCursor(c);
        }
        clearAlignment();
        if (rows)
            align(Alignment::Visible);
        else
            ensureCursorVisible();
    }
    if (rows) model_->confirmMarkerOutside(-1);
    refreshBand();
    viewport()->update();
    if (onVirtualChanged)
        onVirtualChanged();
}

void ManuscriptEditor::clearVirtual()
{
    if (rows_)
        setVirtualRows(0);
}

void ManuscriptEditor::setTopInset(int value)
{
    value = qBound(0, value, qMax(0, contentsRect().height()-1));
    if (topInset_ != value) {
        topInset_ = value;
        fitWritingArea();
    }
}

void ManuscriptEditor::clearAlignment()
{
    alignment_ = Alignment::Visible;
    setTopInset(0);
}

void ManuscriptEditor::align(Alignment mode)
{
    if (aligning_)
        return;
    QScopedValueRollback<bool> guard(aligning_, true);
    alignment_ = mode;
    setTopInset(0);
    virtualTop_ = 0;
    auto *bar = verticalScrollBar();
    const int height = qMax(1, viewport()->height());
    if (!rows_) {
        if (mode == Alignment::Visible) {
            ensureCursorVisible();
        } else if (mode == Alignment::Top) {
            const auto block = textCursor().block();
            blockBoundingRect(block);
            bar->setValue(block.firstLineNumber());
        } else {
            centerCursor();
            int y = cursorRect().center().y();
            const int middle = height/2;
            if (y > middle && bar->value() < bar->maximum()) {
                bar->setValue(bar->value()+1);
                y = cursorRect().center().y();
            }
            // A first paragraph cannot otherwise be centered by a scrollbar
            // whose first legal position is zero. The inset is view-only.
            if (y < middle)
                setTopInset(middle-y);
        }
    } else {
        const int pitch = rowPitch();
        auto r = virtualCaretRect();
        int target = mode == Alignment::Top ? 0 : (height-pitch)/2;
        if (mode == Alignment::Visible) {
            if (r.y() >= 0 && r.bottom() < height)
                return;
            target = r.y() < 0 ? 0 : qMax(0, height-pitch);
        }
        const qint64 advance = qRound64((r.y()-qreal(target))/pitch);
        bar->setValue(int(qBound(qint64(0), bar->value()+advance, qint64(bar->maximum()))));
        r = virtualCaretRect();
        // Past the last actual block, Qt has no more blocks to scroll. Draw
        // the blank rows as a view-only continuation until input materializes.
        if (r.y() > target && bar->value() == bar->maximum()) {
            virtualTop_ = qMax(1, rows_ - target/pitch);
            r = virtualCaretRect();
        }
        if (mode != Alignment::Visible && r.y() < target)
            setTopInset(target-r.y());
    }
    viewport()->update();
}

void ManuscriptEditor::centerCurrentLine() { align(Alignment::Center); }
void ManuscriptEditor::topCurrentCrumb() { align(Alignment::Top); }

void ManuscriptEditor::finishOpeningViewport()
{
    ensureCursorVisible();
    // Qt preserves the visible top line when extending the scrollbar below EOF.
    setCenterOnScroll(true);
}

void ManuscriptEditor::showEvent(QShowEvent *e)
{
    QPlainTextEdit::showEvent(e);
    if (!centerOnScroll())
        finishOpeningViewport();
}

void ManuscriptEditor::fitWritingArea()
{
    if (fittingArea_) return;
    QScopedValueRollback<bool> guard(fittingArea_, true);
    // Measuring the actual viewport excludes the frame, panels, and any
    // scrollbar that takes space. Undo only the insets we applied ourselves.
    const auto current = viewportMargins();
    const int available = viewport()->width() + current.left() + current.right();
    const int limit = spacing_.maximumWritingWidth;
    const int extra = limit > 0 && viewport()->width() ? qMax(0, available - limit) : 0;
    const QMargins fitted(extra / 2, topInset_, extra - extra / 2, 0);
    if (current != fitted) setViewportMargins(fitted);
}

void ManuscriptEditor::resizeEvent(QResizeEvent *e)
{
    fitWritingArea();
    QPlainTextEdit::resizeEvent(e);
    const int margin = viewport()->width() > 56 ? 8 : 0;
    if (document()->documentMargin() != margin)
        document()->setDocumentMargin(margin);
    // The scrollbar can change the viewport between paints. Keep the label
    // centered immediately. The next paint measures the last line after wrapping.
    if (endMarker_) positionEndMarker(endMarker_->y(), endMarker_->height());
    // QAbstractScrollArea sends viewport resizes here. A scrollbar takes space
    // from table columns even when the editor's outer size stays the same.
    if (e->size().width() != e->oldSize().width() && !tableWidthRefreshQueued_) {
        screenRows_.clear();
        tableWidthRefreshQueued_ = true;
        QTimer::singleShot(0, this, [this] {
            tableWidthRefreshQueued_ = false;
            refreshTableWidths();
        });
    }
    if (size() == outerSize_)
        return;
    outerSize_ = size();
    if (!aligning_ && !alignQueued_ && (alignment_ != Alignment::Visible || rows_)) {
        alignQueued_ = true;
        QTimer::singleShot(0, this, [this] {
            alignQueued_ = false;
            if (alignment_ != Alignment::Visible || rows_)
                align(alignment_);
        });
    }
}

void ManuscriptEditor::mousePressEvent(QMouseEvent *e)
{
    // Do not let a right press clear a virtual caret or the viewport inset
    // before Qt delivers the corresponding context menu event.
    if (e->button() == Qt::RightButton) { e->accept(); return; }
    finishTyping();
    if (e->button() == Qt::LeftButton && !(e->modifiers() & ~Qt::ShiftModifier) && !virtualTop_) {
        bool trailing = false;
        if (const auto target = tableCursorAt(e->position().toPoint(), false, &trailing)) {
            clearVirtual();
            setFocus(Qt::MouseFocusReason);
            if (!e->modifiers()) {
                const auto hit = tableCursorAt(e->position().toPoint(), true);
                if (hit && selectPictureAt(*hit)) {
                    e->accept();
                    return;
                }
            }
            auto cursor = textCursor();
            cursor.setPosition(target->position(), e->modifiers().testFlag(Qt::ShiftModifier) ? QTextCursor::KeepAnchor : QTextCursor::MoveAnchor);
            setTextCursor(cursor);
            tableTrailing_ = trailing;
            clearAlignment();
            draggingAcrossTable_ = true;
            e->accept();
            return;
        }
    }
    if (e->button() == Qt::LeftButton && e->modifiers() == Qt::NoModifier) {
        const int y = qFloor(e->position().y());
        int rows = 0;
        if (virtualTop_) {
            rows = virtualTop_ + y / rowPitch();
        } else if (cursorForPosition(e->position().toPoint()).block() == visibleEnd().block()) {
            const int top = firstVirtualRowTop();
            if (y >= top) rows = 1 + (y - top) / rowPitch();
        }
        if (rows > 0) {
            setFocus(Qt::MouseFocusReason);
            setVirtualRows(rows);
            e->accept();
            return;
        }
    }
    clearVirtual();
    // Qt translates the click relative to the current viewport. Consume it
    // before removing the inset that produced those visual coordinates.
    QPlainTextEdit::mousePressEvent(e);
    clearAlignment();
}

void ManuscriptEditor::wheelEvent(QWheelEvent *e)
{
    clearVirtual();
    clearAlignment();
    QPlainTextEdit::wheelEvent(e);
}

void ManuscriptEditor::mouseMoveEvent(QMouseEvent* e)
{
    if (!showManuscriptMarkup_ && (e->buttons() & Qt::LeftButton)) {
        const auto point = e->position().toPoint();
        if (draggingAcrossTable_ || tableCursorAt(point)) {
            draggingAcrossTable_ = true;
            if (point.y() < 0 || point.y() >= viewport()->height())
                verticalScrollBar()->triggerAction(point.y() < 0 ? QAbstractSlider::SliderSingleStepSub : QAbstractSlider::SliderSingleStepAdd);
            auto cursor = textCursor();
            cursor.setPosition(cursorForPosition(point).position(), QTextCursor::KeepAnchor);
            setTextCursor(cursor);
            e->accept();
            return;
        }
    }
    QPlainTextEdit::mouseMoveEvent(e);
}

void ManuscriptEditor::mouseReleaseEvent(QMouseEvent* e)
{
    if (e->button() == Qt::RightButton) { e->accept(); return; }
    if (draggingAcrossTable_ && e->button() == Qt::LeftButton) {
        draggingAcrossTable_ = false;
        e->accept();
        return;
    }
    QPlainTextEdit::mouseReleaseEvent(e);
}
