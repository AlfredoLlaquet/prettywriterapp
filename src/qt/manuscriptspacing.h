#pragma once

#include "prettytext.h"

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

// A writer can select and style spaces. The formatting marks in the saved
// paragraph do not give that otherwise empty writing line any content.
inline bool blankWritingLine(const QTextBlock& block, bool allowTitles)
{
    if (blankBlock(block)) return true;
    const auto source = block.text();
    if (!PrettyText::hasPresentation(source, allowTitles)) return false;
    const auto line = PrettyText::analyze(source, allowTitles);
    return !line.horizontal && blank(line.words);
}

// Qt represents manuscript paragraphs with LF. Horizontal whitespace is data.
inline QString lineEndings(QString text)
{
    if (text.contains(u'\r'))
        text.replace(QStringLiteral("\r\n"), QStringLiteral("\n")).replace(u'\r', u'\n');
    return text;
}
}
