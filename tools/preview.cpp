#include "film.h"
#include "film_format.h"
#include "halation.h"
#include "color_head.h"
#include "defringe.h"
#include "camera_profile.h"
#include "print_model.h"
#include "stock_model.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {

using film::Rgb;

bool equal(Rgb a, Rgb b) {
    return a.r == b.r && a.g == b.g && a.b == b.b;
}

void check(bool result, const char* message) {
    if (!result) throw std::runtime_error(message);
}

// Exercise the print stage without camera conversion, grain, or host clipping.
void checkPrint() {
    using film::FilmStock;
    using film::PrintProfile;
    using film::PrintTransform;
    film::PrintSettings settings;
    settings.profile = PrintProfile::linear;
    const Rgb patch{0.5f, 0.25f, 0.1f};
    check(equal(PrintTransform(settings, FilmStock::legacy, 0).apply(patch), patch),
          "Linear print should preserve the input at default settings");
    settings.exposureEv = 1;
    check(PrintTransform(settings, FilmStock::legacy, 0).apply(patch).r > patch.r,
          "Print exposure should increase print light");
    settings.exposureEv = 0;
    settings.saturation = 0;
    const auto mono = PrintTransform(settings, FilmStock::legacy, 0).apply(patch);
    check(equal(mono, {mono.r, mono.r, mono.r}), "Zero print saturation should neutralize color");
    settings.saturation = 100;
    settings.analogueRangeLimiter = true;
    const PrintTransform limited(settings, FilmStock::legacy, 0);
    check(limited.apply({0, 0, 0}).r > 0 && limited.apply({2, 2, 2}).r < 1,
          "Analogue limiter should leave headroom at both ends");
    settings.profile = PrintProfile::cineon;
    const PrintTransform cineon(settings, FilmStock::legacy, 0);
    check(std::abs(cineon.encode({0, 1, 0}, true).r-95.0f/1023) < 0.0001f &&
          std::abs(cineon.encode({0, 1, 0}, true).g-695.0f/1023) < 0.0001f,
          "Cineon output should match the reference code values");
}

void checkInput() {
    using film::CameraProfile;
    using film::InputSource;
    const auto gray = film::decodeInput({0.5f, 0.5f, 0.5f}, InputSource::rec2020, CameraProfile::rec709);
    check(std::abs(gray.r-gray.g) < 0.0001f && std::abs(gray.r-gray.b) < 0.0001f,
          "Rec.2020 conversion should preserve a neutral");
    const auto red = film::decodeInput({1, 0, 0}, InputSource::rec2020, CameraProfile::rec709);
    check(red.r > 1.6f && red.g < 0 && red.b < 0, "Rec.2020 input must convert its primaries");
    film::Settings settings;
    settings.source = InputSource::rec2020;
    settings.look = settings.halation = settings.bloom = settings.grain = 0;
    const auto mapped = film::render({{1,0,0}}, 1, 1, 0, settings, film::OutputRange::extended)[0];
    const float mappedLuma = 0.2126f*std::pow(mapped.r, 2.4f) + 0.7152f*std::pow(mapped.g, 2.4f)
                           + 0.0722f*std::pow(mapped.b, 2.4f);
    const float inputLuma = 0.2126f*red.r + 0.7152f*red.g + 0.0722f*red.b;
    check(std::abs(mappedLuma-inputLuma) < 0.0001f && mapped.g >= 0 && mapped.b >= 0,
          "Gamut fitting should preserve luminance on a saturated Rec.2020 primary");
    struct LogGray { CameraProfile profile; float code; };
    const LogGray references[] = {
        {CameraProfile::blackmagicGen5, 0.38356164f},
        {CameraProfile::fujiFLog, 0.45931846f}, {CameraProfile::fujiFLog2, 0.39100724f},
        {CameraProfile::fujiFLog2C, 0.39100724f}, {CameraProfile::nikonNLog, 0.36366777f},
        {CameraProfile::sonySLog2, 0.33953252f}
    };
    for (const auto& reference : references) {
        const auto decoded = film::decodeCameraInput({reference.code, reference.code, reference.code},
                                                     reference.profile);
        check(std::abs(decoded.r-0.18f) < 0.001f && std::abs(decoded.r-decoded.g) < 0.001f &&
              std::abs(decoded.r-decoded.b) < 0.001f, "Camera 18% gray should decode neutrally");
    }
    const Rgb code{0.41f, 0.41f, 0.41f};
    const auto unconverted = film::decodeInput(code, InputSource::rec709, CameraProfile::sonySgamut3);
    const auto managed = film::decodeInput(code, InputSource::camera, CameraProfile::sonySgamut3);
    check(!equal(unconverted, managed), "Camera decoding should require Choose Camera");
    std::vector<Rgb> row{{0.03f, 0.03f, 0.03f}, {0.65f, 0.1f, 0.65f}, {0.9f, 0.9f, 0.9f}};
    const auto before = row;
    film::applyDefringe(row, 3, 1, {1, 1, false});
    check(std::equal(row.begin(), row.end(), before.begin(), equal), "Disabled Defringe should be exact");
    film::applyDefringe(row, 3, 1, {1, 1, true});
    check(row[1].r-row[1].g < 0.4f && equal(row[0], before[0]) && equal(row[2], before[2]),
          "Defringe should attenuate purple on a high-contrast edge and preserve neutrals");
}

