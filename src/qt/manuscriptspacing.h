#pragma once

#include <QString>
#include <QStringView>
#include <QTextBlock>
#include <QTextDocument>
#include <algorithm>

namespace ManuscriptSpacing {
inline bool horizontal(QChar ch) { return ch == u' ' || ch == u'\t'; }
inline bool blank(QStringView line) { return std::all_of(line.begin(), line.end(), horizontal); }

inline bool blankBlock(const QTextBlock& block)
{
    return block.length() <= 1 || (horizontal(block.document()->characterAt(block.position())) && blank(block.text()));
}

// Qt represents manuscript paragraphs with LF. Horizontal whitespace is data.
inline QString lineEndings(QString text)
{
    if (text.contains(u'\r'))
        text.replace(QStringLiteral("\r\n"), QStringLiteral("\n")).replace(u'\r', u'\n');
    return text;
}
}
