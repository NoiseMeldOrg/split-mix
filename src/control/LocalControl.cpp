#include "LocalControl.h"

#include "../Parameters.h"
#include "../PluginProcessor.h"
#include "../ui/LocalSettings.h"

#include <cmath>
#include <cstdlib>

namespace splitmix::control
{
namespace
{
juce::var makeOk (juce::DynamicObject::Ptr obj)
{
    obj->setProperty ("ok", true);
    return juce::var (obj.get());
}

juce::var makeError (const juce::String& msg)
{
    juce::DynamicObject::Ptr obj = new juce::DynamicObject();
    obj->setProperty ("ok", false);
    obj->setProperty ("error", msg);
    return juce::var (obj.get());
}

double linearToDb (float lin) noexcept
{
    if (lin <= 1.0e-6f)
        return -120.0;
    return 20.0 * std::log10 ((double) lin);
}

juce::String wrapperTypeName (juce::AudioProcessor::WrapperType w)
{
    if (w == juce::AudioProcessor::wrapperType_VST3)       return "VST3";
    if (w == juce::AudioProcessor::wrapperType_AudioUnit)  return "AU";
    if (w == juce::AudioProcessor::wrapperType_LV2)        return "LV2";
    if (w == juce::AudioProcessor::wrapperType_Standalone) return "Standalone";
    return "CLAP/Other";
}

juce::String slotSourceName (splitmix::Source s)
{
    switch (s)
    {
        case splitmix::Source::builtIn: return "builtIn";
        case splitmix::Source::plugin:  return "plugin";
        case splitmix::Source::file:    return "file";
        case splitmix::Source::nothing: return "empty";
    }
    return "builtIn";
}

juce::String slotStatusName (splitmix::host::Slots::Status s)
{
    switch (s)
    {
        case splitmix::host::Slots::Status::playing: return "playing";
        case splitmix::host::Slots::Status::loading: return "loading";
        case splitmix::host::Slots::Status::empty:   return "empty";
        case splitmix::host::Slots::Status::missing: return "missing";
        case splitmix::host::Slots::Status::failed:  return "failed";
    }
    return "playing";
}

int parseLayerArg (const juce::String& s)
{
    const auto l = s.trim().toLowerCase();
    if (l == "amp" || l == "1") return splitmix::amp;
    if (l == "room" || l == "2") return splitmix::room;
    return -1;
}

bool parseOptionalSideArg (const juce::var& req, int defaultSide, int& outSide, juce::String& outError)
{
    outSide = defaultSide;
    if (! req.hasProperty ("side") || req.getProperty ("side", {}).isVoid())
        return true;
    const auto s = req.getProperty ("side", {}).toString().trim().toUpperCase();
    if (s.isEmpty())
        return true;
    if (s == "A" || s == "0") { outSide = 0; return true; }
    if (s == "B" || s == "1") { outSide = 1; return true; }
    outError = "Side must be A or B (got '" + s + "')";
    return false;
}

bool parseStrictNumber (const juce::String& text, double& outVal)
{
    const auto utf8 = text.trim().toStdString();
    if (utf8.empty())
        return false;
    char* endPtr = nullptr;
    const double v = std::strtod (utf8.c_str(), &endPtr);
    if (endPtr == nullptr || *endPtr != '\0' || ! std::isfinite (v))
        return false;
    outVal = v;
    return true;
}

int visibleChoiceLimit (const juce::String& pid)
{
    if (pid == splitmix::params::id::ampModel)  return splitmix::params::numBuiltInAmps;
    if (pid == splitmix::params::id::roomModel) return splitmix::params::numBuiltInRooms;
    if (pid == splitmix::params::id::ampCab)    return splitmix::params::numCabChoices;
    return -1;
}

juce::var serializeSlotInfo (const SplitMixProcessor& proc, int layer)
{
    const auto info = proc.getSlotInfo (layer);
    juce::String displayName = info.name;
    if (info.source == splitmix::Source::builtIn)
    {
        const auto pid = layer == splitmix::amp ? splitmix::params::id::ampModel : splitmix::params::id::roomModel;
        if (auto* p = const_cast<SplitMixProcessor&> (proc).getState().getParameter (pid))
            displayName = p->getText (p->getValue(), 64);
    }

    juce::DynamicObject::Ptr o = new juce::DynamicObject();
    o->setProperty ("kind", slotSourceName (info.source));
    o->setProperty ("status", slotStatusName (info.status));
    o->setProperty ("name", displayName);
    if (info.maker.isNotEmpty())
        o->setProperty ("maker", info.maker);
    if (info.problem.isNotEmpty())
        o->setProperty ("problem", info.problem);
    o->setProperty ("latencyMs", info.latencyMs);
    o->setProperty ("windowOpen", info.windowOpen);
    o->setProperty ("loadingFile", info.loadingFile);
    return juce::var (o.get());
}

juce::var serializeParam (juce::RangedAudioParameter& p)
{
    const float norm = p.getValue();
    const float real = p.convertFrom0to1 (norm);
    const auto& range = p.getNormalisableRange();

    juce::DynamicObject::Ptr o = new juce::DynamicObject();
    o->setProperty ("id", p.paramID);
    o->setProperty ("name", p.getName (64));
    o->setProperty ("value", (double) real);
    o->setProperty ("normalized", (double) norm);
    o->setProperty ("text", p.getText (norm, 64));
    o->setProperty ("min", (double) range.start);
    o->setProperty ("max", (double) range.end);

    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (&p))
    {
        const int lim = visibleChoiceLimit (p.paramID);
        const int count = lim > 0 ? juce::jmin (lim, choice->choices.size()) : choice->choices.size();
        juce::Array<juce::var> arr;
        for (int i = 0; i < count; ++i)
            arr.add (choice->choices[i]);
        o->setProperty ("choices", arr);
    }
    return juce::var (o.get());
}

bool resolveParamValue (juce::RangedAudioParameter& p, const juce::var& val, bool normalized,
                        float& outNorm, juce::String& outError)
{
    if (normalized)
    {
        double num = 0.0;
        if (val.isDouble() || val.isInt() || val.isInt64())
            num = (double) val;
        else if (! val.isString() || ! parseStrictNumber (val.toString(), num))
        {
            outError = "Normalized value must be numeric for " + p.paramID;
            return false;
        }
        outNorm = juce::jlimit (0.0f, 1.0f, (float) num);
        return true;
    }

    if (dynamic_cast<juce::AudioParameterBool*> (&p) != nullptr)
    {
        if (val.isBool())
        {
            outNorm = (bool) val ? 1.0f : 0.0f;
            return true;
        }
        if (val.isDouble() || val.isInt() || val.isInt64())
        {
            outNorm = (double) val >= 0.5 ? 1.0f : 0.0f;
            return true;
        }
        if (val.isString())
        {
            const auto s = val.toString().trim().toLowerCase();
            if (s == "on" || s == "true" || s == "1" || s == "yes")  { outNorm = 1.0f; return true; }
            if (s == "off" || s == "false" || s == "0" || s == "no") { outNorm = 0.0f; return true; }
        }
        outError = "Invalid boolean value for " + p.paramID;
        return false;
    }

    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (&p))
    {
        const int lim = visibleChoiceLimit (p.paramID);
        const int count = lim > 0 ? juce::jmin (lim, choice->choices.size()) : choice->choices.size();
        if (val.isInt() || val.isInt64() || val.isDouble())
        {
            const int idx = juce::roundToInt ((double) val);
            if (! juce::isPositiveAndBelow (idx, count))
            {
                outError = "Choice index out of range for " + p.paramID;
                return false;
            }
            outNorm = p.convertTo0to1 ((float) idx);
            return true;
        }
        if (! val.isString())
        {
            outError = "Expected choice name or index for " + p.paramID;
            return false;
        }
        const auto s = val.toString().trim();
        if (s.containsOnly ("0123456789"))
        {
            const int idx = s.getIntValue();
            if (juce::isPositiveAndBelow (idx, count))
            {
                outNorm = p.convertTo0to1 ((float) idx);
                return true;
            }
        }
        for (int i = 0; i < count; ++i)
        {
            if (choice->choices[i].equalsIgnoreCase (s))
            {
                outNorm = p.convertTo0to1 ((float) i);
                return true;
            }
        }
        outError = "Unknown choice '" + s + "' for " + p.paramID;
        return false;
    }

