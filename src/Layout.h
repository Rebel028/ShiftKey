#pragma once
#include <juce_core/juce_core.h>
#include <cmath>
#include <numeric>
#include "Playback.h"

// Layout JSON model (tickets 09, 10): loader validation/clamping + factory Shapes.
// A Layout is kept as a juce::var tree; sanitise() is the only way in (host state, presets, imports, UI edits).
namespace layout
{
inline bool num (const juce::var& v, double& out)
{
    if (! (v.isInt() || v.isInt64() || v.isDouble())) return false;
    out = (double) v;
    return std::isfinite (out);
}

// var::operator[] (int) asserts on non-arrays / out of range; this doesn't.
inline juce::var at (const juce::var& v, int i)
{
    auto* a = v.getArray();
    return a != nullptr && juce::isPositiveAndBelow (i, a->size()) ? a->getReference (i) : juce::var();
}

inline juce::var obj (std::initializer_list<std::pair<const char*, juce::var>> props)
{
    auto* o = new juce::DynamicObject();
    for (auto& [k, v] : props) o->setProperty (k, v);
    return juce::var (o);
}

// {ms} 1..10000 | {bars} 1..4 | {num,den} reduced, clamped to [1/96, 1/1]. Invalid -> void.
inline juce::var sanitiseDuration (const juce::var& d)
{
    double a, b;
    if (num (d["ms"], a))   return obj ({ { "ms", juce::jlimit (1.0, 10000.0, a) } });
    if (num (d["bars"], a)) return obj ({ { "bars", juce::jlimit (1, 4, (int) std::lround (a)) } });
    if (num (d["num"], a) && num (d["den"], b))
    {
        auto n = (juce::int64) std::llround (a), q = (juce::int64) std::llround (b);
        if (n <= 0 || q <= 0) return {};
        if (n * 96 < q) { n = 1; q = 96; }   // < 1/96
        if (n > q)      { n = 1; q = 1; }    // > 1/1
        const auto g = std::gcd (n, q);
        return obj ({ { "num", (int) (n / g) }, { "den", (int) (q / g) } });
    }
    return {};
}

// Breakpoint Curve: 2..64 points [t 0..1, v -1..1], t sorted, first t = 0, last t = 1; tension -1..1 per segment.
// Fewer than 1 valid point -> void (shape dropped).
inline juce::var sanitiseShape (const juce::var& s, const juce::String& fallbackId)
{
    std::vector<std::pair<double, double>> pts;
    if (auto* arr = s["points"].getArray())
        for (auto& p : *arr)
        {
            double t, v;
            if (pts.size() < 64 && num (at (p, 0), t) && num (at (p, 1), v))
                pts.push_back ({ juce::jlimit (0.0, 1.0, t), juce::jlimit (-1.0, 1.0, v) });
        }
    if (pts.empty()) return {};
    std::stable_sort (pts.begin(), pts.end(), [] (auto& x, auto& y) { return x.first < y.first; });
    if (pts.size() == 1) pts.push_back (pts[0]);
    pts.front().first = 0;
    pts.back().first = 1;

    juce::Array<juce::var> points, tension;
    for (auto& [t, v] : pts) points.add (juce::Array<juce::var> { t, v });
    for (size_t i = 0; i + 1 < pts.size(); ++i)
    {
        double k = 0;
        num (at (s["tension"], (int) i), k);
        tension.add (juce::jlimit (-1.0, 1.0, k));
    }
    const auto id = s["id"].isString() && s["id"].toString().isNotEmpty() ? s["id"].toString() : fallbackId;
    const auto name = s["name"].isString() ? s["name"].toString() : id;
    return obj ({ { "id", id }, { "name", name }, { "points", points }, { "tension", tension } });
}

inline juce::var defaultGlobalDuration() { return obj ({ { "num", 1 }, { "den", 8 } }); }

// Always returns a valid version-1 Layout. Unknown keys dropped (newer files load best-effort).
inline juce::var sanitise (const juce::var& in)
{
    juce::Array<juce::var> shapes, bindings;
    juce::StringArray ids;
    if (auto* arr = in["shapes"].getArray())
        for (int i = 0; i < arr->size(); ++i)
        {
            auto shape = sanitiseShape (arr->getReference (i), "s" + juce::String (i + 1));   // missing id -> position
            if (! shape.isObject() || ids.contains (shape["id"].toString())) continue;  // ponytail: duplicate id -> first wins
            ids.add (shape["id"].toString());
            shapes.add (shape);
        }

    bool used[128] {};
    if (auto* arr = in["bindings"].getArray())
        for (auto& b : *arr)
        {
            double note, amount = 0;
            const auto& blk = b["block"];
            if (! num (b["note"], note) || note < 0 || note > 127 || used[(int) note]) continue;
            if (! ids.contains (blk["shape"].toString())) continue;
            num (blk["amount"], amount);
            auto block = obj ({ { "shape", blk["shape"].toString() }, { "amount", juce::jlimit (-24.0, 24.0, amount) } });
            if (auto d = sanitiseDuration (blk["duration"]); d.isObject())
                block.getDynamicObject()->setProperty ("duration", d);
            used[(int) note] = true;
            bindings.add (obj ({ { "note", (int) note }, { "block", block } }));
        }

    auto gd = sanitiseDuration (in["globalDuration"]);
    return obj ({ { "version", 1 },
                  { "name", in["name"].isString() ? in["name"].toString() : juce::String ("Init") },
                  { "globalDuration", gd.isObject() ? gd : defaultGlobalDuration() },
                  { "shapes", shapes },
                  { "bindings", bindings } });
}

inline juce::var defaultLayout() { return sanitise ({}); }

// Factory Shapes: compiled in, immutable. Library pick copies one into the Layout (UI side).
inline const juce::var& factoryShapes()
{
    static const juce::var shapes = []
    {
        const auto parsed = juce::JSON::parse (R"([
            { "id": "instant", "name": "Instant", "points": [[0,1],[1,1]] },
            { "id": "linear",  "name": "Linear",  "points": [[0,0],[1,1]] },
            { "id": "exp",     "name": "Exp",     "points": [[0,0],[1,1]], "tension": [0.5] },
            { "id": "log",     "name": "Log",     "points": [[0,0],[1,1]], "tension": [-0.5] },
            { "id": "up-down", "name": "Up-down", "points": [[0,0],[0.5,1],[1,0]] },
            { "id": "s-curve", "name": "S-curve", "points": [[0,0],[0.5,0.5],[1,1]], "tension": [0.5,-0.5] },
            { "id": "stairs",  "name": "Stairs",
              "points": [[0,0.25],[0.25,0.25],[0.25,0.5],[0.5,0.5],[0.5,0.75],[0.75,0.75],[0.75,1],[1,1]] }
        ])");
        juce::Array<juce::var> out;
        for (auto& s : *parsed.getArray()) out.add (sanitiseShape (s, {}));
        return juce::var (out);
    }();
    return shapes;
}

