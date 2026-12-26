// ============================================================================
// ملف التنفيذ الخاص بصفحات التجارب القائمة على النماذج (ModelExperimentPages.cpp)
// يحتوي على الكلاس الأساسي المشترك (ModelPage) وست صفحات تجارب في البصريات الموجية:
//   1. NewtonRingsPage  : حلقات نيوتن (Newton's Rings)
//   2. MichelsonPage    : مقياس تداخل مايكلسون (Michelson Interferometry)
//   3. ThinFilmPage     : تداخل الأغشية الرقيقة (Thin-Film Interference)
//   4. GratingPage      : محزوز الحيود (Diffraction Grating)
//   5. SingleSlitPage   : حيود الشق المفرد (Single-Slit Diffraction)
//   6. PolarizationPage : قانون مالوس للاستقطاب (Malus' law)
//   7. BrewsterPage     : زاوية بروستر (Brewster angle)
// ============================================================================

#include "ModelExperimentPages.h"
#include "AppContext.h"
#include "FieldIds.h"
#include "Components.h"
#include "LanguageManager.h"
#include "OpticsCanvases.h"
#include "ReportSupport.h"
#include "ThemeManager.h"

#include <QCheckBox>
#include <QComboBox>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QKeyEvent>
#include <QFrame>
#include <QSignalBlocker>
#include <QLabel>
#include <QPushButton>
#include <QSizePolicy>
#include <QSlider>
#include <QToolButton>
#include <QTimer>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>
#include <numbers>

