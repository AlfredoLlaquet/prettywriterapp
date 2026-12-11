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
        lines.append(ManuscriptText::blockText(block));
    return lines.join(u'\n');
}

QTextBlock lastSelectedLine(const QTextCursor& cursor)
{
    // An exclusive selection end at column zero belongs to the preceding line.
    return cursor.document()->findBlock(cursor.selectionEnd() - int(cursor.hasSelection()));
}

std::optional<QPair<QTextBlock, QTextBlock>> selectedSourceLines(const ManuscriptEditor& editor, const QTextCursor &cursor)
{
    auto first = editor.document()->findBlock(cursor.selectionStart());
    auto last = lastSelectedLine(cursor);
    if (cursor.hasSelection()) {
        const auto left = Monoblock::at(first), right = Monoblock::at(last);
        if (left && first == left->open.next() && cursor.selectionStart() == first.position())
            first = left->first();
        if (right && last == right->close.previous() &&
            cursor.selectionEnd() >= last.position() + last.length() - 1) last = right->close;
    }
    for (auto line = first; line.isValid() && line.blockNumber() <= last.blockNumber(); line = line.next()) {
        if (const auto block = Monoblock::at(line)) {
            if (line != block->first() || block->close.blockNumber() > last.blockNumber()) return {};
            line = block->close;
        } else if (const auto table = editor.tableAt(line)) {
            const int bottom = table->firstBlock + int(table->parsed.layout.lines.size()) - 1;
            if (line.blockNumber() != table->firstBlock || bottom > last.blockNumber()) return {};
            line = editor.document()->findBlockByNumber(bottom);
        }
    }
    return std::make_pair(first, last);
}

}

bool ManuscriptEditor::inMonospacedBlock() const
{
    return !virtualRows() && bool(Monoblock::at(textCursor().block()));
}

bool ManuscriptEditor::canCreateMonospacedBlock() const
{
    return canCreateMonospacedBlock(textCursor());
}

bool ManuscriptEditor::canCreateMonospacedBlock(const QTextCursor &cursor) const
{
    return !showManuscriptMarkup_ && !isReadOnly() && !virtualRows() && selectedSourceLines(*this, cursor).has_value();
}

void ManuscriptEditor::createMonospacedBlock(const QString& language)
{
    if (showManuscriptMarkup_ || isReadOnly() || virtualRows()) return;
    const auto lines = selectedSourceLines(*this, textCursor());
    const auto boundary = Monoblock::opening(language);
    if (!lines || boundary.isEmpty()) return;
    finishTyping();
    const auto cursor = textCursor();
    const auto [first, last] = *lines;
    QStringList body;
    for (auto line = first; line.isValid(); line = line.next()) {
        body.append(ManuscriptText::blockText(line));
        if (line == last) break;
    }
    const auto linesWithBoundaries = Monoblock::enclose(boundary, body);
    QString source = linesWithBoundaries.join(u'\n');
    const int bodyStart = int(boundary.size()) + 1
        + (linesWithBoundaries.size() == body.size() + 3 ? int(linesWithBoundaries.first().size()) + 1 : 0);
    const int caret = bodyStart + cursor.position() - first.position();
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
        const auto text = ManuscriptText::blockText(block);
        if (block == cursor.block())
            caret = position + int(PrettyText::escapeLiteral(QStringView(text).left(cursor.positionInBlock())).size());
        lines.append(PrettyText::escapeLiteral(text));
        position += int(lines.back().size()) + 1;
    }
    replaceTableSource(range->first().position(), range->close.position() + range->close.length() - 1,
        lines.join(u'\n'), caret);
}

void ManuscriptEditor::deleteMonospacedBlock()
{
    if (showManuscriptMarkup_ || isReadOnly() || virtualRows()) return;
    const auto range = Monoblock::at(textCursor().block());
    if (!range) return;
    int start = range->first().position(), end = range->close.position() + range->close.length() - 1;
    if (range->close.next().isValid()) ++end;
    else if (start) --start;
    replaceTableSource(start, end, {}, 0);
}

void ManuscriptEditor::copyMonospacedBlock() const
{
    if (const auto range = Monoblock::at(textCursor().block()))
        QApplication::clipboard()->setText(contents(*range));
}

