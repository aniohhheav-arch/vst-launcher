#pragma once

#include "Categories.h"
#include "Scanner.h"
#include "Widgets.h"

namespace midiox
{
inline juce::Image categoryArt (const juce::String& key)
{
    using namespace BinaryData;
    static const std::map<juce::String, std::pair<const char*, int>> art {
        { "Keyboards",              { keyboards_jpg, keyboards_jpgSize } },
        { "Orchestral",             { orchestral_jpg, orchestral_jpgSize } },
        { "Synthesizers",           { synthesizers_jpg, synthesizers_jpgSize } },
        { "Drums & Percussion",     { drums_jpg, drums_jpgSize } },
        { "Bass",                   { bass_jpg, bass_jpgSize } },
        { "Guitars & Strings",      { guitars_jpg, guitars_jpgSize } },
        { "Vocals & Choir",         { vocals_jpg, vocals_jpgSize } },
        { "World Instruments",      { world_jpg, world_jpgSize } },
        { "Sound Design & Effects", { sounddesign_jpg, sounddesign_jpgSize } },
        { "Mixing & Processing",    { mixing_jpg, mixing_jpgSize } },
        { "Samplers & Players",     { samplers_jpg, samplers_jpgSize } },
        { "Favorites",              { favorites_jpg, favorites_jpgSize } },
        { "Recent",                 { recent_jpg, recent_jpgSize } },
        { "Uncategorized",          { uncategorized_jpg, uncategorized_jpgSize } },
    };
    auto it = art.find (key);
    return it != art.end() ? image (it->second.first, it->second.second) : image (collections_jpg, collections_jpgSize);
}

//==============================================================================
// The instrument library: category cards -> sub-categories -> plugin cards, with filters and search.
class LibraryBrowser : public GlassPanel, private juce::ChangeListener, private juce::Timer
{
public:
    LibraryBrowser (Library& lib, categories::Prefs& p, Scanner& s)
        : GlassPanel ("Library"), library (lib), prefs (p), scanner (s)
    {
        search.setTextToShowWhenEmpty ("Search the whole library", colours::faint);
        search.setFont (font (14.0f));
        search.setIndents (34, 8);
        search.onTextChange = [this] { rebuild(); };
        search.onReturnKey  = [this] { if (! shownPlugins.isEmpty()) activate (shownPlugins.getReference (0)); };
        addAndMakeVisible (search);

        for (auto* c : { &makerBox, &typeBox, &formatBox })
        {
            addAndMakeVisible (c);
            c->onChange = [this] { rebuild(); };
        }
        typeBox.addItemList ({ "Instruments", "Effects", "Instruments and effects" }, 1);
        typeBox.setSelectedId (1, juce::dontSendNotification);
        formatBox.addItemList ({ "All formats", "VST3" }, 1);
        formatBox.setSelectedId (1, juce::dontSendNotification);
        formatBox.setTooltip ("MIDIOX hosts VST3 plugins");

        for (auto* b : { &backButton, &gridButton, &listButton, &favButton, &rescanButton, &foldersButton, &cancelButton, &failedButton, &loadButton })
            addAndMakeVisible (b);
        gridButton.setToggleState (true, juce::dontSendNotification);
        gridButton.onClick = [this] { setListView (false); };
        listButton.onClick = [this] { setListView (true); };
        favButton.setClickingTogglesState (true);
        favButton.onClick = [this] { rebuild(); };
        backButton.onClick = [this] { category = {}; sub = {}; rebuild(); };
        rescanButton.onClick = [this] { scanner.start (juce::ModifierKeys::currentModifiers.isShiftDown()); };
        rescanButton.setTooltip ("Look for new, changed and removed plugins. Shift-click to re-identify everything.");
        cancelButton.onClick = [this] { juce::Thread::launch ([this] { scanner.cancel(); }); };
        foldersButton.onClick = [this] { if (onFolders) onFolders(); };
        failedButton.onClick = [this] { showFailures(); };
        loadButton.onClick = [this] { for (auto& d : shownPlugins) if (d.createIdentifierString() == selectedId) activate (d); };

        viewport.setViewedComponent (&content, false);
        viewport.setScrollBarsShown (true, false);
        viewport.setScrollBarThickness (8);
        addAndMakeVisible (viewport);

        library.list.addChangeListener (this);
        startTimerHz (8);
        rebuild();
    }

    ~LibraryBrowser() override { library.list.removeChangeListener (this); }

    std::function<void (const juce::PluginDescription&)> onLoad;
    std::function<void (const juce::PluginDescription&, int)> onLoadIntoLayer;
    std::function<void()> onFolders;

