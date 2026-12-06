#pragma once

#include "Panels.h"
#include "Browser.h"

namespace midiox
{
//==============================================================================
class PluginWindow : public juce::DocumentWindow
{
public:
    PluginWindow (juce::AudioPluginInstance& p, const juce::String& title, std::function<void()> onCloseIn)
        : DocumentWindow (title, colours::void_, DocumentWindow::closeButton | DocumentWindow::minimiseButton),
          onClose (std::move (onCloseIn))
    {
        setUsingNativeTitleBar (true);
        juce::AudioProcessorEditor* editor = p.hasEditor() ? p.createEditorAndMakeActive() : nullptr;
        if (editor == nullptr)
            editor = new juce::GenericAudioProcessorEditor (p);

        setContentOwned (editor, true);
        setResizable (editor->isResizable(), false);
        centreWithSize (getWidth(), getHeight());
        setVisible (true);
    }

    void closeButtonPressed() override { if (onClose) onClose(); } // owner deletes us

private:
    std::function<void()> onClose;
};

//==============================================================================
class MainComponent : public juce::Component
{
public:
    MainComponent (Engine& e, Library& lib, categories::Prefs& prefsIn, Scanner& scannerIn)
        : engine (e), library (lib), prefs (prefsIn), scanner (scannerIn), browser (lib, prefsIn, scannerIn)
    {
        setLookAndFeel (&look);
        juce::LookAndFeel::setDefaultLookAndFeel (&look);

        addAndMakeVisible (sidebar);
        sidebar.setAction ("Home",     [this] { browser.focusSearch(); });
        sidebar.setAction ("Library",  [this] { browser.focusSearch(); });
        sidebar.setAction ("Settings", [this] { showAudioSettings(); });

        // Top bar
        for (auto* b : { &workstationTab, &dawTab, &scanTop, &audioTop })
            addAndMakeVisible (b);
        workstationTab.setToggleState (true, juce::dontSendNotification);
        dawTab.setEnabled (false);
        dawTab.setTooltip ("DAW mode is being built. Coming soon.");
        scanTop.onClick  = [this] { scanner.start(); };
        audioTop.onClick = [this] { showAudioSettings(); };

        // Performance
        addAndMakeVisible (hero);
        hero.renameButton.onClick = [this] { renamePerformance(); };
        hero.artButton.onClick    = [this] { chooseArtwork(); };

        // Layers
        addAndMakeVisible (layersPanel);
        layersPanel.addAndMakeVisible (addLayerButton);
        addLayerButton.onClick = [this] { addLayer(); };
        for (int i = 0; i < Engine::numLayers; ++i)
        {
            auto* row = rows.add (new LayerRow (i));
            layersPanel.addAndMakeVisible (row);
            row->onSelect = [this, i] { selectLayer (i); };
            row->onMenu   = [this, i] { layerMenu (i); };
            row->onVolume = [this, i] (float v) { engine.layer (i).gainNode().setGain (v); };
            row->mute.onClick = [this] { applyMutes(); };
            row->solo.onClick = [this] { applyMutes(); };
            row->open.onClick = [this, i] { selectLayer (i); openEditor (i); };
        }

        // Quick controls + visualizer
        addAndMakeVisible (quickPanel);
        for (int i = 0; i < 4; ++i)
        {
            auto* k = knobs.add (new Knob ("Assign"));
            quickPanel.addAndMakeVisible (k);
            k->slider.setRange (0.0, 1.0);
            k->slider.setEnabled (false);
            k->slider.setTooltip ("Right-click to choose a plugin parameter for this knob");
            k->slider.onValueChange = [this, i] { quickChanged (i); };
            k->slider.onDragStart   = [this, i] { if (auto* p = quickParam (i)) p->beginChangeGesture(); };
            k->slider.onDragEnd     = [this, i] { if (auto* p = quickParam (i)) p->endChangeGesture(); };
            k->addMouseListener (this, true);
        }
        addAndMakeVisible (visualPanel);
        visualPanel.addAndMakeVisible (spectrum);

        // Browser
        addAndMakeVisible (browser);
        browser.onLoad = [this] (const juce::PluginDescription& d) { loadIntoLayer (selectedLayer, d); };
        browser.onLoadIntoLayer = [this] (const juce::PluginDescription& d, int layer) { selectLayer (layer); loadIntoLayer (layer, d); };
        browser.onFolders = [this] { showFolders(); };

        // Keyboard bar
        addAndMakeVisible (keysPanel);
        for (auto* c : std::initializer_list<juce::Component*> { &octave, &transpose, &keyboard, &masterKnob, &masterMeter })
            keysPanel.addAndMakeVisible (c);
        octave.onChange    = [this] (int) { engine.setTranspose (octave.get() * 12 + transpose.get()); };
        transpose.onChange = [this] (int) { engine.setTranspose (octave.get() * 12 + transpose.get()); };
        keyboard.setVelocity (0.8f, true);

        masterKnob.slider.setRange (0.0, 1.5);
        masterKnob.slider.setSkewFactorFromMidPoint (0.35);
        masterKnob.slider.setDoubleClickReturnValue (true, 1.0);
        masterKnob.slider.setColour (juce::Slider::rotarySliderFillColourId, colours::violet);
        masterKnob.slider.setTooltip ("Master volume (double-click for 0 dB)");
        masterKnob.slider.onValueChange = [this]
        {
            engine.masterGain().setGain ((float) masterKnob.slider.getValue());
            masterKnob.setCaption ("Master  " + dbText ((float) masterKnob.slider.getValue()));
        };
        masterKnob.slider.setValue (engine.masterGain().getGain(), juce::dontSendNotification);
        masterKnob.setCaption ("Master  " + dbText (engine.masterGain().getGain()));

        refreshLayers();
        selectLayer (firstEmptyLayer().value_or (0));

        vblank = std::make_unique<juce::VBlankAttachment> (this, [this] { onFrame(); });
        setSize (1560, 940);
    }

