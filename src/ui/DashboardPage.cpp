#include "DashboardPage.h"
#include "AppContext.h"
#include "Components.h"
#include "ExperimentReports.h"
#include "Icons.h"
#include "LanguageManager.h"
#include "OpticsCanvases.h"
#include "Plots.h"
#include "ThemeManager.h"
#include "ui_DashboardActivity.h"
#include "ui_DashboardPage.h"
#include "ui_DashboardTools.h"

#include <QAction>
#include <QCheckBox>
#include <QComboBox>
#include <QEvent>
#include <QFrame>
#include <QFontMetrics>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QMouseEvent>
#include <QPushButton>
#include <QSizePolicy>
#include <QStyle>
#include <QToolButton>
#include <QMenu>
#include <QTimer>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>
#include <utility>
#include <set>

namespace phy104 {
namespace {

struct CardInfo { PreviewIcon::Kind kind; const char* experiment; int page; };

const CardInfo kCards[4] = {
    {PreviewIcon::Refraction, "Refraction & TIR", 1},
    {PreviewIcon::Lens, "Lenses & Mirrors", 2},
    {PreviewIcon::Prism, "Prisms", 3},
    {PreviewIcon::Waves, "Wave Interference", 4}};

struct ExperimentLink { const char* title; const char* description; const char* icon; int page; };
const ExperimentLink kAllExperiments[12] = {
    {"Refraction & TIR", "Snell's law, critical angle and total internal reflection.", "split", 1},
    {"Lenses & Mirrors", "Thin lenses, mirrors and principal-ray imaging.", "focus", 2},
    {"Prisms", "Minimum deviation, index and dispersion.", "triangle", 3},
    {"Wave Interference (Double-Slit)", "Young's double slit, fringe spacing and intensity.", "waves", 4},
    {"Polarization (Malus & Brewster)", "Malus' law, Fresnel reflection and Brewster angle.", "contrast", 5},
    {"Single-Slit Diffraction", "First minimum, screen geometry and two-slit envelope.", "slit", 6},
    {"Diffraction Grating", "Orders, resolving power and free spectral range.", "align-justify", 7},
    {"Thin-Film Interference", "Reflection, transmission and visible film colours.", "layers", 8},
    {"Michelson Interferometry", "Fringes, mirror motion and wavelength.", "git-merge", 9},
    {"Newton's Rings", "Ring radii, contact and wavelength.", "circle-dot", 10},
    {"Thick Lens & Aberration", "Principal planes, focal lengths and spherical aberration.", "aperture", 11},
    {"Spherical Surface Refraction", "Paraxial imaging at a curved interface.", "split", -1}};

/// One row of the activity log sidebar: run number, experiment, result, status.
class LogRow : public QFrame {
    Q_OBJECT
public:
    explicit LogRow(QWidget* parent = nullptr) : QFrame(parent) {
        setObjectName("logRow");
        setCursor(Qt::PointingHandCursor);
        auto* rowLayout = new QVBoxLayout(this);
        rowLayout->setContentsMargins(10, 6, 10, 6);
        rowLayout->setSpacing(2);

        auto* header = new QHBoxLayout;
        header->setContentsMargins(0, 0, 0, 0);
        header->setSpacing(8);
        m_run = new QLabel;
        m_run->setObjectName("logRun");
        m_run->setMinimumWidth(ThemeManager::scaled(34));
        m_run->setAlignment(Qt::AlignCenter | Qt::AlignVCenter);

        m_experiment = new QLabel;
        m_experiment->setObjectName("logExperiment");
        m_experiment->setWordWrap(true);
        m_experiment->setMinimumWidth(0);
        m_experiment->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);

        m_status = new QLabel(QStringLiteral("●"));
        m_status->setObjectName("logStatus");
        m_status->setMinimumWidth(ThemeManager::scaled(16));
        m_status->setAlignment(Qt::AlignCenter);

        header->addWidget(m_run);
        header->addWidget(m_experiment, 1);
        header->addWidget(m_status);

        m_result = new QLabel;
        m_result->setObjectName("logResult");
        m_result->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        m_result->setLayoutDirection(Qt::LeftToRight);
        m_result->setWordWrap(true);
        m_result->setMinimumWidth(0);
        m_result->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);

