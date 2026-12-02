# Design

The look and the behavior of Split Mix, locked on 2026-12-01. Build the plugin to match these pages.

An independent reviewer checked the mockup on the same day. The review and what was done about it are in `reviews/`.

## See it

Open the pages in a web browser. They work with a mouse and with touch, and they need no internet.

| Page | What it shows |
|---|---|
| `mockup/built/1-plugin.html` | The plugin itself. You can use it: sweep the bars, tap Mute and Solo, switch themes, open the lists, the presets, the settings and About. It makes no sound. |
| `mockup/built/2-logo-colors-sound-path.html` | The logo, the colors, light and dark side by side, and the path the sound takes. |
| `mockup/built/3-controls-and-slots.html` | Every control at low, middle and high, the states of a mix bar, and the rules behind the controls. |
| `mockup/built/4-daw-midi-gestures.html` | The seven states of the Amp and Room panels, what the DAW can control, MIDI learn, the standalone app, and every touch and mouse action. |
| `mockup/built/5-screens-and-flows.html` | Help mode, bypass and a mono track on the main screen. Then the other screens: one layer, one tile, the cabinet, choosing a sound or a plugin, the knobs for the DAW, presets, the settings, About and the licenses. |

## What is locked

- **Layout:** In, then the Amp panel above the Room panel, then Mix, then Out. Left to right, in the order the sound travels. 960 by 628 at 100%.
- **Columns never change width.** A long plugin name or file name is cut short with three dots. Test with a 60 character name.
- **Header:** in one row: the Noise Meld logo, the Split Mix horn and name (a tap opens About), the preset bar, Undo and Redo, A and B, Help, Settings and Bypass. Save is in the preset list.
- **Mix:** three tall bars, Clean, Amp and Room. Mute and Solo sit under each bar.
- **Gain:** Input trims the whole plugin before the split. Drive, in the Amp panel, pushes only the amp. Output is last. The In and Out meters each have a clip light.
- **Level match:** it makes up for the bars, Drive, Tone, Cab and the room controls, so the mix is as loud as the input after the Input trim. It never changes Input or Output. With both at 0 dB, the plugin is as loud as when it is bypassed. It holds still for Mute and Solo, so a soloed layer is heard at its real level in the mix.
- **Mute, Solo and the switches:** Mute and Solo change only the mix. Each of the two panels has an on and off switch that stops its processor. With the Amp off, the room hears the clean sound.
- **Amp panel:** Low cut, Drive, Tone and Cab, in the order of the sound. Low cut removes the bass before the amp and starts at Off. Cab is off, 1x12, 2x12, 4x12 or the user's own cab file. Loading the user's own amp plugin turns Cab off. Going back to a built-in amp brings Cab back to what it was.
- **Flip:** the Amp and the Room each have a Flip button in the panel's top row. It turns that layer's sound upside down, for a blend that sounds thin.
- **Mono and stereo:** Split Mix works on a mono track and on a stereo track. The amp runs in mono, or in stereo with two amps, chosen in the amp list. The meters show one bar for a mono sound and two for stereo.
- **Pan and Width:** each layer has both, in its sheet. A panned layer says so under its level.
- **Bypass, undo, compare:** Bypass stays in time and does not click. Undo and redo work on the sound, and one gesture is one step. A and B hold two settings, and B starts as a copy of A.
- **Help:** a tap on ? turns Help on. Then a tap or a pointer on anything shows what it does, at the top, and nothing changes. The texts are `H` in `mockup/kit.js`.
- **Room panel:** Size, Distance and Tone. Size works for the built-in rooms and for a room file. With the user's own reverb plugin it is dim and says "In plugin".
- **Room feed:** the room hears the amp before the Amp bar (pre-fader). The button between the two panels says so, and a tap on it adds the clean sound.
- **Logos:** the Split Mix logo is a loudspeaker horn with three sound waves, one per layer. A tap on the Noise Meld logo switches between light and dark.
- **Icons:** each control's icon redraws over the whole range of its value. The drawing code is `IC` in `mockup/kit.js`.
- **Style:** soft raised tiles on a matte surface, in the spirit of Baby Audio's Crystalline, with its own layout, colors and icons.
- **Fonts:** Outfit for text, Unbounded for the name. The files are in `mockup/fonts/`. Two text sizes on the main screen: 14 points for names and 12 points for values and notes. Nothing is smaller than 12.

