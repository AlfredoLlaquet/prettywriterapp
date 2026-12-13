// The installed driver observes public Qt widgets in the running editor.
// No editor headers or private application data are available here.
// Plasma may still be confirming the old size when the next resize
// arrives. Wait for an exposed window that has held its size across frames.
// If the old size came back, repeat the resize once. The caller still
// checks the requested width and the actual content of the window.
bool waitForWindowSize(QWidget *window, int width = 0)
{
    QElapsedTimer stable;
    stable.start();
    auto size = window->size();
    bool repeated = false;
    return waitFor([&] {
        auto *surface = window->windowHandle();
        if (!surface || !surface->isExposed() || window->size() != size) {
            size = window->size();
            stable.restart();
            return false;
        }
        if (width > 0 && size.width() != width) {
            if (!repeated && stable.elapsed() >= 120) {
                repeated = true;
                window->resize(width, size.height());
                stable.restart();
            }
            return false;
        }
        return stable.elapsed() >= 80;
    });
}

QJsonArray rectangle(const QWidget *child, const QWidget *window, const QRect &area)
{
    const auto topLeft = window->mapFromGlobal(child->mapToGlobal(area.topLeft()));
    return {topLeft.x(), topLeft.y(), area.width(), area.height()};
}

QLabel *visibleLabel(QWidget *window, const QString &name)
{
    for (auto *widget : window->findChildren<QLabel *>(name))
        if (widget->isVisibleTo(window)) return widget;
    return nullptr;
}

double luminance(QRgb color)
{
    const auto linear = [](int channel) {
        const double value = channel / 255.0;
        return value <= .04045 ? value / 12.92 : std::pow((value + .055) / 1.055, 2.4);
    };
    return .2126 * linear(qRed(color)) + .7152 * linear(qGreen(color)) + .0722 * linear(qBlue(color));
}

QJsonObject measuredLabel(QLabel *label, QWidget *window)
{
    if (!label || !label->isVisible() || label->visibleRegion().isEmpty()) return {};
    const auto image = label->grab().toImage().convertToFormat(QImage::Format_RGB32);
    double light = 0, dark = 1;
    int red = 0;
    for (int y = 0; y < image.height(); ++y) {
        const auto *pixels = reinterpret_cast<const QRgb *>(image.constScanLine(y));
        for (int x = 0; x < image.width(); ++x) {
            const auto pixel = pixels[x];
            const auto brightness = luminance(pixel);
            light = qMax(light, brightness);
            dark = qMin(dark, brightness);
            if (qRed(pixel) > qGreen(pixel) + 50 && qRed(pixel) > qBlue(pixel) + 50) ++red;
        }
    }
    return {{"bounds", rectangle(label, window, label->rect())}, {"text", label->text()},
            {"visibleWidth", label->visibleRegion().boundingRect().width()}, {"redPixels", red},
            {"pixelContrast", (light + .05) / (dark + .05)}};
}

