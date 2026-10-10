#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include "PitchShifter.h"
#include "Layout.h"

// Engine choice list; saved by name (see setStateInformation). Pitchwing first (default) when built in.
inline constexpr const char* engineNames[] = {
#if SHIFTKEY_HAVE_PITCHWING
    "Pitchwing",
#endif
    "Signalsmith", "Signalsmith LowLat", "Rubber Band", "Mono fat1", "Mono fat1 Fast", "Mono PSOLA" };

class ShiftKeyProcessor final : public juce::AudioProcessor, private juce::AsyncUpdater
{
public:
    ShiftKeyProcessor();
    ~ShiftKeyProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void reset() override { clearNotes(); }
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
    // UI feed (audio thread -> editor timer). midiEvents: note | on << 8 | bound << 9; -1 = all notes off.
    juce::AbstractFifo midiFifo { 256 };
    int midiEvents[256] {};
    std::atomic<float> uiSemis { 0 }, uiPos { 0 };   // total shift, Active Block clock 0..1
    std::atomic<int> uiBlock { -1 };                 // Active Block note, -1 none

    // Hidden project state (ticket 10): used when the host reports no tempo / meter. Read by ticket 21's Block clock.
    std::atomic<double> fallbackBpm { 120.0 };
    std::atomic<int> fallbackMeterNum { 4 }, fallbackMeterDen { 4 };

    // MIDI Learn: note of the armed Block, -1 = none. processBlock consumes the next note-on (after the channel filter).
    std::atomic<int> learnBlock { -1 };

    // Piano strip clicks (ticket 25): editor calls noteOn/noteOff; merged into processBlock's MIDI, channel filter bypassed.
    juce::MidiKeyboardState uiKeys;
    struct { int from = -1, to = -1; bool replaced = false; } lastLearn;   // message thread; read on onLayoutChanged ("learn")

    // Layout + its undo history. Message thread only.
    const juce::var& getLayout() const { return currentLayout; }
    // Sanitises, records undo (if undoable), publishes the playback snapshot, notifies onLayoutChanged.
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
    std::atomic<float>* mixParam = nullptr;
    std::atomic<float>* mixLawParam = nullptr;
    std::atomic<float>* dryAlignParam = nullptr;
    std::atomic<float>* midiChannelParam = nullptr;

    void handleAsyncUpdate() override;   // frees retired snapshot, applies a Learn
    void publish();                      // currentLayout -> pending snapshot
    void clearNotes();

    // Snapshot hand-off: message thread fills `pending`; audio thread swaps it into `live` and parks the old one in
    // `trash` (only when trash is empty), message thread deletes trash. Audio thread never allocates or frees.
    pb::Snapshot* live = nullptr;
    std::atomic<pb::Snapshot*> pending { nullptr }, trash { nullptr };
    std::atomic<int> learned { -1 };     // armedNote << 8 | newNote, audio -> message thread

    pb::Player player;
    struct Event { juce::int64 t; int type, note; };   // type: 0 off, 1 on, 2 clear
    Event queue[1024];                                 // MIDI delayed by the engine's Block clock delay
    int qHead = 0, qSize = 0;
    juce::int64 now = 0;                               // samples since start
    bool wasPlaying = false;
    juce::AudioBuffer<float> dryDelay;                 // Mix: dry delayed by reported latency
    int delayPos = 0;

    juce::var currentLayout = layout::defaultLayout();
    std::vector<juce::var> undoStack, redoStack;   // ponytail: whole-Layout snapshots, capped; diffs if memory matters

    // ponytail: A/B prototype keeps all engines prepared; v1 keeps one.
    std::unique_ptr<PitchShifter> engines[std::size (engineNames)];
    int curEngine = -1;
    juce::AudioBuffer<float> dry, wet;
    juce::MidiBuffer uiMidi;   // uiKeys events for this block (preallocated at prepare)

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ShiftKeyProcessor)
};
