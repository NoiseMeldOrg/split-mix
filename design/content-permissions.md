# Sounds we may ship

Split Mix ships with built-in amp voices, cabinets and rooms. Each one is a sound file made by a person, and that person decides who may pass it on. The amp engine is open source, but the sounds are not covered by its license.

A sound goes into the plugin only after it has a line in this table. That covers amp captures, cabinet recordings and room recordings.

| Sound | Kind | Made by | License or permission | Proof | Added |
|---|---|---|---|---|---|
| Tweed combo (`resources/sounds/test/test-amp-clean.nam`) | amp capture | Noise Meld, made in house (`tools/test-sounds/test_amp.py`) | Made in house (Noise Meld) | `tools/test-sounds/` makes it again | 2026-12-02 |
| Black panel clean (`resources/sounds/amp-black-panel-clean.nam`) | amp capture | GuitarWiring (ToneTinkerer), https://github.com/Tinkercaster/tonetinkerer | MIT | `design/permissions/tonetinkerer-mit-license.txt`, `design/permissions/tonetinkerer-assets.md` | 2026-12-04 |
| British crunch (`resources/sounds/amp-british-crunch.nam`) | amp capture | GuitarWiring (ToneTinkerer), https://github.com/Tinkercaster/tonetinkerer | MIT | `design/permissions/tonetinkerer-mit-license.txt`, `design/permissions/tonetinkerer-assets.md` | 2026-12-04 |
| Chime top boost (`resources/sounds/amp-chime-top-boost.nam`) | amp capture | GuitarWiring (ToneTinkerer), https://github.com/Tinkercaster/tonetinkerer | MIT | `design/permissions/tonetinkerer-mit-license.txt`, `design/permissions/tonetinkerer-assets.md` | 2026-12-04 |
| High gain stack (`resources/sounds/amp-high-gain-stack.nam`) | amp capture | GuitarWiring (ToneTinkerer), https://github.com/Tinkercaster/tonetinkerer | MIT | `design/permissions/tonetinkerer-mit-license.txt`, `design/permissions/tonetinkerer-assets.md` | 2026-12-04 |
| Bass tube head (`resources/sounds/test/test-amp-crunch.nam`) | amp capture | Noise Meld, made in house (`tools/test-sounds/test_amp.py`) | Made in house (Noise Meld) | `tools/test-sounds/` makes it again | 2026-12-02 |
| 1x12 (`resources/sounds/cab-1x12.wav`) | cabinet | GuitarWiring (ToneTinkerer), https://github.com/Tinkercaster/tonetinkerer (unit-energy normalized) | MIT | `design/permissions/tonetinkerer-mit-license.txt`, `design/permissions/tonetinkerer-assets.md` | 2026-12-04 |
| 2x12 (`resources/sounds/cab-2x12.wav`) | cabinet | GuitarWiring (ToneTinkerer), https://github.com/Tinkercaster/tonetinkerer (unit-energy normalized) | MIT | `design/permissions/tonetinkerer-mit-license.txt`, `design/permissions/tonetinkerer-assets.md` | 2026-12-04 |
| 4x12 (`resources/sounds/cab-4x12.wav`) | cabinet | Bastian Karschewski (Jester Dyne Productions, Emerald IR Pack), https://www.jester-dyne-productions.com/emerald-ir-pack/ (unit-energy normalized) | CC0 1.0 | `design/permissions/jester-dyne-emerald-pack-handbook.pdf` (page 3) | 2026-12-04 |
| Small studio (`resources/sounds/room-small-studio.wav`) | room | Institute of Communication Acoustics, Ruhr University Bochum (HybridReverb2, Prof. Rainer Martin, Dr. Christian Borss), https://github.com/jpcima/HybridReverb2-impulse-response-database | CC BY-SA 4.0 (audio file remains CC BY-SA 4.0) | `design/permissions/hybridreverb2-cc-by-sa-4.0.txt`, `design/permissions/hybridreverb2-readme.md` | 2026-12-04 |
| Wood room (`resources/sounds/room-wood-room.wav`) | room | Institute of Communication Acoustics, Ruhr University Bochum (HybridReverb2) | CC BY-SA 4.0 (audio file remains CC BY-SA 4.0) | `design/permissions/hybridreverb2-cc-by-sa-4.0.txt` | 2026-12-04 |
| Tiled room (`resources/sounds/room-tiled-room.wav`) | room | Institute of Communication Acoustics, Ruhr University Bochum (HybridReverb2) | CC BY-SA 4.0 (audio file remains CC BY-SA 4.0) | `design/permissions/hybridreverb2-cc-by-sa-4.0.txt` | 2026-12-04 |
| Garage (`resources/sounds/room-garage.wav`) | room | Balance Mastering (London club The Hive Project, resampled 96 kHz to 48 kHz), http://www.balancemastering.com/blog/free-funktion-one-impulse-responses-ir-irs-convolution/ | Free to distribute with link back | `design/permissions/balance-mastering-hive.txt` | 2026-12-04 |
| Large hall (`resources/sounds/room-large-hall.wav`) | room | Institute of Communication Acoustics, Ruhr University Bochum (HybridReverb2) | CC BY-SA 4.0 (audio file remains CC BY-SA 4.0) | `design/permissions/hybridreverb2-cc-by-sa-4.0.txt` | 2026-12-04 |
| Stairwell (`resources/sounds/room-stairwell.wav`) | room | Institute of Communication Acoustics, Ruhr University Bochum (HybridReverb2) | CC BY-SA 4.0 (audio file remains CC BY-SA 4.0) | `design/permissions/hybridreverb2-cc-by-sa-4.0.txt` | 2026-12-04 |
| Test room and cab fixtures (`resources/sounds/test/test-room-*.wav`, `test-cab-*.wav`) | test fixtures (not shipped in plugin) | Noise Meld, made by code (`tools/test-sounds/make_test_irs.py`) | test, made in house | `tools/test-sounds/` | 2026-12-02 |

## What counts as permission

- Michael made it himself, from gear he owns or from his own design.
- The maker released it under a license that allows passing it on inside a product, such as CC0 or CC BY. Write the license name and the link.
- The maker said yes in writing. Keep the message, and write where it is kept.

## What does not count

- A sound that is free to download. Free to use is not free to pass on.
- A capture of a plugin or an amp sim that is still sold or supported.
- A sound from a paid pack.

## Test sounds

Phases 2 to 4 need sounds before the final ones are chosen. Make them in house and list them here as "test, made in house". Replace them in phase 5.
