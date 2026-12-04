# Filmax in Premiere

Apply **Filmax** from Video Effects to a clip or adjustment layer in a Rec.709
SDR sequence. For the spectral stock simulation, choose **Film → Film Stock →
Vision3 500T / 2383**. New instances also offer **Original Print Look**, the
default.

## Input and film

Choose **Input → Source → Choose Camera** to select the encoding of the pixels
Premiere delivers to Filmax. Leave **Rec.709** selected when Premiere has
already converted the footage to Rec.709. If Filmax receives
untouched log, choose the matching camera gamma and gamut. Log tables accept
normalized full-range code values from 0 to 1 and produce linear Rec.709.

**Film → Push/Pull (EV)** changes the film branch's effective speed
and contrast before the stock transform. It ranges from -2 to +2 stops and
defaults to zero. This is a development approximation without separate
measured characteristic curves for pushed and pulled stock.

The Input source menu also supports **Rec.2020 (SDR)** with gamma 2.4.
It converts the Rec.2020 primaries to the renderer's Rec.709 working gamut.
Use the source setting that matches the pixels delivered by Premiere.
The Rec.2020 mode expects SDR and the effect still outputs Rec.709.

Enable **Defringe Enabled** to suppress narrow green and purple color fringes
before halation and bloom. **Defringe** sets the strength and **Defringe
Radius** sets the search distance in pixels at 1080p.

## Expand

In Effect Controls, open **Expand**. **Black Point** and **White Point** select
which input levels map to reference black and white, in percent. The defaults
are 0 and 100. **Normal** applies the same remapping to each RGB channel.
**Luma** adds an equal offset to each channel to reach the target luma,
preserving channel differences before output clipping. Expand operates on the
encoded image after the film and print blend. The legacy grain stage runs
after Expand.

## Print

Automatic preserves the existing stock-dependent print behavior. Linear
keeps linear-light values through the print stage and displays them using
the normal Rec.709 gamma 2.4 output. Cineon Film Log uses the Cineon utility
transfer curve with code 95 black and 695 white. It produces a log image
for downstream processing. Kodak 2383 selects the embedded 500T-to-2383
chain. It currently includes a fixed 500T negative.

Target White applies a projector-white tint approximation on the 2383 path.
For 2383, Exposure changes the exposure on the print stock before its
characteristic curves. Tonal Contrast shapes the developed print. Color
Density weights its density and saturation changes by chroma. Saturation scales chroma
uniformly. The Analogue Range Limiter uses a soft toe and shoulder.

## Color Head

Positive Yellow–Blue, Magenta–Green, and Cyan–Red values move the image toward
blue, green, and red respectively. Negative values move toward the opposite
color. Gang copies the next axis edit to the other two. Preserve Exposure at
100% restores linear Rec.709 luminance before output clipping. Impact blends
the correction with the untreated image. The 2383 path applies the complementary
offsets to printer log exposure before the print's characteristic curves.
Other media use the linear-light CMY approximation.

## Halation

The Halation section scatters highlight energy in linear light before film and
print. Source Limiter raises the emission threshold. Background Gain adjusts
how much scattered light is visible on brighter receiving pixels. Smoothness
reduces point-source contributions. Local Diffusion changes the near radius,
and Global Diffusion adds a wide, lower-intensity tail. Amplify changes the
sensitivity and warms stronger returns. Hue controls the green contribution.
Blue Comp. increases the response over cool backgrounds. Impact is the final
amount and retains the saved ID of the original Halation slider.

Mask Mode displays the colored halo over black with a two-stop visibility lift.
Turn it off before exporting a normal grade. Bloom has its own section and shares
the separable blur implementation.

## Grain

Selecting the 500T-to-2383 chain switches the existing Grain and Grain Size
controls to a six-layer response: independent texture for the three negative
and three print dye layers. The embedded table records how each layer's
published RMS density variation changes projected RGB at neutral exposure
anchors. Runtime textures use signed RGB perturbations before print
adjustments, with finer print grain and less contribution below pixel scale.
The lookup estimates density from input luminance. It models the measured
density response with procedural grain and an artist-set apparent size.

## Film format and backing

**Film → Film Format** sets the common grain and halation scale. Custom
retains the existing scale. The Super 8, 16 mm, Super 35, and 65 mm profiles
scale texture and scatter by the ratio of their gate width to Super 35.
Grain Size and the Halation controls still adjust the result. Halation's
**No Remjet** checkbox models stronger scatter without the backing using
a creative gain. It is off by default.

## Bloom

- **Highlights** opens the source range toward lower brightness levels.
  **Source Limiter** cuts off the lower end of that range.
- **Details** favors the tighter lobe that retains small light sources.
  **Diffusion** changes how far both lobes spread.
- **Amplify** changes scatter strength. **Save Lights** reduces added light
  on bright receivers, including the source itself.
- **Saturation** blends between neutral scatter and the color of the light.
  **Impact** sets the mix and retains the former Bloom slider's saved ID.
- **Mask Mode** isolates bloom over black. Turn it off for a normal render.
  If both optical masks are enabled, Halation is shown first.

## Folder enables

Each folder starts with **Enable**. Turning it off bypasses that folder and
retains its settings. Turning Print off keeps the neutral selected stock look,
while turning Film off allows Print adjustments on a neutral input. Disabling
Input interprets the signal as Rec.709 gamma 2.4 and bypasses input corrections.
Disabling Halation or Bloom also disables its mask.

The enable controls default to on, including on migration from older versions.
The new Bloom algorithm can change the look of projects that used Bloom.

## Vignette

**Exposure (EV)** darkens or brightens the outer region in linear light
while preserving color ratios. It defaults to zero. **Size** sets the
radius and **Feather** controls the edge transition. **Aspect Ratio** at
1 matches the frame proportions. Higher values stretch the vignette
horizontally. **Center X** and **Center Y** are percentages measured from
the left and top. **Enable** bypasses the vignette when unchecked.
