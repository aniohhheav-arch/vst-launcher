#pragma once

#include "Engine.h"
#include "Library.h"
#include "Widgets.h"

namespace midiox
{
//==============================================================================
// Left navigation. Only pages that exist are clickable; the rest say "Soon".
class Sidebar : public juce::Component
{
public:
    struct Item { juce::String name; juce::Path icon; bool available; std::function<void()> action; };

    Sidebar()
    {
        items = { { "Home",         icons::home(),     true,  {} },
                  { "Library",      icons::library(),  true,  {} },
                  { "Layer Studio", icons::layers(),   false, {} },
                  { "Effects",      icons::effects(),  false, {} },
                  { "Recorder",     icons::recorder(), false, {} },
                  { "My Setups",    icons::setups(),   false, {} },
                  { "Settings",     icons::settings(), true,  {} } };
        setRepaintsOnMouseActivity (true);
    }

    void setAction (const juce::String& name, std::function<void()> fn)
    {
        for (auto& i : items)
            if (i.name == name)
                i.action = std::move (fn);
    }

    void setMidiStatus (const juce::String& device, float activity)
    {
        if (device == midiDevice && std::abs (activity - midiActivity) < 0.02f)
            return;
        midiDevice = device;
        midiActivity = activity;
        repaint (statusCard());
    }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds();

        // Logo: a peak mark and the wordmark
        auto logo = r.removeFromTop (96).reduced (22, 0);
        auto mark = logo.removeFromLeft (40).toFloat().withSizeKeepingCentre (38.0f, 30.0f);
        juce::Path m;
        m.startNewSubPath (mark.getX(), mark.getBottom());
        m.lineTo (mark.getX() + mark.getWidth() * 0.3f, mark.getY());
        m.lineTo (mark.getCentreX(), mark.getY() + mark.getHeight() * 0.55f);
        m.lineTo (mark.getX() + mark.getWidth() * 0.7f, mark.getY());
        m.lineTo (mark.getRight(), mark.getBottom());
        g.setGradientFill (juce::ColourGradient (colours::lavender, mark.getX(), mark.getY(), colours::purple, mark.getRight(), mark.getBottom(), false));
        g.strokePath (m, juce::PathStrokeType (4.0f, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));

        logo.removeFromLeft (10);
        auto wordmark = logo.removeFromTop (logo.getHeight() / 2 + 8).toFloat();
        g.setGradientFill (juce::ColourGradient (juce::Colours::white, wordmark.getX(), wordmark.getY(), colours::lavender, wordmark.getRight(), wordmark.getBottom(), false));
        g.setFont (font (25.0f, Weight::medium).withExtraKerningFactor (0.22f));
        g.drawText ("MIDIOX", wordmark, juce::Justification::bottomLeft);
        g.setColour (colours::dim);
        g.setFont (font (10.5f));
        g.drawText ("One studio. Infinite sounds.", logo, juce::Justification::topLeft);

        r.removeFromTop (10);
        const auto mouse = getMouseXYRelative();
        for (int i = 0; i < (int) items.size(); ++i)
        {
            auto row = itemBounds (i);
            const auto& it = items[(size_t) i];
            const bool active = i == activeIndex;
            const bool over = it.available && row.contains (mouse) && isMouseOver();

            if (active)
            {
                g.setGradientFill (juce::ColourGradient (colours::purple.withAlpha (0.55f), (float) row.getX(), 0,
                                                         colours::purple.withAlpha (0.12f), (float) row.getRight(), 0, false));
                g.fillRoundedRectangle (row.toFloat(), 10.0f);
                g.setColour (colours::violet.withAlpha (0.7f));
                g.drawRoundedRectangle (row.toFloat().reduced (0.5f), 10.0f, 1.0f);
            }
            else if (over)
            {
                g.setColour (colours::glassHi.withAlpha (0.5f));
                g.fillRoundedRectangle (row.toFloat(), 10.0f);
            }

            const auto c = ! it.available ? colours::faint : (active ? juce::Colours::white : colours::dim.brighter (0.2f));
            icons::draw (g, it.icon, row.removeFromLeft (46).toFloat().withSizeKeepingCentre (20, 20), c);
            g.setColour (c);
            g.setFont (font (14.5f, active ? Weight::medium : Weight::regular));
            g.drawText (it.name, row, juce::Justification::centredLeft);

            if (! it.available)
            {
                g.setColour (colours::faint);
                g.setFont (font (10.5f));
                g.drawText ("Soon", row.withTrimmedRight (10), juce::Justification::centredRight);
            }
        }

