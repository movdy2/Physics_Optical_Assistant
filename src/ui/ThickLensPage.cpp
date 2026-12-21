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
    bind("n", m_n); bind("nMedium", m_nMedium); bind("r1", m_r1); bind("r2", m_r2);
    // "t" in the shared slider table is the thin-film thickness in nm; this page's t is in cm,
    // so it claims its slider first (setSlider runs once - bind()'s call afterwards is a no-op).
    m_thickness->setSlider(0.0, 10.0, 0.05, 2);
    bind("t", m_thickness); bind("D", m_diameter); bind("do", m_object);

    m_type->setToolTip("Selects a standard signed surface shape. Biconvex and biconcave keep the entered magnitudes; plano presets use a large-radius flat-surface sentinel; the meniscus uses 0.6 × |R₂|.");
    m_r1->setToolTip("Signed radius R₁ (cm) from the first vertex V₁. Positive means the centre of curvature is to the right, in the direction light travels; negative means left. Radius must be finite and nonzero; |R| > 100,000 cm represents a flat surface.");
    m_r2->setToolTip("Signed radius R₂ (cm) from the second vertex V₂. Positive means the centre of curvature is to the right, in the direction light travels; negative means left. Radius must be finite and nonzero; |R| > 100,000 cm represents a flat surface.");
    m_n->setToolTip("Lens index n. Higher n = stronger power for the same radii.");
    m_nMedium->setToolTip("Surrounding index n₀ (air ≈ 1.0). Power scales with (n − n₀).");
    m_thickness->setToolTip("Centre thickness t in cm. Finite thickness shifts principal planes.");
    m_diameter->setToolTip("Clear aperture D in cm. Limits the accepted beam / marginal rays.");
    m_object->setToolTip("Object distance dₒ in cm, measured from the first vertex V₁.");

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
    buildButtons(f, "Radius sign: positive means the centre of curvature is to the right (light travels left to right); negative means left. dₒ is measured from V₁; image distance is measured from H₂.", controlLayouts.actions);

    // ---- Preset scenarios (complete working setups) ----
    auto* presetRow = new QHBoxLayout;
    presetRow->setSpacing(ThemeManager::space(UiSpace::Tight));
    auto makePreset = [&](const QString& label, int typeIdx, double n, double n0, double r1, double r2, double t, double D, double do_) {
        auto* b = presetButton(label, label, ThemeManager::scaled(30), QSizePolicy::Fixed);
        connect(b, &QPushButton::clicked, this, [this, typeIdx, n, n0, r1, r2, t, D, do_] {
            m_type->setCurrentIndex(typeIdx);
            m_n->setValue(n, 4);
            m_nMedium->setValue(n0, 4);
            m_r1->setValue(r1, 2);
            m_r2->setValue(r2, 2);
            m_thickness->setValue(t, 2);
            m_diameter->setValue(D, 2);
            m_object->setValue(do_, 2);
            onTypeChosen();          // apply the type's sign convention (flat surface = ∞ for plano)
            apply(false);
        });
        presetRow->addWidget(b);
        return b;
    };
    (void)makePreset("Biconvex · f≈10 cm", 0, 1.5, 1.0, +10.0, -10.0, 2.0, 5.0, 30.0);
    (void)makePreset("Biconcave · diverging", 1, 1.5, 1.0, -10.0, +10.0, 2.0, 5.0, 30.0);
    (void)makePreset("Plano-convex", 2, 1.5, 1.0, +10.0, 0.0, 2.0, 5.0, 30.0);
    (void)makePreset("Magnifier · f≈5 cm", 0, 1.5, 1.0, +5.0, -5.0, 2.0, 5.0, 6.0);
    // The meniscus type rule scales the typed R₂ by 0.6, so 16.67 lands on R₂ = +10 cm (f ≈ +25.7 cm).
    (void)makePreset("Meniscus · converging", 4, 1.5, 1.0, +6.0, +16.67, 2.0, 5.0, 30.0);
    presetRow->addStretch(1);
    foldout(f, "Presets", presetRow, QStringLiteral("experimentFoldout"));

    m_canvas = new ThickLensCanvas;
    m_diagram = new Panel("Thick element / principal planes", "AXIAL DISTANCES: CM · BODY SCHEMATIC");
    m_canvas->setToolTip("Axial focal and principal-plane distances are scaled in cm; the glass outline is schematic. Wheel: zoom. Drag: pan. Double-click: reset view.");
    m_canvas->setAccessibleDescription("Thick-lens ray diagram. Principal-plane and focus distances are scaled in centimetres; the lens body outline is not to scale. Use the mouse wheel to zoom, drag to pan, and double-click to reset.");
    m_diagram->body()->setContentsMargins(
        0, 0,
        0, 0);
    auto* thickLensHelpBtn = helpButton(this, "How to use — Thick Lens & Aberration",
        "<h3>Thick Lens &amp; Aberration</h3>"
        "<p><b>R₁ / R₂:</b> signed radii in cm from V₁ / V₂. Positive places the centre of curvature to the right (light travels left to right); negative places it to the left.</p>"
        "<p><b>n / n₀:</b> lens and surrounding indices. Power scales with (n − n₀).</p>"
        "<p><b>t:</b> centre thickness in cm; shifts the principal planes H₁, H₂.</p>"
        "<p><b>D:</b> clear aperture in cm; limits accepted beam / marginal rays.</p>"
        "<p><b>dₒ:</b> object distance from V₁; dᵢ is measured from H₂. The chart samples the Gaussian image equation over 1.15–8 focal lengths (the curve breaks where dₒ = f from H₁).</p>"
        "<p>Diagram focus distances are scaled in cm, but the glass outline is schematic. Wheel to zoom, drag to pan, double-click to reset.</p>"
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
    setPanels(m_diagram, m_chartPanel, m_results, "SCALE: cm", "");

    connect(m_tabs, &ModeTabs::currentChanged, this, [this] { apply(false); });
    connect(&ThemeManager::instance(), &ThemeManager::themeChanged, this, [this] { apply(false); });
    connect(m_type, &QComboBox::activated, this, [this] { onTypeChosen(); });
    for (auto* field : {m_n, m_nMedium, m_r1, m_r2, m_thickness, m_diameter, m_object}) {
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
        m_type->addItems({"Biconvex · converging", "Biconcave · diverging", "Plano-convex", "Plano-concave", "Meniscus"});
        m_type->setCurrentIndex(index < 0 ? 0 : index);
    }
    LanguageManager::instance().setTranslatedText(m_typeLabel, QStringLiteral("Element type"));
}

