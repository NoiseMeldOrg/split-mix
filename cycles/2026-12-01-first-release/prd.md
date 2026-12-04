# Split Mix

> **About this file:** this PRD belongs to the cycle folder `cycles/2026-12-01-first-release/`. It says what to build. The code and the repo's own docs are the truth for how. Nothing in the plugin may read or depend on this folder.

## What we're building

Split Mix is a free, open source audio plugin by Noise Meld. It plays one synth three ways at once: clean, through a guitar amp, and through a room. Three mix bars blend the layers back into one sound.

It is the studio trick that the engineer Gareth Jones brought to Depeche Mode's records in 1983 and 1984: he played the synths through guitar amps and mixed the clean sound, a close microphone and a distant microphone onto one track. Today that takes three tracks and careful routing in a DAW. Split Mix does it in one plugin. The full story, with sources, is in `agent-os/product/background.md`.

It works as soon as it opens, because a neural amp and a room are built in. A user can also load their own amp plugin, reverb plugin, amp capture file or room recording.

Split Mix is written in C++ with JUCE. It runs on Mac, Windows and Linux as VST3, AU and CLAP, as LV2 on Linux, and as a standalone app. The code is open source under the AGPLv3 license, and the plugin is free. The build runs in six phases, plus phase 3b (added on 2026-12-02), and each phase ends with a review and Michael's go.

---

### What the plugin does

- **Three layers from one sound.** The sound splits into Clean, Amp and Room. There is one amp. The room hears the amp before the Amp bar (pre-fader), and a chip on the screen says so.
- **Mix bars.** One tall bar per layer, from 0 to 100%. Touch a bar to set it, or slide one finger across all three.
- **Mute and Solo.** Each layer has a Mute and a Solo button under its bar. They change only the mix: a muted layer keeps running, so the room still hears a muted amp.
- **Level match.** On by default. The bars, the Drive and the Tone controls change the sound, not the loudness. Input and Output stay plain volume controls. A switch turns it off.
- **Input and Output.** Input trims the level of the whole plugin, before the split. Output sets the final level. The In and Out meters each have a clip light.
- **Built-in amp and room.** A neural amp and a room are built in, with about six voices each. No other plugin is needed, and they add no delay.
- **Controls for the amp and the room.** The Amp panel has Drive, Tone and Cab. The Room panel has Size, Distance and Tone. They shape the built-in sounds, and most of them work with the user's own plugins too. Each panel has a switch that turns it off.
- **Your own plugins and files.** Either slot can hold the user's own plugin, an amp capture file or a room recording. Open shows the plugin's own window.
- **Stays in time.** The clean sound waits so it lines up with the amp. Split Mix tells the DAW its total delay.
- **DAW and MIDI control.** Every main control is a plugin parameter. MIDI learn is built in. Eight link knobs per loaded plugin let the DAW reach inside it.
- **Flip, Filter and your own cab.** Each of the Amp and the Room has a Flip button, for a blend that sounds thin, and a Filter knob like a DJ filter (a low cut one way, a high cut the other; until phase 3b the Amp had a Low cut). Cab can load the user's own cab file.
- **Mono or stereo.** It works on a mono track and on a stereo track. The amp runs in mono, or in stereo with two amps. Each layer has Pan and Width.
- **Bypass, undo and compare.** A bypass that stays in time and does not click. Undo and redo. A and B hold two settings to compare.
- **Help.** Tap ?, then tap or point at anything to read what it does.
- **Extra outputs.** Besides the main mix, each layer can go to its own output for mixing in the DAW.
- **Presets.** Save, load and step through presets. Each preset is one file that can be copied and shared. A preset that names a missing plugin says so and offers a replacement.
- **A touch-friendly screen.** Soft tiles, icons that redraw as values change, light and dark themes, and a window that scales from 75% to 200%. Everything that can be tapped is at least 44 points tall.
- **A standalone app.** Split Mix also runs by itself, with no DAW, for a hardware synth plugged into an audio interface.
- **Installers.** One installer each for Mac, Windows and Linux, each with a way to uninstall. The Mac and Windows installers are signed.
- **Free, with a way to say thanks.** Split Mix costs nothing. The About box has a button for people who want to support it.

---

### Already provided by the existing codebase

No plugin code exists yet. The repo holds the design and the product notes.

