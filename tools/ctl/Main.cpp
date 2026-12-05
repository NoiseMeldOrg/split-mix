#include "../../src/control/LocalIpc.h"

#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

#if JUCE_WINDOWS
 #include <fcntl.h>
 #include <io.h>
#endif

namespace
{
using namespace splitmix::control;

struct LiveInstance
{
    DiscoveredEndpoint ep;
    juce::var info;
};

juce::var makeErrorObj (const juce::String& msg)
{
    auto o = std::make_unique<juce::DynamicObject>();
    o->setProperty ("ok", false);
    o->setProperty ("error", msg);
    return juce::var (o.release());
}

std::vector<LiveInstance> discoverLiveInstances()
{
    std::vector<LiveInstance> live;
    for (const auto& ep : discoverEndpoints())
    {
        juce::String resp;
        bool dead = false;
        if (sendRequest (ep.endpoint, "{\"cmd\":\"info\"}", resp, 400, &dead))
        {
            const auto parsed = juce::JSON::parse (resp);
            if (parsed.isObject() && (bool) parsed.getProperty ("ok", false))
                live.push_back ({ ep, parsed });
        }
        else if (dead)
        {
            // Prune stale socket/pipe files left behind by crashed hosts.
            ep.file.deleteFile();
        }
    }
    return live;
}

bool resolveTarget (const juce::String& requestedId, LiveInstance& outTarget, juce::String& outError)
{
    auto live = discoverLiveInstances();
    if (live.empty())
    {
        outError = "No Split Mix instances found. Open Split Mix and enable Settings -> Local control (or set SPLIT_MIX_LOCAL_CONTROL=1).";
        return false;
    }

    if (requestedId.isEmpty())
    {
        if (live.size() == 1)
        {
            outTarget = std::move (live[0]);
            return true;
        }
        juce::String msg = "Multiple Split Mix instances are running; specify instance id (--id): ";
        for (size_t i = 0; i < live.size(); ++i)
        {
            if (i > 0) msg << ", ";
            msg << live[i].ep.id;
            const auto track = live[i].info.getProperty ("track", {}).toString();
            if (track.isNotEmpty())
                msg << " (" << track << ")";
        }
        outError = msg;
        return false;
    }

    for (auto& inst : live)
    {
        if (inst.ep.id == requestedId
            || inst.info.getProperty ("track", {}).toString().equalsIgnoreCase (requestedId))
        {
            outTarget = std::move (inst);
            return true;
        }
    }
    outError = "Instance not found: " + requestedId;
    return false;
}

juce::var callInstance (const juce::String& targetId, const juce::var& requestObj, int timeoutMs = 4500)
{
    LiveInstance target;
    juce::String err;
    if (! resolveTarget (targetId, target, err))
        return makeErrorObj (err);

    juce::String respStr;
    if (! sendRequest (target.ep.endpoint, juce::JSON::toString (requestObj, true), respStr, timeoutMs))
        return makeErrorObj ("Failed to communicate with Split Mix instance " + target.ep.id);

    const auto parsed = juce::JSON::parse (respStr);
    if (! parsed.isObject())
        return makeErrorObj ("Invalid JSON reply from Split Mix instance " + target.ep.id);
    return parsed;
}

juce::var buildListResult()
{
    auto live = discoverLiveInstances();
    juce::Array<juce::var> arr;
    for (const auto& inst : live)
        arr.add (inst.info);

    auto o = std::make_unique<juce::DynamicObject>();
    o->setProperty ("ok", true);
    o->setProperty ("count", (int) live.size());
    o->setProperty ("instances", arr);
    return juce::var (o.release());
}

// Parse a CLI token as bool, number, or string.
juce::var parseScalarArg (const juce::String& s)
{
    const auto lower = s.trim().toLowerCase();
    if (lower == "true")  return true;
    if (lower == "false") return false;

    char* endPtr = nullptr;
    const auto utf8 = s.toStdString();
    if (! utf8.empty())
    {
        const double num = std::strtod (utf8.c_str(), &endPtr);
        if (endPtr != nullptr && *endPtr == '\0')
            return num;
    }
    return s;
}

//==============================================================================
// MCP stdio server (JSON-RPC 2.0, newline-delimited)

juce::var propSchema (const juce::String& type, const juce::String& desc)
{
    auto o = std::make_unique<juce::DynamicObject>();
    o->setProperty ("type", type);
    o->setProperty ("description", desc);
    return juce::var (o.release());
}

juce::var makeToolDef (const juce::String& name, const juce::String& desc,
                       const std::vector<std::pair<juce::String, juce::var>>& props,
                       const juce::StringArray& required = {})
{
    auto propsObj = std::make_unique<juce::DynamicObject>();
    for (const auto& kv : props)
        propsObj->setProperty (kv.first, kv.second);

    auto schema = std::make_unique<juce::DynamicObject>();
    schema->setProperty ("type", "object");
    schema->setProperty ("properties", juce::var (propsObj.release()));
    if (! required.isEmpty())
    {
        juce::Array<juce::var> reqArr;
        for (const auto& r : required)
            reqArr.add (r);
        schema->setProperty ("required", reqArr);
    }

    auto tool = std::make_unique<juce::DynamicObject>();
    tool->setProperty ("name", name);
    tool->setProperty ("description", desc);
    tool->setProperty ("inputSchema", juce::var (schema.release()));
    return juce::var (tool.release());
}

juce::var buildMcpToolsList()
{
    const auto idProp = std::make_pair (juce::String ("instanceId"),
                                        propSchema ("string", "Optional Split Mix instance id or track name (auto-selected when only one instance is open)."));

    juce::Array<juce::var> tools;
    tools.add (makeToolDef ("splitmix_list",
                            "List all running Split Mix plugin instances across DAWs on this computer.",
                            {}));
    tools.add (makeToolDef ("splitmix_state",
                            "Read full state of a Split Mix instance: all 56 DAW parameters, Amp/Room/Cab slots, A/B morph, preset, and extra outputs.",
                            { idProp }));
    tools.add (makeToolDef ("splitmix_meters",
                            "Read live non-destructive peak levels (dBFS) for Input, Output, Clean, Amp, Room, clip flags, and Level match gain.",
                            { idProp }));

    {
        auto paramsSchema = std::make_unique<juce::DynamicObject>();
        paramsSchema->setProperty ("type", "object");
        paramsSchema->setProperty ("description", "Map of parameter id -> value (real number, choice index, or exact choice name such as 'Stairwell' or 'On').");
        tools.add (makeToolDef ("splitmix_set_params",
                                "Set one or more Split Mix DAW parameters atomically (supports real values, choice names, or normalized 0..1).",
                                { idProp,
                                  { "params", juce::var (paramsSchema.release()) },
                                  { "normalized", propSchema ("boolean", "If true, treat values as normalized 0..1 instead of real units.") } },
                                { "params" }));
    }

    tools.add (makeToolDef ("splitmix_set_side",
                            "Switch Split Mix's active edit side to A or B (and optionally snap A/B morph to that side).",
                            { idProp,
                              { "side", propSchema ("string", "Target side: 'A' or 'B'.") },
                              { "snap", propSchema ("boolean", "Snap A/B morph to the target side (default true).") } },
                            { "side" }));
    tools.add (makeToolDef ("splitmix_undo", "Undo the last Split Mix change on the current side.", { idProp }));
    tools.add (makeToolDef ("splitmix_redo", "Redo the last undone Split Mix change on the current side.", { idProp }));
    tools.add (makeToolDef ("splitmix_list_plugins",
                            "Search third-party VST3/AU plugins scanned by Split Mix.",
                            { idProp,
                              { "search", propSchema ("string", "Optional case-insensitive filter on plugin or manufacturer name.") },
                              { "format", propSchema ("string", "Optional format filter such as 'VST3' or 'AudioUnit'.") },
                              { "limit", propSchema ("integer", "Maximum results (default 100).") } }));
    tools.add (makeToolDef ("splitmix_load_slot",
                            "Change what is loaded in Split Mix's Amp, Room, or Cab slot: built-in sound, hosted plugin, or NAM/IR file.",
                            { idProp,
                              { "layer", propSchema ("string", "Slot layer: 'amp', 'room', or 'cab' (cab for file only).") },
                              { "kind", propSchema ("string", "Source kind: 'builtin', 'plugin', or 'file'.") },
                              { "model", propSchema ("string", "For kind='builtin': optional built-in model name or index.") },
                              { "name", propSchema ("string", "For kind='plugin': plugin name or identifier from splitmix_list_plugins.") },
                              { "format", propSchema ("string", "For kind='plugin': optional format filter ('VST3' or 'AudioUnit').") },
                              { "path", propSchema ("string", "For kind='file': absolute path to a .nam, .wav, or .aiff file.") } },
                            { "layer", "kind" }));
    tools.add (makeToolDef ("splitmix_slot_window",
                            "Open or close the GUI window of the plugin hosted inside Amp or Room.",
                            { idProp,
                              { "layer", propSchema ("string", "Slot layer: 'amp' or 'room'.") },
                              { "open", propSchema ("boolean", "True to open, false to close (default true).") } },
                            { "layer" }));
    tools.add (makeToolDef ("splitmix_hosted_params",
                            "Inspect parameters of the third-party plugin hosted inside Split Mix's Amp or Room slot.",
                            { idProp,
                              { "layer", propSchema ("string", "Slot layer: 'amp' or 'room'.") },
                              { "side", propSchema ("string", "Optional side: 'A' or 'B' (defaults to active side).") },
                              { "search", propSchema ("string", "Optional case-insensitive filter on parameter name or id.") },
                              { "limit", propSchema ("integer", "Max parameters returned (default 50).") } },
                            { "layer" }));
    tools.add (makeToolDef ("splitmix_set_hosted_param",
                            "Set a parameter (0..1 normalized) directly on the third-party plugin hosted inside Amp or Room.",
                            { idProp,
                              { "layer", propSchema ("string", "Slot layer: 'amp' or 'room'.") },
                              { "param", propSchema ("string", "Parameter index, id, or name from splitmix_hosted_params.") },
                              { "value", propSchema ("number", "Normalized parameter value in 0..1.") },
                              { "side", propSchema ("string", "Optional side: 'A' or 'B' (defaults to active side).") } },
                            { "layer", "param", "value" }));
    tools.add (makeToolDef ("splitmix_list_presets", "List factory and user Split Mix presets.", { idProp }));
    tools.add (makeToolDef ("splitmix_load_preset",
                            "Load a Split Mix preset by name or id.",
                            { idProp,
                              { "name", propSchema ("string", "Preset name or id from splitmix_list_presets.") } },
                            { "name" }));
    tools.add (makeToolDef ("splitmix_save_preset",
                            "Save the current Split Mix state as a preset.",
                            { idProp,
                              { "asNew", propSchema ("boolean", "If true, save as a new preset instead of overwriting.") },
                              { "name", propSchema ("string", "Optional new preset name.") } }));

    auto result = std::make_unique<juce::DynamicObject>();
    result->setProperty ("tools", tools);
    return juce::var (result.release());
}

juce::var dispatchMcpTool (const juce::String& name, const juce::var& args)
{
    const auto targetId = args.getProperty ("instanceId", {}).toString().trim();

    if (name == "splitmix_list")
        return buildListResult();

    auto req = std::make_unique<juce::DynamicObject>();
    if (name == "splitmix_state")
    {
        req->setProperty ("cmd", "state");
    }
    else if (name == "splitmix_meters")
    {
        req->setProperty ("cmd", "meters");
    }
    else if (name == "splitmix_set_params")
    {
        req->setProperty ("cmd", "set_params");
        req->setProperty ("params", args.getProperty ("params", {}));
        req->setProperty ("normalized", (bool) args.getProperty ("normalized", false));
    }
    else if (name == "splitmix_set_side")
    {
        req->setProperty ("cmd", "set_side");
        req->setProperty ("side", args.getProperty ("side", {}));
        if (args.hasProperty ("snap"))
            req->setProperty ("snap", (bool) args.getProperty ("snap", true));
    }
    else if (name == "splitmix_undo")
    {
        req->setProperty ("cmd", "undo");
    }
    else if (name == "splitmix_redo")
    {
        req->setProperty ("cmd", "redo");
    }
    else if (name == "splitmix_list_plugins")
    {
        req->setProperty ("cmd", "list_plugins");
        req->setProperty ("search", args.getProperty ("search", {}));
        req->setProperty ("format", args.getProperty ("format", {}));
        if (args.hasProperty ("limit"))
            req->setProperty ("limit", args.getProperty ("limit", 100));
    }
    else if (name == "splitmix_load_slot")
    {
        const auto kind = args.getProperty ("kind", {}).toString().trim().toLowerCase();
        req->setProperty ("layer", args.getProperty ("layer", {}));
        if (kind == "builtin" || kind == "built-in")
        {
            req->setProperty ("cmd", "slot_builtin");
            if (args.hasProperty ("model"))
                req->setProperty ("model", args.getProperty ("model", {}));
        }
        else if (kind == "plugin")
        {
            req->setProperty ("cmd", "slot_plugin");
            req->setProperty ("name", args.getProperty ("name", {}));
            req->setProperty ("format", args.getProperty ("format", {}));
        }
        else if (kind == "file")
        {
            req->setProperty ("cmd", "slot_file");
            req->setProperty ("path", args.getProperty ("path", {}));
        }
        else
        {
            return makeErrorObj ("Invalid kind '" + kind + "'; expected 'builtin', 'plugin', or 'file'");
        }
    }
    else if (name == "splitmix_slot_window")
    {
        req->setProperty ("cmd", "slot_window");
        req->setProperty ("layer", args.getProperty ("layer", {}));
        req->setProperty ("open", args.hasProperty ("open") ? (bool) args.getProperty ("open", true) : true);
    }
    else if (name == "splitmix_hosted_params")
    {
        req->setProperty ("cmd", "hosted_params");
        req->setProperty ("layer", args.getProperty ("layer", {}));
        if (args.hasProperty ("side"))   req->setProperty ("side", args.getProperty ("side", {}));
        if (args.hasProperty ("search")) req->setProperty ("search", args.getProperty ("search", {}));
        if (args.hasProperty ("limit"))  req->setProperty ("limit", args.getProperty ("limit", 50));
    }
    else if (name == "splitmix_set_hosted_param")
    {
        req->setProperty ("cmd", "hosted_set");
        req->setProperty ("layer", args.getProperty ("layer", {}));
        req->setProperty ("param", args.getProperty ("param", {}));
        req->setProperty ("value", args.getProperty ("value", {}));
        if (args.hasProperty ("side")) req->setProperty ("side", args.getProperty ("side", {}));
    }
    else if (name == "splitmix_list_presets")
    {
        req->setProperty ("cmd", "list_presets");
    }
    else if (name == "splitmix_load_preset")
    {
        req->setProperty ("cmd", "load_preset");
        req->setProperty ("name", args.getProperty ("name", {}));
    }
    else if (name == "splitmix_save_preset")
    {
        req->setProperty ("cmd", "save_preset");
        req->setProperty ("asNew", (bool) args.getProperty ("asNew", false));
        req->setProperty ("name", args.getProperty ("name", {}));
    }
    else
    {
        return makeErrorObj ("Unknown tool: " + name);
    }

    return callInstance (targetId, juce::var (req.release()));
}

int runMcpServer()
{
   #if JUCE_WINDOWS
    _setmode (_fileno (stdin), _O_BINARY);
    _setmode (_fileno (stdout), _O_BINARY);
   #endif

    std::string line;
    while (std::getline (std::cin, line))
    {
        if (! line.empty() && line.back() == '\r')
            line.pop_back();
        if (line.empty())
            continue;

        const auto msg = juce::JSON::parse (juce::String::fromUTF8 (line.data(), (int) line.size()));
        if (! msg.isObject())
        {
            juce::DynamicObject::Ptr errResp = new juce::DynamicObject();
            errResp->setProperty ("jsonrpc", "2.0");
            errResp->setProperty ("id", juce::var());
            juce::DynamicObject::Ptr err = new juce::DynamicObject();
            err->setProperty ("code", -32700);
            err->setProperty ("message", "Parse error");
            errResp->setProperty ("error", juce::var (err.get()));
            std::cout << juce::JSON::toString (juce::var (errResp.get()), true).toStdString() << '\n' << std::flush;
            continue;
        }

        const bool hasId = msg.hasProperty ("id");
        const auto id = msg.getProperty ("id", {});
        const auto method = msg.getProperty ("method", {}).toString();
        const auto params = msg.getProperty ("params", {});

        // Notifications have no "id" member and expect no reply.
        if (! hasId)
            continue;

        auto resp = std::make_unique<juce::DynamicObject>();
        resp->setProperty ("jsonrpc", "2.0");
        resp->setProperty ("id", id);

        if (method == "initialize")
        {
            const auto clientProto = params.getProperty ("protocolVersion", "2024-11-05").toString();
            auto caps = std::make_unique<juce::DynamicObject>();
            caps->setProperty ("tools", juce::var (new juce::DynamicObject()));

            auto serverInfo = std::make_unique<juce::DynamicObject>();
            serverInfo->setProperty ("name", "splitmix-ctl");
            serverInfo->setProperty ("version", juce::String (SPLIT_MIX_VERSION_STRING));

            auto result = std::make_unique<juce::DynamicObject>();
            result->setProperty ("protocolVersion", clientProto.isNotEmpty() ? clientProto : juce::String ("2024-11-05"));
            result->setProperty ("capabilities", juce::var (caps.release()));
            result->setProperty ("serverInfo", juce::var (serverInfo.release()));
            resp->setProperty ("result", juce::var (result.release()));
        }
        else if (method == "ping")
        {
            resp->setProperty ("result", juce::var (new juce::DynamicObject()));
        }
        else if (method == "tools/list")
        {
            resp->setProperty ("result", buildMcpToolsList());
        }
        else if (method == "tools/call")
        {
            const auto toolName = params.getProperty ("name", {}).toString();
            const auto toolArgs = params.getProperty ("arguments", {});
            const auto toolRes = dispatchMcpTool (toolName, toolArgs);
            const bool isErr = ! (bool) toolRes.getProperty ("ok", false);

            auto contentItem = std::make_unique<juce::DynamicObject>();
            contentItem->setProperty ("type", "text");
            contentItem->setProperty ("text", juce::JSON::toString (toolRes, false));
            juce::Array<juce::var> contentArr;
            contentArr.add (juce::var (contentItem.release()));

            auto result = std::make_unique<juce::DynamicObject>();
            result->setProperty ("content", contentArr);
            result->setProperty ("isError", isErr);
            resp->setProperty ("result", juce::var (result.release()));
        }
        else
        {
            auto err = std::make_unique<juce::DynamicObject>();
            err->setProperty ("code", -32601);
            err->setProperty ("message", "Method not found: " + method);
            resp->setProperty ("error", juce::var (err.release()));
        }

        const auto out = juce::JSON::toString (juce::var (resp.release()), true);
        std::cout << out.toStdString() << '\n' << std::flush;
    }
    return 0;
}

void printUsage()
{
    std::cout
        << "splitmix-ctl " << SPLIT_MIX_VERSION_STRING << " - local CLI and MCP bridge for Split Mix\n\n"
        << "Usage:\n"
        << "  splitmix-ctl mcp                                      Run MCP server over stdio\n"
        << "  splitmix-ctl list [--json]                            List running Split Mix instances\n"
        << "  splitmix-ctl state [--id <id>]                        Show full instance state\n"
        << "  splitmix-ctl meters [--id <id>]                       Read live peak meters (dBFS)\n"
        << "  splitmix-ctl get <paramId> [--id <id>]                Read one DAW parameter\n"
        << "  splitmix-ctl set <id> <val> [...] [--norm] [--id <id>] Set one or more parameters\n"
        << "  splitmix-ctl side <A|B> [--no-snap] [--id <id>]       Switch active side\n"
        << "  splitmix-ctl undo | redo [--id <id>]                  Undo or redo on active side\n"
        << "  splitmix-ctl plugins [--search <q>] [--format <f>]    Search scanned VST3/AU plugins\n"
        << "  splitmix-ctl slot-builtin <amp|room> [model]          Use built-in sound\n"
        << "  splitmix-ctl slot-plugin <amp|room> <name> [--format] Load a hosted plugin\n"
        << "  splitmix-ctl slot-file <amp|room|cab> <path>          Load a NAM or IR file\n"
        << "  splitmix-ctl slot-window <amp|room> <open|close>      Open or close hosted window\n"
        << "  splitmix-ctl hosted-params <amp|room> [--search <q>]  List hosted plugin parameters\n"
        << "  splitmix-ctl hosted-set <amp|room> <param> <0..1>     Set hosted plugin parameter\n"
        << "  splitmix-ctl presets [--id <id>]                      List factory and user presets\n"
        << "  splitmix-ctl preset-load <name-or-id> [--id <id>]     Load a preset\n"
        << "  splitmix-ctl preset-save [--as-new] [--name <n>]      Save current preset\n";
}
} // namespace

