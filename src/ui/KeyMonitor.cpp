#include "KeyMonitor.h"

#if ! JUCE_MAC
namespace splitmix::ui
{
// Windows and Linux: the search box takes the keyboard focus itself, so nothing to watch.
struct KeyMonitor::Impl {};
KeyMonitor::KeyMonitor() = default;
KeyMonitor::~KeyMonitor() = default;
void KeyMonitor::start (juce::Component&, juce::Component&) {}
void KeyMonitor::stop() {}
bool KeyMonitor::isRunning() const noexcept { return false; }
} // namespace splitmix::ui
#endif
