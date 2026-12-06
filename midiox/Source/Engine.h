#pragma once

#include "GainNode.h"
#include "MidiTranspose.h"

#include <juce_audio_utils/juce_audio_utils.h>

#include <set>

// Audio engine: one AudioProcessorGraph shared by everything.
//
//   MIDI in -> transpose -+--> layer 1 plugin --> layer 1 gain --+
//             +--> layer 2 plugin --> layer 2 gain --+--> master gain --> audio out
//             +--> layer 3 ...                       |
//             +--> layer 4 ...  --------------------+
//
// All layers get all MIDI for now (key/velocity zones come with the layer studio).
class Engine : private juce::ChangeListener
{
public:
    static constexpr int numLayers = 4;
    using Node = juce::AudioProcessorGraph::Node;

    struct Layer
    {
        Node::Ptr plugin, gain;
        juce::PluginDescription desc;

        bool isLoaded() const                     { return plugin != nullptr; }
        GainNode& gainNode() const                { return *static_cast<GainNode*> (gain->getProcessor()); }
        juce::AudioPluginInstance* instance() const
        {
            return plugin != nullptr ? static_cast<juce::AudioPluginInstance*> (plugin->getProcessor()) : nullptr;
        }
    };

    explicit Engine (juce::AudioPluginFormatManager& f) : formats (f)
    {
        using IO = juce::AudioProcessorGraph::AudioGraphIOProcessor;

        // Channel counts must be set before the I/O nodes are added; the player updates them later.
        graph.setPlayConfigDetails (0, 2, 48000.0, 512);

        midiIn   = graph.addNode (std::make_unique<IO> (IO::midiInputNode));
        midiOut  = graph.addNode (std::make_unique<IO> (IO::midiOutputNode));
        audioOut = graph.addNode (std::make_unique<IO> (IO::audioOutputNode));
        master   = graph.addNode (std::make_unique<GainNode>());
        transpose = graph.addNode (std::make_unique<MidiTransposeNode>());
        masterGain().tap = &masterTap;

        const int midiCh = juce::AudioProcessorGraph::midiChannelIndex;
        graph.addConnection ({ { midiIn->nodeID, midiCh }, { transpose->nodeID, midiCh } });

        for (int ch = 0; ch < 2; ++ch)
            graph.addConnection ({ { master->nodeID, ch }, { audioOut->nodeID, ch } });

        for (auto& l : layers)
        {
            l.gain = graph.addNode (std::make_unique<GainNode>());
            for (int ch = 0; ch < 2; ++ch)
                graph.addConnection ({ { l.gain->nodeID, ch }, { master->nodeID, ch } });
        }

        keyboardForwarder.collector = &player.getMidiMessageCollector();
        keyboardState.addListener (&keyboardForwarder);
        monitor.keyboard = &keyboardState;
    }

    ~Engine() override
    {
        stop();
        keyboardState.removeListener (&keyboardForwarder);
    }

    //==============================================================================
    void start (const juce::XmlElement* savedDeviceState)
    {
        audioError = devices.initialise (0, 2, savedDeviceState, true);

        for (auto& d : juce::MidiInput::getAvailableDevices())
        {
            if (savedDeviceState == nullptr)
                devices.setMidiInputDeviceEnabled (d.identifier, true); // first run: every keyboard on
            seenMidi.insert (d.identifier);
            presentMidi.insert (d.identifier);
        }

        player.setProcessor (&graph);
        devices.addAudioCallback (&player);
        devices.addMidiInputDeviceCallback ({}, &player);   // {} = every enabled input
        devices.addMidiInputDeviceCallback ({}, &monitor);
        devices.addChangeListener (this);
        updateMidiOutput();

        midiWatcher = juce::MidiDeviceListConnection::make ([this] { midiDevicesChanged(); });
        running = true;
    }

    void stop()
    {
        if (! running)
            return;

        running = false;
        midiWatcher.reset();
        devices.removeChangeListener (this);
        devices.removeMidiInputDeviceCallback ({}, &monitor);
        devices.removeMidiInputDeviceCallback ({}, &player);
        devices.removeAudioCallback (&player);
        player.setProcessor (nullptr);
        devices.closeAudioDevice();
    }

