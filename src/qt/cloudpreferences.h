#pragma once
#include <QByteArray>

class Preferences;
class QSettings;
class QWidget;

namespace Cloud {
QWidget *settingsPage(Preferences &preferences, QWidget *parent);
QByteArray portableSettings(QSettings &settings);
bool applyPortableSettings(Preferences &preferences, const QByteArray &bytes);
}
