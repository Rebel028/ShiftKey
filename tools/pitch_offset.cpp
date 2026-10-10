// Offline step-response harness (ticket 15): when does a pitch change land, relative to the input step?
// Sine 220 Hz -> engine, shift stepped at a chunk boundary. Change time = where the new-frequency
// amplitude share (Hann-windowed DFT at old/new freq) crosses 50%. Offset = t50 - step - latencySamples().
#include "../src/PitchShifter.h"
#include <cstdio>
#include <algorithm>

static const double SR = 48000, F0 = 220, PI = 3.14159265358979;
static const int CH = 32, WIN = 1024, STEP = 96000, LEN = 96000 * 2 + 48000;

static double amp (const std::vector<float>& x, int c, double f)
{
    double re = 0, im = 0;
    for (int k = 0; k < WIN; ++k)
    {
        double w = 0.5 - 0.5 * std::cos (2 * PI * k / WIN), ph = 2 * PI * f * (c - WIN / 2 + k) / SR;
        re += w * x[(size_t) (c - WIN / 2 + k)] * std::cos (ph);
        im += w * x[(size_t) (c - WIN / 2 + k)] * std::sin (ph);
    }
    return std::sqrt (re * re + im * im);
}

int main()
{
    const char* names[] = { "SS Default", "SS LowLat", "RB Live", "fat1", "fat1 Fast", "PSOLA",
#if SHIFTKEY_HAVE_PITCHWING
                            "Pitchwing"
#endif
    };
    const float dirs[][2] = { { 0, 12 }, { 0, -12 }, { 12, 0 }, { -12, 0 } };
    // 24 phases over 1440 smp = one SS Default interval (3 LowLat intervals, ~2.8 RB blocks)
    int phases[24]; for (int i = 0; i < 24; ++i) phases[i] = i * 60;
    for (int e = 0; e < (int) std::size (names); ++e)
        for (auto& d : dirs)
        {
            double sum = 0, mn = 1e9, mx = -1e9, wsum = 0; int lat = 0;
            for (int ph : phases)
            {
                std::unique_ptr<PitchShifter> p;
                if (e < 2) p = std::make_unique<StretchShifter> (e == 1);
                else if (e == 2) p = std::make_unique<RubberBandShifter>();
                else if (e < 5) p = std::make_unique<Fat1Shifter> (e == 4);
                else if (e == 5) p = std::make_unique<PsolaShifter>(); // formant off (default)
#if SHIFTKEY_HAVE_PITCHWING
                else p = std::make_unique<PitchwingShifter>();
#endif
                p->prepare (SR); // at 0 st, as the plugin does
                lat = p->latencySamples();
                std::vector<float> in (CH), out[2] = { std::vector<float> (CH), std::vector<float> (CH) }, y ((size_t) LEN);
                const int step = STEP + ph;
                for (int i = 0; i < LEN; i += CH)
                {
                    p->setShiftSemitones (i < step ? d[0] : d[1]);
                    for (int k = 0; k < CH; ++k) in[(size_t) k] = (float) (0.5 * std::sin (2 * PI * F0 * (i + k) / SR));
                    const float* ip[2] = { in.data(), in.data() };
                    float* op[2] = { out[0].data(), out[1].data() };
                    p->process (ip, op, CH);
                    for (int k = 0; k < CH; ++k) y[(size_t) (i + k)] = 0.5f * (out[0][(size_t) k] + out[1][(size_t) k]);
                }
                const double fo = F0 * std::pow (2.0, d[0] / 12.0), fn = F0 * std::pow (2.0, d[1] / 12.0);
                auto r = [&] (int c) { double a = amp (y, c, fo), b = amp (y, c, fn); return b / (a + b + 1e-12); };
                // crossing search from well before any plausible early landing
                auto cross = [&] (int from, double th) {
                    double prev = r (from);
                    for (int c = from + 8; c < LEN - WIN; c += 8) { double v = r (c); if (prev < th && v >= th) return c - 8 + 8 * (th - prev) / (v - prev); prev = v; }
                    return -1.0; };
                const int from = step + lat - 8000;
                double t50 = cross (from, 0.5), t10 = cross (from, 0.1), t90 = cross ((int) t50, 0.9);
                double off = t50 - step - lat;
                sum += off; mn = std::min (mn, off); mx = std::max (mx, off); wsum += t90 - t10;
            }
            std::printf ("%-10s %+3.0f->%+3.0f lat=%d  mean=%+8.1f min=%+8.1f max=%+8.1f (%+6.2f ms) width=%6.1f smp\n",
                         names[e], d[0], d[1], lat, sum / 24, mn, mx, sum / 24 / SR * 1000, wsum / 24);
        }
}