        // MIDI card
        auto card = statusCard().toFloat();
        g.setColour (colours::glass);
        g.fillRoundedRectangle (card, 12.0f);
        g.setColour (colours::edge);
        g.drawRoundedRectangle (card.reduced (0.5f), 12.0f, 1.0f);
        auto inner = card.reduced (14.0f, 12.0f);
        icons::draw (g, icons::piano(), inner.removeFromLeft (26.0f).withSizeKeepingCentre (24, 24),
                     midiDevice.isEmpty() ? colours::faint : colours::lavender);
        inner.removeFromLeft (10.0f);
        g.setColour (colours::text);
        g.setFont (font (13.0f, Weight::medium));
        g.drawText (midiDevice.isEmpty() ? "No MIDI keyboard" : midiDevice, inner.removeFromTop (inner.getHeight() * 0.5f),
                    juce::Justification::bottomLeft, true);
        const auto dot = midiDevice.isEmpty() ? colours::faint : colours::green.interpolatedWith (juce::Colours::white, midiActivity * 0.7f);
        g.setColour (dot);
        g.fillEllipse (inner.getX(), inner.getY() + 6.0f, 7.0f, 7.0f);
        g.setColour (colours::dim);
        g.setFont (font (11.5f));
        g.drawText (midiDevice.isEmpty() ? "Plug one in to play" : "Connected", inner.withTrimmedLeft (12.0f),
                    juce::Justification::topLeft);
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        for (int i = 0; i < (int) items.size(); ++i)
            if (itemBounds (i).contains (e.getPosition()) && items[(size_t) i].available)
            {
                if (items[(size_t) i].action)
                    items[(size_t) i].action();
                return;
            }
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        bool overItem = false;
        for (int i = 0; i < (int) items.size(); ++i)
            overItem = overItem || (itemBounds (i).contains (e.getPosition()) && items[(size_t) i].available);
        setMouseCursor (overItem ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
        repaint();
    }

private:
    juce::Rectangle<int> itemBounds (int i) const { return { 14, 106 + i * 46, getWidth() - 28, 40 }; }
    juce::Rectangle<int> statusCard() const      { return getLocalBounds().reduced (14).removeFromBottom (64); }

    std::vector<Item> items;
    int activeIndex = 0;
    juce::String midiDevice;
    float midiActivity = 0.0f;
};

//==============================================================================
// Performance hero: artwork, name, description, favourite.
class HeroPanel : public GlassPanel
{
public:
    HeroPanel()
    {
        for (auto* b : { &renameButton, &artButton })
            addAndMakeVisible (b);
        renameButton.setTooltip ("Rename this performance");
        artButton.setTooltip ("Use your own picture");
        setRepaintsOnMouseActivity (true);
    }

