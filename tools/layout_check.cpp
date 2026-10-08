// Offline check (tickets 20, 21): Layout JSON validation/clamping + Block playback. Exit code 0 = pass.
// Run: build\Release\layout_check_artefacts\Release\layout_check.exe
#include "../src/Layout.h"
#include <cstdio>
#include <memory>

static int failures = 0;
#define CHECK(c) do { if (! (c)) { std::printf ("FAIL line %d: %s\n", __LINE__, #c); ++failures; } } while (0)

static juce::var L (const char* json) { return layout::sanitise (juce::JSON::parse (json)); }
static juce::String D (const char* json) { return juce::JSON::toString (layout::sanitiseDuration (juce::JSON::parse (json)), true); }

int main()
{
    // Garbage in -> valid default Layout
    for (auto* bad : { "", "42", "[1,2]", "{\"shapes\":7,\"bindings\":\"x\"}" })
    {
        auto l = L (bad);
        CHECK ((int) l["version"] == 1);
        CHECK (l["shapes"].size() == 0 && l["bindings"].size() == 0);
        CHECK ((int) l["globalDuration"]["num"] == 1 && (int) l["globalDuration"]["den"] == 8);
    }

    // Durations
    CHECK (D (R"({"ms":0})") == R"({"ms": 1.0})");
    CHECK (D (R"({"ms":99999})") == R"({"ms": 10000.0})");
    CHECK (D (R"({"bars":9})") == R"({"bars": 4})");
    CHECK (D (R"({"bars":0})") == R"({"bars": 1})");
    CHECK (D (R"({"num":6,"den":16})") == R"({"num": 3, "den": 8})");   // reduced
    CHECK (D (R"({"num":1,"den":200})") == R"({"num": 1, "den": 96})"); // floor 1/96
    CHECK (D (R"({"num":2,"den":1})") == R"({"num": 1, "den": 1})");    // ceiling 1/1
    CHECK (D (R"({"num":0,"den":4})") == "null");
    CHECK (D (R"({"num":"a","den":4})") == "null");
    CHECK (D (R"({})") == "null");

    // Shapes + bindings
    auto l = L (R"({
        "version": 7, "name": "T", "extra": true,
        "globalDuration": { "ms": 300 },
        "shapes": [
            { "id": "a", "points": [[0.5, 2], [0.2, -3], "junk", [9, 0]], "tension": [5] },
            { "id": "a", "points": [[0, 0], [1, 1]] },
            { "id": "one", "points": [[0.3, 0.5]] },
            { "id": "none", "points": [] },
            { "points": [[0, 0], [1, 1]] }
        ],
        "bindings": [
            { "note": 60, "block": { "shape": "a", "amount": 99, "duration": { "bars": 2 } } },
            { "note": 60, "block": { "shape": "one", "amount": 1 } },
            { "note": 61, "block": { "shape": "missing", "amount": 1 } },
            { "note": 128, "block": { "shape": "a", "amount": 1 } },
            { "note": 62, "block": { "shape": "one", "amount": -30, "duration": { "num": 0, "den": 1 } } }
        ]
    })");
    CHECK ((int) l["version"] == 1 && l["name"] == "T" && ! l.hasProperty ("extra"));
    CHECK ((double) l["globalDuration"]["ms"] == 300.0);
    CHECK (l["shapes"].size() == 3);                                     // dup "a" and empty "none" dropped
    const auto& a = l["shapes"][0];
    CHECK (a["points"].size() == 3);                                     // "junk" dropped
    CHECK ((double) a["points"][0][0] == 0.0 && (double) a["points"][0][1] == -1.0);  // sorted, first t = 0, clamped
    CHECK ((double) a["points"][1][1] == 1.0);
    CHECK ((double) a["points"][2][0] == 1.0);                           // last t = 1
    CHECK (a["tension"].size() == 2 && (double) a["tension"][0] == 1.0 && (double) a["tension"][1] == 0.0);
    CHECK (l["shapes"][1]["points"].size() == 2);                        // single point duplicated
    CHECK (l["shapes"][2]["id"] == "s5");                                // missing id -> generated
    CHECK (l["bindings"].size() == 2);                                   // dup note, missing shape, note 128 dropped
    CHECK ((double) l["bindings"][0]["block"]["amount"] == 24.0);
    CHECK ((int) l["bindings"][0]["block"]["duration"]["bars"] == 2);
    CHECK ((double) l["bindings"][1]["block"]["amount"] == -24.0);
    CHECK (! l["bindings"][1]["block"].hasProperty ("duration"));       // invalid -> Global Duration

    // 2..64 points
    juce::String many = R"({"shapes":[{"id":"m","points":[)";
    for (int i = 0; i < 100; ++i) many << (i ? "," : "") << "[" << i / 99.0 << ",0]";
    many << "]}]}";
    CHECK (L (many.toRawUTF8())["shapes"][0]["points"].size() == 64);

    // Round-trip is stable (sanitise is idempotent)
    const auto s1 = juce::JSON::toString (l, true);
    CHECK (juce::JSON::toString (layout::sanitise (juce::JSON::parse (s1)), true) == s1);

    // Factory Shapes all valid, instant first
    CHECK (layout::factoryShapes().size() == 7 && layout::factoryShapes()[0]["id"] == "instant");

    // ---- Playback (ticket 21) ----
    auto pl = L (R"({
        "globalDuration": { "num": 1, "den": 4 },
        "shapes": [
            { "id": "linear", "points": [[0,0],[1,1]] },
            { "id": "instant", "points": [[0,1],[1,1]] },
            { "id": "exp", "points": [[0,0],[1,1]], "tension": [0.5] },
            { "id": "log", "points": [[0,0],[1,1]], "tension": [-1] },
            { "id": "up-down", "points": [[0,0],[0.5,1],[1,0]] },
            { "id": "stairs", "points": [[0,0.25],[0.25,0.25],[0.25,0.5],[0.5,0.5],[0.5,0.75],[0.75,0.75],[0.75,1],[1,1]] }
        ],
        "bindings": [
            { "note": 60, "block": { "shape": "linear", "amount": 12, "duration": { "ms": 1000 } } },
            { "note": 62, "block": { "shape": "instant", "amount": -5, "duration": { "ms": 1000 } } },
            { "note": 64, "block": { "shape": "exp", "amount": 1 } },
            { "note": 65, "block": { "shape": "up-down", "amount": 1 } },
            { "note": 66, "block": { "shape": "stairs", "amount": 1 } },
            { "note": 67, "block": { "shape": "log", "amount": 1 } },
            { "note": 68, "block": { "shape": "linear", "amount": 1, "duration": { "bars": 1 } } }
        ]
    })");
    auto snap = std::make_unique<pb::Snapshot>();
    layout::compile (pl, *snap);
    const auto& S = *snap;
    const auto near = [] (double x, double y) { return std::abs (x - y) < 1e-4; };

    // Curve eval: tension u^(2^(3k)), vertical steps take the value after the step, Amount sign kept
    CHECK (S.b[60].bound && ! S.b[61].bound && S.b[62].amount == -5.0f);
    CHECK (near (pb::evalCurve (S.b[60], 0.25), 0.25));
    CHECK (near (pb::evalCurve (S.b[64], 0.5), std::pow (0.5, std::pow (2.0, 1.5))));   // + = slow start
    CHECK (near (pb::evalCurve (S.b[67], 0.5), std::pow (0.5, 1.0 / 8)));               // -1 = u^(1/8)
    CHECK (near (pb::evalCurve (S.b[65], 0.5), 1) && near (pb::evalCurve (S.b[65], 0.75), 0.5) && near (pb::evalCurve (S.b[65], 1), 0));
    CHECK (near (pb::evalCurve (S.b[66], 0.2499), 0.25) && near (pb::evalCurve (S.b[66], 0.25), 0.5));
    CHECK (near (pb::evalCurve (S.b[66], 0.75), 1) && near (pb::evalCurve (S.b[66], 1), 1));

    // Duration -> samples (48k): 1/4 @120 = 24000, 1 bar of 6/8 @120 = 3 quarters = 72000, ms
    const double sr = 48000, q44 = pb::quartersPerBar (4, 4), q68 = pb::quartersPerBar (6, 8);
    CHECK (near (pb::durationSamples (S.b[64].dur, sr, 120, q44), 24000));
    CHECK (near (pb::durationSamples (S.b[68].dur, sr, 120, q68), 72000));
    CHECK (near (pb::durationSamples (S.b[68].dur, sr, 120, q44), 96000));
    CHECK (near (pb::durationSamples (S.b[60].dur, sr, 60, q68), 48000));   // ms ignores tempo

    // Tempo change mid-Block: half of 1/4 at 120 (12000 smp), then 60 bpm -> remaining half takes 24000
    {
        pb::Player p;
        p.noteOn (S, 64);
        for (int i = 0; i < 12000; i += 32) p.advance (S, 32, sr, 120, q44);
        CHECK (near (p.active()->pos, 0.5));
        for (int i = 0; i < 23968; i += 32) p.advance (S, 32, sr, 60, q44);
        CHECK (p.active()->pos < 1);
        p.advance (S, 32, sr, 60, q44);
        CHECK (near (p.active()->pos, 1));
    }

    // Note Stack
    {
        pb::Player p;
        CHECK (p.value (S) == 0);                      // empty = Base Pitch
        p.noteOn (S, 60);
        p.advance (S, 24000, sr, 120, q44);            // linear 12 st over 1 s -> half way
        CHECK (near (p.value (S), 6));
        p.noteOn (S, 62);                              // last note wins
        CHECK (near (p.value (S), -5));
        p.advance (S, 12000, sr, 120, q44);
        p.noteOn (S, 61);                              // unbound: ignored
        CHECK (p.depth == 2 && near (p.value (S), -5));
        p.noteOff (62);                                // fall back to 60 at its own clock (0.75)
        CHECK (near (p.value (S), 9));
        p.advance (S, 96000, sr, 120, q44);            // outlasts Duration: holds end
        CHECK (near (p.value (S), 12));
        p.noteOff (60);                                // snap to Base Pitch
        CHECK (p.value (S) == 0 && p.active() == nullptr);
        p.noteOff (60);                                // note-off on empty stack: still Base
        CHECK (p.value (S) == 0);
        p.noteOn (S, 60); p.noteOn (S, 62); p.noteOn (S, 60);   // re-press moves to top, restarts clock
        CHECK (p.depth == 2 && p.active()->note == 60 && p.value (S) == 0);
        p.clear();
        CHECK (p.depth == 0);
    }

    std::printf (failures ? "layout_check: %d FAILED\n" : "layout_check: all passed\n", failures);
    return failures ? 1 : 0;
}
