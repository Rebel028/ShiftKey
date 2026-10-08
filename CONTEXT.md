# Context

Ubiquitous language for ShiftKey, the MIDI-driven guitar pitch-shift plugin.

## Terms

### Base Pitch
The static pitch shift applied when no Block is active. Set by two controls: a whole-semitone pitch knob and a separate fine-detune control (cents). Blocks are relative to it.

### Active Block
The Block currently driving pitch: the top of the Note Stack, or none (pitch = Base Pitch).

### Block
A complete pitch curve, defined over normalized time 0..1, played over a Duration when its bound MIDI note is triggered. A Block has a Shape, an Amount, and optionally its own Duration (otherwise the Global Duration applies).

### Duration
How long a Block's Shape takes to play from start to end. Expressed either in absolute time (ms) or musical time (following host tempo). Stored as `{"ms": 300}` or `{"num": 3, "den": 16}` (reduced fraction of a whole note; dotted 1/8 = 3/16, 1/8 triplet = 1/12), or `{"bars": n}` (n = 1..4, bar length from host time signature). Musical Durations follow host tempo and meter live; without host tempo/meter, Fallback BPM and Fallback meter apply. Missing = Global Duration. See research/duration-storage.md.

### Global Duration
The plugin-wide default Duration used by any Block without its own Duration.

### Amount
The semitone distance a Block travels at the peak of its Shape, relative to Base Pitch. Fixed per Block. May be negative. Range ±24; whole semitones in the UI, stored as float.

### Shape
The time-vs-pitch contour of a Block, always a Breakpoint Curve. Predefined Shapes (instant, linear, log, exp, up-down, S-curve, stairs, ...) ship with the plugin as ready-made Breakpoint Curves; custom Shapes are user-edited ones. Factory Shapes are immutable; User Shapes can be saved to the user Shape library and appear beside factory Shapes; choosing any library Shape copies it into the Layout, so later library changes never alter saved Layouts.

### Breakpoint Curve
An ordered list of points (time 0..1, value -1..1) with a tension per segment (-1..1; 0 = linear, + = exponential/slow start, - = logarithmic/fast start; segment curve u^(2^(3k))). The curve is continuous between points; points only parameterize it. Value 1 = +Amount, -1 = -Amount, 0 = Base Pitch. First point at time 0, last at time 1, start value free. 2..64 points; adjacent points may share a time (vertical step).

### Binding
The association of one Block to one MIDI note number. Playing that note triggers the Block; the note gates it: note-off at any point returns pitch to Base Pitch immediately, and if the note outlasts the Duration the pitch holds at the Shape's end value until note-off. A note has at most one Binding.

### Note Stack
The ordered set of currently held bound notes. The most recently pressed note's Block is the Active Block; releasing it makes the next most recent held note's Block active again, at the position its own clock has reached. Releasing the last held note returns pitch to Base Pitch.

### MIDI Learn
Arming one Block so the next incoming note (after the MIDI Channel filter) becomes its Binding's note. The learning note only binds, it does not play. If that note already has a Binding, its Block is replaced. Notes without a Binding are ignored by playback.

### Layout
A set of Bindings plus the Layout's own Shapes. Blocks reference a Shape of their Layout by id, so editing that Shape changes every Block using it. The user's working set of what each note does. A Layout (with its Global Duration) is what a user preset file holds; Base Pitch, Mix, Formant and engine stay with the project. Layouts can be generated once by a generator that writes ordinary Bindings, e.g. the Chromatic Layout: one Shape spread across the keyboard, each note's Block Amount = that note's interval from a chosen reference note.

## Decisions (see docs/adr or the wayfinder map)
- v1 input is polyphonic guitar. Monophonic engine is a later addition.
