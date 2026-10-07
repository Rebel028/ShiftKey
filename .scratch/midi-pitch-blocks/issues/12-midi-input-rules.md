# MIDI input rules and MIDI Learn UX

Type: grilling
Status: resolved (2026-10-07)
Blocked by: 

## Question

Grill: MIDI channel filter (omni default?), what unbound notes do (ignored), note-on velocity 0 = note-off, sustain pedal (CC64) handling, all-notes-off/reset on transport stop, MIDI Learn flow (arm a Block, next note binds, conflicts when note already bound), whether MIDI passes through to the next FX, and the documented routing recipe per DAW (REAPER send with MIDI, Ableton MIDI From, Cubase, Bitwig) since MIDI usually lives on a separate track from the guitar.

## Answer

- Channel: param "MIDI Channel" Omni/1..16, default Omni. Project param in host state (beside Base Pitch/Mix), not automatable, not in Layout files. Filter applies to everything below, incl. Learn.
- Note-off: JUCE `isNoteOff()` (vel-0 note-on = off). Note Stack clears on CC120/123, `isPlaying` true->false, `prepareToPlay`/reset (from ticket 06).
- Unbound notes: ignored entirely — not on the Note Stack, no pitch change. Still reported to UI (last note).
- Sustain CC64: ignored. Gates are literal note-on/off.
- MIDI thru: none. `producesMidi=false`; REAPER passes MIDI on down the chain anyway.
- MIDI Learn: Learn button arms one Block; next note-on (passing channel filter) moves the Block's Binding to that note; auto-disarm; click again/Esc cancels. Learn note is consumed (no pitch). If the note already has a Binding, that Block is replaced (deleted).
- Safety net: Layout undo/redo covering all Layout edits (Learn, delete, curve edits). UI/scope detail -> ticket 13.
- Routing docs (README): REAPER verified recipes (same-track MIDI item, cross-track send with MIDI, live keyboard: device enabled + arm + Input MIDI + monitor). Ableton (MIDI From), Cubase, Bitwig written from their docs, marked "untested".
