#pragma once

#include "LocalIpc.h"

#include <atomic>
#include <condition_variable>
#include <memory>
#include <mutex>

class SplitMixProcessor;

// Per-instance local control bridge: runs an opt-in LocalIpc server on a background thread and
// marshals every JSON command onto JUCE's message thread against SplitMixProcessor. Never touches
// the audio thread and never opens a network port.

namespace splitmix::control
{
class LocalControl final
{
public:
    explicit LocalControl (SplitMixProcessor& processor);
    ~LocalControl();

    LocalControl (const LocalControl&) = delete;
    LocalControl& operator= (const LocalControl&) = delete;

    // Message thread: polls settings (at ~1 Hz, mtime-cached) and starts/stops the IPC server.
    void tick();

    // Message thread: immediately apply an explicit enable/disable or re-read settings.
    // Pass force = true when triggered by a UI click so same-tick mtime changes are never missed.
    void refreshEnabled (bool force = true);

    bool isRunning() const noexcept { return server.isRunning(); }
    juce::String getInstanceId() const { return instanceId; }
    juce::String getEndpoint() const { return server.getEndpoint(); }

    // Checks SPLIT_MIX_LOCAL_CONTROL env override first, then LocalSettings::defaultFile().
    static bool readEnabledSetting();

private:
    struct DispatchGate
    {
        std::mutex mu;
        std::condition_variable cv;
        bool shuttingDown = false;
        int inDispatch = 0;
    };

    void stopServer();
    juce::String handleRawRequest (const std::shared_ptr<DispatchGate>& activeGate, const juce::String& requestLine);
    juce::var dispatchOnMessageThread (const juce::var& request);

    juce::var cmdInfo() const;
    juce::var cmdState() const;
    juce::var cmdMeters() const;
    juce::var cmdGetParam (const juce::var& req) const;
    juce::var cmdSetParams (const juce::var& req);
    juce::var cmdSetSide (const juce::var& req);
    juce::var cmdUndoRedo (bool isRedo);
    juce::var cmdListPlugins (const juce::var& req) const;
    juce::var cmdSlotBuiltIn (const juce::var& req);
    juce::var cmdSlotPlugin (const juce::var& req);
    juce::var cmdSlotFile (const juce::var& req);
    juce::var cmdSlotWindow (const juce::var& req);
    juce::var cmdHostedParams (const juce::var& req) const;
    juce::var cmdHostedSet (const juce::var& req);
    juce::var cmdListPresets() const;
    juce::var cmdLoadPreset (const juce::var& req);
    juce::var cmdSavePreset (const juce::var& req);

    SplitMixProcessor& proc;
    const juce::String instanceId;
    IpcServer server;
    std::shared_ptr<DispatchGate> gate = std::make_shared<DispatchGate>();
    juce::uint32 lastPollMs = 0;
    juce::int64 lastSettingsMtime = -1;
    bool cachedSettingsEnabled = false;
};
} // namespace splitmix::control
