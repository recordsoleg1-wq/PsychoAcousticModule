#include "PluginEditor.h"

namespace RackColors
{
    const juce::Colour goldFrame     = juce::Colour (0xffc59b3c);
    const juce::Colour goldBright    = juce::Colour (0xffe6be5a);
    const juce::Colour chassisDark   = juce::Colour (0xff14161b);
    const juce::Colour lcdBgTop      = juce::Colour (0xff0b2b4c);
    const juce::Colour lcdBgBot      = juce::Colour (0xff07192e);
    const juce::Colour lcdText       = juce::Colour (0xff93c8ff);
    const juce::Colour lcdTextActive = juce::Colour (0xffe3f3ff);
    const juce::Colour neonActive    = juce::Colour (0xffc6e832);
    const juce::Colour ivoryLight    = juce::Colour (0xfff8f1e0);
    const juce::Colour ivoryMid      = juce::Colour (0xffebe0c7);
    const juce::Colour ivoryDark     = juce::Colour (0xffb8a682);
}

PsychoGoldLookAndFeel::PsychoGoldLookAndFeel()
{
    setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff061628));
    setColour (juce::ComboBox::outlineColourId, RackColors::goldFrame);
    setColour (juce::ComboBox::textColourId, RackColors::lcdTextActive);
    setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff161920));
    setColour (juce::PopupMenu::highlightedBackgroundColourId, RackColors::goldFrame.withAlpha (0.35f));
}

void PsychoGoldLookAndFeel::drawSizeTriangleKnob (juce::Graphics& g, int x, int y, int width, int height,
                                                  float sliderPos, float startAngle, float endAngle)
{
    const float cx = x + width * 0.5f;
    const float cy = y + height * 0.5f;
    const float angle = startAngle + sliderPos * (endAngle - startAngle);

    g.setColour (RackColors::goldFrame.withAlpha (0.85f));
    for (int i = 0; i <= 6; ++i)
    {
        float a = startAngle + (i / 6.0f) * (endAngle - startAngle);
        float r1 = 56.0f;
        float r2 = (i == 3) ? 64.0f : 61.0f;
        g.drawLine (cx + std::sin (a) * r1, cy - std::cos (a) * r1,
                    cx + std::sin (a) * r2, cy - std::cos (a) * r2, (i == 3) ? 2.0f : 1.4f);
    }

    const float baseRadius = 40.0f;
    g.setColour (juce::Colours::black.withAlpha (0.65f));
    g.fillEllipse (cx - baseRadius + 2.0f, cy - baseRadius + 5.0f, baseRadius * 2.0f, baseRadius * 2.0f);

    juce::ColourGradient baseGrad (RackColors::ivoryLight, cx - 15.0f, cy - 15.0f,
                                   RackColors::ivoryDark,  cx + baseRadius, cy + baseRadius, true);
    g.setGradientFill (baseGrad);
    g.fillEllipse (cx - baseRadius, cy - baseRadius, baseRadius * 2.0f, baseRadius * 2.0f);

    g.setColour (RackColors::goldFrame);
    g.drawEllipse (cx - baseRadius, cy - baseRadius, baseRadius * 2.0f, baseRadius * 2.0f, 1.5f);

    juce::Graphics::ScopedSaveState state (g);
    g.addTransform (juce::AffineTransform::rotation (angle, cx, cy));

    const float tipExtend = 52.0f;
    const float tailHalfWidth = 17.0f;
    const float beakHalfWidth = 4.2f;

    juce::Path triangleBody;
    triangleBody.startNewSubPath (cx, cy - tipExtend);
    triangleBody.lineTo (cx + beakHalfWidth, cy - tipExtend + 7.0f);
    triangleBody.lineTo (cx + tailHalfWidth, cy + tipExtend - 5.0f);
    triangleBody.quadraticTo (cx, cy + tipExtend + 1.0f,
                              cx - tailHalfWidth, cy + tipExtend - 5.0f);
    triangleBody.lineTo (cx - beakHalfWidth, cy - tipExtend + 7.0f);
    triangleBody.closeSubPath();

    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.fillPath (triangleBody, juce::AffineTransform::translation (1.5f, 3.5f));

    juce::ColourGradient bodyGrad (RackColors::ivoryLight, cx - 14.0f, cy,
                                   RackColors::ivoryMid,   cx + 14.0f, cy, false);
    g.setGradientFill (bodyGrad);
    g.fillPath (triangleBody);

    g.setColour (juce::Colour (0xff8c7a56));
    g.strokePath (triangleBody, juce::PathStrokeType (1.3f));

    g.setColour (juce::Colour (0xff121316));
    g.drawLine (cx, cy - tipExtend + 2.5f, cx, cy - 16.0f, 2.8f);

    g.setColour (RackColors::goldFrame);
    g.fillEllipse (cx - 8.5f, cy - 8.5f, 17.0f, 17.0f);
    g.setColour (RackColors::goldBright);
    g.fillEllipse (cx - 6.5f, cy - 6.5f, 13.0f, 13.0f);
    g.setColour (juce::Colour (0xff4a3508));
    g.drawLine (cx - 4.0f, cy - 2.0f, cx + 4.0f, cy + 2.0f, 1.6f);
}

void PsychoGoldLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                                              float sliderPos, float startAngle, float endAngle, juce::Slider&)
{
    const float cx = x + width * 0.5f;
    const float cy = y + height * 0.5f;
    const float r  = juce::jmin (width, height) * 0.42f;
    const float angle = startAngle + sliderPos * (endAngle - startAngle);

    g.setColour (juce::Colour (0xff1b1e24));
    g.fillEllipse (cx - r, cy - r, r * 2.0f, r * 2.0f);

    g.setColour (RackColors::goldFrame);
    g.drawEllipse (cx - r, cy - r, r * 2.0f, r * 2.0f, 2.0f);

    juce::Graphics::ScopedSaveState state (g);
    g.addTransform (juce::AffineTransform::rotation (angle, cx, cy));
    g.setColour (RackColors::goldBright);
    g.drawLine (cx, cy - r + 4.0f, cx, cy - 5.0f, 2.4f);
}
VintageVuMeter::VintageVuMeter (const juce::String& subtitleText) : subtitle (subtitleText) {}

void VintageVuMeter::setLevelDb (float newDb)
{
    currentDb = 0.72f * currentDb + 0.28f * newDb;
    repaint();
}

void VintageVuMeter::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();

    juce::ColourGradient bg (juce::Colour (0xff9db828), 0.0f, 0.0f,
                             juce::Colour (0xffb5d430), 0.0f, b.getHeight(), false);
    g.setGradientFill (bg);
    g.fillRoundedRectangle (b, 6.0f);

    g.setColour (RackColors::goldFrame);
    g.drawRoundedRectangle (b.reduced (1.0f), 6.0f, 2.0f);

    const float cx = b.getCentreX();
    const float pivotY = b.getBottom() + 8.0f;
    const float arcR = 72.0f;

    juce::Path arc;
    arc.addCentredArc (cx, pivotY, arcR, arcR, 0.0f, -0.75f, 0.75f, true);
    g.setColour (juce::Colour (0xff1d2405));
    g.strokePath (arc, juce::PathStrokeType (1.6f));

    juce::Path redArc;
    redArc.addCentredArc (cx, pivotY, arcR, arcR, 0.0f, 0.28f, 0.75f, true);
    g.setColour (juce::Colour (0xffb81d13));
    g.strokePath (redArc, juce::PathStrokeType (2.6f));

    g.setColour (juce::Colour (0xff1d2405));
    g.setFont (juce::Font (13.0f, juce::Font::bold));
    g.drawText ("VU", b.withTrimmedTop (36.0f).withHeight (16.0f), juce::Justification::centred);
    g.setFont (juce::Font (8.5f, juce::Font::bold));
    g.drawText (subtitle, b.withTrimmedTop (52.0f).withHeight (14.0f), juce::Justification::centred);

    float norm = juce::jmap (juce::jlimit (-20.0f, 3.0f, currentDb), -20.0f, 3.0f, 0.0f, 1.0f);
    float needleAngle = juce::jmap (norm, 0.0f, 1.0f, -0.72f, 0.72f);

    g.setColour (juce::Colour (0xff181c04));
    g.drawLine (cx, pivotY,
                cx + std::sin (needleAngle) * (arcR + 4.0f),
                pivotY - std::cos (needleAngle) * (arcR + 4.0f), 2.0f);

    g.setColour (juce::Colour (0xff1b1e24));
    g.fillEllipse (cx - 9.0f, b.getBottom() - 9.0f, 18.0f, 18.0f);
}

SectionSlotsOverlay::SectionSlotsOverlay (PsychoAcousticRackProcessor& proc, int secIndex,
                                          const juce::String& secTitle, std::function<void()> onStateChanged)
    : processor (proc), sectionIndex (secIndex), title (secTitle), onChangeCallback (onStateChanged)
{
    for (int i = 0; i < 3; ++i)
    {
        rows[i].slotBadge.setText ("SLOT " + juce::String (i + 1), juce::dontSendNotification);
        rows[i].slotBadge.setColour (juce::Label::textColourId, RackColors::goldBright);
        addAndMakeVisible (rows[i].slotBadge);

        rows[i].selectPluginBtn.onClick = [this, i]() { showPluginChooserMenu (i); };
        addAndMakeVisible (rows[i].selectPluginBtn);

        rows[i].openGuiBtn.onClick = [this, i]() { openPluginNativeWindow (i); };
        addAndMakeVisible (rows[i].openGuiBtn);

        rows[i].bypassBtn.onClick = [this, i]()
        {
            bool cur = processor.rack[sectionIndex][i].bypassed;
            processor.setPluginBypassed (sectionIndex, i, ! cur);
            refreshRows();
            if (onChangeCallback) onChangeCallback();
        };
        addAndMakeVisible (rows[i].bypassBtn);

        rows[i].deleteBtn.onClick = [this, i]()
        {
            processor.removeThirdPartyPlugin (sectionIndex, i);
            refreshRows();
            if (onChangeCallback) onChangeCallback();
        };
        addAndMakeVisible (rows[i].deleteBtn);
    }

    scanBtn.onClick = [this]()
    {
        scanBtn.setButtonText ("SCANNING...");
        processor.scanSystemPluginsAsync ([this]()
        {
            scanBtn.setButtonText ("SCAN AU / VST");
        });
    };
    addAndMakeVisible (scanBtn);

    closeBtn.onClick = [this]() { setVisible (false); };
    addAndMakeVisible (closeBtn);

    refreshRows();
}

