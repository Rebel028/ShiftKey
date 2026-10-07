# Duration storage in JSON state

Question: how to persist a Duration (absolute ms OR tempo-synced note value, 1/64 .. 4 bars, incl. dotted/triplet). Storage only; semantics (tempo source, stopped transport, tempo change) belong to a separate ticket.

## Prior art

| Source | How tempo-synced time is stored | Notes |
|---|---|---|
| **Vital** ([synth_parameters.cpp](https://github.com/mtytel/vital/blob/main/src/common/synth_parameters.cpp), [synth_strings.h](https://github.com/mtytel/vital/blob/main/src/interface/look_and_feel/synth_strings.h)) | Two indexed params per sync-able thing: `*_sync` = mode index into `Seconds / Tempo / Tempo Dotted / Tempo Triplets / Keytrack`, and `*_tempo` = index into `Freeze, 32/1, 16/1 … 1/1, 1/2 … 1/64`. Free-time value kept in a separate seconds/Hz param. | Modifier is orthogonal to the note list (13 entries × 3 modes, not 39 entries). Labels are **whole-note multiples** ("4/1"), not bars, so no time-signature dependence. Index storage = list can only be appended, never reordered. |
| **Surge XT** ([Parameter.cpp](https://github.com/surge-synthesizer/surge/blob/main/src/common/Parameter.cpp) `bound_value`, `get_display`; [SurgePatch.cpp](https://github.com/surge-synthesizer/surge/blob/main/src/common/SurgePatch.cpp)) | Value stays a float in log2(seconds-at-120bpm); patch XML adds `temposync="1"` attribute. When synced, the fractional log2 part is snapped to log2(1), log2(4/3), log2(3/2). | Display reverse-engineers note/dotted/triplet from the float with tolerance thresholds (`q < 1.3`, `q < 1.4`). Works, but it's exactly the fuzzy round-trip to avoid. |
| **JUCE `AudioPlayHead::PositionInfo`** ([docs](https://docs.juce.com/master/classAudioPlayHead_1_1PositionInfo.html)) | `ppqPosition` / `ppqPositionOfLastBarStart` as `double` quarter notes; `bpm`; `TimeSignature {numerator, denominator}`. | Runtime position, not stored note values. Conversion target: quarters = 4·num/den. |
| **VST3 `ProcessContext`** ([docs](https://steinbergmedia.github.io/vst3_doc/vstinterfaces/structSteinberg_1_1Vst_1_1ProcessContext.html)) | `projectTimeMusic`, `barPositionMusic` as `double` quarter notes; `tempo`; `timeSigNumerator/Denominator`. | Same: runtime transport, quarter-note doubles. |
| **REAPER** ([ReaScript API](https://www.reaper.fm/sdk/reascript/reascripthelp.html) `TimeMap2_QNToTime`, `TimeMap2_beatsToTime`) | Host API speaks QN (quarter notes) as double; "beats" there are time-sig dependent. | Again a runtime conversion space, not a persisted note-value format. |
| **Standard MIDI File** | Integer ticks per quarter (PPQ, e.g. 960). | Exact rational in disguise; 1/64 = 60, 1/64T = 40, 1/64. = 90, 4 bars 4/4 = 15360. |
| **Ableton / Bitwig** | No public plugin-state spec. Ableton's Simple Delay / Echo sync uses a fixed 16th-division chooser (index); Bitwig/Live sets store positions as float beats (quarters). | Consistent with the above: indices for UI choosers, float quarters for positions. |

Pattern: **hosts use double quarter notes for positions; synths use an index (or index + mode) for note-value choosers.** Nobody stores note values as a free float and is happy about display (Surge's tolerance code is the cost).

## Candidates

| | (a) `{"beats":0.75}` float quarters | (b) `{"note":"1/8","mod":"dotted"}` | (c) enum index | (d) rational `{"num":3,"den":16}` of whole note |
|---|---|---|---|---|
| Exact round-trip (1/3-beat triplets) | No. 1/12 etc. are inexact doubles; survives JSON.stringify/shortest-repr, but hand edits ("0.333") and float math drift break equality. | Yes | Yes | Yes (integers) |
| Display "1/8 T" from storage | Tolerance match against table (Surge-style) | Direct | Table lookup | Reduce, exact match against table; fallback prints "3/16" |
| Forward compat if list grows | Any value fits | New strings fine; new modifier (quintuplet) needs schema extension | **Breaks** if list reordered/inserted; append-only | Any value fits; table growth only changes labels |
| Off-list values (e.g. 5/16, 3 bars) | Fits | Doesn't fit | Doesn't fit | Fits |
| Validation | range check | string enum ×2 | int range | ints > 0, range check, den sanity |
| Readable in preset file | Meh (0.1666…) | Best | Opaque | Good |
| Conversion to quarters/ms | trivial | table | table | `4*num/den` quarters → `ms = q*60000/bpm` |
| Host automation (normalized 0..1) | Needs quantise map anyway | Needs index map | Native (`AudioParameterChoice`) | Needs index map |

Automation note: if Duration ever becomes an automatable host param, the normalized mapping must be a **fixed, append-only choice list** regardless of storage (inserting an entry shifts every existing automation lane). That list is a view over storage; it doesn't force (c) as the persisted form. JSON state and host param can disagree only for off-list values, which the param snaps to nearest.

Bars / time signature: "4 bars" is only 4 whole notes in 4/4. Vital sidesteps by labelling `4/1` (whole notes). Store whole-note fractions; whether the UI calls 1/1 "1 bar" (and whether a bar follows host time sig) is a semantics-ticket decision. If true bar-relative length is later needed, add a distinct unit (`{"bars":n}`) rather than overloading the fraction.

## Recommendation: (d) rational fraction of a whole note, ms as the sibling variant

Exact, open-ended, units-explicit, one integer compare to get the label back, maps 1:1 to MIDI-tick/quarter math, and doesn't lock the schema to today's note list. (b) is equally exact but closed (no 3/16, no quintuplets without schema change); (c) is fragile to list edits; (a) needs Surge-style fuzzy display.

Exact shape (one of two, discriminated by key set):

```json
"duration": { "ms": 300 }
"duration": { "num": 3, "den": 16 }
```

- `ms`: number > 0 (float ok; range per semantics ticket).
- `num`, `den`: positive integers, stored reduced (gcd = 1). Value = num/den **whole notes**; quarters = 4·num/den.
  - 1/8 → `1/8`; 1/8 dotted → `3/16`; 1/8 triplet → `1/12`; 1/64 → `1/64`; 1/64T → `1/96`; 4 bars (4/4) → `4/1`.
- Loader: reject/clamp if both or neither variant present, non-integer or ≤ 0 parts, or outside [1/96, 4/1] (min/max set by the range decision).
- Display: reduce, look up `(num,den)` in the UI note table (`1/8`, `1/8 D`, `1/8 T`, …); no hit → show `num/den`.
- Block with no own Duration: omit the key (Global Duration applies), per CONTEXT.md.
