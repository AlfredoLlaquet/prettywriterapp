#include "manuscripteditor.h"
#include "editorcolors.h"
#include "documentformats.h"
#include "searchtext.h"
#include "synonymwriting.h"

#include <QAccessible>
#include <QApplication>
#include <QClipboard>
#include <QFile>
#include <QTemporaryDir>
#include <QInputMethodEvent>
#include <QKeyEvent>
#include <QLabel>
#include <QListView>
#include <QTextLayout>
#include <cstdio>

namespace {
void check(bool ok, const char *message)
{
    if (!ok) qFatal("Synonym writing: %s", message);
}

void key(QWidget &widget, int code, const QString &text = {})
{
    QKeyEvent event(QEvent::KeyPress, code, Qt::NoModifier, text);
    QApplication::sendEvent(&widget, &event);
    QApplication::processEvents();
}

void type(ManuscriptEditor &editor, const QString &text)
{
    for (const auto ch : text) key(editor, ch.toUpper().unicode(), QString(ch));
}

void settle()
{
    QApplication::processEvents();
    QApplication::processEvents();
}
}

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    ManuscriptEditor editor;
    SynonymMatcher matcher(editor.document());
    SynonymWriting writing(&editor, &matcher);
    matcher.setGroups({{{"Inspector Goose", "the lunar auditor", "His Feathered Excellency"}},
                       {{"the lunar archive"}}}, {{{"Goose", "geese"}}, {{"Moonrise"}}});
    writing.listsChanged();
    QString status, notice;
    writing.onHint = [&](const QString &text) { status = text; };
    writing.onNotice = [&](const QString &text) { notice = text; };
    editor.resize(900, 400);
    editor.show();
    editor.activateWindow();
    editor.setFocus();
    settle();
    check(!editor.findChild<QLabel *>("synonymCompletionHint"), "the editor draws completions on the writing line");
    const auto preview = [&] { return editor.completionPreview(); };
    editor.loadText("A sentence.");
    type(editor, " Hi");
    check(preview().isEmpty() && status.isEmpty(), "minimum of three typed characters");
    type(editor, "s Fea");
    check(preview() == "thered Excellency", "quiet inline preview of a multiword name");
    const QString accepted="A sentence. His Fea";
    check(editor.manuscriptText()==accepted && editor.model().snapshotParagraphs()==QStringList{accepted},
          "the manuscript and automatic backup snapshot exclude an unaccepted completion");
    check(editor.model().totalWords()==4, "a preview does not add a word to the manuscript count");
    check(WritingSearchText().reset(&editor)==accepted, "Find cannot match an unaccepted name");
    auto *accessible=QAccessible::queryAccessibleInterface(&editor);
    check(accessible && accessible->textInterface() && accessible->textInterface()->text(0,-1)==accepted,
          "assistive readers receive only accepted text");
    QTemporaryDir directory;
    QFile exported(directory.filePath("paragraph.txt"));
    QString error;
    check(DocumentFormats::exportFile(exported.fileName(),DocumentFormats::Format::Text,{},&editor,&error) &&
          exported.open(QIODevice::ReadOnly) && exported.readAll().trimmed()==accepted.toUtf8(),
          "a text export contains only accepted letters");
    editor.copyCrumb();
    check(QApplication::clipboard()->text()==accepted && preview()=="thered Excellency",
          "Copy preserves the preview but excludes the proposed letters");
    check(editor.paperAtCaret() == EditorColors::currentPaper(editor.palette()) &&
          preview() == "thered Excellency",
          "inline completion uses the active row's actual paper");
    editor.setPaperActive(false);
    settle();
    check(editor.paperAtCaret() == editor.palette().base().color() &&
          preview() == "thered Excellency",
          "deactivating the paper leaves the proposed text intact");
    editor.setPaperActive(true);
    writing.complete();
    check(editor.manuscriptText() == "A sentence. His Feathered Excellency", "accept appends just the suffix");
    editor.undo();
    check(editor.manuscriptText() == "A sentence. His Fea", "whole completion is one undo step");
    check(preview().isEmpty() && status.isEmpty(), "undo does not suggest");
    editor.redo();
    check(editor.manuscriptText().endsWith("His Feathered Excellency"), "redo restores full completion");

    editor.loadText("A sentence.");
    type(editor, " the lunar a");
    check(preview().isEmpty() && status.isEmpty(), "ambiguous prefixes stay silent");
    writing.complete();
    auto *list = editor.findChild<QListView *>("synonymChoiceList");
    check(list && list->isVisible() && list->model()->rowCount() == 2, "explicit list holds both choices");
    key(*list, Qt::Key_Escape);
    check(!list->isVisible() && editor.manuscriptText().endsWith("the lunar a"), "cancel leaves text alone");
    writing.complete();
    key(*list, Qt::Key_Down);
    const auto selected = list->currentIndex().data().toString();
    key(*list, Qt::Key_Return);
    check(!list->isVisible() && editor.manuscriptText() == "A sentence. " + selected,
          "arrows and Enter accept the selected name");

    editor.loadText("A sentence.");
    type(editor, " Ins");
    key(editor, Qt::Key_Escape);
    check(preview().isEmpty() && status.isEmpty(), "Escape dismisses a suggestion");
    editor.loadText("A sentence.");
    editor.insertLiteral(" His Fea");
    check(preview().isEmpty() && status.isEmpty(), "pasting a prefix stays quiet");
    editor.loadText("A sentence. It continues.");
    editor.jumpTo(10, false);
    type(editor, " His Fea");
    check(status.isEmpty() && preview() == "thered Excellency",
          "inline completion makes room ahead of the following punctuation");
    key(editor, Qt::Key_Escape);
    check(editor.manuscriptText() == "A sentence His Fea. It continues.", "dismissing a suggestion preserves punctuation");
    type(editor, "t");
    writing.complete();
    check(editor.manuscriptText() == "A sentence His Feathered Excellency. It continues.", "middle-of-line completion");

    editor.loadText("─ ◂His F▸, ─");
    editor.jumpTo(editor.manuscriptText().indexOf(u'▸'), false);
    type(editor, "ea");
    check(preview() == "thered Excellency",
          "a formatted title offers completion before its following comma");
    writing.complete();
    check(editor.manuscriptText() == "─ ◂His Feathered Excellency▸, ─",
          "accepting completion preserves emphasis, title and following punctuation");

    const QString partial = QStringLiteral("◖His◗ (https://example.org/His/Feathered/Excellency) ◃Fea▹");
    editor.loadText(partial);
    auto suggestions = matcher.completions(partial.indexOf(u'▹'), true, false, 3);
    check(suggestions.size() == 1 && suggestions.first().suffix == "thered Excellency" && suggestions.first().start == 1,
          "a name across a hyperlink label and emphasis uses visible words and manuscript positions");
    editor.loadText("◂Ins▸pector Goose / ◖Goose◗ (local/Goose/Inspector Goose)");
    const auto mentions = matcher.mentions(editor.document()->begin());
    check(mentions.size() == 2 && mentions.first().start == 1 && mentions.first().end == editor.manuscriptText().indexOf(" /"),
          "names match across emphasis while hyperlink addresses supply no occurrences");

    editor.loadText("A sentence.thers");
    editor.jumpTo(11, false);
    type(editor, " His Fea");
    check(preview().isEmpty() && editor.textCursor().block().layout()->preeditAreaText().isEmpty(),
          "a following letter prevents completion");
    editor.loadText("A sentence.");
    type(editor, " Ins");
    QInputMethodEvent preedit("p", {});
    QApplication::sendEvent(&editor, &preedit);
    check(preview().isEmpty() && status.isEmpty(), "input method owns its preedit preview");
    QInputMethodEvent commit;
    commit.setCommitString("p");
    QApplication::sendEvent(&editor, &commit);
    check(preview() == "ector Goose", "completed input method text can suggest");

    editor.loadText("A sentence.");
    type(editor, " Ins");
    key(editor, Qt::Key_Left);
    check(preview().isEmpty() && editor.manuscriptText() == "A sentence. Ins",
          "moving the caret dismisses a suggestion without accepting it");
    editor.loadText("A sentence.");
    editor.setShowManuscriptMarkup(true);
    editor.setPrettyTextEditing(true);
    type(editor, " Ins");
    check(preview().isEmpty(), "literal editing excludes name suggestions");
    editor.setShowManuscriptMarkup(false);
    editor.loadText(QStringLiteral(" ━").repeated(50) + "\nA sentence.\n" + QStringLiteral(" ═").repeated(50));
    editor.jumpTo(editor.manuscriptText().indexOf("sentence.") + 9, false);
    type(editor, " Ins");
    check(preview().isEmpty(), "a fixed-width block preserves literal text while typing");

    SynonymWritingSettings options;
    options.charactersCompletion = SynonymCompletion::OnDemand;
    options.recurringCompletion = SynonymCompletion::Off;
    options.charactersUnderlining = SynonymUnderlining::CurrentGroup;
    options.recurringUnderlining = SynonymUnderlining::Off;
    options.underlineColor = QColor("#5478a4");
    writing.applySettings(options);
    editor.loadText("A sentence.");
    type(editor, " Hi");
    check(preview().isEmpty() && status.isEmpty(), "on-demand mode does not show hints");
    writing.complete();
    check(list->isVisible() && list->model()->rowCount() == 1, "on-demand accepts short unique prefixes");
    key(*list, Qt::Key_Return);
    editor.loadText("A sentence.");
    type(editor, " Moo");
    writing.complete();
    check(!list->isVisible() && notice.contains("No matching"), "disabled list is excluded from completion");

    const QString text = "The lunar auditor called.\nInspector Goose saluted a goose.\nHis Feathered Excellency left.";
    editor.loadText(text);
    const int inspector = int(text.indexOf("Inspector"));
    const int last = int(text.indexOf("His"));
    editor.jumpTo(inspector + 2, false);
    settle();
    const auto ranges = editor.extraSelections();
    check(ranges.size() == 3 && ranges[1].cursor.selectedText() == "Inspector Goose" &&
          ranges[1].format.underlineStyle() == QTextCharFormat::SingleUnderline &&
          ranges[1].format.underlineColor() == options.underlineColor, "only the current group's complete names are marked");
    editor.jumpTo(inspector - 3, false);
    settle();
    check(editor.extraSelections().isEmpty(), "marking follows the caret");
    options.charactersUnderlining = SynonymUnderlining::Off;
    options.charactersCompletion = SynonymCompletion::Off;
    writing.applySettings(options);
    editor.jumpTo(last + 3, false);
    QList<int> departures;
    writing.jumpTo = [&](int position) {
        departures.append(editor.textCursor().position());
        editor.jumpTo(position);
    };
    writing.navigate(true);
    check(editor.textCursor().position() == inspector, "previous follows a different name in the same group");
    writing.navigate(true);
    check(editor.textCursor().position() == 0, "previous skips the current occurrence");
    writing.navigate(true);
    check(notice == "No earlier mention." && departures.size() == 2, "edge leaves caret and history alone");
    writing.navigate(false);
    check(editor.textCursor().position() == inspector, "forward visits in manuscript order");
    editor.jumpTo(last + 5, false);
    check(writing.follow(inspector + 1, true, true) && departures.last() == last + 5 &&
          editor.textCursor().position() == 0, "mouse lookup retains the original writing position");
    check(!writing.follow(inspector + 15, true, true) && !writing.follow(inspector + 18, true, true),
          "ordinary text and the space after a name are not pointer targets");

    matcher.setGroups({{{"Inspector Goose", "Pip"}}}, {{{"Moonrise", "Pip"}}});
    writing.listsChanged();
    editor.loadText("Pip watched Moonrise. Inspector Goose waved to Pip.");
    const int lastPip = editor.manuscriptText().lastIndexOf("Pip");
    editor.jumpTo(lastPip, false);
    const int before = int(departures.size());
    writing.navigate(true);
    check(list->isVisible() && list->model()->rowCount() == 2 && before == departures.size(), "shared name offers its groups");
    key(*list, Qt::Key_Escape);
    check(editor.textCursor().position() == lastPip && before == departures.size(), "canceling a group creates no jump");
    writing.navigate(true);
    key(*list, Qt::Key_Return);
    check(editor.textCursor().position() == editor.manuscriptText().indexOf("Inspector Goose"), "chosen group controls the jump");
    writing.navigate(true);
    writing.navigate(false);
    check(!list->isVisible() && editor.textCursor().position() == editor.manuscriptText().indexOf("Inspector Goose"),
          "repeated navigation remembers the group at ambiguous destinations");
    std::puts("Synonym writing tests passed.");
}
