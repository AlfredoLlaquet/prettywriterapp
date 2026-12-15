#include "manuscripteditor.h"
#include "manuscriptspacing.h"
#include "genericlist.h"
#include "prettytext.h"
#include "monoblock.h"
#include "monohighlighter.h"
#include "titleemphasis.h"
#include "tableview.h"
#include <QFontDatabase>
#include "genericparagraph.h"
#include "committedpunctuation.h"
#include "editorcolors.h"
#include "guillemetmarkup.h"
#include "manuscriptlinks.h"
#include "referenceformats.h"
#include "manuscripttext.h"
#include "manuscriptspacing.h"
#include "viselection.h"

#include <QtCore/QScopedValueRollback>
#include <QtCore/QSet>
#include <QtCore/QTimer>
#include <QAccessible>
#include <QApplication>
#include <QLabel>
#include <QtGui/QClipboard>
#include <QtGui/QFontMetricsF>
#include <QtGui/QGuiApplication>
#include <QtGui/QImage>
#include <QtGui/QSyntaxHighlighter>
#include <QtGui/QTextBlock>
#include <QtWidgets/QScrollBar>
#include <array>
#include <algorithm>

void installManuscriptAccessibility();

class CrumbLayout final : public QPlainTextDocumentLayout {
public:
    using QPlainTextDocumentLayout::QPlainTextDocumentLayout;
    bool compactSeparators = false;
    int activeLine = -1;
    const CrumbModel *model = nullptr;
    ManuscriptEditor* editor = nullptr;

    void invalidateMonospacedWidth(int position, int added)
    {
        if (!editor || !editor->monospacedMinimumWidth_) return;
        if (widestMonospaced_.isValid() && (qint64(position) + added < widestMonospaced_.position()
            || position >= widestMonospaced_.position() + widestMonospaced_.length())) return;
        editor->monospacedMinimumWidth_ = 0;
        widestMonospaced_ = {};
        editor->queueTableScrollUpdate();
    }

    QRectF blockBoundingRect(const QTextBlock &block) const override
    {
        if (!block.isVisible()) return {};
        if (!editor || !model) return QPlainTextDocumentLayout::blockBoundingRect(block);
        if (Monoblock::at(block)) return monospacedBounds(block);
        const bool formatted = !editor->showManuscriptMarkup();
        const int line = block.blockNumber();
        if (formatted) {
            const auto part = editor->screenPart(block);
            if (part.row) return editor->tableBlockBounds(block, part);
        }
        const int percent = formatted ? editor->displayBlankLinePercent(block) : -1;
        auto bounds = nativeBounds(block, percent);
        if (bounds.isEmpty()) return bounds;
        if (!formatted) bounds = wrapEmphasis(block, bounds);
        // Qt scrolls the entire viewport horizontally. Keep ordinary prose at
        // its original position when the writer scrolls an overwide row.
        auto* layout = block.layout();
        if (layout->lineCount()) {
            const qreal left = document()->documentMargin() + editor->horizontalScrollBar()->value();
            if (!qFuzzyCompare(layout->lineAt(0).x(), left)) {
                for (int i = 0; i < layout->lineCount(); ++i) {
                    auto line = layout->lineAt(i);
                    line.setPosition({left, line.y()});
                }
            }
        }
        if (!formatted) return bounds;
        const auto next = block.next();
        if (model->paragraphRole(line) == ParagraphRole::HorizontalRule) {
            const qreal bottom = next.isValid() ? 0. : document()->documentMargin();
            bounds.setHeight(qMax(bounds.height(), 2 * editor->ruleSelectionPadding + 1 + bottom));
        }
        const int gap = model->isGeneric() ? editor->writingSpacing().genericGap
                                         : next.isValid() ? editor->writingSpacing().crumbGap : 0;
        bounds.setHeight(bounds.height() + qRound(editor->fontMetrics().height() * gap / 100.0));
        return bounds;
    }

    QSizeF documentSize() const override
    {
        auto result = QPlainTextDocumentLayout::documentSize();
        if (editor && model) result.setWidth(qMax(result.width(), qreal(editor->monospacedMinimumWidth_)));
        // The native layout still sees the source of a title or a long
        // address. Only a table can exceed the fitted width in Writing View.
        if (editor && model && !editor->showManuscriptMarkup())
            result.setWidth(qMax(editor->viewport()->width(), editor->tableMinimumWidth_));
        return result;
    }

private:
    mutable QTextBlock widestMonospaced_;

    QRectF wrapEmphasis(const QTextBlock& block, QRectF bounds) const
    {
        auto* layout = block.layout();
        if (layout->lineCount() < 2) return bounds;
        const QString text = block.text();
        // Qt already keeps most pairs together. Inspect complete spans only
        // when a native wrap touches a possible opening or closing marker.
        bool touches = false;
        for (int i = 1; i < layout->lineCount() && !touches; ++i) {
            const int pos = layout->lineAt(i).textStart();
            touches = pos > 0 && pos < text.size() &&
                (text[pos - 1] == u'◃' || text[pos - 1] == u'◂' || text[pos] == u'▹' || text[pos] == u'▸');
        }
        if (!touches) return bounds;
        QSet<int> keepTogether;
        for (const auto& pair : PrettyText::analyze(text, model->isGeneric()).spans) {
            keepTogether.insert(pair.open + 1);
            keepTogether.insert(pair.close);
        }
        bool split = false;
        for (int i = 1; i < layout->lineCount(); ++i)
            if (keepTogether.contains(layout->lineAt(i).textStart())) { split = true; break; }
        if (!split) return bounds;
        const auto first = layout->lineAt(0);
        const qreal width = first.width(), left = first.x(), top = first.y();
        const qreal oldBottom = layout->lineAt(layout->lineCount() - 1).rect().bottom();
        qreal y = top;
        layout->beginLayout();
        while (true) {
            auto line = layout->createLine();
            if (!line.isValid()) break;
            line.setLineWidth(width);
            const int start = line.textStart(), end = start + line.textLength();
            int cut = end;
            while (cut > start && keepTogether.contains(cut))
                cut = layout->previousCursorPosition(cut);
            if (cut > start && cut < end) line.setNumColumns(cut - start, width);
            line.setPosition({left, y});
            y += line.height();
        }
        layout->endLayout();
        QTextBlock(block).setLineCount(layout->lineCount());
        bounds.setHeight(bounds.height() + y - oldBottom);
        return bounds;
    }

    QRectF monospacedBounds(const QTextBlock& block) const
    {
        auto* layout = block.layout();
        const qreal margin = document()->documentMargin();
        const auto font = editor->prettyTextFont();
        auto option = document()->defaultTextOption();
        const bool wrap = !editor->showManuscriptMarkup();
        const qreal inset = wrap ? margin + 4 : margin;
        const qreal available = qMax<qreal>(1, editor->viewport()->width() - inset - margin - editor->cursorWidth());
        option.setWrapMode(wrap ? QTextOption::WrapAtWordBoundaryOrAnywhere : QTextOption::NoWrap);
        option.setTabStopDistance(QFontMetricsF(font, editor->viewport()).horizontalAdvance(u' ')
                                  * editor->writingSpacing().tabWidth);
        option.setFlags(option.flags() | QTextOption::IncludeTrailingSpaces);
        if (!layout->lineCount() || layout->textOption().wrapMode() != option.wrapMode()
            || (wrap && !qFuzzyCompare(layout->lineAt(0).width(), available))
            || layout->textOption().tabStopDistance() != option.tabStopDistance() || layout->font() != font) {
            layout->setFont(font);
            layout->setTextOption(option);
            layout->beginLayout();
            qreal y = 0;
            while (true) {
                auto line = layout->createLine();
                if (!line.isValid()) break;
                line.setLineWidth(wrap ? available : 1e8);
                line.setPosition({inset, y});
                y += line.height();
            }
            layout->endLayout();
            if (block.lineCount() != layout->lineCount()) {
                QTextBlock(block).setLineCount(layout->lineCount());
                editor->queueTableScrollUpdate();
            }
        }
        qreal width = 0, height = 0;
        for (int i = 0; i < layout->lineCount(); ++i) {
            const auto line = layout->lineAt(i);
            width = qMax(width, qMax(line.naturalTextWidth(), line.horizontalAdvance()));
            height += line.height();
        }
        const int extent = qCeil(width + 2 * margin + editor->cursorWidth());
        if (!wrap && layout->lineCount()) {
            const int delta = editor->horizontalScrollBar()->value();
            const int excess = qMax(0, extent - editor->viewport()->width());
            auto line = layout->lineAt(0);
            const qreal left = inset + qMax(0, delta - excess);
            if (!qFuzzyCompare(line.x(), left)) line.setPosition({left, line.y()});
        }
        if (!wrap && extent > editor->monospacedMinimumWidth_) {
            editor->monospacedMinimumWidth_ = extent;
            widestMonospaced_ = block;
            editor->queueTableScrollUpdate();
        }
        return {0, 0, wrap ? qreal(editor->viewport()->width()) : qreal(extent), height + (block.next().isValid() ? 0 : margin)};
    }

