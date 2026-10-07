#pragma once
#include <cmath>
#include <memory>
#include <vector>
#include "signalsmith-stretch/signalsmith-stretch.h"
#include "rubberband/RubberBandLiveShifter.h"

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
};

class StretchShifter final : public PitchShifter
{
public:
    explicit StretchShifter (bool lowLatency) : lowLatency (lowLatency) {}

    void prepare (double sampleRate) override
    {
        sr = (float) sampleRate;
        if (lowLatency) st.configure (2, (int) (sr * 0.04f), (int) (sr * 0.01f)); // ~40 ms, quality cost
        else            st.presetDefault (2, sr);                                  // 120 ms
        st.setFormantBase (110.0f / sr); // rough guitar fundamental
        reset();
    }
    void reset() override { st.reset(); apply(); }
    void setShiftSemitones (float s) override { semis = s; apply(); }
    void setFormant (bool on) override { formant = on; apply(); }
    void process (const float* const* in, float* const* out, int n) override { st.process (in, n, out, n); }
    int latencySamples() const override { return st.inputLatency() + st.outputLatency(); }

private:
    void apply()
    {
        st.setTransposeSemitones (semis, 8000.0f / sr);
        st.setFormantFactor (1.0f, formant);
    }
    signalsmith::stretch::SignalsmithStretch<float> st;
    bool lowLatency, formant = false;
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
