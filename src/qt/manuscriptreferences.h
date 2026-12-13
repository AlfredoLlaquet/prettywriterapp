#pragma once
#include "inlinereferences.h"
#include "prettytable.h"
#include <QTextBlock>

class ManuscriptEditor;
class QTextCursor;

namespace ManuscriptReferences {
// A logical cell may occupy several manuscript lines. Every reference command
// edits its logical text, then lets the table reconstruct its grid and caret.
struct Selection {
    QString text;
    QTextBlock block;
    PrettyTable::Position cell;
    int first = 0, last = 0;
    bool valid() const { return block.isValid(); }
    std::optional<InlineReferences::Reference> reference(InlineReferences::Kind kind, bool includeEnd = true) const;
};
Selection selection(ManuscriptEditor* editor, const QTextCursor& cursor);
bool replace(ManuscriptEditor* editor, const Selection& at, int first, int last, const QString& source,
             QString* error, int caretInSource = -1);
QString addressAt(ManuscriptEditor* editor, int position, bool includeEnd);
std::optional<InlineReferences::Anchor> copiedAnchor(ManuscriptEditor* editor, bool title);
std::optional<InlineReferences::Anchor> copiedAnchor(ManuscriptEditor* editor, bool title, const QTextCursor &cursor);
int findAnchor(ManuscriptEditor* editor, const InlineReferences::Anchor& target);
}
