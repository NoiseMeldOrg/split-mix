# Split Mix UI Design Bible

The single source of truth for how Split Mix looks, lays out, responds to touch, mouse and keyboard, and behaves in every state. Follow this document for any UI work or review.

The interactive reference lives in `design/mockup/built/1-plugin.html` (source in `design/mockup/kit.css` and `design/mockup/kit.js`). The C++ implementation lives in `src/ui/`. When code and mockup disagree, fix the mockup first, rebuild it, then match it in C++.

---

## 1. Core principles

1. **Follow the sound left to right.** Input trims before the split, Amp and Room shape the parallel paths, Mix blends all three layers, and Output trims the sum.
2. **One rule per pattern.** Every panel shares one head. Every vertical meter bar follows one drawing rule. Every horizontal slider shares one track and handle. Every row of keys uses one height. Do not invent one-off sizes or exceptions.
3. **Nothing jumps by surprise.** Input and Output handles move relative to where the finger lands so a stray tap never blasts the monitors. Mix bars and Room send throws jump directly to a tap because they are performance controls.
4. **Touch-first, DAW-safe.** Every interactive target is at least 44 pt tall at 100%, with zero overlap between neighbors. Clicking in the plugin never steals the DAW's space bar.
5. **Four looks, one layout.** Screen and Soft, each in Light and Dark, are pure surface and color palettes. Coordinates, icon geometry, and interaction rules never change between looks.
6. **Plain language.** Labels, notes, toasts, and Help texts use short, everyday English. Say "Room is off" or "It did not load", not technical error codes.

---

## 2. Window, columns, and geometry

### Base canvas and scaling

- **Base size:** `960 x 736` pt at 100%.
- **Scaling:** one uniform scale transform from `75%` to `200%`. Settings offers only sizes that fit the current display.
- **Outer margin:** `24` pt left and right, `12` pt top and bottom.
- **Panel gutter:** `12` pt between any two panels, horizontally and vertically.
- **Fixed widths:** columns never resize for long text. Plugin and file names truncate with an ellipsis (`...`). Always test with a 60-character name.

### Header (`y = 0..68`)

One row of `44` pt tall controls at `y = 12..56`:

| Left to right | Notes |
|---|---|
| Split Mix logo (`40` pt) + `split mix` wordmark | Tapping opens About. |
| Preset bar (`x = 225.7`, width `344`, shared inset groove) | Previous (`44`), Preset name (`252`), Next (`44`). Save lives inside the Presets sheet. A held key and a click on the name saves at once (the quick save, section 6). |
| Undo, Redo | Paired `6` pt apart; `14` pt group gap. |
| Help (`?`), Settings (gear) | Paired `6` pt apart; `14` pt group gap. |
| Bypass | Standalone key; `14` pt group gap. |
| Noise Meld logo (`x = 892`, width `44`) | Far right. Tapping toggles Light and Dark. |

### Four full-height columns (`y = 68..724`, total height `656`)

| Column | X | Width | Panels (top to bottom, `12` pt gaps) |
|---|---|---|---|
| **In** | `24` | `104` | `IN` (`y = 68`, `h = 656`) |
| **Rig** | `140` | `338` | `A/B MORPH` (`y = 68`, `h = 90`), `AMP` (`y = 170`, `h = 214`), `ROOM SEND` (`y = 396`, `h = 102`), `ROOM` (`y = 510`, `h = 214`) |
| **Mix** | `490` | `330` | Scope/Blend display (`y = 68`, `h = 90`), `MIX` (`y = 170`, `h = 554`) |
| **Out** | `832` | `104` | `OUT` (`y = 68`, `h = 656`) |

### The unified panel head rule

All seven panels (`IN`, `A/B MORPH`, `AMP`, `ROOM SEND`, `ROOM`, `MIX`, `OUT`) use the exact same head geometry (`.ph` in `kit.css`, `headRow()` in `src/ui/Screen.cpp`). The Scope/Blend display is a screen, not a panel, and keeps its own small label at `(14, 8)` inside its frame.

