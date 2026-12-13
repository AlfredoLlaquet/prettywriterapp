#include "mainwindow.h"
#include "commandshortcuts.h"
#include "preferences.h"
#include "monoblock.h"
#include "prettytext.h"
#include "referenceformats.h"

#include <QApplication>
#include <QCheckBox>
#include <QDesktopServices>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDirIterator>
#include <QEvent>
#include <QFile>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QIcon>
#include <QLineEdit>
#include <QListWidget>
#include <QMimeData>
#include <QPushButton>
#include <QRegularExpression>
#include <QShortcut>
#include <QTextBrowser>
#include <QTextImageFormat>
#include <QVBoxLayout>

namespace {
class FormatReferenceView final : public QTextBrowser {
public:
    using QTextBrowser::QTextBrowser;
    void showReference(const QString& source, const QFont& monospace, bool showSource)
    {
        if (showSource) {
            document()->setDefaultFont(monospace);
            setPlainText(source);
            return;
        }
        clear();
        document()->setDefaultFont(font());
        QTextCursor out(document());
        const auto lines = source.split(u'\n');
        const auto blocks = Monoblock::sourceRanges(lines);
        auto block = blocks.cbegin();
        bool first = true;
        for (int i = 0; i < lines.size(); ++i) {
            const bool example = block != blocks.cend() && i >= block->start();
            if (example && i == block->last) { ++block; continue; }
            if (example && i <= block->first) continue;
            const auto& line = lines[i];
            const int heading = example ? 0 : PrettyText::heading(line);
            QTextBlockFormat paragraph;
            QTextCharFormat style;
            if (example) {
                paragraph.setLeftMargin(12);
                paragraph.setNonBreakableLines(true);
                paragraph.setBackground(palette().alternateBase());
                style.setFont(monospace);
            } else if (heading) {
                style.setFontWeight(QFont::Bold);
                paragraph.setHeadingLevel(heading < 0 ? 1 : heading + 1);
            }
            if (first) { out.setBlockFormat(paragraph); first = false; }
            else out.insertBlock(paragraph, style);
            if (example) {
                out.insertText(line, style);
                continue;
            }
            const auto parsed = PrettyText::analyze(line);
            const auto links = ReferenceFormats::spans(line, parsed);
            for (int start = 0; start < parsed.words.size();) {
                const int mask = parsed.styles[start];
                int end = start + 1;
                while (end < parsed.words.size() && parsed.styles[end] == mask) ++end;
                const auto* link = ReferenceFormats::at(links, start, end);
                auto run = style;
                if (mask & PrettyText::Bold) run.setFontWeight(QFont::Bold);
                if (mask & PrettyText::Italic) run.setFontItalic(true);
                if (link) run.setForeground(palette().link());
                ReferenceFormats::insert(out, parsed.words.mid(start, end - start), run, link, nullptr);
                start = end;
            }
        }
        moveCursor(QTextCursor::Start);
    }
protected:
    QMimeData *createMimeDataFromSelection() const override
    {
        auto *data = new QMimeData;
        // The format examples contain real nonbreaking table padding.
        // Qt's default plain-text clipboard converts that padding to spaces.
        data->setText(textCursor().selectedText().replace(QChar::ParagraphSeparator, u'\n'));
        return data;
    }
};
QString contents(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly | QIODevice::Text) ? QString::fromUtf8(file.readAll()) : QString();
}
void addTopic(QListWidget *list, const QString &name, const QString &text, bool markdown, bool readme = false)
{
    auto *item = new QListWidgetItem(name, list);
    item->setData(Qt::UserRole, text);
    item->setData(Qt::UserRole + 1, markdown);
    item->setData(Qt::UserRole + 4, readme);
}
QStringList documentationFolders()
{
    const auto bin = QApplication::applicationDirPath();
    return {bin, bin + "/../Resources", bin + "/../share/doc/prettywriter"};
}
void addLicenses(QListWidget *list)
{
    addTopic(list, QObject::tr("Credits and components"), contents(":/license/NOTICE.md"), true);
    addTopic(list, "Pretty Writer™ — GNU General Public License version 3", contents(":/license/LICENSE"), false);
    addTopic(list, QObject::tr("Pretty Text v2 — Creative Commons Attribution 4.0"), contents(":/license/CC-BY-4.0.txt"), false);
    addTopic(list, QObject::tr("Trademark and warranty"), contents(":/license/Product-Notices.txt"), false);
    addTopic(list, "MyThes", contents(":/license/MyThes.txt"), false);
    addTopic(list, "Unicode", contents(":/license/Unicode.txt"), false);
    addTopic(list, "BSD first — CC0", contents(":/bsd-first/CC0"), false);
    for (const auto &folder : documentationFolders()) {
        const auto root = folder + "/third-party";
        QDirIterator files(root, QDir::Files | QDir::Readable, QDirIterator::Subdirectories);
        QStringList paths;
        while (files.hasNext()) paths.append(files.next());
        paths.sort(Qt::CaseInsensitive);
        for (const auto &path : paths) {
            auto *item = new QListWidgetItem(QDir(root).relativeFilePath(path), list);
            item->setData(Qt::UserRole + 2, path);
        }
    }
}
void addHelp(QListWidget *list)
{
    const auto readme = contents(":/help/README.md");
    const QRegularExpression heading("^#{1,6} (.+)$");
    const QRegularExpression illustratedHeading(
        R"html(^(?:<a [^>]+>)?(<img align="right" [^>]*alt="[^"]*"[^>]*>)(?:</a>)? (.+)$)html");
    bool fenced = false;
    QString title, body;
    for (auto line : readme.split(u'\n')) {
        if (line.startsWith("~~~") || line.startsWith("\x60\x60\x60")) fenced = !fenced;
        if (!fenced) {
            const auto match = heading.match(line);
            if (match.hasMatch()) {
                if (!title.isEmpty()) addTopic(list, title, body, true, true);
                body.clear();
                title = match.captured(1);
                const auto illustration = illustratedHeading.match(title);
                if (illustration.hasMatch()) {
                    title = illustration.captured(2);
                    line = line.left(match.capturedStart(1)) + title;
                    body = illustration.captured(1) + u'\n';
                }
            }
        }
        body += line + u'\n';
    }
    if (!title.isEmpty()) addTopic(list, title, body, true, true);
}
class HelpReader final : public QTextBrowser {
public:
    using QTextBrowser::QTextBrowser;
    void loadIntroductionImages()
    {
        const QIcon logo(QStringLiteral(":/help/prettywriter-mascot.png"));
        const QIcon badge(palette().base().color().lightness() < 128 ?
            QStringLiteral(":/bsd-first/badge-dark.png") : QStringLiteral(":/bsd-first/badge.png"));
        document()->addResource(QTextDocument::ImageResource, QUrl("qrc:/help/prettywriter-mascot.png"),
                                logo.pixmap(QSize(150, 150), devicePixelRatioF()));
        document()->addResource(QTextDocument::ImageResource, QUrl("qrc:/bsd-first/badge.png"),
                                badge.pixmap(QSize(88, 88), devicePixelRatioF()));
    }

protected:
    bool event(QEvent *event) override
    {
        switch (event->type()) {
        case QEvent::PaletteChange:
#if QT_VERSION >= QT_VERSION_CHECK(6, 6, 0)
        case QEvent::DevicePixelRatioChange:
#endif
            if (document()->characterAt(0) == QChar::ObjectReplacementCharacter) {
                loadIntroductionImages();
                viewport()->update();
            }
            break;
        default: break;
        }
        return QTextBrowser::event(event);
    }
};

