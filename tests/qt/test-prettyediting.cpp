#include "manuscripteditor.h"
#include "prettytext.h"
#include "titleemphasis.h"
#include "wordselection.h"
#include "manuscripttext.h"

#include <QAccessible>
#include <QApplication>
#include <QClipboard>
#include <QInputMethodEvent>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QTextBlock>
#include <QTextLayout>
#include <iostream>

namespace {
int failures = 0;
void check(bool passes, const char* message)
{
    if (!passes) {
        ++failures;
        std::cerr << "FAIL " << message << '\n';
    }
}
void source(const ManuscriptEditor& editor, const QString& expected, const char* message)
{
    if (editor.manuscriptText() != expected) {
        check(false, message);
        std::cerr << "Expected [" << expected.toStdString() << "], got [" << editor.manuscriptText().toStdString() << "]\n";
    }
}
void key(ManuscriptEditor& editor, int code, const QString& text = {}, Qt::KeyboardModifiers modifiers = {})
{
    QKeyEvent event(QEvent::KeyPress, code, modifiers, text);
    QApplication::sendEvent(&editor, &event);
}
void ime(ManuscriptEditor& editor, const QString& text, int start = 0, int length = 0)
{
    QInputMethodEvent event;
    event.setCommitString(text, start, length);
    QApplication::sendEvent(&editor, &event);
}
void syntaxAndEmphasis(ManuscriptEditor& editor)
{
    const QString line = QStringLiteral("─ ◂◃gate▹▸ and ◃◂tower▸▹ with {{a note}} ─");
    editor.loadText(line);
    QApplication::processEvents();
    auto block = editor.document()->firstBlock();
    editor.cursorRect(QTextCursor(block));
    QTextCursor start(block), firstLetter(block);
    firstLetter.setPosition(4);
    check(editor.cursorRect(firstLetter) == editor.cursorRect(start),
          "the title prefix and both emphasis signs use zero horizontal space");
    auto at = line.indexOf("gate");
    editor.selectRange(at + 1, at + 3, false);
    key(editor, Qt::Key_B, {}, Qt::ControlModifier);
    const auto restyled = PrettyText::analyze(editor.manuscriptText());
    check(restyled.words.startsWith("gate and") && restyled.styles.mid(0, 4) == QVector<quint8>({3, 2, 2, 3})
        && editor.manuscriptText().endsWith(" and ◃◂tower▸▹ with {{a note}} ─"),
        "remove partial bold, preserve independent nesting and footnote");
    check(editor.selectionText() == "at", "restyling preserves the selected visible letters");
    editor.undo();
    source(editor, line, "partial emphasis has one undo step");
    editor.loadText("◂north▸ gate");
    editor.jumpTo(7, false);
    key(editor, Qt::Key_Backspace);
    source(editor, "◂nort▸ gate", "backspace across closing delimiter removes one visible letter");
    editor.loadText("a ◂gate▸");
    editor.jumpTo(2, false);
    key(editor, Qt::Key_Delete);
    source(editor, "a ◂ate▸", "delete across opening delimiter removes one visible letter");
    for (const auto& base : {QStringLiteral("one ◂two▸ next"), QStringLiteral("one \\x◃two▹ next")}) {
        const bool backspace = base.contains(u'◃');
        editor.loadText(base);
        editor.jumpTo(backspace ? 6 : 4, false);
        if (backspace) key(editor, Qt::Key_Backspace);
        else key(editor, Qt::Key_Backslash, "\\");
        const auto edited = PrettyText::analyze(editor.manuscriptText());
        check(edited.words == "one \\two next" && edited.styles.value(5) == (backspace ? PrettyText::Italic : PrettyText::Bold),
            "a literal backslash before a styled word keeps the word and its formatting");
        editor.undo();
        source(editor, base, "undo restores the source at an emphasis boundary");
    }
    editor.loadText("─ ◂abcd▸ ─");
    editor.jumpTo(5, false);
    key(editor, Qt::Key_Return, "\n");
    source(editor, "─ ◂ab▸ ─\n◂cd▸", "splitting formatted paragraphs balances each pair");
    editor.undo();
    source(editor, "─ ◂abcd▸ ─", "undo restores the heading and emphasis exactly");
    editor.loadText("─ Title ─");
    editor.jumpTo(2, false);
    key(editor, Qt::Key_Return, "\n");
    source(editor, "\n─ Title ─", "splitting at the beginning preserves the heading on its text");
    editor.loadText("Plain\n─ ◃North▹ ─\nSouth");
    editor.selectRange(0, int(editor.manuscriptText().size()), false);
    key(editor, Qt::Key_B, {}, Qt::ControlModifier);
    const auto lines = editor.manuscriptText().split(u'\n');
    check(lines.size() == 3 && PrettyText::heading(lines[1]) == 1, "multiline emphasis keeps heading syntax outside pairs");
    for (const auto& text : lines) {
        const auto p = PrettyText::analyze(text);
        check(!p.styles.isEmpty() && (p.styles.front() & PrettyText::Bold), "multiline selection styles each paragraph");
    }
    editor.loadText("Book // Crumb 1: Genre #1: body");
    editor.selectAll();
    key(editor, Qt::Key_B, {}, Qt::ControlModifier);
    source(editor, "Book // Crumb 1: Genre #1: ◂body▸", "formatting a crumb preserves collection and genre fields");
    editor.loadText("{{a note}}");
    editor.selectRange(2, 8, false);
    key(editor, Qt::Key_K, {}, Qt::ControlModifier);
    source(editor, "{{a note}}", "italic command leaves literal inline-footnote contents readable");
}
void titleAppearanceAndRawWrapping(ManuscriptEditor& editor)
{
    const QString title = QStringLiteral("─ Word ◂heavy▸ ◃sloped▹ ◂◃both▹▸ ─");
    editor.loadText(title);
    QApplication::processEvents();
    editor.cursorRect(QTextCursor(editor.document()));
    const auto formats = editor.document()->firstBlock().layout()->formats();
    auto style = [&](const QString& word) {
        const int at = title.indexOf(word);
        for (const auto& range : formats)
            if (at >= range.start && at < range.start + range.length) return range.format;
        return QTextCharFormat();
    };
    const int heavier = heavierTitleWeight(editor.font());
    for (const auto& word : {QStringLiteral("heavy"), QStringLiteral("both")})
        check(heavier ? style(word).fontWeight() == heavier : style(word).fontUnderline(),
            "a title's explicit bold has a heavier face or an underline");
    check(style("sloped").fontItalic() && style("both").fontItalic(), "explicit title italics survive both emphasis choices");
    editor.setShowManuscriptMarkup(true);
    editor.loadText(QStringLiteral("abcdefghijklmnop◂◃absolutelyextraordinary▹▸overandout"));
    const auto raw = editor.manuscriptText();
    const auto pairs = PrettyText::analyze(raw).spans;
    for (int w = 130; w <= 380; w += 8) {
        editor.resize(w, 220);
        QApplication::processEvents();
        const auto b = editor.document()->begin();
        editor.cursorRect(QTextCursor(b));
        const auto* layout = b.layout();
        for (int i = 1; i < layout->lineCount(); ++i)
            for (const auto& pair : pairs)
                check(layout->lineAt(i).textStart() != pair.open + 1 && layout->lineAt(i).textStart() != pair.close,
                    "a wrap keeps each emphasis mark with the adjacent formatted character");
    }
    editor.setShowManuscriptMarkup(false);
    editor.resize(340, 310);
}

void unicodeAndClipboard(ManuscriptEditor& editor)
{
    const QString cluster = QString::fromUtf8("👩‍🚀");
    editor.loadText("─ ◂" + cluster + "á▸! ─");
    editor.jumpTo(0, false);
    key(editor, Qt::Key_Right);
    check(editor.textCursor().position() == 3 + cluster.size(), "one arrow passes the entire Unicode grapheme");
    key(editor, Qt::Key_Right, {}, Qt::ShiftModifier);
    check(editor.selectionText() == QStringLiteral("á"), "shift-arrow selects the base and combining accent together");
    key(editor, Qt::Key_Backspace);
    source(editor, "─ ◂" + cluster + "▸! ─", "delete selection leaves neighboring grapheme intact");

    editor.loadText("─ north—mid◂word▸—élève ─");
    auto wordAt = [&](int pos) {
        auto cursor = QTextCursor(editor.document());
        cursor.setPosition(pos);
        return ManuscriptText::selectedText(WordSelection::atCaret(cursor));
    };
    check(wordAt(13) == "midword" && wordAt(21) == "élève", "word tools follow visible spelling through emphasis and stop at em dashes");
    editor.loadText("Book // Crumb 1: Genre #1: mid◂word▸");
    check(wordAt(10) == "Crumb" && wordAt(33) == "midword", "word lookup preserves Crumb fields and joins the emphasized part of a word");

    const QString text("─ ◃North▹ ─\nProse ◂gate▸");
    editor.loadText(text);
    editor.selectAll();
    editor.copy();
    check(QApplication::clipboard()->text() == "North\nProse gate", "external clipboard contains only the visible writing");
    editor.loadText("");
    editor.paste();
    source(editor, text, "the writing view keeps the original title and emphasis");
    editor.setShowManuscriptMarkup(true);
    editor.setPrettyTextEditing(true);
    editor.selectAll();
    editor.paste();
    source(editor, "North\nProse gate", "raw paste follows the ordinary text clipboard");
    editor.setShowManuscriptMarkup(false);
}
void reservedInput(ManuscriptEditor& editor)
{
    const QStringList samples {QStringLiteral("\\a"), QStringLiteral("\\\\"),
        QStringLiteral("A━B"), QStringLiteral("─ ─ ─ ─ ─"), QStringLiteral("\\◃word▹"),
        QStringLiteral("«bonjour» — – {{a note}}"), QStringLiteral("◂word▸ and ◖◗●○"),
        PrettyText::rule(PrettyText::DividerStyle::Double)};
    for (const auto& sample : samples) {
        const auto expected = PrettyText::escapeLiteral(sample);
        for (int entry = 0; entry < 3; ++entry) {
            editor.loadText("Before\nSeveral words");
            const int at = editor.document()->lastBlock().position();
            editor.selectRange(at, at + 7, false);
            if (entry == 0) ime(editor, sample);
            if (entry == 1) editor.insertLiteral(sample);
            if (entry == 2) {
                QApplication::clipboard()->setText(sample);
                editor.paste();
            }
            source(editor, "Before\n" + expected + " words", "literal insertion protects each reserved mark");
            editor.selectAll();
            editor.copy();
            check(QApplication::clipboard()->text() == "Before\n" + sample + " words", "copy restores all entered backslashes");
        }
    }
    editor.loadText("one two three");
    editor.selectRange(3, 8, false);
    editor.toggleEmphasis(PrettyText::Bold);
    source(editor, "one ◂two▸ three", "neighboring spaces stay outside the marks");
    editor.loadText("◂Bold ◃both▹▸ and ◃italic▹");
    editor.selectAll();
    editor.toggleEmphasis(PrettyText::Italic);
    source(editor, "◂◃Bold both▹▸ ◃and italic▹", "emphasis merges with existing styled words and keeps outer spaces plain");
    editor.loadText("─ Pretty Writer™ ─");
    editor.jumpTo(8, false);
    for (int n = 0; n < 6; ++n) key(editor, Qt::Key_Backspace);
    source(editor, "─  Writer™ ─", "backspace preserves the title and its leading space");
    auto rendered = PrettyText::analyze(editor.manuscriptText());
    check(rendered.headingStyle == 1 && rendered.words == " Writer™", "both title bars remain hidden");
    editor.loadText(QStringLiteral("─ A\\◂◂bee▸ ─"));
    editor.jumpTo(6, false);
    check(editor.inputMethodQuery(Qt::ImSurroundingText).toString() == "A◂bee", "input methods read the visible title");
    ime(editor, "x", -2, 2);
    check(PrettyText::analyze(editor.manuscriptText()).words == "xbee", "input method replacements use visible character offsets");

}

void rawInput(ManuscriptEditor& editor)
{
    editor.loadText("");
    editor.setShowManuscriptMarkup(true);
    key(editor, Qt::Key_X, "X");
    editor.insertLiteral("typing disabled");
    source(editor, "", "Pretty Text opens read-only");
    editor.setPrettyTextEditing(true);
    key(editor, Qt::Key_Tab, "\t");
    ime(editor, "1.  --... \"Hi\"   ");
    key(editor, Qt::Key_Return, "\r");
    const auto special = QString(QChar(0x2029)) + QChar(0xfdd0) + QChar(0xfdd1);
    ime(editor, special);
    key(editor, Qt::Key_X, "X");
    ime(editor, "Z", -1, 1);
    key(editor, Qt::Key_Return, "\r");
    key(editor, Qt::Key_Return, "\r");
    const auto expected = QString("\t1.  --... \"Hi\"   \n") + special + "Z\n\n";
    editor.setShowManuscriptMarkup(false);
    editor.setShowManuscriptMarkup(true);
    source(editor, expected, "literal keyboard input, input methods, whitespace, and terminal paragraphs survive toggling");
    QApplication::processEvents();
    QPoint point(15, editor.viewport()->height() - 3);
    QMouseEvent down(QEvent::MouseButtonPress, point, editor.viewport()->mapToGlobal(point),
        Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(editor.viewport(), &down);
    const int rows = editor.virtualRows();
    check(rows > 0, "a raw-view click beyond EOF locates a virtual row without editing");
    key(editor, Qt::Key_A, "a");
    source(editor, expected, "revisiting Pretty Text restores read-only mode");
    editor.setPrettyTextEditing(true);
    key(editor, Qt::Key_A, "a");
    source(editor, expected + QString(rows, u'\n') + "a", "typing commits exactly the chosen number of virtual rows");

    editor.loadText("─ ─ ─ Harbor\n◃quiet▹");
    editor.jumpTo(1, false);
    editor.setShowManuscriptMarkup(false);
    check(editor.textCursor().positionInBlock() == 6, "writing caret snaps after a folded title prefix");
    editor.setShowManuscriptMarkup(true);
    check(editor.textCursor().positionInBlock() == 1, "raw caret returns to its precise offset inside a folded prefix");
    editor.setShowManuscriptMarkup(false);
}
void inlineClipboardJoins(ManuscriptEditor& editor)
{
    const QString picture = QStringLiteral("● art.png ○");
    QString notice;
    editor.onPasteRefused = [&](const QString& reason) { notice = reason; };
    const auto copy = [&](const QString& source) {
        editor.loadText(source);
        editor.selectAll();
        editor.copy();
    };
    for (const auto& fragment : {QStringLiteral("◂one▸"), QStringLiteral("◖one◗ (document.html)")}) {
        copy(fragment);
        editor.loadText("x\\");
        editor.paste();
        const auto line = PrettyText::analyze(editor.manuscriptText());
        check(line.words == "x\\one" && (fragment.startsWith(u'◂') ? line.styles.value(2) == PrettyText::Bold
               : line.references.size() == 1 && !line.references.first().image),
              "rich paste after a literal backslash preserves the visible text and the incoming formatting");
        editor.undo();
        source(editor, "x\\", "pasting a formatted fragment at a backslash undoes in one step");
    }
    copy("◂x▸\\");
    editor.loadText("◃right▹");
    editor.jumpTo(0, false);
    editor.paste();
    auto line = PrettyText::analyze(editor.manuscriptText());
    check(line.words == "x\\right" && line.styles.value(0) == PrettyText::Bold && line.styles.value(2) == PrettyText::Italic
              && line.visibleOffset(editor.textCursor().positionInBlock()) == 2,
          "a pasted trailing backslash preserves the following span and leaves the caret after the slash");

    copy(picture);
    editor.loadText("x\\");
    editor.paste();
    source(editor, "x\\", "pasting a picture immediately after a literal backslash preserves the manuscript");
    check(notice == PrettyText::imageAfterBackslashMessage(), "picture boundary explains how to complete the edit");
    const QString original = "x\\ " + picture;
    editor.loadText(original);
    editor.selectRange(2, 3, false);
    QApplication::clipboard()->setText("previous clipboard");
    notice.clear();
    editor.cut();
    check(editor.selectionText() == " " && editor.manuscriptText() == original &&
              QApplication::clipboard()->text() == "previous clipboard" && !notice.isEmpty(),
          "cutting the last separator before a picture keeps the selection, clipboard and picture");
    editor.jumpTo(3, false);
    notice.clear();
    key(editor, Qt::Key_Backspace);
    check(editor.manuscriptText() == original && !notice.isEmpty(), "backspace keeps a picture's only separator");
    notice.clear();
    key(editor, Qt::Key_Backslash, "\\");
    check(editor.manuscriptText() == original && !notice.isEmpty(), "typing a backslash directly before a picture preserves both surrounding sides");
    editor.setShowManuscriptMarkup(true);
    editor.setPrettyTextEditing(true);
    editor.jumpTo(3, false);
    key(editor, Qt::Key_Backslash, "\\");
    source(editor, "x\\ \\" + picture, "direct Pretty Text editing accepts a literal circle in place of the picture");
    editor.setShowManuscriptMarkup(false);
    editor.onPasteRefused = {};
}
void rawForwardDelete(ManuscriptEditor& editor)
{
    const QString del(QChar(0x7f));
    editor.setShowManuscriptMarkup(true);
    editor.setPrettyTextEditing(true);
    for (const QString& payload : {del, QString()}) {
        editor.loadText("A◂B\nEnd");
        editor.jumpTo(1, false);
        key(editor, Qt::Key_Delete, payload);
        source(editor, "AB\nEnd", "raw Delete removes the literal delimiter under the caret");
        check(editor.textCursor().position() == 1, "raw forward Delete keeps the caret in place");
        editor.undo();
        source(editor, "A◂B\nEnd", "raw Delete is undoable");
        editor.redo();
        source(editor, "AB\nEnd", "raw Delete is redoable");
        editor.jumpTo(2, false);
        key(editor, Qt::Key_Delete, payload);
        source(editor, "ABEnd", "raw Delete joins paragraphs at a line ending");
        editor.selectRange(1, 4, false);
        key(editor, Qt::Key_Delete, payload);
        source(editor, "Ad", "raw Delete removes a selection");
        editor.jumpTo(2, false);
        key(editor, Qt::Key_Delete, payload);
        source(editor, "Ad", "raw Delete at end of file leaves text intact");
    }
    editor.loadText("xy");
    editor.jumpTo(0, false);
    key(editor, Qt::Key_Delete, del, Qt::KeypadModifier);
    source(editor, "y", "raw keypad Delete removes an ordinary letter");
    ime(editor, del);
    source(editor, del + "y", "raw input methods still accept explicitly committed literal text");
    editor.setShowManuscriptMarkup(false);
}
void deferredSpaces(ManuscriptEditor& editor)
{
    editor.loadText("west\nNext");
    editor.jumpTo(4, false);
    key(editor, Qt::Key_Space, " ");
    key(editor, Qt::Key_Space, " ");
    ime(editor, "quay");
    ime(editor, "  again  here");
    source(editor, "west  quay  again  here\nNext", "multiple edited spaces at paragraph end stay available during typing");
    editor.jumpTo(editor.document()->lastBlock().position(), false);
    source(editor, "west  quay  again  here\nNext", "leaving the paragraph preserves all runs, including multicharacter IME input");
    editor.undo();
    source(editor, "west\nNext", "leaving the paragraph keeps normalization with the typing undo step");

    editor.loadText("westquay");
    editor.jumpTo(4, false);
    ime(editor, "  ");
    source(editor, "west  quay", "writer can make room between words");
    ime(editor, "new");
    source(editor, "west  newquay", "typing inside prose preserves a repeated space");

    editor.loadText("─ Title ─\nraw  words");
    editor.jumpTo(7, false);
    ime(editor, "  end  ");
    key(editor, Qt::Key_Return, "\n");
    source(editor, "─ Title  end   ─\n\nraw  words", "finishing a title preserves its spaces and the neighboring source");
}

void rules(ManuscriptEditor& editor)
{
    const auto rule = PrettyText::rule();
    const auto paragraph = QStringLiteral("Several words wrap on this narrow editor. ").repeated(8).trimmed();
    editor.loadText(paragraph);
    editor.jumpTo(0, false);
    editor.changeRule(true);
    source(editor, rule + "\n" + paragraph, "rule goes before a wrapped paragraph on its first visual line");
    check(editor.onRule() && editor.textCursor().atBlockStart(), "new rule has one caret position");
    editor.changeRule(true);
    source(editor, rule + "\n" + rule + "\n" + paragraph, "consecutive rules remain distinct");
    key(editor, Qt::Key_Left);
    check(editor.textCursor().blockNumber() == 0 && editor.onRule(), "previous rule is a single reachable item");
    key(editor, Qt::Key_Delete);
    source(editor, rule + "\n" + paragraph, "normal Delete removes one complete rule");
    editor.undo();
    source(editor, rule + "\n" + rule + "\n" + paragraph, "removing a rule is one undo step");
    editor.loadText(rule);
    key(editor, Qt::Key_A, "a");
    source(editor, rule + "\na", "writing on a rule starts a new paragraph without damaging the rule");
}

void projectedNavigation()
{
    ManuscriptEditor editor;
    // A paragraph that wraps on screen, with a much longer address
    // stored after each label. Paging must preserve the visible column.
    editor.resize(490, 300);
    editor.show();
    editor.setFocus();
    const auto row = QStringLiteral("Ferry ◂harbor▸ ◃port▹ ◖boat◗ (") + QString(116, u'x') +
                     ".org) steam lighthouse, ferry ticket and shipping. \n";
    const auto manuscript = row.repeated(60);
    editor.loadText(manuscript);
    QApplication::processEvents();
    editor.jumpTo(5);
    QApplication::processEvents();
    const auto x = editor.cursorRect().left();
    key(editor, Qt::Key_PageDown, {}, Qt::ShiftModifier);
    check(editor.textCursor().anchor() == 5 && editor.textCursor().blockNumber() > 0 &&
          qAbs(editor.cursorRect().left() - x) <= editor.fontMetrics().averageCharWidth(),
          "Shift+Page Down keeps the visible column across a hidden link and preserves the anchor");
    key(editor, Qt::Key_PageUp, {}, Qt::ShiftModifier);
    check(editor.textCursor().position() == 5 && !editor.textCursor().hasSelection(),
          "Shift+Page Up returns to the same letter");
    source(editor, manuscript, "page movement preserves all the source text");

    auto* reader = QAccessible::queryAccessibleInterface(&editor)->textInterface();
    for (const auto& text : {QStringLiteral("A ◂البيت▸ Élan."), QStringLiteral("سلام ◂عليكم▸ في تركيا")}) {
        editor.loadText(text);
        QApplication::processEvents();
        const auto visible = PrettyText::analyze(text).words;
        check(reader->text(0, -1) == visible, "accessible text uses logical reading order");
        for (int i = 0; i < visible.size(); ++i) {
            const auto box = reader->characterRect(i);
            check(box.isValid() && reader->offsetAtPoint(box.center()) == i,
                  "the accessible bounds identify the same character across a change in text direction");
        }
    }
}
}
int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    ManuscriptEditor editor;
    TitleSpacing compact;
    compact.enabled.fill(false);
    editor.setTitleSpacing(compact);
    editor.resize(340, 310);
    editor.show();
    editor.setFocus();
    QApplication::processEvents();
    syntaxAndEmphasis(editor);
    titleAppearanceAndRawWrapping(editor);
    unicodeAndClipboard(editor);
    reservedInput(editor);
    inlineClipboardJoins(editor);
    rawInput(editor);
    rawForwardDelete(editor);
    deferredSpaces(editor);
    rules(editor);
    projectedNavigation();
    std::cout << failures << " Pretty Text editing failures\n";
    return failures ? 1 : 0;
}
