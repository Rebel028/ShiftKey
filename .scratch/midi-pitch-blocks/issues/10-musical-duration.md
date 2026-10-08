# Musical Duration semantics

Type: grilling
Status: resolved (2026-10-08)
Blocked by: 

## Question

Grill: note-value list (1/64..4 bars, dotted, triplet), tempo source (host playhead BPM), behaviour when transport stopped or no tempo (fallback BPM?), tempo change mid-Block (recompute remaining time or freeze?), and whether Standalone has its own tempo setting.

## Answer

- **Picker:** note values 1/64..1/1 × straight / dotted / triplet, then **1, 2, 3, 4 bars** (no D/T on bars). Off-list fractions (loaded files, e.g. 2/1, 5/16) display as `num/den`.
- **Storage:** third Duration variant `{"bars": n}`, integer 1..4, next to `{"ms"}` and `{"num","den"}` (see [Data model + state](09-data-model-and-state.md)). Musical fraction range [1/96, 1/1].
- **Bar length** = numerator × 4/denominator quarters (6/8 bar = 3 quarters), from host time signature (`PositionInfo::getTimeSignature()`).
- **Tempo source:** host BPM whenever reported, playing or stopped. Host gives none (Standalone, odd hosts) → **Fallback BPM** (default 120) and **Fallback meter** (default 4/4). Both saved with project host state, not automatable, not part of Layout. Standalone shows them as its tempo / meter fields.
- **Tempo or meter change mid-Block:** follow live. Block progress advances per sample by current quarters-per-second ÷ current Duration-in-quarters; changes reshape the remainder.
- **ms Durations:** 1..10000 ms, 1 ms UI step; loader clamps.
- *Superseded 2026-10-08:* no Standalone in v1; Fallback BPM/meter remain hidden project state (no UI) for hosts without tempo info.
