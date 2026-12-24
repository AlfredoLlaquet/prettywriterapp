#ifndef PRETTYWRITER_PREFERENCES_H
#define PRETTYWRITER_PREFERENCES_H

#include "writingspacing.h"
#include <QFont>
#include <QPalette>
#include <QPointer>
#include <QSettings>
#include <functional>
#include <optional>

class QDialog;
class QWidget;
struct SynonymWritingSettings;

class Preferences {
public:
    explicit Preferences(const QString &file = {});
    QSettings &settings() { return settings_; }
    bool enabled(const QString &key) const;
    bool autoSaveEnabled(bool cloud = false) const;
    int saveDelay(bool cloud = false) const;
    bool isEditing() const;
    QFont rawFont() const;
    QFont manuscriptFont() const;
    QPalette applyControlTheme() const;
    SynonymWritingSettings synonymSettings() const;
    QString lastDocument() const;
    void remember(const QString &path);
    void show(QWidget *parent);
    WritingSpacing writingSpacing() const;
    void setWritingFont(const QFont &font);
    std::function<void()> changed;
private:
    void set(const QString &key, const QVariant &value);
    QWidget *synonymPage(QWidget *parent);
    QSettings settings_;
    QPointer<QDialog> dialog_;
    struct WritingPreview {
        int maximumWritingWidth;
        int imageSpacingPercent;
    };
    std::optional<WritingPreview> preview_;
};

#endif
