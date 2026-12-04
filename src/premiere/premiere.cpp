#include "film.h"

#include "AEConfig.h"
#include "AE_Effect.h"
#include "AE_EffectCB.h"
#include "Param_Utils.h"
#include "SPBasic.h"
#include "PrSDKAESupport.h"
#include <type_traits>

#include <cmath>
#include <cstdio>
#include <new>

namespace {
// Indices follow the UI order. Disk IDs are passed separately so that
// moving a control into a group does not change its saved identity.
enum Control {
    input,
    inputStart, inputEnable, source, camera, exposure, temperature, tint, defringeAmount,
    defringeRadius, defringeEnabled, inputEnd,
    filmStart, filmEnable, stock, filmFormat, pushPull, filmEnd,
    printStart, printEnable, printProfile, targetWhite, printExposure, tonalContrast,
    colorDensity, saturation, analogueLimiter, density, strength, printEnd,
    headStart, headEnable, yellowBlue, magentaGreen, cyanRed, gang, preserveExposure, impact, headEnd,
    expandStart, expandEnable, blackPoint, whitePoint, expandProfile, expandEnd,
    lightStart, lightEnable, sourceLimiter, backgroundGain, smoothness, localDiffusion, globalDiffusion,
    amplify, hue, blueComp, halation, maskMode, noRemjet, lightEnd,
    bloomStart, bloomEnable, bloomHighlights, bloomLimiter, bloomDetails, bloomDiffusion,
    bloomAmplify, bloomSaveLights, bloomSaturation, bloom, bloomMaskMode, bloomEnd,
    grainStart, grainEnable, grain, size, grainEnd,
    vignetteStart, vignetteEnable, vignetteExposure, vignetteSize, feather,
    aspectRatio, centerX, centerY, vignetteEnd,
    motionStart, motionEnable, breath, motionEnd,
    count
};

PF_Err Params(PF_InData* in_data, PF_OutData* out_data) {
    PF_ParamDef def{};
    auto slider = [in_data](const char* name, float min, float max, float initial, int id, PF_ParamFlags flags = 0) -> PF_Err {
        PF_ParamDef def{};
        PF_ADD_FLOAT_SLIDERX(name, min, max, min, max, initial,
                             2, PF_ValueDisplayFlag_NONE, flags, id);
        return PF_Err_NONE;
    };
    PF_Err err = PF_Err_NONE;
    constexpr auto collapsed = PF_ParamFlag_START_COLLAPSED;

    PF_ADD_TOPICX("Input", collapsed, 100);
    PF_ADD_CHECKBOXX("Enable", TRUE, PF_ParamFlag_USE_VALUE_FOR_OLD_PROJECTS, 200);
    // Older projects implicitly interpreted their saved Camera value. New
    // instances start with Rec.709 and opt in to camera decoding via Source.
    def = {};
    def.param_type = PF_Param_POPUP;
    PF_STRNNCPY(def.PF_DEF_NAME, "Source", sizeof(def.PF_DEF_NAME));
    def.flags = PF_ParamFlag_USE_VALUE_FOR_OLD_PROJECTS;
    def.u.pd.num_choices = 3;
    def.u.pd.dephault = 1;
    def.u.pd.value = 3;
    def.u.pd.u.PF_DEF_NAMESPTR = "Rec.709|Rec.2020 (SDR)|Choose Camera";
    def.uu.id = 24;
    if ((err = PF_ADD_PARAM(in_data, -1, &def))) return err;
    PF_ADD_POPUPX("Camera", static_cast<int>(film::CameraProfile::count), 1,
        "Rec.709 / Premiere Managed|ARRI LogC3 EI800 / AWG3|ARRI LogC4 / AWG4|"
        "Sony S-Log3 / S-Gamut3|Sony S-Log3 / S-Gamut3.Cine|"
        "Sony VENICE S-Log3 / S-Gamut3|Sony VENICE S-Log3 / S-Gamut3.Cine|"
        "Canon Log 2 / Cinema Gamut|Canon Log 3 / Cinema Gamut|"
        "Panasonic V-Log / V-Gamut|RED Log3G10 / Wide Gamut RGB|Apple Log / Rec.2020|"
        "RED REDlogFilm / Wide Gamut RGB|DJI D-Log / D-Gamut|"
        "DaVinci Intermediate / Wide Gamut|Blackmagic Film Gen 5 / Wide Gamut|"
        "Fujifilm F-Log / F-Gamut|Fujifilm F-Log2 / F-Gamut|Fujifilm F-Log2 / F-Gamut C|"
        "Nikon N-Log / Rec.2020|Sony S-Log2 / S-Gamut",
        0, 15);
    if ((err = slider("Exposure Comp. (EV)", -8, 8, 0, 1))) return err;
    if ((err = slider("Temperature Comp.", -100, 100, 0, 8))) return err;
    if ((err = slider("Tint Comp.", -100, 100, 0, 9))) return err;
    if ((err = slider("Defringe", 0, 100, 50, 25))) return err;
    if ((err = slider("Defringe Radius", 1, 12, 3, 26))) return err;
    PF_ADD_CHECKBOXX("Defringe Enabled", FALSE, 0, 27);
    def = {};
    PF_END_TOPIC(101);

    PF_ADD_TOPICX("Film", collapsed, 102);
    PF_ADD_CHECKBOXX("Enable", TRUE, PF_ParamFlag_USE_VALUE_FOR_OLD_PROJECTS, 201);
    PF_ADD_POPUPX("Film Stock", 2, 1, "Original Print Look|Vision3 500T / 2383", 0, 11);
    PF_ADD_POPUPX("Film Format", 5, 1, "Custom|Super 8|16 mm|Super 35|65 mm", 0, 43);
    if ((err = slider("Push/Pull (EV)", -2, 2, 0, 16))) return err;
    def = {};
    PF_END_TOPIC(103);

    PF_ADD_TOPICX("Print", collapsed, 112);
    PF_ADD_CHECKBOXX("Enable", TRUE, PF_ParamFlag_USE_VALUE_FOR_OLD_PROJECTS, 202);
    PF_ADD_POPUPX("Profile", 4, 1, "Automatic|Linear|Cineon Film Log|Kodak 2383", 0, 17);
    if ((err = slider("Target White (K)", 5500, 6500, 6500, 18))) return err;
    if ((err = slider("Exposure (EV)", -4, 4, 0, 19))) return err;
    if ((err = slider("Tonal Contrast", -100, 100, 0, 20))) return err;
    if ((err = slider("Color Density", -100, 100, 0, 21))) return err;
    if ((err = slider("Saturation", 0, 200, 100, 22))) return err;
    PF_ADD_CHECKBOXX("Analogue Range Limiter", FALSE, 0, 23);
    if ((err = slider("Print Density", -1, 1, 0, 2))) return err;
    if ((err = slider("Look Strength", 0, 100, 100, 3))) return err;
    def = {};
    PF_END_TOPIC(113);

    PF_ADD_TOPICX("Color Head", collapsed, 114);
    PF_ADD_CHECKBOXX("Enable", TRUE, PF_ParamFlag_USE_VALUE_FOR_OLD_PROJECTS, 203);
    constexpr auto followGang = PF_ParamFlag_SUPERVISE;
    if ((err = slider("Yellow - Blue", -100, 100, 0, 28, followGang))) return err;
    if ((err = slider("Magenta - Green", -100, 100, 0, 29, followGang))) return err;
    if ((err = slider("Cyan - Red", -100, 100, 0, 30, followGang))) return err;
    PF_ADD_CHECKBOXX("Gang", FALSE, 0, 31);
    if ((err = slider("Preserve Exposure", 0, 100, 100, 32))) return err;
    if ((err = slider("Impact", 0, 100, 100, 33))) return err;
    def = {};
    PF_END_TOPIC(115);

    PF_ADD_TOPICX("Expand", 0, 104);
    PF_ADD_CHECKBOXX("Enable", TRUE, PF_ParamFlag_USE_VALUE_FOR_OLD_PROJECTS, 204);
    if ((err = slider("Black Point", -50, 49, 0, 12))) return err;
    if ((err = slider("White Point", 51, 150, 100, 13))) return err;
    PF_ADD_POPUPX("Profile", 2, 1, "Normal|Luma", 0, 14);
    def = {};
    PF_END_TOPIC(105);

    PF_ADD_TOPICX("Halation", collapsed, 106);
    PF_ADD_CHECKBOXX("Enable", TRUE, PF_ParamFlag_USE_VALUE_FOR_OLD_PROJECTS, 205);
    if ((err = slider("Source Limiter", 0, 100, 0, 34))) return err;
    if ((err = slider("Background Gain", 0, 100, 100, 35))) return err;
    if ((err = slider("Smoothness", 0, 100, 0, 36))) return err;
    if ((err = slider("Local Diffusion", 0, 100, 25, 37))) return err;
    if ((err = slider("Global Diffusion", 0, 100, 0, 38))) return err;
    if ((err = slider("Amplify", 0, 100, 50, 39))) return err;
    if ((err = slider("Hue", 0, 100, 50, 40))) return err;
    if ((err = slider("Blue Comp.", 0, 100, 0, 41))) return err;
    if ((err = slider("Impact", 0, 100, 35, 4))) return err;
    PF_ADD_CHECKBOXX("Mask Mode", FALSE, 0, 42);
    PF_ADD_CHECKBOXX("No Remjet", FALSE, 0, 44);
    def = {};
    PF_END_TOPIC(107);

    PF_ADD_TOPICX("Bloom", collapsed, 116);
    PF_ADD_CHECKBOXX("Enable", TRUE, PF_ParamFlag_USE_VALUE_FOR_OLD_PROJECTS, 206);
    if ((err = slider("Highlights", 0, 100, 50, 45))) return err;
    if ((err = slider("Source Limiter", 0, 100, 0, 46))) return err;
    if ((err = slider("Details", 0, 100, 50, 47))) return err;
    if ((err = slider("Diffusion", 0, 100, 50, 48))) return err;
    if ((err = slider("Amplify", 0, 100, 50, 49))) return err;
    if ((err = slider("Save Lights", 0, 100, 50, 50))) return err;
    if ((err = slider("Saturation", 0, 100, 70, 51))) return err;
    if ((err = slider("Impact", 0, 100, 25, 5))) return err;
    PF_ADD_CHECKBOXX("Mask Mode", FALSE, 0, 52);
    def = {};
    PF_END_TOPIC(117);

    PF_ADD_TOPICX("Grain", collapsed, 108);
    PF_ADD_CHECKBOXX("Enable", TRUE, PF_ParamFlag_USE_VALUE_FOR_OLD_PROJECTS, 207);
    if ((err = slider("Grain", 0, 100, 20, 6))) return err;
    if ((err = slider("Grain Size", 0.3f, 8, 1.6f, 7))) return err;
    def = {};
    PF_END_TOPIC(109);

    PF_ADD_TOPICX("Vignette", collapsed, 118);
    PF_ADD_CHECKBOXX("Enable", TRUE, PF_ParamFlag_USE_VALUE_FOR_OLD_PROJECTS, 209);
    if ((err = slider("Exposure (EV)", -4, 4, 0, 53))) return err;
    if ((err = slider("Size", 5, 150, 75, 54))) return err;
    if ((err = slider("Feather", 0, 100, 50, 55))) return err;
    if ((err = slider("Aspect Ratio", 0.25f, 4, 1, 56))) return err;
    if ((err = slider("Center X", 0, 100, 50, 57))) return err;
    if ((err = slider("Center Y", 0, 100, 50, 58))) return err;
    def = {};
    PF_END_TOPIC(119);

    PF_ADD_TOPICX("Film Motion", collapsed, 110);
    PF_ADD_CHECKBOXX("Enable", TRUE, PF_ParamFlag_USE_VALUE_FOR_OLD_PROJECTS, 208);
    if ((err = slider("Film Breath", 0, 100, 0, 10))) return err;
    def = {};
    PF_END_TOPIC(111);

    out_data->num_params = count;
    return PF_Err_NONE;
}

// Holds the Premiere-only suite for one host callback.
class PixelFormatSuite {
public:
    explicit PixelFormatSuite(const PF_InData& host) : basic(host.pica_basicP) {
        const void* acquired = nullptr;
        if (basic && basic->AcquireSuite(kPFPixelFormatSuite, kPFPixelFormatSuiteVersion1,
                                        &acquired) == 0)
            suite = static_cast<const PF_PixelFormatSuite1*>(acquired);
    }
    ~PixelFormatSuite() {
        if (suite) basic->ReleaseSuite(kPFPixelFormatSuite, kPFPixelFormatSuiteVersion1);
    }
    PixelFormatSuite(const PixelFormatSuite&) = delete;
    PixelFormatSuite& operator=(const PixelFormatSuite&) = delete;