void SectionSlotsOverlay::refreshRows()
{
    for (int i = 0; i < 3; ++i)
    {
        const auto& item = processor.rack[sectionIndex][i];
        if (item.hasPlugin)
        {
            rows[i].selectPluginBtn.setButtonText (item.description.name + " [" + item.description.pluginFormatName + "]");
            rows[i].bypassBtn.setButtonText (item.bypassed ? "BYPASSED" : "ACTIVE");
            rows[i].bypassBtn.setColour (juce::TextButton::buttonColourId,
                                         item.bypassed ? juce::Colour (0xff3a2222) : juce::Colour (0xff1e3b24));
            rows[i].openGuiBtn.setEnabled (true);
            rows[i].bypassBtn.setEnabled (true);
            rows[i].deleteBtn.setEnabled (true);
        }
        else
        {
            rows[i].selectPluginBtn.setButtonText ("+ Load AU / VST Plugin...");
            rows[i].bypassBtn.setButtonText ("BYPASS");
            rows[i].bypassBtn.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff222630));
            rows[i].openGuiBtn.setEnabled (false);
            rows[i].bypassBtn.setEnabled (false);
            rows[i].deleteBtn.setEnabled (false);
        }
    }
}

void SectionSlotsOverlay::showPluginChooserMenu (int slotIndex)
{
    juce::PopupMenu menu;
    const auto& types = processor.knownPluginList.getTypes();

    if (types.isEmpty())
    {
        menu.addItem (1, "No plugins cached yet — click SCAN AU / VST first");
    }
    else
    {
        for (int idx = 0; idx < types.size(); ++idx)
        {
            const auto& desc = types.getReference (idx);
            menu.addItem (idx + 10, desc.name + "  (" + desc.manufacturerName + " - " + desc.pluginFormatName + ")");
        }
    }

    menu.showMenuAsync (juce::PopupMenu::Options(), [this, slotIndex, types] (int result)
    {
        if (result >= 10 && (result - 10) < types.size())
        {
            processor.loadThirdPartyPlugin (sectionIndex, slotIndex, types.getReference (result - 10));
            refreshRows();
            if (onChangeCallback) onChangeCallback();
        }
    });
}

void SectionSlotsOverlay::openPluginNativeWindow (int slotIndex)
{
    auto* inst = processor.rack[sectionIndex][slotIndex].instance.get();
    if (inst == nullptr || ! inst->hasEditor()) return;

    if (auto* editor = inst->createEditor())
    {
        struct PluginWindow : public juce::DocumentWindow
        {
            PluginWindow (const juce::String& name)
                : juce::DocumentWindow (name, juce::Colours::darkgrey, juce::DocumentWindow::closeButton) {}
            void closeButtonPressed() override { setVisible (false); }
        };

        auto win = std::make_unique<PluginWindow> (inst->getName());
        win->setContentOwned (editor, true);
        win->centreWithSize (editor->getWidth(), editor->getHeight());
        win->setVisible (true);
        openPluginWindows.push_back (std::move (win));
    }
}

void SectionSlotsOverlay::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colours::black.withAlpha (0.76f));

    auto card = getLocalBounds().reduced (290, 115).toFloat();
    g.setColour (juce::Colour (0xff181b21));
    g.fillRoundedRectangle (card, 8.0f);

    g.setColour (RackColors::goldFrame);
    g.drawRoundedRectangle (card, 8.0f, 2.0f);

    g.setColour (RackColors::goldBright);
    g.setFont (juce::Font (14.0f, juce::Font::bold));
    g.drawText (title + " — 3 THIRD-PARTY PLUGIN SLOTS",
                card.reduced (18.0f, 12.0f).withHeight (24.0f), juce::Justification::centredLeft);
}

void SectionSlotsOverlay::resized()
{
    auto card = getLocalBounds().reduced (290, 115).reduced (18, 14);
    card.removeFromTop (34);

    for (int i = 0; i < 3; ++i)
    {
        auto row = card.removeFromTop (42);
        rows[i].slotBadge.setBounds (row.removeFromLeft (62));
        rows[i].deleteBtn.setBounds (row.removeFromRight (46).reduced (2));
        rows[i].bypassBtn.setBounds (row.removeFromRight (76).reduced (2));
        rows[i].openGuiBtn.setBounds (row.removeFromRight (38).reduced (2));
        rows[i].selectPluginBtn.setBounds (row.reduced (2));
        card.removeFromTop (8);
    }

    auto footer = card.removeFromBottom (32);
    scanBtn.setBounds (footer.removeFromLeft (140));
    closeBtn.setBounds (footer.removeFromRight (100));
}
PsychoAcousticRackEditor::SectionButton::SectionButton (const juce::String& name, bool alignRightSide,
                                                        std::function<void()> onLeft, std::function<void()> onRight)
    : sectionName (name), alignRight (alignRightSide), leftClickCb (onLeft), rightClickCb (onRight)
{
}