    QRectF measureBlock(const QTextBlock& block, QPaintDevice* device) const
    {
        auto* previous = paintDevice();
        if (previous == device) return QPlainTextDocumentLayout::blockBoundingRect(block);
        auto* self = const_cast<CrumbLayout*>(this);
        self->setPaintDevice(device);
        auto bounds = QPlainTextDocumentLayout::blockBoundingRect(block);
        self->setPaintDevice(previous);
        return bounds;
    }

    QRectF nativeBounds(const QTextBlock& block, int percent) const
    {
        auto* lines = block.layout();
        auto* screen = editor->viewport();
        if (block.length() != 1 || !lines->preeditAreaText().isEmpty())
            return measureBlock(block, screen);

        // Qt measures an empty paragraph with its block character format. A
        // syntax format has no characters to cover, and editing that format
        // would create manuscript undo commands. Measure the actual native
        // line at the configured point size using Qt's layout paint device.
        // The viewport stays the paint target for text, composition and input.
        auto* device = static_cast<QPaintDevice*>(screen);
        const QFont nativeFont = block.charFormat().font();
        if (percent >= 0) {
            const auto target = editor->font();
            const auto nativeHeight = QFontMetricsF(nativeFont, screen).height();
            const auto targetHeight = qMax<qreal>(1, QFontMetricsF(target, screen).height() * percent / 100.);
            const int dpi = qMax(1, qRound(screen->logicalDpiY() * targetHeight / qMax<qreal>(1, nativeHeight)));
            auto& metricsDevice = blankMetrics_[editor->titleSpacingSide(block) + 1];
            if (metricsDevice.isNull())
                metricsDevice = QImage(1, 1, QImage::Format_Grayscale8);
            if (metricsDevice.logicalDpiY() != dpi)
                metricsDevice.setDotsPerMeterY(qRound(dpi / 0.0254));
            device = &metricsDevice;
        }
        const QFontMetricsF metrics(nativeFont, device);
        const qreal height = qCeil(metrics.height() + qMax(qreal(0), metrics.leading()));
        if (lines->lineCount() && lines->lineAt(0).height() != height)
            lines->clearLayout();
        return measureBlock(block, device);
    }

    mutable std::array<QImage, 3> blankMetrics_;
};

namespace {
QFont scaledFont(QFont font, qreal scale)
{
    if (font.pixelSize() > 0)
        font.setPixelSize(qMax(1, qRound(font.pixelSize() * scale)));
    else
        font.setPointSizeF(qMax<qreal>(1.0, font.pointSizeF() * scale));
    return font;
}
}

class CrumbHighlighter final : public QSyntaxHighlighter {
public:
    CrumbHighlighter(ManuscriptEditor *editor, CrumbModel &model)
        : QSyntaxHighlighter(editor->document()), editor_(editor), model_(model)
    {
        header_.setFontItalic(true);
        title_.setFontWeight(QFont::Bold);
        warningInk_ = EditorColors::warning(editor_->palette().base().color());
        updateTypography();
        timer_.setSingleShot(true);
        connect(&timer_, &QTimer::timeout, this, [this] {
            // A structural edit can change every subsequent header warning.
            // Repaint in bounded batches after input and visible text layout.
            if (!pending_.isEmpty() && editor_->isVisible()) {
                const auto [first, last] = editor_->visibleBlocks();
                for (int n = first.blockNumber(); n <= last.blockNumber(); ++n) {
                    if (pending_.remove(n))
                        rehighlightBlock(document()->findBlockByNumber(n));
                }
            }
            for (int count = 0; count < 48 && !pending_.isEmpty(); ++count) {
                auto it = pending_.begin();
                const int line = *it;
                pending_.erase(it);
                const auto block = document()->findBlockByNumber(line);
                if (block.isValid())
                    rehighlightBlock(block);
            }
            if (!pending_.isEmpty())
                timer_.start(0);
        });
        model_.observe(this, [this](const CrumbChange &change) {
            if (change.modeChanged)
                updateTypography();
            else if (model_.isGeneric() && (change.titlesChanged || change.markerConfirmed)) {
                // Qt highlights the edit itself. Untouched text on either
                // side can need a different font before the very next event.
                for (int line : {change.firstLine - 1, change.lastLine + 1}) {
                    const auto block = document()->findBlockByNumber(line);
                    if (block.isValid() && block.userState() >= 0 && block.userState() != displayState(block))
                        rehighlightBlock(block);
                }
                pending_.insert(change.firstLine);
                pending_.insert(change.lastLine);
            }
            for (int line : change.otherLines)
                pending_.insert(line);
            if (!pending_.isEmpty() && !timer_.isActive())
                timer_.start(0);
        });
    }

    void updateTypography()
    {
        const auto font = editor_->font();
        const auto title = editor_->titleFont();
        titleBoldWeight_ = heavierTitleWeight(title);
        body_ = {};
        body_.setFont(font);
        for (size_t i = 0; i < chapterTitles_.size(); ++i) {
            chapterTitles_[i] = {};
            chapterTitles_[i].setFont(scaledFont(title, GenericParagraph::titleScales[i]));
            chapterTitles_[i].setFontWeight(QFont::Bold);
            chapterTitles_[i].setUnderlineStyle(QTextCharFormat::NoUnderline);
        }
        documentTitle_ = chapterTitles_.front();
        const auto mainFont = scaledFont(title, GenericParagraph::mainTitleScale);
        if (mainFont.pixelSize() > 0)
            documentTitle_.setProperty(QTextFormat::FontPixelSize, mainFont.pixelSize());
        else
            documentTitle_.setFontPointSize(mainFont.pointSizeF());
        auto *layout = static_cast<CrumbLayout *>(document()->documentLayout());
        layout->compactSeparators = model_.isGeneric();
        QFont documentFont = font;
        if (font.pixelSize() > 0)
            documentFont.setPointSizeF(font.pixelSize() * 72. / editor_->logicalDpiY());
        if (document()->defaultFont() != documentFont)
            document()->setDefaultFont(documentFont);
    }

    void setActiveLine(int line)
    {
        auto *layout = static_cast<CrumbLayout *>(document()->documentLayout());
        const int previous = layout->activeLine;
        if (previous == line) return;
        layout->activeLine = line;
        if (!model_.isGeneric()) return;
        for (int changed : {previous, line}) {
            const auto role = model_.paragraphRole(changed);
            const auto block = document()->findBlockByNumber(changed);
            if (!block.isValid()) continue;
            if (role == ParagraphRole::TitleMarker) rehighlightBlock(block);
        }
    }

    void updateWarningInk()
    {
        const QColor next = EditorColors::warning(editor_->palette().base().color());
        if (next == warningInk_) return;
        warningInk_ = next;
        if (model_.isGeneric()) {
            if (!editor_->showManuscriptMarkup()) rehighlight();
            return;
        }
        for (int line = 0; line < document()->blockCount(); ++line) {
            if (!model_.record(line).warnings.isEmpty()) pending_.insert(line);
        }
        if (!pending_.isEmpty()) timer_.start(0);
    }

    const QTextCharFormat &writingFormat(ParagraphRole role, int level) const
    {
        if (role == ParagraphRole::DocumentTitle) return documentTitle_;
        if (role == ParagraphRole::ChapterTitle && level >= 1 && level <= 5)
            return chapterTitles_[size_t(level - 1)];
        return body_;
    }

