#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include "PitchShifter.h"
#include "Layout.h"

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

    // Hidden project state (ticket 10): used when the host reports no tempo / meter. Read by ticket 21's Block clock.
    std::atomic<double> fallbackBpm { 120.0 };
    std::atomic<int> fallbackMeterNum { 4 }, fallbackMeterDen { 4 };

    // MIDI Learn: note of the armed Block, -1 = none. Ticket 21's MIDI handler consumes the next note-on.
    std::atomic<int> learnBlock { -1 };

    // Layout + its undo history. Message thread only.
    const juce::var& getLayout() const { return currentLayout; }
    // Sanitises, records undo (if undoable), notifies onLayoutChanged. Ticket 21: compile the audio-thread snapshot here.
    void setLayout (const juce::var& newLayout, const juce::String& reason, bool undoable = true);
    bool undoLayout();
    bool redoLayout();
    bool canUndo() const { return ! undoStack.empty(); }
    bool canRedo() const { return ! redoStack.empty(); }
    std::function<void (const juce::String& reason)> onLayoutChanged;   // set by the editor

    static juce::File presetDir (const char* sub);   // %APPDATA%\ShiftKey\{Layouts,Shapes}

private:
    std::atomic<float>* engineParam = nullptr;
    std::atomic<float>* basePitchParam = nullptr;
    std::atomic<float>* fineParam = nullptr;
    std::atomic<float>* formantParam = nullptr;
    std::atomic<float>* qualityParam = nullptr;

    juce::var currentLayout = layout::defaultLayout();
    std::vector<juce::var> undoStack, redoStack;   // ponytail: whole-Layout snapshots, capped; diffs if memory matters

    // ponytail: A/B prototype keeps all engines prepared; v1 keeps one.
    std::unique_ptr<PitchShifter> engines[6];
    int curEngine = -1;
    juce::AudioBuffer<float> dry, wet;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ShiftKeyProcessor)
};
