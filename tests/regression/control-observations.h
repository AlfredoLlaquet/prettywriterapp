// Exercise the installed controls. Capture their visible pixels before reading
// the palette or any description provided to accessibility clients.
namespace Controls {
using namespace Rendering;
QString measureLink(QWidget *window, QToolButton *button, const QString &state, bool incoming)
{
    const auto image=window->grab(button->geometry()).toImage().convertToFormat(QImage::Format_RGB32);
    image.save(evidenceDirectory().filePath("footer-"+state+".png"));
    const auto scale=image.devicePixelRatio();
    const auto paper=image.pixel(0,0);
    const int inset=qRound(3*scale);
    const bool focus=state.endsWith("focus");
    const bool hover=state.endsWith("hover");
    // Omit the border and the underline when measuring the actual letters.
    QRect letters;
    QRgb ink=paper;
    int painted=0, underline=0, frame=0;
    for (int y=0;y<image.height();++y) {
        int count=0;
        for (int x=inset;x<image.width()-inset;++x) {
            const auto pixel=image.pixel(x,y);
            if (distance(pixel,paper)>18) ++count;
        }
        if (y<inset || y>=image.height()-inset) { frame=qMax(frame,count); continue; }
        if (count>image.width()*.72) { underline=qMax(underline,count); continue; }
        for (int x=inset;x<image.width()-inset;++x) {
            const auto pixel=image.pixel(x,y);
            if (distance(pixel,paper)<=18) continue;
            letters|=QRect(x,y,1,1);
            ++painted;
            if (ratio(pixel,paper)>ratio(ink,paper)) ink=pixel;
        }
    }
    const auto palette=window->palette();
    const auto preferred=palette.windowText().color();
    QString label;
    // The paint recorder handles text. Check the underline and focus
    // rectangle directly in the pixels, including their effect on legibility.
    if (hover || focus) label=button->text();
    else for (const auto &run:MarkerMeasurement(button).runs()) label+=run.text;
    const auto report=QJsonObject{{"painted",label},{"visible",button->isVisible()},
        {"letterBounds",bounds(letters)},{"letterPixels",painted},{"underline",underline},
        {"focusBorder",frame},{"ink",color(ink)},{"paper",color(paper)},{"requiredContrast",4.5},
        {"contrast",ratio(ink,paper)},{"preferred",preferred.name()},{"keyboardFocus",button->hasFocus()}};
    output(evidenceDirectory().filePath("footer-"+state+".json"),QJsonDocument(report).toJson());
    if (incoming) return {};
    if (label!=QStringLiteral("Read Alfredo Llaquet-Alsina’s Crumbs at TheCrumbs.org") ||
        letters.width()<image.width()*.85 || painted<100 || letters.left()<=inset ||
        letters.right()>=image.width()-inset-1) return "The footer did not paint the entire label.";
    if (paper!=palette.window().color().rgb() || ratio(ink,paper)<4.5)
        return "The painted letters do not have 4.5 to 1 contrast on the footer.";
    if (preferred.alpha()==255 && ratio(preferred.rgb(),paper)>=4.5 && distance(preferred.rgb(),ink)>3)
        return "The link does not match the other status bar text.";
    if (bool(underline)!=hover || button->hasFocus()!=focus || (frame>image.width()*.8)!=focus)
        return "The link's underline or keyboard focus border is missing or misplaced.";
    return {};
}

QString footer(QWidget *window,QPlainTextEdit *editor,const QJsonObject &step)
{
    auto *button=window->findChild<QToolButton *>("crumbsWebsite");
    const auto state=step["value"].toString();
    if (!button) return "The Crumbs website button is absent.";
    if (state=="hidden") return waitFor([&]{return !button->isVisible();}) ? QString() :
                                "The link did not yield space to the movement command or narrow window.";
    if (!waitFor([&]{return button->isVisible() && button->visibleRegion().contains(button->rect());}))
        return "The footer link is hidden or clipped.";
    if (state=="palette") {
        auto palette=QApplication::palette();
        const QColor background("#151925");
        palette.setColor(QPalette::Window,background);
        palette.setColor(QPalette::Link,background);
        palette.setColor(QPalette::WindowText,Qt::white);
        QApplication::setPalette(palette);
        if (!waitFor([&]{return window->palette().window().color()==background;}))
            return "Follow desktop did not receive the changed system palette.";
        return {};
    }
    if (state=="activate") {
        // Record the URL Qt would hand to the browser. No network request.
        QTextBrowser receiver;
        QList<QUrl> targets;
        QObject::connect(&receiver,&QTextBrowser::sourceChanged,[&](const QUrl &url){targets<<url;});
        QDesktopServices::setUrlHandler("https",&receiver,"sourceChanged");
        const auto center=button->rect().center();
        const auto global=button->mapToGlobal(center);
        QMouseEvent down(QEvent::MouseButtonPress,center,global,Qt::LeftButton,Qt::LeftButton,{});
        QMouseEvent up(QEvent::MouseButtonRelease,center,global,Qt::LeftButton,Qt::NoButton,{});
        QApplication::sendEvent(button,&down);
        QApplication::sendEvent(button,&up);
        button->setFocus(Qt::TabFocusReason);
        key(button,Qt::Key_Space);
        key(button,Qt::Key_Return);
        key(button,Qt::Key_Enter);
        QDesktopServices::unsetUrlHandler("https");
        returnToWriter(window,editor);
        if (targets!=QList<QUrl>(4,QUrl("https://www.thecrumbs.org/")))
            return "Click, Space, Return and Enter did not all open the Crumbs website.";
        return {};
    }
    button->setAttribute(Qt::WA_UnderMouse,state.endsWith("hover"));
    if (state.endsWith("focus")) button->setFocus(Qt::TabFocusReason);
    const auto error=measureLink(window,button,state,step["incoming"].toBool());
    button->setAttribute(Qt::WA_UnderMouse,false);
    returnToWriter(window,editor);
    return error;
}

QString logo(QWidget *view, QRect box, const QString &name)
{
    if (!view->rect().contains(box) || box.size()!=QSize(150,150))
        return "The logo is clipped or no longer 150 logical pixels square.";
    const auto point=box.center();
    QHelpEvent hover(QEvent::ToolTip,point,view->mapToGlobal(point));
    QApplication::sendEvent(view,&hover);
    if (!view->toolTip().isEmpty() || QToolTip::isVisible()) return "The decoration has a tooltip.";
    const auto image=view->grab(box).toImage();
    image.save(evidenceDirectory().filePath(name+"-logo.png"));
    const auto scaled=image.scaled(150,150,Qt::IgnoreAspectRatio,Qt::SmoothTransformation);
    const auto expected=QImage(":/help/prettywriter-mascot.png").scaled(150,150,Qt::IgnoreAspectRatio,Qt::SmoothTransformation);
    // Compare the opaque regions with the original PNG independently of the
    // theme. Count both letters of the small trademark separately.
    int matches=0,opaque=0,first=0,second=0;
    for (int y=0;y<150;++y)
        for (int x=0;x<150;++x) {
            const auto ref=expected.pixel(x,y);
            if (qAlpha(ref)<240) continue;
            ++opaque;
            if (distance(scaled.pixel(x,y),ref)>60) continue;
            ++matches;
            if (y>=19 && y<=30 && x>=120 && x<140) {
                if (x<129) ++first;
                else ++second;
            }
        }
    output(evidenceDirectory().filePath(name+"-logo.json"),QJsonDocument(QJsonObject{
        {"logicalBounds",bounds(box)},{"scale",image.devicePixelRatio()},
        {"matchingPixels",matches},{"opaquePixels",opaque},{"matchingT",first},{"matchingM",second}}).toJson());
    if (opaque<3000 || matches<opaque*.9 || first<12 || second<15)
        return "The decoration or its trademark differs from the original artwork.";
    return {};
}

QString about(QDialog *dialog,const QString &name,bool narrow)
{
    auto *header=dialog->findChild<QWidget *>("aboutHeader");
    auto *title=dialog->findChild<QLabel *>("aboutTitle");
    auto *badge=dialog->findChild<QPushButton *>("bsdFirstBadge");
    auto *creator=dialog->findChild<QLabel *>("aboutCreator");
    auto *implementation=dialog->findChild<QLabel *>("aboutImplementation");
    auto *notice=dialog->findChild<QPlainTextEdit *>("aboutProductNotices");
    auto *buttons=dialog->findChild<QDialogButtonBox *>();
    if (!header || !title || !badge || !creator || !implementation || !notice || !buttons)
        return "About is missing the title, badge, individual credits, notices or buttons.";
    const QRect box(header->width()-150,narrow?title->height()+8:0,150,150);
    if (!title->text().startsWith("Pretty Writer™ ") || !creator->text().contains("Alfredo Llaquet-Alsina") ||
        title->geometry().intersects(box) || badge->geometry().intersects(box) ||
        !header->rect().contains(title->geometry()) || !header->rect().contains(badge->geometry()) ||
        header->geometry().bottom()>=creator->y() || creator->geometry().bottom()>=implementation->y() ||
        notice->height()<notice->fontMetrics().lineSpacing()*4 || !dialog->rect().contains(buttons->geometry()))
        return "About overlaps the title, badge, credits, notices or buttons.";
    auto *accessible=QAccessible::queryAccessibleInterface(header);
    if (!accessible || accessible->childCount()!=2 || !accessible->text(QAccessible::Name).isEmpty())
        return "The decorative image changed the spoken title or added an accessibility control.";
    return logo(header,box,name);
}

QString help(QDialog *dialog,const QString &name)
{
    auto *reader=dialog->findChild<QTextBrowser *>();
    if (!reader) return "The offline Help reader is absent.";
    auto *document=reader->document();
    auto *layout=document->documentLayout();
    QRectF box;
    for (auto *frame:document->rootFrame()->childFrames())
        if (frame->frameFormat().position()==QTextFrameFormat::FloatRight) {
            box=layout->frameBoundingRect(frame);
            break;
        }
    if (box.isEmpty() || box.y()>10 || qAbs(box.right()-reader->viewport()->width())>10)
        return "The introduction does not float the logo at its upper right.";
    bool decorative=false;
    int beside=0;
    for (auto block=document->begin();block.isValid();block=block.next()) {
        const auto area=layout->blockBoundingRect(block);
        if (area.top()>=box.bottom()) break;
        for (auto it=block.begin(); !it.atEnd(); ++it) {
            const auto format=it.fragment().charFormat().toImageFormat();
            if (format.name()=="qrc:/help/prettywriter-mascot.png")
                decorative=format.toolTip().isEmpty() && format.stringProperty(QTextFormat::ImageAltText).isEmpty() &&
                           !format.isAnchor();
        }
        for (int i=0;i<block.layout()->lineCount();++i) {
            const auto line=block.layout()->lineAt(i).naturalTextRect().translated(area.topLeft());
            if (line.top()>=box.bottom() || line.isEmpty()) continue;
            ++beside;
            if (line.right()>box.left()+1) return "Introductory text overlaps the floating logo.";
        }
    }
    if (!beside || !decorative || reader->toPlainText().contains("Project mascot"))
        return "The introduction has a caption, named decoration or no text next to the logo.";
    return logo(reader->viewport(),box.toRect(),name);
}

QString inspectDialog(QWidget *window,QPlainTextEdit *editor,const QJsonObject &step)
{
    const auto name=step["value"].toString();
    const bool isAbout=name=="about";
    const auto id=isAbout?"aboutDialog":"helpBrowser";
    for (auto *action:window->findChildren<QAction *>()) {
        if (isAbout ? action->menuRole()==QAction::AboutRole : action->text()=="Pretty Writer™ Help") {
            action->trigger();
            break;
        }
    }
    QDialog *dialog=nullptr;
    if (!waitFor([&]{dialog=window->findChild<QDialog *>(id);return dialog && dialog->isVisible();}))
        return "The requested Help dialog did not open.";
    if (!waitForWindowSize(dialog)) return "The dialog did not finish opening.";
    QString error;
    for (bool narrow:{false,true}) {
        if (narrow) {
            const int wide = dialog->width();
            const int minimum = qMax(dialog->minimumWidth(), dialog->minimumSizeHint().width());
            // Keep the dialog at its own minimum width even on a desktop
            // that automatically tiles new windows. Let the height adapt.
            dialog->setFixedWidth(minimum);
            if (minimum <= 0 || minimum >= wide || !waitForWindowSize(dialog, minimum))
                return "The dialog did not reach a stable narrow size.";
        }
        const auto sample=name+(narrow?"-narrow":"-normal");
        dialog->grab().save(evidenceDirectory().filePath(sample+".png"));
        error=isAbout?about(dialog,sample,narrow):help(dialog,sample);
        if (!error.isEmpty()) break;
    }
    dialog->close();
    returnToWriter(window,editor);
    if (!waitForWindowSize(window)) return "The manuscript window did not settle after closing the dialog.";
    if (step["incoming"].toBool()) {
        output(evidenceDirectory().filePath(name+"-comparison.json"),QJsonDocument(QJsonObject{{"difference",error}}).toJson());
        return error.isEmpty() ? QStringLiteral("Project 4 unexpectedly displayed the new logo.") : QString();
    }
    return error;
}
} // namespace Controls
