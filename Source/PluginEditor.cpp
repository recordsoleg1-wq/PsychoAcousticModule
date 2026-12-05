#include "PluginProcessor.h"
#include "PluginEditor.h"

MotorolaLookAndFeel::MotorolaLookAndFeel()
{
}

void MotorolaLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                                            float sliderPosProportional, float rotaryStartAngle,
                                            float rotaryEndAngle, juce::Slider& slider)
{
    const float radius = static_cast<float> (juce::jmin (width / 2, height / 2)) - 6.0f;
    const float centreX = static_cast<float> (x) + static_cast<float> (width) * 0.5f;
    const float centreY = static_cast<float> (y) + static_cast<float> (height) * 0.5f;
    const float rx = centreX - radius;
    const float ry = centreY - radius;
    const float rw = radius * 2.0f;
    const float angle = rotaryStartAngle + sliderPosProportional * (rotaryEndAngle - rotaryStartAngle);

    g.setColour (juce::Colour (0xff0e1015));
    g.fillEllipse (rx - 2.0f, ry - 2.0f, rw + 4.0f, rw + 4.0f);

    juce::ColourGradient bodyGrad (juce::Colour (0xff3a404e), centreX, ry,
                                   juce::Colour (0xff1a1d24), centreX, ry + rw, false);
    g.setGradientFill (bodyGrad);
    g.fillEllipse (rx, ry, rw, rw);

    g.setColour (juce::Colour (0xff565e70));
    g.drawEllipse (rx, ry, rw, rw, 1.5f);

    juce::Path arcTrack;
    arcTrack.addCentredArc (centreX, centreY, radius + 3.0f, radius + 3.0f,
                            0.0f, rotaryStartAngle, rotaryEndAngle, true);
    g.setColour (juce::Colour (0xff262a34));
    g.strokePath (arcTrack, juce::PathStrokeType (2.5f));

    juce::Path arcValue;
    arcValue.addCentredArc (centreX, centreY, radius + 3.0f, radius + 3.0f,
                            0.0f, rotaryStartAngle, angle, true);
    g.setColour (juce::Colour (0xffc6e832));
    g.strokePath (arcValue, juce::PathStrokeType (2.5f));

    juce::Path pointer;
    const float pointerLength = radius * 0.68f;
    const float pointerThickness = 3.0f;
    pointer.addRoundedRectangle (-pointerThickness * 0.5f, -radius + 3.0f, pointerThickness, pointerLength, 1.5f);
    pointer.applyTransform (juce::AffineTransform::rotation (angle).translated (centreX, centreY));

    g.setColour (juce::Colour (0xffc6e832));
    g.fillPath (pointer);

    juce::ignoreUnused (slider);
}

void MotorolaLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& button,
                                          bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown)
{
    auto bounds = button.getLocalBounds().toFloat().reduced (1.0f);
    const bool isOn = button.getToggleState();

    juce::Colour bg = isOn ? juce::Colour (0xffc6e832) : juce::Colour (0xff232732);
    if (shouldDrawButtonAsHighlighted)
        bg = bg.brighter (0.1f);
    if (shouldDrawButtonAsDown)
        bg = bg.darker (0.15f);

    g.setColour (bg);
    g.fillRoundedRectangle (bounds, 4.0f);

    g.setColour (isOn ? juce::Colour (0xffd9f99d) : juce::Colour (0xff3c4252));
    g.drawRoundedRectangle (bounds, 4.0f, 1.0f);

    g.setColour (isOn ? juce::Colour (0xff141806) : juce::Colour (0xffd1d5db));
    g.setFont (juce::FontOptions (11.5f, juce::Font::bold));
    g.drawText (button.getButtonText(), bounds, juce::Justification::centred);
}

void AnalogVuMeter::setLevelDb (float db)
{
    const float clamped = juce::jlimit (-24.0f, 6.0f, db);
    displayDb = displayDb * 0.72f + clamped * 0.28f;
    repaint();
}

void AnalogVuMeter::setModeLabel (const juce::String& modeText)
{
    if (mode != modeText)
    {
        mode = modeText;
        repaint();
    }
}

