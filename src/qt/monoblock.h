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
    bool boundary(const QTextBlock& block) const { return block == open || block == close; }
};

// Each boundary has 100 Unicode scalar values. Invalid language names have no
// representation. Unknown but representable names survive reading and saving.
QString opening(QStringView language = {});
const QString& closing();
std::optional<QString> openingLanguage(QStringView source);
struct SourceRange { int first, last; QString language; };
QList<SourceRange> sourceRanges(const QStringList& lines);
std::optional<Range> at(const QTextBlock& block);
quint64 structureVersion(const QTextDocument* document);
int boundaryCount(const QTextDocument* document);
}
