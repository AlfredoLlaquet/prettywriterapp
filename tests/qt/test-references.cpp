#include "documentformats.h"
#include "documentstore.h"
#include "formattables.h"
#include "inlinereferences.h"
#include "mainwindow.h"
#include "manuscripteditor.h"
#include "manuscriptreferences.h"
#include "preferences.h"
#include "referencedialogs.h"
#include "referenceformats.h"
#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QCryptographicHash>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QElapsedTimer>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QProgressDialog>
#include <QTemporaryDir>
#include <QThread>
#include <QTimer>
#include <QBuffer>
#include <QTcpServer>
#include <QTcpSocket>
#include <archive.h>
#include <archive_entry.h>
#include <cstdio>
#include <cstdlib>

namespace {
void require(bool ok, const char* message, int line)
{
    if (!ok) { std::fprintf(stderr, "Reference regression at line %d: %s\n", line, message); std::exit(1); }
}
#define CHECK(x) require(bool(x), #x, __LINE__)
void same(const QString& actual, const QString& expected)
{
    if (actual != expected) {
        std::fprintf(stderr,"Expected [%s]\nActual   [%s]\n",qPrintable(expected),qPrintable(actual));
        std::exit(1);
    }
}

QByteArray contents(const QString &path)
{
    QFile input(path);
    CHECK(input.open(QIODevice::ReadOnly));
    return input.readAll();
}

QString extractedPath(const QString &document, const QByteArray &png)
{
    const QFileInfo info(document);
    const auto digest = QString::fromLatin1(QCryptographicHash::hash(png, QCryptographicHash::Sha256).toHex());
    return info.absoluteDir().absoluteFilePath(info.completeBaseName() + ".images/" + digest + ".png");
}

void samePixels(const QImage &actual, const QImage &expected)
{
    CHECK(actual.size() == expected.size());
    CHECK(actual.convertToFormat(QImage::Format_ARGB32) == expected.convertToFormat(QImage::Format_ARGB32));
}

QByteArray member(const QString& path,const char* name)
{
    auto* a = archive_read_new();
    archive_read_support_format_zip(a);
    CHECK(archive_read_open_filename(a,QFile::encodeName(path).constData(),32768) == ARCHIVE_OK);
    archive_entry* e;
    QByteArray bytes;
    while (archive_read_next_header(a,&e) == ARCHIVE_OK) {
        if (QByteArray(archive_entry_pathname(e)) != name) continue;
        bytes.resize(archive_entry_size(e));
        CHECK(archive_read_data(a,bytes.data(),bytes.size()) == bytes.size());
        break;
    }
    archive_read_free(a);
    return bytes;
}

void syntax()
{
    using namespace InlineReferences;
    const QString source = QStringLiteral("A ◖◂Mercury▸◗ (https://example.org/Mercury_(planet)). ● (>,~,50%) images/Some port.png ○.");
    const auto refs = parse(source);
    CHECK(refs.size() == 2);
    same(refs[0].address,"https://example.org/Mercury_(planet)");
    same(refs[1].address,"images/Some port.png");
    same(refs[1].image.notation(),"50%,>,~");
    CHECK(refs[1].image.size({320,160},240) == QSizeF(120,60));
    CHECK(parse(QStringLiteral("\\◖literal\\◗ (xyz) \\● gone \\○")).isEmpty());
    CHECK(parse(u"● (summer) my photo.png ○").first().address == "(summer) my photo.png");
    const auto namedLikeSettings = parse(picture(u"(50%) cover.png", {}));
    CHECK(namedLikeSettings.size() == 1 && namedLikeSettings.front().image.percent == 0);
    same(namedLikeSettings.front().address, "(50%) cover.png");
    same(plainText(source),"A Mercury (https://example.org/Mercury_(planet)). [images/Some port.png].");
    auto line = PrettyText::analyze(source,false);
    same(line.words,"A Mercury. ●.");
    CHECK(line.styles[2] == PrettyText::Bold);
    const auto title = anchor("folder/test.pretty.txt#tit2\"¿Qué? (again)\"[2]");
    CHECK(title && title->level == 2 && title->occurrence == 2);
    same(title->fragment(),"#tit2\"¿Qué? (again)\"[2]");
    const QString punctuation = QStringLiteral("notes.pretty.txt#tit1\"A 12\" board (draft\"[2]");
    const auto quoted = parse(link(u"Read", punctuation) + QStringLiteral(" and ◖next◗ (other)"));
    CHECK(quoted.size() == 2);
    same(quoted.front().address, punctuation);
    same(anchor(quoted.front().address)->text, QStringLiteral("A 12\" board (draft"));
    same(quoted.last().address, "other");
    const auto slash = link(u"path\\", u"manual");
    same(PrettyText::analyze(slash).words, "path\\");
    CHECK(parse(slash).size() == 1);
}

void addresses(const QTemporaryDir& tmp)
{
    ManuscriptEditor editor;
    editor.loadText(QStringLiteral("─ ─ Notes\n\n3. ◂Open▸ the door to the quiet room at noon today.\n─ ─ NOTES\n4. Open the door to the quiet room at noon today.\n5. Opener"));
    const auto target = InlineReferences::anchor("#p\"open THE door\"[2]");
    CHECK(target);
    CHECK(ManuscriptReferences::findAnchor(&editor,*target) == editor.document()->findBlockByNumber(4).position());
    CHECK(ManuscriptReferences::findAnchor(&editor,*InlineReferences::anchor("#p\"ope\"")) == -1);
    editor.jumpTo(editor.document()->findBlockByNumber(3).position()+5);
    const auto title = ManuscriptReferences::copiedAnchor(&editor,true);
    CHECK(title);
    same(title->fragment(),"#tit2\"NOTES\"[2]");
    editor.jumpTo(editor.document()->findBlockByNumber(4).position()+3);
    const auto paragraph = ManuscriptReferences::copiedAnchor(&editor,false);
    CHECK(paragraph);
    same(paragraph->fragment(),"#p\"Open the door to the quiet room at noon today.\"[2]");
    const QString filename = tmp.filePath("other/Notes.pretty.txt");
    ReferenceDialogs::copyAddress(filename,title->fragment());
    const auto onClipboard = QApplication::clipboard()->text();
    same(onClipboard,"Notes.pretty.txt"+title->fragment());
    same(ReferenceDialogs::pastedAddress(onClipboard,tmp.filePath("book/Draft.pretty.txt")),"../other/Notes.pretty.txt"+title->fragment());
    same(InlineReferences::resolve("./a.txt",filename).toLocalFile(),tmp.filePath("other/a.txt"));
    CHECK(InlineReferences::resolve("relative file.html",{}).isEmpty());
    CHECK(InlineReferences::resolve(tmp.filePath("absolute file.html"),{}).isLocalFile());
    same(InlineReferences::resolve("page.html#footnote",filename).fragment(),"footnote");

    const QString web = QStringLiteral("www.exam◂ple▸.com");
    editor.loadText(web);
    same(ManuscriptReferences::addressAt(&editor, web.indexOf(u"ple"), false), "https://www.example.com");
    same(ManuscriptReferences::addressAt(&editor, int(web.size()), true), "https://www.example.com");
    CHECK(ManuscriptReferences::addressAt(&editor, int(web.size()), false).isEmpty());
    const QString adjacent = QStringLiteral("◖one◗ (first)◖two◗ (second)");
    editor.loadText(adjacent);
    same(ManuscriptReferences::addressAt(&editor, adjacent.indexOf(u"◖two"), true), "second");
    same(ManuscriptReferences::addressAt(&editor, int(adjacent.size()), true), "second");

    QTextDocument rich;
    QTextCursor write(&rich);
    write.insertText("Read\\");
    QTextCharFormat destination;
    destination.setAnchor(true);
    destination.setAnchorHref("manual");
    write.insertText("notes",destination);
    const auto source = DocumentFormats::fromRichText(rich);
    same(PrettyText::analyze(source).words, "Read\\notes");
    const auto refs = InlineReferences::parse(source);
    CHECK(refs.size() == 1);
    same(refs.front().address,"manual");
    write.insertText("\\",QTextCharFormat());
    write.insertImage("photos/cover.png");
    const auto withImage = DocumentFormats::fromRichText(rich);
    same(PrettyText::analyze(withImage).words, "Read\\notes\\ ●");
    const auto all = InlineReferences::parse(withImage);
    CHECK(all.size() == 2 && all.back().kind == InlineReferences::Kind::Image);
    same(all.back().address, "photos/cover.png");
}

void webImage()
{
    QTcpServer server;
    CHECK(server.listen(QHostAddress::LocalHost));
    QImage original(20,12,QImage::Format_RGB32);
    original.fill(Qt::green);
    QByteArray data;
    QBuffer bytes(&data);
    bytes.open(QIODevice::WriteOnly);
    CHECK(original.save(&bytes,"PNG"));
    QObject::connect(&server,&QTcpServer::newConnection,&server,[&] {
        auto* socket = server.nextPendingConnection();
        QObject::connect(socket,&QTcpSocket::readyRead,socket,[&,socket] {
            socket->readAll();
            socket->write("HTTP/1.1 200 OK\r\nContent-Type: image/png\r\nConnection: close\r\nContent-Length: "
                          + QByteArray::number(data.size()) + "\r\n\r\n"+data);
            socket->disconnectFromHost();
        });
    });
    ManuscriptImages::Cache cache(nullptr);
    QUrl address(QStringLiteral("http://127.0.0.1:%1/illustration.png").arg(server.serverPort()));
    CHECK(cache.waitForExport({address},nullptr));
    CHECK(cache.load(address).size() == original.size());
    CHECK(cache.load(address).pixelColor(0,0) == original.pixelColor(0,0));
    QTemporaryDir directory;
    CHECK(directory.isValid());
    ManuscriptEditor writer;
    const auto web = address.toString() + "?name=deck%20view&size=100#image";
    writer.loadText(InlineReferences::picture(web, {}));
    const auto copy = directory.filePath("Web.md");
    QString error, notice;
    CHECK(DocumentFormats::exportFile(copy, DocumentFormats::Format::Markdown, {}, &writer, &error, &notice));
    CHECK(notice.isEmpty() && error.isEmpty());
    same(QString::fromUtf8(contents(copy)).trimmed(), "![image](" + web + ")");
    same(DocumentFormats::importFile(copy, DocumentFormats::Format::Markdown, {}, &error),
         InlineReferences::picture(web, {}));
    QTcpServer stalled;
    CHECK(stalled.listen(QHostAddress::LocalHost));
    const QUrl slow(QStringLiteral("http://127.0.0.1:%1/wait.png").arg(stalled.serverPort()));
    QTimer::singleShot(20,[] {
        for (auto* top : QApplication::topLevelWidgets()) {
            if (auto* dialog = qobject_cast<QProgressDialog*>(top)) {
                if (auto* cancel = dialog->findChild<QPushButton*>()) cancel->click();
            }
        }
    });
    CHECK(!cache.waitForExport({slow},nullptr));
}

void renderingAndExport(const QTemporaryDir& tmp)
{
    QImage pixels(80,40,QImage::Format_RGB32);
    pixels.fill(QColor(241,21,79));
    CHECK(pixels.save(tmp.filePath("harbor image.png")));
    ManuscriptEditor editor;
    editor.resize(500,360);
    editor.setManuscriptFile(tmp.filePath("draft.pretty.txt"));
    const QString source = QStringLiteral("A ◖◂bold▸ and ◃italic▹◗ (https://example.org/Mercury_(planet)).\n"
        "The ship ● (50%,|,~) harbor image.png ○ in port.\nwww.example.com\n"
        "─ ─ Notes\n◖See notes◗ (#tit2\"Notes\")");
    editor.loadText(source);
    editor.show();
    QApplication::processEvents();
    editor.jumpTo(0);
    QApplication::processEvents();
    const auto screen = editor.viewport()->grab().toImage();
    bool visible = false;
    for (int y=0; y<screen.height() && !visible; ++y)
        for (int x=0; x<screen.width() && !visible; ++x) visible = screen.pixelColor(x,y) == pixels.pixelColor(0,0);
    CHECK(visible);
    const auto doc = DocumentFormats::formattedDocument(&editor);
    same(DocumentFormats::fromRichText(*doc),source);
    QString error;
    for (auto format : {DocumentFormats::Format::Html,DocumentFormats::Format::Docx,DocumentFormats::Format::Odt,DocumentFormats::Format::Pdf}) {
        const auto dest = tmp.filePath(QStringLiteral("export-%1").arg(int(format)));
        CHECK(DocumentFormats::exportFile(dest,format,{},&editor,&error));
        if (format == DocumentFormats::Format::Docx || format == DocumentFormats::Format::Odt) {
            const auto part = format == DocumentFormats::Format::Docx ? "word/media/image1.png" : "Pictures/image1.png";
            const auto extracted = extractedPath(dest, member(dest, part));
            same(DocumentFormats::importFile(dest,format,{},&error), QString(source).replace("harbor image.png", extracted));
            samePixels(QImage(extracted), pixels);
        }
        if (format == DocumentFormats::Format::Html) {
            same(DocumentFormats::importFile(dest,format,{},&error),source);
            QFile html(dest);
            CHECK(html.open(QIODevice::ReadOnly));
            const auto body = html.readAll();
            CHECK(body.contains("grid-template-columns:minmax(0,1fr) 50%"));
            CHECK(body.contains("grid-column:1;grid-row:1"));
        }
        if (format == DocumentFormats::Format::Docx) {
            CHECK(member(dest,"word/media/image1.png").startsWith("\x89PNG"));
            CHECK(member(dest,"word/document.xml").contains("w:hyperlink"));
            CHECK(member(dest,"word/document.xml").contains("wp:wrapSquare"));
            CHECK(member(dest,"word/document.xml").contains("w:bookmarkStart"));
            CHECK(member(dest,"word/document.xml").contains("w:anchor=\"PW_"));
            CHECK(member(dest,"word/_rels/document.xml.rels").contains("Mercury_(planet)"));
        }
        if (format == DocumentFormats::Format::Odt) {
            CHECK(member(dest,"Pictures/image1.png").startsWith("\x89PNG"));
            CHECK(member(dest,"content.xml").contains("text:a"));
            CHECK(member(dest,"content.xml").contains("text:bookmark"));
            CHECK(member(dest,"META-INF/manifest.xml").contains("Pictures/image1.png"));
        }
        if (format == DocumentFormats::Format::Pdf) {
            QFile pdf(dest);
            CHECK(pdf.open(QIODevice::ReadOnly));
            auto data = pdf.readAll();
            CHECK(data.contains("/Subtype /Image"));
            CHECK(data.contains("/Subtype /Link"));
        }
        CHECK(error.isEmpty());
    }
    auto grid = PrettyTable::Table::create(1,2,100,PrettyTable::Border::Fine);
    CHECK(grid);
    CHECK(grid->setCell(0,0,"● (50%,>,~) harbor image.png ○ on the waterfront."));
    CHECK(grid->setCell(0,1,"◖See notes◗ (#tit2\"Notes\")"));
    const auto tableText = grid->render().lines.join(u'\n');
    editor.loadText(tableText);
    const auto tableDocument = DocumentFormats::formattedDocument(&editor);
    same(DocumentFormats::fromRichText(*tableDocument),tableText);
    editor.loadText("● missing picture.png ○");
    QApplication::processEvents();
    same(DocumentFormats::fromRichText(*DocumentFormats::formattedDocument(&editor)),"● missing picture.png ○");
    // An explicitly linked file next to the document has a different
    // relative address in Word and OpenDocument.
    for (auto format : {DocumentFormats::Format::Docx, DocumentFormats::Format::Odt}) {
        const bool odt = format == DocumentFormats::Format::Odt;
        const auto path = tmp.filePath(odt ? "Linked.odt" : "Linked.docx");
        CHECK(DocumentFormats::exportFile(path, format, {}, &editor, &error));
        if (odt) CHECK(member(path, "content.xml").contains("xlink:href=\"../missing%20picture.png\""));
        else CHECK(member(path, "word/_rels/document.xml.rels").contains("Target=\"missing%20picture.png\""));
        QString notice;
        same(DocumentFormats::importFile(path, format, {}, &error, &notice), "● " + tmp.filePath("missing picture.png") + " ○");
        CHECK(error.isEmpty() && notice.isEmpty());
    }
}

void markdown(const QTemporaryDir &tmp)
{
    using namespace DocumentFormats;
    const QDir folder(tmp.filePath("Markdown #1"));
    CHECK(folder.mkpath("Copies"));
    QImage red(90, 40, QImage::Format_RGB32), blue(45, 60, QImage::Format_RGB32);
    red.fill(QColor(192, 19, 41));
    blue.fill(Qt::blue);
    const auto picture = folder.filePath("deck view.png");
    CHECK(red.save(picture) && blue.save(folder.filePath("Copies/deck view.png")));
    const auto copy = folder.filePath("Copies/Harbor.markdown");
    const QString source = QStringLiteral(
        "● deck view.png ○● deck view.png ○\n"
        "─ A ◃blue▹ day ─\n─ ─ Notes\n─ ─ ◃Notes▹\n"
        "◂Open▸ the door\n"
        "◖◃Blue▹◗ (https://example.org)◖A ◃blue▹ day◗ (https://example.org)\n"
        "◖Notes◗ (#tit2\"Notes\"[2])\n◖Read◗ (#p\"Open the door\")");
    ManuscriptEditor writer;
    writer.setManuscriptFile(folder.filePath("Harbor.pretty.txt"));
    QString error, notice;
    auto write = [&](const QString &text) {
        writer.loadText(text);
        CHECK(exportFile(copy, Format::Markdown, {}, &writer, &error, &notice) && error.isEmpty());
        same(writer.manuscriptText(), text);
        return QString::fromUtf8(contents(copy));
    };
    const auto prose = write(source);
    CHECK(notice.isEmpty());
    CHECK(prose.startsWith("![image](<../deck view.png>)![image](<../deck view.png>)"));
    CHECK(prose.contains("# A *blue* day\n"));
    CHECK(prose.contains("[*Blue*](https://example.org)[A *blue* day](https://example.org)"));
    auto checkTarget = [&](const QString &label, const QString &before, const QString &after) {
        const auto id = prose.section("[" + label + "](#", 1).section(u')', 0, 0);
        CHECK(id.startsWith("PW_"));
        CHECK(prose.contains(before + "<a id=\"" + id + "\" data-pretty-address=\""));
        CHECK(prose.contains("</a>" + after));
    };
    checkTarget("Notes", "## Notes\n\n## ", "*Notes*");
    checkTarget("Read", "\n\n", "**Open** the door");
    const auto imported = importFile(copy, Format::Markdown, {}, &error);
    CHECK(error.isEmpty());
    CHECK(imported.startsWith(InlineReferences::picture(picture, {}).repeated(2)));
    CHECK(imported.contains("◖Notes◗ (#tit2\"Notes\"[2])\n◖Read◗ (#p\"Open the door\")"));
    ManuscriptEditor reader;
    reader.resize(600, 350);
    reader.loadText(imported);
    reader.show();
    reader.jumpTo(0);
    QApplication::processEvents();
    const auto screen = reader.viewport()->grab().toImage();
    bool visible = false;
    for (int y = 0; y < screen.height() && !visible; ++y)
        for (int x = 0; x < screen.width() && !visible; ++x) visible = screen.pixelColor(x,y) == red.pixelColor(0,0);
    CHECK(visible);

    // Adding a divider must not switch to a different formatter.
    const auto divided = write(source + u'\n' + PrettyText::rule(PrettyText::DividerStyle::Double));
    CHECK(divided.startsWith(prose) && divided.contains("<hr data-pretty-divider=\"double\""));
    const auto title = QStringLiteral("◖Back to the harbor◗ (#main\"Sea & sky\")\n")
        + PrettyText::rule(PrettyText::DividerStyle::Fine) + "\n━ Sea & ◃sky▹ ━";
    const auto addressed = write(title);
    same(importFile(copy, Format::Markdown, {}, &error), title);
    for (const auto *foreign : {"Other.pretty.txt#main&quot;Notes&quot;", "https://example.org",
                                "#p&quot;Notes&quot;)◖Visit◗ (https://example.org/#p&quot;End&quot;"}) {
        auto altered = addressed;
        altered.replace("#main&quot;Sea &amp; sky&quot;", foreign);
        CHECK(altered != addressed);
        const auto references = InlineReferences::parse(fromMarkdown(altered, copy));
        CHECK(references.size() == 1 && references.first().address.startsWith("#PW_"));
    }
    const auto missing = write("◖◃Gone▹◗ (#tit1\"Absent\")\n● absent picture.png ○");
    CHECK(missing.startsWith("*Gone*\n") && missing.contains("![image](<../absent picture.png>)"));
    CHECK(notice.contains("Absent") && notice.contains("absent picture.png"));
    writer.setManuscriptFile({});
    const auto unknown = write("● deck view.png ○");
    CHECK(!unknown.contains("![image]") && notice.contains("deck view.png"));
}

void waitFor(const std::function<bool()> &finished)
{
    QElapsedTimer clock;
    clock.start();
    while (!finished() && clock.elapsed() < 5000) {
        QApplication::processEvents(QEventLoop::AllEvents, 15);
        QThread::msleep(2);
    }
    CHECK(finished());
}

void chooseFile(QFileDialog *picker, const QString &path)
{
    CHECK(picker);
    picker->setDirectory(QFileInfo(path).absolutePath());
    auto *name = picker->findChild<QLineEdit *>("fileNameEdit");
    CHECK(name);
    name->setText(QFileInfo(path).fileName());
    static_cast<QDialog *>(picker)->accept();
}

void importPicture(MainWindow &window, const QString &document, bool throughOpen)
{
    if (throughOpen) {
        QTimer::singleShot(0, [] {
            auto *question = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
            CHECK(question && question->defaultButton()->text().remove('&') == "Import…");
            question->defaultButton()->click();
        });
        CHECK(window.openDocumentInTab(document));
    } else {
        QAction *command = nullptr;
        for (auto *menu : window.findChildren<QMenu *>())
            if (menu->title().remove('&') == "File")
                for (auto *item : menu->actions())
                    if (item->text().section('\t',0,0).remove('&') == "Import…") command = item;
        CHECK(command && command->isEnabled());
        QTimer::singleShot(0, [document] {
            chooseFile(qobject_cast<QFileDialog *>(QApplication::activeModalWidget()), document);
        });
        command->trigger();
    }
    CHECK(window.path().isEmpty());
    CHECK(window.tabCount() == 2);
    QApplication::processEvents();
    CHECK(window.findChild<QLabel *>("notice")->isVisible());
}

void saveCopy(MainWindow &window, const QString &path)
{
    QKeyEvent save(QEvent::KeyPress, Qt::Key_S, Qt::ControlModifier | Qt::ShiftModifier);
    QApplication::sendEvent(window.editor(), &save);
    chooseFile(window.editor()->findChild<QFileDialog *>(), path);
    waitFor([&] { return window.path() == path; });
    same(QString::fromUtf8(contents(path)), window.editor()->manuscriptText());
}

void pictureTransfers(const QTemporaryDir &tmp)
{
    using namespace DocumentFormats;
    QImage red(90, 40, QImage::Format_RGB32), blue(45, 60, QImage::Format_RGB32);
    red.fill(QColor(191, 30, 40));
    blue.fill(QColor(20, 38, 195));
    const auto original = tmp.filePath("image.png");
    CHECK(red.save(original));
    const auto originalBytes = contents(original);
    const auto source = QStringLiteral("The red postcard.\n● (50%,>,~) image.png ○\nRead ◖notes◗ (https://example.org/).");
    ManuscriptEditor writer;
    writer.setManuscriptFile(tmp.filePath("Postcard.pretty.txt"));
    writer.loadText(source);
    QString error;
    for (auto format : {Format::Docx, Format::Odt}) {
        const auto name = format == Format::Docx ? QStringLiteral("Harbor.docx") : QStringLiteral("Harbor.odt");
        const auto sent = tmp.filePath(name);
        CHECK(exportFile(sent, format, {}, &writer, &error));
        const auto sentBytes = contents(sent);
        const auto png = member(sent, format == Format::Docx ? "word/media/image1.png" : "Pictures/image1.png");
        samePixels(QImage::fromData(png), red);
        for (auto neighbor : {QStringLiteral("absent"), QStringLiteral("red"), QStringLiteral("blue")}) {
            QDir inbox(tmp.filePath(name + " #1 50% " + neighbor));
            CHECK(inbox.mkpath("Elsewhere"));
            const auto received = inbox.filePath(name);
            const auto nearby = inbox.filePath("image.png");
            CHECK(QFile::copy(sent, received));
            if (neighbor == "red") CHECK(QFile::copy(original, nearby));
            if (neighbor == "blue") CHECK(blue.save(nearby));
            const auto previous = neighbor == "absent" ? QByteArray() : contents(nearby);
            const auto extracted = extractedPath(received, png);
            const auto expected = QString(source).replace("image.png", extracted);
            Preferences prefs(inbox.filePath("settings.ini"));
            prefs.settings().setValue("editor/live-save", false);
            prefs.settings().setValue("editor/backup", false);
            prefs.settings().setValue("editor/reopen-last", true);

            auto verify = [&](MainWindow &window, const QString &stage) {
                auto *editor = window.editor();
                same(editor->manuscriptText(), expected);
                CHECK(contents(extracted) == png);
                editor->jumpTo(0);
                QApplication::processEvents();
                const auto screen = editor->viewport()->grab().toImage();
                bool visible = false;
                for (int y = 0; y < screen.height() && !visible; ++y)
                    for (int x = 0; x < screen.width() && !visible; ++x)
                        visible = screen.pixelColor(x, y) == red.pixelColor(0, 0);
                CHECK(visible);
                const auto copy = inbox.filePath(stage + ".docx");
                CHECK(exportFile(copy, Format::Docx, {}, editor, &error));
                samePixels(QImage::fromData(member(copy, "word/media/image1.png")), red);
                CHECK(member(copy, "word/document.xml").contains("wp:wrapSquare"));
                const auto decoy = inbox.filePath("Elsewhere/" + QFileInfo(extracted).fileName());
                CHECK(blue.save(decoy));
                const auto markdownCopy = inbox.filePath("Elsewhere/" + stage + ".md");
                CHECK(exportFile(markdownCopy, Format::Markdown, {}, editor, &error));
                const auto text = importFile(markdownCopy, Format::Markdown, {}, &error);
                const auto references = InlineReferences::parse(text);
                CHECK(error.isEmpty() && !references.isEmpty() && references.first().kind == InlineReferences::Kind::Image);
                same(references.first().address, extracted);
                samePixels(QImage(references.first().address), red);
                samePixels(QImage(decoy), blue);
            };

            const auto earlier = DocumentStore::recoveryDrafts();
            {
                MainWindow window(prefs);
                window.setAttribute(Qt::WA_DeleteOnClose, false);
                window.workspaceChanged = [](bool) {};
                window.show();
                importPicture(window, received, neighbor == "red");
                CHECK(window.findChild<QLabel *>("notice")->text().contains(QDir::toNativeSeparators(inbox.filePath("Harbor.images"))));
                verify(window, "Immediate");
                CHECK(!window.close());
                auto *dialog = window.findChild<QMessageBox *>("confirmClose");
                CHECK(dialog && dialog->defaultButton()->text().remove('&') == "Save and Close");
                dialog->defaultButton()->click();
                waitFor([&] { return !window.isVisible(); });
            }
            auto drafts = DocumentStore::recoveryDrafts();
            for (const auto &old : earlier) drafts.removeAll(old);
            CHECK(drafts.size() == 1 && contents(drafts.first()) == expected.toUtf8());
            MainWindow restored(prefs);
            restored.show();
            CHECK(restored.openDocumentInTab(drafts.first(), true));
            verify(restored, "Recovered");
            const auto saved = inbox.filePath("Mail.pretty.txt");
            saveCopy(restored, saved);
            CHECK(!QFileInfo::exists(drafts.first()));
            restored.closeCurrentTab();
            waitFor([&] { return restored.path().isEmpty(); });
            CHECK(restored.openDocumentInTab(saved));
            verify(restored, "Reopened");
            CHECK(blue.save(inbox.filePath("Elsewhere/image.png")));
            saveCopy(restored, inbox.filePath("Elsewhere/Renamed.pretty.txt"));
            verify(restored, "Renamed");
            CHECK(contents(original) == originalBytes && contents(sent) == sentBytes && contents(received) == sentBytes);
            CHECK(neighbor == "absent" ? !QFileInfo::exists(nearby) : contents(nearby) == previous);
        }

        // A regular file where the picture folder should be prevents extraction
        // even on systems that grant the test account full write permissions.
        const QDir blocked(tmp.filePath(name + " blocked"));
        CHECK(blocked.mkpath("."));
        CHECK(QFile::copy(sent, blocked.filePath(name)));
        CHECK(blue.save(blocked.filePath("image.png")));
        CHECK(QFile::copy(original, blocked.filePath("Harbor.images")));
        for (bool throughOpen : {false, true}) {
            Preferences prefs(blocked.filePath("settings.ini"));
            prefs.settings().setValue("editor/live-save", false);
            MainWindow window(prefs);
            window.show();
            importPicture(window, blocked.filePath(name), throughOpen);
            CHECK(window.findChild<QLabel *>("notice")->text().contains("Placeholders"));
            const auto text = window.editor()->manuscriptText();
            const auto refs = InlineReferences::parse(text);
            CHECK(refs.size() == 2 && refs.first().kind == InlineReferences::Kind::Image);
            same(text, QString(source).replace("image.png", refs.first().address));
            const auto path = blocked.filePath(throughOpen ? "Opened.pretty.txt" : "Imported.pretty.txt");
            saveCopy(window, path);
            const auto url = InlineReferences::resolve(refs.first().address, path);
            CHECK(!url.isLocalFile() && window.editor()->imageCache().load(url).isNull());
            CHECK(contents(blocked.filePath("Harbor.images")) == originalBytes);
        }
    }
}

void foreignRtf(const QTemporaryDir& tmp)
{
    QImage original(3,2,QImage::Format_RGB32);
    original.fill(Qt::cyan);
    QBuffer bytes;
    bytes.open(QIODevice::WriteOnly);
    CHECK(original.save(&bytes,"PNG"));
    const QByteArray source = R"RTF({\rtf1 See {\field{\*\fldinst HYPERLINK "https://example.com"}{\fldrslt \b Mercury}} {\pict\pngblip )RTF"
        + bytes.data().toHex()+"}}";
    QString error;
    const auto text = DocumentFormats::fromRtf(source,&error,tmp.filePath("foreign.rtf"));
    CHECK(error.isEmpty());
    const auto refs = InlineReferences::parse(text);
    CHECK(refs.size() == 2);
    same(refs[0].address,"https://example.com");
    CHECK(text.contains(u"◂Mercury▸"));
    CHECK(QImage(refs[1].address).size() == original.size());
}

void commands(const QTemporaryDir& tmp)
{
    Preferences prefs(tmp.filePath("settings.ini"));
    MainWindow window(prefs);
    window.show();
    window.editor()->loadText("A ◂bold▸ word.");
    window.editor()->selectRange(2,8);
    auto* link = window.findChild<QAction*>("editHyperlink");
    CHECK(link && link->isEnabled());
    QTimer::singleShot(0,[&] {
        auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
        CHECK(dialog);
        dialog->findChild<QLineEdit*>("linkAddress")->setText("https://example.com");
        dialog->accept();
    });
    link->trigger();
    const auto source = window.editor()->manuscriptText();
    same(PrettyText::analyze(source).words,"A bold word.");
    CHECK(InlineReferences::parse(source).size() == 1);
    const auto ref = InlineReferences::parse(source).first();
    window.editor()->jumpTo(ref.labelStart+2);
    QTimer::singleShot(0,[&] {
        auto* dialog = QApplication::activeModalWidget();
        CHECK(dialog);
        CHECK(dialog->findChild<QLineEdit*>("linkAddress")->text() == "https://example.com");
        dialog->findChild<QPushButton*>("removeLink")->click();
    });
    auto *edit = window.findChild<QAction *>("editExistingHyperlink");
    CHECK(edit && edit->isEnabled());
    edit->trigger();
    same(window.editor()->manuscriptText(),"A ◂bold▸ word.");
    window.editor()->undo();
    same(window.editor()->manuscriptText(),source);

    auto relink = [&](const QString& address) {
        QTimer::singleShot(0,[address] {
            auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
            CHECK(dialog);
            dialog->findChild<QLineEdit*>("linkAddress")->setText(address);
            dialog->accept();
        });
        link->trigger();
    };
    const QString overlap = QStringLiteral("One ◖ab◗ (old) ◂middle▸ ◖ef◗ (end) tail.");
    const QString relinked = QStringLiteral("One ◖a◗ (old)◖b ◂middle▸ e◗ (new)◖f◗ (end) tail.");
    window.editor()->loadText(overlap);
    window.editor()->selectRange(overlap.indexOf(u"ab")+1, overlap.indexOf(u"ef")+1);
    relink("new");
    same(window.editor()->manuscriptText(),relinked);
    same(PrettyText::analyze(relinked).words, "One ab middle ef tail.");
    same(DocumentFormats::fromRichText(*DocumentFormats::formattedDocument(window.editor())),relinked);
    window.editor()->undo();
    same(window.editor()->manuscriptText(),overlap);

    window.editor()->loadText("◖abcde◗ (old)");
    window.editor()->selectRange(2,5);
    relink("new");
    same(window.editor()->manuscriptText(),"◖a◗ (old)◖bcd◗ (new)◖e◗ (old)");

    // Inserting an illustration inside a linked label preserves destinations on
    // both sides and leaves a real image between them in the saved manuscript.
    window.editor()->loadText("Before ◖abcd◗ (notes) after");
    window.editor()->jumpTo(window.editor()->manuscriptText().indexOf(u"cd"));
    QTimer::singleShot(0,[] {
        auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
        CHECK(dialog);
        dialog->findChild<QLineEdit*>("imageAddress")->setText("port.png");
        dialog->accept();
    });
    auto* insertImage = window.findChild<QAction*>("insertImage");
    CHECK(insertImage && insertImage->isEnabled());
    insertImage->trigger();
    same(window.editor()->manuscriptText(),"Before ◖ab◗ (notes)● port.png ○◖cd◗ (notes) after");
    CHECK(InlineReferences::parse(window.editor()->manuscriptText()).size() == 3);

    auto table = PrettyTable::Table::create(1,2,40,PrettyTable::Border::Fine);
    CHECK(table && table->setCell(0,0,"first paragraph\nNew target here") && table->setCell(0,1,"side cell"));
    const auto layout = table->render();
    window.editor()->loadText(layout.lines.join(u'\n'));
    auto tablePosition = [&](int cellOffset) {
        const auto point = layout.source({0,0,cellOffset});
        return window.editor()->document()->findBlockByNumber(point.line).position()+point.offset;
    };
    const int targetOffset = table->rows[0][0].indexOf(u"target");
    window.editor()->selectRange(tablePosition(targetOffset),tablePosition(targetOffset+6));
    relink("destination");
    const auto changedTable = PrettyTable::parse(window.editor()->manuscriptText().split(u'\n'));
    CHECK(changedTable);
    same(changedTable->table.rows[0][0], "first paragraph\nNew ◖target◗ (destination) here");
    same(changedTable->table.rows[0][1], "side cell");

    const QString target = tmp.filePath("destination.pretty.txt");
    {
        QFile file(target);
        CHECK(file.open(QIODevice::WriteOnly));
        file.write(QStringLiteral("─ ─ Notes\nFirst\n─ ─ Notes\nSecond").toUtf8());
    }
    const QString origin = tmp.filePath("origin.pretty.txt");
    {
        QFile file(origin);
        CHECK(file.open(QIODevice::WriteOnly));
        file.write(QStringLiteral("Visit ◖notes◗ (destination.pretty.txt#tit2\"Notes\"[2]).").toUtf8());
    }
    CHECK(window.openDocumentInTab(origin));
    auto follow = [&] {
        window.editor()->jumpTo(9);
        QKeyEvent key(QEvent::KeyPress,Qt::Key_J,Qt::ControlModifier|Qt::ShiftModifier);
        QApplication::sendEvent(window.editor(),&key);
        QApplication::processEvents();
        CHECK(QFileInfo(window.path()).absoluteFilePath() == target);
        CHECK(window.editor()->textCursor().blockNumber() == 2);
    };
    follow();
    const int openTabs = window.tabCount();
    CHECK(window.openDocumentInTab(origin));
    follow();
    CHECK(window.tabCount() == openTabs);

    // A copy in a different folder must find the destination beside that copy,
    // including after the tab is closed and the new manuscript is reopened.
    CHECK(window.openDocumentInTab(origin));
    const auto folder = tmp.filePath("another");
    CHECK(QDir().mkpath(folder));
    const auto moved = QDir(folder).filePath("renamed.pretty.txt");
    const auto neighbor = QDir(folder).filePath("destination.pretty.txt");
    CHECK(QFile::copy(target,neighbor));
    QKeyEvent save(QEvent::KeyPress,Qt::Key_S,Qt::ControlModifier|Qt::ShiftModifier);
    QApplication::sendEvent(window.editor(),&save);
    auto* chooser = window.editor()->findChild<QFileDialog*>();
    CHECK(chooser);
    chooser->fileSelected(moved);
    chooser->hide();
    QElapsedTimer wait;
    wait.start();
    while (window.path() != moved && wait.elapsed() < 5000) QApplication::processEvents(QEventLoop::AllEvents,20);
    same(window.path(),moved);
    same(window.editor()->manuscriptFile(),moved);
    window.closeCurrentTab();
    QApplication::processEvents();
    CHECK(window.openDocumentInTab(moved));
    window.editor()->jumpTo(9);
    QKeyEvent jump(QEvent::KeyPress,Qt::Key_J,Qt::ControlModifier|Qt::ShiftModifier);
    QApplication::sendEvent(window.editor(),&jump);
    QApplication::processEvents();
    same(window.path(),neighbor);
    CHECK(window.editor()->textCursor().blockNumber() == 2);
}
}

int main(int argc,char** argv)
{
    QTemporaryDir tmp;
    CHECK(tmp.isValid());
    qputenv("XDG_DATA_HOME", QFile::encodeName(tmp.filePath("application-data")));
    QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
    QApplication app(argc,argv);
    syntax();
    addresses(tmp);
    webImage();
    renderingAndExport(tmp);
    markdown(tmp);
    pictureTransfers(tmp);
    foreignRtf(tmp);
    commands(tmp);
}
