#include "KeyMonitor.h"

#if JUCE_MAC
#import <AppKit/AppKit.h>

namespace splitmix::ui
{
struct KeyMonitor::Impl
{
    id monitor = nil;
};

KeyMonitor::KeyMonitor() : impl (std::make_unique<Impl>()) {}

KeyMonitor::~KeyMonitor()
{
    stop();
}

bool KeyMonitor::isRunning() const noexcept
{
    return impl->monitor != nil;
}

void KeyMonitor::start (juce::Component& window, juce::Component& target)
{
    stop();
    auto* peer = window.getPeer();
    if (peer == nullptr)
        return;

    NSView* view = (NSView*) peer->getNativeHandle();
    NSWindow* ourWindow = [view window];
    if (ourWindow == nil)
        return;
    // The keys go to the window the user types in: make it Split Mix's.
    if (! [ourWindow isKeyWindow])
        [ourWindow makeKeyWindow];

    juce::Component::SafePointer<juce::Component> safeTarget (&target);

    impl->monitor = [[NSEvent addLocalMonitorForEventsMatchingMask: NSEventMaskKeyDown
                                                           handler: ^NSEvent* (NSEvent* event)
    {
        if (safeTarget == nullptr || [event window] != ourWindow)
            return event;

        const auto flags = [event modifierFlags];
        const bool command = (flags & NSEventModifierFlagCommand) != 0;
        NSString* bare = [event charactersIgnoringModifiers];
        const juce::juce_wchar key = [bare length] > 0 ? (juce::juce_wchar) [bare characterAtIndex: 0] : 0;

        // Command shortcuts belong to the DAW, except paste and select all.
        if (command && ! (key == 'v' || key == 'V' || key == 'a' || key == 'A'))
            return event;

        int code = 0;
        juce::juce_wchar text = 0;
        switch ([event keyCode])
        {
            case 51:  code = juce::KeyPress::backspaceKey; break;
            case 53:  code = juce::KeyPress::escapeKey; break;
            case 36:
            case 76:  code = juce::KeyPress::returnKey; break;
            case 48:  code = juce::KeyPress::tabKey; break;
            default:
            {
                NSString* typed = [event characters];
                text = [typed length] > 0 ? (juce::juce_wchar) [typed characterAtIndex: 0] : 0;
                if (text < ' ' || (text >= 0xf700 && text <= 0xf8ff))   // arrows and other function keys
                    return (NSEvent*) nil;
                code = (int) juce::CharacterFunctions::toUpperCase (key != 0 ? key : text);
                break;
            }
        }

        int mods = 0;
        if (command) mods |= juce::ModifierKeys::commandModifier;
        if ((flags & NSEventModifierFlagShift) != 0) mods |= juce::ModifierKeys::shiftModifier;
        if ((flags & NSEventModifierFlagOption) != 0) mods |= juce::ModifierKeys::altModifier;

        safeTarget->keyPressed (juce::KeyPress (code, juce::ModifierKeys (mods), text));
        return (NSEvent*) nil;   // the DAW does not get it while the user types
    }] retain];
}

void KeyMonitor::stop()
{
    if (impl->monitor != nil)
    {
        [NSEvent removeMonitor: impl->monitor];
        [impl->monitor release];
        impl->monitor = nil;
    }
}
} // namespace splitmix::ui
#endif
