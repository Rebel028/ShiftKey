# ShiftKey — project rules for Claude Code

## Model split (project requirement)

- The main session (Fable) plans, decides, grills, and reviews.
- All code work — writing, editing, building, fixing, test runs — is executed by **Opus 5.5 subagents** (`Agent` tool, `model: "opus"`). The main session does not edit source files directly.
- Subagent prompts must carry the full context they need: ticket path, files to touch, build/validate commands below, and the acceptance check.

## Workflow

- Local tracker: `.scratch/midi-pitch-blocks/map.md` (wayfinder map), tickets in `issues/`, research in `research/`. One ticket per session; claim it first.
- Glossary: `CONTEXT.md`. Challenge new terms against it.
- Decisions go through `AskUserQuestion`, recommended option first. Batch independent questions (up to 4 per call); ask sequentially only when one answer changes the next.
- Any UI-affecting question comes with a clickable prototype (throwaway HTML, variants side by side) built before asking.
- Caveman (terse prose) + Ponytail (minimal code) modes are the default for this project.

## Build / validate (from WSL)

```
cmd.exe /c "cd /d D:\repos\Cpp\ShiftKey\ui && npm run build"   # UI bundle first
cmd.exe /c build.bat [Release|Debug]                       # MSVC via vcvars, Ninja
D:\SDKs\pluginval\pluginval.exe --strictness-level 10 --skip-gui-tests --validate %LOCALAPPDATA%\Programs\Common\VST3\ShiftKey.vst3
```

- Debug config loads the editor from `http://localhost:5173` (`npm run dev` in `ui/`).
- Commit through Windows git with `-F <msgfile>`; WSL git has no identity.
- Deps via vcpkg manifest (`vcpkg.json`, overlay ports in `ports/`, triplet `x64-windows-static-md`); vcpkg at `D:\SDKs\vcpkg` or `VCPKG_ROOT`. First configure per build dir installs deps into `build\<Config>\vcpkg_installed` (binary-cached after). Bump a dep: version in `ports/<name>/vcpkg.json` + SHA512 in its portfile. fat1/helmholtz stay vendored in `external/` (patched).
