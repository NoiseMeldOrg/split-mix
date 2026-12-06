# Design

The authoritative UI specification is **`ui-bible.md`** in this folder. Read `ui-bible.md` first for current layout, color tokens, control states, touch rules, and verification steps.

The notes below keep the folder map and the historical record of how the look evolved from 2026-12-01 onward. Build the plugin to match `ui-bible.md` and the interactive pages in `mockup/built/`.

An independent reviewer checked the mockup on the same day. The review and what was done about it are in `reviews/`.

## See it

Open the pages in a web browser. They work with a mouse and with touch, and they need no internet.

| Page | What it shows |
|---|---|
| `mockup/built/1-plugin.html` | The plugin itself. You can use it: sweep the bars, tap Mute and Solo, switch themes, open the lists, the presets, the settings and About. It makes no sound. |
| `mockup/built/2-logo-colors-sound-path.html` | The logo, the colors, light and dark side by side, and the path the sound takes. |
| `mockup/built/3-controls-and-slots.html` | Every control at low, middle and high, the states of a mix bar, and the rules behind the controls. |
| `mockup/built/4-daw-midi-gestures.html` | The seven states of the Amp and Room panels, what the DAW can control, MIDI learn, the standalone app, and every touch and mouse action. |
| `mockup/built/5-screens-and-flows.html` | The first start, Help mode, bypass, a mono track and a morph on the main screen. Then the other screens: one layer, one tile, the cabinet, choosing a sound or a plugin, the knobs for the DAW, presets, the settings, About and the licenses. |
| `mockup/built/6-styles.html` | The two styles side by side, light and dark: Screen, the default, and Soft. A made-up sound moves the meters, the bars, the logo and the display. |

## What is locked

