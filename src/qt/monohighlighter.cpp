#include "monohighlighter.h"
#include "monoblock.h"
#include <KSyntaxHighlighting/Definition>
#include <KSyntaxHighlighting/Format>
#include <KSyntaxHighlighting/Repository>
#include <KSyntaxHighlighting/Theme>

namespace {
KSyntaxHighlighting::Repository& repository()
{
    static KSyntaxHighlighting::Repository languages;
    return languages;
}
}

QStringList MonoHighlighter::languages()
{
    QStringList names;
    for (const auto& language : repository().definitions())
        if (!language.isHidden() && language.name() != u"Text" && !Monoblock::opening(language.name()).isEmpty())
            names.append(language.name());
    names.sort(Qt::CaseInsensitive);
    return names;
}

QList<QTextLayout::FormatRange> MonoHighlighter::formats(QStringView text, const QString& language,
    const QPalette& palette, int previousState, int* endState)
{
    using namespace KSyntaxHighlighting;
    *endState = firstState - 1;
    if (language.isEmpty()) return {};
    if (definition().name() != language) setDefinition(repository().definitionForName(language));
    if (!definition().isValid()) return {};
    const auto colors = repository().defaultTheme(palette.color(QPalette::Base).lightness() < 128
        ? Repository::DarkTheme : Repository::LightTheme);
    if (theme().name() != colors.name()) setTheme(colors);
    const auto prior = states_.value(previousState - firstState);
    const auto state = highlightLine(text, prior);
    auto it = stateNumbers_.constFind(state);
    if (it == stateNumbers_.cend()) {
        *endState = firstState + int(states_.size());
        states_.append(state);
        stateNumbers_.insert(state, *endState);
    } else {
        *endState = it.value();
    }
    return std::exchange(ranges_, {});
}

void MonoHighlighter::applyFormat(int offset, int length, const KSyntaxHighlighting::Format& format)
{
    const auto colors = theme();
    QTextCharFormat style;
    if (format.hasTextColor(colors)) style.setForeground(format.textColor(colors));
    if (format.hasBackgroundColor(colors)) style.setBackground(format.backgroundColor(colors));
    if (format.isBold(colors)) style.setFontWeight(QFont::Bold);
    if (format.isItalic(colors)) style.setFontItalic(true);
    if (format.isUnderline(colors)) style.setFontUnderline(true);
    if (format.isStrikeThrough(colors)) style.setFontStrikeOut(true);
    if (!style.isEmpty()) ranges_.append({offset, length, style});
}
