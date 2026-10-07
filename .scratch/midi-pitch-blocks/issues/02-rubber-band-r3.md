# Rubber Band R3: real-time use and MSVC build

Type: research
Status: resolved
Blocked by: 

## Question

For Rubber Band Library (R3 engine, GPL): real-time mode API, latency in real-time mode at 44.1/48k, formant preservation option, how to change pitch scale while running, FFT backend options on Windows/MSVC (built-in vs FFTW/IPP/KissFFT), CMake/meson build steps, version to pin, GPL terms. Cite official docs/source. Output: same wrapper mapping as ticket 01 so both engines sit behind one interface.

## Answer

Full findings: `research/rubber-band-r3.md`.

- Pin **v4.0.0** (2024-10-25). Use `RubberBandLiveShifter` (R3, pitch-only, fixed 512-frame in/out per `shift()`), not the general stretcher. Wrapper = 512-frame accumulator + output FIFO so any host block 32..2048 yields exactly n frames.
- **Latency ≈ 2560 frames (~53 ms @48k, ~58 ms @44.1k)** with default `OptionWindowShort`; `OptionWindowMedium` higher. `latencySamples() = getBlockSize() + getStartDelay()`.
- Formant: `OptionFormantPreserved` toggle any time. `setPitchScale()` RT-safe, no documented internal smoothing → our control signal smooths (feeds ticket 11).
- Build: compile `single/RubberBandSingle.cpp` in-tree (built-in FFT + resampler, no deps, no threading). Defines `NOMINMAX`, `_USE_MATH_DEFINES`, release: `NDEBUG NO_TIMING NO_THREAD_CHECKS`. No CMakeLists upstream → we add one target ourselves. MSVC supported.
- License GPLv2-or-later; compatible with our GPLv3 plugin, keep notices. No cost.
- Risks: R3 CPU markedly higher than R2 (no number), transient behaviour on palm mutes/strums unknown until listened, `OptionChannelsTogether` for stereo.
