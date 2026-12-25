#include "GraphingPage.h"

#include "AppContext.h"
#include "Components.h"
#include "Icons.h"
#include "LanguageManager.h"
#include "OpticsCanvases.h"
#include "Plots.h"
#include "ThemeManager.h"

#include <QCheckBox>
#include <QComboBox>
#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QShowEvent>
#include <QSignalBlocker>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

namespace phy104 {
namespace {

constexpr const char* kSelfKey = "Graphing Tools";

QString q(const std::string& s) { return QString::fromStdString(s); }
QString loc(const QString& source) { return LanguageManager::instance().text(source); }

int headerIndex(const std::vector<std::string>& headers, const std::string& header) {
    for (int i = 0; i < static_cast<int>(headers.size()); ++i)
        if (headers[static_cast<std::size_t>(i)] == header) return i;
    return -1;
}

void fillCombo(QComboBox* combo, const std::vector<std::string>& headers, bool withNone) {
    combo->clear();
    if (withNone) combo->addItem(loc(QStringLiteral("None")), QString());
    for (const auto& h : headers) combo->addItem(q(h), q(h));
}

void selectByData(QComboBox* combo, const std::string& data) {
    combo->setCurrentIndex(qMax(0, combo->findData(q(data))));
}

/// Decimals that keep tick labels readable for a span split into `ticks` steps.
int axisDecimals(double lo, double hi, int ticks) {
    const double step = (hi - lo) / qMax(1, ticks);
    if (!(step > 0.0) || !std::isfinite(step)) return 1;
    const int magnitude = static_cast<int>(std::floor(std::log10(step)));
    return qBound(0, -magnitude, 6);
}

} // namespace

GraphingPage::GraphingPage(AppContext* context, QWidget* parent)
    : BasePage(QStringLiteral("Graphing Tools"),
               QStringLiteral("Plot experiment data and custom points on shared axes."),
               context, parent) {
    const auto cols = addThreeColumns(350, 300, true);

    // ---- left column: series layers + the custom-points editor (scrollable)
    auto* leftScroll = new QScrollArea;
    leftScroll->setObjectName(QStringLiteral("graphLeftScroll"));
    leftScroll->setWidgetResizable(true);
    leftScroll->setFrameShape(QFrame::NoFrame);
    leftScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto* leftBody = new QWidget;
    auto* leftLayout = new QVBoxLayout(leftBody);
    leftLayout->setContentsMargins(0, 0, 0, 0);
    leftLayout->setSpacing(ThemeManager::space(UiSpace::Standard));

    auto* seriesPanel = new Panel(QStringLiteral("Series"));
    m_layerList = new QVBoxLayout;
    m_layerList->setContentsMargins(0, 0, 0, 0);
    m_layerList->setSpacing(ThemeManager::space(UiSpace::Standard));
    seriesPanel->body()->addLayout(m_layerList);
    m_addSeries = new QPushButton(QStringLiteral("Add series"));
    m_addSeries->setObjectName(QStringLiteral("graphAddSeries"));
    seriesPanel->body()->addWidget(m_addSeries);
    leftLayout->addWidget(seriesPanel);

    auto* customPanel = new Panel(QStringLiteral("Custom data"));
    m_customBody = new QWidget;
    auto* customLayout = new QVBoxLayout(m_customBody);
    customLayout->setContentsMargins(0, 0, 0, 0);
    customLayout->setSpacing(ThemeManager::space(UiSpace::Standard));
    m_customName = new QLineEdit;
    m_customName->setObjectName(QStringLiteral("graphCustomName"));
    customLayout->addWidget(labeled(QStringLiteral("Series name"), m_customName));
    m_customXLabel = new QLineEdit;
    m_customXLabel->setObjectName(QStringLiteral("graphCustomXLabel"));
    customLayout->addWidget(labeled(QStringLiteral("X label"), m_customXLabel));
    m_customYLabel = new QLineEdit;
    m_customYLabel->setObjectName(QStringLiteral("graphCustomYLabel"));
    customLayout->addWidget(labeled(QStringLiteral("Y label"), m_customYLabel));
    auto* pointsCaption = new QLabel(QStringLiteral("Points — one point per line (x, y)"));
    pointsCaption->setObjectName(QStringLiteral("muted"));
    customLayout->addWidget(pointsCaption);
    m_customPoints = new QPlainTextEdit;
    m_customPoints->setObjectName(QStringLiteral("graphCustomPoints"));
    m_customPoints->setPlaceholderText(loc(QStringLiteral("0, 0\n1, 1\n2, 4")));
    m_customPoints->setMinimumHeight(ThemeManager::scaled(110));
    customLayout->addWidget(m_customPoints);
    m_customError = new QLabel;
    m_customError->setObjectName(QStringLiteral("graphCustomError"));
    m_customError->setWordWrap(true);
    m_customError->setVisible(false);
    customLayout->addWidget(m_customError);
    customPanel->body()->addWidget(m_customBody);
    leftLayout->addWidget(customPanel);
    leftLayout->addStretch(1);
    leftScroll->setWidget(leftBody);
    cols.left->addWidget(leftScroll, 1);

    // ---- centre: the shared chart
    auto* chartPanel = new Panel(QStringLiteral("Graph"));
    m_chart = new LineChart;
    m_chart->setObjectName(QStringLiteral("graphChart"));
    m_chart->setReadoutEnabled(true);
    // Keep the minimum inside the centre column at the compact breakpoint:
    // the fixed 350/300 side columns leave roughly 270px there, and a larger
    // minimum makes the chart overflow its panel at standard window sizes.
    m_chart->setMinimumSize(ThemeManager::scaled(260), ThemeManager::scaled(300));
    chartPanel->body()->addWidget(m_chart, 1);
    cols.center->addWidget(chartPanel, 1);

    // ---- right column: what the selected layer is made of
    auto* infoPanel = new Panel(QStringLiteral("Dataset"));
    m_infoTitle = new QLabel;
    m_infoTitle->setObjectName(QStringLiteral("sectionTitle"));
    m_infoTitle->setWordWrap(true);
    m_infoBody = new QLabel;
    m_infoBody->setWordWrap(true);
    m_infoNote = new QLabel;
    m_infoNote->setObjectName(QStringLiteral("muted"));
    m_infoNote->setWordWrap(true);
    m_infoAnalysis = new QLabel;
    m_infoAnalysis->setWordWrap(true);
    infoPanel->body()->addWidget(m_infoTitle);
    infoPanel->body()->addWidget(m_infoBody);
    infoPanel->body()->addWidget(m_infoNote);
    infoPanel->body()->addWidget(m_infoAnalysis);
    m_newtonPattern = new NewtonRingPatternWidget;
    m_newtonPattern->setObjectName(QStringLiteral("graphNewtonRingPattern"));
    m_newtonPattern->setMinimumHeight(190);
    m_newtonPattern->setMaximumHeight(260);
    m_newtonPattern->setVisible(false);
    infoPanel->body()->addWidget(m_newtonPattern);
    cols.right->addWidget(infoPanel);
    cols.right->addStretch(1);

    connect(m_addSeries, &QPushButton::clicked, this, [this] { addLayer(); });
    const auto customEdited = [this] {
        if (m_selected < 0 || m_selected >= static_cast<int>(m_layers.size())) return;
        Layer& layer = m_layers[static_cast<std::size_t>(m_selected)];
        if (kindFor(layer, datasetFor(layer.datasetKey)) != LayerKind::Custom) return;
        layer.customName = m_customName->text().toStdString();
        layer.customXLabel = m_customXLabel->text().toStdString();
        layer.customYLabel = m_customYLabel->text().toStdString();
        layer.customText = m_customPoints->toPlainText().toStdString();
        rebuildChart(true);
        refreshCustomError();
    };
    connect(m_customName, &QLineEdit::textChanged, this, customEdited);
    connect(m_customXLabel, &QLineEdit::textChanged, this, customEdited);
    connect(m_customYLabel, &QLineEdit::textChanged, this, customEdited);
    connect(m_customPoints, &QPlainTextEdit::textChanged, this, customEdited);

    // Live link: when any experiment page republishes, its layer follows.
    connect(m_ctx, &AppContext::snapshotChanged, this, [this] {
        if (m_publishing) return;
        refreshDatasets();
        rebuildChart(false);
    });
    connect(&ThemeManager::instance(), &ThemeManager::themeChanged, this, [this] {
        rebuildChart(false);
        refreshCustomError();
    });

    addLayer();
}

void GraphingPage::showEvent(QShowEvent* event) {
    BasePage::showEvent(event);
    refreshDatasets();
    rebuildChart(false);
}

// ---------------------------------------------------------------- layers

bool GraphingPage::chartHasData(const ChartData& chart) {
    return !chart.curve.empty() || !chart.curve2.empty() || !chart.marker.empty();
}

const Snapshot* GraphingPage::datasetFor(const std::string& key) const {
    if (key.empty()) return nullptr;
    const Snapshot* snap = m_ctx->log.snapshot(key);
    return snap;
}

GraphingPage::LayerKind GraphingPage::kindFor(const Layer& layer, const Snapshot* snapshot) {
    if (layer.datasetKey.empty()) return LayerKind::Custom;
    if (snapshot && layer.useSeries && !snapshot->series.rows.empty()) return LayerKind::Dataset;
    if (snapshot && chartHasData(snapshot->chart)) return LayerKind::Chart;
    return LayerKind::Dataset;
}

QString GraphingPage::layerLegend(const Layer& layer, const Snapshot* snapshot, int index) const {
    Q_UNUSED(index);
    const LayerKind kind = kindFor(layer, snapshot);
    if (kind == LayerKind::Custom)
        return layer.customName.empty() ? loc(QStringLiteral("Custom data")) : q(layer.customName);
    const std::string& seriesName = snapshot ? snapshot->series.name : layer.datasetKey;
    if (kind == LayerKind::Chart && snapshot) {
        const ChartData& chart = snapshot->chart;
        if (layer.curveChoice == 1 && !chart.legend2.empty()) return q(chart.legend2);
        if (layer.curveChoice == 2)
            return chart.markerLabel.empty() ? loc(QStringLiteral("Markers")) : q(chart.markerLabel);
        if (!chart.legend.empty()) return q(chart.legend);
    }
    QString legend = q(seriesName);
    if (!layer.yHeader.empty()) legend += QStringLiteral(": ") + q(layer.yHeader);
    return legend;
}

int GraphingPage::indexOfCard(const QObject* widget) const {
    for (int i = 0; i < static_cast<int>(m_cards.size()); ++i) {
        const LayerCard& card = *m_cards[static_cast<std::size_t>(i)];
        if (widget == card.dataset || widget == card.view || widget == card.curve || widget == card.xColumn ||
            widget == card.yColumn || widget == card.xSigma || widget == card.ySigma ||
            widget == card.line || widget == card.markers || widget == card.selectButton ||
            widget == card.removeButton)
            return i;
    }
    return -1;
}

void GraphingPage::addLayer() {
    Layer layer;
    if (!m_pendingDatasetKey.empty()) {
        // "Send to graph": plot exactly the experiment the student came from.
        layer.datasetKey = m_pendingDatasetKey;
        m_pendingDatasetKey.clear();
    } else {
        for (const auto& [key, snap] : m_ctx->log.snapshots()) {
            if (key == kSelfKey) continue;
            if (!snap.series.rows.empty() || chartHasData(snap.chart)) {
                layer.datasetKey = key;
                layer.useSeries = snap.series.id == WaveExperiments::kNewtonRingDiameterSeriesId;
                break;
            }
        }
    }
    if (layer.datasetKey.empty()) {
        layer.kind = LayerKind::Custom;
        layer.customName = "Custom data";
        layer.customXLabel = "x";
        layer.customYLabel = "y";
        layer.customText = "0, 0\n1, 1\n2, 4\n3, 9";
    }
    m_layers.push_back(std::move(layer));
    const int index = static_cast<int>(m_layers.size()) - 1;
    buildCard(index);
    selectLayer(index);
    syncCard(index);
    rebuildChart(true);
}

void GraphingPage::addExperimentLayer(const QString& experimentKey) {
    m_pendingDatasetKey = experimentKey.toStdString();
    addLayer();
}

void GraphingPage::buildCard(int index) {
    Q_UNUSED(index);   // cards find their layer through indexOfCard(sender())
    auto card = std::make_unique<LayerCard>();
    auto* panel = new Panel(QStringLiteral("Series"));
    card->panel = panel;
    const Theme& th = ThemeManager::instance().theme();

    card->selectButton = new QToolButton(panel);
    card->selectButton->setCheckable(true);
    card->selectButton->setIcon(Icons::get(QStringLiteral("check"), th.text, th.primaryOnAccent, 16));
    card->selectButton->setToolTip(loc(QStringLiteral("Select this series")));
    panel->addHeaderWidget(card->selectButton);

    card->removeButton = new QToolButton(panel);
    card->removeButton->setObjectName(QStringLiteral("graphRemoveSeries"));
    card->removeButton->setIcon(Icons::pixmap(QStringLiteral("minus"), th.text, 16));
    card->removeButton->setToolTip(loc(QStringLiteral("Remove this series")));
    panel->addHeaderWidget(card->removeButton);

    auto* form = new QFormLayout;
    form->setContentsMargins(0, 0, 0, 0);
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);

