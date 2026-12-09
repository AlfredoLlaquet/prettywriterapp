#include "commandshortcuts.h"
#include "mainwindow.h"
#include "manuscripteditor.h"

#include <QAbstractButton>
#include <QAbstractItemView>
#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QCheckBox>
#include <QScopedValueRollback>
#include <QLabel>
#include <QListWidget>
#include <QMenu>
#include <QRegularExpression>
#include <QToolBar>
#include <QToolButton>

using namespace ShortcutContext;

QString CommandShortcuts::adjustText(const QString &source, Mask scope) const
{
    return adjustKeys(source, scope, false);
}

QString CommandShortcuts::adjustKeys(const QString &source, Mask scope, bool keyLabel) const
{
    // Match complete key names/steps (so F1 never replaces part of F10).
    // Operate on the original text once: swapping two bindings must work.
    static const QRegularExpression notation(
        R"((?<![\w+])(?:(?:Ctrl|Alt|Shift|Meta|Cmd|Command)\+)*(?:F(?:[12]\d|3[0-5]|[1-9])|Enter|Return|Esc(?:ape)?|Backspace|Delete|Insert|Space|Tab|Home|End|PgUp|PgDown|Page Up|Page Down|Up|Down|Left|Right|[A-Z\d.,])(?:, (?:then )?(?:(?:Ctrl|Alt|Shift|Meta)\+)*(?:F\d+|Delete|Enter|Esc|[A-Z\d]))?(?![\w+]))");
    QString result;
    qsizetype start = 0;
    QString lastCommand;
    const auto movementHint = scope == Movement ? source.lastIndexOf(u"   ·   ") : -1;
    auto matches = notation.globalMatch(source);
    while (matches.hasNext()) {
        const auto token = matches.next();
        const auto before = QStringView(source).left(token.capturedStart());
        const auto after = QStringView(source).mid(token.capturedEnd());
        const bool inBold = before.lastIndexOf(u"<b>") > before.lastIndexOf(u"</b>") && after.contains(u"</b>");
        const bool inParentheses = before.lastIndexOf(u'(') > before.lastIndexOf(u')') && after.contains(u')');
        // Only key groups are notation. The text of a search, filename, hint,
        // or a writer's movement command may also contain words such as Enter.
        if (scope == Movement) {
            if (movementHint < 0 || token.capturedStart() < movementHint ||
                (token.captured() != "Enter" && token.captured() != "Esc" && token.captured() != "Backspace")) continue;
        } else if (!keyLabel) {
            if ((!inBold && !inParentheses) || token.capturedLength() == 1) continue;
            if (!before.endsWith(u'(') && !before.endsWith(u"<b>") &&
                !before.endsWith(u" or ") && !before.endsWith(u" / ")) continue;
            if (!after.startsWith(u')') && !after.startsWith(u"</b>") && !after.startsWith(u" or ") &&
                !after.startsWith(u" / ") && !after.startsWith(u" in the manuscript")) continue;
        }
        auto spelling = token.captured().replace(", then ", ", ");
        spelling.replace("Enter", "Return").replace("Escape", "Esc").replace("Page Up", "PgUp").replace("Page Down", "PgDown");
        const auto key = QKeySequence::fromString(spelling, QKeySequence::PortableText);
        if (key.isEmpty()) continue;
        const bool manuscriptExample = QStringView(source).mid(token.capturedEnd()).startsWith(u" in the manuscript") ||
                                       QStringView(source).left(token.capturedStart()).endsWith(u"in the manuscript (");
        const Mask tokenScope = manuscriptExample ? Mask(Manuscript) : scope;
        const Command *candidate = nullptr;
        bool ambiguous = false;
        for (const auto &command : commands_) {
            if (!(command.contexts & tokenScope) || !command.defaults.contains(key)) continue;
            if (candidate && candidate->id != command.id &&
                hint(candidate->id) != hint(command.id)) { ambiguous = true; break; }
            candidate = &command;
        }
        if (!candidate || ambiguous || active_.value(candidate->id) == candidate->defaults) continue;
        const auto between = QStringView(source).mid(start, token.capturedStart() - start);
        if (lastCommand != candidate->id || (between != u" or " && between != u" / ")) {
            result += between;
            const auto assigned = hint(candidate->id);
            result += inBold ? assigned.toHtmlEscaped() : assigned;
        }
        lastCommand = candidate->id;
        start = token.capturedEnd();
    }
    if (!start) return source;
    result += QStringView(source).mid(start);
    result.replace(" ()", "").replace(" ( )", "");
    return result;
}

