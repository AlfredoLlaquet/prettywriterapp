#include "cloudstorage.h"
#include "backupcomparison.h"
#include "mainwindow.h"
#include "commandshortcuts.h"
#include "manuscriptsession.h"
#include "documentstore.h"
#include "editorcolors.h"
#include "manuscripteditor.h"
#include "preferences.h"
#include "searchpanel.h"
#include "synonympanel.h"
#include "windowlayout.h"

#include <QApplication>
#include <QDesktopServices>
#include <QGridLayout>
#include <QFileInfo>
#include <QKeyEvent>
#include <QLabel>
#include <QMenu>
#include <QMessageBox>
#include <QPainter>
#include <QScreen>
#include <QSplitter>
#include <QTabBar>
#include <QTabWidget>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>
#include <QUrl>

namespace {
class CrumbsWebsiteButton final : public QToolButton {
public:
    explicit CrumbsWebsiteButton(QWidget *parent) : QToolButton(parent)
    {
        setAttribute(Qt::WA_Hover);
        setToolButtonStyle(Qt::ToolButtonTextOnly);
        setFocusPolicy(Qt::StrongFocus);
        setCursor(Qt::PointingHandCursor);
    }

    QSize sizeHint() const override
    {
        return fontMetrics().size(Qt::TextSingleLine, text()) + QSize(12, 8);
    }

    QSize minimumSizeHint() const override { return sizeHint(); }

protected:
    void paintEvent(QPaintEvent *) override
    {
        // The footer belongs to the window. Native toolbar styles can substitute
        // another background or text color on hover, focus or a desktop change.
        const auto colors = parentWidget()->palette();
        const auto background = colors.window().color();
        const auto ink = colors.windowText().color();
        QPainter painter(this);
        painter.fillRect(rect(), background);
        painter.setPen(ink);
        auto lettering = font();
        lettering.setUnderline(underMouse());
        painter.setFont(lettering);
        painter.drawText(rect(), Qt::AlignCenter | Qt::TextSingleLine, text());
        if (hasFocus()) painter.drawRect(rect().adjusted(1, 1, -2, -2));
    }

    void keyPressEvent(QKeyEvent *event) override
    {
        if ((event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) &&
            !(event->modifiers() & ~Qt::KeypadModifier)) {
            if (!event->isAutoRepeat()) click();
            return;
        }
        QToolButton::keyPressEvent(event);
    }
};

QVBoxLayout *paneLayout(QWidget *widget)
{
    auto *layout = new QVBoxLayout(widget);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    return layout;
}
}

