#include "PluginEditor.h"
#include "BinaryData.h"

static const char* const devServerUrl = "http://localhost:5173";

static juce::WebBrowserComponent::Options makeOptions (juce::WebComboBoxRelay& engineRelay,
                                                       juce::WebSliderRelay& pitchRelay,
                                                       juce::WebToggleButtonRelay& formantRelay,
                                                       juce::WebBrowserComponent::ResourceProvider provider)
{
    return juce::WebBrowserComponent::Options {}
        .withBackend (juce::WebBrowserComponent::Options::Backend::webview2)
        .withWinWebView2Options (juce::WebBrowserComponent::Options::WinWebView2 {}
            .withUserDataFolder (juce::File::getSpecialLocation (juce::File::tempDirectory)
                                     .getChildFile ("ShiftKey-webview2"))
            .withBackgroundColour (juce::Colours::black))
        .withNativeIntegrationEnabled()
        .withOptionsFrom (engineRelay)
        .withOptionsFrom (pitchRelay)
        .withOptionsFrom (formantRelay)
        .withNativeFunction ("getVersion",
            [] (const juce::Array<juce::var>&, juce::WebBrowserComponent::NativeFunctionCompletion complete)
            {
                complete (juce::String (JucePlugin_Name) + " " + JucePlugin_VersionString);
            })
        .withResourceProvider (std::move (provider), juce::String (devServerUrl));
}

ShiftKeyEditor::ShiftKeyEditor (ShiftKeyProcessor& p)
    : AudioProcessorEditor (p),
      processor (p),
      web (makeOptions (engineRelay, pitchRelay, formantRelay, getResource)),
      engineAttachment (*p.apvts.getParameter ("engine"), engineRelay, p.apvts.undoManager),
      pitchAttachment (*p.apvts.getParameter ("pitch"), pitchRelay, p.apvts.undoManager),
      formantAttachment (*p.apvts.getParameter ("formant"), formantRelay, p.apvts.undoManager)
{
    addAndMakeVisible (web);
   #if SK_DEV_SERVER
    web.goToURL (devServerUrl);
   #else
    web.goToURL (juce::WebBrowserComponent::getResourceProviderRoot());
   #endif
    setSize (480, 320);
    startTimerHz (15);
}

void ShiftKeyEditor::resized()
{
    web.setBounds (getLocalBounds());
}

void ShiftKeyEditor::timerCallback()
{
    const auto count = processor.noteOnCount.load();
    if (count == lastReportedCount)
        return;
    lastReportedCount = count;

    auto* obj = new juce::DynamicObject();
    obj->setProperty ("note", processor.lastNote.load());
    obj->setProperty ("count", count);
    web.emitEventIfBrowserIsVisible ("midi", juce::var (obj));
}

std::optional<juce::WebBrowserComponent::Resource> ShiftKeyEditor::getResource (const juce::String& url)
{
    const auto path = (url == "/") ? juce::String ("index.html")
                                   : url.fromFirstOccurrenceOf ("/", false, false);
    const auto ext = path.fromLastOccurrenceOf (".", false, false).toLowerCase();

    static const std::map<juce::String, const char*> mime {
        { "html", "text/html" }, { "js", "text/javascript" }, { "css", "text/css" },
        { "json", "application/json" }, { "svg", "image/svg+xml" }, { "png", "image/png" } };

    int size = 0;
    const auto resourceName = path.replaceCharacters (".-/", "___");
    if (const auto* data = BinaryData::getNamedResource (resourceName.toRawUTF8(), size))
    {
        const auto* bytes = reinterpret_cast<const std::byte*> (data);
        return juce::WebBrowserComponent::Resource { std::vector<std::byte> (bytes, bytes + size),
                                                     mime.count (ext) ? mime.at (ext) : "application/octet-stream" };
    }
    return std::nullopt;
}
