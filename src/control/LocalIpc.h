#pragma once

#include <juce_core/juce_core.h>

#include <atomic>
#include <functional>
#include <memory>
#include <vector>

// Local-only IPC transport for Split Mix CLI and MCP control.
// Never opens a TCP/UDP network port: uses owner-only Unix domain stream sockets on macOS/Linux
// and owner-only local Named Pipes on Windows. Framing is newline-delimited UTF-8 JSON (NDJSON).

namespace splitmix::control
{
struct DiscoveredEndpoint
{
    juce::String id;
    juce::String endpoint;   // socket path on POSIX, \\.\pipe\... on Windows
    juce::File file;         // socket file on POSIX, .pipe discovery file on Windows
};

// Runtime directory for live instance endpoints. Honors SPLIT_MIX_IPC_DIR when set (for tests).
juce::File getIpcDirectory();

// Ensures the runtime directory exists with owner-only permissions (0700 on POSIX).
bool ensureSecureIpcDirectory (const juce::File& dir);

// Lists candidate endpoints in getIpcDirectory(). Callers ping each and may remove dead ones.
std::vector<DiscoveredEndpoint> discoverEndpoints();

// Sends one NDJSON request line and reads one NDJSON response line.
// Sets *outDead = true when the peer is definitely gone (ECONNREFUSED / ENOENT / pipe not found).
bool sendRequest (const juce::String& endpoint, const juce::String& requestJson,
                  juce::String& responseJson, int timeoutMs = 2000, bool* outDead = nullptr);

// Generates a short unique instance id for this process + instance (e.g. "12345-1").
juce::String makeInstanceId();

class IpcServer final
{
public:
    using Handler = std::function<juce::String (const juce::String& requestLine)>;

    IpcServer();
    ~IpcServer();

    IpcServer (const IpcServer&) = delete;
    IpcServer& operator= (const IpcServer&) = delete;

    bool start (const juce::String& instanceId, Handler handler);
    void stop();

    bool isRunning() const noexcept { return running.load (std::memory_order_acquire); }
    juce::String getInstanceId() const { return id; }
    juce::String getEndpoint() const { return endpoint; }

private:
    struct Impl;
    std::unique_ptr<Impl> impl;
    std::atomic<bool> running { false };
    juce::String id;
    juce::String endpoint;
};
} // namespace splitmix::control
