#pragma once

#include <juce_core/juce_core.h>

#include <array>
#include <functional>
#include <memory>
#include <vector>

namespace splitmix
{
// Per-side undo and redo history (phase 5). Message thread only.
//
// Each side (A and B) has its own list of up to 60 steps. A parameter gesture (a drag, a sweep,
// a tap) becomes one step when the last open gesture closes. Rapid wheel/key steps on the same
// parameter within 500 ms join one step. Explicit groups (`beginGroup` / `endGroup`) combine
// multi-parameter actions (Level match handover, Reset this layer, slot changes with Cab toggles)
// into a single step. Slot changes also capture the side's full slot XML and binary parts
// (including fresh hosted plugin settings) so undoing a plugin load or removal brings the exact
// plugin and settings back.
class History
{
public:
    static constexpr size_t maxSteps = 60;
    static constexpr juce::uint32 coalesceWindowMs = 500;

    struct Snapshot
    {
        std::vector<float> params;
        std::shared_ptr<juce::XmlElement> slots;   // <SLOTS> for one side (with statePart for plugins)
        juce::Array<juce::MemoryBlock> parts;
        bool hasSlots = false;
    };

    using CaptureParamsFn = std::function<std::vector<float>()>;
    using CaptureFullFn   = std::function<Snapshot()>;
    using ApplyFn         = std::function<void (const Snapshot&)>;

    void clearAll();
    void clearSide (int side);

    bool canUndo (int side) const noexcept;
    bool canRedo (int side) const noexcept;

    // Gesture hooks, called on the message thread only (never from audio-thread automation).
    // Returns true if a step was pushed.
    void gestureBegin (int side, int paramIndex, const CaptureParamsFn& captureParams);
    bool gestureEnd (int side, int paramIndex, const CaptureParamsFn& captureParams);

    // Explicit multi-parameter or slot-plus-parameter group. Nestable.
    void beginGroup (int side, bool withSlots, const CaptureParamsFn& captureParams, const CaptureFullFn& captureFull);
    bool endGroup (int side, const CaptureParamsFn& captureParams, const CaptureFullFn& captureFull);

    // Pushes a slot change outside a group (or marks the active group as containing a slot change).
    bool recordSlotChange (int side, Snapshot before, Snapshot after);

    // Returns true if undo/redo ran. `apply` executes with recording suppressed by the caller.
    bool undo (int side, const ApplyFn& apply);
    bool redo (int side, const ApplyFn& apply);

    bool isInGroup() const noexcept { return groupDepth > 0; }

private:
    struct Step
    {
        Snapshot before, after;
        int coalescingParam = -1;
        juce::uint32 timeMs = 0;
    };

    static bool paramsDiffer (const std::vector<float>& a, const std::vector<float>& b) noexcept;
    static bool snapshotsDiffer (const Snapshot& a, const Snapshot& b);
    bool pushStep (int side, Step step);

    std::array<std::vector<Step>, 2> undoStack, redoStack;

    // Active gesture tracking (message thread, heard side).
    int gestureCount = 0;
    int gestureSide = 0;
    int gestureSingleParam = -1;
    bool gestureMultipleParams = false;
    std::vector<float> gestureBefore;

    // Explicit group tracking.
    int groupDepth = 0;
    int groupSide = 0;
    bool groupHasSlots = false;
    Snapshot groupBefore;
};
} // namespace splitmix
