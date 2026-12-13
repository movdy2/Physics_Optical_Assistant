#pragma once

#include <functional>
#include <limits>
#include <vector>

namespace phy104 {

/// A value with its combined standard uncertainty (one standard deviation).
struct UncertainEstimate {
    double value = 0.0;
    double standardUncertainty = 0.0;
    bool valid = false;
};

/// First-order propagation for independent input uncertainties, using centred finite differences.
/// Inputs and uncertainties must be ordered identically; uncertainties are non-negative 1σ values.
/// `evaluate` may return a non-finite value or throw where the perturbed input leaves the model's domain:
/// the estimate is then invalid (or one-sided) instead of the exception escaping.

/// Tells propagation which input values are physically meaningful. Returning false makes the *whole*
/// estimate invalid.
///
/// It exists because a first-order estimate only means something where the model is smooth and
/// monotonic. Most optical inputs here are quantities measured from zero - a wavelength, a refractive
/// index, a line density, a focal length - and the relation to the result is frequently singular at or
/// near zero (1/f, 1/N, 1/λ). `ImagingInput` is the measured example: dᵢ = 1/(1/f − 1/dₒ) is flat in f
/// far from the focus and singular at f = dₒ, so a first-order derivative taken at f = 20 with
/// σ(f) = 1e7 cm reports `dᵢ = 60.0000 cm ± 90.0001 cm` - a ±150 % uncertainty on a number that is
/// nearly independent of f there. The derivative is not wrong arithmetic; the input is simply nowhere
/// near the region the model describes.
///
/// There is no way to detect that from the result alone, so the caller names the region. The predicate
/// is checked on the nominal inputs and then on the interval the derivative is taken over - the whole
/// plausible range, not just the finite-difference step, which is only σ/1000 and would almost never
/// cross a bound. A symmetric model over an input that may legitimately be negative (a temperature, a
/// signed displacement) passes no predicate and keeps the plain behaviour.
///
/// The second argument is the width of that interval for each input - its standard uncertainty - so a
/// predicate can judge "is this input far enough from the model's singular point for σ to be small
/// against it?" rather than only "is it positive".
using InputDomain = std::function<bool(const std::vector<double>&, const std::vector<double>&)>;

UncertainEstimate propagateUncertainty(
    const std::vector<double>& values,
    const std::vector<double>& standardUncertainties,
    const std::function<double(const std::vector<double>&)>& evaluate,
    const InputDomain& inDomain = {});

/// Weighted least-squares line fit for measurements with known, independent y standard uncertainties.
struct WeightedLinearFit {
    double slope = 0.0;
    double intercept = 0.0;
    double slopeUncertainty = 0.0;
    double interceptUncertainty = 0.0;
    double chiSquared = 0.0;
    /// χ²/ν: the fit quality per degree of freedom (about 1 when the uncertainties describe the scatter).
    /// NaN when ν ≤ 0 (two points) or the fit failed.
    double reducedChiSquared = std::numeric_limits<double>::quiet_NaN();
    double r2 = 0.0;
    int degreesOfFreedom = 0;
    bool ok = false;
};

WeightedLinearFit weightedLinearFit(const std::vector<double>& x,
                                    const std::vector<double>& y,
                                    const std::vector<double>& yStandardUncertainties);

} // namespace phy104
