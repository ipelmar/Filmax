# RCS Film Grain

The lattice hash and gradient-noise calculation in `src/film/grain.cpp` were adapted
from [RCS Film Grain](https://github.com/pg0/rcs-film-grain).

MIT License

Copyright (c) 2026 Patrick Gawron / Red Coral Studios

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.

# OpenFilm stock simulation

The embedded 500T-to-2383 table and color-space matrix were generated with
[OpenFilm](https://github.com/xanderlzy/OpenFilm/tree/0c08af05a9348a72f929c26a7faf4e97d0a2278a),
commit `0c08af05a9348a72f929c26a7faf4e97d0a2278a`. The bake uses its portable
spectral model, CIE and densitometry data, and 5219-type and 2383-type stock
profiles. The stock JSON files identify the Kodak datasheets used to derive
their curves. See [OpenFilm's license](licenses/OpenFilm.txt).

The offline build uses the BSD-3-Clause rgb2spec optimizer carried by
OpenFilm to generate the Rec.2020 spectral coefficients and uses
nlohmann/json through OpenFilm to load the stock definitions. See the
[rgb2spec license](licenses/rgb2spec.txt) and
[OpenFilm's dependency notices](https://github.com/xanderlzy/OpenFilm/blob/0c08af05a9348a72f929c26a7faf4e97d0a2278a/THIRD_PARTY.md).
The plug-in ships the generated table and uses its own C++ sampler.

The 500T/2383 grain response uses OpenFilm's published-data-based RMS
granularity curves and its portable density/print model, at the revision
listed above. Filmax applies that response with its own deterministic
spatial sampler, using a gradient-noise method adapted from RCS Film Grain.

The staged 2383 printer response also uses the pinned OpenFilm
negative-to-print exposure, print characteristic curves, and projected dye
color model. The original neutral bake is the runtime default reference.

Filmax's film-format scales use representative gate widths documented by
OpenFilm and RCS Film Grain. Dehancer's public format-profile descriptions
and the presence of per-tool profiles in the local configuration informed
the grouping. Filmax uses its own format and backing controls.

# OpenColorIO camera input transforms

The camera tables were generated with [OpenColorIO 2.5.1](https://github.com/AcademySoftwareFoundation/OpenColorIO/tree/v2.5.1).
See [OpenColorIO's license](licenses/OpenColorIO.txt). The generator compares
interpolated RGB results against the OpenColorIO CPU processor. Filmax uses
the baked data and has no OpenColorIO runtime dependency.

The expanded camera tables also use the OpenColorIO ACES Studio 4.0 config
for DJI D-Log and DaVinci Intermediate, and
[Colour 0.4.7](https://github.com/colour-science/colour/tree/v0.4.7) for
Blackmagic Film Gen 5, Fujifilm F-Log/F-Log2, Nikon N-Log, and Sony S-Log2.
See [Colour's BSD-3-Clause license](licenses/Colour.txt).

## Bloom references

OpenFilm's two-scale [optics model](https://github.com/xanderlzy/OpenFilm/blob/0c08af05a9348a72f929c26a7faf4e97d0a2278a/src/core/optics.cpp)
and [Dehancer's Bloom guide](https://www.dehancer.com/learn/article/bloom)
informed the design. Filmax uses its own source selection, color and
highlight protection, and shares its separable filter with Halation.