MainWindow::MainWindow(Preferences &preferences, QWidget *parent)
    : QWidget(parent), prefs_(preferences)
{
    prefs_.applyControlTheme();
    setAttribute(Qt::WA_DeleteOnClose);
    setObjectName("manuscriptWindow");
    setMinimumSize(1, 1);
    auto *layout = new QVBoxLayout(this);
    layout->setSizeConstraint(QLayout::SetNoConstraint);
    layout->setSpacing(0);
    layout->setContentsMargins(0, 0, 0, 0);
    buildToolbar(layout);

    noticeBar_ = new QWidget(this);
    auto *noticeLayout = new QHBoxLayout(noticeBar_);
    noticeLayout->setContentsMargins(8, 3, 6, 3);
    notice_ = new QLabel(noticeBar_);
    notice_->setObjectName("notice");
    notice_->setTextFormat(Qt::PlainText);
    notice_->setWordWrap(true);
    notice_->setTextInteractionFlags(Qt::TextSelectableByMouse);
    noticeLayout->addWidget(notice_, 1);
    auto *dismiss = new QToolButton(noticeBar_);
    dismiss->setText("×");
    dismiss->setAccessibleName("Dismiss message");
    dismiss->setFocusPolicy(Qt::StrongFocus);
    connect(dismiss, &QToolButton::clicked, this, [this] { showNotice({}); });
    noticeLayout->addWidget(dismiss);
    layout->addWidget(noticeBar_);
    noticeBar_->hide();

    searchLayout_ = new QVBoxLayout;
    searchLayout_->setContentsMargins(0, 0, 0, 0);
    layout->addLayout(searchLayout_);
    split_ = new QSplitter(Qt::Horizontal, this);
    split_->setObjectName("manuscriptSplitter");
    leftPane_ = new QWidget(split_);
    leftPane_->setObjectName("synonymPanel");
    leftPane_->setAccessibleName(tr("Synonym lists"));
    leftLayout_ = paneLayout(leftPane_);
    tabs_ = new QTabWidget(split_);
    // Preserve the manuscript pane's saved layout identity across upgrades.
    tabs_->setObjectName("manuscript");
    tabs_->setAccessibleName(tr("Manuscript"));
    tabs_->setDocumentMode(true);
    tabs_->setMovable(true);
    connect(tabs_->tabBar(), &QTabBar::tabMoved, this, [this] { if (workspaceChanged) workspaceChanged(false); });
    tabs_->setTabsClosable(true);
    tabs_->tabBar()->setObjectName("manuscriptTabs");
    tabs_->tabBar()->setAccessibleName(tr("Open manuscripts"));
    tabs_->tabBar()->setExpanding(false);
    tabs_->setElideMode(Qt::ElideMiddle);
    auto *addTab = new QToolButton(tabs_);
    addTab->setObjectName("addTab");
    addTab->setText("+");
    addTab->setAccessibleName(tr("New blank tab"));
    addTab->setToolTip(tr("New blank tab (Ctrl+T)"));
    tabs_->setCornerWidget(addTab);
    connect(addTab, &QToolButton::clicked, this, &MainWindow::newTab);
    connect(tabs_->tabBar(), &QTabBar::tabBarDoubleClicked, this, [this](int index) {
        if (index < 0) newTab();
    });
    connect(tabs_->tabBar(), &QTabBar::tabBarClicked, this, [this](int index) {
        if (auto *page = tabs_->widget(index)) page->setFocus(Qt::MouseFocusReason);
    });
    rightPane_ = new QWidget(split_);
    rightPane_->setObjectName("sidebar");
    rightPane_->setAccessibleName(tr("Navigation"));
    rightLayout_ = paneLayout(rightPane_);
    split_->setChildrenCollapsible(false);
    for (int i = 0; i < split_->count(); ++i) split_->setStretchFactor(i, 1);
    layout->addWidget(split_, 1);
    status_ = new QLabel(this);
    status_->setTextFormat(Qt::PlainText);
    status_->setObjectName("documentStatus");
    status_->setMargin(5);
    status_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    footer_ = new QGridLayout;
    footer_->setContentsMargins(0, 0, 0, 0);
    footer_->setHorizontalSpacing(0);
    footer_->setColumnStretch(0, 1);
    footer_->setColumnStretch(2, 1);
    footer_->addWidget(status_, 0, 0);
    website_ = new CrumbsWebsiteButton(this);
    website_->setObjectName("crumbsWebsite");
    website_->setText(QStringLiteral("Read Alfredo Llaquet-Alsina’s Crumbs at TheCrumbs.org"));
    website_->setToolTip(QStringLiteral("Open TheCrumbs.org in your browser"));
    connect(website_, &QToolButton::clicked, this, &MainWindow::openCrumbsWebsite);
    footer_->addWidget(website_, 0, 1, Qt::AlignCenter);
    mode_ = new QLabel(this);
    mode_->setTextFormat(Qt::PlainText);
    mode_->setObjectName("documentMode");
    mode_->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    mode_->setMargin(5);
    footer_->addWidget(mode_, 0, 2);
    cancelDownload_ = new QToolButton(this);
    cancelDownload_->setObjectName("cancelCloudDownload");
    cancelDownload_->setText(tr("Cancel download"));
    cancelDownload_->setAutoRaise(true);
    cancelDownload_->setMaximumHeight(status_->sizeHint().height());
    footer_->addWidget(cancelDownload_, 0, 3);
    cancelDownload_->hide();
    connect(cancelDownload_, &QToolButton::clicked, this, [this] {
        if (stopDownload_) stopDownload_();
        cancelDownload_->setEnabled(false);
        downloading_ = tr("Canceling download…");
        updateFooter();
    });
    cloudDetails_ = new QToolButton(this);
    cloudDetails_->setObjectName("cloudDetails");
    cloudDetails_->setText(tr("Cloud details…"));
    cloudDetails_->setAutoRaise(true);
    cloudDetails_->setMaximumHeight(status_->sizeHint().height());
    footer_->addWidget(cloudDetails_, 0, 4);
    cloudDetails_->hide();
    connect(cloudDetails_, &QToolButton::clicked, this, [this] {
        if (!active_) return;
        auto tab = QPointer<ManuscriptSession>(active_);
        Cloud::showDetails(prefs_, this, path(), [tab](const QString &copy) {
            if (!tab) return;
            BackupComparison comparison(tab->editor_, tab->store_, copy);
            comparison.refresh();
            comparison.exec();
        });
    });
    layout->addLayout(footer_);

    buildMenu();
    shortcuts_ = new CommandShortcuts(*this, prefs_.settings());
    connect(tabs_, &QTabWidget::currentChanged, this, [this] { currentTabChanged(); });
    connect(tabs_, &QTabWidget::tabCloseRequested, this, [this](int index) {
        for (auto *session : sessions_) {
            if (session->editor_ == tabs_->widget(index)) { requestClose({session}, false); return; }
        }
    });
    newTab();
    const QSize available = screen()->availableGeometry().size();
    resize(QSize(1060, 720).boundedTo(available * 0.80));
    const int left = qMin(synonymWidth_, width() / 5);
    const int right = qMin(sidebarWidth_, width() / 4);
    split_->setSizes({left, qMax(1, width() - left - right), right});
    qApp->installEventFilter(this);
    layouts_ = new WindowLayouts(this, prefs_.settings());
    Cloud::observe(prefs_, this, [this] { updateFooter(); });
}

