# ShiftKey
<img width="900" height="560" alt="image" src="https://github.com/user-attachments/assets/3b1fcb8b-52cf-4401-ba6a-447f6fd53f6c" />

ShiftKey is a VST3 pitch-shift effect for guitar on Windows. Instead of drawing pitch automation, you bind MIDI notes to **Blocks**: each Block is a pitch curve (a **Shape**) with an **Amount** in semitones, played over a fixed **Duration**. Play a bound note and the guitar's pitch follows that Block's curve. Release it and pitch snaps back to the **Base Pitch**. The guitar input can be polyphonic. The UI is a custom WebView2 (HTML/JS) editor.

Terms in **bold** are defined in [`CONTEXT.md`](CONTEXT.md).

## Status

v1 is in progress. Block playback, MIDI Learn, the Block editor, presets and the UI work and are tested in REAPER. The pitch-shift engines are still being evaluated, and **all current engines are placeholders quality-wise**: none sounds good enough yet. Expect artifacts. Picking or writing the final engine comes after v1.

Only VST3 on Windows x64 is supported. There is no Standalone app and no Linux build. A macOS (Apple Silicon) VST3/AU build is prepared but not yet verified; see [`docs/apple-silicon.md`](docs/apple-silicon.md).

## Quick start (REAPER)

