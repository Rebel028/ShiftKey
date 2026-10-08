# Mono pitch-tracked engine: second pass (ticket 16)

Researched 2026-10-08. This pass extends `mono-engine.md` (first pass), whose baseline was x42 fat1 / zita-at1 Retuner. Activity dates come from the GitHub API (`pushed_at`). **(src)** marks my own reading of the source code. Nothing here has been checked by ear.

## TL;DR

- No new drop-in library turned up. The search found nothing reusable, maintained, real-time, tracked and in C/C++ beyond the Retuner and Autotalent/TalentedHack. Every "Whammy" or "pitch shift" in guitar suites, synths and hardware libraries falls into one of four groups:
  - Bernsee phase vocoder: Guitarix `gx_detune`, rakarrack `Shifter`/`Harmonizer`.
  - Untracked two-tap delay-line shifter: Clouds, Faust `ef.transpose`, DaisySP, hexefx, Airwindows, pitchedDelay.
  - Octave-only: Guitarix OC-2, terrarium-poly-octave.
  - Not usable: WORLD vocoder, sclang/Pd patches.
- Two finds are worth having:
  1. **Keith Lent's PSOLA, as implemented in SuperCollider `PitchShiftPA`** (GPL-3.0, active 2025). It is a tiny, pitch-synchronous algorithm with an independent **formant ratio**. It is not C++, but the core is about 40 lines and easy to transcribe.
  2. **Ready-made trackers** to pair with it:
     - Katja Vetter's **Helmholtz** SNAC/MPM tracker (BSD-3, plain C++, about 250 lines, via ChucK chugins). It is the strongest pick.
     - Cycfi **Q** `pitch_detector` (MIT, bitstream autocorrelation designed for guitar). It needs C++20.
- **fat1's +12 st ceiling is per-note, and a small patch can lift it.** Chaining two Retuners is the worse option (see below).

## Comparison

