#include "mainwindow.h"
#include "manuscriptsession.h"
#include "manuscripteditor.h"
#include "manuscriptimages.h"
#include "manuscriptlinks.h"
#include "manuscriptreferences.h"
#include "prettytext.h"
#include "referencedialogs.h"
#include <QAction>
#include <QApplication>
#include <QFileInfo>
#include <QMenu>
#include <QMenuBar>

using namespace InlineReferences;

void MainWindow::buildMediaMenus(QMenu* edit, QMenu* format, QMenu* insert)
{
    auto command = [this](QMenu* menu, const QString& name, const char* id, const QString& keys, auto callback) {
        auto* a = menu->addAction(name);
        a->setObjectName(id);
        if (!keys.isEmpty()) a->setShortcut(QKeySequence::fromString(keys, QKeySequence::PortableText));
        connect(a, &QAction::triggered, this, callback);
        return a;
    };
    imageInsert_ = command(insert, tr("Image…"), "insertImage", {}, [this] { editMediaImage(false); });
    format->addSeparator();
    hyperlinkAction_ = command(format, tr("Hyperlink…"), "editHyperlink", "Ctrl+J", [this] { editHyperlink(); });
    edit->addSeparator();
    titleAddress_ = command(edit, tr("Copy Title Address"), "copyTitleAddress", "Ctrl+Alt+J", [this] { copyAddress(true); });
    paragraphAddress_ = command(edit, tr("Copy Paragraph Address"), "copyParagraphAddress", "Ctrl+Alt+P", [this] { copyAddress(false); });
    imageEdit_ = command(edit, tr("Edit Image…"), "editImage", {}, [this] { editMediaImage(true); });
    for (auto* menu : {edit, format, insert}) connect(menu, &QMenu::aboutToShow, this, &MainWindow::updateMediaActions);
}

void MainWindow::updateMediaActions()
{
    if (!active_ || !hyperlinkAction_) return;
    auto* ed = editor();
    const auto at = ManuscriptReferences::selection(ed, ed->textCursor());
    const bool writing = !ed->showManuscriptMarkup() && !ed->isReadOnly() && !ed->virtualRows() && at.valid();
    hyperlinkAction_->setEnabled(writing);
    imageInsert_->setEnabled(writing);
    imageEdit_->setEnabled(writing && at.reference(Kind::Image).has_value());
    const auto line = PrettyText::analyze(at.text, !at.cell.valid() && ed->model().isGeneric());
    titleAddress_->setEnabled(writing && line.headingStyle);
    paragraphAddress_->setEnabled(writing && !line.headingStyle && !line.words.trimmed().isEmpty());
}

void MainWindow::copyAddress(bool title)
{
    if (editor()->showManuscriptMarkup()) return;
    const auto target = ManuscriptReferences::copiedAnchor(editor(), title);
    if (!target) { showNotice(title ? tr("Place the caret on a title.") : tr("Place the caret in a paragraph.")); return; }
    ReferenceDialogs::copyAddress(path(), target->fragment());
    showNotice(tr("Copied %1").arg(QFileInfo(path()).fileName() + target->fragment()));
}

void MainWindow::editHyperlink()
{
    auto* ed = editor();
    if (ed->showManuscriptMarkup() || ed->isReadOnly()) return;
    const auto at = ManuscriptReferences::selection(ed, ed->textCursor());
    if (!at.valid()) { showNotice(tr("Choose words within one paragraph or table cell.")); return; }
    const auto line = PrettyText::analyze(at.text, !at.cell.valid() && ed->model().isGeneric());
    int first = line.visibleOffset(at.first), last = line.visibleOffset(at.last);
    QString current;
    bool named = false;
    if (const auto link = at.reference(Kind::Link)) {
        if (first == last) {
            first = line.visibleOffset(link->labelStart);
            last = line.visibleOffset(link->labelEnd);
        }
        current = link->address;
        named = true;
    } else if (first == last) {
        for (const auto& web : ManuscriptLinks::findAll(line.words)) {
            if (first < web.start || first > web.end) continue;
            first = web.start;
            last = web.end;
            current = line.words.mid(first, last-first);
            break;
        }
    }
    for (const auto& ref : line.references) {
        if (ref.image && first < ref.last && ref.first < last) {
            showNotice(tr("Select words on one side of the picture to create a hyperlink."));
            return;
        }
    }
    const auto label = line.words.mid(first, last-first);
    const auto result = ReferenceDialogs::hyperlink(this, path(), label, current, named);
    if (!result) return;
    const bool plain = result->remove || (!named && result->address == label && !ManuscriptLinks::findAll(label).isEmpty());
    // A physical selection can cut across emphasis and several hyperlinks.
    // Rebuild the three visible pieces so each surviving label keeps its own
    // destination and every character keeps its emphasis.
    QString words = line.words.mid(first, last-first);
    auto styles = line.styles.mid(first, last-first);
    if (first == last) {
        const auto inserted = result->label.isEmpty() ? result->address : result->label;
        words += inserted;
        styles += QVector<quint8>(inserted.size(), quint8(line.styleAtCaret(at.first)));
    }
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

void MainWindow::editMediaImage(bool existing)
{
    auto* ed = editor();
    if (ed->showManuscriptMarkup() || ed->isReadOnly()) return;
    auto caret = ed->textCursor();
    caret.clearSelection();
    const auto at = ManuscriptReferences::selection(ed, caret);
    if (!at.valid()) { showNotice(tr("Place the caret in the manuscript.")); return; }
    const auto original = existing ? at.reference(Kind::Image) : std::nullopt;
    if (existing && !original) { showNotice(tr("Place the caret on an image.")); return; }
    const auto result = ReferenceDialogs::image(this, path(), ed->imageCache(), original);
    if (!result) return;
    QString error;
    const auto image = picture(result->address, result->image);
    const auto refs = parse(image);
    if (refs.size() != 1 || refs.front().address != result->address) {
        showNotice(tr("The image address contains a space followed by a closing circle. Pretty Text reads that pair as the end of the image."));
        return;
    }
    if (original) {
        ManuscriptReferences::replace(ed, at, original->start, original->end, image, &error);
    } else {
        const auto line = PrettyText::analyze(at.text, !at.cell.valid() && ed->model().isGeneric());
        const int pos = line.visibleOffset(at.first);
        const auto before = PrettyText::prefix(line.headingStyle) + line.fragment(0,pos);
        if (before.endsWith(u'\\')) {
            showNotice(PrettyText::imageAfterBackslashMessage());
            return;
        }
        const auto source = before + image + line.fragment(pos,int(line.words.size())) + PrettyText::suffix(line.headingStyle);
        ManuscriptReferences::replace(ed, at, 0, int(at.text.size()), source, &error, int(before.size()+image.size()));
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
