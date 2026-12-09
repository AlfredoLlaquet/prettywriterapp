#include "manuscriptoptions.h"
#include "backupcomparison.h"
#include "documentstore.h"
#include "manuscripteditor.h"

ManuscriptOptions::ManuscriptOptions(ManuscriptEditor *editor, DocumentStore *store, QObject *parent)
    : QObject(parent), editor_(editor), store_(store) {}

void ManuscriptOptions::closeComparison()
{
    if (comparison_) comparison_->close();
}

void ManuscriptOptions::setLineStyle(int style)
{
    editor_->applyHeading(style);
}

void ManuscriptOptions::showBackupComparison()
{
    if (!comparison_) comparison_ = new BackupComparison(editor_, store_);
    static_cast<BackupComparison *>(comparison_.data())->refresh();
    comparison_->show();
    comparison_->raise();
    comparison_->activateWindow();
}
