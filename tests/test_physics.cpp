// Physics unit tests for the core calculation engines (no Qt, no test framework).
// Follows the same pattern as test_core.cpp: plain C++ with CHECK macros.
// Tests every experiment's physics functions with known values and edge cases.
//
// Build: add_executable(test_physics test_physics.cpp)
//        target_link_libraries(test_physics PRIVATE phy104_core)

#include "PhysicsCalculator.h"
#include "ThickLens.h"
#include "WaveExperiments.h"
#include "ExperimentReports.h"
#include "FieldIds.h"
#include "RefractionExperiment.h"

#include <cmath>
#include <iostream>
#include <limits>
#include <vector>

using namespace phy104;
using namespace phy104::PhysicsCalculator;
using namespace phy104::WaveExperiments;

constexpr double kPi = 3.14159265358979323846;

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { ++g_failures; \
    std::cerr << "FAIL line " << __LINE__ << ": " #cond "\n"; } } while (0)

static bool near(double a, double b, double tol = 1e-6) {
    if (std::isnan(a) && std::isnan(b)) return true;
    return std::fabs(a - b) < tol;
}

// ============================================================================
// 1. Snell's Law (Refraction & TIR)
// ============================================================================
static void testRefraction() {
    std::cout << "--- Snell's Law / Refraction & TIR ---\n";

    // Normal incidence: θ₂ = 0 regardless of n₁, n₂
    {
        auto r = refraction(1.5, 1.0, 0.0);
        CHECK(r.valid);
        CHECK(!r.totalInternalReflection);
        CHECK(near(r.refractedDeg, 0.0));
        CHECK(near(r.reflectedDeg, 0.0));
    }

    // Air → glass, 30°: sin θ₂ = sin(30°)/1.5 = 0.333..., θ₂ = asin(1/3) ≈ 19.4712°
    {
        auto r = refraction(1.0, 1.5, 30.0);
        CHECK(r.valid);
        CHECK(!r.totalInternalReflection);
        CHECK(near(r.refractedDeg, 19.47122063, 1e-4));
    }

    // Glass → air, 30°: sin θ₂ = 1.5 * sin(30°) / 1.0 = 0.75, θ₂ = asin(0.75) ≈ 48.5904°
    {
        auto r = refraction(1.5, 1.0, 30.0);
        CHECK(r.valid);
        CHECK(!r.totalInternalReflection);
        CHECK(near(r.refractedDeg, 48.59037789, 1e-4));
    }

    // TIR threshold: glass → air at critical angle θc = asin(1.0/1.5) ≈ 41.8103°
    {
        auto crit = criticalAngleDeg(1.5, 1.0);
        CHECK(crit.has_value());
        CHECK(near(*crit, 41.81031490, 1e-4));

        // At exactly the critical angle, sin θ₂ = 1 → θ₂ = 90°, not TIR yet
        auto r = refraction(1.5, 1.0, *crit);
        CHECK(r.valid);
        CHECK(!r.totalInternalReflection);
        CHECK(near(r.refractedDeg, 90.0, 1e-4));
    }

    // Beyond critical angle: TIR
    {
        auto r = refraction(1.5, 1.0, 50.0);
        CHECK(r.valid);
        CHECK(r.totalInternalReflection);
        CHECK(near(r.reflectedDeg, 50.0));
    }

    // Going into a denser medium: no TIR ever
    {
        auto r = refraction(1.0, 1.5, 89.0);
        CHECK(r.valid);
        CHECK(!r.totalInternalReflection);
    }

    // Equal indices: no bending
    {
        auto r = refraction(1.5, 1.5, 45.0);
        CHECK(r.valid);
        CHECK(!r.totalInternalReflection);
        CHECK(near(r.refractedDeg, 45.0));
    }

    // Edge cases: invalid indices
    {
        auto r = refraction(0.0, 1.0, 30.0);
        CHECK(!r.valid);

        auto r2 = refraction(1.0, 0.0, 30.0);
        CHECK(!r2.valid);

        auto r3 = refraction(-1.0, 1.0, 30.0);
        CHECK(!r3.valid);
    }

    // criticalAngleDeg returns nullopt when n₁ <= n₂
    {
        CHECK(!criticalAngleDeg(1.0, 1.5).has_value());
        CHECK(!criticalAngleDeg(1.5, 1.5).has_value());
        CHECK(!criticalAngleDeg(0.0, 1.0).has_value());
    }

    // Grazing incidence (θ₁ → 90°): sin θ₂ = n₁/n₂, may or may not TIR
    {
        auto r = refraction(1.0, 1.5, 89.999);
        CHECK(r.valid);
        CHECK(!r.totalInternalReflection);
    }

    // The page model now owns validation/reporting and its sweep, regression, critical-angle and graph calculations.
    const auto sameRegister = [](const LcdRegister& actual, const LcdRegister& expected) {
        return actual.title == expected.title && actual.mode == expected.mode &&
            actual.resultFirst == expected.resultFirst && actual.lines == expected.lines &&
            actual.resultLabel == expected.resultLabel && actual.resultValue == expected.resultValue &&
            actual.extraLines == expected.extraLines && actual.footer == expected.footer &&
            actual.isError == expected.isError;
    };
    const auto sameReport = [&](const Report& actual, const Report& expected) {
        if (actual.valid != expected.valid || actual.paused != expected.paused ||
            actual.errorCode != expected.errorCode || actual.headline != expected.headline ||
            actual.footnote != expected.footnote || actual.statusText != expected.statusText ||
            actual.parameters != expected.parameters || actual.registers.size() != expected.registers.size() ||
            actual.notices.size() != expected.notices.size() || actual.issues.size() != expected.issues.size() ||
            !sameRegister(actual.retained, expected.retained)) return false;
        for (std::size_t i = 0; i < actual.registers.size(); ++i)
            if (!sameRegister(actual.registers[i], expected.registers[i])) return false;
        for (std::size_t i = 0; i < actual.notices.size(); ++i)
            if (actual.notices[i].title != expected.notices[i].title ||
                actual.notices[i].body != expected.notices[i].body ||
                actual.notices[i].error != expected.notices[i].error) return false;
        for (std::size_t i = 0; i < actual.issues.size(); ++i)
            if (actual.issues[i].field != expected.issues[i].field ||
                actual.issues[i].message != expected.issues[i].message ||
                actual.issues[i].label != expected.issues[i].label) return false;
        return true;
    };
    const auto sameSeries = [](const DataSeries& actual, const DataSeries& expected) {
        if (actual.id != expected.id || actual.name != expected.name || actual.description != expected.description ||
            actual.note != expected.note || actual.headers != expected.headers || actual.analysis != expected.analysis ||
            actual.rows.size() != expected.rows.size()) return false;
        for (std::size_t row = 0; row < actual.rows.size(); ++row) {
            if (actual.rows[row].size() != expected.rows[row].size()) return false;
            for (std::size_t column = 0; column < actual.rows[row].size(); ++column) {
                const double a = actual.rows[row][column];
                const double b = expected.rows[row][column];
                if (a != b && !(std::isnan(a) && std::isnan(b))) return false;
            }
        }
        return true;
    };
    {
        RefractionInput input;
        const auto model = RefractionExperiment::evaluate(input);
        CHECK(!model.report.paused);
        CHECK(sameReport(model.report, ExperimentReports::refraction(input)));
        CHECK(sameSeries(model.sweep, ExperimentReports::refractionSweep(input)));
        CHECK(model.sweep.rows.size() == 8);
        CHECK(model.rayOutcome && model.rayOutcome->valid);
        CHECK(model.rayOutcome && near(model.rayOutcome->refractedDeg, 48.59037789, 1e-8));
        CHECK(model.report.headline == "θ₂ = 48.5904°");
        CHECK(model.regression.ok);
        CHECK(near(model.regression.slope, 1.5, 1e-8));
        CHECK(model.regressionLine.size() == 2);
        CHECK(near(model.regressionLine.front().first, 0.0));
        CHECK(near(model.regressionLine.back().second, 0.9, 1e-8));
    }
    {
        RefractionInput input;
        input.theta1 = 50.0;
        input.sigmaN1 = 0.02;
        input.sigmaN2 = 0.01;
        input.sigmaTheta1 = 0.25;
        const auto model = RefractionExperiment::evaluate(input);
        CHECK(sameReport(model.report, ExperimentReports::refraction(input)));
        CHECK(sameSeries(model.sweep, ExperimentReports::refractionSweep(input)));
        CHECK(model.report.headline.find("TIR") != std::string::npos);
        CHECK(model.regression.ok);
    }
    {
        RefractionInput input;
        input.tirMode = true;
        input.theta1 = 50.0;
        input.sigmaN1 = 0.01;
        input.sigmaN2 = 0.02;
        const auto model = RefractionExperiment::evaluate(input);
        CHECK(!model.report.paused);
        CHECK(sameReport(model.report, ExperimentReports::refraction(input)));
        CHECK(sameSeries(model.sweep, ExperimentReports::tirSweep(input)));
        CHECK(model.sweep.rows.size() == 19);
        CHECK(model.rayOutcome && model.rayOutcome->totalInternalReflection);
        CHECK(model.criticalAngleDeg.has_value());
        CHECK(near(*model.criticalAngleDeg, 41.81031490, 1e-6));
        CHECK(model.criticalAngleEstimate.valid);
        CHECK(model.criticalAngleEstimate.standardUncertainty > 0.0);
        const double criticalRatio = input.n2 / input.n1;
        const double criticalRoot = std::sqrt(1.0 - criticalRatio * criticalRatio);
        const double degreesPerRadian = 180.0 / kPi;
        const double dCriticalDn1 = degreesPerRadian * (-input.n2 / (input.n1 * input.n1)) / criticalRoot;
        const double dCriticalDn2 = degreesPerRadian * (1.0 / input.n1) / criticalRoot;
        const double expectedCriticalSigma = std::hypot(dCriticalDn1 * input.sigmaN1,
                                                        dCriticalDn2 * input.sigmaN2);
        CHECK(near(model.criticalAngleEstimate.standardUncertainty, expectedCriticalSigma, 1e-7));
        CHECK(!model.refractedCurve.empty());
        CHECK(near(model.refractedCurve.back().first, 41.5, 1e-12));
        CHECK(model.refractedCurve.back().second <= 90.0);
        CHECK(std::isnan(model.sweep.rows[9][1]));
    }
    {
        RefractionInput input;
        input.tirMode = true;
        input.n1 = 1.0;
        input.n2 = 1.5;
        const auto model = RefractionExperiment::evaluate(input);
        CHECK(!model.report.paused);
        CHECK(sameReport(model.report, ExperimentReports::refraction(input)));
        CHECK(sameSeries(model.sweep, ExperimentReports::tirSweep(input)));
        CHECK(model.rayOutcome && !model.rayOutcome->totalInternalReflection);
        CHECK(!model.criticalAngleDeg.has_value());
        CHECK(model.refractedCurve.size() == 181);
        CHECK(near(model.refractedCurve.back().first, 90.0));
    }
    {
        RefractionInput input;
        input.tirMode = true;
        const auto critical = criticalAngleDeg(input.n1, input.n2);
        CHECK(critical.has_value());
        input.theta1 = critical.value_or(41.81031490);
        const auto model = RefractionExperiment::evaluate(input);
        CHECK(!model.report.paused);
        CHECK(sameReport(model.report, ExperimentReports::refraction(input)));
        CHECK(model.rayOutcome && model.rayOutcome->valid && !model.rayOutcome->totalInternalReflection);
        CHECK(near(model.rayOutcome->refractedDeg, 90.0, 1e-5));
        CHECK(model.report.registers.front().resultValue == "PARTIAL");
    }
    {
        RefractionInput invalid;
        invalid.n2 = 0.0;
        const auto model = RefractionExperiment::evaluate(invalid);
        CHECK(model.report.paused);
        CHECK(sameReport(model.report, ExperimentReports::refraction(invalid)));
        CHECK(!model.rayOutcome.has_value());
        CHECK(model.sweep.rows.empty());
        CHECK(model.refractedCurve.empty());
        CHECK(!model.regression.ok);
    }
    {
        const auto validModel = RefractionExperiment::evaluate(RefractionInput{});
        const ReportContext context{&validModel.report, "RUN 008"};
        const double badSigmas[]{-0.1, std::numeric_limits<double>::quiet_NaN(),
                                 std::numeric_limits<double>::infinity()};
        const struct { double RefractionInput::*member; const char* field; } sigmaFields[]{
            {&RefractionInput::sigmaN1, FieldIds::sigmaRefractiveIndex1},
            {&RefractionInput::sigmaN2, FieldIds::sigmaRefractiveIndex2},
            {&RefractionInput::sigmaTheta1, FieldIds::sigmaIncidentAngle}};
        for (const auto& sigmaField : sigmaFields) {
            for (double badSigma : badSigmas) {
                RefractionInput invalid;
                invalid.*(sigmaField.member) = badSigma;
                const auto pausedModel = RefractionExperiment::evaluate(invalid, context);
                CHECK(pausedModel.report.paused);
                CHECK(sameReport(pausedModel.report, ExperimentReports::refraction(invalid, context)));
                CHECK(pausedModel.report.issues.size() == 1);
                CHECK(pausedModel.report.issues.front().field == sigmaField.field);
                CHECK(!pausedModel.rayOutcome.has_value());
                CHECK(pausedModel.sweep.rows.empty());
                CHECK(pausedModel.refractedCurve.empty());
                CHECK(!pausedModel.regression.ok);
            }
        }
    }
    {
        const auto validModel = RefractionExperiment::evaluate(RefractionInput{});
        RefractionInput invalid;
        invalid.theta1 = 90.0;
        const ReportContext context{&validModel.report, "RUN 007"};
        const auto pausedModel = RefractionExperiment::evaluate(invalid, context);
        CHECK(pausedModel.report.paused);
        CHECK(sameReport(pausedModel.report, ExperimentReports::refraction(invalid, context)));
        CHECK(pausedModel.report.registers.size() == 2);
        CHECK(pausedModel.report.registers.back().title == "LAST VALID / RUN 007");
    }
}

// ============================================================================
// 2. Thin / Thick Lens
// ============================================================================
static void testLens() {
    std::cout << "--- Thin / Thick Lens ---\n";

    // ---- imageFormation (thin lens / mirror) ----
    // Converging lens f=10cm, object at 30cm: 1/s' = 1/10 - 1/30 = 2/30 → s' = 15cm
    {
        auto img = imageFormation(30.0, 10.0);
        CHECK(img.valid);
        CHECK(!img.atInfinity);
        CHECK(near(img.imageDistance, 15.0));
        CHECK(near(img.magnification, -0.5));
        CHECK(img.real);
        CHECK(!img.upright);
    }

    // Object at focal point: image at infinity
    {
        auto img = imageFormation(10.0, 10.0);
        CHECK(img.valid);
        CHECK(img.atInfinity);
    }

    // Object inside focal length: virtual image
    {
        auto img = imageFormation(5.0, 10.0);
        CHECK(img.valid);
        CHECK(near(img.imageDistance, -10.0));
        CHECK(near(img.magnification, 2.0));
        CHECK(!img.real);
        CHECK(img.upright);
    }

    // Diverging lens f=-10cm, object at 30cm: 1/s' = -1/10 - 1/30 = -4/30 → s' = -7.5cm
    {
        auto img = imageFormation(30.0, -10.0);
        CHECK(img.valid);
        CHECK(near(img.imageDistance, -7.5));
        CHECK(near(img.magnification, 0.25));
        CHECK(!img.real);
        CHECK(img.upright);
    }

    // Edge cases: f = 0 or s = 0 → invalid
    {
        auto img = imageFormation(30.0, 0.0);
        CHECK(!img.valid);

        auto img2 = imageFormation(0.0, 10.0);
        CHECK(!img2.valid);
    }

    // ---- thinLensImage (comparison line for thick lens) ----
    {
        CHECK(near(ThickLens::thinLensImage(30.0, 10.0), 15.0));
        CHECK(near(ThickLens::thinLensImage(30.0, -10.0), -7.5));
    }

    // ---- Thick lens: biconvex, n=1.5, R1=10cm, R2=-10cm, t=2cm ----
    // Thin-lens limit check: as t → 0, thick lens should approach thin lens
    {
        ThickLensInput in;
        in.n = 1.5; in.nMedium = 1.0; in.r1 = 10.0; in.r2 = -10.0;
        in.thickness = 2.0; in.diameter = 5.0; in.objectDistance = 30.0;
        auto r = ThickLens::analyse(in);
        CHECK(r.valid);
        CHECK(r.converging);
        // Power: P = (1.5-1)(1/10 - 1/(-10)) + (1.5-1)²*2/(1.5*10*(-10))
        //       = 0.5*(0.2) + 0.25*2/(-150) = 0.1 - 0.003333... = 0.096666...
        CHECK(near(r.power, 0.0966667, 1e-4));
        CHECK(near(r.focalLength, 1.0 / 0.0966667, 1e-3));
    }

    // Thin-lens limit: t = 0 should give exactly the thin-lens result
    {
        ThickLensInput thin;
        thin.n = 1.5; thin.nMedium = 1.0; thin.r1 = 10.0; thin.r2 = -10.0;
        thin.thickness = 0.0; thin.diameter = 5.0; thin.objectDistance = 30.0;
        auto r = ThickLens::analyse(thin);
        CHECK(r.valid);
        // With t=0: P = (n-1)(1/R1 - 1/R2) = 0.5*(0.1+0.1) = 0.1 → f = 10cm
        CHECK(near(r.power, 0.1, 1e-6));
        CHECK(near(r.focalLength, 10.0, 1e-6));
        // h1 = h2 = 0 when t = 0 (principal planes at the lens)
        CHECK(near(r.h1, 0.0, 1e-9));
        CHECK(near(r.h2, 0.0, 1e-9));
        // Imaging: same as thin lens f=10, s=30 → s' = 15
        CHECK(near(r.imageFromH2, 15.0, 1e-6));
        CHECK(near(r.magnification, -0.5, 1e-6));
    }

    // Edge cases: invalid inputs
    {
        ThickLensInput bad;
        bad.n = 0.0; bad.nMedium = 1.0; bad.r1 = 10.0; bad.r2 = -10.0;
        bad.thickness = 2.0; bad.diameter = 5.0; bad.objectDistance = 30.0;
        auto r = ThickLens::analyse(bad);
        CHECK(!r.valid);
    }

    {
        ThickLensInput bad;
        bad.n = 1.5; bad.nMedium = 1.0; bad.r1 = 0.0; bad.r2 = -10.0;
        bad.thickness = 2.0; bad.diameter = 5.0; bad.objectDistance = 30.0;
        auto r = ThickLens::analyse(bad);
        CHECK(!r.valid);
    }

    // ---- Plano-convex identification ----
    {
        ThickLensInput p;
        p.n = 1.5; p.nMedium = 1.0; p.r1 = 0.0; p.r2 = -10.0;
        p.thickness = 2.0; p.diameter = 5.0; p.objectDistance = 30.0;
        auto r = ThickLens::analyse(p);
        CHECK(!r.valid);  // r1 = 0 is rejected (radius cannot be zero)
    }
}

// ============================================================================
// 3. Wave Interference (Double-Slit + Single-Slit Envelope)
// ============================================================================
static void testWaveInterference() {
    std::cout << "--- Wave Interference ---\n";

    // ---- fringeSpacing: β = λL/d ----
    // λ = 600nm, L = 1.5m, d = 0.25mm → β = 600e-9 * 1.5 / 0.25e-3 = 3.6e-3 m = 3.6mm
    {
        double beta = fringeSpacing(600e-9, 1.5, 0.25e-3);
        CHECK(near(beta, 0.0036, 1e-9));
    }

    // Edge case: d = 0 → return 0 (guarded)
    {
        double beta = fringeSpacing(600e-9, 1.5, 0.0);
        CHECK(near(beta, 0.0));
    }

    // Negative wavelength → still computes (physics says λ > 0 but function guards d only)
    // The function only guards d == 0, not lambda sign — that's by design
    {
        double beta = fringeSpacing(-600e-9, 1.5, 0.25e-3);
        CHECK(near(beta, -0.0036, 1e-9));
    }

    // ---- fringePosition: y_m = mλL/d ----
    // m = 2, λ = 600nm, L = 1.5m, d = 0.25mm → y₂ = 2 * 3.6mm = 7.2mm
    {
        double y = fringePosition(2, 600e-9, 1.5, 0.25e-3);
        CHECK(near(y, 0.0072, 1e-9));
    }

    // Negative order
    {
        double y = fringePosition(-1, 600e-9, 1.5, 0.25e-3);
        CHECK(near(y, -0.0036, 1e-9));
    }

    // Zero order → y = 0
    {
        double y = fringePosition(0, 600e-9, 1.5, 0.25e-3);
        CHECK(near(y, 0.0));
    }

    // ---- exact finite-screen geometry: Δr = r₂-r₁ ----
    {
        const double y = 12.0e-3, lambda = 600e-9, screen = 1.5, separation = 0.25e-3;
        const double r1 = std::hypot(screen, y - separation / 2.0);
        const double r2 = std::hypot(screen, y + separation / 2.0);
        CHECK(near(doubleSlitPathDifference(y, screen, separation), r2 - r1, 1e-14));
        CHECK(near(doubleSlitPathDifference(0.0, screen, separation), 0.0));
        CHECK(std::isnan(doubleSlitPathDifference(y, screen, -separation)));

        const double yBright = fringePositionExact(3, lambda, screen, separation);
        CHECK(std::isfinite(yBright));
        CHECK(near(doubleSlitPathDifference(yBright, screen, separation), 3.0 * lambda, 1e-15));
        CHECK(near(relativeIntensity(yBright, lambda, screen, separation), 1.0, 1e-12));

        const double yDark = screenPositionForPathDifference(lambda / 2.0, screen, separation);
        CHECK(std::isfinite(yDark));
        CHECK(near(doubleSlitPathDifference(yDark, screen, separation), lambda / 2.0, 1e-15));
        CHECK(near(relativeIntensity(yDark, lambda, screen, separation), 0.0, 1e-12));
        CHECK(near(screenPositionForPathDifference(-lambda / 2.0, screen, separation), -yDark, 1e-12));
        CHECK(std::isnan(screenPositionForPathDifference(separation, screen, separation)));
        CHECK(std::isnan(screenPositionForPathDifference(0.0, 0.0, separation)));
    }

    // For small angles, the exact path-difference position approaches y ≈ mλL/d.
    {
        double yExact = fringePositionExact(1, 600e-9, 1.5, 0.25e-3);
        double yApprox = fringePosition(1, 600e-9, 1.5, 0.25e-3);
        CHECK(near(yExact, yApprox, 3e-8));
    }

    // Orders with |mλ/d| >= 1 have no finite screen position; NaN is not a central fringe.
    {
        double atGrazing = fringePositionExact(1, 250e-6, 1.5, 0.25e-3);
        double beyondGrazing = fringePositionExact(500, 600e-9, 1.5, 0.25e-3);
        CHECK(std::isnan(atGrazing));
        CHECK(std::isnan(beyondGrazing));
        CHECK(std::isnan(fringePositionExact(1, 600e-9, 1.5, 0.0)));
        CHECK(std::isnan(fringePositionExact(1, std::numeric_limits<double>::quiet_NaN(), 1.5, 0.25e-3)));
    }

    // β ≈ λL/d increases with wavelength and screen distance, and decreases with slit separation.
    {
        const double beta = fringeSpacing(500e-9, 1.0, 0.25e-3);
        CHECK(fringeSpacing(600e-9, 1.0, 0.25e-3) > beta);
        CHECK(fringeSpacing(500e-9, 2.0, 0.25e-3) > beta);
        CHECK(fringeSpacing(500e-9, 1.0, 0.125e-3) > beta);
    }

    // ---- equal-source intensity from exact Δr: I/Imax = cos²(πΔr/λ) ----
    // The center is bright for equal-phase sources.
    {
        double I = relativeIntensity(0.0, 600e-9, 1.5, 0.25e-3);
        CHECK(near(I, 1.0));
    }

    // Exact first dark fringe is at Δr = λ/2, not merely the far-field y ≈ λL/(2d).
    {
        const double yMin = screenPositionForPathDifference(600e-9 / 2.0, 1.5, 0.25e-3);
        CHECK(near(doubleSlitPathDifference(yMin, 1.5, 0.25e-3), 300e-9, 1e-15));
        CHECK(near(relativeIntensity(yMin, 600e-9, 1.5, 0.25e-3), 0.0, 1e-12));
    }

    // Edge case: λ * L = 0 → return 0 (guarded)
    {
        double I = relativeIntensity(1.0, 0.0, 1.5, 0.25e-3);
        CHECK(near(I, 0.0));

        double I2 = relativeIntensity(1.0, 600e-9, 0.0, 0.25e-3);
        CHECK(near(I2, 0.0));
    }

    // ---- singleSlitEnvelope: sinc²(β), β = π a y / λL ----
    // At y = 0: β = 0 → sinc²(0) = 1
    {
        double env = singleSlitEnvelope(0.0, 600e-9, 1.5, 0.1e-3);
        CHECK(near(env, 1.0));
    }

    // First minimum of single slit: β = π → sin(π)/π = 0 → envelope = 0
    // β = π * a * y / (λ * L) = π → y = λ * L / a
    {
        double yFirstMin = 600e-9 * 1.5 / 0.1e-3;  // = 9mm
        double env = singleSlitEnvelope(yFirstMin, 600e-9, 1.5, 0.1e-3);
        CHECK(near(env, 0.0, 1e-6));
    }

    // Edge case: no slit, no wavelength or no screen distance → NaN. 1.0 used to claim a fully
    // bright envelope where there is no pattern at all.
    {
        CHECK(std::isnan(singleSlitEnvelope(1.0, 600e-9, 1.5, 0.0)));
        CHECK(std::isnan(singleSlitEnvelope(1.0, 600e-9, 1.5, -0.1e-3)));
        CHECK(std::isnan(singleSlitEnvelope(1.0, 0.0, 1.5, 0.1e-3)));
        CHECK(std::isnan(singleSlitEnvelope(1.0, 600e-9, 0.0, 0.1e-3)));
        CHECK(std::isnan(singleSlitEnvelope(1.0, 600e-9, -1.5, 0.1e-3)));
        CHECK(std::isnan(singleSlitEnvelope(std::numeric_limits<double>::quiet_NaN(), 600e-9, 1.5, 0.1e-3)));
        CHECK(std::isnan(singleSlitEnvelope(1.0, std::numeric_limits<double>::infinity(), 1.5, 0.1e-3)));
    }

    // ---- relativeIntensityUnequal: I = I1 + I2 + 2√(I1I₂)cos(δ) ----
    // Equal intensities, at constructive interference (δ = 0): the normalized intensity is 1.
    // The function normalizes the constructive maximum to 1.0, matching the chart's I/Imax scale.
    {
        double I = relativeIntensityUnequal(0.0, 600e-9, 1.5, 0.25e-3, 1.0);
        CHECK(near(I, 1.0, 1e-6));
    }

    // At an exact destructive order, equal coherent sources cancel.
    {
        const double yMin = screenPositionForPathDifference(600e-9 / 2.0, 1.5, 0.25e-3);
        double I = relativeIntensityUnequal(yMin, 600e-9, 1.5, 0.25e-3, 1.0);
        CHECK(near(I, 0.0, 1e-12));
    }

    // Unequal source intensities leave a nonzero minimum and reduce fringe visibility.
    {
        constexpr double ratio = 0.25;
        const double yDark = screenPositionForPathDifference(600e-9 / 2.0, 1.5, 0.25e-3);
        const double minimum = relativeIntensityUnequal(yDark, 600e-9, 1.5, 0.25e-3, ratio);
        const double expectedMinimum = std::pow((1.0 - std::sqrt(ratio)) / (1.0 + std::sqrt(ratio)), 2);
        const double contrast = (1.0 - minimum) / (1.0 + minimum);
        CHECK(near(minimum, expectedMinimum, 1e-12));
        CHECK(near(contrast, 2.0 * std::sqrt(ratio) / (1.0 + ratio), 1e-12));
        CHECK(near(relativeIntensityUnequal(0.0, 600e-9, 1.5, 0.25e-3, ratio), 1.0, 1e-12));
    }

    // Edge case: λ * L = 0 → return 0 (guarded)
    {
        double I = relativeIntensityUnequal(1.0, 0.0, 1.5, 0.25e-3, 1.0);
        CHECK(near(I, 0.0));
    }

    // Invalid ratios should be rejected rather than entering sqrt of a negative value.
    {
        CHECK(!std::isfinite(relativeIntensityUnequal(0.0, 600e-9, 1.5, 0.25e-3, -1.0)));
        CHECK(near(relativeIntensityUnequal(0.0, 600e-9, 1.5, 0.25e-3, 1e300), 1.0));
    }
}

// ============================================================================
// 4. Thin-Film Interference
// ============================================================================
static void testThinFilm() {
    std::cout << "--- Thin-Film Interference ---\n";

    // ---- thinFilmReflectance(thickness, n, wavelength) ----
    // Simple case: n₀=1, n=1.5, t=100nm, λ=600nm
    // phase = 2π * n * t / λ = 2π * 1.5 * 100 / 600 = π/2
    // oneReversal: n=1.5 > n₀=1 → top reversal; n₂=n=1.5 → no bottom reversal (n₂ = n)
    // Wait, this overload has n₂ = n (no substrate contrast), so topRev=true, botRev=false
    // oneReversal = true → R = sin²(phase) = sin²(π/2) = 1
    {
        double R = thinFilmReflectance(100.0, 1.5, 600.0);
        CHECK(near(R, 1.0, 1e-6));
    }

    // λ such that phase = π → sin²(π) = 0
    // 2π * 1.5 * 100 / λ = π → λ = 300nm
    {
        double R = thinFilmReflectance(100.0, 1.5, 300.0);
        CHECK(near(R, 0.0, 1e-6));
    }

    // Edge case: wavelength <= 0 → return 0
    {
        double R = thinFilmReflectance(100.0, 1.5, 0.0);
        CHECK(near(R, 0.0));

        double R2 = thinFilmReflectance(100.0, 1.5, -100.0);
        CHECK(near(R2, 0.0));
    }

    // ---- thinFilmReflectance(thickness, n0, n, n2, wavelength, theta) ----
    // Case n0 < n < n2: top reversal (n > n0), bottom reversal (n2 > n)
    //   → two reversals → net 0 → R = cos²(phase)
    // Case n0 < n > n2: top reversal (n > n0), no bottom reversal (n2 < n)
    //   → one reversal → net π → R = sin²(phase)

    double t = 100.0, n0 = 1.0, n = 1.5, n2 = 2.0, lambda = 600.0, theta = 0.0;

    // n0 < n < n2 → two reversals → cos²
    {
        double phase = kPi * 2.0 * n * t / lambda;  // = 2π*1.5*100/600 = π/2
        double expected = std::pow(std::cos(phase), 2);  // cos²(π/2) = 0
        double R = thinFilmReflectance(t, n0, n, n2, lambda, theta);
        CHECK(near(R, expected, 1e-6));
    }

    // n0 < n > n2 → one reversal → sin²
    {
        double n2b = 1.0;  // n > n2
        double phase = kPi * 2.0 * n * t / lambda;  // = π/2
        double expected = std::pow(std::sin(phase), 2);  // sin²(π/2) = 1
        double R = thinFilmReflectance(t, n0, n, n2b, lambda, theta);
        CHECK(near(R, expected, 1e-6));
    }

    // Two reversals (n₀ < n < n₂): the first bright thickness is λ/(2n) and λ/(4n) is dark;
    // one reversal is the mirror image. This is what the register's "first bright thickness" reports.
    {
        CHECK(near(thinFilmReflectance(200.0, 1.0, 1.5, 2.0, 600.0, 0.0), 1.0, 1e-9));   // cos²(π) = 1
        CHECK(near(thinFilmReflectance(100.0, 1.0, 1.5, 2.0, 600.0, 0.0), 0.0, 1e-9));   // cos²(π/2) = 0
        CHECK(near(thinFilmReflectance(100.0, 1.0, 1.5, 1.0, 600.0, 0.0), 1.0, 1e-9));   // sin²(π/2) = 1
        CHECK(near(thinFilmReflectance(200.0, 1.0, 1.5, 1.0, 600.0, 0.0), 0.0, 1e-9));   // sin²(π) = 0
    }

    // The two-beam phase branch is the XOR of the reflection reversals at
    // n0|n and n|n2. Check all four orderings at a quarter-wave film phase.
    {
        const double tQuarter = 600.0 / (4.0 * 1.5);
        CHECK(near(thinFilmReflectance(tQuarter, 1.0, 1.5, 1.0, 600.0, 0.0), 1.0, 1e-12)); // one reversal
        CHECK(near(thinFilmReflectance(tQuarter, 1.0, 1.5, 2.0, 600.0, 0.0), 0.0, 1e-12)); // two reversals
        CHECK(near(thinFilmReflectance(tQuarter, 2.0, 1.5, 1.0, 600.0, 0.0), 0.0, 1e-12)); // zero reversals
        CHECK(near(thinFilmReflectance(tQuarter, 2.0, 1.5, 2.0, 600.0, 0.0), 1.0, 1e-12)); // one reversal
    }

    // Oblique incidence: the path difference carries cosθₜ, so the first bright thickness grows by 1/cosθₜ
    {
        const double cosThetaT = std::sqrt(1.0 - std::pow(std::sin(60.0 * kPi / 180.0) / 1.5, 2));   // 0.81650
        CHECK(near(cosThetaT, 0.81649658, 1e-6));
        const double oneReversalFirst = 600.0 / (4.0 * 1.5 * cosThetaT);      // λ/(4n·cosθₜ) = 122.4745 nm
        const double twoReversalFirst = 600.0 / (2.0 * 1.5 * cosThetaT);      // λ/(2n·cosθₜ) = 244.9490 nm
        CHECK(near(oneReversalFirst, 122.4745, 1e-3) && near(twoReversalFirst, 244.9490, 1e-3));
        CHECK(near(thinFilmReflectance(oneReversalFirst, 1.0, 1.5, 1.0, 600.0, 60.0), 1.0, 1e-6));
        CHECK(near(thinFilmReflectance(twoReversalFirst, 1.0, 1.5, 2.0, 600.0, 60.0), 1.0, 1e-6));
        // the normal-incidence bright thickness is no longer bright at 60°, and R follows sin² of the tilted phase
        const double R = thinFilmReflectance(100.0, 1.0, 1.5, 1.5, 600.0, 60.0);
        CHECK(!near(R, 1.0, 1e-3));
        CHECK(near(R, std::pow(std::sin(kPi * 2.0 * 1.5 * 100.0 * cosThetaT / 600.0), 2), 1e-9));
    }

    // Edge cases: invalid parameters → return 0
    {
        double R = thinFilmReflectance(100.0, 1.0, 1.5, 2.0, 0.0, 0.0);
        CHECK(near(R, 0.0));

        double R2 = thinFilmReflectance(0.0, 1.0, 1.5, 2.0, 600.0, 0.0);
        CHECK(near(R2, 0.0));

        double R3 = thinFilmReflectance(100.0, 1.0, 0.0, 2.0, 600.0, 0.0);
        CHECK(near(R3, 0.0));

        double R4 = thinFilmReflectance(100.0, 1.0, 1.5, 0.0, 600.0, 0.0);
        CHECK(near(R4, 0.0));
    }

    // ---- thinFilmColourVisibility: V = exp(-orders²/2.2) ----
    // Thin film: opd small → orders small → V ≈ 1
    {
        double V = thinFilmColourVisibility(50.0, 1.5);
        CHECK(V > 0.9);  // very thin film → high visibility
    }

    // Thick film: opd large → orders large → V ≈ 0
    {
        double V = thinFilmColourVisibility(5000.0, 1.5);
        CHECK(V < 0.1);  // thick film → washed out
    }

    // Edge case: opd <= 0 → return 0
    {
        double V = thinFilmColourVisibility(0.0, 1.5);
        CHECK(near(V, 0.0));

        double V2 = thinFilmColourVisibility(-100.0, 1.5);
        CHECK(near(V2, 0.0));
    }
}

// ============================================================================
// 5. Diffraction Grating
// ============================================================================
static void testGrating() {
    std::cout << "--- Diffraction Grating ---\n";

    // ---- allowedGratingOrders: |mλ/d| <= 1 ----
    // N = 5000 lines/cm → d = 0.01/5000 = 2e-6 m = 2000nm
    // λ = 600nm → d/λ = 2000/600 = 3.33 → |m| <= 3
    // Expected orders: -3, -2, -1, 0, 1, 2, 3 (7 orders)
    {
        auto orders = allowedGratingOrders(5000.0, 600.0, 0.0);
        CHECK(orders.size() == 7);
        CHECK(orders[0] == -3);
        CHECK(orders[3] == 0);
        CHECK(orders[6] == 3);
    }

    // Normal incidence, λ > d → only m = 0
    {
        auto orders = allowedGratingOrders(1000.0, 20000.0, 0.0);  // d = 10µm, λ = 20µm > d
        CHECK(orders.size() == 1);
        CHECK(orders[0] == 0);
    }

    // Oblique incidence: the allowed range shifts with sin θᵢ (d = 2000 nm, λ = 600 nm, θᵢ = 30°)
    // mλ/d − sin θᵢ must stay in [−1, 1]: m = −1 … +5, where +5 lands exactly on +90° and −2 / +6 are past the horizon
    {
        auto orders = allowedGratingOrders(5000.0, 600.0, 30.0);
        CHECK(orders.size() == 7);
        CHECK(orders.front() == -1 && orders.back() == 5);
        bool contiguous = true;
        for (std::size_t i = 1; i < orders.size(); ++i) contiguous = contiguous && orders[i] == orders[i - 1] + 1;
        CHECK(contiguous);
        // the mirror image at θᵢ = −30°: the same count, the orders negated
        auto mirrored = allowedGratingOrders(5000.0, 600.0, -30.0);
        CHECK(mirrored.size() == 7 && mirrored.front() == -5 && mirrored.back() == 1);
        // the zero order is undeviated: sin θ₀ = −sin θᵢ
        CHECK(near(gratingIntensity(-30.0, 5000.0, 600.0, 20, 30.0), 1.0, 1e-9));
    }

    // Edge case: N <= 0 or λ <= 0 → empty
    {
        auto orders = allowedGratingOrders(0.0, 600.0, 0.0);
        CHECK(orders.empty());

        auto orders2 = allowedGratingOrders(5000.0, 0.0, 0.0);
        CHECK(orders2.empty());
    }

    // d/λ beyond the supported range: no order list at all (the count would not fit an int)
    {
        CHECK(allowedGratingOrders(1e-6, 600.0, 0.0).empty());            // d/λ = 1.67e10, past INT_MAX
        CHECK(allowedGratingOrders(1e-320, 600.0, 0.0).empty());          // d = inf
        CHECK(allowedGratingOrders(5000.0, 1e-320, 0.0).empty());         // λ underflows to 0
        CHECK(allowedGratingOrders(std::numeric_limits<double>::infinity(), 600.0, 0.0).empty());        // N = inf: d = 0
        CHECK(allowedGratingOrders(std::numeric_limits<double>::quiet_NaN(), 600.0, 0.0).empty());
    }

    // the bound itself: d/λ = 1000 → 2001 orders (N = 20 lines/cm, λ = 500 nm), 999 → 1999, 1001 → refused
    {
        auto atBound = allowedGratingOrders(20.0, 500.0, 0.0);            // d = 500 µm, λ = 0.5 µm
        CHECK(atBound.size() == 2001 && atBound.front() == -1000 && atBound.back() == 1000);
        auto below = allowedGratingOrders(1e7 / (600.0 * 999.0), 600.0, 0.0);
        CHECK(below.size() == 1999 && below.front() == -999 && below.back() == 999);
        CHECK(allowedGratingOrders(1e7 / (600.0 * 1001.0), 600.0, 0.0).empty());
    }

    // ---- gratingIntensity: principal maxima at sin θ + sin θᵢ = mλ/d ----
    // At θ = 0, θᵢ = 0: φ = 0 → denominator = 0 → return 1 (principal maximum)
    {
        double I = gratingIntensity(0.0, 5000.0, 600.0, 20);
        CHECK(near(I, 1.0, 1e-6));
    }

    // At a null: N*φ/2 = kπ but φ/2 ≠ kπ → I = 0
    // For simplicity, check that intensity is bounded [0, 1]
    {
        double I = gratingIntensity(10.0, 5000.0, 600.0, 20);
        CHECK(I >= 0.0 && I <= 1.0);
    }

    // Oblique incidence: one principal maximum per allowed order, at sin θ = mλ/d − sin θᵢ
    {
        bool everyOrderIsAPeak = true;
        for (int m = -1; m <= 5; ++m) {
            const double theta = std::asin(m * 600.0 / 2000.0 - 0.5) * 180.0 / kPi;
            everyOrderIsAPeak = everyOrderIsAPeak && near(gratingIntensity(theta, 5000.0, 600.0, 20, 30.0), 1.0, 1e-6);
        }
        CHECK(everyOrderIsAPeak);
        // halfway between the zero order (−30°) and the +1 order (−11.54°) the pattern is far from a maximum
        const double mid = 0.5 * (std::asin(-0.5) + std::asin(0.3 - 0.5)) * 180.0 / kPi;
        CHECK(gratingIntensity(mid, 5000.0, 600.0, 20, 30.0) < 0.5);
        // at normal incidence the same order sits at asin(mλ/d): θ₊₁ = 17.4576°
        CHECK(near(gratingIntensity(17.45760313, 5000.0, 600.0, 20, 0.0), 1.0, 1e-6));
    }

    // Edge case: d = 0 (N infinite) → division by zero in d = 0.01/N
    // The function doesn't guard this explicitly but linesPerCm <= 0 check is in the page, not here
    // gratingIntensity itself would compute d = 0.01/0 = inf → sin terms → 0/0 → returns 1
    // This is an edge case we document but don't change the physics
}

// ============================================================================
// 6. Michelson Interferometer
// ============================================================================
static void testMichelson() {
    std::cout << "--- Michelson Interferometer ---\n";

    // ---- Fringe counting: N = 2Δx/λ ----
    // Δx = 0.75µm, λ = 632.8nm → ΔOPD = 2 * 1.0 * 0.75µm = 1.5µm = 1500nm
    // N = 1500 / 632.8 = 2.3704... fringes
    {
        MichelsonInput in;
        in.lambdaNm = 632.8;
        in.displacementUm = 0.75;
        in.n = 1.0;
        in.visibility = 1.0;
        in.fringes = false;
        in.coherenceLengthUm = 0.0;

        ReportContext ctx{};
        auto mr = michelson(in, ctx);
        CHECK(mr.report.valid);

        // The fringe shift ΔN should be approximately 2.3704
        // Find it in the retained output or compute from the report
        std::cout << "  Michelson headline: " << mr.report.headline << "\n";
        // We can't easily extract ΔN from the report struct; instead check it ran without error
        CHECK(!mr.report.headline.empty());
    }

    // Zero displacement → zero fringes
    {
        MichelsonInput in;
        in.lambdaNm = 632.8;
        in.displacementUm = 0.0;
        in.n = 1.0;
        in.visibility = 1.0;
        in.fringes = false;
        in.coherenceLengthUm = 0.0;

        ReportContext ctx{};
        auto mr = michelson(in, ctx);
        CHECK(mr.report.valid);
    }

    // Edge case: λ <= 0 → paused (input error)
    {
        MichelsonInput in;
        in.lambdaNm = 0.0;
        in.displacementUm = 0.75;
        in.n = 1.0;
        in.visibility = 1.0;
        in.fringes = false;
        in.coherenceLengthUm = 0.0;

        ReportContext ctx{};
        auto mr = michelson(in, ctx);
        CHECK(!mr.report.valid);  // paused due to invalid λ
    }

    // Edge case: n < 1 → paused
    {
        MichelsonInput in;
        in.lambdaNm = 632.8;
        in.displacementUm = 0.75;
        in.n = 0.5;  // unphysical
        in.visibility = 1.0;
        in.fringes = false;
        in.coherenceLengthUm = 0.0;

        ReportContext ctx{};
        auto mr = michelson(in, ctx);
        CHECK(!mr.report.valid);  // paused due to invalid n
    }

    // Coherence length decay: V = V_base * exp(-|ΔOPD|/Lc)
    // With Lc = 0 (infinite coherence), V = V_base
    {
        MichelsonInput in;
        in.lambdaNm = 632.8;
        in.displacementUm = 0.75;
        in.n = 1.0;
        in.visibility = 0.8;
        in.fringes = false;
        in.coherenceLengthUm = 0.0;  // infinite

        ReportContext ctx{};
        auto mr = michelson(in, ctx);
        CHECK(mr.report.valid);
        // V should equal vBase when Lc = 0
    }

    // With finite Lc, V decays
    {
        MichelsonInput in;
        in.lambdaNm = 632.8;
        in.displacementUm = 0.75;
        in.n = 1.0;
        in.visibility = 1.0;
        in.fringes = false;
        in.coherenceLengthUm = 10.0;  // 10µm coherence length

        ReportContext ctx{};
        auto mr = michelson(in, ctx);
        CHECK(mr.report.valid);
        // V_eff < 1 when Lc is finite and ΔOPD > 0
    }

    // ---- Fringes tab: spacing = λ/(2n) ----
    // λ = 632.8nm, n = 1.0 → spacing = 316.4nm per fringe
    {
        MichelsonInput in;
        in.lambdaNm = 632.8;
        in.displacementUm = 0.0;
        in.n = 1.0;
        in.visibility = 1.0;
        in.fringes = true;  // second tab: fringe spacing view
        in.coherenceLengthUm = 0.0;

        ReportContext ctx{};
        auto mr = michelson(in, ctx);
        CHECK(mr.report.valid);
    }
}

// ============================================================================
// 8. Model-layer validation: non-finite inputs and out-of-domain arguments
// ============================================================================
static void testModelLayerValidation() {
    std::cout << "--- Model-layer validation ---\n";
    const double nan = std::numeric_limits<double>::quiet_NaN();
    const double inf = std::numeric_limits<double>::infinity();

    // ---- PhysicsCalculator: NaN and ±inf never pass a `<= 0` test, so they are rejected explicitly ----
    {
        for (double bad : {nan, inf, -inf}) {
            CHECK(!refraction(bad, 1.5, 30.0).valid);
            CHECK(!refraction(1.0, bad, 30.0).valid);
            CHECK(!refraction(1.0, 1.5, bad).valid);
            CHECK(!fresnelReflectance(bad, 1.5, 30.0).tir && std::isnan(fresnelReflectance(bad, 1.5, 30.0).R));
            CHECK(!criticalAngleDeg(bad, 1.0).has_value());
            CHECK(!criticalAngleDeg(1.5, bad).has_value());
            CHECK(!refractiveIndex(bad, 1.0).has_value());
            CHECK(!prism(bad, 1.0, 60.0, 45.0).valid);
            CHECK(!prism(1.5, bad, 60.0, 45.0).valid);
            CHECK(!prism(1.5, 1.0, bad, 45.0).valid);
            CHECK(!prism(1.5, 1.0, 60.0, bad).valid);
            CHECK(!minimumDeviationDeg(bad, 1.0, 60.0).has_value());
            CHECK(!minimumDeviationIncidenceDeg(1.5, 1.0, bad).has_value());
            CHECK(!indexFromMinimumDeviation(bad, 60.0).has_value());
            CHECK(!indexFromMinimumDeviation(37.0, bad).has_value());
            CHECK(std::isnan(cauchyIndex(1.5, 0.004, bad)));
            CHECK(std::isnan(cauchyIndex(bad, 0.004, 589.3)));
            CHECK(!imageFormation(bad, 10.0).valid);
            CHECK(!imageFormation(30.0, bad).valid);
            CHECK(std::isnan(fringeSpacing(bad, 1.5, 0.25e-3)));
            CHECK(std::isnan(fringePosition(2, 600e-9, bad, 0.25e-3)));
            CHECK(std::isnan(relativeIntensity(0.0, 600e-9, 1.5, bad)));
            CHECK(std::isnan(relativeIntensityUnequal(0.0, 600e-9, 1.5, 0.25e-3, bad)));
        }
        // valid inputs are untouched
        CHECK(refraction(1.0, 1.5, 30.0).valid && near(refraction(1.0, 1.5, 30.0).refractedDeg, 19.4712, 1e-4));
        CHECK(near(fresnelReflectance(1.0, 1.5, 30.0).R, 0.04154, 1e-4));      // (Rs + Rp)/2 at 30°
        CHECK(near(*indexFromMinimumDeviation(37.1808, 60.0), 1.5, 1e-4));
        CHECK(near(cauchyIndex(1.4879057, 0.0042, 589.3), 1.5, 1e-5));
        CHECK(imageFormation(30.0, 10.0).valid && near(imageFormation(30.0, 10.0).imageDistance, 15.0));
        CHECK(near(fringeSpacing(600e-9, 1.5, 0.25e-3), 0.0036, 1e-9));
    }

    // ---- indexFromMinimumDeviation: a prism needs 0° < A < 180°, and the index must be positive ----
    {
        CHECK(!indexFromMinimumDeviation(37.0, 0.0).has_value());        // sin(A/2) = 0: division by zero
        CHECK(!indexFromMinimumDeviation(37.0, -60.0).has_value());
        CHECK(!indexFromMinimumDeviation(37.0, 180.0).has_value());     // parallel faces
        CHECK(!indexFromMinimumDeviation(37.0, 200.0).has_value());
        CHECK(!indexFromMinimumDeviation(320.0, 60.0).has_value());     // sin((A + δ)/2) < 0
        CHECK(!indexFromMinimumDeviation(-120.0, 60.0).has_value());    // sin((A + δ)/2) = 0
        CHECK(indexFromMinimumDeviation(0.0, 60.0).has_value());        // δmin = 0: grazing, n = 1
        CHECK(near(*indexFromMinimumDeviation(0.0, 60.0), 1.0, 1e-12));
    }

    // ---- cauchyIndex: B/λ² has a pole at λ = 0 ----
    {
        CHECK(std::isnan(cauchyIndex(1.5, 0.004, 0.0)));
        CHECK(std::isnan(cauchyIndex(1.5, 0.004, -589.3)));
        CHECK(std::isnan(ThickLens::cauchyIndex(1.5, 0.004, 0.0)));
        CHECK(std::isnan(ThickLens::cauchyIndex(1.5, 0.004, nan)));
        CHECK(near(ThickLens::cauchyIndex(1.5, 0.004, 589.3), cauchyIndex(1.5, 0.004, 589.3), 1e-12));
    }

    // ---- ThickLens::analyse: every parameter must be finite ----
    {
        ThickLensInput base;
        base.n = 1.5; base.nMedium = 1.0; base.r1 = 10.0; base.r2 = -10.0;
        base.thickness = 2.0; base.diameter = 5.0; base.objectDistance = 30.0;
        CHECK(ThickLens::analyse(base).valid);
        for (double bad : {nan, inf, -inf}) {
            ThickLensInput in = base; in.n = bad;          CHECK(!ThickLens::analyse(in).valid);
            in = base; in.nMedium = bad;                   CHECK(!ThickLens::analyse(in).valid);
            in = base; in.thickness = bad;                 CHECK(!ThickLens::analyse(in).valid);
            in = base; in.diameter = bad;                  CHECK(!ThickLens::analyse(in).valid);
            in = base; in.objectDistance = bad;            CHECK(!ThickLens::analyse(in).valid);
            in = base; in.r1 = bad;                        CHECK(!ThickLens::analyse(in).valid);
            in = base; in.r2 = bad;                        CHECK(!ThickLens::analyse(in).valid);
            CHECK(ThickLens::imageCurve(in).empty());
        }
        ThickLensInput in = base; in.n = nan;
        const auto r = ThickLens::analyse(in);
        CHECK(!r.valid && r.error == "Every lens parameter must be a finite number.");
        CHECK(ThickLens::thinLensImage(nan, 10.0) == 0.0 && ThickLens::thinLensImage(30.0, inf) == 0.0);
    }
}

// ============================================================================
// 8. The headline belongs to the core, not the page (proposal E)
// ============================================================================
//
// Every experiment has one line that is "the answer" — θ₂, δmin, ΔN, r_m — and it
// lives in Report::headline. The convention, written down here so a new page can
// find it: the core report function sets it; a page may relabel charts and canvases
// but must not decide what the answer is.
//
// A page that forgot to set it used to be invisible: the register still filled, the
// canvas still drew, and only the dashboard and the report came out blank. So this
// checks every experiment in both states — a known-good input, and a paused one.
//
// The complementary half — that no compute() override in src/ui/ assigns headline —
// is checked by the layering guard, which is the only test that looks at the UI.
static void testEveryExperimentHasAHeadline() {
    std::cout << "--- headline owned by the core (all 12 experiment-page modes) ---\n";

    auto valid = [](const char* name, const Report& r) {
        if (r.headline.empty()) {
            ++g_failures;
            std::cerr << "FAIL: " << name << " produced no headline for a valid input\n";
        }
    };
    // A paused report falls back to the previous valid one (ReportSupport.cpp), so a paused
    // run after a good one must still carry a headline. An empty one here means the page
    // would show a blank answer the moment a student mistyped a value.
    auto paused = [](const Report& good) {
        ReportContext ctx;
        ctx.lastValid = &good;
        return ctx;
    };

    // ---- ExperimentReports entries -------------------------------------------------
    const RefractionInput refr;
    const Report refrGood = ExperimentReports::refraction(refr);
    valid("refraction", refrGood);
    {
        RefractionInput bad = refr; bad.n1 = kNaN;
        valid("refraction (paused)", ExperimentReports::refraction(bad, paused(refrGood)));
    }

    const ImagingInput img;
    const Report imgGood = ExperimentReports::imaging(img);
    valid("imaging", imgGood);
    {
        ImagingInput bad = img; bad.f = kNaN;
        valid("imaging (paused)", ExperimentReports::imaging(bad, paused(imgGood)));
    }

    const PrismInput prism;
    const Report prismGood = ExperimentReports::prism(prism);
    valid("prism", prismGood);
    {
        PrismInput bad = prism; bad.apex = kNaN;
        valid("prism (paused)", ExperimentReports::prism(bad, paused(prismGood)));
    }

    const SlitInput slit;
    const Report slitGood = ExperimentReports::doubleSlit(slit);
    valid("doubleSlit", slitGood);
    {
        SlitInput bad = slit; bad.wavelengthNm = -1.0;
        valid("doubleSlit (paused)", ExperimentReports::doubleSlit(bad, paused(slitGood)));
    }

    const ThickLensInput thick;
    const Report thickGood = ExperimentReports::thickLens(thick);
    valid("thickLens", thickGood);
    {
        ThickLensInput bad = thick; bad.n = kNaN;
        valid("thickLens (paused)", ExperimentReports::thickLens(bad, paused(thickGood)));
    }

    // ---- WaveExperiments entries ---------------------------------------------------
    // Each returns a ModelReport; the headline is on the inner Report.
    const NewtonInput newton;
    const ModelReport newtonGood = WaveExperiments::newtonRings(newton);
    valid("newtonRings", newtonGood.report);
    {
        NewtonInput bad = newton; bad.lambdaNm = kNaN;
        valid("newtonRings (paused)",
              WaveExperiments::newtonRings(bad, paused(newtonGood.report)).report);
    }

    const MichelsonInput michelson;
    const ModelReport michelsonGood = WaveExperiments::michelson(michelson);
    valid("michelson", michelsonGood.report);
    {
        MichelsonInput bad = michelson; bad.lambdaNm = kNaN;
        valid("michelson (paused)",
              WaveExperiments::michelson(bad, paused(michelsonGood.report)).report);
    }

    const ThinFilmInput film;
    const ModelReport filmGood = WaveExperiments::thinFilm(film);
    valid("thinFilm", filmGood.report);
    {
        ThinFilmInput bad = film; bad.thicknessNm = -5.0;
        valid("thinFilm (paused)",
              WaveExperiments::thinFilm(bad, paused(filmGood.report)).report);
    }

    const GratingInput grating;
    const ModelReport gratingGood = WaveExperiments::grating(grating);
    valid("grating", gratingGood.report);
    {
        GratingInput bad = grating; bad.linesPerCm = 0.0;
        valid("grating (paused)",
              WaveExperiments::grating(bad, paused(gratingGood.report)).report);
    }

    const SingleSlitInput singleSlit;
    const ModelReport singleSlitGood = WaveExperiments::singleSlit(singleSlit);
    valid("singleSlit", singleSlitGood.report);
    {
        SingleSlitInput bad = singleSlit; bad.widthMm = 0.0;
        valid("singleSlit (paused)",
              WaveExperiments::singleSlit(bad, paused(singleSlitGood.report)).report);
    }
    {
        // θ₁ = asin(λ/a) with the uncertainties a student actually quotes. Checked against the analytic
        // partials - ∂θ₁/∂a = −(λ/a²)/√(1−(λ/a)²), ∂θ₁/∂λ = (1/a)/√(1−(λ/a)²) - rather than against
        // the finite-difference code's own output, so this catches a wrong model as well as a wrong σ.
        SingleSlitInput measured = singleSlit;
        measured.widthMm = 0.1; measured.lambdaNm = 500.0;
        measured.sigmaWidthMm = 0.001; measured.sigmaLambdaNm = 2.0;
        const ModelReport rep = WaveExperiments::singleSlit(measured);
        const auto& angle = rep.report.registers.front();
        CHECK(near(angle.resultValue.find(" ± ") != std::string::npos ? 1.0 : 0.0, 1.0));
        bool found = false;
        for (const auto& line : angle.extraLines)
            if (line.rfind("σ(θ₁) = ", 0) == 0) found = true;
        CHECK(found);
        // The σ itself: 0.0030855107° from the analytic expression above.
        CHECK(angle.resultValue.find("0.0030855") != std::string::npos);

        // A σ(a) whose range pushes λ/a past 1 must be refused, not reported: asin has no real value
        // there and the model says nothing about that region. The report then carries no ± line at all.
        SingleSlitInput absurd = measured;
        absurd.sigmaWidthMm = 0.0996;                 // a − σ = 0.0004 mm, where λ/a = 1.25
        const ModelReport refused = WaveExperiments::singleSlit(absurd);
        CHECK(refused.report.registers.front().resultValue.find(" ± ") == std::string::npos);
        CHECK(refused.report.registers.front().extraLines.empty());
    }

    const PolarizationInput pol;
    const ModelReport polGood = WaveExperiments::polarization(pol);
    valid("Malus' law", polGood.report);
    {
        PolarizationInput bad = pol; bad.incidentIntensity = kNaN;
        valid("Malus' law (paused)",
              WaveExperiments::polarization(bad, paused(polGood.report)).report);
    }

    PolarizationInput brewsterPage;
    brewsterPage.brewster = true;
    const ModelReport brewsterPageGood = WaveExperiments::polarization(brewsterPage);
    valid("Brewster angle", brewsterPageGood.report);
    {
        PolarizationInput bad = brewsterPage; bad.n1 = kNaN;
        valid("Brewster angle (paused)",
              WaveExperiments::polarization(bad, paused(brewsterPageGood.report)).report);
    }
    {
        // Malus: I = I₀ cos²θ, so σ(I) = I₀|sin 2θ|σθ(rad). Checked against that closed form rather
        // than the finite-difference output, so a wrong model fails as well as a wrong σ.
        // I₀ = 100/2 = 50 W/m² at θ = 30°, σθ = 1° gives 50 · sin60° · π/180 = 0.75574974 W/m².
        PolarizationInput malus;
        malus.incidentIntensity = 100.0; malus.angleDeg = 30.0; malus.sigmaAngleDeg = 1.0;
        const ModelReport rep = WaveExperiments::polarization(malus);
        CHECK(rep.report.registers.front().resultValue.find("0.75575") != std::string::npos);
        bool malusLine = false;
        for (const auto& line : rep.report.registers.front().extraLines)
            if (line.rfind("σ(I) = ", 0) == 0) malusLine = true;
        CHECK(malusLine);
        // θ is only meaningful on [0°, 90°]; a σ that reaches outside that window is refused rather
        // than clamped to an endpoint whose derivative happens to be zero.
        PolarizationInput outside = malus; outside.angleDeg = 1.0; outside.sigmaAngleDeg = 2.0;
        CHECK(WaveExperiments::polarization(outside).report.registers.front().resultValue.find(" ± ") == std::string::npos);

        // Brewster: θB = atan(n₂/n₁). ∂θB/∂n₁ = −(n₂/n₁²)/(1+(n₂/n₁)²), ∂θB/∂n₂ = (1/n₁)/(1+(n₂/n₁)²),
        // both in radians. n₁ = 1.0, n₂ = 1.5, σ(n₁) = 0.02, σ(n₂) = 0.01 → 0.55749281°.
        PolarizationInput brewster;
        brewster.brewster = true; brewster.n1 = 1.0; brewster.n2 = 1.5;
        brewster.sigmaN1 = 0.02; brewster.sigmaN2 = 0.01;
        const ModelReport brew = WaveExperiments::polarization(brewster);
        CHECK(brew.report.registers.front().resultValue.find("0.557493") != std::string::npos);
        bool brewsterLine = false;
        for (const auto& line : brew.report.registers.front().extraLines)
            if (line.rfind("σ(θB) = ", 0) == 0) brewsterLine = true;
        CHECK(brewsterLine);
        // A σ(n₂) that reaches zero takes atan through its singularity: refused, not reported.
        PolarizationInput singular = brewster; singular.sigmaN2 = 1.5;
        CHECK(WaveExperiments::polarization(singular).report.registers.front().resultValue.find(" ± ") == std::string::npos);
    }

    {
        // Thick lens: f = 1/P with P = P₁ + P₂ − tP₁P₂/n (P₁ = (n/n₀−1)/R₁, P₂ = (1−n/n₀)/R₂).
        // The σ is pinned against partials taken from that closed form rather than from the code:
        // at n = 1.5, n₀ = 1, R₁ = +10, R₂ = −10, t = 2 cm the partials are
        // ∂f/∂n = −20.214030914 °/unit (through n/n₀), ∂f/∂R₁ = +0.4994054699,
        // ∂f/∂R₂ = −0.4994054699, ∂f/∂t = +0.1783590973, all in cm.
        // With σ(n) = 0.01, σ(n₀) = 0.005, σ(R₁) = σ(R₂) = 0.05, σ(t) = 0.02 that gives
        // σ(f) = 0.255156 cm, and f = 10.344828 cm.
        ThickLensInput thickSigma;
        thickSigma.sigmaN = 0.01; thickSigma.sigmaNMedium = 0.005;
        thickSigma.sigmaR1 = 0.05; thickSigma.sigmaR2 = 0.05; thickSigma.sigmaThickness = 0.02;
        const Report thickReport = ExperimentReports::thickLens(thickSigma);
        CHECK(thickReport.registers.front().resultValue.find("0.255156") != std::string::npos);
        bool thickLine = false;
        for (const auto& line : thickReport.registers.front().extraLines)
            if (line.rfind("σ(f) = ", 0) == 0) thickLine = true;
        CHECK(thickLine);
        // An exact element reports no ± at all.
        ThickLensInput exactElement;
        CHECK(ExperimentReports::thickLens(exactElement).registers.front().resultValue.find(" ± ") == std::string::npos);
        CHECK(ExperimentReports::thickLens(exactElement).registers.front().extraLines.empty());
        // σ(R₁) as wide as R₁ itself takes the radius through zero, where P → ∞: refused.
        ThickLensInput singular = thickSigma; singular.sigmaR1 = 10.0;
        CHECK(ExperimentReports::thickLens(singular).registers.front().resultValue.find(" ± ") == std::string::npos);
        // A negative σ is an input error, not an uncertainty: the run pauses and says which field.
        ThickLensInput negative = thickSigma; negative.sigmaR2 = -0.1;
        const Report pausedBySigma = ExperimentReports::thickLens(negative, paused(thickReport));
        valid("thickLens (paused by σ)", pausedBySigma);
        bool namesField = false;
        for (const auto& issue : pausedBySigma.issues)
            if (issue.field == FieldIds::sigmaThickLensR2) namesField = true;
        CHECK(namesField);
    }

    {
        // Michelson. Each reported number is a closed form in the measured inputs, and the σ is pinned
        // against the partials of that form (written out here) rather than against the code's output.
        // ΔN = 2000·n·Δx/λ, so ∂ΔN/∂λ = −2000nΔx/λ², ∂ΔN/∂Δx = 2000n/λ, ∂ΔN/∂n = 2000Δx/λ fringes.
        MichelsonInput mic;
        mic.sigmaLambdaNm = 0.5; mic.sigmaDisplacementUm = 0.01; mic.sigmaIndex = 0.002;
        // At λ = 632.8 nm, Δx = 0.75 µm, n = 1: the partials are −0.003745918447, 3.160556258 and
        // 2.370417193 fringes per unit, giving σ(ΔN) = 0.03201398246 fringes.
        const ModelReport micRep = WaveExperiments::michelson(mic);
        CHECK(micRep.report.registers.front().resultValue.find("0.032014") != std::string::npos);
        bool shiftLine = false;
        for (const auto& line : micRep.report.registers.front().extraLines)
            if (line.rfind("σ(ΔN) = ", 0) == 0) shiftLine = true;
        CHECK(shiftLine);

        // Fringe tab: spacing λ/(2n) gets σ = 0.6803938859 nm and the ±5 µm count
        // 2n·10,000/λ gets σ = 0.06796533356 fringes from the wavelength and index inputs.
        MichelsonInput fringeTab = mic; fringeTab.fringes = true;
        const ModelReport fringeRep = WaveExperiments::michelson(fringeTab);
        // Pin both value and σ: 316.4000 nm per fringe and 31.6056 fringes across ±5 µm.
        CHECK(fringeRep.report.registers[0].resultValue == "316.4000 nm ± 0.6804 nm");
        CHECK(fringeRep.report.registers[1].resultValue == "31.6056 fringes ± 0.0680 fringes");

        // An exact instrument shows no ± anywhere.
        MichelsonInput exactInstrument;
        const ModelReport exactRep = WaveExperiments::michelson(exactInstrument);
        CHECK(exactRep.report.registers.front().resultValue.find(" ± ") == std::string::npos);
        CHECK(exactRep.report.registers.front().extraLines.empty());

        // Wavelength mode solves λ = 2000d/N, a different function; a σ that reaches λ = 0 is refused.
        MichelsonInput solved = mic;
        solved.wavelengthMode = true; solved.solveFor = 0;
        solved.sigmaLambdaNm = 0.0; solved.sigmaFringeCount = 0.001;
        // ∂λ/∂d = 2000/N, ∂λ/∂N = −2000d/N²; d = 0.75 µm, N = 2.3704 → λ = 632.8046 nm, σ = 8.441617 nm.
        const ModelReport solvedRep = WaveExperiments::michelson(solved);
        CHECK(solvedRep.report.registers.front().resultValue == "632.8046 nm ± 8.4416 nm");
        MichelsonInput singular = mic; singular.sigmaLambdaNm = 632.8;    // λ − σ reaches zero
        CHECK(WaveExperiments::michelson(singular).report.registers.front().resultValue.find(" ± ") == std::string::npos);
        // A negative σ is an input error: the run pauses and names the field.
        MichelsonInput negative = mic; negative.sigmaIndex = -0.1;
        const ModelReport pausedBySigma = WaveExperiments::michelson(negative, paused(micRep.report));
        valid("michelson (paused by σ)", pausedBySigma.report);
        bool namesField = false;
        for (const auto& issue : pausedBySigma.report.issues)
            if (issue.field == FieldIds::sigmaMichelsonIndex) namesField = true;
        CHECK(namesField);
    }

    {
        // Grating resolving power. δλ = λ/(mM) and FSR = λ/m are linear in λ, so the 1σ is the closed
        // form rather than a finite difference: ∂δλ/∂λ = 1/(mM) and ∂FSR/∂λ = 1/m, and neither depends
        // on the line density N at all. At the defaults (N = 5000 lines/cm, λ = 600 nm, m = 1, M = 120)
        // δλ = 5 nm and FSR = 600 nm; with σ(λ) = 1 nm that gives σ(δλ) = 1/120 = 0.008333 nm and
        // σ(FSR) = 1 nm exactly.
        GratingResolutionInput res;
        res.sigmaLambdaNm = 1.0;
        const ModelReport resRep = WaveExperiments::gratingResolution(res);
        // The whole value-and-σ string, so a wrong centre value fails as well as a wrong σ.
        CHECK(resRep.report.registers[0].resultValue == "5 nm ± 0.00833 nm");
        CHECK(resRep.report.registers[1].resultValue == "600 nm ± 1 nm");
        bool gapLine = false, fsrLine = false;
        for (const auto& line : resRep.report.registers[0].extraLines)
            if (line.rfind("σ(δλ) = ", 0) == 0) gapLine = true;
        for (const auto& line : resRep.report.registers[1].extraLines)
            if (line.rfind("σ(FSR) = ", 0) == 0) fsrLine = true;
        CHECK(gapLine);
        CHECK(fsrLine);

        // A σ on the line density alone leaves both numbers untouched - δλ and FSR do not depend on N -
        // so the report must show no ± rather than "± 0", which would claim a precision it never had.
        GratingResolutionInput densityOnly;
        densityOnly.sigmaLinesPerCm = 50.0;
        const ModelReport bareRep = WaveExperiments::gratingResolution(densityOnly);
        CHECK(bareRep.report.registers[0].resultValue.find(" ± ") == std::string::npos);
        CHECK(bareRep.report.registers[1].resultValue.find(" ± ") == std::string::npos);
        CHECK(bareRep.report.registers[0].extraLines.empty());
        CHECK(bareRep.report.registers[1].extraLines.empty());

        // A σ(λ) as wide as λ itself reaches zero, where both closed forms are undefined: refused,
        // not reported.
        GratingResolutionInput singular;
        singular.sigmaLambdaNm = 600.0;
        CHECK(WaveExperiments::gratingResolution(singular).report.registers[0].resultValue.find(" ± ") == std::string::npos);
        // A negative σ is an input error, not an uncertainty: the run pauses and names the field.
        GratingResolutionInput negative;
        negative.sigmaLambdaNm = -1.0;
        const ModelReport pausedBySigma = WaveExperiments::gratingResolution(negative, paused(resRep.report));
        valid("grating resolution (paused by σ)", pausedBySigma.report);
        bool namesField = false;
        for (const auto& issue : pausedBySigma.report.issues)
            if (issue.field == FieldIds::sigmaGratingResolutionLambda) namesField = true;
        CHECK(namesField);
    }

    std::cout << "  every experiment-page mode reports a headline, valid and paused\n";
}


// ============================================================================
// Limiting cases checked against independent derivations (closed forms and
// hand-solved geometry), for branches the sections above do not pin: the
// Brewster Fresnel limit, prism exit-face TIR, the focal-point image, exact
// finite-distance fringes, oblique-incidence grating orders, the Michelson
// wavelength-mode view angle, and the wave-plate Jones cases.
// ============================================================================
static void testLimitingCases() {
    std::cout << "--- limiting cases (independent derivations) ---\n";

    // Fresnel at Brewster: Rp vanishes and Rs = ((n2^2 - n1^2)/(n2^2 + n1^2))^2.
    {
        const double brewster = std::atan(1.5) * 180.0 / kPi;
        const auto f = fresnelReflectance(1.0, 1.5, brewster);
        CHECK(near(f.Rp, 0.0, 1e-12));
        const double rsExpected = std::pow((1.5 * 1.5 - 1.0) / (1.5 * 1.5 + 1.0), 2);
        CHECK(near(f.Rs, rsExpected, 1e-12));
        CHECK(near(f.R, rsExpected / 2, 1e-12));
    }

    // Prism: minimum deviation by the closed form, recovered by inversion, with
    // symmetric passage at the minimum; a grazing entry ray hits exit-face TIR.
    {
        const auto dmin = minimumDeviationDeg(1.5, 1.0, 60.0);
        CHECK(dmin.has_value());
        CHECK(near(*dmin, 2.0 * std::asin(0.75) * 180.0 / kPi - 60.0, 1e-10));
        const auto nBack = indexFromMinimumDeviation(*dmin, 60.0);
        CHECK(nBack.has_value() && near(*nBack, 1.5, 1e-12));
        const auto sym = prism(1.5, 1.0, 60.0, *minimumDeviationIncidenceDeg(1.5, 1.0, 60.0));
        CHECK(sym.valid && !sym.exitTir);
        CHECK(near(sym.r1, 30.0, 1e-10) && near(sym.r2, 30.0, 1e-10));
        CHECK(near(sym.deviation, *dmin, 1e-10));
        const auto tir = prism(1.5, 1.0, 60.0, 20.0);
        CHECK(tir.valid && tir.exitTir && !tir.entryTir);
    }

    // Imaging: the object at the focal point images at infinity; at 2f the image
    // is same-size and inverted at 2f.
    {
        const auto atFocus = imageFormation(10.0, 10.0);
        CHECK(atFocus.valid && atFocus.atInfinity);
        const auto twoF = imageFormation(20.0, 10.0);
        CHECK(near(twoF.imageDistance, 20.0, 1e-12));
        CHECK(near(twoF.magnification, -1.0, 1e-12));
    }

    // Exact fringes: the exact first-order position has path difference exactly
    // lambda (bright, I = 1) and lies beyond the small-angle approximation; the
    // half-path point is dark.
    {
        const double lambda = 532e-9, screen = 1.0, separation = 0.25e-3;
        const double y1 = fringePositionExact(1, lambda, screen, separation);
        CHECK(near(doubleSlitPathDifference(y1, screen, separation), lambda, 1e-15));
        CHECK(near(relativeIntensity(y1, lambda, screen, separation), 1.0, 1e-12));
        CHECK(y1 > fringePosition(1, lambda, screen, separation));
        const double yHalf = screenPositionForPathDifference(0.5 * lambda, screen, separation);
        CHECK(near(relativeIntensity(yHalf, lambda, screen, separation), 0.0, 1e-12));
    }

    // Grating orders: lambda/d = 0.3 at normal incidence gives -3..3; at 30 deg
    // incidence (d(sin tm + sin ti) = m lambda) the propagating set is -1..5.
    {
        const auto normal = allowedGratingOrders(5000.0, 600.0, 0.0);
        CHECK((normal == std::vector<int>{-3, -2, -1, 0, 1, 2, 3}));
        const auto oblique = allowedGratingOrders(5000.0, 600.0, 30.0);
        CHECK((oblique == std::vector<int>{-1, 0, 1, 2, 3, 4, 5}));
    }

    // Michelson wavelength mode: N = 2s cos(theta)/lambda, lambda = 2s cos(theta)/N
    // and s = N lambda/(2 cos(theta)) all carry the view-angle factor.
    {
        MichelsonInput in;
        in.wavelengthMode = true;
        in.lambdaNm = 632.8;
        in.accumulatedTravelUm = 0.6328;
        in.solveFor = 1;
        in.viewAngleDeg = 0.0;
        CHECK(near(michelsonDisplayData(in).fringeCount, 2.0, 1e-12));
        in.viewAngleDeg = 60.0;
        CHECK(near(michelsonDisplayData(in).fringeCount, 1.0, 1e-12));
        in.solveFor = 0;
        in.fringeCount = 1.0;
        CHECK(near(michelsonDisplayData(in).wavelengthNm, 632.8, 1e-9));
        in.solveFor = 2;
        CHECK(near(michelsonDisplayData(in).solvedTravelUm, 0.6328, 1e-12));
    }

    // Polarization: crossed polarizers with a 45 deg middle polarizer pass 12.5%
    // of a 100 unit unpolarized beam; a quarter-wave plate at 45 deg makes the
    // P1 output circular (25 units through the aligned middle polarizer); a
    // half-wave plate at 45 deg rotates it onto the blocked axis (exact null,
    // snapped from the Jones residual rather than printed as ~1e-30).
    {
        PolarizationInput in;
        in.incidentIntensity = 100.0;
        in.angleDeg = 90.0;
        in.middleAngleDeg = 45.0;
        CHECK(polarization(in).report.headline == "I = 12.5000 W/m²");
        in.angleDeg = 0.0;
        in.middleAngleDeg = 0.0;
        in.wavePlate = 1;
        in.plateAxisDeg = 45.0;
        CHECK(polarization(in).report.headline == "I = 25.0000 W/m²");
        in.wavePlate = 2;
        const auto half = polarization(in);
        CHECK(half.report.headline == "I = 0.0000 W/m²");
        bool snappedZero = false;
        for (const auto& reg : half.report.registers)
            for (const auto& line : reg.lines)
                if (line.find("I₁ = |E·â₂|² = 0 W/m²") != std::string::npos) snappedZero = true;
        CHECK(snappedZero);
    }
}


// ============================================================================
// Experiment-specific follow-ups from the screenshot reviews: thick-lens
// shapes against the ABCD system-matrix derivation (power, focal length,
// principal planes, back focal length, and principal-plane imaging staying
// synchronized with f), Newton's-rings register/chart radii and the
// central-gap boundary, grating lambda2-absent behaviour, and wave-plate
// orientations from Jones calculus.
// ============================================================================
static void testExperimentFollowUps() {
    std::cout << "--- experiment follow-ups (thick lens / newton / grating / plates) ---\n";

    // Expected values derived independently from the ABCD matrices
    // (refraction [[1,0],[-phi,1]] with phi = (n'-n)/R, transfer [[1,t/n],[0,1]]),
    // not from the closed-form lensmaker expressions the code evaluates.
    {
        struct Case { double n0, n, r1, r2, t, power, f, h1, h2, bfl; };
        const Case cases[] = {
            {1.00, 1.5,  10, -10, 2,  0.0966666667, 10.3448275862,  0.6896551724, -0.6896551724,   9.6551724138},
            {1.00, 1.5,  10,   1e9, 2, 0.0500000000, 20.0000000000,  0.0,          -1.3333333333, 18.6666666667},
            {1.00, 1.5,  10,  20,   2, 0.0266666667, 37.5000000000, -1.2500000000, -2.5000000000, 35.0000000000},
            {1.00, 1.5, -10,  10,   2, -0.1033333333, -9.6774193548, 0.6451612903, -0.6451612903, -10.3225806452},
            {1.33, 1.5,  10, -10,   2, 0.0252741855, 39.5660624331,  0.8968307485, -0.8968307485, 38.6692316846},
        };
        for (const auto& c : cases) {
            ThickLensInput in;
            in.n = c.n; in.nMedium = c.n0; in.r1 = c.r1; in.r2 = c.r2;
            in.thickness = c.t; in.diameter = 5.0; in.objectDistance = 30.0;
            const auto r = ThickLens::analyse(in);
            CHECK(r.valid);
            CHECK(near(r.power, c.power, 1e-9));
            CHECK(near(r.focalLength, c.f, 1e-6));
            CHECK(near(r.h1, c.h1, 1e-6));
            CHECK(near(r.h2, c.h2, 1e-6));
            CHECK(near(r.backFocal, c.bfl, 1e-6));
            // Synchronization: imaging measured from the principal planes obeys
            // the Gaussian relation with the same f, and m = -di/do.
            if (!r.atInfinity) {
                CHECK(near(1.0 / r.objectFromH1 + 1.0 / r.imageFromH2, 1.0 / r.focalLength, 1e-9));
                CHECK(near(r.magnification, -r.imageFromH2 / r.objectFromH1, 1e-9));
            }
        }
        // Object at the front focal point of the symmetric biconvex (the BFL
        // distance to the left of V1) images at infinity.
        ThickLensInput in;
        in.n = 1.5; in.nMedium = 1.0; in.r1 = 10.0; in.r2 = -10.0;
        in.thickness = 2.0; in.diameter = 5.0; in.objectDistance = 9.6551724138;
        const auto atFocus = ThickLens::analyse(in);
        CHECK(atFocus.valid && atFocus.atInfinity);
    }

    // Newton's rings: register radius, diameter register and the r^2-vs-order
    // chart share one radii family. Reflected dark rings at t0 = 0:
    // r_m^2 = R*m*lambda/n; transmitted dark rings at half orders, so the
    // chart intercept is lambda*R/(2n) with the same slope.
    {
        NewtonInput in;
        in.lambdaNm = 600.0; in.radiusM = 1.0; in.order = 4.0; in.n = 1.0;
        const auto reflectedSamples = newtonRingPattern(in, 0, 13);
        CHECK(reflectedSamples.size() == 13);
        CHECK(reflectedSamples.front().order == 0 && reflectedSamples.front().phaseOrder == 0.0);
        const auto selectedOrderSamples = newtonRingPattern(in);
        CHECK(selectedOrderSamples.size() == 13);
        CHECK(selectedOrderSamples[4].order == 4); // Clamp the 13-sample window at order zero.
        in.order = 10.0;
        const auto centeredOrderSamples = newtonRingPattern(in);
        CHECK(centeredOrderSamples.size() == 13);
        CHECK(centeredOrderSamples.front().order == 4 && centeredOrderSamples[6].order == 10);
        in.order = 1.0e9;
        const auto upperBoundSamples = newtonRingPattern(in);
        CHECK(upperBoundSamples.size() == 13);
        CHECK(upperBoundSamples.front().order == 999999988 && upperBoundSamples.back().order == 1000000000);
        in.order = 4.0;
        for (const NewtonRingSample& sample : reflectedSamples) {
            const double expectedRadiusMm = std::sqrt(in.radiusM *
                (sample.phaseOrder * in.lambdaNm * 1e-9 / in.n - in.centralGapNm * 1e-9)) * 1e3;
            CHECK(near(sample.radiusMm, expectedRadiusMm, 1e-12));
            CHECK(near(sample.diameterMm, 2.0 * sample.radiusMm, 1e-12));
        }
        double selectedRadiusMm = -1.0;
        CHECK(newtonRingRadiusMm(in, 4.0, selectedRadiusMm));
        CHECK(near(selectedRadiusMm, reflectedSamples[4].radiusMm, 1e-12));

        const auto refl = newtonRings(in);
        CHECK(refl.report.headline == "r₄ = 1.5492 mm");
        CHECK(refl.chart.curve.size() == 2);
        const double slope = (refl.chart.curve[1].second - refl.chart.curve[0].second)
                           / (refl.chart.curve[1].first - refl.chart.curve[0].first);
        CHECK(near(slope, 0.6, 1e-12));            // lambda*R/n = 0.6 mm^2 per order
        CHECK(near(refl.chart.curve[0].second, 0.0, 1e-12));
        in.transmitted = true;
        const auto transmittedSamples = newtonRingPattern(in, 0, 13);
        CHECK(transmittedSamples.size() == 13);
        CHECK(transmittedSamples.front().order == 0 && transmittedSamples.front().phaseOrder == 0.5);
        CHECK(near(transmittedSamples.front().radiusMm, std::sqrt(0.5 * 600e-9) * 1e3, 1e-12));
        const auto trans = newtonRings(in);
        CHECK(trans.report.headline == "r₄ = 1.6432 mm");
        CHECK(near(transmittedSamples[4].radiusMm, 1.6431676725, 1e-9));
        CHECK(near(trans.chart.curve[0].second, 0.3, 1e-12));
        // Central-gap boundary: at t0 = m*lambda/(2n) the selected ring closes
        // to the axis; beyond it the ring does not exist and the report pauses.
        in.transmitted = false;
        in.centralGapNm = 1200.0;
        const auto edge = newtonRings(in);
        CHECK(edge.report.valid && edge.report.headline == "r₄ = 0.0000 mm");
        const auto edgeSamples = newtonRingPattern(in, 0, 6);
        CHECK(!edgeSamples.empty() && edgeSamples.front().order == 4 && edgeSamples.front().radiusMm == 0.0);
        in.transmitted = true;
        in.centralGapNm = 600.0;
        const auto shiftedTransmission = newtonRingPattern(in, 0, 6);
        CHECK(!shiftedTransmission.empty() && shiftedTransmission.front().order == 2);
        CHECK(shiftedTransmission.front().phaseOrder == 2.5);
        CHECK(near(shiftedTransmission.front().radiusMm, std::sqrt(0.3) , 1e-12));
        in.transmitted = false;
        in.centralGapNm = 1300.0;
        const auto gone = newtonRings(in);
        CHECK(!gone.report.valid && gone.report.paused);
    }

    // Grating: a second wavelength with no propagating order at the selected
    // order leaves the lambda1 headline untouched and says so in the notices.
    {
        GratingInput in;
        in.linesPerCm = 5000.0; in.lambdaNm = 600.0; in.order = 3.0;
        const auto only = grating(in);
        in.lambda2Nm = 700.0;   // m = 3 at 700 nm needs sin(theta) = 1.05: absent
        const auto withSecond = grating(in);
        CHECK(withSecond.report.valid);
        CHECK(withSecond.report.headline == only.report.headline);
        bool saysAbsent = false;
        for (const auto& notice : withSecond.report.notices)
            if (notice.body.find("does not propagate for λ₂") != std::string::npos) saysAbsent = true;
        CHECK(saysAbsent);
        CHECK((allowedGratingOrders(5000.0, 5000.0, 0.0) == std::vector<int>{0}));  // only the undeviated zero order
    }

    // Wave plates at representative orientations: a quarter-wave plate with its
    // axis along or across P1's axis leaves the linear state unchanged; at
    // 30 deg it produces ellipticity tan(30 deg) at azimuth 30 deg and passes
    // 62.5% through an aligned middle polarizer; a half-wave plate rotates
    // linear polarization by twice its axis angle.
    {
        PolarizationInput in;
        in.incidentIntensity = 100.0;
        in.wavePlate = 1;
        in.middleAngleDeg = 0.0;
        in.angleDeg = 0.0;
        in.plateAxisDeg = 0.0;
        CHECK(polarization(in).report.headline == "I = 50.0000 W/m²");
        in.plateAxisDeg = 90.0;
        CHECK(polarization(in).report.headline == "I = 50.0000 W/m²");
        in.plateAxisDeg = 30.0;
        const auto qwp30 = polarization(in);
        CHECK(qwp30.report.headline == "I = 31.2500 W/m²");
        bool elliptical = false;
        for (const auto& notice : qwp30.report.notices)
            if (notice.body.find("elliptical polarization (axis ratio 0.5774, azimuth 30.0000°)") != std::string::npos)
                elliptical = true;
        CHECK(elliptical);
        in.wavePlate = 2;
        in.plateAxisDeg = 22.5;
        in.middleAngleDeg = 45.0;
        in.angleDeg = 90.0;
        CHECK(polarization(in).report.headline == "I = 25.0000 W/m²");
        // Circular after a 45 deg quarter-wave plate: middle and analyzer each pass 50%.
        in.wavePlate = 1;
        in.plateAxisDeg = 45.0;
        CHECK(polarization(in).report.headline == "I = 12.5000 W/m²");
    }
}

// ============================================================================
// main
// ============================================================================
int main() {
    testRefraction();
    testLens();
    testWaveInterference();
    testThinFilm();
    testGrating();
    testMichelson();
    testModelLayerValidation();
    testEveryExperimentHasAHeadline();
    testLimitingCases();
    testExperimentFollowUps();

    if (g_failures == 0) {
        std::cout << "\nAll physics tests PASSED.\n";
        return 0;
    } else {
        std::cerr << "\n" << g_failures << " test(s) FAILED.\n";
        return 1;
    }
}