QString ThickLensPage::elementName() const {
    const auto r = TL::analyse({m_n->value(), m_nMedium->value(), m_r1->value(), m_r2->value(),
                                m_thickness->value(), m_diameter->value(), m_object->value()});
    return QString::fromStdString(r.element);
}

void ThickLensPage::onTypeChosen() {
    bool ok1 = false, ok2 = false;
    double r1 = m_r1->value(&ok1), r2 = m_r2->value(&ok2);
    r1 = ok1 ? std::fabs(r1) : 10.0;
    r2 = ok2 ? std::fabs(r2) : 10.0;
    if (r1 < 0.5) r1 = 10.0;
    if (r2 < 0.5) r2 = 10.0;
    double newR1 = +r1, newR2 = -r2;
    switch (m_type->currentIndex()) {
    case 0: newR1 = +r1; newR2 = -r2; break;                  // biconvex: first surface convex, second concave
    case 1: newR1 = -r1; newR2 = +r2; break;                  // biconcave
    case 2: newR1 = +r1; newR2 = 1.0e6; break;                // plano-convex: flat back surface
    case 3: newR1 = -r1; newR2 = -1.0e6; break;               // plano-concave
    case 4: newR1 = +r1; newR2 = +r2 * 0.6; break;            // meniscus: first surface convex, second concave
    default: break;
    }
    m_r1->setValue(newR1, 2);
    m_r2->setValue(newR2, 2);
    apply(false);
}

void ThickLensPage::reset() {
    m_tabs->setCurrent(0);
    updateFigures();
    m_type->setCurrentIndex(0);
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

void ThickLensPage::apply(bool record) {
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
        double xMax = 0, yMin = 1e9, yMax = -1e9;
        for (const auto& [dObj, dImg] : curve) {
            line.points << QPointF(dObj, dImg);
            xMax = std::max(xMax, dObj);
            yMin = std::min(yMin, dImg);
            yMax = std::max(yMax, dImg);
        }
        if (xMax <= 0) xMax = 1;
        if (yMin > yMax) { yMin = 0; yMax = 1; }
        const auto res = TL::analyse(in);
        const bool haveSample = res.valid && !res.atInfinity && std::isfinite(res.imageFromH2);
        if (haveSample) {
            xMax = std::max(xMax, in.objectDistance);
            yMin = std::min(yMin, res.imageFromH2);
            yMax = std::max(yMax, res.imageFromH2);
        }
        const double pad = std::max(0.5, (yMax - yMin) * 0.08);
        m_chart->setAxes(0, xMax, 4, 0, "dₒ from V₁ (cm)", std::min(0.0, yMin - pad), yMax + pad, 3, 1, "dᵢ (cm)");
        m_chart->setSeries({line});
        m_chart->setLegend({}, QString("Gaussian image equation; dₒ = 1.15–8 |f| from H₁, plotted from V₁; dᵢ from H₂ · %1").arg(QString::fromStdString(res.element)));
        QList<ChartVLine> asymptotes;
        QList<ChartPoint> current;
        if (res.valid && res.converging) {
            // The curve breaks where the object sits in the front focal plane: dₒ (from V₁) = f − h₁.
            const double asymptote = res.focalLength - res.h1;
            if (asymptote > 0.0 && asymptote < xMax) {
                ChartVLine asym;
                asym.x = asymptote;
                asym.label = QStringLiteral("dₒ = f from H₁ → dᵢ ∞");
                asym.color = t.amber;
                asymptotes << asym;
            }
        }
        if (haveSample)
            current << ChartPoint{in.objectDistance, res.imageFromH2,
                                  QString("Current dₒ = %1 cm, dᵢ = %2 cm").arg(in.objectDistance, 0, 'f', 2).arg(res.imageFromH2, 0, 'f', 3), t.sage, true};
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
