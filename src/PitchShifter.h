#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <vector>
#include "signalsmith-stretch/signalsmith-stretch.h"
#include "rubberband/RubberBandLiveShifter.h"
#include "fat1/retuner.h"
#include "helmholtz/Helmholtz_dsp.h"
#if SHIFTKEY_HAVE_PITCHWING
#include <pitchwing/LiveEngine.hpp>
#endif

// Stereo in, stereo out, in != out. prepare() allocates; everything else is audio-thread safe.
struct PitchShifter
{
    virtual ~PitchShifter() = default;
    virtual void prepare (double sampleRate) = 0;
    virtual void reset() = 0;
    virtual void setShiftSemitones (float st) = 0;
    virtual void setFormant (bool preserve) = 0;
    virtual void process (const float* const* in, float* const* out, int n) = 0;
    virtual int latencySamples() const = 0;
    virtual void setHighQuality (bool) {}   // takes effect on next prepare(); only Signalsmith uses it
};

class StretchShifter final : public PitchShifter
{
public:
    explicit StretchShifter (bool lowLatency) : lowLatency (lowLatency) {}

    void prepare (double sampleRate) override
    {
        sr = (float) sampleRate;
        // High quality halves the interval (8x overlap): same block/latency, finer pitch timing, ~2x CPU.
        const int div = highQuality ? 2 : 1;
        if (lowLatency) st.configure (2, (int) (sr * 0.04f), (int) (sr * 0.01f) / div); // ~40 ms, quality cost
        else            st.configure (2, (int) (sr * 0.12), (int) (sr * 0.03) / div);   // 120 ms, same math as presetDefault
        st.setFormantBase (110.0f / sr); // rough guitar fundamental
        reset();
    }
    void reset() override { st.reset(); apply(); }
    void setShiftSemitones (float s) override { semis = s; apply(); }
    void setFormant (bool on) override { formant = on; apply(); }
    void setHighQuality (bool on) override { highQuality = on; }
    void process (const float* const* in, float* const* out, int n) override { st.process (in, n, out, n); }
    int latencySamples() const override { return st.inputLatency() + st.outputLatency(); }

private:
    void apply()
    {
        st.setTransposeSemitones (semis, 8000.0f / sr);
        st.setFormantFactor (1.0f, formant);
    }
    signalsmith::stretch::SignalsmithStretch<float> st;
    bool lowLatency, formant = false, highQuality = false;
    float semis = 0, sr = 48000;
};

class RubberBandShifter final : public PitchShifter
{
    using RB = RubberBand::RubberBandLiveShifter;
public:
    void prepare (double sampleRate) override
    {
        sh = std::make_unique<RB> ((size_t) sampleRate, 2, RB::OptionWindowShort | RB::OptionChannelsTogether);
        bs = (int) sh->getBlockSize();
        for (auto& v : inBlk)  v.assign ((size_t) bs, 0.f);
        for (auto& v : outBlk) v.assign ((size_t) bs, 0.f);
        for (auto& v : ring)   v.assign ((size_t) bs * 2, 0.f);
        reset();
    }
    void reset() override
    {
        sh->reset();
        sh->setPitchScale (scale);
        for (auto& v : ring) std::fill (v.begin(), v.end(), 0.f);
        inFill = 0; rd = 0; wr = bs; // primed with one block of zeros => constant delay
    }
    void setShiftSemitones (float s) override { scale = std::pow (2.0, s / 12.0); }
    void setFormant (bool on) override { formant = on; }
    int latencySamples() const override { return bs + (int) sh->getStartDelay(); }