void checkColorHead() {
    const Rgb neutral{0.18f, 0.18f, 0.18f};
    using film::ColorHeadTransform;
    check(equal(ColorHeadTransform({}).apply(neutral), neutral), "Neutral head should be an exact bypass");
    for (const float direction : {-50.0f, 50.0f}) {
        const auto blue = ColorHeadTransform({direction, 0, 0, 100, 100}).apply(neutral);
        const auto green = ColorHeadTransform({0, direction, 0, 100, 100}).apply(neutral);
        const auto red = ColorHeadTransform({0, 0, direction, 100, 100}).apply(neutral);
        check((blue.b-blue.r)*direction > 0 && (green.g-green.r)*direction > 0 &&
              (red.r-red.b)*direction > 0, "Each Color Head axis should have both complementary directions");
        const float luminance = 0.2126f*red.r + 0.7152f*red.g + 0.0722f*red.b;
        check(std::abs(luminance-0.18f) < 0.0001f, "Preserve Exposure should keep linear luma");
    }
    const auto raw = ColorHeadTransform({50, 0, 0, 0, 100}).apply(neutral);
    const auto half = ColorHeadTransform({50, 0, 0, 0, 50}).apply(neutral);
    const auto off = ColorHeadTransform({50, 0, 0, 0, 0}).apply(neutral);
    check(raw.b > neutral.b && std::abs(half.b-0.5f*(raw.b+neutral.b)) < 0.0001f &&
          equal(off, neutral), "Impact should blend against the uncorrected image");
}

