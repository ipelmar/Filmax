#pragma once

#include "film.h"

namespace film {

class ColorHeadTransform;

// Compiles the print controls once per frame and applies them in linear light.
class PrintTransform {
public:
    PrintTransform(const PrintSettings& settings, FilmStock stock, float printDensity);

    // Process the developed film branch through the selected print medium.
    Rgb apply(Rgb negativeInput, Rgb stockGrain = {},
              const ColorHeadTransform* head = nullptr, Rgb printerOffsets = {}) const;

    bool usesStockGrain() const { return uses2383; }

    // Encode the blended image as Rec.709 display light or Cineon-style log.
    Rgb encode(Rgb linear, bool applyProfile) const;

private:
    PrintProfile profile;
    bool uses2383;
    float density;
    float exposure;
    float printerExposureOffset;
    float contrast;
    float colorDensity;
    float saturation;
    float warmth;
    bool limiter;
};

}  // namespace film
