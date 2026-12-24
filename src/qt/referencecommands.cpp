#include "cloudstorage.h"
#include "mainwindow.h"
#include "manuscriptsession.h"
#include "manuscripteditor.h"
#include "manuscriptimages.h"
#include "manuscriptlinks.h"
#include "manuscriptreferences.h"
#include "prettytext.h"
#include "referenceformats.h"
#include "monoblock.h"
#include <algorithm>
#include "referencedialogs.h"
#include <QAction>
#include <QApplication>
#include <QFileInfo>
#include <QMenu>
#include <QMenuBar>
#include <QPointer>

using namespace InlineReferences;

namespace {
std::optional<ReferenceFormats::Span> linkAt(const ManuscriptReferences::Selection &at,
                                           const PrettyText::Line &line)
{
    const int first = line.visibleOffset(at.first), last = line.visibleOffset(at.last);
    std::optional<ReferenceFormats::Span> previous;
    for (const auto &span : ReferenceFormats::spans(at.text, line)) {
        if (span.ref.kind != Kind::Link || first < span.first || last > span.last) continue;
        if (first < span.last) return span;
        if (span.bare || at.first < span.ref.end) previous = span;
    }
    return previous;
}
}

void MainWindow::buildMediaMenus(QMenu* edit, QMenu* insert)
{
    auto command = [this](QMenu* menu, const QString& name, const char* id, const QString& keys, auto callback) {
        auto* a = menu->addAction(name);
        a->setObjectName(id);
        if (!keys.isEmpty()) a->setShortcut(QKeySequence::fromString(keys, QKeySequence::PortableText));
        connect(a, &QAction::triggered, this, callback);
        return a;
    };
    hyperlinkAction_ = command(insert, tr("Hyperlink…"), "editHyperlink", "Ctrl+J", [this] { editHyperlink(LinkAction::Create, editor()->textCursor()); });
    editExistingHyperlink_ = command(insert, tr("Edit Hyperlink…"), "editExistingHyperlink", {}, [this] { editHyperlink(LinkAction::Edit, editor()->textCursor()); });
    insert->addSeparator();
    imageInsert_ = command(insert, tr("Image…"), "insertImage", {}, [this] { editMediaImage(false, editor()->textCursor()); });
    imageEdit_ = command(insert, tr("Edit Image…"), "editImage", {}, [this] { editMediaImage(true, editor()->textCursor()); });
    edit->addSeparator();
    titleAddress_ = command(edit, tr("Copy Title Address"), "copyTitleAddress", "Ctrl+Alt+J", [this] { copyAddress(true, editor()->textCursor()); });
    paragraphAddress_ = command(edit, tr("Copy Paragraph Address"), "copyParagraphAddress", "Ctrl+Alt+P", [this] { copyAddress(false, editor()->textCursor()); });
    for (auto* menu : {edit, insert}) connect(menu, &QMenu::aboutToShow, this, &MainWindow::updateMediaActions);
}

namespace {
// Analyze the logical paragraph once for all four menu commands, the two
// address commands and the footer. A wrapped cell can occupy several lines.
struct MediaTarget {
    bool writable = false, image = false, hyperlink = false, named = false, title = false, paragraph = false;
    QString location;

    MediaTarget(ManuscriptEditor *editor, const QTextCursor &cursor)
    {
        if (editor->showManuscriptMarkup() || (editor->virtualRows() && cursor == editor->textCursor())) return;
        if (const auto block = Monoblock::at(cursor.block())) {
            location = QObject::tr("Fixed-width block · %1").arg(block->language.isEmpty() ? QObject::tr("Text") : block->language);
            return;
        }
        auto at = ManuscriptReferences::selection(editor, cursor);
        writable = at.valid() && !editor->isReadOnly();
        if (!at.valid() && cursor.hasSelection()) {
            auto caret = cursor;
            caret.clearSelection();
            at = ManuscriptReferences::selection(editor, caret);
        }
        if (!at.valid()) return;
        const auto line = PrettyText::analyze(at.text, !at.cell.valid() && editor->model().isGeneric());
        title = line.headingStyle != 0;
        paragraph = !title && !line.words.trimmed().isEmpty();
        if (const auto picture = at.reference(Kind::Image)) {
            image = true;
            location = QObject::tr("Image · %1").arg(QFileInfo(picture->address).fileName());
        } else if (const auto link = linkAt(at, line)) {
            hyperlink = true;
            named = !link->bare;
            location = QObject::tr("Link · %1").arg(link->ref.address);
        } else if (at.cell.valid()) {
            location = QObject::tr("Row %1 · Column %2").arg(at.cell.row + 1).arg(at.cell.column + 1);
        }
    }

