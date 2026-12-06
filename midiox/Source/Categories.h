#pragma once

#include "Library.h"

#include <map>
#include <set>

// Musical categories for the instrument library.
//
// A plugin's categories come from, in order:
//   1. the user's own choice for that plugin (never overwritten by rescans), else
//   2. automatic rules: known products, VST3 sub-categories, then keywords in the name/maker.
// Paths look like "Keyboards" or "Keyboards/Electric Pianos". Classification only reads cached
// metadata, so it costs microseconds and never loads a plugin.
namespace categories
{
struct Sub  { const char* name; std::vector<const char*> keywords; };
struct Main { const char* name; bool effects; std::vector<Sub> subs; };

inline const std::vector<Main>& taxonomy()
{
    static const std::vector<Main> t {
        { "Keyboards", false, {
            { "Acoustic Pianos",   { "piano", "grand", "felt", "upright", "keyscape", "pianoteq", "ivory", "una corda" } },
            { "Electric Pianos",   { "electric piano", "e-piano", "epiano", " ep ", "rhodes", "wurli", "stage-73", "stage 73", "suitcase", "mark i", "dx7 ep" } },
            { "Rhodes",            { "rhodes", "stage-73", "stage 73", "suitcase", "mark i" } },
            { "Wurlitzer",         { "wurli" } },
            { "Grand Pianos",      { "grand", "concert piano", "steinway", "yamaha cf", "bosendorfer", "fazioli" } },
            { "Upright Pianos",    { "upright", "felt", "quiet piano", "una corda" } },
            { "Electric Keyboards",{ "keys", "keyboard", "stage piano", "cp-70", "cp70" } },
            { "Clavinets",         { "clav" } },
            { "Organs",            { "organ", "b-3", "b3 ", "hammond", "farfisa", "vox continental", "leslie" } },
            { "Harpsichords",      { "harpsichord", "cembalo" } },
            { "Mallets",           { "mallet", "vibraphone", "vibes", "marimba", "xylophone", "glockenspiel", "celesta", "kalimba" } } } },
        { "Orchestral", false, {
            { "Strings",              { "string", "orchestra", "symphony", "bbc symphony", "cinematic strings" } },
            { "Violins",              { "violin" } },
            { "Violas",               { "viola" } },
            { "Cellos",               { "cello" } },
            { "Double Basses",        { "double bass", "contrabass" } },
            { "String Ensembles",     { "ensemble strings", "string ensemble", "strings ensemble", "chamber strings" } },
            { "Brass Ensembles",      { "brass", "horn", "trumpet", "trombone", "tuba" } },
            { "Woodwinds",            { "woodwind", "flute", "clarinet", "oboe", "bassoon", "sax" } },
            { "Choirs",               { "choir" } },
            { "Orchestral Percussion",{ "timpani", "orchestral percussion", "taiko" } },
            { "Full Orchestra",       { "orchestra", "symphony", "bbc symphony", "full ensemble" } } } },
        { "Synthesizers", false, {
            { "Analog Synths",   { "analog", "moog", "minimoog", "minimogue", "prophet", "jup-", "jupiter", "ob-x", "cs-80", "mini v", "juno", "sh-101", "tal-u-no" } },
            { "Digital Synths",  { "digital", "nexus", "zenology", "dx", "wavestation", "m1", "jd-800", "d-50" } },
            { "Wavetable",       { "wavetable", "serum", "vital", "massive", "pigments", "ableton wavetable" } },
            { "FM Synths",       { "fm8", "dx7", "dx-7", " fm ", "operator", "dexed" } },
            { "Virtual Analog",  { "noisemaker", "tal-", "virtual analog", " va ", "diva", "repro" } },
            { "Modular Synths",  { "modular", "voltage", "vcv", "reaktor" } },
            { "Synth Leads",     { "lead" } },
            { "Synth Basses",    { "synth bass", "sub bass", "bass synth", "minimogue", "minimoog" } },
            { "Synth Pads",      { "pad", "string machine", "cheeze", "solina", "serenity", "dream" } },
            { "Arpeggiators",    { "arp" } },
            { "Sequencers",      { "sequencer", "midi shredder", "melotank", "groove" } } } },
        { "Drums & Percussion", false, {
            { "Acoustic Drums",   { "superior drummer", "ezdrummer", "addictive drums", "acoustic drum", "drummer", "soft drums", "kit" } },
            { "Electronic Drums", { "electronic drum", "synthdrums", "synth drums", "808", "909", "trap" } },
            { "Drum Machines",    { "drum machine", "synthdrums", "808", "909", "linn", "sp-1200", "tr-" } },
            { "Percussion",       { "percussion", "perc", "conga", "bongo", "shaker" } },
            { "Drum Samplers",    { "battery", "drum sampler", "beatmaker", "xo" } },
            { "Groove Instruments",{ "stylus", "groove", "beat", "loop" } } } },
        { "Bass", false, {
            { "Electric Bass",   { "electric bass", "modo bass", "trilian", "scarbee", "bass guitar" } },
            { "Acoustic Bass",   { "acoustic bass", "trilian" } },
            { "Synth Bass",      { "synth bass", "sub bass", "minimogue", "minimoog" } },
            { "Upright Bass",    { "upright bass", "double bass", "jazz bass" } },
            { "Bass Libraries",  { "bass" } } } },
        { "Guitars & Strings", false, {
            { "Electric Guitar",           { "electric guitar", "strat", "les paul", "guitar rig" } },
            { "Acoustic Guitar",           { "acoustic guitar", "steel string" } },
            { "Nylon Guitar",              { "nylon", "classical guitar" } },
            { "Orchestral Plucked Strings",{ "pizzicato", "plucked" } },
            { "Harp",                      { "harp" } },
            { "Mandolin",                  { "mandolin" } },
            { "Banjo",                     { "banjo" } } } },
        { "Vocals & Choir", false, {
            { "Solo Vocals",     { "vocal", "voice", "vox ", "singer", "soprano" } },
            { "Vocal Ensembles", { "vocal ensemble", "voices" } },
            { "Choirs",          { "choir" } },
            { "Vocal Synths",    { "vocoder", "vocal synth", "talkbox" } },
            { "Vocal Effects",   { "auto-tune", "autotune", "antares", "melodyne", "harmony engine" } } } },
        { "World Instruments", false, {
            { "Asian Instruments",          { "koto", "shamisen", "erhu", "guzheng", "sitar", "shakuhachi", "pipa" } },
            { "Middle Eastern Instruments", { "oud", "qanun", "darbuka", "ney", "duduk", "santur" } },
            { "African Instruments",        { "djembe", "kora", "mbira", "talking drum" } },
            { "Latin Instruments",          { "cuatro", "charango", "timbales", "latin" } },
            { "Folk Instruments",           { "folk", "dulcimer", "accordion", "fiddle", "bagpipe" } },
            { "Ethnic Percussion",          { "tabla", "taiko", "frame drum", "ethnic percussion" } } } },
        { "Sound Design & Effects", false, {
            { "Soundscapes",              { "soundscape", "landscape" } },
            { "Textures",                 { "texture", "lo-fi", "lofi", "love-fi", "dust", "echoes", "antiquarian", "tape" } },
            { "Risers",                   { "riser", "uplifter", "sweep" } },
            { "Impacts",                  { "impact", "hit", "boom" } },
            { "Atmospheres",              { "atmos", "ambient", "drone", "serenity", "dream" } },
            { "Cinematic Effects",        { "cinematic", "trailer", "hybrid" } },
            { "Experimental Instruments", { "experimental", "neutone", "granular", "rubber", "syntopix", "glitch" } } } },
        { "Mixing & Processing", true, {
            { "EQ",            { "eq", "pro-q", "equalizer", "equaliser" } },
            { "Compressors",   { "comp", "pro-c", "dynamics", "1176", "la-2a" } },
            { "Reverbs",       { "reverb", "verb", "valhalla", "hall", "room" } },
            { "Delays",        { "delay", "echo", "timeless" } },
            { "Distortion",    { "distort", "saturat", "drive", "overdrive", "fuzz", "decapitator" } },
            { "Modulation",    { "chorus", "flanger", "phaser", "tremolo", "modulat", "vocoder" } },
            { "Limiters",      { "limit", "pro-l", "maximizer" } },
            { "Mastering",     { "ozone", "master" } },
            { "Other Effects", {} } } },
        { "Samplers & Players", false, {
            { "Samplers",      { "kontakt", "sampler", "decentsampler", "decent sampler", "hise", "tx16" } },
            { "Players",       { "sine player", "spitfire", "labs", "splice", "player", "engine", "muse sounds", "uvi workstation" } } } },
    };
    return t;
}

inline const char* uncategorized() { return "Uncategorized"; }

// Known products whose names don't say what they are.
inline const std::vector<std::pair<const char*, std::vector<const char*>>>& knownProducts()
{
    static const std::vector<std::pair<const char*, std::vector<const char*>>> k {
        { "keyscape",         { "Keyboards/Acoustic Pianos", "Keyboards/Electric Pianos", "Keyboards/Clavinets" } },
        { "omnisphere",       { "Synthesizers/Digital Synths", "Synthesizers/Synth Pads", "Sound Design & Effects/Atmospheres" } },
        { "trilian",          { "Bass/Electric Bass", "Bass/Acoustic Bass", "Bass/Synth Bass" } },
        { "stylus",           { "Drums & Percussion/Groove Instruments" } },
        { "nexus",            { "Synthesizers/Digital Synths", "Synthesizers/Synth Leads", "Synthesizers/Synth Pads" } },
        { "serum",            { "Synthesizers/Wavetable", "Synthesizers/Synth Leads", "Synthesizers/Synth Basses" } },
        { "analog lab",       { "Synthesizers/Analog Synths", "Keyboards/Electric Pianos", "Keyboards/Organs" } },
        { "pigments",         { "Synthesizers/Wavetable" } },
        { "zenology",         { "Synthesizers/Digital Synths", "Synthesizers/Analog Synths" } },
        { "rhodes",           { "Keyboards/Electric Pianos", "Keyboards/Rhodes" } },
        { "modo bass",        { "Bass/Electric Bass" } },
        { "bbc symphony",     { "Orchestral/Full Orchestra", "Orchestral/Strings", "Orchestral/Brass Ensembles", "Orchestral/Woodwinds" } },
        { "meyer choir",      { "Vocals & Choir/Choirs", "Orchestral/Choirs" } },
        { "choirz",           { "Vocals & Choir/Choirs", "Orchestral/Choirs" } },
        { "synthdrums",       { "Drums & Percussion/Electronic Drums", "Drums & Percussion/Drum Machines" } },
        { "minimogue",        { "Synthesizers/Analog Synths", "Synthesizers/Synth Basses", "Bass/Synth Bass" } },
        { "cheeze machine",   { "Synthesizers/Synth Pads", "Synthesizers/Analog Synths" } },
        { "noisemaker",       { "Synthesizers/Virtual Analog", "Synthesizers/Synth Leads" } },
        { "tal-vocoder",      { "Vocals & Choir/Vocal Synths", "Mixing & Processing/Modulation" } },
        { "kontakt",          { "Samplers & Players/Samplers" } },
        { "sine player",      { "Samplers & Players/Players", "Orchestral/Full Orchestra" } },
        { "decentsampler",    { "Samplers & Players/Samplers" } },
        { "splice",           { "Samplers & Players/Players" } },
        { "quiet piano",      { "Keyboards/Acoustic Pianos", "Keyboards/Upright Pianos" } },
        { "dusty felts",      { "Keyboards/Acoustic Pianos", "Keyboards/Upright Pianos" } },
        { "soft drums",       { "Drums & Percussion/Acoustic Drums" } },
        { "gentle vibes",     { "Keyboards/Mallets" } },
        { "antiquarian",      { "Sound Design & Effects/Textures" } },
        { "serenity",         { "Sound Design & Effects/Atmospheres", "Synthesizers/Synth Pads" } },
        { "love-fi",          { "Sound Design & Effects/Textures", "Keyboards/Electric Pianos" } },
        { "midi shredder",    { "Synthesizers/Sequencers" } },
        { "melotank",         { "Synthesizers/Sequencers" } },
        { "superior drummer", { "Drums & Percussion/Acoustic Drums" } },
        { "battery",          { "Drums & Percussion/Drum Samplers" } },
        { "vital",            { "Synthesizers/Wavetable" } },
        { "dexed",            { "Synthesizers/FM Synths" } },
        { "neutone",          { "Sound Design & Effects/Experimental Instruments" } },
        { "auto-tune",        { "Vocals & Choir/Vocal Effects" } },
        { "ozone",            { "Mixing & Processing/Mastering" } },
    };
    return k;
}

inline juce::StringArray mainOf (const juce::StringArray& paths)
{
    juce::StringArray m;
    for (auto& p : paths)
        m.addIfNotAlreadyThere (p.upToFirstOccurrenceOf ("/", false, false));
    return m;
}

// Lower-case, punctuation (except '-') turned into spaces, padded with spaces.
inline juce::String normalise (const juce::String& s)
{
    juce::String out (" ");
    for (auto c : s.toLowerCase())
        out << (juce::CharacterFunctions::isLetterOrDigit (c) || c == '-' ? juce::String::charToString (c) : juce::String (" "));
    return out + " ";
}

// Keyword must start a word ("harp" doesn't match "arp"); short keywords must be a whole word.
inline bool matches (const juce::String& text, juce::String keyword)
{
    keyword = keyword.trim();
    for (int i = text.indexOf (keyword); i >= 0; i = text.indexOf (i + 1, keyword))
    {
        const bool starts = i == 0 || text[i - 1] == ' ';
        const auto after = text[i + keyword.length()];
        const bool ends = after == ' ' || after == 0;
        if (starts && (keyword.length() > 3 || ends))
            return true;
    }
    return false;
}

// Automatic classification from cached metadata.
inline juce::StringArray classify (const juce::PluginDescription& d)
{
    juce::StringArray out;
    const auto text = normalise (d.name + " " + d.descriptiveName + " " + d.manufacturerName);
    const auto vst = d.category.toLowerCase(); // VST3 sub-categories, e.g. "instrument|synth"

    for (auto& [product, cats] : knownProducts())
        if (matches (text, product))
            for (auto* c : cats)
                out.addIfNotAlreadyThere (c);

    if (out.isEmpty())
    {
        for (auto& m : taxonomy())
        {
            if (m.effects == d.isInstrument)
                continue; // keep effects and instruments apart
            for (auto& s : m.subs)
                for (auto* k : s.keywords)
                    if (matches (text, k))
                    {
                        out.addIfNotAlreadyThere (juce::String (m.name) + "/" + s.name);
                        break;
                    }
        }
    }

    // VST3 metadata as a fallback
    if (out.isEmpty())
    {
        if (vst.contains ("piano"))                       out.add ("Keyboards/Acoustic Pianos");
        else if (vst.contains ("drum"))                   out.add ("Drums & Percussion/Drum Samplers");
        else if (vst.contains ("sampler"))                out.add ("Samplers & Players/Samplers");
        else if (vst.contains ("synth"))                  out.add ("Synthesizers/Digital Synths");
        else if (vst.contains ("orchestra"))              out.add ("Orchestral/Full Orchestra");
        else if (vst.contains ("reverb"))                 out.add ("Mixing & Processing/Reverbs");
        else if (vst.contains ("delay"))                  out.add ("Mixing & Processing/Delays");
        else if (vst.contains ("eq"))                     out.add ("Mixing & Processing/EQ");
        else if (vst.contains ("dynamics"))               out.add ("Mixing & Processing/Compressors");
        else if (vst.contains ("distortion"))             out.add ("Mixing & Processing/Distortion");
        else if (vst.contains ("modulation"))             out.add ("Mixing & Processing/Modulation");
        else if (! d.isInstrument && vst.contains ("fx")) out.add ("Mixing & Processing/Other Effects");
    }

    // A sub-category always implies its main category
    for (auto& m : mainOf (out))
        out.addIfNotAlreadyThere (m);
    return out;
}

//==============================================================================
// User decisions, stored in the library settings. Survive rescans.
class Prefs
{
public:
    explicit Prefs (Library& lib) : library (lib) { load(); }

