#include <QLabel>
#include <QPushButton>
#include <climits>
#include <initializer_list>
#include "preferences.h"
#include "cloudpreferences.h"
#include "cloudstorage.h"
#include <QJsonDocument>
#include <QApplication>
#include "mainwindow.h"
#include "controltheme.h"
#include "promptlineedit.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QFontComboBox>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QSignalBlocker>
#include <QFormLayout>
#include <QHeaderView>
#include <QLineEdit>
#include <QScreen>
#include <QSpinBox>
#include <QStyle>
#include <QGroupBox>
#include <QStandardPaths>
#include <QTabWidget>
#include <QTreeWidget>
#include <QUrl>
#include <QVBoxLayout>

namespace {
QString preferencesFile()
{
    return QDir(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation))
        .filePath("prettywriter/settings.ini");
}

bool availableFamily(const QString &family)
{
    return !family.isEmpty() && QFontDatabase::families().contains(family, Qt::CaseInsensitive);
}

// Keep the requested family separate from the one the chooser can currently
// display. Applying unrelated changes must not erase a temporarily missing font.
class TitleFontPicker : public QFontComboBox {
public:
    TitleFontPicker(Preferences &prefs, QWidget *parent)
        : QFontComboBox(parent), prefs_(prefs),
          selected_(prefs.settings().value("editor/title-font-family").toString())
    {
        setObjectName("titleFontFamily");
        setAccessibleName(tr("Title font"));
        setEditable(false);
        connect(this, &QFontComboBox::currentFontChanged, this, [this](const QFont &font) {
            // Qt selects a neighboring entry as the installed font list changes.
            // Wait for refresh() to restore the requested family or its fallback.
            if (!selected_.isEmpty() && availableFamily(selected_) != wasAvailable_) return;
            selected_ = font.family();
            wasAvailable_ = true;
        });
        connect(this, &QComboBox::activated, this, [this] {
            selected_ = currentFont().family();
            wasAvailable_ = true;
        });
        connect(qGuiApp, &QGuiApplication::fontDatabaseChanged, this, &TitleFontPicker::refresh);
    }

    void refresh()
    {
        const QSignalBlocker guard(this);
        wasAvailable_ = availableFamily(selected_);
        setCurrentFont(wasAvailable_ ? QFont(selected_) : prefs_.manuscriptFont());
    }

    void setInUse(bool on)
    {
        refresh();
        if (on && selected_.isEmpty()) {
            selected_ = currentFont().family();
            wasAvailable_ = true;
        }
        setEnabled(on);
    }

    QString selectedFamily() const { return selected_; }
    void reset() { selected_.clear(); refresh(); }

private:
    Preferences &prefs_;
    QString selected_;
    bool wasAvailable_ = false;
};

}

Preferences::Preferences(const QString &file)
    : settings_(file.isEmpty() ? preferencesFile() : file, QSettings::IniFormat)
{
    if (qGuiApp) QObject::connect(qGuiApp, &QGuiApplication::fontDatabaseChanged, &settings_, [this] {
        if (changed && enabled("use-title-font")) changed();
    });
}

bool Preferences::enabled(const QString &key) const
{
    return settings_.value("editor/" + key, key != "copy-deleted" && key != "use-title-font").toBool();
}

bool Preferences::autoSaveEnabled(bool cloud) const
{
    return enabled(cloud ? "cloud-live-save" : "live-save");
}

int Preferences::saveDelay(bool cloud) const
{
    bool valid = false;
    const int seconds = settings_.value(cloud ? "editor/cloud-save-delay" : "editor/save-delay", 300).toInt(&valid);
    return valid && seconds > 0 ? qMax(cloud ? 60 : 1, seconds) : 300;
}

bool Preferences::isEditing() const
{
    if (dialog_ && dialog_->isVisible()) return true;
    for (auto *window : QApplication::topLevelWidgets())
        if (window->isVisible() && window->objectName() == "shortcutHelp" &&
            window->property("settingsFile").toString() == settings_.fileName()) return true;
    return false;
}