        rowLayout->addLayout(header);
        rowLayout->addWidget(m_result);

        m_status->setProperty("valid", true);
        const auto refreshTheme = [this] {
            m_run->setMinimumWidth(ThemeManager::scaled(34));
            m_status->setMinimumWidth(ThemeManager::scaled(16));
            updateGeometry();
        };
        refreshTheme();
        connect(&ThemeManager::instance(), &ThemeManager::themeChanged, this, refreshTheme);
    }

    void setRun(const QString& text) { m_run->setText(text); }
    void setExperiment(const QString& text) {
        m_experiment->setText(text);
        m_experiment->setToolTip(text);
    }
    void setResult(const QString& text) {
        m_result->setText(text);
        m_result->setToolTip(text);
    }
    void setValid(bool valid) {
        m_status->setProperty("valid", valid);
        m_status->style()->unpolish(m_status);
        m_status->style()->polish(m_status);
        m_status->setAccessibleName(valid ? QStringLiteral("Valid run") : QStringLiteral("Invalid run"));
    }
    QString runId() const { return m_runId; }
    void setRunId(const QString& id) { m_runId = id; }

private:
    QLabel* m_run = nullptr;
    QLabel* m_experiment = nullptr;
    QLabel* m_result = nullptr;
    QLabel* m_status = nullptr;
    QString m_runId;
};
} // namespace

