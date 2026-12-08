#pragma once
#include <QString>

namespace phy104 {

/// One slider range for a numeric input on an experiment page, in the field's own unit.
///
/// The slider works in whole steps of `step`. A quantity that can be negative keeps a symmetric
/// range instead of a one-sided one.
struct SliderSpec {
    double minimum = 0.0;
    double maximum = 0.0;
    double step = 0.01;
    int decimals = 2;
};

/// The range a numeric field should offer, looked up by the id the page binds it under.
///
/// There is no safe automatic rule: a wavelength and an uncertainty both arrive as "a positive
/// number of nm", but one wants 380..780 and the other wants a fraction of a nanometre. Ranges are
/// therefore chosen per quantity below. A field missing from the table keeps its typed box and
/// gets no slider, which is the safe default.
///
/// `found` is set to false when the id is not listed.
SliderSpec sliderSpecFor(const QString& fieldId, bool* found = nullptr);

} // namespace phy104