- The design mockup in `design/mockup/`, with every screen and state
- The Split Mix logo and the colors
- The Noise Meld logo file in `design/assets/`
- The sound path and the full control list
- Product notes in `agent-os/product/`

---

### Out of scope

- **An iPhone or iPad version:** possibly later, and not in version 1. Apple does not let a plugin load other plugins there, and the App Store does not accept the open source license of JUCE.
- **Pro Tools (AAX):** possibly later, and not in version 1. Each release would need signing with tools from Avid, an approval from Avid and a physical iLok key.
- **Loading CLAP or LV2 plugins in the slots:** version 1 loads VST3 plugins on every system and AU plugins on the Mac.
- **More than one plugin per slot:** one amp and one room keep it simple. Chains can come later.
- **A full amp tone stack, pedals or microphone choices:** the Amp panel has Drive, Tone and Cab, and no more.
- **Making amp captures:** captures are made with other tools.
- **Browsing or downloading captures inside the plugin:** the user downloads files with a web browser and loads them.
- **Typing a value with the keyboard:** a press and hold opens a sheet with exact minus and plus steps. Typing a number comes later.
- **A price, license keys or a store:** version 1 is free. A button in the About box takes gifts.
- **A post-fader choice for the room:** the room always hears the amp before the Amp bar.
- **An oversampling or Quality setting:** phase 2 measures the false tones (aliasing) of the built-in amp first. A setting is added only if they are a problem.
- **Surround sound:** version 1 is mono and stereo.
- **Update checks, accounts and usage tracking:** the plugin never goes online.
- **A web page for the plugin:** that is a job for the Noise Meld website repo.

---

### Parts from others, and accounts

- **JUCE 9** (Plugin framework). The kit Split Mix is built on. It makes the plugin formats, loads other plugins and draws the screen. Used under its AGPLv3 open source license, which costs nothing. Needed from Michael: None.
- **Neural Amp Modeler Core** (Built-in amp). The open source engine (MIT license) that plays amp captures. The captures are separate files, and each one needs its maker's permission before it ships. Needed from Michael: Written permission for each bundled capture.
- **CLAP extensions for JUCE** (CLAP format). JUCE cannot make CLAP plugins by itself yet. This free add-on (MIT license) does. Needed from Michael: None.
- **GitHub Actions** (Automatic builds). GitHub's build machines make and check the plugin on Mac, Windows and Linux after each change. Build time is free for a public repo and limited for a private one. Needed from Michael: Nothing new.
- **Apple Developer account** (Mac signing). Apple checks and stamps the Mac installer, so it opens without a warning. Needed in phase 6. Needed from Michael: `APPLE_ID`, `APPLE_TEAM_ID`, `APPLE_APP_PASSWORD`, A Developer ID Application certificate, A Developer ID Installer certificate.
- **Azure Artifact Signing** (Windows signing). Microsoft's signing service, about $9.99 a month. It stamps the Windows installer with the business name, and it works from GitHub's build machines. Microsoft checks the business first, which takes a few business days, so start before phase 6. A new signed file can still show a Windows warning until Windows has seen it enough. Needed from Michael: An Azure account with a signing account and a certificate profile, `AZURE_TENANT_ID`, `AZURE_CLIENT_ID`, `AZURE_CLIENT_SECRET`.
- **A support page** (Gifts). A page where people can send a gift to support Split Mix. The About box and the README link to it. The service is not chosen yet. Needed from Michael: An account on the chosen service.

---

### Data model

What Split Mix needs to remember.

#### Session

What the DAW project saves for one copy of Split Mix.

- **layer levels:** Clean, Amp and Room, each from 0 to 100%
- **mute and solo:** on or off for each layer
- **input and output:** the two gain settings
- **amp controls:** Filter, Drive, Tone, Cab (a built-in cabinet or a cab file), Flip, and mono or stereo
- **room controls:** Filter, Size, Distance, Tone and Flip
- **pan and width:** for each layer
- **bypass:** on or off
- **level match:** on or off
- **amp slot and room slot:** what is loaded in each
- **extra outputs:** which layers also go to their own output
- **room hears:** the amp only, or the amp and the clean sound
- **A and B (phase 5):** two full settings, each with its own amp slot, room slot, plugin settings and knob links, and which side is heard
- **A/B morph (phase 5b):** where the crossfader sits between A and B

