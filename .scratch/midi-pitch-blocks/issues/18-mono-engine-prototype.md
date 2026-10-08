# Mono engine listen prototype

Type: prototype
Status: parked (2026-10-08) — user: all engines (mono+poly) sound bad; engine pick/development after UI + controls
Blocked by: 16

## Question

HITL. Add two mono engines to the `engine` dropdown behind `PitchShifter`: "Mono fat1" (normal + fast mode as two entries if cheap) and "Mono PSOLA" (Lent + Helmholtz). Listen in REAPER on single-note guitar: static ±12/±24, `pitch` envelope glides 0→+24 and 0→−24, square jumps, low E, fast lines, formant on/off (PSOLA). Decide: which mono engine(s) ship, usable range per engine and how out-of-range is handled (clamp + UI mark?), engine-offset constants (rerun `tools/pitch_offset.cpp`).

## Progress (2026-10-08)

Build part done. Listening (HITL) still open. Nothing committed.

### Vendored

| Dir | Upstream | Commit | License | Files |
|---|---|---|---|---|
| `external/fat1/` | https://github.com/x42/fat1.lv2 `src/` | `96b3da42673b8bb270e49acc6727ee7f9d53a20d` (2026-09-08) | retuner GPL-2.0+, resampler GPL-3.0+ (`COPYING` kept, headers kept) | `retuner.{h,cc}`, `resampler{,-table}.{h,cc}` |
| `external/helmholtz/` | https://github.com/ccrma/chugins `PitchTrack/` | `a7a1ee733fef8679d84c3e30d7e1f1a9570d2bde` (2025-01-02) | BSD-3, Katja Vetter (full text in README) | `Helmholtz_dsp.{h,cpp}` |
| (transcribed, not vendored) | https://github.com/dyfer/PitchShiftPA `Classes/PitchShiftPA.sc` | `024e456625b723ad51696160920d721318080726` | GPL-3.0, credited in `PsolaShifter` header | – |

The files are copied rather than added as submodules, because the sources need patches. Each change is marked `ShiftKey patch` and listed in the dir's README. CMake target `mono-engines` (static) is linked into ShiftKey and `pitch_offset`.

### Patches

fat1 Retuner:
- FFTW3 is replaced by `signalsmith::linear::RealFFT`, which is already in the tree and unnormalised like FFTW, so juce_dsp is not needed. The pthread mutex is replaced by `std::mutex`. `_USE_MATH_DEFINES` and `NOMINMAX` come from CMake.
- New `reset()`, for engine switches on the audio thread without allocating.
- The ratio is recomputed at every `process()` chunk. The wrapper feeds 64-sample chunks, and the host block sets the shift. Upstream recomputed it every 4 fragments, about 512 samples.
- Range:
  - The input buffer is doubled (8192 internal samples at 48k).
  - The pitch window now reads the newest samples.
  - Each jump is the smallest whole number of periods that covers `(r − 0.5)` fragments.
  - The target lag is `6 + 2·max(r,1)` fragments, rebased to the bigger buffer. The floor at r=1 keeps fast mode behind the writer on down-shifts.
  - The unvoiced reset and the fast read-ahead are now expressed in fragments.
  - Fixed a forward jump past the buffer end.
- Ratio slew limit per 128-sample fragment: +0.25 in fast mode, +3.75 in normal mode. Without it, fast mode clicked on square up-jumps because the read head overtook the writer. Cost: a fast-mode 0→+24 jump glides over about 12 fragments (~32 ms), and 0→+12 takes ~11 ms. Down-jumps are instant.
- Upstream bug fix: the resampler prefeed was a no-op (`out_count = 0`), so the first 64 input samples were dropped on start and on reset.
- Used as a plain shifter: `set_notemask(0)`, `set_corrgain(0)`, `set_corroffs(st)`. Stereo in is summed to mono and the output goes to both channels. `setFormant` is a no-op, so formants follow the pitch.

Helmholtz:
- The Mayer FFT is replaced by signalsmith `RealFFT`.
- `free` is used instead of `delete` on memory allocated with `calloc`.

