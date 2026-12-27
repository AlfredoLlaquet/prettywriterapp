#ifndef PRETTYWRITER_MAINWINDOW_H
#define PRETTYWRITER_MAINWINDOW_H

#include <QHash>
#include <QJsonObject>
#include <QSet>
#include <QScopeGuard>
#include <QPointer>
#include <QWidget>
#include <functional>

class CommandShortcuts;
class QAction;
class QActionGroup;
class ManuscriptEditor;
class ManuscriptSession;
class Preferences;
class QDialog;
class QGridLayout;
class QLabel;
class QMenu;
class QMenuBar;
class QFontComboBox;
class QSpinBox;
class QComboBox;
class QCheckBox;
class QToolBar;
class QTextCursor;
class QMessageBox;
class QSplitter;
class QTabWidget;
class QToolButton;
class QVBoxLayout;
class WindowLayouts;

class MainWindow final : public QWidget {
    friend class ManuscriptSession;
    friend class CommandShortcuts;
    friend class WriterApplication;
public:
    explicit MainWindow(Preferences &preferences, QWidget *parent = nullptr);
    ~MainWindow() override;
    // Replace the active document only when its store permits it (reload/test
    // entry point). Normal file opens always use openDocumentInTab().
    bool loadDocument(const QString &path, bool recovery = false);
    bool openDocumentInTab(const QString& path, bool recovery = false, int interpretation = 0, const QString& encoding = {});
    bool offerTextImport(const QString& path, bool& handled);
    void newTab();
    void closeCurrentTab();
    void reopenClosedTab();
    void moveTabToNewWindow();
    int tabCount() const;
    QString path() const;
    void activateManuscript(bool goToEnd);
    void applyPreferences();
    void showNotice(const QString &message);
    void showKeyboardShortcuts();
    ManuscriptEditor *editor() const;
    CommandShortcuts &commandRegistry() const { return *shortcuts_; }
    std::function<MainWindow *()> makeWindow;
    std::function<void(bool closing)> workspaceChanged;
    std::function<void()> quitApplication;
    std::function<void()> quitCanceled;
    QJsonObject workspaceState() const;
    QStringList restoreWorkspace(const QJsonObject &state);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void showEvent(QShowEvent *event) override;
    void changeEvent(QEvent *event) override;
    void closeEvent(QCloseEvent *event) override;
private:
    void buildToolbar(QVBoxLayout *layout);
    void buildMenu();
    void buildMediaMenus(QMenu* edit, QMenu* insert);
    void updateMediaActions();
    enum class LinkAction { Create, Edit, Shortcut, Remove };
    void editHyperlink(LinkAction action, const QTextCursor &cursor);
    void showManuscriptView(bool source);
    void toggleManuscriptView();
    std::function<bool()> validateEditingTarget();
    bool mediaAvailableAt(const QString &id, ManuscriptEditor *editor, const QTextCursor &cursor) const;
    QString currentLocation_, footerLocation_, cloudExport_, downloading_;
    QToolButton *cancelDownload_ = nullptr, *cloudDetails_ = nullptr;
    std::function<void()> stopDownload_;
    void openFromDrive();
    void copyAddress(bool title, const QTextCursor &cursor);
    void editMediaImage(bool existing, const QTextCursor &cursor);
    QAction *hyperlinkAction_ = nullptr, *editExistingHyperlink_ = nullptr, *imageEdit_ = nullptr, *imageInsert_ = nullptr;
    QAction *titleAddress_ = nullptr, *paragraphAddress_ = nullptr;
    enum class TableCommand;
    void buildTableMenu();
    void updateTableMenu(bool generic, bool insideTable);
    void runTableCommand(TableCommand command, const QTextCursor &cursor);
    void buildFormattingTools(QToolBar *bar);
    void syncFormattingTools();
    QList<QAction*> monospacedActions_;
    void applyLineStyle(int style);
    void chooseDivider(bool changeExisting);
    void cleanWhitespace(bool expandTabs);
    void importDocument();
    void importCrumbWriter(const QString &path);
    void exportDocument();
    void showFormatReference();
    QString selectedTerm() const;
    void addSelectedTerm(bool recurring);
    void showPreferences();
    void showHelp(bool licenses = false);
    void updateModeControls();
    void focusNavigation(bool titlesOrGenres);
    void showTermList(bool recurring);
    void focusSynonyms(bool recurring);
    void showPanel(QWidget *panel, bool show, int &preferredWidth);
    void showSidebar(bool show);
    void fitFooter();
    void openCrumbsWebsite();
    void showAbout();
    MainWindow *newWindow();
    void addSession(ManuscriptSession *session);
    void removeSession(ManuscriptSession *session);
    void currentTabChanged();
    void stepTab(int direction);
    void sessionChanged(ManuscriptSession *session);
    void updateFooter();
    QScopeGuard<std::function<void()>> showActivity(const QString &message);
    void restoreEditorFocus(QWidget *finishedDialog = nullptr);
    void requestClose(const QList<ManuscriptSession *> &sessions, bool wholeWindow);
    void showCloseDialog();
    void refreshCloseDialog();
    bool discardStillConfirmed();
    void continueClose();
    void closeReady(ManuscriptSession *session);
    void cancelClose();
    void rememberClosed(ManuscriptSession *session);
    bool canWritePath(const ManuscriptSession *writer, const QString &path) const;
    static ManuscriptSession *findOpen(const QString &path);
    void selectSession(ManuscriptSession *session, bool focus = true);
    ManuscriptSession *sessionForDialog(QWidget *dialog) const;

