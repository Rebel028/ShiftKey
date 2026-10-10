// Headless processor check (ticket 24): Binding + MIDI note-on/off through ShiftKeyProcessor::processBlock,
// mixed host block sizes (incl. > prepared size), transport stopped and playing, state round-trip. Exit 0 = pass.
// Run: build\Release\midi_check.exe
#include "../src/PluginProcessor.h"
#include <cstdio>

static int failures = 0;
#define CHECK(c) do { if (! (c)) { std::printf ("FAIL line %d: %s\n", __LINE__, #c); ++failures; } } while (0)

struct PlayHead final : juce::AudioPlayHead
{
    bool playing = false;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p;
        p.setBpm (120.0);
        p.setIsPlaying (playing);
        return p;
    }
};

// Runs n samples in host blocks cycling through `sizes`; note events placed at absolute sample offsets.
struct Run
{
    ShiftKeyProcessor& p;
    juce::AudioBuffer<float> buf { 2, 4096 };
    juce::int64 t = 0;
    int k = 0;
    std::vector<std::pair<juce::int64, juce::MidiMessage>> events;

    void go (juce::int64 n)
    {
        static const int sizes[] = { 512, 64, 1000, 7, 2048, 480, 32 };
        for (const auto end = t + n; t < end;)
        {
            const int bs = (int) juce::jmin ((juce::int64) sizes[k++ % std::size (sizes)], end - t);
            juce::MidiBuffer midi;
            for (auto& [at, m] : events)
                if (at >= t && at < t + bs) midi.addEvent (m, (int) (at - t));
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < bs; ++i) buf.setSample (c, i, 0.3f * std::sin (0.0288f * float (t + i)));
            juce::AudioBuffer<float> view (buf.getArrayOfWritePointers(), 2, bs);
            p.processBlock (view, midi);
            t += bs;
        }
    }
};

static const char* layoutJson = R"({ "shapes": [ { "id": "instant", "points": [[0,1],[1,1]] } ],
    "bindings": [ { "note": 36, "block": { "shape": "instant", "amount": -12 } },
                  { "note": 60, "block": { "shape": "instant", "amount": 7 } } ] })";

static void scenario (ShiftKeyProcessor& p, bool playing, int channel)
{
    PlayHead ph;
    ph.playing = playing;
    p.setPlayHead (&ph);
    p.setRateAndBufferSizeDetails (48000, 512);   // as the VST3 wrapper does before prepareToPlay
    p.prepareToPlay (48000, 512);
    const juce::int64 delay = 2880;   // engine 0 (Signalsmith) Block clock delay at 48k
    Run r { p };
    r.events = { { 1000, juce::MidiMessage::noteOn (channel, 60, (juce::uint8) 100) },
                 { 30000, juce::MidiMessage::noteOn (channel, 36, (juce::uint8) 100) },
                 { 50000, juce::MidiMessage::noteOff (channel, 36) },
                 { 70000, juce::MidiMessage::noteOff (channel, 60) },
                 { 90000, juce::MidiMessage::noteOn (channel, 61, (juce::uint8) 100) } };   // unbound
    r.go (1000 + delay - 600);
    CHECK (p.uiSemis.load() == 0.0f);                 // not yet due
    r.go (2000);
    CHECK (p.uiSemis.load() == 7.0f && p.uiBlock.load() == 60);
    r.go (30000 + delay + 2000 - r.t);
    CHECK (p.uiSemis.load() == -12.0f && p.uiBlock.load() == 36);
    r.go (50000 + delay + 2000 - r.t);
    CHECK (p.uiSemis.load() == 7.0f);                 // falls back to held 60
    r.go (70000 + delay + 2000 - r.t);
    CHECK (p.uiSemis.load() == 0.0f && p.uiBlock.load() == -1);
    r.go (90000 + delay + 2000 - r.t);
    CHECK (p.uiSemis.load() == 0.0f);
    p.setPlayHead (nullptr);
}

int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    {
        ShiftKeyProcessor p;
        p.setLayout (juce::JSON::parse (layoutJson), "test");
        auto* eng = p.apvts.getParameter ("engine");   // delays below assume Signalsmith; round-trip checks it's restored by name
        eng->setValueNotifyingHost (eng->convertTo0to1 ((float) juce::StringArray (engineNames, (int) std::size (engineNames)).indexOf ("Signalsmith")));
        for (bool playing : { false, true })
            for (int ch : { 1, 10 })
                scenario (p, playing, ch);

        // Host state round-trip (REAPER project load): a fresh instance plays the restored Binding.
        juce::MemoryBlock state;
        p.getStateInformation (state);
        ShiftKeyProcessor q;
        q.setStateInformation (state.getData(), (int) state.getSize());
        CHECK (q.apvts.getParameter ("engine")->getCurrentValueAsText() == "Signalsmith");
        {   // pre-ticket-28 project (no engineName): value indexes the legacy list, 0 = Signalsmith in any build
            auto x = juce::AudioProcessor::getXmlFromBinary (state.getData(), (int) state.getSize());
            x->removeAttribute ("engineName");
            x->getChildByAttribute ("id", "engine")->setAttribute ("value", 0);
            juce::MemoryBlock old;
            juce::AudioProcessor::copyXmlToBinary (*x, old);
            ShiftKeyProcessor o;
            o.setStateInformation (old.getData(), (int) old.getSize());
            CHECK (o.apvts.getParameter ("engine")->getCurrentValueAsText() == "Signalsmith");
        }
        scenario (q, true, 1);

        // Piano strip click (ticket 25): uiKeys note bypasses the channel filter and shifts like a played note.
        q.apvts.getParameter ("midiChannel")->setValueNotifyingHost (q.apvts.getParameter ("midiChannel")->convertTo0to1 (2));
        Run r { q };
        q.uiKeys.noteOn (1, 60, 1.0f);
        r.go (2880 + 2000);
        CHECK (q.uiSemis.load() == 7.0f && q.uiBlock.load() == 60);
        q.uiKeys.allNotesOff (0);   // editor close
        r.go (2880 + 2000);
        CHECK (q.uiSemis.load() == 0.0f && q.uiBlock.load() == -1);
    }
    std::printf (failures ? "midi_check: %d FAILED\n" : "midi_check: all passed\n", failures);
    return failures ? 1 : 0;
}
