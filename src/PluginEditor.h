#pragma once
#include <juce_gui_extra/juce_gui_extra.h>
#include "PluginProcessor.h"

// Bridge (ticket 13): one event "sk" each way, payload { type, ... }. See ticket 20 progress notes for the message set.
class ShiftKeyEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit ShiftKeyEditor (ShiftKeyProcessor&);
    ~ShiftKeyEditor() override;
    void resized() override;

private:
    void timerCallback() override;
    void handle (const juce::var& msg);
    void send (const juce::String& type, juce::var payload = juce::var (new juce::DynamicObject()));
    juce::var stateFull();
    juce::var library() const;
    void loadLayoutFile (const juce::File&, const juce::String& reason);
    void choose (bool save, const juce::File& initial, std::function<void (const juce::File&)> done);
    static std::optional<juce::WebBrowserComponent::Resource> getResource (const juce::String& url);

    ShiftKeyProcessor& processor;
    juce::WebBrowserComponent web;
    std::unique_ptr<juce::FileChooser> chooser;
    std::map<juce::String, float> sentParams;   // last value sent per param id (automation -> param.changed)
    float sentSemis = 1e9f, sentPos = -1;   // last pitch feed sent
    int sentBlock = -2;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ShiftKeyEditor)
};
