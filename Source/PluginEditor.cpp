#include "PluginEditor.h"

void RackLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                                        float sliderPos, float rotaryStartAngle,
                                        float rotaryEndAngle, juce::Slider& slider)
{
    auto bounds = juce::Rectangle<int> (x, y, width, height).toFloat();
    auto centre = bounds.getCentre();
    float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.45f;
    float angle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);

    if (slider.getName() == "VOX")
    {
        // Dial tick marks
        g.setColour (juce::Colour (0xffc59b3c).withAlpha (0.75f));
        for (int i = 0; i <= 6; ++i)
        {
            float a = rotaryStartAngle + (i / 6.0f) * (rotaryEndAngle - rotaryStartAngle);
            auto p1 = centre.getPointOnCircumference (radius + 6.0f, a);
            auto p2 = centre.getPointOnCircumference (radius + 13.0f, a);
            g.drawLine (p1.x, p1.y, p2.x, p2.y, 1.5f);
        }

        // Cream skirt
        g.setColour (juce::Colour (0xffe8dec3));
        g.fillEllipse (centre.x - radius * 0.78f, centre.y - radius * 0.78f, radius * 1.56f, radius * 1.56f);
        g.setColour (juce::Colour (0xff9e8c68));
        g.drawEllipse (centre.x - radius * 0.78f, centre.y - radius * 0.78f, radius * 1.56f, radius * 1.56f, 1.5f);

        // Chicken-head pointer body
        juce::Path pointer;
        pointer.addRoundedRectangle (-5.5f, -radius * 0.95f, 11.0f, radius * 1.75f, 4.0f);
        pointer.applyTransform (juce::AffineTransform::rotation (angle).translated (centre.x, centre.y));
        g.setColour (juce::Colour (0xfff6efe0));
        g.fillPath (pointer);
        g.setColour (juce::Colour (0xff8c7a56));
        g.strokePath (pointer, juce::PathStrokeType (1.4f));

        // Black pointer line
        juce::Path beakLine;
        beakLine.addLineSegment (juce::Line<float> (0.0f, -radius * 0.90f, 0.0f, -radius * 0.35f), 2.6f);
        beakLine.applyTransform (juce::AffineTransform::rotation (angle).translated (centre.x, centre.y));
        g.setColour (juce::Colour (0xff18191c));
        g.fillPath (beakLine);

        // Brass center screw
        g.setColour (juce::Colour (0xffc49735));
        g.fillEllipse (centre.x - 10.0f, centre.y - 10.0f, 20.0f, 20.0f);
        g.setColour (juce::Colour (0xff4a3508));
        g.drawLine (centre.x - 6.0f, centre.y - 2.0f, centre.x + 6.0f, centre.y + 2.0f, 1.8f);
    }
    else
    {
        // Gold I/O vintage knob
        g.setColour (juce::Colour (0xff0b0c0e));
        g.fillEllipse (centre.x - radius - 2.0f, centre.y - radius - 2.0f, (radius + 2.0f) * 2.0f, (radius + 2.0f) * 2.0f);

        juce::ColourGradient grad (juce::Colour (0xfff7df8b), centre.x - radius * 0.4f, centre.y - radius * 0.4f,
                                   juce::Colour (0xff6e510e), centre.x + radius, centre.y + radius, true);
        g.setGradientFill (grad);
        g.fillEllipse (centre.x - radius, centre.y - radius, radius * 2.0f, radius * 2.0f);

        juce::Path line;
        line.addRoundedRectangle (-1.8f, -radius + 4.0f, 3.6f, radius * 0.55f, 1.5f);
        line.applyTransform (juce::AffineTransform::rotation (angle).translated (centre.x, centre.y));
        g.setColour (juce::Colour (0xff141518));
        g.fillPath (line);
    }
}

void VUMeterComponent::setLevelDb (float db)
{
    currentDb = 0.72f * currentDb + 0.28f * db;
    repaint();
}

void VUMeterComponent::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    juce::ColourGradient bg (juce::Colour (0xffc8e838), b.getCentreX(), b.getCentreY(),
                             juce::Colour (0xff5b7010), 0.0f, 0.0f, true);
    g.setGradientFill (bg);
    g.fillRoundedRectangle (b, 5.0f);

    g.setColour (juce::Colour (0xff181a14));
    g.drawRoundedRectangle (b.reduced (1.0f), 5.0f, 2.0f);

    // Scale labels
    g.setColour (juce::Colour (0xff1d2405));
    g.setFont (juce::Font (10.5f, juce::Font::bold));
    const char* marks[] = { "-20", "-10", "-5", "-3", "0", "+3" };
    for (int i = 0; i < 6; ++i)
    {
        float xPos = b.getWidth() * (0.14f + i * 0.144f);
        float yPos = (i == 0 || i == 5) ? 18.0f : 12.0f;
        if (i == 5) g.setColour (juce::Colour (0xffb81d13));
        g.drawText (marks[i], static_cast<int> (xPos - 14), static_cast<int> (yPos), 28, 14, juce::Justification::centred);
    }

    g.setColour (juce::Colour (0xff1d2405));
    g.setFont (juce::Font (13.0f, juce::Font::bold));
    g.drawText ("VU", 0, static_cast<int> (b.getHeight() * 0.48f), getWidth(), 16, juce::Justification::centred);
    g.setFont (juce::Font (8.5f, juce::Font::bold));
    g.drawText (title, 0, static_cast<int> (b.getHeight() * 0.65f), getWidth(), 14, juce::Justification::centred);

    // Needle
    float norm = juce::jlimit (0.0f, 1.0f, (currentDb + 24.0f) / 27.0f);
    float angle = juce::degreesToRadians (-42.0f + norm * 84.0f);
    float pivotX = b.getCentreX();
    float pivotY = b.getBottom() + 10.0f;
    float len = b.getHeight() * 0.88f;
    auto tip = juce::Point<float> (pivotX, pivotY).getPointOnCircumference (len, angle);

    g.setColour (juce::Colour (0xff141806));
    g.drawLine (pivotX, pivotY, tip.x, tip.y, 2.2f);
    g.fillEllipse (pivotX - 9.0f, b.getBottom() - 8.0f, 18.0f, 16.0f);
}

