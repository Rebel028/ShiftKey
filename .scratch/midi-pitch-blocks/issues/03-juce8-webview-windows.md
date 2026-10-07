# JUCE 8 WebView2 editor on Windows via CMake

Type: research
Status: resolved
Blocked by: 

## Question

How to build a JUCE 8 plugin with a WebView2 editor using CMake on Windows: required CMake flags (NEEDS_WEB_BROWSER, NEEDS_WEBVIEW2, JUCE_WEBVIEW2_PACKAGE_LOCATION or NuGet fetch), WebView2 runtime detection/fallback, WebBrowserComponent::Options API (native integration, resource provider from BinaryData, dev-server URL for Vite hot reload), relays for parameters (WebSliderRelay etc.), native functions + events for custom JSON payloads, keyboard focus forwarding to host, and the official WebViewPluginDemo location. Cite JUCE docs/source. Output: minimal CMakeLists + C++ skeleton snippet.

## Answer

Full findings + minimal CMake/C++/JS skeleton: `research/juce8-webview-windows.md`.

- No VS2019 blocker. CMake: `juce_add_plugin(... NEEDS_WEBVIEW2 TRUE)` + defines `JUCE_WEB_BROWSER=1 JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1` (static → no loader DLL to ship). `NEEDS_WEB_BROWSER` is Linux-only.
- JUCE does not fetch the SDK. `FindWebView2.cmake` globs `%LOCALAPPDATA%\PackageManagement\NuGet\Packages` (or `-DJUCE_WEBVIEW2_PACKAGE_LOCATION=<dir>`, set before `juce_add_plugin`). Pinned 1.0.3485.44.
- Runtime missing → JUCE silently falls back to IE backend (no native integration). Check `WebBrowserComponent::areOptionsSupported(opts)` at editor creation and show a "install WebView2" message. Always `withUserDataFolder(tempDir)` in plugins.
- Resource root `https://juce.backend/`; JS side `window.__JUCE__.backend.{emitEvent,addEventListener}`, `initialisationData`. Native functions run on message thread. JUCE 9.0.1+ ships `@juce-framework/webview` on npm (TypeScript) — use it with JUCE 9.0.3.
- Relays: `WebSliderRelay/WebToggleButtonRelay/WebComboBoxRelay` + `Web*ParameterAttachment` to APVTS params. Structured data (Layouts, curves) → native functions + events with JSON.
- Dev: `goToURL("http://localhost:5173/")` with matching `allowedOrigin`; release `goToURL(getResourceProviderRoot())` from BinaryData. `emitEventIfBrowserIsVisible` asserts before JS framework loads → guard with a "ready" event from JS.
- **Keyboard focus: no Windows fix exists in JUCE** (forum threads open as of 2026-09). Mitigation = UI design: avoid needing keyboard in the editor; blur/`giveAwayKeyboardFocus` after clicks; document "click the DAW to get shortcuts back". Fog item.
- Demo: `examples/Plugins/WebViewPluginDemo.h`.
