#include "Licenses.h"

namespace splitmix::ui
{
const std::vector<LicenseEntry>& codeLicenses()
{
    static const std::vector<LicenseEntry> list {
        { "JUCE", "Plugin framework, formats and screen (9.0.6)", "AGPLv3" },
        { "VST3 SDK", "VST3 format, Steinberg Media Technologies", "MIT" },
        { "Audio Unit SDK", "AU format on Mac, Apple", "Apache 2.0" },
        { "LV2, lilv, serd, sord, sratom", "LV2 format on Linux", "ISC" },
        { "zlib", "Compression inside JUCE", "zlib" },
        { "HarfBuzz", "Text shaping", "Old MIT" },
        { "SheenBidi", "Text direction", "Apache 2.0" },
        { "LunaSVG", "SVG drawing, Samuel Ugochukwu", "MIT" },
        { "PlutoVG", "Vector drawing for LunaSVG", "MIT" },
        { "libpng", "PNG images", "PNG Reference License 2" },
        { "libjpeg (IJG)", "JPEG images", "IJG" },
        { "libwebp", "WebP images, Google", "BSD-3-Clause" },
        { "Neural Amp Modeler Core", "Built-in amp engine, Steven Atkinson", "MIT" },
        { "Eigen", "Math for the amp engine (5.0.1)", "MPL 2.0" },
        { "nlohmann/json", "Reading amp capture files, Niels Lohmann", "MIT" },
        { "AudioDSPTools", "Amp rate conversion, Steven Atkinson / iPlug2 / WDL", "MIT / zlib" },
        { "clap-juce-extensions", "CLAP format, Paul Walker", "MIT" },
        { "CLAP and clap-helpers", "CLAP format (1.2.10), Alexandre Bique", "MIT" },
        { "Outfit (font)", "Text on the screen", "SIL OFL 1.1" },
        { "Unbounded (font)", "The Split Mix name", "SIL OFL 1.1" },
    };
    return list;
}

const std::vector<LicenseEntry>& soundLicenses()
{
    static const std::vector<LicenseEntry> list {
        { "Tweed combo, Bass tube head", "Amp captures, Noise Meld (made in house)", "Noise Meld" },
        { "Black panel clean, British crunch, Chime top boost, High gain stack", "Amp captures, GuitarWiring (ToneTinkerer)", "MIT" },
        { "1x12 and 2x12 cabinets", "Cabinet responses, GuitarWiring (ToneTinkerer)", "MIT" },
        { "4x12 cabinet (Emerald IR Pack)", "Cabinet response, Bastian Karschewski (Jester Dyne Productions)", "CC0 1.0" },
        { "Small studio, Wood room, Tiled room, Large hall, Stairwell", "Room responses, Institute of Communication Acoustics, Ruhr University Bochum (HybridReverb2)", "CC BY-SA 4.0" },
        { "Garage (The Hive Project)", "Room response, Balance Mastering (balancemastering.com/blog/free-funktion-one-impulse-responses-ir-irs-convolution)", "Credit + link" },
    };
    return list;
}
} // namespace splitmix::ui
