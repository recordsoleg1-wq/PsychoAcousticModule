#include "PluginProcessor.h"
#include "PluginEditor.h"

PsychoAcousticRackProcessor::PsychoAcousticRackProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMETERS", createParameterLayout())
{
    // Регистрируем нативные форматы для OS X El Capitan (AU для Logic Pro, VST для Studio One)
    formatManager.addDefaultFormats();

    // Загружаем кэш отсканированных плагинов, если он уже есть
    auto cacheFile = getPresetsDirectory().getChildFile ("ScannedPluginsCache.xml");
    if (cacheFile.existsAsFile())
    {
        if (auto xml = juce::XmlDocument::parse (cacheFile))
            knownPluginList.recreateFromXml (*xml);
    }

    reloadPresetsFromDisk();
}

PsychoAcousticRackProcessor::~PsychoAcousticRackProcessor()
{
    const juce::ScopedLock sl (pluginLock);
    for (int s = 0; s < numSections; ++s)
        for (int p = 0; p < pluginsPerSection; ++p)
            rack[s][p].instance.reset();
}

juce::AudioProcessorValueTreeState::ParameterLayout PsychoAcousticRackProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    // SIZE: 0% (далеко в глубине микса) ... 50% (нейтрально) ... 100% (максимально близко к слушателю)
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("size", "SIZE", 0.0f, 100.0f, 50.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("inputDb", "Input Gain", -12.0f, 12.0f, 0.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("outputDb", "Output Gain", -12.0f, 12.0f, 0.0f));
    params.push_back (std::make_unique<juce::AudioParameterBool>  ("autoGain", "Auto-Gain", false));

    return { params.begin(), params.end() };
}

void PsychoAcousticRackProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;
    currentBlockSize = samplesPerBlock;

    earlyRefBuffer.setSize (2, (int) (sampleRate * 0.12)); // до 120 мс ранних отражений
    earlyRefBuffer.clear();
    earlyRefWritePos = 0;

    optoEnvelope = 0.0f;
    autoGainInEnv = 0.001f;
    autoGainOutEnv = 0.001f;
    currentAutoGainLin = 1.0f;

    distHighShelfL.reset();
    distHighShelfR.reset();
    distLowPassL.reset();
    distLowPassR.reset();

    const juce::ScopedLock sl (pluginLock);
    for (int s = 0; s < numSections; ++s)
    {
        for (int p = 0; p < pluginsPerSection; ++p)
        {
            if (rack[s][p].hasPlugin && rack[s][p].instance != nullptr)
            {
                rack[s][p].instance->setPlayConfigDetails (getTotalNumInputChannels(),
                                                           getTotalNumOutputChannels(),
                                                           sampleRate, samplesPerBlock);
                rack[s][p].instance->prepareToPlay (sampleRate, samplesPerBlock);
            }
        }
    }
}

void PsychoAcousticRackProcessor::releaseResources()
{
    const juce::ScopedLock sl (pluginLock);
    for (int s = 0; s < numSections; ++s)
        for (int p = 0; p < pluginsPerSection; ++p)
            if (rack[s][p].instance != nullptr)
                rack[s][p].instance->releaseResources();
}

bool PsychoAcousticRackProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo()
        && layouts.getMainInputChannelSet()  == juce::AudioChannelSet::stereo();
}

void PsychoAcousticRackProcessor::updateSizeFilters (float sizePercent)
{
    // Нормализуем: -1.0 (далеко, 0%) ... 0.0 (центр, 50%) ... +1.0 (близко, 100%)
    const float norm = (sizePercent - 50.0f) / 50.0f;

    if (norm < 0.0f)
    {
        // ОТДАЛЕНИЕ: воздух поглощает высокие частоты + мягкий срез верха
        const float dist = -norm; // 0..1
        const float shelfGainDb = -8.5f * dist;
        const float lpfFreq = 19500.0f - (11500.0f * dist); // от 19.5 кГц до 8 кГц

        auto shelfCoeffs = juce::dsp::IIR::Coefficients<float>::makeHighShelf (
            currentSampleRate, 3200.0f, 0.707f, juce::Decibels::decibelsToGain (shelfGainDb));
        auto lpfCoeffs = juce::dsp::IIR::Coefficients<float>::makeLowPass (
            currentSampleRate, juce::jlimit (4000.0f, 20000.0f, lpfFreq), 0.65f);

        *distHighShelfL.coefficients = *shelfCoeffs;
        *distHighShelfR.coefficients = *shelfCoeffs;
        *distLowPassL.coefficients   = *lpfCoeffs;
        *distLowPassR.coefficients   = *lpfCoeffs;
    }
    else
    {
        // ПРИБЛИЖЕНИЕ: открываем презенс и «воздух» перед слушателем
        const float prox = norm; // 0..1
        const float shelfGainDb = 5.5f * prox;

        auto shelfCoeffs = juce::dsp::IIR::Coefficients<float>::makeHighShelf (
            currentSampleRate, 4200.0f, 0.72f, juce::Decibels::decibelsToGain (shelfGainDb));
        auto lpfCoeffs = juce::dsp::IIR::Coefficients<float>::makeLowPass (
            currentSampleRate, 20000.0f, 0.707f);

        *distHighShelfL.coefficients = *shelfCoeffs;
        *distHighShelfR.coefficients = *shelfCoeffs;
        *distLowPassL.coefficients   = *lpfCoeffs;
        *distLowPassR.coefficients   = *lpfCoeffs;
    }
}

void PsychoAcousticRackProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();
    if (numSamples == 0 || numChannels < 2) return;

    const float inputGainDb  = apvts.getRawParameterValue ("inputDb")->load();
    const float outputGainDb = apvts.getRawParameterValue ("outputDb")->load();
    const float sizeVal      = apvts.getRawParameterValue ("size")->load();
    const bool  autoGainOn   = apvts.getRawParameterValue ("autoGain")->load() > 0.5f;

    // 1. INPUT GAIN + замер входного VU
    buffer.applyGain (juce::Decibels::decibelsToGain (inputGainDb));

    float inPeak = buffer.getMagnitude (0, 0, numSamples);
    float inDb = juce::Decibels::gainToDecibels (inPeak + 1e-6f);
    vuInputLevelDb.store (juce::jlimit (-20.0f, 3.0f, inDb));

    // Огибающая для Auto-Gain до обработки
    for (int i = 0; i < numSamples; ++i)
    {
        float s = 0.5f * (std::abs (buffer.getSample (0, i)) + std::abs (buffer.getSample (1, i)));
        autoGainInEnv = 0.9992f * autoGainInEnv + 0.0008f * s;
    }

    // 2. ЦЕПОЧКА СТОРОННИХ ПЛАГИНОВ: MIC (3) -> GTR (3) -> MOD (3)
    {
        const juce::ScopedTryLock stl (pluginLock);
        if (stl.isLocked())
        {
            for (int sec = 0; sec < 3; ++sec)
            {
                if (! sectionActive[sec]) continue;
                for (int slot = 0; slot < pluginsPerSection; ++slot)
                {
                    auto& item = rack[sec][slot];
                    if (item.hasPlugin && ! item.bypassed && item.instance != nullptr)
                        item.instance->processBlock (buffer, midiMessages);
                }
            }
        }
    }

    // 3. РУЧКА SIZE: БЛИЖЕ / ДАЛЬШЕ В МИКСЕ (строго по глубине, без перекоса панорамы)
    updateSizeFilters (sizeVal);
    const float norm = (sizeVal - 50.0f) / 50.0f; // -1 (далеко) ... +1 (близко)
    const float distAmount = norm < 0.0f ? -norm : 0.0f;
    const float proxAmount = norm > 0.0f ?  norm : 0.0f;

    float* left  = buffer.getWritePointer (0);
    float* right = buffer.getWritePointer (1);

    const int delayBufLen = earlyRefBuffer.getNumSamples();
    const int tap1 = (int) (0.017 * currentSampleRate); // 17 мс
    const int tap2 = (int) (0.029 * currentSampleRate); // 29 мс

    const float attCoeff = std::exp (-1.0f / (0.012f * (float) currentSampleRate));
    const float relCoeff = std::exp (-1.0f / (0.140f * (float) currentSampleRate));

    for (int i = 0; i < numSamples; ++i)
    {
        float l = left[i];
        float r = right[i];

        // При отдалении (SIZE < 50%): мягкая опто-компрессия усаживает инструмент в микс
        if (distAmount > 0.001f)
        {
            float det = std::max (std::abs (l), std::abs (r));
            if (det > optoEnvelope)
                optoEnvelope = attCoeff * optoEnvelope + (1.0f - attCoeff) * det;
            else
                optoEnvelope = relCoeff * optoEnvelope + (1.0f - relCoeff) * det;

            const float thresh = 0.28f - 0.14f * distAmount;
            float compGain = 1.0f;
            if (optoEnvelope > thresh)
            {
                float over = optoEnvelope / thresh;
                float ratio = 1.0f + 2.5f * distAmount; // до 3.5:1
                compGain = std::pow (over, (1.0f / ratio) - 1.0f);
            }
            l *= compGain;
            r *= compGain;
        }

        // Частотный контур глубины (срез верха на расстоянии / воздух вблизи)
        l = distHighShelfL.processSample (l);
        r = distHighShelfR.processSample (r);
        l = distLowPassL.processSample (l);
        r = distLowPassR.processSample (r);

        // Ранние отражения при отдалении (естественная перспектива в миксе)
        if (delayBufLen > tap2 + 4)
        {
            earlyRefBuffer.setSample (0, earlyRefWritePos, l);
            earlyRefBuffer.setSample (1, earlyRefWritePos, r);

            if (distAmount > 0.001f)
            {
                int idx1 = (earlyRefWritePos - tap1 + delayBufLen) % delayBufLen;
                int idx2 = (earlyRefWritePos - tap2 + delayBufLen) % delayBufLen;
                float erL = 0.6f * earlyRefBuffer.getSample (0, idx1) + 0.4f * earlyRefBuffer.getSample (0, idx2);
                float erR = 0.6f * earlyRefBuffer.getSample (1, idx1) + 0.4f * earlyRefBuffer.getSample (1, idx2);

                const float wet = 0.18f * distAmount;
                l = l * (1.0f - 0.12f * distAmount) + erL * wet;
