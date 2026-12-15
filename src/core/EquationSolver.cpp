#include "EquationSolver.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <numbers>

namespace phy104 {
namespace {

constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();

struct Sides { double lhs, rhs; };

struct Residual {
    double value = kNaN;
    double first = kNaN;
    double second = kNaN;
    double roundoff = kNaN;
};

double roundingError(double value) {
    if (!std::isfinite(value)) return std::numeric_limits<double>::infinity();
    return 0.5 * (std::numeric_limits<double>::epsilon() * std::fabs(value) +
                  std::numeric_limits<double>::denorm_min());
}

double ulp(double value) {
    if (value == 0.0) return std::numeric_limits<double>::denorm_min();
    const double up = std::nextafter(value, std::numeric_limits<double>::infinity());
    const double down = std::nextafter(value, -std::numeric_limits<double>::infinity());
    return std::max(std::fabs(up - value), std::fabs(value - down));
}

class Problem {
public:
    Problem(const std::string& l, const std::string& r, const std::string& u, const VariableMap& k)
        : m_lhs(l), m_rhs(r), m_unknown(u), m_vars(k) {}

    /// Both sides at x. Returns false when the maths is undefined there (÷0, asin(2), sqrt(-1)...).
    bool sides(double x, Sides& out) {
        m_vars[m_unknown] = x;
        try {
            out.lhs = ExpressionEvaluator::evaluate(m_lhs, m_vars);
            out.rhs = ExpressionEvaluator::evaluate(m_rhs, m_vars);
        } catch (const std::exception&) {
            return false;
        }
        return std::isfinite(out.lhs) && std::isfinite(out.rhs);
    }
    double g(double x) {
        Sides s{};
        return sides(x, s) ? s.lhs - s.rhs : kNaN;
    }
    bool residual(double x, Residual& out) {
        m_vars[m_unknown] = x;
        try {
            const auto l = ExpressionEvaluator::evaluateWithDerivatives(m_lhs, m_vars, m_unknown);
            const auto r = ExpressionEvaluator::evaluateWithDerivatives(m_rhs, m_vars, m_unknown);
            out.value = l.value - r.value;
            out.first = l.first - r.first;
            out.second = l.second - r.second;
            out.roundoff = l.roundoff + r.roundoff + roundingError(out.value);
        } catch (const std::exception&) {
            return false;
        }
        return std::isfinite(out.value) && std::isfinite(out.first) && std::isfinite(out.roundoff);
    }
    /// Is g(x) really zero (not just a jump across a pole)?
    bool isTrueRoot(double x) {
        Sides s{};
        if (!sides(x, s)) return false;
        const double scale = std::max({std::fabs(s.lhs), std::fabs(s.rhs), 1e-300});
        return std::fabs(s.lhs - s.rhs) <= 1e-6 * scale;
    }

private:
    std::string m_lhs, m_rhs, m_unknown;
    VariableMap m_vars;
};

double bisect(Problem& p, double lo, double hi) {
    double glo = p.g(lo);
    for (int i = 0; i < 200; ++i) {
        const double mid = 0.5 * (lo + hi);
        const double gm = p.g(mid);
        if (std::isnan(gm)) break;
        if (gm == 0.0) return mid;
        if ((glo < 0) == (gm < 0)) { lo = mid; glo = gm; } else { hi = mid; }
    }
    return 0.5 * (lo + hi);
}

/// `undefinedX` has no value (g is NaN), `definedX` has one. Walk to the edge of the
/// defined region (e.g. n1 = n2 for sqrt(n1^2 - n2^2)) and return the defined side.
double definedEdge(Problem& p, double undefinedX, double definedX) {
    for (int i = 0; i < 200; ++i) {
        const double mid = 0.5 * (undefinedX + definedX);
        if (std::isnan(p.g(mid))) undefinedX = mid; else definedX = mid;
    }
    return definedX;
}

std::vector<double> makeGrid(SearchDomain domain, double density = 1.0) {
    std::vector<double> xs;
    const double pi = std::numbers::pi;
    if (domain == SearchDomain::Angle) {
        const int n = 3600;                                  // 0.05 degree steps
        for (int i = 0; i <= n; ++i) xs.push_back(pi * i / n);
    } else if (domain == SearchDomain::Phase) {
        const int n = 8000;
        for (int i = 0; i <= n; ++i) xs.push_back(4 * pi * i / n);
    } else {
        // Log-spaced grid, 10^-15 ... 10^15, both signs. Twelve points per decade by default; the
        // sweep is repeated at higher density when nothing is found, because a formula can put a
        // root and a pole in the same cell - (nY-1)/(nV-nR) is ±Inf either side of nV = nR, so at
        // 12 points per decade the sign change on the far side of the pole cancels the one at the
        // root and the formula looks unsolvable when it is not.
        // Negating the ascending positive values reverses their order, so traverse them backwards
        // to keep the entire grid ascending across the negative and positive branches.
        const int steps = static_cast<int>(std::llround(180.0 * density));
        std::vector<double> pos;
        for (int k = -steps; k <= steps; ++k) pos.push_back(std::pow(10.0, k / (12.0 * density)));
        for (auto it = pos.rbegin(); it != pos.rend(); ++it) xs.push_back(-*it);
        xs.push_back(0.0);                                     // then 0, then +1e-15 ... +1e+15
        for (double v : pos) xs.push_back(v);
    }
    return xs;
}

struct TangentCandidate {
    double x = kNaN;
    double mergeRadius = 0.0;
};

// Loose residual envelope used while bracketing a stationary point, where cancellation may flip the
// sign of a tiny value. Final acceptance below uses the signed quadratic minimum and resolved-dip
// checks instead. The derivative terms matter for sin(x): the double pi is not the mathematical pi.
double tangentTolerance(const Residual& r, double x) {
    const double dx = ulp(x);
    return 4.0 * r.roundoff + std::fabs(r.first) * dx +
           std::fabs(r.second) * dx * dx;
}

bool acceptTangent(Problem& p, double x, double bracketWidth, double outerMagnitude,
                   bool positive, TangentCandidate& out) {
    Residual r{};
    if (!p.residual(x, r) || !std::isfinite(r.second)) return false;
    const double dx = ulp(x);
    const double error = 4.0 * r.roundoff;
    if (!std::isfinite(error)) return false;
    // Work with h = +g at a positive minimum and h = -g at a negative maximum, so the root is a
    // minimum of a non-negative residual in both cases. At a stationary point the linear and
    // quadratic terms have opposite signs on the approach to the root. Adding their magnitudes
    // separately would let a large-x ulp cancel a genuine near miss such as sin(x)^2 + 1e-12.
    const double h0 = positive ? r.value : -r.value;
    const double h1 = positive ? r.first : -r.first;
    const double h2 = positive ? r.second : -r.second;
    // Do not extrapolate an under-resolved or badly conditioned oscillation (sin(1/x) near zero,
    // cos(exp(-x)) for large negative x, or sin(x) where one ulp spans a sizeable angle) into a root
    // the returned double does not approximate. Both ratios are invariant under rescaling the
    // equation: the evaluation must be accurate relative to the dip, and the dip must reach zero.
    if (error > 1e-9 * outerMagnitude || h0 > 1e-12 * outerMagnitude) return false;
    double minimum = h0;
    if (h2 > 0.0) {
        const double vertex = -h1 / h2;
        minimum = std::fabs(vertex) <= dx
                      ? h0 + 0.5 * h1 * vertex                  // stationary point lies within one ulp
                      : h0 - std::fabs(h1) * dx + 0.5 * h2 * dx * dx;
    } else if (h1 != 0.0 || h0 > error) {
        return false;             // wrong curvature, or a one-sided kink rather than a smooth tangent
    }
    if (!std::isfinite(minimum) || minimum > error) return false;

    // Expanded equations such as x^2 + 1.5625 = 2.5*x can suffer tiny sign flips throughout the
    // region where the true quadratic residual is below evaluation error. Bisection reports those
    // flips as separate roots. Expression-specific roundoff and curvature measure that region;
    // unlike a fixed relative epsilon, this does not merge close roots of a well-conditioned product.
    double mergeRadius = 8.0 * ulp(x);
    if (std::fabs(r.second) > 0.0) {
        const double plateau = std::sqrt(8.0 * r.roundoff / std::fabs(r.second));
        if (std::isfinite(plateau)) mergeRadius = std::max(mergeRadius, plateau);
    }
    out.x = x;
    out.mergeRadius = std::min(mergeRadius, 0.125 * bracketWidth);
    return true;
}

bool refineTangent(Problem& p, double lo, double hi, double seed,
                   bool leftBoundary, bool rightBoundary, TangentCandidate& out) {
    const double searchWidth = hi - lo;
    Residual a{}, b{};
    if (!(lo < hi) || !p.residual(lo, a) || !p.residual(hi, b)) return false;
    const Residual& outer = std::fabs(a.value) >= std::fabs(b.value) ? a : b;
    if (outer.value == 0.0) return false;
    const bool positive = outer.value > 0.0;
    const auto compatibleSign = [&](const Residual& r, double x) {
        if (r.value == 0.0 || (r.value > 0.0) == positive) return true;
        return std::isfinite(r.second) && std::fabs(r.value) <= tangentTolerance(r, x);
    };
    if (!compatibleSign(a, lo) || !compatibleSign(b, hi)) return false;

    // A positive residual must have a minimum (g' goes - to +); a negative one must have a maximum
    // (g' goes + to -). Opposite signs at the outer samples belong to an ordinary crossing, which
    // the sign sweep already handles, not to a tangent candidate.
    const bool bracketsStationary = positive ? (a.first < 0.0 && b.first > 0.0)
                                             : (a.first > 0.0 && b.first < 0.0);
    if (!bracketsStationary) {
        // At a domain endpoint there is no sample beyond the root. The nearest double to 4*pi, for
        // example, still has a small negative sin'(4*pi), although the real stationary point lies
        // less than half an ulp away. Require derivative-scale evidence rather than treating every
        // monotone endpoint (1/x, exp(-x), ...) as a stationary point.
        const double x = leftBoundary ? lo : (rightBoundary ? hi : kNaN);
        if (!std::isfinite(x)) return false;
        const Residual& edge = leftBoundary ? a : b;
        if (!std::isfinite(edge.second) ||
            std::fabs(edge.first) > 4.0 * std::fabs(edge.second) * ulp(x)) return false;
        return acceptTangent(p, x, searchWidth, std::fabs(outer.value), positive, out);
    }

    Residual rlo = a;
    double x = std::clamp(seed, lo, hi);
    if (x == lo || x == hi) x = lo + 0.5 * (hi - lo);
    double converged = kNaN;
    bool tight = false;
    for (int step = 0; step < 80; ++step) {
        Residual r{};
        if (!p.residual(x, r) || !compatibleSign(r, x)) return false;
        if (r.first == 0.0) { converged = x; break; }
        if ((rlo.first < 0.0) == (r.first < 0.0)) {
            lo = x;
            rlo = r;
        } else {
            hi = x;
        }
        const double midpoint = lo + 0.5 * (hi - lo);
        if (hi - lo <= 4.0 * ulp(midpoint)) { tight = true; break; }

        double next = kNaN;
        if (std::isfinite(r.second) && r.second != 0.0) {
            // For g ~ (x-r)^m, g'^2 / (g'^2 - g*g'') approaches m and g' has multiplicity m-1.
            // Using that integer only when the estimate is already close to one accelerates fourth-
            // and higher-order tangents; the bracket still rejects every unsafe Newton proposal.
            double multiplier = 1.0;
            const double curvature = r.first * r.first - r.value * r.second;
            if (curvature > 0.0 && std::isfinite(curvature)) {
                const double m = r.first * r.first / curvature;
                const double nearest = std::round(m);
                if (m >= 1.5 && m <= 9.0 && std::fabs(m - nearest) < 0.25)
                    multiplier = std::clamp(nearest - 1.0, 1.0, 8.0);
            }
            const double delta = multiplier * r.first / r.second;
            next = x - delta;                    // Newton on g': a double root of g is simple here
            if (next == x && std::fabs(delta) <= ulp(x)) { converged = x; break; }
        }
        if (!std::isfinite(next) || next <= lo || next >= hi || next == x) next = midpoint;
        x = next;
    }

    if (std::isfinite(converged))
        return acceptTangent(p, converged, searchWidth, std::fabs(outer.value), positive, out);
    if (!tight) return false;

    // Roundoff can make g' cycle between the two floats adjacent to an irrational root. Every point
    // in the final ulp-scale bracket is a sufficiently accurate stationary point; use the one with
    // the smallest residual and let acceptTangent decide whether that residual can represent zero.
    const double candidates[] = {lo + 0.5 * (hi - lo), lo, hi};
    double best = kNaN, bestResidual = std::numeric_limits<double>::infinity();
    for (double candidate : candidates) {
        Residual r{};
        if (!p.residual(candidate, r) || !compatibleSign(r, candidate)) continue;
        if (std::fabs(r.value) < bestResidual) {
            bestResidual = std::fabs(r.value);
            best = candidate;
        }
    }
    return std::isfinite(best) && acceptTangent(p, best, searchWidth, std::fabs(outer.value), positive, out);
}

std::vector<TangentCandidate> findTangentRoots(Problem& p, const std::vector<double>& grid,
                                               const std::vector<double>& residuals) {
    std::vector<double> magnitude(grid.size(), kNaN);
    for (std::size_t i = 0; i < grid.size(); ++i)
        if (std::isfinite(residuals[i])) magnitude[i] = std::fabs(residuals[i]);

    std::vector<TangentCandidate> found;
    std::size_t start = 0;
    while (start < grid.size()) {
        if (!std::isfinite(magnitude[start])) { ++start; continue; }
        std::size_t end = start;
        while (end + 1 < grid.size() && magnitude[end + 1] == magnitude[start]) ++end;
        const bool leftHigher = start > 0 && std::isfinite(magnitude[start - 1]) &&
                                magnitude[start - 1] > magnitude[start];
        const bool rightHigher = end + 1 < grid.size() && std::isfinite(magnitude[end + 1]) &&
                                 magnitude[end + 1] > magnitude[start];
        const bool leftEdge = start == 0, rightEdge = end + 1 == grid.size();
        // A maximal run of equal values is one candidate. Both neighbours of an interior run must
        // be higher; at a search-domain boundary only the inward neighbour exists. Requiring at
        // least one higher sample excludes an everywhere-flat residual.
        if ((leftEdge || leftHigher) && (rightEdge || rightHigher) && (leftHigher || rightHigher)) {
            const double lo = leftEdge ? grid.front() : grid[start - 1];
            const double hi = rightEdge ? grid.back() : grid[end + 1];
            const double seed = grid[start] + 0.5 * (grid[end] - grid[start]);
            TangentCandidate candidate;
            if (refineTangent(p, lo, hi, seed, leftEdge, rightEdge, candidate))
                found.push_back(candidate);
        }
        start = end + 1;
    }
    return found;
}

} // namespace

RootResult EquationSolver::solve(const std::string& lhs, const std::string& rhs,
                                 const std::string& unknown, const VariableMap& known,
                                 SearchDomain domain) {
    RootResult result;
    Problem problem(lhs, rhs, unknown, known);
    const std::vector<double> xs = makeGrid(domain);

    std::vector<double> roots;
    auto addRoot = [&](double x) {
        for (double r : roots)
            if (std::fabs(r - x) <= 1e-9 * std::max(std::fabs(r), std::fabs(x))) return;   // duplicate
        roots.push_back(x);
    };
    auto addTangentRoot = [&](const TangentCandidate& candidate) {
        bool inserted = false;
        for (auto it = roots.begin(); it != roots.end();) {
            const double duplicate = 1e-9 * std::max(std::fabs(*it), std::fabs(candidate.x));
            if (std::fabs(*it - candidate.x) <= std::max(duplicate, candidate.mergeRadius)) {
                if (!inserted) {
                    *it = candidate.x;             // replace cancellation artifacts by the stationary point
                    inserted = true;
                    ++it;
                } else {
                    it = roots.erase(it);
                }
            } else {
                ++it;
            }
        }
        if (!inserted) roots.push_back(candidate.x);
    };

    // A bisected candidate that the root test rejects is a pole, and a root can be sitting beside it
    // in the same cell - the pole is what made the endpoint large, so the sign change on the far side
    // of it belongs to the root. Sub-sampling cannot help: the pole stays inside whichever sub-cell
    // holds it, at every depth. Recursing on the half that still brackets a candidate does help,
    // because it pins the pole to a sub-cell narrow enough that the root falls outside it.
    //
    // `depth` is a hard stop: after twenty-four halvings the interval is ~1e-7 of the cell, and a
    // root still hidden there is not a number a student would type.
    std::function<void(double, double, double, double, int)> refine;
    refine = [&](double x0, double g0, double x1, double g1, int depth) {
        if (depth > 24) return;
        const double r = bisect(problem, x0, x1);
        if (problem.isTrueRoot(r)) { addRoot(r); return; }
        const double mid = 0.5 * (x0 + x1);
        const double gm = problem.g(mid);
        if (std::isnan(gm)) return;
        if ((g0 < 0) != (gm < 0)) refine(x0, g0, mid, gm, depth + 1);
        if ((gm < 0) != (g1 < 0)) refine(mid, gm, x1, g1, depth + 1);
    };

    // Sweep the grid for sign changes.
    //
    // A formula can hide a root from a coarse sweep. (nY-1)/(nV-nR) runs off to +Inf just left of
    // nV = nR and comes back from -Inf just right of it; when the pole and the root land in the same
    // cell the two crossings cancel and the cell looks empty from its ends. That is not a corner case
    // for the dispersion formulas - the pole *is* the uninteresting degeneracy nV = nR, and it sits
    // right next to the answer whenever the glass disperses weakly.
    //
    // The first sweep runs at the default density, which is what almost every formula needs. If it
    // finds nothing, the sweep is repeated ten times denser and each quiet cell is split into
    // sixteen: at that resolution the pole and the root cannot share a cell unless they are closer
    // than a part in a thousand, and at that point the root is not a meaningful answer anyway.
    // Poles are rejected by isTrueRoot at any density, so the finer sweep cannot invent solutions.
    auto sweepOnce = [&](const std::vector<double>& grid, int split,
                         const std::vector<double>& residuals) {
        for (std::size_t i = 1; i < grid.size(); ++i) {
            const double x0 = grid[i - 1], x1 = grid[i];
            const double g0 = residuals[i - 1], g1 = residuals[i];
            const bool ok0 = !std::isnan(g0), ok1 = !std::isnan(g1);
            // A sampled exact root need not change sign, as with x^2 = 0. Test both endpoints,
            // including the last grid point; do not mistake a zero for a sign-changing bracket.
            if (ok0 && g0 == 0.0 && problem.isTrueRoot(x0)) addRoot(x0);
            if (ok1 && g1 == 0.0 && problem.isTrueRoot(x1)) addRoot(x1);
            if ((ok0 && g0 == 0.0) || (ok1 && g1 == 0.0)) continue;
            if (ok0 && ok1) {
                if ((g0 < 0) != (g1 < 0)) {
                    const double r = bisect(problem, x0, x1);
                    if (problem.isTrueRoot(r)) addRoot(r);
                    continue;
                }
            } else if (ok0 != ok1) {                          // edge of the defined region
                const double edge = ok0 ? definedEdge(problem, x1, x0) : definedEdge(problem, x0, x1);
                const double ge = problem.g(edge);
                if (std::isnan(ge)) continue;
                const double gDef = ok0 ? g0 : g1;
                if ((gDef < 0) != (ge < 0)) {
                    const double r = bisect(problem, ok0 ? x0 : edge, ok0 ? edge : x1);
                    if (problem.isTrueRoot(r)) addRoot(r);
                }
                continue;
            } else {
                continue;                                     // both ends undefined
            }
            for (int k = 1; k <= split; ++k) {                // look inside a quiet cell
                const double a = x0 + (x1 - x0) * (k - 1) / split;
                const double b = x0 + (x1 - x0) * k / split;
                const double ga = problem.g(a), gb = problem.g(b);
                if (std::isnan(ga) || std::isnan(gb) || (ga < 0) == (gb < 0)) continue;
                const double r = bisect(problem, a, b);
                if (problem.isTrueRoot(r)) addRoot(r);
                else refine(a, ga, b, gb, 0);                 // a pole is in the way; step around it
            }
        }
        return !roots.empty();
    };

    // Pass 1 is the coarse sweep. Even-multiplicity roots are searched on the same grid whether or
    // not it found an ordinary root: one kind of root must not hide the other. Pass 2 samples the
    // cells the sign sweep called quiet. Pass 3, the ten-times-denser grid, is the last resort for
    // both kinds of search and runs only when the earlier passes found nothing at all.
    const auto sampleGrid = [&](const std::vector<double>& grid) {
        std::vector<double> residuals;
        residuals.reserve(grid.size());
        for (double x : grid) residuals.push_back(problem.g(x));
        return residuals;
    };
    // Both searches use the same endpoint samples. Besides avoiding duplicate parses, this keeps
    // tangent discovery alongside an ordinary root close to the cost of the original sign sweep.
    const std::vector<double> coarseResiduals = sampleGrid(xs);
    sweepOnce(xs, 0, coarseResiduals);
    for (const TangentCandidate& candidate : findTangentRoots(problem, xs, coarseResiduals))
        addTangentRoot(candidate);
    if (roots.empty()) {
        if (!sweepOnce(xs, 16, coarseResiduals)) {
            roots.clear();
            // Four samples per cell, not sixteen. The dense grid already puts four hundred grid points
            // in the decade around a pole, so sixteen more per cell is effort spent re-confirming what
            // the grid next door has just shown. Four was measured against the round-trip corpus in
            // tests: sixteen and four both leave it at zero failures, two breaks sixteen cases.
            const std::vector<double> dense = makeGrid(domain, 10.0);
            const std::vector<double> denseResiduals = sampleGrid(dense);
            sweepOnce(dense, 4, denseResiduals);
            // makeGrid refines only General; Angle and Phase would repeat the tangent search above.
            if (roots.empty() && domain == SearchDomain::General)
                for (const TangentCandidate& candidate : findTangentRoots(problem, dense, denseResiduals))
                    addTangentRoot(candidate);
        }
    }

    if (roots.empty()) {
        result.error = "No solution found for these values "
                       "(for example total internal reflection, or the numbers are not physically possible).";
        return result;
    }
    std::sort(roots.begin(), roots.end());

    // Choose the physically preferred root.
    std::size_t pick = 0;
    const double pi = std::numbers::pi;
    if (domain == SearchDomain::Angle) {
        for (std::size_t i = 0; i < roots.size(); ++i)
            if (roots[i] >= -1e-12 && roots[i] <= pi / 2 + 1e-9) { pick = i; break; }
    } else if (domain == SearchDomain::Phase) {
        for (std::size_t i = 0; i < roots.size(); ++i)
            if (roots[i] > 1e-12) { pick = i; break; }
    } else {
        bool found = false;
        for (std::size_t i = 0; i < roots.size(); ++i)
            if (roots[i] > 0) { pick = i; found = true; break; }
        if (!found) pick = roots.size() - 1;                 // closest negative root to zero
    }

    result.ok = true;
    result.value = roots[pick];
    for (std::size_t i = 0; i < roots.size(); ++i)
        if (i != pick) result.others.push_back(roots[i]);
    return result;
}

} // namespace phy104