    //==============================================================================
    // Message thread. Creates the plugin and swaps it into the layer. Returns false with a reason on failure.
    bool loadLayer (int index, const juce::PluginDescription& desc, juce::String& error)
    {
        const double sr = graph.getSampleRate() > 0 ? graph.getSampleRate() : 48000.0;
        const int bs    = graph.getBlockSize()  > 0 ? graph.getBlockSize()  : 512;

        auto instance = formats.createPluginInstance (desc, sr, bs, error);
        if (instance == nullptr)
        {
            if (error.isEmpty())
                error = "The plugin couldn't be created.";
            return false;
        }

        instance->disableNonMainBuses(); // multi-out instruments: main stereo pair only
        const int outs = instance->getTotalNumOutputChannels();
        if (outs == 0)
        {
            error = desc.name + " has no audio output, so it can't be played as an instrument.";
            return false;
        }

        clearLayer (index);

        auto& l = layers[(size_t) index];
        l.plugin = graph.addNode (std::move (instance));
        if (l.plugin == nullptr)
        {
            error = "The audio engine couldn't add " + desc.name + ".";
            return false;
        }

        l.desc = desc;
        const int midi = juce::AudioProcessorGraph::midiChannelIndex;
        graph.addConnection ({ { transpose->nodeID, midi }, { l.plugin->nodeID, midi } });
        graph.addConnection ({ { l.plugin->nodeID, midi }, { midiOut->nodeID, midi } }); // ignored if it makes no MIDI

        for (int ch = 0; ch < 2; ++ch) // mono instruments feed both sides
            graph.addConnection ({ { l.plugin->nodeID, outs >= 2 ? ch : 0 }, { l.gain->nodeID, ch } });

        return true;
    }

    void clearLayer (int index)
    {
        auto& l = layers[(size_t) index];
        if (l.plugin != nullptr)
            graph.removeNode (l.plugin->nodeID);

        l.plugin = nullptr;
        l.desc = {};
    }

    int numLoaded() const
    {
        int n = 0;
        for (auto& l : layers)
            n += l.isLoaded() ? 1 : 0;
        return n;
    }

    //==============================================================================
    // Session = what's loaded in each layer, its sound, volume and mute. Message thread.
    std::unique_ptr<juce::XmlElement> saveSession() const
    {
        auto xml = std::make_unique<juce::XmlElement> ("MIDIOXSession");
        xml->setAttribute ("masterGain", (double) masterGain().getGain());

        for (int i = 0; i < numLayers; ++i)
        {
            auto& l = layers[(size_t) i];
            auto* e = xml->createNewChildElement ("Layer");
            e->setAttribute ("index", i);
            e->setAttribute ("gain", (double) l.gainNode().getGain());
            e->setAttribute ("muted", l.gainNode().isMuted());

            if (auto* inst = l.instance())
            {
                e->addChildElement (l.desc.createXml().release());
                juce::MemoryBlock mb;
                inst->getStateInformation (mb);
                e->setAttribute ("state", mb.toBase64Encoding());
            }
        }
        return xml;
    }

    juce::StringArray restoreSession (const juce::XmlElement& xml)
    {
        juce::StringArray problems;
        masterGain().setGain ((float) xml.getDoubleAttribute ("masterGain", 1.0));

        for (auto* e : xml.getChildWithTagNameIterator ("Layer"))
        {
            const int i = e->getIntAttribute ("index", -1);
            if (! juce::isPositiveAndBelow (i, numLayers))
                continue;

            auto& l = layers[(size_t) i];
            l.gainNode().setGain ((float) e->getDoubleAttribute ("gain", 1.0));
            l.gainNode().setMuted (e->getBoolAttribute ("muted"));

            juce::PluginDescription desc;
            auto* descXml = e->getChildByName ("PLUGIN");
            if (descXml == nullptr || ! desc.loadFromXml (*descXml))
                continue;

            juce::String error;
            if (! loadLayer (i, desc, error))
            {
                problems.add ("Layer " + juce::String (i + 1) + ", " + desc.name + ": " + error);
                continue;
            }

            juce::MemoryBlock mb;
            if (mb.fromBase64Encoding (e->getStringAttribute ("state")) && mb.getSize() > 0)
                l.instance()->setStateInformation (mb.getData(), (int) mb.getSize());
        }
        return problems;
    }

