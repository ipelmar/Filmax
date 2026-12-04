#include "film.h"
#include "bloom.h"
#include "camera_profile.h"
#include "color_head.h"
#include "defringe.h"
#include "halation.h"
#include "grain.h"
#include "film_format.h"
#include "parallel_rows.h"
#include "print_model.h"
#include "vignette.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <limits>

namespace film {
namespace {

float unit(float value) { return std::clamp(value, 0.0f, 1.0f); }
float luma(Rgb c) { return 0.2126f*c.r + 0.7152f*c.g + 0.0722f*c.b; }
float mix(float a, float b, float t) { return a + (b-a)*t; }

// Bring signed, out-of-gamut RGB to the zero-channel boundary by reducing
// chroma around its luminance. Leave in-gamut and extended highlights alone.
Rgb fitNegativeChannels(Rgb color) {
    const float low = std::min({color.r, color.g, color.b});
    if (low >= 0.0f) return color;

    const float gray = luma(color);
    if (gray <= 0.0f) return {};
    const float scale = gray/(gray-low);
    return {mix(gray, color.r, scale), mix(gray, color.g, scale), mix(gray, color.b, scale)};
}

// Prepare Expand once per frame. Luma mode changes encoded luma while
// retaining channel differences until the output format applies its limits.
class ExpandTransform {
public:
    explicit ExpandTransform(const ExpandSettings& settings)
        : black(std::clamp(settings.blackPoint, -50.0f, 49.0f)*0.01f),
          gain(1.0f/(std::clamp(settings.whitePoint, 51.0f, 150.0f)*0.01f-black)),
          profile(settings.profile) {}

    bool active() const { return black != 0.0f || gain != 1.0f; }

    Rgb apply(Rgb pixel) const {
        if (profile == ExpandProfile::luma) {
            const float y = luma(pixel);
            const float delta = remap(y)-y;
            return {pixel.r+delta, pixel.g+delta, pixel.b+delta};
        }
        return {remap(pixel.r), remap(pixel.g), remap(pixel.b)};
    }

private:
    float remap(float value) const { return (value-black)*gain; }