    void setArtwork (const juce::File& f)
    {
        artFile = f;
        art = f.existsAsFile() ? juce::ImageFileFormat::loadFrom (f) : juce::Image();
        if (! art.isValid())
        {
            artFile = juce::File();
            art = heroArt();
        }
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (1.0f);
        juce::Path clip;
        clip.addRoundedRectangle (r, radius);
        paintPanel (g);

        {
            juce::Graphics::ScopedSaveState s (g);
            g.reduceClipRegion (clip);
            drawCover (g, art, r);
            // Darken the left so the title reads, like light falling off a stage.
            juce::ColourGradient fade (juce::Colour (0xf00a0716), r.getX(), 0, juce::Colour (0x000a0716), r.getX() + r.getWidth() * 0.62f, 0, false);
            fade.addColour (0.45, juce::Colour (0xa00a0716));
            g.setGradientFill (fade);
            g.fillRect (r);
            g.setGradientFill (juce::ColourGradient (juce::Colour (0x00000000), 0, r.getCentreY(), juce::Colour (0x90000000), 0, r.getBottom(), false));
            g.fillRect (r);
        }

        g.setGradientFill (juce::ColourGradient (colours::violet.withAlpha (0.6f), r.getX(), r.getY(), colours::edge.withAlpha (0.3f), r.getRight(), r.getBottom(), false));
        g.strokePath (clip, juce::PathStrokeType (1.0f));

        auto t = getLocalBounds().reduced (30, 26);
        auto top = t.removeFromTop (22);
        icons::draw (g, icons::star (12, 12, 9, 4), top.removeFromLeft (20).toFloat().withSizeKeepingCentre (18, 18), colours::gold, 1.4f);
        top.removeFromLeft (6);
        g.setColour (colours::gold);
        g.setFont (font (13.5f, Weight::medium));
        g.drawText (layerCount == 0 ? "New performance" : "My performance", top, juce::Justification::centredLeft);

        t.removeFromTop (6);
        auto titleRow = t.removeFromTop (54);
        g.setFont (font (juce::jlimit (26.0f, 40.0f, (float) getWidth() / 18.0f), Weight::semibold));
        const float tw = juce::jmin ((float) titleRow.getWidth() - 40.0f, juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), name));
        g.setGradientFill (juce::ColourGradient (juce::Colours::white, 0, (float) titleRow.getY(), colours::lavender, 0, (float) titleRow.getBottom(), false));
        g.drawText (name, titleRow.withWidth ((int) tw + 4), juce::Justification::centredLeft, true);

        starArea = juce::Rectangle<float> ((float) titleRow.getX() + tw + 14.0f, (float) titleRow.getCentreY() - 12.0f, 24.0f, 24.0f);
        auto starPath = icons::star (12, 12, 10, 4.5f);
        starPath.applyTransform (juce::AffineTransform::translation (starArea.getX(), starArea.getY()));
        if (favourite)
        {
            g.setColour (colours::gold);
            g.fillPath (starPath);
        }
        icons::draw (g, icons::star (12, 12, 10, 4.5f), starArea, favourite ? colours::gold : colours::lavender, 1.5f);

        g.setColour (colours::text.withAlpha (0.9f));
        g.setFont (font (15.0f));
        g.drawFittedText (description, t.removeFromTop (44), juce::Justification::topLeft, 2);

        // Layer count chip
        auto chip = juce::Rectangle<float> ((float) getLocalBounds().reduced (30, 26).getX(), (float) getHeight() - 26.0f - 34.0f, 0, 34.0f);
        const auto chipText = juce::String (layerCount) + (layerCount == 1 ? " layer active" : " layers active");
        chip.setWidth (juce::GlyphArrangement::getStringWidth (font (13.0f, Weight::medium), chipText) + 36.0f);
        g.setColour (colours::glassHi.withAlpha (0.65f));
        g.fillRoundedRectangle (chip, 17.0f);
        g.setColour (colours::edge);
        g.drawRoundedRectangle (chip, 17.0f, 1.0f);
        g.setColour (layerCount > 0 ? colours::green : colours::faint);
        g.fillEllipse (chip.getX() + 14.0f, chip.getCentreY() - 3.5f, 7.0f, 7.0f);
        g.setColour (colours::text);
        g.setFont (font (13.0f, Weight::medium));
        g.drawText (chipText, chip.withTrimmedLeft (28.0f), juce::Justification::centredLeft);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (22);
        auto row = r.removeFromBottom (34);
        artButton.setBounds (row.removeFromRight (112));
        row.removeFromRight (8);
        renameButton.setBounds (row.removeFromRight (104));
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (starArea.contains (e.position))
        {
            favourite = ! favourite;
            repaint();
        }
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        setMouseCursor (starArea.contains (e.position) ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
    }

