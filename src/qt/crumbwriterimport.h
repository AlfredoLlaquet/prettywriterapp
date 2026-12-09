#pragma once

#include <QStringList>
#include <QStringView>
#include <QVector>
#include <functional>
#include <optional>

namespace CrumbWriterImport {

struct Result {
    QString text;
    // Entry i is the 1-based destination of the old manuscript's line i + 1.
    QVector<int> lines;
    QStringList warnings;
};

// The document decoder supplies UTF-8 text with line endings normalized to LF.
Result convert(const QString &source, int tabWidth);
// Reports completed source lines and the total (both zero before counting).
// A false return stops conversion. A canceled import has no partial manuscript.
using Progress = std::function<bool(int sourceLine, int lineCount)>;
std::optional<Result> convert(const QString &source, int tabWidth, const Progress &progress);
// One v1 paragraph, including a table cell paragraph, with no heading interpretation.
// visibleSource, if requested, maps each visible UTF-16 unit to its v1 source index.
QString inlineText(QStringView source, QVector<int> *visibleSource = nullptr,
                   bool *footnoteStyleLost = nullptr);

} // namespace CrumbWriterImport