Related to: Slot, Knob link.

#### Slot

One of two places for a sound: the amp and the room.

- **source:** built in, the user's plugin, a file, or empty
- **choice:** which built-in sound, which plugin or which file
- **plugin settings:** everything the loaded plugin needs to come back exactly as it was
- **on or off:** an off slot makes its layer silent
- **delay:** how much delay the loaded plugin adds

Related to: Built-in sound, Installed plugin.

#### Preset

A named sound the user can come back to.

- **name:** what the user called it
- **contents:** everything a session holds
- **origin:** shipped with Split Mix, or made by the user
- **file:** each of the user's presets is one file on the disk, which can be copied and shared

Related to: Session.

#### Knob link

Lets the DAW turn a control inside a loaded plugin.

- **slot:** amp or room
- **knob number:** 1 to 8
- **control:** which control inside the loaded plugin it turns

Related to: Slot.

#### MIDI link

Ties a control to a knob or button on a controller.

- **control:** which Split Mix control
- **message:** which knob or button on the controller

Related to: Settings on this computer.

#### Settings on this computer

Choices that stay the same in every project.

- **theme:** light, dark or follow the system
- **window size:** from 75% to 200%
- **MIDI links:** the list of learned controls
- **audio and MIDI devices:** for the standalone app

Related to: MIDI link.

#### Installed plugin

One entry in the list of plugins found on the computer.

- **name and maker:** as the plugin reports them
- **format:** VST3 or AU
- **safe or skipped:** a plugin that crashed during the scan is skipped

Related to: Slot.

#### Built-in sound

An amp voice, a cabinet or a room that ships with Split Mix.

- **name and note:** a short name and one line about the sound
- **kind:** amp, cabinet or room
- **credit and permission:** who made it, and the license that lets it ship

Related to: Slot.

---

### Locked details