    void setTargetLayer (int i)
    {
        target = i;
        loadButton.setButtonText ("Load into layer " + juce::String (i + 1));
    }

    void setLoading (const juce::String& id) { loadingId = id; content.repaint(); }
    void focusSearch() { search.grabKeyboardFocus(); }

    void openCategory (const juce::String& c) { category = c; sub = {}; search.clear(); rebuild(); }

    //==============================================================================
    void paint (juce::Graphics& g) override
    {
        paintPanel (g);
        icons::draw (g, icons::scan(), search.getBounds().toFloat().removeFromLeft (34.0f).withSizeKeepingCentre (16, 16), colours::dim, 1.5f);

        // Breadcrumb
        if (category.isNotEmpty())
        {
            auto t = titleArea().withTrimmedLeft (backButton.getRight() - 10);
            g.setColour (colours::dim);
            g.setFont (font (16.0f, Weight::medium));
            g.drawText (prefs.displayName (category), t, juce::Justification::centredLeft);
        }

        // Scan status line
        auto s = scanner.status();
        auto line = scanArea.toFloat();
        g.setColour (colours::dim);
        g.setFont (font (12.5f));
        juce::String text;
        if (s.running)
        {
            text = s.total == 0 ? "Checking your plugin folders..."
                                : "Identifying new plugins: " + juce::String (s.done) + " of " + juce::String (s.total)
                                    + (s.current.isNotEmpty() ? " (" + s.current + ")" : juce::String());
            auto bar = line.removeFromBottom (3.0f);
            g.setColour (colours::glassHi);
            g.fillRoundedRectangle (bar, 1.5f);
            g.setColour (colours::violet);
            g.fillRoundedRectangle (bar.withWidth (s.total > 0 ? bar.getWidth() * (float) s.done / (float) s.total : bar.getWidth() * 0.08f), 1.5f);
            g.setColour (colours::text);
        }
        else
        {
            text = juce::String (library.list.getNumTypes()) + " plugins";
            if (s.added > 0)   text << ", " << s.added << " new";
            if (s.removed > 0) text << ", " << s.removed << " removed";
            text << (s.cancelled ? ". Scan cancelled." : ". Up to date.");
        }
        g.drawText (text, line.toNearestInt(), juce::Justification::centredLeft, true);

        if (shownPlugins.isEmpty() && shownCategories.isEmpty())
        {
            g.setColour (colours::dim);
            g.setFont (font (14.5f));
            g.drawFittedText (library.list.getNumTypes() == 0
                                  ? (s.running ? "Looking for your plugins. They'll appear here as they're found."
                                               : "No plugins found. Press Rescan, or add a folder with Folders.")
                                  : "Nothing matches. Try another search, category or filter.",
                              viewport.getBounds().reduced (20), juce::Justification::centred, 3);
        }
    }

    void resized() override
    {
        auto r = contentArea();
        auto header = titleArea();
        backButton.setVisible (category.isNotEmpty());
        backButton.setBounds (header.getX() + 70, header.getY() - 1, 70, 28);

        auto hr = header;
        listButton.setBounds (hr.removeFromRight (34).withSizeKeepingCentre (34, 28));
        hr.removeFromRight (4);
        gridButton.setBounds (hr.removeFromRight (34).withSizeKeepingCentre (34, 28));
        hr.removeFromRight (14);
        foldersButton.setBounds (hr.removeFromRight (90).withSizeKeepingCentre (90, 28));
        hr.removeFromRight (6);
        const bool running = scanner.isScanning();
        cancelButton.setVisible (running);
        rescanButton.setVisible (! running);
        (running ? cancelButton : rescanButton).setBounds (hr.removeFromRight (90).withSizeKeepingCentre (90, 28));
        hr.removeFromRight (6);
        const int failed = (int) library.failures().size();
        failedButton.setVisible (failed > 0 && ! running);
        failedButton.setButtonText (juce::String (failed) + " couldn't be scanned");
        if (failedButton.isVisible())
        {
            failedButton.setBounds (hr.removeFromRight (180).withSizeKeepingCentre (180, 28));
            hr.removeFromRight (6);
        }
        scanArea = hr.withTrimmedLeft (category.isNotEmpty() ? 360 : 110).reduced (0, 2);

        auto row = r.removeFromTop (34);
        search.setBounds (row.removeFromRight (juce::jmin (300, row.getWidth() / 4)));
        row.removeFromRight (10);
        favButton.setBounds (row.removeFromRight (110));
        row.removeFromRight (8);
        formatBox.setBounds (row.removeFromRight (120));
        row.removeFromRight (8);
        typeBox.setBounds (row.removeFromRight (190));
        row.removeFromRight (8);
        makerBox.setBounds (row.removeFromRight (190));
        row.removeFromRight (12);
        chipRow = row;
        layoutChips();
        r.removeFromTop (10);

        auto bottom = r.removeFromBottom (34);
        loadButton.setBounds (bottom.removeFromRight (200));
        r.removeFromBottom (8);
        viewport.setBounds (r);
        layoutItems();
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        for (auto& c : chips)
            if (c.area.contains (e.getPosition()))
            {
                if (e.mods.isPopupMenu() && c.key.isNotEmpty())
                    return subMenu (c.key);
                sub = c.key;
                rebuild();
                return;
            }
    }

private:
    struct Chip { juce::String key, label; juce::Rectangle<int> area; };

