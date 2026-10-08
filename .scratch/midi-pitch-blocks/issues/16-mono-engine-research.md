# Mono pitch-tracking engine: candidates

Type: research
Status: claimed (session 2026-10-08)
Blocked by: 

## Question

Which GPL-compatible, real-time-capable, MSVC-buildable libraries give a monophonic pitch-tracked shifter (PSOLA/TD-PSOLA, WSOLA+tracker, etc.) for guitar, so ShiftKey can offer a mono/poly switch without writing its own algorithm? Per candidate: license, maturity, latency, API fit with `PitchShifter` (setShiftSemitones per 32-sample chunk), formant handling, tracking robustness on guitar (low E ~82 Hz), build effort. Recommend one. Findings → `research/mono-engine.md`.