| Candidate | Method | Tracked | License | Last activity | Latency @48k | Range (mechanical) | Formant | Effort (MSVC/JUCE) | Verdict |
|---|---|---|---|---|---|---|---|---|---|
| **fat1 / zita-at1 Retuner (baseline)** | resample + jump by whole pitch periods, crossfade one fragment | yes, FFT-ACF 60–1200 Hz | GPL-2.0+ / GPL-3.0+ | 2026-09-07 | ~22 ms (fast mode ~3.3 ms) | Down: free. Up: capped per note, ≈ r ≤ 1 + max(frag, period)/frag, so ≈+12 st high notes, more on low notes; hard buffer cap r≈5 (src) | none, Whammy-like | small, plus about a 10-line patch for range | **#1** |
| **Lent PSOLA (PitchShiftPA algorithm) + Helmholtz tracker** | pitch-synchronous grains: 2-period Hann grains cut at f0 and emitted at f0·ratio; grain playback rate = formant ratio | yes, external tracker | PitchShiftPA GPL-3.0; Helmholtz BSD-3 | PSPA 2025-04; chugins 2026-05 | tracker window (~2–3 periods of lowest note, ~25–35 ms for 82 Hz) + ≤1 period | Up: unlimited (overlap = 2·ratio grains). Down: gaps below −12 st *unless* formant follows pitch | **independent knob**: preserve (1) or Whammy (=ratio). Maps onto `setFormant()` | small–medium: transcribe ~40-line core + ~250-line tracker; swap Mayer FFT for `juce::dsp::FFT` | **#2** |
| Csound `harmon2/3/4` (Vercoe 1996) | pitch-pulse extraction + re-placement (PSOLA-like), needs external pitch (`ptrack`/`pitch`) | external | LGPL-2.1+ | Csound active 2026-10 | ~1 period + tracker | up to 4 voices, ratio via koct/kfrq | formant-preserving by design | medium: 494-line C tied to Csound `OPDS`/`csound->` API | backup PSOLA reference |
| Autotalent / TalentedHack | pitch-synchronous OLA + ACF tracker, LPC formant | yes, 70–700 Hz | GPL-2.0+ / GPL-3.0 | TalentedHack 2022-02 | 20–40 ms | −48..+24 st clamp | yes | medium | still dead upstream (pass 1) |
| Guitarix `gx_detune` | Bernsee smbPitchShift phase vocoder + FFTW | no | GPL-2.0+ (WOL core) | 2026-10 | ≥ FFT frame | ±1 oct + semitones | no | easy, but adds nothing over Signalsmith/Rubber Band | reject |
| Guitarix `gx_oc_2` | Faust model of Boss OC-2 (flip-flop divider) | implicit | GPL | 2026-10 | ~0 | −1, −2 oct only | n/a | easy | reject (fixed intervals) |
| Guitarix tuner `gx_pitch_tracker` | FFT ACF tracker | – | GPL | 2026-10 | – | – | – | tracker only | alt tracker |
| rakarrack-plus `Shifter` / `Harmonizer` / `StereoHarm` | smbPitchShift PV; "Recognize" note detector for harmonies | partial (harmony only) | GPL-2.0 | 2026-05 | ≥ FFT frame | ±12 (whammy modes) | no | medium | reject (PV, poly-ish) |
| MDA Detune / RePsycho! | short modulated delay (cents) / transient-triggered slice resample | no | MIT/GPL ports | old | low | Detune: cents; RePsycho: drop only | no | trivial | reject |
| DISTRHO `pitchedDelay` | simpledetune delay line | no | GPL | 2025-09 | low | ±12 | no | trivial | reject |
| Mutable Clouds `pitch_shifter.h` | two-tap crossfading delay (Fairbanks) | no | MIT | 2023-12 | ~window | ±12–24 usable | no | trivial | reject (same as DaisySP) |
| Mutable Warps | frequency shifter, not pitch | – | MIT | 2023-12 | – | – | – | – | n/a |
| Faust `ef.transpose`, `ef.transpose_windowed`; `an.pitchTracker` | delay-line transposer; zero-crossing tracker | no / weak | MIT / STK | 2026-10 | ~window | ±12 typical | no | trivial | reject; the tracker is too crude for guitar |
| Teensy Audio granular, hexefx_audiolib_F32 | granular freeze/shift; delay-line shifter block | no | MIT | active | low | ±12 | no | trivial | reject |
| terrarium-poly-octave (schult) | filterbank octave doubling (Thuillier/Välimäki) | n/a (poly) | MIT | 2025-02 | ~few ms | −2, −1, +1 oct only | n/a | easy | reject (fixed intervals); possible future "octave" engine |
| Airwindows PitchNasty / PitchDelay / GlitchShifter | single-tap resample with wrap + switch smoothing | no | MIT | 2026-10 | low | ±12 (+bend) | no | trivial | reject (glitch FX by design) |
| Surge XT / Vital / Dexed | no pitch-shift FX (Surge: Nimbus = Clouds, Airwindows GlitchShifter) | – | GPL-3.0 | active | – | – | – | – | n/a |
| LSP plugins / ZynAddSubFX | no pitch shifter in tree (scanned) | – | LGPL-3 / GPL-2 | active | – | – | – | – | n/a |
| SuperCollider core `PitchShift`; sc3-plugins | untracked granular; `PitchDetection` (Tartini/Qitch) are trackers | – | GPL | 2026-09 | – | – | – | – | n/a (PitchShiftPA covered above) |
| Pd `helmholtz~` + PSOLA patches | SNAC tracker + patch-level PSOLA | yes | BSD-3 (tracker) | – | – | – | – | tracker reusable (see #2) | tracker only |
| WORLD vocoder | F0 (DIO/Harvest) + CheapTrick + D4C analysis-synthesis | yes | modified BSD | 2026-02 | analysis is utterance/frame based; only synthesis is real-time (README) | wide | yes | high | reject: speech vocoder, latency, buzzy on guitar |
| Vocal_Tune_Pico2 | YIN + TD-PSOLA on RP2040, uses Cycfi Q | yes | GPL-3.0 | created and last pushed 2026-09-06 (1 day) | ? | ? | ? | ? | reject: hobby/unvetted. It shows Q + PSOLA pair in the wild |
| Cycfi Q `pitch_detector` | bitstream ACF + hysteresis, onset flag, `predict_frequency()` | tracker | MIT | 2026-10-07 | ~2 periods of lowest freq (+fast predict) | – | – | header-only + infra submodule, **C++20** | alt tracker for #2 |
| aubio | YIN / YINFFT trackers | tracker | GPL-3.0 | 2026-04 | hop-based | – | – | library build | alt tracker |
| DAFx / academic | Haghparast-Penttinen-Välimäki DAFx-07 (TSM, no code found); HAW Hamburg MA thesis (polyphonic guitar latency) | – | – | – | – | – | – | – | no reusable code found |

Searches with no hit: "digitech whammy clone dsp" and "whammy pedal open source" found only toy or student JUCE repos. "polyoctave" found only terrarium-poly-octave. "psola c++" / "td-psola real-time" found Python and Rust (`tdpsola` crate, real-time listed as future work). Imogen (Ben Vining) has no public repo now.

## fat1 past +12 st: patch vs. chain

How the jump logic works today **(src, `retuner.cc` `process()`)**:
- Each fragment (128 samples at the 2× internal rate) the read head drifts by (r−1)·frag.
- At most one jump per fragment is allowed, of size `dr = cycle·ceil(frag/cycle)`.
- Up-shift holds while (r−1)·frag ≤ dr. That gives:

| Note | Cycle (internal) | dr | Max r |
|---|---|---|---|
| high notes, cycle < frag | – | ≈ frag | ≈ 2 (+12 st) |
| high-E 12th fret (659 Hz) | 146 | – | ≈ 2.1 |
| low E (82 Hz) | 1165 | 1165 | ≈ 10 |

- The lookahead target `ph = … + 2·r − 10` runs out of the 4096-sample internal buffer at r≈5 (+28 st). That is a second, hard cap.

**Patch (recommended, small):**
- Pick the jump as the smallest whole number of periods that covers the drift: `dr = cycle·ceil(max(frag, (r−1)·frag + margin)/cycle)`.
- Grow `_ipsize` (8192 or 16384) and rebase the lookahead target so the cap scales with r.
- Recompute `_ratio` per fragment for the 32-sample control rate (first pass).
- Cost: about 10 lines and a little more latency at high r.
- Open question: whether it sounds good at r≥4. Each fragment then becomes a crossfade between two heads, which is close to a hard PSOLA. **Listen.**

**Chaining two Retuners (not recommended):**
- It reaches only +24 st.
- It doubles latency (~44 ms normal, ~7 ms fast).
- It resamples twice.
- Stage 2 tracks the already-shifted signal. Its 1200 Hz `_ifmax` misses anything above about 600 Hz input. When tracking fails, the unvoiced path resets the playhead every fragment, so it becomes 128-sample granular. Fixing that means patching the code anyway, so patch once instead of chaining.

## Recommendation (listen prototype, top 2)

1. **fat1 Retuner, vendored and patched for range** (`retuner.{h,cc}`, `resampler*`, FFTW → `juce::dsp::FFT`, multi-period jump, bigger buffer, per-fragment ratio).
   - Real, maintained code.
   - Whammy-like timbre, because formants follow the pitch.
   - Lowest latency in fast mode.
   - Listen tests: ±12, +24, −24, −36 on low E and high E; legato and bends.
2. **Lent PSOLA transcribed from PitchShiftPA, driven by Helmholtz (SNAC, BSD-3)**, or the Retuner's own `findcycle()` to share code.
   - Pitch-synchronous grains, unlimited up-shift.
   - Formant knob: 1 = natural, ratio = Whammy. Formant = ratio also removes the down-shift gaps.
   - About 300 lines total. This is "our own algorithm" only in the sense of transcribing a published 1989 method from GPL reference code.
   - Gives ShiftKey a meaningful `setFormant()` in mono mode.

Build both behind the existing `PitchShifter` interface in one throwaway branch and pick by ear. Csound `harmon2` stays the backup PSOLA reference if Lent's grains sound buzzy on guitar.

## Sources

- fat1 retuner: https://github.com/x42/fat1.lv2/blob/master/src/retuner.cc
- PitchShiftPA: https://github.com/dyfer/PitchShiftPA (README, `Classes/PitchShiftPA.sc`); Lent 1989, CMJ 13(4) https://www.jstor.org/stable/3679554
- Helmholtz (SNAC, BSD-3): https://github.com/ccrma/chugins/tree/main/PitchTrack (`Helmholtz_dsp.cpp`); original http://www.katjaas.nl/helmholtz/helmholtz.html
- Cycfi Q: https://github.com/cycfi/q (`docs/.../pitch_detector.adoc`, `CMakeLists.txt` C++20)
- Csound harmon2/3/4: https://github.com/csound/csound/blob/master/Opcodes/harmon.c
- Guitarix: https://github.com/brummer10/guitarix (`trunk/src/LV2/gx_detune.lv2/detune.cc`, `gx_oc_2.lv2`, `gxtuner.lv2`)
- rakarrack-plus: https://github.com/Stazed/rakarrack-plus (`src/FX/Shifter.C`, `src/EFX_common/smbPitchShift.C`)
- Mutable Instruments: https://github.com/pichenettes/eurorack (`clouds/dsp/fx/pitch_shifter.h`)
- Faust: https://github.com/grame-cncm/faustlibraries (`misceffects.lib` transpose, `analyzers.lib` pitchTracker)
- Airwindows: https://github.com/airwindows/airwindows (`PitchNasty`, `PitchDelay`, `GlitchShifter`)
- DISTRHO Ports: https://github.com/DISTRHO/DISTRHO-Ports (`ports-juce5/pitchedDelay`)
- Surge XT: https://github.com/surge-synthesizer/surge; LSP: https://github.com/lsp-plugins/lsp-plugins
- terrarium-poly-octave: https://github.com/schult/terrarium-poly-octave
- hexefx: https://github.com/hexeguitar/hexefx_audiolib_F32
- WORLD: https://github.com/mmorise/World
- TalentedHack: https://github.com/jeremysalwen/TalentedHack
- Vocal_Tune_Pico2: https://github.com/altura-dsp/Vocal_Tune_Pico2
- DAFx-07 Haghparast et al.: https://dafx.de/paper-archive/details/68OcHesH2q-0CyfhEqyPhA
