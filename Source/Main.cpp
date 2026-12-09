/*
    VST Launcher
    ------------
    One small Windows app that turns VST3 plugins into standalone programs.

    How it works:
      * Run "VST Launcher.exe" on its own -> it scans your VST3 folders and shows a list.
        Tick the plugins you want and press "Create standalones": it puts one .exe per
        plugin next to itself (e.g. "TAL-NoiseMaker.exe") and writes standalones.ini.
      * Each of those .exe files is the same launcher; it looks up its own file name in
        standalones.ini and opens that plugin with audio output, every MIDI keyboard
        (e.g. a Roland FP-10 over USB) and an on-screen keyboard.
      * You can also drag a .vst3 onto VST Launcher.exe, or run: "VST Launcher.exe" "C:\path\Plugin.vst3"

    Settings live in %APPDATA%\VST Launcher:
      audio-settings.xml  shared audio/MIDI device settings
      States\<name>.state the plugin's sound/settings, saved when you close it
      Windows\<name>.txt  window position
*/

#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>

#include <map>

namespace
{
//==============================================================================
// Colours / look
const juce::Colour bgColour      { 0xff17171c };
const juce::Colour panelColour   { 0xff22222a };
const juce::Colour accentColour  { 0xff7c5cff };
const juce::Colour textColour    { 0xffe8e8f0 };
const juce::Colour dimTextColour { 0xff8a8a99 };

class LauncherLookAndFeel : public juce::LookAndFeel_V4
{
public:
    LauncherLookAndFeel()
    {
        setColourScheme ({ bgColour, panelColour, panelColour, dimTextColour, textColour,
                           accentColour, juce::Colours::white, accentColour, textColour });
        setColour (juce::TextButton::buttonColourId, panelColour.brighter (0.08f));
        setColour (juce::TextButton::buttonOnColourId, accentColour);
        setColour (juce::ToggleButton::tickColourId, accentColour);
        setColour (juce::ResizableWindow::backgroundColourId, bgColour);
        setColour (juce::ScrollBar::thumbColourId, accentColour.withAlpha (0.6f));
    }
};

//==============================================================================
// Paths
juce::File getExeFile()       { return juce::File::getSpecialLocation (juce::File::currentExecutableFile); }

// Everything lives in Documents\VST Standalones, wherever VST Launcher.exe was started from
// (e.g. straight out of a zip or the Downloads folder).
juce::File getStandalonesDir()
{
    auto d = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("VST Standalones");
    d.createDirectory();
    return d;
}

// A standalone reads the standalones.ini next to it; older setups elsewhere keep working.
juce::File getMapFile()
{
    auto sibling = getExeFile().getSiblingFile ("standalones.ini");
    return sibling.existsAsFile() ? sibling : getStandalonesDir().getChildFile ("standalones.ini");
}

juce::File getDataDir()
{
    auto d = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("VST Launcher");
    d.createDirectory();
    return d;
}

juce::File getAudioSettingsFile()            { return getDataDir().getChildFile ("audio-settings.xml"); }
juce::File getStateFile (const juce::String& n)  { auto d = getDataDir().getChildFile ("States");  d.createDirectory(); return d.getChildFile (juce::File::createLegalFileName (n) + ".state"); }
juce::File getWindowFile (const juce::String& n) { auto d = getDataDir().getChildFile ("Windows"); d.createDirectory(); return d.getChildFile (juce::File::createLegalFileName (n) + ".txt"); }

//==============================================================================
// standalones.ini : one line per plugin, "Name<TAB>C:\path\to\Plugin.vst3"
std::map<juce::String, juce::String> readMap()
{
    std::map<juce::String, juce::String> m;
    juce::StringArray lines;
    lines.addLines (getMapFile().loadFileAsString());

    for (auto& line : lines)
    {
        auto name = line.upToFirstOccurrenceOf ("\t", false, false).trim();
        auto path = line.fromFirstOccurrenceOf ("\t", false, false).trim();
        if (name.isNotEmpty() && path.isNotEmpty())
            m[name.toLowerCase()] = path;
    }
    return m;
}

bool writeMapEntries (const juce::StringArray& names, const juce::StringArray& paths)
{
    const auto mapFile = getStandalonesDir().getChildFile ("standalones.ini");
    // Keep entries from earlier runs, overwrite those with the same name.
    std::map<juce::String, std::pair<juce::String, juce::String>> all;
    juce::StringArray lines;
    lines.addLines (mapFile.loadFileAsString());

    for (auto& line : lines)
    {
        auto name = line.upToFirstOccurrenceOf ("\t", false, false).trim();
        auto path = line.fromFirstOccurrenceOf ("\t", false, false).trim();
        if (name.isNotEmpty() && path.isNotEmpty())
            all[name.toLowerCase()] = { name, path };
    }

    for (int i = 0; i < names.size(); ++i)
        all[names[i].toLowerCase()] = { names[i], paths[i] };

    juce::StringArray out;
    for (auto& kv : all)
        out.add (kv.second.first + "\t" + kv.second.second);

    return mapFile.replaceWithText (out.joinIntoString ("\r\n") + "\r\n");
}

//==============================================================================
// Makes "dest" another copy of this launcher. Tries a hard link first (no extra disk space,
// and updating VST Launcher.exe updates every standalone), falls back to a normal copy.
bool makeLauncherCopy (const juce::File& dest, const juce::File& exe = getExeFile())
{
    if (dest == exe)
        return true;

    if (dest.existsAsFile() && ! dest.deleteFile())
        return false;

   #if JUCE_WINDOWS
    {
        juce::DynamicLibrary kernel32;
        if (kernel32.open ("kernel32.dll"))
        {
            using CreateHardLinkFn = int (__stdcall*) (const wchar_t*, const wchar_t*, void*);
            if (auto fn = (CreateHardLinkFn) kernel32.getFunction ("CreateHardLinkW"))
                if (fn (dest.getFullPathName().toWideCharPointer(),
                        exe.getFullPathName().toWideCharPointer(), nullptr) != 0)
                    return true;
        }
    }
   #endif

    return exe.copyFileTo (dest);
}

//==============================================================================
struct FoundPlugin
{
    juce::String name, path;
    bool selected = true;
    bool needsLicense = false;
};

juce::Array<FoundPlugin> scanForPlugins (juce::AudioPluginFormatManager& formats)
{
    std::map<juce::String, FoundPlugin> found;

    for (auto* format : formats.getFormats())
    {
        auto locations = format->getDefaultLocationsToSearch();
        if (locations.getNumPaths() == 0)
            continue;

        // This only walks folders; it does not load any plugin, so it can't crash on a bad one.
        for (auto& id : format->searchPathsForPlugins (locations, true, true))
        {
            juce::File f (id);
            FoundPlugin p;
            p.name = f.getFileNameWithoutExtension().trim();
            p.path = f.getFullPathName();

            // Spectrasonics instruments only run with a purchased, authorized license.
            p.needsLicense = p.path.containsIgnoreCase ("Spectrasonics");
            p.selected = ! p.needsLicense;

            auto key = p.name.toLowerCase();
            if (p.name.isNotEmpty() && found.find (key) == found.end())
                found[key] = p;
        }
    }

    juce::Array<FoundPlugin> result;
    for (auto& kv : found)
        result.add (kv.second);
    return result;
}

//==============================================================================
// DECKSTUDIO (Stream Deck) remote control.
// Messages on MIDI channel 16 are commands for the launcher, everything else goes to the plugin:
//   CC 29 (value > 0)  next preset        CC 28 (value > 0)  previous preset
//   Program Change n   preset number n+1
// "Presets" are the plugin's own program list if it has one, otherwise the .vlpreset files saved
// with the "Save preset" button (Documents\VST Standalones\Presets\<name>), in name order.
class MidiRouter : public juce::MidiInputCallback
{
public:
    explicit MidiRouter (juce::MidiInputCallback& pluginInput) : next (pluginInput) {}

