#include "PluginProcessor.h"
#include "PluginEditor.h"

static float lastProcessedSizeVal = -999.0f;

PsychoAcousticRackProcessor::PsychoAcousticRackProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMETERS", createParameterLayout())

{
    RackPreset initPreset;
    initPreset.name = "01. Init — Clean Rack";
    userPresets.add (initPreset);
     
    auto cacheFile = getPresetsDirectory().getChildFile ("ScannedPluginsCache.xml");
    if (cacheFile.existsAsFile())
        if (auto xml = juce::XmlDocument::parse (cacheFile))
            knownPluginList.recreateFromXml (*xml);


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

    earlyRefBuffer.setSize (2, (int) (sampleRate * 0.12));
    earlyRefBuffer.clear();
    earlyRefWritePos = 0;

    optoEnvelope = 0.0f;
    autoGainInEnv = 0.001f;
    autoGainOutEnv = 0.001f;
    currentAutoGainLin = 1.0f;
 lastProcessedSizeVal = -999.0f;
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
                rack[s][p].instance->setPlayConfigDetails (getTotalNumInputChannels(), getTotalNumOutputChannels(), sampleRate, samplesPerBlock);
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
     if (std::abs (sizePercent - lastProcessedSizeVal) < 0.01f)
        return;

    lastProcessedSizeVal = sizePercent;const float norm = (sizePercent - 50.0f) / 50.0f;
    if (norm < 0.0f)
    {
        const float dist = -norm;
        const float shelfGainDb = -8.5f * dist;
        const float lpfFreq = 19500.0f - (11500.0f * dist);
        auto shelfCoeffs = juce::dsp::IIR::Coefficients<float>::makeHighShelf (currentSampleRate, 3200.0f, 0.707f, juce::Decibels::decibelsToGain (shelfGainDb));
        auto lpfCoeffs   = juce::dsp::IIR::Coefficients<float>::makeLowPass   (currentSampleRate, juce::jlimit (4000.0f, 20000.0f, lpfFreq), 0.65f);
        *distHighShelfL.coefficients = *shelfCoeffs;
        *distHighShelfR.coefficients = *shelfCoeffs;
        *distLowPassL.coefficients   = *lpfCoeffs;
        *distLowPassR.coefficients   = *lpfCoeffs;
    }
    else
    {
        const float prox = norm;
        const float shelfGainDb = 5.5f * prox;
        auto shelfCoeffs = juce::dsp::IIR::Coefficients<float>::makeHighShelf (currentSampleRate, 4200.0f, 0.72f, juce::Decibels::decibelsToGain (shelfGainDb));
        auto lpfCoeffs   = juce::dsp::IIR::Coefficients<float>::makeLowPass   (currentSampleRate, 20000.0f, 0.707f);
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
    if (numSamples == 0 || buffer.getNumChannels() < 2) return;

    const float inputGainDb  = apvts.getRawParameterValue ("inputDb")->load();
    const float outputGainDb = apvts.getRawParameterValue ("outputDb")->load();
    const float sizeVal      = apvts.getRawParameterValue ("size")->load();
    const bool  autoGainOn   = apvts.getRawParameterValue ("autoGain")->load() > 0.5f;

    buffer.applyGain (juce::Decibels::decibelsToGain (inputGainDb));
    vuInputLevelDb.store (juce::jlimit (-20.0f, 3.0f, juce::Decibels::gainToDecibels (buffer.getMagnitude (0, 0, numSamples) + 1e-6f)));

    for (int i = 0; i < numSamples; ++i)
        autoGainInEnv = 0.9992f * autoGainInEnv + 0.0008f * (0.5f * (std::abs (buffer.getSample (0, i)) + std::abs (buffer.getSample (1, i))));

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

    updateSizeFilters (sizeVal);
    const float norm = (sizeVal - 50.0f) / 50.0f;
    const float distAmount = norm < 0.0f ? -norm : 0.0f;
    const float proxAmount = norm > 0.0f ?  norm : 0.0f;

    float* left  = buffer.getWritePointer (0);
    float* right = buffer.getWritePointer (1);
    const int delayBufLen = earlyRefBuffer.getNumSamples();
    const int tap1 = (int) (0.017 * currentSampleRate);
    const int tap2 = (int) (0.029 * currentSampleRate);
    const float attCoeff = std::exp (-1.0f / (0.012f * (float) currentSampleRate));
    const float relCoeff = std::exp (-1.0f / (0.140f * (float) currentSampleRate));

    for (int i = 0; i < numSamples; ++i)
    {
        float l = left[i];
        float r = right[i];

        if (distAmount > 0.001f)
        {
            float det = std::max (std::abs (l), std::abs (r));
            float coeff = (det > optoEnvelope ? attCoeff : relCoeff);
            optoEnvelope = coeff * optoEnvelope + (1.0f - coeff) * det;
            const float thresh = 0.28f - 0.14f * distAmount;
            if (optoEnvelope > thresh)
            {
                float compGain = std::pow (optoEnvelope / thresh, (1.0f / (1.0f + 2.5f * distAmount)) - 1.0f);
                l *= compGain;
                r *= compGain;
            }
        }

        l = distLowPassL.processSample (distHighShelfL.processSample (l));
        r = distLowPassR.processSample (distHighShelfR.processSample (r));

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
                l = l * (1.0f - 0.12f * distAmount) + erL * (0.18f * distAmount);
                r = r * (1.0f - 0.12f * distAmount) + erR * (0.18f * distAmount);
            }
            earlyRefWritePos = (earlyRefWritePos + 1) % delayBufLen;
        }

              // 1. МАКСИМУМ (ручка вправо): мягкая glue-компрессия + ламповая округлость + дорогая ширина без моно-схлопывания
        if (proxAmount > 0.001f)
        {
            // Чутка скомпрессированный (мягкая опто-подклейка)
            float det = std::max (std::abs (l), std::abs (r));
            float coeff = (det > optoEnvelope ? attCoeff : relCoeff);
            optoEnvelope = coeff * optoEnvelope + (1.0f - coeff) * det;
            const float thresh = 0.35f - 0.14f * proxAmount;
            if (optoEnvelope > thresh)
            {
                float glueGain = std::pow (optoEnvelope / thresh, (1.0f / (1.0f + 1.35f * proxAmount)) - 1.0f);
                l *= glueGain;
                r *= glueGain;
            }

            // Округлый, тёплый аналоговый окрас (мягкая сатурация + лёгкая 2-я гармоника)
            const float drive = 1.0f + 1.25f * proxAmount;
            const float normFactor = 1.0f / std::tanh (drive);
            l = std::tanh (l * drive + 0.035f * proxAmount * l * l) * normFactor;
            r = std::tanh (r * drive + 0.035f * proxAmount * r * r) * normFactor;

            // Широкая стерео-база через чистую Mid/Side матрицу (при сложении в моно Side вычитается в ноль!)
            float mid  = 0.5f * (l + r);
            float side = 0.5f * (l - r);
            side *= (1.0f + 0.45f * proxAmount);
            l = (mid + side) * (1.0f + 0.16f * proxAmount);
            r = (mid - side) * (1.0f + 0.16f * proxAmount);
        }

        // 2. МИНИМУМ (ручка влево): психоакустическое сужение стерео-образа при удалении источника
        if (distAmount > 0.001f)
        {
            float mid  = 0.5f * (l + r);
            float side = 0.5f * (l - r);
            side *= (1.0f - 0.55f * distAmount);
            l = mid + side;
            r = mid - side;
        }

        left[i]  = l;
        right[i] = r;
    }

    {
        const juce::ScopedTryLock stl (pluginLock);
        const int revSec = 3;
        if (stl.isLocked() && sectionActive[revSec])
        {
            for (int slot = 0; slot < pluginsPerSection; ++slot)
            {
                auto& item = rack[revSec][slot];
                if (item.hasPlugin && ! item.bypassed && item.instance != nullptr)
                    item.instance->processBlock (buffer, midiMessages);
            }
        }
    }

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
    vuOutputLevelDb.store (juce::jlimit (-20.0f, 3.0f, juce::Decibels::gainToDecibels (buffer.getMagnitude (0, 0, numSamples) + 1e-6f)));
}
bool PsychoAcousticRackProcessor::loadThirdPartyPlugin (int section, int slot, const juce::PluginDescription& desc)
{
    if (section < 0 || section >= numSections || slot < 0 || slot >= pluginsPerSection) return false;
    if (formatManager.getNumFormats() == 0) formatManager.addDefaultFormats();

    juce::String errorMsg;
    auto instance = formatManager.createPluginInstance (desc, currentSampleRate, currentBlockSize, errorMsg);
    if (instance == nullptr) return false;

    instance->setPlayConfigDetails (getTotalNumInputChannels(), getTotalNumOutputChannels(), currentSampleRate, currentBlockSize);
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
    if (section < 0 || section >= numSections || slot < 0 || slot >= pluginsPerSection) return;
    const juce::ScopedLock sl (pluginLock);
    rack[section][slot].instance.reset();
    rack[section][slot].hasPlugin = false;
    rack[section][slot].bypassed = false;
}

