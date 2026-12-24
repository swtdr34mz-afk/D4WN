/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* Plugin scanning in a helper process (like JUCE's AudioPluginHost): D4WN starts a second copy of itself that only
 * loads each plugin to read its description. A plugin that crashes while being looked at (seen with Loopcloud Sounds
 * and Scaler 2 on macOS) takes down the helper, not D4WN - it is marked as failed and the scan goes on.
 * A plugin that hangs is given up on after a while. */
#pragma once
#include "Common.h"
#include <condition_variable>
#include <mutex>
#include <queue>
#if ! JUCE_WINDOWS
 #include <csignal>
 #include <unistd.h>
#endif

namespace pluginscan
{
inline constexpr const char* uid = "d4wnscan";

#if ! JUCE_WINDOWS
/* the helper ends without a word when a plugin crashes in it: macOS showed "D4WN quit unexpectedly" for every such
   plugin, as if D4WN itself had crashed */
inline void endQuietly()
{
    for (int sig : { SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGABRT, SIGTRAP, SIGSYS }) ::signal (sig, [] (int) { ::_exit (70); });
    std::set_terminate ([] { ::_exit (70); });
}
#endif

/* Plugins on the skip list get a second chance. JUCE keeps a plugin there for ever, also when it was never the plugin's
   fault: D4WN closed (or a slow computer switched off) in the middle of the search left the plugin of that moment marked
   as "crashed", and it never appeared again; an updated plugin stayed out too. So: one more look for every file version
   and D4WN version. It is written down before the look, a plugin that really crashes is not tried at every start.
   Returns how many come off the list. */
inline int secondChance (KnownPluginList& list, const File& pedal, const File& record, const String& version)
{
    StringArray cut, had;
    if (pedal.existsAsFile()) pedal.readLines (cut);
    cut.removeEmptyStrings();
    for (auto& c : cut) list.addToBlacklist (c);
    if (! cut.isEmpty()) pedal.deleteFile();
    if (record.existsAsFile()) record.readLines (had);
    had.removeEmptyStrings();
    int freed = 0;
    for (auto& id : StringArray (list.getBlacklistedFiles()))
    {
        const auto time = File::isAbsolutePath (id) ? File (id).getLastModificationTime().toMilliseconds() : (int64) 0;
        const String key = id + "|" + String (time) + "|" + version;
        if (had.contains (key)) continue;
        for (int i = had.size(); --i >= 0;) if (had[i].startsWith (id + "|")) had.remove (i);
        had.add (key);
        list.removeFromBlacklist (id);
        ++freed;
    }
    if (freed > 0) record.replaceWithText (had.joinIntoString ("\n"));
    return freed;
}
/* the button: every skipped plugin again, right now */
inline void forgetSkipped (KnownPluginList& list, const File& pedal, const File& record)
{
    pedal.deleteFile(); record.deleteFile(); list.clearBlacklistedFiles();
}

/* the helper process: answers "format + file" with the plugin descriptions it found */
class Worker final : private ChildProcessWorker, private AsyncUpdater
{
public:
    Worker() { addDefaultFormatsToManager (formats); }
    using ChildProcessWorker::initialiseFromCommandLine;

private:
    void handleMessageFromCoordinator (const MemoryBlock& mb) override
    {
        if (mb.isEmpty()) return;
        const std::lock_guard<std::mutex> lock (mutex);
        if (const auto r = scan (mb); ! r.isEmpty()) send (r);
        else { pending.emplace (mb); triggerAsyncUpdate(); }   /* some formats must be created on the message thread */
    }
    void handleConnectionLost() override { JUCEApplicationBase::quit(); }
    void handleAsyncUpdate() override
    {
        for (;;)
        {
            const std::lock_guard<std::mutex> lock (mutex);
            if (pending.empty()) return;
            send (scan (pending.front()));
            pending.pop();
        }
    }
    OwnedArray<PluginDescription> scan (const MemoryBlock& block)
    {
        MemoryInputStream in (block, false);
        const auto formatName = in.readString(), id = in.readString();
        PluginDescription pd;
        pd.fileOrIdentifier = id;
        pd.uniqueId = pd.deprecatedUid = 0;
        OwnedArray<PluginDescription> out;
        for (auto* f : formats.getFormats())
            if (f->getName() == formatName
                && (MessageManager::getInstance()->isThisTheMessageThread() || f->requiresUnblockedMessageThreadDuringCreation (pd)))
                f->findAllTypesForFile (out, id);
        return out;
    }
    void send (const OwnedArray<PluginDescription>& r)
    {
        XmlElement xml ("LIST");
        for (auto* d : r) xml.addChildElement (d->createXml().release());
        const auto s = xml.toString();
        sendMessageToCoordinator ({ s.toRawUTF8(), s.getNumBytesAsUTF8() });
    }
    std::mutex mutex;
    std::queue<MemoryBlock> pending;
    AudioPluginFormatManager formats;
};

/* D4WN's side: one helper for the whole scan, a new one after a plugin killed it */
class Helper final : private ChildProcessCoordinator
{
public:
    Helper() { ok = launchWorkerProcess (File::getSpecialLocation (File::currentExecutableFile), uid, 0, 0); }
    /* the connection ends first, while everything here still exists: its threads call into this object, and right after
       a plugin's crash they did so while it was being deleted - that could take D4WN down with it */
    ~Helper() override { killWorkerProcess(); }
    bool ok = false;
    enum class State { timeout, result, lost };
    State wait (std::unique_ptr<XmlElement>& xml)
    {
        std::unique_lock<std::mutex> lock (mutex);
        if (! cv.wait_for (lock, std::chrono::milliseconds (50), [this] { return got || lost; })) return State::timeout;
        const auto s = lost ? State::lost : State::result;
        lost = got = false;
        xml = std::move (reply);
        return s;
    }
    using ChildProcessCoordinator::sendMessageToWorker;

private:
    void handleMessageFromWorker (const MemoryBlock& mb) override
    {
        const std::lock_guard<std::mutex> lock (mutex);
        reply = parseXML (mb.toString());
        got = true;
        cv.notify_one();
    }
    void handleConnectionLost() override
    {
        const std::lock_guard<std::mutex> lock (mutex);
        lost = true;
        cv.notify_one();
    }
    std::mutex mutex;
    std::condition_variable cv;
    std::unique_ptr<XmlElement> reply;
    bool got = false, lost = false;
};

class Scanner final : public KnownPluginList::CustomScanner
{
public:
    bool findPluginTypesFor (AudioPluginFormat& format, OwnedArray<PluginDescription>& result, const String& id) override
    {
        if (! format.canScanForPlugins())    /* D4WN's own built-in types: nothing to load */
        {
            format.findAllTypesForFile (result, id);
            return true;
        }
        /* one plugin at a time through the helper (JUCE can call this from several scan threads), and the helper
           is held here while in use: scanFinished() on another thread only lets go of its own reference. Both
           together crashed on the Mac (a mutex of an already deleted helper) */
        const std::lock_guard<std::mutex> one (scanMutex);
        /* a helper that dies gets a second look in a fresh one: the plugin before may have left a thread behind that
           crashed only now, and this one would be blamed (and never looked at again) */
        for (int attempt = 0; attempt < 2; ++attempt)
        {
            switch (look (format, result, id))
            {
                case Look::done:     return true;
                case Look::hangs:    return false;
                case Look::noHelper:
                    if (attempt == 0) continue;
                    if (worked) { Logger::writeToLog ("Plugin scan: no helper for " + id + " - left out this time"); return true; }   /* (not marked as bad) */
                    format.findAllTypesForFile (result, id);   /* never a helper on this computer (sandbox?): scan here as before */
                    return true;
                case Look::crashed:  break;
            }
        }
        Logger::writeToLog ("Plugin scan: " + id + " crashed while being scanned - skipped (D4WN is fine)");
        return false;
    }
    void scanFinished() override { const std::lock_guard<std::mutex> l (helperMutex); shared = nullptr; }

private:
    enum class Look { done, crashed, hangs, noHelper };
    Look look (AudioPluginFormat& format, OwnedArray<PluginDescription>& result, const String& id)
    {
        std::shared_ptr<Helper> helper;
        {
            const std::lock_guard<std::mutex> l (helperMutex);
            if (shared == nullptr) shared = std::make_shared<Helper>();
            helper = shared;
        }
        auto drop = [this] { const std::lock_guard<std::mutex> l (helperMutex); shared = nullptr; };
        if (! helper->ok) { drop(); return Look::noHelper; }
        MemoryBlock block;
        {
            MemoryOutputStream out (block, false);
            out.writeString (format.getName());
            out.writeString (id);
        }
        if (! helper->sendMessageToWorker (block)) { drop(); return Look::crashed; }
        const auto since = Time::getMillisecondCounter();   /* a plugin that hangs for a minute is given up on */
        for (;;)
        {
            if (shouldExit()) { drop(); return Look::done; }   /* (its answer would be taken for the next plugin's) */
            std::unique_ptr<XmlElement> xml;
            const auto s = helper->wait (xml);
            if (s == Helper::State::timeout)
            {
                if (Time::getMillisecondCounter() - since < 60000) continue;
                Logger::writeToLog ("Plugin scan: gave up on " + id + " (no answer for a minute)");
                drop();
                return Look::hangs;
            }
            if (xml != nullptr)
                for (auto* item : xml->getChildIterator())
                {
                    auto d = std::make_unique<PluginDescription>();
                    if (d->loadFromXml (*item)) result.add (std::move (d));
                }
            if (s == Helper::State::lost)
            {
                drop();
                return result.isEmpty() ? Look::crashed : Look::done;   /* it had answered, only its end went wrong */
            }
            worked = true;
            return Look::done;
        }
    }
    bool worked = false;
    std::mutex scanMutex, helperMutex;
    std::shared_ptr<Helper> shared;
};
}