    juce::String name { "My Performance" }, description;
    bool favourite = false;
    int layerCount = 0;
    juce::File artFile;
    PillButton renameButton { "Rename", icons::pencil() }, artButton { "Artwork", icons::image() };

private:
    juce::Image art = heroArt();
    juce::Rectangle<float> starArea;
};

//==============================================================================
// One row in the Layers panel.
class LayerRow : public juce::Component
{
public:
    explicit LayerRow (int indexIn) : index (indexIn)
    {
        const auto c = colours::layer (index);
        volume.setSliderStyle (juce::Slider::LinearHorizontal);
        volume.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        volume.setRange (0.0, 1.5);
        volume.setSkewFactorFromMidPoint (0.35);
        volume.setDoubleClickReturnValue (true, 1.0);
        volume.setColour (juce::Slider::trackColourId, c);
        volume.setTooltip ("Layer volume (double-click for 0 dB)");
        volume.onValueChange = [this] { repaint (dbArea); if (onVolume) onVolume ((float) volume.getValue()); };
        addAndMakeVisible (volume);

        for (auto* b : { &mute, &solo })
        {
            b->setClickingTogglesState (true);
            addAndMakeVisible (b);
        }
        mute.setTooltip ("Mute this layer");
        solo.setTooltip ("Solo: hear only soloed layers");
        open.setTooltip ("Open the plugin's window");
        addAndMakeVisible (open);
        setRepaintsOnMouseActivity (true);
    }

    void setContent (const juce::String& n, const juce::String& maker, bool isLoaded)
    {
        name = n; plugin = maker; loaded = isLoaded; loading = false;
        for (auto* c : std::initializer_list<juce::Component*> { &volume, &mute, &solo, &open })
            c->setVisible (loaded);
        repaint();
    }

    void setLoading (const juce::String& n) { name = n; plugin = "Loading..."; loading = true; repaint(); }
    void setSelected (bool s)               { if (s != selected) { selected = s; repaint(); } }
    void setActivity (float a)              { if (std::abs (a - activity) > 0.02f) { activity = a; repaint (dotArea.expanded (6)); } }

