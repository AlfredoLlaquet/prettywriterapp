#pragma once

#include "crumbwritercompanions.h"
#include <optional>

class QWidget;

namespace CrumbWriterImport {

struct PreparedManuscript {
    QString text;
    Companions companions;
    QStringList warnings;
    QString error;
};

// A canceled operation returns no draft and never opens or writes a manuscript.
std::optional<PreparedManuscript> prepare(QWidget *parent, const QString &path, int tabWidth);

} // namespace CrumbWriterImport
