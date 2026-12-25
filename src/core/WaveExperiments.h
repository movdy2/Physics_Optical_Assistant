#pragma once
// The seven model screens of the second Figma batch: Newton's rings, Michelson interferometer,
// thin film, diffraction grating, single slit and Malus / Brewster. Pure C++: registers, notices and chart
// data are returned as plain structs; the pages only paint them.
#include "ExperimentReports.h"

#include <string>
#include <utility>
#include <vector>

namespace phy104 {

/// What the chart panel draws: a polyline, an optional highlighted sample and its axes.
struct ChartData {
    std::string yLabel, xLabel, legend;
    double xMin = 0, xMax = 1, yMin = 0, yMax = 1;
    int xTicks = 4, yTicks = 2, xDecimals = 1, yDecimals = 1;
    std::vector<std::pair<double, double>> curve;
    std::vector<std::pair<double, double>> curve2;      // second curve (e.g. λ₂ intensity)
    std::vector<std::pair<double, double>> marker;      // marked points; markerLabel is drawn through the first
    std::string legend2;                                // legend for second curve
    std::string markerLabel;                            // readout drawn on a dashed line through the marker ("" = none)
};

/// A report plus its chart (the diagram is drawn by the page from the same inputs).
struct ModelReport {
    Report report;
    ChartData chart;
};

/// `transmitted` picks the second mode tab: reflected (false) or transmitted (true) light.
struct NewtonInput    {
    double lambdaNm = 600, radiusM = 1.0, order = 4, n = 1.0;
    /// Minimum film thickness at the optical axis, in nm. Zero is lens–plate contact.
    double centralGapNm = 0.0;
    double sigmaLambdaNm = 0.0, sigmaRadiusM = 0.0, sigmaN = 0.0;   // independent 1σ uncertainties
    bool transmitted = false;
};

/// One computed dark-ring sample. `order` is the integer index used by the page; transmitted
/// dark rings use the effective phase order `phaseOrder = order + 1/2`.
struct NewtonRingSample {
    int order = 0;
    double phaseOrder = 0.0;
    double radiusMm = 0.0;
    double diameterMm = 0.0;
};
/// Legacy tabs retain signed mirror-position and fringe-spacing controls. `wavelengthMode` switches to
/// measurement travel and λ/N/s solving. In wavelength mode `solveFor` is 0=λ, 1=N, 2=travel from the
/// preset start; UI inputs are nm/µm and are converted to SI in the model.
/// `beamSplitterRatio` is the reflected power fraction r; for an ideal lossless symmetric splitter both
/// return beams carry r(1−r)I₀, so r changes peak brightness but not the normalized fringe shape.
/// `visibility` is an independent arm-overlap factor. `coherenceLengthUm` = 0 means infinite coherence;
/// a finite length applies a hard cutoff: at |Δ| >= Lc the normalized intensity is 50%.
/// `measurementStartUm` and `accumulatedTravelUm` describe the preset's starting position and the absolute
/// travel accumulated by the counter. `measurementReversed` marks any direction reversal during that run.
/// `tiltMrad` is M2 tilt; plate fields model glass insertion.
struct MichelsonInput {
    double lambdaNm = 632.8, displacementUm = 0.75, n = 1.0, visibility = 1.0;
    double beamSplitterRatio = 0.5;
    /// Independent 1σ measurement uncertainties; 0 means "exact". The number each tab reports gets the
    /// propagation: the fringe shift ΔN on the displacement tab, the fringe spacing and fringe count
    /// on the fringe tab, and - in wavelength mode - the solved quantity.
    double sigmaLambdaNm = 0.0, sigmaDisplacementUm = 0.0, sigmaIndex = 0.0, sigmaFringeCount = 0.0;
    bool fringes = false, piezo = false;
    double coherenceLengthUm = 0.0, tiltMrad = 0.0, plateThicknessUm = 0.0, plateIndex = 1.5;
    bool wavelengthMode = false;       // solve wavelength/fringe count/travel from the preset reference
    double fringeCount = 2.3704;       // N: accumulated central-fringe count while M1 moves
    int solveFor = 0;                  // 0 = λ, 1 = N, 2 = travel from preset start
    double viewAngleDeg = 0.0;         // θ in Δ = 2d cos θ on axis/at angle
    bool fringeZoom = false;           // chart spans ±1¼ fringe periods around the current mirror position
    double measurementStartUm = 0.0;   // mirror position at the counter's zero/reference
    double accumulatedTravelUm = 0.0;  // sum of absolute mirror travel since the reference
    bool measurementReversed = false; // true once travel has changed direction
};

/// Physics-derived display state. Kept independent of QWidget/QPainter so both simulation and tests
/// use the same wavelength, path-difference and interference calculations.
struct MichelsonDisplayData {
    double displacementUm = 0.0, wavelengthNm = 632.8, refractiveIndex = 1.0;
    double fringeCount = 0.0, pathDifferenceNm = 0.0, normalizedIntensity = 1.0, visibility = 1.0;
    double unwrappedPhaseRad = 0.0, wrappedPhaseDeg = 0.0, beamSplitterRatio = 0.5;
    double peakBrightnessFraction = 1.0; // I_peak/I₀ = 4r(1−r) for an ideal symmetric splitter
    double measurementTravelUm = 0.0, solvedTravelUm = 0.0;
    double viewAngleDeg = 0.0, tiltMrad = 0.0;
    bool lowCoherence = false;
    bool wavelengthMode = false, piezo = false, fringes = false;
    int fieldResolution = 0;
    std::vector<double> circularIntensity;
    std::vector<double> detectorIntensity;
};

/// `transmission` picks the second mode tab: reflected (false) or transmitted (true) light.
/// `colours` is the third tab: every wavelength at once - the perceived colour of the film.
/// `n2` is the substrate index; phase reversal depends on n₀ < n vs n vs n₂ relations.
/// `thetaDeg` is the angle of incidence from normal; OPD becomes 2nt·cos(θₜ) via Snell's law.
struct ThinFilmInput  {
    double lambdaNm = 600, n = 1.5, thicknessNm = 100, n2 = 1.5, thetaDeg = 0.0;
    double sigmaLambdaNm = 0.0, sigmaN = 0.0, sigmaThicknessNm = 0.0, sigmaN2 = 0.0, sigmaThetaDeg = 0.0;
    bool transmission = false, colours = false;
};

/// One entry of the colour tab's readout: a spectral line, its local reflectance and its swatch.
struct FilmColourSample {
    double wavelengthNm = 0;
    double reflectance = 0;             // 0..1 at this wavelength
    std::string name;                   // "Blue 450 nm"
};

/// The perceived colour of a film for a given thickness (reflectance mode).
struct FilmColour {
    std::string hex;                    // "#...", the swatch to paint
    double hueNm = 0;                   // wavelength of the strongest reflected peak, or 0 when no
                                        // single wavelength stands out enough to name (broad or
                                        // washed-out spectrum: the swatch then shows the integrated
                                        // pale/grey colour and must not be labelled by one wavelength)
    double meanReflectance = 0;         // 0..1 over 400..700 nm
    std::string dominantName;           // colour name of hueNm ("Orange 600 nm"), "" when hueNm == 0
    std::vector<FilmColourSample> lines;// 400/450/.../700 nm, for the readout
};

/// Reflectance of the film at one wavelength: one phase reversal, equal amplitudes.
double thinFilmReflectance(double thicknessNm, double n, double wavelengthNm);
/// Reflectance with substrate index n2 and angle of incidence thetaDeg.
double thinFilmReflectance(double thicknessNm, double n0, double n, double n2, double wavelengthNm, double thetaDeg);
/// Visibility of the interference colours: 1 when the order difference across the visible range is large
/// (thin films), 0 when many orders overlap and the colours wash out to grey.
double thinFilmColourVisibility(double thicknessNm, double n, double thetaDeg = 0.0);
/// The film colour; `visibility = 0` returns the neutral grey of a washed-out film.
FilmColour thinFilmColour(double thicknessNm, double n);
FilmColour thinFilmColour(double thicknessNm, double n, double n2, double thetaDeg = 0.0);
/// `orderList` is the second tab: every propagating order with its angle instead of the intensity fan.
/// `lambda2Nm` is the second wavelength for spectral separation (item 12); when > 0, both λ₁ and λ₂ are shown.
struct GratingInput   { double linesPerCm = 5000, lambdaNm = 600, lambda2Nm = 0.0, order = 1, slits = 20, incidenceDeg = 0;
                        /// Independent 1σ measurement uncertainties; 0 means "exact". The propagated
                        /// uncertainty on the selected order angle is reported when any of them is non-zero.
                        double sigmaLinesPerCm = 0.0, sigmaLambdaNm = 0.0, sigmaIncidenceDeg = 0.0;
                        bool orderList = false, resolutionMode = false; };  // resolutionMode: tab-3 canvas annotation only
/// `geometry` is the second tab: where the minima land on the screen instead of the intensity envelope.
/// `envelope` is the third tab: this slit multiplied by a double-slit pattern (finite slit separation).
/// `exactGeometry` selects exact w = 2L·tan(asin(λ/a)) vs small-angle w ≈ 2L·λ/a (item 13).
struct SingleSlitInput{ double widthMm = 0.1, lambdaNm = 500, screenM = 1.0;
                        /// Independent 1σ measurement uncertainties; 0 means "exact". The propagated
                        /// uncertainty on the first dark angle is reported when any is non-zero. The
                        /// screen distance is deliberately not among them: the angle does not depend on L.
                        double sigmaWidthMm = 0.0, sigmaLambdaNm = 0.0;
                        bool geometry = false; bool envelope = false; double separationMm = 0.4; bool exactGeometry = true; bool envelopeOnly = false;
                        /// Intensity/envelope charts span ±1.6θ₁ (central lobe only) instead of ±4.2θ₁ / ±3.2θ₁.
                        bool centralZoom = false; };
/// `slitWidthMm > 0` adds the single-slit envelope  sinc²(π a sin θ / λ)  to the N-slit interference pattern.
struct GratingResolutionInput { double linesPerCm = 5000, lambdaNm = 600, order = 1, slits = 120; double slitWidthMm = 0.0;
                                /// Independent 1σ measurement uncertainties; 0 means "exact". `order` and `slits`
                                /// are counts, not measurements: a fractional σ on an integer is not a thing a
                                /// student can enter, and the derivative in M is large (δλ ∝ 1/M), so a σ(M) of
                                /// half a line would claim a precision the count does not have. They are exact.
                                double sigmaLinesPerCm = 0.0, sigmaLambdaNm = 0.0; };
/// `brewster` is the second tab: an interface at the selected θᵢ, with Fresnel reflectances and θB as the zero-Rp reference.
/// The Malus tab is three polarizers: P1 (axis 0°), a middle polarizer P2 at `middleAngleDeg` (θ₂) to P1,
/// and the analyzer at `angleDeg` (θ) to P1, so I = I₀·cos²θ₂·cos²(θ − θ₂). θ₂ = 0 keeps P2 aligned with
/// P1 and reproduces the two-polarizer result; θ = 90° with θ₂ = 45° is the classic crossed-polarizer
/// demonstration (light passes where two crossed polarizers alone would block it).
/// A wave plate may sit between P1 and the middle polarizer (`wavePlate`: 0 none, 1 quarter-wave,
/// 2 half-wave; `plateAxisDeg` θp is its fast-axis angle from P1's axis). The plate is lossless: it
/// transforms P1's linear output by Jones calculus and the middle polarizer then projects that
/// state, so I₁ = |proj_{θ₂} E_plate|² and the analyzer still applies Malus' law from θ₂.
struct PolarizationInput { double incidentIntensity = 100, angleDeg = 60, middleAngleDeg = 0.0, n1 = 1.0, n2 = 1.5;
                          /// The independently selected incidence angle on the Brewster tab; the ray can
                          /// be dragged in the diagram while θB remains the material-pair reference.
                          double incidenceAngleDeg = 56.309932474020215;
                          /// Independent 1σ measurement uncertainties; 0 means "exact". σ(θ) propagates
                          /// to the analyzer output on the Malus tab, and σ(n₁)/σ(n₂) to the Brewster
                          /// angle; each tab reports the one its own number depends on.
                          double sigmaAngleDeg = 0.0, sigmaN1 = 0.0, sigmaN2 = 0.0;
                          bool unpolarized = true; bool brewster = false;
                          /// Wave plate on the Malus tab; see the struct comment above.
                          int wavePlate = 0; double plateAxisDeg = 0.0; };

namespace WaveExperiments {

inline constexpr char kNewtonRingDiameterSeriesId[] = "newton_ring_diameters";

/// Radius of the ring at effective interference order `phaseOrder` from
/// r² = 2R(phaseOrder·λ/(2n) − t₀). Returns false for invalid inputs or when
/// that order lies inside the central gap. `radiusMm` is set to zero on failure.
bool newtonRingRadiusMm(const NewtonInput& in, double phaseOrder, double& radiusMm);
/// Dark-ring samples centred on the selected integer order (13 by default). The order must be valid.
std::vector<NewtonRingSample> newtonRingPattern(const NewtonInput& in);
std::vector<NewtonRingSample> newtonRingPattern(const NewtonInput& in, int sampleCount);
/// Dark-ring samples for `sampleCount` consecutive integer orders starting at `firstDarkOrder`.
/// At most 1024 orders are calculated; orders inside the central gap are omitted.
std::vector<NewtonRingSample> newtonRingPattern(const NewtonInput& in, int firstDarkOrder, int sampleCount);

ModelReport newtonRings(const NewtonInput& in, const ReportContext& ctx = {});
ModelReport michelson(const MichelsonInput& in, const ReportContext& ctx = {});
MichelsonDisplayData michelsonDisplayData(const MichelsonInput& in, int fieldResolution = 96, int detectorSamples = 160);
ModelReport thinFilm(const ThinFilmInput& in, const ReportContext& ctx = {});
ModelReport grating(const GratingInput& in, const ReportContext& ctx = {});
ModelReport singleSlit(const SingleSlitInput& in, const ReportContext& ctx = {});
ModelReport polarization(const PolarizationInput& in, const ReportContext& ctx = {});
/// Third tab of the single slit: two slits of finite width - the double-slit fringes inside the slit envelope.
ModelReport doubleSlitEnvelope(const SingleSlitInput& in, const ReportContext& ctx = {});
/// Third tab of the grating: resolving power R = mN, the Rayleigh separation and the free spectral range.
ModelReport gratingResolution(const GratingResolutionInput& in, const ReportContext& ctx = {});

/// Orders m with a real angle: |m λ/d − sin θi| <= 1, in increasing order.
std::vector<int> allowedGratingOrders(double linesPerCm, double lambdaNm, double incidenceDeg);
/// I/Imax of an ideal N-slit grating without envelope at angle θ (degrees).
double gratingIntensity(double thetaDeg, double linesPerCm, double lambdaNm, double slits, double incidenceDeg = 0);
/// (sin β / β)², β = π a sin θ / λ; 1 at β = 0
double singleSlitIntensity(double thetaDeg, double widthMm, double lambdaNm);
/// sin²Nx / sin²x of any periodic phasor pattern with N sources, x = phase step / 2 (1 at every principal maximum).
double multiSlitFactor(double phaseStepRad, double sources);
/// Combined two-slit intensity: slit envelope  sinc²  ×  fringe factor  cos², both from the screen position.
double doubleSlitEnvelopeIntensity(double thetaDeg, double widthMm, double separationMm, double lambdaNm);

} // namespace WaveExperiments
} // namespace phy104
