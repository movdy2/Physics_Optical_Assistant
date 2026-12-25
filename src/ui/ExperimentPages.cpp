// ============================================================================
// ملف التنفيذ الخاص بصفحات التجارب الفيزيائية (ExperimentPages)
// يتضمن 4 تجارب بصريات رئيسية:
//   1. الانكسار والانعكاس الكلي الداخلي (Refraction & TIR)
//   2. العدسات والمرايا الكروية (Lenses & Mirrors)
//   3. المنشور وتشتت الضوء (Prisms & Dispersion)
//   4. تداخل الموجات - تجربة الشق المزدوج ليونج (Wave Interference / Young's Double-Slit)
// ============================================================================

#include "ExperimentPages.h"
#include "FieldIds.h"
#include "AppContext.h"
#include "Components.h"
#include "LanguageManager.h"
#include "OpticsCanvases.h"
#include "ThemeManager.h"
#include "PhysicsCalculator.h"
#include "RefractionExperiment.h"
#include "ui_LensMirrorCenter.h"
#include "Uncertainty.h"

// مكتبات Qt لواجهة المستخدم (GUI) والتحكم في العناصر والرسوم
#include <QCheckBox>
#include <QComboBox>
#include <QGridLayout>
#include <QLabel>
#include <QHBoxLayout>
#include <QPushButton>
#include <QStackedWidget>
#include <QSizePolicy>
#include <QSignalBlocker>
#include <QSlider>
#include <QStandardItem>
#include <QStandardItemModel>
#include <QTabWidget>
#include <QToolButton>
#include <QVBoxLayout>
#include <QAbstractItemView>
#include <QHeaderView>
#include <QTableWidget>
#include <QTableWidgetItem>
// مكتبات C++ القياسية للعمليات الرياضية
#include <algorithm>
#include <cmath>
#include <numbers>