PsychoAcousticModuleAudioProcessorEditor::PsychoAcousticModuleAudioProcessorEditor (PsychoAcousticModuleAudioProcessor& p)
    : AudioProcessorEditor (&p), audioProcessor (p)
{
    setLookAndFeel (&rackLnf);

    auto setupKnob = [this] (juce::Slider& s, const juce::String& name)
    {
        s.setName (name);
        s.setSliderStyle (juce::Slider::RotaryVerticalDrag);
        s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 76, 18);
        s.setColour (juce::Slider::textBoxTextColourId, juce::Colour (0xffcfd6e2));
        s.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        addAndMakeVisible (s);
    };

    setupKnob (inputSlider, "INPUT");
    setupKnob (voxSlider, "VOX");
    setupKnob (outputSlider, "OUTPUT");

    inputSlider.setTextValueSuffix (" dB");
    voxSlider.setTextValueSuffix (" %");
    outputSlider.setTextValueSuffix (" dB");

    inputAttach  = std::make_unique<SliderAttachment> (audioProcessor.apvts, "inputGain", inputSlider);
    voxAttach    = std::make_unique<SliderAttachment> (audioProcessor.apvts, "voxSize", voxSlider);
    outputAttach = std::make_unique<SliderAttachment> (audioProcessor.apvts, "outputGain", outputSlider);

    autoGainBtn.setClickingTogglesState (true);
    autoGainBtn.onClick = [this] { updateButtonStyles(); };
    addAndMakeVisible (autoGainBtn);
    autoAttach = std::make_unique<ButtonAttachment> (audioProcessor.apvts, "autoGain", autoGainBtn);

    const char* slotNames[4] = { "MIC", "GTR", "MOD", "REV" };
    for (int i = 0; i < 4; ++i)
    {
        slotButtons[i].setButtonText (slotNames[i]);
        slotButtons[i].setClickingTogglesState (true);
        slotButtons[i].onClick = [this] { updateButtonStyles(); repaint(); };
        addAndMakeVisible (slotButtons[i]);
        slotAttachments[i] = std::make_unique<ButtonAttachment> (
            audioProcessor.apvts, "slot" + juce::String (i + 1) + "Active", slotButtons[i]);
    }

    presetBox.addItem ("01. Init - Clean Rack Bypass", 1);
    presetBox.addItem ("02. Wide Vocal Mix Stage", 2);
    presetBox.addItem ("03. Huge Stereo Guitar Wall", 3);
    presetBox.setSelectedId (1, juce::dontSendNotification);
    presetBox.setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff06182c));
    presetBox.setColour (juce::ComboBox::textColourId, juce::Colour (0xffdff0ff));
    presetBox.setColour (juce::ComboBox::outlineColourId, juce::Colour (0xff4ba3e3));
    presetBox.onChange = [this] { applyPreset (presetBox.getSelectedId()); };
    addAndMakeVisible (presetBox);

    for (auto* b : { &prevPresetBtn, &nextPresetBtn })
    {
        b->setColour (juce::TextButton::buttonColourId, juce::Colour (0xff0e3660));
        b->setColour (juce::TextButton::textColourOffId, juce::Colour (0xffcbe7ff));
        addAndMakeVisible (b);
    }

    prevPresetBtn.onClick = [this]
    {
        int id = presetBox.getSelectedId() - 1;
        if (id < 1) id = 3;
        presetBox.setSelectedId (id);
    };

    nextPresetBtn.onClick = [this]
    {
        int id = presetBox.getSelectedId() + 1;
        if (id > 3) id = 1;
        presetBox.setSelectedId (id);
    };

    addAndMakeVisible (vuIn);
    addAndMakeVisible (vuOut);

    updateButtonStyles();
    setSize (1040, 560);
    startTimerHz (30);
}

PsychoAcousticModuleAudioProcessorEditor::~PsychoAcousticModuleAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void PsychoAcousticModuleAudioProcessorEditor::applyPreset (int index)
{
    auto setParam = [this] (const juce::String& id, float rawVal)
    {
        if (auto* p = audioProcessor.apvts.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (rawVal));
    };

    if (index == 1)
    {
        setParam ("voxSize", 35.0f); setParam ("inputGain", 0.0f); setParam ("outputGain", 0.0f); setParam ("autoGain", 0.0f);
        setParam ("slot1Active", 0.0f); setParam ("slot2Active", 0.0f); setParam ("slot3Active", 0.0f); setParam ("slot4Active", 0.0f);
    }
    else if (index == 2)
    {
        setParam ("voxSize", 68.0f); setParam ("inputGain", 1.5f); setParam ("outputGain", 0.0f); setParam ("autoGain", 1.0f);
        setParam ("slot1Active", 1.0f); setParam ("slot2Active", 0.0f); setParam ("slot3Active", 1.0f); setParam ("slot4Active", 1.0f);
    }
    else if (index == 3)
    {
        setParam ("voxSize", 82.0f); setParam ("inputGain", 2.0f); setParam ("outputGain", -0.5f); setParam ("autoGain", 1.0f);
        setParam ("slot1Active", 0.0f); setParam ("slot2Active", 1.0f); setParam ("slot3Active", 1.0f); setParam ("slot4Active", 1.0f);
    }
