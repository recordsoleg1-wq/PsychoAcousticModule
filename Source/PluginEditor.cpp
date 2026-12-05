#include "PluginEditor.h"
#include <cmath>

namespace
{
    const juce::Colour kPanelBg      (0xff181b14);
    const juce::Colour kCardBg       (0xff21261b);
    const juce::Colour kCardBorder   (0xff38412d);
    const juce::Colour kMotoGreen    (0xffc6e832);
    const juce::Colour kMotoDark     (0xff1b2405);
    const juce::Colour kLcdBg        (0xff8ba328);
    const juce::Colour kTextLight    (0xffe6edd3);
    const juce::Colour kTextMuted    (0xff9aa682);
}

MotorolaLookAndFeel::MotorolaLookAndFeel()
{
    setColour (juce::Slider::textBoxTextColourId, kTextLight);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colour (0xff12150f));
    setColour (juce::Slider::textBoxOutlineColourId, kCardBorder);
}

void MotorolaLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                                            float sliderPosProportional, float rotaryStartAngle,
                                            float rotaryEndAngle, juce::Slider& slider)
{
    const float radius = static_cast<float> (juce::jmin (width, height)) * 0.5f - 6.0f;
    const float centreX = static_cast<float> (x) + static_cast<float> (width) * 0.5f;
    const float centreY = static_cast<float> (y) + static_cast<float> (height) * 0.5f;
    const float rx = centreX - radius;
    const float ry = centreY - radius;
    const float rw = radius * 2.0f;
    const float angle = rotaryStartAngle + sliderPosProportional * (rotaryEndAngle - rotaryStartAngle);

    // Outer track
    juce::Path bgArc;
    bgArc.addCentredArc (centreX, centreY, radius + 3.0f, radius + 3.0f, 0.0f,
                         rotaryStartAngle, rotaryEndAngle, true);
    g.setColour (juce::Colour (0xff2c3323));
    g.strokePath (bgArc, juce::PathStrokeType (2.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // Active value arc
    juce::Path valArc;
    valArc.addCentredArc (centreX, centreY, radius + 3.0f, radius + 3.0f, 0.0f,
                          rotaryStartAngle, angle, true);
    g.setColour (kMotoGreen);
    g.strokePath (valArc, juce::PathStrokeType (2.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // Knob body
    juce::ColourGradient grad (juce::Colour (0xff353c2c), centreX, ry,
                               juce::Colour (0xff161912), centreX, ry + rw, false);
    g.setGradientFill (grad);
    g.fillEllipse (rx, ry, rw, rw);

    g.setColour (slider.isMouseOverOrDragging() ? kMotoGreen : juce::Colour (0xff4b563d));
    g.drawEllipse (rx, ry, rw, rw, 1.5f);

    // Inner cap
    const float innerR = radius * 0.72f;
    g.setColour (juce::Colour (0xff1d2118));
    g.fillEllipse (centreX - innerR, centreY - innerR, innerR * 2.0f, innerR * 2.0f);

    // Pointer indicator
    juce::Path p;
    const float pointerLength = radius * 0.78f;
    const float pointerThickness = 3.0f;
    p.addRoundedRectangle (-pointerThickness * 0.5f, -radius + 2.0f, pointerThickness, pointerLength * 0.55f, 1.5f);
    p.applyTransform (juce::AffineTransform::rotation (angle).translated (centreX, centreY));

    g.setColour (kMotoGreen);
    g.fillPath (p);
}

void MotorolaLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& button,
                                            bool shouldDrawButtonAsHighlighted, bool /*shouldDrawButtonAsDown*/)
{
    auto bounds = button.getLocalBounds().toFloat().reduced (1.0f);
    const bool isOn = button.getToggleState();

    g.setColour (isOn ? kMotoGreen : juce::Colour (0xff262c1f));
    g.fillRoundedRectangle (bounds, 4.0f);

    g.setColour (isOn ? kMotoDark : (shouldDrawButtonAsHighlighted ? kMotoGreen : kCardBorder));
    g.drawRoundedRectangle (bounds, 4.0f, 1.2f);

    g.setColour (isOn ? kMotoDark : kTextLight);
    g.setFont (juce::FontOptions (11.5f, juce::Font::bold));
    g.drawText (button.getButtonText(), bounds, juce::Justification::centred, false);
}

void AnalogVuMeter::setLevelDb (float db)
{
    const float clamped = juce::jlimit (-20.0f, 3.0f, db);
    displayDb = displayDb * 0.65f + clamped * 0.35f;
    repaint();
}

void AnalogVuMeter::setModeLabel (const juce::String& modeText)
{
    mode = modeText;
    repaint();
}

void AnalogVuMeter::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();

    // Bezel
    g.setColour (juce::Colour (0xff10130c));
    g.fillRoundedRectangle (b, 6.0f);
    g.setColour (kCardBorder);
    g.drawRoundedRectangle (b, 6.0f, 1.5f);

    // Warm LCD / Vintage dial face
    auto dial = b.reduced (5.0f);
    g.setColour (kLcdBg);
    g.fillRoundedRectangle (dial, 4.0f);

    g.setColour (kMotoDark.withAlpha (0.35f));
    g.drawRoundedRectangle (dial, 4.0f, 1.0f);

    // Scale markings (-20 to +3 dB)
    const float pivotX = dial.getCentreX();
    const float pivotY = dial.getBottom() + 18.0f;
    const float needleRadius = dial.getHeight() + 6.0f;

    const float startAngle = -0.68f;
    const float endAngle   =  0.68f;

    const std::array<float, 8> marks { -20.0f, -10.0f, -7.0f, -5.0f, -3.0f, 0.0f, 1.0f, 3.0f };
    g.setFont (juce::FontOptions (9.5f, juce::Font::bold));

    for (float m : marks)
    {
        const float norm = (m + 20.0f) / 23.0f;
        const float a = startAngle + norm * (endAngle - startAngle);
        const float sinA = std::sin (a);
        const float cosA = std::cos (a);

        const float x1 = pivotX + sinA * (needleRadius - 12.0f);
        const float y1 = pivotY - cosA * (needleRadius - 12.0f);
        const float x2 = pivotX + sinA * (needleRadius - 4.0f);
        const float y2 = pivotY - cosA * (needleRadius - 4.0f);

        g.setColour (m >= 0.0f ? juce::Colour (0xff8c1d18) : kMotoDark);
        g.drawLine (x1, y1, x2, y2, m >= 0.0f ? 1.8f : 1.3f);

        const float tx = pivotX + sinA * (needleRadius - 21.0f);
        const float ty = pivotY - cosA * (needleRadius - 21.0f);
        g.drawText (juce::String (static_cast<int> (m)),
                    juce::Rectangle<float> (tx - 12.0f, ty - 6.0f, 24.0f, 12.0f),
                    juce::Justification::centred, false);
    }

    // VU & Mode label
    g.setColour (kMotoDark);
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.drawText ("VU  [" + mode + "]", dial.reduced (8.0f, 4.0f).removeFromBottom (16.0f),
                juce::Justification::centredLeft, false);

    // Needle
    const float normVal = juce::jlimit (0.0f, 1.0f, (displayDb + 20.0f) / 23.0f);
    const float needleAngle = startAngle + normVal * (endAngle - startAngle);
    const float nx = pivotX + std::sin (needleAngle) * (needleRadius - 3.0f);
    const float ny = pivotY - std::cos (needleAngle) * (needleRadius - 3.0f);

    g.setColour (juce::Colour (0xff1b2405));
    g.drawLine (pivotX, pivotY, nx, ny, 2.2f);
}

PsychoAcousticRackEditor::PsychoAcousticRackEditor (PsychoAcousticRackProcessor& p)
    : AudioProcessorEditor (&p), audioProcessor (p)
{
    setLookAndFeel (&motorolaLnf);

    auto setupKnob = [this] (juce::Slider& s, juce::Label& l, const juce::String& name,
                             const juce::String& paramId,
                             std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>& att)
    {
        s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 64, 18);
        addAndMakeVisible (s);

        l.setText (name, juce::dontSendNotification);
        l.setJustificationType (juce::Justification::centred);
        l.setFont (juce::FontOptions (11.5f, juce::Font::bold));
        l.setColour (juce::Label::textColourId, kTextLight);
        addAndMakeVisible (l);

        att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, paramId, s);
    };

    // 1. INPUT & PHASE
    setupKnob (inputGainSlider, inputGainLabel, "INPUT", "input_gain", inputGainAtt);
    addAndMakeVisible (phaseInvertBtn);
    phaseInvertAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        audioProcessor.apvts, "phase_invert", phaseInvertBtn);

    // 2. VU METER
    addAndMakeVisible (vuMeter);
    addAndMakeVisible (vuModeInBtn);
    addAndMakeVisible (vuModeOutBtn);

    auto updateVuButtons = [this]
    {
        vuModeInBtn.setColour (juce::TextButton::buttonColourId,  vuMode == 0 ? kMotoGreen : juce::Colour (0xff262c1f));
        vuModeInBtn.setColour (juce::TextButton::textColourOffId, vuMode == 0 ? kMotoDark  : kTextLight);
        vuModeOutBtn.setColour (juce::TextButton::buttonColourId,  vuMode == 1 ? kMotoGreen : juce::Colour (0xff262c1f));
        vuModeOutBtn.setColour (juce::TextButton::textColourOffId, vuMode == 1 ? kMotoDark  : kTextLight);
        vuMeter.setModeLabel (vuMode == 0 ? "IN" : "OUT");
    };

    vuModeInBtn.onClick = [this, updateVuButtons]
    {
        vuMode = 0;
        updateVuButtons();
    };
    vuModeOutBtn.onClick = [this, updateVuButtons]
    {
        vuMode = 1;
        updateVuButtons();
    };
    updateVuButtons();

    // 3. MAIN SIZE KNOB
    setupKnob (sizeKnob, sizeLabel, "SIZE / DEPTH", "size_depth", sizeAtt);
    sizeLabel.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    sizeLabel.setColour (juce::Label::textColourId, kMotoGreen);

    farLabel.setText ("FAR", juce::dontSendNotification);
    farLabel.setJustificationType (juce::Justification::centredLeft);
    farLabel.setFont (juce::FontOptions (10.0f, juce::Font::bold));
    farLabel.setColour (juce::Label::textColourId, kTextMuted);
    addAndMakeVisible (farLabel);

    closeLabel.setText ("CLOSE", juce::dontSendNotification);
    closeLabel.setJustificationType (juce::Justification::centredRight);
    closeLabel.setFont (juce::FontOptions (10.0f, juce::Font::bold));
    closeLabel.setColour (juce::Label::textColourId, kTextMuted);
    addAndMakeVisible (closeLabel);

    // 4. OUTPUT & CLIP GUARD
    setupKnob (outputGainSlider, outputGainLabel, "OUTPUT", "output_gain", outputGainAtt);
    addAndMakeVisible (clipGuardBtn);
    clipGuardAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        audioProcessor.apvts, "clip_guard", clipGuardBtn);

    setSize (620, 270);
    startTimerHz (30);
}

