#include "WaveExperiments.h"
#include "FieldIds.h"
#include "NumberFormat.h"
#include "ReportSupport.h"
#include "Spectrum.h"
#include "Uncertainty.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <limits>
#include <numbers>
#include <utility>

namespace phy104::WaveExperiments {
namespace NF = NumberFormat;
namespace {

constexpr double kDeg = std::numbers::pi / 180.0;
using ReportSupport::fx;
using ReportSupport::num;
/// A value shown in a paused report: "non-finite" reads better than "nan" or "inf".
std::string describe(double v) { return std::isfinite(v) ? num(v) : std::string("non-finite"); }
std::string describeFixed(double v, int decimals) { return std::isfinite(v) ? NF::fixed(v, decimals) : std::string("non-finite"); }
std::string sub(int i) {
    static const char* d[] = {"₀", "₁", "₂", "₃", "₄", "₅", "₆", "₇", "₈", "₉"};
    if (i >= 0 && i < 10) return d[i];
    std::string result{"("};
    result += std::to_string(i);
    result += ')';
    return result;
}
/// The angle symbol of an order: "θ₊₁", "θ₋₂", "θ₀" — the sign keeps the two first orders apart.
std::string orderSymbol(int k) { return std::string("θ") + (k > 0 ? "₊" : k < 0 ? "₋" : "") + sub(std::abs(k)); }
/// A number inside a formula, with a typographic minus: "-30" -> "−30" (results keep the plain "-").
std::string term(double v) { std::string text = num(v); if (!text.empty() && text[0] == '-') text.replace(0, 1, "−"); return text; }
/// Order with an explicit sign: "+1", "-1", "0".
std::string signedOrder(int k) { return (k > 0 ? "+" : "") + std::to_string(k); }
/// Angle with an explicit sign, except for 0.00 itself: "+17.46", "-53.13", "0.00".
std::string signedAngle(double degrees, int decimals = 2) {
    std::string text = NF::signedFixed(degrees, decimals);
    if (text[0] == '+' && text.find_first_not_of("+0.") == std::string::npos) text.erase(0, 1);
    return text;
}
bool isInteger(double v) { return std::fabs(v - std::round(v)) < 1e-9; }

std::size_t brightFringeCountInsideCentralEnvelope(double separationToWidth) {
    const double nearestOrder = std::round(separationToWidth);
    const double tolerance = 1e-9 * std::max(1.0, std::fabs(separationToWidth));
    const bool boundaryOrder = std::fabs(separationToWidth - nearestOrder) <= tolerance;
    const double highestOrder = std::max(0.0, boundaryOrder ? nearestOrder - 1.0 : std::floor(separationToWidth));
    // Keep pathological but finite input values from overflowing the integer count.
    const auto orderCount = static_cast<std::size_t>(std::min(highestOrder, 1.0e12));
    return 2 * orderCount + 1;
}

using ReportSupport::anyUncertainty;
using ReportSupport::validateSigma;

/// The five thin-film uncertainties, listed in the report's parameter block when any of them is non-zero.
/// Kept beside the report so the export and the on-screen card read the same set of names.
void appendFilmSigmas(std::vector<std::pair<std::string, std::string>>& parameters, const ThinFilmInput& in) {
    parameters.emplace_back("σ(λ)", num(in.sigmaLambdaNm) + " nm");
    parameters.emplace_back("σ(n)", num(in.sigmaN));
    parameters.emplace_back("σ(n₂)", num(in.sigmaN2));
    parameters.emplace_back("σ(t)", num(in.sigmaThicknessNm) + " nm");
    parameters.emplace_back("σ(θ)", num(in.sigmaThetaDeg) + "°");
}

LcdRegister retained(std::vector<std::string> lines, const std::string& label, const std::string& value) {
    LcdRegister r;
    r.title = "LAST VALID";
    r.lines = std::move(lines);
    r.resultLabel = label;
    r.resultValue = value;
    return r;
}

/// Invalid input: nothing is calculated, the last valid result stays on screen (same pattern as the first four screens).
ModelReport paused(const std::string& title, std::vector<FieldIssue> issues, std::vector<std::string> lines,
                   const std::string& guardBody, const ReportContext& ctx) {
    ModelReport report;
    report.report = ReportSupport::pausedReport("E_INPUT_RANGE", std::move(issues), std::move(lines),
                                                {std::string("Calculation paused / ") + title, guardBody, true}, ctx);
    return report;
}

Notice interpretation(const std::string& body) { return {"Interpretation", body, false}; }
Notice guard(const std::string& body) { return {"Input guard", body, false}; }

} // namespace

// ================================================================================ Newton's rings
bool newtonRingRadiusMm(const NewtonInput& in, double phaseOrder, double& radiusMm) {
    radiusMm = 0.0;
    if (!std::isfinite(in.lambdaNm) || in.lambdaNm <= 0.0 ||
        !std::isfinite(in.radiusM) || in.radiusM <= 0.0 ||
        !std::isfinite(in.n) || in.n <= 0.0 ||
        !std::isfinite(in.centralGapNm) || in.centralGapNm < 0.0 ||
        !std::isfinite(phaseOrder) || phaseOrder < 0.0)
        return false;

    const double lambdaM = in.lambdaNm * 1e-9;
    const double centralGapM = in.centralGapNm * 1e-9;
    const double ringThicknessM = phaseOrder * lambdaM / (2.0 * in.n);
    if (!std::isfinite(lambdaM) || !std::isfinite(centralGapM) || !std::isfinite(ringThicknessM))
        return false;

    const double remainingThicknessM = ringThicknessM - centralGapM;
    const double tolerance = 16.0 * std::numeric_limits<double>::epsilon() *
                             std::max(std::fabs(ringThicknessM), std::fabs(centralGapM));
    if (remainingThicknessM < -tolerance) return false;

    const double radiusSquaredM2 = 2.0 * in.radiusM * std::max(0.0, remainingThicknessM);
    if (!std::isfinite(radiusSquaredM2) || radiusSquaredM2 < 0.0) return false;
    radiusMm = std::sqrt(radiusSquaredM2) * 1e3;
    if (!std::isfinite(radiusMm)) {
        radiusMm = 0.0;
        return false;
    }
    return true;
}

std::vector<NewtonRingSample> newtonRingPattern(const NewtonInput& in) {
    return newtonRingPattern(in, 13);
}

std::vector<NewtonRingSample> newtonRingPattern(const NewtonInput& in, int sampleCount) {
    if (!std::isfinite(in.order) || in.order < 0.0 || in.order > 1.0e9 || !isInteger(in.order))
        return {};
    const int count = std::clamp(sampleCount, 0, 1024);
    if (count == 0) return {};
    constexpr int maxOrder = 1'000'000'000;
    const int selectedOrder = static_cast<int>(std::lround(in.order));
    const int firstOrder = std::clamp(selectedOrder - count / 2, 0, maxOrder - count + 1);
    return newtonRingPattern(in, firstOrder, count);
}

std::vector<NewtonRingSample> newtonRingPattern(const NewtonInput& in, int firstDarkOrder, int sampleCount) {
    std::vector<NewtonRingSample> samples;
    if (!std::isfinite(in.lambdaNm) || in.lambdaNm <= 0.0 ||
        !std::isfinite(in.radiusM) || in.radiusM <= 0.0 ||
        !std::isfinite(in.n) || in.n <= 0.0 ||
        !std::isfinite(in.centralGapNm) || in.centralGapNm < 0.0)
        return samples;

    constexpr int maxOrder = 1'000'000'000;
    const int firstOrder = std::clamp(firstDarkOrder, 0, maxOrder);
    const int requestedCount = std::clamp(sampleCount, 0, 1024);
    const int count = std::min(requestedCount, maxOrder - firstOrder + 1);
    samples.reserve(static_cast<std::size_t>(count));
    for (int offset = 0; offset < count; ++offset) {
        const int m = firstOrder + offset;
        const double phaseOrder = static_cast<double>(m) + (in.transmitted ? 0.5 : 0.0);
        double radiusMm = 0.0;
        if (!newtonRingRadiusMm(in, phaseOrder, radiusMm)) continue;
        samples.push_back({m, phaseOrder, radiusMm, 2.0 * radiusMm});
    }
    return samples;
}

ModelReport newtonRings(const NewtonInput& in, const ReportContext& ctx) {
    std::vector<FieldIssue> issues;
    if (!std::isfinite(in.lambdaNm) || in.lambdaNm <= 0) issues.push_back({FieldIds::wavelength, "Enter λ > 0 nm.", "λ"});
    if (!std::isfinite(in.radiusM) || in.radiusM <= 0) issues.push_back({FieldIds::radiusOfCurvature, "Enter R > 0 m.", "R"});
    if (!std::isfinite(in.n) || in.n <= 0) issues.push_back({FieldIds::refractiveIndex, "Enter n > 0.", "n"});
    if (!std::isfinite(in.centralGapNm) || in.centralGapNm < 0)
        issues.push_back({FieldIds::newtonCentralGap, "Enter t₀ ≥ 0 nm.", "t₀"});
    // The upper bound keeps the cast to int below defined (lround of 1e300 is not).
    if (in.order < 0 || in.order > 1.0e9 || !isInteger(in.order)) issues.push_back({FieldIds::order, "Enter an integer m ≥ 0.", "m"});
    validateSigma(issues, FieldIds::sigmaNewtonLambda, in.sigmaLambdaNm, "σ(λ)");
    validateSigma(issues, FieldIds::sigmaNewtonRadius, in.sigmaRadiusM, "σ(R)");
    validateSigma(issues, FieldIds::sigmaNewtonIndex, in.sigmaN, "σ(n)");
    const std::string guardText = "Require λ, R, n > 0, t₀ ≥ 0 and integer m ≥ 0. Assume normal incidence. At radius r the film thickness is t₀ + r²/(2R); a selected dark ring exists only when t₀ ≤ m′λ/(2n), and the approximation requires r ≪ R.";
    if (!issues.empty())
        return paused(issues.front().label + " out of range", issues,
                      {std::string("λ = ") + describe(in.lambdaNm) + std::string(" nm   R = ") + describe(in.radiusM) + " m",
                       std::string("n = ") + describe(in.n) + "   m = " + describe(in.order),
                       std::string("t₀ = ") + describe(in.centralGapNm) + " nm",
                       std::string("ACTION: ") + issues.front().message},
                      guardText + "\n\nDiagram, chart and retained results show the last valid run.", ctx);

    const int m = static_cast<int>(std::lround(in.order));
    const double lam = in.lambdaNm * 1e-9;
    const double t0 = in.centralGapNm * 1e-9;
    // Transmission dark rings are half orders; the central gap shifts either mode by the same 2Rt₀ term.
    const double order = in.transmitted ? m + 0.5 : double(m);
    const double ringThickness = order * lam / (2 * in.n);
    const double remainingThickness = ringThickness - t0;
    const double thicknessTolerance = 16.0 * std::numeric_limits<double>::epsilon() *
                                     std::max(std::fabs(ringThickness), std::fabs(t0));
    if (remainingThickness < -thicknessTolerance) {
        issues.push_back({FieldIds::newtonCentralGap,
                          "The selected dark ring lies inside the central gap; reduce t₀ or choose a higher order.", "t₀"});
        return paused("Selected dark ring does not exist at this central gap", issues,
                      {std::string("m = ") + std::to_string(m) + (in.transmitted ? " + ½ (transmitted)" : " (reflected)"),
                       std::string("t₀ = ") + num(in.centralGapNm) + " nm",
                       std::string("Required ring thickness = ") + num(ringThickness * 1e9) + " nm",
                       std::string("ACTION: ") + issues.front().message},
                      guardText + "\n\nThe lens diagram still follows the current central gap; choose an order with a real ring radius to update the calculation.", ctx);
    }

    double radiusMm = 0.0;
    const bool radiusComputed = newtonRingRadiusMm(in, order, radiusMm);
    // The core report and both Newton views share this one radius calculation. Overflow is
    // handled by the existing r > R guard below, just as it was when r² was computed inline.
    const double r = radiusComputed ? radiusMm * 1e-3 : std::numeric_limits<double>::infinity();
    const double r2 = r * r;

    // --- Geometry constraint: r must be ≪ R (thin-film / small-angle approximation) ---
    const bool rExceedsR = r > in.radiusM;
    if (rExceedsR) {
        issues.push_back({FieldIds::radiusOfCurvature, "Ring radius r exceeds R: small-angle approximation breaks down.", "R"});
        const std::string guardText2 = std::string("The computed ring radius r = ") + fx(r * 1e3) + std::string(" mm exceeds R = ") + num(in.radiusM) + " m. The relation t(r) = t₀ + r²/(2R) is only valid for r ≪ R. Reduce m, λ, or increase R.";
        return paused("Ring radius exceeds lens curvature", issues,
                      {std::string("λ = ") + num(in.lambdaNm) + std::string(" nm   R = ") + num(in.radiusM) + " m",
                       std::string("n = ") + num(in.n) + "   m = " + num(in.order),
                       std::string("t₀ = ") + num(in.centralGapNm) + " nm",
                       std::string("r = ") + fx(r * 1e3) + std::string(" mm > R = ") + num(in.radiusM) + " m",
                       "ACTION: Reduce m, increase R, or choose a smaller λ."},
                      guardText2 + "\n\nDiagram, chart and retained results show the last valid run.", ctx);
    }

    const double t = ringThickness;                                  // total film thickness at the selected ring
    const std::string ms = sub(m);
    const std::string orderExpr = in.transmitted ? std::string("(") + std::to_string(m) + " + ½)" : std::to_string(m);

    // Propagate λ, R and n through r = sqrt(R[m′λ/n − 2t₀]); the user-set central gap is treated as exact.
    const bool uncertain = anyUncertainty({in.sigmaLambdaNm, in.sigmaRadiusM, in.sigmaN});
    double sigmaR = 0.0;
    if (uncertain && r > 0.0) {
        const double bracket = order * lam / in.n - 2.0 * t0;
        const double sigmaLambdaM = in.sigmaLambdaNm * 1e-9;
        const double termRadius = bracket * in.sigmaRadiusM;
        const double termLambda = in.radiusM * order * sigmaLambdaM / in.n;
        const double termIndex = in.radiusM * order * lam * in.sigmaN / (in.n * in.n);
        sigmaR = std::sqrt(termRadius * termRadius + termLambda * termLambda + termIndex * termIndex) / (2.0 * r);
    }

    ModelReport out;
    Report& rep = out.report;
    LcdRegister a;
    a.title = in.transmitted ? "TRANSMITTED DARK RING" : "REFLECTED DARK RING";
    a.lines = {std::string("rₘ² = R[") + (in.transmitted ? "(m + ½)" : "m") + "λ/n − 2t₀]",
               std::string(" = ") + orderExpr + std::string(" × ") + num(in.lambdaNm) + std::string("×10⁻⁹ × ") + num(in.radiusM) + std::string(" / ") + num(in.n),
               std::string(" − 2 × ") + num(in.radiusM) + std::string(" × ") + NF::general(in.centralGapNm, 6) + "×10⁻⁹",
               std::string(" = ") + NF::scientific(r2, 4) + " m²",
               std::string("r") + ms + std::string(" = √(") + NF::general(r2 * 1e6, 5) + "×10⁻⁶) m",
               std::string("t₀ = ") + NF::general(in.centralGapNm, 6) + " nm"};
    a.resultLabel = std::string("RADIUS · r") + ms;
    a.resultValue = fx(r * 1e3) + " mm";
    if (uncertain && sigmaR > 0.0) {
        a.resultValue += std::string(" ± ") + fx(sigmaR * 1e3) + " mm";
        a.extraLines.push_back(std::string("σ(r") + ms + std::string(") = ") + fx(sigmaR * 1e3) + " mm (1σ)");
    }
    LcdRegister b;
    b.title = "DIAMETER / FILM THICKNESS";
    const std::string centerLine = in.centralGapNm == 0.0
        ? (in.transmitted ? "m = 0 → bright center, first dark at ½ order" : "m = 0 → r₀ = 0 (dark)")
        : std::string("At r = 0: t = t₀ = ") + NF::general(in.centralGapNm, 6) + " nm";
    b.lines = {std::string("D") + ms + std::string(" = 2r") + ms,
               std::string("t") + ms + std::string(" = t₀ + rₘ²/(2R) = ") + (in.transmitted ? std::string("(m+½)λ/(2n)") : std::string("mλ/(2n)")) + std::string(" = ") + NF::general(t * 1e9, 6) + " nm",
               centerLine};
    b.resultLabel = std::string("DIAMETER · D") + ms;
    b.resultValue = fx(2 * r * 1e3) + " mm";
    rep.registers = {a, b};
    rep.notices = {interpretation(in.transmitted
                       ? "With t₀ = 0, the transmitted center is bright and dark rings lie at half orders. A nonzero central gap shifts the pattern."
                       : "One reflection phase reversal gives a dark center only at t₀ = 0. A nonzero central gap shifts the dark rings and the r²-versus-order line."),
                   guard(guardText)};
    rep.headline = std::string("r") + ms + std::string(" = ") + fx(r * 1e3) + " mm";
    if (uncertain && sigmaR > 0.0) rep.headline += std::string(" ± ") + fx(sigmaR * 1e3) + " mm";
    rep.retained = retained({std::string("λ = ") + NF::fixed(in.lambdaNm, 1) + std::string(" nm · R = ") + NF::fixed(in.radiusM, 4) + " m",
                             std::string("n = ") + NF::fixed(in.n, 4) + std::string(" · m = ") + std::to_string(m),
                             std::string("t₀ = ") + NF::general(in.centralGapNm, 6) + " nm"},
                            std::string("RETAINED RADIUS · r") + ms, a.resultValue);
    rep.parameters = {{"λ", num(in.lambdaNm) + " nm"}, {"R", num(in.radiusM) + " m"}, {"m", std::to_string(m)}, {"n", num(in.n)},
                      {"t₀", num(in.centralGapNm) + " nm"}, {"mode", in.transmitted ? "transmitted" : "reflected"}};
    if (uncertain) {
        rep.parameters.emplace_back("σ(λ)", num(in.sigmaLambdaNm) + " nm");
        rep.parameters.emplace_back("σ(R)", num(in.sigmaRadiusM) + " m");
        rep.parameters.emplace_back("σ(n)", num(in.sigmaN));
    }

    const double slope = lam * in.radiusM / in.n * 1e6;             // mm² per order
    const double gapOffset = 2.0 * in.radiusM * t0 * 1e6;            // mm²; negative y-intercept
    const double orderOffset = in.transmitted ? 0.5 : 0.0;
    ChartData& c = out.chart;
    c.xLabel = "m (order)"; c.yLabel = "rₘ² (mm²)";
    c.xMin = 0; c.xMax = std::max(6.0, std::ceil(in.order));
    c.xTicks = static_cast<int>(c.xMax); c.yTicks = 2; c.xDecimals = 0; c.yDecimals = 1;
    const double zeroRadiusOrder = 2.0 * in.n * t0 / lam - orderOffset;
    const double curveStartOrder = std::max(0.0, zeroRadiusOrder);
    const auto radiusSquaredMm2 = [slope, gapOffset, orderOffset](double orderValue) {
        return std::max(0.0, slope * (orderValue + orderOffset) - gapOffset);
    };
    c.curve = {{curveStartOrder, radiusSquaredMm2(curveStartOrder)},
               {c.xMax, radiusSquaredMm2(c.xMax)}};
    c.marker = {{double(m), r2 * 1e6}};                             // selected reflected integer / transmitted half order
    c.yMin = 0;
    c.yMax = std::max({slope, c.curve.back().second, r2 * 1e6});
    c.legend = std::string("Slope = λR/n = ") + fx(slope) + std::string(" mm²/order   ● m = ") + std::to_string(m) +
               std::string("   · t₀ = ") + NF::general(in.centralGapNm, 6) + " nm";
    return out;
}

// ================================================================================ Michelson interferometer
namespace {
constexpr double kUmToM = 1e-6;
constexpr double kNmToM = 1e-9;
constexpr double kTwoPi = 2.0 * std::numbers::pi;

struct MichelsonState {
    // All calculated lengths are stored in SI. The public input/display structs keep the units
    // shown in the UI (nm and µm) and convert only at their boundaries.
    double displacementM = 0.75e-6;
    double wavelengthM = 632.8e-9;
    double fringeCount = 0.0;
    double pathDifferenceM = 0.0;
    double phaseRad = 0.0;                  // signed, unwrapped phase
    double wrappedPhaseRad = 0.0;
    double wrappedPhaseDeg = 0.0;
    double beamSplitterRatio = 0.5;
    double peakBrightnessFraction = 1.0;    // physical peak relative to incident I₀
    double contrastScale = 1.0;            // arm-overlap visibility, independent of splitter ratio
    double visibility = 1.0;               // overlap visibility after the coherence cutoff
    double measurementTravelM = 0.0;
    double solvedTravelM = 0.0;
    bool lowCoherence = false;
    double intensity = 1.0;                 // normalized to the coherent peak (I/Imax)
};

double michelsonWrappedPhase(double phaseRad) {
    double wrapped = std::fmod(phaseRad, kTwoPi);
    if (wrapped < 0.0) wrapped += kTwoPi;
    // Avoid a floating-point residue just below 2π appearing as 360° in the requested [0, 360°) range.
    if (wrapped >= kTwoPi) wrapped = 0.0;
    return wrapped;
}

bool michelsonLowCoherenceAt(const MichelsonInput& in, double pathDifferenceM) {
    if (!std::isfinite(in.coherenceLengthUm) || in.coherenceLengthUm <= 0.0) return false;
    const double cutoffM = in.coherenceLengthUm * kUmToM;
    // `nextafter` makes the inclusive physical boundary stable against a one-ULP conversion difference.
    return std::fabs(pathDifferenceM) >= std::nextafter(cutoffM, 0.0);
}

double michelsonVisibilityAt(const MichelsonInput& in, double overlapVisibility, double pathDifferenceM) {
    // The supplied source model uses a hard coherence cutoff, not a gradual envelope. At and beyond
    // Lc the phase is unresolved, so equal detector contributions average to one half of the peak.
    if (michelsonLowCoherenceAt(in, pathDifferenceM)) return 0.0;
    return std::clamp(std::isfinite(overlapVisibility) ? overlapVisibility : 0.0, 0.0, 1.0);
}

double michelsonNormalizedIntensity(double visibility, double phaseRad) {
    // I/Imax = (1 + V cos φ)/(1 + V). For ideal overlap (V = 1), this is
    // cos²(φ/2) = cos²(πΔ/λ). V = 0 (the hard coherence cutoff) is the unmodulated 50% level.
    if (!(visibility > 0.0)) return 0.5;
    return (1.0 + visibility * std::cos(phaseRad)) / (1.0 + visibility);
}

MichelsonState resolveMichelsonState(const MichelsonInput& in) {
    MichelsonState state;
    state.displacementM = std::isfinite(in.displacementUm) ? in.displacementUm * kUmToM : 0.0;
    state.wavelengthM = std::isfinite(in.lambdaNm) ? in.lambdaNm * kNmToM : 0.0;
    state.fringeCount = std::isfinite(in.fringeCount) ? in.fringeCount : 0.0;
    state.beamSplitterRatio = std::isfinite(in.beamSplitterRatio)
        ? std::clamp(in.beamSplitterRatio, 0.0, 1.0) : 0.5;

    // The user-specified normalized trace is independent of the splitter ratio. In an ideal symmetric
    // lossless interferometer each return route carries r(1−r)I₀, so the peak is 4r(1−r)I₀ while
    // the normalized fringe contrast remains unity. Imperfect arm overlap is modeled separately.
    const double intrinsicVisibility = std::isfinite(in.visibility)
        ? std::clamp(in.visibility, 0.0, 1.0) : 0.0;
    state.peakBrightnessFraction = 4.0 * state.beamSplitterRatio * (1.0 - state.beamSplitterRatio);
    state.contrastScale = intrinsicVisibility;

    const double requestedAngle = std::isfinite(in.viewAngleDeg) ? in.viewAngleDeg : 0.0;
    const double theta = std::clamp(requestedAngle, -89.999, 89.999) * kDeg;
    const double cosTheta = std::cos(theta);
    const double referenceUm = std::isfinite(in.measurementStartUm) ? in.measurementStartUm : 0.0;
    const double requestedTravelUm = std::isfinite(in.accumulatedTravelUm) && in.accumulatedTravelUm >= 0.0
        ? in.accumulatedTravelUm : 0.0;
    const bool legacyZeroReference = std::fabs(referenceUm) < 1e-12 && !in.measurementReversed &&
                                     requestedTravelUm == 0.0;
    const double measuredTravelM = (requestedTravelUm > 0.0
        ? requestedTravelUm
        : legacyZeroReference ? std::fabs(state.displacementM) / kUmToM : 0.0) * kUmToM;
    state.measurementTravelM = measuredTravelM;
    state.solvedTravelM = measuredTravelM;
    if (in.wavelengthMode) {
        // The display phase follows the signed absolute mirror position. Estimates instead use the
        // counter's accumulated travel from its preset reference, which stays meaningful after reversals.
        if (in.solveFor == 0 && state.fringeCount > 0.0)
            state.wavelengthM = (2.0 * measuredTravelM * cosTheta) / state.fringeCount;
        else if (in.solveFor == 1 && state.wavelengthM > 0.0)
            state.fringeCount = (2.0 * measuredTravelM * cosTheta) / state.wavelengthM;
        else if (in.solveFor == 2 && state.wavelengthM > 0.0 && cosTheta > 0.0)
            state.solvedTravelM = state.fringeCount * state.wavelengthM / (2.0 * cosTheta);
        state.pathDifferenceM = 2.0 * state.displacementM * cosTheta;
    } else {
        const double n = std::isfinite(in.n) && in.n > 0.0 ? in.n : 1.0;
        const double plateIndex = std::isfinite(in.plateIndex) && in.plateIndex > 0.0 ? in.plateIndex : 1.0;
        const double plateThicknessM = std::isfinite(in.plateThicknessUm) ? in.plateThicknessUm * kUmToM : 0.0;
        const double platePathDifferenceM = 2.0 * (plateIndex - 1.0) * plateThicknessM;
        state.pathDifferenceM = 2.0 * n * state.displacementM + platePathDifferenceM;
    }

    if (!std::isfinite(state.pathDifferenceM) || !std::isfinite(state.wavelengthM) || state.wavelengthM <= 0.0) {
        state.visibility = 0.0;               // no defined phase: a uniform field, never NaN
        state.phaseRad = state.wrappedPhaseRad = state.wrappedPhaseDeg = 0.0;
        state.intensity = 1.0;
        state.fringeCount = 0.0;              // fringes per wavelength: not defined without one
        state.lowCoherence = false;
        return state;
    }

    const double phaseCycles = state.pathDifferenceM / state.wavelengthM;
    if (!in.wavelengthMode) {
        state.fringeCount = phaseCycles;
    } else if (in.solveFor == 1) {
        state.fringeCount = (2.0 * measuredTravelM * cosTheta) / state.wavelengthM;
    }
    // For λ and travel estimates N is the counter's accumulated magnitude, not signed phase cycles.
    state.phaseRad = kTwoPi * phaseCycles;
    state.wrappedPhaseRad = michelsonWrappedPhase(state.phaseRad);
    state.wrappedPhaseDeg = state.wrappedPhaseRad / kDeg;
    state.lowCoherence = michelsonLowCoherenceAt(in, state.pathDifferenceM);
    state.visibility = michelsonVisibilityAt(in, state.contrastScale, state.pathDifferenceM);
    state.intensity = std::clamp(michelsonNormalizedIntensity(state.visibility, state.phaseRad), 0.0, 1.0);
    return state;
}
} // namespace

MichelsonDisplayData michelsonDisplayData(const MichelsonInput& in, int fieldResolution, int detectorSamples) {
    const MichelsonState state = resolveMichelsonState(in);
    MichelsonDisplayData display;
    display.displacementUm = state.displacementM / kUmToM;
    display.wavelengthNm = state.wavelengthM / kNmToM;
    display.refractiveIndex = in.wavelengthMode ? 1.0 : (std::isfinite(in.n) && in.n > 0.0 ? in.n : 1.0);
    display.fringeCount = state.fringeCount;
    display.pathDifferenceNm = state.pathDifferenceM / kNmToM;
    display.normalizedIntensity = state.intensity;
    display.visibility = state.visibility;
    display.unwrappedPhaseRad = state.phaseRad;
    display.wrappedPhaseDeg = state.wrappedPhaseDeg;
    display.beamSplitterRatio = state.beamSplitterRatio;
    display.peakBrightnessFraction = state.peakBrightnessFraction;
    display.measurementTravelUm = state.measurementTravelM / kUmToM;
    display.solvedTravelUm = state.solvedTravelM / kUmToM;
    display.lowCoherence = state.lowCoherence;
    display.viewAngleDeg = std::isfinite(in.viewAngleDeg) ? in.viewAngleDeg : 0.0;
    display.tiltMrad = std::isfinite(in.tiltMrad) ? in.tiltMrad : 0.0;
    display.wavelengthMode = in.wavelengthMode;
    display.piezo = in.piezo;
    display.fringes = in.fringes;
    display.fieldResolution = std::clamp(fieldResolution, 8, 512);
    detectorSamples = std::clamp(detectorSamples, 2, 2048);

    const int n = display.fieldResolution;
    display.circularIntensity.reserve(static_cast<std::size_t>(n * n));
    const double basePhase = state.phaseRad;
    const double tiltRad = display.tiltMrad * 1e-3;
    for (int y = 0; y < n; ++y) {
        for (int x = 0; x < n; ++x) {
            const double nx = (x + 0.5 - n / 2.0) / (n / 2.0);
            const double ny = (y + 0.5 - n / 2.0) / (n / 2.0);
            const double r2 = nx * nx + ny * ny;
            if (r2 > 1.0) {
                display.circularIntensity.push_back(-1.0); // outside the circular field
                continue;
            }
            double localPathDifferenceM = state.pathDifferenceM;
            double phase = basePhase;
            if (in.wavelengthMode) {
                const double theta = std::sqrt(r2) * 18.0 * kDeg;
                localPathDifferenceM = 2.0 * state.displacementM * std::cos(theta);
                phase = state.wavelengthM > 0.0 ? kTwoPi * localPathDifferenceM / state.wavelengthM : 0.0;
            } else {
                phase += 18.0 * r2 + 8.0 * tiltRad * nx * n;
                if (state.wavelengthM > 0.0)
                    localPathDifferenceM += (phase - basePhase) * state.wavelengthM / kTwoPi;
            }
            const double localVisibility = michelsonVisibilityAt(in, state.contrastScale, localPathDifferenceM);
            const double intensity = michelsonNormalizedIntensity(localVisibility, phase);
            display.circularIntensity.push_back(std::clamp(intensity, 0.0, 1.0));
        }
    }
    display.detectorIntensity.reserve(static_cast<std::size_t>(detectorSamples));
    for (int i = 0; i < detectorSamples; ++i) {
        const double x = (2.0 * i / (detectorSamples - 1)) - 1.0;
        const double phase = basePhase + (in.wavelengthMode ? 0.0 : 8.0 * tiltRad * x * detectorSamples);
        const double localPathDifferenceM = state.wavelengthM > 0.0
            ? phase * state.wavelengthM / kTwoPi : 0.0;
        const double localVisibility = michelsonVisibilityAt(in, state.contrastScale, localPathDifferenceM);
        display.detectorIntensity.push_back(std::clamp(michelsonNormalizedIntensity(localVisibility, phase), 0.0, 1.0));
    }
    return display;
}

namespace {
/// What the wavelength tab solves for (MichelsonInput::solveFor 0, 1, 2), as the report names it.
const char* const kSolveForNames[] = {"wavelength", "fringe count", "travel from preset start"};

/// Axis decimals for a fringe-zoomed Michelson chart, where the useful span can be nanometres wide.
int michelsonZoomDecimals(double spanUm) {
    if (spanUm >= 1.0) return 1;
    if (spanUm >= 0.1) return 2;
    if (spanUm >= 0.01) return 3;
    if (spanUm >= 0.001) return 4;
    return 5;
}
} // namespace

ModelReport michelson(const MichelsonInput& in, const ReportContext& ctx) {
    if (in.wavelengthMode) {
        std::vector<FieldIssue> issues;
        const bool validTarget = in.solveFor >= 0 && in.solveFor <= 2;
        if (!validTarget) issues.push_back({FieldIds::wavelength, "Choose wavelength, fringe count, or travel from the preset start.", "Solve for"});
        if (!std::isfinite(in.displacementUm) || std::fabs(in.displacementUm) > 5.1)
            issues.push_back({FieldIds::mirrorDisplacement, "Keep the signed mirror position within −5.1 to +5.1 µm.", "d"});
        if (!std::isfinite(in.viewAngleDeg) || std::fabs(in.viewAngleDeg) >= 90.0)
            issues.push_back({FieldIds::michelsonViewAngle, "Enter a viewing angle between −90° and 90°.", "θ"});
        if (!std::isfinite(in.beamSplitterRatio) || in.beamSplitterRatio < 0.0 || in.beamSplitterRatio > 1.0)
            issues.push_back({FieldIds::michelsonBeamSplitterRatio, "Set the beam-splitter power fraction r between 0 and 1.", "R:T"});
        if (!std::isfinite(in.visibility) || in.visibility < 0.0 || in.visibility > 1.0)
            issues.push_back({FieldIds::michelsonVisibility, "Enter 0 ≤ arm-overlap visibility ≤ 1.", "V"});
        if (!std::isfinite(in.coherenceLengthUm) || in.coherenceLengthUm < 0.0)
            issues.push_back({FieldIds::michelsonCoherenceLength, "Coherence length must be ≥ 0 (0 = infinite).", "Lc"});
        if (!std::isfinite(in.measurementStartUm) || std::fabs(in.measurementStartUm) > 5.1)
            issues.push_back({FieldIds::mirrorDisplacement, "The preset reference position must be within the mirror-stage range.", "Reference"});
        if (!std::isfinite(in.accumulatedTravelUm) || in.accumulatedTravelUm < 0.0)
            issues.push_back({FieldIds::michelsonFringeCount, "Accumulated travel must be finite and non-negative.", "Travel"});
        if (in.solveFor == 0 && (!std::isfinite(in.fringeCount) || in.fringeCount <= 0.0))
            issues.push_back({FieldIds::michelsonFringeCount,
                              "N must be greater than zero to infer λ; zero counted fringes do not determine a wavelength.", "N"});
        if (in.solveFor == 0 && (std::fabs(in.measurementStartUm) > 1e-12 || in.measurementReversed))
            issues.push_back({FieldIds::michelsonFringeCount,
                              "Wavelength recovery requires one-way travel from a zero-reference start; reset the Measure λ preset after any reversal.", "N"});
        if (in.solveFor == 0 && in.accumulatedTravelUm <= 0.0 && std::fabs(in.displacementUm) <= 1e-12)
            issues.push_back({FieldIds::mirrorDisplacement,
                              "Move the mirror from the zero-reference start before inferring λ.", "d"});
        if ((in.solveFor == 1 || in.solveFor == 2) && (!std::isfinite(in.lambdaNm) || in.lambdaNm <= 0.0))
            issues.push_back({FieldIds::wavelength, "Enter λ > 0 nm to calculate N or travel.", "λ"});
        if (in.solveFor == 2 && (!std::isfinite(in.fringeCount) || in.fringeCount < 0.0))
            issues.push_back({FieldIds::michelsonFringeCount, "Enter N ≥ 0 to estimate travel from the preset start.", "N"});
        validateSigma(issues, FieldIds::sigmaMichelsonLambda, in.sigmaLambdaNm, "σ(λ)");
        validateSigma(issues, FieldIds::sigmaMichelsonDisplacement, in.sigmaDisplacementUm, "σ(d)");
        validateSigma(issues, FieldIds::sigmaMichelsonFringeCount, in.sigmaFringeCount, "σ(N)");
        if (!issues.empty()) {
            const std::string issueLabel = issues.front().label;
            const std::string issueMessage = issues.front().message;
            return paused(issueLabel + " out of range", std::move(issues),
                          {"Δ = 2d cos θ", "N counts absolute travel from the preset reference",
                           std::string("ACTION: ") + issueMessage},
                          "At normal view in air, one fringe corresponds to λ/2 mirror travel. Wavelength recovery uses λ = 2s/N only for one-way motion from a zero reference; intensity alone cannot reveal direction.", ctx);
        }

        const MichelsonState state = resolveMichelsonState(in);
        const double displacementUm = state.displacementM / kUmToM;
        const double wavelengthNm = state.wavelengthM / kNmToM;
        const double pathDifferenceNm = state.pathDifferenceM / kNmToM;
        const double measuredTravelUm = state.measurementTravelM / kUmToM;
        const double solvedTravelUm = state.solvedTravelM / kUmToM;
        std::vector<FieldIssue> rangeIssues;
        if (!std::isfinite(state.wavelengthM) || state.wavelengthM <= 0.0)
            rangeIssues.push_back({FieldIds::wavelength, "The calculated wavelength must be greater than zero; check travel and N.", "λ"});
        if (!std::isfinite(displacementUm) || std::fabs(displacementUm) > 5.1)
            rangeIssues.push_back({FieldIds::mirrorDisplacement, "The mirror position is outside the ±5.1 µm stage range.", "d"});
        if (!std::isfinite(solvedTravelUm) || solvedTravelUm < 0.0)
            rangeIssues.push_back({FieldIds::michelsonFringeCount, "The calculated travel must be finite and non-negative.", "s"});
        if (!rangeIssues.empty())
            return paused("calculated value out of range", std::move(rangeIssues),
                          {"λ = 2s cos θ/N", "s is accumulated travel from the preset start."},
                          "Wavelength must be positive; the mirror position is limited to ±5.1 µm.", ctx);

        ModelReport out;
        Report& report = out.report;
        LcdRegister primary;
        primary.title = in.solveFor == 0 ? "LASER WAVELENGTH" : in.solveFor == 1 ? "CENTRAL FRINGE COUNT" : "M1 TRAVEL FROM PRESET START";
        primary.mode = in.solveFor == 0 ? "nm" : in.solveFor == 1 ? "fringes" : "µm";
        primary.lines = {"Δ = 2d cos θ · d is signed position from equal path",
                         std::string("Preset start = ") + NF::signedFixed(in.measurementStartUm) + " µm · accumulated travel s = " + fx(measuredTravelUm) + " µm",
                         std::string("N = ") + fx(state.fringeCount) + " counted fringes (fraction retained)",
                         "λ = 2s cos θ / N · at θ = 0°: λ = 2s/N"};
        primary.resultLabel = in.solveFor == 0 ? "CALCULATED LASER WAVELENGTH" : in.solveFor == 1 ? "CALCULATED FRINGE COUNT" : "ESTIMATED TRAVEL FROM PRESET START";
        primary.resultValue = in.solveFor == 0 ? fx(wavelengthNm) + " nm" : in.solveFor == 1 ? fx(state.fringeCount) + " fringes" : fx(solvedTravelUm) + " µm";
        primary.footer.clear();

        const bool wavelengthUncertain = anyUncertainty({in.sigmaLambdaNm, in.sigmaDisplacementUm, in.sigmaFringeCount});
        const double cosTheta = std::cos(in.viewAngleDeg * kDeg);
        if (wavelengthUncertain) {
            const auto lambdaDomain = [](const std::vector<double>& value, const std::vector<double>& sigma) {
                return std::fabs(value[0]) > sigma[0] && value[1] - sigma[1] > 0.0;
            };
            if (in.solveFor == 0) {
                const auto est = propagateUncertainty({state.measurementTravelM, in.fringeCount},
                                                      {in.sigmaDisplacementUm * kUmToM, in.sigmaFringeCount},
                                                      [cosTheta](const std::vector<double>& v) {
                    return 2.0 * v[0] * cosTheta / v[1];
                }, lambdaDomain);
                if (est.valid) {
                    const double sigmaNm = est.standardUncertainty / kNmToM;
                    primary.extraLines.push_back(std::string("σ(λ) = ") + fx(sigmaNm) + " nm (1σ)");
                    primary.resultValue += std::string(" ± ") + fx(sigmaNm) + " nm";
                }
            } else if (in.solveFor == 1) {
                const auto est = propagateUncertainty({state.measurementTravelM, state.wavelengthM},
                                                      {in.sigmaDisplacementUm * kUmToM, in.sigmaLambdaNm * kNmToM},
                                                      [cosTheta](const std::vector<double>& v) {
                    return 2.0 * v[0] * cosTheta / v[1];
                }, lambdaDomain);
                if (est.valid) {
                    primary.extraLines.push_back(std::string("σ(N) = ") + NF::general(est.standardUncertainty, 6) + " fringes (1σ)");
                    primary.resultValue += std::string(" ± ") + NF::general(est.standardUncertainty, 6) + " fringes";
                }
            } else {
                const auto est = propagateUncertainty({in.fringeCount, state.wavelengthM},
                                                      {in.sigmaFringeCount, in.sigmaLambdaNm * kNmToM},
                                                      [cosTheta](const std::vector<double>& v) {
                    return v[0] * v[1] / (2.0 * cosTheta);
                }, [](const std::vector<double>& value, const std::vector<double>& sigma) {
                    return value[0] - sigma[0] >= 0.0 && value[1] - sigma[1] > 0.0;
                });
                if (est.valid) {
                    const double sigmaUm = est.standardUncertainty / kUmToM;
                    primary.extraLines.push_back(std::string("σ(travel from preset start) = ") + fx(sigmaUm) + " µm (1σ)");
                    primary.resultValue += std::string(" ± ") + fx(sigmaUm) + " µm";
                }
            }
        }

        LcdRegister path;
        path.title = "PATH DIFFERENCE · PHASE · INTENSITY";
        path.mode = "nm";
        path.lines = {"Mirror displacement d is not the path difference Δ", "Δ = 2d cos θ · equal path at d = 0",
                      std::string("φunwrapped = 2πΔ/λ = ") + NF::signedFixed(state.phaseRad) + " rad",
                      std::string("φwrapped = ") + NF::fixed(state.wrappedPhaseDeg, 2) + "°  (0° ≤ φ < 360°)",
                      std::string("I/Imax = ") + fx(state.intensity) + " · ideal overlap: cos²(πΔ/λ)",
                      std::string("Overlap visibility V = ") + NF::fixed(state.visibility, 3),
                      std::string("R:T = ") + NF::fixed(state.beamSplitterRatio * 100.0, 1) + ":" + NF::fixed((1.0 - state.beamSplitterRatio) * 100.0, 1) +
                          "% · peak = " + NF::fixed(state.peakBrightnessFraction, 4) + " I₀",
                      "Bright: Δ = mλ · dark: Δ = (m + ½)λ",
                      "One cycle: λ/2 mirror travel · bright↔dark: λ/4 (θ = 0°)",
                      "Intensity alone does not encode motion direction."};
        if (in.coherenceLengthUm > 0.0)
            path.lines.push_back(std::string("Hard coherence cutoff: |Δ| ≥ Lc = ") + num(in.coherenceLengthUm) + " µm → I/Imax = 0.5000");
        else
            path.lines.push_back("Lc = ∞ · no coherence cutoff in this source preset");
        path.resultLabel = "CURRENT OPTICAL PATH DIFFERENCE · Δ";
        path.resultValue = fx(pathDifferenceNm) + " nm";
        path.footer.clear();
        report.registers = {primary, path};
        const std::string output = primary.resultValue;
        report.statusText = state.lowCoherence ? "Low coherence · |Δ| ≥ Lc"
            : in.coherenceLengthUm > 0.0 ? "Coherent · |Δ| < Lc" : "Coherent · Lc = ∞";
        report.notices = {interpretation("The counter accumulates absolute mirror travel from the selected preset start; its fractional fringe count is retained in every estimate. Wavelength recovery is valid only for one-way travel from the zero-reference Measure λ preset. A reversal still adds traveled distance but intensity cannot reveal its direction. One full cycle takes λ/2 mirror travel and bright-to-dark takes λ/4 at normal view."),
                          guard("Air path · Δ = 2d cos θ (Δ = 2d on axis). The splitter ratio changes peak brightness, not normalized fringe visibility. At |Δ| ≥ Lc the model uses a hard 50% intensity cutoff; Lc = 0 denotes infinite coherence.")};
        report.headline = output;
        report.retained = retained({"λ = 2s cos θ/N", std::string("s = ") + fx(measuredTravelUm) + " µm · N = " + fx(state.fringeCount)}, primary.resultLabel, output);
        report.parameters = {{"d (position)", NF::signedFixed(displacementUm) + " µm"},
                             {"start", NF::signedFixed(in.measurementStartUm) + " µm"}, {"travel s", fx(measuredTravelUm) + " µm"},
                             {"N", fx(state.fringeCount)}, {"reversed", in.measurementReversed ? "yes" : "no"},
                             {"λ", fx(wavelengthNm) + " nm"}, {"Δ", fx(pathDifferenceNm) + " nm"},
                             {"φ unwrapped", NF::signedFixed(state.phaseRad) + " rad"},
                             {"φ wrapped", NF::fixed(state.wrappedPhaseDeg, 2) + "°"},
                             {"I/Imax", fx(state.intensity)}, {"R", fx(state.beamSplitterRatio)},
                             {"peak/I₀", fx(state.peakBrightnessFraction)}, {"θ", fx(in.viewAngleDeg) + "°"},
                             {"solveFor", kSolveForNames[in.solveFor]}, {"mode", "wavelength"}};

        ChartData& chart = out.chart;
        chart.xLabel = "M1 mirror displacement d (µm)";
        chart.yLabel = "Central normalized intensity · I/Imax";
        chart.xMin = -5.1; chart.xMax = 5.1; chart.yMin = 0.0; chart.yMax = 1.0;
        if (in.fringeZoom) {
            const double half = 1.25 * wavelengthNm / (2000.0 * cosTheta);
            chart.xMin = displacementUm - half;
            chart.xMax = displacementUm + half;
            chart.xDecimals = michelsonZoomDecimals(chart.xMax - chart.xMin);
        }
        chart.xTicks = 4; chart.yTicks = 2; chart.yDecimals = 1;
        if (!in.fringeZoom) chart.xDecimals = 1;
        chart.curve.reserve(401);
        for (int i = 0; i <= 400; ++i) {
            const double dUm = chart.xMin + (chart.xMax - chart.xMin) * i / 400.0;
            const double pathM = 2.0 * dUm * kUmToM * cosTheta;
            const double phase = state.wavelengthM > 0.0 ? kTwoPi * pathM / state.wavelengthM : 0.0;
            const double visibilityAtD = michelsonVisibilityAt(in, state.contrastScale, pathM);
            chart.curve.emplace_back(dUm, michelsonNormalizedIntensity(visibilityAtD, phase));
        }
        chart.marker = {{displacementUm, state.intensity}};
        chart.markerLabel = std::string("d = ") + fx(displacementUm) + " µm · I/Imax = " + fx(state.intensity);
        chart.legend = "Central intensity · current d";
        return out;
    }

    std::vector<FieldIssue> issues;
    if (!std::isfinite(in.lambdaNm) || in.lambdaNm <= 0.0)
        issues.push_back({FieldIds::wavelength, "Enter λ > 0 nm.", "λ"});
    if (!std::isfinite(in.n) || in.n < 1.0)
        issues.push_back({FieldIds::refractiveIndex, "Enter n ≥ 1.", "n"});
    if (!std::isfinite(in.displacementUm) || in.displacementUm < -5.1 || in.displacementUm > 5.1)
        issues.push_back({FieldIds::mirrorDisplacement, "Keep the movable mirror stage within −5.1 to +5.1 µm.", "d"});
    if (!std::isfinite(in.beamSplitterRatio) || in.beamSplitterRatio < 0.0 || in.beamSplitterRatio > 1.0)
        issues.push_back({FieldIds::michelsonBeamSplitterRatio, "Set the beam-splitter power fraction R between 0 and 1.", "R:T"});
    if (!std::isfinite(in.coherenceLengthUm) || in.coherenceLengthUm < 0.0)
        issues.push_back({FieldIds::michelsonCoherenceLength, "Coherence length must be ≥ 0 (0 = infinite).", "Lc"});
    if (!std::isfinite(in.plateThicknessUm) || in.plateThicknessUm < 0.0)
        issues.push_back({FieldIds::michelsonPlateThickness, "Plate thickness must be ≥ 0.", "t"});
    if (!std::isfinite(in.plateIndex) || in.plateIndex < 1.0)
        issues.push_back({FieldIds::michelsonPlateIndex, "Plate index must be ≥ 1.", "n_plate"});
    // `visibility` is the additional arm-overlap factor. The splitter ratio is logged separately and
    // changes physical peak brightness, not the normalized intensity curve.
    if (!std::isfinite(in.visibility) || in.visibility < 0.0 || in.visibility > 1.0)
        issues.push_back({FieldIds::michelsonVisibility, "Enter 0 ≤ overlap visibility ≤ 1.", "V"});
    if (!std::isfinite(in.tiltMrad))
        issues.push_back({FieldIds::michelsonTiltMrad, "Enter a finite mirror tilt.", "tilt"});
    validateSigma(issues, FieldIds::sigmaMichelsonLambda, in.sigmaLambdaNm, "σ(λ)");
    validateSigma(issues, FieldIds::sigmaMichelsonDisplacement, in.sigmaDisplacementUm, "σ(d)");
    validateSigma(issues, FieldIds::sigmaMichelsonIndex, in.sigmaIndex, "σ(n)");
    const std::string guardText = "Require λ > 0 and n ≥ 1. Mirror position is limited to ±5.1 µm. The splitter ratio changes peak brightness 4r(1−r)I₀, not normalized contrast. Lc = 0 means infinite coherence; at |Δ| ≥ Lc the normalized intensity is fixed at 50%.";
    if (!issues.empty())
        return paused(issues.front().label + " out of range", issues,
                      {std::string("λ = ") + describe(in.lambdaNm) + " nm",
                       std::string("d = ") + describe(in.displacementUm) + " µm · n = " + describe(in.n),
                       std::string("ACTION: ") + issues.front().message},
                      guardText + "\n\nDiagram, chart and retained results show the last valid run.", ctx);

    const MichelsonState state = resolveMichelsonState(in);
    const double lambdaM = in.lambdaNm * kNmToM;
    const double displacementM = in.displacementUm * kUmToM;
    const double platePathDifferenceM = 2.0 * (in.plateIndex - 1.0) * in.plateThicknessUm * kUmToM;
    const double pathDifferenceM = state.pathDifferenceM;
    const double pathDifferenceNm = pathDifferenceM / kNmToM;
    const double pathDifferenceUm = pathDifferenceM / kUmToM;
    const double shift = state.fringeCount;                 // signed unwrapped fringe count
    const double phase = state.phaseRad;                    // signed unwrapped phase in rad
    const double wrappedPhaseDeg = state.wrappedPhaseDeg;   // [0°, 360°)
    const double baseVisibility = state.contrastScale;      // arm-overlap only; splitter ratio is not plotted
    const double visibility = state.visibility;             // effective visibility at the current OPD
    const double intensity = state.intensity;               // normalized by the constructive maximum

    // ---- propagated 1σ uncertainties, evaluated with lengths in SI --------------------------------
    const bool uncertain = anyUncertainty({in.sigmaLambdaNm, in.sigmaDisplacementUm, in.sigmaIndex, in.sigmaFringeCount});
    const auto michelsonDomain = [](const std::vector<double>& value, const std::vector<double>& sigma) {
        return value[0] - sigma[0] > 0.0 && value[2] - sigma[2] > 0.0; // λ and n stay positive; signed d is allowed
    };
    const auto shiftEstimate = propagateUncertainty({lambdaM, displacementM, in.n},
                                                    {in.sigmaLambdaNm * kNmToM, in.sigmaDisplacementUm * kUmToM, in.sigmaIndex},
                                                    [platePathDifferenceM](const std::vector<double>& value) {
        return (2.0 * value[2] * value[1] + platePathDifferenceM) / value[0];
    }, michelsonDomain);
    const auto spacingEstimate = propagateUncertainty({lambdaM, in.n},
                                                      {in.sigmaLambdaNm * kNmToM, in.sigmaIndex},
                                                      [](const std::vector<double>& value) { return value[0] / (2.0 * value[1]); },
                                                      [](const std::vector<double>& value, const std::vector<double>& sigma) {
        return value[0] - sigma[0] > 0.0 && value[1] - sigma[1] > 0.0;
    });
    constexpr double sweepUm = 5.0;    // the coarse mirror travel is ±5,000 nm
    const auto countEstimate = propagateUncertainty({lambdaM, in.n},
                                                    {in.sigmaLambdaNm * kNmToM, in.sigmaIndex},
                                                    [](const std::vector<double>& value) {
        return 2.0 * value[1] * (10.0 * kUmToM) / value[0];
    }, [](const std::vector<double>& value, const std::vector<double>& sigma) {
        return value[0] - sigma[0] > 0.0 && value[1] - sigma[1] > 0.0;
    });

    ModelReport out;
    Report& rep = out.report;
    if (in.fringes) {
        // The ±5 µm coarse scan spans 10 µm of mirror travel; each λ/(2n) moves one full fringe.
        const double spacingM = lambdaM / (2.0 * in.n);
        const double spacingNm = spacingM / kNmToM;
        const double count = 2.0 * in.n * (2.0 * sweepUm * kUmToM) / lambdaM;
        LcdRegister a;
        a.title = "FRINGE SPACING";
        a.mode = "nm";
        a.lines = {"Δx = λ / (2n) per fringe", std::string(" = ") + num(in.lambdaNm) + " nm / (2 × " + fx(in.n) + ")",
                   std::string(" = ") + fx(spacingNm) + " nm of mirror travel",
                   std::string("2n/λ = ") + fx(2.0 * in.n / (in.lambdaNm * 1e-3)) + " fringes per µm"};
        a.resultLabel = "MIRROR MOTION PER FRINGE";
        a.resultValue = fx(spacingNm) + " nm";
        if (uncertain && spacingEstimate.valid) {
            const double sigmaSpacingNm = spacingEstimate.standardUncertainty / kNmToM;
            a.extraLines.push_back(std::string("σ(Δx) = ") + fx(sigmaSpacingNm) + " nm (1σ)");
            a.resultValue += std::string(" ± ") + fx(sigmaSpacingNm) + " nm";
        }
        LcdRegister b;
        b.title = "COUNT ACROSS A ±5 µm SWEEP";
        b.mode = "fringes";
        b.lines = {"N = 2n · total mirror travel / λ", "total travel = 10.0 µm",
                   std::string("R:T = ") + NF::fixed(in.beamSplitterRatio * 100.0, 1) + ":" + NF::fixed((1.0 - in.beamSplitterRatio) * 100.0, 1) +
                       "% · peak = " + NF::fixed(state.peakBrightnessFraction, 4) + " I₀",
                   "I/Imax = cos²(πΔ/λ) for ideal overlap; splitter ratio does not change the normalized plot"};
        b.resultLabel = "FRINGES IN ±5 µm";
        b.resultValue = fx(count) + " fringes";
        if (uncertain && countEstimate.valid) {
            b.extraLines.push_back(std::string("σ(N) = ") + fx(countEstimate.standardUncertainty) + " fringes (1σ)");
            b.resultValue += std::string(" ± ") + fx(countEstimate.standardUncertainty) + " fringes";
        }
        rep.registers = {a, b};
        rep.statusText = state.lowCoherence ? "Low coherence · |Δ| ≥ Lc"
            : in.coherenceLengthUm > 0.0 ? "Coherent · |Δ| < Lc" : "Coherent · Lc = ∞";
        rep.notices = {interpretation(std::string("Every λ/(2n) = ") + fx(spacingNm) + " nm of mirror travel adds one full round-trip wavelength. The splitter ratio is recorded and changes peak brightness to 4r(1−r)I₀, but it does not alter the normalized fringe curve or spacing."),
                       guard(guardText)};
        rep.headline = fx(count) + " fringes in ±5 µm";
        rep.retained = retained({std::string("λ = ") + NF::fixed(in.lambdaNm, 1) + " nm · n = " + fx(in.n),
                                 std::string("sweep Δx = ±") + NF::fixed(sweepUm, 1) + " µm · R:T = " + NF::fixed(in.beamSplitterRatio * 100.0, 1) + ":" + NF::fixed((1.0 - in.beamSplitterRatio) * 100.0, 1)},
                                "RETAINED FRINGE SPACING", a.resultValue);
        rep.parameters = {{"λ", num(in.lambdaNm) + " nm"}, {"Δx", num(in.displacementUm) + " µm"}, {"n", num(in.n)},
                          {"R:T", NF::fixed(in.beamSplitterRatio * 100.0, 1) + ":" + NF::fixed((1.0 - in.beamSplitterRatio) * 100.0, 1)},
                          {"peak/I₀", fx(state.peakBrightnessFraction)}, {"V", num(visibility)},
                          {"mount", in.piezo ? "piezo scan" : "micrometer"}, {"mode", "fringes"}};

        ChartData& c = out.chart;
        c.xLabel = "Mirror displacement Δx (µm)";
        c.yLabel = "Normalized intensity · I/Imax";
        c.xMin = -sweepUm; c.xMax = sweepUm; c.yMin = 0.0; c.yMax = 1.0;
        c.xTicks = 4; c.yTicks = 2; c.xDecimals = 1; c.yDecimals = 1;
        const double markedUm = std::clamp(in.displacementUm, -sweepUm, sweepUm);
        if (in.fringeZoom) {
            const double half = 1.25 * in.lambdaNm / (2000.0 * in.n);
            c.xMin = markedUm - half;
            c.xMax = markedUm + half;
            c.xDecimals = michelsonZoomDecimals(c.xMax - c.xMin);
        }
        c.curve.reserve(601);
        for (int k = 0; k <= 600; ++k) {
            const double xUm = c.xMin + (c.xMax - c.xMin) * k / 600.0;
            const double pathM = 2.0 * in.n * xUm * kUmToM + platePathDifferenceM;
            const double phaseAtX = kTwoPi * pathM / lambdaM;
            const double vAtX = michelsonVisibilityAt(in, baseVisibility, pathM);
            c.curve.push_back({xUm, michelsonNormalizedIntensity(vAtX, phaseAtX)});
        }
        const double markedPathM = 2.0 * in.n * markedUm * kUmToM + platePathDifferenceM;
        const double markedVisibility = michelsonVisibilityAt(in, baseVisibility, markedPathM);
        const double markedIntensity = michelsonNormalizedIntensity(markedVisibility, kTwoPi * markedPathM / lambdaM);
        c.marker = {{markedUm, markedIntensity}};
        c.markerLabel = std::string("Δx = ") + fx(markedUm) + " µm · I/Imax = " + fx(markedIntensity);
        c.legend = "Fringe intensity   ● current mirror position";
        return out;
    }

    // Displacement view: keep signed fringe count and unwrapped phase; the detector intensity itself
    // is even in d and therefore cannot tell the direction of travel.
    const double fullFringes = std::floor(std::fabs(shift));
    const double fringeFraction = shift - std::copysign(fullFringes, shift);
    const std::string fullFringeText = fullFringes <= static_cast<double>(std::numeric_limits<int>::max())
        ? std::to_string(static_cast<int>(fullFringes)) : NF::general(fullFringes, 6);
    LcdRegister a;
    a.title = "ROUND-TRIP PATH CHANGE";
    a.mode = "µm";
    std::vector<std::string> aLines = {"d = signed physical mirror displacement", "ΔOPD = 2n·d + 2(n_plate−1)t",
               std::string("ΔOPD = ") + NF::signedFixed(pathDifferenceUm) + " µm  (" + NF::general(pathDifferenceNm, 6) + " nm)",
               "ΔN = ΔOPD / λ", std::string(" = ") + NF::general(pathDifferenceNm, 6) + " nm / " + num(in.lambdaNm) + " nm"};
    if (in.plateThicknessUm > 0.0)
        aLines.push_back(std::string("Plate contribution = ") + fx(platePathDifferenceM / kUmToM) + " µm");
    aLines.push_back(std::string("Full fringes crossed: ") + fullFringeText);
    aLines.push_back(std::string("Fractional fringe: ") + NF::general(fringeFraction, 4));
    a.lines = aLines;
    a.resultLabel = "SIGNED FRINGE SHIFT · ΔN";
    a.resultValue = NF::signedFixed(shift);
    if (uncertain && shiftEstimate.valid) {
        a.extraLines.push_back(std::string("σ(ΔN) = ") + NF::general(shiftEstimate.standardUncertainty, 6) + " fringes (1σ)");
        a.resultValue += std::string(" ± ") + NF::general(shiftEstimate.standardUncertainty, 6);
    }

    LcdRegister b;
    b.title = "PHASE-REFERENCED DETECTOR";
    b.mode = "rad";
    std::vector<std::string> bLines = {std::string("φunwrapped = 2πΔ/λ = ") + NF::signedFixed(phase) + " rad",
               std::string("φwrapped = ") + NF::fixed(wrappedPhaseDeg, 2) + "°  (0° ≤ φ < 360°)",
               "I/Imax = (1 + V cos φ)/(1 + V); V = 1 gives cos²(πΔ/λ)",
               std::string("Arm overlap V₀ = ") + NF::fixed(baseVisibility, 3) + " · effective V = " + NF::fixed(visibility, 3),
               std::string("Peak brightness = 4r(1−r)I₀ = ") + NF::fixed(state.peakBrightnessFraction, 4) + " I₀; normalized plot is r-independent"};
    if (in.coherenceLengthUm > 0.0)
        bLines.push_back(std::string("Hard cutoff: |Δ| ≥ Lc = ") + num(in.coherenceLengthUm) + " µm → I/Imax = 0.5000");
    else
        bLines.push_back("Lc = ∞ · no coherence cutoff in this source preset");
    b.lines = bLines;
    b.resultLabel = "NORMALIZED INTENSITY · I/Imax";
    b.resultValue = fx(intensity);

    rep.registers = {a, b};
    rep.statusText = state.lowCoherence ? "Low coherence · |Δ| ≥ Lc"
        : in.coherenceLengthUm > 0.0 ? "Coherent · |Δ| < Lc" : "Coherent · Lc = ∞";
    rep.notices = {interpretation(std::string("Moving the mirror by Δx changes the round-trip path by ΔOPD = 2nΔx, plus any plate contribution. One full fringe cycle takes λ/(2n) = ") + NF::fixed(lambdaM / (2.0 * in.n) / kUmToM, 4) + " µm of travel; bright-to-dark takes λ/(4n). The splitter ratio affects peak brightness only, not the normalized plot, and intensity cannot encode direction."),
                   guard(guardText)};
    rep.headline = std::string("ΔN = ") + NF::signedFixed(shift) + " fringes (" + fullFringeText + " full · " + NF::general(std::fabs(fringeFraction), 3) + " fractional)";
    if (uncertain && shiftEstimate.valid)
        rep.headline += std::string(" ± ") + NF::general(shiftEstimate.standardUncertainty, 6) + " fringes";
    rep.retained = retained({std::string("λ = ") + NF::fixed(in.lambdaNm, 1) + " nm · n = " + fx(in.n),
                             std::string("mirror displacement d = ") + NF::signedFixed(in.displacementUm) + " µm"},
                            "RETAINED FRINGE SHIFT · ΔN", a.resultValue);
    if (uncertain && shiftEstimate.valid)
        rep.retained.lines.push_back(std::string("σ(ΔN) = ") + NF::general(shiftEstimate.standardUncertainty, 6) + " fringes (1σ)");
    rep.parameters = {{"λ", num(in.lambdaNm) + " nm"}, {"d", num(in.displacementUm) + " µm"}, {"n", num(in.n)},
                      {"R:T", NF::fixed(in.beamSplitterRatio * 100.0, 1) + ":" + NF::fixed((1.0 - in.beamSplitterRatio) * 100.0, 1)},
                      {"peak/I₀", fx(state.peakBrightnessFraction)}, {"V", num(visibility)},
                      {"φ unwrapped", NF::signedFixed(phase) + " rad"},
                      {"φ wrapped", NF::fixed(wrappedPhaseDeg, 2) + "°"}, {"I/Imax", fx(intensity)},
                      {"Lc (µm)", in.coherenceLengthUm == 0.0 ? "infinity" : num(in.coherenceLengthUm)},
                      {"mount", in.piezo ? "piezo scan" : "micrometer"}, {"mode", "displacement"}};

    ChartData& c = out.chart;
    c.xLabel = "Mirror displacement d (µm)"; c.yLabel = "Normalized intensity · I/Imax";
    c.xMin = -5.1; c.xMax = 5.1; c.yMin = 0.0; c.yMax = 1.0;
    c.xTicks = 4; c.yTicks = 2; c.xDecimals = 1; c.yDecimals = 1;
    if (in.fringeZoom) {
        const double half = 1.25 * in.lambdaNm / (2000.0 * in.n);
        c.xMin = in.displacementUm - half;
        c.xMax = in.displacementUm + half;
        c.xDecimals = michelsonZoomDecimals(c.xMax - c.xMin);
    }
    c.curve.reserve(801);
    for (int k = 0; k <= 800; ++k) {
        const double xUm = c.xMin + (c.xMax - c.xMin) * k / 800.0;
        const double pathM = 2.0 * in.n * xUm * kUmToM + platePathDifferenceM;
        const double phaseAtX = kTwoPi * pathM / lambdaM;
        const double vAtX = michelsonVisibilityAt(in, baseVisibility, pathM);
        c.curve.push_back({xUm, michelsonNormalizedIntensity(vAtX, phaseAtX)});
    }
    c.marker = {{in.displacementUm, intensity}};
    c.markerLabel = std::string("Δx = ") + fx(in.displacementUm) + " µm · I/Imax = " + fx(intensity);
    c.legend = "Theoretical intensity   ● current mirror position";
    return out;
}

// ================================================================================ thin film
ModelReport thinFilm(const ThinFilmInput& in, const ReportContext& ctx) {
    std::vector<FieldIssue> issues;
    if (!std::isfinite(in.lambdaNm) || in.lambdaNm <= 0) issues.push_back({FieldIds::wavelength, "Enter λ > 0 nm.", "λ"});
    if (!std::isfinite(in.n) || in.n <= 0) issues.push_back({FieldIds::refractiveIndex, "Enter n > 0.", "n"});
    if (!std::isfinite(in.n2) || in.n2 <= 0) issues.push_back({FieldIds::filmSubstrateIndex, "Enter n₂ > 0.", "n₂"});
    if (!std::isfinite(in.thicknessNm) || in.thicknessNm <= 0) issues.push_back({FieldIds::thickness, "Enter t > 0 nm.", "t"});
    if (!std::isfinite(in.thetaDeg) || std::fabs(in.thetaDeg) > 89.9) issues.push_back({FieldIds::filmIncidenceAngle, "Keep |θ| < 90°.", "θ"});
    // Reported in the same order the page lists them, so the first offending field is the one the
    // reader sees at the top of the foldout.
    validateSigma(issues, FieldIds::sigmaWavelength, in.sigmaLambdaNm, "σ(λ)");
    validateSigma(issues, FieldIds::sigmaFilmIndex, in.sigmaN, "σ(n)");
    validateSigma(issues, FieldIds::sigmaFilmSubstrate, in.sigmaN2, "σ(n₂)");
    validateSigma(issues, FieldIds::sigmaFilmThickness, in.sigmaThicknessNm, "σ(t)");
    validateSigma(issues, FieldIds::sigmaFilmIncidence, in.sigmaThetaDeg, "σ(θ)");
    const std::string guardText = "Require λ, n, n₂, t > 0 and |θ| < 90°. Assumes coherent, equal-amplitude two-beam interference at a single incidence angle; additional internal reflections, Fresnel amplitude differences and absorption are neglected. These outputs are normalized intensities, not absolute reflectance/transmittance. A reflected ray gains π phase when it reflects toward a higher index; the top boundary compares n₀ = 1.0 with n, and the bottom compares n with n₂.";
    if (!issues.empty())
        return paused(issues.front().label + " out of range", issues,
                      {std::string("λ = ") + describe(in.lambdaNm) + std::string(" nm   n = ") + describe(in.n), std::string("n₂ = ") + describe(in.n2) + std::string("   t = ") + describe(in.thicknessNm) + " nm", std::string("θ = ") + describe(in.thetaDeg) + std::string("°   ACTION: ") + issues.front().message},
                      guardText + "\n\nDiagram, chart and retained results show the last valid run.", ctx);

    // Snell's law: sin(θₜ) = sin(θ₀)/n (n₀ = 1.0), OPD = 2nt·cos(θₜ)
    const double sinThetaT = std::sin(std::fabs(in.thetaDeg) * kDeg) / in.n;
    const double cosThetaT = std::sqrt(std::max(0.0, 1.0 - sinThetaT * sinThetaT));
    const double opd = 2.0 * in.n * in.thicknessNm * cosThetaT;          // nm
    // Phase reversal: π at top if n > 1.0, π at bottom if n₂ > n → XOR determines sin² vs cos²
    const bool topRev = in.n > 1.0;
    const bool botRev = in.n2 > in.n;
    const bool oneReversal = topRev != botRev;
    const double phase = std::numbers::pi * opd / in.lambdaNm;   // 2πnt·cosθₜ/λ = π·opd/λ
    const double refl = oneReversal ? std::pow(std::sin(phase), 2) : std::pow(std::cos(phase), 2);
    // First thickness that meets the register's own condition for the current phase-reversal branch.
    // Reflection reports the first bright thickness and transmission the first dark one; both sit at
    // OPD = λ/2 with one net reversal and at OPD = λ with two (where q = 0 is the zero-thickness limit).
    const double quarterWaveNm = in.lambdaNm / (4.0 * in.n * cosThetaT);          // 2nt·cosθₜ = λ/2
    const double firstThicknessNm = oneReversal ? quarterWaveNm : 2.0 * quarterWaveNm;
    // cosθₜ = 0 means the ray never enters the film, so no finite thickness satisfies the condition.
    const std::string firstThickness = std::isfinite(firstThicknessNm) ? fx(firstThicknessNm) + " nm" : std::string("—");
    // The thickness charts start at t = 0, where the film has no thickness. thinFilmReflectance() answers 0.0
    // for a non-positive thickness ("no film"), which is the t → 0 limit only with one net reversal (sin² 0 = 0);
    // with two the limit is cos² 0 = 1, so the helper alone would draw a one-sample spike at the left edge.
    const auto reflectanceAt = [&](double t) {
        return t > 0.0 ? thinFilmReflectance(t, 1.0, in.n, in.n2, in.lambdaNm, in.thetaDeg) : (oneReversal ? 0.0 : 1.0);
    };

    // First-order propagation of the displayed reflectance through the measured inputs. The derivative is
    // taken numerically by propagateUncertainty, which matters here: cos θₜ depends on n as well as θ, so
    // a hand-written ∂R/∂n misses a term (verified against a central difference of the helper).
    const bool uncertain = anyUncertainty({in.sigmaLambdaNm, in.sigmaN, in.sigmaThicknessNm, in.sigmaN2, in.sigmaThetaDeg});
    double sigmaRefl = 0.0;
    if (uncertain) {
        const auto estimate = propagateUncertainty(
            {in.lambdaNm, in.n, in.n2, in.thicknessNm, in.thetaDeg},
            {in.sigmaLambdaNm, in.sigmaN, in.sigmaN2, in.sigmaThicknessNm, in.sigmaThetaDeg},
            [](const std::vector<double>& v) {
                return thinFilmReflectance(v[3], 1.0, v[1], v[2], v[0], v[4]);   // λ, n, n₂, t, θ
            });
        if (estimate.valid) sigmaRefl = estimate.standardUncertainty;
    }
    // Transmission reuses this sigma: T = 1 − R is lossless here, so ∂T/∂x = −∂R/∂x and the magnitudes
    // are identical. Naming it reflectUncertainty keeps the one place the propagation happens clear.
    const std::string reflectUncertainty = sigmaRefl > 0.0 ? std::string(" ± ") + fx(sigmaRefl) : std::string();

    const bool colours = in.colours;
    if (colours) {
        // Third tab: every wavelength at once. The film reflects a comb of wavelengths; the eye sees their sum.
        const FilmColour fc = thinFilmColour(in.thicknessNm, in.n, in.n2, in.thetaDeg);
        const double vis = thinFilmColourVisibility(in.thicknessNm, in.n, in.thetaDeg);
        ModelReport out;
        Report& rep = out.report;
        LcdRegister a;
        const std::string formula = oneReversal ? "R(λ) = sin²(2πnt·cosθₜ/λ)" : "R(λ) = cos²(2πnt·cosθₜ/λ)";
        a.title = "FILM COLOUR / λ SWEEP";
        a.lines = {formula, std::string("OPD = 2nt·cosθₜ = ") + num(opd) + " nm", std::string("visibility V = ") + NF::fixed(vis, 3) + "  (1 = saturated, 0 = grey)"};
        for (const FilmColourSample& s : fc.lines)
            a.lines.push_back(NF::fixed(s.wavelengthNm, 0) + std::string(" nm: ") + NF::fixed(s.reflectance, 3));
        a.resultLabel = "PERCEIVED COLOUR";
        a.resultValue = fc.hueNm > 0 ? NF::fixed(fc.hueNm, 0) + " nm dominant" : "neutral grey";
        LcdRegister b;
        b.title = "ORDER COUNT / THICKNESS";
        const double orders = 2 * in.n * in.thicknessNm * (1.0 / 400.0 - 1.0 / 700.0);
        b.lines = {"orders across 400–700 nm:", std::string("Δm = 2nt (1/400 − 1/700) = ") + NF::fixed(orders, 3),
                   orders < 1.0 ? "one order: saturated colours" : orders < 3.0 ? "a few orders: pastel colours" : "many orders: grey film",
                   std::string("mean reflectance = ") + NF::fixed(fc.meanReflectance, 3), std::string("swatch ") + fc.hex};
        b.resultLabel = "SWATCH";
        b.resultValue = fc.hex;
        rep.registers = {a, b};
        rep.notices = {interpretation(std::string("A ") + num(in.thicknessNm) + " nm film reflects " +
                                      (fc.hueNm > 0 ? NF::fixed(fc.hueNm, 0) + std::string(" nm strongest (") + fc.dominantName +
                                                       "), but the swatch integrates the whole reflected spectrum under a flat illuminant, so a broad peak looks paler than that single wavelength. Thicker films reflect many orders at once and the colours add up to grey — which is why soap films show colour bands only where they are thin."
                                                     : "many wavelengths at once with no clear winner, so no single wavelength is named: the swatch is the integrated pale-grey colour of the whole spectrum.")),
                       guard("The swatch is a CIE 1931 integration of R(λ) under a flat illuminant, with equal-amplitude reflections. Real soap films vary in thickness across the surface.")};
        rep.headline = std::string("film ") + num(in.thicknessNm) + std::string(" nm · ") + (fc.hueNm > 0 ? NF::fixed(fc.hueNm, 0) + " nm" : std::string("grey"));
        rep.retained = retained({std::string("t = ") + NF::fixed(in.thicknessNm, 2) + std::string(" nm · n = ") + fx(in.n) + std::string(" · n₂ = ") + fx(in.n2), "λ range 400–700 nm"}, "RETAINED FILM COLOUR", fc.hex);
        rep.parameters = {{"t", num(in.thicknessNm) + " nm"}, {"n", num(in.n)}, {"n₂", num(in.n2)}, {"swatch", fc.hex}, {"mode", "colours"}};
        // The swatch is a colour, not a reflectance, so there is no single R to attach a ± to. The
        // uncertainties still belong in the record: the reader of an export needs to know what was measured.
        if (uncertain) appendFilmSigmas(rep.parameters, in);

        ChartData& c = out.chart;
        c.xLabel = "λ (nm)"; c.yLabel = "R(λ)";
        c.xMin = 400; c.xMax = 700; c.yMin = 0; c.yMax = 1; c.xTicks = 6; c.yTicks = 2; c.xDecimals = 0; c.yDecimals = 1;
        c.curve.reserve(401);
        for (int k = 0; k <= 400; ++k) {
            const double w = 400 + 300.0 * k / 400.0;
            c.curve.push_back({w, thinFilmReflectance(in.thicknessNm, 1.0, in.n, in.n2, w, in.thetaDeg)});
        }
        const double reflectedAtLambda = thinFilmReflectance(in.thicknessNm, 1.0, in.n, in.n2, in.lambdaNm, in.thetaDeg);
        c.marker = {{in.lambdaNm, reflectedAtLambda}};
        if (in.lambdaNm >= c.xMin && in.lambdaNm <= c.xMax)
            c.markerLabel = std::string("λ = ") + fx(in.lambdaNm) + " nm · R = " + fx(reflectedAtLambda);
        c.legend = std::string("R(λ) of the film   ● your λ = ") + num(in.lambdaNm) + " nm";
        return out;
    }

    ModelReport out;
    Report& rep = out.report;
    if (in.transmission) {
        const double trans = 1.0 - refl;                            // complementary normalized intensity in the equal-amplitude two-beam model
        LcdRegister a;
        a.title = "OPTICAL PATH / PHASE";
        const std::string opdLine = "OPD = 2nt·cosθₜ";
        // T = 1 − R: if reflection has one reversal (R = sin²), transmission has no net reversal (T = cos²)
        const std::string tFormula = oneReversal ? "cos²(2πnt·cosθₜ/λ)" : "sin²(2πnt·cosθₜ/λ)";
        a.lines = {opdLine, std::string(" = 2 × ") + num(in.n) + std::string(" × ") + num(in.thicknessNm) + " × cosθₜ", std::string(" = ") + num(opd) + " nm",
                   std::string("I_t/I_t,max = ") + tFormula};
        a.resultLabel = "NORMALIZED TRANSMISSION";
        a.resultValue = fx(trans);
        LcdRegister b;
        const std::string brightCondT = oneReversal ? "Bright: 2nt·cosθₜ = qλ" : "Bright: 2nt·cosθₜ = (q + ½)λ";
        const std::string darkCondT = oneReversal ? "Dark: 2nt·cosθₜ = (q + ½)λ" : "Dark: 2nt·cosθₜ = qλ";
        b.title = oneReversal ? "NO NET PHASE REVERSAL" : "ONE PHASE REVERSAL";
        b.lines = {brightCondT, darkCondT, "q = 0, 1, 2, …"};
        b.resultLabel = "FIRST DARK THICKNESS";
        b.resultValue = firstThickness;
        rep.registers = {a, b};
        rep.notices = {interpretation("In this equal-amplitude two-beam model, normalized transmission is 1 − normalized reflection; this is not an absolute energy balance. Phase reversal depends on the index ordering at both boundaries."),
                       guard(guardText)};
        rep.headline = std::string("I_t/I_t,max = ") + fx(trans) + reflectUncertainty;
        rep.retained = retained({std::string("λ = ") + NF::fixed(in.lambdaNm, 1) + std::string(" nm · n = ") + fx(in.n) + std::string(" · n₂ = ") + fx(in.n2), std::string("t = ") + NF::fixed(in.thicknessNm, 2) + " nm"},
                                "RETAINED TRANSMISSION", a.resultValue);
        rep.parameters = {{"λ", num(in.lambdaNm) + " nm"}, {"n", num(in.n)}, {"n₂", num(in.n2)}, {"t", num(in.thicknessNm) + " nm"}, {"mode", "transmission"}};
        if (uncertain) appendFilmSigmas(rep.parameters, in);

        ChartData& c = out.chart;
        c.xLabel = "t (nm)"; c.yLabel = "I_t / I_t,max";
        c.xMin = 0; c.xMax = std::max(400.0, std::ceil(in.thicknessNm / 100.0) * 100.0); c.yMin = 0; c.yMax = 1;
        c.xTicks = static_cast<int>(c.xMax / 100); c.yTicks = 2; c.xDecimals = 0; c.yDecimals = 1;
        c.curve.reserve(401);
        for (int k = 0; k <= 400; ++k) {
            const double t = c.xMax * k / 400.0;
            // The axis is thickness at the chosen λ, and the curve is the transmitted intensity 1 − R,
            // so it passes through the marker. (It used to plot R itself under the I_t label.)
            c.curve.push_back({t, 1.0 - reflectanceAt(t)});
        }
        c.marker = {{in.thicknessNm, trans}};
        c.markerLabel = std::string("t = ") + fx(in.thicknessNm) + " nm · I_t/I_t,max = " + fx(trans);
        c.legend = std::string("I_t = ") + tFormula + std::string("   ● t = ") + num(in.thicknessNm) + " nm";
        return out;
    }
    LcdRegister a;
    a.title = "OPTICAL PATH / PHASE";
    a.lines = {"OPD = 2nt·cosθₜ", std::string(" = 2 × ") + num(in.n) + std::string(" × ") + num(in.thicknessNm) + " × cosθₜ", std::string(" = ") + num(opd) + " nm",
               std::string("Δψ = 4πnt·cosθₜ/λ ") + (oneReversal ? "− π" : "") + std::string(" = ") + NF::fixed(std::fmod(4.0 * std::numbers::pi * opd / in.lambdaNm - (oneReversal ? std::numbers::pi : 0.0) + 1e-12, 2 * std::numbers::pi), 4) + " rad",
               std::string("I_r/I_r,max = ") + (oneReversal ? "sin²(2πnt·cosθₜ/λ)" : "cos²(2πnt·cosθₜ/λ)")};
    a.resultLabel = "NORMALIZED REFLECTION";
    a.resultValue = fx(refl);
    LcdRegister b;
    const std::string brightCondR = oneReversal ? "Bright: 2nt·cosθₜ = (q + ½)λ" : "Bright: 2nt·cosθₜ = qλ";
    const std::string darkCondR = oneReversal ? "Dark: 2nt·cosθₜ = qλ" : "Dark: 2nt·cosθₜ = (q + ½)λ";
    b.title = oneReversal ? "ONE PHASE REVERSAL" : "TWO PHASE REVERSALS";
    b.lines = {brightCondR, darkCondR, "q = 0, 1, 2, …"};
    b.resultLabel = "FIRST BRIGHT THICKNESS";
    b.resultValue = firstThickness;
    rep.registers = {a, b};
    rep.notices = {interpretation(oneReversal ? "One net phase reversal: thickness λ/(4n·cosθₜ) gives the first bright reflection; λ/(2n·cosθₜ) returns to dark."
                                                : "Two net phase reversals: thickness λ/(4n·cosθₜ) gives the first dark reflection; λ/(2n·cosθₜ) returns to bright."), guard(guardText)};
    rep.headline = std::string("I_r/I_r,max = ") + fx(refl) + reflectUncertainty;
    rep.retained = retained({std::string("λ = ") + NF::fixed(in.lambdaNm, 1) + std::string(" nm · n = ") + fx(in.n) + std::string(" · n₂ = ") + fx(in.n2), std::string("t = ") + NF::fixed(in.thicknessNm, 2) + " nm"}, "RETAINED REFLECTION", a.resultValue);
    rep.parameters = {{"λ", num(in.lambdaNm) + " nm"}, {"n", num(in.n)}, {"n₂", num(in.n2)}, {"t", num(in.thicknessNm) + " nm"}, {"mode", "reflection"}};
    if (uncertain) appendFilmSigmas(rep.parameters, in);

    ChartData& c = out.chart;
    c.xLabel = "t (nm)"; c.yLabel = "I_r / I_r,max";
    c.xMin = 0; c.xMax = std::max(400.0, std::ceil(in.thicknessNm / 100.0) * 100.0); c.yMin = 0; c.yMax = 1;
    c.xTicks = static_cast<int>(c.xMax / 100); c.yTicks = 2; c.xDecimals = 0; c.yDecimals = 1;
    c.curve.reserve(401);
    for (int k = 0; k <= 400; ++k) {
        const double t = c.xMax * k / 400.0;
        c.curve.push_back({t, reflectanceAt(t)});
    }
    c.marker = {{in.thicknessNm, refl}};
    c.markerLabel = std::string("t = ") + fx(in.thicknessNm) + " nm · I_r/I_r,max = " + fx(refl);
    c.legend = std::string("I_r = ") + (oneReversal ? "sin²(2πnt·cosθₜ/λ)" : "cos²(2πnt·cosθₜ/λ)") + std::string("   ● t = ") + num(in.thicknessNm) + " nm";
    return out;
}
// ================================================================================ diffraction grating
// d/λ sets how many orders exist (about 2·d/λ + 1). Past this bound the order list and the fan stop
// being meaningful, and the count would no longer fit an int: the model refuses the input instead.
constexpr double kMaxGratingRatio = 1000.0;

std::vector<int> allowedGratingOrders(double linesPerCm, double lambdaNm, double incidenceDeg) {
    std::vector<int> orders;
    if (linesPerCm <= 0 || lambdaNm <= 0) return orders;
    const double d = 0.01 / linesPerCm, lam = lambdaNm * 1e-9, si = std::sin(incidenceDeg * kDeg);
    const double ratio = d / lam;
    if (!(ratio > 0.0 && ratio <= kMaxGratingRatio)) return orders;      // also catches inf and NaN
    const int limit = static_cast<int>(std::floor(2.0 * ratio)) + 1;     // at most 2001
    for (int m = -limit; m <= limit; ++m)
        if (std::fabs(m * lam / d - si) <= 1.0 + 1e-12) orders.push_back(m);
    return orders;
}

double gratingIntensity(double thetaDeg, double linesPerCm, double lambdaNm, double slits, double incidenceDeg) {
    const double d = 0.01 / linesPerCm, lam = lambdaNm * 1e-9;
    // Grating equation: d(sin θ + sin θᵢ) = mλ  (same-side incidence convention)
    const double phi = 2 * std::numbers::pi * d * (std::sin(thetaDeg * kDeg) + std::sin(incidenceDeg * kDeg)) / lam;
    const double den = slits * std::sin(phi / 2);
    if (std::fabs(den) < 1e-9) return 1.0;                          // principal maximum
    const double v = std::sin(slits * phi / 2) / den;
    return v * v;
}

ModelReport grating(const GratingInput& in, const ReportContext& ctx) {
    std::vector<FieldIssue> issues;
    if (!std::isfinite(in.linesPerCm) || in.linesPerCm <= 0) issues.push_back({FieldIds::gratingDensity, "Enter N > 0 lines/cm.", "N"});
    if (!std::isfinite(in.lambdaNm) || in.lambdaNm <= 0) issues.push_back({FieldIds::wavelength, "Enter λ > 0 nm.", "λ"});
    if (!std::isfinite(in.slits) || in.slits < 2 || !isInteger(in.slits)) issues.push_back({FieldIds::illuminatedSlits, "Enter an integer M ≥ 2.", "M"});
    if (!std::isfinite(in.order) || !isInteger(in.order)) issues.push_back({FieldIds::order, "Enter an integer order m.", "m"});
    if (!std::isfinite(in.lambda2Nm) || in.lambda2Nm < 0.0) issues.push_back({FieldIds::gratingLambda2, "Enter λ₂ ≥ 0 nm.", "λ₂"});
    if (!std::isfinite(in.incidenceDeg) || std::fabs(in.incidenceDeg) > 90.0) issues.push_back({FieldIds::gratingIncidence, "Enter |θᵢ| ≤ 90°.", "θᵢ"});
    if (!std::isfinite(in.sigmaLinesPerCm) || in.sigmaLinesPerCm < 0.0) issues.push_back({FieldIds::sigmaGratingDensity, "Enter σ(N) ≥ 0 lines/cm.", "σ(N)"});
    if (!std::isfinite(in.sigmaLambdaNm) || in.sigmaLambdaNm < 0.0) issues.push_back({FieldIds::sigmaGratingWavelength, "Enter σ(λ) ≥ 0 nm.", "σ(λ)"});
    if (!std::isfinite(in.sigmaIncidenceDeg) || in.sigmaIncidenceDeg < 0.0) issues.push_back({FieldIds::sigmaGratingIncidence, "Enter σ(θᵢ) ≥ 0°.", "σ(θᵢ)"});
    const std::string guardText = "Require N, λ > 0 and integer M ≥ 2. Reject selected m if |mλ/d − sin θᵢ| > 1; never evaluate asin outside its domain. If λ₂ is enabled, keep d/λ₂ ≤ 1000 so its order enumeration remains bounded.";
    if (issues.empty()) {
        const double d = 0.01 / in.linesPerCm, lam = in.lambdaNm * 1e-9;
        const double ratio = d / lam;
        // d/λ must stay inside the supported range, otherwise the order count overflows an int
        // (d = 1e4 m at N = 1e-6 lines/cm) or is not a number at all (d = inf at N = 1e-320).
        if (!(ratio > 0.0 && ratio <= kMaxGratingRatio)) {
            issues.push_back({FieldIds::gratingDensity, "d/λ = " + num(ratio) + " is out of range: the model needs 0 < d/λ ≤ " + num(kMaxGratingRatio) + ". Raise N or lower λ.", "N"});
        } else {
            const double s = in.order * lam / d - std::sin(in.incidenceDeg * kDeg);
            if (std::fabs(s) > 1.0) {
                issues.push_back({FieldIds::order, "No real angle: |mλ/d − sin θᵢ| > 1.", "m"});
            } else if (in.lambda2Nm > 0.0) {
                const double lambda2 = in.lambda2Nm * 1e-9;
                const double ratio2 = d / lambda2;
                // allowedGratingOrders deliberately caps each wavelength at 2001 orders. Do not
                // keep λ₁'s report while silently dropping a numerically unenumerable λ₂ fan.
                if (!(ratio2 > 0.0 && ratio2 <= kMaxGratingRatio)) {
                    const std::string adjustment = ratio2 > kMaxGratingRatio
                        ? "Increase λ₂ or line density N to lower d/λ₂."
                        : "Decrease λ₂ or line density N to raise d/λ₂.";
                    issues.push_back({FieldIds::gratingLambda2,
                                      "d/λ₂ = " + describe(ratio2) + " is out of range: the model needs 0 < d/λ₂ ≤ " + num(kMaxGratingRatio) + ". " + adjustment,
                                      "λ₂"});
                }
            }
        }
    }
    if (!issues.empty())
        return paused(issues.front().label + " out of range", issues, {std::string("N = ") + describe(in.linesPerCm) + std::string(" lines/cm   λ = ") + describe(in.lambdaNm) + " nm", std::string("m = ") + describe(in.order) + std::string("   M = ") + describe(in.slits), std::string("ACTION: ") + issues.front().message},
                      guardText + "\n\nDiagram, chart and retained results show the last valid run.", ctx);

    const int m = static_cast<int>(std::lround(in.order));                // |m| ≤ 2·d/λ ≤ 2000 after the guard
    const double d = 0.01 / in.linesPerCm, lam = in.lambdaNm * 1e-9;
    const double ratio = d / lam;                                         // 0 < d/λ ≤ kMaxGratingRatio
    const double sinIncidence = std::sin(in.incidenceDeg * kDeg);
    const double sinTheta = m * lam / d - sinIncidence;
    const double angle = std::asin(sinTheta) / kDeg;
    // The same expression the angle comes from, so the derivative is taken on the real model rather
    // than on a hand-differentiated copy: d = 0.01/N moves with N, and θᵢ enters as −sin θᵢ.
    // A point that leaves the domain inside the step returns NaN and the estimate is reported invalid
    // instead of being clamped to a boundary value that looks like a result.
    const bool anySigma = in.sigmaLinesPerCm > 0.0 || in.sigmaLambdaNm > 0.0 || in.sigmaIncidenceDeg > 0.0;
    const UncertainEstimate orderEstimate = anySigma
        ? propagateUncertainty({in.linesPerCm, in.lambdaNm, in.incidenceDeg},
                               {in.sigmaLinesPerCm, in.sigmaLambdaNm, in.sigmaIncidenceDeg},
                               [m](const std::vector<double>& v) {
                                   // N and λ are measured from zero, so a leg that steps either negative is not
                                   // a point the model has anything to say about - d = 0.01/N is finite there,
                                   // which is exactly why the domain has to be checked and not just the result.
                                   if (!(v[0] > 0.0) || !(v[1] > 0.0)) return std::numeric_limits<double>::quiet_NaN();
                                   const double dd = 0.01 / v[0];                       // v[0] = N lines/cm
                                   const double sinT = m * v[1] * 1e-9 / dd - std::sin(v[2] * kDeg);
                                   return std::fabs(sinT) <= 1.0 ? std::asin(sinT) / kDeg
                                                                 : std::numeric_limits<double>::quiet_NaN();
                               })
        : UncertainEstimate{};
    const auto orders = allowedGratingOrders(in.linesPerCm, in.lambdaNm, in.incidenceDeg);
    // Every propagating order with the angle it lands at. The pattern is only symmetric at normal
    // incidence, so each order gets its own angle and orders without a real angle are left out.
    const auto angleOf = [&](int k) { return std::asin(std::clamp(k * lam / d - sinIncidence, -1.0, 1.0)) / kDeg; };
    const auto orderText = [&](int k) { return signedOrder(k) + std::string(" @ ") + signedAngle(angleOf(k)) + "°"; };
    constexpr std::size_t edge = 6;                                    // keep both ends when the list is long
    std::vector<std::string> orderTexts;
    if (orders.size() <= 2 * edge + 1) {
        for (int k : orders) orderTexts.push_back(orderText(k));
    } else {
        for (std::size_t i = 0; i < edge; ++i) orderTexts.push_back(orderText(orders[i]));
        orderTexts.push_back(std::string("… %MORE%(") + std::to_string(orders.size() - 2 * edge) + ") more");
        for (std::size_t i = orders.size() - edge; i < orders.size(); ++i) orderTexts.push_back(orderText(orders[i]));
    }

    ModelReport out;
    Report& rep = out.report;
    if (in.orderList) {
        // Second tab: the order table — every propagating order with the angle it lands at.
        std::vector<std::string> table;
        for (const std::string& text : orderTexts)                      // the elision line is the only entry that is not an order
            table.push_back(text.starts_with("…") ? text : std::string("m = ") + text);
        if (orders.empty()) table.push_back("no order propagates");
        else table.push_back(std::string("no real angle for m < ") + signedOrder(orders.front()) + std::string(" or m > ") + signedOrder(orders.back()));
        const auto propagates = [&](int k) { return std::binary_search(orders.begin(), orders.end(), k); };
        const bool hasPlus1 = propagates(1), hasMinus1 = propagates(-1), hasPlus2 = propagates(2);
        LcdRegister a;
        a.title = "ORDER TABLE";
        a.lines = table;
        a.resultLabel = "TOTAL ALLOWED PEAKS";
        a.resultValue = std::to_string(orders.size()) + " orders";
        LcdRegister b;
        b.title = "ANGULAR SEPARATION";
        b.lines = {hasPlus1 && hasMinus1 ? std::string("Δθ(±1) = θ₊₁ − θ₋₁ = ") + NF::fixed(angleOf(1) - angleOf(-1), 2) + "°"
                                         : std::string("Δθ(±1): order ") + signedOrder(hasPlus1 ? -1 : 1) + " has no real angle",
                   hasPlus1 && hasPlus2 ? std::string("θ₊₂ − θ₊₁ = ") + NF::fixed(angleOf(2) - angleOf(1), 2) + "°"
                                        : std::string("order ") + signedOrder(hasPlus1 ? 2 : 1) + " has no real angle",
                   "the angular step widens away from the normal", std::string("d/λ = ") + fx(d / lam)};
        b.resultLabel = "ORDER CAPACITY · d/λ";
        b.resultValue = fx(d / lam);
        rep.registers = {a, b};
        rep.notices = {interpretation(std::string("Every order sits where d(sin θₘ + sin θᵢ) = mλ: the step in sin θ is the constant λ/d, so the angular step widens away from the normal. An order propagates while −1 ≤ mλ/d − sin θᵢ ≤ 1, so d/λ = ") + fx(d / lam) + " and θᵢ fix how many can propagate."),
                       guard(guardText)};
        rep.headline = orders.empty() ? std::string("0 orders")
                                      : std::to_string(orders.size()) + std::string(" orders from ") + signedAngle(angleOf(orders.front())) + "° to " + signedAngle(angleOf(orders.back())) + "°";
        rep.retained = retained({std::string("N = ") + num(in.linesPerCm) + std::string(" lines/cm · λ = ") + NF::fixed(in.lambdaNm, 1) + " nm",
                                 std::string("M = ") + num(in.slits) + std::string(" · θᵢ = ") + num(in.incidenceDeg) + "°"}, "RETAINED ORDER COUNT", a.resultValue);
        rep.parameters = {{"N", num(in.linesPerCm) + " lines/cm"}, {"λ", num(in.lambdaNm) + " nm"}, {"m", std::to_string(m)},
                          {"M", num(in.slits)}, {"θᵢ", num(in.incidenceDeg) + " °"}, {"mode", "orders"}};
        if (in.lambda2Nm > 0.0) rep.parameters.push_back({"λ₂", num(in.lambda2Nm) + " nm"});

        ChartData& c = out.chart;
        c.xLabel = "θ (degrees)"; c.yLabel = "I / Imax";
        c.xMin = -90; c.xMax = 90; c.yMin = 0; c.yMax = 1; c.xTicks = 4; c.yTicks = 2; c.xDecimals = 0; c.yDecimals = 1;
        c.curve.reserve(1801);
        c.marker.reserve(orders.size());
        for (int k = 0; k <= 1800; ++k) {
            const double th = -90 + k * 0.1;
            c.curve.push_back({th, gratingIntensity(th, in.linesPerCm, in.lambdaNm, in.slits, in.incidenceDeg)});
        }
        for (int mm : orders) c.marker.push_back({angleOf(mm), 1.0});
        c.legend = std::to_string(orders.size()) + " principal maxima · every peak marked ●";
        return out;
    }
    LcdRegister a;
    a.title = "DENSITY + SPACING / SI";
    // The working line has to lead to the result: it carries the sign of m and, at oblique incidence, the
    // −sin θᵢ term of d(sin θₘ + sin θᵢ) = mλ. (It used to show |m|λ/d alone, which is not the sine of the angle.)
    const auto sineLine = [&](const std::string& symbol, double lambdaNm) {
        const std::string order = (m < 0 ? "−" : "") + num(std::fabs(m) * lambdaNm) + " nm / " + num(d * 1e9) + " nm";
        const std::string incidence = in.incidenceDeg == 0 ? std::string() : " − sin " + term(in.incidenceDeg) + "°";
        return symbol + " = " + order + incidence + " = " + num(m * lambdaNm * 1e-9 / d - sinIncidence);
    };
    a.lines = {"d = 0.01 / N", std::string(" = 0.01 / ") + num(in.linesPerCm) + " m", std::string(" = ") + NF::scientific(d, 4) + " m",
               in.incidenceDeg == 0 ? "d sin θₘ = mλ" : "d (sin θₘ + sin θᵢ) = mλ",
               sineLine("sin " + orderSymbol(m), in.lambdaNm)};
    if (in.lambda2Nm > 0.0)
        a.lines.push_back(std::string("λ₂ = ") + num(in.lambda2Nm) + " nm · " + sineLine("sin θ₂", in.lambda2Nm));
    a.resultLabel = std::string("ORDER ") + (m > 0 ? "+" : "") + std::to_string(m) + " ANGLE";
    a.resultValue = (m == 0 ? fx(0.0) : NF::signedFixed(angle)) + "°";
    // The uncertainty rides with the value, the way the six experiments that already carry one do it.
    if (orderEstimate.valid && anySigma) {
        a.resultValue += std::string(" ± ") + num(orderEstimate.standardUncertainty) + "°";
        a.extraLines.push_back(std::string("σ(θₘ) = ") + num(orderEstimate.standardUncertainty) + "° (1σ)");
    }
    LcdRegister b;
    b.title = "PROPAGATING ORDERS";
    // The same elision as the order table: a grating with hundreds of orders must not fill the register.
    std::string list;
    if (orders.size() <= 2 * edge + 1) {
        for (std::size_t i = 0; i < orders.size(); ++i) list += (i ? ", " : "") + std::to_string(orders[i]);
    } else {
        for (std::size_t i = 0; i < edge; ++i) list += (i ? ", " : "") + std::to_string(orders[i]);
        list += std::string(", … %MORE%(") + std::to_string(orders.size() - 2 * edge) + ") more";
        for (std::size_t i = orders.size() - edge; i < orders.size(); ++i) list += ", " + std::to_string(orders[i]);
    }
    // At oblique incidence the bound is not |m| ≤ d/λ: the allowed range of m shifts with sin θᵢ.
    b.lines = {in.incidenceDeg == 0 ? std::string("|m| ≤ floor(d/λ) = ") + std::to_string(static_cast<int>(std::floor(ratio + 1e-9)))
                                    : std::string("−1 ≤ mλ/d − sin θᵢ ≤ 1"),
               std::string("m = ") + list};
    b.resultLabel = "TOTAL ALLOWED PEAKS";
    b.resultValue = std::to_string(orders.size()) + " orders";
    rep.registers = {a, b};
    std::string angles;
    for (std::size_t i = 0; i < orderTexts.size(); ++i) angles += (i ? ", " : "") + orderTexts[i];
    const std::string limits = orders.empty() ? std::string() : std::string("; no real angle for m < ") + signedOrder(orders.front()) + " or m > " + signedOrder(orders.back());
    std::string orderExplanation = std::string("The zero order is undeviated. Order angles: ") + angles + limits + ".";
    if (in.lambda2Nm > 0.0) {
        const double sinTheta2 = m * in.lambda2Nm * 1e-9 / d - sinIncidence;
        if (std::fabs(sinTheta2) > 1.0)
            orderExplanation += std::string(" Selected order m = ") + signedOrder(m) +
                " does not propagate for λ₂; the colored comparison still shows the other allowed λ₂ orders.";
    }
    rep.notices = {interpretation(orderExplanation), guard(guardText)};
    rep.headline = orderSymbol(m) + " = " + a.resultValue;
    rep.retained = retained({std::string("N = ") + num(in.linesPerCm) + std::string(" lines/cm · λ = ") + NF::fixed(in.lambdaNm, 1) + " nm", std::string("m = ") + std::to_string(m) + std::string(" · M = ") + num(in.slits)}, "RETAINED ORDER ANGLE", a.resultValue);
    rep.parameters = {{"N", num(in.linesPerCm) + " lines/cm"}, {"λ", num(in.lambdaNm) + " nm"}, {"m", std::to_string(m)}, {"M", num(in.slits)},
                      {"θᵢ", num(in.incidenceDeg) + " °"}, {"mode", "transmission"}};
    if (in.lambda2Nm > 0.0) rep.parameters.push_back({"λ₂", num(in.lambda2Nm) + " nm"});

    ChartData& c = out.chart;
    c.xLabel = "θ (degrees)"; c.yLabel = "I / Imax";
    c.xMin = -90; c.xMax = 90; c.yMin = 0; c.yMax = 1; c.xTicks = 4; c.yTicks = 2; c.xDecimals = 0; c.yDecimals = 1;
    c.curve.reserve(1801);
    for (int k = 0; k <= 1800; ++k) {
        const double th = -90 + k * 0.1;
        c.curve.push_back({th, gratingIntensity(th, in.linesPerCm, in.lambdaNm, in.slits, in.incidenceDeg)});
    }
    c.marker = {{angle, 1.0}};
    c.legend = std::string("M = ") + num(in.slits) + std::string(" slits · no envelope   ● order ") + std::string(m > 0 ? "+" : "") + std::to_string(m) + std::string(" @ ") + num(in.lambdaNm) + " nm";
    if (in.lambda2Nm > 0.0) {
        const double lam2 = in.lambda2Nm * 1e-9;
        const double sinTheta2 = m * lam2 / d - std::sin(in.incidenceDeg * kDeg);
        const bool secondPropagates = std::fabs(sinTheta2) <= 1.0;
        c.curve2.reserve(1801);
        for (int k = 0; k <= 1800; ++k) {
            const double th = -90 + k * 0.1;
            c.curve2.push_back({th, gratingIntensity(th, in.linesPerCm, in.lambda2Nm, in.slits, in.incidenceDeg)});
        }
        double angle2 = 0.0;
        if (secondPropagates) {
            angle2 = std::asin(sinTheta2) / kDeg;
            c.marker.push_back({angle2, 1.0});
        }
        c.legend2 = std::string("M = ") + num(in.slits) + std::string(" slits · ● order ") + std::string(m > 0 ? "+" : "") + std::to_string(m) + std::string(" @ ") + num(in.lambda2Nm) + " nm" +
                    (secondPropagates ? "" : "  (λ₂ order does not propagate)");
        // Overlap flag: Rayleigh — the λ₂ peak falls inside the first minimum of the λ₁ peak.
        if (secondPropagates) {
            const double sep = std::fabs(angle - angle2);                 // degrees
            // The first minimum of a principal maximum lies λ/(M·d) away in sin θ, which is
            // λ/(M·d·cos θ) in angle: the half-width. Compare it with the separation, both in degrees.
            const double sinStep = lam / (in.slits * d);
            const double sinMinimum = sinTheta + (sinTheta2 >= sinTheta ? sinStep : -sinStep);
            const double halfWidth = std::fabs(std::asin(std::clamp(sinMinimum, -1.0, 1.0)) / kDeg - angle);
            if (sep < halfWidth * (1.0 - 1e-12)) {                        // exactly at the limit is "just resolved"
                rep.notices.push_back(interpretation(std::string("Overlap warning: order m = ") + std::to_string(m) +
                    std::string(" for λ₁ = ") + num(in.lambdaNm) + std::string(" nm and λ₂ = ") + num(in.lambda2Nm) + " nm are separated by only " +
                    NF::fixed(sep, 2) + "°, less than the " + NF::fixed(halfWidth, 2) +
                    "° half-width of the λ₁ peak — peaks may not be resolved."));
            }
        }
    }
    return out;
}

// ================================================================================ single slit
double singleSlitIntensity(double thetaDeg, double widthMm, double lambdaNm) {
    if (!std::isfinite(thetaDeg) || !std::isfinite(widthMm) || !std::isfinite(lambdaNm) || widthMm <= 0.0 || lambdaNm <= 0.0)
        return std::numeric_limits<double>::quiet_NaN();
    const double beta = std::numbers::pi * widthMm * 1e-3 * std::sin(thetaDeg * kDeg) / (lambdaNm * 1e-9);
    return std::fabs(beta) < 1e-9 ? 1.0 : std::pow(std::sin(beta) / beta, 2);
}

ModelReport singleSlit(const SingleSlitInput& in, const ReportContext& ctx) {
    std::vector<FieldIssue> issues;
    if (!std::isfinite(in.widthMm) || in.widthMm <= 0) issues.push_back({FieldIds::slitWidth, "Enter a finite slit width a > 0 mm.", "a"});
    if (!std::isfinite(in.lambdaNm) || in.lambdaNm <= 0) issues.push_back({FieldIds::wavelength, "Enter a finite wavelength λ > 0 nm.", "λ"});
    if (!std::isfinite(in.screenM) || in.screenM <= 0) issues.push_back({FieldIds::screenDistance, "Enter a finite screen distance L > 0 m.", "L"});
    if (!std::isfinite(in.sigmaWidthMm) || in.sigmaWidthMm < 0) issues.push_back({FieldIds::sigmaSlitWidth, "Enter σ(a) ≥ 0 mm.", "σ(a)"});
    if (!std::isfinite(in.sigmaLambdaNm) || in.sigmaLambdaNm < 0) issues.push_back({FieldIds::sigmaSingleSlitLambda, "Enter σ(λ) ≥ 0 nm.", "σ(λ)"});
    if (issues.empty() && in.lambdaNm * 1e-9 / (in.widthMm * 1e-3) >= 1.0)
        issues.push_back({FieldIds::slitWidth, "No finite first minimum on the screen: λ/a must be < 1.", "a"});
    const std::string guardText = "At β = 0 use the limit I/I₀ = 1, not 0/0. A finite first minimum on the screen requires λ/a < 1.";
    if (!issues.empty())
        return paused(issues.front().label + " out of range", issues, {std::string("a = ") + describeFixed(in.widthMm, 4) + std::string(" mm   λ = ") + describe(in.lambdaNm) + " nm", std::string("L = ") + describe(in.screenM) + " m", std::string("ACTION: ") + issues.front().message},
                      guardText + "\n\nDiagram, chart and retained results show the last valid run.", ctx);

    const double a = in.widthMm * 1e-3, lam = in.lambdaNm * 1e-9;
    const double s1 = lam / a;
    const double theta = std::asin(s1) / kDeg;
    // Item 13: exact vs small-angle approximation for the central maximum width
    const double w = in.exactGeometry
        ? 2 * in.screenM * std::tan(theta * kDeg)          // exact: w = 2L·tan(asin(λ/a))
        : 2 * in.screenM * (lam / a);                      // small-angle: w ≈ 2L·λ/a

    // θ₁ = asin(λ/a) is the number a student reports, so it carries the propagated σ. It is taken on
    // the expression the angle actually comes from rather than a hand-differentiated copy, the way the
    // grating does it.
    //
    // a and λ are both measured from zero and both enter as λ/a, so the guard is on the ratio: checking
    // a > 0 and λ > 0 separately would still allow an input range whose ratio crosses 1, where asin has
    // no real value and the model has nothing to say. The check covers the whole plausible range,
    // nominal ± 1σ, because the difference step is only σ/1000 and would not reach the bound.
    const bool anySigma = in.sigmaWidthMm > 0.0 || in.sigmaLambdaNm > 0.0;
    const UncertainEstimate firstMinimumEstimate = anySigma
        ? propagateUncertainty({in.widthMm, in.lambdaNm}, {in.sigmaWidthMm, in.sigmaLambdaNm},
                               [](const std::vector<double>& v) {
                                   const double s = v[1] * 1e-9 / (v[0] * 1e-3);
                                   return s > 0.0 && s < 1.0 ? std::asin(s) / kDeg
                                                             : std::numeric_limits<double>::quiet_NaN();
                               },
                               [](const std::vector<double>& v, const std::vector<double>& sg) {
                                   const auto ratio = [](double widthMm, double lambdaNm) {
                                       return lambdaNm * 1e-9 / (widthMm * 1e-3);
                                   };
                                   return ratio(v[0] - sg[0], v[1] + sg[1]) < 1.0 &&
                                          ratio(v[0] + sg[0], v[1] - sg[1]) > 0.0;
                               })
        : UncertainEstimate{};

    ModelReport out;
    Report& rep = out.report;
    if (in.geometry) {
        // Second tab: the screen itself — where each minimum lands, not the intensity envelope.
        auto yAt = [&](int k) {
            const double sinTheta = k * lam / a;
            if (sinTheta >= 1.0) return std::numeric_limits<double>::quiet_NaN();
            return in.exactGeometry ? in.screenM * std::tan(std::asin(sinTheta)) : in.screenM * sinTheta;
        };
        auto orderPosition = [&](int k, double y) {
            return std::isfinite(y) ? std::string("y") + sub(k) + " = ±" + fx(y * 1e3) + " mm"
                                    : std::string("m = ") + std::to_string(k) + " has no finite screen minimum (mλ/a ≥ 1)";
        };
        const double y1 = yAt(1), y2 = yAt(2), y3 = yAt(3);
        const double sideSin = (4.493409457909064 / std::numbers::pi) * lam / a;
        const double sideY = sideSin < 1.0
            ? (in.exactGeometry ? in.screenM * std::tan(std::asin(sideSin)) : in.screenM * sideSin)
            : std::numeric_limits<double>::quiet_NaN();
        LcdRegister r1;
        r1.title = "MINIMA ON THE SCREEN";
        r1.lines = {in.exactGeometry ? "Exact: yₘ = L tan θₘ, sin θₘ = mλ/a" : "Small-angle: yₘ ≈ mLλ/a",
                    orderPosition(1, y1), orderPosition(2, y2), orderPosition(3, y3)};
        r1.resultLabel = "SCREEN POSITION · y₁";
        r1.resultValue = fx(y1 * 1e3) + " mm";
        LcdRegister r2;
        r2.title = "CENTRAL LOBE / SIDE LOBE";
        r2.lines = {std::string(in.exactGeometry ? "w = 2L tan θ₁ = " : "w ≈ 2L λ/a = ") + fx(w * 1e3) + " mm", "w = 2 y₁",
                    std::isfinite(sideY) ? "First side maximum: tan β = β, β = 4.4934" : "First side maximum has no finite screen position"};
        r2.resultLabel = "FIRST SIDE-MAXIMUM POSITION";
        r2.resultValue = std::isfinite(sideY) ? fx(sideY * 1e3) + " mm" : "not on screen";
        rep.registers = {r1, r2};
        const std::string spacingNote = std::isfinite(y2)
            ? std::string("y₂ − y₁ = ") + fx((y2 - y1) * 1e3) + " mm"
            : "higher minima beyond m = 1 do not propagate";
        rep.notices = {interpretation(std::string("The first dark fringe is at y₁ = ±") + fx(y1 * 1e3) + " mm; " + spacingNote +
                                      ". The central lobe is twice as wide as a side lobe."),
                       guard(guardText)};
        rep.headline = std::string("y₁ = ±") + fx(y1 * 1e3) + " mm";
        rep.retained = retained({std::string("a = ") + NF::fixed(in.widthMm, 4) + std::string(" mm · λ = ") + NF::fixed(in.lambdaNm, 1) + " nm",
                                 std::string("L = ") + NF::fixed(in.screenM, 4) + " m"}, "RETAINED FIRST MINIMUM POSITION", r1.resultValue);
        rep.parameters = {{"a", num(in.widthMm) + " mm"}, {"λ", num(in.lambdaNm) + " nm"}, {"L", num(in.screenM) + " m"}, {"mode", "geometry"}};

        ChartData& c = out.chart;
        c.xLabel = "m (order)"; c.yLabel = "yₘ (mm)";
        const int maxOrder = static_cast<int>(std::clamp(std::ceil(a / lam) - 1.0, 1.0, 5.0));
        double maxY = y1;
        for (int k = 2; k <= maxOrder; ++k) maxY = std::max(maxY, yAt(k));
        c.xMin = 0; c.xMax = maxOrder; c.yMin = 0; c.yMax = maxY * 1e3 * 1.05;
        c.xTicks = maxOrder; c.yTicks = 2; c.xDecimals = 0; c.yDecimals = 1;
        for (int k = 0; k <= maxOrder; ++k) c.curve.push_back({double(k), k == 0 ? 0.0 : yAt(k) * 1e3});
        c.marker = {{1.0, y1 * 1e3}};
        c.markerLabel = std::string("y₁ = ±") + fx(y1 * 1e3) + " mm (first minimum)";
        c.legend = "yₘ vs order · yₘ ≈ m y₁   ● first minimum";
        return out;
    }
    LcdRegister r1;
    r1.title = "FIRST MINIMUM";
    r1.mode = "°";
    r1.lines = {"a sin θ₁ = λ", std::string("sin θ₁ = ") + NF::scientificCompact(lam) + std::string(" / ") + NF::scientificCompact(a), std::string("θ₁ = asin(") + NF::general(s1, 6) + ")"};
    r1.resultLabel = "FIRST DARK ANGLE · θ₁";
    r1.resultValue = fx(theta) + "°";
    if (firstMinimumEstimate.valid) {
        r1.resultValue += std::string(" ± ") + num(firstMinimumEstimate.standardUncertainty) + "°";
        r1.extraLines.push_back(std::string("σ(θ₁) = ") + num(firstMinimumEstimate.standardUncertainty) + "° (1σ)");
    }
    LcdRegister r2;
    r2.title = "CENTRAL MAXIMUM";
    r2.lines = {std::string("w = ") + (in.exactGeometry ? "2L tan θ₁" : "≈ 2L λ/a"),
                std::string(" = 2 × ") + num(in.screenM) + std::string(" × ") + (in.exactGeometry ? std::string("tan(") + fx(theta) + "°)" : "λ/a"),
                std::string(" = ") + NF::fixed(w, 9) + " m"};
    r2.resultLabel = "FULL WIDTH ON SCREEN";
    r2.resultValue = fx(w * 1e3) + " mm";
    rep.registers = {r1, r2};
    rep.notices = {interpretation(std::string("The central lobe spans the first minima at ±") + fx(w * 1e3 / 2) + " mm. Side lobes diminish; the first side maximum is only about 4.7% of I₀."), guard(guardText)};
    rep.headline = std::string("θ₁ = ") + fx(theta) + "°";
    if (firstMinimumEstimate.valid) rep.headline += std::string(" ± ") + num(firstMinimumEstimate.standardUncertainty) + "°";
    rep.retained = retained({std::string("a = ") + NF::fixed(in.widthMm, 4) + std::string(" mm · λ = ") + NF::fixed(in.lambdaNm, 1) + " nm", std::string("L = ") + NF::fixed(in.screenM, 4) + " m"}, "RETAINED FIRST DARK ANGLE", r1.resultValue);
    rep.parameters = {{"a", num(in.widthMm) + " mm"}, {"λ", num(in.lambdaNm) + " nm"}, {"L", num(in.screenM) + " m"}, {"mode", "intensity"}};

    ChartData& c = out.chart;
    c.xLabel = "θ (degrees)"; c.yLabel = "I / I₀";
    // ±4.2θ₁ shows the first side lobes; the central-lobe zoom trades them for a bigger
    // central maximum. The frame never leaves |θ| <= 90°: as λ/a -> 1 the first minimum runs
    // to grazing incidence and an unclamped span would fold the pattern back on itself.
    const double span = in.centralZoom ? 1.6 : 4.2;
    const double range = std::min(90.0, std::max(0.3, std::round(span * theta * 10) / 10));
    c.xMin = -range; c.xMax = range; c.yMin = 0; c.yMax = 1; c.xTicks = 4; c.yTicks = 2; c.xDecimals = 1; c.yDecimals = 1;
    c.curve.reserve(801);
    for (int k = 0; k <= 800; ++k) {
        const double th = -range + 2 * range * k / 800.0;
        c.curve.push_back({th, singleSlitIntensity(th, in.widthMm, in.lambdaNm)});
    }
    c.marker = {{theta, 0.0}, {-theta, 0.0}, {0.0, 1.0}};
    c.markerLabel = std::string("θ₁ = ") + fx(theta) + "° · I = 0 (first minimum)";
    c.legend = "sinc² intensity   ● first minima ±θ₁ · central maximum";
    return out;
}

// ================================================================================ Malus' law and Brewster's angle
ModelReport polarization(const PolarizationInput& in, const ReportContext& ctx) {
    std::vector<FieldIssue> issues;
    if (in.brewster) {
        if (!std::isfinite(in.incidenceAngleDeg) || in.incidenceAngleDeg < 0 || in.incidenceAngleDeg > 90)
            issues.push_back({FieldIds::polarIncidenceAngle, "Enter 0° ≤ θᵢ ≤ 90°.", "θᵢ"});
    } else {
        if (!std::isfinite(in.incidentIntensity) || in.incidentIntensity < 0)
            issues.push_back({FieldIds::incidentIntensity, "Enter Iᵢₙ ≥ 0.", "Iᵢₙ"});
        if (!std::isfinite(in.angleDeg) || in.angleDeg < 0 || in.angleDeg > 90)
            issues.push_back({FieldIds::relativeAngle, "Enter 0° ≤ θ ≤ 90°.", "θ"});
        if (!std::isfinite(in.middleAngleDeg) || in.middleAngleDeg < 0 || in.middleAngleDeg > 90)
            issues.push_back({FieldIds::polarMiddleAngle, "Enter 0° ≤ θ₂ ≤ 90° for the middle polarizer.", "θ₂"});
        if (in.wavePlate < 0 || in.wavePlate > 2)
            issues.push_back({FieldIds::polarPlateAxis, "Select a wave plate: none, quarter-wave or half-wave.", "plate"});
        if (!std::isfinite(in.plateAxisDeg) || in.plateAxisDeg < 0 || in.plateAxisDeg > 90)
            issues.push_back({FieldIds::polarPlateAxis, "Enter 0° ≤ θp ≤ 90° for the plate axis.", "θp"});
    }
    if (!std::isfinite(in.n1) || in.n1 <= 0) issues.push_back({FieldIds::refractiveIndex1, "Enter n₁ > 0.", "n₁"});
    if (!std::isfinite(in.n2) || in.n2 <= 0) issues.push_back({FieldIds::refractiveIndex2, "Enter n₂ > 0.", "n₂"});
    if (!in.brewster && (!std::isfinite(in.sigmaAngleDeg) || in.sigmaAngleDeg < 0))
        issues.push_back({FieldIds::sigmaPolarAngle, "Enter σ(θ) ≥ 0°.", "σ(θ)"});
    if (!std::isfinite(in.sigmaN1) || in.sigmaN1 < 0) issues.push_back({FieldIds::sigmaPolarIndex1, "Enter σ(n₁) ≥ 0.", "σ(n₁)"});
    if (!std::isfinite(in.sigmaN2) || in.sigmaN2 < 0) issues.push_back({FieldIds::sigmaPolarIndex2, "Enter σ(n₂) ≥ 0.", "σ(n₂)"});
    const std::string guardText = in.brewster
        ? "Require 0° ≤ θᵢ ≤ 90° and n₁, n₂ > 0. Brewster assumes transparent, nonmagnetic media."
        : "Require Iᵢₙ ≥ 0, 0° ≤ θ, θ₂ ≤ 90°, and n₁, n₂ > 0. Brewster assumes transparent, nonmagnetic media.";
    if (!issues.empty()) {
        const std::vector<std::string> failedInputs = in.brewster
            ? std::vector<std::string>{std::string("θᵢ = ") + describe(in.incidenceAngleDeg) + "°",
                                      std::string("n₁ = ") + describe(in.n1) + std::string("   n₂ = ") + describe(in.n2),
                                      std::string("ACTION: ") + issues.front().message}
            : std::vector<std::string>{std::string("Iᵢₙ = ") + describe(in.incidentIntensity) + std::string(" W/m² · θ = ") + describe(in.angleDeg) + "°",
                                      std::string("θ₂ = ") + describe(in.middleAngleDeg) + std::string("°   n₁ = ") + describe(in.n1) + std::string("   n₂ = ") + describe(in.n2),
                                      std::string("ACTION: ") + issues.front().message};
        return paused(issues.front().label + " out of range", issues, failedInputs,
                      guardText + "\n\nDiagram, chart and retained results show the last valid run.", ctx);
    }

    const double i0 = in.unpolarized ? in.incidentIntensity / 2 : in.incidentIntensity;
    // Three polarizers: P1 leaves I₀, the middle polarizer at θ₂ leaves I₁ = I₀ cos²θ₂, and the
    // analyzer at θ (both measured from P1's axis) applies Malus' law to I₁ with the relative angle
    // θ − θ₂ between the middle and analyzer axes. With a wave plate between P1 and the middle
    // polarizer, I₁ is instead the projection of the plate's output field (computed below); the
    // analyzer step is unchanged because the middle polarizer re-linearizes the state along θ₂.
    const double cos2Middle = std::pow(std::cos(in.middleAngleDeg * kDeg), 2);
    // Wave plate between P1 and the middle polarizer: P1 leaves the field linearly polarized along
    // its axis, E = (√I₀, 0), and the plate's Jones matrix (fast axis θp from P1, retardance Γ =
    // 90° quarter-wave / 180° half-wave) transforms that state without loss. The middle polarizer
    // then projects the output field, I₁ = |â₂·E|²; with no plate this reduces to I₀·cos²θ₂.
    const bool hasPlate = in.wavePlate == 1 || in.wavePlate == 2;
    std::complex<double> plateEx{0.0, 0.0}, plateEy{0.0, 0.0};
    double i1 = i0 * cos2Middle;
    if (hasPlate) {
        const double gamma = in.wavePlate == 1 ? std::numbers::pi / 2 : std::numbers::pi;
        const double thp = in.plateAxisDeg * kDeg;
        const double c = std::cos(thp), s = std::sin(thp);
        const std::complex<double> fast = std::polar(1.0, gamma / 2), slow = std::polar(1.0, -gamma / 2);
        const double amp = std::sqrt(i0);
        const std::complex<double> rotatedEx = fast * (c * amp), rotatedEy = slow * (-s * amp);
        plateEx = c * rotatedEx - s * rotatedEy;
        plateEy = s * rotatedEx + c * rotatedEy;
        const double mid = in.middleAngleDeg * kDeg;
        i1 = std::norm(std::cos(mid) * plateEx + std::sin(mid) * plateEy);
        if (i1 < 1e-12) i1 = 0.0;   // exact nulls (e.g. half-wave plate at 45°) leave ~1e-30, not a reading
    }
    // The state after the plate, named from its Stokes parameters: azimuth ψ = ½·atan2(S2, S1) and
    // the semi-axis ratio from S0 and √(S1² + S2²). Circular and linear are the ratio's two extremes.
    const std::string plateName = in.wavePlate == 1 ? "quarter-wave plate" : "half-wave plate";
    std::string plateStateText;
    if (hasPlate) {
        if (i0 <= 0.0) {
            plateStateText = "no light (I₀ = 0)";
        } else {
            const double eXm = std::norm(plateEx), eYm = std::norm(plateEy);
            const double s1 = eXm - eYm;
            const double s2 = 2.0 * (plateEx.real() * plateEy.real() + plateEx.imag() * plateEy.imag());
            const double s0 = eXm + eYm;
            const double linearPart = std::hypot(s1, s2);
            const double semiMajorSq = (s0 + linearPart) / 2, semiMinorSq = std::max(0.0, (s0 - linearPart) / 2);
            const double axisRatio = semiMajorSq > 0 ? std::sqrt(semiMinorSq / semiMajorSq) : 0.0;
            double azimuthDeg = 0.5 * std::atan2(s2, s1) / kDeg;
            while (azimuthDeg < 0) azimuthDeg += 180.0;
            while (azimuthDeg >= 180.0) azimuthDeg -= 180.0;
            if (axisRatio < 1e-6)
                plateStateText = "linear polarization at " + fx(azimuthDeg) + "°";
            else if (axisRatio > 1.0 - 1e-6)
                plateStateText = "circular polarization";
            else
                plateStateText = "elliptical polarization (axis ratio " + fx(axisRatio) + ", azimuth " + fx(azimuthDeg) + "°)";
        }
    }
    const double relAngleDeg = in.angleDeg - in.middleAngleDeg;
    const double c2 = std::pow(std::cos(relAngleDeg * kDeg), 2);
    const double out2 = i1 * c2 < 1e-12 ? 0.0 : i1 * c2;   // clamp tiny floating-point residual at θ − θ₂ = 90°
    const double brewster = std::atan(in.n2 / in.n1) / kDeg;
    const bool matchedMedia = in.n1 == in.n2;

    // Malus' law is I = I₁ cos²(θ − θ₂), so σ(I) = I₁·|sin 2(θ − θ₂)|·σθ (radians). θ is bounded to
    // the guarded [0°, 90°] range, so a σ larger than the distance to either end has no meaning:
    // outside that window the analyser angle is not something the model describes, and the estimate
    // is refused rather than clamped to an endpoint whose derivative is zero.
    const UncertainEstimate analyzerEstimate = !in.brewster && in.sigmaAngleDeg > 0.0
        ? propagateUncertainty({in.angleDeg}, {in.sigmaAngleDeg},
                               [i1, middle = in.middleAngleDeg](const std::vector<double>& v) {
                                   return i1 * std::pow(std::cos((v[0] - middle) * kDeg), 2);
                               },
                               [](const std::vector<double>& v, const std::vector<double>& s) {
                                   return v[0] - s[0] >= 0.0 && v[0] + s[0] <= 90.0;
                               })
        : UncertainEstimate{};

    // Brewster's angle is atan(n₂/n₁), which only needs both indices positive. Their ranges have to
    // stay positive: a σ that reaches zero takes the model through its singular point at n₁ = 0.
    const bool anyIndexSigma = in.sigmaN1 > 0.0 || in.sigmaN2 > 0.0;
    const UncertainEstimate brewsterEstimate = !matchedMedia && anyIndexSigma
        ? propagateUncertainty({in.n1, in.n2}, {in.sigmaN1, in.sigmaN2},
                               [](const std::vector<double>& v) {
                                   return v[0] > 0.0 && v[1] > 0.0 ? std::atan(v[1] / v[0]) / kDeg
                                                                   : std::numeric_limits<double>::quiet_NaN();
                               },
                               [](const std::vector<double>& v, const std::vector<double>& s) {
                                   return v[0] - s[0] > 0.0 && v[1] - s[1] > 0.0;
                               })
        : UncertainEstimate{};
    auto medium = [](double n) { return std::fabs(n - 1.0) < 1e-6 ? "AIR" : std::fabs(n - 1.5) < 1e-6 ? "GLASS" : std::fabs(n - 1.333) < 1e-3 ? "WATER" : "MEDIUM"; };

    ModelReport out;
    Report& rep = out.report;
    if (in.brewster) {
        // Second tab: the interface at Brewster, with Fresnel reflectances instead of Malus' law.
        struct FresnelValues { double rs = 0.0, rp = 0.0, thetaT = 0.0; bool totalInternalReflection = false; };
        const auto fresnel = [&](double th) {                         // unpolarized light, n₁ → n₂
            FresnelValues values;
            if (in.n1 == in.n2) {
                values.thetaT = th;
                return values;                                        // no index discontinuity: no reflection or TIR
            }
            const double sinT = (in.n1 / in.n2) * std::sin(th);
            const double criticalAngle = in.n1 > in.n2 ? std::asin(in.n2 / in.n1) : 0.0;
            const double criticalTolerance = 8.0 * std::numeric_limits<double>::epsilon();
            if (in.n1 > in.n2 && th > criticalAngle + criticalTolerance) {
                values.rs = values.rp = 1.0;
                values.totalInternalReflection = true;
                return values;
            }
            values.thetaT = std::asin(std::clamp(sinT, -1.0, 1.0));
            const double c = std::cos(th), ct = std::cos(values.thetaT);
            const double as = (in.n1 * c - in.n2 * ct) / (in.n1 * c + in.n2 * ct);
            const double ap = (in.n2 * c - in.n1 * ct) / (in.n2 * c + in.n1 * ct);
            values.rs = as * as;
            values.rp = ap * ap;
            return values;
        };
        const double thB = std::atan(in.n2 / in.n1);
        const FresnelValues atBrewster = fresnel(thB);
        const FresnelValues atIncidence = fresnel(in.incidenceAngleDeg * kDeg);
        const double rsB = atBrewster.rs, rpB = atBrewster.rp;
        const double r0 = std::pow((in.n1 - in.n2) / (in.n1 + in.n2), 2);
        LcdRegister a;
        if (matchedMedia) {
            a.title = "MATCHED MEDIA / NO INTERFACE";
            a.lines = {"n₁ = n₂: no refractive-index discontinuity",
                       "R_p = R_s = 0 at every incidence",
                       "θB is not unique for matched media"};
            a.resultLabel = "BREWSTER ANGLE NOT UNIQUE";
            a.resultValue = "not unique";
        } else {
            a.title = std::string("BREWSTER / ") + medium(in.n1) + std::string(" → ") + medium(in.n2);
            a.lines = {std::string("tan θB = n₂ / n₁ = ") + NF::fixed(in.n2, 4) + std::string(" / ") + NF::fixed(in.n1, 4),
                       std::string("θB = atan(") + NF::fixed(in.n2 / in.n1, 6) + std::string(") = ") + fx(brewster) + "°",
                       std::string("θt at Brewster = ") + fx(atBrewster.thetaT / kDeg) + "°",
                       "at θB, reflected and refracted rays are perpendicular"};
            a.resultLabel = "INCIDENCE FROM NORMAL";
            a.resultValue = fx(brewster) + "°";
            if (brewsterEstimate.valid) {
                a.resultValue += std::string(" ± ") + num(brewsterEstimate.standardUncertainty) + "°";
                a.extraLines.push_back(std::string("σ(θB) = ") + num(brewsterEstimate.standardUncertainty) + "° (1σ)");
            }
        }
        LcdRegister b;
        b.title = "FRESNEL AT θᵢ";
        b.lines = {std::string("θᵢ = ") + fx(in.incidenceAngleDeg) + "°",
                   std::string("R_p(θᵢ) = ") + fx(atIncidence.rp) + "   (p-polarized)",
                   std::string("R_s(θᵢ) = ") + fx(atIncidence.rs) + "   (s-polarized)",
                   std::string("R_unpolarized(θᵢ) = ") + fx((atIncidence.rs + atIncidence.rp) / 2),
                   atIncidence.totalInternalReflection ? std::string("total internal reflection")
                                                       : std::string("θt = ") + fx(atIncidence.thetaT / kDeg) + "°",
                   matchedMedia ? std::string("matched media: R_p = R_s = 0 at every angle")
                                : std::string("at θB: R_p = ") + fx(rpB) + " · R_s = " + fx(rsB),
                   std::string("at normal incidence R = ") + fx(r0)};
        b.resultLabel = "s-POLARIZED REFLECTANCE · Rs(θᵢ)";
        b.resultValue = fx(atIncidence.rs);
        rep.registers = {a, b};
        const std::string interpretationText = matchedMedia
            ? "Equal refractive indices mean there is no optical boundary: R_p = R_s = 0 for every incidence angle, so θB is not unique."
            : std::string("The selected incidence is θᵢ = ") + fx(in.incidenceAngleDeg) + "°. At this angle R_p = " + fx(atIncidence.rp) + " and R_s = " + fx(atIncidence.rs) +
                  ". At the Brewster reference θB = " + fx(brewster) + "°, R_p falls to " + fx(rpB) + " while R_s remains " + fx(rsB) +
                  "; the reflected and refracted rays are perpendicular at θB.";
        rep.notices = {interpretation(interpretationText), guard(guardText)};
        rep.headline = matchedMedia
            ? "Matched media · R_p = R_s = 0 at every incidence"
            : std::string("θB = ") + fx(brewster) + std::string("° · R_p(θᵢ) = ") + fx(atIncidence.rp);
        if (!matchedMedia && brewsterEstimate.valid)
            rep.headline += std::string(" · σ(θB) = ") + num(brewsterEstimate.standardUncertainty) + "°";
        rep.retained = retained({std::string("n₁ = ") + num(in.n1) + std::string(" · n₂ = ") + num(in.n2),
                                 std::string("θᵢ = ") + num(in.incidenceAngleDeg) + "°"},
                                matchedMedia ? "RETAINED INCIDENCE" : "RETAINED BREWSTER ANGLE",
                                matchedMedia ? fx(in.incidenceAngleDeg) + "°" : a.resultValue);
        rep.parameters = {{"n₁", num(in.n1)}, {"n₂", num(in.n2)}, {"θᵢ", num(in.incidenceAngleDeg)},
                          {"mode", "brewster"}};

        ChartData& c = out.chart;
        c.xLabel = "θ (degrees)"; c.yLabel = "R";
        c.xMin = 0; c.xMax = 90; c.yMin = 0; c.yMax = 1; c.xTicks = 3; c.yTicks = 2; c.xDecimals = 0; c.yDecimals = 1;
        c.curve.reserve(181);
        c.curve2.reserve(181);
        for (int k = 0; k <= 180; ++k) {
            const FresnelValues values = fresnel(k * 0.5 * kDeg);
            c.curve.push_back({k * 0.5, values.rp});
            c.curve2.push_back({k * 0.5, values.rs});
        }
        if (matchedMedia) {
            c.marker = {{in.incidenceAngleDeg, atIncidence.rp}};
            c.legend = "Matched media: R_p(θ) = R_s(θ) = 0 at every incidence";
            c.legend2 = "No unique Brewster angle when n₁ = n₂";
        } else {
            c.marker = {{brewster, rpB}, {in.incidenceAngleDeg, atIncidence.rp}};
            c.legend = std::string("R_p(θ) reaches 0 at θB = ") + fx(brewster) + "°   ● p-pol · θᵢ = " + fx(in.incidenceAngleDeg) + "°";
            c.legend2 = "R_s(θ) remains non-zero at Brewster   ● s-pol";
        }
        return out;
    }
    LcdRegister a;
    a.title = "MALUS / DEG";
    a.lines = {in.unpolarized ? std::string("I₀ = Iᵢₙ / 2 = ") + num(i0) + " W/m²" : std::string("I₀ = Iᵢₙ = ") + num(i0) + " W/m²"};
    if (hasPlate) {
        a.lines.push_back(std::string(in.wavePlate == 1 ? "quarter-wave plate · Γ = 90° · fast axis θp = "
                                                        : "half-wave plate · Γ = 180° · fast axis θp = ")
                          + num(in.plateAxisDeg) + "°");
        a.lines.push_back("after plate: " + plateStateText + " · I = " + num(i0) + " W/m² (lossless)");
        a.lines.push_back(std::string("I₁ = |E·â₂|² = ") + num(i1) + " W/m²");
    } else {
        a.lines.push_back(std::string("I₁ = I₀ cos²θ₂ = ") + num(i0) + std::string(" × cos²(") + num(in.middleAngleDeg) + "°) = " + num(i1) + " W/m²");
    }
    a.lines.push_back("I = I₁ cos²(θ − θ₂)");
    a.lines.push_back(std::string("  = ") + num(i1) + std::string(" × cos²(") + num(relAngleDeg) + "°)");
    a.lines.push_back(std::string("  = ") + num(i1) + std::string(" × ") + fx(c2));
    a.resultLabel = "ANALYZER OUTPUT";
    a.resultValue = fx(out2) + " W/m²";
    if (analyzerEstimate.valid) {
        a.resultValue += std::string(" ± ") + num(analyzerEstimate.standardUncertainty);
        a.extraLines.push_back(std::string("σ(I) = ") + num(analyzerEstimate.standardUncertainty) + " W/m² (1σ)");
    }
    LcdRegister b;
    b.title = std::string("BREWSTER / ") + medium(in.n1) + std::string(" → ") + medium(in.n2);
    b.lines = {"tan θB = n₂ / n₁", std::string("θB = atan(") + NF::fixed(in.n2, 1) + std::string(" / ") + NF::fixed(in.n1, 1) + ")"};
    b.resultLabel = "INCIDENCE FROM NORMAL";
    b.resultValue = fx(brewster) + "°";
    rep.registers = {a, b};
    const double passedMiddle = (hasPlate && i0 > 0 ? i1 / i0 : cos2Middle) * 100, passed = c2 * 100, ofOriginal = in.incidentIntensity > 0 ? out2 / in.incidentIntensity * 100 : 0;
    const std::string middleClause = hasPlate
        ? std::string("The ") + plateName + " turns P₁'s linear output into " + plateStateText
              + "; plate and middle polarizer together pass " + NF::general(passedMiddle, 4) + "% of I₀ and the analyzer passes "
        : std::string("The middle polarizer passes ") + NF::general(passedMiddle, 4) + "% of I₀ and the analyzer passes ";
    rep.notices = {interpretation(middleClause + NF::general(passed, 4) + "% of that, or " + NF::general(ofOriginal, 4) + "% of the original beam. With crossed polarizers (θ = 90°) a middle polarizer at 45° still lets light through. At θB the reflected beam is purely s-polarized for an ideal dielectric."), guard(guardText)};
    rep.headline = std::string("I = ") + fx(out2) + " W/m²";
    if (analyzerEstimate.valid) rep.headline += std::string(" ± ") + num(analyzerEstimate.standardUncertainty);
    std::string retainedInputs = std::string("Iᵢₙ = ") + NF::fixed(in.incidentIntensity, 2) + std::string(" W/m² · θ = ") + NF::fixed(in.angleDeg, 2) + std::string("° · θ₂ = ") + NF::fixed(in.middleAngleDeg, 2) + "°";
    if (hasPlate) retainedInputs += std::string(" · ") + plateName + " θp = " + NF::fixed(in.plateAxisDeg, 2) + "°";
    rep.retained = retained({retainedInputs}, "RETAINED ANALYZER OUTPUT", a.resultValue);
    rep.parameters = {{"Iᵢₙ", num(in.incidentIntensity) + " W/m²"}, {"θ", num(in.angleDeg) + " °"}, {"θ₂", num(in.middleAngleDeg) + " °"}, {"n₁", num(in.n1)}, {"n₂", num(in.n2)},
                      {"Beam", in.unpolarized ? "Unpolarized" : "Polarized"}, {"mode", "malus"}};
    if (hasPlate) {
        rep.parameters.push_back({"Plate", in.wavePlate == 1 ? "Quarter-wave" : "Half-wave"});
        rep.parameters.push_back({"θp", num(in.plateAxisDeg) + " °"});
    }

    ChartData& c = out.chart;
    c.xLabel = "θ (degrees)"; c.yLabel = "I (W/m²)";
    c.xMin = 0; c.xMax = 90; c.yMin = 0; c.yMax = std::max(1.0, i1); c.xTicks = 3; c.yTicks = 2; c.xDecimals = 0; c.yDecimals = 0;
    c.curve.reserve(181);
    for (int k = 0; k <= 180; ++k) c.curve.push_back({k * 0.5, i1 * std::pow(std::cos((k * 0.5 - in.middleAngleDeg) * kDeg), 2)});
    c.marker = {{in.angleDeg, out2}};
    c.legend = std::string(hasPlate ? "Plate + three polarizers: I = I₁ cos²(θ − θ₂)   ● θ = "
                                      : "Three polarizers: I = I₁ cos²(θ − θ₂)   ● θ = ")
               + num(in.angleDeg) + "°";
    return out;
}

// -------------------------------------------------------------------------------- single slit: envelope
double multiSlitFactor(double phaseStepRad, double sources) {
    const double half = phaseStepRad / 2;
    const double den = sources * std::sin(half);
    if (std::fabs(den) < 1e-9) return 1.0;                       // principal maximum: the limit is 1
    const double v = std::sin(sources * half) / den;
    return v * v;
}

double doubleSlitEnvelopeIntensity(double thetaDeg, double widthMm, double separationMm, double lambdaNm) {
    if (!std::isfinite(thetaDeg) || !std::isfinite(widthMm) || !std::isfinite(separationMm) ||
        !std::isfinite(lambdaNm) || widthMm <= 0.0 || separationMm < 0.0 || lambdaNm <= 0.0)
        return std::numeric_limits<double>::quiet_NaN();
    const double sinT = std::sin(thetaDeg * kDeg);
    const double lam = lambdaNm * 1e-9;
    const double beta = std::numbers::pi * widthMm * 1e-3 * sinT / lam;
    const double slit = std::fabs(beta) < 1e-9 ? 1.0 : std::pow(std::sin(beta) / beta, 2);
    const double phi = 2 * std::numbers::pi * separationMm * 1e-3 * sinT / lam;   // phase between the two slits
    return slit * std::pow(std::cos(phi / 2), 2);
}

ModelReport doubleSlitEnvelope(const SingleSlitInput& in, const ReportContext& ctx) {
    std::vector<FieldIssue> issues;
    if (!std::isfinite(in.widthMm) || in.widthMm <= 0) issues.push_back({FieldIds::slitWidth, "Enter a finite slit width a > 0 mm.", "a"});
    if (!std::isfinite(in.lambdaNm) || in.lambdaNm <= 0) issues.push_back({FieldIds::wavelength, "Enter a finite wavelength λ > 0 nm.", "λ"});
    if (!std::isfinite(in.screenM) || in.screenM <= 0) issues.push_back({FieldIds::screenDistance, "Enter a finite screen distance L > 0 m.", "L"});
    if (!std::isfinite(in.separationMm) || in.separationMm <= 0) issues.push_back({FieldIds::slitSeparation, "Enter a finite slit separation d > 0 mm.", "d"});
    if (issues.empty() && in.separationMm <= in.widthMm) issues.push_back({FieldIds::slitSeparation, "The slit separation must exceed the slit width.", "d"});
    if (issues.empty() && in.lambdaNm * 1e-9 / (in.widthMm * 1e-3) >= 1.0)
        issues.push_back({FieldIds::slitWidth, "No finite first envelope minimum on the screen: λ/a must be < 1.", "a"});
    const std::string guardText = "Two identical slits of finite width a, separation d > a, equal amplitudes and L large. A finite envelope minimum requires λ/a < 1; missing fringes appear where d/a is an integer.";
    if (!issues.empty())
        return paused(issues.front().label + " out of range", issues,
                      {std::string("a = ") + describe(in.widthMm) + std::string(" mm   λ = ") + describe(in.lambdaNm) + " nm", std::string("d = ") + describe(in.separationMm) + std::string(" mm   L = ") + describe(in.screenM) + " m",
                       std::string("ACTION: ") + issues.front().message},
                      guardText + "\n\nDiagram, chart and retained results show the last valid run.", ctx);

    const double a = in.widthMm * 1e-3, d = in.separationMm * 1e-3, lam = in.lambdaNm * 1e-9;
    const double s1 = lam / a, theta1 = std::asin(std::min(1.0, s1)) / kDeg;      // first missing order (slit minimum)
    const double fringe = lam * in.screenM / d;                                   // fringe spacing on the screen (m)
    const double width = 2 * in.screenM * std::tan(theta1 * kDeg);                // envelope width (m)
    const double ratio = d / a;
    const bool missing = std::fabs(ratio - std::round(ratio)) <= 1e-9 * std::max(1.0, std::fabs(ratio)) && std::round(ratio) >= 1;
    const std::size_t brightFringes = brightFringeCountInsideCentralEnvelope(ratio);

    ModelReport out;
    Report& rep = out.report;
    LcdRegister r1;
    r1.title = "TWO SLITS OF WIDTH a / DEG";
    r1.lines = {"I = I₀ cos²(πd sinθ/λ) · (sinβ/β)²", "β = π a sin θ / λ",
                std::string("first slit minimum θ = ") + fx(theta1) + "°",
                std::string("fringe spacing Δθ ≈ ") + fx(lam / d / kDeg) + "°",
                std::string("central width w = ") + fx(width * 1e3) + " mm",
                std::string("fringe spacing Δy ≈ ") + fx(fringe * 1e3) + " mm"};
    r1.resultLabel = "ENVELOPE HALF-WIDTH · θ₁";
    r1.resultValue = fx(theta1) + "°";
    LcdRegister r2;
    r2.title = "MISSING ORDERS / d ÷ a";
    r2.lines = {std::string("d/a = ") + fx(ratio), "fringe m sits at sin θ = mλ/d", "slit minimum at sin θ = λ/a",
                missing ? std::string("m = ") + std::to_string(static_cast<int>(std::lround(ratio))) + " falls on the first slit minimum"
                        : "no fringe coincides with the first slit minimum"};
    r2.resultLabel = "FRINGES INSIDE THE ENVELOPE";
    r2.resultValue = std::to_string(brightFringes) + " bright";
    rep.registers = {r1, r2};
    rep.notices = {interpretation("The slit width sets the envelope and the separation sets the fine fringes: " +
                                  std::to_string(brightFringes) + " bright maxima lie inside the central envelope" +
                                  (missing ? std::string(", and the fringe at m = ") + std::to_string(static_cast<int>(std::lround(ratio))) + " is missing because it lands on the first slit minimum." : ".")),
                   guard(guardText)};
    rep.headline = std::string("θ_env = ") + fx(theta1) + "°";
    rep.retained = retained({std::string("a = ") + NF::fixed(in.widthMm, 4) + std::string(" mm · d = ") + NF::fixed(in.separationMm, 4) + " mm", std::string("λ = ") + NF::fixed(in.lambdaNm, 1) + std::string(" nm · L = ") + NF::fixed(in.screenM, 4) + " m"},
                            "RETAINED ENVELOPE WIDTH", fx(theta1) + "°");
    rep.parameters = {{"a", num(in.widthMm) + " mm"}, {"d", num(in.separationMm) + " mm"}, {"λ", num(in.lambdaNm) + " nm"},
                      {"L", num(in.screenM) + " m"}, {"mode", "envelope"}};

    ChartData& c = out.chart;
    c.xLabel = "θ (degrees)"; c.yLabel = "I / I₀";
    const double spanE = in.centralZoom ? 1.6 : 3.2;
    const double range = std::min(90.0, std::max(0.6, std::round(spanE * theta1 * 10) / 10));
    c.xMin = -range; c.xMax = range; c.yMin = 0; c.yMax = 1; c.xTicks = 4; c.yTicks = 2; c.xDecimals = 1; c.yDecimals = 1;
    c.curve.reserve(1401);
    for (int k = 0; k <= 1400; ++k) {
        const double th = -range + 2 * range * k / 1400.0;
        c.curve.push_back({th, doubleSlitEnvelopeIntensity(th, in.widthMm, in.separationMm, in.lambdaNm)});
    }
    c.marker = {{theta1, 0.0}, {-theta1, 0.0}};
    c.markerLabel = std::string("θ₁ = ") + fx(theta1) + "° · first slit minimum";
    c.legend = "cos² fringe × sinc² envelope   ● first slit minima ±θ₁";
    return out;
}

// -------------------------------------------------------------------------------- grating: resolving power
ModelReport gratingResolution(const GratingResolutionInput& in, const ReportContext& ctx) {
    std::vector<FieldIssue> issues;
    if (!std::isfinite(in.linesPerCm) || in.linesPerCm <= 0) issues.push_back({FieldIds::gratingDensity, "Enter N > 0 lines/cm.", "N"});
    if (!std::isfinite(in.lambdaNm) || in.lambdaNm <= 0) issues.push_back({FieldIds::wavelength, "Enter λ > 0 nm.", "λ"});
    if (!std::isfinite(in.order) || in.order < 1 || !isInteger(in.order)) issues.push_back({FieldIds::order, "Enter an integer order m ≥ 1.", "m"});
    if (!std::isfinite(in.slits) || in.slits < 2) issues.push_back({FieldIds::illuminatedSlits, "Enter M ≥ 2 illuminated lines.", "M"});
    validateSigma(issues, FieldIds::sigmaGratingResolutionDensity, in.sigmaLinesPerCm, "σ(N)");
    validateSigma(issues, FieldIds::sigmaGratingResolutionLambda, in.sigmaLambdaNm, "σ(λ)");
    const std::string guardText = "Resolving power uses the whole illuminated width: with B the illuminated width, N_used = B/d and R = mN_used. Rayleigh separation δλ = λ / R.";
    if (issues.empty()) {
        const double d = 0.01 / in.linesPerCm, lam = in.lambdaNm * 1e-9;
        // The same d/λ bound as grating(): it keeps the cast of the order to int defined.
        const double ratio = d / lam;
        if (!(ratio > 0.0 && ratio <= kMaxGratingRatio)) {
            issues.push_back({FieldIds::gratingDensity, "d/λ = " + num(ratio) + " is out of range: the model needs 0 < d/λ ≤ " + num(kMaxGratingRatio) + ". Raise N or lower λ.", "N"});
        } else if (in.order * lam / d > 1.0) {
            issues.push_back({FieldIds::order, "This order does not propagate: |mλ/d| > 1.", "m"});
        }
    }
    if (!issues.empty())
        return paused(issues.front().label + " out of range", issues,
                      {std::string("N = ") + describe(in.linesPerCm) + std::string(" lines/cm   λ = ") + describe(in.lambdaNm) + " nm", std::string("m = ") + describe(in.order) + std::string("   M = ") + describe(in.slits),
                       std::string("ACTION: ") + issues.front().message},
                      guardText + "\n\nDiagram, chart and retained results show the last valid run.", ctx);

    const int m = static_cast<int>(std::lround(in.order));
    const double d = 0.01 / in.linesPerCm, lam = in.lambdaNm * 1e-9;
    const double angle = std::asin(std::min(1.0, m * lam / d)) / kDeg;
    const double R = m * in.slits;                                               // resolving power
    const double dLambda = in.lambdaNm / R;                                      // smallest separable gap (nm)
    const double fsr = in.lambdaNm / m;                                          // free spectral range (nm)
    const double width = d * in.slits;                                           // illuminated width (m)

    // δλ = λ/(mM) and FSR = λ/m are linear in λ - to first order their σ is exactly λ's relative
    // uncertainty - so the estimate is exact rather than a finite difference, and it is written as the
    // closed form so the number and the derivative cannot drift apart. ∂δλ/∂N = δλ/N through R = m·M,
    // with N the line density and M the count of illuminated lines.
    const bool uncertain = anyUncertainty({in.sigmaLinesPerCm, in.sigmaLambdaNm});
    const auto resolutionDomain = [](const std::vector<double>& val, const std::vector<double>& sig) {
        return val[0] - sig[0] > 0.0 && val[1] - sig[1] > 0.0;       // N and λ both stay positive
    };
    const auto gapEstimate = propagateUncertainty({in.linesPerCm, in.lambdaNm},
                                                  {in.sigmaLinesPerCm, in.sigmaLambdaNm},
                                                  [m, M = in.slits](const std::vector<double>& v) { return v[1] / (m * M); },
                                                  resolutionDomain);
    // FSR = λ/m depends on λ alone; it is constant in N, so passing it through the propagator keeps one
    // code path and correctly gives a zero partial for the density.
    const auto fsrEstimate = propagateUncertainty({in.linesPerCm, in.lambdaNm},
                                                  {in.sigmaLinesPerCm, in.sigmaLambdaNm},
                                                  [m](const std::vector<double>& v) { return v[1] / m; },
                                                  resolutionDomain);

    ModelReport out;
    Report& rep = out.report;
    LcdRegister r1;
    r1.title = "RESOLVING POWER / R = mN";
    r1.lines = {"R = |m| × N_used", std::string("  = ") + std::to_string(std::abs(m)) + std::string(" × ") + num(in.slits), std::string("  = ") + NF::general(R, 6),
                "δλ = λ / R", std::string("δλ = ") + num(in.lambdaNm) + std::string(" nm / ") + NF::general(R, 6)};
    r1.resultLabel = "RAYLEIGH LIMIT · δλ";
    r1.resultValue = NF::general(dLambda, 3) + " nm";
    // > 0, not merely valid: δλ does not depend on N at all, so a run whose only σ is σ(N) has a zero
    // standard uncertainty here, and printing "± 0 nm" would claim a precision the measurement never had.
    const bool gapUncertain = uncertain && gapEstimate.valid && gapEstimate.standardUncertainty > 0.0;
    if (gapUncertain) {
        r1.extraLines.push_back(std::string("σ(δλ) = ") + NF::general(gapEstimate.standardUncertainty, 3) + " nm (1σ)");
        r1.resultValue += std::string(" ± ") + NF::general(gapEstimate.standardUncertainty, 3) + " nm";
    }
    LcdRegister r2;
    r2.title = "FREE SPECTRAL RANGE / m";
    r2.lines = {"FSR = λ / m", std::string("FSR = ") + num(fsr) + " nm", "λ + FSR would overlap in order m",
                std::string("illuminated width N·d = ") + NF::fixed(width * 1e3, 3) + " mm", std::string("order ") + std::to_string(m) + std::string(" angle = ") + fx(angle) + "°"};
    r2.resultLabel = "ORDER-OVERLAP LIMIT";
    r2.resultValue = num(fsr) + " nm";
    const bool fsrUncertain = uncertain && fsrEstimate.valid && fsrEstimate.standardUncertainty > 0.0;
    if (fsrUncertain) {
        r2.extraLines.push_back(std::string("σ(FSR) = ") + NF::general(fsrEstimate.standardUncertainty, 3) + " nm (1σ)");
        r2.resultValue += std::string(" ± ") + NF::general(fsrEstimate.standardUncertainty, 3) + " nm";
    }
    rep.registers = {r1, r2};
    rep.notices = {interpretation(std::string("With ") + num(in.slits) + std::string(" illuminated lines the grating separates two wavelengths ") + NF::general(dLambda, 3) +
                                  std::string(" nm apart in order ") + std::to_string(m) + " — doubling the illuminated width halves that gap. The same order repeats every " +
                                  NF::general(fsr, 4) + " nm, so a spectrum is unambiguous only inside one free spectral range."),
                   guard(guardText)};
    rep.headline = std::string("δλ = ") + NF::general(dLambda, 3) + " nm";
    if (gapUncertain)
        rep.headline += std::string(" ± ") + NF::general(gapEstimate.standardUncertainty, 3) + " nm";
    rep.retained = retained({std::string("N = ") + num(in.linesPerCm) + std::string(" lines/cm · m = ") + std::to_string(m), std::string("M = ") + num(in.slits) + std::string(" lines · λ = ") + NF::fixed(in.lambdaNm, 2) + " nm"},
                            "RETAINED RESOLUTION", NF::general(dLambda, 3) + " nm" +
                                (gapUncertain ? std::string(" ± ") + NF::general(gapEstimate.standardUncertainty, 3) + " nm" : std::string()));
    rep.parameters = {{"N", num(in.linesPerCm) + " lines/cm"}, {"λ", num(in.lambdaNm) + " nm"}, {"m", std::to_string(m)},
                      {"M", num(in.slits)}, {"R", NF::general(R, 6)}, {"δλ", NF::general(dLambda, 3) + " nm"}, {"mode", "resolution"}};

    // Rayleigh pair: two lines δλ apart at order m, unresolved -> just resolved -> clearly split
    ChartData& c = out.chart;
    c.xLabel = "wavelength (nm)"; c.yLabel = "I / Imax";
    const double centre = in.lambdaNm, half = 2.5 * dLambda;
    c.xMin = centre - half; c.xMax = centre + half; c.yMin = 0; c.yMax = 1.05; c.xTicks = 4; c.yTicks = 2; c.xDecimals = 2; c.yDecimals = 1;
    const auto profile = [&](double lambdaNm) {                                 // the order-m peak shape, in wavelength
        const double x = (lambdaNm - centre) / dLambda;                          // 1 = one Rayleigh step away
        return multiSlitFactor(2 * std::numbers::pi * x / (R / std::max(1.0, std::abs(double(m)))), in.slits);
    };
    c.curve.reserve(601);
    c.marker.reserve(601);
    for (int k = 0; k <= 600; ++k) {
        const double w = c.xMin + (c.xMax - c.xMin) * k / 600.0;
        c.curve.push_back({w, profile(w)});
    }
    for (int k = 0; k <= 600; ++k) {
        const double w = c.xMin + (c.xMax - c.xMin) * k / 600.0;
        c.marker.push_back({w, 0.5 * (profile(w - 0.5 * dLambda) + profile(w + 0.5 * dLambda))});
    }
    c.legend = std::string("single line ▬ and a pair δλ apart ● · δλ = ") + NF::general(dLambda, 3) + " nm";
    return out;
}

} // namespace phy104::WaveExperiments

