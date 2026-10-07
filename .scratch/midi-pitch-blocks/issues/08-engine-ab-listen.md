# Engine A/B: Signalsmith vs Rubber Band on guitar, by ear

Type: prototype
Status: resolved
Blocked by: 01, 02, 07

## Question

HITL prototype. Both engines behind the PitchShifter interface, switchable by a parameter. Test in REAPER on clean and distorted guitar: static ±12/±7/-5 st, a 1 s linear glide up, an instant jump, chords vs single notes, formant on/off. Compare artifacts, latency, CPU. Decide: which engine ships as default in v1, and whether the second stays as an option or is dropped.

## Progress (2026-10-07)

- Submodules added: `external/signalsmith-stretch` 1.4.0, `external/signalsmith-linear` 0.6.4, `external/rubberband` v4.0.0 (single-file build as static lib `rubberband`, defines `NOMINMAX _USE_MATH_DEFINES`).
- `src/PitchShifter.h`: interface + `StretchShifter(lowLatency)` + `RubberBandShifter` (LiveShifter, 512-frame FIFO, ring primed with one block).
- Params replace hello-gain: `engine` choice {Signalsmith (120 ms), Signalsmith LowLat (~40 ms, `configure(2, sr*0.04, sr*0.01)`), Rubber Band (~53 ms)}, `pitch` -24..24 st (0.01), `formant` bool. Latency reported per engine via `setLatencySamples`, re-sent on engine switch (engine reset on switch).
- UI: select / slider (dblclick = 0 st) / checkbox wired through WebComboBox/Slider/ToggleButton relays.
- Mono layout accepted (ch0 duplicated into engine). No Mix yet: dry would need latency-aligned delay line; deferred to v1 controls ticket.
- Release build OK, pluginval strictness 10 SUCCESS on `build/Release/.../ShiftKey.vst3`. Install copy failed once: REAPER was running and held the DLL (`Permission denied` in copyDir.cmake) — close REAPER before `build.bat`.

### Listening checklist (HITL)

Clean and distorted guitar, each engine, formant off then on:
1. Static +12 / +7 / -5 / -12 st, single notes and chords.
2. Automate `pitch` 0 -> +12 over 1 s (REAPER envelope, linear).
3. Instant jump 0 -> +7 (square envelope point).
4. Note latency shown by REAPER in FX window title and CPU in Performance Meter.
Record per engine: artifacts (phasiness, smearing, transient blur), chord stability, glide smoothness, step-change behaviour, latency feel, CPU.

## Answer

User listened in REAPER (2026-10-07): "all engines sound average", no clear winner. Decision: leave as is — all three engine modes stay switchable via the `engine` parameter, default remains Signalsmith (choice 0). No engine dropped. Revisit once Blocks drive pitch (ticket 11): glide/jump artifacts and latency feel are what will separate them, and a Mix control with latency-aligned dry is still missing.

Prototype artefact = the real code in `src/PitchShifter.h` + processor; nothing to throw away. Ticket 11 unblocked.
