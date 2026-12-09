#include "crumbwriterprogress.h"
#include "crumbwriterimport.h"
#include "documentformats.h"

#include <QDialog>
#include <QDialogButtonBox>
#include <QFileInfo>
#include <QFutureWatcher>
#include <QLabel>
#include <QProgressBar>
#include <QPromise>
#include <QPushButton>
#include <QSemaphore>
#include <QThreadPool>
#include <QVBoxLayout>
#include <memory>
#include <utility>

namespace CrumbWriterImport {
namespace {

void readManuscript(QPromise<PreparedManuscript> &promise, const QString &path, int tabWidth)
{
    auto keepWorking = [&] {
        promise.suspendIfRequested();
        return !promise.isCanceled();
    };
    if (!keepWorking()) return;
    PreparedManuscript result;
    const auto original = DocumentFormats::readCrumbWriterSource(path, &result.error);
    if (result.error.isEmpty() && keepWorking()) {
        int lastPercent = -1;
        auto converted = convert(original, tabWidth, [&](int line, int total) {
            if (!keepWorking()) return false;
            const int percent = 5 + (total ? int(qint64(85) * line / total) : 0);
            if (total && percent > lastPercent) {
                lastPercent = percent;
                promise.setProgressValueAndText(percent, QObject::tr("Converting line %L1 of %L2…")
                    .arg(qMin(line + 1, total)).arg(total));
            }
            return true;
        });
        if (!converted || !keepWorking()) return;
        result.companions = readCompanions(path, original, converted->text, converted->lines,
            [&](int completed, const QString &name) {
                if (!keepWorking()) return false;
                promise.setProgressValueAndText(92 + completed * 2, QObject::tr("Reading %1…").arg(name));
                return true;
            });
        result.text = std::move(converted->text);
        result.warnings = std::move(converted->warnings);
    }
    if (keepWorking()) {
        promise.setProgressValue(100);
        promise.addResult(std::move(result));
    }
}

} // namespace

std::optional<PreparedManuscript> prepare(QWidget *parent, const QString &path, int tabWidth)
{
    auto promise = std::make_shared<QPromise<PreparedManuscript>>();
    auto finished = std::make_shared<QSemaphore>();
    promise->start();
    promise->setProgressRange(0, 100);
    const auto reading = QObject::tr("Reading %1…").arg(QFileInfo(path).fileName());
    promise->setProgressValueAndText(0, reading);
    auto future = promise->future();
    // The worker owns its inputs. Cancel can close the dialog immediately,
    // even while a disk read is completing, without touching the current tab.
    QThreadPool::globalInstance()->start([promise, finished, path, tabWidth] {
        readManuscript(*promise, path, tabWidth);
        promise->finish();
        finished->release();
    });
    if (finished->tryAcquire(1, 250)) return future.takeResult();

    QDialog dialog(parent);
    dialog.setObjectName(QStringLiteral("crumbWriterImportProgress"));
    dialog.setWindowTitle(QObject::tr("Import Crumb Writer manuscript"));
    dialog.setWindowModality(Qt::WindowModal);
    QVBoxLayout layout(&dialog);
    QLabel status(reading);
    status.setTextFormat(Qt::PlainText);
    status.setWordWrap(true);
    dialog.setMinimumWidth(dialog.fontMetrics().horizontalAdvance(QObject::tr("Import Crumb Writer manuscript")) + 80);
    layout.addWidget(&status);
    QProgressBar bar;
    bar.setObjectName(QStringLiteral("importProgress"));
    layout.addWidget(&bar);
    QDialogButtonBox buttons(QDialogButtonBox::Cancel);
    auto *pause = buttons.addButton(QObject::tr("Pause"), QDialogButtonBox::ActionRole);
    pause->setObjectName(QStringLiteral("pauseImport"));
    buttons.button(QDialogButtonBox::Cancel)->setObjectName(QStringLiteral("cancelImport"));
    layout.addWidget(&buttons);
    bool paused = false;
    auto refresh = [&] {
        if (paused) return;
        bar.setValue(future.progressValue());
        const auto message = future.progressText();
        status.setText(message.isEmpty() ? reading : message);
    };
    QFutureWatcher<PreparedManuscript> watcher;
    QObject::connect(&watcher, &QFutureWatcher<PreparedManuscript>::progressValueChanged, &dialog, refresh);
    QObject::connect(&watcher, &QFutureWatcher<PreparedManuscript>::progressTextChanged, &dialog, refresh);
    QObject::connect(&watcher, &QFutureWatcher<PreparedManuscript>::finished, &dialog, &QDialog::accept);
    QObject::connect(&buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    QObject::connect(pause, &QPushButton::clicked, &dialog, [&] {
        paused = !paused;
        future.setSuspended(paused);
        pause->setText(paused ? QObject::tr("Resume") : QObject::tr("Pause"));
        if (paused) status.setText(QObject::tr("Import paused."));
        else refresh();
    });
    watcher.setFuture(future);
    refresh();
    if (!future.isFinished() && dialog.exec() != QDialog::Accepted) {
        future.cancel();
        future.resume();
        return {};
    }
    return future.takeResult();
}

} // namespace CrumbWriterImport