MainWindow::~MainWindow()
{
    if (stopDownload_) stopDownload_();
    qApp->removeEventFilter(this);
    delete layouts_;
    layouts_ = nullptr;
    tabs_->disconnect(this);
    active_ = nullptr;
    qDeleteAll(sessions_);
    delete shortcuts_;
    shortcuts_ = nullptr;
}

ManuscriptEditor *MainWindow::editor() const { return active_ ? active_->editor_ : nullptr; }
QString MainWindow::path() const { return active_ ? active_->path() : QString(); }
int MainWindow::tabCount() const { return tabs_->count(); }

bool MainWindow::loadDocument(const QString &path, bool recovery)
{
    if (!recovery) {
        if (auto *other = findOpen(path); other && other != active_) {
            other->host_->selectSession(other);
            other->host_->activateManuscript(false);
            return true;
        }
    }
    if (active_->companionsPending()) {
        showNotice(tr("Save this manuscript’s pending companion files before reloading it."));
        return false;
    }
    return active_->load(path, recovery);
}

void MainWindow::restoreEditorFocus(QWidget *finishedDialog)
{
    if (!active_ || !isVisible()) return;
    auto *foreground = QApplication::activeWindow();
    if (foreground && foreground != this && foreground != finishedDialog && foreground->isVisible()) return;
    activateWindow();
    editor()->setFocus();
    // Closing a popup and a nested dialog can deliver a final focus-out
    // after they return. Repair an empty focus only in the same active
    // manuscript, leaving another window, dialog, panel or tab alone.
    QTimer::singleShot(0, this, [this, target = QPointer<ManuscriptEditor>(editor())] {
        if (!target || !active_ || target != editor() || !isActiveWindow()
            || focusWidget() != target || QApplication::focusWidget()
            || QApplication::activeModalWidget() || QApplication::activePopupWidget()) return;
        target->setFocus(Qt::OtherFocusReason);
    });
}

void MainWindow::activateManuscript(bool goToEnd)
{
    if (isMinimized()) setWindowState(windowState() & ~Qt::WindowMinimized);
    show();
    raise();
    activateWindow();
    if (goToEnd || (active_->openingCaret_ == editor()->textCursor().position() && !editor()->textCursor().hasSelection()))
        editor()->openAtEnd();
    active_->openingCaret_ = -1;
    editor()->setFocus();
    prefs_.remember(path());
}

