# Building on Apple Silicon (macOS)

Status: **pending verification**. Nothing here has been run on a Mac yet. The steps were written for macOS 26.5.1 with Xcode 26.2 on an arm64 Mac that has no other developer tools installed. Ticket: `.scratch/midi-pitch-blocks/issues/29-macos-build-prep.md`.

The output is an arm64-only VST3 and an AU. Universal binaries, notarization and Developer ID signing are not covered.

## 1. Xcode

Xcode 26.2 is already installed. Make it the active toolchain, run its first-launch setup and accept the licence:

```sh
sudo xcode-select -s /Applications/Xcode.app
sudo xcodebuild -runFirstLaunch
sudo xcodebuild -license accept
clang --version            # Apple clang 17.x expected
```

## 2. Homebrew and tools

Install Homebrew (see https://brew.sh), then:

```sh
brew install cmake ninja node
cmake --version            # needs >= 3.24
```

Nothing else is needed. The overlay ports (`ports/`) build with CMake only. Rubber Band is a single-file build with no meson and no pkg-config, and JUCE only uses pkg-config on Linux. vcpkg's bootstrap needs `curl`, `zip`, `unzip` and `tar`, and macOS already has them.

## 3. vcpkg

Do a full clone, not `--depth 1`: the manifest's `builtin-baseline` has to be in the history.

```sh
git clone https://github.com/microsoft/vcpkg ~/vcpkg
~/vcpkg/bootstrap-vcpkg.sh -disableMetrics
export VCPKG_ROOT=~/vcpkg   # build.sh uses $HOME/vcpkg by default
```

## 4. Pitchwing engine (optional)

To include the [Pitchwing](https://github.com/Rebel028/Pitchwing) engine, clone it next to this repo so CMake finds it at `../Pitchwing`:

```sh
cd ..                       # the folder that holds ShiftKey/
git clone https://github.com/Rebel028/Pitchwing Pitchwing
cd ShiftKey
```

If you skip this, ShiftKey builds without it. To switch it off explicitly, add `-DSHIFTKEY_PITCHWING=OFF` to the configure line in `build.sh`. Pitchwing has its own Mac notes in [Pitchwing/docs/apple-silicon.md](../../Pitchwing/docs/apple-silicon.md) (sibling checkout). They cover the Apple Clang 16.0.0 `-ffast-math` `#error` in signalsmith-linear's `fft.h`. ShiftKey never sets `-ffast-math`, and Xcode 26.2's clang is newer than the affected version, so that check should not trigger.

## 5. Build

```sh
cd ui && npm ci && npm run build && cd ..   # UI bundle first; CMake lists ui/dist files
./build.sh Release                          # or Debug (Debug loads the UI from npm run dev at localhost:5173)
```

`build.sh` configures `build/<Config>` with Ninja, triplet `arm64-osx` and `-DCMAKE_OSX_ARCHITECTURES=arm64`, then builds. The first configure builds the dependencies into `build/<Config>/vcpkg_installed`, which takes a few minutes, mostly juceaide. After the build, JUCE ad-hoc signs the bundles if they are unsigned and copies them to:

- `~/Library/Audio/Plug-Ins/VST3/ShiftKey.vst3`
- `~/Library/Audio/Plug-Ins/Components/ShiftKey.component`

Pass `-DSHIFTKEY_COPY_PLUGIN=OFF` to skip the copy step.

`build.sh` passes `--allow-unsupported` to vcpkg because `ports/juce/vcpkg.json` still declares `"supports": "windows & x64"`.

## 6. Verify

```sh
build/Release/layout_check_artefacts/Release/layout_check   # offline checks, as on Windows
build/Release/midi_check
auval -v aumf Shky Rb28                                     # AU validation (type aumf = MusicEffect)
```

pluginval: download the macOS build from https://github.com/Tracktion/pluginval/releases, unzip it, then run:

```sh
pluginval.app/Contents/MacOS/pluginval --strictness-level 10 --skip-gui-tests \
    --validate ~/Library/Audio/Plug-Ins/VST3/ShiftKey.vst3
```

Then load the plugin in REAPER (VST3 and AU) and in Logic (AU only). Check that the editor opens, MIDI notes trigger Blocks, and keys typed while the editor has focus still reach the host.

If Logic or REAPER rejects the bundle as damaged or unsigned, re-sign it ad hoc:

```sh
codesign --force --deep -s - ~/Library/Audio/Plug-Ins/Components/ShiftKey.component
codesign --force --deep -s - ~/Library/Audio/Plug-Ins/VST3/ShiftKey.vst3
```

## 7. What to report back

1. `sw_vers`, `clang --version` and `cmake --version`.
2. The CMake configure output, especially the `Pitchwing: ...` status line, any vcpkg port failures (the full `build/Release/vcpkg-manifest-install.log` if a port fails) and any CMake warnings.
3. The first compiler or linker error, if any, with the 20 lines around it.
4. The results of layout_check, midi_check, auval and pluginval (pass/fail and the failing test).
5. Host results: whether the plugin loads and the editor shows the UI, and whether MIDI drives pitch.

## Known unknowns

- None of the vcpkg overlay ports (juce, rubberband, signalsmith-stretch, signalsmith-linear) has been built on `arm64-osx`. The juce port is marked Windows-only, which build.sh works around.
- Rubber Band's single-file build uses vDSP on Apple. `CMakeLists.txt` links `-framework Accelerate` to `rubberband::rubberband`, but this is untested.
- The AU has never been built or validated. Its type comes from JUCE's default for a MIDI-input effect: `kAudioUnitType_MusicEffect` (`aumf`).
- The WKWebView editor is untested: resource provider, native functions and keyboard focus (ticket 17's `releaseFocus` is written for WebView2).
- Presets and settings go to `juce::File::userApplicationDataDirectory`, which is `~/Library` on macOS, so `~/Library/ShiftKey/{Layouts,Shapes,settings.json}`. That is not `~/Library/Application Support` and has not been reviewed.
- Code signing beyond JUCE's automatic ad-hoc signature and notarization are not covered.
- Pitchwing has not been built inside ShiftKey on macOS.
