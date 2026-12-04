#include "Theme.h"

#include <SplitMixAssets.h>

namespace splitmix::ui
{
namespace
{
juce::Colour rgb (juce::uint32 hex) { return juce::Colour (0xff000000u | hex); }
juce::Colour rgba (juce::uint8 r, juce::uint8 g, juce::uint8 b, float a) { return juce::Colour::fromFloatRGBA ((float) r / 255.0f, (float) g / 255.0f, (float) b / 255.0f, a); }

// The colors every style shares, for one theme.
Palette common (bool dark)
{
    Palette p;
    p.dark = dark;
    if (! dark)
    {
        p.ink = rgb (0x2A2C34);  p.muted = rgb (0x5F636F); p.dim = rgb (0xB4B7C1);
        p.line = rgba (42, 44, 52, 0.07f);    p.tick = rgba (42, 44, 52, 0.38f);   p.offline = rgba (42, 44, 52, 0.4f);
        p.red = rgb (0xB4262C);
        p.room = rgb (0x2F5FDF);  p.roomLine = rgb (0x2F5FDF);  p.clean = rgb (0x0E9470);
        p.muteFill = rgb (0xCBCED5);
        p.meterUnder = rgb (0x17B88A);  p.meterOver = rgb (0x0E9470);  p.outFill = rgb (0xE9EBF0);
        p.bar[cleanLayer] = { rgb (0x63C6AA), rgb (0x0E9470), rgb (0xA9D9CB), rgb (0x0E9470) };
        p.bar[ampLayer]   = { rgb (0xEB9877), rgb (0xDF5F2F), rgb (0xEDB9A3), rgb (0xDF5F2F) };
        p.bar[roomLayer]  = { rgb (0x7C99EA), rgb (0x2F5FDF), rgb (0xAFC0F1), rgb (0x2F5FDF) };
    }
    else
    {
        p.ink = rgb (0xE7E8ED);  p.muted = rgb (0x8A8D98); p.dim = rgb (0x4B4D56);
        p.line = rgba (255, 255, 255, 0.05f); p.tick = rgba (255, 255, 255, 0.34f); p.offline = rgba (255, 255, 255, 0.36f);
        p.red = rgb (0xFF7A7F);
        p.room = rgb (0x2F5FDF);  p.roomLine = rgb (0x5C83F2);  p.clean = rgb (0x2CCB98);
        p.muteFill = rgb (0x3A3C44);
        p.meterUnder = rgb (0x2CCB98);  p.meterOver = rgb (0x17795F);  p.outFill = rgb (0x3A3C44);
        p.bar[cleanLayer] = { rgb (0x17795F), rgb (0x2CCB98), rgb (0x1F4C40), rgb (0xFFFFFF) };
        p.bar[ampLayer]   = { rgb (0xA14B29), rgb (0xDF5F2F), rgb (0x6B3824), rgb (0xFFFFFF) };
        p.bar[roomLayer]  = { rgb (0x4161BE), rgb (0x5C83F2), rgb (0x33457D), rgb (0xFFFFFF) };
    }
    p.lamp = rgb (0xE5484D);
    p.amp = rgb (0xDF5F2F);
    p.solo = rgb (0xFFD42A);

    // The display: dark in every style and theme.
    p.display.out = rgb (0xE7E8ED);
    p.display.label = rgb (0x8A8D98);
    p.display.layer = { rgb (0x2CCB98), rgb (0xDF5F2F), rgb (0x5C83F2) };
    p.display.glow = true;

    p.windowBg = rgb (0x0A0B0E);
    p.windowEdge = rgb (0x000000);
    p.windowInk = rgb (0xE7E8ED);
    p.windowDim = rgb (0x4B4D56);   // a value whose control does nothing now
    p.windowLayer = { rgb (0x2CCB98), rgb (0xEF7A4C), rgb (0x6F92F5) };
    return p;
}

Palette makeSoft (bool dark)
{
    auto p = common (dark);
    p.style = Style::soft;
    if (! dark)
    {
        p.bg = rgb (0xE3E5EA);   p.tile = rgb (0xECEEF2);  p.sheet = rgb (0xE9EBEF);  p.veil = rgba (10, 11, 14, 0.34f);
        p.hi = rgba (255, 255, 255, 0.95f);   p.lo = rgba (104, 111, 130, 0.34f);
        p.ihi = rgba (255, 255, 255, 0.9f);   p.ilo = rgba (104, 111, 130, 0.32f);
    }
    else
    {
        p.bg = rgb (0x1B1C20);   p.tile = rgb (0x25262C);  p.sheet = rgb (0x25262C);  p.veil = rgba (0, 0, 0, 0.5f);
        p.hi = rgba (255, 255, 255, 0.055f);  p.lo = rgba (0, 0, 0, 0.62f);
        p.ihi = rgba (255, 255, 255, 0.05f);  p.ilo = rgba (0, 0, 0, 0.6f);
    }
    // Soft has no flat panels, edges or lips: everything is shadows.
    p.panel = p.bg;  p.well = p.bg;  p.edge = p.line;  p.edgeHi = p.line;  p.lip = p.lo;
    p.barKey = p.tile;  p.barTrack = p.bg;  p.segmentGap = p.bg;
    p.display.bg = rgb (0x101114);
    p.display.grid = rgba (255, 255, 255, 0.055f);
    p.valueWindows = false;
    return p;
}

Palette makeScreen (bool dark)
{
    auto p = common (dark);
    p.style = Style::screen;
    if (! dark)
    {
        p.bg = rgb (0xCDD0D6);  p.tile = rgb (0xEEF0F3);  p.panel = rgb (0xDCDEE3);  p.well = rgb (0xC2C5CC);
        p.edge = rgb (0xA3A7B1);  p.edgeHi = rgb (0xF7F8FA);  p.lip = rgb (0x9599A4);
        p.sheet = rgb (0xE4E6EA);  p.veil = rgba (10, 11, 14, 0.34f);
    }
    else
    {
        p.bg = rgb (0x0E0F12);  p.tile = rgb (0x2A2C33);  p.panel = rgb (0x17181C);  p.well = rgb (0x0A0B0D);
        p.edge = rgb (0x050607);  p.edgeHi = rgb (0x2B2D34);  p.lip = rgb (0x050607);
        p.sheet = rgb (0x1D1E23);  p.veil = rgba (0, 0, 0, 0.5f);
    }
    // Shadows are used only for the sheet and the glows; keep the soft values for them.
    p.hi = p.edgeHi;  p.lo = rgba (0, 0, 0, 0.3f);  p.ihi = p.edgeHi;  p.ilo = p.edge;
    p.barKey = rgb (0x131418);  p.barTrack = rgb (0x050608);  p.segmentGap = rgb (0x050608);
    // The display: charcoal in the light theme (near-black was too much next to the light body).
    p.display.bg = dark ? rgb (0x0A0B0E) : rgb (0x2B2E36);
    p.display.grid = dark ? rgb (0x16171C) : rgb (0x353842);
    p.display.edge = dark ? rgb (0x000000) : rgb (0x1B1D22);
    p.valueWindows = true;
    if (! dark)
    {
        // The value windows are charcoal in the light theme, like the screens.
        p.windowBg = rgb (0x2B2E36);
        p.windowEdge = rgb (0x1B1D22);
        p.windowDim = rgb (0x62656F);
    }
    return p;
}

// The screen of the Mix panel: the dark theme's layer colors on a charcoal screen (light theme)
// or a near-black one (dark theme).
Palette makeMixScreen (bool outerDark)
{
    auto p = makeScreen (true);
    if (outerDark)
    {
        p.bg = rgb (0x0A0B0E);  p.tile = rgb (0x1C1D22);  p.well = rgb (0x050608);
        p.edge = rgb (0x000000);  p.edgeHi = rgb (0x26282E);  p.lip = rgb (0x000000);
        p.muteFill = rgb (0x2B2D33);
        p.barKey = rgb (0x131418);  p.barTrack = rgb (0x050608);  p.segmentGap = rgb (0x050608);
    }
    else
    {
        p.bg = rgb (0x2B2E36);  p.tile = rgb (0x383B44);  p.well = rgb (0x20232A);
        p.edge = rgb (0x1B1D22);  p.edgeHi = rgb (0x454852);  p.lip = rgb (0x1B1D22);
        p.muteFill = rgb (0x41444D);
        p.barKey = rgb (0x33363E);  p.barTrack = rgb (0x20232A);  p.segmentGap = rgb (0x20232A);
        // A little darker than the charcoal screen, so the value windows still show on it.
        p.windowBg = rgb (0x20232A);  p.windowEdge = rgb (0x1B1D22);  p.windowDim = rgb (0x62656F);
    }
    p.tick = rgba (255, 255, 255, 0.3f);
    return p;
}

juce::Typeface::Ptr face (const char* data, int size)
{
    return juce::Typeface::createSystemTypefaceFor (data, (size_t) size);
}
} // namespace

const Palette& palette (Style style, bool dark)
{
    static const Palette softLight = makeSoft (false), softDark = makeSoft (true);
    static const Palette screenLight = makeScreen (false), screenDark = makeScreen (true);
    if (style == Style::soft)
        return dark ? softDark : softLight;
    return dark ? screenDark : screenLight;
}

const Palette& mixScreenPalette (bool dark)
{
    static const Palette light = makeMixScreen (false), darkOne = makeMixScreen (true);
    return dark ? darkOne : light;
}

Fonts::Fonts()
    : light     (face (SplitMixAssets::OutfitLight_ttf,    SplitMixAssets::OutfitLight_ttfSize)),
      regular   (face (SplitMixAssets::OutfitRegular_ttf,  SplitMixAssets::OutfitRegular_ttfSize)),
      medium    (face (SplitMixAssets::OutfitMedium_ttf,   SplitMixAssets::OutfitMedium_ttfSize)),
      semiBold  (face (SplitMixAssets::OutfitSemiBold_ttf, SplitMixAssets::OutfitSemiBold_ttfSize)),
      unbounded (face (SplitMixAssets::UnboundedLight_ttf, SplitMixAssets::UnboundedLight_ttfSize))
{
}

juce::Font Fonts::text (float points, int weight) const
{
    const auto& f = weight >= 600 ? semiBold : weight >= 500 ? medium : weight >= 400 ? regular : light;
    return juce::Font (juce::FontOptions (f).withPointHeight (points));
}

juce::Font Fonts::name (float points) const
{
    return juce::Font (juce::FontOptions (unbounded).withPointHeight (points));
}

juce::Font Fonts::title (float points) const
{
    return juce::Font (juce::FontOptions (unbounded).withPointHeight (points).withKerningFactor (0.07f));
}
} // namespace splitmix::ui
