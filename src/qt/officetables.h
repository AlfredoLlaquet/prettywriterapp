#pragma once

#include "prettytable.h"
#include <QDomElement>
#include <QHash>
#include <functional>

class QTextBlock;
class QTextTable;
class QXmlStreamWriter;

namespace DocumentFormats::OfficeXml {
QString local(const QDomElement &element);
QString attr(const QDomElement &element, const QString &name);
QDomElement child(const QDomElement &parent, const QString &name);
double points(QString size);
using OdtStyles = QHash<QString, QDomElement>;
QString odtProperty(const OdtStyles &styles, QString name, const QString &group, const QString &property,
                    const QString &general = {});
}

namespace DocumentFormats::OfficeTables {

using ParagraphWriter = std::function<void(const QTextBlock &)>;
using CellReader = std::function<QString(const QDomElement &)>;
using OfficeXml::OdtStyles;
inline constexpr qreal cellPaddingPoints = 4;

void writeWord(QXmlStreamWriter &xml, const QTextTable &frame, const PrettyTable::Table &table,
               const ParagraphWriter &paragraph);
void writeOdtStyles(QXmlStreamWriter &xml, const PrettyTable::Table &table, int id);
void writeOdt(QXmlStreamWriter &xml, const QTextTable &frame, const PrettyTable::Table &table,
              int id, const ParagraphWriter &paragraph);
std::optional<PrettyTable::Table> read(const QDomElement &element, bool odt, const OdtStyles &styles,
                                        const CellReader &cellText);
}
