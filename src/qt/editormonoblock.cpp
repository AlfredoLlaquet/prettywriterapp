#include "manuscripteditor.h"
#include "committedpunctuation.h"
#include "manuscripttext.h"
#include "monoblock.h"
#include "monohighlighter.h"
#include "prettytext.h"

#include <QApplication>
#include <QClipboard>
#include <QDialog>
#include <QDialogButtonBox>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QScopedValueRollback>
#include <QVBoxLayout>

namespace {
QString contents(const Monoblock::Range& range)
{
    QStringList lines;
    for (auto block = range.open.next(); block.isValid() && block != range.close; block = block.next())
        lines.append(PrettyText::literalLine(ManuscriptText::blockText(block)).words);
    return lines.join(u'\n');
}

QTextBlock lastSelectedLine(const QTextCursor& cursor)
{
    // An exclusive selection end at column zero belongs to the preceding line.
    return cursor.document()->findBlock(cursor.selectionEnd() - int(cursor.hasSelection()));
}

int sourceOffset(const QTextBlock& block, int offset)
{
    const auto source = ManuscriptText::blockText(block);
    const auto line = PrettyText::literalLine(source);
    const int visible = line.visibleOffset(offset);
    return visible ? line.source[visible - 1] + 1 : 0;
}
}

bool ManuscriptEditor::inMonospacedBlock() const
{
    return !virtualRows() && bool(Monoblock::at(textCursor().block()));
}

bool ManuscriptEditor::canCreateMonospacedBlock() const
{
    if (showManuscriptMarkup_ || isReadOnly() || virtualRows()) return false;
    const auto cursor = textCursor();
    const auto last = lastSelectedLine(cursor);
    for (auto b = document()->findBlock(cursor.selectionStart()); b.isValid(); b = b.next()) {
        if (Monoblock::at(b) || isTableBlock(b)) return false;
        if (b == last) break;
    }
    return true;
}

void ManuscriptEditor::createMonospacedBlock(const QString& language)
{
    if (!canCreateMonospacedBlock()) return;
    const auto boundary = Monoblock::opening(language);
    if (boundary.isEmpty()) return;
    finishTyping();
    const auto cursor = textCursor();
    const auto first = document()->findBlock(cursor.selectionStart()), last = lastSelectedLine(cursor);
    QString source = boundary + u'\n';
    int caret = int(source.size());
    for (auto block = first; block.isValid(); block = block.next()) {
        const auto text = ManuscriptText::blockText(block);
        const auto line = PrettyText::analyze(text, model().isGeneric());
        const auto visible = line.horizontal ? text : line.words;
        if (block == cursor.block())
            caret = int(source.size() + PrettyText::escapeLiteral(QStringView(visible).left(
                line.horizontal ? cursor.positionInBlock() : line.visibleOffset(cursor.positionInBlock()))).size());
        source += PrettyText::escapeLiteral(visible) + u'\n';
        if (block == last) break;
    }
    source += Monoblock::closing();
    if (!last.next().isValid()) source += u'\n';
    replaceTableSource(first.position(), last.position() + last.length() - 1, source, caret);
}

void ManuscriptEditor::changeMonospacedLanguage(const QString& language)
{
    if (showManuscriptMarkup_ || isReadOnly() || virtualRows()) return;
    const auto range = Monoblock::at(textCursor().block());
    const auto boundary = Monoblock::opening(language);
    if (!range || boundary.isEmpty() || boundary == range->open.text()) return;
    const auto cursor = textCursor();
    const int delta = int(boundary.size()) - (range->open.length() - 1);
    const int start = range->open.position();
    auto shifted = [&](int pos) { return pos >= start + range->open.length() ? pos - start + delta : 0; };
    replaceTableRange(start, start + range->open.length() - 1, boundary,
        shifted(cursor.position()), shifted(cursor.anchor()));
}

void ManuscriptEditor::convertMonospacedBlock()
{
    if (showManuscriptMarkup_ || isReadOnly() || virtualRows()) return;
    const auto range = Monoblock::at(textCursor().block());
    if (!range) return;
    const auto cursor = textCursor();
    int caret = 0;
    QStringList lines;
    int position = 0;
    for (auto block = range->open.next(); block.isValid() && block != range->close; block = block.next()) {
        const auto line = PrettyText::literalLine(ManuscriptText::blockText(block));
        if (block == cursor.block())
            caret = position + int(PrettyText::escapeLiteral(QStringView(line.words).left(line.visibleOffset(cursor.positionInBlock()))).size());
        lines.append(PrettyText::escapeLiteral(line.words));
        position += int(lines.back().size()) + 1;
    }
    replaceTableSource(range->open.position(), range->close.position() + range->close.length() - 1,
        lines.join(u'\n'), caret);
}

