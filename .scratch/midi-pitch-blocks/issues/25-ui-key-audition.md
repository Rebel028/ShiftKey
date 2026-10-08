# Piano key click plays the note

Type: task (AFK, build)
Status: resolved (2026-10-08)
Blocked by: 

## Question

User: clicking a key in the plugin's piano strip should also trigger the note. Defaults (main session): pointerdown on key = select key + note-on, pointerup / pointercancel / leaving the key = note-off (no glissando drag). Notes are merged into the processor's MIDI input (e.g. `juce::MidiKeyboardState::processNextMidiBuffer` or a lock-free FIFO) so they follow the same path as host MIDI: channel filter bypassed (UI notes are always accepted), Note Stack, Block clock delay, held-key lighting via `midi.note`, and Learn (clicking a key while Learn is armed binds it, like a played note). Unbound key: selects + shows "+ New Block", no pitch change (same as unbound MIDI). Note-offs for any UI-held notes on editor close / focus loss.

## Answer

**Files:** `src/PluginProcessor.h` (public `juce::MidiKeyboardState uiKeys`, private `uiMidi`), `src/PluginProcessor.cpp` (`uiMidi.ensureSize` at prepare; processBlock drains `uiKeys` into `uiMidi` and runs the existing MIDI loop over host MIDI then `uiMidi`, channel filter skipped for `uiMidi`), `src/PluginEditor.cpp` (bridge `note {note, on}` → `uiKeys.noteOn/noteOff` ch 1; destructor `uiKeys.allNotesOff(0)`), `ui/src/main.js` (piano pointerdown → `note on`; pointerup / pointercancel / pointerleave key / window blur → `note off`), `tools/midi_check.cpp` (UI-note assert).

**Behaviour:** left-button press on a piano key sends note-on; release, cancel, leaving the key or window blur sends note-off (one note at a time, no glissando). The click handler still selects the key. Native: UI notes go through the same loop as host MIDI, so Learn consumes/rebinds, `midi.note` lights the key, Note Stack + Block clock delay apply; unbound key = no pitch change. Channel filter bypassed for UI notes. Editor close releases all UI-held notes. Browser mock ignores `note`. Focus release (ticket 17) untouched: off is sent before `releaseFocus` on pointerup.

**Checks:**
- `npm run build` OK.
- `build.bat Release`: BUILD OK, no warnings.
- `midi_check.exe`: all passed (new: MIDI Channel = 2, `uiKeys.noteOn(1, 60)` → +7 st, Block 60; `allNotesOff(0)` → 0, Block −1).
- `layout_check.exe`: all passed.
- pluginval strictness 10 `--skip-gui-tests`: SUCCESS.

**HITL (REAPER, user):**
1. Hold a bound key with the mouse → key lights, pitch follows its Block (after the engine's clock delay); release → Base Pitch. Drag off the key → note-off.
2. Unbound key: selects + "+ New Block", no pitch change.
3. MIDI Channel set to 2 → clicks still play.
4. Learn armed → click another key → Binding moves, note doesn't play; undo restores.
5. Close the editor while holding a key (e.g. keyboard shortcut) → pitch returns to Base.
6. After clicking a key, space still toggles transport.

**Known gaps:**
- `MidiKeyboardState::processNextMidiBuffer` takes a short JUCE CriticalSection on the audio thread (shared with the message-thread noteOn/noteOff).
- UI events are queued after the host events of the same block; within one block a UI event may wait behind a later-stamped host event (sub-block lateness).
