# UI part 1: top bar, piano strip, pitch meter

Type: task (build, HITL check)
Status: resolved (2026-10-08)
Blocked by: 

## Question

Implement ticket-13 variant A in `ui/src` with the style chosen in 19: top bar (knobs Base Pitch/fine/Mix, Formant, engine, MIDI Channel, Mix law + alignment toggles, Quality, Global Duration picker, undo/redo, Layout menu stub), 4-octave piano strip (bound keys with Shape thumbnail + Amount, held keys, Learn-armed state), pitch meter ±48, wiring to the real bridge, focus release on interaction. Also: all three skins from `prototypes/visual-style.html` as CSS themes, Theme setting in gear popover persisted per user (`%APPDATA%\ShiftKey\settings.json`, native read/write), default A; dark-safe `<select>` options; native echoes sanitised Layout when `layout.update` was clamped (gap from 20).
Fix first (from 21 gaps): host block larger than prepared size must not overrun dry/wet buffers (process in prepared-size slices); flush/drop stale MIDI/pitch UI feed when editor opens; UI must not arm Learn on an unbound key.
Acceptance: in REAPER, all controls move params, automation moves knobs, held notes light keys, meter follows pitch, space still toggles transport.

## Progress (2026-10-08)

**Files:** `src/PluginProcessor.cpp` (sliced render), `src/PluginEditor.cpp` (settings fns, resizable 900×560, feed flush, Learn guard, sanitise echo), `CMakeLists.txt` (`ui/dist/index.css` in BinaryData), `ui/index.html` (shell skeleton + knob SVG gradients), `ui/src/main.js` (top bar, piano, meter, popovers, wiring), `ui/src/bridge.js` (new: `send`/`on`/`fn`, browser mock), `ui/src/util.js` (new: noteName, evalShape, thumb, DGRID/fmtDur, esc — shared with ticket 23), `ui/src/style.css` (new: layout + 3 themes).

**Fix-first:**
- Host block > prepared size: audio part of `processBlock` loops over slices of `dry.getNumSamples()` (prepared size); MIDI parse unchanged (absolute timestamps), `now`/delay line advance per slice. No allocation. Unprepared (size 0) → return.
- Stale UI feed: on `ui.ready` the editor drains `midiFifo` (consumer side, message thread) and forces a pitch resend after `state.full`; UI clears held keys on `state.full`.
- Learn on unbound key: UI Learn button only on bound keys; native `learn.arm` also ignores unbound notes (`learnBlock = -1`, replies `learn.state {block:-1}`).
- Sanitise echo: after `layout.update`, native deep-compares the UI's Layout with the sanitised one (numbers as doubles); if different sends `layout.changed {reason:"sanitise"}` (UI adopts + toast). Unclamped edits still get only `layout.history`.

**Theming:** body class `theme-hardware | theme-flat | theme-neon`; each theme = CSS tokens + decoration ported from `prototypes/visual-style.html` (skins a/b/c). Markup is theme-agnostic (toggle = `.tg` with cap/LED/track/thumb/val; knob SVG skirt/cap/arc/ptr). `color-scheme: dark` + themed `option` background = dark-safe `<select>`. Fonts: prototype faces first, then Windows system fallbacks (Bahnschrift Condensed / Segoe UI / Consolas) — no web-font download.

**Settings:** native fns `getSettings()` → object (empty if missing/bad) and `setSettings(obj)` → writes `%APPDATA%\ShiftKey\settings.json` (whole object, page-owned). Currently `{ "theme": "hardware|flat|neon" }`, default Hardware. Gear (⚙) popover → Theme.

**UI part 1:** knobs Base Pitch / Fine / Mix (vertical drag 200 px = range, Shift = 4× slower + fine step 0.1 ct / 0.1 %, dblclick = param default, one `param.gesture` begin/end per drag; toggles/selects wrap set in begin/end); toggles Formant, Mix law, Dry align, Quality; Engine + MIDI Channel selects from `paramInfo.choices`; Global Duration popover (Note 1/64..1/1 ×straight/dotted/triplet, Bars 1–4, ms slider+field) → `layout.update {reason:"globalDuration"}`; undo/redo buttons (`canUndo/canRedo`); Layout menu: presets from `library.layouts` → `layout.loadPreset`, Import/Export → native dialogs, Chromatic generator disabled stub (23). Piano C2..B5: bound keys with Shape thumbnail (mirrored when Amount < 0) + Amount, held keys from `midi.note`/`midi.allNotesOff`, Learn pulse, click selects. Block area placeholder: selected key's Block summary (Shape, Amount, Duration) + Learn/cancel; unbound key → "Add Block" (copies factory `instant`, Amount +2) so Learn is testable before 23. Meter ±48 from `pitch`, status shows Active Block note + total semis. `param.changed` moves knobs/toggles/selects (ignored for the knob being dragged). Focus release kept (ticket 17). Page names (presets, Shapes) HTML-escaped.

**Editor size:** default 900×560, resizable (limits 760×500 .. 1800×1100); piano re-lays out on resize.

**Checks:**
- `npm run build` OK (index.html/js/css).
- `build.bat Release`: BUILD OK, no warnings.
- `layout_check.exe`: all passed, exit 0.
- pluginval strictness 10 `--skip-gui-tests`: SUCCESS.
- Headless Chrome on the built bundle without the plugin: mock bridge renders the full shell (Hardware theme, 2 mock bound keys), no errors.

**HITL (REAPER, user):**
1. Open editor: 900×560, Hardware theme; drag window corner → resizes, piano fits.
2. Drag Pitch/Fine/Mix knobs (Shift = fine, dblclick = reset): params move; with automation write on, one undo point/automation segment per drag. Base Pitch automation lane → knob follows.
3. Toggles Formant / Mix law / Dry align / Quality and Engine / MIDI select change params (Quality applies at next prepare). Select dropdown text readable in all themes.
4. Duration ▾ → pick 1/4, 1/8., 2 bars, 300 ms: button label updates; undo/redo revert it.
5. Layout ▾ → Export… writes a preset; reopen menu → preset listed → load it; Import… loads a file.
6. Click an unbound key → Add Block → key shows thumbnail +2; play its MIDI note → key lights, meter jumps +2, status shows note.
7. Learn on that key → pulses; play another note → Binding moves, toast, undo restores. Learn button absent on unbound keys.
8. Close editor, play notes for a while, reopen → no burst of stale held keys.
9. ⚙ → Neon / Flat: restyles; close + reopen plugin (or new instance) → theme kept (`%APPDATA%\ShiftKey\settings.json`).
10. After clicking any control, space still toggles transport.

**Known gaps:**
- Keyboard shortcuts (Ctrl+Z/Y, Esc cancels Learn) not wired — focus is handed back to the host after every click, so they'd rarely fire.
- No bundled web fonts; themes use system fallbacks (Bahnschrift etc.), so faces differ a bit from the prototype.
- Editor size not persisted per instance.
- Export uses the Layout's current name; no rename field yet (23).
- Shell `addBlock` creates a fresh Shape copy each time (`instant`, `instant-2`, …); Shape GC/sharing is ticket 23.
- Debug (dev server) build not rebuilt this session.
