# fat1 Retuner (vendored, patched)

Source: https://github.com/x42/fat1.lv2 `src/` at commit `96b3da42673b8bb270e49acc6727ee7f9d53a20d` (2026-09-08).
Files: `retuner.{h,cc}` (Fons Adriaensen, GPL-2.0+), `resampler{,-table}.{h,cc}` (Fons Adriaensen, GPL-3.0+). `COPYING` is upstream's.
Copied, not a submodule, because ShiftKey patches the sources. Every change is marked `ShiftKey patch`:

- FFTW3 replaced by `signalsmith::linear::RealFFT` (already in tree, unnormalised like FFTW).
- `pthread` mutex replaced by `std::mutex` (MSVC).
- `reset()` added (state clear without reallocation).
- Ratio recomputed at every `process()` call (was every 4 fragments), slew-limited per fragment (+0.25 fast, +3.75 normal) so a speeding read head cannot overtake the writer.
- Resampler prefeed fixed (`out_count = 0` made it a no-op; the first 64 input samples were lost on start/reset).
- Range: input buffer doubled, pitch window reads the newest samples, jump = smallest whole number of periods covering the drift `(r - 0.5)` fragments, target lag `6 + 2*max(r, 1)` fragments rebased to the larger buffer, unvoiced reset and fast-mode read-ahead expressed in fragments, forward-jump wrap fix.
