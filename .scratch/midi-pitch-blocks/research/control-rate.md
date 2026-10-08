# Control rate and render-quality toggle

Ticket: `issues/14-control-rate-research.md`. Researched 2026-10-08 from submodule source (Signalsmith Stretch `1.4.0`, Rubber Band `v4.0.0`, JUCE in `external/JUCE`), plus web sources for host/prior-art behaviour. Paths are relative to the repo root. Claims marked **(inference)** come from reading the code and have not been measured.

## 1. Signalsmith Stretch: when does a pitch change take effect?

- `setTransposeFactor`/`setTransposeSemitones` only write members (`freqMultiplier`, `freqTonalityLimit`; `external/signalsmith-stretch/signalsmith-stretch.h:107-118`). There is no queue, no ramp and no interpolation.
- `process()` loops over every output sample. A new spectral frame starts when `samplesSinceLast >= defaultInterval()` (`:286`). With `splitComputation=false`, which is our setting, the whole frame (analyse, then `processSpectrum`, then synthesise) runs **inside that one sample** (`:321`, `processToStep = newBlock ? steps : 0`). `freqMultiplier` is read during that frame in `mapFreq`/`updateOutputMap` (`:300`, `:852-855`).
- **Stepped, once per interval.** The value in effect when a frame fires is used for the whole frame. Any change to the value inside an interval is lost except the last one. The audible transition is smoothed only by the overlap-add of the Kaiser windows, so a step is smeared across about one block length.
- **Placement in time:** the README says changes are "centred" on the *processing time*, which is `inputLatency()` behind the newest input sample: "give it automation values from the current processing time (`.outputLatency()` samples ahead of the output)" (`README.md:91,101`). If the curve is evaluated at the input sample time, the pitch change lands on audio that is **`inputLatency()` samples older**, so it is heard early by that amount: 60 ms for Default, 20 ms for LowLat.
- **Small `process()` chunks cost little.** The per-call overhead is one energy sum over the chunk (`:231-237`) and one `copyInput` (`:420`), both O(n). The FFT work is the same whatever the chunk size. The CPU spike lands in whichever chunk contains the frame boundary, whether chunks are 32 or 2048 samples. The silence detector accumulates across calls (`:240-264`), so small chunks do not change its behaviour. The DSP result does not depend on chunking, except that the frame boundary sees the transpose value set before that chunk. The earlier test with cycling chunk sizes 32 to 2048 ran clean (`research/signalsmith-stretch.md`, "Verification run").

| Config | sr | block (= total latency) | interval = pitch time resolution | inputLatency (control offset) |
|---|---|---|---|---|
| Default `presetDefault` (0.12/0.03 s) | 44.1k | 5292 | **1323 (30 ms)** | ~2646 (60 ms) |
| | 48k | 5760 | **1440 (30 ms)** | 2880 (60 ms) |
| LowLat `configure(2, sr*.04, sr*.01)` | 44.1k | 1764 | **441 (10 ms)** | ~882 (20 ms) |
| | 48k | 1920 | **480 (10 ms)** | ~960 (20 ms) |

The total latency depends only on the block size. The interval does not enter it: `inputLatency = analysisLatency`, `outputLatency = synthesisLatency (+interval if split)` (`:41-46`), which matches the measured 2880+2880 at 48k. This is what makes a constant-latency "High" mode possible (section 4).

Fastest curve motion each engine can follow is about 1/(2·interval): roughly 17 Hz for Default and 50 Hz for LowLat. Faster wiggles (for example fast vibrato) alias or step.

## 2. Rubber Band LiveShifter: when does setPitchScale take effect?

- `setPitchScale` only stores `m_pitchScale` (`external/rubberband/src/finer/R3LiveShifter.cpp:173-183`). It is read once per `shift()` call through `getInRatio()`/`getOutRatio()` (`R3LiveShifter.h:390-404`; used at `.cpp:353`, `:410`, `:598`). The block size is fixed at **512 frames** (`.cpp:321-325`), which is 11.6 ms at 44.1k and 10.7 ms at 48k.
- **Stepped, once per 512-frame shift.** The resamplers are created with `SuddenRatioChange` (`.cpp:212`), so the ratio jumps rather than ramps. The internal hops (in ≤512, out ≤640 frames at 44.1/48k, `R3LiveShifter.h:101-104`) are derived from buffer fill (`.cpp:477-500`), so a ratio change is absorbed without breaking timing.
- **Asymmetry (inference):** for scale > 1 the shifter resamples on the **input** side; for scale < 1 it resamples on the **output** side (`R3LiveShifter.h:390-404`).
  - Up-shifts change pitch on newly arriving audio, so the change is roughly aligned with the input.
  - Down-shifts re-pitch audio that is already inside the shifter, so the change is heard early by up to about the full ~2048-frame latency.
  - When the shift crosses 1.0, it switches between the two paths. The stretcher's `OptionPitchHighConsistency` exists to smooth exactly that crossing, but LiveShifter has no such option.
  - This needs a step-response measurement.