    QTextCharFormat paragraphFormat(const QTextBlock& block) const
    {
        if (Monoblock::at(block)) {
            QTextCharFormat style;
            style.setFont(editor_->prettyTextFont());
            return style;
        }
        const int line = block.blockNumber();
        auto style = writingFormat(model_.paragraphRole(line), model_.headingLevel(line));
        const int side = editor_->titleSpacingSide(block);
        const int percent = editor_->displayBlankLinePercent(block);
        if (percent >= 0) {
            style.setFont(scaledFont(editor_->font(), percent / 100.));
            if (side >= 0) style.setForeground(warningInk_);
        }
        return style;
    }

protected:
    void highlightBlock(const QString &text) override
    {
        // Qt extends highlighting to the next block when its predecessor's
        // state changes. Changing mode on line one restyles the whole file.
        editor_->screenRows_.remove(currentBlock().blockNumber());
        setCurrentBlockState(displayState(currentBlock()));
        if (editor_->showManuscriptMarkup())
            return;
        if (const auto range = Monoblock::at(currentBlock())) {
            if (!range->boundary(currentBlock())) highlightCode(text, *range);
            return;
        }
        if (model_.isGeneric()) {
            const int line = currentBlock().blockNumber();
            if (editor_->isTableBlock(currentBlock())) return;
            const auto role = model_.paragraphRole(line);
            const int side = editor_->titleSpacingSide(currentBlock());
            // Ordinary prose inherits the document font. Adding a display
            // format to the whole paragraph makes Qt reshape it a second time
            // after every keystroke, even when its appearance has not changed.
            if (side >= 0 || (!text.isEmpty() && ManuscriptSpacing::blank(text)) ||
                role == ParagraphRole::DocumentTitle || role == ParagraphRole::ChapterTitle)
                setFormat(0, text.size(), paragraphFormat(currentBlock()));
            applyInlineFormatting(text);
            return;
        }
        const auto &r = model_.record(currentBlock().blockNumber());
        if (r.valid) {
            setFormat(r.headerStart, r.headerEnd - r.headerStart, header_);
            setFormat(r.titleStart, r.titleEnd - r.titleStart, title_);
        }
        for (const CrumbWarning &w : r.warnings) {
            auto warning = w.genre.isEmpty() ? header_ : title_;
            warning.setFontWeight(QFont::Bold);
            warning.setForeground(warningInk_);
            setFormat(w.start, w.end - w.start, warning);
        }
        applyInlineFormatting(text);
    }

private:
    int displayState(const QTextBlock& block) const
    {
        if (!model_.isGeneric()) return 0;
        if (editor_->showManuscriptMarkup()) return 1;
        // Distinct states for ordinary, before-title and after-title paragraphs
        // let neighboring formatting changes propagate through Qt's highlighter.
        return 3 + editor_->titleSpacingSide(block);
    }

    void highlightCode(const QString& text, const Monoblock::Range& range)
    {
        QTextCharFormat base;
        base.setFont(editor_->prettyTextFont());
        setFormat(0, text.size(), base);
        int state = 0;
        const int prior = range.open == currentBlock().previous() ? -1 : previousBlockState();
        for (const auto& run : code_.formats(text, range.language, editor_->palette(), prior, &state)) {
            auto style = base;
            style.merge(run.format);
            setFormat(run.start, run.length, style);
        }
        setCurrentBlockState(state);
    }

    void applyInlineFormatting(const QString &text)
    {
        if (!PrettyText::hasPresentation(text, model_.isGeneric())) {
            for (const auto& link : ManuscriptLinks::findAll(text))
                underlineRange(link.start, link.end);
            return;
        }
        const auto parsed = PrettyText::analyze(text, model_.isGeneric());
        if (parsed.horizontal) return;
        for (const auto& span : ReferenceFormats::spans(text, parsed))
            if (span.ref.kind == InlineReferences::Kind::Link && span.last > span.first)
                underlineRange(parsed.source[span.first], parsed.source[span.last-1]+1);
        for (int i = 0; i < parsed.source.size(); ++i) {
            if (!parsed.styles[i])
                continue;
            const int pos = parsed.source[i];
            auto style = format(pos);
            if (parsed.styles[i] & PrettyText::Bold)
                applyExplicitBold(style, parsed.headingStyle != 0, titleBoldWeight_);
            if (parsed.styles[i] & PrettyText::Italic)
                style.setFontItalic(true);
            setFormat(pos, 1, style);
        }
    }

    void underlineRange(int start, int limit)
    {
        // Preserve the ink and typeface of every field the address spans.
        while (start < limit) {
            auto ink = format(start);
            int end = start + 1;
            while (end < limit && format(end) == ink) ++end;
            ink.setFontUnderline(true);
            setFormat(start, end - start, ink);
            start = end;
        }
    }

    MonoHighlighter code_;
    ManuscriptEditor *editor_;
    CrumbModel &model_;
    QTextCharFormat header_, title_, body_, documentTitle_;
    std::array<QTextCharFormat, 5> chapterTitles_;
    QColor warningInk_;
    int titleBoldWeight_ = 0;
    QSet<int> pending_;
    QTimer timer_;
};

ManuscriptEditor::ManuscriptEditor(QWidget *parent)
    : QPlainTextEdit(parent),
      punctuation_(std::make_unique<CommittedPunctuation>()),
      vi_(std::make_unique<ViSelection>(*this)),
      paper_(palette())
{
    installManuscriptAccessibility();
    imageCache_ = std::make_unique<ManuscriptImages::Cache>(this);
    imageCache_->changed = [this] {
        screenRows_.clear();
        document()->markContentsDirty(0, document()->characterCount());
        queueTableScrollUpdate();
        viewport()->update();
    };
    auto *manuscript = new QTextDocument(this);
    auto *layout = new CrumbLayout(manuscript);
    layout->setPaintDevice(viewport());
    manuscript->setDocumentLayout(layout);
    setDocument(manuscript);
    connect(manuscript, &QTextDocument::contentsChange, this, [this, layout](int position, int removed, int added) {
        tableCache_.clear();
        screenRows_.clear();
        tableMinimumWidth_ = 0;
        if (removed || added) layout->invalidateMonospacedWidth(position, added);
    });
    model_ = std::make_unique<CrumbModel>(manuscript);
    layout->model = model_.get();
    layout->editor = this;
    setObjectName(QStringLiteral("manuscript"));
    setFont(QFont(QStringLiteral("Serif"), 14));
    writingFont_ = font();
    rawFont_ = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    rawFont_.setPointSize(12);
    setTabChangesFocus(false);
    setTabStopDistance(QFontMetricsF(font(), viewport()).horizontalAdvance(u' ') * spacing_.tabWidth);
    setLineWrapMode(WidgetWidth);
    setWordWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    setCenterOnScroll(true); // Normal editing allows the last row to reach the top.
    document()->setDocumentMargin(8);
    highlighter_ = new CrumbHighlighter(this, *model_);
    connect(this, &QPlainTextEdit::cursorPositionChanged, this, [this]{ onCursorMoved(); });
    model_->observe(this, [this](const CrumbChange& change) {
        document()->setProperty("crumbMode", !model_->isGeneric());
        const auto version = Monoblock::structureVersion(document());
        if (version != monospacedVersion_) {
            monospacedVersion_ = version;
            refreshMonospacedLayout();
        }
        if (change.textChanged) ++textRevision_;
        if (change.textChanged && freshParagraph_.isValid() && freshParagraph_.length() > 1) freshParagraph_ = {};
        if (change.textChanged && !editing_ && !replaying_) {
            editRun_ = EditRun::None;
            vi_->abandon();
            punctuation_->reset();
            clearVirtual();
        }
        refreshBand();
    });
    connect(horizontalScrollBar(), &QScrollBar::valueChanged, viewport(), qOverload<>(&QWidget::update));
    connect(verticalScrollBar(), &QScrollBar::sliderPressed, this, [this]{ clearAlignment(); });
    connect(&tableBlink_, &QTimer::timeout, this, [this] {
        if (!hasFocus() || showManuscriptMarkup_ || !screenPart(textCursor().block()).row) { tableBlink_.stop(); return; }
        tableCaretOn_ = !tableCaretOn_;
        const auto caret = tableProposalAt_.valid() ? proposalCaretRect() : cursorRect();
        viewport()->update(caret.adjusted(-2, -2, 2, 2));
    });
    applyPaper();
}

