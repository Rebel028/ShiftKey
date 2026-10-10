# CI

Two GitHub Actions workflows in `.github/workflows/`. Windows x64 only.

## build.yml

Runs on every push (any branch), every pull request, manual dispatch, and as a reusable workflow (`workflow_call`) from `release.yml`.

Steps on `windows-latest`:

1. Clone vcpkg at the manifest's `builtin-baseline` and bootstrap it.
2. Restore the vcpkg binary cache (`files` provider in `$RUNNER_TEMP/vcpkg-cache`, stored with `actions/cache`, key = hash of `vcpkg.json`, `vcpkg-configuration.json`, `ports/**`).
3. Download the `Microsoft.Web.WebView2` NuGet package (version in `WEBVIEW2_VERSION`) and extract it to `$RUNNER_TEMP/WebView2/Microsoft.Web.WebView2.<ver>/`.
4. Node 20: `npm ci && npm run build` in `ui/` (CMake needs `ui/dist/*` at configure).
5. MSVC env (`ilammy/msvc-dev-cmd`), then:

   ```
   cmake -S . -B build/Release -G Ninja -DCMAKE_BUILD_TYPE=Release
     -DCMAKE_TOOLCHAIN_FILE=$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake
     -DVCPKG_TARGET_TRIPLET=x64-windows-static-md
     -DJUCE_WEBVIEW2_PACKAGE_LOCATION=$RUNNER_TEMP/WebView2
     -DSHIFTKEY_PITCHWING=ON|OFF -DPITCHWING_DIR=<workspace>/pitchwing
   cmake --build build/Release
   ```

   The vcpkg cache is saved right after configure, so a failed compile still keeps the deps.
6. Run `layout_check` and `midi_check` (non-zero exit fails the job). `pitch_offset` is built but not run.
7. Upload `ShiftKey.vst3` as artifact `ShiftKey-vst3-<short sha>` (Actions run page → Artifacts; unzip to get the `ShiftKey.vst3/` bundle).

## release.yml

Runs on push to `master` that touches `CMakeLists.txt`, or manual dispatch.

1. `version` job reads `project(ShiftKey VERSION x.y.z)` from `CMakeLists.txt`. If tag `vx.y.z` already exists on the remote, it logs "version unchanged, nothing to release" and the other jobs are skipped.
2. `build` job calls `build.yml`.
3. `release` job zips the bundle to `ShiftKey-vx.y.z-win64-vst3.zip` and runs `gh release create vx.y.z --target <commit> --generate-notes`, which creates the tag and the GitHub Release with the zip attached.

## How to release

Bump `project(ShiftKey VERSION ...)` in `CMakeLists.txt`, commit, push to `master`. The release appears under GitHub → Releases.

## Secrets

- `GITHUB_TOKEN` (built in; `contents: write` in `release.yml` only).
- `PITCHWING_TOKEN` (optional): see below. `release.yml` calls `build.yml` with `secrets: inherit`, since reusable workflows get no secrets otherwise.

## Pitchwing engine in CI

Pitchwing (MIT-licensed) lives in the private repo `Rebel028/pitchwing`. If the repository secret `PITCHWING_TOKEN` exists, `build.yml` checks it out to `<workspace>/pitchwing` and configures with `-DSHIFTKEY_PITCHWING=ON -DPITCHWING_DIR=...`. Without the secret the checkout step is skipped and the build uses `-DSHIFTKEY_PITCHWING=OFF` (engine disabled), as before.

`GITHUB_TOKEN` cannot do this: it is scoped to the repository running the workflow, so it cannot read another private repo, even one with the same owner.

Set up the token:

1. GitHub → Settings → Developer settings → Personal access tokens → Fine-grained tokens → Generate new token.
2. Resource owner: your account. Repository access: Only select repositories → `pitchwing`.
3. Permissions: Repository → Contents: Read-only (Metadata: Read-only is added automatically). Nothing else.
4. Pick an expiry (e.g. 90 days or 1 year) and note it: once it expires the checkout step fails until the secret is replaced.
5. In the ShiftKey repo: Settings → Secrets and variables → Actions → New repository secret, name `PITCHWING_TOKEN`, value = the token.

Pull requests from forks never receive secrets, so they build without Pitchwing. The artifact name (`ShiftKey-vst3-<short sha>`) and release zip name do not change; check the Configure log line `Pitchwing: ...` to see whether the engine was included.

## Known gaps

- First run is slow (JUCE and rubberband ports build from source) until the vcpkg cache is warm. A change to `vcpkg.json` or `ports/` makes a new cache key (falls back to the newest older cache).
- A release push also triggers `build.yml`, so the commit builds twice.
- Manual dispatch of `release.yml` from a non-`master` branch tags that branch's commit.
- `COPY_PLUGIN_AFTER_BUILD TRUE` is hardcoded in `CMakeLists.txt`, so CI also copies the bundle into the runner's `%LOCALAPPDATA%\Programs\Common\VST3` (harmless). JUCE has no cache variable to override it.
- No macOS job. No pluginval run.
- Untested until the first push to GitHub.
