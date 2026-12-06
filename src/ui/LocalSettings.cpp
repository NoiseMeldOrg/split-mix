#include "LocalSettings.h"

#include "../SettingsFolder.h"

namespace splitmix::ui
{
namespace
{
juce::PropertiesFile::Options options()
{
    auto o = splitmix::settingsFileOptions();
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
    const auto t = file->getValue ("theme", "dark");
    return t == "light" ? Theme::light : t == "system" ? Theme::system : Theme::dark;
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

namespace
{
const char* const firstStartKey = "firstStartDone";
}

bool LocalSettings::firstStartPending()
{
    if (file->getBoolValue (firstStartKey, false))
        return false;

    // Another Split Mix on this computer (another DAW, another plugin format) may have had its
    // first start since this file was read, so look at the file itself. Only this one value is
    // taken from it: the settings in memory stay as they are.
    juce::PropertiesFile onDisk (file->getFile(), options());
    if (onDisk.getBoolValue (firstStartKey, false))
    {
        file->getAllProperties().set (firstStartKey, "1");   // in memory only, so a later save keeps it in the file
        return false;
    }

    // If the settings cannot be saved, the first start could never be marked as done, and its
    // text would show at every start. So write the file back as it is, and with no luck there
    // is no first start. (The copy from the file is saved, not the settings in memory: those
    // may be older than what another Split Mix wrote.)
    return onDisk.save();
}

void LocalSettings::finishFirstStart()
{
    if (file->getBoolValue (firstStartKey, false))
        return;

    // Add the one value to the file as it is now, at once, so the next window starts as usual
    // and no other Split Mix loses a setting it wrote since this file was read.
    juce::PropertiesFile onDisk (file->getFile(), options());
    onDisk.setValue (firstStartKey, true);
    onDisk.save();
    file->getAllProperties().set (firstStartKey, "1");       // and a later save from here keeps it
}

bool LocalSettings::firstStartDoneForTests() const
{
    return file->getBoolValue (firstStartKey, false);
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
