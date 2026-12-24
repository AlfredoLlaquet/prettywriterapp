// Use native widgets, rendered pixels and accessible names. No application
// header, object model or layout helper enters the installed-package driver.

QString perform(const QJsonObject &, QWidget *);

QDir evidenceDirectory()
{
    return QDir(qEnvironmentVariable("PRETTYWRITER_TEST_DIRECTORY"));
}

QString measureArea(QPlainTextEdit *view, int limit, const QString &name)
{
    const auto visible = view->contentsRect();
    const auto area = view->viewport()->geometry();
    const int scroll = view->verticalScrollBar()->isVisible() ? view->verticalScrollBar()->width() : 0;
    const int available = visible.width() - scroll;
    const int expected = limit ? qMin(limit, available) : available;
    const int left = area.x() - visible.x();
    const int right = available - left - area.width();
    const QJsonObject geometry{{"available",available}, {"maximum",limit}, {"expectedWidth",expected},
        {"width",area.width()}, {"left",left}, {"right",right}, {"verticalScrollBar",scroll},
        {"scale",view->devicePixelRatioF()}, {"horizontalScrollBar",view->horizontalScrollBar()->isVisible()}};
    output(evidenceDirectory().filePath(name+"-area.json"), QJsonDocument(geometry).toJson());
    if (area.width()!=expected || qAbs(left-right)>1 || view->horizontalScrollBar()->isVisible())
        return "The writing area has the wrong width or margins.";
    return {};
}

QString measureEnd(QPlainTextEdit *view, const QString &name)
{
    auto *viewport = view->viewport();
    QWidget *marker = nullptr;
    for (auto *child : viewport->findChildren<QWidget *>()) {
        if (!child->isVisible()) continue;
        const auto *interface = QAccessible::queryAccessibleInterface(child);
        if (interface && interface->text(QAccessible::Name) == "End of Manuscript") marker = child;
    }
    if (!marker) return "The end marker has no accessible label.";
    const auto origin = marker->mapTo(viewport, QPoint());
    const auto ratio = viewport->devicePixelRatioF();
    const qreal expected = viewport->width() * ratio / 2;
    qreal actual = -1;
    int outsideTildes = 0;
    for (const auto &run : MarkerMeasurement(marker).runs()) {
        if (run.text == "~End~of~Manuscript~")
            actual = (origin.x() + run.left + run.width / 2.) * ratio;
        else if (run.text == QString(run.text.size(),u'~')) outsideTildes += run.text.size();
    }
    if (actual<0) return "The visible marker does not say ~End~of~Manuscript~.";
    const auto image = marker->grab().toImage();
    image.save(evidenceDirectory().filePath(name+"-label.png"));
    const QJsonObject observation{{"scale",ratio}, {"expectedCenter",expected}, {"measuredCenter",actual},
        {"label",rectangle(marker, viewport, marker->rect())}, {"viewWidth",viewport->width()},
        {"viewHeight",viewport->height()}, {"physicalWidth",image.width()}, {"outerTildes",outsideTildes}};
    output(evidenceDirectory().filePath(name+"-end.json"), QJsonDocument(observation).toJson());
    if (qAbs(expected - actual) > 1.) return "The end marker is more than one physical pixel off center.";
    if (origin.y() <= view->cursorRect().bottom() || origin.y()+marker->height() > viewport->height())
        return "The end marker overlaps a manuscript line or falls outside the viewport.";
    return {};
}

QRect picturePixels(const QImage &frame)
{
    int top = frame.height(), left = frame.width(), right = -1, bottom = -1;
    for (int y=0; y<frame.height(); ++y) {
        const auto *pixels = reinterpret_cast<const QRgb *>(frame.constScanLine(y));
        for (int x=0; x<frame.width(); ++x) {
            const auto color = pixels[x];
            if (qAbs(qRed(color)-239)>5 || qAbs(qGreen(color)-13)>5 || qAbs(qBlue(color)-137)>5) continue;
            top=qMin(top,y); bottom=qMax(bottom,y);
            left=qMin(left,x); right=qMax(right,x);
        }
    }
    return QRect(QPoint(left,top),QPoint(right,bottom));
}

