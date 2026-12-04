#pragma once

#include "film.h"

namespace film {

// Map straight, linear Rec.709 RGB through the auto-balanced 500T-to-2383
// negative/print simulation. Returns linear Rec.709 display light.
Rgb renderVision3Print(Rgb sceneLinear);

// Convert scene RGB to balanced log10 exposure on the three print layers.
Rgb vision3PrinterExposure(Rgb sceneLinear);

// Develop the 2383 characteristic curves and project the resulting dyes.
// The argument is the log10 exposure hitting each print layer.
Rgb projectVision3Print(Rgb exposure);

}  // namespace film
