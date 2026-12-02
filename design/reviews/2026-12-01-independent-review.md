# Independent UI review, 2026-12-01

The look is right and the layout is easy to read, but the mockup is not ready to build from yet. The mix bars are the heart of the plugin, and a finger can wreck a level by accident in four different ways. A long plugin name pushes the Out panel off the window, eight kinds of control are too small for touch, and the built pages do not show the locked fonts. All of it can be fixed without touching a locked decision. I looked at screenshots of test pages and read `kit.js` and `kit.css`. The touch results come from simulated touches, not a real finger.

## What works

- The panels follow the sound from left to right, and the eye lands on the three bars. Nothing overlaps or clips in the default state, in light, dark or at 75%.
- The bars are big: 92 px wide with 243 px of travel. One sweep at mid height set all three to 50%.
- Mute and Solo read at once when lit, in both themes. Solo is dark text on yellow at 9.75 to 1.
- A missing plugin is clear: a red name, "Not installed", and the bar says Off. Empty looks different from missing.
- The value sits under each name, so a finger on the control does not hide it.
- The Tone, Cab and Clean icons say what they mean at tile size. The dark theme has good text contrast.

## Must fix

### 1. A stray touch near a bar wipes its level

**Where:** the Mix panel. `kit.js` lines 322 to 335.

**What is wrong:** The whole area under the Mix header takes touches, not only the three tracks. In my tests a tap on the word "Amp" set Amp to 0%. A tap on "35%" under Room set Room to 0%. A tap 2 px above the Amp Mute button, or 2 px to its left, set Amp to 0%. A tap in the 8 px gap between Clean's Solo and Amp's Mute set Clean or Amp to 0%. A tap on a bar's icon set that bar to 100%. The zero zone is a band 65 px tall between each track and its buttons.

**Why it matters:** A near miss on Mute should do nothing. Here it erases the level, and there is no undo. With Level match off, a tap on an icon is a jump to full level.

**Suggested fix:** Let only the track take touches, plus 12 px above and below it so 0% and 100% stay easy to reach. The name, the percent, the icon and the gaps do nothing. Give Mute and Solo an invisible touch area that fills the gaps around them.

### 2. A drag slips into the next bar, and double tap fights with touch

**Where:** the mix bars. `kit.js` lines 328 to 337.

**What is wrong:** Nothing ties a drag to the bar it started on. I started a drag on the centre of Amp, moved up 40 px and drifted 55 px right. Room jumped from 35% to 76%. Starting 25 px right of centre, a 30 px drift was enough, and Room went to 85%. Double tap has two faults of its own. The first tap already sets the bar, so a double tap near the top sent Clean to 96% before it came back to 70%. And any second touch within 320 ms counts as a double tap. So "tap, then touch again to adjust" snaps the bar to its default and ignores the drag.

**Why it matters:** The sweep is the best idea in the design. The same gesture must not also spoil a careful move on one bar. A reset that first plays 96% will be heard.

**Suggested fix:** Decide the gesture in the first 10 px. If the finger moves mostly up or down, stay on that bar until it lifts. If it moves mostly sideways, it is a sweep. Move reset off the bar: a double tap on the layer's name under the bar resets it. Ramp each level change over about 30 ms in the sound engine.

### 3. A long plugin name pushes Mix and Out off the window

**Where:** the Amp and Room panels. `kit.css` line 53 (`.grid`) and line 90 (`.rigcol`).

**What is wrong:** The middle column grows with the name. "UADx Showtime 64 Tube Amp" is in the mockup's own plugin list. It made the column 367 px wide instead of 338, and the Out panel ended at 964.6 px in a 960 px window. A 42 character name made the column 469 px. The whole Out panel, with the Output tile and its meter, left the window. Its right edge was at 1067 px.

**Why it matters:** Real plugin names and file names are long. The design has never been seen with one, so there is no rule yet for cutting a name short.

**Suggested fix:** In the mockup, write the column as `minmax(0,1fr)` in both grids, so the name cuts off with three dots. Add the rule to `design/README.md`: columns never change width, and the name and the maker line cut off. Test with a 60 character name.

### 4. Eight kinds of control are too small for a finger

**Where:** the whole screen. `4-daw-midi-gestures.body.html` line 63 says "Small buttons are 34 to 38 points tall at 100%".

