# Split Mix first release

**Started:** 2026-12-01
**Size:** big
**Status:** Phase 5 building (plan approved 2026-12-03).
**Next step:** Finish phase 5, run the phase 5 review, and wait for Michael's go. Phase 5b (the A/B crossfader) is next.

## Goal

Ship version 1.0 of Split Mix: a free, open source plugin for Mac, Windows and Linux that plays one synth clean, through an amp and through a room, with three mix bars. Done means installers on the GitHub releases page, and a fresh install that works on the Mac mini, the Lenovo and the Dell.

## Phases

1. [Foundation](phases/1-foundation/) - done ([log](phases/1-foundation/log.md), [review](phases/1-foundation/review.md))
2. [Sound engine](phases/2-sound-engine/) - done, go given 2026-12-02 ([log](phases/2-sound-engine/log.md), [review](phases/2-sound-engine/review.md), [aliasing pictures](phases/2-sound-engine/aliasing/))
3. [The screen](phases/3-the-screen/) - done, go given 2026-12-02 ([log](phases/3-the-screen/log.md), [review](phases/3-the-screen/review.md), [pictures](phases/3-the-screen/screenshots/))
   - **3b.** [Filter, meters and the look](phases/3b-filter-meters-look/) - done, go given 2026-12-02 ([log](phases/3b-filter-meters-look/log.md), [review](phases/3b-filter-meters-look/review.md), [pictures](phases/3b-filter-meters-look/screenshots/), [compare](phases/3b-filter-meters-look/screenshots/compare.html))
4. [Your own plugins and files](phases/4-your-own-plugins/) - done, go given 2026-12-02 ([review](phases/4-your-own-plugins/review.md), [plan](phases/4-your-own-plugins/plan.md), [log](phases/4-your-own-plugins/log.md), [pictures](phases/4-your-own-plugins/screenshots/))
5. [Presets, MIDI and settings](phases/5-presets-midi-settings/) - building ([plan](phases/5-presets-midi-settings/plan.md))
   - **5b.** [The A/B crossfader](phases/5b-ab-crossfader/) - not started (added 2026-12-02)
6. [Installers and release](phases/6-installers-release/) - not started

The plan is `prd.md`. `prd.html` is the same plan as a page for Michael to read: `open cycles/2026-12-01-first-release/prd.html`. Phase 3b is in `prd.md` only: `prd.html` was not rebuilt after 2026-12-02.

## Decisions