    card->dataset = new QComboBox(panel);
    card->dataset->setObjectName(QStringLiteral("graphDataset"));
    form->addRow(loc(QStringLiteral("Dataset")), card->dataset);

    card->viewRows = new QWidget(panel);
    auto* viewForm = new QFormLayout(card->viewRows);
    viewForm->setContentsMargins(0, 0, 0, 0);
    card->view = new QComboBox(panel);
    card->view->setObjectName(QStringLiteral("graphDataView"));
    card->view->addItem(loc(QStringLiteral("Model chart")), 0);
    card->view->addItem(loc(QStringLiteral("Data series")), 1);
    viewForm->addRow(loc(QStringLiteral("View")), card->view);
    form->addRow(card->viewRows);

    card->datasetRows = new QWidget(panel);
    auto* datasetForm = new QFormLayout(card->datasetRows);
    datasetForm->setContentsMargins(0, 0, 0, 0);
    card->xColumn = new QComboBox(panel);
    card->xColumn->setObjectName(QStringLiteral("graphXColumn"));
    datasetForm->addRow(loc(QStringLiteral("X column")), card->xColumn);
    card->yColumn = new QComboBox(panel);
    card->yColumn->setObjectName(QStringLiteral("graphYColumn"));
    datasetForm->addRow(loc(QStringLiteral("Y column")), card->yColumn);
    card->xSigma = new QComboBox(panel);
    card->xSigma->setObjectName(QStringLiteral("graphXSigma"));
    datasetForm->addRow(loc(QStringLiteral("X uncertainty (1σ)")), card->xSigma);
    card->ySigma = new QComboBox(panel);
    card->ySigma->setObjectName(QStringLiteral("graphYSigma"));
    datasetForm->addRow(loc(QStringLiteral("Y uncertainty (1σ)")), card->ySigma);
    form->addRow(card->datasetRows);

