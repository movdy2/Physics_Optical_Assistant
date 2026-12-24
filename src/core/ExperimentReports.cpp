#include "ExperimentReports.h"
#include "FieldIds.h"
#include "NumberFormat.h"
#include "PhysicsCalculator.h"
#include "ReportSupport.h"
#include "ThickLens.h"
#include "Uncertainty.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>

namespace phy104::ExperimentReports {
namespace NF = NumberFormat;
namespace PC = PhysicsCalculator;
namespace TL = ThickLens;
namespace {

constexpr double kDeg = std::numbers::pi / 180.0;

using ReportSupport::fx;
using ReportSupport::num;

std::string measured(double value, double sigma, const std::string& unit = {}) {
    std::string text = num(value);
    if (sigma > 0.0) text += std::string(" ± ") + num(sigma);
    if (!unit.empty()) text += std::string(" ") + unit;
    return text;
}

using ReportSupport::anyUncertainty;
using ReportSupport::validateSigma;

/// The imaging model, dᵢ = 1/(1/f − 1/dₒ), is the one that made the case for a domain check: far from
/// the focus dᵢ is almost independent of f, so a first-order σ there is not a small correction but a
/// statement about a region the model does not describe. With σ(f) = 1e7 cm the old code reported
/// `dᵢ = 60.0000 cm ± 90.0001 cm`, which is arithmetic done correctly on an input that has no business
/// being propagated. Refusing the estimate is the honest answer; the report then omits the ± line
/// rather than printing a number that invites a student to write down ±150 %.
///
/// f is a signed focal length (a diverging lens has f < 0), so the domain is not "positive": it is
/// "away from the two singularities". dₒ is an object distance and must stay positive.
bool imagingInputsInDomain(const std::vector<double>& v, const std::vector<double>& s) {
    if (v[1] - s[1] <= 0.0) return false;                        // dₒ's range reaches 0
    const double reach = std::max(s[0], s[1]);
    if (std::fabs(v[0] - v[1]) <= reach) return false;           // f's range reaches f = dₒ, where dᵢ → ∞
    return true;
}

std::string ordinal(int m) {
    switch (m) {
    case 0: return "CENTRAL MAXIMUM";
    case 1: return "FIRST BRIGHT FRINGE";
    case 2: return "SECOND BRIGHT FRINGE";
    case 3: return "THIRD BRIGHT FRINGE";
    default: return std::string("BRIGHT FRINGE m = ") + std::to_string(m);
    }
}

LcdRegister retainedRegister(std::vector<std::string> lines, const std::string& label, const std::string& value,
                             std::vector<std::string> extra) {
    LcdRegister r;
    r.title = "LAST VALID";
    r.lines = std::move(lines);
    r.resultLabel = label;
    r.resultValue = value;
    r.extraLines = std::move(extra);
    return r;
}

} // namespace

std::string sizeDescription(double magnification) {
    const double a = std::fabs(magnification);
    if (std::fabs(a - 1.0) < 1e-4) return "SAME SIZE (1×)";
    std::string text;
    if (a < 1.0) {
        static const std::pair<double, const char*> fractions[] = {{0.125, "⅛"}, {0.25, "¼"}, {1.0 / 3, "⅓"}, {0.375, "⅜"}, {0.5, "½"},
                                                                    {0.625, "⅝"}, {2.0 / 3, "⅔"}, {0.75, "¾"}, {0.875, "⅞"}};
        for (const auto& [value, glyph] : fractions)
            if (std::fabs(a - value) < 5e-4) { text = glyph; break; }
        if (text.empty()) text = NF::general(a, 3);
        return std::string("DIMINISHED (") + text + "×)";
    }
    return std::string("ENLARGED (") + NF::general(a, 3) + "×)";
}

// ------------------------------------------------------------------------------ refraction & TIR
double defaultTirAngle(double n1, double n2) {
    const auto crit = PC::criticalAngleDeg(n1, n2);
    if (!crit) return 50.0;
    return *crit < 50.0 ? 50.0 : std::min(85.0, *crit + 10.0);
}

namespace {

Report tirReport(const RefractionInput& in, const ReportContext& ctx);

} // namespace

Report refraction(const RefractionInput& in, const ReportContext& ctx) {
    std::vector<FieldIssue> issues;
    if (!std::isfinite(in.n1) || in.n1 <= 0.0) issues.push_back({FieldIds::refractiveIndex1, "Enter n₁ > 0.", "n₁"});
    if (!std::isfinite(in.n2) || in.n2 <= 0.0) issues.push_back({FieldIds::refractiveIndex2, "Enter n₂ > 0.", "n₂"});
    if (!std::isfinite(in.theta1) || in.theta1 < 0.0 || in.theta1 >= 90.0) issues.push_back({FieldIds::incidentAngle, "Enter 0° ≤ θ₁ < 90°.", "θ₁"});
    validateSigma(issues, FieldIds::sigmaRefractiveIndex1, in.sigmaN1, "σ(n₁)");
    validateSigma(issues, FieldIds::sigmaRefractiveIndex2, in.sigmaN2, "σ(n₂)");
    validateSigma(issues, FieldIds::sigmaIncidentAngle, in.sigmaTheta1, "σ(θ₁)");
    if (!issues.empty()) {
        const std::string first = issues.front().label;
        return ReportSupport::pausedReport("E_INPUT_RANGE", issues,
                            {std::string("n₁ = ") + fx(in.n1) + std::string("   n₂ = ") + fx(in.n2), std::string("θ₁ = ") + fx(in.theta1) + "°", std::string("ACTION: ") + issues.front().message},
                            {std::string("Calculation paused / ") + first + " out of range",
                             "Refractive indices must be positive and 0° ≤ θ₁ < 90°. No new result has been calculated.\n\n"
                             "Diagram, chart and retained results show %RUN%, not the current inputs."}, ctx);
    }
    if (in.tirMode) return tirReport(in, ctx);

    const double thetaA = in.theta1;
    const double thetaB = defaultTirAngle(in.n1, in.n2);
    const auto crit = PC::criticalAngleDeg(in.n1, in.n2);
    const std::vector<double> values{in.n1, in.n2, in.theta1};
    const std::vector<double> sigmas{in.sigmaN1, in.sigmaN2, in.sigmaTheta1};
    const UncertainEstimate criticalEstimate = propagateUncertainty({in.n1, in.n2}, {in.sigmaN1, in.sigmaN2},
        [](const std::vector<double>& v) {
            const double ratio = v[1] / v[0];
            return ratio >= 0.0 && ratio < 1.0 ? std::asin(ratio) / kDeg : std::numeric_limits<double>::quiet_NaN();
        });

    Report rep;
    {
        const auto ref = PC::refraction(in.n1, in.n2, thetaA);
        const UncertainEstimate thetaEstimate = propagateUncertainty(values, sigmas, [](const std::vector<double>& v) {
            const double sin2 = v[0] * std::sin(v[2] * kDeg) / v[1];
            return std::fabs(sin2) <= 1.0 ? std::asin(sin2) / kDeg : std::numeric_limits<double>::quiet_NaN();
        });
        const double sinA = std::sin(thetaA * kDeg);
        const double sin2 = in.n1 * sinA / in.n2;
        const double n1sin1 = in.n1 * sinA;                          // n₁ sin θ₁
        const double n2sin2 = ref.totalInternalReflection
            ? kNaN
            : in.n2 * std::sin(ref.refractedDeg * kDeg);             // n₂ sin θ₂ (independent)
        const auto fresnel = PC::fresnelReflectance(in.n1, in.n2, thetaA);
        LcdRegister r;
        r.lines = {"01  n₁ sin θ₁ = n₂ sin θ₂",
                   std::string("02  n₁ sin θ₁ = ") + fx(n1sin1),
                   std::string("03  n₂ sin θ₂ = ") + fx(n2sin2),
                   std::string("04  sin θ₂ = ") + fx(sin2)};
        r.resultLabel = "REFRACTION ANGLE · θ₂";
        if (ref.totalInternalReflection) {
            r.lines.push_back("05  θ₂ undefined: sin θ₂ > 1");
            r.lines.push_back("06  Reflectance R = 1.000 (TIR)");
            r.resultValue = "TIR";
            rep.headline = "θ₂ = TIR";
        } else {
            r.lines.push_back(std::string("05  θ₂ = asin(") + fx(sin2) + ")");
            r.lines.push_back(std::string("06  Reflectance R = ") + fx(fresnel.R));
            r.resultValue = fx(ref.refractedDeg) + "°";
            rep.headline = std::string("θ₂ = ") + fx(ref.refractedDeg) + "°";
            if (thetaEstimate.valid && anyUncertainty({in.sigmaN1, in.sigmaN2, in.sigmaTheta1})) {
                r.resultValue += std::string(" ± ") + num(thetaEstimate.standardUncertainty) + "°";
                r.extraLines.push_back(std::string("σ(θ₂) = ") + num(thetaEstimate.standardUncertainty) + "° (1σ)");
                rep.headline += std::string(" ± ") + num(thetaEstimate.standardUncertainty) + "°";
            }
        }
        rep.registers.push_back(r);
        rep.retained = retainedRegister({std::string("n₁ = ") + fx(in.n1) + std::string(" · n₂ = ") + fx(in.n2), std::string("θ₁ = ") + NF::fixed(in.theta1, 2) + "°"},
                                        "RETAINED REFRACTION ANGLE · θ₂", r.resultValue, {});
    }
    {
        const double sinB = in.n1 * std::sin(thetaB * kDeg) / in.n2;
        LcdRegister r;
        r.title = "TIR COMPARISON";
        if (crit) {
            r.lines = {"θc = asin(n₂ / n₁)", std::string("θc = ") + fx(*crit) + "°",
                       std::string("θ₁ = ") + num(thetaB) + std::string("° ") + (thetaB > *crit ? ">" : "<") + " θc",
                       std::string("sin θ₂ = ") + fx(sinB) + (sinB > 1.0 ? " > 1" : ""),
                       sinB > 1.0 ? "STATUS: TOTAL REFLECTION" : "STATUS: PARTIAL REFRACTION"};
        } else {
            r.lines = {"θc = asin(n₂ / n₁)", "n₁ ≤ n₂: no critical angle", std::string("θ₁ = ") + num(thetaB) + "°",
                       std::string("sin θ₂ = ") + fx(sinB), "STATUS: REFRACTION ONLY"};
        }
        if (crit && criticalEstimate.valid && anyUncertainty({in.sigmaN1, in.sigmaN2}))
            r.extraLines.push_back(std::string("σ(θc) = ") + num(criticalEstimate.standardUncertainty) + "° (1σ)");
        rep.registers.push_back(r);
    }
    if (anyUncertainty({in.sigmaN1, in.sigmaN2, in.sigmaTheta1})) {
        const DataSeries sweep = refractionSweep(in);
        std::vector<double> xs, ys, ySigmas;
        for (const auto& row : sweep.rows) if (std::isfinite(row[1])) {
            xs.push_back(row[2]); ys.push_back(row[3]); ySigmas.push_back(row[6]);
        }
        const LinearFit fit = linearFit(xs, ys, ySigmas);
        if (fit.ok) {
            LcdRegister& analysis = rep.registers[1];
            analysis.extraLines.push_back(std::string(fit.weighted ? "WEIGHTED FIT · " : "OLS FIT · ") +
                std::string("slope = ") + num(fit.slope) + std::string(" ± ") + num(fit.slopeUncertainty) + " (1σ)");
            const std::string fitQuality = fit.degreesOfFreedom <= 0 ? "fit quality = n/a" :
                fit.weighted ? std::string("χ²/ν = ") + num(fit.reducedChiSquared) :
                               std::string("residual s = ") + num(std::sqrt(fit.chiSquared / fit.degreesOfFreedom));
            analysis.extraLines.push_back(std::string("intercept = ") + num(fit.intercept) + std::string(" ± ") + num(fit.interceptUncertainty) + " (1σ)"+
                std::string(" · R² = ") + num(fit.r2) + std::string(" · ") + fitQuality);
        }
    }
    rep.notices.push_back({"Physical limit, not a solver error",
                           "For θ₁ > θc, no real refracted angle exists. TIR is reported instead of evaluating asin outside [−1, 1]. "
                           "Entered uncertainties are independent 1σ standard uncertainties.", false});
    rep.parameters = {{"Mode", "Refraction"}, {"n₁", measured(in.n1, in.sigmaN1)}, {"n₂", measured(in.n2, in.sigmaN2)},
                      {"θ₁ (incidence)", measured(in.theta1, in.sigmaTheta1, "°")}};
    if (crit && criticalEstimate.valid && anyUncertainty({in.sigmaN1, in.sigmaN2}))
        rep.parameters.emplace_back("Critical angle θc", fx(*crit) + std::string("° ± ") + num(criticalEstimate.standardUncertainty) + "°");
    return rep;
}

namespace {

/// The single-case TIR screen of the design.
Report tirReport(const RefractionInput& in, const ReportContext&) {
    const auto crit = PC::criticalAngleDeg(in.n1, in.n2);
    const double th = in.theta1;
    const double sin2 = in.n1 * std::sin(th * kDeg) / in.n2;
    const auto ref = PC::refraction(in.n1, in.n2, th);           // consistent TIR boundary (epsilon tolerance)
    const bool tir = crit && ref.totalInternalReflection;
    const auto fresnel = PC::fresnelReflectance(in.n1, in.n2, th);
    const std::vector<double> values{in.n1, in.n2, th};
    const std::vector<double> sigmas{in.sigmaN1, in.sigmaN2, in.sigmaTheta1};
    const UncertainEstimate criticalEstimate = propagateUncertainty({in.n1, in.n2}, {in.sigmaN1, in.sigmaN2},
        [](const std::vector<double>& v) {
            const double ratio = v[1] / v[0];
            return ratio >= 0.0 && ratio < 1.0 ? std::asin(ratio) / kDeg : std::numeric_limits<double>::quiet_NaN();
        });

    Report rep;
    LcdRegister r1;
    r1.title = "CRITICAL ANGLE REGISTER";
    r1.mode = "OK";
    r1.lines.push_back("01 θc = asin(n₂ / n₁)");
    if (crit) {
        r1.lines.push_back(std::string("02 θc = asin(") + NF::fixed(in.n2, 1) + std::string(" / ") + NF::fixed(in.n1, 1) + ")");
        r1.lines.push_back(std::string("03 θc = ") + fx(*crit) + "°");
        r1.lines.push_back(std::string("04 θ₁ = ") + fx(th) + std::string("° ") + (th > *crit ? ">" : "<") + " θc");
        r1.lines.push_back(std::string("05 ") + num(in.n1) + std::string(" sin(") + num(th) + std::string("°) = ") + fx(sin2));
        r1.lines.push_back(tir ? std::string("06 ") + fx(sin2) + " > 1 → no real θ₂" : std::string("06 ") + fx(sin2) + " ≤ 1 → real θ₂ exists");
    } else {
        r1.lines.push_back("02 n₁ ≤ n₂: sin θc would exceed 1");
        r1.lines.push_back("03 θc = undefined");
        r1.lines.push_back("04 light enters a denser medium");
        r1.lines.push_back(std::string("05 ") + num(in.n1) + std::string(" sin(") + num(th) + std::string("°) = ") + fx(sin2));
        r1.lines.push_back(std::string("06 ") + fx(sin2) + " ≤ 1 → refraction only");
    }
    if (crit && criticalEstimate.valid && anyUncertainty({in.sigmaN1, in.sigmaN2}))
        r1.extraLines.push_back(std::string("σ(θc) = ") + num(criticalEstimate.standardUncertainty) + "° (1σ)");
    r1.resultLabel = "PHYSICAL OUTCOME";
    r1.resultValue = tir ? "TIR" : (crit ? "PARTIAL" : "NO TIR");
    rep.registers.push_back(r1);

    LcdRegister r2;
    r2.title = "REFLECTION REGISTER";
    r2.mode = "OK";
    r2.lines.push_back(std::string("θᵣ = θ₁ = ") + fx(th) + "°");
    if (in.sigmaTheta1 > 0.0) r2.extraLines.push_back(std::string("σ(θᵣ) = ") + num(in.sigmaTheta1) + "° (1σ)");
    if (tir) {
        r2.lines.push_back("TRANSMISSION: NONE");
        r2.lines.push_back("Reflectance R = 1.000 (TIR)");
        r2.lines.push_back("STATUS: VALID / TIR");
        r2.resultLabel = "ABOVE CRITICAL BY";
        r2.resultValue = fx(th - *crit) + "°";
    } else {
        r2.lines.push_back(std::string("TRANSMISSION: θ₂ = ") + fx(ref.refractedDeg) + "°");
        r2.lines.push_back(std::string("Reflectance R = ") + fx(fresnel.R));
        r2.lines.push_back(std::string("STATUS: VALID / ") + (crit ? "REFRACTION" : "NO TIR"));
        if (crit) { r2.resultLabel = "BELOW CRITICAL BY"; r2.resultValue = fx(*crit - th) + "°"; }
        if (!ref.totalInternalReflection && anyUncertainty({in.sigmaN1, in.sigmaN2, in.sigmaTheta1})) {
            const UncertainEstimate thetaEstimate = propagateUncertainty(values, sigmas, [](const std::vector<double>& v) {
                const double q = v[0] * std::sin(v[2] * kDeg) / v[1];
                return std::fabs(q) <= 1.0 ? std::asin(q) / kDeg : std::numeric_limits<double>::quiet_NaN();
            });
            if (thetaEstimate.valid) r2.extraLines.push_back(std::string("σ(θ₂) = ") + num(thetaEstimate.standardUncertainty) + "° (1σ)");
        }
    }
    if (crit && anyUncertainty({in.sigmaN1, in.sigmaN2, in.sigmaTheta1})) {
        const double sign = tir ? 1.0 : -1.0;
        const UncertainEstimate margin = propagateUncertainty(values, sigmas, [sign](const std::vector<double>& v) {
            const double ratio = v[1] / v[0];
            if (ratio < 0.0 || ratio >= 1.0) return std::numeric_limits<double>::quiet_NaN();
            const double critical = std::asin(ratio) / kDeg;
            return sign * (v[2] - critical);
        });
        if (margin.valid) r2.resultValue += std::string(" ± ") + num(margin.standardUncertainty) + "°";
    }
    rep.registers.push_back(r2);

    const std::string n1 = in.name1, n2 = in.name2;
    if (tir)
        rep.notices.push_back({"Valid physical outcome, not an error",
                               std::string("All physical rays remain in ") + ReportSupport::lowercaseAscii(n1) + ". Above θc there is no propagating transmitted ray; the sweep stops at θ₂ = 90° at the critical limit.", false});
    else
        rep.notices.push_back({"Refraction occurs, no TIR",
                               crit ? std::string("θ₁ is below θc = ") + fx(*crit) + std::string("°, so part of the light is transmitted into ") + ReportSupport::lowercaseAscii(n2) + " and part is reflected."
                                    : "TIR requires n₁ > n₂. Going into a denser medium the ray always refracts.", false});
    rep.headline = tir ? std::string("θc = ") + fx(*crit) + "° · TIR" : std::string("θ₂ = ") + fx(std::asin(std::min(1.0, sin2)) / kDeg) + "°";
    if (tir && crit && criticalEstimate.valid && anyUncertainty({in.sigmaN1, in.sigmaN2}))
        rep.headline = std::string("θc = ") + fx(*crit) + std::string("° ± ") + num(criticalEstimate.standardUncertainty) + "° · TIR";
    if (!tir && anyUncertainty({in.sigmaN1, in.sigmaN2, in.sigmaTheta1})) {
        const UncertainEstimate thetaEstimate = propagateUncertainty(values, sigmas, [](const std::vector<double>& v) {
            const double q = v[0] * std::sin(v[2] * kDeg) / v[1];
            return std::fabs(q) <= 1.0 ? std::asin(q) / kDeg : std::numeric_limits<double>::quiet_NaN();
        });
        if (thetaEstimate.valid) rep.headline += std::string(" ± ") + num(thetaEstimate.standardUncertainty) + "°";
    }
    rep.statusText = tir ? "Valid outcome: TIR" : "Valid outcome: refraction";
    rep.retained = retainedRegister({std::string("n₁ = ") + fx(in.n1) + std::string(" · n₂ = ") + fx(in.n2), std::string("θ₁ = ") + NF::fixed(th, 2) + "°"},
                                    "RETAINED OUTCOME", r1.resultValue, {});
    rep.parameters = {{"Mode", "TIR"}, {"n₁", measured(in.n1, in.sigmaN1)}, {"n₂", measured(in.n2, in.sigmaN2)},
                      {"θ₁ (incidence)", measured(th, in.sigmaTheta1, "°")}};
    return rep;
}

} // namespace

DataSeries refractionSweep(const RefractionInput& in) {
    DataSeries s{"refraction_sweep", "Refraction sweep",
                 in.name1 + std::string(" → ") + in.name2 + std::string(" · n₁ = ") + fx(in.n1) + std::string(" · n₂ = ") + fx(in.n2),
                 "sin θ is dimensionless; uncertainty columns are independent 1σ standard uncertainties",
                 {"θ₁ (°)", "θ₂ (°)", "sin θ₁", "sin θ₂", "σ θ₂ (°)", "σ sin θ₁", "σ sin θ₂"}, {}, {}};
    for (int a = 0; a <= 35; a += 5) {
        const std::vector<double> values{in.n1, in.n2, double(a)};
        const std::vector<double> sigmas{in.sigmaN1, in.sigmaN2, in.sigmaTheta1};
        const double sin1 = std::sin(a * kDeg), sin2 = in.n1 * sin1 / in.n2;
        const double th2 = std::fabs(sin2) > 1.0 ? kNaN : std::asin(sin2) / kDeg;
        const auto thetaError = propagateUncertainty(values, sigmas, [](const std::vector<double>& v) {
            const double z = v[0] * std::sin(v[2] * kDeg) / v[1];
            return std::fabs(z) <= 1.0 ? std::asin(z) / kDeg : kNaN;
        });
        const auto sin1Error = propagateUncertainty({double(a)}, {in.sigmaTheta1}, [](const std::vector<double>& v) {
            return std::sin(v[0] * kDeg);
        });
        const auto sin2Error = propagateUncertainty(values, sigmas, [](const std::vector<double>& v) {
            return v[0] * std::sin(v[2] * kDeg) / v[1];
        });
        s.rows.push_back({double(a), th2, sin1, sin2,
                          thetaError.valid ? thetaError.standardUncertainty : kNaN,
                          sin1Error.valid ? sin1Error.standardUncertainty : kNaN,
                          sin2Error.valid ? sin2Error.standardUncertainty : kNaN});
    }
    s.analysis = {{"Input n₁", measured(in.n1, in.sigmaN1)}, {"Input n₂", measured(in.n2, in.sigmaN2)},
                  {"Input σ(θ₁)", num(in.sigmaTheta1) + "° (1σ)"}};
    std::vector<double> xs, ys, ySigmas;
    for (const auto& row : s.rows) if (std::isfinite(row[3])) {
        xs.push_back(row[2]); ys.push_back(row[3]); ySigmas.push_back(row[6]);
    }
    const LinearFit fit = linearFit(xs, ys, ySigmas);
    if (fit.ok) {
        s.analysis.emplace_back("Fit", fit.weighted ? "Weighted least squares (y uncertainties)" : "Ordinary least squares");
        s.analysis.emplace_back("Slope", num(fit.slope));
        s.analysis.emplace_back("Slope standard uncertainty (1σ)", num(fit.slopeUncertainty));
        s.analysis.emplace_back("Intercept", num(fit.intercept));
        s.analysis.emplace_back("Intercept standard uncertainty (1σ)", num(fit.interceptUncertainty));
        s.analysis.emplace_back("R²", num(fit.r2));
        if (fit.weighted) {
            s.analysis.emplace_back("χ²", num(fit.chiSquared));
            if (fit.degreesOfFreedom > 0)
                s.analysis.emplace_back("Reduced χ²", num(fit.reducedChiSquared));
        } else {
            s.analysis.emplace_back("Residual sum of squares", num(fit.chiSquared));
            if (fit.degreesOfFreedom > 0)
                s.analysis.emplace_back("Residual standard error", num(std::sqrt(fit.chiSquared / fit.degreesOfFreedom)));
        }
        s.analysis.emplace_back("Degrees of freedom", std::to_string(fit.degreesOfFreedom));
    }
    return s;
}

DataSeries tirSweep(const RefractionInput& in) {
    DataSeries s{"critical_sweep", "Critical-angle sweep",
                 in.name1 + std::string(" → ") + in.name2 + std::string(" · n₁ = ") + fx(in.n1) + std::string(" · n₂ = ") + fx(in.n2),
                 "θ₂ is empty where TIR occurs; σ columns are 1σ standard uncertainties",
                 {"θ₁ (°)", "θ₂ (°)", "σ θ₂ (°)"}, {}, {}};
    s.analysis = {{"Input n₁", measured(in.n1, in.sigmaN1)}, {"Input n₂", measured(in.n2, in.sigmaN2)},
                  {"Input σ(θ₁)", num(in.sigmaTheta1) + "° (1σ)"}};
    for (int a = 0; a <= 90; a += 5) {
        const std::vector<double> values{in.n1, in.n2, double(a)};
        const std::vector<double> sigmas{in.sigmaN1, in.sigmaN2, in.sigmaTheta1};
        const double sin2 = in.n1 * std::sin(a * kDeg) / in.n2;
        const double theta2 = std::fabs(sin2) > 1.0 ? kNaN : std::asin(sin2) / kDeg;
        const auto sigma = propagateUncertainty(values, sigmas, [](const std::vector<double>& v) {
            const double z = v[0] * std::sin(v[2] * kDeg) / v[1];
            return std::fabs(z) <= 1.0 ? std::asin(z) / kDeg : kNaN;
        });
        s.rows.push_back({double(a), theta2, sigma.valid ? sigma.standardUncertainty : kNaN});
    }
    return s;
}

LinearFit linearFit(const std::vector<double>& x, const std::vector<double>& y,
                    const std::vector<double>& yStandardUncertainties) {
    LinearFit f;
    const std::size_t n = x.size();
    if (n < 2 || y.size() != n) return f;
    for (std::size_t i = 0; i < n; ++i)
        if (!std::isfinite(x[i]) || !std::isfinite(y[i])) return f;

    if (yStandardUncertainties.size() == n) {
        double largestSigma = 0.0;
        bool allValid = true, anyPositive = false;
        for (double sigma : yStandardUncertainties) {
            if (!std::isfinite(sigma) || sigma < 0.0) { allValid = false; break; }
            largestSigma = std::max(largestSigma, sigma);
            anyPositive = anyPositive || sigma > 0.0;
        }
        if (allValid && anyPositive) {
            std::vector<double> positiveSigmas = yStandardUncertainties;
            const double floor = largestSigma * 1e-12;
            for (double& sigma : positiveSigmas) if (sigma == 0.0) sigma = floor;
            const WeightedLinearFit weighted = weightedLinearFit(x, y, positiveSigmas);
            if (weighted.ok) {
                f.slope = weighted.slope;
                f.intercept = weighted.intercept;
                f.r2 = weighted.r2;
                f.slopeUncertainty = weighted.slopeUncertainty;
                f.interceptUncertainty = weighted.interceptUncertainty;
                f.chiSquared = weighted.chiSquared;
                f.reducedChiSquared = weighted.reducedChiSquared;
                f.degreesOfFreedom = weighted.degreesOfFreedom;
                f.weighted = true;
                f.ok = true;
                return f;
            }
        }
    }

    const double count = static_cast<double>(n);
    double sx = 0.0, sy = 0.0, sxx = 0.0, sxy = 0.0, syy = 0.0;
    for (std::size_t i = 0; i < n; ++i) {
        sx += x[i]; sy += y[i]; sxx += x[i] * x[i]; sxy += x[i] * y[i]; syy += y[i] * y[i];
    }
    const double den = count * sxx - sx * sx;
    if (!std::isfinite(den) || den <= std::numeric_limits<double>::epsilon() * count * sxx) return f;
    f.slope = (count * sxy - sx * sy) / den;
    f.intercept = (sy - f.slope * sx) / count;
    const double ssTot = std::max(0.0, syy - sy * sy / count);
    double ssRes = 0.0;
    for (std::size_t i = 0; i < n; ++i) {
        const double residual = y[i] - (f.slope * x[i] + f.intercept);
        ssRes += residual * residual;
    }
    f.r2 = ssTot < 1e-300 ? 1.0 : 1.0 - ssRes / ssTot;
    f.chiSquared = ssRes;
    f.degreesOfFreedom = static_cast<int>(n) - 2;
    if (f.degreesOfFreedom > 0) {
        const double residualVariance = ssRes / f.degreesOfFreedom;
        f.slopeUncertainty = std::sqrt(residualVariance * count / den);
        f.interceptUncertainty = std::sqrt(residualVariance * sxx / den);
    }
    f.ok = std::isfinite(f.slope) && std::isfinite(f.intercept) && std::isfinite(f.r2) &&
           std::isfinite(f.slopeUncertainty) && std::isfinite(f.interceptUncertainty) && std::isfinite(f.chiSquared);
    return f;
}

// ------------------------------------------------------------------------------ lenses & mirrors
Report imaging(const ImagingInput& in, const ReportContext& ctx) {
    std::vector<FieldIssue> issues;
    if (!std::isfinite(in.f) || in.f == 0.0) issues.push_back({FieldIds::focalLength, "Enter f ≠ 0.", "f"});
    if (!std::isfinite(in.s) || in.s <= 0.0) issues.push_back({FieldIds::objectDistance, "Enter dₒ > 0.", "dₒ"});
    if (!std::isfinite(in.h) || in.h <= 0.0) issues.push_back({FieldIds::objectHeight, "Enter hₒ > 0.", "hₒ"});
    validateSigma(issues, FieldIds::sigmaFocalLength, in.sigmaF, "σ(f)");
    validateSigma(issues, FieldIds::sigmaObjectDistance, in.sigmaS, "σ(dₒ)");
    validateSigma(issues, FieldIds::sigmaObjectHeight, in.sigmaH, "σ(hₒ)");
    if (!issues.empty())
        return ReportSupport::pausedReport("E_INPUT_RANGE", issues,
                            {std::string("f = ") + num(in.f) + std::string(" cm   dₒ = ") + num(in.s) + " cm", std::string("hₒ = ") + num(in.h) + " cm", std::string("ACTION: ") + issues.front().message},
                            {std::string("Calculation paused / ") + issues.front().label + " out of range",
                             "Enter a non-zero focal length and positive object distance and height. No new result has been calculated.\n\n"
                             "Diagram, chart and retained results show %RUN%, not the current inputs."}, ctx);

    const auto img = PC::imageFormation(in.s, in.f);
    if (img.atInfinity)
        return ReportSupport::pausedReport("E_FOCAL_PLANE", {{FieldIds::objectDistance, "Object in the focal plane: move dₒ away from f.", "dₒ"}},
                            {std::string("dₒ = f = ") + num(in.s) + " cm", "dᵢ → ∞  (image at infinity)", "m → undefined", "ACTION: MOVE dₒ AWAY FROM f"},
                            {"Guarded case / E_FOCAL_PLANE",
                             std::string("Comparison: dₒ = f = ") + num(in.s) + " cm. Image at infinity; finite dᵢ and m suppressed. Move the object away from the focal plane to calculate a finite image.\n\n"
                             "Diagram, chart and retained results show %RUN%, not the current inputs."}, ctx);

    const double m = img.magnification;
    const std::vector<double> values{in.f, in.s, in.h};
    const std::vector<double> sigmas{in.sigmaF, in.sigmaS, in.sigmaH};
    const auto imageDistanceEstimate = propagateUncertainty({in.f, in.s}, {in.sigmaF, in.sigmaS}, [](const std::vector<double>& v) {
        const double denominator = 1.0 / v[0] - 1.0 / v[1];
        return std::fabs(denominator) > 1e-15 ? 1.0 / denominator : std::numeric_limits<double>::quiet_NaN();
    }, imagingInputsInDomain);
    const auto magnificationEstimate = propagateUncertainty({in.f, in.s}, {in.sigmaF, in.sigmaS}, [](const std::vector<double>& v) {
        const double denominator = 1.0 / v[0] - 1.0 / v[1];
        return std::fabs(denominator) > 1e-15 ? -1.0 / (denominator * v[1]) : std::numeric_limits<double>::quiet_NaN();
    }, imagingInputsInDomain);
    // hₒ is not in the domain test: it is a scale factor, so any finite value is meaningful for it.
    const auto heightEstimate = propagateUncertainty(values, sigmas, [](const std::vector<double>& v) {
        const double denominator = 1.0 / v[0] - 1.0 / v[1];
        return std::fabs(denominator) > 1e-15 ? -v[2] / (denominator * v[1]) : std::numeric_limits<double>::quiet_NaN();
    }, imagingInputsInDomain);
    const bool uncertain = anyUncertainty({in.sigmaF, in.sigmaS, in.sigmaH});
    Report rep;
    LcdRegister r1;
    const std::string fText = in.f < 0 ? std::string("(") + num(in.f) + ")" : num(in.f);
    const std::string sText = num(in.s);
    const std::string invDi = NF::fixed(1.0 / in.f - 1.0 / in.s, 6);
    const std::string hText = num(in.h);
    // Keep the same answer hierarchy in lens and mirror mode: image distance first, then
    // magnification. The focal-plane singularity has already returned as a paused report above.
    r1.title = in.mirrorMode ? "GAUSSIAN MIRROR REGISTER" : "GAUSSIAN LENS REGISTER";
    r1.mode = "OK";
    r1.lines = {"01  Gaussian imaging: 1/f = 1/dₒ + 1/dᵢ   ·   m = −dᵢ/dₒ",
                std::string("02  Substitution:  1/dᵢ = 1/") + fText + std::string(" − 1/") + sText,
                std::string("03  1/dᵢ = ") + invDi + " cm⁻¹",
                std::string("04  dᵢ = (") + invDi + std::string(")⁻¹ = ") + NF::signedFixed(img.imageDistance) + " cm",
                std::string("05  m = −dᵢ/dₒ = −(") + NF::signedFixed(img.imageDistance) + std::string(")/(") + sText + std::string(") = ") + fx(m),
                std::string("06  hᵢ = m × hₒ = ") + fx(m) + std::string(" × ") + hText + std::string(" = ") + fx(m * in.h) + " cm"};
    r1.resultLabel = "IMAGE DISTANCE / cm";
    r1.resultValue = NF::signedFixed(img.imageDistance);
    if (uncertain && imageDistanceEstimate.valid) {
        r1.resultValue += std::string(" ± ") + num(imageDistanceEstimate.standardUncertainty);
        r1.extraLines.push_back(std::string("σ(dᵢ) = ") + num(imageDistanceEstimate.standardUncertainty) + " cm (1σ)");
    }
    rep.registers.push_back(r1);

    LcdRegister r2;
    r2.title = "IMAGE PROPERTIES";
    r2.mode = "OK";
    r2.resultLabel = "MAGNIFICATION · m = -dᵢ/dₒ";
    r2.resultValue = fx(m);
    if (uncertain && magnificationEstimate.valid) {
        r2.resultValue += std::string(" ± ") + num(magnificationEstimate.standardUncertainty);
        r2.extraLines.push_back(std::string("σ(m) = ") + num(magnificationEstimate.standardUncertainty) + " (1σ)");
    }
    r2.lines = {
        std::string("IMAGE: ") + (img.real ? "REAL" : "VIRTUAL"),
        std::string("ORIENTATION: ") + (img.upright ? "UPRIGHT" : "INVERTED"),
        std::string("SIZE: ") + sizeDescription(m),
        std::string("dᵢ sign: ") + (img.imageDistance > 0 ? "positive (real space)" : "negative (virtual space)"),
        std::string("m sign: ") + (m > 0 ? "positive (upright)" : "negative (inverted)")};
    if (uncertain && heightEstimate.valid)
        r2.extraLines.push_back(std::string("σ(hᵢ) = ") + num(heightEstimate.standardUncertainty) + " cm (1σ)");
    rep.registers.push_back(r2);

    const std::string imageOutcome = img.real
        ? (img.upright ? "Real · upright" : "Real · inverted")
        : (img.upright ? "Virtual · upright" : "Virtual · inverted");
    rep.notices.push_back({imageOutcome,
                           "Magnification m: Negative m = Inverted image. Positive m = Upright image. |m| > 1 = Enlarged, |m| < 1 = Diminished.",
                           false});
    if (in.mirrorMode)
        rep.footnote = std::string("P: pole · F: ") + NF::general(in.f, 5) + std::string(" cm · C: ") + NF::general(2 * in.f, 5) + " cm";
    rep.headline = std::string("dᵢ = ") + NF::signedFixed(img.imageDistance) + " cm";
    if (uncertain && imageDistanceEstimate.valid)
        rep.headline += std::string(" ± ") + num(imageDistanceEstimate.standardUncertainty) + " cm";
    rep.statusText = img.real ? "Real image · positive distances" : "Virtual image · negative distances are valid";
    std::string retainedDi = NF::signedFixed(img.imageDistance) + " cm";
    std::vector<std::string> retainedExtra{std::string("m = ") + fx(m) + std::string(" · hᵢ = ") + fx(m * in.h) + " cm"};
    if (uncertain && imageDistanceEstimate.valid) retainedDi += std::string(" ± ") + num(imageDistanceEstimate.standardUncertainty) + " cm";
    if (uncertain && magnificationEstimate.valid)
        retainedExtra.push_back(std::string("σ(m) = ") + num(magnificationEstimate.standardUncertainty) + " (1σ)");
    if (uncertain && heightEstimate.valid)
        retainedExtra.push_back(std::string("σ(hᵢ) = ") + num(heightEstimate.standardUncertainty) + " cm (1σ)");
    rep.retained = retainedRegister({std::string("f = ") + NF::signedFixed(in.f, 2) + std::string(" cm · dₒ = ") + NF::fixed(in.s, 2) + " cm", std::string("hₒ = ") + NF::fixed(in.h, 2) + " cm"},
                                    "RETAINED IMAGE DISTANCE · dᵢ", retainedDi, std::move(retainedExtra));
    rep.parameters = {{"Element", std::string(in.mirrorMode ? "Mirror" : "Thin lens") + (in.f < 0 ? " (diverging / convex)" : " (converging / concave)")},
                      {"f", measured(in.f, in.sigmaF, "cm")}, {"dₒ", measured(in.s, in.sigmaS, "cm")},
                      {"hₒ", measured(in.h, in.sigmaH, "cm")}};
    return rep;
}

DataSeries imagingSweep(const ImagingInput& in) {
    char desc[128];
    std::snprintf(desc, sizeof desc, "f = %s cm · hₒ = %s cm", NF::general(in.f, 5).c_str(), NF::general(in.h, 5).c_str());
    DataSeries s{"imaging_sweep", in.mirrorMode ? "Spherical mirror sweep" : "Thin lens sweep", desc,
                 "negative dᵢ = virtual image; σ columns are independent 1σ uncertainties",
                 {"dₒ (cm)", "dᵢ (cm)", "m", "σ dᵢ (cm)", "σ m"}, {}, {}};
    s.analysis = {{"Input focal length f", measured(in.f, in.sigmaF, "cm")},
                  {"Input object distance dₒ", measured(in.s, in.sigmaS, "cm")},
                  {"Input object height hₒ", measured(in.h, in.sigmaH, "cm")}};
    const double af = std::fabs(in.f);
    for (int k = 0; k < 8; ++k) {
        const double so = af * (1.25 + 0.5 * k);
        const auto img = PC::imageFormation(so, in.f);
        const auto diError = propagateUncertainty({in.f, so}, {in.sigmaF, in.sigmaS}, [](const std::vector<double>& v) {
            const double denominator = 1.0 / v[0] - 1.0 / v[1];
            return std::fabs(denominator) > 1e-15 ? 1.0 / denominator : kNaN;
        }, imagingInputsInDomain);
        const auto mError = propagateUncertainty({in.f, so}, {in.sigmaF, in.sigmaS}, [](const std::vector<double>& v) {
            const double denominator = 1.0 / v[0] - 1.0 / v[1];
            return std::fabs(denominator) > 1e-15 ? -1.0 / (denominator * v[1]) : kNaN;
        }, imagingInputsInDomain);
        s.rows.push_back({so, img.atInfinity ? kNaN : img.imageDistance, img.atInfinity ? kNaN : img.magnification,
                          img.atInfinity || !diError.valid ? kNaN : diError.standardUncertainty,
                          img.atInfinity || !mError.valid ? kNaN : mError.standardUncertainty});
    }
    const auto current = PC::imageFormation(in.s, in.f);
    if (!current.atInfinity) {
        const auto diError = propagateUncertainty({in.f, in.s}, {in.sigmaF, in.sigmaS}, [](const std::vector<double>& v) {
            const double denominator = 1.0 / v[0] - 1.0 / v[1];
            return std::fabs(denominator) > 1e-15 ? 1.0 / denominator : kNaN;
        }, imagingInputsInDomain);
        if (diError.valid) s.analysis.emplace_back("Current image distance dᵢ", measured(current.imageDistance, diError.standardUncertainty, "cm"));
    }
    return s;
}

// ------------------------------------------------------------------------------ prisms
Report prism(const PrismInput& in, const ReportContext& ctx) {
    std::vector<FieldIssue> issues;
    if (!std::isfinite(in.apex) || in.apex <= 0.0 || in.apex >= 180.0) issues.push_back({FieldIds::prismApex, "Enter 0° < A < 180°.", "A"});
    if (!std::isfinite(in.incidence) || in.incidence < 0.0 || in.incidence >= 90.0) issues.push_back({FieldIds::incidenceAngle, "Enter 0° ≤ i₁ < 90°.", "i₁"});
    if (!std::isfinite(in.wavelengthNm) || in.wavelengthNm <= 0.0) issues.push_back({FieldIds::wavelength, "Enter λ > 0 nm.", "λ"});
    if (!std::isfinite(in.nPrism) || in.nPrism <= 0.0) issues.push_back({FieldIds::prismIndex, "Enter n prism > 0.", "n prism"});
    if (!std::isfinite(in.nMedium) || in.nMedium <= 0.0) issues.push_back({FieldIds::surroundingIndex, "Enter n medium > 0.", "n medium"});
    validateSigma(issues, FieldIds::sigmaPrismIndex, in.sigmaNPrism, "σ(n prism)");
    validateSigma(issues, FieldIds::sigmaMediumIndex, in.sigmaNMedium, "σ(n medium)");
    validateSigma(issues, FieldIds::sigmaPrismApex, in.sigmaApex, "σ(A)");
    validateSigma(issues, FieldIds::sigmaPrismIncidence, in.sigmaIncidence, "σ(i₁)");
    validateSigma(issues, FieldIds::sigmaWavelength, in.sigmaWavelengthNm, "σ(λ)");
    if (!issues.empty())
        return ReportSupport::pausedReport("E_INPUT_RANGE", issues,
                            {std::string("A = ") + num(in.apex) + std::string("°   i₁ = ") + num(in.incidence) + "°", std::string("λ = ") + num(in.wavelengthNm) + " nm", std::string("ACTION: ") + issues.front().message},
                            {std::string("Calculation paused / ") + issues.front().label + " out of range",
                             "Apex 0° < A < 180°, incidence 0° ≤ i₁ < 90°, wavelength > 0. No new result has been calculated.\n\n"
                             "Diagram, chart and retained results show %RUN%, not the current inputs."}, ctx);

    const double n = in.nPrism / in.nMedium;
    const double sigmaPrismIndex = std::hypot(in.sigmaNPrism, in.dnPrismDlambda * in.sigmaWavelengthNm);
    const double sigmaMediumIndex = std::hypot(in.sigmaNMedium, in.dnMediumDlambda * in.sigmaWavelengthNm);
    const std::vector<double> prismValues{in.nPrism, in.nMedium, in.apex, in.incidence, in.wavelengthNm};
    const std::vector<double> prismSigmas{in.sigmaNPrism, in.sigmaNMedium, in.sigmaApex, in.sigmaIncidence, in.sigmaWavelengthNm};
    const bool uncertain = anyUncertainty({sigmaPrismIndex, sigmaMediumIndex, in.sigmaApex, in.sigmaIncidence});
    const auto deviationEstimate = propagateUncertainty(prismValues, prismSigmas, [&in](const std::vector<double>& v) {
        const double deltaLambda = v[4] - in.wavelengthNm;
        const double nPrism = v[0] + in.dnPrismDlambda * deltaLambda;
        const double nMedium = v[1] + in.dnMediumDlambda * deltaLambda;
        const auto result = PC::prism(nPrism, nMedium, v[2], v[3]);
        return result.valid && !result.entryTir && !result.exitTir ? result.deviation : kNaN;
    });
    const auto ratioEstimate = propagateUncertainty({in.nPrism, in.nMedium, in.wavelengthNm},
        {in.sigmaNPrism, in.sigmaNMedium, in.sigmaWavelengthNm}, [&in](const std::vector<double>& v) {
            const double deltaLambda = v[2] - in.wavelengthNm;
            const double nPrism = v[0] + in.dnPrismDlambda * deltaLambda;
            const double nMedium = v[1] + in.dnMediumDlambda * deltaLambda;
            return nPrism / nMedium;
        });
    const auto p = PC::prism(in.nPrism, in.nMedium, in.apex, in.incidence);
    const auto dmin = PC::minimumDeviationDeg(in.nPrism, in.nMedium, in.apex);

    Report rep;
    if (p.exitTir || p.entryTir) {
        LcdRegister r;
        r.lines = {std::string("r₁ = ") + fx(p.r1) + "°", std::string("r₂ = A − r₁ = ") + fx(p.r2) + "°", std::string("n sin r₂ = ") + fx(n * std::sin(p.r2 * kDeg)) + " > 1"};
        r.resultLabel = "PHYSICAL OUTCOME";
        r.resultValue = "TIR";
        rep.registers.push_back(r);
        rep.valid = true;                                          // a valid physical outcome, not an input error
        rep.errorCode = "E_EXIT_TIR";
        rep.notices.push_back({"Exit-face validation", "n sin r₂ > 1: the exit ray undergoes TIR. The solver reports no emergent ray rather than an invalid angle.", false});
        rep.headline = "δ = no emergent ray";
        rep.statusText = "Valid outcome: TIR at the exit face";
        rep.retained = retainedRegister({std::string("n = ") + fx(n) + std::string(" · A = ") + NF::fixed(in.apex, 2) + "°", std::string("i₁ = ") + fx(in.incidence) + "°"}, "RETAINED OUTCOME", "TIR", {});
        rep.parameters = {{"Mode", in.dispersion ? "Dispersion" : "Single ray"},
                          {"n (prism / medium)", measured(n, ratioEstimate.valid ? ratioEstimate.standardUncertainty : 0.0)},
                          {"n prism", measured(in.nPrism, sigmaPrismIndex)}, {"n medium", measured(in.nMedium, sigmaMediumIndex)},
                          {"Apex A", measured(in.apex, in.sigmaApex, "°")},
                          {"Incidence i₁", measured(in.incidence, in.sigmaIncidence, "°")},
                          {"Wavelength λ", measured(in.wavelengthNm, in.sigmaWavelengthNm, "nm")}};
        if (uncertain) rep.parameters.emplace_back("Uncertainty convention", "Independent 1σ inputs; wavelength affects n through the preset dispersion model");
        return rep;
    }

    const bool symmetric = std::fabs(p.i1 - p.i2) < 0.005;
    LcdRegister r;
    if (in.dispersion) r.lines.push_back(std::string("λ = ") + NF::general(in.wavelengthNm, 5) + std::string(" nm   n = ") + fx(n));
    r.lines.push_back("01  r₁ = asin(sin i₁ / n)");
    r.lines.push_back(std::string("    = asin(sin ") + fx(in.incidence) + std::string("° / ") + fx(n) + std::string(") = ") + fx(p.r1) + "°");
    r.lines.push_back(std::string("02  r₂ = A − r₁ = ") + fx(in.apex) + std::string("° − ") + fx(p.r1) + std::string("° = ") + fx(p.r2) + "°");
    r.lines.push_back("03  i₂ = asin(n sin r₂)");
    r.lines.push_back(std::string("    = asin(") + fx(n) + std::string(" × sin ") + fx(p.r2) + std::string("°) = ") + fx(p.i2) + "°");
    r.lines.push_back(std::string("04  δ = i₁ + i₂ − A = ") + fx(in.incidence) + std::string("° + ") + fx(p.i2) + std::string("° − ") + fx(in.apex) + std::string("° = ") + fx(p.deviation) + "°");
    r.resultLabel = symmetric ? "MINIMUM DEVIATION · δmin" : "DEVIATION · δ";
    r.resultValue = fx(p.deviation) + "°";
    if (uncertain && deviationEstimate.valid) {
        r.resultValue += std::string(" ± ") + num(deviationEstimate.standardUncertainty) + "°";
        r.extraLines.push_back(std::string("σ(δ) = ") + num(deviationEstimate.standardUncertainty) + "° (1σ)");
    }
    rep.registers.push_back(r);

    if (symmetric)
        rep.notices.push_back({"Symmetry verified", "i₁ = i₂ and r₁ = r₂ = A/2. The ray is at the stationary point of the deviation curve.", false});
    else if (dmin)
        rep.notices.push_back({"Off the minimum", std::string("i₁ ≠ i₂. δmin = ") + fx(*dmin) + std::string("° occurs at i₁ = ") + fx((in.apex + *dmin) / 2.0) + "° (symmetric passage).", false});
    rep.notices.push_back({"Exit-face validation", "If n sin r₂ > 1, the exit ray undergoes TIR. The solver reports no emergent ray rather than an invalid angle.", false});

    if (dmin) {
        const auto nBack = PC::indexFromMinimumDeviation(*dmin, in.apex);
        rep.footnote = std::string("n = sin[(A + δm)/2] / sin(A/2) = ") + fx(nBack.value_or(n));
    }
    rep.headline = std::string(symmetric ? "δmin" : "δ") + std::string(" = ") + fx(p.deviation) + "°";
    if (uncertain && deviationEstimate.valid) rep.headline += std::string(" ± ") + num(deviationEstimate.standardUncertainty) + "°";
    std::vector<std::string> retainedExtra{std::string("i₂ = ") + fx(p.i2) + "°"};
    if (uncertain && deviationEstimate.valid)
        retainedExtra.push_back(std::string("σ(δ) = ") + num(deviationEstimate.standardUncertainty) + "° (1σ)");
    rep.retained = retainedRegister({std::string("n = ") + fx(n) + std::string(" · A = ") + NF::fixed(in.apex, 2) + "°", std::string("i₁ = ") + fx(in.incidence) + "°"},
                                    "RETAINED DEVIATION · δ", r.resultValue, std::move(retainedExtra));
    rep.parameters = {{"Mode", in.dispersion ? "Dispersion" : "Single ray"},
                      {"n (prism / medium)", measured(n, ratioEstimate.valid ? ratioEstimate.standardUncertainty : 0.0)},
                      {"n prism", measured(in.nPrism, sigmaPrismIndex)}, {"n medium", measured(in.nMedium, sigmaMediumIndex)},
                      {"Apex A", measured(in.apex, in.sigmaApex, "°")},
                      {"Incidence i₁", measured(in.incidence, in.sigmaIncidence, "°")},
                      {"Wavelength λ", measured(in.wavelengthNm, in.sigmaWavelengthNm, "nm")}};
    if (uncertain) rep.parameters.emplace_back("Uncertainty convention", "Independent 1σ inputs; wavelength affects n through the preset dispersion model");
    return rep;
}

DataSeries prismSweep(const PrismInput& in) {
    const double sigmaPrismIndex = std::hypot(in.sigmaNPrism, in.dnPrismDlambda * in.sigmaWavelengthNm);
    const double sigmaMediumIndex = std::hypot(in.sigmaNMedium, in.dnMediumDlambda * in.sigmaWavelengthNm);
    DataSeries s{"prism_sweep", "Prism deviation sweep", std::string("n = ") + fx(in.nPrism / in.nMedium) + std::string(" · A = ") + NF::general(in.apex, 5) + "°",
                 "σ columns are independent 1σ standard uncertainties",
                 {"i₁ (°)", "δ (°)", "σ i₁ (°)", "σ δ (°)"}, {}, {}};
    s.analysis = {{"Input n prism", measured(in.nPrism, in.sigmaNPrism)},
                  {"Input n medium", measured(in.nMedium, in.sigmaNMedium)},
                  {"Effective σ(n prism)", num(sigmaPrismIndex)}, {"Effective σ(n medium)", num(sigmaMediumIndex)},
                  {"Input apex A", measured(in.apex, in.sigmaApex, "°")},
                  {"Input incidence i₁", measured(in.incidence, in.sigmaIncidence, "°")},
                  {"Input wavelength λ", measured(in.wavelengthNm, in.sigmaWavelengthNm, "nm")}};
    for (int a = 35; a <= 65; a += 5) {
        const std::vector<double> values{in.nPrism, in.nMedium, in.apex, double(a), in.wavelengthNm};
        const std::vector<double> sigmas{in.sigmaNPrism, in.sigmaNMedium, in.sigmaApex, in.sigmaIncidence, in.sigmaWavelengthNm};
        const auto p = PC::prism(in.nPrism, in.nMedium, in.apex, a);
        const auto deviationError = propagateUncertainty(values, sigmas, [&in](const std::vector<double>& v) {
            const double deltaLambda = v[4] - in.wavelengthNm;
            const double nPrism = v[0] + in.dnPrismDlambda * deltaLambda;
            const double nMedium = v[1] + in.dnMediumDlambda * deltaLambda;
            const auto result = PC::prism(nPrism, nMedium, v[2], v[3]);
            return result.valid && !result.entryTir && !result.exitTir ? result.deviation : kNaN;
        });
        const bool valid = p.valid && !p.exitTir && !p.entryTir;
        s.rows.push_back({double(a), valid ? p.deviation : kNaN, in.sigmaIncidence,
                          valid && deviationError.valid ? deviationError.standardUncertainty : kNaN});
    }
    const auto current = PC::prism(in.nPrism, in.nMedium, in.apex, in.incidence);
    if (current.valid && !current.entryTir && !current.exitTir) {
        const auto deviationError = propagateUncertainty(
            {in.nPrism, in.nMedium, in.apex, in.incidence, in.wavelengthNm},
            {in.sigmaNPrism, in.sigmaNMedium, in.sigmaApex, in.sigmaIncidence, in.sigmaWavelengthNm},
            [&in](const std::vector<double>& v) {
                const double deltaLambda = v[4] - in.wavelengthNm;
                const double nPrism = v[0] + in.dnPrismDlambda * deltaLambda;
                const double nMedium = v[1] + in.dnMediumDlambda * deltaLambda;
                const auto result = PC::prism(nPrism, nMedium, v[2], v[3]);
                return result.valid && !result.entryTir && !result.exitTir ? result.deviation : kNaN;
            });
        if (deviationError.valid) s.analysis.emplace_back("Current deviation δ", measured(current.deviation, deviationError.standardUncertainty, "°"));
    }
    return s;
}

// ------------------------------------------------------------------------------ double slit
SlitMeasurementResult inferDoubleSlitParameter(const SlitInput& in) {
    SlitMeasurementResult result;
    if (!std::isfinite(in.measuredPositionMm) || in.measuredPositionMm <= 0.0 ||
        !std::isfinite(in.sigmaMeasuredPositionMm) || in.sigmaMeasuredPositionMm < 0.0 || in.order <= 0)
        return result;

    const bool inferWavelength = in.inferenceTarget == SlitInferenceTarget::Wavelength;
    const bool inferSeparation = in.inferenceTarget == SlitInferenceTarget::Separation;
    const bool inferScreen = in.inferenceTarget == SlitInferenceTarget::ScreenDistance;
    if (!inferWavelength && !inferSeparation && !inferScreen) return result;

    result.parameter = inferWavelength ? "wavelength λ" : inferSeparation ? "slit separation d" : "screen distance L";
    result.unit = inferWavelength ? "nm" : inferSeparation ? "mm" : "m";
    if (inferWavelength)
        result.formula = in.useExactFormula ? "λ = Δr(yₘ, L, d) / m" : "λ = yₘ d / (mL)";
    else if (inferSeparation)
        result.formula = in.useExactFormula ? "solve Δr(yₘ, L, d) = mλ for d" : "d = mλL / yₘ";
    else
        result.formula = in.useExactFormula ? "solve Δr(yₘ, L, d) = mλ for L" : "L = yₘ d / (mλ)";

    // A target parameter is not a known input; place a finite neutral value in that slot so a
    // blank/cleared disabled field cannot invalidate an otherwise well-defined inference.
    const std::vector<double> values{in.measuredPositionMm,
                                     inferWavelength ? 0.0 : in.wavelengthNm,
                                     inferSeparation ? 0.0 : in.separationMm,
                                     inferScreen ? 0.0 : in.screenM};
    const std::vector<double> sigmas{in.sigmaMeasuredPositionMm,
                                     inferWavelength ? 0.0 : in.sigmaWavelengthNm,
                                     inferSeparation ? 0.0 : in.sigmaSeparationMm,
                                     inferScreen ? 0.0 : in.sigmaScreenM};
    const int order = in.order;
    const bool exact = in.useExactFormula;
    const SlitInferenceTarget target = in.inferenceTarget;
    const auto evaluate = [order, exact, target](const std::vector<double>& v) {
        const double y = v[0] * 1e-3;
        const double lambda = v[1] * 1e-9;
        const double separation = v[2] * 1e-3;
        const double screen = v[3];
        if (!std::isfinite(y) || y <= 0.0) return kNaN;
        if (target != SlitInferenceTarget::Wavelength && (!std::isfinite(lambda) || lambda <= 0.0)) return kNaN;
        if (target != SlitInferenceTarget::Separation && (!std::isfinite(separation) || separation <= 0.0)) return kNaN;
        if (target != SlitInferenceTarget::ScreenDistance && (!std::isfinite(screen) || screen <= 0.0)) return kNaN;

        if (target == SlitInferenceTarget::Wavelength) {
            const double pathDifference = exact
                ? PC::doubleSlitPathDifference(y, screen, separation)
                : separation * y / screen;
            return pathDifference / static_cast<double>(order) * 1e9;
        }
        const double pathDifference = static_cast<double>(order) * lambda;
        if (!exact) {
            if (target == SlitInferenceTarget::Separation)
                return static_cast<double>(order) * v[1] * screen / (v[0] * 1e3);
            return v[0] * v[2] * 1e3 / (static_cast<double>(order) * v[1]);
        }
        const double pathAbs = std::fabs(pathDifference);
        if (!(pathAbs > 0.0) || 2.0 * y <= pathAbs) return kNaN;
        if (target == SlitInferenceTarget::Separation) {
            const double denominator = 4.0 * y * y - pathDifference * pathDifference;
            const double radicand = (4.0 * y * y + 4.0 * screen * screen - pathDifference * pathDifference) / denominator;
            return std::isfinite(radicand) && radicand > 0.0 ? pathAbs * std::sqrt(radicand) * 1e3 : kNaN;
        }
        if (target == SlitInferenceTarget::ScreenDistance) {
            const double hSquared = separation * separation - pathDifference * pathDifference;
            const double ySquared = y * y - 0.25 * pathDifference * pathDifference;
            return hSquared > 0.0 && ySquared > 0.0
                ? std::sqrt(hSquared) / pathAbs * std::sqrt(ySquared) : kNaN;
        }
        return kNaN;
    };
    const auto inDomain = [order, exact, target](const std::vector<double>& v, const std::vector<double>& s) {
        if (v[0] - s[0] <= 0.0) return false;
        if (target != SlitInferenceTarget::Wavelength && v[1] - s[1] <= 0.0) return false;
        if (target != SlitInferenceTarget::Separation && v[2] - s[2] <= 0.0) return false;
        if (target != SlitInferenceTarget::ScreenDistance && v[3] - s[3] <= 0.0) return false;
        if (exact && target == SlitInferenceTarget::Separation) {
            const double maximumPath = static_cast<double>(order) * (v[1] + s[1]) * 1e-9;
            const double minimumY = (v[0] - s[0]) * 1e-3;
            if (maximumPath <= 0.0 || maximumPath >= 2.0 * minimumY) return false;
        }
        if (exact && target == SlitInferenceTarget::ScreenDistance) {
            const double maximumPath = static_cast<double>(order) * (v[1] + s[1]) * 1e-9;
            const double minimumSeparation = (v[2] - s[2]) * 1e-3;
            const double minimumY = (v[0] - s[0]) * 1e-3;
            if (maximumPath <= 0.0 || maximumPath >= minimumSeparation || maximumPath >= 2.0 * minimumY) return false;
        }
        return true;
    };
    const UncertainEstimate estimate = propagateUncertainty(values, sigmas, evaluate, inDomain);
    if (!estimate.valid || !std::isfinite(estimate.value) || estimate.value <= 0.0) return result;
    result.valid = true;
    result.value = estimate.value;
    result.standardUncertainty = estimate.standardUncertainty;
    return result;
}

DataSeries doubleSlitMeasurementSeries(const SlitInput& in, const SlitMeasurementResult& result) {
    const bool inferWavelength = in.inferenceTarget == SlitInferenceTarget::Wavelength;
    const bool inferSeparation = in.inferenceTarget == SlitInferenceTarget::Separation;
    const std::string parameter = inferWavelength ? "λ" : inferSeparation ? "d" : "L";
    const std::string unit = inferWavelength ? "nm" : inferSeparation ? "mm" : "m";
    DataSeries series;
    series.id = "double_slit_measurement";
    series.name = "Young double-slit measurement";
    series.description = "Measured bright-fringe position and inferred " + parameter + "";
    series.note = "y is the measured distance from the central maximum; σ values are independent 1σ standard uncertainties; residual = predicted − measured.";
    series.headers = {"fringe order m", "measured y (mm)", "σ(y) (mm)",
                      "inferred " + parameter + " (" + unit + ")", "σ(" + parameter + ") (" + unit + ")",
                      "predicted y (mm)", "residual (mm)"};
    series.analysis = {{"Inference target", result.parameter}, {"Model", in.useExactFormula ? "Exact finite-screen path difference" : "Small-angle fringe position"},
                       {"Measurement formula", result.formula},
                       {"Measured position yₘ", measured(in.measuredPositionMm, in.sigmaMeasuredPositionMm, "mm")},
                       {"Inferred value", measured(result.value, result.standardUncertainty, unit)}};
    SlitInput effective = in;
    effective.measurementMode = false;
    if (inferWavelength) { effective.wavelengthNm = result.value; effective.sigmaWavelengthNm = 0.0; }
    else if (inferSeparation) { effective.separationMm = result.value; effective.sigmaSeparationMm = 0.0; }
    else { effective.screenM = result.value; effective.sigmaScreenM = 0.0; }
    series.analysis.emplace_back("Wavelength λ", measured(effective.wavelengthNm, effective.sigmaWavelengthNm, "nm"));
    series.analysis.emplace_back("Slit separation d", measured(effective.separationMm, effective.sigmaSeparationMm, "mm"));
    series.analysis.emplace_back("Screen distance L", measured(effective.screenM, effective.sigmaScreenM, "m"));
    series.analysis.emplace_back("Fringe order m", std::to_string(in.order));
    const double lambda = effective.wavelengthNm * 1e-9;
    const double separation = effective.separationMm * 1e-3;
    const double predictedYmm = (effective.useExactFormula
        ? PC::fringePositionExact(effective.order, lambda, effective.screenM, separation)
        : PC::fringePosition(effective.order, lambda, effective.screenM, separation)) * 1e3;
    series.rows.push_back({static_cast<double>(in.order), in.measuredPositionMm, in.sigmaMeasuredPositionMm,
                           result.value, result.standardUncertainty, predictedYmm, predictedYmm - in.measuredPositionMm});
    return series;
}

SlitFringeFit fitDoubleSlitFringeReadings(const std::vector<SlitFringeReading>& readings) {
    SlitFringeFit result;
    if (readings.size() < 2) return result;
    std::vector<double> orders, positions, uncertainties;
    orders.reserve(readings.size());
    positions.reserve(readings.size());
    uncertainties.reserve(readings.size());
    for (const SlitFringeReading& reading : readings) {
        if (reading.order <= 0 || !std::isfinite(reading.positionMm) || reading.positionMm <= 0.0 ||
            !std::isfinite(reading.standardUncertaintyMm) || reading.standardUncertaintyMm < 0.0)
            return result;
        orders.push_back(static_cast<double>(reading.order));
        positions.push_back(reading.positionMm);
        uncertainties.push_back(reading.standardUncertaintyMm);
    }
    const LinearFit fit = linearFit(orders, positions, uncertainties);
    if (!fit.ok || !std::isfinite(fit.slope) || fit.slope <= 0.0 ||
        !std::isfinite(fit.slopeUncertainty) || fit.slopeUncertainty < 0.0 ||
        !std::isfinite(fit.intercept) || !std::isfinite(fit.r2))
        return result;
    result.valid = true;
    result.fringeSpacingMm = fit.slope;
    result.standardUncertaintyMm = fit.slopeUncertainty;
    result.interceptMm = fit.intercept;
    result.rSquared = fit.r2;
    result.weighted = fit.weighted;
    result.degreesOfFreedom = fit.degreesOfFreedom;
    return result;
}

DataSeries doubleSlitMicroscopeSeries(const SlitInput& in, const SlitMeasurementResult& measurement,
                                      const std::vector<SlitFringeReading>& readings,
                                      const SlitFringeFit& fit,
                                      double zeroReferenceReadingMm, double leastCountMm) {
    DataSeries series;
    series.id = "double_slit_microscope";
    series.name = "Young double-slit travelling microscope readings";
    series.description = "Measured fringe positions, microscope stage readings, successive gaps and fitted fringe width";
    series.note = "Position y is the absolute distance from the central maximum. Stage reading = zero reference + y; interval β = gap/Δm.";
    series.headers = {"reading #", "fringe order m", "stage reading (mm)", "position y (mm)",
                      "σ(y) (mm)", "gap from previous (mm)", "order gap Δm", "interval β (mm)"};
    series.analysis = {{"Zero-reference stage reading", measured(zeroReferenceReadingMm, 0.0, "mm")},
                       {"Microscope least count", num(leastCountMm) + " mm"},
                       {"Position model", "yₘ = intercept + βm"},
                       {"Geometry", in.useExactFormula ? "Exact finite-screen fringe positions" : "Small-angle fringe positions"},
                       {"Wavelength λ", measured(in.wavelengthNm, in.sigmaWavelengthNm, "nm")},
                       {"Slit separation d", measured(in.separationMm, in.sigmaSeparationMm, "mm")},
                       {"Screen distance L", measured(in.screenM, in.sigmaScreenM, "m")}};
    if (measurement.valid) {
        series.analysis.emplace_back("Current inferred parameter", measured(measurement.value, measurement.standardUncertainty, measurement.unit));
        series.analysis.emplace_back("Current single-fringe formula", measurement.formula);
        series.analysis.emplace_back("Current measured fringe", "m = " + std::to_string(in.order) + ", yₘ = " + measured(in.measuredPositionMm, in.sigmaMeasuredPositionMm, "mm"));
    }
    const double modelBetaMm = in.separationMm > 0.0
        ? in.wavelengthNm * 1e-9 * in.screenM / (in.separationMm * 1e-3) * 1e3 : kNaN;
    if (std::isfinite(modelBetaMm)) series.analysis.emplace_back("Model β (small angle)", num(modelBetaMm) + " mm");
    if (fit.valid) {
        series.analysis.emplace_back("Fitted β", measured(fit.fringeSpacingMm, fit.standardUncertaintyMm, "mm"));
        series.analysis.emplace_back("Fit intercept", num(fit.interceptMm) + " mm");
        series.analysis.emplace_back("Fit R²", num(fit.rSquared));
        series.analysis.emplace_back("Fit weighting", fit.weighted ? "Weighted least squares" : "Ordinary least squares");
        series.analysis.emplace_back("Fit degrees of freedom", std::to_string(fit.degreesOfFreedom));
    } else {
        series.analysis.emplace_back("Fitted β", "Unavailable: record at least two distinct valid fringe orders");
    }
    series.rows.reserve(readings.size());
    for (std::size_t i = 0; i < readings.size(); ++i) {
        const SlitFringeReading& reading = readings[i];
        const double stageReading = zeroReferenceReadingMm + reading.positionMm;
        double gap = kNaN, orderGap = kNaN, intervalBeta = kNaN;
        if (i > 0) {
            gap = reading.positionMm - readings[i - 1].positionMm;
            orderGap = static_cast<double>(reading.order - readings[i - 1].order);
            if (orderGap != 0.0) intervalBeta = gap / orderGap;
        }
        series.rows.push_back({static_cast<double>(i + 1), static_cast<double>(reading.order), stageReading,
                               reading.positionMm, reading.standardUncertaintyMm, gap, orderGap, intervalBeta});
    }
    return series;
}

Report doubleSlit(const SlitInput& in, const ReportContext& ctx) {
    if (in.measurementMode) {
        std::vector<FieldIssue> measurementIssues;
        if (!std::isfinite(in.measuredPositionMm) || in.measuredPositionMm <= 0.0)
            measurementIssues.push_back({FieldIds::measuredFringePosition, "Enter a measured distance yₘ > 0 mm.", "yₘ"});
        validateSigma(measurementIssues, FieldIds::sigmaMeasuredFringePosition, in.sigmaMeasuredPositionMm, "σ(yₘ)");
        if (in.order <= 0)
            measurementIssues.push_back({FieldIds::order, "Enter a positive fringe order m > 0 for measurement mode.", "m"});
        if (in.inferenceTarget != SlitInferenceTarget::Wavelength) {
            if (!std::isfinite(in.wavelengthNm) || in.wavelengthNm <= 0.0)
                measurementIssues.push_back({FieldIds::wavelength, "Enter a known wavelength λ > 0 nm.", "λ"});
            validateSigma(measurementIssues, FieldIds::sigmaWavelength, in.sigmaWavelengthNm, "σ(λ)");
        }
        if (in.inferenceTarget != SlitInferenceTarget::Separation) {
            if (!std::isfinite(in.separationMm) || in.separationMm <= 0.0)
                measurementIssues.push_back({FieldIds::slitSeparation, "Enter a known slit separation d > 0 mm.", "d"});
            validateSigma(measurementIssues, FieldIds::sigmaSlitSeparation, in.sigmaSeparationMm, "σ(d)");
        }
        if (in.inferenceTarget != SlitInferenceTarget::ScreenDistance) {
            if (!std::isfinite(in.screenM) || in.screenM <= 0.0)
                measurementIssues.push_back({FieldIds::screenDistance, "Enter a known screen distance L > 0 m.", "L"});
            validateSigma(measurementIssues, FieldIds::sigmaScreenDistance, in.sigmaScreenM, "σ(L)");
        }
        if (!measurementIssues.empty()) {
            return ReportSupport::pausedReport("E_MEASUREMENT_INPUT", measurementIssues,
                {"MEASUREMENT / INPUT REQUIRED", measurementIssues.front().message, "ACTION: CORRECT the highlighted measurement input"},
                {"Measurement paused / input out of range", measurementIssues.front().message + "\n\nThe last valid diagram and chart are retained."}, ctx);
        }
        const SlitMeasurementResult measurement = inferDoubleSlitParameter(in);
        if (!measurement.valid) {
            return ReportSupport::pausedReport("E_MEASUREMENT_DOMAIN",
                {{FieldIds::measuredFringePosition, "This measurement/uncertainty range and the known parameters do not define a finite positive inferred value.", "yₘ"}},
                {"MEASUREMENT / NO PHYSICAL SOLUTION", "Check m, yₘ, its 1σ range and the two known parameters.", "ACTION: ENTER a physically consistent measurement"},
                {"Measurement paused / no physical solution", "The selected geometry cannot infer this quantity from the measured fringe, or its 1σ range crosses a physical boundary. Check the measurement, uncertainty, order and known parameters; the last valid diagram and chart are retained."}, ctx);
        }
        SlitInput effective = in;
        effective.measurementMode = false;
        if (in.inferenceTarget == SlitInferenceTarget::Wavelength) { effective.wavelengthNm = measurement.value; effective.sigmaWavelengthNm = 0.0; }
        else if (in.inferenceTarget == SlitInferenceTarget::Separation) { effective.separationMm = measurement.value; effective.sigmaSeparationMm = 0.0; }
        else { effective.screenM = measurement.value; effective.sigmaScreenM = 0.0; }
        Report rep = doubleSlit(effective, ctx);
        if (rep.paused) return rep;

        if (!rep.registers.empty()) {
            LcdRegister& first = rep.registers.front();
            const std::string oldValue = first.resultValue;
            first.resultLabel = "INFERRED " + measurement.parameter + " · MEASUREMENT";
            first.resultValue = NF::fixed(measurement.value, 4) + " " + measurement.unit;
            if (measurement.standardUncertainty > 0.0)
                first.resultValue += " ± " + num(measurement.standardUncertainty) + " " + measurement.unit;
            first.extraLines.push_back("Model fringe spacing β = " + oldValue);
            std::string measuredPosition = NF::fixed(in.measuredPositionMm, 4);
            if (in.sigmaMeasuredPositionMm > 0.0)
                measuredPosition += " ± " + NF::fixed(in.sigmaMeasuredPositionMm, 4);
            first.extraLines.push_back("Measured yₘ = " + measuredPosition + " mm · order m = " + std::to_string(in.order));
            first.extraLines.push_back("Solve: " + measurement.formula);
            if (measurement.standardUncertainty > 0.0)
                first.extraLines.push_back("σ(" + measurement.parameter + ") = " + num(measurement.standardUncertainty) + " " + measurement.unit + " (1σ)");
        }
        if (rep.registers.size() > 1) {
            LcdRegister& second = rep.registers[1];
            const double predictedYmm = (in.useExactFormula
                ? PC::fringePositionExact(in.order, effective.wavelengthNm * 1e-9, effective.screenM, effective.separationMm * 1e-3)
                : PC::fringePosition(in.order, effective.wavelengthNm * 1e-9, effective.screenM, effective.separationMm * 1e-3)) * 1e3;
            second.lines.push_back("Measured yₘ = " + NF::signedFixed(in.measuredPositionMm, 4) + " mm");
            second.lines.push_back("Residual (predicted − measured) = " + NF::signedFixed(predictedYmm - in.measuredPositionMm, 5) + " mm");
        }
        const std::string measurementValue = measured(measurement.value, measurement.standardUncertainty, measurement.unit);
        rep.headline = measurement.parameter + " = " + measurementValue;
        for (auto& parameter : rep.parameters) {
            if ((in.inferenceTarget == SlitInferenceTarget::Wavelength && parameter.first == "Wavelength λ") ||
                (in.inferenceTarget == SlitInferenceTarget::Separation && parameter.first == "Slit separation d") ||
                (in.inferenceTarget == SlitInferenceTarget::ScreenDistance && parameter.first == "Screen distance L"))
                parameter.second = measurementValue;
        }
        rep.parameters.emplace_back("Measured fringe position yₘ", measured(in.measuredPositionMm, in.sigmaMeasuredPositionMm, "mm"));
        rep.parameters.emplace_back("Measurement order m", std::to_string(in.order));
        rep.parameters.emplace_back("Inferred by", measurement.formula);
        if (!rep.notices.empty())
            rep.notices.front().body += " Measurement mode: the measured positive position yₘ at order m was used to infer " + measurement.parameter + " = " + measurementValue + ". The chart overlays the observation on the resulting model.";
        rep.retained.extraLines.push_back("measurement: " + measurement.parameter + " = " + measurementValue);
        return rep;
    }

    std::vector<FieldIssue> issues;
    if (!std::isfinite(in.wavelengthNm) || in.wavelengthNm <= 0.0) issues.push_back({FieldIds::wavelength, "Enter λ > 0 nm.", "λ"});
    if (!std::isfinite(in.separationMm) || in.separationMm <= 0.0) issues.push_back({FieldIds::slitSeparation, "Enter d > 0 mm.", "d"});
    if (!std::isfinite(in.screenM) || in.screenM <= 0.0) issues.push_back({FieldIds::screenDistance, "Enter L > 0 m.", "L"});
    if (!std::isfinite(static_cast<double>(in.order))) issues.push_back({FieldIds::order, "Enter an integer order m.", "m"});
    if (!std::isfinite(in.slitWidthMm) || in.slitWidthMm < 0.0)
        issues.push_back({FieldIds::slitWidth, "Enter a ≥ 0 mm.", "a"});
    if (!std::isfinite(in.intensityRatio) || in.intensityRatio < 0.0)
        issues.push_back({FieldIds::intensityRatio, "Enter a finite intensity ratio ≥ 0.", "I₂/I₁"});
    validateSigma(issues, FieldIds::sigmaWavelength, in.sigmaWavelengthNm, "σ(λ)");
    validateSigma(issues, FieldIds::sigmaSlitSeparation, in.sigmaSeparationMm, "σ(d)");
    validateSigma(issues, FieldIds::sigmaScreenDistance, in.sigmaScreenM, "σ(L)");
    if (issues.empty() &&
        std::fabs(static_cast<double>(in.order) * in.wavelengthNm * 1e-6 / in.separationMm) >= 1.0)
        issues.push_back({FieldIds::order, "This fringe order has no finite screen position: |mλ/d| must be < 1.", "m"});
    if (!issues.empty()) {
        std::vector<std::string> lines;
        for (const auto& i : issues) {
            if (i.field == FieldIds::slitSeparation) { lines.push_back(std::string("d = ") + NF::fixed(in.separationMm, 3) + " mm"); lines.push_back("β = λL / d → UNDEFINED"); }
            else if (i.field == FieldIds::wavelength) lines.push_back(std::string("λ = ") + num(in.wavelengthNm) + " nm");
            else if (i.field == FieldIds::screenDistance) lines.push_back(std::string("L = ") + num(in.screenM) + " m");
            else if (i.field == FieldIds::slitWidth) lines.push_back(std::string("a = ") + num(in.slitWidthMm) + " mm");
            else if (i.field == FieldIds::intensityRatio) lines.push_back(std::string("I₂/I₁ = ") + num(in.intensityRatio));
            else lines.push_back(std::string("m = ") + std::to_string(in.order));
        }
        // Remove the "Enter " prefix and the final period — but only from a message that actually
        // has them; slicing blindly would throw (or mangle the text) if one ever stopped matching.
        const std::string& firstMessage = issues.front().message;
        const std::string cond = firstMessage.size() > 7 && firstMessage.rfind("Enter ", 0) == 0 &&
                                         firstMessage.back() == '.'
                                     ? firstMessage.substr(6, firstMessage.size() - 7)
                                     : firstMessage;
        const std::string action = issues.front().field == FieldIds::slitSeparation ? "d > 0"
            : issues.front().field == FieldIds::order ? "|mλ/d| < 1 (a propagating order)" : cond;
        lines.push_back(std::string("ACTION: ENTER ") + action);
        const std::string label = issues.front().label;
        return ReportSupport::pausedReport("E_INPUT_RANGE", issues, lines,
                            {std::string("Calculation paused / ") + (issues.front().field == FieldIds::slitSeparation ? std::string("d must be > 0") : label + " out of range"),
                             (issues.front().field == FieldIds::slitSeparation ? "Enter a positive slit separation." : "Enter a valid value.") +
                             std::string(" No new result has been calculated.\n\nDiagram, chart and retained results show %RUN%, not the current inputs. "
                                         "Restore ") + label + " or edit the highlighted field to continue."}, ctx);
    }

    const double lam = in.wavelengthNm * 1e-9, d = in.separationMm * 1e-3, L = in.screenM;
    const double slitWidthM = in.slitWidthMm * 1e-3;
    const double beta = PC::fringeSpacing(lam, L, d);
    const double ym = in.useExactFormula ? PC::fringePositionExact(in.order, lam, L, d) : PC::fringePosition(in.order, lam, L, d);
    const double env = in.showEnvelope && slitWidthM > 0.0 ? PC::singleSlitEnvelope(ym, lam, L, slitWidthM) : 1.0;
    const double intensity = PC::relativeIntensityUnequal(ym, lam, L, d, in.intensityRatio) * env;
    const std::vector<double> slitValues{in.wavelengthNm, in.separationMm, in.screenM};
    const std::vector<double> slitSigmas{in.sigmaWavelengthNm, in.sigmaSeparationMm, in.sigmaScreenM};
    const auto betaEstimate = propagateUncertainty(slitValues, slitSigmas, [](const std::vector<double>& v) {
        return (v[0] * 1e-9 * v[2] / (v[1] * 1e-3)) * 1e3; // β in millimetres
    });
    const auto fringeEstimate = propagateUncertainty(slitValues, slitSigmas,
        [order = in.order, exact = in.useExactFormula](const std::vector<double>& v) {
            const double lambda = v[0] * 1e-9, separation = v[1] * 1e-3;
            const double sinTheta = static_cast<double>(order) * lambda / separation;
            if (exact) {
                if (std::fabs(sinTheta) >= 1.0) return std::numeric_limits<double>::quiet_NaN();
                return v[2] * std::tan(std::asin(sinTheta)) * 1e3;
            }
            return static_cast<double>(order) * lambda * v[2] / separation * 1e3;
        });
    const auto intensityEstimate = propagateUncertainty(slitValues, slitSigmas,
        [order = in.order, exact = in.useExactFormula, ratio = in.intensityRatio,
         showEnvelope = in.showEnvelope, slitWidthM](const std::vector<double>& v) {
            const double lambda = v[0] * 1e-9, separation = v[1] * 1e-3, screen = v[2];
            const double y = exact ? PC::fringePositionExact(order, lambda, screen, separation)
                                   : PC::fringePosition(order, lambda, screen, separation);
            if (exact && std::fabs(static_cast<double>(order) * lambda / separation) >= 1.0)
                return std::numeric_limits<double>::quiet_NaN();
            const double envelope = showEnvelope && slitWidthM > 0.0
                ? PC::singleSlitEnvelope(y, lambda, screen, slitWidthM) : 1.0;
            return PC::relativeIntensityUnequal(y, lambda, screen, separation, ratio) * envelope;
        });
    const bool uncertain = anyUncertainty({in.sigmaWavelengthNm, in.sigmaSeparationMm, in.sigmaScreenM});

    Report rep;
    LcdRegister r1;
    r1.lines = {std::string("01  λ = ") + NF::scientific(lam) + " m", std::string("02  d = ") + NF::scientific(d) + " m"};
    r1.lines.push_back("03  β ≈ λL / d (small-angle fringe spacing)");
    r1.lines.push_back(std::string("    β = ") + NF::fixed(beta, 6) + " m");
    r1.resultLabel = "FRINGE SPACING · β";
    r1.resultValue = fx(beta * 1e3) + " mm";
    if (uncertain && betaEstimate.valid) {
        r1.resultValue += std::string(" ± ") + num(betaEstimate.standardUncertainty) + " mm";
        r1.extraLines.push_back(std::string("σ(β) = ") + num(betaEstimate.standardUncertainty) + " mm (1σ)");
    }
    rep.registers.push_back(r1);

    LcdRegister r2;
    r2.title = ordinal(in.order);
    const std::string m = std::to_string(in.order);
    static const char* sub[] = {"₀", "₁", "₂", "₃", "₄", "₅", "₆", "₇", "₈", "₉"};
    const std::string yName = (in.order >= 0 && in.order < 10) ? std::string("y") + sub[in.order] : "y(m)";
    const std::string formula = in.useExactFormula ? "Solve r₂ − r₁ = mλ"
        : yName + " ≈ mβ = mλL/d (small angle)";
    const double actualPathDifference = PC::doubleSlitPathDifference(ym, L, d);
    const double targetPathDifferenceNm = static_cast<double>(in.order) * in.wavelengthNm;
    r2.lines = {std::string("m = ") + m, formula, yName + std::string(" = ") + NF::signedFixed(ym * 1e3) + " mm",
                std::string("Actual Δr = ") + NF::signedFixed(actualPathDifference * 1e9, 1) + " nm",
                std::string("Target mλ = ") + NF::signedFixed(targetPathDifferenceNm, 1) + " nm",
                std::string("I(") + yName + std::string(") / Imax = ") + fx(intensity)};
    if (in.showEnvelope && in.slitWidthMm > 0.0)
        r2.lines.push_back(std::string("Envelope sinc² = ") + fx(env));
    if (in.intensityRatio != 1.0)
        r2.lines.push_back(std::string("Intensity ratio I₂/I₁ = ") + fx(in.intensityRatio) + std::string(" · visibility V = ") + fx(2.0 * std::sqrt(in.intensityRatio) / (1.0 + in.intensityRatio)));
    if (uncertain && fringeEstimate.valid)
        r2.extraLines.push_back(std::string("σ(") + yName + std::string(") = ") + num(fringeEstimate.standardUncertainty) + " mm (1σ)");
    if (uncertain && intensityEstimate.valid)
        r2.extraLines.push_back(std::string("σ(I/Imax) = ") + num(intensityEstimate.standardUncertainty) + " (1σ)");
    rep.registers.push_back(r2);
    std::string assumptions = "Coherent, monochromatic, equal-phase sources. The graph and probe show I/Imax, "
        "normalized to the on-axis constructive maximum Imax = (√I₁ + √I₂)².";
    if (in.intensityRatio == 1.0)
        assumptions += " Equal slit intensities.";
    else
        assumptions += std::string(" Unequal slit intensities I₂/I₁ = ") + fx(in.intensityRatio) + ".";
    if (in.showEnvelope && in.slitWidthMm > 0.0)
        assumptions += std::string(" Finite-width envelope sinc²(π a sinθ / λ) applied with a = ") + NF::fixed(in.slitWidthMm, 3) + " mm.";
    else
        assumptions += " Ideal narrow slits; no diffraction envelope.";
    assumptions += in.useExactFormula
        ? " Selected bright-fringe position solves the exact finite-screen path difference r₂ − r₁ = mλ; β ≈ λL/d remains a far-field estimate."
        : " β ≈ λL/d and yₘ ≈ mβ are far-field, small-angle estimates; the graph and probe intensity use exact path lengths.";
    assumptions += " Entered uncertainties are independent 1σ standard uncertainties.";
    rep.notices.push_back({"Model assumptions", assumptions, false});
    rep.headline = std::string("β = ") + fx(beta * 1e3) + " mm";
    if (uncertain && betaEstimate.valid) rep.headline += std::string(" ± ") + num(betaEstimate.standardUncertainty) + " mm";
    std::vector<std::string> retainedExtra{std::string("m = ") + m + std::string(" · ") + yName + std::string(" = ") + NF::signedFixed(ym * 1e3) + " mm"};
    if (in.showEnvelope && in.slitWidthMm > 0.0)
        retainedExtra.push_back(std::string("envelope = ") + fx(env));
    if (uncertain && fringeEstimate.valid)
        retainedExtra.push_back(std::string("σ(") + yName + std::string(") = ") + num(fringeEstimate.standardUncertainty) + " mm (1σ)");
    rep.retained = retainedRegister({std::string("λ = ") + NF::fixed(in.wavelengthNm, 1) + " nm", std::string("d = ") + NF::fixed(in.separationMm, 3) + std::string(" mm · L = ") + NF::fixed(in.screenM, 3) + " m"},
                                    "RETAINED FRINGE SPACING · β", r1.resultValue, std::move(retainedExtra));
    rep.parameters = {{"Wavelength λ", measured(in.wavelengthNm, in.sigmaWavelengthNm, "nm")},
                      {"Slit separation d", measured(in.separationMm, in.sigmaSeparationMm, "mm")},
                      {"Screen distance L", measured(in.screenM, in.sigmaScreenM, "m")}, {"Fringe order m", m}};
    if (in.showEnvelope && in.slitWidthMm > 0.0)
        rep.parameters.emplace_back("Slit width a", measured(in.slitWidthMm, 0.0, "mm"));
    if (in.intensityRatio != 1.0)
        rep.parameters.emplace_back("Intensity ratio I₂/I₁", measured(in.intensityRatio, 0.0));
    rep.parameters.emplace_back("Formula", in.useExactFormula ? "Exact path difference" : "Small-angle estimate");
    return rep;
}

DataSeries doubleSlitSweep(const SlitInput& in) {
    std::string desc = NF::general(in.wavelengthNm, 5) + std::string(" nm · d = ") + NF::general(in.separationMm, 4) + std::string(" mm · L = ") + NF::general(in.screenM, 5) + " m";
    if (in.showEnvelope && in.slitWidthMm > 0.0)
        desc += std::string(" · envelope a = ") + NF::general(in.slitWidthMm, 3) + " mm";
    if (in.intensityRatio != 1.0)
        desc += std::string(" · I₂/I₁ = ") + NF::general(in.intensityRatio, 3);
    desc += in.useExactFormula ? " · exact finite-path position" : " · small-angle position";
    DataSeries s{"double_slit_sweep", "Double-slit intensity", desc,
                 "exact finite-screen path difference; Imax=(√I₁+√I₂)² on axis; σ(I/Imax) is an independent-input 1σ uncertainty",
                 {"y (mm)", "I / Imax", "σ(I / Imax)"}, {}, {}};
    s.analysis = {{"Input wavelength λ", measured(in.wavelengthNm, in.sigmaWavelengthNm, "nm")},
                  {"Input slit separation d", measured(in.separationMm, in.sigmaSeparationMm, "mm")},
                  {"Input screen distance L", measured(in.screenM, in.sigmaScreenM, "m")}};
    const double lam = in.wavelengthNm * 1e-9, d = in.separationMm * 1e-3, L = in.screenM;
    const double slitWidthM = in.slitWidthMm * 1e-3;
    const std::vector<double> values{in.wavelengthNm, in.separationMm, in.screenM};
    const std::vector<double> sigmas{in.sigmaWavelengthNm, in.sigmaSeparationMm, in.sigmaScreenM};
    const bool physicalInputsValid = std::isfinite(in.wavelengthNm) && in.wavelengthNm > 0.0 &&
        std::isfinite(in.separationMm) && in.separationMm > 0.0 &&
        std::isfinite(in.screenM) && in.screenM > 0.0 &&
        std::isfinite(in.slitWidthMm) && in.slitWidthMm >= 0.0 &&
        std::isfinite(in.intensityRatio) && in.intensityRatio >= 0.0;
    if (!physicalInputsValid) {
        for (int k = -20; k <= 20; ++k) s.rows.push_back({double(k) * 0.5, kNaN, kNaN});
        return s;
    }
    for (int k = -20; k <= 20; ++k) {
        const double y = k * 0.5e-3;
        const double env = in.showEnvelope && slitWidthM > 0.0 ? PC::singleSlitEnvelope(y, lam, L, slitWidthM) : 1.0;
        const double intensity = d > 0 ? PC::relativeIntensityUnequal(y, lam, L, d, in.intensityRatio) * env : kNaN;
        const auto error = propagateUncertainty(values, sigmas,
            [y, slitWidthM, showEnvelope = in.showEnvelope, intensityRatio = in.intensityRatio](const std::vector<double>& v) {
                const double envVal = showEnvelope && slitWidthM > 0.0 ? PC::singleSlitEnvelope(y, v[0] * 1e-9, v[2], slitWidthM) : 1.0;
                return PC::relativeIntensityUnequal(y, v[0] * 1e-9, v[2], v[1] * 1e-3, intensityRatio) * envVal;
            });
        s.rows.push_back({double(k) * 0.5, intensity, std::isfinite(intensity) && error.valid ? error.standardUncertainty : kNaN});
    }
    const double betaMm = PC::fringeSpacing(lam, L, d) * 1e3;
    const auto betaError = propagateUncertainty(values, sigmas, [](const std::vector<double>& v) {
        return v[0] * 1e-9 * v[2] / (v[1] * 1e-3) * 1e3;
    });
    if (betaError.valid) s.analysis.emplace_back("Fringe spacing β", measured(betaMm, betaError.standardUncertainty, "mm"));
    return s;
}

// ------------------------------------------------------------------------------ thick lens
namespace {

Notice info(const std::string& body) { return {"Interpretation", body, false}; }
Notice limit(const std::string& body) { return {"Model limits", body, false}; }

// The Cauchy pairs live in ThickLens::glassFor (ThickLens.cpp), shared with the page chart and canvas.

std::vector<FieldIssue> thickLensInputIssues(const ThickLensInput& in, const TL::Result& result) {
    std::vector<FieldIssue> issues;
    const auto add = [&issues, &result](const char* field, const char* label) {
        issues.push_back({field, result.error, label});
    };
    if (!std::isfinite(in.n) || in.n <= 0.0) add(FieldIds::refractiveIndex, "n");
    if (!std::isfinite(in.nMedium) || in.nMedium <= 0.0) add(FieldIds::surroundingIndex, "n₀");
    if (!std::isfinite(in.thickness) || in.thickness < 0.0) add(FieldIds::thickness, "t");
    if (!std::isfinite(in.diameter) || in.diameter <= 0.0) add("D", "D");
    if (!std::isfinite(in.objectDistance) || in.objectDistance <= 0.0) add("do", "dₒ");
    if (!std::isfinite(in.r1) || std::fabs(in.r1) < TL::kMinimumRadiusCm) add("r1", "R₁");
    if (!std::isfinite(in.r2) || std::fabs(in.r2) < TL::kMinimumRadiusCm) add("r2", "R₂");

    if (issues.empty() && result.error.find("no power") != std::string::npos) {
        add("r1", "R₁");
        add("r2", "R₂");
    } else if (issues.empty() && result.error.find("aperture") != std::string::npos) {
        add("D", "D");
    } else if (issues.empty() && result.error.find("object distance") != std::string::npos) {
        add("do", "dₒ");
    } else if (issues.empty() && (result.error.find("relative refractive index") != std::string::npos ||
                                  result.error.find("power") != std::string::npos)) {
        add(FieldIds::refractiveIndex, "n");
        add(FieldIds::surroundingIndex, "n₀");
    } else if (issues.empty()) {
        // The remaining failures come from derived principal-plane or image values, which depend
        // on thickness and both radii rather than on a single independently invalid field.
        add(FieldIds::thickness, "t");
        add("r1", "R₁");
        add("r2", "R₂");
    }
    return issues;
}

} // namespace

Report thickLens(const ThickLensInput& in, const ReportContext& ctx) {
    ThickLensInput ti;                                          // the physics lives in ThickLens.cpp
    ti.n = in.n; ti.nMedium = in.nMedium; ti.r1 = in.r1; ti.r2 = in.r2;
    ti.thickness = in.thickness; ti.diameter = in.diameter; ti.objectDistance = in.objectDistance;
    const TL::Result a = TL::analyse(ti);
    if (!a.valid)
        return ReportSupport::pausedReport("E_INPUT_RANGE", thickLensInputIssues(in, a),
                            {std::string("n = ") + num(in.n) + std::string("   R₁ = ") + num(in.r1) + " cm", std::string("R₂ = ") + num(in.r2) + std::string(" cm   t = ") + num(in.thickness) + " cm",
                             std::string("ACTION: ") + a.error},
                            {"Calculation paused / element not usable", a.error + "\n\nDiagram, chart and retained results show %RUN%, not the current inputs."}, ctx);

    std::vector<FieldIssue> sigmaIssues;
    validateSigma(sigmaIssues, FieldIds::sigmaThickLensIndex, in.sigmaN, "σ(n)");
    validateSigma(sigmaIssues, FieldIds::sigmaThickLensMedium, in.sigmaNMedium, "σ(n₀)");
    validateSigma(sigmaIssues, FieldIds::sigmaThickLensR1, in.sigmaR1, "σ(R₁)");
    validateSigma(sigmaIssues, FieldIds::sigmaThickLensR2, in.sigmaR2, "σ(R₂)");
    validateSigma(sigmaIssues, FieldIds::sigmaThickLensThickness, in.sigmaThickness, "σ(t)");
    if (!sigmaIssues.empty())
        return ReportSupport::pausedReport("E_INPUT_RANGE", sigmaIssues,
                            {std::string("n = ") + num(in.n) + std::string("   R₁ = ") + num(in.r1) + " cm", std::string("R₂ = ") + num(in.r2) + std::string(" cm   t = ") + num(in.thickness) + " cm",
                             std::string("ACTION: ") + sigmaIssues.front().message},
                            {"Calculation paused / uncertainty out of range", sigmaIssues.front().message + "\n\nDiagram, chart and retained results show %RUN%, not the current inputs."}, ctx);

    // σ(f) from the five inputs f actually depends on, first-order. The model factors as
    // P = P₁ + P₂ − tP₁P₂/n, f = 1/P: a radius of curvature may not reach 0 (P → ∞) and neither may the
    // thickness, while n and n₀ only have to stay positive. A zero measurement would make the range that
    // the derivative is taken over meaningless, so the predicate checks the whole nominal ± 1σ interval
    // rather than the finite-difference step.
    const auto thickLensInDomain = [](const std::vector<double>& v, const std::vector<double>& s) {
        if (v[0] - s[0] <= 0.0 || v[1] - s[1] <= 0.0) return false;   // n, n₀ must stay positive
        for (int i = 2; i <= 3; ++i)
            if (std::fabs(v[i]) <= s[i]) return false;                 // R₁, R₂ may not reach zero
        if (v[4] - s[4] < 0.0) return false;                           // t may not go negative
        return true;
    };
    const auto focalEstimate = propagateUncertainty({in.n, in.nMedium, in.r1, in.r2, in.thickness},
                                                    {in.sigmaN, in.sigmaNMedium, in.sigmaR1, in.sigmaR2, in.sigmaThickness},
                                                    [](const std::vector<double>& v) {
        const double nn = v[0] / v[1];
        const double p1 = (nn - 1.0) / v[2];
        const double p2 = (1.0 - nn) / v[3];
        const double power = p1 + p2 - v[4] * p1 * p2 / nn;
        return std::fabs(power) > 1e-15 ? 1.0 / power : std::numeric_limits<double>::quiet_NaN();
    }, thickLensInDomain);
    const bool uncertain = anyUncertainty({in.sigmaN, in.sigmaNMedium, in.sigmaR1, in.sigmaR2, in.sigmaThickness});

    Report rep;
    const TL::GlassCurve glass = TL::glassFor(in.n);
    const std::string fText = NF::signedFixed(a.focalLength, 4) + " cm";

    if (in.spectrum) {                                          // ---- third tab: the same lens in three colours
        struct Line { const char* name; double nm; };
        const Line lines[] = {{"Red F", 656.3}, {"Green d", 587.6}, {"Blue C", 486.1}};
        double lo = 1e9, hi = -1e9;
        std::vector<std::string> rows;
        std::string headline;
        for (const Line& line : lines) {
            ThickLensInput s = ti;
            s.n = TL::cauchyIndex(glass.a, glass.b, line.nm);
            const TL::Result r = TL::analyse(s);
            if (!r.valid) continue;
            lo = std::min(lo, r.focalLength); hi = std::max(hi, r.focalLength);
            rows.push_back(std::string(line.name) + std::string(" ") + NF::fixed(line.nm, 1) + std::string(" nm: n = ") + NF::fixed(s.n, 5) +
                           std::string("  f = ") + NF::signedFixed(r.focalLength, 4) + " cm");
            if (headline.empty()) headline = std::string("f(") + NF::fixed(line.nm, 1) + std::string(" nm) = ") + NF::signedFixed(r.focalLength, 4) + " cm";
        }
        const double spread = hi - lo;
        LcdRegister r1;
        r1.title = std::string("CAUCHY / ") + std::string(glass.name);
        r1.mode = "OK";
        r1.lines = {"n(λ) = A + B/λ²", std::string("A = ") + NF::fixed(glass.a, 4) + std::string("   B = ") + NF::fixed(glass.b, 4)};
        r1.lines.insert(r1.lines.end(), rows.begin(), rows.end());
        r1.resultLabel = "FOCAL SPREAD f(red) − f(blue)";
        r1.resultValue = NF::fixed(std::fabs(spread), 4) + " cm";
        LcdRegister r2;
        r2.title = "ABBE NUMBER / DISPERSION";
        const double nD = TL::cauchyIndex(glass.a, glass.b, 587.6);
        const double nF = TL::cauchyIndex(glass.a, glass.b, 486.1), nC = TL::cauchyIndex(glass.a, glass.b, 656.3);
        const double abbe = std::fabs(nF - nC) > 1e-12 ? (nD - 1.0) / (nF - nC) : 0.0;
        r2.lines = {"V_d = (n_d − 1) / (n_F − n_C)", std::string("n_d = ") + NF::fixed(nD, 5) + std::string("   n_F = ") + NF::fixed(nF, 5), std::string("n_C = ") + NF::fixed(nC, 5),
                    "small V = strong dispersion"};
        r2.resultLabel = "ABBE NUMBER Vd";
        r2.resultValue = NF::fixed(abbe, 2);
        rep.registers = {r1, r2};
        rep.notices = {info("Blue light sees a larger index, so it is bent more: the blue focus sits closer to the lens and the image edge is fringed. The spread here is " +
                                      NF::fixed(std::fabs(spread), 4) + std::string(" cm for f ≈ ") + NF::fixed(std::fabs(a.focalLength), 3) + " cm — real crown-glass lenses are far better corrected than that."),
                       limit("Cauchy's two-term law is a fit over the visible range. Achromats pair a crown and a flint element; this screen models one element.")};
        rep.headline = headline.empty() ? "f not defined" : headline;
        rep.retained = retainedRegister({std::string("n = ") + num(in.n) + std::string(" · R₁ = ") + num(in.r1) + std::string(" · R₂ = ") + num(in.r2), std::string("t = ") + num(in.thickness) + " cm"},
                                        "RETAINED FOCAL SPREAD", NF::fixed(std::fabs(spread), 4) + " cm", {std::string("Vd = ") + NF::fixed(abbe, 2)});
        rep.parameters = {{"n", num(in.n)}, {"R₁", num(in.r1) + " cm"}, {"R₂", num(in.r2) + " cm"}, {"t", num(in.thickness) + " cm"}, {"mode", "spectrum"}};
        return rep;
    }

    LcdRegister r1;
    r1.title = "THICK-LENS POWER / SI";
    // The printed formula is the in-air form; immersed (n₀ ≠ 1) the same law runs on n_rel = n/n₀.
    const std::string powerFormula = in.nMedium == 1.0
        ? std::string("P = (n−1)(1/R₁ − 1/R₂) + (n−1)² t /(n R₁R₂)")
        : std::string("P = (n_rel−1)(1/R₁ − 1/R₂) + (n_rel−1)² t /(n_rel R₁R₂),  n_rel = n/n₀ = ") + NF::fixed(in.n / in.nMedium, 4);
    r1.lines = {powerFormula,
                std::string("P = ") + NF::fixed(a.power, 6) + " cm⁻¹", std::string("f = 1/P = ") + fText,
                std::string("ELEMENT: ") + a.element, std::string("BFL = ") + NF::signedFixed(a.backFocal, 4) + std::string(" cm   FFL = ") + NF::signedFixed(-a.frontFocal, 4) + " cm"};
    r1.resultLabel = "THICK-LENS FOCAL LENGTH · f";
    r1.resultValue = fText;
    if (uncertain && focalEstimate.valid) {
        r1.extraLines.push_back(std::string("σ(f) = ") + num(focalEstimate.standardUncertainty) + " cm (1σ)");
        r1.resultValue += std::string(" ± ") + num(focalEstimate.standardUncertainty) + " cm";
    }
    LcdRegister r2;
    r2.title = "PRINCIPAL PLANES / cm";
    r2.lines = {std::string("V₁H₁ = ") + NF::signedFixed(a.h1, 4) + std::string("   V₂H₂ = ") + NF::signedFixed(a.h2, 4),
                std::string("dₒ from H₁ = ") + NF::signedFixed(a.objectFromH1, 4),
                a.atInfinity ? std::string("dᵢ = ∞ (object in the focal plane)") : std::string("dᵢ from H₂ = ") + NF::signedFixed(a.imageFromH2, 4) + " cm",
                a.atInfinity ? std::string("m = undefined") : std::string("m = −dᵢ/dₒ = ") + NF::signedFixed(a.magnification, 4),
                std::string("IMAGE: ") + (a.real ? "REAL" : "VIRTUAL") + (a.atInfinity ? "" : std::string(a.upright ? " · UPRIGHT" : " · INVERTED"))};
    r2.resultLabel = "MAGNIFICATION · m";
    r2.resultValue = a.atInfinity ? std::string("—") : NF::signedFixed(a.magnification, 4);
    rep.registers = {r1, r2};

    const std::string saSign = a.longitudinalSa < 0 ? std::string("marginal rays cross ") + NF::fixed(std::fabs(a.longitudinalSa), 4) + " cm in front of the paraxial focus"
                                                    : std::string("marginal rays cross ") + NF::fixed(a.longitudinalSa, 4) + " cm behind the paraxial focus";
    rep.notices = {info(std::string("The principal planes are imaginary surfaces inside the glass, ") + NF::signedFixed(a.h1, 3) +
                                  std::string(" cm / ") + NF::signedFixed(a.h2, 3) + " cm from the vertices: all distances are measured from them, which is why the thick lens does not obey the thin-lens equation from the vertices. Spherical aberration (third order, D = " +
                                  num(in.diameter) + std::string(" cm): ") + a.saClass + std::string(" — ") + saSign + "."),
                   limit(std::string("Paraxial power and third-order aberration only: no coma, astigmatism or field curvature. The aberration assumes the stop at the lens and an object at infinity; the aperture is ") + num(in.diameter) + " cm.")};
    rep.headline = a.atInfinity ? "dᵢ → ∞" : std::string("dᵢ = ") + NF::signedFixed(a.imageFromH2, 4) + " cm";
    if (!a.atInfinity && uncertain && focalEstimate.valid)
        rep.headline += std::string(" (f = ") + NF::signedFixed(a.focalLength, 4) + std::string(" ± ") + num(focalEstimate.standardUncertainty) + " cm)";
    rep.footnote = std::string("H₁: front principal plane · H₂: rear · BFL ") + NF::signedFixed(a.backFocal, 3) + std::string(" cm · f/# ") + NF::fixed(a.fNumber, 2);
    rep.statusText = a.converging ? (a.saClass == "NEGLIGIBLE" ? "Well-corrected aperture" : std::string("Converging element · ") + a.saClass) : "Diverging element · virtual focus";
    std::string retainedF = fText;
    std::vector<std::string> retainedExtra{std::string("ΔSA = ") + NF::signedFixed(a.longitudinalSa, 4) + std::string(" cm · ") + a.saClass};
    if (uncertain && focalEstimate.valid) {
        retainedF += std::string(" ± ") + num(focalEstimate.standardUncertainty) + " cm";
        retainedExtra.push_back(std::string("σ(f) = ") + num(focalEstimate.standardUncertainty) + " cm (1σ)");
    }
    rep.retained = retainedRegister({std::string("n = ") + num(in.n) + std::string(" · R₁ = ") + num(in.r1) + std::string(" cm · R₂ = ") + num(in.r2) + " cm", std::string("t = ") + num(in.thickness) + std::string(" cm · D = ") + num(in.diameter) + " cm"},
                                    "RETAINED THICK-LENS FOCAL LENGTH", retainedF, std::move(retainedExtra));
    rep.parameters = {{"Element", a.element}, {"n", measured(in.n, in.sigmaN, "")}, {"R₁", measured(in.r1, in.sigmaR1, "cm")}, {"R₂", measured(in.r2, in.sigmaR2, "cm")},
                      {"t", measured(in.thickness, in.sigmaThickness, "cm")}, {"D", num(in.diameter) + " cm"}, {"dₒ", num(in.objectDistance) + " cm"}};
    return rep;
}

DataSeries thickLensSweep(const ThickLensInput& in) {
    ThickLensInput ti;
    ti.n = in.n; ti.nMedium = in.nMedium; ti.r1 = in.r1; ti.r2 = in.r2;
    ti.thickness = in.thickness; ti.diameter = in.diameter; ti.objectDistance = in.objectDistance;
    DataSeries s{"thick_lens_sweep", "Thick-lens sweep",
                 std::string("n = ") + num(in.n) + std::string(" · R₁ = ") + num(in.r1) + std::string(" cm · R₂ = ") + num(in.r2) + std::string(" cm · t = ") + num(in.thickness) + " cm",
                 "dᵢ measured from the rear principal plane H₂", {"dₒ (cm)", "dᵢ (cm)", "m"}, {}};
    for (const auto& [dObj, dImg] : TL::imageCurve(ti, 12)) {
        const TL::Result r = TL::analyse([&] { ThickLensInput c = ti; c.objectDistance = dObj; return c; }());
        s.rows.push_back({dObj, dImg, r.valid ? r.magnification : kNaN});
    }
    return s;
}

} // namespace phy104::ExperimentReports
