#include "PluginEditor.h"
#include "BinaryData.h"

static const char* const devServerUrl = "http://localhost:5173";

using layout::obj;

static auto params (ShiftKeyProcessor& p)
{
    std::vector<juce::RangedAudioParameter*> out;
    for (auto* a : p.getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (a)) out.push_back (r);
    return out;
}

static float valueOf (const juce::RangedAudioParameter& p) { return p.convertFrom0to1 (p.getValue()); }

ShiftKeyEditor::ShiftKeyEditor (ShiftKeyProcessor& p)
    : AudioProcessorEditor (p),
      processor (p),
      web (juce::WebBrowserComponent::Options {}
          .withBackend (juce::WebBrowserComponent::Options::Backend::webview2)
          .withWinWebView2Options (juce::WebBrowserComponent::Options::WinWebView2 {}
              .withUserDataFolder (juce::File::getSpecialLocation (juce::File::tempDirectory)
                                       .getChildFile ("ShiftKey-webview2"))
              .withBackgroundColour (juce::Colours::black))
          .withNativeIntegrationEnabled()
          .withEventListener ("sk", [this] (const juce::var& m) { handle (m); })
          .withNativeFunction ("getVersion",
              [] (const juce::Array<juce::var>&, juce::WebBrowserComponent::NativeFunctionCompletion complete)
              {
                  complete (juce::String (JucePlugin_Name) + " " + JucePlugin_VersionString);
              })
          // Ticket 17: WebView2 keeps Win32 focus in its own process; hand it back so keys reach the host.
          .withNativeFunction ("releaseFocus",
              [this] (const juce::Array<juce::var>&, juce::WebBrowserComponent::NativeFunctionCompletion complete)
              {
                  if (auto* peer = getPeer()) peer->grabFocus();
                  complete ({});
              })
          .withResourceProvider (getResource, juce::String (devServerUrl)))
{
    processor.onLayoutChanged = [this] (const juce::String& reason)
    {
        if (reason == "update")   // UI's own edit: it already has the Layout
            send ("layout.history", obj ({ { "canUndo", processor.canUndo() }, { "canRedo", processor.canRedo() } }));
        else
        {
            if (reason == "learn")
            {
                const auto& l = processor.lastLearn;
                send ("learn.bound", obj ({ { "block", l.from }, { "note", l.to }, { "replaced", l.replaced } }));
                send ("learn.state", obj ({ { "block", -1 } }));
            }
            send ("layout.changed", obj ({ { "reason", reason }, { "layout", processor.getLayout() },
                                           { "canUndo", processor.canUndo() }, { "canRedo", processor.canRedo() } }));
        }
    };
    addAndMakeVisible (web);
   #if SK_DEV_SERVER
    web.goToURL (devServerUrl);
   #else
    web.goToURL (juce::WebBrowserComponent::getResourceProviderRoot());
   #endif
    setSize (480, 320);
    startTimerHz (15);
}

ShiftKeyEditor::~ShiftKeyEditor() { processor.onLayoutChanged = nullptr; }

void ShiftKeyEditor::resized()
{
    web.setBounds (getLocalBounds());
}

void ShiftKeyEditor::send (const juce::String& type, juce::var payload)
{
    payload.getDynamicObject()->setProperty ("type", type);
    web.emitEventIfBrowserIsVisible ("sk", payload);
}

juce::var ShiftKeyEditor::library() const
{
    juce::StringArray layouts;
    for (auto& f : ShiftKeyProcessor::presetDir ("Layouts").findChildFiles (juce::File::findFiles, false, "*.json"))
        layouts.add (f.getFileNameWithoutExtension());
    layouts.sortNatural();
    juce::Array<juce::var> shapes;
    for (auto& f : ShiftKeyProcessor::presetDir ("Shapes").findChildFiles (juce::File::findFiles, false, "*.json"))
        if (auto s = layout::sanitiseShape (juce::JSON::parse (f), f.getFileNameWithoutExtension()); s.isObject())
            shapes.add (s);
    return obj ({ { "layouts", layouts }, { "shapes", shapes }, { "factoryShapes", layout::factoryShapes() } });
}

juce::var ShiftKeyEditor::stateFull()
{
    auto* values = new juce::DynamicObject();
    auto* info = new juce::DynamicObject();
    for (auto* p : params (processor))
    {
        const auto id = p->getParameterID();
        values->setProperty (id, sentParams[id] = valueOf (*p));
        auto i = obj ({ { "name", p->getName (64) }, { "min", p->getNormalisableRange().start },
                        { "max", p->getNormalisableRange().end }, { "default", p->convertFrom0to1 (p->getDefaultValue()) },
                        { "automatable", p->isAutomatable() } });
        if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (p))
            i.getDynamicObject()->setProperty ("choices", c->choices);
        info->setProperty (id, i);
    }
    return obj ({ { "params", values }, { "paramInfo", info }, { "layout", processor.getLayout() },
                  { "learn", processor.learnBlock.load() }, { "canUndo", processor.canUndo() },
                  { "canRedo", processor.canRedo() }, { "library", library() } });
}

void ShiftKeyEditor::loadLayoutFile (const juce::File& f, const juce::String& reason)
{
    const auto v = juce::JSON::parse (f);
    if (! v.isObject())
        return send ("error", obj ({ { "message", "Can't read " + f.getFullPathName() } }));
    processor.setLayout (v, reason);
}

