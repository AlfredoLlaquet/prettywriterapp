#pragma once
#include <QMap>
#include <QTextFormat>
#include <QXmlStreamWriter>

class QTextBlock;
class QTextDocument;

namespace OfficeMedia {
using Parts = QMap<QString, QByteArray>;
inline const QString customNs = QStringLiteral("urn:thecrumbs:prettywriter:media:2");
inline const QString relationNs = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships");
class Writer {
public:
    Writer(const QTextDocument& document, bool odt);
    QString hyperlink(const QString& address);
    void namespaces(QXmlStreamWriter& xml) const;
    void odtStyles(QXmlStreamWriter& xml);
    void image(QXmlStreamWriter& xml, const QTextImageFormat& image, const QTextBlock& block);
    QByteArray relationships() const;
    QByteArray manifest() const;
    Parts assets;
private:
    const QTextDocument& document_;
    bool odt_;
    QMap<QString,QString> links_, pictures_, styles_, externalPictures_;
    int count_ = 0;
    QString imageFile(const QTextImageFormat& image);
};
QString pictureFolder(const QString &archivePath);
QString extract(const QString& archivePath, const QByteArray& bytes);
}