void PsychoAcousticRackEditor::SectionButton::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat().reduced (1.0f);

    juce::ColourGradient bg (juce::Colour (0xff20232a), 0.0f, 0.0f,
                             juce::Colour (0xff14161b), 0.0f, b.getHeight(), false);
    g.setGradientFill (bg);
    g.fillRoundedRectangle (b, 8.0f);

    g.setColour (isActive ? RackColors::neonActive : RackColors::goldFrame);
    g.drawRoundedRectangle (b, 8.0f, 2.0f);

    auto textArea = b.reduced (16.0f, 10.0f);
    if (alignRight) textArea.removeFromLeft (55.0f);
    else            textArea.removeFromRight (55.0f);

    auto just = alignRight ? juce::Justification::centredRight : juce::Justification::centredLeft;

    g.setColour (isActive ? RackColors::neonActive : RackColors::goldBright);
    g.setFont (juce::Font (16.0f, juce::Font::bold));
    g.drawText (sectionName, textArea.removeFromTop (24.0f), just);

    g.setColour (isActive ? RackColors::neonActive.withAlpha (0.85f) : juce::Colour (0xff7d8696));
    g.setFont (juce::Font (10.0f, juce::Font::bold));
    juce::String sub = (isActive ? "ACTIVE" : "BYPASS") + juce::String (" (") + juce::String (activePluginsCount) + "/3)";
    g.drawText (sub, textArea, just);
}

void PsychoAcousticRackEditor::SectionButton::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isRightButtonDown() || e.mods.isCtrlDown())
    {
        if (rightClickCb) rightClickCb();
    }
    else
    {
        if (leftClickCb) leftClickCb();
    }
}

PsychoAcousticRackEditor::PsychoAcousticRackEditor (PsychoAcousticRackProcessor& p)
    : AudioProcessorEditor (&p), audioProcessor (p)
{
    setLookAndFeel (&goldLnf);
    setSize (1120, 500);

    const std::array<juce::String, 4> titles { "MIC", "GTR", "MOD", "REV" };
    for (int i = 0; i < 4; ++i)
    {
        bool alignRight = (i == 1 || i == 3);
        sectionBtns[i] = std::make_unique<SectionButton> (
            titles[i], alignRight,
            [this, i]()
            {
                audioProcessor.setSectionActive (i, ! audioProcessor.sectionActive[i]);
                repaint();
            },
            [this, i]() { openSectionOverlay (i); });
        addAndMakeVisible (*sectionBtns[i]);
    }

    refreshPresetList();
    presetBox.onChange = [this]()
    {
        int idx = presetBox.getSelectedItemIndex();
        if (idx >= 0) audioProcessor.loadPresetByIndex (idx);
        repaint();
    };
    addAndMakeVisible (presetBox);

    prevPresetBtn.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff0e3660));
    prevPresetBtn.onClick = [this]()
    {
        int next = audioProcessor.currentPresetIndex - 1;
        if (next < 0) next = audioProcessor.userPresets.size() - 1;
        audioProcessor.loadPresetByIndex (next);
        refreshPresetList();
        repaint();
    };
    addAndMakeVisible (prevPresetBtn);

    nextPresetBtn.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff0e3660));
    nextPresetBtn.onClick = [this]()
    {
        int next = (audioProcessor.currentPresetIndex + 1) % juce::jmax (1, audioProcessor.userPresets.size());
        audioProcessor.loadPresetByIndex (next);
        refreshPresetList();
        repaint();
    };
    addAndMakeVisible (nextPresetBtn);

    savePresetBtn.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff1860a8));
    savePresetBtn.onClick = [this]() { promptSavePreset(); };
    addAndMakeVisible (savePresetBtn);

    addAndMakeVisible (sizeKnob);
    sizeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        audioProcessor.apvts, "size", sizeKnob);

    for (auto* sl : { &inputKnob, &outputKnob })
    {
        sl->setSliderStyle (juce::Slider::RotaryVerticalDrag);
        sl->setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        addAndMakeVisible (*sl);
    }
    inAttachment  = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "inputDb", inputKnob);
    outAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "outputDb", outputKnob);

    addAndMakeVisible (vuIn);
    addAndMakeVisible (vuOut);

    autoGainBtn.setColour (juce::ToggleButton::textColourId, juce::Colours::white);
    addAndMakeVisible (autoGainBtn);
    autoGainAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        audioProcessor.apvts, "autoGain", autoGainBtn);

    startTimerHz (30);
}

PsychoAcousticRackEditor::~PsychoAcousticRackEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void PsychoAcousticRackEditor::openSectionOverlay (int sectionIndex)
{
    const std::array<juce::String, 4> titles { "MIC", "GTR", "MOD", "REV" };
    activeOverlay = std::make_unique<SectionSlotsOverlay> (
        audioProcessor, sectionIndex, titles[sectionIndex], [this]() { repaint(); });
    addAndMakeVisible (*activeOverlay);
    activeOverlay->setBounds (getLocalBounds());
}

void PsychoAcousticRackEditor::refreshPresetList()
{
    presetBox.clear (juce::dontSendNotification);
    for (int i = 0; i < audioProcessor.userPresets.size(); ++i)
        presetBox.addItem (audioProcessor.userPresets[i].name, i + 1);

    presetBox.setSelectedItemIndex (audioProcessor.currentPresetIndex, juce::dontSendNotification);
}

