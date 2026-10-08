# REAPER pass fixes: MIDI not triggering Blocks, Layout/Shape naming + text input

Type: task
Status: resolved (2026-10-08)
Blocked by:

## Bugs as reported

- **A.** REAPER, guitar track with ShiftKey + bound Blocks: MIDI from another track via a send with MIDI on does nothing. MIDI item on the guitar track itself not tried (user thought a track is audio-or-MIDI).
- **B1.** Typing into the Layout name field doesn't work: keys go to REAPER.
- **B2.** Rename doesn't work; exporting under a new name doesn't rename the Layout (ticket 20 known gap).
- **B3.** A Shape saved (Save Shape…) under a new file name shows in the user library with the old (factory) name.

## Root causes

**A — not a plugin bug; the MIDI source track is muted.** Evidence:
- `tools/midi_check` (new, headless `ShiftKeyProcessor`): Bindings + note-on/off across mixed host block sizes (7..2048, prepared 512, so sliced), transport stopped and playing, channel 1 and 10 with Omni, and a `getStateInformation` → fresh instance `setStateInformation` round-trip. Pitch lands exactly after the engine's clock delay, falls back on the Note Stack, returns to Base, unbound note ignored. All pass. (Its first failure was a harness bug: no `setRateAndBufferSizeDetails`, so sr = 0, delay 0.)
- `tools/reaper_e2e.py` (new): REAPER CLI render (`reaper.exe -newinst -nosplash -renderproject`) of a 220 Hz sine through the installed `ShiftKey.vst3`, state chunk with Bindings 60 = +12, 36 = −12. Result per 0.5 s window: same-track MIDI item → 440 Hz on 2–4 s, 110 Hz on 5–6 s, 220 Hz elsewhere; cross-track send (MIDI all ch, no audio) → identical. So same-track items and sends both work in REAPER.
- The user's project `D:\Reaper\play_training\play_training.rpp`: ShiftKey track "std (drop f#) clean" receives from track 6 "GGD GM" (`AUXRECV 5 … midiflags 0` = MIDI all channels, fine), ShiftKey state is good (Bindings 36..60, 65, Omni, Rubber Band). But "GGD GM" has `MUTESOLO 1 0 0` = **muted**. REAPER mutes a muted track's sends, MIDI included. Same render with the source track muted (`send_muted_src`) → flat 220 Hz, which reproduces the report exactly.
- Ruled out: channel filter (Omni = index 0), queue/delay maths, slicing, snapshot swap, state load, Learn, note numbering (MIDI note numbers are passed as-is; the user's Bindings 36..60 match GM drum notes in the item). A default-state Kontakt on the source track still passed MIDI in a render (but it's not confirmed Kontakt actually loaded there).

**B1 — `typing()` missed the name fields.** `ui/src/main.js` sends focus back to the host on every `pointerup` unless the target matches `input[type=text],input[type=number],…`. The Layout name (`data-lname`) and Shape name (`data-shname`) inputs have **no `type` attribute**, and an attribute selector doesn't match a missing attribute. So clicking the field called `releaseFocus` → `getPeer()->grabFocus()` and every key went to REAPER. Clicking does give WebView2 native focus (that was the original ticket 17 symptom), so no native re-focus is needed once the release is skipped.

**B2 — follows from B1, plus export.** The rename path (`change` → `layout.update`) was fine, but you couldn't type. Export: `layout.export` wrote the JSON `name` = the old in-memory name, whatever file name was picked in the dialog, and didn't rename the in-memory Layout.

**B3 — same as B2 for Shapes.** `shape.export` wrote the Shape's old `name` into the file. The library lists user Shapes by JSON `name`, not by file name.

## Fixes

- `ui/src/main.js`: `typing()` also matches `input:not([type])`. New `keydown` Enter on a text field → `blur()` (fires `change` → commit) + `releaseFocus()`, so focus goes back to the host after Enter. Clicking anywhere else still releases on `pointerup`. Space-to-transport is unchanged for every non-text control.
- `src/PluginEditor.cpp` `layout.export`: name = picked file name (without extension), written into the file. If it differs from the in-memory name, the Layout is renamed via `setLayout (…, "export")` (undoable; the UI gets `layout.changed`). Closes the ticket 20 gap.
- `src/PluginEditor.cpp` `shape.export`: Shape `name` = picked file name, so the library shows what the user typed. The Layout's own Shape keeps its name.
- No processor change for A.

## Checks

```
cmd.exe /c "cd /d D:\repos\Cpp\ShiftKey\ui && npm run build"
cmd.exe /c build.bat Release                                                     # BUILD OK, 0 warnings
cmd.exe /c build\Release\layout_check_artefacts\Release\layout_check.exe          # layout_check: all passed
cmd.exe /c build\Release\midi_check.exe                                           # midi_check: all passed (new)
cmd.exe /c "D:\SDKs\pluginval\pluginval.exe --strictness-level 10 --skip-gui-tests --validate %LOCALAPPDATA%\Programs\Common\VST3\ShiftKey.vst3"   # SUCCESS
python3 tools/reaper_e2e.py      # from WSL, REAPER closed: same_track ok, send ok, send_muted_src ok (= no shift); all passed
```

- `midi_check`: new CMake target. It links the plugin shared-code target `ShiftKey` and borrows its include dirs and defines (as SYSTEM, no external warnings).
- `reaper_e2e.py`: writes projects, renders and WAVs into `build/reaper_e2e/`. It embeds the REAPER VST3 chunk wrapper bytes around JUCE's `VC2!` XML. The sine is generated, and pitch is measured by zero-crossings per 0.5 s.
- B1–B3 are UI/dialog paths with no headless check. Covered by HITL below.

## HITL steps for user

1. **MIDI on the guitar track (simplest):** select the guitar track, move the edit cursor, then **Insert > New MIDI item** (or Ctrl+drag/double-click in an empty area of the track). Double-click the item to open the MIDI editor and draw notes on bound keys (ShiftKey and REAPER both name note 60 C4 by default). A track can hold audio and MIDI items together, and FX on it get both. Press play: pitch follows.
2. **Or a separate MIDI track via send:** the source track must **not be muted**. In `play_training.rpp`, "GGD GM" is muted, and REAPER mutes its sends too (that was the bug). Unmute it, or to keep the drums silent, set its volume fader to −inf or turn off its Master send. Don't use track mute. The send (track routing → Add send → guitar track) needs MIDI set to "All" and audio can be "None". If the source track has an instrument that outputs MIDI (e.g. Kontakt with MIDI out), check that MIDI still reaches the send. Test with the instrument bypassed if in doubt.
3. Layout name: Layout ▾ → click Name, type (space and letters go into the field, not REAPER), Enter. The name in the bar updates and Undo restores it. Then press space: transport toggles.
4. Shape name field in the Block editor: same as step 3.
5. Duration popover → ms tab: type a number, Enter → applied, space toggles transport again.
6. Export Layout… → pick a new file name in the dialog → bar shows that name, Presets list shows it, reloading it keeps the name.
7. Save Shape… under a new file name → User library chip shows the new name.
