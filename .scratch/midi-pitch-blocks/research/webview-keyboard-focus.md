# WebView keyboard focus: getting DAW shortcuts back to REAPER (Windows)

Ticket: `issues/17-webview-keyboard-focus.md`. Builds on `research/juce8-webview-windows.md` §6.

## TL;DR

**Recommendation: hand focus back after each interaction.** On `pointerup` / `change`, JS calls a native function, and that function calls `getPeer()->grabFocus()` (Win32 `SetFocus` on the JUCE peer HWND). Keys then arrive in REAPER's own thread and message loop, the same way they do for any native JUCE plugin, and REAPER's normal pass-through applies (space = play/stop, and the "send all keyboard input to plug-in" toggle behaves as usual). The change is about 6 lines of C++ in `src/PluginEditor.cpp` and about 6 lines of JS in `ui/src/main.js`. It needs no JUCE patch and no synthetic keys.

Fallback if REAPER testing shows a gap: forward keys the iPlug2 way (JS `keydown`, then a native function, then `PostMessage(WM_KEYDOWN)` to our own HWND). Long-term upgrade: WebView2 `AllowHostInputProcessing`, which needs a JUCE patch.

## Why keys vanish (root cause)

- JUCE 9.0.3 creates the WebView2 controller as a child of the JUCE peer HWND, using `CreateCoreWebView2Controller((HWND) peer->getNativeHandle(), ...)` with no controller options (`external/JUCE/modules/juce_gui_extra/native/juce_WebBrowserComponent_windows.cpp:1058`).
- The focused render HWND belongs to the out-of-process `msedgewebview2.exe`. Keystrokes are queued to *that* process, so REAPER's message loop never sees them and REAPER cannot pass them through. Toggling "send all keyboard input to plug-in" changes nothing, because REAPER is never offered the key. (This is an inference from WebView2's process model. It is consistent with every report: it fails on Windows and works on macOS.)
- JUCE 9.0.3 still has no key handling in the WebView2 backend. A grep finds no `AcceleratorKeyPressed`, no `WM_KEY*` and no `ControllerOptions`. The only focus code is `focusGainedWithDirection -> MoveFocus` (line 500) and the `MoveFocusRequested` Tab handler (line 929).
- By contrast, a native JUCE peer that has focus: `WM_KEYDOWN`, then `doKeyDown`, which returns false if no component handles the key, then `forwardMessageToParent`, which calls `PostMessage(parent, ...)` (`juce_gui_basics/native/juce_Windowing_windows.cpp:3195, 3974-3994`). The key also passes through REAPER's GetMessage loop first. This is why native JUCE UIs don't have the problem.

## Evidence on mitigations

