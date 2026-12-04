#include "color_head.h"

#include <algorithm>
#include <cmath>

namespace film {
namespace {

float luma(Rgb c) { return 0.2126f*c.r + 0.7152f*c.g + 0.0722f*c.b; }

}  // namespace

ColorHeadTransform::ColorHeadTransform(const ColorHeadSettings& settings)
    : preserveExposure(std::clamp(settings.preserveExposure, 0.0f, 100.0f)*0.01f),
      impact(std::clamp(settings.impact, 0.0f, 100.0f)*0.01f),
      enabled(impact > 0 && (settings.cyanRed != 0 || settings.magentaGreen != 0 ||
                               settings.yellowBlue != 0)) {
    // In the positive print, adding a subtractive filter raises its
    // complementary channel. Channel gains are in stops, with separate filter strengths so moving the axes together can still tint.
    auto gain = [](float axis, float maxStops) {
        return std::exp2(std::clamp(axis, -100.0f, 100.0f)*0.01f*maxStops);
    };
    gains = {gain(settings.cyanRed, 0.75f), gain(settings.magentaGreen, 0.65f),
             gain(settings.yellowBlue, 0.85f)};
}

Rgb ColorHeadTransform::apply(Rgb input) const {
    if (!enabled) return input;

    return blend(input, {input.r*gains.r, input.g*gains.g, input.b*gains.b});
}

Rgb ColorHeadTransform::printerOffsets() const {
    return {-std::log10(gains.r), -std::log10(gains.g), -std::log10(gains.b)};
}

Rgb ColorHeadTransform::blend(Rgb input, Rgb graded) const {
    if (preserveExposure > 0.0f) {
        const float original = luma(input);
        const float changed = luma(graded);
        // Signed, out-of-gamut pixels can have zero or negative luminance.
        // Keep their gains finite and leave compensation to later gamut handling.
        if (original > 0.0f && changed > 0.000001f) {
            const float ratio = original/changed;
            const float correction = 1.0f+(ratio-1.0f)*preserveExposure;
            graded = {graded.r*correction, graded.g*correction, graded.b*correction};
        }
    }
    return {input.r+(graded.r-input.r)*impact,
            input.g+(graded.g-input.g)*impact,
            input.b+(graded.b-input.b)*impact};
}

}  // namespace film
