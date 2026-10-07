# JUCE 8 WebView2 plugin editor on Windows (CMake + Ninja + MSVC 2019)

Researched 2026-10-07 against primary sources only (JUCE GitHub repo at tag `8.0.15` and `master`, Microsoft Learn, nuget.org, forum.juce.com). Every claim is cited. "unknown" means no primary source found.

Note on versions: JUCE `master` is now JUCE 9 (tags 9.0.0 - 9.0.3 exist; latest 8.x tag is `8.0.15`). All file links below default to `8.0.15`; where 9.x differs it is called out.

## Summary

- WebView UIs were introduced in **JUCE 8.0.0** ("Added support for WebView based UIs", CHANGE_LIST.md). Minimum Windows compiler for JUCE 8 is **Visual Studio 2019**, C++17 - so MSVC 14.29 (VS2019 Build Tools) is in spec.
- CMake: `juce_add_plugin(... NEEDS_WEBVIEW2 TRUE)` + `target_compile_definitions(... JUCE_WEB_BROWSER=1 JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1)`. JUCE does **not** download the WebView2 SDK; `FindWebView2.cmake` globs `*Microsoft.Web.WebView2*` under `JUCE_WEBVIEW2_PACKAGE_LOCATION` (default `%USERPROFILE%\AppData\Local\PackageManagement\NuGet\Packages`) and links `build/native/x64/WebView2LoaderStatic.lib`. JUCE's own message pins **1.0.3485.44**.
- Runtime: Evergreen WebView2 Runtime must exist on the user machine (shipped with Win11, nearly all Win10). If environment creation fails JUCE **silently falls back to the IE (MSHTML) backend**; there is no JUCE API to detect this - use `WebBrowserComponent::areOptionsSupported(options)` (static, JUCE) or the MS registry key / `GetAvailableCoreWebView2BrowserVersionString`.
- Resource provider root on Windows is `https://juce.backend/`; JS gets it via `getBackendResourceAddress()`. Native integration lives under `window.__JUCE__.backend` (`emitEvent`, `addEventListener`) plus `window.__JUCE__.initialisationData`.
- Frontend npm package: JUCE 8.x ships `juce-framework-frontend` (plain JS, `modules/juce_gui_extra/native/javascript`, consumed via `file:` path); JUCE 9.0.1+ replaced it with the published TypeScript package `@juce-framework/webview`.
- Relays `WebSliderRelay/WebToggleButtonRelay/WebComboBoxRelay` + `Web*ParameterAttachment(RangedAudioParameter&, relay, UndoManager*)` connect APVTS params to JS `getSliderState/getToggleState/getComboBoxState`.
- Dev server: demo uses `http://localhost:3000/` (not 5173; port is just a string you pass to `goToURL` and as `allowedOrigin`). Hot reload is the dev server's job; JUCE adds nothing.
- Keyboard focus: **no JUCE fix exists** (JUCE staff: "We do have plans to ease the usage of the WebView with keyboard shortcuts", Oct 2024; thread still open Sept 2026). There is no `withKeyboardFocus` option; Windows backend has no `AcceleratorKeyPressed` handling.
- **No VS2019-specific blocker found** in primary sources. Only caveat: the official demo PIP lists exporters `vs2022, vs2026` (Projucer only; irrelevant for CMake).

---

## 1. CMake and compile definitions

### `juce_add_plugin` options (docs/CMake API.md)

Verbatim from https://github.com/juce-framework/JUCE/blob/8.0.15/docs/CMake%20API.md :

> `NEEDS_WEB_BROWSER` - On Linux, JUCE may or may not need to link to Webkit depending on the compile definitions that are set on a JUCE target. By default, we don't link Webkit because you might not need it, but if you get linker or include errors that reference Webkit, just set this argument to `TRUE`.

> `NEEDS_WEBVIEW2` - On Windows, JUCE may or may not need to link to WebView2 depending on the compile definitions that are set on a JUCE target. By default, we don't link WebView2 because you might not need it, but if you get linker or include errors that reference WebView2, just set this argument to `TRUE`.

> #### `JUCE_WEBVIEW2_PACKAGE_LOCATION`
> You can ask JUCE to link the WebView2 library statically to your target on Windows, by specifying the `NEEDS_WEBVIEW2` option when creating your target. In this case JUCE will search for the WebView2 package on your system. The default search location is `%userprofile%\AppData\Local\PackageManagement\NuGet\Packages`. This location can be overriden by specifying this option. The provided location should contain the `*Microsoft.Web.WebView2*` directory.

