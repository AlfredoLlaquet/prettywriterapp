#include "mainwindow.h"
#include "cloudstorage.h"
#include "documentstore.h"
#include "manuscripteditor.h"
#include "manuscriptsession.h"

#include <QFileInfo>
#include <QJsonArray>
#include <QScrollBar>
#include <QTabWidget>
#include <QTimer>

QJsonObject MainWindow::workspaceState() const
{
    QJsonArray tabs;
    int active = 0;
    for (int i = 0; i < tabs_->count(); ++i) {
        for (auto *session : sessions_) {
            if (session->editor_ != tabs_->widget(i) || omittedDrafts_.contains(session)) continue;
            if (session == active_) active = tabs.size();
            const auto caret = session->editor_->textCursor();
            const auto cloud = Cloud::reference(session->path());
            tabs.append(QJsonObject{{"path", cloud.isEmpty() ? session->path() : QString()}, {"cloud", cloud},
                                    {"draft", session->store_->draftPath()},
                                    {"prettyTextPositions", true}, {"anchor", caret.anchor()}, {"caret", caret.position()},
                                    {"scroll", session->editor_->verticalScrollBar()->value()}});
        }
    }
    return {{"tabs", tabs}, {"active", active}};
}

QStringList MainWindow::restoreWorkspace(const QJsonObject &state, Cloud::OpenProgress *progress)
{
    QStringList missing;
    ManuscriptSession *selected = nullptr;
    const auto tabs = state.value("tabs").toArray();
    int restored = 0;
    for (int i = 0; i < tabs.size(); ++i) {
        const auto tab = tabs.at(i).toObject();
        QString path = tab.value("path").toString();
        auto cloud = tab["cloud"].toObject();
        if (cloud.isEmpty()) cloud = Cloud::reference(path);
        if (!cloud.isEmpty()) {
            if (progress && progress->canceled()) continue;
            if (progress && progress->remaining > 0) --progress->remaining;
            path = Cloud::reopen(prefs_, this, cloud, path, progress);
            if (progress && progress->canceled()) continue;
            if (path.isEmpty()) {
                missing.append(tr("%1 on %2").arg(cloud["name"].toString(), cloud["provider"].toString()));
                continue;
            }
        }
        const QString draft = tab.value("draft").toString();
        const QString file = path.isEmpty() ? draft : path;
        const auto activity = showActivity(tr("Reopening tab %1 of %2 — %3")
            .arg(i + 1).arg(tabs.size()).arg(file.isEmpty() ? tr("Untitled") : QFileInfo(file).fileName()));
        if (!file.isEmpty() && (!QFileInfo::exists(file) || findOpen(file))) {
            if (!QFileInfo::exists(file)) missing.append(file);
            continue;
        }
        if (restored) newTab();
        if (!file.isEmpty() && !active_->load(file, path.isEmpty())) {
            missing.append(file);
            Cloud::release(prefs_, file);
            if (restored) removeSession(active_);
            continue;
        }
        ++restored;
        active_->openingCaret_ = -1;
        auto restorePosition = [&](const char* key) {
            const int position = tab.value(key).toInt();
            return tab.value("prettyTextPositions").toBool() ? position
                : FormatCompanion::convertPosition(active_->legacyPositions_, position);
        };
        active_->editor_->selectRange(restorePosition("anchor"), restorePosition("caret"), false);
        auto *editor = active_->editor_;
        const int scroll = tab.value("scroll").toInt();
        QTimer::singleShot(0, editor, [editor, scroll] { editor->verticalScrollBar()->setValue(scroll); });
        if (i == state.value("active").toInt()) selected = active_;
    }
    if (selected) selectSession(selected);
    activateManuscript(false);
    return missing;
}
