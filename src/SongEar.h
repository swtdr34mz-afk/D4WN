/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* D4WN hears the key of the recordings and loops in a song before they are played: each audio file is listened to once, in the
   background. Session::feedVoices() lays what was heard along the song, next to the notes of the MIDI clips. */
#pragma once
#include <deque>
#include <map>
#include "Common.h"
#include "../third_party/stimmbruch/KeyEar.h"

class SongEar : private Thread, private AsyncUpdater
{
public:
    struct Heard { std::vector<float> at; std::vector<voice::Notes> notes; };   /* seconds in the file, the notes that ring there */
    SongEar (te::Engine& e, std::function<void()> f) : Thread ("D4WN key ear"), engine (e), onHeard (std::move (f)) {}
    ~SongEar() override { cancelPendingUpdate(); stopThread (4000); }

    /* what was heard in a file; nullptr: not yet - it is listened to now, and onHeard comes when that is done */
    std::shared_ptr<const Heard> of (const File& f)
    {
        const String name = f.getFullPathName() + "|" + String (f.getLastModificationTime().toMilliseconds()) + "|" + String (f.getSize());
        const ScopedLock l (lock);
        if (auto i = known.find (name); i != known.end()) return i->second;
        if (! f.existsAsFile()) return {};
        if (std::none_of (todo.begin(), todo.end(), [&] (auto& t) { return t.first == name; })) todo.emplace_back (name, f);
        if (! isThreadRunning()) startThread (Priority::low); else notify();
        return {};
    }
    bool busy() const { const ScopedLock l (lock); return ! todo.empty(); }
    /* an export must not start before the song is heard */
    void finish (int ms) { for (const auto end = Time::getMillisecondCounter() + (uint32) ms; busy() && Time::getMillisecondCounter() < end;) Thread::sleep (5); }

private:
    void run() override
    {
        while (! threadShouldExit())
        {
            std::pair<String, File> job; { const ScopedLock l (lock); if (! todo.empty()) job = todo.front(); }
            if (job.first.isEmpty()) { wait (-1); continue; }
            auto h = listen (job.second);
            if (threadShouldExit()) return;
            { const ScopedLock l (lock); known[job.first] = std::move (h); todo.pop_front(); }
            triggerAsyncUpdate();
        }
    }
    std::shared_ptr<const Heard> listen (const File& f)
    {
        auto h = std::make_shared<Heard>();
        std::unique_ptr<AudioFormatReader> r (engine.getAudioFileFormatManager().readFormatManager.createReaderFor (f));
        if (r == nullptr || r->sampleRate < 8000 || r->numChannels < 1) return h;
        voice::NoteEar ear; ear.prepare (r->sampleRate);
        constexpr int block = 16384; AudioBuffer<float> b (2, block);
        for (int64 at = 0; at < r->lengthInSamples && ! threadShouldExit(); at += block)
        {
            const int n = (int) jmin ((int64) block, r->lengthInSamples - at);
            b.clear(); r->read (&b, 0, n, at, true, true);
            ear.process (b.getReadPointer (0), r->numChannels > 1 ? b.getReadPointer (1) : nullptr, n, [&] (int i, const voice::Notes& notes)
            { h->at.push_back ((float) jmax (0.0, (double) (at + i) / r->sampleRate - ear.seconds())); h->notes.push_back (notes); });
        }
        return h;
    }
    void handleAsyncUpdate() override { if (onHeard) onHeard(); }
    te::Engine& engine;
    std::function<void()> onHeard;
    mutable CriticalSection lock;
    std::map<String, std::shared_ptr<const Heard>> known;
    std::deque<std::pair<String, File>> todo;
};