void showReadmeMarkdown(HelpReader *reader, const QString &text)
{
    if (!text.contains("<img ")) { reader->setMarkdown(text); return; }
    // Qt's Markdown reader can consume the paragraphs following an HTML
    // image or table. Parse each standalone artwork block with the HTML
    // reader, keeping the surrounding Markdown links and headings intact.
    // Let Qt wrap every paragraph after the image is in place. Otherwise it
    // can keep the first paragraph at full width underneath the decoration.
    reader->document()->setLayoutEnabled(false);
    reader->clear();
    QTextCursor cursor(reader->document());
    QString section;
    bool showLogo = false;
    auto flushMarkdown = [&] {
        if (section.trimmed().isEmpty()) return;
        if (!cursor.atBlockStart()) cursor.insertBlock();
        cursor.insertMarkdown(section.trimmed());
        section.clear();
    };
    for (auto line : text.split(u'\n')) {
        if (!line.startsWith("<img ") && !line.startsWith("<table>") && !line.startsWith("<table ")) {
            section += line + u'\n';
            continue;
        }
        flushMarkdown();
        if (line.startsWith("<img ") && line.contains("data/prettywriter-mascot.png")) {
            showLogo = true;
            continue;
        }
        line.replace("\"data/bsd-first.svg\"", "\"qrc:/bsd-first/badge.png\"");
        if (!cursor.atBlockStart()) cursor.insertBlock();
        cursor.insertHtml(line);
    }
    flushMarkdown();
    if (showLogo) {
        // Float the decoration in the title paragraph. Keep the text, links and
        // reading order of the introduction independent of its presence.
        reader->loadIntroductionImages();
        QTextImageFormat image;
        image.setName(QStringLiteral("qrc:/help/prettywriter-mascot.png"));
        image.setWidth(150);
        image.setHeight(150);
        image.setProperty(QTextFormat::ImageAltText, QStringLiteral(""));
        cursor.movePosition(QTextCursor::Start);
        cursor.insertImage(image, QTextFrameFormat::FloatRight);
    }
    reader->document()->setLayoutEnabled(true);
    reader->moveCursor(QTextCursor::Start);
}
void showReadme(HelpReader *reader, const QString &text, const CommandShortcuts &shortcuts)
{
    // The same literal characters can be used in a shortcut, a Markdown table
    // separator and a path. Parse the manual first, then insert actual key names
    // directly into the finished QTextDocument, including the cells of tables.
    QString placeholder = QStringLiteral("PrettyWriterShortcutPlaceholder");
    while (text.contains(placeholder)) placeholder += u'X';
    QStringList labels;
    static const QRegularExpression commandLabel(
        R"key((`+)[^`\n]*\1|<kbd data-command="([\w.-]+)">[^<\n]*</kbd>)key");
    QString fence;
    auto lines = text.split(u'\n');
    for (auto &line : lines) {
        const auto trimmed = line.trimmed();
        if (trimmed.startsWith("~~~") || trimmed.startsWith("\x60\x60\x60")) {
            qsizetype width = 0;
            while (width < trimmed.size() && trimmed[width] == trimmed[0]) ++width;
            if (fence.isEmpty()) fence = trimmed.left(width);
            else if (trimmed.startsWith(fence) && trimmed.size() == width) fence.clear();
            continue;
        }
        if (!fence.isEmpty() || !line.contains("<kbd data-command=")) continue;
        QString marked;
        qsizetype from = 0;
        auto matches = commandLabel.globalMatch(line);
        while (matches.hasNext()) {
            const auto match = matches.next();
            if (match.capturedStart(2) < 0) continue;
            const auto command = shortcuts.commands().constFind(match.captured(2));
            if (command == shortcuts.commands().cend()) continue;
            auto binding = shortcuts.hint(command->id);
            if (binding.isEmpty()) binding = QObject::tr("%1 (no shortcut)").arg(command->name);
            labels.append(binding);
            marked += QStringView(line).mid(from, match.capturedStart() - from);
            marked += placeholder;
            from = match.capturedEnd();
        }
        if (from) {
            marked += QStringView(line).mid(from);
            line = marked;
        }
    }
    if (!labels.isEmpty()) lines << QString() << QObject::tr("[All current keyboard shortcuts](#current-keyboard-shortcuts)");
    showReadmeMarkdown(reader, lines.join(u'\n'));
    QTextCursor cursor(reader->document());
    for (const auto &label : labels) {
        cursor = reader->document()->find(placeholder, cursor);
        if (cursor.isNull()) break;
        cursor.insertText(label);
    }
}
void openSourceTopic(QListWidget *list, QLineEdit *search, const QString &link)
{
    const bool catalog = link == "data/symbols.tsv";
    const auto name = catalog ? QObject::tr("Unicode symbol catalog") : QObject::tr("Maintenance guide");
    search->clear();
    const auto matches = list->findItems(name, Qt::MatchExactly);
    if (!matches.isEmpty()) {
        list->setCurrentItem(matches.first());
        return;
    }
    QString path;
    if (catalog) {
        path = ":/symbols/catalog.tsv";
    } else {
        for (const auto &root : documentationFolders()) {
            const auto candidate = QDir(root).filePath(link);
            if (QFileInfo(candidate).isFile()) { path = candidate; break; }
        }
    }
    if (path.isEmpty()) {
        // A source-tree executable may be running before the manual is installed.
        QDesktopServices::openUrl(QUrl("https://github.com/AlfredoLlaquet/prettywriterapp/blob/development/BETTER_AGENTS.md"));
        return;
    }
    addTopic(list, name, contents(path), !catalog);
    list->setCurrentRow(list->count() - 1);
}
}