    // Continuous float/int parameter: accept strict real number (or strictly numeric string).
    double real = 0.0;
    if (val.isDouble() || val.isInt() || val.isInt64())
        real = (double) val;
    else if (! val.isString() || ! parseStrictNumber (val.toString(), real))
    {
        outError = "Expected numeric value for " + p.paramID;
        return false;
    }
    outNorm = juce::jlimit (0.0f, 1.0f, p.convertTo0to1 ((float) real));
    return true;
}
} // namespace

bool LocalControl::readEnabledSetting()
{
    const auto env = juce::SystemStats::getEnvironmentVariable ("SPLIT_MIX_LOCAL_CONTROL", {}).trim().toLowerCase();
    if (env == "1" || env == "true" || env == "yes" || env == "on")
        return true;
    if (env == "0" || env == "false" || env == "no" || env == "off")
        return false;

    const auto f = splitmix::ui::LocalSettings::defaultFile();
    if (! f.existsAsFile())
        return false;
    // Quick XML read without opening a PropertiesFile writer lock.
    if (auto xml = juce::XmlDocument::parse (f))
    {
        for (auto* child : xml->getChildWithTagNameIterator ("VALUE"))
        {
            if (child->getStringAttribute ("name") == "localControl")
                return child->getIntAttribute ("val", 0) != 0 || child->getStringAttribute ("val").equalsIgnoreCase ("true");
        }
    }
    return false;
}

