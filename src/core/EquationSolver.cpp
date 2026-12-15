#include "EquationSolver.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>
#include <functional>

namespace phy104 {
namespace {

constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();

struct Sides { double lhs, rhs; };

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
    auto sweepOnce = [&](const std::vector<double>& grid, int split) {
        for (std::size_t i = 1; i < grid.size(); ++i) {
            const double x0 = grid[i - 1], x1 = grid[i];
            const double g0 = problem.g(x0), g1 = problem.g(x1);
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

    // Pass 1 is the coarse sweep. Pass 2 samples the cells it called quiet - cheap, because the grid
    // is already in hand - and is enough now that the refinement above steps around a pole instead of
    // bisecting into it. Pass 3, the ten-times-denser grid, is the last resort: it costs about a
    // hundred thousand evaluations, so it runs only when the first two found nothing at all.
    if (!sweepOnce(xs, 0)) {
        roots.clear();
        if (!sweepOnce(xs, 16)) {
            roots.clear();
            // Four samples per cell, not sixteen. The dense grid already puts four hundred grid points
            // in the decade around a pole, so sixteen more per cell is effort spent re-confirming what
            // the grid next door has just shown. Four was measured against the round-trip corpus in
            // tests: sixteen and four both leave it at zero failures, two breaks sixteen cases.
            sweepOnce(makeGrid(domain, 10.0), 4);
        }
    }

    // Sign-change sweeps cannot see an even-multiplicity root between samples. As a conservative
    // fallback, minimize |lhs-rhs| around sampled local minima. Accept only an exact floating-point
    // zero: a merely small residual can be a near miss, especially when one side is zero. This does
    // not guarantee discovery of every tangent root, but avoids turning approximate minima into
    // reported solutions. Run it only after the usual searches found no root.
    if (roots.empty()) {
        constexpr double golden = 0.3819660112501051;
        for (std::size_t i = 1; i + 1 < xs.size(); ++i) {
            const double left = problem.g(xs[i - 1]);
            const double middle = problem.g(xs[i]);
            const double right = problem.g(xs[i + 1]);
            if (!std::isfinite(left) || !std::isfinite(middle) || !std::isfinite(right) ||
                std::fabs(middle) >= std::fabs(left) || std::fabs(middle) >= std::fabs(right)) continue;
            double lo = xs[i - 1], hi = xs[i + 1];
            double a = lo + golden * (hi - lo), b = hi - golden * (hi - lo);
            double ga = problem.g(a), gb = problem.g(b);
            for (int step = 0; step < 100 && std::isfinite(ga) && std::isfinite(gb); ++step) {
                if (ga == 0.0) { addRoot(a); break; }
                if (gb == 0.0) { addRoot(b); break; }
                if (std::fabs(ga) < std::fabs(gb)) {
                    hi = b; b = a; gb = ga; a = lo + golden * (hi - lo); ga = problem.g(a);
                } else {
                    lo = a; a = b; ga = gb; b = hi - golden * (hi - lo); gb = problem.g(b);
                }
            }
            const double midpoint = lo + (hi - lo) * 0.5;
            if (problem.g(midpoint) == 0.0) addRoot(midpoint);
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