void ManuscriptEditor::deleteMonospacedBlock()
{
    if (showManuscriptMarkup_ || isReadOnly() || virtualRows()) return;
    const auto range = Monoblock::at(textCursor().block());
    if (!range) return;
    int start = range->open.position(), end = range->close.position() + range->close.length() - 1;
    if (range->close.next().isValid()) ++end;
    else if (start) --start;
    replaceTableSource(start, end, {}, 0);
}

void ManuscriptEditor::copyMonospacedBlock() const
{
    if (const auto range = Monoblock::at(textCursor().block()))
        QApplication::clipboard()->setText(contents(*range));
}

void ManuscriptEditor::chooseMonospacedLanguage(bool create)
{
    const auto range = Monoblock::at(textCursor().block());
    if (create ? !canCreateMonospacedBlock() : (!range || isReadOnly() || showManuscriptMarkup_)) return;
    QDialog dialog(this);
    dialog.setWindowTitle(create ? tr("Create Monospaced Block") : tr("Change Block Language"));
    auto* layout = new QVBoxLayout(&dialog);
    auto* search = new QLineEdit(&dialog);
    search->setPlaceholderText(tr("Search languages"));
    search->setAccessibleName(tr("Search languages"));
    layout->addWidget(search);
    auto* list = new QListWidget(&dialog);
    list->setAccessibleName(tr("Block language"));
    layout->addWidget(list);
    const auto names = MonoHighlighter::languages();
    list->addItem(tr("Text"));
    list->addItems(names);
    const auto selected = range && !create ? range->language : QString();
    if (!selected.isEmpty() && !names.contains(selected)) list->addItem(selected);
    list->setCurrentRow(selected.isEmpty() ? 0 : list->row(list->findItems(selected, Qt::MatchExactly).value(0)));
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    layout->addWidget(buttons);
    connect(search, &QLineEdit::textChanged, &dialog, [=](const QString& filter) {
        QListWidgetItem* first = nullptr;
        for (int i = 0; i < list->count(); ++i) {
            auto* item = list->item(i);
            item->setHidden(!item->text().contains(filter, Qt::CaseInsensitive));
            if (!first && !item->isHidden()) first = item;
        }
        if (!list->currentItem() || list->currentItem()->isHidden()) list->setCurrentItem(first);
        buttons->button(QDialogButtonBox::Ok)->setEnabled(first);
    });
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    connect(list, &QListWidget::itemActivated, &dialog, &QDialog::accept);
    search->setFocus();
    if (dialog.exec() != QDialog::Accepted || !list->currentItem()) return;
    const QString name = list->currentRow() ? list->currentItem()->text() : QString();
    if (create) createMonospacedBlock(name);
    else changeMonospacedLanguage(name);
}

