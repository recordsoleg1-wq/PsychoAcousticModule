#include "PluginEditor.h"
#include <cmath>

// =============================================================================
// BlueLcdDisplay (статический синий LCD-экран + выпадающее меню пресетов + SAVE)
// =============================================================================
BlueLcdDisplay::BlueLcdDisplay()
{
    setOpaque (true);

    presetBox.setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff0b2747));
    presetBox.setColour (juce::ComboBox::textColourId, juce::Colour (0xff9ad8ff));
    presetBox.setColour (juce::ComboBox::outlineColourId, juce::Colour (0xff235c9c));
    presetBox.setColour (juce::ComboBox::arrowColourId, juce::Colour (0xff4db8ff));
    addAndMakeVisible (presetBox);

    saveBtn.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff123c6e));
    saveBtn.setColour (juce::TextButton::textColourOffId, juce::Colour (0xff9ad8ff));
    addAndMakeVisible (saveBtn);
}

void BlueLcdDisplay::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (juce::Colour (0xff07192e));
    g.fillRoundedRectangle (b, 6.0f);

    g.setColour (juce::Colour (0xff1a4b84));
    g.drawRoundedRectangle (b.reduced (1.0f), 6.0f, 1.5f);

    auto textArea = getLocalBounds().reduced (10, 4).withTrimmedRight (215);
    g.setColour (juce::Colour (0xff4db8ff));
    g.setFont (juce::Font (juce::Font::getDefaultMonospacedFontName(), 12.5f, juce::Font::bold));
    g.drawText (line1, textArea.removeFromTop (20), juce::Justification::centredLeft);

    g.setColour (juce::Colour (0xff9ad8ff));
    g.setFont (juce::Font (juce::Font::getDefaultMonospacedFontName(), 11.0f, juce::Font::plain));
    g.drawText (line2, textArea.removeFromBottom (18), juce::Justification::centredLeft);
}

void BlueLcdDisplay::resized()
{
    auto rightZone = getLocalBounds().reduced (6, 12).removeFromRight (205);
    saveBtn.setBounds (rightZone.removeFromRight (46));
    rightZone.removeFromRight (4);
    presetBox.setBounds (rightZone);
}

// =============================================================================
// BigModuleButton (ЛКМ = ВКЛ/ВЫКЛ, ПКМ = ОТКРЫТЬ ИНТЕРФЕЙС)
// =============================================================================
void BigModuleButton::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (isSelected ? juce::Colour (0xff252934) : juce::Colour (0xff181a20));
    g.fillRoundedRectangle (b, 8.0f);

    g.setColour (isSelected ? accent : juce::Colour (0xff323746));
    g.drawRoundedRectangle (b, 8.0f, isSelected ? 2.0f : 1.0f);

    auto ledArea = juce::Rectangle<float> (b.getX() + 10.0f, b.getCentreY() - 5.0f, 10.0f, 10.0f);
    g.setColour (isModuleOn ? accent : juce::Colour (0xff3a3f4d));
    g.fillEllipse (ledArea);

    g.setColour (isModuleOn ? juce::Colours::white : juce::Colour (0xff8890a4));
    g.setFont (juce::Font (12.0f, juce::Font::bold));
    g.drawText (title, getLocalBounds().withTrimmedLeft (25).withTrimmedRight (4), juce::Justification::centredLeft);
}

// =============================================================================
// GraphicEqView (интерактивный график EQ + FFT + Stereo/Mid/Side)
// =============================================================================
GraphicEqView::GraphicEqView (PsychoAcousticModuleAudioProcessor& p) : processor (p)
{
    scopeData.fill (-100.0f);
}

juce::String GraphicEqView::getActivePrefix() const
{
    const int mode = static_cast<int> (processor.apvts.getRawParameterValue ("eq_ms_mode")->load());
    return (mode == 2) ? "eqs_" : "eq_";
}

float GraphicEqView::freqToX (float freq) const
{
    const float norm = std::log (juce::jlimit (20.0f, 20000.0f, freq) / 20.0f) / std::log (1000.0f);
    return norm * static_cast<float> (getWidth());
}

float GraphicEqView::xToFreq (float x) const
{
    const float norm = juce::jlimit (0.0f, 1.0f, x / static_cast<float> (juce::jmax (1, getWidth())));
    return 20.0f * std::pow (1000.0f, norm);
}

float GraphicEqView::gainToY (float gain) const
{
    const float norm = 0.5f - (juce::jlimit (-15.0f, 15.0f, gain) / 30.0f);
    return norm * static_cast<float> (getHeight());
}

float GraphicEqView::yToGain (float y) const
{
    const float norm = y / static_cast<float> (juce::jmax (1, getHeight()));
    return juce::jlimit (-15.0f, 15.0f, (0.5f - norm) * 30.0f);
}

void GraphicEqView::drawNextFrameOfSpectrum()
{
    window.multiplyWithWindowingTable (processor.fftData.data(), PsychoAcousticModuleAudioProcessor::fftSize);
    forwardFFT.performFrequencyOnlyForwardTransform (processor.fftData.data());

    const float mindB = -90.0f;
    const float maxdB = 0.0f;

    for (size_t i = 0; i < scopeData.size(); ++i)
    {
        const float skewedX = 1.0f - std::exp (std::log (1.0f - static_cast<float> (i) / scopeData.size()) * 0.2f);
        const int fftIdx = juce::jlimit (0, PsychoAcousticModuleAudioProcessor::fftSize / 2,
            static_cast<int> (skewedX * (PsychoAcousticModuleAudioProcessor::fftSize * 0.5f)));

        const float level = juce::jmap (
            juce::jlimit (mindB, maxdB, juce::Decibels::gainToDecibels (processor.fftData[static_cast<size_t> (fftIdx)])
                                        - juce::Decibels::gainToDecibels (static_cast<float> (PsychoAcousticModuleAudioProcessor::fftSize))),
            mindB, maxdB, 0.0f, 1.0f);

        scopeData[i] = scopeData[i] * 0.7f + level * 0.3f;
    }
    repaint();
}

