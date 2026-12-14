#include "commandwindow.h"
#include <QDesktopServices>
#include <QFileDialog>
#include <QMessageBox>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMimeData>
#include <QLockFile>
#include <QCheckBox>
#include <QPointer>
#include <QTabWidget>

namespace {
QAction *entry(QMenu *menu, const QString &id)
{
    for (auto *action : menu->actions()) {
        if (!action->isVisible()) continue;
        if (action->property("writerCommand").toString() == id) return action;
        if (action->menu()) {
            if (auto *found = entry(action->menu(), id)) return found;
        }
    }
    return nullptr;
}

void offers(QMenu *menu, const QStringList &included, const QStringList &excluded = {})
{
    for (const auto &id : included + excluded) {
        const auto *action = entry(menu,id);
        if (bool(action) != included.contains(id)) {
            std::fprintf(stderr,"%s should %sappear in the menu. Found\n",qPrintable(id),action ? "not " : "");
            for (const auto *observed : menu->actions())
                std::fprintf(stderr,"%s (%s)\n",qPrintable(observed->text()),qPrintable(observed->property("writerCommand").toString()));
            CHECK(false);
        }
    }
}

QPoint at(Window &w, int position)
{
    QTextCursor target(w.editor->document());
    target.setPosition(position);
    return w.editor->cursorRect(target).center();
}

using MenuCheck = std::function<void(QMenu *)>;

void context(Window &w, QPoint point, const QString &command = {}, MenuCheck inspect = {}, DialogAction answer = {})
{
    auto *viewport = w.editor->viewport();
    CHECK(viewport->rect().contains(point));
    bool ran = false;
    QTimer poll;
    QObject::connect(&poll,&QTimer::timeout,[&] {
        auto *menu = qobject_cast<QMenu *>(QApplication::activePopupWidget());
        if (!menu) return;
        poll.stop();
        CHECK(menu->objectName()=="manuscriptContextMenu");
        if (inspect) inspect(menu);
        if (command.isEmpty()) menu->close();
        else {
            auto *action = entry(menu,command);
            offers(menu,{command});
            CHECK(action && action->isEnabled());
            if (answer) answerNextDialog(answer);
            action->trigger();
            menu->close();
        }
        ran = true;
    });
    poll.start(5);
    QContextMenuEvent rightClick(QContextMenuEvent::Mouse,point,viewport->mapToGlobal(point));
    QApplication::sendEvent(viewport,&rightClick);
    CHECK(waitFor([&] { return ran && w.editor->hasFocus(); }));
}

struct Palette {
    QPointer<QDialog> dialog;
    QLineEdit *search;
    QTreeWidget *rows;
    explicit Palette(Window &w)
    {
#ifdef Q_OS_MACOS
        key(w.editor,Qt::Key_P,Qt::MetaModifier|Qt::ShiftModifier);
#else
        key(w.editor,Qt::Key_P,Qt::ControlModifier|Qt::ShiftModifier);
#endif
        CHECK(waitFor([&] {
            for (auto *item : w.window.findChildren<QDialog *>("commandPalette"))
                if (item->isVisible()) { dialog=item; break; }
            return dialog && (search=dialog->findChild<QLineEdit *>("commandPaletteSearch")) && search->hasFocus();
        }));
        rows=dialog->findChild<QTreeWidget *>("commandPaletteResults");
        CHECK(rows && rows->topLevelItemCount()>200);
    }

    QTreeWidgetItem *row(const QString &id)
    {
        for (int i=0; i<rows->topLevelItemCount(); ++i) {
            auto *item=rows->topLevelItem(i);
            if (item->data(0,Qt::UserRole).toString()==id) return item;
        }
        std::fprintf(stderr,"Missing palette command %s\n",qPrintable(id));
        CHECK(false);
        return nullptr;
    }