LocalControl::LocalControl (SplitMixProcessor& processor)
    : proc (processor),
      instanceId (makeInstanceId())
{
    refreshEnabled (true);
}

LocalControl::~LocalControl()
{
    stopServer();
}

void LocalControl::stopServer()
{
    auto activeGate = gate;
    if (activeGate != nullptr)
    {
        {
            const std::lock_guard<std::mutex> lock (activeGate->mu);
            activeGate->shuttingDown = true;
        }
        activeGate->cv.notify_all();
    }

    server.stop();

    // If destroyed off the message thread while a callAsync dispatch is mid-flight, wait for it
    // to finish before returning so `this` and `proc` can never be destroyed mid-dispatch.
    if (activeGate != nullptr)
    {
        std::unique_lock<std::mutex> lock (activeGate->mu);
        activeGate->cv.wait (lock, [&] { return activeGate->inDispatch == 0; });
    }
}

void LocalControl::refreshEnabled (bool force)
{
    const auto env = juce::SystemStats::getEnvironmentVariable ("SPLIT_MIX_LOCAL_CONTROL", {}).trim();
    bool want = false;
    if (env.isNotEmpty())
    {
        want = readEnabledSetting();
    }
    else
    {
        const auto f = splitmix::ui::LocalSettings::defaultFile();
        const auto mtime = f.existsAsFile() ? f.getLastModificationTime().toMilliseconds() : 0;
        if (force || mtime != lastSettingsMtime)
        {
            lastSettingsMtime = mtime;
            cachedSettingsEnabled = readEnabledSetting();
        }
        want = cachedSettingsEnabled;
    }

    if (want && ! server.isRunning())
    {
        gate = std::make_shared<DispatchGate>();
        auto sessionGate = gate;
        server.start (instanceId, [this, sessionGate] (const juce::String& line)
        {
            return handleRawRequest (sessionGate, line);
        });
    }
    else if (! want && server.isRunning())
    {
        stopServer();
    }
}

void LocalControl::tick()
{
    const auto now = juce::Time::getMillisecondCounter();
    if (now - lastPollMs < 1000)
        return;
    lastPollMs = now;
    refreshEnabled (false);
}

juce::String LocalControl::handleRawRequest (const std::shared_ptr<DispatchGate>& activeGate,
                                             const juce::String& requestLine)
{
    const auto req = juce::JSON::parse (requestLine);
    if (! req.isObject())
        return juce::JSON::toString (makeError ("Invalid JSON request"), true);

    auto g = activeGate;
    auto reply = std::make_shared<juce::String>();
    auto done = std::make_shared<bool> (false);

    juce::MessageManager::callAsync ([this, g, req, reply, done]
    {
        {
            const std::lock_guard<std::mutex> lock (g->mu);
            if (g->shuttingDown)
                return;
            ++g->inDispatch;
        }
        juce::String text;
        const auto finish = juce::ScopeGuard ([&]
        {
            {
                const std::lock_guard<std::mutex> lock (g->mu);
                *reply = text;
                *done = true;
                --g->inDispatch;
            }
            g->cv.notify_all();
        });
        const auto result = dispatchOnMessageThread (req);
        text = juce::JSON::toString (result, true);
    });

    std::unique_lock<std::mutex> lock (g->mu);
    const bool finished = g->cv.wait_for (lock, std::chrono::milliseconds (4500), [&]
    {
        return *done || g->shuttingDown;
    });

    if (g->shuttingDown)
        return juce::JSON::toString (makeError ("Instance is closing"), true);
    if (! finished)
        return juce::JSON::toString (makeError ("Timed out waiting for plugin message thread"), true);
    return *reply;
}