DashboardPage::DashboardPage(AppContext* ctx, QWidget* parent)
    : BasePage("Dashboard", "Your optical bench / choose an experiment or resume a saved run", ctx, parent) {

    // ===================================================================== three-column layout
    //   left (fixed): activity log sidebar
    //   center (flex): featured experiments + browse all
    //   right (fixed): lab notebook + recent export
    //
    // The centre column carries the featured cards, and at 1280x800 a 300/290 pair left it 427px:
    // two 201px cards and a 12px gutter. Against the bundled fonts that gave the card 39px of text
    // beside a 130px preview, so titles were painted over the previews and results were elided
    // mid-number. The side panels give up the difference rather than the cards clip; the longest
    // string that cannot wrap is the right panel's "Runs overlaid ..." at 158px and the notebook
    // blurb wraps, so both still fit. The experiment pages already run narrower than this.
    auto cols = addThreeColumns(272, 250);

    // ===================================================================== left: Designer-defined activity panel with data-driven log rows
    auto* logPanel = new QFrame;
    Ui::DashboardActivity activityForm;
    activityForm.setupUi(logPanel);
    activityForm.panelTitle->setObjectName("panelTitle");
    activityForm.activitySessionMeta->setObjectName("panelMeta");
    activityForm.activityHint->setObjectName("caption");
    activityForm.activitySessionMeta->setText(QString(" ") + QString::number(ctx->log.sessionNumber()).rightJustified(2, '0'));
    m_logLayout = activityForm.activityLogLayout;
    m_logLayout->addStretch();
    m_deleteRun = activityForm.deleteRunButton;
    m_deleteRun->setObjectName("secondary");
    m_clearLog = activityForm.clearLogButton;
    m_clearLog->setObjectName("flat");
    cols.left->addWidget(logPanel, 1);

    // ===================================================================== center: Designer-defined metrics and featured experiment cards
    auto* dashboardCenter = new QWidget;
    dashboardCenter->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    Ui::DashboardPage form;
    form.setupUi(dashboardCenter);
    dashboardCenter->setObjectName("dashboardCenter");

    // Metrics stay compact at the top, the featured cards take the flexible space,
    // and the browse action is anchored after the grid instead of floating between rows.
    if (QLayoutItem* browseRow = form.dashboardCenterLayout->takeAt(1))
        form.dashboardCenterLayout->addItem(browseRow);
    form.dashboardCenterLayout->setStretch(0, 0);
    form.dashboardCenterLayout->setStretch(1, 1);
    form.dashboardCenterLayout->setStretch(2, 0);

    m_savedValue = form.savedValue;
    m_seriesValue = form.seriesValue;
    // Keep the stable name used by interaction tests and external page integrations.
    form.experimentCount->setObjectName("experimentCount");
    m_browseExperiments = form.browseExperiments;
    QFrame* metricCards[] = {form.metricExperimentsCard, form.savedMetricCard, form.seriesMetricCard};
    QLabel* metricTitles[] = {form.experimentsMetricTitle, form.savedMetricTitle, form.seriesMetricTitle};
    QLabel* metricDescriptions[] = {form.experimentsMetricDescription, form.savedMetricDescription, form.seriesMetricDescription};
    for (QFrame* card : metricCards) {
        card->setObjectName("card");
        // A fixed height cuts off wrapped translations or larger text scales.
        card->setMinimumHeight(ThemeManager::scaled(72));
    }
    for (QLabel* label : metricTitles) {
        label->setObjectName("metricTitle");
        label->setWordWrap(true);
        label->setMinimumWidth(0);
        label->setToolTip(label->text());
    }
    for (QLabel* label : metricDescriptions) {
        label->setObjectName("metricText");
        label->setWordWrap(true);
        label->setMinimumWidth(0);
        label->setToolTip(label->text());
    }
    form.featuredGridLayout->setColumnStretch(0, 1);
    form.featuredGridLayout->setColumnStretch(1, 1);
    form.featuredGridLayout->setRowStretch(0, 1);
    form.featuredGridLayout->setRowStretch(1, 1);

    QFrame* featureCards[] = {form.featureCard1, form.featureCard2, form.featureCard3, form.featureCard4};
    QVBoxLayout* previewLayouts[] = {form.previewIconLayout1, form.previewIconLayout2,
                                     form.previewIconLayout3, form.previewIconLayout4};
    QLabel* kickers[] = {form.featureKicker1, form.featureKicker2, form.featureKicker3, form.featureKicker4};
    QLabel* titles[] = {form.featureTitle1, form.featureTitle2, form.featureTitle3, form.featureTitle4};
    QLabel* descriptions[] = {form.featureDescription1, form.featureDescription2,
                              form.featureDescription3, form.featureDescription4};
    QLabel* results[] = {form.featureResult1, form.featureResult2, form.featureResult3, form.featureResult4};
    QLabel* arrows[] = {form.featureArrow1, form.featureArrow2, form.featureArrow3, form.featureArrow4};
    for (int i = 0; i < 4; ++i) {
        QFrame* card = featureCards[i];
        card->setObjectName("cardHot");
        card->setCursor(Qt::PointingHandCursor);
        card->setFocusPolicy(Qt::StrongFocus);
        card->setAccessibleName(titles[i]->text());
        card->setProperty("accessibleNameSourceKey", titles[i]->text());
        card->installEventFilter(this);
        for (QWidget* child : card->findChildren<QWidget*>()) {
            child->setCursor(Qt::PointingHandCursor);
            child->installEventFilter(this);
        }
        kickers[i]->setObjectName("cardKicker");
        kickers[i]->setWordWrap(true);
        kickers[i]->setMinimumWidth(0);
        kickers[i]->setToolTip(kickers[i]->text());
        titles[i]->setObjectName("cardTitle");
        descriptions[i]->setObjectName("cardText");
        results[i]->setObjectName("cardResult");
        results[i]->setProperty("dashboardElide", true);
        auto* previewIcon = new PreviewIcon(kCards[i].kind);
        previewIcon->setCursor(Qt::PointingHandCursor);
        previewIcon->installEventFilter(this);
        previewLayouts[i]->addWidget(previewIcon, 0, Qt::AlignTop);
        arrows[i]->setPixmap(Icons::pixmap("arrow-up-right", ThemeManager::instance().theme().amber, 14));
        m_featuredCards << card;
        m_results << results[i];
    }
    cols.center->addWidget(dashboardCenter, 1);

    // --- browse all experiments
    auto* experimentMenu = new QMenu(m_browseExperiments);
    experimentMenu->setObjectName("allExperimentsMenu");
    for (int i = 0; i < 12; ++i) {
        const ExperimentLink& experiment = kAllExperiments[i];
        const Theme& theme = ThemeManager::instance().theme();
        QAction* action = experimentMenu->addAction(
            Icons::get(experiment.icon, theme.text, theme.amber, 18),
            QString("%1 · %2").arg(i + 1, 2, 10, QChar('0')).arg(QString::fromUtf8(experiment.title)));
        action->setToolTip(QString::fromUtf8(experiment.description));
        const int page = experiment.page;
        connect(action, &QAction::triggered, this, [this, page] { emit openPageRequested(page < 0 ? m_sphericalRefractionPage : page); });
    }
    m_browseExperiments->setMenu(experimentMenu);
    connect(&ThemeManager::instance(), &ThemeManager::themeChanged, this, [experimentMenu] {
        const Theme& theme = ThemeManager::instance().theme();
        const auto actions = experimentMenu->actions();
        for (int i = 0; i < 12; ++i) {
            const ExperimentLink& experiment = kAllExperiments[i];
            actions[i]->setIcon(Icons::get(experiment.icon, theme.text, theme.amber, 18));
        }
    });

    // ===================================================================== right: Designer-defined notebook and run-comparison panels
    auto* dashboardTools = new QWidget;
    Ui::DashboardTools toolsForm;
    toolsForm.setupUi(dashboardTools);
    toolsForm.toolsColumnLayout->setStretch(0, 0);
    toolsForm.toolsColumnLayout->setStretch(1, 1);
    toolsForm.notebookPanel->setFixedHeight(ThemeManager::scaled(200));
    toolsForm.notebookPanel->setObjectName("panel");
    toolsForm.notebookHeader->setObjectName("panelHeader");
    toolsForm.notebookBody->setObjectName("panelBody");
    toolsForm.notebookTitle->setObjectName("panelTitle");
    toolsForm.notebookMeta->setObjectName("panelMeta");
    toolsForm.notebookBlurb->setObjectName("cardText");
    toolsForm.openNotesButton->setObjectName("secondary");
    toolsForm.exportDataButton->setObjectName("primary");
    m_lastSaved = toolsForm.lastSavedLabel;
    m_lastSaved->setObjectName("hint");
    // The label ends with the session file path, which must never be rewritten by the language
    // walk. Its one interface sentence is translated in refreshLastSaved() instead.
    LanguageManager::setUserContent(m_lastSaved);
    connect(&LanguageManager::instance(), &LanguageManager::languageChanged, this, &DashboardPage::refreshLastSaved);

    toolsForm.comparisonPanel->setObjectName("panel");
    toolsForm.comparisonHeader->setObjectName("panelHeader");
    toolsForm.comparisonBody->setObjectName("panelBody");
    toolsForm.comparisonTitle->setObjectName("panelTitle");
    toolsForm.comparisonMeta->setObjectName("panelMeta");
    toolsForm.experimentFilterLabel->setObjectName("caption");
    toolsForm.runSelectionHint->setObjectName("caption");
    m_comparisonFilter = toolsForm.comparisonFilter;
    m_comparisonFilter->addItem("All experiments", "");
    m_runListLayout = toolsForm.runListLayout;
    m_runListLayout->addStretch();
    m_comparisonChart = new LineChart;
    m_comparisonChart->setObjectName("runComparisonChart");
    m_comparisonChart->setMinimumHeight(180);
    toolsForm.comparisonChartLayout->addWidget(m_comparisonChart, 1);
    cols.right->addWidget(dashboardTools, 1);

    // ===================================================================== connections
    connect(m_comparisonFilter, &QComboBox::currentIndexChanged, this, &DashboardPage::refreshComparison);
    connect(toolsForm.openNotesButton, &QPushButton::clicked, this, [this] { emit openPageRequested(m_notesPage); });
    connect(toolsForm.exportDataButton, &QPushButton::clicked, this, [this] { emit openPageRequested(m_exportPage); });
    // "Clear all" and "Delete selected" both destroy saved runs with no undo, so both ask first. The
    // question is a bar inside the panel rather than a modal dialog: it cannot be dismissed by accident,
    // it does not cover the row being deleted, and a keyboard user keeps their place.
    m_confirm = new QFrame(activityForm.panelBody);
    m_confirm->setObjectName("confirmBar");
    m_confirm->setVisible(false);
    auto* confirmLayout = new QVBoxLayout(m_confirm);
    confirmLayout->setContentsMargins(0, 0, 0, 0);
    confirmLayout->setSpacing(6);
    m_confirmText = new QLabel(m_confirm);
    m_confirmText->setObjectName("caption");
    m_confirmText->setMinimumWidth(0);
    m_confirmText->setWordWrap(true);
    confirmLayout->addWidget(m_confirmText);

    // Keep the prompt and its controls on separate, layout-managed rows. The old single HBox forced
    // a wrapped warning to compete with two buttons in the narrow activity column, especially in RTL.
    auto* confirmActions = new QWidget(m_confirm);
    confirmActions->setObjectName("confirmActionRow");
    auto* confirmActionLayout = new QHBoxLayout(confirmActions);
    confirmActionLayout->setContentsMargins(0, 0, 0, 0);
    confirmActionLayout->setSpacing(6);
    m_confirmYes = new QPushButton(confirmActions);
    m_confirmYes->setObjectName("confirmDelete");
    m_confirmYes->setProperty("destructive", true);
    m_confirmNo = new QPushButton(confirmActions);
    m_confirmNo->setObjectName("confirmCancel");
    confirmActionLayout->addStretch(1);
    confirmActionLayout->addWidget(m_confirmYes);
    confirmActionLayout->addWidget(m_confirmNo);
    confirmLayout->addWidget(confirmActions);
    if (auto* body = qobject_cast<QVBoxLayout*>(activityForm.panelBody->layout())) body->addWidget(m_confirm);
    connect(m_confirmNo, &QPushButton::clicked, this, &DashboardPage::hideConfirm);
    connect(m_confirmYes, &QPushButton::clicked, this, [this] {
        auto action = std::move(m_pendingAction);
        hideConfirm();
        if (action) action();
    });

    connect(m_deleteRun, &QPushButton::clicked, this, &DashboardPage::deleteSelectedRun);
    connect(m_clearLog, &QPushButton::clicked, this, &DashboardPage::clearAllRuns);
    connect(ctx, &AppContext::snapshotChanged, this, &DashboardPage::refresh);
    connect(ctx, &AppContext::snapshotChanged, this, &DashboardPage::refreshComparison);
    connect(ctx, &AppContext::runsChanged, this, &DashboardPage::refresh);
    connect(ctx, &AppContext::runsChanged, this, &DashboardPage::refreshComparison);
    connect(ctx, &AppContext::notesSaved, this, &DashboardPage::refresh);
    connect(&ThemeManager::instance(), &ThemeManager::themeChanged, this, &DashboardPage::refresh);
    refresh();
    refreshComparison();
}

