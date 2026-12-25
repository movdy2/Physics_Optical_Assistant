#pragma once
#include "BasePage.h"

class QCheckBox;
class QComboBox;
class QLabel;
class QListWidget;
class QPushButton;
class QStackedWidget;
class QTableWidget;

namespace phy104 {

struct DataSeries;
struct Snapshot;
class ModeTabs;
class NoticeCard;
class RecentExportPanel;
class ReportPage;
class UnitField;

/// The data table as simple HTML for printing: the same table as the preview, without CSS tricks
/// (Qt's rich text engine prints it as it is shown). It touches no dialog or printer, so the markup
/// can be checked without one.
QString printableTableHtml(const DataSeries& series);

/// The single Export destination: a full-series CSV/Excel workspace and an academic PDF-report workspace
/// share one sidebar entry, one page header and the same recent-export history.
class ExportPage : public BasePage {
    Q_OBJECT
public:
    explicit ExportPage(AppContext* context, QWidget* parent = nullptr);

    QListWidget* seriesList() const { return m_series; }
    QTableWidget* previewTable() const { return m_table; }
    /// Selects the series-export pane and preselects Excel or CSV before the page is shown.
    void setFormat(bool excel);
    void showDataExport();
    void showPdfReport();
    void setReportPage(ReportPage* reportPage);

private slots:
    void refreshSeries();
    void refreshPreview();
    void refreshRecent();
    void onFormatChanged();
    void onExportPaneChanged();
    void printTable();                       // Print… : the table of the selected series, on paper or as PDF
    void exportNotesMarkdown();              // session notes as a Markdown (.md) file beside the series export
    void exportPrimary();
    void exportSecondary();

private:
    const Snapshot* currentSnapshot() const;
    bool exportAs(bool excel);
    QString destinationFolder() const;

    ModeTabs* m_exportModes = nullptr;
    QStackedWidget* m_workspace = nullptr;
    ReportPage* m_reportPage = nullptr;
    QLabel* m_listMeta = nullptr;
    QListWidget* m_series;
    QLabel *m_descTitle, *m_descBody, *m_descNote, *m_descColumns;
    QLabel *m_previewTitle = nullptr, *m_previewMeta = nullptr;
    QTableWidget* m_table;
    QLabel* m_previewFoot;
    ModeTabs* m_format;
    UnitField* m_fileName;
    QComboBox* m_folder;
    QCheckBox *m_chkParams, *m_chkSteps, *m_chkData, *m_chkNotes;
    NoticeCard* m_ready;
    QPushButton *m_primary, *m_secondary, *m_print, *m_notesMd = nullptr;
    RecentExportPanel* m_recent = nullptr;
};

} // namespace phy104
