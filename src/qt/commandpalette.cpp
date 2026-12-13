#include "commandshortcuts.h"
#include "commandicons.h"
#include "mainwindow.h"
#include "manuscripteditor.h"

#include <QAction>
#include <QDialog>
#include <QDialogButtonBox>
#include <QHeaderView>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QScreen>
#include <QSettings>
#include <QSignalBlocker>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <algorithm>
#include <utility>

namespace {
constexpr int recentLimit = 10;
constexpr auto recentKey = "commands/recent";

// Ignore punctuation in labels such as “Fixed-Width Block” and “Image…”.
// Decompose accented letters before removing their combining marks.
QString searchText(const QString &label)
{
    QString result;
    for (const auto letter : label.normalized(QString::NormalizationForm_KD).toCaseFolded()) {
        if (letter.isLetterOrNumber()) result += letter;
        else if (!letter.isMark() && !result.isEmpty() && !result.endsWith(u' ')) result += u' ';
    }
    return result.trimmed();
}

QString aliases(const QString &id)
{
    if (id.startsWith("mono.")) return QStringLiteral("monospace monospaced code block");
    static const QHash<QString, QString> terms{
        {"insertImage", "insert picture photo illustration"}, {"editImage", "edit picture photo illustration"},
        {"copyImageAddress", "picture photo illustration path"}, {"deleteImage", "remove picture photo illustration"},
        {"editHyperlink", "add link web address url"}, {"editExistingHyperlink", "change link web address url"},
        {"follow-link-reference-or-mention", "open link"}, {"offline-thesaurus", "synonyms"},
        {"keyboard-shortcuts", "hotkeys key bindings"}, {"settings", "preferences options"},
        {"find-regular-expression", "regex regexp"}, {"find-forward", "search"},
        {"find-and-replace", "search replace"}, {"insert-divider", "horizontal rule separator"},
        {"insert-symbol", "unicode emoji"}, {"manuscript-statistics", "word count"},
        {"new-tab", "new tab document"}, {"prettyTextView", "source markup"},
        {"writingView", "return to writing view"}, {"switchManuscriptView", "toggle view"}
    };
    return terms.value(id);
}

QString displayName(const CommandShortcuts::Command &command)
{
    // The same command can copy a paragraph in one tab and a crumb in another.
    // Keep the registry's distinct names for the two explicit view destinations.
    static const QStringList changingNames{
        "new-crumb", "copy-crumb", "delete-current-crumb", "go-to-crumb-number",
        "search-genres", "change-genre-order", "editPrettyText"
    };
    if (changingNames.contains(command.id) && !command.actions.isEmpty() && command.actions.first())
        return command.actions.first()->text().section(u'\t', 0, 0).remove(u'&');
    return command.name;
}

struct Entry {
    QString id, name, location, shortcut, reason;
    QString nameKey, pathKey, words;
    int recent = recentLimit;