    std::function<void (int delta)> onStep;     // called on the message thread
    std::function<void (int index)> onSelect;

    void handleIncomingMidiMessage (juce::MidiInput* source, const juce::MidiMessage& m) override
    {
        if (m.getChannel() == 16)
        {
            if (m.isController() && (m.getControllerNumber() == 29 || m.getControllerNumber() == 28))
            {
                if (m.getControllerValue() > 0)
                {
                    const int delta = m.getControllerNumber() == 29 ? 1 : -1;
                    juce::MessageManager::callAsync ([f = onStep, delta] { if (f) f (delta); });
                }
                return;
            }
            if (m.isProgramChange())
            {
                const int index = m.getProgramChangeNumber();
                juce::MessageManager::callAsync ([f = onSelect, index] { if (f) f (index); });
                return;
            }
        }
        next.handleIncomingMidiMessage (source, m);
    }

private:
    juce::MidiInputCallback& next;
};

//==============================================================================
//  PLAYER : hosts one plugin
//==============================================================================
class PlayerComponent : public juce::Component,
                        private juce::ChangeListener,
                        private juce::Timer
{
public:
    PlayerComponent (std::unique_ptr<juce::AudioPluginInstance> instance, const juce::String& displayName)
        : plugin (std::move (instance)), name (displayName)
    {
        // Only the main stereo bus: multi-output instruments would otherwise waste CPU.
        plugin->disableNonMainBuses();

        restorePluginState();
        setUpAudioAndMidi();

        // Toolbar
        titleLabel.setText (name, juce::dontSendNotification);
        titleLabel.setFont (juce::FontOptions (15.0f, juce::Font::bold));
        titleLabel.setColour (juce::Label::textColourId, textColour);
        addAndMakeVisible (titleLabel);

        for (auto* b : { &audioButton, &keysButton, &loadButton, &saveButton, &panicButton })
            addAndMakeVisible (b);

        audioButton.onClick = [this] { showAudioSettings(); };
        keysButton .onClick = [this] { setKeyboardVisible (! keyboard.isVisible()); };
        loadButton .onClick = [this] { loadPreset(); };
        saveButton .onClick = [this] { savePreset(); };
        panicButton.onClick = [this] { panic(); };

        audioButton.setTooltip ("Choose your sound output, buffer size and MIDI keyboards");
        keysButton .setTooltip ("Show or hide the on-screen keyboard (your computer keys A-K play it too)");
        panicButton.setTooltip ("Stop all stuck notes");

        // On-screen keyboard feeds the same MIDI stream as the hardware keyboards.
        keyboardState.addListener (&player.getMidiMessageCollector());
        keyboard.setKeyWidth (22.0f);
        keyboard.setLowestVisibleKey (36);
        addChildComponent (keyboard);

        // Plugin window
        editor.reset (plugin->hasEditor() ? plugin->createEditorAndMakeActive() : nullptr);
        if (editor == nullptr)
            editor = std::make_unique<juce::GenericAudioProcessorEditor> (*plugin);

        addAndMakeVisible (*editor);

        const bool noMidiHardware = juce::MidiInput::getAvailableDevices().isEmpty();
        keyboard.setVisible (plugin->acceptsMidi() && noMidiHardware);
        keysButton.setEnabled (plugin->acceptsMidi());
        keysButton.setToggleState (keyboard.isVisible(), juce::dontSendNotification);

        updateSizeFromEditor();
        startTimer (60 * 1000); // autosave the sound once a minute, in case of a crash
    }

    ~PlayerComponent() override
    {
        stopTimer();
        savePluginState();

        deviceManager.removeChangeListener (this);
        deviceManager.removeAudioCallback (&player);
        portWatcher.stopTimer();
        router.onStep = nullptr;
        router.onSelect = nullptr;
        deviceManager.removeMidiInputDeviceCallback ({}, &router);
        keyboardState.removeListener (&player.getMidiMessageCollector());
        player.setProcessor (nullptr);
        deviceManager.closeAudioDevice();

        // The editor must go before the plugin.
        if (editor != nullptr)
            removeChildComponent (editor.get());
        editor = nullptr;
        plugin = nullptr;
    }

    bool isEditorResizable() const   { return editor != nullptr && editor->isResizable(); }
    juce::String getAudioError() const { return audioError; }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (bgColour);
        g.setColour (panelColour);
        g.fillRect (getLocalBounds().removeFromTop (toolbarHeight));
    }

