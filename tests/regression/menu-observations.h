// The installed tests operate the public Qt controls. Each command must
// have the expected effect on the manuscript, even when its label is right.
namespace Menus {
QString commandId(const QTreeWidgetItem *item)
{
    return item ? item->data(0,Qt::UserRole).toString() : QString();
}

void record(QWidget *popup, const QString &name, const QJsonArray &items)
{
    if (name.isEmpty()) return;
    auto image = popup->grab();
    auto *screen = popup->screen();
    const auto available = screen->availableGeometry();
    const QJsonObject observation{{"items",items}, {"width",popup->width()}, {"height",popup->height()},
        {"screenWidth",available.width()}, {"screenHeight",available.height()},
        {"scale",popup->devicePixelRatioF()}, {"expectedPixelWidth",qRound(popup->width()*popup->devicePixelRatioF())},
        {"expectedPixelHeight",qRound(popup->height()*popup->devicePixelRatioF())},
        {"pixelWidth",image.width()}, {"pixelHeight",image.height()}};
    const auto base = evidenceDirectory().filePath(name);
    image.save(base+".png");
    output(base+".json",QJsonDocument(observation).toJson());
}

QString palette(QWidget *window, const QJsonObject &step)
{
    auto *view = editor(window);
    auto shortcut = step.value("shortcut").toString("Ctrl+Shift+P");
    if (shortcut == "Tools") {
        auto error = perform({{"action","menu"},{"value","Tools|Command Palette…"}},window);
        if (!error.isEmpty()) return error;
    } else {
        const auto sequence = QKeySequence::fromString(shortcut,QKeySequence::PortableText);
        for (int i=0; i<sequence.count(); ++i)
            key(view,sequence[i].key(),sequence[i].keyboardModifiers());
    }
    QDialog *dialog = nullptr;
    QLineEdit *search = nullptr;
    if (!waitFor([&] {
        dialog = window->findChild<QDialog *>("commandPalette");
        if (!dialog || !dialog->isVisible()) return false;
        search = dialog->findChild<QLineEdit *>("commandPaletteSearch");
        return search && search->hasFocus();
    })) return "The Command Palette did not open with focus in Search.";
    auto *results = dialog->findChild<QTreeWidget *>("commandPaletteResults");
    auto *viewLabel = dialog->findChild<QLabel *>("commandPaletteView");
    if (!results || !viewLabel || !viewLabel->isVisible() ||
        !viewLabel->text().contains(step["view"].toString("Writing View")))
        return "The results or current view are missing from the Command Palette.";
    const auto query = step["query"].toString();
    for (QChar letter : query) key(search,letter.toUpper().unicode(),{},QString(letter));
    if (search->text()!=query) return "The palette did not receive the complete query.";
    QApplication::processEvents();
    QJsonArray rows;
    auto *chosen = static_cast<QTreeWidgetItem *>(nullptr);
    QStringList ids;
    bool unavailable = false;
    for (int row = 0; row<results->topLevelItemCount(); ++row) {
        auto *item = results->topLevelItem(row);
        const auto id = commandId(item);
        const auto reason = item->data(0,Qt::UserRole+1).toString();
        if (id.isEmpty() || ids.contains(id)) return "Missing or duplicate command identifier: "+id;
        ids << id;
        if (!reason.isEmpty()) unavailable = true;
        else if (unavailable) return "The available command "+id+" follows an unavailable command.";
        if (id==step["value"].toString()) chosen=item;
        rows.append(QJsonObject{{"id",id},{"name",item->text(0)},{"path",item->text(1)},
            {"shortcuts",item->text(2)},{"reason",reason}});
    }
    record(dialog,step["reportName"].toString(),rows);
    if (step.contains("first") && ids.value(0)!=step["first"].toString())
        return "Unexpected first match: "+ids.value(0);
    for (const auto &match : step["matches"].toArray())
        if (!ids.contains(match.toString())) return "Missing match: "+match.toString();
    if (step["arrows"].toBool()) {
        if (ids.size()<2 || commandId(results->currentItem())!=ids[0]) return "No initial command.";
        key(search,Qt::Key_Down);
        if (commandId(results->currentItem())!=ids[1]) return "Down skipped the second match.";
        key(search,Qt::Key_Up);
        if (commandId(results->currentItem())!=ids[0]) return "Up failed to return to the first match.";
    }
    if (!step["value"].toString().isEmpty()) {
        if (!chosen) return "No palette row for "+step["value"].toString();
        if (step.contains("binding") && !chosen->text(2).contains(step["binding"].toString()))
            return "The palette shows different keys: "+chosen->text(2);
        if (step.contains("path") && !chosen->text(1).contains(step["path"].toString()))
            return "The palette shows a different menu location: "+chosen->text(1);
        results->setCurrentItem(chosen);
        results->scrollToItem(chosen);
        QApplication::processEvents();
        const auto reason = chosen->data(0,Qt::UserRole+1).toString();
        if (step["disabled"].toBool()) {
            auto *explanation = dialog->findChild<QLabel *>("commandPaletteReason");
            if (reason.isEmpty() || !explanation || !explanation->isVisible() || !explanation->text().contains(reason))
                return "The disabled command has no visible explanation.";
            key(search,Qt::Key_Return);
            QApplication::processEvents();
            if (!dialog->isVisible()) return "Enter accepted a disabled command.";
        } else if (!reason.isEmpty()) return "Unexpectedly disabled: "+reason;
    }
    QPointer<QDialog> open(dialog);
    if (!chosen || step["disabled"].toBool() || step["escape"].toBool()) key(search,Qt::Key_Escape);
    else if (step["doubleClick"].toBool()) {
        auto *viewport = results->viewport();
        const auto position = results->visualItemRect(chosen).center();
        if (results->itemAt(position)!=chosen) return "The selected command is not visible.";
        for (auto type : {QEvent::MouseButtonPress,QEvent::MouseButtonRelease,QEvent::MouseButtonDblClick,QEvent::MouseButtonRelease}) {
            if (!open || !open->isVisible()) break;
            QMouseEvent click(type,QPointF(position),QPointF(viewport->mapToGlobal(position)),
                Qt::LeftButton,type==QEvent::MouseButtonRelease ? Qt::NoButton : Qt::LeftButton,{});
            QApplication::sendEvent(viewport,&click);
        }
    } else key(search,Qt::Key_Return);
    if (!waitFor([&] { return !open || !open->isVisible(); })) return "The palette stayed open.";
    return {};
}

QString context(QWidget *window, const QJsonObject &step)
{
    auto *view = editor(window);
    auto *viewport = view->viewport();
    QPoint point = view->inputMethodQuery(Qt::ImCursorRectangle).toRect().center()-viewport->pos();
    if (step["point"].isString()) {
        const auto name = step["point"].toString();
        if (name=="picture") {
            QRect pixels;
            if (!waitFor([&] {
                pixels = picturePixels(viewport->grab().toImage().convertToFormat(QImage::Format_RGB32));
                return pixels.width()>12 && pixels.height()>12;
            })) return "The test picture is missing.";
            point = pixels.center()/viewport->devicePixelRatioF();
        } else if (name=="beyond") point = viewport->rect().bottomRight()-QPoint(30,12);
        else if (name=="remembered") point = view->property("recordedClick").toPoint();
    }
    if (!viewport->rect().contains(point)) return "The requested click is outside the viewport.";
    if (step["action"]=="remember-click") {
        view->setProperty("recordedClick",point);
        return {};
    }
    if (step.contains("paste")) QApplication::clipboard()->setText(step["paste"].toString());
    bool handled = false;
    QString error;
    QTimer poll;
    QObject::connect(&poll,&QTimer::timeout,[&] {
        auto *popup = qobject_cast<QMenu *>(QApplication::activePopupWidget());
        if (!popup || !popup->isVisible()) return;
        poll.stop();
        handled = true;
        QJsonArray items;
        QStringList ids;
        QAction *chosen = nullptr;
        for (auto *action : popup->actions()) {
            if (!action->isVisible() || action->isSeparator()) continue;
            const auto id = action->property("writerCommand").toString();
            ids << id;
            if (!id.isEmpty() && id==step["value"].toString()) chosen=action;
            items.append(QJsonObject{{"id",id},{"text",action->text()},{"enabled",action->isEnabled()}});
        }
        record(popup,step["reportName"].toString(),items);
        for (const auto &expected : step["include"].toArray())
            if (!ids.contains(expected.toString())) error="Missing right-click command: "+expected.toString();
        for (const auto &unexpected : step["exclude"].toArray())
            if (ids.contains(unexpected.toString())) error="Unexpected right-click command: "+unexpected.toString();
        if (step.contains("value") && !step["value"].toString().isEmpty() && !chosen)
            error="Cannot find right-click command "+step["value"].toString()+" in "+ids.join(", ");
        if (chosen && !chosen->isEnabled()) error="The requested right-click command is disabled.";
        if (chosen && step.contains("binding") && !chosen->text().contains(step["binding"].toString()))
            error="The right-click menu shows different keys: "+chosen->text();
        if (error.isEmpty() && chosen) {
            popup->setActiveAction(chosen);
            key(popup,Qt::Key_Return);
        } else key(popup,Qt::Key_Escape);
    });
    poll.start(12);
    if (step["keyboard"]=="Menu") key(view,Qt::Key_Menu);
    else if (step["keyboard"]=="Shift+F10") key(view,Qt::Key_F10,Qt::ShiftModifier);
    else {
        for (auto type : {QEvent::MouseButtonPress,QEvent::MouseButtonRelease}) {
            QMouseEvent event(type,QPointF(point),QPointF(viewport->mapToGlobal(point)),Qt::RightButton,
                type==QEvent::MouseButtonPress ? Qt::RightButton : Qt::NoButton,{});
            QApplication::sendEvent(viewport,&event);
        }
        QContextMenuEvent rightClick(QContextMenuEvent::Mouse,point,viewport->mapToGlobal(point));
        QApplication::sendEvent(viewport,&rightClick);
    }
    if (!waitFor([&] { return handled; })) return "No right-click menu opened.";
    return error;
}

QString run(const QJsonObject &step, QWidget *window)
{
    QString error;
    QTimer answer;
    const auto kind=step["dialog"].toString();
    bool responded=false;
    QElapsedTimer opening;
    if (!kind.isEmpty()) {
        QObject::connect(&answer,&QTimer::timeout,[&] {
            auto *dialog=qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!dialog || !dialog->isVisible() || dialog->objectName()=="commandPalette") return;
            // The context menu and dialog use separate native windows. The
            // compositor can expose the dialog after Qt reports it visible.
            if (!opening.isValid()) opening.start();
            const auto *surface = dialog->windowHandle();
            const auto *focus = QApplication::focusWidget();
            const bool ready = surface && surface->isExposed() && dialog->isActiveWindow()
                            && focus && focus->window() == dialog
                            && (kind != "link" || focus->objectName() == "linkAddress");
            if (!ready && opening.elapsed() < 5000) return;
            answer.stop();
            responded=true;
            if (!ready) {
                error = QString("The %1 dialog did not receive keyboard focus. Exposed %2, active %3, field %4.")
                        .arg(kind).arg(surface && surface->isExposed()).arg(dialog->isActiveWindow())
                        .arg(focus ? focus->objectName() : QStringLiteral("none"));
                dialog->reject();
                return;
            }
            if (kind=="link") {
                auto *words=dialog->findChild<QLineEdit *>("linkWords");
                auto *address=dialog->findChild<QLineEdit *>("linkAddress");
                if (!words || !address) error="No hyperlink controls.";
                else if (words->text()!=step["beforeWords"].toString() || address->text()!=step["beforeAddress"].toString())
                    error="Wrong link: "+words->text()+" at "+address->text();
                else {
                    if (step.contains("words")) words->setText(step["words"].toString());
                    address->setText(step["address"].toString());
                }
            } else if (kind=="image") {
                auto *address=dialog->findChild<QLineEdit *>("imageAddress");
                const auto choices=dialog->findChildren<QComboBox *>();
                if (!address || choices.size()!=3 || address->text()!="CrumbWriter.jpg" ||
                        choices[0]->currentText()!="Original size" || choices[1]->currentText()!="Left" ||
                        choices[2]->currentText()!="On its own line")
                    error="The picture dialog did not identify the clicked picture and its placement.";
                else {
                    choices[0]->setCurrentIndex(2);
                    choices[1]->setCurrentIndex(2);
                    choices[2]->setCurrentIndex(1);
                    for (auto *spin : dialog->findChildren<QSpinBox *>())
                        if (spin->suffix()=="%") spin->setValue(35);
                }
            } else if (kind=="block") {
                auto *languages=dialog->findChild<QListWidget *>();
                if (!languages || !languages->currentItem() || languages->currentItem()->text()!="Text")
                    error="The Text language was not selected.";
            } else error="Unknown test dialog: "+kind;
            if (error.isEmpty()) dialog->accept();
            else dialog->reject();
        });
        answer.start(15);
    }
    const auto result=step["action"]=="palette" ? palette(window,step) : context(window,step);
    if (!result.isEmpty()) return result;
    if (!kind.isEmpty() && !waitFor([&] { return responded; })) return "The expected dialog did not open.";
    return error;
}
}