PsychoAcousticRackEditor::~PsychoAcousticRackEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void PsychoAcousticRackEditor::timerCallback()
{
    const float rms = (vuMode == 0) ? audioProcessor.inputRmsDb.load()
                                    : audioProcessor.outputRmsDb.load();
    vuMeter.setLevelDb (rms);
}

void PsychoAcousticRackEditor::mouseDown (const juce::MouseEvent& event)
{
    const auto pos = event.position;
    for (int i = 0; i < static_cast<int> (sizeDotCenters.size()); ++i)
    {
        if (pos.getDistanceFrom (sizeDotCenters[static_cast<size_t> (i)]) <= 8.0f)
        {
            const double norm = static_cast<double> (i) / static_cast<double> (sizeDotCenters.size() - 1);
            const auto range = sizeKnob.getRange();
            sizeKnob.setValue (range.getStart() + norm * range.getLength(), juce::sendNotificationSync);
            return;
        }
    }
    AudioProcessorEditor::mouseDown (event);
}

void PsychoAcousticRackEditor::paint (juce::Graphics& g)
{
    g.fillAll (kPanelBg);

    auto area = getLocalBounds().toFloat().reduced (10.0f);

    // Header bar
    auto header = area.removeFromTop (30.0f);
    g.setColour (kCardBg);
    g.fillRoundedRectangle (header, 6.0f);
    g.setColour (kCardBorder);
    g.drawRoundedRectangle (header, 6.0f, 1.0f);

    g.setColour (kMotoGreen);
    g.setFont (juce::FontOptions (13.5f, juce::Font::bold));
    g.drawText ("PSYCHO ACOUSTIC MODULE  //  CORE", header.reduced (12.0f, 0.0f),
                juce::Justification::centredLeft, false);

    g.setColour (kTextMuted);
    g.setFont (juce::FontOptions (11.0f, juce::Font::plain));
    g.drawText ("64-BIT ANALOG STAGE", header.reduced (12.0f, 0.0f),
                juce::Justification::centredRight, false);

    area.removeFromTop (8.0f);

    // 4 Column Cards
    const float gap = 8.0f;
    const float inW  = 115.0f;
    const float vuW  = 185.0f;
    const float outW = 115.0f;
    const float szW  = area.getWidth() - inW - vuW - outW - gap * 3.0f;

    auto drawCard = [&g] (juce::Rectangle<float> r)
    {
        g.setColour (kCardBg);
        g.fillRoundedRectangle (r, 7.0f);
        g.setColour (kCardBorder);
        g.drawRoundedRectangle (r, 7.0f, 1.0f);
    };

    auto c1 = area.removeFromLeft (inW);  area.removeFromLeft (gap);
    auto c2 = area.removeFromLeft (vuW);  area.removeFromLeft (gap);
    auto c3 = area.removeFromLeft (szW);  area.removeFromLeft (gap);
    auto c4 = area;

    drawCard (c1);
    drawCard (c2);
    drawCard (c3);
    drawCard (c4);

    // Clickable scale dots around SIZE knob
    auto knobBounds = sizeKnob.getBounds().toFloat();
    const float cx = knobBounds.getCentreX();
    const float cy = knobBounds.getCentreY() - 8.0f;
    const float dotRadius = juce::jmin (knobBounds.getWidth(), knobBounds.getHeight() - 18.0f) * 0.5f + 5.0f;

    const float startAngle = juce::MathConstants<float>::pi * 1.25f;
    const float endAngle   = juce::MathConstants<float>::pi * 2.75f;

    for (int i = 0; i < static_cast<int> (sizeDotCenters.size()); ++i)
    {
        const float t = static_cast<float> (i) / static_cast<float> (sizeDotCenters.size() - 1);
        const float a = startAngle + t * (endAngle - startAngle);
        const float dx = cx + std::cos (a) * dotRadius;
        const float dy = cy + std::sin (a) * dotRadius;

        sizeDotCenters[static_cast<size_t> (i)] = { dx, dy };

        g.setColour (i == 5 ? kMotoGreen : kTextMuted.withAlpha (0.75f));
        const float r = (i == 0 || i == 5 || i == 10) ? 2.6f : 1.8f;
        g.fillEllipse (dx - r, dy - r, r * 2.0f, r * 2.0f);
    }
}

