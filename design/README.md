# Design

The look and the behavior of Split Mix, locked on 2026-12-01. Build the plugin to match these pages.

## See it

Open the pages in a web browser. They work with a mouse and with touch.

| Page | What it shows |
|---|---|
| `mockup/built/1-plugin.html` | The plugin itself. You can use it: sweep the bars, tap Mute and Solo, switch themes, open the lists, the settings and About. It makes no sound. |
| `mockup/built/2-logo-colors-sound-path.html` | The logo, the colors, light and dark side by side, and the path the sound takes. |
| `mockup/built/3-controls-and-slots.html` | Every control at low, middle and high, and the rules behind the controls. |
| `mockup/built/4-daw-midi-gestures.html` | The states of the Amp and Room panels, what the DAW can control, MIDI learn, the standalone app, and every touch and mouse action. |

## What is locked

- **Layout:** In, then the Amp panel above the Room panel, then Mix, then Out. Left to right, in the order the sound travels. 960 by 628 at 100%, scaling from 75% to 200%.
- **Mix:** three tall bars, Clean, Amp and Room. Touch sets a bar. A sweep across sets all three. Mute and Solo sit under each bar.
- **Gain:** Input trims the whole plugin before the split. Drive, in the Amp panel, pushes only the amp. Output is last. The In and Out meters each have a clip light.
- **Mute, Solo and the switches:** Mute and Solo change only the mix. Each of the two panels has an on and off switch that stops its processor. With the Amp off, the room hears the clean sound.
- **Amp panel:** Drive, Tone and Cab. Cab is off, 1x12, 2x12 or 4x12, and turns off when the user loads their own amp plugin.
- **Room panel:** Size, Distance and Tone. Size is dim when the user loads their own reverb plugin.
- **Room feed:** the room hears the amp before the Amp bar (pre-fader). A chip between the two panels says so, and a tap on it adds the clean sound.
- **Colors:** Clean has no color (`#343741` on light, `#DADCE3` on dark). Amp is the Noise Meld orange, `#DF5F2F`. Room is the Noise Meld blue, `#2F5FDF`. Solo is the Noise Meld yellow, `#FFD42A`.
- **Logos:** the Split Mix logo is a loudspeaker horn with three sound waves, one per layer. The Noise Meld logo sits at the top left, and tapping it switches between light and dark.
- **Icons:** each control's icon redraws as its value changes. The drawing code is `IC` in `mockup/kit.js`.
- **Style:** soft raised tiles on a matte surface, in the spirit of Baby Audio's Crystalline, with its own layout, colors and icons.
- **Fonts:** Outfit for text, Unbounded for the name.

## The files

| File | What it is |
|---|---|
| `mockup/kit.css` | Sizes, colors and shadows for both themes. |
| `mockup/kit.js` | The mockup's parts: the icons, the plugin, the lists and the settings. |
| `mockup/*.body.html` | The content of each page. |
| `mockup/build.py` | Puts the files above into the pages in `mockup/built/`. |
| `mockup/nm-logo-144.png` | A small copy of the Noise Meld logo, for the pages. |
| `assets/noise-meld-logo.png` | The Noise Meld logo at full size, for the plugin. |
| `content-permissions.md` | The amp captures and room recordings we may ship, and who said so. |

## Change the design

1. Edit `mockup/kit.css`, `mockup/kit.js` or a `.body.html` file.
2. Run `python3 design/mockup/build.py`.
3. Open the page and check it in light and dark.
4. Commit the source and the built pages together.

The names of the built-in amps and rooms in the mockup are working names. The plugin lists in the mockup are examples from Michael's Mac mini.
