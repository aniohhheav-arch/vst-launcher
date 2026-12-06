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

} // namespace midiox