| Measurement | Value | Meaning |
|---|---|---|
| Head top | `9` pt below panel top | Head row is `24` pt tall (`y+9 .. y+33`), centerline at `y + 21`. |
| Title left | `17` pt from panel left | If preceded by an `8` pt mark (Amp dot, Room dot, Room send arrow), the mark starts at `17` and the title starts `7` pt later (`+15` total). |
| Header note | `8` pt right of title | `12` pt muted text (loaded source, `"with <other>"`, `"pre-fader"`, or `"Room is off"`). |
| Right-side controls | `13` pt from panel right | Vertically centered on `y + 21`: A/B value (`24` tall), Flip (`28` tall) + Power switch (`30` tall, `10` pt gap), Level match (`32` tall). |
| Body start (`bodyTop`) | `44` pt below panel top | No exceptions across all seven panels (`11` pt below the head, `8` pt below the tallest head switch). |
| Bottom breathing room | `9` to `10` pt (short panels), `13` pt (tall columns) | Measured below the last visible element. |

### Inner rails and row alignment

Every body row runs edge to edge from `13` pt inside the panel's left edge to `13` pt inside its right edge:

- **In and Out rails (`104` wide):** bar is `78 x 524` (`x = 37` and `845`, `y = 112..636`). Name button sits `6` pt below (`y = 642`, `h = 44`). Held peak readout sits `5` pt below (`y = 691`, `h = 21`).
- **A/B Morph (`338` wide, inner `312`):** `A` (`44 x 36`), `8` pt gap, Morph slider (`208` wide, `26` pt track centered in `36` pt row), `8` pt gap, `B` (`44 x 36`).
- **Amp and Room selector row (inner `312`):**
  - Built-in: Previous (`44 x 36`), `8` pt gap, Name (`208 x 36`, aligned directly under the A/B slider), `8` pt gap, Next (`44 x 36`).
  - Hosted plugin: Name (`197.1 x 36`), `8` pt gap, `Open plugin` (`106.9 x 36`).
  - File / empty / missing / failed: single Name button (`312 x 36`).
- **Amp and Room tiles (inner `312`):** four `68 x 68` tiles (`radius = 17`) at `y = unitTop + 88.5` (`8.5` pt below the selector row), with gaps of `13`, `14`, and `13` pt (`x = 153, 234, 316, 397`) so every tile sits on whole pixels. Caption sits `6` pt below the tile; value sits `30.5` pt below.
- **Room send (`338 x 102`, inner `312`):** two `150` wide throw columns with a `12` pt gap (`x = 153` and `315`). Top label + value pill row is `19` pt tall (`y = 440..459`); track is `150 x 26` (`y = 463..489`).
- **Mix panel (`330 x 554`, inner `304`):** three `92 x 397` bars with `14` pt gaps (`x = 503, 609, 715`, `y = 214..611`). Name button sits `6` pt below (`y = 617`, `h = 44`). Round `M` and `S` buttons (`44 x 44`, `4` pt apart inside a pair) sit `6` pt below (`y = 667..711`).

### Key height rule

- **Row keys are `36` pt tall (`radius = 18`):** `A` and `B`, Amp/Room arrows, selector button, `Open plugin`, and every raised key inside a sheet row (`-`, `+`, `8 knobs`, `Link`, `Learn`, `Add a folder`, `About Split Mix`). Each adds `4` pt top and bottom touch slop (`44` pt total hit height), leaving `8` to `10` pt of clear air between stacked rows so Soft shadows never collide.
- **Standalone keys stay `44` pt tall:** header buttons, `Done`, sheet footer actions, `M`, and `S`.
- **Head keys:** `Flip` is `28` pt tall (`radius = 14`); switches are `54 x 30` (`radius = 15`).

### Sheets (`600 x 520`, centered at `x = 180, y = 60`)

- Every sheet shares one size, one top edge, and `radius = 24` over a dimmed veil (`Done` at top right, `x = 684.6, y = 76, 77.4 x 44`).
- Tapping the veil or pressing `Escape` closes the sheet. Otherwise it stays open until `Done`.
- Inside the scrollable sheet body, every group heading, explanatory note, and row label shares one left edge (`14` pt inside the body).

---

## 3. Styles, surfaces, and colors

Every visual state uses an explicit, flat color value (no CSS opacity filters or guessed blending) so C++ (`src/ui/Theme.cpp`) and CSS (`design/mockup/kit.css`) match exactly.

### The start look

A new install opens in **Screen, Dark** (Michael, 2026-12-06). It stays so until the user picks another look with the Noise Meld logo or in Settings (`LocalSettings::getTheme`, `S.theme` in `kit.js`). Light and Soft stay full looks: every rule in this document holds in all four.

### Two styles

