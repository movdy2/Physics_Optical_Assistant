#pragma once

#include <cmath>
#include <limits>

namespace phy104 {

/// Half an ulp for a correctly rounded binary operation, including the subnormal floor.
/// Shared by the expression evaluator's Taylor error estimates and the equation solver's
/// residual bookkeeping, which must measure roundoff the same way if their verdicts are
/// to agree about whether a residual can really be zero.
inline double roundingError(double value) {
    if (!std::isfinite(value)) return std::numeric_limits<double>::infinity();
    return 0.5 * (std::numeric_limits<double>::epsilon() * std::fabs(value) +
                  std::numeric_limits<double>::denorm_min());
}

} // namespace phy104
