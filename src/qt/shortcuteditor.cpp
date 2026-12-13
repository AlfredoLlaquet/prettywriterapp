#include "commandshortcuts.h"
#include "mainwindow.h"

#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QHeaderView>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QScreen>
#include <QSettings>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <optional>

namespace {
class Recorder final : public QDialog {
public:
    Recorder(QWidget *parent, bool lookup) : QDialog(parent)
    {
        setObjectName("shortcutRecorder");
        setWindowTitle(lookup ? tr("Find by Shortcut") : tr("Record Shortcut"));
        auto *layout = new QVBoxLayout(this);
        auto *instruction = new QLabel(tr("Press the keys for one step. Choose Add Step to record the next one."), this);
        instruction->setWordWrap(true);
        layout->addWidget(instruction);
        preview_ = new QLabel(tr("Press a key or key combination"), this);
        preview_->setObjectName("shortcutPreview");
        preview_->setAccessibleName(tr("Recorded shortcut"));
        preview_->setFrameShape(QFrame::StyledPanel);
        preview_->setMargin(12);
        preview_->setFocusPolicy(Qt::StrongFocus);
        layout->addWidget(preview_);
        auto *buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, this);
        add_ = buttons->addButton(tr("Add Step"), QDialogButtonBox::ActionRole);
        add_->setObjectName("shortcutAddStep");
        use_ = buttons->addButton(lookup ? tr("Find Command") : tr("Use Shortcut"), QDialogButtonBox::AcceptRole);
        use_->setObjectName("useShortcut");
        use_->setEnabled(false);
        add_->setEnabled(false);
        layout->addWidget(buttons);
        connect(add_, &QPushButton::clicked, this, [this] {
            awaiting_ = true;
            add_->setEnabled(false);
            use_->setEnabled(false);
            preview_->setText(tr("%1, …").arg(CommandShortcuts::display(resultKey())));
            preview_->setFocus();
        });
        connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
        connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
        preview_->installEventFilter(this);
        preview_->setFocus();
    }
    QKeySequence resultKey() const { return CommandShortcuts::sequence(steps_); }
protected:
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (watched != preview_) return QDialog::eventFilter(watched, event);
        if (event->type() == QEvent::ShortcutOverride) { event->accept(); return true; }
        if (event->type() == QEvent::KeyRelease && !awaiting_ &&
            CommandShortcuts::keyStep(*static_cast<QKeyEvent *>(event)).key() == steps_.last().key()) {
            use_->setFocus(Qt::TabFocusReason);
            return true;
        }
        if (event->type() != QEvent::KeyPress) return QDialog::eventFilter(watched, event);
        const auto *key = static_cast<QKeyEvent *>(event);
        const auto step = CommandShortcuts::keyStep(*key);
        if (key->isAutoRepeat() || step.key() == Qt::Key_unknown || !step.toCombined()) return true;
        if (awaiting_) { steps_.append(step); awaiting_ = false; }
        else steps_.last() = step;
        preview_->setText(CommandShortcuts::display(resultKey()));
        add_->setEnabled(steps_.size() < 4);
        use_->setEnabled(true);
        return true;
    }
private:
    QLabel *preview_;
    QPushButton *use_, *add_;
    QList<QKeyCombination> steps_;
    bool awaiting_ = true;
};

