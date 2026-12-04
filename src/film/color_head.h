#pragma once

#include "film.h"

namespace film {

// Approximate the complementary response of a CMY print head in linear light.
// Construct once per frame so the channel gains are reused for every pixel.
class ColorHeadTransform {
public:
    explicit ColorHeadTransform(const ColorHeadSettings& settings);

    bool active() const { return enabled; }

    // Apply color gains, optionally restore Rec.709 luminance, and blend by Impact.
    Rgb apply(Rgb input) const;

    // Translate complementary positive-print controls into printer log exposure.
    Rgb printerOffsets() const;

    // Apply Preserve Exposure and Impact to a printer-adjusted result.
    Rgb blend(Rgb reference, Rgb adjusted) const;

private:
    Rgb gains;
    float preserveExposure;
    float impact;
    bool enabled;
};

}  // namespace film
