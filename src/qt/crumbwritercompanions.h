#pragma once

#include "formatcompanion.h"

#include <QStringList>
#include <functional>

namespace CrumbWriterImport {

struct Companions {
    QVector<FormatCompanion::Sidecar> files;
    QStringList imported, missing, warnings;
};

// Old companions append their suffix to the full source filename. Keep their
// bytes in the imported tab until the writer chooses its new manuscript name.
Companions readCompanions(const QString &sourcePath, const QString &originalText,
                          const QString &convertedText, const QVector<int> &lines,
                          const std::function<bool(int, const QString &)> &progress = {});

} // namespace CrumbWriterImport