void MainWindow::applyPreferences()
{
    const QPalette palette = prefs_.applyControlTheme();
    for (auto *session : sessions_) session->applyPreferences(palette);
    if (active_) { updateModeControls(); updateFooter(); }
}

void MainWindow::changeEvent(QEvent *e)
{
    QWidget::changeEvent(e);
    if (!active_) return;
    if (e->type() == QEvent::ActivationChange) {
        editor()->setPaperActive(isActiveWindow());
        if (isActiveWindow() && !active_->loading_) prefs_.remember(path());
    }
}

void MainWindow::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    allowClose_ = false;
    if (!active_ || active_->openingCaret_ < 0) return;
    // A tab page can receive its first Show before its QTabWidget gets the
    // final content rectangle. Clamp the EOF viewport after the window maps.
    QTimer::singleShot(0, this, [this, opened = QPointer<ManuscriptSession>(active_)] {
        if (!opened || opened != active_ || opened->openingCaret_ < 0) return;
        if (editor()->textCursor().position() == opened->openingCaret_ && !editor()->textCursor().hasSelection())
            editor()->openAtEnd();
        opened->openingCaret_ = -1;
    });
}

void MainWindow::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    if (mode_) fitFooter();
}

void MainWindow::fitFooter()
{
    if (!footerLocation_.isEmpty()) {
        const auto room = qMax(0, width() - mode_->sizeHint().width() - 28
                                 - (cloudDetails_->isHidden() ? 0 : cloudDetails_->sizeHint().width())
                                 - (cancelDownload_->isHidden() ? 0 : cancelDownload_->sizeHint().width()));
        const auto label = status_->fontMetrics().elidedText(footerLocation_, Qt::ElideMiddle, room);
        status_->setText(label);
        status_->setFocusPolicy(label == footerLocation_ ? Qt::NoFocus : Qt::TabFocus);
    }
    // Equal side columns center the full link on the window. At smaller widths
    // give the status and mode the space they need, including movement prompts.
    const int side = qMax(status_->fontMetrics().horizontalAdvance(status_->text()) + 12,
                          mode_->sizeHint().width());
    const bool fits = website_->sizeHint().width() + 2 * side + 12 <= width()
                      && downloading_.isEmpty() && active_ && !editor()->viSelectionActive() && !active_->commandPending();
    if (fits == !website_->isHidden()) return;
    website_->setVisible(fits);
    footer_->setColumnStretch(2, fits ? 1 : 0);
}

void MainWindow::openFromDrive()
{
    if (stopDownload_) {
        cancelDownload_->setFocus();
        return;
    }
    const auto path = Cloud::chooseManuscript(prefs_, this, [](const QString &file) { return findOpen(file) != nullptr; });
    if (path.isEmpty()) return;
    // An explicit offline selection is the only result that already exists.
    if (QFileInfo::exists(path)) { openDocumentInTab(path); return; }
    downloading_ = tr("Downloading %1…").arg(QFileInfo(path).fileName());
    cancelDownload_->setEnabled(true);
    cancelDownload_->show();
    updateFooter();
    stopDownload_ = Cloud::downloadManuscript(prefs_, path, [this, guard = QPointer<MainWindow>(this), path, settings = &prefs_]
                                              (bool ok, const QString &error) {
        if (!guard) { Cloud::release(*settings, path); return; }
        stopDownload_ = {};
        downloading_.clear();
        cancelDownload_->hide();
        updateFooter();
        if (!ok) {
            if (!error.isEmpty()) showNotice(error);
            return;
        }
        const auto old = Cloud::workingPath(prefs_, QFileInfo(path).fileName());
        const auto other = findOpen(old);
        if (!openDocumentInTab(path)) { Cloud::release(prefs_, path); return; }
        Cloud::rememberCopy(prefs_, path);
        if (other) {
            other->showNotice(tr("This is the earlier tab. The current drive copy opened separately. "
                                 "Use Cloud details to compare them or Save As to keep both."));
            showNotice(tr("Opened the current copy from the drive. The earlier tab remains open."));
        }
    });
}

void MainWindow::openCrumbsWebsite()
{
    if (!QDesktopServices::openUrl(QUrl(QStringLiteral("https://www.thecrumbs.org/"))))
        showNotice(QStringLiteral("Could not open TheCrumbs.org in your browser."));
}

