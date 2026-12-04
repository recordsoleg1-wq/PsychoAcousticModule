#pragma once

#include "PluginProcessor.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>

// Статическое синее LCD-табло со встроенным выпадающим меню пресетов и кнопкой SAVE
class BlueLcdDisplay : public juce::Component
{
public:
    BlueLcdDisplay();
    void setStatusText (const juce::String& topLine, const juce::String& bottomLine)
    {
        line1 = topLine;
        line2 = bottomLine;
        repaint();
    }

    juce::ComboBox presetBox;
    juce::TextButton saveBtn { "SAVE" };

    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    juce::String line1 { "[1. MIC / PRE] : ACTIVE" };
    juce::String line2 { "PRE: ON | MIC: ON | EQ: ON | COMP: ON" };
};

// Большая кнопка модуля (ЛКМ = Вкл/Выкл модуля, ПКМ = Открыть окно модуля)
class BigModuleButton : public juce::Component
{
public:
    BigModuleButton (int idx, const juce::String& labelText, juce::Colour accentCol)
        : index (idx), title (labelText), accent (accentCol) {}

    std::function<void()> onLeftClick;
    std::function<void()> onRightClick;

    void setModuleActive (bool active) { isModuleOn = active; repaint(); }
    void setModuleSelected (bool sel)  { isSelected = sel; repaint(); }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu() || e.mods.isRightButtonDown())
        {
            if (onRightClick) onRightClick();
        }
        else
        {
            if (onLeftClick) onLeftClick();
        }
    }

    void paint (juce::Graphics& g) override;

private:
    int index;
    juce::String title;
    juce::Colour accent;
    bool isModuleOn = false;
    bool isSelected = false;
};

// Графический EQ с перетаскиваемыми точками, колесом мыши (Q) и живым FFT
class GraphicEqView : public juce::Component
{
public:
    explicit GraphicEqView (PsychoAcousticModuleAudioProcessor& p);
    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent&) override { draggedBand = -1; }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override;

    void drawNextFrameOfSpectrum();

private:
    PsychoAcousticModuleAudioProcessor& processor;
    juce::dsp::FFT forwardFFT { PsychoAcousticModuleAudioProcessor::fftOrder };
    juce::dsp::WindowingFunction<float> window { PsychoAcousticModuleAudioProcessor::fftSize, juce::dsp::WindowingFunction<float>::hann };
    std::array<float, 256> scopeData {};

    int draggedBand = -1;
    juce::String getActivePrefix() const;
    float freqToX (float freq) const;
    float xToFreq (float x) const;
    float gainToY (float gain) const;
    float yToGain (float y) const;
};

// Цифровой жёлто-зелёный индикатор Gain Reduction компрессора
class DigitalGrMeter : public juce::Component
{
public:
    void setGrDb (float gr) { grDb = gr; repaint(); }
    void paint (juce::Graphics& g) override;

private:
    float grDb = 0.0f;
};

// Главный редактор плагина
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
    void updateLcdAndStates();
    void refreshPresetDropdown();
    void openSavePresetDialog();

    PsychoAcousticModuleAudioProcessor& audioProcessor;
    int selectedModule = 0;

    // Верхняя панель: 4 большие кнопки + синее LCD-табло с пресетами
    std::array<std::unique_ptr<BigModuleButton>, 4> bigButtons;
    BlueLcdDisplay lcdDisplay;

    // Контейнер Кнопки 1 (MIC / PRE) и заглушки для 2, 3, 4
    juce::Component module1Panel;
    juce::Label placeholderLabel;

    // Кнопки питания 4 суб-блоков
    juce::TextButton prePowerBtn  { "ON" }, micPowerBtn { "ON" }, eqPowerBtn { "ON" }, compPowerBtn { "ON" };
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    std::unique_ptr<ButtonAttachment> prePowerAtt, micPowerAtt, eqPowerAtt, compPowerAtt;

    // 1.1 Preamp
    std::array<juce::TextButton, 4> preampModelBtns;
    juce::TextButton autoGainBtn { "AUTO-GAIN" };
    std::unique_ptr<ButtonAttachment> autoGainAtt;
    juce::Slider preDriveSlider, preOutSlider;
    juce::Label preDriveLabel, preOutLabel;
    std::unique_ptr<SliderAttachment> preDriveAtt, preOutAtt;

    // 1.2 Mic Emulation + LEARN / FREEZE
    juce::TextButton micLearnBtn { "LEARN (3s)" }, micResetBtn { "X" };
    std::array<juce::TextButton, 6> micModelBtns;
    juce::Slider micMatchSlider, micProxSlider, micAirSlider;
    juce::Label micMatchLabel, micProxLabel, micAirLabel;
    std::unique_ptr<SliderAttachment> micMatchAtt, micProxAtt, micAirAtt;

    // 1.3 Graphic EQ + M/S
    std::array<juce::TextButton, 3> eqMsBtns;
    GraphicEqView graphicEqView;

    // 1.4 Digital Compressor (жёлто-зелёная подсветка)
    DigitalGrMeter grMeter;
    juce::Slider compThreshSlider, compRatioSlider, compAttackSlider, compRelSlider, compKneeSlider, compMakeupSlider;
    juce::Label compThreshLbl, compRatioLbl, compAttackLbl, compRelLbl, compKneeLbl, compMakeupLbl;
    std::unique_ptr<SliderAttachment> compThreshAtt, compRatioAtt, compAttackAtt, compRelAtt, compKneeAtt, compMakeupAtt;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PsychoAcousticModuleAudioProcessorEditor)
};
