#pragma once
#include "inlinereferences.h"
#include <QDateTime>
#include <QHash>
#include <QImage>
#include <QFileSystemWatcher>
#include <QSet>
#include <QNetworkAccessManager>
#include <QPointer>
#include <functional>

class QPainter;
class QNetworkReply;
class QPalette;

namespace ManuscriptImages {
class Cache final : public QObject {
public:
    explicit Cache(QObject* parent);
    bool waitForExport(const QSet<QUrl>& urls, QWidget* parent);
    QImage load(const QUrl& url);
    std::function<void()> changed;
private:
    struct Entry {
        QImage image;
        QDateTime modified;
        qint64 fileSize = -1;
        QPointer<QNetworkReply> pending;
        bool attempted = false;
    };
    QNetworkAccessManager network_;
    QFileSystemWatcher watcher_;
    QHash<QString,QSet<QUrl>> localFiles_;
    void checkDirectory(const QString& path);
    QHash<QUrl,Entry> entries_;
};
void draw(QPainter& painter, const QRectF& rect, const QImage& image, const QString& address, const QPalette& palette);
}
