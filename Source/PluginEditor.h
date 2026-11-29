#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"

// Кастомный LookAndFeel в стиле 6-й версии с золотыми рамками (#c59b3c)
class PsychoGoldLookAndFeel : public juce::LookAndFeel_V4
{
public:
    PsychoGoldLookAndFeel();

    // Главная ручка SIZE: треугольник слоновой кости на круглом основании,
    // черная насечка на клюве, симметричный вылет хвоста и клюва за круг
    void drawSizeTriangleKnob (juce::Graphics& g, int x, int y, int width, int height,
                               float sliderPosProportional, float rotaryStartAngle, float rotaryEndAngle);

    // Обычные винтажные ручки INPUT / OUTPUT в золотой рамке
    void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                           float sliderPosProportional, float rotaryStartAngle, float rotaryEndAngle,
                           juce::Slider& slider) override;
};

// Стрелочный зеленый VU-метр в золотой рамке
class VintageVuMeter : public juce::Component
{
public:
    VintageVuMeter (const juce::String& subtitleText);
    void setLevelDb (float newDb);
    void paint (juce::Graphics& g) override;

private:
    juce::String subtitle;
    float currentDb = -20.0f;
};

// Всплывающее окно на 3 сторонних плагина для выбранной кнопки (MIC / GTR / MOD / REV)
class SectionSlotsOverlay : public juce::Component
{
public:
    SectionSlotsOverlay (PsychoAcousticRackProcessor& proc, int secIndex,
                         const juce::String& secTitle, std::function<void()> onStateChanged);

    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    PsychoAcousticRackProcessor& processor;
    int sectionIndex;
    juce::String title;
    std::function<void()> onChangeCallback;

    struct SlotRow
    {
        juce::Label slotBadge;
        juce::TextButton selectPluginBtn;
        juce::TextButton openGuiBtn { "UI" };
        juce::TextButton bypassBtn  { "BYPASS" };
        juce::TextButton deleteBtn  { "DEL" };
    };

    SlotRow rows[3];
    juce::TextButton scanBtn  { "SCAN AU / VST" };
    juce::TextButton closeBtn { "CLOSE [X]" };

    std::vector<std::unique_ptr<juce::DocumentWindow>> openPluginWindows;

    void refreshRows();
    void showPluginChooserMenu (int slotIndex);
    void openPluginNativeWindow (int slotIndex);
};

// Главный редактор плагина (1120 x 500, 3U Rack)
class PsychoAcousticRackEditor : public juce::AudioProcessorEditor,
                                 private juce::Timer
{
public:
    PsychoAcousticRackEditor (PsychoAcousticRackProcessor&);
    ~PsychoAcousticRackEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent& e) override;

private:
    PsychoAcousticRackProcessor& audioProcessor;
    PsychoGoldLookAndFeel goldLnf;

    // 4 кнопки секций (левый клик = Bypass секции, правый клик = окно на 3 плагина)
    class SectionButton : public juce::Component
    {
    public:
        SectionButton (const juce::String& name, bool alignRightSide,
                       std::function<void()> onLeft, std::function<void()> onRight);
        void paint (juce::Graphics& g) override;
        void mouseDown (const juce::MouseEvent& e) override;

        bool isActive = true;
        int activePluginsCount = 0;

    private:
        juce::String sectionName;
        bool alignRight;
        std::function<void()> leftClickCb;
        std::function<void()> rightClickCb;
    };

    std::unique_ptr<SectionButton> sectionBtns[4];
    juce::Rectangle<int> lcdCellBounds[4];

    // Панель пресетов внутри синего табло
    juce::ComboBox presetBox;
    juce::TextButton prevPresetBtn { "< PREV" };
    juce::TextButton nextPresetBtn { "NEXT >" };
    juce::TextButton savePresetBtn { "SAVE PRESET..." };

    // Главная ручка SIZE
    class SizeKnobSlider : public juce::Slider
    {
    public:
        SizeKnobSlider (PsychoGoldLookAndFeel& lnf) : customLnf (lnf)
        {
            setSliderStyle (juce::Slider::RotaryVerticalDrag);
            setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        }
        void paint (juce::Graphics& g) override
        {
            const float norm = (float) valueToProportionOfLength (getValue());
            customLnf.drawSizeTriangleKnob (g, 0, 0, getWidth(), getHeight(), norm,
                                            juce::MathConstants<float>::pi * 1.25f,
                                            juce::MathConstants<float>::pi * 2.75f);
        }
    private:
        PsychoGoldLookAndFeel& customLnf;
    };

    SizeKnobSlider sizeKnob { goldLnf };
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> sizeAttachment;

    // Нижняя секция: INPUT / VU IN / AUTO-GAIN / VU OUT / OUTPUT
    juce::Slider inputKnob, outputKnob;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> inAttachment, outAttachment;

    VintageVuMeter vuIn  { "INPUT LEVEL" };
    VintageVuMeter vuOut { "OUTPUT LEVEL" };

    juce::ToggleButton autoGainBtn { "Auto-Gain" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> autoGainAttachment;

    std::unique_ptr<SectionSlotsOverlay> activeOverlay;

    void openSectionOverlay (int sectionIndex);
    void refreshPresetList();
    void promptSavePreset();
    void timerCallback() override;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PsychoAcousticRackEditor)
};
