# Split Mix User Guide

**Split Mix** is a free, open source audio plugin by Noise Meld. It plays one synth three ways at once: **Clean**, through a guitar **Amp**, and through a **Room**, then blends all three layers back together with three touch-friendly mix bars.

Split Mix never goes online.

---

## Quick start

1. Insert Split Mix on a synth, bass, or instrument track in your DAW (or open the Standalone app).
2. Play a note and drag the three vertical bars in **MIX**:
   - **Clean** (green): your dry synth, aligned in time with the amp and room.
   - **Amp** (orange): your synth through one of six built-in neural guitar amps and cabinets (or your own plugin or `.nam` file).
   - **Room** (blue): your synth and amp inside one of six real rooms (or your own reverb plugin or `.wav`/`.aiff` room recording).
3. Slide horizontally across all three mix bars in one move to rebalance the whole blend at once.
4. Leave **Level match** switched on so moving the mix bars or turning up Drive keeps your output loudness steady.

---

## How the sound flows

Read the plugin from left to right:

1. **IN:** trims the whole signal before it splits.
2. **AMP:** shapes the amp layer with **Filter** (DJ-style high cut below center, low cut above center), **Drive**, **Tone**, and **Cab** (Off, 1x12, 2x12, 4x12, or your own cabinet IR file). **Flip** inverts polarity. The power switch stops the amp processor.
3. **ROOM SEND (pre-fader):** two horizontal throws (**Clean** and **Amp**) decide how much of each layer feeds the Room before the mix faders. When Amp is switched off, only Clean feeds the Room.
4. **ROOM:** shapes the room layer with **Filter**, **Size**, **Distance** (pre-delay in meters and ms), and **Stretch** (50% to 200%, speeding up or slowing down the room recording to change its pitch and groove). **Flip** inverts polarity.
5. **MIX:** blends Clean, Amp, and Room, with **M** (Mute) and **S** (Solo) under each bar and **Level match** at top right.
6. **OUT:** trims the final sum.

Everything stays phase-aligned automatically. When a loaded plugin or amp adds delay, Clean waits to match and Split Mix reports the exact delay to your DAW.

---

## Touch, mouse, and keyboard controls

- **Mix bars:** tap anywhere on the track to jump to a level. Drag up or down to move one bar, or drag sideways across all three bars to sweep them together. Tap the layer name under a bar to open its sheet (exact level, Pan, Width, Reset, MIDI learn).
- **In and Out bars:** drag relative to where you land (tapping never jumps your volume by surprise). Tap the bar to clear a clip light. Double-click or Option/Alt-click to reset to 0 dB.
- **Tiles (Filter, Drive, Tone, Cab, Size, Distance, Stretch):** drag vertically. Hold **Shift** for fine adjustment with zero jump. Double-click or Option/Alt-click to reset. Right-click (or press and hold on a touch screen) to open the control sheet for exact steps and MIDI learn.
- **A/B Morph and Room Send throws:** click or drag horizontally. Tap the value pill (or right-click) to open its sheet.
- **Switched-off panels:** when Amp or Room is off, its controls draw dim yet stay editable so you can dial settings before switching the panel back on. Controls marked **In plugin** (Room Size and Stretch when using your own reverb plugin) stay locked.
- **Help mode (`?`):** tap `?` in the header and hover or tap any control to read a plain-English explanation without changing any sound. The first time Split Mix opens on your computer, a short text at the top reminds you of it for a few seconds.
- **Noise Meld logo (top right):** tap to switch between Dark and Light themes. Split Mix starts in Dark. Open **Settings** (gear icon) to switch between **Screen** (default) and **Soft** styles, or to scale the window from 75% to 200%.

---

## A/B comparison and morphing

- Tap **B** in the **A/B MORPH** panel to create a second state copied from **A** (including different amp or reverb plugins if you want).
- Drag the **A/B Morph** slider to blend continuously between A and B. Controls glide smoothly, different amps crossfade equal-power, and different rooms use input-crossfade spillover so a ringing reverb tail finishes naturally when you click **A** or **B**.
- Undo and Redo in the header keep one history per side.

---

## Loading your own plugins and files

Tap the amp or room name button to open the picker:

- **Built in:** six neural amp captures and six real room recordings included with Split Mix.
- **Your plugins:** load any VST3 (Mac, Windows, Linux) or Audio Unit (Mac) effect plugin installed on your computer. Split Mix scans plugins in a separate helper process so a bad plugin never crashes your DAW. You can add custom VST3 folders in **Settings -> Plugin folders**.
  - Because a DAW cannot see knobs inside a hosted plugin, open **Settings -> Knobs for your own plugins** (or tap **Knobs** in the picker) to link up to 8 controls per slot to `Amp knob 1..8` and `Room knob 1..8` in your DAW.