    void execute(const QString &id, bool doubleClick=false, DialogAction answer={})
    {
        auto *item=row(id);
        const auto reason=item->data(0,Qt::UserRole+1).toString();
        if (!reason.isEmpty()) std::fprintf(stderr,"Unavailable %s: %s\n",qPrintable(id),qPrintable(reason));
        CHECK(reason.isEmpty());
        rows->setCurrentItem(item);
        rows->scrollToItem(item);
        QApplication::processEvents();
        if (answer) answerNextDialog(answer);
        if (doubleClick) {
            const auto center=rows->visualItemRect(item).center();
            CHECK(rows->itemAt(center)==item);
            mouse(rows->viewport(),QEvent::MouseButtonPress,center);
            mouse(rows->viewport(),QEvent::MouseButtonRelease,center);
            mouse(rows->viewport(),QEvent::MouseButtonDblClick,center);
        } else key(search,Qt::Key_Return);
        CHECK(waitFor([&] { return !dialog || !dialog->isVisible(); }));
    }
};

void targeting()
{
    const auto source=QString("A quiet day.\n").repeated(60)+"First word next word.\n\nThe ferry.";
    Window w(source);
    auto *e=w.editor;
    auto *board=QApplication::clipboard();
    const int first=source.indexOf("First");
    const auto before=source.mid(first,10);
    for (bool reverse : {true,false}) {
        const int position=first+(reverse ? 0 : 10), anchor=first+(reverse ? 10 : 0);
        w.select(position,anchor);
        const auto scroll=e->verticalScrollBar()->value();
        CHECK(scroll>0);
        for (const int offset : {first+3,first+13}) {
            const auto point=at(w,offset);
            context(w,point,{},[](QMenu *menu) {
                offers(menu,{"cut","copy","paste","undo","redo","select-all","select-word-at-caret",
                    "bold","italics","editHyperlink","offline-thesaurus","add-selection-as-character",
                    "add-selection-as-recurring","add-bookmark","copyParagraphAddress","title-1"},
                    {"copyImageAddress","editExistingHyperlink"});
            });
            CHECK(e->textCursor().position()==position && e->textCursor().anchor()==anchor);
            CHECK(e->verticalScrollBar()->value()==scroll && !e->document()->isUndoAvailable());
            same(e->manuscriptText(),source);
            context(w,point,"copy");
            same(board->text(),offset==first+3 ? before : QStringLiteral("next"));
            CHECK(e->textCursor().position()==position && e->textCursor().anchor()==anchor);
            CHECK(e->verticalScrollBar()->value()==scroll);
        }
    }
    w.select(first,first+10);
    board->setText("X");
    context(w,at(w,first+13),"paste");
    same(e->manuscriptText(),QString(source).insert(first+13,"X"));
    context(w,at(w,first+1),"undo");
    same(e->manuscriptText(),source);
    context(w,at(w,first+1),"redo");
    same(e->manuscriptText(),QString(source).insert(first+13,"X"));
    e->undo();
    w.select(first+10,first);
    context(w,at(w,first+13),"cut");
    same(board->text(),"next");
    same(e->manuscriptText(),QString(source).remove(first+11,4));
    e->undo();
    w.select(first);
    context(w,at(w,first+13),"select-word-at-caret");
    same(e->textCursor().selectedText(),"next");
    context(w,at(w,source.indexOf("\n\n")+1),{},[](QMenu *menu) {
        offers(menu,{"insertImage","editHyperlink","insert-divider"});
    });
    Window shortText("Line.\n\nLast.");
    shortText.select(2,4);
    context(shortText,shortText.editor->viewport()->rect().bottomRight()-QPoint(15,10),{},[](QMenu *menu) {
        offers(menu,{"find-forward","select-all"},{"paste","cut","insertImage"});
    });
    same(shortText.editor->manuscriptText(),"Line.\n\nLast.");
    CHECK(shortText.editor->textCursor().position()==2 && shortText.editor->textCursor().anchor()==4);
}

void clipboard()
{
    const auto source=QStringLiteral("The ◂red▸ ◃boat▹ sailed.");
    Window w(source);
    auto *board=QApplication::clipboard();
    w.select(4,source.indexOf(" sailed."));
    QByteArray rich;
    for (int route=0; route!=4; ++route) {
        board->setText("Sentinel");
        if (route==0) w.click("Edit|Copy");
        if (route==1) key(w.editor,Qt::Key_C,Qt::ControlModifier);
        if (route==2) context(w,at(w,6),"copy");
        if (route==3) Palette(w).execute("copy");
        CHECK(waitFor([&] { return w.editor->hasFocus(); }));
        same(board->text(),"red boat");
        const auto *mime=board->mimeData();
        CHECK(mime && mime->hasHtml());
        same(QString::fromUtf8(mime->data("application/x-prettywriter-fragment-v2")),"◂red▸ ◃boat▹");
        if (!route) rich=mime->html().toUtf8();
        CHECK(!rich.isEmpty() && rich==mime->html().toUtf8());
        CHECK(w.editor->textCursor().position()==4 && w.editor->textCursor().anchor()==source.indexOf(" sailed."));
    }
    w.select(0);
    board->setText("Boat");
    Palette(w).execute("paste",true);
    same(w.editor->manuscriptText(),"Boat"+source);
    Palette(w).execute("undo");
    same(w.editor->manuscriptText(),source);
    Palette(w).execute("redo",true);
    same(w.editor->manuscriptText(),"Boat"+source);
}

void links()
{
    const QString text="See ◖◂red▸◗ (https://example.org/red) and ◖blue◗ (east).";
    Window w(text);
    auto *e=w.editor;
    auto *board=QApplication::clipboard();
    QTextBrowser receiver;
    QList<QUrl> opened;
    QObject::connect(&receiver,&QTextBrowser::sourceChanged,[&](const QUrl &url) { opened << url; });
    QDesktopServices::setUrlHandler("https",&receiver,"sourceChanged");
    w.select(text.indexOf("blue")+2);
    context(w,at(w,7),"openLink");
    CHECK(opened.size()==1 && opened.last()==QUrl("https://example.org/red"));
    context(w,at(w,7),"copyLinkAddress");
    same(board->text(),"https://example.org/red");
    context(w,at(w,7),"editExistingHyperlink",{},linkDialog("red","https://example.org/red","sun","west"));
    same(e->manuscriptText(),"See ◖◂sun▸◗ (west) and ◖blue◗ (east).");
    context(w,at(w,7),"removeHyperlink");
    same(e->manuscriptText(),"See ◂sun▸ and ◖blue◗ (east).");
    e->undo();
    same(e->manuscriptText(),"See ◖◂sun▸◗ (west) and ◖blue◗ (east).");
    const QString bare="Open https://example.org/port or https://example.org/bay.";
    e->loadText(bare);
    w.select(bare.indexOf("bay"));
    context(w,at(w,11),"editExistingHyperlink",[](QMenu *menu) {
        offers(menu,{"openLink","copyLinkAddress"},{"removeHyperlink"});
    },linkDialog("https://example.org/port","https://example.org/port","Pier","https://example.org/pier"));
    same(e->manuscriptText(),"Open ◖Pier◗ (https://example.org/pier) or https://example.org/bay.");
    w.select(7,9);
    auto &registry=w.window.commandRegistry();
    auto shortcuts=registry.active();
    shortcuts["editHyperlink"]={QKeySequence("Ctrl+Alt+9, J")};
    CHECK(registry.apply(shortcuts));
    const auto original=e->manuscriptText();
    for (int which : {0,1,2}) {
        int position=which==0 ? 1 : 7;
        int anchor=which==2 ? 9 : position;
        w.select(position,anchor);
        key(e,Qt::Key_9,Qt::ControlModifier|Qt::AltModifier);
        CHECK(registry.pending());
        answerNextDialog(linkDialog(which==0 ? "" : which==1 ? "Pier" : "ie",which==1 ? "https://example.org/pier" : ""));
        key(e,Qt::Key_J,{},"j");
        CHECK(!registry.pending());
        CHECK(e->textCursor().position()==position && e->textCursor().anchor()==anchor);
        same(e->manuscriptText(),original);
    }
    QDesktopServices::unsetUrlHandler("https");
}

void targets()
{
    Window w("A calm sea.");
    w.select(2,6);
    Palette(w).execute("editHyperlink",false,linkDialog("calm",{},{}, "port",[&] {
        w.editor->document()->markContentsDirty(0,4);
    }));
    same(w.editor->manuscriptText(),"A ◖calm◗ (port) sea.");
    w.editor->undo();
    w.select(2,6);
    Palette(w).execute("editHyperlink",false,linkDialog("calm",{},{}, "port",[&] {
        QTextCursor late(w.editor->document());
        late.setPosition(3);
        late.insertText("x");
    }));
    same(w.editor->manuscriptText(),"A cxalm sea.");
    auto *notice=w.window.findChild<QLabel *>("notice");
    CHECK(notice && notice->isVisible() && !notice->text().isEmpty());
    auto second=w.directory.filePath("Second.pretty.txt");
    write(second,"A sail.");
    CHECK(w.window.openDocumentInTab(second));
    w.editor=w.window.editor();
    w.select(2,6);
    Palette pending(w);
    w.window.closeCurrentTab();
    CHECK(waitFor([&] { return w.window.tabCount()==1; }));
    pending.execute("cut");
    same(w.window.editor()->manuscriptText(),"A cxalm sea.");
    same(read(second),"A sail.");
    CHECK(notice->isVisible() && !notice->text().isEmpty());
}

void objects()
{
    const QString top="┌──────┬──────┐", bottom="└──────┴──────┘";
    const QString source=top+"\n│ Ada  │ Tea  │\n"+bottom;
    Window w(source);
    w.select(source.indexOf("Ada"));
    auto *e=w.editor;
    // The test table has two equal columns across the writing area. Locate
    // the shared border in the painted row, independently of cell hit tests.
    const auto a=at(w,source.indexOf("Ada")), b=at(w,source.indexOf("Tea"));
    const auto frame=e->viewport()->grab().toImage();
    const auto scale=frame.devicePixelRatio();
    const int half=(b.x()-a.x())/2;
    QPoint border;
    for (int x=a.x()+half; x<b.x()-1; ++x) {
        int changes=0;
        for (int y=a.y()-6; y<=a.y()+6; ++y)
            if (frame.pixel(qRound(x*scale),qRound(y*scale))!=frame.pixel(qRound((x-2)*scale),qRound(y*scale))) ++changes;
        if (changes>=11) { border=QPoint(x,a.y()); break; }
    }
    CHECK(!border.isNull());
    context(w,border,{},[](QMenu *menu) {
        offers(menu,{"tableWidth","tableStyle","tableConvert","tableDelete"},
                    {"tableColumnWidth","tableDeleteRow","tableDeleteColumn"});
    });
    context(w,at(w,source.indexOf("Tea")+1),"tableColumnWidth",[](QMenu *menu) {
        offers(menu,{"tableAddColumn","tableAddRow","tableDeleteColumn"},{"tableDeleteRow"});
    },[](QDialog *dialog) {
        auto *width=qobject_cast<QInputDialog *>(dialog);
        CHECK(width && width->intValue()==4);
        width->setIntValue(5);
        width->accept();
    });
    same(e->manuscriptText(),"┌─────┬───────┐\n│ Ada │ Tea   │\n└─────┴───────┘");
    const QString link="◖port◗ (island)";
    const QString picture="● CrumbWriter.png ○";
    const QString cells="┌─────────────────┬─────────────────────┐\n│ "+link+" │ "+picture+" │\n└─────────────────┴─────────────────────┘";
    QImage original(28,20,QImage::Format_RGB32);
    original.fill(Qt::magenta);
    CHECK(original.save(w.directory.filePath("CrumbWriter.png")));
    e->loadText(cells);
    w.select(cells.indexOf("port"));
    context(w,at(w,cells.indexOf("port")+2),"copyLinkAddress",[](QMenu *menu) {
        CHECK(caption(menu->actions().first())=="Open Link");
        offers(menu,{"tableColumnWidth","tableStyle","editExistingHyperlink"});
    });
    same(QApplication::clipboard()->text(),"island");
    QTextCursor image(e->document());
    image.setPosition(cells.indexOf("●"));
    context(w,e->characterRect(image).center(),"copyImageAddress",[](QMenu *menu) {
        CHECK(caption(menu->actions().first())=="Edit Image…");
        offers(menu,{"tableColumnWidth","tableStyle","editImage","deleteImage"});
    });
    same(QApplication::clipboard()->text(),"CrumbWriter.png");
    const auto rule=QString(100,u'─');
    e->loadText("1. One\n4. Two\n"+rule+"\nEnd");
    w.select(0);
    context(w,at(w,11),"renumber-current-list");
    same(e->manuscriptText(),"1. One\n2. Two\n"+rule+"\nEnd");
    context(w,at(w,14),"delete-divider",[](QMenu *menu) { offers(menu,{"change-divider-style"}); });
    CHECK(!e->manuscriptText().contains(rule));
    e->undo();
    same(e->manuscriptText(),"1. One\n2. Two\n"+rule+"\nEnd");
    e->loadText("─ The sea ─\nA paragraph.");
    w.select(14);
    context(w,at(w,5),"copyTitleAddress",[](QMenu *menu) { offers(menu,{"add-bookmark","title-1"}); });
    CHECK(QApplication::clipboard()->text().contains("The sea"));
}

void spelling()
{
    Window w("First word.\nWe recieve mail.\nAnother recieve here.");
    auto *e=w.editor;
    w.preferences.settings().setValue("editor/spell-check",true);
    w.window.applyPreferences();
    w.select(2);
    const int offset=e->manuscriptText().indexOf("recieve");
    CHECK(waitFor([&] {
        for (const auto &selection : e->extraSelections())
            if (selection.cursor.selectionStart()==offset) return true;
        return false;
    },7000));
    context(w,at(w,offset+2),{},[&](QMenu *menu) {
        auto *spelling=named(menu,"Spelling")->menu();
        CHECK(spelling && named(spelling,"Add to Dictionary"));
        named(spelling,"receive")->trigger();
    });
    same(e->manuscriptText(),"First word.\nWe receive mail.\nAnother recieve here.");
    e->undo();
    same(e->manuscriptText(),"First word.\nWe recieve mail.\nAnother recieve here.");
    w.select(offset+2);
    Palette(w).execute("correct-word-at-caret");
    auto *corrections=e->findChild<QMenu *>("caretCorrections");
    CHECK(corrections && waitFor([&] { return corrections->isVisible(); }));
    clickItem(corrections,named(corrections,"receive"));
    same(e->manuscriptText(),"First word.\nWe receive mail.\nAnother recieve here.");
    e->undo();
    w.select(0);
    key(e,Qt::Key_F8);
    auto *review=w.window.findChild<QDialog *>("spellingReview");
    CHECK(review && waitFor([&] { return e->textCursor().selectionStart()==offset; }));
    review->findChild<QPushButton *>("spellingNext")->click();
    CHECK(waitFor([&] { return e->textCursor().selectionStart()>offset; }));
    review->findChild<QPushButton *>("spellingPrevious")->click();
    CHECK(waitFor([&] { return e->textCursor().selectionStart()==offset; }));
    review->findChild<QPushButton *>("spellingDictionary")->click();
    auto *dictionary=w.window.findChild<QDialog *>("manuscriptDictionary");
    CHECK(dictionary && dictionary->isVisible());
    auto *field=dictionary->findChild<QLineEdit *>("dictionaryWord");
    auto *list=dictionary->findChild<QListWidget *>("dictionaryWords");
    CHECK(field && list);
    field->setText("Blepik");
    key(field,Qt::Key_Return);
    CHECK(waitFor([&] { return list->count()==1; }));
    same(list->item(0)->text(),"Blepik");
    const auto companion=ManuscriptPath::companion(w.path,".dictionary");
    CHECK(read(companion).contains("Blepik"));
    field->clear();
    list->setCurrentRow(0);
    list->setFocus();
    CHECK(waitFor([&] { return list->hasFocus(); }));
    key(list,Qt::Key_Delete);
    CHECK(waitFor([&] { return list->count()==0; }));
    write(companion,"Quixote\n");
    key(field,Qt::Key_F5);
    CHECK(waitFor([&] { return list->count()==1; }));
    same(list->item(0)->text(),"Quixote");
    dictionary->close();
    review->close();
    w.window.activateManuscript(false);
    CHECK(waitFor([&] { return e->hasFocus(); }));
    w.select(e->manuscriptText().size());
    Palette(w).execute("previous-spelling-issue");
    CHECK(waitFor([&] { return review->isVisible() && e->textCursor().selectionStart()>offset; }));
    review->close();
    w.window.activateManuscript(false);
    CHECK(waitFor([&] { return e->hasFocus(); }));
    w.select(offset+2);
    Palette(w).execute("add-word-at-caret-to-dictionary",false,[](QDialog *box) {
        auto *confirm=qobject_cast<QMessageBox *>(box);
        CHECK(confirm && confirm->text().contains("recieve"));
        auto *button=confirm->defaultButton();
        CHECK(button && button->text()=="Add");
        button->click();
    });
    CHECK(read(companion).contains("recieve"));
    w.window.activateManuscript(false);
    CHECK(waitFor([&] { return e->hasFocus(); }));
    Palette(w).execute("manuscript-dictionary");
    CHECK(waitFor([&] { return dictionary->isVisible() && list->count()==2; }));
    CHECK(!list->findItems("recieve",Qt::MatchExactly).isEmpty());
}

void inputCommands()
{
    const QString text="one two\none two\none two";
    Window w(text);
    auto *e=w.editor;
    auto run = [&](const QString &id, int start, int position, int anchor=-1) {
        w.select(start);
        Palette(w).execute(id);
        const auto cursor=e->textCursor();
        if (cursor.position()!=position || cursor.anchor()!=(anchor<0 ? position : anchor))
            std::fprintf(stderr,"%s moved %d to %d (anchor %d), expected %d\n",qPrintable(id),start,cursor.position(),cursor.anchor(),position);
        CHECK(cursor.position()==position && cursor.anchor()==(anchor<0 ? position : anchor));
        CHECK(waitFor([&] { return e->hasFocus(); }));
        same(e->manuscriptText(),text);
    };
    run("character-left",2,1);
    run("word-left",5,4);
    run("word-right",0,4);
    run("line-up",8,0);
    run("line-down",0,8);
    run("previous-paragraph",8,0);
    run("next-paragraph",0,8);
    run("paragraph-end",2,7);
    run("manuscript-end",2,23);
    run("select-word-left",5,4,5);
    run("select-word-right",0,4,0);
    run("select-line-up",8,0,8);
    run("select-line-down",0,8,0);
    run("select-line-end",2,7,2);
    const QStringList expectedRecent{"select-line-end","select-line-down","select-line-up","select-word-right",
        "select-word-left","manuscript-end","paragraph-end","next-paragraph","previous-paragraph","line-down"};
    Palette recent(w);
    for (int i=0; i<10; ++i) {
        auto *item=recent.rows->topLevelItem(i);
        same(item->data(0,Qt::UserRole).toString(),expectedRecent[i]);
        CHECK(item->data(0,Qt::UserRole+2).toBool());
    }
    CHECK(!recent.rows->topLevelItem(10)->data(0,Qt::UserRole+2).toBool());
    key(recent.search,Qt::Key_Escape);
    CHECK(waitFor([&] { return e->hasFocus(); }));
    w.select(0);
    Palette(w).execute("delete-next-word");
    same(e->manuscriptText(),text.mid(4));
    e->undo();
    w.select(7);
    Palette(w).execute("delete-previous-word");
    same(e->manuscriptText(),QString(text).remove(4,3));
    e->undo();
    w.select(3);
    Palette(w).execute("insert-tab");
    same(e->manuscriptText(),QString(text).insert(3,"\t"));
    e->undo();
    e->loadText("List\n\nBody");
    w.select(5);
    Palette(w).execute("paragraph-break");
    same(e->manuscriptText(),"List\n\n\nBody");
    e->loadText("  two words");
    w.select(7);
#ifdef Q_OS_MACOS
    key(e,Qt::Key_Space,Qt::ControlModifier|Qt::ShiftModifier);
#else
    key(e,Qt::Key_Space,Qt::ControlModifier);
#endif
    CHECK(e->viSelectionActive());
    key(e,Qt::Key_AsciiCircum,{},"^");
    CHECK(e->textCursor().selectionStart()==2);
    key(e,Qt::Key_Escape);
    const auto longText=QStringLiteral("Plain text.\n").repeated(160);
    e->loadText(longText);
    for (bool select : {false,true}) {
        w.select(0);
        const auto prefix=select ? "select-page-" : "page-";
        Palette(w).execute(QString(prefix)+"down");
        const auto after=e->textCursor();
        CHECK(after.blockNumber()>2 && after.hasSelection()==select);
        if (select) CHECK(after.anchor()==0);
        Palette(w).execute(QString(prefix)+"up");
        CHECK(e->textCursor().blockNumber()<after.blockNumber());
        if (select) CHECK(e->textCursor().anchor()==0);
    }
    w.select(12*80);
    Palette(w).execute("align-paragraph");
    CHECK(e->cursorRect().center().y()<e->cursorRect().height()*2);
    Palette(w).execute("center-line");
    CHECK(qAbs(e->cursorRect().center().y()-e->viewport()->height()/2)<e->cursorRect().height()*2);
    same(e->manuscriptText(),longText);
}

void searching()
{
    Window w("one two one");
    auto *e=w.editor;
    w.select(0);
    key(e,Qt::Key_H,Qt::ControlModifier);
    auto *query=w.window.findChild<QLineEdit *>("cw-find");
    auto *replace=w.window.findChild<QLineEdit *>("cw-replacement");
    auto *matchCase=w.window.findChild<QCheckBox *>("cw-search-case");
    CHECK(query && replace && matchCase && waitFor([&] { return query->hasFocus(); }));
    const bool before=matchCase->isChecked();
    key(query,Qt::Key_M,Qt::ControlModifier);
    CHECK(matchCase->isChecked()!=before);
    query->setText("one");
    CHECK(waitFor([&] { return e->textCursor().selectedText()=="one"; }));
    key(query,Qt::Key_Return);
    CHECK(e->textCursor().selectionStart()==8);
    key(query,Qt::Key_Return,Qt::ShiftModifier);
    CHECK(e->textCursor().selectionStart()==0);
    auto click=[&](const char *id) {
        auto *button=w.window.findChild<QPushButton *>(id);
        CHECK(button && button->isVisible() && button->isEnabled());
        button->click();
    };
    click("cw-search-next");
    CHECK(e->textCursor().selectionStart()==8);
    click("cw-search-previous");
    CHECK(e->textCursor().selectionStart()==0);
    replace->setText("sun");
    click("cw-replace-all");
    auto *preview=w.window.findChild<QPlainTextEdit *>("cw-replace-preview");
    CHECK(preview && waitFor([&] { return preview->isVisible() && preview->toPlainText().contains("sun"); }));
    click("cw-cancel-preview");
    CHECK(!preview->isVisible());
    same(e->manuscriptText(),"one two one");
    replace->setFocus();
    key(replace,Qt::Key_Return);
    same(e->manuscriptText(),"sun two one");
    query->setFocus();
    key(query,Qt::Key_Down,Qt::AltModifier);
    auto *recent=w.window.findChild<QListView *>("cw-recent-list");
    CHECK(recent && waitFor([&] { return recent->hasFocus(); }));
    key(recent,Qt::Key_Escape);
    CHECK(!recent->isVisible());
    w.resumeAfterPopup();
    CHECK(waitFor([&] { return query->hasFocus(); }));
    query->setText("other");
    key(query,Qt::Key_Down,Qt::AltModifier);
    CHECK(waitFor([&] { return recent->hasFocus(); }));
    key(recent,Qt::Key_Return);
    CHECK(!recent->isVisible() && query->text()=="one");
    w.resumeAfterPopup();
    CHECK(waitFor([&] { return query->hasFocus(); }));
    key(query,Qt::Key_Escape);
    CHECK(waitFor([&] { return e->hasFocus(); }));
    Palette(w).execute("pretty-text-format-specification");
    auto *specification=w.window.findChild<QDialog *>("prettyTextReference");
    CHECK(specification && waitFor([&] { return specification->isActiveWindow(); }));
    auto *reader=specification->findChild<QTextBrowser *>();
    auto *find=specification->findChild<QLineEdit *>();
    CHECK(reader && find);
    key(reader,Qt::Key_F,Qt::ControlModifier);
    CHECK(find->hasFocus());
    find->setText("Pretty Text");
    key(find,Qt::Key_F3);
    same(reader->textCursor().selectedText(),"Pretty Text");
    auto first=reader->textCursor().selectionStart();
    key(find,Qt::Key_F3);
    CHECK(reader->textCursor().selectionStart()>first);
    key(find,Qt::Key_F3,Qt::ShiftModifier);
    CHECK(reader->textCursor().selectionStart()==first);
}

void bookmarks()
{
    Window w("First\nSecond\nThird");
    const auto companion=ManuscriptPath::companion(w.path,".bookmarks");
    QLockFile lock(companion+".lock");
    w.select(7);
    Palette(w).execute("add-bookmark");
    auto *form=w.window.findChild<QDialog *>("bookmarkEditWindow");
    CHECK(form && waitFor([&] { return form->isActiveWindow(); }));
    auto *category=form->findChild<QComboBox *>("bookmarkCategory");
    CHECK(category && category->lineEdit());
    category->setEditText("Harbor");
    key(category->lineEdit(),Qt::Key_Return);
    CHECK(waitFor([&] { return QFile::exists(companion) && !form->isVisible(); }));
    const auto saved=read(companion);
    CHECK(saved.contains("Harbor"));
    CHECK(lock.tryLock(0));
    w.select(0);
    w.editor->insertPlainText("New line\n");
    w.window.activateManuscript(false);
    CHECK(waitFor([&] { return w.editor->hasFocus(); }));
    Palette(w).execute("bookmarks");
    auto *manager=w.window.findChild<QDialog *>("bookmarkWindow");
    CHECK(manager && waitFor([&] { return manager->isActiveWindow(); }));
    auto *items=manager->findChild<QTreeWidget *>("bookmarkResults");
    auto *query=manager->findChild<QLineEdit *>("bookmarkFilter");
    CHECK(items && query && items->topLevelItemCount()==1);
    QPushButton *retry=nullptr;
    for (auto *button : manager->findChildren<QPushButton *>())
        if (QString(button->text()).remove('&')=="Retry Save") retry=button;
    CHECK(retry && retry->isVisible());
    retry->click();
    CHECK(retry->isVisible() && saved==read(companion));
    lock.unlock();
    retry->click();
    CHECK(waitFor([&] { return QFile::exists(companion) && !retry->isVisible(); }));
    CHECK(read(companion)!=saved && read(companion).contains("Harbor"));
    write(companion,QString(read(companion)).replace("Harbor","Bay"));
    items->setFocus();
    key(items,Qt::Key_F5);
    CHECK(items->topLevelItem(0)->text(0)=="Bay");
    key(items,Qt::Key_F,Qt::ControlModifier);
    CHECK(query->hasFocus());
    items->setCurrentItem(items->topLevelItem(0));
    items->setFocus();
    key(items,Qt::Key_Delete);
    auto *confirm=manager->findChild<QMessageBox *>();
    CHECK(confirm && confirm->isVisible());
    for (auto *button : confirm->buttons())
        if (button->text()=="Delete") button->click();
    CHECK(waitFor([&] { return items->topLevelItemCount()==0; }));
    const auto stored=QJsonDocument::fromJson(read(companion).toUtf8()).object();
    CHECK(stored.value("bookmarks").isArray() && stored.value("bookmarks").toArray().isEmpty());
}

void panels()
{
    Window w("The harbor.");
    const auto original=w.preferences.settings().value("panels/generic-characters",false).toBool();
    auto *characters=w.window.findChild<QWidget *>("charactersSection");
    CHECK(characters);
    Palette(w).execute("characters");
    CHECK(w.preferences.settings().value("panels/generic-characters").toBool()!=original);
    auto *terms=w.window.findChild<QWidget *>("synonymPanel");
    CHECK(terms);
    bool showing=terms->isVisible();
    Palette(w).execute("show-or-hide-synonym-lists");
    CHECK(terms->isVisible()!=showing);
    Palette(w).execute("show-or-hide-synonym-lists");
    CHECK(terms->isVisible()==showing);
    w.preferences.settings().setValue("editor/genre-sort-by-number",true);
    Palette(w).execute("restore-default-layouts");
    CHECK(!w.preferences.settings().contains("editor/genre-sort-by-number"));
    same(w.editor->manuscriptText(),"The harbor.");
}

#include "palette-controls.h"

} // namespace

