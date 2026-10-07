# JUCE 8 toolchain requirements vs this machine

Type: research
Status: resolved
Blocked by: 

## Question

Facts on machine: VS2019 Build Tools MSVC 14.29.30133, bundled CMake 3.20.21032501, Ninja bundled, git for Windows, WSL2 Ubuntu 20.04 driving cmd.exe. Determine: JUCE 8.x minimum CMake version and MSVC/VS version, whether CMake 3.20 is too old (suspected: JUCE 8 needs 3.22+), the recommended way to get a newer CMake on Windows (winget/installer/pip cmake), Windows 10 SDK requirement, and whether JUCE should be vendored as git submodule or fetched via FetchContent/CPM. Cite JUCE's CMake API doc and release notes. Output: exact install list.

## Answer

Full findings: `research/toolchain-requirements.md`.

- Bundled CMake 3.20 **cannot** build JUCE (needs ≥ 3.22; Signalsmith needs ≥ 3.24). Install CMake 4.4.4: `winget install --id Kitware.CMake --exact --scope machine` → `C:\Program Files\CMake\bin\cmake.exe`.
- VS2019 / MSVC 14.29 is supported by JUCE 8.0.15 and JUCE 9.0.3 (README + BREAKING_CHANGES). C++17. Keep Ninja + vcvars64 flow.
- Use **JUCE 9.0.3** (2026-09-28), git submodule pinned at tag. Same minimums as 8.x.
- Windows 10 SDK 19041 on this machine is fine (no stated minimum).
- WebView2: JUCE finds the `Microsoft.Web.WebView2` NuGet package under `%LOCALAPPDATA%\PackageManagement\NuGet\Packages` (override `JUCE_WEBVIEW2_PACKAGE_LOCATION`). Install via PowerShell `Install-Package Microsoft.Web.WebView2 -Scope CurrentUser -RequiredVersion 1.0.3485.44`. CMake: `NEEDS_WEBVIEW2 TRUE`, define `JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1`.
- **ASIO SDK download not needed**: headers bundled since JUCE 8.0.11 under "Steinberg ASIO License OR GPLv3". `JUCE_ASIO=1` suffices. VST3 SDK 3.8.0 bundled, MIT.
- pluginval v1.0.4: `pluginval.exe --strictness-level 10 --skip-gui-tests --timeout-ms 60000 --output-dir <dir> "<plugin>.vst3"`.