    //==============================================================================
    // Category card on the library home page.
    struct CategoryCard : juce::Component
    {
        CategoryCard (LibraryBrowser& b, juce::String keyIn, int instrumentsIn, int effectsIn, int subsIn)
            : owner (b), key (std::move (keyIn)), instruments (instrumentsIn), effects (effectsIn), subs (subsIn)
        {
            art = categoryArt (key);
            setRepaintsOnMouseActivity (true);
        }

        void paint (juce::Graphics& g) override
        {
            auto r = getLocalBounds().toFloat().reduced (3.0f);
            juce::Path clip;
            clip.addRoundedRectangle (r, 12.0f);
            {
                juce::Graphics::ScopedSaveState s (g);
                g.reduceClipRegion (clip);
                drawCover (g, art, owner.listView ? r.withWidth (r.getHeight() * 1.6f) : r);
                if (owner.listView)
                {
                    g.setColour (colours::glassHi.withAlpha (isMouseOver() ? 0.55f : 0.35f));
                    g.fillRect (r.withTrimmedLeft (r.getHeight() * 1.6f));
                }
                else
                {
                    g.setGradientFill (juce::ColourGradient (juce::Colours::transparentBlack, 0, r.getCentreY() - 10.0f,
                                                             juce::Colour (0xe0070510), 0, r.getBottom(), false));
                    g.fillRect (r);
                }
            }
            g.setColour (isMouseOver() ? colours::violet : colours::edge);
            g.drawRoundedRectangle (r, 12.0f, isMouseOver() ? 1.6f : 1.0f);

            auto t = owner.listView ? r.withTrimmedLeft (r.getHeight() * 1.6f + 14.0f) : r.reduced (14.0f, 10.0f).withTrimmedTop (r.getHeight() - 58.0f);
            g.setColour (colours::text);
            g.setFont (font (owner.listView ? 15.0f : 16.0f, Weight::semibold));
            g.drawText (owner.prefs.displayName (key), t.removeFromTop (24.0f), juce::Justification::centredLeft, true);

            juce::String info = juce::String (instruments) + (instruments == 1 ? " instrument" : " instruments");
            if (effects > 0)
                info = (instruments > 0 ? info + ", " : juce::String()) + juce::String (effects) + (effects == 1 ? " effect" : " effects");
            if (subs > 0)
                info << ", " << subs << " types";
            g.setColour (colours::dim);
            g.setFont (font (12.0f));
            g.drawText (info, t.removeFromTop (18.0f), juce::Justification::centredLeft, true);
        }

        void mouseUp (const juce::MouseEvent& e) override
        {
            if (e.mods.isPopupMenu()) owner.categoryMenu (key);
            else owner.openCategory (key);
        }

        LibraryBrowser& owner;
        juce::String key;
        int instruments, effects, subs;
        juce::Image art;
    };

    // Plugin card (grid) or row (list).
    struct PluginCard : juce::Component
    {
        PluginCard (LibraryBrowser& b, const juce::PluginDescription& d) : owner (b), desc (d)
        {
            const auto cats = owner.prefs.categoriesFor (d);
            juce::String main;
            for (auto& c : cats)
                if (! c.contains ("/") && owner.prefs.isBuiltIn (c)) { main = c; break; }
            art = owner.library.artworkFor (d).existsAsFile() ? juce::ImageFileFormat::loadFrom (owner.library.artworkFor (d)) : juce::Image();
            if (! art.isValid())
            {
                art = categoryArt (main.isEmpty() ? juce::String (categories::uncategorized()) : main);
                tinted = true;
            }
            for (auto& c : cats)
                if (c.contains ("/"))
                {
                    tag = c.fromFirstOccurrenceOf ("/", false, false);
                    break;
                }
            if (tag.isEmpty() && cats.size() > 0)
                tag = owner.prefs.displayName (cats[0]);
            setRepaintsOnMouseActivity (true);
        }

