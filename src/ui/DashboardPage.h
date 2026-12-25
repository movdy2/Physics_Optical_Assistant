#pragma once
#include "BasePage.h"

#include <QList>
#include <QMap>

#include <functional>

class QBoxLayout;
class QCheckBox;
class QComboBox;
class QFrame;
class QGridLayout;
class QLabel;
class QPushButton;
class QResizeEvent;
class QToolButton;
class QVBoxLayout;

namespace phy104 {

class LineChart;
struct ChartSeries;
struct DataSeries;
struct RunRecord;

class DashboardPage : public BasePage {
    Q_OBJECT
public:
    /// Page indexes the cards open (see MainWindow order).
    DashboardPage(AppContext* context, QWidget* parent = nullptr);

    void setNotesPage(int index) { m_notesPage = index; }
    void setExportPage(int index) { m_exportPage = index; }

    /// Ask before starting a new session (the inline confirmation bar). Called by the window
    /// after it has flushed pending editor work, so saying no loses nothing.
    void askNewSession();

signals:
    /// The "New session" button: the window flushes pending work, then calls askNewSession().
    void newSessionRequested();
    /// The confirmation was accepted: the window ends the session and resets the workspace.
    void newSessionConfirmed();

protected:
    bool eventFilter(QObject* obj, QEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

private:
    void updateFeaturedGrid();
    void updateSessionLayout();
    void refresh();
    void refreshLastSaved();                              // the "Session restored" / time + session file label
    void refreshLog();                                    // rebuild the responsive activity-history rows
    void refreshComparison();                             // rebuild the run-comparison chart panel
    void deleteSelectedRun();
    void clearAllRuns();
    /// Replaces an immediate, irreversible delete with a question the student can say no to. The bar
    /// sits where the buttons are, so nothing is lost and the answer is one click away either way.
    void askToDelete(const QString& question, const QString& actionLabel, std::function<void()> action);
    void hideConfirm();
    int pageForExperiment(const std::string& name) const; // experiment name -> MainWindow page index
    ChartSeries seriesToChart(const DataSeries& s, const QColor& color) const;

    int m_notesPage = 5;
    int m_exportPage = 5;
    int m_selectedRunId = -1;                             // id of the currently highlighted log row

    QToolButton* m_browseExperiments = nullptr;
    QGridLayout* m_featuredGrid = nullptr;
    QBoxLayout* m_sessionLayout = nullptr;
    int m_featuredColumns = 0;
    QLabel* m_savedValue;
    QLabel* m_seriesValue;
    QList<QLabel*> m_results;          // "last result" line of each experiment card
    QList<QFrame*> m_featuredCards;
    QLabel* m_lastSaved;

    // The activity/session panel is shown only while the session holds anything (saved runs,
    // notes, or equations); an empty panel would spend dashboard space before the lab is used.
    QWidget* m_activityColumn = nullptr;
    QVBoxLayout* m_logLayout = nullptr;
    QPushButton* m_clearLog = nullptr;
    QPushButton* m_deleteRun = nullptr;
    QPushButton* m_newSession = nullptr;
    QLabel* m_sessionMeta = nullptr;                 // " 07" next to the activity panel title
    // Inline confirmation bar for the destructive actions in the activity log.
    QFrame* m_confirm = nullptr;
    QLabel* m_confirmText = nullptr;
    QPushButton* m_confirmYes = nullptr;
    QPushButton* m_confirmNo = nullptr;
    std::function<void()> m_pendingAction;

    // run comparison chart (session-tools workspace)
    QComboBox* m_comparisonFilter = nullptr;
    QVBoxLayout* m_runListLayout = nullptr;
    LineChart* m_comparisonChart = nullptr;
    QMap<int, QCheckBox*> m_runCheckboxes;                // currently displayed run id -> checkbox
    QMap<int, bool> m_runSelections;                       // persistent checked state across filters/rebuilds
};

} // namespace phy104
