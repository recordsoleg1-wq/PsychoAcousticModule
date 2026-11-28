#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

class PsychoAcousticModuleAudioProcessor : public juce::AudioProcessor
{
public:
    PsychoAcousticModuleAudioProcessor();
    ~PsychoAcousticModuleAudioProcessor() override;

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

    juce::AudioProcessorValueTreeState apvts;

    std::atomic<float> inputLevelDb { -60.0f };
    std::atomic<float> outputLevelDb { -60.0f };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    juce::dsp::IIR::Filter<float> sideHpf;
    juce::dsp::IIR::Filter<float> allPassL1, allPassL2;
    juce::dsp::IIR::Filter<float> allPassR1, allPassR2;

    juce::dsp::IIR::Filter<float> presenceEqL, presenceEqR;
    juce::dsp::IIR::Filter<float> airEqL, airEqR;

    juce::dsp::Compressor<float> glueCompressor;

    float envInRms = 0.0001f;
    float envOutRms = 0.0001f;
    float smoothedAutoGain = 1.0f;

    double currentSampleRate = 44100.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PsychoAcousticModuleAudioProcessor)
};