void CommandShortcuts::refreshHints(QWidget *root)
{
    if (!root || refreshing_) return;
    QScopedValueRollback<bool> guard(refreshing_, true);
    auto widgets = root->findChildren<QWidget *>();
    widgets.prepend(root);
    for (auto *w : widgets) {
        const auto scope = context(w);
        if (!scope) continue;
        auto id = w->property("writerCommand").toString();
        if (id.isEmpty() && commands_.contains(w->objectName())) id = w->objectName();
        if (w == window_.boldCheck_) id = "bold";
        if (w == window_.italicCheck_) id = "italics";
        if (w == window_.dividerButton_ && window_.insertRule_) id = window_.insertRule_->property("writerCommand").toString();
        if (w->objectName() == "addTab") id = "new-tab";
        if (const auto *tool = qobject_cast<QToolButton *>(w); tool && tool->defaultAction()) {
            auto *action = tool->defaultAction();
            const auto text = action->text();
            if (action->property("writerHintCommand").isValid()) id = action->property("writerHintCommand").toString();
            if (text == "Open") id = "open";
            if (text == "Save") id = "save";
            if (text == "Find") id = "find-forward";
            if (tool->defaultAction() == window_.appendTool_) id = "new-crumb";
        }
        QString original = w->toolTip();
        if (original == w->property("renderedShortcutHint").toString() && w->property("originalShortcutHint").isValid())
            original = w->property("originalShortcutHint").toString();
        auto tip = original;
        if (!id.isEmpty() && commands_.contains(id)) {
            const auto &command = commands_[id];
            if (tip.isEmpty()) tip = command.name;
            // Keep the command's explanatory wording, but derive every key
            // from the active binding list, including any alternates.
            if (id == "bold" || id == "italics" || w == window_.dividerButton_) tip = command.name;
            else if (id == "symbolInsert") tip = QObject::tr("Insert symbol and close");
            else if (id == "editPrettyText") tip = window_.editPrettyText_->text().section(u'\t', 0, 0);
            else if (id == "new-crumb") tip = window_.editor() && window_.editor()->model().isGeneric()
                                            ? QObject::tr("Append a paragraph") : QObject::tr("Append a crumb");
            else tip.remove(QRegularExpression(R"(\s*\((?:Ctrl|Alt|Shift|Cmd|F\d|Enter|Esc|Delete|Insert|Tab)[^()]*\)\.?)"));
            const auto assigned = hint(id);
            if (!assigned.isEmpty()) tip += " (" + assigned + ')';
        } else if (!tip.isEmpty()) tip = adjustText(tip, scope);
        if (!original.isEmpty() || !tip.isEmpty()) {
            w->setProperty("originalShortcutHint", original);
            w->setProperty("renderedShortcutHint", tip);
            if (w->toolTip() != tip) w->setToolTip(tip);
            if (!id.isEmpty())
                if (auto *tool = qobject_cast<QToolButton *>(w); tool && tool->defaultAction() && tool->defaultAction()->toolTip() != tip)
                    tool->defaultAction()->setToolTip(tip);
        }
        if (auto *label = qobject_cast<QLabel *>(w); label &&
            (label->objectName() == "bookmarkNotice" || label->objectName() == "bookmarkEditNotice" ||
             label->objectName() == "symbolCount")) {
            auto source = label->text();
            if (source == label->property("renderedInstruction").toString())
                source = label->property("originalInstruction").toString();
            if (source.contains('+') || source.contains("Enter") || source.contains("F5") || source.contains("Esc")) {
                label->setProperty("originalInstruction", source);
                const auto adjusted = adjustText(source, scope);
                label->setProperty("renderedInstruction", adjusted);
                if (label->text() != adjusted) label->setText(adjusted);
            }
        }
        if (auto *button = qobject_cast<QAbstractButton *>(w)) {
            auto label = button->property("originalShortcutLabel").toString();
            if (label.isEmpty()) label = button->text();
            if (label.contains('(')) {
                button->setProperty("originalShortcutLabel", label);
                const auto adjusted = adjustText(label, scope);
                if (button->text() != adjusted) button->setText(adjusted);
            }
        }
        if (auto *menu = qobject_cast<QMenu *>(w)) {
            for (auto *action : menu->actions()) {
                if (action->property("writerCommand").isValid()) continue;
                auto label = action->property("originalShortcutLabel").toString();
                if (label.isEmpty()) label = action->text();
                auto caption = label.section(u'\t', 0, 0).remove('&');
                const auto tagged = action->property("writerHintCommand").toString();
                const auto equalName = [&](const Command &command) {
                    if (!tagged.isEmpty()) return command.id == tagged;
                    return (command.contexts & scope) && (command.name.compare(caption, Qt::CaseInsensitive) == 0 ||
                           (caption == "Open Link" && command.id == "follow-link-reference-or-mention"));
                };
                auto matching = std::find_if(commands_.cbegin(), commands_.cend(), equalName);
                if (matching != commands_.cend()) {
                    action->setProperty("originalShortcutLabel", label);
                    const auto bindings = effective(active_.value(matching->id));
                    const auto name = label.section(u'\t', 0, 0);
                    const auto adjusted = name + (bindings.isEmpty() ? QString() : u'\t' + display(bindings.first()));
                    if (action->text() != adjusted) action->setText(adjusted);
                    action->setToolTip(bindings.isEmpty() ? caption : caption + " (" + hint(matching->id) + ')');
                    continue;
                }
                if (!label.contains(u'\t')) continue;
                action->setProperty("originalShortcutLabel", label);
                const auto newKeys = adjustKeys(label.section(u'\t', 1), scope, true);
                const auto adjusted = label.section(u'\t', 0, 0) + (newKeys.isEmpty() ? QString() : u'\t' + newKeys.section(" / ", 0, 0));
                if (action->text() != adjusted) action->setText(adjusted);
            }
        }
    }
    if (root == &window_)
        if (auto *help = window_.findChild<QWidget *>("helpBrowser"))
            if (auto *topics = help->findChild<QListWidget *>(); topics && topics->currentItem())
                topics->currentItemChanged(topics->currentItem(), nullptr);
}
