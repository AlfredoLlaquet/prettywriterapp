#include <QFileInfo>
#include "crumbwriterimport.h"
#include "documentformats.h"
#include "bookmarkfile.h"
#include "manuscriptoptions.h"
#include "preferences.h"
#include <QGroupBox>
#include <QSpinBox>
#include <QTabWidget>
#include <QDialog>
#include <QDialogButtonBox>
#include <QPushButton>
#include "documentstore.h"
#include "formatcompanion.h"
#include "genericlist.h"
#include "manuscripteditor.h"
#include "monoblock.h"
#include "mainwindow.h"
#include "titleemphasis.h"
#include <QAction>
#include <QRadioButton>
#include <QMenu>
#include <QToolButton>
#include <QTimer>
#include <QMouseEvent>
#include "manuscripttext.h"
#include "manuscriptpath.h"
#include "prettytext.h"
#include "writingspacing.h"
#include <QApplication>
#include <QClipboard>
#include <QElapsedTimer>
#include <QFile>
#include <QKeyEvent>
#include <QTemporaryDir>
#include <QThread>
#include <iostream>
static int failures = 0;
static void check(bool ok, const char* name)
{
    if (!ok) {
        std::cerr << "FAIL " << name << '\n';
        ++failures;
    }
}
static void same(const QString& actual, const QString& expected, const char* name)
{
    if (actual != expected) {
        std::cerr << "Expected [" << expected.toStdString() << "], got [" << actual.toStdString() << "]\n";
        check(false, name);
    }
}
static void key(ManuscriptEditor& e, int code, const QString& txt = {}, Qt::KeyboardModifiers mods = {})
{
    QKeyEvent press(QEvent::KeyPress, code, mods, txt);
    QApplication::sendEvent(&e, &press);
}
static void type(ManuscriptEditor& e, const QString& txt)
{
    for (auto ch : txt)
        key(e, ch.toUpper().unicode(), QString(ch));
}
static void fixture(ManuscriptEditor& e, const QString& text, int line, int column)
{
    e.setShowManuscriptMarkup(false);
    e.loadText(text);
    const auto block = e.document()->findBlockByNumber(line);
    e.jumpTo(block.position() + column, false);
}
static void waitFor(DocumentStore& store)
{
    QElapsedTimer watch;
    watch.start();
    do {
        QApplication::processEvents();
        QThread::msleep(3);
    } while (store.isSaving() && watch.elapsed() < 10000);
    QApplication::processEvents();
}
static void crumbWriterImport()
{
    const QStringList oldTitles { "━ «Book»", "— ‹Chapter›", "– – Two", "– – – Three",
        "– – – – Four", "– – – – – Five", "━ ", "— ", "– – " };
    const QStringList newTitles { "━ ◂Book▸ ━", "─ ◃Chapter▹ ─", "─ ─ Two", "─ ─ ─ Three",
        "─ ─ ─ ─ Four", "─ ─ ─ ─ ─ Five", "━  ━", "─  ─", "─ ─ " };
    const auto titles = CrumbWriterImport::convert(oldTitles.join(u'\n'), 4);
    same(titles.text, newTitles.join(u'\n'), "v1 keeps all six title levels, title emphasis and empty titles");
    check(titles.warnings.isEmpty(), "ordinary v1 titles need no warnings");

    const QString ordinary = QStringLiteral("—Wait!\n — Indented\n—  Two spaces\n– –\n"
        "– – – – – – Six\n– – \tBroken\na—b–c\n\t1.  Numbered  \n\n\n");
    const auto unchanged = CrumbWriterImport::convert(ordinary, 4);
    same(unchanged.text, ordinary, "dialogue, malformed prefixes, tabs, number labels and blank lines stay exact");
    check(unchanged.lines.size() == ordinary.count(u'\n') + 1, "one bookmark mapping per source line, including terminal lines");
    for (int i = 0; i < unchanged.lines.size(); ++i)
        check(unchanged.lines[i] == i + 1, "unchanged paragraph bookmark maps to the same line");

    const QString divider(25, u'⸺'), oldDivider(40, u'⸺');
    const QString rules = divider + u'\n' + oldDivider + u'\n' + divider + u'⸺' + u'\n' + divider + u' ';
    same(CrumbWriterImport::convert(rules, 4).text,
         PrettyText::rule() + u'\n' + PrettyText::rule() + u'\n' + divider + u'⸺' + u'\n' + divider + u' ',
         "v1 whole-line dividers convert to fine rules, preserving near matches");
    same(CrumbWriterImport::convert(QStringLiteral("Book // Crumb 1: «Red»: ‹Blue›.\n— Body\n") + divider, 4).text,
         QStringLiteral("Book // Crumb 1: ◂Red▸: ◃Blue▹.\n— Body\n") + divider,
         "crumb collections retain header, number and body text, with only explicit emphasis converted");
    same(CrumbWriterImport::convert("https://host.example/a//b\n— Heading", 4).text,
         "https://host.example/a//b\n─ Heading ─", "slashes inside a URL do not select Crumb mode");

    same(CrumbWriterImport::inlineText(u"«‹first›» ‹«second»› «third ‹part› last»"),
         "◂◃first▹▸ ◂◃second▹▸ ◂third ◃part▹ last▸", "both nesting orders and partial nested emphasis");
    same(CrumbWriterImport::inlineText(u"«bad ‹crossed» end› ‹› «» «unclosed and ‹good›"),
         "«bad ‹crossed» end› ‹› «» «unclosed and ◃good▹", "crossed, empty and unmatched pairs remain visible");
    QVector<int> visibleSource;
    same(CrumbWriterImport::inlineText(u"«A‹BC›D»", &visibleSource), "◂A◃BC▹D▸", "explicit style in a cell paragraph");
    check(visibleSource == QVector<int>({1, 3, 4, 6}), "visible cell letters point to their source positions");
    const QString symbols = QStringLiteral(R"(A─━═◃▹\◂▸ ◖word◗ (url) ● picture.png ○)");
    const auto escaped = CrumbWriterImport::inlineText(symbols);
    same(escaped, PrettyText::escapeLiteral(symbols), "all v2-only signs are written as literal characters");
    const auto projected = PrettyText::analyze(escaped);
    same(projected.words, symbols, "existing backslashes and written signs survive v2 re-opening");
    check(projected.references.isEmpty() && projected.spans.isEmpty(), "literal marks cannot create links, pictures or formatting");
    const QString note = QStringLiteral("‹{«visible quotes» ‹italics marks› ◂●}›");
    const auto footnote = CrumbWriterImport::convert(QStringLiteral("«outside ") + note + QStringLiteral(" end»"), 4);
    const auto parsed = PrettyText::analyze(footnote.text);
    same(parsed.words, QStringLiteral("outside ") + note + QStringLiteral(" end"), "literal v1 footnote remains visible in formatted prose");
    check(footnote.warnings.isEmpty() && parsed.footnotes.size() == 1
          && parsed.styles == QVector<quint8>(parsed.words.size(), PrettyText::Bold),
          "enclosing emphasis also applies to the intact v1 footnote");
    const auto braces = CrumbWriterImport::convert("One\n{{partly «bold» note}}", 4);
    same(braces.text, "One\n{{partly bold note}}", "newly protected double-brace wording cannot acquire visible triangle characters");
    check(braces.warnings.size() == 1 && braces.warnings.first().contains("2"),
          "unrepresentable emphasis in a double-brace footnote identifies the source line");

    const QString longProse = QStringLiteral("— Chapter\nBody «bold»\n").repeated(200);
    const auto stoppedProse = CrumbWriterImport::convert(longProse, 4, [](int line, int) { return line < 64; });
    check(!stoppedProse, "canceling a manuscript between paragraphs publishes no partial conversion");
    const QString manyRows = QStringLiteral("┌───┐\n│ x │\n")
        + QStringLiteral("├───┤\n│ x │\n").repeated(160) + QStringLiteral("└───┘");
    bool insideTable = false;
    const auto stoppedTable = CrumbWriterImport::convert(manyRows, 4, [&](int line, int total) {
        insideTable = line > 0 && line < total - 1;
        return !insideTable;
    });
    check(insideTable && !stoppedTable, "canceling inside a single large table discards its partial result");
}