ManuscriptEditor::~ManuscriptEditor()
{
    // Removing the formats can prompt the desktop input method to ask for
    // the font and caret rectangle again. Detach while the highlighter still
    // owns its fonts and the document still uses the illustrated layout.
    disconnect(this, nullptr, this, nullptr);
    highlighter_->setDocument(nullptr);
    auto *layout = static_cast<CrumbLayout *>(document()->documentLayout());
    layout->editor = nullptr;
    layout->model = nullptr;
    delete highlighter_;
    highlighter_ = nullptr;
}

int ManuscriptEditor::clampPosition(int value) const
{
    return qBound(0, value, document()->characterCount() - 1);
}

QTextCursor ManuscriptEditor::at(int position) const
{
    QTextCursor c(document());
    c.setPosition(clampPosition(position));
    return c;
}

QString ManuscriptEditor::manuscriptText() const
{
    return ManuscriptText::documentText(document());
}

namespace {
// A final line break terminates the last paragraph. Insert before that
// break, but after a fixed-width block's closing line, even when hidden.
QTextCursor endOfLastSourceLine(QTextDocument *document)
{
    QTextCursor cursor(document);
    cursor.movePosition(QTextCursor::End);
    if (cursor.atBlockStart() && cursor.blockNumber() > 0)
        cursor.movePosition(QTextCursor::PreviousCharacter);
    return cursor;
}
}

QTextCursor ManuscriptEditor::writingEnd() const
{
    auto cursor = endOfLastSourceLine(document());
    if (!showManuscriptMarkup_ && !cursor.block().isVisible()) {
        const auto previous = ManuscriptText::adjacentVisibleBlock(cursor.block(), true);
        if (previous.isValid()) {
            cursor = QTextCursor(previous);
            cursor.movePosition(QTextCursor::EndOfBlock);
        }
    }
    return cursor;
}

void ManuscriptEditor::loadText(const QString &text)
{
    QScopedValueRollback<bool> loading(loadingText_, true);
    QScopedValueRollback<bool> guard(editing_, true);
    freshParagraph_ = {};
    freshCell_ = {};
    clearWritingDraft();
    clearProposal();
    suspendedLists_ = {};
    typingMask_ = -1;
    editRun_ = EditRun::None;
    replayedView_ = nullptr;
    vi_->reset();
    declinedListParagraph_ = {};
    punctuation_->reset();
    clearVirtual();
    clearAlignment();
    searchHighlights_.clear();
    spellingHighlights_.clear();
    synonymHighlights_.clear();
    setExtraSelections({});
    ManuscriptText::load(document(), text);
    if (!showManuscriptMarkup_) repairTables(true);
    model_->markOpened(0);
    if (showManuscriptMarkup_ || !smartLists_ || !numberHeadings_)
        rememberListContext();
    document()->setModified(false);
    openAtEnd();
    refreshBand();
}

void ManuscriptEditor::openAtEnd()
{
    clearVirtual();
    clearAlignment();
    // Qt clamps the last page to the real text when the hidden window is shown.
    // This also restores the preceding writing after reopening a top-aligned file.
    setCenterOnScroll(false);
    setTextCursor(writingEnd());
    settleVisibleCursor();
    if (isVisible())
        finishOpeningViewport();
}

void ManuscriptEditor::setSmartPunctuation(bool enabled)
{
    smart_ = enabled;
    if (!enabled)
        punctuation_->reset();
}

void ManuscriptEditor::syncMarkerVisibility(int first, int last)
{
    auto *doc = document();
    auto block = doc->findBlockByNumber(qMax(0, first));
    if (!block.isValid()) return;
    const int start = block.position();
    bool changed = false;
    for (; block.isValid() && block.blockNumber() <= last; block = block.next()) {
        const auto mono = Monoblock::at(block);
        const bool visible = showManuscriptMarkup_ || ((!mono || !mono->boundary(block)) &&
            (!model_->isGeneric() || model_->paragraphRole(block.blockNumber()) != ParagraphRole::TitleMarker));
        if (block.isVisible() == visible) continue;
        block.setVisible(visible);
        block.setLineCount(visible ? qMax(1, block.layout()->lineCount()) : 0);
        changed = true;
    }
    if (changed) {
        const int end = block.isValid() ? block.position() : doc->characterCount();
        doc->markContentsDirty(start, end - start);
        auto *layout = static_cast<QPlainTextDocumentLayout *>(doc->documentLayout());
        layout->requestUpdate();
        Q_EMIT layout->documentSizeChanged(layout->documentSize());
        if (onMarkupVisibilityChanged) onMarkupVisibilityChanged();
    }
}

QTextCursor ManuscriptEditor::visibleEnd() const
{
    auto block = document()->lastBlock();
    while (!block.isVisible() && block.previous().isValid()) block = block.previous();
    QTextCursor cursor(block);
    cursor.movePosition(QTextCursor::EndOfBlock);
    return cursor;
}

void ManuscriptEditor::settleVisibleCursor(bool projectSelection)
{
    if (showManuscriptMarkup_ || editing_ || replaying_)
        return;
    auto cursor = textCursor();
    auto visible = [this](int pos) {
        auto b = document()->findBlock(pos);
        if (!b.isValid())
            return pos;
        const auto line = b.text();
        if (const auto mono = Monoblock::at(b)) {
            if ((b == mono->open || b == mono->first()) && mono->open.next() != mono->close)
                return mono->open.next().position();
            if (b == mono->close && b.previous() != mono->open) return b.position() - 1;
            return pos;
        }
        if (const auto grid = tableAt(b)) {
            const auto cell = grid->parsed.layout.position(b.blockNumber() - grid->firstBlock, pos - b.position());
            const auto point = grid->parsed.layout.source(cell);
            return document()->findBlockByNumber(grid->firstBlock + point.line).position() + point.offset;
        }
        if (model_->isGeneric() && PrettyText::isRule(line))
            return b.position();
        if (!PrettyText::hasPresentation(line, model_->isGeneric())) return pos;
        const auto p = PrettyText::analyze(line, model_->isGeneric());
        const int first = PrettyText::prefixSize(p.headingStyle);
        const int limit = int(line.size() - PrettyText::suffix(p.headingStyle).size());
        int offset = qBound(first, pos - b.position(), limit);
        const int v = p.visibleOffset(offset);
        if (p.source.isEmpty()) return b.position() + first;
        if (v == 0) offset = p.source.front();
        else if (v == p.source.size()) offset = p.caretAfter(v);
        else if (offset < p.caretAfter(v)) offset = p.caretAfter(v);
        else if (offset > p.caretAfter(v) && offset < p.source[v])
            offset = offset - p.caretAfter(v) < p.source[v] - offset
                ? p.caretAfter(v) : p.source[v];
        return b.position() + offset;
    };
    if (cursor.hasSelection() && !projectSelection) return;
    const int next = visible(cursor.position());
    const int anchor = cursor.hasSelection() ? visible(cursor.anchor()) : next;
    if (next != cursor.position() || anchor != cursor.anchor()) {
        cursor.setPosition(anchor);
        cursor.setPosition(next, QTextCursor::KeepAnchor);
        setTextCursor(cursor);
    }
}