void GraphicEqView::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (juce::Colour (0xff0f1216));
    g.fillRoundedRectangle (b, 6.0f);

    g.setColour (juce::Colour (0xff1f262e));
    for (float f : { 50.0f, 100.0f, 250.0f, 500.0f, 1000.0f, 2500.0f, 5000.0f, 10000.0f })
        g.drawVerticalLine (static_cast<int> (freqToX (f)), 0.0f, b.getHeight());
    g.drawHorizontalLine (static_cast<int> (b.getCentreY()), 0.0f, b.getWidth());

    juce::Path fftPath;
    fftPath.startNewSubPath (0.0f, b.getHeight());
    for (size_t i = 0; i < scopeData.size(); ++i)
    {
        const float x = (static_cast<float> (i) / static_cast<float> (scopeData.size() - 1)) * b.getWidth();
        const float y = b.getHeight() * (1.0f - scopeData[i]);
        fftPath.lineTo (x, y);
    }
    fftPath.lineTo (b.getWidth(), b.getHeight());
    fftPath.closeSubPath();
    g.setColour (juce::Colour (0x33a3e635));
    g.fillPath (fftPath);

    const auto p = getActivePrefix();
    const float hpfF = processor.apvts.getRawParameterValue (p + "hpf_freq")->load();
    const float lsF  = processor.apvts.getRawParameterValue (p + "ls_freq")->load();
    const float lsG  = processor.apvts.getRawParameterValue (p + "ls_gain")->load();
    const float lmF  = processor.apvts.getRawParameterValue (p + "lm_freq")->load();
    const float lmG  = processor.apvts.getRawParameterValue (p + "lm_gain")->load();
    const float lmQ  = processor.apvts.getRawParameterValue (p + "lm_q")->load();
    const float hmF  = processor.apvts.getRawParameterValue (p + "hm_freq")->load();
    const float hmG  = processor.apvts.getRawParameterValue (p + "hm_gain")->load();
    const float hmQ  = processor.apvts.getRawParameterValue (p + "hm_q")->load();
    const float hsF  = processor.apvts.getRawParameterValue (p + "hs_freq")->load();
    const float hsG  = processor.apvts.getRawParameterValue (p + "hs_gain")->load();

    juce::Path eqCurve;
    for (int x = 0; x < getWidth(); x += 2)
    {
        const float f = xToFreq (static_cast<float> (x));
        float totalDb = 0.0f;

        if (f < hpfF)
            totalDb -= 12.0f * std::log2 (hpfF / juce::jmax (15.0f, f));

        totalDb += lsG / (1.0f + std::pow (f / lsF, 2.0f));
        const float dLm = std::log2 (f / lmF) * lmQ;
        totalDb += lmG * std::exp (-dLm * dLm * 2.0f);
        const float dHm = std::log2 (f / hmF) * hmQ;
        totalDb += hmG * std::exp (-dHm * dHm * 2.0f);
        totalDb += hsG / (1.0f + std::pow (hsF / f, 2.0f));

        const float y = gainToY (totalDb);
        if (x == 0) eqCurve.startNewSubPath (static_cast<float> (x), y);
        else        eqCurve.lineTo (static_cast<float> (x), y);
    }

    g.setColour (juce::Colour (0xffbef264));
    g.strokePath (eqCurve, juce::PathStrokeType (2.0f));

    const std::array<juce::Point<float>, 5> nodes {{
        { freqToX (hpfF), gainToY (0.0f) },
        { freqToX (lsF),  gainToY (lsG) },
        { freqToX (lmF),  gainToY (lmG) },
        { freqToX (hmF),  gainToY (hmG) },
        { freqToX (hsF),  gainToY (hsG) }
    }};

    for (size_t i = 0; i < nodes.size(); ++i)
    {
        g.setColour (static_cast<int> (i) == draggedBand ? juce::Colours::white : juce::Colour (0xffa3e635));
        g.fillEllipse (nodes[i].x - 5.5f, nodes[i].y - 5.5f, 11.0f, 11.0f);
        g.setColour (juce::Colours::black);
        g.drawEllipse (nodes[i].x - 5.5f, nodes[i].y - 5.5f, 11.0f, 11.0f, 1.5f);
    }

    g.setColour (juce::Colour (0xff323a46));
    g.drawRoundedRectangle (b, 6.0f, 1.0f);
}

