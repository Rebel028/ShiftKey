# Dependencies via vcpkg manifest instead of submodules

Type: task (AFK, build)
Status: resolved (2026-10-08)
Blocked by: 

## Question

User decision: replace the 4 git submodules (JUCE 9.0.3, signalsmith-stretch 1.4.0, signalsmith-linear 0.6.4, rubberband v4.0.0) with a vcpkg manifest (`vcpkg.json` + `builtin-baseline`). Missing or lagging ports → overlay ports in repo (`ports/`) pinned to our versions. fat1 / helmholtz stay vendored (patched sources). Build from WSL via `build.bat` keeps working; plugin output identical in behaviour; pluginval 10 + checks pass.

## Answer

**vcpkg:** not on the machine (no `VCPKG_ROOT`, no `C:\vcpkg`). I cloned it to `D:\SDKs\vcpkg` with Windows git and ran `bootstrap-vcpkg.bat -disableMetrics` (tool 2026-09-26). `builtin-baseline` = `2750401336fb7c95f6619657a46a7e798661341c`.

**Registry ports compared with ours. All four are overlay ports in `ports/`:**

| Dep | Registry | Ours | Why an overlay |
|---|---|---|---|
| juce | 8.0.7 (9 patches) | 9.0.3 | Registry is behind. Overlay is `vcpkg_from_github` 9.0.3 with no patches. JUCE's own `install()` is used with `JUCE_INSTALL_DESTINATION=share/juce` and `JUCE_TOOL_INSTALL_DIR=tools/juce`. juceaide gets built during configure. The LV2 helper is moved from `bin/` to `tools/juce/` (config fixup already rewrites that path). Windows x64 only. |
| rubberband | 4.0.0 port-version 2 | v4.0.0 | Registry port is `!(windows & static)`, builds with meson against sleef and libsamplerate, so it is a different DSP backend. Overlay builds `single/RubberBandSingle.cpp` as a static lib (`NOMINMAX _USE_MATH_DEFINES`) using its own small CMakeLists and exports `rubberband::rubberband`. |
| signalsmith-stretch | 1.1.0 (on signalsmith-dsp) | 1.4.0 | Registry is behind and uses a different dependency. Overlay is header-only and depends on signalsmith-linear. |
| signalsmith-linear | not in registry | 0.6.4 | Header-only overlay (`*.h` + `platform/`). |

**Triplet:** `x64-windows-static-md`. Our project uses the default `/MD`. JUCE modules are compiled inside our targets, and rubberband is the only prebuilt lib, so the runtimes match.

**Files changed:**
- New: `vcpkg.json`, `vcpkg-configuration.json` (`overlay-ports: ["ports"]`), `ports/{juce,rubberband,signalsmith-stretch,signalsmith-linear}/`.
- `CMakeLists.txt`: `find_package(JUCE CONFIG)`, `find_package(rubberband CONFIG)`, `find_path` for the signalsmith headers. The local `signalsmith-stretch` INTERFACE target (with `/bigobj`) stays. Links `rubberband::rubberband`.
- `build.bat`: `VCPKG_ROOT` defaults to `D:\SDKs\vcpkg`. Adds `-DCMAKE_TOOLCHAIN_FILE=%VCPKG_ROOT%\scripts\buildsystems\vcpkg.cmake -DVCPKG_TARGET_TRIPLET=x64-windows-static-md`.
- `ui/package.json` + `package-lock.json`: `@juce-framework/webview` previously pointed at `file:../external/JUCE/...`. It is now `^1.0.0` from npm. The `dist/` and `src/` are byte-identical to JUCE 9.0.3's copy.
- `README.md` build section updated.
- Submodules removed: deinit, `git rm` of the gitlinks, `.git/modules` deleted, `.gitmodules` deleted. Nothing is committed.
- `.gitignore` needs no change, because `vcpkg_installed/` sits under the already-ignored `build/`.

**Build times** (Release):
- Clean configure with the deps building for the first time: about 5.5 min total. The vcpkg install was 3.5 min, mostly JUCE/juceaide.
- With deps restored from the binary cache (`%LOCALAPPDATA%\vcpkg\archives`): the vcpkg step takes under 1 s.
- Incremental rebuild: 11 s.
- Clean Debug: about 12.7 min (rubberband debug variant plus a Debug compile).

**Checks:** all pass on a clean `build\Release`.
- `midi_check` and `layout_check` pass. `midi_check` also passes in Debug.
- `pitch_offset` output is identical to the pre-removal build and matches ticket 15/18: SS Default −2912, LowLat −988, RB Live +575/−2332, fat1, PSOLA. The known RB `insufficient data at output` log on 0→−12 is pre-existing.
- pluginval strictness 10 (`--skip-gui-tests`): SUCCESS.
- WebView2 is found (`D:/SDKs/WebView2/...1.0.3485.44`) and `WebView2LoaderStatic.lib` is linked.

**CLAUDE.md build section should say:** prereq vcpkg at `D:\SDKs\vcpkg` (or set `VCPKG_ROOT`); `build.bat` passes the vcpkg toolchain and triplet `x64-windows-static-md`; the first configure installs deps from `vcpkg.json` and the `ports/` overlays into `build\<Config>\vcpkg_installed`. Drop the line "`external/JUCE` shows as dirty from line-ending noise; ignore", because that submodule is gone. Bump a dep by editing `ports/<name>/vcpkg.json` version + SHA512 in its portfile.
