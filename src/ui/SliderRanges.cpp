#include "SliderRanges.h"

#include "FieldIds.h"

#include <QHash>

#include <iterator>

namespace phy104 {
namespace FI = FieldIds;

namespace {
// Each entry says what the quantity is and, where it is not obvious, the unit the page measures
// it in: the same "0.2" means 0.2 cm for a focal length and 0.2 for a refractive index.
constexpr SliderSpec refractiveIndex{1.0, 2.5, 0.001, 3};       // air to flint glass
constexpr SliderSpec sigmaIndex{0.0, 0.2, 0.001, 3};            // a fraction of n
constexpr SliderSpec angleUnder90{0.0, 89.0, 0.1, 1};           // grazing is 90, and formulas divide by cos
constexpr SliderSpec incidenceAngle{0.0, 89.9, 0.01, 2};       // refraction remains valid below grazing incidence
constexpr SliderSpec angleTo90{0.0, 90.0, 0.1, 1};              // Malus: any relative axis angle
constexpr SliderSpec sigmaAngle{0.0, 5.0, 0.01, 2};             // degrees
constexpr SliderSpec focalLength{-200.0, 200.0, 0.1, 1};        // a concave lens has f < 0
constexpr SliderSpec imageDistance{-100.0, 100.0, 0.1, 1};      // virtual images are negative
constexpr SliderSpec positiveLength{0.0, 100.0, 0.1, 1};        // a thickness is never negative
constexpr SliderSpec positiveLensDistance{0.1, 200.0, 0.1, 1};   // object distance and clear aperture must be > 0
constexpr SliderSpec objectHeight{-10.0, 10.0, 0.1, 1};         // upright or inverted
constexpr SliderSpec sigmaLength{0.0, 0.2, 0.001, 3};           // cm
constexpr SliderSpec radiusOfCurvature{0.01, 10.0, 0.001, 3};   // m
constexpr SliderSpec wavelength{380.0, 780.0, 1.0, 0};          // the visible band, in nm
constexpr SliderSpec optionalWavelength{0.0, 780.0, 1.0, 0};    // 0 means off, so 0 must stay reachable
constexpr SliderSpec sigmaWavelength{0.0, 2.0, 0.001, 3};       // nm
constexpr SliderSpec sigmaSlitWidthSpec{0.0, 0.2, 0.001, 3};     // mm, a slit width measured with a micrometer
constexpr SliderSpec slitSeparation{0.01, 5.0, 0.001, 3};       // mm
constexpr SliderSpec screenDistance{0.05, 10.0, 0.01, 2};       // m
constexpr SliderSpec sigmaSlitGap{0.0, 0.5, 0.001, 3};          // mm, one fringe spacing
constexpr SliderSpec sigmaDistance{0.0, 0.5, 0.001, 3};         // m, the screen distance
constexpr SliderSpec order{-20.0, 20.0, 1.0, 0};                // signed, integer
constexpr SliderSpec positiveOrder{0.0, 50.0, 1.0, 0};          // Newton's rings count upwards
constexpr SliderSpec slitWidth{0.0, 0.5, 0.001, 3};             // mm
constexpr SliderSpec gratingDensity{100.0, 6000.0, 10.0, 0};    // lines per cm
constexpr SliderSpec sigmaGratingDensitySpec{0.0, 100.0, 1.0, 0}; // lines per cm, a resolution measurement
constexpr SliderSpec illuminatedSlits{1.0, 200.0, 1.0, 0};      // slits
constexpr SliderSpec ratio{0.0, 1.0, 0.01, 2};                  // 0..1
constexpr SliderSpec filmThickness{0.0, 2000.0, 1.0, 0};        // nm
constexpr SliderSpec intensity{0.1, 1000.0, 0.1, 1};            // W/m²
constexpr SliderSpec mirrorTravel{0.0, 2000.0, 1.0, 0};         // µm
constexpr SliderSpec tilt{0.0, 50.0, 0.01, 2};                  // mrad
constexpr SliderSpec viewingAngle{0.0, 89.0, 0.1, 1};           // degrees from the axis

struct Entry { const char* id; SliderSpec spec; };

constexpr Entry kTable[] = {
    // refraction & TIR
    {FI::refractiveIndex1, refractiveIndex},
    {FI::refractiveIndex2, refractiveIndex},
    {FI::incidentAngle, incidenceAngle},
    {FI::sigmaRefractiveIndex1, sigmaIndex},
    {FI::sigmaRefractiveIndex2, sigmaIndex},
    {FI::sigmaIncidentAngle, sigmaAngle},

    // lenses & mirrors
    {FI::focalLength, focalLength},
    {FI::radiusOfCurvature, radiusOfCurvature},
    {FI::objectDistance, imageDistance},
    {FI::objectHeight, objectHeight},
    {FI::sigmaFocalLength, sigmaLength},
    {FI::sigmaObjectDistance, sigmaLength},
    {FI::sigmaObjectHeight, sigmaLength},

    // prisms
    {FI::prismIndex, refractiveIndex},
    {FI::surroundingIndex, refractiveIndex},
    {FI::prismApex, angleUnder90},
    {FI::incidenceAngle, angleUnder90},
    {FI::wavelength, wavelength},
    {FI::sigmaPrismIndex, sigmaIndex},
    {FI::sigmaMediumIndex, sigmaIndex},
    {FI::sigmaPrismApex, sigmaAngle},
    {FI::sigmaPrismIncidence, sigmaAngle},
    {FI::sigmaWavelength, sigmaWavelength},

    // waves: double slit and grating
    {FI::slitSeparation, slitSeparation},
    {FI::screenDistance, screenDistance},
    {FI::order, order},
    {FI::slitWidth, slitWidth},
    {FI::gratingDensity, gratingDensity},
    {FI::gratingLambda2, optionalWavelength},     // 0 leaves the second wavelength switched off
    {FI::illuminatedSlits, illuminatedSlits},
    {FI::intensityRatio, ratio},
    {FI::sigmaSlitSeparation, sigmaSlitGap},
    {FI::sigmaScreenDistance, sigmaDistance},
    {FI::sigmaGratingDensity, sigmaGratingDensitySpec},
    {FI::sigmaGratingWavelength, sigmaWavelength},
    {FI::sigmaGratingResolutionDensity, sigmaGratingDensitySpec},
    {FI::sigmaGratingResolutionLambda, sigmaWavelength},
    {FI::sigmaGratingIncidence, sigmaAngle},
    {FI::sigmaSlitWidth, sigmaSlitWidthSpec},
    {FI::sigmaSingleSlitLambda, sigmaWavelength},
    {FI::sigmaPolarAngle, sigmaAngle},
    {FI::sigmaPolarIndex1, sigmaIndex},
    {FI::sigmaPolarIndex2, sigmaIndex},

    // thin film
    {FI::filmSubstrateIndex, refractiveIndex},
    {FI::thickness, filmThickness},
    {FI::filmIncidenceAngle, angleUnder90},
    {FI::sigmaFilmSubstrate, sigmaIndex},
    {FI::sigmaFilmIncidence, sigmaAngle},

    // Newton's rings
    {FI::sigmaNewtonLambda, sigmaWavelength},
    {FI::sigmaNewtonRadius, sigmaLength},
    {FI::sigmaNewtonIndex, sigmaIndex},

    // polarization
    {FI::incidentIntensity, intensity},
    {FI::relativeAngle, angleTo90},
    {FI::polarMiddleAngle, angleTo90},

    // thick-lens page: it predates FieldIds and binds under plain names, so it needs its own
    // spellings for the same quantities. Renaming them would move its saved state.
    // "nMedium" already resolves above (FI::surroundingIndex, the same spec), but plain "n" has
    // no entry of its own in this table, so it keeps its literal spelling here. "t" must stay the
    // thin-film entry (nm): a second insert here used to win and silently give the thin-film
    // thickness a 0-100 cm slider. The page sets its own cm slider for t before bind() instead.
    {"n", refractiveIndex},
    // r1/r2 stay numeric-only: the type selector represents a plane with the large-radius sentinel,
    // which a finite slider range would clamp and desynchronize from its numeric field.
    {"D", positiveLensDistance}, // clear aperture, strictly positive
    {"do", positiveLensDistance}, // object distance, measured forward from the first surface
    {FI::sigmaThickLensIndex, sigmaIndex},
    {FI::sigmaThickLensMedium, sigmaIndex},
    {FI::sigmaThickLensR1, sigmaLength},
    {FI::sigmaThickLensR2, sigmaLength},
    {FI::sigmaThickLensThickness, sigmaLength},

    // Michelson
    {FI::michelsonFringeCount, positiveOrder},      // central fringes counted while the mirror moves
    // mirrorDisplacement and refractiveIndex on the Michelson page keep the page's own sliders:
    // their range switches with the mode and they are wired to the canvas, so a field slider
    // underneath would be a second control for the same value.
    {FI::michelsonViewAngle, viewingAngle},
    {FI::michelsonCoherenceLength, mirrorTravel},
    {FI::sigmaMichelsonLambda, sigmaWavelength},
    {FI::sigmaMichelsonDisplacement, sigmaLength},
    {FI::sigmaMichelsonIndex, sigmaIndex},
    {FI::sigmaMichelsonFringeCount, sigmaIndex},
    {FI::michelsonPlateThickness, mirrorTravel},
    {FI::michelsonPlateIndex, refractiveIndex},
    {FI::michelsonTiltMrad, tilt},
};
} // namespace

std::optional<SliderSpec> sliderSpecFor(const QString& fieldId) {
    static const QHash<QString, SliderSpec> table = [] {
        QHash<QString, SliderSpec> map;
        map.reserve(static_cast<qsizetype>(std::size(kTable)));
        for (const Entry& entry : kTable) map.insert(QLatin1String(entry.id), entry.spec);
        return map;
    }();
    const auto it = table.constFind(fieldId);
    return it == table.constEnd() ? std::nullopt : std::optional<SliderSpec>(*it);
}

} // namespace phy104
