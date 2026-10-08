#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include "PitchShifter.h"

class ShiftKeyProcessor final : public juce::AudioProcessor
{
public:
    ShiftKeyProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;
    std::atomic<int> lastNote { -1 };      // last MIDI note-on seen, for the UI
    std::atomic<int> noteOnCount { 0 };

private:
    std::atomic<float>* engineParam = nullptr;
    std::atomic<float>* pitchParam = nullptr;
    std::atomic<float>* formantParam = nullptr;

    // ponytail: A/B prototype keeps all engines prepared; v1 keeps one.
    std::unique_ptr<PitchShifter> engines[6];
    int curEngine = -1;
    juce::AudioBuffer<float> dry, wet;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ShiftKeyProcessor)
};