    bool supports(const QString &id) const
    {
        if (!writable) return false;
        if (id == "editImage" || id == "copyImageAddress" || id == "deleteImage") return image;
        if (id == "openLink" || id == "copyLinkAddress") return hyperlink;
        if (id == "removeHyperlink") return named;
        if (id == "editExistingHyperlink") return hyperlink;
        if (id == "copyTitleAddress") return title;
        if (id == "copyParagraphAddress") return paragraph;
        return id == "editHyperlink" || id == "insertImage";
    }
};
}

bool MainWindow::mediaAvailableAt(const QString &id, ManuscriptEditor *ed, const QTextCursor &cursor) const
{
    return MediaTarget(ed, cursor).supports(id);
}

void MainWindow::updateMediaActions()
{
    if (!active_ || !hyperlinkAction_) return;
    const MediaTarget target(editor(), editor()->textCursor());
    for (auto *action : {hyperlinkAction_, editExistingHyperlink_, imageInsert_, imageEdit_, titleAddress_, paragraphAddress_})
        action->setEnabled(target.supports(action->objectName()));
    if (currentLocation_ != target.location) {
        currentLocation_ = target.location;
        updateFooter();
    }
}

void MainWindow::copyAddress(bool title, const QTextCursor &cursor)
{
    if (editor()->showManuscriptMarkup()) return;
    const auto target = ManuscriptReferences::copiedAnchor(editor(), title, cursor);
    if (!target) { showNotice(title ? tr("Place the caret on a title.") : tr("Place the caret in a paragraph.")); return; }
    ReferenceDialogs::copyAddress(path(), target->fragment());
    showNotice(tr("Copied %1").arg(QFileInfo(path()).fileName() + target->fragment()));
}

void MainWindow::editHyperlink(LinkAction action, const QTextCursor &cursor)
{
    QPointer<ManuscriptEditor> ed = editor();
    if (ed->showManuscriptMarkup() || ed->isReadOnly()) return;
    const auto at = ManuscriptReferences::selection(ed, cursor);
    if (!at.valid()) { showNotice(tr("Choose words within one paragraph or table cell.")); return; }
    auto line = PrettyText::analyze(at.text, !at.cell.valid() && ed->model().isGeneric());
    int first = line.visibleOffset(at.first), last = line.visibleOffset(at.last);
    const auto target = linkAt(at, line);
    if (action == LinkAction::Remove && (!target || target->bare)) return;
    const bool existing = target && (action == LinkAction::Edit || action == LinkAction::Remove ||
        (action == LinkAction::Shortcut && (at.first == at.last ||
            (first == target->first && last == target->last))));
    if (!existing && action == LinkAction::Edit) return;
    QString current;
    if (existing) {
        first = target->first;
        last = target->last;
        current = target->bare ? line.words.mid(first, last - first) : target->ref.address;
    }
    for (const auto& ref : line.references) {
        if (ref.image && first < ref.last && ref.first < last) {
            showNotice(tr("Select words on one side of the picture to create a hyperlink."));
            return;
        }
    }
    const auto label = line.words.mid(first, last-first);
    const auto valid = validateEditingTarget();
    const auto result = action == LinkAction::Remove
        ? std::optional<ReferenceDialogs::LinkEdit>({current, label, true})
        : ReferenceDialogs::hyperlink(this, path(), label, current, existing, existing && !target->bare);
    if (ed && editor() == ed.data()) restoreEditorFocus();
    if (!result || !valid()) return;
    const bool bare = existing && target->bare && (result->label == label || result->label == result->address);
    QString words = result->remove ? label : result->label;
    if (bare || words.isEmpty()) words = result->address;
    const bool plain = result->remove || bare ||
        (!existing && words == result->address && !ManuscriptLinks::findAll(words).isEmpty());

    // Keep emphasis on unchanged characters. New letters inherit the style
    // of the word they replace, or the insertion point in ordinary prose.
    auto styles = line.styles.mid(first, last - first);
    if (words != label) {
        int left = 0, right = 0;
        const int common = int(qMin(words.size(), label.size()));
        while (left < common && words[left] == label[left]) ++left;
        while (right < common - left && words[words.size()-1-right] == label[label.size()-1-right]) ++right;
        const auto style = styles.isEmpty() ? quint8(line.styleAtCaret(at.first))
            : styles.at(qMin(left, int(styles.size()) - 1));
        styles = styles.first(left) + QVector<quint8>(words.size()-left-right, style) + styles.last(right);
    }

    // A surviving piece of a bare URL can no longer identify its destination
    // on its own. Preserve the address on that piece as a named link.
    for (const auto &span : ReferenceFormats::spans(at.text, line)) {
        if (!span.bare || !((span.first < first && first < span.last) ||
                            (span.first < last && last < span.last))) continue;
        const auto markup = link(u"x", span.ref.address);
        line.references.append({0, 0, span.first, span.last, markup.left(1), markup.mid(2), false});
    }
    std::sort(line.references.begin(), line.references.end(),
        [](const auto &a, const auto &b) { return a.first < b.first; });
    auto middle = PrettyText::marked(words, styles);
    if (!plain) {
        middle = link(middle, result->address);
        if (!middle.startsWith(u'◖')) {
            showNotice(tr("A hyperlink needs a word or symbol before its final backslashes."));
            return;
        }
        const auto targets = parse(middle);
        if (targets.size() != 1 || targets.front().address != result->address) {
            showNotice(tr("Pretty Text could not read the whole address. Check its parentheses or the quoted manuscript title."));
            return;
        }
    }
    int seam = 0;
    auto body = PrettyText::joinInline(line.fragment(0,first), middle);
    if (body) body = PrettyText::joinInline(*body, line.fragment(last,int(line.words.size())), &seam);
    if (!body) { showNotice(PrettyText::imageAfterBackslashMessage()); return; }
    const auto source = PrettyText::title(line.headingStyle, *body);
    QString error;
    if (!ManuscriptReferences::replace(ed, at, 0, int(at.text.size()), source, &error, PrettyText::prefixSize(line.headingStyle)+seam)
        && !error.isEmpty()) showNotice(error);
    updateMediaActions();
}

