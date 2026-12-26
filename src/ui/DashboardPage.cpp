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
#include <QBoxLayout>
#include <QEvent>
#include <QFrame>
#include <QFontMetrics>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QMouseEvent>
#include <QPushButton>
#include <QResizeEvent>
#include <QScrollArea>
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
constexpr int kExperimentCount = 12;
const ExperimentLink kAllExperiments[kExperimentCount] = {
    {"Refraction & TIR", "Snell's law, critical angle and total internal reflection.", "split", 1},
    {"Lenses & Mirrors", "Thin lenses, mirrors and principal-ray imaging.", "focus", 2},
    {"Prisms", "Minimum deviation, index and dispersion.", "triangle", 3},
    {"Wave Interference (Double-Slit)", "Young's double slit, fringe spacing and intensity.", "waves", 4},
    {"Malus' law", "Three polarizers: vary the middle axis θ₂ and analyzer axis θ to explore Malus' law.", "contrast", 5},
    {"Brewster angle", "Explore s- and p-polarized Fresnel reflection; vary incidence around the Brewster reference θB.", "contrast", 6},
    {"Single-Slit Diffraction", "First minimum, screen geometry and two-slit envelope.", "slit", 7},
    {"Diffraction Grating", "Orders, resolving power and free spectral range.", "align-justify", 8},
    {"Thin-Film Interference", "Reflection, transmission and visible film colours.", "layers", 9},
    {"Michelson Interferometry", "Fringes, mirror motion and wavelength.", "git-merge", 10},
    {"Newton's Rings", "Ring radii, contact and wavelength.", "circle-dot", 11},
    {"Thick Lens & Aberration", "Principal planes, focal lengths and spherical aberration.", "aperture", 12}};