// ======================================================================== activity log
void DashboardPage::refreshLog() {
    // clear existing rows (keep the stretch)
    while (m_logLayout->count() > 1) {
        auto* item = m_logLayout->takeAt(0);
        if (item->widget()) delete item->widget();
        delete item;
    }

    const auto recent = m_ctx->log.recent(10);
    m_selectedRunId = -1;

    if (recent.empty()) {
        auto* empty = new QLabel("No activity yet — press Calculate & Simulate");
        empty->setObjectName("hint");
        empty->setAlignment(Qt::AlignHCenter);
        empty->setWordWrap(true);
        m_logLayout->insertWidget(m_logLayout->count() - 1, empty);
        m_deleteRun->setEnabled(false);
        return;
    }

    for (const RunRecord& r : recent) {
        auto* row = new LogRow;
        const QString label = QString::fromStdString(SessionLog::runLabel(r.id));
        row->setRun(label);
        row->setRunId(label);
        row->setExperiment(QString::fromStdString(r.description));
        row->setResult(QString::fromStdString(r.result));
        row->setValid(r.valid);

        row->setProperty("runId", r.id);
        // clicks are handled by the event filter installed on the DashboardPage
        row->installEventFilter(this);

        m_logLayout->insertWidget(m_logLayout->count() - 1, row);
    }

    m_deleteRun->setEnabled(m_selectedRunId >= 0);
}