    void process (const float* const* in, float* const* out, int n) override
    {
        sh->setPitchScale (scale);
        sh->setFormantOption (formant ? RB::OptionFormantPreserved : RB::OptionFormantShifted);
        const int ringSize = bs * 2;
        for (int i = 0; i < n; ++i)
        {
            inBlk[0][(size_t) inFill] = in[0][i];
            inBlk[1][(size_t) inFill] = in[1][i];
            if (++inFill == bs)
            {
                const float* ip[2] = { inBlk[0].data(), inBlk[1].data() };
                float* op[2]       = { outBlk[0].data(), outBlk[1].data() };
                sh->shift (ip, op);
                for (int k = 0; k < bs; ++k)
                {
                    ring[0][(size_t) wr] = outBlk[0][(size_t) k];
                    ring[1][(size_t) wr] = outBlk[1][(size_t) k];
                    wr = (wr + 1) % ringSize;
                }
                inFill = 0;
            }
            out[0][i] = ring[0][(size_t) rd];
            out[1][i] = ring[1][(size_t) rd];
            rd = (rd + 1) % ringSize;
        }
    }

private:
    std::unique_ptr<RB> sh;
    std::vector<float> inBlk[2], outBlk[2], ring[2];
    int bs = 512, inFill = 0, rd = 0, wr = 0;
    double scale = 1.0;
    bool formant = false;
};

// Mono: x42 fat1.lv2 Retuner (Fons Adriaensen, GPL-2.0+; patched for range, see external/fat1/README.md).
// Resamples and jumps by whole pitch periods; formants follow pitch (Whammy-like), so setFormant is a no-op.
class Fat1Shifter final : public PitchShifter
{
public:
    explicit Fat1Shifter (bool fast) : fast (fast) {}

    void prepare (double sampleRate) override
    {
        rt = std::make_unique<LV2AT::Retuner> ((int) sampleRate);
        rt->set_notemask (0); // no note snapping: plain shifter by corroffs
        rt->set_corrgain (0);
        rt->set_fastmode (fast ? 1.0f : 0.0f);
        const int frag = sampleRate < 64000 ? 128 : sampleRate < 128000 ? 256 : 512;
        lat = (fast ? 1 : 8) * frag + (rt->upsample() ? 32 : 0); // as fat1.cc reports it
    }
    void reset() override { rt->reset(); }
    void setShiftSemitones (float s) override { rt->set_corroffs (s); }
    void setFormant (bool) override {}
    int latencySamples() const override { return lat; }

    void process (const float* const* in, float* const* out, int n) override
    {
        float m[64];
        for (int i = 0; i < n; i += 64)
        {
            const int k = std::min (64, n - i);
            for (int j = 0; j < k; ++j) m[j] = 0.5f * (in[0][i + j] + in[1][i + j]);
            rt->process (k, m, out[0] + i);
            std::copy (out[0] + i, out[0] + i + k, out[1] + i);
        }
    }

private:
    std::unique_ptr<LV2AT::Retuner> rt;
    bool fast;
    int lat = 0;
};

// Mono PSOLA: Keith Lent's pitch-synchronous method (CMJ 13(4), 1989), transcribed from SuperCollider
// PitchShiftPA (M. Paczkowski after J. Pampin / J. Anderson, GPL-3.0, github.com/dyfer/PitchShiftPA).
// Period from Katja Vetter's Helmholtz SNAC tracker (BSD-3, external/helmholtz).
// Grains: Hann, 2 input periods, cut at analysis marks spaced one period, emitted at ratio/period.
// Formant on = grains played at rate 1 (formants kept); off = played at rate ratio (formants follow pitch).
class PsolaShifter final : public PitchShifter
{
public:
    void prepare (double sampleRate) override
    {
        sr = (float) sampleRate;
        frame = sampleRate > 50000 ? 2048 : 1024; // ~21 ms; lowest period 0.85 * frame (55 Hz at 48k)
        tracker = std::make_unique<Helmholtz> (frame, 4);
        buf.assign (1 << 15, 0.f);
        reset();
    }
    void reset() override
    {
        std::fill (buf.begin(), buf.end(), 0.f);
        for (auto& g : grains) g.age = g.len = 0;
        t = 0; mark = 0; ph = 0; period = sr / 200;
    }
    void setShiftSemitones (float s) override { ratio = std::pow (2.0f, s / 12.0f); }
    void setFormant (bool on) override { preserve = on; }
    // ponytail: true delay varies with pitch (~half a period, formant on); nominal = 220 Hz half-period.
    int latencySamples() const override { return pad + (int) (sr / 440); }

