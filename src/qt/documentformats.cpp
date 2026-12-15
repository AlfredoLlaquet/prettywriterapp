#include "documentformats.h"
#include "crumbwriterimport.h"
#include "referenceformats.h"
#include "formattables.h"
#include "macroman.h"
#include "inlinereferences.h"
#include "monoblock.h"
#include "manuscripttext.h"
#include "prettytext.h"
#include "writingspacing.h"
#include <QTextBoundaryFinder>
#include "manuscripteditor.h"

#include <QAbstractTextDocumentLayout>
#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>
#include <QPdfWriter>
#include <QPainter>
#include <QTextBlock>
#include <QTextLayout>
#include <QProcess>
#include <QRawFont>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <QStandardPaths>

#include <QTextDocument>
#include <QtEndian>
#include <glib.h>

namespace DocumentFormats {
namespace {
QByteArray convert(const QByteArray &input, const QByteArray &from, const QByteArray &to, QString *error)
{
    GError *failure = nullptr;
    gsize size = 0;
    char *result = pw_convert_text(input.constData(), input.size(), to.constData(), from.constData(), &size, &failure);
    if (!result) {
        *error = QObject::tr("Cannot convert %1 to %2. %3").arg(QString::fromLatin1(from), QString::fromLatin1(to),
                                                                QString::fromUtf8(failure->message));
        g_error_free(failure);
        return {};
    }
    QByteArray bytes(result, size);
    g_free(result);
    return bytes;
}

QString plainExport(ManuscriptEditor* editor, int width)
{
    static const QRegularExpression afterPeriod(QStringLiteral(R"(\. (?! ))"));
    QStringList output;
    const auto lines = editor->model().snapshotParagraphs();
    const bool generic = editor->model().isGeneric();
    for (int i = 0; i < lines.size(); ++i) {
        const auto block = editor->document()->findBlockByNumber(i);
        if (const auto mono = Monoblock::at(block)) {
            if (!mono->boundary(block)) output << lines[i];
            continue;
        }
        QString paragraph = lines[i];
        if (generic && PrettyTable::isOpening(paragraph)) {
            if (const auto grid = PrettyTable::parse(lines, i)) {
                auto table = grid->table;
                bool changed = false;
                for (auto& row : table.rows) {
                    for (auto& cell : row) {
                        auto visible = InlineReferences::plainText(cell);
                        if (cell != visible) { cell = visible; changed = true; }
                    }
                }
                output.append(changed && table.fitImportedContents() ? table.render().lines : grid->layout.lines);
                i += int(grid->layout.lines.size()) - 1;
                continue;
            }
        }
        paragraph = InlineReferences::plainText(paragraph);
        if (!width) {
            output.append(paragraph);
            continue;
        }
        paragraph.replace(afterPeriod, QStringLiteral(".  "));
        int start = 0, column = 0, lastSpace = -1;
        QTextBoundaryFinder glyphs(QTextBoundaryFinder::Grapheme, paragraph);
        int pos = 0;
        while (pos < paragraph.size()) {
            const int next = int(glyphs.toNextBoundary());
            const QStringView glyph = QStringView(paragraph).mid(pos, next - pos);
            const int cells = displayColumns(glyph, column);
            if (column > 0 && column + cells > width) {
                const bool atSpace = glyph == u" ";
                const int split = atSpace ? pos : lastSpace > start ? lastSpace : pos;
                output << paragraph.mid(start, split - start).trimmed();
                start = split;
                while (start < paragraph.size() && paragraph[start] == u' ')
                    ++start;
                pos = start;
                glyphs.setPosition(pos);
                column = 0;
                lastSpace = -1;
                continue;
            }
            if (glyph == u" ")
                lastSpace = pos;
            pos = next;
            column += cells;
        }
        if (start < paragraph.size() || paragraph.isEmpty())
            output << paragraph.mid(start);
    }
    return output.join(u'\n');
}

QString signatureEncoding(const QByteArray& bytes)
{
    for (const auto& pair : {std::pair{"fffe0000", "UTF-32LE"}, {"0000feff", "UTF-32BE"},
             {"fffe", "UTF-16LE"}, {"feff", "UTF-16BE"}, {"efbbbf", "UTF-8"}})
        if (bytes.startsWith(QByteArray::fromHex(pair.first)))
            return QString::fromLatin1(pair.second);
    return {};
}

QString decodeHtml(const QByteArray& bytes, QString* error)
{
    auto encoding = signatureEncoding(bytes);
    if (encoding.isEmpty()) {
        // Both <meta charset> and the older Content-Type declaration name
        // actual iconv encodings, including code pages outside Qt's codecs.
        static const QRegularExpression meta(
            QStringLiteral(R"(<meta\b[^>]*?\bcharset\s*=\s*['"]?\s*([a-z0-9._:-]+))"),
            QRegularExpression::CaseInsensitiveOption);
        encoding = meta.match(QString::fromLatin1(bytes.left(16384))).captured(1);
    }
    if (!encoding.isEmpty())
        return decode(bytes, encoding, error);
    const auto utf8 = decode(bytes, "UTF-8", error);
    return error->isEmpty() ? utf8 : decode(bytes, "Windows-1252", error);
}

bool canEmbed(const QFont &font)
{
    const auto table = QRawFont::fromFont(font).fontTable("OS/2");
    if (table.size() < 10) return true;
    // The PDF writer embeds subsets. Honor restricted, no-subset and bitmap-only flags.
    return !(qFromBigEndian<quint16>(table.constData() + 8) & (0x0002 | 0x0100 | 0x0200));
}

bool canEmbedTitleFonts(const QTextDocument &document)
{
    QSet<QFont> checked;
    for (auto block = document.begin(); block.isValid(); block = block.next()) {
        if (!block.blockFormat().headingLevel()) continue;
        for (auto it = block.begin(); !it.atEnd(); ++it) {
            const auto format = it.fragment().charFormat();
            if (format.isImageFormat()) continue;
            const auto font = format.font().resolve(document.defaultFont());
            if (checked.contains(font)) continue;
            if (!canEmbed(font)) return false;
            checked.insert(font);
        }
    }
    return true;
}

// When a paragraph spans pages, Qt 6.8 can paint the preceding page's last
// line again above the top margin. Clipping hides the ink, but a PDF reader
// can still copy that line twice. Keep Qt's line breaks, fonts and links.
// On each continuation page draw only the lines whose baselines belong there.
struct ContinuedParagraph {
    QTextBlock block;
    QPointF origin;
    int firstLine;
    int endLine;
};

QList<QList<ContinuedParagraph>> continuedParagraphs(QTextDocument &document, int pageCount)
{
    QList<QList<ContinuedParagraph>> pages(pageCount);
    if (pageCount < 2) return pages;
    const auto height = document.pageSize().height();
    auto *layout = document.documentLayout();
    for (auto block = document.begin(); block.isValid(); block = block.next()) {
        const auto *text = block.layout();
        const int lines = text->lineCount();
        if (lines < 2) continue;
        const auto origin = layout->blockBoundingRect(block).topLeft();
        const auto pageFor = [&](int index) {
            const auto line = text->lineAt(index);
            return qBound(0, int((origin.y() + line.y() + line.ascent()) / height), pageCount - 1);
        };
        const int firstPage = pageFor(0);
        if (firstPage == pageFor(lines - 1)) continue;
        for (int i = 1; i < lines;) {
            const int page = pageFor(i);
            const int start = i++;
            while (i < lines && pageFor(i) == page) ++i;
            if (page > firstPage) pages[page].append({block, origin, start, i});
        }
    }
    return pages;
}

// QTextDocument's native horizontal rule has one fixed stroke. Keep the
// paragraph and its page break in Qt's layout, then paint its actual style
// against the same available width as the surrounding prose.
bool printManuscript(QTextDocument& doc, QPdfWriter& pdf)
{
    ReferenceFormats::preparePdf(doc,pdf.width());
    struct Rule { QTextBlock block; PrettyText::DividerStyle style; };
    QList<Rule> rules;
    for (auto block = doc.begin(); block.isValid(); block = block.next()) {
        auto format = block.blockFormat();
        if (!format.hasProperty(DividerStyleProperty)) continue;
        rules.append({block, PrettyText::DividerStyle(format.intProperty(DividerStyleProperty))});
        format.clearProperty(QTextFormat::BlockTrailingHorizontalRulerWidth);
        QTextCursor(block).setBlockFormat(format);
    }
    auto* layout = doc.documentLayout();
    layout->setPaintDevice(&pdf);
    doc.setPageSize(QSizeF(pdf.width(), pdf.height()));
    QPainter painter(&pdf);
    bool ok = painter.isActive();
    const auto paper = ReferenceFormats::printPalette();
    const int count = doc.pageCount();
    auto continued = continuedParagraphs(doc, count);
    int nextRule = 0;
    for (int page = 0; ok && page < count; ++page) {
        if (page && !pdf.newPage()) { ok = false; break; }
        QAbstractTextDocumentLayout::PaintContext context;
        context.palette = paper;
        context.clip = QRectF(0, qreal(page) * pdf.height(), pdf.width(), pdf.height());
        painter.save();
        painter.translate(0, -context.clip.top());
        painter.setClipRect(context.clip);
        // Paint continuations first to preserve the PDF's reading order.
        // Exclude them from the normal draw only on this export page.
        painter.setPen(paper.color(QPalette::Text));
        for (auto &part : continued[page]) {
            for (int i = part.firstLine; i < part.endLine; ++i)
                part.block.layout()->lineAt(i).draw(&painter, part.origin);
            part.block.setVisible(false);
        }
        layout->draw(&painter, context);
        for (auto &part : continued[page]) part.block.setVisible(true);
        while (nextRule < rules.size()) {
            const auto& rule = rules[nextRule];
            const auto bounds = layout->blockBoundingRect(rule.block);
            const qreal y = bounds.center().y();
            if (y >= context.clip.bottom()) break;
            ++nextRule;
            const qreal unit = pdf.logicalDpiY() / 96.;
            auto stroke = [&](qreal offset, qreal thickness) {
                painter.fillRect(QRectF(bounds.left(), y + offset * unit, bounds.width(), thickness * unit), Qt::black);
            };
            if (rule.style == PrettyText::DividerStyle::Double) {
                stroke(-1.5, 1);
                stroke(0.5, 1);
            } else {
                const int thickness = rule.style == PrettyText::DividerStyle::Thick ? 3 : 1;
                stroke(-0.5 * thickness, thickness);
            }
        }
        painter.restore();
    }
    if (painter.isActive()) ok = painter.end() && ok;
    layout->setPaintDevice(nullptr);
    return ok;
}
}