void GraphicEqView::mouseDown (const juce::MouseEvent& e)
{
    const auto p = getActivePrefix();
    const std::array<juce::Point<float>, 5> nodes {{
        { freqToX (processor.apvts.getRawParameterValue (p + "hpf_freq")->load()), gainToY (0.0f) },
        { freqToX (processor.apvts.getRawParameterValue (p + "ls_freq")->load()),  gainToY (processor.apvts.getRawParameterValue (p + "ls_gain")->load()) },
        { freqToX (processor.apvts.getRawParameterValue (p + "lm_freq")->load()),  gainToY (processor.apvts.getRawParameterValue (p + "lm_gain")->load()) },
        { freqToX (processor.apvts.getRawParameterValue (p + "hm_freq")->load()),  gainToY (processor.apvts.getRawParameterValue (p + "hm_gain")->load()) },
        { freqToX (processor.apvts.getRawParameterValue (p + "hs_freq")->load()),  gainToY (processor.apvts.getRawParameterValue (p + "hs_gain")->load()) }
    }};

    draggedBand = -1;
    float bestDist = 18.0f;
    for (int i = 0; i < 5; ++i)
    {
Переходим к финальному Шагу 5 из 5: Source/PluginEditor.cpp.
В этом файле реализованы:
• Синее LCD-табло (обновляется строго по событию клика, без таймера) со встроенным выпадающим меню пресетов и кнопкой SAVE (открывает диалоговое окно ввода имени пресета).
• 4 большие кнопки модулей (ЛКМ — мгновенный Bypass блока, ПКМ — открыть окно блока).
• Весь интерфейс Кнопки 1 (1. MIC / PRE): 4 преампа + Auto-Gain, калибровка LEARN (3s) → FROZEN * + 6 студийных микрофонов, интерактивный график эквалайзера с перетаскиваемыми точками + FFT + STEREO / MID / SIDE, и жёлто-зелёный цифровой компрессор со шкалой GR.

Что сделать прямо сейчас

1. Открой на GitHub файл Source/PluginEditor.cpp.
2. Нажми карандаш (Edit), выдели весь старый текст (Ctrl+A), удали и вставь код ниже (копируй строго внутри рамки кода).
3. Нажми Commit changes — и GitHub Actions сразу запустит сборку!
cpp
#include "PluginEditor.h"
#include <cmath>

// =============================================================================
// BlueLcdDisplay (статический синий LCD-экран + выпадающее меню пресетов + SAVE)
// =============================================================================
BlueLcdDisplay::BlueLcdDisplay()
{
    setOpaque (true);

    presetBox.setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff0b2747));
    presetBox.setColour (juce::ComboBox::textColourId, juce::Colour (0xff9ad8ff));
    presetBox.setColour (juce::ComboBox::outlineColourId, juce::Colour (0xff235c9c));
    presetBox.setColour (juce::ComboBox::arrowColourId, juce::Colour (0xff4db8ff));
    addAndMakeVisible (presetBox);

    saveBtn.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff123c6e));
    saveBtn.setColour (juce::TextButton::textColourOffId, juce::Colour (0xff9ad8ff));
    addAndMakeVisible (saveBtn);
}

void BlueLcdDisplay::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (juce::Colour (0xff07192e));
    g.fillRoundedRectangle (b, 6.0f);

    g.setColour (juce::Colour (0xff1a4b84));
    g.drawRoundedRectangle (b.reduced (1.0f), 6.0f, 1.5f);

    auto textArea = getLocalBounds().reduced (10, 4).withTrimmedRight (215);
    g.setColour (juce::Colour (0xff4db8ff));
    g.setFont (juce::Font (juce::Font::getDefaultMonospacedFontName(), 12.5f, juce::Font::bold));
    g.drawText (line1, textArea.removeFromTop (20), juce::Justification::centredLeft);

    g.setColour (juce::Colour (0xff9ad8ff));
    g.setFont (juce::Font (juce::Font::getDefaultMonospacedFontName(), 11.0f, juce::Font::plain));
    g.drawText (line2, textArea.removeFromBottom (18), juce::Justification::centredLeft);
}

void BlueLcdDisplay::resized()
{
    auto rightZone = getLocalBounds().reduced (6, 12).removeFromRight (205);
    saveBtn.setBounds (rightZone.removeFromRight (46));
    rightZone.removeFromRight (4);
    presetBox.setBounds (rightZone);
}

// =============================================================================
// BigModuleButton (ЛКМ = ВКЛ/ВЫКЛ, ПКМ = ОТКРЫТЬ ИНТЕРФЕЙС)
// =============================================================================
void BigModuleButton::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (isSelected ? juce::Colour (0xff252934) : juce::Colour (0xff181a20));
    g.fillRoundedRectangle (b, 8.0f);

    g.setColour (isSelected ? accent : juce::Colour (0xff323746));
    g.drawRoundedRectangle (b, 8.0f, isSelected ? 2.0f : 1.0f);

    auto ledArea = juce::Rectangle<float> (b.getX() + 10.0f, b.getCentreY() - 5.0f, 10.0f, 10.0f);
    g.setColour (isModuleOn ? accent : juce::Colour (0xff3a3f4d));
    g.fillEllipse (ledArea);

    g.setColour (isModuleOn ? juce::Colours::white : juce::Colour (0xff8890a4));
    g.setFont (juce::Font (12.0f, juce::Font::bold));
    g.drawText (title, getLocalBounds().withTrimmedLeft (25).withTrimmedRight (4), juce::Justification::centredLeft);
}

// =============================================================================
// GraphicEqView (интерактивный график EQ + FFT + Stereo/Mid/Side)
// =============================================================================
GraphicEqView::GraphicEqView (PsychoAcousticModuleAudioProcessor& p) : processor (p)
{
    scopeData.fill (-100.0f);
}

juce::String GraphicEqView::getActivePrefix() const
{
    const int mode = static_cast<int> (processor.apvts.getRawParameterValue ("eq_ms_mode")->load());
    return (mode == 2) ? "eqs_" : "eq_";
}

float GraphicEqView::freqToX (float freq) const
{
    const float norm = std::log (juce::jlimit (20.0f, 20000.0f, freq) / 20.0f) / std::log (1000.0f);
    return norm * static_cast<float> (getWidth());
}

float GraphicEqView::xToFreq (float x) const
{
    const float norm = juce::jlimit (0.0f, 1.0f, x / static_cast<float> (juce::jmax (1, getWidth())));
    return 20.0f * std::pow (1000.0f, norm);
}

float GraphicEqView::gainToY (float gain) const
{
    const float norm = 0.5f - (juce::jlimit (-15.0f, 15.0f, gain) / 30.0f);
    return norm * static_cast<float> (getHeight());
}

float GraphicEqView::yToGain (float y) const
{
    const float norm = y / static_cast<float> (juce::jmax (1, getHeight()));
    return juce::jlimit (-15.0f, 15.0f, (0.5f - norm) * 30.0f);
}

