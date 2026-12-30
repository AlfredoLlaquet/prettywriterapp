#pragma once
#include "cloudprovider.h"
#include <QJsonObject>
#include <functional>
#include <QProgressDialog>
#include <memory>
#include <atomic>

class Preferences;
class QWidget;

namespace Cloud {
void start(Preferences &);
void finish(Preferences &, bool exiting = false);
void track(Preferences &, const QString &path);
void release(Preferences &, const QString &path);
void forgetCopy(Preferences &, const QString &path);
QStringList previousCopies();
void retirePrevious(Preferences &, const QStringList &paths);
QJsonObject reference(const QString &path);
struct OpenProgress {
    std::unique_ptr<QProgressDialog> window;
    std::shared_ptr<std::atomic_bool> stopped = std::make_shared<std::atomic_bool>(false);
    int remaining = -1;
    void show(QWidget *parent, const QString &provider, const QString &message);
    bool canceled() const { return stopped->load(); }
};
bool waitingForUpload(Preferences &, const QString &name);
bool readyToOpen(Preferences &, QWidget *, const QString &name, OpenProgress &);
QString reopen(Preferences &, QWidget *, const QJsonObject &reference, const QString &offline = {},
               OpenProgress *progress = nullptr);
QString problem(const QString &path);
void showDetails(Preferences &, QWidget *, const QString &path, std::function<void(const QString &)> compare = {});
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
QString chooseManuscript(Preferences &, QWidget *, const IsOpen &, OpenProgress *progress = nullptr);
bool validName(const QString &name);
QStringList members(const QString &name, bool manuscript);
QString root();
QString legacyRoot();
QString directory(const QString &path);
QJsonObject readRecord(const QString &path);
bool writeRecord(const QString &path, const QJsonObject &record);
QString makeWorkingCopy(Preferences &, const QString &name, const QList<Entry> &, bool manuscript);
bool loadManuscript(Provider &, const QString &path, QString &error);
using Progress = std::function<void(const QString &)>;
bool sendCopy(Provider &, const QString &path, QString &error, const Progress &progress = {});
struct Retirement {
    bool removed = false;
    QString report;
    QString localFile;
};
Retirement retire(const QString &path, bool recover, const Account &account, const Progress &progress = {});
bool clearTemporary(const QString &path);
void showReport(Preferences &, QWidget *);
bool runDialog(Preferences &, QWidget *, const QString &title,
               const std::function<bool(Provider &, QString &)> &work, bool *canceled = nullptr,
               OpenProgress *progress = nullptr);
bool preparePictures(const QString &originalPath, const QString &destination, QStringList &lines, QString &error);
bool storePicture(const QString &originalPath, const QString &destination, QString &address, QString &error);
}
