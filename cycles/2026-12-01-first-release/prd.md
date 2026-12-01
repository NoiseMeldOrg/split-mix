# Split Mix

> **About this file:** this PRD belongs to the cycle folder `cycles/2026-12-01-first-release/`. It says what to build. The code and the repo's own docs are the truth for how. Nothing in the plugin may read or depend on this folder.

## What we're building

Split Mix is a free, open source audio plugin by Noise Meld. It plays one synth three ways at once: clean, through a guitar amp, and through a room. Three mix bars blend the layers back into one sound.

It is the studio trick Depeche Mode used in the late 1980s, when they sent synths through amps and recorded the amp and the room. Today that takes three tracks and careful routing in a DAW. Split Mix does it in one plugin.

It works as soon as it opens, because a neural amp and a room are built in. A user can also load their own amp plugin, reverb plugin, amp capture file or room recording.

Split Mix is written in C++ with JUCE. It runs on Mac, Windows and Linux as VST3, AU and CLAP. The code is open source under the AGPLv3 license. The build runs in six phases, and each phase ends with a review and Michael's go.

---

### What the plugin does

- **Three layers from one sound.** The sound splits into Clean, Amp and Room. There is one amp, and the room hears the amp.
- **Mix bars.** One tall bar per layer, from 0 to 100%. Touch a bar to set it, or slide one finger across all three.
- **Mute and Solo.** Each layer has a Mute and a Solo button under its bar, to check one layer fast.
- **Level match.** On by default. The output keeps the same loudness however the bars and the input move. A switch turns it off.
- **Input and Output.** Input sets how hard the sound hits the amp. Output sets the final level. Each has a meter.
- **Built-in amp and room.** A neural amp and a room are built in, with about six voices each. No other plugin is needed, and they add no delay.
- **Your own plugins and files.** Either slot can hold the user's own plugin, an amp capture file or a room recording. Open shows the plugin's own window.
- **Stays in time.** The clean sound waits so it lines up with the amp. Split Mix tells the DAW its total delay.
- **DAW and MIDI control.** Every main control is a plugin parameter. MIDI learn is built in. Eight link knobs per loaded plugin let the DAW reach inside it.
- **Extra outputs.** Besides the main mix, each layer can go to its own output for mixing in the DAW.
- **Presets.** Save, load and step through presets. A preset that names a missing plugin says so and offers a replacement.
- **A touch-friendly screen.** Soft tiles, icons that redraw as values change, light and dark themes, and a window that scales from 75% to 200%.
- **Installers.** One installer each for Mac, Windows and Linux.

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

- **An iPhone or iPad version:** Apple does not let a plugin load other plugins there. It needs its own app, later.
- **Pro Tools (AAX):** its kit does not fit an open source license, and it needs paid signing.
- **A standalone app:** version 1 runs inside a DAW only.
- **Loading CLAP or LV2 plugins in the slots:** version 1 loads VST3 plugins on every system and AU plugins on the Mac.
- **More than one plugin per slot:** one amp and one room keep it simple. Chains can come later.
- **Tone controls for the built-in amp:** a capture is one fixed sound. The user picks another capture or loads a plugin.
- **Making amp captures:** captures are made with other tools.
- **Browsing or downloading captures inside the plugin:** the user downloads files with a web browser and loads them.
- **Typing exact values:** planned for a later version.
- **A paid version, license keys or a store:** version 1 is free.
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
- **Windows signing certificate** (Windows signing). Stamps the Windows installer so Windows trusts it. It costs money, so the choice waits for phase 6. Needed from Michael: Decided in phase 6.

---

### Data model

What Split Mix needs to remember.

#### Session

What the DAW project saves for one copy of Split Mix.

- **layer levels:** Clean, Amp and Room, each from 0 to 100%
- **mute and solo:** on or off for each layer
- **input and output:** the two gain settings
- **level match:** on or off
- **amp slot and room slot:** what is loaded in each
- **extra outputs:** which layers also go to their own output
- **room hears:** the amp only, or the amp and the clean sound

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

