#include "LocalIpc.h"

#include <algorithm>
#include <atomic>
#include <cstring>
#include <string>

#if JUCE_WINDOWS
 #include <windows.h>
 #include <sddl.h>
#else
 #include <cerrno>
 #include <dirent.h>
 #include <fcntl.h>
 #include <poll.h>
 #include <sys/socket.h>
 #include <sys/stat.h>
 #include <sys/types.h>
 #include <sys/un.h>
 #include <unistd.h>
#endif

namespace splitmix::control
{
namespace
{
constexpr size_t maxMessageBytes = 1024 * 1024;   // 1 MB safety cap per NDJSON line
std::atomic<uint32_t> nextInstanceSeq { 1 };

#if ! JUCE_WINDOWS
void disableSigPipe (int fd) noexcept
{
   #if defined (SO_NOSIGPIPE)
    int one = 1;
    ::setsockopt (fd, SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof (one));
   #else
    (void) fd;
   #endif
}

ssize_t safeSend (int fd, const void* data, size_t len) noexcept
{
   #if defined (MSG_NOSIGNAL)
    return ::send (fd, data, len, MSG_NOSIGNAL);
   #else
    return ::send (fd, data, len, 0);
   #endif
}

bool waitFd (int fd, short events, int timeoutMs) noexcept
{
    struct pollfd pfd {};
    pfd.fd = fd;
    pfd.events = events;
    const int rc = ::poll (&pfd, 1, timeoutMs);
    return rc > 0 && (pfd.revents & (events | POLLHUP | POLLERR)) != 0;
}

bool readLinePosix (int fd, std::string& out, int timeoutMs, const std::atomic<bool>* stopFlag = nullptr)
{
    out.clear();
    const auto deadline = juce::Time::getMillisecondCounter() + (juce::uint32) juce::jmax (1, timeoutMs);
    char buf[4096];

    while (out.size() < maxMessageBytes)
    {
        if (stopFlag != nullptr && stopFlag->load (std::memory_order_acquire))
            return false;

        const auto now = juce::Time::getMillisecondCounter();
        const int rem = (int) (deadline - now);
        if (rem <= 0)
            return false;

        if (! waitFd (fd, POLLIN, juce::jmin (50, rem)))
            continue;

        const ssize_t got = ::recv (fd, buf, sizeof (buf), 0);
        if (got < 0)
        {
            if (errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK)
                continue;
            return false;
        }
        if (got == 0)
            return ! out.empty();

        for (ssize_t i = 0; i < got; ++i)
        {
            if (buf[i] == '\n')
                return true;
            if (buf[i] != '\r')
                out.push_back (buf[i]);
            if (out.size() >= maxMessageBytes)
                return false;
        }
    }
    return false;
}

bool writeAllPosix (int fd, const char* data, size_t len, int timeoutMs, const std::atomic<bool>* stopFlag = nullptr)
{
    size_t sent = 0;
    const auto deadline = juce::Time::getMillisecondCounter() + (juce::uint32) juce::jmax (1, timeoutMs);
    while (sent < len)
    {
        if (stopFlag != nullptr && stopFlag->load (std::memory_order_acquire))
            return false;

        const auto now = juce::Time::getMillisecondCounter();
        const int rem = (int) (deadline - now);
        if (rem <= 0)
            return false;

        if (! waitFd (fd, POLLOUT, juce::jmin (50, rem)))
            continue;

        const ssize_t n = safeSend (fd, data + sent, len - sent);
        if (n < 0)
        {
            if (errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK)
                continue;
            return false;
        }
        if (n == 0)
            return false;
        sent += (size_t) n;
    }
    return true;
}
#else
void cancelAndWaitWin (HANDLE h, OVERLAPPED& ov) noexcept
{
    ::CancelIo (h);
    DWORD dummy = 0;
    ::GetOverlappedResult (h, &ov, &dummy, TRUE);
}

bool readLineWin (HANDLE h, std::string& out, int timeoutMs, HANDLE stopEvent = nullptr)
{
    out.clear();
    const auto deadline = juce::Time::getMillisecondCounter() + (juce::uint32) juce::jmax (1, timeoutMs);
    char buf[4096];
    OVERLAPPED ov {};
    ov.hEvent = ::CreateEventW (nullptr, TRUE, FALSE, nullptr);
    if (ov.hEvent == nullptr)
        return false;

    const auto cleanup = juce::ScopeGuard ([&] { ::CloseHandle (ov.hEvent); });

    while (out.size() < maxMessageBytes)
    {
        ::ResetEvent (ov.hEvent);
        DWORD got = 0;
        const BOOL ok = ::ReadFile (h, buf, sizeof (buf), &got, &ov);
        if (! ok)
        {
            const DWORD err = ::GetLastError();
            if (err != ERROR_IO_PENDING)
                return ! out.empty() && err == ERROR_BROKEN_PIPE;

            const auto now = juce::Time::getMillisecondCounter();
            const int rem = (int) (deadline - now);
            if (rem <= 0)
            {
                cancelAndWaitWin (h, ov);
                return false;
            }
            HANDLE handles[2] { ov.hEvent, stopEvent };
            const DWORD count = stopEvent != nullptr ? 2u : 1u;
            const DWORD wr = ::WaitForMultipleObjects (count, handles, FALSE, (DWORD) rem);
            if (wr != WAIT_OBJECT_0)
            {
                cancelAndWaitWin (h, ov);
                return false;
            }
            if (! ::GetOverlappedResult (h, &ov, &got, FALSE) || got == 0)
                return ! out.empty();
        }
        if (got == 0)
            return ! out.empty();

        for (DWORD i = 0; i < got; ++i)
        {
            if (buf[i] == '\n')
                return true;
            if (buf[i] != '\r')
                out.push_back (buf[i]);
            if (out.size() >= maxMessageBytes)
                return false;
        }
    }
    return false;
}

bool writeAllWin (HANDLE h, const char* data, size_t len, int timeoutMs, HANDLE stopEvent = nullptr)
{
    OVERLAPPED ov {};
    ov.hEvent = ::CreateEventW (nullptr, TRUE, FALSE, nullptr);
    if (ov.hEvent == nullptr)
        return false;

    const auto cleanup = juce::ScopeGuard ([&] { ::CloseHandle (ov.hEvent); });
    size_t sent = 0;
    const auto deadline = juce::Time::getMillisecondCounter() + (juce::uint32) juce::jmax (1, timeoutMs);

    while (sent < len)
    {
        ::ResetEvent (ov.hEvent);
        DWORD wrote = 0;
        const DWORD chunk = (DWORD) juce::jmin<size_t> (len - sent, 65536);
        const BOOL ok = ::WriteFile (h, data + sent, chunk, &wrote, &ov);
        if (! ok)
        {
            if (::GetLastError() != ERROR_IO_PENDING)
                return false;
            const auto now = juce::Time::getMillisecondCounter();
            const int rem = (int) (deadline - now);
            if (rem <= 0)
            {
                cancelAndWaitWin (h, ov);
                return false;
            }
            HANDLE handles[2] { ov.hEvent, stopEvent };
            const DWORD count = stopEvent != nullptr ? 2u : 1u;
            if (::WaitForMultipleObjects (count, handles, FALSE, (DWORD) rem) != WAIT_OBJECT_0)
            {
                cancelAndWaitWin (h, ov);
                return false;
            }
            if (! ::GetOverlappedResult (h, &ov, &wrote, FALSE))
                return false;
        }
        if (wrote == 0)
            return false;
        sent += (size_t) wrote;
    }
    ::FlushFileBuffers (h);
    return true;
}

HANDLE createOwnerOnlyPipe (const juce::String& pipeName)
{
    // Protected DACL granting Generic All exclusively to the Owner Rights SID (OW) and Creator Owner.
    PSECURITY_DESCRIPTOR sd = nullptr;
    if (! ::ConvertStringSecurityDescriptorToSecurityDescriptorW (
            L"D:P(A;;GA;;;OW)", SDDL_REVISION_1, &sd, nullptr))
        return INVALID_HANDLE_VALUE;

    const auto freeSd = juce::ScopeGuard ([&] { if (sd != nullptr) ::LocalFree (sd); });

    SECURITY_ATTRIBUTES sa {};
    sa.nLength = sizeof (sa);
    sa.lpSecurityDescriptor = sd;
    sa.bInheritHandle = FALSE;

    return ::CreateNamedPipeW (
        pipeName.toWideCharPointer(),
        PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED | FILE_FLAG_FIRST_PIPE_INSTANCE,
        PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS,
        1, 65536, 65536, 0, &sa);
}
#endif
} // namespace

juce::File getIpcDirectory()
{
    const auto overrideDir = juce::SystemStats::getEnvironmentVariable ("SPLIT_MIX_IPC_DIR", {});
    if (overrideDir.isNotEmpty())
        return juce::File (overrideDir);

   #if JUCE_WINDOWS
    const auto localAppData = juce::SystemStats::getEnvironmentVariable ("LOCALAPPDATA", {});
    const auto base = localAppData.isNotEmpty()
        ? juce::File (localAppData)
        : juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
    return base.getChildFile ("Noise Meld").getChildFile ("Split Mix").getChildFile ("ipc");
   #else
    return juce::File ("/tmp/splitmix-" + juce::String ((juce::int64) ::geteuid()));
   #endif
}

bool ensureSecureIpcDirectory (const juce::File& dir)
{
   #if JUCE_WINDOWS
    return dir.createDirectory().wasOk();
   #else
    const auto path = dir.getFullPathName().toStdString();
    if (path.empty())
        return false;

    // Create parent chain first if a custom SPLIT_MIX_IPC_DIR was provided.
    const auto parent = dir.getParentDirectory();
    if (parent != dir && ! parent.isDirectory())
        parent.createDirectory();

    if (::mkdir (path.c_str(), 0700) != 0 && errno != EEXIST)
        return false;

    struct stat st {};
    if (::lstat (path.c_str(), &st) != 0)
        return false;
    if (! S_ISDIR (st.st_mode))
        return false;
    if (st.st_uid != ::geteuid())
        return false;
    if ((st.st_mode & 0777) != 0700)
        if (::chmod (path.c_str(), 0700) != 0)
            return false;
    return true;
   #endif
}

juce::String makeInstanceId()
{
    const auto seq = nextInstanceSeq.fetch_add (1, std::memory_order_relaxed);
   #if JUCE_WINDOWS
    const auto pid = (juce::int64) ::GetCurrentProcessId();
   #else
    const auto pid = (juce::int64) ::getpid();
   #endif
    return juce::String (pid) + "-" + juce::String ((juce::int64) seq);
}

std::vector<DiscoveredEndpoint> discoverEndpoints()
{
    std::vector<DiscoveredEndpoint> out;
    const auto dir = getIpcDirectory();
    if (! dir.isDirectory())
        return out;

   #if JUCE_WINDOWS
    for (const auto& f : dir.findChildFiles (juce::File::findFiles, false, "*.pipe"))
    {
        const auto pipeName = f.loadFileAsString().trim();
        if (pipeName.startsWith ("\\\\.\\pipe\\splitmix-"))
            out.push_back ({ f.getFileNameWithoutExtension(), pipeName, f });
    }
   #else
    // Validate directory ownership, non-symlink status, and owner-only permissions before opening.
    const auto dirPath = dir.getFullPathName().toStdString();
    struct stat dirSt {};
    if (::lstat (dirPath.c_str(), &dirSt) != 0
        || ! S_ISDIR (dirSt.st_mode)
        || dirSt.st_uid != ::geteuid()
        || (dirSt.st_mode & 0077) != 0)
        return out;

    // Unix domain sockets are S_IFSOCK (not regular files), so juce::File::findFiles skips them.
    if (DIR* d = ::opendir (dirPath.c_str()))
    {
        while (struct dirent* ent = ::readdir (d))
        {
            const juce::String name = juce::String::fromUTF8 (ent->d_name);
            if (! name.endsWithIgnoreCase (".sock"))
                continue;
            const auto f = dir.getChildFile (name);
            const auto entryPath = f.getFullPathName().toStdString();
            struct stat est {};
            if (::lstat (entryPath.c_str(), &est) != 0)
                continue;
            // Refuse symlinks, directories, FIFOs, and foreign-owned entries.
            if (S_ISLNK (est.st_mode) || est.st_uid != ::geteuid())
                continue;
            if (! S_ISSOCK (est.st_mode) && ! S_ISREG (est.st_mode))
                continue;
            out.push_back ({ name.dropLastCharacters (5), f.getFullPathName(), f });
        }
        ::closedir (d);
    }
   #endif
    return out;
}

bool sendRequest (const juce::String& endpoint, const juce::String& requestJson,
                  juce::String& responseJson, int timeoutMs, bool* outDead)
{
    responseJson.clear();
    if (outDead != nullptr)
        *outDead = false;

    std::string payload = requestJson.toStdString();
    payload.erase (std::remove (payload.begin(), payload.end(), '\r'), payload.end());
    payload.erase (std::remove (payload.begin(), payload.end(), '\n'), payload.end());
    payload.push_back ('\n');

   #if JUCE_WINDOWS
    const auto wide = endpoint.toWideCharPointer();
    const auto deadline = juce::Time::getMillisecondCounter() + (juce::uint32) juce::jmax (1, timeoutMs);
    HANDLE h = INVALID_HANDLE_VALUE;
    for (;;)
    {
        h = ::CreateFileW (wide, GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING,
                           FILE_FLAG_OVERLAPPED, nullptr);
        if (h != INVALID_HANDLE_VALUE)
            break;
        const DWORD err = ::GetLastError();
        if (err == ERROR_FILE_NOT_FOUND)
        {
            if (outDead != nullptr)
                *outDead = true;
            return false;
        }
        if (err != ERROR_PIPE_BUSY)
            return false;
        const auto now = juce::Time::getMillisecondCounter();
        const int rem = (int) (deadline - now);
        if (rem <= 0 || ! ::WaitNamedPipeW (wide, (DWORD) juce::jmin (200, rem)))
            return false;
    }
    const auto cleanup = juce::ScopeGuard ([&] { ::CloseHandle (h); });
    if (! writeAllWin (h, payload.data(), payload.size(), timeoutMs))
        return false;
    std::string line;
    if (! readLineWin (h, line, timeoutMs))
        return false;
    responseJson = juce::String::fromUTF8 (line.data(), (int) line.size());
    return true;
   #else
    const auto path = endpoint.toStdString();
    struct sockaddr_un addr {};
    if (path.empty() || path.size() >= sizeof (addr.sun_path))
    {
        if (outDead != nullptr)
            *outDead = true;
        return false;
    }

    const int fd = ::socket (AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0)
        return false;
    const auto cleanup = juce::ScopeGuard ([fd] { ::close (fd); });
    disableSigPipe (fd);

    addr.sun_family = AF_UNIX;
    std::memcpy (addr.sun_path, path.c_str(), path.size() + 1);

    const int flags = ::fcntl (fd, F_GETFL, 0);
    if (flags >= 0)
        ::fcntl (fd, F_SETFL, flags | O_NONBLOCK);

    if (::connect (fd, reinterpret_cast<struct sockaddr*> (&addr), sizeof (addr)) != 0)
    {
        if (errno == EINPROGRESS || errno == EAGAIN)
        {
            if (! waitFd (fd, POLLOUT, timeoutMs))
                return false;
            int soErr = 0;
            socklen_t soLen = sizeof (soErr);
            if (::getsockopt (fd, SOL_SOCKET, SO_ERROR, &soErr, &soLen) != 0 || soErr != 0)
            {
                if (outDead != nullptr && (soErr == ECONNREFUSED || soErr == ENOENT || soErr == ENOTSOCK))
                    *outDead = true;
                return false;
            }
        }
        else
        {
            if (outDead != nullptr && (errno == ECONNREFUSED || errno == ENOENT || errno == ENOTSOCK))
                *outDead = true;
            return false;
        }
    }

    if (! writeAllPosix (fd, payload.data(), payload.size(), timeoutMs))
        return false;

    std::string line;
    if (! readLinePosix (fd, line, timeoutMs))
        return false;

    responseJson = juce::String::fromUTF8 (line.data(), (int) line.size());
    return true;
   #endif
}

struct IpcServer::Impl final : private juce::Thread
{
    Impl (juce::String idIn, Handler handlerIn, std::atomic<bool>& runningRef)
        : juce::Thread ("SplitMixLocalIpc"),
          instanceId (std::move (idIn)),
          handler (std::move (handlerIn)),
          running (runningRef)
    {
    }

