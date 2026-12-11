#pragma once
#include "inlinereferences.h"

class QWidget;
namespace ManuscriptImages { class Cache; }

namespace ReferenceDialogs {
struct LinkEdit { QString address, label; bool remove = false; };
std::optional<LinkEdit> hyperlink(QWidget* parent, const QString& manuscript, const QString& label,
                                  const QString& address, bool existing, bool removable = true);
std::optional<InlineReferences::Reference> image(QWidget* parent, const QString& manuscript, ManuscriptImages::Cache& cache,
                                                const std::optional<InlineReferences::Reference>& current, qreal imageSpacing = 0);
void copyAddress(const QString& manuscript, const QString& fragment);
QString pastedAddress(const QString& text, const QString& recipient);
}
