# REAPER MIDI -> JUCE 8 VST3 audio effect: research notes

Date: 2026-10-07. Sources: JUCE master on GitHub, Steinberg VST3 pluginterfaces on GitHub + vst3_dev_portal, REAPER User Guide v7.81 (reaper.fm PDF), JUCE/KVR forum posts (marked secondary where used).

## Summary

- JUCE: `NEEDS_MIDI_INPUT TRUE` is the only flag needed. `IS_SYNTH FALSE` keeps the VST3 category `Fx`; `IS_MIDI_EFFECT` must stay FALSE (it is for no-audio MIDI processors). The VST3 wrapper then exposes one `kEvent` input bus named "MIDI Input", 16 channels, `kMain`, `kDefaultActive`.
- REAPER has no "MIDI track" vs "audio track" distinction; MIDI and audio items coexist on one track and the track's FX chain receives both. A MIDI item on the guitar track reaches the FX on MIDI bus 1 with no extra setup. Per-plugin MIDI bus selection lives in the plug-in's In/Out ("2 in 2 out") button menu.
- From another track: a track send with the MIDI routing enabled (channel/bus selectable); audio send can be "None".
- Note-off: REAPER's host side is reported (secondary) to send real 0x80 note-offs; in VST3 the distinction disappears anyway (NoteOnEvent vs NoteOffEvent). JUCE converts NoteOffEvent -> 0x80 and NoteOnEvent -> 0x90 (velocity 0 preserved as 0x90 v0), and `MidiMessage::isNoteOff()` defaults to treating 0x90 v0 as note-off.
- Transport stop: VST3 defines nothing. REAPER's per-plugin option "Don't send note-offs or pitch reset messages on stop/reset" implies note-offs are sent by default; exact form (per-note vs CC123) is unknown from primary sources. Plugin should also watch `AudioPlayHead` isPlaying (VST3 `ProcessContext::kPlaying`) and handle CC123/120 defensively.
- Timing: VST3 `Event::sampleOffset` = "sample frames related to the current block start sample position"; JUCE copies it 1:1 into `MidiBuffer` sample positions. Sample-accurate within the block.
- Standalone: `StandalonePluginHolder` initialises `AudioDeviceManager` (ASIO available if `JUCE_ASIO=1`) and registers an all-devices MIDI input callback; settings dialog "Audio/MIDI Settings..." shows audio device + MIDI input toggles.

## 1. JUCE flags and VST3 event bus