int main (int argc, char* argv[])
{
    std::vector<juce::String> args;
    for (int i = 1; i < argc; ++i)
        args.emplace_back (juce::String::fromUTF8 (argv[i]));

    if (args.empty() || args[0] == "-h" || args[0] == "--help" || args[0] == "help")
    {
        printUsage();
        return 0;
    }

    if (args[0] == "mcp")
        return runMcpServer();

    // Extract common flags while preserving positional arguments.
    juce::String targetId, search, format, sideOpt, nameOpt;
    int limitOpt = -1;
    bool jsonOut = false, normalized = false, noSnap = false, asNew = false;
    std::vector<juce::String> pos;

    for (size_t i = 0; i < args.size(); ++i)
    {
        const auto& a = args[i];
        if (a == "--id" && i + 1 < args.size())           targetId = args[++i];
        else if (a == "--search" && i + 1 < args.size())  search = args[++i];
        else if (a == "--format" && i + 1 < args.size())  format = args[++i];
        else if (a == "--side" && i + 1 < args.size())    sideOpt = args[++i];
        else if (a == "--name" && i + 1 < args.size())    nameOpt = args[++i];
        else if (a == "--limit" && i + 1 < args.size())   limitOpt = args[++i].getIntValue();
        else if (a == "--json")                           jsonOut = true;
        else if (a == "--norm" || a == "--normalized")    normalized = true;
        else if (a == "--no-snap")                        noSnap = true;
        else if (a == "--as-new")                         asNew = true;
        else                                              pos.push_back (a);
    }

    if (pos.empty())
    {
        printUsage();
        return 1;
    }

    const auto cmd = pos[0].toLowerCase();
    juce::var result;

    if (cmd == "list")
    {
        result = buildListResult();
        if (! jsonOut)
        {
            const auto* arr = result.getProperty ("instances", {}).getArray();
            if (arr == nullptr || arr->isEmpty())
            {
                std::cout << "No Split Mix instances found (enable Settings -> Local control).\n";
                return 0;
            }
            for (const auto& item : *arr)
            {
                const auto id = item.getProperty ("id", {}).toString();
                const auto host = item.getProperty ("host", {}).toString();
                const auto track = item.getProperty ("track", {}).toString();
                const auto side = item.getProperty ("heardSide", "A").toString();
                const auto amp = item.getProperty ("amp", {}).getProperty ("name", {}).toString();
                const auto room = item.getProperty ("room", {}).getProperty ("name", {}).toString();
                std::cout << id << "  " << host;
                if (track.isNotEmpty()) std::cout << "  [" << track << "]";
                std::cout << "  side=" << side << "  amp=\"" << amp << "\"  room=\"" << room << "\"\n";
            }
            return 0;
        }
    }
    else
    {
        auto req = std::make_unique<juce::DynamicObject>();
        if (cmd == "state" || cmd == "info" || cmd == "meters" || cmd == "undo" || cmd == "redo")
        {
            req->setProperty ("cmd", cmd);
        }
        else if (cmd == "get")
        {
            if (pos.size() < 2) { std::cerr << "Usage: splitmix-ctl get <paramId>\n"; return 1; }
            req->setProperty ("cmd", "get_param");
            req->setProperty ("id", pos[1]);
        }
        else if (cmd == "set")
        {
            if (pos.size() < 3 || (pos.size() - 1) % 2 != 0)
            {
                std::cerr << "Usage: splitmix-ctl set <paramId> <value> [<paramId2> <value2> ...]\n";
                return 1;
            }
            auto map = std::make_unique<juce::DynamicObject>();
            for (size_t i = 1; i + 1 < pos.size(); i += 2)
                map->setProperty (pos[i], parseScalarArg (pos[i + 1]));
            req->setProperty ("cmd", "set_params");
            req->setProperty ("params", juce::var (map.release()));
            req->setProperty ("normalized", normalized);
        }
        else if (cmd == "side")
        {
            if (pos.size() < 2) { std::cerr << "Usage: splitmix-ctl side <A|B> [--no-snap]\n"; return 1; }
            req->setProperty ("cmd", "set_side");
            req->setProperty ("side", pos[1]);
            req->setProperty ("snap", ! noSnap);
        }
        else if (cmd == "plugins")
        {
            req->setProperty ("cmd", "list_plugins");
            req->setProperty ("search", search);
            req->setProperty ("format", format);
            if (limitOpt > 0) req->setProperty ("limit", limitOpt);
        }
        else if (cmd == "slot-builtin")
        {
            if (pos.size() < 2) { std::cerr << "Usage: splitmix-ctl slot-builtin <amp|room> [model]\n"; return 1; }
            req->setProperty ("cmd", "slot_builtin");
            req->setProperty ("layer", pos[1]);
            if (pos.size() >= 3) req->setProperty ("model", parseScalarArg (pos[2]));
        }
        else if (cmd == "slot-plugin")
        {
            if (pos.size() < 3) { std::cerr << "Usage: splitmix-ctl slot-plugin <amp|room> <name> [--format VST3|AU]\n"; return 1; }
            req->setProperty ("cmd", "slot_plugin");
            req->setProperty ("layer", pos[1]);
            req->setProperty ("name", pos[2]);
            req->setProperty ("format", format);
        }
        else if (cmd == "slot-file")
        {
            if (pos.size() < 3) { std::cerr << "Usage: splitmix-ctl slot-file <amp|room|cab> <path>\n"; return 1; }
            req->setProperty ("cmd", "slot_file");
            req->setProperty ("layer", pos[1]);
            req->setProperty ("path", pos[2]);
        }
        else if (cmd == "slot-window")
        {
            if (pos.size() < 3) { std::cerr << "Usage: splitmix-ctl slot-window <amp|room> <open|close>\n"; return 1; }
            req->setProperty ("cmd", "slot_window");
            req->setProperty ("layer", pos[1]);
            req->setProperty ("open", pos[2].equalsIgnoreCase ("open") || pos[2] == "1" || pos[2].equalsIgnoreCase ("true"));
        }
        else if (cmd == "hosted-params")
        {
            if (pos.size() < 2) { std::cerr << "Usage: splitmix-ctl hosted-params <amp|room> [--search <q>] [--limit N]\n"; return 1; }
            req->setProperty ("cmd", "hosted_params");
            req->setProperty ("layer", pos[1]);
            if (sideOpt.isNotEmpty()) req->setProperty ("side", sideOpt);
            if (search.isNotEmpty())  req->setProperty ("search", search);
            if (limitOpt > 0)         req->setProperty ("limit", limitOpt);
        }
        else if (cmd == "hosted-set")
        {
            if (pos.size() < 4) { std::cerr << "Usage: splitmix-ctl hosted-set <amp|room> <param> <value0to1>\n"; return 1; }
            req->setProperty ("cmd", "hosted_set");
            req->setProperty ("layer", pos[1]);
            req->setProperty ("param", pos[2]);
            req->setProperty ("value", parseScalarArg (pos[3]));
            if (sideOpt.isNotEmpty()) req->setProperty ("side", sideOpt);
        }
        else if (cmd == "presets")
        {
            req->setProperty ("cmd", "list_presets");
        }
        else if (cmd == "preset-load")
        {
            if (pos.size() < 2) { std::cerr << "Usage: splitmix-ctl preset-load <name-or-id>\n"; return 1; }
            req->setProperty ("cmd", "load_preset");
            req->setProperty ("name", pos[1]);
        }
        else if (cmd == "preset-save")
        {
            req->setProperty ("cmd", "save_preset");
            req->setProperty ("asNew", asNew);
            if (nameOpt.isNotEmpty()) req->setProperty ("name", nameOpt);
        }
        else
        {
            std::cerr << "Unknown command: " << cmd.toStdString() << "\n";
            printUsage();
            return 1;
        }

        result = callInstance (targetId, juce::var (req.release()));
    }

    std::cout << juce::JSON::toString (result, false).toStdString() << '\n';
    return (bool) result.getProperty ("ok", false) ? 0 : 1;
}
