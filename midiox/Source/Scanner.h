#pragma once

#include "Library.h"

#include <set>

// Background plugin scanner.
//
// Why it is fast:
//  * The cached list is shown at launch; this only looks for changes.
//  * Finding plugin files is a plain folder walk (no plugin is loaded).
//  * Unchanged plugins (same file and modification time) are skipped.
//  * Plugins that ship moduleinfo.json are identified from that file, without loading them.
//  * Everything else is identified in separate "MIDIOX --scan-one" processes, several at once,
//    each with a time limit. A plugin that crashes or hangs only takes its own scanner down.
//  * Loaded instruments are never touched: scanning happens outside this process.
class Scanner : private juce::Thread
{
public:
    static constexpr int parallelJobs = 4;
    static constexpr int timeoutMs = 45000;

    explicit Scanner (Library& lib) : Thread ("MIDIOX plugin scan"), library (lib) {}
    ~Scanner() override { cancel(); }

    // fullRescan: re-identify every plugin and retry ones that failed before.
    void start (bool fullRescanIn = false)
    {
        if (isThreadRunning())
            return;
        fullRescan = fullRescanIn;
        startThread (juce::Thread::Priority::low);
    }

    void cancel()
    {
        signalThreadShouldExit();
        stopThread (8000);
    }

    bool isScanning() const { return isThreadRunning(); }

    struct Status
    {
        int total = 0, done = 0, added = 0, removed = 0, failed = 0, known = 0;
        bool running = false, cancelled = false;
        juce::String current;
    };

    Status status() const
    {
        const juce::ScopedLock sl (lock);
        auto s = st;
        s.running = isThreadRunning();
        return s;
    }

    // The --scan-one child process: identify one plugin file and write the result as XML.
    static int scanOne (const juce::String& pluginPath, const juce::File& outFile)
    {
        juce::AudioPluginFormatManager fm;
        juce::addDefaultFormatsToManager (fm);

        juce::OwnedArray<juce::PluginDescription> found;
        for (auto* f : fm.getFormats())
            if (f->fileMightContainThisPluginType (pluginPath))
                f->findAllTypesForFile (found, pluginPath);

        juce::XmlElement xml ("PLUGINS");
        for (auto* d : found)
            xml.addChildElement (d->createXml().release());

        return xml.writeTo (outFile) && ! found.isEmpty() ? 0 : 1;
    }

private:
    struct Job
    {
        juce::String path;
        juce::File out;
        std::unique_ptr<juce::ChildProcess> process;
        juce::uint32 started = 0;
    };

    void update (const std::function<void (Status&)>& fn)
    {
        const juce::ScopedLock sl (lock);
        fn (st);
    }

    static bool hasUsableModuleInfo (const juce::File& bundle)
    {
        for (auto f : { bundle.getChildFile ("Contents/Resources/moduleinfo.json"), bundle.getChildFile ("Contents/moduleinfo.json") })
        {
            if (! f.existsAsFile())
                continue;

            // JUCE reads this file itself; we only check it lists at least one audio class,
            // so the identification can't fall back to loading the plugin in this process.
            const auto json = juce::JSON::parse (f);
            if (auto* classes = json["Classes"].getArray())
                for (auto& c : *classes)
                    if (c["Category"].toString() == "Audio Module Class")
                        return true;
        }
        return false;
    }

    void addResults (const juce::String& path, juce::OwnedArray<juce::PluginDescription>& found)
    {
        const auto mod = juce::File (path).getLastModificationTime();
        for (auto* d : found)
        {
            d->lastFileModTime = mod;
            d->lastInfoUpdateTime = juce::Time::getCurrentTime();
            library.list.addType (*d);
        }
    }

    void fail (const juce::String& path, const juce::String& reason)
    {
        newFailures.push_back ({ path, reason, Library::modTime (path) });
        update ([] (Status& s) { ++s.failed; ++s.done; });
    }

