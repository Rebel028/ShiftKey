# WebView keyboard focus: hand DAW shortcuts back

Type: research
Status: resolved (2026-10-08)
Blocked by: 

## Question

JUCE 9 WebView2 editor on Windows swallows keystrokes (space = REAPER play/stop etc.); no JUCE fix exists (see research/juce8-webview-windows.md). What mitigations work in practice — blur/focus handling in JS, forwarding keys via native function to the host window (PostMessage to parent HWND), WebView2 `AcceleratorKeyPressed`, REAPER "send all keys to plugin" toggle — and which is simplest and reliable in REAPER? Findings → `research/webview-keyboard-focus.md`.

## Answer

See `research/webview-keyboard-focus.md`. WebView2 focus lives in the `msedgewebview2.exe` render HWND, so keys never reach REAPER's loop; `AcceleratorKeyPressed` ignores space; JS blur alone does nothing. **Decision:** hand focus back — JS `pointerup`/`change` (skip text fields, open selects) → native `releaseFocus` → `getPeer()->grabFocus()`. ~6 lines `src/PluginEditor.cpp` + ~6 lines `ui/src/main.js`. Cost: no keyboard control of page widgets after click. Acceptance: in REAPER Release build, click each control then space → transport toggles; dblclick reset and drags still work. Later option: JUCE patch for WebView2 `AllowHostInputProcessing`.