    card->chartRows = new QWidget(panel);
    auto* chartForm = new QFormLayout(card->chartRows);
    chartForm->setContentsMargins(0, 0, 0, 0);
    card->curve = new QComboBox(panel);
    card->curve->setObjectName(QStringLiteral("graphCurveChoice"));
    card->curve->addItem(loc(QStringLiteral("Curve")));
    card->curve->addItem(loc(QStringLiteral("Second curve")));
    card->curve->addItem(loc(QStringLiteral("Markers")));
    chartForm->addRow(loc(QStringLiteral("Plot")), card->curve);
    form->addRow(card->chartRows);

    panel->body()->addLayout(form);

    auto* checks = new QHBoxLayout;
    card->line = new QCheckBox(loc(QStringLiteral("Show line")), panel);
    card->markers = new QCheckBox(loc(QStringLiteral("Show markers")), panel);
    checks->addWidget(card->line);
    checks->addWidget(card->markers);
    checks->addStretch(1);
    panel->body()->addLayout(checks);

    m_layerList->addWidget(panel);
    m_cards.push_back(std::move(card));
    LayerCard* c = m_cards.back().get();

    connect(c->dataset, &QComboBox::currentIndexChanged, this, [this](int) {
        const int i = indexOfCard(sender());
        if (i < 0) return;
        Layer& layer = m_layers[static_cast<std::size_t>(i)];
        layer.datasetKey = m_cards[static_cast<std::size_t>(i)]->dataset->currentData().toString().toStdString();
        const Snapshot* snap = datasetFor(layer.datasetKey);
        layer.useSeries = snap && snap->series.id == WaveExperiments::kNewtonRingDiameterSeriesId;
        if (layer.datasetKey.empty() && layer.customText.empty()) {
            layer.customName = "Custom data";
            layer.customXLabel = "x";
            layer.customYLabel = "y";
            layer.customText = "0, 0\n1, 1\n2, 4\n3, 9";
        }
        selectLayer(i);
        syncCard(i);
        rebuildChart(true);
    });
    connect(c->view, &QComboBox::currentIndexChanged, this, [this](int at) {
        const int i = indexOfCard(sender());
        if (i < 0) return;
        m_layers[static_cast<std::size_t>(i)].useSeries = at == 1;
        syncCard(i);
        rebuildChart(true);
    });
    connect(c->curve, &QComboBox::currentIndexChanged, this, [this](int at) {
        const int i = indexOfCard(sender());
        if (i < 0) return;
        m_layers[static_cast<std::size_t>(i)].curveChoice = at;
        syncCard(i);
        rebuildChart(true);
    });
    const auto columnChanged = [this](bool xAxis) {
        const int i = indexOfCard(sender());
        if (i < 0) return;
        LayerCard& cardRef = *m_cards[static_cast<std::size_t>(i)];
        Layer& layer = m_layers[static_cast<std::size_t>(i)];
        if (xAxis) {
            layer.xHeader = cardRef.xColumn->currentText().toStdString();
            if (layer.xSigmaAuto) resolveAutoSigma(i, true);
        } else {
            layer.yHeader = cardRef.yColumn->currentText().toStdString();
            if (layer.ySigmaAuto) resolveAutoSigma(i, false);
        }
        syncCard(i);
        rebuildChart(true);
    };
    connect(c->xColumn, &QComboBox::currentIndexChanged, this, [columnChanged](int) { columnChanged(true); });
    connect(c->yColumn, &QComboBox::currentIndexChanged, this, [columnChanged](int) { columnChanged(false); });
    const auto sigmaChanged = [this](bool xAxis) {
        const int i = indexOfCard(sender());
        if (i < 0) return;
        LayerCard& cardRef = *m_cards[static_cast<std::size_t>(i)];
        Layer& layer = m_layers[static_cast<std::size_t>(i)];
        const QString header = (xAxis ? cardRef.xSigma : cardRef.ySigma)->currentData().toString();
        if (xAxis) {
            layer.xSigmaHeader = header.toStdString();
            layer.xSigmaAuto = false;
        } else {
            layer.ySigmaHeader = header.toStdString();
            layer.ySigmaAuto = false;
        }
        rebuildChart(true);
    };
    connect(c->xSigma, &QComboBox::currentIndexChanged, this, [sigmaChanged](int) { sigmaChanged(true); });
    connect(c->ySigma, &QComboBox::currentIndexChanged, this, [sigmaChanged](int) { sigmaChanged(false); });
    connect(c->line, &QCheckBox::toggled, this, [this](bool on) {
        const int i = indexOfCard(sender());
        if (i < 0) return;
        m_layers[static_cast<std::size_t>(i)].showLine = on;
        rebuildChart(true);
    });
    connect(c->markers, &QCheckBox::toggled, this, [this](bool on) {
        const int i = indexOfCard(sender());
        if (i < 0) return;
        m_layers[static_cast<std::size_t>(i)].showMarkers = on;
        rebuildChart(true);
    });
    connect(c->selectButton, &QToolButton::clicked, this, [this] {
        const int i = indexOfCard(sender());
        if (i >= 0) selectLayer(i);
    });
    connect(c->removeButton, &QToolButton::clicked, this, [this] {
        const int i = indexOfCard(sender());
        if (i >= 0) removeLayer(i);
    });
}