namespace phy104 {
// اختصارات للوصول السريع لتقارير التجارب والحسابات الفيزيائية
namespace ER = ExperimentReports;
namespace PC = PhysicsCalculator;

// Anonymous namespace: يحتوي على دوال مساعدة خاصة بهذا الملف فقط
namespace {

// تحويل std::string إلى QString للتعامل مع نصوص واجهة Qt
QString q(const std::string& s) { return QString::fromStdString(s); }

// استخراج الاسم المختصر للوسط البصري قبل علامة الفصل " · "
// مثال: "Glass · crown" -> "Glass"
QString shortName(const QString& name) { return name.section(" · ", 0, 0); }

// دالة مساعدة لإنشاء قائمة منسدلة (QComboBox) تحتوي على الأوساط البصرية الجاهزة
// includeAir: تحدد ما إذا كان سيتم تضمين "الهواء" في القائمة أم لا (يُستبعد عادةً في مادة المنشور)
QComboBox* mediaCombo(const OpticsPresets& presets, bool includeAir) {
    auto* c = new QComboBox;
    for (const auto& m : presets.media) {
        if (!includeAir && m.id == "air") continue;
        // إضافة اسم الوسط كنص ظاهر ومعرّفه (id) كبيانات مخفية
        c->addItem(q(m.name), q(m.id));
    }
    // إضافة خيار "Custom" للسماح للمستخدم بإدخال معامل انكسار مخصص يدوياً
    c->addItem("Custom", QString());
    return c;
}

} // namespace

// ============================================================================
// 1. صفحة تجربة الانكسار والانعكاس الكلي الداخلي (Refraction & TIR)
// ============================================================================
RefractionPage::RefractionPage(AppContext* ctx, QWidget* parent)
    : ExperimentPage("Refraction & TIR", "Snell's law and the critical angle", "Refraction & TIR", ctx, parent) {
    // تقسيم الصفحة إلى 3 أعمدة: أيسر للتحكم، أوسط للرسم والمخططات، أيمن للنتائج
    auto cols = addThreeColumns(330, 290, true);
    auto* controls = new Panel("Experiment controls");
    const ExperimentControlLayouts controlLayouts = createExperimentControls(controls, "refractionControlsScroll");
    cols.left->addWidget(controls, 1);

    // تبويبات التبديل بين وضع الانكسار العادي (Refraction) ووضع الانعكاس الكلي الداخلي (TIR)
    m_mode = new ModeTabs({"Refraction", "TIR"});
    m_mode->setProperty("persistentStateKey", QStringLiteral("Mode"));

    // القوائم المنسدلة لاختيار وسط السقوط (Incident) ووسط النفاذ (Transmitted)
    m_med1 = mediaCombo(ctx->presets, true);
    m_med1->setObjectName(QStringLiteral("refractionIncidentMedium"));
    m_med2 = mediaCombo(ctx->presets, true);
    m_med2->setObjectName(QStringLiteral("refractionTransmittedMedium"));

    // حقول إدخال معاملات الانكسار (n1, n2) وزاوية السقوط (theta1)
    m_n1 = new UnitField;  m_n1->setSpinner(true, 0.01);
    m_n2 = new UnitField;  m_n2->setSpinner(true, 0.01);
    m_theta = new UnitField("°");

    // حقول إدخال مقدار عدم اليقين القياسي (1σ) لكل متغير
    m_sigmaN1 = new UnitField; m_sigmaN2 = new UnitField; m_sigmaTheta = new UnitField("°");
    m_sigmaN1->setObjectName(FieldIds::sigmaRefractiveIndex1);
    m_sigmaN2->setObjectName(FieldIds::sigmaRefractiveIndex2);
    m_sigmaTheta->setObjectName(FieldIds::sigmaIncidentAngle);

    // ربط الحقول بمعرّفاتها (FieldIds) لحفظ واسترجاع الحالة أو التحقق من القيم
    bind(QString::fromLatin1(FieldIds::refractiveIndex1), m_n1); bind(QString::fromLatin1(FieldIds::refractiveIndex2), m_n2); bind(QString::fromLatin1(FieldIds::incidentAngle), m_theta);
    bind(QString::fromLatin1(FieldIds::sigmaRefractiveIndex1), m_sigmaN1); bind(QString::fromLatin1(FieldIds::sigmaRefractiveIndex2), m_sigmaN2);
    bind(QString::fromLatin1(FieldIds::sigmaIncidentAngle), m_sigmaTheta);

    // إضافة عناصر التحكم والتلميحات (ToolTips) إلى التخطيط الأيسر
    QVBoxLayout* f = controlLayouts.fields;
    f->addWidget(m_mode);
    m_mode->setToolTip("Refraction: Snell's law with two media.  TIR: total internal reflection (requires n₁ > n₂).");
    f->addWidget(labeled("Incident medium", m_med1));
    m_med1->setToolTip("Choose the incident medium preset, or Custom to enter n₁ manually.");
    f->addWidget(labeled("Refractive index · n₁", m_n1));
    m_n1->setToolTip("Refractive index of the incident medium (e.g. 1.50 for crown glass).");
    f->addWidget(labeled("Transmitted medium", m_med2));
    m_med2->setToolTip("Choose the transmitted medium preset, or Custom to enter n₂ manually.");
    f->addWidget(labeled("Refractive index · n₂", m_n2));
    m_n2->setToolTip("Refractive index of the transmitted medium (e.g. 1.00 for air).");
    f->addWidget(labeled("Incidence angle · θ₁", m_theta));
    m_theta->setToolTip("Angle of incidence measured from the surface normal, in degrees (0° ≤ θ₁ < 90°).");
    f->addWidget(uncertaintyInputs({{"σ(n₁)", m_sigmaN1}, {"σ(n₂)", m_sigmaN2}, {"σ(θ₁)", m_sigmaTheta}}));
    m_sigmaN1->setToolTip("Standard uncertainty (1σ) on n₁. Enter 0 to treat as exact.");
    m_sigmaN2->setToolTip("Standard uncertainty (1σ) on n₂. Enter 0 to treat as exact.");
    m_sigmaTheta->setToolTip("Standard uncertainty (1σ) on θ₁ in degrees. Enter 0 to treat as exact.");
    buildButtons(f, "SI units · angles in degrees", controlLayouts.actions);

    // ---- Preset scenarios (سيناريوهات جاهزة للتجربة السريعة) ---
    auto* presetGrid = new QGridLayout;
    presetGrid->setHorizontalSpacing(ThemeManager::space(UiSpace::Compact));
    presetGrid->setVerticalSpacing(ThemeManager::space(UiSpace::Compact));
    presetGrid->setColumnStretch(0, 1);
    presetGrid->setColumnStretch(1, 1);
    int presetIndex = 0;
    // دالة Lambda لإنشاء أزرار السيناريوهات الجاهزة وربطها بتحديث الأوساط والقيم
    auto makePreset = [&](const QString& label, const QString& incidentId, const QString& transmittedId,
                          double thetaVal, bool tir) {
        auto* b = presetButton(label, label, ThemeManager::scaled(30), QSizePolicy::Preferred, 0);
        connect(b, &QPushButton::clicked, this, [this, incidentId, transmittedId, thetaVal, tir] {
            const auto* incident = m_ctx->presets.findMedium(incidentId.toStdString());
            const auto* transmitted = m_ctx->presets.findMedium(transmittedId.toStdString());
            const int incidentIndex = m_med1->findData(incidentId);
            const int transmittedIndex = m_med2->findData(transmittedId);
            if (!incident || !transmitted || incidentIndex < 0 || transmittedIndex < 0) return;

            // Presets choose the media as well as the numeric indices: otherwise a Water→Air run
            // could be published with a glass name. ModeTabs::setCurrent() does not notify, so keep
            // the transition tracker in sync explicitly to restore the right default angle next time.
            m_mode->setCurrent(tir ? 1 : 0);
            m_lastModeTir = tir;
            m_med1->setCurrentIndex(incidentIndex);
            m_med2->setCurrentIndex(transmittedIndex);
            m_n1->setValue(incident->n);
            m_n2->setValue(transmitted->n);
            m_theta->setValue(thetaVal, 2);
            apply(false);
        });
        presetGrid->addWidget(b, presetIndex / 2, presetIndex % 2);
        ++presetIndex;
        return b;
    };
    (void)makePreset("Air→Glass · 30°", QStringLiteral("air"), QStringLiteral("crown"), 30.0, false);
    (void)makePreset("Glass→Air · 30°", QStringLiteral("crown"), QStringLiteral("air"), 30.0, false);
    (void)makePreset("TIR · 50°", QStringLiteral("crown"), QStringLiteral("air"), 50.0, true);
    (void)makePreset("Water→Air · 45°", QStringLiteral("water"), QStringLiteral("air"), 45.0, false);
    foldout(f, "Presets", presetGrid, QStringLiteral("experimentFoldout"));

    // المنطقة الوسطى: مكدس (QStackedWidget) للتبديل بين لوحة رسم الانكسار ولوحة رسم الانعكاس الكلي
    m_canvasStack = new QStackedWidget;
    m_canvas = new RefractionCanvas;
    m_tirCanvas = new TirCanvas;
    m_canvasStack->addWidget(m_canvas);
    m_canvasStack->addWidget(m_tirCanvas);
    m_diagram = new Panel("Ray diagram / two incidence cases");
    m_diagram->body()->setContentsMargins(
        0, 0,
        0, 0);
    // زر المساعدة وشرح قوانين الانكسار والزاوية الحرجة
    auto* refrHelpBtn = helpButton(this, "How to use — Refraction & TIR",
        "<h3>Refraction &amp; TIR</h3>"
        "<p><b>n₁ / n₂:</b> refractive indices of the two media. Light bends toward the normal when entering a denser medium (n₂ &gt; n₁), away when entering a rarer medium (n₂ &lt; n₁).</p>"
        "<p><b>θ₁:</b> angle of incidence measured from the surface normal, in degrees.</p>"
        "<p><b>TIR mode:</b> total internal reflection occurs only when n₁ &gt; n₂ and θ₁ exceeds the critical angle $θc = asin(n₂/n₁)$. The chart shows θ₂ vs θ₁ up to θc.</p>"
        "<p><b>Chart:</b> regression of sin θ₂ vs sin θ₁ gives slope $n₁/n₂$. Error bars show 1σ uncertainty.</p>"
        "<p>Try setting n₁=1.5, n₂=1.0, θ₁=50° to see total internal reflection.</p>");
    m_diagram->addHeaderWidget(refrHelpBtn);
    m_diagram->body()->addWidget(m_canvasStack, 1);

    // إنشاء الرسم البياني لتحليل الانحدار (Regression) أو مسح الزاوية الحرجة
    m_chart = new LineChart;
    m_chartPanel = new Panel("Regression analysis", "");
    m_chartPanel->body()->setContentsMargins(
        0, 0,
        0, 0);
    m_chartPanel->body()->addWidget(m_chart);

    // تبويبات للتبديل بين الرسم التخطيطي (Diagram) والتحليل البياني (Analysis)
    m_visualizationTabs = new QTabWidget;
    m_visualizationTabs->setObjectName(QStringLiteral("refractionVisualizationTabs"));
    m_visualizationTabs->setProperty("persistentStateKey", QStringLiteral("Visualization"));
    m_visualizationTabs->setDocumentMode(true);
    m_visualizationTabs->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    m_visualizationTabs->addTab(m_diagram, QStringLiteral("Diagram"));
    m_visualizationTabs->addTab(m_chartPanel, QStringLiteral("Analysis"));
    cols.center->addWidget(m_visualizationTabs, 1);

    // العمود الأيمن: عرض النتائج الرقمية والملاحظات الفيزيائية
    m_results = new Panel("Results", ctx->nextRunLabel());
    m_reg1 = new RegisterView;
    m_reg2 = new RegisterView;
    m_results->body()->addWidget(m_reg1);
    m_results->body()->addWidget(m_reg2);
    m_notice = new NoticeCard;
    m_results->body()->addWidget(m_notice);
    addResultsPanel(cols.right, m_results);
    setPanels(m_diagram, m_chartPanel, m_results, "", "");

    // ربط الإشارات (Signals & Slots) لتحديث المحاكاة فور تغيير أي قيمة أو سحب الشعاع بالماوس
    connect(m_med1, &QComboBox::activated, this, [this] { onMediumChosen(m_med1, m_n1); });
    connect(m_med2, &QComboBox::activated, this, [this] { onMediumChosen(m_med2, m_n2); });
    connect(m_n1, &UnitField::edited, this, [this] { onIndexEdited(m_med1, m_n1); });
    connect(m_n2, &UnitField::edited, this, [this] { onIndexEdited(m_med2, m_n2); });
    connect(m_theta, &UnitField::edited, this, [this] { apply(false); });
    connect(m_canvas, &RefractionCanvas::incidenceAngleChanged, this, &RefractionPage::setIncidenceAngleFromDiagram);
    connect(m_tirCanvas, &TirCanvas::incidenceAngleChanged, this, &RefractionPage::setIncidenceAngleFromDiagram);
    for (auto* field : {m_sigmaN1, m_sigmaN2, m_sigmaTheta}) connect(field, &UnitField::edited, this, [this] { apply(false); });
    connect(m_mode, &ModeTabs::currentChanged, this, [this] {
        const bool tir = m_mode->current() == 1;
        // تعيين الزاوية الافتراضية المناسبة عند التبديل بين الانكسار (30°) والانعكاس الكلي (50°)
        if (tir != m_lastModeTir) { m_theta->setValue(tir ? 50.0 : 30.0, 2); m_lastModeTir = tir; }   // the design's default angle per mode
        updateModeTexts();
        apply(false);
    });
    // ضبط القيم الافتراضية عند بدء التشغيل
    reset();
}

// إرجاع الاسم النصي المقروء للوسط البصري المختار في القائمة المنسدلة
QString RefractionPage::mediumName(QComboBox* combo) const {
    static const std::pair<const char*, const char*> names[] = {{"crown", "Crown glass"}, {"flint", "Flint glass"}, {"acrylic", "Acrylic"},
                                                                {"water", "Water"}, {"diamond", "Diamond"}, {"air", "Air"}};
    const QString id = combo->currentData().toString();
    for (const auto& [key, label] : names) if (id == key) return label;
    return id.isEmpty() ? "Medium" : shortName(combo->currentText());
}

// تحديث العناوين واللوحة الظاهرة وتلميحات الوحدات بناءً على الوضع الحالي (Refraction أم TIR)
void RefractionPage::updateModeTexts() {
    const bool tir = m_mode->current() == 1;
    m_canvasStack->setCurrentIndex(tir ? 1 : 0);
    m_diagram->setTitle(tir ? "Total internal reflection / ray diagram" : "Ray diagram / two incidence cases");
    m_chartPanel->setTitle(tir ? "Critical-angle sweep" : "Regression analysis");
    setNormalHint(tir ? "SI units · angles in degrees\n\nTIR requires n₁ > n₂\nand θ₁ > θc." : "SI units · angles in degrees");
}

// عند اختيار وسط من القائمة، يتم تحديث قيمة معامل الانكسار في الحقل الرقمي تلقائياً
void RefractionPage::onMediumChosen(QComboBox* combo, UnitField* field) {
    if (const auto* m = m_ctx->presets.findMedium(combo->currentData().toString().toStdString())) field->setValue(m->n);
    apply(false);
}

// إذا عدّل المستخدم معامل الانكسار يدوياً ليختلف عن الوسط المختار، تتحول القائمة إلى "Custom"
void RefractionPage::onIndexEdited(QComboBox* combo, UnitField* field) {
    bool ok = false;
    const double v = field->value(&ok);
    const auto* m = m_ctx->presets.findMedium(combo->currentData().toString().toStdString());
    if (ok && (!m || std::fabs(m->n - v) > 1e-9)) combo->setCurrentIndex(combo->count() - 1);    // "Custom"
    apply(false);
}

// تحديث زاوية السقوط عند تفاعل المستخدم وسحب الشعاع مباشرة على لوحة الرسم
void RefractionPage::setIncidenceAngleFromDiagram(double angleDegrees) {
    // Keep diagram edits on the exact UnitField -> apply path used by numeric and slider edits.
    m_theta->setValue(std::clamp(angleDegrees, 0.0, 89.9), 2);
    apply(false);
}

// إعادة ضبط التجربة إلى الإعدادات الافتراضية (زجاج تاجي إلى هواء عند 30 درجة)
void RefractionPage::reset() {
    if (m_canvas) m_canvas->resetSimulation();
    if (m_tirCanvas) m_tirCanvas->resetSimulation();
    m_lastModeTir = false;
    m_mode->setCurrent(0);
    m_med1->setCurrentIndex(m_med1->findData("crown"));
    m_med2->setCurrentIndex(m_med2->findData("air"));
    m_n1->setValue(1.5);
    m_n2->setValue(1.0);
    m_theta->setValue(30.0, 2);
    m_sigmaN1->setValue(0.0, 4); m_sigmaN2->setValue(0.0, 4); m_sigmaTheta->setValue(0.0, 4);
    m_haveLast = false;
    updateModeTexts();
    apply(false);
}

// تشغيل حركة المحاكاة الضوئية
void RefractionPage::startExperimentMotion() {
    if (m_canvas) m_canvas->startSimulation();
    if (m_tirCanvas) m_tirCanvas->startSimulation();
}

// إيقاف حركة المحاكاة الضوئية
void RefractionPage::stopExperimentMotion() {
    if (m_canvas) m_canvas->stopSimulation();
    if (m_tirCanvas) m_tirCanvas->stopSimulation();
}

// الدالة الرئيسية لتنفيذ الحسابات الفيزيائية وتحديث الرسوم والمخططات وتسجيل التجربة
void RefractionPage::apply(bool record) {
    updateModeTexts();
    if (!readFields()) return;
    // تجميع مدخلات التجربة في هيكل RefractionInput
    RefractionInput in;
    in.n1 = m_n1->value(); in.n2 = m_n2->value(); in.theta1 = m_theta->value();
    in.sigmaN1 = m_sigmaN1->value(); in.sigmaN2 = m_sigmaN2->value(); in.sigmaTheta1 = m_sigmaTheta->value();
    in.tirMode = m_mode->current() == 1;
    in.name1 = mediumName(m_med1).toStdString();
    in.name2 = mediumName(m_med2).toStdString();

    // استدعاء محرك الحسابات لتقييم التجربة وإصدار التقرير والرسائل التحذيرية
    const RefractionExperimentEvaluation evaluation = RefractionExperiment::evaluate(in, reportContext());
    const Report& r = evaluation.report;
    showRegisters(m_reg1, m_reg2, r);
    m_notice->setNotice(r.notices[0]);
    applyIssues(r);
    if (r.paused) return;                                         // keep the last valid diagram and chart

    m_last = r;
    m_haveLast = true;
    captureValid();
    // تمرير البيانات المحدثة للوحات الرسم
    m_canvas->setInput(in, shortName(q(in.name1)), shortName(q(in.name2)));
    m_tirCanvas->setInput(in);

    // Publish the reflected-ray event only when the user explicitly calculates a valid physical TIR
    // case, not on restore/live edits; the visual pulse phase never participates in the calculation.
    if (record && evaluation.rayOutcome && evaluation.rayOutcome->valid &&
        evaluation.rayOutcome->totalInternalReflection && m_ctx)
        emit m_ctx->bounceOccurred();

    if (in.tirMode) {
        // في وضع الانعكاس الكلي (TIR): رسم منحنى زاوية الانكسار θ2 مقابل θ1 وتظليل منطقة ما بعد الزاوية الحرجة
        const auto& crit = evaluation.criticalAngleDeg;
        const auto& critError = evaluation.criticalAngleEstimate;
        ChartSeries curve;
        curve.line = true;
        for (const auto& point : evaluation.refractedCurve)
            curve.points << QPointF(point.first, point.second);
        const Theme& t = ThemeManager::instance().theme();
        QList<ChartVLine> v{{in.theta1, QString::number(in.theta1, 'g', 5) + "° input", t.text, false}};
        QList<ChartRegion> reg;
        QList<ChartPoint> pts;
        if (crit) {
            v.prepend({*crit, QString(" ") + QString::number(*crit, 'f', 4) + "°", t.sage, true});
            reg << ChartRegion{*crit, 90, t.amber, "TIR / no real θ₂"};
            ChartPoint criticalPoint{*crit, 90, "", t.sage, false};
            criticalPoint.xUncertainty = critError.valid ? critError.standardUncertainty : 0.0;
            pts << criticalPoint;
        }
        ChartSeries samples;
        samples.markers = true;
        for (const auto& row : evaluation.sweep.rows) if (std::isfinite(row[1])) {
            samples.points << QPointF(row[0], row[1]);
            samples.xUncertainties << in.sigmaTheta1;
            samples.yUncertainties << row[2];
        }
        m_chart->setAxes(0, 90, 3, 0, "θ₁ / degrees", 0, 90, 2, 0, "θ₂ / degrees");
        m_chart->setSeries({curve, samples});
        m_chart->setAnnotations(v, {}, reg, pts);
        m_chart->setLegend({"Samples · error bars = 1σ"}, QString("(") + QString::number(in.n1 / in.n2, 'g', 5) + " sin θ₁), 0 ≤ θ₁ ≤ θc only");
    } else {
        // في وضع الانكسار العادي: رسم العلاقة الخطية بين sin(θ2) و sin(θ1) مع خط الانحدار الخطي (Regression)
        const DataSeries& sweep = evaluation.sweep;
        ChartSeries samples, fitLine;
        for (const auto& row : sweep.rows)
            if (std::isfinite(row[1])) {
                samples.points << QPointF(row[2], row[3]);
                samples.xUncertainties << row[5]; samples.yUncertainties << row[6];
            }
        samples.markers = true;
        const auto& fit = evaluation.regression;
        if (fit.ok) {
            fitLine.line = true;
            for (const auto& point : evaluation.regressionLine)
                fitLine.points << QPointF(point.first, point.second);
        }
        m_chart->clearAnnotations();
        m_chart->setAxes(0, 0.6, 4, 2, "sin θ₁", 0, 1.0, 2, 1, "sin θ₂");
        m_chart->setSeries({fitLine, samples});
        const QString fitCaption = fit.ok ? QString("%1 fit (1σ) · m %2 ± %3 · b %4 ± %5 · R² %6")
            .arg(fit.weighted ? QStringLiteral("Weighted") : QStringLiteral("OLS"))
            .arg(fit.slope, 0, 'f', 4).arg(fit.slopeUncertainty, 0, 'g', 3)
            .arg(fit.intercept, 0, 'f', 4).arg(fit.interceptUncertainty, 0, 'g', 3).arg(fit.r2, 0, 'f', 4) : QString();
        m_chart->setLegend({"Samples · 1σ bars"}, fitCaption);
    }

    // نشر لقطة من البيانات الحالية للتطبيق (لأغراض التصدير أو لوحة الملخص)
    Snapshot snap{"Refraction & TIR", r.parameters, r.registers, r.headline, evaluation.sweep, {}};
    m_ctx->publish(snap);
    // إذا طلب المستخدم التسجيل الصريح (الضغط على زر الحساب)، يتم إضافة التشغيل إلى السجل
    if (record) {
        const QString n1 = shortName(m_med1->currentText()), n2 = shortName(m_med2->currentText());
        const QString desc = m_med1->currentText() == "Custom" || m_med2->currentText() == "Custom"
            ? QString("n₁ %1 → n₂ %2 / %3°").arg(in.n1).arg(in.n2).arg(in.theta1)
            : QString("%1 → %2 / %3°").arg(n1, n2).arg(in.theta1);
        m_ctx->recordRun("Refraction & TIR", (in.tirMode ? "TIR · " : "") + desc, q(r.headline), true);
        refreshMetas(false);
    }
}

// ============================================================================
// 2. صفحة تجربة العدسات والمرايا الكروية (Lenses & Mirrors)
// ============================================================================
LensesPage::LensesPage(AppContext* ctx, QWidget* parent)
    : ExperimentPage("Lenses & Mirrors", "Gaussian optics · real-is-positive sign convention", "Lenses & Mirrors", ctx, parent) {
    auto cols = addThreeColumns(330, 290, true);
    auto* controls = new Panel("Experiment controls");
    const ExperimentControlLayouts controlLayouts = createExperimentControls(controls, "lensesControlsScroll");
    cols.left->addWidget(controls, 1);

    // التبديل بين العدسة الرقيقة (Thin lens) والمرآة الكروية (Mirror)
    m_mode = new ModeTabs({"Thin lens", "Mirror"});
    m_mode->setProperty("persistentStateKey", QStringLiteral("Mode"));

    // قائمة اختيار نوع العدسة/المرآة (مجمعة/مقعرة أو مفرقة/محدبة)
    m_type = new QComboBox;
    m_type->setAccessibleName("Lens or mirror type");
    m_type->setProperty("persistentStateKey", QStringLiteral("Lens or mirror type"));
    m_type->setProperty("accessibleNameSourceKey", QStringLiteral("Lens or mirror type"));

    // حقول البعد البؤري (f)، نصف قطر التكور (R = 2f)، بُعد الجسم (do)، طول الجسم (ho)
    m_f = new UnitField("cm");  m_f->setShowPlus(true);
    m_r = new UnitField("cm");  m_r->setShowPlus(true);
    m_s = new UnitField("cm");  m_s->setShowPlus(true);
    m_h = new UnitField("cm");  m_h->setShowPlus(true);

    // حقول عدم اليقين القياسي (1σ)
    m_sigmaF = new UnitField("cm"); m_sigmaS = new UnitField("cm"); m_sigmaH = new UnitField("cm");
    m_sigmaF->setObjectName(FieldIds::sigmaFocalLength);
    m_sigmaS->setObjectName(FieldIds::sigmaObjectDistance);
    m_sigmaH->setObjectName(FieldIds::sigmaObjectHeight);
    bind(QString::fromLatin1(FieldIds::focalLength), m_f); bind(QString::fromLatin1(FieldIds::objectDistance), m_s); bind(QString::fromLatin1(FieldIds::objectHeight), m_h);
    bind(QString::fromLatin1(FieldIds::sigmaFocalLength), m_sigmaF); bind(QString::fromLatin1(FieldIds::sigmaObjectDistance), m_sigmaS);
    bind(QString::fromLatin1(FieldIds::sigmaObjectHeight), m_sigmaH);

    m_typeLabel = new QLabel("Lens type");
    auto* typeBox = labeled(m_typeLabel, m_type);
    m_radiusBlock = labeled("Radius of curvature · R = 2f", m_r);
    QVBoxLayout* f = controlLayouts.fields;
    f->addWidget(m_mode);
    m_mode->setToolTip("Thin lens: converging/diverging lens imaging.  Mirror: spherical concave/convex mirror imaging.");
    f->addWidget(typeBox);
    m_type->setToolTip("Lens/mirror type sets the sign convention for f and R.");
    f->addWidget(labeled("Focal length · f", m_f));
    m_f->setToolTip("Focal length in cm. Positive = converging lens / concave mirror, negative = diverging.");
    f->addWidget(m_radiusBlock);
    m_r->setToolTip("Radius of curvature R = 2f in cm (mirror mode only).");
    f->addWidget(labeled("Object distance · dₒ", m_s));
    m_s->setToolTip("Object distance from the optical element in cm (real-is-positive convention).");
    f->addWidget(labeled("Object height · hₒ", m_h));
    m_h->setToolTip("Object height in cm. Sign indicates orientation (positive = upright).");

    // أزرار تبديل إظهار/إخفاء الأشعة الرئيسية للعدسة (الموازي، البؤري، المركزي)
    m_rayParallel = new ToggleBar("Parallel ray");
    m_rayParallel->setChecked(true);
    m_rayParallel->setObjectName("rayToggle");
    m_rayParallel->setProperty("persistentStateKey", QStringLiteral("Lens parallel ray"));
    m_rayParallel->setProperty("rayKind", "parallel");
    m_rayFocal = new ToggleBar("Focal ray");
    m_rayFocal->setChecked(true);
    m_rayFocal->setObjectName("rayToggle");
    m_rayFocal->setProperty("persistentStateKey", QStringLiteral("Lens focal ray"));
    m_rayFocal->setProperty("rayKind", "focal");
    m_rayCenter = new ToggleBar("Center ray");
    m_rayCenter->setChecked(true);
    m_rayCenter->setObjectName("rayToggle");
    m_rayCenter->setProperty("persistentStateKey", QStringLiteral("Lens center ray"));
    m_rayCenter->setProperty("rayKind", "center");
    m_lensRayControls = diagramOptions("lensDiagramOptions", {m_rayParallel, m_rayFocal, m_rayCenter});
    f->addWidget(m_lensRayControls);

    // أزرار تبديل إظهار/إخفاء الأشعة الرئيسية للمرآة (الموازي والمركزي)
    auto* mrayParallel = new ToggleBar("Parallel ray");
    mrayParallel->setChecked(true);
    mrayParallel->setObjectName("rayToggle");
    mrayParallel->setProperty("persistentStateKey", QStringLiteral("Mirror parallel ray"));
    mrayParallel->setProperty("rayKind", "parallel");
    auto* mrayCenter = new ToggleBar("Center ray");
    mrayCenter->setChecked(true);
    mrayCenter->setObjectName("rayToggle");
    mrayCenter->setProperty("persistentStateKey", QStringLiteral("Mirror center ray"));
    mrayCenter->setProperty("rayKind", "center");
    m_mirrorRayControls = diagramOptions("mirrorDiagramOptions", {mrayParallel, mrayCenter});
    m_mirrorRayControls->hide();
    f->addWidget(m_mirrorRayControls);

    f->addWidget(uncertaintyInputs({{"σ(f)", m_sigmaF}, {"σ(dₒ)", m_sigmaS}, {"σ(hₒ)", m_sigmaH}}));
    m_sigmaF->setToolTip("Standard uncertainty (1σ) on focal length. Enter 0 to treat as exact.");
    m_sigmaS->setToolTip("Standard uncertainty (1σ) on object distance. Enter 0 to treat as exact.");
    m_sigmaH->setToolTip("Standard uncertainty (1σ) on object height. Enter 0 to treat as exact.");

    // ---- Preset scenarios (حالات موضع الجسم الشهيرة بالنسبة للبعد البؤري) ----
    auto* presetGrid = new QGridLayout;
    presetGrid->setHorizontalSpacing(ThemeManager::space(UiSpace::Compact));
    presetGrid->setVerticalSpacing(ThemeManager::space(UiSpace::Compact));
    presetGrid->setColumnStretch(0, 1);
    presetGrid->setColumnStretch(1, 1);
    int presetIndex = 0;
    auto makePreset = [&](const QString& label, double fVal, double sVal, double hVal) {
        auto* b = presetButton(label, label, ThemeManager::scaled(30), QSizePolicy::Preferred, 0);
        connect(b, &QPushButton::clicked, this, [this, fVal, sVal, hVal] {
            m_syncing = true;
            m_f->setValue(fVal, 2);
            m_s->setValue(sVal, 2);
            m_h->setValue(hVal, 2);
            m_syncing = false;
            apply(false);
        });
        presetGrid->addWidget(b, presetIndex / 2, presetIndex % 2);
        ++presetIndex;
    };
    makePreset("dₒ > 2f", 10.0, 30.0, 3.0);          // makePreset adds each button to the grid itself
    makePreset("dₒ = 2f", 10.0, 20.0, 3.0);
    makePreset("f < dₒ < 2f", 10.0, 15.0, 3.0);
    makePreset("dₒ < f", 10.0, 5.0, 3.0);
    foldout(f, "Presets", presetGrid, QStringLiteral("experimentFoldout"));
    buildButtons(f, "Real-is-positive. Distances measured from the optical element.", controlLayouts.actions);

    // إعداد المنطقة الوسطى باستخدام واجهة Qt Designer (Ui::LensMirrorCenter)
    auto* centerHost = new QWidget;
    Ui::LensMirrorCenter centerForm;
    centerForm.setupUi(centerHost);
    m_centerStack = centerForm.lensMirrorStack;
    m_lens = new LensCanvas;
    const QString lensMirrorHelpTitle = QStringLiteral("How to use — Lenses & Mirrors");
    // Keep the same guide on both mode panels, and don't list a dₒ = f preset that this page no longer offers.
    const QString lensMirrorHelpHtml =
        QStringLiteral("<h3>Lenses &amp; Mirrors</h3>")
        + QStringLiteral("<p><b>f:</b> focal length in cm. Positive = converging lens or concave mirror, negative = diverging.</p>")
        + QStringLiteral("<p><b>dₒ:</b> object distance from the optical element in cm.</p>")
        + QStringLiteral("<p><b>hₒ:</b> Object height in cm. Sign indicates orientation (positive = upright).</p>")
        + QStringLiteral("<p>Real-is-positive. Distances measured from the optical element.</p>")
        + QStringLiteral("<p>The thin-lens equation: inverse focal length is the sum of the inverses of object and image distance. A positive di means a real image on the far side.</p>")
        + QStringLiteral("<p>Principal rays locate the image formed by a thin lens. The sign of the image distance identifies a real or virtual image.</p>")
        + QStringLiteral("<p><b>Diagram options:</b> use the toggle bars in Experiment controls to show or hide the principal rays. The available rays follow the selected lens or mirror mode.</p>")
        + QStringLiteral("<p>Drag the object arrow to change dₒ.</p>")
        + QStringLiteral("<p><b>Mirror mode:</b> Radius of curvature $R = 2f$ in cm (mirror mode only).</p>")
        + QStringLiteral("<p>Real-is-positive. For a convex mirror, f and R are negative: the focus and center lie behind the mirror.</p>")
        + QStringLiteral("<p>Mirror mode shows a detailed spherical-mirror ray diagram in the full central workspace.</p>");

    // لوحة رسم العدسة وربط أزرار الأشعة وإشارة سحب الجسم لتغيير المسافة do
    m_lensPanel = new Panel("Thin lens / principal rays", "");
    m_lensPanel->body()->setContentsMargins(
        0, 0,
        0, 0);
    m_lensPanel->body()->setSpacing(ThemeManager::space(UiSpace::Compact));
    m_lensPanel->addHeaderWidget(helpButton(this, lensMirrorHelpTitle, lensMirrorHelpHtml));
    connect(m_rayParallel, &QCheckBox::toggled, m_lens, [this](bool on) { m_lens->setShowParallelRay(on); });
    connect(m_rayFocal, &QCheckBox::toggled, m_lens, [this](bool on) { m_lens->setShowFocalRay(on); });
    connect(m_rayCenter, &QCheckBox::toggled, m_lens, [this](bool on) { m_lens->setShowCenterRay(on); });
    connect(m_lens, &LensCanvas::objectDistanceChanged, this, [this](double s) {
        m_s->setValue(std::clamp(s, 0.1, 1000.0), 2);
        apply(false);
    });
    m_lensPanel->body()->addWidget(m_lens, 1);

    // لوحة مرآة صغيرة مخفية للحفاظ على التوافق الداخلي مع التحديثات
    m_mirrorSmall = new MirrorCanvas;
    m_mirrorSmallPanel = new Panel("Spherical mirror / concave", "");
    m_mirrorSmallPanel->body()->setContentsMargins(
        0, 0,
        0, 0);
    m_mirrorSmallPanel->body()->setSpacing(ThemeManager::space(UiSpace::Compact));
    m_mirrorSmallPanel->body()->addWidget(m_mirrorSmall, 1);
    centerForm.lensPanelLayout->addWidget(m_lensPanel, 1);
    // Lens mode shows the lens alone. The stacked page already swaps lens for mirror, so the small
    // mirror canvas this page used to carry alongside it put a mirror on screen while the mode tabs
    // said "Thin lens". It stays in the tree -- update() still feeds it -- but is never laid out.
    m_mirrorSmallPanel->setVisible(false);

    // لوحة رسم المرآة الكروية التفصيلية عند التبديل إلى وضع Mirror
    m_mirrorBig = new MirrorCanvas;
    m_mirrorBig->setDetailed(true);
    // Keep mirror ray options in the same sidebar group as the lens ray controls.
    connect(mrayParallel, &QCheckBox::toggled, m_mirrorBig, [this](bool on) { m_mirrorBig->setShowParallelRay(on); });
    connect(mrayCenter, &QCheckBox::toggled, m_mirrorBig, [this](bool on) { m_mirrorBig->setShowCenterRay(on); });
    connect(m_mirrorBig, &MirrorCanvas::objectDistanceChanged, this, [this](double s) {
        m_s->setValue(std::clamp(s, 0.1, 1000.0), 2);
        apply(false);
    });
    m_mirrorBigPanel = new Panel("Spherical mirror / concave", "");
    m_mirrorBigPanel->body()->setContentsMargins(
        0, 0,
        0, 0);
    m_mirrorBigPanel->body()->setSpacing(ThemeManager::space(UiSpace::Compact));
    m_mirrorBigPanel->addHeaderWidget(helpButton(this, lensMirrorHelpTitle, lensMirrorHelpHtml));
    m_mirrorBigPanel->body()->addWidget(m_mirrorBig, 1);
    centerForm.mirrorPanelLayout->addWidget(m_mirrorBigPanel, 1);
    cols.center->addWidget(centerHost, 1);

    // العمود الأيمن: النتائج والملاحظات والتعليق السفلي
    m_results = new Panel("Results", ctx->nextRunLabel());
    m_reg1 = new RegisterView;
    m_reg2 = new RegisterView;
    m_results->body()->addWidget(m_reg1);
    m_results->body()->addWidget(m_reg2);
    m_notice = new NoticeCard;
    m_caption = new QLabel;
    m_caption->setObjectName("caption");
    m_caption->setWordWrap(true);
    m_results->body()->addWidget(m_notice);
    m_results->body()->addWidget(m_caption);
    addResultsPanel(cols.right, m_results);
    setPanels(m_lensPanel, nullptr, m_results, "", "");

    // ربط تغيير الوضع (عدسة/مرآة) مع الحفاظ على حالة تشغيل/إيقاف الحركة
    connect(m_mode, &ModeTabs::currentChanged, this, [this] {
        const bool motionWasRunning = m_stop && m_stop->isEnabled();
        if (motionWasRunning) stopExperimentMotion();
        updateModeTexts();
        apply(false);
        if (motionWasRunning) {
            if (m_calc && m_calc->isEnabled()) startExperimentMotion();
            else if (m_stop) m_stop->setEnabled(false);
        }
    });
    connect(m_type, &QComboBox::activated, this, [this] { onTypeChosen(); });
    connect(m_f, &UnitField::edited, this, [this] { onFocalEdited(); });
    connect(m_r, &UnitField::edited, this, [this] { onRadiusEdited(); });
    for (auto* field : {m_s, m_h, m_sigmaF, m_sigmaS, m_sigmaH}) connect(field, &UnitField::edited, this, [this] { apply(false); });
    reset();
}

// تحديث عناصر الواجهة والنصوص عند التبديل بين وضع العدسة ووضع المرآة
void LensesPage::updateModeTexts() {
    const bool mirror = m_mode->current() == 1;
    const int sign = m_type->currentIndex();
    // منع إرسال إشارات مؤقتة أثناء إعادة ملء القائمة المنسدلة
    QSignalBlocker block(m_type);
    m_type->clear();
    m_type->addItems(mirror ? QStringList{"Concave · spherical", "Convex · spherical"} : QStringList{"Converging · biconvex", "Diverging · biconcave"});
    m_type->setCurrentIndex(std::max(0, sign));
    m_typeLabel->setText(mirror ? "Mirror type" : "Lens type");
    m_radiusBlock->setVisible(mirror);
    m_lensRayControls->setVisible(!mirror);
    m_mirrorRayControls->setVisible(mirror);
    m_centerStack->setCurrentIndex(mirror ? 1 : 0);
    setPanels(mirror ? m_mirrorBigPanel : m_lensPanel, nullptr, m_results, "", "");
    setNormalHint(mirror ? "Real-is-positive. For a convex mirror, f and R are negative: the focus and center lie behind the mirror."
                         : "Real-is-positive. Distances measured from the optical element.");
}

// عند اختيار نوع العدسة أو المرآة، يتم تحديث إشارة البعد البؤري (f) ونصف القطر (R)
void LensesPage::onTypeChosen() {                          // the type decides the sign of f
    bool ok = false;
    const double f = m_f->value(&ok);
    const double magnitude = ok && f != 0 ? std::fabs(f) : 10.0;
    m_syncing = true;
    m_f->setValue(m_type->currentIndex() == 1 ? -magnitude : magnitude, 2);
    m_r->setValue(2 * m_f->value(), 2);
    m_syncing = false;
    apply(false);
}

// عند تعديل البعد البؤري يدوياً، تتحدث القائمة (مجمعة/مفرقة) وقيمة R تلقائياً
void LensesPage::onFocalEdited() {                         // the sign of f decides the type; R follows
    if (m_syncing) return;
    bool ok = false;
    const double f = m_f->value(&ok);
    if (ok && f != 0) {
        m_syncing = true;
        m_type->setCurrentIndex(f < 0 ? 1 : 0);
        m_r->setValue(2 * f, 2);
        m_syncing = false;
    }
    apply(false);
}

// عند تعديل نصف قطر التكور (R)، يتم تحديث البعد البؤري (f = R/2) والنوع تلقائياً
void LensesPage::onRadiusEdited() {                        // R = 2f
    if (m_syncing) return;
    bool ok = false;
    const double r = m_r->value(&ok);
    if (ok && r != 0) {
        m_syncing = true;
        m_f->setValue(r / 2, 2);
        m_type->setCurrentIndex(r < 0 ? 1 : 0);
        m_syncing = false;
    }
    apply(false);
}

// إعادة ضبط تجربة العدسات والمرايا إلى القيم الابتدائية
void LensesPage::reset() {
    if (m_lens) m_lens->resetSimulation();
    if (m_mirrorBig) m_mirrorBig->resetSimulation();
    m_mode->setCurrent(0);
    updateModeTexts();
    m_type->setCurrentIndex(0);
    m_syncing = true;
    m_f->setValue(10.0, 2);
    m_r->setValue(20.0, 2);
    m_s->setValue(30.0, 2);
    m_h->setValue(3.0, 2);
    m_sigmaF->setValue(0.0, 4); m_sigmaS->setValue(0.0, 4); m_sigmaH->setValue(0.0, 4);
    m_syncing = false;
    m_haveLast = false;
    apply(false);
}

void LensesPage::startExperimentMotion() {
    if (m_mode && m_mode->current() == 1) {
        if (m_mirrorBig) m_mirrorBig->startSimulation();
    } else if (m_lens) {
        m_lens->startSimulation();
    }
}

void LensesPage::stopExperimentMotion() {
    if (m_lens) m_lens->stopSimulation();
    if (m_mirrorBig) m_mirrorBig->stopSimulation();
}

// حساب خصائص الصورة المتكونة (حقيقية/تقديرية، معتدلة/مقلوبة، التكبير) وتحديث الرسوم
void LensesPage::apply(bool record) {
    if (m_syncing || !readFields()) return;
    ImagingInput in;
    in.f = m_f->value(); in.s = m_s->value(); in.h = m_h->value();
    in.sigmaF = m_sigmaF->value(); in.sigmaS = m_sigmaS->value(); in.sigmaH = m_sigmaH->value();
    in.mirrorMode = m_mode->current() == 1;

    const Report r = ER::imaging(in, reportContext());
    showRegisters(m_reg1, m_reg2, r);
    m_notice->setNotice(r.notices[0]);
    m_caption->setText(q(r.footnote).isEmpty() ? QString() : LanguageManager::instance().text(q(r.footnote)));
    m_caption->setVisible(!r.footnote.empty());
    applyIssues(r);
    if (r.paused) return;

    m_last = r;
    m_haveLast = true;
    captureValid();
    if (std::fabs(m_r->value() - 2 * in.f) > 1e-9) { QSignalBlocker b(m_r); m_r->setValue(2 * in.f, 2); }
    m_lens->setInput(in);
    m_mirrorSmall->setInput(in);
    m_mirrorBig->setInput(in);
    const bool concave = in.f > 0;
    m_mirrorSmallPanel->setTitle(concave ? "Spherical mirror / concave" : "Spherical mirror / convex");
    m_mirrorSmallPanel->setMeta(QString("R = 2f = %1 cm").arg(QString::number(2 * in.f, 'g', 6)));
    m_mirrorBigPanel->setTitle(concave ? "Concave spherical mirror / principal rays" : "Convex spherical mirror / principal rays");
    if (in.mirrorMode) {
        StatusInfo info;
        info.mid = q(r.statusText);
        setStatusInfo(info, false);
    }

    m_ctx->publish({"Lenses & Mirrors", r.parameters, r.registers, r.headline, ER::imagingSweep(in), {}});
    if (record) {
        m_ctx->recordRun("Lenses & Mirrors", QString("%1 · f %2 cm").arg(in.mirrorMode ? (concave ? "Concave mirror" : "Convex mirror") : (concave ? "Converging lens" : "Diverging lens"))
                                                 .arg(QString::number(in.f, 'g', 5)), q(r.headline), true);
        refreshMetas(false);
    }
}

// ============================================================================
// 3. صفحة تجربة المنشور وتشتت الضوء (Prisms)
// ============================================================================
PrismsPage::PrismsPage(AppContext* ctx, QWidget* parent)
    : ExperimentPage("Prisms", "Refraction through a prism · minimum deviation", "Prisms", ctx, parent) {
    auto cols = addThreeColumns(330, 290, true);
    auto* controls = new Panel("Experiment controls");
    const ExperimentControlLayouts controlLayouts = createExperimentControls(controls, "prismControlsScroll");
    cols.left->addWidget(controls, 1);

    // وضع شعاع مفرد (Single ray) أو ضوء أبيض للتشتت الطيفي (White light)
    m_mode = new ModeTabs({"Single ray", "White light"});
    // Preserve the existing state key when the visible label changes.
    m_mode->setObjectName("modeTabs_single_ray_dispersion");
    m_mode->setProperty("persistentStateKey", QStringLiteral("Mode"));

    // قائمة مصادر الضوء، مادة المنشور (بدون هواء)، الوسط المحيط
    m_lightSource = new QComboBox;
    populateLightSourceCombo(m_lightSource);
    m_material = mediaCombo(ctx->presets, false);
    m_surround = mediaCombo(ctx->presets, true);

    // حقول زاوية رأس المنشور (A)، زاوية السقوط (i1)، الطول الموجي (lambda)
    m_apex = new UnitField("°");
    m_incidence = new UnitField("°");
    m_lambda = new UnitField("nm");

    // حقول عدم اليقين القياسي (1σ) لجميع معاملات المنشور
    m_sigmaNPrism = new UnitField; m_sigmaNMedium = new UnitField;
    m_sigmaApex = new UnitField("°"); m_sigmaIncidence = new UnitField("°"); m_sigmaLambda = new UnitField("nm");
    m_sigmaNPrism->setObjectName(FieldIds::sigmaPrismIndex);
    m_sigmaNMedium->setObjectName(FieldIds::sigmaMediumIndex);
    m_sigmaApex->setObjectName(FieldIds::sigmaPrismApex);
    m_sigmaIncidence->setObjectName(FieldIds::sigmaPrismIncidence);
    m_sigmaLambda->setObjectName(FieldIds::sigmaWavelength);
    bind(QString::fromLatin1(FieldIds::prismApex), m_apex); bind(QString::fromLatin1(FieldIds::incidenceAngle), m_incidence); bind(QString::fromLatin1(FieldIds::wavelength), m_lambda);
    bind(QString::fromLatin1(FieldIds::sigmaPrismIndex), m_sigmaNPrism); bind(QString::fromLatin1(FieldIds::sigmaMediumIndex), m_sigmaNMedium);
    bind(QString::fromLatin1(FieldIds::sigmaPrismApex), m_sigmaApex); bind(QString::fromLatin1(FieldIds::sigmaPrismIncidence), m_sigmaIncidence);
    bind(QString::fromLatin1(FieldIds::sigmaWavelength), m_sigmaLambda);

    m_materialLabel = new QLabel("Prism material");
    m_materialLabel->setObjectName("fieldLabel");
    m_surroundLabel = new QLabel("Surrounding medium");
    m_surroundLabel->setObjectName("fieldLabel");
    QVBoxLayout* f = controlLayouts.fields;
    f->addWidget(m_mode);
    m_mode->setToolTip("Single ray: trace one ray through the prism.  Dispersion: show how different wavelengths bend differently.");
    f->addWidget(labeled(m_materialLabel, m_material));
    m_material->setToolTip("Prism material preset (uses Cauchy dispersion if available).");
    f->addWidget(labeled(m_surroundLabel, m_surround));
    m_surround->setToolTip("Surrounding medium preset (usually air).");
    f->addWidget(labeled("Apex angle · A", m_apex));
    m_apex->setToolTip("Apex angle of the prism in degrees (typically 60° for equilateral).");
    f->addWidget(labeled("Incidence angle · i₁", m_incidence));
    m_incidence->setToolTip("Angle of incidence on the first face, measured from the normal, in degrees.");
    f->addWidget(labeled("Light source", m_lightSource));
    f->addWidget(labeled("Wavelength · λ", m_lambda));
    m_lambda->setToolTip("Wavelength in nm. Used for Cauchy dispersion (e.g. 589.3 nm sodium D line).");

    // خيارات إظهار الأعمدة المقامة (Normals) وزوايا الانحراف/الانكسار على الرسم
    m_chkNormals = new ToggleBar("Show normals");
    m_chkNormals->setChecked(true);
    m_chkNormals->setObjectName("rayToggle");
    m_chkNormals->setProperty("persistentStateKey", QStringLiteral("Show normals"));
    m_chkNormals->setProperty("overlayKind", "normals");
    m_chkBends = new ToggleBar("Show bend angles");
    m_chkBends->setChecked(true);
    m_chkBends->setObjectName("rayToggle");
    m_chkBends->setProperty("persistentStateKey", QStringLiteral("Show bend angles"));
    m_chkBends->setProperty("overlayKind", "bendAngles");
    auto* prismDiagramOptions = diagramOptions("prismDiagramOptions", {m_chkNormals, m_chkBends});
    f->addWidget(prismDiagramOptions);

    f->addWidget(uncertaintyInputs({{"σ(n prism)", m_sigmaNPrism}, {"σ(n medium)", m_sigmaNMedium},
                                    {"σ(A)", m_sigmaApex}, {"σ(i₁)", m_sigmaIncidence}, {"σ(λ)", m_sigmaLambda}}));
    m_sigmaNPrism->setToolTip("Standard uncertainty (1σ) on prism index. Enter 0 to treat as exact.");
    m_sigmaNMedium->setToolTip("Standard uncertainty (1σ) on medium index. Enter 0 to treat as exact.");
    m_sigmaApex->setToolTip("Standard uncertainty (1σ) on apex angle. Enter 0 to treat as exact.");
    m_sigmaIncidence->setToolTip("Standard uncertainty (1σ) on incidence angle. Enter 0 to treat as exact.");
    m_sigmaLambda->setToolTip("Standard uncertainty (1σ) on wavelength. Enter 0 to treat as exact.");

    // ---- Preset scenario buttons (أزرار السيناريوهات الجاهزة للمنشور) ----
    auto* presetGrid = new QGridLayout;
    presetGrid->setHorizontalSpacing(ThemeManager::space(UiSpace::Compact));
    presetGrid->setVerticalSpacing(ThemeManager::space(UiSpace::Compact));
    presetGrid->setColumnStretch(0, 1);
    presetGrid->setColumnStretch(1, 1);
    int presetIndex = 0;
    auto makePreset = [&](const QString& label, double apex, double incidence, const QString& material, const QString& surround) {
        auto* b = presetButton(label, label, ThemeManager::scaled(30), QSizePolicy::Preferred, 0);
        connect(b, &QPushButton::clicked, this, [this, apex, incidence, material, surround] {
            m_syncing = true;
            applyPreset(apex, incidence, material, surround);
            m_syncing = false;
            apply(false);
        });
        presetGrid->addWidget(b, presetIndex / 2, presetIndex % 2);
        ++presetIndex;
        return b;
    };
    m_presetEquilateral = makePreset("Equilateral · crown", 60.0, 48.5904, "crown", "air");
    m_presetMinDev = makePreset("Min dev finder · 60°", 60.0, 30.0, "crown", "air");
    m_presetThin = makePreset("Thin prism · A=10°", 10.0, 5.0, "crown", "air");
    m_presetHighIndex = makePreset("High index · flint", 60.0, 45.0, "flint", "air");
    foldout(f, "Presets", presetGrid, QStringLiteral("experimentFoldout"));

    // ---- Minimum-deviation finder (زر لضبط زاوية السقوط على زاوية النهاية الصغرى للانحراف) ----
    m_btnMinDev = new QPushButton("Set i → i_min");
    m_btnMinDev->setObjectName("secondary");
    m_btnMinDev->setCursor(Qt::PointingHandCursor);
    m_btnMinDev->setMinimumHeight(ThemeManager::scaled(34));
    f->addWidget(m_btnMinDev);
    buildButtons(f, "SI units · angles in degrees", controlLayouts.actions);

    // المنطقة الوسطى: رسم مسار الشعاع في المنشور بالأعلى، ومنحنى الانحراف مقابل زاوية السقوط بالأسفل
    m_canvas = new PrismCanvas;
    m_diagram = new Panel("Prism ray path", "SYMMETRIC PASSAGE");
    m_diagram->body()->setContentsMargins(
        0, 0,
        0, 0);
    m_diagram->body()->setSpacing(ThemeManager::space(UiSpace::Compact));
    auto* prismHelpBtn = helpButton(this, "How to use — Prisms",
        "<h3>Prisms</h3>"
        "<p><b>A:</b> apex angle of the prism in degrees.</p>"
        "<p><b>i₁:</b> angle of incidence on the first face from the normal, in degrees.</p>"
        "<p><b>λ:</b> wavelength in nm (for dispersion calculations).</p>"
        "<p><b>Diagram options:</b> use the Experiment controls toggle bars to show or hide surface normals and bend-angle labels.</p>"
        "<p><b>Minimum deviation:</b> press the Set i → i_min button to find the angle of minimum deviation, where the ray passes symmetrically through the prism.</p>"
        "<p><b>White light mode:</b> shows how different colours (wavelengths) separate due to wavelength-dependent refractive index.</p>"
        "<p>Presets include equilateral crown (60°), minimum deviation finder, thin prism (10°), and high-index flint.</p>");
    m_diagram->addHeaderWidget(prismHelpBtn);
    m_diagram->body()->addWidget(m_canvas, 1);
    m_chart = new LineChart;
    m_chartPanel = new Panel("Deviation vs. incidence angle", "");
    m_chartPanel->body()->setContentsMargins(
        0, 0,
        0, 0);
    m_chartPanel->body()->addWidget(m_chart);
    cols.center->addWidget(m_diagram, 3);
    cols.center->addWidget(m_chartPanel, 2);

    // العمود الأيمن: النتائج، الملاحظات الداخلية، وحالة خروج الشعاع
    m_results = new Panel("Results", ctx->nextRunLabel());
    m_reg = new RegisterView;
    m_noticeInline = new NoticeCard;
    m_footnote = new QLabel;
    m_footnote->setObjectName("mono");
    m_footnote->setWordWrap(true);
    m_results->body()->addWidget(m_reg);
    m_results->body()->addWidget(m_noticeInline);
    m_results->body()->addWidget(m_footnote);
    m_noticeExit = new NoticeCard;
    m_results->body()->addWidget(m_noticeExit);
    addResultsPanel(cols.right, m_results);
    setPanels(m_diagram, m_chartPanel, m_results, "SYMMETRIC PASSAGE", "");

    // ربط الإشارات وتحديث الحالة عند التفاعل
    connect(m_mode, &ModeTabs::currentChanged, this, [this](int modeIdx) {
        if (!m_syncing && m_lightSource)
            selectLightSourceForWavelength(m_lightSource, m_lambda->value(), modeIdx == 1);
        apply(false);
    });
    connect(m_lightSource, &QComboBox::activated, this, [this] {
        const double w = m_lightSource->currentData().toDouble();
        if (w == 0.0) {
            m_mode->setCurrent(1);
        } else {
            if (w > 0.0) m_lambda->setValue(w, 1);
            m_mode->setCurrent(0);
        }
        apply(false);
    });
    connect(m_material, &QComboBox::activated, this, [this] { apply(false); });
    connect(m_surround, &QComboBox::activated, this, [this] { apply(false); });
    connect(m_lambda, &UnitField::edited, this, [this] {
        bool ok = false;
        const double v = m_lambda->value(&ok);
        if (ok && m_lightSource && std::fabs(m_lightSource->currentData().toDouble() - v) > 1e-9) {
            const QSignalBlocker block(m_lightSource);
            m_lightSource->setCurrentIndex(m_lightSource->count() - 1);
            if (m_mode->current() == 1) m_mode->setCurrent(0);
        }
        apply(false);
    });
    for (auto* field : {m_apex, m_incidence, m_sigmaNPrism, m_sigmaNMedium, m_sigmaApex, m_sigmaIncidence, m_sigmaLambda})
        connect(field, &UnitField::edited, this, [this] { apply(false); });
    connect(m_btnMinDev, &QPushButton::clicked, this, &PrismsPage::setMinimumDeviation);
    connect(m_chkNormals, &QCheckBox::toggled, m_canvas, &PrismCanvas::setShowNormals);
    connect(m_chkBends, &QCheckBox::toggled, m_canvas, &PrismCanvas::setShowBends);
    connect(m_canvas, &PrismCanvas::incidenceAngleChanged, this, [this](double angleDegrees) {
        m_incidence->setValue(std::clamp(angleDegrees, 0.0, 89.0), 2);
        apply(false);
    });
    reset();
}

// حساب معامل الانكسار للوسط عند طول موجي محدد باستخدام معادلة كوشي للتشتت (إن وجدت)
double PrismsPage::indexOf(QComboBox* combo, double lambda) const {
    const auto* m = m_ctx->presets.findMedium(combo->currentData().toString().toStdString());
    if (!m) return 1.5;
    return (m->cauchyA != 0.0 || m->cauchyB != 0.0) ? PC::cauchyIndex(m->cauchyA, m->cauchyB, lambda) : m->n;
}

// تطبيق أحد السيناريوهات الجاهزة للمنشور
void PrismsPage::applyPreset(double apex, double incidence, const QString& material, const QString& surround) {
    m_apex->setValue(apex, 2);
    m_incidence->setValue(incidence, 4);
    for (int i = 0; i < m_material->count(); ++i) {
        if (m_material->itemData(i).toString() == material) { m_material->setCurrentIndex(i); break; }
    }
    for (int i = 0; i < m_surround->count(); ++i) {
        if (m_surround->itemData(i).toString() == surround) { m_surround->setCurrentIndex(i); break; }
    }
}

// حساب وضبط زاوية السقوط المناظرة لأقل انحراف (Minimum Deviation)
void PrismsPage::setMinimumDeviation() {
    const double nPrism = indexOf(m_material, m_lambda->value());
    const double nMedium = indexOf(m_surround, m_lambda->value());
    const auto imin = PC::minimumDeviationIncidenceDeg(nPrism, nMedium, m_apex->value());
    if (!imin) return;
    m_syncing = true;
    m_incidence->setValue(*imin, 4);
    m_syncing = false;
    apply(false);
}

// إعادة ضبط تجربة المنشور إلى الإعدادات الافتراضية (خط الصوديوم 589.3 nm وزجاج تاجي 60 درجة)
void PrismsPage::reset() {
    if (m_canvas) m_canvas->resetSimulation();
    m_mode->setCurrent(0);
    m_material->setCurrentIndex(m_material->findData("crown"));
    m_surround->setCurrentIndex(m_surround->findData("air"));
    m_apex->setValue(60.0, 2);
    m_incidence->setValue(48.5904, 4);
    m_lambda->setValue(589.3, 1);
    selectLightSourceForWavelength(m_lightSource, 589.3, false);
    m_sigmaNPrism->setValue(0.0, 5); m_sigmaNMedium->setValue(0.0, 5);
    m_sigmaApex->setValue(0.0, 4); m_sigmaIncidence->setValue(0.0, 4); m_sigmaLambda->setValue(0.0, 4);
    m_haveLast = false;
    apply(false);
}

void PrismsPage::startExperimentMotion() {
    if (m_canvas) m_canvas->startSimulation();
}

void PrismsPage::stopExperimentMotion() {
    if (m_canvas) m_canvas->stopSimulation();
}

// الدالة الرئيسية لحساب مسار الشعاع في المنشور وتشتت الطيف ورسم منحنى الانحراف
void PrismsPage::apply(bool record) {
    if (m_syncing || !readFields()) return;
    PrismInput in;
    in.apex = m_apex->value(); in.incidence = m_incidence->value(); in.wavelengthNm = m_lambda->value();
    in.sigmaNPrism = m_sigmaNPrism->value(); in.sigmaNMedium = m_sigmaNMedium->value();
    in.sigmaApex = m_sigmaApex->value(); in.sigmaIncidence = m_sigmaIncidence->value(); in.sigmaWavelengthNm = m_sigmaLambda->value();
    in.dispersion = m_mode->current() == 1;
    const double lambda = std::max(1.0, in.wavelengthNm);
    in.nPrism = indexOf(m_material, lambda);
    in.nMedium = indexOf(m_surround, lambda);
    // حساب مشتقة معامل الانكسار بالنسبة للطول الموجي (dn/dλ) لنشر عدم اليقين
    auto wavelengthSlope = [this, lambda](QComboBox* combo) {
        const auto* medium = m_ctx->presets.findMedium(combo->currentData().toString().toStdString());
        if (!medium || medium->cauchyB == 0.0) return 0.0;
        return -2.0 * medium->cauchyB * 1e6 / (lambda * lambda * lambda);
    };
    in.dnPrismDlambda = wavelengthSlope(m_material);
    in.dnMediumDlambda = wavelengthSlope(m_surround);
    m_materialLabel->setText(QString("Prism material · n = %1").arg(in.nPrism, 0, 'f', 3));
    m_surroundLabel->setText(QString("Surrounding medium · n = %1").arg(in.nMedium, 0, 'f', 3));
    m_diagram->setTitle(in.dispersion ? "Prism ray path · spectrum" : "Prism ray path");
    setPanels(m_diagram, m_chartPanel, m_results,
              in.dispersion ? "7 COLOURS · 400–700 NM" : "SYMMETRIC PASSAGE", "");

    const Report r = ER::prism(in, reportContext());
    m_reg->setRegister(r.registers[0]);
    if (r.notices.size() >= 2) { m_noticeInline->setNotice(r.notices[0]); m_noticeInline->show(); m_noticeExit->setNotice(r.notices[1]); }
    else { m_noticeInline->hide(); m_noticeExit->setNotice(r.notices[0]); }
    m_footnote->setText(q(r.footnote));
    m_footnote->setVisible(!r.footnote.empty());
    applyIssues(r);
    if (r.paused) return;

    m_last = r;
    m_haveLast = true;
    captureValid();
    QList<PrismPath> extra;
    if (in.dispersion) {
        // The fan's seven lines are the actual visible spectrum, coloured by the same observer fit the other
        // diagrams use (450 nm indigo, 580 nm yellow, 700 nm red), so the prism matches a real white-light fan.
        static constexpr double spectrum[] = {700.0, 620.0, 580.0, 540.0, 490.0, 450.0, 400.0};
        extra.reserve(qsizetype(std::size(spectrum)));
        for (const double wavelengthNm : spectrum) {
            extra.append({spectralInk(wavelengthNm), wavelengthNm,
                          indexOf(m_material, wavelengthNm),
                          indexOf(m_surround, wavelengthNm)});
        }
    }
    m_canvas->setInput(in, extra);

    // رسم منحنى زاوية الانحراف δ كدالة في زاوية السقوط i1
    ChartSeries curve;
    double lo = 1e9, hi = -1e9;
    for (int ai = 70; ai * 0.5 <= 65.0; ++ai) {
        const double a = ai * 0.5;
        const auto p = PC::prism(in.nPrism, in.nMedium, in.apex, a);
        if (!p.valid || p.entryTir || p.exitTir) continue;
        curve.points << QPointF(a, p.deviation);
        lo = std::min(lo, p.deviation);
        hi = std::max(hi, p.deviation);
    }
    curve.line = true;
    ChartSeries samples;
    samples.markers = true;
    for (const auto& row : ER::prismSweep(in).rows) if (std::isfinite(row[1])) {
        samples.points << QPointF(row[0], row[1]);
        samples.xUncertainties << row[2]; samples.yUncertainties << row[3];
    }
    if (!curve.points.isEmpty()) {
        int y0 = int(std::floor(lo)) - 1, y1 = int(std::ceil(hi)) + 1;
        y1 = y0 + static_cast<int>(std::ceil((y1 - y0) / 4.0)) * 4;
        m_chart->setAxes(35, 65, 4, 1, "i₁ (°)", y0, y1, 2, 0, "δ (°)");
    }
    m_chart->setSeries({curve, samples});
    const auto imin = PC::minimumDeviationIncidenceDeg(in.nPrism, in.nMedium, in.apex);
    m_chart->setMarkerX(imin.value_or(0), imin.has_value());
    m_chart->setLegend({"Sweep samples · error bars = 1σ"}, imin ? QString("Ray-traced deviation · minimum at %1°").arg(*imin, 0, 'f', 2) : "");

    m_ctx->publish({"Prisms", r.parameters, r.registers, r.headline, ER::prismSweep(in), {}});
    if (record) {
        m_ctx->recordRun("Prisms", QString("Prism A %1° · i₁ %2°").arg(in.apex).arg(in.incidence, 0, 'f', 2), q(r.headline), true);
        refreshMetas(false);
        // At compact widths the controls and Results live in separate tabs. A successful explicit
        // calculation should take the student to its answer instead of leaving it hidden behind
        // the Controls tab. In the desktop layout there is no responsive tab to change.
        if (auto* responsiveTabs = findChild<QTabWidget*>(QStringLiteral("responsiveExperimentTabs"))) {
            const int resultsTab = responsiveTabs->indexOf(m_results->parentWidget());
            if (resultsTab >= 0) responsiveTabs->setCurrentIndex(resultsTab);
        }
    }
}

// ============================================================================
// 4. صفحة تجربة تداخل الموجات - الشق المزدوج ليونج (Wave Interference)
// ============================================================================
WavePage::WavePage(AppContext* ctx, QWidget* parent)
    : ExperimentPage("Wave Interference", "Young's double-slit · live particle and wave simulation", "Wave Interference", ctx, parent),
      m_activeParticleMode(WaveParticleMode::CoherentLight) {
    auto cols = addThreeColumns(330, 290, true);
    auto* row = qobject_cast<QHBoxLayout*>(content()->itemAt(content()->count() - 1)->layout());
    if (row) row->setSpacing(ThemeManager::space(UiSpace::Standard));
    for (QVBoxLayout* column : {cols.left, cols.center, cols.right}) column->setSpacing(ThemeManager::space(UiSpace::Standard));
    auto* controls = new Panel("Experiment controls");
    const ExperimentControlLayouts controlLayouts = createExperimentControls(controls);
    cols.left->addWidget(controls, 1);

    // اختيار مصدر الضوء ووضع الجسيمات (ضوء مترابط، فوتون مفرد، إلكترونات)
    m_source = new QComboBox;
    populateLightSourceCombo(m_source);
    m_source->setProperty("persistentStateKey", QStringLiteral("Light source · λ preset"));
    m_particleMode = new QComboBox;
    m_particleMode->setObjectName("doubleSlitParticleMode");
    m_particleMode->setProperty("persistentStateKey", QStringLiteral("Particle mode"));
    m_particleMode->addItem("Coherent light · many photons", static_cast<int>(WaveParticleMode::CoherentLight));
    m_particleMode->addItem("Single photons · build the pattern", static_cast<int>(WaveParticleMode::SinglePhoton));
    m_particleMode->addItem("Electrons · 1 eV de Broglie", static_cast<int>(WaveParticleMode::Electron));

    // عناصر التحكم في معدل إطلاق الجسيمات (من 1 إلى 50 جسيم/ثانية) وعداد الكشف
    m_particleRunControls = new QWidget;
    m_particleRunControls->setObjectName("doubleSlitParticleRunControls");
    auto* particleRunLayout = new QVBoxLayout(m_particleRunControls);
    particleRunLayout->setContentsMargins(8, 6, 8, 6);
    particleRunLayout->setSpacing(ThemeManager::space(UiSpace::Micro));
    auto* rateHeading = new QHBoxLayout;
    m_particleRateCaption = new QLabel("Photon rate", m_particleRunControls);
    m_particleRateCaption->setObjectName("doubleSlitParticleRateCaption");
    m_particleRateValue = new QLabel("10/s", m_particleRunControls);
    m_particleRateValue->setObjectName("doubleSlitParticleRateValue");
    m_particleRateValue->setAccessibleName("10 particles per second");
    rateHeading->addWidget(m_particleRateCaption);
    rateHeading->addStretch(1);
    rateHeading->addWidget(m_particleRateValue);
    particleRunLayout->addLayout(rateHeading);

    m_particleRate = new QSlider(Qt::Horizontal, m_particleRunControls);
    m_particleRate->setObjectName("doubleSlitParticleRate");
    m_particleRate->setProperty("persistentStateKey", QStringLiteral("Particle rate"));
    m_particleRate->setRange(1, 50);
    m_particleRate->setValue(10);
    m_particleRate->setTickInterval(10);
    m_particleRate->setAccessibleName("Particle emission rate");
    m_particleRate->setAccessibleDescription("Number of individual particles sent toward the double slit per second.");
    m_particleRate->setToolTip("Adjust how quickly photons or electrons are emitted, from 1 to 50 particles per second.");
    particleRunLayout->addWidget(m_particleRate);

    auto* rateRange = new QHBoxLayout;
    auto* rateMinimum = new QLabel("1/s", m_particleRunControls);
    auto* rateMaximum = new QLabel("50/s", m_particleRunControls);
    rateMinimum->setObjectName("doubleSlitParticleRateMinimum");
    rateMaximum->setObjectName("doubleSlitParticleRateMaximum");
    rateRange->addWidget(rateMinimum);
    rateRange->addStretch(1);
    rateRange->addWidget(rateMaximum);
    particleRunLayout->addLayout(rateRange);

    auto* detectionActions = new QHBoxLayout;
    m_clearDetectionsButton = new QPushButton("Clear detections", m_particleRunControls);
    m_clearDetectionsButton->setObjectName("doubleSlitClearDetections");
    m_clearDetectionsButton->setToolTip("Clear the accumulated screen impacts and restart the live particle sequence.");
    m_detectionCountLabel = new QLabel("Detected: 0", m_particleRunControls);
    m_detectionCountLabel->setObjectName("doubleSlitDetectionCount");
    m_detectionCountLabel->setAccessibleName("Detected particles: 0");
    detectionActions->addWidget(m_clearDetectionsButton);
    detectionActions->addStretch(1);
    detectionActions->addWidget(m_detectionCountLabel);
    particleRunLayout->addLayout(detectionActions);
    m_particleRunControls->setVisible(false);

    // وضع المختبر: توقع نمط التداخل (Predict) أو القياس العكسي لاستنتاج أحد المتغيرات (Measure from a fringe)
    m_labMode = new QComboBox;
    m_labMode->addItems({"Predict", "Measure from a fringe"});
    m_labMode->setObjectName("doubleSlitLabMode");
    m_labMode->setProperty("persistentStateKey", QStringLiteral("Lab mode"));
    m_inferenceTarget = new QComboBox;
    m_inferenceTarget->addItem("Wavelength λ", static_cast<int>(SlitInferenceTarget::Wavelength));
    m_inferenceTarget->addItem("Slit separation d", static_cast<int>(SlitInferenceTarget::Separation));
    m_inferenceTarget->addItem("Screen distance L", static_cast<int>(SlitInferenceTarget::ScreenDistance));
    m_inferenceTarget->setObjectName("doubleSlitInferenceTarget");
    m_inferenceTarget->setProperty("persistentStateKey", QStringLiteral("Inference target"));

    // حقول الطول الموجي (λ)، المسافة بين الشقين (d)، بُعد الشاشة (L)، رتبة الهدبة (m)
    m_lambda = new UnitField("nm"); m_lambda->setObjectName(FieldIds::wavelength);
    m_d = new UnitField("mm"); m_d->setObjectName(FieldIds::slitSeparation);
    m_L = new UnitField("m"); m_L->setObjectName(FieldIds::screenDistance);
    m_order = new UnitField;
    m_order->setProperty("fieldId", QString::fromLatin1(FieldIds::order));
    m_order->setSpinner(true, 1.0);
    m_sigmaLambda = new UnitField("nm"); m_sigmaD = new UnitField("mm"); m_sigmaL = new UnitField("m");
    m_measuredPosition = new UnitField("mm");
    m_sigmaMeasuredPosition = new UnitField("mm");
    m_measuredPosition->setObjectName(FieldIds::measuredFringePosition);
    m_sigmaMeasuredPosition->setObjectName(FieldIds::sigmaMeasuredFringePosition);
    m_sigmaLambda->setObjectName(FieldIds::sigmaWavelength);
    m_sigmaD->setObjectName(FieldIds::sigmaSlitSeparation);
    m_sigmaL->setObjectName(FieldIds::sigmaScreenDistance);
    bind(QString::fromLatin1(FieldIds::wavelength), m_lambda); bind(QString::fromLatin1(FieldIds::slitSeparation), m_d); bind(QString::fromLatin1(FieldIds::screenDistance), m_L); bind(QString::fromLatin1(FieldIds::order), m_order);
    bind(QString::fromLatin1(FieldIds::sigmaWavelength), m_sigmaLambda); bind(QString::fromLatin1(FieldIds::sigmaSlitSeparation), m_sigmaD);
    bind(QString::fromLatin1(FieldIds::sigmaScreenDistance), m_sigmaL);
    bind(QString::fromLatin1(FieldIds::measuredFringePosition), m_measuredPosition);
    bind(QString::fromLatin1(FieldIds::sigmaMeasuredFringePosition), m_sigmaMeasuredPosition);

    // حقول عرض الشق المفرد (a) ونسبة الشدة بين الشقين (I2/I1)
    m_slitWidth = new UnitField("mm");  m_slitWidth->setSpinner(true, 0.01);
    m_slitWidth->setObjectName(FieldIds::slitWidth);
    bind(QString::fromLatin1(FieldIds::slitWidth), m_slitWidth);
    m_intensityRatio = new UnitField;  m_intensityRatio->setSpinner(true, 0.01);
    m_intensityRatio->setObjectName(FieldIds::intensityRatio);
    bind(QString::fromLatin1(FieldIds::intensityRatio), m_intensityRatio);

    // خيارات استخدام المعادلة الهندسية الدقيقة وإظهار غلاف الحيود (Diffraction envelope)
    m_chkExact = new ToggleBar("Use exact geometry");  m_chkExact->setObjectName("exactFormulaToggle");
    m_chkExact->setProperty("persistentStateKey", QStringLiteral("Use exact geometry"));
    m_chkEnvelope = new ToggleBar("Show diffraction envelope");  m_chkEnvelope->setObjectName("showEnvelopeToggle");
    m_chkEnvelope->setProperty("persistentStateKey", QStringLiteral("Show diffraction envelope"));

    // التبديل بين عرض الشدة الضوئية (Intensity) وجبهات الموجات (Wavefronts)
    m_view = new ModeTabs({"Intensity", "Wavefronts"});
    m_view->setObjectName("waveModeTabs");
    m_view->setProperty("persistentStateKey", QStringLiteral("View"));
    // Keep the mode tabs outside the scrolling fields so either display mode remains reachable
    // at compact sizes; the pinned action footer stays at the bottom of the controls panel.
    if (controlLayouts.panel) controlLayouts.panel->insertWidget(1, m_view);
    QVBoxLayout* f = controlLayouts.fields;
    f->addWidget(labeled("Particle mode", m_particleMode));
    m_particleMode->setToolTip("Choose a coherent light beam, individual photons, or 1 eV electrons with their de Broglie wavelength.");
    f->addWidget(m_particleRunControls);
    f->addWidget(labeled("Lab mode", m_labMode));
    f->addWidget(labeled("Light source · λ preset", m_source));
    m_source->setToolTip("Choose a red, green, or blue optical wavelength, or Custom to enter λ manually. Electron mode locks this field to its de Broglie wavelength.");
    f->addWidget(labeled("Wavelength · λ", m_lambda));
    m_lambda->setToolTip("Wavelength of the light in nm (e.g. 532 nm for a green laser).");
    f->addWidget(labeled("Slit separation · d", m_d));
    m_d->setToolTip("Center-to-center slit separation in mm. This moves the drawn slit pair and changes the live fringe spacing (β = λL/d).");
    f->addWidget(labeled("Screen distance · L", m_L));
    m_L->setToolTip("Distance from the slits to the screen in m. This moves the drawn screen and changes the live fringe spacing (β ∝ L).");
    f->addWidget(labeled("Fringe order · m", m_order));
    m_order->setToolTip("Integer fringe order. Central maximum is m=0; maxima at mλ/d, minima at (m+½)λ/d. Measurement mode uses a positive order m > 0.");

    // واجهة القياس المعملي باستخدام الميكروسكوب المتحرك (Travelling microscope)
    m_measurementFields = new QWidget;
    m_measurementFields->setObjectName("doubleSlitMeasurementFields");
    auto* measurementLayout = new QVBoxLayout(m_measurementFields);
    measurementLayout->setContentsMargins(0, 0, 0, 0);
    measurementLayout->setSpacing(ThemeManager::space(UiSpace::Compact));
    measurementLayout->addWidget(labeled("Infer from measured fringe", m_inferenceTarget));
    measurementLayout->addWidget(labeled("Measured position · yₘ", m_measuredPosition));
    measurementLayout->addWidget(uncertaintyInputs({{"σ(yₘ)", m_sigmaMeasuredPosition}}));
    m_measuredPosition->setToolTip("Distance from the central maximum to the observed m-th bright fringe, in mm. In measurement mode, click the intensity chart or click/drag P on the 2D screen.");
    m_sigmaMeasuredPosition->setToolTip("Independent standard uncertainty (1σ) on the measured fringe position yₘ.");
    auto* microscopeBlock = new QWidget(m_measurementFields);
    microscopeBlock->setObjectName("doubleSlitMicroscope");
    auto* microscopeLayout = new QVBoxLayout(microscopeBlock);
    microscopeLayout->setContentsMargins(0, 4, 0, 0);
    microscopeLayout->setSpacing(ThemeManager::space(UiSpace::Micro));
    auto* microscopeTitle = new QLabel("Travelling microscope · least count 0.01 mm", microscopeBlock);
    microscopeTitle->setObjectName("doubleSlitMicroscopeTitle");
    m_microscopeReadout = new QLabel(microscopeBlock);
    m_microscopeReadout->setObjectName("doubleSlitMicroscopeReadout");
    m_microscopeReadout->setWordWrap(true);
    auto* microscopeButtons = new QHBoxLayout;
    microscopeButtons->setSpacing(ThemeManager::space(UiSpace::Micro));
    m_recordMicroscopeReading = new QPushButton("Record reading", microscopeBlock);
    m_recordMicroscopeReading->setObjectName("doubleSlitRecordReading");
    m_clearMicroscopeReadings = new QPushButton("Clear readings", microscopeBlock);
    m_clearMicroscopeReadings->setObjectName("doubleSlitClearReadings");
    m_clearMicroscopeReadings->setEnabled(false);
    microscopeButtons->addWidget(m_recordMicroscopeReading);
    microscopeButtons->addWidget(m_clearMicroscopeReadings);
    m_microscopeTable = new QTableWidget(0, 4, microscopeBlock);
    m_microscopeTable->setObjectName("doubleSlitMicroscopeTable");
    m_microscopeTable->setHorizontalHeaderLabels({"#", "m", "Reading (mm)", "Gap (mm)"});
    m_microscopeTable->verticalHeader()->hide();
    m_microscopeTable->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_microscopeTable->horizontalHeader()->setStretchLastSection(true);
    m_microscopeTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_microscopeTable->setSelectionMode(QAbstractItemView::SingleSelection);
    m_microscopeTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_microscopeTable->setAlternatingRowColors(true);
    m_microscopeTable->setMinimumHeight(84);
    m_microscopeTable->setMaximumHeight(132);
    m_microscopeFit = new QLabel("Record readings at two different fringe orders to fit β.", microscopeBlock);
    m_microscopeFit->setObjectName("doubleSlitMicroscopeFit");
    m_microscopeFit->setWordWrap(true);
    microscopeLayout->addWidget(microscopeTitle);
    microscopeLayout->addWidget(m_microscopeReadout);
    microscopeLayout->addLayout(microscopeButtons);
    microscopeLayout->addWidget(m_microscopeTable);
    microscopeLayout->addWidget(m_microscopeFit);
    measurementLayout->addWidget(microscopeBlock);
    m_recordMicroscopeReading->setToolTip("Quantize the current fringe position to the microscope's 0.01 mm least count and add it to the reading table.");
    m_clearMicroscopeReadings->setToolTip("Clear the microscope table and its fitted fringe spacing.");
    m_measurementFields->setVisible(false);
    f->addWidget(m_measurementFields);
    f->addWidget(labeled("Slit width · a (envelope)", m_slitWidth));
    m_slitWidth->setToolTip("Finite slit width in mm (0 = ideal slits). Creates a diffraction envelope that modulates the interference fringes.");
    f->addWidget(labeled("Intensity ratio I₂/I₁", m_intensityRatio));
    m_intensityRatio->setToolTip("Relative intensity of the second slit compared to the first (1.0 = equal intensities).");
    f->addWidget(uncertaintyInputs({{"σ(λ)", m_sigmaLambda}, {"σ(d)", m_sigmaD}, {"σ(L)", m_sigmaL}}));
    m_sigmaLambda->setToolTip("Standard uncertainty (1σ) on wavelength. Enter 0 to treat as exact.");
    m_sigmaD->setToolTip("Standard uncertainty (1σ) on slit separation. Enter 0 to treat as exact.");
    m_sigmaL->setToolTip("Standard uncertainty (1σ) on screen distance. Enter 0 to treat as exact.");
    m_chkExact->setToolTip("Solve the exact finite-screen path condition r₂ − r₁ = mλ for the selected bright fringe instead of using yₘ ≈ mλL/d.");
    f->addWidget(diagramOptions("waveDiagramOptions", {m_chkExact, m_chkEnvelope}));
    m_chkEnvelope->setToolTip("Show the single-slit diffraction envelope that modulates the double-slit interference pattern.");
    m_view->setAccessibleName("2D display mode");
    m_view->setToolTip("Both views show the same animated two-dimensional bench. Intensity emphasizes screen detections; Wavefronts emphasizes the moving Huygens fronts.");
    buildButtons(f, "Small angles: y ≈ Lθ. Ideal narrow slits.", controlLayouts.actions);

    // ---- Light and matter presets: the electron button uses λ = h/√(2mₑE) at 1 eV. ---
    auto* presetGrid = new QGridLayout;
    presetGrid->setHorizontalSpacing(ThemeManager::space(UiSpace::Compact));
    presetGrid->setVerticalSpacing(ThemeManager::space(UiSpace::Compact));
    presetGrid->setColumnStretch(0, 1);
    presetGrid->setColumnStretch(1, 1);
    int presetIndex = 0;
    auto makePreset = [&](const QString& label, const QString& detail, double lambda, double d, double L,
                          double slitWidth, WaveParticleMode mode) {
        auto* b = presetButton(label, detail, ThemeManager::scaled(32), QSizePolicy::Preferred, 0);
        connect(b, &QPushButton::clicked, this, [this, lambda, d, L, slitWidth, mode] {
            setParticleMode(mode);
            if (mode == WaveParticleMode::Electron) {
                m_lambda->setValue(lambda, 4);
                m_source->setCurrentIndex(m_source->count() - 1);
            } else {
                m_lastLightWavelengthNm = lambda;
                m_lambda->setValue(lambda, 1);
                int sourceIndex = m_source->count() - 1;
                for (int i = 0; i < m_source->count(); ++i) {
                    const double sourceLambda = m_source->itemData(i).toDouble();
                    if (sourceLambda > 0.0 && std::fabs(sourceLambda - lambda) < 1e-6) {
                        sourceIndex = i;
                        break;
                    }
                }
                m_source->setCurrentIndex(sourceIndex);
            }
            m_d->setValue(d, 3);
            m_L->setValue(L, 3);
            m_slitWidth->setValue(slitWidth, 4);
            m_chkEnvelope->setChecked(slitWidth > 0.0);
            apply(false);
        });
        presetGrid->addWidget(b, presetIndex / 2, presetIndex % 2);
        ++presetIndex;
        return b;
    };
    (void)makePreset("Red laser", "650 nm · d = 0.25 mm · L = 1.5 m", 650.0, 0.25, 1.5, 0.0,
                     WaveParticleMode::CoherentLight);
    (void)makePreset("Green laser", "532 nm · d = 0.20 mm · L = 1.0 m", 532.0, 0.20, 1.0, 0.0,
                     WaveParticleMode::CoherentLight);
    (void)makePreset("Blue laser", "450 nm · d = 0.20 mm · L = 1.0 m", 450.0, 0.20, 1.0, 0.0,
                     WaveParticleMode::CoherentLight);
    (void)makePreset("Electrons", "1 eV · λdB = 1.226 nm · d = 0.01 mm · L = 10 m", 1.2264, 0.01, 10.0, 0.0,
                     WaveParticleMode::Electron);
    (void)makePreset("Single photon", "532 nm · one detection at a time · d = 0.20 mm · L = 1.0 m", 532.0, 0.20, 1.0, 0.0,
                     WaveParticleMode::SinglePhoton);
    (void)makePreset("Envelope", "532 nm · d = 0.20 mm · L = 1.5 m · a = 0.05 mm", 532.0, 0.20, 1.5, 0.05,
                     WaveParticleMode::CoherentLight);
    foldout(f, "Presets", presetGrid, QStringLiteral("experimentFoldout"));

    // لوحة المحاكاة ثنائية الأبعاد للشق المزدوج وربط إشارات السحب والكشف
    m_canvas = new WaveCanvas;
    m_canvas->setObjectName("doubleSlit2dCanvas");
    connect(m_canvas, &WaveCanvas::screenDistanceChanged, this, [this](double distanceM) {
        if (!m_L->isEnabled()) return;
        m_L->setValue(std::clamp(distanceM, 0.05, 10.0), 2);
        apply(false);
    });
    m_canvas->setParticleRate(m_particleRate->value());
    connect(m_particleRate, &QSlider::valueChanged, this, [this](int rate) {
        m_particleRateValue->setText(QStringLiteral("%1/s").arg(rate));
        m_particleRateValue->setAccessibleName(QStringLiteral("%1 particles per second").arg(rate));
        if (m_canvas) m_canvas->setParticleRate(rate);
    });
    connect(m_clearDetectionsButton, &QPushButton::clicked, m_canvas, &WaveCanvas::clearDetections);
    connect(m_canvas, &WaveCanvas::screenDetectionOccurred, this, [this] {
        // A detector hit is the current optics simulation's real collision event. Keep this mapping
        // at the Qt UI boundary; the numerical wave model remains independent of audio.
        if (m_ctx) emit m_ctx->collisionOccurred();
    });
    connect(m_canvas, &WaveCanvas::detectionCountChanged, this, [this](int count) {
        m_detectionCountLabel->setText(QStringLiteral("Detected: %1").arg(count));
        m_detectionCountLabel->setAccessibleName(QStringLiteral("Detected particles: %1").arg(count));
    });
    m_diagram = new Panel("Young's double slit", "d & L LIVE");
    m_diagram->body()->setContentsMargins(0, 0, 0, 0);
    m_diagram->body()->setSpacing(ThemeManager::space(UiSpace::Compact));
    auto* waveHelpBtn = helpButton(this, "How to use — Wave Interference",
        "<h3>Wave Interference (Double-Slit)</h3>"
        "<p><b>λ:</b> wavelength in nm. Red, green, and blue optical presets are provided; the electron preset uses λ<sub>dB</sub> = $h/√(2mₑE)$, with $E = 1 eV = 1.602×10⁻¹⁹ J$ (about 1.226 nm).</p>"
        "<p><b>d:</b> slit separation in mm. Its value moves the two openings in the live apparatus.</p>"
        "<p><b>L:</b> slit-to-screen distance in m. Its value moves the screen; the displayed screen keeps a fixed physical height so fringe spacing changes remain visible.</p>"
        "<p><b>Small-angle fringe position:</b> $y<sub>m</sub> = mλL/d$. <b>Path difference:</b> $Δ = d sin(θ)$.</p>"
        "<p><b>Bright:</b> $Δ = mλ$. <b>Dark:</b> $Δ = (m + ½)λ$.</p>"
        "<p><b>Worked example:</b> λ = 532 nm, d = 0.20 mm, L = 1.0 m, m = 1 gives $y₁ = 2.66 mm$ and $Δ ≈ 0.532 μm = λ$ (bright).</p>"
        "<p><b>Particle modes:</b> coherent light shows a continuous beam; single-photon and electron modes build the screen pattern from individual detections. Set the emission rate to 1–50 particles/s, or clear detections to restart the buildup.</p>"
        "<p><b>a (slit width):</b> finite width creates a diffraction envelope that modulates the fringes.</p>"
        "<p><b>I₂/I₁:</b> intensity ratio between slits. Unequal intensities reduce fringe contrast.</p>"
        "<p><b>Intensity:</b> I = I₁ + I₂ + 2√(I₁I₂)cosδ, with δ = 2π(r₂−r₁)/λ. The graph shows I/Imax, normalized to the on-axis constructive maximum (√I₁ + √I₂)².</p>"
        "<p><b>Exact path position:</b> solve r₂−r₁ = mλ using r₁ = √[L²+(y−d/2)²] and r₂ = √[L²+(y+d/2)²]. The graph always uses these exact path lengths.</p>"
        "<p><b>Approximate position:</b> yₘ ≈ mβ with β ≈ λL/d; this is the far-field, small-angle result.</p>"
        "<p><b>Measurement mode:</b> enter the measured distance from the central maximum to fringe m, its 1σ uncertainty, and choose whether to infer λ, d, or L. The selected exact/small-angle model is used, and uncertainty is propagated from the measured position and the other known inputs.</p>"
        "<p><b>2D bench:</b> the pulsing laser, moving Huygens fronts, dynamic slit gap, moving screen and physical fringe pattern animate together. The apparatus is drawn at a fixed visual scale, while the fringe pattern uses the physical dimensions. In measurement mode, click or drag P on the screen to set yₘ.</p>"
        "<p><b>Travelling microscope:</b> the main scale is 0.5 mm and the least count is 0.01 mm. Record readings at different fringe orders to fit yₘ = c + βm; if σ(yₘ) is zero, recording uses the quantization uncertainty 0.01/√12 mm. Recorded readings and the fringe-width fit are included in export.</p>"
        "<p><b>Chart probe:</b> hover for y and I/Imax; in measurement mode, click a fringe location to copy its distance into yₘ.</p>");
    m_diagram->addHeaderWidget(waveHelpBtn);
    m_diagram->body()->addWidget(m_canvas, 1);
    m_physicsGuide = new QLabel(m_diagram);
    m_physicsGuide->setObjectName("doubleSlitPhysicsGuide");
    m_physicsGuide->setTextFormat(Qt::RichText);
    m_physicsGuide->setWordWrap(true);
    m_physicsGuide->setAccessibleName("Double-slit relationships and worked example");
    m_physicsGuide->setText(
        "<b>Fringe:</b> yₘ = mλL/d &nbsp; · &nbsp; <b>Path:</b> Δ = d sin(θ) &nbsp; · &nbsp; "
        "<b>Bright:</b> Δ = mλ &nbsp; · &nbsp; <b>Dark:</b> Δ = (m + ½)λ<br>"
        "<b>Example:</b> 532 nm, d = 0.20 mm, L = 1.0 m, m = 1 → y₁ = 2.66 mm, Δ ≈ 0.532 μm = λ (bright). "
        "Adjust d and L: the slit gap, screen position, live pattern and profile respond immediately.");
    m_diagram->body()->addWidget(m_physicsGuide);

    // الرسم البياني لتوزيع شدة الإضاءة على الشاشة
    m_chart = new LineChart;
    m_chartPanel = new Panel("Screen intensity profile", "");
    m_chartReadout = new QLabel("Hover for y and I/Imax; click the chart or drag P on the 2D screen to set yₘ.");
    m_chartReadout->setObjectName("doubleSlitChartReadout");
    m_chartReadout->setWordWrap(true);
    m_chartReadout->setContentsMargins(ThemeManager::space(UiSpace::Compact), 0,
                                       ThemeManager::space(UiSpace::Compact),
                                       ThemeManager::space(UiSpace::Compact));
    m_chart->setReadoutEnabled(true);
    m_chartPanel->body()->setContentsMargins(
        0, 0,
        0, 0);
    m_chartPanel->body()->addWidget(m_chart, 1);
    m_chartPanel->body()->addWidget(m_chartReadout);
    cols.center->addWidget(m_diagram, 3);
    cols.center->addWidget(m_chartPanel, 2);

    m_results = new Panel("Results", ctx->nextRunLabel());
    m_reg1 = new RegisterView;
    m_reg2 = new RegisterView;
    m_results->body()->addWidget(m_reg1);
    m_results->body()->addWidget(m_reg2);
    m_notice = new NoticeCard;
    m_results->body()->addWidget(m_notice);
    addResultsPanel(cols.right, m_results);
    setPanels(m_diagram, m_chartPanel, m_results, "d & L LIVE", "");

    // ربط كافة عناصر الإدخال والرسم البياني والميكروسكوب
    connect(m_source, &QComboBox::activated, this, [this] { onPresetChosen(); });
    connect(m_particleMode, qOverload<int>(&QComboBox::currentIndexChanged), this, [this] { onParticleModeChanged(); });
    connect(m_lambda, &UnitField::edited, this, [this] { onWavelengthEdited(); });
    for (auto* field : {m_d, m_L, m_order, m_sigmaLambda, m_sigmaD, m_sigmaL, m_slitWidth, m_intensityRatio})
        connect(field, &UnitField::edited, this, [this] { apply(false); });
    connect(m_view, &ModeTabs::currentChanged, this, [this] { apply(false); });
    connect(m_labMode, qOverload<int>(&QComboBox::currentIndexChanged), this, [this] {
        updateMeasurementControls();
        apply(false);
    });
    connect(m_inferenceTarget, qOverload<int>(&QComboBox::currentIndexChanged), this, [this] {
        updateMeasurementControls();
        apply(false);
    });
    connect(m_measuredPosition, &UnitField::edited, this, [this] { apply(false); });
    connect(m_sigmaMeasuredPosition, &UnitField::edited, this, [this] { apply(false); });
    connect(m_recordMicroscopeReading, &QPushButton::clicked, this, &WavePage::recordMicroscopeReading);
    connect(m_clearMicroscopeReadings, &QPushButton::clicked, this, &WavePage::clearMicroscopeReadings);
    connect(m_chart, &LineChart::readoutChanged, this, [this](double x, double y, bool valid) {
        if (!valid) {
            m_chartReadout->setText(m_labMode->currentIndex() == 1
                ? "Hover for y and I/Imax; click the chart or drag P on the 2D screen to set yₘ."
                : "Hover over the profile to read screen position and normalized intensity.");
            return;
        }
        m_chartReadout->setText(QString("y = %1 mm · I/Imax = %2")
            .arg(QString::number(x, 'f', 3)).arg(QString::number(y, 'f', 4)));
    });
    connect(m_chart, &LineChart::pointClicked, this, [this](double x, double) {
        if (m_labMode->currentIndex() != 1) return;
        m_measuredPosition->setValue(std::fabs(x), 4);
        apply(false);
    });
    connect(m_canvas, &WaveCanvas::measuredPositionSelected, this, [this](double yMm) {
        if (m_labMode->currentIndex() != 1) return;
        m_measuredPosition->setValue(yMm, 4);
        apply(false);
    });
    connect(m_chkExact, &QCheckBox::toggled, this, [this] { apply(false); });
    connect(m_chkEnvelope, &QCheckBox::toggled, this, [this] { apply(false); });
    // استعادة قراءات الميكروسكوب المحفوظة مسبقاً في السجل (إن وجدت)
    if (const Snapshot* saved = ctx->log.snapshot("Wave Interference");
        saved && saved->series.id == "double_slit_microscope") {
        for (const auto& savedRow : saved->series.rows) {
            if (savedRow.size() < 5 || !std::isfinite(savedRow[1]) || !std::isfinite(savedRow[3]) || !std::isfinite(savedRow[4])) continue;
            const int order = static_cast<int>(std::lround(savedRow[1]));
            if (order <= 0 || std::fabs(savedRow[1] - order) > 1e-9 || savedRow[3] <= 0.0 || savedRow[4] < 0.0) continue;
            m_microscopeReadings.push_back({order, savedRow[3], savedRow[4]});
        }
    }
    m_preservingSavedMicroscopeReadings = true;
    reset();
    m_preservingSavedMicroscopeReadings = false;
}

// تحديث الطول الموجي عند اختيار مصدر ضوء جاهز (ما لم يكن الوضع هو الإلكترونات)
void WavePage::onPresetChosen() {
    if (m_activeParticleMode == WaveParticleMode::Electron) return;
    const double wavelength = m_source->currentData().toDouble();
    if (wavelength > 0.0) {
        m_lambda->setValue(wavelength, 1);
        m_lastLightWavelengthNm = wavelength;
    }
    apply(false);
}

// عند تعديل الطول الموجي يدوياً، تتحول القائمة إلى "Custom" إذا لم تطابق مصدراً محفوظاً
void WavePage::onWavelengthEdited() {
    if (m_activeParticleMode == WaveParticleMode::Electron) return;
    bool ok = false;
    const double wavelength = m_lambda->value(&ok);
    if (ok) {
        m_lastLightWavelengthNm = wavelength;
        if (std::fabs(m_source->currentData().toDouble() - wavelength) > 1e-9)
            m_source->setCurrentIndex(m_source->count() - 1);
    }
    apply(false);
}

// الاستجابة لتغيير وضع الجسيمات (ضوء مترابط / فوتون مفرد / إلكترون)
void WavePage::onParticleModeChanged() {
    const auto mode = static_cast<WaveParticleMode>(m_particleMode->currentData().toInt());
    if (mode == m_activeParticleMode) return;
    setParticleMode(mode, false);
    apply(false);
}

// ضبط حالة الواجهة والطول الموجي (مع تثبيت طول موجة دي برولي في وضع الإلكترونات)
void WavePage::setParticleMode(WaveParticleMode mode, bool updateCombo) {
    constexpr double electronEnergyEv = 1.0;
    const double electronWavelengthNm = 1.226426 / std::sqrt(electronEnergyEv);
    const WaveParticleMode previous = m_activeParticleMode;
    if (mode != previous) {
        if (mode == WaveParticleMode::Electron) {
            bool lambdaOk = false, sigmaOk = false;
            const double lightWavelength = m_lambda->value(&lambdaOk);
            const double lightSigma = m_sigmaLambda->value(&sigmaOk);
            if (lambdaOk && lightWavelength > 0.0) m_lastLightWavelengthNm = lightWavelength;
            if (sigmaOk && lightSigma >= 0.0) m_lastLightSigmaLambdaNm = lightSigma;
            m_source->setCurrentIndex(m_source->count() - 1);
            m_lambda->setValue(electronWavelengthNm, 4);
            m_sigmaLambda->setValue(0.0, 4);
        } else if (previous == WaveParticleMode::Electron) {
            m_lambda->setValue(m_lastLightWavelengthNm, m_lastLightWavelengthNm < 10.0 ? 4 : 1);
            m_sigmaLambda->setValue(m_lastLightSigmaLambdaNm, 4);
            int sourceIndex = m_source->count() - 1;
            for (int i = 0; i < m_source->count(); ++i) {
                const double sourceLambda = m_source->itemData(i).toDouble();
                if (sourceLambda > 0.0 && std::fabs(sourceLambda - m_lastLightWavelengthNm) < 1e-6) {
                    sourceIndex = i;
                    break;
                }
            }
            m_source->setCurrentIndex(sourceIndex);
        }
        m_activeParticleMode = mode;
    }

    const bool electron = mode == WaveParticleMode::Electron;
    if (m_particleRunControls) m_particleRunControls->setVisible(true);
    if (m_particleRateCaption) m_particleRateCaption->setText(electron ? "Electron rate" : "Photon rate");
    m_source->setEnabled(!electron);
    m_lambda->setEnabled(!electron);
    m_sigmaLambda->setEnabled(!electron);
    if (electron) {
        m_lambda->setToolTip("Electron mode · E = 1 eV = 1.602×10⁻¹⁹ J. λdB = h/√(2mₑE) ≈ 1.226 nm; the wavelength is locked to this preset.");
        m_particleMode->setToolTip("1 eV electron preset · de Broglie wavelength λdB ≈ 1.226 nm. The screen records electron impacts.");
    } else {
        m_lambda->setToolTip("Wavelength of the optical source in nm. Presets: red 650 nm, green 532 nm, blue 450 nm.");
        m_particleMode->setToolTip(mode == WaveParticleMode::SinglePhoton
            ? "Send individual photons at the selected rate; each detection adds a point to the screen pattern."
            : "Model a continuous coherent optical field using the selected wavelength.");
    }

    if (updateCombo) {
        const QSignalBlocker blocker(m_particleMode);
        for (int i = 0; i < m_particleMode->count(); ++i) {
            if (m_particleMode->itemData(i).toInt() == static_cast<int>(mode)) {
                m_particleMode->setCurrentIndex(i);
                break;
            }
        }
    }
    if (m_measurementFields) updateMeasurementControls();
}

// تفعيل وتعطيل حقول الإدخال بناءً على ما إذا كان المستخدم في وضع التوقع أو القياس العكسي
void WavePage::updateMeasurementControls() {
    const bool measuring = m_labMode->currentIndex() == 1;
    const bool electronMode = m_activeParticleMode == WaveParticleMode::Electron;
    if (auto* targetModel = qobject_cast<QStandardItemModel*>(m_inferenceTarget->model())) {
        if (QStandardItem* wavelengthTarget = targetModel->item(0))
            wavelengthTarget->setEnabled(!electronMode);
    }
    m_inferenceTarget->setToolTip(electronMode
        ? "Infer slit separation or screen distance; electron wavelength is fixed by the 1 eV energy."
        : "Choose whether the measured fringe is used to infer wavelength, slit separation, or screen distance.");
    if (electronMode &&
        m_inferenceTarget->currentData().toInt() == static_cast<int>(SlitInferenceTarget::Wavelength)) {
        const QSignalBlocker blocker(m_inferenceTarget);
        m_inferenceTarget->setCurrentIndex(static_cast<int>(SlitInferenceTarget::Separation));
    }
    const auto target = static_cast<SlitInferenceTarget>(m_inferenceTarget->currentData().toInt());
    m_measurementFields->setVisible(measuring);
    if (m_recordMicroscopeReading) m_recordMicroscopeReading->setEnabled(measuring);
    const bool inferWavelength = target == SlitInferenceTarget::Wavelength;
    const bool inferSeparation = target == SlitInferenceTarget::Separation;
    const bool inferScreen = target == SlitInferenceTarget::ScreenDistance;
    const auto ensureReadable = [](UnitField* field, double fallback, int decimals) {
        bool ok = false;
        (void)field->value(&ok);
        if (!ok) field->setValue(fallback, decimals);
    };
    if (!measuring) {
        ensureReadable(m_measuredPosition, 6.384, 4);
        ensureReadable(m_sigmaMeasuredPosition, 0.0, 4);
    } else if (inferWavelength && m_activeParticleMode != WaveParticleMode::Electron) {
        ensureReadable(m_lambda, 532.0, 1);
        ensureReadable(m_sigmaLambda, 0.0, 4);
    } else if (inferSeparation) {
        ensureReadable(m_d, 0.25, 3);
        ensureReadable(m_sigmaD, 0.0, 4);
    } else if (inferScreen) {
        ensureReadable(m_L, 1.5, 3);
        ensureReadable(m_sigmaL, 0.0, 4);
    }
    m_source->setEnabled(!electronMode && (!measuring || !inferWavelength));
    m_lambda->setEnabled(!electronMode && (!measuring || !inferWavelength));
    m_sigmaLambda->setEnabled(!electronMode && (!measuring || !inferWavelength));
    if (m_lambda->slider()) m_lambda->slider()->setVisible(!electronMode);
    if (m_sigmaLambda->slider()) m_sigmaLambda->slider()->setVisible(!electronMode);
    m_d->setEnabled(!measuring || !inferSeparation);
    m_sigmaD->setEnabled(!measuring || !inferSeparation);
    m_L->setEnabled(!measuring || !inferScreen);
    m_sigmaL->setEnabled(!measuring || !inferScreen);
    if (m_chartPanel)
        m_chartPanel->setTitle(measuring ? "Screen intensity profile · measurement" : "Screen intensity profile");
    if (m_chartReadout)
        m_chartReadout->setText(measuring
            ? "Hover for y and I/Imax; click the chart or drag P on the 2D screen to set yₘ."
            : "Hover over the profile to read screen position and normalized intensity.");
}

// تحديث قراءة الميكروسكوب المتحرك (المقياس الرئيسي والورنية) وجدول القراءات ومعادلة التوفيق الخطي
void WavePage::updateMicroscopeDisplay() {
    if (!m_microscopeReadout || !m_microscopeTable || !m_microscopeFit) return;
    constexpr double zeroReferenceMm = 25.0;
    constexpr double leastCountMm = 0.01;
    constexpr double mainScaleDivisionMm = 0.5;
    bool positionOk = false;
    const double yMm = m_measuredPosition ? m_measuredPosition->value(&positionOk) : 0.0;
    const double rawReading = zeroReferenceMm + (positionOk ? std::max(0.0, yMm) : 0.0);
    const double stageReading = std::round(rawReading / leastCountMm) * leastCountMm;
    double mainScale = std::floor(stageReading / mainScaleDivisionMm + 1e-10) * mainScaleDivisionMm;
    int vernierDivision = static_cast<int>(std::lround((stageReading - mainScale) / leastCountMm));
    if (vernierDivision >= static_cast<int>(std::lround(mainScaleDivisionMm / leastCountMm))) {
        mainScale += mainScaleDivisionMm;
        vernierDivision = 0;
    }
    m_microscopeReadout->setText(QString("MSR %1 mm + VSD %2 × %3 mm = %4 mm")
        .arg(QString::number(mainScale, 'f', 1))
        .arg(vernierDivision)
        .arg(QString::number(leastCountMm, 'f', 2))
        .arg(QString::number(stageReading, 'f', 2)));

    m_microscopeTable->setRowCount(static_cast<int>(m_microscopeReadings.size()));
    for (std::size_t i = 0; i < m_microscopeReadings.size(); ++i) {
        const SlitFringeReading& reading = m_microscopeReadings[i];
        const double readingValue = zeroReferenceMm + reading.positionMm;
        auto* indexItem = new QTableWidgetItem(QString::number(static_cast<qulonglong>(i + 1)));
        auto* orderItem = new QTableWidgetItem(QString::number(reading.order));
        auto* stageItem = new QTableWidgetItem(QString::number(readingValue, 'f', 2));
        QString gapText = QString::fromUtf8("—");
        if (i > 0)
            gapText = QString::number(reading.positionMm - m_microscopeReadings[i - 1].positionMm, 'f', 2);
        auto* gapItem = new QTableWidgetItem(gapText);
        for (QTableWidgetItem* item : {indexItem, orderItem, stageItem, gapItem})
            item->setTextAlignment(Qt::AlignCenter);
        m_microscopeTable->setItem(static_cast<int>(i), 0, indexItem);
        m_microscopeTable->setItem(static_cast<int>(i), 1, orderItem);
        m_microscopeTable->setItem(static_cast<int>(i), 2, stageItem);
        m_microscopeTable->setItem(static_cast<int>(i), 3, gapItem);
    }
    m_microscopeTable->scrollToBottom();
    m_clearMicroscopeReadings->setEnabled(!m_microscopeReadings.empty());

    const SlitFringeFit fit = ER::fitDoubleSlitFringeReadings(m_microscopeReadings);
    if (fit.valid) {
        QString text = QString("Fit β = %1 ± %2 mm · R² = %3")
            .arg(QString::number(fit.fringeSpacingMm, 'f', 4))
            .arg(QString::number(fit.standardUncertaintyMm, 'f', 4))
            .arg(QString::number(fit.rSquared, 'f', 4));
        if (m_modelFringeSpacingMm > 0.0)
            text += QString(" · small-angle β = %1 mm").arg(QString::number(m_modelFringeSpacingMm, 'f', 4));
        m_microscopeFit->setText(text);
    } else if (m_microscopeReadings.size() < 2) {
        m_microscopeFit->setText(QString("%1 reading(s) · record two distinct orders to fit β.")
            .arg(static_cast<qulonglong>(m_microscopeReadings.size())));
    } else {
        m_microscopeFit->setText("Fit unavailable · verify distinct orders and positive readings.");
    }
}

// تسجيل قراءة جديدة من الميكروسكوب بعد تقريبها لأقرب 0.01 mm وحساب عدم اليقين (0.01 / sqrt(12))
void WavePage::recordMicroscopeReading() {
    if (m_labMode->currentIndex() != 1) return;
    bool positionOk = false, orderOk = false;
    const double positionMm = m_measuredPosition->value(&positionOk);
    const int order = static_cast<int>(std::lround(m_order->value(&orderOk)));
    if (!positionOk || positionMm <= 0.0 || !orderOk || order <= 0) return;
    constexpr double zeroReferenceMm = 25.0;
    constexpr double leastCountMm = 0.01;
    const double quantizedPositionMm = std::round((zeroReferenceMm + positionMm) / leastCountMm) * leastCountMm - zeroReferenceMm;
    if (!(quantizedPositionMm > 0.0)) return;
    bool sigmaOk = false;
    double sigmaMm = m_sigmaMeasuredPosition->value(&sigmaOk);
    if (!sigmaOk || sigmaMm <= 0.0) sigmaMm = leastCountMm / std::sqrt(12.0);
    m_measuredPosition->setValue(quantizedPositionMm, 4);
    m_sigmaMeasuredPosition->setValue(sigmaMm, 6);
    m_microscopeReadings.push_back({order, quantizedPositionMm, sigmaMm});
    updateMicroscopeDisplay();
    apply(false);
}

// مسح جميع قراءات الميكروسكوب المسجلة
void WavePage::clearMicroscopeReadings() {
    m_microscopeReadings.clear();
    updateMicroscopeDisplay();
    apply(false);
}

// إعادة ضبط تجربة الشق المزدوج إلى الإعدادات الافتراضية (ليزر أخضر 532 nm)
void WavePage::reset() {
    stopExperimentMotion();
    if (m_stop) m_stop->setEnabled(false);
    if (!m_preservingSavedMicroscopeReadings) m_microscopeReadings.clear();
    m_modelFringeSpacingMm = 0.0;
    m_labMode->setCurrentIndex(0);
    m_inferenceTarget->setCurrentIndex(0);
    setParticleMode(WaveParticleMode::CoherentLight);
    m_particleRate->setValue(10);
    m_lastLightWavelengthNm = 532.0;
    m_lastLightSigmaLambdaNm = 0.0;
    int defaultSource = m_source->count() - 1;
    for (int i = 0; i < m_source->count(); ++i) {
        if (std::fabs(m_source->itemData(i).toDouble() - 532.0) < 1e-6) {
            defaultSource = i;
            break;
        }
    }
    m_source->setCurrentIndex(defaultSource);
    m_lambda->setValue(532.0, 1);
    selectLightSourceForWavelength(m_source, 532.0, false);
    m_d->setValue(0.25, 3);
    m_L->setValue(1.5, 3);
    m_order->setValue(2, 0);
    m_sigmaLambda->setValue(0.0, 4); m_sigmaD->setValue(0.0, 4); m_sigmaL->setValue(0.0, 4);
    m_measuredPosition->setValue(6.384, 4); m_sigmaMeasuredPosition->setValue(0.0, 4);
    m_slitWidth->setValue(0.0, 4);
    m_intensityRatio->setValue(1.0, 3);
    m_chkExact->setChecked(false);
    m_chkEnvelope->setChecked(false);
    m_view->setCurrent(0);
    updateMeasurementControls();
    updateMicroscopeDisplay();
    m_haveLast = false;
    apply(false);
}

void WavePage::startExperimentMotion() {
    if (m_canvas) m_canvas->startSimulation();
}

void WavePage::stopExperimentMotion() {
    if (m_canvas) m_canvas->stopSimulation();
    if (m_stop) m_stop->setEnabled(false);
}

// الدالة الرئيسية لحساب نمط التداخل والحيود ورسم منحنى الشدة الضوئية وتحديث السجل
void WavePage::apply(bool record) {
    if (!readFields()) return;
    updateMicroscopeDisplay();
    SlitInput in;
    in.wavelengthNm = m_lambda->value(); in.separationMm = m_d->value(); in.screenM = m_L->value();
    in.sigmaWavelengthNm = m_sigmaLambda->value(); in.sigmaSeparationMm = m_sigmaD->value(); in.sigmaScreenM = m_sigmaL->value();
    in.order = static_cast<int>(std::lround(m_order->value()));
    in.slitWidthMm = m_slitWidth->value();
    in.intensityRatio = m_intensityRatio->value();
    in.useExactFormula = m_chkExact->isChecked();
    in.showEnvelope = m_chkEnvelope->isChecked();
    in.measurementMode = m_labMode->currentIndex() == 1;
    in.inferenceTarget = static_cast<SlitInferenceTarget>(m_inferenceTarget->currentData().toInt());
    in.measuredPositionMm = m_measuredPosition->value();
    in.sigmaMeasuredPositionMm = m_sigmaMeasuredPosition->value();

    // في وضع القياس، يتم استنتاج القيمة المجهولة (λ أو d أو L) من موضع الهدبة المقاسة
    const SlitMeasurementResult measurement = in.measurementMode
        ? ER::inferDoubleSlitParameter(in) : SlitMeasurementResult{};
    SlitInput modelInput = in;
    modelInput.measurementMode = false;
    if (in.measurementMode && measurement.valid) {
        if (in.inferenceTarget == SlitInferenceTarget::Wavelength) {
            modelInput.wavelengthNm = measurement.value;
            modelInput.sigmaWavelengthNm = 0.0;
        } else if (in.inferenceTarget == SlitInferenceTarget::Separation) {
            modelInput.separationMm = measurement.value;
            modelInput.sigmaSeparationMm = 0.0;
        } else {
            modelInput.screenM = measurement.value;
            modelInput.sigmaScreenM = 0.0;
        }
    }

    const Report r = ER::doubleSlit(in, reportContext());
    showRegisters(m_reg1, m_reg2, r);
    m_notice->setNotice(r.notices[0]);
    applyIssues(r);
    if (r.paused) return;                                    // the diagram and chart keep showing the last valid run

    m_last = r;
    m_haveLast = true;
    captureValid();
    m_canvas->setParticleMode(m_activeParticleMode);
    const bool whiteLight = m_source && m_source->currentData().toDouble() == 0.0;
    m_canvas->setInput(modelInput, m_view->current() == 1, in.measurementMode,
                       in.measuredPositionMm, in.sigmaMeasuredPositionMm, whiteLight);

    // حساب نطاق الرسم البياني وعينات منحنى الشدة الضوئية I / Imax
    ChartSeries curve;
    const double lam = modelInput.wavelengthNm * 1e-9, d = modelInput.separationMm * 1e-3;
    const double slitWidthM = modelInput.slitWidthMm * 1e-3;
    const double fringeSpacingMm = lam * modelInput.screenM / d * 1e3;
    m_modelFringeSpacingMm = fringeSpacingMm;
    updateMicroscopeDisplay();
    const double selectedOrderYmm = (modelInput.useExactFormula
        ? PC::fringePositionExact(modelInput.order, lam, modelInput.screenM, d)
        : PC::fringePosition(modelInput.order, lam, modelInput.screenM, d)) * 1e3;
    double envelopeHalfWidthMm = 0.0;
    if (modelInput.showEnvelope && slitWidthM > 0.0) {
        const double sinFirstMinimum = lam / slitWidthM;
        envelopeHalfWidthMm = sinFirstMinimum < 1.0
            ? modelInput.screenM * std::tan(std::asin(sinFirstMinimum)) * 1e3 : 100.0;
    }
    const double measuredExtentMm = in.measurementMode
        ? std::fabs(in.measuredPositionMm) + in.sigmaMeasuredPositionMm : 0.0;
    const double plotRangeMm = std::clamp(std::max({10.0, 4.0 * fringeSpacingMm, 1.15 * envelopeHalfWidthMm,
                                                     std::fabs(selectedOrderYmm) + fringeSpacingMm, measuredExtentMm + fringeSpacingMm}), 10.0, 100.0);
    const double desiredSamples = std::ceil(2.0 * plotRangeMm / std::max(fringeSpacingMm, 1e-9) * 32.0);
    const int sampleCount = desiredSamples >= 16001.0 ? 16001 : std::max(801, static_cast<int>(desiredSamples));
    for (int k = 0; k <= sampleCount; ++k) {
        const double y = -plotRangeMm + 2.0 * plotRangeMm * k / sampleCount;
        const double env = modelInput.showEnvelope && slitWidthM > 0.0 ? PC::singleSlitEnvelope(y * 1e-3, lam, modelInput.screenM, slitWidthM) : 1.0;
        curve.points << QPointF(y, PC::relativeIntensityUnequal(y * 1e-3, lam, modelInput.screenM, d, modelInput.intensityRatio) * env);
    }
    curve.line = true;
    ChartSeries errorSamples;
    errorSamples.markers = true;
    for (const auto& row : ER::doubleSlitSweep(modelInput).rows) if (std::isfinite(row[1])) {
        errorSamples.points << QPointF(row[0], row[1]);
        errorSamples.xUncertainties << 0.0; errorSamples.yUncertainties << row[2];
    }
    QList<ChartSeries> seriesList{curve};
    if (!in.measurementMode) seriesList << errorSamples;
    // رسم منحنى غلاف الحيود المفرد (Single-slit diffraction envelope) عند تفعيله
    if (modelInput.showEnvelope && slitWidthM > 0.0) {
        ChartSeries envelope;
        envelope.line = true;
        for (int k = 0; k <= sampleCount; ++k) {
            const double y = -plotRangeMm + 2.0 * plotRangeMm * k / sampleCount;
            envelope.points << QPointF(y, PC::singleSlitEnvelope(y * 1e-3, lam, modelInput.screenM, slitWidthM));
        }
        seriesList << envelope;
    }
    m_chart->setAxes(-plotRangeMm, plotRangeMm, 4, plotRangeMm < 20.0 ? 1 : 0, "y (mm)", 0, 1.0, 2, 1, "I / Imax");
    if (in.measurementMode) {
        const double measuredY = in.measuredPositionMm * 1e-3;
        double measuredIntensity = PC::relativeIntensityUnequal(measuredY, lam, modelInput.screenM, d, modelInput.intensityRatio);
        if (modelInput.showEnvelope && slitWidthM > 0.0)
            measuredIntensity *= PC::singleSlitEnvelope(measuredY, lam, modelInput.screenM, slitWidthM);
        ChartSeries observedSeries;
        observedSeries.markers = true;
        observedSeries.color = ThemeManager::instance().theme().sage;
        observedSeries.points << QPointF(in.measuredPositionMm, measuredIntensity);
        observedSeries.xUncertainties << in.sigmaMeasuredPositionMm;
        seriesList << observedSeries;
        ChartPoint observed;
        observed.x = in.measuredPositionMm;
        observed.y = measuredIntensity;
        observed.label = QString("Measured m=%1").arg(in.order);
        observed.color = ThemeManager::instance().theme().sage;
        observed.crosshair = true;
        m_chart->setAnnotations({}, {}, {}, {observed});
    } else {
        m_chart->clearAnnotations();
    }
    m_chart->setSeries(seriesList);
    QString legendFormula = QString("Exact paths: δ = 2π(r₂−r₁)/λ · normalized to on-axis Imax");
    QString legendEnvelope = modelInput.showEnvelope && slitWidthM > 0.0 ? QString(" · envelope a = %1 mm").arg(QString::number(modelInput.slitWidthMm, 'f', 3)) : QString();
    QString legendRatio = modelInput.intensityRatio != 1.0 ? QString(" · I₂/I₁ = %1").arg(QString::number(modelInput.intensityRatio, 'f', 2)) : QString();
    if (in.measurementMode) legendFormula += QString(" · yₘ = %1 mm").arg(QString::number(in.measuredPositionMm, 'f', 4));
    const QStringList legendItems = in.measurementMode
        ? QStringList{"Measured fringe · x error = 1σ"}
        : QStringList{"Samples · error bars = 1σ"};
    m_chart->setLegend(legendItems,
                       legendFormula + legendEnvelope + legendRatio + QString(" · d = %1 mm").arg(QString::number(modelInput.separationMm, 'f', 3)));
    m_chartReadout->setText(in.measurementMode
        ? "Hover for y and I/Imax; click the chart or drag P on the 2D screen to set yₘ."
        : "Hover over the profile to read screen position and normalized intensity.");

    DataSeries exportSeries = in.measurementMode
        ? ER::doubleSlitMeasurementSeries(in, measurement) : ER::doubleSlitSweep(modelInput);
    if (!m_microscopeReadings.empty()) {
        const SlitFringeFit fit = ER::fitDoubleSlitFringeReadings(m_microscopeReadings);
        exportSeries = ER::doubleSlitMicroscopeSeries(modelInput, measurement, m_microscopeReadings, fit);
    }
    m_ctx->publish({"Wave Interference", r.parameters, r.registers, r.headline, exportSeries, {}});
    if (record) {
        QString description = QString("Double-slit · λ %1 nm · d %2 mm · L %3 m · m %4")
            .arg(modelInput.wavelengthNm).arg(modelInput.separationMm).arg(modelInput.screenM).arg(in.order);
        if (modelInput.showEnvelope && modelInput.slitWidthMm > 0.0)
            description += QString(" · envelope a %1 mm").arg(modelInput.slitWidthMm);
        if (modelInput.intensityRatio != 1.0)
            description += QString(" · I₂/I₁ %1").arg(modelInput.intensityRatio);
        description += modelInput.useExactFormula ? " · exact position" : " · small-angle position";
        if (in.measurementMode)
            description += QString(" · measured yₘ %1 mm · inferred %2")
                .arg(in.measuredPositionMm, 0, 'f', 4).arg(q(measurement.parameter));
        if (!m_microscopeReadings.empty()) {
            const SlitFringeFit fit = ER::fitDoubleSlitFringeReadings(m_microscopeReadings);
            description += QString(" · microscope readings %1").arg(static_cast<qulonglong>(m_microscopeReadings.size()));
            if (fit.valid) description += QString(" · βfit %1 mm").arg(fit.fringeSpacingMm, 0, 'f', 4);
        }
        m_ctx->recordRun("Wave Interference", description, q(r.headline), true);
        refreshMetas(false);
    }
}

} // namespace phy104
