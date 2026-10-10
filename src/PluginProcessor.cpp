#include "PluginProcessor.h"
#include "PluginEditor.h"

// Param IDs are the bridge ids (ticket 13). Automatable: basePitch, fine, mix, formant, engine.
// Project settings (non-automatable, still host state): midiChannel, mixLaw, dryAlign, quality.
static juce::AudioProcessorValueTreeState::ParameterLayout createParams()
{
    using namespace juce;
    const auto fixed = AudioParameterChoiceAttributes().withAutomatable (false);
    StringArray channels { "Omni" };
    for (int i = 1; i <= 16; ++i) channels.add (String (i));

    AudioProcessorValueTreeState::ParameterLayout l;
    l.add (std::make_unique<AudioParameterInt> (ParameterID { "basePitch", 1 }, "Base Pitch", -24, 24, 0,
                                                AudioParameterIntAttributes().withLabel ("st")));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "fine", 1 }, "Fine", NormalisableRange<float> (-100.0f, 100.0f, 0.1f), 0.0f,
                                                  AudioParameterFloatAttributes().withLabel ("ct")));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "mix", 1 }, "Mix", NormalisableRange<float> (0.0f, 1.0f), 1.0f));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "formant", 1 }, "Formant", false));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "engine", 1 }, "Engine",
        StringArray (engineNames, (int) std::size (engineNames)), 0));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "midiChannel", 1 }, "MIDI Channel", channels, 0, fixed));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "mixLaw", 1 }, "Mix Law", StringArray { "Linear", "Equal Power" }, 0, fixed));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "dryAlign", 1 }, "Dry Alignment", true,
                                                 AudioParameterBoolAttributes().withAutomatable (false)));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "quality", 1 }, "Quality", StringArray { "Normal", "High" }, 0, fixed));
    return l;
}

// Block clock delay per engine at 48 kHz (tickets 15, 18): late start so the shift lands on the note. Scaled by sample rate.
static constexpr int clockDelay48k[] = {
#if SHIFTKEY_HAVE_PITCHWING
    0,   // Pitchwing: measured late, never early (ticket 27)
#endif
    2880, 960, 0, 1040, 150, 0 };
static_assert (std::size (clockDelay48k) == std::size (engineNames));

ShiftKeyProcessor::ShiftKeyProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createParams())
{
    engineParam      = apvts.getRawParameterValue ("engine");
    basePitchParam   = apvts.getRawParameterValue ("basePitch");
    fineParam        = apvts.getRawParameterValue ("fine");
    formantParam     = apvts.getRawParameterValue ("formant");
    qualityParam     = apvts.getRawParameterValue ("quality");
    mixParam         = apvts.getRawParameterValue ("mix");
    mixLawParam      = apvts.getRawParameterValue ("mixLaw");
    dryAlignParam    = apvts.getRawParameterValue ("dryAlign");
    midiChannelParam = apvts.getRawParameterValue ("midiChannel");
    int e = 0;   // order = engineNames
#if SHIFTKEY_HAVE_PITCHWING
    engines[e++] = std::make_unique<PitchwingShifter>();
#endif
    engines[e++] = std::make_unique<StretchShifter> (false);
    engines[e++] = std::make_unique<StretchShifter> (true);
    engines[e++] = std::make_unique<RubberBandShifter>();
    engines[e++] = std::make_unique<Fat1Shifter> (false);
    engines[e++] = std::make_unique<Fat1Shifter> (true);
    engines[e++] = std::make_unique<PsolaShifter>();
    live = new pb::Snapshot();
    layout::compile (currentLayout, *live);
}

ShiftKeyProcessor::~ShiftKeyProcessor()
{
    cancelPendingUpdate();
    delete live;
    delete pending.load();
    delete trash.load();
}

bool ShiftKeyProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto out = l.getMainOutputChannelSet();
    return out == l.getMainInputChannelSet()
        && (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo());
}

void ShiftKeyProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    int maxLatency = 0;
    for (auto& e : engines)
    {
        e->setHighQuality (qualityParam->load() > 0.5f);   // Quality applies here only (allocates)
        e->prepare (sampleRate);
        maxLatency = juce::jmax (maxLatency, e->latencySamples());
    }
    dry.setSize (2, samplesPerBlock);
    wet.setSize (2, samplesPerBlock);
    uiMidi.ensureSize (2048);
    dryDelay.setSize (2, maxLatency + 1);   // fits every engine, so an engine switch only moves the read tap
    dryDelay.clear();
    delayPos = 0;
    curEngine = juce::jlimit (0, (int) std::size (engines) - 1, (int) engineParam->load());
    setLatencySamples (engines[curEngine]->latencySamples());
    clearNotes();
}

void ShiftKeyProcessor::clearNotes()
{
    player.clear();
    qSize = 0;
    if (const auto w = midiFifo.write (1); w.blockSize1 > 0)
        midiEvents[w.startIndex1] = -1;
}

void ShiftKeyProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;

    if (trash.load() == nullptr)
        if (auto* p = pending.exchange (nullptr))
        {
            trash.store (live);
            live = p;
            triggerAsyncUpdate();
        }
    const auto& snap = *live;

    // Tempo + meter: host whenever reported (playing or stopped), else the hidden fallbacks.
    double bpm = fallbackBpm.load(), qpb = pb::quartersPerBar (fallbackMeterNum.load(), fallbackMeterDen.load());
    bool playing = false;
    if (auto* ph = getPlayHead())
        if (const auto pos = ph->getPosition())
        {
            if (const auto b = pos->getBpm(); b && *b > 0) bpm = *b;
            if (const auto ts = pos->getTimeSignature(); ts && ts->numerator > 0 && ts->denominator > 0)
                qpb = pb::quartersPerBar (ts->numerator, ts->denominator);
            playing = pos->getIsPlaying();
        }
    if (wasPlaying && ! playing) clearNotes();
    wasPlaying = playing;

    const int idx = juce::jlimit (0, (int) std::size (engines) - 1, (int) engineParam->load());
    if (idx != curEngine)
    {
        curEngine = idx;
        engines[idx]->reset();
        setLatencySamples (engines[idx]->latencySamples());
    }
    const double sr = getSampleRate();
    const auto delay = (juce::int64) std::lround (clockDelay48k[curEngine] * sr / 48000.0);

    // MIDI -> delayed event queue. A shrinking delay (engine switch) only holds new events behind older ones.
    const int channel = (int) midiChannelParam->load();   // 0 = Omni
    const auto feed = [this] (int v) { if (const auto w = midiFifo.write (1); w.blockSize1 > 0) midiEvents[w.startIndex1] = v; };
    const auto push = [this] (Event ev) { if (qSize < (int) std::size (queue)) queue[(qHead + qSize++) % std::size (queue)] = ev; };   // ponytail: full queue drops
    uiMidi.clear();
    uiKeys.processNextMidiBuffer (uiMidi, 0, buffer.getNumSamples(), true);
    for (auto* src : { &midi, &uiMidi })
    for (const auto meta : *src)
    {
        const auto m = meta.getMessage();
        if (channel > 0 && m.getChannel() != channel && src == &midi) continue;   // UI notes always accepted
        const auto t = now + meta.samplePosition + delay;
        const int note = m.getNoteNumber();
        if (m.isNoteOn())
        {
            if (int armed = learnBlock.load(); armed >= 0 && learnBlock.compare_exchange_strong (armed, -1))
            {
                learned = armed << 8 | note;   // Learn note only binds, doesn't play
                triggerAsyncUpdate();
                continue;
            }
            feed (note | 1 << 8 | (snap.b[note].bound ? 1 << 9 : 0));
            push ({ t, 1, note });
        }
        else if (m.isNoteOff())
        {
            feed (note | (snap.b[note].bound ? 1 << 9 : 0));
            push ({ t, 0, note });
        }
        else if (m.isAllNotesOff() || m.isAllSoundOff())   // CC123 / CC120; CC64 ignored
        {
            feed (-1);
            push ({ t, 2, 0 });
        }
    }

    const int n = buffer.getNumSamples();
    const int nch = buffer.getNumChannels();
    if (nch == 0 || n == 0)
        return;

    auto& e = *engines[curEngine];
    e.setFormant (formantParam->load() > 0.5f);
    const float base = basePitchParam->load() + fineParam->load() * 0.01f;
    const float mix = mixParam->load();
    const bool equalPower = mixLawParam->load() > 0.5f;
    const float gw = equalPower ? std::sin (mix * juce::MathConstants<float>::halfPi) : mix;
    const float gd = equalPower ? std::cos (mix * juce::MathConstants<float>::halfPi) : 1.0f - mix;
    const int size = dryDelay.getNumSamples();
    const int lat = dryAlignParam->load() > 0.5f ? juce::jmin (getLatencySamples(), size - 1) : 0;
    float semis = base;

    // Host blocks larger than prepared: process in prepared-size slices (dry/wet are sized at prepare, no reallocation).
    const int slice = dry.getNumSamples();
    if (slice == 0) return;   // not prepared
    for (int off = 0; off < n; off += slice)
    {
        const int sn = juce::jmin (slice, n - off);
        dry.copyFrom (0, 0, buffer, 0, off, sn);
        dry.copyFrom (1, 0, buffer, nch > 1 ? 1 : 0, off, sn);

        // Split at (delayed) MIDI events, then 32-sample sub-chunks; shift set before each chunk.
        for (int i = 0; i < sn;)
        {
            for (; qSize > 0 && queue[qHead].t <= now + i; qHead = (qHead + 1) % (int) std::size (queue), --qSize)
            {
                const auto& ev = queue[qHead];
                if (ev.type == 1)      player.noteOn (snap, ev.note);
                else if (ev.type == 0) player.noteOff (ev.note);
                else                   player.clear();
            }
            int len = juce::jmin (32, sn - i);
            if (qSize > 0) len = (int) juce::jmin ((juce::int64) len, queue[qHead].t - (now + i));
            semis = base + player.value (snap);   // no clamp (ticket 11)
            e.setShiftSemitones (semis);
            const float* in[2] = { dry.getReadPointer (0, i), dry.getReadPointer (1, i) };
            float* out[2] = { wet.getWritePointer (0, i), wet.getWritePointer (1, i) };
            e.process (in, out, len);
            player.advance (snap, len, sr, bpm, qpb);
            i += len;
        }
        now += sn;

        // Mix: dry delayed by reported latency (alignment on) or raw (off); linear or equal-power law.
        for (int c = 0; c < 2; ++c)
        {
            auto* d = dryDelay.getWritePointer (c);
            const auto* x = dry.getReadPointer (c);
            const auto* w = wet.getReadPointer (c);
            auto* o = c < nch ? buffer.getWritePointer (c, off) : nullptr;
            for (int i = 0, p = delayPos; i < sn; ++i, p = p + 1 == size ? 0 : p + 1)
            {
                d[p] = x[i];
                if (o != nullptr) o[i] = gd * d[p >= lat ? p - lat : p - lat + size] + gw * w[i];
            }
        }
        delayPos = (delayPos + sn) % size;
    }

    const auto* a = player.active();
    uiSemis = semis;
    uiBlock = a != nullptr ? a->note : -1;
    uiPos = a != nullptr ? (float) a->pos : 0.0f;
}

