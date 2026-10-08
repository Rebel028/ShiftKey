// Offline check (ticket 20): Layout JSON validation/clamping. Exit code 0 = pass.
// Run: build\Release\layout_check_artefacts\Release\layout_check.exe
#include "../src/Layout.h"
#include <cstdio>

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

    std::printf (failures ? "layout_check: %d FAILED\n" : "layout_check: all passed\n", failures);
    return failures ? 1 : 0;
}
