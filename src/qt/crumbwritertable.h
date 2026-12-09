#pragma once

#include <QStringList>
#include <QVector>
#include <functional>
#include <optional>

namespace CrumbWriterImport {

struct TableConversion {
    QStringList lines;
    // One entry per source line, pointing to a 1-based line of this converted table.
    QVector<int> lineMap;
    QStringList warnings;
};

std::optional<TableConversion> convertTable(const QStringList &source, int first, int tabWidth,
                                            const std::function<bool(int)> &progress = {});

} // namespace CrumbWriterImport