void ManuscriptEditor::setShowManuscriptMarkup(bool show)
{
    if (showManuscriptMarkup_ == show) {
        if (show) setPrettyTextEditing(false);
        return;
    }
    if (show) {
        finishTyping();
        rememberListContext();
    }
    const auto previous = textCursor();
    const bool restoreRaw = show && !rawCaret_.isNull() && previous.position() == projectedCaret_
        && previous.anchor() == projectedAnchor_ && textRevision_ == projectionRevision_;
    const auto top = cursorForPosition(QPoint(0, 0));
    const bool caretWasVisible = viewport()->rect().intersects(cursorRect(previous));
    punctuation_->reset();
    editRun_ = EditRun::None;
    clearProposal();
    typingMask_ = -1;
    vi_->cancel();
    clearVirtual();
    clearAlignment();
    freshParagraph_ = {};
    clearWritingDraft();
    freshCell_ = {};
    screenRows_.clear();
    showManuscriptMarkup_ = show;
    if (onWritingLayoutChanged) onWritingLayoutChanged();
    setReadOnly(show);
    if (show) {
        for (const auto& grid : std::as_const(tableCache_)) {
            auto block = document()->findBlockByNumber(grid.firstBlock);
            for (int i = 0; i < grid.parsed.layout.lines.size() && block.isValid(); ++i, block = block.next()) {
                block.clearLayout();
                block.setLineCount(1);
            }
        }
        tableMinimumWidth_ = 0;
    }
    document()->setProperty("prettyRaw", show);
    if (Monoblock::boundaryCount(document())) refreshMonospacedLayout();
    setFont(show ? rawFont_ : writingFont_);
    highlighter_->updateTypography();
    highlighter_->rehighlight();
    refreshExtraSelections();
    if (show) {
        if (restoreRaw)
            setTextCursor(rawCaret_);
        rawCaret_ = {};
    } else {
        settleVisibleCursor(true);
        rawCaret_ = previous;
        projectedAnchor_ = textCursor().anchor();
        projectedCaret_ = textCursor().position();
        projectionRevision_ = textRevision_;
    }
    if (isVisible()) {
        blockBoundingRect(top.block());
        const auto part = screenPart(top.block());
        const int row = part.paragraph ? part.row->visualLine(0, top.positionInBlock())
            : top.block().layout()->lineForTextPosition(top.positionInBlock()).lineNumber();
        if (row >= 0) verticalScrollBar()->setValue(top.block().firstLineNumber() + row);
        if (caretWasVisible)
            ensureCursorVisible();
    }
    viewport()->update();
    if (onMarkupVisibilityChanged)
        onMarkupVisibilityChanged();
}

void ManuscriptEditor::setPrettyTextEditing(bool enabled)
{
    if (!showManuscriptMarkup_ || isReadOnly() == !enabled) return;
    setReadOnly(!enabled);
    editRun_ = EditRun::None;
    if (onMarkupVisibilityChanged) onMarkupVisibilityChanged();
}

void ManuscriptEditor::refreshMonospacedLayout()
{
    monospacedMinimumWidth_ = 0;
    syncMarkerVisibility(0, document()->blockCount() - 1);
    for (auto block = document()->begin(); block.isValid(); block = block.next()) {
        auto* layout = block.layout();
        if (layout->textOption().wrapMode() == QTextOption::NoWrap ||
            layout->textOption().flags().testFlag(QTextOption::IncludeTrailingSpaces)) {
            layout->setFont(document()->defaultFont());
            block.clearLayout();
        }
    }
    if (highlighter_) highlighter_->rehighlight();
    queueTableScrollUpdate();
    viewport()->update();
}

void ManuscriptEditor::refreshTableWidths()
{
    if (!model_ || !highlighter_ || showManuscriptMarkup_) return;
    screenRows_.clear();
    tableMinimumWidth_ = 0;
    queueTableScrollUpdate();
    document()->documentLayout()->update();
    viewport()->update();
}

void ManuscriptEditor::finishTyping()
{
    if (editing_ || showManuscriptMarkup_)
        return;
    if (!typingInCell_) finishCellPunctuation();
    const auto previous = editRun_;
    editRun_ = EditRun::None;
    if (!punctuation_->pending()) return;
    QScopedValueRollback<bool> guard(editing_, true);
    auto c = textCursor();
    if (previous == EditRun::Typing) c.joinPreviousEditBlock();
    else c.beginEditBlock();
    punctuation_->finish(document(), model_->isGeneric());
    c.endEditBlock();
}

void ManuscriptEditor::prepareSearch()
{
    finishTyping();
    clearVirtual();
}

void ManuscriptEditor::onCursorMoved()
{
    settleVisibleCursor();
    if (horizontalScrollBar()->value() && !editing_ && !replaying_) {
        const auto block = textCursor().block();
        const auto part = screenPart(block);
        if (!(showManuscriptMarkup_ && Monoblock::at(block)) &&
            (!part.row || part.paragraph || part.row->width() + 2 * document()->documentMargin() + 4 <= viewport()->width()))
            horizontalScrollBar()->setValue(0);
    }
    if (!editing_) {
        if (freshParagraph_ != textCursor().block()) freshParagraph_ = {};
        if (!freshCell_.isNull() && freshCell_.position() != textCursor().position()) {
            freshCell_ = {};
            screenRows_.clear();
        }
        if (!draft_.text.isEmpty()) clearWritingDraft();
    }
    tableGoalX_ = -1;
    fromIllustration_ = false;
    pageGoalX_ = -1;
    tableTrailing_ = false;
    updateTableCaret();
    if (!editing_ && !replaying_) {
        typingMask_ = -1;
        if (tablePunctuation_) tablePunctuation_->reset();
        if (tableProposalAt_.valid()) clearProposal();
        if (proposalBlock_.isValid() && textCursor().block() != proposalBlock_) {
            declinedListParagraph_ = proposalBlock_;
            clearProposal();
        }
        vi_->abandon();
        finishTyping();
        clearVirtual();
    }
    if (!editing_) model_->confirmMarkerOutside(rows_ ? -1 : textCursor().blockNumber());
    refreshBand();
}

void ManuscriptEditor::refreshBand()
{
    const int n = textCursor().blockNumber();
    const int line = !rows_ && (model_->isGeneric() || model_->record(n).valid) ? n : -1;
    if (highlighter_) {
        highlighter_->setActiveLine(line);
    }
    if (activeLine_ != line) {
        activeLine_ = line;
        viewport()->update();
    }
}

void ManuscriptEditor::clearEditorSelection()
{
    clearVirtual();
    auto cursor = textCursor();
    cursor.clearSelection();
    setTextCursor(cursor);
}

void ManuscriptEditor::jumpTo(int position, bool center)
{
    selectRange(position, position, center);
}

void ManuscriptEditor::selectRange(int anchor, int position, bool center)
{
    auto cursor = at(anchor);
    cursor.setPosition(clampPosition(position), QTextCursor::KeepAnchor);
    finishTyping();
    clearVirtual();
    clearAlignment();
    setTextCursor(cursor);
    if (center)
        centerCurrentLine();
    else
        ensureCursorVisible();
}

void ManuscriptEditor::selectMatch(int start, int end)
{
    selectRange(end, start, true);
}

void ManuscriptEditor::refreshExtraSelections()
{
    setExtraSelections(showManuscriptMarkup_ ? searchHighlights_ : synonymHighlights_ + spellingHighlights_ + searchHighlights_);
}

void ManuscriptEditor::setSearchHighlights(const QList<QTextEdit::ExtraSelection> &ranges)
{
    searchHighlights_ = ranges;
    refreshExtraSelections();
}

void ManuscriptEditor::setSpellingHighlights(const QList<QTextEdit::ExtraSelection> &ranges)
{
    spellingHighlights_ = ranges;
    refreshExtraSelections();
}

void ManuscriptEditor::setSynonymHighlights(const QList<QTextEdit::ExtraSelection> &ranges)
{
    synonymHighlights_ = ranges;
    refreshExtraSelections();
}

// Qt owns this view marker in the same transaction as the manuscript edit.
ManuscriptEditor::EditViewUndoItem::EditViewUndoItem(ManuscriptEditor &editor)
    : editor_(editor), anchor_(editor.textCursor().anchor()), position_(editor.textCursor().position()),
      topBlock_(editor.firstVisibleBlock().blockNumber()),
      topRow_(editor.verticalScrollBar()->value() - editor.firstVisibleBlock().firstLineNumber()),
      inset_(editor.topInset_), virtualRows_(editor.rows_), virtualTop_(editor.virtualTop_),
      alignment_(editor.alignment_), size_(editor.size()) {}

void ManuscriptEditor::EditViewUndoItem::saveSelection(const QTextCursor &cursor)
{
    redoAnchor_ = cursor.anchor();
    redoPosition_ = cursor.position();
}

