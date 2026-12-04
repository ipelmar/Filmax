#include "defringe.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace film {
namespace {

float luma(Rgb rgb) {
    return 0.2126f*rgb.r + 0.7152f*rgb.g + 0.0722f*rgb.b;
}

// Opponent chroma expressed relative to the local signal, so the same
// thresholds work on both dark and bright edges.
float greenPurple(Rgb rgb) {
    const float largest = std::max({0.02f, rgb.r, rgb.g, rgb.b});
    return (rgb.g-0.5f*(rgb.r+rgb.b))/largest;
}

float fringeWeight(Rgb center, Rgb neighbor, float chroma) {
    const float centerLuma = luma(center);
    const float neighborLuma = luma(neighbor);
    const float lighting = std::max({0.04f, centerLuma, neighborLuma});
    const float edge = std::clamp((std::abs(neighborLuma-centerLuma)/lighting-0.12f)/0.35f, 0.0f, 1.0f);
    const float spike = std::clamp((std::abs(chroma)-std::abs(greenPurple(neighbor))-0.10f)/0.40f,
                                   0.0f, 1.0f);
    return edge*spike;
}

}  // namespace

void applyDefringe(std::vector<Rgb>& pixels, int width, int height,
                   const DefringeSettings& settings) {
    if (!settings.enabled || settings.amount <= 0.0f) return;

    const float amount = std::clamp(settings.amount, 0.0f, 1.0f);
    const int radius = std::clamp(static_cast<int>(std::lround(
        std::clamp(settings.radius, 1.0f, 12.0f)*height/1080.0f)), 1, 32);
    const auto original = pixels;
    constexpr std::array<std::array<int, 2>, 4> directions{{{1,0}, {-1,0}, {0,1}, {0,-1}}};
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const auto index = static_cast<std::size_t>(y)*width+x;
            const auto center = original[index];
            const float chroma = greenPurple(center);
            // Require both red and blue for purple; exclude red and blue edges.
            if (std::abs(chroma) < 0.12f ||
                (chroma < 0.0f && std::min(center.r, center.b) < 0.35f*std::max(center.r, center.b))) continue;

            float weight = 0.0f;
            for (int distance = 1; distance <= radius; ++distance) {
                for (const auto& direction : directions) {
                    const int nx = std::clamp(x+distance*direction[0], 0, width-1);
                    const int ny = std::clamp(y+distance*direction[1], 0, height-1);
                    weight = std::max(weight, fringeWeight(center, original[static_cast<std::size_t>(ny)*width+nx], chroma));
                }
            }
            const float gray = luma(center);
            const float keep = 1.0f-amount*weight;
            pixels[index] = {gray+(center.r-gray)*keep, gray+(center.g-gray)*keep,
                             gray+(center.b-gray)*keep};
        }
    }
}

}  // namespace film
