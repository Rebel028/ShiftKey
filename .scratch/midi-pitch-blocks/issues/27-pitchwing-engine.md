# Pitchwing engine as 7th engine choice

Type: task (AFK, build)
Status: resolved (2026-10-09)
Blocked by: 

## Question

Add the sibling Pitchwing `LiveEngine` (`D:\repos\Cpp\Pitchwing`, user's own project) as engine 7 "Pitchwing", per `Pitchwing/docs/shiftkey-integration.md`. Source subdirectory, not vcpkg (no commits/license yet). Clock delay provisional 0 (Pitchwing `docs/live-validation.md`); measure with `pitch_offset`. Pitchwing itself not modified.

## Answer

Built. Engine index 6 "Pitchwing", Pitchwing untouched.

**Files changed:**
- `CMakeLists.txt`: `PITCHWING_DIR` cache path (default `../Pitchwing`), `add_subdirectory`, links `pitchwing::pitchwing` to ShiftKey and pitch_offset. Pitchwing's tools/tests default off as a subdirectory.
- `src/PitchShifter.h`: `PitchwingShifter`, simplified from the doc's adapter: no status member, no null checks (same as other engines: prepare first). Keeps finite check on pitch (rejected keeps previous target), pitch survives prepare, output silenced on non-Ok process. Formant/quality no-ops.
- `src/PluginProcessor.{h,cpp}`: `engines[7]`, choice "Pitchwing", `clockDelay48k` 7th entry 0. Everything else sized by `std::size(engines)` / range-for.
- `ui/src/bridge.js`: dev-mode engine info 0..6 + name. No other engine list in `ui/`.
- `README.md`: engine list + credit. `tools/pitch_offset.cpp`: Pitchwing added.

**Latency @48k:** 479 samples (9.98 ms), as Pitchwing documents.

**pitch_offset (48k, 220 Hz, 24 phases), offset = t50 - step - latency:**

| Step | mean | min | max | width |
|---|---:|---:|---:|---:|
| 0→+12 | +13.1 | −1.9 | +27.5 | 489.6 |
| 0→−12 | +15.1 | −1.5 | +30.9 | 490.2 |
| +12→0 | +76.4 | −1.3 | +229.2 | 497.7 |
| −12→0 | +94.7 | −3.2 | +273.4 | 599.6 |

Never meaningfully early, so `clockDelay48k = 0` holds (the delay can only make a shift later). Returns to unity land up to ~5.7 ms late, as Pitchwing's live-validation notes. Other engines' numbers are unchanged.

**Automation mapping:** saved state is fine. APVTS `copyState()` stores the denormalised choice index, so old projects reload the same engine. Host automation lanes and normalised values do shift: 6 choices → 7 changes the index-to-normalised mapping (old 1.0 was PSOLA, now it is Pitchwing; mid values round differently).

**Checks:** Release build OK, no warnings from Pitchwing (/W4) or ShiftKey. midi_check and layout_check pass. pluginval strictness 10 (`--skip-gui-tests`): SUCCESS.

**Superseded in part by [ticket 28](28-pitchwing-optional-rebrand.md) (2026-10-10):** Pitchwing is now optional and listed first (index 0, default); the engine is saved by name. The "saved state is fine" note above no longer holds for the raw index: a project saved by the 7-engine build of this ticket stored Pitchwing as index 6. Ticket 28's load migration maps projects without a saved engine name through this ticket's 7-entry list, so they still reload the same engine.
