# Pitchwing optional default engine; rebrand to Rebel028

Type: task (AFK, build)
Status: resolved (2026-10-10)
Blocked by: 

## Question

Ticket 27 made `../Pitchwing` a hard dependency. Someone cloning ShiftKey without it must still configure and build. User decisions: Pitchwing optional (auto-detect, can force off), default engine when present, saved projects compatible between builds with and without it; vendor rebrand to Rebel028.

## Answer

**CMake:** `option(SHIFTKEY_PITCHWING ON)` + `PITCHWING_DIR` cache path (default `../Pitchwing`). If the option is on and `${PITCHWING_DIR}/CMakeLists.txt` exists: `add_subdirectory`, link `pitchwing::pitchwing` and define `SHIFTKEY_HAVE_PITCHWING=1` on ShiftKey and pitch_offset (midi_check inherits ShiftKey's definitions). Status line: `Pitchwing: <dir>` or `Pitchwing: not found at <dir>, engine disabled` (same line when forced off).

**Engine list (index order):** with Pitchwing: Pitchwing, Signalsmith, Signalsmith LowLat, Rubber Band, Mono fat1, Mono fat1 Fast, Mono PSOLA. Without: the last 6. Default = index 0 (Pitchwing, else Signalsmith). One `engineNames[]` in `PluginProcessor.h` sizes `engines[]`, feeds the APVTS choice, and `clockDelay48k[]` is static_asserted to match. pitch_offset keeps Pitchwing last (own harness order, not saved anywhere).

**Compat (name-keyed):** `getStateInformation` also stores `engineName`. `setStateInformation` looks the name up in the current list and rewrites the engine param value before `replaceState`; unknown name (Pitchwing project in a build without it) falls back to index 0. Projects without `engineName` (HEAD 6-engine build and ticket 27's 7-engine build) are mapped through the legacy list `Signalsmith … Mono PSOLA, Pitchwing`, so they reload the same engine. Host automation lanes on Engine still use normalised values and shift between the two list lengths; not migrated.

**Rebrand:** `COMPANY_NAME "Rebel028"`, `PLUGIN_MANUFACTURER_CODE Rb28` (PLUGIN_CODE `Shky` unchanged). The VST3 class ID changes, so existing REAPER sessions show ShiftKey as missing once and need it re-inserted (user accepted).

**bridge.js:** dev-mode mock engine list = the with-Pitchwing order (Pitchwing first). The real list comes from the plugin.

**Checks:** Release (with Pitchwing) build OK, no ShiftKey warnings; one MSVC C4723 (possible divide by 0, `<complex>`) from Pitchwing's `LiveEngine.cpp`, not ShiftKey code. layout_check pass. midi_check pass: it now selects Signalsmith explicitly (its delays assume it), checks the engine survives the state round-trip by name, and checks a legacy state (no `engineName`, value 0) loads Signalsmith. pluginval strictness 10 `--skip-gui-tests`: SUCCESS (reports `Rebel028: ShiftKey`). `-DSHIFTKEY_PITCHWING=OFF` in `build\NoPW`: configures, builds the ShiftKey shared-code lib, pitch_offset and midi_check (VST3 target not built, so no install copy); midi_check pass.