void GraphingPage::removeLayer(int index) {
    if (index < 0 || index >= static_cast<int>(m_layers.size())) return;
    QWidget* panel = m_cards[static_cast<std::size_t>(index)]->panel;
    m_layerList->removeWidget(panel);
    panel->deleteLater();
    m_layers.erase(m_layers.begin() + index);
    m_cards.erase(m_cards.begin() + index);
    if (m_selected >= static_cast<int>(m_layers.size()))
        m_selected = static_cast<int>(m_layers.size()) - 1;
    if (m_selected >= 0)
        selectLayer(m_selected);
    else {
        updateCustomPanel();
        updateInfoPanel();
    }
    rebuildChart(true);
}

void GraphingPage::selectLayer(int index) {
    m_selected = index;
    for (int i = 0; i < static_cast<int>(m_cards.size()); ++i) {
        QToolButton* button = m_cards[static_cast<std::size_t>(i)]->selectButton;
        const QSignalBlocker block(button);
        button->setChecked(i == index);
    }
    updateCustomPanel();
    updateInfoPanel();
}

void GraphingPage::resolveAutoSigma(int index, bool xAxis) {
    Layer& layer = m_layers[static_cast<std::size_t>(index)];
    LayerCard& card = *m_cards[static_cast<std::size_t>(index)];
    const Snapshot* snap = datasetFor(layer.datasetKey);
    if (!snap) return;
    const auto& headers = snap->series.headers;
    const int column = headerIndex(headers, xAxis ? layer.xHeader : layer.yHeader);
    const auto sigma = uncertaintyColumnFor(headers, column);
    const std::string header = sigma ? headers[static_cast<std::size_t>(*sigma)] : std::string();
    QComboBox* combo = xAxis ? card.xSigma : card.ySigma;
    const QSignalBlocker block(combo);
    selectByData(combo, header);
    if (xAxis)
        layer.xSigmaHeader = header;
    else
        layer.ySigmaHeader = header;
}

