# Filmax

Filmax is a C++17 film-emulation effect for Adobe Premiere Pro on Windows.
It includes camera input transforms, a Kodak Vision3 500T to 2383 stock model,
printer controls, grain, halation, bloom, and film breath. The portable CPU
renderer builds and runs in Ubuntu WSL.

## Build and test

```sh
cmake -S . -B build-wsl -DCMAKE_BUILD_TYPE=Release
cmake --build build-wsl
ctest --test-dir build-wsl --output-on-failure
```

Preview a Rec.709 gamma 2.4 image in binary P6 PPM format. The optional last
argument sets the grain frame index.

```sh
./build-wsl/film_preview input.ppm output.ppm 42
```

### Windows Premiere plug-in from WSL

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

## Repository layout

| Path | Contents |
|---|---|
| [src/film](src/film/) | Portable renderer and effect modules |
| [src/film/generated](src/film/generated/) | Embedded camera, film, print, and grain data |
| [src/premiere](src/premiere/) | Adobe callbacks, parameter registration, and PiPL |
| [panel](panel/) | Experimental UXP panel |
| [tools](tools/) | Build, preview, and offline table generators |
| [tests/windows](tests/windows/) | Native Adobe callback smoke test |
| [docs](docs/) | Effect controls and render data documentation |
| [licenses](licenses/) | Third-party notices distributed with the plug-in |

- [Effect controls](docs/effect-controls.md)
- [Architecture and table generation](docs/rendering.md)
- [Third-party sources and licenses](THIRD_PARTY.md)


## License

Filmax source code is available under the [MIT License](LICENSE).
See [THIRD_PARTY.md](THIRD_PARTY.md) for the notices that accompany reused
code and data.