QFont Preferences::manuscriptFont() const
{
    static const QString preferred = [] {
#if defined(Q_OS_WIN)
        const QString face = QStringLiteral("Georgia");
#elif defined(Q_OS_MACOS)
        const QString face = QStringLiteral("Charter");
#else
        const QString face = QStringLiteral("Noto Serif");
#endif
        return QFontDatabase::families().contains(face, Qt::CaseInsensitive) ? face : QStringLiteral("Serif");
    }();
    const QString family = settings_.value("editor/font-family", preferred).toString();
    QFont font(family, qBound(6, settings_.value("editor/font-size", 14).toInt(), 96));
    if (family.compare("Serif", Qt::CaseInsensitive) == 0) font.setStyleHint(QFont::Serif);
    return font;
}

QFont Preferences::rawFont() const
{
#ifdef Q_OS_MACOS
    QString preferred = QStringLiteral("Menlo");
#elif defined(Q_OS_WIN)
    QString preferred = QStringLiteral("Cascadia Mono");
#else
    QString preferred = QStringLiteral("DejaVu Sans Mono");
#endif
    const auto family = settings_.value("editor/raw-family", preferred).toString();
    QFont result = QFontDatabase::families().contains(family, Qt::CaseInsensitive) && QFontDatabase::isFixedPitch(family)
        ? QFont(family) : QFontDatabase::systemFont(QFontDatabase::FixedFont);
    result.setPointSize(qBound(6, settings_.value("editor/raw-size", 12).toInt(), 96));
    return result;
}

void Preferences::setWritingFont(const QFont &font)
{
    settings_.setValue("editor/font-family", font.family());
    settings_.setValue("editor/font-size", font.pointSize());
    if (dialog_) {
        auto *family = dialog_->findChild<QFontComboBox *>("settingsFontFamily");
        auto *size = dialog_->findChild<QSpinBox *>("settingsFontSize");
        if (family && size) {
            const QSignalBlocker guardFamily(family), guardSize(size);
            family->setCurrentFont(font);
            size->setValue(font.pointSize());
        }
    }
    if (changed) changed();
}

QPalette Preferences::applyControlTheme() const
{
    return configureControlTheme(settings_.value("editor/theme").toString());
}

QString Preferences::lastDocument() const
{
    return QUrl(settings_.value("session/last-document").toString()).toLocalFile();
}

void Preferences::remember(const QString &path)
{
    if (path.isEmpty() || path == lastDocument()) return;
    if (Cloud::isCloud(path)) {
        const auto saved = QJsonDocument(Cloud::reference(path)).toJson(QJsonDocument::Compact);
        if (settings_.value("session/last-cloud").toByteArray() == saved) return;
        settings_.remove("session/last-document");
        settings_.setValue("session/last-cloud", saved);
        settings_.sync();
        return;
    }
    settings_.remove("session/last-cloud");
    settings_.setValue("session/last-document", QUrl::fromLocalFile(path).toString(QUrl::FullyEncoded));
    settings_.sync();
}

void Preferences::set(const QString &key, const QVariant &value)
{
    settings_.setValue("editor/" + key, value);
    settings_.sync();
    if (changed) changed();
}

