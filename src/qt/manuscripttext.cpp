#include "manuscripttext.h"
#include "prettytext.h"
#include "monoblock.h"
#include <algorithm>

#include <QtGui/QTextBlock>
#include <QtGui/QTextCursor>
#include <QtGui/QTextDocument>
#include <QtGui/QTextFormat>

namespace {
constexpr int originalCodeUnit = QTextFormat::UserProperty + 1;
constexpr auto hasLiterals = "prettywriterLiteralCharacters";

bool reserved(QChar ch)
{
    return ch == QChar::ParagraphSeparator || ch == QChar(0xfdd0) || ch == QChar(0xfdd1);
}

qsizetype nextReserved(const QString &text, qsizetype from = 0)
{
    for (qsizetype i = from; i < text.size(); ++i)
        if (reserved(text.at(i)))
            return i;
    return text.size();
}

QString restore(const QTextDocument *doc, int start, QString text)
{
    if (!doc->property(hasLiterals).toBool())
        return text;
    if (!text.contains(QChar::LineSeparator) && !text.contains(QChar::ReplacementCharacter)) return text;
    // Layout can request the original text while measuring this very block.
    // Read stored formats directly. Moving a QTextCursor here would lay it out again.
    const int end = start + int(text.size());
    for (auto block = doc->findBlock(start); block.isValid() && block.position() < end; block = block.next()) {
        for (auto it = block.begin(); !it.atEnd(); ++it) {
            const auto fragment = it.fragment();
            const auto original = fragment.charFormat().intProperty(originalCodeUnit);
            if (!original) continue;
            const int limit = qMin(end, fragment.position() + fragment.length());
            for (int pos = qMax(start, fragment.position()); pos < limit; ++pos) {
                auto& ch = text[pos - start];
                if (ch == QChar::LineSeparator || ch == QChar::ReplacementCharacter)
                    ch = QChar(static_cast<ushort>(original));
            }
        }
    }
    return text;
}
}

void ManuscriptText::load(QTextDocument *doc, const QString &text)
{
    doc->setProperty(hasLiterals, false);
    if (nextReserved(text) == text.size()) {
        doc->setPlainText(text);
        return;
    }
    const bool undo = doc->isUndoRedoEnabled();
    doc->setUndoRedoEnabled(false);
    doc->clear();
    QTextCursor cursor(doc);
    cursor.beginEditBlock();
    insert(cursor, text);
    cursor.endEditBlock();
    doc->setUndoRedoEnabled(undo);
}

void ManuscriptText::insert(QTextCursor &cursor, const QString &text)
{
    QTextDocument *doc = cursor.document();
    const qsizetype first = nextReserved(text);
    if (first == text.size() && !doc->property(hasLiterals).toBool()) {
        cursor.insertText(text);
        return;
    }
    QTextCharFormat normal = cursor.charFormat();
    normal.clearProperty(originalCodeUnit);
    if (first == text.size()) {
        cursor.insertText(text, normal);
        return;
    }
    doc->setProperty(hasLiterals, true);
    qsizetype pos = 0;
    for (qsizetype i = first; i < text.size(); i = nextReserved(text, pos)) {
        if (i > pos)
            cursor.insertText(text.mid(pos, i-pos), normal);
        QTextCharFormat literal = normal;
        const auto value = text.at(i);
        literal.setProperty(originalCodeUnit, int(value.unicode()));
        const QChar visible = value == QChar::ParagraphSeparator
                ? QChar::LineSeparator : QChar::ReplacementCharacter;
        cursor.insertText(QString(visible), literal);
        pos = i + 1;
    }
    if (pos < text.size())
        cursor.insertText(text.mid(pos), normal);
}

QString ManuscriptText::documentText(const QTextDocument *doc)
{
    // Qt's toPlainText() also replaces NBSP. Convert only physical line ends.
    QString text = doc->toRawText();
    text.replace(QChar::ParagraphSeparator, u'\n');
    return restore(doc, 0, text);
}

void ManuscriptText::updateBlock(const QTextBlock& block, const QString& original, const QString& replacement)
{
    if (original == replacement)
        return;
    const int common = int(qMin(original.size(), replacement.size()));
    int prefix = 0, suffix = 0;
    while (prefix < common && original[prefix] == replacement[prefix])
        ++prefix;
    while (suffix < common - prefix && original[original.size() - 1 - suffix] == replacement[replacement.size() - 1 - suffix])
        ++suffix;
    QTextCursor edit(block);
    edit.setPosition(block.position() + prefix);
    edit.setPosition(block.position() + int(original.size()) - suffix, QTextCursor::KeepAnchor);
    insert(edit, replacement.mid(prefix, replacement.size() - prefix - suffix));
}

QString ManuscriptText::blockText(const QTextBlock &block)
{
    if (!block.isValid())
        return {};
    return restore(block.document(), block.position(), block.text());
}

