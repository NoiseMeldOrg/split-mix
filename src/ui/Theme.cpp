#include "Theme.h"

#include <SplitMixAssets.h>

namespace splitmix::ui
{
namespace
{
juce::Colour rgb (juce::uint32 hex) { return juce::Colour (0xff000000u | hex); }
juce::Colour rgba (juce::uint8 r, juce::uint8 g, juce::uint8 b, float a) { return juce::Colour::fromFloatRGBA ((float) r / 255.0f, (float) g / 255.0f, (float) b / 255.0f, a); }

Palette makeLight()
{
    Palette p;
    p.dark = false;
    p.bg = rgb (0xE3E5EA);   p.tile = rgb (0xECEEF2);  p.sheet = rgb (0xE9EBEF);  p.veil = rgba (10, 11, 14, 0.34f);
    p.ink = rgb (0x2A2C34);  p.muted = rgb (0x5F636F); p.dim = rgb (0xB4B7C1);
    p.hi = rgba (255, 255, 255, 0.95f);   p.lo = rgba (104, 111, 130, 0.34f);
    p.ihi = rgba (255, 255, 255, 0.9f);   p.ilo = rgba (104, 111, 130, 0.32f);
    p.line = rgba (42, 44, 52, 0.07f);    p.tick = rgba (42, 44, 52, 0.38f);   p.offline = rgba (42, 44, 52, 0.4f);
    p.red = rgb (0xB4262C);  p.lamp = rgb (0xE5484D);
    p.amp = rgb (0xDF5F2F);  p.room = rgb (0x2F5FDF);  p.roomLine = rgb (0x2F5FDF);  p.clean = rgb (0x343741);  p.solo = rgb (0xFFD42A);
    p.bar[cleanLayer] = { rgb (0x6C6F7A), rgb (0x343741), rgb (0xA9ACB6), rgb (0xFFFFFF) };
    p.bar[ampLayer]   = { rgb (0xEB9877), rgb (0xDF5F2F), rgb (0xEDB9A3), rgb (0xFFFFFF) };
    p.bar[roomLayer]  = { rgb (0x7C99EA), rgb (0x2F5FDF), rgb (0xAFC0F1), rgb (0xFFFFFF) };
    return p;
}

Palette makeDark()
{
    Palette p;
    p.dark = true;
    p.bg = rgb (0x1B1C20);   p.tile = rgb (0x25262C);  p.sheet = rgb (0x25262C);  p.veil = rgba (0, 0, 0, 0.5f);
    p.ink = rgb (0xE7E8ED);  p.muted = rgb (0x8A8D98); p.dim = rgb (0x4B4D56);
    p.hi = rgba (255, 255, 255, 0.055f);  p.lo = rgba (0, 0, 0, 0.62f);
    p.ihi = rgba (255, 255, 255, 0.05f);  p.ilo = rgba (0, 0, 0, 0.6f);
    p.line = rgba (255, 255, 255, 0.05f); p.tick = rgba (255, 255, 255, 0.34f); p.offline = rgba (255, 255, 255, 0.36f);
    p.red = rgb (0xFF7A7F);  p.lamp = rgb (0xE5484D);
    p.amp = rgb (0xDF5F2F);  p.room = rgb (0x2F5FDF);  p.roomLine = rgb (0x5C83F2);  p.clean = rgb (0xDADCE3);  p.solo = rgb (0xFFD42A);
    p.bar[cleanLayer] = { rgb (0x8F929C), rgb (0xDADCE3), rgb (0x5A5C65), rgb (0x1B1C20) };
    p.bar[ampLayer]   = { rgb (0xA14B29), rgb (0xDF5F2F), rgb (0x6B3824), rgb (0xFFFFFF) };
    p.bar[roomLayer]  = { rgb (0x4161BE), rgb (0x5C83F2), rgb (0x33457D), rgb (0xFFFFFF) };
    return p;
}

juce::Typeface::Ptr face (const char* data, int size)
{
    return juce::Typeface::createSystemTypefaceFor (data, (size_t) size);
}
} // namespace

const Palette& lightPalette() { static const Palette p = makeLight(); return p; }
const Palette& darkPalette()  { static const Palette p = makeDark();  return p; }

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
} // namespace splitmix::ui
