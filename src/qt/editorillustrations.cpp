#include "manuscripteditor.h"
#include "manuscripttext.h"
#include "monoblock.h"
#include <algorithm>

void ManuscriptEditor::setManuscriptFile(const QString& path)
{
    if (path == manuscriptFile_) return;
    manuscriptFile_ = path;
    screenRows_.clear();
    document()->markContentsDirty(0, document()->characterCount());
    viewport()->update();
}

ManuscriptEditor::ScreenPart ManuscriptEditor::illustrationPart(const QTextBlock& block) const
{
    if (!block.text().contains(u'●')) return {};
    const auto text = ManuscriptText::blockText(block);
    const int first = block.blockNumber();
    auto screen = screenRows_.value(first);
    if (!screen) {
        const auto references = InlineReferences::parse(text);
        if (std::none_of(references.begin(),references.end(),[](const auto& r) { return r.kind == InlineReferences::Kind::Image; }) || Monoblock::at(block)) return {};
        const auto width = qMax(1., viewport()->width() - 2*document()->documentMargin() - 4);
        PrettyTable::Table paragraph;
        paragraph.widths = {100};
        paragraph.rows = {{text}};
        TableView::Media media{imageCache_.get(), manuscriptFile_, true, model_->isGeneric(), {}};
        if (!media.generic) {
            const auto& rec = model_->record(first);
            if (rec.valid) {
                const auto parsed = PrettyText::analyze(text, false);
                auto range = [&](int start,int end,bool bold) {
                    QTextCharFormat format;
                    if (bold) format.setFontWeight(QFont::Bold);
                    else format.setFontItalic(true);
                    const int a = parsed.visibleOffset(start), b = parsed.visibleOffset(end);
                    if (b > a) media.fields.append({a,b-a,format});
                };
                range(rec.headerStart,rec.headerEnd,false);
                range(rec.titleStart,rec.titleEnd,true);
            }
        }
        screen = std::make_shared<TableView::Row>(paragraph,0,width,paragraphFont(block),viewport(),100,
                 PrettyTable::Position{},TableView::Draft{},0,media);
        screenRows_.insert(first,screen);
    }
    return {screen, first, first+1, screen->steps(), 0, screen->height(), false, true};
}