QString interactWithPicture(QWidget *window, QPlainTextEdit *editor, const QJsonObject &step)
{
    auto *view = editor->viewport();
    const auto action = step["value"].toString();
    const auto frame = [view] { return view->grab().toImage().convertToFormat(QImage::Format_RGB32); };
    QRect pixels;
    QImage before;
    if (action != "insert") {
        if (!waitFor([&] {
            before = frame();
            pixels = picturePixels(before);
            return pixels.width() > 12 && pixels.height() > 12;
        },1500)) return "The pink test picture did not appear.";
    }
    const QPointF point = pixels.center() / view->devicePixelRatioF();
    const auto click = [&](QEvent::Type type) {
        QMouseEvent event(type,point,view->mapToGlobal(point),Qt::LeftButton,
                          type==QEvent::MouseButtonRelease ? Qt::NoButton : Qt::LeftButton, {});
        QApplication::sendEvent(view,&event);
    };
    if (action == "click") {
        click(QEvent::MouseButtonPress);
        click(QEvent::MouseButtonRelease);
        if (!step["outline"].toBool()) return {};
        QApplication::processEvents();
        const auto after = frame();
        const int tolerance = qCeil(view->devicePixelRatioF()*5);
        const auto area = pixels.adjusted(-tolerance,-tolerance,tolerance,tolerance).intersected(before.rect());
        QJsonArray changes;
        // A changed paragraph background is not a selection outline. Look
        // for long runs of changed pixels along both horizontal picture edges.
        for (int edge : {pixels.top(), pixels.bottom()}) {
            int most = 0;
            for (int y=qMax(area.top(),edge-tolerance); y<=qMin(area.bottom(),edge+tolerance); ++y) {
                int count = 0;
                for (int x=pixels.left(); x<=pixels.right(); ++x) {
                    const auto a = before.pixel(x,y), b = after.pixel(x,y);
                    if (qAbs(qRed(a)-qRed(b))+qAbs(qGreen(a)-qGreen(b))+qAbs(qBlue(a)-qBlue(b))>65)
                        ++count;
                }
                most=qMax(most,count);
            }
            changes.append(most);
        }
        const auto path = evidenceDirectory().filePath(step["capture"].toString());
        before.copy(area).save(path+"-before.png");
        after.copy(area).save(path+"-after.png");
        output(path+"-picture.json", QJsonDocument(QJsonObject{{"width",pixels.width()},
            {"height",pixels.height()}, {"top",pixels.top()}, {"left",pixels.left()},
            {"scale",view->devicePixelRatioF()}, {"changedEdgePixels",changes}}).toJson());
        for (const auto &count : changes)
            if (count.toInt() < pixels.width()/2) return "A selection outline is missing.";
        return {};
    }

    QTimer poll;
    QElapsedTimer opening;
    opening.start();
    QString problem="The picture dialog did not open.";
    QObject::connect(&poll,&QTimer::timeout,[&] {
        auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
        if (!dialog || !dialog->isVisible()) return;
        if (!dialogReady(dialog)) {
            if (opening.elapsed() < 9000) return;
            poll.stop();
            problem = "The picture dialog did not receive keyboard focus.";
            dialog->reject();
            return;
        }
        poll.stop();
        auto *source = dialog->findChild<QLineEdit *>("imageAddress");
        const auto choices = dialog->findChildren<QComboBox *>();
        if (!source || choices.size()!=3) {
            problem="The picture dialog lacks the address or the placement controls.";
            dialog->reject(); return;
        }
        if (action=="insert") {
            source->setText("CrumbWriter.jpg");
            for (auto *choice : choices) choice->setCurrentIndex(0);
        }
        dialog->grab().save(evidenceDirectory().filePath(action+"-dialog.png"));
        if (source->text()!="CrumbWriter.jpg" || choices[0]->currentText()!="Original size" ||
            choices[1]->currentText()!="Left" || choices[2]->currentText()!="On its own line") {
            problem="The dialog did not show the current picture settings.";
            dialog->reject(); return;
        }
        problem.clear();
        dialog->done(action=="insert" ? QDialog::Accepted : QDialog::Rejected);
    });
    poll.start(10);
    if (action=="insert") {
        const auto error=perform({{"action","menu"},{"value","Insert|Image…"}}, window);
        if (!error.isEmpty()) return error;
    } else {
        click(QEvent::MouseButtonDblClick);
        click(QEvent::MouseButtonRelease);
    }
    // The editor must regain focus on its own when the dialog closes.
    return problem;
}

QString captureSettingsTabs(QDialog *dialog, QTabWidget *tabs, const QString &prefix)
{
    const bool plasma = qEnvironmentVariable("XDG_CURRENT_DESKTOP") == "KDE";
    for (int tab=0; tab<tabs->count(); ++tab) {
        tabs->setCurrentIndex(tab);
        QApplication::processEvents();
        const QString name=evidenceDirectory().filePath(prefix+"-tab-"+QString::number(tab));
        dialog->grab().save(name+".png");
        if (!plasma) continue;
        // The window manager owns the title bar. Grabbing the dialog alone
        // omits it. Allow the compositor to present each new tab first.
        waitFor([] { return false; },350);
        if (QGuiApplication::platformName()=="xcb") {
            QProcess prop;
            prop.start("xprop", {"-id",QString::number(dialog->winId()),"_NET_WM_NAME"});
            if (!prop.waitForFinished(3000) || prop.exitCode()!=0) return "Cannot read the X11 Settings title.";
            output(name+"-title.txt",prop.readAllStandardOutput());
            if (!dialog->screen()->grabWindow(0).save(name+"-desktop.png"))
                return "Could not capture the Settings title bar on X11.";
        } else {
            auto env=QProcessEnvironment::systemEnvironment();
            env.insert("DISPLAY",qEnvironmentVariable("PRETTYWRITER_TEST_INPUT_DISPLAY"));
            env.insert("QT_QPA_PLATFORM","xcb");
            env.remove("WAYLAND_DISPLAY");
            env.remove("QT_QPA_GENERIC_PLUGINS");
            env.remove("WAYLAND_DEBUG");
            QProcess desktop;
            desktop.setProcessEnvironment(env);
            desktop.start(QDir(qEnvironmentVariable("PRETTYWRITER_TEST_DRIVER")).filePath("capture-desktop"),{name+"-desktop.png"});
            if (!desktop.waitForFinished(8000) || desktop.exitCode()!=0) return "Could not capture KWin's Wayland output.";
        }
    }
    return {};
}