    float black;
    float gain;
    ExpandProfile profile;
};

// Resolve enabled stages without changing the saved parameters. Disabling
// Print keeps the neutral film stock transform; disabling Film selects a
// neutral input for independent print adjustments.
Settings activeSettings(const Settings& requested) {
    auto active = requested;
    const auto& enable = requested.enabled;
    if (!enable.input) {
        active.source = InputSource::rec709;
        active.exposureEv = active.temperature = active.tint = 0.0f;
        active.defringe.enabled = false;
    }
    if (!enable.film) {
        active.stock = FilmStock::none;
        active.format = FilmFormat::custom;
        active.pushPullEv = 0.0f;
    }
    if (!enable.print) {
        active.print = {};
        active.printDensity = 0.0f;
        active.look = enable.film ? 1.0f : 0.0f;
    }
    if (!enable.colorHead) active.colorHead.impact = 0.0f;
    if (!enable.expand) active.expand = {};
    if (!enable.halation) {
        active.halation = 0.0f;
        active.halationControls.maskMode = false;
    }
    if (!enable.bloom) {
        active.bloom = 0.0f;
        active.bloomControls.maskMode = false;
    }
    if (!enable.grain) active.grain = 0.0f;
    if (!enable.vignette) active.vignette.exposureEv = 0.0f;
    if (!enable.filmMotion) active.filmBreath = 0.0f;
    return active;
}

// Render an isolated light field with a two-stop display lift for inspection.
template <typename Light>
void showLightMask(std::vector<Rgb>& image, int width, int height, const Light& sample) {
    parallelRows(height, image.size(), [&](int first, int last) {
        for (int y = first; y < last; ++y) {
            for (int x = 0; x < width; ++x) {
                const auto i = static_cast<std::size_t>(y)*width+x;
                const auto light = sample(x, y, i, image[i]);
                auto encode = [](float v) { return std::pow(unit(4.0f*v), 1.0f/2.4f); };
                image[i] = {encode(light.r), encode(light.g), encode(light.b)};
            }
        }
    });
}

}  // namespace

std::vector<Rgb> render(const std::vector<Rgb>& input, int width, int height,
                        std::uint32_t frame, const Settings& requested, OutputRange range) {
    if (width <= 0 || height <= 0 || std::size_t(width)*height != input.size())
        throw std::invalid_argument("Invalid film frame dimensions");

    const auto settings = activeSettings(requested);
    const float phase = static_cast<float>(frame % 1440);
    const float breathing = unit(settings.filmBreath) *
        (0.70f*std::sin(phase*6.2831853f/120.0f) +
         0.30f*std::sin(phase*6.2831853f/32.0f));
    const float exposure = std::exp2(std::clamp(settings.exposureEv, -8.0f, 8.0f) + breathing);
    const float temperature = std::clamp(settings.temperature, -100.0f, 100.0f);
    const float tint = std::clamp(settings.tint, -100.0f, 100.0f);
    const Rgb balance{std::exp2(0.008f*temperature), std::exp2(-0.006f*tint),
                      std::exp2(-0.008f*temperature)};
    const float normalizedExposure = temperature == 0 && tint == 0 ? exposure : exposure / luma(balance);
    const PrintTransform print(settings.print, settings.stock, settings.printDensity);
    const ColorHeadTransform colorHead(settings.colorHead);
    const float look = unit(settings.look);
    const float bloom = unit(settings.bloom);
    const float grain = unit(settings.grain);
    const float pushPull = std::clamp(settings.pushPullEv, -2.0f, 2.0f);
    const float developmentGain = std::exp2(pushPull);
    const float developmentContrast = std::exp2(0.12f*pushPull);
    const ExpandTransform expand(settings.expand);
    const bool expandActive = expand.active();
    const VignetteTransform vignette(width, height, settings.vignette);
    if (!vignette.active() && !settings.halationControls.maskMode && !settings.bloomControls.maskMode && !colorHead.active() && settings.source == InputSource::rec709 && !settings.defringe.enabled && !expandActive && exposure == 1 && temperature == 0 && tint == 0 && look == 0 && settings.halation <= 0 && bloom == 0 && grain == 0)
        return input;

    std::vector<Rgb> output(input.size());
    parallelRows(height, output.size(), [&](int first, int last) {
        const auto begin = static_cast<std::size_t>(first)*width;
        const auto end = static_cast<std::size_t>(last)*width;
        for (auto i = begin; i < end; ++i) {
            const auto c = decodeInput(input[i], settings.source, settings.camera);
            output[i] = {c.r*normalizedExposure*balance.r,
                         c.g*normalizedExposure*balance.g,
                         c.b*normalizedExposure*balance.b};
        }
    });
    applyDefringe(output, width, height, settings.defringe);
    const float formatScale = filmFormatScale(settings.format);
    const HalationField halation(output, width, height,
        settings.bloomControls.maskMode && !settings.halationControls.maskMode ? 0.0f : settings.halation,
        settings.halationControls, formatScale);
    if (settings.halationControls.maskMode) {
        showLightMask(output, width, height, [&](int, int, std::size_t i, Rgb receiver) {
            return halation.sample(i, receiver);
        });
        return output;
    }

    const BloomField bloomField(output, width, height, bloom, settings.bloomControls);
    if (settings.bloomControls.maskMode) {
        showLightMask(output, width, height, [&](int x, int y, std::size_t, Rgb receiver) {
            return bloomField.sample(x, y, receiver);
        });
        return output;
    }

    const GrainField grainField(grain, settings.grainSize, height, frame, formatScale);
    const bool stockGrain = look > 0.0f && print.usesStockGrain();
    const bool opticalHead = stockGrain && colorHead.active();
    const auto printerOffsets = opticalHead ? colorHead.printerOffsets() : Rgb{};
    const float ceiling = range == OutputRange::bounded ? 1.0f
        : std::numeric_limits<float>::infinity();
    parallelRows(height, output.size(), [&](int first, int last) {
        for (int y = first; y < last; ++y) {
            for (int x = 0; x < width; ++x) {
                const auto i = std::size_t(y)*width+x;
                auto c = output[i];
                const auto halo = halation.sample(i, c);
                const auto glow = bloomField.sample(x, y, c);
                c = {c.r+halo.r+glow.r, c.g+halo.g+glow.g, c.b+halo.b+glow.b};
                Rgb printed = c;
                if (look > 0) {
                    // Model a development speed and contrast change around 18% gray.
                    // Only the film branch receives this approximation.
                    Rgb negativeInput = c;
                    if (pushPull != 0.0f) {
                        auto develop = [&](float channel) {
                            return 0.18f*developmentGain*
                                std::pow(std::max(0.0f, channel)/0.18f, developmentContrast);
                        };
                        negativeInput = {develop(c.r), develop(c.g), develop(c.b)};
                    }
                    const Rgb grainDelta = stockGrain && grain > 0.0f
                        ? grainField.stockDelta(negativeInput, x, y) : Rgb{};
                    printed = print.apply(negativeInput, grainDelta,
                                          opticalHead ? &colorHead : nullptr, printerOffsets);
                }
                const Rgb blended{mix(c.r, printed.r, look), mix(c.g, printed.g, look),
                                  mix(c.b, printed.b, look)};
                const auto graded = opticalHead ? blended : colorHead.apply(blended);
                const auto shaded = vignette.apply(graded, x, y);
                c = print.encode(fitNegativeChannels(shaded), look > 0.0f);
                if (expandActive) c = expand.apply(c);
                if (!stockGrain && grain > 0) c = grainField.applyLegacy(c, x, y);
                output[i] = {std::clamp(c.r, 0.0f, ceiling),
                             std::clamp(c.g, 0.0f, ceiling),
                             std::clamp(c.b, 0.0f, ceiling)};
            }
        }
    });
    return output;
}

}  // namespace film
