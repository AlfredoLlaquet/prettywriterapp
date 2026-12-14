// These checks run inside the installed executable through Qt's public widgets.
// They read the visible document and clipboard without using the editor's parser.
QString publicationHash(const QString &value)
{
    return QString::fromLatin1(QCryptographicHash::hash(value.toUtf8(),QCryptographicHash::Sha256).toHex());
}

QTextCharFormat displayedStyle(const QTextBlock &block, int offset, bool writing)
{
    QTextCursor at(block);
    at.setPosition(block.position()+offset+1);
    auto style=at.charFormat();
    if (writing) {
        for (const auto &range:block.layout()->formats())
            if (offset>=range.start && offset<range.start+range.length) style.merge(range.format);
    }
    return style;
}

QString checkReader(QTextDocument *document, QPlainTextEdit *writer, QTextBrowser *help, const QJsonObject &oracle,
                    QJsonArray &observations)
{
    const bool writing=writer!=nullptr;
    const auto paragraphs=oracle["paragraphs"].toArray();
    const auto links=oracle["links"].toArray();
    QHash<int,int> displayedLines;
    int visible=0;
    for (auto block=document->begin();block.isValid();block=block.next()) {
        if (!block.isVisible())continue;
        if (visible>=paragraphs.size()) return "Unexpected extra displayed paragraph.";
        const auto expected=paragraphs[visible].toObject();
        const int sourceLine=expected["sourceLine"].toInt();
        const QString kind=expected["kind"].toString();
        auto error=[&](const QString &message){return QString("%1 line %2 (%3): %4")
                    .arg(writing?"Writing View":"Help").arg(sourceLine+1).arg(kind,message);};
        if (writing && block.blockNumber()!=sourceLine) return error("Wrong source line is visible.");
        displayedLines.insert(sourceLine,block.blockNumber());
        if(writing) {
            QTextCursor at(block);writer->setTextCursor(at);writer->ensureCursorVisible();
            writer->cursorRect(at);QApplication::processEvents();
        }
        QString displayed;
        auto text=block.text();
        const bool title=kind=="main-title"||kind=="title-1";
        const bool literal=kind=="literal";
        if(!writing && block.blockFormat().headingLevel()!=(kind=="main-title"?1:kind=="title-1"?2:0))
            return error("Wrong heading level.");
        // Observe what the input method reads. Formatting signs consume no
        // offsets, while fixed-width examples retain every literal character.
        const auto visibleText=writing ? writer->inputMethodQuery(Qt::ImSurroundingText).toString() : text;
        bool headingStyle=false,fixed=false;
        for(int i=0;i<text.size();++i) {
            if (writing && text!=visibleText) {
                QTextCursor at(block);
                at.setPosition(block.position()+i+1);
                writer->setTextCursor(at);
                if (writer->inputMethodQuery(Qt::ImCursorPosition).toInt()<=displayed.size()) continue;
            }
            const auto style=displayedStyle(block,i,writing);
            QString address;
            for(const auto &entry:links) {
                const auto link=entry.toObject();
                const int first=link["start"].toInt();
                if(link["sourceLine"].toInt()==sourceLine && displayed.size()>=first &&
                    displayed.size()<first+link["length"].toInt()) address=link["address"].toString();
            }
            if(style.isImageFormat() || text[i]==QChar::ObjectReplacementCharacter)
                return error("Unexpected inline picture.");
            if(writing) {
                if(style.fontUnderline()!=!address.isEmpty())return error("A link is missing or unintended text is underlined.");
                if(!address.isEmpty() && (i==0 || !displayedStyle(block,i-1,true).fontUnderline())) {
                    QTextCursor position(block);position.setPosition(block.position()+i);writer->setTextCursor(position);
                    QApplication::processEvents();
                    auto *status=writer->window()->findChild<QLabel *>("documentStatus");
                    if (!status || !(status->text()=="Link · "+address || status->toolTip().contains(address)))
                        return error("The link points to the wrong destination.");
                }
            } else if(style.anchorHref()!=address)return error("Unexpected hyperlink destination.");
            if(!title && !literal && (style.fontWeight()>QFont::Medium || style.fontItalic()))
                return error("Unexpected emphasis in prose.");
            if(title && (style.fontPointSize()>document->defaultFont().pointSizeF() || style.fontWeight()>=QFont::Bold))
                headingStyle=true;
            if(literal && (style.font().fixedPitch() || QFontInfo(style.font()).fixedPitch()))fixed=true;
            displayed+=text[i];
        }
        if(displayed!=visibleText) return error("Input method offsets disagree with the visible words.");
        if(title && !headingStyle) return error("Title lacks heading styling.");
        if(literal && !displayed.isEmpty() && !fixed) return error("Example lacks a fixed-width font.");
        const auto digest=publicationHash(displayed);
        observations.append(QJsonObject{{"sourceLine",sourceLine},{"kind",kind},{"sha256",digest}});
        if(digest!=expected["sha256"].toString())return error("Displayed text differs: ["+displayed+"]");
        ++visible;
    }
    if(visible!=paragraphs.size())return "A displayed paragraph is missing.";
    const bool nativeCopy = qEnvironmentVariableIsSet("PRETTYWRITER_TEST_X11_COPY");
    if (nativeCopy && QGuiApplication::platformName() != "xcb")
        return "The X11 copy test opened on another display system.";
    const auto directory = QDir(qEnvironmentVariable("PRETTYWRITER_TEST_DIRECTORY"));
    const auto report = directory.filePath(writing ? "writing-view-copies.json" : "help-copies.json");
    QJsonArray copies;
    auto examples = oracle["examples"].toArray();
    // Independently specify the two single lines a writer can copy and paste
    // to start a block. The published examples also include sample programs.
    for (const int line : {123, 131}) {
        const auto opening = line == 123 ? QStringLiteral(" ━[JavaScript]") + QStringLiteral(" ━").repeated(43)
                                         : QStringLiteral(" ━[C++] ") + QStringLiteral(" ━").repeated(46);
        if (opening.toUcs4().size() != 100) return "Invalid expected opening in the publication test.";
        examples.append(QJsonObject{{"name", line == 123 ? "JavaScript opening" : "C++ opening"},
                                    {"openingLine", line - 1}, {"closingLine", line + 1},
                                    {"opening", opening}, {"bodySha256", publicationHash(opening)}});
    }
    for(const auto &entry:examples) {
        const auto example=entry.toObject();
        const int first=example["openingLine"].toInt()+1,last=example["closingLine"].toInt()-1;
        if(!displayedLines.contains(first)||!displayedLines.contains(last))return "The example has no displayed body.";
        const auto start=document->findBlockByNumber(displayedLines[first]);
        const auto end=document->findBlockByNumber(displayedLines[last]);
        QTextCursor selected(start);
        selected.setPosition(end.position()+end.length()-1,QTextCursor::KeepAnchor);
        if (writing) writer->setTextCursor(selected);
        else help->setTextCursor(selected);
        auto *clipboard = QApplication::clipboard();
        QString error;
        QString text;
        if (nativeCopy) {
            // On the isolated Plasma X11 desktop, give each copy a real
            // keyboard event and let Qt process the clipboard handoff.
            QWidget *target = writing ? static_cast<QWidget *>(writer) : help;
            if (!writing) help->setFocus();
            if (!waitFor([&] { return target->hasFocus(); }))
                return "The reference reader did not receive keyboard focus for Copy.";
            // Plasma can take ownership before xdotool exits. Read the
            // first clipboard update from this program, never an update
            // from the desktop's clipboard manager or a later shortcut.
            bool copied = false;
            QProcess keys;
            QObject::connect(clipboard, &QClipboard::dataChanged, &keys, [&] {
                if (copied || !clipboard->ownsClipboard()) return;
                copied = true;
                text = clipboard->text();
            });
            keys.start("xdotool", {"key", "--delay", "25", "ctrl+c"});
            if (!waitFor([&] { return keys.state() == QProcess::NotRunning && copied; }, 3000)
                || keys.exitStatus() != QProcess::NormalExit || keys.exitCode() != 0)
                error = "X11 did not complete Copy for " + example["name"].toString() + ".";
        } else {
            if (writing) writer->copy();
            else help->copy();
            text = clipboard->text();
        }
        const auto actual = publicationHash(text);
        if (example.contains("opening") && (text != example["opening"].toString() || text.toUcs4().size() != 100))
            error = QString("Expected [%1], copied [%2] (%3 code points).")
                .arg(example["opening"].toString(),text).arg(text.toUcs4().size());
        copies.append(QJsonObject{{"name", example["name"]}, {"nativeShortcut", nativeCopy},
                                  {"expected", example["bodySha256"]}, {"observed", actual},
                                  {"ownsClipboard", clipboard->ownsClipboard()},
                                  {"clipboardAfterShortcut", publicationHash(clipboard->text())}, {"error", error}});
        output(report, QJsonDocument(copies).toJson());
        if (!error.isEmpty()) return error;
        if(actual!=example["bodySha256"].toString())
            return QString("%1 copied the wrong characters for %2.").arg(writing?"Writing View":"Help",example["name"].toString());
    }
    return {};
}