void GraphicEqView::drawNextFrameOfSpectrum()
{
    window.multiplyWithWindowingTable (processor.fftData.data(), PsychoAcousticModuleAudioProcessor::fftSize);
    forwardFFT.performFrequencyOnlyForwardTransform (processor.fftData.data());

    const float mindB = -90.0f;
    const float maxdB = 0.0f;

    for (size_t i = 0; i < scopeData.size(); ++i)
    {
        const float skewedX = 1.0f - std::exp (std::log (1.0f - static_cast<float> (i) / scopeData.size()) * 0.2f);
        const int fftIdx = juce::jlimit (0, PsychoAcousticModuleAudioProcessor::fftSize / 2,
            static_cast<int> (skewedX * (PsychoAcousticModuleAudioProcessor::fftSize * 0.5f)));

        const float level = juce::jmap (
            juce::jlimit (mindB, maxdB, juce::Decibels::gainToDecibels (processor.fftData[static_cast<size_t> (fftIdx)])
                                        - juce::Decibels::gainToDecibels (static_cast<float> (PsychoAcousticModuleAudioProcessor::fftSize))),
            mindB, maxdB, 0.0f, 1.0f);

        scopeData[i] = scopeData[i] * 0.7f + level * 0.3f;
    }
    repaint();
}

void GraphicEqView::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (juce::Colour (0xff0f1216));
    g.fillRoundedRectangle (b, 6.0f);

    g.setColour (juce::Colour (0xff1f262e));
    for (float f : { 50.0f, 100.0f, 250.0f, 500.0f, 1000.0f, 2500.0f, 5000.0f, 10000.0f })
        g.drawVerticalLine (static_cast<int> (freqToX (f)), 0.0f, b.getHeight());
    g.drawHorizontalLine (static_cast<int> (b.getCentreY()), 0.0f, b.getWidth());

    juce::Path fftPath;
    fftPath.startNewSubPath (0.0f, b.getHeight());
    for (size_t i = 0; i < scopeData.size(); ++i)
    {
        const float x = (static_cast<float> (i) / static_cast<float> (scopeData.size() - 1)) * b.getWidth();
        const float y = b.getHeight() * (1.0f - scopeData[i]);
        fftPath.lineTo (x, y);
    }
    fftPath.lineTo (b.getWidth(), b.getHeight());
    fftPath.closeSubPath();
    g.setColour (juce::Colour (0x33a3e635));
    g.fillPath (fftPath);

    const auto p = getActivePrefix();
    const float hpfF = processor.apvts.getRawParameterValue (p + "hpf_freq")->load();
    const float lsF  = processor.apvts.getRawParameterValue (p + "ls_freq")->load();
    const float lsG  = processor.apvts.getRawParameterValue (p + "ls_gain")->load();
    const float lmF  = processor.apvts.getRawParameterValue (p + "lm_freq")->load();
    const float lmG  = processor.apvts.getRawParameterValue (p + "lm_gain")->load();
    const float lmQ  = processor.apvts.getRawParameterValue (p + "lm_q")->load();
    const float hmF  = processor.apvts.getRawParameterValue (p + "hm_freq")->load();
    const float hmG  = processor.apvts.getRawParameterValue (p + "hm_gain")->load();
    const float hmQ  = processor.apvts.getRawParameterValue (p + "hm_q")->load();
    const float hsF  = processor.apvts.getRawParameterValue (p + "hs_freq")->load();
    const float hsG  = processor.apvts.getRawParameterValue (p + "hs_gain")->load();

    juce::Path eqCurve;
    for (int x = 0; x < getWidth(); x += 2)
    {
        const float f = xToFreq (static_cast<float> (x));
        float totalDb = 0.0f;

        if (f < hpfF)
            totalDb -= 12.0f * std::log2 (hpfF / juce::jmax (15.0f, f));

        totalDb += lsG / (1.0f + std::pow (f / lsF, 2.0f));
        const float dLm = std::log2 (f / lmF) * lmQ;
        totalDb += lmG * std::exp (-dLm * dLm * 2.0f);
        const float dHm = std::log2 (f / hmF) * hmQ;
        totalDb += hmG * std::exp (-dHm * dHm * 2.0f);
        totalDb += hsG / (1.0f + std::pow (hsF / f, 2.0f));

        const float y = gainToY (totalDb);
        if (x == 0) eqCurve.startNewSubPath (static_cast<float> (x), y);
        else        eqCurve.lineTo (static_cast<float> (x), y);
    }

    g.setColour (juce::Colour (0xffbef264));
    g.strokePath (eqCurve, juce::PathStrokeType (2.0f));

    const std::array<juce::Point<float>, 5> nodes {{
        { freqToX (hpfF), gainToY (0.0f) },
        { freqToX (lsF),  gainToY (lsG) },
        { freqToX (lmF),  gainToY (lmG) },
        { freqToX (hmF),  gainToY (hmG) },
        { freqToX (hsF),  gainToY (hsG) }
    }};

    for (size_t i = 0; i < nodes.size(); ++i)
    {
        g.setColour (static_cast<int> (i) == draggedBand ? juce::Colours::white : juce::Colour (0xffa3e635));
        g.fillEllipse (nodes[i].x - 5.5f, nodes[i].y - 5.5f, 11.0f, 11.0f);
        g.setColour (juce::Colours::black);
        g.drawEllipse (nodes[i].x - 5.5f, nodes[i].y - 5.5f, 11.0f, 11.0f, 1.5f);
    }

    g.setColour (juce::Colour (0xff323a46));
    g.drawRoundedRectangle (b, 6.0f, 1.0f);
}