bool DashboardPage::eventFilter(QObject* obj, QEvent* event) {
    if (event->type() == QEvent::Resize) {
        if (auto* label = qobject_cast<QLabel*>(obj); label && label->property("dashboardElide").toBool()) {
            const QString fullText = label->property("dashboardFullText").toString();
            label->setText(QFontMetrics(label->font()).elidedText(
                fullText, Qt::ElideRight, std::max(0, label->contentsRect().width())));
        }
    }
    if (event->type() == QEvent::KeyPress) {
        const auto* key = static_cast<QKeyEvent*>(event);
        if (!key->isAutoRepeat() && (key->key() == Qt::Key_Return || key->key() == Qt::Key_Enter || key->key() == Qt::Key_Space)) {
            for (int i = 0; i < m_featuredCards.size(); ++i) {
                if (obj == m_featuredCards[i]) {
                    emit openPageRequested(kCards[i].page);
                    return true;
                }
            }
        }
    }
    if (event->type() == QEvent::MouseButtonRelease) {
        auto* widget = qobject_cast<QWidget*>(obj);
        auto* mouse = static_cast<QMouseEvent*>(event);
        if (widget && mouse->button() == Qt::LeftButton) {
            for (int i = 0; i < m_featuredCards.size(); ++i) {
                QFrame* card = m_featuredCards[i];
                if (widget == card || card->isAncestorOf(widget)) {
                    const QPoint local = card->mapFromGlobal(mouse->globalPosition().toPoint());
                    if (card->rect().contains(local)) emit openPageRequested(kCards[i].page);
                    return true;
                }
            }
        }
    }
    if (event->type() == QEvent::MouseButtonPress) {
        if (auto* row = qobject_cast<LogRow*>(obj)) {
            const int id = row->property("runId").toInt();
            m_selectedRunId = id;
            m_deleteRun->setEnabled(id >= 0);
            hideConfirm();   // the question names the previously selected run, so it no longer applies
            // highlight selected row
            for (int i = 0; i < m_logLayout->count() - 1; ++i) {
                if (auto* w = m_logLayout->itemAt(i)->widget()) {
                    w->setProperty("selected", w == row);
                    w->style()->unpolish(w);
                    w->style()->polish(w);
                    w->update();
                }
            }
            // reopen the experiment page by matching the run's experiment name
            for (const RunRecord& r : m_ctx->log.runs()) {
                if (r.id == id) {
                    // find the page index for this experiment
                    const int page = pageForExperiment(r.experiment);
                    if (page >= 0) emit openPageRequested(page);
                    break;
                }
            }
            return true;
        }
    }
    return QWidget::eventFilter(obj, event);
}

