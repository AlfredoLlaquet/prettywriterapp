#pragma once
#include <QFont>
#include "prettytext.h"
#include <QString>
#include <QTextFormat>
#include <optional>
#include <memory>
class ManuscriptEditor;
class QTextDocument;
class QIODevice;
class QDomDocument;
class QWidget;
class QXmlStreamWriter;
namespace DocumentFormats {
constexpr int MainTitleProperty = QTextFormat::UserProperty + 8;
constexpr int ExplicitEmphasisProperty = QTextFormat::UserProperty + 9;
constexpr int RecordEmphasisProperty = QTextFormat::UserProperty + 10;
constexpr int DividerStyleProperty = QTextFormat::UserProperty + 42;
constexpr int NativeTableLineProperty = QTextFormat::UserProperty + 43;
bool readFormattedXml(const QByteArray& data, QDomDocument& doc);
void writeHtmlDivider(QXmlStreamWriter& xml, PrettyText::DividerStyle style);
QByteArray toHtml(const QTextDocument& document);
std::optional<QString> fromPrettyHtml(const QString& html);
enum class Format { Docx, Odt, Html, Markdown, Pdf, Rtf, Text, FixedText, CrumbWriter };
struct TextOptions {
    QString encoding = QStringLiteral("UTF-8");
    int columns = 80;
    bool fixed = false;
};
struct TextInspection {
    QString encoding;
    QString encodingReason;
    int wrapColumns = 0;
    Format format = Format::Text;
};
TextInspection inspectText(const QByteArray& bytes);
bool chooseDecoder(QWidget* parent, const QByteArray& bytes, const TextInspection& inspection, QString* encoding);
int displayColumns(QStringView text, int startColumn = 0);
int wrapWidth(const QString& text);
QString importText(QString text, bool fixed);
QString decode(const QByteArray &bytes, const QString &encoding, QString *error);
QString readCrumbWriterSource(const QString &path, QString *error);
QString importFile(const QString &path, Format format, const TextOptions &options, QString *error,
                   QString *pictureNotice = nullptr);
bool exportFile(const QString &path, Format format, const TextOptions &options, ManuscriptEditor *editor,
                QString *error, QString *notice = nullptr);
std::unique_ptr<QTextDocument> formattedDocument(ManuscriptEditor *editor);
QString fromRichText(const QTextDocument &document, bool markdown = false);
QString fromOffice(const QString &path, bool odt, QString *error, QString *pictureNotice = nullptr);
bool writeOdt(QIODevice *target, const QTextDocument &document, QString *error);
bool writeDocx(QIODevice *target, const QTextDocument &document, QString *error);
QString fromRtf(const QByteArray &bytes, QString *error, const QString& sourcePath = {});
QString fromPdf(const QString &path, QString *error);
}
