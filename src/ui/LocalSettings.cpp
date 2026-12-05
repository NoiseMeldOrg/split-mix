#include "LocalSettings.h"

namespace splitmix::ui
{
namespace
{
juce::PropertiesFile::Options options()
{
    juce::PropertiesFile::Options o;
    o.applicationName = "Split Mix";
    o.folderName = "Noise Meld";
    o.filenameSuffix = ".settings";
    o.osxLibrarySubFolder = "Application Support";
    o.millisecondsBeforeSaving = 500;
    return o;
}
} // namespace

juce::File LocalSettings::defaultFile() { return options().getDefaultFile(); }

LocalSettings::LocalSettings() : LocalSettings (defaultFile()) {}

LocalSettings::LocalSettings (const juce::File& f)
    : file (std::make_unique<juce::PropertiesFile> (f, options()))
{
}

LocalSettings::~LocalSettings()
{
    file->saveIfNeeded();
}

LocalSettings::Theme LocalSettings::getTheme() const
{
    const auto t = file->getValue ("theme", "light");
    return t == "dark" ? Theme::dark : t == "system" ? Theme::system : Theme::light;
}

void LocalSettings::setTheme (Theme t)
{
    if (t == getTheme())
        return;
    file->setValue ("theme", t == Theme::dark ? "dark" : t == Theme::system ? "system" : "light");
    sendSynchronousChangeMessage();   // always called on the message thread
}

Style LocalSettings::getStyle() const
{
    return file->getValue ("style", "screen") == "soft" ? Style::soft : Style::screen;
}

void LocalSettings::setStyle (Style s)
{
    if (s == getStyle())
        return;
    file->setValue ("style", s == Style::soft ? "soft" : "screen");
    sendSynchronousChangeMessage();   // always called on the message thread
}

float LocalSettings::getWindowScale() const
{
    return juce::jlimit (0.75f, 2.0f, (float) file->getDoubleValue ("windowScale", 1.0));
}

void LocalSettings::setWindowScale (float s)
{
    s = juce::jlimit (0.75f, 2.0f, s);
    if (juce::approximatelyEqual (s, getWindowScale()))
        return;
    file->setValue ("windowScale", (double) s);
    sendSynchronousChangeMessage();   // always called on the message thread
}

bool LocalSettings::getLocalControl() const
{
    return file->getBoolValue ("localControl", false);
}

void LocalSettings::setLocalControl (bool on)
{
    if (on == getLocalControl())
        return;
    file->setValue ("localControl", on);
    file->save();                     // flush right away so sandboxed DAW hosts see it within 1 s
    sendSynchronousChangeMessage();   // always called on the message thread
}
} // namespace splitmix::ui