void MainWindow::showHelp(bool licenses)
{
    const QString id = licenses ? "licenseBrowser" : "helpBrowser";
    if (auto *open = findChild<QDialog *>(id)) { open->show(); open->raise(); open->activateWindow(); return; }
    auto *dialog = new QDialog(this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setObjectName(id);
    dialog->setWindowTitle(licenses ? tr("Licenses and credits") : tr("Pretty Writer™ Help"));
    auto *layout = new QVBoxLayout(dialog);
    auto *search = new QLineEdit(dialog);
    search->setPlaceholderText(tr("Filter topics"));
    search->setAccessibleName(tr("Filter topics"));
    layout->addWidget(search);
    auto *row = new QHBoxLayout;
    auto *list = new QListWidget(dialog);
    list->setAccessibleName(tr("Contents"));
    row->addWidget(list, 1);
    auto *reader = new HelpReader(dialog);
    // Keep room for at least one whole title word beside the image.
    if (!licenses) reader->setMinimumWidth(300);
    reader->setOpenLinks(false);
    reader->setAccessibleName(tr("Selected topic"));
    row->addWidget(reader, 3);
    layout->addLayout(row);
    connect(list, &QListWidget::currentItemChanged, reader, [this, reader](QListWidgetItem *item) {
        if (!item) { reader->clear(); return; }
        const auto path = item->data(Qt::UserRole + 2).toString();
        auto text = path.isEmpty() ? item->data(Qt::UserRole).toString() : contents(path);
        if (item->data(Qt::UserRole + 3).toBool()) {
            QString rows;
            for (const auto &command : shortcuts_->commands()) {
                rows += QStringLiteral("<tr><td>%1</td><td>%2</td><td>%3</td></tr>")
                    .arg(command.name.toHtmlEscaped(), shortcuts_->hint(command.id).toHtmlEscaped(), command.where.toHtmlEscaped());
            }
            reader->setHtml(tr("<h2>Keyboard Shortcuts</h2>"
                "<p>Settings and Help both open the shortcut editor. Search for a command, record keys with "
                "<b>Find by Shortcut</b>, or filter the list to changed or unassigned commands.</p>"
                "<p>Double-click a current shortcut to replace it. Press a key combination, choose "
                "<b>Add Step</b> for each additional step, then <b>Use Shortcut</b>. Sequences accept one to four "
                "steps, including Tab, Enter, and Escape. <b>Add Alternate</b> keeps the existing binding. "
                "<b>Clear</b> removes the selected binding.</p>"
                "<p>The editor lists every conflict in the same keyboard context before you choose "
                "<b>Reassign</b>. During writing, the status bar lists the next available keys in a sequence. "
                "<b>Restore Default</b> resets one binding. <b>Restore All Defaults</b> shows how many commands "
                "will change. <b>Apply</b> saves changes for all windows. <b>Cancel</b> discards pending edits.</p>"
                "<table cellpadding='4'><tr><th>Command</th><th>Current shortcuts</th><th>Works in</th></tr>%1</table>").arg(rows));
            return;
        }
        if (item->data(Qt::UserRole + 4).toBool())
            showReadme(reader, text, *shortcuts_);
        else if (item->data(Qt::UserRole + 1).toBool()) reader->setMarkdown(text);
        else reader->setPlainText(text);
    });
    connect(search, &QLineEdit::textChanged, list, [list](const QString &query) {
        QListWidgetItem *first = nullptr;
        for (int i = 0; i < list->count(); ++i) {
            auto *item = list->item(i);
            item->setHidden(!item->text().contains(query, Qt::CaseInsensitive));
            if (!first && !item->isHidden()) first = item;
        }
        list->setCurrentItem(first);
    });
    connect(reader, &QTextBrowser::anchorClicked, this, [this, list, search](const QUrl &url) {
        if (url.isRelative() && url.path().isEmpty() && url.hasFragment()) {
            search->clear();
            for (int i = 0; i < list->count(); ++i) {
                const auto *item = list->item(i);
                auto slug = item->data(Qt::UserRole + 3).toBool() ? QStringLiteral("current-keyboard-shortcuts") :
                    item->text().toLower().remove(QRegularExpression("[^\\p{L}\\d -]")).replace(u' ', u'-');
                if (slug == url.fragment()) { list->setCurrentRow(i); return; }
            }
        } else if (url.isRelative() && url.path() == "docs/Pretty-Text-Format.txt") {
            showFormatReference();
        } else if (url.isRelative() && (url.path() == "data/symbols.tsv" || url.path() == "BETTER_AGENTS.md")) {
            openSourceTopic(list, search, url.path());
        } else if (url.isRelative() && (url.path() == "LICENSE" || url.path() == "NOTICE.md")) {
            showHelp(true);
            if (auto *licenses = findChild<QDialog *>("licenseBrowser")) {
                licenses->findChild<QLineEdit *>()->clear();
                licenses->findChild<QListWidget *>()->setCurrentRow(url.path() == "LICENSE" ? 1 : 0);
            }
        } else if (url.scheme() == "https" || url.scheme() == "http") QDesktopServices::openUrl(url);
    });
    if (licenses) addLicenses(list);
    else {
        addHelp(list);
        auto *bindings = new QListWidgetItem(tr("Current Keyboard Shortcuts"));
        bindings->setData(Qt::UserRole + 3, true);
        list->insertItem(1, bindings);
    }
    list->setCurrentRow(0);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close, dialog);
    connect(buttons, &QDialogButtonBox::rejected, dialog, &QDialog::close);
    layout->addWidget(buttons);
    dialog->resize(840, 580);
    dialog->show();
    dialog->raise();
    dialog->activateWindow();
}