    int rank(const QString &query, const QStringList &terms) const
    {
        if (query.isEmpty()) return recent;
        if (query == nameKey) return 0;
        int score = 1;
        for (const auto &term : terms) {
            if (words.contains(u' ' + term)) continue;
            if (!words.contains(term)) return -1;
            score = 2;
        }
        return score;
    }
};

class CommandPalette final : public QDialog {
public:
    CommandPalette(QWidget *owner, const QString &view, QList<Entry> entries)
        : QDialog(owner), entries_(std::move(entries))
    {
        setAttribute(Qt::WA_DeleteOnClose);
        setObjectName("commandPalette");
        setWindowTitle(tr("Command Palette — Pretty Writer™"));
        auto *layout = new QVBoxLayout(this);
        auto *heading = new QLabel(view, this);
        heading->setObjectName("commandPaletteView");
        layout->addWidget(heading);
        search_ = new QLineEdit(this);
        search_->setObjectName("commandPaletteSearch");
        search_->setAccessibleName(tr("Search commands"));
        search_->setPlaceholderText(tr("Search commands and menus"));
        CommandIcons::addSearchClearButton(search_);
        layout->addWidget(search_);
        results_ = new QTreeWidget(this);
        results_->setObjectName("commandPaletteResults");
        results_->setAccessibleName(tr("Matching commands"));
        results_->setHeaderLabels({tr("Command"), tr("Menu or location"), tr("Shortcut")});
        results_->setRootIsDecorated(false);
        results_->setUniformRowHeights(true);
        results_->setAlternatingRowColors(true);
        results_->setSelectionMode(QAbstractItemView::SingleSelection);
        layout->addWidget(results_, 1);
        status_ = new QLabel(this);
        status_->setObjectName("commandPaletteReason");
        status_->setTextFormat(Qt::PlainText);
        status_->setWordWrap(true);
        layout->addWidget(status_);
        auto *buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, this);
        run_ = buttons->addButton(tr("Run"), QDialogButtonBox::AcceptRole);
        run_->setObjectName("commandPaletteRun");
        run_->setDefault(true);
        layout->addWidget(buttons);
        connect(buttons, &QDialogButtonBox::accepted, this, &CommandPalette::accept);
        connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
        connect(search_, &QLineEdit::textChanged, this, &CommandPalette::filterResults);
        connect(results_, &QTreeWidget::currentItemChanged, this, &CommandPalette::describeSelection);
        connect(results_, &QTreeWidget::itemDoubleClicked, this, [this](QTreeWidgetItem *row) {
            results_->setCurrentItem(row);
            accept();
        });
        search_->installEventFilter(this);
        results_->installEventFilter(this);
        filterResults();

        // Measure once, so the columns stay put as the writer types.
        auto *header = results_->header();
        header->setStretchLastSection(false);
        header->setMinimumSectionSize(fontMetrics().horizontalAdvance(tr("Change Column Width…")));
        header->setSectionResizeMode(0, QHeaderView::Stretch);
        results_->resizeColumnToContents(1);
        results_->resizeColumnToContents(2);
        const auto size = QSize(fontMetrics().averageCharWidth() * 110, fontMetrics().height() * 27);
        resize(size.boundedTo(owner->screen()->availableGeometry().size() * 0.9));
        search_->setFocus();
    }

    QString chosenCommand() const { return chosen_; }

    void accept() override
    {
        if (!run_->isEnabled() || !chosen_.isEmpty() || !results_->currentItem()) return;
        chosen_ = results_->currentItem()->data(0, Qt::UserRole).toString();
        QDialog::accept();
    }

protected:
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (event->type() != QEvent::KeyPress) return QDialog::eventFilter(watched, event);
        const auto *key = static_cast<QKeyEvent *>(event);
        if (key->modifiers() & ~Qt::KeypadModifier) return QDialog::eventFilter(watched, event);
        switch (key->key()) {
        case Qt::Key_Return:
        case Qt::Key_Enter:
            if (!key->isAutoRepeat()) accept();
            return true;
        case Qt::Key_Up:
        case Qt::Key_Down: {
            const int position = results_->indexOfTopLevelItem(results_->currentItem());
            const int next = position + (key->key() == Qt::Key_Up ? -1 : 1);
            if (auto *row = results_->topLevelItem(next)) {
                results_->setCurrentItem(row);
                results_->scrollToItem(row);
            }
            return true;
        }
        default:
            return QDialog::eventFilter(watched, event);
        }
    }