    void resized() override
    {
        auto r = getLocalBounds();

        auto bar = r.removeFromTop (toolbarHeight).reduced (6, 5);
        panicButton.setBounds (bar.removeFromRight (64));  bar.removeFromRight (4);
        saveButton .setBounds (bar.removeFromRight (96));  bar.removeFromRight (4);
        loadButton .setBounds (bar.removeFromRight (96));  bar.removeFromRight (4);
        keysButton .setBounds (bar.removeFromRight (84));  bar.removeFromRight (4);
        audioButton.setBounds (bar.removeFromRight (104)); bar.removeFromRight (6);
        titleLabel .setBounds (bar);

        if (keyboard.isVisible())
            keyboard.setBounds (r.removeFromBottom (keyboardHeight));

        if (editor != nullptr)
        {
            const juce::ScopedValueSetter<bool> svs (layingOutEditor, true);

            if (editor->isResizable() && ! sizingFromEditor)
                editor->setBounds (r);
            else
                editor->setTopLeftPosition (r.getX() + juce::jmax (0, (r.getWidth() - editor->getWidth()) / 2), r.getY());
        }
    }

    void childBoundsChanged (juce::Component* child) override
    {
        // The plugin changed its own window size (e.g. a bigger view was chosen inside it).
        if (child == editor.get() && ! layingOutEditor)
            updateSizeFromEditor();
    }