juce::var LocalControl::dispatchOnMessageThread (const juce::var& req)
{
    const auto cmd = req.getProperty ("cmd", {}).toString().trim().toLowerCase();
    if (cmd == "info" || cmd == "ping") return cmdInfo();
    if (cmd == "state")                 return cmdState();
    if (cmd == "meters")                return cmdMeters();
    if (cmd == "get_param")             return cmdGetParam (req);
    if (cmd == "set_params")            return cmdSetParams (req);
    if (cmd == "set_side")              return cmdSetSide (req);
    if (cmd == "undo")                  return cmdUndoRedo (false);
    if (cmd == "redo")                  return cmdUndoRedo (true);
    if (cmd == "list_plugins")          return cmdListPlugins (req);
    if (cmd == "slot_builtin")          return cmdSlotBuiltIn (req);
    if (cmd == "slot_plugin")           return cmdSlotPlugin (req);
    if (cmd == "slot_file")             return cmdSlotFile (req);
    if (cmd == "slot_window")           return cmdSlotWindow (req);
    if (cmd == "hosted_params")         return cmdHostedParams (req);
    if (cmd == "hosted_set")            return cmdHostedSet (req);
    if (cmd == "list_presets")          return cmdListPresets();
    if (cmd == "load_preset")           return cmdLoadPreset (req);
    if (cmd == "save_preset")           return cmdSavePreset (req);
    return makeError ("Unknown command: " + cmd);
}

juce::var LocalControl::cmdInfo() const
{
    juce::DynamicObject::Ptr o = new juce::DynamicObject();
    o->setProperty ("id", instanceId);
    o->setProperty ("pid", (juce::int64) instanceId.upToFirstOccurrenceOf ("-", false, false).getLargeIntValue());
    o->setProperty ("version", juce::String (SPLIT_MIX_VERSION_STRING));
    o->setProperty ("host", juce::String (juce::PluginHostType().getHostDescription()));
    o->setProperty ("track", proc.getTrackName());
    o->setProperty ("format", wrapperTypeName (proc.wrapperType));
    o->setProperty ("sampleRate", proc.getSampleRate());
    o->setProperty ("blockSize", proc.getBlockSize());
    o->setProperty ("latencySamples", proc.getLatencySamples());
    o->setProperty ("tailSeconds", proc.getTailLengthSeconds());
    o->setProperty ("heardSide", proc.getHeardSide() == 1 ? "B" : "A");
    o->setProperty ("hasSideB", proc.hasSideB());
    if (auto* m = proc.getState().getParameter (splitmix::params::id::abMorph))
        o->setProperty ("morph", (double) m->convertFrom0to1 (m->getValue()));
    if (auto* bp = proc.getState().getParameter (splitmix::params::id::bypass))
        o->setProperty ("bypass", bp->getValue() >= 0.5f);
    o->setProperty ("preset", proc.getCurrentPresetName());
    o->setProperty ("edited", proc.isCurrentPresetEdited());
    o->setProperty ("amp", serializeSlotInfo (proc, splitmix::amp));
    o->setProperty ("room", serializeSlotInfo (proc, splitmix::room));
    return makeOk (o);
}

juce::var LocalControl::cmdState() const
{
    auto infoVar = cmdInfo();
    auto* o = infoVar.getDynamicObject();
    if (o == nullptr)
        return makeError ("Failed to read info");

    juce::Array<juce::var> paramsArr;
    for (const auto& pid : splitmix::params::allIdsInOrder())
        if (auto* p = proc.getState().getParameter (pid))
            paramsArr.add (serializeParam (*p));
    o->setProperty ("params", paramsArr);

    o->setProperty ("cabFile", proc.getCabFileName());
    o->setProperty ("canUndo", proc.canUndo());
    o->setProperty ("canRedo", proc.canRedo());

    juce::DynamicObject::Ptr extra = new juce::DynamicObject();
    extra->setProperty ("clean", proc.isExtraOutputOn (splitmix::clean));
    extra->setProperty ("amp", proc.isExtraOutputOn (splitmix::amp));
    extra->setProperty ("room", proc.isExtraOutputOn (splitmix::room));
    o->setProperty ("extraOutputs", juce::var (extra.get()));

    if (proc.hasSideB())
    {
        juce::DynamicObject::Ptr other = new juce::DynamicObject();
        other->setProperty ("amp", proc.getOtherSlotName (splitmix::amp));
        other->setProperty ("room", proc.getOtherSlotName (splitmix::room));
        o->setProperty ("otherSideSlots", juce::var (other.get()));
    }
    return infoVar;
}

