#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>

PsychoAcousticModuleAudioProcessor::PsychoAcousticModuleAudioProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMETERS", createParameterLayout())
{
    frozenCorrectionDb.fill (0.0f);
}

juce::AudioProcessorValueTreeState::ParameterLayout PsychoAcousticModuleAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    // 4 главных байпаса модулей (ЛКМ по 4 большим кнопкам)
    params.push_back (std::make_unique<juce::AudioParameterBool> ("mod1_active", "Module 1 Active", true));
    params.push_back (std::make_unique<juce::AudioParameterBool> ("mod2_active", "Module 2 Active", false));
    params.push_back (std::make_unique<juce::AudioParameterBool> ("mod3_active", "Module 3 Active", false));
    params.push_back (std::make_unique<juce::AudioParameterBool> ("mod4_active", "Module 4 Active", false));

    // Байпасы 4 суб-блоков внутри Модуля 1
    params.push_back (std::make_unique<juce::AudioParameterBool> ("pre_on",  "Preamp On", true));
    params.push_back (std::make_unique<juce::AudioParameterBool> ("mic_on",  "Mic Sim On", true));
    params.push_back (std::make_unique<juce::AudioParameterBool> ("eq_on",   "Graphic EQ On", true));
    params.push_back (std::make_unique<juce::AudioParameterBool> ("comp_on", "Compressor On", true));

    // 1.1 Preamp
    params.push_back (std::make_unique<juce::AudioParameterChoice> ("pre_model", "Preamp Model",
        juce::StringArray { "Clean", "Neve 1073", "API 512c", "Avalon 737" }, 1));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("pre_drive", "Preamp Drive", 0.0f, 36.0f, 12.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("pre_out", "Preamp Output", -12.0f, 12.0f, 0.0f));
    params.push_back (std::make_unique<juce::AudioParameterBool>  ("pre_autogain", "Preamp Auto-Gain", true));

    // 1.2 Mic Emulation
    params.push_back (std::make_unique<juce::AudioParameterChoice> ("mic_model", "Mic Model",
        juce::StringArray { "Shure SM7B", "Neumann U 87 Ai", "AKG C414 XLII", "Sony C-800G", "Telefunken 251", "Coles 4038" }, 1));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("mic_match", "Mic Match %", 0.0f, 100.0f, 100.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("mic_prox",  "Mic Proximity", 0.0f, 100.0f, 25.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("mic_air",   "Mic Air", 0.0f, 100.0f, 35.0f));

    // 1.3 Graphic EQ (Stereo/Mid = "eq_", Side = "eqs_")
    params.push_back (std::make_unique<juce::AudioParameterChoice> ("eq_ms_mode", "EQ Channel Mode",
        juce::StringArray { "STEREO", "MID", "SIDE" }, 0));

    auto addEqParams = [&params] (const juce::String& p)
    {
        params.push_back (std::make_unique<juce::AudioParameterFloat> (p + "hpf_freq", p + "HPF Freq",
            juce::NormalisableRange<float> (20.0f, 400.0f, 1.0f, 0.45f), 60.0f));
        params.push_back (std::make_unique<juce::AudioParameterFloat> (p + "ls_freq",  p + "Low Shelf Freq",
            juce::NormalisableRange<float> (30.0f, 300.0f, 1.0f, 0.5f), 100.0f));
        params.push_back (std::make_unique<juce::AudioParameterFloat> (p + "ls_gain",  p + "Low Shelf Gain", -15.0f, 15.0f, 0.0f));

        params.push_back (std::make_unique<juce::AudioParameterFloat> (p + "lm_freq",  p + "Low-Mid Freq",
            juce::NormalisableRange<float> (150.0f, 1500.0f, 1.0f, 0.5f), 400.0f));
        params.push_back (std::make_unique<juce::AudioParameterFloat> (p + "lm_gain",  p + "Low-Mid Gain", -15.0f, 15.0f, 0.0f));
        params.push_back (std::make_unique<juce::AudioParameterFloat> (p + "lm_q",     p + "Low-Mid Q", 0.5f, 8.0f, 1.4f));

        params.push_back (std::make_unique<juce::AudioParameterFloat> (p + "hm_freq",  p + "High-Mid Freq",
            juce::NormalisableRange<float> (800.0f, 8000.0f, 1.0f, 0.5f), 2800.0f));
        params.push_back (std::make_unique<juce::AudioParameterFloat> (p + "hm_gain",  p + "High-Mid Gain", -15.0f, 15.0f, 0.0f));
        params.push_back (std::make_unique<juce::AudioParameterFloat> (p + "hm_q",     p + "High-Mid Q", 0.5f, 8.0f, 1.4f));

        params.push_back (std::make_unique<juce::AudioParameterFloat> (p + "hs_freq",  p + "High Shelf Freq",
            juce::NormalisableRange<float> (3000.0f, 18000.0f, 1.0f, 0.5f), 9000.0f));
        params.push_back (std::make_unique<juce::AudioParameterFloat> (p + "hs_gain",  p + "High Shelf Gain", -15.0f, 15.0f, 0.0f));
    };

    addEqParams ("eq_");
    addEqParams ("eqs_");

    // 1.4 Digital Compressor
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("comp_thresh", "Comp Threshold", -40.0f, 0.0f, -18.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("comp_ratio",  "Comp Ratio", 1.0f, 20.0f, 4.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("comp_attack", "Comp Attack", 0.5f, 100.0f, 10.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("comp_rel",    "Comp Release", 10.0f, 500.0f, 90.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("comp_knee",   "Comp Knee", 0.0f, 12.0f, 3.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("comp_makeup", "Comp Makeup", 0.0f, 18.0f, 2.0f));

    return { params.begin(), params.end() };
}

// =============================================================================
// Менеджер пресетов для синего LCD-табло
// =============================================================================
juce::File PsychoAcousticModuleAudioProcessor::getPresetsFolder() const
{
    auto dir = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                   .getChildFile ("CustomAudio")
                   .getChildFile ("PsychoAcousticModule")
                   .getChildFile ("Presets");
    if (! dir.exists())
        dir.createDirectory();
    return dir;
}

juce::StringArray PsychoAcousticModuleAudioProcessor::getPresetList() const
{
    juce::StringArray list {
        "01. Init (Studio Flat)",
        "02. Radio Podcast (SM7B + Neve)",
        "03. Pop Lead Vocal (U87 + Avalon)",
        "04. Airy Modern Vocal (C414 + API)"
    };

    auto files = getPresetsFolder().findChildFiles (juce::File::findFiles, false, "*.xml");
    files.sort();
    for (const auto& f : files)
        list.add ("* " + f.getFileNameWithoutExtension());

    return list;
}

void PsychoAcousticModuleAudioProcessor::loadPresetByIndex (int index)
{
    currentPresetIndex = index;
    auto setVal = [this] (const juce::String& id, float rawVal)
    {
        if (auto* p = apvts.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (rawVal));
    };

    if (index < 4)
    {
        // Сброс базовых параметров перед применением заводского пресета
        setVal ("pre_on", 1.0f); setVal ("mic_on", 1.0f); setVal ("eq_on", 1.0f); setVal ("comp_on", 1.0f);
        setVal ("eq_ls_gain", 0.0f); setVal ("eq_lm_gain", 0.0f); setVal ("eq_hm_gain", 0.0f); setVal ("eq_hs_gain", 0.0f);

        if (index == 0) // Init
        {
            setVal ("pre_model", 0.0f); setVal ("pre_drive", 0.0f); setVal ("pre_out", 0.0f);
            setVal ("mic_model", 1.0f); setVal ("mic_prox", 0.0f); setVal ("mic_air", 0.0f);
            setVal ("eq_hpf_freq", 40.0f);
            setVal ("comp_thresh", -14.0f); setVal ("comp_ratio", 2.5f); setVal ("comp_makeup", 0.0f);
        }
        else if (index == 1) // Radio Podcast (SM7B + Neve)
        {
            setVal ("pre_model", 1.0f); setVal ("pre_drive", 18.0f); setVal ("pre_out", 0.0f);
            setVal ("mic_model", 0.0f); setVal ("mic_prox", 55.0f); setVal ("mic_air", 25.0f);
            setVal ("eq_hpf_freq", 75.0f); setVal ("eq_lm_freq", 320.0f); setVal ("eq_lm_gain", -2.5f);
            setVal ("comp_thresh", -20.0f); setVal ("comp_ratio", 4.5f); setVal ("comp_makeup", 3.5f);
        }
        else if (index == 2) // Pop Lead Vocal (U87 + Avalon)
        {
            setVal ("pre_model", 3.0f); setVal ("pre_drive", 14.0f); setVal ("pre_out", 0.0f);
            setVal ("mic_model", 1.0f); setVal ("mic_prox", 20.0f); setVal ("mic_air", 45.0f);
            setVal ("eq_hpf_freq", 85.0f); setVal ("eq_hm_freq", 3200.0f); setVal ("eq_hm_gain", 2.0f); setVal ("eq_hs_gain", 2.5f);
            setVal ("comp_thresh", -18.0f); setVal ("comp_ratio", 4.0f); setVal ("comp_makeup", 3.0f);
        }
        else if (index == 3) // Airy Modern Vocal (C414 + API)
        {
            setVal ("pre_model", 2.0f); setVal ("pre_drive", 16.0f); setVal ("pre_out", 0.0f);
            setVal ("mic_model", 2.0f); setVal ("mic_prox", 15.0f); setVal ("mic_air", 65.0f);
            setVal ("eq_hpf_freq", 95.0f); setVal ("eq_lm_freq", 280.0f); setVal ("eq_lm_gain", -3.0f); setVal ("eq_hs_gain", 3.5f);
            setVal ("comp_thresh", -21.0f); setVal ("comp_ratio", 5.0f); setVal ("comp_makeup", 4.0f);
        }
        return;
    }

    auto files = getPresetsFolder().findChildFiles (juce::File::findFiles, false, "*.xml");
    files.sort();
    const int userIdx = index - 4;
    if (juce::isPositiveAndBelow (userIdx, files.size()))
    {
        if (auto xml = juce::XmlDocument::parse (files[userIdx]))
        {
            if (xml->hasTagName (apvts.state.getType()))
            {
                auto tree = juce::ValueTree::fromXml (*xml);
                apvts.replaceState (tree);
                const int savedLearn = tree.getProperty ("micLearnState", 0);
                for (int i = 0; i < numCalibBands; ++i)
                    frozenCorrectionDb[i] = tree.getProperty ("frozenBand" + juce::String (i), 0.0f);
    if (auto xml = state.createXml())
    {
        auto targetFile = getPresetsFolder().getChildFile (cleanName + ".xml");
        xml->writeTo (targetFile);

        auto allPresets = getPresetList();
        const int foundIdx = allPresets.indexOf ("* " + cleanName);
        if (foundIdx >= 0)
            currentPresetIndex = foundIdx;
    }
}

void PsychoAcousticModuleAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;
    learnSamplesTarget = static_cast<int> (currentSampleRate * 3.0);

    juce::dsp::ProcessSpec spec;
    spec.sampleRate = currentSampleRate;
    spec.maximumBlockSize = static_cast<juce::uint32> (samplesPerBlock);
    spec.numChannels = 2;

    preampLowFilter.prepare (spec);
    preampHighFilter.prepare (spec);

    for (size_t i = 0; i < numCalibBands; ++i)
    {
        deEqFilters[i].prepare (spec);
        probeFilters[i].prepare (spec);
        *probeFilters[i].state = *juce::dsp::IIR::Coefficients<float>::makeBandPass (currentSampleRate, calibFreqs[i], 2.5f);
    }

    micBand1.prepare (spec);
    micBand2.prepare (spec);
    micBand3.prepare (spec);
    micProximityFilter.prepare (spec);
    micAirFilter.prepare (spec);

    auto prepEq = [&spec] (EqChannelChain& c)
    {
        c.hpf.prepare (spec);
        c.lowShelf.prepare (spec);
        c.lowMid.prepare (spec);
        c.highMid.prepare (spec);
        c.highShelf.prepare (spec);
    };
    prepEq (eqChainMain);
    prepEq (eqChainSide);

    compressor.prepare (spec);
    updateDeEqFilters (apvts.getRawParameterValue ("mic_match")->load());
}

void PsychoAcousticModuleAudioProcessor::releaseResources() {}

bool PsychoAcousticModuleAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono()
        && layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;

    return layouts.getMainOutputChannelSet() == layouts.getMainInputChannelSet();
}

void PsychoAcousticModuleAudioProcessor::startMicLearn()
{
    probeEnergySum.fill (1e-12);
    learnSamplesCollected = 0;
    micLearnProgress.store (0.0f);
    micLearnState.store (1);
}

void PsychoAcousticModuleAudioProcessor::resetMicLearn()
{
    micLearnState.store (0);
    micLearnProgress.store (0.0f);
    frozenCorrectionDb.fill (0.0f);
    updateDeEqFilters (0.0f);
}

void PsychoAcousticModuleAudioProcessor::updateDeEqFilters (float matchAmount)
{
    const float scale = juce::jlimit (0.0f, 1.0f, matchAmount / 100.0f);
    for (size_t i = 0; i < numCalibBands; ++i)
    {
        const float gainDb = juce::jlimit (-12.0f, 12.0f, frozenCorrectionDb[i] * scale);
        *deEqFilters[i].state = *juce::dsp::IIR::Coefficients<float>::makePeakFilter (
            currentSampleRate, calibFreqs[i], 1.8f, juce::Decibels::decibelsToGain (gainDb));
    }
}

void PsychoAcousticModuleAudioProcessor::updateMicTargetFilters (int modelIdx, float proxPct, float airPct)
{
    struct MicCurve { float f1, g1, q1, f2, g2, q2, f3, g3, q3; };
    static constexpr std::array<MicCurve, 6> curves {{
        { 180.0f,  2.5f, 1.1f,  3500.0f,  2.0f, 1.5f, 11000.0f, -2.5f, 0.9f },
        { 220.0f, -1.0f, 1.2f,  6500.0f,  3.2f, 1.6f, 12000.0f,  1.5f, 0.8f },
        { 250.0f, -1.8f, 1.3f,  5000.0f,  2.2f, 1.4f, 12500.0f,  4.2f, 0.8f },
        { 110.0f,  2.2f, 0.9f,  4200.0f,  1.8f, 1.5f, 14000.0f,  4.8f, 0.7f },
        { 160.0f,  1.8f, 1.0f,  3200.0f,  2.4f, 1.3f,  9500.0f,  2.0f, 0.9f },
        { 140.0f,  3.2f, 0.9f,  3800.0f, -2.2f, 1.2f, 10000.0f, -5.5f, 0.7f }
    }};

    const auto& c = curves[static_cast<size_t> (juce::jlimit (0, 5, modelIdx))];
    *micBand1.state = *juce::dsp::IIR::Coefficients<float>::makePeakFilter (currentSampleRate, c.f1, c.q1, juce::Decibels::decibelsToGain (c.g1));
    *micBand2.state = *juce::dsp::IIR::Coefficients<float>::makePeakFilter (currentSampleRate, c.f2, c.q2, juce::Decibels::decibelsToGain (c.g2));
    *micBand3.state = *juce::dsp::IIR::Coefficients<float>::makePeakFilter (currentSampleRate, c.f3, c.q3, juce::Decibels::decibelsToGain (c.g3));

    const float proxGain = (proxPct / 100.0f) * 6.5f;
    const float airGain  = (airPct  / 100.0f) * 7.5f;
    *micProximityFilter.state = *juce::dsp::IIR::Coefficients<float>::makeLowShelf  (currentSampleRate, 140.0f,   0.75f, juce::Decibels::decibelsToGain (proxGain));
    *micAirFilter.state       = *juce::dsp::IIR::Coefficients<float>::makeHighShelf (currentSampleRate, 11500.0f, 0.75f, juce::Decibels::decibelsToGain (airGain));
}

void PsychoAcousticModuleAudioProcessor::updateEqChain (EqChannelChain& chain, const juce::String& p)
{
    const float hpfF = apvts.getRawParameterValue (p + "hpf_freq")->load();
    const float lsF  = apvts.getRawParameterValue (p + "ls_freq")->load();
    const float lsG  = apvts.getRawParameterValue (p + "ls_gain")->load();
    const float lmF  = apvts.getRawParameterValue (p + "lm_freq")->load();
    const float lmG  = apvts.getRawParameterValue (p + "lm_gain")->load();
    const float lmQ  = apvts.getRawParameterValue (p + "lm_q")->load();
    const float hmF  = apvts.getRawParameterValue (p + "hm_freq")->load();
    const float hmG  = apvts.getRawParameterValue (p + "hm_gain")->load();
    const float hmQ  = apvts.getRawParameterValue (p + "hm_q")->load();
    const float hsF  = apvts.getRawParameterValue (p + "hs_freq")->load();
    const float hsG  = apvts.getRawParameterValue (p + "hs_gain")->load();

    *chain.hpf.state       = *juce::dsp::IIR::Coefficients<float>::makeHighPass  (currentSampleRate, hpfF, 0.707f);
    *chain.lowShelf.state  = *juce::dsp::IIR::Coefficients<float>::makeLowShelf  (currentSampleRate, lsF,  0.75f, juce::Decibels::decibelsToGain (lsG));
    *chain.lowMid.state    = *juce::dsp::IIR::Coefficients<float>::makePeakFilter(currentSampleRate, lmF,  lmQ,   juce::Decibels::decibelsToGain (lmG));
    *chain.highMid.state   = *juce::dsp::IIR::Coefficients<float>::makePeakFilter(currentSampleRate, hmF,  hmQ,   juce::Decibels::decibelsToGain (hmG));
    *chain.highShelf.state = *juce::dsp::IIR::Coefficients<float>::makeHighShelf (currentSampleRate, hsF,  0.75f, juce::Decibels::decibelsToGain (hsG));
}

void PsychoAcousticModuleAudioProcessor::pushNextSampleIntoFifo (float sample) noexcept
{
    if (fifoIndex == fftSize)
    {
        if (! nextFFTBlockReady.load())
        {
            std::fill (fftData.begin(), fftData.end(), 0.0f);
            std::copy (fifo.begin(), fifo.end(), fftData.begin());
            nextFFTBlockReady.store (true);
        }
        fifoIndex = 0;
    }
    fifo[static_cast<size_t> (fifoIndex++)] = sample;
}

void PsychoAcousticModuleAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numChannels = buffer.getNumChannels();
    const int numSamples  = buffer.getNumSamples();

    if (numChannels == 0 || numSamples == 0)
        return;

    if (! (apvts.getRawParameterValue ("mod1_active")->load() > 0.5f))
    {
        currentGRdB.store (0.0f);
        return;
    }

    juce::dsp::AudioBlock<float> block (buffer);
    juce::dsp::ProcessContextReplacing<float> context (block);

    if (apvts.getRawParameterValue ("pre_on")->load() > 0.5f)
    {
        const int model      = static_cast<int> (apvts.getRawParameterValue ("pre_model")->load());
        const float driveDb  = apvts.getRawParameterValue ("pre_drive")->load();
        const float outDb    = apvts.getRawParameterValue ("pre_out")->load();
        const bool autoGain  = apvts.getRawParameterValue ("pre_autogain")->load() > 0.5f;

        const float driveLin = juce::Decibels::decibelsToGain (driveDb);
        const float autoComp = autoGain ? (1.0f / std::sqrt (driveLin)) : 1.0f;
        const float outLin   = juce::Decibels::decibelsToGain (outDb) * autoComp;

        if (model == 1)
        {
            *preampLowFilter.state  = *juce::dsp::IIR::Coefficients<float>::makeLowShelf  (currentSampleRate, 85.0f,    0.7f, juce::Decibels::decibelsToGain (1.8f));
            *preampHighFilter.state = *juce::dsp::IIR::Coefficients<float>::makeHighShelf (currentSampleRate, 15000.0f, 0.7f, juce::Decibels::decibelsToGain (-1.2f));
        }
        else if (model == 2)
        {
            *preampLowFilter.state  = *juce::dsp::IIR::Coefficients<float>::makePeakFilter(currentSampleRate, 120.0f,   1.1f, juce::Decibels::decibelsToGain (1.2f));
            *preampHighFilter.state = *juce::dsp::IIR::Coefficients<float>::makePeakFilter(currentSampleRate, 3200.0f,  1.2f, juce::Decibels::decibelsToGain (1.8f));
        }
        else if (model == 3)
        {
            *preampLowFilter.state  = *juce::dsp::IIR::Coefficients<float>::makeLowShelf  (currentSampleRate, 70.0f,    0.7f, juce::Decibels::decibelsToGain (1.5f));
            *preampHighFilter.state = *juce::dsp::IIR::Coefficients<float>::makeHighShelf (currentSampleRate, 11000.0f, 0.7f, juce::Decibels::decibelsToGain (2.2f));
        }

        for (int ch = 0; ch < numChannels; ++ch)
        {
            auto* data = buffer.getWritePointer (ch);
            for (int i = 0; i < numSamples; ++i)
            {
                float x = data[i] * driveLin;
                if (model == 1)      x = std::tanh (x + 0.12f * x * x) - 0.08f * x * x;
                else if (model == 2) x = (2.0f / juce::MathConstants<float>::pi) * std::atan (x * 1.35f);
                else if (model == 3) x = std::tanh (x * 0.85f) + 0.14f * (x * x) / (1.0f + std::abs (x));
                data[i] = x * outLin;
            }
        }

        if (model > 0)
        {
            preampLowFilter.process (context);
            preampHighFilter.process (context);
        }
    }

    if (apvts.getRawParameterValue ("mic_on")->load() > 0.5f)
    {
        if (micLearnState.load() == 1)
        {
            juce::AudioBuffer<float> tempBuf (1, numSamples);
Отлично! Теперь так же быстро чиним нижнюю половину Source/PluginProcessor.cpp (начиная со строки 176).
1. Открой на GitHub Source/PluginProcessor.cpp → карандаш (Edit).
2. Прокрути до строки 176 (где начинается текст Отлично! Переходим к Шагу 3...), выдели всё начиная со строки 176 до самого конца файла и удали.
3. Нажми значок Copy (два листочка) в правом верхнем углу блока ниже и вставь на место удалённого.
4. Нажми Commit changes.
cpp
    if (auto xml = state.createXml())
    {
        auto targetFile = getPresetsFolder().getChildFile (cleanName + ".xml");
        xml->writeTo (targetFile);

        auto allPresets = getPresetList();
        const int foundIdx = allPresets.indexOf ("* " + cleanName);
        if (foundIdx >= 0)
            currentPresetIndex = foundIdx;
    }
}

void PsychoAcousticModuleAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;
    learnSamplesTarget = static_cast<int> (currentSampleRate * 3.0);

    juce::dsp::ProcessSpec spec;
    spec.sampleRate = currentSampleRate;
    spec.maximumBlockSize = static_cast<juce::uint32> (samplesPerBlock);
    spec.numChannels = 2;

    preampLowFilter.prepare (spec);
    preampHighFilter.prepare (spec);

    for (size_t i = 0; i < numCalibBands; ++i)
    {
        deEqFilters[i].prepare (spec);
        probeFilters[i].prepare (spec);
        *probeFilters[i].state = *juce::dsp::IIR::Coefficients<float>::makeBandPass (currentSampleRate, calibFreqs[i], 2.5f);
    }

    micBand1.prepare (spec);
    micBand2.prepare (spec);
    micBand3.prepare (spec);
    micProximityFilter.prepare (spec);
    micAirFilter.prepare (spec);

    auto prepEq = [&spec] (EqChannelChain& c)
    {
        c.hpf.prepare (spec);
        c.lowShelf.prepare (spec);
        c.lowMid.prepare (spec);
        c.highMid.prepare (spec);
        c.highShelf.prepare (spec);
    };
    prepEq (eqChainMain);
    prepEq (eqChainSide);

    compressor.prepare (spec);
    updateDeEqFilters (apvts.getRawParameterValue ("mic_match")->load());
}

void PsychoAcousticModuleAudioProcessor::releaseResources() {}

bool PsychoAcousticModuleAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono()
        && layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;

    return layouts.getMainOutputChannelSet() == layouts.getMainInputChannelSet();
}

void PsychoAcousticModuleAudioProcessor::startMicLearn()
{
    probeEnergySum.fill (1e-12);
    learnSamplesCollected = 0;
    micLearnProgress.store (0.0f);
    micLearnState.store (1);
}

void PsychoAcousticModuleAudioProcessor::resetMicLearn()
{
    micLearnState.store (0);
    micLearnProgress.store (0.0f);
    frozenCorrectionDb.fill (0.0f);
    updateDeEqFilters (0.0f);
}

void PsychoAcousticModuleAudioProcessor::updateDeEqFilters (float matchAmount)
{
    const float scale = juce::jlimit (0.0f, 1.0f, matchAmount / 100.0f);
    for (size_t i = 0; i < numCalibBands; ++i)
    {
        const float gainDb = juce::jlimit (-12.0f, 12.0f, frozenCorrectionDb[i] * scale);
        *deEqFilters[i].state = *juce::dsp::IIR::Coefficients<float>::makePeakFilter (
            currentSampleRate, calibFreqs[i], 1.8f, juce::Decibels::decibelsToGain (gainDb));
    }
}

void PsychoAcousticModuleAudioProcessor::updateMicTargetFilters (int modelIdx, float proxPct, float airPct)
{
    struct MicCurve { float f1, g1, q1, f2, g2, q2, f3, g3, q3; };
    static constexpr std::array<MicCurve, 6> curves {{
        { 180.0f,  2.5f, 1.1f,  3500.0f,  2.0f, 1.5f, 11000.0f, -2.5f, 0.9f },
        { 220.0f, -1.0f, 1.2f,  6500.0f,  3.2f, 1.6f, 12000.0f,  1.5f, 0.8f },
        { 250.0f, -1.8f, 1.3f,  5000.0f,  2.2f, 1.4f, 12500.0f,  4.2f, 0.8f },
        { 110.0f,  2.2f, 0.9f,  4200.0f,  1.8f, 1.5f, 14000.0f,  4.8f, 0.7f },
        { 160.0f,  1.8f, 1.0f,  3200.0f,  2.4f, 1.3f,  9500.0f,  2.0f, 0.9f },
        { 140.0f,  3.2f, 0.9f,  3800.0f, -2.2f, 1.2f, 10000.0f, -5.5f, 0.7f }
    }};

    const auto& c = curves[static_cast<size_t> (juce::jlimit (0, 5, modelIdx))];
    *micBand1.state = *juce::dsp::IIR::Coefficients<float>::makePeakFilter (currentSampleRate, c.f1, c.q1, juce::Decibels::decibelsToGain (c.g1));
    *micBand2.state = *juce::dsp::IIR::Coefficients<float>::makePeakFilter (currentSampleRate, c.f2, c.q2, juce::Decibels::decibelsToGain (c.g2));
    *micBand3.state = *juce::dsp::IIR::Coefficients<float>::makePeakFilter (currentSampleRate, c.f3, c.q3, juce::Decibels::decibelsToGain (c.g3));

    const float proxGain = (proxPct / 100.0f) * 6.5f;
    const float airGain  = (airPct  / 100.0f) * 7.5f;
    *micProximityFilter.state = *juce::dsp::IIR::Coefficients<float>::makeLowShelf  (currentSampleRate, 140.0f,   0.75f, juce::Decibels::decibelsToGain (proxGain));
    *micAirFilter.state       = *juce::dsp::IIR::Coefficients<float>::makeHighShelf (currentSampleRate, 11500.0f, 0.75f, juce::Decibels::decibelsToGain (airGain));
}

void PsychoAcousticModuleAudioProcessor::updateEqChain (EqChannelChain& chain, const juce::String& p)
{
    const float hpfF = apvts.getRawParameterValue (p + "hpf_freq")->load();
    const float lsF  = apvts.getRawParameterValue (p + "ls_freq")->load();
    const float lsG  = apvts.getRawParameterValue (p + "ls_gain")->load();
    const float lmF  = apvts.getRawParameterValue (p + "lm_freq")->load();
    const float lmG  = apvts.getRawParameterValue (p + "lm_gain")->load();
    const float lmQ  = apvts.getRawParameterValue (p + "lm_q")->load();
    const float hmF  = apvts.getRawParameterValue (p + "hm_freq")->load();
    const float hmG  = apvts.getRawParameterValue (p + "hm_gain")->load();
    const float hmQ  = apvts.getRawParameterValue (p + "hm_q")->load();
    const float hsF  = apvts.getRawParameterValue (p + "hs_freq")->load();
    const float hsG  = apvts.getRawParameterValue (p + "hs_gain")->load();

    *chain.hpf.state       = *juce::dsp::IIR::Coefficients<float>::makeHighPass  (currentSampleRate, hpfF, 0.707f);
    *chain.lowShelf.state  = *juce::dsp::IIR::Coefficients<float>::makeLowShelf  (currentSampleRate, lsF,  0.75f, juce::Decibels::decibelsToGain (lsG));
    *chain.lowMid.state    = *juce::dsp::IIR::Coefficients<float>::makePeakFilter(currentSampleRate, lmF,  lmQ,   juce::Decibels::decibelsToGain (lmG));
    *chain.highMid.state   = *juce::dsp::IIR::Coefficients<float>::makePeakFilter(currentSampleRate, hmF,  hmQ,   juce::Decibels::decibelsToGain (hmG));
    *chain.highShelf.state = *juce::dsp::IIR::Coefficients<float>::makeHighShelf (currentSampleRate, hsF,  0.75f, juce::Decibels::decibelsToGain (hsG));
}

void PsychoAcousticModuleAudioProcessor::pushNextSampleIntoFifo (float sample) noexcept
{
    if (fifoIndex == fftSize)
    {
        if (! nextFFTBlockReady.load())
        {
            std::fill (fftData.begin(), fftData.end(), 0.0f);
            std::copy (fifo.begin(), fifo.end(), fftData.begin());
            nextFFTBlockReady.store (true);
        }
        fifoIndex = 0;
    }
    fifo[static_cast<size_t> (fifoIndex++)] = sample;
}

void PsychoAcousticModuleAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numChannels = buffer.getNumChannels();
    const int numSamples  = buffer.getNumSamples();

    if (numChannels == 0 || numSamples == 0)
        return;

    if (! (apvts.getRawParameterValue ("mod1_active")->load() > 0.5f))
    {
        currentGRdB.store (0.0f);
        return;
    }

    juce::dsp::AudioBlock<float> block (buffer);
    juce::dsp::ProcessContextReplacing<float> context (block);

    if (apvts.getRawParameterValue ("pre_on")->load() > 0.5f)
    {
        const int model      = static_cast<int> (apvts.getRawParameterValue ("pre_model")->load());
        const float driveDb  = apvts.getRawParameterValue ("pre_drive")->load();
        const float outDb    = apvts.getRawParameterValue ("pre_out")->load();
        const bool autoGain  = apvts.getRawParameterValue ("pre_autogain")->load() > 0.5f;

        const float driveLin = juce::Decibels::decibelsToGain (driveDb);
        const float autoComp = autoGain ? (1.0f / std::sqrt (driveLin)) : 1.0f;
        const float outLin   = juce::Decibels::decibelsToGain (outDb) * autoComp;

        if (model == 1)
        {
            *preampLowFilter.state  = *juce::dsp::IIR::Coefficients<float>::makeLowShelf  (currentSampleRate, 85.0f,    0.7f, juce::Decibels::decibelsToGain (1.8f));
            *preampHighFilter.state = *juce::dsp::IIR::Coefficients<float>::makeHighShelf (currentSampleRate, 15000.0f, 0.7f, juce::Decibels::decibelsToGain (-1.2f));
        }
        else if (model == 2)
        {
            *preampLowFilter.state  = *juce::dsp::IIR::Coefficients<float>::makePeakFilter(currentSampleRate, 120.0f,   1.1f, juce::Decibels::decibelsToGain (1.2f));
            *preampHighFilter.state = *juce::dsp::IIR::Coefficients<float>::makePeakFilter(currentSampleRate, 3200.0f,  1.2f, juce::Decibels::decibelsToGain (1.8f));
        }
        else if (model == 3)
        {
            *preampLowFilter.state  = *juce::dsp::IIR::Coefficients<float>::makeLowShelf  (currentSampleRate, 70.0f,    0.7f, juce::Decibels::decibelsToGain (1.5f));
            *preampHighFilter.state = *juce::dsp::IIR::Coefficients<float>::makeHighShelf (currentSampleRate, 11000.0f, 0.7f, juce::Decibels::decibelsToGain (2.2f));
        }

        for (int ch = 0; ch < numChannels; ++ch)
        {
            auto* data = buffer.getWritePointer (ch);
            for (int i = 0; i < numSamples; ++i)
            {
                float x = data[i] * driveLin;
                if (model == 1)      x = std::tanh (x + 0.12f * x * x) - 0.08f * x * x;
                else if (model == 2) x = (2.0f / juce::MathConstants<float>::pi) * std::atan (x * 1.35f);
                else if (model == 3) x = std::tanh (x * 0.85f) + 0.14f * (x * x) / (1.0f + std::abs (x));
                data[i] = x * outLin;
            }
        }

        if (model > 0)
        {
            preampLowFilter.process (context);
            preampHighFilter.process (context);
        }
    }

    if (apvts.getRawParameterValue ("mic_on")->load() > 0.5f)
    {
        if (micLearnState.load() == 1)
        {
            juce::AudioBuffer<float> tempBuf (1, numSamples);
Используйте код с осторожностью.
for (size_t b = 0; b < numCalibBands; ++b)
{
tempBuf.copyFrom (0, 0, buffer, 0, 0, numSamples);
juce::dsp::AudioBlock tBlock (tempBuf);
juce::dsp::ProcessContextReplacing tCtx (tBlock);
probeFilters[b].process (tCtx);
const auto* pData = tempBuf.getReadPointer (0);
double sumSq = 0.0;
for (int i = 0; i < numSamples; ++i)
sumSq += static_cast (pData[i]) * static_cast (pData[i]);
probeEnergySum[b] += sumSq;
}
learnSamplesCollected += numSamples;
micLearnProgress.store (juce::jlimit (0.0f, 1.0f,
static_cast (learnSamplesCollected) / static_cast (learnSamplesTarget)));
if (learnSamplesCollected >= learnSamplesTarget)
{
static constexpr std::array<float, numCalibBands> targetSlopeDb { 4.5f, 2.0f, 0.0f, -2.5f, -4.5f, -6.5f };
std::array<float, numCalibBands> measuredDb {};
for (size_t b = 0; b < numCalibBands; ++b)
{
const double rms = std::sqrt (probeEnergySum[b] / static_cast (learnSamplesCollected));
measuredDb[b] = static_cast (20.0 * std::log10 (rms + 1e-9));
}
const float refOffset = measuredDb[2] - targetSlopeDb[2];
for (size_t b = 0; b < numCalibBands; ++b)
{
const float diff = (measuredDb[b] - refOffset) - targetSlopeDb[b];
frozenCorrectionDb[b] = juce::jlimit (-10.0f, 10.0f, -diff * 0.85f);
}
micLearnState.store (2);
}
}
if (micLearnState.load() == 2)
{
updateDeEqFilters (apvts.getRawParameterValue ("mic_match")->load());
for (size_t b = 0; b < numCalibBands; ++b)
deEqFilters[b].process (context);
}
const int micModel  = static_cast (apvts.getRawParameterValue ("mic_model")->load());
const float proxPct = apvts.getRawParameterValue ("mic_prox")->load();
const float airPct  = apvts.getRawParameterValue ("mic_air")->load();
updateMicTargetFilters (micModel, proxPct, airPct);
micBand1.process (context);
micBand2.process (context);
micBand3.process (context);
micProximityFilter.process (context);
micAirFilter.process (context);
}
if (apvts.getRawParameterValue ("eq_on")->load() > 0.5f)
{
const int msMode = static_cast (apvts.getRawParameterValue ("eq_ms_mode")->load());
updateEqChain (eqChainMain, "eq_");
updateEqChain (eqChainSide, "eqs_");
if (msMode == 0 || numChannels < 2)
{
eqChainMain.hpf.process (context);
eqChainMain.lowShelf.process (context);
eqChainMain.lowMid.process (context);
eqChainMain.highMid.process (context);
eqChainMain.highShelf.process (context);
}
else
{
auto* L = buffer.getWritePointer (0);
auto* R = buffer.getWritePointer (1);
for (int i = 0; i < numSamples; ++i)
{
const float mid  = 0.5f * (L[i] + R[i]);
const float side = 0.5f * (L[i] - R[i]);
L[i] = mid;
R[i] = side;
}
auto midBlock = block.getSingleChannelBlock (0);
juce::dsp::ProcessContextReplacing midCtx (midBlock);
eqChainMain.hpf.process (midCtx);
eqChainMain.lowShelf.process (midCtx);
eqChainMain.lowMid.process (midCtx);
eqChainMain.highMid.process (midCtx);
eqChainMain.highShelf.process (midCtx);
auto sideBlock = block.getSingleChannelBlock (1);
juce::dsp::ProcessContextReplacing sideCtx (sideBlock);
eqChainSide.hpf.process (sideCtx);
eqChainSide.lowShelf.process (sideCtx);
eqChainSide.lowMid.process (sideCtx);
eqChainSide.highMid.process (sideCtx);
eqChainSide.highShelf.process (sideCtx);
for (int i = 0; i < numSamples; ++i)
{
const float mid  = L[i];
const float side = R[i];
L[i] = mid + side;
R[i] = mid - side;
}
}
}
if (editorIsOpen.load())
{
const auto* ch0 = buffer.getReadPointer (0);
for (int i = 0; i < numSamples; ++i)
pushNextSampleIntoFifo (ch0[i]);
}
if (apvts.getRawParameterValue ("comp_on")->load() > 0.5f)
{
const float thresh = apvts.getRawParameterValue ("comp_thresh")->load();
const float ratio  = apvts.getRawParameterValue ("comp_ratio")->load();
const float attack = apvts.getRawParameterValue ("comp_attack")->load();
const float rel    = apvts.getRawParameterValue ("comp_rel")->load();
const float makeup = apvts.getRawParameterValue ("comp_makeup")->load();
compressor.setThreshold (thresh);
compressor.setRatio (ratio);
compressor.setAttack (attack);
compressor.setRelease (rel);
const float inLevel = buffer.getMagnitude (0, 0, numSamples);
compressor.process (context);
const float outLevel = buffer.getMagnitude (0, 0, numSamples);
const float gr = (inLevel > 1e-5f && outLevel < inLevel)
? juce::Decibels::gainToDecibels (inLevel / outLevel) : 0.0f;
currentGRdB.store (juce::jlimit (0.0f, 24.0f, gr));
buffer.applyGain (juce::Decibels::decibelsToGain (makeup));
}
else
{
currentGRdB.store (0.0f);
}
}
void PsychoAcousticModuleAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
auto state = apvts.copyState();
state.setProperty ("micLearnState", micLearnState.load(), nullptr);
for (int i = 0; i < numCalibBands; ++i)
state.setProperty ("frozenBand" + juce::String (i), frozenCorrectionDb[static_cast<size_t> (i)], nullptr);
std::unique_ptrjuce::XmlElement xml (state.createXml());
copyXmlToBinary (*xml, destData);
}
void PsychoAcousticModuleAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
std::unique_ptrjuce::XmlElement xmlState (getXmlFromBinary (data, sizeInBytes));
if (xmlState != nullptr && xmlState->hasTagName (apvts.state.getType()))
{
auto tree = juce::ValueTree::fromXml (*xmlState);
apvts.replaceState (tree);
const int savedLearn = tree.getProperty ("micLearnState", 0);
for (int i = 0; i < numCalibBands; ++i)
frozenCorrectionDb[static_cast<size_t> (i)] = tree.getProperty ("frozenBand" + juce::String (i), 0.0f);
micLearnState.store (savedLearn == 2 ? 2 : 0);
if (savedLearn == 2)
updateDeEqFilters (apvts.getRawParameterValue ("mic_match")->load());
}
}
juce::AudioProcessorEditor* PsychoAcousticModuleAudioProcessor::createEditor()
{
return new PsychoAcousticModuleAudioProcessorEditor (*this);
}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
return new PsychoAcousticModuleAudioProcessor();
}