    void savePluginState()
    {
        juce::MemoryBlock mb;
        plugin->getStateInformation (mb);
        if (mb.getSize() > 0)
            getStateFile (name).replaceWithData (mb.getData(), mb.getSize());
    }

private:
    static constexpr int toolbarHeight  = 38;
    static constexpr int keyboardHeight = 72;
    static constexpr int minWidth       = 560;

    void updateSizeFromEditor()
    {
        if (editor == nullptr)
            return;

        const juce::ScopedValueSetter<bool> svs (sizingFromEditor, true);
        setSize (juce::jmax (minWidth, editor->getWidth()),
                 toolbarHeight + editor->getHeight() + (keyboard.isVisible() ? keyboardHeight : 0));
        resized();
    }

    void setKeyboardVisible (bool shouldShow)
    {
        keyboard.setVisible (shouldShow);
        keysButton.setToggleState (shouldShow, juce::dontSendNotification);
        updateSizeFromEditor();
        resized();

        if (shouldShow)
            keyboard.grabKeyboardFocus();
    }

    void setUpAudioAndMidi()
    {
        const int ins  = plugin->getTotalNumInputChannels() > 0 ? 2 : 0;
        const int outs = 2;

        std::unique_ptr<juce::XmlElement> saved;
        if (getAudioSettingsFile().existsAsFile())
            saved = juce::XmlDocument::parse (getAudioSettingsFile());

        audioError = deviceManager.initialise (ins, outs, saved.get(), true);

        // First run: switch on every MIDI keyboard that is plugged in.
        if (saved == nullptr)
            for (auto& d : juce::MidiInput::getAvailableDevices())
                deviceManager.setMidiInputDeviceEnabled (d.identifier, true);

        enableDeckStudioPorts();

        player.setProcessor (plugin.get());
        deviceManager.addAudioCallback (&player);
        router.onStep   = [safe = juce::Component::SafePointer<PlayerComponent> (this)] (int d) { if (safe) safe->stepPreset (d); };
        router.onSelect = [safe = juce::Component::SafePointer<PlayerComponent> (this)] (int i) { if (safe) safe->selectPreset (i); };
        deviceManager.addMidiInputDeviceCallback ({}, &router); // {} = all enabled MIDI inputs
        deviceManager.addChangeListener (this);

        // loopMIDI may be started after the standalone: keep looking for the DeckStudio port.
        portWatcher.callback = [this] { enableDeckStudioPorts(); };
        portWatcher.startTimer (2000);
    }

    // The Stream Deck plugin sends on a loopMIDI port named "DeckStudio". Always listen to it,
    // even when the shared audio settings were saved before that port existed.
    void enableDeckStudioPorts()
    {
        for (auto& d : juce::MidiInput::getAvailableDevices())
            if (d.name.containsIgnoreCase ("deckstudio") && ! d.name.containsIgnoreCase ("mcu")
                && ! deviceManager.isMidiInputDeviceEnabled (d.identifier))
                deviceManager.setMidiInputDeviceEnabled (d.identifier, true);
    }

    juce::Array<juce::File> presetFiles() const
    {
        auto files = presetFolder().findChildFiles (juce::File::findFiles, false, "*.vlpreset");
        std::sort (files.begin(), files.end(), [] (const juce::File& a, const juce::File& b)
                   { return a.getFileName().compareNatural (b.getFileName()) < 0; });
        return files;
    }

    // Your own saved presets always win: many plugins (ZENOLOGY among them) report a program
    // list that doesn't actually change the sound.
    void stepPreset (int delta)
    {
        const int n = presetFiles().size();
        if (n > 0)
            return selectPreset (presetIndex < 0 ? (delta > 0 ? 0 : n - 1) : ((presetIndex + delta) % n + n) % n);

        const int programs = plugin->getNumPrograms();
        if (programs > 1)
            return selectPreset (((plugin->getCurrentProgram() + delta) % programs + programs) % programs);

        showPreset ("no presets saved yet - use Save preset");
    }

    void selectPreset (int index)
    {
        auto files = presetFiles();
        if (files.isEmpty())
        {
            const int programs = plugin->getNumPrograms();
            if (programs <= 1)
                return showPreset ("no presets saved yet - use Save preset");
            index = juce::jlimit (0, programs - 1, index);
            plugin->setCurrentProgram (index);
            return showPreset (juce::String (index + 1) + "/" + juce::String (programs) + "  " + plugin->getProgramName (index));
        }
        presetIndex = juce::jlimit (0, files.size() - 1, index);
        juce::MemoryBlock mb;
        if (files[presetIndex].loadFileAsData (mb) && mb.getSize() > 0)
            plugin->setStateInformation (mb.getData(), (int) mb.getSize());
        showPreset (juce::String (presetIndex + 1) + "/" + juce::String (files.size()) + "  "
                    + files[presetIndex].getFileNameWithoutExtension());
    }

