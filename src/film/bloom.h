#pragma once

#include "film.h"

namespace film {

// Precompute highlight scatter in linear light. Tight detail is full
// resolution; the wide tail is filtered on a smaller, area-averaged frame.
class BloomField {
public:
    BloomField(const std::vector<Rgb>& scene, int width, int height,
               float impact, const BloomSettings& settings);

    // Return only the light added to this receiver, including protection.
    Rgb sample(int x, int y, Rgb receiver) const;

private:
    std::vector<Rgb> nearLight;
    std::vector<Rgb> wideLight;
    int width;
    int wideWidth = 0;
    int wideHeight = 0;
    int reduction = 1;
    float nearAmount;
    float wideAmount;
    float protection;
};

}  // namespace film