    ~Impl() override
    {
        shutdown();
    }

    bool open (juce::String& outEndpoint)
    {
        const auto dir = getIpcDirectory();
        if (! ensureSecureIpcDirectory (dir))
            return false;

       #if JUCE_WINDOWS
        const auto dirHash = juce::String::toHexString (dir.getFullPathName().hashCode64());
        pipeName = "\\\\.\\pipe\\splitmix-" + dirHash + "-" + instanceId;
        discoveryFile = dir.getChildFile (instanceId + ".pipe");
        stopEvent = ::CreateEventW (nullptr, TRUE, FALSE, nullptr);
        if (stopEvent == nullptr)
            return false;
        // Create the persistent owner-only Named Pipe BEFORE publishing the discovery file so
        // clients never race against pipe creation or destruction between requests.
        pipeHandle = createOwnerOnlyPipe (pipeName);
        if (pipeHandle == INVALID_HANDLE_VALUE)
        {
            ::CloseHandle (stopEvent);
            stopEvent = nullptr;
            return false;
        }
        if (! discoveryFile.replaceWithText (pipeName))
        {
            ::CloseHandle (pipeHandle);
            pipeHandle = INVALID_HANDLE_VALUE;
            ::CloseHandle (stopEvent);
            stopEvent = nullptr;
            return false;
        }
        outEndpoint = pipeName;
       #else
        socketFile = dir.getChildFile (instanceId + ".sock");
        const auto path = socketFile.getFullPathName().toStdString();
        struct sockaddr_un addr {};
        if (path.size() >= sizeof (addr.sun_path))
            return false;

        ::unlink (path.c_str());

        listenFd = ::socket (AF_UNIX, SOCK_STREAM, 0);
        if (listenFd < 0)
            return false;
        disableSigPipe (listenFd);

        const int flags = ::fcntl (listenFd, F_GETFL, 0);
        if (flags >= 0)
            ::fcntl (listenFd, F_SETFL, flags | O_NONBLOCK);

        addr.sun_family = AF_UNIX;
        std::memcpy (addr.sun_path, path.c_str(), path.size() + 1);

        if (::bind (listenFd, reinterpret_cast<struct sockaddr*> (&addr), sizeof (addr)) != 0)
        {
            ::close (listenFd);
            listenFd = -1;
            return false;
        }
        if (::chmod (path.c_str(), 0600) != 0)
        {
            ::close (listenFd);
            listenFd = -1;
            ::unlink (path.c_str());
            return false;
        }

        if (::listen (listenFd, 8) != 0)
        {
            ::close (listenFd);
            listenFd = -1;
            ::unlink (path.c_str());
            return false;
        }
        outEndpoint = socketFile.getFullPathName();
       #endif

        running.store (true, std::memory_order_release);
        startThread (juce::Thread::Priority::low);
        return true;
    }