    void showPreset (const juce::String& text)
    {
        titleLabel.setText (name + "   -   " + text, juce::dontSendNotification);
    }

    void timerCallback() override { savePluginState(); }

    void changeListenerCallback (juce::ChangeBroadcaster*) override
    {
        if (auto xml = deviceManager.createStateXml())
            xml->writeTo (getAudioSettingsFile());
    }

    void showAudioSettings()
    {
        auto* selector = new juce::AudioDeviceSelectorComponent (deviceManager,
                                                                 0, plugin->getTotalNumInputChannels() > 0 ? 2 : 0,
                                                                 2, 2,
                                                                 true,  // MIDI inputs
                                                                 false, // MIDI output
                                                                 true,  // stereo pairs
                                                                 false);
        selector->setSize (520, 460);

        juce::DialogWindow::LaunchOptions o;
        o.content.setOwned (selector);
        o.dialogTitle = "Audio / MIDI settings";
        o.dialogBackgroundColour = bgColour;
        o.escapeKeyTriggersCloseButton = true;
        o.useNativeTitleBar = true;
        o.resizable = true;
        o.componentToCentreAround = this;
        o.launchAsync();
    }

    void restorePluginState()
    {
        auto f = getStateFile (name);
        juce::MemoryBlock mb;
        if (f.existsAsFile() && f.loadFileAsData (mb) && mb.getSize() > 0)
            plugin->setStateInformation (mb.getData(), (int) mb.getSize());
    }

    juce::File presetFolder() const
    {
        auto d = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                    .getChildFile ("VST Standalones").getChildFile ("Presets")
                    .getChildFile (juce::File::createLegalFileName (name));
        d.createDirectory();
        return d;
    }

    void savePreset()
    {
        chooser = std::make_unique<juce::FileChooser> ("Save preset", presetFolder(), "*.vlpreset");
        chooser->launchAsync (juce::FileBrowserComponent::saveMode
                                | juce::FileBrowserComponent::canSelectFiles
                                | juce::FileBrowserComponent::warnAboutOverwriting,
                              [this] (const juce::FileChooser& fc)
                              {
                                  auto f = fc.getResult();
                                  if (f == juce::File())
                                      return;

                                  juce::MemoryBlock mb;
                                  plugin->getStateInformation (mb);
                                  f.withFileExtension ("vlpreset").replaceWithData (mb.getData(), mb.getSize());
                              });
    }

    void loadPreset()
    {
        chooser = std::make_unique<juce::FileChooser> ("Load preset", presetFolder(), "*.vlpreset");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& fc)
                              {
                                  juce::MemoryBlock mb;
                                  auto f = fc.getResult();
                                  if (f.existsAsFile() && f.loadFileAsData (mb) && mb.getSize() > 0)
                                      plugin->setStateInformation (mb.getData(), (int) mb.getSize());
                              });
    }

    void panic()
    {
        keyboardState.allNotesOff (0);
        auto& collector = player.getMidiMessageCollector();
        const auto now = juce::Time::getMillisecondCounterHiRes() * 0.001;

        for (int ch = 1; ch <= 16; ++ch)
        {
            collector.addMessageToQueue (juce::MidiMessage::controllerEvent (ch, 64, 0).withTimeStamp (now)); // sustain off
            collector.addMessageToQueue (juce::MidiMessage::allNotesOff (ch).withTimeStamp (now));
            collector.addMessageToQueue (juce::MidiMessage::allSoundOff (ch).withTimeStamp (now));
        }
    }

    std::unique_ptr<juce::AudioPluginInstance> plugin;
    juce::String name, audioError;

    juce::AudioDeviceManager deviceManager;
    juce::AudioProcessorPlayer player;
    MidiRouter router { player };
    struct PortWatcher : juce::Timer
    {
        std::function<void()> callback;
        void timerCallback() override { if (callback) callback(); }
    } portWatcher;
    int presetIndex = -1;
    juce::MidiKeyboardState keyboardState;
    juce::MidiKeyboardComponent keyboard { keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard };

    juce::Label titleLabel;
    juce::TextButton audioButton { "Audio / MIDI" }, keysButton { "Keyboard" },
                     loadButton { "Load preset" }, saveButton { "Save preset" }, panicButton { "Panic" };

    std::unique_ptr<juce::AudioProcessorEditor> editor;
    std::unique_ptr<juce::FileChooser> chooser;
    bool layingOutEditor = false, sizingFromEditor = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PlayerComponent)
};

