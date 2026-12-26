#pragma once

#include <QByteArray>
#include <QList>
#include <QMainWindow>
#include <QRect>
#include <QStringList>
#include <vector>

class QAbstractButton;
class QButtonGroup;
class QCloseEvent;
class QEvent;
class QGraphicsOpacityEffect;
class QLabel;
class QListWidget;
class QPropertyAnimation;
class QPushButton;
class QShowEvent;
class QStackedWidget;
class QTimer;
class QVariantAnimation;
class QToolButton;
class QVBoxLayout;

namespace phy104 {

class AppContext;
class ExperimentBase;
class IPreferences;
class SoundManager;
class StartupAnimationOverlay;
class ThemeTransitionOverlay;

/// Figma shell: single-page navigation sidebar | active page | status bar.
class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    /// The sentence shown when a preference write is lost. It is a catalog key: the Arabic build
    /// looks it up in data/content.sqlite3 like every other label, so the string lives in one place.
    static constexpr const char* kStateNotSavedText =
        "Your settings and experiment values could not be saved. Check that the data folder is writable and that the disk is not full.";
    explicit MainWindow(AppContext* context, QWidget* parent = nullptr);
    ~MainWindow() override;

    /// Adds a page to the stack and the single v2.3 navigation list. Returns the stack index.
    int addPage(const QString& title, const QString& icon, QWidget* page);
    /// A second sidebar entry that opens an existing page.
    void addNavAlias(const QString& title, const QString& icon, int pageIndex);
    /// Keep a page in the stack for internal navigation while omitting its sidebar shortcut.
    void hideNavEntry(const QString& title);

    int pageCount() const;
    int currentPage() const;
    QWidget* page(int index) const;
    int indexOf(QWidget* page) const;
    QList<QPushButton*> navButtons() const;
    QPushButton* diagnosticsButton() const { return m_diagnosticsButton; }
    QToolButton* settingsButton() const { return m_settingsButton; }
    SoundManager* soundManager() const { return m_soundManager; }
    bool sidebarCollapsed() const { return m_sidebarCollapsed; }
    QListWidget* activityLog() const { return m_activityLog; }
    QString statusLeftText() const;
    /// Drop the status bar's transient message now instead of when its timer fires. The screenshot
    /// helper calls it so a capture depends on the page and not on how long the run has taken.
    void clearTransientMessage();
    /// Writes a privacy-conscious support report without user notes, inputs, or filesystem paths.
    bool writeDiagnosticReport(const QString& path) const;
    /// Settings ▸ "Back up user data…": flushes what is still on screen (Equation Lab text waiting
    /// for its pause, Study Hub note edits, the field values of every experiment page) and writes a
    /// validated snapshot of the user database to destinationPath, which is never overwritten.
    bool backupUserData(const QString& destinationPath);
    /// Write everything still on screen to the session now (notes editor text waiting out its
    /// debounce, Study Hub edits, Equation Lab text waiting for its pause). Used before the
    /// dashboard asks about starting a new session, so cancelling loses nothing to save timing.
    void flushPendingWork();
    /// The dashboard's confirmed "New session": ends the current session (see AppContext::startNewSession),
    /// returns every experiment page to its defaults and saves those defaults, so the next start opens
    /// the same empty session. The caller has already flushed pending work and confirmed the discard.
    void startNewSession();

