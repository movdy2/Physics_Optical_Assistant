#include "ExperimentReports.h"

#include "FieldIds.h"
#include "NumberFormat.h"
#include "ReportSupport.h"

#include <cmath>
#include <string>
#include <vector>

namespace phy104::ExperimentReports {
namespace SR = SphericalRefraction;

Report sphericalRefraction(const SR::Input& in, const ReportContext& ctx) {
    std::vector<FieldIssue> issues;
    if (!std::isfinite(in.incidentIndex) || in.incidentIndex <= 0.0)
        issues.push_back({FieldIds::refractiveIndex1, "Enter a finite n₁ > 0.", "n₁"});
    if (!std::isfinite(in.transmittedIndex) || in.transmittedIndex <= 0.0)
        issues.push_back({FieldIds::refractiveIndex2, "Enter a finite n₂ > 0.", "n₂"});
    if (!std::isfinite(in.radius) || in.radius == 0.0)
        issues.push_back({FieldIds::radiusOfCurvature, "Enter a finite nonzero radius R.", "R"});
    if (!std::isfinite(in.objectDistance) || in.objectDistance == 0.0)
        issues.push_back({FieldIds::objectDistance, "Enter a finite nonzero object distance s.", "s"});
    if (!issues.empty()) {
        const std::string message = issues.front().message;
        return ReportSupport::pausedReport("E_INPUT_RANGE", issues, {"ACTION: " + message},
            {"Calculation paused / invalid input", message + "\n\nRetained results show %RUN%, not the current inputs."}, ctx);
    }
    const SR::Result result = SR::analyse(in);
    if (result.status == SR::Status::OutOfRange || result.status == SR::Status::InvalidInput) {
        return ReportSupport::pausedReport("E_NUMERIC_RANGE", {}, {"ACTION: Use values within the numerical range."},
            {"Calculation paused / numerical range", "The calculation exceeds the available numerical range.\n\nRetained results show %RUN%, not the current inputs."}, ctx);
    }

    const auto number = [](double value) { return NumberFormat::general(value, 6); };
    Report report;
    report.parameters = {{"n₁", number(in.incidentIndex)}, {"n₂", number(in.transmittedIndex)},
                         {"R", number(in.radius) + " m"}, {"s", number(in.objectDistance) + " m"}};
    report.footnote = "Paraxial approximation; light travels from medium 1 to medium 2. Positive R places the centre of curvature on the outgoing side.";
    LcdRegister reg;
    reg.mode = "PARAXIAL";
    reg.lines = {"Paraxial spherical interface; light travels from n₁ to n₂.",
                 "n₁/s + n₂/s′ = (n₂ − n₁)/R", "Φ = (n₂ − n₁)/R = " + number(result.power) + " D"};
    reg.resultLabel = "IMAGE DISTANCE · s′";
    if (result.status == SR::Status::AtInfinity) {
        reg.resultValue = "At infinity";
        reg.extraLines = {"Image distance and magnification are not finite at the focal point."};
        report.headline = "s′ = at infinity";
        report.statusText = "Image at infinity · Paraxial approximation";
    } else {
        reg.resultValue = number(result.imageDistance) + " m";
        reg.extraLines = {"m = −n₁s′/(n₂s) = " + number(result.magnification),
                          std::string(result.imageDistance > 0.0 ? "Real" : "Virtual") + " · " +
                          (result.magnification > 0.0 ? "upright" : "inverted"),
                          sizeDescription(result.magnification)};
        report.headline = "s′ = " + reg.resultValue;
        report.statusText = std::string(result.imageDistance > 0.0 ? "Real image" : "Virtual image") +
                            " · Paraxial approximation";
    }
    report.registers.push_back(reg);
    report.retained = reg;
    report.retained.title = "LAST VALID";
    return report;
}

std::vector<DataSeries> sphericalRefractionSweep(const SR::Input& in, double minimum, double maximum, int samples) {
    std::vector<DataSeries> segments;
    if (!std::isfinite(minimum) || !std::isfinite(maximum) || minimum >= maximum ||
        minimum == 0.0 || maximum == 0.0 || (minimum < 0.0 && maximum > 0.0) ||
        samples < 2 || samples > 10001)
        return segments;
    if (SR::analyse(in).status == SR::Status::InvalidInput) return segments;

    bool breakBeforeNext = true;
    double lastImage = 0.0;
    for (int i = 0; i < samples; ++i) {
        // Convex interpolation avoids overflow in maximum - minimum for finite endpoints.
        const double t = static_cast<double>(i) / static_cast<double>(samples - 1);
        SR::Input sample = in;
        sample.objectDistance = (1.0 - t) * minimum + t * maximum;
        const SR::Result result = SR::analyse(sample);
        if (result.status != SR::Status::Image) {
            breakBeforeNext = true;
            continue;
        }
        if (!breakBeforeNext && std::signbit(lastImage) != std::signbit(result.imageDistance))
            breakBeforeNext = true;
        if (breakBeforeNext) {
            DataSeries series;
            series.id = "spherical_refraction_sweep";
            series.name = "Spherical refraction sweep";
            series.description = "Paraxial spherical interface · n₁ = " + NumberFormat::general(in.incidentIndex, 6) +
                                 " · n₂ = " + NumberFormat::general(in.transmittedIndex, 6) +
                                 " · R = " + NumberFormat::general(in.radius, 6) + " m";
            series.note = "Separate segments do not join across an image at infinity.";
            series.headers = {"Object distance s (m)", "Image distance s′ (m)", "Magnification m"};
            segments.push_back(std::move(series));
            breakBeforeNext = false;
        }
        segments.back().rows.push_back({sample.objectDistance, result.imageDistance, result.magnification});
        lastImage = result.imageDistance;
    }
    return segments;
}

DataSeries sphericalRefractionExport(const SR::Input& in, double minimum, double maximum, int samples) {
    DataSeries out;
    out.id = "spherical_refraction_sweep";
    out.name = "Spherical refraction sweep";
    out.note = "Segment numbers separate the two sides of a focal pole.";
    out.headers = {"Object distance s (m)", "Image distance s′ (m)", "Magnification m", "Segment"};
    const auto segments = sphericalRefractionSweep(in, minimum, maximum, samples);
    if (!segments.empty()) out.description = segments.front().description;
    for (std::size_t i = 0; i < segments.size(); ++i)
        for (const auto& row : segments[i].rows)
            out.rows.push_back({row[0], row[1], row[2], static_cast<double>(i + 1)});
    return out;
}

} // namespace phy104::ExperimentReports
