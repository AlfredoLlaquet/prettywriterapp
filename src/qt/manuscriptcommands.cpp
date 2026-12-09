#include "manuscriptsession.h"
#include "mainwindow.h"
#include "commandshortcuts.h"

bool ManuscriptSession::commandPending() const
{
    return host_->active_ == this && host_->shortcuts_ && host_->shortcuts_->pending();
}

void ManuscriptSession::cancelCommand()
{
    if (commandPending()) host_->shortcuts_->cancelPrefix();
}