QString inspectPublication(QWidget *window,QPlainTextEdit *view,const QJsonObject &step)
{
    QFile oracleFile(step["value"].toString()),bundled(":/help/Pretty-Text-Format.txt");
    if(!oracleFile.open(QIODevice::ReadOnly)||!bundled.open(QIODevice::ReadOnly))return "Cannot read the publication and expected paragraphs.";
    const auto oracle=QJsonDocument::fromJson(oracleFile.readAll()).object();
    const auto bytes=bundled.readAll();
    if(QString::fromLatin1(QCryptographicHash::hash(bytes,QCryptographicHash::Sha256).toHex())!=oracle["sourceSha256"].toString())
        return "The embedded reference differs from the publication.";
    const auto source=QString::fromUtf8(bytes);
    QStringList physical;
    for(auto b=view->document()->begin();b.isValid();b=b.next())physical.append(b.text());
    if(physical.join('\n')!=source)return "Opening the reference changed its source characters.";
    const QDir out(qEnvironmentVariable("PRETTYWRITER_TEST_DIRECTORY"));
    const auto saved=view->textCursor();
    QJsonArray writingReport,helpReport;
    auto error=checkReader(view->document(),view,nullptr,oracle,writingReport);
    output(out.filePath("writing-view-paragraphs.json"),QJsonDocument(writingReport).toJson());
    if(!error.isEmpty())return error;
    view->setTextCursor(saved);
    key(view,Qt::Key_F9,Qt::ControlModifier|Qt::ShiftModifier);
    for(auto b=view->document()->begin();b.isValid();b=b.next())if(!b.isVisible())return "A source line is hidden in Pretty Text.";
    key(view,Qt::Key_F9,Qt::ControlModifier|Qt::ShiftModifier);
    QAction *command=nullptr;
    for(auto *item:window->findChildren<QAction *>()) if(label(item->text())=="Pretty Text Format Specification")command=item;
    if(!command)return "The Help command is missing.";
    command->trigger();
    auto *dialog=window->findChild<QDialog *>("prettyTextReference");
    auto *reader=dialog?dialog->findChild<QTextBrowser *>():nullptr;
    if(!reader || !waitFor([&]{return reader->isVisible();}))return "The installed reference reader did not open.";
    error=checkReader(reader->document(),nullptr,reader,oracle,helpReport);
    output(out.filePath("help-paragraphs.json"),QJsonDocument(helpReport).toJson());
    if(!error.isEmpty())return error;
    auto *toggle=dialog->findChild<QCheckBox *>();
    if(!toggle)return "Help has no source toggle.";
    toggle->click();physical.clear();
    for(auto b=reader->document()->begin();b.isValid();b=b.next())physical.append(b.text());
    if(physical.join('\n')!=source)return "Help's source view differs from the published bytes.";
    dialog->close();window->activateWindow();view->setFocus();view->setTextCursor(saved);
    return {};
}