void PsychoAcousticRackEditor::promptSavePreset()
{
    auto* aw = new juce::AlertWindow ("SAVE RACK PRESET",
                                      "Enter preset name (saves all 12 plugins, SIZE & settings):",
                                      juce::AlertWindow::NoIcon);
    aw->addTextEditor ("presetName", "My Custom Mix Chain");
    aw->addButton ("SAVE", 1, juce::KeyPress (juce::KeyPress::returnKey));
    aw->addButton ("CANCEL", 0, juce::KeyPress (juce::KeyPress::escapeKey));

    aw->enterModalState (true, juce::ModalCallbackFunction::create ([this, aw] (int res)
    {
        if (res == 1)
        {
            audioProcessor.saveCurrentAsPreset (aw->getTextEditorContents ("presetName"));
            refreshPresetList();
        }
        delete aw;
    }));
}

void PsychoAcousticRackEditor::timerCallback()
{
    vuIn.setLevelDb  (audioProcessor.vuInputLevelDb.load());
    vuOut.setLevelDb (audioProcessor.vuOutputLevelDb.load());

    for (int s = 0; s < 4; ++s)
    {
        int cnt = 0;
        for (int p = 0; p < 3; ++p)
            if (audioProcessor.rack[s][p].hasPlugin && ! audioProcessor.rack[s][p].bypassed)
                ++cnt;

        sectionBtns[s]->isActive = audioProcessor.sectionActive[s];
        sectionBtns[s]->activePluginsCount = cnt;
        sectionBtns[s]->repaint();
    }
}

void PsychoAcousticRackEditor::mouseDown (const juce::MouseEvent& e)
{
    for (int i = 0; i < 4; ++i)
    {
        if (lcdCellBounds[i].contains (e.getPosition()))
        {
            openSectionOverlay (i);
            return;
        }
    }
}

void PsychoAcousticRackEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff0e1013));
    g.setColour (juce::Colour (0xff15181e));
    g.fillRect (44, 0, getWidth() - 88, getHeight());

    g.setColour (juce::Colour (0xff060709));
    for (int xPos : { 15, getWidth() - 29 })
    {
        for (int yPos : { 24, getHeight() - 48 })
        {
            g.fillRoundedRectangle ((float) xPos, (float) yPos, 14.0f, 24.0f, 7.0f);
            g.setColour (RackColors::goldFrame.withAlpha (0.6f));
            g.drawRoundedRectangle ((float) xPos, (float) yPos, 14.0f, 24.0f, 7.0f, 1.0f);
            g.setColour (juce::Colour (0xff060709));
        }
    }

    auto face = getLocalBounds().reduced (54, 12).toFloat();
    g.setColour (RackColors::goldFrame);
    g.drawRoundedRectangle (face, 6.0f, 2.2f);

    for (auto pt : { face.getTopLeft().translated (12, 12), face.getTopRight().translated (-12, 12),
                     face.getBottomLeft().translated (12, -12), face.getBottomRight().translated (-12, -12) })
    {
        g.setColour (RackColors::goldBright);
        g.fillEllipse (pt.x - 5.0f, pt.y - 5.0f, 10.0f, 10.0f);
        g.setColour (juce::Colour (0xff3d2a06));
        g.drawLine (pt.x - 3.0f, pt.y - 2.0f, pt.x + 3.0f, pt.y + 2.0f, 1.4f);
    }

    g.setColour (RackColors::goldBright);
    g.setFont (juce::Font (16.0f, juce::Font::bold));
    g.drawText ("PSYCHO ACOUSTIC MODULE", 80, 20, 420, 22, juce::Justification::centredLeft);

    g.setColour (juce::Colour (0xff8a94a6));
    g.setFont (juce::Font (10.5f, juce::Font::bold));
    g.drawText ("3U ANALOG / DSP HYBRID RACK PROCESSOR", 600, 20, 440, 22, juce::Justification::centredRight);

    auto lcdOuter = juce::Rectangle<float> (80.0f, 48.0f, (float) getWidth() - 160.0f, 122.0f);
    juce::ColourGradient lcdGrad (RackColors::lcdBgTop, 0.0f, lcdOuter.getY(),
                                  RackColors::lcdBgBot, 0.0f, lcdOuter.getBottom(), false);
    g.setGradientFill (lcdGrad);
    g.fillRoundedRectangle (lcdOuter, 5.0f);

    g.setColour (RackColors::goldFrame);
    g.drawRoundedRectangle (lcdOuter, 5.0f, 2.0f);

    const std::array<juce::String, 4> secNames { "MIC // 3 SLOTS", "GTR // 3 SLOTS", "MOD // 3 SLOTS", "REV // 3 SLOTS" };
    for (int i = 0; i < 4; ++i)
    {
        auto cell = lcdCellBounds[i].toFloat();
        g.setColour (juce::Colour (0xff061628).withAlpha (0.72f));
        g.fillRoundedRectangle (cell, 4.0f);

        g.setColour (audioProcessor.sectionActive[i] ? RackColors::goldFrame : RackColors::goldFrame.withAlpha (0.45f));
        g.drawRoundedRectangle (cell, 4.0f, 1.4f);

        g.setColour (RackColors::goldBright);
        g.setFont (juce::Font (10.0f, juce::Font::bold));

Шаг 3 из 3 для Source/PluginEditor.cpp (финал — 4 кнопки, табло с золотыми рамками и разметка)

Вставляй этот последний кусок в самый конец PluginEditor.cpp и нажимай Commit changes:
cpp
PsychoAcousticRackEditor::SectionButton::SectionButton (const juce::String& name, bool alignRightSide,
                                                        std::function<void()> onLeft, std::function<void()> onRight)
    : sectionName (name), alignRight (alignRightSide), leftClickCb (onLeft), rightClickCb (onRight)
{
}

void PsychoAcousticRackEditor::SectionButton::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat().reduced (1.0f);

    juce::ColourGradient bg (juce::Colour (0xff20232a), 0.0f, 0.0f,
                             juce::Colour (0xff14161b), 0.0f, b.getHeight(), false);
    g.setGradientFill (bg);
    g.fillRoundedRectangle (b, 8.0f);

    g.setColour (isActive ? RackColors::neonActive : RackColors::goldFrame);
    g.drawRoundedRectangle (b, 8.0f, 2.0f);

    auto textArea = b.reduced (16.0f, 10.0f);
    if (alignRight) textArea.removeFromLeft (55.0f);
    else            textArea.removeFromRight (55.0f);

    auto just = alignRight ? juce::Justification::centredRight : juce::Justification::centredLeft;

    g.setColour (isActive ? RackColors::neonActive : RackColors::goldBright);
    g.setFont (juce::Font (16.0f, juce::Font::bold));
    g.drawText (sectionName, textArea.removeFromTop (24.0f), just);

    g.setColour (isActive ? RackColors::neonActive.withAlpha (0.85f) : juce::Colour (0xff7d8696));
    g.setFont (juce::Font (10.0f, juce::Font::bold));
    juce::String sub = (isActive ? "ACTIVE" : "BYPASS") + juce::String (" (") + juce::String (activePluginsCount) + "/3)";
    g.drawText (sub, textArea, just);
}