- **Layout:** the header (68), then four uninterrupted columns from header to bottom (656 tall, 12 gap at the bottom = 736 total): **In** (104), **A/B Morph** (338 by 90) above Amp (338 by 214), Room send (338 by 102) and Room (338 by 214), **Scope/Blend** (330 by 90) above Mix (330 by 554), and **Out** (104). Left to right in the order the sound travels. 960 by 736 at 100%. The gap between two panels is 12 everywhere.
- **The head of a panel** (Michael, 2026-12-05: "let's be consistent"): In, A/B Morph, Amp, Room send, Room, Mix and Out all have the same head. The head is a row 24 tall that starts 9 under the panel's top edge, so the middle of the name is 21 under the edge. The name starts 17 from the panel's left edge. A mark before the name (the dot of Amp and of Room, the arrow of Room send) takes 8, then 7 to the name. A note follows the name after 8, in 12 point gray: what is loaded, or "pre-fader". Keys and values sit at the right, 13 from the panel's right edge, with their middle on the middle of the name: the A/B value, Flip (28 tall) and the switch, Level match. The body starts 44 under the top edge in all seven panels, with no exception: that is 11 under the head and 8 under the tallest key in a head, the switch. What starts there is the thing you see: a bar, the A and B keys, the name row, the Clean and Amp labels. Under the last thing in a panel there is 9 or 10 to the bottom edge in the four short panels, and 13 in In, Mix and Out. Every name has the text color, in both styles. The display is not a panel and keeps its own small label (Michael: "the scope is different obviously"). In the mockup the head is `.ph` in `mockup/kit.css`. In the plugin it is `headRow` in `src/ui/Screen.cpp`. A new panel uses them, with no numbers of its own.
- **Rows line up** (Michael, 2026-12-05: "the layout should be consistent as much as possible"): a row in a panel goes from 13 inside the panel's left edge to 13 inside its right edge. That holds for the In and Out bars (78 wide), the A, slider and B row, the name row of Amp and of Room, the four tiles (13, 14 and 13 apart), the two throws, and the three mix bars (14 apart). The A/B slider and the name key under it are both 208 wide, 8 from the keys beside them. The name under a bar is 6 under the bar, and what follows is 6 under the name, on all five bars.
- **Keys in a row are 36 tall**: A and B, the arrows and the name in Amp and in Room, "Open plugin", and every raised key in a row of a sheet (minus and plus, "8 knobs", "Link", "Add a folder"). Each takes a touch 4 above and below, so 44 in all. Two keys one above the other are then about 10 apart. They were 44 tall and 2 to 5 apart, and in the Soft style their shadows joined. The keys in the header, Done, the keys at the foot of a sheet, M and S, and the tiles keep their size.
- **In a sheet**, a group's name, its notes and the text of its rows all start at the same place, 14 inside the sheet's body.
- **Columns never change width.** A long plugin name or file name is cut short with three dots. Test with a 60 character name.
- **Header:** in one row: the Split Mix logo and name (a tap opens About), the preset bar (up to 344 wide), then the keys in groups (Undo and Redo, Help and Settings, Bypass), and the Noise Meld logo at the far right. The gap is 14 points between groups and 6 inside a pair. The Split Mix logo is 40 points. Save is in the preset list. (A and B moved beside the display into the A/B Morph panel in phase 5b.)
- **Mix:** three tall bars, Clean, Amp and Room. Mute and Solo sit under each bar, as two round buttons named M and S, 4 points apart. The Clean icon is a flat line at 0%.
- **Gain:** Input trims the whole plugin before the split. Drive, in the Amp panel, pushes only the amp. Output is last.
- **In and Out:** each is one bar, 78 wide, the width of the panel's inside (83 until 2026-12-05) (Michael, 2026-12-04; before that a slim fader stood beside a meter). The meter fills the bar's track. The fader is a handle across the track, 10 tall, with a mark at 0 dB. The icon at the top is 44, as on a tile. The clip light is in the bar's top right corner. Under the bar, the name ("Input" or "Output") with the gain, and under that the meter's held peak, which is a readout and takes no touch.
- **One rule for all five bars** (In, Clean, Amp, Room, Out; Michael, 2026-12-04: "I want consistency"): every bar is drawn the same way. The handle is your setting. From the handle down to the bottom the track has a brighter shade. The meter in the track is the sound right now, on one scale (−60 to +6 dB), so the five can be compared. It can rise above the handle, and it is brighter under the handle and plainer over it. A line holds each column's loudest moment. One column for a mono sound, two for stereo, 4 apart, so each column sits on whole pixels. On In and Out the meter is green, yellow and red (`#17B88A` under and `#0E9470` over in the light theme, `#2CCB98` and `#17795F` in the dark one), and the shade is the pale green of the Clean bar for Input and `#E9EBF0` (light) or `#3A3C44` (dark) for Output. On a mix bar the meter is in the layer's color, with no yellow and no red, and it shows the layer as it is heard in the mix: after its bar, Mute, Solo, Level match and Output. Only the touch differs: an In or Out handle never jumps, and a mix bar is set at once by a touch and by a slide across all three.
- **Level match:** it makes up for the bars, Drive, Tone, Cab, the Filters and the room controls, so the mix is as loud as the input after the Input trim. A bar or Drive move is matched at once; any other change is matched after about half a second of sound (Michael, 2026-12-04: the first version needed 4 to 8 seconds, and he heard it). It never changes Input or Output while it works. A tap on its switch hands its gain to Output (off) or takes it back (on), so the level does not jump; DAW automation of the switch does not. With both at 0 dB, the plugin is as loud as when it is bypassed. It holds still for Mute and Solo, so a soloed layer is heard at its real level in the mix.
- **Mute, Solo and the switches:** Mute and Solo change only the mix. Each of the two panels has an on and off switch that stops its processor. With the Amp off, its Room send throw dims while the Clean throw stays active.
- **Amp panel:** Filter, Drive, Tone and Cab, in the order of the sound. Cab is off, 1x12, 2x12, 4x12 or the user's own cab file. Loading the user's own amp plugin turns Cab off. Going back to a built-in amp brings Cab back to what it was.
- **Filter:** one knob in the Amp panel and one in the Room panel, like a DJ filter. It starts in the middle, which is off. Turned up, it is a low cut from 20 to 500 Hz; in the Amp it sits before the amp. Turned down, it is a high cut from 20 kHz down to 1 kHz; in the Amp it sits after the amp, to tame its fizz. In the Room the whole Filter sits after the room. No switch, no resonance. The tile's name follows its side: Filter, Low cut or High cut.
- **Flip:** the Amp and the Room each have a Flip button in the panel's top row. It turns that layer's sound upside down, for a blend that sounds thin.
- **Mono and stereo:** Split Mix works on a mono track and on a stereo track. The amp runs in mono, or in stereo with two amps, chosen in the amp list. The meters show one column for a mono sound and two for stereo.
- **Pan and Width:** each layer has both, in its sheet. A panned layer says so under its level.
- **Bypass, undo, compare:** Bypass stays in time and does not click. Undo and redo work on the sound, and one gesture is one step. A and B hold two settings, and B starts as a copy of A.
- **Help:** a tap on ? turns Help on. Then a tap or a pointer on anything shows what it does, at the top, and nothing changes. The texts are `H` in `mockup/kit.js`.
- **Room panel:** Filter, Size, Distance and Tone. Size works for the built-in rooms and for a room file. With the user's own reverb plugin it is dim and says "In plugin".
- **Room send (phase 5c):** between Amp and Room sits a 338 by 102 `Room send` panel with two side-by-side horizontal throw faders. Its head has an arrow, the name and the note "pre-fader" ("Room is off" when the room is off). Each throw is drawn like the A/B Morph slider (Michael, 2026-12-05): a track 26 tall (150 wide), and a handle 12 wide and 26 tall. The track's corners are 8 in the Screen style and 13 in the Soft style, on both sliders. The throws are: **Clean** (green, 0% default) and **Amp** (orange, 100% default). Both feed the room before the Clean and Amp mix bars, support direct click/drag throws, Shift fine drag, double-click/Option-click reset, scroll wheel, A/B morphing, and MIDI learn via the value pill or right-click/hold. When Amp is off, only the Amp throw dims; when Room is off, both throws dim.
- **Logos:** the Split Mix logo is a loudspeaker dish with a notch for its throat, and three sound waves with round ends, one per layer. All of it is the Noise Meld orange, `#DF5F2F` (Michael's pick, 2026-12-04; before that it was a horn with one wave in each layer's color). It is our own drawing: do not copy a record sleeve. A tap on the Noise Meld logo switches between light and dark.
- **App icon:** the logo on a dark tile (`#22242C` to `#0E0F12`), with the margin Apple's icon grid asks for. At 32 pixels and less the icon has two thicker waves, because three blur. `assets/make_icons.py` makes the files.
- **Icons:** each control's icon redraws over the whole range of its value. The drawing code is `IC` in `mockup/kit.js`. The Amp bar's icon is a guitar amp: a box with a handle, a strip of knobs and a speaker, with sound waves that grow (Michael, 2026-12-04: "the amp icon should look like an amp"; before that it was a horn).
- **Style:** a theme is a set of colors (light or dark) plus a surface style. A new install starts in the dark theme, with a short text about Help one time (Michael, 2026-12-06; the rule is in `ui-bible.md`). The layout and the icons never change. **Screen** is the default (Michael's pick, 2026-12-02): a darker body with hard 1 point edges and a 1 point light line along the top of each panel and key; keys sit on a 2 point lip and sink onto it when pressed. Panel names are in Unbounded, 12 points, in capitals. The Mix panel and the display are dark screens in both themes, where the three layers glow in their colors. Values sit in small dark windows, in their layer's color. The meters of the five bars are in segments, like rows of lamps. **Soft**, the raised look of phase 3, stays as the second choice in Settings.
- **Meters:** green, then yellow from −12 dB, then red from −3 dB, on a scale of −60 to +6 dB. In and Out both, inside their bars: one column for a mono sound, two for stereo, 4 apart. A line holds the loudest moment for 1.4 seconds, then falls 30 dB a second, and the number under the name is that held peak. The line turns red in the red zone.
- **Mix bars:** drawn like the In and Out bars (see the rule above; until 2026-12-04 a bar had a pale fill with a line on top and a bright part that was a share of the level). Muted, silenced by Solo, or bypassed: the shade is gray, with no meter, and the handle stays. Switched off: a dashed outline at the level, with no handle.
- **Display and A/B Morph:** sit in the top 90 points of the two middle columns, framed by full-height In and Out rails. Above Amp and Room (338 by 90): the A/B Morph panel holds the `A/B Morph` heading, the crisp value window (`A`, `42%`, `B`), and a row with `A`, the horizontal crossfader (`208 x 44` touch zone, center tick at 50%, neutral fill, vertical handle), and `B`. Above Mix (330 by 90): the dark Scope/Blend display shows the wave of each layer (and the output) or the last 8 seconds of blend history; a tap switches. While mid-morph, bars and continuous tiles glide live, and Amp/Room panel notes show `"with <other>"` when A and B hold different sounds.
- **Logo:** the three waves of the Split Mix logo move with the three layers: Clean, Amp and Room, from the dish outward. Each wave rests at 45% and goes to 100% as its layer gets louder. Bypassed, the name and the whole logo are gray.
- **Fonts:** Outfit for text, Unbounded for the name. The files are in `mockup/fonts/`. Two text sizes on the main screen: 14 points for names and 12 points for values and notes. Nothing is smaller than 12.

## Touch rules

- Everything that can be tapped is at least 44 points tall at 100%. A small switch counts the invisible area around it.
- **Mix bars:** only the track takes a touch, plus 12 points above and below it. The icon, the name, the number and the gaps do nothing.
- **One bar, or all three:** the first 10 points of movement decide. Mostly up or down keeps the finger on that one bar until it lifts. Mostly sideways is a sweep, and every bar it crosses is set.
- **The name under a bar** is a button. A tap opens the sheet for that layer: exact steps for the level, the pan and the width, a reset, and MIDI learn. A long touch on a bar's track never opens a sheet.
- **Press and hold a tile**, or right click it, for its sheet: exact steps, a reset and MIDI learn. For Cab, the sheet is the list of cabinets. Double tap a tile to reset it.
- **Input and Output faders:** only the track takes a touch, plus 12 above it. Unlike a mix bar, a touch never jumps the level: the fader moves with the finger from where it is, so a tap can never make the sound suddenly loud. The name under a fader opens its sheet, like the name under a mix bar. A right click opens it too.
- **A tap on the In or the Out bar** clears its clip light. A tap changes no level, because the handle never jumps.
- **Sheets** all have one size (600 by 520) and one top edge, and stay open until Done.
- **Messages** show at the top, over the preset name, for 5 seconds. They never cover a control.

## Colors

Every state has a plain color. Nothing is made with a filter or with see-through paint, so each value can be copied into the plugin as it is. The source is the top of `mockup/kit.css`.

The colors every style shares:

| What | Light theme | Dark theme |
|---|---|---|
| Text and icons | `#2A2C34` | `#E7E8ED` |
| Small gray text | `#5F636F` | `#8A8D98` |
| A control that does nothing right now | `#B4B7C1` | `#4B4D56` |
| Clean and Input | `#0E9470` | `#2CCB98` |
| Amp | `#DF5F2F` | `#DF5F2F` |
| Room (icons, switch) | `#2F5FDF` | `#5C83F2` |
| Solo when lit, and the yellow of a meter | `#FFD42A` | `#FFD42A` |
| Warning light, and the red of a meter | `#E5484D` | `#E5484D` |
| Warning text | `#B4262C` | `#FF7A7F` |

The surfaces of each style:

| What | Screen light | Screen dark | Soft light | Soft dark |
|---|---|---|---|---|
| Background | `#CDD0D6` | `#0E0F12` | `#E3E5EA` | `#1B1C20` |
| Panel | `#DCDEE3` | `#17181C` | the background, pressed in | the background, pressed in |
| Key (tile and button) | `#EEF0F3` | `#2A2C33` | `#ECEEF2` | `#25262C` |
| Groove, switch track, meter | `#C2C5CC` | `#0A0B0D` | pressed in | pressed in |
| Edge (1 point) | `#A3A7B1` | `#050607` | none | none |
| Light line on top (1 point) | `#F7F8FA` | `#2B2D34` | none | none |
| Lip under a key (2 points) | `#9599A4` | `#050607` | none | none |
| Sheet | `#E4E6EA` | `#1D1E23` | `#E9EBEF` | `#25262C` |

The dark screens of the Screen style. In the light theme they are charcoal, not near-black (Michael, 2026-12-02: the black was too much next to the light body):

| What | Screen light | Screen dark |
|---|---|---|
| The Mix panel's screen, and the display's | `#2B2E36` | `#0A0B0E` |
| Their edge, and a 2 point line along the top inside | `#1B1D22` | `#000000` |
| A bar's key, its track | `#33363E`, `#20232A` | `#131418`, `#050608` |
| Keys on the screen (M, S, the switch) | `#383B44`, light line `#454852` | `#1C1D22`, light line `#26282E` |
| A muted bar on the screen | `#41444D` | `#2B2D33` |
| Display grid lines | `#353842` | `#16171C` |
| Text on the screen | `#E7E8ED`, small text `#8A8D98` | the same |
| The layers on the screen | as in the dark theme: Clean `#2CCB98`, Amp `#DF5F2F`, Room `#5C83F2` | the same |
| Segments of a meter (all five bars) | 5 lit and 2 that show what is behind (the shade under the handle, or the empty track) | the same |
| Glow | a lit switch knob, 8 points; a clip light, 9 points (the bars' meters have none since 2026-12-04) | the same |
| Value windows | `#2B2E36` (on the Mix screen `#20232A`), with a `#1B1D22` line along the top inside; `#62656F` when dim | `#0A0B0E`, with a black line along the top inside; `#4B4D56` when dim |
| A value's color | `#EF7A4C` (Amp), `#6F92F5` (Room), `#2CCB98` (Input, Clean) or `#E7E8ED` | the same |

The display across the top:

| What | Screen | Soft, both themes |
|---|---|---|
| Background | `#2B2E36` light, `#0A0B0E` dark | `#101114`, pressed in |
| Grid lines | `#353842` light, `#16171C` dark | white at 5.5% |
| Clean, Amp, Room | `#2CCB98`, `#DF5F2F`, `#5C83F2`, with a glow | the same |
| The sound going out | `#E7E8ED` | `#E7E8ED` |
| Its name | `#8A8D98` | `#8A8D98` |

A mix bar (2026-12-04: drawn like the In and Out bars). Its meter is brighter under the handle and plainer over it. The shade under the handle is the level you set. The handle is the text color. (In the Screen style the Mix panel is a dark screen, so its bars always use the dark colors, and the handle is the screen's text color, `#E7E8ED`.)

| Bar | Light: meter under, over | Light: shade | Dark: meter under, over | Dark: shade |
|---|---|---|---|---|
| Clean | `#17B88A`, `#0E9470` | `#A9D9CB` | `#2CCB98`, `#17795F` | `#1F4C40` |
| Amp | `#F0703E`, `#C4501F` | `#EDB9A3` | `#DF5F2F`, `#A14B29` | `#6B3824` |
| Room | `#4F7BF0`, `#2548B5` | `#AFC0F1` | `#5C83F2`, `#4161BE` | `#33457D` |

- **Muted, silenced by another layer's Solo, or bypassed:** the shade under the handle is gray (`#CBCED5` light, `#3A3C44` dark), there is no meter, and the handle stays. The bar's icon is the gray of the value under it (`#5F636F` light, `#8A8D98` dark and on the Mix screen). Until 2026-12-04 the icon was a dark tint of the layer's color, which could hardly be seen on the Mix screen.
- **Switched off:** no fill. A dashed outline at the level, and the word Off.

## Notes for the build

- Screen has only a few blurs: a lit switch knob and a clip light. Every surface is a plain fill with 1 point lines.
- In Soft, the soft shadows are the costly part. Draw each tile, groove and panel once into an image for each theme and window size, and reuse it. Draw the meters, the fills and the icons on top as plain shapes.
- The meters of the five bars, the logo's waves and the display move about 30 times a second while sound plays. Redraw only their own areas.
- Offer only the window sizes that fit on the screen.
- Take keyboard focus only when the user tabs in, so the plugin never swallows the DAW's space bar.
- Ramp every level change over about 30 ms, so a tap on a bar never clicks.

## The files

| File | What it is |
|---|---|
| `mockup/kit.css` | Sizes, colors and shadows for both themes, and the Screen style on top of the soft one. |
| `mockup/kit.js` | The mockup's parts: the icons, the plugin, the sheets, the settings, and the made-up sound that moves the meters and the display. |
| `mockup/*.body.html` | The content of each page. |
| `mockup/build.py` | Puts the files above into the pages in `mockup/built/`. |
| `mockup/shot.py` | Takes a picture of the mockup at the plugin's size, 960 by 736, in any theme, style or state, with Chrome and no window. For comparing the plugin with the mockup. `python3 design/mockup/shot.py --help` shows how. |
| `mockup/fonts/` | Outfit and Unbounded, under the SIL Open Font License. |
| `mockup/nm-logo-144.png` | A small copy of the Noise Meld logo, for the pages. |
| `assets/noise-meld-logo.png` | The Noise Meld logo at full size, for the plugin. |
| `assets/make_icons.py` | Makes the app icon files from the mockup's own drawing (`IC.appIcon` in `kit.js`): the two pictures in `resources/icons/` for the build, the vector files here, and a full square for a store page. Run it after a change to the logo. |
| `assets/split-mix-logo.svg`, `split-mix-icon.svg`, `split-mix-icon-small.svg` | The logo alone, the app icon, and the small app icon with two waves, as vector files. |
| `assets/split-mix-square-1024.png` | The logo on a full dark square, for a store page such as Gumroad. |
| `reviews/` | Reviews of the design, and what was done about each finding. |
| `content-permissions.md` | The amp captures and room recordings we may ship, and who said so. |
| `ideas/` | Ideas from Michael's other sessions. Not locked, and not in git unless Michael says so. |

## Change the design

1. Edit `mockup/kit.css`, `mockup/kit.js` or a `.body.html` file.
2. Run `python3 design/mockup/build.py`.
3. Open the page and check it in light and dark. For a picture, use `python3 design/mockup/shot.py out.png --theme dark --js "api.picker('amp',1)"`.
4. Commit the source and the built pages together.

The names of the built-in amps and rooms in the mockup are working names. The plugin lists in the mockup are examples from Michael's Mac mini.
