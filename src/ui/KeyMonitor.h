#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>

namespace splitmix::ui
{
// While the user types in a search box: brings every key press meant for Split Mix's window to
// that box (phase 4, Michael's choice). In VST3 and CLAP on the Mac the window takes no keys of
// its own (EDITOR_WANTS_KEYBOARD_FOCUS is FALSE, so the space bar stays with the DAW). On the Mac
// this watches the key presses of the program with a local NSEvent monitor, takes only the ones
// for this window, and lets Command shortcuts through, except paste and select all. It is
// stopped when the typing stops, and in the destructor. On Windows and Linux it does nothing:
// there the box takes the keyboard focus itself.
class KeyMonitor
{
public:
    KeyMonitor();
    ~KeyMonitor();

    void start (juce::Component& window, juce::Component& target);
    void stop();
    bool isRunning() const noexcept;

private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};
} // namespace splitmix::ui
