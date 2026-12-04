#pragma once

#include "film.h"

namespace film {

// Decode normalized full-range camera code values to straight linear Rec.709.
// Log profile inputs outside the normalized range hold the nearest table endpoint.
Rgb decodeCameraInput(Rgb encoded, CameraProfile profile);

// Interpret the selected source and convert to linear Rec.709 working RGB.
Rgb decodeInput(Rgb encoded, InputSource source, CameraProfile camera);

}  // namespace film
