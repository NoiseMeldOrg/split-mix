# Split Mix Audio DSP Bible

The engineering rules for how Split Mix processes sound. Follow this document for any DSP change, bug fix, review, or future Noise Meld audio plugin.

The sound engine lives in `src/engine/` and has zero dependency on the UI, presets, or plugin host wrapper. Every rule here is enforced by `tests/EngineTests.cpp` and `tests/HostTests.cpp`.

---

## 1. Real-time audio thread contract

Code running inside `processBlock` / `Engine::processChunk` must be bounded, deterministic, and wait-free:

1. **Zero heap allocation:** no `new`, `delete`, `std::vector` growth, `juce::String` formatting, `juce::MidiMessage` SysEx copies, or `std::function` heap captures. `EngineTests` and `HostTests` override global `operator new` and fail the build if a single byte is allocated while playing.
2. **Zero locks:** no `CriticalSection`, `std::mutex`, or `InterProcessLock`. Cross-thread handoffs use `std::atomic` (asserted `is_always_lock_free`), atomic pointer swaps with deferred retirement on the message thread, or lock-free ring buffers.
3. **Zero I/O or logging:** no disk reads, no IPC, no network calls, no `DBG`, no `std::cout`.
4. **Fixed chunking:** `Engine::process()` slices arbitrary host buffers into chunks of at most `Engine::maxChunk = 1024` samples so every internal scratch buffer is sized once in `prepare()`.
5. **Input and hosted-output sanitization:**
   - Every incoming sample is sanitized at the front of `processChunk`: non-finite values (`NaN`, `Inf`) become `0.0f`, and spikes are clamped to `[-16.0f, +16.0f]` (`+24 dBFS`).
   - Hosted plugin outputs are checked per block in `HostedSlot::process()`; any `NaN`, `Inf`, or sample above `1.0e4f` silences that block so a misbehaving plugin never blasts monitors or poisons downstream filters.

---

## 2. Signal flow and parallel alignment

Split Mix processes one input in three parallel layers (Clean, Amp, Room) and sums them back together:

```
Input --> Input Trim --> Split
  |---> Clean delay (alignAmp + alignRoom) ----------------------> Clean shape/fader ---\
  |---> Clean-for-Room delay (alignAmp) -----\                                           |
  |---> Amp stage(s) --> Amp pad (alignAmp) --+-> Room throws --> Room stage(s)          +--> Sum --> Level Match --> Output Trim --> Bypass crossfade
                                              |                     --> Room pad (alignRoom) --> Room shape/fader ---/
                                              \-> Amp wait (alignRoom) -----------------> Amp shape/fader ----------/
```

### Alignment rules

1. **Sample-accurate parallel phase alignment:**
   - Let `alignAmp = max(ampLatency[A], ampLatency[B])` (when Side B exists) and `alignRoom = max(roomLatency[A], roomLatency[B])`, each capped at `maxSlotDelaySeconds = 1.0 s`.
   - Each individual stage (`amp[0]`, `amp[1]`, `roomStage[0]`, `roomStage[1]`) is padded to `alignAmp` or `alignRoom` **before** A/B crossfading or summing. That guarantees zero comb-filtering during morphs and constant total plugin latency across A/B switches.
   - `cleanForRoom` waits `alignAmp` so the Clean and Amp throws enter the Room in phase.
   - `cleanBuf`, `inputLate` (Level match reference), and `dry` (Bypass path) wait `total = alignAmp + alignRoom`.
   - `ampBuf` waits `alignRoom` after feeding the Room.
   - Total latency reported to the DAW (`setLatencySamples`) is `alignAmp + alignRoom`.
2. **Smooth latency changes:** when a hosted plugin changes latency, `HostedSlot` fades out over 10 ms before re-preparing, and `alignGain` dips cleanly over 15 ms before latching new tap offsets so latency changes never click.
3. **Extra outputs (outputs 3-4, 5-6, 7-8):** carry the exact post-bar, post-Pan, post-Width, post-Mute/Solo, post-Level-match, post-Output contribution of Clean, Amp, and Room to the main mix.

