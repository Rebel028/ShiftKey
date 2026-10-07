# Signalsmith Stretch: fit for real-time guitar pitch shift

Type: research
Status: resolved
Blocked by: 

## Question

What are Signalsmith Stretch's real-time API (configure/process block sizes), reported latency, formant-preservation controls, pitch-change-while-running behaviour, CPU profile, build requirements on MSVC (header-only? C++ standard?), version to pin, and license text? Cite the repo and docs. Output: how we'd wrap it behind a PitchShifter interface with prepare(sampleRate, maxBlock), setShiftSemitones(float), setFormant(bool), process(in,out,n), latencySamples().

## Answer

Full findings: `research/signalsmith-stretch.md` (sources cited; latency verified by compiling tag 1.4.0).

- Pin tag **1.4.0** (2026-09-25). MIT, dependency signalsmith-linear 0.6.4 also MIT. Header-only C++11; CMake target `signalsmith-stretch` needs CMake ≥ 3.24.
- API fits the PitchShifter interface directly: any block size per call, in≠out buffers, setters RT-safe, `reset()` allocation-free.
- **Latency: 120 ms** at 48k with `presetDefault` (2880+2880 samples), 100 ms `presetCheaper`. `configure(2, 2048, 512)` ≈ 43 ms, quality unguided. Must tune by ear in the A/B ticket.
- Pitch/formant setters are read at the next spectral frame (every intervalSamples), no internal smoothing → our control signal needs its own smoothing (feeds ticket 11).
- Risks: no transient preservation (attack smear on guitar), reported cent-level errors at large shifts (issues #31-33), formant-compensation level errors (#34). Need ≥1.4.0 for MSVC narrowing fix; MSVC 2019 not explicitly tested.
- Wrapper: prepare → presetDefault + setFormantBase + reset; setShiftSemitones → setTransposeSemitones(s, 8000/sr); setFormant → setFormantFactor(1, on); process → process(in,n,out,n); latencySamples → inputLatency()+outputLatency().
