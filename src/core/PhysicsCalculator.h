#pragma once
// Pure physics functions used by the virtual experiments (no Qt).
// Angles in degrees, lengths in the SAME unit (e.g. cm or m).
// Domain rules: every input must be finite (NaN and ±inf are rejected before any comparison);
// a function that returns a plain double answers NaN when its result is not defined, one that
// returns a struct sets `valid = false`, and one that returns std::optional is empty.
//   s  > 0  real object in front of mirror / lens
//   f  > 0  concave mirror or converging lens, f < 0 convex mirror / diverging lens
//   s' > 0  real image, s' < 0 virtual image
#include <optional>
#include <string>

namespace phy104::PhysicsCalculator {

// ---- A/B: reflection, refraction, total internal reflection ----
struct RefractionResult {
    double reflectedDeg = 0.0;            // law of reflection: θr = θ1
    bool   totalInternalReflection = false;
    double refractedDeg = 0.0;            // valid only if !totalInternalReflection
    bool   valid = true;                  // false for impossible input (n <= 0)
};
RefractionResult refraction(double n1, double n2, double theta1Deg);   // valid = false unless n1, n2 > 0
std::optional<double> criticalAngleDeg(double n1, double n2);   // nullopt if n1 <= n2

// ---- Fresnel reflectance (unpolarized light) ----
struct FresnelResult {
    double Rs = 0.0;                      // s-polarized reflectance
    double Rp = 0.0;                      // p-polarized reflectance
    double R = 0.0;                       // unpolarized reflectance = (Rs + Rp) / 2
    bool   tir = false;                   // true when R = 1 (total internal reflection)
};
FresnelResult fresnelReflectance(double n1, double n2, double theta1Deg);
std::optional<double> refractiveIndex(double speedOfLight, double speedInMedium);   // nullopt if v = 0

// ---- prism (relative index n = n_prism / n_surrounding) ----
struct PrismResult {
    bool   valid = true;           // false for impossible input (n <= 0, apex outside 0..180)
    bool   entryTir = false;       // sin r1 would exceed 1 (cannot happen when going into a denser medium)
    bool   exitTir = false;        // n sin r2 > 1: no emergent ray
    double i1 = 0, r1 = 0, r2 = 0, i2 = 0;   // degrees
    double deviation = 0;          // δ = i1 + i2 - A (degrees), valid only if no TIR
};
PrismResult prism(double nPrism, double nMedium, double apexDeg, double incidenceDeg);
std::optional<double> minimumDeviationDeg(double nPrism, double nMedium, double apexDeg);
/// Incidence angle at which the deviation is minimal (symmetric passage): i = (A + δmin)/2.
std::optional<double> minimumDeviationIncidenceDeg(double nPrism, double nMedium, double apexDeg);
/// n = sin((A + δmin)/2) / sin(A/2); nullopt unless 0° < A < 180° and the index is positive.
std::optional<double> indexFromMinimumDeviation(double deltaMinDeg, double apexDeg);
/// Cauchy dispersion n(λ) = A + B/λ², wavelength in nm; NaN unless λ > 0.
double cauchyIndex(double a, double b, double wavelengthNm);

// ---- C/D: spherical mirror and thin lens (same equations) ----
struct ImageResult {
    bool   valid = true;                  // false when f = 0, s = 0 or an input is not finite
    bool   atInfinity = false;
    double imageDistance = 0.0;           // s'
    double magnification = 0.0;           // m = -s'/s
    bool   real = false;
    bool   upright = false;
    std::string description;              // "Real, inverted, enlarged"
};
ImageResult imageFormation(double objectDistance, double focalLength);

// ---- E: Young double slit ----
/// Far-field fringe spacing β ≈ λL/d. Lengths are in metres and wavelength in metres.
double fringeSpacing(double wavelength, double screenDistance, double slitSeparation);
/// Small-angle bright-fringe position yₘ ≈ mβ. Lengths are in metres.
double fringePosition(int order, double wavelength, double screenDistance, double slitSeparation);
/// Exact signed path difference r₂-r₁ for sources at x=±d/2 and a screen coordinate y.
/// Lengths are in metres; NaN is returned for non-finite inputs or a non-positive screen distance.
double doubleSlitPathDifference(double y, double screenDistance, double slitSeparation);
/// Screen coordinate solving the exact finite-distance condition r₂-r₁ = pathDifference.
/// NaN when |pathDifference| >= d, where no finite screen point exists.
double screenPositionForPathDifference(double pathDifference, double screenDistance, double slitSeparation);
/// Exact finite-distance bright-fringe position solving r₂-r₁ = mλ.
/// NaN when the order does not propagate (|mλ/d| >= 1): there is no finite screen position.
double fringePositionExact(int order, double wavelength, double screenDistance, double slitSeparation);
/// Relative intensity (0..1) at screen height y for ideal equal slits using exact path difference.
double relativeIntensity(double y, double wavelength, double screenDistance, double slitSeparation);
/// Single-slit envelope sinc²(beta), beta = pi*a*sin(theta)/lambda, with sin(theta)=y/sqrt(y²+L²).
/// NaN unless lambda, L and the slit width are positive: with no slit there is no envelope.
double singleSlitEnvelope(double y, double wavelength, double screenDistance, double slitWidth);
/// Normalized two-slit intensity (I/Imax, in [0, 1]) for unequal slit intensities.
/// Uses (I1 + I2 + 2*sqrt(I1*I2)*cos(delta)) / (sqrt(I1) + sqrt(I2))²;
/// ratio = I2/I1, default 1.0 (equal intensities, perfect nulls).
double relativeIntensityUnequal(double y, double wavelength, double screenDistance, double slitSeparation, double ratio);

} // namespace phy104::PhysicsCalculator
