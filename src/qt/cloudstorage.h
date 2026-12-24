#pragma once
#include "cloudprovider.h"
#include <QJsonObject>
#include <functional>

class Preferences;
class QWidget;

namespace Cloud {
void start(Preferences &);
void finish(Preferences &);
void resolveConflict(const QString &);
void connectDrive(Preferences &, QWidget *parent, QString provider, QString folder);
void disconnectDrive(Preferences &);
void syncPreferences(Preferences &);
Account current(Preferences &);
bool connected(Preferences &);
bool isCloud(const QString &path);
QString location(const QString &path);
QString message(const QString &path);
void rememberCopy(Preferences &, const QString &path);
QString workingPath(Preferences &, const QString &name);
void backUpOnDrive(Preferences &, const QString &path, const QString &localBackup);
void published(Preferences &, const QString &path);
void observe(Preferences &, QObject *owner, std::function<void()> changed);

enum class Destination { Local, Drive, Cancel };
Destination chooseDestination(Preferences &, QWidget *, const QString &question, bool preferDrive);
using CheckName = std::function<QString(int, const QString &, QString *)>;
using IsOpen = std::function<bool(const QString &)>;
QString chooseOutput(Preferences &, QWidget *, const QString &suggestion, const IsOpen &,
                     const QStringList &formats = {}, int *selected = nullptr, const CheckName &check = {});
QString chooseManuscript(Preferences &, QWidget *, const IsOpen &);
std::function<void()> downloadManuscript(Preferences &, const QString &path,
                                         std::function<void(bool, const QString &)> finished);
bool validName(const QString &name);
QStringList members(const QString &name, bool manuscript);
QString root();
QString directory(const QString &path);
QJsonObject readRecord(const QString &path);
bool writeRecord(const QString &path, const QJsonObject &record);
QString makeWorkingCopy(Preferences &, const QString &name, const QList<Entry> &, bool manuscript);
bool loadManuscript(Provider &, const QString &path, QString &error);
bool sendCopy(Provider &, const QString &path, QString &error);
bool runDialog(Preferences &, QWidget *, const QString &title,
               const std::function<bool(Provider &, QString &)> &work, bool *canceled = nullptr);
bool preparePictures(const QString &originalPath, const QString &destination, QStringList &lines, QString &error);
bool storePicture(const QString &originalPath, const QString &destination, QString &address, QString &error);
}
