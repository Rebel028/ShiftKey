# Build pipeline: hello-gain VST3 built from WSL, loads in REAPER

Type: task
Status: resolved
Blocked by: 04

## Question

AFK task. Create build.bat that calls vcvars64.bat then cmake -G Ninja + ninja, runnable from WSL via cmd.exe. Fetch JUCE 8 per ticket 04. Produce a passthrough/gain VST3 with a trivial WebView editor (per ticket 03) copied into C:\Program Files\Common Files\VST3, confirm REAPER loads it and receives MIDI (per ticket 06). Record build commands and pitfalls here.

## Progress (AFK part done 2026-10-07)

- `cmd.exe /c build.bat [Release|Debug]` from WSL: VsDevCmd (VS2019 amd64) → CMake 4.4.4 → Ninja → MSVC 19.29. First full build ≈ 5 min. Debug config points the editor at `http://localhost:5173` (`npm run dev` in `ui/`); Release serves the bundled `ui/dist` via BinaryData.
- UI: `cd ui && npm install && npm run build` with Windows node (`cmd.exe /c`), Vite 6, `@juce-framework/webview` from the JUCE tree (`file:` dep, prebuilt dist). Must run before CMake configure (BinaryData reads `ui/dist`).
- JUCE 9.0.3 shallow submodule in `external/JUCE`. WebView2 SDK at `D:\SDKs\WebView2` (`JUCE_WEBVIEW2_PACKAGE_LOCATION`), found by CMake.
- Outputs: VST3 auto-copied to `%LOCALAPPDATA%\Programs\Common\VST3\ShiftKey.vst3` (Common Files\VST3 not writable without elevation; REAPER's vstpath64 already includes the LOCALAPPDATA dir). Standalone: `build\Release\ShiftKey_artefacts\Release\Standalone\ShiftKey.exe` (ASIO enabled via bundled headers).
- pluginval 1.0.4, strictness 10, GUI tests skipped: **SUCCESS** (log `build/pluginval/log.txt`).
- Pitfall: `JUCE_DISPLAY_SPLASH_SCREEN` is ignored in JUCE 9 (removed from CMake). pluginval needs `--validate <path>`; `--output-dir` alone writes nothing.

Pending HITL: REAPER loads it, WebView editor renders, MIDI note-ons show in the editor.

## Answer

Pipeline works end to end. User confirmed in REAPER (2026-10-07): ShiftKey loads, WebView editor renders, MIDI note-ons from a MIDI item show in the editor. Build recipe in "Progress" above. Cross-track MIDI (send with MIDI enabled, audio None) needs no plugin change; the user wants it documented as the primary workflow, since MIDI and audio usually live on separate tracks.