- **From a file:** load `.nam` (Neural Amp Modeler) captures into Amp, or `.wav`/`.aiff` impulse responses into Room or Cab. Loaded files are stored inside your DAW project so projects stay portable across computers.

---

## Presets and MIDI learn

- **Presets:** click the preset name in the top bar to browse built-in and saved presets, save new presets, rename inline, or delete (with an Undo toast). User presets live in:
  - Mac: `~/Library/Audio/Presets/Noise Meld/Split Mix`
  - Windows and Linux: `Documents/Noise Meld/Split Mix/Presets`
- **Quick save:** hold **Option** (Alt on Windows and Linux) and click the preset name. Split Mix saves at once and shows a short message. On a built-in preset it saves a new copy, because a built-in preset cannot change. Cmd (Ctrl on Windows and Linux) works the same.
- **MIDI learn:** open any tile's sheet (right-click or press-and-hold) or any mix bar's sheet (tap its name), tap **Learn**, and move a MIDI knob or button. Manage or clear links in **Settings -> MIDI control**.

---

## Local CLI and AI agent control (`splitmix-ctl`)

Split Mix ships with an opt-in local command-line and MCP server tool (`splitmix-ctl`) that lets scripts or AI assistants read meters, adjust parameters, switch A/B, load presets, and even inspect or tweak plugins hosted inside Split Mix's Amp and Room slots.

- **Off by default.** Enable it in **Settings -> Local control -> Allow local CLI and AI control**.
- Uses local-only OS IPC (Unix sockets on Mac and Linux, owner-only Named Pipes on Windows). No network ports are opened and Split Mix never goes online.
- **CLI examples:**
  ```sh
  splitmix-ctl list
  splitmix-ctl meters
  splitmix-ctl set room_model Stairwell clean_level 75
  splitmix-ctl hosted-params amp --search gain
  ```
- **MCP server (Claude Desktop, Claude Code, Cursor, etc.):**
  ```json
  {
    "mcpServers": {
      "split-mix": {
        "command": "splitmix-ctl",
        "args": ["mcp"]
      }
    }
  }
  ```
  On Windows, use `"C:\\Program Files\\Noise Meld\\Split Mix\\splitmix-ctl.exe"`. On Mac GUI apps whose `PATH` omits `/usr/local/bin`, use `"/usr/local/bin/splitmix-ctl"`.

---

## Uninstalling

Uninstalling removes Split Mix and keeps your saved presets untouched:

- **macOS:** double-click `/Library/Application Support/Noise Meld/Split Mix/Uninstall Split Mix.command`.
- **Windows:** open **Settings -> Apps -> Installed apps** (or Add/Remove Programs) and uninstall **Split Mix**.
- **Linux (`.deb`):** run `sudo apt remove split-mix`.
- **Linux (`.tar.gz`):** run `./uninstall.sh` (or `sudo ./uninstall.sh --system` if installed system-wide).

---

## Known DAW and system notes

- **Extra outputs (outputs 3 to 8):** enable them in **Settings -> Extra outputs**. Some DAWs (such as Logic Pro and Ableton Live) only expose main stereo outputs 1 and 2 for effects; Bitwig and Reaper expose all 8.
- **macOS VST3 and CLAP keyboard focus:** Split Mix refuses keyboard focus on click so your DAW never loses its space bar. Typing works in the plugin picker search box and preset rename box; Tab/arrow navigation works in AU, Standalone, Windows, and Linux.
- **Windows SmartScreen:** a brand-new v1.0 release may still show a SmartScreen reputation notice on early downloads until Microsoft builds download reputation for the signed installer.
- **Linux runtime packages:** the `.deb` declares all required audio and graphics libraries automatically. For the portable `.tar.gz`, make sure ALSA, FreeType, fontconfig, X11, and OpenGL runtime libraries are installed.

---

## Support and license

Split Mix is free and open source under the **GNU Affero General Public License v3 (AGPLv3)** (`LICENSE`). Third-party notices and built-in sound credits live in `THIRD_PARTY.md` and inside **About -> Licenses and credits**.

The source code is at [github.com/NoiseMeldOrg/split-mix](https://github.com/NoiseMeldOrg/split-mix). New versions are on its [releases page](https://github.com/NoiseMeldOrg/split-mix/releases).

Support Noise Meld at [noisemeld.gumroad.com/l/split-mix](https://noisemeld.gumroad.com/l/split-mix).