QString applyAllReplacements(QWidget *window, const QJsonObject &step)
{
    QWidget *panel = nullptr;
    for (auto *item : window->findChildren<QWidget *>("cw-search-panel"))
        if (item->isVisible()) { panel = item; break; }
    if (!panel) return "Find and Replace did not open.";
    auto *query = panel->findChild<QLineEdit *>("cw-find");
    auto *replacement = panel->findChild<QLineEdit *>("cw-replacement");
    auto *button = panel->findChild<QPushButton *>("cw-replace-all");
    if (!query || !replacement || !button || !query->isVisible() || !replacement->isVisible())
        return "Find and Replace did not open.";
    query->setText(step["value"].toString());
    replacement->setText(step["replacement"].toString());
    if (!waitFor([&] { return button->isEnabled(); })) return "The preview button is disabled.";
    button->click();
    if (!waitFor([&] { return button->isEnabled() && button->text().contains("Apply"); }))
        return "The replacement preview did not open.";
    button->click();
    key(query, Qt::Key_Escape);
    return {};
}

namespace Menus { QString palette(QWidget *, const QJsonObject &); }

QString cleanupReport(const QJsonObject &step,QWidget *window,QPlainTextEdit *view)
{
    const auto title=step["value"].toString();
    QString error="The cleanup report did not open.";
    QTimer inspect;
    inspect.setInterval(5);
    QObject::connect(&inspect,&QTimer::timeout,[&]{
        for(auto *item:QApplication::topLevelWidgets()) {
            auto *dialog=qobject_cast<QDialog *>(item);
            if(!dialog || !dialog->isVisible() || dialog->windowTitle()!=title)continue;
            inspect.stop();
            const auto buttons=dialog->findChildren<QPushButton *>();
            QStringList lines;
            if(auto *box=qobject_cast<QMessageBox *>(dialog)) {
                lines=(box->text()+"\n"+box->informativeText()).split('\n',Qt::SkipEmptyParts);
            } else {
                for(auto *wording:dialog->findChildren<QLabel *>()) if(!wording->text().isEmpty())
                    lines.append(wording->text().split('\n',Qt::SkipEmptyParts));
            }
            const auto expected=step["report"].toVariant().toStringList();
            if(lines!=expected)error="Unexpected cleanup summary: "+lines.join(" | ");
            else if(buttons.size()!=1 || label(buttons.first()->text())!="OK")error="Expected exactly one OK button.";
            else error.clear();
            output(QDir(qEnvironmentVariable("PRETTYWRITER_TEST_DIRECTORY")).filePath(
                "report-"+step["captureReport"].toString()+".json"),QJsonDocument(QJsonArray::fromStringList(lines)).toJson());
            dialog->grab().save(QDir(qEnvironmentVariable("PRETTYWRITER_TEST_DIRECTORY")).filePath(
                "report-"+step["captureReport"].toString()+".png"));
            const auto dismiss=step["dismiss"].toString();
            if(dismiss=="Enter")key(dialog,Qt::Key_Return);
            else if(dismiss=="Escape")key(dialog,Qt::Key_Escape);
            else if(!buttons.isEmpty())buttons.first()->click();
            else dialog->reject();
            return;
        }
    });
    inspect.start();
    if (step["palette"].toBool()) {
        const auto failure = Menus::palette(window,{{"value", title=="Expand Tabs to Spaces" ? "expandTabs" : "removeExtraSpaces"}});
        if (!failure.isEmpty()) return failure;
    } else if(step["shortcut"].toBool()) {
        key(view,Qt::Key_M,Qt::ControlModifier|Qt::ShiftModifier);
        const bool tabs=title=="Expand Tabs to Spaces";
        key(view,tabs?Qt::Key_T:Qt::Key_S,{},tabs?"t":"s");
    } else {
        auto *bar=window->findChild<QMenuBar *>("manuscriptMenuBar");
        QMenu *edit=nullptr;
        if(bar)for(auto *action:bar->actions())if(label(action->text())=="Edit")edit=action->menu();
        if(!edit)return "The Edit menu is missing.";
        QAction *selected=nullptr;
        for(auto *action:edit->actions())if(label(action->text())==title)selected=action;
        if(!selected)return "The Edit command is missing.";
        edit->popup(window->mapToGlobal(QPoint(12,30)));
        if(!waitFor([&]{return edit->isVisible();}))return "The Edit menu did not open.";
        edit->setActiveAction(selected);key(edit,Qt::Key_Return);
    }
    waitFor([&]{return !inspect.isActive();},900);
    return error;
}

