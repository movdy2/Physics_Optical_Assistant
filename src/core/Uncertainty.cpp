#include "Uncertainty.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace phy104 {
namespace {

UncertainEstimate invalidEstimate(double value = std::numeric_limits<double>::quiet_NaN()) {
    return {value, std::numeric_limits<double>::quiet_NaN(), false};
}

/// Runs the model. A throw is as good as a non-finite result: the input left the model's domain, and an
/// uncertainty estimate must never take the application down with it.
///
/// NOTE for whoever adds the next experiment's propagation: a finite result is not proof the model was
/// evaluated in a meaningful region. Quantities measured from zero (a wavelength, a line density, a
/// refractive index, a focal length) go negative when a large σ steps them past 0, and models built
/// from them are often finite there - `d = 0.01/N` above all - so the result check never fires. That is
/// what `inDomain` exists for: pass a predicate naming the inputs' meaningful range and a leg outside
/// it invalidates the estimate instead of reporting a number. This used to be handled by each caller
/// adding its own check inside the lambda, and the ones that forgot reported, for example,
/// `dᵢ = 60 cm ± 90 cm` for σ(f) = 1e7 cm.
double evaluateOrNaN(const std::function<double(const std::vector<double>&)>& evaluate, const std::vector<double>& x) {
    try {
        return evaluate(x);
    } catch (...) {
        return std::numeric_limits<double>::quiet_NaN();
    }
}

/// The finite-difference step of one input: a millionth of the value, or a thousandth of its uncertainty when that
/// is larger (a value of exactly zero takes its scale from σ). There is deliberately no absolute floor: 1e-8 is
/// above SI optical scales (λ ≈ 6e-7 m with σ ≈ 1e-9 m), where it turned the derivative into a 1–2 % difference.
double differenceStep(double value, double sigma) {
    const double step = std::max(std::fabs(value) * 1e-6, sigma * 1e-3);
    return step > 0.0 ? step : std::numeric_limits<double>::min();      // σ·1e-3 can underflow for a denormal σ
}

} // namespace

UncertainEstimate propagateUncertainty(
    const std::vector<double>& values,
    const std::vector<double>& standardUncertainties,
    const std::function<double(const std::vector<double>&)>& evaluate,
    const InputDomain& inDomain) {
    if (!evaluate || values.empty() || values.size() != standardUncertainties.size()) return invalidEstimate();
    for (double value : values) if (!std::isfinite(value)) return invalidEstimate();
    for (double uncertainty : standardUncertainties)
        if (!std::isfinite(uncertainty) || uncertainty < 0.0) return invalidEstimate();
    // The whole plausible range has to be in the domain, not just the two points the difference is
    // taken between: a step is σ/1000, so a check on the step alone would pass almost any absurd σ.
    if (inDomain && !inDomain(values, standardUncertainties)) return invalidEstimate();

    const double nominal = evaluateOrNaN(evaluate, values);
    if (!std::isfinite(nominal)) return invalidEstimate(nominal);

    double combined = 0.0;
    for (std::size_t i = 0; i < values.size(); ++i) {
        const double sigma = standardUncertainties[i];
        if (sigma == 0.0) continue;

        const double step = differenceStep(values[i], sigma);
        std::vector<double> plus = values;
        std::vector<double> minus = values;
        plus[i] += step;
        minus[i] -= step;
        const double high = evaluateOrNaN(evaluate, plus);
        const double low = evaluateOrNaN(evaluate, minus);
        double sensitivity = std::numeric_limits<double>::quiet_NaN();
        if (std::isfinite(high) && std::isfinite(low))
            sensitivity = (high - low) / (2.0 * step);
        else if (std::isfinite(high))
            sensitivity = (high - nominal) / step;
        else if (std::isfinite(low))
            sensitivity = (nominal - low) / step;
        if (!std::isfinite(sensitivity)) return invalidEstimate(nominal);
        combined = std::hypot(combined, sensitivity * sigma);
        if (!std::isfinite(combined)) return invalidEstimate(nominal);
    }
    return {nominal, combined, true};
}

WeightedLinearFit weightedLinearFit(const std::vector<double>& x,
                                    const std::vector<double>& y,
                                    const std::vector<double>& yStandardUncertainties) {
    WeightedLinearFit fit;
    const std::size_t count = x.size();
    if (count < 2 || y.size() != count || yStandardUncertainties.size() != count) return fit;

    double sumW = 0.0, sumWX = 0.0, sumWY = 0.0, sumWXX = 0.0, sumWXY = 0.0;
    for (std::size_t i = 0; i < count; ++i) {
        const double sigma = yStandardUncertainties[i];
        if (!std::isfinite(x[i]) || !std::isfinite(y[i]) || !std::isfinite(sigma) || sigma <= 0.0) return fit;
        const double weight = 1.0 / (sigma * sigma);
        sumW += weight;
        sumWX += weight * x[i];
        sumWY += weight * y[i];
        sumWXX += weight * x[i] * x[i];
        sumWXY += weight * x[i] * y[i];
    }

    const double determinant = sumW * sumWXX - sumWX * sumWX;
    if (!std::isfinite(determinant) || determinant <= std::numeric_limits<double>::epsilon() * sumW * sumWXX) return fit;

    fit.slope = (sumW * sumWXY - sumWX * sumWY) / determinant;
    fit.intercept = (sumWXX * sumWY - sumWX * sumWXY) / determinant;
    fit.slopeUncertainty = std::sqrt(sumW / determinant);
    fit.interceptUncertainty = std::sqrt(sumWXX / determinant);
    fit.degreesOfFreedom = static_cast<int>(count) - 2;

    const double weightedMean = sumWY / sumW;
    double weightedTotal = 0.0;
    for (std::size_t i = 0; i < count; ++i) {
        const double weight = 1.0 / (yStandardUncertainties[i] * yStandardUncertainties[i]);
        const double residual = y[i] - (fit.slope * x[i] + fit.intercept);
        fit.chiSquared += weight * residual * residual;
        const double centred = y[i] - weightedMean;
        weightedTotal += weight * centred * centred;
    }
    fit.r2 = weightedTotal > 0.0 ? 1.0 - fit.chiSquared / weightedTotal
                                  : (fit.chiSquared <= std::numeric_limits<double>::epsilon() ? 1.0 : 0.0);
    fit.ok = std::isfinite(fit.slope) && std::isfinite(fit.intercept) &&
             std::isfinite(fit.slopeUncertainty) && std::isfinite(fit.interceptUncertainty) &&
             std::isfinite(fit.chiSquared) && std::isfinite(fit.r2);
    if (fit.ok && fit.degreesOfFreedom > 0) fit.reducedChiSquared = fit.chiSquared / fit.degreesOfFreedom;
    return fit;
}

} // namespace phy104