/// One row of the activity history: run number, experiment, result and validity status.
class LogRow : public QFrame {
    Q_OBJECT
public:
    explicit LogRow(QWidget* parent = nullptr) : QFrame(parent) {
        setObjectName("logRow");
        setCursor(Qt::PointingHandCursor);
        auto* rowLayout = new QVBoxLayout(this);
        rowLayout->setContentsMargins(
            ThemeManager::space(UiSpace::Comfortable), ThemeManager::space(UiSpace::Compact),
            ThemeManager::space(UiSpace::Comfortable), ThemeManager::space(UiSpace::Compact));
        rowLayout->setSpacing(ThemeManager::space(UiSpace::Micro));

        auto* header = new QHBoxLayout;
        header->setContentsMargins(
            0, 0,
            0, 0);
        header->setSpacing(ThemeManager::space(UiSpace::Standard));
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

    // Replace the experiment-page three-column host with a scrollable, full-width dashboard.
    // The earlier fixed sidebars squeezed the experiment cards and the run-comparison chart at
    // normal laptop widths; the activity feed and tools now share a flexible lower workspace.
    if (QWidget* oldColumns = findChild<QWidget*>(QStringLiteral("threeColumnsHost"))) {
        content()->removeWidget(oldColumns);
        delete oldColumns;
    }

    auto* dashboardScroll = new QScrollArea;
    dashboardScroll->setObjectName(QStringLiteral("dashboardScrollArea"));
    dashboardScroll->setFrameShape(QFrame::NoFrame);
    dashboardScroll->setWidgetResizable(true);
    dashboardScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    dashboardScroll->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    dashboardScroll->setFocusPolicy(Qt::NoFocus);   // not a tab stop: ancestor stops repeat in the tab cycle (see appNavScroll in MainWindow)

    auto* dashboardBody = new QWidget;
    dashboardBody->setObjectName(QStringLiteral("dashboardBody"));
    dashboardBody->setMinimumWidth(0);
    dashboardBody->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    auto* dashboardLayout = new QVBoxLayout(dashboardBody);
    dashboardLayout->setContentsMargins(
        0, 0,
        0, 0);
    dashboardLayout->setSpacing(ThemeManager::space(UiSpace::CardGap));
    dashboardScroll->setWidget(dashboardBody);
    content()->addWidget(dashboardScroll, 1);

    // ===================================================================== overview + featured experiments
    auto* dashboardCenter = new QWidget;
    Ui::DashboardPage form;
    form.setupUi(dashboardCenter);
    dashboardCenter->setObjectName(QStringLiteral("dashboardCenter"));
    dashboardCenter->setMinimumWidth(0);
    dashboardCenter->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    if (auto* centerLayout = qobject_cast<QVBoxLayout*>(dashboardCenter->layout())) {
        centerLayout->setSpacing(ThemeManager::space(UiSpace::Section));
        centerLayout->setStretch(0, 0);       // session metrics
        centerLayout->setStretch(1, 0);       // section title + Browse all
        centerLayout->setStretch(2, 0);       // featured experiment cards
    }

    m_savedValue = form.savedValue;
    m_seriesValue = form.seriesValue;
    // Keep the stable name used by interaction tests and external page integrations.
    form.experimentCount->setObjectName(QStringLiteral("experimentCount"));
    m_browseExperiments = form.browseExperiments;
    form.featuredExperimentsTitle->setObjectName(QStringLiteral("dashboardSectionTitle"));

    QFrame* metricCards[] = {form.metricExperimentsCard, form.savedMetricCard, form.seriesMetricCard};
    QLabel* metricValues[] = {form.experimentCount, form.savedValue, form.seriesValue};
    QLabel* metricTitles[] = {form.experimentsMetricTitle, form.savedMetricTitle, form.seriesMetricTitle};
    QLabel* metricDescriptions[] = {form.experimentsMetricDescription, form.savedMetricDescription,
                                    form.seriesMetricDescription};
    for (QFrame* card : metricCards) {
        card->setObjectName(QStringLiteral("card"));
        card->setMinimumHeight(ThemeManager::scaled(72));
        card->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    }
    for (QLabel* value : metricValues) {
        value->setProperty("dashboardMetricValue", true);
        value->setAlignment(Qt::AlignCenter);
        value->setMinimumWidth(ThemeManager::scaled(36));
        value->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
    }
    for (QLabel* label : metricTitles) {
        label->setObjectName(QStringLiteral("metricTitle"));
        label->setWordWrap(true);
        label->setMinimumWidth(0);
        label->setToolTip(label->text());
    }
    for (QLabel* label : metricDescriptions) {
        label->setObjectName(QStringLiteral("metricText"));
        label->setWordWrap(true);
        label->setMinimumWidth(0);
        label->setToolTip(label->text());
    }

    m_featuredGrid = form.featuredGridLayout;
    m_featuredGrid->setContentsMargins(
        0, 0,
        0, 0);
    m_featuredGrid->setHorizontalSpacing(ThemeManager::space(UiSpace::Section));
    m_featuredGrid->setVerticalSpacing(ThemeManager::space(UiSpace::Section));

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
        card->setObjectName(QStringLiteral("cardHot"));
        card->setMinimumWidth(0);
        card->setMinimumHeight(ThemeManager::scaled(182));
        card->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        card->setCursor(Qt::PointingHandCursor);
        card->setFocusPolicy(Qt::StrongFocus);
        card->setAccessibleName(titles[i]->text());
        card->setAccessibleDescription(descriptions[i]->text());
        card->setProperty("accessibleNameSourceKey", titles[i]->text());
        card->installEventFilter(this);
        for (QWidget* child : card->findChildren<QWidget*>()) {
            child->setCursor(Qt::PointingHandCursor);
            child->installEventFilter(this);
        }
        if (auto* cardLayout = qobject_cast<QHBoxLayout*>(card->layout())) {
            cardLayout->setContentsMargins(
                ThemeManager::space(UiSpace::Section), ThemeManager::space(UiSpace::Section),
                ThemeManager::space(UiSpace::Section), ThemeManager::space(UiSpace::Section));
            cardLayout->setSpacing(ThemeManager::space(UiSpace::Comfortable));
        }
        kickers[i]->setObjectName(QStringLiteral("cardKicker"));
        kickers[i]->setWordWrap(true);
        kickers[i]->setMinimumWidth(0);
        kickers[i]->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Minimum);
        kickers[i]->setToolTip(kickers[i]->text());
        titles[i]->setObjectName(QStringLiteral("cardTitle"));
        titles[i]->setWordWrap(true);
        titles[i]->setMinimumWidth(0);
        titles[i]->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Minimum);
        titles[i]->setToolTip(titles[i]->text());
        descriptions[i]->setObjectName(QStringLiteral("cardText"));
        descriptions[i]->setWordWrap(true);
        descriptions[i]->setMinimumWidth(0);
        descriptions[i]->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Minimum);
        descriptions[i]->setToolTip(descriptions[i]->text());
        results[i]->setObjectName(QStringLiteral("cardResult"));
        results[i]->setProperty("dashboardElide", true);

        QWidget* previewSlot = previewLayouts[i]->parentWidget();
        previewSlot->setMinimumWidth(ThemeManager::scaled(62));
        previewSlot->setMaximumWidth(ThemeManager::scaled(96));
        auto* previewIcon = new PreviewIcon(kCards[i].kind);
        previewIcon->setFixedSize(ThemeManager::scaled(88), ThemeManager::scaled(90));
        previewIcon->setCursor(Qt::PointingHandCursor);
        previewIcon->installEventFilter(this);
        previewLayouts[i]->addWidget(previewIcon, 0, Qt::AlignTop);
        arrows[i]->setPixmap(Icons::pixmap("arrow-up-right", ThemeManager::instance().theme().amber, 14));
        m_featuredCards << card;
        m_results << results[i];
    }
    dashboardLayout->addWidget(dashboardCenter);

    // ===================================================================== activity history + session tools
    auto* sessionWorkspace = new QWidget;
    sessionWorkspace->setObjectName(QStringLiteral("dashboardSessionWorkspace"));
    sessionWorkspace->setMinimumWidth(0);
    sessionWorkspace->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    auto* sessionLayout = new QHBoxLayout(sessionWorkspace);
    sessionLayout->setObjectName(QStringLiteral("dashboardSessionLayout"));
    sessionLayout->setContentsMargins(
        0, 0,
        0, 0);
    sessionLayout->setSpacing(ThemeManager::space(UiSpace::CardGap));
    // QBoxLayout mirrors its horizontal order in RTL; in compact windows, stack the two panels
    // instead of squeezing the run list and comparison chart into narrow columns.
    m_sessionLayout = sessionLayout;

    auto* activityColumn = new QWidget;
    activityColumn->setObjectName(QStringLiteral("dashboardActivityColumn"));
    activityColumn->setMinimumWidth(0);
    activityColumn->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    auto* activityColumnLayout = new QVBoxLayout(activityColumn);
    activityColumnLayout->setContentsMargins(
        0, 0,
        0, 0);
    activityColumnLayout->setSpacing(0);

    auto* logPanel = new QFrame;
    Ui::DashboardActivity activityForm;
    activityForm.setupUi(logPanel);
    activityForm.activityLogScroll->setFocusPolicy(Qt::NoFocus);
    activityForm.panelHeader->setMinimumHeight(ThemeManager::scaled(44));
    activityForm.headerLayout->setContentsMargins(
        ThemeManager::space(UiSpace::PanelInset), ThemeManager::space(UiSpace::Compact),
        ThemeManager::space(UiSpace::PanelInset), ThemeManager::space(UiSpace::Compact));
    activityForm.headerLayout->setSpacing(ThemeManager::space(UiSpace::Standard));
    activityForm.bodyLayout->setContentsMargins(
        ThemeManager::space(UiSpace::PanelInset), ThemeManager::space(UiSpace::PanelInset),
        ThemeManager::space(UiSpace::PanelInset), ThemeManager::space(UiSpace::PanelInset));
    activityForm.bodyLayout->setSpacing(ThemeManager::space(UiSpace::Comfortable));
    activityForm.confirmLayout->setSpacing(ThemeManager::space(UiSpace::Compact));
    activityForm.confirmActionLayout->setSpacing(ThemeManager::space(UiSpace::Compact));
    activityForm.logButtonsLayout->setSpacing(ThemeManager::space(UiSpace::Compact));
    activityForm.activityLogLayout->setSpacing(ThemeManager::space(UiSpace::Micro));
    logPanel->setObjectName(QStringLiteral("panel"));
    activityForm.panelTitle->setObjectName(QStringLiteral("panelTitle"));
    activityForm.activitySessionMeta->setObjectName(QStringLiteral("panelMeta"));
    activityForm.activityHint->setObjectName(QStringLiteral("caption"));
    m_sessionMeta = activityForm.activitySessionMeta;
    m_sessionMeta->setText(
        QStringLiteral(" ") + QString::number(ctx->log.sessionNumber()).rightJustified(2, QLatin1Char('0')));
    m_logLayout = activityForm.activityLogLayout;
    m_logLayout->addStretch();
    m_deleteRun = activityForm.deleteRunButton;
    m_deleteRun->setObjectName(QStringLiteral("secondary"));
    m_clearLog = activityForm.clearLogButton;
    m_clearLog->setObjectName(QStringLiteral("flat"));
    m_newSession = activityForm.newSessionButton;
    m_newSession->setObjectName(QStringLiteral("flat"));
    m_activityColumn = activityColumn;
    activityColumnLayout->addWidget(logPanel, 1);

    auto* dashboardTools = new QWidget;
    dashboardTools->setObjectName(QStringLiteral("dashboardTools"));
    dashboardTools->setMinimumWidth(0);
    dashboardTools->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    Ui::DashboardTools toolsForm;
    toolsForm.setupUi(dashboardTools);
    toolsForm.toolsColumnLayout->setSpacing(ThemeManager::space(UiSpace::Comfortable));
    toolsForm.notebookHeader->setMinimumHeight(ThemeManager::scaled(44));
    toolsForm.notebookHeaderLayout->setContentsMargins(
        ThemeManager::space(UiSpace::PanelInset), ThemeManager::space(UiSpace::Compact),
        ThemeManager::space(UiSpace::PanelInset), ThemeManager::space(UiSpace::Compact));
    toolsForm.notebookHeaderLayout->setSpacing(ThemeManager::space(UiSpace::Standard));
    toolsForm.notebookBodyLayout->setContentsMargins(
        ThemeManager::space(UiSpace::PanelInset), ThemeManager::space(UiSpace::CardGap),
        ThemeManager::space(UiSpace::PanelInset), ThemeManager::space(UiSpace::CardGap));
    toolsForm.notebookBodyLayout->setSpacing(ThemeManager::space(UiSpace::Comfortable));
    toolsForm.notebookButtonsLayout->setSpacing(ThemeManager::space(UiSpace::Standard));
    toolsForm.comparisonHeader->setMinimumHeight(ThemeManager::scaled(44));
    toolsForm.comparisonHeaderLayout->setContentsMargins(
        ThemeManager::space(UiSpace::PanelInset), ThemeManager::space(UiSpace::Compact),
        ThemeManager::space(UiSpace::PanelInset), ThemeManager::space(UiSpace::Compact));
    toolsForm.comparisonHeaderLayout->setSpacing(ThemeManager::space(UiSpace::Standard));
    toolsForm.comparisonBodyLayout->setSpacing(ThemeManager::space(UiSpace::Comfortable));
    toolsForm.comparisonBodyLayout->setContentsMargins(
        ThemeManager::space(UiSpace::Section), ThemeManager::space(UiSpace::Standard),
        ThemeManager::space(UiSpace::Section), ThemeManager::space(UiSpace::Section));
    toolsForm.comparisonControlsLayout->setSpacing(ThemeManager::space(UiSpace::Compact));
    toolsForm.runListScroll->setMaximumHeight(ThemeManager::scaled(150));
    toolsForm.runListScroll->setFocusPolicy(Qt::NoFocus);
    toolsForm.runListLayout->setSpacing(ThemeManager::space(UiSpace::Micro));
    toolsForm.comparisonChartHost->setMinimumSize(ThemeManager::scaled(220), ThemeManager::scaled(180));
    toolsForm.toolsColumnLayout->setStretch(0, 0);
    toolsForm.toolsColumnLayout->setStretch(1, 1);
    toolsForm.notebookPanel->setMinimumHeight(ThemeManager::scaled(150));
    toolsForm.notebookPanel->setMinimumWidth(0);
    toolsForm.notebookPanel->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    toolsForm.notebookPanel->setObjectName(QStringLiteral("panel"));
    toolsForm.notebookHeader->setObjectName(QStringLiteral("panelHeader"));
    toolsForm.notebookBody->setObjectName(QStringLiteral("panelBody"));
    toolsForm.notebookTitle->setObjectName(QStringLiteral("panelTitle"));
    toolsForm.notebookMeta->setObjectName(QStringLiteral("panelMeta"));
    toolsForm.notebookBlurb->setObjectName(QStringLiteral("cardText"));
    toolsForm.openNotesButton->setObjectName(QStringLiteral("secondary"));
    toolsForm.exportDataButton->setObjectName(QStringLiteral("primary"));
    m_lastSaved = toolsForm.lastSavedLabel;
    m_lastSaved->setObjectName(QStringLiteral("hint"));
    // The label ends with the session file path, which must never be rewritten by the language
    // walk. Its one interface sentence is translated in refreshLastSaved() instead.
    LanguageManager::setUserContent(m_lastSaved);
    connect(&LanguageManager::instance(), &LanguageManager::languageChanged,
            this, &DashboardPage::refreshLastSaved);

    toolsForm.comparisonPanel->setObjectName(QStringLiteral("panel"));
    toolsForm.comparisonHeader->setObjectName(QStringLiteral("panelHeader"));
    toolsForm.comparisonControls->setMinimumWidth(ThemeManager::scaled(170));
    toolsForm.comparisonTitle->setObjectName(QStringLiteral("panelTitle"));
    toolsForm.comparisonMeta->setObjectName(QStringLiteral("panelMeta"));
    toolsForm.experimentFilterLabel->setObjectName(QStringLiteral("caption"));
    toolsForm.runSelectionHint->setObjectName(QStringLiteral("caption"));
    m_comparisonFilter = toolsForm.comparisonFilter;
    m_comparisonFilter->addItem(QStringLiteral("All experiments"), QString());
    m_runListLayout = toolsForm.runListLayout;
    m_runListLayout->addStretch();
    m_comparisonChart = new LineChart;
    m_comparisonChart->setObjectName(QStringLiteral("runComparisonChart"));
    m_comparisonChart->setMinimumHeight(ThemeManager::scaled(180));
    toolsForm.comparisonChartLayout->addWidget(m_comparisonChart, 1);
    sessionLayout->addWidget(activityColumn, 1);
    sessionLayout->addWidget(dashboardTools, 2);
    dashboardLayout->addWidget(sessionWorkspace, 1);

    // --- browse all experiments
    auto* experimentMenu = new QMenu(m_browseExperiments);
    experimentMenu->setObjectName(QStringLiteral("allExperimentsMenu"));
    for (int i = 0; i < kExperimentCount; ++i) {
        const ExperimentLink& experiment = kAllExperiments[i];
        const Theme& theme = ThemeManager::instance().theme();
        QAction* action = experimentMenu->addAction(
            Icons::get(experiment.icon, theme.text, theme.amber, 18),
            QStringLiteral("%1 · %2").arg(i + 1, 2, 10, QLatin1Char('0')).arg(QString::fromUtf8(experiment.title)));
        action->setToolTip(QString::fromUtf8(experiment.description));
        const int page = experiment.page;
        connect(action, &QAction::triggered, this, [this, page] {
            emit openPageRequested(page);
        });
    }
    m_browseExperiments->setMenu(experimentMenu);
    connect(&ThemeManager::instance(), &ThemeManager::themeChanged, this, [experimentMenu] {
        const Theme& theme = ThemeManager::instance().theme();
        const auto actions = experimentMenu->actions();
        for (int i = 0; i < kExperimentCount; ++i) {
            const ExperimentLink& experiment = kAllExperiments[i];
            actions[i]->setIcon(Icons::get(experiment.icon, theme.text, theme.amber, 18));
        }
    });

    // ===================================================================== connections
    connect(m_comparisonFilter, &QComboBox::currentIndexChanged, this, &DashboardPage::refreshComparison);
    connect(toolsForm.openNotesButton, &QPushButton::clicked, this, [this] { emit openPageRequested(m_notesPage); });
    connect(toolsForm.exportDataButton, &QPushButton::clicked, this, [this] { emit openPageRequested(m_exportPage); });
    // "Clear all" and "Delete selected" both destroy saved runs with no undo, so both ask first.
    // The prompt is Designer-defined inside the panel; C++ only supplies its changing copy and behavior.
    m_confirm = activityForm.confirmBar;
    m_confirmText = activityForm.confirmText;
    m_confirmText->setObjectName(QStringLiteral("caption"));
    m_confirmText->setMinimumWidth(0);
    m_confirmYes = activityForm.confirmDelete;
    m_confirmYes->setProperty("destructive", true);
    m_confirmNo = activityForm.confirmCancel;
    connect(m_confirmNo, &QPushButton::clicked, this, &DashboardPage::hideConfirm);
    connect(m_confirmYes, &QPushButton::clicked, this, [this] {
        auto action = std::move(m_pendingAction);
        hideConfirm();
        if (action) action();
    });

    connect(m_deleteRun, &QPushButton::clicked, this, &DashboardPage::deleteSelectedRun);
    connect(m_clearLog, &QPushButton::clicked, this, &DashboardPage::clearAllRuns);
    // "New session" ends the whole session; the window flushes pending work first (it owns the
    // editors), then calls askNewSession(), so the confirmation really is the last step.
    connect(m_newSession, &QPushButton::clicked, this, [this] { emit newSessionRequested(); });
    connect(ctx, &AppContext::snapshotChanged, this, &DashboardPage::refresh);
    connect(ctx, &AppContext::snapshotChanged, this, &DashboardPage::refreshComparison);
    connect(ctx, &AppContext::runsChanged, this, &DashboardPage::refresh);
    connect(ctx, &AppContext::runsChanged, this, &DashboardPage::refreshComparison);
    connect(ctx, &AppContext::notesSaved, this, &DashboardPage::refresh);
    connect(&ThemeManager::instance(), &ThemeManager::themeChanged, this, [this] {
        refresh();
        updateFeaturedGrid();
        updateSessionLayout();
    });
    refresh();
    refreshComparison();
    updateFeaturedGrid();
    updateSessionLayout();
}