`juce_add_plugin` docs (https://github.com/juce-framework/JUCE/blob/master/docs/CMake%20API.md):
- `IS_SYNTH` - "Whether the plugin is a synth. Will be used to set sensible plugin category values if they are not provided explicitly... Defaults to FALSE."
- `NEEDS_MIDI_INPUT` - "Whether the plugin should provide a midi input... Defaults to FALSE."
- `NEEDS_MIDI_OUTPUT` - "Whether the plugin should provide a midi output... Defaults to FALSE."
- `IS_MIDI_EFFECT` - "Whether the plugin is a MIDI effect (some hosts provide a special channel-strip location for MIDI effect plugins)... Defaults to FALSE."
- `VST3_CATEGORIES` - list incl. `Fx`, `Instrument`, `Pitch Shift`, `Tools`, ...

Defaults (https://github.com/juce-framework/JUCE/blob/master/extras/Build/CMake/JUCEUtils.cmake):
```cmake
if(is_synth)
    _juce_set_property_if_not_set(${target} VST3_CATEGORIES Instrument Synth)
else()
    _juce_set_property_if_not_set(${target} VST3_CATEGORIES Fx)
endif()
# compile defs:
JucePlugin_WantsMidiInput=$<BOOL:$<TARGET_PROPERTY:${target},JUCE_NEEDS_MIDI_INPUT>>
JucePlugin_IsMidiEffect=$<BOOL:$<TARGET_PROPERTY:${target},JUCE_IS_MIDI_EFFECT>>
```
No logic couples NEEDS_MIDI_INPUT to IS_MIDI_EFFECT; set them independently. Fallback category in https://github.com/juce-framework/JUCE/blob/master/modules/juce_audio_plugin_client/VST3/juce_VST3ModuleInfo.h: `JucePlugin_IsSynth ? kInstrumentSynth : kFx`.

Recommended for this plugin:
```cmake
juce_add_plugin(MidiPitch ... IS_SYNTH FALSE NEEDS_MIDI_INPUT TRUE NEEDS_MIDI_OUTPUT FALSE IS_MIDI_EFFECT FALSE
                VST3_CATEGORIES "Fx" "Pitch Shift" ...)
```

VST3 wrapper (https://github.com/juce-framework/JUCE/blob/master/modules/juce_audio_plugin_client/juce_audio_plugin_client_VST3.cpp):
```cpp
// getBusCount
if (type == Vst::kEvent) {
   #if JucePlugin_WantsMidiInput
    if (dir == Vst::kInput) return 1;
   #endif
// getBusInfo
info.flags = Vst::BusInfo::kDefaultActive;
info.mediaType = Vst::kEvent; info.channelCount = 16;   // or JucePlugin_VSTNumMidiInputs
toString128 (info.name, TRANS ("MIDI Input")); info.busType = Vst::kMain;
// activateBus(kEvent, kInput, 0): isMidiInputBusEnabled = (state != 0);   default { true }
// process():
#if JucePlugin_WantsMidiInput
if (isMidiInputBusEnabled && data.inputEvents != nullptr)
    MidiEventList::toMidiBuffer (midiBuffer, *data.inputEvents);
#endif
```
MIDI CC/pitch-bend/aftertouch are not events in VST3; the wrapper enables `JUCE_VST3_EMULATE_MIDI_CC_WITH_PARAMETERS 1` when `JucePlugin_WantsMidiInput` and re-synthesises `MidiMessage::controllerEvent / pitchWheel / channelPressureChange` into the same `midiBuffer` (with `offsetSamples`) in `addParameterChangeToMidiBuffer`. So CC123 etc. would arrive as ordinary CC messages in processBlock (if the host maps them via IMidiMapping).

Caveats (secondary, JUCE forum): host support for MIDI into *effects* varies (Logic lacks a path; Ableton needs a MIDI track routed to the effect) - https://forum.juce.com/t/midi-into-audio-plugin/42972 , https://forum.juce.com/t/vst3-midi-and-juce/31100 . JUCE itself has no caveat text in CMake docs; the BusInfo `kDefaultActive` flag means hosts should activate the event bus by default (VST3 `ivstcomponent.h`, https://github.com/steinbergmedia/vst3_pluginterfaces/blob/master/vst/ivstcomponent.h). REAPER is named (secondary, HISE forum) as one of the few hosts passing MIDI between plugins in the same chain.

## 2. REAPER routing

REAPER User Guide v7.81 (https://www.reaper.fm/userguide/ReaperUserGuide781c.pdf):
- Same track: "both audio and MIDI items can be included on the same track." (3.31, p.~70). Track FX "(JS, VST, VST3 and DX, VSTi, VST3i ...) can be added to tracks and media items" (2.x). There is no MIDI-track type; the FX chain sees the track's MIDI stream.
- Per-plugin MIDI bus: "Plug-ins can receive MIDI on a specified MIDI Bus and transmit MIDI on a specified (different) MIDI Bus ... right-click over the plug-in's 'In/Out' button and choose the required MIDI Bus from the MIDI Input menu" (13.40, p.272). "If no MIDI Bus is specified, then for plug-ins the default, Bus 1, is used." (17.16, p.354). Example: "right click on the Routing [2 out] button, then select MIDI input, then MIDI Bus 2" (17.16, p.355).
- Pin connector / I/O menu: "Channel mapping is accessed by clicking on a plug-in's In/Out button (typically labelled 2 in+out)... This configuration can also be managed from the I/O menu (Audio input/output, MIDI input/output, plug-in channel configuration)." (17.4, p.339). The audio pin grid is audio-only; MIDI is the separate "MIDI input/output" submenu (bus choice). For VST3 there is also "Request VST3 bus channel count" on the same In/Out menu (6.19, p.120).
- Only Bus 1 events are editable in the piano roll; other buses are carried as SysEx (17.16).
- From another track: "You can send data from any channel (or all channels) on one track to any channel (or all channels) on another track ... send MIDI data from track 4 channel 3 to track 5 channel 1. Note that the audio send is set to None." (13.x Routing with MIDI Channels, p.~280). "When you create a MIDI send, as well as the usual channels 1 to 16 you have the option of selecting any of the 16 channels on any of the 128 MIDI buses ... B4 means use bus 4 on current MIDI channel, 4/2 means Bus 4 channel 2." (17.16, p.354). Send types pre-FX / post-FX / post-fader affect audio stage only (17.x).
- Send volume/pan->CC: with the send's MIDI fader button enabled, "CC07 ... CC10 ... are sent on the selected channels (by default, all channels). If there are any MIDI items (even empty ones) on the sending track, they are sent when transport starts or stops, or play position changes." (13.4, p.241). Pitfall: expect stray CC7/CC10 at transport edges if that button is on.
- Live keyboard: Preferences > Audio > MIDI Devices: per device "Enable input for track record input" (and optionally "Enable input for control messages") (1.x, p.23). On the track: record-arm, right-click arm button -> Input: MIDI -> device -> channel (or All), enable Monitor Input (3.3x, p.71; checklist 3.41, p.78: "Is record arm enabled? Is input monitoring enabled? ... is the plug-in 'listening' to the required MIDI channel"). Input monitoring without recording: "Record disable (input monitoring only)" (3.27).
- "Send all keyboard input to plug-in" (FX window options, 6.11) is about computer-keyboard keystrokes going to the FX window, NOT MIDI. Do not confuse it with MIDI input.
- Input FX chain: FX placed via "Track input FX chain" run only when armed and are applied destructively on record (3.26). Not needed for this use case; put the effect in the normal track FX chain.
- MIDI hardware I/O preferences wiki (secondary): https://www.cockos.com/wiki/index.php/Preferences_MIDI_Devices

## 3. Note-off conventions

- VST3 has no 0x90-v0 concept: hosts deliver `NoteOnEvent` / `NoteOffEvent` (https://github.com/steinbergmedia/vst3_pluginterfaces/blob/master/vst/ivstevents.h). NoteOffEvent has `velocity` (release) and `noteId`.
- JUCE conversion (https://github.com/juce-framework/JUCE/blob/master/modules/juce_audio_processors_headless/format_types/juce_VST3Common.h):
```cpp
case kNoteOnEvent:  return MidiMessage::noteOn  (ch, pitch, (uint8) denormaliseToMidiValue (e.noteOn.velocity));
case kNoteOffEvent: return MidiMessage::noteOff (ch, pitch, (uint8) denormaliseToMidiValue (e.noteOff.velocity));
```
A NoteOnEvent with velocity 0.0 would become a 0x90 velocity-0 message (JUCE does not rewrite it).
- JUCE (https://github.com/juce-framework/JUCE/blob/master/modules/juce_audio_basics/midi/juce_MidiMessage.h / .cpp):
```cpp
bool isNoteOn  (bool returnTrueForVelocity0 = false) const noexcept;        // 0x90 && (flag || vel != 0)
bool isNoteOff (bool returnTrueForNoteOnVelocity0 = true) const noexcept;   // 0x80 || (flag && vel==0 && 0x90)
```
Defaults already treat 0x90 v0 as note-off and not note-on. Use `isNoteOn()` / `isNoteOff()` with defaults.
- REAPER emission: secondary only - MuTools on KVR (2019): "other DAWs (eg Reaper) ... sending Note Offs as real 0x80 Note Offs" (https://www.kvraudio.com/forum/viewtopic.php?p=7386406). No primary Cockos statement found -> unknown, but irrelevant under VST3+JUCE defaults.
- REAPER MIDI editor has a "Note Off Velocity" lane (13.x), so release velocity may be non-zero; ignore it.

## 4. Transport stop

- VST3: no spec requirement to send note-offs on stop. The only standard signal is `ProcessContext::state & kPlaying` ("currently playing") in https://github.com/steinbergmedia/vst3_pluginterfaces/blob/master/vst/ivstprocesscontext.h; JUCE exposes it via `AudioPlayHead::getPosition()->getIsPlaying()`. VST3 FAQ (https://steinbergmedia.github.io/vst3_dev_portal/pages/FAQ/Processing.html) says nothing about note-offs on stop; `setProcessing(false)/(true)` may be called without process calls between.
- REAPER User Guide v7.81: Preferences > Plug-ins > VST lists "MIDI users note: the options Don't flush synthesizer plug-ins on stop/reset and Don't send note-offs or pitch reset messages on stop/reset" (22.10.2, p.449) -> default behaviour is to send note-offs / pitch reset on stop/reset. Preferences > Audio > Playback: "Reset MIDI CC/Pitch on playback start and/or playback stop and/or playback loop/skip", "Run FX when stopped", "Flush FX when looping", "Send MIDI note-offs when un-record-arming a track" (22.6.4, p.~444). Per-FX "Hard reset on playback" exists in FX Compatibility settings (6.19).
- Exact message form on stop (individual 0x80 per sounding note vs CC123 All Notes Off vs both): UNKNOWN from primary sources. Secondary: a JUCE/HISE search result claims some hosts send CC123 on stop; the KVR/Image-Line Harmor thread reports REAPER can deliver "more Note Ons than Note Offs" in some situations (stuck notes), recommending "JS: MIDI note sanitizer". A JUCE forum thread documents that the Tracktion engine uses a flag not a message (https://forum.juce.com/t/should-stopping-the-transport-generate-an-allnotesoff-midi-message/62221).
- Decision for the Note Stack: reset on (a) `isNoteOff` for the note, (b) CC123 / CC120 (`MidiMessage::isAllNotesOff()` / `isAllSoundOff()`), (c) playhead isPlaying transitioning true->false, (d) `prepareToPlay`/`reset`. Treat (b)-(d) as "stack clear". This is robust regardless of REAPER's actual wire format.

## 5. Sample-accurate timing

- `Event::sampleOffset` - "sample frames related to the current block start sample position" (ivstevents.h, URL above). `flags` has `kIsLive` for live-played events.
- JUCE: `MidiEventList::toMidiBuffer` does `result.addEvent (*message, e.sampleOffset);` (juce_VST3Common.h, URL above) and CC emulation adds with `offsetSamples` from `IParamValueQueue`. So `MidiBuffer` iteration `for (auto meta : midiMessages) meta.samplePosition` is the exact in-block offset. Pitfall: if you split the block at note boundaries, `samplePosition` is relative to block start, not absolute.

## 6. JUCE Standalone

(https://github.com/juce-framework/JUCE/blob/master/modules/juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h, included by juce_audio_plugin_client_Standalone.cpp)
- `StandalonePluginHolder` "wraps an AudioProcessor ... and connects it to the computer's audio/MIDI devices using AudioDeviceManager and AudioProcessorPlayer."
- `deviceManager.initialise (enableAudioInput ? inputChannels : 0, outputChannels, savedState.get(), true, preferredDefaultDeviceName, preferredSetupOptions);`
- `deviceManager.addMidiInputDeviceCallback ({}, &player);` - empty identifier = all *enabled* MIDI inputs; which inputs are enabled is chosen in the settings dialog (or auto-opened every 500 ms when `autoOpenMidiDevices`, which is `true` only on iOS/Android by default; desktop = false).
- Settings dialog: Options button -> "Audio/MIDI Settings..." -> `AudioDeviceSelectorComponent (dm, 0, maxIn, 0, maxOut, /*showMidiInputOptions*/ true, /*showMidiOutputSelector*/ processor->producesMidi(), /*showChannelsAsStereoPairs*/ true, /*hideAdvancedOptions*/ false)`. So MIDI input device checkboxes are always shown; audio device type dropdown lists ASIO when compiled in.
- Audio in + MIDI in simultaneously: yes, they are independent (`AudioIODevice` callback + `MidiInput` callbacks merged by `AudioProcessorPlayer`'s `MidiMessageCollector` into processBlock's buffer). `processorHasPotentialFeedbackLoop = (inputs>0 && outputs>0)` triggers a mute-input notification bar on first run; untick to hear the guitar.
- ASIO: `JUCE_ASIO` "Enables ASIO audio devices (MS Windows only). IMPORTANT: ... depend on source files from the ASIO SDK from Steinberg, so your resulting program must adhere to the license terms ... By default, this option will use the bundled ASIO headers distributed alongside JUCE." (https://github.com/juce-framework/JUCE/blob/master/modules/juce_audio_devices/juce_audio_devices.h). CMake: `target_compile_definitions(MidiPitch PUBLIC JUCE_ASIO=1)` (defaults to 0). WASAPI/DirectSound are on by default. `JUCE_USE_WINRT_MIDI` optional (BLE MIDI).

## How to test in REAPER (Windows)

1. Build VST3 with `NEEDS_MIDI_INPUT TRUE`, copy to `C:\Program Files\Common Files\VST3`, Preferences > Plug-ins > VST > Re-scan. Confirm FX browser lists it as VST3 (not VST3i).
2. New project, Track 1: drag a guitar WAV onto it.
3. On the same track: Insert > New MIDI item (or draw with pencil), double-click, add 3-4 notes on channel 1 at distinct times, some overlapping.
4. Insert the plugin into Track 1's FX chain. Click its In/Out button ("2 in 2 out"): audio pins 1/2 -> 1/2; open "MIDI input" submenu and confirm bus = 1 (default). If no MIDI submenu appears, the plugin exposed no event bus -> flag problem (check `JucePlugin_WantsMidiInput`).
5. In the plugin add a debug counter / log of `isNoteOn()` and `isNoteOff()` events with `samplePosition`; or temporarily insert `JS: MIDI Logger`/`ReaControlMIDI (Show Log)` *before* the plugin to see what the chain carries.
6. Play. Expect note-ons at item note starts, note-offs at ends, `samplePosition` in `[0, numSamples)`, and the pitch move audible.
7. Stop mid-note. Check log: note-off / CC123 / isPlaying false->true? Record which arrive (this fills the item-4 unknown). Then toggle FX "+" > Compatibility settings and Preferences > Plug-ins > VST "Don't send note-offs ... on stop/reset" to see the difference.
8. Other-track test: Track 2 with the MIDI item; Track 2 Route button -> add send to Track 1, set Audio: None, MIDI: All -> All (or channel/bus). Play; notes must arrive on Track 1's plugin bus 1.
9. Live test: Preferences > Audio > MIDI Devices: enable keyboard "for track record input". Track 1: arm, right-click arm > Input: MIDI > device > All channels, Monitor Input on (or "Record disable (input monitoring only)"). Play keys while audio plays.
10. Loop a region containing notes: verify no stuck notes across loop boundary ("Flush FX when looping", "Reset MIDI CC/Pitch on loop/skip" prefs affect this).
11. Standalone: run the .exe, Options > Audio/MIDI Settings, device type ASIO, pick interface, tick the MIDI input device, untick "mute input" bar, play guitar + keys.
