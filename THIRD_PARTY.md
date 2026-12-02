# Parts made by others

Every part of Split Mix made by someone else, with its license. The About box and every installer carry this list. Each license was read at the version pinned here. Every license below fits the AGPLv3 that covers Split Mix.

## In the plugin now

| Part | Version | Used for | License | Where the notice is |
|---|---|---|---|---|
| JUCE | 9.0.6 | The plugin framework: formats, loading other plugins, the screen | AGPLv3 (JUCE is also sold under a paid license; Split Mix uses the open source one) | `libs/JUCE/LICENSE.md` |
| VST3 SDK | as shipped in JUCE 9.0.6 | The VST3 format | MIT, Steinberg Media Technologies | `libs/JUCE/modules/juce_audio_processors_headless/format_types/VST3_SDK/LICENSE.txt` |
| Audio Unit SDK | as shipped in JUCE 9.0.6 | The AU format (Mac) | Apache 2.0, Apple | `libs/JUCE/modules/juce_audio_plugin_client/AU/AudioUnitSDK/LICENSE.txt` |
| LV2, lilv, serd, sord, sratom | as shipped in JUCE 9.0.6 | The LV2 format (Linux) | ISC | `libs/JUCE/modules/juce_audio_processors_headless/format_types/LV2_SDK/*/COPYING` |
| zlib | as shipped in JUCE 9.0.6 | Compression inside JUCE | zlib | `libs/JUCE/modules/juce_core/zip/zlib/LICENSE` |
| HarfBuzz | as shipped in JUCE 9.0.6 | Text shaping | Old MIT | `libs/JUCE/modules/juce_graphics/fonts/harfbuzz/COPYING` |
| SheenBidi | as shipped in JUCE 9.0.6 | Text direction | Apache 2.0 | `libs/JUCE/modules/juce_graphics/unicode/sheenbidi/LICENSE` |
| LunaSVG | as shipped in JUCE 9.0.6 | SVG drawing | MIT, Samuel Ugochukwu | `libs/JUCE/modules/juce_graphics/drawables/lunasvg/LICENSE` |
| PlutoVG | as shipped in JUCE 9.0.6 | Vector drawing for LunaSVG | MIT | `libs/JUCE/modules/juce_graphics/drawables/lunasvg/plutovg/LICENSE` |
| libpng | as shipped in JUCE 9.0.6 | PNG images (the Noise Meld logo) | PNG Reference Library License 2 | `libs/JUCE/modules/juce_graphics/image_formats/pnglib/LICENSE` |
| libjpeg (IJG) | as shipped in JUCE 9.0.6 | JPEG images | IJG license | `libs/JUCE/modules/juce_graphics/image_formats/jpglib/README`, "LEGAL ISSUES" |
| libwebp | as shipped in JUCE 9.0.6 | WebP images | BSD-3-Clause, Google | `libs/JUCE/modules/juce_graphics/image_formats/libwebp/COPYING` |
| Neural Amp Modeler Core | commit `d3189ed` (2026-11-10, v0.6.0 and a fix) | The built-in amp engine | MIT, Steven Atkinson | `libs/NeuralAmpModelerCore/LICENSE` |
| Eigen | 5.0.1 (commit `bc3b398`), with NAM Core | Math for the amp engine (headers only, `Eigen/Dense`) | MPL 2.0 (a few files carry BSD, Apache 2.0 or MINPACK notices) | `libs/NeuralAmpModelerCore/Dependencies/eigen/COPYING.*` |
| nlohmann/json | 3.12.0, with NAM Core | Reading the amp capture files | MIT, Niels Lohmann | header of `libs/NeuralAmpModelerCore/Dependencies/nlohmann/json.hpp` |
| AudioDSPTools | commit `0827c6c`, with NAM Core | The amp's rate conversion (ResamplingContainer, LanczosResampler) | MIT, Steven Atkinson; the resampler files are from iPlug2 and Cockos WDL under the zlib license | `libs/NeuralAmpModelerCore/Dependencies/AudioDSPTools/LICENSE` and the notices at the top of `dsp/ResamplingContainer/*.h` |
| clap-juce-extensions | commit `3837f4a6ed` (2026-11-17) | The CLAP format | MIT, Paul Walker | `libs/clap-juce-extensions/LICENSE.md` |
| CLAP and clap-helpers | 1.2.10, with clap-juce-extensions | The CLAP format | MIT, Alexandre Bique | `libs/clap-juce-extensions/clap-libs/*/LICENSE` |
| Outfit (font) | Google Fonts, cut to Latin, weights 300, 400, 500 and 600 | Text on the screen | SIL Open Font License 1.1 | `resources/fonts/OFL-Outfit.txt` |
| Unbounded (font) | Google Fonts, cut to Latin, weight 300 | The Split Mix name | SIL Open Font License 1.1 | `resources/fonts/OFL-Unbounded.txt` |

JUCE's audio file formats are limited to WAV and AIFF, which are JUCE's own code. FLAC, Ogg Vorbis, Opus, MP3 and Windows Media are turned off in `CMakeLists.txt`. Turning one on later needs its line here first.

The fonts were made from Google's variable font files: one fixed weight each, cut to the Latin letters. Neither font license names a Reserved Font Name, so the cut files keep their names.

## Tools used to build and check, not shipped

| Tool | Version | Used for | License |
|---|---|---|---|
| pluginval | 1.0.4 | Checking the VST3 and AU in the automatic builds | GPLv3 |
| clap-validator | 0.4.1 | Checking the CLAP | MIT |
| neural-amp-modeler (the trainer) | 0.13.0, with PyTorch | Training the test amp captures in `tools/test-sounds` | MIT (PyTorch: BSD-3-Clause) |
| NumPy, SciPy, soundfile, Matplotlib | as installed by `uv` | Making the test sounds and the aliasing pictures | BSD-3-Clause, BSD-3-Clause, BSD-3-Clause, PSF-based |
| CMake, Ninja, ccache | as installed | Building | BSD-3-Clause, Apache 2.0, GPLv3 |

## Sounds

Amp captures and room recordings are not code, and each has its own license. They are listed in `design/content-permissions.md`, not here.