void GraphingPage::refreshDatasets() {
    for (int i = 0; i < static_cast<int>(m_layers.size()); ++i) syncCard(i);
    updateCustomPanel();
}

void GraphingPage::syncCard(int index) {
    Layer& layer = m_layers[static_cast<std::size_t>(index)];
    LayerCard& card = *m_cards[static_cast<std::size_t>(index)];
    const Snapshot* snap = layer.datasetKey.empty() ? nullptr : datasetFor(layer.datasetKey);
    layer.kind = kindFor(layer, snap);

    {
        const QSignalBlocker block(card.dataset);
        card.dataset->clear();
        for (const auto& [key, s] : m_ctx->log.snapshots()) {
            if (key == kSelfKey) continue;
            if (s.series.rows.empty() && !chartHasData(s.chart)) continue;
            card.dataset->addItem(s.series.name.empty() ? q(key) : q(s.series.name), q(key));
        }
        card.dataset->addItem(loc(QStringLiteral("Custom data…")), QString());
        const int at = card.dataset->findData(q(layer.datasetKey));
        card.dataset->setCurrentIndex(at >= 0 ? at : card.dataset->count() - 1);
    }

    const bool hasBothViews = snap && chartHasData(snap->chart) && !snap->series.rows.empty();
    card.viewRows->setVisible(hasBothViews);
    if (hasBothViews) {
        const QSignalBlocker block(card.view);
        card.view->setCurrentIndex(layer.useSeries ? 1 : 0);
    }
    card.chartRows->setVisible(layer.kind == LayerKind::Chart);
    card.datasetRows->setVisible(layer.kind == LayerKind::Dataset);

    if (layer.kind == LayerKind::Chart) {
        const QSignalBlocker block(card.curve);
        card.curve->setCurrentIndex(qBound(0, layer.curveChoice, 2));
    }
    if (layer.kind == LayerKind::Dataset && snap) {
        const auto& headers = snap->series.headers;
        const QSignalBlocker bx(card.xColumn);
        const QSignalBlocker by(card.yColumn);
        const QSignalBlocker bsx(card.xSigma);
        const QSignalBlocker bsy(card.ySigma);
        fillCombo(card.xColumn, headers, false);
        fillCombo(card.yColumn, headers, false);
        fillCombo(card.xSigma, headers, true);
        fillCombo(card.ySigma, headers, true);
        if (!headers.empty()) {
            if (headerIndex(headers, layer.xHeader) < 0) layer.xHeader = headers.front();
            if (headerIndex(headers, layer.yHeader) < 0)
                layer.yHeader = headers.size() > 1 ? headers[1] : headers.front();
        }
        selectByData(card.xColumn, layer.xHeader);
        selectByData(card.yColumn, layer.yHeader);
        if (layer.xSigmaAuto) {
            const auto sigma = uncertaintyColumnFor(headers, headerIndex(headers, layer.xHeader));
            layer.xSigmaHeader = sigma ? headers[static_cast<std::size_t>(*sigma)] : std::string();
        }
        if (layer.ySigmaAuto) {
            const auto sigma = uncertaintyColumnFor(headers, headerIndex(headers, layer.yHeader));
            layer.ySigmaHeader = sigma ? headers[static_cast<std::size_t>(*sigma)] : std::string();
        }
        selectByData(card.xSigma, layer.xSigmaHeader);
        selectByData(card.ySigma, layer.ySigmaHeader);
    }

    {
        const QSignalBlocker blockLine(card.line);
        const QSignalBlocker blockMarkers(card.markers);
        card.line->setChecked(layer.showLine);
        card.markers->setChecked(layer.showMarkers);
    }

    const QString legend = layerLegend(layer, snap, index);
    card.panel->setTitle(legend.isEmpty()
                             ? QStringLiteral("%1 %2").arg(loc(QStringLiteral("Series")), QString::number(index + 1))
                             : QStringLiteral("%1 %2 — %3").arg(loc(QStringLiteral("Series")),
                                                                 QString::number(index + 1), legend));
}