    std::function<void()> onSelect, onMenu;
    std::function<void (float)> onVolume;

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu()) { if (onMenu) onMenu(); }
        else if (onSelect) onSelect();
    }

    void paint (juce::Graphics& g) override
    {
        const auto c = colours::layer (index);
        auto r = getLocalBounds().toFloat().reduced (0.0f, 2.0f);

        if (selected || isMouseOver (true))
        {
            g.setColour (selected ? colours::glassHi.withAlpha (0.7f) : colours::glassHi.withAlpha (0.35f));
            g.fillRoundedRectangle (r, 10.0f);
            if (selected)
            {
                g.setColour (c.withAlpha (0.8f));
                g.drawRoundedRectangle (r.reduced (0.5f), 10.0f, 1.0f);
            }
        }

        // Activity dot: brightens with the layer's level
        g.setColour (c.withAlpha (0.25f + 0.5f * activity));
        g.fillEllipse (dotArea.toFloat().expanded (3.0f * activity));
        g.setColour (loaded ? c.interpolatedWith (juce::Colours::white, activity * 0.4f) : c.withAlpha (0.35f));
        g.fillEllipse (dotArea.toFloat());

        // Thumbnail tile in the layer colour
        auto tile = thumbArea.toFloat();
        g.setGradientFill (juce::ColourGradient (c.withAlpha (loaded ? 0.9f : 0.25f), tile.getX(), tile.getY(),
                                                 juce::Colour (0xff120c26), tile.getRight(), tile.getBottom(), false));
        g.fillRoundedRectangle (tile, 8.0f);
        if (loaded || loading)
        {
            g.setColour (juce::Colours::white.withAlpha (0.9f));
            g.setFont (font (18.0f, Weight::semibold));
            g.drawText (name.substring (0, 1).toUpperCase(), thumbArea, juce::Justification::centred);
        }
        else
        {
            icons::draw (g, icons::plus(), tile.withSizeKeepingCentre (18, 18), colours::dim, 1.6f);
        }

        g.setColour (loaded || loading ? colours::text : colours::dim);
        g.setFont (font (14.5f, Weight::medium));
        g.drawText (loaded || loading ? name : "Empty layer", textArea.withHeight (textArea.getHeight() / 2 + 2),
                    juce::Justification::bottomLeft, true);
        g.setColour (colours::dim);
        g.setFont (font (12.0f));
        g.drawText (loaded || loading ? plugin : (selected ? "Choose one below" : "Click to fill"),
                    textArea.withTrimmedTop (textArea.getHeight() / 2 + 2), juce::Justification::topLeft, true);

        if (loaded)
        {
            const float v = (float) volume.getValue();
            g.setColour (colours::text.withAlpha (0.85f));
            g.setFont (font (12.5f, Weight::medium));
            g.drawText (v <= 0.0001f ? "-inf dB" : juce::String (juce::Decibels::gainToDecibels (v), 1) + " dB", dbArea,
                        juce::Justification::centredRight);
        }
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (10, 6);
        dotArea = r.removeFromLeft (10).withSizeKeepingCentre (10, 10);
        r.removeFromLeft (10);
        thumbArea = r.removeFromLeft (r.getHeight()).withSizeKeepingCentre (r.getHeight(), r.getHeight());
        r.removeFromLeft (12);

        auto buttons = r.removeFromRight (94);
        open.setBounds (buttons.removeFromRight (28).withSizeKeepingCentre (28, 28));
        buttons.removeFromRight (4);
        solo.setBounds (buttons.removeFromRight (28).withSizeKeepingCentre (28, 28));
        buttons.removeFromRight (4);
        mute.setBounds (buttons.removeFromRight (28).withSizeKeepingCentre (28, 28));

        r.removeFromRight (8);
        auto right = r.removeFromRight (juce::jmin (150, r.getWidth() / 2));
        dbArea = right.removeFromTop (right.getHeight() / 2);
        volume.setBounds (right.withTrimmedLeft (4));
        textArea = r;
    }

    struct SmallToggle : juce::Button
    {
        SmallToggle (const juce::String& t, juce::Colour onColourIn) : Button (t), onColour (onColourIn) {}
        void paintButton (juce::Graphics& g, bool over, bool) override
        {
            auto r = getLocalBounds().toFloat().reduced (1.0f);
            const bool on = getToggleState();
            g.setColour (on ? onColour : colours::glassHi.withAlpha (over ? 0.9f : 0.6f));
            g.fillRoundedRectangle (r, 7.0f);
            if (! on)
            {
                g.setColour (colours::edge);
                g.drawRoundedRectangle (r, 7.0f, 1.0f);
            }
            g.setColour (on ? juce::Colours::black.withAlpha (0.85f) : colours::text);
            g.setFont (font (12.5f, Weight::semibold));
            g.drawText (getButtonText(), getLocalBounds(), juce::Justification::centred);
        }
        juce::Colour onColour;
    };

    struct IconButton : juce::Button
    {
        explicit IconButton (juce::Path p) : Button ({}), icon (std::move (p)) {}
        void paintButton (juce::Graphics& g, bool over, bool) override
        {
            auto r = getLocalBounds().toFloat().reduced (1.0f);
            g.setColour (colours::glassHi.withAlpha (over ? 0.9f : 0.6f));
            g.fillRoundedRectangle (r, 7.0f);
            g.setColour (colours::edge);
            g.drawRoundedRectangle (r, 7.0f, 1.0f);
            icons::draw (g, icon, r.withSizeKeepingCentre (15, 15), over ? colours::lavender : colours::text, 1.5f);
        }
        juce::Path icon;
    };

    const int index;
    juce::Slider volume;
    SmallToggle mute { "M", colours::violet }, solo { "S", colours::gold };
    IconButton open { icons::open() };

private:
    juce::String name, plugin;
    bool loaded = false, loading = false, selected = false;
    float activity = 0.0f;
    juce::Rectangle<int> dotArea, thumbArea, textArea, dbArea;
};