- **Screen (default):** crisp hardware plates (`radius = 18`) with `1` pt borders, `1` pt top highlights, and raised keys on a `2` pt lip that sink `2` pt when pressed. Panel titles are uppercase `Unbounded` (`12` pt, tracking `0.07em`). `MIX` and the Scope/Blend display are dark screens in both Light and Dark themes. Values sit inside dark pill windows in their layer's color. All five vertical meters are segmented (`5` pt lit, `2` pt gap). Only two glows exist: a lit switch knob (`8` pt) and a lit clip LED (`9` pt).
- **Soft (secondary, selectable in Settings):** pressed-in panels (`radius = 22`) and raised tiles with cached dual-directional soft shadows (blurred once per size/theme/DPI scale into native images in `Shadows.cpp`). Panel titles are sentence-case `Outfit` (`14` pt, weight `500`), always in primary text color (`ink`). Meters are continuous bars without dark value windows.

### Shared semantic colors

| Role | Light | Dark |
|---|---|---|
| Primary text and icons (`ink`) | `#2A2C34` | `#E7E8ED` |
| Secondary text and labels (`muted`) | `#5F636F` | `#8A8D98` |
| Disabled / inactive (`dim`) | `#B4B7C1` | `#4B4D56` |
| Clean and Input accent | `#0E9470` | `#2CCB98` |
| Amp accent and Split Mix logo | `#DF5F2F` | `#DF5F2F` |
| Room accent (icons, switch, focus ring) | `#2F5FDF` | `#5C83F2` |
| Solo active and meter yellow (`-12` to `-3` dB) | `#FFD42A` | `#FFD42A` |
| Clip LED and meter red (`>= -3` dB) | `#E5484D` | `#E5484D` |
| Warning text (`red`) | `#B4262C` | `#FF7A7F` |
| Muted bar fill (`muteFill`) | `#CBCED5` | `#3A3C44` |

### Surface tokens by look

| Surface | Screen Light | Screen Dark | Soft Light | Soft Dark |
|---|---|---|---|---|
| Window background (`bg`) | `#CDD0D6` | `#0E0F12` | `#E3E5EA` | `#1B1C20` |
| Panel (`panel`) | `#DCDEE3` | `#17181C` | `#E3E5EA` (inset) | `#1B1C20` (inset) |
| Key / Tile (`tile`) | `#EEF0F3` | `#2A2C33` | `#ECEEF2` | `#25262C` |
| Inset track / groove (`well`) | `#C2C5CC` | `#0A0B0D` | `#E3E5EA` (inset) | `#1B1C20` (inset) |
| Edge (`1` pt) | `#A3A7B1` | `#050607` | `rgba(42,44,52,.07)` | `rgba(255,255,255,.05)` |
| Top highlight (`1` pt) | `#F7F8FA` | `#2B2D34` | white `95%` | white `5.5%` |
| Key lip (`2` pt) | `#9599A4` | `#050607` | shadow | shadow |
| Sheet surface | `#E4E6EA` | `#1D1E23` | `#E9EBEF` | `#25262C` |

### Dark screens and value windows (Screen style)

In Screen Light, dark screens and value windows use charcoal (`#2B2E36`) instead of near-black so they sit naturally beside the light chassis.

| Element | Screen Light | Screen Dark |
|---|---|---|
| Mix screen and Scope/Blend background | `#2B2E36` (edge `#1B1D22`) | `#0A0B0E` (edge `#000000`) |
| Mix bar key / track | `#33363E` / `#20232A` | `#131418` / `#050608` |
| Mix screen keys (`M`, `S`, switch) | `#383B44` (top `#454852`) | `#1C1D22` (top `#26282E`) |
| Mix muted fill | `#41444D` | `#2B2D33` |
| Value window pill (chassis / Mix screen) | `#2B2E36` / `#20232A` | `#0A0B0E` / `#0A0B0E` |
| Value window text: Clean / Amp / Room / Neutral | `#2CCB98` / `#EF7A4C` / `#6F92F5` / `#E7E8ED` | Same |
| Value window text: Dim / Clip warning | `#62656F` / `#FF7A7F` | `#4B4D56` / `#FF7A7F` |

### Vertical bar meter colors

On the Screen style's dark Mix panel, Clean, Amp, and Room bars always use the Dark column below.

