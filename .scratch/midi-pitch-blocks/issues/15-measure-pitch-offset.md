# Measure engine pitch-change offset

Type: task (AFK)
Status: resolved (2026-10-08)
Blocked by: 

## Question

Offline sine step-response harness: feed a steady sine through each engine (Signalsmith Default, Signalsmith LowLat, Rubber Band LiveShifter) at 48k, step shift 0 → +12 and 0 → −12 (and back) at a known input sample, chunked at 32 samples. Detect when output frequency changes, minus reported latency → offset (samples, signed) per engine × direction. Facts feed the Block clock delay constants (ticket 11).

## Answer

Harness: `tools/pitch_offset.cpp` (CMake target `pitch_offset`). Sine 220 Hz at 48 kHz, mono duplicated to 2 ch. The engines are created through `src/PitchShifter.h` exactly as in PluginProcessor, with `prepare` at 0 st. Blocks are 32 samples, with `setShiftSemitones` called before each one. Each run settles for 2 s and then steps at input sample 96000 + phase, using 24 phases (0..1380 in steps of 60) that cover one full SS Default interval.

How the change time is found: take a 1024-sample Hann-windowed DFT at the old and new frequencies, every 8 samples. The change time is where the new frequency's share of the amplitude, new/(old+new), crosses 50%. Transition width is the distance from the 10% crossing to the 90% crossing.

Offset = t50 − step − `latencySamples()`. **Negative = lands early.** The min/max spread comes from the engine latching the value once per interval or block.

| Engine (reported latency) | Direction | Mean (smp) | Min | Max | Mean (ms) | Width (smp) |
|---|---|---|---|---|---|---|
| SS Default (5760) | 0→+12 | −2912 | −3602 | −2222 | −60.7 | 1847 |
| | 0→−12 | −2919 | −3610 | −2228 | −60.8 | 1938 |
| | +12→0 | −2923 | −3613 | −2234 | −60.9 | 1838 |
| | −12→0 | −2907 | −3595 | −2219 | −60.6 | 1946 |
| SS LowLat (1920) | 0→+12 | −988 | −1198 | −778 | −20.6 | 741 |
| | 0→−12 | −995 | −1206 | −784 | −20.7 | 772 |
| | +12→0 | −1009 | −1220 | −799 | −21.0 | 726 |
| | −12→0 | −1000 | −1212 | −789 | −20.8 | 812 |
| RB Live (2624) | 0→+12 | +575 | +331 | +815 | +12.0 | 757 |
| | 0→−12 | −2332 | −2575 | −2094 | −48.6 | 495 |
| | +12→0 | −161 | −485 | +207 | −3.4 | 496 |
| | −12→0 | −2334 | −2576 | −2092 | −48.6 | 500 |

Findings:
- **Signalsmith:** the change lands early by `inputLatency()` (2880 / 960), within about 50 samples. Direction makes no difference. The ±interval/2 jitter (±720 / ±240) comes from latching once per interval.
- **Rubber Band:** the asymmetry is confirmed. It is a property of the scale<1 region (output-side resampler), not of the direction of the step. Any step into or out of scale<1 lands about 2333 samples (49 ms) early. Steps that stay within scale≥1 land −3 to +12 ms, with about ±250 of jitter from the 512 block.
- **Rubber Band engine error:** RB logs `R3LiveShifter::shift: ERROR: internal error: insufficient data at output (512, 511)` once on every 0→−12 step, i.e. when crossing into scale<1. A sample may be dropped or glitched there. Not investigated.
- **Wrapper bug (not fixed):** the RB wrapper latches scale once per `process()` call (known issue). Feeding 32-sample chunks bounds the error.

Recommended Block clock delay: **SS Default 2880 smp, SS LowLat 960 smp (= `inputLatency()`). RB Live: per side. Use ≈2330 smp when the old or new shift is below 0 st (scale<1). Otherwise use 0, which accepts landing up to about 12 ms late.**

Rerun (from WSL, after `cmd.exe /c build.bat Release`):

```
cmd.exe /c "cd /d D:\repos\Cpp\ShiftKey && build\Release\pitch_offset.exe"
```

**Decision (user, 2026-10-08):** constants SS Default 2880, SS LowLat 960, RB Live 0 (single value; downward/below-0 changes land ~49 ms early, accepted). RB `insufficient data at output` log on crossing below 0 st: check by ear in implementation listen. User plans own engine later (separate effort, out of scope here).