    //==============================================================================
    GainNode& masterGain() const      { return *static_cast<GainNode*> (master->getProcessor()); }
    void setTranspose (int semitones) { static_cast<MidiTransposeNode*> (transpose->getProcessor())->semitones.store (semitones); }
    SampleTap masterTap;
    Layer& layer (int i)              { return layers[(size_t) i]; }
    juce::uint32 midiEventCount() const { return monitor.count.load(); }

    juce::StringArray enabledMidiInputNames() const
    {
        juce::StringArray names;
        for (auto& d : juce::MidiInput::getAvailableDevices())
            if (devices.isMidiInputDeviceEnabled (d.identifier))
                names.add (d.name);
        return names;
    }

    juce::AudioPluginFormatManager& formats;
    juce::AudioDeviceManager devices;
    juce::AudioProcessorGraph graph;
    juce::AudioProcessorPlayer player;
    juce::MidiKeyboardState keyboardState;   // drawn by the on-screen keyboard
    juce::String audioError;

private:
    // Hardware MIDI: counts events and lights up the on-screen keyboard. MIDI thread.
    struct Monitor : juce::MidiInputCallback
    {
        void handleIncomingMidiMessage (juce::MidiInput*, const juce::MidiMessage& m) override
        {
            count.fetch_add (1);
            if (keyboard != nullptr)
                keyboard->processNextMidiEvent (m);
        }

        juce::MidiKeyboardState* keyboard = nullptr;
        std::atomic<juce::uint32> count { 0 };
    };

    // On-screen keyboard -> engine. Hardware notes also land in keyboardState (to light keys),
    // so only notes played on the message thread (mouse / computer keys) are forwarded.
    struct KeyboardForwarder : juce::MidiKeyboardState::Listener
    {
        void handleNoteOn (juce::MidiKeyboardState*, int ch, int note, float vel) override
        {
            if (fromUi())
                collector->addMessageToQueue (juce::MidiMessage::noteOn (ch, note, vel).withTimeStamp (now()));
        }

        void handleNoteOff (juce::MidiKeyboardState*, int ch, int note, float vel) override
        {
            if (fromUi())
                collector->addMessageToQueue (juce::MidiMessage::noteOff (ch, note, vel).withTimeStamp (now()));
        }

        static double now() { return juce::Time::getMillisecondCounterHiRes() * 0.001; }
        static bool fromUi()
        {
            auto* mm = juce::MessageManager::getInstanceWithoutCreating();
            return mm != nullptr && mm->isThisTheMessageThread();
        }

        juce::MidiMessageCollector* collector = nullptr;
    };

    void changeListenerCallback (juce::ChangeBroadcaster*) override { updateMidiOutput(); }

    void updateMidiOutput() { player.setMidiOutput (devices.getDefaultMidiOutput()); }

    // A keyboard was plugged in or out. New keyboards are switched on; one that comes back
    // after being unplugged is reopened (AudioDeviceManager doesn't do that by itself).
    void midiDevicesChanged()
    {
        std::set<juce::String> now;
        for (auto& d : juce::MidiInput::getAvailableDevices())
        {
            now.insert (d.identifier);
            if (presentMidi.count (d.identifier) > 0)
                continue;

            const bool neverSeen = seenMidi.insert (d.identifier).second;
            if (neverSeen || devices.isMidiInputDeviceEnabled (d.identifier))
            {
                devices.setMidiInputDeviceEnabled (d.identifier, false);
                devices.setMidiInputDeviceEnabled (d.identifier, true);
            }
        }
        presentMidi = std::move (now);
    }

    Node::Ptr midiIn, midiOut, audioOut, master, transpose;
    std::array<Layer, numLayers> layers;

    Monitor monitor;
    KeyboardForwarder keyboardForwarder;
    juce::MidiDeviceListConnection midiWatcher;
    std::set<juce::String> seenMidi, presentMidi;
    bool running = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Engine)
};