QString decode(const QByteArray &input, const QString &encoding, QString *error)
{
    error->clear();
    const auto utf8 = convert(input, encoding.toLatin1(), "UTF-8", error);
    if (!error->isEmpty())
        return {};
    if (utf8.contains('\0')) {
        *error = QObject::tr("The decoded text contains a NUL character. Choose a different encoding.");
        return {};
    }
    auto text = QString::fromUtf8(utf8);
    if (text.startsWith(QChar::ByteOrderMark))
        text.remove(0, 1);
    return text.replace("\r\n", "\n").replace(u'\r', u'\n');
}

TextInspection inspectText(const QByteArray& bytes)
{
    TextInspection result;
    result.format = Format::Text;
    result.encoding = QStringLiteral("UTF-8");
    if (bytes.startsWith("%PDF-"))
        result.format = Format::Pdf;
    else if (bytes.startsWith("{\\rtf"))
        result.format = Format::Rtf;
    else if (bytes.startsWith("PK") && bytes.contains("word/document.xml"))
        result.format = Format::Docx;
    else if (bytes.startsWith("PK") && bytes.contains("content.xml")
        && bytes.contains("application/vnd.oasis.opendocument.text"))
        result.format = Format::Odt;
    if (result.format != Format::Text)
        return result;

    const auto signature = signatureEncoding(bytes);
    if (!signature.isEmpty() && signature != "UTF-8") {
        result.encoding = signature;
        result.encodingReason = QObject::tr("The byte-order mark identifies %1.").arg(signature);
    }
    QString error;
    QString text = decode(bytes, result.encoding, &error);
    if (!error.isEmpty() && result.encodingReason.isEmpty()) {
        result.encodingReason = QObject::tr("The bytes are not valid UTF-8 manuscript text. Several encodings may fit; check the preview.");
        for (const auto* candidate : {"Windows-1252", "ISO-8859-1"}) {
            text = decode(bytes, QString::fromLatin1(candidate), &error);
            if (error.isEmpty()) {
                result.encoding = QString::fromLatin1(candidate);
                break;
            }
        }
    }
    if (error.isEmpty()) {
        static const QRegularExpression htmlStart(QStringLiteral(R"(^\s*(?:<!doctype\s+html\b|<html\b))"),
            QRegularExpression::CaseInsensitiveOption);
        if (htmlStart.match(text).hasMatch())
            result.format = Format::Html;
        else
            result.wrapColumns = wrapWidth(text);
    }
    return result;
}

