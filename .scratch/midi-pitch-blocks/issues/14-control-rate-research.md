# Control rate and render-quality toggle

Type: research
Status: resolved (2026-10-08)
Blocked by: 

## Question

How often should the Active Block's pitch curve be evaluated and pushed to each engine (Signalsmith Stretch 1.4.0, Signalsmith LowLat config, Rubber Band LiveShifter v4.0.0), and does a "Normal / High" quality toggle (live vs offline render, cf. JUCE `isNonRealtime()`) buy anything — finer control rate, bigger engine windows, Rubber Band R3 offline/RealTime stretcher instead of LiveShifter? Findings → `research/control-rate.md`.

## Answer

See `research/control-rate.md`. Engines step, no interpolation: Signalsmith reads transpose once per interval (30 ms Default / 10 ms LowLat), RB LiveShifter once per 512-frame shift (~11 ms). Sub-chunking N=32 is cheap; per-sample pointless. Pitch changes land early: Signalsmith by `inputLatency()` (60/20 ms), RB likely asymmetric (down-shifts up to ~2048 frames early, unmeasured). No Normal/High toggle worth it in v1 (REAPER doesn't reliably flag offline render; window changes alter latency; RB offline needs whole input). RB `getStartDelay` varies with scale → report latency at 0 st.
