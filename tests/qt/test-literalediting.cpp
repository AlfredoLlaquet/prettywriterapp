#include "manuscripteditor.h"
#include "manuscripttext.h"
#include "monoblock.h"
#include "documentformats.h"
#include "prettytable.h"
#include "prettytext.h"
#include "writingspacing.h"

#include <QApplication>
#include <QClipboard>
#include <QFile>
#include <QKeyEvent>
#include <QMimeData>
#include <QScrollBar>
#include <QTemporaryDir>
#include <QTextBlock>
#include <QTextLayout>
#include <QTextStream>
#include <cstdlib>

namespace {
const QString plain = QStringLiteral(" ━").repeated(50);
const QString cpp = QStringLiteral(" ━[C++] ") + QStringLiteral(" ━").repeated(46);
const QString javascript = QStringLiteral(" ━[JavaScript]") + QStringLiteral(" ━").repeated(43);
const QString closing = QStringLiteral(" ═").repeated(50);
QString trial;

void check(bool ok, const char *reason, int line)
{
    if (!ok) {
        QTextStream(stderr) << trial << " at line " << line << " failed: " << reason << '\n';
        std::exit(1);
    }
}
#define CHECK(condition) check(bool(condition), #condition, __LINE__)
void same(const QString &actual, const QString &expected)
{
    if (actual != expected) {
        QTextStream(stderr) << trial << "\nExpected [" << expected << "]\nObserved [" << actual << "]\n";
        std::exit(1);
    }
}
void key(ManuscriptEditor &editor, int code, const QString &value = {})
{
    QKeyEvent down(QEvent::KeyPress,code,Qt::NoModifier,value);
    QApplication::sendEvent(&editor,&down);
    QKeyEvent up(QEvent::KeyRelease,code,Qt::NoModifier,value);
    QApplication::sendEvent(&editor,&up);
    QApplication::processEvents();
}
void go(ManuscriptEditor &editor, int line, int offset = 0)
{
    const auto block = editor.document()->findBlockByNumber(line);
    CHECK(block.isValid());
    editor.jumpTo(block.position()+offset,false);
}
void opens()
{
    const QString longName(95,u'L');
    const QString unknown = QStringLiteral("Harbor Notes");
    const QString supplementary = QStringLiteral("A😀B");
    const QList<QPair<QString,QString>> examples{
        {{},plain},{"C++",cpp},{"JavaScript",javascript},
        {unknown,QStringLiteral(" ━[Harbor Notes]")+QStringLiteral(" ━").repeated(42)},
        {longName,QStringLiteral(" ━[")+longName+QStringLiteral("]━")},
        {supplementary,QStringLiteral(" ━[A😀B] ")+QStringLiteral(" ━").repeated(46)}};
    ManuscriptEditor editor;
    for (const auto &[language, expected] : examples) {
        trial = "Opening for " + language;
        CHECK(expected.toUcs4().size()==100);
        CHECK(expected[0]==u' ' && expected[1]==u'━' && expected.back()==u'━');
        same(Monoblock::opening(language),expected);
        CHECK(Monoblock::openingLanguage(expected)==std::optional<QString>(language));
        editor.loadText("Intro\nRecorded on the quay.\nAfter");
        go(editor,1,4);
        editor.createMonospacedBlock(language);
        const QString source="Intro\n"+expected+"\nRecorded on the quay.\n"+closing+"\nAfter";
        same(editor.manuscriptText(),source);
        editor.changeMonospacedLanguage(language=="C++" ? "JavaScript" : "C++");
        same(editor.manuscriptText(),"Intro\n"+(language=="C++" ? javascript : cpp)+"\nRecorded on the quay.\n"+closing+"\nAfter");
        editor.undo();
        same(editor.manuscriptText(),source);
        editor.loadText(source);
        go(editor,2,2);
        CHECK(Monoblock::at(editor.textCursor().block())->language==language);
    }
    trial="Malformed opening lines, with and without a count";
    QString misplaced=cpp;
    std::swap(misplaced[7],misplaced[9]);
    QStringList rejected{QStringLiteral("━[C++]")+QStringLiteral(" ━").repeated(47),cpp.chopped(2),
                         cpp+u' ',misplaced,QStringLiteral("\t")+cpp.mid(1),cpp.mid(1)+u'━',
                         QStringLiteral(" ━[Text]")+QStringLiteral(" ━").repeated(46)};
    for (const auto &bad : rejected) {
        CHECK(!Monoblock::openingLanguage(bad));
        for (const QString &prefix : {QString(),QStringLiteral("@block-lines=1\n")}) {
            const auto source=prefix+bad+"\nVisible\n"+closing;
            CHECK(Monoblock::sourceRanges(source.split('\n')).isEmpty());
            editor.loadText(source);
            for (auto b=editor.document()->begin(); b.isValid(); b=b.next()) {
                CHECK(b.isVisible());
                CHECK(!Monoblock::at(b));
            }
        }
    }
    CHECK(Monoblock::opening(QString(96,u'L')).isEmpty());
}
void ranges()
{
    // Expected indices below name physical openings and closings.
    struct Pair {int first,last;QString label;};
    auto verify=[](const QStringList &lines,const QList<Pair> &expected,const QList<int> &hidden) {
        const QString source=lines.join('\n');
        const auto found=Monoblock::sourceRanges(lines);
        CHECK(found.size()==expected.size());
        ManuscriptEditor editor;
        editor.loadText(source);
        QApplication::processEvents();
        same(editor.manuscriptText(),source);
        for (int i=0;i<expected.size();++i) {
            CHECK(found[i].first==expected[i].first && found[i].last==expected[i].last);
            same(found[i].language,expected[i].label);
            if (expected[i].last>expected[i].first+1) {
                go(editor,expected[i].first+1);
                editor.copyMonospacedBlock();
                same(QApplication::clipboard()->text(),lines.mid(expected[i].first+1,
                     expected[i].last-expected[i].first-1).join('\n'));
            }
        }
        for (int i=0;i<lines.size();++i) {
            auto block=editor.document()->findBlockByNumber(i);
            CHECK(block.isVisible()!=hidden.contains(i));
            for (const auto &pair:expected) if(i>pair.first && i<pair.last) {
                const auto owner=Monoblock::at(block);
                CHECK(owner && owner->open.blockNumber()==pair.first && owner->close.blockNumber()==pair.last);
            }
        }
        editor.setShowManuscriptMarkup(true);
        for(auto block=editor.document()->begin();block.isValid();block=block.next()) CHECK(block.isVisible());
    };
    trial="Most recent ordinary opening";
    verify({plain,cpp,"first",closing,"after"},{{1,3,"C++"}},{1,3});
    trial="Count owns its literal unmatched opening";
    verify({"@block-lines=2",plain,cpp,"first",closing,"after"},{{1,4,{}}},{0,1,4});
    trial="Count owns its literal closing, counted-looking text and blank";
    verify({"@block-lines=4",javascript,closing,"@block-lines=0","","◂one▸",closing,cpp,"two",closing},
           {{1,6,"JavaScript"},{7,9,"C++"}},{0,1,6,7,9});
    trial="A valid inner count is literal within the matched outer pair";
    verify({plain,"@block-lines=1",cpp,closing,closing,"after",closing},{{0,6,{}}},{0,6});
    trial="Zero body lines and one empty body line are distinct";
    verify({"@block-lines=0",plain,closing,"@block-lines=1",cpp,"",closing},
           {{1,2,{}},{4,6,"C++"}},{0,1,2,3,4,6});
    for(const auto &bad : QStringList{"@block-lines=-1","@block-lines=+1","@block-lines=1 ",
                                      "@block-lines=١","@block-lines=18446744073709551616","@block-lines=2"}) {
        trial="Invalid count stays visible: "+bad;
        verify({bad,cpp,"code",closing},{{1,3,"C++"}},{1,3});
    }
    trial="A complete nested example and an adjacent independent block";
    verify({javascript,plain,"x",closing,closing,cpp,"y",closing},{{0,4,"JavaScript"},{5,7,"C++"}},{0,4,5,7});
}
void pasteBodies()
{
    ManuscriptEditor editor;
    const QString body=QStringLiteral("◂one▸ \\◂one\\▸  \t");
    const auto original=QStringLiteral("Land\n")+javascript+"\n"+body+"\n"+closing+"\nSea";
    for(const auto &addition:QStringList{cpp,cpp.chopped(4),closing,cpp+"\nint count = 12;\n"+closing,
                                        "@block-lines=1"," \t \n\n","◂two▸ \\◂three\\▸"}) {
        trial="Literal paste and reopening: "+addition.left(20);
        editor.loadText(original);
        go(editor,2,body.size());
        QApplication::clipboard()->setText("\n"+addition);
        editor.paste();
        const auto expectedBody=body+"\n"+addition;
        const bool needsCount=addition==cpp || addition==closing;
        const auto expected=QStringLiteral("Land\n")+(needsCount?QStringLiteral("@block-lines=2\n"):QString())
                +javascript+"\n"+expectedBody+"\n"+closing+"\nSea";
        same(editor.manuscriptText(),expected);
        editor.copyMonospacedBlock();
        same(QApplication::clipboard()->text(),expectedBody);
        editor.undo();same(editor.manuscriptText(),original);
        editor.redo();same(editor.manuscriptText(),expected);
        editor.loadText(expected);go(editor,needsCount?3:2);
        editor.copyMonospacedBlock();same(QApplication::clipboard()->text(),expectedBody);
        QTemporaryDir directory;
        QString error;
        const auto path=directory.filePath("output.txt");
        CHECK(DocumentFormats::exportFile(path,DocumentFormats::Format::Text,{},&editor,&error));
        QFile exported(path);CHECK(exported.open(QIODevice::ReadOnly));
        same(QString::fromUtf8(exported.readAll()),"Land\n"+expectedBody+"\nSea");
    }
    trial="Prefer plain text when a competing HTML fragment is supplied";
    editor.loadText(original);go(editor,2);
    auto *clipboard=new QMimeData;
    clipboard->setHtml("<b>wrong</b>");clipboard->setText(" ◂right▸\t");
    QApplication::clipboard()->setMimeData(clipboard);
    editor.paste();editor.copyMonospacedBlock();
    same(QApplication::clipboard()->text()," ◂right▸\t"+body);
    trial="HTML-only paste uses its displayed characters";
    editor.loadText(original);go(editor,2);
    clipboard=new QMimeData;clipboard->setHtml("<p><b>◂Title▸</b> <i>Fish</i></p>");
    QApplication::clipboard()->setMimeData(clipboard);
    editor.paste();editor.copyMonospacedBlock();same(QApplication::clipboard()->text(),"◂Title▸ Fish"+body);
}

void countedEdits()
{
    ManuscriptEditor editor;
    const QString original="@block-lines=2\n"+javascript+"\n"+plain+"\nLast\n"+closing;
    const QString withBlank="@block-lines=3\n"+javascript+"\n"+plain+"\n\nLast\n"+closing;
    trial="One Undo restores the count, language, caret and full body";
    editor.loadText(original);go(editor,3);
    key(editor,Qt::Key_Return,"\r");same(editor.manuscriptText(),withBlank);
    CHECK(editor.textCursor().blockNumber()==4 && editor.textCursor().atBlockStart());
    editor.undo();same(editor.manuscriptText(),original);
    editor.redo();same(editor.manuscriptText(),withBlank);
    editor.changeMonospacedLanguage("C++");
    const QString changed=QString(withBlank).replace(javascript,cpp);
    same(editor.manuscriptText(),changed);
    editor.undo();same(editor.manuscriptText(),withBlank);
    go(editor,4);key(editor,Qt::Key_Backspace);
    same(editor.manuscriptText(),original);
    editor.copyMonospacedBlock();same(QApplication::clipboard()->text(),plain+"\nLast");
    editor.undo();same(editor.manuscriptText(),withBlank);
}

void cleanupCells()
{
    trial="Only cleaned logical cell text contributes to the report";
    ManuscriptEditor editor;
    auto table=PrettyTable::Table::create(1,2,100,PrettyTable::Border::Double).value();
    const QString reference=QStringLiteral("◖wet  deck◗ (folder/a  b.txt#p\"stay  here\")");
    table.rows[0][0]="    A   B  ";
    table.rows[0][1]=reference;
    const QString frame=table.render().lines.join('\n');
    const QString literal="@block-lines=2\n"+cpp+"\n"+plain+"\n  Tide  mark  \n"+closing;
    const auto source=frame+"\n"+literal;
    auto raw=[&](const QString &text) {
        editor.setShowManuscriptMarkup(false);editor.loadText("Start");
        editor.setShowManuscriptMarkup(true);editor.setPrettyTextEditing(true);
        editor.selectAll();editor.insertLiteral(text);editor.finishTyping();
        same(editor.manuscriptText(),text);
    };
    raw(source);
    same(editor.cleanManuscript(false),"Replaced repeated spaces with a single space in 3 places.\nRemoved 2 trailing spaces.");
    table.rows[0][0]=" A B";
    table.rows[0][1]=QString(reference).replace("wet  deck","wet deck");
    same(editor.manuscriptText(),table.render().lines.join('\n')+"\n"+literal);
    same(editor.cleanManuscript(false),"No extra or trailing spaces to remove.");
    editor.undo();same(editor.manuscriptText(),source);
    trial="Tabs in an address and a counted body stay literal";
    table.rows[0][0]="a\tb";table.rows[0][1]="abc\td";
    const QString tabbed=table.render().lines.join('\n')+"\na\tb ◖the label◗ (a\tb)\n"+literal;
    raw(tabbed);
    same(editor.cleanManuscript(true),"Replaced 3 tabs with 7 spaces in total.");
    table.rows[0][0]="a   b";table.rows[0][1]="abc d";
    same(editor.manuscriptText(),table.render().lines.join('\n')+"\na   b ◖the label◗ (a\tb)\n"+literal);
    same(editor.cleanManuscript(true),"No tabs to expand.");
    editor.undo();same(editor.manuscriptText(),tabbed);
}
void formattedBlanks()
{
    ManuscriptEditor editor;
    editor.resize(500, 450);
    editor.show();
    editor.setFocus();
    auto spacing = editor.writingSpacing();
    spacing.autoBlank = true;
    spacing.autoListBlank = true;
    editor.setWritingSpacing(spacing);
    const QString markedSpaces = QStringLiteral("◂   ▸");

    trial = "Enter after one of three bold spaces splits the visible paragraph once";
    const QString manuscript = "A\n" + markedSpaces + "\nB";
    editor.loadText(manuscript);
    go(editor, 1, 2);
    key(editor, Qt::Key_Return, "\r");
    auto checkProse = [&] {
        CHECK(editor.document()->blockCount() == 4);
        QTextCursor all(editor.document());
        all.select(QTextCursor::Document);
        same(editor.selectionText(all), "A\n \n  \nB");
    };
    checkProse();
    const auto divided = editor.manuscriptText();
    CHECK(editor.textCursor().blockNumber() == 2);
    editor.undo();
    same(editor.manuscriptText(), manuscript);
    editor.redo();
    checkProse();
    editor.loadText(divided);
    checkProse();

    trial = "Enter after one of three bold spaces splits only the selected table cell";
    auto table = PrettyTable::Table::create(1, 2, 36, PrettyTable::Border::Fine).value();
    table.rows[0][0] = markedSpaces;
    table.rows[0][1] = "Other";
    const auto initial = table.render();
    const auto source = initial.lines.join('\n');
    editor.loadText(source);
    const auto start = initial.source({0, 0, 2});
    go(editor, start.line, start.offset);
    key(editor, Qt::Key_Return, "\r");
    auto checkCell = [&] {
        auto present = editor.tableAt(editor.document()->begin());
        CHECK(present && present->parsed.table.rows.size() == 1 && present->parsed.table.widths.size() == 2);
        const auto cells = present->parsed.table.rows.front();
        same(cells[1], "Other");
        const auto parts = cells[0].split('\n');
        CHECK(parts.size() == 2);
        same(PrettyText::analyze(parts[0], false).words, " ");
        same(PrettyText::analyze(parts[1], false).words, "  ");
    };
    checkCell();
    const auto result = editor.manuscriptText();
    editor.undo();
    same(editor.manuscriptText(), source);
    editor.redo();
    checkCell();
    editor.loadText(result);
    checkCell();
}

void enter()
{
    ManuscriptEditor editor;
    editor.resize(440,450);editor.show();editor.setFocus();
    editor.setSmartLists(true,true);
    auto split=[&](QString source,int line,int col,int breaks,bool block,bool raw,bool numbered=false) {
        editor.setShowManuscriptMarkup(false);editor.loadText(source);
        if(raw) {editor.setShowManuscriptMarkup(true);editor.setPrettyTextEditing(true);}
        go(editor,line,col);
        const int pos=editor.textCursor().position();
        const auto expected=source.left(pos)+QString(breaks,u'\n')+source.mid(pos);
        key(editor,Qt::Key_Return,"\r");
        same(editor.manuscriptText(),expected);
        CHECK(editor.textCursor().position()==pos+breaks && editor.textCursor().positionInBlock()==0);
        CHECK(editor.hasListProposal()==numbered);
        if(block) CHECK(editor.inMonospacedBlock());
        editor.undo();same(editor.manuscriptText(),source);
        editor.redo();same(editor.manuscriptText(),expected);
        editor.loadText(expected);same(editor.manuscriptText(),expected);
    };
    for(bool paragraph:{false,true}) for(bool list:{false,true}) {
        auto spacing=editor.writingSpacing();spacing.autoBlank=paragraph;spacing.autoListBlank=list;
        editor.setWritingSpacing(spacing);
        for(bool raw:{false,true}) {
            trial=QString("Literal Enter, source %1, paragraph %2, list %3").arg(raw).arg(paragraph).arg(list);
            const QStringList lines{"", "left \t  right", "─ Title ─", "1. Apples"};
            for (int i=0;i<lines.size();++i) {
                const auto body=lines[i];
                const int col=i==1?6:int(body.size());
                if(raw)split(body,0,col,1,false,true);
                else split(javascript+"\n"+body+"\n"+closing,1,col,1,true,false);
            }
        }
        trial="Ordinary blank and populated paragraph cases";
        split("",0,0,1,false,false);
        split("Apples\n\nPears",1,0,1,false,false);
        split("Apples\n\n",2,0,1,false,false);
        split("Apples\n \t \n─ Title ─",1,1,1,false,false);
        split("Book//Crumb 1: Sea: Blue.\n\nCrumb 2: Bay: Green.",1,0,1,false,false);
        split("End of a populated paragraph",0,28,paragraph?2:1,false,false);
        split("1. Apples",0,9,list?2:1,false,false,true);
        trial="Enter on an unaccepted list proposal";
        editor.loadText("1. Apples");go(editor,0,9);
        key(editor,Qt::Key_Return,"\r");CHECK(editor.hasListProposal());
        const auto before=editor.manuscriptText();
        key(editor,Qt::Key_Return,"\r");same(editor.manuscriptText(),before+"\n");
        CHECK(!editor.hasListProposal() && editor.textCursor().atBlockStart());
        trial="Enter must stay in the same empty table cell";
        auto table=PrettyTable::Table::create(1,2,28,PrettyTable::Border::Fine).value();
        table.rows[0][1]="Other";
        const auto source=table.render().lines.join('\n');editor.loadText(source);
        const auto cell=table.render().source({0,0,0});go(editor,cell.line,cell.offset);
        key(editor,Qt::Key_Return,"\r");
        const auto result=editor.tableAt(editor.textCursor().block());
        CHECK(result && result->parsed.table.rows[0]==QStringList({"\n","Other"}));
        const auto caret=result->parsed.layout.position(editor.textCursor().blockNumber()-result->firstBlock,
                                                       editor.textCursor().positionInBlock());
        CHECK(caret.row==0 && caret.column==0 && caret.offset==1);
        const auto after=editor.manuscriptText();editor.undo();same(editor.manuscriptText(),source);
        editor.redo();same(editor.manuscriptText(),after);
    }
    trial="Read-only Pretty Text ignores Enter";
    editor.loadText("A\nB");editor.setShowManuscriptMarkup(true);go(editor,0,1);
    key(editor,Qt::Key_Return,"\r");same(editor.manuscriptText(),"A\nB");
}
}
int main(int argc,char **argv)
{
    QApplication app(argc,argv);
    const QList<QPair<QString,void(*)()>> cases{{"openings",opens},{"ranges",ranges},{"literal",pasteBodies},{"counts",countedEdits},{"cleanup",cleanupCells},{"enter",enter},{"formatted-blanks",formattedBlanks}};
    for(const auto &[name,run]:cases) if(argc==1 || QString::fromUtf8(argv[1])==name) {run();QTextStream(stdout)<<"Passed "<<name<<'\n';}
    return 0;
}
