#include "Presets.h"
#include "Parameters.h"
#include "StateReader.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#if JUCE_WINDOWS
 #include <windows.h>
 #include <shobjidl.h>
 #include <objbase.h>
#endif

namespace splitmix
{
namespace
{
namespace id = splitmix::params::id;

std::optional<Presets::Options>& testOptionsStorage()
{
    static std::optional<Presets::Options> o;
    return o;
}

bool isReservedWindowsName (const juce::String& name)
{
    const auto base = name.upToFirstOccurrenceOf (".", false, false).toUpperCase();
    static const char* reserved[] {
        "CON", "PRN", "AUX", "NUL",
        "COM1", "COM2", "COM3", "COM4", "COM5", "COM6", "COM7", "COM8", "COM9",
        "LPT1", "LPT2", "LPT3", "LPT4", "LPT5", "LPT6", "LPT7", "LPT8", "LPT9"
    };
    for (const auto* r : reserved)
        if (base == r)
            return true;
    return false;
}

bool validateParamChildren (const juce::XmlElement& parent, const juce::AudioProcessorValueTreeState& apvts, juce::String& error)
{
    juce::StringArray seen;
    for (auto* child : parent.getChildWithTagNameIterator ("PARAM"))
    {
        const auto paramId = child->getStringAttribute ("id");
        if (paramId.isEmpty())
            continue;
        if (seen.contains (paramId))
        {
            error = "This preset file has duplicate parameters.";
            return false;
        }
        seen.add (paramId);

        auto* p = apvts.getParameter (paramId);
        if (p == nullptr)
            continue;   // unknown parameter from a newer build: ignore safely

        if (! child->hasAttribute ("value"))
        {
            error = "This preset file is missing a value for " + paramId + ".";
            return false;
        }
        double number = 0.0;
        if (! parseStateNumber (child->getStringAttribute ("value"), number))
        {
            error = "This preset file has an unreadable value for " + paramId + ".";
            return false;
        }
        const auto& r = p->getNormalisableRange();
        const double tol = std::max (1.0e-3, (double) (r.end - r.start) * 1.0e-4);
        if (number < (double) r.start - tol || number > (double) r.end + tol)
        {
            error = "This preset file has an out-of-range value for " + paramId + ".";
            return false;
        }
    }
    return true;
}

#if JUCE_WINDOWS
// Refuses permanent deletion on Windows when the Recycle Bin is disabled or unavailable
// (per Microsoft IFileOperation + IFileOperationProgressSink guidance).
class RecycleOnlySink final : public IFileOperationProgressSink
{
public:
    HRESULT STDMETHODCALLTYPE QueryInterface (REFIID riid, void** ppv) override
    {
        if (ppv == nullptr) return E_POINTER;
        if (riid == IID_IUnknown || riid == IID_IFileOperationProgressSink)
        {
            *ppv = static_cast<IFileOperationProgressSink*> (this);
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++refs; }
    ULONG STDMETHODCALLTYPE Release() override { return --refs; }

    HRESULT STDMETHODCALLTYPE StartOperations() override { return S_OK; }
    HRESULT STDMETHODCALLTYPE FinishOperations (HRESULT) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE PreRenameItem (DWORD, IShellItem*, LPCWSTR) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE PostRenameItem (DWORD, IShellItem*, LPCWSTR, HRESULT, IShellItem*) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE PreMoveItem (DWORD, IShellItem*, IShellItem*, LPCWSTR) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE PostMoveItem (DWORD, IShellItem*, IShellItem*, LPCWSTR, HRESULT, IShellItem*) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE PreCopyItem (DWORD, IShellItem*, IShellItem*, LPCWSTR) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE PostCopyItem (DWORD, IShellItem*, IShellItem*, LPCWSTR, HRESULT, IShellItem*) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE PreDeleteItem (DWORD dwFlags, IShellItem*) override
    {
        return (dwFlags & TSF_DELETE_RECYCLE_IF_POSSIBLE) != 0 ? S_OK : HRESULT_FROM_WIN32 (ERROR_CANCELLED);
    }
    HRESULT STDMETHODCALLTYPE PostDeleteItem (DWORD, IShellItem*, HRESULT hrDelete, IShellItem* psiNewlyCreated) override
    {
        if (SUCCEEDED (hrDelete) && psiNewlyCreated != nullptr)
            recycled = true;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE PreNewItem (DWORD, IShellItem*, LPCWSTR) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE PostNewItem (DWORD, IShellItem*, LPCWSTR, LPCWSTR, DWORD, HRESULT, IShellItem*) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE UpdateProgress (UINT, UINT) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE ResetTimer() override { return S_OK; }
    HRESULT STDMETHODCALLTYPE PauseTimer() override { return S_OK; }
    HRESULT STDMETHODCALLTYPE ResumeTimer() override { return S_OK; }

    bool recycled = false;
    ULONG refs = 1;
};
#endif
} // namespace

//==============================================================================
juce::File Presets::defaultFolder()
{
   #if JUCE_MAC
    return juce::File::getSpecialLocation (juce::File::userHomeDirectory)
        .getChildFile ("Library").getChildFile ("Audio").getChildFile ("Presets")
        .getChildFile ("Noise Meld").getChildFile ("Split Mix");
   #else
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
        .getChildFile ("Noise Meld").getChildFile ("Split Mix").getChildFile ("Presets");
   #endif
}

void Presets::useOptionsForTests (Options o) { testOptionsStorage() = std::move (o); }
void Presets::clearTestOptions() { testOptionsStorage().reset(); }

const std::vector<Presets::BuiltIn>& Presets::builtIns()
{
    static const std::vector<BuiltIn> list {
        // 1. Default: matches createLayout() defaults exactly so a fresh instance starts clean.
        { "Default", {} },
        // 2. Warm tweed, small room
        { "Warm tweed, small room", {
            { id::cleanLevel, 55.0f }, { id::ampLevel, 75.0f }, { id::roomLevel, 30.0f },
            { id::ampModel, 0.0f }, { id::ampDrive, 4.0f }, { id::ampTone, -10.0f }, { id::ampCab, 2.0f },
            { id::roomModel, 0.0f }, { id::roomSize, 45.0f }, { id::roomDistance, 8.0f }
        } },
        // 3. Clean with a little air
        { "Clean with a little air", {
            { id::cleanLevel, 85.0f }, { id::ampLevel, 20.0f }, { id::roomLevel, 45.0f },
            { id::ampModel, 1.0f }, { id::ampDrive, -4.0f }, { id::ampTone, 15.0f }, { id::ampCab, 1.0f },
            { id::roomModel, 1.0f }, { id::roomSize, 55.0f }, { id::roomFilter, 35.0f }, { id::roomSendClean, 100.0f }
        } },
        // 4. Big amp, big hall
        { "Big amp, big hall", {
            { id::cleanLevel, 35.0f }, { id::ampLevel, 85.0f }, { id::roomLevel, 65.0f },
            { id::ampModel, 4.0f }, { id::ampDrive, 8.0f }, { id::ampCab, 3.0f },
            { id::roomModel, 4.0f }, { id::roomSize, 75.0f }, { id::roomDistance, 18.0f }
        } },
        // 5. Dry amp only
        { "Dry amp only", {
            { id::cleanLevel, 0.0f }, { id::ampLevel, 100.0f }, { id::roomLevel, 0.0f },
            { id::roomOn, 0.0f }, { id::ampModel, 2.0f }, { id::ampDrive, 6.0f }, { id::ampCab, 2.0f }
        } },
        // 6. Synth through a combo
        { "Synth through a combo", {
            { id::cleanLevel, 60.0f }, { id::ampLevel, 70.0f }, { id::roomLevel, 25.0f },
            { id::ampModel, 3.0f }, { id::ampDrive, 2.0f }, { id::ampCab, 1.0f }, { id::ampStereo, 1.0f },
            { id::roomModel, 0.0f }, { id::roomSize, 40.0f }
        } },
        // 7. Tight bass stack
        { "Tight bass stack", {
            { id::cleanLevel, 75.0f }, { id::ampLevel, 65.0f }, { id::roomLevel, 15.0f },
            { id::ampModel, 5.0f }, { id::ampFilter, 40.0f }, { id::ampDrive, 3.0f }, { id::ampCab, 3.0f },
            { id::roomModel, 0.0f }, { id::roomSize, 30.0f }, { id::roomDistance, 5.0f }
        } },
        // 8. Stairwell echo
        { "Stairwell echo", {
            { id::cleanLevel, 50.0f }, { id::ampLevel, 55.0f }, { id::roomLevel, 75.0f },
            { id::ampModel, 3.0f }, { id::ampDrive, 1.0f }, { id::ampCab, 2.0f },
            { id::roomModel, 5.0f }, { id::roomSize, 70.0f }, { id::roomDistance, 30.0f }, { id::roomStretch, 135.0f }
        } },
        // 9. Dark garage
        { "Dark garage", {
            { id::cleanLevel, 40.0f }, { id::ampLevel, 75.0f }, { id::roomLevel, 55.0f },
            { id::ampModel, 2.0f }, { id::ampDrive, 5.0f }, { id::ampTone, -25.0f }, { id::ampCab, 2.0f },
            { id::roomModel, 3.0f }, { id::roomFilter, -35.0f }, { id::roomSize, 60.0f }, { id::roomStretch, 125.0f }
        } },
        // 10. Wide room, clean feed
        { "Wide room, clean feed", {
            { id::cleanLevel, 65.0f }, { id::ampLevel, 45.0f }, { id::roomLevel, 60.0f },
            { id::cleanWidth, 125.0f }, { id::roomWidth, 135.0f },
            { id::ampModel, 1.0f }, { id::ampCab, 2.0f },
            { id::roomModel, 4.0f }, { id::roomSendClean, 100.0f }, { id::roomSize, 65.0f }, { id::roomDistance, 14.0f }
        } },
    };
    return list;
}

bool Presets::isBuiltInName (const juce::String& name)
{
    for (const auto& b : builtIns())
        if (b.name.equalsIgnoreCase (name))
            return true;
    return false;
}

bool Presets::isValidName (const juce::String& name, juce::String& whyNot)
{
    if (name.isEmpty())
    {
        whyNot = "Type a name first.";
        return false;
    }
    if (name.length() > 64)
    {
        whyNot = "Keep the name to 64 characters or fewer.";
        return false;
    }
    if (name.startsWithChar (' ') || name.endsWithChar (' '))
    {
        whyNot = "A preset name cannot start or end with a space.";
        return false;
    }
    if (name.startsWithChar ('.') || name.endsWithChar ('.'))
    {
        whyNot = "A preset name cannot start or end with a dot.";
        return false;
    }
    for (int i = 0; i < name.length(); ++i)
    {
        const auto c = name[i];
        if (c < 0x20 || c == 0x7f || juce::String ("/\\:*?\"<>|").containsChar (c))
        {
            whyNot = "A preset name cannot use / \\ : * ? \" < > or |.";
            return false;
        }
    }
    if (isReservedWindowsName (name))
    {
        whyNot = "That name is reserved by Windows. Choose another.";
        return false;
    }
    if (isBuiltInName (name))
    {
        whyNot = "That name belongs to a built-in preset. Choose another.";
        return false;
    }
    return true;
}

//==============================================================================
Presets::Presets()
    : Presets (testOptionsStorage().has_value() ? *testOptionsStorage() : Options {})
{
}

Presets::Presets (Options o) : options (std::move (o))
{
    if (options.folder == juce::File())
        options.folder = defaultFolder();
    activeId = builtInId (builtIns().front().name);
    refresh();
}

void Presets::refresh()
{
    userPresets.clear();
    if (! options.folder.isDirectory())
        return;

    const auto found = options.folder.findChildFiles (juce::File::findFiles | juce::File::ignoreHiddenFiles, false, juce::String ("*") + extension);
    for (const auto& f : found)
    {
        const auto fileName = f.getFileName();
        if (fileName.startsWithChar ('.'))
            continue;   // hidden or leftover temp file on Windows
        const auto stem = f.getFileNameWithoutExtension();
        if (stem.isEmpty() || isBuiltInName (stem))
            continue;
        userPresets.push_back ({ userId (stem), stem, f });
    }
    std::sort (userPresets.begin(), userPresets.end(), [] (const UserPreset& a, const UserPreset& b)
    {
        return a.name.compareNatural (b.name) < 0;
    });
}

std::vector<Session::PresetEntry> Presets::list() const
{
    std::vector<Session::PresetEntry> out;
    out.reserve (userPresets.size() + builtIns().size());
    for (const auto& u : userPresets)
    {
        const bool isCur = u.id == activeId;
        const bool ed = isCur ? activeEdited : editedMemory.count (u.id) > 0;
        out.push_back ({ u.id, u.name, true, isCur, ed });
    }
    for (const auto& b : builtIns())
    {
        const auto bid = builtInId (b.name);
        const bool isCur = bid == activeId;
        const bool ed = isCur ? activeEdited : editedMemory.count (bid) > 0;
        out.push_back ({ bid, b.name, false, isCur, ed });
    }
    return out;
}

const Presets::BuiltIn* Presets::findBuiltIn (const juce::String& targetId) const
{
    for (const auto& b : builtIns())
        if (builtInId (b.name) == targetId)
            return &b;
    return nullptr;
}

const Presets::UserPreset* Presets::findUser (const juce::String& targetId) const
{
    for (const auto& u : userPresets)
        if (u.id == targetId)
            return &u;
    return nullptr;
}

juce::String Presets::currentName() const
{
    if (const auto* u = findUser (activeId))
        return u->name;
    if (const auto* b = findBuiltIn (activeId))
        return b->name;
    if (activeId.startsWith ("user:"))
        return activeId.fromFirstOccurrenceOf ("user:", false, false);
    if (activeId.startsWith ("builtin:"))
        return activeId.fromFirstOccurrenceOf ("builtin:", false, false);
    return builtIns().front().name;
}

void Presets::setProjectSelection (const juce::String& presetName, bool edited)
{
    refresh();
    if (presetName.isEmpty())
    {
        activeId = builtInId (builtIns().front().name);
        activeEdited = edited;
        return;
    }
    for (const auto& u : userPresets)
        if (u.name.equalsIgnoreCase (presetName))
        {
            activeId = u.id;
            activeEdited = edited;
            return;
        }
    for (const auto& b : builtIns())
        if (b.name.equalsIgnoreCase (presetName))
        {
            activeId = builtInId (b.name);
            activeEdited = edited;
            return;
        }
    activeId = userId (presetName);
    activeEdited = edited;
}

void Presets::markEdited()
{
    activeEdited = true;
}

void Presets::clearEditedMemory()
{
    editedMemory.clear();
}

bool Presets::nameExistsIgnoringCase (const juce::String& name, const juce::File* ignoreFile) const
{
    if (isBuiltInName (name))
        return true;
    for (const auto& u : userPresets)
    {
        if (ignoreFile != nullptr && u.file == *ignoreFile)
            continue;
        if (u.name.equalsIgnoreCase (name))
            return true;
    }
    return false;
}

juce::String Presets::nextCopyName (const juce::String& baseName) const
{
    // Strip a trailing " <digits>" so "Name 2" becomes "Name 3", matching kit.js.
    auto stem = baseName.trim();
    const auto lastSpace = stem.lastIndexOfChar (' ');
    if (lastSpace > 0)
    {
        const auto tail = stem.substring (lastSpace + 1);
        if (tail.isNotEmpty() && tail.containsOnly ("0123456789"))
            stem = stem.substring (0, lastSpace);
    }
    if (stem.isEmpty())
        stem = "Preset";
    if (stem.length() > 56)
        stem = stem.substring (0, 56).trimEnd();

    for (int n = 2; n < 10000; ++n)
    {
        const auto candidate = stem + " " + juce::String (n);
        juce::String dummy;
        if (isValidName (candidate, dummy) && ! nameExistsIgnoringCase (candidate))
        {
            const auto file = options.folder.getChildFile (candidate + extension);
            if (! file.exists())
                return candidate;
        }
    }
    return stem + " " + juce::String::toHexString (juce::Random::getSystemRandom().nextInt() & 0xffff);
}

//==============================================================================
bool Presets::writeFileAtomically (const juce::File& target, const juce::MemoryBlock& bytes)
{
    const auto parent = target.getParentDirectory();
    if (! parent.isDirectory() && ! parent.createDirectory())
        return false;

    const auto hex = juce::String::toHexString (juce::Random::getSystemRandom().nextInt());
    const auto temp = parent.getNonexistentChildFile ("." + target.getFileName() + "." + hex, ".tmp", false);
    const auto removeTemp = [&] { temp.deleteFile(); };

    {
        juce::FileOutputStream out (temp);
        if (! out.openedOk() || ! out.write (bytes.getData(), bytes.getSize()))
        {
            removeTemp();
            return false;
        }
        out.flush();
        if (out.getStatus().failed())
        {
            removeTemp();
            return false;
        }
    }

    if (temp.getSize() != (juce::int64) bytes.getSize())
    {
        removeTemp();
        return false;   // short write: target untouched
    }

   #if JUCE_WINDOWS
    const auto from = temp.getFullPathName().toWideCharPointer();
    const auto to = target.getFullPathName().toWideCharPointer();
    for (int attempt = 0; attempt < 5; ++attempt)
    {
        if (MoveFileExW (from, to, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0)
            return true;
        juce::Thread::sleep (100);
    }
    removeTemp();
    return false;
   #else
    if (std::rename (temp.getFullPathName().toRawUTF8(), target.getFullPathName().toRawUTF8()) == 0)
        return true;
    removeTemp();
    return false;
   #endif
}

bool Presets::renameFileSafely (const juce::File& src, const juce::File& dst)
{
    if (! src.existsAsFile())
        return false;
    if (dst.exists() && dst.getFileIdentifier() != src.getFileIdentifier())
        return false;

   #if JUCE_WINDOWS
    return MoveFileW (src.getFullPathName().toWideCharPointer(), dst.getFullPathName().toWideCharPointer()) != 0;
   #else
    return std::rename (src.getFullPathName().toRawUTF8(), dst.getFullPathName().toRawUTF8()) == 0;
   #endif
}

bool Presets::trashFileSafely (const juce::File& file, bool permanentDelete)
{
    if (! file.existsAsFile())
        return false;
    if (permanentDelete)
        return file.deleteFile();

   #if JUCE_WINDOWS
    const HRESULT init = CoInitializeEx (nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    const bool uninit = SUCCEEDED (init);
    bool ok = false;
    IFileOperation* op = nullptr;
    if (SUCCEEDED (CoCreateInstance (CLSID_FileOperation, nullptr, CLSCTX_ALL, IID_PPV_ARGS (&op))) && op != nullptr)
    {
        op->SetOperationFlags (FOF_ALLOWUNDO | FOFX_RECYCLEONDELETE | FOF_NOCONFIRMATION | FOF_SILENT | FOF_NOERRORUI);
        IShellItem* item = nullptr;
        if (SUCCEEDED (SHCreateItemFromParsingName (file.getFullPathName().toWideCharPointer(), nullptr, IID_PPV_ARGS (&item))) && item != nullptr)
        {
            RecycleOnlySink sink;
            DWORD cookie = 0;
            if (SUCCEEDED (op->Advise (&sink, &cookie)))
            {
                if (SUCCEEDED (op->DeleteItem (item, nullptr)) && SUCCEEDED (op->PerformOperations()))
                    ok = sink.recycled && ! file.exists();
                op->Unadvise (cookie);
            }
            item->Release();
        }
        op->Release();
    }
    if (uninit)
        CoUninitialize();
    return ok;
   #else
    return file.moveToTrash();
   #endif
}

bool Presets::validatePresetXml (const juce::XmlElement& xml, const juce::AudioProcessorValueTreeState& apvts, juce::String& error)
{
    if (! xml.hasTagName ("SplitMixPreset"))
    {
        error = "That file is not a Split Mix preset.";
        return false;
    }
    const auto verText = xml.getStringAttribute ("presetVersion");
    if (verText.isEmpty() || ! verText.containsOnly ("0123456789"))
    {
        error = "That preset file is damaged.";
        return false;
    }
    const auto ver = verText.getIntValue();
    if (ver <= 0)
    {
        error = "That preset file is damaged.";
        return false;
    }
    if (ver > presetFormatVersion)
    {
        error = "Saved by a newer version of Split Mix.";
        return false;
    }
    if (! validateParamChildren (xml, apvts, error))
        return false;
    if (auto* side = xml.getChildByName ("SIDE"))
        if (! validateParamChildren (*side, apvts, error))
            return false;
    return true;
}

//==============================================================================
bool Presets::load (const juce::String& targetId, const CaptureFn& captureCurrent,
                    const ApplyPayloadFn& applyPayload, const ApplyBuiltInFn& applyBuiltIn, juce::String& outMessage)
{
    refresh();
    if (targetId == activeId)
        return true;

    if (activeEdited && activeId.isNotEmpty())
        editedMemory[activeId] = captureCurrent();

    // If the user previously edited this preset during this project session, bring those edits back
    // and drop the stored copy (live state now owns those edits and will re-snapshot if stepped away again).
    if (const auto it = editedMemory.find (targetId); it != editedMemory.end())
    {
        const auto savedEdits = it->second;
        editedMemory.erase (it);
        juce::String err;
        if (applyPayload (savedEdits, err))
        {
            activeId = targetId;
            activeEdited = true;
            return true;
        }
    }

    if (const auto* u = findUser (targetId))
    {
        if (! u->file.existsAsFile())
        {
            outMessage = "Could not find \"" + u->name + "\".";
            return false;
        }
        if (u->file.getSize() > (juce::int64) (128u * 1024u * 1024u))
        {
            outMessage = "\"" + u->name + "\" is too big to load.";
            return false;
        }
        juce::MemoryBlock bytes;
        if (! u->file.loadFileAsData (bytes))
        {
            outMessage = "Could not open \"" + u->name + "\".";
            return false;
        }
        juce::String err;
        if (! applyPayload (bytes, err))
        {
            outMessage = err.isNotEmpty() ? err : "Could not load \"" + u->name + "\".";
            return false;
        }
        activeId = u->id;
        activeEdited = false;
        return true;
    }

    if (const auto* b = findBuiltIn (targetId))
    {
        applyBuiltIn (*b);
        activeId = builtInId (b->name);
        activeEdited = false;
        return true;
    }

    outMessage = "Preset not found.";
    return false;
}

bool Presets::step (int delta, const CaptureFn& captureCurrent,
                    const ApplyPayloadFn& applyPayload, const ApplyBuiltInFn& applyBuiltIn, juce::String& outMessage)
{
    refresh();
    const auto all = list();
    if (all.empty())
        return false;
    int idx = 0;
    for (int i = 0; i < (int) all.size(); ++i)
        if (all[(size_t) i].id == activeId)
        {
            idx = i;
            break;
        }
    const int n = (int) all.size();
    const int next = ((idx + delta) % n + n) % n;
    return load (all[(size_t) next].id, captureCurrent, applyPayload, applyBuiltIn, outMessage);
}

juce::String Presets::save (const CaptureFn& captureCurrent)
{
    refresh();
    if (const auto* u = findUser (activeId))
    {
        const auto bytes = captureCurrent();
        if (! writeFileAtomically (u->file, bytes))
            return "Could not save \"" + u->name + "\".";
        editedMemory.erase (u->id);
        activeEdited = false;
        return "Saved \"" + u->name + "\".";
    }
    // Saving a built-in preset (or a missing user preset) saves a new user copy.
    return saveAsNew (captureCurrent);
}

juce::String Presets::saveAsNew (const CaptureFn& captureCurrent)
{
    refresh();
    const auto name = nextCopyName (currentName());
    const auto target = options.folder.getChildFile (name + extension);
    if (target.exists())
        return "A preset named \"" + name + "\" already exists.";

    const auto bytes = captureCurrent();
    if (! writeFileAtomically (target, bytes))
        return "Could not save \"" + name + "\".";

    editedMemory.erase (activeId);
    refresh();
    activeId = userId (name);
    activeEdited = false;
    return "Saved as \"" + name + "\". Rename it in the preset list.";
}

juce::String Presets::rename (const juce::String& targetId, const juce::String& newName)
{
    refresh();
    const auto* u = findUser (targetId);
    if (u == nullptr)
        return "Only your own presets can be renamed.";

    const auto oldName = u->name;
    const auto oldFile = u->file;
    if (newName == oldName)
        return {};

    juce::String whyNot;
    if (! isValidName (newName, whyNot))
        return whyNot;

    if (nameExistsIgnoringCase (newName, &oldFile))
        return "A preset named \"" + newName + "\" already exists.";

    const auto dst = options.folder.getChildFile (newName + extension);
    if (! renameFileSafely (oldFile, dst))
        return "Could not rename \"" + oldName + "\".";

    const auto newId = userId (newName);
    if (const auto it = editedMemory.find (targetId); it != editedMemory.end())
    {
        auto saved = std::move (it->second);
        editedMemory.erase (it);
        editedMemory[newId] = std::move (saved);
    }
    if (activeId == targetId)
        activeId = newId;

    refresh();
    return {};
}

bool Presets::remove (const juce::String& targetId, juce::String& outMessage)
{
    refresh();
    const auto* u = findUser (targetId);
    if (u == nullptr)
    {
        outMessage = "Only your own presets can be deleted.";
        return false;
    }

    DeletedBackup backup;
    backup.name = u->name;
    backup.file = u->file;
    if (! u->file.loadFileAsData (backup.bytes))
    {
        outMessage = "Could not read \"" + u->name + "\" before deleting.";
        return false;
    }
    backup.wasActiveEdited = (activeId == targetId && activeEdited);
    if (const auto it = editedMemory.find (targetId); it != editedMemory.end())
    {
        backup.hadEdited = true;
        backup.editedBytes = it->second;
    }

    if (! trashFileSafely (u->file, options.permanentDelete))
    {
        outMessage = "Could not move \"" + u->name + "\" to the Trash.";
        return false;
    }

    editedMemory.erase (targetId);
    lastDeleted = std::move (backup);
    if (activeId == targetId)
        activeEdited = true;   // sound stays as it is; file is gone

    refresh();
    outMessage = "Deleted \"" + lastDeleted->name + "\". Tap here to bring it back.";
    return true;
}

bool Presets::undoRemove (const ApplyPayloadFn& applyPayload)
{
    juce::ignoreUnused (applyPayload);
    if (! lastDeleted.has_value())
        return false;
    const auto backup = std::move (*lastDeleted);
    lastDeleted.reset();

    if (backup.file.exists() || ! writeFileAtomically (backup.file, backup.bytes))
        return false;

    const auto restoredId = userId (backup.name);
    if (backup.hadEdited)
        editedMemory[restoredId] = backup.editedBytes;
    refresh();
    if (activeId == restoredId)
        activeEdited = backup.wasActiveEdited || backup.hadEdited;
    return true;
}

void Presets::revealFolder() const
{
    if (! options.folder.isDirectory())
        options.folder.createDirectory();
    options.folder.revealToUser();
}
} // namespace splitmix