void MainWindow::showNotice(const QString &message)
{
    if (active_) active_->showNotice(message);
}

void MainWindow::sessionChanged(ManuscriptSession *session)
{
    const int index = tabs_->indexOf(session->editor_);
    if (index < 0) return;
    const bool pending = session->store_->isDirty() || session->companionsPending();
    if (closeDialog_ && closeTargets_.contains(session)) refreshCloseDialog();
    const QString label = (pending ? QStringLiteral("• ") : QString()) + session->label();
    // Ampersands in filenames are literal, including in tab labels.
    QString tabLabel = label;
    tabs_->setTabText(index, tabLabel.replace(u'&', QStringLiteral("&&")));
    tabs_->setTabToolTip(index, session->path().isEmpty() ? session->label() : session->path());
    if (active_ == session) {
        setWindowTitle(label + QStringLiteral(" — Pretty Writer™"));
        updateFooter();
    }
}

QScopeGuard<std::function<void()>> MainWindow::showActivity(const QString &message)
{
    const QString previous = activityMessage_;
    activityMessage_ = message;
    if (!isVisible()) show();
    updateFooter();
    // Paint before synchronous I/O or layout without dispatching more user input.
    status_->repaint();
    return qScopeGuard(std::function<void()>([this, previous] {
        activityMessage_ = previous;
        updateFooter();
    }));
}

void MainWindow::updateFooter()
{
    auto *s = active_;
    if (!s) return;
    const bool hint = activityMessage_.isEmpty() && !s->synonymHint_.isEmpty() && s->statusMessage_ == s->synonymHint_;
    status_->setPalette(hint ? EditorColors::statusHintPalette(status_->parentWidget()->palette()) : QPalette());
    const bool cloud = !s->cloudProvider_.isEmpty();
    const bool saveNotice = (!cloud && s->savedFeedback_.isActive() && s->store_->status() == "Saved")
        || s->store_->status().contains("failed") || s->store_->status().contains("paused");
    const bool ordinary = !saveNotice && activityMessage_.isEmpty() && !hint && !s->commandPending() &&
        !s->editor_->viSelectionActive() && s->statusMessage_ == s->store_->status();
    cloudDetails_->setVisible(cloud);
    const auto problem = Cloud::problem(s->path());
    auto transfer = problem.isEmpty() ? Cloud::message(s->path()) : tr("Check Cloud details");
    if (!cloudExport_.isEmpty()) {
        const auto status = Cloud::message(cloudExport_);
        if (status.isEmpty()) cloudExport_.clear();
        else transfer = transfer.isEmpty() ? status : status + " · " + transfer;
    }
    if (!downloading_.isEmpty()) transfer = downloading_;
    const bool showTransfer = !transfer.isEmpty() && activityMessage_.isEmpty() && !hint &&
                              !s->commandPending() && !s->editor_->viSelectionActive() &&
                              s->statusMessage_ == s->store_->status() && s->saveProblem_.isEmpty();
    footerLocation_ = showTransfer ? transfer.simplified() : ordinary ? currentLocation_ : QString();
    auto message = activityMessage_.isEmpty() ? s->statusMessage_ : activityMessage_;
    if (cloud && message == "Saved") message = transfer.isEmpty() ? currentLocation_ : transfer;
    status_->setAccessibleName(footerLocation_.isEmpty() ? message : footerLocation_);
    if (footerLocation_.isEmpty()) {
        status_->setText(message);
        status_->setFocusPolicy(Qt::NoFocus);
    }
    const QString backup = s->store_->backupPath();
    status_->setToolTip(!footerLocation_.isEmpty() ? footerLocation_ : backup.isEmpty() ? s->path() : s->path() + tr("\nStartup backup: ") + backup);
    QStringList notices;
    if (!problem.isEmpty()) notices << problem;
    if (!s->saveProblem_.isEmpty()) notices << s->saveProblem_;
    if (!s->noticeMessage_.isEmpty()) notices << s->noticeMessage_;
    notice_->setText(notices.join(u'\n'));
    noticeBar_->setVisible(!notices.isEmpty());
    fitFooter();
}