void PsychoAcousticRackProcessor::setPluginBypassed (int section, int slot, bool shouldBypass)
{
    if (section < 0 || section >= numSections || slot < 0 || slot >= pluginsPerSection) return;
    const juce::ScopedLock sl (pluginLock);
    rack[section][slot].bypassed = shouldBypass;
}

void PsychoAcousticRackProcessor::setSectionActive (int section, bool shouldBeActive)
{
    if (section >= 0 && section < numSections) sectionActive[section] = shouldBeActive;
}

static bool isPluginFileSafeToLoadInProcess (const juce::File& pluginBundle)
{
    if (! pluginBundle.exists()) return false;

    // Все Audio Units (.component) macOS читает безопасно без запуска бинарника
    if (pluginBundle.hasFileExtension (".component"))
        return true;

    // Для VST / VST3 проверяем только битую подпись (именно она вызывает SIGKILL в Logic)
           for (int i = 0; i < formatManager.getNumFormats(); ++i)
        {
            auto* fmt = formatManager.getFormat (i);

            // Явно задаём все стандартные папки macOS (если формат не AU)
            juce::FileSearchPath searchPaths = fmt->getDefaultLocationsToSearch();
            if (fmt->getName().containsIgnoreCase ("VST3"))
            {
                searchPaths.add (juce::File ("/Library/Audio/Plug-Ins/VST3"));
                searchPaths.add (juce::File ("~/Library/Audio/Plug-Ins/VST3"));
            }
            else if (fmt->getName().containsIgnoreCase ("VST"))
            {
                searchPaths.add (juce::File ("/Library/Audio/Plug-Ins/VST"));
                searchPaths.add (juce::File ("~/Library/Audio/Plug-Ins/VST"));
            }

            // Для Audio Units findAllTypesForFile с пустой строкой сканирует весь системный реестр macOS!
            if (fmt->getName().containsIgnoreCase ("AudioUnit"))
            {
                juce::OwnedArray<juce::PluginDescription> auFound;
                fmt->findAllTypesForFile (auFound, "");
                for (auto* desc : auFound)
                    knownPluginList.addType (*desc);
                continue;
            }

            auto files = fmt->searchPathsForPlugins (searchPaths, true, true);
            for (const auto& filePath : files)
            {
                if (! isPluginFileSafeToLoadInProcess (juce::File (filePath)))
                {
                    knownPluginList.addToBlacklist (filePath);
                    continue;
                }
                juce::OwnedArray<juce::PluginDescription> found;
                knownPluginList.scanAndAddFile (filePath, true, found, *fmt);
            }
        }


        auto cacheDir = getPresetsDirectory();
        cacheDir.createDirectory();
        auto cacheFile     = cacheDir.getChildFile ("ScannedPluginsCache.xml");
        auto blacklistFile = cacheDir.getChildFile ("BlacklistedPlugins.txt");

          blacklistFile.deleteFile();
        knownPluginList.clear();


              for (int i = 0; i < formatManager.getNumFormats(); ++i)
        {
            auto* fmt = formatManager.getFormat (i);
            juce::PluginDirectoryScanner dirScanner (knownPluginList, *fmt, fmt->getDefaultLocationsToSearch(), true, juce::File());

            while (true)
            {
                juce::String nextFile = dirScanner.getNextPluginFileThatWillBeScanned();
                if (nextFile.isEmpty())
                    break;

                if (! isPluginFileSafeToLoadInProcess (juce::File (nextFile)))
                {
                    knownPluginList.addToBlacklist (nextFile);
                    blacklistFile.appendText (nextFile + "\n");
                    juce::String dummy;
                    dirScanner.scanNextFile (false, dummy);
                    continue;
                }

                juce::String name;
                if (! dirScanner.scanNextFile (true, name))
                    break;
            }
        }


        if (auto xml = knownPluginList.createXml())
            xml->writeTo (cacheFile);

        if (onFinished)
            onFinished();
    });
}