juce::AudioProcessorEditor* ShiftKeyProcessor::createEditor()
{
    return new ShiftKeyEditor (*this);
}

// Host state = one XML chunk: APVTS params + hidden project state + Layout JSON (ticket 09).
void ShiftKeyProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("fallbackBpm", fallbackBpm.load(), nullptr);
    state.setProperty ("fallbackMeterNum", fallbackMeterNum.load(), nullptr);
    state.setProperty ("fallbackMeterDen", fallbackMeterDen.load(), nullptr);
    state.setProperty ("layout", juce::JSON::toString (currentLayout, true), nullptr);
    state.setProperty ("engineName", engineNames[juce::jlimit (0, (int) std::size (engines) - 1, (int) engineParam->load())], nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

// ponytail: assumes the message thread (VST3 setState is a UI-thread call); post to it if another host disagrees.
void ShiftKeyProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        return;
    auto state = juce::ValueTree::fromXml (*xml);
    // Engine by name, so projects survive builds with/without Pitchwing. No engineName = pre-ticket-28 project: index into this legacy list.
    static const char* legacy[] = { "Signalsmith", "Signalsmith LowLat", "Rubber Band", "Mono fat1", "Mono fat1 Fast", "Mono PSOLA", "Pitchwing" };
    auto engine = state.getChildWithProperty ("id", "engine");
    const auto name = state.getProperty ("engineName", legacy[juce::jlimit (0, 6, (int) engine.getProperty ("value"))]).toString();
    if (engine.isValid())   // unknown name (Pitchwing project, build without it) -> default engine
        engine.setProperty ("value", juce::jmax (0, juce::StringArray (engineNames, (int) std::size (engineNames)).indexOf (name)), nullptr);
    apvts.replaceState (state);
    fallbackBpm      = juce::jlimit (20.0, 999.0, (double) state.getProperty ("fallbackBpm", 120.0));
    fallbackMeterNum = juce::jlimit (1, 32, (int) state.getProperty ("fallbackMeterNum", 4));
    fallbackMeterDen = juce::jlimit (1, 32, (int) state.getProperty ("fallbackMeterDen", 4));
    undoStack.clear();
    redoStack.clear();
    setLayout (juce::JSON::parse (state.getProperty ("layout").toString()), "load", false);
}