juce::var LocalControl::cmdMeters() const
{
    const auto m = proc.readMetersSnapshot();
    const auto pair = [] (const std::array<float, 2>& p)
    {
        juce::DynamicObject::Ptr o = new juce::DynamicObject();
        o->setProperty ("leftDb", linearToDb (p[0]));
        o->setProperty ("rightDb", linearToDb (p[1]));
        o->setProperty ("peakDb", linearToDb (juce::jmax (p[0], p[1])));
        o->setProperty ("clip", p[0] >= 0.999f || p[1] >= 0.999f);
        return juce::var (o.get());
    };

    juce::DynamicObject::Ptr o = new juce::DynamicObject();
    o->setProperty ("input", pair (m.input));
    o->setProperty ("output", pair (m.output));
    o->setProperty ("clean", pair (m.layer[splitmix::clean]));
    o->setProperty ("amp", pair (m.layer[splitmix::amp]));
    o->setProperty ("room", pair (m.layer[splitmix::room]));
    o->setProperty ("levelMatchDb", (double) m.levelMatchDb);
    return makeOk (o);
}

juce::var LocalControl::cmdGetParam (const juce::var& req) const
{
    const auto pid = req.getProperty ("id", {}).toString().trim();
    auto* p = proc.getState().getParameter (pid);
    if (p == nullptr)
        return makeError ("Unknown parameter id: " + pid);
    juce::DynamicObject::Ptr o = new juce::DynamicObject();
    o->setProperty ("param", serializeParam (*p));
    return makeOk (o);
}

juce::var LocalControl::cmdSetParams (const juce::var& req)
{
    const auto mapVar = req.getProperty ("params", {});
    auto* mapObj = mapVar.getDynamicObject();
    if (mapObj == nullptr || mapObj->getProperties().isEmpty())
        return makeError ("Missing non-empty 'params' object");

    const bool normalized = (bool) req.getProperty ("normalized", false);

    // Validate all parameters before applying so a typo never leaves partial state.
    struct Pending { juce::RangedAudioParameter* p = nullptr; float norm = 0.0f; };
    std::vector<Pending> updates;
    const auto& props = mapObj->getProperties();
    updates.reserve ((size_t) props.size());

    for (int i = 0; i < props.size(); ++i)
    {
        const auto pid = props.getName (i).toString();
        auto* p = proc.getState().getParameter (pid);
        if (p == nullptr)
            return makeError ("Unknown parameter id: " + pid);
        float norm = 0.0f;
        juce::String err;
        if (! resolveParamValue (*p, props.getValueAt (i), normalized, norm, err))
            return makeError (err);
        updates.push_back ({ p, norm });
    }

    proc.beginUndoGroup();
    juce::Array<juce::var> applied;
    for (const auto& u : updates)
    {
        u.p->beginChangeGesture();
        u.p->setValueNotifyingHost (u.norm);
        u.p->endChangeGesture();
        applied.add (serializeParam (*u.p));
    }
    proc.endUndoGroup();

    juce::DynamicObject::Ptr o = new juce::DynamicObject();
    o->setProperty ("updated", applied);
    return makeOk (o);
}

juce::var LocalControl::cmdSetSide (const juce::var& req)
{
    const auto s = req.getProperty ("side", {}).toString().trim().toUpperCase();
    int idx = -1;
    if (s == "A" || s == "0") idx = 0;
    else if (s == "B" || s == "1") idx = 1;
    if (idx < 0)
        return makeError ("Side must be A or B");

    const bool snap = req.hasProperty ("snap") ? (bool) req.getProperty ("snap", true) : true;
    proc.setEditSide (idx, snap);

    juce::DynamicObject::Ptr o = new juce::DynamicObject();
    o->setProperty ("heardSide", proc.getHeardSide() == 1 ? "B" : "A");
    o->setProperty ("hasSideB", proc.hasSideB());
    if (auto* m = proc.getState().getParameter (splitmix::params::id::abMorph))
        o->setProperty ("morph", (double) m->convertFrom0to1 (m->getValue()));
    return makeOk (o);
}