void AnalogVuMeter::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();

    g.setColour (juce::Colour (0xff111318));
    g.fillRoundedRectangle (bounds, 8.0f);
    g.setColour (juce::Colour (0xff343a48));
    g.drawRoundedRectangle (bounds, 8.0f, 1.5f);

    auto screen = bounds.reduced (8.0f);
    juce::ColourGradient lcdGrad (juce::Colour (0xffa8c234), screen.getCentreX(), screen.getY(),
                                  juce::Colour (0xff7e9622), screen.getCentreX(), screen.getBottom(), false);
    g.setGradientFill (lcdGrad);
    g.fillRoundedRectangle (screen, 5.0f);

    g.setColour (juce::Colour (0xff253008));
    g.drawRoundedRectangle (screen, 5.0f, 1.2f);

    const float pivotX = screen.getCentreX();
    const float pivotY = screen.getBottom() + 18.0f;
    const float arcR = screen.getHeight() * 0.88f;

    const float startAngle = -0.72f;
    const float endAngle   =  0.72f;

    juce::Path scaleArc;
    scaleArc.addCentredArc (pivotX, pivotY, arcR, arcR, 0.0f, startAngle, endAngle, true);
    g.setColour (juce::Colour (0xff1b2405).withAlpha (0.75f));
    g.strokePath (scaleArc, juce::PathStrokeType (1.5f));

    const std::array<float, 7> dbMarks { -20.0f, -10.0f, -6.0f, -3.0f, 0.0f, 3.0f, 6.0f };
    g.setFont (juce::FontOptions (9.5f, juce::Font::bold));

    for (float mark : dbMarks)
    {
        const float norm = juce::jmap (mark, -20.0f, 6.0f, 0.0f, 1.0f);
        const float a = startAngle + norm * (endAngle - startAngle);

        const float x1 = pivotX + std::sin (a) * (arcR - 5.0f);
        const float y1 = pivotY - std::cos (a) * (arcR - 5.0f);
        const float x2 = pivotX + std::sin (a) * (arcR + 4.0f);
        const float y2 = pivotY - std::cos (a) * (arcR + 4.0f);

        g.setColour (mark >= 0.0f ? juce::Colour (0xff7f1d1d) : juce::Colour (0xff1b2405));
        g.drawLine (x1, y1, x2, y2, mark == 0.0f ? 2.0f : 1.2f);

        const float tx = pivotX + std::sin (a) * (arcR + 13.0f);
        const float ty = pivotY - std::cos (a) * (arcR + 13.0f);
        const juce::String lbl = (mark > 0.0f ? "+" : "") + juce::String (static_cast<int> (mark));
        g.drawText (lbl, static_cast<int> (tx - 14.0f), static_cast<int> (ty - 6.0f), 28, 12,
                    juce::Justification::centred);
    }

    g.setColour (juce::Colour (0xff1b2405));
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.drawText ("VU  [" + mode + "]", screen.reduced (8.0f, 5.0f).removeFromTop (14.0f),
                juce::Justification::centredLeft);

    const float normNeedle = juce::jlimit (0.0f, 1.0f, juce::jmap (displayDb, -20.0f, 6.0f, 0.0f, 1.0f));
    const float needleAngle = startAngle + normNeedle * (endAngle - startAngle);

    const float nx = pivotX + std::sin (needleAngle) * (arcR + 2.0f);
    const float ny = pivotY - std::cos (needleAngle) * (arcR + 2.0f);

    g.setColour (juce::Colour (0xff111803));
    g.drawLine (pivotX, pivotY, nx, ny, 2.2f);
}