**What is wrong:** That sentence is not true. Eight kinds of control are shorter than 34 px, and Mute and Solo only just reach it. Measured at 100%, in px:

| Control | Size |
|---|---|
| Clip light | 12 by 12 |
| Amp and Room switches | 42 by 24 |
| Arrows beside the amp and room name | 30 by 26 |
| Chip between the panels | 26 tall |
| Settings switches | 46 by 26 |
| MIDI number buttons | 61 by 28 |
| Level match | 30 tall |
| Preset arrows | 34 by 30 |
| Mute and Solo | 44 by 34, 4 px apart |

At 75%, Mute and Solo are 33 by 25.5 and the name arrows are 22.5 by 19.5. A bigger window does not rescue this. 200% is 1920 by 1256, which does not fit a 1080p screen. At 150% the clip light is still 18 px.

**Why it matters:** Touch is one of the main goals, and common touch guidance asks for 44 to 48 px. The switches and the arrows are what a player taps to compare sounds, and they are among the smallest things on the screen.

**Suggested fix:** Set a floor of 44 by 44 at 100% for anything tappable, counting invisible padding. The room is there: the "split mix" name band takes 58 px of height. Move the name into the header row, beside the Noise Meld logo. Spend the height on Mute and Solo at 44 tall, a 36 px chip, and bigger switches and arrows. Let a tap anywhere on a meter clear its clip light. Then correct the sentence on page 4.

### 5. The built pages do not show the locked fonts

**Where:** `build.py` line 33 and `kit.css` line 1.

**What is wrong:** `build.py` puts its page colors ahead of `kit.css` in one style block. The font `@import` is then no longer the first rule, so the browser ignores it. I checked: the built pages load 0 font faces. With the import moved to the top they load 18, and the look changes. The "split mix" name with its logo is 155 px wide in the built page and 194 px in Unbounded. "noise meld" is 71 px against 87.

**Why it matters:** These pages are what the code must match. Today they show the system font, not Outfit and Unbounded, so every width read from them is wrong. They also need the internet to show fonts at all.

**Suggested fix:** Put the two font files inside the built pages as base64, so the pages work offline. The quick version is to write `{css}` before `{page}` in `build.py`. Rebuild, then look at both themes again, because every label changes width.

## Should fix

### 6. Off and muted bars look the same, and both hide the level

**Where:** `kit.css` lines 158 to 162.

**What is wrong:** A muted bar and a switched off bar both turn pale gray. Contrast is written as a ratio, and higher is easier to see. A muted Amp or Room fill is 1.1 to 1.5 to 1 against its track. An off fill is 1.1 to 1.2 to 1. In the dark theme I could not tell the off Amp bar from the muted Room bar, apart from the small word "Off" and the lit Mute button. A bar dimmed because another layer is soloed looks the same again. The colored dot beside "Amp" or "Room" also stays lit when the panel is off.

**Why it matters:** Someone opens an old session and a layer is silent. Three causes look alike. And a muted bar should still show its level, because that level comes back on unmute.

**Suggested fix:** Muted: keep the layer's color at about half strength, and keep the white top line at full strength. Off: an empty track with a dashed outline where the fill would be, and "Off". Gray the dot when the panel is off. Write the muted and off colors as plain values for each theme.

### 7. Small gray text is too faint in the light theme

**Where:** `kit.css` line 5 (`--muted:#7F8390`), line 119 (red) and line 192 (orange text).

**What is wrong:** Small text wants 4.5 to 1 or more. In the light theme the gray is 3.0 to 1 on the background. That gray carries every value at 11.5 px, "In", "Mix", "Out", the maker line and the notes in the sheets. It is 3.26 to 1 on a tile, for Mute and Solo at 12 px and "pre-fader" at 10.5 px. The red name of a missing plugin is 3.11 to 1. The orange "Move a knob" is 2.87 to 1. The tick marks beside the bars are 1.4 to 1, so they are close to invisible. The dark theme is fine at 5.14 and 4.56 to 1. The main screen also uses eight text sizes between 10.5 and 14.5 px.

**Why it matters:** The values are what a player reads while playing, often in a bright room or at arm's length from a touch screen.

