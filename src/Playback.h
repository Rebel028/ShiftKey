#pragma once
#include <algorithm>
#include <cmath>

// Block playback (ticket 21): playback snapshot of a Layout, curve eval, Note Stack, Block clock.
// Plain C++ (no JUCE), allocation-free, so the audio thread can run it and layout_check can test it.
namespace pb
{
struct Duration { enum Kind { ms, quarters, bars } kind = quarters; double v = 0.5; };

struct Block
{
    bool bound = false;
    float amount = 0;
    Duration dur;
    int n = 0;                  // Breakpoint Curve points (2..64)
    float t[64], v[64], e[63];  // e = segment exponent 2^(3*tension)
};

// Immutable once published to the audio thread. Slot = MIDI note; bound = that note has a Binding.
struct Snapshot { Block b[128]; };

inline double quartersPerBar (int num, int den) { return num * 4.0 / den; }   // 6/8 -> 3 quarters

inline double durationSamples (const Duration& d, double sr, double bpm, double qpb)
{
    const double secs = d.kind == Duration::ms ? d.v / 1000
                      : (d.kind == Duration::bars ? d.v * qpb : d.v) * 60 / bpm;
    return std::max (1.0, secs * sr);
}

// Segment = last i with t[i] <= x, so at a vertical step x lands on the value after it.
inline float evalCurve (const Block& b, double x)
{
    int i = 0;
    while (i + 2 < b.n && b.t[i + 1] <= x) ++i;
    const double w = b.t[i + 1] - b.t[i];
    const double u = w > 0 ? std::clamp ((x - b.t[i]) / w, 0.0, 1.0) : 1.0;
    return (float) (b.v[i] + (b.v[i + 1] - b.v[i]) * std::pow (u, (double) b.e[i]));
}

// Note Stack: last note wins; every held note runs its own Block clock (pos 0..1, holds at 1).
struct Player
{
    struct Voice { int note; double pos; };
    Voice stack[128];
    int depth = 0;

    void noteOn (const Snapshot& s, int note)
    {
        if (! s.b[note].bound) return;   // unbound notes are ignored by playback
        noteOff (note);
        stack[depth++] = { note, 0.0 };
    }
    void noteOff (int note)
    {
        depth = (int) (std::remove_if (stack, stack + depth, [note] (const Voice& v) { return v.note == note; }) - stack);
    }
    void clear() { depth = 0; }
    const Voice* active() const { return depth > 0 ? &stack[depth - 1] : nullptr; }

    // Semitones above Base Pitch from the Active Block (0 = none, or its Binding is gone from the Layout).
    float value (const Snapshot& s) const
    {
        const auto* a = active();
        return a != nullptr && s.b[a->note].bound ? s.b[a->note].amount * evalCurve (s.b[a->note], a->pos) : 0.0f;
    }

    // Tempo/meter are read per call, so a change mid-Block reshapes the remainder.
    void advance (const Snapshot& s, int n, double sr, double bpm, double qpb)
    {
        for (int i = 0; i < depth; ++i)
            if (const auto& b = s.b[stack[i].note]; b.bound)
                stack[i].pos = std::min (1.0, stack[i].pos + n / durationSamples (b.dur, sr, bpm, qpb));
    }
};
} // namespace pb