| Bar | Light (meter under / over / shade) | Dark (meter under / over / shade) |
|---|---|---|
| Input | `#17B88A` / `#0E9470` / `#A9D9CB` | `#2CCB98` / `#17795F` / `#1F4C40` |
| Output | `#17B88A` / `#0E9470` / `#E9EBF0` | `#2CCB98` / `#17795F` / `#3A3C44` |
| Clean | `#17B88A` / `#0E9470` / `#A9D9CB` | `#2CCB98` / `#17795F` / `#1F4C40` |
| Amp | `#F0703E` / `#C4501F` / `#EDB9A3` | `#DF5F2F` / `#A14B29` / `#6B3824` |
| Room | `#4F7BF0` / `#2548B5` / `#AFC0F1` | `#5C83F2` / `#4161BE` / `#33457D` |

---

## 4. Typography and iconography

### Fonts (bundled TTF, SIL Open Font License 1.1)

- **Outfit** (`300`, `400`, `500`, `600`): all UI text, numbers, buttons, notes, and sheets.
- **Unbounded** (`300`): the `split mix` wordmark and Screen-style uppercase panel headings.

### Type scale

| Role | Font | Size | Notes |
|---|---|---|---|
| Sheet hero readout | Outfit 300 | `38` pt | Inside Layer / Tile control sheets |
| Wordmark (`split mix`) | Unbounded 300 | `18` pt | Header |
| Sheet title | Outfit 500 | `17` pt | Top of every sheet |
| Labels, keys, tile names, Soft headings | Outfit 400 / 500 | `14` pt | Main screen control labels |
| Values, notes, Screen headings, badges | Outfit 400 / 500 / 600 or Unbounded 400 | `12` pt | Hard minimum: never render text smaller than `12` pt |

All live numeric readouts use tabular alignment (no jitter while values change).

### Icons and logos

- **Dynamic control icons (`src/ui/Icons.cpp`, `IC` in `kit.js`):** every tile and bar icon redraws continuously with its parameter value (Clean sine amplitude flattens to a line at `0%`; Amp guitar-amp waves grow; Room nested squares grow; Filter tilts from high-cut to flat to low-cut; Drive waveshape clips; Cab shows off / 1x12 / 2x12 / 4x12 / custom).
- **Split Mix logo:** orange (`#DF5F2F`) loudspeaker dish with throat notch and three round-capped sound waves. Waves pulse from `45%` rest to `100%` with live Clean, Amp, and Room levels. Bypassed, both logo and wordmark turn gray.
- **App icon (`design/assets/make_icons.py`):** logo on a `#22242C` to `#0E0F12` tile. At `32` px and below, use the two-wave variant so the waves stay legible.
- **Noise Meld logo:** top-right `44 x 44` button that flips Light and Dark.

---

## 5. Control families and state matrix

### Five vertical meter bars (In, Clean, Amp, Room, Out)

All five share `drawBarMeter` and `drawBarHandle`:

- **Handle:** `10` pt tall rounded bar in `ink` with a subtle center line and `2` pt drop shadow.
- **Track shade:** brighter tint from handle to bottom showing the set level.
- **Live meter:** `-60` to `+6` dB scale, `1` column for mono, `2` columns separated by `4` pt for stereo (whole pixels: `27 + 4 + 27` on In/Out, `34 + 4 + 34` on Mix). Brighter below the handle, plainer above it. Peak-hold line stays `1.4` s, then falls `30` dB/s.
- **In and Out only:** yellow above `-12` dB, red above `-3` dB, clip LED in top-right corner, held-peak readout below the name turns red on clip until the bar is tapped.
- **Mix bars only:** meter shows the layer **as heard in the mix** (post-fader, Mute, Solo, Level match, and Output), in the layer's color with no yellow/red zones.

### Three horizontal sliders (A/B Morph, Clean room send, Amp room send)

All three share one track and handle (`sliderTrackHeight = 26`, `sliderHandleWidth = 12`, `paintSliderHandle`, `sliderTrackRadius = 8` in Screen / `13` in Soft):

- **A/B Morph:** `208 x 26` track with `50%` center tick, neutral `outFill`, centered inside a `44` pt hit area.
- **Room send Clean / Amp:** `150 x 26` track, `clean` / `amp` tinted fill, `44` pt hit area directly below its `19` pt label/value row.

### State behavior matrix

Every control must obey this table so no two panels contradict each other:

| State | Visual appearance | Interactive? | Audio effect |
|---|---|---|---|
| **Active** | Full layer color; live meters and waves | Yes | Normal processing |
| **Muted (Mix layer)** | Gray shade under handle, handle stays, gray icon, no meter | Yes (bar, M, S, name sheet all work) | Layer silenced in main mix; Amp still feeds Room pre-fader; Level match holds steady |
| **Silenced by another layer's Solo** | Same as Muted; Soloed layer's `S` lights `#FFD42A` | Yes (Mute wins over Solo) | Only soloed, non-muted layers play; Level match holds steady |
| **Bypassed (global)** | Header `Bypass` lit; logo + wordmark gray; all three mix bars show gray shade with no meters | Yes (all controls remain editable) | Latency-compensated dry sound, click-free fade |
| **Panel switched Off (Amp or Room)** | Panel dot gray; Mix bar shows dashed outline at level, no handle, `"Off"` under name; Room send shows `"Room is off"` when Room off (or dims Amp throw when Amp off); tiles and throws draw dim | **Yes (dimmed, not locked):** Mix bar, Room send throws, value pills, and applicable Amp/Room tiles stay editable so you can dial settings before switching the panel on | Processor stopped; Layer silent; Level match compensates |
| **Not applicable (`In plugin`)** | Tile icon, label, and value dimmed; value reads `"In plugin"` (Size and Stretch when a hosted reverb is loaded) | **No (locked)** | Parameter has no effect on the hosted plugin |
| **Mid-morph (`0% < A/B < 100%`)** | Bars, continuous tiles, and Room send throws glide live to morphed values; Amp/Room header note shows `"with <other>"` when A and B hold different sounds | Yes (editing modifies active side; tapping `A`/`B` snaps to `0%`/`100%`) | Continuous controls interpolate; differing slots crossfade equal-power |
| **Slot Empty / Missing / Failed** | Empty: muted prompt (`"Choose an amp"`). Missing/Failed: warning red name, `"Not installed"` / `"It did not load"`, Replace action in list | Yes (power switch opens picker when slot cannot play) | Slot silent; never crashes or blocks other layers |

---

## 6. Touch, mouse, and keyboard contract

### Touch targets and hit-testing

1. **44 pt minimum height:** every tappable control is at least `44` pt tall at 100% (counting invisible touch slop). Readouts that are not controls (In/Out held-peak numbers) ignore pointer input.
2. **Zero pairwise overlap:** sibling touch areas on the main screen and in every sheet must not overlap. Use asymmetric slop (`setSlop(left, top, right, bottom)`) where head controls sit above `36` pt rows, and keep `UiTests`'s pairwise overlap check passing.
3. **Scroll cancellation:** inside scrollable sheets, moving a finger or stopping a gliding list cancels the tap so controls never fire on scroll release.
4. **Windows touch:** request native Windows multi-touch (`usesWindowsMultiTouch`) on plugin, CLAP, and standalone windows so long touches never turn into right-clicks.

### Gestures by control family

| Control | Tap / Click | Drag | Fine drag | Reset | Open sheet | Scroll wheel |
|---|---|---|---|---|---|---|
| **Mix bar track** | Jumps to level (track + `12` pt above/below only; icon/name/gaps ignore touch) | First `10` pt locks vertical (one bar) or sideways (sweep all three) | Hold `Shift` (incremental, zero jump) | Double-tap/Option-click in sheet or on bar | Tap layer name under bar (never long-press track) | Adjusts bar (`Shift` = `0.25x`) |
| **In / Out bar track** | Clears clip LED; **never jumps level** | Relative from touch point (track + `12` pt above only) | Hold `Shift` (incremental, zero jump) | Double-click or Option/Cmd-click | Tap `Input`/`Output` name or right-click | Adjusts gain (`Shift` = `0.25x`) |
| **Tile** | No jump | Vertical drag (`Cab` steps built-in choices) | Hold `Shift` (incremental, zero jump) | Double-click or Option/Cmd-click | Right-click (mouse) or `550` ms hold (touch/pen only) | Adjusts value (`Shift` = `0.25x`) |
| **A/B Morph & Room send throws** | Mouse click jumps directly to value; touch drags smoothly | Horizontal drag | Hold `Shift` (incremental, zero jump) | Double-click or Option/Cmd-click | Tap value pill, right-click, or `550` ms touch/pen hold | Adjusts value (`Shift` = `0.25x`) |

### The quick save (preset name)