void ManuscriptEditor::chooseMonospacedLanguage(bool create, const std::function<bool()> &validate)
{
    const auto range = Monoblock::at(textCursor().block());
    if (create ? !canCreateMonospacedBlock() : (!range || isReadOnly() || showManuscriptMarkup_)) return;
    QDialog dialog(window());
    dialog.setWindowTitle(create ? tr("Create Fixed-Width Block") : tr("Change Block Language"));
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
    if (validate && !validate()) return;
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
        int start = cursor.selectionStart(), end = cursor.selectionEnd();
        QString value = input;
        value.replace(QStringLiteral("\r\n"), QStringLiteral("\n")).replace(u'\r', u'\n');
        const bool same = range && rightRange && range->open == rightRange->open;
        const bool keepLeft = range && !range->boundary(first)
            && (first.previous() != range->open || start > first.position());
        const bool keepRight = rightRange && !rightRange->boundary(last)
            && (last.next() != rightRange->close || end < last.position() + last.length() - 1);
        const auto removed = copyRemoval ? removedSelection(cursor) : QString();
        const auto slice = [&](int from, int to) {
            QTextCursor piece(document());
            piece.setPosition(from);
            piece.setPosition(to, QTextCursor::KeepAnchor);
            return ManuscriptText::selectedText(piece);
        };
        QString replacement;
        int caret = 0;
        if (keepLeft) {
            const auto prefix = slice(range->open.next().position(), start) + value;
            QString body = prefix;
            if (same && keepRight) body += slice(end, range->close.position() - 1);
            const auto lines = Monoblock::enclose(range->open.text(), body.split(u'\n'), range->counted);
            replacement = lines.join(u'\n');
            caret = int(replacement.size() - Monoblock::closing().size() - 1 - body.size() + prefix.size());
            if (!same) replacement += u'\n';
        } else if (!(same && keepRight)) {
            replacement = PrettyText::escapeLiteral(value);
            caret = int(replacement.size());
        }
        if (keepRight && !(same && keepLeft)) {
            const auto suffix = slice(end, rightRange->close.position() - 1);
            const QString body = same ? value + suffix : suffix;
            const auto lines = Monoblock::enclose(rightRange->open.text(), body.split(u'\n'), rightRange->counted);
            if (!same && !keepLeft) replacement += u'\n';
            replacement += lines.join(u'\n');
            if (same) caret = int(replacement.size() - Monoblock::closing().size() - 1 - suffix.size());
        }
        if (range) start = range->first().position();
        if (rightRange) end = rightRange->close.position() + rightRange->close.length() - 1;
        if (endPosition) {
            cursor.setPosition(start);
            cursor.setPosition(end, QTextCursor::KeepAnchor);
            cursor.beginEditBlock();
            ManuscriptText::insert(cursor, replacement);
            cursor.endEditBlock();
            *endPosition = start + caret;
        } else {
            replaceTableSource(start, end, replacement, caret);
        }
        if (!removed.isEmpty()) copyRemovedText(removed);
        return true;
    }
    if (kind == Input::Typed && overwriteMode() && !cursor.hasSelection() && !input.contains(u'\n')) {
        const auto words = ManuscriptText::blockText(first);
        const QTextLayout visible(words), typed(input);
        int next = cursor.positionInBlock();
        for (int i = 0; i < input.size() && next < words.size(); i = typed.nextCursorPosition(i))
            next = visible.nextCursorPosition(next);
        cursor.setPosition(first.position() + next, QTextCursor::KeepAnchor);
    }
    const auto removed = copyRemoval ? removedSelection(cursor) : QString();
    QString text = input;
    text.replace(QStringLiteral("\r\n"), QStringLiteral("\n")).replace(u'\r', u'\n');
    if (!text.isEmpty() || cursor.hasSelection()) {
        QScopedValueRollback<bool> editing(editing_, true);
        clearAlignment();
        clearProposal();
        punctuation_->reset();
        if (kind == Input::Typed && !text.contains(u'\n')) run = EditRun::Typing;
        // Retain the original outer boundaries while a literal edit changes the
        // pairing. The document publishes the body and its count in one edit.
        bool checkPairing = false;
        if (!range->counted) {
            for (auto line = first; line.isValid(); line = line.next()) {
                checkPairing |= Monoblock::mayAffectPairing(line.text());
                if (line == last || checkPairing) break;
            }
        }
        const int originalBodyLines = range->close.blockNumber() - range->open.blockNumber() - 1;
        const int startLine = first.blockNumber();
        beginInputBlock(cursor, run);
        ManuscriptText::insert(cursor, text);
        for (auto line = document()->findBlockByNumber(startLine);
             !range->counted && !checkPairing && line.isValid() && line.blockNumber() <= cursor.blockNumber();
             line = line.next()) {
            checkPairing = Monoblock::mayAffectPairing(line.text());
        }
        if (range->counted) {
            const int bodyLines = range->close.blockNumber() - range->open.blockNumber() - 1;
            const auto count = range->first();
            if (originalBodyLines != bodyLines)
                ManuscriptText::updateBlock(count, count.text(), Monoblock::lineCount(bodyLines));
        } else if (checkPairing && Monoblock::needsCount(contents(*range).split(u'\n'))) {
            QTextCursor count(range->open);
            count.insertText(Monoblock::lineCount(range->close.blockNumber() - range->open.blockNumber() - 1));
            count.insertBlock();
        }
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
        const auto words = ManuscriptText::blockText(block);
        const int offset = cursor.positionInBlock();
        if (backward ? offset == 0 : offset == words.size()) {
            const auto next = backward ? block.previous() : block.next();
            if (!next.isValid() || range->boundary(next)) return true;
            cursor.setPosition(next.position() + (backward ? next.length() - 1 : 0), QTextCursor::KeepAnchor);
        } else {
            const QTextLayout text(words);
            auto mode = word ? QTextLayout::SkipWords : QTextLayout::SkipCharacters;
            const int other = backward ? text.previousCursorPosition(offset, mode) : text.nextCursorPosition(offset, mode);
            cursor.setPosition(block.position() + other, QTextCursor::KeepAnchor);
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
