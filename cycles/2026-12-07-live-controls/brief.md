# Brief for the plan step

This is the brain dump for the `bm-prd-creator` interview. It holds what Michael decided on 2026-12-07, the sizes from the sketches, what the code does today, and the questions that are still open. The session that wrote it had the whole talk in view. A fresh session has only this file, `summary.md` and `sketches/`.

Read `AGENTS.md`, `design/ui-bible.md` and `docs/dsp-bible.md` before you plan. The rules there still hold: the mockup changes first, parameter ids never change, the plugin never goes online.

## 1. What version 1.1 is

Split Mix 1.0 is a plugin you set. Version 1.1 makes it a plugin you play, on a stage or in a session, with a finger, a MIDI controller or DAW automation.

Michael's own words for the start of it: "we might want to add 8 macro controls that can be mapped to any of the controls on the split mix ui, and possibly in the loaded plugins themselves too. so any macro can be mapped to a number of other controls." He means live, real time performance.

## 2. The layout Michael chose

The picture is `sketches/arrange-3-compact.png` (Screen dark). The other three looks are `arrange-3-compact-light.png`, `arrange-3-soft-dark.png` and `arrange-3-soft-light.png`. A close view is `arrange-3-close.png`. The window of 1.0 is `full-today.png`.

One sentence: **build the sound on top, play it at the bottom.**

- **Top, the sound path, left to right:** In, then Amp over Room send over Room, then the display over Mix, then Out. The four columns keep their widths (104, 338, 330, 104).
- **Bottom, the play strip:** A/B Morph on the left, Macros on the right.

Why, in the terms Michael asked for:

- **Audio flow.** A/B Morph and the macros are not in the sound path, so they leave it. In 1.0, A/B Morph sits on top of the Amp column.
- **Control flow.** A/B Morph moves everything. A macro moves some controls. A tile moves one. The two big movers sit together.
- **Usage.** The amp and the room are set one time. The morph and the macros move all the time. At the bottom, a hand on a touch screen does not cover the plugin. A DJ mixer has its crossfader at the bottom too.
- **Hardware.** Most MIDI controllers have eight knobs, as four by two or as eight in a row.
- **Size.** Height is scarce on a laptop. This layout adds 31 points. A row of eight tiles added 183.

### Sizes from the sketch

These came out of the sketch page. The mockup phase sets the final numbers and writes them into the UI bible.

| Part | 1.0 | Sketch for 1.1 |
|---|---|---|
| Window at 100% | 960 by 736 | 960 by 767 |
| The four columns | 656 tall | 538 tall |
| A/B Morph panel | 338 by 90, on top of the Amp column | 338 wide, at the left of the play strip |
| Play strip | none | 137 tall, 912 wide |
| Macros panel | none | 562 wide, at the right of the play strip |
| Amp and Room panels | 214 tall | 214 tall |
| Room send panel | 102 tall | 86 tall (the label row is gone) |
| Horizontal fader track | 26 tall | 32 tall |
| A/B Morph groove | 208 wide, between the A and B keys | 312 wide, with A and B inside its ends |
| Send fader | 150 wide | 150 wide |
| Macro fader | none | 128 wide, 12 between the two rows, 8 between faders |
| Mix bar track | 313 long | 195 long |

The In and Out bars get shorter by the same 118 points as the columns.

### The three kinds of fader

1. **Thick handle: sound.** In, Out, Clean, Amp, Room (the tall bars) and the two send faders. Nothing changes for the tall bars.
2. **Thin line: control.** A/B Morph and the eight macros. The place is a line 3 points wide at the end of the fill.
3. **Text inside.** The send faders and the macros carry the name on the left and the value on the right, inside the track. The A/B Morph groove carries A and B inside its ends and the percent beside the middle mark.

On a send fader the thick handle moves over the text. The letters under the handle are drawn again in the other color. In JUCE: draw the text, then draw it again in the background color with the clip set to the handle's shape.