//==============================================================================
//  BUILDER : scans plugins and creates the per-plugin .exe files
//==============================================================================
class BuilderComponent : public juce::Component
{
public:
    explicit BuilderComponent (juce::AudioPluginFormatManager& fm) : formats (fm)
    {
        heading.setText ("Make standalone apps from your plugins", juce::dontSendNotification);
        heading.setFont (juce::FontOptions (20.0f, juce::Font::bold));
        heading.setColour (juce::Label::textColourId, textColour);
        addAndMakeVisible (heading);

        info.setText ("Tick the plugins you want, then press Create. Each one becomes its own .exe in:\n"
                        + getStandalonesDir().getFullPathName(),
                      juce::dontSendNotification);
        info.setColour (juce::Label::textColourId, dimTextColour);
        addAndMakeVisible (info);

        viewport.setViewedComponent (&listHolder, false);
        viewport.setScrollBarsShown (true, false);
        addAndMakeVisible (viewport);

        for (auto* b : { &allButton, &noneButton, &addButton, &rescanButton, &createButton })
            addAndMakeVisible (b);

        createButton.setColour (juce::TextButton::buttonColourId, accentColour);

        allButton   .onClick = [this] { setAll (true); };
        noneButton  .onClick = [this] { setAll (false); };
        rescanButton.onClick = [this] { rescan(); };
        addButton   .onClick = [this] { addPluginFile(); };
        createButton.onClick = [this] { createStandalones(); };

        status.setColour (juce::Label::textColourId, dimTextColour);
        addAndMakeVisible (status);

        setSize (720, 620);
        rescan();
    }

    void paint (juce::Graphics& g) override { g.fillAll (bgColour); }

    void resized() override
    {
        auto r = getLocalBounds().reduced (16);
        heading.setBounds (r.removeFromTop (30));
        info.setBounds (r.removeFromTop (44));
        r.removeFromTop (6);

        status.setBounds (r.removeFromBottom (24));
        auto buttons = r.removeFromBottom (36);
        r.removeFromBottom (8);

        createButton.setBounds (buttons.removeFromRight (190));
        buttons.removeFromRight (8);
        for (auto* b : { &allButton, &noneButton, &rescanButton, &addButton })
        {
            b->setBounds (buttons.removeFromLeft (b == &addButton ? 130 : 96));
            buttons.removeFromLeft (6);
        }

        viewport.setBounds (r);
        layoutRows();
    }

private:
    struct Row : public juce::Component
    {
        Row (FoundPlugin& p, std::function<void()> onOpen) : plugin (p)
        {
            tick.setButtonText (p.name + (p.needsLicense ? "   (needs a purchased license)" : ""));
            tick.setToggleState (p.selected, juce::dontSendNotification);
            tick.setTooltip (p.path);
            tick.onClick = [this] { plugin.selected = tick.getToggleState(); };
            addAndMakeVisible (tick);

            open.onClick = std::move (onOpen);
            open.setTooltip ("Try this plugin now without creating anything");
            addAndMakeVisible (open);
        }

        void resized() override
        {
            auto r = getLocalBounds().reduced (4, 2);
            open.setBounds (r.removeFromRight (60));
            tick.setBounds (r);
        }

        void paint (juce::Graphics& g) override
        {
            g.setColour (panelColour.withAlpha (0.5f));
            g.fillRoundedRectangle (getLocalBounds().reduced (1).toFloat(), 4.0f);
        }

        FoundPlugin& plugin;
        juce::ToggleButton tick;
        juce::TextButton open { "Open" };
    };

    void rescan()
    {
        plugins = scanForPlugins (formats);

        // Remember plugins that were added by hand earlier.
        for (auto& kv : readMap())
        {
            bool known = false;
            for (auto& p : plugins)
                known = known || p.path.equalsIgnoreCase (kv.second);

            if (! known && juce::File (kv.second).exists())
            {
                FoundPlugin p;
                p.name = juce::File (kv.second).getFileNameWithoutExtension();
                p.path = kv.second;
                plugins.add (p);
            }
        }

        rebuildRows();
        status.setText (juce::String (plugins.size()) + " VST3 plugins found.", juce::dontSendNotification);
    }

    void rebuildRows()
    {
        rows.clear();
        for (auto& p : plugins)
        {
            auto path = p.path;
            auto* row = rows.add (new Row (p, [path] { getExeFile().startAsProcess ("\"" + path + "\""); }));
            listHolder.addAndMakeVisible (row);
        }
        layoutRows();
    }

    void layoutRows()
    {
        const int rowH = 32;
        const int w = viewport.getMaximumVisibleWidth();
        listHolder.setSize (w, juce::jmax (1, rows.size() * rowH));
        for (int i = 0; i < rows.size(); ++i)
            rows[i]->setBounds (0, i * rowH, w, rowH);
    }

