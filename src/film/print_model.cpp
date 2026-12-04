#include "print_model.h"
#include "stock_model.h"
#include "color_head.h"

#include <algorithm>
#include <cmath>

namespace film {
namespace {

float unit(float value) { return std::clamp(value, 0.0f, 1.0f); }
float luma(Rgb c) { return 0.2126f*c.r + 0.7152f*c.g + 0.0722f*c.b; }
float mix(float a, float b, float t) { return a + (b-a)*t; }

float printCurve(float value) {
    // Normalize the shoulder around diffuse white and keep 18% near its input.
    value = std::max(0.0f, value);
    const float toe = value*value / (value+0.035f);
    return 1.37f*toe / (0.38f+toe);
}

Rgb printLook(Rgb c, float density) {
    const float gray = std::max(0.0f, luma(c));
    const float mapped = printCurve(gray*density);
    const float scale = gray > 0.0f ? mapped/gray : 0.0f;
    const float shadow = mapped*(1-unit(mapped))*(1-unit(mapped));
    const float warm = unit(mapped)*unit(mapped)*(1-unit(mapped));
    return {mix(mapped, c.r*scale, 0.91f) + 0.11f*warm - 0.045f*shadow,
            mix(mapped, c.g*scale, 0.91f) + 0.025f*warm + 0.020f*shadow,
            mix(mapped, c.b*scale, 0.91f) - 0.13f*warm + 0.075f*shadow};
}

// Apply the Cineon utility convention with black at code 95 and white at 695.
float cineonEncode(float value) {
    constexpr float blackOffset = 0.01f;
    return (695.0f + 300.0f*std::log10(blackOffset+(1.0f-blackOffset)*value))/1023.0f;
}

}  // namespace

PrintTransform::PrintTransform(const PrintSettings& settings, FilmStock stock, float printDensity)
    : profile(stock == FilmStock::none && settings.profile != PrintProfile::cineon
                  ? PrintProfile::linear : settings.profile),
      uses2383(profile == PrintProfile::kodak2383 ||
               (profile == PrintProfile::automatic && stock == FilmStock::vision3_500t_2383)),
      density(std::pow(10.0f, -std::clamp(printDensity, -1.0f, 1.0f))),
      exposure(std::exp2(std::clamp(settings.exposureEv, -4.0f, 4.0f))),
      printerExposureOffset(-0.3010299957f*std::clamp(settings.exposureEv, -4.0f, 4.0f)),
      contrast(std::exp2(std::clamp(settings.tonalContrast, -100.0f, 100.0f)*0.005f)),
      colorDensity(std::clamp(settings.colorDensity, -100.0f, 100.0f)*0.01f),
      saturation(std::clamp(settings.saturation, 0.0f, 200.0f)*0.01f),
      warmth(uses2383 ? (6500.0f-std::clamp(settings.targetWhiteKelvin, 5500.0f, 6500.0f))*0.001f : 0.0f),
      limiter(settings.analogueRangeLimiter) {}

Rgb PrintTransform::apply(Rgb negativeInput, Rgb stockGrain,
                          const ColorHeadTransform* head, Rgb offsets) const {
    Rgb c = negativeInput;
    if (uses2383) {
        c = renderVision3Print(negativeInput);
        if (printerExposureOffset != 0.0f || head) {
            const auto base = vision3PrinterExposure(negativeInput);
            const auto projectedBase = projectVision3Print(base);
            const Rgb exposed{base.r+printerExposureOffset, base.g+printerExposureOffset,
                              base.b+printerExposureOffset};
            auto adjusted = printerExposureOffset != 0.0f ? projectVision3Print(exposed) : projectedBase;
            if (head) {
                const auto filtered = projectVision3Print(
                    {exposed.r+offsets.r, exposed.g+offsets.g, exposed.b+offsets.b});
                adjusted = head->blend(adjusted, filtered);
            }
            // Anchor the staged difference to the original neutral bake so
            // the controls remain continuous at zero and old grades match.
            c = {c.r+(adjusted.r-projectedBase.r), c.g+(adjusted.g-projectedBase.g),
                 c.b+(adjusted.b-projectedBase.b)};
        }
        c = {(c.r+stockGrain.r)*density, (c.g+stockGrain.g)*density, (c.b+stockGrain.b)*density};
    } else if (profile == PrintProfile::automatic) {
        c = printLook(negativeInput, density);
    } else {
        c = {c.r*density, c.g*density, c.b*density};
    }
    const float tonalExposure = uses2383 ? 1.0f : exposure;
    if (tonalExposure != 1.0f || contrast != 1.0f) {
        auto tone = [&](float channel) {
            return 0.18f*std::pow(std::max(0.0f, channel)*tonalExposure/0.18f, contrast);
        };
        c = {tone(c.r), tone(c.g), tone(c.b)};
    }
    if (warmth != 0.0f) {
        const Rgb gains{1.0f+0.09f*warmth, 1.0f, 1.0f-0.24f*warmth};
        const float normalizer = luma(gains);
        c = {c.r*gains.r/normalizer, c.g/normalizer, c.b*gains.b/normalizer};
    }
    if (colorDensity != 0.0f || saturation != 1.0f) {
        const float gray = luma(c);
        const float high = std::max({c.r, c.g, c.b});
        const float low = std::min({c.r, c.g, c.b});
        const float chroma = unit((high-low)/std::max(0.01f, high));
        const float darkening = std::exp2(-0.6f*colorDensity*chroma);
        const float colorAmount = saturation*std::max(0.0f, 1.0f+0.45f*colorDensity*chroma);
        c = {mix(gray, c.r, colorAmount)*darkening,
             mix(gray, c.g, colorAmount)*darkening,
             mix(gray, c.b, colorAmount)*darkening};
    }
    if (limiter) {
        // Soft toe and shoulder leave room at either end of the display range.
        auto limit = [](float v) {
            if (v < 0.04f) return 0.01f+0.03f*std::exp((v-0.04f)/0.03f);
            if (v > 0.8f) return 0.8f-0.18f*std::expm1(-(v-0.8f)/0.18f);
            return v;
        };
        c = {limit(c.r), limit(c.g), limit(c.b)};
    }
    return c;
}

Rgb PrintTransform::encode(Rgb linear, bool applyProfile) const {
    auto channel = [&](float value) {
        value = std::max(0.0f, value);
        if (applyProfile && profile == PrintProfile::cineon) return cineonEncode(value);
        return std::pow(value, 1.0f/2.4f);
    };
    return {channel(linear.r), channel(linear.g), channel(linear.b)};
}

}  // namespace film