- A tap or a plain click on the preset name opens the Presets sheet.
- **Option-click or Cmd-click** (Alt-click or Ctrl-click on Windows and Linux) on the preset name saves at once, with no sheet (Michael, 2026-12-07, after the same gesture on the Save button of PluginGuru Unify). It is the same pair of held keys as the reset gesture on tiles and bars (`Button::onAltClick`).
- It does what `Save` in the sheet does and shows the same top toast: your own preset is saved over its file (`Saved "<name>".`), and a built-in preset gets a new copy (`Saved as "<name> 2". Rename it in the preset list.`).
- A held key comes with the mouse event, so it works where the plugin takes no keyboard focus (VST3 and CLAP on the Mac). A touch has no held key: touch saves in the sheet. In Help mode the click only explains the preset.

### Keyboard, focus rings, and Help mode

- **DAW space bar protection:** `EDITOR_WANTS_KEYBOARD_FOCUS` is `FALSE`, and no control takes keyboard focus on a mouse click. The root screen consumes no keys when no sheet is open, so the DAW keeps transport shortcuts.
- **One keyboard exception:** while a sheet's `SearchBox` is active, it accepts typed text (using an `NSEvent` local monitor on macOS VST3/CLAP) and returns keys to the DAW on Escape, Return, closing the sheet, or clicking outside.
- **Tab navigation:** Tab steps into controls and stays trapped inside an open sheet. Escape closes the active sheet.
- **Focus rings and Help outlines:** drawn `4` pt outside each widget's **visible** `focusBox()` with `focusRadius() + 4` (`2` pt stroke in `roomLine`), never around oversized invisible touch slop. Hovering non-control header text (like `"pre-fader"`) in Help mode must not highlight a neighboring control.

---

## 7. Feedback, copy, and motion

- **Value bubble:** floats above an actively dragged control (`23` pt tall, `ink` background, `bg` text) and hides `900` ms after release.
- **Top toast:** centered over the preset bar (`x = 397.7`, max width `480` pt), stays `5` s (or while Help is on), passes clicks through unless it carries an action (such as Undo delete preset), and never covers a control.
- **Help mode (`?`):** glass overlay intercepts all taps and hovers (except `?` itself), outlines the hovered control's visible shape, and displays its plain-English explanation from `src/ui/Help.cpp` (`H` in `kit.js`). Nothing changes while Help is on.
- **The first start:** on a computer where Split Mix has not had its first start, a window that shows opens with one short text in the top toast: `New here? Tap ? and point at anything to read what it does.` (Michael, 2026-12-06). The controls work from the first moment, and Help itself starts only with a tap on `?`. The text stays for ten seconds, passes clicks through like every toast, waits if another message is up, and gives way to a newer message or to Help. The first start is done when the text was on a window that shows for two seconds. The settings file then remembers it (`firstStartDone`, written at once), and every later window, in any project, opens with no text. Two cases do not use up the first start: an editor that a DAW makes and never shows, and a window that a host makes and throws away at once. If the settings cannot be saved, there is no first start text. The code is `Screen::firstStartStep`, `firstStartHint` in `src/ui/Help.cpp` (`HINT0` in `kit.js`) and `LocalSettings::firstStartPending` / `finishFirstStart`. A first version turned Help mode on at the first start. Michael dropped it the same day: while Help is on the controls do not move, and a new user can take that for a broken plugin.
- **Cadence:** UI polls atomics at `30` Hz (`Screen::tick`) and repaints only changed regions. Audio thread never allocates, locks, or calls UI code.

---

## 8. Workflow and verification checklist

For every UI change:

1. **Mockup first:** edit `design/mockup/kit.css`, `kit.js`, or `*.body.html`, then run `python3 design/mockup/build.py`.
2. **Measure:** check coordinates and gaps with `python3 design/mockup/measure.py`.
3. **Inspect all four looks:** capture Screen Dark, Screen Light, Soft Dark, and Soft Light with `python3 design/mockup/shot.py --scale 2`.
4. **Implement in C++:** update `src/ui/` to match exact coordinates, radii, colors, and slop.
5. **Run automated checks:**
   - `ctest --test-dir build --output-on-failure` (including `UiTests`'s 44 pt minimum height, no click-to-focus, and zero sibling touch-overlap audits).
   - `build/SplitMixUiTests_artefacts/Release/SplitMixUiTests --shots <folder>` and compare against the mockup shots in all four looks.
   - `scripts/install-local.sh` and `scripts/check-local.sh` (`pluginval` strictness 10 VST3 & AU, plus `auval`).
6. **Independent review:** have a separate reviewer run `juce-review` and inspect both code and screenshots before shipping.