    struct ClosedTab { QString path; int anchor, position, scroll; QJsonObject cloud; };
    Preferences &prefs_;
    CommandShortcuts *shortcuts_ = nullptr;
    QTabWidget *tabs_ = nullptr;
    QList<ManuscriptSession *> sessions_;
    ManuscriptSession *active_ = nullptr;
    QList<ClosedTab> closedTabs_;
    WindowLayouts *layouts_ = nullptr;
    QSplitter *split_ = nullptr;
    QWidget *leftPane_, *rightPane_;
    QVBoxLayout *searchLayout_, *leftLayout_, *rightLayout_;
    QLabel *status_ = nullptr;
    QString activityMessage_;
    QToolButton *website_ = nullptr;
    QGridLayout *footer_ = nullptr;
    QLabel *mode_ = nullptr;
    QLabel *notice_ = nullptr;
    QWidget *noticeBar_ = nullptr;
    QMenuBar *menuBar_ = nullptr;
    QMenu *fileMenu_ = nullptr;
    QMenu *tableMenu_ = nullptr;
    QActionGroup *tableCommands_ = nullptr;
    QAction *insertTableAction_ = nullptr;
    QFontComboBox *fontFamily_ = nullptr;
    QAction *writingFontControls_ = nullptr;
    QAction *editPrettyText_ = nullptr, *writingViewAction_ = nullptr, *changeRule_ = nullptr;
    QSpinBox *fontSize_ = nullptr;
    QCheckBox *boldCheck_ = nullptr, *italicCheck_ = nullptr;
    QToolButton *dividerButton_ = nullptr;
    QAction *boldAction_ = nullptr, *italicAction_ = nullptr, *insertRule_ = nullptr, *deleteRule_ = nullptr;
    QAction *addCharacter_ = nullptr, *addRecurring_ = nullptr;
    QAction *shuffleAction_ = nullptr, *continueAction_ = nullptr;
    QAction *recalculateBranch_ = nullptr, *recalculateDocument_ = nullptr;
    QComboBox *lineStyle_ = nullptr;
    QList<QAction *> styleActions_;
    QAction *charactersAction_ = nullptr;
    QAction *appendTool_ = nullptr, *appendAction_ = nullptr, *copyAction_ = nullptr;
    QAction *deleteAction_ = nullptr, *goToNumberAction_ = nullptr, *indexAction_ = nullptr, *sortAction_ = nullptr;
    QAction *reopenAction_ = nullptr, *markupAction_ = nullptr;
    QList<QAction *> crumbOnlyActions_;
    QPointer<QMessageBox> closeDialog_;
    QPointer<QDialog> about_;
    QList<ManuscriptSession *> closeTargets_, closeQueue_;
    quint64 closeAttempt_ = 0;
    QHash<ManuscriptSession *, quint64> discardRevisions_;
    ManuscriptSession *closingSession_ = nullptr;
    QSet<ManuscriptSession *> omittedDrafts_;
    bool closingWindow_ = false, discarding_ = false, allowClose_ = false;
    int sidebarWidth_ = 230, synonymWidth_ = 190;
};

#endif
