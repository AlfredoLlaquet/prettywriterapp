#include "documentformats.h"
#include "officemedia.h"
#include <QBuffer>
#include <QImageReader>
#include <QSet>
#include <QHash>
#include <QRegularExpression>
#include <QTextCursor>
#include <QTextDocument>
#include <cctype>

QString DocumentFormats::fromRtf(const QByteArray &data, QString *error, const QString& sourcePath)
{
    if (!data.startsWith("{\\rtf")) { *error = QObject::tr("The file is not an RTF document."); return {}; }
    struct Field { QByteArray instruction; QString address; };
    struct Picture { QByteArray hex, binary; int width = 0, height = 0; };
    struct State {
        std::shared_ptr<Field> field;
        std::shared_ptr<Picture> picture;
        bool instruction = false, result = false;
        bool skip = false, italic = false, bold = false, stylesheet = false;
        int fallback = 1, codepage = 1252, style = -1, heading = 0;
        QByteArray styleName;
    };
    QHash<int, int> styleHeadings;
    State current;
    QList<State> stack;
    QTextDocument document;
    QTextCursor cursor(&document);
    QByteArray text;
    int remaining = 0;
    auto insert = [&](const QString &s) {
        if (current.skip) return;
        QTextCharFormat fmt;
        if (current.result && current.field && !current.field->address.isEmpty()) {
            fmt.setAnchor(true);
            fmt.setAnchorHref(current.field->address);
        }
        fmt.setFontItalic(current.italic);
        fmt.setFontWeight(current.bold ? QFont::Bold : QFont::Normal);
        cursor.insertText(s, fmt);
    };
    auto flush = [&] {
        if (!text.isEmpty() && !current.skip && error->isEmpty()) insert(decode(text, "CP" + QString::number(current.codepage), error));
        text.clear();
    };
    auto byte = [&](char value) {
        if (remaining) --remaining;
        else if (current.instruction && current.field) current.field->instruction += value;
        else if (current.picture && std::isxdigit(static_cast<unsigned char>(value))) current.picture->hex += value;
        else if (current.stylesheet && current.style >= 0 && current.styleName.size() < 128) current.styleName += value;
        else if (!current.skip) text += value;
    };
    static const QSet<QByteArray> destinations = {"fonttbl","colortbl","stylesheet","info","pict","object","header","footer",
        "headerl","headerr","footerl","footerr","filetbl","listtable","listoverridetable","themedata","fldinst","datastore"};
    for (qsizetype i = 0; i < data.size() && error->isEmpty();) {
        const char c = data.at(i++);
        if (c == '{') { flush(); stack.append(current); continue; }
        if (c == '}') {
            flush();
            if (stack.isEmpty()) { *error = QObject::tr("Unbalanced RTF group."); break; }
            if (current.stylesheet && current.style >= 0 && current.style != stack.last().style) {
                int level = current.heading;
                if (!level) {
                    static const QRegularExpression name(QStringLiteral("^heading\\s+([1-6])\\s*;$"),
                                                          QRegularExpression::CaseInsensitiveOption);
                    level = qMin(5, name.match(QString::fromLatin1(current.styleName).trimmed()).captured(1).toInt());
                }
                styleHeadings.insert(current.style, level);
            }
            if (current.instruction && !stack.last().instruction && current.field) {
                static const QRegularExpression target(QStringLiteral(R"PW(^\s*HYPERLINK\s+(?:"([^"]+)"|(\S+)))PW"),
                    QRegularExpression::CaseInsensitiveOption);
                const auto match = target.match(QString::fromLocal8Bit(current.field->instruction));
                current.field->address = match.captured(1).isEmpty() ? match.captured(2) : match.captured(1);
            }
            if (current.picture && current.picture != stack.last().picture) {
                const auto bytes = current.picture->binary.isEmpty() ? QByteArray::fromHex(current.picture->hex) : current.picture->binary;
                QString address;
                if (!sourcePath.isEmpty()) address = OfficeMedia::extract(sourcePath,bytes);
                else {
                    QBuffer image;
                    image.setData(bytes);
                    image.open(QIODevice::ReadOnly);
                    const auto type = QImageReader::imageFormat(&image);
                    if (!type.isEmpty()) address = "data:image/"+QString::fromLatin1(type)+";base64,"+QString::fromLatin1(bytes.toBase64());
                }
                if (!address.isEmpty()) {
                    QTextImageFormat img;
                    img.setName(address);
                    if (current.picture->width && current.picture->height) {
                        img.setWidth(current.picture->width / 15.);
                        img.setHeight(current.picture->height / 15.);
                    }
                    cursor.insertImage(img);
                }
            }
            current = stack.takeLast(); continue;
        }
        if (c == '\r' || c == '\n') continue;
        if (c != '\\') { byte(c); continue; }
        if (i >= data.size()) break;
        const char control = data.at(i++);
        if (control == '\'' && i + 2 <= data.size()) {
            bool ok;
            const int ch = data.mid(i,2).toInt(&ok,16);
            if (ok) byte(char(ch)); else *error = QObject::tr("Invalid RTF hexadecimal escape.");
            i += 2; continue;
        }
        if (control == '\\' || control == '{' || control == '}') { byte(control); continue; }
        flush();
        if (!std::isalpha(static_cast<unsigned char>(control))) {
            if (control == '*') current.skip = true;
            else if (remaining) --remaining;
            else if (control == '~') insert(QString(QChar(0xa0)));
            else if (control == '_') insert(QString(QChar(0x2011)));
            continue;
        }
        const auto start = i-1;
        while (i < data.size() && std::isalpha(static_cast<unsigned char>(data[i]))) ++i;
        const auto word = data.mid(start, i-start);
        const auto numberStart = i;
        if (i < data.size() && data[i] == '-') ++i;
        while (i < data.size() && std::isdigit(static_cast<unsigned char>(data[i]))) ++i;
        const int value = i == numberStart ? 1 : data.mid(numberStart,i-numberStart).toInt();
        if (i < data.size() && data[i] == ' ') ++i;
        if (word == "field" && !current.skip) current.field = std::make_shared<Field>();
        if (word == "fldinst" && current.field) current.instruction = true;
        if (word == "fldrslt" && current.field) current.result = true;
        if (word == "pict" && !current.skip) current.picture = std::make_shared<Picture>();
        if (current.picture && word == "picwgoal") current.picture->width = value;
        if (current.picture && word == "pichgoal") current.picture->height = value;
        if (word == "stylesheet") current.stylesheet = true;
        if (destinations.contains(word)) { current.skip = true; continue; }
        if (current.stylesheet) {
            if (word == "s") { current.style = value; current.styleName.clear(); }
            if (word == "outlinelevel") current.heading = value >= 0 && value <= 5 ? qMin(value + 1, 5) : 0;
            continue;
        }
        if (word == "bin") {
            const auto length = qBound(qsizetype(0),qsizetype(value),data.size()-i);
            if (current.picture) current.picture->binary += data.mid(i,length);
            i += length;
            continue;
        }
        if (current.skip) continue;
        if (word == "i") current.italic = value != 0;
        else if (word == "b") current.bold = value != 0;
        else if (word == "plain") current.italic = current.bold = false;
        else if (word == "ansicpg") current.codepage = value;
        else if (word == "uc") current.fallback = qBound(0,value,32);
        else if (word == "u") { insert(QString(QChar(quint16(value)))); remaining = current.fallback; }
        else if (word == "par" || word == "line") cursor.insertBlock();
        else if (word == "tab") insert("\t");
        else if (word == "emdash") insert(QString(QChar(0x2014)));
        else if (word == "endash") insert(QString(QChar(0x2013)));
        else if (word == "bullet") insert("*");
        else if (word == "lquote" || word == "rquote") insert(QString(QChar(word == "lquote" ? 0x2018 : 0x2019)));
        else if (word == "ldblquote" || word == "rdblquote") insert(QString(QChar(word == "ldblquote" ? 0x201c : 0x201d)));
        else if (word == "outlinelevel" || word == "pard" || word == "s") {
            auto fmt = cursor.blockFormat();
            const int outline = value >= 0 && value <= 5 ? qMin(value + 1, 5) : 0;
            fmt.setHeadingLevel(word == "s" ? styleHeadings.value(value) : word == "pard" ? 0 : outline);
            cursor.setBlockFormat(fmt);
        }
    }
    flush();
    if (!stack.isEmpty() && error->isEmpty()) *error = QObject::tr("The RTF document ends inside a group.");
    return error->isEmpty() ? fromRichText(document) : QString();
}