**Suggested fix:** In the light theme use `#5F636F` for gray text. It gives 4.76 to 1 on the background and 5.16 on a tile. Use `#B4262C` for red text in light (5.12 to 1). Keep orange for icons and dots, not for words. Make 12 px the smallest text, and cut the sizes to four. Double the strength of the tick marks or drop them.

### 8. Tappable things look like labels, and two icons say the wrong thing

**Where:** the name field in each panel, the chip, and the header icons (`kit.js` lines 88 and 90).

**What is wrong:**
- The amp or room name opens the list, but it looks like plain text in a groove. With a plugin loaded the arrows go away. The only button left is "Open", which opens the plugin's own window. Nothing on screen says how to change the plugin.
- The chip between the panels is a button but looks like a label. Its one raised part is the "pre-fader" pill, which looks like a switch between pre and post. A tap there adds the clean sound instead.
- The Settings icon is a circle with eight rays. It reads as a sun, so as "light or dark". The real theme switch is the Noise Meld logo, which has no hint.
- The Save icon is an arrow into a tray. That is the download symbol.
- The dim Size tile gives no reason, and still shows "50%" for a value that does nothing.

**Why it matters:** The goal is a screen that needs no manual. These are the places where a new user will get stuck or guess wrong.

**Suggested fix:** Put a small down arrow after the name, and rename "Open" to "Open plugin". Make the whole chip a raised button and turn the pill into plain text. Draw a gear with teeth. Use the word "Save" or a disk. Under the dim Size tile, show "In plugin" in place of "50%".

### 9. The sheets hide, jump and mislabel

**Where:** `kit.css` lines 167 to 184 and `kit.js` lines 233 to 282.

**What is wrong:**
- Settings holds 785 px of content in a 472 px view, so 40% is hidden. One cut off line is the only sign that it scrolls. Window size and Theme come last. Window size is the one setting touch users need most.
- The picker changes height with each tab and stays centred, so the tabs move. The tab row sits 134 px from the top on Built in, 212 on Your plugins and 264 on From a file. Your finger is no longer on the tabs.
- Picking a row loads it and closes the sheet. So "Done" never confirms anything, and trying three sounds means opening the sheet three times.
- The check mark in the Room list is orange, the Amp color (`kit.css` line 182).
- In the dark theme the sheet and the dimmed plugin behind it are 1.05 to 1 apart, so the sheet's edge is hard to see. In the light theme the sheet has a white glow.
- Your plugins shows three or four rows. A real plugin folder has hundreds, and Split Mix cannot know which are amps. There is no search and no "scanning" state.

**Why it matters:** The picker is the path to the feature that sets Split Mix apart, the user's own plugins.

**Suggested fix:** Give every sheet one fixed size and pin its top. Order Settings as Window size, Theme, The room hears, Extra outputs, MIDI. Fade the bottom edge when more is below. Keep the picker open after a pick, so Done means done. Use the panel's color for the check mark. In dark, put the sheet on the tile color and darken the backdrop to 50%. Add a search field and a Recent group to Your plugins.

### 10. Flows the mockup names but does not draw

**Where:** `kit.js` lines 352 to 354 (presets), the notes in Settings, and page 4.

**What is wrong:** The design is locked, yet these have no screen:
- The preset list, save as, rename, delete, and a mark for unsaved changes. In the mockup Save overwrites at once, and one tap on a 34 by 30 arrow loads the next preset with no way back.
- Typing a value. Page 4 says "planned".
- The "Link" button that Settings tells the user to tap. It does not exist anywhere.
- MIDI learn for "every other control", and how to clear a link.
- The audio and MIDI part of Settings for the standalone app.
- "Licenses and credits".
- A plugin that is still scanning or fails to load.
- The Empty and From a file states on page 4. It shows four of the six states in the PRD.

**Why it matters:** Whoever builds these will invent them, each in its own style. Typing on a touch screen needs thought before code.

**Suggested fix:** Add a fifth design page with a rough screen for each. Do the preset sheet first, because one stray tap can lose a sound. Keep the edited settings in memory, so stepping back to a preset brings them back.

### 11. Four icons stop changing, or say little

**Where:** `kit.js` lines 25 to 46 and 55 to 59.

