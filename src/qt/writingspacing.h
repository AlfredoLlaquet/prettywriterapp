#pragma once
#include <QString>
#include <array>

struct TitleSpacing {
    enum Side { BlankBefore, BlankAfter };
    std::array<bool, 2> enabled{true, true};
    std::array<int, 2> height{60, 60};

    bool operator==(const TitleSpacing& other) const
    {
        return enabled == other.enabled && height == other.height;
    }
};

// Percentages refer to the regular writing font. The width is in logical pixels.
struct WritingSpacing {
    TitleSpacing titles;
    int blankHeight = 60;
    int crumbGap = 25;
    int genericGap = 0;
    int tabWidth = 4;
    bool autoBlank = true;
    bool autoListBlank = true;
    int maximumWritingWidth = 960;
    int imageSpacingPercent = 25;
    QString titleFontFamily; // Empty means that titles use the regular writing font.
    static constexpr int maxPercent = 1000;
    static constexpr int maxImageSpacingPercent = 200;

    bool operator==(const WritingSpacing& other) const
    {
        return titles == other.titles && blankHeight == other.blankHeight &&
               crumbGap == other.crumbGap && genericGap == other.genericGap && tabWidth == other.tabWidth &&
               autoBlank == other.autoBlank && autoListBlank == other.autoListBlank &&
               maximumWritingWidth == other.maximumWritingWidth && imageSpacingPercent == other.imageSpacingPercent &&
               titleFontFamily == other.titleFontFamily;
    }
};