    ~MainComponent() override
    {
        vblank = nullptr;
        editors.clear();
        juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
        setLookAndFeel (nullptr);
    }

    //==============================================================================
    // Saved with the session: performance details, mute/solo, octave/transpose, knob assignments.
    void saveUi (juce::XmlElement& session) const
    {
        auto* ui = session.createNewChildElement ("UI");
        ui->setAttribute ("name", hero.name);
        ui->setAttribute ("description", customDescription);
        ui->setAttribute ("artwork", hero.artFile.getFullPathName());
        ui->setAttribute ("favourite", hero.favourite);
        ui->setAttribute ("octave", octave.get());
        ui->setAttribute ("transpose", transpose.get());

        for (int i = 0; i < Engine::numLayers; ++i)
        {
            auto* l = ui->createNewChildElement ("Layer");
            l->setAttribute ("mute", rows[i]->mute.getToggleState());
            l->setAttribute ("solo", rows[i]->solo.getToggleState());
        }
        for (int i = 0; i < 4; ++i)
        {
            auto* q = ui->createNewChildElement ("Quick");
            q->setAttribute ("layer", quick[(size_t) i].layer);
            q->setAttribute ("param", quick[(size_t) i].param);
        }
    }

    void restoreUi (const juce::XmlElement& session)
    {
        auto* ui = session.getChildByName ("UI");
        if (ui == nullptr)
            return;

        hero.name = ui->getStringAttribute ("name", hero.name);
        customDescription = ui->getStringAttribute ("description");
        hero.favourite = ui->getBoolAttribute ("favourite");
        const auto art = ui->getStringAttribute ("artwork");
        hero.setArtwork (juce::File::isAbsolutePath (art) ? juce::File (art) : juce::File());
        octave.set (ui->getIntAttribute ("octave"));
        transpose.set (ui->getIntAttribute ("transpose"));

        int i = 0;
        for (auto* l : ui->getChildWithTagNameIterator ("Layer"))
        {
            if (i >= Engine::numLayers) break;
            rows[i]->mute.setToggleState (l->getBoolAttribute ("mute"), juce::dontSendNotification);
            rows[i]->solo.setToggleState (l->getBoolAttribute ("solo"), juce::dontSendNotification);
            ++i;
        }
        applyMutes();

        i = 0;
        for (auto* q : ui->getChildWithTagNameIterator ("Quick"))
        {
            if (i >= 4) break;
            assignQuick (i++, q->getIntAttribute ("layer", -1), q->getIntAttribute ("param", -1));
        }
        refreshLayers();
    }