int DashboardPage::pageForExperiment(const std::string& name) const {
    static const struct { const char* name; int page; } map[] = {
        {"Refraction & TIR", 1}, {"Lenses & Mirrors", 2}, {"Prisms", 3},
        {"Wave Interference", 4}, {"Polarization", 5}, {"Single-Slit Diffraction", 6},
        {"Diffraction Grating", 7}, {"Thin-Film Interference", 8}, {"Michelson Interferometry", 9},
        {"Newton's Rings", 10}, {"Thick Lens & Aberration", 11}};
    if (name == "Spherical Surface Refraction") return m_sphericalRefractionPage;
    for (const auto& m : map)
        if (m.name == name) return m.page;
    return -1;
}

// ======================================================================== refresh (metrics + cards)
void DashboardPage::refresh() {
    // The question is about the data as it was when it was asked. If the log changed under it, drop it.
    hideConfirm();
    m_savedValue->setText(QString::number(m_ctx->log.savedCalculations()).rightJustified(2, '0'));

    int series = 0;
    for (int i = 0; i < 4; ++i) {
        const Snapshot* snap = m_ctx->log.snapshot(kCards[i].experiment);
        const QString headline = snap ? QString::fromStdString(snap->headline) : QStringLiteral("—");
        m_results[i]->setProperty("dashboardFullText", headline);
        m_results[i]->setToolTip(headline);
        m_results[i]->setText(QFontMetrics(m_results[i]->font()).elidedText(
            headline, Qt::ElideRight, std::max(0, m_results[i]->contentsRect().width())));
        if (snap && !snap->series.rows.empty()) ++series;
    }
    m_seriesValue->setText(QString::number(series).rightJustified(2, '0'));

    refreshLog();

    refreshLastSaved();
}