//==============================================================================
// Instrument browser: category chips, search, cards. Double-click a card to load it.
class Browser : public GlassPanel, private juce::ChangeListener
{
public:
    explicit Browser (Library& lib) : GlassPanel ("Instruments"), library (lib)
    {
        search.setTextToShowWhenEmpty ("Search instruments, makers, categories", colours::faint);
        search.setFont (font (14.0f));
        search.setIndents (34, 8);
        search.onTextChange = [this] { rebuild(); };
        search.onReturnKey = [this] { if (! shown.isEmpty()) load (shown.getReference (0)); };
        addAndMakeVisible (search);

        viewport.setViewedComponent (&grid, false);
        viewport.setScrollBarsShown (true, false);
        viewport.setScrollBarThickness (8);
        addAndMakeVisible (viewport);

        addAndMakeVisible (scanButton);
        addAndMakeVisible (loadButton);
        loadButton.onClick = [this] { if (selectedId.isNotEmpty()) for (auto& d : shown) if (d.createIdentifierString() == selectedId) load (d); };

        library.list.addChangeListener (this);
        rebuild();
    }

    ~Browser() override { library.list.removeChangeListener (this); }

    std::function<void (const juce::PluginDescription&)> onLoad;

    void setTargetLayer (int i)
    {
        target = i;
        loadButton.setButtonText ("Load into layer " + juce::String (i + 1));
    }

    void focusSearch() { search.grabKeyboardFocus(); }

    void noteLoaded (const juce::PluginDescription& d)
    {
        auto recent = getList ("recent");
        recent.removeString (d.createIdentifierString());
        recent.insert (0, d.createIdentifierString());
        recent.removeRange (12, recent.size());
        setList ("recent", recent);
        if (chip == "Recent")
            rebuild();
    }

    void paint (juce::Graphics& g) override
    {
        paintPanel (g);

        // search glass icon
        icons::draw (g, icons::scan(), search.getBounds().toFloat().removeFromLeft (34.0f).withSizeKeepingCentre (16, 16), colours::dim, 1.5f);

        // chips
        for (auto& c : chipAreas)
        {
            const bool on = c.name == chip;
            auto r = c.area.toFloat();
            g.setColour (on ? colours::purple.withAlpha (0.85f) : colours::glassHi.withAlpha (0.5f));
            g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
            if (! on)
            {
                g.setColour (colours::edge);
                g.drawRoundedRectangle (r.reduced (0.5f), r.getHeight() * 0.5f, 1.0f);
            }
            g.setColour (on ? juce::Colours::white : colours::text);
            g.setFont (font (12.5f, Weight::medium));
            g.drawText (c.name + (c.count >= 0 ? "  " + juce::String (c.count) : juce::String()), c.area, juce::Justification::centred);
        }

        if (shown.isEmpty())
        {
            g.setColour (colours::dim);
            g.setFont (font (14.5f));
            g.drawFittedText (library.list.getNumTypes() == 0
                                  ? "No instruments yet. Press Scan plugins to find the VST3 instruments on this computer."
                                  : (chip == "Favorites" ? "No favourites yet. Click the star on an instrument card."
                                                         : "Nothing matches. Try another search or category."),
                              viewport.getBounds().reduced (20), juce::Justification::centred, 3);
        }
    }

    void resized() override
    {
        auto r = contentArea();
        auto header = titleArea();
        scanButton.setBounds (header.removeFromRight (130).withSizeKeepingCentre (130, 30));

        auto row = r.removeFromTop (34);
        search.setBounds (row.removeFromRight (juce::jmin (340, row.getWidth() / 3)));
        row.removeFromRight (12);
        layoutChips (row);
        r.removeFromTop (12);

        auto bottom = r.removeFromBottom (36);
        loadButton.setBounds (bottom.removeFromRight (200));
        r.removeFromBottom (8);
        viewport.setBounds (r);
        layoutGrid();
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        for (auto& c : chipAreas)
            if (c.area.contains (e.getPosition()))
            {
                chip = c.name;
                rebuild();
                return;
            }
    }

    PillButton scanButton { "Scan plugins", icons::scan() };

private:
    struct ChipArea { juce::String name; int count; juce::Rectangle<int> area; };

