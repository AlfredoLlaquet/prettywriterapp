#pragma once

#include <KSyntaxHighlighting/AbstractHighlighter>
#include <KSyntaxHighlighting/State>
#include <QHash>
#include <QPalette>
#include <QTextLayout>

// The manuscript already owns a QSyntaxHighlighter. Use the KDE line engine
// directly, passing its continuation state through Qt's incremental block states.
class MonoHighlighter final : private KSyntaxHighlighting::AbstractHighlighter {
public:
    static QStringList languages();
    QList<QTextLayout::FormatRange> formats(QStringView text, const QString& language,
        const QPalette& palette, int previousState, int* endState);
private:
    void applyFormat(int offset, int length, const KSyntaxHighlighting::Format& format) override;
    static constexpr int firstState = 32;
    QHash<KSyntaxHighlighting::State, int> stateNumbers_;
    QList<KSyntaxHighlighting::State> states_;
    QList<QTextLayout::FormatRange> ranges_;
};