void ManuscriptEditor::EditViewUndoItem::restore(bool forward) const
{
    // A space immediately after a word looks exactly like the grid's normal
    // padding in the saved text. Keep its meaning across native undo and redo.
    const auto& state = forward ? newTable : oldTable;
    if (state)
        editor_.tableCache_.insert(state->firstBlock, {state->firstBlock, {state->table, state->table.render(), false}});
    if (forward) {
        auto cursor = editor_.at(redoAnchor_);
        if (appendedLine >= 0) {
            cursor = QTextCursor(editor_.document()->findBlockByNumber(appendedLine));
            cursor.movePosition(QTextCursor::EndOfBlock);
        } else {
            cursor.setPosition(editor_.clampPosition(redoPosition_), QTextCursor::KeepAnchor);
        }
        editor_.setTextCursor(cursor);
        editor_.ensureCursorVisible();
        return;
    }
    auto cursor = editor_.at(anchor_);
    cursor.setPosition(editor_.clampPosition(position_), QTextCursor::KeepAnchor);
    editor_.setTextCursor(cursor);
    if (editor_.showManuscriptMarkup_) {
        editor_.ensureCursorVisible();
        return;
    }
    editor_.setVirtualRows(virtualRows_);
    const bool resized = editor_.size() != size_;
    if (resized && (alignment_ != Alignment::Visible || virtualRows_)) {
        editor_.align(alignment_);
        return;
    }
    editor_.alignment_ = alignment_;
    editor_.setTopInset(inset_);
    const auto top = editor_.document()->findBlockByNumber(topBlock_);
    if (top.isValid()) {
        editor_.blockBoundingRect(top);
        editor_.verticalScrollBar()->setValue(top.firstLineNumber() + topRow_);
    }
    editor_.virtualTop_ = virtualTop_;
    if (resized && !editor_.viewport()->rect().contains(editor_.cursorRect().center()))
        editor_.ensureCursorVisible();
    editor_.viewport()->update();
}

void ManuscriptEditor::replayEdit(bool forward)
{
    QScopedValueRollback<bool> guard(replaying_, true);
    clearProposal();
    editRun_ = EditRun::None;
    punctuation_->reset();
    clearVirtual();
    clearAlignment();
    replayedView_ = nullptr;
    freshParagraph_ = {};
    if (forward) QPlainTextEdit::redo();
    else QPlainTextEdit::undo();
    // Qt sets its own caret after replaying document commands. Restore the
    // writing view once that native operation has returned.
    if (replayedView_) {
        replayedView_->restore(forward);
        replayedView_ = nullptr;
    }
}

void ManuscriptEditor::appendCrumb(const QString &genre)
{
    if (isReadOnly())
        return;
    const bool generic = model_->isGeneric();
    QString header;
    if (generic) {
        if (!genre.isEmpty()) return;
    } else {
        const QString title = genre.isEmpty() ? QString() : model_->nextGenreTitle(genre);
        if (!genre.isEmpty() && title.isEmpty()) return;
        header = model_->nextHeader(title);
        if (header.isEmpty()) return;
    }
    finishTyping();
    const bool recordView = document()->isUndoRedoEnabled() && (!generic || !document()->isEmpty());
    auto view = recordView ? std::make_unique<EditViewUndoItem>(*this) : nullptr;
    clearVirtual();
    clearAlignment();
    QScopedValueRollback<bool> guard(editing_, true);
    QTextCursor c = textCursor();
    c.beginEditBlock();
    c.setPosition((generic ? endOfLastSourceLine(document()) : writingEnd()).position());
    if (generic) {
        if (!document()->isEmpty()) {
            const QString prefix = smartLists_ && !showManuscriptMarkup_ ? GenericList::nextPrefix(c.block()) : QString();
            const auto members = GenericList::beforeEdit(c, QStringLiteral("\n"), !prefix.isEmpty());
            ManuscriptText::insert(c, QStringLiteral("\n"));
            freshParagraph_ = c.block();
            if (!prefix.isEmpty()) {
                setProposal(c.block(), prefix);
                proposalInsertedBlock_ = true;
                priorList_ = members;
            }
        }
    } else {
        while (c.atBlockStart() && c.blockNumber() > 0)
            c.movePosition(QTextCursor::PreviousCharacter);
        const bool prefix = c.blockNumber() == 0 && !model_->record(0).valid &&
            ManuscriptText::blockText(c.block()).left(c.positionInBlock()).trimmed().endsWith(QStringLiteral("//"));
        ManuscriptText::insert(c, (c.atStart() || prefix ? QString() : QStringLiteral("\n")) + header);
    }
    if (view) {
        view->appendedLine = c.blockNumber();
        document()->appendUndoItem(view.release());
    }
    c.endEditBlock();
    setTextCursor(c);
    setFocus();
    ensureCursorVisible();
}

bool ManuscriptEditor::canCopyField(bool header, const QTextCursor &target) const
{
    if (target.isNull() || target.document() != document() || (rows_ && target == textCursor())) return false;
    if (model_->isGeneric()) return !header && target.block().length() > 1;
    const auto &record = model_->record(target.blockNumber());
    return record.valid && record.headerEnd > record.digitsStart;
}

bool ManuscriptEditor::copyField(bool header, const QTextCursor &target)
{
    if (!canCopyField(header, target)) {
        if (copyHint_) copyHint_->hide();
        return false;
    }
    const auto block = target.block();
    const auto &record = model_->record(target.blockNumber());
    const bool generic = model_->isGeneric();
    QTextCursor range(block);
    if (!generic)
        range.setPosition(block.position() + (header ? record.headerStart : record.recordStart));
    range.setPosition(block.position() + (header ? record.headerEnd : block.length() - 1),
                      QTextCursor::KeepAnchor);
    QString text = ManuscriptText::selectedText(range);
    if (header) text = text.toLower();
    const auto label = record.text.mid(record.headerStart, record.headerEnd - record.headerStart);
    const auto message = header ? tr("Header “%1” copied to the clipboard.").arg(text)
        : generic ? tr("Paragraph copied to the clipboard.") : tr("%1 copied to the clipboard.").arg(label);
    if (header || generic) QGuiApplication::clipboard()->setText(text, QClipboard::Clipboard);
    else copySelection(range);
    showCopyHint(message);
    return true;
}

void ManuscriptEditor::showCopyHint(const QString &message)
{
    if (!copyHint_) {
        copyHint_ = new QLabel(viewport());
        copyHint_->setObjectName("copyHint");
        copyHint_->setAttribute(Qt::WA_TransparentForMouseEvents);
        copyHint_->setFocusPolicy(Qt::NoFocus);
        copyHint_->setTextFormat(Qt::PlainText);
        copyHint_->setAutoFillBackground(true);
        copyHint_->setMargin(6);
        copyHint_->setFrameStyle(QFrame::Box | QFrame::Plain);
        copyHintTimer_.setSingleShot(true);
        connect(&copyHintTimer_, &QTimer::timeout, copyHint_, &QLabel::hide);
        connect(this, &QPlainTextEdit::cursorPositionChanged, copyHint_, &QLabel::hide);
        connect(verticalScrollBar(), &QScrollBar::valueChanged, copyHint_, &QLabel::hide);
        connect(horizontalScrollBar(), &QScrollBar::valueChanged, copyHint_, &QLabel::hide);
    }
    const bool dark = palette().color(QPalette::Base).lightness() < 128;
    auto colors = palette();
    colors.setColor(QPalette::Window, dark ? QColor("#283845") : QColor("#fff6d8"));
    colors.setColor(QPalette::WindowText, dark ? Qt::white : Qt::black);
    copyHint_->setPalette(colors);
    copyHint_->setFont(QApplication::font());
    copyHint_->setText(message);
    const QRect bounds = viewport()->rect().adjusted(2, 2, -2, -2);
    const QRect caret = cursorRect();
    copyHint_->setWordWrap(false);
    copyHint_->setMaximumWidth(qMax(1, bounds.width()));
    if (copyHint_->sizeHint().width() > bounds.width()) copyHint_->setWordWrap(true);
    copyHint_->adjustSize();
    const int width = copyHint_->width(), height = copyHint_->height();
    int x = caret.right() + 4;
    if (x + width > bounds.right()) x = caret.left() - width - 4;
    x = qBound(bounds.left(), x, qMax(bounds.left(), bounds.right() - width + 1));
    int y = caret.bottom() + 4;
    if (y + height > bounds.bottom()) y = caret.top() - height - 4;
    copyHint_->move(x, qMax(bounds.top(), y));
    copyHint_->show();
    copyHint_->raise();
    copyHintTimer_.start(2000);
#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
    QAccessibleAnnouncementEvent announcement(copyHint_, message);
#else
    QAccessibleEvent announcement(copyHint_, QAccessible::Alert);
#endif
    QAccessible::updateAccessibility(&announcement);
}