    const PF_PixelFormatSuite1* suite = nullptr;
private:
    SPBasicSuite* basic;
};

struct BgraFloat { float blue, green, red, alpha; };

// Negotiate gamma-encoded BGRA float first, with the existing ARGB8 format
// available for previews and legacy hosts.
PF_Err GlobalSetup(PF_InData& host, PF_OutData& output) {
    output.my_version = PF_VERSION(1, 3, 0, PF_Stage_DEVELOP, 0);
    output.out_flags2 = PF_OutFlag2_PARAM_GROUP_START_COLLAPSED_FLAG;
    if (host.appl_id != kAppID_Premiere) return PF_Err_NONE;

    const PixelFormatSuite formats(host);
    if (!formats.suite) return PF_Err_NONE;
    auto err = formats.suite->ClearSupportedPixelFormats(host.effect_ref);
    if (!err) err = formats.suite->AddSupportedPixelFormat(host.effect_ref, PrPixelFormat_BGRA_4444_32f);
    if (!err) err = formats.suite->AddSupportedPixelFormat(host.effect_ref, PrPixelFormat_ARGB_4444_8u);
    return err;
}

// Translate stable saved parameter IDs into the host-independent settings.
film::Settings ReadSettings(PF_ParamDef* params[]) {
    auto get = [params](Control c) { return static_cast<float>(params[c]->u.fs_d.value); };
    auto on = [params](Control c) { return params[c]->u.bd.value != 0; };
    return {get(exposure), get(density), get(strength)*0.01f,
            get(halation)*0.01f, get(bloom)*0.01f, get(grain)*0.01f, get(size),
            get(temperature), get(tint), get(breath)*0.01f,
            params[stock]->u.pd.value == 2 ? film::FilmStock::vision3_500t_2383
                                           : film::FilmStock::legacy,
            {get(blackPoint), get(whitePoint),
             params[expandProfile]->u.pd.value == 2 ? film::ExpandProfile::luma
                                                    : film::ExpandProfile::normal},
            static_cast<film::CameraProfile>(params[camera]->u.pd.value - 1), get(pushPull),
            {static_cast<film::PrintProfile>(params[printProfile]->u.pd.value - 1),
             get(targetWhite), get(printExposure), get(tonalContrast),
             get(colorDensity), get(saturation), params[analogueLimiter]->u.bd.value != 0},
            static_cast<film::InputSource>(params[source]->u.pd.value - 1),
            {get(defringeAmount)*0.01f, get(defringeRadius), params[defringeEnabled]->u.bd.value != 0},
            {get(yellowBlue), get(magentaGreen), get(cyanRed), get(preserveExposure), get(impact)},
            {get(sourceLimiter), get(backgroundGain), get(smoothness), get(localDiffusion),
             get(globalDiffusion), get(amplify), get(hue), get(blueComp),
             params[maskMode]->u.bd.value != 0, params[noRemjet]->u.bd.value != 0},
            static_cast<film::FilmFormat>(params[filmFormat]->u.pd.value - 1),
            {get(bloomHighlights), get(bloomLimiter), get(bloomDetails), get(bloomDiffusion),
             get(bloomAmplify), get(bloomSaveLights), get(bloomSaturation), on(bloomMaskMode)},
            {on(inputEnable), on(filmEnable), on(printEnable), on(headEnable), on(expandEnable),
             on(lightEnable), on(bloomEnable), on(grainEnable), on(motionEnable), on(vignetteEnable)},
            {get(vignetteExposure), get(vignetteSize), get(feather), get(aspectRatio),
             get(centerX), get(centerY)}};
}

// While Gang is enabled, copy an edited axis to its two peers as part of the host edit.
PF_Err UpdateColorHead(PF_ParamDef* params[], const PF_UserChangedParamExtra& change) {
    const auto index = change.param_index;
    if (!params[headEnable]->u.bd.value || !params[gang]->u.bd.value || index < yellowBlue || index > cyanRed) return PF_Err_NONE;

    const auto value = params[index]->u.fs_d.value;
    for (const auto axis : {yellowBlue, magentaGreen, cyanRed}) {
        if (axis == index || params[axis]->u.fs_d.value == value) continue;
        params[axis]->u.fs_d.value = value;
        params[axis]->uu.change_flags |= PF_ChangeFlag_CHANGED_VALUE;
    }
    return PF_Err_NONE;
}

template <typename Pixel>
Pixel* Row(const PF_LayerDef& world, int y) {
    return reinterpret_cast<Pixel*>(reinterpret_cast<char*>(world.data)
        + static_cast<std::ptrdiff_t>(y)*world.rowbytes);
}

// Convert premultiplied host pixels to straight RGB and restore alpha on write.
template <typename Pixel>
PF_Err RenderPixels(const PF_LayerDef& source, PF_LayerDef& output,
                    std::uint32_t frame, const film::Settings& settings) {
    constexpr bool isFloat = std::is_same_v<Pixel, BgraFloat>;
    const int width = output.width;
    const int height = output.height;
    std::vector<film::Rgb> pixels(static_cast<std::size_t>(width)*height);
    for (int y = 0; y < height; ++y) {
        const auto* src = Row<Pixel>(source, y);
        for (int x = 0; x < width; ++x) {
            if (src[x].alpha > 0) {
                const float alpha = static_cast<float>(src[x].alpha);
                pixels[static_cast<std::size_t>(y)*width+x] =
                    {src[x].red/alpha, src[x].green/alpha, src[x].blue/alpha};
            }
        }
    }

    const auto range = isFloat ? film::OutputRange::extended : film::OutputRange::bounded;
    const auto result = film::render(pixels, width, height, frame, settings, range);
    for (int y = 0; y < height; ++y) {
        const auto* src = Row<Pixel>(source, y);
        auto* dst = Row<Pixel>(output, y);
        for (int x = 0; x < width; ++x) {
            const auto c = result[static_cast<std::size_t>(y)*width+x];
            const auto alpha = src[x].alpha;
            auto encode = [alpha](float channel) {
                if constexpr (isFloat) return channel*alpha;
                else return static_cast<A_u_char>(std::lround(channel*alpha));
            };
            dst[x].alpha = alpha;
            dst[x].red = encode(c.r);
            dst[x].green = encode(c.g);
            dst[x].blue = encode(c.b);
        }
    }
    return PF_Err_NONE;
}

// Dispatch only known pixel formats so a host buffer is never read as the wrong layout.
PF_Err Render(PF_InData& host, PF_ParamDef* params[], PF_LayerDef& output) {
    auto& source = params[input]->u.ld;
    if (!output.width || !output.height) return PF_Err_NONE;
    if (!source.data || !output.data || source.width != output.width || source.height != output.height)
        return PF_Err_BAD_CALLBACK_PARAM;

    const auto settings = ReadSettings(params);
    const auto frame = host.time_step ? host.current_time / host.time_step : 0;
    if (host.appl_id == kAppID_Premiere) {
        const PixelFormatSuite formats(host);
        if (formats.suite) {
            PrPixelFormat sourceFormat;
            PrPixelFormat outputFormat;
            auto err = formats.suite->GetPixelFormat(&source, &sourceFormat);
            if (!err) err = formats.suite->GetPixelFormat(&output, &outputFormat);
            if (err) return err;
            if (sourceFormat != outputFormat) return PF_Err_BAD_CALLBACK_PARAM;
            if (sourceFormat == PrPixelFormat_BGRA_4444_32f)
                return RenderPixels<BgraFloat>(source, output, frame, settings);
            if (sourceFormat != PrPixelFormat_ARGB_4444_8u)
                return PF_Err_BAD_CALLBACK_PARAM;
        }
    }
    return RenderPixels<PF_Pixel8>(source, output, frame, settings);
}
}

extern "C" __declspec(dllexport) PF_Err EffectMain(
    PF_Cmd command, PF_InData* in_data, PF_OutData* out_data,
    PF_ParamDef* params[], PF_LayerDef* output, void* extra) {
    try {
        switch (command) {
            case PF_Cmd_GLOBAL_SETUP:
                return GlobalSetup(*in_data, *out_data);
            case PF_Cmd_PARAMS_SETUP:
                return Params(in_data, out_data);
            case PF_Cmd_USER_CHANGED_PARAM:
                return extra ? UpdateColorHead(params, *static_cast<const PF_UserChangedParamExtra*>(extra))
                             : PF_Err_BAD_CALLBACK_PARAM;
            case PF_Cmd_RENDER:
                return Render(*in_data, params, *output);
            default:
                return PF_Err_NONE;
        }
    } catch (const std::bad_alloc&) {
        return PF_Err_OUT_OF_MEMORY;
    } catch (...) {
        return PF_Err_INTERNAL_STRUCT_DAMAGED;
    }
}