`NEEDS_WEB_BROWSER` only affects Linux (it sets `JUCE_WEB_BROWSER=$<BOOL:...>` and links webkit; see `_juce_link_optional_libraries` in https://github.com/juce-framework/JUCE/blob/8.0.15/extras/Build/CMake/JUCEUtils.cmake). On Windows it is a no-op; `JUCE_WEB_BROWSER` defaults to 1 anyway (juce_gui_extra.h).

The CMake doc is identical between 8.0.15 and master for these sections (diffed).

### How JUCE finds the WebView2 SDK (no auto-download)

https://github.com/juce-framework/JUCE/blob/8.0.15/extras/Build/CMake/FindWebView2.cmake (identical to master except licence URL):

```cmake
if(JUCE_WEBVIEW2_PACKAGE_LOCATION)
    set(initial_search_dir ${JUCE_WEBVIEW2_PACKAGE_LOCATION})
else()
    set(initial_search_dir "$ENV{USERPROFILE}/AppData/Local/PackageManagement/NuGet/Packages")
endif()
file(GLOB subdirs "${initial_search_dir}/*Microsoft.Web.WebView2*")
...
find_path(WebView2_root_dir build/native/include/WebView2.h HINTS ${search_dir})
set(WebView2_include_dir "${WebView2_root_dir}/build/native/include")
...  # arch = arm64 | x64 | x86 from CMAKE_SYSTEM_PROCESSOR / CMAKE_SIZEOF_VOID_P
set(WebView2_library "${WebView2_root_dir}/build/native/${WebView2_arch}/WebView2LoaderStatic.lib")
```

Expected on-disk layout (what the script needs):
```
<JUCE_WEBVIEW2_PACKAGE_LOCATION>/
  Microsoft.Web.WebView2.1.0.3485.44/      <- any dir matching *Microsoft.Web.WebView2*
    build/native/include/WebView2.h
    build/native/x64/WebView2LoaderStatic.lib
```
If several matching dirs exist it warns and takes the first glob hit. `JUCEUtils.cmake` then does `find_package(WebView2 REQUIRED)` and `target_link_libraries(${target} PRIVATE juce::juce_webview2)` when `NEEDS_WEBVIEW2` is set.

The "not found" message JUCE prints (same file) gives the official install recipe and pinned version:
```
> Register-PackageSource -provider NuGet -name nugetRepository -location https://www.nuget.org/api/v2
> Install-Package Microsoft.Web.WebView2 -Scope CurrentUser -RequiredVersion 1.0.3485.44 -Source nugetRepository
```
That PowerShell path lands in the default search dir. JUCE staff noted on the forum that "instructions embedded inside our CMake find script ... may not be working anymore" and PowerShell users must pass `-Source nugetRepository` (https://forum.juce.com/t/juce8-windows-webview2/61576).

Script-friendly alternative with `nuget.exe` (NuGet CLI reference https://learn.microsoft.com/en-us/nuget/reference/cli-reference/cli-ref-install : `-OutputDirectory` "Specifies the folder in which packages are installed", `-Version` "Specifies the version of the package to install", `-ExcludeVersion` "Installs the package to a folder named with only the package name"):
```
nuget.exe install Microsoft.Web.WebView2 -Version 1.0.3485.44 -OutputDirectory D:\deps\nuget
```
produces `D:\deps\nuget\Microsoft.Web.WebView2.1.0.3485.44\build\native\...`, which satisfies the glob. Then `-DJUCE_WEBVIEW2_PACKAGE_LOCATION=D:/deps/nuget`. The same pattern (nuget install into `${CMAKE_BINARY_DIR}/packages` via `execute_process`, then set `JUCE_WEBVIEW2_PACKAGE_LOCATION`) is what users report working on the forum (https://forum.juce.com/t/juce8-windows-webview2/61576).

nuget.org package page: https://www.nuget.org/packages/Microsoft.Web.WebView2 (latest 1.0.4258.31 as of 2026-09-28; whether newer SDKs than 1.0.3485.44 compile with JUCE 8.0.15: unknown, untested in sources).

### Config macros (modules/juce_gui_extra/juce_gui_extra.h)

https://github.com/juce-framework/JUCE/blob/8.0.15/modules/juce_gui_extra/juce_gui_extra.h

> `JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING` Enables the use of the Microsoft Edge (Chromium) WebView2 browser on Windows. If using the Projucer, the Microsoft.Web.WebView2 package will be added to the project solution if this flag is enabled. If you are building using CMake you will need to manually add the package via the NuGet package manager. Using this flag requires statically linking against WebView2LoaderStatic.lib, which at this time is only available through the NuGet package, but is missing in VCPKG. In addition to enabling this macro, you will need to use the WebBrowserComponent::Options::Backend::webview2 option when instantiating the WebBrowserComponent.

```cpp
#ifndef JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING
 #define JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING 0
#else
 #define JUCE_USE_WIN_WEBVIEW2 1        // static implies JUCE_USE_WIN_WEBVIEW2
#endif
```

> `JUCE_USE_WIN_WEBVIEW2` ... If the WITH_STATIC_LINKING variant of this flag is also set, you must statically link against WebView2LoaderStatic.lib, otherwise dynamic loading will be used. See more about dynamic linking in the documentation of WebBrowserComponent::Options::WinWebView2::withDLLLocation().

Dynamic mode = JUCE `LoadLibraryA("WebView2Loader.dll")` (or `withDLLLocation` path) + `GetProcAddress("CreateCoreWebView2EnvironmentWithOptions")` at runtime (juce_WebBrowserComponent_windows.cpp, `createWebViewHandle`). For a VST3 you would have to ship `WebView2Loader.dll` next to / findable by the host - static is the sane choice and is what the official demo uses (`moduleFlags: ... JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1`, WebViewPluginDemo.h).

`JUCE_WEB_BROWSER_RESOURCE_PROVIDER_AVAILABLE` is only 1 on Windows when `JUCE_USE_WIN_WEBVIEW2` is set (juce_WebBrowserComponent.h line ~40) - without it `withResourceProvider` does not even exist.

### Version that introduced it
CHANGE_LIST.md, "Version 8.0.0: ... Added support for WebView based UIs" - https://github.com/juce-framework/JUCE/blob/8.0.15/CHANGE_LIST.md . (7.0.6 "Improved WebView support" and 6.0.0 "latest webview components on ... Windows" refer to the plain `WebBrowserComponent`, not the native-integration/relay API.)

### Compiler requirements
README.md at 8.0.15 (https://github.com/juce-framework/JUCE/blob/8.0.15/README.md): "C++ Standard: 17; Windows: Visual Studio 2019 (Windows 10 version 1607)". CMake 3.22+ (CMake API.md). JUCE CMake sets `cxx_std_17`; no `MSVC_VERSION` gate anywhere in JUCEUtils.cmake / JUCEModuleSupport.cmake (grepped). Microsoft: WebView2 dev requires "Visual Studio 2015 or later" and "Most of the WebView2 samples were created and tested using Visual Studio 2019" (https://learn.microsoft.com/en-us/microsoft-edge/webview2/how-to/machine-setup).

---

## 2. Runtime: WebView2 Evergreen requirement, fallback, detection

Microsoft (https://learn.microsoft.com/en-us/microsoft-edge/webview2/concepts/distribution):
- "The Evergreen WebView2 Runtime will be included as part of the Windows 11 operating system." "The vast majority of Windows 10 devices have the WebView2 Runtime installed already ... A small number of Windows 10 devices don't have the WebView2 Runtime installed."
- "A production release of a WebView2 app can only use the WebView2 Runtime as the backing web platform, not Microsoft Edge." (Edge Stable is not a substitute.)
- Detect: `pv (REG_SZ)` under `HKLM\SOFTWARE\WOW6432Node\Microsoft\EdgeUpdate\Clients\{F3017226-FE2A-4295-8BDF-00C3A9A7E4C5}` (64-bit, per-machine) or `HKCU\Software\Microsoft\EdgeUpdate\Clients\{F3017226-FE2A-4295-8BDF-00C3A9A7E4C5}` (per-user); must exist and be > 0.0.0.0. Or call `GetAvailableCoreWebView2BrowserVersionString` and check for `nullptr`.
- Install if missing: bootstrapper `MicrosoftEdgeWebview2Setup.exe /silent /install` (online, ~2 MB) or the standalone `MicrosoftEdgeWebView2RuntimeInstallerX64.exe /silent /install` (offline). Download page: https://developer.microsoft.com/microsoft-edge/webview2#download-the-webview2-runtime
- Static loader: "The `WebView2Loader` code needs to be shipped with the app. This can be done by statically linking `WebView2Loader.lib` into the app binaries" - which is what `WebView2LoaderStatic.lib` does, so a static JUCE VST3 ships no extra DLL.

JUCE behaviour when the runtime is missing (https://github.com/juce-framework/JUCE/blob/8.0.15/modules/juce_gui_extra/native/juce_WebBrowserComponent_windows.cpp):
```cpp
auto WebBrowserComponent::Impl::createAndInitPlatformDependentPart (...)
{
    if (options.getBackend() == WebBrowserComponent::Options::Backend::webview2)
    {
       #if JUCE_USE_WIN_WEBVIEW2
        if (auto constructed = Platform::WebView2::tryConstruct (impl.owner, options, userScripts))
            return constructed;
       #endif
    }
    return std::make_unique<Platform::Win32WebView> (impl.owner, options.getUserAgent());   // IE / MSHTML
}
```
`tryConstruct` calls `createWebViewHandle`, which returns empty if `CreateCoreWebView2EnvironmentWithOptions` fails. Header doc (juce_WebBrowserComponent.h): "...will attempt to use the Chrome based Edge WebView, and fall back to IE in case of failure." and `withBackend`: "JUCE will silently fallback to the default backend if the selected backend is not supported."

Detection from JUCE code: `static bool WebBrowserComponent::areOptionsSupported (const Options&)` - on Windows returns true for webview2 only if `createWebViewHandle(options)` succeeds (same .cpp). There is no runtime-missing callback. JUCE does not call `GetAvailableCoreWebView2BrowserVersionString` itself (grepped: absent). With the IE fallback, the resource provider / native integration silently does not work, so check `areOptionsSupported` before constructing and show a "install WebView2 runtime" page otherwise.

Forum data point: a user saw IE instead of WebView2 on Win10 until adding `withUserDataFolder(tempDirectory)` (https://forum.juce.com/t/ie-is-still-loading-instead-of-webview2-on-windows-10/63829). Matches the header doc: "In plugin projects you may find it necessary to use this option ... Otherwise WebView2 may function incorrectly due to being denied access to the default user data location."

---

## 3. `WebBrowserComponent::Options` and the JS side

Source: https://github.com/juce-framework/JUCE/blob/8.0.15/modules/juce_gui_extra/misc/juce_WebBrowserComponent.h (Doxygen: https://docs.juce.com/master/classWebBrowserComponent_1_1Options.html)

| Option | Signature / doc (verbatim where quoted) |
|---|---|
| `withBackend(Backend)` | `enum class Backend { defaultBackend, ie, webview2 }`. "JUCE will silently fallback to the default backend if the selected backend is not supported." |
| `withWinWebView2Options(WinWebView2)` | `WinWebView2::withDLLLocation(const File&)` "custom location for the WebView2Loader.dll that is not a part of the standard system DLL search paths" (dynamic mode only); `withUserDataFolder(const File&)` "In plugin projects you may find it necessary to use this option and specify a location such as File::SpecialLocationType::tempDirectory. Otherwise WebView2 may function incorrectly due to being denied access to the default user data location."; `withStatusBarDisabled()`; `withBuiltInErrorPageDisabled()`; `withBackgroundColour(Colour)` "must either be fully opaque or fully transparent". |
| `withNativeIntegrationEnabled(bool = true)` | "This injects data and function objects under `window.__JUCE__.backend` through which scripts running in the WebBrowserComponent can send events to the backend and call registered native functions. You should only enable native integrations if you have full control over the content loaded into the component." |
| `withResourceProvider(ResourceProvider, std::optional<String> allowedOriginIn = nullopt)` | `using ResourceProvider = std::function<std::optional<Resource>(const String& url)>`; `struct Resource { std::vector<std::byte> data; String mimeType; }`. "Requests sent to WebBrowserComponent::getResourceProviderRoot() + "resource.path" will invoke the provider with the path "/resource.path". If you call goToURL with the value returned by getResourceProviderRoot, your resource provider will receive a request for the resource "/" for which you will typically want to return the contents of your index.html. You can also specify an optional allowedOriginIn parameter ... E.g. if you specify "http://localhost:3000", then a script loaded from such a local development server will be able to access resources such as getResourceProviderRoot() + "live_data.bin". Allowing external origins is handy for development, but is a potential security risk in publicly released binaries." Only compiled when `JUCE_WEB_BROWSER_RESOURCE_PROVIDER_AVAILABLE`. |
| `getResourceProviderRoot()` (static) | juce_WebBrowserComponent.cpp: Windows/Android `"https://juce.backend/"`, macOS/iOS/Linux `"juce://juce.backend/"`. Windows impl registers `AddWebResourceRequestedFilter(L"*", COREWEBVIEW2_WEB_RESOURCE_CONTEXT_ALL)` and intercepts URIs containing `https://juce.backend`, answers with `Content-Type: <mimeType>` and, if `allowedOrigin` set, `Access-Control-Allow-Origin: <origin>`. |
| `withUserScript(StringRef)` | "Adds a Javascript code that will be evaluated before any other resource is loaded but after the JUCE backend definitions become available, hence the specified script can rely on the presence of `window.__JUCE__.backend`." |
| `withInitialisationData(StringRef name, const var&)` | "Ensures that there will be a Javascript Array under `window.__JUCE__.initialisationData.name` and that it will contain the value provided here. The initialisation data is injected prior to loading any resource. Multiple values added for the same name will all be available in the Array." |
| `withNativeFunction(const Identifier&, NativeFunction)` | `using NativeFunction = std::function<void(const Array<var>& args, NativeFunctionCompletion complete)>`; `NativeFunctionCompletion = std::function<void(var)>` "Can be called from any thread." The callback "is always called on the message thread." |
| `withEventListener(const Identifier& eventId, NativeEventListener)` | `NativeEventListener = std::function<void(var)>`. "Registers a NativeEventListener that receives events sent to the specified eventId." JS side: `window.__JUCE__.backend.emitEvent(eventId, { x: 2, y: 6 });` |
| `withKeepPageLoadedWhenBrowserIsHidden()` | "keep the web page alive when the WebBrowserComponent is not visible." |
| `withOptionsFrom(OptionsBuilder&)` | used by relays / `WebControlParameterIndexReceiver` to append their own options. |
| `withWebViewLifetimeListener`, `withUserAgent`, `withAppleWkWebViewOptions`, `withLinuxWkWebViewOptions` (9.x only) | present; not Windows-relevant. |

Component methods: `goToURL(const String&, const StringArray* headers = nullptr, const MemoryBlock* postData = nullptr)`, `evaluateJavascript(const String&, EvaluationCallback = nullptr)` (callback on message thread), `emitEventIfBrowserIsVisible(const Identifier&, const var&)` - 8.0.15 doc: "The event is emitted by the JUCE Javascript framework, hence this function will fail if the framework isn't loaded yet ... you should only call this function after the first page has finished loading, i.e. after the first call to pageFinishedLoading()." JS receives it via `window.__JUCE__.backend.addEventListener(eventId, (obj) => ...)` / `removeEventListener(token)`. Virtuals to override: `pageAboutToLoad(const String& newURL) -> bool` (return false to block navigation), `pageFinishedLoading`, `pageLoadHadNetworkError`, `newWindowAttemptingToLoad`, `windowCloseRequest`.

### JS package

JUCE 8.x: `modules/juce_gui_extra/native/javascript/index.js`, `package.json` = `{ "name": "juce-framework-frontend", "version": "7.0.7" }` (https://github.com/juce-framework/JUCE/blob/8.0.15/modules/juce_gui_extra/native/javascript/). Not on npm; the demo consumes it as `"juce-framework-frontend": "file:../../../modules/juce_gui_extra/native/javascript"` (https://github.com/juce-framework/JUCE/blob/8.0.15/examples/Plugins/WebViewPluginDemoGUI/package.json). Exports: `getNativeFunction, getSliderState, getToggleState, getComboBoxState, getBackendResourceAddress, ControlParameterIndexUpdater`.

JUCE 9.0.1+: "Added a new TypeScript npm package for WebView integration" (CHANGE_LIST.md). Package `@juce-framework/webview` at `modules/juce_gui_extra/native/typescript/webview-interop` (https://github.com/juce-framework/JUCE/blob/master/modules/juce_gui_extra/native/typescript/webview-interop/README.md): "npm install @juce-framework/webview ... You need to use a frontend version that matches the one expected by the backend. This is checked by an assertion on the C++ side and a warning log message on the JavaScript side". Same function names.

Low-level contract (index.js, 8.0.15):
- `getNativeFunction(name)` warns if `name` not in `window.__JUCE__.initialisationData.__juce__functions`, returns `f(...args) -> Promise` that does `window.__JUCE__.backend.emitEvent("__juce__invoke", { name, params, resultId })`.
- `getSliderState(name)` requires `name` in `initialisationData.__juce__sliders` (likewise `__juce__toggles`, `__juce__comboBoxes`); the state object listens on event id = name and emits on the same id.
- `getBackendResourceAddress(path)`: `"https://juce.backend/" + path` when `initialisationData.__juce__platform[0]` is `"windows"` or `"android"`, else `"juce://juce.backend/" + path`.
- Raw API: `window.__JUCE__.backend.emitEvent(id, payload)`, `window.__JUCE__.backend.addEventListener(id, cb) -> token`, `removeEventListener(token)`, `window.__JUCE__.initialisationData.<name>` (Array).

---

## 4. Parameter relays and attachments

Relays (https://github.com/juce-framework/JUCE/blob/8.0.15/modules/juce_gui_extra/misc/juce_WebControlRelays.h): `WebSliderRelay (StringRef nameIn)`, `WebToggleButtonRelay (StringRef nameIn)`, `WebComboBoxRelay (StringRef nameIn)`, each `: public OptionsBuilder<WebBrowserComponent::Options>, private WebViewLifetimeListener`. Doc: "Creating a relay will ensure that a Javascript object under the provided name will be available in the specified WebBrowserComponent's context. Use the frontend framework's getSliderState function with the same name to get a hold of this object." Attach with `.withOptionsFrom(relay)`. Relays must be constructed **before** the `WebBrowserComponent` (member order). Doc example (8.0.15): `import * as Juce from "juce-framework-frontend"; const sliderState = Juce.getSliderState("cutoffSlider");`

Attachments (https://github.com/juce-framework/JUCE/blob/8.0.15/modules/juce_audio_processors/utilities/juce_ParameterAttachments.h):
```cpp
WebSliderParameterAttachment       (RangedAudioParameter& parameterIn, WebSliderRelay& sliderStateIn,       UndoManager* undoManager = nullptr);
WebToggleButtonParameterAttachment (RangedAudioParameter& parameterIn, WebToggleButtonRelay& ...,            UndoManager* undoManager = nullptr);
WebComboBoxParameterAttachment     (RangedAudioParameter& parameterIn, WebComboBoxRelay& ...,                UndoManager* undoManager = nullptr);
void sendInitialUpdate();
```
"Make sure that your parameter and WebSliderRelay are not deleted before this object!" With APVTS (demo): `cutoffAttachment (*processorRef.state.getParameter (ID::cutoffFreqHz.getParamID()), cutoffSliderRelay, processorRef.state.undoManager)`.

`WebControlParameterIndexReceiver` (https://github.com/juce-framework/JUCE/blob/8.0.15/modules/juce_gui_extra/misc/juce_WebControlParameterIndexReceiver.h): add via `withOptionsFrom`, listens to `"__juce__controlParameterIndexChanged"`, use in `AudioProcessorEditor::getControlParameterIndex`; JS side `new Juce.ControlParameterIndexUpdater("data-controlParameterIndex")` + `handleMouseMove` on `mousemove`.

---

## 5. Dev workflow: localhost vs bundled

Official demo (https://github.com/juce-framework/JUCE/blob/8.0.15/examples/Plugins/WebViewPluginDemo.h):
```cpp
const String localDevServerAddress = "http://localhost:3000/";   // Android: http://10.0.2.2:3000/
...
.withResourceProvider ([this] (const auto& url) { return getResource (url); },
                       URL { localDevServerAddress }.getOrigin())   // allowedOrigin for CORS from dev server
...
bool SinglePageBrowser::pageAboutToLoad (const String& newURL)
{   return newURL == localDevServerAddress || newURL == getResourceProviderRoot(); }
...
// webComponent.goToURL (localDevServerAddress);
webComponent.goToURL (WebBrowserComponent::getResourceProviderRoot());
```
So: dev = `goToURL("http://localhost:5173/")` (any port; 5173 is just Vite's default, JUCE sources only mention 3000) and pass `"http://localhost:5173"` as `allowedOrigin` so `fetch(getBackendResourceAddress("x.json"))` from the dev-served page gets `Access-Control-Allow-Origin`. Release = `goToURL(getResourceProviderRoot())` and serve `index.html` + assets from BinaryData/zip. The webview-interop README (master): "It's also possible to run a frontend project in a development server and have the WebBrowserComponent load it from there, which allows for a faster development cycle ... by uncommenting the line calling goToURL with the local dev server address."

Demo build chain: 8.0.15 uses CRA (`react-scripts start` on :3000, `npm run build`, `npm run zip` = `npm-build-zip --destination=../../Assets` producing `webviewplugin-gui_1.0.0.zip`), loaded at runtime through `juce::ZipFile` from an asset stream; master uses esbuild (`build.mjs --serve` on port 3000 with an EventSource live-reload snippet injected into index.html). Native integration (`window.__JUCE__`) is injected by JUCE at document creation regardless of origin, so it works on the dev server too.

Hot-reload caveats (primary-source facts, not forum lore):
- `emitEventIfBrowserIsVisible` asserts if called before the JUCE JS framework is loaded (8.0.15 doc) - after a live reload the page re-registers listeners itself, but events emitted during the reload window hit the assertion/log.
- Native functions / initialisationData / relay names are fixed at `Options` construction; changing them needs an editor re-open, not a page reload.
- `pageAboutToLoad` must allow the dev URL (and any redirects the dev server makes) or navigation is blocked.
- `withKeepPageLoadedWhenBrowserIsHidden()` avoids reloading when the editor is hidden/shown.
- Port 5173 vs 3000: unknown in JUCE sources; nothing JUCE-side cares about the port. Vite's HMR websocket at `ws://localhost:5173` is ordinary network traffic from WebView2 - no JUCE primary source covers it (unknown).

---

## 6. Keyboard focus / keystrokes to the DAW

Status in JUCE sources (8.0.15 and master): there is **no** `withKeyboardFocus`/forwarding option. Grep of `juce_WebBrowserComponent_windows.cpp` finds no `AcceleratorKeyPressed`, `WM_KEY*`, or key forwarding; the only focus code is `focusGainedWithDirection` -> `ICoreWebView2Controller::MoveFocus(...)` and an `add_MoveFocusRequested` handler that hands focus back to JUCE's focus traverser on Tab/Shift-Tab (`giveAwayKeyboardFocus()`). Header grep for "keyboard": no hits.

Forum (juce.com, official):
- https://forum.juce.com/t/fixing-webview-keyboard-focus-issue/63987 - problem: with the WebView focused, spacebar/MIDI-typing keys never reach the host. JUCE staff (attila): "We do have plans to ease the usage of the WebView with keyboard shortcuts." No fix merged; thread active Oct 2024 - Sept 2026. A macOS-only hack (override `keyDown:` to call `[[self nextResponder] keyDown:event]`) is posted; "have not found a similar hack to work for Windows".
- https://forum.juce.com/t/webview-and-keyboard-input-propagation-issue-to-the-host/62439 - Windows: "When the WebView is focused, keyboard input is not forwarded to the host on Windows OS with different DAWs." No staff fix.
- https://forum.juce.com/t/can-webbrowsercomponent-forward-key-presses-to-the-daw/50729 (older, same question).

Practical options supported by primary APIs (no JUCE-provided solution): (a) keep the WebView from taking focus except when an input element needs it (JS `tabindex=-1`, blur after clicks, call `giveAwayKeyboardFocus()` from a native function); (b) catch `keydown` in JS, `preventDefault`, and `emitEvent` to C++ which re-posts the key to the parent HWND - unverified, no primary source.

---

## 7. Official demo and tutorial locations

- C++ demo (PIP): https://github.com/juce-framework/JUCE/blob/8.0.15/examples/Plugins/WebViewPluginDemo.h - `name: WebViewPluginDemo`, `type: AudioProcessor`, `moduleFlags: JUCE_STRICT_REFCOUNTEDPOINTER=1, JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1`, exporters `xcode_mac, vs2022, vs2026, linux_make, androidstudio`. Contains: `SinglePageBrowser` (subclass overriding `pageAboutToLoad`), relays (`cutoffSlider`, `muteToggle`, `filterTypeCombo`), `WebControlParameterIndexReceiver`, native function `sayHello`, resource provider with MIME map `{htm,html:text/html; txt:text/plain; jpg,jpeg:image/jpeg; svg:image/svg+xml; ico:image/vnd.microsoft.icon; json,map:application/json; png:image/png; css:text/css; js:text/javascript; woff2:font/woff2}`, a dynamic `spectrumData.json` resource, 20 Hz timer calling `emitEventIfBrowserIsVisible("spectrumData", var{})`, fallback `webviewplugin-gui-fallback.html` from `examples/Assets`.
- Frontend: https://github.com/juce-framework/JUCE/tree/8.0.15/examples/Plugins/WebViewPluginDemoGUI (CRA + MUI; `src/App.js`). master: esbuild + TS (`src/App.tsx`, `build.mjs`).
- The demo is built by the CMake `examples/CMake` / DemoRunner tree; the PIP metadata flag `JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1` makes `juce_add_pip` add `NEEDS_WEBVIEW2 TRUE` (JUCEUtils.cmake line ~2377).
- Official tutorials: video series only (no written juce.com tutorial found; docs.juce.com has the class reference). Announced at https://forum.juce.com/t/juce-8-tutorial-videos/62554 : set up a WebView UI https://youtu.be/0ALLRitFE34 ; C++ -> JS https://youtu.be/U_F3ESVWLBk ; JS -> C++ https://youtu.be/2mP5tS7dYlY ; local dev server https://youtu.be/Ub-v__G0IFQ ; gain slider https://www.youtube.com/watch?v=5KoqWtiNZbA ; toggle https://youtu.be/8zB_hzldBOU ; combo box https://youtu.be/E1JBgQ6CzjQ ; distribution https://www.youtube.com/watch?v=vhkXgvPelz8 .
- API reference: https://docs.juce.com/master/classWebBrowserComponent.html , https://docs.juce.com/master/classWebSliderRelay.html

---

## Minimal skeleton

### CMakeLists.txt
```cmake
cmake_minimum_required(VERSION 3.22)
project(MyWebPlugin VERSION 0.1.0)

add_subdirectory(JUCE)   # JUCE 8.0.15 checkout

# WebView2 SDK: not downloaded by JUCE. Pre-step in your build script:
#   nuget.exe install Microsoft.Web.WebView2 -Version 1.0.3485.44 -OutputDirectory ${CMAKE_BINARY_DIR}/nuget
# (or let CMake do it)
if(WIN32 AND NOT EXISTS "${CMAKE_BINARY_DIR}/nuget/Microsoft.Web.WebView2.1.0.3485.44/build/native/include/WebView2.h")
    execute_process(COMMAND nuget install Microsoft.Web.WebView2 -Version 1.0.3485.44
                            -OutputDirectory "${CMAKE_BINARY_DIR}/nuget"
                    COMMAND_ERROR_IS_FATAL ANY)
endif()
set(JUCE_WEBVIEW2_PACKAGE_LOCATION "${CMAKE_BINARY_DIR}/nuget")   # must be set BEFORE juce_add_plugin

juce_add_plugin(MyWebPlugin
    COMPANY_NAME "Me"
    PLUGIN_MANUFACTURER_CODE Mema
    PLUGIN_CODE Mwp1
    FORMATS VST3
    NEEDS_WEBVIEW2 TRUE          # Windows: find + link WebView2LoaderStatic.lib
    NEEDS_WEB_BROWSER TRUE       # Linux only; harmless on Windows
    COPY_PLUGIN_AFTER_BUILD FALSE)

juce_add_binary_data(MyWebPluginAssets SOURCES
    ui/dist/index.html ui/dist/index.js ui/dist/index.css)     # or one zip, as the demo does

target_sources(MyWebPlugin PRIVATE src/PluginProcessor.cpp src/PluginEditor.cpp)

target_compile_definitions(MyWebPlugin PRIVATE
    JUCE_WEB_BROWSER=1
    JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(MyWebPlugin PRIVATE
    MyWebPluginAssets
    juce::juce_audio_processors juce::juce_audio_utils juce::juce_gui_extra
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)
```
Configure: `cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release` from a `vcvars64.bat` (VS2019 14.29) shell.

### PluginEditor.h / .cpp (resource provider + one native function + one event)
```cpp
#include <juce_gui_extra/juce_gui_extra.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "BinaryData.h"

class Editor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit Editor (juce::AudioProcessor& p, juce::AudioProcessorValueTreeState& apvts)
        : AudioProcessorEditor (p),
          gainAttachment (*apvts.getParameter ("gain"), gainRelay, apvts.undoManager)
    {
        // ponytail: dev vs release is one line; flip with a compile def
       #if MYPLUGIN_DEV_SERVER
        web.goToURL ("http://localhost:5173/");
       #else
        web.goToURL (juce::WebBrowserComponent::getResourceProviderRoot());
       #endif
        addAndMakeVisible (web);
        setSize (600, 400);
        startTimerHz (10);
    }
    void resized() override { web.setBounds (getLocalBounds()); }

private:
    static std::optional<juce::WebBrowserComponent::Resource> getResource (const juce::String& url)
    {
        const auto path = url == "/" ? juce::String ("index.html") : url.fromFirstOccurrenceOf ("/", false, false);
        const auto ext  = path.fromLastOccurrenceOf (".", false, false).toLowerCase();
        static const std::map<juce::String, const char*> mime { { "html", "text/html" }, { "js", "text/javascript" },
                                                                { "css", "text/css" },   { "json", "application/json" },
                                                                { "svg", "image/svg+xml" }, { "png", "image/png" },
                                                                { "woff2", "font/woff2" } };
        int size = 0;
        if (auto* data = BinaryData::getNamedResource (path.replaceCharacters (".-", "__").toRawUTF8(), size))
        {
            auto* bytes = reinterpret_cast<const std::byte*> (data);
            return juce::WebBrowserComponent::Resource { { bytes, bytes + size },
                                                         mime.count (ext) ? mime.at (ext) : "application/octet-stream" };
        }
        return std::nullopt;
    }

    void timerCallback() override
    {
        // event C++ -> JS (only after first page load has started; see emitEventIfBrowserIsVisible doc)
        web.emitEventIfBrowserIsVisible ("meter", juce::var (juce::Random::getSystemRandom().nextFloat()));
    }

    // Relays must be declared BEFORE the WebBrowserComponent (constructed first).
    juce::WebSliderRelay gainRelay { "gain" };

    juce::WebBrowserComponent web { juce::WebBrowserComponent::Options{}
        .withBackend (juce::WebBrowserComponent::Options::Backend::webview2)
        .withWinWebView2Options (juce::WebBrowserComponent::Options::WinWebView2{}
            .withUserDataFolder (juce::File::getSpecialLocation (juce::File::tempDirectory))
            .withBackgroundColour (juce::Colours::black))
        .withNativeIntegrationEnabled()
        .withOptionsFrom (gainRelay)
        .withNativeFunction ("getVersion", [] (const juce::Array<juce::var>& args, juce::WebBrowserComponent::NativeFunctionCompletion complete)
                             {
                                 complete ("MyWebPlugin 0.1.0, hello " + (args.size() > 0 ? args[0].toString() : juce::String()));
                             })
        .withEventListener ("uiReady", [] (juce::var payload) { DBG ("UI ready: " << juce::JSON::toString (payload)); })
        .withResourceProvider (getResource, juce::String ("http://localhost:5173")) };   // allowedOrigin for dev

    juce::WebSliderParameterAttachment gainAttachment;
};
```
Before `new Editor(...)`, optionally: `if (! juce::WebBrowserComponent::areOptionsSupported (opts)) { /* show "install WebView2 Runtime" component */ }`.

### JS (ui/src/main.js, bundled by Vite into one `index.js`)
```js
// JUCE 8.x: copy JUCE/modules/juce_gui_extra/native/javascript into the project or
//   "juce-framework-frontend": "file:../JUCE/modules/juce_gui_extra/native/javascript" in package.json
// JUCE 9.0.1+: npm i @juce-framework/webview
import * as Juce from "juce-framework-frontend";

const gain = Juce.getSliderState("gain");            // same name as WebSliderRelay{"gain"}
const slider = document.querySelector("#gain");
slider.oninput = () => gain.setNormalisedValue(slider.valueAsNumber);
gain.valueChangedEvent.addListener(() => { slider.value = gain.getNormalisedValue(); });

const getVersion = Juce.getNativeFunction("getVersion");  // JS -> C++ (Promise)
getVersion("ui").then((s) => (document.querySelector("#ver").textContent = s));

window.__JUCE__.backend.addEventListener("meter", (level) => {   // C++ -> JS
  document.querySelector("#meter").style.width = `${level * 100}%`;
});

window.__JUCE__.backend.emitEvent("uiReady", { when: Date.now() });   // JS -> C++ event

// extra data served by the C++ ResourceProvider, works from the dev server thanks to allowedOrigin
fetch(Juce.getBackendResourceAddress("state.json")).then((r) => r.json());
```
Vite: `vite build` with `build.rollupOptions.output` set to fixed names (`index.js`, `index.css`) and `base: "./"` so the resource provider's flat path lookup works; `vite` dev server on 5173 for `MYPLUGIN_DEV_SERVER=1` builds.

Skipped: fixed-version WebView2 runtime bundling (250 MB), IE-fallback UI, key forwarding hack. Add when a user without the Evergreen runtime shows up, or when DAW shortcuts become a reported bug.
