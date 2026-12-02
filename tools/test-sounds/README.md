# Test sounds

Split Mix needs amp voices, rooms and cabinets before the final ones are chosen in phase 5. These scripts make test sounds in house, from code only. Nothing here is copied from a product or a recording. Each output has a line in `design/content-permissions.md`.

These scripts are tools. Nothing in the plugin runs them.

## What each script does

| Script | Makes |
|---|---|
| `test_amp.py` | A small test amp in code: a pre-EQ, one or two soft clippers, a tone stack. It runs at 4 x 48 kHz so it adds no aliasing of its own. Two settings: `test-clean` and `test-crunch`. |
| `make_amp_training_data.py` | A 153 second training signal (sweeps, noise, synth chords, plucks, at many levels) and what the test amp makes of it. |
| `make_test_irs.py` | Two rooms (`test-room-small`, `test-room-hall`) and three cabinets (`test-cab-1x12`, `-2x12`, `-4x12`). |
| `measure_aliasing.py` | Renders a sine sweep through the built-in amp at Drive +24 dB and draws spectrograms, for the phase 2 aliasing measurement. |

## Make them again

You need [uv](https://docs.astral.sh/uv/). On a Mac with Apple silicon, training uses the GPU (MPS).

```sh
cd tools/test-sounds
uv venv --python-preference only-managed --python 3.13 .venv     # a Python with tkinter, which the trainer needs
uv pip install --python .venv/bin/python "neural-amp-modeler==0.13.0" numpy scipy soundfile matplotlib

# Rooms and cabinets (seconds)
.venv/bin/python make_test_irs.py ../../resources/sounds/test

# Amp voices (about an hour on an M2 Pro)
.venv/bin/python make_amp_training_data.py /tmp/split-mix-amp-data
# then, for each voice, train with nam-full (configs in this folder) and copy model.nam
.venv/bin/nam-full --no-show --no-plots nam-data-test-clean.json nam-model-lite.json nam-learning.json /tmp/out-clean
```

The `nam-*.json` files are the trainer's configs used for the files in `resources/sounds/test/`. Edit the data configs' `x_path` and `y_path` to where the training data went.

## Levels

A sample value of 1.0 at the capture's input is the hottest the plugin sends: a 0 dBFS synth with Drive at +24 dB. So the plugin scales its input by 1/15.85 (−24 dB) before the capture (`BuiltInSounds::modelInputScale`). The training signal covers −50 to −1 dBFS. Any final capture in phase 5 must be trained for the same range.