void DashboardPage::refreshLastSaved() {
    if (!m_lastSaved) return;
    const QString when = m_ctx->lastSavedTime();
    m_lastSaved->setText((when == "restored" ? LanguageManager::instance().text("Session restored") : QString(" ") + when) +
                         QString(" ") + m_ctx->sessionFile);
}

void DashboardPage::deleteSelectedRun() {
    if (m_selectedRunId <= 0) return;
    const int id = m_selectedRunId;
    askToDelete("Delete the selected run? This cannot be undone.", "Delete selected", [this, id] {
        if (m_ctx->deleteRun(id)) {
            m_selectedRunId = -1;
            refresh();
        }
    });
}

void DashboardPage::clearAllRuns() {
    if (m_ctx->log.runs().empty()) return;
    askToDelete("Delete every saved run? This cannot be undone.", "Clear all", [this] {
        // delete from newest to oldest so indices stay valid
        auto runs = m_ctx->log.runs();
        std::sort(runs.begin(), runs.end(), [](const RunRecord& a, const RunRecord& b) {
            return a.id > b.id;
        });
        for (const auto& r : runs)
            m_ctx->deleteRun(r.id);
        m_selectedRunId = -1;
        refresh();
    });
}

void DashboardPage::askToDelete(const QString& question, const QString& actionLabel, std::function<void()> action) {
    if (!m_confirm) {   // a dashboard built without the activity panel still deletes, it just cannot ask
        action();
        return;
    }
    LanguageManager& language = LanguageManager::instance();
    m_confirmText->setText(language.text(question));
    m_confirmYes->setText(language.text(actionLabel));
    m_confirmNo->setText(language.text("Cancel"));
    m_pendingAction = std::move(action);
    m_confirm->setVisible(true);
    m_confirmYes->setFocus(Qt::OtherFocusReason);   // the keyboard lands on the answer, not on nothing
}

void DashboardPage::hideConfirm() {
    m_pendingAction = nullptr;
    if (m_confirm) m_confirm->setVisible(false);
}

// ======================================================================== run comparison chart
ChartSeries DashboardPage::seriesToChart(const DataSeries& s, const QColor& color) const {
    ChartSeries cs;
    cs.color = color;
    cs.line = true;
    cs.markers = true;
    if (s.headers.size() < 2 || s.rows.empty()) return cs;

    // Plot column 1 (Y) against column 0 (X), skipping NaN and non-finite rows.
    for (const auto& row : s.rows) {
        if (row.size() < 2) continue;
        double x = row[0], y = row[1];
        if (!std::isfinite(x) || !std::isfinite(y)) continue;
        cs.points.append(QPointF(x, y));
    }
    // Sort by X for clean line drawing.
    std::sort(cs.points.begin(), cs.points.end(),
              [](const QPointF& a, const QPointF& b) { return a.x() < b.x(); });
    return cs;
}

