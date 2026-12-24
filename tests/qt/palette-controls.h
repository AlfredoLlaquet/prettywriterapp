#pragma once

void paletteSearch(Window &w)
{
    w.select(4, 10);
    Palette(w).execute("copy");
    same(QApplication::clipboard()->text(), "doctor");
    Palette selected(w);
    const auto index = [&](const QString &id) {
        return selected.rows->indexOfTopLevelItem(selected.row(id));
    };
    CHECK(index("copy") == 0 && selected.row("copy")->data(0, Qt::UserRole + 2).toBool());
    selected.search->setText("ít");
    CHECK(index("italics") < index("cut")); // Italics starts with “it”. Edit contains it.
    selected.search->setText("ad");
    CHECK(index("copyParagraphAddress") < index("add-bookmark")); // Edit precedes Navigate.
    selected.search->setText("FORMAT sty");
    CHECK(index("main-title") < index("regular-text") && index("regular-text") < index("title-5"));
    selected.search->setText("column width");
    auto *run = selected.dialog->findChild<QPushButton *>("commandPaletteRun");
    auto *reason = selected.dialog->findChild<QLabel *>("commandPaletteReason");
    CHECK(run && reason && !run->isEnabled() && index("tableColumnWidth") == 0);
    same(reason->text(), "Place the caret in a table cell.");
    key(selected.search, Qt::Key_Return);
    CHECK(selected.dialog && selected.dialog->isVisible());
    selected.search->setText("unmatched command name");
    CHECK(selected.rows->topLevelItemCount() == 0 && !run->isEnabled());
    key(selected.search, Qt::Key_Escape);
    CHECK(waitFor([&] { return w.editor->hasFocus(); }));
    CHECK(w.editor->textCursor().position() == 4 && w.editor->textCursor().anchor() == 10);

    w.select(4);
    Palette unselected(w);
    CHECK(!unselected.row("copy")->data(0, Qt::UserRole + 2).toBool());
    unselected.search->setText("copy");
    CHECK(unselected.rows->indexOfTopLevelItem(unselected.row("copy-crumb")) <
          unselected.rows->indexOfTopLevelItem(unselected.row("copy")));
    key(unselected.search, Qt::Key_Escape);
    CHECK(waitFor([&] { return w.editor->hasFocus(); }));
}

