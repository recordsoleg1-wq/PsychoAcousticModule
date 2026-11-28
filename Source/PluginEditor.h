#pragma once
#include "PluginProcessor.h"

class RackLookAndFeel : public juce::LookAndFeel_V4
{
public:
    void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                           float sliderPosProportional, float rotaryStartAngle,
                           float rotaryEndAngle, juce::Slider& slider) override;
};

class VUMeterComponent : public juce::Component
{
public:
    explicit VUMeterComponent (const juce::String& titleText) : title (titleText) {}
    void setLevelDb (float db);
    void paint (juce::Graphics& g) override;

private:
    juce::String title;
    float currentDb = -60.0f;
};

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
    void applyPreset (int index);
    void updateButtonStyles();

    PsychoAcousticModuleAudioProcessor& audioProcessor;
    RackLookAndFeel rackLnf;

    juce::Slider inputSlider, voxSlider, outputSlider;
    juce::TextButton autoGainBtn { "Auto-Gain" };

    std::array<juce::TextButton, 4> slotButtons;
    juce::ComboBox presetBox;
    juce::TextButton prevPresetBtn { "< PREV" };
    juce::TextButton nextPresetBtn { "NEXT >" };

    VUMeterComponent vuIn  { "INPUT LEVEL" };
    VUMeterComponent vuOut { "OUTPUT LEVEL" };

    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;

    std::unique_ptr<SliderAttachment> inputAttach, voxAttach, outputAttach;
    std::unique_ptr<ButtonAttachment> autoAttach;
    std::array<std::unique_ptr<ButtonAttachment>, 4> slotAttachments;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PsychoAcousticModuleAudioProcessorEditor)
};
