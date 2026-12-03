#include "Midi.h"
#include "Parameters.h"
#include "Presets.h"

#include <optional>

namespace splitmix
{
namespace
{
namespace id = splitmix::params::id;

constexpr juce::uint32 midiGestureEndMs = 300;
constexpr juce::uint32 midiLearnHintMs = 5000;
constexpr juce::uint32 midiFilePollMs = 1000;

std::optional<juce::File>& testMidiFileStorage()
{
    static std::optional<juce::File> f;
    return f;
}
} // namespace

namespace midi
{
const std::array<ControlSpec, numControls>& controls() noexcept
{
    static const std::array<ControlSpec, numControls> list {{
        { id::cleanLevel,   "Clean level",   Kind::continuous },
        { id::ampLevel,     "Amp level",     Kind::continuous },
        { id::roomLevel,    "Room level",    Kind::continuous },
        { id::cleanPan,     "Clean pan",     Kind::continuous },
        { id::ampPan,       "Amp pan",       Kind::continuous },
        { id::roomPan,      "Room pan",      Kind::continuous },
        { id::cleanWidth,   "Clean width",   Kind::continuous },
        { id::ampWidth,     "Amp width",     Kind::continuous },
        { id::roomWidth,    "Room width",    Kind::continuous },
        { id::input,        "Input",         Kind::continuous },
        { id::output,       "Output",        Kind::continuous },
        { id::ampFilter,    "Amp filter",    Kind::continuous },
        { id::ampDrive,     "Amp drive",     Kind::continuous },
        { id::ampTone,      "Amp tone",      Kind::continuous },
        { id::roomFilter,   "Room filter",   Kind::continuous },
        { id::roomSize,     "Room size",     Kind::continuous },
        { id::roomDistance, "Room distance", Kind::continuous },
        { id::roomStretch,  "Room stretch",  Kind::continuous },
        { id::cleanMute,    "Clean mute",    Kind::toggle },
        { id::ampMute,      "Amp mute",      Kind::toggle },
        { id::roomMute,     "Room mute",     Kind::toggle },
        { id::cleanSolo,    "Clean solo",    Kind::toggle },
        { id::ampSolo,      "Amp solo",      Kind::toggle },
        { id::roomSolo,     "Room solo",     Kind::toggle },
        { id::ampCab,       "Cabinet",       Kind::stepCab },
    }};
    return list;
}

int indexForParam (const juce::String& paramId) noexcept
{
    const auto& list = controls();
    for (int i = 0; i < numControls; ++i)
        if (paramId == list[(size_t) i].paramId)
            return i;
    return -1;
}
} // namespace midi

//==============================================================================
juce::String MidiMap::Link::label() const
{
    if (! linked)
        return {};
    auto text = isNote ? ("Note " + juce::MidiMessage::getMidiNoteName (number, true, true, 3))
                       : ("CC " + juce::String (number));
    if (channel > 1)
        text << ", ch " << channel;
    return text;
}

juce::File MidiMap::defaultFile()
{
    auto base = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
   #if JUCE_MAC
    base = base.getChildFile ("Application Support");
   #endif
    return base.getChildFile ("Noise Meld").getChildFile ("Split Mix MIDI.xml");
}

void MidiMap::useFileForTests (juce::File f) { testMidiFileStorage() = std::move (f); }
void MidiMap::clearTestFile() { testMidiFileStorage().reset(); }

MidiMap::MidiMap()
    : MidiMap (testMidiFileStorage().has_value() ? *testMidiFileStorage() : defaultFile())
{
}

MidiMap::MidiMap (juce::File f) : file (std::move (f))
{
    for (auto& row : ccTarget)
        for (auto& cell : row)
            cell.store (-1, std::memory_order_relaxed);
    for (auto& row : noteTarget)
        for (auto& cell : row)
            cell.store (-1, std::memory_order_relaxed);
    loadFromDisk();
}

void MidiMap::rebuildTables()
{
    for (auto& row : ccTarget)
        for (auto& cell : row)
            cell.store (-1, std::memory_order_relaxed);
    for (auto& row : noteTarget)
        for (auto& cell : row)
            cell.store (-1, std::memory_order_relaxed);

    for (int i = 0; i < midi::numControls; ++i)
    {
        const auto& l = links[(size_t) i];
        if (! l.linked)
            continue;
        const int ch = juce::jlimit (1, 16, l.channel) - 1;
        if (l.isNote && juce::isPositiveAndBelow (l.number, 128))
            noteTarget[(size_t) ch][(size_t) l.number].store (i, std::memory_order_relaxed);
        else if (! l.isNote && juce::isPositiveAndBelow (l.number, 120))
            ccTarget[(size_t) ch][(size_t) l.number].store (i, std::memory_order_relaxed);
    }
    revision.fetch_add (1, std::memory_order_relaxed);
}

void MidiMap::loadFromDisk()
{
    juce::InterProcessLock fileLock ("SplitMixMidiMap");
    fileLock.enter (2000);
    const juce::ScopedLock sl (lock);
    links = {};
    if (file.existsAsFile())
    {
        lastMtime = file.getLastModificationTime();
        if (auto xml = juce::parseXML (file); xml != nullptr && xml->hasTagName ("SplitMixMidi"))
        {
            for (auto* child : xml->getChildWithTagNameIterator ("LINK"))
            {
                const int idx = midi::indexForParam (child->getStringAttribute ("param"));
                if (idx < 0)
                    continue;
                const bool isNote = child->getStringAttribute ("kind") == "note";
                const int ch = juce::jlimit (1, 16, child->getIntAttribute ("channel", 1));
                const int num = child->getIntAttribute ("number", -1);
                if (isNote && (midi::controls()[(size_t) idx].kind == midi::Kind::continuous || ! juce::isPositiveAndBelow (num, 128)))
                    continue;
                if (! isNote && ! juce::isPositiveAndBelow (num, 120))
                    continue;
                links[(size_t) idx] = { true, isNote, ch, num };
            }
        }
    }
    rebuildTables();
}

void MidiMap::saveToDisk()
{
    juce::XmlElement root ("SplitMixMidi");
    root.setAttribute ("version", 1);
    const auto& specs = midi::controls();
    for (int i = 0; i < midi::numControls; ++i)
    {
        const auto& l = links[(size_t) i];
        if (! l.linked)
            continue;
        auto* e = root.createNewChildElement ("LINK");
        e->setAttribute ("param", specs[(size_t) i].paramId);
        e->setAttribute ("kind", l.isNote ? "note" : "cc");
        e->setAttribute ("channel", l.channel);
        e->setAttribute ("number", l.number);
    }

    const auto text = root.toString();
    juce::MemoryBlock bytes (text.toRawUTF8(), text.getNumBytesAsUTF8());

    juce::InterProcessLock fileLock ("SplitMixMidiMap");
    fileLock.enter (2000);
    if (Presets::writeFileAtomically (file, bytes))
        lastMtime = file.getLastModificationTime();
}

void MidiMap::reloadIfChanged (bool force)
{
    const auto now = juce::Time::getMillisecondCounter();
    if (! force && now - lastPollMs < midiFilePollMs)
        return;
    lastPollMs = now;

    if (! file.existsAsFile())
    {
        if (lastMtime != juce::Time())
        {
            lastMtime = {};
            loadFromDisk();
        }
        return;
    }
    const auto mtime = file.getLastModificationTime();
    if (force || mtime != lastMtime)
        loadFromDisk();
}

void MidiMap::setLink (int controlIndex, Link link)
{
    if (! juce::isPositiveAndBelow (controlIndex, midi::numControls))
        return;
    link.linked = true;
    link.channel = juce::jlimit (1, 16, link.channel);
    if (link.isNote && midi::controls()[(size_t) controlIndex].kind == midi::Kind::continuous)
        return;

    const juce::ScopedLock sl (lock);
    // One message, one control: clear any other control using this exact message.
    for (int i = 0; i < midi::numControls; ++i)
        if (links[(size_t) i].linked && links[(size_t) i].isNote == link.isNote
            && links[(size_t) i].channel == link.channel && links[(size_t) i].number == link.number)
            links[(size_t) i] = {};

    links[(size_t) controlIndex] = link;
    rebuildTables();
    saveToDisk();
}

void MidiMap::clearLink (int controlIndex)
{
    if (! juce::isPositiveAndBelow (controlIndex, midi::numControls))
        return;
    const juce::ScopedLock sl (lock);
    if (! links[(size_t) controlIndex].linked)
        return;
    links[(size_t) controlIndex] = {};
    rebuildTables();
    saveToDisk();
}

void MidiMap::clearAll()
{
    const juce::ScopedLock sl (lock);
    links = {};
    rebuildTables();
    saveToDisk();
}

MidiMap::Link MidiMap::getLink (int controlIndex) const
{
    if (! juce::isPositiveAndBelow (controlIndex, midi::numControls))
        return {};
    const juce::ScopedLock sl (lock);
    return links[(size_t) controlIndex];
}

std::vector<Session::MidiLinkInfo> MidiMap::listLinks() const
{
    const juce::ScopedLock sl (lock);
    const auto& specs = midi::controls();
    std::vector<Session::MidiLinkInfo> out;
    for (int i = 0; i < midi::numControls; ++i)
        if (links[(size_t) i].linked)
            out.push_back ({ specs[(size_t) i].paramId, specs[(size_t) i].label, links[(size_t) i].label() });
    return out;
}

//==============================================================================
MidiRouter::MidiRouter()
{
    for (int i = 0; i < midi::numControls; ++i)
    {
        pendingValue[(size_t) i].store (0.0f, std::memory_order_relaxed);
        pendingSeq[(size_t) i].store (0, std::memory_order_relaxed);
        pendingPresses[(size_t) i].store (0, std::memory_order_relaxed);
    }
}

void MidiRouter::processMidi (const juce::MidiBuffer& midi, const MidiMap& map) noexcept
{
    const auto& specs = midi::controls();
    const int learnCtrl = learningControl.load (std::memory_order_relaxed);

    for (const auto meta : midi)
    {
        const auto msg = meta.getMessage();
        const int ch0 = msg.getChannel() - 1;
        if (ch0 < 0 || ch0 >= 16)
            continue;

        if (msg.isController())
        {
            const int cc = msg.getControllerNumber();
            if (cc < 0 || cc >= 120)
                continue;   // ignore channel mode messages (120..127, e.g. All Notes Off)

            const auto val = (juce::uint8) juce::jlimit (0, 127, msg.getControllerValue());
            const bool rising = prevCc[(size_t) ch0][(size_t) cc] < 64 && val >= 64;
            prevCc[(size_t) ch0][(size_t) cc] = val;

            if (learnCtrl >= 0 && learnCtrl < midi::numControls)
            {
                const bool ok = specs[(size_t) learnCtrl].kind == midi::Kind::continuous || rising;
                if (ok && ! learnedReady.load (std::memory_order_relaxed))
                {
                    learnedIsNote.store (false, std::memory_order_relaxed);
                    learnedChannel.store (ch0 + 1, std::memory_order_relaxed);
                    learnedNumber.store (cc, std::memory_order_relaxed);
                    learnedReady.store (true, std::memory_order_release);
                }
                continue;
            }

            const int ctrl = map.lookupCc (ch0, cc);
            if (ctrl < 0 || ctrl >= midi::numControls)
                continue;

            if (specs[(size_t) ctrl].kind == midi::Kind::continuous)
            {
                pendingValue[(size_t) ctrl].store ((float) val / 127.0f, std::memory_order_relaxed);
                pendingSeq[(size_t) ctrl].fetch_add (1, std::memory_order_release);
            }
            else if (rising)
            {
                pendingPresses[(size_t) ctrl].fetch_add (1, std::memory_order_release);
            }
        }
        else if (msg.isNoteOn (false))   // velocity 0 is Note Off, never a button press
        {
            const int note = msg.getNoteNumber();
            if (note < 0 || note >= 128)
                continue;

            if (learnCtrl >= 0 && learnCtrl < midi::numControls)
            {
                // Continuous controls only learn CC so synth notes on the track never hijack Learn.
                if (specs[(size_t) learnCtrl].kind != midi::Kind::continuous
                    && ! learnedReady.load (std::memory_order_relaxed))
                {
                    learnedIsNote.store (true, std::memory_order_relaxed);
                    learnedChannel.store (ch0 + 1, std::memory_order_relaxed);
                    learnedNumber.store (note, std::memory_order_relaxed);
                    learnedReady.store (true, std::memory_order_release);
                }
                continue;
            }

            const int ctrl = map.lookupNote (ch0, note);
            if (ctrl >= 0 && ctrl < midi::numControls && specs[(size_t) ctrl].kind != midi::Kind::continuous)
                pendingPresses[(size_t) ctrl].fetch_add (1, std::memory_order_release);
        }
    }
}

bool MidiRouter::tick (juce::AudioProcessorValueTreeState& apvts, MidiMap& map)
{
    bool changed = false;
    map.reloadIfChanged (false);
    if (const int rev = map.getRevision(); rev != seenMapRevision)
    {
        seenMapRevision = rev;
        changed = true;
    }

    const auto now = juce::Time::getMillisecondCounter();

    // Complete Learn if a matching message arrived on the audio thread.
    if (learnedReady.exchange (false, std::memory_order_acquire))
    {
        const int ctrl = learningControl.exchange (-1, std::memory_order_relaxed);
        if (juce::isPositiveAndBelow (ctrl, midi::numControls))
        {
            MidiMap::Link l;
            l.linked = true;
            l.isNote = learnedIsNote.load (std::memory_order_relaxed);
            l.channel = learnedChannel.load (std::memory_order_relaxed);
            l.number = learnedNumber.load (std::memory_order_relaxed);
            map.setLink (ctrl, l);
            seenMapRevision = map.getRevision();
            changed = true;
        }
    }

    const auto& specs = midi::controls();
    for (int i = 0; i < midi::numControls; ++i)
    {
        const auto idx = (size_t) i;
        auto* p = apvts.getParameter (specs[idx].paramId);
        if (p == nullptr)
            continue;

        if (specs[idx].kind == midi::Kind::continuous)
        {
            const auto seq = pendingSeq[idx].load (std::memory_order_acquire);
            if (seq != appliedSeq[idx])
            {
                appliedSeq[idx] = seq;
                const auto v = juce::jlimit (0.0f, 1.0f, pendingValue[idx].load (std::memory_order_relaxed));
                if (! inGesture[idx])
                {
                    p->beginChangeGesture();
                    inGesture[idx] = true;
                }
                p->setValueNotifyingHost (v);
                lastMovedAt[idx] = now;
            }
            else if (inGesture[idx] && now - lastMovedAt[idx] > midiGestureEndMs)
            {
                p->endChangeGesture();
                inGesture[idx] = false;
            }
        }
        else
        {
            const int presses = pendingPresses[idx].exchange (0, std::memory_order_acquire);
            if (presses <= 0)
                continue;
            if (specs[idx].kind == midi::Kind::toggle)
            {
                if ((presses & 1) != 0)
                {
                    p->beginChangeGesture();
                    p->setValueNotifyingHost (p->getValue() >= 0.5f ? 0.0f : 1.0f);
                    p->endChangeGesture();
                }
            }
            else if (specs[idx].kind == midi::Kind::stepCab)
            {
                const int cur = juce::roundToInt (p->convertFrom0to1 (p->getValue()));
                const int next = (cur >= 4 ? 0 : (cur + presses) % 4);
                p->beginChangeGesture();
                p->setValueNotifyingHost (p->convertTo0to1 ((float) next));
                p->endChangeGesture();
            }
        }
    }

    return changed;
}

void MidiRouter::endAllGestures (juce::AudioProcessorValueTreeState& apvts)
{
    const auto& specs = midi::controls();
    for (int i = 0; i < midi::numControls; ++i)
    {
        if (inGesture[(size_t) i])
        {
            if (auto* p = apvts.getParameter (specs[(size_t) i].paramId))
                p->endChangeGesture();
            inGesture[(size_t) i] = false;
        }
    }
}

void MidiRouter::startLearn (const juce::String& paramId, MidiMap& map)
{
    map.reloadIfChanged (true);
    const int idx = midi::indexForParam (paramId);
    if (idx < 0)
        return;
    learnedReady.store (false, std::memory_order_relaxed);
    learnStartedAt = juce::Time::getMillisecondCounter();
    learningControl.store (idx, std::memory_order_release);
}

void MidiRouter::cancelLearn()
{
    learningControl.store (-1, std::memory_order_relaxed);
    learnedReady.store (false, std::memory_order_relaxed);
}

juce::String MidiRouter::getLearningParam() const
{
    const int idx = learningControl.load (std::memory_order_relaxed);
    return juce::isPositiveAndBelow (idx, midi::numControls) ? juce::String (midi::controls()[(size_t) idx].paramId) : juce::String();
}

bool MidiRouter::isLearnHintDue() const
{
    return learningControl.load (std::memory_order_relaxed) >= 0
        && (juce::Time::getMillisecondCounter() - learnStartedAt >= midiLearnHintMs);
}
} // namespace splitmix