// ---------------------------------------------------------------- plotting

void GraphingPage::rebuildChart(bool publishSnapshot) {
    m_plotted.clear();
    QList<ChartSeries> seriesList;
    QStringList legends;
    QList<QColor> legendColors;
    QList<ChartVLine> vlines;

    const Theme& th = ThemeManager::instance().theme();
    const QList<QColor> palette{th.diagramBlue, th.diagramAqua, th.diagramOrange,
                                th.diagramGreen, th.diagramRed, th.diagramYellow};

    QString firstX, firstY;
    double xLo = 0.0, xHi = 0.0, yLo = 0.0, yHi = 0.0;
    bool haveBounds = false;
    const ChartData* singleChart = nullptr;
    int chartLayers = 0;

    for (int i = 0; i < static_cast<int>(m_layers.size()); ++i) {
        const Layer& layer = m_layers[static_cast<std::size_t>(i)];
        const Snapshot* snap = layer.datasetKey.empty() ? nullptr : datasetFor(layer.datasetKey);
        const LayerKind kind = kindFor(layer, snap);

        Plotted plotted;
        plotted.name = layerLegend(layer, snap, i).toStdString();
        bool markersOnly = false;

        if (kind == LayerKind::Custom) {
            std::vector<std::pair<double, double>> points;
            std::string error;
            if (!parseCustomPoints(layer.customText, points, error) || points.empty()) continue;
            plotted.xLabel = layer.customXLabel.empty() ? "x" : layer.customXLabel;
            plotted.yLabel = layer.customYLabel.empty() ? "y" : layer.customYLabel;
            plotted.data.points = std::move(points);
        } else if (kind == LayerKind::Dataset && snap) {
            const auto& headers = snap->series.headers;
            const int xColumn = headerIndex(headers, layer.xHeader);
            const int yColumn = headerIndex(headers, layer.yHeader);
            if (xColumn < 0 || yColumn < 0) continue;
            const int xSigma = layer.xSigmaHeader.empty() ? -1 : headerIndex(headers, layer.xSigmaHeader);
            const int ySigma = layer.ySigmaHeader.empty() ? -1 : headerIndex(headers, layer.ySigmaHeader);
            plotted.xLabel = layer.xHeader;
            plotted.yLabel = layer.yHeader;
            plotted.data = extractSeries(snap->series, xColumn, yColumn, xSigma, ySigma);
            plotted.hasSigma = xSigma >= 0 || ySigma >= 0;
        } else if (kind == LayerKind::Chart && snap) {
            const ChartData& chart = snap->chart;
            const auto& source = layer.curveChoice == 1 ? chart.curve2
                               : layer.curveChoice == 2 ? chart.marker
                                                        : chart.curve;
            if (source.empty()) continue;
            plotted.xLabel = chart.xLabel;
            plotted.yLabel = chart.yLabel;
            plotted.data.points = source;
            markersOnly = layer.curveChoice == 2;
            ++chartLayers;
            singleChart = &chart;
            if (layer.curveChoice == 0 && !chart.markerLabel.empty() && !chart.marker.empty()) {
                ChartVLine line;
                line.x = chart.marker.front().first;
                line.label = q(chart.markerLabel);
                vlines.append(line);
            }
        } else {
            continue;
        }
        if (plotted.data.points.empty()) continue;

        ChartSeries series;
        series.color = palette[static_cast<int>(m_plotted.size()) % palette.size()];
        series.line = markersOnly ? false : layer.showLine;
        series.markers = markersOnly ? true : layer.showMarkers;
        for (const auto& [x, y] : plotted.data.points) series.points << QPointF(x, y);
        bool anyX = false, anyY = false;
        for (std::size_t p = 0; p < plotted.data.points.size(); ++p) {
            const double sx = p < plotted.data.xUncertainties.size() ? plotted.data.xUncertainties[p] : 0.0;
            const double sy = p < plotted.data.yUncertainties.size() ? plotted.data.yUncertainties[p] : 0.0;
            anyX = anyX || sx > 0.0;
            anyY = anyY || sy > 0.0;
            const auto [x, y] = plotted.data.points[p];
            const double xExtent = std::isfinite(sx) ? sx : 0.0;
            const double yExtent = std::isfinite(sy) ? sy : 0.0;
            if (!haveBounds) {
                xLo = x - xExtent; xHi = x + xExtent; yLo = y - yExtent; yHi = y + yExtent;
                haveBounds = true;
            } else {
                xLo = qMin(xLo, x - xExtent); xHi = qMax(xHi, x + xExtent);
                yLo = qMin(yLo, y - yExtent); yHi = qMax(yHi, y + yExtent);
            }
        }
        if (anyX) {
            for (double v : plotted.data.xUncertainties) series.xUncertainties << v;
            while (series.xUncertainties.size() < series.points.size()) series.xUncertainties << 0.0;
        }
        if (anyY) {
            for (double v : plotted.data.yUncertainties) series.yUncertainties << v;
            while (series.yUncertainties.size() < series.points.size()) series.yUncertainties << 0.0;
        }

        if (firstX.isEmpty()) {
            firstX = q(plotted.xLabel);
            firstY = q(plotted.yLabel);
        }
        legends.append(q(plotted.name));
        legendColors.append(series.color);
        seriesList.append(series);
        m_plotted.push_back(std::move(plotted));
    }

    m_plottedCount = seriesList.size();

    double axisXLo = 0.0, axisXHi = 1.0, axisYLo = 0.0, axisYHi = 1.0;
    int xTicks = 5, yTicks = 5, xDecimals = 1, yDecimals = 1;
    if (m_plottedCount == 1 && chartLayers == 1 && singleChart &&
        std::isfinite(singleChart->xMin) && std::isfinite(singleChart->xMax) &&
        std::isfinite(singleChart->yMin) && std::isfinite(singleChart->yMax) &&
        singleChart->xMax > singleChart->xMin && singleChart->yMax > singleChart->yMin) {
        axisXLo = singleChart->xMin; axisXHi = singleChart->xMax;
        axisYLo = singleChart->yMin; axisYHi = singleChart->yMax;
        xTicks = qMax(1, singleChart->xTicks); yTicks = qMax(1, singleChart->yTicks);
        xDecimals = singleChart->xDecimals; yDecimals = singleChart->yDecimals;
    } else if (haveBounds) {
        double xSpan = xHi - xLo;
        if (!(xSpan > 0.0)) xSpan = qMax(1.0, qAbs(xLo) * 0.5);
        double ySpan = yHi - yLo;
        if (!(ySpan > 0.0)) ySpan = qMax(1.0, qAbs(yLo) * 0.5);
        axisXLo = xLo - 0.06 * xSpan; axisXHi = xHi + 0.06 * xSpan;
        axisYLo = yLo - 0.06 * ySpan; axisYHi = yHi + 0.06 * ySpan;
        xDecimals = axisDecimals(axisXLo, axisXHi, xTicks);
        yDecimals = axisDecimals(axisYLo, axisYHi, yTicks);
    }

    m_chart->clearAnnotations();
    if (!vlines.isEmpty()) m_chart->setAnnotations(vlines, {}, {}, {});
    m_chart->setAxes(axisXLo, axisXHi, xTicks, xDecimals,
                     firstX.isEmpty() ? QStringLiteral("x") : firstX,
                     axisYLo, axisYHi, yTicks, yDecimals,
                     firstY.isEmpty() ? QStringLiteral("y") : firstY);
    m_chart->setSeries(seriesList);
    m_chart->setLegend(legends, QString(), legendColors, true);

    updateInfoPanel();
    if (publishSnapshot) publishMerged();
}

