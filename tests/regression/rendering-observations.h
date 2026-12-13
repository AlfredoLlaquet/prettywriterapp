// The installed tests only use Qt's public widgets and their painted pixels.
// Each measurement lives beside the script, observed editing states and images.
namespace Rendering {
int distance(QRgb a, QRgb b)
{
    return qMax(qAbs(qRed(a)-qRed(b)), qMax(qAbs(qGreen(a)-qGreen(b)), qAbs(qBlue(a)-qBlue(b))));
}
double ratio(QRgb ink, QRgb paper)
{
    const double a = luminance(ink), b = luminance(paper);
    return (qMax(a,b)+.05)/(qMin(a,b)+.05);
}
QJsonArray bounds(QRect r)
{
    return {r.x(),r.y(),r.width(),r.height()};
}
QString color(QRgb pixel)
{
    return QColor::fromRgb(pixel).name();
}

struct Frame {
    QImage pixels;
    QRect caret;
    QRgb paper, ink;
};

Frame capture(QPlainTextEdit *editor, const QString &name)
{
    auto *view = editor->viewport();
    auto image = view->grab().toImage().convertToFormat(QImage::Format_RGB32);
    image.save(evidenceDirectory().filePath(name+".png"));
    const auto scale = image.devicePixelRatio();
    const auto pos = editor->inputMethodQuery(Qt::ImCursorRectangle).toRect().translated(-view->pos());
    const auto caret = QRectF(QPointF(pos.topLeft())*scale, QSizeF(pos.size())*scale).toAlignedRect();
    // Sample the dominant color behind the actual row, including its active
    // tint. A single corner pixel could belong to a frame, picture or rule.
    QHash<QRgb,int> frequencies;
    QRgb paper = 0;
    int peak = 0;
    for (int y=qMax(0,caret.center().y()-2); y<=qMin(image.height()-1,caret.center().y()+2); ++y)
        for (int x=0; x<image.width(); x+=2) {
            const auto pixel=image.pixel(x,y);
            const auto count=++frequencies[pixel];
            if (count>peak) { peak=count; paper=pixel; }
        }
    return {image,caret,paper,editor->palette().text().color().rgb()};
}

// A proposed list item gives an independent painted reference. No new item
// number exists in the source yet. The narrow strip at the right is the caret.
QRgb numberInk = 0, numberPaper = 0;
QString listNumber(QPlainTextEdit *editor)
{
    const auto frame=capture(editor,"proposed-list-number");
    const auto strip=QRect(0,frame.caret.top(),frame.caret.left()-1,frame.caret.height())
                     .intersected(frame.pixels.rect());
    int painted=0;
    numberPaper=numberInk=frame.paper;
    for (int y=strip.top(); y<=strip.bottom(); ++y)
        for (int x=strip.left(); x<=strip.right(); ++x) {
            const auto p=frame.pixels.pixel(x,y);
            if (distance(p,frame.paper)>18) ++painted;
            if (distance(p,frame.paper)>distance(numberInk,frame.paper)) numberInk=p;
        }
    output(evidenceDirectory().filePath("list.json"), QJsonDocument(QJsonObject{
        {"paintedPixels",painted}, {"ink",color(numberInk)}, {"paper",color(frame.paper)},
        {"contrast",ratio(numberInk,frame.paper)}, {"caret",bounds(frame.caret)}}).toJson());
    return painted<10 ? QStringLiteral("The proposed list number has no visible lettering.") : QString();
}

Frame preview;
QString measure(QPlainTextEdit *editor, const QJsonObject &step)
{
    const auto name=step["value"].toString();
    if (step["before"].toBool()) {
        preview=capture(editor,name+"-suggested");
        return {};
    }
    const auto final=capture(editor,name+"-accepted");
    if (preview.pixels.size()!=final.pixels.size()) return "The viewport changed size on acceptance.";
    // The caret moves from the end of the typed prefix to the end of the
    // accepted name. Mask only those two narrow strips. A changed line break
    // or an altered neighboring glyph must still be detected.
    const auto oldCaret=preview.caret.adjusted(-1,-2,1,2);
    const auto newCaret=final.caret.adjusted(-1,-2,1,2);
    QRect original, accepted;
    QHash<QRgb,int> colors;
    QRgb proposal=preview.paper;
    int strongest=0;
    for (int y=0;y<final.pixels.height();++y) {
        const auto *a=reinterpret_cast<const QRgb *>(preview.pixels.constScanLine(y));
        const auto *b=reinterpret_cast<const QRgb *>(final.pixels.constScanLine(y));
        for (int x=0;x<final.pixels.width();++x) {
            if (a[x]==b[x] || oldCaret.contains(x,y) || newCaret.contains(x,y)) continue;
            if (distance(b[x],final.ink)<=2) {
                const int votes=++colors[a[x]];
                if (votes>strongest) { strongest=votes; proposal=a[x]; }
            }
        }
    }
    const auto tone=distance(proposal,preview.paper);
    const auto normal=distance(final.ink,final.paper);
    int before=0, after=0, different=0;
    // Compare coverage, independent of the two ink colors. A few levels of
    // eight-bit rounding on anti-aliased edges need no positional tolerance.
    for (int y=0;y<final.pixels.height();++y) {
        const auto *a=reinterpret_cast<const QRgb *>(preview.pixels.constScanLine(y));
        const auto *b=reinterpret_cast<const QRgb *>(final.pixels.constScanLine(y));
        for (int x=0;x<final.pixels.width();++x) {
            if (distance(a[x],b[x])<=2 || oldCaret.contains(x,y) || newCaret.contains(x,y)) continue;
            const double proposed=double(distance(a[x],preview.paper))/qMax(1,tone);
            const double ordinary=double(distance(b[x],final.paper))/qMax(1,normal);
            if (proposed>.2) { original|=QRect(x,y,1,1); ++before; }
            if (ordinary>.2) { accepted|=QRect(x,y,1,1); ++after; }
            if (qAbs(proposed-ordinary)>.055) ++different;
        }
    }
    const auto suggestedRatio=ratio(proposal,preview.paper), ordinaryRatio=ratio(final.ink,final.paper);
    const auto target=qMax(ordinaryRatio>=6?4.5:1.,1+(ordinaryRatio-1)*2/3);
    const int dy=accepted.top()-original.top();
    // A fractional line height can make the two outward-rounded boxes
    // overlap by one physical pixel even on adjacent lines.
    const bool wrapped=final.caret.top()-preview.caret.top()>preview.caret.height()/2;
    const bool hasNumber=numberInk && numberPaper==preview.paper;
    const auto font=editor->font();
    const QJsonObject record{{"font",QFontInfo(font).family()}, {"points",font.pointSizeF()},
        {"scale",editor->devicePixelRatioF()}, {"units","physical pixels"}, {"suggestedBounds",bounds(original)},
        {"acceptedBounds",bounds(accepted)}, {"prefixCaret",bounds(preview.caret)}, {"acceptedCaret",bounds(final.caret)},
        {"expectedVerticalMovement",0}, {"verticalMovement",dy}, {"changedOutlinePixels",different},
        {"suggestedPixels",before}, {"acceptedPixels",after}, {"suggestedInk",color(proposal)},
        {"acceptedInk",color(final.ink)}, {"paper",color(preview.paper)}, {"contrast",suggestedRatio},
        {"ordinaryContrast",ordinaryRatio}, {"fallbackTarget",target}, {"endingWraps",wrapped},
        {"numberInk",color(numberInk)}, {"numberPaper",color(numberPaper)}, {"sameBackground",hasNumber},
        {"legacyLabel",editor->findChild<QLabel *>("synonymCompletionHint")!=nullptr}};
    output(evidenceDirectory().filePath(name+"-pixels.json"),QJsonDocument(record).toJson());
    if (step["incoming"].toBool()) return {};
    if (QFile::exists(":/help/hidden-syntax.ttf")) return "The installed application still embeds the hidden-mark font.";
    if (QFontInfo(font).family()!="Noto Serif" || font.pointSize()!=14) return "The requested 14-point Noto Serif is unavailable.";
    if (before<10 || after<10 || !strongest) return "The suggested or accepted ending has no visible letters.";
    if (dy || different || preview.paper!=final.paper) return "The painted outlines or positions changed on acceptance.";
    if (step["wrap"].toBool() && !wrapped) return "The test ending did not wrap.";
    if (step["samePaper"].toBool() && !hasNumber) return "The list and suggestion were drawn on different paper.";
    if (hasNumber && distance(proposal,numberInk)>3) return "The actual suggestion ink differs from the list number.";
    if (suggestedRatio>=ordinaryRatio || (ordinaryRatio>=6 && suggestedRatio<4.5)) return "The suggested ink has the wrong contrast.";
    if (step["fallback"].toBool() && qAbs(suggestedRatio-target)>.22) return "The fallback contrast missed its target.";
    return {};
}
QString accessible(QPlainTextEdit *editor,const QJsonObject &step)
{
    auto *interface=QAccessible::queryAccessibleInterface(editor);
    auto *reader=interface ? interface->textInterface() : nullptr;
    if (!reader || !interface->editableTextInterface()) return "The editor lacks a text accessibility interface.";
    const auto command=step["value"].toString();
    const auto expected=step["words"].toString();
    const int first=step["first"].toInt(), last=step["last"].toInt(first);
    if (reader->characterCount()!=expected.size() || reader->text(0,-1)!=expected ||
        interface->text(QAccessible::Value)!=expected)
        return QString("Expected accessible text [%1]. Received [%2].").arg(expected,reader->text(0,-1));
    if (command=="read") return {};
    if (command=="select") {
        reader->setSelection(0,first,last);
        int start=-1,end=-1;
        reader->selection(0,&start,&end);
        if (reader->selectionCount()!=1 || start!=qMin(first,last) || end!=qMax(first,last) ||
            reader->cursorPosition()!=last || editor->inputMethodQuery(Qt::ImCurrentSelection).toString()!=expected.mid(start,end-start))
            return "The selection reported to assistive technology or the input method differs from the visible letters.";
    } else if (command=="click") {
        const auto bounds=reader->characterRect(first);
        auto *view=editor->viewport();
        const auto point=QPoint(step["rtl"].toBool()?bounds.right():bounds.left(),bounds.center().y());
        if (bounds.isEmpty() || !view->rect().contains(view->mapFromGlobal(bounds.center())) ||
            reader->offsetAtPoint(bounds.center())!=first)
            return "The screen reader's character bounds do not point to the requested letter.";
        for (auto eventType:{QEvent::MouseButtonPress,QEvent::MouseButtonRelease}) {
            QMouseEvent mouse(eventType,view->mapFromGlobal(point),point,Qt::LeftButton,
                              eventType==QEvent::MouseButtonPress?Qt::LeftButton:Qt::NoButton,{});
            QApplication::sendEvent(view,&mouse);
        }
        if (reader->cursorPosition()!=first || editor->inputMethodQuery(Qt::ImCursorPosition).toInt()!=first)
            return "Mouse, input method and screen reader disagree on the position of the clicked letter.";
    } else return "Unknown accessible text operation.";
    return {};
}
} // namespace Rendering