    /// "Ctrl+S", "Ctrl+P", "Ctrl+Return", "Ctrl+1".."Ctrl+9", "Ctrl+Tab": what the window listens to.
    QStringList shortcutKeys() const { return m_shortcutKeys; }
    /// Opens the reference dialog that lists every keyboard shortcut with what it does. The list is
    /// generated from the real registrations in installShortcuts(), so it cannot drift from them.
    void showKeyboardShortcuts();

public slots:
    /// Navigate in response to a user action, playing the page cue if the destination changes.
    void navigateToPage(int index);
    /// Set the visible page without interaction feedback (startup restore, tests, and other programmatic changes).
    void setCurrentPage(int index);
    /// Restore the last-used page index from the preferences. Call once, after all pages
    /// have been added to the stack (from App.cpp).
    void restoreLastPage();
    /// Ctrl+Enter: the main action of the page that is showing ("Calculate & Simulate", "Solve", ...).
    void triggerPrimaryAction();
    /// Ctrl+P: open the PDF report mode on the unified Export page.
    void openReportPage();
    /// Maximized-or-not, restored after the window is shown normally. The composition root decides
    /// whether to open maximized, so it calls this between showNormal() and showMaximized().
    /// Returns false when nothing has been saved yet, which is a first run.
    bool restoreSavedWindowState();
    /// Fade the window in on start-up (the composition root calls this once shown).
    void animateStartup();

private slots:
    /// Elides the three status segments to their current widths. Queued after refreshes and
    /// resizes so it measures the settled layout, never a transient early width.
    void applyStatusElision();

private:
    void addNavButton(const QString& title, const QString& icon, int pageIndex);
    void setSidebarCollapsed(bool collapsed, bool persist);
    void installShortcuts();
    void refreshIcons();
    bool animationsEnabled() const;
    void startThemeTransition();
    void showEvent(QShowEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;
    void closeEvent(QCloseEvent* event) override;
    void refreshStatus();
    void installNavTabNavigator(QPushButton* button);
    void refreshSoundStatus();
    void toggleSoundEffectsMute();
    void queueButtonClickSound(QAbstractButton* button);
    void saveDiagnosticReport();
    /// The window geometry stored when the window last closed. A file that predates the key, or one
    /// written for another display, leaves the window as the platform opened it.
    void applySavedGeometry(IPreferences& settings);
    /// The state the window had before F11, so leaving full screen restores it exactly.
    QByteArray m_windowedState;
    void chooseBackupDestination();
    /// Writes every experiment page's state. Returns false if any page failed to commit; the
    /// caller decides whether that is worth telling the user.
    bool saveExperimentState(IPreferences& settings) const;
    /// Tells the user that the preferences could not be written. A modal box rather than the status
    /// line: it is also called while the window is closing, when the status line goes away.
    void reportStateNotSaved();
    /// The same message on the status line, for the live failures where the window stays open.
    void reportStateNotSavedInStatus();
    void showMessage(const QString& text, bool userText = false);
    /// Full-window fade-through-background transition for page switches and theme changes:
    /// a cover over the whole screen dissolves to reveal the new screen. The cover is a
    /// sibling overlay, so no layout-managed page is animated and no content widget carries
    /// the effect (whose offscreen rendering would defer paint-driven retranslation).
    void animateScreenTransition();
    void finishScreenTransition();
    void resizeEvent(QResizeEvent* event) override;   // keeps the transition cover full-window
    void addActivity(const QString& action, const QString& detail = QString(), bool detailIsUserText = false);
    void refreshActivityLog();
    QString pageName(int index) const;

    AppContext* m_ctx;
    QStackedWidget* m_stack;
    QGraphicsOpacityEffect* m_pageOpacityEffect = nullptr;
    QPropertyAnimation* m_pageTransitionAnimation = nullptr;
    StartupAnimationOverlay* m_startupOverlay = nullptr;
    ThemeTransitionOverlay* m_themeOverlay = nullptr;
    QVariantAnimation* m_startupAnimation = nullptr;
    QVariantAnimation* m_themeTransitionAnimation = nullptr;
    QWidget* m_transitionOverlay = nullptr;
    QGraphicsOpacityEffect* m_transitionEffect = nullptr;
    QPropertyAnimation* m_transitionFade = nullptr;
    QString m_lastThemeId;
    bool m_startupAnimationStarted = false;
    bool m_navWrapHandoff = false;   // Tab just left the sidebar at its last button; the wrap must land on the first
    QWidget* m_lastFocusedWidget = nullptr;   // previous FocusIn target (wrap-around detection)
    QVBoxLayout* m_pages;
    QLabel* m_savedRunCountLabel;
    QButtonGroup* m_navGroup;
    struct NavEntry { QPushButton* button; QString icon; int page; };
    std::vector<NavEntry> m_nav;
    QLabel *m_statusLeft = nullptr, *m_statusMid = nullptr, *m_statusRight = nullptr;
    QString m_statusLeftFull, m_statusMidFull, m_statusRightFull;
    QLabel* m_soundMuteStatus = nullptr;
    SoundManager* m_soundManager = nullptr;
    QString m_transient;
    bool m_transientIsUserText = false;
    QTimer* m_messageTimer = nullptr;
    struct ActivityEntry { QString action; QString detail; QString time; bool detailIsUserText = false; };
    QListWidget* m_activityLog;
    std::vector<ActivityEntry> m_activityEntries;
    int m_lastRunCount = 0;
    QPushButton* m_diagnosticsButton;
    QToolButton* m_settingsButton = nullptr;
    QToolButton* m_sidebarToggle = nullptr;
    bool m_sidebarCollapsed = false;
    int m_expandedMinimumWidth = 0;
    QStringList m_shortcutKeys;
    /// What each shortcut does, in the order installShortcuts() registered it. Shown beside the key
    /// in the reference dialog and translated when the dialog opens, never stored translated.
    QStringList m_shortcutActions;
};

} // namespace phy104
