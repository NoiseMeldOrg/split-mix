#include "History.h"

#include <cmath>
#include <cstring>

namespace splitmix
{
void History::clearAll()
{
    for (int s = 0; s < 2; ++s)
        clearSide (s);
    gestureCount = 0;
    groupDepth = 0;
    groupHasSlots = false;
    gestureBefore.clear();
    groupBefore = {};
}

void History::clearSide (int side)
{
    if (side < 0 || side > 1)
        return;
    undoStack[(size_t) side].clear();
    redoStack[(size_t) side].clear();
}

bool History::canUndo (int side) const noexcept
{
    return (side == 0 || side == 1) && ! undoStack[(size_t) side].empty();
}

bool History::canRedo (int side) const noexcept
{
    return (side == 0 || side == 1) && ! redoStack[(size_t) side].empty();
}

bool History::paramsDiffer (const std::vector<float>& a, const std::vector<float>& b) noexcept
{
    if (a.size() != b.size())
        return true;
    for (size_t i = 0; i < a.size(); ++i)
        if (std::abs (a[i] - b[i]) > 1.0e-5f)
            return true;
    return false;
}

bool History::snapshotsDiffer (const Snapshot& a, const Snapshot& b)
{
    if (paramsDiffer (a.params, b.params))
        return true;
    if (! a.hasSlots && ! b.hasSlots)
        return false;
    if (a.hasSlots != b.hasSlots)
        return true;
    if ((a.slots == nullptr) != (b.slots == nullptr))
        return true;
    if (a.slots != nullptr && b.slots != nullptr && ! a.slots->isEquivalentTo (b.slots.get(), false))
        return true;
    if (a.parts.size() != b.parts.size())
        return true;
    for (int i = 0; i < a.parts.size(); ++i)
    {
        const auto& pa = a.parts.getReference (i);
        const auto& pb = b.parts.getReference (i);
        if (pa.getSize() != pb.getSize())
            return true;
        if (pa.getSize() > 0 && std::memcmp (pa.getData(), pb.getData(), pa.getSize()) != 0)
            return true;
    }
    return false;
}

bool History::pushStep (int side, Step step)
{
    if (side < 0 || side > 1)
        return false;
    if (! snapshotsDiffer (step.before, step.after))
        return false;

    auto& stack = undoStack[(size_t) side];
    redoStack[(size_t) side].clear();

    if (! step.before.hasSlots && ! step.after.hasSlots && step.coalescingParam >= 0 && ! stack.empty())
    {
        auto& top = stack.back();
        if (! top.before.hasSlots && ! top.after.hasSlots
            && top.coalescingParam == step.coalescingParam
            && step.timeMs - top.timeMs <= coalesceWindowMs)
        {
            top.after = std::move (step.after);
            top.timeMs = step.timeMs;
            return true;
        }
    }

    stack.push_back (std::move (step));
    if (stack.size() > maxSteps)
        stack.erase (stack.begin());
    return true;
}

void History::gestureBegin (int side, int paramIndex, const CaptureParamsFn& captureParams)
{
    if (groupDepth > 0)
        return;
    if (gestureCount == 0)
    {
        gestureSide = side;
        gestureSingleParam = paramIndex;
        gestureMultipleParams = false;
        gestureBefore = captureParams();
    }
    else if (paramIndex != gestureSingleParam)
    {
        gestureMultipleParams = true;
    }
    ++gestureCount;
}

bool History::gestureEnd (int side, int paramIndex, const CaptureParamsFn& captureParams)
{
    juce::ignoreUnused (paramIndex);
    if (groupDepth > 0)
        return false;
    if (gestureCount <= 0)
        return false;
    --gestureCount;
    if (gestureCount > 0)
        return false;

    if (side != gestureSide)
    {
        gestureBefore.clear();
        return false;
    }

    Step step;
    step.before.params = std::move (gestureBefore);
    step.after.params = captureParams();
    step.coalescingParam = gestureMultipleParams ? -1 : gestureSingleParam;
    step.timeMs = juce::Time::getMillisecondCounter();
    return pushStep (side, std::move (step));
}

void History::beginGroup (int side, bool withSlots, const CaptureParamsFn& captureParams, const CaptureFullFn& captureFull)
{
    if (groupDepth == 0)
    {
        groupSide = side;
        groupHasSlots = withSlots;
        if (withSlots)
        {
            groupBefore = captureFull();
        }
        else
        {
            groupBefore = {};
            groupBefore.params = captureParams();
        }
    }
    else if (withSlots && ! groupHasSlots)
    {
        // Upgrade the open group to include slots while keeping its original param snapshot.
        auto full = captureFull();
        full.params = std::move (groupBefore.params);
        groupBefore = std::move (full);
        groupHasSlots = true;
    }
    ++groupDepth;
}

bool History::endGroup (int side, const CaptureParamsFn& captureParams, const CaptureFullFn& captureFull)
{
    if (groupDepth <= 0)
        return false;
    --groupDepth;
    if (groupDepth > 0)
        return false;

    if (side != groupSide)
    {
        groupBefore = {};
        groupHasSlots = false;
        return false;
    }

    Step step;
    step.before = std::move (groupBefore);
    if (groupHasSlots)
    {
        step.after = captureFull();
    }
    else
    {
        step.after = {};
        step.after.params = captureParams();
    }
    step.coalescingParam = -1;
    step.timeMs = juce::Time::getMillisecondCounter();
    groupHasSlots = false;
    return pushStep (side, std::move (step));
}

bool History::recordSlotChange (int side, Snapshot before, Snapshot after)
{
    if (groupDepth > 0)
    {
        if (! groupHasSlots)
        {
            before.params = std::move (groupBefore.params);
            groupBefore = std::move (before);
            groupHasSlots = true;
        }
        return false;   // committed when the enclosing group ends
    }

    Step step;
    step.before = std::move (before);
    step.after = std::move (after);
    step.coalescingParam = -1;
    step.timeMs = juce::Time::getMillisecondCounter();
    return pushStep (side, std::move (step));
}

bool History::undo (int side, const ApplyFn& apply)
{
    if (! canUndo (side))
        return false;
    auto& u = undoStack[(size_t) side];
    auto step = std::move (u.back());
    u.pop_back();
    apply (step.before);
    redoStack[(size_t) side].push_back (std::move (step));
    return true;
}

bool History::redo (int side, const ApplyFn& apply)
{
    if (! canRedo (side))
        return false;
    auto& r = redoStack[(size_t) side];
    auto step = std::move (r.back());
    r.pop_back();
    apply (step.after);
    undoStack[(size_t) side].push_back (std::move (step));
    return true;
}
} // namespace splitmix