void GraphingPage::publishMerged() {
    DataSeries merged;
    merged.id = "graphing_tools";
    merged.name = "Graphing Tools chart";
    QStringList names;
    std::size_t maxRows = 0;
    for (const Plotted& plotted : m_plotted) {
        names.append(q(plotted.name));
        maxRows = qMax(maxRows, plotted.data.points.size());
        merged.headers.push_back(plotted.name + ": " + plotted.xLabel);
        merged.headers.push_back(plotted.name + ": " + plotted.yLabel);
        if (plotted.hasSigma) {
            merged.headers.push_back(plotted.name + ": σx (" + plotted.xLabel + ")");
            merged.headers.push_back(plotted.name + ": σy (" + plotted.yLabel + ")");
        }
        merged.analysis.emplace_back(plotted.name,
                                     std::to_string(plotted.data.points.size()) + " points");
    }
    merged.description = names.join(QStringLiteral(" · ")).toStdString();
    for (std::size_t rowAt = 0; rowAt < maxRows; ++rowAt) {
        std::vector<double> row;
        for (const Plotted& plotted : m_plotted) {
            if (rowAt < plotted.data.points.size()) {
                row.push_back(plotted.data.points[rowAt].first);
                row.push_back(plotted.data.points[rowAt].second);
            } else {
                row.push_back(kNaN);
                row.push_back(kNaN);
            }
            if (plotted.hasSigma) {
                row.push_back(rowAt < plotted.data.xUncertainties.size() ? plotted.data.xUncertainties[rowAt] : kNaN);
                row.push_back(rowAt < plotted.data.yUncertainties.size() ? plotted.data.yUncertainties[rowAt] : kNaN);
            }
        }
        merged.rows.push_back(std::move(row));
    }

    const Snapshot snap{kSelfKey,
                        {{"Series", std::to_string(m_plotted.size())}},
                        {},
                        merged.description,
                        std::move(merged),
                        "",
                        {}};

    m_publishing = true;
    m_ctx->publish(snap);
    m_publishing = false;
}

// ---------------------------------------------------------------- panels

void GraphingPage::updateCustomPanel() {
    bool custom = false;
    if (m_selected >= 0 && m_selected < static_cast<int>(m_layers.size())) {
        const Layer& layer = m_layers[static_cast<std::size_t>(m_selected)];
        custom = kindFor(layer, datasetFor(layer.datasetKey)) == LayerKind::Custom;
    }
    m_customBody->setEnabled(custom);
    if (!custom) {
        refreshCustomError();   // hides the error label and clears the status line
        return;
    }
    const Layer& layer = m_layers[static_cast<std::size_t>(m_selected)];
    const QSignalBlocker b1(m_customName);
    const QSignalBlocker b2(m_customXLabel);
    const QSignalBlocker b3(m_customYLabel);
    const QSignalBlocker b4(m_customPoints);
    m_customName->setText(q(layer.customName));
    m_customXLabel->setText(q(layer.customXLabel));
    m_customYLabel->setText(q(layer.customYLabel));
    m_customPoints->setPlainText(q(layer.customText));
    refreshCustomError();
}