A tap on a value inside a fader moves the fader. So a value no longer opens the sheet. The sheet (exact steps, MIDI learn) opens with a right click or a long press, as on a tile. That changes one row of the gesture table in the UI bible.

### A/B Morph

- One groove, 312 wide. A and B are inside its two ends and stay keys: a tap selects the side to edit, and the first tap on B makes B.
- The percent is inside, beside the middle mark, on the side away from the line.
- The head says which side is edited ("editing B").
- The head shows the morph time ("Time 4 bars").
- Under the groove: Copy A to B, Copy B to A, Swap.

### Macros

- Eight faders, two rows of four, at the right of the play strip.
- Each has a name (the sketch shows Grit, Space, Dark, Wide and Throw as examples) and a value.
- A macro with no linked control is dim and says "Free".

## 3. What the code does today

Facts for the planner. Check each one in the code before a phase relies on it.

- **Parameters.** There are 55 DAW parameters (`tests/parameters.golden.txt`). The highest version hint is 5 (`phase5cVersion`). A new parameter goes at the end with a higher hint, and the two golden files grow at the end only.
- **A and B.** `SplitMixProcessor` owns two `Side` structs. The DAW parameters show the side that is edited. `ab_morph` (0 to 100%) is a DAW parameter with MIDI learn. Continuous controls glide, different amps cross at equal power, and rooms spill over. A tap on A or B ramps in 30 ms (`morphSmooth`, `docs/dsp-bible.md` section 4).
- **No copy between sides.** B is made as a copy of A at the first tap (`ensureSideB`). There is no function to copy or swap after that.
- **Undo.** One history per side, 60 steps (`src/History.*`). Copy and Swap must be undo steps.
- **Sheets.** A tile's sheet and a bar's sheet have a Learn row for MIDI. "Knobs for your own plugins" links up to eight controls of a loaded plugin per slot to `amp_knob_1..8` and `room_knob_1..8`. These two are the patterns for "link this control to a macro".
- **Level match.** A change it cannot calculate must tell it (`Engine::Unpredicted`, `LevelMatch::soundChanged`), or it catches up slowly. A macro that moves Tone, Filter or Size is such a change.
- **State.** The project and preset state is version 6 (`docs/architecture.md`). Macro links and names need a new version, and a 1.0 project must still load.
- **Local control.** `splitmix-ctl` reads and sets each parameter, in a script or as an MCP server (`tools/ctl/Main.cpp`). New parameters show there by themselves. Links and names need new commands.
- **The mockup.** The window is a CSS grid (`.grid`, `.col-mid`, `.rigcol` in `design/mockup/kit.css`). The sketches change it with extra CSS only, so the real change is small. `sketches/arrange.py` and `sketches/arrange2.py` hold that CSS.
- **Screen tests.** `tests/UiTests.cpp` has the places of the parts as numbers (the lines after "Places on the layout"). They all move. Measure the new mockup with `design/mockup/measure.py`.
- **Pictures for people.** After the look changes, make the store cover again (`design/assets/make_store_art.py`) and the pictures in the docs.
- **The quick save** is on `main` since commit `1fdc2a0` and is in no release yet. It goes out with 1.1 or before.

## 4. Open questions for Michael

Ask one at a time. Each has a recommended answer. Michael wants at most two options and a recommendation.

1. **How do you link a control to a macro?**
   Recommended: each control's sheet gets a "Macro" row beside the Learn row. You pick a macro there. This is how MIDI learn works, so there is nothing new to learn.
2. **What does a link hold?**
   Recommended: the control's value when the macro is at 0% and its value at 100%. The low value can be the higher one, so a macro can turn a control down.
3. **How many controls can one macro move, and can two macros move one control?**
   Recommended: up to eight controls per macro, and one macro per control. One macro per control keeps the behavior easy to predict.
4. **Does a macro move the control itself, or add to it?**
   This is the hard one. If the macro sets the control, the control and the DAW parameter move on the screen, and DAW automation of that control fights the macro. If the macro adds to it inside the engine, the control stays where the user put it and both can act, but the screen needs a way to show the added part.
   Recommended: decide this first, with a small mockup of both. It sets the size of phase 4.
