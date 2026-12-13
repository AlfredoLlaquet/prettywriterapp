#include "mainwindow.h"
#include "commandshortcuts.h"
#include <QAbstractItemView>
#include <QPainter>
#include <QStyledItemDelegate>
#include "commandicons.h"
#include <QToolButton>
#include "manuscripteditor.h"
#include "manuscriptoptions.h"
#include "manuscriptsession.h"
#include "preferences.h"

#include <QAction>
#include <QApplication>
#include <QButtonGroup>
#include <QDialog>
#include <QDialogButtonBox>
#include <QRadioButton>
#include <QVBoxLayout>
#include "prettytext.h"
#include <QCheckBox>
#include <QComboBox>
#include <QFontComboBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QToolBar>

namespace {
// The combo's native, collapsed label reads DisplayRole. Only its popup
// delegate draws the separately aligned preferred shortcut.
class StyleItem final : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        QStyleOptionViewItem row(option);
        initStyleOption(&row, index);
        const auto keys = index.data(Qt::UserRole + 1).toString();
        const auto name = row.text;
        row.text.clear();
        const auto *widget = row.widget;
        const auto *style = widget ? widget->style() : QApplication::style();
        style->drawControl(QStyle::CE_ItemViewItem, &row, painter, widget);
        const auto rect = row.rect.adjusted(6, 0, -6, 0);
        const auto group = row.state & QStyle::State_Enabled ? QPalette::Active : QPalette::Disabled;
        const auto role = row.state & QStyle::State_Selected ? QPalette::HighlightedText : QPalette::Text;
        painter->save();
        painter->setPen(row.palette.color(group, role));
        painter->setFont(row.font);
        painter->drawText(rect, Qt::AlignVCenter | Qt::AlignLeft, name);
        painter->drawText(rect, Qt::AlignVCenter | Qt::AlignRight, keys);
        painter->restore();
    }
};
}

void MainWindow::buildFormattingTools(QToolBar *bar)
{
    auto group = [bar](int rightMargin, QAction **groupAction = nullptr) {
        auto *widget = new QWidget(bar);
        auto *layout = new QHBoxLayout(widget);
        layout->setContentsMargins(groupAction ? 2 : 6, 0, rightMargin, 0);
        layout->setSpacing(6);
        auto *action = bar->addWidget(widget);
        if (groupAction) *groupAction = action;
        return layout;
    };
    auto *fonts = group(6, &writingFontControls_);
    auto *label = new QLabel(tr("Font"));
    fonts->addWidget(label);
    fontFamily_ = new QFontComboBox;
    fontFamily_->setObjectName("writingFont");
    fontFamily_->setAccessibleName(tr("Font"));
    fontFamily_->setMaximumWidth(170);
    label->setBuddy(fontFamily_);
    fonts->addWidget(fontFamily_);
    fontSize_ = new QSpinBox;
    fontSize_->setObjectName("writingFontSize");
    fontSize_->setAccessibleName(tr("Font size"));
    fontSize_->setRange(6, 96);
    fonts->addWidget(fontSize_);
    auto *emphasis = group(6);
    auto addEmphasis = [this, emphasis](const QString &letter, const QString &name,
                                         const QString &objectName, int bit) {
        auto *check = new QCheckBox(letter);
        check->setObjectName(objectName);
        check->setAccessibleName(name);
        check->setToolTip(name);
        auto font = check->font();
        if (bit == PrettyText::Bold) font.setBold(true);
        else font.setItalic(true);
        check->setFont(font);
        emphasis->addWidget(check);
        connect(check, &QCheckBox::clicked, this, [this, bit] {
            editor()->toggleEmphasis(bit);
            syncFormattingTools();
            editor()->setFocus();
        });
        return check;
    };
    boldCheck_ = addEmphasis("B", tr("Bold"), "explicitBold", PrettyText::Bold);
    italicCheck_ = addEmphasis("I", tr("Italics"), "explicitItalic", PrettyText::Italic);
    auto* styles = group(6);
    auto *styleLabel = new QLabel(tr("Style"));
    styles->addWidget(styleLabel);
    lineStyle_ = new QComboBox;
    lineStyle_->setObjectName("lineStyle");
    lineStyle_->setItemDelegate(new StyleItem(lineStyle_));
    lineStyle_->setAccessibleName(tr("Style"));
    styleLabel->setBuddy(lineStyle_);
    styles->addWidget(lineStyle_);
    dividerButton_ = new QToolButton(bar);
    dividerButton_->setObjectName("dividerButton");
    dividerButton_->setText(tr("Divider"));
    dividerButton_->setToolTip(tr("Insert Divider…"));
    dividerButton_->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    dividerButton_->setIcon(CommandIcons::icon(CommandIcons::Symbol::Divider, dividerButton_));
    dividerButton_->setIconSize(bar->iconSize());
    group(0)->addWidget(dividerButton_);
    connect(dividerButton_, &QToolButton::clicked, this, [this] {
        chooseDivider(false);
        syncFormattingTools();
        editor()->setFocus();
    });
    editPrettyText_ = bar->addAction(tr("Edit Pretty Text"));
    editPrettyText_->setObjectName("editPrettyText");
    editPrettyText_->setVisible(false);
    connect(editPrettyText_, &QAction::triggered, this, [this] {
        editor()->setPrettyTextEditing(editor()->isReadOnly());
        syncFormattingTools();
        editor()->setFocus();
    });
    auto changeFont = [this] {
        QFont font = fontFamily_->currentFont();
        font.setPointSize(fontSize_->value());
        prefs_.setWritingFont(font);
    };
    connect(fontFamily_, &QFontComboBox::currentFontChanged, this, changeFont);
    connect(fontSize_, &QSpinBox::valueChanged, this, changeFont);
    connect(lineStyle_, &QComboBox::activated, this, [this](int index) {
        applyLineStyle(lineStyle_->itemData(index).toInt());
    });
}