void PsychoAcousticRackEditor::SectionButton::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isRightButtonDown() || e.mods.isCtrlDown())
    {
        if (rightClickCb) rightClickCb();
    }
    else
    {
        if (leftClickCb) leftClickCb();
    }
}

PsychoAcousticRackEditor::PsychoAcousticRackEditor (PsychoAcousticRackProcessor& p)
    : AudioProcessorEditor (&p), audioProcessor (p)
{
    setLookAndFeel (&goldLnf);
    setSize (1120, 500);

    const std::array<juce::String, 4> titles { "MIC", "GTR", "MOD", "REV" };
    for (int i = 0; i < 4; ++i)
    {
        bool alignRight = (i == 1 || i == 3);
        sectionBtns[i] = std::make_unique<SectionButton> (
            titles[i], alignRight,
            [this, i]()
            {
                audioProcessor.setSectionActive (i, ! audioProcessor.sectionActive[i]);
                repaint();
            },
            [this, i]() { openSectionOverlay (i); });
        addAndMakeVisible (*sectionBtns[i]);
    }

    refreshPresetList();
    presetBox.onChange = [this]()
    {
        int idx = presetBox.getSelectedItemIndex();
        if (idx >= 0) audioProcessor.loadPresetByIndex (idx);
        repaint();
    };
    addAndMakeVisible (presetBox);

    prevPresetBtn.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff0e3660));
    prevPresetBtn.onClick = [this]()
    {
        int next = audioProcessor.currentPresetIndex - 1;
        if (next < 0) next = audioProcessor.userPresets.size() - 1;
        audioProcessor.loadPresetByIndex (next);
        refreshPresetList();
        repaint();
    };
    addAndMakeVisible (prevPresetBtn);

    nextPresetBtn.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff0e3660));
    nextPresetBtn.onClick = [this]()
    {
        int next = (audioProcessor.currentPresetIndex + 1) % juce::jmax (1, audioProcessor.userPresets.size());
        audioProcessor.loadPresetByIndex (next);
        refreshPresetList();
        repaint();
    };
    addAndMakeVisible (nextPresetBtn);

    savePresetBtn.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff1860a8));
    savePresetBtn.onClick = [this]() { promptSavePreset(); };
    addAndMakeVisible (savePresetBtn);

    addAndMakeVisible (sizeKnob);
    sizeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        audioProcessor.apvts, "size", sizeKnob);

    for (auto* sl : { &inputKnob, &outputKnob })
    {
        sl->setSliderStyle (juce::Slider::RotaryVerticalDrag);
        sl->setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        addAndMakeVisible (*sl);
    }
    inAttachment  = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "inputDb", inputKnob);
    outAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "outputDb", outputKnob);

    addAndMakeVisible (vuIn);
    addAndMakeVisible (vuOut);

    autoGainBtn.setColour (juce::ToggleButton::textColourId, juce::Colours::white);
    addAndMakeVisible (autoGainBtn);
    autoGainAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        audioProcessor.apvts, "autoGain", autoGainBtn);

    startTimerHz (30);
}

PsychoAcousticRackEditor::~PsychoAcousticRackEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void PsychoAcousticRackEditor::openSectionOverlay (int sectionIndex)
{
    const std::array<juce::String, 4> titles { "MIC", "GTR", "MOD", "REV" };
    activeOverlay = std::make_unique<SectionSlotsOverlay> (
        audioProcessor, sectionIndex, titles[sectionIndex], [this]() { repaint(); });
    addAndMakeVisible (*activeOverlay);
    activeOverlay->setBounds (getLocalBounds());
}