    //==============================================================================
    void paint (juce::Graphics& g) override
    {
        g.fillAll (colours::void_);
        drawCover (g, backdropImage, getLocalBounds().toFloat());

        // Mode tabs sit in one pill
        auto tabs = workstationTab.getBounds().getUnion (dawTab.getBounds()).toFloat().expanded (4.0f);
        g.setColour (colours::glass);
        g.fillRoundedRectangle (tabs, tabs.getHeight() * 0.5f);
        g.setColour (colours::edge);
        g.drawRoundedRectangle (tabs, tabs.getHeight() * 0.5f, 1.0f);

        // Status pills: MIDI and CPU
        drawPill (g, midiPill, midiNames.isEmpty() ? "No MIDI" : "MIDI connected",
                  midiNames.isEmpty() ? colours::faint : colours::green.interpolatedWith (juce::Colours::white, midiLit * 0.7f));
        drawPill (g, cpuPill, cpuText, colours::violet);

    }

    void resized() override
    {
        auto r = getLocalBounds();
        sidebar.setBounds (r.removeFromLeft (232));
        r.reduce (6, 0);
        r.removeFromRight (16);

        auto top = r.removeFromTop (68).withTrimmedTop (14).withTrimmedBottom (10);
        workstationTab.setBounds (top.removeFromLeft (150).reduced (0, 2));
        top.removeFromLeft (6);
        dawTab.setBounds (top.removeFromLeft (110).reduced (0, 2));
        audioTop.setBounds (top.removeFromRight (128));
        top.removeFromRight (8);
        scanTop.setBounds (top.removeFromRight (128));
        top.removeFromRight (12);
        cpuPill = top.removeFromRight (96);
        top.removeFromRight (8);
        midiPill = top.removeFromRight (150);

        const int gap = 14;
        auto keys = r.removeFromBottom (170).withTrimmedBottom (gap);
        r.removeFromBottom (gap);

        auto row1 = r.removeFromTop (juce::jlimit (290, 350, r.getHeight() * 45 / 100));
        r.removeFromTop (gap);

        auto quick = row1.removeFromRight (310);
        row1.removeFromRight (gap);
        auto layers = row1.removeFromRight (juce::jlimit (380, 470, row1.getWidth() * 45 / 100));
        row1.removeFromRight (gap);
        hero.setBounds (row1);

        layersPanel.setBounds (layers);
        auto la = layersPanel.contentArea();
        addLayerButton.setBounds (layersPanel.titleArea().removeFromRight (120).withSizeKeepingCentre (120, 28));
        const int rowH = la.getHeight() / Engine::numLayers;
        for (auto* row : rows)
            row->setBounds (la.removeFromTop (rowH));

        auto q = quick.removeFromTop (quick.getHeight() * 52 / 100);
        quick.removeFromTop (gap);
        quickPanel.setBounds (q);
        auto qa = quickPanel.contentArea();
        const int kw = qa.getWidth() / 4;
        for (auto* k : knobs)
            k->setBounds (qa.removeFromLeft (kw));
        visualPanel.setBounds (quick);
        spectrum.setBounds (visualPanel.getLocalBounds().reduced (16, 16));

        browser.setBounds (r);

        keysPanel.setBounds (keys);
        auto ka = keysPanel.getLocalBounds().reduced (20, 16);
        auto left = ka.removeFromLeft (120);
        octave.setBounds (left.removeFromTop (left.getHeight() / 2).withTrimmedBottom (4));
        transpose.setBounds (left.withTrimmedTop (4));
        ka.removeFromLeft (16);
        auto master = ka.removeFromRight (140);
        masterMeter.setBounds (master.removeFromRight (20).withTrimmedTop (8));
        master.removeFromRight (6);
        masterKnob.setBounds (master.withSizeKeepingCentre (master.getWidth(), juce::jmin (master.getHeight(), 118)));
        ka.removeFromRight (16);
        keyboard.setBounds (ka);
        keyboard.setKeyWidth (juce::jmax (12.0f, (float) ka.getWidth() / 43.0f)); // about six octaves
        keyboard.setLowestVisibleKey (36);
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (! e.mods.isPopupMenu())
            return;
        for (int i = 0; i < knobs.size(); ++i)
            if (e.eventComponent == knobs[i] || knobs[i]->isParentOf (e.eventComponent))
                quickMenu (i);
    }

private:
    struct QuickControl
    {
        int layer = -1, param = -1;
        juce::AudioPluginInstance* instance = nullptr; // to notice when the layer's plugin changes
    };

