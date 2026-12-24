#include "cloudpreferences.h"
#include "cloudstorage.h"
#include "commandshortcuts.h"
#include "preferences.h"
#include "promptlineedit.h"

#include <QCheckBox>
#include <QComboBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QPushButton>
#include <QRegularExpression>
#include <QStandardItemModel>
#include <QTimer>
#include <QVBoxLayout>
#include <climits>

namespace Cloud {
namespace {
// Only these preferences can cross computers. The local settings file also
// contains paths, account details, searches, window layouts and open drafts.
const QStringList switches {
    "editor/live-save", "editor/cloud-live-save", "editor/backup",
    "editor/copy-deleted", "editor/smart-punctuation", "editor/spell-check",
    "editor/use-title-font", "editor/smart-lists", "editor/number-headings",
    "editor/auto-blank-after-paragraph", "editor/auto-blank-after-list-item",
    "editor/blank-before-title", "editor/blank-after-title",
    "editor/title-sort-document-order", "editor/genre-sort-by-number"
};

struct Range { int minimum, maximum; };
const QMap<QString, Range> numbers {
    {"editor/save-delay", {1, INT_MAX}}, {"editor/cloud-save-delay", {60, INT_MAX}},
    {"editor/font-size", {6, 96}}, {"editor/raw-size", {6, 96}},
    {"editor/tab-width", {1, 256}}, {"editor/completion-prefix", {1, 32}},
    {"editor/generic-gap-percent", {0, WritingSpacing::maxPercent}},
    {"editor/crumb-gap-percent", {0, WritingSpacing::maxPercent}},
    {"editor/before-title-percent", {0, WritingSpacing::maxPercent}},
    {"editor/after-title-percent", {0, WritingSpacing::maxPercent}},
    {"editor/blank-line-percent", {0, WritingSpacing::maxPercent}},
    {"editor/image-spacing-percent", {0, WritingSpacing::maxImageSpacingPercent}},
    {"editor/last-divider-style", {0, 2}}, {"layouts/v1/bookmarkWindow/viewMode", {0, 1}}
};

const QMap<QString, QStringList> choices {
    {"editor/font-family", {}}, {"editor/title-font-family", {}}, {"editor/raw-family", {}},
    {"editor/underline-color", {}}, {"editor/theme", {"desktop", "light", "dark"}},
    {"editor/characters-completion", {"automatic", "manual", "off"}},
    {"editor/recurring-completion", {"automatic", "manual", "off"}},
    {"editor/characters-underline", {"all", "current", "off"}},
    {"editor/recurring-underline", {"all", "current", "off"}}
};

bool portableList(const QString &key)
{
    static const QRegularExpression binding(QStringLiteral("\\Ashortcuts/[A-Za-z0-9][A-Za-z0-9._-]*\\z"));
    return key == "symbols/favorites" || binding.match(key).hasMatch();
}

bool portable(const QString &key)
{
    return switches.contains(key) || numbers.contains(key) || choices.contains(key) || portableList(key);
}

bool readPreference(const QString &key, const QJsonValue &value, QVariant &result)
{
    if (switches.contains(key)) {
        if (!value.isBool()) return false;
        result = value.toBool();
    } else if (numbers.contains(key)) {
        const auto bounds = numbers.value(key);
        const int number = value.toInt(-1);
        if (number < bounds.minimum || number > bounds.maximum) return false;
        result = number;
    } else if (choices.contains(key)) {
        const auto options = choices.value(key);
        const auto text = value.toString();
        if (!value.isString() || text.size() > 1024 || (!options.isEmpty() && !options.contains(text))) return false;
        if (key == "editor/underline-color" && !text.isEmpty() && !QColor(text).isValid()) return false;
        result = text;
    } else {
        if (!portableList(key) || !value.isArray()) return false;
        QStringList list;
        for (const auto &entry : value.toArray()) {
            if (!entry.isString() || entry.toString().size() > 1024) return false;
            list.append(entry.toString());
        }
        result = list;
    }
    return true;
}
}

QByteArray portableSettings(QSettings &settings)
{
    QJsonObject values;
    // QSettings can return text for booleans and numbers after an INI reload.
    // Always write the same JSON types, regardless of when a value was read.
    for (const auto &key : settings.allKeys()) {
        if (!portable(key)) continue;
        const auto value = settings.value(key);
        if (switches.contains(key)) values.insert(key, value.toBool());
        else if (numbers.contains(key)) {
            const auto bounds = numbers.value(key);
            values.insert(key, qBound(bounds.minimum, value.toInt(), bounds.maximum));
        } else if (choices.contains(key)) values.insert(key, value.toString());
        else values.insert(key, QJsonArray::fromStringList(value.toStringList()));
    }
    return QJsonDocument(QJsonObject{{"prettyWriterSettings", 1}, {"values", values}}).toJson(QJsonDocument::Compact);
}

bool applyPortableSettings(Preferences &preferences, const QByteArray &bytes)
{
    if (preferences.isEditing() || bytes.size() > 4 * 1024 * 1024) return false;
    const auto root = QJsonDocument::fromJson(bytes).object();
    if (root.value("prettyWriterSettings").toInt() != 1 || !root.value("values").isObject()) return false;
    const auto values = root.value("values").toObject();
    QVariantMap incoming;
    for (auto it = values.begin(); it != values.end(); ++it) {
        if (!portable(it.key())) continue;
        QVariant value;
        if (!readPreference(it.key(), it.value(), value)) return false;
        incoming.insert(it.key(), value);
    }

    // Absence means the writer restored a default. In particular, a missing
    // shortcut means the platform default, whereas an empty list disables it.
    auto &settings = preferences.settings();
    for (const auto &key : settings.allKeys())
        if (portable(key) && !incoming.contains(key)) settings.remove(key);
    for (auto it = incoming.begin(); it != incoming.end(); ++it)
        settings.setValue(it.key(), it.value());
    // Bindings in this format already distinguish the two view commands.
    settings.setValue("commands/viewShortcutsMigrated", true);
    settings.sync();
    if (settings.status() != QSettings::NoError) return false;
    CommandShortcuts::reloadForWindows(settings);
    if (preferences.changed) preferences.changed();
    return true;
}

QWidget *settingsPage(Preferences &preferences, QWidget *parent)
{
    auto *page = new QWidget(parent);
    page->setObjectName("cloudStorage");
    auto *outer = new QVBoxLayout(page);
    auto *form = new QFormLayout;
    outer->addLayout(form);
    auto &settings = preferences.settings();
    auto *provider = new QComboBox(page);
    provider->setObjectName("cloudProvider");
    provider->addItems({"Google Drive", "Proton Drive"});
    provider->setCurrentIndex(qMax(0, provider->findText(settings.value("cloud/provider").toString())));
    form->addRow(QObject::tr("Storage &provider"), provider);
#ifdef Q_OS_OPENBSD
    auto *proton = static_cast<QStandardItemModel *>(provider->model())->item(1);
    proton->setEnabled(false);
    proton->setToolTip(QObject::tr("Proton Drive is currently unavailable on OpenBSD."));
    provider->setCurrentIndex(0);
    provider->setAccessibleDescription(proton->toolTip());
#endif

    auto *folder = new PromptLineEdit(page);
    folder->setObjectName("cloudFolder");
    folder->setText(settings.value("cloud/folder", "Pretty Writer").toString());
    folder->setPlaceholderText(QObject::tr("Pretty Writer"));
    form->addRow(QObject::tr("Manuscript &folder"), folder);
    auto *example = new QLabel(QObject::tr("Enter a folder name or a path such as Writing/Novels."), page);
    example->setWordWrap(true);
    folder->setAccessibleDescription(example->text());
    form->addRow(QString(), example);

    auto *save = new QCheckBox(QObject::tr("Save my settings to the clo&ud"), page);
    save->setObjectName("cloudSaveSettings");
    save->setChecked(settings.value("cloud/saveSettings", false).toBool());
    outer->addWidget(save);
    auto *connect = new QPushButton(page);
    connect->setObjectName("cloudConnect");
    connect->setAutoDefault(false);
    outer->addWidget(connect, 0, Qt::AlignLeft);

    auto *details = new QGroupBox(QObject::tr("Connection details"), page);
    auto *rows = new QFormLayout(details);
    auto field = [&](const QString &label, const QString &name) {
        auto *value = new QLabel(details);
        value->setObjectName(name);
        value->setTextFormat(Qt::PlainText);
        value->setWordWrap(true);
        value->setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard);
        value->setAccessibleName(label);
        rows->addRow(label, value);
        return value;
    };
    auto *status = field(QObject::tr("Status"), "cloudStatus");
    auto *account = field(QObject::tr("Account"), "cloudAccount");
    auto *space = field(QObject::tr("Available storage"), "cloudSpace");
    auto *last = field(QObject::tr("Last successful connection"), "cloudLastConnection");
    outer->addWidget(details);
    outer->addStretch();
    auto refresh = [=, &settings] {
        const bool connected = settings.value("cloud/connected").toBool();
        const bool busy = settings.value("cloud/busy").toBool();
        provider->setEnabled(!connected && !busy);
        folder->setEnabled(!connected && !busy);
        connect->setEnabled(!busy && (connected || !folder->text().trimmed().isEmpty()));
        connect->setText(connected ? QObject::tr("&Disconnect") : QObject::tr("&Connect…"));
        const auto message = settings.value("cloud/status").toString();
        status->setText(!message.isEmpty() ? message : connected ? QObject::tr("Connected") : QObject::tr("Disconnected"));
        const auto email = settings.value("cloud/email").toString();
        const auto freeSpace = settings.value("cloud/space").toString();
        const auto previous = settings.value("cloud/lastConnection").toString();
        account->setText(connected && !email.isEmpty() ? email : QObject::tr("Unavailable"));
        space->setText(connected && !freeSpace.isEmpty() ? freeSpace : QObject::tr("Unavailable"));
        last->setText(previous.isEmpty() ? QObject::tr("Never") : previous);
    };
    QObject::connect(provider, &QComboBox::currentTextChanged, page, [refresh, &settings](const QString &text) {
        settings.setValue("cloud/provider", text);
        settings.remove("cloud/status");
        settings.remove("cloud/lastConnection");
        refresh();
    });
    QObject::connect(folder, &QLineEdit::textChanged, page, [refresh, &settings](const QString &text) {
        settings.setValue("cloud/folder", text);
        refresh();
    });
    QObject::connect(save, &QCheckBox::toggled, page, [&preferences, &settings](bool on) {
        settings.setValue("cloud/saveSettings", on);
        settings.sync();
        syncPreferences(preferences);
    });
    QObject::connect(connect, &QPushButton::clicked, page, [=, &preferences, &settings] {
        if (settings.value("cloud/busy").toBool()) return;
        if (settings.value("cloud/connected").toBool()) disconnectDrive(preferences);
        else {
            folder->setText(folder->text().trimmed());
            connectDrive(preferences, page->window(), provider->currentText(), folder->text());
        }
        refresh();
    });
    auto *timer = new QTimer(page);
    QObject::connect(timer, &QTimer::timeout, page, refresh);
    timer->start(350);
    refresh();
    return page;
}
} // namespace Cloud
