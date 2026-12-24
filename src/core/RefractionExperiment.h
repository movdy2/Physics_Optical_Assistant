#pragma once

#include "ExperimentReports.h"
#include "PhysicsCalculator.h"
#include "Uncertainty.h"

#include <optional>
#include <utility>
#include <vector>

namespace phy104 {

/// Complete, renderer-independent evaluation for the Refraction & TIR experiment screen.
/// The page receives the calculation/report, sweep, regression, and curve samples as values;
/// it is responsible only for adapting those values to widgets and drawing primitives.
struct RefractionExperimentEvaluation {
    Report report;
    DataSeries sweep;
    std::optional<PhysicsCalculator::RefractionResult> rayOutcome;
    std::optional<double> criticalAngleDeg;
    UncertainEstimate criticalAngleEstimate;
    std::vector<std::pair<double, double>> refractedCurve;
    ExperimentReports::LinearFit regression;
    std::vector<std::pair<double, double>> regressionLine;
};

namespace RefractionExperiment {

/// Rebuild the page's calculation workflow without Qt. Invalid reports retain no new sweep or fit.
RefractionExperimentEvaluation evaluate(const RefractionInput& input,
                                        const ReportContext& context = {});

} // namespace RefractionExperiment
} // namespace phy104
