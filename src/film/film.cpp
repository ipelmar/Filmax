#include "film.h"
#include "camera_profile.h"
#include "color_head.h"
#include "defringe.h"
#include "halation.h"
#include "grain.h"
#include "film_format.h"
#include "light_spread.h"
#include "parallel_rows.h"
#include "print_model.h"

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

}  // namespace

std::vector<Rgb> render(const std::vector<Rgb>& input, int width, int height,
                        std::uint32_t frame, const Settings& settings, OutputRange range) {
    if (width <= 0 || height <= 0 || std::size_t(width)*height != input.size())
        throw std::invalid_argument("Invalid film frame dimensions");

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
    if (!settings.halationControls.maskMode && !colorHead.active() && settings.source == InputSource::rec709 && !settings.defringe.enabled && !expandActive && exposure == 1 && temperature == 0 && tint == 0 && look == 0 && settings.halation <= 0 && bloom == 0 && grain == 0)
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
    const HalationField halation(output, width, height, settings.halation,
                                 settings.halationControls, formatScale);
    if (settings.halationControls.maskMode) {
        for (std::size_t i = 0; i < output.size(); ++i) {
            const auto halo = halation.sample(i, output[i]);
            // Display the faint linear scatter with a fixed two-stop lift.
            auto preview = [](float value) { return std::pow(unit(4.0f*value), 1.0f/2.4f); };
            output[i] = {preview(halo.r), preview(halo.g), preview(halo.b)};
        }
        return output;
    }

    std::vector<float> glow;
    if (bloom > 0.0f) {
        glow.resize(output.size());
        std::transform(output.begin(), output.end(), glow.begin(), [](Rgb c) {
            return std::clamp(luma(c)-0.55f, 0.0f, 2.0f);
        });
        spread(glow, width, height, std::max(1, height/95));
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
                const float white = glow.empty() ? 0.0f : glow[i]*bloom*0.34f;
                auto c = output[i];
                const auto halo = halation.sample(i, c);
                c = {c.r+halo.r+white, c.g+halo.g+white, c.b+halo.b+white};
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
                c = print.encode(fitNegativeChannels(opticalHead ? blended : colorHead.apply(blended)), look > 0.0f);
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
