#include "SphericalRefraction.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace phy104::SphericalRefraction {

Result analyse(const Input& in) {
    Result out;
    if (!std::isfinite(in.incidentIndex) || !std::isfinite(in.transmittedIndex) ||
        !std::isfinite(in.radius) || !std::isfinite(in.objectDistance) ||
        in.incidentIndex <= 0.0 || in.transmittedIndex <= 0.0 ||
        in.radius == 0.0 || in.objectDistance == 0.0)
        return out;

    // Higher precision delays intermediate overflow and reduces cancellation near the focal point.
    const long double na = in.incidentIndex, nb = in.transmittedIndex;
    const long double power = (nb - na) / static_cast<long double>(in.radius);
    const long double incidentVergence = na / static_cast<long double>(in.objectDistance);
    const long double denominator = power - incidentVergence;
    const auto representable = [](long double x) {
        return std::isfinite(x) && std::abs(x) <= std::numeric_limits<double>::max();
    };
    if (!representable(power) || !std::isfinite(incidentVergence) || !std::isfinite(denominator) ||
        incidentVergence == 0.0L || (nb != na && power == 0.0L) ||
        (power != 0.0L && static_cast<double>(power) == 0.0)) {
        out.status = Status::OutOfRange;
        return out;
    }
    out.power = static_cast<double>(power);
    // Allow for the rounding of input doubles at a focal point, but do not use a fixed
    // absolute tolerance: it would classify weak surfaces as infinity incorrectly.
    const long double scale = std::max(std::abs(power), std::abs(incidentVergence));
    if (std::abs(denominator) <= 2.0L * std::numeric_limits<double>::epsilon() * scale) {
        out.status = Status::AtInfinity;
        return out;
    }
    const long double image = nb / denominator;
    // Algebraically -na * image / (nb * s), but without forming na / nb first: on MSVC
    // long double has double's range, so a representable magnification can otherwise be
    // lost when that intermediate ratio underflows.
    const long double magnification = -incidentVergence / denominator;
    if (!representable(image) || !representable(magnification) ||
        (image != 0.0L && static_cast<double>(image) == 0.0) ||
        (magnification != 0.0L && static_cast<double>(magnification) == 0.0)) {
        out.status = Status::OutOfRange;
        return out;
    }
    out.imageDistance = static_cast<double>(image);
    out.magnification = static_cast<double>(magnification);
    out.status = Status::Image;
    return out;
}

} // namespace phy104::SphericalRefraction