    juce::StringArray categoriesFor (const juce::PluginDescription& d) const
    {
        const auto id = d.createIdentifierString();
        if (auto it = cache.find (id); it != cache.end())
            return it->second;

        juce::StringArray cats = overrides.count (id) > 0 ? overrides.at (id) : classify (d);
        for (auto& m : mainOf (cats))
            cats.addIfNotAlreadyThere (m);
        for (auto& [name, members] : collections)
            if (members.count (id) > 0)
                cats.addIfNotAlreadyThere (name);
        if (cats.isEmpty())
            cats.add (uncategorized());
        cache[id] = cats;
        return cats;
    }

    bool isOverridden (const juce::PluginDescription& d) const { return overrides.count (d.createIdentifierString()) > 0; }

    void setCategories (const juce::PluginDescription& d, const juce::StringArray& cats)
    {
        overrides[d.createIdentifierString()] = cats;
        save();
    }

    void resetCategories (const juce::PluginDescription& d)
    {
        overrides.erase (d.createIdentifierString());
        save();
    }

    // Main categories in display order: built-ins (minus deleted) then user ones.
    juce::StringArray mainCategories (bool includeHidden = false) const
    {
        juce::StringArray m;
        for (auto& t : taxonomy())
            m.add (t.name);
        for (auto& c : custom)
            m.addIfNotAlreadyThere (c);
        if (! includeHidden)
            for (auto& h : hidden)
                m.removeString (h);
        return m;
    }