    void run() override
    {
        st = {};
        newFailures.clear();
        auto* vst3 = library.vst3();
        if (vst3 == nullptr)
            return;

        // 1. Find plugin files (folder walk only).
        update ([] (Status& s) { s.current = "Looking for plugins"; });
        const auto files = vst3->searchPathsForPlugins (library.searchPath(), true, true);
        const std::set<juce::String> present (files.begin(), files.end());

        // 2. Removed plugins.
        int removed = 0;
        for (auto& d : library.list.getTypes())
            if (d.pluginFormatName == "VST3" && present.count (d.fileOrIdentifier) == 0 && ! juce::File (d.fileOrIdentifier).exists())
            {
                library.list.removeType (d);
                ++removed;
            }

        // 3. Which files need identifying?
        auto failures = library.failures();
        if (fullRescan)
            failures.clear();

        std::vector<Library::Failure> keptFailures;
        for (auto& f : failures)
            if (present.count (f.path) > 0 && f.modTime == Library::modTime (f.path))
                keptFailures.push_back (f); // same file that failed before: don't retry

        juce::StringArray todo;
        for (auto& path : files)
        {
            const bool knownBad = std::any_of (keptFailures.begin(), keptFailures.end(), [&] (auto& f) { return f.path == path; });
            const bool upToDate = library.list.isListingUpToDate (path, *vst3);
            if (! knownBad && (fullRescan || ! upToDate))
                todo.add (path);
        }

        update ([&] (Status& s)
        {
            s.total = todo.size();
            s.removed = removed;
            s.known = files.size() - todo.size();
            s.current = {};
        });

        // 4. Fast path: moduleinfo.json, no plugin code runs.
        juce::StringArray slow;
        for (auto& path : todo)
        {
            if (threadShouldExit())
                break;

            if (hasUsableModuleInfo (juce::File (path)))
            {
                update ([&] (Status& s) { s.current = juce::File (path).getFileNameWithoutExtension(); });
                juce::OwnedArray<juce::PluginDescription> found;
                vst3->findAllTypesForFile (found, path);
                if (! found.isEmpty())
                {
                    addResults (path, found);
                    update ([&] (Status& s) { s.added += found.size(); ++s.done; });
                    continue;
                }
            }
            slow.add (path);
        }

        // 5. Slow path: separate scanner processes, several at once, each with a time limit.
        const auto exe = juce::File::getSpecialLocation (juce::File::currentExecutableFile);
        const auto tempDir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("midiox-scan");
        tempDir.createDirectory();

        std::vector<Job> running;
        int next = 0;
        while ((next < slow.size() || ! running.empty()) && ! threadShouldExit())
        {
            while ((int) running.size() < parallelJobs && next < slow.size())
            {
                Job j;
                j.path = slow[next++];
                j.out = tempDir.getChildFile ("scan-" + juce::String (juce::Random::getSystemRandom().nextInt64()) + ".xml");
                j.process = std::make_unique<juce::ChildProcess>();
                j.started = juce::Time::getMillisecondCounter();

                if (! j.process->start (juce::StringArray { exe.getFullPathName(), "--scan-one", j.path, j.out.getFullPathName() }, 0))
                {
                    fail (j.path, "The scanner process couldn't start.");
                    continue;
                }
                running.push_back (std::move (j));
            }

            update ([&] (Status& s)
            {
                juce::StringArray names;
                for (auto& j : running)
                    names.add (juce::File (j.path).getFileNameWithoutExtension());
                s.current = names.joinIntoString (", ");
            });

            for (auto it = running.begin(); it != running.end();)
            {
                auto& j = *it;
                const bool finished = ! j.process->isRunning();
                const bool tooLong = juce::Time::getMillisecondCounter() - j.started > (juce::uint32) timeoutMs;

                if (! finished && ! tooLong)
                {
                    ++it;
                    continue;
                }

                if (tooLong && ! finished)
                {
                    j.process->kill();
                    fail (j.path, "Took longer than " + juce::String (timeoutMs / 1000) + " seconds to identify.");
                }
                else
                {
                    juce::OwnedArray<juce::PluginDescription> found;
                    if (auto xml = juce::XmlDocument::parse (j.out))
                        for (auto* e : xml->getChildIterator())
                        {
                            auto d = std::make_unique<juce::PluginDescription>();
                            if (d->loadFromXml (*e))
                                found.add (d.release());
                        }

                    if (found.isEmpty())
                        fail (j.path, j.process->getExitCode() == 1 ? "No playable plugin was found in this file."
                                                                     : "The plugin crashed while being identified.");
                    else
                    {
                        addResults (j.path, found);
                        update ([&] (Status& s) { s.added += found.size(); ++s.done; });
                    }
                }

                j.out.deleteFile();
                it = running.erase (it);
            }

            wait (30);
        }

        // Cancelled: stop scanners that are still working.
        for (auto& j : running)
        {
            j.process->kill();
            j.out.deleteFile();
        }

        for (auto& f : newFailures)
            keptFailures.push_back (f);
        library.setFailures (keptFailures);
        update ([&] (Status& s) { s.cancelled = threadShouldExit(); s.current = {}; s.failed = (int) keptFailures.size(); });
    }

    Library& library;
    juce::CriticalSection lock;
    Status st;
    std::vector<Library::Failure> newFailures;
    bool fullRescan = false;
};
