// Check actual caret rectangles, rendered glyphs and saved preferences.
// The expected examples do not use the editor's formatting helpers.
#include "mainwindow.h"
#include "manuscripteditor.h"
#include "preferences.h"
#include "referencedialogs.h"
#include "synonymwriting.h"

#include <QAccessible>
#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFile>
#include <QElapsedTimer>
#include <QThread>
#include <QFontComboBox>
#include <QFontDatabase>
#include <QFontInfo>
#include <QGlyphRun>
#include <QLabel>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QRawFont>
#include <QScrollBar>
#include <QSpinBox>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QTextLayout>
#include <QTimer>
#include <cstdio>
#include "../regression/marker-measurement.h"

namespace {
QString scenario;
#define CHECK(test) do { if (!(test)) qFatal("Writing area, %s, line %d: %s", qPrintable(scenario), __LINE__, #test); } while (false)
enum class Face { Body, Title, Fixed };

// Choose the fonts before the editor renders anything. A substituted family
// would hide a failure to switch between the body, titles and literal text.
QFont testFont(Face role, QStringList preferred, const QString &exclude = {})
{
    const auto installed = QFontDatabase::families(QFontDatabase::Latin);
    preferred.append(installed);
    for (const auto &family : preferred) {
        if (family == exclude || !installed.contains(family) || QFontDatabase::isPrivateFamily(family)
            || QFontDatabase::isFixedPitch(family) != (role == Face::Fixed)) continue;
        QFont font(family,14);
        const auto regular = QRawFont::fromFont(font);
        if (!regular.isValid() || regular.familyName() != family) continue;
        if (role == Face::Fixed) return font;

        // The suggestion test uses both proportional families as title fonts.
        QFont bold(font);
        bold.setBold(true);
        const auto heavy = QRawFont::fromFont(bold);
        if (heavy.familyName() != family || heavy.weight() < QFont::Bold) continue;
        if (role == Face::Title) {
            bold.setItalic(true);
            const auto italic = QRawFont::fromFont(bold);
            if (italic.familyName() == family && italic.weight() >= QFont::Bold) return font;
            continue;
        }
        // The picture test needs a measured line height of exactly 20 pixels.
        for (int pixels=11; pixels<=24; ++pixels) {
            font.setPixelSize(pixels);
            if (QFontMetrics(font).height() == 20) return font;
        }
    }
    qFatal("No suitable installed %s font for the writing area tests",
           role == Face::Body ? "20-pixel body" : role == Face::Title ? "bold title" : "fixed-width");
}

QString body, title, fixed;
const QString levels="━ Topaz ━\n─ Quartz ─\n─ ─ Ruby\n─ ─ ─ Agate\n─ ─ ─ ─ ◃Beryl▹\n─ ─ ─ ─ ─ Jasper\nGranite";
const QString picture="● harbor.png ○";

void settle()
{
    // Let the display server deliver pending show and resize events before
    // reading line layouts or marker positions from the last paint.
    QGuiApplication::sync();
    for (int i=0; i<4; ++i) QApplication::processEvents();
}

void key(QWidget *target, Qt::Key code, Qt::KeyboardModifiers modifiers={}, const QString &text={})
{
    for (auto type : {QEvent::KeyPress, QEvent::KeyRelease}) {
        QKeyEvent event(type,code,modifiers,text);
        QApplication::sendEvent(target,&event);
    }
    settle();
}

void click(QWidget *target, const QPoint &point)
{
    for (auto type : {QEvent::MouseButtonPress, QEvent::MouseButtonRelease}) {
        QMouseEvent event(type,QPointF(point),QPointF(target->mapToGlobal(point)),Qt::LeftButton,
                          type==QEvent::MouseButtonPress ? Qt::LeftButton : Qt::NoButton,{});
        QApplication::sendEvent(target,&event);
    }
    settle();
}

void setPane(ManuscriptEditor &editor, int width)
{
    const int scrollbar=editor.verticalScrollBar()->width();
    editor.resize(width+2*editor.frameWidth()+scrollbar,700);
    settle();
    CHECK(editor.contentsRect().width()-editor.verticalScrollBar()->width()==width);
}

void fittedWidths()
{
    // Windows can limit a top-level window to the monitor width. A child
    // keeps the full 1,440-pixel pane even when its parent clips the view.
    QWidget window;
    window.resize(800,700);
    ManuscriptEditor editor(&window);
    editor.setViewFonts(QFont(body,12),QFont(fixed,12));
    // Hold the scrollbar visible to isolate one-pixel pane boundaries.
    // The installed sessions also check the ordinary dynamic scrollbar.
    editor.setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
    window.show();
    settle();
    CHECK(editor.writingSpacing().maximumWritingWidth==960);
    const auto prose = QStringLiteral("Sunlight falls through the window. ").repeated(8)+"Evening.";
    for (bool crumb : {false,true}) for (bool raw : {false,true}) {
        QString source = (crumb ? "Harbor//Crumb 1: Notes: " : "") + prose;
        editor.loadText(source);
        editor.setShowManuscriptMarkup(raw);
        editor.selectRange(42,54,false);
        for (int maximum : {960,620,0}) {
            auto options=editor.writingSpacing();
            options.maximumWritingWidth=maximum;
            editor.setWritingSpacing(options);
            for (int width : {750,959,960,961,1440}) {
                scenario=QString("pane %1 maximum %2 crumb %3 source %4").arg(width).arg(maximum).arg(crumb).arg(raw);
                setPane(editor,width);
                const int expected=maximum ? qMin(width,maximum) : width;
                const auto area=editor.viewport()->geometry();
                CHECK(area.width()==expected);
                CHECK(area.left()-editor.contentsRect().left()==(width-expected)/2);
                CHECK(!editor.horizontalScrollBar()->isVisible() && !editor.horizontalScrollBar()->value());
                CHECK(editor.manuscriptText()==source);
                CHECK(editor.textCursor().position()==54 && editor.textCursor().anchor()==42);
                auto *layout=editor.document()->firstBlock().layout();
                CHECK(layout->lineCount()>=2);
                for (int row=0; row<layout->lineCount(); ++row) {
                    const auto line=layout->lineAt(row);
                    CHECK(line.naturalTextWidth()<=area.width());
                }
            }
        }
        setPane(editor,750);
        if (raw) editor.setPrettyTextEditing(true);
        const auto line=editor.document()->firstBlock().layout()->lineAt(1);
        const int offset=line.textStart()+5;
        auto cursor=editor.textCursor();
        cursor.setPosition(offset);
        const auto target=editor.cursorRect(cursor);
        CHECK(editor.viewport()->rect().contains(target.center()));
        click(editor.viewport(),target.center());
        CHECK(editor.textCursor().position()==offset && !editor.textCursor().hasSelection());
        key(&editor,Qt::Key_X,{},"x");
        CHECK(editor.manuscriptText()==source.insert(offset,"x"));
        editor.setShowManuscriptMarkup(false);
    }
    // A line with no break opportunities may require scrolling only while
    // the caret is in that line. The following paragraph fits in the pane.
    const QString literal="Before\n"+QStringLiteral(" ━").repeated(50)+"\n"+QString(600,u'W')+
                          "\n"+QStringLiteral(" ═").repeated(50)+"\nAfter";
    for (bool raw : {false,true}) {
        scenario=QString("overwide line and ordinary prose source %1").arg(raw);
        editor.loadText(literal);
        editor.setShowManuscriptMarkup(raw);
        settle();
        editor.jumpTo(literal.indexOf("\n ═")-1,false);
        settle();
        CHECK(editor.viewport()->rect().intersects(editor.cursorRect()));
        if (editor.horizontalScrollBar()->maximum()>=100) {
            editor.horizontalScrollBar()->setValue(100);
            settle();
            const int margin=qRound(editor.document()->documentMargin());
            for (auto block : {editor.document()->firstBlock(),editor.document()->lastBlock()}) {
                const auto caret=editor.cursorRect(QTextCursor(block));
                CHECK(qAbs(caret.left()-margin)<=1);
                CHECK(editor.cursorForPosition(caret.center()).position()==block.position());
            }
        }
        editor.jumpTo(literal.indexOf("After"),false);
        settle();
        CHECK(!editor.horizontalScrollBar()->value());
        CHECK(editor.viewport()->rect().intersects(editor.cursorRect()));
        editor.setShowManuscriptMarkup(false);
    }
}

void fontsAndSettings(const QTemporaryDir &directory)
{
    scenario="upgrading saved writing preferences";
    const auto file=directory.filePath("writing.ini");
    Preferences prefs(file);
    prefs.setWritingFont(QFont(body,14));
    CHECK(prefs.writingSpacing().maximumWritingWidth==960 && prefs.writingSpacing().imageSpacingPercent==25);
    CHECK(prefs.writingSpacing().titleFontFamily.isEmpty());
    MainWindow window(prefs);
    prefs.changed=[&] { window.applyPreferences(); };
    auto open=[&](const QString &name, const QString &source) {
        QFile document(directory.filePath(name+".pretty.txt"));
        CHECK(document.open(QIODevice::WriteOnly));
        CHECK(document.write(source.toUtf8())==source.toUtf8().size());
        document.close();
        CHECK(window.openDocumentInTab(document.fileName()));
        return window.editor();
    };
    auto *one=open("First",levels);
    auto *two=open("Second",levels);
    auto *crumb=open("Collection","Book//Crumb 1: Port: A boat.");
    window.resize(1380,740);
    window.show();
    settle();
    CHECK(!crumb->model().isGeneric());
    key(crumb,Qt::Key_Comma,Qt::ControlModifier);
    auto *dialog=window.findChild<QDialog *>("preferencesDialog");
    CHECK(dialog && dialog->isVisible());
    auto *tabs=dialog->findChild<QTabWidget *>();
    auto *use=dialog->findChild<QCheckBox *>("useTitleFont");
    auto *family=dialog->findChild<QFontComboBox *>("titleFontFamily");
    auto *buttons=dialog->findChild<QDialogButtonBox *>();
    auto *width=dialog->findChild<QSpinBox *>("maximumWritingWidth");
    auto *gap=dialog->findChild<QSpinBox *>("imageSpacingPercent");
    CHECK(tabs && buttons && use && family && width && gap);
    CHECK(width->value()==960 && width->minimum()==0 && width->specialValueText()=="Full pane width");
    CHECK(gap->value()==25 && gap->minimum()==0 && gap->maximum()==200);
    width->setValue(480);
    gap->setValue(0);
    settle();
    CHECK(crumb->viewport()->width()<=480 && one->writingSpacing().imageSpacingPercent==0);
    tabs->setCurrentIndex(2);
    CHECK(!use->isChecked() && !family->isEnabled());
    CHECK(use->text().remove('&')=="Use a different font for titles");
    use->click();
    CHECK(family->isEnabled() && family->currentFont().family()==body);
    CHECK(use->mapTo(dialog,QPoint()).y()<family->mapTo(dialog,QPoint()).y());
    family->setCurrentFont(QFont(title));
    CHECK(one->titleFont().family()==body);
    auto apply=[&] { buttons->button(QDialogButtonBox::Apply)->click(); settle(); };
    apply();
    CHECK(crumb->titleFont().family()==body);
    for (auto *editor : {one,two}) {
        CHECK(editor->titleFont().family()==title);
        CHECK(editor->writingFont().family()==body);
        CHECK(editor->manuscriptText()==levels);
    }
    prefs.setWritingFont(QFont(fixed,16));
    window.applyPreferences();
    CHECK(one->titleFont().family()==title && one->titleFont().pointSize()==16);
    use->click();
    apply();
    CHECK(!family->isEnabled() && one->titleFont().family()==fixed && two->titleFont().family()==fixed);
    prefs.setWritingFont(QFont(body,14));
    window.applyPreferences();
    CHECK(one->titleFont().family()==body);
    use->click();
    CHECK(family->currentFont().family()==title);
    apply();
    tabs->setCurrentIndex(0);
    width->setValue(0);
    gap->setValue(200);
    settle();
    CHECK(one->writingSpacing().maximumWritingWidth==0 && two->writingSpacing().imageSpacingPercent==200);
    buttons->button(QDialogButtonBox::Cancel)->click();
    settle();
    CHECK(one->writingSpacing().maximumWritingWidth==480 && two->writingSpacing().imageSpacingPercent==0);
    prefs.settings().sync();
    Preferences restarted(file);
    CHECK(restarted.writingSpacing().titleFontFamily==title);
    CHECK(restarted.writingSpacing().maximumWritingWidth==480 && restarted.writingSpacing().imageSpacingPercent==0);
    restarted.settings().setValue("editor/title-font-family","Unavailable family 405774");
    CHECK(restarted.writingSpacing().titleFontFamily.isEmpty());
    restarted.show(&window);
    settle();
    for (auto *settings : window.findChildren<QDialog *>("preferencesDialog")) {
        if (!settings->isVisible()) continue;
        settings->findChild<QTabWidget *>()->setCurrentIndex(2);
        CHECK(settings->findChild<QFontComboBox *>("titleFontFamily")->currentFont().family()==body);
        settings->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
    }
    CHECK(restarted.settings().value("editor/title-font-family").toString()=="Unavailable family 405774");
}

void renderedTitles()
{
    scenario="families and sizes of rendered title glyphs";
    QWidget window;
    window.resize(800,700);
    ManuscriptEditor editor(&window);
    editor.setViewFonts(QFont(body,14),QFont(fixed,12));
    editor.resize(420,690);
    window.show();
    editor.loadText(levels);
    auto options=editor.writingSpacing();
    options.titleFontFamily=title;
    editor.setWritingSpacing(options);
    settle();
    const QStringList labels{"Topaz","Quartz","Ruby","Agate","Beryl","Jasper","Granite"};
    const qreal scales[]={1.7,1.48,1.30,1.16,1.08,1.,1.};
    for (int row=0; row<labels.size(); ++row) {
        const auto block=editor.document()->findBlockByNumber(row);
        const auto start=block.text().indexOf(labels[row]);
        const auto *visible=editor.writingLayout(block);
        CHECK(visible);
        const auto runs=visible->glyphRuns(0,1);
        CHECK(!runs.isEmpty());
        const auto font=runs.first().rawFont();
        CHECK(font.familyName()==(row<6 ? title : body));
        CHECK(row==6 || font.weight()>=QFont::Bold);
        QFont expected(row<6 ? title : body);
        expected.setPointSizeF(14*scales[row]);
        CHECK(qAbs(font.pixelSize()-QFontInfo(expected).pixelSize())<=1);
        if (row==4) {
            bool italic=false;
            for (const auto &range : block.layout()->formats())
                if (range.start<=start && range.start+range.length>start && range.format.fontItalic()) italic=true;
            CHECK(italic);
        }
    }
    editor.setShowManuscriptMarkup(true);
    settle();
    CHECK(editor.font().family()==fixed);
    editor.setShowManuscriptMarkup(false);
    editor.loadText(QStringLiteral(" ━").repeated(50)+"\nLiteral\n"+QStringLiteral(" ═").repeated(50));
    settle();
    const auto block=editor.document()->findBlockByNumber(1);
    CHECK(block.layout()->glyphRuns(0,1).first().rawFont().familyName()==fixed);
    editor.loadText("─ ─ ◃The harbor▹ "+QStringLiteral("arrivals ").repeated(12)+"His F,");
    SynonymMatcher matcher(editor.document());
    SynonymWriting writing(&editor,&matcher);
    matcher.setGroups({{{"His Feathered Excellency"}}},{});
    writing.listsChanged();
    editor.activateWindow();
    editor.setFocus();
    QElapsedTimer activation;
    activation.start();
    while (!editor.hasFocus() && activation.elapsed()<2000) {
        settle();
        QThread::msleep(5);
    }
    CHECK(editor.hasFocus());
    editor.jumpTo(editor.manuscriptText().size()-1,false);
    for (const auto ch : QString("ea")) key(&editor,Qt::Key(ch.toUpper().unicode()),{},QString(ch));
    const auto suggestionFamily=[&] {
        const auto *layout=editor.writingLayout(editor.textCursor().block());
        CHECK(layout && layout->lineCount()>1);
        CHECK(layout->text().endsWith("His Feathered Excellency,"));
        CHECK(editor.completionPreview()=="thered Excellency");
        const auto offset=layout->text().indexOf(editor.completionPreview());
        CHECK(offset>0);
        const auto runs=layout->glyphRuns(offset,1);
        CHECK(!runs.isEmpty());
        return runs.first().rawFont().familyName();
    };
    CHECK(suggestionFamily()==title);
    options.titleFontFamily=body;
    editor.setWritingSpacing(options);
    settle();
    CHECK(suggestionFamily()==body);
    CHECK(editor.viewport()->rect().intersects(editor.cursorRect()));

    // Input methods need widget coordinates in both views. A fitted viewport
    // can start hundreds of pixels to the right of the editor's frame.
    scenario="source and writing carets in a centered manuscript";
    editor.loadText("É◂tíé▸ au port");
    editor.jumpTo(4, false);
    options.maximumWritingWidth=352;
    editor.setWritingSpacing(options);
    editor.resize(1060, 620);
    CHECK(editor.width()==1060);
    for (bool raw : {false,true,false}) {
        editor.setShowManuscriptMarkup(raw);
        settle();
        const auto origin=editor.viewport()->mapTo(&editor,QPoint());
        CHECK(origin.x()>100);
        const auto caret=editor.inputMethodQuery(Qt::ImCursorRectangle).toRect().translated(-origin);
        CHECK(caret==editor.cursorRect());
        CHECK(editor.viewport()->rect().contains(caret));
    }
}


QRect pinkRegion(QWidget *widget)
{
    const auto image=widget->grab().toImage().convertToFormat(QImage::Format_RGB32);
    int top=image.height(), bottom=-1, left=image.width(), right=-1;
    for (int y=0; y<image.height(); ++y) {
        const auto *row=reinterpret_cast<const QRgb *>(image.constScanLine(y));
        for (int x=0; x<image.width(); ++x) {
            if (row[x]!=qRgb(239,13,137)) continue;
            top=qMin(y,top); bottom=qMax(y,bottom); left=qMin(x,left); right=qMax(x,right);
        }
    }
    if (left>right) return {};
    const auto scale=image.devicePixelRatio();
    return QRectF(left/scale,top/scale,(right-left+1)/scale,(bottom-top+1)/scale).toRect();
}

void pictureSpacing(const QTemporaryDir &directory, const QFont &font)
{
    scenario="20-pixel font";
    const auto path=directory.filePath("Harbor.pretty.txt");
    QImage ship(96,64,QImage::Format_RGB32);
    ship.fill(qRgb(239,13,137));
    CHECK(ship.save(directory.filePath("harbor.png")));
    ManuscriptEditor editor;
    editor.resize(530,630);
    editor.setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
    editor.setManuscriptFile(path);
    CHECK(QFontMetrics(font,editor.viewport()).height()==20);
    editor.setViewFonts(font,QFont(fixed,12));
    editor.show();
    auto setGap=[&](int percent) {
        auto spacing=editor.writingSpacing();
        spacing.imageSpacingPercent=percent;
        editor.setWritingSpacing(spacing);
        settle();
    };
    auto caretAt=[&](int position) {
        QTextCursor cursor(editor.document());
        cursor.setPosition(position);
        return editor.cursorRect(cursor);
    };
    for (const QString &prefix : {QString(),QString("Book//Crumb 1: Port: ")})
        for (QChar placement : QString("<|>")) {
            const QString ref="● ("+QString(placement)+",~) harbor.png ○";
            const QString words=QString(400,u'W');
            const QString source=prefix+ref+words;
            editor.loadText(source);
            editor.jumpTo(prefix.size()+ref.size()+2,false);
            setGap(0);
            const auto initial=pinkRegion(editor.viewport());
            CHECK(initial.size()==ship.size());
            for (int percent : {0,25,200}) {
                scenario=QString("picture %1, spacing %2, %3").arg(placement).arg(percent).arg(prefix);
                setGap(percent);
                const int gap=percent/5;
                const auto image=pinkRegion(editor.viewport());
                CHECK(image.top()==initial.top()+gap);
                CHECK(image.size()==ship.size());
                CHECK(image.left()==initial.left());
                const auto excluded=image.adjusted(-gap,-gap,gap,gap);
                bool before=false, after=false, below=false;
                const int offset=prefix.size()+ref.size();
                for (int i=offset+1; i<source.size(); ++i) {
                    const auto caret=caretAt(i);
                    CHECK(!excluded.adjusted(1,1,-1,-1).contains(caret.center()));
                    if (caret.top()>excluded.bottom()) { below=true; break; }
                    before |= caret.x()<image.left();
                    after |= caret.x()>image.right();
                }
                CHECK(below && before==(placement!=u'<') && after==(placement!=u'>'));
                if (placement==u'<') {
                    const auto first=caretAt(offset+1);
                    const qreal start=first.x()-QFontMetricsF(font,editor.viewport()).horizontalAdvance(u'W');
                    CHECK(qAbs(start-(image.right()+1)-gap)<=1);
                }
                if (gap>0) {
                    const QPoint padding(image.center().x(),image.top()-gap/2);
                    const auto target=editor.cursorForPosition(padding);
                    CHECK(target.position()<=prefix.size() || target.position()>=offset);
                    click(editor.viewport(),padding);
                    CHECK(!editor.textCursor().hasSelection());
                }
                CHECK(editor.manuscriptText()==source);
            }
        }

    const QString floating="● (|,~) harbor.png ○";
    editor.loadText(floating+floating+"dock");
    editor.jumpTo(2*floating.size()+1,false);
    for (int percent : {0,25,200}) {
        scenario="stacked pictures";
        setGap(percent);
        const auto box=pinkRegion(editor.viewport());
        CHECK(box.height()==ship.height()*2+2*(percent/5));
    }
    editor.loadText(picture+"real text");
    setGap(0);
    const auto stop=caretAt(picture.size()+1);
    setGap(200);
    CHECK(stop==caretAt(picture.size()+1));
    scenario="narrow table cell";
    editor.resize(300,580);
    const int width=floating.size()+6;
    const QString table="┌"+QString(width,u'─')+"┬───────────┐\n│ "+floating+
                        "dock │ Elsewhere │\n└"+QString(width,u'─')+"┴───────────┘";
    editor.loadText(table);
    editor.jumpTo(table.indexOf("dock"),false);
    settle();
    CHECK(editor.tableAtCaret());
    const auto pixels=pinkRegion(editor.viewport());
    CHECK(!pixels.isEmpty());
    CHECK(caretAt(table.indexOf("dock")+1).top()>=pixels.bottom()+40);
    scenario="zoom and image spacing";
    editor.resize(530,600);
    editor.loadText(floating+"dock");
    setGap(25);
    editor.setViewFonts(QFont(body,24),QFont(fixed,12));
    settle();
    const auto zoomed=pinkRegion(editor.viewport());
    setGap(0);
    CHECK(qAbs(zoomed.top()-pinkRegion(editor.viewport()).top()-QFontMetrics(editor.font()).height()/4.)<=1);
    scenario="image dialog preview";
    auto preview=[&](qreal spacing) {
        InlineReferences::Reference reference;
        reference.kind=InlineReferences::Kind::Image;
        reference.address="harbor.png";
        reference.image.wrap=true;
        reference.image.position=InlineReferences::Placement::Center;
        QImage screen;
        QTimer::singleShot(60,[&] {
            auto *dialog=qobject_cast<QDialog *>(QApplication::activeModalWidget());
            CHECK(dialog);
            for (auto *part : dialog->findChildren<QWidget *>(QString(),Qt::FindDirectChildrenOnly))
                if (part->isVisible() && !pinkRegion(part).isEmpty()) screen=part->grab().toImage();
            dialog->reject();
        });
        CHECK(!ReferenceDialogs::image(&editor,path,editor.imageCache(),reference,spacing));
        CHECK(!screen.isNull());
        return screen;
    };
    const auto noSpace=preview(0);
    CHECK(noSpace!=preview(40));
    CHECK(editor.manuscriptText()==floating+"dock");
}

void markerBeforeRepaint()
{
    scenario="the viewport changes width before the next paint";
    ManuscriptEditor editor;
    editor.resize(750,520);
    editor.show();
    for (bool raw : {false,true}) {
        editor.setShowManuscriptMarkup(raw);
        settle();
        auto *marker=editor.viewport()->findChild<QLabel *>("endOfManuscript");
        CHECK(marker && marker->isVisible());
        for (int delta : {-14,14}) {
            const int before=editor.viewport()->width();
            editor.resize(editor.width()+delta,editor.height());
            CHECK(editor.viewport()->width()==before+delta);
            CHECK(2*marker->x()+marker->width()==editor.viewport()->width());
            settle();
        }
    }
}

void endMarker()
{
    ManuscriptEditor editor;
    editor.show();
    for (bool raw : {false,true}) for (int points : {8,15,22}) {
        editor.setViewFonts(QFont(body,points),QFont(fixed,points));
        for (const auto &text : {QString(), QString("One two.\n\n\n")}) {
            editor.loadText(text);
            editor.setShowManuscriptMarkup(raw);
            editor.jumpTo(0,false);
            for (int width : {780,520,358}) {
                scenario=QString("end marker, %1 points, %2 pixels, source %3").arg(points).arg(width).arg(raw);
                editor.resize(width,520);
                settle();
                auto *marker=editor.viewport()->findChild<QLabel *>("endOfManuscript");
                CHECK(marker && marker->isVisible());
                const auto *accessible=QAccessible::queryAccessibleInterface(marker);
                CHECK(accessible && accessible->text(QAccessible::Name)=="End of Manuscript");
                const auto runs=MarkerMeasurement(marker).runs();
                CHECK(!runs.isEmpty());
                bool caption=false;
                for (const auto &run : runs) {
                    if (run.text=="~End~of~Manuscript~") {
                        const qreal center=marker->x()+run.left+run.width/2.;
                        CHECK(qAbs(center-editor.viewport()->width()/2.)*marker->devicePixelRatioF()<=1.);
                        const auto floor=QFontInfo(QFontDatabase::systemFont(QFontDatabase::SmallestReadableFont)).pointSizeF();
                        CHECK(qAbs(run.font.pointSizeF()-qMax(floor,points*.85))<=.05);
                        caption=true;
                    } else {
                        CHECK(run.text==QString(run.text.length(),u'~'));
                        CHECK(qAbs(run.font.pointSizeF()-points)<=.05);
                    }
                }
                CHECK(caption);
                if (width==780) CHECK(runs.size()>=3);
                const auto last=editor.document()->findBlockByNumber(text.isEmpty()?0:2);
                CHECK(marker->y()>editor.cursorRect(QTextCursor(last)).bottom());
                CHECK(editor.manuscriptText()==text);
                CHECK(editor.document()->find("Manuscript").isNull());
                CHECK(editor.model().totalWords()==(text.isEmpty()?0:2));
                if (width==520 && points==15) {
                    const auto point=marker->geometry().center();
                    const auto before=editor.textCursor();
                    QTimer timer;
                    timer.setSingleShot(true);
                    QObject::connect(&timer,&QTimer::timeout,[] {
                        auto *popup=qobject_cast<QMenu *>(QApplication::activePopupWidget());
                        CHECK(popup);
                        popup->close();
                    });
                    timer.start(60);
                    QContextMenuEvent event(QContextMenuEvent::Mouse,point,editor.viewport()->mapToGlobal(point));
                    QApplication::sendEvent(editor.viewport(),&event);
                    if (timer.isActive()) {
                        timer.stop();
                        auto *popup=qobject_cast<QMenu *>(QApplication::activePopupWidget());
                        CHECK(popup);
                        popup->close();
                    }
                    settle();
                    CHECK(editor.manuscriptText()==text);
                    CHECK(editor.textCursor().position()==before.position());
                }
            }
            if (!text.isEmpty()) {
                key(&editor,Qt::Key_A,Qt::ControlModifier);
                key(&editor,Qt::Key_C,Qt::ControlModifier);
                CHECK(QApplication::clipboard()->text()==text);
            }
            editor.setShowManuscriptMarkup(false);
        }
    }
}

} // namespace

int main(int argc, char **argv)
{
#ifdef Q_OS_MACOS
    QApplication::setAttribute(Qt::AA_MacDontSwapCtrlAndMeta);
#endif
    QApplication app(argc, argv);
    QApplication::setCursorFlashTime(0);
    const auto pictureFont = testFont(Face::Body, {"DejaVu Sans", "Arial", "Segoe UI", "Helvetica", "Liberation Sans"});
    body = pictureFont.family();
    title = testFont(Face::Title, {"DejaVu Serif", "Times New Roman", "Georgia", "Charter", "Liberation Serif"}, body).family();
    fixed = testFont(Face::Fixed, {"DejaVu Sans Mono", "Menlo", "Consolas", "Courier New", "Liberation Mono"}).family();
    QTemporaryDir directory;
    CHECK(directory.isValid());
    pictureSpacing(directory, pictureFont);
    markerBeforeRepaint();
    endMarker();
    fontsAndSettings(directory);
    renderedTitles();
    fittedWidths();
    std::puts("Writing area, title faces and picture geometry passed.");
}
