#pragma once

#include "film.h"

namespace film {

// Blur a packed scalar frame in place with two separable box passes.
// Call with a positive radius and matching dimensions.
void spread(std::vector<float>& mask, int width, int height, int radius);

// RGB overload uses the same kernel independently on all three channels.
void spread(std::vector<Rgb>& mask, int width, int height, int radius);

}  // namespace film