int main(int argc, char **argv)
{
    QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
#ifdef Q_OS_MACOS
    QApplication::setAttribute(Qt::AA_MacDontSwapCtrlAndMeta);
#endif
    QTemporaryDir directory;
    if (!directory.isValid()) return 1;
    qputenv("XDG_DATA_HOME",directory.path().toUtf8());
    qputenv("XDG_CONFIG_HOME",directory.path().toUtf8());
    QApplication app(argc,argv);
    app.setQuitOnLastWindowClosed(false);
    struct Trial { const char *name; void (*run)(); };
    const Trial trials[] = {
        {"targeting",targeting},{"clipboard",clipboard},{"links",links},
        {"targets",targets},{"objects",objects},{"spelling",spelling},
        {"controls",paletteControls},{"input",inputCommands},{"searching",searching},
        {"bookmarks",bookmarks},{"panels",panels},
    };
    bool ran = false;
    for (const auto &trial : trials) {
        if (argc>1 && QString::fromLocal8Bit(argv[1])!=trial.name) continue;
        scenario=trial.name;
        ran=true;
        trial.run();
        QApplication::sendPostedEvents(nullptr,QEvent::DeferredDelete);
        std::printf("Passed %s\n",scenario);
    }
    return ran ? 0 : 1;
}