std::optional<PrettyText::Line> ManuscriptText::writingProjection(const QTextBlock& block, QStringView source)
{
    if (const auto mono = Monoblock::at(block)) {
        if (mono->boundary(block)) return PrettyText::Line{};
    } else {
        const bool generic = !block.document()->property("crumbMode").toBool();
        if (PrettyText::hasPresentation(source, generic)) return PrettyText::analyze(source, generic);
    }
    return std::nullopt;
}

QString ManuscriptText::selectedText(const QTextCursor &cursor)
{
    const auto *doc = cursor.document();
    const auto first = doc->findBlock(cursor.selectionStart());
    const auto last = doc->findBlock(cursor.selectionEnd());
    QString result;
    const bool raw = doc->property("prettyRaw").toBool();
    const bool generic = !doc->property("crumbMode").toBool();
    bool haveLine = false;
    for (auto block = first; block.isValid(); block = block.next()) {
        const auto mono = raw ? std::nullopt : Monoblock::at(block);
        if (mono && mono->boundary(block)) {
            if (block == last) break;
            continue;
        }
        if (haveLine) result += u'\n';
        haveLine = true;
        const auto text = blockText(block);
        const int start = qMax(0, cursor.selectionStart() - block.position());
        const int end = qMin(block.length() - 1, cursor.selectionEnd() - block.position());
        if (raw || mono)
            result += text.mid(start, end - start);
        else {
            const auto p = PrettyText::analyze(text, generic);
            const int from = p.visibleOffset(start);
            result += p.words.mid(from, p.visibleOffset(end) - from);
        }
        if (block == last) break;
    }
    return result;
}

QString ManuscriptText::VisibleText::reset(const QTextDocument *doc, bool foldMarkers)
{
    folds_.clear();
    QString raw = documentText(doc);
    if (!foldMarkers) return raw;
    QString text;
    int nextSource = 0, priorEnd = -1;
    auto foldTo = [&](int position) {
        if (position > nextSource)
            folds_.append({nextSource, int(text.size()), position - nextSource});
        nextSource = position + 1;
    };
    for (auto block = doc->begin(); block.isValid(); block = block.next()) {
        const auto mono = Monoblock::at(block);
        if (mono && mono->boundary(block)) continue;
        if (priorEnd >= 0) {
            foldTo(priorEnd);
            text += u'\n';
        }
        const auto line = blockText(block);
        const auto parsed = mono ? PrettyText::literalLine(line)
            : PrettyText::analyze(line, !doc->property("crumbMode").toBool());
        for (int i = 0; i < parsed.words.size(); ++i) {
            foldTo(block.position() + parsed.source[i]);
            text += parsed.words[i];
        }
        priorEnd = block.position() + block.length() - 1;
    }
    foldTo(doc->characterCount() - 1);
    return text;
}

int ManuscriptText::VisibleText::sourcePosition(int visible, bool afterHidden) const
{
    auto it = std::lower_bound(folds_.cbegin(), folds_.cend(), visible,
                               [](Fold f, int pos) { return f.visible < pos; });
    if (afterHidden)
        while (it != folds_.cend() && it->visible == visible)
            ++it;
    if (it == folds_.cbegin()) return visible;
    --it;
    return visible + it->source + it->length - it->visible;
}

int ManuscriptText::VisibleText::visiblePosition(int source) const
{
    auto it = std::lower_bound(folds_.cbegin(), folds_.cend(), source,
                               [](Fold f, int pos) { return f.source < pos; });
    if (it == folds_.cbegin()) return source;
    --it;
    return it->visible + qMax(0, source - it->source - it->length);
}

QTextBlock ManuscriptText::adjacentVisibleBlock(QTextBlock block, bool backward)
{
    do { block = backward ? block.previous() : block.next(); } while (block.isValid() && !block.isVisible());
    return block;
}

bool ManuscriptText::crossHiddenMarker(QTextCursor &cursor, bool backward, QTextCursor::MoveMode mode)
{
    if (backward ? !cursor.atBlockStart() : !cursor.atBlockEnd()) return false;
    const auto adjacent = backward ? cursor.block().previous() : cursor.block().next();
    if (!adjacent.isValid() || adjacent.isVisible()) return false;
    if (backward) cursor.setPosition(adjacent.position() - 1, mode);
    else if (adjacent.next().isValid()) cursor.setPosition(adjacent.next().position(), mode);
    return true;
}

