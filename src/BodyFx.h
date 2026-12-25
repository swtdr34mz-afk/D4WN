/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* PLAYED WITH THE BODY: the NOTE FX H4ND (hand), 3Y3 (eyes, head, voice) and T1LT (the phone). A page in the browser sees it
 * and sends it here, over a socket that only this computer can reach. Hub: one per program, keeps the newest picture. Player:
 * the notes, on the audio thread. Movers: up to four movements, each turns one knob of the track, on the message thread. */
#pragma once
#include "Common.h"
#include "MidiCapture.h"
#include "NoteFx.h"
#include "BodyMusic.h"
#include "../third_party/h4nd/src/LinkServer.h"

namespace body
{
constexpr int numMoves = 4;
inline const char* moveName (int kind, int m)
{
    static const char* n[3][numMoves] = { { "HEIGHT", "DISTANCE", "SIDE", "HAND 2" }, { "MOUTH", "VOICE", "HEAD", "BROWS" }, { "TILT", "TURN", "SPIN", "SHAKE" } };
    return n[jlimit (0, 2, kind - (int) notefx::HAND)][jlimit (0, numMoves - 1, m)];
}
/* what the pages of 3Y3 and T1LT send: movements 0..1 (< 0: none), what is picked, held or hummed */
struct Live { std::array<float, (size_t) numMoves> v { { -1, -1, -1, -1 } }; bodymusic::Picker::In in; bool freeze = false; int field = -1; float fill = 0; double at = -1.0e9; };

class Hub
{
public:
    Hub()
    {
        server.onText = [this] (const char* d, size_t n) {
            h4nd::link::Parsed p;
            if (h4nd::link::parseFrame (d, n, p)) { put (p); return; }
            if (n < 4096) other (JSON::parse (String::fromUTF8 (d, (int) n))); };
        server.status = [this] (bool hello) {
            DynamicObject::Ptr o = new DynamicObject();
            o->setProperty ("type", hello ? "hello" : "status"); o->setProperty ("product", "D4WN"); o->setProperty ("version", String (DAW_VERSION));
            o->setProperty ("port", server.port()); o->setProperty ("track", "D4WN"); o->setProperty ("summary", "NOTE FX");
            { const ScopedLock l (wordLock); for (int i = 0; i < 2; ++i) if (! words[i].isVoid()) o->setProperty (i == 0 ? "look" : "tilt", words[i]); }
            return JSON::toString (var (o.get()), true).toStdString(); };
        server.start();
    }
    ~Hub() { server.stop(); }
    /* is this kind's page there? 3Y3 and T1LT say something at least once a second, H4ND only holds the line */
    bool linked (int kind) const
    {
        const double t = Time::getMillisecondCounterHiRes(); int others = 0; bool me = false;
        for (int i = 0; i < 2; ++i) { const bool on = t - heard[i].load() < 3000.0; others += on ? 1 : 0; if (kind == (int) notefx::LOOK + i) me = on; }
        return kind == notefx::HAND ? server.clients() > others : me;
    }
    /* what a page writes on its buttons (chords, notes): from the plugin that listens to it */
    void setWords (int kind, const var& w) { const ScopedLock l (wordLock); words[jlimit (0, 1, kind - (int) notefx::LOOK)] = w; }
    Live live (int kind) const { const SpinLock::ScopedLockType l (lock); return lives[jlimit (0, 1, kind - (int) notefx::LOOK)]; }
    bool takeLive (int kind, Live& o) const { const SpinLock::ScopedTryLockType l (lock); if (! l.isLocked()) return false; o = lives[jlimit (0, 1, kind - (int) notefx::LOOK)]; return true; }
    void other (const var& j)
    {
        const auto type = j["type"].toString(); const int i = type == "look" ? 0 : type == "tilt" ? 1 : -1;
        if (i < 0) return;
        const double t = Time::getMillisecondCounterHiRes();
        heard[i] = t;
        if (! (bool) j.getProperty ("on", true)) { const SpinLock::ScopedLockType l (lock); lives[i].at = -1.0e9; lives[i].in.pads = 0; lives[i].in.hum = 0; return; }
        const SpinLock::ScopedLockType l (lock);
        auto& s = lives[i];
        for (int m = 0; m < numMoves; ++m) { const auto x = j["v"][m]; const double d = x.isVoid() ? -1.0 : (double) x; s.v[(size_t) m] = std::isfinite (d) && d >= 0 ? (float) jmin (1.0, d) : -1.0f; }
        s.in.chord = jlimit (-1, 6, (int) j.getProperty ("chord", -1)); s.in.hum = jlimit (0, 127, (int) j.getProperty ("hum", 0)); s.in.pads = (uint32_t) (int) j.getProperty ("pads", 0) & 255u;
        if (j.hasProperty ("pick")) { s.in.pick[s.in.picks % 8] = jlimit (0, 6, (int) j["pick"]); ++s.in.picks; }
        s.freeze = (bool) j.getProperty ("freeze", false); s.field = (int) j.getProperty ("field", -1); s.fill = (float) (double) j.getProperty ("fill", 0.0); s.at = t;
    }
    int port() const { return server.port(); }
    void put (const h4nd::link::Parsed& p) { const SpinLock::ScopedLockType l (lock); now = p; at = Time::getMillisecondCounterHiRes(); ++count; }
    /* the newest picture, if there is one since `seen` (audio thread: never waits) */
    bool take (h4nd::Frame& f, uint32_t& seen) const
    {
        const SpinLock::ScopedTryLockType l (lock);
        if (! l.isLocked() || count == seen) return false;
        seen = count; f = now.frame; return true;
    }
    struct Seen { h4nd::link::Parsed p; double age = 1.0e9; uint32_t count = 0; };
    Seen look() const { const SpinLock::ScopedLockType l (lock); return { now, count == 0 ? 1.0e9 : Time::getMillisecondCounterHiRes() - at, count }; }
private:
    mutable SpinLock lock;
    h4nd::link::Parsed now; double at = 0; uint32_t count = 0;
    Live lives[2]; std::atomic<double> heard[2] { { -1.0e9 }, { -1.0e9 } }; CriticalSection wordLock; var words[2];
    h4nd::LinkServer server;
};

/* where the hand is, 0..1 per movement; < 0: not there */
struct Moves { float v[numMoves] { -1, -1, -1, -1 }; bool fist = false; };
inline Moves movesOf (const Hub::Seen& s)
{
    Moves m;
    if (s.age > h4nd::LOST_MS || s.p.frame.n < 1) return m;
    const auto& a = s.p.frame.hands[0];
    m.v[0] = (float) h4nd::clamp01 (a.y); m.v[1] = (float) h4nd::clamp01 (a.dist); m.v[2] = (float) h4nd::clamp01 (a.x);
    if (s.p.frame.n > 1) m.v[3] = (float) h4nd::clamp01 (s.p.frame.hands[1].y);
    m.fist = a.fist >= h4nd::FIST_ON;
    return m;
}

constexpr double liveLost = 700.0;
inline Moves movesOf (const Live& s)
{
    Moves m;
    if (Time::getMillisecondCounterHiRes() - s.at > liveLost) return m;
    for (int i = 0; i < numMoves; ++i) m.v[i] = s.v[(size_t) i];
    m.fist = s.freeze;
    return m;
}

/* the settings, from the plugin's state */
struct Setup { int kind = notefx::HAND; bodymusic::Picker::Set pick; bool notes = true; int key = 9, scale = 8, octave = 3, range = 2, freeze = 1; };

class Player
{
public:
    void set (const Setup& s) { { const SpinLock::ScopedLockType l (lock); next = s; } fresh = true; }
    void stop() { wantStop = true; }
    /* the hand's notes into this block; what the track plays itself goes through */
    void render (const Hub& hub, tracktion::MidiMessageArray& midi, double songSeconds, bool playing, std::vector<int>* played = nullptr, double secs = 0.01, double beat = 0, double beatsPerSec = 2)
    {
        h4nd::Events ev;
        if (fresh.exchange (false))
        {
            const SpinLock::ScopedTryLockType l (lock);
            if (l.isLocked())
            {
                pick = next.pick; kind = next.kind; wantNotes = next.notes;
                h4nd::Params p; p.hOn = p.dOn = p.h2On = 0;     /* (the knobs are moved by the Movers, not as CCs) */
                p.nOn = next.notes; p.root = next.key; p.scale = next.scale; p.octave = next.octave; p.range = next.range; p.freeze = next.freeze;
                mapper.setParams (p);
            }
            else fresh = true;
        }
        const double ms = Time::getMillisecondCounterHiRes();
        if (kind != notefx::HAND)
        {
            made.clear();
            if (wantStop.exchange (false)) picker.stop (made);
            hub.takeLive (kind, live);
            auto in = live.in;
            const bool here = ms - live.at < liveLost;
            if (! here) { in.pads = 0; in.hum = 0; }              /* the page is gone: nothing hangs. (3Y3: looking away keeps the chord, a closed page does not) */
            if (! wantNotes || ms - live.at > 3000.0) { in.pads = 0; in.hum = 0; in.chord = -1; }
            if (live.freeze && here) in = frozenIn; else frozenIn = in;
            picker.render (in, pick, beat, secs, beatsPerSec, playing, made);
            for (auto& m : made)
            {
                midi.addMidiMessage (m.on ? MidiMessage::noteOn (1, m.note, (uint8) m.vel) : MidiMessage::noteOff (1, m.note), jlimit (0.0, secs * 0.99999, m.at), {});
                midicap::Shared::get().add (ms + m.at * 1000.0, playing ? songSeconds + m.at : -1.0, m.on ? 0x90 : 0x80, (uint8_t) m.note, (uint8_t) m.vel);
                if (played != nullptr) played->push_back (m.on ? m.note : -m.note);
            }
            if (! made.empty()) midi.sortByTimestamp();
            held.store (picker.held(), std::memory_order_relaxed); frozen.store (live.freeze && here, std::memory_order_relaxed);
            return;
        }
        if (wantStop.exchange (false)) { mapper.allOff (ev); send (ev, midi, ms, songSeconds, playing, played); mapper.reset(); }
        h4nd::Frame f;
        const bool got = hub.take (f, seen);
        mapper.update (got ? &f : nullptr, ms, ev);
        send (ev, midi, ms, songSeconds, playing, played);
        held.store (mapper.notes.count, std::memory_order_relaxed);
        for (int i = 0; i < 5; ++i) note[(size_t) i].store (i < mapper.notes.count ? mapper.notes.n[(size_t) i] : -1, std::memory_order_relaxed);
        frozen.store (mapper.frozen(), std::memory_order_relaxed);
    }
    h4nd::Notes notesNow() const { h4nd::Notes n; for (auto& x : note) if (const int v = x.load (std::memory_order_relaxed); v >= 0) n.add (v); return n; }
    std::atomic<int> held { 0 };
    std::atomic<bool> frozen { false };
private:
    void send (const h4nd::Events& ev, tracktion::MidiMessageArray& midi, double ms, double song, bool playing, std::vector<int>* played)
    {
        for (int i = 0; i < ev.n; ++i)
        {
            const auto& e = ev.e[(size_t) i];
            if (e.type == h4nd::Event::CC) continue;
            const bool on = e.type == h4nd::Event::ON;
            midi.addMidiMessage (on ? MidiMessage::noteOn (1, e.a, (uint8) jmax (1, (int) e.b)) : MidiMessage::noteOff (1, e.a), 0.0, {});
            midicap::Shared::get().add (ms, playing ? song : -1.0, on ? 0x90 : 0x80, e.a, on ? e.b : (uint8) 0);     /* CAPTURE catches it */
            if (played != nullptr) played->push_back (on ? e.a : -e.a);
        }
    }
    h4nd::Mapper mapper;
    bodymusic::Picker picker; bodymusic::Picker::Set pick; bodymusic::Picker::In frozenIn; Live live; int kind = notefx::HAND; bool wantNotes = true; std::vector<bodymusic::Msg> made;
    Setup next; SpinLock lock;
    std::atomic<bool> fresh { false }, wantStop { false };
    std::array<std::atomic<int>, 5> note { { { -1 }, { -1 }, { -1 }, { -1 }, { -1 } } };
    uint32_t seen = 0;
};

/* movement m turns the knob in the plugin's state "to<m>" ("plugin id|parameter id") between "lo<m>" and "hi<m>" */
class Movers : private Timer
{
public:
    Movers (te::Plugin& pl, std::function<Moves()> f) : p (pl), read (std::move (f)) { startTimerHz (60); }
    ~Movers() override { stopTimer(); }
    static Identifier id (const char* what, int m) { return Identifier (what + String (m)); }
    te::AutomatableParameter::Ptr target (int m)
    {
        auto& s = slot[(size_t) m];
        const auto want = p.state[id ("to", m)].toString();
        auto* t = p.getOwnerTrack();
        if (s.par != nullptr && s.par->getPlugin() == nullptr) { s.par = nullptr; s.key = {}; s.here = s.back = false; }   /* its plugin was deleted */
        if (want != s.key || (s.par != nullptr && s.par->getPlugin()->getOwnerTrack() != t) || (s.par == nullptr && want.isNotEmpty() && ++s.look > 30))
        {
            s.key = want; s.par = nullptr; s.here = false; s.look = 0;
            if (want.isNotEmpty() && t != nullptr)
                for (auto* q : dynamic_cast<te::AudioTrack*> (t) != nullptr ? dynamic_cast<te::AudioTrack*> (t)->pluginList.getPlugins() : te::Plugin::Array())
                    if (q->itemID.toString() == want.upToFirstOccurrenceOf ("|", false, false)) s.par = q->getAutomatableParameterByID (want.fromFirstOccurrenceOf ("|", false, false));
        }
        return s.par;
    }
    void give (int m, te::AutomatableParameter& a)
    {
        if (a.getPlugin() == nullptr) return;
        letGo (m);
        p.state.setProperty (id ("to", m), a.getPlugin()->itemID.toString() + "|" + a.paramID, p.edit.isLoading() ? nullptr : &p.edit.getUndoManager());
    }
    void take (int m) { letGo (m); p.state.removeProperty (id ("to", m), &p.edit.getUndoManager()); }
    float lo (int m) const { return jlimit (0.0f, 1.0f, (float) p.state.getProperty (id ("lo", m), 0.1f)); }
    float hi (int m) const { return jlimit (0.0f, 1.0f, (float) p.state.getProperty (id ("hi", m), 0.95f)); }