1. Build it (see [Build from source](#build-from-source)), or copy `ShiftKey.vst3` into `%LOCALAPPDATA%\Programs\Common\VST3` or `C:\Program Files\Common Files\VST3`. Then in REAPER use Preferences > Plug-ins > VST > Re-scan.
2. Put ShiftKey in the guitar track's FX chain.
3. In the plugin, click a key on the piano strip and then **+ New Block**. You get an Instant Block with Amount +2. Or open **Layout ▾ > Chromatic generator…** to bind a whole range of keys at once.
4. Send MIDI to the plugin (see below). The simplest way is a MIDI item on the guitar track itself.
5. Press play. When a bound note plays, the pitch meter moves and the guitar shifts.

## MIDI routing

ShiftKey has one MIDI input and no MIDI output. It ignores notes that aren't bound, and it ignores sustain (CC64). Note-on and note-off are taken literally: note-off returns pitch to Base Pitch right away. The **MIDI Channel** setting defaults to Omni.

### REAPER (verified)

- **MIDI item on the guitar track.** A REAPER track can hold audio and MIDI items together, and its FX get both. Select the guitar track and use **Insert > New MIDI item**, then draw notes on bound keys. ShiftKey and REAPER both call note 60 C4. No other setup is needed.
- **Send from another track.** On the MIDI track, go to Routing > Add send > guitar track. Set MIDI to **All** and audio to **None**.
  - **Gotcha: the source track must not be muted.** REAPER mutes all of a muted track's sends, MIDI included, so ShiftKey gets nothing. If you need the source track silent, pull its fader to −inf or turn off its Master send instead of muting it.
  - If the source track has an instrument on it, make sure MIDI still reaches the send. Bypass the instrument to test.
- **Live MIDI keyboard.** In Preferences > Audio > MIDI Devices, enable the keyboard for track record input. Then on the guitar track: arm it, right-click the arm button and pick **Input: MIDI > device > All channels**, and turn on input monitoring. If you only want to monitor without recording, use "Record disable (input monitoring only)".

`tools/reaper_e2e.py` renders the same-track item and the send through REAPER's command line and checks both. It also checks that a muted source track produces no shift.

### Other DAWs (untested)

These recipes come from each DAW's documentation. None of them has been tried with ShiftKey.

- **Ableton Live:** put ShiftKey on the audio track. On a MIDI track, set **MIDI To** to the guitar track, then pick ShiftKey in the second chooser.
- **Cubase:** put ShiftKey as an insert on the audio track. On a MIDI or instrument track, set the output routing to ShiftKey's MIDI input, which appears as a routing target.
- **Bitwig:** on the audio track, place a **Note Receiver** device before ShiftKey and set its source to the MIDI track.

## Using it

- **Top bar.** Knobs set **Base Pitch** (±24 st), **Fine** (±100 cents) and **Mix**. Drag a knob vertically, hold Shift for fine steps, and double-click to reset. Next to the knobs: Formant toggle, Engine, MIDI Channel, Global Duration, undo/redo, Layout menu and ⚙ settings.
- **Piano strip (C2–B5).** Each bound key shows a thumbnail of its Shape and its Amount. Keys light up while held. Click a key to select it.
- **Key audition.** Hold a key with the mouse to play that note, the same as incoming MIDI. Release the button, or drag off the key, to stop. One note plays at a time. Clicks ignore the MIDI Channel filter, and they bind the key when Learn is armed.
- **Blocks.** Select an unbound key and click **+ New Block**. Use **Delete** to remove a Block. If you hold several bound notes, the last one pressed wins. Releasing it falls back to the previous held note at that note's own position on its curve (the **Note Stack**). If a note is held longer than its Duration, pitch holds at the end of the Shape until note-off.
- **Block editor.** The canvas edits the Breakpoint Curve:
  - Click empty space to add a point (up to 64).
  - Drag a point to move it. Dropping it at the same time as its neighbour makes a vertical step.
  - Double-click a point to delete it.
  - Drag the ◆ handle in the middle of a segment to bend it (tension).
  - The Y axis shows semitones by default; switch it to Normalized (−1..1). A negative Amount mirrors the curve.
  - A playhead follows the selected Block while it plays.
  - Each gesture is one undo step.
- **Amount.** The Amount knob covers ±24 in whole semitones. Hold Shift for 0.1 st steps.
- **Shapes.** The picker lists:
  - **Layout Shapes**, with a "used by N Blocks" count. Editing a shared Shape changes every Block that uses it. **Make unique** gives this Block its own copy.
  - **Factory** Shapes: instant, linear, exp, log, up-down, s-curve, stairs.
  - **User library** Shapes.

  Picking a factory or library Shape copies it into the Layout. You can rename a Shape inline. **Save Shape…** writes it to the user library and **Import…** loads one.
- **MIDI Learn.** Click **Learn** on a bound key, then play a note or click a key: that note becomes the Block's new key. The learning note doesn't play. If the target note already had a Block, that Block is replaced. Undo restores it. Click again to cancel.
- **Chromatic generator** (Layout ▾). Pick a reference note, a low and high note, a Shape and a Duration (Global, note value or bars). Every note in the range gets a Block whose Amount is its interval from the reference note. Notes more than ±24 st away are skipped. One undo removes the whole result.
- **Duration.** The **Global Duration** is the default for every Block. A Block can override it: untick "use global" in the editor. Options:
  - Note values from 1/64 to 1/1, each as straight, dotted or triplet.
  - **Bars**, 1–4, using the host time signature.
  - **ms**, 1–10000.

  Note values and bars follow host tempo and meter live, even when the transport is stopped. Tempo changes in the middle of a Block are followed too. If the host reports no tempo, 120 BPM and 4/4 are used.
- **Mix settings.**
  - **Mix law:** Linear or Equal Power.
  - **Dry align** (default on) delays the dry signal to line up with the engine's latency.
  - The shift is timed to land on the MIDI note, not early, for each engine.
- **Quality.** Normal or High. High halves the Signalsmith engines' processing interval, which uses more CPU. It takes effect the next time the host re-prepares the plugin. The other engines ignore it.
- **Engine.** Pitchwing (default, when built in), Signalsmith (default without Pitchwing), Signalsmith LowLat, Rubber Band, Mono fat1, Mono fat1 Fast, Mono PSOLA. The Mono engines expect a single-note input. All of them are placeholders (see Status). Projects store the engine by name, so they load the same engine in builds with or without Pitchwing (a Pitchwing project falls back to Signalsmith without it).
- **Theme** (⚙). Hardware (default), Flat or Neon. Saved per user.

The project saves Base Pitch, Fine, Mix, Formant, Engine, MIDI Channel, Mix law, Dry align, Quality and the current Layout. Only Base Pitch, Fine, Mix, Formant and Engine are automatable.

## Presets and files

All under `%APPDATA%\ShiftKey\`:

| Path | Contents |
|---|---|
| `Layouts\<name>.json` | Layout presets: Bindings, the Layout's Shapes and its Global Duration. Use Layout ▾ for Export… (the file name becomes the Layout name), Import…, or pick one from the list. |
| `Shapes\<name>.json` | User Shapes (Save Shape… / Import…). |
| `settings.json` | Per-user UI settings: `theme`, `yAxis`. |

A Layout file holds only the Layout. Base Pitch, Mix, Formant and Engine stay with the DAW project. Files are sanitised when loaded: out-of-range values are clamped and unknown keys are dropped.

## Build from source

Requirements, as used here:
- Windows x64 with VS2019 Build Tools (MSVC 14.29).
- CMake ≥ 3.24 and Ninja (the copy that comes with VS).
- Node.js, for the UI built with Vite.
- WebView2 SDK from NuGet in `D:\SDKs\WebView2`. To change that path, set the CMake cache variable `JUCE_WEBVIEW2_PACKAGE_LOCATION`.
- [vcpkg](https://github.com/microsoft/vcpkg), cloned and bootstrapped (`bootstrap-vcpkg.bat -disableMetrics`). `build.bat` uses `%VCPKG_ROOT%`, or `D:\SDKs\vcpkg` if that is unset.
  Dependencies come from `vcpkg.json` (triplet `x64-windows-static-md`): JUCE 9.0.3, rubberband 4.0.0, signalsmith-stretch 1.4.0, signalsmith-linear 0.6.4. All four are overlay ports in `ports/` pinned to those versions. The first configure downloads and builds them into `build\<Config>\vcpkg_installed` (a few minutes, mostly juceaide). Later builds restore them from the vcpkg binary cache.

Setup and build, run from WSL:

```
cmd.exe /c "cd /d D:\repos\Cpp\ShiftKey\ui && npm install && npm run build"   # UI bundle first
cmd.exe /c build.bat Release                                              # or Debug
```

`build.bat` loads the MSVC environment and builds with Ninja into `build\<Config>`. The plugin is copied to `%LOCALAPPDATA%\Programs\Common\VST3\ShiftKey.vst3`. A Debug build loads the editor from `http://localhost:5173`, so run `npm run dev` in `ui/` alongside it.

Checks:

```
cmd.exe /c build\Release\layout_check_artefacts\Release\layout_check.exe   # Layout sanitise, curve eval, Duration, Note Stack
cmd.exe /c build\Release\midi_check.exe                                    # headless processor: Bindings + MIDI, state round-trip, UI notes
cmd.exe /c build\Release\pitch_offset.exe                                  # engine pitch-change offset (step response)
cmd.exe /c "D:\SDKs\pluginval\pluginval.exe --strictness-level 10 --skip-gui-tests --validate %LOCALAPPDATA%\Programs\Common\VST3\ShiftKey.vst3"
python3 tools/reaper_e2e.py                                                # REAPER CLI render; close REAPER first
```

### macOS (Apple Silicon, unverified)

`./build.sh Release` after `cd ui && npm ci && npm run build`. Setup from a fresh Mac, verification and known gaps: [`docs/apple-silicon.md`](docs/apple-silicon.md). `-DSHIFTKEY_COPY_PLUGIN=OFF` skips the post-build copy into the plug-in folder on any platform.

## License and credits

ShiftKey (by Rebel028) is licensed under the MIT.

Third-party code:
- [JUCE](https://juce.com) (GPLv3 option): plugin framework and WebView2 editor.
- [Signalsmith Stretch](https://github.com/Signalsmith-Audio/signalsmith-stretch) and Signalsmith Linear (MIT): Signalsmith engines, and the FFT used by the mono engines.
- [Rubber Band Library](https://breakfastquay.com/rubberband/) (GPL): Rubber Band engine (LiveShifter).
- [fat1.lv2](https://github.com/x42/fat1.lv2) Retuner and resampler by Fons Adriaensen (zita; GPL-2.0+ / GPL-3.0+), vendored and patched: Mono fat1 engines. See `external/fat1/README.md`.
- [Helmholtz pitch tracker](http://www.katjaas.nl/helmholtz/helmholtz.html) by Katja Vetter (BSD-3-Clause), via CCRMA chugins, vendored and patched: pitch tracking for Mono PSOLA. See `external/helmholtz/README.md`.
- [Pitchwing](../Pitchwing): Pitchwing engine (`LiveEngine`), the author's sibling project, optional: built from a source checkout at `PITCHWING_DIR` (default `../Pitchwing`) when present; `-DSHIFTKEY_PITCHWING=OFF` disables it.
- Mono PSOLA follows Keith Lent's pitch-synchronous method (CMJ 13(4), 1989), transcribed from SuperCollider [PitchShiftPA](https://github.com/dyfer/PitchShiftPA) (GPL-3.0).