QJsonObject inspectEditing(QWidget *window, QPlainTextEdit *view, const QJsonObject &expected)
{
    // QPlainTextEdit::cursorRect is not virtual. Ask the installed editor
    // where it tells the input method to put the candidate window.
    const auto caret = QFile::exists(":/help/hidden-syntax.ttf") ? view->cursorRect() :
        view->inputMethodQuery(Qt::ImCursorRectangle).toRect().translated(-view->viewport()->pos());
    const auto visible = view->viewport()->rect().intersects(caret);
    QJsonObject observation{{"caret",rectangle(view->viewport(),window,caret)},{"caretVisible",visible},
                            {"topLine",view->cursorForPosition(QPoint(2,2)).blockNumber()},
                            {"undo",view->document()->isUndoAvailable()},
                            {"redo",view->document()->isRedoAvailable()}};
    if (expected.contains("clipboard")) observation["clipboard"] = QApplication::clipboard()->text();
    if (expected.contains("navigationVisible")) {
        const auto *panel = window->findChild<QWidget *>("sidebar");
        if (panel) observation["navigationVisible"] = panel->isVisible();
    }
    if (expected.contains("synonymsVisible")) {
        const auto *panel = window->findChild<QWidget *>("synonymPanel");
        if (panel) observation["synonymsVisible"] = panel->isVisible();
    }
    if (expected.contains("blockStatus")) {
        auto *footer=visibleLabel(window,"documentStatus");
        const auto text=footer ? footer->text() : QString();
        observation["blockStatus"] = text.startsWith("Fixed-width block · ") ? text : QString();
    }
    if (expected.contains("status")) {
        const auto *footer = visibleLabel(window, "documentStatus");
        observation["status"] = footer ? footer->text() : QString();
    }
    if (expected.contains("prettyText")) {
        const auto *writing = window->findChild<QAction *>("writingView");
        const auto *source = window->findChild<QAction *>("prettyTextView");
        if (writing && source && writing->isChecked() != source->isChecked())
            observation["prettyText"] = source->isChecked();
    }
    if (expected.contains("windowWidth")) {
        observation["windowWidth"] = window->width();
        observation["windowHeight"] = window->height();
        observation["displayIndex"] = int(QGuiApplication::screens().indexOf(window->screen()));
        observation["displayName"] = window->screen()->name();
        observation["displayScale"] = window->devicePixelRatioF();
        observation["viewportScale"] = view->viewport()->devicePixelRatioF();
        observation["screenWidth"] = window->screen()->geometry().width();
        observation["screenHeight"] = window->screen()->geometry().height();
        observation["windowColor"] = window->palette().color(QPalette::Window).name();
        observation["qtVersion"] = qVersion();
    }
    if (expected.contains("wordCount")) {
        auto *count = visibleLabel(window, "wordCount");
        const auto measured = measuredLabel(count, window);
        observation["digits"] = measured;
        if (count && !measured.isEmpty()) {
            QTextDocument value;
            value.setHtml(count->text());
            const auto text = value.toPlainText().simplified();
            QTextCursor cursor(&value);
            cursor.movePosition(QTextCursor::End);
            cursor.movePosition(QTextCursor::PreviousCharacter, QTextCursor::KeepAnchor);
            const auto font = cursor.charFormat();
            observation["wordCount"] = text;
            observation["boldDigits"] = font.fontWeight() >= QFont::Bold;
            observation["redDigits"] = measured["redPixels"].toInt() >= 4;
            observation["wordCountVisible"] = measured["pixelContrast"].toDouble() >= 4.5;
        }
    }
    if (expected.contains("copyHint")) {
        auto *hint = visibleLabel(window, "copyHint");
        const auto measured = measuredLabel(hint, window);
        observation["hint"] = measured;
        observation["copyHint"] = hint ? hint->text() : QString();
        if (hint) {
            const QRect bounds(window->mapFromGlobal(hint->mapToGlobal(QPoint())), hint->size());
            const QRect cursor(window->mapFromGlobal(view->viewport()->mapToGlobal(caret.topLeft())), caret.size());
            observation["hintClear"] = window->rect().contains(bounds) && !bounds.intersects(cursor) &&
                hint->visibleRegion().boundingRect().width() == hint->width();
            observation["hintReadable"] = measured["pixelContrast"].toDouble() >= 4.5;
            observation["hintPassive"] = hint->focusPolicy() == Qt::NoFocus && hint->testAttribute(Qt::WA_TransparentForMouseEvents);
        }
    }
    if (expected.contains("destination")) {
        auto *footer = visibleLabel(window, "documentStatus");
        const auto measured = measuredLabel(footer, window);
        observation["footer"] = measured;
        if (footer) {
            auto *access = QAccessible::queryAccessibleInterface(footer);
            const QString full = access ? access->text(QAccessible::Name) + access->text(QAccessible::Description) : QString();
            const auto destination = expected["destination"].toString();
            observation["destination"] = full.contains(destination) && footer->toolTip().contains(destination)
                ? destination : QString();
            observation["linkShortened"] = footer->text().startsWith(QStringLiteral("Link · ")) &&
                !footer->text().contains(destination);
            observation["statusReadable"] = measured["pixelContrast"].toDouble() >= 4.5;
        }
    }
    return observation;
}