    /* TURN THE KNOB: the next one that moves on this track is it */
    void listen (int m)
    {
        listening = m; heard.clear();
        if (auto* t = dynamic_cast<te::AudioTrack*> (p.getOwnerTrack()))
            for (auto* q : t->pluginList.getPlugins()) if (q != &p) for (auto* a : q->getAutomatableParameters()) heard.push_back ({ a, a->getCurrentNormalisedValue() });
    }
    int listening = -1;
    std::function<void (int, te::AutomatableParameter&)> onHeard;
    std::function<void()> slow;                                                /* twice a second */
    bool holding() const { for (auto& s : slot) if (s.here) return true; return false; }
    void tick()
    {
        if (listening >= 0)
        {
            te::AutomatableParameter::Ptr best; float far = 0.02f;
            for (auto& [a, v] : heard) if (a->getPlugin() == nullptr) continue; else if (const float d = std::abs (a->getCurrentNormalisedValue() - v); d > far) { far = d; best = a; }
            if (best != nullptr) { const int m = listening; listening = -1; heard.clear(); give (m, *best); if (onHeard) onHeard (m, *best); }
            return;                                                             /* (while it listens the hand moves nothing: only the mouse does) */
        }
        const auto mv = p.isEnabled() ? read() : Moves();
        const bool stays = (int) p.state.getProperty ("stay", 0) != 0, freeze = mv.fist && (int) p.state.getProperty ("freeze", 1) != 0;
        for (int m = 0; m < numMoves; ++m)
        {
            auto& s = slot[(size_t) m];
            auto a = target (m);
            if (a == nullptr) continue;
            if (mv.v[m] >= 0)
            {
                if (! s.here) { s.here = true; if (! s.back) s.home = a->getCurrentNormalisedValue(); s.back = false; s.now = a->getCurrentNormalisedValue(); a->parameterChangeGestureBegin(); }
                if (freeze) continue;
                turn (s, *a, lo (m) + (hi (m) - lo (m)) * mv.v[m], 0.35f);
            }
            else
            {
                if (s.here) { s.here = false; s.back = ! stays; if (stays) a->parameterChangeGestureEnd(); }
                if (s.back)
                {
                    turn (s, *a, s.home, 0.12f);
                    if (std::abs (s.now - s.home) < 0.002f) { s.now = s.home; a->setNormalisedParameter (s.home, sendNotification); s.back = false; a->parameterChangeGestureEnd(); }
                }
            }
        }
    }
private:
    struct Slot { String key; te::AutomatableParameter::Ptr par; bool here = false, back = false; float home = 0, now = 0; int look = 0; };
    static void turn (Slot& s, te::AutomatableParameter& a, float to, float speed)
    {
        const float was = s.now; s.now += (to - s.now) * speed;
        if (std::abs (s.now - was) > 0.0004f) a.setNormalisedParameter (s.now, sendNotification);
    }
    void letGo (int m)
    {
        auto& s = slot[(size_t) m];
        if ((s.here || s.back) && s.par != nullptr) { if ((int) p.state.getProperty ("stay", 0) == 0) s.par->setNormalisedParameter (s.home, sendNotification); s.par->parameterChangeGestureEnd(); }
        s.here = s.back = false;
    }
    void timerCallback() override { tick(); if (++beat % 30 == 0 && slow) slow(); }
    int beat = 0;
    te::Plugin& p;
    std::function<Moves()> read;
    std::array<Slot, (size_t) numMoves> slot;
    std::vector<std::pair<te::AutomatableParameter::Ptr, float>> heard;
};

/* a synth's filter by its name: the first movement has something to do right away */
inline te::AutomatableParameter* filterOf (te::Plugin& q)
{
    te::AutomatableParameter* some = nullptr;
    for (auto* a : q.getAutomatableParameters())
    {
        const auto n = a->getParameterName().trim().toUpperCase();
        if (n == "CUTOFF" || n == "FREQ" || n == "FILTER CUTOFF" || n == "VCF CUTOFF" || n == "FILTER FREQ") return a;
        if (some == nullptr && (n.contains ("CUTOFF") || n.contains ("FILTER FREQ")) && ! n.contains ("MOD") && ! n.contains ("ENV") && ! n.contains ("KEY")) some = a;
    }
    return some;
}
}
