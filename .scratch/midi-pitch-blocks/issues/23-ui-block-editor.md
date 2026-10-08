# UI part 2: Block editor, Shape picker, Layout menu

Type: task (build, HITL check)
Status: resolved (2026-10-08)
Blocked by: 

## Question

Implement the Block editor from ticket 13: breakpoint editor (click add, drag, double-click delete, ◆ tension drag, Semitones/Normalized Y toggle, mirrored badge), Shape picker (Layout Shapes shared, factory copied in, used-by-N, Make unique, save User Shape), Amount, Duration override (picker per 10) / use global, Learn button; new Block = instant, +2. Layout menu: presets, import/export, Chromatic generator. Acceptance: in REAPER, build a Layout by hand + Learn + Chromatic, undo/redo, save/reload project and preset.

## Progress (2026-10-08)

**Files:** `ui/src/blockEditor.js` (new: editor markup, canvas draw + pointer edits, Shape import/GC, Chromatic generator, dialog markup, self-check asserts), `ui/src/main.js` (wiring: knob handler generalised to Amount, Block/Shape/Duration/Chromatic actions, Block Duration popover, Layout name field, playhead), `ui/src/util.js` (`knobInner(d, v, range)` moved here, shared), `ui/src/style.css` (editor layout + per-theme curve tokens `--scr/--grid/--zero/--fill/--glow/--pt/--hdl/--badge*`, curve frame per theme), `ui/src/bridge.js` (mock: factory + one user Shape, `window.skDispatch` in browser only for tests). No native changes: save/import User Shape use existing `shape.export` / `shape.import` (native save/open dialog in `%APPDATA%\ShiftKey\Shapes`, then `library` refresh).

**Behaviour:**
- Block editor for the selected bound key. Canvas: click empty = add point (refused at 64), drag point = move (time clamped between neighbours, equal time = vertical step; endpoints fixed at t 0/1, value only), double-click interior point = delete (endpoints never → ≥ 2 points), ◆ midpoint handle drag = tension −1..1 (handles hidden on segments < 2 % wide). Counter `n/64` under the canvas.
- Y axis toggle (Semi default / Norm), per-user setting `settings.json {yAxis}`. Semitones: labels ±|Amount|, flipped when Amount < 0 (= value × Amount), drag writes value = y/Amount; Amount 0 → normalized labels. "mirrored" badge when Amount < 0 in Semitones. Piano thumbnails follow the toggle.
- Live playhead + dot from `pitch {block, pos}` when the playing Block is the selected one.
- Shape picker: Layout Shapes chips with usage count; "used by N Blocks" badge + Make unique (copy `<id>-2`, name + " ′"); Factory chips and User library chips copy into the Layout; picking a curve identical to an existing Layout Shape reuses it (so New Block shares one `instant`, the 22 `instant-2` duplication is gone). Unused Layout Shapes are dropped on shape switch / delete / Chromatic. Shape name editable inline (rename → library file name on save). Save Shape… / Import… buttons.
- Amount knob ±24, whole st, Shift = 0.1 st, double-click = +2; preview while dragging, one `layout.update {reason:"amount"}` on release.
- Duration: "use global (x)" checkbox (checked = key absent; unchecking copies Global Duration), button opens the same Note/Bars/ms picker as Global, labelled "Block Duration".
- Learn / cancel, Delete (cancels Learn if armed on it). Unbound key → "+ New Block" (Instant, +2).
- Layout menu: Name field (used by Export), Chromatic generator… dialog: reference / low / high note (0..127), Shape (Layout Shapes + factory), Duration (Global or note/bars) → one `layout.update {reason:"chromatic"}`; Amount = note − reference, notes beyond ±24 skipped, Blocks in range replaced.
- Undo granularity: one update per gesture (point add/move, tension drag, delete point, amount drag, chip, checkbox, duration, rename, chromatic). Canvas edits redraw only (keep the canvas element so double-click works).

**Checks:**
- `npm run build` OK.
- `build.bat Release`: BUILD OK, no warnings (BinaryData regenerated).
- `layout_check.exe`: all passed, exit 0.
- pluginval strictness 10 `--skip-gui-tests`: SUCCESS.
- Headless Chrome (CDP script driving the built bundle + mock bridge, 900×560): no JS errors / failed asserts; passed: editor opens, click adds point, double-click deletes, 64 cap, Amount drag 12 → −12 + mirrored badge, factory pick, two New Blocks share one Instant ("used by 2"), Make unique, Block Duration override 1/4, Y toggle, Learn arm/cancel, playhead from injected `pitch`, Delete, Chromatic C2..B5 ref C4 → 48 bound keys; screenshots checked in Hardware / Flat / Neon.

**HITL (REAPER, user):**
1. Click a bound key → editor shows its curve; click canvas adds a point, drag moves, drag a point onto its neighbour's time → vertical step; double-click deletes; ◆ drag bends the segment. Each gesture = one undo step (↶/↷).
2. Play the key's note → playhead runs across the curve; pitch follows the edited shape.
3. Amount knob drag to negative → curve flips, "mirrored" badge; Y axis → Norm shows −1..1 unflipped; setting survives reopening the plugin.
4. Untick "use global", pick 1/4 → Block plays over a quarter; tick again → Global Duration.
5. Click unbound keys → + New Block twice → both use the same Instant ("used by 2 Blocks"); edit curve → both change; Make unique → separate.
6. Factory chip (e.g. Stairs) → copies in; Save Shape… → file in `%APPDATA%\ShiftKey\Shapes`; appears under User library; pick it on another key.
7. Learn → play another note → Binding moves (undo restores). Delete → key unbound, undo restores.
8. Layout ▾ → Chromatic generator… ref C3, C2..C4, Linear → keys bound with ±interval Amounts; one undo removes all.
9. Rename Layout in the menu, Export…, reload preset; save + reopen the REAPER project → Layout identical.
10. Theme switch: editor curve/handles/chips readable in Hardware, Flat, Neon. Space still toggles transport after editing.

**Known gaps:**
- New Block is an explicit "+ New Block" button on an unbound key, not auto-create on click (avoids silent bindings from stray clicks). Say if click-to-create is wanted.
- No value snapping (e.g. whole-semitone snap in Semitones view) while dragging points.
- Chromatic Duration offers Global / note / bars only (no ms); Shape list = Layout + factory (not User library).
- At 900×560 the right column scrolls a little when many Shapes exist.
- A `layout.changed` arriving mid-drag (e.g. Learn) is overwritten by the drag's commit on release.
- Debug (dev server) build not rebuilt this session.