void ManuscriptEditor::copyCrumb() { copyField(false, textCursor()); }
void ManuscriptEditor::copyHeader() { copyField(true, textCursor()); }

void ManuscriptEditor::deleteCrumb()
{
    if (rows_) { clearVirtual(); return; }
    if (isReadOnly())
        return;
    const int line = textCursor().blockNumber();
    finishTyping();
    const auto &r = model_->record(line);
    const bool generic = model_->isGeneric();
    if (!generic && r.headerEnd <= r.digitsStart)
        return;
    auto block = document()->findBlockByNumber(line);
    if (generic && !block.next().isValid() && block.length() == 1)
        return;
    int first = block.position() + (!generic && r.recordStart ? r.headerStart : 0);
    int end = block.position() + block.length() - 1;
    if (block.next().isValid()) {
        if (generic || line > 0 || block.next().length() > 1 || block.next().next().isValid())
            ++end;
    } else if (line > 0) {
        first = block.position() - 1;
    }
    if (generic && block.next().isValid() && !block.next().isVisible()) {
        const auto after = block.next().next();
        if (after.isValid()) end = after.position();
        else {
            end = block.position() + block.length() - 1;
            if (first > 0) --first;
        }
    }
    if (!document()->findBlock(first).isVisible()) first = document()->findBlock(first).position() - 1;
    QScopedValueRollback<bool> guard(editing_, true);
    auto cursor = at(first);
    cursor.setPosition(end, QTextCursor::KeepAnchor);
    const QString removed = removedSelection(cursor);
    cursor.beginEditBlock();
    const auto members = GenericList::beforeEdit(cursor, {}, generic && smartLists_ && !showManuscriptMarkup_);
    replaceAt(cursor, {}, Input::Replacement);
    GenericList::recalculate(document(), members, numberHeadings_);
    cursor.endEditBlock();
    if (cursor.atEnd())
        cursor = writingEnd();
    setTextCursor(cursor);
    ensureCursorVisible();
    copyRemovedText(removed);
}

QTextBlock ManuscriptEditor::crumbEdgeBlock() const
{
    auto block = textCursor().block();
    if (model_->isGeneric())
        return block;
    if (textCursor().atEnd()) {
        while (block.length() == 1 && block.previous().isValid())
            block = block.previous();
    }
    return block;
}

void ManuscriptEditor::moveTo(int position, bool extend)
{
    selectRange(extend ? textCursor().anchor() : position, position, false);
}

bool ManuscriptEditor::moveByControlKey(int key, bool extend)
{
    switch (key) {
    case Qt::Key_Left: case Qt::Key_Right: {
        const bool right = key == Qt::Key_Right;
        const auto current = textCursor();
        auto destination = current;
        destination.movePosition(right ? QTextCursor::NextWord : QTextCursor::PreviousWord);
        const int from = current.position(), to = destination.position();
        const int step = right ? 1 : -1;
        for (int pos = from + step; right ? pos <= to : pos >= to; pos += step) {
            for (const int dash : {pos - 1, pos}) {
                if (dash >= 0 && document()->characterAt(dash) == QChar(0x2014)) {
                    moveTo(pos, extend);
                    return true;
                }
            }
        }
        return false;
    }
    case Qt::Key_Up: case Qt::Key_Down:
        navigate(key == Qt::Key_Up, false, extend);
        return true;
    case Qt::Key_Home: case Qt::Key_End: {
        const auto block = crumbEdgeBlock();
        const int start = model_->isGeneric() ? 0 : model_->record(block.blockNumber()).headerStart;
        const int column = key == Qt::Key_Home ? start : block.length() - 1;
        moveTo(block.position() + column, extend);
        return true;
    }
    case Qt::Key_PageUp:
        moveTo(0, extend);
        return true;
    case Qt::Key_PageDown: {
        if (model_->isGeneric()) {
            moveTo(model_->documentEndPosition(), extend);
            return true;
        }
        const int last = model_->neighbor(blockCount(), true);
        auto end = last >= 0 ? QTextCursor(document()->findBlockByNumber(last)) : writingEnd();
        end.movePosition(QTextCursor::EndOfBlock);
        moveTo(end.position(), extend);
        return true;
    }
    default: return false;
    }
}

void ManuscriptEditor::navigate(bool backward, bool fields, bool extend)
{
    const bool virt = rows_ != 0;
    const int line = virt ? blockCount() : textCursor().blockNumber();
    if (model_->isGeneric()) {
        if (!fields && !virt && navigateTableParagraph(backward, extend)) return;
        const auto current = textCursor();
        const int heading = model_->headingLevel(current.blockNumber());
        const bool insideTitle = !virt && heading &&
            PrettyText::analyze(current.block().text()).visibleOffset(current.positionInBlock()) > 0;
        int next = fields ? model_->neighborTitle(line + int(backward && insideTitle), backward)
                          : model_->neighbor(line, backward);
        while (next >= 0) {
            const auto block = document()->findBlockByNumber(next);
            if (block.isVisible() && (fields || !ManuscriptSpacing::blankBlock(block))) {
                moveTo(block.position() + PrettyText::prefixSize(model_->headingLevel(next)), extend);
                break;
            }
            next = fields ? model_->neighborTitle(next, backward) : model_->neighbor(next, backward);
        }
        return;
    }
    if (fields && !virt) {
        const auto &r = model_->record(line);
        if (r.valid) {
            const int column = textCursor().positionInBlock();
            const int stops[] = {backward ? r.bodyStart : r.titleStart,
                                 backward ? r.titleStart : r.bodyStart};
            for (int stop : stops) {
                if (backward ? stop >= column : stop <= column)
                    continue;
                moveTo(textCursor().block().position() + stop, extend);
                return;
            }
        }
    }
    const int neighbor = model_->neighbor(line, backward);
    if (neighbor < 0)
        return;
    const auto &r = model_->record(neighbor);
    const int stop = fields ? (backward ? r.bodyStart : r.titleStart) : r.headerStart;
    moveTo(document()->findBlockByNumber(neighbor).position() + stop, extend);
}

void ManuscriptEditor::focusInEvent(QFocusEvent* event)
{
    QPlainTextEdit::focusInEvent(event);
    updateTableCaret();
}

void ManuscriptEditor::focusOutEvent(QFocusEvent *e)
{
    tableBlink_.stop();
    vi_->cancel();
    finishTyping();
    QPlainTextEdit::focusOutEvent(e);
}

void ManuscriptEditor::changeEvent(QEvent *event)
{
    QPlainTextEdit::changeEvent(event);
    if (highlighter_ && event->type() == QEvent::PaletteChange) {
        screenRows_.clear();
        highlighter_->updateWarningInk();
    }
    if (highlighter_ && (event->type() == QEvent::FontChange || event->type() == QEvent::ApplicationFontChange)) {
        setTabStopDistance(QFontMetricsF(font(), viewport()).horizontalAdvance(u' ') * spacing_.tabWidth);
        screenRows_.clear();
        highlighter_->updateTypography();
        if (model_->isGeneric())
            highlighter_->rehighlight();
    }
}

