// A VST3 module that is broken on purpose, for the scan tests (tests/HostTests.cpp): it crashes,
// or with SPLIT_MIX_TEST_HANG it hangs, the moment it is loaded. Never shipped, never installed.
// It is hand-written, with no JUCE and no moduleinfo.json, so a scan has to load it to look inside.

#include <chrono>
#include <cstdlib>
#include <thread>

#if defined(_WIN32)
 #define SPLIT_MIX_EXPORT extern "C" __declspec (dllexport)
#else
 #define SPLIT_MIX_EXPORT extern "C" __attribute__ ((visibility ("default")))
#endif

namespace
{
struct Trap
{
    Trap()
    {
       #if SPLIT_MIX_TEST_HANG
        for (;;)
            std::this_thread::sleep_for (std::chrono::seconds (1));
       #else
        std::abort();
       #endif
    }
};

const Trap trap;
} // namespace

SPLIT_MIX_EXPORT void* GetPluginFactory() { return nullptr; }
SPLIT_MIX_EXPORT bool bundleEntry (void*) { return true; }
SPLIT_MIX_EXPORT bool bundleExit() { return true; }
SPLIT_MIX_EXPORT bool ModuleEntry (void*) { return true; }
SPLIT_MIX_EXPORT bool ModuleExit() { return true; }
SPLIT_MIX_EXPORT bool InitDll() { return true; }
SPLIT_MIX_EXPORT bool ExitDll() { return true; }
