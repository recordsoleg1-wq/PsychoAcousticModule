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
Отличная идея — это сразу свяжет весь прибор в единый люксовый 3U-дизайн, как в дорогих винтажных рэковых консолях.
Вот где везде будут единые золотые рамки (#c59b3c):
• Внешний контур лицевой панели (faceplate).
• Табло (LCD-дисплей) и внутренние ячейки 4 секций (MIC, GTR, MOD, REV) на табло — с благородной золотой окантовкой вместо серой.
• Все 4 кнопки секций (MIC, GTR, MOD, REV) — золотая рамка в покое, при активации загорается яркий желто-зеленый неон (#c6e832).
• Оба стрелочных VU-метра (INPUT LEVEL и OUTPUT LEVEL) — золотые рамки вокруг зеленых шкал.
• Кнопка Auto-Gain — золотой овальный ободок (при включении переходит в синее свечение #6cc0ff).
• Ободки ручек INPUT, OUTPUT и шкала вокруг главной треугольной ручки SIZE — золотые кольца и насечки.
• Всплывающие окна выбора 3 сторонних плагинов и сохранения пресетов — тоже в единой золотой рамке.
Начинаю выдавать код! Чтобы ничего не обрезалось и удобно вставлялось в Xcode, даю сначала часть 1: PluginProcessor.h и PluginProcessor.cpp (полный звуковой движок, хостинг 12 сторонних AU/VST плагинов, DSP ручки SIZE на приближение/отдаление и система сохранения пресетов).

1. PluginProcessor.h

cpp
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
Используйте код с осторожностью.

2. PluginProcessor.cpp

cpp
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
Используйте код с осторожностью.
r = r * (1.0f - 0.12f * distAmount) + erR * wet;
}
earlyRefWritePos = (earlyRefWritePos + 1) % delayBufLen;
}
// Небольшой естественный подъем присутствия при приближении (+2.2 дБ макс)
if (proxAmount > 0.001f)
{
const float forwardGain = 1.0f + 0.25f * proxAmount;
l *= forwardGain;
r *= forwardGain;
}
left[i]  = l;
right[i] = r;
}
// 4. ЧЕТВЕРТАЯ СЕКЦИЯ СТОРОННИХ ПЛАГИНОВ: REV (3 плагина после позиционирования SIZE)
{
const juce::ScopedTryLock stl (pluginLock);
if (stl.isLocked() && sectionActive[3])
{
for (int slot = 0; slot < pluginsPerSection; ++slot)
{
auto& item = rack[3][slot];
if (item.hasPlugin && ! item.bypassed && item.instance != nullptr)
item.instance->processBlock (buffer, midiMessages);
}
}
}
// 5. AUTO-GAIN + OUTPUT GAIN + выходной VU
if (autoGainOn)
{
for (int i = 0; i < numSamples; ++i)
{
float s = 0.5f * (std::abs (left[i]) + std::abs (right[i]));
autoGainOutEnv = 0.9992f * autoGainOutEnv + 0.0008f * s;
float targetGain = juce::jlimit (0.25f, 4.0f, (autoGainInEnv + 1e-5f) / (autoGainOutEnv + 1e-5f));
currentAutoGainLin = 0.995f * currentAutoGainLin + 0.005f * targetGain;
left[i]  *= currentAutoGainLin;
right[i] *= currentAutoGainLin;
}
}
else
{
currentAutoGainLin = 1.0f;
}
buffer.applyGain (juce::Decibels::decibelsToGain (outputGainDb));
float outPeak = buffer.getMagnitude (0, 0, numSamples);
float outDb = juce::Decibels::gainToDecibels (outPeak + 1e-6f);
vuOutputLevelDb.store (juce::jlimit (-20.0f, 3.0f, outDb));
}
// --- УПРАВЛЕНИЕ 12 СТОРОННИМИ ПЛАГИНАМИ ---
bool PsychoAcousticRackProcessor::loadThirdPartyPlugin (int section, int slot, const juce::PluginDescription& desc)
{
if (section < 0 || section >= numSections || slot < 0 || slot >= pluginsPerSection)
return false;
juce::String errorMsg;
auto instance = formatManager.createPluginInstance (desc, currentSampleRate, currentBlockSize, errorMsg);
if (instance == nullptr)
return false;
instance->setPlayConfigDetails (getTotalNumInputChannels(), getTotalNumOutputChannels(),
currentSampleRate, currentBlockSize);
instance->prepareToPlay (currentSampleRate, currentBlockSize);
const juce::ScopedLock sl (pluginLock);
rack[section][slot].instance = std::move (instance);
rack[section][slot].description = desc;
rack[section][slot].bypassed = false;
rack[section][slot].hasPlugin = true;
return true;
}
void PsychoAcousticRackProcessor::removeThirdPartyPlugin (int section, int slot)
{
if (section < 0 || section >= numSections || slot < 0 || slot >= pluginsPerSection)
return;
const juce::ScopedLock sl (pluginLock);
rack[section][slot].instance.reset();
rack[section][slot].hasPlugin = false;
rack[section][slot].bypassed = false;
}
void PsychoAcousticRackProcessor::setPluginBypassed (int section, int slot, bool shouldBypass)
{
if (section < 0 || section >= numSections || slot < 0 || slot >= pluginsPerSection)
return;
const juce::ScopedLock sl (pluginLock);
rack[section][slot].bypassed = shouldBypass;
}
void PsychoAcousticRackProcessor::setSectionActive (int section, bool shouldBeActive)
{
if (section >= 0 && section < numSections)
sectionActive[section] = shouldBeActive;
}
void PsychoAcousticRackProcessor::scanSystemPluginsAsync (std::function<void()> onFinished)
{
juce::FileSearchPath searchPaths;
for (int i = 0; i < formatManager.getNumFormats(); ++i)
{
auto* fmt = formatManager.getFormat (i);
searchPaths.addPath (fmt->getDefaultLocationsToSearch());
}
auto scanner = std::make_sharedjuce::PluginDirectoryScanner (
knownPluginList, *formatManager.getFormat (0), searchPaths, true, juce::File());
juce::Timer::callAfterDelay (50, this, onFinished
{
for (int i = 0; i < formatManager.getNumFormats(); ++i)
{
auto* fmt = formatManager.getFormat (i);
juce::PluginDirectoryScanner dirScanner (
knownPluginList, *fmt, fmt->getDefaultLocationsToSearch(), true, juce::File());
juce::String name;
while (dirScanner.scanNextFile (true, name)) {}
}
auto cacheFile = getPresetsDirectory().getChildFile ("ScannedPluginsCache.xml");
if (auto xml = knownPluginList.createXml())
xml->writeTo (cacheFile);
if (onFinished) onFinished();
});
}
// --- СОХРАНЕНИЕ СОСТОЯНИЯ И ПРЕСЕТОВ ---
juce::XmlElement PsychoAcousticRackProcessor::createFullStateXml() const
{
juce::XmlElement root ("PSYCHO_ACOUSTIC_RACK_STATE");
auto paramState = apvts.copyState();
if (auto paramXml = paramState.createXml())
root.addChildElement (paramXml.release());
for (int sec = 0; sec < numSections; ++sec)
{
auto* secEl = root.createNewChildElement ("SECTION");
secEl->setAttribute ("index", sec);
secEl->setAttribute ("active", sectionActive[sec]);
for (int slot = 0; slot < pluginsPerSection; ++slot)
{
auto* slotEl = secEl->createNewChildElement ("SLOT");
slotEl->setAttribute ("index", slot);
slotEl->setAttribute ("hasPlugin", rack[sec][slot].hasPlugin);
slotEl->setAttribute ("bypassed", rack[sec][slot].bypassed);
if (rack[sec][slot].hasPlugin && rack[sec][slot].instance != nullptr)
{
if (auto descXml = rack[sec][slot].description.createXml())
slotEl->addChildElement (descXml.release());
juce::MemoryBlock pluginState;
rack[sec][slot].instance->getStateInformation (pluginState);
slotEl->setAttribute ("pluginStateBase64", pluginState.toBase64Encoding());
}
}
}
return root;
}
void PsychoAcousticRackProcessor::restoreFullStateFromXml (const juce::XmlElement& xml)
{
if (auto* paramXml = xml.getChildByName (apvts.state.getType()))
apvts.replaceState (juce::ValueTree::fromXml (*paramXml));
for (auto* secEl : xml.getChildWithTagNameIterator ("SECTION"))
{
int sec = secEl->getIntAttribute ("index", -1);
if (sec < 0 || sec >= numSections) continue;
sectionActive[sec] = secEl->getBoolAttribute ("active", true);
for (auto* slotEl : secEl->getChildWithTagNameIterator ("SLOT"))
{
int slot = slotEl->getIntAttribute ("index", -1);
if (slot < 0 || slot >= pluginsPerSection) continue;
removeThirdPartyPlugin (sec, slot);
if (slotEl->getBoolAttribute ("hasPlugin", false))
{
if (auto* descXml = slotEl->getChildByName ("PLUGIN"))
{
juce::PluginDescription desc;
if (desc.loadFromXml (*descXml) && loadThirdPartyPlugin (sec, slot, desc))
{
rack[sec][slot].bypassed = slotEl->getBoolAttribute ("bypassed", false);
juce::String b64 = slotEl->getStringAttribute ("pluginStateBase64");
if (b64.isNotEmpty() && rack[sec][slot].instance != nullptr)
{
juce::MemoryBlock mb;
mb.fromBase64Encoding (b64);
rack[sec][slot].instance->setStateInformation (mb.getData(), (int) mb.getSize());
}
}
}
}
}
}
}
void PsychoAcousticRackProcessor::getStateInformation (juce::MemoryBlock& destData)
{
auto xml = createFullStateXml();
copyXmlToBinary (xml, destData);
}
void PsychoAcousticRackProcessor::setStateInformation (const void* data, int sizeInBytes)
{
if (auto xml = getXmlFromBinary (data, sizeInBytes))
restoreFullStateFromXml (*xml);
}
juce::File PsychoAcousticRackProcessor::getPresetsDirectory() const
{
auto dir = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
.getChildFile ("Application Support/PsychoAcousticRack/Presets");
if (! dir.exists())
dir.createDirectory();
return dir;
}
void PsychoAcousticRackProcessor::reloadPresetsFromDisk()
{
userPresets.clear();
// Пресет по умолчанию (01. Init)
RackPreset initPreset;
initPreset.name = "01. Init — Clean Rack";
initPreset.stateXml = createFullStateXml();
userPresets.add (initPreset);
auto dir = getPresetsDirectory();
auto files = dir.findChildFiles (juce::File::findFiles, false, "*.xml");
files.sort();
for (auto& f : files)
{
if (auto xml = juce::XmlDocument::parse (f))
{
RackPreset p;
p.name = f.getFileNameWithoutExtension();
p.stateXml = *xml;
userPresets.add (p);
}
}
}
void PsychoAcousticRackProcessor::saveCurrentAsPreset (const juce::String& presetName)
{
auto cleanName = juce::File::createLegalFileName (presetName.trim());
if (cleanName.isEmpty()) return;
auto file = getPresetsDirectory().getChildFile (cleanName + ".xml");
auto xml = createFullStateXml();
xml.writeTo (file);
reloadPresetsFromDisk();
for (int i = 0; i < userPresets.size(); ++i)
{
if (userPresets[i].name == cleanName)
{
currentPresetIndex = i;
break;
}
}
}
void PsychoAcousticRackProcessor::loadPresetByIndex (int index)
{
if (index >= 0 && index < userPresets.size())
{
currentPresetIndex = index;
restoreFullStateFromXml (userPresets[index].stateXml);
}
}
int PsychoAcousticRackProcessor::getNumPrograms() { return juce::jmax (1, userPresets.size()); }
int PsychoAcousticRackProcessor::getCurrentProgram() { return currentPresetIndex; }
void PsychoAcousticRackProcessor::setCurrentProgram (int index) { loadPresetByIndex (index); }
const juce::String PsychoAcousticRackProcessor::getProgramName (int index)
{
return (index >= 0 && index < userPresets.size()) ? userPresets[index].name : "Init";
}
void PsychoAcousticRackProcessor::changeProgramName (int, const juce::String&) {}
juce::AudioProcessorEditor* PsychoAcousticRackProcessor::createEditor()
{
return new PsychoAcousticRackEditor (*this);
}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
return new PsychoAcousticRackProcessor();
}

