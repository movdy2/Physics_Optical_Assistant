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
UncertainEstimate propagateUncertainty(
    const std::vector<double>& values,
    const std::vector<double>& standardUncertainties,
    const std::function<double(const std::vector<double>&)>& evaluate);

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
