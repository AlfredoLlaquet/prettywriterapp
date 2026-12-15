#pragma once
#include "inlinereferences.h"
#include "prettytext.h"
#include <QTextBlock>
#include <QTextCharFormat>

class ManuscriptEditor;
class QPalette;
class QTextCursor;
class QTextDocument;
class QXmlStreamWriter;
namespace ReferenceFormats {
constexpr int ImageOptionsProperty = QTextFormat::UserProperty + 80;
constexpr int ImageAddressProperty = QTextFormat::UserProperty + 81;
constexpr int ImageUnavailableProperty = QTextFormat::UserProperty + 82;
constexpr int BareLinkProperty = QTextFormat::UserProperty + 83;
constexpr int OriginalAddressProperty = QTextFormat::UserProperty + 84;
constexpr int BookmarksProperty = QTextFormat::UserProperty + 85;
constexpr int ImageResolvedProperty = QTextFormat::UserProperty + 86;
constexpr int LinkStartProperty = QTextFormat::UserProperty + 87;
constexpr int UnresolvedLinkProperty = QTextFormat::UserProperty + 88;
constexpr int BookmarkAddressesProperty = QTextFormat::UserProperty + 89;
bool fetchForExport(ManuscriptEditor* editor);
QString originalAddress(const QTextCharFormat& format);
void resolveDestinations(QTextDocument& document, const QString& manuscript);
constexpr qreal pageWidth = (210. - 40.) / 25.4 * 96.;
struct Span {
    InlineReferences::Reference ref;
    int first, last;
    bool bare = false;
};
QList<Span> spans(const QString& source, const PrettyText::Line& parsed);
const Span* at(const QList<Span>& spans, int offset, int& limit);
void insert(QTextCursor& cursor, const QString& words, QTextCharFormat format, const Span* span,
            const ManuscriptEditor* editor, qreal available = pageWidth);
QString fromBlock(const QTextBlock& block, bool markdown = false);
QString imageSource(const QTextImageFormat& image);
InlineReferences::ImageOptions options(const QTextImageFormat& image);
QPalette printPalette();
bool isPictureParagraph(const QTextBlock& block);
qreal availableWidth(const QTextCursor& cursor, qreal page, qreal cellPadding);
QSizeF pictureSize(const QTextDocument& document, const QTextImageFormat& image, qreal available);
void preparePdf(QTextDocument& document, qreal available);
QList<QPair<int,int>> centerLines(const QTextBlock& block, int start, int end, qreal sideWidth, qreal height);
void writeHtmlImage(QXmlStreamWriter& xml, const QTextImageFormat& image, bool inCenterGrid = false);
}
