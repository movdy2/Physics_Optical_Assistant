#pragma once
#include <QString>
#include <QWidget>

class QHBoxLayout;
class QPushButton;
class QResizeEvent;
class QShowEvent;
class QToolButton;
class QTabWidget;
class QVBoxLayout;
class QWidget;

namespace phy104 {

class AppContext;

/// Shared page shell with an optional title/Save/Export header; embedded workspaces can omit it.
class BasePage : public QWidget {
    Q_OBJECT
public:
    BasePage(const QString& title, const QString& subtitle, AppContext* context, QWidget* parent = nullptr,
             bool showHeader = true);

    /// What the status bar shows while this page is open.
    struct StatusInfo {
        QString left = "Ready";
        QString mid = "Double precision";
        QString right = "Angles measured from normal";
        bool error = false;                   // red text (paused)
    };
    const StatusInfo& statusInfo() const { return m_status; }
    bool isPaused() const { return m_paused; }
    /// Kept for page compatibility; the shared Save + Export header is already applied by the base constructor.
    void useSaveExportHeader();
    /// The download icon of the header: one button, three formats (PDF report, Excel .xls, CSV).
    QToolButton* exportButton() const { return m_exportButton; }

signals:
    void openPageRequested(int index);        // used by the dashboard
    void stateChanged();                      // status bar text or paused state changed
    /// The header export menu: 0 = PDF report, 1 = Excel (.xls), 2 = CSV (.csv).
    void exportFormatRequested(int format);

protected:
    /// Controls (fixed width) | centre (stretch) | right column (fixed width), below the header.
    struct Columns { QVBoxLayout* left; QVBoxLayout* center; QVBoxLayout* right; };
    /// Optionally switch experiment columns to Controls / Diagram / Results tabs on compact screens.
    Columns addThreeColumns(int leftWidth = 280, int rightWidth = 274, bool responsive = false,
                            bool controlsOnRight = false);
    QVBoxLayout* content() const { return m_content; }
    /// Reduce shell whitespace for dense experiment workspaces while retaining the shared header.
    void setCompactLayout();

    void setStatusInfo(const StatusInfo& info, bool paused);
    void resizeEvent(QResizeEvent* event) override;
    void showEvent(QShowEvent* event) override;

    AppContext* m_ctx;

private:
    void updateResponsiveColumns();
    void setResponsiveColumns(bool compact);

    QVBoxLayout* m_content;
    QVBoxLayout* m_root = nullptr;
    QHBoxLayout* m_columnsLayout = nullptr;
    QVBoxLayout* m_firstColumnLayout = nullptr;
    QVBoxLayout* m_centerColumnLayout = nullptr;
    QVBoxLayout* m_lastColumnLayout = nullptr;
    QWidget* m_columnsHost = nullptr;
    QWidget* m_firstColumn = nullptr;
    QWidget* m_lastColumn = nullptr;
    QWidget *m_controlsColumn = nullptr, *m_diagramColumn = nullptr, *m_resultsColumn = nullptr;
    QWidget* m_centerColumn = nullptr;
    QTabWidget* m_responsiveTabs = nullptr;
    int m_firstColumnWidth = 0, m_lastColumnWidth = 0;
    bool m_responsiveEnabled = false, m_responsiveActive = false;
    QPushButton* m_saveButton = nullptr;
    QToolButton* m_exportButton = nullptr;
    StatusInfo m_status;
    bool m_paused = false;
};

} // namespace phy104
