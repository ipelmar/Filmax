#pragma once

#include "film.h"

namespace film {

// Scale spatial effects at a fixed output size by the ratio of the reference
// Super 35 gate width to the selected format's gate width.
inline float filmFormatScale(FilmFormat format) {
    constexpr float super35 = 24.89f;
    switch (format) {
        case FilmFormat::super8: return super35/5.79f;
        case FilmFormat::standard16: return super35/10.26f;
        case FilmFormat::mm65: return super35/52.48f;
        case FilmFormat::custom:
        case FilmFormat::super35: return 1.0f;
    }
    return 1.0f;
}

}  // namespace film