WritingSpacing Preferences::writingSpacing() const
{
    WritingSpacing value;
    auto setting = [this](const QString& key, int fallback, int maximum = WritingSpacing::maxPercent) {
        bool valid;
        const int n = settings_.value("editor/" + key, fallback).toInt(&valid);
        return valid && n >= 0 && n <= maximum ? n : fallback;
    };
    value.titles.enabled = {enabled("blank-before-title"), enabled("blank-after-title")};
    value.titles.height = {setting("before-title-percent", value.titles.height[0]),
                           setting("after-title-percent", value.titles.height[1])};
    value.blankHeight = setting("blank-line-percent", value.blankHeight);
    value.crumbGap = setting("crumb-gap-percent", value.crumbGap);
    value.genericGap = setting("generic-gap-percent", value.genericGap);
    value.maximumWritingWidth = preview_ ? preview_->maximumWritingWidth
        : setting("maximum-writing-width", value.maximumWritingWidth, INT_MAX);
    value.imageSpacingPercent = preview_ ? preview_->imageSpacingPercent
        : setting("image-spacing-percent", value.imageSpacingPercent, WritingSpacing::maxImageSpacingPercent);
    if (enabled("use-title-font")) {
        const auto family = settings_.value("editor/title-font-family").toString();
        if (availableFamily(family)) value.titleFontFamily = family;
    }
    bool validWidth = false;
    const int width = settings_.value("editor/tab-width", value.tabWidth).toInt(&validWidth);
    if (validWidth && width >= 1 && width <= 256) value.tabWidth = width;
    value.autoBlank = enabled("auto-blank-after-paragraph");
    value.autoListBlank = enabled("auto-blank-after-list-item");
    return value;
}

