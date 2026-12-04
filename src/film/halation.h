#pragma once

#include "film.h"

namespace film {

// Build near and optional far scatter from the defringed, linear-light frame.
// An empty field represents bypass and requires no full-frame storage.
class HalationField {
public:
    HalationField(const std::vector<Rgb>& scene, int width, int height,
                  float impact, const HalationSettings& settings, float formatScale = 1.0f);

    // Return the linear RGB light added at this receiver, with Impact applied.
    Rgb sample(std::size_t index, Rgb receiver) const;

private:
    std::vector<float> source;
    std::vector<float> local;
    std::vector<float> global;
    float impact;
    float globalMix;
    float sensitivity;
    float green;
    float backgroundGain;
    float blueComp;
};

}  // namespace film