namespace phy104 {
namespace WE = WaveExperiments;

namespace {
// دقة شبكة رسم مجال التداخل الدائري في تجربة مايكلسون (192x192)
constexpr int kMichelsonFieldResolution = 192;

// دالة مساعدة لتحويل std::string إلى QString
QString q(const std::string& s) { return QString::fromStdString(s); }

// ============================================================================
// شريط تمرير مخصص لتحريك المرآة الخشن (CoarseMirrorSlider) في تجربة مايكلسون
// الأسهم تحرك المرآة بمقدار وحدة واحدة (1 nm) لكل ضغطة، ومع Shift بمقدار 10 nm
// ============================================================================
class CoarseMirrorSlider final : public QSlider {
public:
    CoarseMirrorSlider() : QSlider(Qt::Horizontal) {}

protected:
    void keyPressEvent(QKeyEvent* event) override {
        int direction = 0;
        switch (event->key()) {
        case Qt::Key_Left:
        case Qt::Key_Down: direction = -1; break;
        case Qt::Key_Right:
        case Qt::Key_Up: direction = +1; break;
        default: QSlider::keyPressEvent(event); return;
        }
        const int step = event->modifiers().testFlag(Qt::ShiftModifier) ? 10 : 1;
        setValue(std::clamp(value() + direction * step, minimum(), maximum()));
        event->accept();
    }
};

}

// ============================================================================
// الكلاس الأساسي (ModelPage): يوفر البنية التحتية المشتركة لكل صفحات التجارب
// مثل: لوحة التحكم، مؤقت تأخير التحديث (Debounce) أثناء السحب بالماوس،
//      دوال إنشاء الحقول والقوائم، رسم المنحنيات، وتصدير السلاسل.
// ============================================================================
ModelPage::ModelPage(const QString& title, const QString& subtitle, const QString& experiment, AppContext* ctx, QWidget* parent)
    : ExperimentPage(title, subtitle, experiment, ctx, parent) {
    useSaveExportHeader();
    m_controls = new Panel("Experiment controls");
    const ExperimentControlLayouts controls = createExperimentControls(m_controls);
    m_fieldLayout = controls.fields;
    m_actionFooterLayout = controls.actions;

    // مؤقت أحادي الطلقة (16 مللي ثانية ≈ إطار واحد 60Hz) لدمج أحداث السحب المتتالية على لوحة الرسم
    // بحيث لا يتم استدعاء دالة apply() أكثر من مرة واحدة في كل إطار
    m_debounceTimer = new QTimer(this);
    m_debounceTimer->setSingleShot(true);
    m_debounceTimer->setInterval(16);
    connect(m_debounceTimer, &QTimer::timeout, this, &ModelPage::debounceApply);
}

// جدولة تحديث مؤجل: يشغل المؤقت مرة واحدة فقط إذا لم يكن يعمل بالفعل،
// لضمان استمرار تحديث اللوحة أثناء السحب المستمر دون انتظار توقف الماوس
void ModelPage::scheduleApply() {
    if (m_debounceTimer && !m_debounceTimer->isActive()) m_debounceTimer->start();
}

void ModelPage::debounceApply() {
    apply(false);
}

// إنشاء حقل إدخال رقمي (UnitField) وربطه بمعرّف fieldId وإشارة التعديل apply(false)
UnitField* ModelPage::makeField(const QString& id, const QString& unit, double value, int decimals, bool signedValue) {
    auto* f = new UnitField(unit);
    f->setObjectName(id);                    // يُستخدم في الاختبارات عبر findChild<UnitField*>(FieldIds::…)
    f->setProperty("fieldId", id);
    f->setShowPlus(signedValue);
    f->setValue(value, decimals);
    bind(id, f);
    connect(f, &UnitField::edited, this, [this] { apply(false); });
    return f;
}

// إنشاء حقل إدخال رقمي وإضافته مباشرة إلى تخطيط الحقول مع عنوانه (Label)
UnitField* ModelPage::addField(const QString& id, const QString& label, const QString& unit, double value, int decimals, bool signedValue, bool spinner, double step) {
    UnitField* f = makeField(id, unit, value, decimals, signedValue);
    if (spinner) f->setSpinner(true, step);
    m_fieldLayout->addWidget(labeled(label, f));
    return f;
}

// إنشاء قائمة منسدلة (QComboBox) وإضافتها مع عنوانها وتحديث تلميحها (ToolTip) تلقائياً
QComboBox* ModelPage::addCombo(const QString& label, const QStringList& items, const QList<double>& values) {
    auto* c = new QComboBox;
    c->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    for (int i = 0; i < items.size(); ++i) c->addItem(items[i], values.value(i, 0.0));
    auto updateTooltip = [c] { c->setToolTip(c->currentText()); };
    updateTooltip();
    connect(c, &QComboBox::currentTextChanged, this, [updateTooltip] { updateTooltip(); });
    m_fieldLayout->addWidget(labeled(label, c));
    connect(c, &QComboBox::activated, this, [this] { apply(false); });
    return c;
}

// إضافة تبويبات الأوضاع (ModeTabs) في أعلى لوحة التحكم
ModeTabs* ModelPage::addTabs(const QStringList& tabs) {
    m_tabs = new ModeTabs(tabs);
    m_tabs->setProperty("persistentStateKey", QStringLiteral("Mode"));
    m_fieldLayout->insertWidget(0, m_tabs);
    connect(m_tabs, &ModeTabs::currentChanged, this, [this] { apply(false); });
    return m_tabs;
}

// بناء التخطيط ثلاثي الأعمدة للصفحة (التحكم | الرسم التخطيطي + المخطط | النتائج)
// إذا مُرر chartContent مخصص (كما في نمط أهداب مايكلسون)، يُخفى الرسم البياني التقليدي
// مع إبقاء بياناته مخزنة لأغراض التقارير والتصدير
void ModelPage::build(const QString& diagramTitle, QWidget* canvas, const QString& chartTitle, const QString& hint,
                      int controlColumnWidth, int resultsColumnWidth, QWidget* chartContent,
                      int diagramStretch, int chartStretch) {
    auto cols = addThreeColumns(controlColumnWidth, resultsColumnWidth, true);
    buildButtons(m_fieldLayout, hint, m_actionFooterLayout);
    if (m_hint) {
        m_calc->setToolTip(m_hint->text());
        m_hint->hide();
    }
    cols.left->addWidget(m_controls, 1);

    m_diagram = new Panel(diagramTitle, "");
    m_diagram->body()->setContentsMargins(0, 0, 0, 0);
    m_diagram->body()->setSpacing(ThemeManager::space(UiSpace::Compact));
    m_diagram->body()->addWidget(canvas, 1);
    m_chartPanel = new Panel(chartTitle, "");
    m_chartPanel->body()->setContentsMargins(0, 0, 0, 0);
    m_chart = new LineChart;
    if (chartContent) {
        m_chart->hide();
        m_chart->setObjectName("modelHiddenLineChart");
        m_chartPanel->body()->addWidget(m_chart);
        chartContent->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        m_chartPanel->body()->addWidget(chartContent, 1);
    } else {
        m_chartPanel->body()->addWidget(m_chart);
    }
    cols.center->addWidget(m_diagram, diagramStretch);
    cols.center->addWidget(m_chartPanel, chartStretch);
    if (chartContent) {
        // Small header toggle on the (always visible) diagram panel: unchecking hides the
        // pattern panel below so the diagram takes the full centre height, and re-checking
        // brings it back. The button carries the pattern panel's own title, so it needs no
        // new catalog string; the property is how tests find it on either page.
        auto* patternToggle = new QToolButton;
        patternToggle->setText(chartTitle);
        patternToggle->setAccessibleName(chartTitle);
        patternToggle->setToolTip(chartTitle);
        patternToggle->setCheckable(true);
        patternToggle->setChecked(true);
        patternToggle->setCursor(Qt::PointingHandCursor);
        patternToggle->setProperty("patternPanelToggle", true);
        m_diagram->addHeaderWidget(patternToggle);
        connect(patternToggle, &QToolButton::toggled, this, [this](bool shown) {
            if (m_chartPanel) m_chartPanel->setVisible(shown);
        });
    }

    m_results = new Panel("Results", "");
    m_reg1 = new RegisterView;
    m_reg2 = new RegisterView;
    m_interpretation = new NoticeCard;
    m_guard = new NoticeCard;
    m_results->body()->addWidget(m_reg1);
    m_results->body()->addWidget(m_reg2);
    m_results->body()->addWidget(m_interpretation);
    m_results->body()->addWidget(m_guard);
    addResultsPanel(cols.right, m_results);
    setPanels(m_diagram, m_chartPanel, m_results, "", "");
}

// تحديث عنواني لوحة الرسم التخطيطي ولوحة المخطط البياني
void ModelPage::retitle(const QString& diagramTitle, const QString& chartTitle) {
    if (m_diagram) m_diagram->setTitle(diagramTitle);
    if (m_chartPanel) m_chartPanel->setTitle(chartTitle);
}

// رسم البيانات البيانية (منحنى أول، منحنى ثاني اختياري، نقاط مميزة وخط قراءة عمودي) على LineChart
void ModelPage::showChart(const ChartData& c) {
    if (!m_chart) return;
    ChartSeries curve, curve2, marker;
    curve.line = true;
    for (const auto& [x, y] : c.curve) curve.points << QPointF(x, y);
    if (!c.curve2.empty()) {
        curve2.line = true;
        curve2.color = ThemeManager::instance().theme().diagramAqua;
        for (const auto& [x, y] : c.curve2) curve2.points << QPointF(x, y);
    }
    marker.markers = true;
    marker.color = QColor();                                            // اللون المرجعي (sage)
    for (const auto& [x, y] : c.marker) marker.points << QPointF(x, y);
    if (!c.markerLabel.empty() && !c.marker.empty()) {
        // رسم خط عمودي تمريري عند أول نقطة علامة (Marker) لتسهيل القراءة البصرية
        ChartVLine line;
        line.x = c.marker[0].first;
        line.label = q(c.markerLabel);
        m_chart->setAnnotations({line}, {}, {}, {});
    } else {
        m_chart->clearAnnotations();
    }
    m_chart->setAxes(c.xMin, c.xMax, c.xTicks, c.xDecimals, q(c.xLabel), c.yMin, c.yMax, c.yTicks, c.yDecimals, q(c.yLabel));
    QList<ChartSeries> series = {curve, marker};
    if (!c.curve2.empty()) series.insert(1, curve2);                    // إدراج المنحنى الثاني بين الأول والعلامات
    m_chart->setSeries(series);
    QStringList legends = {q(c.legend)};
    if (!c.legend2.empty()) legends << q(c.legend2);
    m_chart->setLegend(legends, QString());
}

// إعادة ضبط التجربة: إيقاف الحركة، استعادة القيم الافتراضية للحقول، ثم إعادة الحساب
void ModelPage::reset() {
    stopExperimentMotion();
    if (m_stop) m_stop->setEnabled(false);
    resetFields();
    m_haveLast = false;
    apply(false);
}

// تحويل منحنى التقرير إلى سلسلة بيانات (DataSeries) مناسبة للتصدير (حوالي 20 نقطة ممثلة)
DataSeries ModelPage::exportSeries(const ModelReport& model) const {
    DataSeries series;
    series.id = m_experiment.toLower().replace("'", "").section(' ', 0, 0).toStdString() + "_sweep";
    series.name = m_experiment.toStdString() + " curve";
    series.description = model.report.headline;
    series.headers = {model.chart.xLabel, model.chart.yLabel};
    const std::size_t step = std::max<std::size_t>(1, model.chart.curve.size() / 20);
    for (std::size_t i = 0; i < model.chart.curve.size(); i += step)
        series.rows.push_back({model.chart.curve[i].first, model.chart.curve[i].second});
    return series;
}

// الدالة المركزية لتشغيل النموذج الفيزيائي، تحديث النتائج والملاحظات واللوحة، ونشر البيانات للتطبيق
void ModelPage::apply(bool record) {
    if (!readFields()) return;
    const ModelReport mr = compute(reportContext());
    const Report& r = mr.report;
    showRegisters(m_reg1, m_reg2, r);
    if (r.paused) {
        // في حالة الإيقاف/الخطأ الفيزيائي، تحل بطاقة التحذير محل بطاقة التفسير
        m_interpretation->hide();
        m_guard->setVisible(!r.notices.empty());
        if (!r.notices.empty()) m_guard->setNotice(r.notices[0]);
    } else {
        m_interpretation->setVisible(!r.notices.empty());
        m_guard->setVisible(r.notices.size() > 1);
        if (!r.notices.empty()) m_interpretation->setNotice(r.notices[0]);
        if (r.notices.size() > 1) m_guard->setNotice(r.notices[1]);
    }
    applyIssues(r);
    m_reportPaused = r.paused;
    updateCanvas();   // يستمر الرسم في الاستجابة لعناصر التحكم حتى لو كان التقرير متوقفاً مؤقتاً
    if (r.paused) return;

    m_last = r;
    m_haveLast = true;
    captureValid();
    showChart(mr.chart);

    m_ctx->publish({m_experiment.toStdString(), r.parameters, r.registers, r.headline, exportSeries(mr), {}, mr.chart});
    if (record) {
        m_ctx->recordRun(m_experiment, runDescription(), q(r.headline), true);
        refreshMetas(false);
    }
}

// ============================================================================
// 1. صفحة تجربة حلقات نيوتن (Newton's Rings)
// ============================================================================
NewtonRingsPage::NewtonRingsPage(AppContext* ctx, QWidget* parent)
    : ModelPage("Newton's Rings", "Dark rings in a thin air film, reflected or transmitted", "Newton's Rings", ctx, parent) {
    addTabs({"Reflected", "Dark rings"});
    m_lightSource = new QComboBox;
    populateLightSourceCombo(m_lightSource);
    m_fieldLayout->addWidget(labeled("Light source", m_lightSource));
    m_lambda = addField(QString::fromLatin1(FieldIds::wavelength), "Vacuum wavelength · λ", "nm", 600, 2);
    m_lambda->setToolTip("Wavelength of light in nm. Ring radius satisfies r² = R(m′·λ/n − 2t₀), with m′ = m for reflected and m + ½ for transmitted light.");
    connect(m_lightSource, &QComboBox::activated, this, [this] {
        const double wavelength = m_lightSource->currentData().toDouble();
        if (wavelength > 0.0) m_lambda->setValue(wavelength, 2);
        apply(false);
    });
    connect(m_lambda, &UnitField::edited, this, [this] {
        bool ok = false;
        const double wavelength = m_lambda->value(&ok);
        if (ok && std::fabs(m_lightSource->currentData().toDouble() - wavelength) > 1e-9) {
            selectLightSourceForWavelength(m_lightSource, wavelength);
            updateCanvas(); // إعادة الرسم بعد تحويل القائمة إلى Custom λ
        }
    });
    m_radius = addField(QString::fromLatin1(FieldIds::radiusOfCurvature), "Radius of curvature · R", "m", 1.0, 4);
    m_radius->setToolTip("Radius of curvature of the lens surface in m. For the same order and wavelength, larger R gives a larger ring radius.");
    m_order = addField(QString::fromLatin1(FieldIds::order), "Selected dark-ring order · m", "integer", 4, 0, false, true, 1);
    m_order->setToolTip("Dark-ring order m; transmitted dark rings use m + ½. A nonzero central gap shifts the ring radii. At t₀=0 the center is dark in reflection and bright in transmission.");
    m_centralGap = addField(QString::fromLatin1(FieldIds::newtonCentralGap), "Central gap · t₀", "nm", 0, 0);
    m_centralGap->setToolTip("Minimum film thickness at the center; increasing it lifts the lens and shifts the ring pattern.");
    m_filmIndex = addField(QString::fromLatin1(FieldIds::refractiveIndex), "Film index · n", "", 1.0, 4, false, true, 0.01);
    m_filmIndex->setToolTip("Refractive index of the film between lens and plate. Ring radius satisfies r² = R(m′·λ/n − 2t₀).");
    // حقول عدم اليقين القياسي (1σ) للكميات المقاسة
    m_sigmaLambda = makeField(QString::fromLatin1(FieldIds::sigmaNewtonLambda), "nm", 0.0, 4);
    m_sigmaRadius = makeField(QString::fromLatin1(FieldIds::sigmaNewtonRadius), "m", 0.0, 4);
    m_sigmaN = makeField(QString::fromLatin1(FieldIds::sigmaNewtonIndex), "", 0.0, 4);
    m_viewing = addCombo("Viewing mode", {"Reflected light", "Transmitted light"}, {0, 1});
    m_viewing->setToolTip("At t₀=0 reflected light has a dark center and transmitted light a bright center; a nonzero central gap shifts the pattern.");
    m_fieldLayout->addWidget(uncertaintyInputs({{"σ(λ)", m_sigmaLambda}, {"σ(R)", m_sigmaRadius}, {"σ(n)", m_sigmaN}}));

    // ---- السيناريوهات الجاهزة (هواء، ماء، زيت، ضوء نافذ) ----
    auto* presetGrid = new QGridLayout;
    presetGrid->setHorizontalSpacing(ThemeManager::space(UiSpace::Compact));
    presetGrid->setVerticalSpacing(ThemeManager::space(UiSpace::Compact));
    presetGrid->setColumnStretch(0, 1);
    presetGrid->setColumnStretch(1, 1);
    int presetIndex = 0;
    auto makePreset = [&](const QString& label, double lambda, double radius, int order, double filmIndex, int viewingIdx) {
        auto* b = presetButton(label, label, ThemeManager::scaled(30), QSizePolicy::Fixed);
        connect(b, &QPushButton::clicked, this, [this, lambda, radius, order, filmIndex, viewingIdx] {
            m_syncing = true;
            m_lambda->setValue(lambda, 2);
            selectLightSourceForWavelength(m_lightSource, lambda, false);
            m_radius->setValue(radius, 4);
            m_order->setValue(order, 0);
            m_centralGap->setValue(0, 0);
            m_filmIndex->setValue(filmIndex, 4);
            m_viewing->setCurrentIndex(viewingIdx);
            m_syncing = false;
            apply(false);
        });
        presetGrid->addWidget(b, presetIndex / 2, presetIndex % 2);
        ++presetIndex;
        return b;
    };
    m_presetAir = makePreset("Air · m=4", 600.0, 1.0, 4, 1.0, 0);
    m_presetWater = makePreset("Water · m=4", 600.0, 1.0, 4, 1.333, 0);
    m_presetOil = makePreset("Oil · m=4", 600.0, 1.0, 4, 1.4, 0);
    m_presetTransmitted = makePreset("Transmitted · m=4", 600.0, 1.0, 4, 0, 1);
    foldout(m_fieldLayout, "Presets", presetGrid, QStringLiteral("experimentFoldout"));

    m_canvas = new NewtonCanvas;
    connect(m_canvas, &NewtonCanvas::centralGapChanged, this, [this](double gapNm) {
        m_centralGap->setValue(std::clamp(gapNm, 0.0, 2000.0), 0);
        scheduleApply();
    });
    m_ringPattern = new NewtonRingsPanelWidget;
    m_ringPattern->setObjectName("newtonRingsPanel");
    build("Lens on plate / concentric reflected rings", m_canvas, "Ring pattern",
          "Drag the amber lens apex vertically to change t₀. At radius r, t(r) = t₀ + r²/(2R); a nonzero central gap shifts the rings.",
          330, 290, m_ringPattern, 2, 2);
    auto* newtonHelpBtn = helpButton(this, "How to use — Newton's Rings",
        "<h3>Newton's Rings</h3>"
        "<p><b>λ:</b> wavelength of light in nm. Ring radius: $r² = R(m′·λ/n − 2t₀)$; transmitted dark rings use half orders.</p>"
        "<p><b>R:</b> radius of curvature of the lens surface in m.</p>"
        "<p><b>m:</b> dark-ring order; the contact center is m = 0 only when t₀ = 0.</p>"
        "<p><b>t₀:</b> central film thickness at r = 0. It lifts the lens; $t(r) = t₀ + r²/(2R)$.</p>"
        "<p><b>n:</b> refractive index of the film between lens and plate; the presets cover air, water and oil.</p>"
        "<p><b>Viewing:</b> at t₀ = 0, reflected light has a dark center and transmitted light a bright center.</p>"
        "<p>Presets for air/water/oil media and reflected/transmitted viewing.</p>");
    m_diagram->addHeaderWidget(newtonHelpBtn);
    reset();
}

NewtonInput NewtonRingsPage::currentInput() const {
    NewtonInput input;
    input.lambdaNm = m_lambda->value();
    input.radiusM = m_radius->value();
    input.order = m_order->value();
    input.n = m_filmIndex->value();
    input.centralGapNm = m_centralGap->value();
    input.sigmaLambdaNm = m_sigmaLambda->value();
    input.sigmaRadiusM = m_sigmaRadius->value();
    input.sigmaN = m_sigmaN->value();
    input.transmitted = m_viewing->currentData().toDouble() > 0.5;
    return input;
}

ModelReport NewtonRingsPage::compute(const ReportContext& ctx) {
    return WE::newtonRings(currentInput(), ctx);
}

DataSeries NewtonRingsPage::exportSeries(const ModelReport& model) const {
    const NewtonInput input = currentInput();
    const std::vector<NewtonRingSample> samples = WE::newtonRingPattern(input);

    DataSeries series;
    series.id = WE::kNewtonRingDiameterSeriesId;
    series.name = "Newton's Rings · dark-ring diameters";
    series.description = std::string(input.transmitted ? "Transmitted" : "Reflected") +
                         " dark rings · λ = " + ReportSupport::num(input.lambdaNm) + " nm · " + model.report.headline;
    series.note = "Dₘ = 2rₘ; transmitted dark rings use effective phase order m′ = m + ½.";
    series.headers = {"m (dark-ring order)", "Dₘ (mm)", "rₘ (mm)", "m′ (phase order)"};
    series.rows.reserve(samples.size());
    for (const NewtonRingSample& sample : samples)
        series.rows.push_back({static_cast<double>(sample.order), sample.diameterMm, sample.radiusMm, sample.phaseOrder});
    return series;
}

void NewtonRingsPage::updateCanvas() {
    const NewtonInput input = currentInput();
    const bool whiteLight = m_lightSource && m_lightSource->currentData().toDouble() == 0.0;
    m_canvas->setInput(input);
    m_ringPattern->setInput(input, whiteLight);
    retitle(input.transmitted ? "Lens on plate / transmitted rings" : "Lens on plate / reflected rings",
            LanguageManager::instance().text(QStringLiteral("Ring pattern")));
}

void NewtonRingsPage::startExperimentMotion() {
    if (m_canvas) m_canvas->startSimulation();
}

void NewtonRingsPage::stopExperimentMotion() {
    if (m_canvas) m_canvas->stopSimulation();
}

void NewtonRingsPage::resetFields() {
    if (m_canvas) m_canvas->resetSimulation();
    m_lambda->setValue(600, 2);
    selectLightSourceForWavelength(m_lightSource, 600.0, false);
    m_radius->setValue(1.0, 4);
    m_order->setValue(4, 0);
    m_centralGap->setValue(0, 0);
    m_sigmaLambda->setValue(0.0, 4);
    m_sigmaRadius->setValue(0.0, 4);
    m_sigmaN->setValue(0.0, 4);
    m_filmIndex->setValue(1.0, 4);
    m_viewing->setCurrentIndex(0);
    m_tabs->setCurrent(0);
}

QString NewtonRingsPage::runDescription() const {
    const auto& language = LanguageManager::instance();
    return QString("m = %1 · λ %2 nm · R %3 m · t₀ %4 nm · %5")
        .arg(m_order->text(), m_lambda->text(), m_radius->text())
        .arg(m_centralGap->text())
        .arg(language.text(m_viewing->currentData().toDouble() > 0.5 ? "transmitted" : "reflected"));
}

// ============================================================================
// 2. صفحة تجربة مقياس تداخل مايكلسون (Michelson Interferometry)
// ============================================================================
MichelsonPage::MichelsonPage(AppContext* ctx, QWidget* parent)
    : ModelPage("Michelson Interferometry", "Move M1 and count central fringes to determine λ", "Michelson Interferometry", ctx, parent) {
    addTabs({"Shift", "Fringes", "Laser λ"});
    const auto modeButtons = m_tabs->findChildren<QPushButton*>("modeTab");
    if (modeButtons.size() == 3) {
        modeButtons[0]->setAccessibleName("Displacement mode");
        modeButtons[0]->setToolTip("Displacement mode · mirror travel versus fringe spacing");
        modeButtons[1]->setAccessibleName("Fringes mode");
        modeButtons[1]->setToolTip("Fringes mode · medium, contrast and actuator controls");
        modeButtons[2]->setAccessibleName("Laser wavelength mode");
        modeButtons[2]->setToolTip("Laser wavelength mode · solve for wavelength, fringe count or travel from preset start");
    }

    // حقل الطول الموجي مع شريط تمرير مخصص بدقة 0.1 nm في النطاق المرئي (400–700 nm)
    m_lambda = new UnitField("nm");
    m_lambda->setObjectName(FieldIds::wavelength);
    m_lambda->setProperty("fieldId", QString::fromLatin1(FieldIds::wavelength));
    m_lambda->setValue(632.8, 1);
    bind(QString::fromLatin1(FieldIds::wavelength), m_lambda, false);
    m_fieldLayout->addWidget(labeled("Laser wavelength · λ", m_lambda));
    m_lambda->setToolTip("Enter λ manually or use the 400–700 nm slider in 0.1 nm steps. LIGO Concept presets use 1064 nm, outside the slider range.");
    m_lambdaSlider = new QSlider(Qt::Horizontal);
    m_lambdaSlider->setObjectName("michelsonWavelengthSlider");
    m_lambdaSlider->setRange(4000, 7000);                       // 400.0–700.0 nm, بخطوة 0.1 nm
    m_lambdaSlider->setSingleStep(1);
    m_lambdaSlider->setPageStep(10);
    m_lambdaSlider->setTickPosition(QSlider::TicksBelow);
    m_lambdaSlider->setTickInterval(500);
    m_lambdaSlider->setValue(6328);
    m_lambdaSlider->setAccessibleName("Laser wavelength from 400 to 700 nanometres");
    m_lambdaSlider->setToolTip("Wavelength slider: 400.0–700.0 nm, 0.1 nm per tick. Type or select a preset for wavelengths outside this range.");
    m_fieldLayout->addWidget(labeled("Wavelength · 0.1 nm steps", m_lambdaSlider));

    // موضع المرآة بإشارة (+/-) مع شريطين للتمرير: خشن (±5000 nm) ودقيق (±100 nm بخطوة 0.1 nm)
    m_dx = new UnitField("µm");
    m_dx->setObjectName(FieldIds::mirrorDisplacement);
    m_dx->setProperty("fieldId", QString::fromLatin1(FieldIds::mirrorDisplacement));
    m_dx->setShowPlus(true);
    m_dx->setValue(0.0, 4);
    m_dx->setSpinner(true, 0.001);                            // خطوة 1 nm في الحقل الرقمي
    bind(QString::fromLatin1(FieldIds::mirrorDisplacement), m_dx, false);
    m_fieldLayout->addWidget(labeled("Signed mirror position · d / Δx", m_dx));
    m_dx->setToolTip("Signed mirror position in µm. The coarse slider contributes −5,000 to +5,000 nm; the fine slider adds −100 to +100 nm. The text box and both sliders stay synchronized.");

    m_dxSlider = new CoarseMirrorSlider;
    m_dxSlider->setObjectName("michelsonCoarseMirrorSlider");
    m_dxSlider->setRange(-5000, 5000);                         // نانومتر
    m_dxSlider->setSingleStep(1);
    m_dxSlider->setPageStep(100);
    m_dxSlider->setTickPosition(QSlider::TicksBelow);
    m_dxSlider->setTickInterval(1000);
    m_dxSlider->setAccessibleName("Coarse signed mirror position in nanometres");
    m_dxSlider->setToolTip("Coarse position: −5,000 to +5,000 nm in 1 nm steps. Arrow keys move 1 nm; Shift+arrows move 10 nm.");
    m_fieldLayout->addWidget(labeled("Coarse position · nm", m_dxSlider));

    m_fringeZoom = new ToggleBar("Fringe zoom");
    m_fringeZoom->setObjectName("michelsonFringeZoom");
    m_fringeZoom->setProperty("persistentStateKey", QStringLiteral("Fringe zoom"));
    m_fringeZoom->setToolTip("Zoom the chart to ±1¼ fringe periods around the current mirror position.");
    m_fieldLayout->addWidget(diagramOptions("michelsonDiagramOptions", {m_fringeZoom}));
    connect(m_fringeZoom, &QCheckBox::toggled, this, [this](bool) { apply(false); });

    m_dxFineSlider = new QSlider(Qt::Horizontal);
    m_dxFineSlider->setObjectName("michelsonFineMirrorSlider");
    m_dxFineSlider->setRange(-1000, 1000);                      // أعشار النانومتر: ±100 nm
    m_dxFineSlider->setSingleStep(1);
    m_dxFineSlider->setPageStep(10);
    m_dxFineSlider->setTickPosition(QSlider::TicksBelow);
    m_dxFineSlider->setTickInterval(100);
    m_dxFineSlider->setAccessibleName("Fine mirror trim in tenths of a nanometre");
    m_dxFineSlider->setToolTip("Fine trim adds −100 to +100 nm to the coarse position, in 0.1 nm steps.");
    m_fieldLayout->addWidget(labeled("Fine trim · 0.1 nm steps", m_dxFineSlider));

    // عناصر وضع قياس الطول الموجي λ باستخدام عدد الأهداب المحسوبة N والمسافة المقطوعة s
    m_fringeCount = addField(QString::fromLatin1(FieldIds::michelsonFringeCount), "Counted central fringes · N", "fringes", 0.0, 4);
    m_fringeCount->setToolTip("Enter the counted bright-to-bright (or dark-to-dark) central fringe cycles. The wavelength/travel solve combines N with accumulated mirror travel from the selected preset start.");
    m_counterReadout = new QLabel;
    m_counterReadout->setObjectName("michelsonCounterReadout");
    m_counterReadout->setWordWrap(true);
    m_counterReadout->setAccessibleName("Accumulated mirror travel from the preset reference");
    m_fieldLayout->addWidget(m_counterReadout);
    updateCounterReadout();
    m_solveFor = addCombo("Solve for", {"Laser wavelength λ", "Fringe count N", "Travel from preset start s"}, {0.0, 1.0, 2.0});
    m_solveFor->setToolTip("Solve λ = 2s cos θ/N, N = 2s cos θ/λ, or s = Nλ/(2 cos θ). Wavelength recovery requires one-way travel from the zero-reference Measure λ preset.");
    m_measureLambda = new QPushButton("Measure wavelength from fringes");
    m_measureLambda->setObjectName("measureMichelsonWavelength");
    m_measureLambda->setAccessibleName("Measure laser wavelength from mirror motion and fringe count");
    m_measureLambda->setToolTip("Begin a one-way wavelength measurement from zero: select the Measure λ preset, move the mirror, and use λ = 2s cos θ/N. A reversal invalidates wavelength recovery.");
    m_measureLambda->setMinimumHeight(ThemeManager::scaled(32));
    m_measureLambda->setCursor(Qt::PointingHandCursor);
    m_fieldLayout->addWidget(m_measureLambda);
    connect(m_measureLambda, &QPushButton::clicked, this, [this] {
        setScenarioPreset(m_lambda->value(), 0, 0, m_coherenceLength->value(), 2, 0);
    });

    // وسط الذراع M2 وشريط تعديل معامل انكساره n
    m_medium = new QComboBox;
    for (const auto& m : ctx->presets.media) m_medium->addItem(QString::fromStdString(m.name), m.n);
    m_medium->addItem("Custom · n = slider", -1.0);
    m_fieldLayout->addWidget(labeled("Arm medium · n", m_medium));
    m_medium->setToolTip("Medium filling the M2 arm. ΔOPD = 2n·Δx scales with n.");

    m_nSlider = new QSlider(Qt::Horizontal);
    m_nSlider->setObjectName("michelsonIndexSlider");
    m_nSlider->setRange(1000, 2500);           // 1.000 إلى 2.500 بخطوة 0.001
    m_nSlider->setSingleStep(1);
    m_nSlider->setPageStep(100);
    m_nSlider->setTickPosition(QSlider::TicksBelow);
    m_nSlider->setTickInterval(500);
    m_nSlider->setValue(1000);                // الافتراضي: الهواء
    m_nSlider->setAccessibleName("Refractive index of the arm medium");
    m_nSlider->setToolTip("Adjust the refractive index n of the medium in the M2 arm. ΔOPD = 2nΔx.");
    m_fieldLayout->addWidget(labeled("Index n · 1.000–2.500", m_nSlider));

    m_reference = addCombo("M2 drive", {"Manual micrometer", "Piezo actuator"}, {0, 1});
    m_reference->setToolTip("Manual: move M2 by dragging/slider. Piezo: sub-nanometre actuation for fine fringes.");

    // نسبة قدرة الانعكاس إلى النفاذ لمقسم الشعاع (Beam-splitter ratio r:T)
    m_balanceSlider = new QSlider(Qt::Horizontal);
    m_balanceSlider->setObjectName("michelsonSplitterSlider");
    m_balanceSlider->setRange(10, 90);
    m_balanceSlider->setSingleStep(1);
    m_balanceSlider->setPageStep(5);
    m_balanceSlider->setTickPosition(QSlider::TicksBelow);
    m_balanceSlider->setTickInterval(10);
    m_balanceSlider->setValue(50);
    m_balanceSlider->setProperty("persistentStateKey", QStringLiteral("Beam splitter reflected power percent"));
    m_balanceSlider->setAccessibleName("Beam-splitter reflected power ratio from 10 to 90 percent");
    m_balanceSlider->setToolTip("Set r from 10% to 90% in 1 percentage-point steps. This ratio is logged and changes peak brightness, not normalized fringe contrast.");
    m_fieldLayout->addWidget(labeled("Beam-splitter power ratio · r:T", m_balanceSlider));
    m_balanceReadout = new QLabel;
    m_balanceReadout->setObjectName("michelsonSplitterReadout");
    m_balanceReadout->setWordWrap(true);
    m_balanceReadout->setAccessibleName("Beam-splitter ratio and peak brightness readout");
    m_fieldLayout->addWidget(m_balanceReadout);
    updateSplitterReadout();
    connect(m_balanceSlider, &QSlider::valueChanged, this, [this] {
        updateSplitterReadout();
        debounceApply();
    });
    m_viewAngle = addField(QString::fromLatin1(FieldIds::michelsonViewAngle), "Viewing angle · θ", "°", 0.0, 2, false, true, 0.1);
    m_viewAngle->setToolTip("Viewing angle θ from the optical axis. The on-axis equal-path reference is Δ=2d; off-axis path difference is Δ=2d cos θ.");

    // حقول عدم اليقين القياسي (1σ)
    m_sigmaLambda = new UnitField("nm");   m_sigmaLambda->setObjectName(FieldIds::sigmaMichelsonLambda);
    m_sigmaDx = new UnitField("µm");       m_sigmaDx->setObjectName(FieldIds::sigmaMichelsonDisplacement);
    m_sigmaN = new UnitField;              m_sigmaN->setObjectName(FieldIds::sigmaMichelsonIndex);
    m_sigmaFringeCount = new UnitField("fringes"); m_sigmaFringeCount->setObjectName(FieldIds::sigmaMichelsonFringeCount);
    bind(QString::fromLatin1(FieldIds::sigmaMichelsonLambda), m_sigmaLambda);
    bind(QString::fromLatin1(FieldIds::sigmaMichelsonDisplacement), m_sigmaDx);
    bind(QString::fromLatin1(FieldIds::sigmaMichelsonIndex), m_sigmaN);
    bind(QString::fromLatin1(FieldIds::sigmaMichelsonFringeCount), m_sigmaFringeCount);
    m_sigmaLambda->setToolTip("Standard uncertainty (1σ) on λ (nm). In Laser λ mode it propagates into the solved λ (or N and d). Enter 0 to treat it as exact.");
    m_sigmaDx->setToolTip("Standard uncertainty (1σ) on mirror travel (µm). The path change is uncertain by 2n·σ(Δx), which is 2n·σ(Δx)/λ fringes. Enter 0 to treat it as exact.");
    m_sigmaN->setToolTip("Standard uncertainty (1σ) on the arm index n. No effect in air (n = 1); it scales ΔN directly in a medium. Enter 0 to treat it as exact.");
    m_sigmaFringeCount->setToolTip("Standard uncertainty (1σ) on the counted fringes N (Laser λ mode). It propagates into λ = 2d/N. Enter 0 to treat it as exact.");
    m_fieldLayout->addWidget(uncertaintyInputs({{"σ(λ)", m_sigmaLambda}, {"σ(Δx)", m_sigmaDx},
                                                {"σ(n)", m_sigmaN}, {"σ(N)", m_sigmaFringeCount}}));

    // إعدادات متقدمة مطوية (Foldout): طول الترابط Lc، ميل المرآة، سمك ومعامل انكسار لوح زجاجي في أحد الذراعين
    QVBoxLayout* primaryFields = m_fieldLayout;
    auto* advancedFields = new QVBoxLayout;
    advancedFields->setContentsMargins(
        ThemeManager::space(UiSpace::Micro), ThemeManager::space(UiSpace::Micro),
        ThemeManager::space(UiSpace::Micro), ThemeManager::space(UiSpace::Micro));
    advancedFields->setSpacing(ThemeManager::space(UiSpace::Tight));
    foldout(primaryFields, "Advanced settings", advancedFields, QStringLiteral("experimentFoldout"));
    m_fieldLayout = advancedFields;

    m_coherenceLength = addField(QString::fromLatin1(FieldIds::michelsonCoherenceLength), "Coherence length · Lc", "µm", 0.0, 1, false, true, 0.1);
    m_coherenceLength->setToolTip("Coherence length Lc in µm. At |Δ| ≥ Lc the intensity is set to 50% and status changes to Low coherence. Lc = 0 means infinite coherence.");
    m_tiltSlider = new QSlider(Qt::Horizontal);
    m_tiltSlider->setObjectName("michelsonTiltSlider");
    m_tiltSlider->setRange(0, 1000);           // 0 إلى 10 mrad بخطوة 0.01 mrad
    m_tiltSlider->setSingleStep(1);
    m_tiltSlider->setPageStep(100);
    m_tiltSlider->setValue(0);
    m_tiltSlider->setAccessibleName("M2 mirror tilt in milliradians");
    m_tiltSlider->setToolTip("Tilt M2 to change from straight fringes (tilt = 0) to circular bullseye fringes.");
    m_fieldLayout->addWidget(labeled("Mirror tilt · mrad", m_tiltSlider));
    m_plateThickness = addField(QString::fromLatin1(FieldIds::michelsonPlateThickness), "Plate thickness · t", "µm", 0.0, 2, false, true, 1);
    m_plateThickness->setToolTip("Plate thickness in µm inserted in one arm. Round trip adds ΔOPD_plate = 2(n_p − 1)t.");
    m_plateIndex = addField(QString::fromLatin1(FieldIds::michelsonPlateIndex), "Plate index · n_p", "", 1.5, 4, false, true, 0.01);
    m_plateIndex->setToolTip("Refractive index of the plate material.");
    m_fieldLayout = primaryFields;

    // أزرار السيناريوهات الجاهزة (He-Ne، الصوديوم، الضوء الأبيض، قياس λ، قياس المسافة، مفهوم LIGO)
    auto* presetGrid = new QGridLayout;
    presetGrid->setHorizontalSpacing(ThemeManager::space(UiSpace::Compact));
    presetGrid->setVerticalSpacing(ThemeManager::space(UiSpace::Compact));
    presetGrid->setColumnStretch(0, 1);
    presetGrid->setColumnStretch(1, 1);
    const auto makePreset = [&](const QString& label, const QString& tip, double lambdaNm,
                                int coarseNm, int fineTenthsNm, double coherenceUm, int mode, int solveFor) {
        auto* button = presetButton(label, tip, ThemeManager::scaled(32), QSizePolicy::Fixed);
        connect(button, &QPushButton::clicked, this, [this, lambdaNm, coarseNm, fineTenthsNm, coherenceUm, mode, solveFor] {
            setScenarioPreset(lambdaNm, coarseNm, fineTenthsNm, coherenceUm, mode, solveFor);
        });
        return button;
    };
    m_presetHeNe = makePreset("He-Ne · 632.8 nm", "He-Ne laser, infinite coherence, zero mirror position.",
                              632.8, 0, 0, 0.0, 0, 0);
    m_presetSodium = makePreset("Sodium · 589.0 nm", "Sodium source, Lc = 300,000 nm, coarse mirror position +500 nm.",
                                589.0, 500, 0, 300.0, 0, 0);
    m_presetWhite = makePreset("White light · 550 nm", "White-light source, Lc = 1,500 nm, zero mirror position.",
                               550.0, 0, 0, 1.5, 0, 0);
    m_presetMeasureLambda = makePreset("Measure λ · 500 nm", "Start a one-way wavelength measurement at zero reference.",
                                       500.0, 0, 0, 0.0, 2, 0);
    m_presetMeasureTravel = makePreset("Measure travel · 632.8 nm", "Start a travel measurement at coarse +1,500 nm and fine +50 nm.",
                                       632.8, 1500, 500, 0.0, 2, 2);
    m_presetLigo = makePreset("LIGO Concept · 1064 nm", "Concept preset at 1064 nm; this wavelength is outside the visible slider range.",
                              1064.0, 200, 0, 0.0, 0, 0);
    presetGrid->addWidget(m_presetHeNe, 0, 0);
    presetGrid->addWidget(m_presetSodium, 0, 1);
    presetGrid->addWidget(m_presetWhite, 1, 0);
    presetGrid->addWidget(m_presetMeasureLambda, 1, 1);
    presetGrid->addWidget(m_presetMeasureTravel, 2, 0);
    presetGrid->addWidget(m_presetLigo, 2, 1);
    foldout(m_fieldLayout, "Presets", presetGrid, QStringLiteral("experimentFoldout"));

    m_canvas = new MichelsonCanvas;
    m_canvas->setObjectName("michelsonCanvas");
    m_fringePattern = new MichelsonFringePatternWidget;
    m_fringePattern->setObjectName("michelsonFringePattern");

    // مزامنة أشرطة التمرير (الخشن والدقيق) والحقل الرقمي وحركة المرآة على اللوحة
    connect(m_dxSlider, &QSlider::valueChanged, this, [this](int coarseNm) {
        setMirrorDisplacement((coarseNm + m_dxFineSlider->value() / 10.0) / 1000.0);
    });
    connect(m_dxFineSlider, &QSlider::valueChanged, this, [this](int fineTenthsNm) {
        setMirrorDisplacement((m_dxSlider->value() + fineTenthsNm / 10.0) / 1000.0);
    });
    connect(m_dx, &UnitField::edited, this, [this] {
        bool ok = false;
        const double displacement = m_dx->value(&ok);
        if (!ok) { apply(false); return; }
        if (std::fabs(displacement) <= MichelsonCanvas::kMaxInteractiveTravelUm) {
            syncMirrorSliders(displacement);
            recordMirrorTravel(displacement);
        }
        apply(false);
    });
    connect(m_canvas, &MichelsonCanvas::mirrorDisplacementChanged, this, &MichelsonPage::setMirrorDisplacement);
    connect(m_lambdaSlider, &QSlider::valueChanged, this, [this](int tenthsNm) {
        if (m_syncing) return;
        m_lambda->setValue(tenthsNm / 10.0, 1);
        resetFringeCounter(m_dx->value());
        apply(false);
    });
    connect(m_lambda, &UnitField::edited, this, [this] {
        bool ok = false;
        const double wavelength = m_lambda->value(&ok);
        if (!ok || !(wavelength > 0.0)) { apply(false); return; }
        syncWavelengthSlider(wavelength);
        resetFringeCounter(m_dx->value());
        apply(false);
    });

    // إظهار وإخفاء عناصر التحكم المناسبة لكل وضع (Shift / Fringes / Laser λ)
    const auto updateModeControls = [this] {
        const bool wavelengthMode = m_tabs->current() == 2;
        const int target = m_solveFor->currentData().toInt();
        m_dx->setShowPlus(true);
        m_solveFor->parentWidget()->setVisible(wavelengthMode);
        m_fringeCount->parentWidget()->setVisible(wavelengthMode);
        m_counterReadout->setVisible(wavelengthMode);
        m_measureLambda->setVisible(!wavelengthMode);
        m_viewAngle->parentWidget()->setVisible(wavelengthMode);
        for (QWidget* legacyRow : {m_medium->parentWidget(), m_nSlider->parentWidget(), m_reference->parentWidget()})
            legacyRow->setVisible(!wavelengthMode);
        m_lambda->setEnabled(!wavelengthMode || target != 0);
        m_lambdaSlider->setEnabled((!wavelengthMode || target != 0) &&
                                   m_lambda->value() >= 400.0 && m_lambda->value() <= 700.0);
        m_dx->setEnabled(true);
        m_dxSlider->setEnabled(true);
        m_dxFineSlider->setEnabled(true);
        m_fringeCount->setEnabled(true);
        m_balanceSlider->setEnabled(true);
        m_canvas->setMirrorMovable(true);
        syncWavelengthSlider(m_lambda->value());
        updateCounterReadout();
        m_dxSlider->setAccessibleName("Coarse signed mirror position in nanometres");
        m_dxSlider->setToolTip(wavelengthMode
            ? "Coarse M1 position: −5,000 to +5,000 nm; arrows 10 nm, Shift+arrows 100 nm. The counter accumulates absolute travel from the preset start."
            : "Coarse M2 position: −5,000 to +5,000 nm; arrows 10 nm, Shift+arrows 100 nm.");
        m_dxFineSlider->setAccessibleName(wavelengthMode ? "Fine signed M1 trim in tenths of a nanometre"
                                                        : "Fine signed M2 trim in tenths of a nanometre");
    };
    connect(m_tabs, &ModeTabs::currentChanged, this, [this, updateModeControls](int) {
        updateModeControls();
        apply(false);
    });
    connect(m_solveFor, qOverload<int>(&QComboBox::currentIndexChanged), this, [this, updateModeControls](int) {
        updateModeControls();
        apply(false);
    });
    updateModeControls();

    connect(m_nSlider, &QSlider::valueChanged, this, [this](int) {
        m_medium->setCurrentIndex(m_medium->count() - 1);  // "Custom"
        debounceApply();
    });
    connect(m_medium, &QComboBox::activated, this, [this](int index) {
        const double n = m_medium->itemData(index).toDouble();
        if (n > 0) {
            QSignalBlocker blocker(m_nSlider);
            m_nSlider->setValue(static_cast<int>(std::lround(n * 1000.0)));
        }
        apply(false);
    });
    connect(m_tiltSlider, &QSlider::valueChanged, this, [this] { debounceApply(); });

    build("Michelson bench", m_canvas, "Fringe Pattern",
          "Equal-path reference: Δ = 2d cos θ (Δ = 2d on axis), φ = 2πΔ/λ. Coarse position ±5,000 nm plus ±100 nm fine trim gives a ±5.1 µm stage. Preset starts track accumulated travel; enter counted N for wavelength or travel solving.",
          300, 260, m_fringePattern, 2, 2);
    auto* michelsonHelpBtn = helpButton(this, "How to use — Michelson Interferometer",
        "<h3>Michelson Interferometer · equal-path reference</h3>"
        "<p>Coherent light from S is split at BS. The arm lengths are drawn for clarity and do not enter the calculation.</p>"
        "<p><b>Position and path:</b> d is signed physical mirror position relative to the equal-path reference; Δ is optical path difference. In air, $Δ=2d cos θ$ and $φ=2πΔ/λ$ (on axis, $Δ=2d$ and $φ=4πd/λ$). The separate arm-medium view uses $ΔOPD=2nΔx$ plus any modeled plate term.</p>"
        "<p><b>Intensity and splitter:</b> ideal normalized fringes follow $I/Imax=cos²(φ/2)=cos²(πΔ/λ)$, independent of splitter balance. A reflected power fraction r gives peak brightness $Ipeak=4r(1−r)I₀$. For finite arm-overlap visibility V, $I/Imax=(1+V cos φ)/(1+V)$.</p>"
        "<p><b>Fringes:</b> bright when $Δ=mλ$ and dark when $Δ=(m+½)λ$. One full cycle takes λ/2 mirror travel in air; bright-to-dark takes λ/4.</p>"
        "<p><b>Measure λ, N or travel:</b> choose a Measure λ or Measure travel preset to establish a starting position. The travel readout accumulates absolute motion from that start, including reversals. Enter the counted cycle total N; at view angle θ, $λ=2s cos θ/N$, $N=2s cos θ/λ$, or $s=Nλ/(2 cos θ)$. Recovering λ requires one-way travel from a zero reference and N&gt;0.</p>"
        "<p><b>Controls:</b> wavelength slider 400.0–700.0 nm in 0.1 nm steps; type a value or use a preset outside that range. Coarse mirror position is ±5,000 nm, with a ±100 nm fine trim in 0.1 nm steps (combined stage range ±5.1 µm). The source presets include He–Ne, sodium, white light and a 1064 nm LIGO concept.</p>"
        "<p><b>Coherence:</b> Lc=0 means infinite coherence. For finite Lc, the model has a hard cutoff: when |Δ|≥Lc, normalized intensity is fixed at 50% and the status reports Low coherence. No gradual envelope or source spectrum is modeled.</p>");
    m_diagram->addHeaderWidget(michelsonHelpBtn);
    reset();
}

// تجميع كافة مدخلات مقياس مايكلسون في هيكل MichelsonInput
MichelsonInput MichelsonPage::currentInput() const {
    const double n = m_medium->currentIndex() == m_medium->count() - 1
        ? m_nSlider->value() / 1000.0 : m_medium->currentData().toDouble();
    MichelsonInput input;
    input.lambdaNm = m_lambda->value();
    input.displacementUm = m_dx->value();
    input.n = n;
    input.visibility = 1.0;
    input.beamSplitterRatio = m_balanceSlider->value() / 100.0;
    input.fringes = m_tabs->current() == 1;
    input.piezo = m_reference->currentData().toDouble() > 0.5;
    input.coherenceLengthUm = m_coherenceLength->value();
    input.tiltMrad = m_tiltSlider->value() / 1000.0;
    input.plateThicknessUm = m_plateThickness->value();
    input.plateIndex = m_plateIndex->value();
    input.wavelengthMode = m_tabs->current() == 2;
    input.fringeCount = m_fringeCount->value();
    input.solveFor = m_solveFor->currentData().toInt();
    input.viewAngleDeg = m_viewAngle->value();
    input.fringeZoom = m_fringeZoom->isChecked();
    input.measurementStartUm = m_measurementStartUm;
    input.accumulatedTravelUm = m_accumulatedTravelUm;
    input.measurementReversed = m_measurementReversed;
    input.sigmaLambdaNm = m_sigmaLambda->value();
    input.sigmaDisplacementUm = m_sigmaDx->value();
    input.sigmaIndex = m_sigmaN->value();
    input.sigmaFringeCount = m_sigmaFringeCount->value();
    return input;
}

ModelReport MichelsonPage::compute(const ReportContext& ctx) {
    return WE::michelson(currentInput(), ctx);
}

// مزامنة شريطي التمرير الخشن والدقيق مع الإزاحة الكلية بالميكرومتر
void MichelsonPage::syncMirrorSliders(double displacementUm) {
    const double totalNm = displacementUm * 1000.0;
    const int coarseNm = std::clamp(static_cast<int>(std::lround(totalNm)), -5000, 5000);
    const double fineNm = std::clamp(totalNm - coarseNm, -100.0, 100.0);
    const int fineTenthsNm = static_cast<int>(std::lround(fineNm * 10.0));
    const QSignalBlocker coarseBlocker(m_dxSlider);
    const QSignalBlocker fineBlocker(m_dxFineSlider);
    m_dxSlider->setValue(coarseNm);
    m_dxFineSlider->setValue(fineTenthsNm);
}

void MichelsonPage::setMirrorComponents(int coarseNanometres, int fineTenthsNanometre) {
    const int coarse = std::clamp(coarseNanometres, -5000, 5000);
    const int fine = std::clamp(fineTenthsNanometre, -1000, 1000);
    const double positionUm = (coarse + fine / 10.0) / 1000.0;
    if (!m_syncing) recordMirrorTravel(positionUm);
    m_dx->setValue(positionUm, 4);
    syncMirrorSliders(positionUm);
}

// تتبع المسافة الكلية المقطوعة (s) واكتشاف ما إذا تم عكس اتجاه حركة المرآة
void MichelsonPage::recordMirrorTravel(double displacementUm) {
    if (!std::isfinite(displacementUm)) return;
    if (m_syncing) {
        m_lastMirrorPositionUm = displacementUm;
        return;
    }
    const double deltaUm = displacementUm - m_lastMirrorPositionUm;
    if (std::fabs(deltaUm) < 1e-12) return;
    const int direction = deltaUm > 0.0 ? 1 : -1;
    if (m_lastTravelDirection != 0 && direction != m_lastTravelDirection)
        m_measurementReversed = true;
    m_lastTravelDirection = direction;
    m_accumulatedTravelUm += std::fabs(deltaUm);
    m_lastMirrorPositionUm = displacementUm;
    updateCounterReadout();
}

// تصفير عداد الأهداب والمسافة المرجعية عند بدء قياس جديد
void MichelsonPage::resetFringeCounter(double referencePositionUm) {
    m_measurementStartUm = referencePositionUm;
    m_accumulatedTravelUm = 0.0;
    m_lastMirrorPositionUm = referencePositionUm;
    m_lastTravelDirection = 0;
    m_measurementReversed = false;
    m_fringeCount->setValue(0.0, 4);
    updateCounterReadout();
}

void MichelsonPage::updateCounterReadout() {
    if (!m_counterReadout) return;
    auto& language = LanguageManager::instance();
    const QString pattern = m_measurementReversed
        ? language.text(QStringLiteral("Accumulated travel s = %1 µm from preset start d₀ = %2 µm · reversal counted; λ recovery paused"))
        : language.text(QStringLiteral("Accumulated travel s = %1 µm from preset start d₀ = %2 µm · one-way so far"));
    const QString readout = pattern.arg(m_accumulatedTravelUm, 0, 'f', 4)
                                  .arg(m_measurementStartUm, 0, 'f', 4);
    m_counterReadout->setText(readout);
    m_counterReadout->setAccessibleName(readout);
}

void MichelsonPage::syncWavelengthSlider(double wavelengthNm) {
    const bool inSliderRange = std::isfinite(wavelengthNm) && wavelengthNm >= 400.0 && wavelengthNm <= 700.0;
    const bool wavelengthUnknown = m_tabs && m_tabs->current() == 2 && m_solveFor &&
                                   m_solveFor->currentData().toInt() == 0;
    if (inSliderRange) {
        const QSignalBlocker blocker(m_lambdaSlider);
        m_lambdaSlider->setValue(static_cast<int>(std::lround(wavelengthNm * 10.0)));
    }
    m_lambda->setEnabled(!wavelengthUnknown);
    m_lambdaSlider->setEnabled(inSliderRange && !wavelengthUnknown);
}

void MichelsonPage::updateSplitterReadout() {
    if (!m_balanceReadout || !m_balanceSlider) return;
    const double reflected = m_balanceSlider->value() / 100.0;
    const double transmitted = 1.0 - reflected;
    const double peak = 4.0 * reflected * transmitted;
    const QString pattern = LanguageManager::instance().text(
        QStringLiteral("%1:%2 · peak brightness %3 I₀ · normalized plot unchanged"));
    const QString readout = pattern.arg(reflected * 100.0, 0, 'f', 0)
                                  .arg(transmitted * 100.0, 0, 'f', 0)
                                  .arg(peak, 0, 'f', 4);
    m_balanceReadout->setText(readout);
    m_balanceReadout->setAccessibleName(readout);
}

void MichelsonPage::setScenarioPreset(double wavelengthNm, int coarseNanometres, int fineTenthsNanometre,
                                      double coherenceLengthUm, int modeIndex, int solveFor) {
    m_syncing = true;
    m_lambda->setValue(wavelengthNm, 1);
    m_coherenceLength->setValue(coherenceLengthUm, 1);
    m_viewAngle->setValue(0.0, 1);
    m_medium->setCurrentIndex(0);
    {
        const QSignalBlocker indexBlocker(m_nSlider);
        m_nSlider->setValue(1000);
    }
    m_reference->setCurrentIndex(0);
    setMirrorComponents(coarseNanometres, fineTenthsNanometre);
    const double positionUm = (std::clamp(coarseNanometres, -5000, 5000) +
                               std::clamp(fineTenthsNanometre, -1000, 1000) / 10.0) / 1000.0;
    resetFringeCounter(positionUm);
    m_fringeCount->setValue(0.0, 4);
    m_solveFor->setCurrentIndex(solveFor);
    m_tabs->setCurrent(modeIndex, true);
    m_syncing = false;
    syncWavelengthSlider(wavelengthNm);
    updateSplitterReadout();
    apply(false);
}

void MichelsonPage::setMirrorDisplacement(double displacementUm) {
    const double position = std::clamp(displacementUm, -MichelsonCanvas::kMaxInteractiveTravelUm,
                                       MichelsonCanvas::kMaxInteractiveTravelUm);
    recordMirrorTravel(position);
    m_dx->setValue(position, 4);
    syncMirrorSliders(position);
    debounceApply();
}

void MichelsonPage::updateCanvas() {
    const MichelsonInput input = currentInput();
    const MichelsonDisplayData display = WE::michelsonDisplayData(input, kMichelsonFieldResolution);
    m_canvas->setDisplayData(display);
    m_fringePattern->setDisplayData(display);
    syncMirrorSliders(display.displacementUm);
    if (input.wavelengthMode && !m_reportPaused) {
        if (input.solveFor == 0) {
            m_lambda->setValue(display.wavelengthNm, 1);
            syncWavelengthSlider(display.wavelengthNm);
        } else if (input.solveFor == 1) {
            m_fringeCount->setValue(display.fringeCount, 4);
        }
    }
    updateCounterReadout();
    updateSplitterReadout();
    const bool wavelengthMode = input.wavelengthMode;
    const bool fringes = input.fringes;
    const bool piezo = input.piezo;
    const QString fringeTitle = LanguageManager::instance().text(QStringLiteral("Fringe Pattern"));
    if (wavelengthMode) {
        retitle("Michelson setup / virtual images M1′ and M2", fringeTitle);
    } else {
        retitle(fringes ? (piezo ? "Optical bench / piezo scan of M2" : "Optical bench / fringe pattern") : "Optical bench / detector fringes",
                fringeTitle);
    }
}

void MichelsonPage::startExperimentMotion() {
    if (m_canvas) m_canvas->startSimulation();
}

void MichelsonPage::stopExperimentMotion() {
    if (m_canvas) m_canvas->stopSimulation();
}

void MichelsonPage::resetFields() {
    if (m_canvas) m_canvas->resetSimulation();
    m_syncing = true;
    for (UnitField* sigma : {m_sigmaLambda, m_sigmaDx, m_sigmaN, m_sigmaFringeCount})
        sigma->setValue(0.0, 4);
    m_lambda->setValue(632.8, 1);
    m_dx->setValue(0.75, 4);
    m_fringeCount->setValue(0.0, 4);
    m_viewAngle->setValue(0.0, 1);
    m_solveFor->setCurrentIndex(0);
    m_medium->setCurrentIndex(0);
    {
        const QSignalBlocker blockerN(m_nSlider);
        m_nSlider->setValue(1000);
    }
    m_reference->setCurrentIndex(0);
    {
        const QSignalBlocker blockerBalance(m_balanceSlider);
        m_balanceSlider->setValue(50);
    }
    m_tabs->setCurrent(0, true);
    { const QSignalBlocker blockZoom(m_fringeZoom); m_fringeZoom->setChecked(false); }
    m_coherenceLength->setValue(0.0, 1);
    m_plateThickness->setValue(0.0, 2);
    m_plateIndex->setValue(1.5, 4);
    {
        const QSignalBlocker blockerTilt(m_tiltSlider);
        m_tiltSlider->setValue(0);
    }
    syncMirrorSliders(0.75);
    m_syncing = false;
    resetFringeCounter(0.0);
    recordMirrorTravel(0.75);
    syncWavelengthSlider(632.8);
    updateSplitterReadout();
}

QString MichelsonPage::runDescription() const {
    const auto& language = LanguageManager::instance();
    if (m_tabs->current() == 2)
        return QString("M1 travel s %1 µm · N %2 · %3 %4")
            .arg(QString::number(m_accumulatedTravelUm, 'f', 4), m_fringeCount->text(),
                 language.text("solve"), m_solveFor->currentText());
    return QString("M2 Δx %1 µm · λ %2 nm · %3").arg(m_dx->text(), m_lambda->text(),
                                                     language.text(m_tabs->current() == 1 ? "fringes" : "displacement"));
}

// ============================================================================
// 3. صفحة تجربة تداخل الأغشية الرقيقة (Thin-Film Interference)
// ============================================================================
ThinFilmPage::ThinFilmPage(AppContext* ctx, QWidget* parent)
    : ModelPage("Thin-Film Interference", "One film, two boundaries: reflection, transmission and film colours", "Thin-Film Interference", ctx, parent) {
    addTabs({"Reflection", "Transmission", "Colours"});
    m_lightSource = new QComboBox;
    populateLightSourceCombo(m_lightSource);
    m_fieldLayout->addWidget(labeled("Light source", m_lightSource));
    m_lambda = addField(QString::fromLatin1(FieldIds::wavelength), "Vacuum wavelength · λ", "nm", 600, 2);
    m_lambda->setToolTip("Vacuum wavelength in nm. Bright reflection at 2nt·cosθₜ = (q + ½)λ with one net phase reversal, qλ with two; transmission is the complement.");
    connect(m_tabs, &ModeTabs::currentChanged, this, [this](int tab) {
        if (!m_syncing) selectLightSourceForWavelength(m_lightSource, m_lambda->value(), tab == 2);
    });
    connect(m_lightSource, &QComboBox::activated, this, [this] {
        const double wavelength = m_lightSource->currentData().toDouble();
        if (wavelength == 0.0) {
            m_tabs->setCurrent(2);
        } else {
            if (wavelength > 0.0) m_lambda->setValue(wavelength, 2);
            if (m_tabs->current() == 2) m_tabs->setCurrent(0);
        }
        apply(false);
    });
    connect(m_lambda, &UnitField::edited, this, [this] {
        bool ok = false;
        const double wavelength = m_lambda->value(&ok);
        if (ok && std::fabs(m_lightSource->currentData().toDouble() - wavelength) > 1e-9) {
            selectLightSourceForWavelength(m_lightSource, wavelength);
            updateCanvas();
        }
    });
    m_n = addField(QString::fromLatin1(FieldIds::refractiveIndex), "Film index · n", "", 1.5, 4, false, true, 0.01);
    m_n->setToolTip("Film refractive index n. Reflection at the top surface gains a π phase shift when n > n₀ = 1 (air side).");
    m_n2 = addField(QString::fromLatin1(FieldIds::filmSubstrateIndex), "Substrate index · n₂", "", 1.5, 4, false, true, 0.01);
    m_n2->setToolTip("Substrate index n₂. The bottom reflection gains a π shift when n₂ > n; with n₂ < n there is no bottom reversal.");
    m_t = addField(QString::fromLatin1(FieldIds::thickness), "Film thickness · t", "nm", 100, 2, false, true, 5);
    m_t->setToolTip("Physical film thickness in nm. Round-trip optical path difference = 2nt·cosθₜ.");
    m_theta = addField(QString::fromLatin1(FieldIds::filmIncidenceAngle), "Incidence angle · θ", "°", 0.0, 2, false, true, 1);
    m_theta->setToolTip("Angle of incidence in degrees. 0° = normal incidence.");

    m_sigmaLambda = makeField(QString::fromLatin1(FieldIds::sigmaWavelength), "nm", 0.0, 4);
    m_sigmaN = makeField(QString::fromLatin1(FieldIds::sigmaFilmIndex), "", 0.0, 4);
    m_sigmaN2 = makeField(QString::fromLatin1(FieldIds::sigmaFilmSubstrate), "", 0.0, 4);
    m_sigmaT = makeField(QString::fromLatin1(FieldIds::sigmaFilmThickness), "nm", 0.0, 4);
    m_sigmaTheta = makeField(QString::fromLatin1(FieldIds::sigmaFilmIncidence), "°", 0.0, 4);
    m_fieldLayout->addWidget(uncertaintyInputs({{"σ(λ)", m_sigmaLambda}, {"σ(n)", m_sigmaN}, {"σ(n₂)", m_sigmaN2},
                                                {"σ(t)", m_sigmaT}, {"σ(θ)", m_sigmaTheta}}));
    m_sigmaLambda->setToolTip("Standard uncertainty (1σ) on λ (nm). It propagates into R (and T = 1 − R). Enter 0 to treat it as exact.");
    m_sigmaN->setToolTip("Standard uncertainty (1σ) on the film index n. It propagates into R through the optical thickness (and the π-reversal branch). Enter 0 to treat it as exact.");
    m_sigmaN2->setToolTip("Standard uncertainty (1σ) on the substrate index n₂. R depends on n₂ only through which side of n it falls on, so this is usually ~0 unless n₂ ≈ n. Enter 0 to treat it as exact.");
    m_sigmaT->setToolTip("Standard uncertainty (1σ) on film thickness t (nm). The path difference is uncertain by 2n·cosθₜ·σ(t). Enter 0 to treat it as exact.");
    m_sigmaTheta->setToolTip("Standard uncertainty (1σ) on the incidence angle θ (°). It shifts R through cosθₜ; no effect at normal incidence. Enter 0 to treat it as exact.");

    // سيناريوهات جاهزة (فقاعة صابون، غشاء زيت، نفاذ، ألوان الصابون والزيت)
    auto* presetGrid = new QGridLayout;
    presetGrid->setHorizontalSpacing(ThemeManager::space(UiSpace::Compact));
    presetGrid->setVerticalSpacing(ThemeManager::space(UiSpace::Compact));
    presetGrid->setColumnStretch(0, 1);
    presetGrid->setColumnStretch(1, 1);
    int presetIndex = 0;
    auto makePreset = [&](const QString& label, double lambda, double n, double n2, double tNm, int tabIdx) {
        auto* b = presetButton(label, label, ThemeManager::scaled(30), QSizePolicy::Fixed);
        connect(b, &QPushButton::clicked, this, [this, lambda, n, n2, tNm, tabIdx] {
            m_syncing = true;
            m_lambda->setValue(lambda, 2);
            selectLightSourceForWavelength(m_lightSource, lambda, tabIdx == 2);
            m_n->setValue(n, 4);
            m_n2->setValue(n2, 4);
            m_t->setValue(tNm, 2);
            m_theta->setValue(0.0, 2);
            m_tabs->setCurrent(tabIdx);
            m_syncing = false;
            apply(false);
        });
        presetGrid->addWidget(b, presetIndex / 2, presetIndex % 2);
        ++presetIndex;
        return b;
    };
    m_presetSoap = makePreset("Soap · n=1.333", 600.0, 1.333, 1.000, 100.0, 0);
    m_presetOil = makePreset("Oil · n=1.500", 600.0, 1.500, 1.000, 100.0, 0);
    m_presetTransmission = makePreset("Transmission", 600.0, 1.500, 1.000, 100.0, 1);
    m_presetSoapColours = makePreset("Soap colours", 600.0, 1.333, 1.000, 300.0, 2);
    m_presetOilColours = makePreset("Oil colours", 600.0, 1.500, 1.520, 200.0, 2);
    foldout(m_fieldLayout, "Presets", presetGrid, QStringLiteral("experimentFoldout"));

    // عينة لونية (Colour Swatch) تظهر في تبويب Colours لتوضيح اللون الناتج عن تداخل الطيف
    m_swatch = new QLabel;
    m_swatch->setObjectName("colourSwatch");
    m_swatch->setFixedHeight(48);
    m_swatch->setVisible(false);
    m_fieldLayout->addWidget(m_swatch);

    m_canvas = new ThinFilmCanvas;
    connect(m_canvas, &ThinFilmCanvas::thicknessChanged, this, [this](double thicknessNm) {
        m_t->setValue(std::clamp(thicknessNm, 0.0, 2000.0), 2);
        scheduleApply();
    });
    build("Film layers / two reflected rays", m_canvas, "Reflected intensity vs thickness", "Drag the amber lower-interface handle to change film thickness t. Bright reflection at 2nt·cosθₜ = (q + ½)λ with one net π reversal; transmission is the complement.");
    auto* thinFilmHelpBtn = helpButton(this, "How to use — Thin-Film Interference",
        "<h3>Thin-Film Interference</h3>"
        "<p><b>λ:</b> vacuum wavelength in nm.</p>"
        "<p><b>n:</b> film index; <b>n₂:</b> substrate index. Each boundary reverses the phase (π) only when the wave reflects toward a higher index.</p>"
        "<p><b>t:</b> film thickness. Round-trip optical path difference = $2nt·cosθₜ$, with θₜ the refracted angle inside the film.</p>"
        "<p><b>θ:</b> incidence angle in air; 0° = normal.</p>"
        "<p><b>Phase reversals:</b> reflecting from a higher index adds π. Top surface: π when n > n₀ = 1. Bottom surface: π when n₂ > n. One net reversal → bright reflection at $2nt·cosθₜ = (q + ½)λ$; two (or none) → qλ. Transmission is the complement, $T = 1 − R$, so its bright condition swaps.</p>"
        "<p><b>Assumptions:</b> coherent light at a single incidence angle and "
            "equal-amplitude two-beam interference — multiple internal reflections are neglected and the film does not absorb. The Colours swatch integrates R(λ) over 400–700 nm at the chosen angle.</p>"
        "<p>Presets for soap/oil films, transmission and colour views. On the Colours tab, λ only marks a point on the spectrum; n, n₂, t and θ decide the swatch.</p>");
    m_diagram->addHeaderWidget(thinFilmHelpBtn);
    reset();
}

ModelReport ThinFilmPage::compute(const ReportContext& ctx) {
    ThinFilmInput in;
    in.lambdaNm = m_lambda->value(); in.n = m_n->value(); in.n2 = m_n2->value();
    in.thicknessNm = m_t->value(); in.thetaDeg = m_theta->value();
    in.sigmaLambdaNm = m_sigmaLambda->value(); in.sigmaN = m_sigmaN->value(); in.sigmaN2 = m_sigmaN2->value();
    in.sigmaThicknessNm = m_sigmaT->value(); in.sigmaThetaDeg = m_sigmaTheta->value();
    in.transmission = m_tabs->current() == 1;
    in.colours = m_tabs->current() == 2;
    return WE::thinFilm(in, ctx);
}

QString ThinFilmPage::colourSwatch() {
    if (m_tabs->current() != 2) return QString();
    const FilmColour c = thinFilmColour(m_t->value(), m_n->value(), m_n2->value(), m_theta->value());
    return QString::fromStdString(c.hex);
}

void ThinFilmPage::updateCanvas() {
    const int tab = m_tabs->current();
    const bool transmission = tab == 1;
    ThinFilmInput in;
    in.lambdaNm = m_lambda->value(); in.n = m_n->value(); in.n2 = m_n2->value();
    in.thicknessNm = m_t->value(); in.thetaDeg = m_theta->value();
    in.transmission = transmission; in.colours = tab == 2;
    m_canvas->setInput(in);
    retitle(tab == 2 ? "Film layers / colour by thickness" : transmission ? "Film layers / transmitted beam" : "Film layers / two reflected rays",
            tab == 2 ? "Reflectance of the whole spectrum" : transmission ? "Transmitted intensity vs thickness" : "Reflected intensity vs thickness");
    if (m_swatch) {
        const bool colours = tab == 2;
        m_swatch->setVisible(colours);
        if (colours) {
            const FilmColour c = thinFilmColour(in.thicknessNm, in.n, in.n2, in.thetaDeg);
            m_swatch->setStyleSheet(QString("background: %1;").arg(QString::fromStdString(c.hex)));
            m_swatch->setToolTip(c.hueNm > 0 ? QString("%1 nm dominant").arg(c.hueNm, 0, 'f', 0) : QString("neutral grey"));
            m_swatch->setAccessibleName(c.hueNm > 0 ? QString::fromStdString(c.dominantName) : QString("neutral grey"));
        }
    }
}

void ThinFilmPage::startExperimentMotion() {
    if (m_canvas) m_canvas->startSimulation();
}

void ThinFilmPage::stopExperimentMotion() {
    if (m_canvas) m_canvas->stopSimulation();
}

void ThinFilmPage::resetFields() {
    if (m_canvas) m_canvas->resetSimulation();
    m_lambda->setValue(600, 2);
    selectLightSourceForWavelength(m_lightSource, 600.0, false);
    m_n->setValue(1.5, 4);
    m_n2->setValue(1.5, 4);
    m_t->setValue(100, 2);
    m_theta->setValue(0.0, 2);
    m_sigmaLambda->setValue(0.0, 4);
    m_sigmaN->setValue(0.0, 4);
    m_sigmaN2->setValue(0.0, 4);
    m_sigmaT->setValue(0.0, 4);
    m_sigmaTheta->setValue(0.0, 4);
    m_tabs->setCurrent(0);
}

QString ThinFilmPage::runDescription() const {
    return QString("t %1 nm · n %2 · n₂ %3 · θ %4° · %5").arg(m_t->text(), m_n->text(), m_n2->text(), m_theta->text(),
                                                               LanguageManager::instance().text(m_tabs->current() == 1 ? "transmission" : "reflection"));
}

// ============================================================================
// 4. صفحة تجربة محزوز الحيود (Diffraction Grating)
// ============================================================================
GratingPage::GratingPage(AppContext* ctx, QWidget* parent)
    : ModelPage("Diffraction Grating", "Principal maxima of a transmission grating", "Diffraction Grating", ctx, parent) {
    addTabs({"Transmission", "Orders", "Resolution"});
    m_density = addField(QString::fromLatin1(FieldIds::gratingDensity), "Line density · N", "lines/cm", 5000, 0, false, true, 100);
    m_density->setToolTip("Line density in lines/cm. Grating spacing d = 1/N; maxima at d·sin θ = mλ.");
    m_lightSource = new QComboBox;
    populateLightSourceCombo(m_lightSource);
    m_fieldLayout->addWidget(labeled("Light source", m_lightSource));
    m_lambda = addField(QString::fromLatin1(FieldIds::wavelength), "Wavelength · λ₁", "nm", 600, 2);
    m_lambda->setToolTip("Primary wavelength λ₁ in nm. Angular spread scales with λ/d.");
    connect(m_lightSource, &QComboBox::activated, this, [this] {
        const double wavelength = m_lightSource->currentData().toDouble();
        if (wavelength > 0.0) m_lambda->setValue(wavelength, 2);
        apply(false);
    });
    connect(m_lambda, &UnitField::edited, this, [this] {
        bool ok = false;
        const double wavelength = m_lambda->value(&ok);
        if (ok && std::fabs(m_lightSource->currentData().toDouble() - wavelength) > 1e-9) {
            selectLightSourceForWavelength(m_lightSource, wavelength);
            updateCanvas();
        }
    });

    // مفتاح تفعيل/إيقاف طول موجي ثانٍ (λ2) لرسم مروحة أهداب ثانية منفصلة
    m_lambda2On = new ToggleBar("Second wavelength");
    m_lambda2On->setObjectName("gratingLambda2On");
    m_lambda2On->setProperty("persistentStateKey", QStringLiteral("Second wavelength"));
    m_lambda2On->setToolTip("Show a second wavelength λ₂ as its own order fan. Off forces λ₂ to 0 nm (single wavelength).");
    m_fieldLayout->addWidget(m_lambda2On);
    m_lambda2 = addField(QString::fromLatin1(FieldIds::gratingLambda2), "Second wavelength · λ₂ (0 = off)", "nm", 0.0, 2);
    m_lambda2->setToolTip("Optional second wavelength λ₂ (nm). Set 0 to disable; two wavelengths show separate order fans.");
    m_lambda2->setEnabled(false);
    connect(m_lambda2On, &QCheckBox::toggled, this, [this](bool on) {
        m_lambda2->setEnabled(on);
        if (!on) m_lambda2->setValue(0.0, 2);
        else if (m_lambda2->value() == 0.0) m_lambda2->setValue(600.0, 2);
        apply(false);
    });

    m_order = addField(QString::fromLatin1(FieldIds::order), "Selected order · m", "order", 1, 0, true, true, 1);
    m_order->setToolTip("Diffraction order m. Peak angle from d·sin θ = mλ.");
    m_slits = addField(QString::fromLatin1(FieldIds::illuminatedSlits), "Illuminated slit count · M", "slits", 20, 0, false, true, 1);
    m_slits->setToolTip("Number M of illuminated slits. Resolution R = m·M; peak width ∝ 1/M.");
    m_incidence = addCombo("Incidence", {"Normal · 0.00°", "15.00°", "30.00°"}, {0, 15, 30});
    m_incidence->setObjectName(QString::fromLatin1(FieldIds::gratingIncidence));
    m_incidence->setToolTip("Angle of incidence; shifts all orders via the grating equation.");

    // عدم اليقين لتبويب Transmission
    m_sigmaDensity = new UnitField; m_sigmaLambda = new UnitField("nm"); m_sigmaIncidence = new UnitField("°");
    m_sigmaDensity->setObjectName(FieldIds::sigmaGratingDensity);
    m_sigmaLambda->setObjectName(FieldIds::sigmaGratingWavelength);
    m_sigmaIncidence->setObjectName(FieldIds::sigmaGratingIncidence);
    bind(QString::fromLatin1(FieldIds::sigmaGratingDensity), m_sigmaDensity);
    bind(QString::fromLatin1(FieldIds::sigmaGratingWavelength), m_sigmaLambda);
    bind(QString::fromLatin1(FieldIds::sigmaGratingIncidence), m_sigmaIncidence);

    // سيناريوهات جاهزة للمحزوز
    auto* presetGrid = new QGridLayout;
    presetGrid->setHorizontalSpacing(ThemeManager::space(UiSpace::Compact));
    presetGrid->setVerticalSpacing(ThemeManager::space(UiSpace::Compact));
    presetGrid->setColumnStretch(0, 1);
    presetGrid->setColumnStretch(1, 1);
    int presetIndex = 0;
    auto makePreset = [&](const QString& label, double density, double lambda, int order, int slits, int tabIdx) {
        auto* b = presetButton(label, label, ThemeManager::scaled(30), QSizePolicy::Fixed);
        connect(b, &QPushButton::clicked, this, [this, density, lambda, order, slits, tabIdx] {
            m_syncing = true;
            m_density->setValue(density, 0);
            m_lambda->setValue(lambda, 2);
            selectLightSourceForWavelength(m_lightSource, lambda, false);
            m_order->setValue(order, 0);
            m_slits->setValue(slits, 0);
            m_tabs->setCurrent(tabIdx);
            m_uncertaintyPanel->setVisible(tabIdx != 2);
            m_resolutionUncertaintyPanel->setVisible(tabIdx == 2);
            m_syncing = false;
            apply(false);
        });
        presetGrid->addWidget(b, presetIndex / 2, presetIndex % 2);
        ++presetIndex;
        return b;
    };
    m_presetStandard = makePreset("5000 /cm · m=1", 5000.0, 600.0, 1, 20, 0);
    m_presetHighDensity = makePreset("600 /mm · m=2", 6000.0, 532.0, 2, 20, 0);
    m_presetResolution = makePreset("Resolution tab", 5000.0, 600.0, 1, 20, 2);
    foldout(m_fieldLayout, "Presets", presetGrid, QStringLiteral("experimentFoldout"));

    m_uncertaintyPanel = uncertaintyInputs({{"σ(N)", m_sigmaDensity}, {"σ(λ)", m_sigmaLambda}, {"σ(θᵢ)", m_sigmaIncidence}});
    m_fieldLayout->addWidget(m_uncertaintyPanel);
    m_sigmaDensity->setToolTip("Standard uncertainty (1σ) on N. Enter 0 to treat the density as exact.");
    m_sigmaLambda->setToolTip("Standard uncertainty (1σ) on λ₁ in nm. Enter 0 to treat the wavelength as exact.");
    m_sigmaIncidence->setToolTip("Standard uncertainty (1σ) on the incidence angle in degrees.");
    for (auto* field : {m_sigmaDensity, m_sigmaLambda, m_sigmaIncidence})
        connect(field, &UnitField::edited, this, [this] { apply(false); });

    // عدم اليقين الخاص بتبويب القدرة التحليلية (Resolution)
    m_sigmaResDensity = new UnitField; m_sigmaResLambda = new UnitField("nm");
    m_sigmaResDensity->setObjectName(FieldIds::sigmaGratingResolutionDensity);
    m_sigmaResLambda->setObjectName(FieldIds::sigmaGratingResolutionLambda);
    bind(QString::fromLatin1(FieldIds::sigmaGratingResolutionDensity), m_sigmaResDensity);
    bind(QString::fromLatin1(FieldIds::sigmaGratingResolutionLambda), m_sigmaResLambda);
    for (UnitField* sigma : {m_sigmaResDensity, m_sigmaResLambda})
        sigma->setToolTip("Standard uncertainty (1σ) on this measurement. Enter 0 to treat it as exact.");
    m_resolutionUncertaintyPanel = uncertaintyInputs({{"σ(N) res.", m_sigmaResDensity}, {"σ(λ) res.", m_sigmaResLambda}});
    m_fieldLayout->addWidget(m_resolutionUncertaintyPanel);
    for (UnitField* field : {m_sigmaResDensity, m_sigmaResLambda})
        connect(field, &UnitField::edited, this, [this] { apply(false); });
    m_resolutionUncertaintyPanel->setVisible(false);

    connect(m_tabs, &ModeTabs::currentChanged, this, [this](int tab) {
        const bool resolution = tab == 2;
        m_uncertaintyPanel->setVisible(!resolution);
        m_resolutionUncertaintyPanel->setVisible(resolution);
        m_lambda2On->setVisible(!resolution);
        m_lambda2->parentWidget()->setVisible(!resolution);
    });

    m_canvas = new GratingCanvas;
    connect(m_canvas, &GratingCanvas::lineDensityChanged, this, [this](double density) {
        m_density->setValue(std::clamp(density, 100.0, 6000.0), 0);
        scheduleApply();
    });
    build("Grating / angular observation screen", m_canvas, "Diffracted intensity vs angle", "N is line density, not slit count. Drag the amber adjacent-slit handle to change N; slit count M narrows the peaks. Orders: every allowed peak. Resolution: R = m·M.");
    auto* gratingHelpBtn = helpButton(this, "How to use — Diffraction Grating",
        "<h3>Diffraction Grating</h3>"
        "<p><b>N:</b> line density in lines/cm. Grating spacing $d = 1/N$; maxima at $d·sin θ = mλ$.</p>"
        "<p><b>λ₁ / λ₂:</b> wavelength(s) in nm. Two wavelengths show separate order fans.</p>"
        "<p><b>m:</b> selected diffraction order.</p>"
        "<p><b>M:</b> illuminated slit count. Resolution $R = m·M$; peak width ∝ $1/M$.</p>"
        "<p>Presets for standard/high-density gratings and the resolution tab.</p>");
    m_diagram->addHeaderWidget(gratingHelpBtn);
    reset();
}

ModelReport GratingPage::compute(const ReportContext& ctx) {
    if (m_tabs->current() == 2) {
        GratingResolutionInput res;
        res.linesPerCm = m_density->value(); res.lambdaNm = m_lambda->value();
        res.order = std::max(1.0, m_order->value()); res.slits = m_slits->value();
        res.sigmaLinesPerCm = m_sigmaResDensity->value();
        res.sigmaLambdaNm = m_sigmaResLambda->value();
        return WE::gratingResolution(res, ctx);
    }
    const double lambda2 = (m_lambda2On && m_lambda2On->isChecked()) ? m_lambda2->value() : 0.0;
    return WE::grating({m_density->value(), m_lambda->value(), lambda2, m_order->value(), m_slits->value(),
                        m_incidence->currentData().toDouble(),
                        m_sigmaDensity->value(), m_sigmaLambda->value(), m_sigmaIncidence->value(),
                        m_tabs->current() == 1}, ctx);
}

void GratingPage::updateCanvas() {
    const int tab = m_tabs->current();
    const bool orders = tab == 1;
    const bool whiteLight = m_lightSource && m_lightSource->currentData().toDouble() == 0.0;
    const double lambda2 = (m_lambda2On && m_lambda2On->isChecked()) ? m_lambda2->value() : 0.0;
    GratingInput input{m_density->value(), m_lambda->value(), lambda2, m_order->value(), m_slits->value(),
                       m_incidence->currentData().toDouble(),
                       m_sigmaDensity->value(), m_sigmaLambda->value(), m_sigmaIncidence->value(), orders};
    input.resolutionMode = tab == 2;
    m_canvas->setInput(input, whiteLight);
    retitle(tab == 2 ? "Grating / two lines one Rayleigh step apart" : orders ? "Grating / every propagating order" : "Grating / angular observation screen",
            tab == 2 ? "Single line and a just-resolved pair" : orders ? "Order angles and where every peak sits" : "Diffracted intensity vs angle");
}

void GratingPage::startExperimentMotion() {
    if (m_canvas) m_canvas->startSimulation();
}

void GratingPage::stopExperimentMotion() {
    if (m_canvas) m_canvas->stopSimulation();
    if (m_stop) m_stop->setEnabled(false);
}

void GratingPage::resetFields() {
    m_density->setValue(5000, 0);
    m_lambda->setValue(600, 2);
    selectLightSourceForWavelength(m_lightSource, 600.0, false);
    m_lambda2->setValue(0.0, 2);
    m_order->setValue(1, 0);
    m_slits->setValue(20, 0);
    m_incidence->setCurrentIndex(0);
    { const QSignalBlocker block(m_lambda2On); m_lambda2On->setChecked(false); }
    m_lambda2->setEnabled(false);
    m_sigmaDensity->setValue(0.0, 4);
    m_sigmaLambda->setValue(0.0, 4);
    m_sigmaIncidence->setValue(0.0, 4);
    m_sigmaResDensity->setValue(0.0, 4);
    m_sigmaResLambda->setValue(0.0, 4);
    m_tabs->setCurrent(0);
    m_uncertaintyPanel->setVisible(true);
    m_resolutionUncertaintyPanel->setVisible(false);
    m_lambda2On->setVisible(true);
    m_lambda2->parentWidget()->setVisible(true);
    if (m_canvas) m_canvas->resetSimulation();
}

QString GratingPage::runDescription() const {
    const int tab = m_tabs->current();
    const QString lambda2 = (m_lambda2On && m_lambda2On->isChecked()) ? m_lambda2->text() : QStringLiteral("0");
    return QString("%1 %2 · N %3 /cm · λ₁ %4 nm · λ₂ %5 nm · %6").arg(LanguageManager::instance().text("order"),
                                                   m_order->text(), m_density->text(), m_lambda->text(), lambda2,
                                                   LanguageManager::instance().text(tab == 2 ? "resolution" : tab == 1 ? "orders" : "transmission"));
}

// ============================================================================
// 5. صفحة تجربة حيود الشق المفرد (Single-Slit Diffraction)
// ============================================================================
SingleSlitPage::SingleSlitPage(AppContext* ctx, QWidget* parent)
    : ModelPage("Single-Slit Diffraction", "First minimum and central maximum width", "Single-Slit Diffraction", ctx, parent) {
    addTabs({"Intensity", "Geometry", "Envelope"});
    m_lightSource = new QComboBox;
    populateLightSourceCombo(m_lightSource);
    selectLightSourceForWavelength(m_lightSource, 500.0, false); // the λ field below starts at 500 nm
    m_fieldLayout->addWidget(labeled("Light source", m_lightSource));
    m_width = addField(QString::fromLatin1(FieldIds::slitWidth), "Slit width · a", "mm", 0.1, 4, false, true, 0.01);
    m_width->setToolTip("Slit opening width a in mm. The drawn aperture changes with a; first minimum at sin θ = λ/a and central width ∝ λ/a.");
    m_lambda = addField(QString::fromLatin1(FieldIds::wavelength), "Wavelength · λ", "nm", 500, 2);
    m_lambda->setToolTip("Wavelength λ in nm. Changes the diffraction color and fringe scale; first minimum at sin θ = λ/a.");
    connect(m_lightSource, &QComboBox::activated, this, [this] {
        const double wavelength = m_lightSource->currentData().toDouble();
        if (wavelength > 0.0) m_lambda->setValue(wavelength, 2);
        apply(false);
    });
    connect(m_lambda, &UnitField::edited, this, [this] {
        bool ok = false;
        const double wavelength = m_lambda->value(&ok);
        if (ok && std::fabs(m_lightSource->currentData().toDouble() - wavelength) > 1e-9) {
            selectLightSourceForWavelength(m_lightSource, wavelength);
            updateCanvas(); // repaint after the selector switches to Custom λ
        }
    });
    m_screen = addField(QString::fromLatin1(FieldIds::screenDistance), "Screen distance · L", "m", 1.0, 4);
    m_screen->setToolTip("Slit-to-screen distance L in m. The screen moves on the bench and the minima spread with L.");
    m_separation = addField(QString::fromLatin1(FieldIds::slitSeparation), "Second slit · d (envelope tab)", "mm", 0.4, 4);
    m_separation->setToolTip("Center-to-center spacing d for the two finite-width slits on the Envelope tab. It moves the drawn slit pair and changes the interference fringes; d is unused when sinc²-only is selected.");

    auto* presetGrid = new QGridLayout;
    presetGrid->setHorizontalSpacing(ThemeManager::space(UiSpace::Compact));
    presetGrid->setVerticalSpacing(ThemeManager::space(UiSpace::Compact));
    presetGrid->setColumnStretch(0, 1);
    presetGrid->setColumnStretch(1, 1);
    int presetIndex = 0;
    auto makePreset = [&](const QString& label, double width, double lambda, double screen, int tabIdx) {
        auto* b = presetButton(label, label, ThemeManager::scaled(32), QSizePolicy::Fixed);
        connect(b, &QPushButton::clicked, this, [this, width, lambda, screen, tabIdx] {
            m_syncing = true;
            m_width->setValue(width, 4);
            m_lambda->setValue(lambda, 2);
            selectLightSourceForWavelength(m_lightSource, lambda, false);
            m_screen->setValue(screen, 4);
            m_showEnvelopeOnly->setChecked(false);
            m_tabs->setCurrent(tabIdx);
            m_envelopeDiagramOptions->setVisible(tabIdx == 2);
            m_showEnvelopeOnly->setVisible(tabIdx == 2);
            m_exactGeom->setEnabled(tabIdx != 2);
            m_separation->parentWidget()->setVisible(tabIdx == 2 && !m_showEnvelopeOnly->isChecked());
            m_syncing = false;
            apply(false);
        });
        presetGrid->addWidget(b, presetIndex / 2, presetIndex % 2);
        ++presetIndex;
        return b;
    };
    m_presetStandard = makePreset("a = 0.1 mm", 0.1, 500.0, 1.0, 0);
    m_presetGeometry = makePreset("Geometry", 0.1, 500.0, 1.0, 1);
    m_presetEnvelope = makePreset("Envelope", 0.1, 500.0, 1.0, 2);
    (void)makePreset("Narrow slit · wide pattern", 0.02, 500.0, 1.0, 0);
    (void)makePreset("Wide slit · narrow pattern", 0.5, 500.0, 1.0, 0);
    foldout(m_fieldLayout, "Presets", presetGrid, QStringLiteral("experimentFoldout"));

    m_wave = addCombo("Incident wave", {"Plane · coherent"}, {0});
    m_wave->setToolTip("Incident wave. A monochromatic plane wave locks the phase across the slit, producing the sinc² Fraunhofer pattern with true zeros. The White light source sums that pattern over the visible bands (the bands are mutually incoherent), so the minima wash out into a rainbow-edged central maximum.");
    m_scale = addCombo("Intensity scale", {"Normalized · I/I₀"}, {0});
    m_scale->setToolTip("Intensity scale. The pattern is normalised to the central maximum (I₀ = 1), so side lobes read as fractions of the peak — the first side lobe is only about 4.7%. No absolute intensity is modelled.");
    m_exactGeom = addCombo("Geometry model", {"Exact · tan(asin(λ/a))", "Small-angle · ≈ 2Lλ/a"}, {1, 0});
    m_exactGeom->setToolTip("Geometry model. Exact places minima at y = L·tan(asin(mλ/a)); small-angle uses y ≈ mLλ/a. The approximation is trustworthy while θ₁ stays below about 10° (λ/a ≲ 0.17) — compare the two widths on the Geometry tab to see the drift.");

    m_centralZoom = new ToggleBar("Central-lobe zoom");
    m_centralZoom->setObjectName("singleSlitCentralZoom");
    m_centralZoom->setProperty("persistentStateKey", QStringLiteral("Central-lobe zoom"));
    m_centralZoom->setToolTip("Zoom the intensity/envelope chart to ±1.6θ₁ so the central maximum fills the plot; side lobes fall outside the frame. Off spans ±4.2θ₁ (Intensity) or ±3.2θ₁ (Envelope) so the side lobes stay visible.");
    m_fieldLayout->addWidget(m_centralZoom);
    connect(m_centralZoom, &QCheckBox::toggled, this, [this](bool) { apply(false); });

    m_animateLight = new ToggleBar("Animate light");
    m_animateLight->setObjectName("singleSlitAnimateLight");
    m_animateLight->setProperty("persistentStateKey", QStringLiteral("Animate light"));
    m_animateLight->setToolTip("Animate laser glow, traveling wavefronts and the light reaching the screen. Turn off for a still diagram.");
    m_animateLight->setChecked(true);
    m_fieldLayout->addWidget(m_animateLight);

    m_showEnvelopeOnly = new ToggleBar("Show sinc² envelope only");
    m_showEnvelopeOnly->setObjectName("showEnvelopeOnly");
    m_showEnvelopeOnly->setProperty("persistentStateKey", QStringLiteral("Show sinc² envelope only"));
    m_showEnvelopeOnly->setToolTip("On the Envelope tab, show only the single-slit sinc² envelope without double-slit fringes.");
    m_showEnvelopeOnly->setChecked(false);
    m_showEnvelopeOnly->setVisible(false);
    m_envelopeDiagramOptions = diagramOptions("singleSlitDiagramOptions", {m_showEnvelopeOnly});
    m_envelopeDiagramOptions->hide();
    m_fieldLayout->addWidget(m_envelopeDiagramOptions);

    connect(m_tabs, &ModeTabs::currentChanged, this, [this] {
        const bool envelopeTab = m_tabs->current() == 2;
        m_envelopeDiagramOptions->setVisible(envelopeTab);
        m_showEnvelopeOnly->setVisible(envelopeTab);
        m_exactGeom->setEnabled(!envelopeTab);
        m_centralZoom->setEnabled(m_tabs->current() != 1);
        m_separation->parentWidget()->setVisible(envelopeTab && !m_showEnvelopeOnly->isChecked());
    });
    connect(m_showEnvelopeOnly, &QCheckBox::toggled, this, [this](bool envelopeOnly) {
        m_separation->parentWidget()->setVisible(m_tabs->current() == 2 && !envelopeOnly);
        apply(false);
    });

    m_sigmaWidth = new UnitField("mm"); m_sigmaLambda = new UnitField("nm");
    m_sigmaWidth->setObjectName(FieldIds::sigmaSlitWidth);
    m_sigmaLambda->setObjectName(FieldIds::sigmaSingleSlitLambda);
    bind(QString::fromLatin1(FieldIds::sigmaSlitWidth), m_sigmaWidth);
    bind(QString::fromLatin1(FieldIds::sigmaSingleSlitLambda), m_sigmaLambda);
    m_sigmaWidth->setToolTip("Standard uncertainty (1σ) on the slit width a (mm). It propagates into θ₁. Enter 0 to treat it as exact.");
    m_sigmaLambda->setToolTip("Standard uncertainty (1σ) on the wavelength λ (nm). It propagates into θ₁. Enter 0 to treat it as exact.");
    m_fieldLayout->addWidget(uncertaintyInputs({{"σ(a)", m_sigmaWidth}, {"σ(λ)", m_sigmaLambda}}));

    m_canvas = new SingleSlitCanvas;
    connect(m_animateLight, &QCheckBox::toggled, m_canvas, &SingleSlitCanvas::setAnimationEnabled);
    m_canvas->setAnimationEnabled(m_animateLight->isChecked());
    connect(m_canvas, &SingleSlitCanvas::screenDistanceChanged, this, [this](double distanceM) {
        m_screen->setValue(std::clamp(distanceM, 0.05, 10.0), 4);
        scheduleApply();
    });
    connect(m_canvas, &SingleSlitCanvas::slitSeparationChanged, this, [this](double separationMm) {
        m_separation->setValue(std::clamp(separationMm, 0.01, 5.0), 4);
        scheduleApply();
    });
    connect(m_canvas, &SingleSlitCanvas::slitWidthChanged, this, [this](double widthMm) {
        m_width->setValue(std::clamp(widthMm, 0.01, 0.5), 4);
        scheduleApply();
    });
    build("Slit / screen diffraction pattern", m_canvas, "Single-slit intensity vs angle", "Minima: a sin θ = mλ. Intensity: the envelope. Geometry: where each minimum lands. Envelope: two slits of width a — fringes inside the envelope, missing orders at d/a. Drag the screen horizontally for L, a slit-width edge/arrow for a, or a slit face / d handle vertically for d.");
    auto* slitHelpBtn = helpButton(this, "How to use — Single-Slit Diffraction",
        "<h3>Single-Slit Diffraction</h3>"
        "<p><b>a:</b> slit opening width in mm. First minimum at $sin θ = λ/a$; central width ∝ $λ/a$. Drag the slit-width arrow or a top/bottom edge vertically to change a.</p>"
        "<p><b>λ:</b> wavelength in nm; it sets the diffraction color and angular pattern.</p>"
        "<p><b>L:</b> slit-to-screen distance in m. Drag the screen horizontally to change L; the screen displacement and minimum spacing both respond.</p>"
        "<p><b>d:</b> center-to-center separation of the two finite-width slits (Envelope tab). Drag either slit face or the d dimension handle vertically to change d; fringes are nested inside the sinc² envelope, with missing orders when d/a is integer.</p>"
        "<p>Tabs: Intensity, Geometry, Envelope (two-slit finite-width). Exact/small-angle selection applies to the first two tabs; the Envelope tab uses the angular model. Bench distances and slit dimensions are schematic; the screen pattern uses a fixed ±25 mm span.</p>"
        "<p>The Envelope tab can show the double-slit fringes or isolate the sinc² envelope. Presets switch among the views. "
        "Model: Fraunhofer far-field diffraction ($a ≪ L$), monochromatic plane wave, ideal slit, scalar theory — intensity normalised to $I₀ = 1$.</p>");
    m_diagram->addHeaderWidget(slitHelpBtn);
    reset();
}

ModelReport SingleSlitPage::compute(const ReportContext& ctx) {
    if (m_tabs->current() == 2) {
        SingleSlitInput in;
        in.widthMm = m_width->value(); in.lambdaNm = m_lambda->value(); in.screenM = m_screen->value();
        in.separationMm = m_separation->value(); in.envelope = true;
        in.exactGeometry = true;
        in.centralZoom = m_centralZoom->isChecked();
        in.envelopeOnly = m_showEnvelopeOnly->isChecked();
        if (in.envelopeOnly) {
            ModelReport envelope = WE::singleSlit(in, ctx);
            if (!envelope.report.paused) {
                if (!envelope.report.parameters.empty()) envelope.report.parameters.back().second = "envelope-only";
                envelope.chart.legend = "Single-slit sinc² envelope only";
            }
            return envelope;
        }
        return WE::doubleSlitEnvelope(in, ctx);
    }
    SingleSlitInput in;
    in.widthMm = m_width->value(); in.lambdaNm = m_lambda->value(); in.screenM = m_screen->value();
    in.geometry = m_tabs->current() == 1; in.envelope = false; in.separationMm = m_separation->value();
    in.exactGeometry = m_exactGeom->currentData().toInt() == 1;
    in.centralZoom = m_centralZoom->isChecked();
    in.sigmaWidthMm = m_sigmaWidth ? m_sigmaWidth->value() : 0.0;
    in.sigmaLambdaNm = m_sigmaLambda ? m_sigmaLambda->value() : 0.0;
    return WE::singleSlit(in, ctx);
}

void SingleSlitPage::updateCanvas() {
    const int tab = m_tabs->current();
    const bool geometry = tab == 1;
    const bool exact = m_exactGeom->currentData().toInt() == 1;
    SingleSlitInput in;
    in.widthMm = m_width->value(); in.lambdaNm = m_lambda->value(); in.screenM = m_screen->value();
    in.geometry = geometry; in.envelope = tab == 2; in.separationMm = m_separation->value(); in.exactGeometry = in.envelope || exact;
    in.centralZoom = m_centralZoom->isChecked();
    in.envelopeOnly = in.envelope && m_showEnvelopeOnly->isChecked();
    const bool whiteLight = m_lightSource && m_lightSource->currentData().toDouble() == 0.0;
    m_canvas->setInput(in, whiteLight);
    retitle(tab == 2 ? "Two slits / fringes inside the envelope" : geometry ? "Slit / where the minima land" : "Slit / screen diffraction pattern",
            tab == 2 ? "Fringes and the slit envelope" : geometry ? "Minimum position vs order" : "Single-slit intensity vs angle");
}

void SingleSlitPage::resetFields() {
    m_width->setValue(0.1, 4);
    m_lambda->setValue(500, 2);
    selectLightSourceForWavelength(m_lightSource, 500.0, false);
    m_screen->setValue(1.0, 4);
    m_separation->setValue(0.4, 4);
    if (m_sigmaWidth) m_sigmaWidth->setValue(0.0, 4);
    if (m_sigmaLambda) m_sigmaLambda->setValue(0.0, 4);
    m_wave->setCurrentIndex(0);
    m_scale->setCurrentIndex(0);
    m_exactGeom->setCurrentIndex(0);
    m_showEnvelopeOnly->setChecked(false);
    { const QSignalBlocker blockZoom(m_centralZoom); m_centralZoom->setChecked(false); }
    m_centralZoom->setEnabled(true);
    m_animateLight->setChecked(true);
    m_tabs->setCurrent(0);
    m_envelopeDiagramOptions->setVisible(false);
    m_showEnvelopeOnly->setVisible(false);
    m_exactGeom->setEnabled(true);
    m_separation->parentWidget()->setVisible(false);
}

QString SingleSlitPage::runDescription() const {
    const int tab = m_tabs->current();
    const auto& language = LanguageManager::instance();
    QString description = QString("a %1 mm · λ %2 nm · L %3 m · %4")
        .arg(m_width->text(), m_lambda->text(), m_screen->text(),
             language.text(tab == 2 ? "envelope" : tab == 1 ? "geometry" : "intensity"));
    if (tab == 2) {
        if (m_showEnvelopeOnly->isChecked())
            description += QString(" · ") + language.text("sinc² envelope only · d unused");
        else
            description += QString(" · d %1 mm · ").arg(m_separation->text()) + language.text("double-slit fringes");
    }
    description += QString(" · ") + language.text(tab == 2 ? "exact angular geometry" :
        (m_exactGeom->currentData().toInt() == 1 ? "exact geometry" : "small-angle geometry"));
    return description;
}

void SingleSlitPage::startExperimentMotion() {
    if (m_canvas) m_canvas->startSimulation();
}

void SingleSlitPage::stopExperimentMotion() {
    if (m_canvas) m_canvas->stopSimulation();
    if (m_stop) m_stop->setEnabled(false);
}

// ============================================================================
// 6. صفحة تجربة قانون مالوس للاستقطاب (Malus' law)
// ============================================================================
PolarizationPage::PolarizationPage(AppContext* ctx, QWidget* parent)
    : ModelPage("Malus' law", "Polarization", "Malus' law", ctx, parent) {
    setLegacyStateExperiment("Polarization (Malus & Brewster)");
    m_beam = addCombo("Incident beam", {"Unpolarized", "Polarized"}, {1, 0});
    m_beam->setToolTip("Incident beam: unpolarized (half intensity through first polarizer) or already polarized.");
    m_intensity = addField(QString::fromLatin1(FieldIds::incidentIntensity), "Before polarizer · Iᵢₙ", "W/m²", 100, 2);
    m_intensity->setToolTip("Incident intensity I_in in W/m² before the first polarizer.");
    m_angle = addField(QString::fromLatin1(FieldIds::relativeAngle), "Relative axis angle · θ", "°", 60, 2, false, true, 1);
    m_angle->setToolTip("Analyzer axis angle θ relative to the first polarizer in °. Through the middle polarizer: I = I₁·cos²(θ − θ₂).");
    m_middleAngle = addField(QString::fromLatin1(FieldIds::polarMiddleAngle), "Middle polarizer · θ₂", "°", 0.0, 2, false, true, 1);
    m_middleAngle->setToolTip("Middle polarizer axis angle θ₂ relative to the first polarizer, in °. Three polarizers: I₁ = I₀·cos²θ₂, then I = I₁·cos²(θ − θ₂). At 45° between crossed polarizers the middle one lets light through.");
    m_wavePlate = addCombo("Wave plate", {"No wave plate", "Quarter-wave plate", "Half-wave plate"}, {0, 1, 2});
    m_plateAxis = addField(QString::fromLatin1(FieldIds::polarPlateAxis), "Plate axis · θp", "°", 45, 2, false, true, 1);
    m_plateAxis->setToolTip("Wave plate fast axis θp in degrees, measured from the first polarizer axis. A quarter-wave plate at 45° turns linear polarization into circular polarization.");
    m_sigmaAngle = new UnitField("°");
    m_sigmaAngle->setObjectName(FieldIds::sigmaPolarAngle);
    bind(QString::fromLatin1(FieldIds::sigmaPolarAngle), m_sigmaAngle);
    m_fieldLayout->addWidget(uncertaintyInputs({{"σ(θ)", m_sigmaAngle}}));

    auto* presetGrid = new QGridLayout;
    presetGrid->setHorizontalSpacing(ThemeManager::space(UiSpace::Compact));
    presetGrid->setVerticalSpacing(ThemeManager::space(UiSpace::Compact));
    presetGrid->setColumnStretch(0, 1);
    presetGrid->setColumnStretch(1, 1);
    const auto makePreset = [this, presetGrid](const QString& label, double intensity,
                                               double angle, double middleAngle, bool unpolarized,
                                               int index) {
        auto* button = presetButton(label, label, ThemeManager::scaled(30), QSizePolicy::Fixed);
        connect(button, &QPushButton::clicked, this,
                [this, intensity, angle, middleAngle, unpolarized] {
            m_intensity->setValue(intensity, 2);
            m_angle->setValue(angle, 2);
            m_middleAngle->setValue(middleAngle, 2);
            m_beam->setCurrentIndex(unpolarized ? 0 : 1);
            apply(false);
        });
        presetGrid->addWidget(button, index / 2, index % 2);
    };
    makePreset("Malus · θ=60°", 100.0, 60.0, 0.0, true, 0);
    makePreset("Three polarizers · crossed + 45°", 100.0, 90.0, 45.0, true, 1);
    foldout(m_fieldLayout, "Presets", presetGrid, QStringLiteral("experimentFoldout"));

    m_canvas = new PolarizationCanvas;
    connect(m_canvas, &PolarizationCanvas::middleAngleChanged, this, [this](double deg) {
        m_middleAngle->setValue(std::clamp(deg, 0.0, 90.0), 2);
        apply(false);
    });
    connect(m_canvas, &PolarizationCanvas::analyzerAngleChanged, this, [this](double deg) {
        m_angle->setValue(std::clamp(deg, 0.0, 90.0), 2);
        apply(false);
    });
    build("A / MALUS · AXIS ROTATION", m_canvas, "Intensity vs relative angle", m_angle->toolTip());
    auto* help = helpButton(this, "How to use — Polarization",
        "<h3>Malus' law</h3>"
        "<p>Incident beam: unpolarized (half intensity through first polarizer) or already polarized.</p>"
        "<p>Incident intensity I_in in W/m² before the first polarizer.</p>"
        "<p>Middle polarizer axis angle θ₂ relative to the first polarizer, in °. Three polarizers: $I₁ = I₀·cos²θ₂$, then $I = I₁·cos²(θ − θ₂)$. At 45° between crossed polarizers the middle one lets light through.</p>"
        "<p>Analyzer axis angle θ relative to the first polarizer in °. Through the middle polarizer: $I = I₁·cos²(θ − θ₂)$.</p>"
        "<p>Malus · θ=60°</p>"
        "<p>Three polarizers · crossed + 45°</p>");
    m_diagram->addHeaderWidget(help);
    reset();
}

ModelReport PolarizationPage::compute(const ReportContext& ctx) {
    PolarizationInput in;
    in.incidentIntensity = m_intensity->value();
    in.angleDeg = m_angle->value();
    in.middleAngleDeg = m_middleAngle->value();
    in.sigmaAngleDeg = m_sigmaAngle->value();
    in.unpolarized = m_beam->currentData().toDouble() > 0.5;
    in.wavePlate = static_cast<int>(m_wavePlate->currentData().toDouble());
    in.plateAxisDeg = m_plateAxis->value();
    ModelReport model = WE::polarization(in, ctx);
    // إزالة سجل ومعاملات بروستر (n1, n2) لأن صفحة قانون مالوس تعرض أرقام مالوس فقط
    if (model.report.registers.size() > 1) model.report.registers.resize(1);
    auto& parameters = model.report.parameters;
    parameters.erase(std::remove_if(parameters.begin(), parameters.end(),
                                    [](const auto& parameter) {
                                        return parameter.first == "n₁" || parameter.first == "n₂";
                                    }),
                     parameters.end());
    return model;
}

void PolarizationPage::updateCanvas() {
    PolarizationInput in;
    in.incidentIntensity = m_intensity->value();
    in.angleDeg = m_angle->value();
    in.middleAngleDeg = m_middleAngle->value();
    in.sigmaAngleDeg = m_sigmaAngle->value();
    in.unpolarized = m_beam->currentData().toDouble() > 0.5;
    in.wavePlate = static_cast<int>(m_wavePlate->currentData().toDouble());
    in.plateAxisDeg = m_plateAxis->value();
    m_canvas->setInput(in);
    retitle("A / MALUS · AXIS ROTATION", "Intensity vs relative angle");
}

void PolarizationPage::startExperimentMotion() {
    if (m_canvas) m_canvas->startSimulation();
}

void PolarizationPage::stopExperimentMotion() {
    if (m_canvas) m_canvas->stopSimulation();
    if (m_stop) m_stop->setEnabled(false);
}

void PolarizationPage::resetFields() {
    m_beam->setCurrentIndex(0);
    m_intensity->setValue(100, 2);
    m_angle->setValue(60, 2);
    m_middleAngle->setValue(0.0, 2);
    m_wavePlate->setCurrentIndex(0);
    m_plateAxis->setValue(45, 2);
    m_sigmaAngle->setValue(0.0, 4);
}

QString PolarizationPage::runDescription() const {
    return QString("θ %1° · θ₂ %2° · Iᵢₙ %3 W/m² · %4")
        .arg(m_angle->text(), m_middleAngle->text(), m_intensity->text(),
             LanguageManager::instance().text("Malus"));
}

// ============================================================================
// 7. صفحة تجربة زاوية بروستر (Brewster angle)
// ============================================================================
BrewsterPage::BrewsterPage(AppContext* ctx, QWidget* parent)
    : ModelPage("Brewster angle", "Polarization", "Brewster angle", ctx, parent) {
    setLegacyStateExperiment("Polarization (Malus & Brewster)");
    m_n1 = addField(QString::fromLatin1(FieldIds::refractiveIndex1), "Incident index · n₁ (air)", "", 1.0, 4, false, true, 0.01);
    m_n1->setToolTip("Incident medium index n₁ (air ≈ 1.0). Brewster: tan θ_B = n₂/n₁.");
    m_n2 = addField(QString::fromLatin1(FieldIds::refractiveIndex2), "Transmitted index · n₂", "", 1.5, 4, false, true, 0.01);
    m_n2->setToolTip("Transmitted medium index n₂. Brewster angle θ_B = atan(n₂/n₁), where R_p = 0.");
    m_incidence = new UnitField("°");
    m_incidence->setObjectName(QString::fromLatin1(FieldIds::polarIncidenceAngle));
    m_incidence->setSpinner(true, 1.0);
    m_incidence->setValue(std::atan(1.5) * 180.0 / std::numbers::pi, 2);
    m_incidence->setSlider(0.0, 90.0, 0.1, 2);
    m_incidence->setToolTip("Incidence angle θᵢ from the normal. Drag the incident or reflected ray to explore reflectance away from Brewster's angle.");
    bind(QString::fromLatin1(FieldIds::polarIncidenceAngle), m_incidence);
    connect(m_incidence, &UnitField::edited, this, [this] { apply(false); });
    m_fieldLayout->addWidget(labeled("Incidence angle · θᵢ", m_incidence));

    m_sigmaN1 = new UnitField;
    m_sigmaN2 = new UnitField;
    m_sigmaN1->setObjectName(FieldIds::sigmaPolarIndex1);
    m_sigmaN2->setObjectName(FieldIds::sigmaPolarIndex2);
    bind(QString::fromLatin1(FieldIds::sigmaPolarIndex1), m_sigmaN1);
    bind(QString::fromLatin1(FieldIds::sigmaPolarIndex2), m_sigmaN2);
    m_fieldLayout->addWidget(uncertaintyInputs({{"σ(n₁)", m_sigmaN1}, {"σ(n₂)", m_sigmaN2}}));

    auto* presetGrid = new QGridLayout;
    presetGrid->setHorizontalSpacing(ThemeManager::space(UiSpace::Compact));
    presetGrid->setVerticalSpacing(ThemeManager::space(UiSpace::Compact));
    presetGrid->setColumnStretch(0, 1);
    presetGrid->setColumnStretch(1, 1);
    auto* airGlass = presetButton("Brewster · air→glass", "Brewster · air→glass",
                                  ThemeManager::scaled(30), QSizePolicy::Fixed);
    connect(airGlass, &QPushButton::clicked, this, [this] {
        m_n1->setValue(1.0, 4);
        m_n2->setValue(1.5, 4);
        m_incidence->setValue(std::atan(1.5) * 180.0 / std::numbers::pi, 2);
        apply(false);
    });
    presetGrid->addWidget(airGlass, 0, 0);
    foldout(m_fieldLayout, "Presets", presetGrid, QStringLiteral("experimentFoldout"));

    m_canvas = new PolarizationCanvas;
    connect(m_canvas, &PolarizationCanvas::brewsterIncidenceAngleChanged, this, [this](double deg) {
        m_incidence->setValue(std::clamp(deg, 0.0, 90.0), 2);
        apply(false);
    });
    build("Fresnel interface / Brewster reference", m_canvas,
          "p-polarized reflectance vs incidence", m_incidence->toolTip());
    auto* help = helpButton(this, "How to use — Polarization",
        "<h3>Brewster angle</h3>"
        "<p>Incident medium index n₁ (air ≈ 1.0). Brewster: $tan θ_B = n₂/n₁$.</p>"
        "<p>Transmitted medium index n₂. Brewster angle $θ_B = atan(n₂/n₁)$, where R_p = 0.</p>"
        "<p>Incidence angle θᵢ from the normal. Drag the incident or reflected ray to explore reflectance away from Brewster's angle.</p>"
        "<p>Drag the incident or reflected ray to vary θᵢ. Brewster's angle θB remains the zero-Rp reference.</p>");
    m_diagram->addHeaderWidget(help);
    reset();
}

ModelReport BrewsterPage::compute(const ReportContext& ctx) {
    PolarizationInput in;
    in.incidenceAngleDeg = m_incidence->value();
    in.n1 = m_n1->value();
    in.n2 = m_n2->value();
    in.sigmaN1 = m_sigmaN1->value();
    in.sigmaN2 = m_sigmaN2->value();
    in.brewster = true;
    return WE::polarization(in, ctx);
}

void BrewsterPage::updateCanvas() {
    PolarizationInput in;
    in.incidenceAngleDeg = m_incidence->value();
    in.n1 = m_n1->value();
    in.n2 = m_n2->value();
    in.sigmaN1 = m_sigmaN1->value();
    in.sigmaN2 = m_sigmaN2->value();
    in.brewster = true;
    m_canvas->setInput(in);
    retitle("Fresnel interface / Brewster reference", "p-polarized reflectance vs incidence");
}

void BrewsterPage::startExperimentMotion() {
    if (m_canvas) m_canvas->startSimulation();
}

void BrewsterPage::stopExperimentMotion() {
    if (m_canvas) m_canvas->stopSimulation();
    if (m_stop) m_stop->setEnabled(false);
}

void BrewsterPage::resetFields() {
    m_n1->setValue(1.0, 4);
    m_n2->setValue(1.5, 4);
    m_incidence->setValue(std::atan(1.5) * 180.0 / std::numbers::pi, 2);
    m_sigmaN1->setValue(0.0, 4);
    m_sigmaN2->setValue(0.0, 4);
}

QString BrewsterPage::runDescription() const {
    return LanguageManager::instance().text(
        QStringLiteral("θᵢ %1° · n₁ %2 · n₂ %3 · Brewster")
            .arg(m_incidence->text(), m_n1->text(), m_n2->text()));
}

} // namespace phy104
