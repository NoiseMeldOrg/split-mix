#pragma once

#include <juce_data_structures/juce_data_structures.h>

// Where Split Mix keeps its own files on this computer: the settings, the MIDI map, the plugin
// list and the note of the plugin that is loading. One place, so they all stay side by side.
//
//   Mac       ~/Library/Application Support/Noise Meld
//   Windows   %APPDATA%\Noise Meld
//   Linux     ~/.config/Noise Meld
//
// On Linux, JUCE alone would put the folder straight into the home folder, beside Documents.
// (Presets are the user's own files, so they live elsewhere: see Presets::defaultFolder.)

namespace splitmix
{
inline juce::PropertiesFile::Options settingsFileOptions()
{
    juce::PropertiesFile::Options o;
    o.applicationName = "Split Mix";
   #if JUCE_LINUX || JUCE_BSD
    o.folderName = ".config/Noise Meld";
   #else
    o.folderName = "Noise Meld";
   #endif
    o.filenameSuffix = ".settings";
    o.osxLibrarySubFolder = "Application Support";
    return o;
}
} // namespace splitmix
