#include "camera_profile.h"

#include <algorithm>
#include <cmath>
#include <iterator>

namespace film {
namespace {

// Three 1D axis responses plus the black origin reproduce a log curve followed
// by a linear gamut conversion without a full RGB cube.
template <int Samples>
struct InputTable {
    Rgb black;
    Rgb axis[3][Samples];
};

template <int Samples>
Rgb sampleAxis(float value, const Rgb (&axis)[Samples]) {
    const float code = std::isfinite(value) ? std::clamp(value, 0.0f, 1.0f) : 0.0f;
    const float position = code*(Samples - 1);
    const int index = std::min(static_cast<int>(position), Samples - 2);
    const float fraction = position-index;
    const auto a = axis[index];
    const auto b = axis[index+1];
    return {a.r+(b.r-a.r)*fraction, a.g+(b.g-a.g)*fraction, a.b+(b.b-a.b)*fraction};
}

#include "generated/camera_tables.inc"

static_assert(std::size(cameraTables) + 1 == static_cast<unsigned>(CameraProfile::count));

}  // namespace

Rgb decodeCameraInput(Rgb encoded, CameraProfile profile) {
    const auto index = static_cast<unsigned>(profile);
    if (index == 0 || index >= static_cast<unsigned>(CameraProfile::count)) {
        auto decode = [](float code) { return std::pow(std::max(0.0f, code), 2.4f); };
        return {decode(encoded.r), decode(encoded.g), decode(encoded.b)};
    }

    const auto& table = cameraTables[index-1];
    const auto r = sampleAxis(encoded.r, table.axis[0]);
    const auto g = sampleAxis(encoded.g, table.axis[1]);
    const auto b = sampleAxis(encoded.b, table.axis[2]);
    return {table.black.r+r.r+g.r+b.r, table.black.g+r.g+g.g+b.g, table.black.b+r.b+g.b+b.b};
}

Rgb decodeInput(Rgb encoded, InputSource source, CameraProfile camera) {
    if (source == InputSource::camera) return decodeCameraInput(encoded, camera);
    const auto rgb = decodeCameraInput(encoded, CameraProfile::rec709);
    if (source == InputSource::rec2020) {
        // Linear BT.2020/D65 to linear BT.709/D65. Keep signed gamut values
        // through input processing, including highlights above reference white.
        return {1.660491f*rgb.r - 0.587641f*rgb.g - 0.072850f*rgb.b,
               -0.124550f*rgb.r + 1.132900f*rgb.g - 0.008350f*rgb.b,
               -0.018151f*rgb.r - 0.100579f*rgb.g + 1.118730f*rgb.b};
    }
    return rgb;
}

}  // namespace film