void MainWindow::showFormatReference()
{
    if (auto *existing = findChild<QDialog *>("prettyTextReference")) {
        existing->show();
        existing->raise();
        existing->activateWindow();
        return;
    }
    auto *dialog = new QDialog(this);
    dialog->setObjectName("prettyTextReference");
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowTitle(tr("Pretty Text Format Specification"));
    auto *layout = new QVBoxLayout(dialog);
    auto *find = new QLineEdit(dialog);
    find->setAccessibleName(tr("Find in the specification"));
    find->setPlaceholderText(tr("Find in the specification"));
    auto *sourceToggle = new QCheckBox(tr("Show Pretty Text source"), dialog);
    auto *tools = new QHBoxLayout;
    tools->addWidget(find, 1);
    tools->addWidget(sourceToggle);
    layout->addLayout(tools);
    auto *reader = new FormatReferenceView(dialog);
    reader->setAccessibleName(tr("Pretty Text format reference"));
    reader->setOpenExternalLinks(true);
    reader->setReadOnly(true);
    reader->setLineWrapMode(QTextEdit::WidgetWidth);
    const auto source = contents(":/help/Pretty-Text-Format.txt");
    const auto show = [reader, source, monospace = prefs_.rawFont()](bool showSource) {
        reader->showReference(source, monospace, showSource);
    };
    show(false);
    connect(sourceToggle, &QCheckBox::toggled, reader, show);
    layout->addWidget(reader);
    const auto search = [find, reader](bool previous) {
        if (find->text().isEmpty()) return;
        const auto flags = previous ? QTextDocument::FindBackward : QTextDocument::FindFlags();
        if (!reader->find(find->text(), flags)) {
            const auto saved = reader->textCursor();
            reader->moveCursor(previous ? QTextCursor::End : QTextCursor::Start);
            if (!reader->find(find->text(), flags)) reader->setTextCursor(saved);
        }
    };
    connect(find, &QLineEdit::returnPressed, reader, [search] { search(false); });
    auto *next = new QShortcut(QKeySequence(Qt::Key_F3), dialog);
    auto *previous = new QShortcut(QKeySequence(Qt::SHIFT | Qt::Key_F3), dialog);
    connect(next, &QShortcut::activated, reader, [search] { search(false); });
    connect(previous, &QShortcut::activated, reader, [search] { search(true); });
    auto *shortcut = new QShortcut(QKeySequence::Find, dialog);
    connect(shortcut, &QShortcut::activated, find, [find] {
        find->setFocus();
        find->selectAll();
    });
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close, dialog);
    buttons->button(QDialogButtonBox::Close)->setAutoDefault(false);
    connect(buttons, &QDialogButtonBox::rejected, dialog, &QDialog::close);
    layout->addWidget(buttons);
    dialog->resize(720, 600);
    reader->setFocus();
    dialog->show();
    dialog->raise();
    dialog->activateWindow();
}