juce::var LocalControl::cmdUndoRedo (bool isRedo)
{
    const bool did = isRedo ? proc.canRedo() : proc.canUndo();
    if (did)
    {
        if (isRedo) proc.redo();
        else        proc.undo();
    }
    juce::DynamicObject::Ptr o = new juce::DynamicObject();
    o->setProperty ("performed", did);
    o->setProperty ("canUndo", proc.canUndo());
    o->setProperty ("canRedo", proc.canRedo());
    return makeOk (o);
}

juce::var LocalControl::cmdListPlugins (const juce::var& req) const
{
    const auto search = req.getProperty ("search", {}).toString().trim().toLowerCase();
    const auto fmt = req.getProperty ("format", {}).toString().trim().toLowerCase();
    const int limit = juce::jlimit (1, 500, (int) req.getProperty ("limit", 100));

    const auto all = proc.getPluginList().getEffects();
    juce::Array<juce::var> arr;
    for (const auto& d : all)
    {
        if (arr.size() >= limit)
            break;
        if (fmt.isNotEmpty() && ! d.pluginFormatName.toLowerCase().contains (fmt))
            continue;
        if (search.isNotEmpty()
            && ! d.name.toLowerCase().contains (search)
            && ! d.manufacturerName.toLowerCase().contains (search))
            continue;

        juce::DynamicObject::Ptr item = new juce::DynamicObject();
        item->setProperty ("name", d.name);
        item->setProperty ("manufacturer", d.manufacturerName);
        item->setProperty ("format", d.pluginFormatName);
        item->setProperty ("identifier", d.createIdentifierString());
        arr.add (juce::var (item.get()));
    }

    juce::DynamicObject::Ptr o = new juce::DynamicObject();
    o->setProperty ("scanning", proc.getPluginList().isScanning());
    o->setProperty ("totalScanned", (int) all.size());
    o->setProperty ("plugins", arr);
    return makeOk (o);
}

juce::var LocalControl::cmdSlotBuiltIn (const juce::var& req)
{
    const int layer = parseLayerArg (req.getProperty ("layer", {}).toString());
    if (layer < 0)
        return makeError ("Layer must be 'amp' or 'room'");

    // Validate optional model BEFORE calling useBuiltIn so a typo never unloads a hosted plugin.
    juce::RangedAudioParameter* modelParam = nullptr;
    float modelNorm = 0.0f;
    if (req.hasProperty ("model") && ! req.getProperty ("model", {}).isVoid())
    {
        const auto pid = layer == splitmix::amp ? splitmix::params::id::ampModel : splitmix::params::id::roomModel;
        modelParam = proc.getState().getParameter (pid);
        if (modelParam != nullptr)
        {
            juce::String err;
            if (! resolveParamValue (*modelParam, req.getProperty ("model", {}), false, modelNorm, err))
                return makeError (err);
        }
    }

    proc.beginUndoGroup();
    proc.useBuiltIn (layer);
    if (modelParam != nullptr)
    {
        modelParam->beginChangeGesture();
        modelParam->setValueNotifyingHost (modelNorm);
        modelParam->endChangeGesture();
    }
    proc.endUndoGroup();

    juce::DynamicObject::Ptr o = new juce::DynamicObject();
    o->setProperty ("slot", serializeSlotInfo (proc, layer));
    return makeOk (o);
}

juce::var LocalControl::cmdSlotPlugin (const juce::var& req)
{
    const int layer = parseLayerArg (req.getProperty ("layer", {}).toString());
    if (layer < 0)
        return makeError ("Layer must be 'amp' or 'room'");

    const auto needle = req.getProperty ("name", req.getProperty ("identifier", {})).toString().trim();
    const auto fmt = req.getProperty ("format", {}).toString().trim().toLowerCase();
    if (needle.isEmpty())
        return makeError ("Missing plugin 'name' or 'identifier'");

    const auto all = proc.getPluginList().getEffects();
    const juce::PluginDescription* exact = nullptr;
    const juce::PluginDescription* partial = nullptr;
    int partialMatches = 0;
    const auto lower = needle.toLowerCase();

    for (const auto& d : all)
    {
        if (fmt.isNotEmpty() && ! d.pluginFormatName.toLowerCase().contains (fmt))
            continue;
        if (d.createIdentifierString() == needle || d.name.equalsIgnoreCase (needle))
        {
            exact = &d;
            break;
        }
        if (d.name.toLowerCase().contains (lower))
        {
            partial = &d;
            ++partialMatches;
        }
    }

    const auto* chosen = exact != nullptr ? exact : (partialMatches == 1 ? partial : nullptr);
    if (chosen == nullptr)
    {
        return makeError (partialMatches > 1
            ? ("Ambiguous plugin name '" + needle + "' (" + juce::String (partialMatches) + " matches); pass --format or exact identifier")
            : ("Plugin not found in scanned list: " + needle));
    }

    proc.loadPlugin (layer, *chosen);
    const auto info = proc.getSlotInfo (layer);
    if (info.status == splitmix::host::Slots::Status::failed)
        return makeError (info.problem.isNotEmpty() ? info.problem : ("Could not load " + chosen->name));

    juce::DynamicObject::Ptr o = new juce::DynamicObject();
    o->setProperty ("requested", chosen->name);
    o->setProperty ("format", chosen->pluginFormatName);
    o->setProperty ("slot", serializeSlotInfo (proc, layer));
    return makeOk (o);
}