PsychoAcousticRackEditor::PsychoAcousticRackEditor (PsychoAcousticRackProcessor& p)
    : AudioProcessorEditor (&p), audioProcessor (p)
{
    setLookAndFeel (&lnf);

    auto setupKnob = [this] (juce::Slider& slider, juce::Label& label,
                             const juce::String& title, const juce::String& paramId,
                             std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>& att,
                             bool isBigSizeKnob = false)
    {
        slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, isBigSizeKnob ? 76 : 64, 18);
        slider.setColour (juce::Slider::textBoxTextColourId, juce::Colour (0xffe5e7eb));
        slider.setColour (juce::Slider::textBoxBackgroundColourId, juce::Colour (0xff12141a));
        slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colour (0xff2b303d));
        addAndMakeVisible (slider);

        label.setText (title, juce::dontSendNotification);
        label.setJustificationType (juce::Justification::centred);
        label.setColour (juce::Label::textColourId, isBigSizeKnob ? juce::Colour (0xffc6e832) : juce::Colour (0xffcbd5e1));
        label.setFont (juce::FontOptions (isBigSizeKnob ? 13.5f : 11.5f, juce::Font::bold));
        addAndMakeVisible (label);

        att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
            audioProcessor.apvts, paramId, slider);
    };

    setupKnob (inputTrimSlider, inputTrimLabel, "INPUT", "input_trim", inputTrimAtt, false);
    setupKnob (sizeSlider, sizeLabel, "SIZE / DEPTH", "size_depth", sizeAtt, true);
    setupKnob (outputTrimSlider, outputTrimLabel, "OUTPUT", "output_trim", outputTrimAtt, false);

    phaseBtn.setButtonText ("PHASE");
    addAndMakeVisible (phaseBtn);
    phaseAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        audioProcessor.apvts, "phase_inv", phaseBtn);

    clipGuardBtn.setButtonText ("GUARD");
    addAndMakeVisible (clipGuardBtn);
    clipGuardAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        audioProcessor.apvts, "clip_guard", clipGuardBtn);

    vuInBtn.setButtonText ("IN");
    vuOutBtn.setButtonText ("OUT");
    vuInBtn.setClickingTogglesState (false);
    vuOutBtn.setClickingTogglesState (false);

    vuInBtn.onClick = [this]
    {
        vuMode = 0;
        vuInBtn.setToggleState (true, juce::dontSendNotification);
        vuOutBtn.setToggleState (false, juce::dontSendNotification);
        vuMeter.setModeLabel ("IN");
    };

    vuOutBtn.onClick = [this]
    {
        vuMode = 1;
        vuInBtn.setToggleState (false, juce::dontSendNotification);
        vuOutBtn.setToggleState (true, juce::dontSendNotification);
        vuMeter.setModeLabel ("OUT");
    };

    vuOutBtn.setToggleState (true, juce::dontSendNotification);
    addAndMakeVisible (vuInBtn);
    addAndMakeVisible (vuOutBtn);
    addAndMakeVisible (vuMeter);

    farLabel.setText ("FAR", juce::dontSendNotification);
    farLabel.setJustificationType (juce::Justification::centredLeft);
    farLabel.setColour (juce::Label::textColourId, juce::Colour (0xff94a3b8));
    farLabel.setFont (juce::FontOptions (10.5f, juce::Font::bold));
    addAndMakeVisible (farLabel);

    closeLabel.setText ("CLOSE", juce::dontSendNotification);
    closeLabel.setJustificationType (juce::Justification::centredRight);
    closeLabel.setColour (juce::Label::textColourId, juce::Colour (0xff94a3b8));
    closeLabel.setFont (juce::FontOptions (10.5f, juce::Font::bold));
    addAndMakeVisible (closeLabel);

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
    const float rms = (vuMode == 0) ? audioProcessor.inputLevelDb.load()
                                    : audioProcessor.outputLevelDb.load();
    vuMeter.setLevelDb (rms);
}

void PsychoAcousticRackEditor::mouseDown (const juce::MouseEvent& event)
{
    auto sizeBounds = sizeSlider.getBounds().toFloat();
    const float cx = sizeBounds.getCentreX();
    const float cy = sizeBounds.getCentreY() - 8.0f;
    const float dist = event.position.getDistanceFrom ({ cx, cy });

    if (dist >= 44.0f && dist <= 72.0f)
    {
        const float dx = event.position.x - cx;
        const float dy = event.position.y - cy;
        float angle = std::atan2 (dx, -dy);

        const float minA = -2.356194f;
        const float maxA =  2.356194f;
        angle = juce::jlimit (minA, maxA, angle);

        const float norm = (angle - minA) / (maxA - minA);
        const float snapped = std::round (norm * 10.0f) / 10.0f;
        sizeSlider.setValue (snapped * 100.0, juce::sendNotificationSync);
    }
}

