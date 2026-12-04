#pragma once

#include <vector>

namespace film {

// Blur a packed scalar frame in place with two separable box passes.
// Call with a positive radius and matching dimensions.
void spread(std::vector<float>& mask, int width, int height, int radius);

}  // namespace film
