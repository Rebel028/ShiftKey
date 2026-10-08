# Mono pitch-tracked engine: candidates (ticket 16)

Researched 2026-10-08. I read the source directly for fat1 (`x42/fat1.lv2` master, last commit 2026-09-07) and Autotalent (Debian `autotalent_0.2-6`). For the others I used the repo metadata from the GitHub API and the project pages. Claims marked **(src)** are my own reading of the code and have not been tested by ear.

## Summary

- Only two existing open-source projects do a pitch-tracked, pitch-synchronous mono shift in real time: **Fons Adriaensen's Retuner** (zita-at1, and its maintained fork x42 **fat1.lv2**) and **Autotalent**, with its port TalentedHack. Everything else is either not tracked or not C/C++.
  - Not tracked: SoundTouch (WSOLA), Bernsee smbPitchShift, stftPitchShift, Bungee, DaisySP/Faust delay-line shifters.
  - Not C/C++: TarsosDSP is Java; maxrmorrison/psola is Python.
- I found no real-time TD-PSOLA C++ library that is maintained and reusable as a library. GitHub only has Python or offline demos.
- Rubber Band has no mono or tracked mode. R2/R3 are both phase-vocoder engines.
- **Recommendation: vendor fat1's `retuner.{h,cc}` + `resampler{,-table}.{h,cc}` (about 1.2k lines).** It is the closest match to a Whammy: it resamples the input and jumps by whole pitch periods with a crossfade, which shifts formants the way a Whammy does. It has about 21 ms latency, or about 3 ms in fast mode, it tracks down to 60 Hz, it is GPLv2+/v3+, and it is active.
- Its catch is range. It was designed for corrections of about ±9 st, and the up-shift ceiling is roughly +12 st **(src)**. ±48 st needs a range policy, see the Open question at the end.

## Comparison

| Candidate | Method | Tracked | License | Activity | Latency @48k | Range | Formant | Build effort (MSVC, JUCE) |
|---|---|---|---|---|---|---|---|---|
| **fat1 / zita-at1 Retuner** | resample by ratio + jump by an integer number of pitch periods, raised-cosine crossfade; FFT autocorrelation tracker every 4 fragments | yes, 60–1200 Hz | retuner GPL-2.0+, resampler GPL-3.0+ (zita-at1: GPL-3.0+) | fat1 v0.8.11, commit 2026-09-07 | 1024+32 samples (~22 ms); fast mode 128+32 (~3.3 ms, analysis lags 10 ms) | down: no hard limit (src). Up: about +12 st (src). Plugin UI exposes ±2 offset + ±7 bend | none: formants shift like a Whammy | small: about 4 files, swap 2 FFTW calls for `juce::dsp::FFT`, M_PI define |
| Autotalent 0.2 (Baran) | pitch-synchronous OLA ("pitch-synchronous Fairbanks", i.e. PSOLA-like) + autocorrelation tracker | yes, 70–700 Hz | GPL-2.0+; bundled Mayer FFT has murky licence notes | dead since about 2011 (TalentedHack fork GPL-3.0, last push 2022) | buffer N=2048, so about 20–40 ms (src) | output clamped to −48..+24 st from A440 (src) | optional LPC formant correction (preserve or warp) | medium: single 1.6k-line LADSPA C file, globals per instance, needs de-LADSPA-ing |
| SoundTouch | WSOLA, untracked | no | LGPL-2.1 | active | "max ~100 ms" (official) | wide | none | easy, but phasey/doubling on guitar, no tracking advantage |
| DaisySP `PitchShifter` / Faust `transpose` | two crossfading modulated delay lines (Fairbanks) | no | MIT (DaisySP) | active | a few ms | about ±12 st usable | none | trivial, but untracked, so it warbles and comb-filters. Lower quality than the Retuner |
| stftPitchShift (jurihock) | STFT vocoder + cepstral formant | no | MIT | push 2025-09 | one FFT frame (≥ ~20 ms) | wide | yes | easy, but it is another poly engine, not mono |
| Bungee | granular phase vocoder | no | MPL-2.0 | push 2026-08 | about 20–40 ms | wide | no | easy, poly, duplicates existing engines |
| smbPitchShift (Bernsee) | phase vocoder | no | WOL (permissive) | static reference code | ≥ FFT size (~40 ms+) | wide | no | trivial, worse than Signalsmith already in tree |
| Rubber Band (R2/R3) | phase vocoder | no | GPL-2.0+ | already vendored | ≥ 50 ms | wide | yes | none, but no mono or tracked option exists |
| TarsosDSP | YIN + WSOLA/PSOLA-ish | yes | GPL-3.0 | active | – | – | – | Java, unusable |
| Signalsmith `dsp` | building blocks only (delay, interp, FFT) | – | MIT | active | – | – | – | no shifter. Using it would mean writing our own algorithm |