// A proposed number is drawn separately from document text. Examine the actual
// pixels across the empty writing line beyond the ordinary insertion caret.
QString inspectNumberingPixels(QPlainTextEdit *editor, const QJsonObject &step)
{
    const auto line = editor->textCursor().block();
    if (!line.text().isEmpty()) return "The line intended for the numbering check contains text.";
    const auto row = editor->cursorRect(QTextCursor(line));
    const auto picture = editor->viewport()->grab().toImage();
    const auto scale = picture.devicePixelRatio();
    const int left = qCeil((row.left() + 3) * scale);
    const int right = qFloor((row.left() + 100) * scale);
    const int top = qCeil((row.top() + 1) * scale);
    const int bottom = qFloor((row.bottom() - 1) * scale);
    if (left < 0 || top < 0 || right >= picture.width() || bottom >= picture.height() || bottom <= top)
        return "The empty writing line is outside the captured viewport.";
    int ink = 0;
    for (int y = top; y <= bottom; ++y) {
        const auto paper = picture.pixel(right, y);
        for (int x = left; x < right; ++x) {
            const auto color = picture.pixel(x, y);
            const int difference = qAbs(qRed(color) - qRed(paper)) + qAbs(qGreen(color) - qGreen(paper))
                                 + qAbs(qBlue(color) - qBlue(paper));
            if (difference > 55) ++ink;
        }
    }
    const QDir directory(qEnvironmentVariable("PRETTYWRITER_TEST_DIRECTORY"));
    output(directory.filePath("numbering-pixels.json"), QJsonDocument(QJsonObject{
        {"left",left},{"right",right},{"top",top},{"bottom",bottom},{"inkPixels",ink},
        {"actualScale",scale},{"expectNumber",step["numberVisible"].toBool()}}).toJson());
    if (step["numberVisible"].toBool() && ink < 3) return "The ordinary list control has no visible number.";
    if (!step["numberVisible"].toBool() && ink != 0) return "The literal new line contains visible ink.";
    return {};
}

