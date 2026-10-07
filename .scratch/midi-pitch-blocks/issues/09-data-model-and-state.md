# Data model + persistence for Shapes, Blocks, Layouts

Type: grilling
Status: resolved (2026-10-07)
Blocked by: 

## Question

Grill: exact JSON schema for Breakpoint Curve (points, curvature range, min/max points), Block (shape ref vs embedded, Amount range, Duration override), Binding, Layout; Chromatic Layout generator parameters (reference note, range, Shape, Amount sign); what is stored in host plugin state vs user preset files vs factory presets; preset folder location on Windows; schema versioning from day one.

## Answer

Every file root carries `"version": 1`. Loader migrates older versions; newer versions load best-effort (unknown keys ignored).

```json
// Layout file: %APPDATA%\ShiftKey\Layouts\<name>.json  (also the Layout inside host state)
{
  "version": 1,
  "name": "Chromatic C3",
  "globalDuration": { "num": 1, "den": 8 },
  "shapes": [
    { "id": "s1", "name": "S-curve",
      "points":  [[0, 0], [0.5, 0.6], [1, 1]],   // [time 0..1, value -1..1], 2..64, time non-decreasing
      "tension": [0.4, -0.4] }                    // one per segment, -1..1
  ],
  "bindings": [
    { "note": 61, "block": { "shape": "s1", "amount": 1 } },
    { "note": 48, "block": { "shape": "s1", "amount": -12, "duration": { "ms": 300 } } }
  ]
}
// Shape file: %APPDATA%\ShiftKey\Shapes\<name>.json = { "version": 1, ...one shape object }
```

- Amount: float, ±24, UI steps whole semitones. Duration: `{ms}` or reduced `{num,den}` of a whole note; absent = Global Duration.
- Factory Shapes: compiled in, immutable. Picking any library Shape copies it into the Layout.
- Chromatic Layout: one-shot generator (reference note, low/high note, Shape, Duration) writing ordinary Bindings.
- Host state: automatable params (Base Pitch semitones, fine detune cents, Mix, Formant, engine) + current Layout JSON, one chunk. Layout not automatable.
- Preset files hold a Layout only. Import/export buttons for Layouts and Shapes.
