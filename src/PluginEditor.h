#pragma once
#include <juce_gui_extra/juce_gui_extra.h>
#include "PluginProcessor.h"

class ShiftKeyEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit ShiftKeyEditor (ShiftKeyProcessor&);
    void resized() override;

private:
    void timerCallback() override;
    static std::optional<juce::WebBrowserComponent::Resource> getResource (const juce::String& url);

    ShiftKeyProcessor& processor;

    // Relays must be declared before the WebBrowserComponent that uses them.
    juce::WebSliderRelay gainRelay { "gain" };
    juce::WebBrowserComponent web;
    juce::WebSliderParameterAttachment gainAttachment;

    int lastReportedCount = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ShiftKeyEditor)
};
