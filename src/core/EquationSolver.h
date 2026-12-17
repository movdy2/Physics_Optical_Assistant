#pragma once
#include "ExpressionEvaluator.h"
#include <string>
#include <vector>

namespace phy104 {

/// Which values are physically sensible for the unknown (decides where we search).
enum class SearchDomain {
    General,   // any real number; positive answers preferred
    Angle,     // radians in [0, pi]; answers in [0, pi/2] preferred
    Phase      // radians in [0, 4 pi]
};

struct RootResult {
    bool ok = false;
    std::string error;
    double value = 0.0;               // the chosen solution (in the same units used for `known`)
    std::vector<double> others;       // other solutions found in the search range
};

/// Solves  lhs = rhs  for ONE unknown variable by numeric root finding:
///   g(x) = lhs(x) - rhs(x)
///   1. scan a grid for exact roots and sign changes of g
///   2. refine sign changes with bisection and reject poles (like 1/x near 0)
///   3. search strict and plateau minima of |g| on the same samples, even beside an ordinary root
///   4. polish stationary points with analytic derivatives and accept only resolved, roundoff-
///      consistent smooth tangents
///   5. if no root was found, sub-sample and repeat on the denser General-domain grid
///
/// This is not an exhaustive symbolic solve. Once any root is found, tangents still share the
/// coarse grid; multiple stationary points in one cell, nonsmooth kinks, under-resolved oscillations,
/// and singular, overflowing or badly conditioned evaluations can still be missed. An offset below
/// the expression's own double-precision evaluation uncertainty cannot be distinguished from zero.
class EquationSolver {
public:
    static RootResult solve(const std::string& lhs, const std::string& rhs,
                            const std::string& unknown, const VariableMap& known,
                            SearchDomain domain);
};

} // namespace phy104