// Each check follows the command into the control that receives the next key.
// Only the desktop URL receiver is replaced, so no browser or network is needed.
void paletteControls()
{
    const QString manuscript = "The doctor arrives.";
    Window w(manuscript);
    paletteSearch(w);
    auto &registry = w.window.commandRegistry();
    auto bindings = registry.active();
    bindings["underline-color"] = {QKeySequence("Ctrl+Alt+9")};
    bindings["restoreGenericSpacing"] = {QKeySequence(Qt::Key_F21)};
    bindings["restoreCrumbSpacing"] = {QKeySequence(Qt::Key_F22)};
    bindings["chooseLinkFile"] = {QKeySequence(Qt::Key_F23)};
    bindings["chooseImageFile"] = {QKeySequence(Qt::Key_F24)};
    CHECK(registry.apply(bindings));
    const auto writing = [&] {
        w.window.activateWindow();
        w.editor->setFocus();
        CHECK(waitFor([&] { return w.editor->hasFocus(); }));
    };
    const auto shown = [&](const QString &name) {
        QDialog *dialog = nullptr;
        CHECK(waitFor([&] {
            dialog = w.window.findChild<QDialog *>(name);
            return dialog && dialog->isVisible() && dialog->isActiveWindow();
        }));
        return dialog;
    };
    for (const QString &title : {QString("Help"), QString("View")}) {
        auto *menu = w.menu(title);
        Palette(w).execute(title.toLower() + "-menu");
        CHECK(waitFor([&] { return menu->isVisible() && QApplication::activePopupWidget() == menu; }));
        menu->close();
        writing();
    }

    QTextBrowser receiver;
    QList<QUrl> urls;
    QObject::connect(&receiver, &QTextBrowser::sourceChanged, [&](const QUrl &url) { urls << url; });
    QDesktopServices::setUrlHandler("https", &receiver, "sourceChanged");
    Palette(w).execute("open-thecrumbs-org");
    CHECK(urls.size() == 1 && urls.last() == QUrl("https://www.thecrumbs.org/"));
    Palette(w).execute("about-pretty-writer");
    auto *about = shown("aboutDialog");
    auto *link = about->findChild<QLabel *>("repositoryLink");
    CHECK(link && waitFor([&] { return link->hasFocus(); }));
    key(link, Qt::Key_Return);
    CHECK(urls.size() == 2 && urls.last() == QUrl("https://github.com/AlfredoLlaquet/prettywriterapp"));
    key(link, Qt::Key_B, Qt::AltModifier);
    CHECK(urls.size() == 3 && urls.last() == QUrl("https://github.com/AlfredoLlaquet/bsd-first"));
    QDesktopServices::unsetUrlHandler("https");
    key(link, Qt::Key_L, Qt::AltModifier);
    auto *license = shown("licenseDialog");
    auto *agreement = license->findChild<QPlainTextEdit *>();
    CHECK(agreement && agreement->isReadOnly() && agreement->toPlainText().contains("GNU GENERAL PUBLIC LICENSE"));
    license->close();
    about->close();
    writing();
    Palette(w).execute("licenses");
    auto *licenses = shown("licenseBrowser");
    auto *topics = licenses->findChild<QListWidget *>();
    CHECK(topics && !topics->findItems("Trademark and warranty", Qt::MatchExactly).isEmpty());
    CHECK(!topics->findItems("Pretty Text v2 — Creative Commons Attribution 4.0", Qt::MatchExactly).isEmpty());
    licenses->close();
    writing();

    for (const auto *name : {"writingFont", "writingFontSize"}) {
        Palette(w).execute(name);
        auto *field = w.window.findChild<QWidget *>(name);
        CHECK(field && field->isVisible());
        CHECK(waitFor([&] { return field->hasFocus() || field->isAncestorOf(QApplication::focusWidget()); }));
        writing();
    }
    Palette(w).execute("lineStyle");
    auto *styles = w.window.findChild<QComboBox *>("lineStyle");
    CHECK(styles && waitFor([&] { return styles->view()->isVisible(); }));
    CHECK(styles->findText("Main Title") >= 0 && styles->findText("Title 5") >= 0);
    styles->hidePopup();
    writing();

    Palette(w).execute("settings");
    auto *settings = shown("preferencesDialog");
    auto *tabs = settings->findChild<QTabWidget *>();
    CHECK(tabs && tabs->count() == 5);
    for (bool generic : {true, false}) {
        tabs->setCurrentIndex(generic ? 2 : 3);
        auto *spacing = settings->findChild<QSpinBox *>(generic ? "genericGapPercent" : "crumbGapPercent");
        CHECK(spacing && spacing->isVisible());
        spacing->setValue(73);
        spacing->setFocus();
        CHECK(waitFor([&] { return spacing->hasFocus(); }));
        key(spacing, generic ? Qt::Key_F21 : Qt::Key_F22);
        CHECK(spacing->value() == (generic ? 0 : 25));
    }
    tabs->setCurrentIndex(1);
    auto *color = settings->findChild<QLineEdit *>("underline-color");
    CHECK(color && color->isVisible());
    color->setFocus();
    CHECK(waitFor([&] { return color->hasFocus(); }));
    key(color, Qt::Key_9, Qt::ControlModifier | Qt::AltModifier);
    shown("underlineColorDialog")->reject();
    CHECK(color->text().isEmpty());
    settings->close();
    writing();

    const auto picture = w.directory.filePath("Blue harbor.png");
    QImage blue(20, 12, QImage::Format_RGB32);
    blue.fill(Qt::blue);
    CHECK(blue.save(picture));
    for (bool image : {false, true}) {
        bool answered = false;
        Palette(w).execute(image ? "insertImage" : "editHyperlink", false, [&](QDialog *dialog) {
            auto *address = dialog->findChild<QLineEdit *>(image ? "imageAddress" : "linkAddress");
            CHECK(address && address->text().isEmpty());
            CHECK(waitFor([&] { return dialog->isActiveWindow(); }));
            answerNextDialog([&](QDialog *nested) {
                auto *chooser = qobject_cast<QFileDialog *>(nested);
                CHECK(chooser && chooser->fileMode() == QFileDialog::ExistingFile);
                same(chooser->windowTitle(), image ? "Choose an image" : "Choose a link destination");
                auto *filename = chooser->findChild<QLineEdit *>("fileNameEdit");
                CHECK(filename && filename->isVisible());
                filename->setText(picture);
                nested->accept();
                CHECK(!nested->isVisible());
            });
            key(address, image ? Qt::Key_F24 : Qt::Key_F23);
            same(address->text(), "Blue harbor.png");
            answered = true;
            dialog->reject();
        });
        CHECK(answered);
        writing();
    }

    Palette(w).execute("arrange-panels-and-columns");
    auto *layout = shown("layoutEditor");
    auto *items = layout->findChild<QListWidget *>("layoutItems");
    CHECK(items && items->count() > 1 && items->currentRow() == 0);
    const auto first = items->item(0)->text(), second = items->item(1)->text();
    key(items, Qt::Key_L, Qt::AltModifier);
    CHECK(items->currentRow() == 1 && items->item(0)->text() == second && items->item(1)->text() == first);
    key(items, Qt::Key_E, Qt::AltModifier);
    CHECK(items->currentRow() == 0 && items->item(0)->text() == first && items->item(1)->text() == second);
    layout->close();
    writing();

    Palette symbolsMenu(w);
    auto *symbolEntry = symbolsMenu.row("insert-symbol");
    CHECK(symbolEntry->text(0) == "Symbol…" && symbolEntry->text(1) == "Insert");
    symbolsMenu.execute("insert-symbol");
    auto *symbols = shown("symbolPicker");
    auto *search = symbols->findChild<QLineEdit *>("symbolSearch");
    auto *grid = symbols->findChild<QListView *>("symbolGrid");
    CHECK(search && grid && waitFor([&] { return search->hasFocus(); }));
    search->setText("heart");
    key(search, Qt::Key_Down);
    CHECK(grid->hasFocus());
    key(grid, Qt::Key_Backspace);
    CHECK(search->hasFocus() && search->text() == "hear");
    symbols->reject();
    writing();

    w.select(6);
    Palette(w).execute("offline-thesaurus");
    auto *thesaurus = shown("offlineThesaurus");
    auto *query = thesaurus->findChild<QLineEdit *>("thesaurusQuery");
    auto *results = thesaurus->findChild<QTreeWidget *>("thesaurusResults");
    CHECK(query && results && waitFor([&] { return results->hasFocus(); }));
    key(results, Qt::Key_L, Qt::ControlModifier);
    CHECK(query->hasFocus() && query->selectedText() == "doctor");
    thesaurus->reject();
    same(w.editor->manuscriptText(), manuscript);
    CHECK(!w.editor->document()->isModified() && !w.editor->document()->isUndoAvailable());
}
