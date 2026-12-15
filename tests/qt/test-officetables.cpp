#include "documentformats.h"
#include "inlinereferences.h"
#include "manuscripteditor.h"
#include "prettytable.h"

#include <QApplication>
#include <QDomDocument>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QMap>
#include <QTemporaryDir>
#include <archive.h>
#include <archive_entry.h>
#include <cstdio>
#include <cstdlib>

namespace {
void require(bool ok, const QString &why)
{
    if (!ok) {
        std::fprintf(stderr, "%s\n", qPrintable(why));
        std::exit(1);
    }
}

QByteArray readPart(const QString &path, const QByteArray &name)
{
    std::unique_ptr<archive, decltype(&archive_read_free)> zip(archive_read_new(), archive_read_free);
    archive_read_support_format_zip(zip.get());
    require(archive_read_open_filename(zip.get(), QFile::encodeName(path).constData(), 65536) == ARCHIVE_OK, path);
    archive_entry *entry;
    while (archive_read_next_header(zip.get(), &entry) == ARCHIVE_OK) {
        if (archive_entry_pathname(entry) != name) continue;
        QByteArray xml(archive_entry_size(entry), Qt::Uninitialized);
        require(archive_read_data(zip.get(), xml.data(), xml.size()) == xml.size(), "Read exported Office XML");
        return xml;
    }
    require(false, "Missing Office XML part");
    return {};
}

void writeParts(const QString &path, const QMap<QByteArray, QByteArray> &parts)
{
    std::unique_ptr<archive, decltype(&archive_write_free)> zip(archive_write_new(), archive_write_free);
    archive_write_set_format_zip(zip.get());
    require(archive_write_open_filename(zip.get(), QFile::encodeName(path).constData()) == ARCHIVE_OK, path);
    for (auto part = parts.cbegin(); part != parts.cend(); ++part) {
        std::unique_ptr<archive_entry, decltype(&archive_entry_free)> entry(archive_entry_new(), archive_entry_free);
        archive_entry_set_pathname(entry.get(), part.key().constData());
        archive_entry_set_filetype(entry.get(), AE_IFREG);
        archive_entry_set_size(entry.get(), part.value().size());
        require(archive_write_header(zip.get(), entry.get()) == ARCHIVE_OK &&
                archive_write_data(zip.get(), part.value().constData(), part.value().size()) == part.value().size(),
                "Write the edited part of the Office document");
    }
    require(archive_write_close(zip.get()) == ARCHIVE_OK, path);
}

void writePart(const QString &path, const QByteArray &name, const QByteArray &xml)
{
    writeParts(path, {{name, xml}});
}

void roundTrip(const QTemporaryDir &directory, bool odt, PrettyTable::Border border)
{
    using namespace DocumentFormats;
    auto model = *PrettyTable::Table::create(2, 2, 32, border);
    require(model.setColumnWidth(0, 10), "uneven column widths");
    model.rows[0] = {QStringLiteral("◂Hello▸"), QStringLiteral("◃First\nsecond▹")};
    model.rows[1] = {QStringLiteral("◃blue▹"), QStringLiteral("1. Pear  \n\n2. Plum ")};
    const auto grid = model.render().lines.join(u'\n');
    const auto source = grid + "\n\nBetween\n" + grid;
    ManuscriptEditor editor;
    editor.loadText(source);
    QString error;
    const auto format = odt ? Format::Odt : Format::Docx;
    const auto member = odt ? QByteArrayLiteral("content.xml") : QByteArrayLiteral("word/document.xml");
    const auto path = directory.filePath(odt ? "tables.odt" : "tables.docx");
    require(exportFile(path, format, {}, &editor, &error), error);
    const auto xml = readPart(path, member);
    QDomDocument doc;
    require(readFormattedXml(xml, doc), "Valid native Office XML");
    const auto tables = doc.elementsByTagName(odt ? "table:table" : "w:tbl");
    require(tables.size() == 2, "Two native Office tables");
    const auto firstTable = tables.at(0).toElement();
    require(firstTable.elementsByTagName(odt ? "table:table-cell" : "w:tc").size() == 4, "Four editable cells");
    require(firstTable.elementsByTagName(odt ? "text:p" : "w:p").size() == 7,
            "A hard line break or a blank line in a cell becomes a native paragraph");
    require(!xml.contains(QStringLiteral("┌").toUtf8()) && !xml.contains(QStringLiteral("┏").toUtf8())
            && !xml.contains(QStringLiteral("╔").toUtf8()), "Native table has no literal grid hidden in it");
    const auto imported = importFile(path, format, {}, &error);
    require(imported == source, QString("Grid round trip failed for %1, border %2\nExpected [%3]\nActual [%4]\n%5")
            .arg(path).arg(int(border)).arg(source, imported, error));
    auto edited = xml;
    edited.replace("Hello", "World");
    writePart(path, member, edited);
    const auto changed = importFile(path, format, {}, &error);
    auto expected = source;
    expected.replace("Hello", "World");
    require(changed == expected, QStringLiteral("An external cell edit, its bold, and its location survive import"));
    // Change the real native measurements of the first column and keep the
    // text untouched, as an Office editor does when the column is resized.
    auto resized = xml;
    if (odt) resized.replace("style:column-width=\"48pt\"", "style:column-width=\"52pt\"");
    else resized.replace("<w:gridCol w:w=\"960\"", "<w:gridCol w:w=\"1040\"");
    require(resized != xml, "Find the exported column measurement");
    writePart(path, member, resized);
    const auto newSize = importFile(path, format, {}, &error);
    const auto parsed = PrettyTable::parse(newSize.split(u'\n'));
    require(parsed && parsed->table.widths[0] == 11 && parsed->table.rows[0][1] == model.rows[0][1],
            "External column resizing and multiline emphasis survive import");
}
void externallyWidenedCell(const QTemporaryDir &directory, bool odt)
{
    using namespace DocumentFormats;
    auto model = *PrettyTable::Table::create(1, 1, 5, PrettyTable::Border::Fine);
    model.rows[0][0] = "X";
    ManuscriptEditor editor;
    editor.loadText(model.render().lines.join(u'\n'));
    const auto path = directory.filePath(odt ? "narrow.odt" : "narrow.docx");
    const auto member = odt ? QByteArrayLiteral("content.xml") : QByteArrayLiteral("word/document.xml");
    const auto format = odt ? Format::Odt : Format::Docx;
    QString error;
    require(exportFile(path, format, {}, &editor, &error), error);
    auto xml = readPart(path, member);
    xml.replace(">X<", QStringLiteral(">🔴<").toUtf8());
    writePart(path, member, xml);
    const auto source = importFile(path, format, {}, &error);
    const auto parsed = PrettyTable::parse(source.split(u'\n'));
    require(parsed && parsed->table.widths == QList<int>{2} && parsed->table.rows[0][0] == QStringLiteral("🔴"),
            "A wide external character widens its native one-position column on import");
}

void cellPictures(bool odt)
{
    using namespace DocumentFormats;
    QTemporaryDir directory;
    require(directory.isValid(), "Create a temporary folder for pictures");
    const QDir folder(directory.path());
    require(folder.mkpath("North") && folder.mkpath("South"), "Create two picture folders");
    QImage red(90, 40, QImage::Format_RGB32), blue(45, 60, QImage::Format_RGB32);
    red.fill(Qt::red);
    blue.fill(Qt::blue);
    require(red.save(folder.filePath("North/image.png")) && blue.save(folder.filePath("South/image.png")),
            "Write two different pictures with the same filename");
    auto table = *PrettyTable::Table::create(1, 2, 64, PrettyTable::Border::Fine);
    table.rows[0][0] = "A ● (25%,>,~) North/image.png ○● (25%,>,~) North/image.png ○ then ● (60x20,|,-) North/image.png ○.";
    table.rows[0][1] = "◖Map◗ (https://example.org/map) ● South/image.png ○";
    ManuscriptEditor writer;
    writer.setManuscriptFile(folder.filePath("Harbor.pretty.txt"));
    writer.loadText(table.render().lines.join(u'\n'));
    const auto path = folder.filePath(odt ? "Harbor.odt" : "Harbor.docx");
    const auto format = odt ? Format::Odt : Format::Docx;
    QString error, notice;
    require(exportFile(path, format, {}, &writer, &error), error);

    // Both pictures claim the same old address. Only the native drawing
    // references distinguish the red picture from the blue one.
    const QByteArray body = odt ? "content.xml" : "word/document.xml";
    const QByteArray prefix = odt ? "Pictures/" : "word/media/";
    const auto first = prefix + "image1.png", second = prefix + "image2.png";
    auto content = readPart(path, body);
    content.replace("North/image.png", "image.png").replace("South/image.png", "image.png");
    QMap<QByteArray, QByteArray> parts{{body, content}, {first, readPart(path, first)}, {second, readPart(path, second)}};
    if (!odt) parts.insert("word/_rels/document.xml.rels", readPart(path, "word/_rels/document.xml.rels"));
    writeParts(path, parts);
    const auto readCells = [&] {
        const auto text = importFile(path, format, {}, &error, &notice);
        require(error.isEmpty(), error);
        const auto grid = PrettyTable::parse(text.split(u'\n'));
        require(grid && grid->table.widths == table.widths && grid->table.rows.size() == 1, "Keep the original grid");
        return grid->table.rows.first();
    };

    const auto cells = readCells();
    const auto left = InlineReferences::parse(cells[0]), right = InlineReferences::parse(cells[1]);
    require(left.size() == 3 && right.size() == 2, "Keep both adjacent pictures, the other pictures and the link in their cells");
    const auto redFile = left.first().address, blueFile = right.last().address;
    require(cells[0] == QString(table.rows[0][0]).replace("North/image.png", redFile)
            && cells[1] == QString(table.rows[0][1]).replace("South/image.png", blueFile),
            "Preserve text, link, size, alignment and wrapping in both cells");
    require(QImage(redFile).convertToFormat(QImage::Format_RGB32) == red &&
            QImage(blueFile).convertToFormat(QImage::Format_RGB32) == blue, "Keep every pixel of each picture");
    const QDir pictures(folder.filePath("Harbor.images"));
    require(pictures.entryList(QDir::Files).size() == 2 && readCells() == cells, "Reuse only identical pictures");
    require(blue.save(redFile), "Simulate someone replacing one of the extracted pictures");
    const auto changed = readCells();
    const auto newRed = InlineReferences::parse(changed[0]).first().address;
    require(newRed != redFile && QImage(newRed).convertToFormat(QImage::Format_RGB32) == red
            && QImage(redFile).convertToFormat(QImage::Format_RGB32) == blue && changed[1] == cells[1],
            "Keep the writer's replacement and extract the original to an unused path");
    require(readCells() == changed && pictures.entryList(QDir::Files).size() == 3, "Reuse the verified second path");

    require(blue.save(folder.filePath("image.png")), "Place an unrelated picture near the received document");
    for (bool damaged : {true, false}) {
        if (damaged) parts[first].truncate(32);
        else parts.remove(first);
        writeParts(path, parts);
        const auto partial = readCells();
        const auto missing = InlineReferences::parse(partial[0]);
        require(notice.contains("Placeholders") && missing.size() == 3 && partial[1] == cells[1],
                "A damaged or missing picture leaves all other pictures and links intact");
        require(!InlineReferences::resolve(missing.first().address, path).isLocalFile() &&
                !InlineReferences::resolve(missing.last().address, path).isLocalFile(),
                "A placeholder must never resolve to the unrelated local picture");
    }
}

void relativeOdt(const QTemporaryDir &directory)
{
    const auto path = directory.filePath("relative.odt");
    const QByteArray xml = R"(<office:document-content xmlns:office="office" xmlns:style="style" xmlns:table="table" xmlns:text="text">
<office:automatic-styles>
 <style:style style:name="Wide" style:family="table-column"><style:table-column-properties style:rel-column-width="65535*"/></style:style>
 <style:style style:name="WideChild" style:family="table-column" style:parent-style-name="Wide"/>
 <style:style style:name="Narrow" style:family="table-column"><style:table-column-properties style:rel-column-width="21845*"/></style:style>
</office:automatic-styles><office:body><office:text><table:table>
 <table:table-column table:style-name="WideChild"/><table:table-column table:style-name="Narrow"/>
 <table:table-row table:number-rows-repeated="2"><table:table-cell table:number-columns-repeated="2"><text:p>word</text:p></table:table-cell></table:table-row>
</table:table></office:text></office:body></office:document-content>)";
    writePart(path, "content.xml", xml);
    QString error;
    const auto text = DocumentFormats::importFile(path, DocumentFormats::Format::Odt, {}, &error);
    const auto parsed = PrettyTable::parse(text.split(u'\n'));
    require(parsed && parsed->table.width() == 100 && parsed->table.widths[0] > 2 * parsed->table.widths[1] &&
            parsed->table.rows == QList<QStringList>{{"word","word"},{"word","word"}},
            "Foreign ODT with inherited relative widths and compressed repeated rows/cells");
}
}

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    QTemporaryDir dir;
    require(dir.isValid(), "Temporary Office test directory");
    using Border = PrettyTable::Border;
    for (bool odt : {false, true})
        for (auto style : {Border::Fine, Border::Thick, Border::Mixed, Border::Double})
            roundTrip(dir, odt, style);
    externallyWidenedCell(dir, false);
    externallyWidenedCell(dir, true);
    cellPictures(false);
    cellPictures(true);
    relativeOdt(dir);
    std::puts("Editable Office tables, native borders, unequal widths, cell formatting and external edits passed.");
}
