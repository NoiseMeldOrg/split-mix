# Roadmap

## Version 1.0, the first release

The cycle `cycles/2026-12-01-first-release/` builds it in six phases. Its `summary.md` says where things stand.

1. **Foundation.** An empty Split Mix that builds on Mac, Windows and Linux and loads in a DAW.
2. **Sound engine.** The three layers, the built-in amp and room with their controls, Mute, Solo, Level match, timing and extra outputs.
3. **The screen.** The design in `design/mockup/`, working, in light and dark.
4. **Your own plugins and files.** The slots load the user's plugins, amp captures and room recordings.
5. **Presets, MIDI and settings.** Presets, MIDI learn, the About box and the final built-in sounds.
6. **Installers and release.** One installer per system, and the code made public.

Version 1.0 is free and open source. It runs as VST3, AU and CLAP, and as a standalone app. It has a support link, not a price. The Mac and Windows installers are signed.

## Later, in no fixed order

- A Quality setting (oversampling), if the phase 2 measurement shows that the built-in amp needs it.
- Typing exact values into a control.
- An iPad and iPhone app. Apple does not let a plugin load other plugins there, so this is its own app. The standalone app in version 1 is the first step.
- A Pro Tools (AAX) version. It needs Avid's kit and paid signing, and its license does not fit open source as it stands.
- Loading CLAP and LV2 plugins in the slots.
- More built-in amps and rooms.
- A paid version. The open source license allows a price. A closed version, with code that is not public, needs a JUCE license first.
- A page for Split Mix on noisemeld.com.
