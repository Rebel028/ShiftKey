# REAPER: feeding MIDI notes to a VST3 effect on a guitar track

Type: research
Status: resolved
Blocked by: 

## Question

Verify how REAPER routes a MIDI item (or a MIDI track send) into a VST3 audio effect on the same audio track so the plugin receives note-on/off in processBlock: VST3 effect with MIDI input requirements in JUCE (NEEDS_MIDI_INPUT, IS_SYNTH false), REAPER's per-FX MIDI input settings, track send 'MIDI' routing, and pitfalls (e.g. MIDI bus numbering, note-off vs note-on velocity 0). Also confirm JUCE Standalone can take a MIDI keyboard input alongside ASIO audio. Cite REAPER user guide / JUCE docs.

## Answer

Full findings + REAPER test checklist: `research/reaper-midi-to-fx.md`.

- JUCE: `NEEDS_MIDI_INPUT TRUE`, `IS_SYNTH FALSE`, `IS_MIDI_EFFECT FALSE`. Wrapper exposes a 16-channel event bus; `MidiBuffer` sample positions are block-relative `sampleOffset` 1:1 → sample-accurate.
- REAPER: MIDI item on the guitar track reaches the FX chain on MIDI bus 1 with zero setup. Cross-track = send with MIDI enabled. Live keyboard = enable device input in Prefs, arm track, Input: MIDI, Monitor Input. Keep everything on bus 1.
- Note-off: VST3 has real NoteOff; JUCE `isNoteOff()` also treats vel-0 note-on as off. Use `isNoteOff()`/`isNoteOn()` defaults.
- Transport stop: REAPER sends note-offs by default (per-plugin pref can disable). Wire form unknown → plugin clears the Note Stack on: note-off, CC120/123, `isPlaying` true→false, `prepareToPlay`/reset. Feeds ticket 12.
- Standalone: AudioDeviceManager takes ASIO audio + any enabled MIDI input together; user must tick the MIDI device; first-run "mute input" feedback guard silences the guitar until unticked.
- Caveat: hosts other than REAPER may not route MIDI into effects (Logic doesn't). Not our problem for v1.
