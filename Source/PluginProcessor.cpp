#include "PluginProcessor.h"
#include "PluginEditor.h"

PsychoAcousticModuleAudioProcessor::PsychoAcousticModuleAudioProcessor()
    : AudioProcessor (BusesProperties()
                      .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                      .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMETERS", createParameterLayout())
{
}

PsychoAcousticModuleAudioProcessor::~PsychoAcousticModuleAudioProcessor() = default;

juce::AudioProcessorValueTreeState::ParameterLayout PsychoAcousticModuleAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back (std::make_unique<juce::AudioParameterFloat> ("inputGain", "Input Gain", -24.0f, 24.0f, 0.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("voxSize", "VOX Size", 0.0f, 100.0f, 35.0f));
    params.push_back (std::make_unique<juce::AudioParameterBool>  ("autoGain", "Auto Gain", false));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("outputGain", "Output Gain", -24.0f, 24.0f, 0.0f));

    params.push_back (std::make_unique<juce::AudioParameterBool> ("slot1Active", "Slot 1 MIC", false));
    params.push_back (std::make_unique<juce::AudioParameterBool> ("slot2Active", "Slot 2 GTR", false));
    params.push_back (std::make_unique<juce::AudioParameterBool> ("slot3Active", "Slot 3 MOD", false));
    params.push_back (std::make_unique<juce::AudioParameterBool> ("slot4Active", "Slot 4 REV", false));

    return { params.begin(), params.end() };
}

void PsychoAcousticModuleAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;
    juce::dsp::ProcessSpec spec { sampleRate, static_cast<juce::uint32> (samplesPerBlock), 2 };

    sideHpf.coefficients = juce::dsp::IIR::Coefficients<float>::makeHighPass (sampleRate, 135.0f, 0.707f);
    sideHpf.reset();

    allPassL1.coefficients = juce::dsp::IIR::Coefficients<float>::makeAllPass (sampleRate, 680.0f, 0.8f);
    allPassL2.coefficients = juce::dsp::IIR::Coefficients<float>::makeAllPass (sampleRate, 2400.0f, 0.8f);
    allPassR1.coefficients = juce::dsp::IIR::Coefficients<float>::makeAllPass (sampleRate, 920.0f, 0.8f);
    allPassR2.coefficients = juce::dsp::IIR::Coefficients<float>::makeAllPass (sampleRate, 3100.0f, 0.8f);

    allPassL1.reset(); allPassL2.reset();
    allPassR1.reset(); allPassR2.reset();

    glueCompressor.prepare (spec);
    glueCompressor.setAttack (18.0f);
    glueCompressor.setRelease (140.0f);

    presenceEqL.reset(); presenceEqR.reset();
    airEqL.reset(); airEqR.reset();
}

void PsychoAcousticModuleAudioProcessor::releaseResources() {}

bool PsychoAcousticModuleAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;
    return layouts.getMainInputChannelSet() == juce::AudioChannelSet::stereo()
        || layouts.getMainInputChannelSet() == juce::AudioChannelSet::mono();
}

void PsychoAcousticModuleAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    if (numSamples == 0) return;

    const float inGainDb  = apvts.getRawParameterValue ("inputGain")->load();
    const float voxPct    = apvts.getRawParameterValue ("voxSize")->load() / 100.0f;
    const bool  autoOn    = apvts.getRawParameterValue ("autoGain")->load() > 0.5f;
    const float outGainDb = apvts.getRawParameterValue ("outputGain")->load();

    const float inLinear  = juce::Decibels::decibelsToGain (inGainDb);
    const float outLinear = juce::Decibels::decibelsToGain (outGainDb);

    buffer.applyGain (inLinear);

    float sumSqIn = 0.0f;
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
    {
        auto* ptr = buffer.getReadPointer (ch);
        for (int i = 0; i < numSamples; ++i)
            sumSqIn += ptr[i] * ptr[i];
    }
    float rmsIn = std::sqrt (sumSqIn / (numSamples * juce::jmax (1, buffer.getNumChannels())));
    inputLevelDb.store (juce::Decibels::gainToDecibels (rmsIn, -60.0f));

    glueCompressor.setThreshold (-6.0f - voxPct * 14.0f);
    glueCompressor.setRatio (1.0f + voxPct * 2.5f);

    auto presCoeffs = juce::dsp::IIR::Coefficients<float>::makePeakFilter (
        currentSampleRate, 2800.0f, 0.9f, juce::Decibels::decibelsToGain (voxPct * 3.2f));
    auto airCoeffs = juce::dsp::IIR::Coefficients<float>::makeHighShelf (
        currentSampleRate, 10500.0f, 0.707f, juce::Decibels::decibelsToGain (voxPct * 4.0f));

    *presenceEqL.coefficients = *presCoeffs;
    *presenceEqR.coefficients = *presCoeffs;
    *airEqL.coefficients      = *airCoeffs;
    *airEqR.coefficients      = *airCoeffs;

    auto* left  = buffer.getWritePointer (0);
    auto* right = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : left;

    const float widthBoost = 1.0f + voxPct * 0.85f;
    const float synthAmt   = voxPct * 0.28f;

    for (int i = 0; i < numSamples; ++i)
    {
        float l = left[i];
        float r = right[i];

        float mid  = 0.5f * (l + r);
        float side = 0.5f * (l - r);

        float filteredSide = sideHpf.processSample (side);
        float lowSide      = side - filteredSide;

        float diffL = allPassL2.processSample (allPassL1.processSample (mid));
        float diffR = allPassR2.processSample (allPassR1.processSample (mid));
        float pseudoSide = sideHpf.processSample (0.5f * (diffL - diffR));

        float newSide = lowSide + (filteredSide * widthBoost) + (pseudoSide * synthAmt);

        l = mid + newSide;
        r = mid - newSide;

        l = airEqL.processSample (presenceEqL.processSample (l));
        r = airEqR.processSample (presenceEqR.processSample (r));

        left[i]  = l;
        right[i] = r;
    }

    juce::dsp::AudioBlock<float> block (buffer);
    juce::dsp::ProcessContextReplacing<float> context (block);
    glueCompressor.process (context);

    float sumSqOut = 0.0f;
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
    {
        auto* ptr = buffer.getReadPointer (ch);
        for (int i = 0; i < numSamples; ++i)
            sumSqOut += ptr[i] * ptr[i];
    }
    float rmsOut = std::sqrt (sumSqOut / (numSamples * juce::jmax (1, buffer.getNumChannels())));

    envInRms  = 0.92f * envInRms  + 0.08f * juce::jmax (rmsIn, 1e-5f);
    envOutRms = 0.92f * envOutRms + 0.08f * juce::jmax (rmsOut, 1e-5f);

    float targetComp = autoOn ? juce::jlimit (0.25f, 4.0f, envInRms / envOutRms) : 1.0f;
    smoothedAutoGain = 0.90f * smoothedAutoGain + 0.10f * targetComp;

    buffer.applyGain (smoothedAutoGain * outLinear);

    float finalSq = 0.0f;
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
    {
        auto* ptr = buffer.getReadPointer (ch);
        for (int i = 0; i < numSamples; ++i)
            finalSq += ptr[i] * ptr[i];
    }
    float rmsFinal = std::sqrt (finalSq / (numSamples * juce::jmax (1, buffer.getNumChannels())));
    outputLevelDb.store (juce::Decibels::gainToDecibels (rmsFinal, -60.0f));
}

juce::AudioProcessorEditor* PsychoAcousticModuleAudioProcessor::createEditor()
{
    return new PsychoAcousticModuleAudioProcessorEditor (*this);
}

void PsychoAcousticModuleAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void PsychoAcousticModuleAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState (getXmlFromBinary (data, sizeInBytes));
    if (xmlState != nullptr && xmlState->hasTagName (apvts.state.getType()))
        apvts.replaceState (juce::ValueTree::fromXml (*xmlState));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PsychoAcousticModuleAudioProcessor();
}
