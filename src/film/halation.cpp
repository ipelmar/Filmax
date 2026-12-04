#include "halation.h"
#include "light_spread.h"

#include <algorithm>
#include <cmath>

namespace film {
namespace {

float unit(float x) { return std::clamp(x, 0.0f, 1.0f); }
float luma(Rgb rgb) { return 0.2126f*rgb.r + 0.7152f*rgb.g + 0.0722f*rgb.b; }
float smoothstep(float x) { return x*x*(3.0f-2.0f*x); }

}  // namespace

HalationField::HalationField(const std::vector<Rgb>& scene, int width, int height,
                             float amount, const HalationSettings& settings,
                             float formatScale)
    : impact(unit(amount)), globalMix(unit(settings.globalDiffusion*0.01f)),
      sensitivity(std::exp2(4.0f*(unit(settings.amplify*0.01f)-0.5f))),
      green(0.16f*std::exp2(3.0f*(unit(settings.hue*0.01f)-0.5f))),
      backgroundGain(unit(settings.backgroundGain*0.01f)), blueComp(unit(settings.blueComp*0.01f)) {
    if (impact == 0.0f) return;
    // Stronger returns expose more of the green-sensitive layer.
    // The present renderer is normalized for a subtle default halo. Use
    // creative gain for the no-backing variant instead of raw reflectance ratios.
    if (settings.noRemjet) sensitivity *= 2.75f;
    green *= 1.0f+0.25f*std::max(0.0f, std::log2(sensitivity));

    // Standard SDR highlights often sit well below diffuse white. Include
    // strong individual channels so a saturated emitter can still scatter.
    const float threshold = 0.10f+1.45f*unit(settings.sourceLimiter*0.01f);
    source.resize(scene.size());
    std::transform(scene.begin(), scene.end(), source.begin(), [threshold](Rgb c) {
        const float peak = std::max({c.r, c.g, c.b});
        const float energy = 0.30f*luma(c)+0.70f*peak;
        const float excess = std::clamp(energy-threshold, 0.0f, 2.0f);
        // A soft toe keeps a highlight from popping on as it crosses the threshold.
        return excess*smoothstep(unit(excess/0.22f));
    });

    const float baseRadius = std::max(1, height/110)*formatScale;
    const int nearRadius = std::max(1, static_cast<int>(std::lround(
        baseRadius*std::exp2(4.0f*(unit(settings.localDiffusion*0.01f)-0.25f)))));
    local = source;
    const float smoothing = unit(settings.smoothness*0.01f);
    if (smoothing > 0.0f) {
        // An isolated point has much less energy in this prefilter than a
        // broad emitter. Attenuate points before spreading the remaining light.
        auto area = source;
        spread(area, width, height, std::max(1, nearRadius/2));
        for (std::size_t i = 0; i < local.size(); ++i) {
            const float support = unit(2.0f*area[i]/std::max(0.0001f, source[i]));
            local[i] *= 1.0f-smoothing*(1.0f-support);
        }
    }
    if (globalMix > 0.0f) {
        global = local;
        const int farRadius = std::max(nearRadius*2,
            static_cast<int>(std::lround(baseRadius*(4.0f+16.0f*globalMix))));
        spread(global, width, height, farRadius);
    }
    spread(local, width, height, nearRadius);
}

Rgb HalationField::sample(std::size_t index, Rgb receiver) const {
    if (local.empty()) return {};

    // Only light arriving from brighter neighbors creates a visible fringe.
    // Subtracting the local source prevents a flat bright surface from glowing.
    const float core = source[index];
    const float nearLight = std::max(0.0f, local[index]-core);
    const float farLight = global.empty() ? 0.0f
        : 0.6f*globalMix*std::max(0.0f, global[index]-core);
    const float brightness = luma(receiver);
    const float background = 1.0f-(1.0f-backgroundGain)*smoothstep(unit(brightness/0.55f));
    const float blue = unit((receiver.b-0.5f*(receiver.r+receiver.g))/std::max(0.05f, receiver.b));
    const float red = 1.85f*(nearLight+farLight)*sensitivity*background*(1.0f+blueComp*blue)*impact;
    return {red, red*green, red*0.02f};
}

}  // namespace film