juce::var LocalControl::cmdSlotFile (const juce::var& req)
{
    const auto layerStr = req.getProperty ("layer", {}).toString().trim().toLowerCase();
    const auto path = req.getProperty ("path", {}).toString().trim();
    if (path.isEmpty())
        return makeError ("Missing file 'path'");

    const juce::File file (path);
    if (! file.existsAsFile())
        return makeError ("File not found: " + path);

    if (layerStr == "cab")
    {
        proc.loadCabFile (file);
        juce::DynamicObject::Ptr o = new juce::DynamicObject();
        o->setProperty ("cabFile", proc.getCabFileName());
        return makeOk (o);
    }

    const int layer = parseLayerArg (layerStr);
    if (layer < 0)
        return makeError ("Layer must be 'amp', 'room', or 'cab'");

    proc.loadFile (layer, file);
    juce::DynamicObject::Ptr o = new juce::DynamicObject();
    o->setProperty ("slot", serializeSlotInfo (proc, layer));
    return makeOk (o);
}

juce::var LocalControl::cmdSlotWindow (const juce::var& req)
{
    const int layer = parseLayerArg (req.getProperty ("layer", {}).toString());
    if (layer < 0)
        return makeError ("Layer must be 'amp' or 'room'");

    const bool open = (bool) req.getProperty ("open", true);
    if (open)
        proc.openPluginWindow (layer);
    else
        proc.getHostedSlot (layer).closeWindow();

    juce::DynamicObject::Ptr o = new juce::DynamicObject();
    o->setProperty ("slot", serializeSlotInfo (proc, layer));
    return makeOk (o);
}

juce::var LocalControl::cmdHostedParams (const juce::var& req) const
{
    const int layer = parseLayerArg (req.getProperty ("layer", {}).toString());
    if (layer < 0)
        return makeError ("Layer must be 'amp' or 'room'");

    int side = proc.getHeardSide();
    juce::String sideErr;
    if (! parseOptionalSideArg (req, side, side, sideErr))
        return makeError (sideErr);

    const auto search = req.getProperty ("search", {}).toString();
    const int limit = juce::jlimit (1, 500, (int) req.getProperty ("limit", 50));

    auto& slot = const_cast<SplitMixProcessor&> (proc).getHostedSlot (side, layer);
    if (! slot.isPlaying())
        return makeError ("No hosted plugin playing in " + juce::String (layer == splitmix::amp ? "amp" : "room"));

    const auto list = slot.listHostedParams (search, limit);
    juce::Array<juce::var> arr;
    for (const auto& hp : list)
    {
        juce::DynamicObject::Ptr item = new juce::DynamicObject();
        item->setProperty ("index", hp.index);
        item->setProperty ("id", hp.id);
        item->setProperty ("name", hp.name);
        item->setProperty ("value", (double) hp.value);
        item->setProperty ("text", hp.text);
        item->setProperty ("automatable", hp.automatable);
        if (hp.linkedKnob >= 0)
            item->setProperty ("linkedKnob", hp.linkedKnob + 1);
        arr.add (juce::var (item.get()));
    }

    juce::DynamicObject::Ptr o = new juce::DynamicObject();
    o->setProperty ("plugin", slot.getDescription().name);
    o->setProperty ("side", side == 1 ? "B" : "A");
    o->setProperty ("params", arr);
    return makeOk (o);
}