        void paint (juce::Graphics& g) override
        {
            const auto id = desc.createIdentifierString();
            const bool sel = owner.selectedId == id;
            const bool fav = owner.library.isFavourite (desc);
            const bool loading = owner.loadingId == id;
            auto r = getLocalBounds().toFloat().reduced (2.0f);

            g.setColour (colours::glassHi.withAlpha (isMouseOver (true) ? 0.55f : 0.3f));
            g.fillRoundedRectangle (r, 12.0f);

            auto artArea = owner.listView ? r.removeFromLeft (r.getHeight() * 1.5f).reduced (4.0f)
                                          : r.removeFromTop (r.getHeight() - 56.0f).reduced (6.0f);
            {
                juce::Path clip;
                clip.addRoundedRectangle (artArea, 9.0f);
                juce::Graphics::ScopedSaveState s (g);
                g.reduceClipRegion (clip);
                drawCover (g, art, artArea);
                if (tinted) // each plugin gets its own hue over its category art
                {
                    const auto hue = (float) ((juce::uint32) desc.name.hashCode() % 1000) / 1000.0f;
                    g.setColour (juce::Colour::fromHSV (hue, 0.7f, 0.9f, 0.18f));
                    g.fillRect (artArea);
                }
                if (! owner.listView)
                {
                    g.setColour (juce::Colours::white.withAlpha (0.92f));
                    g.setFont (font (13.0f, Weight::semibold));
                    g.drawText (desc.manufacturerName.toUpperCase().substring (0, 18), artArea.reduced (10.0f, 8.0f), juce::Justification::topLeft, true);
                }
                if (loading)
                {
                    g.setColour (juce::Colour (0xc0070510));
                    g.fillRect (artArea);
                    g.setColour (colours::lavender);
                    g.setFont (font (13.0f, Weight::medium));
                    g.drawText ("Loading...", artArea, juce::Justification::centred);
                }
            }

            starArea = owner.listView ? r.removeFromRight (34.0f).withSizeKeepingCentre (22, 22)
                                      : juce::Rectangle<float> (artArea.getRight() - 30.0f, artArea.getY() + 6.0f, 24.0f, 24.0f);
            auto star = icons::star (12, 12, 8.5f, 3.8f);
            star.applyTransform (juce::AffineTransform::scale (starArea.getWidth() / 24.0f).translated (starArea.getX(), starArea.getY()));
            if (fav) { g.setColour (colours::gold); g.fillPath (star); }
            icons::draw (g, icons::star (12, 12, 8.5f, 3.8f), starArea, fav ? colours::gold : juce::Colours::white.withAlpha (0.75f), 1.4f);

            auto t = r.reduced (10.0f, 4.0f);
            if (owner.listView)
            {
                auto right = t.removeFromRight (t.getWidth() * 0.45f);
                g.setColour (colours::text);
                g.setFont (font (14.0f, Weight::medium));
                g.drawText (desc.name, t.removeFromTop (t.getHeight() * 0.5f), juce::Justification::bottomLeft, true);
                g.setColour (colours::dim);
                g.setFont (font (12.0f));
                g.drawText (desc.manufacturerName, t, juce::Justification::topLeft, true);
                g.drawText (tag + "   " + (desc.isInstrument ? "Instrument" : "Effect") + "   " + desc.pluginFormatName,
                            right, juce::Justification::centredLeft, true);
            }
            else
            {
                g.setColour (colours::text);
                g.setFont (font (14.0f, Weight::medium));
                g.drawText (desc.name, t.removeFromTop (22.0f), juce::Justification::centredLeft, true);
                g.setColour (colours::dim);
                g.setFont (font (11.5f));
                g.drawText (tag.isNotEmpty() ? tag : desc.manufacturerName, t.removeFromTop (18.0f), juce::Justification::centredLeft, true);
            }

            if (! desc.isInstrument)
            {
                auto badge = juce::Rectangle<float> (owner.listView ? artArea.getRight() - 40.0f : artArea.getX() + 8.0f, artArea.getBottom() - 24.0f, 34.0f, 18.0f);
                g.setColour (colours::void_.withAlpha (0.8f));
                g.fillRoundedRectangle (badge, 9.0f);
                g.setColour (colours::lavender);
                g.setFont (font (10.5f, Weight::semibold));
                g.drawText ("FX", badge, juce::Justification::centred);
            }

            if (sel)
            {
                g.setColour (colours::violet);
                g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (2.5f), 12.0f, 2.0f);
            }
        }