    juce::StringArray subCategories (const juce::String& main) const
    {
        juce::StringArray s;
        for (auto& t : taxonomy())
            if (main == t.name)
                for (auto& sub : t.subs)
                    s.add (sub.name);
        for (auto& c : customSubs)
            if (c.upToFirstOccurrenceOf ("/", false, false) == main)
                s.addIfNotAlreadyThere (c.fromFirstOccurrenceOf ("/", false, false));
        return s;
    }

    juce::StringArray allPaths() const
    {
        juce::StringArray all;
        for (auto& m : mainCategories (true))
        {
            all.add (m);
            for (auto& s : subCategories (m))
                all.add (m + "/" + s);
        }
        return all;
    }

    bool isBuiltIn (const juce::String& main) const
    {
        return std::any_of (taxonomy().begin(), taxonomy().end(), [&] (auto& t) { return main == t.name; });
    }

    bool isEffectsCategory (const juce::String& main) const
    {
        return std::any_of (taxonomy().begin(), taxonomy().end(), [&] (auto& t) { return main == t.name && t.effects; });
    }

    bool isCollection (const juce::String& name) const { return collections.count (name) > 0; }

    // Display name (users can rename any category; the stored key stays the same so rules keep working).
    juce::String displayName (const juce::String& key) const
    {
        return renames.count (key) > 0 ? renames.at (key) : key;
    }

