#include "bloom.h"
#include "light_spread.h"
#include "parallel_rows.h"

#include <algorithm>
#include <cmath>

namespace film {
namespace {

float unit(float x) { return std::clamp(x, 0.0f, 1.0f); }
float luma(Rgb c) { return 0.2126f*c.r+0.7152f*c.g+0.0722f*c.b; }
float smooth(float t) { return t*t*(3.0f-2.0f*t); }
Rgb mix(Rgb a, Rgb b, float t) {
    return {a.r+(b.r-a.r)*t, a.g+(b.g-a.g)*t, a.b+(b.b-a.b)*t};
}

// Area averaging retains the contribution of single-pixel emitters in the
// wide lobe rather than skipping them when reducing the frame resolution.
std::vector<Rgb> reduce(const std::vector<Rgb>& source, int w, int h,
                        int outW, int outH, int factor) {
    std::vector<Rgb> out(static_cast<std::size_t>(outW)*outH);
    parallelRows(outH, source.size(), [&](int first, int last) {
        for (int y = first; y < last; ++y) {
            const int bottom = std::min(h, (y+1)*factor);
            for (int x = 0; x < outW; ++x) {
                const int right = std::min(w, (x+1)*factor);
                Rgb sum{};
                for (int j = y*factor; j < bottom; ++j) {
                    for (int i = x*factor; i < right; ++i) {
                        const auto pixel = source[static_cast<std::size_t>(j)*w+i];
                        sum.r += pixel.r;
                        sum.g += pixel.g;
                        sum.b += pixel.b;
                    }
                }
                const float count = static_cast<float>((bottom-y*factor)*(right-x*factor));
                out[static_cast<std::size_t>(y)*outW+x] = {sum.r/count, sum.g/count, sum.b/count};
            }
        }
    });
    return out;
}

// Bilinear reconstruction at pixel centers keeps the coarse tail smooth.
Rgb sampleWide(const std::vector<Rgb>& field, int width, int height, float x, float y) {
    x = std::clamp(x, 0.0f, static_cast<float>(width-1));
    y = std::clamp(y, 0.0f, static_cast<float>(height-1));
    const int x0 = static_cast<int>(x);
    const int y0 = static_cast<int>(y);
    const int x1 = std::min(x0+1, width-1);
    const int y1 = std::min(y0+1, height-1);
    auto at = [&](int column, int row) { return field[static_cast<std::size_t>(row)*width+column]; };
    return mix(mix(at(x0,y0), at(x1,y0), x-x0), mix(at(x0,y1), at(x1,y1), x-x0), y-y0);
}

}  // namespace

BloomField::BloomField(const std::vector<Rgb>& scene, int width, int height,
                       float impact, const BloomSettings& settings)
    : width(width), protection(unit(settings.saveLights*0.01f)) {
    const float drive = unit(impact)*std::exp2(4.0f*(unit(settings.amplify*0.01f)-0.5f));
    const float detail = unit(settings.details*0.01f);
    nearAmount = drive*(0.15f+0.70f*detail);
    wideAmount = drive-nearAmount;
    if (drive == 0.0f) return;

    const float threshold = 0.12f+0.60f*(1.0f-unit(settings.highlights*0.01f))
                            +1.15f*unit(settings.sourceLimiter*0.01f);
    const float saturation = unit(settings.saturation*0.01f);
    nearLight.resize(scene.size());
    parallelRows(height, scene.size(), [&](int first, int last) {
        for (auto i = static_cast<std::size_t>(first)*width;
             i < static_cast<std::size_t>(last)*width; ++i) {
            const auto pixel = scene[i];
            const Rgb color{std::max(0.0f, pixel.r), std::max(0.0f, pixel.g), std::max(0.0f, pixel.b)};
            const float gray = luma(color);
            const float energy = 0.55f*gray+0.45f*std::max({color.r, color.g, color.b});
            const float excess = std::max(0.0f, energy-threshold);
            // Soft-knee selection prevents threshold flicker. Compress the
            // extreme tail so a single HDR pixel cannot overwhelm the frame.
            const float gain = excess*smooth(unit(excess/0.24f)) /
                               ((1.0f+excess*0.25f)*std::max(energy, 0.00001f));
            const auto tint = mix({gray, gray, gray}, color, saturation);
            nearLight[i] = {tint.r*gain, tint.g*gain, tint.b*gain};
        }
    });

    const float diffusion = std::exp2(4.0f*(unit(settings.diffusion*0.01f)-0.5f));
    const int radius = std::max(1, static_cast<int>(std::lround(height/110.0f*diffusion)));
    reduction = radius >= 6 ? 4 : radius >= 2 ? 2 : 1;
    wideWidth = (width+reduction-1)/reduction;
    wideHeight = (height+reduction-1)/reduction;
    wideLight = reduce(nearLight, width, height, wideWidth, wideHeight, reduction);
    spread(nearLight, width, height, radius);
    spread(wideLight, wideWidth, wideHeight, std::max(2, radius*4/reduction));
}

Rgb BloomField::sample(int x, int y, Rgb receiver) const {
    if (nearLight.empty()) return {};

    const auto near = nearLight[static_cast<std::size_t>(y)*width+x];
    const auto wide = sampleWide(wideLight, wideWidth, wideHeight,
                                 (x+0.5f)/reduction-0.5f, (y+0.5f)/reduction-0.5f);
    const float peak = std::max({receiver.r, receiver.g, receiver.b});
    const float retain = 1.0f-0.97f*protection*smooth(unit((peak-0.45f)/0.70f));
    return {std::max(0.0f, near.r*nearAmount+wide.r*wideAmount)*retain,
            std::max(0.0f, near.g*nearAmount+wide.g*wideAmount)*retain,
            std::max(0.0f, near.b*nearAmount+wide.b*wideAmount)*retain};
}

}  // namespace film