#ifndef Q_OS_MACOS
QString fromPdf(const QString &path, QString *error)
{
    QProcess process;
#ifdef Q_OS_WIN
    const QString program = QCoreApplication::applicationDirPath() + "/prettywriter-pdftext.exe";
    process.setWorkingDirectory(QCoreApplication::applicationDirPath());
    const QStringList arguments;
#else
    const QString program = QStandardPaths::findExecutable("pdftotext");
    const QStringList arguments{"-enc", "UTF-8", "-nopgbrk", "-", "-"};
#endif
    if (!QFileInfo::exists(program)) { *error = QObject::tr("The PDF text converter is unavailable."); return {}; }
    process.setStandardInputFile(QFileInfo(path).absoluteFilePath());
    process.start(program, arguments);
    if (!process.waitForStarted() || !process.waitForFinished(120000)) {
        *error = QObject::tr("Could not run the PDF converter. %1").arg(process.errorString());
        if (process.state() != QProcess::NotRunning) { process.kill(); process.waitForFinished(); }
        return {};
    }
    if (process.exitStatus() != QProcess::NormalExit || process.exitCode()) {
        const auto diagnostic = QString::fromLocal8Bit(process.readAllStandardError()).trimmed();
        *error = QObject::tr("PDF conversion failed (exit code %1). %2").arg(process.exitCode()).arg(diagnostic).trimmed();
        return {};
    }
    return QString::fromUtf8(process.readAllStandardOutput());
}
#endif

