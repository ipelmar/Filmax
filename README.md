# Filmax

Filmax is a C++17 film-emulation effect for Adobe Premiere Pro on Windows.
It includes camera input transforms, a Kodak Vision3 500T to 2383 stock model,
printer controls, grain, halation, bloom, and film breath. The portable CPU
renderer builds and runs in Ubuntu WSL.

## Getting started

- [Build, test, and install Filmax](docs/build.md)
- [Effect controls](docs/effect-controls.md)
- [Rendering and table generation](docs/rendering.md)
- [Third-party sources and licenses](THIRD_PARTY.md)

## Repository layout

| Path | Contents |
|---|---|
| [src/film](src/film/) | Portable renderer and effect modules |
| [src/film/generated](src/film/generated/) | Embedded camera, film, print, and grain data |
| [src/premiere](src/premiere/) | Adobe callbacks, parameter registration, and PiPL |
| [panel](panel/) | Experimental UXP panel |
| [tools](tools/) | Build, preview, and offline table generators |
| [tests/windows](tests/windows/) | Native Adobe callback smoke test |
| [docs](docs/) | Build instructions, effect controls, and rendering documentation |
| [licenses](licenses/) | Third-party notices distributed with the plug-in |

## License

Filmax source code is available under the [MIT License](LICENSE).
See [THIRD_PARTY.md](THIRD_PARTY.md) for the notices that accompany reused
code and data.
