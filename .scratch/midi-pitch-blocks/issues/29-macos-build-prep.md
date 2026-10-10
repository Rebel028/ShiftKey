# macOS / Apple Silicon build prep

Type: task (AFK build prep, HITL verification on the user's Mac)
Status: pending verification (2026-10-10)
Blocked by: user's Mac run (macOS 26.5.1, Xcode 26.2, no dev tools yet)

## Question

Make ShiftKey buildable on Apple Silicon (VST3 + AU) without breaking the Windows build. No Mac here, so mac-side steps are untested.

## Answer

**CMake (`CMakeLists.txt`):**
- `FORMATS VST3 AU`. JUCE's `_juce_get_platform_plugin_kinds` adds AU only on Darwin and drops it elsewhere, so no `if(APPLE)` is needed.
- AU main type is not set: JUCE defaults a `NEEDS_MIDI_INPUT`, non-synth, non-MIDI-effect plugin to `kAudioUnitType_MusicEffect` (`aumf`). `BUNDLE_ID` falls back to `com.Rebel028.ShiftKey`.
- `option(SHIFTKEY_COPY_PLUGIN ON)` feeds `COPY_PLUGIN_AFTER_BUILD`. CI passes `-DSHIFTKEY_COPY_PLUGIN=OFF`.
- `VST3_COPY_DIR "$ENV{LOCALAPPDATA}/..."` moved to `if(WIN32) set_directory_properties(JUCE_VST3_COPY_DIR ...)`. On macOS `LOCALAPPDATA` is empty and would give `/Programs/Common/VST3`. The JUCE defaults there are `~/Library/Audio/Plug-Ins/{VST3,Components}`.
- `if(APPLE)`: `rubberband::rubberband` gets the INTERFACE link `-framework Accelerate`. `RubberBandSingle.cpp` defines `HAVE_VDSP` on `__APPLE__`, and the overlay port's static lib carries no link. JUCE's `juce_audio_basics` already links Accelerate for ShiftKey, but `pitch_offset` (no JUCE) would fail to link without it.
- Left unchanged, because JUCE ignores them off Windows: `NEEDS_WEBVIEW2` (read only under `elseif(WIN32)`), `JUCE_WEBVIEW2_PACKAGE_LOCATION` (read only by FindWebView2), `JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING` (read only by `juce_WebBrowserComponent_windows.cpp`), and `/bigobj` (MSVC-guarded). `JUCE_WEB_BROWSER` defaults to 1 in `juce_gui_extra.h` and is set explicitly too. The `Backend::webview2` and `withWinWebView2Options` calls in `PluginEditor.cpp` compile on all platforms and are ignored off Windows; macOS uses WKWebView, which provides the resource provider.

**`build.sh`:** Darwin-arm64 only. Uses `VCPKG_ROOT` (default `~/vcpkg`), Ninja, `arm64-osx`, `-DCMAKE_OSX_ARCHITECTURES=arm64` and `-DVCPKG_INSTALL_OPTIONS=--allow-unsupported`. The last one is a shortcut because `ports/juce/vcpkg.json` says `"supports": "windows & x64"`. Changing the port would change its ABI hash, which would rebuild JUCE locally and invalidate the CI cache.

**Docs:** `docs/apple-silicon.md` covers setup from zero, verification (auval, pluginval, REAPER and Logic) and what to report. README gets a short note.

**Windows check (2026-10-10):** `build.bat Release` OK. It reconfigured; ninja had no work because no compile definitions changed, and the copy destination in `build.ninja` is still `%LOCALAPPDATA%/Programs/Common/VST3`. pluginval strictness 10 `--skip-gui-tests`: SUCCESS (`Rebel028: ShiftKey v0.1.0`). Configure-only in `build\NoPW` with `-DSHIFTKEY_COPY_PLUGIN=OFF -DSHIFTKEY_PITCHWING=OFF` OK: the cache holds both OFF, and there is no copy step in `build.ninja`.

## Untested assumptions (verify on the Mac)

1. vcpkg builds all four overlay ports on `arm64-osx` with `--allow-unsupported`. The juce portfile's `bin/JUCE-9.0.3` → `tools/juce` rename assumes JUCE installs `juce_lv2_helper` on macOS (its CMake only skips iOS and Android).
2. juceaide builds and runs natively during the juce port configure.
3. The Accelerate link fixes the vDSP symbols for `pitch_offset`, and ShiftKey links cleanly.
4. JUCE builds the AU with Ninja (not the Xcode generator), and it passes `auval -v aumf Shky Rb28`.
5. JUCE's post-build ad-hoc signing (`checkBundleSigning.cmake`) is enough for REAPER and Logic.
6. The WKWebView editor works: resource provider, `__JUCE__` native functions, the `sk` event, and keyboard focus. `releaseFocus` / `grabFocus` were written for WebView2 (ticket 17).
7. Preset and settings paths: `userApplicationDataDirectory` is `~/Library` on macOS, giving `~/Library/ShiftKey/...`. This is not reviewed; Application Support may be preferable.
8. Apple Clang 17 compiles the vendored fat1 and helmholtz code, signalsmith and Pitchwing without errors. There is no `-ffast-math` anywhere, so the signalsmith-linear Apple Clang 16.0.0 `#error` should not fire.
9. Pitchwing builds as a subdirectory on macOS (see Pitchwing `docs/apple-silicon.md`).
10. The Homebrew `node` version (newer than CI's 20) builds the Vite UI.

## Note 2026-10-10: CI Pitchwing

Windows CI (`build.yml`) now checks out private `Rebel028/pitchwing` and builds with `SHIFTKEY_PITCHWING=ON` when repo secret `PITCHWING_TOKEN` (fine-grained PAT, Contents read) exists; otherwise OFF as before. Setup in `docs/ci.md`. No macOS CI job yet.

CI 2026-10-10: `release.yml` merged into `build.yml` (release = gated job after build on master); builds run only on build-input paths (`docs/ci.md`). A future macOS job goes into `build.yml`.