## Retuner details (recommended)

Sources: https://github.com/x42/fat1.lv2/tree/master/src (`retuner.h`, `retuner.cc`, `fat1.cc`, `lv2ttl/fat1.base.ttl.in`), zita-at1 quick guide https://kokkinizita.linuxaudio.org/linuxaudio/zita-at1-doc/quickguide.html.

- **API**: `Retuner(int fsamp)` allocates, so call it in `prepare()`. `process(int n, const float* in, float* out)` is mono, works with any n, and does no allocation. Setters: `set_corroffs(semitones)`, `set_corrgain`, `set_notemask`, `set_fastmode`.
- **As a plain shifter**: call `set_notemask(0)`. `finderror()` then forces error=0 (src). `set_corrgain(0)` too, and `set_corroffs(st)`. The ratio becomes `2^(st/12)`. zita-at1's guide says the same: "with Correction set to zero, Offset produces a constant pitch change."
- **Control rate**: `_ratio` is recomputed only on pitch-estimate fragments, every 4×128 samples at the 2× internal rate, which is 256 input samples (~5.3 ms) (src). Our 32-sample updates would be quantised to that. Fix: a one-line patch that recomputes `_ratio` at every fragment boundary (64 input samples), or applies it on `set_corroffs`.
- **Tracking**: FFT autocorrelation with a 2048-point window at the base rate (~43 ms, which is 3.5 periods of low E at 82 Hz). The accepted range is `fs/1200 .. fs/60`, so 60–1200 Hz covers guitar fundamentals up to about fret 22 on the high E (src). When a frame is unvoiced, the last ratio is held for 5 fragments, then it falls back to period = fragment size, which acts as a plain granular shift.
- **Range ceiling (src)**: each jump is `cycle*ceil(frsize/cycle)`, which is at least one fragment. At ratio r the read head drifts `(r−1)` fragments per fragment, so above r≈2 (+12 st) the jumps cannot keep up. The target lookahead `10 − 2r` fragments also reaches 0 at r=5. Down-shifts drift less than 1 fragment per fragment and are fine. **This must be checked by ear and test.**
- **Latency**: fat1 reports a constant 1024 samples (+32 resampler) at 44.1/48k, or 128+32 in fast mode. Report that through `latencySamples()`. Fast mode reads ahead of the analysis, so corrections land about 10 ms late, which is acceptable for a MIDI-driven shift.
- **Formant**: none, so `setFormant()` is a no-op for this engine. It shifts formants the way a Whammy does.
- **Stereo**: mono only. Sum L+R, process, and copy to both outputs. That is fine for a mono guitar line.
- **Dependencies**: FFTW3 (GPL-2.0+). Replace its 2 plans and 2 executes with `juce::dsp::FFT::performRealOnlyForwardTransform` / `...Inverse`, a small vendoring patch. The resampler is self-contained. MSVC needs `_USE_MATH_DEFINES`.
- **License fit**: GPL-2.0+ and GPL-3.0+ both combine into ShiftKey's GPL-3.0. Keep the headers.

## Why not Autotalent

It is a true PSOLA-style method and has optional LPC formant correction, which are both pluses. Against it:
- dead upstream
- written as LADSPA-shaped C
- 70–700 Hz tracker misses the guitar's upper register
- higher latency
- unclear licence notes on the FFT
- It is the fallback only if the Retuner's range ceiling proves fatal and formant-preserving mono becomes a requirement.

## Open question for planning

ShiftKey allows ±48 st, but the Retuner works mechanically only up to about +12 st. Large down-shifts work mechanically, but their quality below about −24 st has not been heard yet. Options:
1. Clamp the mono engine's range and show it in the UI.
2. Hand off to the poly engine outside that range.
3. Cascade two Retuners for big up-shifts, at 2× latency.

Decide before ticketing the integration.
