cmake_minimum_required(VERSION 3.24)
project(ShiftKey VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# WebView2 SDK (NuGet layout) - must be set before juce_add_plugin
set(JUCE_WEBVIEW2_PACKAGE_LOCATION "D:/SDKs/WebView2" CACHE PATH "Folder containing Microsoft.Web.WebView2.<ver>/")

add_subdirectory(external/JUCE)

# Pitch-shift engines (see .scratch/midi-pitch-blocks/research/)
add_library(signalsmith-stretch INTERFACE)
target_include_directories(signalsmith-stretch SYSTEM INTERFACE
    external/signalsmith-stretch/include
    external/signalsmith-linear/include)
target_compile_options(signalsmith-stretch INTERFACE $<$<CXX_COMPILER_ID:MSVC>:/bigobj>)

add_library(rubberband STATIC external/rubberband/single/RubberBandSingle.cpp)
target_include_directories(rubberband SYSTEM PUBLIC external/rubberband)
target_compile_definitions(rubberband PRIVATE NOMINMAX _USE_MATH_DEFINES $<$<CONFIG:Release>:NDEBUG>)

# Mono engines (ticket 18): fat1 Retuner (GPL-2.0+/3.0+), Helmholtz SNAC tracker (BSD-3); see external/*/README.md
add_library(mono-engines STATIC
    external/fat1/retuner.cc
    external/fat1/resampler.cc
    external/fat1/resampler-table.cc
    external/helmholtz/Helmholtz_dsp.cpp)
target_include_directories(mono-engines SYSTEM PUBLIC external)
target_compile_definitions(mono-engines PRIVATE NOMINMAX _USE_MATH_DEFINES)
target_link_libraries(mono-engines PUBLIC signalsmith-stretch)

juce_add_plugin(ShiftKey
    COMPANY_NAME "llm-vst"
    PLUGIN_MANUFACTURER_CODE Llmv
    PLUGIN_CODE Shky
    PRODUCT_NAME "ShiftKey"
    FORMATS VST3
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    NEEDS_WEBVIEW2 TRUE
    COPY_PLUGIN_AFTER_BUILD TRUE
    VST3_COPY_DIR "$ENV{LOCALAPPDATA}/Programs/Common/VST3")

# UI bundle produced by `npm run build` in ui/ (see build.bat)
juce_add_binary_data(ShiftKeyAssets SOURCES
    ui/dist/index.html
    ui/dist/index.js
    ui/dist/index.css)

target_sources(ShiftKey PRIVATE
    src/PluginProcessor.cpp
    src/PluginEditor.cpp)

target_compile_definitions(ShiftKey PRIVATE
    JUCE_WEB_BROWSER=1
    JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    SK_DEV_SERVER=$<IF:$<CONFIG:Debug>,1,0>)

target_link_libraries(ShiftKey
    PRIVATE
        ShiftKeyAssets
        signalsmith-stretch
        rubberband
        mono-engines
        juce::juce_audio_utils
        juce::juce_audio_processors
        juce::juce_gui_extra
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# Offline engine step-response harness (ticket 15)
add_executable(pitch_offset tools/pitch_offset.cpp)
target_link_libraries(pitch_offset PRIVATE signalsmith-stretch rubberband mono-engines)

# Offline Layout JSON validation/clamping check (ticket 20)
juce_add_console_app(layout_check)
target_sources(layout_check PRIVATE tools/layout_check.cpp)
target_compile_definitions(layout_check PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(layout_check PRIVATE juce::juce_core)

# Headless processor check: Binding + MIDI through processBlock (ticket 24). Links the plugin's shared code.
add_executable(midi_check tools/midi_check.cpp)
target_include_directories(midi_check SYSTEM PRIVATE $<TARGET_PROPERTY:ShiftKey,INCLUDE_DIRECTORIES>)
target_compile_definitions(midi_check PRIVATE $<TARGET_PROPERTY:ShiftKey,COMPILE_DEFINITIONS>)
target_link_libraries(midi_check PRIVATE ShiftKey)