private:
    void describeSelection()
    {
        const auto *row = results_->currentItem();
        const auto reason = row ? row->data(0, Qt::UserRole + 1).toString() : tr("No commands match your search.");
        run_->setEnabled(row && reason.isEmpty());
        if (!reason.isEmpty()) status_->setText(reason);
        else if (row->data(0, Qt::UserRole + 2).toBool())
            status_->setText(tr("Recent commands appear in bold. Press Enter to run the selected command."));
        else status_->setText(tr("Choose a command with Up or Down. Press Enter to run it or Escape to cancel."));
    }

    void filterResults()
    {
        const auto query = searchText(search_->text());
        const auto terms = query.split(u' ', Qt::SkipEmptyParts);
        struct Match { const Entry *entry; int rank; };
        QList<Match> matches;
        for (const auto &entry : std::as_const(entries_)) {
            const auto rank = entry.rank(query, terms);
            if (rank >= 0) matches.append({&entry, rank});
        }
        std::sort(matches.begin(), matches.end(), [&](const Match &left, const Match &right) {
            const auto &a = *left.entry, &b = *right.entry;
            if (a.reason.isEmpty() != b.reason.isEmpty()) return a.reason.isEmpty();
            if (left.rank != right.rank) return left.rank < right.rank;
            if (query.isEmpty() && a.nameKey != b.nameKey) return a.nameKey < b.nameKey;
            if (a.pathKey != b.pathKey) return a.pathKey < b.pathKey;
            return a.id < b.id;
        });
        const QSignalBlocker changes(results_);
        results_->clear();
        for (const auto &match : std::as_const(matches)) {
            const auto &entry = *match.entry;
            auto *row = new QTreeWidgetItem(results_, {entry.name, entry.location, entry.shortcut});
            const bool recent = query.isEmpty() && entry.recent < recentLimit;
            row->setData(0, Qt::UserRole, entry.id);
            row->setData(0, Qt::UserRole + 1, entry.reason);
            row->setData(0, Qt::UserRole + 2, recent);
            if (recent) {
                auto font = results_->font();
                font.setBold(true);
                row->setFont(0, font);
                row->setData(0, Qt::AccessibleDescriptionRole, tr("Recent command"));
            }
            if (!entry.reason.isEmpty()) {
                // Allow keyboard selection so an unavailable result explains itself.
                row->setData(0, Qt::AccessibleDescriptionRole, entry.reason);
                for (int column = 0; column < 3; ++column)
                    row->setForeground(column, results_->palette().brush(QPalette::Disabled, QPalette::Text));
            }
            for (int column = 0; column < 3; ++column)
                row->setToolTip(column, entry.reason.isEmpty() ? row->text(column) : entry.reason);
        }
        results_->setCurrentItem(results_->topLevelItem(0));
        results_->scrollToTop();
        describeSelection();
    }

    QList<Entry> entries_;
    QLineEdit *search_;
    QTreeWidget *results_;
    QLabel *status_;
    QPushButton *run_;
    QString chosen_;
};
}

void CommandShortcuts::rememberCommand(const QString &id)
{
    if (id == "commandPalette" || !commands_.contains(id)) return;
    auto recent = settings_.value(recentKey).toStringList();
    if (recent.value(0) == id) return;
    recent.removeAll(id);
    recent.prepend(id);
    // Keep enough history to find ten usable commands after switching views.
    if (recent.size() > commands_.size()) recent.resize(commands_.size());
    settings_.setValue(recentKey, recent);
}

void CommandShortcuts::showPalette()
{
    const auto target = captureTarget();
    if (!target.editor) return;
    const auto view = !target.source ? tr("Writing View") :
                      target.readOnly ? tr("Pretty Text (read-only)") : tr("Pretty Text (editing)");
    QList<Entry> entries;
    QHash<QString, qsizetype> available;
    for (const auto &command : commands()) {
        Entry entry;
        entry.id = command.id;
        entry.name = displayName(command);
        entry.location = command.menuPath.isEmpty() ? command.where : command.menuPath;
        if (command.id == "switchManuscriptView")
            entry.location += target.source ? tr(" → Writing View") : tr(" → Pretty Text");
        entry.shortcut = hint(command.id);
        entry.reason = unavailableReason(command.id, target);
        entry.nameKey = searchText(entry.name);
        entry.pathKey = searchText(command.menuPath + u' ' + entry.name);
        entry.words = u' ' + searchText(entry.name + u' ' + entry.location + u' ' + aliases(command.id));
        if (entry.reason.isEmpty()) available.insert(command.id, entries.size());
        entries.append(std::move(entry));
    }
    int count = 0;
    const auto recent = settings_.value(recentKey).toStringList();
    for (const auto &id : recent) {
        if (!available.contains(id)) continue;
        entries[available.take(id)].recent = count++;
        if (count == recentLimit) break;
    }
    auto *palette = new CommandPalette(&window_, view, std::move(entries));
    connect(palette, &QDialog::finished, this, [this, target, palette](int result) {
        if (result == QDialog::Accepted) invokeAt(palette->chosenCommand(), target);
        else restoreTarget(target);
    });
    palette->open();
}