void GraphingPage::refreshCustomError() {
    QString message;
    bool isCustom = false;
    if (m_selected >= 0 && m_selected < static_cast<int>(m_layers.size())) {
        const Layer& layer = m_layers[static_cast<std::size_t>(m_selected)];
        isCustom = kindFor(layer, datasetFor(layer.datasetKey)) == LayerKind::Custom;
        if (isCustom) {
            std::vector<std::pair<double, double>> points;
            std::string error;
            if (!parseCustomPoints(layer.customText, points, error))
                message = loc(q(error));
        }
    }
    const Theme& th = ThemeManager::instance().theme();
    m_customError->setStyleSheet(QStringLiteral("color: %1;").arg(th.red.name(QColor::HexRgb)));
    m_customError->setText(message);
    m_customError->setVisible(isCustom && !message.isEmpty());

    StatusInfo status;
    if (!message.isEmpty()) {
        status.left = message;
        status.error = true;
    }
    setStatusInfo(status, false);
}

void GraphingPage::updateInfoPanel() {
    QString title, body, note, analysis;
    const Snapshot* selectedSnapshot = nullptr;
    bool showNewtonPattern = false;
    if (m_selected < 0 || m_selected >= static_cast<int>(m_layers.size())) {
        title = loc(QStringLiteral("No series yet"));
        body = loc(QStringLiteral("Add a series, choose data published by an experiment page, or enter custom points."));
    } else {
        const Layer& layer = m_layers[static_cast<std::size_t>(m_selected)];
        const Snapshot* snap = datasetFor(layer.datasetKey);
        selectedSnapshot = snap;
        const LayerKind kind = kindFor(layer, snap);
        title = layerLegend(layer, snap, m_selected);
        if (kind == LayerKind::Custom) {
            std::vector<std::pair<double, double>> points;
            std::string error;
            const std::size_t count =
                parseCustomPoints(layer.customText, points, error) ? points.size() : 0;
            body = QStringLiteral("%1: %2").arg(loc(QStringLiteral("Points")), QString::number(count));
        } else if (snap) {
            body = q(snap->series.description);
            if (body.isEmpty() && kind == LayerKind::Chart) body = loc(QStringLiteral("Model chart"));
            note = q(snap->series.note);
            QStringList lines;
            for (const auto& [name, value] : snap->series.analysis)
                lines.append(QStringLiteral("%1 = %2").arg(q(name), q(value)));
            analysis = lines.join(QStringLiteral("\n"));
            showNewtonPattern = kind == LayerKind::Dataset &&
                                snap->series.id == WaveExperiments::kNewtonRingDiameterSeriesId;
        } else {
            body = loc(QStringLiteral("Dataset not available"));
        }
    }
    m_infoTitle->setText(title);
    m_infoBody->setText(body);
    m_infoNote->setText(note);
    m_infoAnalysis->setText(analysis);

    if (showNewtonPattern && selectedSnapshot) {
        const DataSeries& series = selectedSnapshot->series;
        const int orderColumn = headerIndex(series.headers, "m (dark-ring order)");
        const int diameterColumn = headerIndex(series.headers, "Dₘ (mm)");
        const int radiusColumn = headerIndex(series.headers, "rₘ (mm)");
        const int phaseColumn = headerIndex(series.headers, "m′ (phase order)");
        std::vector<NewtonRingSample> samples;
        if (orderColumn >= 0 && diameterColumn >= 0 && radiusColumn >= 0 && phaseColumn >= 0) {
            samples.reserve(series.rows.size());
            for (const std::vector<double>& row : series.rows) {
                const int requiredColumn = std::max({orderColumn, diameterColumn, radiusColumn, phaseColumn});
                if (requiredColumn >= static_cast<int>(row.size())) continue;
                const double order = row[static_cast<std::size_t>(orderColumn)];
                const double diameterMm = row[static_cast<std::size_t>(diameterColumn)];
                const double radiusMm = row[static_cast<std::size_t>(radiusColumn)];
                const double phaseOrder = row[static_cast<std::size_t>(phaseColumn)];
                if (!std::isfinite(order) || order < 0.0 || order > 1.0e9 ||
                    !std::isfinite(diameterMm) || diameterMm < 0.0 ||
                    !std::isfinite(radiusMm) || radiusMm < 0.0 ||
                    !std::isfinite(phaseOrder) || phaseOrder < 0.0)
                    continue;
                samples.push_back({static_cast<int>(std::lround(order)), phaseOrder, radiusMm, diameterMm});
            }
        }
        bool transmitted = false;
        for (const auto& [key, value] : selectedSnapshot->parameters)
            if (key == "mode") transmitted = value == "transmitted";
        m_newtonPattern->setSamples(samples, transmitted);
    } else {
        m_newtonPattern->setSamples({}, false);
    }
    m_newtonPattern->setVisible(showNewtonPattern);
}

} // namespace phy104