juce::var LocalControl::cmdHostedSet (const juce::var& req)
{
    const int layer = parseLayerArg (req.getProperty ("layer", {}).toString());
    if (layer < 0)
        return makeError ("Layer must be 'amp' or 'room'");

    int side = proc.getHeardSide();
    juce::String sideErr;
    if (! parseOptionalSideArg (req, side, side, sideErr))
        return makeError (sideErr);

    const auto paramRef = req.getProperty ("param", {}).toString().trim();
    const auto valVar = req.getProperty ("value", {});
    double valD = 0.0;
    if (valVar.isDouble() || valVar.isInt() || valVar.isInt64())
        valD = (double) valVar;
    else if (! valVar.isString() || ! parseStrictNumber (valVar.toString(), valD))
        return makeError ("Hosted parameter 'value' must be a number between 0 and 1");

    const float val = juce::jlimit (0.0f, 1.0f, (float) valD);
    auto& slot = proc.getHostedSlot (side, layer);
    if (! slot.isPlaying())
        return makeError ("No hosted plugin playing in " + juce::String (layer == splitmix::amp ? "amp" : "room"));

    int idx = -1;
    int linkedKnob = -1;
    juce::String err;
    if (! slot.setHostedParamByNameOrId (paramRef, val, idx, err, &linkedKnob))
        return makeError (err);

    // If editing a linked hosted parameter on the inactive side, keep that side's stored knob
    // value in sync so A/B morph never overwrites the edit back on the next audio block.
    if (linkedKnob >= 0 && side != proc.getHeardSide())
        proc.syncInactiveSideKnob (side, layer, linkedKnob, val);

    juce::DynamicObject::Ptr o = new juce::DynamicObject();
    o->setProperty ("plugin", slot.getDescription().name);
    o->setProperty ("side", side == 1 ? "B" : "A");
    o->setProperty ("index", idx);
    o->setProperty ("value", (double) val);
    return makeOk (o);
}

juce::var LocalControl::cmdListPresets() const
{
    juce::Array<juce::var> arr;
    for (const auto& pr : proc.getPresets())
    {
        juce::DynamicObject::Ptr item = new juce::DynamicObject();
        item->setProperty ("id", pr.id);
        item->setProperty ("name", pr.name);
        item->setProperty ("factory", ! pr.own);
        arr.add (juce::var (item.get()));
    }
    juce::DynamicObject::Ptr o = new juce::DynamicObject();
    o->setProperty ("current", proc.getCurrentPresetName());
    o->setProperty ("edited", proc.isCurrentPresetEdited());
    o->setProperty ("presets", arr);
    return makeOk (o);
}

juce::var LocalControl::cmdLoadPreset (const juce::var& req)
{
    const auto needle = req.getProperty ("id", req.getProperty ("name", {})).toString().trim();
    if (needle.isEmpty())
        return makeError ("Missing preset 'id' or 'name'");

    juce::String targetId;
    for (const auto& pr : proc.getPresets())
    {
        if (pr.id == needle || pr.name.equalsIgnoreCase (needle))
        {
            targetId = pr.id;
            break;
        }
    }
    if (targetId.isEmpty())
        return makeError ("Preset not found: " + needle);

    proc.loadPreset (targetId);
    juce::DynamicObject::Ptr o = new juce::DynamicObject();
    o->setProperty ("preset", proc.getCurrentPresetName());
    o->setProperty ("edited", proc.isCurrentPresetEdited());
    return makeOk (o);
}

juce::var LocalControl::cmdSavePreset (const juce::var& req)
{
    const bool asNew = (bool) req.getProperty ("asNew", false);
    const auto newName = req.getProperty ("name", {}).toString().trim();
    const auto toast = asNew ? proc.savePresetAsNew() : proc.savePreset();
    if (toast.startsWithIgnoreCase ("Could not"))
        return makeError (toast);

    juce::String savedId;
    for (const auto& pr : proc.getPresets())
        if (pr.current) { savedId = pr.id; break; }

    if (newName.isNotEmpty() && savedId.isNotEmpty())
    {
        const auto err = proc.renamePreset (savedId, newName);
        if (err.isNotEmpty())
            return makeError (err);
        for (const auto& pr : proc.getPresets())
            if (pr.current) { savedId = pr.id; break; }
    }

    juce::DynamicObject::Ptr o = new juce::DynamicObject();
    o->setProperty ("id", savedId);
    o->setProperty ("preset", proc.getCurrentPresetName());
    o->setProperty ("edited", proc.isCurrentPresetEdited());
    if (toast.isNotEmpty())
        o->setProperty ("message", toast);
    return makeOk (o);
}
} // namespace splitmix::control