- 2026-12-01: The name is Split Mix, and the logo is a loudspeaker horn with three sound waves (the name of a Never Let Me Down Again 12 inch mix, and the horn from the 1987 sleeves).
- 2026-12-01: Free and open source under AGPLv3 (JUCE is free for a closed product only when the business earns under $20,000 a year. Open source costs nothing, and a JUCE license can be bought later for a paid version).
- 2026-12-01: Built with JUCE (it is the only framework that loads other plugins on all three desktop systems).
- 2026-12-01: Version 1 is VST3, AU and CLAP on Mac, Windows and Linux, with installers. Pro Tools and iPad come later (Pro Tools needs paid signing, and Apple does not let an iPad plugin load other plugins).
- 2026-12-01: The mix control is three bars that follow a touch and a sweep, not a triangle (a triangle only sets the balance, so the three could never all be at 100%).
- 2026-12-01: Mute and Solo sit under each bar (Michael asked for them near the touch controls).
- 2026-12-01: Level match is on by default and has a switch. Each layer keeps its own level, and Level match holds the output loudness (Michael wants the level to stay the same however the mix moves).
- 2026-12-01: Input and Output gain, each with a meter (Michael asked for both).
- 2026-12-01: A neural amp and a room are built in and are the default (the plugin works with nothing else installed).
- 2026-12-01: Either slot can also hold the user's own plugin, an amp capture file or a room recording (the first idea for the plugin).
- 2026-12-01: The panels follow the sound, left to right: In, Rig, Mix, Out. (Updated the same day: Rig became an Amp panel above a Room panel.)
- 2026-12-01: Amp is the Noise Meld orange `#DF5F2F`, Room is the Noise Meld blue `#2F5FDF`, Clean has no color, and Solo is the Noise Meld yellow `#FFD42A` (Michael asked for the logo colors. Clean without a color keeps the palette to the brand).
- 2026-12-01: The Noise Meld logo is on the plugin, and tapping it switches light and dark (it replaces the square dot of the first mockup).
- 2026-12-01: Every main control is a DAW parameter, MIDI learn is built in, and each loaded plugin gets eight link knobs (a DAW cannot see inside a plugin that Split Mix loads).
- 2026-12-01: Timing is handled inside the plugin and reported to the DAW.
- 2026-12-01: Six phases, each with a review and Michael's go.
- 2026-12-01: The repo stays private until Michael says otherwise. (Replaced the same day by the public rule below.)
- 2026-12-01: Version 1 also ships as a standalone app (Michael asked for it. JUCE makes it from the same code, and it is the first step toward the iPad app).
- 2026-12-01: The Windows installer is signed at launch, through Azure Artifact Signing (about $9.99 a month. It shows the business name and works while the repo is private. SignPath is free, but it shows its own name and needs a public project first).
- 2026-12-01: Signing is set up in phase 6. The repo goes public once the Mac and Windows installers are signed and the plugin works (Michael's rule).
- 2026-12-01: Split Mix is free, with a support link in the About box and the README, and no pay box (Michael chose a donate link over pay what you want).
- 2026-12-01: Input is split in two. Input trims the whole plugin before the split, and Amp drive pushes only the amp. The In and Out meters get clip lights (with one Input control, pushing the amp also changed the clean level).
- 2026-12-01: With Level match on, the output is as loud as the input after the Input trim.
- 2026-12-01: The room's feed is pre-fader: the room hears the amp before the Amp bar. A chip between the two slots says so, and a tap on it adds the clean sound (Michael asked for this to be clear on the screen).
- 2026-12-01: The amp and the room each get a panel with three controls. Amp: Drive, Tone and Cab. Room: Size, Distance and Tone. Drive moved out of the In column (Michael expected controls for the amp sim, the cab and the reverb, and Drive belongs with the amp).
- 2026-12-01: Cab is a speaker cabinet stage after the amp, so the built-in amp voices are captures of the amp alone. Loading the user's own amp plugin turns Cab off (most amp plugins have their own cabinet).
- 2026-12-01: Mute and Solo change only the mix, and stay under each bar. The Amp and Room panels each get a real on and off switch in place of the small dot. Off stops that processor, and its bar says Off. With the Amp off, the room hears the clean sound (Michael asked how these should work. Mix buttons and processor switches do different jobs, so they look different).
- 2026-12-01: The third layer keeps the name Room, not Space (it is the engineer's word for a room microphone, and it fits the story: clean, amp, room).
- 2026-12-01: An independent reviewer checked the mockup and found 15 problems. Michael asked for all of them to be fixed in the mockup before any code. The review and the list of fixes are in `design/reviews/`.
- 2026-12-01: Touch rules from the review: everything tappable is at least 44 points tall; only a bar's track takes a touch; the first 10 points of movement decide between one bar and a sweep; reset is a double tap on the name under a bar; press and hold opens a sheet with exact steps and MIDI learn. They are in `design/README.md` and in the PRD's locked details.
- 2026-12-01: The name "split mix" moved into the header row, and its own band is gone (it frees height for bigger touch targets).
- 2026-12-01: Oversampling: no setting for now. Phase 2 measures the false tones (aliasing) of the built-in amp at high Drive. If they are a problem, version 1 gets one simple Quality setting, Normal or High (Michael chose to measure first. A neural capture works at one fixed rate, so it cannot simply be run faster, and a setting costs computer power and adds delay).
- 2026-12-01: Level match never changes Input or Output. They are plain volume controls, and with both at 0 dB the plugin is as loud as when it is bypassed (if Level match cancelled Input, Input would do the same job as Drive).
- 2026-12-01: Level match holds still for Mute and Solo, so a soloed layer is heard at its real level in the mix. It does make up the loudness for a bar at 0 or a panel that is switched off (Mute and Solo are for checking, and the level must not jump at each tap).
- 2026-12-01: Michael asked what people would complain is missing, and then asked for all of it in version 1. Added: Flip for the Amp and the Room, a Low cut before the amp, the user's own cab file, the amp in mono or stereo, Pan and Width for each layer, a bypass that stays in time, undo and redo, A and B compare, Help mode, the LV2 format on Linux, presets as files, a way to uninstall, and a Check for updates link.
- 2026-12-01: Split Mix works on a mono track and on a stereo track. The meters show one bar for a mono sound and two for stereo (two equal bars for a mono sound would mislead).
- 2026-12-01: The header holds Undo, Redo, A and B, Help, Settings and Bypass. Save moved into the preset list, and About opens from the name "split mix" and from Settings (to make room in one row).
- 2026-12-01: The name under a bar is a button that opens the layer's sheet, with level, pan, width, reset and MIDI learn. It replaces the double tap on the name. A long touch on a bar's track never opens a sheet (a held finger on the main control must not pop a sheet by accident).
- 2026-12-01: The plan stays at six phases. Phases 2, 3 and 5 are bigger now.
- 2026-12-01: Pro Tools and iPad are not in version 1. They are on a "Possibly later" list in `agent-os/product/roadmap.md`, with what each one would need. Michael has not decided on them, so ask him before any work on either. (He first said to forget both, then said they can be on the possibly later list.)
- 2026-12-01: Users can load their own amp captures and room recordings, so the built-in set can stay small and be made in house (permission is needed only for sounds inside the installer).
- 2026-12-01 (phase 1): Pinned JUCE 9.0.6 and clap-juce-extensions `3837f4a6ed`. The identity is fixed for good: `com.noisemeld.splitmix`, codes `Nmld` and `Spmx`, AU type `aumf` (MIDI input from day one, for MIDI learn), LV2 URI `https://noisemeld.com/plugins/split-mix`. Written in `agent-os/product/tech-stack.md`.
- 2026-12-01 (phase 1): The 50 DAW parameters are fixed in `src/Parameters.cpp`, and `ctest` guards them and the AU order Logic sees. A new parameter goes at the end with a higher version hint. Cab has a fifth choice, "Your cab file".
- 2026-12-01 (phase 1): The cabinet parameter's DAW name is "Amp cab", next to the other Amp parameters. The screen label stays "Cab" (Michael's choice).
- 2026-12-01 (phase 1): Split Mix reads only WAV and AIFF files. Other audio formats are off until a phase needs one and its license is listed.
- 2026-12-01: Michael said go on phase 1, with its open "Done when" checks (CLAP in Bitwig, Reaper, a mono track, his synth by ear) still his to do.
- 2026-12-01: Michael also likes the look of two plugins: SAWW by Syndicate Audio (with deadmau5) and Generate by Newfangled Audio. Both are installed on the Mac mini. Later the same night he added a third for theming: Tim Exile's Finalist 2. They are inspiration for phase 3, not a change to the locked mockup: show Michael anything worth borrowing as a mockup change first. Do not copy any one's look.
- 2026-12-01 (phase 2): The built-in amp converts the sample rate when the DAW is not at 48 kHz: no delay at 48 kHz, 27 samples at 44.1 kHz, reported to the DAW, with the clean sound waiting (Michael's choice). This changes the locked detail "the built-in amp adds no delay" to "at 48 kHz".
- 2026-12-02 (phase 2 gate): No Quality setting in version 1 (Michael's choice). Phase 5 measures the false tones (aliasing) again with the final amp captures. Normal synth notes are 50 dB or more down; very high, bright notes at full Drive are −16 to −30 dB.
- 2026-12-01 (phase 2): Each extra output carries exactly what its layer adds to the main mix, after its bar, Pan, Width, Mute, Solo, Level match and Output (Michael's choice).
- 2026-12-02 (phase 2): Level match measures slowly (3 s) and predicts the mix sample by sample from the bars and from each amp voice's measured level curve, so bar and Drive moves are matched at once and it never pumps. The method is in `agent-os/product/tech-stack.md`.
- 2026-12-02 (phase 2): Test sounds are made in house by `tools/test-sounds/` (a test amp written in code, captured with the NAM trainer; rooms and cabinets made by code). Listed in `design/content-permissions.md`.
- 2026-12-02: One Filter knob per panel, in the Amp panel and in the Room panel, like a DJ filter: the bottom of its range is the biggest high cut, the middle is flat, and the top is the biggest low cut (Michael's choice, said in his other thread and confirmed in this one). It takes the place of the Low cut tile in the Amp panel and is a fourth tile in the Room panel. Not built yet: it needs the mockup first, then the engine, then the screen, and a place in the plan.
- 2026-12-02: One exception to the parameter rule, before the first release: "Amp low cut" becomes "Amp filter", and "Room filter" is new (Michael's yes. No version is released, so no saved automation exists). `tests/*.golden.txt` change once, with that work, and `AGENTS.md` keeps the rule for everything after it.
- 2026-12-02 (phase 3 gate): Michael said go. He added phase 3b before phase 4: the Filter knob, the new meters and the look ("do it now").
- 2026-12-02 (phase 3 gate): Michael does not want Split Mix to look like Baby Audio's plugins, such as Crystalline. The soft raised look of phase 3 is close to them. Phase 3b shows him two candidates for a new default look in the mockup, and he picks.
- 2026-12-02 (phase 3 gate): Keys in a DAW on the Mac stay as they are: in VST3 and CLAP the plugin takes no key, so the space bar is always safe, and Tab and the arrow keys do nothing there (Michael left the choice to the agent).
- 2026-12-02 (phase 3 gate): The Windows build time on GitHub gets fixed in phase 3b (Michael left the choice to the agent).
- 2026-12-02 (phase 3b plan): The Filter in the Amp: turned up, a low cut before the amp (20 to 500 Hz); turned down, a high cut after the amp (20 kHz down to 1 kHz). In the Room, the whole Filter sits after the room. No switch, no resonance. Michael checks the high cut range by ear in Bitwig.
- 2026-12-02 (phase 3b plan): Input and the Clean layer are green (`#0E9470` light, `#2CCB98` dark). This replaces "Clean has no color" (a gray bar cannot glow, and three layers read better as three colors. The green leans blue, so it stays apart from the Amp orange for a color-blind eye).
- 2026-12-02 (phase 3b plan): A theme is a set of colors plus a surface style. The layout and the icons never change. The new look is the default, and the soft look of phase 3 stays as a second choice in Settings.
- 2026-12-02 (phase 3b plan): The display across the top comes in phase 3b, not later: a scope with one wave per layer and the output, and the blend history of the last 8 seconds. A tap switches the view. The window grows from 960 by 628 to 960 by 736 at 100% (Michael's choice, against the agent's proposal to wait).
- 2026-12-02 (phase 3b mockup): Michael first picked Flat, then changed his mind the same day: **Screen** is the default look (the agent's recommendation): a darker body with hard edges, keys on a lip, and the Mix panel and the display as dark screens where the layers glow. **Soft** (the look of phase 3) is the second choice in Settings. Flat is dropped. The pictures of the candidates are in `phases/3b-filter-meters-look/screenshots/candidate-*.png`.
- 2026-12-02 (phase 3b mockup, Michael's notes): Mute and Solo are round buttons named M and S, 4 points apart, so a pair reads as one. The Clean icon is a flat line at 0%. The A and B chip sits in the middle of its groove (it sat 3 points from the top in the mockup and the plugin). The panels leave 12 points at the bottom of the window, the same as the top (they ran 24 points past it, in phase 3 too): the window stays 960 by 736, and the panels are 548 tall.
- 2026-12-02 (phase 3b mockup, Michael's ask): Input and Output are slim faders (44 wide) beside their meters, in place of tiles. Unlike a mix bar, a touch never jumps the level, so a tap can never make the sound suddenly loud (the agent's choice). The name under each opens its sheet. The meter's held peak sits under it, in its own value window.
- 2026-12-02 (phase 3b mockup): In the Screen look's light theme, the Mix panel and the display are charcoal (`#2B2E36`, gray edges), not near-black (Michael found the black too much; he chose this over a light Mix panel). The dark theme keeps its near-black screens. The value windows in the light theme are charcoal too (`#2B2E36`; `#20232A` on the Mix screen), for the same reason (Michael, later the same day).
- 2026-12-02 (phase 3b review): With Level match on, the level stays matched when the Filter moves, as for Tone, Cab and the room controls (Michael: "if I was mixing, I would want the level matched always"). It catches up over about 3 seconds; a faster catch-up for all of those can come later.
- 2026-12-02 (phase 3b review): A tap on the Level match switch hands its gain over: switched off, Output takes over the gain Level match was adding; switched on, Output gives it back. So the level does not jump. Always, with no setting (Michael's choice). Only a tap on the screen does this; a DAW automating the switch stays a plain switch. Output's range (−24 to +12 dB) can leave a small jump. This changes "Level match never changes Output" for that one moment.
- 2026-12-02 (phase 3b gate): Michael said go on phase 3b. The Windows build time from run 46967554579 was not written in the log before go.
- 2026-12-02 (phase 4 plan): A loaded file (amp capture, room recording, cab file) is copied inside the DAW project, so the project works after the file moves and on another computer (Michael's choice, against keeping only the path).
- 2026-12-02 (phase 4 plan): The plugin list's search box takes keys while the user types, also in VST3 and CLAP on the Mac. Closing the list or a tap elsewhere gives the keys back to the DAW. This is the one exception to "in VST3 and CLAP the plugin takes no key" (Michael's choice).
- 2026-12-02 (phase 4 plan): Drive compensation for the user's own amp plugin: Level match measures the plugin's level curve with a short-lived second copy in the background, and again after the plugin's own controls stop moving, so Drive is matched at once. A plugin that cannot be measured falls back to the slow 3 s catch-up (Michael first chose to measure, then said "do what is best for the mixer").
- 2026-12-02: Split Mix goes on a Gumroad page, free, pay what you want ($0 minimum). The About box's Support button and the README link there; the installers stay on the GitHub releases page too. This answers "which service takes the gifts" and replaces "no pay box" (Michael's choice). His model is Riverflux Audio (`riverfluxaudio.com/relic`): a page on its own site whose Download button goes to a free Gumroad listing, with a side panel for version, price, formats and systems. For phases 5 and 6.
- 2026-12-02 (phase 4): A **Stretch** control for the room's recording (impulse response): it plays the recording slower or faster, about 50% to 200%, so the room gets bigger and darker or smaller and brighter (Michael's choice, against leaving it out). It works on the built-in rooms and on the user's room file. It is a new DAW parameter, "Room stretch", at the end of the list. Built in phase 5, mockup first. **Updated the same day (Michael's choice):** Stretch takes the Room panel's Tone tile, so the Room panel shows Filter, Size, Distance and Stretch (the Room's Filter already makes the room darker or brighter). "Room tone" stays in the DAW's parameter list and still works from there (ids never change), but has no tile. With the user's own reverb plugin, Stretch is dim and says "In plugin", like Size. The sample rate of a loaded file needs no setting: Split Mix converts it by itself. Michael's reason: his rhythmic IRs (FFS Rhythmic Convolutions 1 and 2, FFS Percussive Echoes, FFS Convoluted Anode, in `/Volumes/Win-D$/Impulse Responses`): stretching one changes its groove. They are all 3 s or shorter, inside the 12 s limit for a room file.
- 2026-12-02 (phase 4): With the user's own plugin in a slot, the name under that layer's mix bar shows the plugin's name, cut short with dots (Michael's choice, against keeping Amp and Room). The panel title stays Amp or Room, so it still matches the DAW's parameter names, which never change. Mockup first, built in phase 4.
- 2026-12-02 (phase 4): The plugin list leaves out instruments, Split Mix itself, Audio Unit MIDI effects, and plugins that take no sound in. A VST3 that takes no sound in can only be told once it loads: it then shows "It did not load" with the reason.
- 2026-12-02 (phase 4): Users can add their own plugin folders: a "Plugin folders" group in Settings to add and remove folders, which the next scan also looks in (Michael's choice). Today Split Mix looks only in the system's usual VST3 folders and every AU. Built in phase 5, with the finished Settings sheet. Mockup first. On Windows many people keep plugins outside Common Files\VST3.
- 2026-12-02 (phase 4 gate): Michael said go on phase 4. He did not report the two optional checks in Bitwig after the review fixes (typing in the search box while the check runs; a drag of a linked control in Showtime's window). Phase 5 can try them early.
- 2026-12-02 (phase 4 gate): **A and B can hold different amp and room plugins** (Michael asked). Both sides stay loaded, so the switch is instant; only the side heard runs; the DAW gets the larger delay of the two. Built in phase 5 with A and B. **An A/B crossfader** comes in a new **phase 5b** (Michael chose option 1, against putting both in phase 5): one new DAW parameter, "A/B morph"; controls slide, and what cannot slide (two different plugins, built-in amps, cabinets, rooms or files) runs twice and crossfades, only while the fader is between the ends. Mockup first.
- 2026-12-02: A plugins page on the Noise Meld website, some day (Michael). It is a job for the website repo, on the roadmap's "Later" list.
- 2026-12-03 (phase 5 plan): Final sounds are real first: the Hive club room from Michael's folder plus open-licensed real amp captures, rooms and cabinets from the web; code-made sounds only fill gaps. The test sounds stay in until Michael listens and says yes to each candidate.
- 2026-12-03 (phase 5 plan): A folder of capture files to step through with the arrows goes on the roadmap's Later list.
- 2026-12-03 (phase 5 plan): B is created on first tap as a copy of A. Undo covers Split Mix's own controls and slot changes (one list per side; not knobs inside a hosted plugin's window). Presets save both A and B, plugins and files, and leave Bypass, extra outputs and MIDI links alone (`~/Library/Audio/Presets/Noise Meld/Split Mix` on Mac, `Documents/Noise Meld/Split Mix/Presets` on Windows and Linux, `.splitmix`). Continuous MIDI controls learn CC only; Mute, Solo and Cab learn CC or note. Stretch runs 50% to 200% on a log2 scale with 100% in the middle.
- 2026-12-01 (phase 1): Two JUCE skills were installed for this repo: `juce-plugin` (a guide) and `juce-review` (a check used in every phase review). `AGENTS.md` says so.

## What went wrong

- Phase 4 review: a page rebuilt on a timer threw away the search box the user was typing in, and the screen test kept a pointer to the deleted box (CI crashed on Mac, failed on Linux, passed here). Refill a list in place; never rebuild a page that holds a text box in use. Look a widget up again after any tick in a test.
- Phase 4 review: JUCE's `KnownPluginList` is not safe to read while another thread changes it (`getBlacklistedFiles` returns its live array). Scan into a private list and hand over under one lock.
- Phase 4 review: a DAW knob snaps to its step (0.1 of 100), so comparing it with a plugin's raw value never matched. Compare with `convertTo0to1 (convertFrom0to1 (v))`. A test whose steps land on the marks hides this.
- Phase 4 review: `f (std::move (x), x.isEmpty())` may move first: C++ does not fix the order of arguments. Work out such values on their own line.
- Phase 4 review: the load pedal file is shared by every DAW process and both slots. A line needs a token and its process id, or the same plugin in two places looks like a crash.
- Phase 4: the first real scan in Bitwig skipped 10 good plugins. All helpers wrote to one result file name, so one check read another's result. Each check now has its own file, and a crash gets one retry.
- Phase 4: each scanner helper showed an "exec" icon in the Dock. A console app needs an Info.plist with `LSUIElement` (linked into the binary with `-sectcreate`) and `setDockIconVisible (false)`.
- Phase 4: the scan made Blue Cat's Remote Control ask Michael for credentials twice. Warn Michael before a scan; some plugins ask for a license when they are loaded.
- Phase 4: "Knobs for the DAW" opened its sheet from inside its own button's click, and the old sheet deleted the button while it ran. A sheet now opens the next one on the next timer tick.
- Phase 4: in Bitwig, the first click on a plugin window often only brings it forward, and three clicks on "Look for plugins again" did nothing until one did. Take a picture after each click before the next step. Bitwig's file box took no Command-A or Return from `cliclick`, and a screen-text tool on this Mac takes Command-Shift-G. Ask Michael to pick a file.
- Phase 4: typing "crystal" once went to Bitwig, because the click on the tab had not landed. Look for the caret in a picture before typing.
- Phase 4: a Playwright Chrome window (about:blank) was left open on Michael's screen. Close the browser when a check is done.
- Phase 4: the mockup's new class `.nm` was already the logo's class. The same lesson as 3b's `.pair`: search the kit for a name before using it.

- Phase 3b: Michael picked Flat, then Screen, the same afternoon. Show candidates as live pages early and expect a second look before locking.
- Phase 3b: two faults since phase 3 were found by Michael in the mockup, and were in the plugin too: the panels ran 24 points past the bottom of the window (`.grid` had a fixed height plus its padding), and the A and B groove was 50 points tall (44 plus its padding). Check that a box with padding has `box-sizing: border-box`, and that the window's parts add up to its height.
- Phase 3b: design pages 2 and 6 used a page style named `.pair`, which is also the meter's own class, so the meters on those pages were empty. Give page styles names the kit does not use.
- Phase 3b: the high cut rested at 20 kHz, above half the sample rate at 22.05 kHz, and the filter blew up (the odd-rates test caught it). Every corner frequency goes through `dsp::safeHz`, the resting one too.
- Phase 3b: a long Python heredoc run through the shell was stopped by Claude Code's removal safety check before it ran. Put a long edit script in a file in the scratchpad, then run the file.
- Phase 3b: the new Style row pushed the extra-output switches out of view in the Settings sheet, and three screen tests failed until `tapButton` learned to scroll first.

- Phase 3 mouse tests: Bitwig showed the old Split Mix window after the files on disk were replaced. Bitwig keeps a plugin's code in memory until its plugin host restarts. Restart Bitwig (with Michael's yes, his project may have unsaved changes) before a test of a new build.
- Phase 3 mouse tests: a click 22 points below the app's window landed in Chrome, and ten Tab keys went to Michael's web page. Work out the window's edges from its real position before a click, and check which app is in front before any key.
- Phase 3 mouse tests: a very fast click (`cliclick c:`) does not choose a row in a JUCE menu, because the menu reads the mouse on a timer. Hold the button for a moment: `cliclick dd:x,y w:180 du:x,y`.
- Phase 3 mouse tests: macOS asked for the microphone again each time the standalone app opened its sound device (three times in one run). The app is not signed yet.

- Phase 3: `git add -A` swept five files of another session (`design/ideas/`) into the phase 3 commit. A second commit took them out of git again; the files stayed on disk. Add files by path in this repo, never with `-A`: Michael runs more than one session here.
- Phase 3: JUCE 9 leaves touch off on Windows unless the plugin asks (`usesWindowsMultiTouch`). Windows then turns a long touch into a right click. The reviewer found it by reading JUCE's `BREAKING_CHANGES.md`. Read that file for anything that touches input.
- Phase 3: on a touch screen a finger scrolls a list, and the list moves with the finger. A control that acts on every release then fires at the end of a scroll. The test rig sent only taps and drags, so it missed this. Test a scroll that starts on a control.
- Phase 3: each new build of the standalone app makes macOS ask for the microphone again, on Michael's screen, and only he can answer. Open the app only when he expects it. Copy the three plugin folders with `rsync` when only the plugins are needed.
- Phase 3: the Windows build on GitHub went from 29 to 51 minutes, because the screen test compiles JUCE and the amp engine once more.

- Phase 2: the plugin crashed on load in pluginval ("No config parser registered for architecture: WaveNet") while the engine tests passed: JUCE puts plugin code in a static library and the linker dropped NAM's self-registering files. Always run pluginval on the plugin. Fixed in `BuiltInSounds.cpp`.
- Phase 2: the first in-house test amp got louder faster than its input (clippers too far off centre), so a trained voice was 40 dB too loud at full Drive. Check a test amp's level curve before training (about an hour per round).
- Phase 2: Level match went through three designs. A fast average pumped; Drive as a plain gain dropped 10 dB on a crunchy amp (found by the reviewer). Measuring each voice's level curve fixed it.
- Phase 2: the Windows build broke on windows.h's `min` and `max`; `NOMINMAX` fixed it. Mac and Linux builds do not catch this.
- Phase 2: the NAM trainer ignores Ctrl+C while it trains on the GPU. Let it finish.

- Phase 1: the first review found the bypass wired to `processBlockBypassed`, which no DAW calls when a plugin has its own Bypass parameter, and a parts list missing code that JUCE builds in. Both were fixed before the gate. Read `juce-review` and the JUCE wrappers before trusting a JUCE callback.
- Phase 1: a screenshot command that asked the standalone app to come to the front hung for two minutes, because the app waited on macOS's microphone question. Look on both displays for a system question first.
- Phase 1: Bitwig did not list the new CLAP, because `~/Library/Audio/Plug-Ins/CLAP` did not exist when it started. Making a test track in Bitwig also took the record arm from Michael's track; it was set back. Both are in the `bitwig-control` skill now.

- The second mockup left out the amp, cab and reverb controls, and put Amp drive in the In column, away from the amp. Michael caught both. The Amp and Room panels fixed it before any code was written.
- The first notes said the studio trick came from the late 1980s. The sources say 1983 and 1984, with the engineer Gareth Jones. The docs are fixed, and the story with its sources is in `agent-os/product/background.md`.
- The mockup had touch faults that only a separate reviewer found: a tap beside a bar wiped its level, a drag slipped into the next bar, and a long plugin name pushed the Out panel off the window. Get an independent review before a design is called locked.
- The saved design pages showed the system font, because the build script put the font import after other rules. The fonts are now inside the pages.
- The first plan said the Pro Tools kit does not fit an open source license and needs paid signing. That was wrong. The kit allows GPLv3, and the signing tools are free. The real cost is Avid's approval and a physical iLok key.
- The first mix control was a blend triangle. Michael saw that it could not set all three layers to 100%. It was replaced by bars before the plan was written.
- The plan page (`prd.html`) loads its styling script without an integrity check, because that server does not allow one. The script's version is pinned instead.

## Open questions

- **For phase 5 (undo):** a tap on Level match changes two DAW parameters (Output, then the switch). It must be one undo step. A DAW that reads automation on Output also overwrites the handed-over gain at once (phase 3b review, finding 14).
- **The Windows build time:** 15 to 29 minutes in phase 4's later runs (16 minutes in run 47027558245), under the 25-minute goal when the cache is warm.


- Idea (Michael, 2026-12-02): a third look, Screen with a light Mix panel (`phases/3b-filter-meters-look/screenshots/idea-light-mix-panel.png`). Not in phase 3b, which ships two looks. It is on the roadmap's "Later" list. Ask Michael which phase gets it.
- The idea notes for phase 3b are in `design/ideas/2026-12-02-look-ideas/`, a folder of Michael's other thread that is not in git. Leave it untracked unless Michael says otherwise.
- The screen was used in Bitwig's CLAP in phase 4. Still not seen: the VST3 and AU in a DAW, the space bar after a click in the window, a change of window size in Settings, and Reaper.
- The microphone question comes back each time the standalone app opens its sound device, in this unsigned build. Check that the signed app of phase 6 asks only once.
- Real touch is untested: Michael tries the Windows build from GitHub on the Lenovo with a touch monitor (hold a finger still on a bar for two seconds; scroll Settings with a finger that starts on the Window size row; two fingers on two bars).
- Built-in amp sounds: which captures ship, and who gives permission? Needed by phase 5. Phases 2 to 4 use test sounds made in house. Waiting on Michael.
- Built-in rooms and cabinets: record our own, or use recordings with an open license? Needed by phase 5. Waiting on Michael.
- Azure Artifact Signing: Michael opens the Azure account and passes Microsoft's identity check, which takes a few business days. Which business name signs? Start at the beginning of phase 6. Waiting on Michael.
- Mac signing: which Apple Developer team signs the installer? Needed by phase 6. Waiting on Michael.
- The Gumroad page: Michael makes it (account, listing, price "$0+"). Phase 5 needs its link for the About box and the README.
- **For phase 6 (Mac signing):** a scan in Bitwig (2026-12-02) made Blue Cat's Remote Control ask Michael for credentials (most likely its license in the keychain). The keychain remembers an "Always Allow" by the program's signature, and an unsigned helper gets a new one with each build. Check that the signed helper asks once at most.
- **Left from the phase 4 review (nice-to-have 8):** the second copy of the user's amp plugin, for Level match's curve, is still made on the message thread while a project loads. A heavy plugin then loads twice, and a plugin with a license box may show it twice. Consider making the copy a few seconds after the load.
- **Idea from Michael's question (2026-12-02):** a folder of capture files to step through with the arrows, like the built-in amps. Not asked for yet; offer it with plugin folders in phase 5.
- **For phase 6 (Mac signing):** the plugin scanner helper must be signed with the entitlement `com.apple.security.cs.disable-library-validation`. Without it, a notarized helper can load no one else's plugins, and every plugin would be skipped.
- The repo is private until phase 6, and a private repo has limited build time on GitHub. Only code changes start a build; since phase 3 a full run costs about 5 Mac, 51 Windows and 13 Linux minutes. Watch the minutes. The Windows job keeps no compiled files between runs; fixing that would save most of it.

- MIDI into an effect plugin does not work the same in every DAW. Check what Bitwig, Reaper and Logic need. For the agent in phase 5.