juce::XmlElement PsychoAcousticRackProcessor::createFullStateXml() 
{
    juce::XmlElement root ("PSYCHO_ACOUSTIC_RACK_STATE");
    if (auto paramXml = apvts.copyState().createXml()) root.addChildElement (paramXml.release());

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
                if (auto descXml = rack[sec][slot].description.createXml()) slotEl->addChildElement (descXml.release());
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
    if (auto xml = getXmlFromBinary (data, sizeInBytes)) restoreFullStateFromXml (*xml);
}

juce::File PsychoAcousticRackProcessor::getPresetsDirectory() const
{
    auto dir = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("Application Support/PsychoAcousticRack/Presets");
    if (! dir.exists()) dir.createDirectory();
    return dir;
}

void PsychoAcousticRackProcessor::reloadPresetsFromDisk()
{
    userPresets.clear();
    RackPreset initPreset;
    initPreset.name = "01. Init — Clean Rack";
    initPreset.stateXml = createFullStateXml();
    userPresets.add (initPreset);

    auto files = getPresetsDirectory().findChildFiles (juce::File::findFiles, false, "*.xml");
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
    createFullStateXml().writeTo (getPresetsDirectory().getChildFile (cleanName + ".xml"));
    reloadPresetsFromDisk();
    for (int i = 0; i < userPresets.size(); ++i)
        if (userPresets[i].name == cleanName) { currentPresetIndex = i; break; }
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
const juce::String PsychoAcousticRackProcessor::getProgramName (int index) { return (index >= 0 && index < userPresets.size()) ? userPresets[index].name : "Init"; }
void PsychoAcousticRackProcessor::changeProgramName (int, const juce::String&) {}
juce::AudioProcessorEditor* PsychoAcousticRackProcessor::createEditor() { return new PsychoAcousticRackEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new PsychoAcousticRackProcessor(); }