QVariant ManuscriptEditor::inputMethodQuery(Qt::InputMethodQuery query) const
{
    // cursorRect() and the drawn suggestion use viewport coordinates. Input methods
    // position their candidate window relative to this widget, including its frame.
    const auto inWidget = [this](const QRect &rect) {
        return rect.translated(viewport()->mapTo(this, QPoint()));
    };
    if (query == Qt::ImCursorRectangle && !showManuscriptMarkup_ && textCursor().block() == proposalBlock_ && !proposal_.isEmpty())
        return inWidget(proposalCaretRect());
    if (model_ && !rows_) {
        const auto cursor = textCursor();
        if (query == Qt::ImCursorRectangle && cursor.block().layout()->preeditAreaText().isEmpty())
            return inWidget(cursorRect());
        if (query == Qt::ImAnchorRectangle) return inWidget(cursorRect(at(cursor.anchor())));
    }
    if (model_ && !showManuscriptMarkup_ && !rows_) {
        const auto cursor = textCursor();
        if (const auto grid = tableAt(cursor.block())) {
            const auto& layout = grid->parsed.layout;
            const auto pos = layout.position(cursor.blockNumber() - grid->firstBlock, cursor.positionInBlock());
            const auto& raw = grid->parsed.table.rows[pos.row][pos.column];
            const auto cell = PrettyText::analyze(raw, false);
            const int v = cell.visibleOffset(pos.offset);
            const auto anchor = at(cursor.anchor());
            switch (query) {
            case Qt::ImCursorRectangle: return inWidget(cursorRect());
            case Qt::ImSurroundingText: return cell.words;
            case Qt::ImTextBeforeCursor: return cell.words.left(v);
            case Qt::ImTextAfterCursor: return cell.words.mid(v);
            case Qt::ImCursorPosition: return v;
            case Qt::ImAnchorPosition: {
                const auto a = layout.position(anchor.blockNumber() - grid->firstBlock, anchor.positionInBlock());
                return a.row == pos.row && a.column == pos.column ? cell.visibleOffset(a.offset) : v;
            }
            case Qt::ImCurrentSelection: return selectionText(cursor);
            case Qt::ImFont: {
                auto selected = font();
                const int style = typingMask_ >= 0 ? typingMask_ : cell.styleAtCaret(pos.offset);
                if (style & PrettyText::Bold) selected.setBold(true);
                if (style & PrettyText::Italic) selected.setItalic(true);
                return selected;
            }
            default: break;
            }
        }
        const auto b = cursor.block();
        const auto text = ManuscriptText::blockText(b);
        if (PrettyText::hasPresentation(text, model_->isGeneric())) {
            const auto line = Monoblock::at(b) ? PrettyText::literalLine(text) : PrettyText::analyze(text, model_->isGeneric());
            const int v = line.visibleOffset(cursor.positionInBlock());
            switch (query) {
            case Qt::ImSurroundingText: return line.words;
            case Qt::ImTextBeforeCursor: return line.words.left(v);
            case Qt::ImTextAfterCursor: return line.words.mid(v);
            case Qt::ImCursorPosition: return v;
            case Qt::ImAnchorPosition: return line.visibleOffset(cursor.anchor() - b.position());
            case Qt::ImCurrentSelection: return selectionText(cursor);
            default: break;
            }
        }
    }
    if (query == Qt::ImFont && !showManuscriptMarkup_ && highlighter_) {
        const auto cursor = textCursor();
        const auto block = cursor.block();
        auto face = paragraphFont(block);
        if (Monoblock::at(block)) return face;
        const auto text = block.text();
        const auto line = PrettyText::analyze(text, model_->isGeneric());
        const int style = typingMask_ >= 0 ? typingMask_ : line.styleAtCaret(cursor.positionInBlock());
        if (style & PrettyText::Bold) {
            const int weight = line.headingStyle ? heavierTitleWeight(face) : int(QFont::Bold);
            if (weight) face.setWeight(QFont::Weight(weight));
        }
        if (style & PrettyText::Italic) face.setItalic(true);
        if (!model_->isGeneric()) {
            const auto& record = model_->record(block.blockNumber());
            const int pos = cursor.positionInBlock();
            if (record.valid && pos >= record.titleStart && pos <= record.titleEnd) face.setBold(true);
            if (record.valid && pos >= record.headerStart && pos <= record.headerEnd) face.setItalic(true);
        }
        return face;
    }
    return QPlainTextEdit::inputMethodQuery(query);
}

void ManuscriptEditor::startViSelection()
{
    if (!showManuscriptMarkup_)
        vi_->start();
}

bool ManuscriptEditor::viSelectionActive() const
{
    return vi_->active();
}

bool ManuscriptEditor::awaitingViMovement() const
{
    return vi_->awaitingMovement();
}

QFont ManuscriptEditor::titleFont() const
{
    auto face = showManuscriptMarkup_ ? writingFont_ : font();
    if (model_->isGeneric() && !spacing_.titleFontFamily.isEmpty())
        face.setFamilies({spacing_.titleFontFamily});
    return face;
}

qreal ManuscriptEditor::wrappedImageSpace() const
{
    const auto regular = showManuscriptMarkup_ ? writingFont_ : font();
    return QFontMetrics(regular, viewport()).height() * spacing_.imageSpacingPercent / 100.;
}

void ManuscriptEditor::setViewFonts(const QFont& writing, const QFont& raw)
{
    writingFont_ = writing;
    const bool monoFontChanged = rawFont_ != raw;
    rawFont_ = raw;
    if (monoFontChanged && Monoblock::boundaryCount(document())) refreshMonospacedLayout();
    const auto& current = showManuscriptMarkup_ ? rawFont_ : writingFont_;
    if (font() != current)
        setFont(current);
    else if (showManuscriptMarkup_)
        viewport()->update();
}

int ManuscriptEditor::titleSpacingSide(const QTextBlock& block) const
{
    if (!block.isValid() || !model_ || !model_->isGeneric() || Monoblock::at(block)) return -1;
    const int line = block.blockNumber();
    const auto& row = model_->record(line);
    if (row.tableLine || row.headingLevel || row.role == ParagraphRole::HorizontalRule || !ManuscriptSpacing::blankBlock(block))
        return -1;
    if (spacing_.titles.enabled[TitleSpacing::BlankBefore] && block.next().isValid() && model_->headingLevel(line + 1))
        return TitleSpacing::BlankBefore;
    if (spacing_.titles.enabled[TitleSpacing::BlankAfter] && line > 0 && model_->headingLevel(line - 1))
        return TitleSpacing::BlankAfter;
    return -1;
}

int ManuscriptEditor::blankLinePercent(const QTextBlock& block) const
{
    if (!block.isValid() || !model_ || !model_->isGeneric() || Monoblock::at(block)) return -1;
    const int side = titleSpacingSide(block);
    if (side >= 0) return spacing_.titles.height[side];
    return ManuscriptSpacing::blankBlock(block) ? spacing_.blankHeight : -1;
}

int ManuscriptEditor::displayBlankLinePercent(const QTextBlock& block) const
{
    if (block.isValid() && block.length() == 1 && !rows_
        && (block == freshParagraph_ || !block.layout()->preeditAreaText().isEmpty())) return -1;
    return blankLinePercent(block);
}

QFont ManuscriptEditor::paragraphFont(const QTextBlock& block) const
{
    return highlighter_ ? highlighter_->paragraphFormat(block).font() : font();
}

QRect ManuscriptEditor::proposalCaretRect() const
{
    const auto box = tableProposalAt_.valid() ? cursorRect() : cursorRect(QTextCursor(proposalBlock_));
    const QFontMetrics metrics(paragraphFont(proposalBlock_), viewport());
    return box.translated(metrics.horizontalAdvance(proposal_), 0);
}

void ManuscriptEditor::setWritingSpacing(const WritingSpacing& value)
{
    if (value == spacing_)
        return;
    const bool titlesChanged = value.titleFontFamily != spacing_.titleFontFamily;
    spacing_ = value;
    fitWritingArea();
    if (titlesChanged && highlighter_) highlighter_->updateTypography();
    spacing_.tabWidth = qMax(1, spacing_.tabWidth);
    setTabStopDistance(QFontMetricsF(font(), viewport()).horizontalAdvance(u' ') * spacing_.tabWidth);
    screenRows_.clear();
    if (highlighter_) highlighter_->rehighlight();
    document()->documentLayout()->update();
    viewport()->update();
    if (onWritingLayoutChanged) onWritingLayoutChanged();
}