QString readCrumbWriterSource(const QString &path, QString *error)
{
    error->clear();
    if (!QFileInfo(path).isFile()) {
        *error = QObject::tr("The selected Crumb Writer manuscript is not a regular file: %1").arg(path);
        return {};
    }
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        *error = QObject::tr("Could not read %1. %2").arg(path, file.errorString());
        return {};
    }
    const auto bytes = file.readAll();
    if (file.error() != QFileDevice::NoError) {
        *error = QObject::tr("Could not read %1. %2").arg(path, file.errorString());
        return {};
    }
    const auto text = decode(bytes, QStringLiteral("UTF-8"), error);
    if (!error->isEmpty())
        *error = QObject::tr("%1 could not be read as a UTF-8 Crumb Writer manuscript. %2").arg(path, *error);
    return text;
}

QString importFile(const QString &path, Format format, const TextOptions &options, QString *error,
                   QString *pictureNotice)
{
    error->clear();
    if (pictureNotice) pictureNotice->clear();
    if (format == Format::CrumbWriter) {
        const auto source = readCrumbWriterSource(path, error);
        return error->isEmpty() ? CrumbWriterImport::convert(source, WritingSpacing{}.tabWidth).text : QString();
    }
    if (format == Format::Docx || format == Format::Odt)
        return fromOffice(path, format == Format::Odt, error, pictureNotice);
    if (format == Format::Pdf) {
        const auto text = fromPdf(path, error);
        if (text.trimmed().isEmpty() && error->isEmpty())
            *error = QObject::tr("This PDF has no extractable text. Image-only pages require OCR.");
        return text;
    }
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) { *error = file.errorString(); return {}; }
    const auto bytes = file.readAll();
    if (format == Format::Rtf) return fromRtf(bytes, error, path);
    QTextDocument document;
    if (format == Format::Html) {
        const QString html = decodeHtml(bytes, error);
        if (!error->isEmpty()) return {};
        if (auto own = fromPrettyHtml(html))
            return *own;
        document.setDefaultStyleSheet(QStringLiteral("h1,h2,h3,h4,h5,h6 { font-weight:normal }"));
        document.setHtml(html);
    } else if (format == Format::Markdown) {
        const auto markdown = decode(bytes, options.encoding, error);
        if (!error->isEmpty()) return {};
        return fromMarkdown(markdown, path);
    } else {
        const auto text = decode(bytes, options.encoding, error);
        return importText(text, options.fixed || format == Format::FixedText);
    }
    return fromRichText(document, format == Format::Markdown);
}

