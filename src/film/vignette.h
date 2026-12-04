#pragma once

#include "film.h"

namespace film {

// Prepare a frame-relative ellipse and exposure response once per frame.
class VignetteTransform {
public:
    VignetteTransform(int width, int height, const VignetteSettings& settings);

    bool active() const { return exposure != 0.0f; }

    // Apply an exposure gradient in linear light, preserving RGB ratios.
    Rgb apply(Rgb linear, int x, int y) const;

private:
    float exposure;
    float stepX;
    float stepY;
    float offsetX;
    float offsetY;
    float radius;
    float feather;
};

}  // namespace film