| Option | Verdict | Source |
|---|---|---|
| JS `document.activeElement.blur()` only | **No.** Win32 focus stays in the WebView2 HWND, so keys still go to Chromium (just to `<body>`). | Follows from the root cause above |
| JS triggers native `peer->grabFocus()` (focus hand-back) | **Recommended.** Uses public JUCE API. `HWNDComponentPeer::grabFocus` calls `SetFocus(hwnd)` (`juce_Windowing_windows.cpp:1622`). Nothing grabs focus back into the WebView: `ComponentPeer::handleFocusGain` (`juce_ComponentPeer.cpp:362`) only refocuses components with `getWantsKeyboardFocus()`, and neither `WebBrowserComponent`, its internal WebView2 component, nor `AudioProcessorEditor` sets that (grep finds no `setWantsKeyboardFocus` in `juce_gui_extra/misc|native` webview files or in `AudioProcessorEditor.cpp`). | JUCE source |
| WebView2 `AcceleratorKeyPressed` | **No for space.** A key counts as an accelerator only if Ctrl/Alt is held or the key "does not map to a character". Space and letters never fire it. JUCE also doesn't expose the controller, so this would need a JUCE patch. | [MS Learn: ICoreWebView2Controller](https://learn.microsoft.com/en-us/microsoft-edge/webview2/reference/win32/icorewebview2controller) |
| JS `keydown` → native → `PostMessage(WM_KEYDOWN)` to own HWND | **Works in iPlug2 (fallback).** iPlug2 injects a `keydown`/`keyup` listener (skipped when `activeElement.type == "text"`), sends it over `postMessage`, and C++ does `PostMessage((HWND)mView, WM_KEYDOWN, VK_SPACE, 0)`, **space only**. Drawbacks: synthetic keys (lParam 0, no key-up, modifier state comes from `GetKeyState` and not the event), and you must choose which keys to forward. | iPlug2 `IPlug/Extras/WebView/IPlugWebView_win.cpp:169-176`, `IPlugWebViewEditorDelegate.cpp:63-72` (master) |
| WebView2 `AllowHostInputProcessing` (`ICoreWebView2ControllerOptions4`, SDK 1.0.3351.48+) | **Best on paper, costly.** Input goes through the host app's message loop before WebView2, which is exactly REAPER's need. But JUCE would have to switch to `CreateCoreWebView2ControllerWithOptions`, which means patching `external/JUCE` and checking the SDK header version. Off by default. One WPF report says it can override keys meant for the page. Untested in plugins/REAPER. | [ControllerOptions4](https://learn.microsoft.com/zh-cn/microsoft-edge/webview2/reference/win32/icorewebview2controlleroptions4), [Rick Strahl, Aug 2025](https://weblog.west-wind.com/posts/2025/Aug/20/Using-the-new-WebView2-AllowHostInputProcessing-Keyboard-Mapping-Feature) |
| REAPER "send all keyboard input to plug-in" / action scope "Global" | **User-side only, unreliable here.** The toggle sits in the FX window "+" / title-bar menu. Setting a shortcut's scope to Global is reported to make space work in FX windows. Neither can help while the key stays in the WebView2 process (the Global scope mechanism is unverified, but worth a zero-code test). | [JUCE forum 52739](https://forum.juce.com/t/wierd-keypress-behaviour-blocks-full-vst-functionality-in-reaper/52739), [Vital forum](https://forum.vital.audio/t/preset-naming-in-reaper-space-bar-starts-daw-play/14416) (user reports) |
| JUCE fix | None. The last staff reply is from Oct 2024 ("plans to ease the usage of the WebView with keyboard shortcuts"). Users report Windows failures through Sept 2026. No Windows workaround is posted in the thread. | [JUCE forum 63987](https://forum.juce.com/t/fixing-webview-keyboard-focus-issue/63987) |

## Implementation sketch (recommended)

`src/PluginEditor.cpp`: pass the editor (or a `std::function<void()>`) into `makeOptions` and add:

```cpp
.withNativeFunction ("releaseFocus",
    [&editor] (const juce::Array<juce::var>&, juce::WebBrowserComponent::NativeFunctionCompletion complete)
    {
        if (auto* peer = editor.getPeer())
            peer->grabFocus();   // Win32 SetFocus(peer HWND): keys go back to REAPER's thread
        complete ({});
    })
```

`ui/src/main.js`:

```js
const releaseFocus = Juce.getNativeFunction("releaseFocus");
const typing = (el) => el.matches?.("input[type=text],input[type=number],textarea,[contenteditable]");
document.addEventListener("pointerup", (e) => { if (e.target.tagName !== "SELECT" && !typing(e.target)) releaseFocus(); });
document.addEventListener("change", (e) => { if (!typing(e.target)) releaseFocus(); });  // select picks, checkbox, slider end
```

- `<select>` is excluded on `pointerup` because grabbing focus while its popup is open would close it. Focus is released on `change` instead. If the user dismisses the popup without picking, focus stays in the WebView until the next click. That is acceptable. Add a `blur` listener if it bites.
- Cost: keyboard control inside the page (arrow-nudge on the slider) is lost after each click. The UI has no text fields today (`ui/index.html`: select, range, checkbox).
- macOS: `grabFocus` is harmless there.

**Acceptance test (REAPER, Release build):** click the slider, the select, and the checkbox, then press space after each. Transport should toggle. Also check that dblclick-reset on the slider still works and that slider drags are unaffected. Repeat with "send all keyboard input to plug-in" on: keys should then go to the plugin (and are dropped, which is expected).

**If the test fails** (for example, focus doesn't stick): add the iPlug2-style forwarder. In JS, `keydown` (when not typing) calls `forwardKey(e.keyCode)`. In C++, `PostMessage((HWND) getPeer()->getNativeHandle(), WM_KEYDOWN, vk, 0)`, which needs `<windows.h>` behind `JUCE_WINDOWS`. That is about 10 more lines.
