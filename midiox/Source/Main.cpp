/*
    MIDIOX - workstation, milestone 1
    Four VST3 instrument layers played together from any MIDI keyboard,
    each with its own volume and mute, into a master fader.

    Self-check:  "MIDIOX.exe" --selftest "C:\path\Instrument.vst3"
    loads the instrument into all four layers offline, plays a note and checks
    that sound comes out, and that muting every layer silences it. Exit code 0 = pass.
*/

#include "MainComponent.h"
#include "Scanner.h"

#include <iostream>

namespace
{
juce::File sessionFile()        { return Library::dataDir().getChildFile ("session.xml"); }
juce::File audioSettingsFile()  { return Library::dataDir().getChildFile ("audio-settings.xml"); }

// Octave/transpose stage: shifts notes, and a note-off still finds its note after the shift changes.
bool transposeWorks()
{
    MidiTransposeNode t;
    t.prepareToPlay (48000.0, 512);
    juce::AudioBuffer<float> none;
    juce::MidiBuffer m;

    t.semitones = 12;
    m.addEvent (juce::MidiMessage::noteOn (1, 60, 0.8f), 0);
    t.processBlock (none, m);
    const auto on = (*m.begin()).getMessage();

    t.semitones = 0;
    m.clear();
    m.addEvent (juce::MidiMessage::noteOff (1, 60), 0);
    t.processBlock (none, m);
    const auto off = (*m.begin()).getMessage();

    return on.isNoteOn() && on.getNoteNumber() == 72 && off.isNoteOff() && off.getNoteNumber() == 72;
}

// Automatic categories for real plugin names.
bool categoriesWork()
{
    auto cats = [] (const char* name, bool instrument = true)
    {
        juce::PluginDescription d;
        d.name = name;
        d.isInstrument = instrument;
        d.category = instrument ? "Instrument" : "Fx";
        return categories::classify (d);
    };
    struct Case { const char* name; const char* must; const char* mustNot; bool instrument; };
    const Case cases[] {
        { "Keyscape", "Keyboards/Electric Pianos", "", true },
        { "TAL-NoiseMaker", "Synthesizers/Virtual Analog", "", true },
        { "Harp Pro", "Guitars & Strings/Harp", "Synthesizers/Arpeggiators", true },
        { "MODO BASS 2", "Bass/Electric Bass", "", true },
        { "BBC Symphony Orchestra (64 Bit)", "Orchestral", "", true },
        { "Kontakt 8", "Samplers & Players/Samplers", "Keyboards", true },
        { "DSK ChoirZ", "Vocals & Choir/Choirs", "", true },
        { "Prototype Dusty Felts", "Keyboards/Upright Pianos", "", true },
        { "Serum2", "Synthesizers/Wavetable", "", true },
        { "ValhallaVintageVerb", "Mixing & Processing/Reverbs", "", false },
        { "Some Unknown Thing", "", "Keyboards", true },
    };
    bool ok = true;
    for (auto& c : cases)
    {
        const auto got = cats (c.name, c.instrument);
        const bool pass = (juce::String (c.must).isEmpty() || got.contains (c.must))
                          && (juce::String (c.mustNot).isEmpty() || ! got.contains (c.mustNot));
        if (! pass)
            std::cerr << "selftest: category FAIL " << c.name << " -> " << got.joinIntoString (", ") << "\n";
        ok = ok && pass;
    }
    return ok;
}

int runSelfTest (const juce::String& path)
{
    if (! categoriesWork())
        return 1;
    std::cout << "selftest: categories ok\n";

    if (! transposeWorks())
    {
        std::cerr << "selftest: transpose FAIL\n";
        return 1;
    }
    std::cout << "selftest: transpose ok\n";

    Library library;
    Engine engine (library.formats);

    juce::OwnedArray<juce::PluginDescription> types;
    for (auto* f : library.formats.getFormats())
        if (f->fileMightContainThisPluginType (path))
            f->findAllTypesForFile (types, path);

    if (types.isEmpty())
    {
        std::cerr << "selftest: not a VST3 plugin: " << path << "\n";
        return 2;
    }

    constexpr double sr = 48000.0;
    constexpr int bs = 512;
    engine.graph.setPlayConfigDetails (0, 2, sr, bs);
    engine.graph.prepareToPlay (sr, bs);

    for (int i = 0; i < Engine::numLayers; ++i)
    {
        juce::String error;
        if (! engine.loadLayer (i, *types[0], error))
        {
            std::cerr << "selftest: layer " << i + 1 << " failed: " << error << "\n";
            return 1;
        }
    }

    juce::AudioBuffer<float> buffer (2, bs);
    juce::MidiBuffer midi;
    auto render = [&] (int blocks)
    {
        float peak = 0.0f;
        for (int b = 0; b < blocks; ++b)
        {
            buffer.clear();
            engine.graph.processBlock (buffer, midi);
            midi.clear();
            peak = juce::jmax (peak, buffer.getMagnitude (0, 0, bs), buffer.getMagnitude (1, 0, bs));
        }
        return peak;
    };

    midi.addEvent (juce::MidiMessage::noteOn (1, 60, 0.8f), 0);
    const float playing = render (40);

    for (int i = 0; i < Engine::numLayers; ++i)
        engine.layer (i).gainNode().setMuted (true);
    render (20);                      // let the 30 ms fade finish
    const float muted = render (5);

    engine.graph.releaseResources();

    std::cout << "selftest: 4 layers loaded, peak playing " << playing << ", peak muted " << muted << "\n";
    const bool pass = playing > 0.001f && muted < 1.0e-5f;
    std::cout << (pass ? "selftest: PASS\n" : "selftest: FAIL\n");
    return pass ? 0 : 1;
}
} // namespace

