# Context

Ubiquitous language for ShiftKey, the MIDI-driven guitar pitch-shift plugin.

## Terms

### Base Pitch
The static pitch shift applied when no Block is active. Set by the main pitch knob (coarse semitones plus fine cents). Blocks are relative to it.

### Active Block
The Block currently driving pitch: the top of the Note Stack, or none (pitch = Base Pitch).

### Block
A complete pitch curve, defined over normalized time 0..1, played over a Duration when its bound MIDI note is triggered. A Block has a Shape, an Amount, and optionally its own Duration (otherwise the Global Duration applies).

### Duration
How long a Block's Shape takes to play from start to end. Expressed either in absolute time (ms) or musical time (beats / note values, following host tempo).

### Global Duration
The plugin-wide default Duration used by any Block without its own Duration.

### Amount
The semitone distance a Block travels at the peak of its Shape, relative to Base Pitch. Fixed per Block. May be negative.

### Shape
The time-vs-pitch contour of a Block, always a Breakpoint Curve. Predefined Shapes (instant, linear, log, exp, up-down, S-curve, stairs, ...) ship with the plugin as ready-made Breakpoint Curves; custom Shapes are user-edited ones.

### Breakpoint Curve
An ordered list of points (time 0..1, value 0..1) with a curvature per segment that bends the segment from linear toward logarithmic or exponential. Value 1 = full Amount, 0 = Base Pitch.

### Binding
The association of one Block to one MIDI note number. Playing that note triggers the Block; the note gates it: note-off at any point returns pitch to Base Pitch immediately, and if the note outlasts the Duration the pitch holds at the Shape's end value until note-off. A note has at most one Binding.

### Note Stack
The ordered set of currently held bound notes. The most recently pressed note's Block is the Active Block; releasing it makes the next most recent held note's Block active again, at the position its own clock has reached. Releasing the last held note returns pitch to Base Pitch.

### Layout
A set of Bindings. The user's working set of what each note does. Layouts can be generated, e.g. the Chromatic Layout: one Shape spread across the keyboard, each note's Block Amount = that note's interval from a chosen reference note.

## Decisions (see docs/adr or the wayfinder map)
- v1 input is polyphonic guitar. Monophonic engine is a later addition.