void checkHalation() {
    constexpr int width = 65;
    constexpr int height = 65;
    const Rgb background{0.2f, 0.2f, 0.2f};
    std::vector<Rgb> scene(width*height, background);
    const auto source = width*(height/2)+width/2;
    const auto edge = source+1;
    const auto distant = source+8;
    scene[source] = {1, 1, 1};
    film::HalationSettings settings;

    const auto base = film::HalationField(scene, width, height, 1.0f, settings).sample(edge, background);
    check(base.r > base.g && base.g > base.b, "Halation should add a warm fringe in linear light");
    settings.noRemjet = true;
    const auto noBacking = film::HalationField(scene, width, height, 1.0f, settings).sample(edge, background);
    check(noBacking.r > 2.0f*base.r && noBacking.r > noBacking.g,
          "No Remjet should intensify the warm return");
    settings.noRemjet = false;
    const float super8Scale = film::filmFormatScale(film::FilmFormat::super8);
    const float largeFormatScale = film::filmFormatScale(film::FilmFormat::mm65);
    check(super8Scale > 1 && largeFormatScale < 1 &&
          film::HalationField(scene, width, height, 1.0f, settings, super8Scale)
              .sample(source+4, background).r > 0,
          "A smaller film gate should widen the halo on the same output frame");
    settings.sourceLimiter = 100;
    check(film::HalationField(scene, width, height, 1.0f, settings).sample(edge, background).r == 0,
          "Source limiter should reject dimmer emitters");
    settings.sourceLimiter = 0;
    settings.backgroundGain = 0;
    check(film::HalationField(scene, width, height, 1.0f, settings).sample(edge, background).r < base.r,
          "Lower background gain should dampen the halo on a lighter receiver");
    settings.backgroundGain = 100;
    settings.smoothness = 100;
    check(film::HalationField(scene, width, height, 1.0f, settings).sample(edge, background).r < base.r,
          "Smoothness should suppress a point emitter");
    settings.smoothness = 0;
    settings.localDiffusion = 100;
    check(film::HalationField(scene, width, height, 1.0f, settings).sample(source+4, background).r > 0,
          "Local diffusion should extend the near halo");
    settings.localDiffusion = 25;
    settings.amplify = 100;
    const auto amplified = film::HalationField(scene, width, height, 1.0f, settings).sample(edge, background);
    check(amplified.r > base.r && amplified.g/amplified.r > base.g/base.r,
          "Amplify should increase sensitivity and warmth");
    settings.amplify = 50;
    settings.hue = 100;
    check(film::HalationField(scene, width, height, 1.0f, settings).sample(edge, background).g > base.g,
          "Hue should move the halo toward amber");
    settings.hue = 50;
    settings.blueComp = 100;
    check(film::HalationField(scene, width, height, 1.0f, settings).sample(edge, {0.1f, 0.1f, 0.4f}).r > base.r,
          "Blue compensation should boost the halo over a cool background");
    settings.blueComp = 0;
    check(film::HalationField(scene, width, height, 0.5f, settings).sample(edge, background).r == base.r*0.5f,
          "Impact should scale the final halo");
    settings.globalDiffusion = 100;
    check(film::HalationField(scene, width, height, 1.0f, settings).sample(distant, background).r > 0,
          "Global diffusion should reach beyond the local halo");

    film::Settings grade;
    grade.halation = 1;
    grade.halationControls.maskMode = true;
    auto mask = film::render(scene, width, height, 0, grade);
    check(equal(mask[0], {0, 0, 0}) && mask[edge].r > 0,
          "Mask mode should isolate the halo from the grade and source");

    // Ordinary SDR highlights and saturated lights initially produced an
    // empty mask at default settings. Exercise the complete stock pipeline.
    std::vector<Rgb> sdr(width*height, {0.24f, 0.24f, 0.24f});
    for (int y = 12; y < 53; ++y) {
        for (int x = 8; x < 26; ++x) sdr[y*width+x] = {0.60f, 0.60f, 0.60f};
        for (int x = 39; x < 57; ++x) sdr[y*width+x] = {0.72f, 0.10f, 0.10f};
    }
    grade = {};
    grade.stock = film::FilmStock::vision3_500t_2383;
    grade.bloom = grade.grain = 0;
    const auto processed = film::render(sdr, width, height, 0, grade);
    const auto defaultImpact = grade.halation;
    grade.halation = 0;
    const auto bypass = film::render(sdr, width, height, 0, grade);
    grade.halation = defaultImpact;
    grade.halationControls.maskMode = true;
    const auto sdrMask = film::render(sdr, width, height, 0, grade);
    const int neutralEdge = 32*width+26;
    const int coloredEdge = 32*width+57;
    check(sdrMask[neutralEdge].r > 0.35f && sdrMask[coloredEdge].r > 0.35f,
          "Default halation should detect ordinary SDR and saturated emitters");
    check(processed[neutralEdge].r > bypass[neutralEdge].r+0.025f &&
          processed[coloredEdge].r > bypass[coloredEdge].r+0.025f,
          "Default halation should survive the 500T-to-2383 print transform");
    check(equal(sdrMask[32*width+17], {0, 0, 0}),
          "A flat emitter interior should not generate a halo mask");
}

void checkThreadedRendering() {
    constexpr int width = 512;
    constexpr int height = 400;
    std::vector<Rgb> image(width*height, {0.4f, 0.37f, 0.32f});
    image[width*(height/2)+width/2] = {1.0f, 0.95f, 0.92f};
    film::Settings settings;
    settings.halationControls.globalDiffusion = 35;
    settings.stock = film::FilmStock::vision3_500t_2383;
    const auto first = film::render(image, width, height, 42, settings);
    const auto second = film::render(image, width, height, 42, settings);
    check(std::equal(first.begin(), first.end(), second.begin(), equal),
          "Threaded renders should be deterministic");
}