void PsychoAcousticRackEditor::refreshPresetList()
{
    presetBox.clear (juce::dontSendNotification);
    for (int i = 0; i < audioProcessor.userPresets.size(); ++i)
        presetBox.addItem (audioProcessor.userPresets[i].name, i + 1);

    presetBox.setSelectedItemIndex (audioProcessor.currentPresetIndex, juce::dontSendNotification);
}

void PsychoAcousticRackEditor::promptSavePreset()
{
    auto* aw = new juce::AlertWindow ("SAVE RACK PRESET",
                                      "Enter preset name (saves all 12 plugins, SIZE & settings):",
                                      juce::AlertWindow::NoIcon);
    aw->addTextEditor ("presetName", "My Custom Mix Chain");
    aw->addButton ("SAVE", 1, juce::KeyPress (juce::KeyPress::returnKey));
    aw->addButton ("CANCEL", 0, juce::KeyPress (juce::KeyPress::escapeKey));

    aw->enterModalState (true, juce::ModalCallbackFunction::create ([this, aw] (int res)
    {
        if (res == 1)
        {
            audioProcessor.saveCurrentAsPreset (aw->getTextEditorContents ("presetName"));
            refreshPresetList();
        }
        delete aw;
    }));
}

void PsychoAcousticRackEditor::timerCallback()
{
    vuIn.setLevelDb  (audioProcessor.vuInputLevelDb.load());
    vuOut.setLevelDb (audioProcessor.vuOutputLevelDb.load());

    for (int s = 0; s < 4; ++s)
    {
        int cnt = 0;
        for (int p = 0; p < 3; ++p)
            if (audioProcessor.rack[s][p].hasPlugin && ! audioProcessor.rack[s][p].bypassed)
                ++cnt;

        sectionBtns[s]->isActive = audioProcessor.sectionActive[s];
        sectionBtns[s]->activePluginsCount = cnt;
        sectionBtns[s]->repaint();
    }
}

void PsychoAcousticRackEditor::mouseDown (const juce::MouseEvent& e)
{
    for (int i = 0; i < 4; ++i)
    {
        if (lcdCellBounds[i].contains (e.getPosition()))
        {
            openSectionOverlay (i);
            return;
        }
    }
}

void PsychoAcousticRackEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff0e1013));
    g.setColour (juce::Colour (0xff15181e));
    g.fillRect (44, 0, getWidth() - 88, getHeight());

    g.setColour (juce::Colour (0xff060709));
    for (int xPos : { 15, getWidth() - 29 })
    {
        for (int yPos : { 24, getHeight() - 48 })
        {
            g.fillRoundedRectangle ((float) xPos, (float) yPos, 14.0f, 24.0f, 7.0f);
            g.setColour (RackColors::goldFrame.withAlpha (0.6f));
            g.drawRoundedRectangle ((float) xPos, (float) yPos, 14.0f, 24.0f, 7.0f, 1.0f);
            g.setColour (juce::Colour (0xff060709));
        }
    }

    auto face = getLocalBounds().reduced (54, 12).toFloat();
    g.setColour (RackColors::goldFrame);
    g.drawRoundedRectangle (face, 6.0f, 2.2f);

    for (auto pt : { face.getTopLeft().translated (12, 12), face.getTopRight().translated (-12, 12),
                     face.getBottomLeft().translated (12, -12), face.getBottomRight().translated (-12, -12) })
    {
        g.setColour (RackColors::goldBright);
        g.fillEllipse (pt.x - 5.0f, pt.y - 5.0f, 10.0f, 10.0f);
        g.setColour (juce::Colour (0xff3d2a06));
        g.drawLine (pt.x - 3.0f, pt.y - 2.0f, pt.x + 3.0f, pt.y + 2.0f, 1.4f);
    }

    g.setColour (RackColors::goldBright);
    g.setFont (juce::Font (16.0f, juce::Font::bold));
    g.drawText ("PSYCHO ACOUSTIC MODULE", 80, 20, 420, 22, juce::Justification::centredLeft);

    g.setColour (juce::Colour (0xff8a94a6));
    g.setFont (juce::Font (10.5f, juce::Font::bold));
    g.drawText ("3U ANALOG / DSP HYBRID RACK PROCESSOR", 600, 20, 440, 22, juce::Justification::centredRight);

    auto lcdOuter = juce::Rectangle<float> (80.0f, 48.0f, (float) getWidth() - 160.0f, 122.0f);
    juce::ColourGradient lcdGrad (RackColors::lcdBgTop, 0.0f, lcdOuter.getY(),
                                  RackColors::lcdBgBot, 0.0f, lcdOuter.getBottom(), false);
    g.setGradientFill (lcdGrad);
    g.fillRoundedRectangle (lcdOuter, 5.0f);

    g.setColour (RackColors::goldFrame);
    g.drawRoundedRectangle (lcdOuter, 5.0f, 2.0f);

    const std::array<juce::String, 4> secNames { "MIC // 3 SLOTS", "GTR // 3 SLOTS", "MOD // 3 SLOTS", "REV // 3 SLOTS" };
    for (int i = 0; i < 4; ++i)
    {
        auto cell = lcdCellBounds[i].toFloat();
        g.setColour (juce::Colour (0xff061628).withAlpha (0.72f));
        g.fillRoundedRectangle (cell, 4.0f);

        g.setColour (audioProcessor.sectionActive[i] ? RackColors::goldFrame : RackColors::goldFrame.withAlpha (0.45f));
        g.drawRoundedRectangle (cell, 4.0f, 1.4f);

        g.setColour (RackColors::goldBright);
        g.setFont (juce::Font (10.0f, juce::Font::bold));
Используйте код с осторожностью.
g.drawText (secNames[i], cell.reduced (8.0f, 4.0f).withHeight (14.0f), juce::Justification::centredLeft);
juce::String summary;
for (int p = 0; p < 3; ++p)
{
if (audioProcessor.rack[i][p].hasPlugin)
{
if (summary.isNotEmpty()) summary += " | ";
summary += audioProcessor.rack[i][p].description.name;
}
}
if (summary.isEmpty())
summary = audioProcessor.sectionActive[i] ? "[ CLICK TO LOAD 3 PLUGINS ]" : "[ BYPASSED ]";
g.setColour (audioProcessor.sectionActive[i] ? RackColors::lcdTextActive : RackColors::lcdText.withAlpha (0.6f));
g.setFont (juce::Font (juce::Font::getDefaultMonospacedFontName(), 11.5f, juce::Font::bold));
g.drawText (summary, cell.reduced (8.0f, 20.0f), juce::Justification::centredLeft, true);
}
g.setColour (RackColors::goldBright);
g.setFont (juce::Font (14.0f, juce::Font::bold));
g.drawText ("SIZE", getWidth() / 2 - 50, 178, 100, 18, juce::Justification::centred);
float sizePct = audioProcessor.apvts.getRawParameterValue ("size")->load();
g.setColour (RackColors::lcdTextActive);
g.setFont (juce::Font (11.5f, juce::Font::bold));
g.drawText (juce::String (juce::roundToInt (sizePct)) + "%",
getWidth() / 2 - 50, 342, 100, 16, juce::Justification::centred);
g.setColour (RackColors::goldBright);
g.setFont (juce::Font (11.0f, juce::Font::bold));
g.drawText ("SIGNAL FLOW", 82, 224, 240, 16, juce::Justification::centredLeft);
g.drawText ("DEPTH / MIX PROXIMITY", getWidth() - 322, 224, 240, 16, juce::Justification::centredRight);
g.setColour (juce::Colour (0xff9aa3b2));
g.setFont (juce::Font (10.5f));
g.drawText ("IN -> MIC(3) -> GTR(3) -> MOD(3)\n-> SIZE STAGE -> REV(3) -> OUT",
82, 244, 240, 36, juce::Justification::topLeft);
g.drawText ("Left: Farther in Mix (Opto + Air Roll-off)\nRight: Closer & Upfront Presence",
getWidth() - 322, 244, 240, 36, juce::Justification::topRight);
g.setColour (RackColors::goldBright);
g.setFont (juce::Font (11.0f, juce::Font::bold));
g.drawText ("INPUT", 80, 444, 70, 16, juce::Justification::centred);
g.drawText ("OUTPUT", getWidth() - 150, 444, 70, 16, juce::Justification::centred);
auto agRect = autoGainBtn.getBounds().toFloat();
bool agActive = autoGainBtn.getToggleState();
g.setColour (agActive ? juce::Colour (0xff16599c) : juce::Colour (0xff191c23));
g.fillRoundedRectangle (agRect, 24.0f);
g.setColour (agActive ? juce::Colour (0xff6cc0ff) : RackColors::goldFrame);
g.drawRoundedRectangle (agRect, 24.0f, 2.2f);
}
void PsychoAcousticRackEditor::resized()
{
const int lcdLeft = 92;
const int lcdWidth = getWidth() - 184;
const int cellW = (lcdWidth - 30) / 4;
for (int i = 0; i < 4; ++i)
lcdCellBounds[i] = juce::Rectangle (lcdLeft + i * (cellW + 10), 56, cellW, 64);
presetBox.setBounds (lcdLeft + 65, 130, 320, 26);
prevPresetBtn.setBounds (getWidth() - 355, 130, 68, 26);
nextPresetBtn.setBounds (getWidth() - 280, 130, 68, 26);
savePresetBtn.setBounds (getWidth() - 205, 130, 113, 26);
const int cx = getWidth() / 2;
const int clusterTop = 196;
const int btnW = 198;
const int btnH = 74;
sectionBtns[0]->setBounds (cx - btnW - 7, clusterTop, btnW, btnH);
sectionBtns[1]->setBounds (cx + 7,        clusterTop, btnW, btnH);
sectionBtns[2]->setBounds (cx - btnW - 7, clusterTop + btnH + 14, btnW, btnH);
sectionBtns[3]->setBounds (cx + 7,        clusterTop + btnH + 14, btnW, btnH);
sizeKnob.setBounds (cx - 68, clusterTop + 14, 136, 136);
const int botY = 376;
inputKnob.setBounds  (82, botY, 66, 66);
vuIn.setBounds       (172, botY - 4, 245, 86);
autoGainBtn.setBounds (cx - 82, botY + 14, 164, 48);
vuOut.setBounds      (getWidth() - 417, botY - 4, 245, 86);
outputKnob.setBounds (getWidth() - 148, botY, 66, 66);
if (activeOverlay != nullptr)
activeOverlay->setBounds (getLocalBounds());
}