// Qt ignores the initial press on some popup menus until it sees the
// pointer travel. Send that motion as well as a press and a release.
QString clickViewItem(QMenu *popup, QAction *action)
{
    const auto center = popup->actionGeometry(action).center();
    if (popup->actionAt(center) != action) return "The selected view has no visible menu item.";
    int calls = 0;
    const auto connection = QObject::connect(action, &QAction::triggered, [&] { ++calls; });
    for (int distance = 18; distance >= 0; --distance) {
        const auto local = center - QPoint(distance, 0);
        QMouseEvent moved(QEvent::MouseMove, QPointF(local), QPointF(popup->mapToGlobal(local)),
                          Qt::NoButton, Qt::NoButton, {});
        QApplication::sendEvent(popup, &moved);
    }
    for (auto event : {QEvent::MouseButtonPress, QEvent::MouseButtonRelease}) {
        QMouseEvent click(event,QPointF(center),QPointF(popup->mapToGlobal(center)),Qt::LeftButton,
                          event == QEvent::MouseButtonPress ? Qt::LeftButton : Qt::NoButton,{});
        QApplication::sendEvent(popup,&click);
    }
    QObject::disconnect(connection);
    return calls == 1 ? QString() : QStringLiteral("The view command ran %1 times.").arg(calls);
}