bool ManuscriptText::wouldEscapeImage(const QTextCursor& cursor, QStringView inserted)
{
    if ((!inserted.isEmpty() && !inserted.endsWith(u'\\')) || (inserted.isEmpty() && !cursor.hasSelection()))
        return false;
    const auto* doc = cursor.document();
    if (doc->property("prettyRaw").toBool()) return false;
    const auto last = doc->findBlock(cursor.selectionEnd());
    const auto source = blockText(last);
    if (!source.contains(u'●') || Monoblock::at(last)) return false;
    const bool generic = !doc->property("crumbMode").toBool();
    const auto right = PrettyText::analyze(source, generic);
    if (!right.imageAt(right.visibleOffset(cursor.selectionEnd() - last.position()))) return false;
    if (!inserted.isEmpty()) return true;
    const auto first = doc->findBlock(cursor.selectionStart());
    const auto left = first == last ? right : PrettyText::analyze(blockText(first), generic);
    const int offset = left.visibleOffset(cursor.selectionStart() - first.position());
    return offset > 0 && left.words[offset - 1] == u'\\';
}

void ManuscriptText::replaceVisibleRange(QTextCursor &cursor, const QString &text)
{
    auto* doc = cursor.document();
    if (doc->property("prettyRaw").toBool()) {
        insert(cursor, text);
        return;
    }
    const auto first = doc->findBlock(cursor.selectionStart()), last = doc->findBlock(cursor.selectionEnd());
    const auto mono = Monoblock::at(first);
    if (mono && !mono->boundary(first) && last.blockNumber() < mono->close.blockNumber()) {
        insert(cursor, text);
        return;
    }
    if (!cursor.hasSelection() && !text.contains(u'\n')) {
        const auto previous = doc->characterAt(cursor.position() - 1), next = doc->characterAt(cursor.position());
        if (!PrettyText::reserved(previous) && !PrettyText::reserved(next) && previous != u'\\' && next != u'\\') {
            // In the middle of prose or a styled run the raw insertion point
            // already carries its formatting. Avoid parsing a long paragraph.
            insert(cursor, PrettyText::escapeLiteral(text));
            return;
        }
    }
    const bool generic = !doc->property("crumbMode").toBool();
    const auto firstText = blockText(first), lastText = first == last ? firstText : blockText(last);
    if (!PrettyText::hasPresentation(firstText, generic) && !PrettyText::hasPresentation(lastText, generic)) {
        insert(cursor, PrettyText::escapeLiteral(text));
        return;
    }
    const auto a = PrettyText::analyze(firstText, generic),
               b = first == last ? a : PrettyText::analyze(lastText, generic);
    const int left = a.visibleOffset(cursor.selectionStart() - first.position()),
              right = b.visibleOffset(cursor.selectionEnd() - last.position());
    const auto l = a.words.left(left), r = b.words.mid(right);
    const int inherited = cursor.hasSelection() && left < a.styles.size()
        ? a.styles[left] : a.styleAtCaret(cursor.selectionStart() - first.position());
    if (first == last && !text.contains(u'\n')) {
        const auto line = a.replace(firstText, cursor.selectionStart() - first.position(),
            cursor.selectionEnd() - first.position(), text, inherited);
        updateBlock(first, firstText, line);
        const auto revised = PrettyText::analyze(line, generic);
        const int next = left + int(text.size());
        cursor.setPosition(first.position() + revised.caretAfter(next));
        return;
    }
    const auto content = l + text + r;
    const bool moveTitle = first == last && left == 0 && !r.isEmpty() && text.startsWith(u'\n');
    const int style = moveTitle ? 0 : (first == last || left > 0) ? a.headingStyle : b.headingStyle;
    auto pieces = text.split(u'\n');
    for (auto& piece : pieces)
        piece = PrettyText::marked(piece, QVector<quint8>(piece.size(), inherited));
    const auto prefix = PrettyText::joinInline(a.fragment(0, left), pieces.first());
    if (!prefix) return;
    pieces.first() = *prefix;
    const auto suffix = PrettyText::joinInline(pieces.last(), b.fragment(right, int(b.words.size())));
    if (!suffix) return;
    pieces.last() = *suffix;
    if (pieces.size() == 1) {
        pieces.first() = PrettyText::title(style, pieces.first());
    } else {
        pieces.first() = PrettyText::title(style, pieces.first());
        if (moveTitle || (first != last && !r.isEmpty()))
            pieces.last() = PrettyText::title(b.headingStyle, pieces.last());
    }
    const QString output = pieces.join(u'\n');
    const int base = first.position();
    cursor.setPosition(base);
    cursor.setPosition(last.position() + last.length() - 1, QTextCursor::KeepAnchor);
    insert(cursor, output);
    const int target = left + text.size();
    const int lastBreak = content.left(target).lastIndexOf(u'\n');
    const auto block
        = doc->findBlockByNumber(doc->findBlock(base).blockNumber() + int(content.left(target).count(u'\n')));
    const auto parsed = PrettyText::analyze(block.text(), generic);
    const int next = target - lastBreak - 1;
    cursor.setPosition(block.position()
        + (next ? parsed.source.value(next - 1, block.length() - 2) + 1
                : PrettyText::prefixSize(parsed.headingStyle)));
}