void PsychoAcousticRackEditor::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();

    juce::ColourGradient bgGrad (juce::Colour (0xff1e222b), 0.0f, 0.0f,
                                 juce::Colour (0xff12141a), 0.0f, bounds.getBottom(), false);
    g.setGradientFill (bgGrad);
    g.fillAll();

    g.setColour (juce::Colour (0xff2e3442));
    g.drawRect (bounds.reduced (1.0f), 1.5f);

    auto header = getLocalBounds().removeFromTop (34);
    g.setColour (juce::Colour (0xff161920));
    g.fillRect (header);
    g.setColour (juce::Colour (0xff2a303d));
    g.drawLine (0.0f, 34.0f, static_cast<float> (getWidth()), 34.0f, 1.0f);

    g.setColour (juce::Colour (0xffc6e832));
    g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    g.drawText ("PSYCHO ACOUSTIC MODULE  //  LITE v6", header.reduced (14, 0),
                juce::Justification::centredLeft);

    g.setColour (juce::Colour (0xff64748b));
    g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
    g.drawText ("ANALOG CONSOLE CORE", header.reduced (14, 0),
                juce::Justification::centredRight);

    auto body = getLocalBounds().withTrimmedTop (42).reduced (12, 8).toFloat();
    const float gap = 10.0f;
    const float sideW = 112.0f;
    const float centerW = (body.getWidth() - sideW * 2.0f - gap * 3.0f) * 0.5f;

    juce::Rectangle<float> panelIn   (body.getX(), body.getY(), sideW, body.getHeight());
    juce::Rectangle<float> panelVu   (panelIn.getRight() + gap, body.getY(), centerW, body.getHeight());
    juce::Rectangle<float> panelSize (panelVu.getRight() + gap, body.getY(), centerW, body.getHeight());
    juce::Rectangle<float> panelOut  (panelSize.getRight() + gap, body.getY(), sideW, body.getHeight());

    for (const auto& panel : { panelIn, panelVu, panelSize, panelOut })
    {
        g.setColour (juce::Colour (0xff191c24));
        g.fillRoundedRectangle (panel, 8.0f);
        g.setColour (juce::Colour (0xff2b313e));
        g.drawRoundedRectangle (panel, 8.0f, 1.0f);
    }

    auto sizeArea = sizeSlider.getBounds().toFloat();
    const float cx = sizeArea.getCentreX();
    const float cy = sizeArea.getCentreY() - 8.0f;
    const float dotR = 56.0f;
    const float minA = -2.356194f;
    const float maxA =  2.356194f;

    for (int i = 0; i <= 10; ++i)
    {
        const float norm = static_cast<float> (i) / 10.0f;
        const float a = minA + norm * (maxA - minA);
        const float dx = cx + std::sin (a) * dotR;
        const float dy = cy - std::cos (a) * dotR;

        g.setColour (i == 5 ? juce::Colour (0xffc6e832) : juce::Colour (0xff64748b));
        const float r = (i % 5 == 0) ? 2.5f : 1.7f;
        g.fillEllipse (dx - r, dy - r, r * 2.0f, r * 2.0f);
    }
}

void PsychoAcousticRackEditor::resized()
{
    auto body = getLocalBounds().withTrimmedTop (42).reduced (12, 8);
    const int gap = 10;
    const int sideW = 112;
    const int centerW = (body.getWidth() - sideW * 2 - gap * 3) / 2;

    auto areaIn   = body.removeFromLeft (sideW).reduced (10, 10);
    body.removeFromLeft (gap);
    auto areaVu   = body.removeFromLeft (centerW).reduced (10, 10);
    body.removeFromLeft (gap);
    auto areaSize = body.removeFromLeft (centerW).reduced (10, 10);
    body.removeFromLeft (gap);
    auto areaOut  = body.reduced (10, 10);

    inputTrimLabel.setBounds (areaIn.removeFromTop (18));
    phaseBtn.setBounds (areaIn.removeFromBottom (24).reduced (10, 0));
    areaIn.removeFromBottom (6);
    inputTrimSlider.setBounds (areaIn);

    auto vuBtnRow = areaVu.removeFromBottom (24);
    const int halfBtn = (vuBtnRow.getWidth() - 6) / 2;
    vuInBtn.setBounds (vuBtnRow.removeFromLeft (halfBtn));
    vuBtnRow.removeFromLeft (6);
    vuOutBtn.setBounds (vuBtnRow);
    areaVu.removeFromBottom (8);
    vuMeter.setBounds (areaVu);

    sizeLabel.setBounds (areaSize.removeFromTop (20));
    auto farCloseRow = areaSize.removeFromBottom (18);
    farLabel.setBounds (farCloseRow.removeFromLeft (55));
    closeLabel.setBounds (farCloseRow.removeFromRight (55));
    sizeSlider.setBounds (areaSize);

    outputTrimLabel.setBounds (areaOut.removeFromTop (18));
    clipGuardBtn.setBounds (areaOut.removeFromBottom (24).reduced (10, 0));
    areaOut.removeFromBottom (6);
    outputTrimSlider.setBounds (areaOut);
}
