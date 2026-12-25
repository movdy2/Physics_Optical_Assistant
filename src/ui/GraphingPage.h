#pragma once
#include "BasePage.h"
#include "GraphData.h"
#include "SessionLog.h"

#include <memory>
#include <string>
#include <vector>

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;
class QToolButton;
class QVBoxLayout;
class QWidget;

namespace phy104 {

class LineChart;
class NewtonRingPatternWidget;
class Panel;

/// Standalone graphing workspace. Every layer plots either the data series an
/// experiment page published (headers keep their units, σ columns become 1σ bars),
/// the full model chart a page published (curve, second curve and markers, with the
/// page's own axis ranges), or points typed in by hand. Layers share axes, so
/// experiment data can be compared with custom measurements directly.
class GraphingPage final : public BasePage {
    Q_OBJECT
public:
    explicit GraphingPage(AppContext* context, QWidget* parent = nullptr);

    /// Series actually drawn on the chart right now (layers with usable data).
    int plottedSeriesCount() const { return m_plottedCount; }

    /// "Send to graph": adds a layer for the given experiment snapshot key, so the
    /// experiment's own chart (or its published data series) is plotted here.
    void addExperimentLayer(const QString& experimentKey);

private:
    enum class LayerKind { Dataset, Chart, Custom };

    struct Layer {
        LayerKind kind = LayerKind::Dataset;
        std::string datasetKey;     // snapshot experiment key (Dataset/Chart layers)
        bool useSeries = false;     // a snapshot may expose both its experiment table and model chart
        int curveChoice = 0;        // Chart layers: 0 = curve, 1 = second curve, 2 = markers
        std::string xHeader;        // Dataset layers: chosen headers, units included
        std::string yHeader;
        std::string xSigmaHeader;   // "" = no uncertainty bars
        std::string ySigmaHeader;
        bool xSigmaAuto = true;     // sigma column follows the value column until set by hand
        bool ySigmaAuto = true;
        bool showLine = true;
        bool showMarkers = false;
        std::string customName;     // Custom layers
        std::string customXLabel;
        std::string customYLabel;
        std::string customText;
    };

    struct LayerCard {
        Panel* panel = nullptr;
        QToolButton* selectButton = nullptr;
        QToolButton* removeButton = nullptr;
        QComboBox* dataset = nullptr;
        QComboBox* view = nullptr;
        QComboBox* curve = nullptr;
        QComboBox* xColumn = nullptr;
        QComboBox* yColumn = nullptr;
        QComboBox* xSigma = nullptr;
        QComboBox* ySigma = nullptr;
        QCheckBox* line = nullptr;
        QCheckBox* markers = nullptr;
        QWidget* viewRows = nullptr;      // model chart vs published data when both are available
        QWidget* datasetRows = nullptr;   // X/Y/σ rows (hidden for Chart/Custom layers)
        QWidget* chartRows = nullptr;     // curve-choice row (hidden unless Chart)
    };

    /// One layer's plotted data, kept between rebuild and publish.
    struct Plotted {
        std::string name;
        std::string xLabel;
        std::string yLabel;
        XySeries data;
        bool hasSigma = false;
    };

    void showEvent(QShowEvent* event) override;

    void addLayer();
    void buildCard(int index);
    void removeLayer(int index);
    void selectLayer(int index);
    int indexOfCard(const QObject* widget) const;
    void resolveAutoSigma(int index, bool xAxis);
    void refreshDatasets();
    void syncCard(int index);
    void rebuildChart(bool publishSnapshot);
    void publishMerged();
    void updateCustomPanel();
    void refreshCustomError();
    void updateInfoPanel();

    const Snapshot* datasetFor(const std::string& key) const;
    static bool chartHasData(const ChartData& chart);
    static LayerKind kindFor(const Layer& layer, const Snapshot* snapshot);
    QString layerLegend(const Layer& layer, const Snapshot* snapshot, int index) const;

    std::string m_pendingDatasetKey;      // next addLayer() plots this experiment key ("Send to graph")

    LineChart* m_chart = nullptr;
    QVBoxLayout* m_layerList = nullptr;
    QPushButton* m_addSeries = nullptr;

    QLineEdit* m_customName = nullptr;
    QLineEdit* m_customXLabel = nullptr;
    QLineEdit* m_customYLabel = nullptr;
    QPlainTextEdit* m_customPoints = nullptr;
    QLabel* m_customError = nullptr;
    QWidget* m_customBody = nullptr;

    QLabel* m_infoTitle = nullptr;
    QLabel* m_infoBody = nullptr;
    QLabel* m_infoNote = nullptr;
    QLabel* m_infoAnalysis = nullptr;
    NewtonRingPatternWidget* m_newtonPattern = nullptr;

    std::vector<Layer> m_layers;
    std::vector<std::unique_ptr<LayerCard>> m_cards;
    std::vector<Plotted> m_plotted;
    int m_selected = -1;
    int m_plottedCount = 0;
    bool m_publishing = false;   // guards the snapshotChanged echo of our own publish
};

} // namespace phy104
