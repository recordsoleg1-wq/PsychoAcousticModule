#include "PluginEditor.h"
#include "BinaryData.h"

PsychoAcousticModuleAudioProcessorEditor::PsychoAcousticModuleAudioProcessorEditor (PsychoAcousticModuleAudioProcessor& p)
    : AudioProcessorEditor (&p),
      audioProcessor (p),
      webView (juce::WebBrowserComponent::Options{}
                   .withWinWebView2Options (juce::WebBrowserComponent::Options::WinWebView2{}
                                                .withUserDataFolder (juce::File::getSpecialLocation (juce::File::tempDirectory)))
                   .withNativeFunction ("setParam", [this] (const juce::Array<juce::var>& args, juce::WebBrowserComponent::NativeFunctionCompletion completion)
                   {
                       if (args.size() >= 2)
                       {
                           auto paramId = args.toString();
                           float val = static_cast<float> (args);
                           if (auto* param = audioProcessor.apvts.getParameter (paramId))
                               param->setValueNotifyingHost (param->convertTo0to1 (val));
                       }
                       completion ({});
                   })
                   .withResourceProvider ([] (const auto& url) -> std::optional<juce::WebBrowserComponent::Resource>
                   {
                       if (url == "/" || url == "/index.html")
                       {
                           std::vector<std::byte> bytes (
                               reinterpret_cast<const std::byte*> (BinaryData::index_html),
                               reinterpret_cast<const std::byte*> (BinaryData::index_html) + BinaryData::index_htmlSize);
                           return juce::WebBrowserComponent::Resource { std::move (bytes), "text/html" };
                       }
                       return std::nullopt;
                   })),
      inputAttach  (*audioProcessor.apvts.getParameter ("inputGain"), inputRelay),
      voxAttach    (*audioProcessor.apvts.getParameter ("voxSize"), voxRelay),
      autoAttach   (*audioProcessor.apvts.getParameter ("autoGain"), autoRelay),
      outputAttach (*audioProcessor.apvts.getParameter ("outputGain"), outputRelay)
{
    addAndMakeVisible (webView);
    webView.goToURL (juce::WebBrowserComponent::getResourceProviderRoot());

    setSize (1020, 540);
    setResizable (false, false);
    startTimerHz (30);
}

PsychoAcousticModuleAudioProcessorEditor::~PsychoAcousticModuleAudioProcessorEditor()
{
    stopTimer();
}

void PsychoAcousticModuleAudioProcessorEditor::timerCallback()
{
    float inDb  = audioProcessor.inputLevelDb.load();
    float outDb = audioProcessor.outputLevelDb.load();

    juce::String js = "if (window.updateMetersFromCpp) { window.updateMetersFromCpp("
                      + juce::String (inDb, 2) + ", " + juce::String (outDb, 2) + "); }";
    webView.evaluateJavascript (js, nullptr);
}

void PsychoAcousticModuleAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff121316));
}

void PsychoAcousticModuleAudioProcessorEditor::resized()
{
    webView.setBounds (getLocalBounds());
}