void PsychoAcousticRackEditor::resized()
{
    auto area = getLocalBounds().reduced (10);
    area.removeFromTop (38); // header + gap

    const int gap = 8;
    const int inW  = 115;
    const int vuW  = 185;
    const int outW = 115;
    const int szW  = area.getWidth() - inW - vuW - outW - gap * 3;

    // 1. INPUT column
    {
        auto c = area.removeFromLeft (inW).reduced (10, 10);
        inputGainLabel.setBounds (c.removeFromTop (18));
        phaseInvertBtn.setBounds (c.removeFromBottom (24).reduced (16, 0));
        c.removeFromBottom (6);
        inputGainSlider.setBounds (c);
    }
    area.removeFromLeft (gap);

    // 2. VU METER column
    {
        auto c = area.removeFromLeft (vuW).reduced (10, 10);
        auto btnRow = c.removeFromBottom (24);
        const int halfW = (btnRow.getWidth() - 6) / 2;
        vuModeInBtn.setBounds (btnRow.removeFromLeft (halfW));
        btnRow.removeFromLeft (6);
        vuModeOutBtn.setBounds (btnRow);
        c.removeFromBottom (8);
        vuMeter.setBounds (c);
    }
    area.removeFromLeft (gap);

    // 3. SIZE column
    {
        auto c = area.removeFromLeft (szW).reduced (10, 8);
        sizeLabel.setBounds (c.removeFromTop (20));
        auto bottomLabels = c.removeFromBottom (16);
        farLabel.setBounds (bottomLabels.removeFromLeft (60));
        closeLabel.setBounds (bottomLabels.removeFromRight (60));
        sizeKnob.setBounds (c.reduced (4, 0));
    }
    area.removeFromLeft (gap);

    // 4. OUTPUT column
    {
        auto c = area.removeFromLeft (outW).reduced (10, 10);
        outputGainLabel.setBounds (c.removeFromTop (18));
        clipGuardBtn.setBounds (c.removeFromBottom (24).reduced (10, 0));
        c.removeFromBottom (6);
        outputGainSlider.setBounds (c);
    }
}
