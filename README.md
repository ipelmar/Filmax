# Filmax

Filmax is an open-source film emulation plug-in for Adobe Premiere Pro.
It models the look of Kodak Vision3 500T negative and 2383 print film, with
controls for camera input, print response, grain, halation, bloom, and vignette.
The plug-in runs on Windows, and the standalone renderer builds on Linux.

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