// The script uses an explicit range for lengthy fixtures. All changes to the
// document itself go through the running application's normal controls.
QString editingAction(const QJsonObject &step, QWidget *window, QPlainTextEdit *view)
{
    const auto name = step.value("action").toString();
    if (name == "menu-order") {
        QWidget *owner = window->findChild<QMenuBar *>("manuscriptMenuBar");
        if (!owner) return "The manuscript menu bar is missing.";
        const auto path = step["value"].toString();
        for (const auto &part : path.split('|', Qt::SkipEmptyParts)) {
            QMenu *menu = nullptr;
            for (auto *action : owner->actions())
                if (label(action->text()) == part) menu = action->menu();
            if (!menu) return "Cannot find submenu " + path;
            owner = menu;
        }
        auto *menu = qobject_cast<QMenu *>(owner);
        if (menu) {
            menu->popup(window->mapToGlobal(QPoint(12,30)));
            if (!waitFor([&] { return menu->isVisible(); })) return "Menu did not open.";
        }
        QStringList items;
        for (auto *item : owner->actions())
            if (item->isVisible() && !item->isSeparator()) items << label(item->text());
        const auto wanted = step["items"].toVariant().toStringList();
        if (menu) {
            menu->grab().save(QDir(QString::fromUtf8(qgetenv("PRETTYWRITER_TEST_DIRECTORY")))
                              .filePath("menu-" + wanted.first() + ".png"));
            key(menu,Qt::Key_Escape);
        }
        const int start = int(items.indexOf(wanted.first()));
        if (start < 0 || items.mid(start,wanted.size()) != wanted)
            return "Unexpected menu order in " + path + ". Observed " + items.join(", ");
    } else if (name == "checked-view") {
        const auto *chosen = window->findChild<QAction *>(step["value"].toString());
        if (!chosen || !chosen->isChecked()) return "The current destination is not checked.";
        for (auto *menu : window->findChildren<QMenu *>())
            for (auto *action : menu->actions())
                if (action == chosen) {
                    menu->popup(window->mapToGlobal(QPoint(12,30)));
                    if (!waitFor([&] { return menu->isVisible(); })) return "The view menu did not open.";
                    return clickViewItem(menu,action);
                }
        return "Cannot find the checked destination in the menus.";
    } else if (name == "inspect-link") {
        QString error = "The hyperlink dialog did not open.";
        QTimer poll;
        QObject::connect(&poll, &QTimer::timeout, [&] {
            auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!dialog || !dialog->isVisible()) return;
            poll.stop();
            auto *words = dialog->findChild<QLineEdit *>("linkWords");
            auto *destination = dialog->findChild<QLineEdit *>("linkAddress");
            if (!words || !destination) error = "The hyperlink fields are missing.";
            else if (words->text() != step["value"].toString() || destination->text() != step["address"].toString())
                error = "Wrong hyperlink target. Observed " + words->text() + " at " + destination->text();
            else if (words->isReadOnly()) error = "Cannot edit the link text.";
            else error.clear();
            dialog->grab().save(QDir(QString::fromUtf8(qgetenv("PRETTYWRITER_TEST_DIRECTORY"))).filePath("hyperlink.png"));
            dialog->reject();
        });
        poll.start(10);
        key(view, Qt::Key_J, Qt::ControlModifier);
        // Restore desktop activation after the modal window closes. The
        // editor itself must still be the manuscript window’s focus widget.
        window->activateWindow();
        return error;
    } else if (name == "move-to-display") {
        const auto screens = QGuiApplication::screens();
        const int index = step["value"].toInt();
        if (index < 0 || index >= screens.size()) return "The requested display is unavailable.";
        auto *screen = screens.at(index);
        window->setScreen(screen);
        window->setGeometry(QRect(screen->geometry().topLeft() + QPoint(30,30),
                                  QSize(step["width"].toInt(), 820)));
        window->show();
        window->activateWindow();
    } else if (name == "resize") {
        const int width = step["value"].toInt();
        // Hold the requested tile until the end of this scenario. A free
        // resize on Plasma X11 can turn 1,125 physical pixels into 1,124.
        if (step["tiled"].toBool()) window->setFixedWidth(width);
        window->resize(width, 660);
        if (step["settle"].toBool() && !waitForWindowSize(window, width))
            return QString("Requested a width of %1. The window measured %2.").arg(width).arg(window->width());
    } else if (name == "position") {
        const int position = step["value"].toInt();
        QTextCursor cursor(view->document());
        cursor.setPosition(step["anchor"].toInt(position));
        cursor.setPosition(position, QTextCursor::KeepAnchor);
        view->setTextCursor(cursor);
        view->ensureCursorVisible();
    } else if (name == "search") {
        auto *field = qobject_cast<QLineEdit *>(QApplication::focusWidget());
        if (!field || field->objectName() != "cw-find") return "The search field did not receive focus.";
        field->selectAll();
        for (const auto letter : step["value"].toString()) key(field, letter.toUpper().unicode(), {}, QString(letter));
        if (step["regularExpression"].toBool()) key(field, Qt::Key_Return);
        if (!waitFor([&] { return view->textCursor().selectedText() == step["match"].toString(); }))
            return "The search did not select the expected match.";
    } else if (name == "end-search") {
        auto *field = qobject_cast<QLineEdit *>(QApplication::focusWidget());
        if (!field || field->objectName() != "cw-find") return "The search field lost focus.";
        key(field, Qt::Key_Escape);
    } else if (name == "copy") {
        const auto before = view->textCursor();
        const int scroll = view->verticalScrollBar()->value();
        auto *board = QApplication::clipboard();
        const bool primary = board->supportsSelection();
        const auto selected = primary ? board->text(QClipboard::Selection) : QString();
        const auto sequence = QKeySequence::fromString(step["value"].toString(), QKeySequence::PortableText);
        if (sequence.count() != 1) return "Expected one copy shortcut.";
        key(view,sequence[0].key(),sequence[0].keyboardModifiers());
        if (view->textCursor().position() != before.position() || view->textCursor().anchor() != before.anchor())
            return "Copy moved the caret or changed the selection.";
        if (!view->hasFocus() || view->verticalScrollBar()->value() != scroll)
            return "Copy changed the keyboard focus or moved the page.";
        if (primary && board->text(QClipboard::Selection) != selected)
            return "Copy changed the primary selection.";
    } else return "Unknown editing action: " + name;
    return {};
}
