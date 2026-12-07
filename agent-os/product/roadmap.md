# Roadmap

## Version 1.0, the first release

The cycle `cycles/2026-12-01-first-release/` builds it in six phases, plus phase 3b, which Michael added on 2026-12-02. Its `summary.md` says where things stand.

1. **Foundation.** An empty Split Mix that builds on Mac, Windows and Linux and loads in a DAW.
2. **Sound engine.** The three layers, the built-in amp and room with their controls, Flip, Low cut, mono or stereo, Pan and Width, Mute, Solo, Level match, bypass, timing and extra outputs.
3. **The screen.** The design in `design/mockup/`, working, in light and dark, with Help mode.
   - **3b. Filter, meters and the look.** One Filter knob for the amp and one for the room, meters that go green, yellow and red, bars that show the live sound, Input and Output faders, the display across the top, and the Screen look as the default (Soft stays as a choice). The mockup changed first.
4. **Your own plugins and files.** The panels load the user's plugins, amp captures, room recordings and cab files.
5. **Presets, MIDI and settings.** Presets as files, undo and redo, A and B, MIDI learn, the About box and the final built-in sounds.
6. **Installers and release.** One installer per system, and the code made public.

Version 1.0 is free and open source. It runs as VST3, AU and CLAP, as LV2 on Linux, and as a standalone app. It has no price: it is on Gumroad as pay what you want, from $0 (Michael, 2026-12-02), and on the GitHub releases page. The Mac and Windows installers are signed.

## Version 1.1, live controls

The cycle `cycles/2026-12-07-live-controls/` plans and builds it. Its `summary.md` says where things stand. Michael chose the layout on 2026-12-07: the sound path on top, and a play strip at the bottom with A/B Morph (a timed morph, copy and swap) and eight macro faders. The picture is `cycles/2026-12-07-live-controls/sketches/arrange-3-compact.png`.

## On `main`, not yet in a release

These are built and tested, and go out with the next version. List each one in that version's release notes.

- **Quick save (2026-12-07).** Option-click or Cmd-click on the preset name (Alt or Ctrl on Windows and Linux) saves at once, with no sheet. Michael asked for it after the same gesture in PluginGuru Unify. The rule is in `design/ui-bible.md`, section 6. Before the release: a separate review with `juce-review`, and `scripts/check-local.sh`.

## Later, in no fixed order

- A Quality setting (oversampling), if the phase 2 measurement shows that the built-in amp needs it.
- Typing exact values into a control.
- Loading CLAP and LV2 plugins in the slots.
- More built-in amps and rooms.
- A paid version. The open source license allows a price. A closed version, with code that is not public, needs a JUCE license first.
- A plugins page on noisemeld.com, with Split Mix on it (Michael, 2026-12-02). A job for the website repo. Michael's model is Riverflux Audio: a page per plugin whose Download button goes to a free Gumroad listing.
- A third look: Screen with a light Mix panel, so in the light theme only the display stays dark (Michael's idea, 2026-12-02). The picture is `cycles/2026-12-01-first-release/phases/3b-filter-meters-look/screenshots/idea-light-mix-panel.png`. Since phase 3b a look is a palette in `src/ui/Theme.cpp` plus a few branches in the `box::` functions, so this is a small job. The mockup comes first.
- A folder of amp capture files to step through with the arrows, like the built-in amps (Michael, 2026-12-02).
- A `splitmix-ctl` command that saves some seconds of the output to a WAV file (2026-12-07). Today an AI or a script can set every control and read the levels, but it cannot record the real sound of a running Split Mix with loaded plugins. `SplitMixRender` covers only the built-in amps and rooms. Michael heard the idea and did not say go.
- A test of a plugin chainer in a slot, such as Metaplugin, Bidule, Plugin Buddy or Unify (Michael asked on 2026-12-07). It should work, because a slot loads any VST3 or AU effect, and one slot then holds a whole chain. None is installed on the Mac mini, so nobody has tried it. Things to check: the chainer reports its delay, Cab is set to Off, and the amp is set to Stereo.

## Possibly later

Michael has not decided on these. They are not in version 1. Ask him before any work on either one.

- **Pro Tools (AAX).** Each release would need signing with tools from Avid and PACE, an approval from Avid, and a physical iLok key.
- **iPad and iPhone.** Apple does not let a plugin load other plugins there, so it would be a separate app. The App Store also does not accept the open source license of JUCE, so it would need a JUCE license.