void DashboardPage::refreshComparison() {
    for (auto it = m_runCheckboxes.cbegin(); it != m_runCheckboxes.cend(); ++it)
        if (it.value()) m_runSelections.insert(it.key(), it.value()->isChecked());
    const QString previousFilter = m_comparisonFilter->currentData().toString();

    // Remove each checkbox from the layout before deleting it; deleting from both
    // the map and layout would leave stale layout items (and risk a double delete).
    while (m_runListLayout->count() > 1) {
        auto* item = m_runListLayout->takeAt(0);
        if (QWidget* widget = item->widget()) delete widget;
        delete item;
    }
    m_runCheckboxes.clear();

    const auto runs = m_ctx->log.runs();
    std::set<int> currentRunIds;
    for (const auto& run : runs) currentRunIds.insert(run.id);
    for (auto it = m_runSelections.begin(); it != m_runSelections.end();) {
        if (!currentRunIds.contains(it.key())) it = m_runSelections.erase(it);
        else ++it;
    }

    // Rebuild the experiment filter dropdown (keep "All experiments").
    m_comparisonFilter->blockSignals(true);
    while (m_comparisonFilter->count() > 1) m_comparisonFilter->removeItem(1);
    std::set<std::string> experiments;
    for (const auto& r : runs) experiments.insert(r.experiment);
    for (const auto& e : experiments)
        m_comparisonFilter->addItem(QString::fromUtf8(e.c_str()), QString::fromUtf8(e.c_str()));
    if (!previousFilter.isEmpty()) {
        const int previousIndex = m_comparisonFilter->findData(previousFilter);
        if (previousIndex >= 0) m_comparisonFilter->setCurrentIndex(previousIndex);
    }
    m_comparisonFilter->blockSignals(false);
    const QString filter = m_comparisonFilter->currentData().toString();

    // Filter runs.
    std::vector<const RunRecord*> filtered;
    for (const auto& r : runs) {
        if (!filter.isEmpty() && QString::fromUtf8(r.experiment.c_str()) != filter) continue;
        // Only show runs that have a data series with at least 2 columns and rows.
        if (r.series.headers.size() < 2 || r.series.rows.empty()) continue;
        filtered.push_back(&r);
    }
    // Newest first.
    std::sort(filtered.begin(), filtered.end(),
              [](const RunRecord* a, const RunRecord* b) { return a->id > b->id; });

    const Theme& t = ThemeManager::instance().theme();
    const QColor palette[] = {t.canvasAmber, t.canvasLime, t.canvasBlue, t.canvasSage, t.canvasText, t.text, t.errorText};
    int colorIdx = 0;

    QList<ChartSeries> chartSeries;
    QStringList legendItems;

    for (const auto* r : filtered) {
        auto* cb = new QCheckBox;
        const QString label = QString("%1 · %2")
                                  .arg(QString::fromStdString(SessionLog::runLabel(r->id)))
                                  .arg(QString::fromStdString(r->description));
        cb->setText(QFontMetrics(cb->font()).elidedText(label, Qt::ElideRight, 240));
        cb->setToolTip(label);
        cb->setChecked(m_runSelections.value(r->id, true));
        m_runSelections.insert(r->id, cb->isChecked());
        cb->setProperty("runId", r->id);
        connect(cb, &QCheckBox::toggled, this, [this] {
            // Defer rebuilding so a checkbox is never destroyed inside its own toggled signal.
            QTimer::singleShot(0, this, &DashboardPage::refreshComparison);
        });
        m_runListLayout->insertWidget(m_runListLayout->count() - 1, cb);
        m_runCheckboxes.insert(r->id, cb);

        if (!cb->isChecked()) continue;

        QColor color = palette[colorIdx % (sizeof(palette) / sizeof(palette[0]))];
        ++colorIdx;

        ChartSeries cs = seriesToChart(r->series, color);
        if (!cs.points.empty()) {
            chartSeries.append(cs);
            legendItems.append(QString::fromUtf8(SessionLog::runLabel(r->id)) + " · " +
                               QString::fromUtf8(r->description));
        }
    }

    // Set up chart axes from the first usable series.
    if (!chartSeries.empty()) {
        double xMin = chartSeries.first().points.first().x();
        double xMax = chartSeries.first().points.first().x();
        double yMin = chartSeries.first().points.first().y();
        double yMax = chartSeries.first().points.first().y();
        for (const auto& cs : chartSeries) {
            for (const auto& pt : cs.points) {
                xMin = std::min(xMin, pt.x());
                xMax = std::max(xMax, pt.x());
                yMin = std::min(yMin, pt.y());
                yMax = std::max(yMax, pt.y());
            }
        }
        const double xPad = (xMax - xMin) * 0.05;
        const double yPad = (yMax - yMin) * 0.05;
        const double yAxisMin = std::max(0.0, yMin - yPad);
        const double yAxisMax = std::max(yAxisMin + 1.0, yMax + yPad);
        // The comparison chart sits in a narrow sidebar; fewer, shorter ticks stay legible there.
        m_comparisonChart->setAxes(xMin - xPad, xMax + xPad, 3, 1,
                                   QString::fromUtf8(filtered.front()->series.headers[0]),
                                   yAxisMin, yAxisMax, 3, 1,
                                   QString::fromUtf8(filtered.front()->series.headers[1]));
    } else {
        m_comparisonChart->setAxes(0, 1, 4, 2, "X", 0, 1, 4, 2, "Y");
    }

    m_comparisonChart->setSeries(chartSeries);
    m_comparisonChart->setLegend(legendItems, "Runs overlaid · column 1 vs column 0");
}

} // namespace phy104

#include "DashboardPage.moc"