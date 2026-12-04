#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>

class PsychoAcousticModuleAudioProcessor : public juce::AudioProcessor
{
public:
    PsychoAcousticModuleAudioProcessor();
    ~PsychoAcousticModuleAudioProcessor() override = default;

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
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    juce::AudioProcessorValueTreeState apvts;

    // --- Менеджер пресетов для синего LCD-табло ---
    juce::StringArray getPresetList() const;
    void loadPresetByIndex (int index);
    void saveUserPreset (const juce::String& presetName);
    int getCurrentPresetIndex() const noexcept { return currentPresetIndex; }

    // --- Auto-DeEQ (LEARN / FREEZE) API ---
    void startMicLearn();
    void resetMicLearn();
    bool isMicLearning() const noexcept { return micLearnState.load() == 1; }
    bool isMicFrozen() const noexcept   { return micLearnState.load() == 2; }
    float getMicLearnProgress() const noexcept { return micLearnProgress.load(); }

    // --- Индикаторы для UI (GR и FFT) ---
    float getCompressorGR() const noexcept { return currentGRdB.load(); }

    static constexpr int fftOrder = 9; // 512 точек (сверхлёгкий для i5)
    static constexpr int fftSize  = 1 << fftOrder;
    std::atomic<bool> editorIsOpen { false };
    std::atomic<bool> nextFFTBlockReady { false };
    std::array<float, fftSize * 2> fftData {};

private:
    double currentSampleRate = 44100.0;
    int currentPresetIndex = 0;
    juce::File getPresetsFolder() const;

    // 1. Preamp фильтры
    using IIRFilter = juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>, juce::dsp::IIR::Coefficients<float>>;
    IIRFilter preampLowFilter, preampHighFilter;

    // 2. Auto-DeEQ (6 полос калибровки + 6 измерительных полосовых фильтров)
    static constexpr int numCalibBands = 6;
    static constexpr std::array<float, numCalibBands> calibFreqs { 120.0f, 300.0f, 800.0f, 2500.0f, 5000.0f, 10000.0f };
    std::array<IIRFilter, numCalibBands> deEqFilters;
    std::array<IIRFilter, numCalibBands> probeFilters;
    std::array<double, numCalibBands> probeEnergySum {};
    std::array<float, numCalibBands> frozenCorrectionDb {};
    std::atomic<int> micLearnState { 0 }; // 0 = Off, 1 = Learning, 2 = Frozen
    std::atomic<float> micLearnProgress { 0.0f };
    int learnSamplesCollected = 0;
    int learnSamplesTarget = 132300;
    void updateDeEqFilters (float matchAmount);

    // 3. Target Mic Emulation фильтры (3 полосы + Proximity + Air)
    IIRFilter micBand1, micBand2, micBand3;
    IIRFilter micProximityFilter, micAirFilter;
    void updateMicTargetFilters (int modelIdx, float proxPct, float airPct);

    // 4. Graphic EQ (независимые цепочки для Stereo/Mid и Side)
    struct EqChannelChain
    {
        IIRFilter hpf, lowShelf, lowMid, highMid, highShelf;
    };
    EqChannelChain eqChainMain, eqChainSide;
    void updateEqChain (EqChannelChain& chain, const juce::String& prefix);

    // 5. Digital Compressor
    juce::dsp::Compressor<float> compressor;
    std::atomic<float> currentGRdB { 0.0f };

    // FIFO для FFT-анализатора (работает только когда открыто окно UI)
    std::array<float, fftSize> fifo {};
    int fifoIndex = 0;
    void pushNextSampleIntoFifo (float sample) noexcept;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PsychoAcousticModuleAudioProcessor)
};