namespace phy104 {
// -------------------------------------------------------------------------------- thin film: colours

double thinFilmReflectance(double thicknessNm, double n, double wavelengthNm) {
    if (!std::isfinite(thicknessNm) || !std::isfinite(n) || !std::isfinite(wavelengthNm) || wavelengthNm <= 0) return 0.0;
    return std::pow(std::sin(2 * std::numbers::pi * n * thicknessNm / wavelengthNm), 2);
}

/// Reflectance with substrate index n2 and angle of incidence thetaDeg.
/// Phase reversal: π at top if n > n0, π at bottom if n2 > n. Net phase determines sin² vs cos².
/// OPD = 2 n t cos(θₜ) via Snell's law: sin(θₜ) = (n0/n) sin(θ₀).
double thinFilmReflectance(double thicknessNm, double n0, double n, double n2, double wavelengthNm, double thetaDeg) {
    if (!std::isfinite(thicknessNm) || !std::isfinite(n0) || !std::isfinite(n) || !std::isfinite(n2) ||
        !std::isfinite(wavelengthNm) || !std::isfinite(thetaDeg) ||
        wavelengthNm <= 0 || thicknessNm <= 0 || n <= 0.0 || n2 <= 0.0) return 0.0;
    // Snell's law: angle inside film
    const double sinThetaT = std::fabs(n0 / n) * std::sin(thetaDeg * std::numbers::pi / 180.0);
    const double cosThetaT = std::sqrt(std::max(0.0, 1.0 - sinThetaT * sinThetaT));
    const double opd = 2.0 * n * thicknessNm * cosThetaT;          // nm
    // Phase shifts: top = π if n > n0, bottom = π if n2 > n
    const bool topRev = n > n0;
    const bool botRev = n2 > n;
    const bool oneReversal = topRev != botRev;                     // XOR → net π phase shift → sin²
    const double phase = std::numbers::pi * opd / wavelengthNm;   // 2πnt·cosθₜ/λ = π·opd/λ
    return oneReversal ? std::pow(std::sin(phase), 2) : std::pow(std::cos(phase), 2);
}

double thinFilmColourVisibility(double thicknessNm, double n, double thetaDeg) {
    // Orders across the visible band at the refracted angle: OPD = 2nt·cosθₜ with sinθₜ = sinθ₀/n (n₀ = 1).
    const double sinThetaT = std::isfinite(thetaDeg) ? std::sin(thetaDeg * std::numbers::pi / 180.0) / n : 0.0;
    const double opd = 2 * n * thicknessNm * std::sqrt(std::max(0.0, 1.0 - sinThetaT * sinThetaT));
    if (!std::isfinite(opd) || opd <= 0) return 0.0;
    const double orders = opd * (1.0 / 400.0 - 1.0 / 700.0);          // how many orders fit across the visible band
    return std::exp(-orders * orders / 2.2);                         // 1 for a thin film, -> 0 for a thick one
}

FilmColour thinFilmColour(double thicknessNm, double n) {
    return thinFilmColour(thicknessNm, n, n);                        // n2 = n: no substrate contrast → two reversals → cos²
}

FilmColour thinFilmColour(double thicknessNm, double n, double n2, double thetaDeg) {
    // A NaN would reach Rgb::hex() (lround of NaN); treat it like "no film at all".
    if (!std::isfinite(thicknessNm) || !std::isfinite(n) || !std::isfinite(n2)) { thicknessNm = 0.0; n = 1.0; n2 = 1.0; }
    if (!std::isfinite(thetaDeg)) thetaDeg = 0.0;
    FilmColour out;
    // At the chosen incidence angle, so the swatch is the integral of the same R(λ) the chart draws.
    const auto refl = [thicknessNm, n, n2, thetaDeg](double w) { return thinFilmReflectance(thicknessNm, 1.0, n, n2, w, thetaDeg); };
    const Rgb rgb = Spectrum::reflectanceToRgb(refl);
    const double vis = thinFilmColourVisibility(thicknessNm, n, thetaDeg);
    // Strongest reflected wavelength: the peak of R(λ). Naming it is only honest when the peak
    // stands out from the whole spectrum - a broad, high reflectance (a thin film reflecting most
    // of the visible band) integrates to a pale swatch, and labelling that swatch by its peak
    // wavelength alone ("600 nm dominant" beside a cream swatch) is the mismatch this guards.
    // So a hue is named only when the visibility is high AND the peak exceeds the mean reflectance
    // by a clear margin; otherwise hueNm stays 0 and the readout calls the colour pale/grey.
    double best = -1, hue = 0, mean = 0;
    for (int w = 400; w <= 700; w += 10) {
        const double r = refl(w);
        mean += r;
        if (r > best) { best = r; hue = w; }
    }
    mean /= 31.0;
    out.meanReflectance = mean;
    out.hueNm = (vis > 0.5 && best - mean > 0.05) ? hue : 0.0;
    const double lightness = std::clamp(0.45 + 0.55 * mean, 0.0, 1.0);  // many orders add up to a pale film
    static const char* names[] = {"Violet", "Blue", "Cyan", "Green", "Yellow", "Orange", "Red"};
    const auto describe = [](double w) {
        if (w <= 0) return std::string("Neutral grey");
        const int band = w < 430 ? 0 : w < 480 ? 1 : w < 510 ? 2 : w < 560 ? 3 : w < 590 ? 4 : w < 620 ? 5 : 6;
        return std::string(names[band]) + std::string(" ") + std::to_string(static_cast<int>(std::lround(w / 10.0) * 10)) + " nm";
    };
    // A washed-out film (many orders) is a pale, desaturated grey; a thin film keeps its saturated hue.
    const double keep = std::clamp(0.20 + 0.80 * vis, 0.0, 1.0);
    const double luma = 0.2126 * rgb.r + 0.7152 * rgb.g + 0.0722 * rgb.b;
    const double pale = 0.35 + 0.65 * lightness;
    out.hex = Rgb{(luma + (rgb.r - luma) * keep) * pale, (luma + (rgb.g - luma) * keep) * pale, (luma + (rgb.b - luma) * keep) * pale}.hex();
    for (int w = 400; w <= 700; w += 50) out.lines.push_back({double(w), std::clamp(refl(w), 0.0, 1.0), describe(w)});
    // The line rows keep the name of their own wavelength; the dominant wavelength's name travels
    // in dominantName. (The 600 nm row used to be renamed after the hue, so its label described a
    // different wavelength from the reflectance beside it.)
    out.dominantName = out.hueNm > 0 ? describe(out.hueNm) : std::string();
    return out;
}

} // namespace phy104
