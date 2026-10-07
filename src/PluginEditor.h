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
    juce::WebComboBoxRelay engineRelay { "engine" };
    juce::WebSliderRelay pitchRelay { "pitch" };
    juce::WebToggleButtonRelay formantRelay { "formant" };
    juce::WebBrowserComponent web;
    juce::WebComboBoxParameterAttachment engineAttachment;
    juce::WebSliderParameterAttachment pitchAttachment;
    juce::WebToggleButtonParameterAttachment formantAttachment;

    int lastReportedCount = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ShiftKeyEditor)
};
