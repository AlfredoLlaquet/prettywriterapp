#include "manuscripteditor.h"
#include "monoblock.h"
#include "prettytext.h"

#include <QApplication>
#include <QClipboard>
#include <QInputMethodEvent>
#include <QKeyEvent>
#include <QTextBlock>

namespace {
void require(bool ok, const char* expression, int line)
{
    if (!ok) qFatal("Manuscript spacing line %d: %s", line, expression);
}
#define CHECK(condition) require(bool(condition), #condition, __LINE__)

void key(ManuscriptEditor& editor, int code, Qt::KeyboardModifiers modifiers = {}, const QString& text = {})
{
    QKeyEvent event(QEvent::KeyPress, code, modifiers, text);
    QApplication::sendEvent(&editor, &event);
}

void type(ManuscriptEditor& editor, const QString& text)
{
    for (auto c : text) key(editor, c.toUpper().unicode(), {}, QString(c));
}

void selectBlock(ManuscriptEditor& editor, int line, int offset = 0)
{
    editor.jumpTo(editor.document()->findBlockByNumber(line).position() + offset, false);
}

void exactInput(ManuscriptEditor& editor)
{
    editor.loadText("x\n\n\n");
    selectBlock(editor, 0);
    key(editor, Qt::Key_Tab);
    type(editor, "  ");
    key(editor, Qt::Key_End);
    QApplication::clipboard()->setText(" \t \n \t ");
    editor.paste();
    const QString source = "\t  x \t \n \t \n\n\n";
    CHECK(editor.manuscriptText() == source);
    key(editor, Qt::Key_Backtab, Qt::ShiftModifier);
    editor.setShowManuscriptMarkup(true);
    CHECK(editor.manuscriptText() == source);
    selectBlock(editor, editor.blockCount() - 1);
    key(editor, Qt::Key_Down);
    type(editor, "X");
    CHECK(editor.virtualRows() == 1 && editor.manuscriptText() == source);
    editor.setPrettyTextEditing(true);
    type(editor, "X");
    CHECK(editor.manuscriptText() == source + "\nX");
    editor.undo();
    CHECK(editor.manuscriptText() == source);
    editor.setShowManuscriptMarkup(false);
    selectBlock(editor, editor.blockCount() - 1);
    key(editor, Qt::Key_Down);
    key(editor, Qt::Key_Down);
    CHECK(editor.virtualRows() == 2 && editor.manuscriptText() == source);
    type(editor, "X");
    CHECK(editor.manuscriptText() == source + "\n\nX");
    editor.undo();
    CHECK(editor.manuscriptText() == source);
}

void endMarker(ManuscriptEditor& editor)
{
    const auto original = editor.palette();
    auto paper = original;
    const QColor ink("#334fbe");
    paper.setColor(QPalette::Base, Qt::white);
    paper.setColor(QPalette::Text, Qt::black);
    paper.setColor(QPalette::PlaceholderText, ink);
    editor.setPaperPalette(paper);
    int prior = 0;
    for (int breaks : {0, 1, 3}) {
        editor.loadText(QStringLiteral("ordinary text") + QString(breaks, u'\n'));
        QApplication::processEvents();
        const auto last = editor.cursorRect(QTextCursor(editor.document()->lastBlock()));
        const auto screen = editor.viewport()->grab().toImage();
        const qreal scale = screen.devicePixelRatio();
        int left = screen.width(), right = 0, top = screen.height();
        for (int y = qRound(last.bottom() * scale); y < screen.height(); ++y) {
            for (int x = 0; x < screen.width(); ++x) {
                const auto color = screen.pixelColor(x, y);
                if (qAbs(color.red() - ink.red()) + qAbs(color.green() - ink.green()) + qAbs(color.blue() - ink.blue()) < 50) {
                    top = qMin(top, y); left = qMin(left, x); right = qMax(right, x);
                }
            }
        }
        CHECK(right - left > screen.width() * 0.8);
        CHECK(top > prior && top >= last.bottom() * scale);
        prior = top;
        CHECK(editor.manuscriptText() == QStringLiteral("ordinary text") + QString(breaks, u'\n'));
    }
    editor.setPaperPalette(original);
}

void cleanup(ManuscriptEditor& editor)
{
    const QString block = Monoblock::opening() + "\n  x\t\t  y  \n" + Monoblock::closing();
    const QString link = QStringLiteral("◖two  words◗ (folder/a  b.pretty.txt#p\"the  clock\")");
    const auto text = QStringLiteral("  a  b  \n    \n\n") + link + "  \nA\u00a0  B \n" + block + "\n\n\n";
    editor.loadText(text);
    editor.cleanManuscript(false);
    CHECK(editor.manuscriptText() == QStringLiteral(" a b\n\n\n◖two words◗ (folder/a  b.pretty.txt#p\"the  clock\")\nA\u00a0 B\n") + block + "\n\n\n");
    editor.undo();
    CHECK(editor.manuscriptText() == text);
    editor.loadText("a\tB\nabc\tx\na界\tx\n" + block + "\n\n");
    editor.cleanManuscript(true);
    CHECK(editor.manuscriptText() == "a   B\nabc x\na界 x\n" + block + "\n\n");
    editor.undo();
    CHECK(editor.manuscriptText() == "a\tB\nabc\tx\na界\tx\n" + block + "\n\n");
}

void blankLines(ManuscriptEditor& editor)
{
    WritingSpacing spacing;
    spacing.titles.height = {85, 35};
    editor.setWritingSpacing(spacing);
    editor.loadText("─ Upper ─\n \t \nLower\n \n\n");
    selectBlock(editor, 2);
    editor.applyHeading(2);
    CHECK(editor.manuscriptText() == "─ Upper ─\n \t \n─ ─ Lower\n \n\n");
    const auto shared = editor.document()->findBlockByNumber(1);
    CHECK(editor.blankLinePercent(shared) == 85);
    spacing.titles.enabled[TitleSpacing::BlankBefore] = false;
    editor.setWritingSpacing(spacing);
    CHECK(editor.blankLinePercent(shared) == 35);
    editor.loadText("one\n\nlast");
    selectBlock(editor, 1);
    QApplication::processEvents();
    const int small = editor.cursorRect().height();
    const auto emptyRow = editor.viewport()->grab().toImage();
    type(editor, "X");
    const int normal = editor.cursorRect().height();
    CHECK(normal > small);
    const auto occupiedRow = editor.viewport()->grab().toImage();
    key(editor, Qt::Key_Backspace);
    CHECK(editor.manuscriptText() == "one\n\nlast");
    CHECK(editor.cursorRect().height() == small);
    QApplication::processEvents();
    const auto erasedRow = editor.viewport()->grab().toImage();
    const qreal scale = erasedRow.devicePixelRatio();
    const auto caret = editor.cursorRect();
    const QRect band(qCeil((caret.right() + 1) * scale), qRound(caret.top() * scale),
                     qRound(60 * scale), qRound(normal * scale));
    CHECK(occupiedRow.copy(band) != emptyRow.copy(band));
    CHECK(erasedRow.copy(band) == emptyRow.copy(band));
    selectBlock(editor, 2, 4);
    key(editor, Qt::Key_Return);
    CHECK(editor.manuscriptText() == "one\n\nlast\n\n");
    CHECK(qAbs(editor.cursorRect().height() - normal) <= 1);
    for (bool prose : {true, false}) {
        spacing.autoBlank = prose;
        spacing.autoListBlank = !prose;
        editor.setWritingSpacing(spacing);
        editor.loadText("Body");
        key(editor, Qt::Key_Return);
        CHECK(editor.manuscriptText() == (prose ? "Body\n\n" : "Body\n"));
        editor.loadText("2. A");
        key(editor, Qt::Key_Return);
        CHECK(editor.suggestion() == "3. ");
        type(editor, "B");
        CHECK(editor.manuscriptText() == (prose ? "2. A\n3. B" : "2. A\n\n3. B"));
    }
    for (const auto& item : {QStringLiteral("1. A"), QStringLiteral("* A")}) {
        editor.loadText(item + "\n\nEnd");
        selectBlock(editor, 1);
        type(editor, "  ");
        key(editor, Qt::Key_Tab);
        CHECK(editor.manuscriptText() == item + "\n  \t\nEnd");
        editor.loadText(item);
        editor.continueList();
        CHECK(editor.hasListProposal());
        CHECK(qAbs(editor.cursorRect().height() - normal) <= 1);
        const auto prefix = editor.suggestion();
        type(editor, "B");
        CHECK(editor.textCursor().block().text() == prefix + "B");
        CHECK(editor.textCursor().atBlockEnd());
    }
    editor.setWritingSpacing({});
}

void navigation(ManuscriptEditor& editor)
{
    const QString text = QStringLiteral("Part\n \t\n\nNext\n\t \n─ Title ─\nEnd");
    editor.loadText(text);
    editor.jumpTo(2, false);
    key(editor, Qt::Key_Down, Qt::ControlModifier | Qt::ShiftModifier);
    CHECK(editor.textCursor().anchor() == 2 && editor.textCursor().position() == text.indexOf("Next"));
    CHECK(editor.selectionText() == "rt\n \t\n\n");
    key(editor, Qt::Key_Up, Qt::ControlModifier);
    CHECK(editor.textCursor().position() == 0);
    key(editor, Qt::Key_Down, Qt::AltModifier);
    CHECK(editor.textCursor().blockNumber() == 5 && editor.textCursor().positionInBlock() == 2);
    editor.loadText("Book // Crumb 1: Sea: Blue.");
    editor.jumpTo(0, false);
    key(editor, Qt::Key_Down, Qt::AltModifier);
    CHECK(editor.textCursor().position() == editor.manuscriptText().indexOf("Sea"));
    key(editor, Qt::Key_Down, Qt::AltModifier);
    CHECK(editor.textCursor().position() == editor.manuscriptText().indexOf("Blue"));
}

void punctuation(ManuscriptEditor& editor)
{
    editor.setSmartPunctuation(true);
    for (const auto& pair : {qMakePair(QStringLiteral("--"), QChar(u'—')),
                             qMakePair(QStringLiteral("..."), QChar(u'…')),
                             qMakePair(QStringLiteral("\""), QChar(u'“'))}) {
        editor.loadText({});
        type(editor, pair.first);
        key(editor, Qt::Key_Left);
        CHECK(editor.manuscriptText() == pair.second && editor.textCursor().position() == 0);
    }
    editor.loadText({});
    QInputMethodEvent committed;
    committed.setCommitString(QStringLiteral("--─..."));
    QApplication::sendEvent(&editor, &committed);
    key(editor, Qt::Key_Left);
    CHECK(editor.manuscriptText() == QStringLiteral("—\\─…"));
    editor.loadText({});
    type(editor, "--");
    key(editor, Qt::Key_Backspace);
    type(editor, "-");
    key(editor, Qt::Key_Left);
    CHECK(editor.manuscriptText() == QStringLiteral("—") && editor.textCursor().position() == 0);
    editor.loadText("◂last▸ word");
    editor.jumpTo(6, false);
    type(editor, "\"");
    key(editor, Qt::Key_Left);
    CHECK(PrettyText::analyze(editor.manuscriptText()).words == "last” word");
    editor.loadText("◖visit◗ (local/“hidden) ");
    type(editor, "\"");
    key(editor, Qt::Key_Left);
    CHECK(PrettyText::analyze(editor.manuscriptText()).words == "visit “");
}

void manualLists(ManuscriptEditor& editor)
{
    editor.setSmartLists(false, false);
    editor.loadText("─ 7. A ─\n─ 8. B ─\n─ 9. C ─\n─ ─ 9.1. Child\n─ 1. Restart ─\n1. X\n2. Y\n3. Z");
    selectBlock(editor, 1, 4);
    editor.deleteCrumb();
    selectBlock(editor, 1, 4);
    editor.recalculateLists(false);
    CHECK(editor.manuscriptText() == "─ 7. A ─\n─ 8. C ─\n─ ─ 8.1. Child\n─ 1. Restart ─\n1. X\n2. Y\n3. Z");
    editor.setSmartLists(true, true);
    editor.loadText("06) A\n\n08) C\n01) Restart\n02) Next");
    selectBlock(editor, 1);
    editor.recalculateLists(false);
    CHECK(editor.manuscriptText() == "06) A\n\n08) C\n01) Restart\n02) Next");
    selectBlock(editor, 2);
    editor.recalculateLists(false);
    CHECK(editor.manuscriptText() == "06) A\n\n07) C\n01) Restart\n02) Next");
    auto table = *PrettyTable::Table::create(3, 2, 45, PrettyTable::Border::Mixed);
    table.rows[0] = {"4. First", "1. Other"};
    table.rows[1] = {"", "3. Other sequence"};
    table.rows[2] = {"6. Last", ""};
    const auto rendered = table.render();
    editor.loadText(rendered.lines.join(u'\n'));
    const auto target = rendered.source({2, 0, 3});
    selectBlock(editor, target.line, target.offset);
    editor.recalculateLists(false);
    table.rows[2][0] = "5. Last";
    CHECK(editor.manuscriptText() == table.render().lines.join(u'\n'));
    editor.undo();
    CHECK(editor.manuscriptText() == rendered.lines.join(u'\n'));
}
}

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    ManuscriptEditor editor;
    editor.resize(720, 600);
    editor.show();
    editor.setFocus();
    QApplication::processEvents();
    exactInput(editor);
    endMarker(editor);
    cleanup(editor);
    blankLines(editor);
    navigation(editor);
    punctuation(editor);
    manualLists(editor);

}