- `getStartDelay()` depends on the current scale: `± 512·(scale−1)` (`.cpp:273-290`). The reported latency must be taken at scale 1.0 and then left alone. The current code reports `bs + getStartDelay()` after `reset()` at the stored scale (`src/PitchShifter.h:66-71`), which is fine as long as `prepare` runs at 0 st.
- Our wrapper calls `setPitchScale` once at the top of `process(n)` (`src/PitchShifter.h:76`). The internal `shift()` therefore uses the value from the call in which its 512th input sample arrives. If the processor sub-chunks (section 3), that error shrinks to the chunk size.

**Other Rubber Band modes:**

| Option | Usable in a plugin? | Latency | Notes |
|---|---|---|---|
| `RubberBandStretcher` `OptionProcessOffline` | **No** | n/a | Needs `study()` over the whole input before `process()`. A host offline render still streams blocks, so the plugin never has the whole file. |
| Stretcher RT + `OptionEngineFiner` (R3), standard window | Yes | start delay 2048 + pad 2048 (`research/rubber-band-r3.md` §2), plus our own FIFO | Multi-window (4096/2048/1024), "full multi-resolution". Likely better quality than LiveShifter's single 2048 window. `OptionPitchHighConsistency` handles crossing 1.0. More CPU. |
| Stretcher R3 RT `OptionWindowShort` | Yes | 1280 + pad | Single window. Roughly the same quality class as LiveShifter. |
| LiveShifter `OptionWindowMedium` | Yes | ~2560+ | Adds readahead. A small quality gain for +512 frames. |

## 3. Control-rate scheme

Engine granularity (Signalsmith: 441 to 1440 samples; Rubber Band: 512) is one to two orders of magnitude coarser than any sensible control step. **Per-sample evaluation is pointless.** Neither engine reads the value per sample, and `process(…, 1)` would add per-call overhead for no gain.

| Engine | Engine latches value every | N where gains stop | Timing error at N=32 |
|---|---|---|---|
| Signalsmith Default | 1323/1440 smp | ~64 to 128 | <2.5 % of an interval |
| Signalsmith LowLat | 441/480 smp | ~32 to 64 | ~7 % of an interval |
| Rubber Band LiveShifter | 512 smp (per `shift`) | ~32 to 64 | ~6 % of a block |

**Scheme:**
1. Split `processBlock` at MIDI event offsets, as already planned for ticket 11.
2. Within each segment, sub-chunk to **N = 32** samples, one value shared by all engines. For each chunk, evaluate `Base + Amount·curve(t)`, call `setShiftSemitones`, then call `process(chunk)`.
   - This costs one `pow` and one curve lookup per 32 samples, which is negligible.
   - It bounds the "which value did the frame see" error to under 1 ms.
   - It also makes host block size irrelevant: render blocks of 1024+ samples would otherwise give 20+ ms errors.
3. **More important than N: the control offset.** Evaluate the curve at `t − controlDelay(engine)` so the pitch change lands on the intended audio.
   - Signalsmith: `controlDelay = inputLatency()`, per its README.
   - Rubber Band: no documented value, and the up/down asymmetry above complicates it. Start at 0 for up-shifts and measure.
   - Shifting the Block clock by this offset is the simplest form: the Block simply starts `controlDelay` samples late.
4. Optional, for Rubber Band only: call `setPitchScale` immediately before each internal `shift()`, using the value for the centre of that 512 block. This is only worth doing if measurement shows chunking is not enough.

**Verification to add (one harness):** feed a sine, step the shift by +12 and then −12 at a known sample, and find the output sample where the frequency changes, for each engine and direction. That gives `controlDelay` per engine and confirms the Rubber Band asymmetry.

## 4. "Normal / High" render-quality toggle

**What High could change:**