void ShiftKeyEditor::choose (bool save, const juce::File& initial, std::function<void (const juce::File&)> done)
{
    using FB = juce::FileBrowserComponent;
    chooser = std::make_unique<juce::FileChooser> (save ? "Export" : "Import", initial, "*.json");
    chooser->launchAsync ((save ? FB::saveMode | FB::warnAboutOverwriting : FB::openMode) | FB::canSelectFiles,
                          [done] (const juce::FileChooser& fc)
                          {
                              if (const auto f = fc.getResult(); f != juce::File())
                                  done (f);
                          });
}

void ShiftKeyEditor::handle (const juce::var& m)
{
    const auto type = m["type"].toString();
    auto* p = dynamic_cast<juce::RangedAudioParameter*> (processor.apvts.getParameter (m["id"].toString()));
    const auto fileName = [] (const juce::var& name, const char* fallback)
    {
        const auto n = juce::File::createLegalFileName (name.toString().trim());   // no path tricks from the page
        return (n.isEmpty() ? juce::String (fallback) : n) + ".json";
    };

    if (type == "ui.ready")
        send ("state.full", stateFull());
    else if (type == "param.set" && p != nullptr)
        p->setValueNotifyingHost (p->convertTo0to1 ((float) (double) m["value"]));
    else if (type == "param.gesture" && p != nullptr)
        (bool) m["begin"] ? p->beginChangeGesture() : p->endChangeGesture();
    else if (type == "layout.update")
        processor.setLayout (m["layout"], "update");
    else if (type == "layout.undo")
        processor.undoLayout();
    else if (type == "layout.redo")
        processor.redoLayout();
    else if (type == "layout.loadPreset")
        loadLayoutFile (ShiftKeyProcessor::presetDir ("Layouts").getChildFile (fileName (m["name"], "Untitled")), "preset");
    else if (type == "layout.import")
        choose (false, ShiftKeyProcessor::presetDir ("Layouts"), [this] (const juce::File& f) { loadLayoutFile (f, "import"); });
    else if (type == "layout.export")
    {
        auto l = layout::sanitise (processor.getLayout());   // fresh copy
        if (m["name"].isString()) l.getDynamicObject()->setProperty ("name", m["name"]);
        choose (true, ShiftKeyProcessor::presetDir ("Layouts").getChildFile (fileName (m["name"], "Untitled")),
                [this, l] (const juce::File& f)
                {
                    f.withFileExtension ("json").replaceWithText (juce::JSON::toString (l));
                    send ("library", library());
                });
    }
    else if (type == "shape.import")
        choose (false, ShiftKeyProcessor::presetDir ("Shapes"), [this, fileName] (const juce::File& f)
        {
            auto s = layout::sanitiseShape (juce::JSON::parse (f), f.getFileNameWithoutExtension());
            if (! s.isObject())
                return send ("error", obj ({ { "message", "Not a Shape: " + f.getFullPathName() } }));
            s.getDynamicObject()->setProperty ("version", 1);
            ShiftKeyProcessor::presetDir ("Shapes").getChildFile (fileName (s["name"], "Shape")).replaceWithText (juce::JSON::toString (s));
            send ("library", library());
        });
    else if (type == "shape.export")
    {
        auto s = layout::sanitiseShape (m["shape"], "shape");
        if (! s.isObject()) return;
        s.getDynamicObject()->setProperty ("version", 1);
        choose (true, ShiftKeyProcessor::presetDir ("Shapes").getChildFile (fileName (s["name"], "Shape")),
                [this, s] (const juce::File& f)
                {
                    f.withFileExtension ("json").replaceWithText (juce::JSON::toString (s));
                    send ("library", library());
                });
    }
    else if (type == "learn.arm" || type == "learn.cancel")
    {
        processor.learnBlock = type == "learn.arm" ? juce::jlimit (-1, 127, (int) m["block"]) : -1;
        send ("learn.state", obj ({ { "block", processor.learnBlock.load() } }));
    }
}

void ShiftKeyEditor::timerCallback()
{
    // Host automation / param changes -> UI. Polled at 15 Hz: thread-safe, no listener plumbing.
    for (auto* p : params (processor))
    {
        const auto id = p->getParameterID();
        const auto v = valueOf (*p);
        if (auto it = sentParams.find (id); it == sentParams.end() || it->second != v)
        {
            sentParams[id] = v;
            send ("param.changed", obj ({ { "id", id }, { "value", v } }));
        }
    }

    // Playback feed from the audio thread: MIDI events (FIFO), pitch on change.
    while (processor.midiFifo.getNumReady() > 0)
    {
        const auto r = processor.midiFifo.read (1);
        const int v = processor.midiEvents[r.startIndex1];
        if (v < 0) send ("midi.allNotesOff");
        else send ("midi.note", obj ({ { "note", v & 127 }, { "on", (v >> 8 & 1) != 0 }, { "bound", (v >> 9 & 1) != 0 } }));
    }
    const float semis = processor.uiSemis.load(), pos = processor.uiPos.load();
    const int block = processor.uiBlock.load();
    if (semis != sentSemis || pos != sentPos || block != sentBlock)
    {
        sentSemis = semis; sentPos = pos; sentBlock = block;
        send ("pitch", obj ({ { "semis", semis }, { "block", block }, { "pos", pos } }));
    }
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
