#include "manuscripteditor.h"
#include "manuscripttext.h"
#include "monoblock.h"
#include "prettytext.h"

#include <QScopedValueRollback>

namespace {
struct CleanupCounts { qint64 runs = 0, trailing = 0, tabs = 0, spaces = 0; };

QString cleanLine(const QString& source, bool generic, bool expandTabs, int width, CleanupCounts& counts)
{
    if (!source.contains(expandTabs ? u'\t' : u' ')) return source;

    // Visible indices exclude title bars, emphasis marks, and reference addresses.
    // Always count columns in the physical Pretty Text when expanding a tab.
    const auto line = PrettyText::analyze(source, generic);
    QString output;
    output.reserve(source.size());
    int copied = 0, column = 0;
    for (int i = 0; i < line.words.size();) {
        if (expandTabs) {
            if (line.words[i] == u'\t') {
                const int raw = line.source[i];
                const auto before = QStringView(source).mid(copied, raw - copied);
                output += before;
                column += PrettyTable::displayWidth(before);
                const int spaces = width - column % width;
                ++counts.tabs;
                counts.spaces += spaces;
                output += QString(spaces, u' ');
                column += spaces;
                copied = raw + 1;
            }
            ++i;
        } else if (line.words[i] != u' ') {
            ++i;
        } else {
            const int start = i;
            while (i < line.words.size() && line.words[i] == u' ') ++i;
            if (i == line.words.size()) counts.trailing += i - start;
            else if (i - start > 1) ++counts.runs;
            // Keep the first space in a run unless the line ends here. Copy
            // any intervening hidden markup verbatim while dropping the rest.
            for (int removed = start + int(i < line.words.size()); removed < i; ++removed) {
                const int raw = line.source[removed];
                output += QStringView(source).mid(copied, raw - copied);
                copied = raw + 1;
            }
        }
    }
    if (!copied) return source;
    output += QStringView(source).mid(copied);
    return output;
}
}

QString ManuscriptEditor::cleanManuscript(bool expandTabs)
{
    if (isReadOnly()) return {};
    CleanupCounts counts;
    finishTyping();
    clearProposal();
    QScopedValueRollback<bool> guard(editing_, true);
    auto caret = textCursor();
    QTextCursor edit(document());
    edit.beginEditBlock();
    // A rewrapped table can lose physical rows. Work upwards so the source
    // coordinates of tables and protected blocks ahead remain valid.
    for (auto block = document()->lastBlock(); block.isValid();) {
        if (const auto mono = Monoblock::at(block)) {
            block = mono->first().previous();
            continue;
        }
        if (const auto grid = tableAt(block)) {
            auto table = grid->parsed.table;
            const auto last = document()->findBlockByNumber(grid->firstBlock + grid->parsed.layout.lines.size() - 1);
            const auto first = document()->findBlockByNumber(grid->firstBlock);
            const auto preceding = first.previous();
            bool changed = false;
            for (auto& row : table.rows) {
                for (auto& cell : row) {
                    auto paragraphs = cell.split(u'\n');
                    for (auto& p : paragraphs) p = cleanLine(p, false, expandTabs, spacing_.tabWidth, counts);
                    auto cleaned = paragraphs.join(u'\n');
                    if (cell != cleaned) { cell = std::move(cleaned); changed = true; }
                }
            }
            if (changed) {
                edit.setPosition(first.position());
                edit.setPosition(last.position() + last.length() - 1, QTextCursor::KeepAnchor);
                ManuscriptText::insert(edit, table.render().lines.join(u'\n'));
            }
            block = preceding;
        } else {
            const auto source = ManuscriptText::blockText(block);
            ManuscriptText::updateBlock(block, source, cleanLine(source, model_->isGeneric(), expandTabs, spacing_.tabWidth, counts));
            block = block.previous();
        }
    }
    edit.endEditBlock();
    setTextCursor(caret);
    viewport()->update();
    if (expandTabs) {
        if (!counts.tabs) return tr("No tabs to expand.");
        const QString tabs = counts.tabs == 1 ? tr("1 tab") : tr("%1 tabs").arg(counts.tabs);
        const QString spaces = counts.spaces == 1 ? tr("1 space") : tr("%1 spaces").arg(counts.spaces);
        return tr("Replaced %1 with %2 in total.").arg(tabs, spaces);
    }
    QStringList report;
    if (counts.runs == 1) report << tr("Replaced repeated spaces with a single space in 1 place.");
    else if (counts.runs) report << tr("Replaced repeated spaces with a single space in %1 places.").arg(counts.runs);
    if (counts.trailing == 1) report << tr("Removed 1 trailing space.");
    else if (counts.trailing) report << tr("Removed %1 trailing spaces.").arg(counts.trailing);
    return report.isEmpty() ? tr("No extra or trailing spaces to remove.") : report.join(u'\n');
}
