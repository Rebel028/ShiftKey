# Block playback: Note Stack, Block clock, Mix, MIDI

Type: task (AFK, build)
Status: resolved (2026-10-08)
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

## Progress (2026-10-08)

**Files:** `src/Playback.h` (new, plain C++: snapshot types, curve eval, Note Stack, Block clock), `src/Layout.h` (`layout::compile` Layout var → snapshot, `toDuration`), `src/PluginProcessor.{h,cpp}` (MIDI rules, Learn, event queue, sub-chunked engine drive, Mix, UI feed, snapshot hand-off), `src/PluginEditor.{h,cpp}` (feed → bridge, `learn.bound`), `ui/src/main.js` + `ui/index.html` (placeholder `midi`/count replaced: last note + pitch text), `tools/layout_check.cpp` (playback asserts added). CMake unchanged.

**Layout snapshot hand-off.** `pb::Snapshot` = 128 slots (one per MIDI note), each a self-contained Block: bound flag, Amount, Duration (ms / quarters / bars), curve copied in (t, v, exponent 2^(3k) per segment). ~100 KB, built on the message thread by `publish()` after every `setLayout`/undo/redo (incl. state load). Three pointers: audio-owned `live`, atomic `pending`, atomic `trash`. Message thread: `delete pending.exchange(new)` (an un-picked snapshot is still ours). Audio thread at block start: only if `trash` is empty, `pending.exchange(nullptr)` → park old `live` in `trash`, swap, `triggerAsyncUpdate()`. Message thread (`handleAsyncUpdate`, also `publish`) deletes `trash`. Audio thread never allocates, frees or locks. A Block whose Binding vanished mid-hold contributes 0 (Base Pitch).

**Learn path.** Audio thread, note-on after channel filter: if `learnBlock >= 0`, CAS it to −1, store `armed<<8 | note` in atomic `learned`, `triggerAsyncUpdate()`, drop the note (no feed, no play). Message thread: deep-copies the Layout (`sanitise`), moves the armed Block's Binding to the new note, removes any other Binding on that note (`replaced`), `setLayout(..., "learn")` → undoable, snapshot republished; editor's `onLayoutChanged("learn")` sends `learn.bound {block: oldNote, note, replaced}`, `learn.state {block: -1}`, then `layout.changed {reason: "learn"}`.

**Playback.**
- MIDI: channel filter (`midiChannel`, 0 = Omni) on everything incl. Learn; note-on/off (`isNoteOff`, vel-0 = off), CC120/123 → stack clear; CC64 ignored; transport playing→stopped, `prepareToPlay`, `reset()` → stack + queue clear + `midi.allNotesOff`.
- Block clock delay: MIDI events go into a 1024-entry queue stamped `now + offset + delay`, delay = {2880, 960, 0, 1040, 150, 0} × sr/48000 per engine. Note-ons, note-offs and clears are all delayed, so start and snap-back both land on the note.
- Render: events applied when due; chunks = min(32, next due event); `setShiftSemitones(base + fine/100 + Amount×curve)` before each chunk's `process`, then all held notes' clocks advance. No clamp.
- Clock: pos += n / durationSamples; durationSamples = ms·sr/1000, or quarters·60/bpm·sr, bars = n × num·4/den quarters. BPM/time sig from playhead whenever reported (playing or stopped), else `fallbackBpm`/`fallbackMeter*`. Read per host block → tempo/meter changes reshape the remainder. pos caps at 1 (holds Shape end).
- Note Stack: last note wins, re-press moves to top and restarts; release falls back to the previous held note at its own pos; empty → Base Pitch; unbound notes never enter it.
- Curve: segment = last i with t[i] ≤ x (vertical step takes the after value), u^(2^(3k)) (k>0 slow start, matches `prototypes/curvature.html`).
- Mix: dry delay line sized to max engine latency + 1 at prepare (engine switch only moves the tap = `getLatencySamples()`); `dryAlign` off = tap 0; linear `(1−m, m)` or equal-power `(cos, sin)(m·π/2)`.
- UI feed: SPSC `AbstractFifo` (256) of MIDI events → editor 15 Hz timer → `midi.note {note, on, bound}` / `midi.allNotesOff`; atomics → `pitch {semis, block, pos}` on change (block = Active Block note or −1).

**Checks:**
```
cmd.exe /c "cd /d D:\repos\Cpp\ShiftKey\ui && npm run build"
cmd.exe /c build.bat Release
cmd.exe /c "build\Release\layout_check_artefacts\Release\layout_check.exe"   # layout_check: all passed, exit 0
```
`layout_check` now also asserts curve eval (linear, ±tension, up-down, stairs vertical steps), Duration→samples (1/4 @120, 1 bar 6/8 = 72000, ms tempo-independent), tempo change 120→60 mid-Block (exact sample of reaching 1), Note Stack (last wins, unbound ignored, fallback at own clock, hold at end, note-off snap, empty note-off, re-press). `pitch_offset` still builds. Release build: 0 warnings.

**pluginval** strictness 10, `--skip-gui-tests`: SUCCESS.

**HITL (REAPER, user):**
1. Guitar track, ShiftKey on it, MIDI item on the same track (or send with MIDI). Bind a note (UI still basic: use a Layout preset/import with bindings, e.g. note 60 linear +12 1/4). Play: pitch follows the Block; panel shows last note + pitch.
2. Hold a long note: pitch holds Shape end; release → Base Pitch immediately. Overlap two bound notes: second wins, releasing it returns to the first mid-curve.
3. Unbound note: no pitch change, last note still updates.
4. Tempo-synced Duration: 1/4 Block at 120 vs 60 BPM (also stopped transport, tempo change marker mid-note); `{"bars":1}` in 6/8 = 3 quarters.
5. Timing: shift lands on the MIDI note against dry (per-engine delay), each engine.
6. Mix 50%: linear vs equal-power law by ear (equal-power louder in middle); alignment off → audible flam/comb on SS Default.
7. Transport stop while holding → snaps to Base. MIDI Channel filter set to 2 → ch 1 notes ignored.
8. Learn (once UI 22/23 exposes it; bridge `learn.arm {block}` already works): arm, play a note → Binding moves, note doesn't play, undo restores.
9. Clicks on instant/stairs Shapes (no smoothing by decision 11).

**Known gaps:**
- Learn on an armed note without a Binding does nothing and leaves the UI armed (UI only arms bound keys).
- Event queue full (1024 pending within the delay window) drops events; shrinking delay on engine switch makes new events wait behind older ones (slightly late), no reorder.
- Engine switch keeps old dry-delay contents (brief misaligned dry), as before engines reset without crossfade.
- Clock delay scales linearly with sr; fat1 fragment size steps (128/256/512) so 44.1k is ~70 smp off.
- MIDI feed FIFO fills while the editor is closed (newest dropped); burst of stale events on reopen.
- dry/wet buffers sized at `samplesPerBlock`; a host block larger than announced would overrun (pre-existing).
- Snapshot built per `setLayout` (~100 KB alloc each UI edit); fine at UI rates.