inline pb::Duration toDuration (const juce::var& d)
{
    double a, b;
    if (num (d["ms"], a))   return { pb::Duration::ms, a };
    if (num (d["bars"], a)) return { pb::Duration::bars, a };
    if (num (d["num"], a) && num (d["den"], b)) return { pb::Duration::quarters, 4 * a / b };
    return {};
}

// Playback snapshot of a sanitised Layout (message thread; s must be freshly value-initialised).
inline void compile (const juce::var& l, pb::Snapshot& s)
{
    for (auto& bind : *l["bindings"].getArray())
    {
        const auto& blk = bind["block"];
        juce::var shape;
        for (auto& sh : *l["shapes"].getArray())
            if (sh["id"].toString() == blk["shape"].toString()) shape = sh;
        auto& b = s.b[(int) bind["note"]];
        b.bound = true;
        b.amount = (float) (double) blk["amount"];
        b.dur = toDuration (blk["duration"].isObject() ? blk["duration"] : l["globalDuration"]);
        b.n = shape["points"].size();
        for (int i = 0; i < b.n; ++i)
        {
            b.t[i] = (float) (double) at (at (shape["points"], i), 0);
            b.v[i] = (float) (double) at (at (shape["points"], i), 1);
            if (i + 1 < b.n) b.e[i] = (float) std::pow (2.0, 3.0 * (double) at (shape["tension"], i));
        }
    }
}
} // namespace layout