**What is wrong:**
- Drive is close to a square wave at 0 dB, its default. From 0 to +24 dB it hardly changes. All the movement is between -24 and 0.
- Input shows one arrow from -24 to -12 dB with no change, and three arrows from about +17 dB up with no change.
- The Room bar icon at its default of 35% is a square about 18 px across with a dot inside. It reads as a stop button, and it is a third the size of the horn beside it.
- Tone at Flat is a single dash.

**Why it matters:** "Icons that change as the values increase and decrease" is one of the stated goals. Drive misses it over half its range, and at the default it shows heavy clipping that is not there.

**Suggested fix:** Drive: use `g = 0.35 + 9*v*v*v`, which gives a gentle rounding at 0 dB and the square at +24. Input: let each arrow grow with the value, so there is no dead range. Room: always draw the outer wall at full size and add the inner echo lines as the level rises. Tone: keep the faint dashed centre line and add a small pivot dot, so Flat reads as a level shelf.

### 12. The shadows and CSS effects need a build plan for JUCE

**Where:** `kit.css`, the shadows on lines 34 to 175 and the filters on lines 150 to 162.

**What is wrong:**
- The main screen has 47 elements with shadows and 90 shadow layers: 48 outer and 42 inset. JUCE has no inset shadow of its own, and blurred shadows are slow when drawn on every frame. The meters and icons redraw all the time. I did not measure this in JUCE.
- Muted, off and dim looks are made with CSS `grayscale` and `opacity`. The fills are see-through gradients. So there are no final colors to copy.
- At 75% the small text is 7.9 px ("pre-fader"), 8.6 px (values) and 9 px (Mute and Solo).
- Arrow keys, M and S need keyboard focus. In a DAW, a plugin that takes focus on a click can swallow the space bar. I could not test this.

**Why it matters:** These are the parts most likely to come out slow, or to look different from the mockup.

**Suggested fix:** Draw each tile, groove and panel once into an image for each theme and window size, and reuse it. Draw meters, fills and icons on top as plain shapes. A JUCE module such as melatonin_blur caches drop and inner shadows; I have not tried it. Add a table of final colors to `design/README.md` for normal, muted, off and dim in both themes. Offer only the window sizes that fit the screen. Take keyboard focus only when the user tabs in.

## Could improve

### 13. Messages vanish, and loudness gives little warning

**Where:** `kit.css` line 194, `kit.js` line 228, and the Out column.

**What is wrong:**
- A toast lasts 2.4 seconds. It sits over the values under the Room tiles and the bottom 8 px of Mute and Solo. The longest one is 90 characters and 632 px wide.
- That toast is the only notice that loading a plugin turned Cab off. Nothing stays on screen to say why. Not every plugin loaded here has its own cabinet.
- With Level match off I drove the output to +19.1 dB. The only alarm was the 12 px light. The number stayed gray, and the meters have no scale.
- Level match shows nothing about what it is doing. By the PRD's rule, only the balance of the bars matters while it is on. So all three at 100% should sound like all three at 40%, and the percent numbers suggest otherwise. This comes from the rule, not from sound.

**Why it matters:** The user should never have to guess why the sound changed.

**Suggested fix:** Show toasts over the preset name for 5 seconds. When a plugin turns Cab off, say so in the gray line beside "Amp". Turn the Out number red while the clip light is on. Beside Level match, show the gain it adds, such as "+4 dB".

### 14. Wording

**Where:** the main screen and the sheets.

**What is wrong:**
- "pre-fader": the screen calls them bars, so there is no fader.
- "clean sound" on the chip, "clean synth" in Settings.
- "Universal Audio, 0.7 ms": nothing says what the 0.7 ms is. The same number sits unlabeled in the picker.
- "Tap the name to load one" sits over a field that reads "No amp loaded". There is no name there. Mouse users also do not tap.
- "Leave this slot empty": "slot" appears nowhere else. To the user, empty and off do the same thing.
- "Distance 9 ms": a distance given as a time.
- "Every other control can be learned too" does not say how.
- The chip still says "Room hears the amp" when the Room is off.
- About: "a small gift helps pay for the signing fees" uses "helps" twice in one sentence, and "signing fees" means little to a musician.

**Why it matters:** Each one is small. Together they decide whether the screen needs a manual.

