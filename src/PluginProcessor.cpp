#include "PluginProcessor.h"
#include "PluginEditor.h"

static juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "engine", 1 }, "Engine",
        juce::StringArray { "Signalsmith", "Signalsmith LowLat", "Rubber Band",
                            "Mono fat1", "Mono fat1 Fast", "Mono PSOLA" }, 0));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "pitch", 1 }, "Pitch",
        juce::NormalisableRange<float> (-24.0f, 24.0f, 0.01f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel ("st")));
    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "formant", 1 }, "Formant", false));
    return layout;
}

ShiftKeyProcessor::ShiftKeyProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    engineParam  = apvts.getRawParameterValue ("engine");
    pitchParam   = apvts.getRawParameterValue ("pitch");
    formantParam = apvts.getRawParameterValue ("formant");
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
        e->prepare (sampleRate);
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
    e.setShiftSemitones (pitchParam->load());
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

void ShiftKeyProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void ShiftKeyProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ShiftKeyProcessor();
}
