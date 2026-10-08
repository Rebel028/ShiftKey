# Pitch control signal: resolution, smoothing, clamping

Type: grilling
Status: resolved (2026-10-08)
Blocked by: 08

## Question

Grill after A/B: control-rate interval for evaluating the Active Block's curve (per-sample vs N-sample), smoothing on snaps/instant Shapes so the engine doesn't artifact, clamp of Base Pitch + Amount to the engine's usable range, and how Mix handles latency alignment of the dry path.

## Answer

- **Control rate:** split processBlock at MIDI event offsets, then sub-chunks of 32 samples; evaluate curve and call `setShiftSemitones` before each chunk, all engines. Fixes RB wrapper setting scale once per `process()`. Per [Control rate and render-quality toggle](14-control-rate-research.md).
- **Pitch-change timing:** Block clock runs late by a per-engine (× up/down if asymmetric) offset so the shift lands on the note. Offsets measured by [Measure engine pitch-change offset](15-measure-pitch-offset.md), stored as constants.
- **Smoothing:** none. Snaps and vertical steps go raw; engines' overlap-add smears them. Add fixed short slew only if clicks heard in the implementation listen.
- **Clamp:** none. Total shift = Base Pitch + fine + Amount × curve passes through, up to ±48 st. Pitch meter range must cover ±48.
- **Mix:** dry through delay line = reported latency (resized on engine switch). Two non-automatable settings: crossfade law **linear** (default) / equal-power, and dry alignment **on** (default) / off (undelayed dry, accepts flam). UI: toggles should look good; placement decided at UI build.
- **Quality toggle:** not in v1 (fog).
- **Engine default:** stays Signalsmith; re-listen once Blocks drive pitch.
