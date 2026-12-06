#pragma once

#include <juce_data_structures/juce_data_structures.h>
#include <juce_events/juce_events.h>

#include "Theme.h"

// Settings on this computer: the theme, the style and the window size. They are the same in every
// project, so they live in a small file in the user's settings folder, not in the DAW project.

namespace splitmix::ui
{
class LocalSettings : public juce::ChangeBroadcaster
{
public:
    enum class Theme { light, dark, system };

    // The usual file in the user's settings folder.
    LocalSettings();
    // Any other file. The tests use one, so they never touch the user's own settings.
    explicit LocalSettings (const juce::File&);
    ~LocalSettings() override;

    Theme getTheme() const;            // dark until the user chooses
    void setTheme (Theme);

    Style getStyle() const;            // Screen unless the user chose Soft
    void setStyle (Style);

    float getWindowScale() const;      // 0.75 to 2
    void setWindowScale (float);

    bool getLocalControl() const;      // opt-in local IPC for splitmix-ctl / MCP (off by default)
    void setLocalControl (bool);

    // True one time on this computer: the first time a Split Mix window shows. The screen then
    // starts with Help on. It is written to the file at once, so the next window starts as usual.
    bool takeFirstStart();

    static juce::File defaultFile();

private:
    std::unique_ptr<juce::PropertiesFile> file;
};
} // namespace splitmix::ui