bool exportFile(const QString &path, Format format, const TextOptions &options, ManuscriptEditor *editor,
                QString *error, QString *notice)
{
    error->clear();
    if (notice) notice->clear();
    QSaveFile target(path);
    if (!target.open(QIODevice::WriteOnly)) { *error = target.errorString(); return false; }
    bool ok = true;
    if (format == Format::Text || format == Format::FixedText) {
        const auto text = plainExport(editor, format == Format::FixedText ? qMax(1, options.columns) : 0);
        const auto bytes = convert(text.toUtf8(), "UTF-8", options.encoding.toLatin1(), error);
        ok = error->isEmpty() && target.write(bytes) == bytes.size();
    } else {
        if ((format == Format::Pdf || format == Format::Docx || format == Format::Odt) && !ReferenceFormats::fetchForExport(editor)) {
            *error = QObject::tr("Export canceled.");
            return false;
        }
        auto doc = formattedDocument(editor);
        switch (format) {
        case Format::Html: {
            const auto html = toHtml(*doc);
            ok = target.write(html) == html.size();
            break;
        }
        case Format::Markdown: {
            const auto bytes = tableMarkdown(*doc, path, editor->manuscriptFile(), notice).toUtf8();
            ok = target.write(bytes) == bytes.size();
            break;
        }
        case Format::Docx: ok = writeDocx(&target, *doc, error); break;
        case Format::Odt: ok = writeOdt(&target, *doc, error); break;
        case Format::Pdf: {
            if (!canEmbed(doc->defaultFont())) {
                *error = QObject::tr("This font restricts embedding or subsetting. Select another font to export a PDF.");
                return false;
            }
            if (!canEmbedTitleFonts(*doc)) {
                *error = QObject::tr("The title font cannot be included in a PDF. Select a different title font in Settings → Generic mode.");
                return false;
            }
            QPdfWriter pdf(&target);
            pdf.setCreator("Pretty Writer™");
            pdf.setResolution(96);
            pdf.setPageSize(QPageSize(QPageSize::A4));
            pdf.setPageMargins(QMarginsF(20, 20, 20, 20), QPageLayout::Millimeter);
            ok = printManuscript(*doc, pdf);
            break;
        }
        default: ok = false;
        }
    }
    if (ok && target.commit()) return true;
    if (error->isEmpty()) *error = QObject::tr("Could not export %1. %2").arg(path, target.errorString());
    return false;
}
}
