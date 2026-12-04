#include "stock_model.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <iterator>

namespace film {
namespace {

#include "generated/vision3_500t_2383.inc"
#include "generated/vision3_print_response.inc"

static_assert(std::size(cube) == cubeSize*cubeSize*cubeSize*3);
static_assert(std::size(balancedExposure) == exposureSize*exposureSize*exposureSize);
static_assert(std::size(projectedLogXyz) == projectionSize*projectionSize*projectionSize);
static_assert(std::size(printCharacteristic) == curveSize);

// Encode linear DaVinci Wide Gamut using the OpenFilm baker's input convention.
float intermediate(float linear) {
    const float code = linear <= 0.00262409f ? linear*10.44426855f
        : (std::log2(linear+0.0075f)+7.0f)*0.07329248f;
    return std::clamp(code, 0.0f, 1.0f);
}

std::array<float, 3> stockCoordinates(Rgb sceneLinear) {
    std::array<float, 3> code{};
    for (int channel = 0; channel < 3; ++channel) {
        const auto& row = inputMatrix[channel];
        const float linear = row[0]*sceneLinear.r+row[1]*sceneLinear.g+row[2]*sceneLinear.b;
        code[channel] = intermediate(std::isfinite(linear) ? linear : 0.0f);
    }
    return code;
}

// Interpolate the four corners of the tetrahedron containing normalized RGB.
template <int Size, typename Read>
Rgb tetrahedral(const std::array<float, 3>& coordinate, const Read& read) {
    constexpr std::array<std::size_t, 3> stride{1, Size, Size*Size};
    std::array<float, 3> fraction{};
    std::size_t base = 0;
    for (int axis = 0; axis < 3; ++axis) {
        const float position = coordinate[axis]*(Size-1);
        const auto index = std::min(static_cast<int>(position), Size-2);
        base += index*stride[axis];
        fraction[axis] = position-index;
    }
    std::array<int, 3> order{0, 1, 2};
    auto swapIfNeeded = [&](int a, int b) {
        if (fraction[order[a]] < fraction[order[b]]) std::swap(order[a], order[b]);
    };
    swapIfNeeded(0, 1);
    swapIfNeeded(1, 2);
    swapIfNeeded(0, 1);
    const auto a = read(base);
    base += stride[order[0]];
    const auto b = read(base);
    base += stride[order[1]];
    const auto c = read(base);
    const auto d = read(base+stride[order[2]]);
    const float high = fraction[order[0]];
    const float mid = fraction[order[1]];
    const float low = fraction[order[2]];
    auto channel = [&](float x, float y, float z, float w) {
        return (1-high)*x+(high-mid)*y+(mid-low)*z+low*w;
    };
    return {channel(a.r,b.r,c.r,d.r), channel(a.g,b.g,c.g,d.g), channel(a.b,b.b,c.b,d.b)};
}

float curve(float exposure, float low, float high, float Rgb::* channel) {
    const float position = std::clamp((exposure-low)/(high-low), 0.0f, 1.0f)*(curveSize-1);
    const auto index = std::min(static_cast<int>(position), curveSize-2);
    const float fraction = position-index;
    const float a = printCharacteristic[index].*channel;
    const float b = printCharacteristic[index+1].*channel;
    return a+(b-a)*fraction;
}

float densityCoordinate(float density, float low, float high) {
    return std::sqrt(std::clamp((density-low)/(high-low), 0.0f, 1.0f));
}

}  // namespace

Rgb renderVision3Print(Rgb sceneLinear) {
    const auto printed = tetrahedral<cubeSize>(stockCoordinates(sceneLinear), [](std::size_t index) {
        const auto i = index*3;
        return Rgb{cube[i], cube[i+1], cube[i+2]};
    });
    return {std::pow(printed.r, 2.4f), std::pow(printed.g, 2.4f), std::pow(printed.b, 2.4f)};
}

Rgb vision3PrinterExposure(Rgb sceneLinear) {
    return tetrahedral<exposureSize>(stockCoordinates(sceneLinear),
        [](std::size_t index) { return balancedExposure[index]; });
}

Rgb projectVision3Print(Rgb exposure) {
    const Rgb density{
        curve(exposure.r, printExposureMin.r, printExposureMax.r, &Rgb::r),
        curve(exposure.g, printExposureMin.g, printExposureMax.g, &Rgb::g),
        curve(exposure.b, printExposureMin.b, printExposureMax.b, &Rgb::b)};
    const std::array<float, 3> coordinates{
        densityCoordinate(density.r, printDensityMin.r, printDensityMax.r),
        densityCoordinate(density.g, printDensityMin.g, printDensityMax.g),
        densityCoordinate(density.b, printDensityMin.b, printDensityMax.b)};
    const auto logXyz = tetrahedral<projectionSize>(coordinates,
        [](std::size_t index) { return projectedLogXyz[index]; });
    const Rgb xyz{std::exp2(logXyz.r*3.3219281f), std::exp2(logXyz.g*3.3219281f),
                  std::exp2(logXyz.b*3.3219281f)};
    auto channel = [&](Rgb row) { return std::max(0.0f, row.r*xyz.r+row.g*xyz.g+row.b*xyz.b); };
    return {channel(printDisplayMatrix[0]), channel(printDisplayMatrix[1]), channel(printDisplayMatrix[2])};
}

}  // namespace film