        void mouseUp (const juce::MouseEvent& e) override
        {
            if (e.mods.isPopupMenu()) { owner.pluginMenu (desc, this); return; }
            if (starArea.contains (e.position)) { owner.library.toggleFavourite (desc); return; }
            owner.selectedId = desc.createIdentifierString();
            owner.content.repaint();
        }

        void mouseDoubleClick (const juce::MouseEvent& e) override
        {
            if (! starArea.contains (e.position))
                owner.activate (desc);
        }

        LibraryBrowser& owner;
        juce::PluginDescription desc;
        juce::Image art;
        juce::String tag;
        bool tinted = false;
        juce::Rectangle<float> starArea;
    };

    //==============================================================================
    void setListView (bool l)
    {
        listView = l;
        gridButton.setToggleState (! l, juce::dontSendNotification);
        listButton.setToggleState (l, juce::dontSendNotification);
        rebuild();
    }

    bool passesFilters (const juce::PluginDescription& d) const
    {
        const int type = typeBox.getSelectedId();
        if (type == 1 && ! d.isInstrument) return false;
        if (type == 2 && d.isInstrument)   return false;
        if (makerBox.getSelectedId() > 1 && d.manufacturerName != makerBox.getText()) return false;
        if (formatBox.getSelectedId() == 2 && d.pluginFormatName != "VST3") return false;
        if (favButton.getToggleState() && ! library.isFavourite (d)) return false;

        const auto q = search.getText().trim();
        if (q.isNotEmpty())
        {
            const auto hay = d.name + " " + d.manufacturerName + " " + d.category + " " + prefs.categoriesFor (d).joinIntoString (" ");
            juce::StringArray words;
            words.addTokens (q, " ", "");
            for (auto& w : words)
                if (w.isNotEmpty() && ! hay.containsIgnoreCase (w))
                    return false;
        }
        return true;
    }

    bool inCategory (const juce::PluginDescription& d, const juce::String& cat, const juce::String& subCat) const
    {
        if (cat == "Favorites") return library.isFavourite (d);
        if (cat == "Recent")    return library.getList ("recent").contains (d.createIdentifierString());
        const auto cats = prefs.categoriesFor (d);
        return subCat.isEmpty() ? cats.contains (cat) : cats.contains (cat + "/" + subCat);
    }

    void rebuild()
    {
        const auto all = library.plugins();
        const auto hidden = prefs.hiddenCategories();

        // Maker filter choices
        {
            const auto current = makerBox.getText();
            juce::StringArray makers;
            for (auto& d : all)
                if (d.manufacturerName.isNotEmpty())
                    makers.addIfNotAlreadyThere (d.manufacturerName);
            makers.sortNatural();
            makerBox.clear (juce::dontSendNotification);
            makerBox.addItem ("All makers", 1);
            makerBox.addItemList (makers, 2);
            const int idx = makers.indexOf (current);
            makerBox.setSelectedId (idx >= 0 ? idx + 2 : 1, juce::dontSendNotification);
        }

        shownCategories.clear();
        shownPlugins.clear();
        const bool home = category.isEmpty() && search.getText().trim().isEmpty() && ! favButton.getToggleState();

        if (home)
        {
            juce::StringArray keys { "Favorites", "Recent" };
            keys.addArray (prefs.mainCategories());
            keys.addArray (prefs.collectionNames());
            keys.add (categories::uncategorized());

            for (auto& k : keys)
            {
                if (hidden.contains (k))
                    continue;
                int inst = 0, fx = 0;
                for (auto& d : all)
                    if (passesFilters (d) && inCategory (d, k, {}))
                        (d.isInstrument ? inst : fx)++;
                const bool alwaysShow = k == "Favorites" || k == "Recent" || prefs.isCollection (k) || ! prefs.isBuiltIn (k);
                if (inst + fx > 0 || (alwaysShow && k != categories::uncategorized()))
                    shownCategories.add ({ k, inst, fx, prefs.subCategories (k).size() });
            }
        }
        else
        {
            for (auto& d : all)
                if (passesFilters (d) && (category.isEmpty() || inCategory (d, category, sub)))
                    shownPlugins.add (d);
        }

        // Sub-category chips (only those with plugins)
        chipKeys.clear();
        if (category.isNotEmpty())
        {
            chipKeys.add ({});
            for (auto& s : prefs.subCategories (category))
            {
                int n = 0;
                for (auto& d : all)
                    if (passesFilters (d) && inCategory (d, category, s))
                        ++n;
                if (n > 0)
                    chipKeys.add (s + "\t" + juce::String (n));
            }
        }

        categoryCards.clear();
        pluginCards.clear();
        for (auto& c : shownCategories)
            content.addAndMakeVisible (categoryCards.add (new CategoryCard (*this, c.key, c.instruments, c.effects, c.subs)));
        for (auto& d : shownPlugins)
            content.addAndMakeVisible (pluginCards.add (new PluginCard (*this, d)));

        loadButton.setVisible (! shownPlugins.isEmpty());
        resized();
        repaint();
    }

