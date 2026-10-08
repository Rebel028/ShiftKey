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
        StringArray { "Signalsmith", "Signalsmith LowLat", "Rubber Band", "Mono fat1", "Mono fat1 Fast", "Mono PSOLA" }, 0));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "midiChannel", 1 }, "MIDI Channel", channels, 0, fixed));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "mixLaw", 1 }, "Mix Law", StringArray { "Linear", "Equal Power" }, 0, fixed));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "dryAlign", 1 }, "Dry Alignment", true,
                                                 AudioParameterBoolAttributes().withAutomatable (false)));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "quality", 1 }, "Quality", StringArray { "Normal", "High" }, 0, fixed));
    return l;
}

ShiftKeyProcessor::ShiftKeyProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createParams())
{
    engineParam    = apvts.getRawParameterValue ("engine");
    basePitchParam = apvts.getRawParameterValue ("basePitch");
    fineParam      = apvts.getRawParameterValue ("fine");
    formantParam   = apvts.getRawParameterValue ("formant");
    qualityParam   = apvts.getRawParameterValue ("quality");
    engines[0] = std::make_unique<StretchShifter> (false);
    engines[1] = std::make_unique<StretchShifter> (true);
    engines[2] = std::make_unique<RubberBandShifter>();
    engines[3] = std::make_unique<Fat1Shifter> (false);
    engines[4] = std::make_unique<Fat1Shifter> (true);
    engines[5] = std::make_unique<PsolaShifter>();
}

bool ShiftKeyProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto out = l.getMainOutputChannelSet();
    return out == l.getMainInputChannelSet()
        && (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo());
}

void ShiftKeyProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    for (auto& e : engines)
    {
        e->setHighQuality (qualityParam->load() > 0.5f);   // Quality applies here only (allocates)
        e->prepare (sampleRate);
    }
    dry.setSize (2, samplesPerBlock);
    wet.setSize (2, samplesPerBlock);
    curEngine = (int) engineParam->load();
    setLatencySamples (engines[curEngine]->latencySamples());
}

void ShiftKeyProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;

    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        if (m.isNoteOn())
        {
            lastNote.store (m.getNoteNumber());
            noteOnCount.fetch_add (1);
        }
    }

    const int n = buffer.getNumSamples();
    const int nch = buffer.getNumChannels();
    if (nch == 0 || n == 0)
        return;

    const int idx = juce::jlimit (0, (int) std::size (engines) - 1, (int) engineParam->load());
    if (idx != curEngine)
    {
        curEngine = idx;
        engines[idx]->reset();
        setLatencySamples (engines[idx]->latencySamples());
    }
    auto& e = *engines[curEngine];
    // Ticket 21 replaces this with Base Pitch + fine + Active Block, per 32-sample sub-chunk; Mix lands there too.
    e.setShiftSemitones (basePitchParam->load() + fineParam->load() * 0.01f);
    e.setFormant (formantParam->load() > 0.5f);

    dry.copyFrom (0, 0, buffer, 0, 0, n);
    dry.copyFrom (1, 0, buffer, nch > 1 ? 1 : 0, 0, n);
    e.process (dry.getArrayOfReadPointers(), wet.getArrayOfWritePointers(), n);
    for (int c = 0; c < juce::jmin (nch, 2); ++c)
        buffer.copyFrom (c, 0, wet, c, 0, n);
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
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

// ponytail: assumes the message thread (VST3 setState is a UI-thread call); post to it if another host disagrees.
void ShiftKeyProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        return;
    const auto state = juce::ValueTree::fromXml (*xml);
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
    if (onLayoutChanged) onLayoutChanged (reason);
}

bool ShiftKeyProcessor::undoLayout()
{
    if (undoStack.empty()) return false;
    redoStack.push_back (currentLayout);
    currentLayout = undoStack.back();
    undoStack.pop_back();
    if (onLayoutChanged) onLayoutChanged ("undo");
    return true;
}

bool ShiftKeyProcessor::redoLayout()
{
    if (redoStack.empty()) return false;
    undoStack.push_back (currentLayout);
    currentLayout = redoStack.back();
    redoStack.pop_back();
    if (onLayoutChanged) onLayoutChanged ("redo");
    return true;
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