Related to: MIDI link.

#### Installed plugin

One entry in the list of plugins found on the computer.

- **name and maker:** as the plugin reports them
- **format:** VST3 or AU
- **safe or skipped:** a plugin that crashed during the scan is skipped

Related to: Slot.

#### Built-in sound

An amp voice or a room that ships with Split Mix.

- **name and note:** a short name and one line about the sound
- **kind:** amp or room
- **credit and permission:** who made it, and the license that lets it ship

Related to: Slot.

---

### Locked details

- Layout, left to right, in the order the sound travels: In, Rig, Mix, Out. The window is 960 by 628 at 100%.
- Layer levels run from 0 to 100%. The defaults are Clean 70%, Amp 60% and Room 35%.
- Input runs from -24 to +24 dB and Output from -24 to +12 dB. Both default to 0 dB.
- Each layer keeps its own level. Level match only holds the output loudness steady.
- Mute wins over Solo. When any layer is soloed, only soloed layers play.
- The parameters a DAW sees: three levels, three mutes, three solos, Input, Output, Level match, Amp on, Room on, built-in amp choice, built-in room choice, Amp knobs 1 to 8 and Room knobs 1 to 8.
- A slot is in one of these states: built in, your plugin, from a file, off, empty or missing.
- Working names for the built-in amps: Tweed combo, Black panel clean, British crunch, Chime top boost, High gain stack, Bass tube head. For the rooms: Small studio, Wood room, Tiled room, Garage, Large hall, Stairwell.
- Colors: Clean has no color (#343741 on light, #DADCE3 on dark). Amp is the Noise Meld orange, #DF5F2F. Room is the Noise Meld blue, #2F5FDF. Solo is the Noise Meld yellow, #FFD42A.
- The Split Mix logo is a loudspeaker horn with three sound waves, one per layer. The Noise Meld logo sits at the top left, and tapping it switches between light and dark.
- Fonts: Outfit for text and Unbounded for the name. Both have an open font license.
- Sound in can be mono or stereo. Sound out is stereo.
- The built-in amp and room add no delay.
- Test in Bitwig and Reaper on the Mac mini first. Windows is tested on the Lenovo and Linux on the Dell in phase 6.

---

## Phase 1: Foundation

An empty Split Mix that builds on all three systems and loads in a DAW. Sound passes through unchanged.

### What gets built

- A plugin named Split Mix that builds on Mac, Windows and Linux as VST3 and CLAP, and as AU on the Mac.
- Automatic builds: each change is built and checked on all three systems by GitHub's build machines.
- Sound passes through unchanged, in mono and in stereo.
- Every DAW parameter exists with its final name, so automation made later never breaks.
- A plain window that shows the name, the logo and the version.
- The open source license file and the list of parts from others.

### What phase 1 does NOT include

- Any change to the sound.
- The real screen.
- Installers. In this phase the plugin files are copied into place by hand.

### Done when

Michael loads Split Mix in Bitwig (CLAP and VST3) and in Reaper (VST3 and AU) on the Mac mini, hears his synth unchanged, and sees the full parameter list in the DAW. The build page shows green for Mac, Windows and Linux.

---

## Phase 2: Sound engine

Split Mix makes its sound. Everything is driven from the DAW's own parameter panel, because the real screen comes next.

### What gets built

- The three layers: Clean, Amp and Room, with one amp and the room after it.
- The built-in neural amp, with at least two test voices.
- The built-in room, with at least two test rooms.
- Level, Mute and Solo for each layer.
- Level match, Input and Output.
- Timing: the clean sound lines up with the amp, and the DAW is told the total delay.
- Extra outputs for each layer, and the choice of what the room hears.
- The session saves and comes back with the DAW project.

### What phase 2 does NOT include

- The real screen. Controls are turned from the DAW's parameter panel.
- The user's own plugins and files.
- The final built-in sounds. Test sounds made in house stand in until permissions are settled.

### Done when

In Bitwig on the Mac mini, Michael blends the three layers from the parameter panel, mutes and solos each one, and hears the amp and the room. With Level match on, the output meter stays within about 1 dB while he moves the levels and the Input. A sharp click through Clean and Amp together sounds like one click, not two. The project reopens with the same sound.

---

## Phase 3: The screen

The plugin gets its face: the design in `design/mockup/`, working, in light and dark.

### What gets built

- The full main screen from the mockup: In, Rig, Mix and Out, left to right.
- Mix bars that follow a touch, a sweep across all three, a scroll and the arrow keys. A double tap resets a bar.
- Mute and Solo buttons under each bar.
- Input and Output tiles, with meters.
- Icons that redraw as values change, and a value bubble while a control moves.
- Slots that show the built-in amp and room, with arrows to step through them, a list to choose from, and an on and off dot.
- Light and dark themes. Tapping the Noise Meld logo switches them.
- A window that scales from 75% to 200% and remembers its size.
- A settings sheet with what already works: extra outputs, what the room hears, window size and theme.

### What phase 3 does NOT include

- The user's own plugins and files. The Change list shows built-in sounds only.
- Presets. The preset bar shows one default preset.
- MIDI learn.

### Done when

Next to `design/mockup/built/1-plugin.html`, the plugin screen matches in both themes at 100%. Every control on screen changes the sound. A one finger sweep across the bars sets all three. The window is sharp at 75%, 100% and 200%. The reviewer saves a screenshot of each.

---

## Phase 4: Your own plugins and files

The two slots open up. A user can load their own amp plugin, reverb plugin, amp capture or room recording.

### What gets built

- A scan that finds the plugins on the computer. A plugin that crashes during the scan is skipped and remembered, and the DAW stays up.
- The full Change list: Built in, Your plugins and From a file.
- Loading a VST3 plugin on any system, or an AU plugin on the Mac, into either slot.
- Open shows the loaded plugin's own window.
- The slot shows the maker and the delay. Timing stays right when the delay changes.
- The loaded plugin and all its settings save with the DAW project and come back.
- A missing plugin shows as missing, with a Replace button, and never blocks the rest of the sound.
- Loading an amp capture file (.nam) and a room recording file (.wav).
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

- Presets: save, rename, delete, load and step through with the arrows.
- About ten presets that ship with the plugin.
- A preset that names a plugin the computer does not have loads the rest and shows the slot as missing.
- MIDI learn for every main control, with Mute and Solo. Links are listed in the settings and can be cleared.
- The finished settings sheet, with the MIDI list and the help for the link knobs.
- An About box: version, credits and the licenses of every part.
- The final built-in amp voices and rooms, each with permission on record.

### What phase 5 does NOT include

- Sharing presets online.
- Changing presets by MIDI program change.
- Typing exact values.

### Done when

Michael saves a preset, restarts Bitwig and loads it again. He links a knob on his controller to the Room bar with MIDI learn, and it still works after a restart. Every built-in sound in the list has a line in `design/content-permissions.md`.

---

## Phase 6: Installers and release

Split Mix ships: one installer per system, tested on real machines, with the code made public.

### What gets built

- A Mac installer that Apple has signed and checked, for Apple silicon and Intel.
- A Windows installer.
- A Linux package for Debian and Ubuntu, and a plain archive for other systems.
- A short user guide: how to use it, and the known limits in each DAW.
- Version 1.0 on the GitHub releases page, with release notes.
- The repo made public, after Michael's go, because the license is open source.

### What phase 6 does NOT include

- A web page on noisemeld.com.
- A store, license keys or update checks.
- Pro Tools, iPhone and iPad.

### Done when

A fresh install works on the Mac mini, the Lenovo (Windows) and the Dell (Debian): Split Mix shows up in a DAW on each and makes sound. The Mac installer opens with no security warning. Michael has said go on the release and on making the repo public.