    void shutdown()
    {
        stopping.store (true, std::memory_order_release);
        signalThreadShouldExit();
       #if JUCE_WINDOWS
        if (stopEvent != nullptr)
            ::SetEvent (stopEvent);
       #endif
        stopThread (3000);
        running.store (false, std::memory_order_release);

       #if JUCE_WINDOWS
        if (pipeHandle != INVALID_HANDLE_VALUE)
        {
            ::CloseHandle (pipeHandle);
            pipeHandle = INVALID_HANDLE_VALUE;
        }
        if (stopEvent != nullptr)
        {
            ::CloseHandle (stopEvent);
            stopEvent = nullptr;
        }
        if (discoveryFile.existsAsFile())
            discoveryFile.deleteFile();
       #else
        if (listenFd >= 0)
        {
            ::close (listenFd);
            listenFd = -1;
        }
        if (socketFile.getFullPathName().isNotEmpty())
            ::unlink (socketFile.getFullPathName().toRawUTF8());
       #endif
    }

    void run() override
    {
       #if JUCE_WINDOWS
        OVERLAPPED connectOv {};
        connectOv.hEvent = ::CreateEventW (nullptr, TRUE, FALSE, nullptr);
        if (connectOv.hEvent == nullptr)
            return;
        const auto closeEv = juce::ScopeGuard ([&] { ::CloseHandle (connectOv.hEvent); });

        while (! threadShouldExit() && ! stopping.load (std::memory_order_acquire))
        {
            if (pipeHandle == INVALID_HANDLE_VALUE)
                break;

            ::ResetEvent (connectOv.hEvent);
            bool connected = ::ConnectNamedPipe (pipeHandle, &connectOv) != 0;
            if (! connected)
            {
                const DWORD err = ::GetLastError();
                if (err == ERROR_PIPE_CONNECTED)
                {
                    connected = true;
                }
                else if (err == ERROR_IO_PENDING)
                {
                    HANDLE handles[2] { connectOv.hEvent, stopEvent };
                    const DWORD wr = ::WaitForMultipleObjects (2, handles, FALSE, INFINITE);
                    if (wr == WAIT_OBJECT_0)
                    {
                        DWORD dummy = 0;
                        connected = ::GetOverlappedResult (pipeHandle, &connectOv, &dummy, FALSE) != 0;
                    }
                    else
                    {
                        cancelAndWaitWin (pipeHandle, connectOv);
                        break;
                    }
                }
                else
                {
                    wait (25);
                    continue;
                }
            }
            if (! connected || stopping.load (std::memory_order_acquire))
            {
                ::DisconnectNamedPipe (pipeHandle);
                continue;
            }

            const auto disconnectClient = juce::ScopeGuard ([&] { ::DisconnectNamedPipe (pipeHandle); });

            std::string req;
            if (readLineWin (pipeHandle, req, 2000, stopEvent) && ! stopping.load (std::memory_order_acquire))
            {
                const auto reqStr = juce::String::fromUTF8 (req.data(), (int) req.size());
                auto resp = handler ? handler (reqStr).toStdString() : std::string ("{\"ok\":false,\"error\":\"no handler\"}");
                resp.erase (std::remove (resp.begin(), resp.end(), '\r'), resp.end());
                resp.erase (std::remove (resp.begin(), resp.end(), '\n'), resp.end());
                resp.push_back ('\n');
                writeAllWin (pipeHandle, resp.data(), resp.size(), 2000, stopEvent);
            }
        }
       #else
        while (! threadShouldExit() && ! stopping.load (std::memory_order_acquire))
        {
            if (listenFd < 0)
                break;

            struct pollfd pfd {};
            pfd.fd = listenFd;
            pfd.events = POLLIN;
            const int rc = ::poll (&pfd, 1, 50);
            if (rc <= 0)
                continue;

            const int clientFd = ::accept (listenFd, nullptr, nullptr);
            if (clientFd < 0)
                continue;
            const auto closeClient = juce::ScopeGuard ([clientFd] { ::close (clientFd); });
            disableSigPipe (clientFd);

            const int cflags = ::fcntl (clientFd, F_GETFL, 0);
            if (cflags >= 0)
                ::fcntl (clientFd, F_SETFL, cflags | O_NONBLOCK);

            std::string req;
            if (readLinePosix (clientFd, req, 2000, &stopping) && ! stopping.load (std::memory_order_acquire))
            {
                const auto reqStr = juce::String::fromUTF8 (req.data(), (int) req.size());
                auto resp = handler ? handler (reqStr).toStdString() : std::string ("{\"ok\":false,\"error\":\"no handler\"}");
                resp.erase (std::remove (resp.begin(), resp.end(), '\r'), resp.end());
                resp.erase (std::remove (resp.begin(), resp.end(), '\n'), resp.end());
                resp.push_back ('\n');
                writeAllPosix (clientFd, resp.data(), resp.size(), 2000, &stopping);
            }
        }
       #endif
    }

    juce::String instanceId;
    Handler handler;
    std::atomic<bool>& running;
    std::atomic<bool> stopping { false };

   #if JUCE_WINDOWS
    juce::String pipeName;
    juce::File discoveryFile;
    HANDLE pipeHandle = INVALID_HANDLE_VALUE;
    HANDLE stopEvent = nullptr;
   #else
    juce::File socketFile;
    int listenFd = -1;
   #endif
};

IpcServer::IpcServer() = default;
IpcServer::~IpcServer() { stop(); }

bool IpcServer::start (const juce::String& instanceId, Handler handler)
{
    stop();
    auto next = std::make_unique<Impl> (instanceId, std::move (handler), running);
    juce::String ep;
    if (! next->open (ep))
        return false;
    id = instanceId;
    endpoint = ep;
    impl = std::move (next);
    return true;
}

void IpcServer::stop()
{
    if (impl != nullptr)
    {
        impl->shutdown();
        impl.reset();
    }
    running.store (false, std::memory_order_release);
    endpoint.clear();
}
} // namespace splitmix::control
