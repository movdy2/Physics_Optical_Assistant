#include "RefractionExperiment.h"

#include "FieldIds.h"
#include "NumberFormat.h"
#include "ReportSupport.h"

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <limits>
#include <numbers>
#include <string>
#include <utility>
#include <vector>

namespace phy104::RefractionExperiment {
namespace ER = ExperimentReports;
namespace NF = NumberFormat;
namespace PC = PhysicsCalculator;
namespace {

constexpr double kDegreesToRadians = std::numbers::pi / 180.0;

std::string num(double value) { return NF::general(value, 6); }
std::string fixed(double value) { return NF::fixed(value, 4); }

bool hasUncertainty(std::initializer_list<double> values) {
    return std::any_of(values.begin(), values.end(), [](double value) { return value > 0.0; });
}

void validateUncertainty(std::vector<FieldIssue>& issues, const char* field, double value, const char* label) {
    if (!std::isfinite(value) || value < 0.0)
        issues.push_back({field, std::string("Enter ") + label + " ≥ 0.", label});
}

std::string measured(double value, double sigma, const std::string& unit = {}) {
    std::string result = num(value);
    if (sigma > 0.0) result += std::string(" ± ") + num(sigma);
    if (!unit.empty()) result += std::string(" ") + unit;
    return result;
}

LcdRegister retainedRegister(std::vector<std::string> lines, const std::string& label, const std::string& value) {
    LcdRegister retained;
    retained.title = "LAST VALID";
    retained.lines = std::move(lines);
    retained.resultLabel = label;
    retained.resultValue = value;
    return retained;
}

std::optional<double> criticalAngleUncertainty(const RefractionInput& input) {
    const UncertainEstimate estimate = propagateUncertainty(
        {input.n1, input.n2}, {input.sigmaN1, input.sigmaN2}, [](const std::vector<double>& values) {
            const double ratio = values[1] / values[0];
            return ratio >= 0.0 && ratio < 1.0
                ? std::asin(ratio) / kDegreesToRadians
                : std::numeric_limits<double>::quiet_NaN();
        });
    if (!estimate.valid) return std::nullopt;
    return estimate.standardUncertainty;
}

DataSeries buildRefractionSweep(const RefractionInput& input) {
    DataSeries sweep{"refraction_sweep", "Refraction sweep",
        input.name1 + std::string(" → ") + input.name2 + " · n₁ = " + fixed(input.n1) + " · n₂ = " + fixed(input.n2),
        "sin θ is dimensionless; uncertainty columns are independent 1σ standard uncertainties",
        {"θ₁ (°)", "θ₂ (°)", "sin θ₁", "sin θ₂", "σ θ₂ (°)", "σ sin θ₁", "σ sin θ₂"}, {}, {}};
    for (int angleDeg = 0; angleDeg <= 35; angleDeg += 5) {
        const std::vector<double> values{input.n1, input.n2, double(angleDeg)};
        const std::vector<double> sigmas{input.sigmaN1, input.sigmaN2, input.sigmaTheta1};
        const double sinTheta1 = std::sin(angleDeg * kDegreesToRadians);
        const double sinTheta2 = input.n1 * sinTheta1 / input.n2;
        const double theta2 = std::fabs(sinTheta2) > 1.0
            ? kNaN
            : std::asin(sinTheta2) / kDegreesToRadians;
        const UncertainEstimate thetaUncertainty = propagateUncertainty(values, sigmas,
            [](const std::vector<double>& v) {
                const double sin2 = v[0] * std::sin(v[2] * kDegreesToRadians) / v[1];
                return std::fabs(sin2) <= 1.0
                    ? std::asin(sin2) / kDegreesToRadians
                    : std::numeric_limits<double>::quiet_NaN();
            });
        const UncertainEstimate sin1Uncertainty = propagateUncertainty({double(angleDeg)}, {input.sigmaTheta1},
            [](const std::vector<double>& v) { return std::sin(v[0] * kDegreesToRadians); });
        const UncertainEstimate sin2Uncertainty = propagateUncertainty(values, sigmas,
            [](const std::vector<double>& v) { return v[0] * std::sin(v[2] * kDegreesToRadians) / v[1]; });
        sweep.rows.push_back({double(angleDeg), theta2, sinTheta1, sinTheta2,
            thetaUncertainty.valid ? thetaUncertainty.standardUncertainty : kNaN,
            sin1Uncertainty.valid ? sin1Uncertainty.standardUncertainty : kNaN,
            sin2Uncertainty.valid ? sin2Uncertainty.standardUncertainty : kNaN});
    }
    sweep.analysis = {{"Input n₁", measured(input.n1, input.sigmaN1)},
                      {"Input n₂", measured(input.n2, input.sigmaN2)},
                      {"Input σ(θ₁)", num(input.sigmaTheta1) + "° (1σ)"}};

    std::vector<double> xValues, yValues, yUncertainties;
    for (const auto& row : sweep.rows) {
        if (!std::isfinite(row[1])) continue;
        xValues.push_back(row[2]);
        yValues.push_back(row[3]);
        yUncertainties.push_back(row[6]);
    }
    const ER::LinearFit fit = ER::linearFit(xValues, yValues, yUncertainties);
    if (fit.ok) {
        sweep.analysis.emplace_back("Fit", fit.weighted ? "Weighted least squares (y uncertainties)" : "Ordinary least squares");
        sweep.analysis.emplace_back("Slope", num(fit.slope));
        sweep.analysis.emplace_back("Slope standard uncertainty (1σ)", num(fit.slopeUncertainty));
        sweep.analysis.emplace_back("Intercept", num(fit.intercept));
        sweep.analysis.emplace_back("Intercept standard uncertainty (1σ)", num(fit.interceptUncertainty));
        sweep.analysis.emplace_back("R²", num(fit.r2));
        if (fit.weighted) {
            sweep.analysis.emplace_back("χ²", num(fit.chiSquared));
            if (fit.degreesOfFreedom > 0)
                sweep.analysis.emplace_back("Reduced χ²", num(fit.reducedChiSquared));
        } else {
            sweep.analysis.emplace_back("Residual sum of squares", num(fit.chiSquared));
            if (fit.degreesOfFreedom > 0)
                sweep.analysis.emplace_back("Residual standard error", num(std::sqrt(fit.chiSquared / fit.degreesOfFreedom)));
        }
        sweep.analysis.emplace_back("Degrees of freedom", std::to_string(fit.degreesOfFreedom));
    }
    return sweep;
}

DataSeries buildTirSweep(const RefractionInput& input) {
    DataSeries sweep{"critical_sweep", "Critical-angle sweep",
        input.name1 + std::string(" → ") + input.name2 + " · n₁ = " + fixed(input.n1) + " · n₂ = " + fixed(input.n2),
        "θ₂ is empty where TIR occurs; σ columns are 1σ standard uncertainties",
        {"θ₁ (°)", "θ₂ (°)", "σ θ₂ (°)"}, {}, {}};
    sweep.analysis = {{"Input n₁", measured(input.n1, input.sigmaN1)},
                      {"Input n₂", measured(input.n2, input.sigmaN2)},
                      {"Input σ(θ₁)", num(input.sigmaTheta1) + "° (1σ)"}};
    for (int angleDeg = 0; angleDeg <= 90; angleDeg += 5) {
        const std::vector<double> values{input.n1, input.n2, double(angleDeg)};
        const std::vector<double> sigmas{input.sigmaN1, input.sigmaN2, input.sigmaTheta1};
        const double sinTheta2 = input.n1 * std::sin(angleDeg * kDegreesToRadians) / input.n2;
        const double theta2 = std::fabs(sinTheta2) > 1.0
            ? kNaN
            : std::asin(sinTheta2) / kDegreesToRadians;
        const UncertainEstimate uncertainty = propagateUncertainty(values, sigmas,
            [](const std::vector<double>& v) {
                const double sin2 = v[0] * std::sin(v[2] * kDegreesToRadians) / v[1];
                return std::fabs(sin2) <= 1.0
                    ? std::asin(sin2) / kDegreesToRadians
                    : std::numeric_limits<double>::quiet_NaN();
            });
        sweep.rows.push_back({double(angleDeg), theta2,
            uncertainty.valid ? uncertainty.standardUncertainty : kNaN});
    }
    return sweep;
}

Report pausedForInvalidInput(const RefractionInput& input, const ReportContext& context,
                             const std::vector<FieldIssue>& issues) {
    const std::string first = issues.front().label;
    return ReportSupport::pausedReport(
        "E_INPUT_RANGE", issues,
        {std::string("n₁ = ") + fixed(input.n1) + std::string("   n₂ = ") + fixed(input.n2),
         std::string("θ₁ = ") + fixed(input.theta1) + "°",
         std::string("ACTION: ") + issues.front().message},
        {std::string("Calculation paused / ") + first + " out of range",
         "Refractive indices must be positive and 0° ≤ θ₁ < 90°. No new result has been calculated.\n\n"
         "Diagram, chart and retained results show %RUN%, not the current inputs."},
        context);
}

Report buildRefractionReport(const RefractionInput& input) {
    const auto criticalAngle = PC::criticalAngleDeg(input.n1, input.n2);
    const auto criticalSigma = criticalAngleUncertainty(input);
    const std::vector<double> values{input.n1, input.n2, input.theta1};
    const std::vector<double> sigmas{input.sigmaN1, input.sigmaN2, input.sigmaTheta1};
    const double comparisonAngle = [&] {
        if (!criticalAngle) return 50.0;
        return *criticalAngle < 50.0 ? 50.0 : std::min(85.0, *criticalAngle + 10.0);
    }();

    Report report;
    const PC::RefractionResult refracted = PC::refraction(input.n1, input.n2, input.theta1);
    const UncertainEstimate angleEstimate = propagateUncertainty(values, sigmas, [](const std::vector<double>& v) {
        const double sinTheta2 = v[0] * std::sin(v[2] * kDegreesToRadians) / v[1];
        return std::fabs(sinTheta2) <= 1.0
            ? std::asin(sinTheta2) / kDegreesToRadians
            : std::numeric_limits<double>::quiet_NaN();
    });
    const double sinTheta1 = std::sin(input.theta1 * kDegreesToRadians);
    const double sinTheta2 = input.n1 * sinTheta1 / input.n2;
    const double n1SinTheta1 = input.n1 * sinTheta1;
    const double n2SinTheta2 = refracted.totalInternalReflection
        ? kNaN
        : input.n2 * std::sin(refracted.refractedDeg * kDegreesToRadians);
    const PC::FresnelResult fresnel = PC::fresnelReflectance(input.n1, input.n2, input.theta1);

    LcdRegister primary;
    primary.lines = {"01  n₁ sin θ₁ = n₂ sin θ₂",
                     std::string("02  n₁ sin θ₁ = ") + fixed(n1SinTheta1),
                     std::string("03  n₂ sin θ₂ = ") + fixed(n2SinTheta2),
                     std::string("04  sin θ₂ = ") + fixed(sinTheta2)};
    primary.resultLabel = "REFRACTION ANGLE · θ₂";
    if (refracted.totalInternalReflection) {
        primary.lines.push_back("05  θ₂ undefined: sin θ₂ > 1");
        primary.lines.push_back("06  Reflectance R = 1.000 (TIR)");
        primary.resultValue = "TIR";
        report.headline = "θ₂ = TIR";
    } else {
        primary.lines.push_back(std::string("05  θ₂ = asin(") + fixed(sinTheta2) + ")");
        primary.lines.push_back(std::string("06  Reflectance R = ") + fixed(fresnel.R));
        primary.resultValue = fixed(refracted.refractedDeg) + "°";
        report.headline = std::string("θ₂ = ") + fixed(refracted.refractedDeg) + "°";
        if (angleEstimate.valid && hasUncertainty({input.sigmaN1, input.sigmaN2, input.sigmaTheta1})) {
            primary.resultValue += std::string(" ± ") + num(angleEstimate.standardUncertainty) + "°";
            primary.extraLines.push_back(std::string("σ(θ₂) = ") + num(angleEstimate.standardUncertainty) + "° (1σ)");
            report.headline += std::string(" ± ") + num(angleEstimate.standardUncertainty) + "°";
        }
    }
    report.registers.push_back(primary);
    report.retained = retainedRegister(
        {std::string("n₁ = ") + fixed(input.n1) + std::string(" · n₂ = ") + fixed(input.n2),
         std::string("θ₁ = ") + NF::fixed(input.theta1, 2) + "°"},
        "RETAINED REFRACTION ANGLE · θ₂", primary.resultValue);

    const double sinComparisonTheta2 = input.n1 * std::sin(comparisonAngle * kDegreesToRadians) / input.n2;
    LcdRegister comparison;
    comparison.title = "TIR COMPARISON";
    if (criticalAngle) {
        comparison.lines = {"θc = asin(n₂ / n₁)", std::string("θc = ") + fixed(*criticalAngle) + "°",
                            std::string("θ₁ = ") + num(comparisonAngle) + std::string("° ") +
                                (comparisonAngle > *criticalAngle ? ">" : "<") + " θc",
                            std::string("sin θ₂ = ") + fixed(sinComparisonTheta2) +
                                (sinComparisonTheta2 > 1.0 ? " > 1" : ""),
                            sinComparisonTheta2 > 1.0 ? "STATUS: TOTAL REFLECTION" : "STATUS: PARTIAL REFRACTION"};
    } else {
        comparison.lines = {"θc = asin(n₂ / n₁)", "n₁ ≤ n₂: no critical angle",
                            std::string("θ₁ = ") + num(comparisonAngle) + "°",
                            std::string("sin θ₂ = ") + fixed(sinComparisonTheta2),
                            "STATUS: REFRACTION ONLY"};
    }
    if (criticalAngle && criticalSigma && hasUncertainty({input.sigmaN1, input.sigmaN2}))
        comparison.extraLines.push_back(std::string("σ(θc) = ") + num(*criticalSigma) + "° (1σ)");
    report.registers.push_back(comparison);

    if (hasUncertainty({input.sigmaN1, input.sigmaN2, input.sigmaTheta1})) {
        const DataSeries sweep = buildRefractionSweep(input);
        std::vector<double> xValues, yValues, yUncertainties;
        for (const auto& row : sweep.rows) {
            if (row.size() >= 7 && std::isfinite(row[1])) {
                xValues.push_back(row[2]);
                yValues.push_back(row[3]);
                yUncertainties.push_back(row[6]);
            }
        }
        const ER::LinearFit fit = ER::linearFit(xValues, yValues, yUncertainties);
        if (fit.ok) {
            LcdRegister& analysis = report.registers[1];
            analysis.extraLines.push_back(std::string(fit.weighted ? "WEIGHTED FIT · " : "OLS FIT · ") +
                std::string("slope = ") + num(fit.slope) + std::string(" ± ") + num(fit.slopeUncertainty) + " (1σ)");
            const std::string fitQuality = fit.degreesOfFreedom <= 0 ? "fit quality = n/a" :
                fit.weighted ? std::string("χ²/ν = ") + num(fit.reducedChiSquared) :
                               std::string("residual s = ") + num(std::sqrt(fit.chiSquared / fit.degreesOfFreedom));
            analysis.extraLines.push_back(std::string("intercept = ") + num(fit.intercept) +
                std::string(" ± ") + num(fit.interceptUncertainty) + " (1σ) · R² = " + num(fit.r2) +
                std::string(" · ") + fitQuality);
        }
    }
    report.notices.push_back({"Physical limit, not a solver error",
        "For θ₁ > θc, no real refracted angle exists. TIR is reported instead of evaluating asin outside [−1, 1]. "
        "Entered uncertainties are independent 1σ standard uncertainties.", false});
    report.parameters = {{"Mode", "Refraction"}, {"n₁", measured(input.n1, input.sigmaN1)},
                         {"n₂", measured(input.n2, input.sigmaN2)},
                         {"θ₁ (incidence)", measured(input.theta1, input.sigmaTheta1, "°")}};
    if (criticalAngle && criticalSigma && hasUncertainty({input.sigmaN1, input.sigmaN2}))
        report.parameters.emplace_back("Critical angle θc", fixed(*criticalAngle) +
            std::string("° ± ") + num(*criticalSigma) + "°");
    return report;
}

Report buildTirReport(const RefractionInput& input) {
    const std::optional<double> criticalAngle = PC::criticalAngleDeg(input.n1, input.n2);
    const double incidentAngle = input.theta1;
    const double sinTheta2 = input.n1 * std::sin(incidentAngle * kDegreesToRadians) / input.n2;
    const PC::RefractionResult refracted = PC::refraction(input.n1, input.n2, incidentAngle);
    const bool totalInternalReflection = criticalAngle && refracted.totalInternalReflection;
    const PC::FresnelResult fresnel = PC::fresnelReflectance(input.n1, input.n2, incidentAngle);
    const std::vector<double> values{input.n1, input.n2, incidentAngle};
    const std::vector<double> sigmas{input.sigmaN1, input.sigmaN2, input.sigmaTheta1};
    const std::optional<double> criticalSigma = criticalAngleUncertainty(input);

    Report report;
    LcdRegister critical;
    critical.title = "CRITICAL ANGLE REGISTER";
    critical.mode = "OK";
    critical.lines.push_back("01 θc = asin(n₂ / n₁)");
    if (criticalAngle) {
        critical.lines.push_back(std::string("02 θc = asin(") + NF::fixed(input.n2, 1) +
                                std::string(" / ") + NF::fixed(input.n1, 1) + ")");
        critical.lines.push_back(std::string("03 θc = ") + fixed(*criticalAngle) + "°");
        critical.lines.push_back(std::string("04 θ₁ = ") + fixed(incidentAngle) +
                                 std::string("° ") + (incidentAngle > *criticalAngle ? ">" : "<") + " θc");
        critical.lines.push_back(std::string("05 ") + num(input.n1) + std::string(" sin(") +
                                 num(incidentAngle) + "°) = " + fixed(sinTheta2));
        critical.lines.push_back(totalInternalReflection
            ? std::string("06 ") + fixed(sinTheta2) + " > 1 → no real θ₂"
            : std::string("06 ") + fixed(sinTheta2) + " ≤ 1 → real θ₂ exists");
    } else {
        critical.lines.push_back("02 n₁ ≤ n₂: sin θc would exceed 1");
        critical.lines.push_back("03 θc = undefined");
        critical.lines.push_back("04 light enters a denser medium");
        critical.lines.push_back(std::string("05 ") + num(input.n1) + std::string(" sin(") +
                                 num(incidentAngle) + "°) = " + fixed(sinTheta2));
        critical.lines.push_back(std::string("06 ") + fixed(sinTheta2) + " ≤ 1 → refraction only");
    }
    if (criticalAngle && criticalSigma && hasUncertainty({input.sigmaN1, input.sigmaN2}))
        critical.extraLines.push_back(std::string("σ(θc) = ") + num(*criticalSigma) + "° (1σ)");
    critical.resultLabel = "PHYSICAL OUTCOME";
    critical.resultValue = totalInternalReflection ? "TIR" : (criticalAngle ? "PARTIAL" : "NO TIR");
    report.registers.push_back(critical);

    LcdRegister reflection;
    reflection.title = "REFLECTION REGISTER";
    reflection.mode = "OK";
    reflection.lines.push_back(std::string("θᵣ = θ₁ = ") + fixed(incidentAngle) + "°");
    if (input.sigmaTheta1 > 0.0)
        reflection.extraLines.push_back(std::string("σ(θᵣ) = ") + num(input.sigmaTheta1) + "° (1σ)");
    if (totalInternalReflection) {
        reflection.lines.push_back("TRANSMISSION: NONE");
        reflection.lines.push_back("Reflectance R = 1.000 (TIR)");
        reflection.lines.push_back("STATUS: VALID / TIR");
        reflection.resultLabel = "ABOVE CRITICAL BY";
        reflection.resultValue = fixed(incidentAngle - *criticalAngle) + "°";
    } else {
        reflection.lines.push_back(std::string("TRANSMISSION: θ₂ = ") + fixed(refracted.refractedDeg) + "°");
        reflection.lines.push_back(std::string("Reflectance R = ") + fixed(fresnel.R));
        reflection.lines.push_back(std::string("STATUS: VALID / ") + (criticalAngle ? "REFRACTION" : "NO TIR"));
        if (criticalAngle) {
            reflection.resultLabel = "BELOW CRITICAL BY";
            reflection.resultValue = fixed(*criticalAngle - incidentAngle) + "°";
        }
        if (!refracted.totalInternalReflection && hasUncertainty({input.sigmaN1, input.sigmaN2, input.sigmaTheta1})) {
            const UncertainEstimate angleEstimate = propagateUncertainty(values, sigmas,
                [](const std::vector<double>& v) {
                    const double q = v[0] * std::sin(v[2] * kDegreesToRadians) / v[1];
                    return std::fabs(q) <= 1.0
                        ? std::asin(q) / kDegreesToRadians
                        : std::numeric_limits<double>::quiet_NaN();
                });
            if (angleEstimate.valid)
                reflection.extraLines.push_back(std::string("σ(θ₂) = ") + num(angleEstimate.standardUncertainty) + "° (1σ)");
        }
    }
    if (criticalAngle && hasUncertainty({input.sigmaN1, input.sigmaN2, input.sigmaTheta1})) {
        const double sign = totalInternalReflection ? 1.0 : -1.0;
        const UncertainEstimate margin = propagateUncertainty(values, sigmas, [sign](const std::vector<double>& v) {
            const double ratio = v[1] / v[0];
            if (ratio < 0.0 || ratio >= 1.0) return std::numeric_limits<double>::quiet_NaN();
            const double criticalAngleDeg = std::asin(ratio) / kDegreesToRadians;
            return sign * (v[2] - criticalAngleDeg);
        });
        if (margin.valid)
            reflection.resultValue += std::string(" ± ") + num(margin.standardUncertainty) + "°";
    }
    report.registers.push_back(reflection);

    if (totalInternalReflection) {
        report.notices.push_back({"Valid physical outcome, not an error",
            std::string("All physical rays remain in ") + ReportSupport::lowercaseAscii(input.name1) +
            ". Above θc there is no propagating transmitted ray; the sweep stops at θ₂ = 90° at the critical limit.", false});
    } else {
        report.notices.push_back({"Refraction occurs, no TIR",
            criticalAngle
                ? std::string("θ₁ is below θc = ") + fixed(*criticalAngle) + "°, so part of the light is transmitted into " +
                      ReportSupport::lowercaseAscii(input.name2) + " and part is reflected."
                : "TIR requires n₁ > n₂. Going into a denser medium the ray always refracts.", false});
    }
    report.headline = totalInternalReflection
        ? std::string("θc = ") + fixed(*criticalAngle) + "° · TIR"
        : std::string("θ₂ = ") + fixed(std::asin(std::min(1.0, sinTheta2)) / kDegreesToRadians) + "°";
    if (totalInternalReflection && criticalAngle && criticalSigma && hasUncertainty({input.sigmaN1, input.sigmaN2}))
        report.headline = std::string("θc = ") + fixed(*criticalAngle) + "° ± " + num(*criticalSigma) + "° · TIR";
    if (!totalInternalReflection && hasUncertainty({input.sigmaN1, input.sigmaN2, input.sigmaTheta1})) {
        const UncertainEstimate angleEstimate = propagateUncertainty(values, sigmas, [](const std::vector<double>& v) {
            const double q = v[0] * std::sin(v[2] * kDegreesToRadians) / v[1];
            return std::fabs(q) <= 1.0
                ? std::asin(q) / kDegreesToRadians
                : std::numeric_limits<double>::quiet_NaN();
        });
        if (angleEstimate.valid)
            report.headline += std::string(" ± ") + num(angleEstimate.standardUncertainty) + "°";
    }
    report.statusText = totalInternalReflection ? "Valid outcome: TIR" : "Valid outcome: refraction";
    report.retained = retainedRegister(
        {std::string("n₁ = ") + fixed(input.n1) + std::string(" · n₂ = ") + fixed(input.n2),
         std::string("θ₁ = ") + NF::fixed(incidentAngle, 2) + "°"},
        "RETAINED OUTCOME", critical.resultValue);
    report.parameters = {{"Mode", "TIR"}, {"n₁", measured(input.n1, input.sigmaN1)},
                         {"n₂", measured(input.n2, input.sigmaN2)},
                         {"θ₁ (incidence)", measured(incidentAngle, input.sigmaTheta1, "°")}};
    return report;
}

Report buildReport(const RefractionInput& input, const ReportContext& context) {
    std::vector<FieldIssue> issues;
    if (!std::isfinite(input.n1) || input.n1 <= 0.0)
        issues.push_back({FieldIds::refractiveIndex1, "Enter n₁ > 0.", "n₁"});
    if (!std::isfinite(input.n2) || input.n2 <= 0.0)
        issues.push_back({FieldIds::refractiveIndex2, "Enter n₂ > 0.", "n₂"});
    if (!std::isfinite(input.theta1) || input.theta1 < 0.0 || input.theta1 >= 90.0)
        issues.push_back({FieldIds::incidentAngle, "Enter 0° ≤ θ₁ < 90°.", "θ₁"});
    validateUncertainty(issues, FieldIds::sigmaRefractiveIndex1, input.sigmaN1, "σ(n₁)");
    validateUncertainty(issues, FieldIds::sigmaRefractiveIndex2, input.sigmaN2, "σ(n₂)");
    validateUncertainty(issues, FieldIds::sigmaIncidentAngle, input.sigmaTheta1, "σ(θ₁)");
    if (!issues.empty()) return pausedForInvalidInput(input, context, issues);
    return input.tirMode ? buildTirReport(input) : buildRefractionReport(input);
}

} // namespace

RefractionExperimentEvaluation evaluate(const RefractionInput& input, const ReportContext& context) {
    RefractionExperimentEvaluation result;
    result.report = buildReport(input, context);
    if (!result.report.valid || result.report.paused) return result;

    result.rayOutcome = PC::refraction(input.n1, input.n2, input.theta1);
    if (input.tirMode) {
        result.sweep = buildTirSweep(input);
        result.criticalAngleDeg = PC::criticalAngleDeg(input.n1, input.n2);
        const auto criticalSigma = criticalAngleUncertainty(input);
        if (criticalSigma) {
            result.criticalAngleEstimate.value = result.criticalAngleDeg.value_or(0.0);
            result.criticalAngleEstimate.standardUncertainty = *criticalSigma;
            result.criticalAngleEstimate.valid = true;
        }

        const double upperAngle = result.criticalAngleDeg.value_or(90.0);
        for (int halfDegree = 0; halfDegree <= 180; ++halfDegree) {
            const double incidentAngle = halfDegree * 0.5;
            if (incidentAngle > upperAngle) break;
            const double sineTransmitted = input.n1 *
                std::sin(incidentAngle * kDegreesToRadians) / input.n2;
            if (std::fabs(sineTransmitted) <= 1.0) {
                result.refractedCurve.emplace_back(
                    incidentAngle, std::asin(sineTransmitted) / kDegreesToRadians);
            }
        }
        return result;
    }

    result.sweep = buildRefractionSweep(input);
    std::vector<double> xValues;
    std::vector<double> yValues;
    std::vector<double> yUncertainties;
    for (const auto& row : result.sweep.rows) {
        if (row.size() < 7 || !std::isfinite(row[1])) continue;
        xValues.push_back(row[2]);
        yValues.push_back(row[3]);
        yUncertainties.push_back(row[6]);
    }
    result.regression = ER::linearFit(xValues, yValues, yUncertainties);
    if (result.regression.ok) {
        result.regressionLine = {
            {0.0, result.regression.intercept},
            {0.6, result.regression.slope * 0.6 + result.regression.intercept}
        };
    }
    return result;
}

} // namespace phy104::RefractionExperiment
