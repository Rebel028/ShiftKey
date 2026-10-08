# Plugin core: params, Layout state, undo, presets, bridge (native side)

Type: task (AFK, build)
Status: resolved (2026-10-08)
Blocked by: 

## Question

Build the native core per decisions in tickets 09, 10, 11, 12, 13, 17 and the v1 scope triage on the map:
- Remove Standalone (`FORMATS VST3` only).
- Params (host state): Base Pitch whole st ±24, fine detune cents, Mix 0..1, Formant, engine (existing 6 entries, order kept) — automatable. Non-automatable project state: MIDI Channel Omni/1..16, Mix law linear/equal-power, dry alignment on/off, Quality Normal/High (High halves Signalsmith interval, both SS modes, applied on prepare/engine reset, RB/mono ignore), Fallback BPM 120, Fallback meter 4/4 (hidden, no UI).
- Layout model: JSON schema from 09 + `{"bars":n}` Duration variant (10); loader validation/clamping (curve 2..64 points, value −1..1, tension, Amount ±24, ms 1..10000, fraction [1/96,1/1], bars 1..4); `version` root; newer files best-effort. Factory Shapes compiled in (incl. `instant`). Host state = params + Layout JSON in one chunk.
- Layout undo/redo history owned natively.
- Presets: `%APPDATA%\ShiftKey\{Layouts,Shapes}`, load by name, import/export via native file dialogs.
- Bridge native side, message set from ticket 13 (ui.ready → state.full, param.set, layout.update/undo/redo/loadPreset/import/export, learn.arm/cancel → learn state; layout.changed, layout.history), plus `param.changed` for host automation and gesture begin/end; WebView keyboard focus fix (`releaseFocus` native fn → peer grabFocus, 17).
- Playback (Note Stack, Block clock, Mix delay, MIDI) is ticket 21 — leave hooks, don't build.
Acceptance: Release build, pluginval strictness 10 passes, state round-trips (save/reload project in REAPER keeps Layout + params), small offline check for Layout JSON validation.

## Progress (2026-10-08)

**Files:** `CMakeLists.txt` (VST3 only, `JUCE_ASIO` dropped, `layout_check` target), `src/Layout.h` (new: sanitise + factory Shapes, header-only), `src/PluginProcessor.{h,cpp}` (params, host state, Layout + undo, preset dir), `src/PluginEditor.{h,cpp}` (bridge, file dialogs, focus release; JUCE relays removed), `src/PitchShifter.h` (`setHighQuality`), `ui/src/main.js` + `ui/index.html` (basic panel moved onto the new bridge + ticket-17 focus listener), `tools/layout_check.cpp` (new).

**Params (APVTS, ID version 1).** Automatable: `basePitch` int −24..24 st, `fine` −100..100 ct, `mix` 0..1 (default 1), `formant` bool, `engine` choice (6, order kept). Non-automatable (`withAutomatable(false)`, still host state, audio-thread readable via raw atomics): `midiChannel` Omni/1..16, `mixLaw` Linear/Equal Power, `dryAlign` bool (default on), `quality` Normal/High. Old `pitch` param renamed `basePitch` (no released projects).

**Host state:** one XML chunk = APVTS `PARAMS` tree + properties `fallbackBpm` (120, clamped 20..999), `fallbackMeterNum`/`fallbackMeterDen` (4/4, 1..32), `layout` (Layout JSON string, sanitised on load; undo history cleared on load).

**Layout model:** `layout::sanitise()` is the single entry (host state, presets, imports, UI edits). Clamps per ticket 09/10: points 2..64 (truncated at 64, single point duplicated, 0 points = Shape dropped), t sorted + first 0/last 1, value ±1, tension ±1 per segment (missing = 0), Amount ±24 (missing = 0), ms 1..10000, bars 1..4, fraction reduced and clamped to [1/96, 1/1], invalid Block Duration dropped (= Global), invalid Global = 1/8. Bindings: note 0..127, first per note wins, unknown Shape id dropped. Duplicate Shape id: first wins; missing id = `s<position>`. Root always written `version: 1`; unknown keys dropped. Factory Shapes compiled in: instant, linear, exp, log, up-down, s-curve, stairs.

**Undo:** native, whole-Layout snapshots, cap 200 (`ShiftKeyProcessor::setLayout/undoLayout/redoLayout`).

**Presets:** `%APPDATA%\ShiftKey\{Layouts,Shapes}\<name>.json` (`userApplicationDataDirectory`). Names pass `File::createLegalFileName`. Export dialogs default into those folders, so export = save to library.

**Bridge:** single event `"sk"` both ways, payload `{type, ...}`.
- ui→native: `ui.ready`, `param.set {id, value}` (real units; choice = index, bool = 0/1), `param.gesture {id, begin}`, `layout.update {reason, layout}`, `layout.undo`, `layout.redo`, `layout.loadPreset {name}`, `layout.import`, `layout.export {name}`, `shape.import` (copies into Shapes library), `shape.export {shape}`, `learn.arm {block}`, `learn.cancel`.
- native→ui: `state.full {params, paramInfo{id:{name,min,max,default,automatable,choices?}}, layout, learn, canUndo, canRedo, library}`, `param.changed {id, value}` (15 Hz poll; covers host automation), `layout.changed {reason: load|preset|import|undo|redo, layout, canUndo, canRedo}`, `layout.history {canUndo, canRedo}` (reply to `layout.update`), `library {layouts:[names], shapes:[user Shapes], factoryShapes}`, `learn.state {block}`, `error {message}`, plus placeholder `midi {note, count}`.
- Native fns: `getVersion`, `releaseFocus` (peer `grabFocus`, ticket 17).

**Quality:** `StretchShifter` halves interval when High (both SS modes), applied in `prepareToPlay` only; Normal is bit-identical to the old config; RB/mono ignore.

**Check:** `cmd.exe /c build.bat Release` then `cmd.exe /c build\Release\layout_check_artefacts\Release\layout_check.exe` → `layout_check: all passed`, exit 0.

**pluginval** strictness 10, `--skip-gui-tests`: SUCCESS.

**Seams for ticket 21:**
- `ShiftKeyProcessor::setLayout` — compile the audio-thread Layout snapshot there (message thread; Layout var is message-thread only).
- `learnBlock` atomic (armed Block note, −1 none): audio thread consumes next note, posts to message thread → `setLayout(..., "learn")` + emit `learn.bound`.
- `fallbackBpm` / `fallbackMeterNum/Den` atomics, raw params `midiChannel`, `mixLaw`, `dryAlign`, `mix` (Mix currently unused).
- `processBlock` still sets one shift per block = `basePitch + fine/100`; replace with MIDI split + 32-sample sub-chunks. Placeholder `lastNote/noteOnCount` + `midi` event to be replaced by `midi.note` etc.

**Known gaps:**
- `layout.update` replies only `layout.history`; if native clamped the UI's Layout, the UI sees the clamped version only on next `state.full`/undo. UI must enforce the same limits.
- `layout.export {name}` writes the file with that name but doesn't rename the in-memory Layout (UI sends `layout.update` for that).
- Layout import accepts any JSON object (a Shape file would load as an empty Layout; undo recovers).
- `setStateInformation` assumes message thread (true for VST3).
- `emitEventIfBrowserIsVisible`: events while the editor is hidden are dropped; `ui.ready` resync covers it.
- Debug build (dev server) not rebuilt this session.

**HITL (user):** REAPER — save project, reload: Layout + params (incl. midiChannel/quality) persist; click controls then space toggles transport (ticket 17 acceptance); engine/Base Pitch/Formant panel still works; automation of Base Pitch moves the slider.
