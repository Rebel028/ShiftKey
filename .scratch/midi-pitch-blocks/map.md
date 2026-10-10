# Map: ShiftKey (wayfinder:map)

## Destination

A working v1 VST3 (no Standalone, decided 2026-10-08) that loads in REAPER on Windows, pitch-shifts polyphonic guitar, and lets MIDI notes trigger Blocks (Breakpoint-Curve pitch moves with fixed Durations) instead of drawing automation. Custom WebView UI from day one.

## Notes

- Domain glossary: `CONTEXT.md` at repo root. Consult `/domain-modeling` when touching the model.
- Decisions default to `/grilling` via AskUserQuestion, one question at a time, with a recommendation.
- Deps: vcpkg manifest + overlay ports (ticket 26), no submodules.
- Stack decided: JUCE 9.0.3 (same minimums as JUCE 8) + WebView2 editor (HTML/JS, Vite), C++17 DSP, CMake + Ninja + MSVC 14.29 (VS2019 Build Tools) driven from WSL via `cmd.exe` + `vcvars64.bat`. Project lives on `D:\repos\Cpp\ShiftKey`.
- License: GPLv3, personal/open source. All GPL-compatible engines allowed.
- Engine behind a thin interface; Signalsmith Stretch first, Rubber Band R3 second, A/B by ear in REAPER.
- Test host: REAPER (installed, config in `%APPDATA%\REAPER`). Plugin output dir: `C:\Program Files\Common Files\VST3`.
- Ponytail + caveman modes active for this effort: shortest working diff, terse prose.
- Build: `cmd.exe /c build.bat [Release|Debug]` (UI first: `cmd.exe /c "cd /d D:\repos\Cpp\ShiftKey\ui && npm run build"`). VST3 lands in `%LOCALAPPDATA%\Programs\Common\VST3`. Validate: `D:\SDKs\pluginval\pluginval.exe --strictness-level 10 --skip-gui-tests --validate <vst3>`.
- **Execution carried into this map (user, 2026-10-08):** build tickets 20–23 are executed here by Opus subagents; engine pick/development deferred until UI + controls exist.
- Research findings live in `.scratch/midi-pitch-blocks/research/<slug>.md` (no git branches; local tracker).

## Next session (updated 2026-10-08)

Done: 09–17. Parked: 18 (engines all sound bad; revisit after UI). Done 19–23 (all build tickets). Pending: user re-test (24 HITL steps); then engine pick/development (18 parked).
UI prototype kept on branch `prototype/13-ui-mock` (variant A won).

## Decisions so far

