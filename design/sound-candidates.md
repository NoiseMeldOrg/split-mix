# Sound candidates for Split Mix

Candidates for the built-in rooms, cabinets and amps, gathered for Michael to audition before anything replaces the in-house test sounds. Nothing here is bundled in the plugin yet.

## How to listen

All candidate files are saved outside git at:

`/Volumes/Dock SSD/Source/Repos/NoiseMeldOrg/split-mix-sound-candidates/`

Open Split Mix, tap the Amp or Room name (or press and hold Cab), choose **From a file**, and load files from `rooms/`, `cabs/` or `amps/`. Every file below was checked with `SplitMixHostTests --ir-folder` (0 refused) or verified as standard 48 kHz WaveNet `.nam`.

## Room candidates (real recorded spaces)

All seven room candidates are real acoustic impulse responses with clear redistribution licenses saved in `design/permissions/`.

| Sound | Kind | Maker | Link | License | Proof | How it sounds | Fixed name it could take |
|---|---|---|---|---|---|---|---|
| `rooms/hybridreverb2-studio-2m.wav` | room | Institute of Communication Acoustics, Ruhr University Bochum (Prof. Rainer Martin, Dr. Christian Borss) | https://github.com/jpcima/HybridReverb2-impulse-response-database | CC BY-SA 4.0 | `design/permissions/hybridreverb2-cc-by-sa-4.0.txt`, `design/permissions/hybridreverb2-readme.md` | Tight, controlled studio room at 2 m | Small studio |
| `rooms/hybridreverb2-livingroom-2m.wav` | room | Ruhr University Bochum (HybridReverb2) | https://github.com/jpcima/HybridReverb2-impulse-response-database | CC BY-SA 4.0 | `design/permissions/hybridreverb2-cc-by-sa-4.0.txt` | Warm medium domestic room at 2 m | Wood room |
| `rooms/hybridreverb2-bathroom-1m.wav` | room | Ruhr University Bochum (HybridReverb2) | https://github.com/jpcima/HybridReverb2-impulse-response-database | CC BY-SA 4.0 | `design/permissions/hybridreverb2-cc-by-sa-4.0.txt` | Bright, hard, reflective tile space at 1 m | Tiled room |
| `rooms/hive-funktion-one-stereo-96k.wav` | room | Balance Mastering (London club The Hive Project) | http://www.balancemastering.com/blog/free-funktion-one-impulse-responses-ir-irs-convolution/ | Free to distribute with link back | `design/permissions/balance-mastering-hive.txt` | Raw club room through a Funktion One PA | Garage (or Large hall) |
| `rooms/hybridreverb2-small-hall-4m.wav` | room | Ruhr University Bochum (HybridReverb2) | https://github.com/jpcima/HybridReverb2-impulse-response-database | CC BY-SA 4.0 | `design/permissions/hybridreverb2-cc-by-sa-4.0.txt` | Medium live hall at 4 m | Garage (alternate) |
| `rooms/hybridreverb2-large-hall-4m.wav` | room | Ruhr University Bochum (HybridReverb2) | https://github.com/jpcima/HybridReverb2-impulse-response-database | CC BY-SA 4.0 | `design/permissions/hybridreverb2-cc-by-sa-4.0.txt` | Wide, long concert hall at 4 m | Large hall |
| `rooms/hybridreverb2-church-4m.wav` | room | Ruhr University Bochum (HybridReverb2) | https://github.com/jpcima/HybridReverb2-impulse-response-database | CC BY-SA 4.0 | `design/permissions/hybridreverb2-cc-by-sa-4.0.txt` | Tall, long ringing stone space at 4 m | Stairwell |

