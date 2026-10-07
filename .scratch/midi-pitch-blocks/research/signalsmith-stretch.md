# Signalsmith Stretch — research notes (real-time polyphonic guitar pitch shift, VST3 / C++17 / MSVC 2019)

Researched 2026-10-07 against primary sources only: the official repo, its README, `signalsmith-stretch.h` at tag `1.4.0`, `LICENSE.txt`, `CMakeLists.txt`, the `signalsmith-linear` 0.6.4 headers, and maintainer replies in the repo's issue tracker. Latency numbers below were additionally **verified by compiling and running the tagged code** (g++ 9.4, `-std=c++11` and `-std=c++17`, both pass) — see "Verification run".

## Summary

- Header-only C++11 phase-vocoder pitch/time library, MIT licensed, latest tag **1.4.0** (2026-09-25). Depends on header-only `signalsmith-linear` (pinned 0.6.4 via CMake FetchContent).
- Block-size agnostic: `process(in, inSamples, out, outSamples)` takes any sizes, per call, no fixed block; in != out gives time-stretch. Host blocks 32..2048 with in==out work directly (verified).
- Latency, `presetDefault`, 48 kHz: `inputLatency()=2880`, `outputLatency()=2880`, total **5760 samples = 120 ms** (150 ms with `splitComputation`). `presetCheaper`: 100 ms (140 ms split). 44.1 kHz: same ms. Lower latency is possible via `configure()` with smaller block/interval, at a quality cost (not quantified by the author).
- Pitch: `setTransposeSemitones(st, tonalityLimit)` / `setTransposeFactor`; formants: `setFormantFactor/Semitones(x, compensatePitch)` + `setFormantBase(f0/sr)`. Setters are plain member writes, no allocation, read at the next spectral frame; README explicitly describes feeding per-block automation values.
- Blocker check: **no hard blocker**. Caveats: 120 ms latency is high for live guitar (the author's low-latency path is `configure()` with smaller blocks); open issues report cent-level pitch errors at large shifts and ±7 dB formant-compensation level errors; the author states formant correction is "not as sharp as monophonic algorithms (such as PSOLA)"; transient handling is not documented.

## 1. Real-time API

Source: `signalsmith-stretch.h` @ 1.4.0 — https://github.com/Signalsmith-Audio/signalsmith-stretch/blob/1.4.0/signalsmith-stretch.h ; README — https://github.com/Signalsmith-Audio/signalsmith-stretch/blob/main/README.md

Class: `template<typename Sample=float, class RandomEngine=void> struct signalsmith::stretch::SignalsmithStretch` (header L35). Default ctor seeds from `std::random_device` (L38); `SignalsmithStretch(long seed)` also available (L39).

Exact signatures (header lines noted):

```cpp
void presetDefault(int nChannels, Sample sampleRate, bool splitComputation=false);   // L63: configure(ch, sr*0.12, sr*0.03, split)
void presetCheaper(int nChannels, Sample sampleRate, bool splitComputation=true);    // L66: configure(ch, sr*0.1,  sr*0.04, split)
void configure(int nChannels, int blockSamples, int intervalSamples, bool splitComputation=false); // L71
int  blockSamples() const; int intervalSamples() const; bool splitComputation() const; // L96-104
template<class Inputs, class Outputs>
void process(Inputs &&inputs, int inputSamples, Outputs &&outputs, int outputSamples); // L209-210
void reset();                                                                          // L49
int  inputLatency() const;  int outputLatency() const;                                 // L42-47
template<class Inputs> void seek(Inputs &&inputs, int inputSamples, double playbackRate); // L139-140
template<class Outputs> void flush(Outputs &&outputs, int outputSamples, Sample playbackRate=0); // L427
```

- Block sizes: README "Time-stretching": "To get a time-stretch, hand differently-sized input/output buffers to .process(). There's no maximum block size for either input or output." Input and output sizes may differ per call; equal sizes = pure pitch shift. No fixed block size is required. (README, section "Processing and resetting" / "Time-stretching".)
- Buffers: "The input/output buffers cannot be the same, but they can be any type where `buffer[channel][index]` gives you a sample. This might be `float **` or a `double **`..." (README). `inputSamples`/`outputSamples` are per-channel frame counts (issue #3, https://github.com/Signalsmith-Audio/signalsmith-stretch/issues/3).
- Reset: `stretch.reset()` "To clear the internal buffers" (README). In code (L49-61) it calls `stft.reset(0.1)`, re-assigns `_channelBands` with the same size, zeros counters — no reallocation (`std::vector::assign` to the same size).
- Allocation audit of `process()` (L210-425): the only container ops are `tmpProcessBuffer.resize(length)` with `length <= blockSamples+intervalSamples`, which was reserved to exactly that size in `configure()` (L92) — shrinking/regrowing within capacity does not allocate. `stft.analyse/synthesise` in linear 0.6.4 `stft.h` operate on buffers sized in `configure()`. **Caveat (unverified by author statement):** this is my code reading, not a documented real-time-safety guarantee; the README never claims "no allocations in process()". `setFreqMap` stores a `std::function` (L120) — avoid calling it from the audio thread; `setTransposeFactor` resets it to `nullptr` (L114), which is fine.
- `splitComputation`: "introduces one extra interval of output latency, and uses this to spread the computation out more evenly" (README, "Split computation"); otherwise "the library will occasionally do a bunch of computation all at once".
- Silence gate: `process()` sums input energy and, below `noiseFloor = 1e-15` for >= 2 blocks, short-circuits (L240-276, L508). Harmless for guitar; just note denormal/gate behaviour exists.
- Start-up: "At the very start of playback (or after a .reset()), the current processing time is .inputLatency() samples before the first input samples you give it" (README, "Seeking and starting"). For a live effect you just accept the pre-roll; `seek()` is for sample playback.

## 2. Latency

Formulas (header L42-47 + linear `stft.h` 0.6.4 L67-72, https://github.com/Signalsmith-Audio/linear/blob/0.6.4/stft.h):
- `inputLatency() = stft.analysisLatency() = blockSamples - analysisOffset`
- `outputLatency() = stft.synthesisLatency() + splitComputation*intervalSamples = synthesisOffset + ...`
- With symmetric Kaiser window, `analysisOffset = synthesisOffset = blockSamples/2` (stft.h L300-313), so each half is `blockSamples/2`.

Verified values (compiled test, tag 1.4.0 + linear 0.6.4):

| sr | preset | split | block | interval | inputLatency | outputLatency | total |
|---|---|---|---|---|---|---|---|
| 48000 | default | off | 5760 | 1440 | 2880 | 2880 | 5760 (120.0 ms) |
| 48000 | default | on  | 5760 | 1440 | 2880 | 4320 | 7200 (150.0 ms) |
| 48000 | cheaper | off | 4800 | 1920 | 2400 | 2400 | 4800 (100.0 ms) |
| 48000 | cheaper | on (its default) | 4800 | 1920 | 2400 | 4320 | 6720 (140.0 ms) |
| 44100 | default | off | 5292 | 1323 | 2646 | 2646 | 5292 (120.0 ms) |
| 44100 | cheaper | off | 4410 | 1764 | 2205 | 2205 | 4410 (100.0 ms) |

Maintainer confirms the plugin-reporting formula `inputLatency()*(1/playbackRate) + outputLatency()` ("your calculation of latency_frames looks right to me"), issue #13 https://github.com/Signalsmith-Audio/signalsmith-stretch/issues/13 ; at 1:1 playback that is `inputLatency()+outputLatency()`.

Lower latency: `configure(ch, blockSamples, intervalSamples)` accepts arbitrary sizes ("If you want to try out different block sizes for yourself", README). E.g. 2048/512 at 48k -> ~43 ms total. The author gives no quality guidance for smaller blocks; treat as something to tune by ear. (unknown: official minimum recommended block.)

## 3. Pitch and formant control

Header L106-135:
```cpp
void setTransposeFactor(Sample multiplier, Sample tonalityLimit=0);  // tonalityLimit is freq / sampleRate
void setTransposeSemitones(Sample semitones, Sample tonalityLimit=0);
void setFreqMap(std::function<Sample(Sample)> inputToOutput);         // custom monotonic map; not RT-safe to set
void setFormantFactor(Sample multiplier, bool compensatePitch=false);
void setFormantSemitones(Sample semitones, bool compensatePitch=false);
void setFormantBase(Sample baseFreq=0); // "Rough guesstimate of the fundamental frequency ... 0 means attempting to detect the pitch"
```
- Tonality limit: README "You can set a 'tonality limit', which uses a non-linear frequency map to preserve a bit more of the timbre: `stretch.setTransposeSemitones(4, 8000/sampleRate);`". In code frequencies above the limit are shifted additively rather than multiplicatively (`mapFreq`, L850-856).
- Formant compensation: README "Both of those methods both have an optional `compensatePitch` flag. Enabling this adjust for the pitch-shift (or non-linear map) when correcting/shifting formants." Formant preservation while pitch-shifting = `setFormantFactor(1, true)`. In code `processFormants = formantMultiplier != 1 || (formantCompensation && mappedFrequencies)` (L310).
- `setFormantBase`: README "It also needs you to give it a rough estimate of fundamental frequency (relative to Nyquist)" — note the README says "relative to Nyquist" but the example is `200/sampleRate`; the header comment says only "fundamental frequency". Treat units as `Hz/sampleRate` per the example (unknown which is strictly correct; test by ear).
- Quality caveat (author): "The formant correction is not a sharp as monophonic algorithms (such such as PSOLA)." (README, "Formant compensation").
- Changing every block: setters are plain member assignments (L107-131), no allocation, no reconfiguration. Values are read when the next spectral frame is processed (every `intervalSamples`; L300-312, L634-660), so a change is applied at frame granularity and smoothed by the overlap-add windows; there is no explicit parameter interpolation inside the library. README "Automation": "To follow pitch/time automation accurately, you should give it automation values from the current processing time (`.outputLatency()` samples ahead of the output)". No author statement that per-block changes are click-free; my test (pitch modulated +/-5 st every block of 32..2048 samples) ran without errors but audibility of artefacts was **not measured** (unknown).

## 4. CPU, SIMD/FFT backend, dependencies, C++ standard, MSVC, CMake

- Language: "This is a C++11 library" (README first line). Verified compiles with `-std=c++11` and `-std=c++17` (g++ 9.4).
- Header-only: stretch is a single header `signalsmith-stretch.h`; `include/signalsmith-stretch/signalsmith-stretch.h` is a one-line shim `#include "../../signalsmith-stretch.h"`. Dependency: "This uses the Signalsmith Linear library for FFTs and other speedups." (README, "Dependencies and #defines"); it is "Header-only C++11 wrappers" (linear README https://github.com/Signalsmith-Audio/linear/blob/0.6.4/README.md). Stretch includes `"signalsmith-linear/stft.h"` (header L4), so `linear/include` must be on the include path.
- FFT/SIMD backends (linear `CMakeLists.txt` 0.6.4, https://github.com/Signalsmith-Audio/linear/blob/0.6.4/CMakeLists.txt): options `SIGNALSMITH_USE_ACCELERATE` (ON on Apple), `SIGNALSMITH_USE_IPP`, `SIGNALSMITH_USE_PFFFT`, `SIGNALSMITH_USE_PFFFT_DOUBLE`, `SIGNALSMITH_USE_CMSISDSP`, `SIGNALSMITH_USE_XSIMD` (+ `_DISPATCH` for multi-arch runtime dispatch, which builds static libs per arch — the only non-header-only mode). With none set (Windows default) it uses linear's own built-in C++ FFT (`Pow2FFT`/`SplitFFT`/`RealFFT` in `fft.h`). Optional faster FFTs on Windows: IPP, PFFFT (you link it yourself), or xsimd.
- MSVC: README "This has mostly been tested with AppleClang (Mac), and MSVC (Windows)." linear's CMake adds `/bigobj` for MSVC ("MSVC needs an extra flag to handle this many templates"); `linear.h` has an `_MSC_VER` workaround for `is_trivially_copyable`. A narrowing-conversion MSVC error (C2397) was fixed in PR #17 (merged 2025-05, https://github.com/Signalsmith-Audio/signalsmith-stretch/pull/17) — use >= 1.4.0. Issue #6 ("Problems Compiling with MSVC 14") closed without a documented root cause. MSVC 2019 specifically: not stated anywhere (unknown); C++11-level code, so expected fine.
- Fast-math: "Enabling -ffast-math (or equivalent) is fine, unless you're using Apple Clang 16.0.0" (README). `/fp:fast` on MSVC therefore OK per author.
- CPU: author gives no numbers; "The algorithm has a lot of number-crunching, so Debug builds are much slower (up to 10x)" (README, "Compiling"). Community datapoint: ~90 ms to shift 1 s mono 44.1k by +12 st on M1 (issue #1, https://github.com/Signalsmith-Audio/signalsmith-stretch/issues/1, not maintainer). My run: stereo 48k, `presetDefault`, built-in FFT, g++ -O2, WSL2: ~1.9 % of real time (i.e. ~50x faster than real time) — machine-specific, indicative only. Expect bursts every 1440 samples unless `splitComputation=true` (+30 ms latency).
- CMake (stretch `CMakeLists.txt`, https://github.com/Signalsmith-Audio/signalsmith-stretch/blob/main/CMakeLists.txt): `cmake_minimum_required(VERSION 3.24)`; defines INTERFACE target `signalsmith-stretch` with include dir `include/`; if no `signalsmith-linear` target exists it `FetchContent`s linear at `GIT_TAG 0.6.4`. Usage: `add_subdirectory(signalsmith-stretch)` then `target_link_libraries(plugin PRIVATE signalsmith-stretch)`, include as `#include "signalsmith-stretch/signalsmith-stretch.h"`. Offline/vendored alternative: add both repos as submodules/copies, define `signalsmith-linear` target first (or just add both include dirs) — no sources to compile. Note the submodule `cmd/util` (`.gitmodules`) is only for the command-line example; not needed.

## 5. Version and license

- Tags: 1.0.0, 1.1.0, 1.2.0, 1.3.0 (2025-04-18), **1.4.0** (commit a670068, 2026-09-25, "Bump Linear version (0.6.4 for bugfixes) and add block/overlap args to cmd/") — https://github.com/Signalsmith-Audio/signalsmith-stretch/tags. No GitHub Releases are published (releases API empty). Quirk: the header's `static constexpr size_t version[3] = {1, 3, 2}` is unchanged at tag 1.4.0 (header L36) — do not rely on it.
- License: **MIT License**, "Copyright (c) 2022 Geraint Luff / Signalsmith Audio Ltd." — https://github.com/Signalsmith-Audio/signalsmith-stretch/blob/main/LICENSE.txt ; README: "Released under the MIT License - get in touch if you need anything else." signalsmith-linear is also MIT (`LICENSE.txt` in that repo). Yes, it is MIT.
- Support policy: `SUPPORT.txt` commits support until 2030-01-01 (https://github.com/Signalsmith-Audio/signalsmith-stretch/blob/main/SUPPORT.txt). Maintainer notes GitHub issues are checked infrequently; Discord/email preferred (issue #5).

## 6. Known limitations (guitar / transients / large shifts)

- Range: "It can handle a wide-range of pitch-shifts (multiple octaves) but time-stretching sounds best for more modest changes (between 0.75x and 1.5x)." (README intro). For time factors beyond `maxCleanStretch = 2` the code randomises per-bin phases (header L509, L639-640) — irrelevant for pure pitch shift at 1:1.
- Transients: no transient detection/preservation is documented in README or header (grep for "transient" finds nothing); this is a plain phase-vocoder with peak tracking, so expect typical smearing of guitar attacks at 120 ms blocks. The only transient-related mention is `seek()`'s `playbackRate` hint "helps Stretch figure out what to do with transients" (issue #5 reply). Unknown: objective transient quality.
- Open accuracy issues (filed 2026-09-27 by a user with measurements, open, not yet acknowledged by maintainer): #32 large shifts off-pitch (+16 c at -24 st, +7.9 c at -12 st on a sine) https://github.com/Signalsmith-Audio/signalsmith-stretch/issues/32 ; #31 partials sharp by up to +9.7 c for a +100 c shift https://github.com/Signalsmith-Audio/signalsmith-stretch/issues/31 ; #33 ±1.2 c drift when input hop deviates by ±1 sample https://github.com/Signalsmith-Audio/signalsmith-stretch/issues/33 ; #34 formant compensation mis-levels harmonics by up to ±7 dB https://github.com/Signalsmith-Audio/signalsmith-stretch/issues/34 . These are user reports, not confirmed by the author.
- Formants: polyphonic-style envelope, "not as sharp as monophonic algorithms (such as PSOLA)" (README); needs `setFormantBase` hint (guitar ~ 82-330 Hz fundamentals; a single hint is a compromise).
- Echo/pre-roll: first `inputLatency()` samples of output are the zero-filled pre-roll ("yes it's filled with 0s initially, and also after a .reset() call", issue #5 reply).
- Multi-channel: processes channels jointly with shared peak/energy decisions (L725-735), which is what you want for stereo guitar; channel count fixed at `configure()` time.

## Verification run

Built `/tmp/.../test/lat.cpp` against the 1.4.0 and linear 0.6.4 checkouts with `g++ -std=c++11|c++17 -O2 -I stretch -I linear/include`. Both standards compile warning-free with `-Wall`; latency table above is its output; 2000 `process()` calls with cycling sizes {32,64,128,256,512,1024,2048,37,1000}, in==out, pitch modulated each call, ran clean.

## Proposed wrapper mapping

Target interface: `prepare(sampleRate, maxBlock); setShiftSemitones(float); setFormant(bool); process(const float* const* in, float* const* out, int n); int latencySamples();`

```cpp
#include "signalsmith-stretch/signalsmith-stretch.h"

class StretchShifter {
    signalsmith::stretch::SignalsmithStretch<float> st;
    float semis = 0; bool formant = false; float sr = 48000;
    void apply() {
        st.setTransposeSemitones(semis, 8000.0f/sr);   // README tonality-limit example; drop 2nd arg for pure multiplicative map
        st.setFormantFactor(1.0f, formant);             // keep formants = factor 1 + compensatePitch
    }
public:
    void prepare(double sampleRate, int /*maxBlock*/) {   // maxBlock unused: library has no max block (README)
        sr = (float)sampleRate;
        st.presetDefault(2, sr, /*splitComputation*/ false); // 120 ms; or st.configure(2, 2048, 512) for ~43 ms, tune by ear
        st.setFormantBase(110.0f/sr);                         // rough guitar fundamental (README units: Hz/sampleRate)
        st.reset();
        apply();
    }
    void setShiftSemitones(float s) { semis = s; apply(); }   // plain member writes, safe to call per block from audio thread
    void setFormant(bool on)        { formant = on; apply(); }
    void process(const float* const* in, float* const* out, int n) {
        st.process(in, n, out, n);          // in != out buffers required; equal n => pure pitch shift; any n (32..2048 verified)
    }
    int latencySamples() const { return st.inputLatency() + st.outputLatency(); } // 5760 @48k default (issue #13 formula at 1:1)
    void reset() { st.reset(); }            // on transport jump / bypass toggle; no allocation
};
```

Notes for the wrapper:
- Call `prepare()` off the audio thread (it allocates in `configure()`); everything else is allocation-free by code inspection.
- `const float* const*` works directly because `process` is templated on anything supporting `buf[c][i]` (README).
- Mono: `presetDefault(1, ...)` and pass 1-channel arrays; channel count is fixed per `configure()`.
- If `splitComputation=true` is chosen to flatten CPU spikes at 32-sample host blocks, `latencySamples()` already includes the extra interval (header L45-47).
- Report `latencySamples()` to the host (VST3 `getLatencySamples`) after `prepare()`.
