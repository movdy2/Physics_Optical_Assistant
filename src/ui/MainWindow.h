#pragma once

#include <QList>
#include <QMainWindow>
#include <QStringList>
#include <vector>

class QButtonGroup;
class QCloseEvent;
class QLabel;
class QListWidget;
class QPushButton;
class QStackedWidget;
class QTimer;
class QToolButton;
class QVBoxLayout;

namespace phy104 {

class AppContext;
class ExperimentBase;

/// Figma shell: single-page navigation sidebar | active page | status bar.
class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(AppContext* context, QWidget* parent = nullptr);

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
    QPushButton* themeButton() const { return m_themeButton; }
    QPushButton* languageButton() const { return m_languageButton; }
    QPushButton* diagnosticsButton() const { return m_diagnosticsButton; }
    QToolButton* settingsButton() const { return m_settingsButton; }
    QListWidget* activityLog() const { return m_activityLog; }
    QString statusLeftText() const;
    /// Writes a privacy-conscious support report without user notes, inputs, or filesystem paths.
    bool writeDiagnosticReport(const QString& path) const;

    /// "Ctrl+S", "Ctrl+P", "Ctrl+Return", "Ctrl+1".."Ctrl+9", "Ctrl+Tab": what the window listens to.
    QStringList shortcutKeys() const { return m_shortcutKeys; }

public slots:
    void setCurrentPage(int index);
    /// Restore the last-used page index from SQLite preferences. Call once, after all pages
    /// have been added to the stack (from App.cpp).
    void restoreLastPage();
    /// Ctrl+Enter: the main action of the page that is showing ("Calculate & Simulate", "Solve", ...).
    void triggerPrimaryAction();
    /// Ctrl+P: open the PDF report mode on the unified Export page.
    void openReportPage();

signals:
    void themeToggled(bool dark);

private:
    void addNavButton(const QString& title, const QString& icon, int pageIndex);
    void installShortcuts();
    void refreshIcons();
    void closeEvent(QCloseEvent* event) override;
    void refreshLanguageButton();
    void refreshStatus();
    void saveDiagnosticReport();
    void showMessage(const QString& text);
    void addActivity(const QString& action, const QString& detail = QString());
    void refreshActivityLog();
    QString pageName(int index) const;

    AppContext* m_ctx;
    QStackedWidget* m_stack;
    QVBoxLayout* m_pages;
    QLabel* m_savedRunCountLabel;
    QButtonGroup* m_navGroup;
    struct NavEntry { QPushButton* button; QString icon; int page; };
    std::vector<NavEntry> m_nav;
    QLabel *m_statusLeft = nullptr, *m_statusMid = nullptr, *m_statusRight = nullptr;
    QString m_transient;
    QTimer* m_messageTimer = nullptr;
    struct ActivityEntry { QString action; QString detail; QString time; };
    QListWidget* m_activityLog;
    std::vector<ActivityEntry> m_activityEntries;
    int m_lastRunCount = 0;
    QPushButton *m_themeButton, *m_languageButton, *m_diagnosticsButton;
    QToolButton* m_settingsButton = nullptr;
    QStringList m_shortcutKeys;
};

} // namespace phy104