    void layoutChips()
    {
        chips.clear();
        auto row = chipRow;
        const auto f = font (12.5f, Weight::medium);
        for (auto& k : chipKeys)
        {
            const auto key = k.upToFirstOccurrenceOf ("\t", false, false);
            const auto label = key.isEmpty() ? juce::String ("All") : key + "  " + k.fromFirstOccurrenceOf ("\t", false, false);
            const int w = (int) juce::GlyphArrangement::getStringWidth (f, label) + 26;
            if (w > row.getWidth())
                break;
            chips.push_back ({ key, label, row.removeFromLeft (w).withSizeKeepingCentre (w, 30) });
            row.removeFromLeft (6);
        }
    }

    void paintOverChildren (juce::Graphics& g) override
    {
        const auto f = font (12.5f, Weight::medium);
        for (auto& c : chips)
        {
            const bool on = c.key == sub;
            auto r = c.area.toFloat();
            g.setColour (on ? colours::purple.withAlpha (0.85f) : colours::glassHi.withAlpha (0.5f));
            g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
            if (! on)
            {
                g.setColour (colours::edge);
                g.drawRoundedRectangle (r.reduced (0.5f), r.getHeight() * 0.5f, 1.0f);
            }
            g.setColour (on ? juce::Colours::white : colours::text);
            g.setFont (f);
            g.drawText (c.label, c.area, juce::Justification::centred);
        }
    }

    void layoutItems()
    {
        const int w = viewport.getMaximumVisibleWidth();
        const int gap = 12;
        int y = 0;

        auto place = [&] (auto& items, int cardW, int cardH, int listH)
        {
            if (items.isEmpty())
                return;
            if (listView)
            {
                for (auto* c : items) { c->setBounds (0, y, w, listH); y += listH + 6; }
                return;
            }
            const int cols = juce::jmax (1, (w + gap) / (cardW + gap));
            const int cw = (w - gap * (cols - 1)) / cols;
            for (int i = 0; i < items.size(); ++i)
                items[i]->setBounds ((i % cols) * (cw + gap), y + (i / cols) * (cardH + gap), cw, cardH);
            y += ((items.size() + cols - 1) / cols) * (cardH + gap);
        };

        place (categoryCards, 230, 150, 64);
        place (pluginCards, 172, 178, 58);
        content.setSize (w, juce::jmax (1, y));
    }