    void setAll (bool on)
    {
        for (auto* r : rows)
        {
            r->plugin.selected = on;
            r->tick.setToggleState (on, juce::dontSendNotification);
        }
    }

    void addPluginFile()
    {
        chooser = std::make_unique<juce::FileChooser> ("Choose a VST3 plugin",
                                                       juce::File ("C:\\Program Files\\Common Files\\VST3"),
                                                       "*.vst3");
        chooser->launchAsync (juce::FileBrowserComponent::openMode
                                | juce::FileBrowserComponent::canSelectFiles
                                | juce::FileBrowserComponent::canSelectDirectories,
                              [this] (const juce::FileChooser& fc)
                              {
                                  auto f = fc.getResult();
                                  if (! f.exists())
                                      return;

                                  FoundPlugin p;
                                  p.name = f.getFileNameWithoutExtension();
                                  p.path = f.getFullPathName();
                                  plugins.add (p);
                                  rebuildRows();
                              });
    }

    void createStandalones()
    {
        juce::StringArray names, paths, failed;
        auto dir = getStandalonesDir();

        // Put (or update) VST Launcher.exe itself in that folder, then link every standalone to it.
        auto launcher = dir.getChildFile ("VST Launcher.exe");
        if (launcher != getExeFile())
        {
            if (launcher.existsAsFile())
                launcher.deleteFile();
            if (! launcher.existsAsFile())
                getExeFile().copyFileTo (launcher);
        }
        const auto source = launcher.existsAsFile() ? launcher : getExeFile();

        for (auto& p : plugins)
        {
            if (! p.selected)
                continue;

            auto exeName = juce::File::createLegalFileName (p.name);
            auto dest = dir.getChildFile (exeName + ".exe");

            if (makeLauncherCopy (dest, source))
            {
                names.add (exeName);
                paths.add (p.path);
            }
            else
            {
                failed.add (p.name);
            }
        }

        const bool mapOk = writeMapEntries (names, paths);

        juce::String msg = "Created " + juce::String (names.size()) + " standalone apps in\n" + dir.getFullPathName() + ".";
        if (! failed.isEmpty())
            msg << "\n\nCouldn't create: " << failed.joinIntoString (", ") << " (is that app open right now?)";
        if (! mapOk)
            msg << "\n\nCouldn't write standalones.ini. Is the folder read-only?";

        status.setText ("Created " + juce::String (names.size()) + " apps.", juce::dontSendNotification);

        juce::AlertWindow::showAsync (juce::MessageBoxOptions()
                                          .withIconType (failed.isEmpty() && mapOk ? juce::MessageBoxIconType::InfoIcon
                                                                                   : juce::MessageBoxIconType::WarningIcon)
                                          .withTitle ("Done")
                                          .withMessage (msg)
                                          .withButton ("Open folder", 1)
                                          .withButton ("Close", 0),
                                      [dir] (int result)
                                      {
                                          if (result == 1)
                                              dir.startAsProcess();
                                      });
    }

    juce::AudioPluginFormatManager& formats;
    juce::Array<FoundPlugin> plugins;
    juce::OwnedArray<Row> rows;

    juce::Label heading, info, status;
    juce::Viewport viewport;
    juce::Component listHolder;
    juce::TextButton allButton { "Select all" }, noneButton { "Select none" },
                     addButton { "Add plugin file..." }, rescanButton { "Rescan" },
                     createButton { "Create standalones" };
    std::unique_ptr<juce::FileChooser> chooser;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BuilderComponent)
};

//==============================================================================
class MainWindow : public juce::DocumentWindow
{
public:
    MainWindow (const juce::String& title, juce::Component* content, bool canResize, const juce::String& stateKeyIn)
        : DocumentWindow (title, bgColour, DocumentWindow::minimiseButton | DocumentWindow::closeButton),
          stateKey (stateKeyIn)
    {
        setUsingNativeTitleBar (true);
        setContentOwned (content, true);
        setResizable (canResize, false);

        auto saved = stateKey.isNotEmpty() ? getWindowFile (stateKey).loadFileAsString().trim() : juce::String();
        if (saved.isEmpty() || ! restoreWindowStateFromString (saved))
            centreWithSize (getWidth(), getHeight());

        // Window state also stores the size; let the plugin decide its size again.
        if (auto* c = getContentComponent())
            setContentComponentSize (c->getWidth(), c->getHeight());

        setVisible (true);
    }

    ~MainWindow() override
    {
        if (stateKey.isNotEmpty())
            getWindowFile (stateKey).replaceWithText (getWindowStateAsString());

        clearContentComponent(); // deletes the player, which saves the plugin's sound
    }

