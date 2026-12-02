# Sounds we may ship

Split Mix ships with built-in amp voices, cabinets and rooms. Each one is a sound file made by a person, and that person decides who may pass it on. The amp engine is open source, but the sounds are not covered by its license.

A sound goes into the plugin only after it has a line in this table. That covers amp captures, cabinet recordings and room recordings.

| Sound | Kind | Made by | License or permission | Proof | Added |
|---|---|---|---|---|---|
| Test clean (`resources/sounds/test/test-amp-clean.nam`) | amp capture | Noise Meld, made by code: a neural capture trained on an in-house test amp written in `tools/test-sounds/test_amp.py`, not modelled on any product | test, made in house | `tools/test-sounds/` makes it again | 2026-12-02 |
| Test crunch (`resources/sounds/test/test-amp-crunch.nam`) | amp capture | Noise Meld, made by code, as above | test, made in house | `tools/test-sounds/` | 2026-12-02 |
| Test small room (`resources/sounds/test/test-room-small.wav`) | room | Noise Meld, made by code (`make_test_irs.py`), no recording used | test, made in house | `tools/test-sounds/` | 2026-12-02 |
| Test hall (`resources/sounds/test/test-room-hall.wav`) | room | Noise Meld, made by code, no recording used | test, made in house | `tools/test-sounds/` | 2026-12-02 |
| Test cabinets 1x12, 2x12, 4x12 (`resources/sounds/test/test-cab-*.wav`) | cabinet | Noise Meld, made by code, no recording used | test, made in house | `tools/test-sounds/` | 2026-12-02 |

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
