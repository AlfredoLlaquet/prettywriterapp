#pragma once
#include <QFontDatabase>
#include <QFontInfo>
#include <QTextCharFormat>

// Titles already use the bold face. Ask the chosen type family which
// heavier faces it actually supplies before requesting another weight.
inline int heavierTitleWeight(const QFont& font)
{
    const auto family = QFontInfo(font).family();
    int next = 0;
    for (const auto& style : QFontDatabase::styles(family)) {
        const int weight = QFontDatabase::weight(family, style);
        if (weight > QFont::Bold && (!next || weight < next)) next = weight;
    }
    return next;
}

inline void applyExplicitBold(QTextCharFormat& run, bool title, int heavierWeight)
{
    if (title && !heavierWeight) run.setFontUnderline(true);
    else run.setFontWeight(title ? heavierWeight : int(QFont::Bold));
}