    void process (const float* const* in, float* const* out, int n) override
    {
        const int mask = (int) buf.size() - 1;
        const float fr = preserve ? 1.0f : ratio;
        const float back = fr > 1 ? std::ceil (2 - 2 / fr) : 0; // whole periods back so fast grains stay behind the writer
        const float gain = std::min (1.0f, fr / ratio);           // Hann overlap 2*ratio/fr adds coherently
        for (int i = 0; i < n; ++i)
        {
            float x = 0.5f * (in[0][i] + in[1][i]), snac;
            tracker->iosamples (&x, &snac, 1);
            if (tracker->getfidelity() > 0.9f)
                period = std::clamp (tracker->getperiod(), sr / 1500, 0.85f * (float) frame);
            buf[(size_t) (t++ & mask)] = x;
            while ((double) t - mark >= period) mark += period; // PitchShiftPA's LFSaw: latest mark, one period apart
            if ((ph += ratio / period) >= 1)
            {
                ph -= 1;
                for (auto& g : grains)
                    if (g.age >= g.len) { g = { mark - back * period - pad, fr, 2 * period / fr, 0 }; break; }
            }
            float y = 0;
            for (auto& g : grains)
                if (g.age < g.len)
                {
                    y += (0.5f - 0.5f * std::cos (6.2831853f * g.age / g.len)) * read (g.pos, mask);
                    g.pos += g.inc;
                    g.age += 1;
                }
            out[0][i] = out[1][i] = y * gain;
        }
    }

private:
    float read (double p, int mask) const // cubic Hermite
    {
        const auto i = (int64_t) std::floor (p);
        const float f = (float) (p - (double) i);
        auto s = [&] (int64_t k) { return buf[(size_t) (k & mask)]; };
        const float a = s (i - 1), b = s (i), c = s (i + 1), d = s (i + 2);
        return b + 0.5f * f * (c - a + f * (2 * a - 5 * b + 4 * c - d + f * (3 * (b - c) + d - a)));
    }
    struct Grain { double pos; float inc, len, age; };
    static constexpr int pad = 4; // interpolation reads up to pos + 2
    std::unique_ptr<Helmholtz> tracker;
    std::vector<float> buf;
    Grain grains[16] {};
    int64_t t = 0;
    double mark = 0;
    float sr = 48000, period = 240, ph = 0, ratio = 1;
    int frame = 1024;
    bool preserve = false;
};

#if SHIFTKEY_HAVE_PITCHWING
// Stereo: Pitchwing LiveEngine (sibling project ../Pitchwing, see its docs/shiftkey-integration.md).
// No formant or quality controls in Pitchwing, so setFormant/setHighQuality are no-ops.
class PitchwingShifter final : public PitchShifter
{
public:
    void prepare (double sampleRate) override { pw = std::make_unique<pitchwing::LiveEngine> (pitchwing::LiveConfig { sampleRate, pitch }); }
    void reset() override { pw->reset(); }
    void setShiftSemitones (float s) override   // rejected (non-finite, |s| > 49) keeps the previous target
    {
        if (std::isfinite (s) && pw->setPitchSemitones (s) == pitchwing::Status::Ok) pitch = s;
    }
    void setFormant (bool) override {}
    int latencySamples() const override { return (int) pw->latencySamples(); }
    void process (const float* const* in, float* const* out, int n) override
    {
        if (pw->process (in[0], in[1], out[0], out[1], (size_t) n) != pitchwing::Status::Ok)   // e.g. non-finite input: output untouched, so silence it
            for (int c = 0; c < 2; ++c) std::fill_n (out[c], n, 0.0f);
    }

private:
    std::unique_ptr<pitchwing::LiveEngine> pw;
    double pitch = 0;   // survives prepare()
};
#endif
