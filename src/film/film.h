#pragma once

#include <cstdint>
#include <vector>

namespace film {

struct Rgb {
    float r, g, b;
};

enum class FilmStock { legacy, vision3_500t_2383, none };

enum class ExpandProfile { normal, luma };

struct ExpandSettings {
    float blackPoint = 0.0f;    // Encoded input level in percent that maps to black.
    float whitePoint = 100.0f;  // Encoded input level in percent that maps to white.
    ExpandProfile profile = ExpandProfile::normal;
};

// Values follow the persistent camera-menu order. Append new profiles.
enum class CameraProfile {
    rec709, arriLogC3, arriLogC4, sonySgamut3, sonySgamut3Cine,
    sonyVenice, sonyVeniceCine, canonLog2, canonLog3, panasonicVLog,
    redLog3G10, appleLog, redLogFilm, djiDLog, davinciIntermediate,
    blackmagicGen5, fujiFLog, fujiFLog2, fujiFLog2C, nikonNLog, sonySLog2, count
};

enum class PrintProfile { automatic, linear, cineon, kodak2383 };

struct PrintSettings {
    PrintProfile profile = PrintProfile::automatic;
    float targetWhiteKelvin = 6500.0f;
    float exposureEv = 0.0f;
    float tonalContrast = 0.0f;  // percent change around middle gray
    float colorDensity = 0.0f;   // chroma-weighted density adjustment
    float saturation = 100.0f;  // percent of the original chroma
    bool analogueRangeLimiter = false;
};

enum class InputSource { rec709, rec2020, camera };

struct DefringeSettings {
    float amount = 0.5f;  // 0..1
    float radius = 3.0f;  // pixels at 1080p
    bool enabled = false;
};

struct ColorHeadSettings {
    float yellowBlue = 0.0f;       // negative yellow, positive blue
    float magentaGreen = 0.0f;     // negative magenta, positive green
    float cyanRed = 0.0f;          // negative cyan, positive red
    float preserveExposure = 100.0f;
    float impact = 100.0f;
};

// Menu order is stored in Premiere projects. Append new choices.
enum class FilmFormat { custom, super8, standard16, super35, mm65 };

struct HalationSettings {
    float sourceLimiter = 0.0f;       // 0..100, raises the brightness threshold
    float backgroundGain = 100.0f;  // 0..100, allows progressively brighter receivers
    float smoothness = 0.0f;        // 0..100, suppresses small light sources
    float localDiffusion = 25.0f;   // 0..100, near halo radius
    float globalDiffusion = 0.0f;   // 0..100, broad scatter amount and reach
    float amplify = 50.0f;        // 0..100, scatter sensitivity
    float hue = 50.0f;            // 0..100, red to amber
    float blueComp = 0.0f;        // 0..100, compensation on blue backgrounds
    bool maskMode = false;
    bool noRemjet = false;
};

struct BloomSettings {
    float highlights = 50.0f;      // Higher values include more of the tonal range.
    float sourceLimiter = 0.0f;    // Exclude the lower end of the selected range.
    float details = 50.0f;          // Balance tight highlight detail against the soft tail.
    float diffusion = 50.0f;        // Scale the scatter radius.
    float amplify = 50.0f;         // Drive the strength of the emitted light.
    float saveLights = 50.0f;      // Reduce added light on bright receivers.
    float saturation = 70.0f;      // Hue comes from the source. 0 makes it neutral.
    bool maskMode = false;
};

struct VignetteSettings {
    float exposureEv = 0.0f;
    float size = 75.0f;        // Radius in percent of the frame half-size.
    float feather = 50.0f;     // Transition width relative to the radius.
    float aspectRatio = 1.0f;  // Multiplier relative to the frame aspect.
    float centerX = 50.0f;     // Percent from the left edge.
    float centerY = 50.0f;     // Percent from the top edge.
};

struct ToolEnables {
    bool input = true;
    bool film = true;
    bool print = true;
    bool colorHead = true;
    bool expand = true;
    bool halation = true;
    bool bloom = true;
    bool grain = true;
    bool filmMotion = true;
    bool vignette = true;
};

struct Settings {
    float exposureEv = 0.0f;
    float printDensity = 0.0f;
    float look = 1.0f;
    float halation = 0.35f;
    float bloom = 0.25f;
    float grain = 0.20f;
    float grainSize = 1.6f;  // pixels at 1080p
    float temperature = 0.0f;  // -100 cool to +100 warm
    float tint = 0.0f;         // -100 green to +100 magenta
    float filmBreath = 0.0f;    // 0..1, peak exposure variation in stops
    FilmStock stock = FilmStock::legacy;
    ExpandSettings expand;
    CameraProfile camera = CameraProfile::rec709;
    float pushPullEv = 0.0f;   // Film development approximation, in stops.
    PrintSettings print;
    InputSource source = InputSource::rec709;
    DefringeSettings defringe;
    ColorHeadSettings colorHead;
    HalationSettings halationControls;
    FilmFormat format = FilmFormat::custom;
    BloomSettings bloomControls;
    ToolEnables enabled;
    VignetteSettings vignette;
};

enum class OutputRange { bounded, extended };

// Render packed RGB in the selected input encoding to SDR Rec.709 gamma 2.4 or Cineon-style log.
// Extended output retains values above reference white before host encoding.
// The input is straight RGB and the host owns alpha and pixel layout.
// Spatial amounts and look are 0..1. Density is additive in log10 exposure.
std::vector<Rgb> render(const std::vector<Rgb>& input, int width, int height,
                        std::uint32_t frame, const Settings& settings = {},
                        OutputRange range = OutputRange::bounded);

}  // namespace film