---

## 3. Sample-rate safety and resampling

Every DSP stage must work cleanly from `22.05 kHz` to `192 kHz` (tested across odd rates in `EngineTests`):

1. **Corner frequency ceiling (`dsp::safeHz`):** every filter cutoff, shelf pivot, and resting frequency passes through `safeHz(hz, rate) = min(hz, 0.4 * rate)`. Never leave a resting filter at `20 kHz` without clamping; at `22.05 kHz` that exceeds Nyquist and blows up.
2. **Neural amp resampling (`SincResampler.h`):**
   - NAM captures run at their native sample rate (48 kHz for built-in amps; model's declared rate for user `.nam` files).
   - At matching host and model rates: zero resampling, zero resampling latency (`0` samples).
   - At mismatched rates (44.1, 88.2, 96, 192 kHz): a Kaiser-windowed polyphase sinc resampler handles host-to-model and model-to-host conversion with > 100 dB ultrasonic rejection and `0.000` sample parallel alignment error, reporting exact integer round-trip latency to `alignAmp`.
3. **Host-rate-independent room normalization:** impulse responses are resampled to host rate on the background `IrWorker` thread and normalized by RMS energy adjusted for sample-rate scaling so 48 kHz and 96 kHz match within 0.1 dB.
4. **DC blocking after nonlinear stages (`AmpStage`):**
   - Neural amps and asymmetric waveshapers produce DC offsets even on silence.
   - A 5 Hz 1st-order DC blocker sits after the amp stage. On `reset()` / model load, the blocker is seeded with the model's measured silence DC offset and flushed with silence blocks so idle output starts below `-120 dBFS` with no startup thump.
   - Idle neural models are flushed in amortized chunks (`<= 256` samples per block) so switching voices never spikes audio-thread CPU.

---

## 4. Smoothing, clicks, and zipper noise

1. **Every gain and continuous control is smoothed:**
   - `inputGain`, `outputGain`: multiplicative smoothing (smooth in dB).
   - `barGain`, `heardGain`, `flip`, `panL`, `panR`, `width`, `feedAmp`, `feedClean`, `ampPanel`, `roomPanel`, `bypassMix`, `matchOn`, `driveDb`: linear `SmoothedValue` ramps (`10` to `30 ms`).
   - `morphSmooth`: 30 ms ramp for A/B morph and A/B button clicks.
2. **Equal-power vs linear crossfades:**
   - Two different amps or two different rooms crossfade equal-power (`cos(m * pi/2)`, `sin(m * pi/2)`).
   - Two instances of the same hosted plugin (different unlinked state) crossfade linearly (`1 - m`, `m`) to avoid +3 dB correlated buildup.
3. **True reverb spillover on A/B switches (`Engine.cpp`):**
   - The Room morph uses **input-crossfade + output-sum**, never output-crossfade.
   - When switching A to B or B to A (by clicking A/B or sweeping the morph fader to 0% or 100%), the departing room stops receiving new input and continues processing zeros into its latency pad and summing into `roomBuf` so its tail rings out naturally.
   - Silence detector monitors post-pad peak; once `< -80 dBFS` (`1.0e-4f`) for `100 ms` (or at the hard cap of `6 s` for hosted plugins or `IR tail + 0.15 s` for built-in rooms, with a `50 ms` linear fade-out at the cap so infinite reverbs never click), the stage calls `clearAudioState()`, resets its `roomPad`, and parks at `0% CPU`.
   - Returning later to a parked room produces zero frozen-buffer bursts.
4. **Quiet bypass:** `getBypassParameter()` exposes Split Mix's own `bypass` parameter so the DAW keeps calling `processBlock`. Bypass crossfades smoothly to the latency-compensated `dry` tap line in 15 ms with zero timing shift.

---

## 5. Filters, Pan, Width, and Stretch

1. **One-knob DJ Filters (`Amp filter`, `Room filter`, range `-100` to `+100`):**
   - `0` is completely flat (bypassed smoothly).
   - **Amp filter:** negative (`-100..0`) applies a high cut (`1 kHz` up to `20 kHz`) **after** the amp; positive (`0..+100`) applies a low cut (`20 Hz` up to `500 Hz`) **before** the amp. Zero resonance.
   - **Room filter:** both sides sit **after** the room stage.
2. **Pan and Width (per layer):**
   - Constant-power pan law on stereo; mono tracks collapse cleanly without losing 3 dB.
   - Width runs `0%` (mono sum) to `100%` (natural stereo) to `200%` (M/S side boost, energy-clamped).
3. **Room Stretch (`50%` to `200%`, log2 scale, `100%` centered):**
   - Resamples the room impulse response on `IrWorker` so halving length makes the room smaller and brighter and doubling length makes it larger and darker, preserving rhythmic groove ratios for percussive IRs.
   - Built-in room IRs have any synthetic dry Dirac spike at sample 0 removed so the Room layer is 100% wet.
4. **Room throws (pre-fader):**
   - `room_send_clean` (default `0%`) and `room_send_amp` (default `100%`) independently feed the Room from `cleanForRoom` and `ampBuf` before the Mix faders.
   - When `amp_on` is off, `feedAmp` smoothly ramps to `0`, while `feedClean` stays wherever the user set it (no hidden auto-routing).

---

## 6. Level match

Level match holds output loudness equal to the post-Input-trim reference (`inputLate`) without pumping:

1. **Instant predictive compensation:**
   - Precomputed per-voice amp gain curves (`AmpCurve`) and Mix bar weights predict loudness changes sample-by-sample for Drive and bar moves, applying instant makeup gain with zero latency or lag.
   - For hosted amp plugins, `HostedSlot` measures the plugin's level curve on a short-lived background copy and refreshes it after user edits settle; unmeasurable plugins fall back gracefully to slow catch-up.
2. **Adaptive catch-up (`LevelMatch`):**
   - Steady state uses a slow `5 s` loudness time constant so sustained notes and dynamics never pump.
   - Whenever an unpredicted control changes (Tone, Cab, Filter, Size, Stretch, Pan, Width, Flip, slot swap, hosted plugin edit, A/B switch), `soundStamp` bumps and Level match enters fast catch-up (~0.5 s of audio) so loudness settles rapidly.
   - Continuous LFO modulation is chased for at most 4 seconds before settling back to slow measurement.
3. **Mute and Solo stability:** Level match ignores Mute and Solo so soloing a layer plays at its true mix level without jumping.
4. **UI handover:** tapping the Level match toggle on screen transfers its current gain into/out of `Output` so toggling Level match never causes a sudden volume jump (DAW automation stays a plain switch).

---

## 7. Tail length and metering

1. **`getTailLengthSeconds()`:** reports the true maximum active room tail (built-in IR tail or hosted plugin tail, capped at `60 s`) so DAW freeze/bounce/offline renders never truncate tails.
2. **Meters:**
   - UI meters consume atomic peak accumulators (`takePeaks`, `takeLayerPeaks`) at 30 Hz.
   - Local CLI/MCP metering (`readMetersSnapshot`) reads a parallel set of relaxed `last*Peak` atomics updated once per chunk, never stealing peaks from the UI and reset cleanly on `prepare()` and `release()`.
   - Scope ring (`4 x 8192` relaxed atomic floats) records mono Clean, Amp, Room, and Output waveforms lock-free.

---

## 8. DSP verification checklist

Before shipping any DSP change:

1. Run `ctest --test-dir build --output-on-failure` (must pass 100%: `engine`, `ui`, `host`, `parameter_list`).
2. Verify zero audio-thread allocations (`EngineTests` and `HostTests` allocation guards).
3. Verify across `44.1`, `48`, `88.2`, `96`, `192 kHz` (and `22.05 kHz` odd-rate safety).
4. Verify mono and stereo bus layouts, `reset()` silence floor (`< -110 dBFS`), NaN/Inf sanitization, A/B spillover continuity, and `pluginval` strictness 10 (VST3 and AU) + `auval`.