//==============================================================================
class MidioxApplication : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override    { return "MIDIOX"; }
    const juce::String getApplicationVersion() override { return "0.1.0"; }
    bool moreThanOneInstanceAllowed() override          { return true; } // the plugin scanner runs copies of this app

    void initialise (const juce::String&) override
    {
        auto args = getCommandLineParameterArray();
        if (args.size() >= 3 && args[0] == "--scan-one")
        {
            setApplicationReturnValue (Scanner::scanOne (args[1].unquoted(), juce::File (args[2].unquoted())));
            quit();
            return;
        }
        if (args.size() >= 2 && args[0] == "--selftest")
        {
            setApplicationReturnValue (runSelfTest (args[1].unquoted()));
            quit();
            return;
        }

        library = std::make_unique<Library>();
        prefs   = std::make_unique<categories::Prefs> (*library);
        scanner = std::make_unique<Scanner> (*library);
        engine  = std::make_unique<Engine> (library->formats);

        auto deviceXml = juce::XmlDocument::parse (audioSettingsFile());
        engine->start (deviceXml.get());

        juce::StringArray problems;
        auto session = juce::XmlDocument::parse (sessionFile());
        if (session != nullptr)
            problems = engine->restoreSession (*session);

        window = std::make_unique<Window> (*engine, *library, *prefs, *scanner);
        if (session != nullptr)
            window->main().restoreUi (*session);

        if (engine->audioError.isNotEmpty())
            problems.add ("Audio: " + engine->audioError);
        if (! problems.isEmpty())
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Some things didn't load",
                                                    problems.joinIntoString ("\n"));

        scanner->start(); // the cached library is already showing; this only looks for changes
        autosave.fn = [this] { save(); };
        autosave.startTimer (2 * 60 * 1000);
    }

    void shutdown() override
    {
        autosave.stopTimer();
        if (scanner != nullptr)
            scanner->cancel();
        if (engine != nullptr)
        {
            save();
            window = nullptr;     // closes plugin editors before plugins go away
            engine->stop();
            engine = nullptr;
        }
        scanner = nullptr;
        prefs = nullptr;
        library = nullptr;
    }

    void systemRequestedQuit() override { quit(); }

private:
    void save()
    {
        if (auto xml = engine->saveSession())
        {
            if (window != nullptr)
                window->main().saveUi (*xml);
            xml->writeTo (sessionFile());
        }
        if (auto xml = engine->devices.createStateXml())
            xml->writeTo (audioSettingsFile());
    }

    class Window : public juce::DocumentWindow
    {
    public:
        Window (Engine& e, Library& l, categories::Prefs& p, Scanner& s)
            : DocumentWindow ("MIDIOX", midiox::colours::void_, DocumentWindow::allButtons)
        {
            setUsingNativeTitleBar (true);
            setContentOwned (new midiox::MainComponent (e, l, p, s), true);
            setResizable (true, false);
            setResizeLimits (1280, 820, 10000, 10000);
            centreWithSize (getWidth(), getHeight());
            setVisible (true);
        }

        midiox::MainComponent& main() { return *static_cast<midiox::MainComponent*> (getContentComponent()); }
        void closeButtonPressed() override { juce::JUCEApplication::getInstance()->systemRequestedQuit(); }
    };

    struct Autosave : juce::Timer
    {
        std::function<void()> fn;
        void timerCallback() override { fn(); }
    };

    std::unique_ptr<Library> library;
    std::unique_ptr<categories::Prefs> prefs;
    std::unique_ptr<Scanner> scanner;
    std::unique_ptr<Engine> engine;
    std::unique_ptr<Window> window;
    Autosave autosave;
};

START_JUCE_APPLICATION (MidioxApplication)