    // An instrument card. Art is generated from the plugin's name so every plugin looks distinct.
    struct Card : juce::Component
    {
        Card (Browser& b, const juce::PluginDescription& d) : owner (b), desc (d) { setRepaintsOnMouseActivity (true); }

        void paint (juce::Graphics& g) override
        {
            auto r = getLocalBounds().toFloat().reduced (2.0f);
            const bool sel = owner.selectedId == desc.createIdentifierString();
            const bool fav = owner.isFavourite (desc);

            g.setColour (colours::glassHi.withAlpha (isMouseOver (true) ? 0.55f : 0.35f));
            g.fillRoundedRectangle (r, 12.0f);

            auto art = r.removeFromTop (r.getHeight() - 52.0f).reduced (6.0f);
            const auto hash = (juce::uint32) desc.name.hashCode();
            const float hue = 0.70f + (float) (hash % 100) / 100.0f * 0.28f;   // violet .. pink .. blue range
            const auto a = juce::Colour::fromHSV (std::fmod (hue, 1.0f), 0.75f, 0.85f, 1.0f);
            const auto b = juce::Colour::fromHSV (std::fmod (hue + 0.12f, 1.0f), 0.8f, 0.25f, 1.0f);
            g.setGradientFill (juce::ColourGradient (a, art.getX(), art.getY(), b, art.getRight(), art.getBottom(), false));
            g.fillRoundedRectangle (art, 9.0f);
            // horizon glow
            g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.35f), art.getCentreX(), art.getBottom() - art.getHeight() * 0.35f,
                                                     juce::Colours::transparentWhite, art.getCentreX(), art.getY(), true));
            g.fillRoundedRectangle (art, 9.0f);

            const auto cat = (desc.category + " " + desc.name).toLowerCase();
            const auto icon = cat.contains ("piano") || cat.contains ("key") || cat.contains ("rhodes") || cat.contains ("organ") ? icons::piano()
                            : cat.contains ("drum") || cat.contains ("perc") || cat.contains ("beat") ? icons::recorder()
                            : icons::wave();
            icons::draw (g, icon, art.withSizeKeepingCentre (40, 40), juce::Colours::white.withAlpha (0.9f), 1.8f);

            starArea = juce::Rectangle<float> (art.getRight() - 30.0f, art.getY() + 6.0f, 24.0f, 24.0f);
            auto star = icons::star (12, 12, 8.5f, 3.8f);
            star.applyTransform (juce::AffineTransform::translation (starArea.getX(), starArea.getY()));
            if (fav) { g.setColour (colours::gold); g.fillPath (star); }
            icons::draw (g, icons::star (12, 12, 8.5f, 3.8f), starArea, fav ? colours::gold : juce::Colours::white.withAlpha (0.7f), 1.4f);

            auto t = r.reduced (10.0f, 4.0f);
            g.setColour (colours::text);
            g.setFont (font (14.0f, Weight::medium));
            g.drawText (desc.name, t.removeFromTop (22.0f), juce::Justification::centredLeft, true);
            g.setColour (colours::dim);
            g.setFont (font (11.5f));
            g.drawText (desc.manufacturerName, t.removeFromTop (18.0f), juce::Justification::centredLeft, true);

            if (sel)
            {
                g.setColour (colours::violet);
                g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (2.5f), 12.0f, 2.0f);
            }
        }

        void mouseUp (const juce::MouseEvent& e) override
        {
            if (starArea.contains (e.position)) { owner.toggleFavourite (desc); return; }
            owner.selectedId = desc.createIdentifierString();
            owner.grid.repaint();
        }

        void mouseDoubleClick (const juce::MouseEvent& e) override
        {
            if (! starArea.contains (e.position))
                owner.load (desc);
        }

        Browser& owner;
        juce::PluginDescription desc;
        juce::Rectangle<float> starArea;
    };

    juce::StringArray getList (const juce::String& key) const
    {
        juce::StringArray a;
        a.addLines (library.settings->getValue (key));
        a.removeEmptyStrings();
        return a;
    }

    void setList (const juce::String& key, const juce::StringArray& a)
    {
        library.settings->setValue (key, a.joinIntoString ("\n"));
        library.settings->saveIfNeeded();
    }

    bool isFavourite (const juce::PluginDescription& d) const { return getList ("favorites").contains (d.createIdentifierString()); }

    void toggleFavourite (const juce::PluginDescription& d)
    {
        auto f = getList ("favorites");
        const auto id = d.createIdentifierString();
        if (f.contains (id)) f.removeString (id); else f.add (id);
        setList ("favorites", f);
        rebuild();
    }

    void load (const juce::PluginDescription& d)
    {
        selectedId = d.createIdentifierString();
        if (onLoad) onLoad (d);
    }

    static juce::StringArray categoriesOf (const juce::PluginDescription& d)
    {
        juce::StringArray cats;
        cats.addTokens (d.category, "|", "");
        cats.removeString ("Instrument");
        cats.removeString ("Fx");
        cats.trim();
        cats.removeEmptyStrings();
        return cats;
    }

    void rebuild()
    {
        const auto all = library.instruments (search.getText().trim());
        const auto favs = getList ("favorites");
        const auto recent = getList ("recent");

        // Category chips with counts (from the whole library, not just the search result)
        std::map<juce::String, int> counts;
        for (auto& d : library.instruments ({}))
            for (auto& c : categoriesOf (d))
                ++counts[c];

        chipNames = { "All", "Favorites", "Recent" };
        chipCounts = { -1, -1, -1 };
        for (auto& [name, n] : counts)
        {
            chipNames.add (name);
            chipCounts.add (n);
        }
        if (! chipNames.contains (chip))
            chip = "All";

        shown.clear();
        if (chip == "Recent")
        {
            for (auto& id : recent)
                for (auto& d : all)
                    if (d.createIdentifierString() == id)
                        shown.add (d);
        }
        else
        {
            for (auto& d : all)
            {
                const auto id = d.createIdentifierString();
                if (chip == "All" || (chip == "Favorites" && favs.contains (id)) || categoriesOf (d).contains (chip))
                    shown.add (d);
            }
        }

        cards.clear();
        for (auto& d : shown)
            grid.addAndMakeVisible (cards.add (new Card (*this, d)));

        resized();
        repaint();
    }

    void layoutChips (juce::Rectangle<int> row)
    {
        chipAreas.clear();
        const auto f = font (12.5f, Weight::medium);
        for (int i = 0; i < chipNames.size(); ++i)
        {
            const auto label = chipNames[i] + (chipCounts[i] >= 0 ? "  " + juce::String (chipCounts[i]) : juce::String());
            const int w = (int) juce::GlyphArrangement::getStringWidth (f, label) + 28;
            if (w > row.getWidth())
                break;
            chipAreas.push_back ({ chipNames[i], chipCounts[i], row.removeFromLeft (w).withSizeKeepingCentre (w, 30) });
            row.removeFromLeft (8);
        }
    }

    void layoutGrid()
    {
        const int w = viewport.getMaximumVisibleWidth();
        const int cardW = 168, cardH = 176, gap = 12;
        const int cols = juce::jmax (1, (w + gap) / (cardW + gap));
        const int actualW = (w - gap * (cols - 1)) / cols;
        for (int i = 0; i < cards.size(); ++i)
            cards[i]->setBounds ((i % cols) * (actualW + gap), (i / cols) * (cardH + gap), actualW, cardH);
        grid.setSize (w, juce::jmax (1, ((cards.size() + cols - 1) / cols) * (cardH + gap)));
    }

    void changeListenerCallback (juce::ChangeBroadcaster*) override { rebuild(); }

    Library& library;
    juce::TextEditor search;
    juce::Viewport viewport;
    juce::Component grid;
    juce::OwnedArray<Card> cards;
    juce::Array<juce::PluginDescription> shown;
    juce::StringArray chipNames;
    juce::Array<int> chipCounts;
    std::vector<ChipArea> chipAreas;
    juce::String chip { "All" }, selectedId;
    int target = 0;
    PillButton loadButton { "Load into layer 1", {}, true };
};

} // namespace midiox
