#pragma once

#include "navigation.h"
#include "formatcompanion.h"

#include <QObject>
#include <QPointer>
#include <QTimer>

class Bookmarks;
class DocumentStore;
class MainWindow;
class ManuscriptOptions;
class Preferences;
class QFileDialog;
class SearchPanel;
class SpellCheck;
class StatisticsDialog;
class SymbolPicker;
class SynonymPanel;
class SynonymWriting;
class WordTools;

// One live editor and one set of writing tools per open manuscript. Moving a
// tab changes its window, never its document, undo stack, workers or sidecars.
class ManuscriptSession final : public QObject {
    friend class MainWindow;
    friend class CommandShortcuts;
public:
    ManuscriptSession(MainWindow *host, Preferences &preferences, int untitledNumber);
    ~ManuscriptSession() override;
    QString path() const;
    QString label() const;
    bool load(const QString& path, bool recovery, int interpretation = 0, const QString& encoding = {});
    bool setupCrumbImport(const QString &sourcePath, const QString &convertedText,
                          const QVector<FormatCompanion::Sidecar> &companions, QString *error);

private:
    bool commandPending() const;
    void cancelCommand();
    void connectWritingTools();
    void companionChanged();
    void applyPreferences(const QPalette &palette);
    void changed();
    void setStatusMessage(const QString &message);
    void showNotice(const QString &message);
    void showNavigationStatus(const QString &message);
    void jump(int position, bool alignTop = false);
    void goBack(bool forward);
    void appendCrumb();
    void numberingWarning(bool backward);
    bool followAddress(const QString& address);
    bool followAt(int position, bool backward, bool mouse = false);
    void openSymbols();
    void showStatistics();
    void chooseFile(bool saving);
    void save(bool asNew);
    void configureSaving(const QString &name);
    bool companionsPending() const;
    bool needsConfirmation() const;
    bool removeDraftCompanions(QString *error);
    enum class CompanionAction { Open, SaveAs, Flush };
    bool updateCompanions(CompanionAction action, const QString &manuscript = {});

    MainWindow *host_;
    Preferences &prefs_;
    int untitledNumber_;
    ManuscriptEditor *editor_;
    QWidget *parkedPanels_;
    SearchPanel *search_;
    SynonymPanel *synonyms_;
    NavigationPanel *side_;
    DocumentStore *store_;
    Bookmarks *bookmarks_ = nullptr;
    SpellCheck *spelling_ = nullptr;
    SynonymWriting *synonymWriting_ = nullptr;
    WordTools *words_ = nullptr;
    ManuscriptOptions *options_ = nullptr;
    QPointer<QFileDialog> chooser_;
    QPointer<SymbolPicker> symbols_;
    QPointer<StatisticsDialog> statistics_;
    JumpHistory trail_;
    QTimer savedFeedback_;
    QString statusMessage_, noticeMessage_, saveProblem_, synonymHint_, pendingSavePath_;
    QString companionDraft_, cloudProvider_;
    QString suggestedImportPath_;
    bool pendingLegacy_ = false;
    bool loading_ = false;
    bool syncingCompanions_ = false;
    bool searchOpen_ = false;
    QVector<int> legacyLines_;
    QVector<FormatCompanion::Position> legacyPositions_;
    int openingCaret_ = -1;
};