void Preferences::show(QWidget *parent)
{
    if (dialog_ && dialog_->parentWidget() == parent && dialog_->isVisible()) {
        dialog_->raise();
        dialog_->activateWindow();
        return;
    }
    if (dialog_) dialog_->close();
    auto *dialog = new QDialog(parent);
    dialog_ = dialog;
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setObjectName("preferencesDialog");
#if defined(Q_OS_MACOS) || defined(Q_OS_WIN)
    dialog->setWindowTitle(QObject::tr("Settings — Pretty Writer™"));
#else
    // Qt adds the application display name to the decorated X11 and Wayland window.
    dialog->setWindowTitle(QObject::tr("Settings"));
#endif
    auto *outer = new QVBoxLayout(dialog);
    auto *tabs = new QTabWidget(dialog);
    auto *writing = new QWidget(tabs);
    auto *form = new QFormLayout(writing);
    tabs->addTab(writing, "&Writing");
    tabs->addTab(synonymPage(tabs), "&Terms");
    auto *generic = new QWidget(tabs);
    auto *crumb = new QWidget(tabs);
    tabs->addTab(generic, "&Generic mode");
    tabs->addTab(crumb, "&Crumb mode");
    tabs->addTab(Cloud::settingsPage(*this, tabs), QObject::tr("Cloud &Storage"));
    auto *genericLayout = new QFormLayout(generic);
    auto *crumbLayout = new QFormLayout(crumb);
    auto explain = [](QFormLayout *layout, const QString &text, std::initializer_list<QWidget *> fields) {
        auto *note = new QLabel(text);
        note->setWordWrap(true);
        layout->addRow(note);
        for (auto *field : fields) field->setAccessibleDescription(text);
    };
    auto percentField = [dialog](const QString& id, const QString& name, int value) {
        auto *field = new QSpinBox(dialog);
        field->setObjectName(id);
        field->setAccessibleName(name);
        field->setRange(0, WritingSpacing::maxPercent);
        field->setSuffix("%");
        field->setValue(value);
        return field;
    };
    const auto spacing = writingSpacing();
    const auto widthLabel = QObject::tr("Maximum writing area width (pixels)");
    auto *maximumWidth = new QSpinBox(writing);
    maximumWidth->setObjectName("maximumWritingWidth");
    maximumWidth->setAccessibleName(widthLabel);
    maximumWidth->setRange(0, INT_MAX);
    maximumWidth->setSpecialValueText(QObject::tr("Full pane width"));
    maximumWidth->setValue(spacing.maximumWritingWidth);
    const auto imageLabel = QObject::tr("Space around wrapped images (% of regular font height)");
    auto *imageSpacing = percentField("imageSpacingPercent", imageLabel, spacing.imageSpacingPercent);
    imageSpacing->setMaximum(WritingSpacing::maxImageSpacingPercent);
    auto *useTitleFont = new QCheckBox(QObject::tr("Use a different font for titles"), generic);
    useTitleFont->setObjectName("useTitleFont");
    useTitleFont->setChecked(enabled("use-title-font"));
    auto *titleFont = new TitleFontPicker(*this, generic);
    titleFont->setInUse(useTitleFont->isChecked());
    QObject::connect(useTitleFont, &QCheckBox::toggled, titleFont, &TitleFontPicker::setInUse);
    genericLayout->addRow(useTitleFont);
    genericLayout->addRow(QObject::tr("Title font"), titleFont);
    auto *smart = new QCheckBox(QObject::tr("Smart lists"), generic);
    auto *numberTitles = new QCheckBox(QObject::tr("Number titles in smart lists"), generic);
    const auto listHint = QObject::tr("Press Enter after a list item to suggest the next number or bullet. "
        "Typing or pasting a bullet such as • keeps just one bullet.");
    smart->setToolTip(listHint);
    smart->setAccessibleDescription(listHint);
    smart->setChecked(enabled("smart-lists"));
    numberTitles->setChecked(enabled("number-headings"));
    numberTitles->setEnabled(smart->isChecked());
    QObject::connect(smart, &QCheckBox::toggled, numberTitles, &QWidget::setEnabled);
    genericLayout->addRow(smart);
    genericLayout->addRow(numberTitles);
    auto *automatic = new QCheckBox(QObject::tr("Auto blank line after paragraph"), generic);
    automatic->setObjectName("autoBlankAfterParagraph");
    automatic->setChecked(spacing.autoBlank);
    genericLayout->addRow(automatic);
    auto *automaticLists = new QCheckBox(QObject::tr("Auto blank line after list item"), generic);
    automaticLists->setObjectName("autoBlankAfterListItem");
    automaticLists->setChecked(spacing.autoListBlank);
    genericLayout->addRow(automaticLists);
    const auto genericLabel = QObject::tr("Extra margin after paragraph (% of regular line height)");
    auto *genericGap = percentField("genericGapPercent", genericLabel, spacing.genericGap);
    genericLayout->addRow(genericLabel, genericGap);
    genericLayout->addRow(new QLabel(QObject::tr("Blank line heights (% of regular text height)"), generic));
    auto *before = new QCheckBox(QObject::tr("Insert a blank line before a title"), generic);
    auto *after = new QCheckBox(QObject::tr("Insert a blank line after a title"), generic);
    before->setChecked(spacing.titles.enabled[0]);
    after->setChecked(spacing.titles.enabled[1]);
    auto *beforeHeight = percentField("beforeTitlePercent", QObject::tr("Blank line height before a title"), spacing.titles.height[0]);
    auto *afterHeight = percentField("afterTitlePercent", QObject::tr("Blank line height after a title"), spacing.titles.height[1]);
    auto *blankHeight = percentField("blankLinePercent", QObject::tr("Blank line height"), spacing.blankHeight);
    genericLayout->addRow(before, beforeHeight);
    genericLayout->addRow(after, afterHeight);
    genericLayout->addRow(QObject::tr("Blank line height"), blankHeight);
    explain(genericLayout, QObject::tr("The extra paragraph margin appears only in the editor. "
        "Word, OpenDocument, PDF and HTML copies keep your title font and all three blank line heights."),
        {genericGap, titleFont, beforeHeight, afterHeight, blankHeight});
    auto *restoreGeneric = new QPushButton(QObject::tr("Restore defaults"), generic);
    restoreGeneric->setObjectName("restoreGenericSpacing");
    genericLayout->addRow(restoreGeneric);
    QObject::connect(restoreGeneric, &QPushButton::clicked, generic, [=] {
        const WritingSpacing defaults;
        useTitleFont->setChecked(false);
        titleFont->reset();
        smart->setChecked(true);
        numberTitles->setChecked(true);
        automatic->setChecked(defaults.autoBlank);
        automaticLists->setChecked(defaults.autoListBlank);
        genericGap->setValue(defaults.genericGap);
        before->setChecked(defaults.titles.enabled[0]);
        after->setChecked(defaults.titles.enabled[1]);
        beforeHeight->setValue(defaults.titles.height[0]);
        afterHeight->setValue(defaults.titles.height[1]);
        blankHeight->setValue(defaults.blankHeight);
    });
    const auto crumbLabel = QObject::tr("Margin after paragraph (% of regular line height)");
    auto *crumbGap = percentField("crumbGapPercent", crumbLabel, spacing.crumbGap);
    crumbLayout->addRow(crumbLabel, crumbGap);
    explain(crumbLayout, QObject::tr("The paragraph margin appears only in the editor."), {crumbGap});
    auto *restoreCrumb = new QPushButton(QObject::tr("Restore defaults"), crumb);
    restoreCrumb->setObjectName("restoreCrumbSpacing");
    crumbLayout->addRow(restoreCrumb);
    QObject::connect(restoreCrumb, &QPushButton::clicked, crumb, [crumbGap] { crumbGap->setValue(WritingSpacing().crumbGap); });
    auto applySettings = [=] {
        settings_.setValue("editor/maximum-writing-width", maximumWidth->value());
        settings_.setValue("editor/image-spacing-percent", imageSpacing->value());
        preview_.reset();
        settings_.setValue("editor/use-title-font", useTitleFont->isChecked());
        settings_.setValue("editor/title-font-family", titleFont->selectedFamily());
        settings_.setValue("editor/smart-lists", smart->isChecked());
        settings_.setValue("editor/number-headings", numberTitles->isChecked());
        settings_.setValue("editor/auto-blank-after-paragraph", automatic->isChecked());
        settings_.setValue("editor/auto-blank-after-list-item", automaticLists->isChecked());
        settings_.setValue("editor/generic-gap-percent", genericGap->value());
        settings_.setValue("editor/blank-before-title", before->isChecked());
        settings_.setValue("editor/blank-after-title", after->isChecked());
        settings_.setValue("editor/before-title-percent", beforeHeight->value());
        settings_.setValue("editor/after-title-percent", afterHeight->value());
        settings_.setValue("editor/blank-line-percent", blankHeight->value());
        settings_.setValue("editor/crumb-gap-percent", crumbGap->value());
        settings_.sync();
        if (changed) changed();
    };
    outer->addWidget(tabs);
    auto *family = new QFontComboBox(dialog);
    family->setObjectName("settingsFontFamily");
    family->setCurrentFont(manuscriptFont());
    form->addRow("Font &family", family);
    QObject::connect(family, &QFontComboBox::currentFontChanged, dialog, [this](const QFont &font) {
        set("font-family", font.family());
    });
    auto spin = [&](const QString &caption, const QString &key, int value, int low, int high) {
        auto *field = new QSpinBox(dialog);
        if (key == "font-size") field->setObjectName("settingsFontSize");
        field->setRange(low, high);
        field->setValue(value);
        form->addRow(caption, field);
        QObject::connect(field, &QSpinBox::valueChanged, dialog, [this, key](int n) { set(key, n); });
        return field;
    };
    spin("Font &size (points)", "font-size", manuscriptFont().pointSize(), 6, 96);
    form->addRow(widthLabel, maximumWidth);
    form->addRow(imageLabel, imageSpacing);
    auto *tabWidth = spin(QObject::tr("Tab width (columns)"), "tab-width", spacing.tabWidth, 1, 256);
    tabWidth->setObjectName("tabWidthColumns");
    explain(form, QObject::tr("Writing width, picture spacing and tab stops affect only the editor. "
        "The program that opens your copy sets its own tab stops."), {maximumWidth, imageSpacing, tabWidth});
    auto* mono = new QFontComboBox(dialog);
    mono->setFontFilters(QFontComboBox::MonospacedFonts);
    mono->setCurrentFont(rawFont());
    form->addRow("Pretty Text font", mono);
    QObject::connect(mono, &QFontComboBox::currentFontChanged, dialog, [this](const QFont& font) {
        set("raw-family", font.family());
    });
    auto *monoSize = spin(QObject::tr("Pretty Text size (points)"), "raw-size", rawFont().pointSize(), 6, 96);
    monoSize->setObjectName("prettyTextSize");
    explain(form, QObject::tr("Fixed-width blocks use the Pretty Text font and size in Word, OpenDocument and PDF. "
        "HTML uses the font and leaves the size to the browser."), {mono, monoSize});
    auto *theme = new QComboBox(dialog);
    theme->addItem("Follow desktop", "desktop");
    theme->addItem("Light", "light");
    theme->addItem("Dark", "dark");
    theme->setCurrentIndex(qMax(0, theme->findData(settings_.value("editor/theme", "desktop"))));
    const auto appearanceHint = QObject::tr("Choose the colors you see while writing. "
        "PDF copies always use dark text on white paper.");
    theme->setToolTip(appearanceHint);
    theme->setAccessibleDescription(appearanceHint);
    form->addRow("&Appearance", theme);
    QObject::connect(theme, &QComboBox::currentIndexChanged, dialog, [this, theme](int i) {
        set("theme", theme->itemData(i));
    });
    auto *columns = new QHBoxLayout;
    form->addRow(columns);
    auto group = [&](const QString &title) {
        auto *box = new QGroupBox(title, writing);
        auto *layout = new QVBoxLayout(box);
        layout->setAlignment(Qt::AlignTop);
        columns->addWidget(box, 1);
        return layout;
    };
    auto toggle = [&](QVBoxLayout *layout, const QString &caption, const QString &key) {
        auto *check = new QCheckBox(caption, writing);
        check->setChecked(enabled(key));
        layout->addWidget(check);
        QObject::connect(check, &QCheckBox::toggled, dialog, [this, key](bool on) { set(key, on); });
        return check;
    };
    auto *editing = group(QObject::tr("Editing"));
    toggle(editing, QObject::tr("Use smart &punctuation"), "smart-punctuation");
    toggle(editing, QObject::tr("Check American English &spelling"), "spell-check");
    toggle(editing, QObject::tr("&Copy deleted text to the clipboard"), "copy-deleted");
    auto *saving = group(QObject::tr("Saving and startup"));
    toggle(saving, QObject::tr("Make a &backup before editing"), "backup");
    auto automaticSaving = [&](bool cloud) {
        auto *live = toggle(saving, cloud ? QObject::tr("Automatically save cloud &manuscripts")
                                          : QObject::tr("Automatically save &local manuscripts"),
                            cloud ? "cloud-live-save" : "live-save");
        live->setObjectName(cloud ? "cloudLiveSave" : "localLiveSave");
        auto *intervalRow = new QWidget(writing);
        auto *intervalLayout = new QHBoxLayout(intervalRow);
        intervalLayout->setContentsMargins(live->style()->pixelMetric(QStyle::PM_IndicatorWidth) + 4, 0, 0, 0);
        auto *intervalLabel = new QLabel(cloud ? QObject::tr("Save inter&val (seconds)") : QObject::tr("Save &interval (seconds)"));
        auto *interval = new QSpinBox;
        interval->setRange(cloud ? 60 : 1, INT_MAX);
        interval->setValue(saveDelay(cloud));
        interval->setObjectName(cloud ? "cloudSaveInterval" : "liveSaveInterval");
        interval->setAccessibleName(cloud ? QObject::tr("Cloud save interval (seconds)")
                                          : QObject::tr("Local save interval (seconds)"));
        intervalLabel->setBuddy(interval);
        intervalLayout->addWidget(intervalLabel);
        intervalLayout->addWidget(interval);
        intervalLayout->addStretch();
        saving->addWidget(intervalRow);
        intervalRow->setEnabled(live->isChecked());
        QObject::connect(live, &QCheckBox::toggled, intervalRow, &QWidget::setEnabled);
        QObject::connect(interval, &QSpinBox::valueChanged, dialog, [this, cloud](int n) {
            set(cloud ? "cloud-save-delay" : "save-delay", n);
        });
        auto *intervalError = new QLabel(QObject::tr("Enter a whole number from %1 to 2,147,483,647 seconds.")
                                         .arg(interval->minimum()), writing);
        intervalError->setWordWrap(true);
        intervalError->setObjectName(cloud ? "cloudIntervalError" : "localIntervalError");
        // Even a restored window must have room for both explanations.
        // Measure the wrapping at the narrowest width that fits the controls.
        intervalError->ensurePolished();
        intervalError->setMinimumHeight(intervalError->heightForWidth(
            qMax(live->minimumSizeHint().width(), intervalRow->minimumSizeHint().width())));
        auto policy = intervalError->sizePolicy();
        policy.setRetainSizeWhenHidden(true);
        intervalError->setSizePolicy(policy);
        interval->setToolTip(intervalError->text());
        saving->addWidget(intervalError);
        intervalError->hide();
        auto *secondsField = interval->findChild<QLineEdit *>();
        QObject::connect(secondsField, &QLineEdit::inputRejected, intervalError, &QWidget::show);
        QObject::connect(secondsField, &QLineEdit::textEdited, intervalError, [secondsField, intervalError] {
            intervalError->setVisible(!secondsField->hasAcceptableInput());
        });
        QObject::connect(interval, &QSpinBox::editingFinished, intervalError, &QWidget::hide);
    };
    automaticSaving(false);
    automaticSaving(true);
    toggle(saving, QObject::tr("&Restore open windows and tabs at startup"), "reopen-last");
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close | QDialogButtonBox::Ok |
                                         QDialogButtonBox::Apply | QDialogButtonBox::Cancel, dialog);
    if (auto *window = dynamic_cast<MainWindow *>(parent)) {
        auto *shortcuts = buttons->addButton(QObject::tr("Keyboard Shortcuts…"), QDialogButtonBox::ActionRole);
        QObject::connect(shortcuts, &QPushButton::clicked, window, &MainWindow::showKeyboardShortcuts);
    }
    outer->addWidget(buttons);
    auto switchButtons = [=] {
        const bool pendingTitle = useTitleFont->isChecked() != enabled("use-title-font") ||
            titleFont->selectedFamily() != settings_.value("editor/title-font-family").toString();
        const bool canApply = preview_ || pendingTitle || tabs->currentWidget() == generic || tabs->currentWidget() == crumb;
        buttons->button(QDialogButtonBox::Close)->setVisible(!canApply);
        for (auto action : {QDialogButtonBox::Ok, QDialogButtonBox::Apply, QDialogButtonBox::Cancel})
            buttons->button(action)->setVisible(canApply);
        buttons->button(canApply ? QDialogButtonBox::Ok : QDialogButtonBox::Close)->setDefault(true);
    };
    QObject::connect(tabs, &QTabWidget::currentChanged, dialog, switchButtons);
    switchButtons();
    auto previewWriting = [=] {
        preview_ = WritingPreview{maximumWidth->value(), imageSpacing->value()};
        switchButtons();
        if (changed) changed();
    };
    QObject::connect(maximumWidth, &QSpinBox::valueChanged, dialog, previewWriting);
    QObject::connect(imageSpacing, &QSpinBox::valueChanged, dialog, previewWriting);
    QObject::connect(dialog, &QDialog::finished, &settings_, [this] {
        if (!preview_) return;
        preview_.reset();
        if (changed) changed();
    });
    QObject::connect(buttons->button(QDialogButtonBox::Apply), &QPushButton::clicked, dialog, [=] {
        applySettings();
        switchButtons();
    });
    QObject::connect(buttons, &QDialogButtonBox::accepted, dialog, [applySettings, dialog] {
        applySettings();
        dialog->accept();
    });
    QObject::connect(buttons, &QDialogButtonBox::rejected, dialog, &QDialog::close);
    dialog->ensurePolished();
    dialog->setMinimumHeight(outer->minimumSize().height());
    dialog->show();
    dialog->raise();
    dialog->activateWindow();
}
