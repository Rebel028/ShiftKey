# Block playback: Note Stack, Block clock, Mix, MIDI

Type: task (AFK, build)
Status: claimed (session 2026-10-08)
Blocked by: 20

## Question

Build audio-thread playback per tickets 09–12, 14, 15, 18 offsets:
- MIDI: channel filter, note-off rules, unbound notes ignored (reported to UI), CC64 ignored, stack clear on CC120/123, transport stop, reset; Learn consumes next note and rebinds (replace existing).
- Note Stack: last note wins; release falls back to previous held note at its own clock position; note-off with empty stack snaps to Base Pitch; note outlasting Duration holds curve end.
- Block clock: Duration ms / fraction / bars; host BPM + time sig live (playing or stopped), fallback BPM/meter; progress per sample follows tempo/meter changes; per-engine clock delay (SS 2880, SS LowLat 960, RB 0, fat1 1040, fat1 Fast 150, PSOLA 0 samples at 48k, scale with sample rate).
- Curve eval: breakpoints, vertical steps, tension u^(2^(3k)); total = Base + fine + Amount×value, no clamp.
- processBlock split at MIDI events, 32-sample sub-chunks, setShiftSemitones before each.
- Mix: dry delay line = reported latency (resized on engine switch), law linear/equal-power, alignment toggle.
- UI feed: `midi.note`, `midi.allNotesOff`, `pitch {semis, block, pos}` ~15 Hz, `learn.bound`.
Acceptance: one offline console check (curve eval, Note Stack, Duration→samples incl. tempo change); pluginval 10; REAPER: MIDI item triggers Blocks audibly on the guitar track.
