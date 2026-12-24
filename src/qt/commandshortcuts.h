#pragma once

#include <QHash>
#include <QKeySequence>
#include <QMap>
#include <QPointer>
#include <QTextCursor>
#include <QObject>
#include <QStringList>
#include <functional>

class QAction;
class QEvent;
class QKeyEvent;
class MainWindow;
class ManuscriptSession;
class QMenu;
class QSettings;
class QPoint;
class ManuscriptEditor;
class QWidget;

// The contexts are disjoint points of keyboard focus. A command may work at
// several of them. Two bindings can conflict only where their contexts overlap.
namespace ShortcutContext {
using Mask = quint64;
enum : Mask {
    Prose = 1ull, Cell = 1ull << 1, Source = 1ull << 2, Find = 1ull << 3,
    TermField = 1ull << 4, TermList = 1ull << 5, Navigation = 1ull << 6, Chrome = 1ull << 7,
    BookmarkField = 1ull << 8, BookmarkList = 1ull << 9, BookmarkEdit = 1ull << 10,
    SymbolControls = 1ull << 11, ThesaurusField = 1ull << 12, ThesaurusList = 1ull << 13,
    Spelling = 1ull << 14, DictionaryField = 1ull << 15, DictionaryList = 1ull << 16,
    Comparison = 1ull << 17, Statistics = 1ull << 18, FormatHelp = 1ull << 19,
    About = 1ull << 20, Results = 1ull << 21, Completion = 1ull << 22,
    TermEdit = 1ull << 23, GenericDialog = 1ull << 24, MovementInput = 1ull << 25,
    Layout = 1ull << 26, Today = 1ull << 27, Recent = 1ull << 28,
    Hyperlink = 1ull << 29, Image = 1ull << 30, Settings = 1ull << 31, TableSetup = 1ull << 32,
    FindReplace = 1ull << 33, FindQuery = 1ull << 34, SearchPanel = Find | FindReplace | FindQuery,
    History = 1ull << 35, Titles = 1ull << 36, Genres = 1ull << 37, TitleInfo = 1ull << 38,
    PanelMenu = 1ull << 39, SymbolField = 1ull << 40, SymbolGrid = 1ull << 41,
    MovementStart = 1ull << 42, Movement = MovementStart | MovementInput,
    NavigationLists = History | Titles | Genres, Symbols = SymbolField | SymbolGrid | SymbolControls,
    Writing = Prose | Cell, Manuscript = Writing | Source, Terms = TermField | TermList,
    Main = Manuscript | SearchPanel | Terms | Navigation | NavigationLists | TitleInfo | PanelMenu | Chrome,
    Bookmarks = BookmarkField | BookmarkList, Dictionary = DictionaryField | DictionaryList,
    Thesaurus = ThesaurusField | ThesaurusList,
    Dialogs = Bookmarks | BookmarkEdit | Symbols | Thesaurus | Spelling | Dictionary | Comparison
              | Statistics | FormatHelp | About | Results | Completion | TermEdit | GenericDialog | Layout | Today | Hyperlink | Image | Settings | TableSetup
};
}

class CommandShortcuts : public QObject {
public:
    using Mask = ShortcutContext::Mask;
    using Bindings = QList<QKeySequence>;
    using Assignments = QHash<QString, Bindings>;
    struct Command {
        QString id, name, where;
        Mask contexts = 0;
        Bindings defaults;
        QList<QPointer<QAction>> actions;
        std::function<void(QWidget *)> invoke;
        bool handledByWidget = false;
        bool nativeDefault = false;
        QString menuPath = {};
        bool isCurrentDestination() const;
        bool enabled() const;
    };
    struct Binding { QString id; int slot; };

    explicit CommandShortcuts(MainWindow &window, QSettings &settings);
    ~CommandShortcuts();
    void showEditor();
    void showPalette();
    void showContextMenu(const QPoint &point, bool keyboard);
    // Qt moves a QTextCursor as the document changes. Compare the original
    // endpoints and manuscript revision before letting a menu use the cursor.
    struct Target {
        QPointer<ManuscriptEditor> editor;
        QPointer<QWidget> focus;
        QTextCursor cursor;
        QString path;
        quint64 revision = 0;
        int anchor = 0, position = 0, vertical = 0, horizontal = 0, virtualRows = 0;
        bool source = false, readOnly = false;
        Mask scope = 0;
    };
    Target captureTarget() const;
    void restoreTarget(const Target &target) const;
    QString unavailableReason(const QString &id, const Target &target) const;
    bool invokeAt(const QString &id, const Target &target);
    bool availableAt(const QString &id, const QTextCursor &target) const;
    bool invokeAt(const QString &id, const QTextCursor &target);
    bool filter(QWidget *widget, QEvent *event);
    void cancelPrefix();
    bool pending() const { return !prefix_.isEmpty(); }
    const QMap<QString, Command> &commands() const { return commands_; }
    const Assignments &active() const { return active_; }
    QList<Binding> conflicts(const Assignments &assignments, const Binding &selected,
                             const QKeySequence &sequence) const;
    bool apply(const Assignments &assignments);
    static void reloadForWindows(const QSettings &settings);
    QString hint(const QString &id) const;
    QString adjustText(const QString &text, Mask scope) const;
    void refreshHints(QWidget *root);
    void refreshMenuAction(QAction *action);
    static QString display(const QKeySequence &sequence);
    static QKeyCombination keyStep(const QKeyEvent &event);
    static QKeySequence sequence(const QList<QKeyCombination> &steps);
    static Bindings effective(const Bindings &bindings);
    static bool startsWith(const QKeySequence &value, const QKeySequence &start);
private:
    void rememberCommand(const QString &id);
    bool targetIsCurrent(const Target &target) const;
    void addObjectCommands();
    bool runObjectCommand(const QString &id, const QTextCursor &cursor);
    QString adjustKeys(const QString &text, Mask scope, bool keyLabel) const;
    void collectMenu(QMenu *menu, const QString &section, const QString &parent = {});
    ManuscriptSession *sessionAt(const QTextCursor &target) const;
    void addLocalCommands();
    void add(const QString &id, const QString &name, const QString &where, Mask contexts,
             const QString &defaults, std::function<void(QWidget *)> invoke = {});
    void replay(QWidget *widget, const QKeySequence &command);
    void load();
    void refresh();
    Mask context(QWidget *widget) const;
    bool dispatch(QWidget *widget, QKeyCombination step, bool preview, bool repeated);
    void updatePrefix(const QKeySequence &prefix, QWidget *widget, const QStringList &choices);

    MainWindow &window_;
    QSettings &settings_;
    QMap<QString, Command> commands_;
    Assignments active_;
    QHash<int, QList<const Command *>> firstSteps_;
    QKeySequence prefix_;
    QPointer<QWidget> prefixWidget_;
    const QEvent *replaying_ = nullptr;
    bool refreshing_ = false;
};