bool ManuscriptEditor::editMonospacedSelection(QTextCursor cursor, const QString& input, Input kind,
                                                bool copyRemoval, int* endPosition, EditRun run)
{
    if (showManuscriptMarkup_ || rows_) return false;
    const auto first = document()->findBlock(cursor.selectionStart()), last = document()->findBlock(cursor.selectionEnd());
    const auto range = Monoblock::at(first);
    const auto rightRange = Monoblock::at(last);
    if (!range && !rightRange) return false;
    if (isReadOnly()) return true;
    if (!range || range->boundary(first) || last.blockNumber() >= range->close.blockNumber()) {
        if (!cursor.hasSelection()) return false;
        // A selection may cross a hidden fence. Retain the fence of any
        // surviving block fragment; remove both fences of a fully selected
        // block. Source offsets outside the selection remain untouched.
        auto start = cursor.selectionStart(), end = cursor.selectionEnd();
        QString before, after;
        const bool same = range && rightRange && range->open == rightRange->open;
        const bool leftBody = range && !range->boundary(first);
        const bool rightBody = rightRange && !rightRange->boundary(last);
        const bool keepLeft = leftBody && (first.previous() != range->open || sourceOffset(first, start - first.position()) > 0);
        const bool keepRight = rightBody && (last.next() != rightRange->close || sourceOffset(last, end - last.position()) < last.length() - 1);
        if (range) {
            start = leftBody ? first.position() + sourceOffset(first, start - first.position()) : start;
            if (keepLeft && !same) after = u'\n' + Monoblock::closing() + u'\n';
            if (!keepLeft) start = range->open.position();
        }
        if (rightRange) {
            end = rightBody ? last.position() + sourceOffset(last, end - last.position()) : end;
            if (keepRight) {
                if (same && !keepLeft) before = rightRange->open.text() + u'\n';
                else if (!same) after += (after.isEmpty() ? QStringLiteral("\n") : QString()) + rightRange->open.text() + u'\n';
            } else {
                end = rightRange->close.position() + rightRange->close.length() - 1;
                if (same && keepLeft) after = u'\n' + Monoblock::closing();
            }
        }
        const auto removed = copyRemoval ? removedSelection(cursor) : QString();
        QString value = input;
        value.replace(QStringLiteral("\r\n"), QStringLiteral("\n")).replace(u'\r', u'\n');
        const auto inserted = before + PrettyText::escapeLiteral(value);
        if (endPosition) {
            cursor.setPosition(start);
            cursor.setPosition(end, QTextCursor::KeepAnchor);
            cursor.beginEditBlock();
            ManuscriptText::insert(cursor, inserted + after);
            cursor.endEditBlock();
            *endPosition = start + int(inserted.size());
        } else {
            replaceTableSource(start, end, inserted + after, int(inserted.size()));
        }
        if (!removed.isEmpty()) copyRemovedText(removed);
        return true;
    }
    if (kind == Input::Typed && overwriteMode() && !cursor.hasSelection() && !input.contains(u'\n')) {
        const auto line = PrettyText::literalLine(ManuscriptText::blockText(first));
        const QTextLayout visible(line.words), typed(input);
        int next = line.visibleOffset(cursor.positionInBlock());
        for (int i = 0; i < input.size() && next < line.words.size(); i = typed.nextCursorPosition(i))
            next = visible.nextCursorPosition(next);
        cursor.setPosition(first.position() + (next ? line.source[next - 1] + 1 : 0), QTextCursor::KeepAnchor);
    }
    const auto removed = copyRemoval ? removedSelection(cursor) : QString();
    const int start = first.position() + sourceOffset(first, cursor.selectionStart() - first.position());
    const int end = last.position() + sourceOffset(last, cursor.selectionEnd() - last.position());
    cursor.setPosition(start);
    cursor.setPosition(end, QTextCursor::KeepAnchor);
    QString text = input;
    text.replace(QStringLiteral("\r\n"), QStringLiteral("\n")).replace(u'\r', u'\n');
    const auto source = PrettyText::escapeLiteral(text);
    if (!source.isEmpty() || cursor.hasSelection()) {
        QScopedValueRollback<bool> editing(editing_, true);
        clearAlignment();
        clearProposal();
        punctuation_->reset();
        if (kind == Input::Typed && !text.contains(u'\n')) run = EditRun::Typing;
        beginInputBlock(cursor, run);
        ManuscriptText::insert(cursor, source);
        cursor.endEditBlock();
        editRun_ = run;
        typingMask_ = -1;
        if (!endPosition) setTextCursor(cursor);
        if (!removed.isEmpty()) copyRemovedText(removed);
        if (kind == Input::Typed && !input.isEmpty() && onTypedText) onTypedText();
    }
    if (endPosition) *endPosition = cursor.position();
    return true;
}

bool ManuscriptEditor::eraseMonospacedCharacter(bool backward, bool word)
{
    auto cursor = textCursor();
    if (showManuscriptMarkup_ || !inMonospacedBlock()) return false;
    const auto range = Monoblock::at(cursor.block());
    if (!cursor.hasSelection()) {
        const auto block = cursor.block();
        const auto line = PrettyText::literalLine(ManuscriptText::blockText(block));
        const int offset = line.visibleOffset(cursor.positionInBlock());
        if (backward ? offset == 0 : offset == line.words.size()) {
            const auto next = backward ? block.previous() : block.next();
            if (!next.isValid() || range->boundary(next)) return true;
            cursor.setPosition(next.position() + (backward ? next.length() - 1 : 0), QTextCursor::KeepAnchor);
        } else {
            const QTextLayout text(line.words);
            auto mode = word ? QTextLayout::SkipWords : QTextLayout::SkipCharacters;
            const int other = backward ? text.previousCursorPosition(offset, mode) : text.nextCursorPosition(offset, mode);
            cursor.setPosition(block.position() + (other ? line.source[other - 1] + 1 : 0), QTextCursor::KeepAnchor);
        }
    }
    return editMonospacedSelection(cursor, {}, Input::Erase, true, nullptr,
        word ? EditRun::None : backward ? EditRun::Backspace : EditRun::Delete);
}

bool ManuscriptEditor::moveAcrossMonospacedBoundary(QTextCursor& cursor, bool backward, QTextCursor::MoveMode mode) const
{
    if (backward ? !cursor.atBlockStart() : !cursor.atBlockEnd()) return false;
    const auto neighbor = backward ? cursor.block().previous() : cursor.block().next();
    const auto range = Monoblock::at(neighbor);
    if (!range || !range->boundary(neighbor)) return false;
    const auto next = ManuscriptText::adjacentVisibleBlock(cursor.block(), backward);
    if (next.isValid()) cursor.setPosition(next.position() + (backward ? next.length() - 1 : 0), mode);
    return true;
}