void MainWindow::editMediaImage(bool existing, const QTextCursor &cursor)
{
    QPointer<ManuscriptEditor> ed = editor();
    if (ed->showManuscriptMarkup() || ed->isReadOnly()) return;
    auto caret = cursor;
    if (!existing) caret.clearSelection();
    const auto at = ManuscriptReferences::selection(ed, caret);
    if (!at.valid()) { showNotice(tr("Place the caret in the manuscript.")); return; }
    const auto original = existing ? at.reference(Kind::Image) : std::nullopt;
    if (existing && !original) { showNotice(tr("Place the caret on an image.")); return; }
    const auto valid = validateEditingTarget();
    auto result = ReferenceDialogs::image(this, path(), ed->imageCache(), original, ed->wrappedImageSpace());
    // The desktop may still be transferring keyboard focus from the dialog.
    // Return to the original manuscript only if it is still the active tab.
    if (ed && active_ && editor() == ed.data()) restoreEditorFocus();
    if (!result || !valid()) return;
    QString error;
    if (Cloud::isCloud(path()) && !Cloud::storePicture(path(), path(), result->address, error)) {
        showNotice(error);
        return;
    }
    const auto image = picture(result->address, result->image);
    const auto refs = parse(image);
    if (refs.size() != 1 || refs.front().address != result->address) {
        showNotice(tr("The image address contains a space followed by a closing circle. Pretty Text reads that pair as the end of the image."));
        return;
    }
    if (original) {
        if (ManuscriptReferences::replace(ed, at, original->start, original->end, image, &error))
            ed->selectPictureAt(ed->textCursor(), true);
    } else {
        const auto line = PrettyText::analyze(at.text, !at.cell.valid() && ed->model().isGeneric());
        const int pos = line.visibleOffset(at.first);
        const auto before = PrettyText::prefix(line.headingStyle) + line.fragment(0,pos);
        if (before.endsWith(u'\\')) {
            showNotice(PrettyText::imageAfterBackslashMessage());
            return;
        }
        const auto source = before + image + line.fragment(pos,int(line.words.size())) + PrettyText::suffix(line.headingStyle);
        if (ManuscriptReferences::replace(ed, at, 0, int(at.text.size()), source, &error, int(before.size()+image.size())))
            ed->selectPictureAt(ed->textCursor(), true);
    }
    if (!error.isEmpty()) showNotice(error);
    updateMediaActions();
}

bool ManuscriptSession::followAddress(const QString& address)
{
    const auto anchor = InlineReferences::anchor(address);
    const auto url = InlineReferences::resolve(anchor ? anchor->file : address, path());
    const bool same = anchor && anchor->file.isEmpty();
    if (!same && url.isEmpty()) {
        showNotice(tr("Save this manuscript to give relative addresses a folder, or choose an absolute file path."));
        return true;
    }
    if (!same && !url.isLocalFile()) {
        ManuscriptLinks::open(anchor ? QUrl(address) : url, editor_);
        return true;
    }
    ManuscriptSession* destination = this;
    if (!same) {
        const auto local = url.toLocalFile();
        if (!local.endsWith(QStringLiteral(".pretty.txt"), Qt::CaseInsensitive)) {
            ManuscriptLinks::open(url, editor_);
            return true;
        }
        if (!host_->openDocumentInTab(local)) return true;
        destination = MainWindow::findOpen(local);
    }
    if (destination && anchor) {
        const int pos = ManuscriptReferences::findAnchor(destination->editor_, *anchor);
        if (pos >= 0) destination->jump(pos, true);
        else destination->showNotice(tr("The manuscript has no matching %1 for “%2”.")
                .arg(anchor->level ? tr("title") : tr("paragraph"), anchor->text));
    }
    return true;
}