    void rename (const juce::String& key, const juce::String& newName) { renames[key] = newName; save(); }
    void hide (const juce::String& main, bool h) { if (h) hidden.addIfNotAlreadyThere (main); else hidden.removeString (main); save(); }
    juce::StringArray hiddenCategories() const { return hidden; }

    void addCategory (const juce::String& name)
    {
        if (name.contains ("/"))
            customSubs.addIfNotAlreadyThere (name);
        else
            custom.addIfNotAlreadyThere (name);
        save();
    }

    void deleteCustom (const juce::String& name)
    {
        custom.removeString (name);
        collections.erase (name);
        save();
    }

    juce::StringArray collectionNames() const
    {
        juce::StringArray n;
        for (auto& [name, _] : collections)
            n.add (name);
        return n;
    }

    void addCollection (const juce::String& name) { collections[name]; save(); }

    void toggleInCollection (const juce::String& name, const juce::PluginDescription& d)
    {
        auto& members = collections[name];
        const auto id = d.createIdentifierString();
        if (members.count (id) > 0) members.erase (id); else members.insert (id);
        save();
    }

    bool inCollection (const juce::String& name, const juce::PluginDescription& d) const
    {
        auto it = collections.find (name);
        return it != collections.end() && it->second.count (d.createIdentifierString()) > 0;
    }

