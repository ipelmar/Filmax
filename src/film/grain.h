#pragma once

#include "film.h"

namespace film {

// Grain parameters are fixed for a render. Sampling is stateless so scrubbing
// and parallel output produce the same texture for a given source frame.
class GrainField {
public:
    GrainField(float amount, float sizeAt1080p, int frameHeight, std::uint32_t frame,
               float formatScale = 1.0f);

    // Return the projected linear RGB perturbation from the six 500T/2383
    // dye layers, using scene luminance to estimate their density response.
    Rgb stockDelta(Rgb negativeInput, int x, int y) const;

    // Apply the original display-referred grain to other print profiles.
    Rgb applyLegacy(Rgb encoded, int x, int y) const;

private:
    float amount;
    float size;
    std::uint32_t seed;
};

}  // namespace film
