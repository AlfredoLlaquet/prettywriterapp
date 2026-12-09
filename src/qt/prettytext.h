#pragma once
#include <QList>
#include <QString>
#include <QStringView>
#include <QVector>
#include <optional>

namespace PrettyText {
enum Emphasis { Plain = 0, Bold = 1, Italic = 2 };
enum class DividerStyle { Fine, Thick, Double };
inline constexpr int dividerWidth = 100;
QString prefix(int style);
QString suffix(int style);
QString title(int style, QString markedContent);
int heading(QStringView line);
inline int prefixSize(int style) { return style ? 2 * qMax(1, style) : 0; }
const QString& rule(DividerStyle style = DividerStyle::Fine);
std::optional<DividerStyle> dividerStyle(QStringView line);
inline bool isRule(QStringView line) { return dividerStyle(line).has_value(); }
const QString& oldDivider();
QString upgradeDividers(const QString& text);

bool reserved(QChar ch);
QString escapeLiteral(QStringView text);
inline bool hasPresentation(QStringView text, bool generic)
{
    return (generic && (heading(text) || isRule(text))) || text.contains(u'\\')
        || text.contains(u'◃') || text.contains(u'◂') || text.contains(u'◖') || text.contains(u'●');
}
struct Span {
    int open, close, style;
};
struct Reference {
    int start, end; // Complete raw range, including the address.
    int first, last; // Visible range. An image occupies one writing position.
    QString opening, closing;
    bool image;
};
struct Line {
    QString words;
    QVector<int> source;
    QVector<quint8> styles;
    QList<Span> spans;
    QList<QPair<int, int>> footnotes;
    QList<Reference> references;
    int headingStyle = 0;
    bool horizontal = false;
    int visibleOffset(int sourceOffset) const;
    int caretAfter(int visibleOffset) const;
    int styleAtCaret(int sourceOffset) const;
    bool imageAt(int visibleOffset) const;
    bool insideFootnote(int sourceOffset) const;
    QString fragment(int first, int last) const;
    QString restyled(QStringView original, const QVector<quint8>& desired) const;
    QString replace(QStringView original, int start, int end, const QString& text, int style) const;
};
Line analyze(QStringView text, bool generic = true);
Line literalLine(QStringView text);
QString marked(QStringView words, const QVector<quint8>& styles);
// Join independently balanced inline fragments. The seam is a raw caret offset.
// A literal backslash immediately before a picture would quote its opening circle.
std::optional<QString> joinInline(QString left, QStringView right, int* seam = nullptr);
QString imageAfterBackslashMessage();
}
