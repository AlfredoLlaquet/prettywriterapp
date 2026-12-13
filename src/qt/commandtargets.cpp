#include "commandshortcuts.h"
#include "mainwindow.h"
#include "manuscripteditor.h"
#include "manuscriptreferences.h"
#include "manuscriptsession.h"

#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QMenuBar>
#include <QScrollBar>

using namespace ShortcutContext;

CommandShortcuts::Target CommandShortcuts::captureTarget() const
{
    Target target;
    auto *editor = window_.editor();
    if (!editor) return target;
    target.editor = editor;
    target.focus = window_.focusWidget();
    if (!target.focus || target.focus == window_.menuBar_) target.focus = editor;
    target.cursor = editor->textCursor();
    target.anchor = target.cursor.anchor();
    target.position = target.cursor.position();
    target.path = window_.path();
    target.revision = editor->textRevision();
    target.source = editor->showManuscriptMarkup();
    target.readOnly = editor->isReadOnly();
    target.vertical = editor->verticalScrollBar()->value();
    target.horizontal = editor->horizontalScrollBar()->value();
    target.virtualRows = editor->virtualRows();
    target.scope = context(target.focus);
    return target;
}

bool CommandShortcuts::targetIsCurrent(const Target &target) const
{
    const auto *editor = target.editor.data();
    return editor && editor == window_.editor() && target.cursor.document() == editor->document()
        && target.path == window_.path() && target.revision == editor->textRevision()
        && target.source == editor->showManuscriptMarkup() && target.readOnly == editor->isReadOnly()
        && target.virtualRows == editor->virtualRows()
        && target.position == editor->textCursor().position() && target.anchor == editor->textCursor().anchor();
}

void CommandShortcuts::restoreTarget(const Target &target) const
{
    // Neither menu moves the caret to preview a command. Do not overwrite
    // someone else's edit or switch back to a tab that has since been closed.
    if (!targetIsCurrent(target)) return;
    if (target.focus == target.editor || !target.focus) window_.restoreEditorFocus();
    else if (target.focus->isVisible()) {
        window_.activateWindow();
        target.focus->setFocus(Qt::OtherFocusReason);
    }
    target.editor->verticalScrollBar()->setValue(target.vertical);
    target.editor->horizontalScrollBar()->setValue(target.horizontal);
}

QString CommandShortcuts::unavailableReason(const QString &id, const Target &target) const
{
    const auto command = commands_.constFind(id);
    if (!target.editor || command == commands_.cend()) return tr("The manuscript or command is no longer available.");
    if (id == "commandPalette") return tr("The Command Palette is already open.");
    if (!(command->contexts & Manuscript)) {
        if (target.focus && (command->contexts & target.scope) && command->enabled() && command->invoke) {
            if (id.startsWith("cw-")) {
                auto *control = window_.findChild<QWidget *>(id);
                if (!control || !control->isVisible() || !control->isEnabled())
                    return tr("The Find panel cannot use this command with the current search.");
            }
            return {};
        }
        return tr("Use this command in %1.").arg(command->where);
    }
    if (availableAt(id, target.cursor)) return {};
    if (id == "editPrettyText") return tr("Show Pretty Text first.");
    if (target.source && !(command->contexts & Source)) return tr("Return to Writing View first.");
    if (id == "copy" || id.startsWith("add-selection-") || (id == "cut" && !target.readOnly))
        return id.startsWith("add-selection-") ? tr("Select words in one paragraph.") : tr("Select text or a picture first.");
    if (id == "copy-lowercase-header") return tr("Place the caret in a crumb.");
    if (id == "copy-crumb") return tr("Place the caret in a paragraph or crumb with text.");
    if (target.readOnly) return tr("Choose Edit Pretty Text to change this manuscript.");
    if (id == "paste") return tr("Copy text or a picture to the clipboard first.");
    if (id == "undo" || id == "redo") return id == "undo" ? tr("There is nothing to undo.") : tr("There is nothing to redo.");
    if (id == "tableInsert" || id == "table-menu") return tr("Use a regular paragraph outside a table in Generic mode.");
    if (target.editor->isTableBlock(target.cursor.block())) {
        if (id == "tableDeleteRow") return tr("The table must keep at least one row.");
        if (id == "tableDeleteColumn") return tr("The table must keep at least one column.");
        if (id == "tableAddRow") return tr("The table has reached its row limit.");
    }
    if (id.startsWith("table")) return tr("Place the caret in a table cell.");
    if (id == "editExistingHyperlink" || id == "openLink" || id == "copyLinkAddress") return tr("Place the caret in a hyperlink.");
    if (id == "removeHyperlink") return tr("Choose a link with a separate label and address.");
    if (id == "editImage" || id == "copyImageAddress" || id == "deleteImage") return tr("Select a picture first.");
    if (id == "editHyperlink") return tr("Choose words within one paragraph or table cell.");
    if (id == "copyTitleAddress") return tr("Place the caret on a title.");
    if (id == "copyParagraphAddress") return tr("Place the caret in a paragraph with text.");
    if (id == "change-divider-style" || id == "delete-divider") return tr("Place the caret on a divider.");
    if (id == "mono.create") return tr("Choose regular text outside a table or fixed-width block.");
    if (id.startsWith("mono.")) return tr("Place the caret in a fixed-width block.");
    if (id == "renumber-current-list") return tr("Place the caret in a list item.");
    if (id == "correct-word-at-caret" || id == "add-word-at-caret-to-dictionary")
        return tr("Turn on spell checking and place the caret in a misspelled word.");
    if (id == "reopen-closed-tab") return tr("There are no closed tabs to reopen.");
    if (id == "next-numbering-warning" || id == "previous-numbering-warning" || id == "shuffle-genres")
        return tr("Open a manuscript in Crumb mode.");
    if (id == "insert-tab") return tr("Inside a table, Tab moves to the next cell.");
    return tr("Choose a regular paragraph in Writing View.");
}