QString inspectBlockRule(const QJsonObject &step, QPlainTextEdit *editor)
{
    const int line=step["value"].toInt();
    auto body=editor->document()->findBlockByNumber(line);
    if(!body.isValid())return "The literal body line is missing.";
    QTextCursor at(body);editor->setTextCursor(at);editor->centerCursor();QApplication::processEvents();
    const auto firstRow=editor->cursorRect(at);
    const int wraps=body.layout()->lineCount();
    if(wraps<2)return "The long literal line did not wrap.";
    auto blank=body.next();
    if(!blank.isValid() || !blank.text().isEmpty() || !blank.isVisible())return "The literal blank line is missing.";
    const auto emptyRow=editor->cursorRect(QTextCursor(blank));
    const auto view=editor->viewport();
    const auto picture=view->grab().toImage();
    const auto scale=picture.devicePixelRatio();
    const int top=qMax(1,qCeil((firstRow.top()+2)*scale));
    const int bottom=qFloor((emptyRow.bottom()-1)*scale);
    const int firstVisible=editor->cursorForPosition(QPoint(2,2)).blockNumber();
    if(step["scrolled"].toBool() && firstVisible<2)return "The block did not scroll beyond its first body line.";
    if(bottom>=picture.height() || bottom-top<qRound(firstRow.height()*scale))return "The screenshot does not include both wrapped and empty rows.";
    auto distance=[](QRgb a,QRgb b){return qAbs(qRed(a)-qRed(b))+qAbs(qGreen(a)-qGreen(b))+qAbs(qBlue(a)-qBlue(b));};
    QList<int> strokes;
    for(int x=1;x<qMin(picture.width()-3,qRound(firstRow.left()*scale));++x) {
        int rows=0;
        for(int y=top;y<=bottom;++y) {
            const int d=qMax(2,qCeil(3*scale));
            if(x<d || x+d>=picture.width())continue;
            const auto ink=picture.pixel(x,y);
            if(distance(ink,picture.pixel(x-d,y))>=65 && distance(ink,picture.pixel(x+d,y))>=65)++rows;
        }
        if(rows==bottom-top+1)strokes.append(x);
    }
    const auto out=QDir(qEnvironmentVariable("PRETTYWRITER_TEST_DIRECTORY"));
    const auto tag=step["capture"].toString();
    output(out.filePath(tag+"-rule.json"),QJsonDocument(QJsonObject{{"sourceLine",line},{"deviceScale",scale},
        {"wrappedRows",wraps},{"firstPixelRow",top},{"lastPixelRow",bottom},{"firstInkColumn",strokes.value(0,-1)},
        {"inkColumns",strokes.size()},{"firstVisibleLine",firstVisible}}).toJson());
    if(strokes.isEmpty() || strokes.size()>qCeil(3*scale) || strokes.last()-strokes.first()+1!=strokes.size())
        return "The leading edge lacks one thin continuous rule through the wrapped and blank rows.";
    if(editor->overwriteMode() || editor->cursorWidth()>2)return "The insertion caret changed inside the block.";
    return {};
}