QString areaPreferences(QWidget *window, QPlainTextEdit *view, const QString &mode)
{
    if (mode=="restart") key(view,Qt::Key_Comma,Qt::ControlModifier);
    else {
        auto error=perform({{"action","menu"},{"value","Settings|Settings…"}},window);
        if (!error.isEmpty()) return error;
    }
    QDialog *dialog = nullptr;
    if (!waitFor([&] { dialog=window->findChild<QDialog *>("preferencesDialog"); return dialog && dialog->isVisible(); }))
        return "Settings did not open.";
    if (dialog->windowTitle()!="Settings" || QGuiApplication::applicationDisplayName()!="Pretty Writer™")
        return "The Settings caption repeats the application name.";
    auto *tabs=dialog->findChild<QTabWidget *>();
    if (!tabs || tabs->count()!=5) return "One or more Settings tabs are missing.";
    const auto error=captureSettingsTabs(dialog,tabs,mode);
    if (!error.isEmpty()) return error;
    auto *width=dialog->findChild<QSpinBox *>("maximumWritingWidth");
    auto *spacing=dialog->findChild<QSpinBox *>("imageSpacingPercent");
    auto *title=dialog->findChild<QCheckBox *>("useTitleFont");
    auto *family=dialog->findChild<QFontComboBox *>("titleFontFamily");
    auto *buttons=dialog->findChild<QDialogButtonBox *>();
    if (!width || !spacing || !title || !family || !buttons)
        return "Settings lacks a writing width, picture spacing, title switch, family or button.";
    if (mode=="restart") {
        if (width->value()!=540 || spacing->value()!=200 || !title->isChecked()
            || family->currentFont().family()!="DejaVu Serif")
            return "The writing preferences did not survive restart.";
    } else {
        if (width->value()!=960 || width->minimum()!=0 || width->specialValueText()!="Full pane width" ||
            spacing->minimum()!=0 || spacing->maximum()!=200 || spacing->value()!=25 ||
            title->isChecked() || family->isEnabled())
            return "Incorrect defaults for the writing area, spacing or titles.";
        if (mode=="apply") {
            tabs->setCurrentIndex(0);
            width->setValue(540);
            spacing->setValue(200);
            tabs->setCurrentIndex(2);
            title->click();
            if (!family->isEnabled()) return "The title font chooser stayed disabled.";
            family->setCurrentFont(QFont("DejaVu Serif"));
            buttons->button(QDialogButtonBox::Apply)->click();
            tabs->setCurrentIndex(0);
            width->setValue(0);
            spacing->setValue(0);
            QApplication::processEvents();
            if (!measureArea(view,0,"preview").isEmpty()) return "The full pane preview did not appear.";
            tabs->setCurrentIndex(2);
            title->click();
            buttons->button(QDialogButtonBox::Cancel)->click();
        }
    }
    if (mode!="apply") dialog->close();
    returnToWriter(window, view);
    return {};
}

QString clickWrappedText(QPlainTextEdit *editor, int offset)
{
    // The sample's first paragraph contains no marks. Locate its letters
    // through the same public bounds a screen reader receives. Do not ask the
    // base class for a source-line caret in the separately drawn paragraph.
    auto *interface=QAccessible::queryAccessibleInterface(editor);
    auto *text=interface ? interface->textInterface() : nullptr;
    if (!text || text->text(offset,offset+1)!=editor->toPlainText().mid(offset,1))
        return "The wrapped word is missing from accessible text.";
    auto *view=editor->viewport();
    const auto rect=text->characterRect(offset);
    const auto point=view->mapFromGlobal(QPoint(rect.left(),rect.center().y()));
    if (rect.top()<=text->characterRect(0).top() || !view->rect().contains(point))
        return "The target word is not on a visible wrapped line.";
    for (auto type : {QEvent::MouseButtonPress,QEvent::MouseButtonRelease}) {
        QMouseEvent event(type,QPointF(point),QPointF(view->mapToGlobal(point)),Qt::LeftButton,
                          type==QEvent::MouseButtonPress ? Qt::LeftButton : Qt::NoButton,{});
        QApplication::sendEvent(view,&event);
    }
    return {};
}
