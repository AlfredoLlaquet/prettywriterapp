#pragma once

#include <QStringView>
#include <QStringList>
#include <QTextBlock>
#include <optional>

class QTextDocument;

namespace Monoblock {
inline constexpr int boundaryWidth = 100;
struct Range {
    QTextBlock open, close;
    QString language; // An empty name denotes Text.
    bool counted = false;
    QTextBlock first() const { return counted ? open.previous() : open; }
    bool boundary(const QTextBlock& block) const { return block == open || block == close || (counted && block == open.previous()); }
};

// Each boundary has 100 Unicode scalar values. Invalid language names have no
// representation. Unknown but representable names survive reading and saving.
QString opening(QStringView language = {});
const QString& closing();
std::optional<QString> openingLanguage(QStringView source);
struct SourceRange {
    int first, last; // Opening and closing lines, numbered from zero.
    QString language;
    bool counted = false;
    int start() const { return first - int(counted); }
};
bool mayAffectPairing(QStringView line);
bool needsCount(const QStringList& body);
void preserveBoundaries(const Range& range);
QString lineCount(int lines);
QStringList enclose(const QString& openingLine, const QStringList& body, bool keepCount = false);
QList<SourceRange> sourceRanges(const QStringList& lines);
std::optional<Range> at(const QTextBlock& block);
quint64 structureVersion(const QTextDocument* document);
int boundaryCount(const QTextDocument* document);
}
