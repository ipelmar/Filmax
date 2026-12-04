# Rendering and generated data

The Premiere adapter owns Adobe suite access, pixel layout, and alpha.
It negotiates gamma-encoded BGRA float and ARGB 8-bit CPU formats.
Keep saved parameter IDs stable when adding or moving controls.

`src/film/film.h` defines the portable engine's interface. The renderer works
on straight RGB and uses frame indices for repeatable grain and film breath.
Large independent passes can use up to eight CPU workers. A shared guard
allows one concurrent render pass to start extra workers at a time.
Small passes stay serial. The final gamut fit preserves luminance when
reducing negative RGB channels and keeps extended highlight values.

## Generate the camera tables

Install PyOpenColorIO 2.5.1 and Colour 0.4.7 in a development Python environment.
The generator verifies the sampled transforms against the upstream CPU references.

```sh
python3 tools/bake_camera_profiles.py
```

## Generate the stock tables

Check out OpenFilm at the revision recorded in [THIRD_PARTY.md](../THIRD_PARTY.md)
and install the nlohmann/json development headers. Set `openfilm` to the absolute
path of that checkout. Run these commands from the Filmax repository in Bash.

```bash
mkdir -p build-wsl/openfilm
g++ -O3 -std=c++17 "$openfilm/tools/rgb2spec/rgb2spec_opt.cpp" \
  -o build-wsl/openfilm/rgb2spec_opt
build-wsl/openfilm/rgb2spec_opt 64 build-wsl/openfilm/rec2020.coeff REC2020

core=("$openfilm"/src/core/{spectral,color,gamut,rgb2spec,stock,densitometry,negative,print,film_model}.cpp)
g++ -O3 -std=c++17 -pthread -include algorithm -I "$openfilm/src" \
  tools/bake_openfilm.cpp "${core[@]}" -o build-wsl/openfilm/bake_openfilm
g++ -O3 -std=c++17 -pthread -include algorithm -I "$openfilm/src" \
  tools/bake_print_response.cpp "${core[@]}" -o build-wsl/openfilm/bake_print_response
g++ -O3 -std=c++17 -pthread -include algorithm -I "$openfilm/src" \
  tools/bake_grain_response.cpp "${core[@]}" "$openfilm/src/core/grain_model.cpp" \
  -o build-wsl/openfilm/bake_grain_response

coeff=build-wsl/openfilm/rec2020.coeff
build-wsl/openfilm/bake_openfilm "$openfilm/data" "$coeff" \
  src/film/generated/vision3_500t_2383.inc
build-wsl/openfilm/bake_print_response "$openfilm/data" "$coeff" \
  src/film/generated/vision3_print_response.inc
build-wsl/openfilm/bake_grain_response "$openfilm/data" "$coeff" \
  src/film/generated/vision3_grain.inc
```

The 49³ stock table is the neutral 500T-to-2383 bake. The staged printer
table lets Print Exposure and Color Head change print-layer exposure before
the characteristic curves. Filmax anchors staged changes to the neutral bake
to keep the transition through zero continuous. The grain table maps
published RMS density response to projected RGB at neutral exposure points.

The generated tables are checked in so a fresh clone can build the renderer
without the offline libraries. Record reused code, profile sources, revisions,
and licenses in [THIRD_PARTY.md](../THIRD_PARTY.md).

## Bloom

Bloom uses linear RGB emission with a soft brightness knee and highlight
compression for extreme values. The narrow lobe uses the shared separable
filter at full resolution. The distant lobe is area averaged, filtered at
reduced resolution, then reconstructed bilinearly. Save Lights attenuates the
added scatter on bright receivers without clamping the input signal.