    static juce::String dbText (float g)
    {
        return g <= 0.0001f ? "-inf dB" : juce::String (juce::Decibels::gainToDecibels (g), 1) + " dB";
    }

    void drawPill (juce::Graphics& g, juce::Rectangle<int> area, const juce::String& text, juce::Colour dot)
    {
        auto r = area.toFloat().reduced (0.0f, 4.0f);
        g.setColour (colours::glass);
        g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
        g.setColour (colours::edge);
        g.drawRoundedRectangle (r.reduced (0.5f), r.getHeight() * 0.5f, 1.0f);
        g.setColour (dot);
        g.fillEllipse (r.getX() + 14.0f, r.getCentreY() - 4.0f, 8.0f, 8.0f);
        g.setColour (colours::text);
        g.setFont (font (13.0f, Weight::medium));
        g.drawText (text, r.withTrimmedLeft (30.0f), juce::Justification::centredLeft, true);
    }

    std::optional<int> firstEmptyLayer()
    {
        for (int i = 0; i < Engine::numLayers; ++i)
            if (! engine.layer (i).isLoaded())
                return i;
        return std::nullopt;
    }

    void selectLayer (int i)
    {
        selectedLayer = i;
        for (auto* row : rows)
            row->setSelected (row->index == i);
        browser.setTargetLayer (i);
    }

    void addLayer()
    {
        if (auto i = firstEmptyLayer())
        {
            selectLayer (*i);
            browser.focusSearch();
        }
        else
        {
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, "All four layers are in use",
                                                    "Select a layer and load another instrument to replace it, or right-click a layer to remove it.");
        }
    }

    void refreshLayers()
    {
        juce::StringArray names;
        for (int i = 0; i < Engine::numLayers; ++i)
        {
            auto& l = engine.layer (i);
            rows[i]->setContent (l.desc.name, l.desc.manufacturerName, l.isLoaded());
            rows[i]->volume.setValue (l.gainNode().getGain(), juce::dontSendNotification);
            if (l.isLoaded())
                names.add (l.desc.name);

            for (int q = 0; q < 4; ++q)
                if (quick[(size_t) q].layer == i && quick[(size_t) q].instance != l.instance())
                    assignQuick (q, -1, -1); // plugin was replaced or removed
        }

        hero.layerCount = names.size();
        hero.description = customDescription.isNotEmpty() ? customDescription
                         : (names.isEmpty() ? "Pick up to four instruments below and play them together from your keyboard."
                                            : names.joinIntoString (juce::String::fromUTF8 ("  \xe2\x80\xa2  ")));
        hero.repaint();
    }

    void applyMutes()
    {
        bool anySolo = false;
        for (auto* row : rows)
            anySolo = anySolo || row->solo.getToggleState();

        for (int i = 0; i < Engine::numLayers; ++i)
            engine.layer (i).gainNode().setMuted (rows[i]->mute.getToggleState() || (anySolo && ! rows[i]->solo.getToggleState()));
    }

    void loadIntoLayer (int i, const juce::PluginDescription& desc)
    {
        editors.erase (i);
        rows[i]->setLoading (desc.name);
        browser.setLoading (desc.createIdentifierString());

        // Let the row repaint before the (possibly slow) plugin load blocks the UI.
        juce::Timer::callAfterDelay (40, [safe = juce::Component::SafePointer<MainComponent> (this), i, desc]
        {
            if (safe == nullptr)
                return;

            juce::String error;
            const bool ok = safe->engine.loadLayer (i, desc, error);
            safe->browser.setLoading ({});
            safe->refreshLayers();
            safe->applyMutes();

            if (! ok)
            {
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Couldn't load " + desc.name, error);
                return;
            }

            safe->library.noteLoaded (desc);
            if (auto next = safe->firstEmptyLayer())
                safe->selectLayer (*next); // ready for the next instrument
        });
    }

