# Build and test

Filmax is in early development. Windows builds are available as pre-releases
from [GitHub Releases](https://github.com/ipelmar/Filmax/releases).

Run the commands from the repository root. The portable build requires CMake
and a C++17 compiler.

## Portable renderer on Linux

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

Preview a Rec.709 gamma 2.4 image in binary P6 PPM format. The optional last
argument sets the grain frame index.

```sh
./build/film_preview input.ppm output.ppm 42
```

## Windows Premiere plug-in from WSL

Place the Adobe After Effects and Premiere Pro C++ SDKs under
`sdk/AfterEffectsSDK` and `sdk/PremiereProSDK` respectively. Both SDKs
should contain `Examples/Headers`. Use `FILMAX_AE_SDK` and
`FILMAX_PREMIERE_SDK` to point to SDKs stored elsewhere.
Add the Windows MinGW-w64 `bin` directory to your WSL PATH or set
`FILMAX_MINGW_BIN` to its WSL path.

```sh
chmod u+x sdk/AfterEffectsSDK/Examples/Resources/PiPLtool.exe
python3 tools/build_premiere.py --smoke-test
```

The build writes `build-premiere/Filmax.aex`. The optional smoke test loads
that Windows binary with mock Adobe callbacks and checks ARGB 8-bit and BGRA
32-bit float rendering. With Premiere Pro and Media Encoder closed, copy
`Filmax.aex` into `C:\Program Files\Adobe\Common\Plug-ins\7.0\MediaCore`.
Windows may request administrator approval. Reopen Premiere and find **Filmax**
under **Video Effects**.
