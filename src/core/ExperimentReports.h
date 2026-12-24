#pragma once
// Everything the experiment screens display, as plain data: LCD registers, notices, inline field
// errors, data series. No Qt - the pages only paint what these functions return.
#include <limits>
#include <string>
#include <utility>
#include <vector>

namespace phy104 {

/// One formatted calculation register.
struct LcdRegister {
    std::string title = "CALCULATION REGISTER";
    std::string mode = "";              // shown as "● <mode>" (or "● OK"); empty = no unit tag
    bool resultFirst = false;           // big value right under the title (error code registers)
    std::vector<std::string> lines;
    std::string resultLabel;            // small caption above the big value ("" = none)
    std::string resultValue;
    std::vector<std::string> extraLines;// lines below the big value
    std::string footer = "MEM: 01        PREC: 4 DP";
    bool isError = false;
};

struct Notice {
    std::string title;
    std::string body;
    bool error = false;                 // red card
};

/// A problem with one input field (shown under the field in red).
struct FieldIssue {
    std::string field;                  // "d", "theta1", "f" ... (the page maps it to a widget)
    std::string message;                // "Enter d > 0 mm."
    std::string label;                  // short name for "Restore d = 0.250 mm"
};

struct Report {
    bool valid = true;                  // false: nothing was calculated
    bool paused = false;                // true: invalid input, the page shows the paused pattern
    std::string errorCode;              // "E_INPUT_RANGE", "E_FOCAL_PLANE", "E_EXIT_TIR" ...
    std::vector<LcdRegister> registers;
    std::vector<Notice> notices;
    std::vector<FieldIssue> issues;
    /// The one-line answer: "θ₂ = 48.5904°", "δmin = 42.13°", "ΔN = +2.37 fringes".
    /// The core's to set, not the page's. Every report function in this file and in
    /// WaveExperiments sets it; a page may relabel its chart axes and canvas but must not
    /// decide what the answer is. ReportSupport copies it onto a paused report, so the
    /// student still sees the last good answer while the current input is being fixed.
    /// `test_physics`' "headline owned by the core" section pins every core report
    /// model in both states; the polarization report is shared by the Malus and Brewster pages.
    std::string headline;
    std::string footnote;
    std::string statusText;             // status bar: "Valid outcome: TIR"
    LcdRegister retained;               // compact summary used as the "LAST VALID" register later
    std::vector<std::pair<std::string, std::string>> parameters;   // name -> "value unit"
};

/// A table of numbers (NaN = "not defined", e.g. total internal reflection).
struct DataSeries {
    std::string id;
    std::string name;
    std::string description;            // "Glass → air · n₁ = 1.5000 · n₂ = 1.0000"
    std::string note;                   // "sin θ is dimensionless"
    std::vector<std::string> headers;
    std::vector<std::vector<double>> rows;
    /// Dataset-level fit/uncertainty metadata, included in workbook and CSV exports.
    std::vector<std::pair<std::string, std::string>> analysis{};
};

constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();

struct RefractionInput {
    double n1 = 1.5, n2 = 1.0, theta1 = 30.0;
    double sigmaN1 = 0.0, sigmaN2 = 0.0, sigmaTheta1 = 0.0;  // independent 1σ measurement uncertainties
    bool tirMode = false;               // true: the single-case TIR screen
    std::string name1 = "Crown glass", name2 = "Air";
};
struct ImagingInput {
    double f = 10.0, s = 30.0, h = 3.0; // cm. f is SIGNED: + converging lens / concave mirror, - diverging / convex
    double sigmaF = 0.0, sigmaS = 0.0, sigmaH = 0.0;        // independent 1σ measurement uncertainties
    bool mirrorMode = false;
};
struct PrismInput {
    double nPrism = 1.5, nMedium = 1.0, apex = 60.0, incidence = 48.5904, wavelengthNm = 589.3;
    double sigmaNPrism = 0.0, sigmaNMedium = 0.0, sigmaApex = 0.0, sigmaIncidence = 0.0, sigmaWavelengthNm = 0.0;
    double dnPrismDlambda = 0.0, dnMediumDlambda = 0.0;    // preset material dispersion, per nanometre
    bool dispersion = false;
};
/// Thick lens: a real glass element with two radii, a centre thickness and a finite aperture.
/// `spectrum` is the third tab: the same lens for red / green / blue (Fraunhofer lines through Cauchy's law).
struct ThickLensInput {
    double n = 1.5, nMedium = 1.0, r1 = 10.0, r2 = -10.0, thickness = 2.0, diameter = 5.0, objectDistance = 30.0;
    // Measured 1σ uncertainties, before the view flags as everywhere else. f is a function of n, n₀,
    // R₁, R₂ and t only, so those five carry a σ; D and dₒ do not enter the reported focal length.
    double sigmaN = 0.0, sigmaNMedium = 0.0, sigmaR1 = 0.0, sigmaR2 = 0.0, sigmaThickness = 0.0;
    bool spectrum = false;              // chromatic focal shift instead of the aberration readout
};
enum class SlitInferenceTarget { Wavelength, Separation, ScreenDistance };

struct SlitInput {
    double wavelengthNm = 532.0, separationMm = 0.25, screenM = 1.5;
    double sigmaWavelengthNm = 0.0, sigmaSeparationMm = 0.0, sigmaScreenM = 0.0;
    int order = 2;
    double slitWidthMm = 0.0;           // 0 = no diffraction envelope (ideal slits)
    double intensityRatio = 1.0;        // I2/I1, 1.0 = equal intensities
    bool useExactFormula = false;       // exact vs small-angle fringe position
    bool showEnvelope = false;          // draw single-slit envelope on chart
    bool measurementMode = false;       // infer one input from a measured bright-fringe position
    SlitInferenceTarget inferenceTarget = SlitInferenceTarget::Wavelength;
    double measuredPositionMm = 6.384;  // distance from the central maximum to bright fringe m
    double sigmaMeasuredPositionMm = 0.0;
};

struct SlitMeasurementResult {
    bool valid = false;
    double value = kNaN;
    double standardUncertainty = kNaN;
    std::string parameter;
    std::string unit;
    std::string formula;
};

/// One positive-order travelling-microscope observation, measured from the central maximum.
struct SlitFringeReading {
    int order = 1;
    double positionMm = kNaN;
    double standardUncertaintyMm = 0.0;
};

/// Weighted linear fit yₘ = intercept + βm from microscope readings.
struct SlitFringeFit {
    bool valid = false;
    double fringeSpacingMm = kNaN;
    double standardUncertaintyMm = kNaN;
    double interceptMm = kNaN;
    double rSquared = kNaN;
    bool weighted = false;
    int degreesOfFreedom = 0;
};
/// What the page knows about the previous valid result (for the paused pattern).
struct ReportContext {
    const Report* lastValid = nullptr;
    std::string runLabel;               // "RUN 021" or ""
};

namespace ExperimentReports {

/// Infer λ, d or L from a measured positive screen position yₘ and its independent 1σ uncertainty.
/// Uses the selected small-angle or exact finite-screen geometry. `order` must be positive.
SlitMeasurementResult inferDoubleSlitParameter(const SlitInput& in);
/// The measured observation row, including the fitted value and residual, for export.
DataSeries doubleSlitMeasurementSeries(const SlitInput& in, const SlitMeasurementResult& result);
/// Fit the laboratory fringe width β from two or more distinct bright-fringe orders.
SlitFringeFit fitDoubleSlitFringeReadings(const std::vector<SlitFringeReading>& readings);
/// Export microscope readings, successive gaps, interval β values, and fit/inference metadata.
DataSeries doubleSlitMicroscopeSeries(const SlitInput& in, const SlitMeasurementResult& measurement,
                                      const std::vector<SlitFringeReading>& readings,
                                      const SlitFringeFit& fit,
                                      double zeroReferenceReadingMm = 25.0,
                                      double leastCountMm = 0.01);

Report refraction(const RefractionInput& in, const ReportContext& ctx = {});     // both modes
Report imaging(const ImagingInput& in, const ReportContext& ctx = {});
Report prism(const PrismInput& in, const ReportContext& ctx = {});
Report doubleSlit(const SlitInput& in, const ReportContext& ctx = {});
/// Thick lens: paraxial power, principal planes, imaging and the third-order spherical aberration.
Report thickLens(const ThickLensInput& in, const ReportContext& ctx = {});

/// The comparison angle used for case B when the user drives case A.
double defaultTirAngle(double n1, double n2);

DataSeries refractionSweep(const RefractionInput& in);      // θ₁ 0..35°, θ₂, sin θ₁, sin θ₂
DataSeries tirSweep(const RefractionInput& in);             // θ₁ 0..90°, θ₂ (empty beyond θc)
DataSeries imagingSweep(const ImagingInput& in);            // dₒ, dᵢ, m
DataSeries prismSweep(const PrismInput& in);                // i₁ 35..65°, δ
DataSeries doubleSlitSweep(const SlitInput& in);            // y (mm), I/Imax normalized to the on-axis constructive maximum
DataSeries thickLensSweep(const ThickLensInput& in);        // dₒ, dᵢ, m (principal planes)

struct LinearFit {
    double slope = 0, intercept = 0, r2 = 0;
    double slopeUncertainty = 0, interceptUncertainty = 0, chiSquared = 0; // OLS stores the residual sum of squares
    double reducedChiSquared = std::numeric_limits<double>::quiet_NaN();  // χ²/ν of a weighted fit; NaN for OLS and for ν ≤ 0
    int degreesOfFreedom = 0;
    bool weighted = false;
    bool ok = false;
};
/// With finite non-negative y uncertainties and at least one positive value, perform weighted
/// least squares (zero-uncertainty points use a tiny limiting σ); otherwise use OLS and estimate
/// parameter uncertainties from the residual scatter.
LinearFit linearFit(const std::vector<double>& x, const std::vector<double>& y,
                    const std::vector<double>& yStandardUncertainties = {});

/// "DIMINISHED (¼×)", "ENLARGED (2.5×)", "SAME SIZE (1×)"
std::string sizeDescription(double magnification);

} // namespace ExperimentReports
} // namespace phy104
