#include "grain.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>

namespace film {
namespace {

float unit(float x) { return std::clamp(x, 0.0f, 1.0f); }
float mix(float a, float b, float t) { return a + (b-a)*t; }
float luma(Rgb c) { return 0.2126f*c.r + 0.7152f*c.g + 0.0722f*c.b; }

// Integer lattice hash adapted from RCS Film Grain. See THIRD_PARTY.md.
float hash(int x, int y, std::uint32_t seed) {
    auto h = std::uint32_t(x)*0x9E3779B1u ^ std::uint32_t(y)*0x85EBCA77u ^
             seed*0xC2B2AE3Du;
    h ^= h >> 16;
    h *= 0x7FEB352Du;
    h ^= h >> 15;
    h *= 0x846CA68Bu;
    h ^= h >> 16;
    return float(h & 0x00FFFFFFu) / 16777216.0f;
}

float noise(float x, float y, std::uint32_t seed) {
    const int ix = int(std::floor(x));
    const int iy = int(std::floor(y));
    const float fx = x - ix;
    const float fy = y - iy;
    auto dot = [&](int dx, int dy) {
        const float angle = hash(ix+dx, iy+dy, seed)*6.2831853f;
        return std::cos(angle)*(fx-dx) + std::sin(angle)*(fy-dy);
    };
    auto fade = [](float t) { return t*t*t*(t*(6*t-15)+10); };
    return mix(mix(dot(0,0), dot(1,0), fade(fx)),
               mix(dot(0,1), dot(1,1), fade(fx)), fade(fy));
}

#include "generated/vision3_grain.inc"

struct Direction { float x, y; };

// The stock path needs six noise fields. Cache 256 evenly spaced unit
// gradients to keep its per-pixel work free of trigonometric calls.
const std::array<Direction, 256> directions = [] {
    std::array<Direction, 256> result{};
    for (std::size_t i = 0; i < result.size(); ++i) {
        const auto theta = static_cast<float>(i)*(6.2831853f/result.size());
        result[i] = {std::cos(theta), std::sin(theta)};
    }
    return result;
}();

float dyeField(float x, float y, std::uint32_t seed) {
    const int ix = int(std::floor(x));
    const int iy = int(std::floor(y));
    const float fx = x-ix;
    const float fy = y-iy;
    auto dot = [&](int dx, int dy) {
        const auto direction = directions[static_cast<unsigned>(hash(ix+dx, iy+dy, seed)*256.0f)];
        return direction.x*(fx-dx) + direction.y*(fy-dy);
    };
    auto fade = [](float t) { return t*t*t*(t*(6*t-15)+10); };
    return mix(mix(dot(0,0), dot(1,0), fade(fx)),
               mix(dot(0,1), dot(1,1), fade(fx)), fade(fy));
}

// Convert neutral scene exposure into the baker's log sampling coordinate.
float responseCoordinate(float linear) {
    const float code = linear <= 0.00262409f ? linear*10.44426855f
        : (std::log2(linear+0.0075f)+7.0f)*0.07329248f;
    return unit(code)*static_cast<float>(std::size(grainResponses)-1);
}

}  // namespace

GrainField::GrainField(float amount, float sizeAt1080p, int frameHeight, std::uint32_t frame,
                       float formatScale)
    : amount(unit(amount)),
      size(std::max(0.30f, std::clamp(sizeAt1080p, 0.3f, 8.0f)*frameHeight/1080.0f*formatScale)),
      seed(frame*17u) {}

Rgb GrainField::stockDelta(Rgb negativeInput, int x, int y) const {
    const float luminance = luma(negativeInput);
    if (!std::isfinite(luminance)) return {};

    const auto coordinate = responseCoordinate(luminance);
    const auto index = std::min(static_cast<std::size_t>(coordinate), std::size(grainResponses)-2);
    const float fraction = coordinate-index;
    const float fx = (x*0.76f-y*0.64f)/size;
    const float fy = (x*0.64f+y*0.76f)/size;
    const float strength = 6.0f*amount;
    Rgb delta{};
    for (int layer = 0; layer < 6; ++layer) {
        // The print's dye clouds are finer than the negative's. Roll off
        // undersampled texture rather than adding sharp noise at small sizes.
        const float frequency = layer >= 3 ? 2.5f : 1.0f;
        const float antialias = unit(size/(0.65f*frequency));
        const float field = dyeField(fx*frequency+0.31f*layer, fy*frequency-0.43f*layer,
                                     seed+101u*static_cast<unsigned>(layer));
        const float weight = field*strength*antialias;
        const auto& low = grainResponses[index][layer];
        const auto& high = grainResponses[index+1][layer];
        delta.r += mix(low.r, high.r, fraction)*weight;
        delta.g += mix(low.g, high.g, fraction)*weight;
        delta.b += mix(low.b, high.b, fraction)*weight;
    }
    return delta;
}

Rgb GrainField::applyLegacy(Rgb encoded, int x, int y) const {
    const float light = unit(luma(encoded));
    const float weight = std::pow(4*light*(1-light), 0.35f);
    const float field = noise((x*0.76f-y*0.64f)/size, (x*0.64f+y*0.76f)/size, seed);
    const float fine = 2*hash(x, y, seed+71u)-1;
    const float n = amount*0.16f*weight*(field+0.22f*fine);
    return {encoded.r+n, encoded.g+n, encoded.b+n};
}

}  // namespace film
