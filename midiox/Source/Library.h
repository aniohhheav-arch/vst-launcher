#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

// Plugin library: the list of scanned plugins, kept in %APPDATA%\MIDIOX\MIDIOX.settings.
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

    // Written while a plugin is being scanned; a plugin that crashed the scan is skipped next time.
    juce::File deadMansPedal() const { return dataDir().getChildFile ("scan-in-progress.txt"); }

    juce::Array<juce::PluginDescription> instruments (const juce::String& filter) const
    {
        juce::Array<juce::PluginDescription> out;
        for (auto& d : list.getTypes())
            if (d.isInstrument
                && (filter.isEmpty()
                    || d.name.containsIgnoreCase (filter)
                    || d.manufacturerName.containsIgnoreCase (filter)
                    || d.category.containsIgnoreCase (filter)))
                out.add (d);

        std::sort (out.begin(), out.end(), [] (const auto& a, const auto& b)
                   { return a.name.compareNatural (b.name) < 0; });
        return out;
    }

    juce::AudioPluginFormatManager formats;
    juce::KnownPluginList list;
    std::unique_ptr<juce::PropertiesFile> settings;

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
