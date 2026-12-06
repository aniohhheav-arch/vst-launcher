#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

// Plugin library: the cached list of scanned plugins plus everything the user decided about them
// (favourites, recent, categories, artwork, scan failures, extra folders).
// Stored in %APPDATA%\MIDIOX\MIDIOX.settings so the next launch shows everything instantly.
class Library : private juce::ChangeListener
{
public:
    Library()
    {
        juce::addDefaultFormatsToManager (formats);

        juce::PropertiesFile::Options o;
        o.applicationName     = "MIDIOX";
        o.folderName          = "MIDIOX";
        o.filenameSuffix      = ".settings";
        o.osxLibrarySubFolder = "Application Support";
        settings = std::make_unique<juce::PropertiesFile> (o);

        if (auto xml = settings->getXmlValue ("pluginList"))
            list.recreateFromXml (*xml);

        list.addChangeListener (this);
    }

    ~Library() override { list.removeChangeListener (this); }

    static juce::File dataDir()
    {
        auto d = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("MIDIOX");
        d.createDirectory();
        return d;
    }

    juce::AudioPluginFormat* vst3() const
    {
        for (auto* f : formats.getFormats())
            if (f->getName() == "VST3")
                return f;
        return nullptr;
    }

    //==============================================================================
    // Where to look: the standard VST3 folders plus any the user added.
    juce::FileSearchPath extraFolders() const { return juce::FileSearchPath (settings->getValue ("extraFolders")); }
    void setExtraFolders (const juce::FileSearchPath& p) { settings->setValue ("extraFolders", p.toString()); settings->saveIfNeeded(); }

    juce::FileSearchPath searchPath() const
    {
        juce::FileSearchPath p;
        if (auto* f = vst3())
            p = f->getDefaultLocationsToSearch();
        auto extra = extraFolders();
        for (int i = 0; i < extra.getNumPaths(); ++i)
            p.addIfNotAlreadyThere (extra.getRawString (i));
        return p;
    }

    //==============================================================================
    // Plugins that crashed, hung or failed to identify. Not retried until the file changes.
    struct Failure { juce::String path, reason; juce::int64 modTime = 0; };

    std::vector<Failure> failures() const
    {
        std::vector<Failure> out;
        if (auto xml = settings->getXmlValue ("scanFailures"))
            for (auto* e : xml->getChildIterator())
                out.push_back ({ e->getStringAttribute ("path"), e->getStringAttribute ("reason"),
                                 e->getStringAttribute ("modTime").getLargeIntValue() });
        return out;
    }

    void setFailures (const std::vector<Failure>& fs)
    {
        juce::XmlElement xml ("FAILURES");
        for (auto& f : fs)
        {
            auto* e = xml.createNewChildElement ("F");
            e->setAttribute ("path", f.path);
            e->setAttribute ("reason", f.reason);
            e->setAttribute ("modTime", juce::String (f.modTime));
        }
        const juce::ScopedLock sl (settingsLock);
        settings->setValue ("scanFailures", &xml);
        settings->saveIfNeeded();
    }

    static juce::int64 modTime (const juce::String& path)
    {
        return juce::File (path).getLastModificationTime().toMilliseconds();
    }

    //==============================================================================
    juce::Array<juce::PluginDescription> plugins() const
    {
        auto all = list.getTypes();
        std::sort (all.begin(), all.end(), [] (const auto& a, const auto& b) { return a.name.compareNatural (b.name) < 0; });
        return all;
    }

    juce::StringArray getList (const juce::String& key) const
    {
        juce::StringArray a;
        a.addLines (settings->getValue (key));
        a.removeEmptyStrings();
        return a;
    }

    void setList (const juce::String& key, const juce::StringArray& a)
    {
        settings->setValue (key, a.joinIntoString ("\n"));
        settings->saveIfNeeded();
    }

    bool isFavourite (const juce::PluginDescription& d) const { return getList ("favorites").contains (d.createIdentifierString()); }

    void toggleFavourite (const juce::PluginDescription& d)
    {
        auto f = getList ("favorites");
        const auto id = d.createIdentifierString();
        if (f.contains (id)) f.removeString (id); else f.add (id);
        setList ("favorites", f);
        list.sendChangeMessage();
    }

    void noteLoaded (const juce::PluginDescription& d)
    {
        auto recent = getList ("recent");
        recent.removeString (d.createIdentifierString());
        recent.insert (0, d.createIdentifierString());
        recent.removeRange (16, recent.size());
        setList ("recent", recent);
    }

    // Optional picture the user chose for a plugin.
    juce::File artworkFor (const juce::PluginDescription& d) const
    {
        const auto path = settings->getValue ("art:" + d.createIdentifierString());
        return juce::File::isAbsolutePath (path) ? juce::File (path) : juce::File();
    }

    void setArtwork (const juce::PluginDescription& d, const juce::File& f)
    {
        settings->setValue ("art:" + d.createIdentifierString(), f.getFullPathName());
        settings->saveIfNeeded();
        list.sendChangeMessage();
    }

    juce::AudioPluginFormatManager formats;
    juce::KnownPluginList list;
    std::unique_ptr<juce::PropertiesFile> settings;
    juce::CriticalSection settingsLock;

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override
    {
        if (auto xml = list.createXml())
        {
            settings->setValue ("pluginList", xml.get());
            settings->saveIfNeeded();
        }
    }
};