    void removeLayer (int i)
    {
        editors.erase (i); // the editor must close before its plugin is deleted
        engine.clearLayer (i);
        refreshLayers();
    }

    void layerMenu (int i)
    {
        selectLayer (i);
        const bool loaded = engine.layer (i).isLoaded();
        juce::PopupMenu m;
        m.addSectionHeader ("Layer " + juce::String (i + 1));
        m.addItem ("Open plugin window", loaded, false, [this, i] { openEditor (i); });
        m.addItem (loaded ? "Replace with an instrument from the library" : "Choose an instrument", [this] { browser.focusSearch(); });

        // The plugin's own presets, if it lists them for hosts
        if (auto* inst = engine.layer (i).instance())
        {
            juce::PopupMenu presets;
            const int n = juce::jmin (inst->getNumPrograms(), 512);
            const int current = inst->getCurrentProgram();
            for (int p = 0; p < n; ++p)
            {
                auto name = inst->getProgramName (p).trim();
                presets.addItem (name.isEmpty() ? "Preset " + juce::String (p + 1) : name, true, p == current,
                                 [inst, p] { inst->setCurrentProgram (p); });
            }
            if (n <= 1)
                presets.addItem ("This plugin keeps its presets in its own window", false, false, nullptr);
            m.addSubMenu ("Presets", presets);
        }
        m.addSeparator();
        m.addItem ("Remove", loaded, false, [this, i] { removeLayer (i); });
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (rows[i]));
    }

    void openEditor (int i)
    {
        auto* inst = engine.layer (i).instance();
        if (inst == nullptr)
            return;

        if (auto it = editors.find (i); it != editors.end())
        {
            it->second->toFront (true);
            return;
        }

        editors[i] = std::make_unique<PluginWindow> (*inst, "Layer " + juce::String (i + 1) + ": " + engine.layer (i).desc.name,
                                                     [this, i] { juce::MessageManager::callAsync ([this, i] { editors.erase (i); }); });
    }

    //==============================================================================
    juce::AudioProcessorParameter* quickParam (int k)
    {
        const auto& q = quick[(size_t) k];
        if (q.layer < 0 || q.instance == nullptr || q.instance != engine.layer (q.layer).instance())
            return nullptr;
        const auto& params = q.instance->getParameters();
        return juce::isPositiveAndBelow (q.param, params.size()) ? params[q.param] : nullptr;
    }

    void assignQuick (int k, int layer, int param)
    {
        auto& q = quick[(size_t) k];
        q = {};
        auto* knob = knobs[k];

        if (juce::isPositiveAndBelow (layer, Engine::numLayers))
            if (auto* inst = engine.layer (layer).instance())
                if (juce::isPositiveAndBelow (param, inst->getParameters().size()))
                    q = { layer, param, inst };

        if (auto* p = quickParam (k))
        {
            knob->setCaption (p->getName (14));
            knob->slider.setColour (juce::Slider::rotarySliderFillColourId, colours::layer (layer));
            knob->slider.setEnabled (true);
            knob->slider.setValue (p->getValue(), juce::dontSendNotification);
            knob->slider.setTooltip ("Layer " + juce::String (layer + 1) + ": " + p->getName (60) + ". Right-click to change.");
        }
        else
        {
            knob->setCaption ("Assign");
            knob->slider.setEnabled (false);
            knob->slider.setValue (0.0, juce::dontSendNotification);
            knob->slider.setTooltip ("Right-click to choose a plugin parameter for this knob");
        }
    }

    void quickChanged (int k)
    {
        if (auto* p = quickParam (k))
            p->setValueNotifyingHost ((float) knobs[k]->slider.getValue());
    }

    void quickMenu (int k)
    {
        juce::PopupMenu m;
        m.addSectionHeader ("Quick control " + juce::String (k + 1));
        bool any = false;

        for (int l = 0; l < Engine::numLayers; ++l)
        {
            auto* inst = engine.layer (l).instance();
            if (inst == nullptr)
                continue;

            any = true;
            juce::PopupMenu sub;
            const auto& params = inst->getParameters();
            const int count = juce::jmin (params.size(), 300);
            for (int p = 0; p < count; ++p)
            {
                const auto name = params[p]->getName (60);
                if (name.isNotEmpty())
                    sub.addItem (name, true, quick[(size_t) k].layer == l && quick[(size_t) k].param == p,
                                 [this, k, l, p] { assignQuick (k, l, p); });
            }
            if (params.isEmpty())
                sub.addItem ("This plugin has no automatable parameters", false, false, nullptr);
            m.addSubMenu ("Layer " + juce::String (l + 1) + ": " + engine.layer (l).desc.name, sub);
        }

        if (! any)
            m.addItem ("Load an instrument first", false, false, nullptr);
        m.addSeparator();
        m.addItem ("Clear", quickParam (k) != nullptr, false, [this, k] { assignQuick (k, -1, -1); });
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (knobs[k]));
    }

    //==============================================================================
    void renamePerformance()
    {
        auto* w = new juce::AlertWindow ("Rename performance", {}, juce::MessageBoxIconType::NoIcon);
        w->addTextEditor ("name", hero.name, "Name");
        w->addTextEditor ("description", customDescription, "Description (leave empty to list the layers)");
        w->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
        w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
        w->enterModalState (true, juce::ModalCallbackFunction::create ([this, w] (int result)
        {
            if (result == 1)
            {
                const auto n = w->getTextEditorContents ("name").trim();
                hero.name = n.isEmpty() ? juce::String ("My Performance") : n;
                customDescription = w->getTextEditorContents ("description").trim();
                refreshLayers();
            }
        }), true);
    }

    void chooseArtwork()
    {
        chooser = std::make_unique<juce::FileChooser> ("Choose a picture for this performance",
                                                       juce::File::getSpecialLocation (juce::File::userPicturesDirectory),
                                                       "*.jpg;*.jpeg;*.png");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& fc)
                              {
                                  if (fc.getResult().existsAsFile())
                                      hero.setArtwork (fc.getResult());
                              });
    }

    // Extra plugin folders (the standard VST3 folders are always searched).
    void showFolders()
    {
        struct FoldersPanel : juce::Component
        {
            FoldersPanel (Library& l, Scanner& s) : library (l), scanner (s)
            {
                info.setText ("MIDIOX always looks in the standard VST3 folders. Add any other folders that hold VST3 plugins:",
                              juce::dontSendNotification);
                info.setColour (juce::Label::textColourId, colours::text);
                addAndMakeVisible (info);
                list.setPath (library.extraFolders());
                addAndMakeVisible (list);
                addAndMakeVisible (save);
                save.onClick = [this]
                {
                    library.setExtraFolders (list.getPath());
                    scanner.start();
                    if (auto* w = findParentComponentOfClass<juce::DialogWindow>())
                        w->exitModalState (0);
                };
                setSize (560, 360);
            }
            void resized() override
            {
                auto r = getLocalBounds().reduced (16);
                info.setBounds (r.removeFromTop (40));
                save.setBounds (r.removeFromBottom (34).removeFromRight (160));
                r.removeFromBottom (10);
                list.setBounds (r);
            }
            Library& library;
            Scanner& scanner;
            juce::Label info;
            juce::FileSearchPathListComponent list;
            PillButton save { "Save and rescan", {}, true };
        };

        juce::DialogWindow::LaunchOptions o;
        o.content.setOwned (new FoldersPanel (library, scanner));
        o.dialogTitle = "Plugin folders";
        o.dialogBackgroundColour = juce::Colour (0xff100c1e);
        o.useNativeTitleBar = true;
        o.componentToCentreAround = this;
        o.launchAsync();
    }

    void showAudioSettings()
    {
        auto* sel = new juce::AudioDeviceSelectorComponent (engine.devices, 0, 0, 2, 2, true, true, true, false);
        sel->setSize (580, 540);

        juce::DialogWindow::LaunchOptions o;
        o.content.setOwned (sel);
        o.dialogTitle = "Audio and MIDI";
        o.dialogBackgroundColour = juce::Colour (0xff100c1e);
        o.useNativeTitleBar = true;
        o.resizable = true;
        o.componentToCentreAround = this;
        o.launchAsync();
    }

    //==============================================================================
    void onFrame()
    {
        for (int i = 0; i < Engine::numLayers; ++i)
        {
            auto& gain = engine.layer (i).gainNode();
            const float peak = juce::jmax (gain.takePeak (0), gain.takePeak (1));
            layerLevel[(size_t) i] = juce::jmax (juce::jlimit (0.0f, 1.0f, peak * 2.0f), layerLevel[(size_t) i] * 0.88f);
            rows[i]->setActivity (layerLevel[(size_t) i]);
        }
        masterMeter.push (engine.masterGain().takePeak (0), engine.masterGain().takePeak (1));

        auto* device = engine.devices.getCurrentAudioDevice();
        spectrum.update (engine.masterTap, device != nullptr ? device->getCurrentSampleRate() : 48000.0);

        const auto count = engine.midiEventCount();
        const float prevLit = midiLit;
        midiLit = count != lastMidiCount ? 1.0f : juce::jmax (0.0f, midiLit - 0.06f);
        lastMidiCount = count;

        if (++frame % 15 == 0) // slow-changing status, about 4 times a second
        {
            midiNames = engine.enabledMidiInputNames().joinIntoString (", ");
            const auto cpu = device == nullptr ? juce::String ("No audio")
                                               : "CPU " + juce::String (juce::roundToInt (engine.devices.getCpuUsage() * 100.0)) + "%";
            if (cpu != cpuText || midiNames != shownMidiNames)
            {
                cpuText = cpu;
                shownMidiNames = midiNames;
                repaint (midiPill.getUnion (cpuPill));
            }

            for (int k = 0; k < 4; ++k) // follow changes made inside the plugin's own window
                if (auto* p = quickParam (k); p != nullptr && ! knobs[k]->slider.isMouseButtonDown())
                    knobs[k]->slider.setValue (p->getValue(), juce::dontSendNotification);
        }

        sidebar.setMidiStatus (midiNames, midiLit);
        if (! juce::exactlyEqual (midiLit, prevLit))
            repaint (midiPill);
    }

    Engine& engine;
    Library& library;
    categories::Prefs& prefs;
    Scanner& scanner;
    Look look;
    juce::Image backdropImage = backdrop();

    Sidebar sidebar;
    PillButton workstationTab { "Workstation", icons::piano() }, dawTab { "DAW  (soon)", icons::wave() },
               scanTop { "Check plugins", icons::scan() }, audioTop { "Audio / MIDI", icons::settings() };
    HeroPanel hero;
    GlassPanel layersPanel { "Layers" }, quickPanel { "Quick controls" }, visualPanel, keysPanel;
    PillButton addLayerButton { "Add layer", icons::plus() };
    juce::OwnedArray<LayerRow> rows;
    juce::OwnedArray<Knob> knobs;
    std::array<QuickControl, 4> quick;
    Spectrum spectrum;
    LibraryBrowser browser;
    Stepper octave { "Octave", -3, 3 }, transpose { "Transpose", -12, 12 };
    NeonKeyboard keyboard { engine.keyboardState };
    Knob masterKnob { "Master" };
    Meter masterMeter;

    std::map<int, std::unique_ptr<PluginWindow>> editors;
    std::unique_ptr<juce::FileChooser> chooser;
    std::unique_ptr<juce::VBlankAttachment> vblank;

    juce::Rectangle<int> midiPill, cpuPill;
    juce::String midiNames, shownMidiNames, cpuText { "CPU 0%" }, customDescription;
    std::array<float, Engine::numLayers> layerLevel {};
    juce::uint32 lastMidiCount = 0, frame = 0;
    float midiLit = 0.0f;
    int selectedLayer = 0;
};

} // namespace midiox