## Touch rules

- Everything that can be tapped is at least 44 points tall at 100%. A small switch counts the invisible area around it.
- **Mix bars:** only the track takes a touch, plus 12 points above and below it. The icon, the name, the number and the gaps do nothing.
- **One bar, or all three:** the first 10 points of movement decide. Mostly up or down keeps the finger on that one bar until it lifts. Mostly sideways is a sweep, and every bar it crosses is set.
- **The name under a bar** is a button. A tap opens the sheet for that layer: exact steps for the level, the pan and the width, a reset, and MIDI learn. A long touch on a bar's track never opens a sheet.
- **Press and hold a tile**, or right click it, for its sheet: exact steps, a reset and MIDI learn. For Cab, the sheet is the list of cabinets. Double tap a tile to reset it.
- **A meter** clears its clip light when it is tapped anywhere.
- **Sheets** all have one size (600 by 520) and one top edge, and stay open until Done.
- **Messages** show at the top, over the preset name, for 5 seconds. They never cover a control.

## Colors

Every state has a plain color. Nothing is made with a filter or with see-through paint, so each value can be copied into the plugin as it is. The source is the top of `mockup/kit.css`.

| What | Light theme | Dark theme |
|---|---|---|
| Background | `#E3E5EA` | `#1B1C20` |
| Tile | `#ECEEF2` | `#25262C` |
| Text and icons | `#2A2C34` | `#E7E8ED` |
| Small gray text | `#5F636F` | `#8A8D98` |
| A control that does nothing right now | `#B4B7C1` | `#4B4D56` |
| Clean | `#343741` | `#DADCE3` |
| Amp | `#DF5F2F` | `#DF5F2F` |
| Room (icons, switch, logo wave) | `#2F5FDF` | `#5C83F2` |
| Solo, when lit | `#FFD42A` | `#FFD42A` |
| Warning light | `#E5484D` | `#E5484D` |
| Warning text | `#B4262C` | `#FF7A7F` |

The fill of a mix bar, from its top to its bottom, and its look when the layer is silent:

| Bar | Light: top, bottom | Light: muted | Dark: top, bottom | Dark: muted |
|---|---|---|---|---|
| Clean | `#6C6F7A`, `#343741` | `#A9ACB6` | `#8F929C`, `#DADCE3` | `#5A5C65` |
| Amp | `#EB9877`, `#DF5F2F` | `#EDB9A3` | `#A14B29`, `#DF5F2F` | `#6B3824` |
| Room | `#7C99EA`, `#2F5FDF` | `#AFC0F1` | `#4161BE`, `#5C83F2` | `#33457D` |

- **Muted, or silenced by another layer's Solo:** the muted color, at the same height, with the line on top kept.
- **Switched off:** no fill. A dashed outline at the level, and the word Off.

## Notes for the build

- The soft shadows are the costly part. Draw each tile, groove and panel once into an image for each theme and window size, and reuse it. Draw the meters, the fills and the icons on top as plain shapes.
- Offer only the window sizes that fit on the screen.
- Take keyboard focus only when the user tabs in, so the plugin never swallows the DAW's space bar.
- Ramp every level change over about 30 ms, so a tap on a bar never clicks.

## The files

| File | What it is |
|---|---|
| `mockup/kit.css` | Sizes, colors and shadows for both themes. |
| `mockup/kit.js` | The mockup's parts: the icons, the plugin, the sheets and the settings. |
| `mockup/*.body.html` | The content of each page. |
| `mockup/build.py` | Puts the files above into the pages in `mockup/built/`. |
| `mockup/fonts/` | Outfit and Unbounded, under the SIL Open Font License. |
| `mockup/nm-logo-144.png` | A small copy of the Noise Meld logo, for the pages. |
| `assets/noise-meld-logo.png` | The Noise Meld logo at full size, for the plugin. |
| `reviews/` | Reviews of the design, and what was done about each finding. |
| `content-permissions.md` | The amp captures and room recordings we may ship, and who said so. |

## Change the design

1. Edit `mockup/kit.css`, `mockup/kit.js` or a `.body.html` file.
2. Run `python3 design/mockup/build.py`.
3. Open the page and check it in light and dark.
4. Commit the source and the built pages together.

The names of the built-in amps and rooms in the mockup are working names. The plugin lists in the mockup are examples from Michael's Mac mini.
