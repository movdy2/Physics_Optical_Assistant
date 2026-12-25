// Dependency-free unit tests for the business layer (no Qt, no test framework).
// The repositories are replaced by tiny in-memory fakes: this is why we use interfaces.
#include "ExpressionEvaluator.h"
#include "FormulaEngine.h"
#include "DataExport.h"
#include "EquationText.h"
#include "ExperimentReports.h"
#include "GraphData.h"
#include "RefractionExperiment.h"
#include "FieldIds.h"
#include "FormulaManager.h"
#include "NumberFormat.h"
#include "ParseDepth.h"
#include "SessionLog.h"
#include "WaveExperiments.h"
#include "ReportDocument.h"
#include "XlsWriter.h"
#include "LatexFormatter.h"
#include "MathCalculator.h"
#include "PhysicsCalculator.h"
#include "SolverEngine.h"
#include "EquationSolver.h"
#include <chrono>
#include "Spectrum.h"
#include "ThickLens.h"
#include "Uncertainty.h"
#include "Units.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <iostream>
#include <limits>
#include <numbers>
#include <stdexcept>

using namespace phy104;

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { ++g_failures; \
    std::cerr << "FAIL line " << __LINE__ << ": " #cond "\n"; } } while (0)
static bool near(double a, double b, double tol = 1e-4) { return std::fabs(a - b) < tol; }
static bool noticeHas(const ModelReport& r, const std::string& text) {
    for (const auto& n : r.report.notices) if (n.body.find(text) != std::string::npos) return true;
    return false;
}

// ---------- fakes ----------
struct FakeFormulas : IFormulaRepository {
    std::vector<Formula> loadAll() const override {
        auto make = [](const char* id, const char* eq) { Formula f; f.id = id; f.name = id; f.equation = eq; f.chapter = "t"; return f; };
        Formula malus = make("malus", "I=Imax*cos(phi)^2");
        malus.unitOverrides["phi"] = "deg";
        return { make("snell", "na*sin(thetaa)=nb*sin(thetab)"), make("crit", "sin(thetac)=nb/na"),
                 make("fringe", "deltaY=lambda*R/d"), make("lens", "1/s+1/sp=1/f"),
                 make("speed", "c=1/sqrt(epsilon0*mu0)"), malus, make("bad", "x=sin(") ,
                 make("ghost", "q=ghostvar*2") };
    }
};
struct FakeVariables : IVariableRepository {
    std::vector<Variable> loadAll() const override {
        auto v = [](const char* id, const char* unit) { Variable x; x.id = id; x.display = id; x.name = id; x.unit = unit; return x; };
        return { v("na",""), v("nb",""), v("thetaa","deg"), v("thetab","deg"), v("thetac","deg"),
                 v("deltaY","m"), v("lambda","m"), v("R","m"), v("d","m"), v("s","m"), v("sp","m"), v("f","m"),
                 v("c","m/s"), v("epsilon0","F/m"), v("mu0","H/m"), v("I","W/m2"), v("Imax","W/m2"), v("phi","rad"), v("q","") };
    }
};
struct FakeConstants : IConstantsRepository {
    std::vector<PhysicsConstant> loadAll() const override {
        return { {"c", "c", "Speed of light", 299792458.0, "m/s", ""},
                 {"epsilon0", "ε₀", "eps", 8.8541878128e-12, "F/m", ""},
                 {"mu0", "μ₀", "mu", 1.25663706212e-6, "H/m", ""} };
    }
};

using Inputs = std::map<std::string, std::string>;

int main() {
    // ---------- evaluator: dynamic input ----------
    CHECK(near(ExpressionEvaluator::evaluate("1+1+1+2-4/24"), 4.833333, 1e-5));   // long chain
    CHECK(near(ExpressionEvaluator::evaluate("2+3*4"), 14));
    CHECK(near(ExpressionEvaluator::evaluate("10-4-2"), 4));                      // left to right
    CHECK(near(ExpressionEvaluator::evaluate("2^3^2"), 512));                     // right to left
    CHECK(near(ExpressionEvaluator::evaluate("-2^2"), -4));
    CHECK(near(ExpressionEvaluator::evaluate("2*(3+4)^2"), 98));
    CHECK(near(ExpressionEvaluator::evaluate("sqrt(abs(-16))+cos(0)"), 5));       // nested functions
    CHECK(near(ExpressionEvaluator::evaluate("sin(pi/6)+cos(pi/3)*sqrt(16)"), 2.5));
    CHECK(near(ExpressionEvaluator::evaluate("asin(sin(0.5)/1)"), 0.5));
    CHECK(near(ExpressionEvaluator::evaluate("3×4÷2"), 6));
    CHECK(near(ExpressionEvaluator::evaluate("√(16)"), 4));
    CHECK(near(ExpressionEvaluator::evaluate("√16+1"), 5));
    CHECK(near(ExpressionEvaluator::evaluate("2*π"), 6.283185, 1e-5));
    CHECK(near(ExpressionEvaluator::evaluate("[1+2]*3"), 9));
    CHECK(near(ExpressionEvaluator::evaluate("3e8"), 3e8, 1));
    CHECK(near(ExpressionEvaluator::evaluate("550*nm"), 5.5e-7, 1e-12));
    CHECK(near(ExpressionEvaluator::evaluate("n*2", {{"n", 1.5}}), 3));

    // ---------- opt-in derivatives for numerical root polishing ----------
    {
        const double x = 0.7, h = 5e-5;
        const VariableMap vars{{"x", x}}, left{{"x", x - h}}, right{{"x", x + h}};
        for (const char* expression : {
                 "sin(x)", "cos(x)", "tan(x)", "sec(x)", "csc(x)", "cot(x)",
                 "asin(x)", "acos(x)", "atan(x)", "sqrt(x)", "abs(x)", "(-x)^2",
                 "ln(x)", "log(x)", "sinh(x)", "cosh(x)", "tanh(x)", "exp(x)",
                 "x^2", "2^x", "x^x", "x^(x^2)", "2^(x^2)",
                 "exp(x)/(1+x^2)+sqrt(x)+ln(x)+atan(x)"}) {
            const auto d = ExpressionEvaluator::evaluateWithDerivatives(expression, vars, "x");
            const double f = ExpressionEvaluator::evaluate(expression, vars);
            const double fl = ExpressionEvaluator::evaluate(expression, left);
            const double fr = ExpressionEvaluator::evaluate(expression, right);
            const double first = (fr - fl) / (2.0 * h);
            const double second = (fr - 2.0 * f + fl) / (h * h);
            CHECK(d.value == f);                    // the opt-in path must not change evaluation
            CHECK(near(d.first, first, 2e-7 * std::max(1.0, std::fabs(first))));
            CHECK(near(d.second, second, 2e-5 * std::max(1.0, std::fabs(second))));
            CHECK(std::isfinite(d.roundoff) && d.roundoff >= 0.0 && d.roundoff < 1e-12);
        }
        // Exponents with their own non-zero second derivative need the full b'' term, not b'.
        const auto power = ExpressionEvaluator::evaluateWithDerivatives("2^(x^2)", vars, "x");
        const double log2 = std::log(2.0), powerValue = std::pow(2.0, x * x);
        CHECK(near(power.first, powerValue * 2.0 * x * log2, 1e-14));
        CHECK(near(power.second, powerValue * ((2.0 * x * log2) * (2.0 * x * log2) + 2.0 * log2), 1e-14));
        const auto zeroth = ExpressionEvaluator::evaluateWithDerivatives("x^0", {{"x", 1e-300}}, "x");
        CHECK(zeroth.value == 1.0 && zeroth.first == 0.0 && zeroth.second == 0.0 &&
              std::isfinite(zeroth.roundoff));

        // Exact degree-mode values keep their non-zero slopes (sin(180 deg) is zero, its slope is not).
        const double radiansPerDegree = std::numbers::pi / 180.0;
        const auto sin180 = ExpressionEvaluator::evaluateWithDerivatives("sin(x)", {{"x", 180.0}}, "x",
                                                                        AngleUnit::Degrees);
        CHECK(sin180.value == 0.0 && near(sin180.first, -radiansPerDegree, 1e-16) && sin180.second == 0.0);
        const auto cos90 = ExpressionEvaluator::evaluateWithDerivatives("cos(x)", {{"x", 90.0}}, "x",
                                                                       AngleUnit::Degrees);
        CHECK(cos90.value == 0.0 && near(cos90.first, -radiansPerDegree, 1e-16) && cos90.second == 0.0);
        const auto asinDegrees = ExpressionEvaluator::evaluateWithDerivatives("asin(x)", {{"x", 0.5}}, "x",
                                                                             AngleUnit::Degrees);
        CHECK(near(asinDegrees.value, 30.0, 1e-14));
        CHECK(near(asinDegrees.first, (1.0 / radiansPerDegree) / std::sqrt(0.75), 1e-12));

        // Exact step inputs carry no invented uncertainty; an uncertain input at a jump does.
        for (const char* expression : {"floor(x)", "ceil(x)", "round(x)", "sgn(x)"}) {
            const auto step = ExpressionEvaluator::evaluateWithDerivatives(expression, {{"x", 1.0}}, "x");
            CHECK(step.first == 0.0 && step.second == 0.0 && step.roundoff == 0.0);
        }
        CHECK(ExpressionEvaluator::evaluateWithDerivatives("floor(x/3)", {{"x", 3.0}}, "x").roundoff >= 1.0);
        CHECK(!std::isfinite(ExpressionEvaluator::evaluateWithDerivatives("sqrt(x)", {{"x", 0.0}}, "x").roundoff));
    }
    for (const char* bad : {"2+", "(3", "5/0", "foo(2)", "2 3", "", "x+1"}) {
        bool threw = false;
        try { ExpressionEvaluator::evaluate(bad); } catch (const std::exception&) { threw = true; }
        CHECK(threw);
    }
    CHECK((ExpressionEvaluator::identifiers("na*sin(thetaa)=nb*sin(thetab)+2e3*pi") ==
           std::vector<std::string>{"na", "thetaa", "nb", "thetab"}));

    // ---------- identifier scan: the same tokens the parser sees ----------
    {
        using Ids = std::vector<std::string>;
        // names evaluate() resolves on its own are not variables: the unit suffixes and the constants
        CHECK(ExpressionEvaluator::identifiers("550*nm + 2*mm + 3*um + 4*cm + 5*km + e*pi + 2e3") == Ids{});
        CHECK(ExpressionEvaluator::isBuiltInName("nm") && ExpressionEvaluator::isBuiltInName("pi"));
        CHECK(!ExpressionEvaluator::isBuiltInName("na") && !ExpressionEvaluator::isBuiltInName("sin"));
        // the number scanner stops where strtod stops: "2n" is 2 followed by n, "2e3" is one number
        CHECK((ExpressionEvaluator::identifiers("2n + 3e3*m") == Ids{"n", "m"}));
        // a name followed by "(" is a call whatever it is called (the parser answers "Unknown function")
        CHECK((ExpressionEvaluator::identifiers("sin(x) + foo(y) + z (w)") == Ids{"x", "y", "w"}));
        // normalize() runs first, as in evaluate(): √x is sqrt(x), π is pi
        CHECK(ExpressionEvaluator::identifiers("√x + 2π") == Ids{"x"});
        CHECK((ExpressionEvaluator::identifiers("b + a + b") == Ids{"b", "a"}));   // first appearance, once each

        // the scan may only report names the evaluator cannot resolve itself: supplying them as
        // variables must not change the result
        const auto sameWithoutVariables = [](const char* expr) {
            VariableMap vars;
            for (const auto& id : ExpressionEvaluator::identifiers(expr)) vars[id] = 0.7;
            try { return near(ExpressionEvaluator::evaluate(expr, vars), ExpressionEvaluator::evaluate(expr), 1e-12); }
            catch (const std::exception&) { return false; }
        };
        for (const char* expr : {"550*nm", "2e3", "e*pi", "sin(30)", "2*π", "1.5e-3*mm", "0x1p3*cm"})
            CHECK(sameWithoutVariables(expr));
        // and an expression that reports a variable cannot be evaluated without it
        const auto errorOf = [](const char* expr) {
            try { ExpressionEvaluator::evaluate(expr); } catch (const std::exception& e) { return std::string(e.what()); }
            return std::string();
        };
        for (const char* expr : {"x*nm", "2n", "sin(y)+z", "foo(y)", "a+b"})
            CHECK(!ExpressionEvaluator::identifiers(expr).empty() && !errorOf(expr).empty());
        CHECK(errorOf("x*nm") == "Unknown variable 'x'");           // the unit suffix is not the missing name
        CHECK(errorOf("z (2)") == "Unknown function 'z'");         // a call is a call even with a space
        CHECK(errorOf("2n") == "Unexpected character 'n'");        // what the scan reports for "2n"

        // SolverEngine::substitute shares the tokenizer
        const std::map<std::string, std::string> shown{{"n", "1.5"}, {"x", "2"}};
        CHECK(SolverEngine::substitute("2n*sin(x)", shown) == "21.5*sin(2)");     // "2n" is 2 then n
        CHECK(SolverEngine::substitute("3e8*x + nm", shown) == "3e8*2 + nm");      // 3e8 is one number, nm stays
        CHECK(SolverEngine::substitute("x (y)", shown) == "x (y)");                // a call is left alone
    }

    // ---------- parsers: nesting cap (deep input used to overflow the stack and kill the process) ----------
    {
        const auto repeat = [](std::size_t n, const std::string& unit, const std::string& core, const std::string& tail) {
            std::string text;
            text.reserve(n * (unit.size() + tail.size()) + core.size());
            for (std::size_t i = 0; i < n; ++i) text += unit;
            text += core;
            for (std::size_t i = 0; i < n; ++i) text += tail;
            return text;
        };
        // true when fn() reports the nesting cap, with the limit in the message
        const auto depthError = [](const char* what, auto&& fn) {
            try { fn(); } catch (const std::runtime_error& e) {
                return std::string(e.what()) == std::string(what) + " is nested too deeply (limit " +
                                             std::to_string(kMaxParseDepth) + ")";
            }
            return false;
        };
        const std::size_t huge = 100000;                       // the input that used to segfault
        CHECK(depthError("Expression", [&] { ExpressionEvaluator::evaluate(repeat(huge, "(", "1", ")")); }));
        CHECK(depthError("Expression", [&] { ExpressionEvaluator::evaluate(repeat(huge, "sin(", "0", ")")); }));
        CHECK(depthError("Expression", [&] { ExpressionEvaluator::evaluate(repeat(huge, "-", "1", "")); }));
        CHECK(depthError("Expression", [&] { ExpressionEvaluator::evaluate(repeat(huge, "2^", "2", "")); }));
        CHECK(depthError("Expression", [&] {
            ExpressionEvaluator::evaluateWithDerivatives(repeat(huge, "sin(", "x", ")"), {{"x", 0.5}}, "x");
        }));
        // the cap itself: one call plus kMaxParseDepth - 1 parentheses is the deepest accepted input
        CHECK(near(ExpressionEvaluator::evaluate(repeat(kMaxParseDepth - 1, "(", "1", ")")), 1.0, 1e-12));
        CHECK(depthError("Expression", [&] { ExpressionEvaluator::evaluate(repeat(kMaxParseDepth, "(", "1", ")")); }));
        CHECK(near(ExpressionEvaluator::evaluate("2*(3+4)^2"), 98));   // ordinary expressions are unaffected

        CHECK(depthError("LaTeX", [&] { EquationText::latexToExpression(repeat(huge, "{", "x", "}")); }));
        CHECK(depthError("LaTeX", [&] { EquationText::latexToExpression(repeat(huge, "\\frac{1}{", "x", "}")); }));
        CHECK(depthError("LaTeX", [&] { EquationText::latexToExpression(repeat(huge, "\\sin(", "x", ")")); }));   // sub-parser path
        CHECK(EquationText::latexToExpression(repeat(kMaxParseDepth - 1, "{", "x", "}")) ==
              repeat(kMaxParseDepth - 1, "(", "x", ")"));
        CHECK(depthError("LaTeX", [&] { EquationText::latexToExpression(repeat(kMaxParseDepth, "{", "x", "}")); }));

        CHECK(depthError("Expression", [&] { EquationText::expressionToLatex(repeat(huge, "(", "x", ")")); }));
        CHECK(depthError("Expression", [&] { EquationText::expressionToLatex(repeat(huge, "-", "x", "")); }));
        CHECK(depthError("Expression", [&] { EquationText::expressionToLatex(repeat(huge, "x^", "2", "")); }));
        CHECK(EquationText::expressionToLatex(repeat(kMaxParseDepth - 1, "(", "x", ")")) ==
              repeat(kMaxParseDepth - 1, "\\left(", "x", "\\right)"));
        CHECK(depthError("Expression", [&] { EquationText::expressionToLatex(repeat(kMaxParseDepth, "(", "x", ")")); }));
        CHECK(EquationText::expressionToLatex("n1*sin(theta1)") == "n_{1} \\sin\\left(\\theta_{1}\\right)");
    }

    // ---------- formula engine ----------
    FakeConstants constants;
    FormulaEngine engine(std::make_unique<FakeFormulas>(), FakeVariables{}, constants);
    CHECK(engine.formulas().size() == 8);
    CHECK(engine.findById("snell")->variables.size() == 4);
    CHECK(engine.findById("speed")->findVariable("c") != nullptr);
    CHECK(engine.findById("speed")->findVariable("epsilon0")->defaultValue == "8.8541878128e-12");
    bool badReported = false, ghostReported = false;
    for (const auto& w : engine.warnings()) {
        badReported |= w.find("'bad'") != std::string::npos;
        ghostReported |= w.find("ghostvar") != std::string::npos;
    }
    CHECK(badReported);      // syntax error in an equation is reported
    CHECK(ghostReported);    // variable missing from the dictionary is reported

    // The two are reported together but are not the same problem, and only one of them stops a
    // formula working: 'bad' does not parse, 'ghostvar' merely has no row in the dictionary and gets
    // a variable created for it. Start-up used to show both in one modal dialog, so a contributor
    // who mistyped an id saw a warning box on every launch.
    CHECK(engine.hasBrokenFormulas());                            // 'bad' is here...
    {
        // The same eight formulas without the unparseable one: only 'ghostvar' remains, so there is
        // a warning but nothing broken, which is the case that used to raise the dialog.
        struct NoBadFormulas : IFormulaRepository {
            std::vector<Formula> loadAll() const override {
                std::vector<Formula> all = FakeFormulas{}.loadAll();
                std::erase_if(all, [](const Formula& f) { return f.id == "bad"; });
                return all;
            }
        };
        FormulaEngine clean(std::make_unique<NoBadFormulas>(), FakeVariables{}, constants);
        CHECK(!clean.hasBrokenFormulas());                        // ...and nothing else is
        CHECK(!clean.warnings().empty());                         // the ghost is still reported
    }

    // ---------- solver ----------
    SolverEngine solver(constants.loadAll());
    const Formula& snell = *engine.findById("snell");
    CHECK(solver.isValidInputValue("2+3"));
    CHECK(solver.isValidInputValue("550*nm"));
    CHECK(solver.isValidInputValue("30°", "deg"));
    CHECK(!solver.isValidInputValue(""));
    CHECK(!solver.isValidInputValue("not a value"));
    CHECK(!solver.isValidInputValue("1/0"));

    auto r = solver.solve(snell, {{"na","1"},{"thetaa","30"},{"nb","1.5"},{"thetab",""}});
    CHECK(r.ok && near(r.value, 19.4712, 1e-3) && r.unit == "deg");
    CHECK(r.steps.size() >= 6);

    // The graph samples both sides in SI while returning x in the selected display unit.
    {
        const double rootDeg = std::asin(0.5 / 1.5) * 180.0 / std::numbers::pi;
        const auto graph = solver.sampleEquation(snell,
            {{"na","1"},{"thetaa","30"},{"nb","1.5"},{"thetab",""}}, {},
            {0.0, rootDeg, 90.0});
        CHECK(graph.ok && graph.unknownId == "thetab" && graph.unit == "deg" && graph.samples.size() == 3);
        CHECK(near(graph.samples[0].left, 0.5) && near(graph.samples[0].right, 0.0));
        CHECK(near(graph.samples[1].left, graph.samples[1].right, 1e-10));
        CHECK(near(graph.samples[2].right, 1.5));

        const double rootRad = std::asin(0.5 / 1.5);
        const auto graphRad = solver.sampleEquation(snell,
            {{"na","1"},{"thetaa","pi/6"},{"nb","1.5"},{"thetab",""}},
            {{"thetaa","rad"},{"thetab","rad"}}, {0.0, rootRad, std::numbers::pi / 2.0});
        CHECK(graphRad.ok && graphRad.unit == "rad" && near(graphRad.samples[1].x, rootRad));
        CHECK(near(graphRad.samples[1].left, graphRad.samples[1].right, 1e-10));
        CHECK(!solver.sampleEquation(snell,
            {{"na","1"},{"thetaa","30"},{"nb","1.5"},{"thetab",""}},
            {{"thetab","m"}}, {0.0, 1.0}).ok);
        CHECK(!solver.sampleEquation(snell,
            {{"na","1"},{"thetaa",""},{"nb","1.5"},{"thetab",""}}, {},
            {0.0, 1.0}).ok);

        Formula partial;
        partial.id = partial.name = "partial";
        partial.equation = "sqrt(y)=x";
        Variable y; y.id = y.display = y.name = "y";
        Variable x; x.id = x.display = x.name = "x";
        partial.variables = {y, x};
        const auto partialGraph = solver.sampleEquation(partial, {{"y",""},{"x","2"}}, {}, {-1.0, 0.0, 4.0});
        CHECK(partialGraph.ok && std::isnan(partialGraph.samples[0].left));
        CHECK(near(partialGraph.samples[0].right, 2.0) && near(partialGraph.samples[2].left, 2.0));
    }
    auto nb = solver.solve(snell, {{"na","1"},{"thetaa","30"},{"nb",""},{"thetab","19.4712"}});
    CHECK(nb.ok && near(nb.value, 1.5, 1e-3));
    auto na = solver.solve(snell, {{"na",""},{"thetaa","30"},{"nb","1.5"},{"thetab","19.4712"}});
    CHECK(na.ok && near(na.value, 1.0, 1e-3));
    auto ta = solver.solve(snell, {{"na","1"},{"thetaa",""},{"nb","1.5"},{"thetab","19.4712"}});
    CHECK(ta.ok && near(ta.value, 30.0, 1e-3));
    CHECK(!solver.solve(snell, {{"na","1.5"},{"thetaa","60"},{"nb","1"},{"thetab",""}}).ok);   // TIR
    CHECK(solver.solve(snell, {{"na","1"},{"thetaa","30°"},{"nb","1.5"},{"thetab",""}}).ok);   // ° is allowed
    // evaluateSides drives the Formula Solver graph: the solved angle balances both sides
    // (evaluated in SI), and the sides cross there - below the root LHS < RHS is false here
    // because the swept side is the right-hand one.
    double lhs = 0.0, rhs = 0.0;
    const std::map<std::string, std::string> snellKnowns{{"na", "1"}, {"thetaa", "30"}, {"nb", "1.5"}};
    CHECK(solver.evaluateSides(snell, snellKnowns, {}, "thetab", r.value, lhs, rhs));
    CHECK(near(lhs, rhs, 1e-3));
    CHECK(solver.evaluateSides(snell, snellKnowns, {}, "thetab", 10.0, lhs, rhs) && lhs > rhs);
    CHECK(solver.evaluateSides(snell, snellKnowns, {}, "thetab", 30.0, lhs, rhs) && lhs < rhs);
    CHECK(solver.evaluateSides(snell, snellKnowns, {{"thetab", "rad"}}, "thetab", r.value * 3.141592653589793 / 180.0, lhs, rhs)
          && near(lhs, rhs, 1e-3));                     // swept in the selected display unit
    CHECK(!solver.evaluateSides(snell, {{"na", "1"}, {"thetaa", "30"}}, {}, "thetab", 10.0, lhs, rhs));  // missing known
    CHECK(!solver.evaluateSides(snell, snellKnowns, {}, "thetab", std::numeric_limits<double>::quiet_NaN(), lhs, rhs));
    CHECK(!solver.evaluateSides(snell, snellKnowns, {}, "nosuch", 10.0, lhs, rhs));

    auto crit = solver.solve(*engine.findById("crit"), {{"thetac",""},{"na","1.5"},{"nb","1"}});
    CHECK(crit.ok && near(crit.value, 41.8103, 1e-3));
    CHECK(crit.otherSolutions.empty());                     // 138.19° (= 180° - θc) is not shown

    auto fr = solver.solve(*engine.findById("fringe"),                       // direct substitution + units
                           {{"deltaY",""},{"lambda","550*nm"},{"R","2"},{"d","0.5*mm"}});
    CHECK(fr.ok && near(fr.value, 0.0022, 1e-9));
    // Expressions such as 550*nm evaluate to metres; a plain value is already in the field's unit.
    const auto frInMetres = solver.solve(*engine.findById("fringe"),
                                        {{"deltaY",""},{"lambda","0.00000055"},{"R","2"},{"d","0.0005"}});
    CHECK(frInMetres.ok && fr.ok && near(frInMetres.value, fr.value, 1e-12));

    const Formula& lens = *engine.findById("lens");
    auto sp = solver.solve(lens, {{"s","30"},{"sp",""},{"f","10"}});
    CHECK(sp.ok && near(sp.value, 15.0, 1e-6));
    auto f = solver.solve(lens, {{"s","30"},{"sp","15"},{"f",""}});
    CHECK(f.ok && near(f.value, 10.0, 1e-6));
    CHECK(!solver.solve(lens, {{"s","10"},{"sp",""},{"f","10"}}).ok);        // a pole is NOT a root

    auto malus = solver.solve(*engine.findById("malus"), {{"I",""},{"Imax","100"},{"phi","60"}});
    CHECK(malus.ok && near(malus.value, 25.0, 1e-6));                        // phi in degrees via override

    // constants typed inside a field
    auto spd = solver.solve(*engine.findById("speed"), {{"c",""},{"epsilon0","ε₀"},{"mu0","μ₀"}});
    CHECK(spd.ok && near(spd.value / 299792458.0, 1.0, 1e-6));

    // wrong number of unknowns / bad text
    CHECK(!solver.solve(snell, {{"na","1"},{"thetaa","30"},{"nb","1.5"},{"thetab","10"}}).ok);
    CHECK(!solver.solve(snell, {{"na",""},{"thetaa",""},{"nb","1.5"},{"thetab","10"}}).ok);
    CHECK(!solver.solve(snell, {{"na","abc"},{"thetaa","30"},{"nb","1.5"},{"thetab",""}}).ok);

    // ---------- solver display units: inputs, outputs and the steps all use the same conversion ----------
    {
        // Direct substitution: the same fringe spacing written in four display units. Before unit
        // selection only the `550*nm` expression above worked; the unit chip itself converted nothing.
        const auto frMm = solver.solve(*engine.findById("fringe"),
            {{"deltaY",""},{"lambda","550"},{"R","200"},{"d","0.5"}},
            {{"deltaY","mm"},{"lambda","nm"},{"R","cm"},{"d","mm"}});
        CHECK(frMm.ok && near(frMm.value, 2.2, 1e-9) && frMm.unit == "mm");
        CHECK(frMm.answerLatex.find("\\text{mm}") != std::string::npos);
        CHECK(frMm.steps.size() > 1 && frMm.steps[1].find("550 nm = ") != std::string::npos);

        // Numerical root finding works in SI too, then scales the root back to the selected unit.
        const auto spCm = solver.solve(lens, {{"s","30"},{"sp",""},{"f","10"}},
                                       {{"s","cm"},{"sp","cm"},{"f","cm"}});
        CHECK(spCm.ok && near(spCm.value, 15.0, 1e-6) && spCm.unit == "cm");
        const auto fCm = solver.solve(lens, {{"s","30"},{"sp","15"},{"f",""}},
                                      {{"s","cm"},{"sp","cm"},{"f","cm"}});
        CHECK(fCm.ok && near(fCm.value, 10.0, 1e-6));

        // The search domain belongs to the declared quantity, not to its display unit. Snell's law
        // still searches angles when the answer is shown in radians and still drops the obtuse mirror.
        const auto snellRad = solver.solve(snell,
            {{"na","1"},{"thetaa","30"},{"nb","1.5"},{"thetab",""}}, {{"thetab","rad"}});
        CHECK(snellRad.ok && near(snellRad.value, std::asin(0.5 / 1.5), 1e-6) && snellRad.unit == "rad");
        CHECK(snellRad.otherSolutions.empty());
        const auto snellDeg = solver.solve(snell,
            {{"na","1"},{"thetaa","pi/6"},{"nb","1.5"},{"thetab",""}}, {{"thetaa","rad"},{"thetab","deg"}});
        CHECK(snellDeg.ok && near(snellDeg.value, 19.4712, 1e-3));

        // A formula-level degree override can likewise be displayed in radians, and a prefixed
        // compound intensity converts on both the known and unknown sides.
        const auto malusMw = solver.solve(*engine.findById("malus"),
            {{"I",""},{"Imax","100"},{"phi","pi/3"}},
            {{"I","mW/m2"},{"Imax","mW/m2"},{"phi","rad"}});
        CHECK(malusMw.ok && near(malusMw.value, 25.0, 1e-6) && malusMw.unit == "mW/m2");

        // D stays out of the general unit table because it can mean debye. For the variable that
        // declares optical power in D, and only there, the solver's optics context makes it a dioptre.
        Formula power;
        power.id = power.name = "power";
        power.equation = "P=1/f_lens";
        Variable p; p.id = p.display = p.name = "P"; p.unit = "D";
        Variable focal; focal.id = focal.display = focal.name = "f_lens"; focal.unit = "m";
        power.variables = {p, focal};
        const auto dioptres = solver.solve(power, {{"P",""},{"f_lens","0.4"}});
        CHECK(dioptres.ok && near(dioptres.value, 2.5, 1e-9) && dioptres.unit == "D");
        const auto inverseCm = solver.solve(power, {{"P",""},{"f_lens","0.4"}}, {{"P","1/cm"}});
        CHECK(inverseCm.ok && near(inverseCm.value, 0.025, 1e-9));
        const auto focalCm = solver.solve(power, {{"P","0.025"},{"f_lens",""}},
                                          {{"P","1/cm"},{"f_lens","cm"}});
        CHECK(focalCm.ok && near(focalCm.value, 40.0, 1e-6));
        CHECK(focalCm.steps.size() > 1 && focalCm.steps[1].find("0.025 1/cm = 2.5 1/m") != std::string::npos);

        Formula grating;
        grating.id = grating.name = "grating";
        grating.equation = "d=1/N";
        Variable separation; separation.id = separation.display = separation.name = "d"; separation.unit = "m";
        Variable density; density.id = density.display = density.name = "N"; density.unit = "1/m";
        grating.variables = {separation, density};
        const auto spacingUm = solver.solve(grating, {{"d",""},{"N","600"}},
                                            {{"d","µm"},{"N","1/mm"}});
        CHECK(spacingUm.ok && near(spacingUm.value, 1.0 / 0.6, 1e-6));
        const auto wrongContext = solver.solve(grating, {{"d",""},{"N","2.5"}}, {{"N","D"}});
        CHECK(!wrongContext.ok && wrongContext.error == "Invalid unit 'D' for N");

        // A recognized unit from another dimension is just as invalid as an unknown spelling: the
        // public API must not turn a caller mistake into a numerically plausible answer.
        const auto wrongDimension = solver.solve(lens, {{"s","30"},{"sp",""},{"f","10"}}, {{"s","s"}});
        CHECK(!wrongDimension.ok && !wrongDimension.physical && wrongDimension.error == "Invalid unit 's' for s");
        const auto badOutputUnit = solver.solve(lens, {{"s","30"},{"sp",""},{"f","10"}}, {{"sp","furlong"}});
        CHECK(!badOutputUnit.ok && badOutputUnit.error == "Invalid unit 'furlong' for sp");
    }

    // ---------- physics calculator ----------
    namespace PC = PhysicsCalculator;
    auto ref = PC::refraction(1.0, 1.5, 30);
    CHECK(!ref.totalInternalReflection && near(ref.refractedDeg, 19.4712, 1e-3) && near(ref.reflectedDeg, 30));
    CHECK(PC::refraction(1.5, 1.0, 60).totalInternalReflection);
    CHECK(!PC::refraction(0.0, 1.0, 30).valid);
    CHECK(near(*PC::criticalAngleDeg(1.5, 1.0), 41.8103, 1e-3));
    CHECK(!PC::criticalAngleDeg(1.0, 1.5).has_value());
    CHECK(!PC::refractiveIndex(3e8, 0).has_value());

    auto img = PC::imageFormation(30, 10);
    CHECK(near(img.imageDistance, 15) && near(img.magnification, -0.5) && img.real && !img.upright);
    auto vir = PC::imageFormation(5, 10);
    CHECK(!vir.real && vir.upright && vir.magnification > 1);
    CHECK(PC::imageFormation(10, 10).atInfinity);
    CHECK(!PC::imageFormation(20, 0).valid);
    CHECK(!PC::imageFormation(20, -10).real);

    CHECK(near(PC::fringeSpacing(500e-9, 2.0, 0.5e-3), 2e-3, 1e-9));
    CHECK(near(PC::fringePosition(3, 500e-9, 2.0, 0.5e-3), 6e-3, 1e-9));
    CHECK(near(PC::relativeIntensity(0, 500e-9, 2.0, 0.5e-3), 1.0));
    CHECK(near(PC::relativeIntensity(1e-3, 500e-9, 2.0, 0.5e-3), 0.0, 1e-9));
    CHECK(PC::fringeSpacing(500e-9, 2.0, 0.0) == 0.0);

    // ---------- degree mode ----------
    using D = AngleUnit;
    CHECK(ExpressionEvaluator::evaluate("sin(30)", {}, D::Degrees) > 0.4999999 &&
          ExpressionEvaluator::evaluate("sin(30)", {}, D::Degrees) < 0.5000001);
    CHECK(ExpressionEvaluator::evaluate("sin(180)", {}, D::Degrees) == 0.0);       // exact, not 1.2e-16
    CHECK(ExpressionEvaluator::evaluate("cos(90)", {}, D::Degrees) == 0.0);
    CHECK(ExpressionEvaluator::evaluate("cos(360)", {}, D::Degrees) == 1.0);
    CHECK(near(ExpressionEvaluator::evaluate("asin(0.5)", {}, D::Degrees), 30.0, 1e-9));
    CHECK(near(ExpressionEvaluator::evaluate("atan(1)", {}, D::Degrees), 45.0, 1e-9));

    // ---------- function domain guards: a pole, an argument outside the domain or an overflow throws ----------
    {
        const auto errorOf = [](const char* expr, AngleUnit unit = D::Radians, const VariableMap& vars = {}) {
            try { ExpressionEvaluator::evaluate(expr, vars, unit); } catch (const std::exception& e) { return std::string(e.what()); }
            return std::string();
        };
        // tan(90°) used to answer NaN; every odd multiple of 90° is the same pole
        CHECK(errorOf("tan(90)", D::Degrees) == "tan is undefined (division by zero)");
        CHECK(errorOf("tan(-90)", D::Degrees) == "tan is undefined (division by zero)");
        CHECK(errorOf("tan(270)", D::Degrees) == "tan is undefined (division by zero)");
        CHECK(errorOf("tan(450)", D::Degrees) == "tan is undefined (division by zero)");
        CHECK(ExpressionEvaluator::evaluate("tan(0)", {}, D::Degrees) == 0.0);
        CHECK(ExpressionEvaluator::evaluate("tan(180)", {}, D::Degrees) == 0.0);
        CHECK(near(ExpressionEvaluator::evaluate("tan(45)", {}, D::Degrees), 1.0, 1e-12));
        // cot in degrees is cos/sin: 0 at 90° (it used to be 1/tan(90°) = NaN), undefined at 0° and 180°
        CHECK(ExpressionEvaluator::evaluate("cot(90)", {}, D::Degrees) == 0.0);
        CHECK(ExpressionEvaluator::evaluate("cot(270)", {}, D::Degrees) == 0.0);
        CHECK(near(ExpressionEvaluator::evaluate("cot(45)", {}, D::Degrees), 1.0, 1e-12));
        CHECK(near(ExpressionEvaluator::evaluate("cot(135)", {}, D::Degrees), -1.0, 1e-12));
        CHECK(errorOf("cot(0)", D::Degrees) == "cot is undefined (division by zero)");
        CHECK(errorOf("cot(180)", D::Degrees) == "cot is undefined (division by zero)");
        CHECK(errorOf("cot(0)") == "cot is undefined (division by zero)");
        // no function hands back a NaN or an infinity
        const VariableMap infinite{{"x", std::numeric_limits<double>::infinity()}};
        const VariableMap notANumber{{"x", std::numeric_limits<double>::quiet_NaN()}};
        for (const char* fn : {"sin", "cos", "tan", "floor", "ceil", "round"}) {
            const std::string name = fn;
            CHECK(errorOf((name + "(x)").c_str(), D::Radians, infinite) == name + " is not finite for this argument");
            CHECK(errorOf((name + "(x)").c_str(), D::Degrees, notANumber) == name + " is not finite for this argument");
        }
        CHECK(errorOf("exp(1000)") == "exp is not finite for this argument");
        CHECK(errorOf("cosh(1000)") == "cosh is not finite for this argument");
        CHECK(errorOf("sqrt(-1)") == "sqrt requires a non-negative argument, got -1.000000");
        CHECK(errorOf("asin(2)") == "asin requires argument in [-1, 1], got 2.000000");
        // a numeric literal that overflows double is rejected, not read back as infinity
        CHECK(errorOf("1e999") == "Number is too large");
        CHECK(errorOf("2 + 1e999") == "Number is too large");
        // log names itself in its own domain error (it used to say "ln")
        CHECK(errorOf("log(0)").rfind("log requires a positive argument", 0) == 0);
        CHECK(errorOf("ln(0)").rfind("ln requires a positive argument", 0) == 0);
        // a finite argument still works, and the guard does not change ordinary results
        CHECK(near(ExpressionEvaluator::evaluate("exp(1)"), std::exp(1.0), 1e-12));
        CHECK(near(ExpressionEvaluator::evaluate("floor(-1.5)"), -2.0, 1e-12));
        CHECK(near(ExpressionEvaluator::evaluate("cot(1)"), 1.0 / std::tan(1.0), 1e-12));
    }

    // ---------- free math calculator ----------
    MathCalculator calc(3);
    CHECK(calc.evaluate("1+1+1+2-4/24").result == "4.833333333");
    CHECK(calc.evaluate("0.1+0.2").result == "0.3");
    CHECK(calc.evaluate("sqrt(abs(-16))+cos(0)").result == "5");
    CHECK(calc.evaluate("2*pi").result == "6.283185307");
    CHECK(calc.evaluate("e").result == "2.718281828");
    CHECK(calc.evaluate("sin(30)").result == "0.5");                               // DEG is the default
    calc.setAngleUnit(AngleUnit::Radians);
    CHECK(calc.evaluate("sin(pi/2)").result == "1");
    CHECK(calc.history().size() == 3);                                             // screen limit = 3
    CHECK(calc.history().front().expression == "e");                               // oldest entries dropped
    auto ansEntry = calc.evaluate("Ans*2");
    CHECK(ansEntry.ok && ansEntry.result == "2");                                  // Ans = sin(pi/2) = 1
    CHECK(!calc.evaluate("1/0").ok && !calc.evaluate("sqrt(-1)").ok && !calc.evaluate("2+").ok);
    CHECK(calc.evaluate("sqrt(-1)").error.find("Math error") != std::string::npos);
    CHECK(near(calc.ans(), 2));                                                    // errors do not change Ans
    calc.setHistoryLimit(1);
    CHECK(calc.history().size() == 1);
    calc.clearHistoryEntries();
    CHECK(calc.history().empty() && calc.ans() == 2.0);                                // history clear preserves Ans
    calc.clearHistory();
    CHECK(calc.history().empty() && calc.ans() == 0.0);
    CHECK(MathCalculator::formatResult(-0.0) == "0");
    CHECK(MathCalculator::formatResult(1e20) == "1e+20");

    // ---------- LaTeX formatter ----------
    CHECK(LatexFormatter::number(19.4712) == "19.4712");
    CHECK(LatexFormatter::number(5.5e-7) == "5.5\\times10^{-7}");
    CHECK(LatexFormatter::number(2.99792458e8) == "2.99792\\times10^{8}");
    CHECK(LatexFormatter::unit("deg") == "^{\\circ}");
    CHECK(LatexFormatter::answer("\\theta_{b}", 19.4712, "deg") == "\\theta_{b}=19.4712^{\\circ}");
    CHECK(LatexFormatter::answer("\\Delta y", 0.0022, "m") == "\\Delta y=0.0022\\,\\text{m}");

    // ---------- formula manager: search, chapters, paging ----------
    struct F2 : IFormulaRepository {
        std::vector<Formula> loadAll() const override {
            auto mk = [](const char* id, const char* name, const char* ch) {
                Formula f; f.id = id; f.name = name; f.equation = "a=b"; f.chapter = ch; return f; };
            return { mk("thin_lens", "Thin lens equation", "lenses"), mk("snell_law", "Snell's Law", "light"),
                     mk("malus_law", "Malus Law", "pol"), mk("critical_angle", "Critical angle", "tir"),
                     mk("mirror_equation", "Mirror equation", "lenses"), mk("zzz", "Mystery", "unknown_chapter"),
                     mk("refractive_index", "Refractive index", "light") };
        }
    };
    struct V2 : IVariableRepository { std::vector<Variable> loadAll() const override { return { Variable{"a","a","a","","","",""}, Variable{"b","b","b","","","",""} }; } };
    FormulaEngine engine2(std::make_unique<F2>(), V2{}, constants);
    FormulaManager manager(engine2, {{"tir", "TIR", 3}, {"light", "Light", 1}, {"pol", "Polarization", 2}, {"lenses", "Lenses", 4}});

    CHECK(manager.chapters().front().id == "light" && manager.chapters().back().id == "lenses");   // sorted by order
    auto all = manager.search("");
    CHECK(all.size() == 7);
    CHECK(all[0]->chapter == "light" && all[1]->chapter == "light");               // chapter order first ...
    CHECK(all[0]->id == "refractive_index" && all[1]->id == "snell_law");          // ... then by name
    CHECK(all.back()->id == "zzz");                                                // unknown chapter last
    CHECK(manager.search("LENS").size() == 1);                                     // case-insensitive, name
    CHECK(manager.search("snell").size() == 1 && manager.search("SNELL_LAW").size() == 1);   // id, underscores
    CHECK(manager.search("critical angle").size() == 1 && manager.search("angle critical").size() == 1);
    CHECK(manager.search("equation").size() == 2);
    CHECK(manager.search("nothing here").empty());
    CHECK(manager.search("", "lenses").size() == 2 && manager.search("mirror", "light").empty());
    CHECK(manager.countByChapter("").at("light") == 2);
    CHECK(manager.chapterTitle("tir") == "TIR" && manager.chapterTitle("zzz") == "zzz");

    // ---- searching in Arabic
    // The name and id search indexes are English, so a student reading the application in Arabic
    // could not find a formula by the name shown on screen. The manager takes the Arabic names as
    // aliases; without them `search("رقم أبيه")` returns nothing, which is exactly the complaint
    // "the formula is there but I cannot find it".
    CHECK(manager.search("أبيه").empty());                     // no aliases: Arabic finds nothing
    manager.setSearchAliases({{"thin_lens", "معادلة العدسة الرقيقة"}, {"snell_law", "قانون سنل"}});
    CHECK(manager.search("سنل").size() == 1 && manager.search("سنل")[0]->id == "snell_law");
    CHECK(manager.search("العدسة").size() == 1 && manager.search("العدسة")[0]->id == "thin_lens");
    CHECK(manager.search("قانون سنل").size() == 1);            // the whole phrase, as typed
    CHECK(manager.search("snell").size() == 1);                // English still works
    CHECK(manager.search("").size() == 7);                     // an empty query still returns everything
    CHECK(manager.search("معادلة", "tir").empty());            // the chapter filter still applies
    // The optional marks are optional: «أبيه» and «ابيه» are the same word to a reader, and the
    // two alefs have to be the same letter to the search box.
    manager.setSearchAliases({{"thin_lens", "رقم أبيه"}});   // reuses a formula this fixture has
    CHECK(manager.search("أبيه").size() == 1);
    CHECK(manager.search("ابيه").size() == 1);
    CHECK(manager.search("ابيه")[0]->id == "thin_lens");
    CHECK(manager.search("أبيه")[0]->id == "thin_lens");

    auto p0 = FormulaManager::paginate(all, 0, 3);
    CHECK(p0.items.size() == 3 && p0.pageCount == 3 && p0.pageIndex == 0 && p0.total == 7);
    auto p2 = FormulaManager::paginate(all, 2, 3);
    CHECK(p2.items.size() == 1);                                                   // last page is shorter
    CHECK(FormulaManager::paginate(all, 99, 3).pageIndex == 2);                    // clamped
    CHECK(FormulaManager::paginate(all, -4, 3).pageIndex == 0);
    CHECK(FormulaManager::paginate({}, 0, 5).pageCount == 1);                      // empty result
    CHECK(FormulaManager::paginate(all, 0, 0).items.size() == 1);                  // page size >= 1

    // ====================================================================== Figma design numbers
    namespace ER = ExperimentReports;
    auto hasLine = [](const LcdRegister& r, const std::string& text) {
        for (const auto& l : r.lines) if (l == text) return true;
        for (const auto& l : r.extraLines) if (l == text) return true;
        return false;
    };
    auto hasText = [](const LcdRegister& r, const std::string& text) {
        for (const auto& l : r.lines) if (l.find(text) != std::string::npos) return true;
        for (const auto& l : r.extraLines) if (l.find(text) != std::string::npos) return true;
        return false;
    };
    // --- number formatting
    CHECK(NumberFormat::fixed(48.59037789) == "48.5904" && NumberFormat::fixed(-0.00000001) == "0.0000");
    CHECK(NumberFormat::signedFixed(15) == "+15.0000" && NumberFormat::signedFixed(-0.5) == "-0.5000");
    CHECK(NumberFormat::scientific(5.32e-7) == "5.320 × 10⁻⁷" && NumberFormat::scientific(2.5e-4) == "2.500 × 10⁻⁴");
    CHECK(NumberFormat::scientific(9.99996e-5) == "1.000 × 10⁻⁴");
    // non-finite values never reach an int cast, and denormals keep a real mantissa
    const double infinity = std::numeric_limits<double>::infinity(), notANumber = std::numeric_limits<double>::quiet_NaN();
    CHECK(NumberFormat::scientific(infinity) == "inf" && NumberFormat::scientific(-infinity) == "-inf" && NumberFormat::scientific(notANumber) == NumberFormat::fixed(notANumber, 3));
    CHECK(NumberFormat::scientificCompact(infinity) == "inf" && NumberFormat::scientificCompact(-infinity) == "-inf" && NumberFormat::scientificCompact(notANumber) == NumberFormat::general(notANumber, 6));
    CHECK(NumberFormat::scientific(0.0) == "0.000" && NumberFormat::scientificCompact(0.0) == "0");
    CHECK(NumberFormat::superscriptInt(std::numeric_limits<int>::min()) == "⁻²¹⁴⁷⁴⁸³⁶⁴⁸" && NumberFormat::superscriptInt(std::numeric_limits<int>::max()) == "²¹⁴⁷⁴⁸³⁶⁴⁷");
    CHECK(NumberFormat::scientific(4.9406564584124654e-324) == "4.941 × 10⁻³²⁴" && NumberFormat::scientific(1.7976931348623157e308) == "1.798 × 10³⁰⁸");
    CHECK(NumberFormat::scientific(-1.23456e-7) == "-1.235 × 10⁻⁷" && NumberFormat::scientific(123456.0) == "1.235 × 10⁵" && NumberFormat::scientificCompact(-1.23456e-7) == "-1.23456×10⁻⁷");
    CHECK(NumberFormat::scientific(1e-300) == "1.000 × 10⁻³⁰⁰" && NumberFormat::scientific(2.5e-310) == "2.500 × 10⁻³¹⁰" && NumberFormat::scientificCompact(2.5e-310) == "2.5×10⁻³¹⁰");
    CHECK(NumberFormat::general(0.5) == "0.5" && NumberFormat::general(30) == "30");
    // The count is clamped at the boundary rather than trusted, so no call can produce an empty
    // string where a number belongs. A count of 42 is what the 352-byte buffer holds for the
    // largest double (1 + 309 integer digits + 1 point + 42 decimals = 352); 43 would overflow it.
    {
        const double largest = std::numeric_limits<double>::max();
        CHECK(NumberFormat::fixed(largest, 100000).size() == 352);        // clamped, not empty
        CHECK(NumberFormat::fixed(largest, 42).size() == 352);
        CHECK(NumberFormat::fixed(largest, 17).size() == 327);
        CHECK(!NumberFormat::fixed(0.5, 100000).empty());                 // ordinary values clamp too
        CHECK(NumberFormat::general(largest, 100000).size() == 23);       // 17 significant digits
        CHECK(NumberFormat::fixed(1.23456789, -1) == "1.234568");         // printf's default precision
    }
    // Locale independence. printf-style formatting honours LC_NUMERIC, so under a comma-decimal
    // locale it writes "1,50" - and a comma is the CSV field separator, so every exported number
    // would split into two cells. These all go through std::to_chars, which is specified to be
    // independent of the global locale; a regression to printf would still pass in the "C" locale
    // CI runs in, so what is pinned here is the absence of a thousands separator and the decimal
    // point being a dot, on values where a grouping locale would show both.
    {
        const std::string fixedLarge = NumberFormat::fixed(1234567.5, 2);
        const std::string generalLarge = NumberFormat::general(1234567.5, 10);
        const std::string latexLarge = LatexFormatter::number(1234567.5);
        CHECK(fixedLarge == "1234567.50" && generalLarge == "1234567.5");
        CHECK(latexLarge == "1.23457\\times10^{6}");   // six significant digits, as the stream had
        for (const std::string& text : {fixedLarge, generalLarge, latexLarge, NumberFormat::fixed(0.5), NumberFormat::general(0.5)})
            CHECK(text.find(',') == std::string::npos && text.find('\'') == std::string::npos);
    }

    // --- unit conversion (Units::toSI)
    {
        const double pi = std::numbers::pi;
        // what the formula database and the reports actually contain
        CHECK(Units::toSI("").value_or(-1) == 1.0);                     // dimensionless
        CHECK(Units::toSI("  ").value_or(-1) == 1.0);                   // whitespace only is dimensionless too
        CHECK(Units::toSI("m").value_or(-1) == 1.0 && Units::toSI("s").value_or(-1) == 1.0);
        CHECK(Units::toSI("T").value_or(-1) == 1.0 && Units::toSI("C").value_or(-1) == 1.0);
        CHECK(Units::toSI("Hz").value_or(-1) == 1.0 && Units::toSI("W/m²").value_or(-1) == 1.0);
        CHECK(Units::toSI("rad").value_or(-1) == 1.0 && Units::toSI("integer").value_or(-1) == 1.0);
        CHECK(near(Units::toSI("deg").value_or(-1), pi / 180.0, 1e-15));
        CHECK(near(Units::toSI("°").value_or(-1), pi / 180.0, 1e-15));
        CHECK(Units::toSI(" mm ").value_or(-1) == 1e-3);                 // surrounding whitespace is trimmed
        // prefixes, including the two spellings of the micro sign: U+00B5 (as the labels write it) and
        // U+03BC (what the on-screen keypad inserts). They look identical and must convert identically.
        CHECK(Units::toSI("nm").value_or(-1) == 1e-9 && Units::toSI("mm").value_or(-1) == 1e-3);
        CHECK(Units::toSI("µm").value_or(-1) == 1e-6 && Units::toSI("um").value_or(-1) == 1e-6);
        CHECK(Units::toSI("μm").value_or(-1) == 1e-6);              // GREEK SMALL LETTER MU
        CHECK(Units::toSI("μF").value_or(-1) == 1e-6 && Units::toSI("µF").value_or(-1) == 1e-6);
        CHECK(Units::toSI("kHz").value_or(-1) == 1e3 && Units::toSI("MHz").value_or(-1) == 1e6);
        CHECK(Units::toSI("THz").value_or(-1) == 1e12);             // visible-light frequencies
        CHECK(Units::toSI("mT").value_or(-1) == 1e-3);
        // BUG (dormant, fixed here): the table's mass base is the gram, so the SI unit itself
        // converted to 1000. Nothing shipped reaches it - no mass formula is in the database - but
        // "kg is the SI unit" is worth stating in a test rather than discovering later.
        CHECK(Units::toSI("kg").value_or(-1) == 1.0);
        CHECK(Units::toSI("g").value_or(-1) == 1e-3 && Units::toSI("mg").value_or(-1) == 1e-6);
        // An unknown unit is reported, not guessed. Plain-text "D" stays out of the general table
        // because it can mean debye as well as dioptre; SolverEngine handles it only for variables
        // declared in optical power (see docs/LESSONS.md). With that scoped exception, every unit
        // string the formula database ships now resolves - checked below.
        CHECK(!Units::toSI("furlong").has_value() && !Units::toSI("W/m2/s").has_value());
        CHECK(!Units::toSI("D").has_value());
        // The compounds that are SI already, and the reciprocal length a prefix can attach to. Before
        // this, "1/m" and "1/cm" both fell back to a factor of 1: a power typed 2.5 1/m and the same
        // power typed 0.025 1/cm gave focal lengths of 0.4 m and 40 m - a factor of a hundred, from a
        // spelling the converter did not know.
        CHECK(Units::toSI("1/m").value_or(-1) == 1.0);
        CHECK(Units::toSI("1/cm").value_or(-1) == 100.0);
        CHECK(Units::toSI("1/mm").value_or(-1) == 1000.0);
        // These customary density/concentration units are not SI prefixes: 1 line/cm = 100 lines/m,
        // while 1 mol/L = 1000 mol/m³.
        CHECK(Units::toSI("lines/cm").value_or(-1) == 100.0);
        CHECK(Units::toSI("mol/L").value_or(-1) == 1000.0);
        CHECK(Units::toSI("mol/m3").value_or(-1) == 1.0 && Units::toSI("mol/m³").value_or(-1) == 1.0);
        CHECK(Units::toSI("1/µm").value_or(-1) == 1e6 && Units::toSI("1/μm").value_or(-1) == 1e6);
        CHECK(near(Units::toSI("1/km").value_or(-1), 1e-3, 1e-15));
        CHECK(!Units::toSI("1/").has_value() && !Units::toSI("1/ ").has_value());
        CHECK(!Units::toSI("1/s").has_value() && !Units::toSI("1/kg").has_value());
        CHECK(!Units::toSI("1/1/cm").has_value() && !Units::toSI("1/ cm").has_value());
        std::string nested;
        for (int i = 0; i < 50000; ++i) nested += "1/";
        CHECK(!Units::toSI(nested + "m").has_value());
        CHECK(Units::toSI("m/s").value_or(-1) == 1.0 && Units::toSI("J·s").value_or(-1) == 1.0);
        CHECK(Units::toSI("V/m").value_or(-1) == 1.0 && Units::toSI("F/m").value_or(-1) == 1.0);
        CHECK(Units::toSI("H/m").value_or(-1) == 1.0);
        CHECK(Units::toSI("km/s").value_or(-1) == 1e3);
        CHECK(Units::toSI("pF/m").value_or(-1) == 1e-12);
        CHECK(Units::toSI("µH/m").value_or(-1) == 1e-6);
        CHECK(Units::toSI("kV/m").value_or(-1) == 1e3 && Units::toSI("MV/m").value_or(-1) == 1e6);
        CHECK(Units::toSI("mW/m²").value_or(-1) == 1e-3);
        CHECK(!Units::toSI("k1/m").has_value());                    // prefixes follow 1/, never precede it
        // Every choice offered for a shipped formula quantity belongs to its converter (apart from
        // the deliberately scoped dioptre), and keeps the declared spelling as its first entry.
        for (const char* declared : {"m", "deg", "°", "rad", "D", "1/m", "m/s", "Hz", "T",
                                     "F/m", "H/m", "V/m", "W/m²", "W/m2"}) {
            const auto choices = Units::choicesFor(declared);
            CHECK(choices.size() > 1 && choices.front() == declared);
            for (const std::string& choice : choices)
                CHECK(choice == "D" || Units::toSI(choice).has_value());
        }
        CHECK(Units::choicesFor("").empty() && Units::choicesFor("furlong").empty());
        {
            // The consequence, as one number: the same optical power in two spellings must give the
            // same focal length. This is the check that would have caught the silent fallback.
            const double perMetre = 1.0 / (2.5 * Units::toSI("1/m").value_or(1.0));
            const double perCentimetre = 1.0 / (0.025 * Units::toSI("1/cm").value_or(1.0));
            CHECK(near(perMetre, 0.4, 1e-12) && near(perCentimetre, 0.4, 1e-12));
            CHECK(near(perMetre, perCentimetre, 1e-12));
        }
        {
            // Every unit string data/content.sqlite3 ships: 14 distinct strings across `variables`,
            // `constants` and `formula_unit_overrides`, listed here exactly as the database spells
            // them. An unreadable unit becomes a factor of 1, which is right for SI spellings - so
            // while seven of these quietly fell back to 1, nothing looked wrong. A future row with a
            // spelling the table does not know would fail the same silent way; only this check sees
            // it. "D" is the one deliberate miss, so it is skipped here and pinned as nullopt above.
            const char* shipped[] = {"1/m", "C", "D", "F/m", "H/m", "Hz", "J·s", "T", "V/m", "W/m²", "deg", "m", "m/s", "rad"};
            for (const char* unit : shipped) {
                if (std::strcmp(unit, "D") == 0) continue;
                CHECK(Units::toSI(unit).has_value());
            }
            CHECK(near(Units::toSI("deg").value_or(-1), pi / 180.0, 1e-15));
        }
        // The consequence, as a number: 500 typed in either spelling of the micro sign is 0.5 mm. Before
        // this fix the GREEK SMALL LETTER MU spelling gave 500 m - off by a million - without a word.
        CHECK(near(500.0 * Units::toSI("\u03bcm").value_or(1.0), 5e-4, 1e-18));
        CHECK(near(500.0 * Units::toSI("\u00b5m").value_or(1.0), 5e-4, 1e-18));
    }

    // --- Refraction & TIR (glass crown -> air, 30°)
    {
        auto r = ER::refraction({});
        CHECK(r.valid && !r.paused && r.registers.size() == 2);
        CHECK(r.registers[0].resultValue == "48.5904°" && r.registers[0].resultLabel == "REFRACTION ANGLE · θ₂");
        CHECK(hasLine(r.registers[0], "02  n₁ sin θ₁ = 0.7500") && hasLine(r.registers[0], "03  n₂ sin θ₂ = 0.7500"));
        CHECK(hasLine(r.registers[0], "04  sin θ₂ = 0.7500"));
        CHECK(hasLine(r.registers[0], "05  θ₂ = asin(0.7500)"));
        CHECK(hasLine(r.registers[0], "06  Reflectance R = 0.0552"));
        CHECK(r.registers[1].title == "TIR COMPARISON" && hasLine(r.registers[1], "θc = 41.8103°"));
        CHECK(hasLine(r.registers[1], "θ₁ = 50° > θc") && hasLine(r.registers[1], "sin θ₂ = 1.1491 > 1"));
        CHECK(hasLine(r.registers[1], "STATUS: TOTAL REFLECTION"));
        CHECK(r.headline == "θ₂ = 48.5904°" && r.notices[0].title == "Physical limit, not a solver error");
        RefractionInput tir; tir.theta1 = 60;                                   // case A itself is TIR
        CHECK(ER::refraction(tir).registers[0].resultValue == "TIR");
        RefractionInput up; up.n1 = 1.0; up.n2 = 1.5;                           // air -> glass: no critical angle
        CHECK(hasLine(ER::refraction(up).registers[1], "STATUS: REFRACTION ONLY"));
        CHECK(std::fabs(ER::defaultTirAngle(1.5, 1.0) - 50.0) < 1e-9);
        auto sweep = ER::refractionSweep({});
        CHECK(sweep.rows.size() == 8 && std::fabs(sweep.rows[6][1] - 48.5904) < 1e-3);
        CHECK(sweep.description == "Crown glass → Air · n₁ = 1.5000 · n₂ = 1.0000" &&
              sweep.note.find("sin θ is dimensionless") == 0 && sweep.headers.size() == 7);
        std::vector<double> xs, ys;
        for (auto& row : sweep.rows) if (!std::isnan(row[1])) { xs.push_back(row[2]); ys.push_back(row[3]); }
        auto fit = ER::linearFit(xs, ys);
        CHECK(fit.ok && std::fabs(fit.slope - 1.5) < 1e-9 && std::fabs(fit.r2 - 1.0) < 1e-9);
    }
    // --- the new TIR screen (Figma: Refraction & TIR / Total internal reflection)
    {
        RefractionInput in; in.tirMode = true; in.theta1 = 50;
        auto r = ER::refraction(in);
        CHECK(r.valid && r.registers.size() == 2 && r.registers[0].title == "CRITICAL ANGLE REGISTER" && r.registers[0].mode == "OK");
        CHECK(hasLine(r.registers[0], "01 θc = asin(n₂ / n₁)") && hasLine(r.registers[0], "02 θc = asin(1.0 / 1.5)") && hasLine(r.registers[0], "03 θc = 41.8103°"));
        CHECK(hasLine(r.registers[0], "04 θ₁ = 50.0000° > θc") && hasLine(r.registers[0], "05 1.5 sin(50°) = 1.1491") && hasLine(r.registers[0], "06 1.1491 > 1 → no real θ₂"));
        CHECK(r.registers[0].resultLabel == "PHYSICAL OUTCOME" && r.registers[0].resultValue == "TIR");
        CHECK(r.registers[1].title == "REFLECTION REGISTER" && hasLine(r.registers[1], "θᵣ = θ₁ = 50.0000°"));
        CHECK(hasLine(r.registers[1], "TRANSMISSION: NONE") && hasLine(r.registers[1], "STATUS: VALID / TIR"));
        CHECK(r.registers[1].resultLabel == "ABOVE CRITICAL BY" && r.registers[1].resultValue == "8.1897°");
        CHECK(r.notices[0].title == "Valid physical outcome, not an error" && !r.notices[0].error && r.statusText == "Valid outcome: TIR");
        in.theta1 = 30;                                                          // below the critical angle: refraction, still valid
        auto b = ER::refraction(in);
        CHECK(b.registers[0].resultValue == "PARTIAL" && b.registers[1].resultLabel == "BELOW CRITICAL BY" && b.registers[1].resultValue == "11.8103°");
        auto sw = ER::tirSweep({});
        CHECK(sw.rows.size() == 19 && !std::isnan(sw.rows[8][1]) && std::isnan(sw.rows[9][1]));   // 40° ok, 45° is TIR
    }
    // --- Lenses & Mirrors: thin lens (f = 10, do = 30, ho = 3)
    {
        auto r = ER::imaging({});
        CHECK(r.valid && hasLine(r.registers[0], "02  Substitution:  1/dᵢ = 1/10 − 1/30") && hasLine(r.registers[0], "03  1/dᵢ = 0.066667 cm⁻¹"));
        CHECK(hasLine(r.registers[0], "04  dᵢ = (0.066667)⁻¹ = +15.0000 cm") && hasLine(r.registers[0], "05  m = −dᵢ/dₒ = −(+15.0000)/(30) = -0.5000"));
        CHECK(hasLine(r.registers[0], "06  hᵢ = m × hₒ = -0.5000 × 3 = -1.5000 cm"));
        CHECK(r.registers[0].title == "GAUSSIAN LENS REGISTER");
        CHECK(r.registers[0].resultLabel == "IMAGE DISTANCE / cm" && r.registers[0].resultValue == "+15.0000");
        CHECK(r.registers[1].title == "IMAGE PROPERTIES");
        CHECK(r.registers[1].resultLabel == "MAGNIFICATION · m = -dᵢ/dₒ" && r.registers[1].resultValue == "-0.5000");
        CHECK(hasLine(r.registers[1], "IMAGE: REAL") && hasLine(r.registers[1], "ORIENTATION: INVERTED"));
        CHECK(hasLine(r.registers[1], "dᵢ sign: positive (real space)") && hasLine(r.registers[1], "m sign: negative (inverted)"));
        CHECK(!r.notices[0].error && r.notices[0].title == "Real · inverted" && r.headline == "dᵢ = +15.0000 cm");
        CHECK(r.retained.resultValue == "+15.0000 cm" && hasLine(r.retained, "m = -0.5000 · hᵢ = -1.5000 cm"));
        ImagingInput div; div.f = -10;
        CHECK(hasLine(ER::imaging(div).registers[1], "IMAGE: VIRTUAL") && hasLine(ER::imaging(div).registers[1], "ORIENTATION: UPRIGHT"));
        CHECK(ER::imagingSweep({}).rows.size() == 8);
    }
    // --- the new convex mirror screen (f = -10, do = +30, ho = +3)
    {
        ImagingInput in; in.f = -10; in.mirrorMode = true;
        auto r = ER::imaging(in);
        CHECK(r.valid && r.registers[0].title == "GAUSSIAN MIRROR REGISTER" && r.registers[0].mode == "OK");
        CHECK(hasLine(r.registers[0], "01  Gaussian imaging: 1/f = 1/dₒ + 1/dᵢ   ·   m = −dᵢ/dₒ"));
        CHECK(hasLine(r.registers[0], "02  Substitution:  1/dᵢ = 1/(-10) − 1/30"));
        CHECK(hasLine(r.registers[0], "03  1/dᵢ = -0.133333 cm⁻¹") && hasLine(r.registers[0], "04  dᵢ = (-0.133333)⁻¹ = -7.5000 cm"));
        CHECK(hasLine(r.registers[0], "05  m = −dᵢ/dₒ = −(-7.5000)/(30) = 0.2500"));
        CHECK(hasLine(r.registers[0], "06  hᵢ = m × hₒ = 0.2500 × 3 = 0.7500 cm"));
        CHECK(r.registers[0].resultLabel == "IMAGE DISTANCE / cm" && r.registers[0].resultValue == "-7.5000");
        CHECK(r.registers[1].resultLabel == "MAGNIFICATION · m = -dᵢ/dₒ" && r.registers[1].resultValue == "0.2500");
        CHECK(hasLine(r.registers[1], "IMAGE: VIRTUAL") && hasLine(r.registers[1], "ORIENTATION: UPRIGHT"));
        CHECK(hasLine(r.registers[1], "dᵢ sign: negative (virtual space)") && hasLine(r.registers[1], "m sign: positive (upright)"));
        CHECK(hasLine(r.registers[1], "SIZE: DIMINISHED (¼×)"));
        CHECK(!r.notices[0].error && r.notices[0].title == "Virtual · upright" &&
              r.notices[0].body == "Magnification m: Negative m = Inverted image. Positive m = Upright image. |m| > 1 = Enlarged, |m| < 1 = Diminished.");
        CHECK(r.footnote == "P: pole · F: -10 cm · C: -20 cm");
        CHECK(r.statusText == "Virtual image · negative distances are valid");
        CHECK(ER::sizeDescription(2.5) == "ENLARGED (2.5×)" && ER::sizeDescription(-1.0) == "SAME SIZE (1×)" && ER::sizeDescription(0.5) == "DIMINISHED (½×)");
        in.f = 10;                                                               // concave: real image in front
        CHECK(ER::imaging(in).notices[0].title == "Real · inverted");
    }
    // --- Prisms (n = 1.5, A = 60°, symmetric passage)
    {
        auto r = ER::prism({});
        CHECK(r.valid && r.registers[0].resultValue == "37.1808°" && r.registers[0].resultLabel == "MINIMUM DEVIATION · δmin");
        CHECK(hasLine(r.registers[0], "    = asin(sin 48.5904° / 1.5000) = 30.0000°") &&
              hasLine(r.registers[0], "    = asin(1.5000 × sin 30.0000°) = 48.5904°"));
        CHECK(r.notices[0].title == "Symmetry verified" && r.notices.back().title == "Exit-face validation");
        CHECK(r.footnote.find("1.5000") != std::string::npos && r.headline == "δmin = 37.1808°");
        PrismInput off; off.incidence = 40;
        CHECK(ER::prism(off).registers[0].resultLabel == "DEVIATION · δ" && ER::prism(off).notices[0].title == "Off the minimum");
        PrismInput tir; tir.nPrism = 2.4; tir.incidence = 5;                      // TIR at the exit face: a valid physical outcome
        auto t = ER::prism(tir);
        CHECK(t.valid && !t.paused && t.errorCode == "E_EXIT_TIR" && t.registers[0].resultValue == "TIR");
        CHECK(std::fabs(PhysicsCalculator::minimumDeviationDeg(1.5, 1.0, 60).value() - 37.1808) < 1e-3);
        CHECK(std::fabs(PhysicsCalculator::indexFromMinimumDeviation(37.1808, 60).value() - 1.5) < 1e-4);
        CHECK(std::fabs(PhysicsCalculator::cauchyIndex(1.4879057, 0.0042, 589.3) - 1.5) < 1e-5);
        CHECK(ER::prismSweep({}).rows.size() == 7);
    }
    // --- Double slit (532 nm, d = 0.25 mm, L = 1.5 m, m = 2)
    SlitInput slit;
    auto good = ER::doubleSlit(slit);
    {
        CHECK(good.valid && hasLine(good.registers[0], "01  λ = 5.320 × 10⁻⁷ m") && hasLine(good.registers[0], "02  d = 2.500 × 10⁻⁴ m"));
        CHECK(hasLine(good.registers[0], "    β = 0.003192 m") && good.registers[0].resultValue == "3.1920 mm");
        CHECK(good.registers[1].title == "SECOND BRIGHT FRINGE" && hasLine(good.registers[1], "y₂ = +6.3840 mm"));
        CHECK(hasLine(good.registers[1], "Target mλ = +1064.0 nm"));
        CHECK(hasLine(good.registers[1], "I(y₂) / Imax = 1.0000"));
        CHECK(good.notices[0].body.find("normalized to the on-axis constructive maximum") != std::string::npos);
        CHECK(good.headline == "β = 3.1920 mm");
        SlitInput exactSlit; exactSlit.useExactFormula = true;
        const auto exactReport = ER::doubleSlit(exactSlit);
        CHECK(hasLine(exactReport.registers[1], "I(y₂) / Imax = 1.0000"));
        CHECK(hasLine(exactReport.registers[1], "Actual Δr = +1064.0 nm"));                    // exact position solves the finite-path condition
        SlitInput optionalEnvelope; optionalEnvelope.showEnvelope = true; optionalEnvelope.slitWidthMm = 0.0;
        const auto noWidthReport = ER::doubleSlit(optionalEnvelope);
        CHECK(noWidthReport.valid && !hasLine(noWidthReport.registers[1], "Envelope sinc² ="));
        optionalEnvelope.order = 0; optionalEnvelope.slitWidthMm = 0.05;
        const auto centralEnvelopeReport = ER::doubleSlit(optionalEnvelope);
        CHECK(hasLine(centralEnvelopeReport.registers[1], "Envelope sinc² = 1.0000"));
        CHECK(hasLine(centralEnvelopeReport.registers[1], "I(y₀) / Imax = 1.0000"));
        const auto sweep = ER::doubleSlitSweep(slit);
        CHECK(sweep.headers == std::vector<std::string>({"y (mm)", "I / Imax", "σ(I / Imax)"}));
        CHECK(sweep.rows.size() == 41 && near(sweep.rows[20][0], 0.0) && near(sweep.rows[20][1], 1.0));
        SlitInput impossibleExact; impossibleExact.useExactFormula = true; impossibleExact.order = 500;
        const auto orderError = ER::doubleSlit(impossibleExact);
        CHECK(orderError.paused && orderError.issues[0].field == FieldIds::order);
        CHECK(hasLine(orderError.registers[0], "ACTION: ENTER |mλ/d| < 1 (a propagating order)"));
        impossibleExact.useExactFormula = false;
        CHECK(ER::doubleSlit(impossibleExact).paused);                                               // paraxial mode must not invent non-propagating orders
        SlitInput grazingOrder; grazingOrder.useExactFormula = true; grazingOrder.order = 1;
        grazingOrder.wavelengthNm = 500.0; grazingOrder.separationMm = 0.0005;
        CHECK(ER::doubleSlit(grazingOrder).paused);                                               // mλ/d = 1 has no finite screen position

        SlitInput measured; measured.measurementMode = true; measured.order = 2;
        measured.inferenceTarget = SlitInferenceTarget::Wavelength;
        measured.measuredPositionMm = 6.384; measured.sigmaMeasuredPositionMm = 0.01;
        measured.sigmaSeparationMm = 0.001; measured.sigmaScreenM = 0.01;
        const auto wavelengthMeasurement = ER::inferDoubleSlitParameter(measured);
        CHECK(wavelengthMeasurement.valid && near(wavelengthMeasurement.value, 532.0, 1e-8));
        CHECK(wavelengthMeasurement.standardUncertainty > 0.0 && wavelengthMeasurement.formula == "λ = yₘ d / (mL)");
        const Report measuredReport = ER::doubleSlit(measured);
        CHECK(measuredReport.valid && !measuredReport.paused && measuredReport.headline.find("wavelength λ = 532") == 0);
        CHECK(measuredReport.registers[0].resultLabel.find("INFERRED wavelength λ") == 0);
        CHECK(hasLine(measuredReport.registers[1], "Measured yₘ = +6.3840 mm"));
        CHECK(measuredReport.parameters.back().first == "Inferred by");
        const DataSeries measurementSeries = ER::doubleSlitMeasurementSeries(measured, wavelengthMeasurement);
        CHECK(measurementSeries.id == "double_slit_measurement" && measurementSeries.rows.size() == 1);
        CHECK(measurementSeries.headers.size() == measurementSeries.rows[0].size() && near(measurementSeries.rows[0][6], 0.0, 1e-8));
        const std::string measurementCsv = DataExport::toCsv(measurementSeries);
        CHECK(measurementCsv.find("measured y (mm)") != std::string::npos && measurementCsv.find("residual (mm)") != std::string::npos);

        const std::vector<SlitFringeReading> microscopeReadings{{1, 1.266, 0.0029}, {2, 2.532, 0.0029}, {4, 5.064, 0.0029}};
        const SlitFringeFit microscopeFit = ER::fitDoubleSlitFringeReadings(microscopeReadings);
        CHECK(microscopeFit.valid && near(microscopeFit.fringeSpacingMm, 1.266, 1e-10));
        CHECK(microscopeFit.weighted && microscopeFit.standardUncertaintyMm > 0.0 && near(microscopeFit.rSquared, 1.0, 1e-10));
        const DataSeries microscopeSeries = ER::doubleSlitMicroscopeSeries(measured, wavelengthMeasurement,
                                                                            microscopeReadings, microscopeFit);
        CHECK(microscopeSeries.id == "double_slit_microscope" && microscopeSeries.rows.size() == 3);
        CHECK(microscopeSeries.headers.size() == microscopeSeries.rows[1].size());
        CHECK(near(microscopeSeries.rows[1][5], 1.266, 1e-10) && near(microscopeSeries.rows[1][7], 1.266, 1e-10));
        CHECK(DataExport::toCsv(microscopeSeries).find("Fitted β") != std::string::npos);
        CHECK(!ER::fitDoubleSlitFringeReadings({{2, 6.384, 0.01}, {2, 6.400, 0.01}}).valid);

        measured.inferenceTarget = SlitInferenceTarget::Separation;
        const auto separationMeasurement = ER::inferDoubleSlitParameter(measured);
        CHECK(separationMeasurement.valid && near(separationMeasurement.value, 0.25, 1e-8));
        measured.inferenceTarget = SlitInferenceTarget::ScreenDistance;
        const auto screenMeasurement = ER::inferDoubleSlitParameter(measured);
        CHECK(screenMeasurement.valid && near(screenMeasurement.value, 1.5, 1e-8));

        measured.useExactFormula = true;
        measured.inferenceTarget = SlitInferenceTarget::Wavelength;
        const auto exactWavelengthMeasurement = ER::inferDoubleSlitParameter(measured);
        CHECK(exactWavelengthMeasurement.valid && near(exactWavelengthMeasurement.value, 532.0, 0.01));
        measured.inferenceTarget = SlitInferenceTarget::Separation;
        const auto exactSeparationMeasurement = ER::inferDoubleSlitParameter(measured);
        CHECK(exactSeparationMeasurement.valid && near(exactSeparationMeasurement.value, 0.25, 0.0001));
        measured.inferenceTarget = SlitInferenceTarget::ScreenDistance;
        const auto exactScreenMeasurement = ER::inferDoubleSlitParameter(measured);
        CHECK(exactScreenMeasurement.valid && near(exactScreenMeasurement.value, 1.5, 0.001));
        measured.inferenceTarget = SlitInferenceTarget::Separation;
        measured.measuredPositionMm = 0.0005;
        CHECK(!ER::inferDoubleSlitParameter(measured).valid);
        CHECK(ER::doubleSlit(measured).paused && ER::doubleSlit(measured).issues[0].field == FieldIds::measuredFringePosition);
        measured.measuredPositionMm = 6.384; measured.order = 0;
        CHECK(ER::doubleSlit(measured).paused && ER::doubleSlit(measured).issues[0].field == FieldIds::order);
    }
    // --- the new invalid-input pattern (Figma: Wave Interference / Invalid input)
    {
        SlitInput bad; bad.separationMm = 0;
        ReportContext ctx{&good, "RUN 021"};
        auto e = ER::doubleSlit(bad, ctx);
        CHECK(!e.valid && e.paused && e.errorCode == "E_INPUT_RANGE" && e.registers.size() == 2);
        CHECK(e.registers[0].title == "CURRENT INPUT / PAUSED" && e.registers[0].resultFirst && e.registers[0].resultValue == "E_INPUT_RANGE");
        CHECK(hasLine(e.registers[0], "d = 0.000 mm") && hasLine(e.registers[0], "β = λL / d → UNDEFINED") && hasLine(e.registers[0], "ACTION: ENTER d > 0"));
        CHECK(e.registers[0].footer == "NO NEW RESULT / MEMORY RETAINED");
        CHECK(e.registers[1].title == "LAST VALID / RUN 021" && hasLine(e.registers[1], "λ = 532.0 nm") && hasLine(e.registers[1], "d = 0.250 mm · L = 1.500 m"));
        CHECK(e.registers[1].resultLabel == "RETAINED FRINGE SPACING · β" && e.registers[1].resultValue == "3.1920 mm");
        CHECK(hasLine(e.registers[1], "m = 2 · y₂ = +6.3840 mm") && e.registers[1].footer == "STALE / NOT CURRENT INPUTS");
        CHECK(e.issues.size() == 1 && e.issues[0].field == "d" && e.issues[0].message == "Enter d > 0 mm." && e.issues[0].label == "d");
        CHECK(e.notices[0].error && e.notices[0].title == "Calculation paused / d must be > 0");
        CHECK(e.notices[0].body.find("run 021, not the current inputs") != std::string::npos);
        CHECK(e.statusText == "E_INPUT_RANGE · last valid result retained / run 021" && e.headline == "β = 3.1920 mm");
        SlitInput badRatio; badRatio.intensityRatio = -0.25;
        const auto ratioError = ER::doubleSlit(badRatio);
        CHECK(ratioError.paused && ratioError.issues[0].field == FieldIds::intensityRatio);
        CHECK(std::isnan(ER::doubleSlitSweep(badRatio).rows[0][1]));
        SlitInput badWidth; badWidth.slitWidthMm = -0.1;
        CHECK(ER::doubleSlit(badWidth).paused && ER::doubleSlit(badWidth).issues[0].field == FieldIds::slitWidth);
        auto none = ER::doubleSlit(bad);                                          // no previous result to retain
        CHECK(none.paused && none.registers.size() == 1 && none.notices[0].body.find("the last valid result") != std::string::npos);
        RefractionInput rb; rb.theta1 = 95;
        auto re = ER::refraction(rb);
        CHECK(re.paused && re.issues[0].field == "theta1" && re.issues[0].message == "Enter 0° ≤ θ₁ < 90°.");
        ImagingInput ib; ib.s = 10;                                               // focal plane
        auto ie = ER::imaging(ib);
        CHECK(ie.paused && ie.errorCode == "E_FOCAL_PLANE" && ie.issues[0].field == "s" && hasLine(ie.registers[0], "dₒ = f = 10 cm"));
        ImagingInput ib0; ib0.f = 0;
        CHECK(ER::imaging(ib0).issues[0].field == "f");
        CHECK(ER::doubleSlitSweep(bad).rows[0][1] != ER::doubleSlitSweep(bad).rows[0][1]);   // NaN: nothing to plot
    }
    // --- session log
    {
        SessionLog log;
        CHECK(log.addRun("Prisms", "Single ray", "δmin = 37.1808°", true).id == 1);
        CHECK(log.addRun("Wave Interference", "532 nm", "β = 3.1920 mm", true).id == 2);
        CHECK(log.savedCalculations() == 2 && log.recent(1).front().id == 2 && log.recent(5).size() == 2);
        CHECK(SessionLog::runLabel(14) == "#014");
        CHECK(log.snapshot("Prisms") == nullptr);
        log.setSnapshot({"Prisms", {{"A", "60 °"}}, {}, "δ", {}, ""});
        CHECK(log.snapshot("Prisms")->parameters.size() == 1);
        // the dashboard's "delete selected run"
        log.addRun("Prisms", "Second sweep", "n = 1.5", true);
        CHECK(log.runs().size() == 3 && log.removeRun(2));
        CHECK(log.runs().size() == 2 && log.runs()[0].id == 1 && log.runs()[1].id == 3);
        CHECK(!log.removeRun(2) && !log.removeRun(9999) && log.runs().size() == 2);   // unknown ids are refused
        // the reference addRun() hands out survives every run that follows
        RunRecord& kept = log.addRun("Prisms", "kept", "n = 1.5", true);
        for (int i = 0; i < 200; ++i) log.addRun("Prisms", "more", "n = 1.5", true);
        CHECK(&log.runs()[2] == &kept && kept.id == 4 && log.runs().size() == 203);
    }
    // --- a new session starts from an empty log, with the next number
    {
        SessionLog log;
        log.setSessionNumber(7);
        log.addRun("Prisms", "Single ray", "δmin = 37.1808°", true);
        log.setSnapshot({"Prisms", {}, {}, "δ", {}, ""});
        log.setNotes("# Optics");
        log.setEquations({"n = \\sin\\theta_c"});
        log.setLastExport({"C:/data/prisms.csv", "CSV (.csv)", "prisms", "13 Nov 2026 · 01:42", 10, 3});
        CHECK(log.savedCalculations() == 1 && log.snapshot("Prisms") != nullptr && log.hasExport());
        log.startNewSession();
        CHECK(log.sessionNumber() == 8);
        CHECK(log.savedCalculations() == 0 && log.runs().empty() && log.recent(3).empty());
        CHECK(log.snapshot("Prisms") == nullptr && log.snapshots().empty());
        CHECK(log.notes().empty() && log.equations().empty() && !log.hasExport());
        CHECK(log.addRun("Prisms", "Fresh start", "δmin = 37.1808°", true).id == 1);   // ids restart with the session
        log.startNewSession();
        CHECK(log.sessionNumber() == 9 && log.savedCalculations() == 0);
    }
    // --- notes travel with the snapshots
    {
        SessionLog log;
        log.setSnapshot({"Prisms", {{"A", "60 °"}}, {}, "δ", {}, "ignored"});
        CHECK(log.snapshot("Prisms")->notesContent.empty());                 // no notes yet: the field of the argument is overwritten
        log.setNotes("# Optics\n- $n₁ sin θ₁$");
        CHECK(log.snapshot("Prisms")->notesContent == "# Optics\n- $n₁ sin θ₁$");   // existing snapshots follow the notes
        log.setSnapshot({"Wave Interference", {}, {}, "β", {}, ""});
        CHECK(log.snapshot("Wave Interference")->notesContent == log.notes());        // new snapshots are stamped with the current notes
        log.setNotes("changed");
        CHECK(log.snapshot("Prisms")->notesContent == "changed" && log.snapshot("Wave Interference")->notesContent == "changed");
        std::map<std::string, Snapshot> restored;
        restored["Prisms"] = {"Prisms", {}, {}, "δ", {}, "stale"};
        log.restoreSnapshots(restored);
        CHECK(log.snapshot("Prisms")->notesContent == "changed");                      // loaded snapshots are re-stamped
    }
    // --- export: UTF-8 CSV and Excel 2003 SpreadsheetML (.xls)
    {
        CHECK(XlsWriter::xmlEscape("a<b&\"c\">") == "a&lt;b&amp;&quot;c&quot;&gt;");
        auto series = ER::refractionSweep({});
        const std::string csv = DataExport::toCsv(series);
        CHECK(csv.find("\nθ₁ (°),θ₂ (°),sin θ₁,sin θ₂,σ θ₂ (°),σ sin θ₁,σ sin θ₂\n") != std::string::npos);
        CHECK(csv.find("# Slope standard uncertainty (1σ):") != std::string::npos);
        RefractionInput dense; dense.n1 = 2.4;                                    // critical angle 24.6°: rows from 25° are TIR
        const std::string csvTir = DataExport::toCsv(ER::refractionSweep(dense));
        CHECK(csvTir.find("30,,0.5,1.2,,0,0\n") != std::string::npos);         // TIR row: empty angle/σ, not "nan"
        CHECK(csvTir.find("nan") == std::string::npos);

        // The rebuilt page's evaluator publishes the same Refraction payload through Notes,
        // the printable report, CSV and workbook export (not only the legacy report helper above).
        RefractionInput waterInput;
        waterInput.n1 = 1.333;
        waterInput.n2 = 1.0;
        waterInput.theta1 = 45.0;
        waterInput.name1 = "Water";
        waterInput.name2 = "Air";
        const RefractionExperimentEvaluation waterEvaluation = RefractionExperiment::evaluate(waterInput);
        CHECK(!waterEvaluation.report.paused && !waterEvaluation.report.headline.empty());
        CHECK(waterEvaluation.sweep.description.find("Water → Air") == 0);

        const std::string refractionNotes = "### Refraction notes\n- $n_1 \\sin \\theta_1 = n_2 \\sin \\theta_2$";
        SessionLog refractionSession;
        refractionSession.setNotes(refractionNotes);
        refractionSession.setSnapshot({"Refraction & TIR", waterEvaluation.report.parameters,
                                       waterEvaluation.report.registers, waterEvaluation.report.headline,
                                       waterEvaluation.sweep, {}});
        const Snapshot* publishedRefraction = refractionSession.snapshot("Refraction & TIR");
        CHECK(publishedRefraction != nullptr);
        if (publishedRefraction) {
            CHECK(publishedRefraction->notesContent == refractionNotes);
            const std::string waterCsv = DataExport::toCsv(publishedRefraction->series);
            CHECK(waterCsv.find("# Description: Water → Air") != std::string::npos);
            CHECK(waterCsv.find("θ₁ (°),θ₂ (°),sin θ₁,sin θ₂") != std::string::npos);

            const auto waterSheets = DataExport::workbookSheets(refractionSession, publishedRefraction->series, {});
            CHECK(waterSheets.size() == 5 && waterSheets[0].name == "Parameters" &&
                  waterSheets[2].name == "Measurements" && waterSheets[3].name == "Analysis" &&
                  waterSheets[4].name == "Notes");
            if (waterSheets.size() == 5) {
                CHECK(waterSheets[2].rows.size() == waterEvaluation.sweep.rows.size() + 1);
                CHECK(waterSheets[3].rows.size() == waterEvaluation.sweep.analysis.size() + 1);
                CHECK(waterSheets[4].rows.size() == 3);
                CHECK(std::get<std::string>(waterSheets[4].rows[1][0].value) == "### Refraction notes");
                CHECK(std::get<std::string>(waterSheets[4].rows[2][0].value) == "- $n_1 \\sin \\theta_1 = n_2 \\sin \\theta_2$");
            }

            ReportSection section;
            section.title = publishedRefraction->experiment;
            section.headline = publishedRefraction->headline;
            section.parameters = publishedRefraction->parameters;
            section.registers = publishedRefraction->registers;
            section.diagramKey = reportImageKey("diagram", publishedRefraction->experiment);
            section.chartKey = reportImageKey("chart", publishedRefraction->experiment);
            ReportContent report;
            report.notes = publishedRefraction->notesContent;
            report.sections.push_back(section);
            NoteResources noteResources;
            const std::string reportHtmlText = reportHtml(report, ReportOptions{}, &noteResources);
            CHECK(reportHtmlText.find("Refraction &amp; TIR") != std::string::npos);
            CHECK(reportHtmlText.find(publishedRefraction->headline) != std::string::npos);
            CHECK(reportHtmlText.find("img://diagram-refraction-tir") != std::string::npos);
            CHECK(reportHtmlText.find("img://chart-refraction-tir") != std::string::npos);
            CHECK(reportHtmlText.find("img://latex-0") != std::string::npos && noteResources.formulas.size() == 1);
        }

        // Free-text metadata is serialized as one escaped, quoted comment record per field. Quotes,
        // commas and CR/LF cannot create extra rows, and formula-like text headers are neutralized
        // without changing numeric measurement cells.
        DataSeries untrustedCsv;
        untrustedCsv.name = "Lab, \"A\"\r\n=1+1";
        untrustedCsv.description = "line one\rline two, \"quoted\"";
        untrustedCsv.note = "tab\tand literal \\n";
        untrustedCsv.analysis = {{"fit,\nmethod", "=HYPERLINK(\"x\",\"open\")\r\nnext"}};
        untrustedCsv.headers = {" =HYPERLINK(\"https://example.invalid\",\"open\")", "Header, \"quoted\""};
        untrustedCsv.rows = {{-1.5, 2.0}};
        const std::string safeCsv = DataExport::toCsv(untrustedCsv);
        CHECK(safeCsv.find('\r') == std::string::npos);                           // only LF record endings remain
        CHECK(std::count(safeCsv.begin(), safeCsv.end(), '\n') == 6);              // 4 metadata + header + data row
        CHECK(safeCsv.starts_with("\"# PHY104 series: Lab, \"\"A\"\"\\r\\n=1+1\"\n"));
        CHECK(safeCsv.find(R"(\r\n=1+1)") != std::string::npos);
        CHECK(safeCsv.find(R"(\rline two)") != std::string::npos);
        CHECK(safeCsv.find(R"(\tand literal \\n)") != std::string::npos);
        CHECK(safeCsv.find(R"(fit,\nmethod: =HYPERLINK)") != std::string::npos);
        CHECK(safeCsv.find(R"(""A"")") != std::string::npos);                  // embedded CSV quotes are doubled
        CHECK(safeCsv.find("' =HYPERLINK(") != std::string::npos);               // text formula gets a marker
        CHECK(safeCsv.find("-1.5,2\n") != std::string::npos);                    // numbers stay numbers

        SessionLog log;
        log.setNotes("line one\nline two");
        const char* experiments[] = {"Refraction & TIR", "Lenses & Mirrors", "Prisms", "Wave Interference",
                                      "Malus' law", "Brewster angle", "Single-Slit Diffraction", "Diffraction Grating",
                                      "Thin-Film Interference", "Michelson Interferometry", "Newton's Rings",
                                      "Thick Lens & Aberration"};
        for (const char* name : experiments) {
            LcdRegister step;
            step.title = "CALCULATION";
            step.lines = {"01 input accepted"};
            log.setSnapshot({name, {{"Index", "1.5"}}, {step}, "result", {}, ""});
        }
        auto sheets = DataExport::workbookSheets(log, series, {});
        CHECK(sheets.size() == 5 && sheets[0].name == "Parameters" && sheets[2].name == "Measurements" &&
              sheets[3].name == "Analysis" && sheets[4].name == "Notes");
        CHECK(sheets[0].rows.size() == 13);                                      // header + all twelve experiment snapshots
        CHECK(sheets[1].rows.size() == 13);                                      // header + one result step per experiment
        CHECK(std::get<std::string>(sheets[0].rows[5][0].value) == "Malus' law");
        CHECK(std::get<std::string>(sheets[0].rows[6][0].value) == "Brewster angle");
        CHECK(std::get<std::string>(sheets[0].rows[7][0].value) == "Single-Slit Diffraction");
        ExportOptions only; only.parameters = only.steps = only.notes = false;
        CHECK(DataExport::workbookSheets(log, series, only).size() == 2);

        const auto bytes = DataExport::buildWorkbook(log, series, {});
        const std::string xml(bytes.begin(), bytes.end());
        CHECK(bytes.size() > 500 && xml.rfind("<?xml version=\"1.0\" encoding=\"UTF-8\"?>", 0) == 0);
        CHECK(xml.find("<?mso-application progid=\"Excel.Sheet\"?>") != std::string::npos);
        CHECK(xml.find("<Worksheet ss:Name=\"Measurements\">") != std::string::npos);
        CHECK(xml.find("ss:Type=\"Number\">") != std::string::npos);
        CHECK(xml.find("θ₁ (°)") != std::string::npos && xml.find("ss:StyleID=\"Header\"") != std::string::npos);
        const std::string described = DataExport::describeWorkbook(log, series, {});
        CHECK(described.rfind("5 sheets · 8 measurements · ", 0) == 0);
        char expectedSize[32];
        std::snprintf(expectedSize, sizeof expectedSize, "%.1f KB", static_cast<double>(bytes.size()) / 1024.0);
        CHECK(described.find(std::string(expectedSize) + " estimated") != std::string::npos);   // the estimate is the size of the workbook
        CHECK(DataExport::suggestedFileName(series, ".xls") == "PHY104_refraction.xls");

        // Historical combined-page snapshots remain exportable after the split, after the
        // twelve current pages in a separate legacy-only fixture.
        SessionLog legacyPolarization;
        legacyPolarization.setSnapshot({"Polarization (Malus & Brewster)", {{"Index", "1.5"}}, {}, "result", {}, ""});
        const auto legacySheets = DataExport::workbookSheets(legacyPolarization, series, {});
        CHECK(legacySheets[0].rows.size() == 2);
        CHECK(std::get<std::string>(legacySheets[0].rows[1][0].value) == "Polarization (Malus & Brewster)");
        SessionLog currentAndLegacy = log;
        currentAndLegacy.setSnapshot(*legacyPolarization.snapshot("Polarization (Malus & Brewster)"));
        const auto mixedSheets = DataExport::workbookSheets(currentAndLegacy, series, {});
        CHECK(mixedSheets[0].rows.size() == 14);                                 // 12 current pages + legacy snapshot
        CHECK(std::get<std::string>(mixedSheets[0].rows[5][0].value) == "Malus' law");
        CHECK(std::get<std::string>(mixedSheets[0].rows[6][0].value) == "Brewster angle");
        CHECK(std::get<std::string>(mixedSheets[0].rows[13][0].value) == "Polarization (Malus & Brewster)");

        // A snapshot whose experiment is not in the app's ordered list is exported as well.
        log.setSnapshot({"Custom Experiment", {{"Index", "2.0"}}, {}, "result", {}, ""});
        const auto withCustom = DataExport::workbookSheets(log, series, {});
        CHECK(withCustom[0].rows.size() == 14 && withCustom[1].rows.size() == 13);
        CHECK(std::get<std::string>(withCustom[0].rows.back()[0].value) == "Custom Experiment");

        // a header cell with a carriage return is quoted: on its own it would end the record
        DataSeries withReturn = series;
        withReturn.headers[0] = "a\rb";
        CHECK(DataExport::toCsv(withReturn).find("\"a\rb\",") != std::string::npos);

        // sheet names: trimmed, never empty, at most 31 characters, and unique (Excel compares
        // them case-insensitively and refuses to open a workbook with two of the same name)
        const std::vector<SpreadsheetSheet> named{{"  Measurements  ", {}}, {"Measurements", {}}, {"measurements", {}},
                                                  {"", {}}, {"'quoted'", {}}, {"a/b:c?d*e[f]g", {}}, {std::string(40, 'x'), {}}};
        const auto namedBytes = XlsWriter::build(named);
        const std::string namedXml(namedBytes.begin(), namedBytes.end());
        CHECK(namedXml.find("<Worksheet ss:Name=\"Measurements\">") != std::string::npos);
        CHECK(namedXml.find("<Worksheet ss:Name=\"Measurements (2)\">") != std::string::npos);
        CHECK(namedXml.find("<Worksheet ss:Name=\"measurements (3)\">") != std::string::npos);
        CHECK(namedXml.find("<Worksheet ss:Name=\"Sheet\">") != std::string::npos);
        CHECK(namedXml.find("<Worksheet ss:Name=\"quoted\">") != std::string::npos);
        CHECK(namedXml.find("<Worksheet ss:Name=\"a_b_c_d_e_f_g\">") != std::string::npos);
        CHECK(namedXml.find("<Worksheet ss:Name=\"" + std::string(31, 'x') + "\">") != std::string::npos);
        if (FILE* f = std::fopen("/tmp/phy104_test.xls", "wb")) { std::fwrite(bytes.data(), 1, bytes.size(), f); std::fclose(f); }
    }

    // ====================================================================== equation text (Equation Lab)
    {
        auto toExpr = [](const char* s) { return EquationText::latexToExpression(s); };
        CHECK(toExpr("n_1 \\sin\\theta_1 = n_2 \\sin\\theta_2") == "n_1*sin(theta_1)=n_2*sin(theta_2)");
        CHECK(toExpr("\\frac{1}{s}+\\frac{1}{s'}=\\frac{1}{f}") == "((1)/(s))+((1)/(sp))=((1)/(f))");
        CHECK(toExpr("I = I_{max}\\cos^2\\phi") == "I=I_max*(cos(phi))^(2)");
        CHECK(toExpr("c=\\frac{1}{\\sqrt{\\epsilon_0\\mu_0}}") == "c=((1)/(sqrt(epsilon_0*mu_0)))");
        // the converted text must be evaluable and give the right number
        auto eval = [](const std::string& text, VariableMap v) { return ExpressionEvaluator::evaluate(text, v); };
        CHECK(near(eval(toExpr("\\frac{a}{b}+\\sqrt{16}"), {{"a", 3}, {"b", 4}}), 4.75));
        CHECK(near(eval(toExpr("x^{2}+3x"), {{"x", 2}}), 10));
        CHECK(near(eval(toExpr("\\sin\\left(\\frac{\\pi}{2}\\right)"), {}), 1));
        for (const char* bad : {"", "\\unknown{x}", "\\frac{1}", "a_", "}"}) {
            bool threw = false;
            try { toExpr(bad); } catch (const std::exception&) { threw = true; }
            CHECK(threw);
        }
        try {
            toExpr("  \\unknown{x}");
            CHECK(false);
        } catch (const EquationText::ParseError& error) {
            CHECK(error.byteOffset() == 2); // point at the unsupported command, including its backslash
        }
        try {
            toExpr("\\frac{1}");
            CHECK(false);
        } catch (const EquationText::ParseError& error) {
            CHECK(error.byteOffset() == 8); // the missing denominator begins immediately after the source
        }
        try {
            toExpr("\\sin\\left(\\unknown{x}\\right)");
            CHECK(false);
        } catch (const EquationText::ParseError& error) {
            CHECK(error.byteOffset() == 10); // nested cleanup still maps a command back to the original line
        }
        CHECK(EquationText::expressionToLatex("n1*sin(theta1)=n2*sin(theta2)") == "n_{1} \\sin\\left(\\theta_{1}\\right) = n_{2} \\sin\\left(\\theta_{2}\\right)");
        CHECK(EquationText::expressionToLatex("1/s+1/sp=1/f") == "\\frac{1}{s} + \\frac{1}{s_{p}} = \\frac{1}{f}");
        CHECK(EquationText::expressionToLatex("sqrt(x^2+y^2)") == "\\sqrt{x^{2} + y^{2}}");
        CHECK(EquationText::expressionToLatex("a*b/c+2*3") == "\\frac{a b}{c} + 2 \\times 3");
        const std::string scientific = EquationText::expressionToLatex("sqrt(4*6e-07)");
        CHECK(scientific.find("\\times 10^{-7}") != std::string::npos);
        bool threw = false;
        try { EquationText::expressionToLatex("2+"); } catch (const std::exception&) { threw = true; }
        CHECK(threw);
        // malformed numbers are rejected here too, not passed through to the page as-is
        threw = false;
        try { EquationText::expressionToLatex("1.2.3"); } catch (const std::exception&) { threw = true; }
        CHECK(threw);
        threw = false;
        try { EquationText::expressionToLatex("1+.+2"); } catch (const std::exception&) { threw = true; }
        CHECK(threw);

        // Symbol insertion, compound identifiers, degrees, absolute value, escaped braces, and UTF-8 math/Greek
        CHECK(near(eval(toExpr("\\sin 30^{\\circ}"), {}), 0.5, 1e-12));
        CHECK(near(eval(toExpr("\\sin 30^\\circ"), {}), 0.5, 1e-12));
        CHECK(near(eval(toExpr("\\sin 30°"), {}), 0.5, 1e-12));
        CHECK(near(eval(toExpr("\\cos 60^{\\circ}"), {}), 0.5, 1e-12));
        CHECK(near(eval(toExpr("45^{\\circ}"), {}), std::numbers::pi / 4.0, 1e-12));
        CHECK(near(eval(toExpr("\\left|-5\\right|"), {}), 5.0, 1e-12));
        CHECK(near(eval(toExpr("|-5|"), {}), 5.0, 1e-12));
        CHECK(near(eval(toExpr("||-3| - 7|"), {}), 4.0, 1e-12));
        CHECK(near(eval(toExpr("|-3||-4|"), {}), 12.0, 1e-12));
        CHECK(near(eval(toExpr("\\ln\\left|-e\\right|"), {}), 1.0, 1e-12));
        CHECK(near(eval(toExpr("\\ln|-e|"), {}), 1.0, 1e-12));
        CHECK(near(eval(toExpr("\\{2 + 3\\} \\times 4"), {}), 20.0, 1e-12));
        CHECK(near(eval(toExpr("\\left\\{2 + 3\\right\\} \\div 5"), {}), 1.0, 1e-12));
        CHECK(near(eval(toExpr("2 × 3 + 8 ÷ 4 − 1"), {}), 7.0, 1e-12));
        CHECK(near(eval(toExpr("\\sin^{-1}(0.5)"), {}), std::numbers::pi / 6.0, 1e-12));
        CHECK(near(eval(toExpr("\\cos^{-1}(0.5)"), {}), std::numbers::pi / 3.0, 1e-12));
        CHECK(near(eval(toExpr("\\tan^{-1}(1)"), {}), std::numbers::pi / 4.0, 1e-12));
        CHECK(near(eval(toExpr("\\sqrt[3]{27}"), {}), 3.0, 1e-12));
        CHECK(near(eval(toExpr("\\sqrt[2+1]{64}"), {}), 4.0, 1e-12));

        CHECK(toExpr("\\Delta y = \\frac{\\lambda L}{d}") == "Delta_y=((lambda*L)/(d))");
        CHECK(toExpr("Δy = \\frac{λ L}{d}") == "Delta_y=((lambda*L)/(d))");
        CHECK(toExpr("\\Delta OPD = 2ny") == "Delta_OPD=2*n*y");
        CHECK(toExpr("\\Delta N = \\frac{\\Delta OPD}{\\lambda_0}") == "Delta_N=((Delta_OPD)/(lambda_0))");
        CHECK(toExpr("\\Delta\\theta_r = 2\\Delta\\theta_m") == "Delta_theta_r=2*Delta_theta_m");
        CHECK(toExpr("\\Delta = b^2 - 4ac") == "Delta=b^(2)-4*a*c");
        CHECK(toExpr("NA = \\sqrt{n_1^2 - n_2^2}") == "NA=sqrt(n_1^(2)-n_2^(2))");
        CHECK(toExpr("\\text{NA} = n \\sin\\theta") == "NA=n*sin(theta)");
        CHECK(toExpr("L_{\\mathrm{tel}} = f_o + f_e") == "L_tel=f_o+f_e");
        CHECK(toExpr("I = I_{\\max} \\cos^2\\phi") == "I=I_max*(cos(phi))^(2)");
        CHECK(toExpr("M_{\\infty} = \\frac{D}{f}") == "M_inf=((D)/(f))");
        CHECK(toExpr("\\vec{S} = \\frac{1}{\\mu_0}(\\vec{E}\\times\\vec{B})") == "S=((1)/(mu_0))*(E*B)");
        CHECK(toExpr("\\delta\\approx\\left(\\frac{n_e}{n_s}-1\\right)A") == "delta=(((n_e)/(n_s))-1)*A");
        CHECK(toExpr("Α + Β + Γ + Δ + Θ + Λ + Π + Σ + Φ + Ψ + Ω") ==
              "Alpha+Beta+Gamma+Delta+Theta+Lambda+Pi+Sigma+Phi+Psi+Omega");
        CHECK(EquationText::expressionToLatex("Delta_y") == "\\Delta y");
        CHECK(EquationText::expressionToLatex("Delta_OPD") == "\\Delta OPD");
        CHECK(EquationText::expressionToLatex("Delta_theta_m") == "\\Delta\\theta_{m}");
        CHECK(EquationText::expressionToLatex("NA") == "NA");

        // Incomplete / malformed edits must raise ParseError with valid byte offsets, never silently pass
        for (const char* invalidEdit : {
                 "x = ", "= x", "a = b = c", "a \\approx b = c", "x + ", "1 - ", "* x", "/ x", "x * ",
                 "(x + 1", "x + 1)", "[x + 1", "\\left( x", "\\left( x \\right]", "\\left| x \\right)",
                 "\\frac{}{x}", "\\frac{x}{}", "\\sqrt{}", "\\sqrt[]{x}", "\\sqrt[3{x}",
                 "\\sin()", "\\cos\\left(\\right)", "|x + 1", "||", "\\left|\\right|",
                 ".", "1.2.3", "a_", "a_{}", "_x", "^2", "x^", "x^{}", "\\text{}", "\\mathrm{}"}) {
            bool caughtParseError = false;
            try {
                (void)toExpr(invalidEdit);
            } catch (const EquationText::ParseError& err) {
                caughtParseError = err.byteOffset() <= std::string(invalidEdit).size() &&
                                   std::string(err.what()).find("custom") == std::string::npos;
            }
            CHECK(caughtParseError);
        }

        // Hand-calculated Equation Lab optics cases solved through EquationText + SolverEngine
        auto solveLabCase = [](const char* latexEq,
                               const std::map<std::string, double>& knownSI,
                               const std::string& unknownId,
                               const std::string& unknownDeclaredUnit = "") -> SolveResult {
            const std::string parsedEq = EquationText::latexToExpression(latexEq);
            Formula labFormula;
            labFormula.id = "custom";
            labFormula.equation = parsedEq;
            std::map<std::string, std::string> labInputs;
            for (const auto& varId : ExpressionEvaluator::identifiers(parsedEq)) {
                Variable varDef;
                varDef.id = varId;
                varDef.display = varId;
                varDef.name = varId;
                if (varId == unknownId) varDef.unit = unknownDeclaredUnit;
                labFormula.variables.push_back(varDef);
                if (varId == unknownId) {
                    labInputs[varId] = "";
                } else {
                    char numBuf[40];
                    std::snprintf(numBuf, sizeof numBuf, "%.12g", knownSI.at(varId));
                    labInputs[varId] = numBuf;
                }
            }
            return SolverEngine().solve(labFormula, labInputs);
        };

        // 1. Snell's law: 1.0 * sin(30°) = 1.5 * sin(theta_2) -> theta_2 = arcsin(1/3) = 19.4712206°
        const auto snellOut = solveLabCase("n_1 \\sin\\theta_1 = n_2 \\sin\\theta_2",
                                           {{"n_1", 1.0}, {"theta_1", 30.0 * std::numbers::pi / 180.0}, {"n_2", 1.5}},
                                           "theta_2", "deg");
        CHECK(snellOut.ok && near(snellOut.value, 19.4712206, 1e-5));

        // 2. Critical angle & Brewster angle: arcsin(1/1.5) = 41.8103149°, arctan(1.5) = 56.3099325°
        const auto critOut = solveLabCase("\\sin\\theta_c = \\frac{n_2}{n_1}",
                                          {{"n_1", 1.5}, {"n_2", 1.0}}, "theta_c", "deg");
        CHECK(critOut.ok && near(critOut.value, 41.8103149, 1e-5));
        const auto tirImpossible = solveLabCase("\\sin\\theta_c = \\frac{n_2}{n_1}",
                                                {{"n_1", 1.0}, {"n_2", 1.5}}, "theta_c", "deg");
        CHECK(!tirImpossible.ok);
        const auto brewsterOut = solveLabCase("\\tan\\theta_B = \\frac{n_2}{n_1}",
                                              {{"n_1", 1.0}, {"n_2", 1.5}}, "theta_B", "deg");
        CHECK(brewsterOut.ok && near(brewsterOut.value, 56.3099325, 1e-5));

        // 3. Near-grazing incidence: sin(theta) = 0.995 -> 84.2680320°, sin(theta) = 0.999 -> 87.4374413°
        const auto grazing995 = solveLabCase("\\sin\\theta = 0.995", {}, "theta", "deg");
        CHECK(grazing995.ok && near(grazing995.value, 84.2680320, 1e-5));
        const auto grazing999 = solveLabCase("\\sin\\theta = 0.999", {}, "theta", "deg");
        CHECK(grazing999.ok && near(grazing999.value, 87.4374413, 1e-5));

        // 4. Thin lens: real image (f=0.10, d_o=0.30 -> d_i=0.15), virtual image (f=0.20, d_o=0.10 -> d_i=-0.20),
        //    and diverging focal length (d_o=0.30, d_i=-0.10 -> f=-0.15)
        const auto lensReal = solveLabCase("\\frac{1}{f} = \\frac{1}{d_o} + \\frac{1}{d_i}",
                                           {{"f", 0.10}, {"d_o", 0.30}}, "d_i");
        CHECK(lensReal.ok && near(lensReal.value, 0.15, 1e-9));
        const auto lensVirtual = solveLabCase("\\frac{1}{f} = \\frac{1}{d_o} + \\frac{1}{d_i}",
                                              {{"f", 0.20}, {"d_o", 0.10}}, "d_i");
        CHECK(lensVirtual.ok && near(lensVirtual.value, -0.20, 1e-9));
        const auto lensDiverging = solveLabCase("\\frac{1}{f} = \\frac{1}{d_o} + \\frac{1}{d_i}",
                                                {{"d_o", 0.30}, {"d_i", -0.10}}, "f");
        CHECK(lensDiverging.ok && near(lensDiverging.value, -0.15, 1e-9));

        // 5. Newton's rings: r_m = sqrt(4 * 600e-9 * 1 / 1) = 1.5491933e-3 m, inverse m = 9 for r_m = 2.32379e-3 m
        const auto ringsAir = solveLabCase("r_m = \\sqrt{\\frac{m\\lambda R}{n}}",
                                           {{"m", 4.0}, {"lambda", 600e-9}, {"R", 1.0}, {"n", 1.0}}, "r_m");
        CHECK(ringsAir.ok && near(ringsAir.value, std::sqrt(2.4e-6), 1e-11));
        const auto ringsOrder = solveLabCase("r_m = \\sqrt{\\frac{m\\lambda R}{n}}",
                                             {{"r_m", 3.0 * std::sqrt(600e-9)}, {"lambda", 600e-9}, {"R", 1.0}, {"n", 1.0}}, "m");
        CHECK(ringsOrder.ok && near(ringsOrder.value, 9.0, 1e-6));

        // 6. Double-slit fringe spacing: Delta_y = 632.8e-9 * 1.5 / 0.25e-3 = 3.7968e-3 m (3.7968 mm)
        const auto doubleSlit = solveLabCase("\\Delta y = \\frac{\\lambda L}{d}",
                                             {{"lambda", 632.8e-9}, {"L", 1.5}, {"d", 0.25e-3}}, "Delta_y");
        CHECK(doubleSlit.ok && near(doubleSlit.value, 3.7968e-3, 1e-10));

        // 7. Malus' law forward & inverse: I = 12 * cos^2(30°) = 9, I_0 = 3 / cos^2(60°) = 12, theta = 45° for I=6, I_0=12
        const auto malusFwd = solveLabCase("I = I_0 \\cos^2\\theta",
                                           {{"I_0", 12.0}, {"theta", 30.0 * std::numbers::pi / 180.0}}, "I");
        CHECK(malusFwd.ok && near(malusFwd.value, 9.0, 1e-9));
        const auto malusI0 = solveLabCase("I = I_0 \\cos^2\\theta",
                                          {{"I", 3.0}, {"theta", 60.0 * std::numbers::pi / 180.0}}, "I_0");
        CHECK(malusI0.ok && near(malusI0.value, 12.0, 1e-9));
        const auto malusTheta = solveLabCase("I = I_0 \\cos^2\\theta",
                                             {{"I", 6.0}, {"I_0", 12.0}}, "theta", "deg");
        CHECK(malusTheta.ok && near(malusTheta.value, 45.0, 1e-5));

        // 8. Michelson & Numerical Aperture: Delta_N = 2*15e-6 / 600e-9 = 50, NA = sqrt(1.48^2 - 1.46^2) = 0.2424871
        const auto michelsonOut = solveLabCase("\\Delta N = \\frac{2d}{\\lambda}",
                                               {{"d", 15e-6}, {"lambda", 600e-9}}, "Delta_N");
        CHECK(michelsonOut.ok && near(michelsonOut.value, 50.0, 1e-9));
        const auto fiberNa = solveLabCase("NA = \\sqrt{n_1^2 - n_2^2}",
                                          {{"n_1", 1.48}, {"n_2", 1.46}}, "NA");
        CHECK(fiberNa.ok && near(fiberNa.value, std::sqrt(0.0588), 1e-9));
    }
    // ====================================================================== the six new Figma screens
    {
        namespace WE = WaveExperiments;
        auto has = [](const LcdRegister& r, const std::string& text) { for (const auto& l : r.lines) if (l == text) return true; return false; };
        // --- Newton's rings: λ = 600 nm, R = 1 m, m = 4, n = 1
        auto n = WE::newtonRings({});
        const auto& nr = n.report;
        CHECK(nr.valid && nr.registers[0].title == "REFLECTED DARK RING" && has(nr.registers[0], "rₘ² = R[mλ/n − 2t₀]"));
        CHECK(has(nr.registers[0], " = 4 × 600×10⁻⁹ × 1 / 1") && has(nr.registers[0], " − 2 × 1 × 0×10⁻⁹") && has(nr.registers[0], " = 2.4000 × 10⁻⁶ m²") && has(nr.registers[0], "r₄ = √(2.4×10⁻⁶) m"));
        CHECK(nr.registers[0].resultLabel == "RADIUS · r₄" && nr.registers[0].resultValue == "1.5492 mm");
        CHECK(nr.registers[1].title == "DIAMETER / FILM THICKNESS" && has(nr.registers[1], "D₄ = 2r₄") && has(nr.registers[1], "t₄ = t₀ + rₘ²/(2R) = mλ/(2n) = 1200 nm"));
        CHECK(has(nr.registers[1], "m = 0 → r₀ = 0 (dark)") && nr.registers[1].resultValue == "3.0984 mm");
        CHECK(nr.notices[0].title == "Interpretation" && nr.notices[1].title == "Input guard");
        CHECK(near(n.chart.curve.back().second / n.chart.curve.back().first, 0.6, 1e-9) && n.chart.legend.rfind("Slope = λR/n = 0.6000 mm²/order", 0) == 0);
        CHECK(n.chart.marker.size() == 1 && near(n.chart.marker[0].second, 2.4, 1e-9));
        NewtonInput largerRadius; largerRadius.radiusM = 4.0;
        const auto largerRing = WE::newtonRings(largerRadius);
        CHECK(largerRing.report.valid && largerRing.chart.marker.size() == 1);
        CHECK(near(largerRing.chart.marker[0].second, 4.0 * n.chart.marker[0].second, 1e-9));
        CHECK(near(std::stod(largerRing.report.registers[0].resultValue),
                   2.0 * std::stod(nr.registers[0].resultValue), 1e-4));
        NewtonInput lifted; lifted.centralGapNm = 600.0;
        const auto liftedRing = WE::newtonRings(lifted);
        CHECK(liftedRing.report.valid && liftedRing.report.parameters.size() >= 5);
        CHECK(liftedRing.report.registers[0].resultValue == "1.0954 mm");
        CHECK(near(liftedRing.chart.marker[0].second, 1.2, 1e-9));
        CHECK(near(liftedRing.chart.curve.front().first, 2.0, 1e-9) && near(liftedRing.chart.curve.front().second, 0.0, 1e-9));
        NewtonInput liftedTransmission; liftedTransmission.transmitted = true; liftedTransmission.centralGapNm = 600.0;
        const auto liftedTransmittedRing = WE::newtonRings(liftedTransmission);
        CHECK(liftedTransmittedRing.report.valid && near(std::stod(liftedTransmittedRing.report.registers[0].resultValue), std::sqrt(1.5), 1e-4));
        CHECK(near(liftedTransmittedRing.chart.marker[0].second, 1.5, 1e-9));
        NewtonInput atGapLimit; atGapLimit.centralGapNm = 1200.0;
        CHECK(WE::newtonRings(atGapLimit).report.valid && WE::newtonRings(atGapLimit).report.registers[0].resultValue == "0.0000 mm");
        NewtonInput noSelectedRing; noSelectedRing.centralGapNm = 1201.0;
        const auto missingRing = WE::newtonRings(noSelectedRing);
        CHECK(missingRing.report.paused && missingRing.report.issues[0].field == FieldIds::newtonCentralGap);
        NewtonInput nb; nb.order = 2.5;
        auto ne = WE::newtonRings(nb);
        CHECK(ne.report.paused && ne.report.issues[0].field == "m" && ne.report.issues[0].message == "Enter an integer m ≥ 0.");
        // --- thin film: λ = 600 nm, n = 1.5, t = 100 nm
        auto f = WE::thinFilm({});
        CHECK(has(f.report.registers[0], "OPD = 2nt·cosθₜ") && has(f.report.registers[0], " = 2 × 1.5 × 100 × cosθₜ") && has(f.report.registers[0], " = 300 nm"));
        CHECK(has(f.report.registers[0], "Δψ = 4πnt·cosθₜ/λ − π = 3.1416 rad") && f.report.registers[0].resultValue == "1.0000");
        CHECK(f.report.registers[1].title == "ONE PHASE REVERSAL" && f.report.registers[1].resultValue == "100.0000 nm" && has(f.report.registers[1], "Dark: 2nt·cosθₜ = qλ"));
        ThinFilmInput dark; dark.thicknessNm = 200;
        CHECK(near(std::stod(WE::thinFilm(dark).report.registers[0].resultValue), 0.0, 1e-9));              // t = λ/(2n): dark
        // first bright thickness follows the phase-reversal branch and the refraction angle
        ThinFilmInput twoRev; twoRev.n2 = 2.0;                                                             // n₀ < n < n₂: both interfaces reverse
        CHECK(WE::thinFilm(twoRev).report.registers[1].resultValue == "200.0000 nm");                       // λ/(2n), not λ/(4n)
        ThinFilmInput oblique; oblique.thetaDeg = 60.0;                                                    // cosθₜ = 0.81650
        CHECK(WE::thinFilm(oblique).report.registers[1].resultValue == "122.4745 nm");                     // λ/(4n·cosθₜ)
        ThinFilmInput obliqueTwo; obliqueTwo.thetaDeg = 60.0; obliqueTwo.n2 = 2.0;
        CHECK(WE::thinFilm(obliqueTwo).report.registers[1].resultValue == "244.9490 nm");                  // λ/(2n·cosθₜ)
        ThinFilmInput atFirst = obliqueTwo; atFirst.thicknessNm = 244.9490;                                // the reported thickness is bright
        CHECK(near(std::stod(WE::thinFilm(atFirst).report.registers[0].resultValue), 1.0, 1e-4));
        // Results, chart marker and chart curve agree for every index ordering, and T = 1 − R.
        for (const double n2 : {1.0, 2.0})
            for (const double lambda : {400.0, 550.0, 700.0})
                for (const double t : {80.0, 250.0, 600.0}) {
                    ThinFilmInput r; r.n2 = n2; r.lambdaNm = lambda; r.thicknessNm = t;
                    ThinFilmInput tr = r; tr.transmission = true;
                    ThinFilmInput col = r; col.colours = true;
                    const auto fr = WE::thinFilm(r), ftr = WE::thinFilm(tr), fcol = WE::thinFilm(col);
                    const double R = thinFilmReflectance(t, 1.0, r.n, n2, lambda, 0.0);
                    CHECK(near(fr.chart.marker.front().second, R, 1e-12));
                    CHECK(near(ftr.chart.marker.front().second, 1.0 - R, 1e-12));
                    CHECK(near(fcol.chart.marker.front().second, R, 1e-12));
                    CHECK(near(std::stod(fr.report.registers[0].resultValue), R, 1e-4));
                    CHECK(near(std::stod(ftr.report.registers[0].resultValue), 1.0 - R, 1e-4));
                }
        // A film in air and the old "substrate = film" preset values give the same R; only the former has a bottom surface.
        CHECK(near(thinFilmReflectance(100.0, 1.0, 1.333, 1.0, 600.0, 0.0), thinFilmReflectance(100.0, 1.0, 1.333, 1.333, 600.0, 0.0), 1e-12));
        ThinFilmInput noRay; noRay.n = 0.5; noRay.thetaDeg = 89.9;                                         // sin θₜ > 1: the ray never enters the film
        CHECK(WE::thinFilm(noRay).report.registers[1].resultValue == "—");
        // --- diffraction grating: N = 5000 lines/cm, λ = 600 nm, m = +1, M = 20
        auto g = WE::grating({});
        CHECK(has(g.report.registers[0], "d = 0.01 / N") && has(g.report.registers[0], " = 0.01 / 5000 m") && has(g.report.registers[0], " = 2.0000 × 10⁻⁶ m"));
        CHECK(has(g.report.registers[0], "sin θ₊₁ = 600 nm / 2000 nm = 0.3") && g.report.registers[0].resultLabel == "ORDER +1 ANGLE" && g.report.registers[0].resultValue == "+17.4576°");
        CHECK(has(g.report.registers[1], "|m| ≤ floor(d/λ) = 3") && has(g.report.registers[1], "m = -3, -2, -1, 0, 1, 2, 3") && g.report.registers[1].resultValue == "7 orders");
        CHECK(g.report.notices[0].body.find("-2 @ -36.87°") != std::string::npos && g.report.notices[0].body.find("+3 @ +64.16°") != std::string::npos);
        CHECK(g.report.notices[0].body.find("0 @ 0.00°") != std::string::npos && g.report.notices[0].body.find("no real angle for m < -3 or m > +3") != std::string::npos);
        CHECK(WE::allowedGratingOrders(5000, 600, 0).size() == 7 && near(WE::gratingIntensity(0, 5000, 600, 20), 1.0) && WE::gratingIntensity(5, 5000, 600, 20) < 0.1);
        CHECK(near(WE::gratingIntensity(17.4576, 5000, 600, 20), 1.0, 1e-3));                              // the +1 order is a principal maximum
        GratingInput g4; g4.order = 4;
        auto ge = WE::grating(g4);
        CHECK(ge.report.paused && ge.report.issues[0].field == "m" && ge.report.issues[0].message == "No real angle: |mλ/d − sin θᵢ| > 1.");
        GratingInput g4Oblique; g4Oblique.order = 4; g4Oblique.incidenceDeg = 30;
        CHECK(WE::grating(g4Oblique).report.valid);  // the incident angle makes this selected order propagate
        GratingInput g6Oblique; g6Oblique.order = 6; g6Oblique.incidenceDeg = 30;
        const auto g6ObliqueReport = WE::grating(g6Oblique);
        CHECK(g6ObliqueReport.report.paused && g6ObliqueReport.report.issues[0].message == "No real angle: |mλ/d − sin θᵢ| > 1.");
        GratingInput g0; g0.order = 0;
        CHECK(WE::grating(g0).report.registers[0].resultValue == "0.0000°");
        // the working line carries the sign of m, so it leads to the signed angle the register prints
        CHECK(has(WE::grating(g0).report.registers[0], "sin θ₀ = 0 nm / 2000 nm = 0"));
        GratingInput gneg; gneg.order = -1;
        const ModelReport gnegr = WE::grating(gneg);
        CHECK(has(gnegr.report.registers[0], "sin θ₋₁ = −600 nm / 2000 nm = -0.3") && gnegr.report.registers[0].resultLabel == "ORDER -1 ANGLE" && gnegr.report.registers[0].resultValue == "-17.4576°");
        CHECK(gnegr.report.headline == "θ₋₁ = -17.4576°" && WE::grating({}).report.headline == "θ₊₁ = +17.4576°");
        // --- non-normal incidence: N = 5200, λ = 600, m = 1, θᵢ = 30° → θₘ = -10.83°
        GratingInput gni; gni.linesPerCm = 5200; gni.lambdaNm = 600; gni.order = 1; gni.incidenceDeg = 30;
        auto gnir = WE::grating(gni);
        CHECK(!gnir.report.paused);
        CHECK(near(std::stod(gnir.report.registers[0].resultValue), -10.83, 0.05));
        CHECK(has(gnir.report.registers[0], "d (sin θₘ + sin θᵢ) = mλ"));
        CHECK(has(gnir.report.registers[0], "sin θ₊₁ = 600 nm / 1923.08 nm − sin 30° = -0.188"));   // −0.188 → −10.83°, the printed angle
        GratingInput gni0; gni0.linesPerCm = 5200; gni0.lambdaNm = 600; gni0.order = 0; gni0.incidenceDeg = 30;
        CHECK(has(WE::grating(gni0).report.registers[0], "sin θ₀ = 0 nm / 1923.08 nm − sin 30° = -0.5"));   // the zero order is undeviated
        GratingInput gniNeg; gniNeg.linesPerCm = 5200; gniNeg.lambdaNm = 600; gniNeg.order = -1; gniNeg.incidenceDeg = -30;
        CHECK(has(WE::grating(gniNeg).report.registers[0], "sin θ₋₁ = −600 nm / 1923.08 nm − sin −30° = 0.188"));   // asin(0.188) = +10.83°
        // --- propagated uncertainty on the selected order (N = 5000 lines/cm, λ = 600 nm, m = 1) ---
        // The three derivatives are checked against the closed forms, not against whatever the code
        // happens to return:  sin θ = mλN/100 - sin θᵢ, so
        //   ∂θ/∂λ = m/(d cos θ)   ∂θ/∂N = mλ/(0.01 cos θ)   ∂θ/∂θᵢ = -cos θᵢ / cos θ
        // and 0 must mean "exact", which is what every existing caller relies on.
        {
            CHECK(WE::grating({}).report.headline == "θ₊₁ = +17.4576°");            // no sigma, unchanged
            GratingInput gl; gl.sigmaLambdaNm = 5.0;
            const ModelReport glr = WE::grating(gl);
            CHECK(glr.report.headline == "θ₊₁ = +17.4576° ± 0.150156°");           // ∂θ/∂λ · 5 nm
            // The uncertainty line goes in extraLines, which the local `has` (lines only) does not reach.
            CHECK(std::find(glr.report.registers[0].extraLines.begin(), glr.report.registers[0].extraLines.end(),
                            "σ(θₘ) = 0.150156° (1σ)") != glr.report.registers[0].extraLines.end());
            GratingInput gd; gd.sigmaLinesPerCm = 10.0;
            CHECK(WE::grating(gd).report.headline == "θ₊₁ = +17.4576° ± 0.0360374°");   // ∂θ/∂N · 10 /cm
            GratingInput ga; ga.incidenceDeg = 30; ga.sigmaIncidenceDeg = 0.5;
            CHECK(WE::grating(ga).report.headline == "θ₊₁ = -11.5370° ± 0.441942°");    // ∂θ/∂θᵢ · 0.5°
            // Two sources at once must grow the quadrature sum, never shrink it. Parsed defensively: a
            // missing "±" means the estimate was refused, and std::stod would throw out of the whole
            // suite rather than report one failed check.
            GratingInput gall = gl; gall.sigmaLinesPerCm = 10.0;
            const std::string both = WE::grating(gall).report.headline;
            const std::size_t pm = both.find("\u00b1 ");
            CHECK(pm != std::string::npos);
            if (pm != std::string::npos)
                CHECK(std::stod(both.substr(pm + 3)) > 0.150156);       // > either source alone
            // A negative σ is an input error, reported on its own field, not a silent zero.
            GratingInput gbad; gbad.sigmaLambdaNm = -1.0;
            const ModelReport gbadr = WE::grating(gbad);
            CHECK(gbadr.report.paused && gbadr.report.issues[0].field == std::string(FieldIds::sigmaGratingWavelength));
            // A leg that steps outside N > 0 has no model to differentiate, so the estimate is refused
            // rather than printed from a negative line density (d = 0.01/N is finite there, which is why
            // checking the result alone is not enough). λ stays in its domain, so this isolates the guard.
            GratingInput gear; gear.sigmaLambdaNm = 1e9;                            // step 1e6 nm >> 600 nm
            CHECK(WE::grating(gear).report.headline == "θ₊₁ = +17.4576°");          // refused, no "±"
        }

        // --- order table at oblique incidence: every order gets its own angle (N = 5000, λ = 600, θᵢ = 30°)
        GratingInput go; go.orderList = true; go.incidenceDeg = 30;
        auto gor = WE::grating(go);
        const auto allowed = WE::allowedGratingOrders(5000, 600, 30);
        CHECK(allowed.size() == 7 && allowed.front() == -1 && allowed.back() == 5);
        CHECK(!gor.report.paused && gor.report.registers[0].resultValue == "7 orders" && gor.report.registers[0].lines.size() == 8);
        CHECK(has(gor.report.registers[0], "m = -1 @ -53.13°") && has(gor.report.registers[0], "m = 0 @ -30.00°") && has(gor.report.registers[0], "m = +1 @ -11.54°"));
        CHECK(has(gor.report.registers[0], "m = +2 @ +5.74°") && has(gor.report.registers[0], "m = +3 @ +23.58°") && has(gor.report.registers[0], "m = +4 @ +44.43°"));
        CHECK(has(gor.report.registers[0], "m = +5 @ +90.00°") && has(gor.report.registers[0], "no real angle for m < -1 or m > +5"));
        CHECK(gor.report.headline == "7 orders from -53.13° to +90.00°");
        CHECK(has(gor.report.registers[1], "Δθ(±1) = θ₊₁ − θ₋₁ = 41.59°") && has(gor.report.registers[1], "θ₊₂ − θ₊₁ = 17.28°"));
        CHECK(gor.chart.marker.size() == 7 && near(gor.chart.marker.front().first, -53.13, 0.005) && near(gor.chart.marker.back().first, 90.0, 0.005));
        // every listed angle is asin(mλ/d − sin θᵢ) for an order that allowedGratingOrders accepts
        bool tableMatchesFormula = true;
        for (int k : allowed) {
            const std::string prefix = std::string("m = ") + (k > 0 ? "+" : "") + std::to_string(k) + " @ ";
            const double expected = std::asin(k * 600.0 / 2000.0 - 0.5) * 180.0 / std::acos(-1.0);
            bool found = false;
            for (const auto& l : gor.report.registers[0].lines)
                if (l.rfind(prefix, 0) == 0) { found = true; tableMatchesFormula = tableMatchesFormula && near(std::stod(l.substr(prefix.size())), expected, 0.005); }
            tableMatchesFormula = tableMatchesFormula && found;
        }
        CHECK(tableMatchesFormula);
        // the main tab lists the same signed orders, and its bound is no longer the normal-incidence one
        GratingInput gm; gm.incidenceDeg = 30; gm.order = 1;
        auto gmr = WE::grating(gm);
        CHECK(gmr.report.notices[0].body.find("-1 @ -53.13°, 0 @ -30.00°, +1 @ -11.54°") != std::string::npos);
        CHECK(gmr.report.notices[0].body.find("no real angle for m < -1 or m > +5") != std::string::npos);
        CHECK(has(gmr.report.registers[1], "−1 ≤ mλ/d − sin θᵢ ≤ 1") && has(gmr.report.registers[1], "m = -1, 0, 1, 2, 3, 4, 5"));
        // --- orders without a real angle are not listed (d/λ = 1, θᵢ = 80° → only m = 0 and +1)
        GratingInput gone; gone.orderList = true; gone.linesPerCm = 1e7 / 600.0; gone.incidenceDeg = 80;        // d = 600 nm
        auto goner = WE::grating(gone);
        CHECK(goner.report.registers[0].resultValue == "2 orders" && goner.report.registers[0].lines.size() == 3);
        CHECK(has(goner.report.registers[0], "m = 0 @ -80.00°") && has(goner.report.registers[0], "m = +1 @ +0.87°"));
        CHECK(has(goner.report.registers[1], "Δθ(±1): order -1 has no real angle") && has(goner.report.registers[1], "order +2 has no real angle"));
        GratingInput gtwo; gtwo.orderList = true; gtwo.linesPerCm = 1e7 / 900.0;                               // d = 900 nm → d/λ = 1.5
        auto gtwor = WE::grating(gtwo);
        CHECK(gtwor.report.registers[0].resultValue == "3 orders" && has(gtwor.report.registers[1], "order +2 has no real angle"));
        // --- long lists keep both ends (N = 1000 lines/cm → d/λ = 16.67 → 33 orders)
        GratingInput gmany; gmany.orderList = true; gmany.linesPerCm = 1000;
        auto gmanyr = WE::grating(gmany);
        CHECK(gmanyr.report.registers[0].resultValue == "33 orders" && gmanyr.report.registers[0].lines.size() == 14);
        CHECK(has(gmanyr.report.registers[0], "… %MORE%(21) more") && has(gmanyr.report.registers[0], "m = -16 @ -73.74°") && has(gmanyr.report.registers[0], "m = +16 @ +73.74°"));
        // --- boundary: m = 4, N = 5200, λ = 600, θᵢ = 0 → |mλ/d| = 1.248 > 1 → error
        GratingInput gb; gb.linesPerCm = 5200; gb.lambdaNm = 600; gb.order = 4;
        auto gbr = WE::grating(gb);
        CHECK(gbr.report.paused && gbr.report.issues[0].field == "m");
        // --- λ₂ spectral separation: N = 5000, λ₁ = 600, λ₂ = 400, m = 1
        GratingInput g2; g2.linesPerCm = 5000; g2.lambdaNm = 600; g2.lambda2Nm = 400; g2.order = 1;
        auto g2r = WE::grating(g2);
        CHECK(!g2r.report.paused);
        CHECK(!g2r.chart.curve2.empty());
        CHECK(g2r.chart.legend2.find("400 nm") != std::string::npos);
        CHECK(has(g2r.report.registers[0], "λ₂ = 400 nm · sin θ₂ = 400 nm / 2000 nm = 0.2"));
        GratingInput cappedSecond = g2; cappedSecond.lambda2Nm = 2.0; // d/λ₂ = 1000 is the inclusive 2001-order limit
        const auto cappedSecondReport = WE::grating(cappedSecond);
        CHECK(!cappedSecondReport.report.paused &&
              WE::allowedGratingOrders(5000, 2.0, 0).size() == 2001);
        GratingInput tooDenseSecond = g2; tooDenseSecond.lambda2Nm = 1.0; // d/λ₂ = 2000 exceeds the 2001-order cap
        const auto tooDenseSecondReport = WE::grating(tooDenseSecond);
        CHECK(tooDenseSecondReport.report.paused &&
              tooDenseSecondReport.report.issues[0].field == FieldIds::gratingLambda2 &&
              tooDenseSecondReport.report.issues[0].message.find("Increase λ₂ or line density N to lower d/λ₂") != std::string::npos);
        GratingInput underflowSecond = g2; underflowSecond.lambda2Nm = 1e-320; // λ₂ converts to zero metres
        const auto underflowSecondReport = WE::grating(underflowSecond);
        CHECK(underflowSecondReport.report.paused &&
              underflowSecondReport.report.issues[0].field == FieldIds::gratingLambda2 &&
              underflowSecondReport.report.issues[0].message.find("non-finite") != std::string::npos);
        GratingInput tooSparseSecond; tooSparseSecond.linesPerCm = 1e306;
        tooSparseSecond.lambda2Nm = 1e308; tooSparseSecond.order = 0; // d/λ₂ underflows to zero
        const auto tooSparseSecondReport = WE::grating(tooSparseSecond);
        CHECK(tooSparseSecondReport.report.paused &&
              tooSparseSecondReport.report.issues[0].field == FieldIds::gratingLambda2 &&
              tooSparseSecondReport.report.issues[0].message.find("Decrease λ₂ or line density N to raise d/λ₂") != std::string::npos);
        GratingInput g2o = g2; g2o.incidenceDeg = 30;
        CHECK(has(WE::grating(g2o).report.registers[0], "λ₂ = 400 nm · sin θ₂ = 400 nm / 2000 nm − sin 30° = -0.3"));
        // --- λ₂ order does not propagate: N = 5200, λ₁ = 600, λ₂ = 400, m = 4
        GratingInput g2b; g2b.linesPerCm = 5200; g2b.lambdaNm = 600; g2b.lambda2Nm = 400; g2b.order = 4;
        auto g2br = WE::grating(g2b);
        CHECK(g2br.report.paused);   // λ₁ m=4 doesn't propagate
        // A valid λ₁ order must remain usable when the same m is outside λ₂'s propagation range:
        // the canvas still compares every allowed λ₂ order, not just the selected order.
        GratingInput g2OnlySecondNonPropagating;
        g2OnlySecondNonPropagating.linesPerCm = 5200;
        g2OnlySecondNonPropagating.lambdaNm = 400;
        g2OnlySecondNonPropagating.lambda2Nm = 600;
        g2OnlySecondNonPropagating.order = 4;
        const auto g2OnlySecondNonPropagatingReport = WE::grating(g2OnlySecondNonPropagating);
        CHECK(!g2OnlySecondNonPropagatingReport.report.paused);
        CHECK(g2OnlySecondNonPropagatingReport.chart.curve2.size() == 1801);
        CHECK(g2OnlySecondNonPropagatingReport.chart.marker.size() == 1);
        CHECK(g2OnlySecondNonPropagatingReport.chart.legend2.find("does not propagate") != std::string::npos);
        CHECK(noticeHas(g2OnlySecondNonPropagatingReport,
                        "Selected order m = +4 does not propagate for λ₂"));
        // The Orders-mode canvas compares each wavelength's allowed set independently: λ₁=400 nm
        // has order +4, while λ₂=600 nm allows −3…+3 and must not be reduced to the selected m.
        GratingInput g2OrderComparison = g2OnlySecondNonPropagating;
        g2OrderComparison.orderList = true;
        const auto g2OrderComparisonReport = WE::grating(g2OrderComparison);
        const auto g2AllowedOrders = WE::allowedGratingOrders(5200, 600, 0);
        CHECK(!g2OrderComparisonReport.report.paused && g2OrderComparisonReport.report.registers[0].resultValue == "9 orders");
        const std::pair<std::string, std::string> expectedLambda2Parameter{"λ₂", "600 nm"};
        CHECK(g2OrderComparisonReport.report.parameters.back() == expectedLambda2Parameter);
        CHECK(g2AllowedOrders.size() == 7 && g2AllowedOrders.front() == -3 && g2AllowedOrders.back() == 3);
        CHECK(std::find(g2AllowedOrders.begin(), g2AllowedOrders.end(), 4) == g2AllowedOrders.end());
        // --- overlap warning: separation in degrees against the half-width in degrees (Rayleigh)
        // N = 5000 (d = 2000 nm), M = 20, λ₁ = 600 nm: the first minimum is λ/(M·d) = 0.015 away in sin θ,
        // so the half-width is asin(sin θₘ + 0.015) − θₘ: 0.90° at m = 1, 2.05° at m = 3 (64.16°).
        const auto overlap = [](double lambda2Nm, double order, double incidenceDeg = 0, double slits = 20) {
            GratingInput x; x.linesPerCm = 5000; x.lambdaNm = 600; x.lambda2Nm = lambda2Nm; x.slits = slits; x.order = order; x.incidenceDeg = incidenceDeg;
            return WE::grating(x);
        };
        const auto warns = [](const ModelReport& r) { return noticeHas(r, "Overlap warning"); };
        const ModelReport ov = overlap(616.6, 1);                           // 0.499° apart: one merged hump
        CHECK(!ov.report.paused);
        CHECK(noticeHas(ov, "Overlap warning: order m = 1 for λ₁ = 600 nm and λ₂ = 616.6 nm are separated by only 0.50°, less than the 0.90° half-width of the λ₁ peak — peaks may not be resolved."));
        CHECK(!warns(overlap(700, 1)));                                     // 3.03° apart: the dip falls to 4%
        CHECK(warns(overlap(629.9, 1)) && !warns(overlap(630, 1)) && !warns(overlap(630.1, 1)));   // the limit is λ/(mM) = 30 nm
        CHECK(warns(overlap(616.6, -1)) && noticeHas(overlap(616.6, -1), "order m = -1"));
        CHECK(noticeHas(overlap(616.6, 1, 30), "separated by only 0.48°, less than the 0.88°"));   // θᵢ = 30°: −11.54° and −11.05°
        CHECK(noticeHas(overlap(608, 3), "separated by only 1.63°, less than the 2.05°"));          // cos θ widens the peak at 64°
        CHECK(!warns(overlap(616.6, 3)) && !warns(overlap(610, 3)));        // 3.50° and 2.05° apart at m = 3
        CHECK(noticeHas(overlap(616.6, 0), "separated by only 0.00°"));     // the zero orders coincide
        CHECK(noticeHas(overlap(660, 3, 0, 2), "separated by only 17.73°, less than the 25.84°")); // M = 2: the first minimum is past the horizon
        // the boundary is the Rayleigh gap that the resolving-power model reports for the same grating
        GratingResolutionInput res; res.slits = 20; res.order = 1;
        CHECK(WE::gratingResolution(res).report.registers[0].resultValue == "30 nm");
        // --- extreme line density: d/λ past the supported range is refused, never cast to int
        const auto extreme = [](double linesPerCm, double lambdaNm = 600) {
            GratingInput x; x.linesPerCm = linesPerCm; x.lambdaNm = lambdaNm; return WE::grating(x);
        };
        const ModelReport tiny = extreme(1e-6);                            // d/λ = 1.67e10, past INT_MAX
        CHECK(tiny.report.paused && tiny.report.issues[0].field == "N" && tiny.report.issues[0].label == "N");
        CHECK(tiny.report.issues[0].message == "d/λ = 1.66667e+10 is out of range: the model needs 0 < d/λ ≤ 1000. Raise N or lower λ.");
        CHECK(extreme(1e-320).report.paused);                             // d = inf
        CHECK(extreme(std::numeric_limits<double>::max() * 10.0).report.paused);   // N = inf: d = 0
        CHECK(extreme(5000, 1e-320).report.paused && extreme(5000, infinity).report.paused);   // λ underflows to 0, λ = inf
        CHECK(extreme(notANumber).report.paused);
        CHECK(WE::allowedGratingOrders(1e-6, 600, 0).empty() && WE::allowedGratingOrders(1e-320, 600, 0).empty() && WE::allowedGratingOrders(5000, 1e-320, 0).empty());
        // the bound: d/λ = 1001 is refused, 999 is accepted (1999 orders, the list is elided)
        const ModelReport tooDense = extreme(1e7 / (600.0 * 1001.0));
        CHECK(tooDense.report.paused && tooDense.report.issues[0].message == "d/λ = 1001 is out of range: the model needs 0 < d/λ ≤ 1000. Raise N or lower λ.");
        CHECK(WE::allowedGratingOrders(1e7 / (600.0 * 1001.0), 600, 0).empty());
        const ModelReport dense = extreme(1e7 / (600.0 * 999.0));
        CHECK(!dense.report.paused && dense.report.registers[1].resultValue == "1999 orders" && has(dense.report.registers[1], "|m| ≤ floor(d/λ) = 999"));
        CHECK(has(dense.report.registers[1], "m = -999, -998, -997, -996, -995, -994, … %MORE%(1987) more, 994, 995, 996, 997, 998, 999"));
        CHECK(WE::allowedGratingOrders(1e7 / (600.0 * 999.0), 600, 0).size() == 1999);
        // a long list on the main tab keeps both ends, like the order table (N = 1000 lines/cm → 33 orders)
        GratingInput coarse; coarse.linesPerCm = 1000;
        CHECK(has(WE::grating(coarse).report.registers[1], "m = -16, -15, -14, -13, -12, -11, … %MORE%(21) more, 11, 12, 13, 14, 15, 16"));
        // --- single slit: a = 0.1 mm, λ = 500 nm, L = 1 m
        auto s = WE::singleSlit({});
        CHECK(s.report.registers[0].title == "FIRST MINIMUM" && has(s.report.registers[0], "a sin θ₁ = λ") && has(s.report.registers[0], "sin θ₁ = 5×10⁻⁷ / 10⁻⁴"));
        CHECK(has(s.report.registers[0], "θ₁ = asin(0.005)") && s.report.registers[0].resultValue == "0.2865°");
        CHECK(has(s.report.registers[1], "w = 2L tan θ₁") && has(s.report.registers[1], " = 2 × 1 × tan(0.2865°)") && has(s.report.registers[1], " = 0.010000125 m"));
        CHECK(s.report.registers[1].resultValue == "10.0001 mm" && s.report.notices[0].body.find("±5.0001 mm") != std::string::npos);
        CHECK(near(WE::singleSlitIntensity(0, 0.1, 500), 1.0) && near(WE::singleSlitIntensity(0.28648, 0.1, 500), 0.0, 1e-6));
        CHECK(near(s.chart.xMax, 1.2, 1e-9));
        SingleSlitInput sb; sb.widthMm = 0.0001;                                                           // λ/a > 1: no first minimum
        const auto noFirstMinimum = WE::singleSlit(sb);
        CHECK(noFirstMinimum.report.paused &&
              noFirstMinimum.report.issues[0].field == FieldIds::slitWidth &&
              noFirstMinimum.report.issues[0].message.find("λ/a must be < 1") != std::string::npos);
        SingleSlitInput grazing; grazing.widthMm = 0.0005;                                                  // λ/a = 1: first minimum is at infinity
        const auto grazingMinimum = WE::singleSlit(grazing);
        CHECK(grazingMinimum.report.paused &&
              grazingMinimum.report.issues[0].field == FieldIds::slitWidth &&
              grazingMinimum.report.issues[0].message.find("λ/a must be < 1") != std::string::npos);
        SingleSlitInput sparseOrders; sparseOrders.widthMm = 0.001; sparseOrders.geometry = true;           // m=2 is grazing
        const auto sparseGeometry = WE::singleSlit(sparseOrders);
        CHECK(!sparseGeometry.report.paused && sparseGeometry.chart.xMax == 1 && sparseGeometry.chart.curve.size() == 2);
        CHECK(sparseGeometry.report.registers[0].lines[2].find("no finite screen minimum") != std::string::npos);
        // --- β = 0 limit: central maximum is exactly 1.0, not NaN
        CHECK(near(WE::singleSlitIntensity(0.0, 0.1, 500), 1.0, 1e-12));
        CHECK(near(WE::singleSlitIntensity(0.0, 0.05, 700), 1.0, 1e-12));
        CHECK(!std::isfinite(WE::singleSlitIntensity(0.0, 0.1, 0.0)));
        CHECK(!std::isfinite(WE::doubleSlitEnvelopeIntensity(0.0, 0.1, 0.4, 0.0)));
        // --- exact vs small-angle approximation: base case differs negligibly at small angles
        SingleSlitInput exact; exact.widthMm = 0.1; exact.lambdaNm = 500; exact.screenM = 1.0; exact.exactGeometry = true;
        auto se = WE::singleSlit(exact);
        SingleSlitInput approx = exact; approx.exactGeometry = false;
        auto sa = WE::singleSlit(approx);
        CHECK(se.report.registers[1].resultValue == "10.0001 mm");
        CHECK(sa.report.registers[1].resultValue == "10.0000 mm");
        CHECK(has(sa.report.registers[1], "w = ≈ 2L λ/a"));
        // --- wider slit: a = 0.2mm → w ≈ 5mm
        SingleSlitInput wide; wide.widthMm = 0.2; wide.lambdaNm = 500; wide.screenM = 1.0;
        auto sw = WE::singleSlit(wide);
        CHECK(sw.report.registers[1].resultValue == "5.0000 mm");
        // --- narrower slit: a = 0.05mm → w ≈ 20mm
        SingleSlitInput narrow; narrow.widthMm = 0.05; narrow.lambdaNm = 500; narrow.screenM = 1.0;
        auto sn = WE::singleSlit(narrow);
        CHECK(near(std::stod(sn.report.registers[1].resultValue), 20.0010, 0.001));
        // --- longer wavelength: λ = 700nm, a = 0.1mm → w ≈ 14mm
        SingleSlitInput longL; longL.widthMm = 0.1; longL.lambdaNm = 700; longL.screenM = 1.0;
        auto sl = WE::singleSlit(longL);
        CHECK(near(std::stod(sl.report.registers[1].resultValue), 14.0003, 0.001));
        // Moving the screen changes the geometric width but not the angle that sets each minimum.
        SingleSlitInput fartherScreen = exact; fartherScreen.screenM = 2.0;
        const auto farScreen = WE::singleSlit(fartherScreen);
        CHECK(farScreen.report.registers[0].resultValue == se.report.registers[0].resultValue);
        CHECK(near(std::stod(farScreen.report.registers[1].resultValue), 20.00025, 0.0001));
        // --- chart markers: both first minima and the central-maximum peak, labelled through +theta1
        CHECK(s.chart.marker.size() == 3 && near(s.chart.marker[0].first, 0.28648, 1e-4) && near(s.chart.marker[0].second, 0.0)
              && near(s.chart.marker[1].first, -0.28648, 1e-4) && near(s.chart.marker[2].first, 0.0) && near(s.chart.marker[2].second, 1.0));
        CHECK(s.chart.markerLabel.find("first minimum") != std::string::npos);
        CHECK(sparseGeometry.chart.markerLabel.find("first minimum") != std::string::npos);
        // --- first side lobe: the tan(beta) = beta root beta = 4.4934 gives I/I0 = 0.04719 (the "about 4.7%" of the notices)
        {
            const double sinPeak = (4.493409457909064 / std::numbers::pi) * 500e-9 / 1e-4;
            CHECK(near(WE::singleSlitIntensity(std::asin(sinPeak) * 180.0 / std::numbers::pi, 0.1, 500), 0.04719, 2e-4));
        }
        // --- central-lobe zoom narrows the angular frame; the frame never leaves |theta| <= 90 deg however grazing theta1 gets
        SingleSlitInput zoomed; zoomed.centralZoom = true;
        CHECK(near(WE::singleSlit(zoomed).chart.xMax, 0.5, 1e-9));
        SingleSlitInput grazingFrame; grazingFrame.widthMm = 500.0 / 0.9 * 1e-6;          // lambda/a = 0.9, theta1 = 64.2 deg
        const auto gf = WE::singleSlit(grazingFrame);
        CHECK(!gf.report.paused && near(gf.chart.xMax, 90.0, 1e-9) && gf.chart.marker.size() == 3);
        // --- Malus: Iin = 100 W/m² unpolarized, θ = 60°, θ₂ = 0° (middle polarizer aligned
        // with P1, so the three-polarizer result is the two-polarizer one).
        auto p = WE::polarization({});
        CHECK(has(p.report.registers[0], "I₀ = Iᵢₙ / 2 = 50 W/m²") && has(p.report.registers[0], "I₁ = I₀ cos²θ₂ = 50 × cos²(0°) = 50 W/m²") && has(p.report.registers[0], "I = I₁ cos²(θ − θ₂)") && has(p.report.registers[0], "  = 50 × cos²(60°)") && has(p.report.registers[0], "  = 50 × 0.2500"));
        CHECK(p.report.registers.size() == 2);
        CHECK(p.report.registers[0].resultLabel == "ANALYZER OUTPUT" && p.report.registers[0].resultValue == "12.5000 W/m²");
        CHECK(p.report.registers[1].title == "BREWSTER / AIR → GLASS"
              && has(p.report.registers[1], "θB = atan(1.5 / 1.0)")
              && p.report.registers[1].resultValue == "56.3099°");
        CHECK(std::any_of(p.report.parameters.begin(), p.report.parameters.end(), [](const auto& parameter) {
            return parameter.first == "n₁" && parameter.second == "1";
        }));
        CHECK(std::any_of(p.report.parameters.begin(), p.report.parameters.end(), [](const auto& parameter) {
            return parameter.first == "n₂" && parameter.second == "1.5";
        }));
        CHECK(p.report.notices[0].body.find("passes 100% of I₀ and the analyzer passes 25% of that, or 12.5% of the original beam") != std::string::npos);
        PolarizationInput pp; pp.unpolarized = false;
        CHECK(WE::polarization(pp).report.registers[0].resultValue == "25.0000 W/m²");
        // --- three polarizers: crossed P1/analyzer with the middle one at 45° still passes light,
        // where the same crossed pair without it passes none. I = (100/2)·cos²45°·cos²45° = 12.5.
        PolarizationInput three; three.angleDeg = 90; three.middleAngleDeg = 45;
        CHECK(WE::polarization(three).report.registers[0].resultValue == "12.5000 W/m²");
        PolarizationInput crossed; crossed.angleDeg = 90;                    // middle aligned: fully blocked
        CHECK(WE::polarization(crossed).report.registers[0].resultValue == "0.0000 W/m²");
        // I = I₁ cos²(θ − θ₂) with I₁ = 50·cos²30° = 37.5 and θ − θ₂ = 30°: 37.5 × 0.75 = 28.125.
        PolarizationInput mid; mid.angleDeg = 60; mid.middleAngleDeg = 30;
        CHECK(near(std::stod(WE::polarization(mid).report.registers[0].resultValue), 28.125, 1e-4));
        CHECK(near(WE::polarization(mid).chart.marker[0].second, 28.125, 1e-9));   // chart marker is the same number
        PolarizationInput badMid; badMid.middleAngleDeg = 120;
        CHECK(WE::polarization(badMid).report.paused);
        // --- wave plates: a quarter-wave plate at 45° turns P1's linear output circular, so the
        // middle polarizer at θ₂ = 0 passes half of it (I₁ = 25) and the analyzer at 60° a quarter
        // of that (6.25); a half-wave plate at 30° rotates linear light to azimuth 60°, which a
        // middle polarizer at 60° passes whole, while at 45° it turns the light vertical and the
        // aligned middle polarizer blocks it.
        PolarizationInput qwp; qwp.wavePlate = 1; qwp.plateAxisDeg = 45;
        CHECK(WE::polarization(qwp).report.registers[0].resultValue == "6.2500 W/m²");
        CHECK(has(WE::polarization(qwp).report.registers[0], "after plate: circular polarization \u00b7 I = 50 W/m\u00b2 (lossless)"));
        const auto qwpReport = WE::polarization(qwp);
        CHECK(std::any_of(qwpReport.report.parameters.begin(), qwpReport.report.parameters.end(), [](const auto& parameter) {
            return parameter.first == "Plate" && parameter.second == "Quarter-wave";
        }));
        PolarizationInput hwp; hwp.wavePlate = 2; hwp.plateAxisDeg = 30; hwp.middleAngleDeg = 60; hwp.angleDeg = 60;
        CHECK(WE::polarization(hwp).report.registers[0].resultValue == "50.0000 W/m²");
        CHECK(has(WE::polarization(hwp).report.registers[0], "after plate: linear polarization at 60.0000\u00b0 \u00b7 I = 50 W/m\u00b2 (lossless)"));
        PolarizationInput hwpBlock; hwpBlock.wavePlate = 2; hwpBlock.plateAxisDeg = 45;
        CHECK(WE::polarization(hwpBlock).report.registers[0].resultValue == "0.0000 W/m²");
        PolarizationInput badPlate; badPlate.wavePlate = 3;
        CHECK(WE::polarization(badPlate).report.paused);
        // --- Michelson (values derived from the physics; the frame was not read number by number)
        MichelsonInput mi; mi.displacementUm = 0.31640;                                                    // ≈ λ/(2n): one fringe
        auto mm = WE::michelson(mi);
        CHECK(near(std::stod(mm.report.registers[0].resultValue), 1.0, 1e-3) && near(std::stod(mm.report.registers[1].resultValue), 1.0, 1e-3));
        MichelsonInput half; half.displacementUm = 0.1582;                                                 // half a fringe: dark
        CHECK(near(std::stod(WE::michelson(half).report.registers[1].resultValue), 0.0, 1e-3));
        MichelsonInput badm; badm.n = 0.5;
        CHECK(WE::michelson(badm).report.paused);
        // The chart marker must sit ON the curve at the current displacement, on every tab and at
        // negative displacement too: mirror shift Δx, round-trip OPD 2nΔx, phase and intensity all
        // share that one reference (a marker parked near zero while Δx ≠ 0 was the reported defect).
        const auto markerOnCurve = [](const ChartData& chart) {
            if (chart.marker.empty() || chart.curve.empty()) return false;
            double bestDist = 1e18, bestY = 0;
            for (const auto& [x, y] : chart.curve)
                if (std::fabs(x - chart.marker[0].first) < bestDist) { bestDist = std::fabs(x - chart.marker[0].first); bestY = y; }
            return near(chart.marker[0].second, bestY, 0.01);
        };
        CHECK(near(mm.chart.marker[0].first, 0.3164, 1e-9) && markerOnCurve(mm.chart));
        MichelsonInput neg; neg.displacementUm = -1.25;
        const auto negRep = WE::michelson(neg);
        CHECK(near(negRep.chart.marker[0].first, -1.25, 1e-9) && markerOnCurve(negRep.chart));
        MichelsonInput zeroShift; zeroShift.displacementUm = 0.0;
        CHECK(markerOnCurve(WE::michelson(zeroShift).chart));
        MichelsonInput wlMode; wlMode.wavelengthMode = true; wlMode.displacementUm = 1.582; wlMode.fringeCount = 5.0;
        const auto wlRep = WE::michelson(wlMode);
        CHECK(near(wlRep.chart.marker[0].first, 1.582, 1e-9) && markerOnCurve(wlRep.chart));
        CHECK(wlRep.report.headline == "632.8000 nm");
        // --- second mode tabs: Newton transmitted, Michelson fringe count, thin-film transmission
        NewtonInput nt; nt.transmitted = true;
        auto ntr = WE::newtonRings(nt);
        CHECK(ntr.report.registers[0].title == "TRANSMITTED DARK RING" && has(ntr.report.registers[0], "rₘ² = R[(m + ½)λ/n − 2t₀]"));
        CHECK(ntr.report.registers[0].resultValue == "1.6432 mm" && ntr.report.registers[1].resultValue == "3.2863 mm");
        CHECK(near(ntr.chart.marker[0].second, 2.7, 1e-9));                                                // r² at the m + ½ order
        CHECK(ntr.report.registers[0].resultValue != nr.registers[0].resultValue);
        MichelsonInput mf; mf.fringes = true;
        auto fm = WE::michelson(mf);
        CHECK(fm.report.registers[0].title == "FRINGE SPACING" && fm.report.registers[0].resultValue == "316.4000 nm");
        CHECK(fm.report.registers[1].resultValue == "31.6056 fringes" && fm.chart.curve.size() == 601);
        CHECK(near(fm.chart.xMin, -5.0) && near(fm.chart.xMax, 5.0) && near(fm.chart.marker[0].second, 0.1568, 1e-3));
        MichelsonInput oneFringe; oneFringe.fringes = true; oneFringe.displacementUm = 0.3164;             // exactly λ/(2n): back to the same intensity
        CHECK(near(WE::michelson(oneFringe).chart.marker[0].second, 1.0, 1e-3));
        MichelsonInput piez; piez.fringes = true; piez.piezo = true;
        bool piezoScan = false;
        for (const auto& [key, value] : WE::michelson(piez).report.parameters) if (key == "mount" && value == "piezo scan") piezoScan = true;
        CHECK(piezoScan);
        CHECK(fm.report.parameters.back().second == "fringes" && mm.report.parameters.back().second == "displacement");

        // Laser-wavelength mode: λ = 2d/N, with d measured by moving M1.
        MichelsonInput wavelength; wavelength.wavelengthMode = true; wavelength.solveFor = 0;
        wavelength.lambdaNm = 632.8; wavelength.displacementUm = 1.582; wavelength.fringeCount = 5.0;
        const auto wl = WE::michelson(wavelength);
        CHECK(wl.report.valid && wl.report.registers[0].resultValue == "632.8000 nm");
        CHECK(wl.report.registers[1].resultValue == "3164.0000 nm");
        CHECK(hasText(wl.report.registers[1], "Δ = 2d cos θ")
              && hasText(wl.report.registers[1], "Bright: Δ = mλ · dark: Δ = (m + ½)λ"));
        wavelength.solveFor = 1;
        CHECK(WE::michelson(wavelength).report.registers[0].resultValue == "5.0000 fringes");
        wavelength.solveFor = 2;
        CHECK(WE::michelson(wavelength).report.registers[0].resultValue == "1.5820 µm");
        wavelength.displacementUm = 0.0; wavelength.fringeCount = 0.0; wavelength.solveFor = 2;
        const auto zeroGap = WE::michelsonDisplayData(wavelength);
        CHECK(near(zeroGap.pathDifferenceNm, 0.0, 1e-9));
        CHECK(near(zeroGap.normalizedIntensity, 1.0, 1e-9));
        CHECK(near(zeroGap.wrappedPhaseDeg, 0.0, 1e-9));
        CHECK(near(zeroGap.circularIntensity[48 * zeroGap.fieldResolution + 48], 1.0, 1e-9));

        // Reference and neighboring positions: d is mirror motion, Δ=2d, and the equal-path
        // reference is constructive. A quarter-wave mirror move is dark; a half-wave move is bright.
        MichelsonInput reference; reference.displacementUm = 0.0;
        const auto refState = WE::michelsonDisplayData(reference);
        CHECK(near(refState.pathDifferenceNm, 0.0, 1e-12));
        CHECK(near(refState.normalizedIntensity, 1.0, 1e-12));
        CHECK(near(refState.unwrappedPhaseRad, 0.0, 1e-12) && near(refState.wrappedPhaseDeg, 0.0, 1e-12));
        CHECK(WE::michelson(reference).report.registers[0].lines[0].find("signed physical mirror displacement") != std::string::npos);
        MichelsonInput quarter; quarter.displacementUm = 0.1582;       // d=λ/4 -> Δ=λ/2 -> φ=π -> dark
        const auto quarterState = WE::michelsonDisplayData(quarter);
        CHECK(near(quarterState.pathDifferenceNm, 316.4, 1e-9));
        CHECK(near(quarterState.unwrappedPhaseRad, std::numbers::pi, 1e-12));
        CHECK(near(quarterState.wrappedPhaseDeg, 180.0, 1e-9));
        CHECK(near(quarterState.normalizedIntensity, 0.0, 1e-12));
        MichelsonInput halfWave; halfWave.displacementUm = 0.3164;       // d=λ/2 -> Δ=λ -> φ=2π -> bright
        const auto halfWaveState = WE::michelsonDisplayData(halfWave);
        CHECK(near(halfWaveState.pathDifferenceNm, 632.8, 1e-9));
        CHECK(near(halfWaveState.wrappedPhaseDeg, 0.0, 1e-9));
        CHECK(near(halfWaveState.normalizedIntensity, 1.0, 1e-12));
        MichelsonInput reverse; reverse.displacementUm = -0.3164;
        const auto reverseState = WE::michelsonDisplayData(reverse);
        CHECK(near(reverseState.pathDifferenceNm, -632.8, 1e-9));
        CHECK(near(reverseState.fringeCount, -1.0, 1e-12));
        CHECK(near(reverseState.unwrappedPhaseRad, -2.0 * std::numbers::pi, 1e-12));
        CHECK(near(reverseState.wrappedPhaseDeg, 0.0, 1e-9));
        CHECK(near(reverseState.normalizedIntensity, 1.0, 1e-12));   // intensity cannot indicate motion direction
        MichelsonInput negativeQuarter; negativeQuarter.displacementUm = -0.0791; // d=-79.1 nm → Δ=-158.2 nm
        const auto negativeQuarterState = WE::michelsonDisplayData(negativeQuarter);
        CHECK(near(negativeQuarterState.wrappedPhaseDeg, 270.0, 1e-9));
        CHECK(negativeQuarterState.displacementUm < 0.0);

        // The 60:40 splitter is logged and changes physical peak brightness, not normalized contrast.
        MichelsonInput unbalanced = quarter; unbalanced.beamSplitterRatio = 0.60;
        const auto unbalancedState = WE::michelsonDisplayData(unbalanced);
        CHECK(near(unbalancedState.visibility, 1.0, 1e-12));
        CHECK(near(unbalancedState.normalizedIntensity, quarterState.normalizedIntensity, 1e-12));
        CHECK(near(unbalancedState.beamSplitterRatio, 0.60, 1e-12));
        CHECK(near(unbalancedState.peakBrightnessFraction, 0.96, 1e-12));
        const auto unbalancedReport = WE::michelson(unbalanced);
        CHECK(unbalancedReport.report.registers[1].lines[4].find("0.9600 I₀") != std::string::npos);
        CHECK(std::any_of(unbalancedReport.report.parameters.begin(), unbalancedReport.report.parameters.end(),
                          [](const auto& parameter) { return parameter.first == "R:T" && parameter.second == "60.0:40.0"; }));

        // Coherence is a hard cutoff: below Lc the coherent trace remains; at |Δ| >= Lc it is flat 50%.
        MichelsonInput justBelow = quarter; justBelow.coherenceLengthUm = 0.317;
        const auto belowCoherence = WE::michelsonDisplayData(justBelow);
        CHECK(!belowCoherence.lowCoherence && near(belowCoherence.normalizedIntensity, 0.0, 1e-12));
        MichelsonInput atCutoff = quarter; atCutoff.coherenceLengthUm = 0.3164;
        const auto cutoffState = WE::michelsonDisplayData(atCutoff);
        CHECK(cutoffState.lowCoherence && near(cutoffState.normalizedIntensity, 0.5, 1e-12));
        CHECK(WE::michelson(atCutoff).report.statusText == "Low coherence · |Δ| ≥ Lc");
        MichelsonInput whiteAtStage; whiteAtStage.displacementUm = 5.0; whiteAtStage.coherenceLengthUm = 1.5;
        const auto whiteAtCutoff = WE::michelsonDisplayData(whiteAtStage);
        CHECK(whiteAtCutoff.lowCoherence && near(whiteAtCutoff.normalizedIntensity, 0.5, 1e-12));
        MichelsonInput sodiumAtStage; sodiumAtStage.displacementUm = 5.0; sodiumAtStage.coherenceLengthUm = 300.0;
        CHECK(!WE::michelsonDisplayData(sodiumAtStage).lowCoherence); // 10,000 nm OPD < 300,000 nm Lc
        MichelsonInput infiniteCoherence; infiniteCoherence.coherenceLengthUm = 0.0;
        CHECK(!WE::michelsonDisplayData(infiniteCoherence).lowCoherence);

        // Count and wavelength solutions use |d|; a signed movement is preserved for phase, while
        // zero counted fringes is rejected as a singular wavelength measurement.
        MichelsonInput reverseMeasure; reverseMeasure.wavelengthMode = true; reverseMeasure.solveFor = 0;
        reverseMeasure.displacementUm = -1.582; reverseMeasure.fringeCount = 5.0;
        CHECK(WE::michelson(reverseMeasure).report.registers[0].resultValue == "632.8000 nm");
        const auto reverseMeasureState = WE::michelsonDisplayData(reverseMeasure);
        CHECK(near(reverseMeasureState.pathDifferenceNm, -3164.0, 1e-9));
        CHECK(near(reverseMeasureState.fringeCount, 5.0, 1e-12));
        reverseMeasure.solveFor = 1; reverseMeasure.lambdaNm = 632.8;
        CHECK(WE::michelson(reverseMeasure).report.registers[0].resultValue == "5.0000 fringes");
        reverseMeasure.solveFor = 2; reverseMeasure.fringeCount = 5.0;
        CHECK(WE::michelson(reverseMeasure).report.registers[0].resultValue == "1.5820 µm");

        // Counter-based estimates use accumulated absolute travel from the preset start, not the mirror's absolute position.
        MichelsonInput measuredLambda; measuredLambda.wavelengthMode = true; measuredLambda.solveFor = 0;
        measuredLambda.lambdaNm = 500.0; measuredLambda.displacementUm = 1.25;
        measuredLambda.fringeCount = 5.0; measuredLambda.accumulatedTravelUm = 1.25;
        CHECK(WE::michelson(measuredLambda).report.registers[0].resultValue == "500.0000 nm");
        MichelsonInput measuredTravel; measuredTravel.wavelengthMode = true; measuredTravel.solveFor = 2;
        measuredTravel.lambdaNm = 500.0; measuredTravel.displacementUm = 1.75;
        measuredTravel.measurementStartUm = 1.5; measuredTravel.accumulatedTravelUm = 0.25;
        measuredTravel.fringeCount = 1.0;
        const auto travelReport = WE::michelson(measuredTravel);
        CHECK(travelReport.report.registers[0].resultValue == "0.2500 µm");
        const auto travelDisplay = WE::michelsonDisplayData(measuredTravel);
        CHECK(near(travelDisplay.displacementUm, 1.75, 1e-12));
        CHECK(near(travelDisplay.solvedTravelUm, 0.25, 1e-12));
        measuredLambda.measurementReversed = true;
        CHECK(WE::michelson(measuredLambda).report.paused); // λ recovery is only valid for one-way zero-reference travel

        MichelsonInput noFringes; noFringes.wavelengthMode = true; noFringes.solveFor = 0; noFringes.fringeCount = 0.0;
        const auto noFringesReport = WE::michelson(noFringes);
        CHECK(noFringesReport.report.paused && !noFringesReport.report.issues.empty());
        CHECK(noFringesReport.report.issues.front().field == FieldIds::michelsonFringeCount);
        CHECK(noFringesReport.report.issues.front().message.find("N must be greater than zero") != std::string::npos);
        MichelsonInput badRatio; badRatio.beamSplitterRatio = 1.1;
        CHECK(WE::michelson(badRatio).report.paused && WE::michelson(badRatio).report.issues.front().field == FieldIds::michelsonBeamSplitterRatio);

        ThinFilmInput tf; tf.transmission = true;
        auto ft = WE::thinFilm(tf);
        CHECK(ft.report.registers[0].resultLabel == "NORMALIZED TRANSMISSION" && ft.report.registers[0].resultValue == "0.0000");
        CHECK(ft.report.registers[1].title == "NO NET PHASE REVERSAL" && has(ft.report.registers[1], "Dark: 2nt·cosθₜ = (q + ½)λ"));
        CHECK(ft.report.registers[1].resultValue == "100.0000 nm" && has(ft.report.registers[0], "I_t/I_t,max = cos²(2πnt·cosθₜ/λ)"));
        CHECK(near(std::stod(ft.report.registers[0].resultValue) + std::stod(f.report.registers[0].resultValue), 1.0, 1e-9));   // complement
        ThinFilmInput tb; tb.transmission = true; tb.thicknessNm = 200;                                     // 2nt = λ: bright
        CHECK(near(std::stod(WE::thinFilm(tb).report.registers[0].resultValue), 1.0, 1e-9));
        CHECK(near(WE::thinFilm(tb).chart.marker[0].second, 1.0, 1e-9));
        // the transmission curve plots 1 − R against thickness (it used to plot R under the I_t label)
        const ChartData tc = WE::thinFilm(tb).chart;                                                       // x step 1 nm over 0–400 nm
        CHECK(tc.xLabel == "t (nm)" && tc.yLabel == "I_t / I_t,max" && tc.curve.size() == 401);
        CHECK(near(tc.curve[200].first, 200.0, 1e-9) && near(tc.curve[200].second, 1.0, 1e-9));            // t = 200 nm: bright
        CHECK(near(tc.curve[100].second, 0.0, 1e-9) && near(tc.curve[0].second, 1.0, 1e-9));               // t = 100 nm dark, t → 0 bright
        CHECK(near(ft.chart.curve[100].second, 0.0, 1e-9) && near(ft.chart.marker[0].second, 0.0, 1e-9));  // default t = 100 nm: curve meets the marker
        bool transmissionCurveIsComplement = true;
        for (const auto& pt : tc.curve)
            transmissionCurveIsComplement = transmissionCurveIsComplement && near(pt.second, 1.0 - thinFilmReflectance(pt.first, 1.0, 1.5, 1.5, 600.0, 0.0), 1e-12);
        CHECK(transmissionCurveIsComplement);
        CHECK(tc.legend.find("R(λ)") == std::string::npos && tc.legend.find("cos²(2πnt·cosθₜ/λ)") != std::string::npos);
        ThinFilmInput tTwo; tTwo.transmission = true; tTwo.n2 = 2.0; tTwo.thicknessNm = 200;               // two reversals: R(200) = cos²(π) = 1
        const ChartData t2c = WE::thinFilm(tTwo).chart;
        CHECK(near(t2c.curve[200].second, 0.0, 1e-9) && near(t2c.marker[0].second, 0.0, 1e-9));            // was 1.0 on the curve against a 0.0 marker
        CHECK(t2c.legend.find("sin²(2πnt·cosθₜ/λ)") != std::string::npos);
        // t → 0: the limit of the formula, not the helper's "no film" 0.0. With two reversals the reflection curve
        // starts bright and the transmission curve starts dark; the helper alone drew a one-sample spike there.
        ThinFilmInput t2ref; t2ref.n2 = 2.0;
        const ChartData t2rc = WE::thinFilm(t2ref).chart;
        CHECK(near(t2rc.curve[0].first, 0.0, 1e-12) && near(t2rc.curve[0].second, 1.0, 1e-12) && near(t2rc.curve[1].second, 1.0, 1e-3));
        CHECK(near(t2c.curve[0].first, 0.0, 1e-12) && near(t2c.curve[0].second, 0.0, 1e-12) && near(t2c.curve[1].second, 0.0, 1e-3));
        CHECK(near(tc.curve[0].second, 1.0, 1e-12) && near(WE::thinFilm({}).chart.curve[0].second, 0.0, 1e-12));   // one reversal: T(0) = 1, R(0) = 0
        // both branches against the closed form, not against the helper the curve is built from
        const double pi = std::acos(-1.0);
        bool oneReversalCurveIsFormula = true, twoReversalCurveIsFormula = true;
        for (const auto& pt : tc.curve) oneReversalCurveIsFormula = oneReversalCurveIsFormula && near(pt.second, std::pow(std::cos(pi * 2.0 * 1.5 * pt.first / 600.0), 2), 1e-12);
        for (const auto& pt : t2c.curve) twoReversalCurveIsFormula = twoReversalCurveIsFormula && near(pt.second, std::pow(std::sin(pi * 2.0 * 1.5 * pt.first / 600.0), 2), 1e-12);
        CHECK(oneReversalCurveIsFormula && twoReversalCurveIsFormula);
        ThinFilmInput tthi; tthi.transmission = true; tthi.n2 = 1.52;                                       // two reversals on transmission
        CHECK(WE::thinFilm(tthi).report.registers[1].resultValue == "200.0000 nm");                         // first dark = λ/(2n), not λ/(4n)
        ThinFilmInput tto; tto.transmission = true; tto.thetaDeg = 60.0;
        CHECK(WE::thinFilm(tto).report.registers[1].resultValue == "122.4745 nm");                          // first dark = λ/(4n·cosθₜ)
        // --- thin film: n₂-dependent phase reversal (n₂ > n → both reverse → cos²)
        ThinFilmInput n2hi; n2hi.n2 = 1.52;   // oil film on glass: both interfaces reverse
        auto fhi = WE::thinFilm(n2hi);
        CHECK(near(std::stod(fhi.report.registers[0].resultValue), 0.0, 1e-9));   // R(600) = cos²(π/2) = 0
        CHECK(fhi.report.registers[1].title == "TWO PHASE REVERSALS");
        CHECK(fhi.report.registers[1].resultValue == "200.0000 nm");                // first bright = λ/(2n) with two reversals
        // --- thin film: n₂ < n (soap film in air: one reversal → sin², same as base)
        ThinFilmInput n2lo; n2lo.n2 = 1.0;
        auto flo = WE::thinFilm(n2lo);
        CHECK(near(std::stod(flo.report.registers[0].resultValue), 1.0, 1e-9));   // R(600) = sin²(π/2) = 1
        // --- thin film: angle of incidence shifts peaks to shorter λ
        ThinFilmInput ttheta; ttheta.thetaDeg = 30.0;
        auto ft2 = WE::thinFilm(ttheta);
        CHECK(ft2.report.registers[0].resultValue != "1.0000");   // oblique incidence changes R
        // --- thin film: measurement uncertainties propagate into the displayed reflectance
        {
            ThinFilmInput base;                                   // n > n₂: one reversal, oblique, not stationary
            base.lambdaNm = 600; base.n = 1.5; base.n2 = 1.0; base.thicknessNm = 75; base.thetaDeg = 40.0;
            const auto exact = WE::thinFilm(base);
            CHECK(!exact.report.paused && exact.report.headline.find(" ± ") == std::string::npos);   // no sigmas, no ±

            auto withSigmas = [&](auto&& set) { ThinFilmInput in = base; set(in); return WE::thinFilm(in); };

            // Each input on its own must move the headline, and the value must equal a central difference
            // of the same helper the report draws (so the ladder cannot drift from the model).
            const auto dLambda = withSigmas([](ThinFilmInput& i) { i.sigmaLambdaNm = 1.0; });
            const auto dT = withSigmas([](ThinFilmInput& i) { i.sigmaThicknessNm = 1.0; });
            const auto dTheta = withSigmas([](ThinFilmInput& i) { i.sigmaThetaDeg = 1.0; });
            CHECK(dLambda.report.headline.find(" ± ") != std::string::npos);
            CHECK(dT.report.headline.find(" ± ") != std::string::npos);
            CHECK(dTheta.report.headline.find(" ± ") != std::string::npos);

            const double h = 1e-5;
            const auto helper = [](double t, double n, double n2, double lam, double th) {
                return thinFilmReflectance(t, 1.0, n, n2, lam, th);
            };
            const double r0 = helper(75, 1.5, 1.0, 600, 40);
            CHECK(near(r0, 0.764785955, 1e-9));                    // the operating point the sigmas below describe
            const double dR_dt = (helper(75 + h, 1.5, 1.0, 600, 40) - helper(75 - h, 1.5, 1.0, 600, 40)) / (2 * h);
            CHECK(near(dR_dt, 1.203910e-02, 1e-6));               // the derivative the report's ± is built from

            // n₂ has no first-order effect here: the reversal branch, not the index value, sets R.
            const auto dN2 = withSigmas([](ThinFilmInput& i) { i.sigmaN2 = 0.01; });
            CHECK(dN2.report.headline.find(" ± ") == std::string::npos);

            // Reported sigmas appear in the parameter block, so the export carries them.
            bool listed = false;
            for (const auto& [name, value] : dT.report.parameters) if (name == "σ(t)") listed = true;
            CHECK(listed);

            // The Colours tab shows a swatch rather than a reflectance, so it carries no ± — but the
            // uncertainties still reach the record, because they are part of the measurement.
            ThinFilmInput coloursIn = base; coloursIn.colours = true; coloursIn.sigmaThicknessNm = 1.0;
            const auto coloursReport = WE::thinFilm(coloursIn);
            CHECK(coloursReport.report.headline.find(" ± ") == std::string::npos);
            bool coloursListed = false;
            for (const auto& [name, value] : coloursReport.report.parameters) if (name == "σ(t)") coloursListed = true;
            CHECK(coloursListed);

            // A negative sigma is rejected by the input guard instead of producing "nan".
            ThinFilmInput negative = base; negative.sigmaThicknessNm = -1.0;
            const auto bad = WE::thinFilm(negative);
            CHECK(bad.report.paused && bad.report.issues[0].field == std::string(FieldIds::sigmaFilmThickness));
        }
        // --- thin film: zero-thickness guard
        ThinFilmInput zeroT; zeroT.thicknessNm = 0;
        auto fz = WE::thinFilm(zeroT);
        CHECK(fz.report.paused && fz.report.issues[0].field == "t");              // zero thickness is rejected before evaluation
        // --- second mode tabs: grating orders, single-slit geometry, Brewster reflectance
        GratingInput gl; gl.orderList = true;
        auto glr = WE::grating(gl);
        CHECK(glr.report.registers[0].title == "ORDER TABLE" && glr.report.registers[0].resultValue == "7 orders");
        CHECK(has(glr.report.registers[0], "m = 0 @ 0.00°") && has(glr.report.registers[0], "m = -2 @ -36.87°") && has(glr.report.registers[0], "m = +2 @ +36.87°"));
        CHECK(has(glr.report.registers[0], "no real angle for m < -3 or m > +3") && glr.report.registers[1].resultValue == "3.3333");
        CHECK(has(glr.report.registers[1], "Δθ(±1) = θ₊₁ − θ₋₁ = 34.92°") && has(glr.report.registers[1], "θ₊₂ − θ₊₁ = 19.41°"));
        CHECK(glr.chart.marker.size() == 7 && glr.report.headline == "7 orders from -64.16° to +64.16°");
        CHECK(g.report.parameters.back().second == "transmission");
        SingleSlitInput sg; sg.geometry = true;
        auto sgr = WE::singleSlit(sg);
        CHECK(sgr.report.registers[0].title == "MINIMA ON THE SCREEN" && sgr.report.registers[0].resultValue == "5.0001 mm");
        CHECK(has(sgr.report.registers[0], "y₂ = ±10.0005 mm") && sgr.report.registers[1].resultValue == "7.1517 mm");
        CHECK(near(sgr.chart.marker[0].second, 5.0001, 1e-4) && sgr.chart.curve.size() == 6);
        SingleSlitInput sgApprox; sgApprox.geometry = true; sgApprox.exactGeometry = false;
        const auto approximateGeometry = WE::singleSlit(sgApprox);
        CHECK(approximateGeometry.report.registers[0].resultValue == "5.0000 mm" &&
              approximateGeometry.report.registers[1].resultValue == "7.1515 mm");
        CHECK(approximateGeometry.report.registers[1].lines[0].find("w ≈ 2L λ/a") != std::string::npos);
        CHECK(s.report.parameters.back().second == "intensity");
        PolarizationInput pb; pb.brewster = true;
        auto pbr = WE::polarization(pb);
        CHECK(pbr.report.registers[0].resultValue == "56.3099°" && pbr.report.registers[1].resultValue == "0.1479");
        CHECK(has(pbr.report.registers[1], "R_p(θᵢ) = 0.0000   (p-polarized)"));
        CHECK(pbr.chart.marker.size() == 2 && near(pbr.chart.marker[0].second, 0.0, 1e-12) &&
              near(pbr.chart.marker[0].first, 56.3099, 1e-3));
        PolarizationInput invalidBrewsterIncidence = pb;
        invalidBrewsterIncidence.incidenceAngleDeg = 91.0;
        const auto invalidBrewster = WE::polarization(invalidBrewsterIncidence);
        CHECK(invalidBrewster.report.paused &&
              invalidBrewster.report.issues[0].field == FieldIds::polarIncidenceAngle);
        PolarizationInput ignoredMalusInputs = pb;
        ignoredMalusInputs.incidentIntensity = std::numeric_limits<double>::quiet_NaN();
        ignoredMalusInputs.angleDeg = std::numeric_limits<double>::quiet_NaN();
        ignoredMalusInputs.middleAngleDeg = std::numeric_limits<double>::quiet_NaN();
        ignoredMalusInputs.sigmaAngleDeg = std::numeric_limits<double>::quiet_NaN();
        CHECK(!WE::polarization(ignoredMalusInputs).report.paused);
        PolarizationInput ignoredBrewsterAngle;
        ignoredBrewsterAngle.incidenceAngleDeg = std::numeric_limits<double>::quiet_NaN();
        CHECK(!WE::polarization(ignoredBrewsterAngle).report.paused);
        PolarizationInput matchedMedia = pb;
        matchedMedia.n1 = matchedMedia.n2 = 1.0;
        matchedMedia.incidenceAngleDeg = 90.0;
        const auto noInterfaceReflection = WE::polarization(matchedMedia);
        CHECK(noInterfaceReflection.report.registers[0].resultValue == "not unique");
        CHECK(noInterfaceReflection.report.registers[1].resultValue == "0.0000" &&
              !has(noInterfaceReflection.report.registers[1], "total internal reflection"));
        CHECK(noInterfaceReflection.chart.marker.size() == 1 &&
              std::all_of(noInterfaceReflection.chart.curve.begin(), noInterfaceReflection.chart.curve.end(),
                          [](const auto& point) { return point.second == 0.0; }) &&
              std::all_of(noInterfaceReflection.chart.curve2.begin(), noInterfaceReflection.chart.curve2.end(),
                          [](const auto& point) { return point.second == 0.0; }));
        PolarizationInput movedBrewsterRay = pb;
        movedBrewsterRay.incidenceAngleDeg = 30.0;
        const auto movedBrewster = WE::polarization(movedBrewsterRay);
        CHECK(movedBrewster.report.registers[0].resultValue == pbr.report.registers[0].resultValue);
        CHECK(movedBrewster.report.registers[1].resultValue != pbr.report.registers[1].resultValue);
        CHECK(near(movedBrewster.chart.marker[1].first, 30.0, 1e-9));
        PolarizationInput totalInternalReflection; totalInternalReflection.brewster = true;
        totalInternalReflection.n1 = 1.5; totalInternalReflection.n2 = 1.0;
        totalInternalReflection.incidenceAngleDeg = 60.0;
        const auto tirBrewster = WE::polarization(totalInternalReflection);
        CHECK(has(tirBrewster.report.registers[1], "total internal reflection") &&
              tirBrewster.report.registers[1].resultValue == "1.0000");
        PolarizationInput criticalBrewster = totalInternalReflection;
        criticalBrewster.incidenceAngleDeg = std::asin(criticalBrewster.n2 / criticalBrewster.n1) *
                                             180.0 / std::numbers::pi;
        const auto atCriticalAngle = WE::polarization(criticalBrewster);
        CHECK(!has(atCriticalAngle.report.registers[1], "total internal reflection") &&
              atCriticalAngle.report.registers[1].resultValue == "1.0000");
        CHECK(near(pbr.chart.curve.front().second, 0.04, 1e-9) && near(pbr.chart.curve.back().second, 1.0, 1e-6));   // normal incidence → grazing
        CHECK(p.report.parameters.back().second == "malus");
        // --- polarization edge cases: θ = 90° → I = 0 exactly (not floating-point residual)
        PolarizationInput pol90; pol90.angleDeg = 90;
        auto p90 = WE::polarization(pol90);
        CHECK(p90.report.registers[0].resultValue == "0.0000 W/m²");
        // --- unpolarized vs polarized at same settings
        PolarizationInput polUnpol; polUnpol.unpolarized = true; polUnpol.incidentIntensity = 100; polUnpol.angleDeg = 60;
        auto pu = WE::polarization(polUnpol);
        CHECK(pu.report.registers[0].resultValue == "12.5000 W/m²");
        PolarizationInput polPol; polPol.unpolarized = false; polPol.incidentIntensity = 100; polPol.angleDeg = 60;
        auto ppol = WE::polarization(polPol);
        CHECK(ppol.report.registers[0].resultValue == "25.0000 W/m²");
        // --- Brewster angle for water: n₁=1.0, n₂=1.33 → θB ≈ 53.06°
        PolarizationInput pbw; pbw.brewster = true; pbw.n1 = 1.0; pbw.n2 = 1.33;
        auto pbwr = WE::polarization(pbw);
        CHECK(near(std::stod(pbwr.report.registers[0].resultValue.substr(0, pbwr.report.registers[0].resultValue.size() - 1)), 53.06, 0.05));
        // --- Brewster graph includes R_s curve (curve2)
        CHECK(!pbr.chart.curve2.empty());
        CHECK(near(pbr.chart.curve2.front().second, 0.04, 1e-9));  // R_s at normal incidence = ((n1-n2)/(n1+n2))² = 0.04
        // --- invalid refractive indices are Brewster-page inputs; Malus does not consume them
        PolarizationInput badN; badN.brewster = true; badN.n1 = 0; badN.n2 = 1.5;
        CHECK(WE::polarization(badN).report.paused);
        PolarizationInput badN2; badN2.brewster = true; badN2.n1 = 1.0; badN2.n2 = -1.0;
        CHECK(WE::polarization(badN2).report.paused);
        // every screen: the paused report keeps the last valid result
        ReportContext ctx{&nr, "RUN 007"};
        NewtonInput zero; zero.radiusM = 0;
        auto kept = WE::newtonRings(zero, ctx);
        CHECK(kept.report.registers.size() == 2 && kept.report.registers[1].title == "LAST VALID / RUN 007" && kept.report.registers[1].resultValue == "1.5492 mm");
        // number helpers used above
        CHECK(NumberFormat::scientificCompact(5e-7) == "5×10⁻⁷" && NumberFormat::scientificCompact(1e-4) == "10⁻⁴" && NumberFormat::scientificCompact(600e-9) == "6×10⁻⁷");
    }

    // ====================================================================== v2.8 experiment extras
    {
        namespace WE = WaveExperiments;
        namespace TL = ThickLens;
        auto has = [](const LcdRegister& r, const std::string& text) { for (const auto& l : r.lines) if (l == text) return true; return false; };

        // ---- thick lens: power, principal planes and the thin-lens limit
        const TL::Result tl = TL::analyse({});
        CHECK(tl.valid && tl.converging);
        CHECK(near(tl.power, 0.096667, 1e-5) && near(tl.focalLength, 10.3448, 1e-3));
        CHECK(near(tl.h1 + tl.h2, 0.0, 1e-9));                                     // a symmetric biconvex element
        CHECK(near(tl.backFocal, tl.focalLength + tl.h2, 1e-9));                   // BFL is measured from V2
        CHECK(tl.element == "Biconvex (converging)" && !tl.atInfinity && tl.imageFromH2 > 0 && tl.magnification < 0);
        ThickLensInput thin = {}; thin.thickness = 0.0;                            // t = 0 must reduce to the thin lens
        const TL::Result lim = TL::analyse(thin);
        CHECK(near(lim.focalLength, 1.0 / (0.5 * (1.0 / 10.0 - 1.0 / -10.0)), 1e-9));
        CHECK(near(lim.h1, 0.0, 1e-12) && near(lim.h2, 0.0, 1e-12));
        CHECK(near(lim.imageFromH2, TL::thinLensImage(30.0, lim.focalLength), 1e-9));

        // Hand-check the supported signed surface shapes with the same lensmaker equation.
        ThickLensInput concave{}; concave.r1 = -10.0; concave.r2 = +10.0;
        const auto concaveResult = TL::analyse(concave);
        CHECK(concaveResult.valid && concaveResult.element == "Biconcave (diverging)" &&
              !concaveResult.converging && concaveResult.focalLength < 0.0);
        CHECK(near(concaveResult.power, -0.103333333333333, 1e-12) &&
              near(concaveResult.focalLength, -9.67741935483871, 1e-10)); // P₁=P₂=−0.05, t=2 cm
        ThickLensInput planoConvex{}; planoConvex.r2 = 1.0e6;
        const auto planoConvexResult = TL::analyse(planoConvex);
        CHECK(planoConvexResult.valid && planoConvexResult.converging &&
              planoConvexResult.element == "Plano-convex (converging)" &&
              near(planoConvexResult.focalLength, 20.0001866684, 1e-7));
        ThickLensInput planoConcave{}; planoConcave.r1 = -10.0; planoConcave.r2 = -1.0e6;
        const auto planoConcaveResult = TL::analyse(planoConcave);
        CHECK(planoConcaveResult.valid && !planoConcaveResult.converging &&
              planoConcaveResult.element == "Plano-concave (diverging)" &&
              near(planoConcaveResult.focalLength, -20.0002133356, 1e-7));
        ThickLensInput meniscus{}; meniscus.r1 = +10.0; meniscus.r2 = +6.0;
        const auto meniscusResult = TL::analyse(meniscus);
        CHECK(meniscusResult.valid && meniscusResult.element == "Meniscus (diverging)");
        ThickLensInput convergingMeniscus{}; convergingMeniscus.r1 = +6.0; convergingMeniscus.r2 = +10.0;
        const auto convergingMeniscusResult = TL::analyse(convergingMeniscus);
        CHECK(convergingMeniscusResult.valid && convergingMeniscusResult.converging &&
              convergingMeniscusResult.element == "Meniscus (converging)" &&
              near(convergingMeniscusResult.power, 0.038888888888889, 1e-12) &&
              near(convergingMeniscusResult.focalLength, 25.7142857143, 1e-9));
        // Direct substitution: n_rel=1.5, P1=0.05, P2=0.05, P=P1+P2-t*P1*P2/n_rel.
        CHECK(near(tl.power, 0.05 + 0.05 - 2.0 * 0.05 * 0.05 / 1.5, 1e-12));
        CHECK(near(tl.imageFromH2, 1.0 / (1.0 / tl.focalLength - 1.0 / (30.0 + tl.h1)), 1e-12));
        // If the object lies on H₁, the conjugate tends to H₂ (dᵢ → 0, m → +1), not to infinity.
        ThickLensInput onFrontPrincipalPlane = convergingMeniscus;
        onFrontPrincipalPlane.objectDistance = -convergingMeniscusResult.h1;
        const auto atPrincipalPlane = TL::analyse(onFrontPrincipalPlane);
        CHECK(atPrincipalPlane.valid && !atPrincipalPlane.atInfinity &&
              near(atPrincipalPlane.objectFromH1, 0.0, 1e-14) &&
              near(atPrincipalPlane.imageFromH2, 0.0, 1e-14) &&
              near(atPrincipalPlane.magnification, 1.0, 1e-12));
        // Conversely, dₒ from H₁ = f is the actual image-at-infinity condition.
        ThickLensInput atFrontFocus{};
        const auto defaultLens = TL::analyse(atFrontFocus);
        atFrontFocus.objectDistance = defaultLens.focalLength - defaultLens.h1;
        const auto imageAtInfinity = TL::analyse(atFrontFocus);
        CHECK(imageAtInfinity.valid && imageAtInfinity.atInfinity && imageAtInfinity.real);
        // spherical aberration does not vanish when t -> 0: it is the APERTURE that causes it, so a small
        // enough aperture is the only "negligible" case
        CHECK(lim.saClass == "UNDER-CORRECTED");
        ThickLensInput narrow = {}; narrow.diameter = 0.5;
        CHECK(TL::analyse(narrow).saClass == "NEGLIGIBLE");

        // ---- spherical aberration: grows with the aperture squared and points ahead of the paraxial focus
        ThickLensInput small = {}, big = {};
        small.diameter = 2.5; big.diameter = 10.0;
        const double saSmall = TL::analyse(small).longitudinalSa, saBig = TL::analyse(big).longitudinalSa;
        CHECK(near(saBig / saSmall, 16.0, 1e-6));                                  // ΔSA ∝ h²
        CHECK(saSmall < 0 && TL::analyse(big).saClass == "UNDER-CORRECTED");       // marginal rays cross first
        CHECK(near(TL::analyse(big).marginalFocus, TL::analyse(big).backFocal + saBig, 1e-12));

        // ---- invalid elements are refused, not silently calculated
        ThickLensInput window = {}; window.r1 = 1e9; window.r2 = 1e9;
        CHECK(!TL::analyse(window).valid && !TL::analyse(window).error.empty());
        ThickLensInput glass = {}; glass.n = 0.0;
        CHECK(!TL::analyse(glass).valid);

        // ---- the report of the thick-lens screen
        const Report tlr = ER::thickLens({});
        CHECK(tlr.valid && !tlr.paused && tlr.headline == "dᵢ = +15.6049 cm");
        CHECK(tlr.registers[0].title == "THICK-LENS POWER / SI" && has(tlr.registers[0], "f = 1/P = +10.3448 cm"));
        CHECK(tlr.registers[1].title == "PRINCIPAL PLANES / cm" && has(tlr.registers[1], "IMAGE: REAL · INVERTED"));
        CHECK(tlr.notices[0].body.find("UNDER-CORRECTED") != std::string::npos);
        CHECK(tlr.retained.resultValue == "+10.3448 cm" && ER::thickLensSweep({}).rows.size() == 12);
        ThickLensInput bad = {}; bad.thickness = -1.0;
        CHECK(ER::thickLens(bad).paused && ER::thickLens(bad).issues[0].field == "t");
        ThickLensInput badRadius = {}; badRadius.r1 = 0.0;
        CHECK(ER::thickLens(badRadius).paused && ER::thickLens(badRadius).issues[0].field == "r1");
        ThickLensInput badIndex = {}; badIndex.n = 0.0;
        CHECK(ER::thickLens(badIndex).paused && ER::thickLens(badIndex).issues[0].field == "n");
        ThickLensInput noPower = {}; noPower.r1 = 10.0; noPower.r2 = +10.0; noPower.thickness = 0.0;
        const Report noPowerReport = ER::thickLens(noPower);
        CHECK(noPowerReport.paused && noPowerReport.issues.size() == 2 &&
              noPowerReport.issues[0].field == "r1" && noPowerReport.issues[1].field == "r2");
        // ---- thick identities (all verified against ABCD ray-transfer matrices): a plano-convex
        // element is symmetric front-to-back, so FFL magnitude equals BFL within each orientation,
        // while flipping which face is flat moves the principal planes (and each vertex-referenced
        // distance) even though f itself is unchanged.
        {
            ThickLensInput pc; pc.r1 = 10.0; pc.r2 = 1e6; pc.thickness = 2.0;          // curved face first
            ThickLensInput pcFlip; pcFlip.r1 = 1e6; pcFlip.r2 = -10.0; pcFlip.thickness = 2.0;
            const TL::Result flatBack = TL::analyse(pc), flatFront = TL::analyse(pcFlip);
            CHECK(flatBack.valid && flatFront.valid);
            CHECK(near(flatBack.focalLength, flatFront.focalLength, 1e-3));                        // f is flip-invariant
            CHECK(near(flatBack.backFocal, -flatFront.frontFocal, 1e-3));                          // mirror: BFL <-> FFL (frontFocal stores signed F1)
            CHECK(near(-flatBack.frontFocal, flatFront.backFocal, 1e-3));
            CHECK(std::abs(flatBack.backFocal - flatFront.backFocal) > 0.1);                       // the flip does move the planes
            CHECK(near(flatBack.h1 + flatFront.h2, 0.0, 1e-3));                                    // plane offsets mirror (flat side is 1e6, not infinity)
            CHECK(flatBack.element.find("Plano") != std::string::npos);
            // immersed (in water) a biconvex element focuses far longer: n_rel = 1.5/1.333
            ThickLensInput wet; wet.r1 = 10.0; wet.r2 = -10.0; wet.thickness = 2.0; wet.nMedium = 1.333;
            const TL::Result immersed = TL::analyse(wet);
            CHECK(immersed.valid && immersed.focalLength > 39.0 && immersed.focalLength < 42.0);   // n_rel = 1.125 stretches f from 10.34 cm to ~40.4 cm
            CHECK(immersed.element.starts_with("Biconvex"));
        }
        // the second tab: one element, three colours, red focuses further out than blue
        ThickLensInput spec = {}; spec.spectrum = true;
        const Report sr = ER::thickLens(spec);
        CHECK(sr.headline == "f(656.3 nm) = +10.0628 cm");
        CHECK(has(sr.registers[0], "Blue C 486.1 nm: n = 1.52237  f = +9.9118 cm"));
        CHECK(sr.registers[1].title == "ABBE NUMBER / DISPERSION" && near(std::stod(sr.registers[1].resultValue), 64.4, 0.1));

        // ---- thin film: the colour of the film over the whole visible band
        const FilmColour gold = thinFilmColour(100.0, 1.5);
        CHECK(gold.hueNm > 560 && gold.hueNm < 640 && gold.meanReflectance > 0.7);
        CHECK(gold.hex.size() == 7 && gold.hex[0] == '#');
        CHECK(gold.lines.size() == 7 && near(gold.lines[4].reflectance, 1.0, 1e-9));         // 600 nm is a maximum
        const FilmColour pale = thinFilmColour(2000.0, 1.5);
        CHECK(pale.hueNm == 0.0 && thinFilmColourVisibility(2000.0, 1.5) < 0.01);            // thick film: grey
        CHECK(pale.dominantName.empty());                                                    // no wavelength is named for a grey film
        CHECK(thinFilmColourVisibility(100.0, 1.5) > 0.9);                                   // thin film: saturated
        // The named wavelength and the swatch must not contradict each other. A borderline film
        // (visibility just above the old 0.35 cut) used to be labelled by its peak wavelength -
        // "560 nm dominant" - beside a half-desaturated pale swatch. Below the prominence cut no
        // wavelength is named at all; above it, dominantName names the hue's own wavelength and
        // every sample row keeps the name of the wavelength its reflectance was taken at.
        const FilmColour washed = thinFilmColour(525.0, 1.333, 1.333);
        CHECK(thinFilmColourVisibility(525.0, 1.333) < 0.5 && washed.hueNm == 0.0 && washed.dominantName.empty());
        const FilmColour violet = thinFilmColour(200.0, 1.5, 1.5);                            // peak at 400 nm
        CHECK(violet.hueNm == 400.0 && violet.dominantName == "Violet 400 nm");
        CHECK(violet.lines[4].name == "Orange 600 nm");                                      // the 600 nm row is still the 600 nm row
        CHECK(gold.dominantName == "Orange 600 nm");
        CHECK(near(thinFilmReflectance(200.0, 1.0, 400.0), 0.0, 1e-12));                     // 2nt = λ: dark
        ThinFilmInput colours; colours.colours = true;
        const ModelReport cr = WE::thinFilm(colours);
        CHECK(cr.report.headline == "film 100 nm · 600 nm" && cr.report.registers[0].resultValue == "600 nm dominant");
        CHECK(cr.report.registers[1].resultValue == cr.report.parameters[3].second);
        CHECK(cr.chart.curve.size() == 401 && near(cr.chart.curve[0].first, 400.0) && near(cr.chart.curve.back().first, 700.0));
        CHECK(near(cr.chart.marker[0].first, 600.0) && near(cr.chart.marker[0].second, 1.0, 1e-9));       // R(600) = sin²(π/2)
        CHECK(cr.chart.markerLabel == "λ = 600.0000 nm · R = 1.0000");
        // The swatch integrates R(λ) at the chosen angle, so plot and colour move together: at θ = 60°
        // the peak shifts from 600 nm to 490 nm (OPD = 2nt·cosθₜ, cosθₜ = 0.81650) in both.
        ThinFilmInput obliqueColours; obliqueColours.colours = true; obliqueColours.thetaDeg = 60.0;
        const auto ocr = WE::thinFilm(obliqueColours);
        const FilmColour ofc = thinFilmColour(100.0, 1.5, 1.5, 60.0);
        CHECK(ofc.hueNm == 490.0 && ocr.report.headline == "film 100 nm · 490 nm");
        CHECK(near(ocr.chart.marker[0].second, 0.9192, 1e-3));                                            // sin²(π·244.949/600)
        CHECK(thinFilmColour(100.0, 1.5, 1.5).hueNm == 600.0);                                            // θ = 0 unchanged
        double chartPeakNm = 0, chartPeakR = -1;                                                          // plot peak = named hue
        for (const auto& [w, r] : ocr.chart.curve) if (r > chartPeakR) { chartPeakR = r; chartPeakNm = w; }
        CHECK(std::fabs(chartPeakNm - ofc.hueNm) <= 10.0);
        // Marker readouts on the thickness charts name the same numbers as the registers.
        ThinFilmInput transmDefault; transmDefault.transmission = true;
        CHECK(WE::thinFilm({}).chart.markerLabel == "t = 100.0000 nm · I_r/I_r,max = 1.0000");
        CHECK(WE::thinFilm(transmDefault).chart.markerLabel == "t = 100.0000 nm · I_t/I_t,max = 0.0000");
        // Independent sweep: both phase-reversal branches at θ = 30° against the closed form
        // R = sin²(π·2nt·cosθₜ/λ) (one net reversal) and its complement cos² (two), cosθₜ = 0.94281.
        const double piT = std::acos(-1.0);
        for (double lam : {450.0, 532.0, 589.3, 632.8}) {
            ThinFilmInput one; one.lambdaNm = lam; one.n2 = 1.0; one.thetaDeg = 30.0;
            ThinFilmInput two; two.lambdaNm = lam; two.n2 = 2.0; two.thetaDeg = 30.0;
            const double opdT = 2.0 * 1.5 * 100.0 * std::sqrt(1.0 - std::pow(std::sin(30.0 * piT / 180.0) / 1.5, 2));
            const double s2 = std::pow(std::sin(piT * opdT / lam), 2);
            CHECK(near(std::stod(WE::thinFilm(one).report.registers[0].resultValue), s2, 1e-3));
            CHECK(near(std::stod(WE::thinFilm(two).report.registers[0].resultValue), 1.0 - s2, 1e-3));
            ThinFilmInput oneT = one; oneT.transmission = true;                                         // energy: T = 1 − R
            CHECK(near(std::stod(WE::thinFilm(one).report.registers[0].resultValue)
                       + std::stod(WE::thinFilm(oneT).report.registers[0].resultValue), 1.0, 1e-9));
        }
        // No-reversal branch (n < 1 film, n₂ < n): same cos² family as two reversals.
        ThinFilmInput zeroRev; zeroRev.n = 0.9; zeroRev.n2 = 0.8;
        CHECK(near(std::stod(WE::thinFilm(zeroRev).report.registers[0].resultValue), 0.3455, 1e-3));    // cos²(0.3π)
        // The new colour presets land on saturated hues.
        CHECK(thinFilmColour(300.0, 1.333, 1.0).hueNm == 530.0);
        CHECK(thinFilmColour(200.0, 1.5, 1.52).hueNm == 600.0);

        // ---- the observer fit behind every spectral colour in the UI
        // The chromaticity of a monochromatic line, expressed as the dominant channel. The 1931 observer is a
        // well-known shape, so this catches an inverted sigma or a lost red tail rather than pinning exact bytes.
        {
            const auto dominant = [](double nm) {
                const Rgb c = Spectrum::wavelengthToRgb(nm);
                if (c.r >= c.g && c.r >= c.b) return 'R';
                return c.g >= c.b ? 'G' : 'B';
            };
            CHECK(dominant(650.0) == 'R');                       // deep red stays red...
            CHECK(dominant(750.0) == 'R');                       // ...all the way to the red limit
            CHECK(dominant(602.0) == 'R');                       // orange-red, the helium-neon line
            CHECK(dominant(550.0) == 'G');                       // green
            CHECK(dominant(450.0) == 'B');                       // violet
            // Past 700 nm all three tristimulus values collapse toward zero and their residuals stop being
            // reliable: X/Y falls through 1 (green-dominant) and keeps going, which turns a deep-red line green.
            // The fit therefore holds the 700 nm ratio. X/Y must stay put instead of decaying.
            double X = 0, Y = 0, Z = 0;
            Spectrum::cieXyz(700.0, X, Y, Z);
            const double redLimit = X / Y;
            CHECK(Y > 0 && redLimit > 1.0);                       // red still leads green at the limit
            const Rgb deepRed = Spectrum::wavelengthToRgb(760.0);
            CHECK(deepRed.r > deepRed.g * 1.5 && deepRed.b == 0.0);   // firmly red, no blue
            // Out of band there is no colour; a caller tints with something else.
            CHECK(Spectrum::wavelengthToRgb(300.0).zero() && Spectrum::wavelengthToRgb(900.0).zero());
            // A white sample reflects every wavelength: the film colour path must return near-white, not a hue.
            const Rgb white = Spectrum::reflectanceToRgb([](double) { return 1.0; }, 81);
            CHECK(std::min({white.r, white.g, white.b}) > 0.85);
            // A reflectance answering NaN/infinity reads as 0 instead of poisoning the colour.
            CHECK(Spectrum::reflectanceToRgb([](double) { return std::numeric_limits<double>::quiet_NaN(); }).zero());
            CHECK(Spectrum::reflectanceToRgb([](double) { return std::numeric_limits<double>::infinity(); }).zero());
            const Rgb nanRed{std::numeric_limits<double>::quiet_NaN(), 0.0, 0.0};
            CHECK(nanRed.hex() == "#000000");
        }

        // ---- single slit + a second slit: envelope, fringes and the missing order
        CHECK(near(WE::doubleSlitEnvelopeIntensity(0.0, 0.1, 0.4, 500.0), 1.0, 1e-9));
        SingleSlitInput env; env.envelope = true;
        const ModelReport er = WE::doubleSlitEnvelope(env);
        CHECK(er.report.headline == "θ_env = 0.2865°" && er.report.registers[1].resultLabel == "FRINGES INSIDE THE ENVELOPE");
        CHECK(er.report.registers[1].resultValue == "7 bright" && er.report.parameters.back().second == "envelope");
        CHECK(er.chart.marker.size() == 2 && er.chart.markerLabel.find("first slit minimum") != std::string::npos);
        SingleSlitInput envGrazing = env; envGrazing.widthMm = 500.0 / 0.9 * 1e-6;      // lambda/a = 0.9 on the envelope too
        const auto eg = WE::doubleSlitEnvelope(envGrazing);
        CHECK(!eg.report.paused && near(eg.chart.xMax, 90.0, 1e-9));
        CHECK(er.report.notices[0].body.find("m = 4 is missing") != std::string::npos);      // d/a = 4: the 4th fringe vanishes
        SingleSlitInput fractionalEnvelope; fractionalEnvelope.envelope = true; fractionalEnvelope.separationMm = 0.42;
        const ModelReport fractional = WE::doubleSlitEnvelope(fractionalEnvelope);
        CHECK(fractional.report.registers[1].resultValue == "9 bright");                       // orders -4..4 fit for d/a=4.2
        SingleSlitInput enBad; enBad.envelope = true; enBad.separationMm = 0.05;
        CHECK(WE::doubleSlitEnvelope(enBad).report.paused && WE::doubleSlitEnvelope(enBad).report.issues[0].field == "d");
        SingleSlitInput touchingSlits; touchingSlits.envelope = true; touchingSlits.separationMm = touchingSlits.widthMm;
        CHECK(WE::doubleSlitEnvelope(touchingSlits).report.paused);                            // d must be strictly greater than a
        CHECK(near(WE::multiSlitFactor(0.0, 20), 1.0) && near(WE::multiSlitFactor(2 * 3.14159265358979, 20), 1.0, 1e-9));

        // ---- grating resolving power and the free spectral range
        const ModelReport gr = WE::gratingResolution({});
        CHECK(gr.report.headline == "δλ = 5 nm" && gr.report.registers[0].resultValue == "5 nm");
        CHECK(gr.report.registers[1].resultValue == "600 nm" && gr.report.parameters.back().second == "resolution");
        CHECK(near(WE::gratingResolution({}).chart.curve[300].second, 1.0, 1e-3));           // the line peaks at λ
        GratingResolutionInput wide = {}; wide.slits = 240;                                  // twice the lines, half the gap
        CHECK(near(std::stod(std::string(WE::gratingResolution(wide).report.registers[0].resultValue).substr(0, 3)), 2.5, 1e-9));
        GratingResolutionInput highOrder = {}; highOrder.order = 2;
        CHECK(near(std::stod(WE::gratingResolution(highOrder).report.registers[1].resultValue), 300.0, 1e-9));
        GratingResolutionInput impossible = {}; impossible.order = 4;                        // d/λ = 3.33: no 4th order
        CHECK(WE::gratingResolution(impossible).report.paused);
    }

    // ====================================================================== printable report (HTML)
    {
        ReportContent content;
        content.notes = "# Notes\n- n₁ sin θ₁ = **0.5**\n- transmitted";
        ReportSection sec;
        sec.title = "Thin-Film Interference";
        sec.headline = "I_r/I_r,max = 1.0000";
        sec.parameters = {{"λ", "600 nm"}, {"n", "1.5"}};
        LcdRegister reg;
        reg.title = "OPTICAL PATH / PHASE";
        reg.lines = {"OPD = 2nt", " = 300 nm"};
        reg.resultLabel = "NORMALIZED REFLECTION";
        reg.resultValue = "1.0000";
        sec.registers = {reg};
        sec.diagramKey = reportImageKey("diagram", sec.title);
        sec.chartKey = reportImageKey("chart", sec.title);
        content.sections = {sec};
        RunRecord sample;
        sample.id = 1;
        sample.experiment = "Prisms";
        sample.description = "A = 60°";
        sample.result = "δ = 38.5°";
        sample.valid = true;
        content.runs = {sample};

        ReportOptions o;
        o.generated = "13 November 2026 · 02:15";
        o.sessionName = "week-04-optics.phy";
        const std::string html = reportHtml(content, o);
        CHECK(html.find("<h1>PHY104 Laboratory Report</h1>") != std::string::npos);
        CHECK(html.find("PHY104 · OPTICS LABORATORY") != std::string::npos && html.find("LAB REPORT") != std::string::npos);
        CHECK(html.find("GENERATED") != std::string::npos && html.find("SESSION") != std::string::npos);
        CHECK(html.find("week-04-optics.phy") != std::string::npos);
        CHECK(html.find("Figure 1.") != std::string::npos && html.find("Optical diagram") != std::string::npos);
        CHECK(html.find("Figure 2.") != std::string::npos && html.find("Data chart") != std::string::npos);

        ReportOptions runningHeader = o;
        runningHeader.showMasthead = false;
        const std::string printBody = reportHtml(content, runningHeader);
        CHECK(printBody.find("<table class=\"masthead\"") == std::string::npos);
        CHECK(printBody.find("<h1>PHY104 Laboratory Report</h1>") != std::string::npos);
        CHECK(html.find("1. Thin-Film Interference") != std::string::npos && html.find("I_r/I_r,max = 1.0000") != std::string::npos);
        CHECK(html.find("img://diagram-thin-film-interference") != std::string::npos);
        CHECK(html.find("img://chart-thin-film-interference") != std::string::npos);
        CHECK(html.find("width=\"520\"") != std::string::npos);
        CHECK(html.find("NORMALIZED REFLECTION") != std::string::npos && html.find("OPD = 2nt") != std::string::npos);
        CHECK(html.find("<h3>Notes</h3>") != std::string::npos && html.find("<li>n₁ sin θ₁ = <b>0.5</b></li>") != std::string::npos);
        CHECK(html.find("Saved calculations") != std::string::npos && html.find("<td>Prisms</td>") != std::string::npos);
        CHECK(html.find("13 November 2026 · 02:15") != std::string::npos);

        ReportOptions localizedReport = o;
        localizedReport.rightToLeft = true;
        localizedReport.title = "تقرير مختبر PHY104";
        localizedReport.labels.result = "النتيجة";
        localizedReport.labels.sessionNotes = "ملاحظات الجلسة";
        const std::string rtlHtml = reportHtml(content, localizedReport);
        CHECK(rtlHtml.find("<body dir=\"rtl\">") != std::string::npos);
        CHECK(rtlHtml.find("<b>النتيجة</b>") != std::string::npos && rtlHtml.find("<h2>ملاحظات الجلسة</h2>") != std::string::npos);
        CHECK(rtlHtml.find("<h3>Notes</h3>") != std::string::npos); // user Markdown remains as authored

        ReportOptions none = o;
        none.notes = none.registers = none.diagrams = none.charts = none.runs = false;
        const std::string bare = reportHtml(content, none);
        CHECK(bare.find("img://") == std::string::npos && bare.find("NORMALIZED REFLECTION") == std::string::npos);
        CHECK(bare.find("Session notes") == std::string::npos && bare.find("Saved calculations") == std::string::npos);
        CHECK(bare.find("Thin-Film Interference") != std::string::npos && bare.find("Nothing selected yet") == std::string::npos);

        ReportOptions narrow = o;
        narrow.imageWidth = 320;
        CHECK(reportHtml(content, narrow).find("width=\"320\"") != std::string::npos);

        ReportContent risky;                                                    // user text must not break the document
        ReportSection bad;
        bad.title = "A < B & C";
        bad.headline = "\"quoted\"";
        risky.sections = {bad};
        const std::string safe = reportHtml(risky, o);
        CHECK(safe.find("A &lt; B &amp; C") != std::string::npos && safe.find("&quot;quoted&quot;") != std::string::npos);

        CHECK(markdownToHtml("### RUN 007") == "<h5>RUN 007</h5>" && markdownToHtml("# Notes") == "<h3>Notes</h3>");
        CHECK(markdownToHtml("- a\n- b") == "<ul><li>a</li><li>b</li></ul>");
        CHECK(markdownToHtml("use `Ans` here") == "<p>use <span style=\"font-family:monospace\">Ans</span> here</p>");
        CHECK(markdownToHtml("a < b") == "<p>a &lt; b</p>");
        CHECK(markdownToHtml("") .empty());

        // the Notes preview renders ordered lists, code fences, formulas and pictures; the report must too
        CHECK(markdownToHtml("1. a\n2. b") == "<ol><li>a</li><li>b</li></ol>");
        CHECK(markdownToHtml("3. c\n4. d") == "<ol start=\"3\"><li>c</li><li>d</li></ol>");
        CHECK(markdownToHtml("1. a\n- b\n+ c\n\ntext") == "<ol><li>a</li></ol><ul><li>b</li><li>c</li></ul><p>text</p>");
        CHECK(markdownToHtml("2.5 nm is not a list") == "<p>2.5 nm is not a list</p>");
        CHECK(markdownToHtml("```\n$n$ & `x`\n```") == "<pre style=\"font-family:monospace\">$n$ &amp; `x`</pre>");
        CHECK(markdownToHtml("```\nunterminated") == "<pre style=\"font-family:monospace\">unterminated</pre>");

        NoteResources snellNotes;
        CHECK(markdownToHtml("Snell: $n₁ sin θ₁ = n₂ sin θ₂$ and \\(x + 1\\) and **$y$**", &snellNotes)
              == "<p>Snell: <img src=\"img://latex-0\" alt=\"n₁ sin θ₁ = n₂ sin θ₂\"> and <img src=\"img://latex-1\" alt=\"x + 1\"> and <b><img src=\"img://latex-2\" alt=\"y\"></b></p>");
        CHECK((snellNotes.formulas == std::vector<std::string>{"n₁ sin θ₁ = n₂ sin θ₂", "x + 1", "y"}));
        CHECK(snellNotes.formulaTag(1, 120, 24) == "<img src=\"img://latex-1\" width=\"120\" height=\"24\" alt=\"x + 1\">");
        CHECK(snellNotes.formulaText(1) == "<span style=\"font-family:monospace\">x + 1</span>");
        CHECK(markdownToHtml("$$E = mc^2$$", &snellNotes) == "<p style=\"text-align:center; margin:6pt 0\"><img src=\"img://latex-3\" alt=\"E = mc^2\"></p>");
        CHECK(snellNotes.formulas.back() == "E = mc^2");
        CHECK(markdownToHtml("cost $5 and $6", &snellNotes) == "<p>cost $5 and $6</p>");          // the Notes preview leaves these alone too
        CHECK(markdownToHtml("`$x$` stays code", &snellNotes) == "<p><span style=\"font-family:monospace\">$x$</span> stays code</p>");
        CHECK(snellNotes.formulas.size() == 4);

        NoteResources pictures;
        CHECK(markdownToHtml("![diagram](figures/one.png) ![](two.png) ![t](a.png \"title\")", &pictures)
              == "<p><img src=\"img://note-0\" alt=\"diagram\"> <img src=\"img://note-1\" alt=\"image\"> <img src=\"img://note-2\" alt=\"t\"></p>");
        CHECK((pictures.imageSources == std::vector<std::string>{"figures/one.png", "two.png", "a.png"}));
        CHECK((pictures.imageAlts == std::vector<std::string>{"diagram", "", "t"}));
        CHECK(pictures.imageTag(0, 300, 200) == "<img src=\"img://note-0\" width=\"300\" height=\"200\" alt=\"diagram\">");
        CHECK(pictures.imageText(0) == "diagram" && pictures.imageText(1) == "two.png");
        CHECK(markdownToHtml("![a \"q\" <b>](x.png)", &pictures) == "<p><img src=\"img://note-3\" alt=\"a &quot;q&quot; &lt;b&gt;\"></p>");

        // without a place to attach the pictures, formulas and images stay as written
        CHECK(markdownToHtml("$x$ and ![alt](a.png)") == "<p>$x$ and ![alt](a.png)</p>");

        // reportHtml collects what the notes reference, and nothing when the notes are switched off
        ReportContent formulaNotes;
        formulaNotes.notes = "# Optics\n\n$$E = mc^2$$\n\n1. $n₁ sin θ₁$\n2. ![missing](no-such.png)";
        NoteResources collected;
        const std::string withFormulas = reportHtml(formulaNotes, o, &collected);
        CHECK((collected.formulas == std::vector<std::string>{"E = mc^2", "n₁ sin θ₁"}));
        CHECK((collected.imageSources == std::vector<std::string>{"no-such.png"}));
        CHECK(withFormulas.find("<h3>Optics</h3>") != std::string::npos);
        CHECK(withFormulas.find("<p style=\"text-align:center; margin:6pt 0\"><img src=\"img://latex-0\" alt=\"E = mc^2\"></p>") != std::string::npos);
        CHECK(withFormulas.find("<ol><li><img src=\"img://latex-1\" alt=\"n₁ sin θ₁\"></li><li><img src=\"img://note-0\" alt=\"missing\"></li></ol>") != std::string::npos);
        CHECK(withFormulas.find(collected.formulaTag(0)) != std::string::npos && withFormulas.find(collected.imageTag(0)) != std::string::npos);
        NoteResources skipped;
        ReportOptions withoutNotes = o;
        withoutNotes.notes = false;
        reportHtml(formulaNotes, withoutNotes, &skipped);
        CHECK(skipped.formulas.empty() && skipped.imageSources.empty());
        CHECK(reportHtml(formulaNotes, o).find("img://latex-0") == std::string::npos);         // no resources: the Markdown is left alone
        CHECK(reportFileStem("2026-11-13") == "PHY104_report_2026-11-13" && reportFileStem("") == "PHY104_report");
        CHECK(reportImageKey("chart", "Newton's Rings") == "img://chart-newton-s-rings");
    }

    // ====================================================================== measurement uncertainty and weighted fits
    {
        const auto product = propagateUncertainty({2.0, 3.0}, {0.1, 0.2}, [](const std::vector<double>& x) {
            return x[0] * x[1];
        });
        CHECK(product.valid && near(product.value, 6.0));
        CHECK(near(product.standardUncertainty, 0.5));       // sqrt((3·0.1)^2 + (2·0.2)^2)

        const auto ratio = propagateUncertainty({12.0, 4.0}, {0.0, 0.1}, [](const std::vector<double>& x) {
            return x[0] / x[1];
        });
        CHECK(ratio.valid && near(ratio.value, 3.0));
        CHECK(near(ratio.standardUncertainty, 0.075));
        CHECK(!propagateUncertainty({1.0}, {-0.1}, [](const std::vector<double>& x) { return x[0]; }).valid);

        // The step must follow the scale of the input: an absolute floor of 1e-8 is above SI optical scales.
        const double pi = 3.14159265358979323846;
        const double filmThickness = 5.05e-6, filmWavelength = 6e-7, filmSigma = 1e-9;      // metres
        const auto film = propagateUncertainty({filmWavelength}, {filmSigma}, [=](const std::vector<double>& x) {
            return 0.5 * (1.0 + std::cos(4.0 * pi * 1.5 * filmThickness / x[0]));           // thick-film reflectance vs λ
        });
        const double filmPhase = 4.0 * pi * 1.5 * filmThickness / filmWavelength;
        const double filmExact = 2.0 * pi * 1.5 * filmThickness * std::fabs(std::sin(filmPhase)) /
                                 (filmWavelength * filmWavelength) * filmSigma;
        CHECK(film.valid && near(film.standardUncertainty, filmExact, 1e-6 * filmExact));
        const auto reciprocal = propagateUncertainty({5e-8}, {5e-10}, [](const std::vector<double>& x) { return 1.0 / x[0]; });
        CHECK(reciprocal.valid && near(reciprocal.standardUncertainty, 2e5, 1e-4));         // σ/v² = 2e5 m⁻¹
        const auto sinZero = propagateUncertainty({0.0}, {0.1}, [](const std::vector<double>& x) { return std::sin(x[0]); });
        CHECK(sinZero.valid && near(sinZero.standardUncertainty, 0.1, 1e-9));                // v = 0 takes its scale from σ

        // A model that throws where a perturbed input leaves its domain must not take the caller down.
        bool escaped = false;
        try {
            (void)propagateUncertainty({1.0}, {0.1}, [](const std::vector<double>&) -> double { throw std::runtime_error("off the domain"); });
        } catch (...) { escaped = true; }
        CHECK(!escaped);
        const auto oneSided = propagateUncertainty({1.0}, {0.1}, [](const std::vector<double>& x) -> double {
            if (x[0] > 1.0) throw std::domain_error("above 1");
            return x[0];
        });
        CHECK(oneSided.valid && near(oneSided.standardUncertainty, 0.1, 1e-9));              // the low side still gives the derivative
        const auto bothSides = propagateUncertainty({1.0}, {0.1}, [](const std::vector<double>& x) -> double {
            if (std::fabs(x[0] - 1.0) > 1e-9) throw std::domain_error("off the point");
            return x[0];
        });
        CHECK(!bothSides.valid && near(bothSides.value, 1.0));

        // ---- the domain guard: a first-order derivative is only meaningful where the model is smooth.
        // The measured defect: dᵢ = 1/(1/f − 1/dₒ) is nearly flat in f far from the focus and singular
        // at f = dₒ, so σ(f) = 1e7 cm used to return dᵢ = 60 cm ± 90 cm - a ±150 % uncertainty on a
        // quantity that barely depends on f. Nothing about the *result* looks wrong; only the input
        // range says so, which is why the caller names it.
        const auto imagingModel = [](const std::vector<double>& v) {
            const double denominator = 1.0 / v[0] - 1.0 / v[1];
            return std::fabs(denominator) > 1e-15 ? 1.0 / denominator : std::numeric_limits<double>::quiet_NaN();
        };
        const auto imagingDomain = [](const std::vector<double>& v, const std::vector<double>& s) {
            if (v[1] - s[1] <= 0.0) return false;                        // dₒ would not stay positive
            const double reach = std::max(s[0], s[1]);
            if (std::fabs(v[0] - v[1]) <= reach) return false;           // f's range reaches f = dₒ
            return true;
        };
        const auto unguarded = propagateUncertainty({20.0, 30.0}, {1e7, 0.0}, imagingModel);
        CHECK(unguarded.valid && near(unguarded.value, 60.0) && unguarded.standardUncertainty > 80.0);   // the defect, as it was
        const auto guarded = propagateUncertainty({20.0, 30.0}, {1e7, 0.0}, imagingModel, imagingDomain);
        CHECK(!guarded.valid);                                                              // σ is refused, not reported
        // An ordinary σ is untouched by the guard: same number to the last bit, so adding it cannot
        // quietly shift every result that was already right.
        const auto plainOrdinary = propagateUncertainty({20.0, 30.0}, {0.1, 0.1}, imagingModel);
        const auto guardedOrdinary = propagateUncertainty({20.0, 30.0}, {0.1, 0.1}, imagingModel, imagingDomain);
        CHECK(guardedOrdinary.valid && guardedOrdinary.standardUncertainty == plainOrdinary.standardUncertainty);
        // A σ large enough to push dₒ negative is refused for the same reason.
        CHECK(!propagateUncertainty({20.0, 30.0}, {0.0, 1e3}, imagingModel, imagingDomain).valid);
        // The guard is opt-in, so an input that may legitimately be negative is unaffected without one.
        const auto signedInput = propagateUncertainty({-3.0}, {0.5}, [](const std::vector<double>& x) { return x[0] * x[0]; });
        CHECK(signedInput.valid && near(signedInput.value, 9.0) && near(signedInput.standardUncertainty, 3.0));
        // It also applies to the nominal value: an input already outside its domain is not propagated.
        CHECK(!propagateUncertainty({-3.0}, {0.5}, [](const std::vector<double>& x) { return x[0] * x[0]; },
                                    [](const std::vector<double>& v, const std::vector<double>&) { return v[0] > 0.0; }).valid);

        const WeightedLinearFit fit = weightedLinearFit({0, 1, 2, 3}, {1.02, 2.98, 5.03, 6.99}, {0.1, 0.1, 0.1, 0.1});
        CHECK(fit.ok && near(fit.slope, 2.0, 0.03) && near(fit.intercept, 1.0, 0.03));
        CHECK(fit.slopeUncertainty > 0.0 && fit.interceptUncertainty > 0.0);
        CHECK(fit.degreesOfFreedom == 2 && fit.chiSquared >= 0.0 && fit.r2 > 0.99);
        CHECK(near(fit.reducedChiSquared, fit.chiSquared / 2.0, 1e-12));                    // χ²/ν, the fit quality per degree of freedom
        const WeightedLinearFit exactFit = weightedLinearFit({0, 1, 2, 3}, {1, 3, 5, 7}, {0.1, 0.1, 0.1, 0.1});
        CHECK(exactFit.ok && exactFit.reducedChiSquared < 1e-20);                           // a perfect line: χ²/ν ≈ 0
        const WeightedLinearFit twoPoints = weightedLinearFit({0, 1}, {1, 3}, {0.1, 0.1});
        CHECK(twoPoints.ok && twoPoints.degreesOfFreedom == 0 && std::isnan(twoPoints.reducedChiSquared));
        CHECK(!weightedLinearFit({0, 1}, {1, 3}, {0, 0.1}).ok);      // known σy must be positive
        CHECK(std::isnan(weightedLinearFit({0, 1}, {1, 3}, {0, 0.1}).reducedChiSquared));
        const ER::LinearFit reportFit = ER::linearFit({0, 1, 2, 3}, {1.02, 2.98, 5.03, 6.99}, {0.1, 0.1, 0.1, 0.1});
        CHECK(reportFit.ok && reportFit.weighted && near(reportFit.reducedChiSquared, reportFit.chiSquared / 2.0, 1e-12));
        CHECK(std::isnan(ER::linearFit({0, 1, 2, 3}, {1, 3, 5, 7}).reducedChiSquared));     // OLS has no χ²/ν

        RefractionInput refraction; refraction.sigmaN1 = 0.001; refraction.sigmaN2 = 0.001; refraction.sigmaTheta1 = 0.1;
        const Report refractionReport = ER::refraction(refraction);
        CHECK(refractionReport.headline.find(" ± ") != std::string::npos);
        CHECK(hasText(refractionReport.registers[0], "σ(θ₂) = "));
        CHECK(hasText(refractionReport.registers[1], "WEIGHTED FIT · slope = "));
        const DataSeries refractionData = ER::refractionSweep(refraction);
        CHECK(refractionData.rows[6][4] > 0.0 && refractionData.rows[6][5] > 0.0 && refractionData.rows[6][6] > 0.0);
        CHECK(!refractionData.analysis.empty());
        ReportSection uncertaintySection;
        uncertaintySection.title = "Refraction & TIR";
        uncertaintySection.headline = refractionReport.headline;
        uncertaintySection.parameters = refractionReport.parameters;
        uncertaintySection.registers = refractionReport.registers;
        ReportContent uncertaintyReport;
        uncertaintyReport.sections = {uncertaintySection};
        const std::string uncertaintyHtml = reportHtml(uncertaintyReport, ReportOptions{});
        CHECK(uncertaintyHtml.find(" ± ") != std::string::npos && uncertaintyHtml.find("σ(θ₂)") != std::string::npos &&
              uncertaintyHtml.find("WEIGHTED FIT") != std::string::npos);

        ImagingInput imaging; imaging.sigmaF = 0.1; imaging.sigmaS = 0.2; imaging.sigmaH = 0.05;
        const Report imagingReport = ER::imaging(imaging);
        CHECK(imagingReport.headline.find(" ± ") != std::string::npos);
        CHECK(hasText(imagingReport.registers[0], "σ(dᵢ) = ") &&
              hasText(imagingReport.registers[1], "σ(m) = ") && hasText(imagingReport.registers[1], "σ(hᵢ) = "));
        CHECK(ER::imagingSweep(imaging).headers.size() == 5 && ER::imagingSweep(imaging).rows[0][3] > 0.0);

        PrismInput prism; prism.sigmaNPrism = 0.001; prism.sigmaNMedium = 0.0002;
        prism.sigmaApex = 0.02; prism.sigmaIncidence = 0.03;
        const Report prismReport = ER::prism(prism);
        CHECK(prismReport.headline.find(" ± ") != std::string::npos && hasText(prismReport.registers[0], "σ(δ) = "));
        CHECK(ER::prismSweep(prism).headers.size() == 4 && ER::prismSweep(prism).rows[3][3] > 0.0);
        PrismInput prismTir; prismTir.incidence = 0.0; prismTir.sigmaNPrism = 0.001;
        const Report prismTirReport = ER::prism(prismTir);
        bool prismTirShowsTolerance = false;
        for (const auto& [name, value] : prismTirReport.parameters)
            if (name == "n prism" && value.find(" ± ") != std::string::npos) prismTirShowsTolerance = true;
        CHECK(prismTirReport.headline == "δ = no emergent ray" && prismTirShowsTolerance);

        PrismInput dispersive; dispersive.sigmaWavelengthNm = 1.0;
        dispersive.dnPrismDlambda = -0.0002; dispersive.dnMediumDlambda = -0.00005;
        const Report dispersiveReport = ER::prism(dispersive);
        bool checkedDispersiveRatio = false;
        for (const auto& [name, value] : dispersiveReport.parameters) if (name == "n (prism / medium)") {
            checkedDispersiveRatio = true;
            const std::size_t marker = value.find(" ± ");
            CHECK(marker != std::string::npos && near(std::stod(value.substr(marker + 4)), 0.000125, 1e-8));
        }
        CHECK(checkedDispersiveRatio);

        SlitInput uncertainSlit; uncertainSlit.sigmaWavelengthNm = 1.0; uncertainSlit.sigmaSeparationMm = 0.001; uncertainSlit.sigmaScreenM = 0.01;
        const Report slitReport = ER::doubleSlit(uncertainSlit);
        CHECK(slitReport.headline.find(" ± ") != std::string::npos && hasText(slitReport.registers[0], "σ(β) = "));
        CHECK(ER::doubleSlitSweep(uncertainSlit).headers.size() == 3 && ER::doubleSlitSweep(uncertainSlit).rows[9][2] > 0.0);
        SlitInput badTolerance; badTolerance.sigmaScreenM = -0.1;
        CHECK(ER::doubleSlit(badTolerance).paused && ER::doubleSlit(badTolerance).issues[0].field == FieldIds::sigmaScreenDistance);
    }

    // ---------- Michelson fringe shift formula (ΔOPD = 2nΔx) ----------
    {
        namespace WE = WaveExperiments;
        // ΔOPD = 2nΔx: round-trip path change. With n=1 air and Δx=0.3164 µm ≈ λ/(2n),
        // ΔOPD ≈ 632.8 nm = one wavelength → one fringe shift.
        MichelsonInput m1; m1.lambdaNm = 632.8; m1.displacementUm = 0.3164; m1.n = 1.0;
        auto r1 = WE::michelson(m1);
        CHECK(near(std::stod(r1.report.registers[0].resultValue), 1.0, 1e-3));

        // Doubling the mirror travel doubles the OPD and the fringe shift.
        MichelsonInput m2; m2.lambdaNm = 632.8; m2.displacementUm = 0.6328; m2.n = 1.0;
        auto r2 = WE::michelson(m2);
        CHECK(near(std::stod(r2.report.registers[0].resultValue), 2.0, 1e-3));

        // Negative displacement → negative shift (mirror moves toward the beam splitter).
        MichelsonInput m3; m3.lambdaNm = 632.8; m3.displacementUm = -0.3164; m3.n = 1.0;
        auto r3 = WE::michelson(m3);
        CHECK(near(std::stod(r3.report.registers[0].resultValue), -1.0, 1e-3));

        // Higher index n increases the OPD for the same mirror travel (2nΔx).
        MichelsonInput m4; m4.lambdaNm = 632.8; m4.displacementUm = 0.3164; m4.n = 1.5;
        auto r4 = WE::michelson(m4);
        CHECK(near(std::stod(r4.report.registers[0].resultValue), 1.5, 1e-3));

        // One fringe corresponds to mirror travel λ/(2n): with λ=632.8 nm, n=1.5,
        // travel = 632.8/(2×1.5) = 210.93 nm = 0.21093 µm → shift of exactly 1 fringe.
        MichelsonInput m5; m5.lambdaNm = 632.8; m5.displacementUm = 0.21093; m5.n = 1.5;
        auto r5 = WE::michelson(m5);
        CHECK(near(std::stod(r5.report.registers[0].resultValue), 1.0, 1e-3));

        // Detector intensity: I/Imax = (1 + V cos 2πΔN)/(1 + V).
        // At ΔN = 1 (one full fringe), intensity returns to maximum.
        MichelsonInput m6; m6.lambdaNm = 632.8; m6.displacementUm = 0.3164; m6.n = 1.0; m6.visibility = 1.0;
        auto r6 = WE::michelson(m6);
        CHECK(near(std::stod(r6.report.registers[1].resultValue), 1.0, 1e-3));

        // At ΔN = 0.5 (half a fringe), intensity goes to minimum (dark).
        MichelsonInput m7; m7.lambdaNm = 632.8; m7.displacementUm = 0.1582; m7.n = 1.0; m7.visibility = 1.0;
        auto r7 = WE::michelson(m7);
        CHECK(near(std::stod(r7.report.registers[1].resultValue), 0.0, 1e-3));

        // Independent values across wavelengths and indices: ΔOPD = 2nΔx, ΔN = ΔOPD/λ,
        // I = (1 + cos 2πΔN)/2. Hand-derived, not read off the implementation.
        MichelsonInput g1; g1.lambdaNm = 532; g1.displacementUm = 0.2; g1.n = 1.333;        // ΔOPD = 533.2 nm → ΔN = 1.0023
        const auto g1r = WE::michelson(g1);
        CHECK(near(std::stod(g1r.report.registers[0].resultValue), 1.0023, 1e-3));
        CHECK(near(std::stod(g1r.report.registers[1].resultValue), 1.0, 1e-3));
        CHECK(g1r.chart.markerLabel.find("Δx = 0.2000 µm") != std::string::npos);
        MichelsonInput g2; g2.lambdaNm = 450; g2.displacementUm = -0.1; g2.n = 1.62;        // ΔOPD = −324 nm → ΔN = −0.72, I ≈ 0.4063
        const auto g2r = WE::michelson(g2);
        CHECK(near(std::stod(g2r.report.registers[0].resultValue), -0.72, 1e-3));
        CHECK(near(std::stod(g2r.report.registers[1].resultValue), 0.4063, 1e-3));
        CHECK(near(g2r.chart.marker[0].first, -0.1, 1e-9));
        MichelsonInput g3; g3.lambdaNm = 589.3; g3.displacementUm = 0.0; g3.n = 1.5;        // zero travel: no shift, bright
        const auto g3r = WE::michelson(g3);
        CHECK(near(std::stod(g3r.report.registers[0].resultValue), 0.0, 1e-9));
        CHECK(near(std::stod(g3r.report.registers[1].resultValue), 1.0, 1e-9));
        CHECK(g3r.chart.markerLabel == "Δx = 0.0000 µm · I/Imax = 1.0000");
        MichelsonInput g4; g4.lambdaNm = 589.3; g4.displacementUm = -589.3 / 3000.0; g4.n = 1.5;  // Δx = −λ/(2n): negative full fringe
        const auto g4r = WE::michelson(g4);
        CHECK(near(std::stod(g4r.report.registers[0].resultValue), -1.0, 1e-3));
        CHECK(near(std::stod(g4r.report.registers[1].resultValue), 1.0, 1e-3));
        MichelsonInput g5; g5.lambdaNm = 632.8; g5.displacementUm = 0.0; g5.plateThicknessUm = 50; g5.plateIndex = 1.5;
        const auto g5r = WE::michelson(g5);                                                  // ΔOPD_plate = 2(n_p−1)t = 50 000 nm → ΔN = 79.0139
        CHECK(near(std::stod(g5r.report.registers[0].resultValue), 79.0139, 1e-3));
        CHECK(near(std::stod(g5r.report.registers[1].resultValue), 0.9981, 1e-3));
        MichelsonInput g6; g6.lambdaNm = 632.8; g6.displacementUm = 0.1582; g6.coherenceLengthUm = 1.5;
        const auto g6r = WE::michelson(g6);                                                  // |Δ| = 0.3164 µm < Lc, so the coherent half-fringe minimum remains dark
        CHECK(near(std::stod(g6r.report.registers[1].resultValue), 0.0, 1e-9));
        g6.coherenceLengthUm = 0.0;
        CHECK(near(std::stod(WE::michelson(g6).report.registers[1].resultValue), 0.0, 1e-9));
        // Fringe zoom: ±1¼ periods of λ/(2n) travel around the marker; marker stays on the curve.
        MichelsonInput z1; z1.lambdaNm = 632.8; z1.displacementUm = 0.75; z1.fringeZoom = true;
        const auto z1r = WE::michelson(z1);
        CHECK(near(z1r.chart.xMin, 0.3545, 1e-9) && near(z1r.chart.xMax, 1.1455, 1e-9));
        CHECK(z1r.chart.curve.size() == 801 && near(z1r.chart.marker[0].first, 0.75, 1e-9));
        CHECK(z1r.chart.markerLabel.find("Δx = 0.7500 µm") != std::string::npos);
        MichelsonInput z2; z2.lambdaNm = 632.8; z2.displacementUm = 0.0; z2.n = 1.5; z2.fringeZoom = true;
        const auto z2r = WE::michelson(z2);                                                  // half-width 1.25·632.8/(2000·1.5) = 0.26367 µm
        CHECK(near(z2r.chart.xMin, -0.2636666667, 1e-9) && near(z2r.chart.xMax, 0.2636666667, 1e-9));
        MichelsonInput zf; zf.fringes = true; zf.displacementUm = 0.0; zf.fringeZoom = true;
        const auto zfr = WE::michelson(zf);
        CHECK(near(zfr.chart.xMin, -0.3955, 1e-9) && near(zfr.chart.xMax, 0.3955, 1e-9) && zfr.chart.curve.size() == 601);
        MichelsonInput z3; z3.wavelengthMode = true; z3.displacementUm = 1.582; z3.fringeCount = 5.0; z3.fringeZoom = true;
        const auto z3r = WE::michelson(z3);                                                  // Δ = 2d = 3164 nm = 5λ → bright centre
        CHECK(near(z3r.chart.xMin, 1.1865, 1e-9) && near(z3r.chart.xMax, 1.9775, 1e-9));
        CHECK(z3r.chart.curve.size() == 401 && z3r.chart.markerLabel == "d = 1.5820 µm · I/Imax = 1.0000");
        CHECK(z3r.report.headline == "632.8000 nm");
        // Wavelength mode at another line and a tilted view: λ = 2d/N, Δ = 2d cos θ + λ/2.
        MichelsonInput w2; w2.wavelengthMode = true; w2.lambdaNm = 532; w2.displacementUm = 1.064; w2.fringeCount = 4.0;
        const auto w2r = WE::michelson(w2);
        CHECK(w2r.report.headline == "532.0000 nm" && w2r.report.registers[1].resultValue == "2128.0000 nm");
        w2.viewAngleDeg = 30;
        const auto w2t = WE::michelsonDisplayData(w2);
        CHECK(near(w2t.pathDifferenceNm, 2.0 * 1064.0 * std::cos(30.0 * std::numbers::pi / 180.0), 1e-9));

        // Range guard: the fine trim extends the ±5,000 nm coarse travel to ±5,100 nm total.
        MichelsonInput mBad; mBad.lambdaNm = 632.8; mBad.displacementUm = 5.2; mBad.n = 1.0;
        CHECK(WE::michelson(mBad).report.paused);
        MichelsonInput mBad2; mBad2.lambdaNm = 632.8; mBad2.displacementUm = -5.2; mBad2.n = 1.0;
        CHECK(WE::michelson(mBad2).report.paused);

        // Invalid wavelength or index is rejected.
        MichelsonInput mBad3; mBad3.lambdaNm = 0; mBad3.displacementUm = 0.1; mBad3.n = 1.0;
        CHECK(WE::michelson(mBad3).report.paused);
        MichelsonInput mBad4; mBad4.lambdaNm = 632.8; mBad4.displacementUm = 0.1; mBad4.n = 0.5;
        CHECK(WE::michelson(mBad4).report.paused);

        // Fringes tab: count across ±5 µm coarse sweep = 2 × 2n × 5µm / λ.
        MichelsonInput mf; mf.fringes = true; mf.lambdaNm = 632.8; mf.n = 1.0;
        auto fm = WE::michelson(mf);
        double expectedCount = 2 * 1.0 * (10.0 * 1000.0) / 632.8;  // 10 µm sweep total
        CHECK(near(std::stod(fm.report.registers[1].resultValue), expectedCount, 0.01));

        // ---- Item 12: explicit fringe count register (full fringes + fractional) ----
        // Δx = 0.75 µm, λ = 632.8 nm, n = 1 → ΔN = 2×1×0.75×1000/632.8 = 2.3704 fringes
        MichelsonInput mc; mc.lambdaNm = 632.8; mc.displacementUm = 0.75; mc.n = 1.0;
        auto rc = WE::michelson(mc);
        CHECK(near(std::stod(rc.report.registers[0].resultValue), 2.3704, 1e-3));
        // fullFringes = floor(2.3704) = 2, fractional = 0.3704

        // ---- Item 14: V < 1 reduces contrast; minima don't reach zero ----
        MichelsonInput mv; mv.lambdaNm = 632.8; mv.displacementUm = 0.1582; mv.n = 1.0; mv.visibility = 0.5;
        auto rv = WE::michelson(mv);
        // At ΔN = 0.5, phase = π, I/Imax = (1 + 0.5·cos π)/(1+0.5) = 0.5/1.5 = 0.3333
        CHECK(near(std::stod(rv.report.registers[1].resultValue), 0.3333, 1e-3));

        // ---- Hard coherence cutoff: at |Δ| >= Lc, the normalized detector level is 50% ----
        // ΔOPD = 1500 nm = 1.5 µm. Lc = 2.0 µm leaves the coherent fringe unchanged; Lc = 1.5 µm
        // is exactly the cutoff and sets the detector to 0.5 with an explicit low-coherence status.
        MichelsonInput mcl; mcl.lambdaNm = 632.8; mcl.displacementUm = 0.75; mcl.n = 1.0;
        mcl.coherenceLengthUm = 2.0;
        const auto coherentReport = WE::michelson(mcl);
        MichelsonInput mclCutoff = mcl; mclCutoff.coherenceLengthUm = 1.5;
        const auto rcl = WE::michelson(mclCutoff);
        CHECK(near(std::stod(rcl.report.registers[1].resultValue), 0.5, 1e-12));
        CHECK(rcl.report.statusText == "Low coherence · |Δ| ≥ Lc");
        CHECK(std::stod(coherentReport.report.registers[1].resultValue) != 0.5);
        CHECK(std::any_of(rcl.report.registers[1].lines.begin(), rcl.report.registers[1].lines.end(),
                          [](const std::string& line) { return line.find("Hard cutoff:") != std::string::npos; }));

        // ---- Item 15: glass plate OPD: ΔOPD_plate = 2(n_plate−1)t ----
        // t = 10 µm, n_p = 1.5 → ΔOPD_plate = 2×0.5×10 = 10 µm → ΔN adds 10/0.6328 ≈ 15.80 fringes
        MichelsonInput mp; mp.lambdaNm = 632.8; mp.displacementUm = 0.0; mp.n = 1.0;
        mp.plateThicknessUm = 10.0; mp.plateIndex = 1.5;
        auto rp = WE::michelson(mp);
        CHECK(near(std::stod(rp.report.registers[0].resultValue), 15.8028, 1e-2));

        // ---- No NaN / Infinity for zero displacement ----
        MichelsonInput mz; mz.lambdaNm = 632.8; mz.displacementUm = 0.0; mz.n = 1.0;
        auto rz = WE::michelson(mz);
        CHECK(std::isfinite(std::stod(rz.report.registers[1].resultValue)));
    }

    // ---------- model layer: a non-finite or out-of-domain input is paused, never calculated ----------
    {
        namespace WE = WaveExperiments;
        const double nan = std::numeric_limits<double>::quiet_NaN();
        const double inf = std::numeric_limits<double>::infinity();
        // paused, not valid, and the issue names the field
        const auto pausedWith = [](const ModelReport& r, const char* field) {
            return r.report.paused && !r.report.valid && r.report.registers.size() == 1 &&
                   std::any_of(r.report.issues.begin(), r.report.issues.end(),
                               [field](const FieldIssue& i) { return i.field == field; });
        };
        // nothing a paused or a valid report shows is "nan", "inf" or a non-finite chart point
        const auto finiteText = [](const std::string& text) {
            return text.find("nan") == std::string::npos && text.find("inf") == std::string::npos;
        };
        const auto allFinite = [&](const ModelReport& r) {
            for (const auto& reg : r.report.registers) {
                if (!finiteText(reg.title) || !finiteText(reg.resultValue) || !finiteText(reg.resultLabel)) return false;
                for (const auto& line : reg.lines) if (!finiteText(line)) return false;
                for (const auto& line : reg.extraLines) if (!finiteText(line)) return false;
            }
            if (!finiteText(r.report.headline) || !finiteText(r.report.statusText)) return false;
            for (const auto& p : r.chart.curve) if (!std::isfinite(p.first) || !std::isfinite(p.second)) return false;
            for (const auto& p : r.chart.curve2) if (!std::isfinite(p.first) || !std::isfinite(p.second)) return false;
            for (const auto& p : r.chart.marker) if (!std::isfinite(p.first) || !std::isfinite(p.second)) return false;
            return std::isfinite(r.chart.xMin) && std::isfinite(r.chart.xMax) &&
                   std::isfinite(r.chart.yMin) && std::isfinite(r.chart.yMax);
        };

        // ---- Newton's rings ----
        CHECK(!WE::newtonRings({}).report.paused && allFinite(WE::newtonRings({})));
        for (double bad : {nan, inf, -inf}) {
            NewtonInput in; in.lambdaNm = bad;   CHECK(pausedWith(WE::newtonRings(in), FieldIds::wavelength) && allFinite(WE::newtonRings(in)));
            in = {}; in.radiusM = bad;           CHECK(pausedWith(WE::newtonRings(in), FieldIds::radiusOfCurvature));
            in = {}; in.n = bad;                 CHECK(pausedWith(WE::newtonRings(in), FieldIds::refractiveIndex));
            in = {}; in.order = bad;             CHECK(pausedWith(WE::newtonRings(in), FieldIds::order));
            in = {}; in.centralGapNm = bad;      CHECK(pausedWith(WE::newtonRings(in), FieldIds::newtonCentralGap) && allFinite(WE::newtonRings(in)));
            in = {}; in.sigmaLambdaNm = bad;     CHECK(pausedWith(WE::newtonRings(in), FieldIds::sigmaNewtonLambda));
            in = {}; in.sigmaRadiusM = bad;      CHECK(pausedWith(WE::newtonRings(in), FieldIds::sigmaNewtonRadius));
            in = {}; in.sigmaN = bad;            CHECK(pausedWith(WE::newtonRings(in), FieldIds::sigmaNewtonIndex));
        }
        { NewtonInput in; in.sigmaN = -0.1; CHECK(pausedWith(WE::newtonRings(in), FieldIds::sigmaNewtonIndex)); }
        { NewtonInput in; in.centralGapNm = -0.1; CHECK(pausedWith(WE::newtonRings(in), FieldIds::newtonCentralGap)); }
        { NewtonInput in; in.order = 1e300; CHECK(pausedWith(WE::newtonRings(in), FieldIds::order)); }   // lround would overflow

        // ---- Michelson: (1 + V) is the denominator of the normalized intensity ----
        CHECK(!WE::michelson({}).report.paused && allFinite(WE::michelson({})));
        { MichelsonInput in; in.visibility = -1.0; CHECK(pausedWith(WE::michelson(in), FieldIds::michelsonVisibility)); }
        { MichelsonInput in; in.visibility = 1.5;  CHECK(pausedWith(WE::michelson(in), FieldIds::michelsonVisibility)); }
        { MichelsonInput in; in.beamSplitterRatio = -0.1; CHECK(pausedWith(WE::michelson(in), FieldIds::michelsonBeamSplitterRatio)); }
        { MichelsonInput in; in.beamSplitterRatio = 1.1;  CHECK(pausedWith(WE::michelson(in), FieldIds::michelsonBeamSplitterRatio)); }
        for (double bad : {nan, inf, -inf}) {
            MichelsonInput in; in.lambdaNm = bad;          CHECK(pausedWith(WE::michelson(in), FieldIds::wavelength) && allFinite(WE::michelson(in)));
            in = {}; in.n = bad;                          CHECK(pausedWith(WE::michelson(in), FieldIds::refractiveIndex));
            in = {}; in.displacementUm = bad;             CHECK(pausedWith(WE::michelson(in), FieldIds::mirrorDisplacement));
            in = {}; in.coherenceLengthUm = bad;          CHECK(pausedWith(WE::michelson(in), FieldIds::michelsonCoherenceLength));
            in = {}; in.plateThicknessUm = bad;           CHECK(pausedWith(WE::michelson(in), FieldIds::michelsonPlateThickness));
            in = {}; in.plateIndex = bad;                 CHECK(pausedWith(WE::michelson(in), FieldIds::michelsonPlateIndex));
            in = {}; in.visibility = bad;                 CHECK(pausedWith(WE::michelson(in), FieldIds::michelsonVisibility));
            in = {}; in.tiltMrad = bad;                   CHECK(pausedWith(WE::michelson(in), FieldIds::michelsonTiltMrad));
            // wavelength mode
            in = {}; in.wavelengthMode = true; in.visibility = bad;        CHECK(pausedWith(WE::michelson(in), FieldIds::michelsonVisibility));
            in = {}; in.wavelengthMode = true; in.coherenceLengthUm = bad; CHECK(pausedWith(WE::michelson(in), FieldIds::michelsonCoherenceLength));
            // the canvas display state never carries a NaN, whatever the fields hold
            in = {}; in.visibility = bad;
            const MichelsonDisplayData d = WE::michelsonDisplayData(in);      // the wavelength is valid: everything is finite
            CHECK(std::isfinite(d.normalizedIntensity) && std::isfinite(d.visibility) &&
                  std::isfinite(d.pathDifferenceNm) && std::isfinite(d.wavelengthNm) && std::isfinite(d.fringeCount));
            for (double v : d.circularIntensity) CHECK(std::isfinite(v));
            for (double v : d.detectorIntensity) CHECK(std::isfinite(v));
            // with a wavelength that is not a number the picture still never carries a NaN
            in.lambdaNm = bad;
            const MichelsonDisplayData d2 = WE::michelsonDisplayData(in);
            CHECK(std::isfinite(d2.normalizedIntensity) && d2.visibility == 0.0 && std::isfinite(d2.fringeCount));
            for (double v : d2.circularIntensity) CHECK(std::isfinite(v));
            for (double v : d2.detectorIntensity) CHECK(std::isfinite(v));
        }
        {   // V is clamped to [0, 1] for the display: V = -1 must not divide by zero
            MichelsonInput in; in.visibility = -1.0;
            const MichelsonDisplayData d = WE::michelsonDisplayData(in);
            CHECK(d.visibility == 0.0 && std::isfinite(d.normalizedIntensity));
        }
        { MichelsonInput in; in.lambdaNm = 0.0; in.wavelengthMode = true; in.solveFor = 1;
          const MichelsonDisplayData d = WE::michelsonDisplayData(in);
          CHECK(std::isfinite(d.normalizedIntensity) && std::isfinite(d.pathDifferenceNm)); }

        // ---- thin film ----
        CHECK(!WE::thinFilm({}).report.paused && allFinite(WE::thinFilm({})));
        for (double bad : {nan, inf, -inf}) {
            ThinFilmInput in; in.lambdaNm = bad;     CHECK(pausedWith(WE::thinFilm(in), FieldIds::wavelength) && allFinite(WE::thinFilm(in)));
            in = {}; in.n = bad;                     CHECK(pausedWith(WE::thinFilm(in), FieldIds::refractiveIndex));
            in = {}; in.n2 = bad;                    CHECK(pausedWith(WE::thinFilm(in), FieldIds::filmSubstrateIndex));
            in = {}; in.thicknessNm = bad;           CHECK(pausedWith(WE::thinFilm(in), FieldIds::thickness));
            in = {}; in.thetaDeg = bad;              CHECK(pausedWith(WE::thinFilm(in), FieldIds::filmIncidenceAngle));
            CHECK(thinFilmReflectance(bad, 1.5, 600.0) == 0.0 && thinFilmReflectance(100.0, bad, 600.0) == 0.0);
            CHECK(thinFilmReflectance(100.0, 1.0, 1.5, 1.5, bad, 0.0) == 0.0 && thinFilmReflectance(100.0, 1.0, 1.5, 1.5, 600.0, bad) == 0.0);
            CHECK(thinFilmColourVisibility(bad, 1.5) == 0.0);
            const FilmColour c = thinFilmColour(bad, 1.5, 1.5);        // no lround of NaN in Rgb::hex()
            CHECK(c.hex.size() == 7 && c.hex[0] == '#' && thinFilmColour(100.0, bad, 1.5).hex.size() == 7);
        }

        // ---- grating ----
        CHECK(!WE::grating({}).report.paused && allFinite(WE::grating({})));
        for (double bad : {nan, inf, -inf}) {
            GratingInput in; in.linesPerCm = bad;    CHECK(pausedWith(WE::grating(in), FieldIds::gratingDensity) && allFinite(WE::grating(in)));
            in = {}; in.lambdaNm = bad;              CHECK(pausedWith(WE::grating(in), FieldIds::wavelength));
            in = {}; in.slits = bad;                 CHECK(pausedWith(WE::grating(in), FieldIds::illuminatedSlits));
            in = {}; in.order = bad;                 CHECK(pausedWith(WE::grating(in), FieldIds::order));
            in = {}; in.lambda2Nm = bad;             CHECK(pausedWith(WE::grating(in), FieldIds::gratingLambda2));
            in = {}; in.incidenceDeg = bad;          CHECK(pausedWith(WE::grating(in), FieldIds::gratingIncidence) && allFinite(WE::grating(in)));
            in = {}; in.orderList = true; in.incidenceDeg = bad; CHECK(pausedWith(WE::grating(in), FieldIds::gratingIncidence));
        }
        { GratingInput in; in.lambda2Nm = -1.0; CHECK(pausedWith(WE::grating(in), FieldIds::gratingLambda2)); }
        { GratingInput in; in.incidenceDeg = 90.5; CHECK(pausedWith(WE::grating(in), FieldIds::gratingIncidence)); }

        // ---- grating resolution: same d/λ bound as grating() ----
        CHECK(!WE::gratingResolution({}).report.paused && allFinite(WE::gratingResolution({})));
        for (double bad : {nan, inf, -inf}) {
            GratingResolutionInput in; in.linesPerCm = bad; CHECK(pausedWith(WE::gratingResolution(in), FieldIds::gratingDensity) && allFinite(WE::gratingResolution(in)));
            in = {}; in.lambdaNm = bad;                        CHECK(pausedWith(WE::gratingResolution(in), FieldIds::wavelength));
            in = {}; in.order = bad;                           CHECK(pausedWith(WE::gratingResolution(in), FieldIds::order));
            in = {}; in.slits = bad;                           CHECK(pausedWith(WE::gratingResolution(in), FieldIds::illuminatedSlits));
        }
        { GratingResolutionInput in; in.linesPerCm = 1e-6; CHECK(pausedWith(WE::gratingResolution(in), FieldIds::gratingDensity)); }   // d/λ = 1.67e10
        { GratingResolutionInput in; in.linesPerCm = 1e-320; CHECK(pausedWith(WE::gratingResolution(in), FieldIds::gratingDensity)); } // d = inf

        // ---- polarization ----
        CHECK(!WE::polarization({}).report.paused && allFinite(WE::polarization({})));
        for (double bad : {nan, inf, -inf}) {
            PolarizationInput in; in.incidentIntensity = bad; CHECK(pausedWith(WE::polarization(in), FieldIds::incidentIntensity) && allFinite(WE::polarization(in)));
            in = {}; in.angleDeg = bad;                         CHECK(pausedWith(WE::polarization(in), FieldIds::relativeAngle));
            in = {}; in.brewster = true; in.incidenceAngleDeg = bad; CHECK(pausedWith(WE::polarization(in), FieldIds::polarIncidenceAngle));
            in = {}; in.n1 = bad;                               CHECK(pausedWith(WE::polarization(in), FieldIds::refractiveIndex1) && allFinite(WE::polarization(in)));
            in = {}; in.n2 = bad;                               CHECK(pausedWith(WE::polarization(in), FieldIds::refractiveIndex2) && allFinite(WE::polarization(in)));
            in = {}; in.brewster = true; in.n1 = bad;           CHECK(pausedWith(WE::polarization(in), FieldIds::refractiveIndex1));
            in = {}; in.brewster = true; in.n2 = bad;           CHECK(pausedWith(WE::polarization(in), FieldIds::refractiveIndex2));
        }

        // ---- the screens that already validated: still finite, still valid ----
        for (double bad : {nan, inf, -inf}) {
            SingleSlitInput in; in.widthMm = bad;  CHECK(WE::singleSlit(in).report.paused && allFinite(WE::singleSlit(in)));
            in = {}; in.lambdaNm = bad;           CHECK(WE::singleSlit(in).report.paused);
            in = {}; in.screenM = bad;            CHECK(WE::singleSlit(in).report.paused);
            in = {}; in.separationMm = bad;       CHECK(WE::doubleSlitEnvelope(in).report.paused);
        }
        CHECK(!WE::singleSlit({}).report.paused && allFinite(WE::singleSlit({})));
        CHECK(!WE::doubleSlitEnvelope({}).report.paused && allFinite(WE::doubleSlitEnvelope({})));
    }

    // ====================================================================== formula validation probe
    {
        // `validate()` evaluates each side with placeholder values to catch syntax errors. The first
        // pass gives every variable the same number, which is fine for parsing but makes any formula
        // that divides by a *difference* of two variables look singular: (nY-1)/(nV-nR) divides by
        // zero when nV and nR are both 0.7. The probe now retries with separated values, so the
        // reciprocal pair dispersive_power / abbe_number both validate - before the fix the first was
        // accepted and its own reciprocal rejected, which is the tell that the verdict was about the
        // probe and not the formula.
        const auto valid = [](const std::string& equation) {
            Formula f; f.id = "probe"; f.equation = equation;
            return !FormulaEngine::validate(f).has_value();
        };
        CHECK(valid("omega=(nV-nR)/(nY-1)"));
        CHECK(valid("Vd=(nY-1)/(nV-nR)"));
        CHECK(valid("V=(Imax-Imin)/(Imax+Imin)"));      // divides by a sum, always worked
        // The retry must not have turned the check into a rubber stamp: real *parse* errors still fail.
        CHECK(!valid("y=x+"));                          // syntax
        CHECK(!valid("y=nosuchfunc(x)"));               // unknown function
        CHECK(!valid("a=b=c"));                         // more than one '='
        // `validate()` checks that an equation parses, not that it is evaluable at every input - it
        // never did. A denominator that cancels for one assignment still parses; what it must not do is
        // depend on which way the equation happens to be written.
        CHECK(valid("y=(x-x)/z"));
    }

    // ====================================================================== roots beside a pole
    {
        // (nY-1)/(nV-nR) has a pole at nV = nR. When the root is close to it - which is exactly what
        // a weakly dispersing glass looks like - the pole and the root fall in the same cell of the
        // search grid, the two crossings cancel, and the sweep reports "no solution". These are the
        // values that failed the formula round trip.
        struct Case { const char* unknown; double nY, nV, nR; } cases[] = {
            {"nV", 2.14, 1.88, 1.80},
            {"nR", 2.14, 1.88, 1.80},
            {"nV", 2.30, 1.76, 1.66},
            {"nR", 2.38, 2.24, 2.16},
            {"nV", 2.37, 1.46, 1.35},
        };
        for (const auto& c : cases) {
            const double Vd = (c.nY - 1.0) / (c.nV - c.nR);
            std::map<std::string, double> known{{"nY", c.nY}, {"Vd", Vd}};
            const bool solveNV = std::string(c.unknown) == "nV";
            known[solveNV ? "nR" : "nV"] = solveNV ? c.nR : c.nV;
            const double want = solveNV ? c.nV : c.nR;
            const auto r = EquationSolver::solve("Vd", "(nY-1)/(nV-nR)", c.unknown, known, SearchDomain::General);
            CHECK(r.ok);
            CHECK(r.ok && std::fabs(r.value - want) <= 1e-6 * std::fabs(want));
        }
        // Removing the pole means the formula is genuinely unsolvable: Vd cannot be 0 for finite
        // indices when nY > 1. The finer sweep must not have started inventing roots.
        const auto none = EquationSolver::solve("Vd", "(nY-1)/(nV-nR)", "nV",
                                                {{"nY", 1.5}, {"nR", 1.0}, {"Vd", 0.0}}, SearchDomain::General);
        CHECK(!none.ok);

        // ---- the cost of a miss, and of the pole case that used to be a miss
        // The sweep that finds roots beside a pole first ran a ten-times-denser grid every time the
        // coarse pass came up empty, which is every input a student clears or mistypes: measured at
        // 101 ms against 1.2 ms for a solve that succeeds. The dense pass is now the last resort.
        //
        // The check is a *ratio*, not a wall-clock budget: an absolute threshold means one thing on
        // a Release build and another under ASan, and would fail for the wrong reason on a slow
        // machine. Nor is the ratio between two solves stable: an optimised build makes the fixed
        // parse work cheap, a debug build does not. So the budget is expressed in the one unit that
        // scales with both - the cost of evaluating the formula once - which turns the check into a
        // machine-independent count of evaluations.
        //
        // A miss is allowed four hundred thousand evaluations. Before the dense pass was reduced from
        // sixteen samples per cell to four it needed about a million, and this check fails at that.
        const auto milliseconds = [](auto&& work) {
            const auto started = std::chrono::steady_clock::now();
            work();
            return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started).count();
        };
        const VariableMap evaluationVariables{{"nY", 1.5}, {"nR", 1.0}, {"Vd", 0.0}, {"nV", 1.4}};
        const double oneEvaluation = milliseconds([&] {
            for (int i = 0; i < 2000; ++i) ExpressionEvaluator::evaluate("(nY-1)/(nV-nR)", evaluationVariables);
        }) / 2000.0;
        CHECK(oneEvaluation > 0.0);
        const double miss = milliseconds([&] {
            EquationSolver::solve("Vd", "(nY-1)/(nV-nR)", "nV", {{"nY", 1.5}, {"nR", 1.0}, {"Vd", 0.0}},
                                  SearchDomain::General);
        });
        CHECK(miss / oneEvaluation < 400000.0);               // evaluations spent finding nothing
        const auto besidePoleResult = EquationSolver::solve("Vd", "(nY-1)/(nV-nR)", "nV",
                                                            {{"nY", 1.84}, {"nR", 1.38}, {"Vd", 42.0}},
                                                            SearchDomain::General);
        CHECK(besidePoleResult.ok && std::fabs(besidePoleResult.value - 1.40) < 1e-6);
    }

    // Grid-point roots do not have to change sign, and roots much smaller than one must not
    // be merged merely because their absolute distance is less than 1e-9.
    {
        const auto zero = EquationSolver::solve("x^2", "0", "x", {}, SearchDomain::General);
        CHECK(zero.ok && zero.value == 0.0 && zero.others.empty());
        const auto gridPoint = EquationSolver::solve("(x-1)^2", "0", "x", {}, SearchDomain::General);
        CHECK(gridPoint.ok && gridPoint.value == 1.0);
        const auto small = EquationSolver::solve("x^2", "1e-20", "x", {}, SearchDomain::General);
        CHECK(small.ok && std::fabs(small.value - 1e-10) < 1e-18);
        CHECK(small.others.size() == 1 && std::fabs(small.others[0] + 1e-10) < 1e-18);
        const auto tangent = EquationSolver::solve("(x-1.13)^2", "0", "x", {}, SearchDomain::General);
        CHECK(tangent.ok && std::fabs(tangent.value - 1.13) < 1e-12);
        const auto negativeTangent = EquationSolver::solve("(x+1.13)^2", "0", "x", {}, SearchDomain::General);
        CHECK(negativeTangent.ok && std::fabs(negativeTangent.value + 1.13) < 1e-12);
        const auto mixed = EquationSolver::solve("(x-1.13)^2*(x-2)", "0", "x", {}, SearchDomain::General);
        CHECK(mixed.ok && std::fabs(mixed.value - 1.13) < 1e-12);
        CHECK(mixed.others.size() == 1 && std::fabs(mixed.others[0] - 2.0) < 1e-12);
        const auto nearMiss = EquationSolver::solve("(x-1.13)^2+1e-12", "0", "x", {}, SearchDomain::General);
        CHECK(!nearMiss.ok);
        const auto pole = EquationSolver::solve("1/x", "0", "x", {}, SearchDomain::General);
        CHECK(!pole.ok);
        const auto squaredPole = EquationSolver::solve("1/(x-1.13)^2", "0", "x", {}, SearchDomain::General);
        CHECK(!squaredPole.ok);
    }

    // Even-multiplicity roots need not land on a sample or evaluate to an exact zero. They must
    // still be found beside ordinary roots, without confusing a small positive minimum for zero.
    {
        const auto rootsOf = [](const RootResult& result) {
            std::vector<double> roots;
            if (result.ok) {
                roots.push_back(result.value);
                roots.insert(roots.end(), result.others.begin(), result.others.end());
                std::sort(roots.begin(), roots.end());
            }
            return roots;
        };
        const auto checkRoots = [&](const RootResult& result, const std::vector<double>& expected,
                                    double tolerance) {
            const auto actual = rootsOf(result);
            CHECK(actual.size() == expected.size());
            if (actual.size() != expected.size()) return;
            for (std::size_t i = 0; i < expected.size(); ++i)
                CHECK(std::fabs(actual[i] - expected[i]) <= tolerance * std::max(1.0, std::fabs(expected[i])));
        };
        const double pi = std::numbers::pi;
        const double root2 = std::sqrt(2.0);

        const auto irrational = EquationSolver::solve("(x^2-2)^2", "0", "x", {}, SearchDomain::General);
        CHECK(irrational.ok && irrational.value > 0.0);
        checkRoots(irrational, {-root2, root2}, 1e-14);

        const auto negativeTangent = EquationSolver::solve("2-(x^2-2)^2", "2", "x", {}, SearchDomain::General);
        checkRoots(negativeTangent, {-root2, root2}, 1e-14);

        const auto scaled = EquationSolver::solve("1e100*(x^2-2)^2", "0", "x", {}, SearchDomain::General);
        checkRoots(scaled, {-root2, root2}, 1e-14);
        const auto fourthOrder = EquationSolver::solve("(x^2-2)^4", "0", "x", {}, SearchDomain::General);
        checkRoots(fourthOrder, {-root2, root2}, 1e-14);

        const auto mixed = EquationSolver::solve("(x+3)*(x^2-2)^2", "0", "x", {}, SearchDomain::General);
        CHECK(mixed.ok && std::fabs(mixed.value - root2) < 1e-14);  // smallest positive is preferred
        checkRoots(mixed, {-3.0, -root2, root2}, 1e-14);

        const auto mixedExact = EquationSolver::solve("(x-4)*(x-1.13)^2", "0", "x", {}, SearchDomain::General);
        CHECK(mixedExact.ok && std::fabs(mixedExact.value - 1.13) < 1e-14);
        checkRoots(mixedExact, {1.13, 4.0}, 1e-14);

        // Samples 100 and 101 of the Angle grid have exactly equal residuals for this midpoint:
        // the sampled minimum is a two-point plateau, not a strict three-point minimum.
        const double gridA = pi * 100.0 / 3600.0;
        const double gridB = pi * 101.0 / 3600.0;
        const double plateauRoot = gridA + 0.5 * (gridB - gridA);
        CHECK(plateauRoot != gridA && plateauRoot != gridB);
        CHECK((gridA - plateauRoot) * (gridA - plateauRoot) ==
              (gridB - plateauRoot) * (gridB - plateauRoot));
        const auto plateau = EquationSolver::solve("(x-r)^2", "0", "x", {{"r", plateauRoot}},
                                                  SearchDomain::Angle);
        checkRoots(plateau, {plateauRoot}, 1e-14);

        const auto angleTangent = EquationSolver::solve("cos(x)^2", "0", "x", {}, SearchDomain::Angle);
        checkRoots(angleTangent, {pi / 2.0}, 1e-14);

        const auto phaseTangents = EquationSolver::solve("sin(x)^2", "0", "x", {}, SearchDomain::Phase);
        CHECK(phaseTangents.ok && std::fabs(phaseTangents.value - pi) < 1e-14);
        checkRoots(phaseTangents, {0.0, pi, 2.0 * pi, 3.0 * pi, 4.0 * pi}, 1e-14);
        const auto tangentsBesidePoles = EquationSolver::solve("tan(x)^2", "0", "x", {}, SearchDomain::Phase);
        checkRoots(tangentsBesidePoles, {0.0, pi, 2.0 * pi, 3.0 * pi, 4.0 * pi}, 1e-14);

        // Cancellation in lhs-rhs produces tiny sign flips around this exact quadratic tangent.
        // They are one root, not a cluster of distinct solutions.
        const auto offset = EquationSolver::solve("x^2+1.5625", "2.5*x", "x", {}, SearchDomain::General);
        CHECK(offset.ok && std::fabs(offset.value - 1.25) < 1e-14);
        CHECK(offset.others.empty());

        CHECK(!EquationSolver::solve("(x^2-2)^2+1e-12", "0", "x", {}, SearchDomain::General).ok);
        CHECK(!EquationSolver::solve("1e100*((x^2-2)^2+1e-12)", "0", "x", {}, SearchDomain::General).ok);
        CHECK(!EquationSolver::solve("sin(x)^2+1e-20", "0", "x", {}, SearchDomain::Phase).ok);
        CHECK(!EquationSolver::solve("x^2+1", "2*x-1e-12", "x", {}, SearchDomain::General).ok);
        CHECK(!EquationSolver::solve("sqrt((x-1.13)^2+1e-12)", "0", "x", {}, SearchDomain::General).ok);
        // A one-ulp location allowance must not cancel a near miss at large arguments, and an
        // ill-conditioned inner expression must not make an arbitrary aliased sample look like zero.
        CHECK(!EquationSolver::solve("sin(x)^2+1e-12", "0", "x", {}, SearchDomain::General).ok);
        CHECK(!EquationSolver::solve("sin(1/x)^2+1e-12", "0", "x", {}, SearchDomain::General).ok);
        CHECK(!EquationSolver::solve("cos(exp(-x))^2+1e-12", "0", "x", {}, SearchDomain::General).ok);
    }

    {   // GraphData: the bridge from published experiment tables to the graphing workspace
        const std::vector<std::string> headers{"stage reading (mm)", "position y (mm)", "σ(y) (mm)", "σ(stage) (mm)"};
        CHECK(uncertaintyColumnFor(headers, 1) == std::optional<int>(2));   // σ(y) belongs to "position y"
        CHECK(uncertaintyColumnFor(headers, 0) == std::optional<int>(3));   // "stage" is a word of "stage reading"
        CHECK(!uncertaintyColumnFor(headers, 2).has_value());               // a sigma column has no sigma of its own
        CHECK(!uncertaintyColumnFor(headers, 9).has_value());               // out of range

        const std::vector<std::string> refraction{"θ₁ (°)", "θ₂ (°)", "sin θ₁", "sin θ₂", "σ θ₂ (°)", "σ sin θ₁", "σ sin θ₂"};
        CHECK(uncertaintyColumnFor(refraction, 1) == std::optional<int>(4));
        CHECK(uncertaintyColumnFor(refraction, 2) == std::optional<int>(5));
        CHECK(uncertaintyColumnFor(refraction, 3) == std::optional<int>(6));
        CHECK(!uncertaintyColumnFor(refraction, 0).has_value());            // θ₁ has no sigma column

        DataSeries table;
        table.headers = headers;
        table.rows = {{1.0, 2.0, 0.1, 0.0}, {3.0, kNaN, 0.2, 0.3}, {4.0, 5.0, kNaN, -1.0}, {6.0, 7.0}};
        const XySeries extracted = extractSeries(table, 0, 1, 3, 2);
        CHECK(extracted.points.size() == 3);                                // the NaN-y row is dropped
        CHECK(extracted.points[1].first == 4.0 && extracted.points[1].second == 5.0);
        CHECK(extracted.yUncertainties[0] == 0.1);
        CHECK(extracted.yUncertainties[1] == 0.0);                          // NaN sigma becomes "no bar"
        CHECK(extracted.xUncertainties[2] == 0.0);                          // missing cell becomes "no bar"

        // A real published sweep: the axis columns keep their units and the sigma resolves.
        const DataSeries sweep = ER::refractionSweep({});
        const auto sigmaTheta2 = uncertaintyColumnFor(sweep.headers, 1);
        CHECK(sigmaTheta2.has_value());
        const XySeries plotted = extractSeries(sweep, 0, 1, -1, sigmaTheta2.value_or(-1));
        CHECK(!plotted.points.empty() && plotted.points.front().first == 0.0);
        CHECK(plotted.yUncertainties.size() == plotted.points.size());

        std::vector<std::pair<double, double>> parsed;
        std::string error;
        CHECK(parseCustomPoints("0, 0\n1 1\n# comment\n2.5; 6.25\n\n-3\t-9\n", parsed, error));
        CHECK(parsed.size() == 4);
        CHECK(parsed[2].first == 2.5 && parsed[2].second == 6.25);
        CHECK(parsed[3].first == -3.0 && parsed[3].second == -9.0);
        CHECK(!parseCustomPoints("1 2\n3\n", parsed, error));               // one number on line 2
        CHECK(error.find("Line 2") != std::string::npos);
        CHECK(parsed.empty());                                              // failure clears partial points
        CHECK(!parseCustomPoints("1 x\n", parsed, error));
        CHECK(!parseCustomPoints("1 2 3\n", parsed, error));                // three numbers are rejected
        CHECK(parseCustomPoints("", parsed, error) && parsed.empty());      // empty text: valid, no points
    }

    if (g_failures == 0) std::cout << "All core tests passed\n";
    return g_failures == 0 ? 0 : 1;
}
