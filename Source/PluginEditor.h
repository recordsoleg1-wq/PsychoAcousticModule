#pragma once
#include "PluginProcessor.h"
#include <juce_gui_extra/juce_gui_extra.h>

class PsychoAcousticModuleAudioProcessorEditor : public juce::AudioProcessorEditor,
                                                 private juce::Timer
{
public:
    explicit PsychoAcousticModuleAudioProcessorEditor (PsychoAcousticModuleAudioProcessor&);
    ~PsychoAcousticModuleAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;

    PsychoAcousticModuleAudioProcessor& audioProcessor;

    juce::WebSliderRelay inputRelay      { "inputGain" };
    juce::WebSliderRelay voxRelay        { "voxSize" };
    juce::WebToggleButtonRelay autoRelay { "autoGain" };
    juce::WebSliderRelay outputRelay     { "outputGain" };

    juce::WebBrowserComponent webView;

    juce::WebSliderParameterAttachment inputAttach;
    juce::WebSliderParameterAttachment voxAttach;
    juce::WebToggleButtonParameterAttachment autoAttach;
    juce::WebSliderParameterAttachment outputAttach;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PsychoAcousticModuleAudioProcessorEditor)
};
