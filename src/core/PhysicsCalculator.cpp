#include "PhysicsCalculator.h"

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <limits>
#include <numbers>

namespace phy104::PhysicsCalculator {
namespace {
constexpr double kDegToRad = std::numbers::pi / 180.0;
constexpr double kRadToDeg = 180.0 / std::numbers::pi;
/// Tolerance for floating-point comparison at the critical-angle boundary (sin θ₂ ≈ 1).
constexpr double kTirEpsilon = 1e-9;

/// A plain-double result that is not defined (kNaN in ExperimentReports.h). Callers must not
/// print or plot it as a number.
double notDefined() { return std::numeric_limits<double>::quiet_NaN(); }

/// Every input must be a real number. NaN and ±inf are rejected before any comparison with a
/// bound, because `NaN <= 0` is false and would let them through into the calculation.
bool allFinite(std::initializer_list<double> values) {
    return std::all_of(values.begin(), values.end(), [](double v) { return std::isfinite(v); });
}
}

RefractionResult refraction(double n1, double n2, double theta1Deg) {
    RefractionResult r;
    r.reflectedDeg = theta1Deg;
    if (!allFinite({n1, n2, theta1Deg}) || n1 <= 0.0 || n2 <= 0.0) { r.valid = false; return r; }
    const double sinTheta2 = n1 * std::sin(theta1Deg * kDegToRad) / n2;   // Snell's law
    if (sinTheta2 > 1.0 + kTirEpsilon) {
        r.totalInternalReflection = true;
    } else {
        const double clamped = std::max(-1.0, std::min(1.0, sinTheta2));
        r.refractedDeg = std::asin(clamped) * kRadToDeg;    // θ₂ = 90° at the critical limit
    }
    return r;
}

FresnelResult fresnelReflectance(double n1, double n2, double theta1Deg) {
    FresnelResult fr;
    const auto ref = refraction(n1, n2, theta1Deg);
    fr.tir = ref.totalInternalReflection;
    if (!ref.valid) {                       // no interface (n <= 0) or a non-finite input
        fr.Rs = fr.Rp = fr.R = notDefined();
        return fr;
    }
    if (fr.tir) {
        fr.Rs = 1.0; fr.Rp = 1.0; fr.R = 1.0;
        return fr;
    }
    const double t1 = theta1Deg * kDegToRad;
    const double t2 = ref.refractedDeg * kDegToRad;
    const double sum = t1 + t2;
    const double diff = t1 - t2;
    // Normal incidence: tan(0)/tan(0) is 0/0, use the known closed form.
    if (std::fabs(theta1Deg) < 1e-9) {
        const double r0 = (n1 - n2) / (n1 + n2);
        fr.Rs = r0 * r0;
        fr.Rp = r0 * r0;
        fr.R = r0 * r0;
        return fr;
    }
    // Fresnel equations for dielectric interface (no absorption).
    double rs = 0.0, rp = 0.0;
    const double sinSum = std::sin(sum);
    if (std::fabs(sinSum) > 1e-12) {
        const double sinDiff = std::sin(diff);
        rs = (sinDiff / sinSum) * (sinDiff / sinSum);
    }
    const double cosSum = std::cos(sum);
    if (std::fabs(cosSum) > 1e-12) {
        const double tanDiff = std::tan(diff);
        const double tanSum = std::tan(sum);
        rp = (tanDiff / tanSum) * (tanDiff / tanSum);
    }
    // Clamp tiny negative values from roundoff.
    fr.Rs = std::max(0.0, std::min(1.0, rs));
    fr.Rp = std::max(0.0, std::min(1.0, rp));
    fr.R = 0.5 * (fr.Rs + fr.Rp);
    return fr;
}

std::optional<double> criticalAngleDeg(double n1, double n2) {
    if (!allFinite({n1, n2}) || n1 <= n2 || n1 <= 0.0 || n2 <= 0.0) return std::nullopt;   // TIR only for n1 > n2
    return std::asin(n2 / n1) * kRadToDeg;
}

std::optional<double> refractiveIndex(double c, double v) {
    if (!allFinite({c, v}) || v == 0.0) return std::nullopt;
    return c / v;
}

PrismResult prism(double np, double nm, double apexDeg, double i1Deg) {
    PrismResult r;
    r.i1 = i1Deg;
    if (!allFinite({np, nm, apexDeg, i1Deg}) || np <= 0.0 || nm <= 0.0 || apexDeg <= 0.0 || apexDeg >= 180.0) { r.valid = false; return r; }
    const double s1 = nm * std::sin(i1Deg * kDegToRad) / np;
    if (std::fabs(s1) > 1.0) { r.entryTir = true; return r; }
    r.r1 = std::asin(s1) * kRadToDeg;
    // The refracted ray must reach the second face: r1 < A. If r1 >= A the ray
    // strikes the base instead and never emerges from the exit face.
    if (r.r1 >= apexDeg - 1e-9) { r.exitTir = true; return r; }
    r.r2 = apexDeg - r.r1;
    const double s2 = np * std::sin(r.r2 * kDegToRad) / nm;
    if (std::fabs(s2) > 1.0) { r.exitTir = true; return r; }
    r.i2 = std::asin(s2) * kRadToDeg;
    r.deviation = r.i1 + r.i2 - apexDeg;
    return r;
}

std::optional<double> minimumDeviationDeg(double np, double nm, double apexDeg) {
    if (!allFinite({np, nm, apexDeg}) || np <= 0.0 || nm <= 0.0 || apexDeg <= 0.0 || apexDeg >= 180.0) return std::nullopt;
    const double s = (np / nm) * std::sin(apexDeg * kDegToRad / 2.0);
    if (s > 1.0) return std::nullopt;
    return 2.0 * std::asin(s) * kRadToDeg - apexDeg;
}

std::optional<double> minimumDeviationIncidenceDeg(double np, double nm, double apexDeg) {
    const auto d = minimumDeviationDeg(np, nm, apexDeg);
    if (!d) return std::nullopt;
    return (apexDeg + *d) / 2.0;
}

std::optional<double> indexFromMinimumDeviation(double deltaMinDeg, double apexDeg) {
    // A prism needs an apex angle inside (0°, 180°): at 0° the formula divides by sin(0) and at
    // 180° the two faces are parallel.
    if (!allFinite({deltaMinDeg, apexDeg}) || apexDeg <= 0.0 || apexDeg >= 180.0) return std::nullopt;
    const double n = std::sin((apexDeg + deltaMinDeg) * kDegToRad / 2.0) / std::sin(apexDeg * kDegToRad / 2.0);
    if (!std::isfinite(n) || n <= 0.0) return std::nullopt;     // sin((A + δ)/2) <= 0: no physical index
    return n;
}

double cauchyIndex(double a, double b, double wavelengthNm) {
    if (!allFinite({a, b, wavelengthNm}) || wavelengthNm <= 0.0) return notDefined();   // B/λ² has a pole at λ = 0
    const double um = wavelengthNm / 1000.0;
    return a + b / (um * um);
}

ImageResult imageFormation(double s, double f) {
    ImageResult r;
    if (!allFinite({s, f})) {
        r.valid = false;
        r.description = "Invalid object distance or focal length (not a finite number)";
        return r;
    }
    if (f == 0.0 || s == 0.0) {
        r.valid = false;
        r.description = f == 0.0 ? "Invalid focal length (f = 0)" : "Invalid object distance (s = 0)";
        return r;
    }
    if (std::fabs(s - f) < 1e-9) {                    // object at the focal point
        r.atInfinity = true;
        r.description = "Image at infinity (object at the focal point)";
        return r;
    }
    r.imageDistance = 1.0 / (1.0 / f - 1.0 / s);      // 1/s + 1/s' = 1/f
    r.magnification = -r.imageDistance / s;           // m = -s'/s
    r.real    = r.imageDistance > 0.0;
    r.upright = r.magnification > 0.0;

    const double absM = std::fabs(r.magnification);
    const char* size = absM > 1.0001 ? "enlarged" : (absM < 0.9999 ? "reduced" : "same size");
    r.description = std::string(r.real ? "Real" : "Virtual") + ", " +
                    (r.upright ? "upright" : "inverted") + std::string(", ") + size;
    return r;
}

double fringeSpacing(double lambda, double R, double d) {
    if (!allFinite({lambda, R, d})) return notDefined();
    if (d == 0.0) return 0.0;
    return lambda * R / d;
}

double fringePosition(int m, double lambda, double R, double d) {
    if (!allFinite({lambda, R, d})) return notDefined();
    if (d == 0.0) return 0.0;
    return m * lambda * R / d;
}

double doubleSlitPathDifference(double y, double R, double d) {
    if (!allFinite({y, R, d}) || R <= 0.0 || d < 0.0) return notDefined();
    const double halfSeparation = 0.5 * d;
    const double r1 = std::hypot(R, y - halfSeparation);
    const double r2 = std::hypot(R, y + halfSeparation);
    if (!std::isfinite(r1) || !std::isfinite(r2)) return notDefined();
    // Algebraically (r₂²-r₁²)/(r₁+r₂) = 2dy/(r₁+r₂). This equivalent form
    // avoids subtracting nearly equal path lengths near the central maximum.
    const double meanPath = 0.5 * r1 + 0.5 * r2;
    if (!(meanPath > 0.0) || !std::isfinite(meanPath)) return notDefined();
    const double difference = d * (y / meanPath);
    return std::isfinite(difference) ? difference : notDefined();
}

double screenPositionForPathDifference(double pathDifference, double R, double d) {
    if (!allFinite({pathDifference, R, d}) || R <= 0.0 || d <= 0.0) return notDefined();
    const double ratio = pathDifference / d;
    if (std::fabs(ratio) >= 1.0) return notDefined(); // |r₂-r₁| approaches d only at infinite screen height
    if (pathDifference == 0.0) return 0.0;

    // Invert Δr = r₂-r₁ for the finite screen plane. With h² = d²-Δr²,
    // y = Δr·hypot(L, h/2)/h. The factored form retains precision near grazing incidence.
    const double h = d * std::sqrt((1.0 - std::fabs(ratio)) * (1.0 + std::fabs(ratio)));
    if (!(h > 0.0) || !std::isfinite(h)) return notDefined();
    const double y = pathDifference * (std::hypot(R, 0.5 * h) / h);
    return std::isfinite(y) ? y : notDefined();
}

double relativeIntensity(double y, double lambda, double R, double d) {
    if (!allFinite({y, lambda, R, d})) return notDefined();
    if (lambda == 0.0 || R == 0.0) return 0.0;
    if (lambda < 0.0 || R < 0.0 || d < 0.0) return notDefined();
    const double deltaR = doubleSlitPathDifference(y, R, d);
    if (!std::isfinite(deltaR)) return notDefined();
    const double halfPhase = std::numbers::pi * deltaR / lambda;
    const double c = std::cos(halfPhase);
    return c * c;                                      // I/Imax = cos²(π(r₂-r₁)/λ)
}

double fringePositionExact(int m, double lambda, double R, double d) {
    if (!allFinite({lambda, R, d}) || lambda <= 0.0 || R <= 0.0 || d <= 0.0) return notDefined();
    const double targetPathDifference = static_cast<double>(m) * lambda;
    if (!std::isfinite(targetPathDifference)) return notDefined();
    return screenPositionForPathDifference(targetPathDifference, R, d);
}

double singleSlitEnvelope(double y, double lambda, double R, double slitWidth) {
    // A slit of zero or negative width, a zero wavelength or a screen at the slits leave the
    // envelope undefined; 1.0 would claim "fully bright" where there is no pattern at all.
    if (!allFinite({y, lambda, R, slitWidth}) || lambda <= 0.0 || R <= 0.0 || slitWidth <= 0.0)
        return notDefined();
    // Exact screen geometry: sin(theta) = y / sqrt(y² + R²). For R >> |y| this
    // reduces to the familiar Fraunhofer approximation sin(theta) ≈ y / R.
    const double sinTheta = y / std::hypot(y, R);
    const double beta = std::numbers::pi * slitWidth * sinTheta / lambda;
    if (std::fabs(beta) < 1e-12) return 1.0;
    const double s = std::sin(beta) / beta;
    return s * s;
}

double relativeIntensityUnequal(double y, double lambda, double R, double d, double ratio) {
    if (lambda == 0.0 || R == 0.0) return 0.0;
    if (!allFinite({y, lambda, R, d, ratio}) || lambda < 0.0 || R < 0.0 || d < 0.0 || ratio < 0.0)
        return notDefined();
    const double deltaR = doubleSlitPathDifference(y, R, d);
    if (!std::isfinite(deltaR)) return notDefined();
    const double phase = 2.0 * std::numbers::pi * deltaR / lambda;
    const double c = std::cos(phase);
    if (!std::isfinite(c)) return notDefined();
    const double amplitudeRatio = std::sqrt(ratio);
    // Normalize by the on-axis constructive maximum (√I₁+√I₂)². This stable form
    // is algebraically identical to [I₁+I₂+2√(I₁I₂)cos(δ)]/Imax.
    const double visibility = 2.0 * (amplitudeRatio / (1.0 + amplitudeRatio)) / (1.0 + amplitudeRatio);
    return std::clamp(1.0 - visibility * (1.0 - c), 0.0, 1.0);
}

} // namespace phy104::PhysicsCalculator
