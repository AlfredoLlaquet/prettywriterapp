#include "prettytext.h"
#include "manuscripteditor.h"
#include <QApplication>
#include <QClipboard>
#include <QMimeData>
#include <QScrollBar>
#include <QInputMethodEvent>
#include <QKeyEvent>
#include <QMouseEvent>
#include <cstdio>
#include <cstdlib>

namespace {
void require(bool ok, const char* message)
{
    if (!ok) {
        std::fprintf(stderr, "Table editor failed: %s\n", message);
        std::exit(1);
    }
}
void key(ManuscriptEditor& editor, int key, Qt::KeyboardModifiers mods = {})
{
    QKeyEvent event(QEvent::KeyPress, key, mods);
    QApplication::sendEvent(&editor, &event);
}
void type(ManuscriptEditor& editor, const QString& text)
{
    QInputMethodEvent event;
    event.setCommitString(text);
    QApplication::sendEvent(&editor, &event);
}
ManuscriptEditor::LocatedTable grid(ManuscriptEditor& editor)
{
    auto found = editor.tableAt(editor.document()->findBlockByNumber(1));
    require(bool(found), "document contains a recognized table");
    return *found;
}
void place(ManuscriptEditor& editor, int row, int column, int offset)
{
    const auto table = grid(editor);
    const auto source = table.parsed.layout.source({row, column, offset});
    auto cursor = QTextCursor(editor.document()->findBlockByNumber(table.firstBlock + source.line));
    cursor.setPosition(cursor.position() + source.offset);
    editor.setTextCursor(cursor);
}
PrettyTable::Position position(ManuscriptEditor& editor)
{
    const auto table = grid(editor);
    const auto cursor = editor.textCursor();
    return table.parsed.layout.position(cursor.blockNumber() - table.firstBlock, cursor.positionInBlock());
}
void at(ManuscriptEditor& editor, int row, int col, int offset)
{
    const auto where = position(editor);
    require(where.row == row && where.column == col && where.offset == offset, "caret in the expected cell and offset");
}
void select(ManuscriptEditor& editor, PrettyTable::Position a, PrettyTable::Position b)
{
    place(editor, a.row, a.column, a.offset);
    const auto table = grid(editor);
    const auto dest = table.parsed.layout.source(b);
    auto cursor = editor.textCursor();
    cursor.setPosition(editor.document()->findBlockByNumber(table.firstBlock + dest.line).position() + dest.offset,
                       QTextCursor::KeepAnchor);
    editor.setTextCursor(cursor);
}

void formattingAfterBackslashes(ManuscriptEditor& editor)
{
    auto table = PrettyTable::Table::create(1, 1, 45, PrettyTable::Border::Fine).value();
    auto load = [&](const QString& cell) {
        table.rows[0][0] = cell;
        editor.loadText(table.render().lines.join(u'\n'));
    };
    auto paste = [&](const QString& marked, const QString& plain) {
        auto* rich = new QMimeData;
        rich->setData("application/x-prettywriter-fragment-v2", marked.toUtf8());
        rich->setText(plain);
        QApplication::clipboard()->setMimeData(rich);
        editor.paste();
    };
    load("R\\");
    place(editor, 0, 0, 2);
    paste("◂word▸ ◖label◗ (doc)", "word label");
    auto revised = PrettyText::analyze(grid(editor).parsed.table.rows[0][0], false);
    require(revised.words == "R\\word label" && revised.styles[2] == PrettyText::Bold
            && revised.references.size() == 1, "pasting marked text after a cell backslash retains the slash, emphasis and link");
    load("◖label◗ (doc)");
    place(editor, 0, 0, 0);
    paste("◃word▹\\", "word\\");
    revised = PrettyText::analyze(grid(editor).parsed.table.rows[0][0], false);
    require(revised.words == "word\\label" && revised.styles[0] == PrettyText::Italic && revised.references.size() == 1,
            "a rich paste ending in a backslash preserves the link already in the cell");

    const auto previousNotice = editor.onPasteRefused;
    int notices = 0;
    editor.onPasteRefused = [&](const QString& message) {
        require(message.contains("backslash", Qt::CaseInsensitive), "explains the literal backslash adjacent to the picture");
        ++notices;
    };
    const QString picture = QStringLiteral("● sample.png ○");
    load("A\\");
    place(editor, 0, 0, 2);
    paste(picture, QString(QChar::ObjectReplacementCharacter));
    require(notices == 1 && grid(editor).parsed.table.rows[0][0] == "A\\", "pasting an image after a backslash keeps the original cell");
    load(picture);
    place(editor, 0, 0, 0);
    type(editor, "\\");
    require(notices == 2 && grid(editor).parsed.table.rows[0][0] == picture, "typing a backslash before a cell picture keeps the image");
    load("\\ " + picture);
    place(editor, 0, 0, 2);
    key(editor, Qt::Key_Backspace);
    require(notices == 3 && grid(editor).parsed.table.rows[0][0] == "\\ " + picture, "backspace keeps the last space before a cell image");
    select(editor, {0,0,1}, {0,0,2});
    QApplication::clipboard()->setText("retained clipboard");
    editor.cut();
    require(notices == 4 && grid(editor).parsed.table.rows[0][0] == "\\ " + picture
        && QApplication::clipboard()->text() == "retained clipboard", "a refused cut preserves the cell, image, and previous clipboard");
    editor.onPasteRefused = previousNotice;
}

void emphasisAcrossTables(ManuscriptEditor& editor)
{
    auto table = PrettyTable::Table::create(1, 2, 23, PrettyTable::Border::Mixed).value();
    table.rows[0] = {"many words that wrap", "second cell"};
    const QString original = "Before\n" + table.render().lines.join(u'\n') + "\nAfter";
    editor.loadText(original);
    editor.selectAll();
    editor.toggleEmphasis(PrettyText::Bold);
    auto formatted = grid(editor).parsed.table;
    require(formatted.border == table.border && formatted.widths == table.widths
            && formatted.rows[0] == QStringList{QStringLiteral("◂many words that wrap▸"), QStringLiteral("◂second cell▸")},
            "formatting a manuscript changes each cell's text and preserves the table structure");
    require(editor.manuscriptText().startsWith(QStringLiteral("◂Before▸\n"))
            && editor.manuscriptText().endsWith(QStringLiteral("\n◂After▸"))
            && editor.emphasisState(PrettyText::Bold).checkState(PrettyText::Bold) == Qt::Checked,
            "the shared format state covers visible prose and cells while ignoring grid borders");
    editor.toggleEmphasis(PrettyText::Bold);
    require(editor.manuscriptText() == original, "turning the selected format off recovers the exact original text");

    for (bool backward : {false, true}) {
        editor.loadText(original);
        place(editor, 0, 1, 6);
        const int inCell = editor.textCursor().position();
        const int inProse = editor.document()->lastBlock().position() + 2;
        QTextCursor range(editor.document());
        range.setPosition(backward ? inProse : inCell);
        range.setPosition(backward ? inCell : inProse, QTextCursor::KeepAnchor);
        editor.setTextCursor(range);
        const auto selection = editor.selectionText();
        editor.toggleEmphasis(PrettyText::Italic);
        formatted = grid(editor).parsed.table;
        require(formatted.rows[0] == QStringList{"many words that wrap", QStringLiteral("second ◃cell▹")}
                && editor.manuscriptText().endsWith(QStringLiteral("\n◃Af▹ter")),
                "the same logical partial range is formatted in both selection directions");
        require(editor.selectionText() == selection, "formatted partial selection still covers exactly the original words");
        editor.undo();
        require(editor.manuscriptText() == original, "one undo restores both the prose and the selected cells");
    }
}
}
int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    ManuscriptEditor editor;
    editor.resize(720, 460);
    editor.show();
    editor.activateWindow();
    editor.setFocus();
    QApplication::processEvents();
    editor.setSmartPunctuation(false);
    auto settings = editor.writingSpacing();
    settings.autoBlank = false;
    settings.autoListBlank = false;
    editor.setWritingSpacing(settings);
    const auto blank = PrettyTable::Table::create(2, 2, 29, PrettyTable::Border::Mixed).value();
    for (const auto &first : {QStringLiteral("• One"), QStringLiteral("1. One")}) {
        auto table = blank;
        table.rows[0][0] = first;
        editor.loadText(table.render().lines.join(u'\n'));
        place(editor, 0, 0, int(first.size()));
        key(editor, Qt::Key_Return);
        const auto proposed = first.startsWith(u'•') ? QStringLiteral("• ") : QStringLiteral("2. ");
        require(editor.suggestion() == proposed && grid(editor).parsed.table.rows[0][0] == first + u'\n',
                "The proposed marker stays outside the cell text");
        QApplication::clipboard()->setText(QStringLiteral("• Two"));
        editor.paste();
        const auto expected = first + QStringLiteral("\n• Two");
        require(grid(editor).parsed.table.rows[0][0] == expected, "A pasted cell item keeps only its own round bullet");
        editor.undo();
        require(grid(editor).parsed.table.rows[0][0] == first + u'\n', "Undo removes the pasted cell item");
        key(editor, Qt::Key_Return, Qt::ControlModifier | Qt::ShiftModifier);
        require(editor.suggestion() == proposed, "Continue list works in a blank cell paragraph");
        type(editor, QStringLiteral("•"));
        type(editor, " Two");
        require(grid(editor).parsed.table.rows[0][0] == expected, "A typed cell bullet replaces the suggestion");
        key(editor, Qt::Key_Return);
        type(editor, "Three");
        require(grid(editor).parsed.table.rows[0][0] == expected + QStringLiteral("\n• Three"),
                "Typing the next cell item continues the round bullet");
    }
    editor.loadText(QStringLiteral("Before\n\nAfter"));
    editor.writeTable(7, 7, blank, {0, 0, 0});
    at(editor, 0, 0, 0);
    const QString emptySource = editor.manuscriptText();
    type(editor, "1. Ada");
    at(editor, 0, 0, 6);
    key(editor, Qt::Key_Return);
    require(editor.suggestion() == "2. ", "Enter proposes the next item within a cell");
    type(editor, "Two");
    require(grid(editor).parsed.table.rows[0][0] == "1. Ada\n2. Two", "next item persisted in this cell");
    key(editor, Qt::Key_Tab);
    at(editor, 0, 1, 0);
    type(editor, "red");
    require(grid(editor).parsed.table.rows[0][1] == "red", "horizontal neighbors have independent lists");
    key(editor, Qt::Key_Tab);
    at(editor, 1, 0, 0);
    type(editor, "Three");
    require(grid(editor).parsed.table.rows[1][0] == "3. Three", "lists continue from the last item in the cell above");
    key(editor, Qt::Key_Backtab, Qt::ShiftModifier);
    at(editor, 0, 1, 0);
    key(editor, Qt::Key_Left);
    at(editor, 0, 0, 13);
    key(editor, Qt::Key_Right);
    at(editor, 0, 1, 0);
    key(editor, Qt::Key_Down);
    at(editor, 1, 1, 0);
    type(editor, "long sentence with wrapped words");
    const auto wrapped = grid(editor).parsed.table.rows[1][1];
    require(wrapped == "long sentence with wrapped words", "a wrapped cell retains all words");
    select(editor, {1,1,0}, {1,1,int(wrapped.size())});
    editor.copy();
    require(QApplication::clipboard()->text() == wrapped, "copied wrapped cell has no neighboring text or borders");
    editor.cut();
    require(grid(editor).parsed.table.rows[1][1].isEmpty(), "cut preserves an empty cell");
    editor.undo();
    require(grid(editor).parsed.table.rows[1][1] == wrapped, "undo restores cut table contents");
    editor.redo();
    require(grid(editor).parsed.table.rows[1][1].isEmpty(), "redo restores the edited grid");
    editor.paste();
    require(grid(editor).parsed.table.rows[1][1] == wrapped, "clipboard paste into cell is one replacement");

    place(editor, 0, 1, 0);
    editor.applyHeading(2);
    editor.changeRule(true);
    require(grid(editor).parsed.table.rows[0][1] == "red" && editor.model().headingLevel(editor.textCursor().blockNumber()) == 0,
            "title and rule commands preserve the table");
    select(editor, {0,1,0}, {0,1,3});
    editor.insertLiteral(QStringLiteral("— Title marker"));
    require(grid(editor).parsed.table.rows[0][1] == QStringLiteral("— Title marker"), "title markers in cells are ordinary words");

    settings.autoBlank = true;
    settings.autoListBlank = true;
    editor.setWritingSpacing(settings);
    place(editor, 0, 1, 14);
    key(editor, Qt::Key_Return);
    type(editor, "Next");
    require(grid(editor).parsed.table.rows[0][1].contains("\n\nNext"), "automatic blank line belongs to the cell");

    const auto source = editor.manuscriptText();
    editor.setShowManuscriptMarkup(true);
    require(editor.manuscriptText() == source, "showing Pretty Text preserves the literal grid");
    editor.setShowManuscriptMarkup(false);
    require(editor.manuscriptText() == source, "returning to writing preserves canonical bytes");
    auto pressText = [&](QChar letter) {
        QKeyEvent event(QEvent::KeyPress, letter.toUpper().unicode(), Qt::NoModifier, QString(letter));
        QApplication::sendEvent(&editor, &event);
        QApplication::processEvents();
    };
    editor.loadText(emptySource);
    place(editor, 0, 0, 0);
    for (auto ch : QStringLiteral("two ")) pressText(ch);
    editor.loadText(editor.manuscriptText());
    place(editor, 0, 0, 4);
    for (auto ch : QStringLiteral("words")) pressText(ch);
    require(grid(editor).parsed.table.rows[0][0] == "two words", "a saved space remains part of the word boundary after reopening");

    for (int mask : {int(PrettyText::Bold), int(PrettyText::Italic), int(PrettyText::Bold | PrettyText::Italic)}) {
        editor.loadText(emptySource);
        place(editor, 0, 0, 0);
        if (mask & PrettyText::Bold) editor.toggleEmphasis(PrettyText::Bold);
        if (mask & PrettyText::Italic) editor.toggleEmphasis(PrettyText::Italic);
        pressText(u'x');
        const auto marked = grid(editor).parsed.table.rows[0][0];
        require(PrettyText::analyze(marked, false).styles == QVector<quint8>{quint8(mask)}, "typed letter has exactly the selected styles");
        key(editor, Qt::Key_Backspace);
        require(grid(editor).parsed.table.rows[0][0].isEmpty(), "erasing the last styled character also erases its delimiters");
        editor.undo();
        require(grid(editor).parsed.table.rows[0][0] == marked, "undo restores the balanced styled text");
        editor.redo();
        require(grid(editor).parsed.table.rows[0][0].isEmpty(), "redo leaves a genuinely empty cell");
    }
    auto styled = blank;
    styled.rows[0] = {QStringLiteral("◂abcdefghijklmno▸"), QStringLiteral("◃okay▹")};
    editor.loadText(QStringLiteral("Before\n") + styled.render().lines.join(u'\n'));
    const auto middle = grid(editor).parsed.table.rows[0][0];
    place(editor, 0, 0, 14);
    require(editor.emphasisState(PrettyText::Bold).checkState(PrettyText::Bold) == Qt::Checked,
            "toolbar reads the whole styled cell across a physical wrap");
    select(editor, {0,0,2}, {0,1,3});
    key(editor, Qt::Key_Backspace);
    require(grid(editor).parsed.table.rows[0] == QStringList{QStringLiteral("◂a▸"), QStringLiteral("◃ay▹")},
            "a selection across two styled cells preserves both surviving styles and their borders");
    editor.undo();
    require(grid(editor).parsed.table.rows[0][0] == middle, "undo restores the cross-cell selection edit");
    editor.loadText(emptySource);
    place(editor, 0, 0, 0);
    type(editor, "ab");
    type(editor, " ");
    type(editor, "cd");
    require(grid(editor).parsed.table.rows[0][0] == "ab cd", "typing a space among cell padding retains the word separator");
    editor.undo();
    at(editor, 0, 0, 3);
    require(grid(editor).parsed.table.rows[0][0] == "ab ", "undo preserves the unfinished word separator");
    editor.undo();
    at(editor, 0, 0, 2);
    editor.redo();
    at(editor, 0, 0, 3);
    type(editor, "cd");
    require(grid(editor).parsed.table.rows[0][0] == "ab cd", "typing after undo and redo keeps the separator");
    place(editor, 0, 0, 1);
    key(editor, Qt::Key_Backspace);
    require(grid(editor).parsed.table.rows[0][0] == "b cd", "Backspace edits only the chosen cell");
    key(editor, Qt::Key_Backspace);
    require(grid(editor).parsed.table.rows[0][0] == "b cd", "Backspace at the start protects the border");
    const auto initial = grid(editor);
    const auto start = editor.document()->findBlockByNumber(initial.firstBlock);
    const auto bottom = editor.document()->findBlockByNumber(initial.firstBlock + initial.parsed.layout.lines.size() - 1);
    QTextCursor whole(start);
    whole.setPosition(bottom.position() + bottom.length() - 1, QTextCursor::KeepAnchor);
    editor.setTextCursor(whole);
    editor.copy();
    const auto copiedGrid = initial.parsed.layout.lines.join(u'\n');
    require(QApplication::clipboard()->text() == "b cd\t\n\t" &&
            QApplication::clipboard()->mimeData()->hasHtml(), "whole-table copy supplies visible cell text and rich formatting");
    editor.loadText(QStringLiteral("Before\n\nAfter"));
    editor.setTextCursor(QTextCursor(editor.document()->findBlockByNumber(1)));
    editor.paste();
    require(grid(editor).parsed.layout.lines.join(u'\n') == copiedGrid, "pasting the whole grid preserves alignment and contents");
    editor.loadText({});
    const auto literalExcerpt = QStringLiteral("Before    here\n") + copiedGrid + QStringLiteral("\nAfter    here");
    QApplication::clipboard()->setText(literalExcerpt);
    editor.paste();
    require(editor.manuscriptText() == PrettyText::escapeLiteral(literalExcerpt),
            "plain clipboard input preserves prose spaces and escapes literal table strokes");
    editor.loadText(QStringLiteral("Before    here\n") + copiedGrid + QStringLiteral("\nAfter    here"));
    const auto protectedSource = editor.manuscriptText();
    editor.setTextCursor(QTextCursor(editor.document()->lastBlock()));
    key(editor, Qt::Key_Backspace);
    at(editor, 1, 1, 0);
    auto proseEnd = QTextCursor(editor.document()->firstBlock());
    proseEnd.movePosition(QTextCursor::EndOfBlock);
    editor.setTextCursor(proseEnd);
    key(editor, Qt::Key_Delete);
    at(editor, 0, 0, 0);
    require(editor.manuscriptText() == protectedSource, "deleting across a table edge keeps the outer border and prose intact");
    auto numbered = PrettyTable::Table::create(3, 2, 33, PrettyTable::Border::Fine).value();
    numbered.rows = {{"1. A", "1. Side"}, {"2. B", "2. Side"}, {"3. C", "3. Side"}};
    editor.loadText(QStringLiteral("Before\n\nAfter"));
    editor.writeTable(7, 7, numbered, {0, 0, 4});
    key(editor, Qt::Key_Return);
    type(editor, "New");
    const auto renumbered = grid(editor).parsed.table.rows;
    require(renumbered[0][0] == "1. A\n\n2. New" && renumbered[1][0] == "3. B" && renumbered[2][0] == "4. C",
            "inserting an item in a cell renumbers its followers through blank lines down that column");
    require(renumbered[1][1] == "2. Side" && renumbered[2][1] == "3. Side", "renumbering keeps adjacent column numbers unchanged");
    const auto visual = PrettyTable::Table::create(2, 2, 120, PrettyTable::Border::Mixed).value();
    editor.setViewFonts(QFont("DejaVu Serif", 14), editor.writingFont());
    editor.loadText(QStringLiteral("Before\n\nAfter"));
    editor.writeTable(7, 7, visual, {0,0,0});
    type(editor, QString(44, 'W'));
    place(editor, 1, 0, 0);
    type(editor, QString(44, 'i'));
    const auto fixedSource = editor.manuscriptText();
    int previousLines = 0;
    for (int width : {1000, 500, 300}) {
        editor.resize(width, 460);
        QApplication::processEvents();
        QApplication::processEvents();
        place(editor, 0, 0, 0);
        const auto first = editor.cursorRect();
        place(editor, 0, 0, 1);
        const auto second = editor.cursorRect();
        const qreal normalAdvance = QFontMetricsF(editor.font(), editor.viewport()).horizontalAdvance(u'W');
        require(qAbs(second.left() - first.left() - normalAdvance) < 1.5, "a printed W keeps its natural advance at every window width");
        int count = 1, lastY = first.top();
        for (int offset = 1; offset <= 44; ++offset) {
            place(editor, 0, 0, offset);
            const auto box = editor.cursorRect();
            const auto mouse = editor.cursorForPosition(box.center());
            require(mouse.position() == editor.textCursor().position(), "hit-testing a wrapped letter returns its exact source offset");
            if (box.y() != lastY) ++count;
            lastY = box.y();
        }
        require(count > previousLines && editor.manuscriptText() == fixedSource, "narrowing the viewport adds screen lines without changing the manuscript");
        previousLines = count;
        place(editor, 0, 0, 1);
        key(editor, Qt::Key_Down);
        const auto down = editor.cursorRect();
        require(position(editor).row == 0 && position(editor).column == 0 && down.top() > first.top() && qAbs(down.left() - second.left()) <= 1,
                "Down follows a screen line at the same x inside the cell");
        key(editor, Qt::Key_Up);
        at(editor, 0, 0, 1);
        place(editor, 0, 1, 0);
        const auto neighbor = editor.cursorRect();
        require(neighbor.height() == first.height(), "visiting an empty cell uses the same caret height as a written line");
        const auto image = editor.viewport()->grab().toImage();
        auto pixel = [&](int x, int y) { return image.pixelColor(qRound(x * image.devicePixelRatio()), qRound(y * image.devicePixelRatio())); };
        const auto activeColor = editor.paperAtCaret();
        require(pixel(neighbor.x()+3, first.center().y()) == activeColor &&
                pixel(neighbor.x()+3, lastY + first.height()/2) == activeColor, "the current row is tinted across its full height, including the empty neighboring cell");
        place(editor, 1, 1, 0);
        require(qAbs(editor.cursorRect().x()-neighbor.x()) <= 1, "columns stay aligned across rows of different heights");
        require(editor.manuscriptText() == fixedSource, "navigation and resize preserve the manuscript bytes");
    }
    const auto saved = editor.manuscriptText();
    place(editor, 0, 0, 6);
    QInputMethodEvent composition(QStringLiteral("wide"), {});
    QApplication::sendEvent(&editor, &composition);
    const auto caretInWidget = editor.cursorRect().translated(editor.viewport()->mapTo(&editor, QPoint()));
    require(editor.manuscriptText() == saved && editor.inputMethodQuery(Qt::ImCursorRectangle).toRect() == caretInWidget,
            "a cell composition uses its visual caret and leaves the manuscript intact");
    QInputMethodEvent committed;
    committed.setCommitString("wide");
    QApplication::sendEvent(&editor, &committed);
    require(grid(editor).parsed.table.rows[0][0].mid(6,4) == "wide", "composed text commits at the logical cell offset");
    editor.undo();
    require(editor.manuscriptText() == saved, "undo restores the exact table after composition");

    // Many physical manuscript lines can fit on just one screen line.
    auto narrow = PrettyTable::Table::create(1, 1, 8, PrettyTable::Border::Double).value();
    narrow.rows[0][0] = "one two six ten new red end";
    editor.resize(900, 360);
    editor.loadText(QStringLiteral("Before\n") + narrow.render().lines.join(u'\n') + "\nAfter");
    QApplication::processEvents();
    place(editor, 0, 0, 0);
    const auto from = editor.cursorRect();
    place(editor, 0, 0, narrow.rows[0][0].size());
    require(editor.cursorRect().top() == from.top() && editor.cursorRect().x() > from.x(), "a wide screen cell joins multiple stored fragments on one line");
    const auto raw = editor.manuscriptText();
    editor.setShowManuscriptMarkup(true);
    editor.setShowManuscriptMarkup(false);
    require(editor.manuscriptText() == raw && grid(editor).parsed.layout.lines.size() > 5, "switching representations preserves every character-grid line");
    auto tall = PrettyTable::Table::create(2, 2, 120, PrettyTable::Border::Fine).value();
    tall.rows[0][0] = QStringLiteral("Wide words to wrap. ").repeated(75);
    tall.rows[1][1] = "End";
    editor.resize(300, 180);
    editor.loadText(QStringLiteral("Before\n") + tall.render().lines.join(u'\n') + "\nAfter");
    QApplication::processEvents();
    place(editor, 0, 0, 0);
    for (int step = 0; step < 55; ++step) {
        key(editor, Qt::Key_Down);
        const auto box = editor.cursorRect();
        if (!editor.viewport()->rect().contains(box.center()))
            std::fprintf(stderr, "Step %d offset %d source block %d scroll %d/%d caret %d,%d height %d viewport %dx%d\n",
                step, position(editor).offset, editor.textCursor().blockNumber(), editor.verticalScrollBar()->value(), editor.verticalScrollBar()->maximum(),
                box.x(), box.y(), box.height(), editor.viewport()->width(), editor.viewport()->height());
        require(editor.viewport()->rect().contains(box.center()), "a row taller than the viewport scrolls to the actual visual caret");
        require(editor.cursorForPosition(box.center()).position() == editor.textCursor().position(),
                "scrolling inside a tall row preserves mouse and caret correspondence");
    }
    const auto midRow = position(editor);
    require(midRow.row == 0 && midRow.column == 0 && midRow.offset > 100, "Down traverses independently wrapped lines within the tall row");
    for (int step = 0; step < 55; ++step) key(editor, Qt::Key_Up);
    at(editor, 0, 0, 0);
    key(editor, Qt::Key_End);
    const auto visualEnd = editor.cursorRect();
    require(visualEnd.left() > 25 && visualEnd.top() == editor.cursorRect(QTextCursor(editor.document()->findBlockByNumber(2))).top(),
            "End stays at the end of the current screen line");
    key(editor, Qt::Key_Home);
    at(editor, 0, 0, 0);
    place(editor, 0, 1, 0);
    key(editor, Qt::Key_Return);
    const int fresh = editor.cursorRect().height();
    key(editor, Qt::Key_Left);
    key(editor, Qt::Key_Right);
    require(editor.cursorRect().height() < fresh, "revisiting a blank paragraph in a cell restores blank-line height");
    auto many = PrettyTable::Table::create(1, 12, 86, PrettyTable::Border::Mixed).value();
    many.rows[0][11] = "Wide";
    editor.loadText(QStringLiteral("Before\n") + many.render().lines.join(u'\n') + "\nAfter");
    QApplication::processEvents();
    place(editor, 0, 11, 0);
    QApplication::processEvents();
    require(editor.viewport()->rect().contains(editor.cursorRect().center()), "the last narrow column can be reached at full writing size");
    auto mixed = PrettyTable::Table::create(2, 2, 24, PrettyTable::Border::Fine).value();
    mixed.rows = {{"One extraordinary long word", "right cell"}, {"below", ""}};
    editor.resize(510, 300);
    editor.loadText(QStringLiteral("Before\n") + mixed.render().lines.join(u'\n') + "\nAfter");
    QApplication::processEvents();
    place(editor, 0, 0, 9);
    const auto clicked = editor.cursorRect().center();
    place(editor, 1, 0, 1);
    auto mouse = [&](QEvent::Type type, QPoint where, Qt::MouseButtons held) {
        QMouseEvent event(type, QPointF(where), QPointF(editor.viewport()->mapToGlobal(where)), Qt::LeftButton, held, Qt::NoModifier);
        QApplication::sendEvent(editor.viewport(), &event);
    };
    mouse(QEvent::MouseButtonPress, clicked, Qt::LeftButton);
    mouse(QEvent::MouseButtonRelease, clicked, {});
    at(editor, 0, 0, 9);
    mouse(QEvent::MouseButtonDblClick, clicked, Qt::LeftButton);
    require(editor.selectionText() == "extraordinary", "double-click selects the visible word even across physical grid lines");
    select(editor, {0,0,20}, {0,1,1});
    key(editor, Qt::Key_Left);
    at(editor, 0, 0, 20);
    select(editor, {0,0,20}, {0,1,1});
    key(editor, Qt::Key_Right);
    at(editor, 0, 1, 1);
    place(editor, 0, 0, 16);
    QInputMethodEvent replace;
    replace.setCommitString("X", -10, 4);
    QApplication::sendEvent(&editor, &replace);
    require(grid(editor).parsed.table.rows[0][0] == QString("One extraordinary long word").replace(6,4,"X"),
            "an input method replaces logical text without touching adjacent cells or source wrapping");
    // Word wrap, indentation and an independently enabled list spacer all
    // survive saving, with hard breaks in the fixed left gutter.
    auto cellRules = PrettyTable::Table::create(2, 2, 17, PrettyTable::Border::Double).value();
    cellRules.rows = {{"", "right"}, {"", "end"}};
    editor.loadText(QStringLiteral("Before\n") + cellRules.render().lines.join(u'\n') + "\nAfter");
    settings.tabWidth = 4;
    settings.autoBlank = false;
    settings.autoListBlank = true;
    editor.setWritingSpacing(settings);
    place(editor, 0, 0, 0);
    QApplication::clipboard()->setText("  \talpha   beta\tgamma");
    editor.paste();
    require(grid(editor).parsed.table.rows[0][0] == "    alpha beta gamma", "cell tabs expand at indentation and collapse between words");
    at(editor, 0, 0, 20);
    type(editor, "    ");
    type(editor, "tail");
    require(grid(editor).parsed.table.rows[0][0] == "    alpha beta gamma tail", "a typed gap has exactly one caret stop");
    key(editor, Qt::Key_Return);
    type(editor, "1. Item");
    key(editor, Qt::Key_Return);
    type(editor, "Next");
    const auto rules = grid(editor).parsed.table.rows[0][0];
    require(rules == "    alpha beta gamma tail\n1. Item\n\n2. Next", "ordinary and list paragraphs use independent cell spacing");
    editor.loadText(editor.manuscriptText());
    require(grid(editor).parsed.table.rows[0][0] == rules, "reopened grid retains indentation and all paragraph boundaries");

    // A row's second cell begins physically above some of the first cell's
    // paragraphs. The same logical ordering governs movement, copying and cut.
    place(editor, 0, 0, 0);
    key(editor, Qt::Key_Down, Qt::ControlModifier);
    at(editor, 0, 0, rules.indexOf("1. Item"));
    key(editor, Qt::Key_Down, Qt::ControlModifier);
    at(editor, 0, 0, rules.indexOf("2. Next"));
    key(editor, Qt::Key_Down, Qt::ControlModifier | Qt::ShiftModifier);
    at(editor, 0, 1, 0);
    require(editor.selectionText() == "2. Next\n", "forward selection follows cell reading order across a physical wrap");
    key(editor, Qt::Key_Down, Qt::ControlModifier | Qt::ShiftModifier);
    at(editor, 1, 1, 0);
    key(editor, Qt::Key_Down, Qt::ControlModifier | Qt::ShiftModifier);
    require(editor.textCursor().block().text() == "After" && editor.selectionText() == "2. Next\nright\n\nend\n",
            "selection includes intervening empty cells and continues into prose");
    editor.cut();
    require(grid(editor).parsed.table.rows[0][1].isEmpty() && editor.document()->lastBlock().text() == "After",
            "cut preserves both the ending prose and the partially selected grid");
    editor.undo();
    require(grid(editor).parsed.table.rows[0][0] == rules, "undo recovers the logical cross-boundary selection");
    editor.setTextCursor(QTextCursor(editor.document()->lastBlock()));
    key(editor, Qt::Key_Up, Qt::ControlModifier);
    at(editor, 1, 1, 0);
    key(editor, Qt::Key_Up, Qt::ControlModifier);
    at(editor, 0, 1, 0);
    key(editor, Qt::Key_Up, Qt::ControlModifier);
    at(editor, 0, 0, rules.indexOf("2. Next"));
    editor.setSmartPunctuation(true);
    editor.setSmartLists(false, false);
    place(editor, 1, 0, 0);
    type(editor, "--");
    key(editor, Qt::Key_Left);
    require(grid(editor).parsed.table.rows[1][0] == QStringLiteral("—"), "cell punctuation resolves before moving");
    at(editor, 1, 0, 0);
    place(editor, 1, 0, 1);
    type(editor, "--");
    key(editor, Qt::Key_Backspace);
    type(editor, "-");
    key(editor, Qt::Key_Tab);
    require(grid(editor).parsed.table.rows[1][0] == QStringLiteral("——"), "deletion reactivates a cell punctuation pair");
    editor.setSmartPunctuation(false);

    ManuscriptEditor receiver;
    const auto title = PrettyText::title(1, QStringLiteral("Book ◂◃both▹▸"));
    const auto full = title + u'\n' + PrettyText::rule(PrettyText::DividerStyle::Double)
        + u'\n' + cellRules.render().lines.join(u'\n') + QStringLiteral("\nThis \\◂ is literal.");
    editor.loadText(full);
    editor.selectAll();
    editor.copy();
    require(!QApplication::clipboard()->text().contains(u'▸') && QApplication::clipboard()->text().contains(u'◂'),
            "plain clipboard has authored symbols and no added emphasis marks");
    receiver.paste();
    require(receiver.manuscriptText() == full, "cross-manuscript paste preserves title, emphasis, rule, grid and escaped literals");
    receiver.undo();
    require(receiver.manuscriptText().isEmpty(), "rich paste is one undo item");
    auto *html = new QMimeData;
    html->setHtml("<h2>Section <i>two</i></h2><p><span style='font-size:42pt'>Big</span> <b><i>both</i></b></p>");
    QApplication::clipboard()->setMimeData(html);
    receiver.paste();
    auto pasted = receiver.manuscriptText().split(u'\n');
    require(pasted.size() == 2 && PrettyText::heading(pasted[0]) == 2 && !PrettyText::heading(pasted[1])
            && PrettyText::analyze(pasted[0]).styles.last() == PrettyText::Italic
            && PrettyText::analyze(pasted[1]).styles.last() == (PrettyText::Bold | PrettyText::Italic),
            "foreign HTML honors explicit heading levels and emphasis independently of font size");
    receiver.loadText({});
    auto *rtf = new QMimeData;
    rtf->setData("text/rtf", R"({\rtf1{\stylesheet{\s3\outlinelevel2 Heading 3;}}\pard\s3 Chapter\par\pard\b\i Word})");
    QApplication::clipboard()->setMimeData(rtf);
    receiver.paste();
    pasted = receiver.manuscriptText().split(u'\n');
    require(pasted.size() == 2 && PrettyText::heading(pasted[0]) == 3 && PrettyText::analyze(pasted[1]).styles.last() == 3,
            "RTF-only clipboard carries named structural headings and combined emphasis");
    auto multi = cellRules;
    multi.rows[0][0] = QStringLiteral("◂one\ntwo▸");
    editor.loadText(QStringLiteral("Before\n") + multi.render().lines.join(u'\n') + "\nAfter");
    select(editor, {0, 0, 0}, {0, 0, int(multi.rows[0][0].size())});
    editor.copy();
    receiver.loadText({});
    receiver.paste();
    pasted = receiver.manuscriptText().split(u'\n');
    require(pasted == QStringList{QStringLiteral("◂one▸"), QStringLiteral("◂two▸")},
            "copy from a styled multi-paragraph cell balances emphasis in each prose paragraph");
    receiver.loadText({});
    QApplication::clipboard()->setText(QStringLiteral("◂word▸ and \\◃"));
    receiver.paste();
    receiver.selectAll();
    receiver.copy();
    require(QApplication::clipboard()->text() == QStringLiteral("◂word▸ and \\◃"), "plain text pastes literally and copies with its authored backslash");
    emphasisAcrossTables(editor);
    formattingAfterBackslashes(editor);
    // The source view of another manuscript may contain literal tabs and
    // repeated spaces. Writing View applies the cell rules to the rich paste.
    auto pastedGrid = cellRules;
    pastedGrid.rows[0][0] = QStringLiteral(" \tA   B\tC");
    auto* richGrid = new QMimeData;
    richGrid->setData("application/x-prettywriter-fragment-v2", pastedGrid.render().lines.join(u'\n').toUtf8());
    receiver.loadText({});
    QApplication::clipboard()->setMimeData(richGrid);
    receiver.paste();
    const auto cleanGrid = grid(receiver);
    require(cleanGrid.parsed.table.rows[0][0] == QStringLiteral("    A B C")
            && cleanGrid.parsed.table.widths == pastedGrid.widths && cleanGrid.parsed.table.border == pastedGrid.border,
            "pasted tables normalize logical cell whitespace and keep the original style and column widths");

    auto* foreignGrid = new QMimeData;
    foreignGrid->setHtml("<table><tr><td><p style='white-space:pre-wrap'>   A   B</p></td><td>next</td></tr></table>");
    receiver.loadText({});
    QApplication::clipboard()->setMimeData(foreignGrid);
    receiver.paste();
    const auto foreign = grid(receiver);
    require(foreign.parsed.table.width() == 100 && foreign.parsed.table.rows[0] == QStringList{"   A B", "next"},
            "foreign rich tables get the current default width and retain only paragraph indentation");
    std::puts("Table editing, caret movement, column lists, raw view and undo passed.");
}
