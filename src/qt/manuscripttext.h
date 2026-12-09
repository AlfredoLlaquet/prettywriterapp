#ifndef PRETTYWRITER_MANUSCRIPTTEXT_H
#define PRETTYWRITER_MANUSCRIPTTEXT_H
#include "prettytext.h"

#include <QtCore/QString>
#include <QtCore/QVector>
#include <QTextCursor>
class QTextBlock;
class QTextCursor;
class QTextDocument;

namespace ManuscriptText {
// Qt reserves three valid UTF-16 code units for its own document structure.
// Keep their original value as character-format metadata on one visible code
// unit so manuscript offsets, undo, and clipboard positions stay identical.
void load(QTextDocument *doc, const QString &text);
void insert(QTextCursor &cursor, const QString &text);
void updateBlock(const QTextBlock& block, const QString& original, const QString& replacement);
QString documentText(const QTextDocument *doc);
QString blockText(const QTextBlock &block);
// Empty optional means source and visible positions already coincide.
std::optional<PrettyText::Line> writingProjection(const QTextBlock& block, QStringView source);
QString selectedText(const QTextCursor &cursor);
bool crossHiddenMarker(QTextCursor &cursor, bool backward, QTextCursor::MoveMode mode);
QTextBlock adjacentVisibleBlock(QTextBlock block, bool backward);
void replaceVisibleRange(QTextCursor &cursor, const QString &text);
bool wouldEscapeImage(const QTextCursor& cursor, QStringView inserted);

// A search runs against the visible writing. Its hits still have to address
// the original QTextDocument used by selections, bookmarks and undo.
class VisibleText {
public:
    QString reset(const QTextDocument *document, bool foldMarkers);
    int sourcePosition(int visible, bool afterHidden = false) const;
    int visiblePosition(int source) const;
    bool hasHiddenCharacters() const { return !folds_.isEmpty(); }
private:
    struct Fold { int source, visible, length; };
    QVector<Fold> folds_;
};
}
#endif