void DashboardPage::resizeEvent(QResizeEvent* event) {
    BasePage::resizeEvent(event);
    updateFeaturedGrid();
    updateSessionLayout();
}

void DashboardPage::updateSessionLayout() {
    if (!m_sessionLayout) return;
    const bool compact = width() < ThemeManager::scaled(960);
    const QBoxLayout::Direction direction = compact ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight;
    if (m_sessionLayout->direction() != direction) m_sessionLayout->setDirection(direction);
}

void DashboardPage::updateFeaturedGrid() {
    if (!m_featuredGrid || m_featuredCards.size() != 4) return;

    const int columns = width() >= ThemeManager::scaled(1160) ? 4 : 2;
    if (columns == m_featuredColumns && m_featuredGrid->count() == m_featuredCards.size()) return;

    while (QLayoutItem* item = m_featuredGrid->takeAt(0)) delete item;
    for (int i = 0; i < m_featuredCards.size(); ++i)
        m_featuredGrid->addWidget(m_featuredCards[i], i / columns, i % columns);
    for (int column = 0; column < 4; ++column)
        m_featuredGrid->setColumnStretch(column, column < columns ? 1 : 0);
    m_featuredGrid->setRowStretch(0, 0);
    m_featuredGrid->setRowStretch(1, 0);
    m_featuredColumns = columns;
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
    // The panel is the session's home, so it stays reachable while the session holds anything
    // worth ending — saved runs, notes, or Equation Lab equations — not only after a calculation.
    const bool hasSessionContent =
        !recent.empty() || !m_ctx->log.notes().empty() || !m_ctx->log.equations().empty();
    if (m_activityColumn) m_activityColumn->setVisible(hasSessionContent);

    if (recent.empty()) {
        m_deleteRun->setEnabled(false);
        m_clearLog->setEnabled(false);
        return;
    }
    m_clearLog->setEnabled(true);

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
        {"Wave Interference", 4}, {"Malus' law", 5}, {"Brewster angle", 6},
        {"Polarization", 5}, {"Polarization (Malus & Brewster)", 5},
        {"Single-Slit Diffraction", 7}, {"Diffraction Grating", 8},
        {"Thin-Film Interference", 9}, {"Michelson Interferometry", 10},
        {"Newton's Rings", 11}, {"Thick Lens & Aberration", 12}};
    for (const auto& m : map)
        if (m.name == name) return m.page;
    return -1;
}

// ======================================================================== refresh (metrics + cards)
void DashboardPage::refresh() {
    // The question is about the data as it was when it was asked. If the log changed under it, drop it.
    hideConfirm();
    m_savedValue->setText(QString::number(m_ctx->log.savedCalculations()).rightJustified(2, '0'));
    if (m_sessionMeta)
        m_sessionMeta->setText(QStringLiteral(" ") + QString::number(m_ctx->log.sessionNumber()).rightJustified(2, QLatin1Char('0')));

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

void DashboardPage::askNewSession() {
    askToDelete("Start a new session? Saved calculations, notes and equations in this session will be permanently deleted.",
                "Start new session", [this] { emit newSessionConfirmed(); });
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
        cb->setMinimumWidth(0);
        cb->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        const QString label = QString("%1 · %2")
                                  .arg(QString::fromStdString(SessionLog::runLabel(r->id)))
                                  .arg(QString::fromStdString(r->description));
        cb->setText(QFontMetrics(cb->font()).elidedText(
            label, Qt::ElideRight, ThemeManager::scaled(142)));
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
        // The comparison chart now shares the panel with its controls; concise ticks leave room for the legend.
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