# UI part 1: top bar, piano strip, pitch meter

Type: task (build, HITL check)
Status: claimed (session 2026-10-08)
Blocked by: 

## Question

Implement ticket-13 variant A in `ui/src` with the style chosen in 19: top bar (knobs Base Pitch/fine/Mix, Formant, engine, MIDI Channel, Mix law + alignment toggles, Quality, Global Duration picker, undo/redo, Layout menu stub), 4-octave piano strip (bound keys with Shape thumbnail + Amount, held keys, Learn-armed state), pitch meter ±48, wiring to the real bridge, focus release on interaction. Also: all three skins from `prototypes/visual-style.html` as CSS themes, Theme setting in gear popover persisted per user (`%APPDATA%\ShiftKey\settings.json`, native read/write), default A; dark-safe `<select>` options; native echoes sanitised Layout when `layout.update` was clamped (gap from 20).
Fix first (from 21 gaps): host block larger than prepared size must not overrun dry/wet buffers (process in prepared-size slices); flush/drop stale MIDI/pitch UI feed when editor opens; UI must not arm Learn on an unbound key.
Acceptance: in REAPER, all controls move params, automation moves knobs, held notes light keys, meter follows pitch, space still toggles transport.
