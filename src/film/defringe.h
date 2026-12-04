#pragma once

#include "film.h"

namespace film {

// Suppress narrow green and purple chroma spikes adjacent to contrasting,
// lower-chroma pixels. Input is full-frame straight linear Rec.709.
void applyDefringe(std::vector<Rgb>& pixels, int width, int height,
                   const DefringeSettings& settings);

}  // namespace film
