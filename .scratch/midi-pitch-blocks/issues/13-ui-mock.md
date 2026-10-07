# UI mock in the browser: main panel, Binding view, breakpoint editor

Type: prototype
Status: resolved (2026-10-07)
Blocked by: 09, 12

## Question

HITL prototype. Static HTML/JS (Vite) with mock bridge: Base Pitch/fine/Mix/Formant, Global Duration (ms/musical), keyboard-style Binding view with MIDI Learn state, Block editor (Shape preset picker, breakpoint editor with curvature drag, Amount, Duration override), live pitch display, Load/Save Layout, MIDI Channel selector (Omni/1..16), Learn armed state per Block, Layout undo/redo (Learn on a bound note replaces its Block — see ticket 12). React to it, iterate, then decide the editor layout and the bridge message set.

## Answer

Prototype: `ui/prototype.html` on branch `prototype/13-ui-mock` (variants A/B/C, mock bridge + log). Run: checkout branch, `npm run dev` in `ui/`, open `/prototype.html?variant=A`.

**Editor layout = variant A, Keyboard-first** (B Stompbox, C Editor-centric rejected):
- Top bar: Base Pitch, fine detune, Mix as rotary knobs (vertical drag, Shift = fine, double-click = default); Formant toggle, engine select, MIDI Channel, undo/redo, Layout menu (presets, Load/Save import/export, Chromatic generator).
- Full-width piano strip (4 octaves): bound keys show Shape thumbnail + Amount, held keys lit, Learn-armed state shown.
- Selected key opens Block editor below: breakpoint editor (click add, drag move, double-click delete, ◆ midpoint drag = tension), Shape picker (Layout Shapes shared, factory Shapes copied in, "used by N Blocks", Make unique), Amount, Duration override / use global, Learn.
- Live pitch: vertical meter at right edge.
- New Block defaults: Shape `instant`, Amount +2.

**Amount sign:** model unchanged (value -1..1 × signed Amount; negative mirrors). Editor Y axis toggle Normalized | Semitones, **default Semitones** (plots value × Amount, drag writes back value = y/Amount, Amount 0 falls back to normalized, "mirrored" badge when Amount < 0). Piano thumbnails follow toggle.

**Bridge message set** (Block named by its bound note; whole Layout per edit, native owns undo):
- ui→native: `ui.ready`, `param.set {id, value}` (basePitch, fine, mix, formant, engine, midiChannel), `layout.update {reason, layout}`, `layout.undo`, `layout.redo`, `layout.loadPreset {name}`, `layout.import`, `layout.export {name}` (native file dialogs), `learn.arm {block: note}`, `learn.cancel`.
- native→ui: `state.full {params, layout, learn, canUndo, canRedo}`, `layout.changed {reason: learn|preset|import|undo|redo, layout, canUndo, canRedo}`, `layout.history {canUndo, canRedo}`, `learn.bound {block: oldNote, note, replaced}`, `midi.note {note, on, bound}`, `midi.allNotesOff`, `pitch {semis, block, pos}` (~15 Hz, on change).
- Not yet mocked, needed: `param.changed` (host automation → UI) or JUCE relays for automatable params; gesture begin/end for knob drags; save User Shape to library.