void MainWindow::syncFormattingTools()
{
    updateMediaActions();
    if (!active_ || styleActions_.isEmpty()) return;
    const auto font = prefs_.manuscriptFont();
    const QSignalBlocker familyGuard(fontFamily_), sizeGuard(fontSize_), styleGuard(lineStyle_);
    if (fontFamily_->currentFont().family() != font.family()) fontFamily_->setCurrentFont(font);
    fontSize_->setValue(font.pointSize());
    const auto &model = editor()->model();
    int line = editor()->textCursor().blockNumber();
    const bool raw = editor()->showManuscriptMarkup();
    const bool generic = model.isGeneric() && !raw && !editor()->isReadOnly();
    const bool mono = editor()->inMonospacedBlock();
    for (auto *action : monospacedActions_) {
        const auto id = action->objectName();
        action->setEnabled(id == "mono.create" ? editor()->canCreateMonospacedBlock()
            : (!raw && mono && (!editor()->isReadOnly() || id == "mono.copy")));
    }
    const bool insideTable = model.isGeneric() && editor()->tableAtCaret();
    updateTableMenu(model.isGeneric(), insideTable);
    writingFontControls_->setVisible(!raw);
    editPrettyText_->setVisible(raw);
    editPrettyText_->setText(!raw || editor()->isReadOnly() ? tr("Edit Pretty Text") : tr("Done Editing"));
    const QSignalBlocker bg(boldCheck_), ig(italicCheck_), rg(dividerButton_);
    const bool emphasize = !raw && !editor()->isReadOnly() && !mono &&
        (editor()->textCursor().hasSelection() || !editor()->onRule());
    const auto state = emphasize ? editor()->emphasisState(PrettyText::Bold | PrettyText::Italic)
                                 : ManuscriptEditor::EmphasisState{};
    boldCheck_->setEnabled(emphasize);
    boldCheck_->setCheckState(state.checkState(PrettyText::Bold));
    italicCheck_->setEnabled(emphasize);
    italicCheck_->setCheckState(state.checkState(PrettyText::Italic));
    if (boldAction_) {
        boldAction_->setEnabled(emphasize);
        boldAction_->setChecked(boldCheck_->checkState() == Qt::Checked);
    }
    if (italicAction_) {
        italicAction_->setEnabled(emphasize);
        italicAction_->setChecked(italicCheck_->checkState() == Qt::Checked);
    }
    const bool canInsertDivider = generic && !mono && !insideTable && editor()->titleSpacingSide(editor()->textCursor().block()) < 0;
    dividerButton_->setEnabled(canInsertDivider);
    if (changeRule_) changeRule_->setEnabled(generic && editor()->onRule());
    if (insertRule_)
        insertRule_->setEnabled(canInsertDivider);
    if (deleteRule_)
        deleteRule_->setEnabled(generic && editor()->onRule());
    if (continueAction_)
        continueAction_->setEnabled(generic);
    recalculateBranch_->setEnabled(generic && !editor()->isReadOnly());
    recalculateDocument_->setEnabled(generic && editor()->smartListsEnabled());
    if (addCharacter_) {
        const bool eligible = !selectedTerm().isEmpty();
        addCharacter_->setEnabled(eligible);
        addRecurring_->setEnabled(eligible);
    }
    if (lineStyle_->count() != 7) {
        lineStyle_->clear();
        for (int style = -1; style <= 5; ++style)
            lineStyle_->addItem(styleActions_[style + 1]->text().section(u'\t', 0, 0), style);
    }
    if (shortcuts_) {
        const auto metrics = lineStyle_->fontMetrics();
        int width = 0;
        for (int i = 0; i < lineStyle_->count(); ++i) {
            const auto *action = styleActions_.at(i);
            const auto preferred = CommandShortcuts::display(action->shortcut());
            if (lineStyle_->itemData(i, Qt::UserRole + 1).toString() != preferred)
                lineStyle_->setItemData(i, preferred, Qt::UserRole + 1);
            const auto all = shortcuts_->hint(action->property("writerCommand").toString());
            if (lineStyle_->itemData(i, Qt::ToolTipRole).toString() != all)
                lineStyle_->setItemData(i, all, Qt::ToolTipRole);
            width = qMax(width, metrics.horizontalAdvance(lineStyle_->itemText(i)) +
                                metrics.horizontalAdvance(preferred) + 32);
        }
        if (lineStyle_->view()->minimumWidth() != width) lineStyle_->view()->setMinimumWidth(width);
    }
    const bool canStyle = generic && !mono && !insideTable && !editor()->onRule();
    for (auto* action : styleActions_)
        action->setEnabled(canStyle);
    lineStyle_->setEnabled(canStyle);
    const int style = PrettyText::heading(model.record(line).text);
    lineStyle_->setCurrentIndex(lineStyle_->findData(style));
}