void checkStockGrain() {
    constexpr int width = 128;
    constexpr int height = 96;
    const std::vector<Rgb> image(width*height, {0.5f, 0.5f, 0.5f});
    film::Settings settings;
    settings.stock = film::FilmStock::vision3_500t_2383;
    settings.halation = settings.bloom = settings.grain = 0;
    const auto clean = film::render(image, width, height, 7, settings);
    settings.grain = 0.5f;
    const auto grained = film::render(image, width, height, 7, settings);
    const auto repeated = film::render(image, width, height, 7, settings);
    const auto next = film::render(image, width, height, 8, settings);
    check(std::equal(grained.begin(), grained.end(), repeated.begin(), equal) &&
          !std::equal(grained.begin(), grained.end(), next.begin(), equal),
          "Stock grain should animate deterministically");
    double average = 0;
    double variance = 0;
    double chroma = 0;
    for (std::size_t i = 0; i < clean.size(); ++i) {
        const double change = grained[i].r-clean[i].r;
        average += change;
        variance += change*change;
        chroma += std::abs(change-(grained[i].b-clean[i].b));
    }
    check(variance/clean.size() > 1e-7 && chroma/clean.size() > 0.0001 &&
          std::abs(average/clean.size()) < 0.004,
          "Stock grain should add visible color texture without a persistent exposure offset");
    settings.format = film::FilmFormat::super8;
    const auto super8 = film::render(image, width, height, 7, settings);
    check(!std::equal(grained.begin(), grained.end(), super8.begin(), equal),
          "Film format should change the sampled stock grain size");
    settings.grain = 0;
    const auto disabled = film::render(image, width, height, 8, settings);
    check(std::equal(clean.begin(), clean.end(), disabled.begin(), equal),
          "Disabling stock grain should restore the clean grade");
}

void checkOpticalPrint() {
    const Rgb gray{0.18f, 0.18f, 0.18f};
    film::PrintSettings settings;
    settings.profile = film::PrintProfile::kodak2383;
    const auto reference = film::PrintTransform(settings, film::FilmStock::vision3_500t_2383, 0).apply(gray);
    const auto staged = film::projectVision3Print(film::vision3PrinterExposure(gray));
    check(std::abs(reference.r-staged.r) < 0.004f &&
          std::abs(reference.g-staged.g) < 0.004f &&
          std::abs(reference.b-staged.b) < 0.004f,
          "Staged print should reproduce the balanced stock");

    settings.exposureEv = 1;
    const film::PrintTransform brighter(settings, film::FilmStock::vision3_500t_2383, 0);
    const auto exposed = brighter.apply(gray);
    check(exposed.r > reference.r && exposed.r > 0 && std::isfinite(exposed.r),
          "Positive print exposure should brighten the projected print");
    const auto brightWhite = brighter.apply({1,1,1});
    const auto originalWhite = film::renderVision3Print({1,1,1});
    check(std::abs(brightWhite.r/originalWhite.r-exposed.r/reference.r) > 0.01f,
          "Optical print exposure should follow the print curve rather than a fixed RGB gain");

    settings.exposureEv = 0;
    const film::PrintTransform print(settings, film::FilmStock::vision3_500t_2383, 0);
    const film::ColorHeadTransform blue({60, 0, 0, 100, 100});
    const auto colored = print.apply(gray, {}, &blue, blue.printerOffsets());
    auto luminance = [](Rgb c) { return 0.2126f*c.r+0.7152f*c.g+0.0722f*c.b; };
    check(colored.b-reference.b > colored.r-reference.r &&
          std::abs(luminance(colored)-luminance(reference)) < 0.0001f,
          "Optical Color Head should shift the print and preserve luminance at 100 percent");
}