bool CommandShortcuts::invokeAt(const QString &id, const Target &target)
{
    if (!targetIsCurrent(target)) {
        window_.showNotice(tr("The manuscript closed or the editing location changed. Choose the command again."));
        return false;
    }
    const auto reason = unavailableReason(id, target);
    if (!reason.isEmpty()) {
        window_.showNotice(reason);
        return false;
    }
    const auto command = commands_.constFind(id);
    if (!(command->contexts & Manuscript)) {
        restoreTarget(target);
        rememberCommand(id);
        command->invoke(target.focus);
        return true;
    }
    window_.restoreEditorFocus();
    return invokeAt(id, target.cursor);
}

void CommandShortcuts::addObjectCommands()
{
    const auto object = [this](const QString &id, const QString &name, const QString &where) {
        add(id, name, where, Writing, {}, [this, id](QWidget *) {
            runObjectCommand(id, window_.editor()->textCursor());
        });
    };
    object("openLink", tr("Open Link"), tr("Hyperlink"));
    object("copyLinkAddress", tr("Copy Link Address"), tr("Hyperlink"));
    object("removeHyperlink", tr("Remove Hyperlink"), tr("Named hyperlink"));
    object("copyImageAddress", tr("Copy Image Address"), tr("Image"));
    object("deleteImage", tr("Delete Image"), tr("Image"));
}

bool CommandShortcuts::runObjectCommand(const QString &id, const QTextCursor &cursor)
{
    auto *editor = window_.editor();
    if (!editor || !window_.mediaAvailableAt(id, editor, cursor)) return false;
    if (id == "removeHyperlink") {
        window_.editHyperlink(MainWindow::LinkAction::Remove, cursor);
        return true;
    }
    const auto at = ManuscriptReferences::selection(editor, cursor);
    if (id == "deleteImage" || id == "copyImageAddress") {
        const auto image = at.reference(InlineReferences::Kind::Image);
        if (!image) return false;
        if (id == "deleteImage") {
            QString error;
            if (ManuscriptReferences::replace(editor, at, image->start, image->end, {}, &error)) return true;
            if (!error.isEmpty()) window_.showNotice(error);
            return false;
        }
        QApplication::clipboard()->setText(image->address);
        window_.showNotice(tr("Copied the image address."));
        return true;
    }
    const auto address = ManuscriptReferences::addressAt(editor, cursor.selectionStart(), true);
    if (address.isEmpty()) return false;
    if (id == "openLink") return window_.active_->followAddress(address);
    QApplication::clipboard()->setText(address);
    window_.showNotice(tr("Copied the link address."));
    return true;
}
