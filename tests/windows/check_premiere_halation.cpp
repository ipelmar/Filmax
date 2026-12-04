// Run the shipped Windows effect through Adobe's callback ABI with test frames.
#include "AEConfig.h"
#include "AE_Effect.h"
#include "SPBasic.h"
#include "PrSDKAESupport.h"

#include <windows.h>

#include <cmath>
#include <cstring>
#include <iostream>
#include <stdexcept>
#include <type_traits>
#include <vector>

namespace {

using EffectMain = PF_Err (*)(PF_Cmd, PF_InData*, PF_OutData*, PF_ParamDef*[], PF_LayerDef*, void*);

constexpr int width = 160;
constexpr int height = 100;
constexpr int edge = (height/2)*width+100;
constexpr int farPixel = (height/2)*width+150;
PrPixelFormat activeFormat;
std::vector<PrPixelFormat> advertised;
PF_PixelFormatSuite1 formats{};

void check(bool result, const char* reason) {
    if (!result) throw std::runtime_error(reason);
}

PF_Err addParam(PF_ProgPtr ref, PF_ParamIndex, PF_ParamDefPtr definition) {
    auto& storage = *reinterpret_cast<std::vector<PF_ParamDef>*>(ref);
    storage.push_back(*definition);
    return PF_Err_NONE;
}

SPErr acquire(const char* name, int32 version, const void** suite) {
    if (std::strcmp(name, kPFPixelFormatSuite) != 0 || version != kPFPixelFormatSuiteVersion1) return 1;
    *suite = &formats;
    return 0;
}

struct FloatPixel { float blue, green, red, alpha; };

template <typename Pixel>
void checkFormat(EffectMain effect, PF_InData& in_data, std::vector<PF_ParamDef> parameters,
                 PrPixelFormat format) {
    activeFormat = format;
    constexpr float scale = std::is_same_v<Pixel, FloatPixel> ? 1.0f : 255.0f;
    std::vector<Pixel> source(width*height);
    std::vector<Pixel> output(width*height);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            auto& pixel = source[y*width+x];
            const float value = (x >= 45 && x < 100 && y >= 25 && y < 75) ? 0.62f : 0.23f;
            pixel.red = pixel.green = pixel.blue = static_cast<decltype(pixel.red)>(value*scale);
            pixel.alpha = static_cast<decltype(pixel.alpha)>(scale);
        }
    }
    auto world = [](auto& pixels) {
        PF_LayerDef layer{};
        layer.width = width;
        layer.height = height;
        layer.rowbytes = width*sizeof(Pixel);
        layer.data = reinterpret_cast<PF_PixelPtr>(pixels.data());
        return layer;
    };
    parameters[0].u.ld = world(source);
    auto destination = world(output);
    std::vector<PF_ParamDef*> pointers;
    for (auto& p : parameters) pointers.push_back(&p);
    auto parameter = [&](int id) -> PF_ParamDef& {
        for (std::size_t index = 1; index < parameters.size(); ++index)
            if (parameters[index].uu.id == id) return parameters[index];
        throw std::runtime_error("Expected saved slider ID was not registered");
    };
    auto render = [&] {
        PF_OutData out_data{};
        check(effect(PF_Cmd_RENDER, &in_data, &out_data, pointers.data(), &destination, nullptr) == PF_Err_NONE,
              "EffectMain render returned an error");
    };

    for (int id = 200; id <= 209; ++id)
        check(parameter(id).u.bd.dephault != 0 && parameter(id).u.bd.value != 0,
              "Each tool folder must be enabled by default");
    parameter(6).u.fs_d.value = 0;  // grain
    parameter(5).u.fs_d.value = 0;  // bloom
    parameter(11).u.pd.value = 2;   // 500T / 2383
    parameter(42).u.bd.value = 0;   // Mask Mode
    parameter(4).u.fs_d.value = 0;  // Halation Impact
    render();
    const float bypassRed = output[edge].red/scale;
    parameter(4).u.fs_d.value = 35;
    render();
    const float gradedRed = output[edge].red/scale;
    check(gradedRed > bypassRed+0.025f, "Halation Impact should visibly change the final grade");

    parameter(42).u.bd.value = 1;
    render();
    const float maskRed = output[edge].red/scale;
    std::cout << (scale == 1.0f ? "BGRA float" : "ARGB 8-bit")
              << " graded red: " << bypassRed << " -> " << gradedRed
              << ", mask red: " << maskRed << ", distant mask: " << output[farPixel].red/scale << '\n';
    check(maskRed > 0.35f, "Mask Mode should display the halo");
    check(output[farPixel].red/scale < 1.0f/255, "Mask Mode should keep distant pixels black");
    check(output[edge].alpha == scale, "Mask Mode should keep source alpha");

    parameter(205).u.bd.value = 0;  // Halation Enable overrides its mask.
    parameter(5).u.fs_d.value = 100;  // Bloom Impact
    parameter(45).u.fs_d.value = 100;  // Highlights
    parameter(52).u.bd.value = 1;  // Bloom Mask Mode
    render();
    const float bloomRed = output[edge].red/scale;
    check(bloomRed > 0.10f && output[edge].alpha == scale,
          "Bloom Mask Mode should isolate the bloom response");
    parameter(206).u.bd.value = 0;
    render();
    check(std::abs(output[edge].red/scale-bypassRed) < 0.005f,
          "Bloom Enable should bypass both Bloom and its mask");
    std::cout << "Bloom mask red: " << bloomRed << ", bypass verified\n";

    const float originalCorner = output[0].red/scale;
    const int centerPixel = height/2*width+width/2;
    const float originalCenter = output[centerPixel].red/scale;
    parameter(53).u.fs_d.value = -2;  // Vignette exposure.
    render();
    check(output[0].red/scale < originalCorner*0.75f &&
          std::abs(output[centerPixel].red/scale-originalCenter) < 0.005f,
          "Vignette should darken corners while preserving the center");
    parameter(209).u.bd.value = 0;
    render();
    check(std::abs(output[0].red/scale-originalCorner) < 0.005f,
          "Vignette Enable should bypass its exposure");
    std::cout << "Vignette center and bypass verified\n";
}

}  // namespace