- Layout: the header, the display across the top, then, left to right in the order the sound travels, In, the Amp panel above the Room panel, Mix and Out. The window is 960 by 736 at 100% (it was 960 by 628 until phase 3b).
- Header, in one row: the Split Mix logo and name (a tap opens About), the preset bar, Undo and Redo, A and B, Help and Settings, Bypass, and the Noise Meld logo at the far right (Michael, 2026-12-04; before that the Noise Meld logo came first).
- Layer levels run from 0 to 100%. The defaults are Clean 70%, Amp 60% and Room 35%.
- Input and Drive run from -24 to +24 dB, and Output from -24 to +12 dB. All three default to 0 dB.
- Input trims the sound before the split, so it feeds all three layers. Drive, in the Amp panel, changes only the level into the amp.
- The Amp panel has Filter, Drive, Tone and Cab, in that order. Tone makes the amp layer darker or brighter, after the amp. Cab is a speaker cabinet after the amp: off, 1x12, 2x12 or 4x12, with 2x12 as the default. Loading the user's own amp plugin turns Cab off, and going back to a built-in amp brings Cab back to what it was. Stepping through the built-in amps never changes Cab. A press and hold on Cab opens a list with the built-in cabinets and the user's own cab file.
- Flip: the Amp and the Room each have a Flip button. It turns that layer's sound upside down in the mix, for a blend that sounds thin or hollow.
- Mono and stereo: Split Mix works on a mono track and on a stereo track. It offers mono in with mono out, mono in with stereo out, and stereo in with stereo out. The amp runs in mono, or in stereo with two amps, which the user chooses in the amp list. The room is stereo.
- The In and Out meters show one bar for a mono sound and two bars for stereo.
- Pan and Width: each layer has both. Pan runs from full left to full right. Width runs from mono to 150%. On a mono output they do nothing. Width does nothing for the amp while it runs in mono.
- Bypass lets the sound pass through unchanged. It keeps the same delay as when the plugin is on, and it fades so it never clicks. It is a parameter the DAW can see.
- Undo and redo work on changes to the sound. One gesture, such as a sweep across the bars, is one step. A and B hold two settings, and B starts as a copy of A.
- A and B each hold everything, the slots too: A and B can use different amp plugins and different room plugins (Michael, 2026-12-02). Both sides stay loaded, so a switch is instant, with no load wait and no second license box. Only the side heard runs. The DAW is told the larger delay of the two sides, and the other side is lined up to it, so a switch never changes the timing. A crossfader between A and B comes in phase 5b.
- Help: a tap on ? turns Help on. Then a tap or a pointer on any control shows what it does, at the top of the window, and nothing changes. Every control has a help text. The texts are `H` in `design/mockup/kit.js`.
- Filter: the Amp panel and the Room panel each have one Filter knob, like a DJ filter. It starts in the middle, which is off. Turned up, it is a low cut from 20 to 500 Hz; in the Amp it sits before the amp. Turned down, it is a high cut from 20 kHz down to 1 kHz; in the Amp it sits after the amp. In the Room the whole Filter sits after the room. No switch, no resonance. The tile's name follows its side: Filter, Low cut or High cut.
- The Room panel has Filter, Size, Distance and Tone. Size sets how long the room rings, for the built-in rooms and for a room file. Distance is a delay before the room, from 0 to 60 ms, like a microphone moved away from the amp. It shows as metres and milliseconds. Tone makes the room layer darker or brighter. With the user's own reverb plugin, Size is dim and says "In plugin".
- Each layer keeps its own level. With Level match on, the mix is as loud as the input after the Input trim, however the bars, the Drive, the Tone controls, the Cab and the room controls move.
- Level match never changes Input or Output while it works. They are plain volume controls, with Level match on or off. One exception (2026-12-02): a tap on the Level match switch hands its gain to Output (off) or takes it back (on), so the level does not jump. DAW automation of the switch does not. With both at 0 dB and Level match on, the plugin is as loud as when it is bypassed. Output comes after Level match.
- Level match holds still for Mute and Solo, so a muted or soloed layer is heard at its real level in the mix. It does make up the loudness when a bar is pulled to 0 or a panel is switched off.
- Level match moves slowly and smoothly while nothing changes. It never pumps with the music, and it holds its gain while no sound comes in. After a change it cannot calculate (Tone, Cab, a Filter, the room controls, another amp or room, a setting in the user's own plugin) it catches up in about half a second of sound (changed 2026-12-04: Michael heard the first version, which needed 4 to 8 seconds). A small number beside its switch shows the gain it adds.
- The room hears the amp before the Amp bar (pre-fader). The Amp bar and Amp Mute do not change the room. A chip between the two panels says what the room hears, and a tap on it adds the clean sound.
- Input and Output are one bar each, with the level meter inside the bar and the fader as a handle across it (Michael, 2026-12-04; they were slim faders beside their meters since phase 3b, and tiles before). From the handle down, the bar has a brighter shade, as every bar with a live level has under its line. A touch moves the handle from where it is and never jumps the level. The name under each opens its sheet.
- The In and Out meters go green, then yellow from −12 dB, then red from −3 dB. A line holds the loudest moment for 1.4 seconds, and the number under the meter shows it. Each mix bar is drawn like the In and Out bars (Michael, 2026-12-04): a handle for the level you set, and a meter in the layer's color that shows how loud the layer is in the mix right now, brighter under the handle. (Until then a bar had a pale fill and a bright part.)
- The display across the top shows a scope (each layer's wave, and the output) or the blend of the last 8 seconds. A tap switches. The three waves of the logo move with the three layers.
- The In and Out meters each have a clip light, in the top corner of the bar. It turns red when the level is too hot, and the number under the name turns red too. Both stay red until the bar is tapped.
- Touch: everything that can be tapped is at least 44 points tall at 100%, counting the invisible area around a small switch. The smallest text is 12 points.
- Mix bars: only the track takes a touch, plus 12 points above and below it. The icon, the name, the number and the gaps do nothing. The first 10 points of movement decide the gesture: mostly up or down keeps the finger on that one bar until it lifts, and mostly sideways is a sweep that sets every bar it crosses.
- A tap on the name under a bar opens the sheet for that layer: exact steps for its level, its pan and its width, a reset, and MIDI learn. A press and hold on a tile, or a right click, opens the sheet for that tile. A double tap on a tile resets it. A bar's track never opens a sheet on a long touch.
- Columns never change width. A long plugin name or file name is cut short with three dots.
- Sheets all have one size and one top edge, and stay open until Done. Messages show at the top for 5 seconds and never cover a control.
- Presets: a dot marks a preset with unsaved changes. The changes are kept when the user steps to another preset and back. Save on a built-in preset makes a copy.
- Defaults: no MIDI link exists until the user makes one, and the extra outputs are off.
- Theme: light, dark or follow the computer. A tap on the Noise Meld logo switches between light and dark.
- Style: a theme is a set of colors plus a surface style. Screen is the default (Michael's pick, 2026-12-02): a darker body with hard edges, keys on a lip, and the Mix panel and the display as dark screens where the layers glow. Soft, the raised look of phase 3, is the second choice in Settings. The layout and the icons never change.
- Window size: 75% to 200%, and only the sizes that fit on the screen are offered.
- The plugin takes keyboard focus only when the user tabs into it, so it never swallows the DAW's space bar.
- Mute and Solo change only the mix. A muted layer keeps running. More than one layer can be soloed, and then only the soloed layers play. Mute wins over Solo.
- The Amp panel and the Room panel each have an on and off switch. Off stops that processor, and its mix bar dims and says Off. With the Amp off, the room hears the clean sound, so Split Mix also works as clean plus room.
- The parameters a DAW sees: three levels, three mutes, three solos, three pans, three widths, Input, Output, Level match, Bypass, Amp filter, Amp drive, Amp tone, Cab, Amp flip, Amp stereo, Room size, Room distance, Room tone, Room flip, Amp on, Room on, what the room hears, built-in amp choice, built-in room choice, Amp knobs 1 to 8, Room knobs 1 to 8, and Room filter (added at the end in phase 3b).
- Each of the two panels is in one of these states: built in, your plugin, from a file, off, empty, missing, or could not load.
- Working names for the built-in amps: Tweed combo, Black panel clean, British crunch, Chime top boost, High gain stack, Bass tube head. For the rooms: Small studio, Wood room, Tiled room, Garage, Large hall, Stairwell. The cabinets are 1x12, 2x12 and 4x12.
- Colors: Clean and Input are green (#0E9470 on light, #2CCB98 on dark; until phase 3b Clean had no color). Amp is the Noise Meld orange, #DF5F2F. Room is the Noise Meld blue, #2F5FDF, and on the dark theme a lighter #5C83F2 so it can be seen. Solo is the Noise Meld yellow, #FFD42A. The warning light is #E5484D, and warning text is #B4262C on light and #FF7A7F on dark. `design/README.md` has the full table, with the colors of a muted bar and a switched off bar.
- The Split Mix logo is a loudspeaker dish with three sound waves, one per layer, all in the Noise Meld orange (Michael, 2026-12-04; before that it was a horn with one wave in each layer's color). Bypassed, it is gray. The Noise Meld logo sits at the top right, and tapping it switches between light and dark.
- Fonts: Outfit for text and Unbounded for the name. Both have an open font license, and both are in `design/mockup/fonts/`.
- The built-in amp and room add no delay.
- The standalone app has the same screen, plus a part of the settings for the audio and MIDI devices.
- Split Mix is free. The About box has a Support Split Mix button.
- Version 1.0 ships signed on Mac and Windows. The repo goes public once both installers are signed and the plugin works.
- Test in Bitwig and Reaper on the Mac mini first. Windows is tested on the Lenovo and Linux on the Dell in phase 6.

---

## Phase 1: Foundation

An empty Split Mix that builds on all three systems and loads in a DAW. Sound passes through unchanged.

### What gets built

- A plugin named Split Mix that builds on Mac, Windows and Linux as VST3 and CLAP, as AU on the Mac, and as LV2 on Linux.
- It loads on a mono track and on a stereo track.
- Automatic builds: each change is built and checked on all three systems by GitHub's build machines.
- Sound passes through unchanged, in mono and in stereo.
- A standalone app that builds on all three systems and passes sound from an input to an output.
- Every DAW parameter exists with its final name, so automation made later never breaks.
- A plain window that shows the name, the logo and the version.
- The open source license file and the list of parts from others.

### What phase 1 does NOT include

- Any change to the sound.
- The real screen.
- Installers. In this phase the plugin files are copied into place by hand.

### Done when

Michael loads Split Mix in Bitwig (CLAP and VST3) and in Reaper (VST3 and AU) on the Mac mini, hears his synth unchanged, and sees the full parameter list in the DAW. The standalone app opens on the Mac mini and passes sound. The build page shows green for Mac, Windows and Linux.

---

## Phase 2: Sound engine

Split Mix makes its sound. Everything is driven from the DAW's own parameter panel, because the real screen comes next.

### What gets built

- The three layers: Clean, Amp and Room, with one amp and the room after it.
- The built-in neural amp, with at least two test voices.
- The built-in room, with at least two test rooms.
- Level, Mute and Solo for each layer.
- On and off for the amp and for the room. With the amp off, the room hears the clean sound.
- Input, Output and Level match.
- The amp controls: Low cut, Drive, Tone and Cab, with at least two test cabinets.
- Flip for the Amp and for the Room.
- The amp in mono or in stereo, and Pan and Width for each layer.
- A bypass that stays in time and does not click.
- The room controls: Size, Distance and Tone.
- Timing: the clean sound lines up with the amp, and the DAW is told the total delay.
- The room hears the amp before the Amp bar, with the choice to add the clean sound.
- Extra outputs for each layer.
- The session saves and comes back with the DAW project.
- A measurement of the false tones (aliasing) that the built-in amp adds at high Drive, written in `log.md` with pictures, so Michael can decide on a Quality setting.

### What phase 2 does NOT include

- The real screen. Controls are turned from the DAW's parameter panel.
- An oversampling or Quality setting. This phase only measures.
- The user's own plugins and files.
- The final built-in sounds. Test sounds made in house stand in until permissions are settled.

### Done when

In Bitwig on the Mac mini, Michael blends the three layers from the parameter panel, mutes and solos each one, and hears the amp and the room. With Level match on, the output meter stays within about 1 dB while he moves the levels and the Drive, it follows Input and Output dB for dB, and it drops when he solos one layer. With Input and Output at 0 dB, the plugin sounds as loud as when it is bypassed. A sharp click through Clean and Amp together sounds like one click, not two. The project reopens with the same sound.

---

## Phase 3: The screen

The plugin gets its face: the design in `design/mockup/`, working, in light and dark.

### What gets built

- The full main screen from the mockup: In, the Amp and Room panels, Mix and Out, left to right.
- Mix bars that follow a touch on the track, a sideways sweep across all three, a scroll and the arrow keys. A stray touch beside a bar does nothing. A double tap on the name under a bar resets it.
- Mute and Solo buttons under each bar.
- Input and Output tiles, with meters and clip lights.
- The chip between the two panels that says what the room hears.
- Icons that redraw as values change, and a value bubble while a control moves.
- The three looks of a silent bar: muted, silenced by Solo, and switched off.
- The sheet for one layer (level, pan and width) and the sheet for one tile, with exact minus and plus steps and a reset. Their MIDI part comes in phase 5.
- The new header: Help, Settings and Bypass work. Undo, Redo, A and B are drawn, and start to work in phase 5.
- Help mode, with a help text for every control.
- Meters that show one bar for a mono sound and two for stereo.
- Flip buttons, the Low cut tile, and the list of built-in cabinets.
- The Amp panel and the Room panel: the name of the sound with arrows to step through the built-in ones, a list to choose from, an on and off switch, and three control tiles each.
- Light and dark themes. Tapping the Noise Meld logo switches them.
- A window that scales from 75% to 200% and remembers its size.
- A settings sheet with what already works: extra outputs, what the room hears, window size and theme.
- In the standalone app, the part of the settings that picks the audio and MIDI devices.

### What phase 3 does NOT include

- The user's own plugins and files. The Change list shows built-in sounds only.
- Presets, undo, redo, and A and B. The preset bar shows one default preset.
- MIDI learn.

### Done when

A tap on a bar's name, number or icon changes nothing, and a finger that drifts sideways while it moves one bar does not change the next bar. Next to `design/mockup/built/1-plugin.html`, the plugin screen matches in both themes at 100%. Every control on screen changes the sound. A one finger sweep across the bars sets all three. The window is sharp at 75%, 100% and 200%. The reviewer saves a screenshot of each.

---

## Phase 3b: Filter, meters and the look

Added by Michael on 2026-12-02, at the phase 3 gate. Split Mix gets a Filter knob for the amp and for the room, meters that read like meters, and a look of its own.

This phase changed these locked details. Michael picked the Screen look on 2026-12-02, and the locked details above are rewritten to match:

- The Amp panel has Filter, Drive, Tone and Cab. Filter takes the place of Low cut.
- The Room panel has Filter, Size, Distance and Tone.
- The parameters a DAW sees: "Amp low cut" becomes "Amp filter", and "Room filter" is new.
- The style. It was soft raised tiles, in the spirit of Baby Audio's Crystalline, and Michael does not want Split Mix to look like those plugins. Screen is the new default; Soft stays as a choice.
- The colors of the meters, and of Input and Clean (green, Michael's choice on 2026-12-02).
- The window: 960 by 736 at 100%, with the display across the top (Michael's choice on 2026-12-02).

### What gets built

- One Filter knob in the Amp panel and one in the Room panel, like a DJ filter: the bottom of its range is the biggest high cut, the middle is flat, and the top is the biggest low cut.
- The Filter in the engine, for the amp and for the room, with the parameters "Amp filter" and "Room filter".
- Meters that go green, yellow and red, with a line that holds the peak.
- Mix bars that also show the live level of their layer.
- A new default look, chosen by Michael from two candidates in the mockup. The layout and the icons stay.
- Themes as a set of colors plus a surface style, so that another look is a small job later. The soft look of phase 3 stays as a second choice.
- The three waves of the logo move with the three layers.
- A display across the top of the window: a scope with one wave per layer and the output, and the blend history of the last 8 seconds. A tap switches the view. The window grows by 108 points (added by Michael on 2026-12-02).
- A faster Windows build on GitHub.

### What phase 3b does NOT include

- The user's own plugins and files (phase 4).
- Presets, undo, redo, A and B, and MIDI learn (phase 5).
- More than two looks.

### Done when

Michael has picked the new look in the mockup, and the plugin matches it in light and dark at 100%. The Filter in each panel cuts highs when turned down and lows when turned up, and does nothing in the middle: Michael hears it in Bitwig. The In and Out meters go green, yellow and red and hold their peak, and each mix bar shows its layer's level while sound plays. The display across the top shows the three layers while sound plays, and a tap switches between the scope and the blend history. A DAW shows "Amp filter" and "Room filter". The Windows build on GitHub takes about 25 minutes or less.

---

## Phase 4: Your own plugins and files

The two slots open up. A user can load their own amp plugin, reverb plugin, amp capture or room recording.

### What gets built

- A scan that finds the plugins on the computer. A plugin that crashes during the scan is skipped and remembered, and the DAW stays up.
- The full Change list: Built in, Your plugins and From a file.
- Loading a VST3 plugin on any system, or an AU plugin on the Mac, into either slot.
- Open shows the loaded plugin's own window.
- The panel shows the maker and the delay. Timing stays right when the delay changes.
- Loading the user's own amp plugin turns Cab off. Size goes dim for the user's own reverb plugin.
- The loaded plugin and all its settings save with the DAW project and come back.
- A missing plugin shows as missing, with a Replace button, and never blocks the rest of the sound.
- Loading an amp capture file (.nam), a room recording file (.wav) and a cab file (.wav).
- Eight link knobs per loaded plugin. The user links a knob by touching a control in the plugin's window, and the DAW can then automate it.

### What phase 4 does NOT include

- Loading CLAP or LV2 plugins.
- More than one plugin per slot.
- Instrument plugins.

### Done when

In Bitwig on the Mac mini, Michael loads UADx Showtime 64 in the amp slot and Crystalline in the room slot, saves, closes and reopens the project, and hears the same sound. He links a knob to the amp's gain and automates it from Bitwig. A capture file downloaded from the web plays in the amp slot. A plugin that is known to crash on scan is skipped without taking Bitwig down.

---

## Phase 5: Presets, MIDI and settings

Split Mix becomes easy to live with: presets, MIDI learn, the rest of the settings and the final built-in sounds.

### What gets built

- Presets: a list, save, save as new, rename, delete, load and step through with the arrows. A dot marks unsaved changes, and they are kept when the user steps away and back.
- About ten presets that ship with the plugin.
- A preset that names a plugin the computer does not have loads the rest and shows the slot as missing.
- MIDI learn for every main control, with Mute and Solo, from the sheet that opens on a press and hold. Links are listed in the settings and can be cleared.
- The finished settings sheet, with the MIDI list and the help for the link knobs.
- Plugin folders in the settings: the user adds or removes folders, and the next scan also looks there (Michael, 2026-12-02). The mockup comes first.
- An About box: version, credits, the licenses of every part, a Support Split Mix button, and a Check for updates link that opens the web page. The plugin itself still never goes online.
- Undo and redo, and A and B. A and B can hold different amp and room plugins (see the locked details): B starts as a copy of A, with its own copies of A's plugins and their settings; both sides stay loaded and only the side heard runs; the DAW gets the larger delay of the two; a switch fades in about 30 ms. The project and a preset save both sides.
- Each of the user's presets as one file, and a button that shows the preset folder.
- The final built-in amp voices, cabinets and rooms, each with permission on record.
- A Stretch control for the room's recording, about 50% to 200%: slower makes the room bigger and darker, faster makes it smaller and brighter. It takes the place of the Room panel's Tone tile, so the Room panel shows Filter, Size, Distance and Stretch. "Room tone" stays a DAW parameter with no tile. With the user's own reverb plugin, Stretch is dim and says "In plugin", like Size. It is the DAW parameter "Room stretch", added at the end of the list (Michael, 2026-12-02). The mockup comes first.

### What phase 5 does NOT include

- Sharing presets online.
- Changing presets by MIDI program change.
- Typing a value with the keyboard.

### Done when

Michael saves a preset, restarts Bitwig and loads it again. He links a knob on his controller to the Room bar with MIDI learn, and it still works after a restart. He sets A with one amp plugin and B with another, and the A/B switch changes between them at once, in time. Every built-in sound in the list has a line in `design/content-permissions.md`.

---

## Phase 5b: The A/B crossfader

Added by Michael on 2026-12-02, at the phase 4 gate. A fader that moves the sound from A to B, so a song can travel from one setting to another.

### What gets built

- A crossfader between A and B, and a new DAW parameter, "A/B morph", added at the end of the list: 0% is A, 100% is B. The DAW can automate it.
- Controls that can slide, slide: Input, Drive, Tone, the Filters, Size, Distance, the bars, Pan, Width, Output and the eight knobs of a user's plugin (when both sides use the same plugin).
- What cannot slide is played twice and faded: in a slot where A and B differ (two amp plugins, two room plugins, two built-in amps, cabinets, rooms or files), both run and their sound is crossfaded at equal power. Both run only while the fader is between the ends; at full A or full B only one runs, so the extra computer power is spent only during a fade.
- Switches (Flip, on or off, mono or stereo, the room's feed) change at the middle, with the usual short fade.
- The timing stays right through the fade: both sides are lined up to the larger delay, as in phase 5.
- Level match keeps the loudness steady through a morph, as for a Drive move.
- The mockup comes first: where the fader sits (the header is full).

### What phase 5b does NOT include

- Sliding a plugin's own settings beyond its eight linked knobs.
- More than two settings to morph between.

### Done when

In Bitwig, Michael sets A with one amp plugin and one room plugin, and B with another amp plugin and another room plugin. He automates "A/B morph" from A to B over eight bars and hears a smooth change: no click, no jump in level with Level match on, and no shift in timing.

---

## Phase 6: Installers and release

Split Mix ships: one installer per system, tested on real machines, with the code made public.

### What gets built

- A Mac installer that Apple has signed and checked, for Apple silicon and Intel.
- A Windows installer, signed through Azure Artifact Signing.
- A Linux package for Debian and Ubuntu, and a plain archive for other systems, both with the LV2 version.
- A way to uninstall on each system.
- The standalone app inside each installer.
- A short user guide: how to use it, and the known limits in each DAW.
- Version 1.0 on the GitHub releases page, with release notes.
- The repo made public once the Mac and Windows installers are signed and the plugin works, after Michael's go.

### What phase 6 does NOT include

- A web page on noisemeld.com.
- A store, license keys or update checks.
- Pro Tools, iPhone and iPad.

### Done when

A fresh install works on the Mac mini, the Lenovo (Windows) and the Dell (Debian): Split Mix shows up in a DAW on each and makes sound. The Mac installer opens with no security warning, and the Windows installer shows the business name as its publisher. Michael has said go on the release and on making the repo public.