Note: HybridReverb2 stores recordings as separate left/right FLAC files. The listening WAVs above merge `left_fl.flac` and `right_fr.flac` at 48 kHz stereo. Keeping the bundled IR files under CC BY-SA 4.0 with attribution satisfies the license without relicensing the audio under AGPLv3 (CC BY-SA 4.0's formal one-way compatibility is with GPLv3, not AGPLv3).

## Cabinet candidates

Two real miked 4x12 packs under CC0 1.0, plus three MIT-licensed synthesized cabinets (for 1x12 and 2x12 gaps until real CC0/CC BY 1x12 and 2x12 recordings are found or recorded in house).

| Sound | Kind | Maker | Link | License | Proof | How it sounds | Fixed name it could take |
|---|---|---|---|---|---|---|---|
| `cabs/jester-emerald-4x12-greenback-48k.wav` | cabinet | Bastian Karschewski (Jester Dyne Productions) | https://www.jester-dyne-productions.com/emerald-ir-pack/ | CC0 1.0 | `design/permissions/jester-dyne-emerald-pack-handbook.pdf` (page 3) | Real 1998 Marshall 1960AX 4x12 (Greenback G12M-25, SM57) | 4x12 (classic) |
| `cabs/jester-emerald-4x12-alt-48k.wav` | cabinet | Bastian Karschewski (Jester Dyne Productions) | https://www.jester-dyne-productions.com/emerald-ir-pack/ | CC0 1.0 | `design/permissions/jester-dyne-emerald-pack-handbook.pdf` (page 3) | Real 1998 Marshall 1960AX 4x12 (Greenback G12M-25, e606) | 2x12 or 4x12 alternate |
| `cabs/jester-brutal-4x12-sm57-48k.wav` | cabinet | Bastian Karschewski (Jester Dyne Productions) | https://www.jester-dyne-productions.com/brutal-ir-pack/ | CC0 1.0 | `design/permissions/jester-dyne-brutal-pack-handbook.pdf` (page 3) | Real modified 4x12 with Vintage 30, SM57 | 4x12 (modern) |
| `cabs/jester-brutal-4x12-v30-48k.wav` | cabinet | Bastian Karschewski (Jester Dyne Productions) | https://www.jester-dyne-productions.com/brutal-ir-pack/ | CC0 1.0 | `design/permissions/jester-dyne-brutal-pack-handbook.pdf` (page 3) | Real modified 4x12 with Vintage 30, PDMIC75 | 4x12 (modern alt) |
| `cabs/jester-brutal-4x12-dv77-48k.wav` | cabinet | Bastian Karschewski (Jester Dyne Productions) | https://www.jester-dyne-productions.com/brutal-ir-pack/ | CC0 1.0 | `design/permissions/jester-dyne-brutal-pack-handbook.pdf` (page 3) | Real modified 4x12 with Rockdriver Jr, SM57 | 4x12 (tight alt) |
| `cabs/tonetinkerer-1x12_vintage.wav` | cabinet (synthesized) | GuitarWiring (ToneTinkerer) | https://github.com/Tinkercaster/tonetinkerer | MIT | `design/permissions/tonetinkerer-mit-license.txt`, `design/permissions/tonetinkerer-assets.md` | Minimum-phase designed 1x12 curve | 1x12 (gap filler) |
| `cabs/tonetinkerer-2x12_open.wav` | cabinet (synthesized) | GuitarWiring (ToneTinkerer) | https://github.com/Tinkercaster/tonetinkerer | MIT | `design/permissions/tonetinkerer-mit-license.txt`, `design/permissions/tonetinkerer-assets.md` | Minimum-phase designed 2x12 open-back curve | 2x12 (gap filler) |
| `cabs/tonetinkerer-4x12_closed.wav` | cabinet (synthesized) | GuitarWiring (ToneTinkerer) | https://github.com/Tinkercaster/tonetinkerer | MIT | `design/permissions/tonetinkerer-mit-license.txt`, `design/permissions/tonetinkerer-assets.md` | Minimum-phase designed 4x12 closed-back curve | 4x12 (synthetic ref) |

## Amp capture candidates

Publicly downloadable real-hardware `.nam` files on Tone3000 and GitHub rarely carry an explicit redistribution license (see "Rejected" below). Four MIT-licensed WaveNet captures from ToneTinkerer are ready to audition now. They are virtual captures trained on ToneTinkerer's own analytic tube-amp circuits (not commercial amp sims), so they are completely clean legally, though not hardware recordings.

| Sound | Kind | Maker | Link | License | Proof | How it sounds | Fixed name it could take |
|---|---|---|---|---|---|---|---|
| `amps/tonetinkerer-clean.nam` | amp capture (WaveNet, virtual circuit) | GuitarWiring (ToneTinkerer) | https://github.com/Tinkercaster/tonetinkerer | MIT | `design/permissions/tonetinkerer-mit-license.txt`, `design/permissions/tonetinkerer-assets.md` | Clean tube voice, breaks up when pushed | Black panel clean (or Tweed combo) |
| `amps/tonetinkerer-crunch.nam` | amp capture (WaveNet, virtual circuit) | GuitarWiring (ToneTinkerer) | https://github.com/Tinkercaster/tonetinkerer | MIT | `design/permissions/tonetinkerer-mit-license.txt`, `design/permissions/tonetinkerer-assets.md` | Cranked British-style mid crunch | British crunch |
| `amps/tonetinkerer-lead.nam` | amp capture (WaveNet, virtual circuit) | GuitarWiring (ToneTinkerer) | https://github.com/Tinkercaster/tonetinkerer | MIT | `design/permissions/tonetinkerer-mit-license.txt`, `design/permissions/tonetinkerer-assets.md` | Three-stage singing lead gain | Chime top boost (or Tweed combo) |
| `amps/tonetinkerer-metal.nam` | amp capture (WaveNet, virtual circuit) | GuitarWiring (ToneTinkerer) | https://github.com/Tinkercaster/tonetinkerer | MIT | `design/permissions/tonetinkerer-mit-license.txt`, `design/permissions/tonetinkerer-assets.md` | Tight four-stage high gain | High gain stack |

### Gaps still open for Michael's decision

- **Real hardware amp captures (all 6 slots, especially Tweed combo, Chime top boost and Bass tube head):** Almost no community `.nam` captures on Tone3000 carry a written CC0/CC BY redistribution license. Options:
  1. Email 2 or 3 favorite real-amp capture makers on Tone3000 and ask for written permission to bundle one capture each with credit in About / Licenses.
  2. Capture real hardware directly (or use the MIT ToneTinkerer captures plus two new in-house Noise Meld captures for Tweed and Bass tube head).
- **Real 1x12 and 2x12 cabinets:** Jester Dyne's CC0 packs cover 4x12 beautifully, leaving 1x12 and 2x12 open (ToneTinkerer's MIT synthesized 1x12 and 2x12 are in `cabs/` to compare).

## Checked and rejected (do not ship)

- **Pori Concert Hall / Omni IRs** (on Win-D): Non-commercial license only.
- **IMreverbs** (on Win-D): Unaltered / non-profit terms; avoid.
- **EchoThief**: Website states commercial licensing requires contacting `innovation@sdsu.edu`.
- **Digitopia / Casa da Musica (`Digitopia/IR`)**: No LICENSE file in the repository.
- **`pelennor2170/NAM_models`**: Re-uploads of Facebook group captures with a blanket GPLv3 file added by the collector, not individual maker consent.
- **Jester Dyne NAM zips (`Brunetti XL`, `Marshall MS-2`)**: Free to download on his site, but unlike his two IR packs, the NAM zips include no CC0 handbook or redistribution license.

## Next step after Michael listens

Once Michael listens to the files in `split-mix-sound-candidates/` and says yes to each one (or provides hardware captures / written permissions), we will resample to 48 kHz, trim, level-check, compute room `rt60Seconds` with `user::measureRingSeconds()`, move them into `resources/sounds/`, update `BuiltInSounds.cpp`, `design/content-permissions.md`, and `src/ui/Licenses.cpp`, re-measure start-up calibration time and aliasing, and re-tune the 10 built-in presets.