int main(int argc, char** argv) {
    try {
        check(argc == 2, "Usage: check_premiere_halation PATH_TO_FILMAX_AEX");
        const auto module = LoadLibraryA(argv[1]);
        if (!module) {
            std::cerr << "LoadLibrary error " << GetLastError() << '\n';
            return 1;
        }
        const auto effect = reinterpret_cast<EffectMain>(GetProcAddress(module, "EffectMain"));
        check(effect != nullptr, "EffectMain export is missing");
        formats.AddSupportedPixelFormat = [](PF_ProgPtr, PrPixelFormat format) -> PF_Err {
            advertised.push_back(format);
            return PF_Err_NONE;
        };
        formats.ClearSupportedPixelFormats = [](PF_ProgPtr) -> PF_Err {
            advertised.clear();
            return PF_Err_NONE;
        };
        formats.GetPixelFormat = [](PF_EffectWorld*, PrPixelFormat* format) -> PF_Err {
            *format = activeFormat;
            return PF_Err_NONE;
        };
        SPBasicSuite suite{};
        suite.AcquireSuite = acquire;
        suite.ReleaseSuite = [](const char*, int32) -> SPErr { return 0; };

        std::vector<PF_ParamDef> parameters(1);
        PF_InData in_data{};
        PF_OutData out_data{};
        in_data.effect_ref = reinterpret_cast<PF_ProgPtr>(&parameters);
        in_data.appl_id = kAppID_Premiere;
        in_data.pica_basicP = &suite;
        in_data.inter.add_param = addParam;
        check(effect(PF_Cmd_GLOBAL_SETUP, &in_data, &out_data, nullptr, nullptr, nullptr) == PF_Err_NONE,
              "EffectMain global setup failed");
        check(advertised.size() == 2 && advertised[0] == PrPixelFormat_BGRA_4444_32f &&
              advertised[1] == PrPixelFormat_ARGB_4444_8u, "Unexpected Premiere pixel format negotiation");
        check(effect(PF_Cmd_PARAMS_SETUP, &in_data, &out_data, nullptr, nullptr, nullptr) == PF_Err_NONE,
              "EffectMain parameter setup failed");
        check(parameters.size() == static_cast<std::size_t>(out_data.num_params),
              "Registered parameter count does not match render indices");
        checkFormat<PF_Pixel8>(effect, in_data, parameters, PrPixelFormat_ARGB_4444_8u);
        checkFormat<FloatPixel>(effect, in_data, parameters, PrPixelFormat_BGRA_4444_32f);
        FreeLibrary(module);
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
