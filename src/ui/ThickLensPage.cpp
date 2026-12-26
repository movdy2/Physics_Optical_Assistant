#include "ThickLensPage.h"

#include "AppContext.h"
#include "Components.h"
#include "FieldIds.h"
#include "LanguageManager.h"
#include "OpticsCanvases.h"
#include "Plots.h"
#include "ThemeManager.h"
#include "ThickLens.h"

#include <QComboBox>
#include <QFrame>
#include <QLabel>
#include <QHBoxLayout>
#include <QPushButton>
#include <QSizePolicy>
#include <QSignalBlocker>
#include <QStringList>
#include <QVBoxLayout>
#include <QToolButton>
#include <algorithm>
#include <cmath>
#include <utility>

namespace phy104 {
namespace ER = ExperimentReports;
namespace TL = ThickLens;
namespace {
QString q(const std::string& s) { return QString::fromStdString(s); }

}

ThickLensPage::ThickLensPage(AppContext* ctx, QWidget* parent)
    : ExperimentPage("Thick Lens & Aberration", "A real glass element: two radii, finite thickness and aperture",
                     "Thick Lens & Aberration", ctx, parent) {
    auto cols = addThreeColumns(330, 290, true);
    auto* controls = new Panel("Experiment controls");
    const ExperimentControlLayouts controlLayouts = createExperimentControls(controls, "thickLensControlsScroll");
    controlLayouts.panel->setSpacing(ThemeManager::space(UiSpace::Tight));
    controlLayouts.fields->setSpacing(ThemeManager::space(UiSpace::Compact));
    cols.center->setSpacing(ThemeManager::space(UiSpace::Tight));
    cols.left->addWidget(controls, 1);

    m_tabs = new ModeTabs({"Thick lens", "Spectrum"});
    m_tabs->setProperty("persistentStateKey", QStringLiteral("Mode"));
    m_type = new QComboBox;
    m_type->setAccessibleName("Element type");
    m_type->setProperty("persistentStateKey", QStringLiteral("Element type"));
    m_type->setProperty("accessibleNameSourceKey", QStringLiteral("Element type"));
    m_typeLabel = new QLabel("Element type");
    auto* typeBox = labeled(m_typeLabel, m_type);
    m_typeLabel->setObjectName("thickLensTypeLabel"); // labeled() assigns its shared fieldLabel name

    m_n = new UnitField;            m_n->setSpinner(true, 0.01);
    m_nMedium = new UnitField;      m_nMedium->setSpinner(true, 0.01);
    m_r1 = new UnitField("cm");     m_r1->setShowPlus(true);  m_r1->setSpinner(true, 1.0);
    m_r2 = new UnitField("cm");     m_r2->setShowPlus(true);  m_r2->setSpinner(true, 1.0);
    m_thickness = new UnitField("cm");
    m_diameter = new UnitField("cm");
    m_object = new UnitField("cm");
    m_n->setObjectName("n"); m_nMedium->setObjectName("nMedium");
    m_r1->setObjectName("r1"); m_r2->setObjectName("r2");
    m_thickness->setObjectName("t"); m_diameter->setObjectName("D"); m_object->setObjectName("do");
    bind("n", m_n); bind("nMedium", m_nMedium); bind("r1", m_r1); bind("r2", m_r2);
    // "t" in the shared slider table is the thin-film thickness in nm; this page's t is in cm,
    // so it claims its slider first (setSlider runs once - bind()'s call afterwards is a no-op).
    m_thickness->setSlider(0.0, 10.0, 0.05, 2);
    bind("t", m_thickness); bind("D", m_diameter); bind("do", m_object);

    m_type->setToolTip("Selects a standard surface shape; convergence is calculated from n, n₀, thickness and both radii, so it can differ from the usual air-glass case. The selector changes signs and preserves curved radii. Plano shapes use a large-radius flat-surface sentinel.");
    m_r1->setToolTip("Signed radius R₁ (cm) from the first vertex V₁. Positive means the centre of curvature is to the right, in the direction light travels; negative means left. Enter a finite radius with |R| ≥ 1e−9 cm. |R| > 100,000 cm is drawn/classified as plano-like, but its finite 1/R term is still used in the lensmaker formula. The type selector uses 1,000,000 cm as its plane sentinel.");
    m_r2->setToolTip("Signed radius R₂ (cm) from the second vertex V₂. Positive means the centre of curvature is to the right, in the direction light travels; negative means left. Enter a finite radius with |R| ≥ 1e−9 cm. |R| > 100,000 cm is drawn/classified as plano-like, but its finite 1/R term is still used in the lensmaker formula. The type selector uses 1,000,000 cm as its plane sentinel.");
    m_n->setToolTip("Lens index n. Higher n = stronger power for the same radii.");
    m_nMedium->setToolTip("Surrounding index n₀ (air ≈ 1.0). Power scales with (n − n₀).");
    m_thickness->setToolTip("Centre thickness t in cm (slider: 0–10 cm). Finite thickness shifts principal planes.");
    m_diameter->setToolTip("Clear aperture D in cm (slider: 0.1–200 cm; typed values must be > 0). Limits the accepted beam / marginal rays.");
    m_object->setToolTip("Object distance dₒ in cm, measured from the first vertex V₁ (slider: 0.1–200 cm; typed values must be > 0).");

    QVBoxLayout* f = controlLayouts.fields;
    f->addWidget(m_tabs);
    f->addWidget(typeBox);
    f->addWidget(labeled("First radius · R₁ (signed cm)", m_r1));
    f->addWidget(labeled("Second radius · R₂ (signed cm)", m_r2));
    f->addWidget(labeled("Lens index · n", m_n));
    f->addWidget(labeled("Surrounding index · n₀", m_nMedium));
    f->addWidget(labeled("Centre thickness · t", m_thickness));
    f->addWidget(labeled("Clear aperture · D", m_diameter));
    f->addWidget(labeled("Object distance · dₒ (from V₁)", m_object));
    // 1σ measurement uncertainties on the five inputs the reported focal length depends on, 0 meaning
    // exact - the row the other experiments carry. D and dₒ are excluded: neither enters f.
    m_sigmaN = new UnitField;        m_sigmaN->setSpinner(true, 0.01);
    m_sigmaNMedium = new UnitField;  m_sigmaNMedium->setSpinner(true, 0.01);
    m_sigmaR1 = new UnitField("cm"); m_sigmaR1->setSpinner(true, 0.1);
    m_sigmaR2 = new UnitField("cm"); m_sigmaR2->setSpinner(true, 0.1);
    m_sigmaThickness = new UnitField("cm"); m_sigmaThickness->setSpinner(true, 0.1);
    m_sigmaN->setObjectName(FieldIds::sigmaThickLensIndex);
    m_sigmaNMedium->setObjectName(FieldIds::sigmaThickLensMedium);
    m_sigmaR1->setObjectName(FieldIds::sigmaThickLensR1);
    m_sigmaR2->setObjectName(FieldIds::sigmaThickLensR2);
    m_sigmaThickness->setObjectName(FieldIds::sigmaThickLensThickness);
    bind(QString::fromLatin1(FieldIds::sigmaThickLensIndex), m_sigmaN);
    bind(QString::fromLatin1(FieldIds::sigmaThickLensMedium), m_sigmaNMedium);
    bind(QString::fromLatin1(FieldIds::sigmaThickLensR1), m_sigmaR1);
    bind(QString::fromLatin1(FieldIds::sigmaThickLensR2), m_sigmaR2);
    bind(QString::fromLatin1(FieldIds::sigmaThickLensThickness), m_sigmaThickness);
    m_sigmaN->setToolTip("Standard uncertainty (1σ) on the lens index n. It propagates into f. Enter 0 to treat it as exact.");
    m_sigmaNMedium->setToolTip("Standard uncertainty (1σ) on the surrounding index n₀. It propagates into f through n_rel = n/n₀. Enter 0 to treat it as exact.");
    m_sigmaR1->setToolTip("Standard uncertainty (1σ) on R₁ (cm). It propagates into f; a radius known only loosely dominates σ(f). Enter 0 to treat it as exact.");
    m_sigmaR2->setToolTip("Standard uncertainty (1σ) on R₂ (cm). It propagates into f. Enter 0 to treat it as exact.");
    m_sigmaThickness->setToolTip("Standard uncertainty (1σ) on the centre thickness t (cm). It propagates into f. Enter 0 to treat it as exact.");
    f->addWidget(uncertaintyInputs({{"σ(n)", m_sigmaN}, {"σ(n₀)", m_sigmaNMedium}, {"σ(R₁)", m_sigmaR1},
                                    {"σ(R₂)", m_sigmaR2}, {"σ(t)", m_sigmaThickness}}));
    buildButtons(f, "Radius sign: positive means the centre of curvature is to the right (light travels left to right); negative means left. Enter finite |R| ≥ 1e−9 cm; |R| > 100,000 cm is plano-like. dₒ is from V₁; dᵢ is from H₂.", controlLayouts.actions);

    // ---- Preset scenarios (complete working setups) ----
    auto* presetRow = new QHBoxLayout;
    presetRow->setSpacing(ThemeManager::space(UiSpace::Tight));
    auto makePreset = [&](const QString& label, int typeIdx, double n, double n0, double r1, double r2, double t, double D, double do_) {
        auto* b = presetButton(label, label, ThemeManager::scaled(30), QSizePolicy::Fixed);
        connect(b, &QPushButton::clicked, this, [this, typeIdx, n, n0, r1, r2, t, D, do_] {
            const auto curvedMagnitude = [](double radius) {
                const double magnitude = std::fabs(radius);
                return std::isfinite(magnitude) && magnitude >= TL::kMinimumRadiusCm &&
                       magnitude <= TL::kFlatRadiusThresholdCm ? magnitude : 10.0;
            };
            m_lastCurvedR1 = curvedMagnitude(r1);
            m_lastCurvedR2 = curvedMagnitude(r2);
            m_r1FlatByType = false;
            m_r2FlatByType = false;
            m_type->setCurrentIndex(typeIdx);
            m_n->setValue(n, 4);
            m_nMedium->setValue(n0, 4);
            m_r1->setValue(r1, 2);
            m_r2->setValue(r2, 2);
            m_thickness->setValue(t, 2);
            m_diameter->setValue(D, 2);
            m_object->setValue(do_, 2);
            onTypeChosen();          // apply the type's sign convention (flat surface = large-radius sentinel)
            apply(false);
        });
        presetRow->addWidget(b);
        return b;
    };
    (void)makePreset("Biconvex · f≈10 cm", 0, 1.5, 1.0, +10.0, -10.0, 2.0, 5.0, 30.0);
    (void)makePreset("Biconcave · diverging", 1, 1.5, 1.0, -10.0, +10.0, 2.0, 5.0, 30.0);
    (void)makePreset("Plano-convex", 2, 1.5, 1.0, +10.0, 0.0, 2.0, 5.0, 30.0);
    (void)makePreset("Magnifier · f≈5 cm", 0, 1.5, 1.0, +5.0, -5.0, 2.0, 5.0, 6.0);
    // R₁ = +6 cm, R₂ = +10 cm: a converging meniscus with f ≈ +25.7 cm.
    (void)makePreset("Meniscus · converging", 4, 1.5, 1.0, +6.0, +10.0, 2.0, 5.0, 30.0);
    presetRow->addStretch(1);
    foldout(f, "Presets", presetRow, QStringLiteral("experimentFoldout"));

    m_canvas = new ThickLensCanvas;
    connect(m_canvas, &ThickLensCanvas::objectDistanceChanged, this, [this](double distanceCm) {
        m_object->setValue(std::clamp(distanceCm, 0.1, 200.0), 2);
        apply(false);
    });
    m_diagram = new Panel("Thick element / principal planes", "");
    m_canvas->setToolTip("Drag the object arrow horizontally to change dₒ. Drag elsewhere to pan; wheel or '+'/'-' to zoom; double-click to reset.");
    m_canvas->setAccessibleDescription("Thick-lens ray diagram; the lens outline is schematic and not to scale. Drag the object arrow horizontally to change dₒ; principal-plane and focus distances are scaled in centimetres. Drag elsewhere to pan, use the wheel or the '+' and '-' keys to zoom, and double-click to reset.");
    m_diagram->body()->setContentsMargins(0, 0, 0, 0);
    m_diagram->body()->setSpacing(ThemeManager::space(UiSpace::Compact));
    auto* thickLensHelpBtn = helpButton(this, "How to use — Thick Lens & Aberration",
        "<h3>Thick Lens &amp; Aberration</h3>"
        "<p><b>R₁ / R₂:</b> signed radii in cm from V₁ / V₂. Positive places the centre of curvature to the right (light travels left to right); negative places it to the left. Enter a finite |R| ≥ 1e−9 cm. Above 100,000 cm the surface is drawn/classified as plano-like; its finite 1/R term still contributes to the calculation.</p>"
        "<p><b>n / n₀:</b> lens and surrounding indices. Power scales with (n − n₀).</p>"
        "<p><b>t:</b> centre thickness in cm; shifts the principal planes H₁, H₂.</p>"
        "<p><b>D:</b> clear aperture in cm; limits accepted beam / marginal rays.</p>"
        "<p><b>dₒ:</b> object distance from V₁; dᵢ is measured from H₂. The chart plots $1/f = 1/(dₒ + h₁) + 1/dᵢ$, samples dₒ from H₁ over 1.15–8 |f|, and omits |dᵢ| &gt; 6 |f| to keep the focal asymptote readable. The live marker is the current input; the dashed line is the front focal plane (dᵢ → ∞).</p>"
        "<p>Axial object/focus positions are scaled in cm; the glass outline is drawn for clarity. Wheel or '+'/'-' keys to zoom, drag to pan, double-click to reset.</p>"
        "<p>Presets for biconvex / biconcave / plano-convex / meniscus elements and a magnifier setup.</p>");
    auto* thickLensHelpBar = new QHBoxLayout;
    thickLensHelpBar->setContentsMargins(
        0, 0,
        0, 0);
    thickLensHelpBar->addStretch(1);
    thickLensHelpBar->addWidget(thickLensHelpBtn);
    m_diagram->body()->addLayout(thickLensHelpBar);
    m_diagram->body()->addWidget(m_canvas);
    m_chart = new LineChart;
    m_chartPanel = new Panel("Image distance vs object distance", "");
    m_chartPanel->body()->setContentsMargins(
        0, 0,
        0, 0);
    m_chartPanel->body()->addWidget(m_chart);
    cols.center->addWidget(m_diagram, 3);
    cols.center->addWidget(m_chartPanel, 2);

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
    setPanels(m_diagram, m_chartPanel, m_results, "", "");

    connect(m_tabs, &ModeTabs::currentChanged, this, [this] { apply(false); });
    connect(&ThemeManager::instance(), &ThemeManager::themeChanged, this, [this] { apply(false); });
    connect(m_type, &QComboBox::activated, this, [this] { onTypeChosen(); });
    connect(m_r1, &UnitField::edited, this, [this] {
        m_r1FlatByType = false;
        bool ok = false;
        const double radius = std::fabs(m_r1->value(&ok));
        if (ok && std::isfinite(radius) && radius >= TL::kMinimumRadiusCm &&
            radius <= TL::kFlatRadiusThresholdCm) m_lastCurvedR1 = radius;
        apply(false);
    });
    connect(m_r2, &UnitField::edited, this, [this] {
        m_r2FlatByType = false;
        bool ok = false;
        const double radius = std::fabs(m_r2->value(&ok));
        if (ok && std::isfinite(radius) && radius >= TL::kMinimumRadiusCm &&
            radius <= TL::kFlatRadiusThresholdCm) m_lastCurvedR2 = radius;
        apply(false);
    });
    for (auto* field : {m_n, m_nMedium, m_thickness, m_diameter, m_object,
                        m_sigmaN, m_sigmaNMedium, m_sigmaR1, m_sigmaR2, m_sigmaThickness}) {
        connect(field, &UnitField::edited, this, [this] { apply(false); });
    }
    reset();
}

void ThickLensPage::updateFigures() {
    // The type dropdown only sets the SIGN of both radii; the magnitudes stay what the user typed.
    const int index = m_type->currentIndex();
    {
        const QSignalBlocker block(m_type);
        m_type->clear();
        // The refractive-index contrast and finite thickness can change the power's sign. Keep the
        // menu about surface shape only; the live result names the actual converging/diverging case.
        m_type->addItems({"Biconvex", "Biconcave", "Plano-convex", "Plano-concave", "Meniscus"});
        m_type->setCurrentIndex(index < 0 ? 0 : index);
    }
    LanguageManager::instance().setTranslatedText(m_typeLabel, QStringLiteral("Element type"));
}

void ThickLensPage::syncTypeWithRadii() {
    bool ok1 = false, ok2 = false;
    const double r1 = m_r1->value(&ok1), r2 = m_r2->value(&ok2);
    if (!ok1 || !ok2 || !std::isfinite(r1) || !std::isfinite(r2) ||
        std::fabs(r1) < TL::kMinimumRadiusCm || std::fabs(r2) < TL::kMinimumRadiusCm)
        return; // keep the last selected shape while a radius is half-typed or invalid

    const bool flat1 = std::fabs(r1) > TL::kFlatRadiusThresholdCm;
    const bool flat2 = std::fabs(r2) > TL::kFlatRadiusThresholdCm;
    int typeIndex = -1; // both surfaces plano-like is not one of the five powered element shapes
    if (flat1 && !flat2) typeIndex = r2 < 0.0 ? 2 : 3;
    else if (!flat1 && flat2) typeIndex = r1 > 0.0 ? 2 : 3;
    else if (!flat1 && !flat2) {
        if (r1 > 0.0 && r2 < 0.0) typeIndex = 0;
        else if (r1 < 0.0 && r2 > 0.0) typeIndex = 1;
        else typeIndex = 4;
    }
    {
        const QSignalBlocker block(m_type);
        if (m_type->currentIndex() != typeIndex) m_type->setCurrentIndex(typeIndex);
    }

    // Remember the last finite curved values while a plano shape temporarily replaces one with its
    // sentinel. This lets switching back restore the user's radius instead of turning it into 1e6 cm.
    m_r1FlatByType = flat1;
    m_r2FlatByType = flat2;
    if (!flat1) m_lastCurvedR1 = std::fabs(r1);
    if (!flat2) m_lastCurvedR2 = std::fabs(r2);
}

QString ThickLensPage::elementName() const {
    const auto r = TL::analyse({m_n->value(), m_nMedium->value(), m_r1->value(), m_r2->value(),
                                m_thickness->value(), m_diameter->value(), m_object->value()});
    return QString::fromStdString(r.element);
}

void ThickLensPage::onTypeChosen() {
    const auto magnitude = [](UnitField* field, bool planeByType, double remembered) {
        bool ok = false;
        const double radius = field->value(&ok);
        if (!ok || !std::isfinite(radius) || std::fabs(radius) < TL::kMinimumRadiusCm)
            return remembered;
        if (planeByType && std::fabs(radius) > TL::kFlatRadiusThresholdCm)
            return remembered;
        const double absolute = std::fabs(radius);
        return absolute;
    };
    const double r1 = magnitude(m_r1, m_r1FlatByType, m_lastCurvedR1);
    const double r2 = magnitude(m_r2, m_r2FlatByType, m_lastCurvedR2);
    double newR1 = +r1, newR2 = -r2;
    m_r1FlatByType = false;
    m_r2FlatByType = false;
    switch (m_type->currentIndex()) {
    case 0: newR1 = +r1; newR2 = -r2; break;                  // biconvex: first surface convex, second concave
    case 1: newR1 = -r1; newR2 = +r2; break;                  // biconcave
    case 2: newR1 = +r1; newR2 = 1.0e6; m_r2FlatByType = true; break; // plano-convex: flat back surface
    case 3: newR1 = -r1; newR2 = -1.0e6; m_r2FlatByType = true; break; // plano-concave
    case 4: newR1 = +r1; newR2 = +r2; break;                  // meniscus: both surfaces curve the same way
    default: return; // a custom two-plane-like combination has no standard type to apply
    }
    m_lastCurvedR1 = r1;
    m_lastCurvedR2 = r2;
    m_r1->setValue(newR1, 2);
    m_r2->setValue(newR2, 2);
    apply(false);
}

void ThickLensPage::reset() {
    if (m_canvas) m_canvas->resetSimulation();
    m_tabs->setCurrent(0);
    updateFigures();
    m_type->setCurrentIndex(0);
    m_lastCurvedR1 = 10.0;
    m_lastCurvedR2 = 10.0;
    m_r1FlatByType = false;
    m_r2FlatByType = false;
    m_n->setValue(1.5, 4);
    m_nMedium->setValue(1.0, 4);
    m_r1->setValue(10.0, 2);
    m_r2->setValue(-10.0, 2);
    m_thickness->setValue(2.0, 2);
    m_diameter->setValue(5.0, 2);
    m_object->setValue(30.0, 2);
    m_sigmaN->setValue(0.0, 4);
    m_sigmaNMedium->setValue(0.0, 4);
    m_sigmaR1->setValue(0.0, 4);
    m_sigmaR2->setValue(0.0, 4);
    m_sigmaThickness->setValue(0.0, 4);
    m_haveLast = false;
    apply(false);
}

void ThickLensPage::startExperimentMotion() {
    if (m_canvas) m_canvas->startSimulation();
}

void ThickLensPage::stopExperimentMotion() {
    if (m_canvas) m_canvas->stopSimulation();
}

void ThickLensPage::apply(bool record) {
    syncTypeWithRadii();
    if (!readFields()) return;
    ThickLensInput in;
    in.n = m_n->value(); in.nMedium = m_nMedium->value();
    in.r1 = m_r1->value(); in.r2 = m_r2->value();
    in.thickness = m_thickness->value(); in.diameter = m_diameter->value();
    in.objectDistance = m_object->value();
    in.sigmaN = m_sigmaN->value(); in.sigmaNMedium = m_sigmaNMedium->value();
    in.sigmaR1 = m_sigmaR1->value(); in.sigmaR2 = m_sigmaR2->value();
    in.sigmaThickness = m_sigmaThickness->value();
    in.spectrum = m_tabs->current() == 1;

    const Report r = ER::thickLens(in, reportContext());
    showRegisters(m_reg1, m_reg2, r);
    if (!r.notices.empty()) m_notice->setNotice(r.notices[0]);
    m_caption->setText(q(r.footnote).isEmpty() ? QString() : LanguageManager::instance().text(q(r.footnote)));
    m_caption->setVisible(!r.footnote.empty());
    applyIssues(r);
    if (r.paused) return;

    m_last = r;
    m_haveLast = true;
    captureValid();
    m_canvas->setInput(in);
    m_diagram->setTitle(in.spectrum ? "Thick element / three colours" : "Thick element / principal planes");
    m_chartPanel->setTitle(in.spectrum ? "Focal length per wavelength" : "Image distance vs object distance");

    const Theme& t = ThemeManager::instance().theme();
    m_chart->clearAnnotations();
    if (in.spectrum) {
        // Three markers: the focal length in the red, green and blue line (same Cauchy pairs as the report). The
        // swatches come from the observer fit, so the 486 nm marker is the blue the eye actually sees at 486 nm.
        struct Line { const char* name; double nm; QColor colour; };
        const Line lines[] = {
            {"Red 656 nm", 656.3, spectralInk(656.3)},
            {"Green 588 nm", 587.6, spectralInk(587.6)},
            {"Blue 486 nm", 486.1, spectralInk(486.1)}
        };
        const TL::GlassCurve cauchy = TL::glassFor(in.n);   // the same glass the spectrum registers use
        double lo = 1e9, hi = -1e9;
        ChartSeries spectrumCurve;
        spectrumCurve.line = true;
        spectrumCurve.color = t.amber;
        for (int i = 0; i <= 60; ++i) {
            const double nm = 400.0 + 5.0 * i;
            ThickLensInput sample = in;
            sample.n = TL::cauchyIndex(cauchy.a, cauchy.b, nm);   // shared TL::glassFor curve, as in the markers loop below
            const auto res = TL::analyse(sample);
            if (!res.valid) continue;
            spectrumCurve.points << QPointF(nm, res.focalLength);
            lo = std::min(lo, res.focalLength);
            hi = std::max(hi, res.focalLength);
        }
        QList<ChartPoint> points;
        for (const Line& line : lines) {
            ThickLensInput s = in;
            s.n = TL::cauchyIndex(cauchy.a, cauchy.b, line.nm);
            const auto res = TL::analyse(s);
            if (!res.valid) continue;
            points << ChartPoint{line.nm, res.focalLength, QString::fromLatin1(line.name), line.colour, true};
        }
        if (lo > hi) { lo = 0; hi = 1; }
        if (hi - lo < 1e-9) { lo -= 0.5; hi += 0.5; }
        const double pad = std::max(0.05, (hi - lo) * 0.2);
        m_chart->setAxes(400, 700, 3, 0, "Wavelength λ (nm)", lo - pad, hi + pad, 3, 3, "Paraxial focal length f (cm)");
        m_chart->setAnnotations({}, {}, {}, points);
        m_chart->setSeries({spectrumCurve});
        m_chart->setLegend({}, "Cauchy dispersion model for this lens; colored markers show reference spectral lines.");
    } else {
        const auto curve = TL::imageCurve(in);
        ChartSeries line;
        line.line = true;
        double xDataMax = 0.0, yMin = 1e9, yMax = -1e9;
        for (const auto& [dObj, dImg] : curve) {
            line.points << QPointF(dObj, dImg);
            xDataMax = std::max(xDataMax, dObj);
            yMin = std::min(yMin, dImg);
            yMax = std::max(yMax, dImg);
        }
        if (xDataMax <= 0.0) xDataMax = 1.0;
        if (yMin > yMax) { yMin = 0.0; yMax = 1.0; }
        const auto res = TL::analyse(in);
        const bool haveSample = res.valid && !res.atInfinity && std::isfinite(res.imageFromH2);
        if (haveSample) {
            // Keep the object coordinate visible, but do not let a near-focus image at |dᵢ| ≫ |f|
            // stretch the vertical axis and flatten the useful image-curve samples.
            xDataMax = std::max(xDataMax, in.objectDistance);
        } else if (res.valid && res.atInfinity) {
            // Keep the live focal-plane marker inside the plot even though its image coordinate is ∞.
            xDataMax = std::max(xDataMax, in.objectDistance);
        }
        const double xPad = std::max(0.5, xDataMax * 0.05);
        const double xAxisMax = xDataMax + xPad; // breathing room for the current-point label at the right edge
        const double yPad = std::max(0.5, (yMax - yMin) * 0.08);
        const double yAxisMin = std::min(0.0, yMin - yPad);
        const double yAxisMax = yMax + yPad;
        m_chart->setAxes(0, xAxisMax, 4, 0, "dₒ from V₁ (cm)", yAxisMin, yAxisMax, 3, 1, "dᵢ from H₂ (cm)");
        m_chart->setSeries({line});
        m_chart->setLegend({}, QString("Gaussian: 1/f = 1/(dₒ + h₁) + 1/dᵢ · x from V₁ · y from H₂ · curve: dₒ(H₁) = 1.15–8|f|; |dᵢ| > 6|f| omitted · %1")
                                      .arg(QString::fromStdString(res.element)));
        QList<ChartVLine> asymptotes;
        QList<ChartPoint> current;
        const bool currentOnScale = haveSample && res.imageFromH2 >= yAxisMin && res.imageFromH2 <= yAxisMax;
        bool currentMarkedByFocalLine = false;
        if (res.valid) {
            // dₒ is measured from V₁, so the focal-plane location on the horizontal axis is f − h₁.
            const double asymptote = res.focalLength - res.h1;
            const bool currentAtInfinity = res.atInfinity &&
                std::isfinite(asymptote) &&
                std::fabs(in.objectDistance - asymptote) <= std::max(1e-7, std::fabs(asymptote) * 1e-8);
            const bool currentNearFocalPlaneOffScale = haveSample && !currentOnScale &&
                std::isfinite(asymptote) &&
                std::fabs(in.objectDistance - asymptote) <= std::max(0.25, std::fabs(asymptote) * 0.01);
            if (std::isfinite(asymptote) && asymptote > 0.0 && asymptote < xAxisMax) {
                ChartVLine focal;
                focal.x = currentNearFocalPlaneOffScale ? in.objectDistance : asymptote;
                if (currentAtInfinity) {
                    focal.label = QStringLiteral("Current · dᵢ → ∞");
                    focal.color = t.sage;
                    currentMarkedByFocalLine = true;
                } else if (currentNearFocalPlaneOffScale) {
                    focal.label = QString("Now · dᵢ = %1 cm (off scale)").arg(res.imageFromH2, 0, 'g', 5);
                    focal.color = t.sage;
                    currentMarkedByFocalLine = true;
                } else {
                    focal.label = QStringLiteral("Front focal plane · dᵢ → ∞");
                    focal.color = t.amber;
                }
                asymptotes << focal;
            }
        }
        if (currentOnScale) {
            current << ChartPoint{in.objectDistance, res.imageFromH2,
                                  QString("Now · dₒ = %1 cm · dᵢ = %2 cm").arg(in.objectDistance, 0, 'f', 2).arg(res.imageFromH2, 0, 'f', 3), t.sage, true};
        } else if (haveSample && !currentMarkedByFocalLine) {
            // The point is outside the plotted y-range. Mark its object plane and report its image
            // distance instead of drawing a stray point or allowing it to distort the curve's scale.
            ChartVLine live;
            live.x = in.objectDistance;
            live.label = QString("Now · dᵢ = %1 cm (off scale)").arg(res.imageFromH2, 0, 'g', 5);
            live.color = t.sage;
            asymptotes << live;
        }
        m_chart->setAnnotations(asymptotes, {{0.0, "dᵢ = 0", t.dim}}, {}, current);
    }

    m_ctx->publish({"Thick Lens & Aberration", r.parameters, r.registers, r.headline, ER::thickLensSweep(in), {}});
    if (record) {
        m_ctx->recordRun("Thick Lens & Aberration",
                         QString("%1 · R₁ %2 · R₂ %3 · t %4").arg(elementName(), m_r1->text(), m_r2->text(), m_thickness->text()),
                         q(r.headline), true);
        refreshMetas(false);
    }
}

} // namespace phy104
