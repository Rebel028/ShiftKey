# Toolchain requirements: JUCE on this Windows machine (VST3 + Standalone/ASIO, WebView2 editor)

Researched 2026-10-07 against primary sources only (JUCE GitHub, Kitware, Microsoft Learn, Steinberg, Tracktion). Machine facts (VS2019 Build Tools / MSVC 14.29 / bundled CMake 3.20 / Ninja / Git) were given as verified and not re-checked.

## Summary

- **CMake 3.20 is too old.** JUCE 8.0.15 and 9.0.x both hard-require **CMake >= 3.22** (`cmake_minimum_required(VERSION 3.22)` in JUCE's top-level CMakeLists.txt; README; docs/CMake API.md). Install a newer CMake (winget `Kitware.CMake` -> `C:\Program Files\CMake\bin\cmake.exe`).
- **VS2019 / MSVC 14.29 is fine.** JUCE's stated minimum on `master` (9.0.3) and at tag 8.0.15 is "Visual Studio 2019 (Windows 10 version 1607)". No VS2019 deprecation notice exists in BREAKING_CHANGES.md. C++17 required (C++20 only if you opt into Windows MIDI Services).
- **"JUCE 8 latest" is 8.0.15 (2026-07-21) but the current major is JUCE 9: 9.0.3 (2026-09-28).** Same CMake/VS/C++ minimums for both. Pick 9.0.3 unless you have a reason to stay on 8.
- **ASIO SDK: no download needed.** Since JUCE 8.0.11 the ASIO headers are vendored in JUCE under a Steinberg-ASIO-License OR GPLv3 dual license; `JUCE_ASIO=1` uses them by default.
- **VST3 SDK: bundled in JUCE (3.8.0), now MIT-licensed** (Steinberg dropped GPLv3/proprietary dual licensing). No separate download or license signing.
- **WebView2: needs the `Microsoft.Web.WebView2` NuGet package on the build machine** (JUCE's `NEEDS_WEBVIEW2` looks in `%USERPROFILE%\AppData\Local\PackageManagement\NuGet\Packages`), plus the WebView2 Runtime at run time (preinstalled on Windows 11; nearly all Windows 10).
- **Windows SDK:** neither JUCE nor the WebView2 Win32 docs state a minimum SDK version; the Windows 10 SDK that ships with the VS2019 "Desktop development with C++" workload is what JUCE's own VS2019 support implies. Exact installed SDK version on this machine: unknown (not verified).
- **pluginval:** v1.0.4 (2024-12-04), `pluginval_Windows.zip`. Run `pluginval.exe --strictness-level 10 --skip-gui-tests --output-dir <dir> "<plugin>.vst3"`.

## 1. JUCE version, CMake, MSVC, C++ standard

| Fact | Value | Source |
|---|---|---|
| Latest JUCE release | **9.0.3**, published 2026-09-28 | https://api.github.com/repos/juce-framework/JUCE/releases/latest |
| Latest JUCE 8.x | **8.0.15**, published 2026-07-21 (9.0.0 shipped the same day) | https://api.github.com/repos/juce-framework/JUCE/releases |
| Tag commits | 9.0.3 = `be29c81492b6151c8ea8d14c840e1311963b3a83`; 8.0.15 = `91ad83ae34a81e0833b1a2b0866f54846370ae53` | https://api.github.com/repos/juce-framework/JUCE/git/ref/tags/9.0.3 , .../tags/8.0.15 |
| Minimum CMake | **3.22** — `cmake_minimum_required(VERSION 3.22)` (line 33, both master and 8.0.15); README: "Version 3.22 or higher is required."; CMake API.md: "All project types require CMake 3.22 or higher." | https://github.com/juce-framework/JUCE/blob/master/CMakeLists.txt , https://github.com/juce-framework/JUCE/blob/master/README.md , https://github.com/juce-framework/JUCE/blob/master/docs/CMake%20API.md |
| When 3.22 became the floor | BREAKING_CHANGES.md, Version 7.0.7: "The minimum supported CMake version is now 3.22." | https://github.com/juce-framework/JUCE/blob/master/BREAKING_CHANGES.md |
| Minimum Windows toolchain | README (master, 9.0.3): "Windows: Visual Studio 2019 (Windows 10 version 1607)". Identical line in README at tag 8.0.15. BREAKING_CHANGES.md 8.0.1: "Since JUCE 8, the minimum build requirement has been Visual Studio 2019." | https://github.com/juce-framework/JUCE/blob/master/README.md , https://github.com/juce-framework/JUCE/blob/8.0.15/README.md , https://github.com/juce-framework/JUCE/blob/master/BREAKING_CHANGES.md |
| VS2019 deprecation notice? | **None found.** BREAKING_CHANGES.md 9.0.0 says only "The minimum supported compilers and deployment targets have been updated, with the new minimums listed in the top level README" — and that README still lists VS2019. CHANGE_LIST 8.0.12 "Made Visual Studio 2026 the default in the Projucer" (Projucer default, not a CMake/MSVC floor). | https://github.com/juce-framework/JUCE/blob/master/BREAKING_CHANGES.md , https://github.com/juce-framework/JUCE/blob/master/CHANGE_LIST.md |
| C++ standard | README (9.0.3): "C++ Standard: 17 (20 when building with JUCE_USE_WINDOWS_MIDI_SERVICES enabled)". README 8.0.15: "C++ Standard: 17". BREAKING_CHANGES 7.0.3: "The minimum supported C++ standard is now C++17". | same README links; https://github.com/juce-framework/JUCE/blob/master/BREAKING_CHANGES.md |
| Deployment target | "Windows 10 version 1607 (x86_64, x86, Arm64, Arm64EC)" | https://github.com/juce-framework/JUCE/blob/master/README.md |
| CMake 4.x still generates for VS2019 | "Visual Studio 16 2019" generator documented in CMake 4.4.4; `-A x64`; default toolset v142. CMake 4.0 only removed platform-in-name for VS 2015/2017 generators and `cmake_minimum_required` < 3.5 (JUCE is 3.22, fine). | https://cmake.org/cmake/help/latest/generator/Visual%20Studio%2016%202019.html , https://cmake.org/cmake/help/latest/release/4.0.html |

Verdict: **CMake 3.20 fails JUCE's `cmake_minimum_required`; VS2019 (MSVC 14.29) passes.** Ninja from the VS bundle is fine (JUCE states no Ninja minimum).

JUCE 9.0.0 Windows-relevant breaking change worth knowing: "Multi-touch is now disabled on Windows by default" (opt in via `PluginEditor::usesWindowsMultiTouch()`); Drawable no longer inherits Component; new lunasvg-based SVG parser. None affect toolchain. https://github.com/juce-framework/JUCE/blob/master/BREAKING_CHANGES.md

## 2. Windows SDK requirement (JUCE + WebView2)

- JUCE: **no explicit Windows SDK version is documented** in README, CMakeLists.txt, CMake API.md, or BREAKING_CHANGES.md. The only Windows build floor stated is "Visual Studio 2019 (Windows 10 version 1607)". JUCE's `CMakeLists.txt` only pulls `FindCppwinrt` / `FindWindowsMIDIServices` when `NEEDS_WINDOWS_MIDI_SERVICES` is set (JUCEUtils.cmake ~line 310-322), which we are not using. Sources: https://github.com/juce-framework/JUCE/blob/master/README.md , https://github.com/juce-framework/JUCE/blob/master/extras/Build/CMake/JUCEUtils.cmake
- WebView2 (Microsoft): machine-setup doc says "Install Visual Studio 2015 or later"; the Win32 get-started doc says to "Modify Windows SDK Version to use the Win10 SDK" only for "older versions of Visual Studio". No numeric SDK minimum is stated. Supported OS: Windows 10 / Windows 11. Sources: https://learn.microsoft.com/en-us/microsoft-edge/webview2/how-to/machine-setup , https://learn.microsoft.com/en-us/microsoft-edge/webview2/get-started/win32
- WebView2 **runtime** (end user): "The Evergreen WebView2 Runtime will be included as part of the Windows 11 operating system"; "The vast majority of Windows 10 devices have the WebView2 Runtime installed already". Minimum runtime to instantiate is 86.0.616.0. Sources: https://learn.microsoft.com/en-us/microsoft-edge/webview2/concepts/distribution , https://learn.microsoft.com/en-us/microsoft-edge/webview2/concepts/versioning
- WebView2 **SDK** (build machine): NuGet `Microsoft.Web.WebView2`, latest stable 1.0.4258.31 (2026-09-28). JUCE's `FindWebView2.cmake` suggests pinning `1.0.3485.44`. Sources: https://www.nuget.org/packages/Microsoft.Web.WebView2 , https://github.com/juce-framework/JUCE/blob/master/extras/Build/CMake/FindWebView2.cmake
- Conclusion: the Windows 10 SDK installed with the VS2019 C++ workload is sufficient as far as any primary source states. **Which SDK version is actually installed on this machine is unknown** — check `dir "C:\Program Files (x86)\Windows Kits\10\Include"`.

### How JUCE wires WebView2 in CMake

From docs/CMake API.md (`JUCE_WEBVIEW2_PACKAGE_LOCATION`, `NEEDS_WEBVIEW2`) and `FindWebView2.cmake`:

- Pass `NEEDS_WEBVIEW2 TRUE` to `juce_add_plugin`. JUCE then `find_package(WebView2 REQUIRED)` and links `WebView2LoaderStatic.lib` from `<pkg>/build/native/x64/`.
- Default search dir: `%USERPROFILE%\AppData\Local\PackageManagement\NuGet\Packages\*Microsoft.Web.WebView2*`; override with `-DJUCE_WEBVIEW2_PACKAGE_LOCATION=<dir containing the Microsoft.Web.WebView2.<ver> folder>`.
- Compile defs on the target: `JUCE_WEB_BROWSER=1 JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1` (the latter implies `JUCE_USE_WIN_WEBVIEW2=1`; module header: "you must statically link against WebView2LoaderStatic.lib, otherwise dynamic loading will be used"). Then construct `WebBrowserComponent` with `Options::Backend::webview2`.
- JUCE's own warning text gives the install commands (PowerShell):
  ```powershell
  Register-PackageSource -provider NuGet -name nugetRepository -location https://www.nuget.org/api/v2
  Install-Package Microsoft.Web.WebView2 -Scope CurrentUser -RequiredVersion 1.0.3485.44 -Source nugetRepository
  ```
  Sources: https://github.com/juce-framework/JUCE/blob/master/extras/Build/CMake/FindWebView2.cmake , https://github.com/juce-framework/JUCE/blob/master/modules/juce_gui_extra/juce_gui_extra.h , https://github.com/juce-framework/JUCE/blob/master/docs/CMake%20API.md . PowerShell `Install-Package -Scope CurrentUser/-RequiredVersion/-Source` semantics: https://learn.microsoft.com/en-us/powershell/module/packagemanagement/install-package . If the NuGet provider is missing: `Install-PackageProvider -Name NuGet -Force` (https://learn.microsoft.com/en-us/powershell/module/packagemanagement/install-packageprovider).

## 3. Getting CMake >= 3.22 on Windows

Latest CMake: **4.4.4** (https://cmake.org/download/). Options, cleanest first:

1. **winget (recommended)** — package id `Kitware.CMake`; the manifest's machine-scope installer is the Kitware MSI (`InstallerType: wix`, `Scope: machine`, `Custom: ADD_CMAKE_TO_PATH=System`), so PATH is set system-wide. Portable zip variants also exist in the same manifest.
   ```cmd
   winget install --id Kitware.CMake --exact --scope machine --accept-source-agreements --accept-package-agreements
   ```
   Resulting path: `C:\Program Files\CMake\bin\cmake.exe` (MSI `INSTALL_ROOT`; `[INSTALL_ROOT]bin` is what the MSI appends to system PATH). Open a **new** cmd.exe after install. Sources: https://github.com/microsoft/winget-pkgs/tree/master/manifests/k/Kitware/CMake , https://github.com/microsoft/winget-pkgs/blob/master/manifests/k/Kitware/CMake/4.4.4/Kitware.CMake.installer.yaml , https://github.com/Kitware/CMake/blob/master/Utilities/Release/WiX/patch_path_env.xml
2. **Kitware MSI directly** (same bits, no winget): https://github.com/Kitware/CMake/releases/download/v4.4.4/cmake-4.4.4-windows-x86_64.msi — silent: `msiexec /i cmake-4.4.4-windows-x86_64.msi ADD_CMAKE_TO_PATH=System /qn`. Zip alternative (no install, no PATH): https://github.com/Kitware/CMake/releases/download/v4.4.4/cmake-4.4.4-windows-x86_64.zip . Source: https://cmake.org/download/
3. **pip** — `pip install cmake` (PyPI 4.4.4, Windows x64 wheels; puts `cmake.exe` in the Python `Scripts` dir). Only if a Windows Python already exists (unknown on this machine). Source: https://pypi.org/project/cmake/
4. **Visual Studio installer** — not an option for 3.22+: the VS2019 Build Tools bundle is pinned at 3.20 (observed). Microsoft's doc only says "C++ CMake tools for Windows is installed as part of the Desktop development with C++ workload" and does not document per-VS-version CMake versions. Upgrading to VS2022 Build Tools would bring a newer bundled CMake, but is a much bigger change than installing CMake. Source: https://learn.microsoft.com/en-us/cpp/build/cmake-projects-in-visual-studio

Note from JUCE docs: "You should always use a CMake that's newer than your build toolchain" (CMake API.md) — another reason to install 4.4.x rather than exactly 3.22.

Invocation from the existing WSL -> cmd.exe + vcvars64.bat flow (Ninja from the VS bundle is already on PATH after vcvars64):
```cmd
call "C:\Program Files (x86)\Microsoft Visual Studio\2019\BuildTools\VC\Auxiliary\Build\vcvars64.bat"
"C:\Program Files\CMake\bin\cmake.exe" -S D:\repos\Cpp\ShiftKey -B D:\repos\Cpp\ShiftKey\build -G Ninja -DCMAKE_BUILD_TYPE=Release
"C:\Program Files\CMake\bin\cmake.exe" --build D:\repos\Cpp\ShiftKey\build
```
(Use the full path so the VS-bundled 3.20 earlier on PATH is never picked up.)

## 4. Vendoring JUCE: submodule vs FetchContent vs CPM

What JUCE's own docs say (docs/CMake API.md "Getting Started"):
- "The simplest way to include JUCE in your project is to add JUCE as a subdirectory of your project, and to include the line `add_subdirectory(JUCE)`".
- Examples: "copy one of these subdirectories out of the JUCE repo, add JUCE as a submodule, and uncomment the call to `add_subdirectory`".
- Alternative: install JUCE and `find_package(JUCE CONFIG REQUIRED)`.
- **FetchContent and CPM are not mentioned anywhere in JUCE's docs**; `examples/CMake/AudioPlugin/CMakeLists.txt` offers only `find_package(JUCE CONFIG REQUIRED)` or `add_subdirectory(JUCE)` "perhaps as a submodule".
  Sources: https://github.com/juce-framework/JUCE/blob/master/docs/CMake%20API.md , https://github.com/juce-framework/JUCE/blob/master/examples/CMake/AudioPlugin/CMakeLists.txt

Recommendation for this project (one dev machine, builds driven from WSL via cmd.exe, Git for Windows present): **git submodule pinned to the release tag**, which is exactly JUCE's documented path and keeps `add_subdirectory(JUCE)` trivial.
```bash
git submodule add https://github.com/juce-framework/JUCE.git JUCE
git -C JUCE checkout 9.0.3        # or 8.0.15
git add JUCE && git commit -m "Vendor JUCE 9.0.3"
```

If you prefer no submodule, FetchContent works since JUCE is a plain `add_subdirectory` project. CMake's docs advise pinning to a commit hash ("it is advisable to use a hash for GIT_TAG rather than a branch or tag name") — https://cmake.org/cmake/help/latest/module/FetchContent.html :
```cmake
include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        be29c81492b6151c8ea8d14c840e1311963b3a83   # 9.0.3
    GIT_SHALLOW    TRUE)
FetchContent_MakeAvailable(JUCE)
```
(`GIT_SHALLOW TRUE` is a plain ExternalProject git option; drop it if a shallow fetch of a bare hash fails against GitHub.) CPM is a third-party wrapper over FetchContent; not needed. The submodule is the ponytail choice: zero extra CMake, no network at configure time.

## 5. ASIO

- Module option (juce_audio_devices.h): `JUCE_ASIO` default 0 — "Enables ASIO audio devices (MS Windows only). IMPORTANT: Turning this on will cause your program to depend on source files from the ASIO SDK from Steinberg, so your resulting program must adhere to the license terms of those files. By default, this option will use the bundled ASIO headers distributed alongside JUCE."
- `JUCE_ASIO_USE_EXTERNAL_SDK` default 0 — "If you need to supply your own version of this header ... you must also ensure that the file `iasiodrv.h` from the SDK can be located via your project's header include paths." This is the only case where `target_include_directories(<target> PRIVATE <ASIO_SDK>/common)` is needed.
  Source: https://github.com/juce-framework/JUCE/blob/master/modules/juce_audio_devices/juce_audio_devices.h
- Bundled since 8.0.11: BREAKING_CHANGES.md "Enabling JUCE_ASIO will now default to using bundled ASIO sources."; CHANGE_LIST 8.0.11 "Included the ASIO SDK source files directly (GPLv3 license)". Files: `modules/juce_audio_devices/native/asio/{asio.h,asiosys.h,iasiodrv.h,LICENSE.txt}`.
  Sources: https://github.com/juce-framework/JUCE/blob/master/BREAKING_CHANGES.md , https://github.com/juce-framework/JUCE/blob/master/CHANGE_LIST.md , https://github.com/juce-framework/JUCE/tree/master/modules/juce_audio_devices/native/asio
- License of the bundled files (LICENSE.txt): "This Software Development Kit is licensed under the terms of the Steinberg ASIO License, or alternatively under the terms of the General Public License (GPL) Version 3." JUCE SBOM: `"licenseDeclared": "LicenseRef-Steinberg-ASIO OR GPL-3.0-only"`, ASIO SDK 2.3.
  Sources: https://github.com/juce-framework/JUCE/blob/master/modules/juce_audio_devices/native/asio/LICENSE.txt , https://github.com/juce-framework/JUCE/blob/master/JUCE.spdx.json
- Steinberg's statement (press release 2025-10-15): ASIO moved "from a sole proprietary license option to a dual licensing model, which includes both proprietary and open-source licenses" with "GPLv3 licensing for its ASIO technology". https://ocl-steinberg-live.steinberg.net/_storage/asset/808575/storage/master/Press%20Release%20-%202025-10-15%20-%20OBS%20Partnership-%20EN.pdf
- Official SDK download (only needed for `JUCE_ASIO_USE_EXTERNAL_SDK`): https://www.steinberg.net/asiosdk -> redirects (HTTP 302) to https://download.steinberg.net/sdk_downloads/ASIO-SDK_2.3.4_2025-10-15.zip . The "not redistributable, must download from Steinberg" premise is **outdated**: the headers are now redistributed inside JUCE under GPLv3-or-Steinberg-license. Practical consequence: if the plugin is built under JUCE's AGPLv3 option the GPLv3 ASIO terms are compatible; a closed-source build must instead satisfy the Steinberg ASIO License terms (read `LICENSE.txt` in the bundled folder / the SDK zip). JUCE's own licensing: AGPLv3 or commercial (https://github.com/juce-framework/JUCE/blob/master/LICENSE.md).

CMake usage for this project:
```cmake
target_compile_definitions(MyPlugin PUBLIC JUCE_ASIO=1 JUCE_WEB_BROWSER=1 JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1)
```
(CMake API.md: module options "can be set on a target-by-target basis in CMake, via `target_compile_definitions`".)

## 6. VST3 SDK

- Bundled: JUCE SBOM lists "VST3 SDK" version **3.8.0**, "Vendored at modules/juce_audio_processors_headless/format_types/VST3_SDK", `licenseDeclared: MIT`. `JUCE_UPSTREAM.txt` there: "Upstream: https://github.com/steinbergmedia/vst3sdk" with two clang-tidy-only modifications. `juce_set_vst3_sdk_path()` exists only to override with your own copy; not needed.
  Sources: https://github.com/juce-framework/JUCE/blob/master/JUCE.spdx.json , https://github.com/juce-framework/JUCE/tree/master/modules/juce_audio_processors_headless/format_types/VST3_SDK , https://github.com/juce-framework/JUCE/blob/master/docs/CMake%20API.md
- License: the bundled `LICENSE.txt` is "MIT License, Copyright (c) 2025, Steinberg Media Technologies GmbH". Steinberg's vst3sdk README: "VST 3 SDK is under MIT license ... Licensing under GPLv3 and the Steinberg proprietary license is no longer available."
  Sources: https://github.com/juce-framework/JUCE/blob/master/modules/juce_audio_processors_headless/format_types/VST3_SDK/LICENSE.txt , https://github.com/steinbergmedia/vst3sdk/blob/master/README.md
- So the "VST3 GPLv3 dual license" question is moot: MIT is compatible with both AGPLv3 and commercial JUCE use. No Steinberg license agreement to sign for VST3. (Trademark/logo usage guidelines are a separate PDF in the same folder.)

## 7. pluginval

- Latest release: **v1.0.4**, published 2024-12-04. Windows binary: https://github.com/Tracktion/pluginval/releases/download/v1.0.4/pluginval_Windows.zip (also what `releases/latest/download/pluginval_Windows.zip` redirects to, verified). Source: https://api.github.com/repos/Tracktion/pluginval/releases/latest
- Strictness: "--strictness-level [1-10] Sets the strictness level to use. A minimum level of 5 (also the default) is recommended for compatibility. Higher levels include longer, more thorough tests such as fuzzing." README: "5 being generally recognised as the lowest level for host compatibility". Exit code 0 = pass, 1 = fail. Sources: https://github.com/Tracktion/pluginval/blob/develop/Source/CommandLine.cpp , https://github.com/Tracktion/pluginval/blob/develop/README.md
- Options present in v1.0.4's option table: `--strictness-level, --random-seed, --timeout-ms, --verbose, --skip-gui-tests, --data-file, --output-dir, --output-filename, --repeat, --randomise, --sample-rates, --block-sizes, --vst3validator`, plus `--validate <path>` (optional if the path is last). `--validate-in-process` appears in docs/"Adding pluginval to CI.md" but **not** in v1.0.4's `CommandLine.cpp` option table — omit it. Source: https://github.com/Tracktion/pluginval/blob/v1.0.4/Source/CommandLine.cpp
- Commands (cmd.exe), download + run at level 10 (use 5 for a quick gate):
  ```cmd
  powershell -Command "[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12; Invoke-WebRequest https://github.com/Tracktion/pluginval/releases/download/v1.0.4/pluginval_Windows.zip -OutFile pluginval.zip"
  powershell -Command "Expand-Archive pluginval.zip -DestinationPath D:\tools\pluginval"
  D:\tools\pluginval\pluginval.exe --strictness-level 10 --skip-gui-tests --timeout-ms 60000 --output-dir D:\repos\Cpp\ShiftKey\build\pluginval "D:\repos\Cpp\ShiftKey\build\MyPlugin_artefacts\Release\VST3\MyPlugin.vst3"
  if %ERRORLEVEL% neq 0 exit /b 1
  ```
  Drop `--skip-gui-tests` for a full run on the desktop (it exists for headless CI). Source for the Windows download snippet: https://github.com/Tracktion/pluginval/blob/develop/docs/Adding%20pluginval%20to%20CI.md

## Install checklist (beyond what is already on the machine)

Already present and sufficient: VS2019 Build Tools / MSVC 14.29, Ninja (VS bundle), Git for Windows, Windows 10 SDK from the C++ workload (version unverified).

1. **CMake >= 3.22 (install 4.4.4)** — required; the bundled 3.20 cannot configure JUCE.
   ```cmd
   winget install --id Kitware.CMake --exact --scope machine --accept-source-agreements --accept-package-agreements
   "C:\Program Files\CMake\bin\cmake.exe" --version
   ```
   (Fallback without winget: `msiexec /i cmake-4.4.4-windows-x86_64.msi ADD_CMAKE_TO_PATH=System /qn` from https://github.com/Kitware/CMake/releases/download/v4.4.4/cmake-4.4.4-windows-x86_64.msi)
2. **JUCE source** — as a submodule at the release tag (no system install):
   ```bash
   cd /mnt/d/repos/Cpp/ShiftKey && git submodule add https://github.com/juce-framework/JUCE.git JUCE && git -C JUCE checkout 9.0.3
   ```
3. **WebView2 SDK NuGet package** (build-time, for `NEEDS_WEBVIEW2 TRUE` + static `WebView2LoaderStatic.lib`), PowerShell on Windows:
   ```powershell
   [Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
   Install-PackageProvider -Name NuGet -Force          # only if 'NuGet' provider is missing
   Register-PackageSource -provider NuGet -name nugetRepository -location https://www.nuget.org/api/v2
   Install-Package Microsoft.Web.WebView2 -Scope CurrentUser -RequiredVersion 1.0.3485.44 -Source nugetRepository
   ```
   Lands in `%USERPROFILE%\AppData\Local\PackageManagement\NuGet\Packages\Microsoft.Web.WebView2.1.0.3485.44\` — JUCE's default search path. (A newer version such as 1.0.4258.31 also works; JUCE's find script just globs `*Microsoft.Web.WebView2*` and warns if more than one is present.)
4. **WebView2 Runtime** (run-time only) — already on Windows 11 and most Windows 10; verify via registry key `HKLM\SOFTWARE\WOW6432Node\Microsoft\EdgeUpdate\Clients\{F3017226-FE2A-4295-8BDF-00C3A9A7E4C5}\pv`, else install the Evergreen bootstrapper from https://developer.microsoft.com/microsoft-edge/webview2#download-the-webview2-runtime.
5. **pluginval v1.0.4** — unzip `pluginval_Windows.zip` (URL above) to e.g. `D:\tools\pluginval`.

Not needed: ASIO SDK download (bundled in JUCE >= 8.0.11), VST3 SDK download (bundled, MIT), any new compiler, clang, Python, or CPM.

Unknowns (not verifiable from primary sources / not checked on the machine): exact Windows 10 SDK version installed; whether winget is present on this host (if not, use the MSI); whether a Windows Python exists (irrelevant if winget/MSI is used).