**Suggested fix:** Use "before the Amp bar", "clean sound" everywhere, "adds 0.7 ms", "Choose an amp" as the text of the empty field, and "Remove the amp". Show Distance as "9 ms away" or in metres (9 ms is about 3 m). Gray the chip when the Room is off.

### 15. The mockup, the README and the PRD disagree in small ways

**Where:** `kit.css` lines 16, 97 to 100 and 117; `kit.js` lines 157, 250, 260 and 365.

**What is wrong:**
- The dark theme uses a second blue, `#5C83F2`, for the Room icon, dot, switch and logo wave. The README and the PRD list only `#2F5FDF`. So in dark, the Room fill and the Room icon are two blues. The fill in the locked blue is only 2.6 to 1 against its track at the bottom and 1.75 at the top.
- The red `#E5484D`, for the clip light and a missing plugin, is in neither color list.
- Picking a built-in amp from the list turns Cab from Off back to 2x12 without a word. Stepping with the arrows leaves it Off. The PRD has no such rule.
- Size goes dim for a plugin but stays live for a room file. The PRD says Size sets "how long the built-in room rings".
- `kit.css` still styles an older round power button, `.pw`, that nothing uses.
- Settings shows MIDI numbers 20 to 27 already set, and the Clean and Amp extra outputs switched on. Nothing says whether these are the defaults.
- Settings offers Light, Dark and Follow the system. The logo flips between two. Nothing says what the logo does when Follow the system is on.

**Why it matters:** The build will copy whichever source it reads first.

**Suggested fix:** Add `#5C83F2` and `#E5484D` to the color lists, and use the lighter blue for the Room fill in dark. Make Cab keep its setting across built-in amps, by list or by arrow. Say what Size does to a room file. Delete `.pw`. Show the MIDI numbers as "Not set" and the extra outputs as off, unless they are meant as defaults.

## Checked and fine

- Default light and default dark at 100%: nothing overlaps, clips or runs out of room.
- 75% (720 by 471) in both themes, and Settings at 75%: the layout holds. Only the small text suffers.
- A hosted plugin in each panel: the maker line, the Open button and the dim Size tile all show.
- Amp off and Room off: the panel dims, the switch moves, the bar says Off, and the chip changes to "Room hears the clean sound".
- Mute, Solo and both together: Mute wins over Solo, and more than one layer can be soloed.
- Level match off with hot levels: both clip lights latch and show red in both themes.
- Empty and missing panels in both themes.
- All three picker tabs for Amp and Room, both Settings views, and About, in light and dark.
- All controls at their lowest and highest values: no icon leaves its tile, and Out reads "Silent" at zero.
- A long preset name cuts off with three dots in its 380 px field.
- The longest chip text, "Room hears the amp and the clean sound", fits with 16 px to spare.
- A tap on Cab steps Off, 1x12, 2x12, 4x12 and wraps. Cab can be turned back on with a plugin loaded. It is the one tile where a stray tap changes the sound. I would keep it.
- The logo tap for light and dark is hidden but harmless, and Settings has the same choice.
- Defaults and ranges match the PRD: 70, 60 and 35%; Input and Drive from -24 to +24 dB; Output from -24 to +12 dB; Cab at 2x12; Distance from 0 to 60 ms.
- The Amp, Room, Solo and Clean colors match the README.
- Pages 2, 3 and 4 at 960 and 1500 px wide. The sound path drawing matches the order of the panels.

## What I could not check

- Real touch. Every gesture result comes from simulated touches and from reading `kit.js`. A real finger may drift more or less than my tests.
- Real sound: level jumps, what Level match does, and clipping.
- Real JUCE drawing: how sharp small text is, what the shadows cost, and how the fonts look on Windows. Finding 12 rests on general JUCE knowledge, not a test.
- A real DAW: keyboard focus, extra outputs, and the note that Logic and Live show only the main mix.
- Hover, the focus ring and keyboard use. The screenshot tool cannot hover, click or type.
- 125%, 150% and 200%. I worked the sizes out by arithmetic. The mockup's size control does not resize anything.
- Motion. I read the toast time and the transitions from the code.
- High density screens. The screenshots were at 1x.
- The rest of the PRD. I read only "Locked details", so a flow I call undrawn in finding 10 may be described in words elsewhere.