    void closeButtonPressed() override
    {
        juce::JUCEApplication::getInstance()->systemRequestedQuit();
    }

private:
    juce::String stateKey;
};

//==============================================================================
class LoadingComponent : public juce::Component
{
public:
    explicit LoadingComponent (const juce::String& n) : name (n) { setSize (360, 110); }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (bgColour);
        g.setColour (textColour);
        g.setFont (juce::FontOptions (16.0f));
        g.drawFittedText ("Loading " + name + "...", getLocalBounds(), juce::Justification::centred, 2);
    }

private:
    juce::String name;
};

} // namespace

//==============================================================================
class VSTLauncherApplication : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override    { return JUCE_APPLICATION_NAME_STRING; }
    const juce::String getApplicationVersion() override { return JUCE_APPLICATION_VERSION_STRING; }
    bool moreThanOneInstanceAllowed() override          { return true; }

    void initialise (const juce::String&) override
    {
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        juce::addDefaultFormatsToManager (formats);

        juce::String pluginPath, pluginName;

        // 1) A plugin passed on the command line or dropped onto the .exe
        for (auto arg : getCommandLineParameterArray())
        {
            arg = arg.unquoted().trim();
            juce::File f (arg);
            if (arg.endsWithIgnoreCase (".vst3") && f.exists())
            {
                pluginPath = f.getFullPathName();
                pluginName = f.getFileNameWithoutExtension();
                break;
            }
        }

        // 2) This .exe's own name, looked up in standalones.ini
        if (pluginPath.isEmpty())
        {
            auto exeName = getExeFile().getFileNameWithoutExtension();
            auto map = readMap();
            auto it = map.find (exeName.toLowerCase());
            if (it != map.end())
            {
                pluginPath = it->second;
                pluginName = exeName;
            }
        }

        if (pluginPath.isEmpty())
            openBuilder();
        else
            openPlayer (pluginName, pluginPath);
    }

    void shutdown() override
    {
        mainWindow = nullptr;
        loadingWindow = nullptr;
        juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
    }

    void systemRequestedQuit() override { quit(); }
    void anotherInstanceStarted (const juce::String&) override {}

private:
    void openBuilder()
    {
        mainWindow = std::make_unique<MainWindow> ("VST Launcher", new BuilderComponent (formats), true, juce::String());
    }

    void openPlayer (const juce::String& name, const juce::String& path)
    {
        loadingWindow = std::make_unique<MainWindow> (name, new LoadingComponent (name), false, juce::String());

        // Give the loading window a moment to paint, then load (some plugins take a few seconds).
        juce::Timer::callAfterDelay (120, [this, name, path] { loadPlugin (name, path); });
    }

    void loadPlugin (const juce::String& name, const juce::String& path)
    {
        if (! juce::File (path).exists())
            return fail (name, "The plugin file isn't there any more:\n" + path
                                 + "\n\nRun VST Launcher.exe and press Create again.");

        juce::OwnedArray<juce::PluginDescription> types;
        for (auto* format : formats.getFormats())
            if (format->fileMightContainThisPluginType (path))
                format->findAllTypesForFile (types, path);

        if (types.isEmpty())
            return fail (name, "This file couldn't be opened as a VST3 plugin:\n" + path);

        juce::String error;
        auto instance = formats.createPluginInstance (*types[0], 48000.0, 512, error);
        if (instance == nullptr)
            return fail (name, "The plugin failed to load.\n\n" + error);

        auto* player = new PlayerComponent (std::move (instance), name);
        const bool resizable = player->isEditorResizable();
        const auto audioError = player->getAudioError();

        loadingWindow = nullptr;
        mainWindow = std::make_unique<MainWindow> (name, player, resizable, name);

        if (audioError.isNotEmpty())
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Audio device problem",
                                                    audioError + "\n\nClick \"Audio / MIDI\" to pick another output.");
    }

    void fail (const juce::String& name, const juce::String& message)
    {
        loadingWindow = nullptr;
        juce::AlertWindow::showAsync (juce::MessageBoxOptions()
                                          .withIconType (juce::MessageBoxIconType::WarningIcon)
                                          .withTitle (name)
                                          .withMessage (message)
                                          .withButton ("OK", 1),
                                      [] (int) { juce::JUCEApplication::getInstance()->systemRequestedQuit(); });
    }

    LauncherLookAndFeel lookAndFeel;
    juce::AudioPluginFormatManager formats;
    std::unique_ptr<MainWindow> mainWindow, loadingWindow;
};

START_JUCE_APPLICATION (VSTLauncherApplication)