void MainWindow::applyLineStyle(int style)
{
    active_->options_->setLineStyle(style);
    syncFormattingTools();
    editor()->setFocus();
}

void MainWindow::chooseDivider(bool changeExisting)
{
    auto* target = editor();
    if (!target || target->isReadOnly() || target->showManuscriptMarkup() || !target->model().isGeneric()
        || target->inMonospacedBlock() || target->tableAtCaret() || (changeExisting && !target->onRule())) return;
    const auto valid = validateEditingTarget();
    const auto restoreFocus = qScopeGuard([this, original = QPointer<ManuscriptEditor>(target)] {
        if (original && original.data() == editor()) restoreEditorFocus();
    });
    const auto current = PrettyText::dividerStyle(target->textCursor().block().text());
    const int last = qBound(0, prefs_.settings().value("editor/last-divider-style", 0).toInt(), 2);
    const int selected = changeExisting ? int(*current) : last;
    QDialog dialog(this);
    dialog.setObjectName("dividerStyleDialog");
    dialog.setWindowTitle(changeExisting ? tr("Change Divider Style") : tr("Insert Divider"));
    QVBoxLayout layout(&dialog);
    QButtonGroup choices(&dialog);
    const QStringList names {tr("Fine line"), tr("Thick line"), tr("Double line")};
    for (int i = 0; i < names.size(); ++i) {
        const auto stroke = PrettyText::rule(PrettyText::DividerStyle(i)).left(12);
        auto* option = new QRadioButton(names[i] + QStringLiteral("    ") + stroke, &dialog);
        option->setAccessibleName(names[i]);
        choices.addButton(option, i);
        option->setChecked(i == selected);
        layout.addWidget(option);
    }
    QDialogButtonBox buttons(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    layout.addWidget(&buttons);
    connect(&buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(&buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() != QDialog::Accepted || !valid()) return;
    const auto style = PrettyText::DividerStyle(choices.checkedId());
    if (changeExisting) target->setDividerStyle(style);
    else target->changeRule(true, style);
    prefs_.settings().setValue("editor/last-divider-style", int(style));
    syncFormattingTools();
    target->setFocus();
}
