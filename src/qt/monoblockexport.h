#pragma once

#include <QTextBlock>
#include <QTextFormat>
#include <QStringList>

namespace MonoblockExport {
constexpr int Group = QTextFormat::UserProperty + 44;
inline bool isCode(const QTextBlockFormat& format)
{
    return format.hasProperty(QTextFormat::BlockCodeLanguage) || format.hasProperty(QTextFormat::BlockCodeFence);
}
inline QString language(const QTextBlockFormat& format) { return format.stringProperty(QTextFormat::BlockCodeLanguage); }
inline bool same(const QTextBlockFormat& left, const QTextBlockFormat& right)
{
    return isCode(left) && isCode(right) && language(left) == language(right)
        && left.property(Group) == right.property(Group);
}
inline QString officeStyle(const QTextBlockFormat& format)
{
    if (!isCode(format)) return {};
    return QStringLiteral("PrettyCode") + QString::number(format.intProperty(Group)) + u'_'
        + QString::fromLatin1(language(format).toUtf8().toBase64(QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals));
}
inline void readOfficeStyle(QTextBlockFormat& format, const QString& style)
{
    if (!style.startsWith(u"PrettyCode")) return;
    const auto separator = style.indexOf(u'_', 10);
    if (separator <= 10) return;
    bool ok;
    const int group = QStringView(style).mid(10, separator - 10).toInt(&ok);
    if (!ok) return;
    format.setProperty(Group, group);
    format.setProperty(QTextFormat::BlockCodeLanguage,
        QString::fromUtf8(QByteArray::fromBase64(style.mid(separator + 1).toLatin1(), QByteArray::Base64UrlEncoding)));
}
}
