/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
#pragma once
#include <atomic>
#include <tracktion_engine/tracktion_engine.h>
#include <juce_opengl/juce_opengl.h>

/* > 0: one command is doing several things, nobody starts an undo step of his own in between */
inline int& oneUndoStep() { static int n = 0; return n; }
struct OneUndoStep
{
    OneUndoStep() { ++oneUndoStep(); }
    /* one thing a person does is one UNDO step, whatever it is made of: a new track's kit or sound used to begin a step of
       its own, and UNDO left a track behind that had no instrument */
    OneUndoStep (tracktion::Edit& e, const char* name) : OneUndoStep() { if (oneUndoStep() == 1) e.getUndoManager().beginNewTransaction (name); }
    ~OneUndoStep() { --oneUndoStep(); }
    OneUndoStep (const OneUndoStep&) = delete;
};
/* a new UNDO step, unless this happens inside of one */
inline void newUndoStep (tracktion::Edit& e, const char* name) { if (oneUndoStep() == 0) e.getUndoManager().beginNewTransaction (name); }

using namespace juce;
using namespace std::literals;

/* a message with an OK button. Always with something to call afterwards: without it JUCE's "async" box waits right here and
   runs the whole program inside the click that opened it (on Linux D4WN crashed when it was closed - found by the robot) */
inline void tellUser (MessageBoxIconType icon, const String& title, const String& text)
{
    AlertWindow::showAsync (MessageBoxOptions().withIconType (icon).withTitle (title).withMessage (text).withButton ("OK", 1), [] (int) {});
}
namespace te = tracktion;

/* a while after D4WN's window has opened: while the start screen still stands in front of it (Main.cpp holds it), questions, messages and
   offers wait */
struct Opening { bool held = false; std::vector<std::pair<int, std::function<void()>>> later; };
inline Opening& opening() { static Opening o; return o; }
inline void afterOpening (int ms, std::function<void()> f) { if (opening().held) opening().later.emplace_back (ms, std::move (f)); else Timer::callAfterDelay (ms, std::move (f)); }
inline void openingDone() { opening().held = false; for (auto& [ms, f] : std::exchange (opening().later, {})) Timer::callAfterDelay (ms, std::move (f)); }

/* the transport keys reach D4WN even while a plugin window is in front (set by MainView) */
inline std::function<void()>& findPluginsHook() { static std::function<void()> f; return f; }   /* opens the plugin search */
inline std::function<bool (const juce::KeyPress&)>& hostKeys() { static std::function<bool (const juce::KeyPress&)> f; return f; }

/* can this computer open a web page for us? Linux: only with libcurl, and JUCE crashes when it asks without it (the names JUCE looks for) */
inline bool webThere()
{
   #if JUCE_LINUX
    static const bool there = [] { for (auto* n : { "libcurl.so", "libcurl.so.4", "libcurl.so.3", "libcurl-gnutls.so.4", "libcurl-gnutls.so.3" }) { juce::DynamicLibrary l; if (l.open (n)) return true; } return false; }();
    return there;
   #else
    return true;
   #endif
}

/* D4WN's own folder: settings, autosaves, samples, the default place for songs.
   Mac: in Music - Documents is a protected folder there, and every access would ask the user again and again. */
inline juce::File d4wnHome()
{
   #if JUCE_MAC
    return juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile ("D4WN");
   #else
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("D4WN");
   #endif
}

/* the song that is open: the engine asks for it to send played keys to the armed track (live notes while REC runs) */
/* the song's tempo for the audio thread: plugins read this instead of the edit's tempo sequence, which the message
   thread rebuilds while the tempo is dragged (reading it from the audio thread then can lock D4WN up). D4WN songs
   have one tempo, so a beat is simply seconds * bpm / 60. */
inline std::atomic<double>& songBpm() { static std::atomic<double> b { 120.0 }; return b; }
/* the song's bars for the audio thread: where each time signature starts and how long its bars are (Bars.h writes it) */
struct SongBars
{
    static constexpr int most = 128;
    std::array<std::atomic<double>, most> start {}, len {};
    std::atomic<int> num { 0 };
    static SongBars& get() { static SongBars b; return b; }
    std::pair<double, double> at (double beat) const         /* the bar a beat lies in: its start, its length */
    {
        const int n = num.load (std::memory_order_acquire);
        double s = 0, l = 4;
        for (int i = 0; i < n; ++i)
        {
            const double x = start[(size_t) i].load (std::memory_order_relaxed);
            if (i > 0 && x > beat + 1.0e-6) break;
            s = x; l = jmax (0.25, len[(size_t) i].load (std::memory_order_relaxed));
        }
        return { s + std::floor ((beat - s) / l + 1.0e-6) * l, l };
    }
    bool plain() const { return num.load() <= 1 && std::abs (at (0).second - 4.0) < 1.0e-6; }
};
inline double songBeatAt (double seconds) { return seconds * songBpm().load (std::memory_order_relaxed) / 60.0; }
inline tracktion::engine::Edit*& focusedEdit() { static tracktion::engine::Edit* e = nullptr; return e; }

/* a plugin's setting always stands in the song, its default too: otherwise the engine writes it there a moment after an
   UNDO, as a new step, and REDO is gone */
template <typename T> void writeDefault (juce::CachedValue<T>& v) { if (! v.getValueTree().hasProperty (v.getPropertyID())) v.getValueTree().setProperty (v.getPropertyID(), v.getDefault(), nullptr); }