static void manuscriptViewsAndDividers(const QString& settings)
{
    Preferences prefs(settings);
    MainWindow window(prefs);
    window.show();
    auto* editor = window.editor();
    editor->loadText("");
    auto action = [&](const QString& name) -> QAction* {
        for (auto* menu : window.findChildren<QMenu*>())
            for (auto* candidate : menu->actions())
                if (candidate->text().section(u'\t', 0, 0).remove(u'&') == name) return candidate;
        return nullptr;
    };
    auto* direct = window.findChild<QAction*>("editPrettyText");
    auto* pretty = window.findChild<QAction*>("prettyTextView");
    auto* writing = window.findChild<QAction*>("writingView");
    auto* divider = window.findChild<QToolButton*>("dividerButton");
    auto* insert = action("Insert Divider…");
    auto* change = action("Change Divider Style…");
    check(direct && pretty && writing && divider && insert && change, "both views and all divider controls exist");
    if (!direct || !pretty || !writing || !divider || !insert || !change) return;
    auto choose = [](const QString& initial, const QString& desired) {
        QTimer::singleShot(0, qApp, [=] {
            auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
            check(dialog && dialog->objectName() == "dividerStyleDialog", "normal command opens the divider chooser");
            if (!dialog) return;
            for (auto* button : dialog->findChildren<QRadioButton*>()) {
                if (button->accessibleName() == initial) check(button->isChecked(), "divider chooser preselection");
            }
            for (auto* button : dialog->findChildren<QRadioButton*>())
                if (button->accessibleName() == desired) button->setChecked(true);
            dialog->accept();
        });
    };
    check(!change->isEnabled(), "Change Divider Style requires a divider under the caret");
    choose("Fine line", "Double line");
    divider->click();
    same(editor->manuscriptText(), PrettyText::rule(PrettyText::DividerStyle::Double), "toolbar creates a double divider");
    check(change->isEnabled(), "the inserted divider enables style changes");
    choose("Double line", "Thick line");
    change->trigger();
    same(editor->manuscriptText(), PrettyText::rule(PrettyText::DividerStyle::Thick), "changing style replaces the existing divider");
    choose("Thick line", "Fine line");
    const auto point = editor->cursorRect().center();
    QMouseEvent twice(QEvent::MouseButtonDblClick, point, editor->viewport()->mapToGlobal(point),
        Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(editor->viewport(), &twice);
    same(editor->manuscriptText(), PrettyText::rule(), "double-click changes style in place");
    choose("Fine line", "Double line");
    insert->trigger();
    const auto both = PrettyText::rule() + u'\n' + PrettyText::rule(PrettyText::DividerStyle::Double);
    same(editor->manuscriptText(), both, "last-used style carries to the next insertion");
    pretty->trigger();
    check(editor->isReadOnly() && direct->isVisible() && !change->isEnabled(), "inspection mode opens locked");
    editor->selectAll();
    editor->copy();
    same(QApplication::clipboard()->text(), both, "Pretty Text copies the exact manuscript");
    direct->trigger();
    check(!editor->isReadOnly() && direct->text().startsWith("Done Editing"), "explicit edit button unlocks raw typing");
    editor->insertLiteral("─ Raw title ─");
    direct->trigger();
    key(*editor, Qt::Key_X, "X");
    same(editor->manuscriptText(), "─ Raw title ─", "Done Editing locks the manuscript");
    writing->trigger();
    check(!editor->isReadOnly() && !editor->showManuscriptMarkup() && !direct->isVisible(), "Writing View opens editable");
    editor->selectAll();
    same(editor->selectionText(), "Raw title", "directly edited source projects into Writing View");
    pretty->trigger();
    check(editor->isReadOnly(), "each Pretty Text visit starts locked");
    writing->trigger();
    fixture(*editor, Monoblock::opening() + u'\n' + PrettyText::rule() + u'\n' + Monoblock::closing(), 1, 0);
    check(!editor->onRule() && !change->isEnabled() && !insert->isEnabled() && !divider->isEnabled(),
          "100 literal strokes inside a monospaced block leave divider commands unavailable");
}

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    QTemporaryDir tmp;
    qputenv("XDG_STATE_HOME", tmp.path().toUtf8());
    crumbWriterImport();
    for (int level : { -1, 1, 2, 3, 4, 5 }) {
        check(PrettyText::heading(PrettyText::title(level, "A.")) == level, "six levels");
        const auto emptyTitle = PrettyText::analyze(PrettyText::title(level, {}));
        check(emptyTitle.headingStyle == level && emptyTitle.words.isEmpty(), "empty prefix denotes each title level");
    }
    for (const auto& bad : QStringList { "─ word", "─ ─ ─ ─ ─ ─ word", " ─ Title ─", "━", "— Title", "━ missing end", "─ x ━" })
        check(!PrettyText::heading(bad), "invalid or unmatched title boundaries");
    for (const auto& good : QStringList { "◂◃two▹▸", "◃◂two▸▹" }) {
        auto p = PrettyText::analyze(good);
        same(p.words, "two", "nested source");
        check(p.styles == QVector<quint8>(3, 3), "nested emphasis");
    }
    same(PrettyText::analyze(u"◂a ◃b▸ c▹ and {{note}} plus ◃d▹").words, "◂a ◃b▸ c▹ and {{note}} plus d",
        "malformed and footnote");
    check(PrettyText::isRule(PrettyText::rule()) && !PrettyText::isRule(PrettyText::rule() + u'⸺'), "rule width");
    ManuscriptEditor e;
    auto spacing = e.writingSpacing();
    spacing.autoBlank = false;
    spacing.autoListBlank = false;
    e.setWritingSpacing(spacing);
    for (const auto style : {PrettyText::DividerStyle::Fine, PrettyText::DividerStyle::Thick, PrettyText::DividerStyle::Double}) {
        const auto line = PrettyText::rule(style);
        check(line.size() == 100 && PrettyText::dividerStyle(line) == style && !PrettyText::isRule(line.left(99))
            && !PrettyText::isRule(line + line.front()) && !PrettyText::isRule(" " + line), "100 identical strokes form a divider");
    }
    const auto old = PrettyText::oldDivider();
    const QString oldDividers = old + "\nMixed " + old + "\n" + old + "\n" + old + u'⸺';
    const auto upgraded = PrettyText::upgradeDividers(oldDividers);
    check(upgraded == PrettyText::rule() + "\nMixed " + old + "\n" + PrettyText::rule() + "\n" + old + u'⸺',
          "plain-text import converts only complete 40-character divider lines");
    e.loadText(oldDividers);
    e.setShowManuscriptMarkup(true);
    e.setShowManuscriptMarkup(false);
    same(e.manuscriptText(), oldDividers, "native manuscripts preserve every ordinary horizontal dash");
    e.resize(420, 240);
    e.show();
    e.setFocus();
    QApplication::processEvents();
    fixture(e, "P\nTitle\nEnd", 1, 3);
    e.applyHeading(-1);
    same(e.manuscriptText(), "P\n\n━ Title ━\n\nEnd", "title spacing");
    e.applyHeading(5);
    same(e.manuscriptText(), "P\n\n─ ─ ─ ─ ─ Title\n\nEnd", "change existing title");
    e.undo();
    e.undo();
    same(e.manuscriptText(), "P\nTitle\nEnd", "title undo");
    fixture(e, "before\n\nafter", 1, 0);
    e.applyHeading(2);
    same(e.manuscriptText(), "before\n\n─ ─ \n\nafter", "empty title and both real spacers exist immediately");
    check(e.textCursor().blockNumber() == 2 && e.textCursor().positionInBlock() == 4,
        "empty title caret starts beyond its hidden prefix");
    type(e, "Valley");
    same(e.manuscriptText(), "before\n\n─ ─ Valley\n\nafter", "type in the styled line");
    e.undo();
    same(e.manuscriptText(), "before\n\n─ ─ \n\nafter", "undoing wording keeps the empty title");
    e.undo();
    same(e.manuscriptText(), "before\n\nafter", "style and both inserted paragraphs undo together");
    e.redo();
    same(e.manuscriptText(), "before\n\n─ ─ \n\nafter", "redo restores the empty title and spacers");
    for (int mask = 0; mask < 4; ++mask) {
        TitleSpacing spacing;
        const bool before = mask & 1, after = mask & 2;
        spacing.enabled[TitleSpacing::BlankBefore] = before;
        spacing.enabled[TitleSpacing::BlankAfter] = after;
        e.setTitleSpacing(spacing);
        fixture(e, "\n\n", 1, 0);
        e.applyHeading(1);
        const auto prefixBlank = QStringLiteral("\n");
        const auto suffixBlank = QStringLiteral("\n");
        same(e.manuscriptText(), prefixBlank + "─  ─" + suffixBlank, "fresh enabled spacers beside existing blanks");
        e.undo();
        check(e.textCursor().blockNumber() == 1 && e.textCursor().positionInBlock() == 0,
            "undo returns the caret to the original paragraph");
        e.redo();
        check(e.textCursor().blockNumber() == 1 && e.textCursor().positionInBlock() == 2,
            "redo puts the caret after the restored title prefix with every spacing choice");
        type(e, "Z");
        same(e.manuscriptText(), prefixBlank + "─ Z ─" + suffixBlank, "typing after redo edits the restored title");
        e.undo();
        e.applyHeading(-1);
        e.applyHeading(-1);
        same(e.manuscriptText(), prefixBlank + "━  ━" + suffixBlank, "repeated or different title leaves spacers intact");
        e.applyHeading(0);
        same(e.manuscriptText(), prefixBlank + suffixBlank, "regular style retains every real neighboring line");
        e.applyHeading(5);
        same(e.manuscriptText(), prefixBlank + "─ ─ ─ ─ ─ " + suffixBlank, "blank lines are reused on each enabled side");

        fixture(e, "━ Title ━\nPopulated", 0, 7);
        key(e, Qt::Key_Return, "\n");
        const auto expected = after ? QStringLiteral("━ Title ━\n\n\nPopulated") : QStringLiteral("━ Title ━\n\nPopulated");
        same(e.manuscriptText(), expected, "Enter navigates onto the real lower spacing line only when enabled");
        check(e.textCursor().blockNumber() == (after ? 2 : 1) && e.textCursor().positionInBlock() == 0,
            "Enter lands at the start of the intended paragraph");
        type(e, "X");
        same(e.manuscriptText(), after ? QStringLiteral("━ Title ━\n\nX\nPopulated") : QStringLiteral("━ Title ━\nX\nPopulated"),
            "typing after Enter edits the intended physical paragraph");
    }
    e.setTitleSpacing({});
    for (const auto& following : QStringList { "─ Next ─", PrettyText::rule() }) {
        fixture(e, "━  ━\n" + following, 0, 2);
        key(e, Qt::Key_Return, "\n");
        same(e.manuscriptText(), "━  ━\n\n" + following, "Enter on an empty title adds one break before the following structure");
        check(e.textCursor().blockNumber() == 1 && e.textCursor().atBlockStart(), "new prose receives the caret");
    }
    fixture(e, "━ X ━", 0, 3);
    key(e, Qt::Key_Backspace);
    same(e.manuscriptText(), "━  ━", "erasing the last letter keeps the title");
    key(e, Qt::Key_Space, " ");
    type(e, "Again");
    same(e.manuscriptText(), "━  Again ━", "typing into an emptied heading preserves its prefix");
    fixture(e, "─ ◂Last▸ ─\nNeighbor", 0, 7);
    key(e, Qt::Key_Return, "\n");
    same(e.manuscriptText(), "─ ◂Last▸ ─\n\n\nNeighbor", "Enter after the last visible letter skips the hidden closing guillemet");
    check(e.textCursor().blockNumber() == 2, "Enter from emphasized title reaches its lower paragraph");
    fixture(e, "─ ─ \nText\n━  ━", 0, 4);
    e.selectAll();
    e.copy();
    fixture(e, "", 0, 0);
    e.paste();
    same(e.manuscriptText(), "─ ─ \nText\n━  ━", "writing-view paste retains all three paragraph styles");
    fixture(e, "Last", 0, 4);
    key(e, Qt::Key_Down);
    key(e, Qt::Key_Down);
    e.applyHeading(3);
    same(e.manuscriptText(), "Last\n\n─ ─ ─ \n", "styling a virtual writing row materializes the intended paragraph");
    e.undo();
    same(e.manuscriptText(), "Last", "virtual rows, empty title and spacing undo as one action");
    check(e.virtualRows() == 2, "undo returns to the virtual writing row where the style was selected");
    e.redo();
    e.setShowManuscriptMarkup(true);
    e.setPrettyTextEditing(true);
    e.undo();
    check(e.manuscriptText() == "Last" && e.virtualRows() == 0,
        "undoing that formatting action from raw view stays in the physical document");
    fixture(e, "Nora Vale", 0, 0);
    e.selectRange(0, 4, false);
    e.toggleEmphasis(1);
    same(e.manuscriptText(), "◂Nora▸ Vale", "bold selection");
    same(e.selectionText(), "Nora", "visible selection");
    e.toggleEmphasis(2);
    check(PrettyText::analyze(e.manuscriptText()).styles[0] == 3, "add nested italic");
    e.undo();
    e.undo();
    same(e.manuscriptText(), "Nora Vale", "undo emphasis");
    fixture(e, "gate", 0, 4);
    e.toggleEmphasis(1);
    type(e, "keeper");
    same(e.manuscriptText(), "gate◂keeper▸", "typed emphasis");
    fixture(e, "", 0, 0);
    e.changeRule(true);
    e.changeRule(true);
    same(e.manuscriptText(), PrettyText::rule() + u'\n' + PrettyText::rule(), "consecutive rules");
    e.changeRule(false);
    same(e.manuscriptText(), PrettyText::rule(), "remove one rule");
    fixture(e, "1. Apples\n2. Bees\n3. Clocks\n1. Other", 0, 9);
    key(e, Qt::Key_Return, "\n");
    type(e, "Add");
    same(
        e.manuscriptText(), "1. Apples\n2. Add\n3. Bees\n4. Clocks\n1. Other", "body middle insertion and restart");
    fixture(e, "1. One\n2. Two\n3. Three\n4. Four", 1, 0);
    e.selectRange(7, 14, false);
    key(e, Qt::Key_Delete);
    same(e.manuscriptText(), "1. One\n2. Three\n3. Four", "body deletion");
    fixture(e, "1. One\n2. Two", 0, 0);
    key(e, Qt::Key_Return, "\n");
    type(e, "Extra");
    same(e.manuscriptText(), "1. Extra\n1. One\n2. Two", "insert before first");
    fixture(e, "─ ─ 2. Clocks\nSprings\nBells", 1, 3);
    e.applyHeading(3);
    check(e.manuscriptText().contains("─ ─ ─ 2.1. Springs"), "child number");
    e.jumpTo(e.document()->lastBlock().position() + 2, false);
    e.applyHeading(2);
    check(e.manuscriptText().contains("─ ─ 3. Bells"), "next parent");
    fixture(e, "north—south", 0, 11);
    key(e, Qt::Key_Backspace, {}, Qt::ControlModifier);
    same(e.manuscriptText(), "north—", "delete word by dash");
    key(e, Qt::Key_Backspace, {}, Qt::ControlModifier);
    same(e.manuscriptText(), "north", "delete adjacent dash");
    fixture(e, "", 0, 0);
    e.setShowManuscriptMarkup(true);
    e.setPrettyTextEditing(true);
    e.insertLiteral("a\t  --...  \n─ Title ─\n1. End  \n\n");
    auto raw = e.manuscriptText();
    e.setShowManuscriptMarkup(false);
    e.setShowManuscriptMarkup(true);
    same(e.manuscriptText(), raw, "raw view roundtrip");
    const auto name = tmp.filePath("Harbor.txt");
    DocumentStore store;
    store.setSnapshotProvider([&] { return e.manuscriptText(); });
    store.captureFormat = [] { return DocumentStore::FormatState { {}, false }; };
    store.markEdited();
    store.saveAs(name, false);
    waitFor(store);
    QFile file(name);
    check(file.open(QIODevice::ReadOnly), "native save");
    same(QString::fromUtf8(file.readAll()), raw, "raw bytes and final blanks");
    check(!QFileInfo::exists(name + ".fmt"), "a first save writes no per-file spacing");
    QVector<int> map;
    same(FormatCompanion::convert("Main\n=\n\nChapter\n-\n«quiet»", false, &map), "━ Main ━\n\n─ ─ Chapter\n◃quiet▹",
        "legacy native");
    check(map == QVector<int>({ 1, 1, 2, 3, 3, 4 }), "legacy bookmarks");
    QVector<FormatCompanion::Position> coordinates;
    const QString older = QStringLiteral("A◂B◗C\n=\nBody");
    const auto converted = FormatCompanion::convert(older, false, &map, &coordinates);
    same(converted, QStringLiteral("━ A\\◂B\\◗C ━\nBody"), "legacy literal symbols in a title");
    for (QChar letter : QStringLiteral("A◂B◗C"))
        check(FormatCompanion::convertPosition(coordinates, older.indexOf(letter)) == converted.indexOf(letter),
              "legacy caret tracks each escaped symbol in the new title");
    same(DocumentFormats::importText("Ferry\n-----\nThe boat\nwas late.\n\nHome.", true),
        "─ Ferry ─\nThe boat was late.\n\nHome.", "fixed columns and underlined heading");
    e.setShowManuscriptMarkup(false);
    e.loadText("━ A ━\n◂bold▸ ◃italic▹\n" + PrettyText::rule());
    auto doc = DocumentFormats::formattedDocument(&e);
    check(doc->toHtml().contains("<hr") && doc->toPlainText().contains("bold italic"), "formatted export");
    check(QFileInfo::exists(":/help/Pretty-Text-Format.txt"), "offline reference");
    const QString manuscript = "━ Book ━\n─ Part ─\n─ ─ ─ ─ ─ Detail\nA ◂◃strong line▹▸ and ◃word▹.\n"
        + PrettyText::rule(PrettyText::DividerStyle::Thick) + "\n" + PrettyText::rule(PrettyText::DividerStyle::Double);
    e.loadText(manuscript);
    for (const auto kind :
        { DocumentFormats::Format::Docx, DocumentFormats::Format::Odt, DocumentFormats::Format::Html }) {
        const auto target = tmp.filePath("export" + QString::number(int(kind)));
        QString failure;
        check(DocumentFormats::exportFile(target, kind, {}, &e, &failure), "rich export");
        same(DocumentFormats::importFile(target, kind, {}, &failure), manuscript,
            "rich round trip of title, emphasis, rules");
    }
    auto put = [](const QString& path, const QByteArray& bytes) {
        QFile f(path);
        return f.open(QIODevice::WriteOnly) && f.write(bytes) == bytes.size();
    };
    auto read = [](const QString& path) {
        QFile f(path);
        return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
    };
    QString error;
    const QString legacy = tmp.filePath("Legacy.txt");
    QByteArray oldMarks = R"({"version":1,"bookmarks":[{"category":"Scenes","name":"arrival","line":2}]})";
    check(put(legacy, "Harbor\n=\nWords") && put(ManuscriptPath::companion(legacy, ".bookmarks"), oldMarks), "prepare legacy pair");
    const QVector<int> legacyLines{1,1,2};
    e.loadText("━ Harbor ━\nWords");
    BookmarkFile bookmarks(e.document());
    check(bookmarks.openManuscript(legacy, &error, &legacyLines) && !bookmarks.entries().isEmpty() && bookmarks.entries().first().line == 1
            && read(ManuscriptPath::companion(legacy, ".bookmarks")) == oldMarks,
        "opening displays the remapped bookmark without writing it");
    bookmarks.captureForSave();
    QVector<FormatCompanion::Sidecar> captured;
    bookmarks.appendSnapshot(captured);
    check(FormatCompanion::stage(
              legacy, e.manuscriptText().toUtf8(),
              captured, false, &error),
        "prepare recovery transaction");
    check(put(legacy, e.manuscriptText().toUtf8()) && FormatCompanion::recover(legacy, &error),
        "recover interrupted conversion");
    check(!captured.isEmpty() && read(ManuscriptPath::companion(legacy, ".bookmarks")) == captured.first().value
            && !QFileInfo::exists(legacy + ".companions-pending"),
        "complete single-format set after interruption");
    check(FormatCompanion::recover(legacy, &error), "recovery is idempotent");
    DocumentStore settingsStore;
    Preferences pref(tmp.filePath("prefs.ini"));
    check(
        pref.saveDelay() == 300 && pref.enabled("live-save") && !pref.enabled("copy-deleted"), "writing defaults");
    for (int seconds : { 3600, 7200, 2147483647 }) {
        pref.settings().setValue("editor/save-delay", seconds);
        check(pref.saveDelay() == seconds, "long save intervals persist");
        settingsStore.configureLiveSave(true, seconds);
    }
    fixture(e, "1. One\n2. Two\n3. Three", 0, 6);
    key(e, Qt::Key_Delete);
    same(e.manuscriptText(), "1. One Two\n2. Three", "join two body items and recalculate the following item");
    e.undo();
    same(e.manuscriptText(), "1. One\n2. Two\n3. Three", "joined list undoes in one operation");
    fixture(e, "1. One\n2. Two\n3. Three", 2, 8);
    key(e,Qt::Key_Return); type(e,"1. New list"); key(e,Qt::Key_Return); type(e,"Continue");
    same(e.manuscriptText(),"1. One\n2. Two\n3. Three\n1. New list\n2. Continue","typed restart establishes an independent sequence");
    TitleSpacing compact;
    compact.enabled.fill(false);
    e.setTitleSpacing(compact);
    fixture(e,"─ ─ 1. Doors\nInserted\n─ ─ 2. Clocks\n─ ─ ─ 2.1. Springs\n─ ─ ─ 9.4. Independent",1,3);
    e.applyHeading(2);
    same(e.manuscriptText(),"─ ─ 1. Doors\n─ ─ 2. Inserted\n─ ─ 3. Clocks\n─ ─ ─ 3.1. Springs\n─ ─ ─ 9.4. Independent","parent insertion recalculates inherited child labels");
    e.setSmartLists(false,false);
    fixture(e,"1. One\n2. Two",0,6);key(e,Qt::Key_Return);type(e,"Ordinary");
    same(e.manuscriptText(),"1. One\nOrdinary\n2. Two","automation off preserves neighbors");
    e.setSmartLists(true,false);
    fixture(e,"─ ─ 2. Doors\nSprings",1,3);e.applyHeading(3);
    same(e.manuscriptText(),"─ ─ 2. Doors\n─ ─ ─ Springs","style without automatic heading numbers");
    QFile reference(":/help/Pretty-Text-Format.txt");
    check(reference.open(QIODevice::ReadOnly) && reference.readAll() == read("docs/Pretty-Text-Format.txt"),
        "reference bytes match repository");
    manuscriptViewsAndDividers(tmp.filePath("view-settings.ini"));
    std::cout << failures << " failures\n";
    return failures ? 1 : 0;
}
