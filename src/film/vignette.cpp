#include "vignette.h"

#include <algorithm>
#include <cmath>

namespace film {

VignetteTransform::VignetteTransform(int width, int height, const VignetteSettings& settings)
    : exposure(std::clamp(settings.exposureEv, -4.0f, 4.0f)),
      radius(std::clamp(settings.size, 5.0f, 150.0f)*0.01f),
      feather(std::clamp(settings.feather, 0.0f, 100.0f)*0.01f) {
    // A ratio of 1 matches the frame's proportions. Hold the ellipse's
    // area constant while changing its width-to-height ratio.
    const float aspect = std::sqrt(std::clamp(settings.aspectRatio, 0.25f, 4.0f));
    stepX = 2.0f/(width*aspect);
    stepY = 2.0f*aspect/height;
    offsetX = 0.5f*stepX-0.02f*std::clamp(settings.centerX, 0.0f, 100.0f)/aspect;
    offsetY = 0.5f*stepY-0.02f*std::clamp(settings.centerY, 0.0f, 100.0f)*aspect;
}

Rgb VignetteTransform::apply(Rgb linear, int x, int y) const {
    if (!active()) return linear;

    const float dx = x*stepX+offsetX;
    const float dy = y*stepY+offsetY;
    const float distance = std::sqrt(dx*dx+dy*dy);
    const float inner = radius*(1.0f-feather);
    const float outer = radius*(1.0f+feather);
    if (distance <= inner) return linear;

    const float t = distance >= outer ? 1.0f : (distance-inner)/(outer-inner);
    const float weight = t*t*(3.0f-2.0f*t);
    const float gain = std::exp2(exposure*weight);
    return {linear.r*gain, linear.g*gain, linear.b*gain};
}

}  // namespace film