class Editor final : public QDialog {
    using Binding = CommandShortcuts::Binding;
public:
    Editor(CommandShortcuts &shortcuts, QWidget *owner)
        : QDialog(owner), shortcuts_(shortcuts), staged_(shortcuts.active())
    {
        setAttribute(Qt::WA_DeleteOnClose);
        setObjectName("shortcutHelp");
        setWindowTitle(tr("Keyboard Shortcuts — Pretty Writer™"));
        auto *layout = new QVBoxLayout(this);
        auto *filters = new QHBoxLayout;
        search_ = new QLineEdit(this);
        search_->setObjectName("shortcutSearch");
        search_->setAccessibleName(tr("Search commands"));
        search_->setPlaceholderText(tr("Search commands"));
        filters->addWidget(search_, 1);
        auto *lookup = new QPushButton(tr("Find by Shortcut…"), this);
        lookup->setObjectName("findByShortcut");
        filters->addWidget(lookup);
        auto *clearLookup = new QPushButton(tr("Clear Shortcut Filter"), this);
        clearLookup->setObjectName("clearShortcutFilter");
        clearLookup->setVisible(false);
        filters->addWidget(clearLookup);
        filter_ = new QComboBox(this);
        filter_->setObjectName("shortcutFilter");
        filter_->setAccessibleName(tr("Show commands"));
        filter_->addItems({tr("All commands"), tr("Changed"), tr("Unassigned")});
        filters->addWidget(filter_);
        layout->addLayout(filters);
        tree_ = new QTreeWidget(this);
        tree_->setObjectName("shortcutTable");
        tree_->setHeaderLabels({tr("Command"), tr("Current shortcut"), tr("Default shortcut"), tr("Works in")});
        tree_->setUniformRowHeights(true);
        tree_->setAlternatingRowColors(true);
        tree_->setSelectionMode(QAbstractItemView::SingleSelection);
        tree_->header()->setSectionResizeMode(QHeaderView::Interactive);
        tree_->setColumnWidth(0, 265);
        tree_->setColumnWidth(1, 150);
        tree_->setColumnWidth(2, 150);
        layout->addWidget(tree_);
        auto *edit = new QHBoxLayout;
        auto make = [&](const char *id, const QString &name, auto fn) {
            auto *button = new QPushButton(name, this);
            button->setObjectName(id);
            connect(button, &QPushButton::clicked, this, fn);
            edit->addWidget(button);
            return button;
        };
        replace_ = make("replaceShortcut", tr("Replace…"), [this] { record(false); });
        alternate_ = make("addAlternate", tr("Add Alternate…"), [this] { record(true); });
        clear_ = make("clearShortcut", tr("Clear"), [this] { change(selected(), {}); });
        restore_ = make("restoreShortcut", tr("Restore Default"), [this] {
            const auto binding = selected();
            change(binding, shortcuts_.commands().value(binding.id).defaults.value(binding.slot));
        });
        edit->addStretch();
        make("restoreAllShortcuts", tr("Restore All Defaults…"), [this] { resetAll(); });
        layout->addLayout(edit);
        note_ = new QLabel(this);
        note_->setObjectName("shortcutStatus");
        note_->setWordWrap(true);
        layout->addWidget(note_);
        auto *buttons = new QDialogButtonBox(QDialogButtonBox::Apply | QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
        apply_ = buttons->button(QDialogButtonBox::Apply);
        apply_->setObjectName("applyShortcuts");
        connect(apply_, &QPushButton::clicked, this, [this] { save(); });
        connect(buttons, &QDialogButtonBox::accepted, this, [this] { if (save()) accept(); });
        connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
        layout->addWidget(buttons);
        const auto leaveLookup = [this, clearLookup] {
            if (matchKey_) note_->clear();
            matchKey_.reset();
            clearLookup->setVisible(false);
            filterRows();
        };
        connect(clearLookup, &QPushButton::clicked, this, leaveLookup);
        connect(search_, &QLineEdit::textChanged, this, leaveLookup);
        connect(search_, &QLineEdit::returnPressed, this, [this] {
            for (int i = 0; i < tree_->topLevelItemCount(); ++i)
                if (!tree_->topLevelItem(i)->isHidden()) {
                    tree_->setCurrentItem(tree_->topLevelItem(i)); tree_->setFocus(); return;
                }
        });
        connect(filter_, &QComboBox::currentIndexChanged, this, [this] { filterRows(); });
        connect(lookup, &QPushButton::clicked, this, [this, clearLookup] {
            Recorder capture(this, true);
            if (capture.exec() != Accepted) return;
            search_->clear();
            matchKey_ = capture.resultKey();
            clearLookup->setVisible(true);
            filter_->setCurrentIndex(0);
            filterRows();
        });
        connect(tree_, &QTreeWidget::currentItemChanged, this, [this] { updateButtons(); });
        connect(tree_, &QTreeWidget::itemDoubleClicked, this, [this](QTreeWidgetItem *, int column) {
            if (column == 1) record(false);
        });
        rebuild({});
        const auto space = owner->screen()->availableGeometry().size();
        resize(QSize(900, 560).boundedTo(space * 0.90));
        search_->setFocus();
    }
private:
    Binding selected() const
    {
        const auto *row = tree_->currentItem();
        return row ? Binding{row->data(0, Qt::UserRole).toString(), row->data(1, Qt::UserRole).toInt()} : Binding{};
    }
    void rebuild(const Binding &select)
    {
        tree_->clear();
        QList<const CommandShortcuts::Command *> ordered;
        for (const auto &command : shortcuts_.commands()) ordered.append(&command);
        std::sort(ordered.begin(), ordered.end(), [](const auto *a, const auto *b) {
            return a->name.localeAwareCompare(b->name) < 0;
        });
        for (const auto *command : ordered) {
            const auto keys = staged_.value(command->id);
            const int count = qMax(1, int(qMax(command->defaults.size(), keys.size())));
            int preferred = 0;
            while (preferred + 1 < keys.size() && keys.value(preferred).isEmpty()) ++preferred;
            if (keys.value(preferred).isEmpty()) preferred = 0;
            auto *primary = new QTreeWidgetItem(tree_);
            for (int i = 0; i < count; ++i) {
                auto *row = i == preferred ? primary : new QTreeWidgetItem(primary);
                row->setText(0, i == preferred ? command->name : i == 0 ? tr("First binding") : tr("Alternate %1").arg(i));
                row->setText(1, CommandShortcuts::display(keys.value(i)));
                row->setText(2, CommandShortcuts::display(command->defaults.value(i)));
                row->setText(3, command->where);
                if (!command->menuPath.isEmpty())
                    row->setToolTip(0, command->menuPath + QStringLiteral(" → ") + command->name);
                row->setData(0, Qt::UserRole, command->id);
                row->setData(1, Qt::UserRole, i);
                if (select.id == command->id && select.slot == i) tree_->setCurrentItem(row);
            }
            if (count > 1) primary->setExpanded(true);
            QStringList all;
            for (const auto &key : CommandShortcuts::effective(keys)) all << CommandShortcuts::display(key);
            primary->setToolTip(1, all.join(" / "));
        }
        filterRows();
        if (tree_->currentItem()) tree_->scrollToItem(tree_->currentItem());
    }
    void filterRows()
    {
        int count = 0;
        const auto query = search_->text().trimmed();
        for (int i = 0; i < tree_->topLevelItemCount(); ++i) {
            auto *row = tree_->topLevelItem(i);
            const auto id = row->data(0, Qt::UserRole).toString();
            const auto &command = shortcuts_.commands()[id];
            const auto keys = staged_.value(id);
            const bool show = (filter_->currentIndex() != 1 || keys != command.defaults) &&
                (filter_->currentIndex() != 2 || CommandShortcuts::effective(keys).isEmpty()) &&
                (!matchKey_ || keys.contains(*matchKey_)) &&
                (query.isEmpty() || (command.name + " " + command.menuPath + " " + command.where + " " + row->toolTip(1)).contains(query, Qt::CaseInsensitive));
            row->setHidden(!show);
            if (show) ++count;
            if (matchKey_ && show) row->setExpanded(true);
        }
        if (matchKey_) note_->setText(tr("%1 has %2 matching command(s).").arg(CommandShortcuts::display(*matchKey_)).arg(count));
        updateButtons();
    }
    void updateButtons()
    {
        const auto row = selected();
        const auto keys = staged_.value(row.id);
        const bool available = !row.id.isEmpty() && tree_->currentItem() && !tree_->currentItem()->isHidden()
                            && (!tree_->currentItem()->parent() || !tree_->currentItem()->parent()->isHidden());
        replace_->setEnabled(available);
        alternate_->setEnabled(available);
        clear_->setEnabled(available && !keys.value(row.slot).isEmpty());
        restore_->setEnabled(available && keys.value(row.slot) != shortcuts_.commands().value(row.id).defaults.value(row.slot));
        apply_->setEnabled(staged_ != shortcuts_.active());
    }
    void record(bool alternate)
    {
        auto slot = selected();
        if (slot.id.isEmpty()) return;
        if (alternate) slot.slot = qMax(1, int(staged_.value(slot.id).size()));
        for (;;) {
            Recorder capture(this, false);
            if (capture.exec() != Accepted) return;
            if (change(slot, capture.resultKey())) return;
        }
    }
    bool change(const Binding &binding, const QKeySequence &sequence)
    {
        if (binding.id.isEmpty()) return false;
        const auto collisions = shortcuts_.conflicts(staged_, binding, sequence);
        if (!collisions.isEmpty()) {
            QStringList descriptions;
            for (const auto &other : collisions) {
                const auto &item = shortcuts_.commands()[other.id];
                descriptions.append(tr("%1 — %2 (%3)").arg(item.name,
                    CommandShortcuts::display(staged_.value(other.id).value(other.slot)), item.where));
            }
            QMessageBox box(QMessageBox::Question, tr("Shortcut Conflict"),
                tr("Assigning %1 removes these bindings:\n\n%2").arg(CommandShortcuts::display(sequence), descriptions.join('\n')),
                QMessageBox::NoButton, this);
            box.setObjectName("shortcutConflict");
            auto *replace = box.addButton(tr("Reassign"), QMessageBox::AcceptRole);
            auto *choose = box.addButton(tr("Choose Another"), QMessageBox::RejectRole);
            box.setDefaultButton(choose);
            box.exec();
            if (box.clickedButton() != replace) return false;
            for (const auto &other : collisions) staged_[other.id][other.slot] = {};
        }
        auto &keys = staged_[binding.id];
        while (keys.size() <= binding.slot) keys.append(QKeySequence{});
        keys[binding.slot] = sequence;
        for (auto it = staged_.begin(); it != staged_.end(); ++it) {
            const auto defaults = shortcuts_.commands().value(it.key()).defaults.size();
            while (it->size() > defaults && it->last().isEmpty()) it->removeLast();
        }
        const auto &command = shortcuts_.commands()[binding.id];
        if (sequence.count() == 1 && !(sequence[0].keyboardModifiers() & ~Qt::ShiftModifier) &&
            sequence[0].key() >= Qt::Key_Space && sequence[0].key() < Qt::Key_Escape && (command.contexts & ShortcutContext::Writing))
            note_->setText(tr("Pressing %1 in %2 will run %3.").arg(CommandShortcuts::display(sequence), command.where, command.name));
        else note_->setText(tr("Pending changes take effect when you choose Apply."));
        rebuild(binding);
        return true;
    }
    void resetAll()
    {
        int changed = 0;
        for (const auto &command : shortcuts_.commands())
            if (staged_.value(command.id) != command.defaults) ++changed;
        if (!changed) { note_->setText(tr("All commands already use their defaults.")); return; }
        QMessageBox confirm(QMessageBox::Question, tr("Restore All Defaults"),
            tr("Restore the factory shortcuts for %1 command(s)?").arg(changed), QMessageBox::NoButton, this);
        confirm.setObjectName("restoreAllConfirmation");
        auto *restore = confirm.addButton(tr("Restore All Defaults"), QMessageBox::AcceptRole);
        confirm.addButton(QMessageBox::Cancel);
        confirm.exec();
        if (confirm.clickedButton() != restore) return;
        const auto selection = selected();
        for (const auto &command : shortcuts_.commands()) staged_[command.id] = command.defaults;
        note_->setText(tr("Defaults are ready. Choose Apply to use them."));
        rebuild(selection);
    }
    bool save()
    {
        if (staged_ == shortcuts_.active()) return true;
        if (!shortcuts_.apply(staged_)) { note_->setText(tr("Could not save keyboard shortcuts to settings.ini.")); return false; }
        note_->setText(tr("Keyboard shortcuts saved and applied to all open windows."));
        updateButtons();
        return true;
    }
    CommandShortcuts &shortcuts_;
    CommandShortcuts::Assignments staged_;
    QLineEdit *search_;
    QComboBox *filter_;
    QTreeWidget *tree_;
    QPushButton *replace_, *alternate_, *clear_, *restore_, *apply_;
    QLabel *note_;
    std::optional<QKeySequence> matchKey_;
};
}

void CommandShortcuts::showEditor()
{
    auto *modal = QApplication::activeModalWidget();
    const auto belongsTo = [](const QWidget *widget, const QWidget *owner) {
        while (widget && widget != owner) widget = widget->parentWidget();
        return widget != nullptr;
    };
    QWidget *owner = belongsTo(modal, &window_) ? modal : &window_;
    for (auto *widget : QApplication::topLevelWidgets()) {
        auto *dialog = qobject_cast<QDialog *>(widget);
        if (!dialog || dialog->objectName() != "shortcutHelp" || dialog->property("settingsFile") != settings_.fileName()) continue;
        if (modal == owner && !belongsTo(dialog, owner) && !belongsTo(owner, dialog))
            dialog->setParent(owner, dialog->windowFlags());
        dialog->show(); dialog->raise(); dialog->activateWindow();
        return;
    }
    auto *dialog = new Editor(*this, owner);
    connect(this, &QObject::destroyed, dialog, &QDialog::close);
    dialog->setProperty("settingsFile", settings_.fileName());
    dialog->show();
    dialog->raise();
    dialog->activateWindow();
}