PSOLA (`PsolaShifter` in `src/PitchShifter.h`, ~90 lines):
- Analysis marks are one tracked period apart (PitchShiftPA's LFSaw).
- Grains are Hann-windowed and 2 input periods long. They are emitted at `ratio/period` and read at rate `fr`: formant on gives fr=1, off gives fr=ratio.
- Differences from PitchShiftPA:
  - Grain output length is `2T/fr`, not `2T`, so formant-off keeps an overlap of 2 at any ratio, with no down-shift gaps.
  - For fr>1, grains start 1–2 whole periods back so they stay behind the writer.
  - Gain is `min(1, fr/ratio)`.
  - Interpolation is cubic Hermite.
- Tracker settings:
  - Helmholtz frame is 1024 at 48k, or 2048 above 50 kHz, with overlap 4.
  - Lowest period is 0.85·frame, which is 55 Hz at 48k.
  - The period updates when fidelity > 0.9 and is held otherwise.

### Engine entries (appended; existing order unchanged)

| idx | Name | Latency reported @48k |
|---|---|---|
| 3 | Mono fat1 | 1056 (1024 + 32 resampler, as fat1.cc) |
| 4 | Mono fat1 Fast | 160 (128 + 32) |
| 5 | Mono PSOLA | 113 (nominal: 4 + half period at 220 Hz; the true delay depends on pitch) |

The UI select fills itself from the param's `choices` (`ui/src/main.js`), so no UI change was needed.

### pitch_offset (220 Hz sine, 24 phases; existing engines are unchanged from ticket 15)

| Engine (lat) | Step | Mean | Min | Max | ms | Width |
|---|---|---|---|---|---|---|
| fat1 (1056) | 0→+12 | −1042 | −1057 | −1027 | −21.7 | 490 |
| fat1 (1056) | 0→−12 | −1042 | −1059 | −1025 | −21.7 | 498 |
| fat1 (1056) | +12→0 | −1042 | −1056 | −1027 | −21.7 | 489 |
| fat1 (1056) | −12→0 | −1042 | −1059 | −1026 | −21.7 | 497 |
| fat1 Fast (160) | 0→+12 | +11 | −49 | +60 | +0.2 | 428 |
| fat1 Fast (160) | 0→−12 | −146 | −163 | −130 | −3.0 | 498 |
| fat1 Fast (160) | +12→0 | −146 | −161 | −132 | −3.0 | 490 |
| fat1 Fast (160) | −12→0 | −103 | −147 | −68 | −2.2 | 514 |
| PSOLA (113) | 0→+12 | +62 | −42 | +166 | +1.3 | 595 |
| PSOLA (113) | 0→−12 | +223 | +17 | +404 | +4.6 | 488 |
| PSOLA (113) | +12→0 | +68 | −36 | +162 | +1.4 | 424 |
| PSOLA (113) | −12→0 | +217 | +8 | +409 | +4.5 | 725 |

What the numbers mean:
- The mono engines apply the new ratio at the read head immediately. The pitch change is not delayed by the reported latency, so the offset is about −latency.
- Candidate Block clock delays:
  - fat1 ≈ 1040.
  - fat1 Fast ≈ 150. Its +12 up-steps land ~3 ms later because of the slew limit.
  - PSOLA 0: it already lands 1–5 ms late, and a negative delay is impossible.

### Offline checks (g++ scratch harness in WSL, not committed)

- Static ±12/±24 on 82/220/659 Hz tones: all three engines are within ±4 cents of target. The 82 Hz cases are limited by the measurement grid.
- Glides 0→±24 over 1 s and square jumps every 250 ms on 82/196/440 Hz sines: no tracking failures, and no clicks after the slew-limit and prefeed fixes. The only remaining second-difference spikes are the slope kinks at the instant of an instant ratio jump.
- PSOLA formant-on on a 3-harmonic test tone keeps the spectral envelope, as designed: at +24 the output fundamental almost vanishes because the source has no energy at 4·f0. Expect a thin sound at large up-shifts on a dull tone.

### pluginval

Strictness 10, `--skip-gui-tests`: **SUCCESS**. Release build has 0 warnings.

### Known issues

- fat1 normal mode has ~22 ms latency. Its pitch changes land at the read head, ~1040 samples before the latency-compensated audio. Compensate with the Block clock delay above.
- fat1 is mechanically fine to ±24 in the tests above. Quality at r≥3 is unknown: every fragment becomes a crossfade between two heads, close to a hard PSOLA. Listen.
- fat1 Fast up-jumps are slew-limited (~32 ms for 0→+24).
- When the pitch estimate fails, fat1 holds the last period for 5 fragments, then falls back to granular with 128-sample fragments.
- fat1's pitch window is 2048 samples at 2×, so one period of the lowest note is about 43 ms.
- PSOLA's reported latency is nominal. The real delay is about half a period with formant on, and grows on Whammy-mode down-shifts (≈3.5 periods at −24, so ~43 ms on low E).
- PSOLA tracker floor is 55 Hz at 48k. Below fidelity 0.9 the last period is held, and pick noise or chords will warble.
- PSOLA with formant on and a down-shift below −12 leaves gaps, as expected from PitchShiftPA. Formant off fixes it.
- Helmholtz has no reset. After an engine switch, the first ~5 ms of PSOLA use a stale period.
- `Helmholtz_dsp.h` leaks macros (`t_float`, `SEEK`, `DEF*`) into everything that includes `PitchShifter.h`.
- `pitch` range is still ±24 st, so the open question of ±48 does not apply yet.

### HITL listening checklist (REAPER, single-note guitar DI, engines 3/4/5)

For each engine — Mono fat1, Mono fat1 Fast, Mono PSOLA with formant off and with formant on:

1. Static +12, −12, +24, −24 (type into `pitch`). Check artifacts, warble, metallic/granular sound, level jumps.
2. Envelope glide 0→+24 over ~1 s on `pitch`, held note. Check smoothness, zipper or steps, dropouts near the top.
3. Envelope glide 0→−24 over ~1 s. Check gaps or flutter near the bottom; PSOLA formant on should gap below −12.
4. Square jumps 0↔+12 and 0↔+24 at 1/8 notes. Check clicks at each jump; fat1 Fast should slur ~10–30 ms on up-jumps.
5. Low E (open, 82 Hz) and drop-D style low notes at ±12/±24. Check tracking holds, no octave errors, granular "buzz".
6. Fast lines and legato/hammer-ons at +12. Check tracking lag after note changes, smearing, transient damage.
7. Bends and vibrato at +12. Check that the pitch follows without warble.
8. PSOLA formant toggle at +12/−12: on = natural body; off = Whammy chipmunk/growl.
9. Timing: compare against dry on a muted parallel track with PDC. Check whether the pitch change sits on the beat (see Block clock delay candidates).
10. Engine switch during playback. Check for a click or burst on switch.

Decide: which mono engine(s) ship, usable range per engine (clamp + UI mark?), and offset constants (fat1 1040 / Fast 150 / PSOLA 0 candidates).
