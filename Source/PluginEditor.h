#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"
#include <array>

class MotorolaLookAndFeel : public juce::LookAndFeel_V4
{
public:
    MotorolaLookAndFeel();
    void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                           float sliderPosProportional, float rotaryStartAngle,
                           float rotaryEndAngle, juce::Slider& slider) override;
    void drawToggleButton (juce::Graphics& g, juce::ToggleButton& button,
                           bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override;
};

class AnalogVuMeter : public juce::Component
{
public:
    void setLevelDb (float db);
    void setModeLabel (const juce::String& modeText);
    void paint (juce::Graphics& g) override;

private:
    float displayDb = -60.0f;
    juce::String mode = "OUT";
};

class PsychoAcousticRackEditor : public juce::AudioProcessorEditor,
                                 private juce::Timer
{
public:
    explicit PsychoAcousticRackEditor (PsychoAcousticRackProcessor&);
    ~PsychoAcousticRackEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent& event) override;

private:
    void timerCallback() override;

    PsychoAcousticRackProcessor& audioProcessor;
    MotorolaLookAndFeel motorolaLnf;

    // Input & Phase
    juce::Slider inputGainSlider;
    juce::Label inputGainLabel;
    juce::ToggleButton phaseInvertBtn { "Ø" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> inputGainAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> phaseInvertAtt;

    // VU Meter
    AnalogVuMeter vuMeter;
    juce::TextButton vuModeInBtn { "IN" };
    juce::TextButton vuModeOutBtn { "OUT" };
    int vuMode = 1; // 0 = IN, 1 = OUT

    // Main SIZE knob
    juce::Slider sizeKnob;
    juce::Label sizeLabel;
    juce::Label farLabel;
    juce::Label closeLabel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> sizeAtt;
    std::array<juce::Point<float>, 11> sizeDotCenters {};

    // Output & Clip Guard
    juce::Slider outputGainSlider;
    juce::Label outputGainLabel;
    juce::ToggleButton clipGuardBtn { "GUARD" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> outputGainAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> clipGuardAtt;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PsychoAcousticRackEditor)
};