void GraphicEqView::mouseDown (const juce::MouseEvent& e)
{
    const auto p = getActivePrefix();
    const std::array<juce::Point<float>, 5> nodes {{
        { freqToX (processor.apvts.getRawParameterValue (p + "hpf_freq")->load()), gainToY (0.0f) },
        { freqToX (processor.apvts.getRawParameterValue (p + "ls_freq")->load()),  gainToY (processor.apvts.getRawParameterValue (p + "ls_gain")->load()) },
        { freqToX (processor.apvts.getRawParameterValue (p + "lm_freq")->load()),  gainToY (processor.apvts.getRawParameterValue (p + "lm_gain")->load()) },
        { freqToX (processor.apvts.getRawParameterValue (p + "hm_freq")->load()),  gainToY (processor.apvts.getRawParameterValue (p + "hm_gain")->load()) },
        { freqToX (processor.apvts.getRawParameterValue (p + "hs_freq")->load()),  gainToY (processor.apvts.getRawParameterValue (p + "hs_gain")->load()) }
    }};

    draggedBand = -1;
    float bestDist = 18.0f;
    for (int i = 0; i < 5; ++i)
    {
Используйте код с осторожностью.
const float d = nodes[static_cast<size_t> (i)].getDistanceFrom (e.position);
if (d < bestDist)
{
bestDist = d;
draggedBand = i;
}
}
repaint();
}
void GraphicEqView::mouseDrag (const juce::MouseEvent& e)
{
if (draggedBand < 0) return;
const auto p = getActivePrefix();
const float newFreq = xToFreq (e.position.x);
const float newGain = yToGain (e.position.y);
auto setParam = [this] (const juce::String& id, float val)
{
if (auto* param = processor.apvts.getParameter (id))
param->setValueNotifyingHost (param->convertTo0to1 (val));
};
if (draggedBand == 0)      setParam (p + "hpf_freq", newFreq);
else if (draggedBand == 1) { setParam (p + "ls_freq", newFreq); setParam (p + "ls_gain", newGain); }
else if (draggedBand == 2) { setParam (p + "lm_freq", newFreq); setParam (p + "lm_gain", newGain); }
else if (draggedBand == 3) { setParam (p + "hm_freq", newFreq); setParam (p + "hm_gain", newGain); }
else if (draggedBand == 4) { setParam (p + "hs_freq", newFreq); setParam (p + "hs_gain", newGain); }
repaint();
}
void GraphicEqView::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
const auto p = getActivePrefix();
const float f = xToFreq (e.position.x);
const juce::String qId = (f < 1000.0f) ? (p + "lm_q") : (p + "hm_q");
if (auto* param = processor.apvts.getParameter (qId))
{
const float cur = processor.apvts.getRawParameterValue (qId)->load();
param->setValueNotifyingHost (param->convertTo0to1 (juce::jlimit (0.5f, 8.0f, cur + wheel.deltaY * 1.5f)));
repaint();
}
}
// =============================================================================
// DigitalGrMeter (жёлто-зелёный цифровой индикатор Gain Reduction)
// =============================================================================
void DigitalGrMeter::paint (juce::Graphics& g)
{
auto b = getLocalBounds().toFloat();
g.setColour (juce::Colour (0xff0e1310));
g.fillRoundedRectangle (b, 5.0f);
const float ratio = juce::jlimit (0.0f, 1.0f, grDb / 18.0f);
const float fillW = (b.getWidth() - 4.0f) * ratio;
g.setColour (juce::Colour (0xffa3e635));
g.fillRoundedRectangle (b.getX() + 2.0f, b.getY() + 2.0f, fillW, b.getHeight() - 4.0f, 4.0f);
g.setColour (juce::Colours::white);
g.setFont (juce::Font (juce::Font::getDefaultMonospacedFontName(), 11.5f, juce::Font::bold));
g.drawText ("GR: -" + juce::String (grDb, 1) + " dB", getLocalBounds(), juce::Justification::centred);
}
// =============================================================================
// PsychoAcousticModuleAudioProcessorEditor
// =============================================================================
PsychoAcousticModuleAudioProcessorEditor::PsychoAcousticModuleAudioProcessorEditor (PsychoAcousticModuleAudioProcessor& p)
: AudioProcessorEditor (&p), audioProcessor (p), graphicEqView (p)
{
audioProcessor.editorIsOpen.store (true);
// 4 большие кнопки модулей (ЛКМ = вкл/выкл, ПКМ = открыть интерфейс)
const std::array<juce::String, 4> modTitles { "1. MIC / PRE", "2. GUITAR RIG", "3. MODULATION", "4. SPACE & CUT" };
const std::array<juce::Colour, 4> modColors {
juce::Colour (0xffbef264), juce::Colour (0xffff4757),
juce::Colour (0xff2ed573), juce::Colour (0xff1e90ff)
};
for (int i = 0; i < 4; ++i)
{
bigButtons[static_cast<size_t> (i)] = std::make_unique (i, modTitles[static_cast<size_t> (i)], modColors[static_cast<size_t> (i)]);
auto* btn = bigButtons[static_cast<size_t> (i)].get();
btn->onLeftClick = [this, i]
{
const juce::String paramId = "mod" + juce::String (i + 1) + "_active";
if (auto* param = audioProcessor.apvts.getParameter (paramId))
{
const bool cur = audioProcessor.apvts.getRawParameterValue (paramId)->load() > 0.5f;
param->setValueNotifyingHost (cur ? 0.0f : 1.0f);
}
updateLcdAndStates();
};
btn->onRightClick = [this, i]
{
selectedModule = i;
module1Panel.setVisible (selectedModule == 0);
placeholderLabel.setVisible (selectedModule != 0);
placeholderLabel.setText ("MODULE " + juce::String (i + 1) + " — READY FOR STAGE " + juce::String (i + 1), juce::dontSendNotification);
updateLcdAndStates();
};
addAndMakeVisible (btn);
}
// Синее LCD-табло + пресеты
addAndMakeVisible (lcdDisplay);
refreshPresetDropdown();
lcdDisplay.presetBox.onChange = [this]
{
const int idx = lcdDisplay.presetBox.getSelectedItemIndex();
if (idx >= 0)
{
audioProcessor.loadPresetByIndex (idx);
graphicEqView.repaint();
updateLcdAndStates();
}
};
lcdDisplay.saveBtn.onClick = [this] { openSavePresetDialog(); };
addAndMakeVisible (module1Panel);
addChildComponent (placeholderLabel);
placeholderLabel.setJustificationType (juce::Justification::centred);
placeholderLabel.setColour (juce::Label::textColourId, juce::Colour (0xff8b92a5));
// Кнопки питания 4 суб-блоков
auto setupPowerBtn = [this] (juce::TextButton& b, const juce::String& paramId, std::unique_ptr& att)
{
b.setClickingTogglesState (true);
b.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xffa3e635));
b.setColour (juce::TextButton::textColourOnId, juce::Colours::black);
b.onClick = [this] { updateLcdAndStates(); };
module1Panel.addAndMakeVisible (b);
att = std::make_unique (audioProcessor.apvts, paramId, b);
};
setupPowerBtn (prePowerBtn,  "pre_on",  prePowerAtt);
setupPowerBtn (micPowerBtn,  "mic_on",  micPowerAtt);
setupPowerBtn (eqPowerBtn,   "eq_on",   eqPowerAtt);
setupPowerBtn (compPowerBtn, "comp_on", compPowerAtt);
// 1.1 Preamp кнопки и слайдеры
const std::array<juce::String, 4> preNames { "Clean", "Neve 1073", "API 512c", "Avalon 737" };
for (int i = 0; i < 4; ++i)
{
auto& b = preampModelBtns[static_cast<size_t> (i)];
b.setButtonText (preNames[static_cast<size_t> (i)]);
b.onClick = [this, i]
{
if (auto* param = audioProcessor.apvts.getParameter ("pre_model"))
param->setValueNotifyingHost (param->convertTo0to1 (static_cast (i)));
updateLcdAndStates();
};
module1Panel.addAndMakeVisible (b);
}
autoGainBtn.setClickingTogglesState (true);
autoGainBtn.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xffbef264));
autoGainBtn.setColour (juce::TextButton::textColourOnId, juce::Colours::black);
module1Panel.addAndMakeVisible (autoGainBtn);
autoGainAtt = std::make_unique (audioProcessor.apvts, "pre_autogain", autoGainBtn);
auto setupKnob = [this] (juce::Slider& s, juce::Label& l, const juce::String& text, const juce::String& id, std::unique_ptr& att)
{
s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 58, 16);
s.setColour (juce::Slider::rotarySliderFillColourId, juce::Colour (0xffa3e635));
s.setColour (juce::Slider::thumbColourId, juce::Colour (0xffbef264));
module1Panel.addAndMakeVisible (s);
l.setText (text, juce::dontSendNotification);
l.setJustificationType (juce::Justification::centred);
l.setFont (juce::Font (11.0f, juce::Font::bold));
l.setColour (juce::Label::textColourId, juce::Colour (0xff9aa3b8));
module1Panel.addAndMakeVisible (l);
att = std::make_unique (audioProcessor.apvts, id, s);
};
setupKnob (preDriveSlider, preDriveLabel, "DRIVE",  "pre_drive", preDriveAtt);
setupKnob (preOutSlider,   preOutLabel,   "OUTPUT", "pre_out",   preOutAtt);
// 1.2 Mic Emulation + LEARN / FREEZE
micLearnBtn.onClick = [this] { audioProcessor.startMicLearn(); updateLcdAndStates(); };
micResetBtn.onClick = [this] { audioProcessor.resetMicLearn(); updateLcdAndStates(); };
module1Panel.addAndMakeVisible (micLearnBtn);
module1Panel.addAndMakeVisible (micResetBtn);
const std::array<juce::String, 6> micNames { "Shure SM7B", "Neumann U87", "AKG C414", "Sony C-800G", "Telefunken", "Coles 4038" };
for (int i = 0; i < 6; ++i)
{
auto& b = micModelBtns[static_cast<size_t> (i)];
b.setButtonText (micNames[static_cast<size_t> (i)]);
b.onClick = [this, i]
{
if (auto* param = audioProcessor.apvts.getParameter ("mic_model"))
param->setValueNotifyingHost (param->convertTo0to1 (static_cast (i)));
updateLcdAndStates();
};
module1Panel.addAndMakeVisible (b);
}
setupKnob (micMatchSlider, micMatchLabel, "MATCH %",   "mic_match", micMatchAtt);
setupKnob (micProxSlider,  micProxLabel,  "PROXIMITY", "mic_prox",  micProxAtt);
setupKnob (micAirSlider,   micAirLabel,   "AIR",       "mic_air",   micAirAtt);
// 1.3 Graphic EQ + Stereo/Mid/Side
const std::array<juce::String, 3> msNames { "STEREO", "MID", "SIDE" };
for (int i = 0; i < 3; ++i)
{
auto& b = eqMsBtns[static_cast<size_t> (i)];
b.setButtonText (msNames[static_cast<size_t> (i)]);
b.onClick = [this, i]
{
if (auto* param = audioProcessor.apvts.getParameter ("eq_ms_mode"))
param->setValueNotifyingHost (param->convertTo0to1 (static_cast (i)));
graphicEqView.repaint();
updateLcdAndStates();
};
module1Panel.addAndMakeVisible (b);
}
module1Panel.addAndMakeVisible (graphicEqView);
// 1.4 Digital Compressor (жёлто-зелёная подсветка)
module1Panel.addAndMakeVisible (grMeter);
setupKnob (compThreshSlider, compThreshLbl, "THRESH",  "comp_thresh", compThreshAtt);
setupKnob (compRatioSlider,  compRatioLbl,  "RATIO",   "comp_ratio",  compRatioAtt);
setupKnob (compAttackSlider, compAttackLbl, "ATTACK",  "comp_attack", compAttackAtt);
setupKnob (compRelSlider,    compRelLbl,    "RELEASE", "comp_rel",    compRelAtt);
setupKnob (compKneeSlider,   compKneeLbl,   "KNEE",    "comp_knee",   compKneeAtt);
setupKnob (compMakeupSlider, compMakeupLbl, "MAKEUP",  "comp_makeup", compMakeupAtt);
setSize (1120, 500);
updateLcdAndStates();
startTimerHz (24);
}
PsychoAcousticModuleAudioProcessorEditor::~PsychoAcousticModuleAudioProcessorEditor()
{
stopTimer();
audioProcessor.editorIsOpen.store (false);
}
void PsychoAcousticModuleAudioProcessorEditor::refreshPresetDropdown()
{
lcdDisplay.presetBox.clear (juce::dontSendNotification);
const auto list = audioProcessor.getPresetList();
for (int i = 0; i < list.size(); ++i)
lcdDisplay.presetBox.addItem (list[i], i + 1);
const int cur = juce::jlimit (0, juce::jmax (0, list.size() - 1), audioProcessor.getCurrentPresetIndex());
lcdDisplay.presetBox.setSelectedItemIndex (cur, juce::dontSendNotification);
}
void PsychoAcousticModuleAudioProcessorEditor::openSavePresetDialog()
{
auto* aw = new juce::AlertWindow ("Save Preset", "Enter preset name:", juce::MessageBoxIconType::NoIcon);
aw->addTextEditor ("presetName", "My Vocal Chain", "Name:");
aw->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
aw->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
aw->enterModalState (true, juce::ModalCallbackFunction::create ([this, aw] (int result)
{
std::unique_ptrjuce::AlertWindow cleaner (aw);
if (result == 1)
{
const auto name = aw->getTextEditorContents ("presetName");
audioProcessor.saveUserPreset (name);
refreshPresetDropdown();
}
}), true);
}
void PsychoAcousticModuleAudioProcessorEditor::timerCallback()
{
if (selectedModule == 0)
{
if (audioProcessor.nextFFTBlockReady.load())
{
graphicEqView.drawNextFrameOfSpectrum();
audioProcessor.nextFFTBlockReady.store (false);
}
grMeter.setGrDb (audioProcessor.getCompressorGR());
if (audioProcessor.isMicLearning())
{
const int pct = static_cast (audioProcessor.getMicLearnProgress() * 100.0f);
micLearnBtn.setButtonText ("LISTEN " + juce::String (pct) + "%");
}
else if (audioProcessor.isMicFrozen())
{
if (micLearnBtn.getButtonText() != "FROZEN *")
{
micLearnBtn.setButtonText ("FROZEN *");
updateLcdAndStates();
}
}
else
{
if (micLearnBtn.getButtonText() != "LEARN (3s)")
micLearnBtn.setButtonText ("LEARN (3s)");
}
}
}
void PsychoAcousticModuleAudioProcessorEditor::updateLcdAndStates()
{
const std::array<juce::String, 4> modNames { "1. MIC / PRE", "2. GUITAR RIG", "3. MODULATION", "4. SPACE & CUT" };
for (int i = 0; i < 4; ++i)
{
const bool isOn = audioProcessor.apvts.getRawParameterValue ("mod" + juce::String (i + 1) + "_active")->load() > 0.5f;
bigButtons[static_cast<size_t> (i)]->setModuleActive (isOn);
bigButtons[static_cast<size_t> (i)]->setModuleSelected (i == selectedModule);
}
const int preIdx = static_cast (audioProcessor.apvts.getRawParameterValue ("pre_model")->load());
for (int i = 0; i < 4; ++i)
{
preampModelBtns[static_cast<size_t> (i)].setColour (juce::TextButton::buttonColourId,
i == preIdx ? juce::Colour (0xffa3e635) : juce::Colour (0xff232732));
preampModelBtns[static_cast<size_t> (i)].setColour (juce::TextButton::textColourOffId,
i == preIdx ? juce::Colours::black : juce::Colours::white);
}
const int micIdx = static_cast (audioProcessor.apvts.getRawParameterValue ("mic_model")->load());
for (int i = 0; i < 6; ++i)
{
micModelBtns[static_cast<size_t> (i)].setColour (juce::TextButton::buttonColourId,
i == micIdx ? juce::Colour (0xffa3e635) : juce::Colour (0xff232732));
micModelBtns[static_cast<size_t> (i)].setColour (juce::TextButton::textColourOffId,
i == micIdx ? juce::Colours::black : juce::Colours::white);
}
const int msIdx = static_cast (audioProcessor.apvts.getRawParameterValue ("eq_ms_mode")->load());
for (int i = 0; i < 3; ++i)
{
eqMsBtns[static_cast<size_t> (i)].setColour (juce::TextButton::buttonColourId,
i == msIdx ? juce::Colour (0xffbef264) : juce::Colour (0xff232732));
eqMsBtns[static_cast<size_t> (i)].setColour (juce::TextButton::textColourOffId,
i == msIdx ? juce::Colours::black : juce::Colours::white);
}
const bool selActive = audioProcessor.apvts.getRawParameterValue ("mod" + juce::String (selectedModule + 1) + "_active")->load() > 0.5f;
const juce::String line1 = "[" + modNames[static_cast<size_t> (selectedModule)] + "] : " + (selActive ? "ACTIVE" : "BYPASSED");
juce::String line2;
if (selectedModule == 0)
{
const bool pOn = audioProcessor.apvts.getRawParameterValue ("pre_on")->load() > 0.5f;
const bool mOn = audioProcessor.apvts.getRawParameterValue ("mic_on")->load() > 0.5f;
const bool eOn = audioProcessor.apvts.getRawParameterValue ("eq_on")->load() > 0.5f;
const bool cOn = audioProcessor.apvts.getRawParameterValue ("comp_on")->load() > 0.5f;
const juce::String frz = audioProcessor.isMicFrozen() ? " [FRZ]" : "";
line2 = "PRE:" + juce::String (pOn ? "ON" : "OFF")
+ " | MIC:" + juce::String (mOn ? "ON" : "OFF") + frz
+ " | EQ:" + juce::String (eOn ? "ON" : "OFF")
+ " | COMP:" + juce::String (cOn ? "ON" : "OFF");
}
else
{
line2 = "L-CLICK: BYPASS  |  R-CLICK: OPEN UI";
}
lcdDisplay.setStatusText (line1, line2);
repaint();
}
void PsychoAcousticModuleAudioProcessorEditor::paint (juce::Graphics& g)
{
g.fillAll (juce::Colour (0xff121419));
if (selectedModule == 0)
{
auto area = module1Panel.getBounds().toFloat();
const float colW = (area.getWidth() - 30.0f) / 4.0f;
const std::array<juce::String, 4> titles { "1. PREAMP", "2. MIC EMULATION", "3. GRAPHIC EQ + FFT", "4. DIGITAL COMP" };
for (int i = 0; i < 4; ++i)
{
juce::Rectangle card (area.getX() + i * (colW + 10.0f), area.getY(), colW, area.getHeight());
g.setColour (juce::Colour (0xff1b1e26));
g.fillRoundedRectangle (card, 8.0f);
g.setColour (juce::Colour (0xff2e3442));
g.drawRoundedRectangle (card, 8.0f, 1.0f);
g.setColour (juce::Colour (0xffbef264));
g.setFont (juce::Font (12.0f, juce::Font::bold));
g.drawText (titles[static_cast<size_t> (i)], card.reduced (12, 8).removeFromTop (22), juce::Justification::centredLeft);
}
}
}
void PsychoAcousticModuleAudioProcessorEditor::resized()
{
auto topBar = getLocalBounds().reduced (12, 10).removeFromTop (54);
const int btnW = 152;
for (int i = 0; i < 4; ++i)
{
bigButtons[static_cast<size_t> (i)]->setBounds (topBar.removeFromLeft (btnW));
topBar.removeFromLeft (6);
}
lcdDisplay.setBounds (topBar);
auto body = getLocalBounds().reduced (12, 6).withTrimmedTop (64);
module1Panel.setBounds (body);
placeholderLabel.setBounds (body);
const int colW = (body.getWidth() - 30) / 4;
auto getCard = [colW, &body] (int idx)
{
return juce::Rectangle (idx * (colW + 10), 0, colW, body.getHeight()).reduced (10, 8);
};
// Карточка 1: PREAMP
{
auto c = getCard (0);
prePowerBtn.setBounds (c.removeFromTop (22).removeFromRight (44));
c.removeFromTop (10);
auto grid = c.removeFromTop (64);
for (int i = 0; i < 4; ++i)
{
auto cell = juce::Rectangle ((i % 2) * (grid.getWidth() / 2), grid.getY() + (i / 2) * 32, grid.getWidth() / 2, 28).reduced (2);
preampModelBtns[static_cast<size_t> (i)].setBounds (cell);
}
c.removeFromTop (10);
autoGainBtn.setBounds (c.removeFromTop (26));
c.removeFromTop (16);
auto knobs = c.removeFromTop (115);
auto k1 = knobs.removeFromLeft (knobs.getWidth() / 2);
preDriveLabel.setBounds (k1.removeFromTop (16));
preDriveSlider.setBounds (k1);
preOutLabel.setBounds (knobs.removeFromTop (16));
preOutSlider.setBounds (knobs);
}
// Карточка 2: MIC EMULATION
{
auto c = getCard (1);
micPowerBtn.setBounds (c.removeFromTop (22).removeFromRight (44));
c.removeFromTop (8);
auto learnRow = c.removeFromTop (26);
micResetBtn.setBounds (learnRow.removeFromRight (30));
learnRow.removeFromRight (4);
micLearnBtn.setBounds (learnRow);
c.removeFromTop (8);
auto grid = c.removeFromTop (84);
for (int i = 0; i < 6; ++i)
{
auto cell = juce::Rectangle ((i % 2) * (grid.getWidth() / 2), grid.getY() + (i / 2) * 28, grid.getWidth() / 2, 25).reduced (2);
micModelBtns[static_cast<size_t> (i)].setBounds (cell);
}
c.removeFromTop (10);
auto knobs = c.removeFromTop (105);
const int kw = knobs.getWidth() / 3;
auto k1 = knobs.removeFromLeft (kw);
micMatchLabel.setBounds (k1.removeFromTop (15));
micMatchSlider.setBounds (k1);
auto k2 = knobs.removeFromLeft (kw);
micProxLabel.setBounds (k2.removeFromTop (15));
micProxSlider.setBounds (k2);
micAirLabel.setBounds (knobs.removeFromTop (15));
micAirSlider.setBounds (knobs);
}
// Карточка 3: GRAPHIC EQ + FFT + M/S
{
auto c = getCard (2);
eqPowerBtn.setBounds (c.removeFromTop (22).removeFromRight (44));
c.removeFromTop (8);
auto msRow = c.removeFromTop (24);
const int mw = msRow.getWidth() / 3;
for (int i = 0; i < 3; ++i)
eqMsBtns[static_cast<size_t> (i)].setBounds (msRow.removeFromLeft (mw).reduced (2, 0));
c.removeFromTop (8);
graphicEqView.setBounds (c);
}
// Карточка 4: DIGITAL COMPRESSOR
{
auto c = getCard (3);
compPowerBtn.setBounds (c.removeFromTop (22).removeFromRight (44));
c.removeFromTop (8);
grMeter.setBounds (c.removeFromTop (24));
c.removeFromTop (12);
auto row1 = c.removeFromTop (105);
const int w1 = row1.getWidth() / 3;
auto c1 = row1.removeFromLeft (w1); compThreshLbl.setBounds (c1.removeFromTop (15)); compThreshSlider.setBounds (c1);
auto c2 = row1.removeFromLeft (w1); compRatioLbl.setBounds  (c2.removeFromTop (15)); compRatioSlider.setBounds  (c2);
compAttackLbl.setBounds (row1.removeFromTop (15)); compAttackSlider.setBounds (row1);
c.removeFromTop (10);
auto row2 = c.removeFromTop (105);
auto c4 = row2.removeFromLeft (w1); compRelLbl.setBounds    (c4.removeFromTop (15)); compRelSlider.setBounds    (c4);
auto c5 = row2.removeFromLeft (w1); compKneeLbl.setBounds   (c5.removeFromTop (15)); compKneeSlider.setBounds   (c5);
compMakeupLbl.setBounds (row2.removeFromTop (15)); compMakeupSlider.setBounds (row2);
}
}



