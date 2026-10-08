# Mono pitch-tracking engine: candidates

Type: research
Status: resolved (2026-10-08)
Blocked by: 

## Question

Which GPL-compatible, real-time-capable, MSVC-buildable libraries give a monophonic pitch-tracked shifter (PSOLA/TD-PSOLA, WSOLA+tracker, etc.) for guitar, so ShiftKey can offer a mono/poly switch without writing its own algorithm? Per candidate: license, maturity, latency, API fit with `PitchShifter` (setShiftSemitones per 32-sample chunk), formant handling, tracking robustness on guitar (low E ~82 Hz), build effort. Recommend one. Findings → `research/mono-engine.md`.

## Answer

Two passes: `research/mono-engine.md`, `research/mono-engine-2.md`. No maintained drop-in TD-PSOLA lib exists. Candidates for listen prototype: (1) x42 fat1 Retuner (zita-at1, GPLv2+) vendored, FFTW → juce::dsp::FFT, MSVC defines, 64-sample update, ~10-line range patch (multi-period jumps, bigger buffer, ratio recomputed per fragment); (2) Lent 1989 pitch-synchronous method transcribed from SuperCollider PitchShiftPA (GPL-3.0) + Helmholtz tracker (BSD-3, ChucK chugins), real formant ratio. User accepts (2) bending "no own algorithm". **UX decision:** mono engines join the existing `engine` dropdown; no separate mono/poly switch. Range handling decided after listening ([Mono engine listen prototype](18-mono-engine-prototype.md)).