    void activate (const juce::PluginDescription& d)
    {
        selectedId = d.createIdentifierString();
        if (! d.isInstrument)
        {
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, d.name + " is an effect",
                                                    "Layers take instruments. Effects chains are coming in a later update, so effects can't be loaded yet.");
            return;
        }
        if (onLoad) onLoad (d);
    }

    //==============================================================================
    void pluginMenu (const juce::PluginDescription& d, juce::Component* target)
    {
        juce::PopupMenu m;
        m.addSectionHeader (d.name);

        juce::PopupMenu layersMenu;
        for (int i = 0; i < 4; ++i)
            layersMenu.addItem ("Layer " + juce::String (i + 1), d.isInstrument, false, [this, d, i] { if (onLoadIntoLayer) onLoadIntoLayer (d, i); });
        m.addSubMenu ("Load into", layersMenu, d.isInstrument);
        m.addItem ("Plugin info", [this, d] { showInfo (d); });
        m.addItem (library.isFavourite (d) ? "Remove from favourites" : "Add to favourites", [this, d] { library.toggleFavourite (d); });
        m.addSeparator();

        // Categories: tick to add or remove. Any change makes this plugin's categories yours.
        juce::PopupMenu catMenu;
        const auto current = prefs.categoriesFor (d);
        for (auto& main : prefs.mainCategories (true))
        {
            if (prefs.isCollection (main))
                continue;
            juce::PopupMenu subMenu;
            subMenu.addItem (prefs.displayName (main), true, current.contains (main), [this, d, main] { toggleCategory (d, main); });
            subMenu.addSeparator();
            for (auto& s : prefs.subCategories (main))
            {
                const auto path = main + "/" + s;
                subMenu.addItem (s, true, current.contains (path), [this, d, path] { toggleCategory (d, path); });
            }
            catMenu.addSubMenu (prefs.displayName (main), subMenu, true, nullptr, current.contains (main));
        }
        catMenu.addSeparator();
        catMenu.addItem ("Back to automatic", prefs.isOverridden (d), false, [this, d] { prefs.resetCategories (d); });
        m.addSubMenu ("Categories", catMenu);

        juce::PopupMenu colMenu;
        for (auto& c : prefs.collectionNames())
            colMenu.addItem (c, true, prefs.inCollection (c, d), [this, d, c] { prefs.toggleInCollection (c, d); });
        colMenu.addSeparator();
        colMenu.addItem ("New collection...", [this, d] { askName ("New collection", {}, [this, d] (const juce::String& n) { prefs.addCollection (n); prefs.toggleInCollection (n, d); }); });
        m.addSubMenu ("Collections", colMenu);

        m.addItem ("Set artwork...", [this, d] { chooseArtwork (d); });
        if (library.artworkFor (d).existsAsFile())
            m.addItem ("Use category artwork", [this, d] { library.setArtwork (d, {}); });

        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (target));
    }

    void toggleCategory (const juce::PluginDescription& d, const juce::String& path)
    {
        auto cats = prefs.categoriesFor (d);
        for (auto& c : prefs.collectionNames())
            cats.removeString (c);
        cats.removeString (categories::uncategorized());
        if (cats.contains (path))
        {
            cats.removeString (path);
            if (! path.contains ("/")) // removing a main category removes its sub-categories too
                for (int i = cats.size(); --i >= 0;)
                    if (cats[i].startsWith (path + "/"))
                        cats.remove (i);
        }
        else
        {
            cats.add (path);
        }
        prefs.setCategories (d, cats);
    }

    void categoryMenu (const juce::String& key)
    {
        juce::PopupMenu m;
        m.addSectionHeader (prefs.displayName (key));
        const bool special = key == "Favorites" || key == "Recent" || key == categories::uncategorized();
        m.addItem ("Rename...", ! special, false, [this, key] { askName ("Rename category", prefs.displayName (key), [this, key] (const juce::String& n) { prefs.rename (key, n); }); });
        m.addItem ("Hide", true, false, [this, key] { prefs.hide (key, true); });
        if (! prefs.isBuiltIn (key) && ! special)
            m.addItem ("Delete", [this, key] { prefs.deleteCustom (key); });
        if (prefs.isBuiltIn (key) || ! prefs.isCollection (key))
            m.addItem ("Add a sub-category...", ! special, false, [this, key] { askName ("New sub-category in " + prefs.displayName (key), {}, [this, key] (const juce::String& n) { prefs.addCategory (key + "/" + n); }); });
        m.addSeparator();
        addLibraryItems (m);
        m.showMenuAsync ({});
    }

    void subMenu (const juce::String& s)
    {
        juce::PopupMenu m;
        m.addSectionHeader (s);
        m.addItem ("Rename...", [this, s] { askName ("Rename sub-category", s, [this, s] (const juce::String& n) { prefs.rename (category + "/" + s, n); }); });
        m.showMenuAsync ({});
    }

    void addLibraryItems (juce::PopupMenu& m)
    {
        m.addItem ("New category...", [this] { askName ("New category", {}, [this] (const juce::String& n) { prefs.addCategory (n); }); });
        m.addItem ("New collection...", [this] { askName ("New collection", {}, [this] (const juce::String& n) { prefs.addCollection (n); }); });
        juce::PopupMenu hiddenMenu;
        for (auto& h : prefs.hiddenCategories())
            hiddenMenu.addItem (prefs.displayName (h), [this, h] { prefs.hide (h, false); });
        m.addSubMenu ("Show hidden", hiddenMenu, ! prefs.hiddenCategories().isEmpty());
        m.addItem ("Restore default categories", [this]
        {
            juce::AlertWindow::showAsync (juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::QuestionIcon)
                                              .withTitle ("Restore default categories?")
                                              .withMessage ("This removes your own categories, collections, renames and every category you set by hand. Favourites stay.")
                                              .withButton ("Restore", 1).withButton ("Cancel", 0),
                                          [this] (int r) { if (r == 1) prefs.restoreDefaults(); });
        });
    }

    void askName (const juce::String& title, const juce::String& current, std::function<void (const juce::String&)> done)
    {
        auto* w = new juce::AlertWindow (title, {}, juce::MessageBoxIconType::NoIcon);
        w->addTextEditor ("name", current, "Name");
        w->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
        w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
        w->enterModalState (true, juce::ModalCallbackFunction::create ([w, done] (int r)
        {
            const auto n = w->getTextEditorContents ("name").trim().removeCharacters ("\t\n");
            if (r == 1 && n.isNotEmpty())
                done (n);
        }), true);
    }

    void showInfo (const juce::PluginDescription& d)
    {
        const auto file = juce::File (d.fileOrIdentifier);
        juce::String msg;
        msg << "Maker: " << (d.manufacturerName.isEmpty() ? "Unknown" : d.manufacturerName) << "\n"
            << "Type: " << (d.isInstrument ? "Instrument" : "Effect") << "\n"
            << "Format: " << d.pluginFormatName << (d.version.isNotEmpty() ? "  (version " + d.version + ")" : juce::String()) << "\n"
            << "Plugin category: " << (d.category.isEmpty() ? "Not given" : d.category.replace ("|", ", ")) << "\n"
            << "MIDIOX categories: " << prefs.categoriesFor (d).joinIntoString (", ") << (prefs.isOverridden (d) ? "  (set by you)" : "  (automatic)") << "\n"
            << "Status: " << (file.exists() ? "Installed" : "File missing") << "\n"
            << "Location: " << d.fileOrIdentifier;
        juce::AlertWindow::showAsync (juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::InfoIcon)
                                          .withTitle (d.name).withMessage (msg).withButton ("Close", 0).withButton ("Show in folder", 1),
                                      [file] (int r) { if (r == 1) file.revealToUser(); });
    }

    void showFailures()
    {
        juce::String msg;
        for (auto& f : library.failures())
            msg << juce::File (f.path).getFileNameWithoutExtension() << ": " << f.reason << "\n";
        msg << "\nThese are skipped until the plugin file changes. Retry tries them again now.";
        juce::AlertWindow::showAsync (juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::WarningIcon)
                                          .withTitle ("Plugins that couldn't be scanned").withMessage (msg)
                                          .withButton ("Retry", 1).withButton ("Close", 0),
                                      [this] (int r) { if (r == 1) scanner.start (true); });
    }

    void chooseArtwork (const juce::PluginDescription& d)
    {
        chooser = std::make_unique<juce::FileChooser> ("Choose a picture for " + d.name,
                                                       juce::File::getSpecialLocation (juce::File::userPicturesDirectory), "*.jpg;*.jpeg;*.png");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this, d] (const juce::FileChooser& fc) { if (fc.getResult().existsAsFile()) library.setArtwork (d, fc.getResult()); });
    }

    void changeListenerCallback (juce::ChangeBroadcaster*) override
    {
        // Coalesce bursts of changes while a scan adds plugins.
        rebuildPending = true;
    }

    void timerCallback() override
    {
        const bool running = scanner.isScanning();
        if (rebuildPending)
        {
            rebuildPending = false;
            rebuild();
        }
        else if (running || running != wasRunning)
        {
            resized();
            repaint (getLocalBounds().removeFromTop (60));
        }
        wasRunning = running;
    }

    struct ShownCategory { juce::String key; int instruments, effects, subs; };

    Library& library;
    categories::Prefs& prefs;
    Scanner& scanner;

    juce::TextEditor search;
    juce::ComboBox makerBox, typeBox, formatBox;
    PillButton backButton { "Back" }, gridButton { {}, icons::setups() }, listButton { {}, icons::library() },
               favButton { "Favourites", icons::star() }, rescanButton { "Rescan", icons::scan() },
               foldersButton { "Folders" }, cancelButton { "Cancel" }, failedButton { "" },
               loadButton { "Load into layer 1", {}, true };
    juce::Viewport viewport;
    juce::Component content;
    juce::OwnedArray<CategoryCard> categoryCards;
    juce::OwnedArray<PluginCard> pluginCards;
    juce::Array<ShownCategory> shownCategories;
    juce::Array<juce::PluginDescription> shownPlugins;
    juce::StringArray chipKeys;
    std::vector<Chip> chips;
    juce::Rectangle<int> chipRow, scanArea;
    juce::String category, sub, selectedId, loadingId;
    std::unique_ptr<juce::FileChooser> chooser;
    bool listView = false, rebuildPending = false, wasRunning = false;
    int target = 0;
};

} // namespace midiox
