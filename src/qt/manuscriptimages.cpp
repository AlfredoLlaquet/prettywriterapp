#include "manuscriptimages.h"
#include <QBuffer>
#include <QEventLoop>
#include <QFileInfo>
#include <QImageReader>
#include <QNetworkReply>
#include <QPainter>
#include <QPalette>
#include <QTextOption>
#include <QTimer>
#include <QProgressDialog>

namespace ManuscriptImages {
Cache::Cache(QObject* parent) : QObject(parent), network_(this), watcher_(this)
{
    connect(&watcher_,&QFileSystemWatcher::fileChanged,this,[this](const QString& name) {
        checkDirectory(QFileInfo(name).absolutePath());
    });
    connect(&watcher_,&QFileSystemWatcher::directoryChanged,this,&Cache::checkDirectory);
}

void Cache::checkDirectory(const QString& folder)
{
    bool updates = false;
    for (const auto& url : localFiles_.value(folder)) {
        auto it = entries_.find(url);
        const QFileInfo file(url.toLocalFile());
        if (it == entries_.end() || (it->modified == file.lastModified() && it->fileSize == file.size())) continue;
        it->attempted = false;
        updates = true;
    }
    if (updates && changed) changed();
}

QImage Cache::load(const QUrl& url)
{
    if (!url.isValid() || url.isEmpty()) return {};
    auto& entry = entries_[url];
    if (url.isLocalFile()) {
        const QFileInfo file(url.toLocalFile());
        const auto modified = file.lastModified();
        if (!entry.attempted || entry.modified != modified || entry.fileSize != file.size()) {
            const auto directory = file.absolutePath();
            if (!localFiles_.contains(directory)) watcher_.addPath(directory);
            localFiles_[directory].insert(url);
            if (file.isFile() && !watcher_.files().contains(file.absoluteFilePath())) watcher_.addPath(file.absoluteFilePath());
            QImageReader reader(file.absoluteFilePath());
            reader.setAutoTransform(true);
            entry.image = reader.read();
            entry.modified = modified;
            entry.fileSize = file.size();
            entry.attempted = true;
        }
        return entry.image;
    }
    if (entry.attempted && entry.image.isNull() && !entry.pending && entry.modified.isValid()
        && entry.modified.secsTo(QDateTime::currentDateTimeUtc()) >= 30) entry.attempted = false;
    if (!entry.attempted && (url.scheme() == "https" || url.scheme() == "http" || url.scheme() == "data")) {
        QNetworkRequest request(url);
        request.setTransferTimeout(12000);
        auto* reply = network_.get(request);
        QTimer::singleShot(15000,reply,[reply] { if (reply->isRunning()) reply->abort(); });
        entry.pending = reply;
        entry.attempted = true;
        constexpr qint64 maximumBytes = 32 * 1024 * 1024;
        connect(reply, &QNetworkReply::downloadProgress, reply, [reply](qint64 received, qint64 total) {
            if (received > maximumBytes || total > maximumBytes) reply->abort();
        });
        connect(reply, &QNetworkReply::finished, this, [this, url, reply] {
            auto& target = entries_[url];
            if (reply->error() == QNetworkReply::NoError) {
                QBuffer bytes;
                bytes.setData(reply->readAll());
                bytes.open(QIODevice::ReadOnly);
                QImageReader image(&bytes);
                image.setAutoTransform(true);
                target.image = image.read();
            }
            target.modified = QDateTime::currentDateTimeUtc();
            target.pending.clear();
            reply->deleteLater();
            if (changed) changed();
        });
    }
    return entries_.value(url).image;
}

bool Cache::waitForExport(const QSet<QUrl>& urls, QWidget* parent)
{
    QList<QPointer<QNetworkReply>> pending;
    for (const auto& url : urls) {
        load(url);
        if (const auto reply = entries_.value(url).pending) pending.append(reply);
    }
    if (pending.isEmpty()) return true;
    QProgressDialog progress(QObject::tr("Loading images for export…"),QObject::tr("Cancel Export"),0,pending.size(),parent);
    progress.setWindowTitle(QObject::tr("Export Manuscript"));
    progress.setWindowModality(Qt::WindowModal);
    progress.setMinimumDuration(350);
    progress.setAutoClose(false);
    progress.setAutoReset(false);
    progress.setValue(0);
    QEventLoop loop;
    int completed = 0;
    for (const auto& reply : pending) {
        if (!reply || reply->isFinished()) { ++completed; continue; }
        connect(reply,&QNetworkReply::finished,&loop,[&] {
            ++completed;
            progress.setValue(completed);
            if (completed == pending.size()) loop.quit();
        });
    }
    connect(&progress,&QProgressDialog::canceled,&loop,&QEventLoop::quit);
    if (completed < pending.size() && !progress.wasCanceled()) loop.exec();
    return !progress.wasCanceled();
}

void draw(QPainter& p, const QRectF& rect, const QImage& image, const QString& address, const QPalette& palette)
{
    p.save();
    p.setClipRect(rect, Qt::IntersectClip);
    if (!image.isNull()) {
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        p.drawImage(rect, image);
    } else {
        p.setPen(palette.mid().color());
        p.setBrush(palette.alternateBase());
        p.drawRect(rect.adjusted(.5,.5,-.5,-.5));
        p.setPen(palette.text().color());
        QTextOption options(Qt::AlignCenter);
        options.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
        p.drawText(rect.adjusted(4,2,-4,-2), QObject::tr("Image unavailable\n%1").arg(address), options);
    }
    p.restore();
}
}