void ShiftKeyProcessor::setLayout (const juce::var& newLayout, const juce::String& reason, bool undoable)
{
    if (undoable)
    {
        undoStack.push_back (currentLayout);
        if (undoStack.size() > 200) undoStack.erase (undoStack.begin());
        redoStack.clear();
    }
    currentLayout = layout::sanitise (newLayout);
    publish();
    if (onLayoutChanged) onLayoutChanged (reason);
}

bool ShiftKeyProcessor::undoLayout()
{
    if (undoStack.empty()) return false;
    redoStack.push_back (currentLayout);
    currentLayout = undoStack.back();
    undoStack.pop_back();
    publish();
    if (onLayoutChanged) onLayoutChanged ("undo");
    return true;
}

bool ShiftKeyProcessor::redoLayout()
{
    if (redoStack.empty()) return false;
    undoStack.push_back (currentLayout);
    currentLayout = redoStack.back();
    redoStack.pop_back();
    publish();
    if (onLayoutChanged) onLayoutChanged ("redo");
    return true;
}

void ShiftKeyProcessor::publish()
{
    auto* s = new pb::Snapshot();
    layout::compile (currentLayout, *s);
    delete pending.exchange (s);   // never picked up by the audio thread -> ours to free
    delete trash.exchange (nullptr);
}

void ShiftKeyProcessor::handleAsyncUpdate()
{
    delete trash.exchange (nullptr);
    const int l = learned.exchange (-1);
    if (l < 0) return;

    // Learn: move the armed Block's Binding to the new note; a Block already on that note is replaced.
    const int from = l >> 8, to = l & 127;
    auto next = layout::sanitise (currentLayout);   // deep copy
    auto* bindings = next["bindings"].getArray();
    juce::var moved;
    for (auto& b : *bindings)
        if ((int) b["note"] == from) moved = b;
    if (! moved.isObject()) return;   // ponytail: armed note has no Binding (UI only arms bound keys); UI stays armed
    lastLearn = { from, to, from != to && bindings->removeIf ([to] (const juce::var& b) { return (int) b["note"] == to; }) > 0 };
    moved.getDynamicObject()->setProperty ("note", to);
    setLayout (next, "learn");
}

juce::File ShiftKeyProcessor::presetDir (const char* sub)
{
    auto d = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("ShiftKey").getChildFile (sub);
    d.createDirectory();
    return d;
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ShiftKeyProcessor();
}
