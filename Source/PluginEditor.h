#pragma once
#include <JuceHeader.h>

class PsychoAcousticRackProcessor : public juce::AudioProcessor
{
public:
    PsychoAcousticRackProcessor();
    ~PsychoAcousticRackProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.5; }

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int index, const juce::String& newName) override;

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // --- 4 СЕКЦИИ x 3 СТОРОННИХ ПЛАГИНА = 12 ПЛАГИНОВ ---
    static constexpr int numSections = 4;      // 0: MIC, 1: GTR, 2: MOD, 3: REV
    static constexpr int pluginsPerSection = 3; // 3 слота на кнопку

    struct HostedSlot
    {
        std::unique_ptr<juce::AudioPluginInstance> instance;
        juce::PluginDescription description;
        bool bypassed = false;
        bool hasPlugin = false;
    };

    HostedSlot rack[numSections][pluginsPerSection];
    bool sectionActive[numSections] = { true, true, true, true };

    juce::AudioPluginFormatManager formatManager;
    juce::KnownPluginList knownPluginList;

    // Управление плагинами (потокобезопасное через CriticalSection)
    juce::CriticalSection pluginLock;
    bool loadThirdPartyPlugin (int section, int slot, const juce::PluginDescription& desc);
    void removeThirdPartyPlugin (int section, int slot);
    void setPluginBypassed (int section, int slot, bool shouldBypass);
    void setSectionActive (int section, bool shouldBeActive);
    void scanSystemPluginsAsync (std::function<void()> onFinished);

    // --- ПАРАМЕТРЫ ПРИБОРА ---
    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    // --- УРОВНИ ДЛЯ СТРЕЛОЧНЫХ VU-МЕТРОВ ---
    std::atomic<float> vuInputLevelDb  { -20.0f };
    std::atomic<float> vuOutputLevelDb { -20.0f };

    // --- ПРЕСЕТЫ ---
    struct RackPreset
    {
        juce::String name;
        juce::XmlElement stateXml { "PRESET" };
    };
    juce::Array<RackPreset> userPresets;
    int currentPresetIndex = 0;
    void saveCurrentAsPreset (const juce::String& presetName);
    void loadPresetByIndex (int index);
    juce::File getPresetsDirectory() const;
    void reloadPresetsFromDisk();

private:
    double currentSampleRate = 44100.0;
    int currentBlockSize = 512;

    // DSP ручки SIZE (Ближе / Дальше в миксе)
    juce::dsp::IIR::Filter<float> distHighShelfL, distHighShelfR;
    juce::dsp::IIR::Filter<float> distLowPassL, distLowPassR;
    float optoEnvelope = 0.0f;

    // Короткие ранние отражения для глубины при отдалении (SIZE < 50%)
    juce::AudioBuffer<float> earlyRefBuffer;
    int earlyRefWritePos = 0;

    // Auto-Gain детекторы
    float autoGainInEnv = 0.001f;
    float autoGainOutEnv = 0.001f;
    float currentAutoGainLin = 1.0f;

    void updateSizeFilters (float sizePercent);
    juce::XmlElement createFullStateXml() const;
    void restoreFullStateFromXml (const juce::XmlElement& xml);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PsychoAcousticRackProcessor)
};