    void restoreDefaults()
    {
        custom.clear(); customSubs.clear(); hidden.clear(); renames.clear(); overrides.clear(); collections.clear();
        save();
    }

private:
    void load()
    {
        auto xml = library.settings->getXmlValue ("categoryPrefs");
        if (xml == nullptr)
            return;

        for (auto* e : xml->getChildIterator())
        {
            const auto tag = e->getTagName();
            if (tag == "Custom")     custom.add (e->getStringAttribute ("name"));
            if (tag == "CustomSub")  customSubs.add (e->getStringAttribute ("name"));
            if (tag == "Hidden")     hidden.add (e->getStringAttribute ("name"));
            if (tag == "Rename")     renames[e->getStringAttribute ("key")] = e->getStringAttribute ("name");
            if (tag == "Override")
            {
                juce::StringArray cats;
                cats.addTokens (e->getStringAttribute ("cats"), "\n", "");
                cats.removeEmptyStrings();
                overrides[e->getStringAttribute ("id")] = cats;
            }
            if (tag == "Collection")
            {
                auto& members = collections[e->getStringAttribute ("name")];
                for (auto* m : e->getChildIterator())
                    members.insert (m->getStringAttribute ("id"));
            }
        }
    }

    void save() const
    {
        cache.clear();
        juce::XmlElement xml ("CATEGORIES");
        for (auto& c : custom)      xml.createNewChildElement ("Custom")->setAttribute ("name", c);
        for (auto& c : customSubs)  xml.createNewChildElement ("CustomSub")->setAttribute ("name", c);
        for (auto& c : hidden)      xml.createNewChildElement ("Hidden")->setAttribute ("name", c);
        for (auto& [k, v] : renames)
        {
            auto* e = xml.createNewChildElement ("Rename");
            e->setAttribute ("key", k);
            e->setAttribute ("name", v);
        }
        for (auto& [id, cats] : overrides)
        {
            auto* e = xml.createNewChildElement ("Override");
            e->setAttribute ("id", id);
            e->setAttribute ("cats", cats.joinIntoString ("\n"));
        }
        for (auto& [name, members] : collections)
        {
            auto* e = xml.createNewChildElement ("Collection");
            e->setAttribute ("name", name);
            for (auto& id : members)
                e->createNewChildElement ("M")->setAttribute ("id", id);
        }
        library.settings->setValue ("categoryPrefs", &xml);
        library.settings->saveIfNeeded();
        library.list.sendChangeMessage(); // refresh the browser
    }

    Library& library;
    juce::StringArray custom, customSubs, hidden;
    std::map<juce::String, juce::String> renames;
    std::map<juce::String, juce::StringArray> overrides;
    std::map<juce::String, std::set<juce::String>> collections;
    mutable std::map<juce::String, juce::StringArray> cache; // classification is cheap, but the browser asks a lot
};

} // namespace categories