- [macOS / Apple Silicon build prep](issues/29-macos-build-prep.md) — **pending verification** on user's Mac: `FORMATS VST3 AU` (JUCE drops AU off macOS; AU type = MusicEffect default), `SHIFTKEY_COPY_PLUGIN` option (CI OFF), VST3 copy dir Windows-only, Accelerate for rubberband on Apple, `build.sh` (arm64-osx, `--allow-unsupported` for juce port), `docs/apple-silicon.md`. Windows build + pluginval unchanged.
- [Pitchwing optional + Rebel028](issues/28-pitchwing-optional-rebrand.md) — Pitchwing auto-detected (`PITCHWING_DIR`, `-DSHIFTKEY_PITCHWING=OFF`), listed first and default when built in; engine saved by name with legacy-index migration; vendor Rebel028 / `Rb28` (REAPER sees a new plugin once).
- [Pitchwing engine](issues/27-pitchwing-engine.md) — 7th engine: sibling `../Pitchwing` LiveEngine via `add_subdirectory` (`PITCHWING_DIR`), 479 smp @48k, clock delay 0 (measured late +13…+95 mean, never early); formant/quality no-ops.
- [Dependencies via vcpkg manifest](issues/26-vcpkg-deps.md) — submodules removed; JUCE 9.0.3, rubberband 4.0.0, signalsmith-stretch 1.4.0, signalsmith-linear 0.6.4 as overlay ports; `@juce-framework/webview` from npm.
- [Piano key click plays the note](issues/25-ui-key-audition.md) — built: `MidiKeyboardState` merged into processBlock, bypasses channel filter, same path as host MIDI (Learn, Note Stack, delay); one note at a time.
- [REAPER pass fixes](issues/24-reaper-pass-fixes.md) — MIDI fine (user's source track muted → sends muted); text inputs keep focus, export renames Layout/Shape to chosen file name; added `midi_check` + `tools/reaper_e2e.py` CLI render test.
- [UI part 2: Block editor, Shape picker, Layout menu](issues/23-ui-block-editor.md) — built: `ui/src/blockEditor.js`, curve editing + tension, Shape dedupe/cleanup, Chromatic generator; unbound key shows explicit "+ New Block" button.
- [UI part 1: top bar, piano strip, pitch meter](issues/22-ui-shell.md) — built: themes hardware/flat/neon via body class, settings.json `{theme}`, 900×560 resizable, Global Duration popover, Layout menu (Chromatic stub), temporary Add Block button; overrun + stale-feed fixes.
- [Block playback](issues/21-block-playback.md) — built: `src/Playback.h` (no JUCE), per-note snapshot swapped lock-free, MIDI events delayed by per-engine clock delay, Learn rebinds on message thread (undoable), Mix aligned dry; checks in `layout_check`.
- [Plugin core](issues/20-plugin-core.md) — built: VST3 only, params basePitch/fine/mix/formant/engine + project settings midiChannel/mixLaw/dryAlign/quality, Layout JSON sanitise + native undo (200), presets/import/export, bridge `"sk"` event, focus release; `pitch` param renamed `basePitch`.
- [Visual style prototype](issues/19-visual-style-prototype.md) — keep all three skins (Hardware / Flat / Neon) behind a per-user Theme setting, default Hardware.
- [Mono pitch-tracking engine: candidates](issues/16-mono-engine-research.md) — no drop-in lib; prototype fat1 Retuner (patched for range) + Lent PSOLA w/ Helmholtz tracker; mono engines go in the same `engine` dropdown, no mono/poly switch.
- [WebView keyboard focus](issues/17-webview-keyboard-focus.md) — after each click/change JS calls native `releaseFocus` → peer `grabFocus()`, keys reach REAPER; skips text fields/open selects; ~12 lines.
- [v1 scope triage (2026-10-08)] — v1 adds mono engine + mono/poly switch and manual Normal/High Quality (High halves Signalsmith interval, both SS modes, RB ignores, project state, prepareToPlay only); no Standalone; tests = pluginval 10 + one offline console check (Block curve eval, Note Stack, Duration→samples); velocity/current-pitch start/release ramp/CC-bend/lookahead/per-Block Mix moved out of scope.
- [Measure engine pitch-change offset](issues/15-measure-pitch-offset.md) — Block clock delay: SS Default 2880, SS LowLat 960 samples (= inputLatency); RB 0 (below-0 st changes ~49 ms early, accepted); harness `tools/pitch_offset.cpp`.
- [Pitch control signal](issues/11-pitch-control-signal.md) — MIDI-split + 32-sample sub-chunks; Block clock delayed per engine by measured offset; no smoothing, no clamp (±48); Mix dry latency-aligned, settings: linear/equal-power + alignment on/off; no quality toggle v1.
- [Control rate and render-quality toggle](issues/14-control-rate-research.md) — engines step per 10–30 ms / 11 ms; pitch lands early by engine input latency; render toggle not worth it.
- [Musical Duration semantics](issues/10-musical-duration.md) — picker 1/64..1/1 ×S/D/T + 1–4 true bars (`{bars:n}` variant, host time sig); host BPM even when stopped, else Fallback BPM 120 + Fallback meter 4/4 (project state); tempo/meter changes followed live mid-Block; ms 1..10000.
- [UI mock: editor layout + bridge](issues/13-ui-mock.md) — Keyboard-first: knob top bar, piano strip with Shape thumbnails, Block editor below, pitch meter right; new Block = instant; editor Y axis Semitones default (Normalized toggle), model unchanged; bridge names Blocks by note, sends whole Layout per edit, native owns undo.
- [MIDI input rules and MIDI Learn UX](issues/12-midi-input-rules.md) — Omni + non-automatable channel param; unbound notes, CC64 ignored; no MIDI thru; Learn arms a Block, next note rebinds (consumed, replaces existing) backed by Layout undo/redo; README recipes REAPER verified, others untested.
- [Data model + state](issues/09-data-model-and-state.md) — Layout JSON (`version` root, Layout-local Shapes referenced by id, Bindings note→Block); Breakpoint Curve value -1..1, free start, 2..64 points, vertical steps, scalar tension u^(2^(3k)); Amount ±24 float (UI whole st); Duration `{ms}` or `{num,den}` whole-note fraction; one-shot Chromatic generator; presets = Layout only, `%APPDATA%\ShiftKey\{Layouts,Shapes}` + import/export; newer files load best-effort. Base Pitch split: whole-st knob + fine detune.
- [Engine A/B: no winner, keep all three switchable](issues/08-engine-ab-listen.md) — Signalsmith 120 ms, Signalsmith LowLat ~40 ms, Rubber Band LiveShifter ~53 ms behind `PitchShifter`; user heard no clear difference on guitar; default Signalsmith; revisit when Blocks drive pitch (11).

- [Destination = working v1 in REAPER] — not spec-only, not PoC (grilled 2026-10-07).
- [Polyphonic input first] — mono engine later (fog).
- [GPLv3 personal/open source] — JUCE free, all engines allowed.
- [Engine: abstract interface, try two] — Signalsmith then Rubber Band, A/B in REAPER.
- [Build on Windows MSVC from WSL] — verified `cl.exe` 19.29 runs via `cmd.exe`+`vcvars64.bat`; ASIO required for Standalone.
- [Block = complete normalized curve] — played over a Duration, not stretched to note length.
- [Amount baked into Block] — Block = Shape + Amount; Chromatic Layout generator covers "note number = interval".
- [Fixed Duration only in v1] — ms or musical; Global Duration + per-Block override. Lookahead "stretch to note" mode = fog.
- [Note gates] — note-off snaps to Base Pitch; note longer than Duration holds at curve end.
- [Note Stack] — last note wins; release falls back to the previous held note at its own clock position.
- [Breakpoint Curve is the only Shape type] — presets are breakpoint sets with per-segment curvature.
- [Global controls v1] — Base Pitch ±24 st + fine cents, Mix, Formant toggle.
- [Custom UI from day one] — JUCE 8 WebView2, HTML/JS.
- [v1 extras] — MIDI Learn for Bindings, live pitch display.
- [Plugin name: ShiftKey] — chosen via brand-naming screen (SMILE/SCRATCH, collision search); "Whammy" is a DigiTech trademark, avoided. Codes Llmv/Shky.
- [Build pipeline: hello-gain VST3 built from WSL, loads in REAPER](issues/07-build-pipeline.md) — `build.bat` + Vite UI, VST3 in LOCALAPPDATA, pluginval 10 passes, verified in REAPER by user. Cross-track MIDI works via host send; document it (ticket 12).
- [Signalsmith Stretch: fit for real-time guitar pitch shift](issues/01-signalsmith-stretch.md) — MIT, tag 1.4.0, header-only, drop-in API; 120 ms default latency (tunable ~43 ms), no transient preservation, no internal smoothing. Needs CMake ≥ 3.24.
- [Rubber Band R3: real-time use and MSVC build](issues/02-rubber-band-r3.md) — v4.0.0, GPLv2+, use `RubberBandLiveShifter` (512-frame blocks, ~53 ms @48k), single-file build no deps, we write the CMake target.
- [JUCE 8 toolchain requirements vs this machine](issues/04-toolchain-requirements.md) — VS2019 OK; need CMake ≥ 3.24 (winget Kitware.CMake); use JUCE 9.0.3 submodule; WebView2 NuGet via PowerShell Install-Package; pluginval 1.0.4; ASIO + VST3 SDKs bundled in JUCE.
- [REAPER: feeding MIDI notes to a VST3 effect](issues/06-reaper-midi-to-fx.md) — `NEEDS_MIDI_INPUT TRUE` only; REAPER routes a MIDI item on the same track to FX with no setup; sample-accurate; clear Note Stack on note-off/CC123/transport stop/reset.
- [JUCE 8 WebView2 editor on Windows via CMake](issues/03-juce8-webview-windows.md) — `NEEDS_WEBVIEW2` + static-linking define; SDK from NuGet cache; IE fallback if runtime missing (detect + warn); `@juce-framework/webview` npm pkg with JUCE 9; Vite dev URL in debug; **no Windows keyboard-forwarding fix exists**.

## Not yet specified

- Engine pick / own engine development (after UI; ticket 18 parked).

## Out of scope

- [Obtain Steinberg ASIO SDK](issues/05-asio-sdk.md) — closed: JUCE ≥ 8.0.11 bundles ASIO headers under GPLv3, nothing to download.

- Commercial distribution, installer, code signing, licensing.
- Linux builds, AAX / CLAP exports. (macOS arm64 VST3/AU build prep added 2026-10-10, ticket 29, unverified.)
- Native JUCE Component UI (WebView chosen).
- After v1: velocity→Amount, start from current pitch, release ramp, CC/pitch-bend modulation, lookahead stretch-to-note, per-Block Mix/harmonizer voices.
- Standalone app (dropped from v1 2026-10-08).
- Writing our own pitch-shift algorithm (user wants one later — separate effort after v1).
