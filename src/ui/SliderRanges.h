#pragma once

#include <QString>
#include <optional>

namespace phy104 {

/// The slider range of one numeric input, in the field's own unit.
///
/// The handle moves in whole steps of `step`. A quantity that can be negative keeps a symmetric
/// range, so a concave lens and a virtual image stay reachable.
struct SliderSpec {
    double minimum = 0.0;
    double maximum = 0.0;
    double step = 0.01;
    int decimals = 2;
};

/// The range for a field, by the id its page binds it under.
///
/// There is no safe automatic rule: λ and σ(λ) both arrive as "a positive number of nm" but want
/// 380..780 and 0..2. Ranges are chosen per quantity in SliderRanges.cpp; a field that is not
/// listed has no entry, and its page keeps the typed box with no slider.
std::optional<SliderSpec> sliderSpecFor(const QString& fieldId);

} // namespace phy104