| Lever | Latency effect | Benefit | Cost |
|---|---|---|---|
| Finer control rate | none | **none**: already far finer than the engines (§3) | — |
| Signalsmith: same block, **half the interval** (8× overlap) | **none** (latency = block) | Pitch time resolution 30→15 ms (Default) or 10→5 ms (LowLat). Probably smoother steps and transients (unmeasured; the author chose 4× overlap). | About 2× CPU. Needs `configure()`, which allocates, so it must happen in `prepareToPlay`. |
| Signalsmith: larger block | **changes latency** | Better frequency resolution | Breaks plugin delay compensation (PDC), see below |
| Rubber Band: LiveShifter → Stretcher R3 RT standard window | different (needs padding to match) | Multi-window quality, smooth crossing of 1.0 | More CPU, a second code path, padding logic |

**Latency must be identical in both modes.**
- The VST3 spec requires the host to call `setupProcessing` when it switches between `kRealtime` and `kOffline`. JUCE sets `isNonRealtime()` there, before `setActive`/`prepareToPlay` (`external/JUCE/modules/juce_audio_plugin_client/juce_audio_plugin_client_VST3.cpp:3466-3468`), and again on every `process()` call (`:3715`).
- If the latency changes at render time, the host has to re-run PDC mid-render. Hosts are inconsistent about this, and getting it wrong gives a misaligned render: rendered audio that does not match what was heard.
- The only safe options are a High mode that keeps latency constant, or padding both modes to the larger latency, which defeats the LowLat engine.

**Detecting offline render is unreliable:**
- REAPER reportedly signals offline state to plugins only when a non-default preference is enabled.
- Ableton Live and Studio One have reported VST3 cases where `isNonRealtime()` is false during render or in `prepareToPlay`.
- Some hosts set `processMode` only in the process data, which would force a reconfigure on the audio thread. That is not allowed, since `configure()` allocates.
- Sources: [JUCE forum: Ableton VST3 isNonRealtime not set](https://forum.juce.com/t/ableton-vst3-isnonrealtime-not-set/46912), [Studio One isNonRealtime false in prepareToPlay](https://forum.juce.com/t/studio-one-isnonrealtime-always-false-in-preparetoplay/24730), [Trouble with isNonRealtime for offline render](https://forum.juce.com/t/trouble-with-isnonrealtime-for-offline-render/18564), [VST3 ProcessModes (SDK mirror)](https://dplug.dpldocs.dlang.org/dplug.vst3.ivstaudioprocessor.ProcessModes.html).

**Prior art:**
- u-he Diva has an "offline accuracy: same / best" setting and notes that it needs a host that informs plugins of offline rendering.
- TBProAudio, Voxengo, Kazrog and oeksound Soothe 2 raise oversampling on offline render; Soothe 2 has a separate realtime/offline oversampling choice.
- All of these change things that do not alter latency, or that keep reported latency fixed. None of the cited sources describe a latency change at render time.
- Sources: [KVR: DAWs and offline oversampling](https://www.kvraudio.com/forum/viewtopic.php?p=8540961), [Ableton forum: VST3 & rendering, no offline oversampling?](https://forum.ableton.com/viewtopic.php?p=1801980), [FabFilter forum request citing Soothe 2](https://prod.fabfilter.com/forum/add-comment/7311), [Diva manual copy](https://ms.bestservice.com/download_files.php/8331/en).

## Recommendation

1. **Control rate:** split `processBlock` at MIDI event offsets, then sub-chunk at a fixed **N = 32** samples for all engines. Set the shift before each chunk's `process()`. Do not evaluate per sample: the engines latch the value only every 441 to 1440 samples (Signalsmith) or 512 (Rubber Band), so per-sample adds nothing. Raising N to 64 is also fine; above about 128 samples the error starts to show on LowLat and Rubber Band.
2. **Control offset (the real alignment issue):** delay each engine's control clock by its analysis lag. For Signalsmith use `inputLatency()` (60 ms Default, 20 ms LowLat; documented in the README). For Rubber Band, measure it. Add one sine step-response harness to determine the offsets and confirm Rubber Band's up/down asymmetry. Fold this into ticket 11.
3. **No Normal/High toggle in v1.**
   - Raising the control rate buys nothing.
   - Larger windows change latency, which risks misaligned renders through PDC.
   - Offline detection is unreliable in REAPER by default.
   - Rubber Band's offline mode cannot work in a streaming plugin.
4. **If it is wanted later, the simplest correct form** is a manual Quality param (Normal/High), optionally auto-promoted when `isNonRealtime()` is true at `prepareToPlay`. It would halve Signalsmith's `intervalSamples` at the same block size: latency unchanged, about 2× CPU, finer pitch timing. Apply it only in `prepareToPlay`.
   - Rubber Band "High" (Stretcher R3 RT multi-window plus `OptionPitchHighConsistency`) is a separate engine decision, not a render toggle. Weigh it as a possible replacement for LiveShifter after listening tests.