5. **Are the macro positions part of A and B?**
   Recommended: no. A macro has one position, like Bypass. Then a morph and a macro never pull against each other. The links and names are saved with the preset and the project.
6. **Can a macro reach inside a loaded plugin?**
   Recommended: yes, through the eight linked knobs of a slot (`Amp knob 1..8`, `Room knob 1..8`). No second way in.
7. **The timed morph: bars or seconds?**
   A DAW gives the tempo. The standalone app has none.
   Recommended: a list in bars (Off, 1, 2, 4, 8, 16) when the host gives a tempo, and the same list in seconds when it does not.
8. **What does the morph time act on?**
   Recommended: only a tap on A or B, on the screen or from a MIDI button. A drag on the fader and DAW automation stay direct.
9. **Is the morph time a DAW parameter?**
   Recommended: no. It is a setting saved with the preset, like the extra output switches. Fewer parameters to keep for good.
10. **Where do you type a macro's name?**
    Recommended: in the macro's sheet, with the same name box as the preset rename.
11. **Is a mix bar of 195 points long enough?**
    Michael chose it from a picture. Ask again when he has tried the mockup with a finger. The other choice is a window of 811 points with a bar of 239.
12. **The version and the quick save.**
    Recommended: this is 1.1.0, and the quick save goes out with it. If 1.1 takes long, the quick save can go first as 1.0.1.

## 5. Not in this cycle

Michael heard these on 2026-12-07 and did not say go. They are in the roadmap.

- A `splitmix-ctl` command that saves some seconds of the output to a WAV file, so an AI or a script can test the real sound with loaded plugins.
- A test of a plugin chainer in a slot (Metaplugin, Bidule, Plugin Buddy, Unify). It should work, because a slot loads any VST3 or AU effect. None is installed on the Mac mini, so nobody has tried it.

## 6. Ways to use Split Mix

Michael asked for good reasons to want the plugin, past the first idea. This is the list, checked against the code on 2026-12-07 but not by ear. Use it for the user guide, the release notes and the store page of 1.1.

The big idea: Split Mix is a small parallel rack. It gives any plugin a mix bar, and it keeps the timing and the loudness right.

**Live**
- At 48 kHz the built-in amps and rooms add no delay, so you can play through it.
- Make A small and dry and B big and dirty, and move one control for a build.
- The Room send faders feed the room for one hit. With a delay plugin in the Room slot, they are dub throws.
- Switch from A to B and the old reverb tail still rings out.
- Level match holds the loudness while the blend changes.
- One finger sets the full mix on a touch screen. The standalone app needs no DAW.

**Mixing**
- Load a compressor or a saturator in the Amp slot and set Cab to Off: parallel compression with no phase problem.
- Clean keeps the low end. Turn Amp Filter up, and the amp adds grit only to the upper part.
- A and B play at the same loudness, so you judge the tone and not the volume.
- Each layer has Pan and Width: keep Clean narrow and make Room wide.
- The extra outputs send Clean, Amp and Room to three DAW tracks.

**Composition**
- Automate A/B Morph: verse close and dry, chorus wide and rough.
- Distance and Size move a sound to the back and make room for the lead.

**Sound design**
- Two different plugins in A and B, with the morph in the middle: a blend that no single plugin makes.
- Load a short WAV that is not a room, such as a spring or a pipe. Stretch changes its pitch.
- Pull the Amp bar down and keep the Amp send up: a clean note with a dirty echo.
- A `.nam` file can be a capture of a pedal or a preamp, not only of an amp.
- The layers are in exact time, so Flip subtracts one layer from the others.

**Other**
- Free, open source, no account, never online, and it runs on Linux.
- A project holds its files, so it sounds the same on another computer.
- An AI helper or a script can move the controls with `splitmix-ctl`.
- Today every sound control is a DAW parameter. In Bitwig, one Macro knob can move many of them. The macros of 1.1 bring that into the plugin, for every DAW and for the standalone app.