void smokeTest() {
    checkOpticalPrint();
    checkStockGrain();
    checkThreadedRendering();
    checkHalation();
    checkColorHead();
    checkInput();
    checkPrint();
    constexpr int width = 96;
    constexpr int height = 64;
    std::vector<Rgb> image(width*height, {0.38f, 0.38f, 0.38f});
    const auto bright = width*(height/2)+width/2;
    image[bright] = {1.0f, 1.0f, 1.0f};

    film::Settings settings;
    settings.look = settings.halation = settings.bloom = settings.grain = 0;
    const auto bypass = film::render(image, width, height, 0, settings);
    check(std::equal(image.begin(), image.end(), bypass.begin(), equal), "Bypass changed pixels");

    settings.exposureEv = 2;
    const std::vector<Rgb> white{{1, 1, 1}};
    const auto bounded = film::render(white, 1, 1, 0, settings);
    const auto extended = film::render(white, 1, 1, 0, settings, film::OutputRange::extended);
    check(bounded[0].r == 1 && extended[0].r > 1,
          "Float output should preserve highlight headroom without changing SDR output");
    settings.exposureEv = 0;

    settings.stock = film::FilmStock::vision3_500t_2383;
    settings.look = 1;
    const std::vector<Rgb> patches{{0.15f, 0.15f, 0.15f}, {0.4894f, 0.4894f, 0.4894f},
                                   {0.9f, 0.9f, 0.9f}, {0.7f, 0.3f, 0.2f}};
    const auto stock = film::render(patches, 4, 1, 0, settings);
    check(stock[0].r < stock[1].r && stock[1].r < stock[2].r,
          "Stock should preserve the order of neutral exposure patches");
    check(std::abs(stock[1].r - stock[1].g) < 0.005f &&
          std::abs(stock[1].r - stock[1].b) < 0.005f &&
          std::abs(stock[1].r - 0.409f) < 0.01f,
          "Stock should match the balanced 18 percent grey reference");
    settings.pushPullEv = 1;
    const auto pushed = film::render(patches, 4, 1, 0, settings);
    settings.pushPullEv = -1;
    const auto pulled = film::render(patches, 4, 1, 0, settings);
    check(pushed[1].r > stock[1].r && pulled[1].r < stock[1].r,
          "Push and pull should move the stock's neutral response in opposite directions");
    settings.pushPullEv = 0;
    const auto logGray = film::decodeCameraInput({420.0f/1023, 420.0f/1023, 420.0f/1023},
                                                film::CameraProfile::sonySgamut3Cine);
    check(std::abs(logGray.r-0.18f) < 0.001f && std::abs(logGray.r-logGray.g) < 0.001f &&
          std::abs(logGray.r-logGray.b) < 0.001f,
          "Sony S-Log3 gray should decode to neutral 18 percent linear gray");

    settings.stock = film::FilmStock::legacy;
    const auto legacy = film::render(patches, 4, 1, 0, settings);
    check(!equal(stock[3], legacy[3]), "Stock should have its own color response");
    settings.look = 0;

    settings.expand = {25, 75, film::ExpandProfile::normal};
    const std::vector<Rgb> levels{{0.25f, 0.25f, 0.25f}, {0.75f, 0.75f, 0.75f},
                                  {0.60f, 0.45f, 0.40f}};
    const auto normal = film::render(levels, 3, 1, 0, settings);
    check(normal[0].r < 0.0001f && normal[1].r > 0.9999f,
          "Expand should map the selected black and white anchors to 0 and 1");
    settings.expand.profile = film::ExpandProfile::luma;
    const auto luma = film::render(levels, 3, 1, 0, settings);
    check(std::abs((luma[2].r-luma[2].g)-0.15f) < 0.0001f &&
          std::abs((normal[2].r-normal[2].g)-0.30f) < 0.0001f,
          "Luma should preserve channel separation while Normal scales it");
    settings.expand = {};

    settings.temperature = 50;
    const auto warm = film::render(image, width, height, 0, settings);
    check(warm[0].r > warm[0].b, "Positive temperature should warm a neutral");
    settings.temperature = -50;
    const auto cool = film::render(image, width, height, 0, settings);
    check(cool[0].b > cool[0].r, "Negative temperature should cool a neutral");
    settings.temperature = 0;
    settings.tint = 50;
    const auto magenta = film::render(image, width, height, 0, settings);
    check(magenta[0].r > magenta[0].g && magenta[0].b > magenta[0].g,
          "Positive tint should shift a neutral toward magenta");
    settings.tint = -50;
    const auto green = film::render(image, width, height, 0, settings);
    check(green[0].g > green[0].r && green[0].g > green[0].b,
          "Negative tint should shift a neutral toward green");
    settings.tint = 0;

    settings.filmBreath = 0.5f;
    const auto breath = film::render(image, width, height, 8, settings);
    const auto repeatBreath = film::render(image, width, height, 8, settings);
    const auto laterBreath = film::render(image, width, height, 24, settings);
    check(equal(breath[0], repeatBreath[0]), "Film Breath changed on a repeated frame");
    check(!equal(breath[0], laterBreath[0]), "Film Breath should vary across frames");
    check(equal(breath[0], breath[1]), "Film Breath should affect the whole frame");
    settings.filmBreath = 0;

    settings.halation = 1;
    const auto halo = film::render(image, width, height, 0, settings);
    check(halo[bright+1].r > halo[bright+1].g, "Halation should create a warm fringe");
    check(std::abs(halo[0].r - image[0].r) < 0.0001f, "Halation spread too far");

    settings.halation = 0;
    settings.bloom = 1;
    const auto glow = film::render(image, width, height, 0, settings);
    check(glow[bright+1].r > image[bright+1].r, "Bloom should lift highlight neighbors");
    check(equal(glow[bright+1], {glow[bright+1].r, glow[bright+1].r, glow[bright+1].r}),
          "Bloom should be neutral");

    settings.bloom = 0;
    settings.grain = 0.5f;
    const auto frame = film::render(image, width, height, 42, settings);
    const auto repeated = film::render(image, width, height, 42, settings);
    const auto next = film::render(image, width, height, 43, settings);
    check(std::equal(frame.begin(), frame.end(), repeated.begin(), equal),
          "Repeated render of the same frame changed grain");
    check(!std::equal(frame.begin(), frame.end(), next.begin(), equal),
          "Consecutive frames used identical grain");

    const auto complete = film::render(image, width, height, 0);
    for (auto pixel : complete) {
        for (float channel : {pixel.r, pixel.g, pixel.b})
            check(std::isfinite(channel) && channel >= 0 && channel <= 1, "Invalid output pixel");
    }
}

std::string token(std::istream& file) {
    std::string value;
    while (file >> value) {
        if (value[0] != '#') return value;
        std::getline(file, value);
    }
    throw std::runtime_error("Incomplete PPM header");
}

void preview(const char* source, const char* destination, std::uint32_t frame) {
    std::ifstream file(source, std::ios::binary);
    check(bool(file), "Could not open input");
    check(token(file) == "P6", "Expected a binary P6 PPM");
    const auto width = std::stoi(token(file));
    const auto height = std::stoi(token(file));
    check(width > 0 && height > 0 && width <= 16384 && height <= 16384,
          "Preview dimensions are out of range");
    check(token(file) == "255", "Expected 8-bit PPM samples");
    const int delimiter = file.get();
    check(delimiter == ' ' || delimiter == '\t' || delimiter == '\r' || delimiter == '\n',
          "Missing PPM raster delimiter");
    if (delimiter == '\r' && file.peek() == '\n') file.get();
    std::vector<Rgb> image(std::size_t(width)*height);
    for (auto& pixel : image) {
        unsigned char bytes[3];
        check(bool(file.read(reinterpret_cast<char*>(bytes), 3)), "Truncated PPM raster");
        pixel = {bytes[0]/255.0f, bytes[1]/255.0f, bytes[2]/255.0f};
    }
    const auto output = film::render(image, width, height, frame);
    std::ofstream result(destination, std::ios::binary);
    result << "P6\n" << width << ' ' << height << "\n255\n";
    for (const auto pixel : output) {
        for (float channel : {pixel.r, pixel.g, pixel.b})
            result.put(static_cast<char>(std::lround(channel*255.0f)));
    }
    check(bool(result.flush()), "Could not write output");
}

}  // namespace

int main(int argc, char** argv) {
    try {
        if (argc == 2 && std::string(argv[1]) == "--check") smokeTest();
        else if (argc == 3 || argc == 4)
            preview(argv[1], argv[2], argc == 4 ? std::stoul(argv[3]) : 0);
        else throw std::runtime_error("Usage: film_preview input.ppm output.ppm [frame]");
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
