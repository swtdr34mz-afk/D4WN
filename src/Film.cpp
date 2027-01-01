/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* THE FILM: D4WN plays a song and is filmed doing it, picture by picture. Only in a build with -DD4WN_FILM=ON (Linux), never in a release.
 *
 *   xvfb-run -s "-screen 0 3200x1800x24" D4WN --film song.json script.txt out/ [from=<s>] [to=<s>] [scale=2]
 *
 * Nothing here runs in real time. Each picture is 1/30 s of the song: the engine is asked for exactly that much audio (a hosted
 * device), D4WN's clock (everything JUCE measures) moves on by as much, D4WN draws, and the window is read from the X server. The hand
 * is a real one (XTest), so what lights up is what lights up for a user. Written: film.mkv (the pictures), film.wav (what was heard),
 * film.json (where the hand was). tools/film cuts it. */
#if D4WN_FILM
#include "Common.h"
#include "Session.h"
#define private public   /* the director may look behind the curtain: where a tile, a step, a field lies */
#include "ui/BeatGrid.h"
#include "ui/Views.h"
#include "ui/KitView.h"
#include "ui/VoiceView.h"
#undef private
#include "ui/Hologram.h"
#include "ui/PanelPics.h"
#include "ui/MasterDuel.h"
#include "FourAmPlugin.h"
#include "MasterPlugin.h"
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>
#include <dlfcn.h>
#include <pthread.h>

namespace film
{
    /* the clock: JUCE asks clock_gettime, and finds this one first. Threads still sleep in real time */
    static std::atomic<bool> held { false };
    static std::atomic<int64> micros { 0 };
}
extern "C" __attribute__ ((visibility ("hidden"))) int clock_gettime (clockid_t id, struct timespec* t) noexcept
{
    if (id == CLOCK_MONOTONIC && film::held.load())
    {
        const auto us = film::micros.load();
        t->tv_sec = (time_t) (us / 1000000); t->tv_nsec = (long) (us % 1000000) * 1000;
        return 0;
    }
    return (int) syscall (SYS_clock_gettime, id, t);
}

/* a wait "until": the film's clock says until when, the real one how long that is (else every thread would spin) */
extern "C" __attribute__ ((visibility ("hidden"))) int pthread_cond_clockwait (pthread_cond_t* c, pthread_mutex_t* m, clockid_t id, const struct timespec* until) noexcept (false)
{
    static auto* real = (int (*) (pthread_cond_t*, pthread_mutex_t*, clockid_t, const struct timespec*)) dlsym (RTLD_NEXT, "pthread_cond_clockwait");
    if (id != CLOCK_MONOTONIC || ! film::held.load()) return real (c, m, id, until);
    timespec now; syscall (SYS_clock_gettime, id, &now);
    int64 ns = ((int64) until->tv_sec * 1000000 - film::micros.load()) * 1000 + until->tv_nsec;
    ns = jmax ((int64) 0, ns) + (int64) now.tv_sec * 1000000000 + now.tv_nsec;
    timespec t; t.tv_sec = (time_t) (ns / 1000000000); t.tv_nsec = (long) (ns % 1000000000);
    return real (c, m, id, &t);
}

namespace filmx { bool open(); void hand (int x, int y); void button (int b, bool down); void key (const char* name, bool down); void wheel (int clicks); bool grab (int w, int h, std::vector<uint8_t>& bgr0); void sync(); }

namespace film
{
using namespace juce;
static constexpr double rate = 48000.0; static constexpr int block = 160, perFrame = 10, fps = 30;

struct Camera
{
    te::Engine& engine; te::HostedAudioDeviceInterface& io;
    AudioBuffer<float> b { 2, block }; MidiBuffer m; std::vector<float> heard; bool keep = false;
    void pump (int ms) { MessageManager::getInstance()->runDispatchLoopUntil (ms); }
    void audio()
    {
        b.clear(); m.clear(); io.processBlock (b, m);
        if (keep) for (int i = 0; i < block; ++i) { heard.push_back (b.getSample (0, i)); heard.push_back (b.getSample (1, i)); }
        micros += (int64) (block * 1000000 / rate);
    }
    void frame (int each) { for (int k = 0; k < perFrame; ++k) { audio(); if (k % 3 == 2) pump (each); } }
    void settle (double seconds) { for (int k = 0; k < (int) (seconds * fps); ++k) frame (2); }
};

static const PluginDescription* known (te::Engine& e, const String& name)
{
    static OwnedArray<PluginDescription> own;
    for (auto& d : e.getPluginManager().knownPluginList.getTypes())
        if (PanelPics::keyOf (d.name) == PanelPics::keyOf (name)) return own.add (new PluginDescription (d));
    return nullptr;
}
static te::Plugin* synthOf (te::AudioTrack& t) { return instrumentOf (t); }
static te::AutomatableParameter* knob (te::AudioTrack& t, const String& where, const String& name)
{
    if (where == "vol") return t.getVolumePlugin() != nullptr ? t.getVolumePlugin()->volParam.get() : nullptr;
    te::Plugin* p = synthOf (t);
    if (where == "eq") for (auto* q : t.pluginList) if (dynamic_cast<StripEqPlugin*> (q) != nullptr) p = q;
    if (p != nullptr) for (auto* a : p->getAutomatableParameters()) if (a->getParameterName().equalsIgnoreCase (name) || a->paramID == name) return a;
    std::printf ("film: no knob %s on %s\n", name.toRawUTF8(), t.getName().toRawUTF8()); return nullptr;
}

/* the song: a list of tracks with their notes, steps, files and curves (tools/film/song.py writes it) */
static void build (MainView& v, const var& j, Camera& cam)
{
    auto& s = v.session; auto& ts = s.edit->tempoSequence;
    auto at = [&] (double beat) { return ts.toTime (te::BeatPosition::fromBeats (beat)); };
    s.setupSong (Session::emptySong, Session::Mode::pro); v.applyMode();
    s.setBpm ((double) j["bpm"]);
    std::map<String, te::AudioTrack*> byName;
    for (auto& jt : *j["tracks"].getArray())
    {
        const String kind = jt["kind"].toString(), name = jt["name"].toString();
        te::AudioTrack* t = nullptr;
        if (kind == "machine")
        {
            if (jt["plugin"].toString() == "K1T") { t = s.rackCount() == 0 ? s.addBeatTrack() : s.newDrumRack(); if (auto* k = s.kit()) Session::applyKitStyle (*k, (int) jt["style"]); }
            else if (auto* d = known (s.engine, jt["plugin"].toString())) t = s.addMachine (*d);
            if (t == nullptr) { std::printf ("film: no machine %s\n", jt["plugin"].toString().toRawUTF8()); continue; }
            s.selectTrack (t); cam.settle (4.0);
            StringArray lanes; if (auto* sc = s.stepClip()) for (auto* c : sc->getChannels()) lanes.add (c->name.get() + " " + String (c->noteNumber.get()) + "/" + String (c->channel.get().getChannelNumber()));
            if (auto* one = s.stepClip()) { Array<te::Clip*> more; for (auto* c : t->getClips()) if (c != one) more.add (c); for (auto* c : more) s.eraseClip (*c); }   /* (DICHT comes with a song of its own) */
            std::printf ("film: %s lanes: %s\n", name.toRawUTF8(), lanes.joinIntoString (" | ").toRawUTF8());
            bool first = true;
            std::printf ("film:   the rack plays: %d, muted %d, outs %d\n", (int) s.rackPlays(), (int) t->isMuted (true), [&] { auto* e = dynamic_cast<te::ExternalPlugin*> (s.beatInstrument()); return e != nullptr && e->getAudioPluginInstance() != nullptr ? e->getAudioPluginInstance()->getTotalNumOutputChannels() : -1; }());
            for (auto& jc : *jt["clips"].getArray())
            {
                te::StepClip* sc = nullptr; const double from = jc["start"], len = jc["len"];
                if (first)
                {
                    sc = s.stepClip(); if (sc == nullptr) break;
                    sc->setStart (at (from), false, true); sc->setEnd (at (from + len), true);
                }
                else sc = s.addPattern (*t, from, len);
                first = false;
                if (sc == nullptr) { std::printf ("film: no pattern at %f on %s\n", from, name.toRawUTF8()); continue; }
                s.ownPattern (*sc);
                sc->setName (jc["name"].toString());
                auto p = sc->getPattern (0); p.clear(); const int steps = (int) jc["steps"]; p.setNumNotes (steps);
                if (auto* lanesJ = jc["lanes"].getDynamicObject())
                    for (auto& kv : lanesJ->getProperties())
                    {
                        const int ch = kv.name.toString().substring (1).getIntValue(); const String line = kv.value.toString(); Array<int> vel; bool any = false;
                        if (ch >= sc->getChannels().size()) continue;
                        for (int i = 0; i < steps; ++i)
                        {
                            const auto c = line[i % line.length()]; const int vv = c == 'X' ? 124 : c == 'x' ? 104 : c == 'o' ? 80 : c == 'g' ? 54 : 0;
                            vel.add (vv > 0 ? vv : 100); if (vv > 0) { p.setNote (ch, i, true); any = true; }
                        }
                        if (any) p.setVelocities (ch, vel);
                    }
                cam.settle (3.5);   /* (the machine gets the pattern, too: D4WN looks every 1.5 s) */
            }
        }
        else if (kind == "audio")
        {
            t = s.addAudioTrack();
            for (auto& jc : *jt["clips"].getArray())
                s.importAudio ({ File (jc["file"].toString()) }, t, (double) jc["start"]);
        }
        else
        {
            const PluginDescription* d = kind == "vst" ? known (s.engine, jt["plugin"].toString()) : nullptr;
            t = s.addTrack (d);
            if (t != nullptr && d == nullptr)
                if (auto* fa = dynamic_cast<FourAmPlugin*> (synthOf (*t)))
                {
                    const auto& f = FourAmPlugin::factory();
                    for (int i = 0; i < (int) f.size(); ++i) if (String (f[(size_t) i].name).startsWith (jt["preset"].toString())) { fa->loadFactory (i); break; }
                }
            if (t != nullptr)
                for (auto& jc : *jt["clips"].getArray())
                    if (auto* c = s.addClip (*t, te::BeatPosition::fromBeats ((double) jc["start"]), te::BeatDuration::fromBeats ((double) jc["len"])))
                    {
                        c->setName (jc["name"].toString());
                        for (auto& n : *jc["notes"].getArray())
                            c->getSequence().addNote ((int) n[0], te::BeatPosition::fromBeats ((double) n[1]), te::BeatDuration::fromBeats ((double) n[2]), (int) n[3], 0, nullptr);
                    }
        }
        if (t == nullptr) continue;
        t->setName (name); byName[name] = t;
        if (auto* k = jt["knobs"].getDynamicObject()) for (auto& kv : k->getProperties()) if (auto* a = knob (*t, "inst", kv.name.toString())) a->setParameter ((float) (double) kv.value, sendNotification);
        if (jt.hasProperty ("vol")) if (auto* vp = t->getVolumePlugin()) vp->setVolumeDb ((float) (double) jt["vol"]);
        if (auto* e = jt["eq"].getDynamicObject())
            if (auto* eq = s.eqOf (t))
            {
                eq->setEnabled (true);
                for (auto& kv : e->getProperties()) for (auto* a : eq->getAutomatableParameters()) if (a->paramID == kv.name.toString()) a->setParameter ((float) (double) kv.value, sendNotification);
            }
        if (jt.hasProperty ("comp")) if (auto* c = s.compOf (t)) { Session::setComp (*c, (int) jt["comp"][0], (float) (double) jt["comp"][1]); c->setEnabled (true); }
        if (jt.hasProperty ("pan")) if (auto* vp = t->getVolumePlugin()) vp->setPan ((float) (double) jt["pan"]);
        if (auto* a = jt["sends"].getArray()) for (int i = 0; i < a->size(); ++i) if ((double) (*a)[i] > 0) s.setSendLevel (*t, i, (float) (double) (*a)[i]);
        if (auto* a = jt["auto"].getArray())
            for (auto& ja : *a)
                if (auto* p = knob (*t, ja["where"].toString(), ja["knob"].toString()))
                    for (auto& pt : *ja["points"].getArray()) p->getCurve().addPoint (at ((double) pt[0]), (float) (double) pt[1], (float) (double) pt[2], nullptr);
        t->state.setProperty ("d4wnBeatAuto", false, nullptr);
        if ((bool) jt["showAuto"])
            if (auto* p = knob (*t, "inst", (*jt["auto"].getArray())[0]["knob"].toString()))
            { t->state.setProperty ("d4wnAuto", true, nullptr); t->state.setProperty ("d4wnAutoPlug", synthOf (*t)->itemID.toString(), nullptr); t->state.setProperty ("d4wnAutoParam", p->paramID, nullptr); }
        cam.settle (0.1);
    }
    if (auto* g = j["groups"].getArray())
        for (auto& jg : *g)
        {
            Array<te::AudioTrack*> mem; for (auto& n : *jg["members"].getArray()) if (byName.count (n.toString())) mem.add (byName[n.toString()]);
            if (mem.size() > 1) s.makeGroup (mem, jg["name"].toString());
        }
    Array<Session::Chord> ch;
    for (auto& c : *j["chords"].getArray()) ch.add ({ (double) c[0], (double) c[1], (int) c[2], (int) c[3] });
    s.setChords (ch);
    { Array<te::Clip*> old = s.sections(); for (auto* c : old) c->removeFromParent(); }
    for (auto& c : *j["parts"].getArray()) if (auto* cl = s.addSection ((double) c[0], (double) c[1])) cl->setName (c[2].toString());
    /* LIVE: rows of clips, taken from the arrangement by the beat they start at */
    if (auto* sc = j["scenes"].getArray())
        for (auto& row : *sc)
        {
            const double beat = row["beat"]; Array<te::Clip*> pick;
            for (auto* t : s.tracks()) for (auto* c : t->getClips()) if (c->getClipSlot() == nullptr)
            { const double a = c->getStartBeat().inBeats(); if (beat >= a - 0.01 && beat < a + c->getLengthInBeats().inBeats() - 0.01) { pick.add (c); break; } }
            s.setClipSelection (pick); s.clipsToSlots(); cam.settle (0.2);
        }
    if (auto* d = j["duck"].getArray())   /* everything makes room for the kick */
    {
        s.selectTrack (byName[j["kick"].toString()]); cam.settle (0.2);
        for (auto& n : *d) if (byName.count (n.toString())) s.duckTo (*byName[n.toString()], PumpPlugin::kick);
    }
    if (auto* m = s.masterPlugin())
    {
        m->setActive (true);
        if (auto* a = j["master"].getArray()) for (int i = 0; i < jmin (a->size(), (int) MasterPlugin::numKnobs); ++i) m->set (i, (float) (double) (*a)[i]);
    }
    for (auto* n : { "FX REVERB", "FX DELAY" })   /* the returns go last: nothing lies on them */
        for (auto* t : s.tracks()) if (t->getName() == n && s.tracks().getLast() != t) { s.moveTrackNextTo (*t, *s.tracks().getLast(), true); break; }
    s.setClipSelection ({}); s.selectTrack (nullptr);
    for (auto& [n, t] : byName) if (n == j["select"].toString()) s.selectTrack (t);
    s.changed(); cam.settle (0.5);
    std::printf ("film: %d tracks, %.1f s\n", s.tracks().size(), s.songSeconds());
}

/* one line of the script: <second> <what> <words> */
struct Cue { double at; String what; StringArray w; };

/* the parts of the program that have no name outside of their file: found by the name of their type */
static Component* seek (Component& c, const char* type) { if (! c.isVisible()) return nullptr; if (String (typeid (c).name()).contains (type)) return &c; for (auto* k : c.getChildren()) if (auto* f = seek (*k, type)) return f; return nullptr; }
static Component* seek (const char* type) { auto& d = Desktop::getInstance(); for (int i = d.getNumComponents(); --i >= 0;) if (auto* f = seek (*d.getComponent (i), type)) return f; return nullptr; }
static String typing; static int typed = 0; static double typeAt = 0, typeEach = 0.05;   /* words that are typed, letter by letter */
static VoiceTunePlugin* voiceOf (te::AudioTrack& t) { for (auto* p : t.pluginList) if (auto* v = dynamic_cast<VoiceTunePlugin*> (p)) return v; return nullptr; }
static int danceClip = 9; static double danceFrom = 3, danceAt = 0; static bool watchMaster = false; static int zoomLeft = 0; static float zoomStep = 1, zoomX = 0;   /* D4WN: which dance, from which second of it, since when */

static void act (MainView& v, const Cue& c, Camera& cam)
{
    auto& s = v.session; auto w = [&] (int i) { return c.w[i]; }; auto f = [&] (int i) { return c.w[i].getDoubleValue(); };
    auto track = [&] (const String& n) -> te::AudioTrack* { for (auto* t : s.tracks()) if (t->getName() == n) return t; return nullptr; };
    if (c.what == "view") v.setView (c.w[0].getIntValue());
    else if (c.what == "lower") v.lowerZone (c.w[0].getIntValue());
    else if (c.what == "fit") { Arrange::fitShown(); BeatGrid::fitShown(); }
    else if (c.what == "fitbeat") v.beatGrid().fitSong();
    else if (c.what == "follow") s.setFollow (w (0) == "on");
    else if (c.what == "zoom") v.arrangement().zoomAt ((float) f (0), (float) f (1));
    else if (c.what == "glide") { zoomX = (float) f (0); zoomLeft = roundToInt (f (2) * fps); zoomStep = (float) std::pow (f (1), 1.0 / jmax (1, zoomLeft)); }   /* zoom, over some time */
    else if (c.what == "beatdown") { auto& g = v.beatGrid(); g.scrollY = c.w[0].getIntValue(); g.layerDirty = true; g.repaint(); }
    else if (c.what == "start") s.edit->getLaunchQuantisation().type = w (0) == "now" ? te::LaunchQType::none : w (0) == "beat" ? te::LaunchQType::quarter : te::LaunchQType::bar;   /* LIVE: when a clip starts after the click */
    else if (c.what == "mixer") v.mix.openMastering (false);
    else if (c.what == "down") {}
    else if (c.what == "scroll") { v.arrangement().scrollY = c.w[0].getIntValue(); v.arrangement().resized(); v.arrangement().repaint(); }
    else if (c.what == "block")   /* LIVE's GRID: effect, beat, length, where the hand is on its field at the start and the end */
    {
        auto& q = v.live.stage.rows; q.refresh(); StageBlock b; b.fx = c.w[0].getIntValue(); b.start = f (1); b.len = f (2);
        b.x0 = (float) f (3); b.y0 = (float) f (4); b.x1 = (float) f (5); b.y1 = (float) f (6); q.g.blocks.push_back (b); q.write(); q.sheet.repaint();
    }
    else if (c.what == "gridrun") v.live.stage.rows.run (w (0) == "on");
    else if (c.what == "gridlength") v.live.stage.rows.setLength (f (0));
    else if (c.what == "select") { s.setClipSelection ({}); s.selectClip (nullptr); s.selectTrack (track (c.w.joinIntoString (" "))); }
    else if (c.what == "master") { if (auto* m = s.masterPlugin()) m->setActive (w (0) == "on"); }
    else if (c.what == "mastering") v.openMastering();
    else if (c.what == "shelf") v.showShelfTab (c.w[0].getIntValue());
    else if (c.what == "energy") Hologram::shotEnergy = c.w[0].getIntValue();
    else if (c.what == "knob") { if (auto* t = track (w (0))) if (auto* k = knob (*t, "inst", w (1))) k->setParameter ((float) f (2), sendNotification); }
    else if (c.what == "add") { if (auto* d = known (s.engine, c.w.joinIntoString (" "))) { auto* t = s.addTrack (d); if (t != nullptr) s.selectTrack (t); } }
    else if (c.what == "press") { if (auto* l = c.w[0].toRawUTF8()) v.keyPressed (KeyPress::createFromDescription (l)); }
    else if (c.what == "open") { if (auto* t = track (c.w.joinIntoString (" "))) if (auto* p = synthOf (*t)) openPluginWindow (*p); }
    else if (c.what == "program") { if (auto* t = track (w (0))) if (auto* e = dynamic_cast<te::ExternalPlugin*> (synthOf (*t))) { std::printf ("film: program %s of %d\n", e->getProgramName (c.w[1].getIntValue()).toRawUTF8(), e->getNumPrograms()); e->setCurrentProgram (c.w[1].getIntValue(), true); } }
    else if (c.what == "swap") { if (auto* t = track (w (0))) if (auto* d = known (s.engine, w (1))) s.setInstrument (*t, d); }
    else if (c.what == "vol") { if (auto* t = track (w (0))) if (auto* vp = t->getVolumePlugin()) vp->setVolumeDb ((float) f (1)); }
    else if (c.what == "fold") { for (auto* g : s.groups()) if (g->getName() == w (0)) s.setGroupClosed (*g, w (1) == "on"); }
    else if (c.what == "rows") { for (auto* t : s.tracks()) t->state.setProperty ("d4wnRowH", c.w[0].getIntValue(), nullptr); s.changed(); }
    else if (c.what == "dawn") { danceClip = c.w[0].getIntValue(); danceFrom = f (1); danceAt = c.at; }
    else if (c.what == "back") { for (auto* t : s.tracks()) { for (auto* sl : t->getClipSlotList().getClipSlots()) if (sl != nullptr) if (auto* c = sl->getClip()) if (auto lh = c->getLaunchHandle()) lh->stop ({}); t->playSlotClips = false; } }
    else if (c.what == "beat")   /* zoom, height of the rows, how far down: from the whole song */
    {
        auto& g = v.beatGrid(); if (g.px <= 0) g.fitSong();
        for (int i = 0; i < 60 && std::abs (f (0) / jmax (0.5, (double) g.px) - 1.0) > 0.002; ++i) g.zoomAt (g.headPlace(), (float) jlimit (0.8, 1.25, f (0) / jmax (0.5, (double) g.px)));
        g.setRowZoom ((float) f (1), 0); g.scrollY = (int) f (2); g.layerDirty = true; g.repaint();
        std::printf ("film: beat px %.1f rows %d height %d\n", (double) g.px, (int) g.rows.size(), g.contentH);
    }
    else if (c.what == "launch") v.live.launchScene (c.w[0].getIntValue(), f (1));   /* scene, from which beat on */
    else if (c.what == "grid") v.live.stage.showGrid (w (0) == "on");
    else if (c.what == "goto") s.edit->getTransport().setPosition (s.edit->tempoSequence.toTime (te::BeatPosition::fromBeats (f (0))));
    else if (c.what == "solo") { for (auto* t : s.tracks()) t->setSolo (t->getName() == c.w.joinIntoString (" ")); }
    else if (c.what == "watch") watchMaster = w (0) == "on";   /* BEFORE | AFTER is on a screen: it has seen the bars before the cut, too */
    else if (c.what == "machines")
    {
        for (auto* t : s.tracks()) if (s.isRack (*t))
        {
            s.selectTrack (t); cam.settle (0.3);
            String o; for (auto* k : t->getClips()) if (auto* sc = dynamic_cast<te::StepClip*> (k)) { int n = 0; for (int q = 0; q < sc->getChannels().size(); ++q) for (int i = 0; i < sc->getPattern (0).getNumNotes(); ++i) n += sc->getPattern (0).getNote (q, i); o << sc->getName() << (sc->isMuted() ? " MUTED " : " ") << n << ", "; }
            const auto st = s.linkState(); String at; for (int i = 0; i < st.getNumProperties(); ++i) at << st.getPropertyName (i).toString() << "=" << st.getProperty (st.getPropertyName (i)).toString().substring (0, 24) << " ";
            std::printf ("film: %s: %s\n   %s\n", t->getName().toRawUTF8(), o.toRawUTF8(), at.toRawUTF8());
        }
    }
    else if (c.what == "idea") v.track.tools.idea (false);
    else if (c.what == "ideamake") { if (auto* k = seek ("IdeaPanel")) k->keyPressed (KeyPress (KeyPress::returnKey)); }   /* (the click on MAKE IT does not reach the box: it is a window of its own) */
    else if (c.what == "type") { typing = w (1); typed = 0; typeAt = c.at; typeEach = f (0) / jmax (1, typing.length()); }
    else if (c.what == "keyboard") v.track.showPlayKeys (w (0) == "on");
    else if (c.what == "voice")   /* STIMMBRUCH on a track; then what it is set to */
    {
        if (auto* t = track (w (0)))
        {
            if (voiceOf (*t) == nullptr) { te::Plugin::Ptr p = s.edit->getPluginCache().createNewPlugin (VoiceTunePlugin::xmlTypeName, {}); if (p != nullptr) { t->pluginList.insertPlugin (p, 0, nullptr); s.feedVoices(); s.changed(); } }
            if (auto* p = voiceOf (*t)) { if (c.w.size() == 1) openPluginWindow (*p); for (int i = 1; i + 1 < c.w.size(); i += 2) p->par[c.w[i].getIntValue()]->setParameter ((float) f (i + 1), sendNotification); }
        }
    }
    else if (c.what == "play") { auto& tr = s.edit->getTransport(); if (w (0) == "on") tr.play (false); else tr.stop (false, false); }
    else if (c.what == "tracks") { for (auto* t : s.tracks()) { auto* p = synthOf (*t); std::printf ("film: track \"%s\" %s, %d clips\n", t->getName().toRawUTF8(), p != nullptr ? p->getName().toRawUTF8() : "-", t->getClips().size()); } }
    else if (c.what == "say") s.say (c.w.joinIntoString (" "));
    else if (c.what == "tree")   /* where things are: every component's name and place */
    {
        std::function<void (Component*, int)> walk = [&] (Component* k, int d) {
            if (! k->isVisible() || d > 5) return;
            auto r = v.getLocalArea (k, k->getLocalBounds());
            String n = typeid (*k).name(); if (auto* b = dynamic_cast<CapButton*> (k)) n << " \"" << b->text << "\"";
            std::printf ("%s%s %s\n", String::repeatedString ("  ", d).toRawUTF8(), n.toRawUTF8(), r.toString().toRawUTF8());
            for (auto* q : k->getChildren()) walk (q, d + 1); };
        walk (&v, 0); std::fflush (stdout);
    }
    else std::printf ("film: what is \"%s\"?\n", c.what.toRawUTF8());
    ignoreUnused (cam);
}

/* where the hand goes: "tile OASE", "button FOLLOW", "field 3 0.5 0.4" (a part of it), "row LEAD 40" (track, beat), "step TOPS HATS 21.5" (lane, beat) */
static bool place (MainView& v, const StringArray& w, Point<double>& out)
{
    auto put = [&] (Component& c, Point<float> p) { const auto q = v.getLocalPoint (&c, p); out = { (double) q.x, (double) q.y }; return true; };
    const String what = w[0], name = w[1]; auto& t = v.track;
    if (what == "tile") { for (auto& p : t.zone.placed) if (PanelPics::keyOf (t.zone.items[p.item].name) == PanelPics::keyOf (name)) return put (t.zone, p.r.getCentre()); }
    else if (what == "button")
    {
        CapButton* b = nullptr; std::function<void (Component*)> walk = [&] (Component* k) { if (! k->isVisible()) return; if (auto* c = dynamic_cast<CapButton*> (k)) if (c->text == name && c->getWidth() > 4 && b == nullptr) b = c; for (auto* q : k->getChildren()) walk (q); };
        walk (&v); if (b != nullptr) return put (*b, b->getLocalBounds().toFloat().getCentre());
        if (name == "FOLLOW") return put (t.tools, t.tools.item (4).getCentre());
    }
    else if (what == "ideago") { if (auto* k = seek ("IdeaPanel")) return put (*k, { (float) k->getWidth() - 14.0f - 2 * 128.0f + 60.0f, (float) k->getHeight() - 45.0f }); }
    else if (what == "ideachip") { if (auto* k = seek ("IdeaPanel")) return put (*k, { w[1].getFloatValue(), w[2].getFloatValue() }); }
    else if (what == "key") { auto& k = *t.playKeys; const auto r = k.keyRect (name.getIntValue()); return put (k, { r.getCentreX(), r.getY() + r.getHeight() * 0.84f }); }
    else if (what == "voice") { if (auto* k = dynamic_cast<VoiceView*> (seek ("VoiceView"))) { const float q = k->scale(); return put (*k, Point<float> (w[1].getFloatValue(), w[2].getFloatValue()) * q + k->offset (q)); } }   /* a place on its panel, 1600 x 640 */
    else if (what == "field") { const auto r = v.live.stage.field (name.getIntValue()); return put (v.live.stage, { r.getX() + r.getWidth() * w[2].getFloatValue(), r.getY() + r.getHeight() * w[3].getFloatValue() }); }
    else if (what == "cell") { const auto ts = v.session.tracks(); for (int i = 0; i < ts.size(); ++i) if (ts[i]->getName() == name) return put (v.live, v.live.cell (i, w[2].getIntValue()).getCentre()); }
    else if (what == "fx") { auto& q = v.live.stage.rows; const auto r = q.rowOf (name.getIntValue()); return put (q, { q.names() + ((float) q.getWidth() - q.names()) * (float) (w[2].getDoubleValue() / q.length()), r.getCentreY() }); }
    else if (what == "row") { auto& a = t.arrange; const auto ts = v.session.tracks(); for (int i = 0; i < ts.size(); ++i) if (ts[i]->getName() == name) return put (a, { a.beatToX (w[2].getDoubleValue()), (float) a.rowOf (i).getCentreY() }); }
    else if (what == "step")
    {
        auto& g = t.grid; for (auto& r : g.rows) if (r.t != nullptr && r.t->getName() == name && r.isSteps() && r.name.equalsIgnoreCase (w[2])) return put (g, { g.xOf (w[3].getDoubleValue() + 0.125), (float) (BeatGrid::rulerH + r.y - g.scrollY + r.h / 2) });
    }
    std::printf ("film: where is %s?\n", w.joinIntoString (" ").toRawUTF8()); return false;
}

int run (te::Engine& engine, const StringArray& args)
{
    if (! filmx::open()) { std::printf ("film: no X server\n"); return 1; }
    double from = 0, to = 0, scale = 5.0 / 3.0; bool picsOnly = args.contains ("stills");
    for (auto& a : args) { if (a.startsWith ("from=")) from = a.substring (5).getDoubleValue(); if (a.startsWith ("to=")) to = a.substring (3).getDoubleValue(); if (a.startsWith ("scale=")) scale = a.substring (6).getDoubleValue(); }
    const File out (args[3].unquoted()); out.createDirectory();
    const var song = JSON::parse (File (args[1].unquoted()));
    const int W = 1920, H = 1080;
    auto& kl = engine.getPluginManager().knownPluginList;
    {   /* the real ones first, then the names P0RT4L would have put there (their panels come from the homepage's pictures) */
        VST3PluginFormat vst3; kl.clear();
        for (auto& f : File ("~/.vst3/SWTDR34MZ").findChildFiles (File::findDirectories, false, "*.vst3"))
        { OwnedArray<PluginDescription> got; vst3.findAllTypesForFile (got, f.getFullPathName()); for (auto* d : got) kl.addType (*d); }
        int uid = 0x0f110000;
        for (auto& j : *song["shelf"].getArray())
        {
            const String n = j["name"].toString(); if (known (engine, n) != nullptr) continue;
            PluginDescription d; d.name = d.descriptiveName = n; d.manufacturerName = "swtdr34mz"; d.isInstrument = ! (bool) j["fx"]; d.category = d.isInstrument ? "Instrument|Synth" : "Fx";
            d.pluginFormatName = "VST3"; d.fileOrIdentifier = "/fake/" + n + ".vst3"; d.uniqueId = d.deprecatedUid = ++uid; kl.addType (d);
        }
        std::printf ("film: %d plugins on the shelf\n", kl.getNumTypes());
    }
    PanelPics::source() = song["panels"].toString();
    auto& io = engine.getDeviceManager().getHostedAudioDeviceInterface();
    { te::HostedAudioDeviceInterface::Parameters p; p.sampleRate = rate; p.blockSize = block; p.inputChannels = 0; p.outputChannels = 2; io.initialise (p); io.prepareToPlay (rate, block); }
    micros = (int64) (Time::getMillisecondCounterHiRes() * 1000.0); held = true;
    Desktop::getInstance().setGlobalScaleFactor ((float) scale);
    Camera cam { engine, io };
    std::vector<Cue> cues;
    for (auto& l : StringArray::fromLines (File (args[2].unquoted()).loadFileAsString()))
    {
        auto t = StringArray::fromTokens (l.upToFirstOccurrenceOf ("#", false, false), " \t", "\""); t.removeEmptyStrings();
        if (t.size() < 2) continue;
        for (auto& x : t) x = x.unquoted();
        Cue c; c.at = t[0].getDoubleValue(); c.what = t[1]; t.removeRange (0, 2); c.w = t; cues.push_back (c);
    }
    std::stable_sort (cues.begin(), cues.end(), [] (auto& a, auto& b) { return a.at < b.at; });
    {
        MainView::noTour() = true; Session::starterContent = false;
        MainView v (engine);
        te::EditPlaybackContext::d4wnSoftSwap = nullptr;   /* (waits for the sound card, and here this thread is the sound card) */
        v.setOpaque (true); v.addToDesktop (0); v.setBounds (0, 0, W, H); v.setVisible (true); v.toFront (true);
        auto& s = v.session; auto& tr = s.edit->getTransport();
        light::setMode (light::never); Hologram::setTalks (false);
        tr.freePlaybackContext(); tr.ensureContextAllocated(); cam.settle (0.5);
        build (v, song, cam);
        tr.ensureContextAllocated();
        Hologram::shotInputMs = 0; Hologram::shotEnergy = 3; Hologram::shotPlaying = 1;
        /* the hand: goes from place to place; the script says when it has to be there */
        struct Way { double a, b; Point<double> from, to; StringArray after; }; std::vector<Way> ways; Point<double> hand (1100, 700); bool down = false;
        size_t next = 0;
        auto move = [&] (double t) {
            if (ways.empty()) return;
            auto& w = ways.back(); if (! w.after.isEmpty()) place (v, w.after, w.to);
            const double q = jlimit (0.0, 1.0, (t - w.a) / (w.b - w.a)), e = q * q * q * (q * (q * 6 - 15) + 10);
            hand = w.from + (w.to - w.from) * e; filmx::hand (roundToInt (hand.x * scale), roundToInt (hand.y * scale));
            if (q >= 1.0 && w.after.isEmpty()) ways.clear();
        };
        auto doCues = [&] (double t) {
            move (t);   /* (where it is now, before it presses) */
            while (next < cues.size() && cues[next].at <= t + 1.0e-6)
            {
                auto& c = cues[next++]; auto f = [&] (int i) { return c.w[i].getDoubleValue(); };
                if (c.what == "go") ways = { { t, t + jmax (0.001, f (2)), hand, { f (0), f (1) } } };          /* go x y seconds */
                else if (c.what == "to" || c.what == "at")                                                       /* to <seconds> tile OASE   |   at tile OASE */
                {
                    auto w = c.w; double sec = 0.001; if (c.what == "to") { sec = f (0); w.remove (0); }
                    Point<double> p; if (place (v, w, p)) ways = { { t, t + sec, hand, p, w[0] == "step" ? w : StringArray() } };   /* (a step glides on: the hand goes with it) */
                }
                else if (c.what == "hold") filmx::key (c.w[0].toRawUTF8(), true);
                else if (c.what == "release") filmx::key (c.w[0].toRawUTF8(), false);
                else if (c.what == "jump") { ways.clear(); hand = { f (0), f (1) }; filmx::hand (roundToInt (hand.x * scale), roundToInt (hand.y * scale)); }
                else if (c.what == "down") { filmx::button (1, true); down = true; }
                else if (c.what == "up") { filmx::button (1, false); down = false; }
                else if (c.what == "wheel") filmx::wheel (c.w[0].getIntValue());
                else if (c.what == "key") { filmx::key (c.w[0].toRawUTF8(), true); filmx::key (c.w[0].toRawUTF8(), false); }
                else act (v, c, cam);
            }
            move (t);
        };
        /* a rehearsal: while the song plays, each machine gets what BEAT shows (they hear their host only then) */
        tr.play (false);
        for (int round = 0; round < 2; ++round) for (auto* t : s.tracks()) if (s.isRack (*t)) { s.selectTrack (t); cam.settle (1.8); }
        tr.stop (false, false); tr.setPosition (te::TimePosition()); cam.settle (0.5);
        /* everything before the first beat */
        while (next < cues.size() && cues[next].at < 0) { const double t = cues[next].at; doCues (t); cam.settle (0.4); }
        cam.settle (1.0);
        const double total = (double) song["seconds"]; const int frames = roundToInt (total * fps), a = roundToInt (from * fps), z = to > 0 ? roundToInt (to * fps) : frames;
        const int pw = roundToInt (W * scale), ph = roundToInt (H * scale);
        FILE* pipe = nullptr;
        if (! picsOnly) pipe = popen (("ffmpeg -loglevel error -y -f rawvideo -pix_fmt bgr0 -s " + String (pw) + "x" + String (ph) + " -r 30 -i - -c:v libx264 -preset ultrafast -qp 14 -pix_fmt yuv444p " + out.getChildFile ("film.mkv").getFullPathName().quoted()).toRawUTF8(), "w");
        tr.setPosition (te::TimePosition()); tr.looping = false; tr.play (false); cam.keep = true;
        std::vector<uint8_t> pic; String json; const auto t0 = Time::currentTimeMillis();
        for (int k = 0; k < z; ++k)
        {
            const double t = k / (double) fps; const bool shown = k >= a - 8;
            if (shown || k % 1 == 0) doCues (t);
            if (watchMaster) if (auto* m = s.masterPlugin()) m->watched = true;
            while (typed < typing.length() && t >= typeAt + typed * typeEach) { if (auto* p = seek ("IdeaPanel")) for (auto* q : p->getChildren()) if (auto* e = dynamic_cast<TextEditor*> (q)) e->insertTextAtCaret (String::charToString (typing[typed])); ++typed; }
            if (Component::getNumCurrentlyModalComponents() > 0) if (auto* peer = v.getPeer()) { peer->grabFocus(); cam.pump (1); }   /* (a box that opens closes again if nobody looks at the program, and no window manager says so here) */
            if (zoomLeft > 0) { v.arrangement().zoomAt (zoomX, zoomStep); --zoomLeft; }
            v.inspector.holo.transStart = -1.0e9;   /* (she cuts with the film, not by herself) */
            Hologram::shotClip = danceClip; Hologram::shotPos = jlimit (0.0, 1.0, (danceFrom + jmax (0.0, t - danceAt)) / 15.07);
            cam.frame (shown ? 4 : 1);
            if (shown) { cam.pump (14); filmx::sync(); }
            json << (k == 0 ? "[" : ",\n") << "[" << k << "," << String (hand.x, 2) << "," << String (hand.y, 2) << "," << (down ? 1 : 0) << "," << String (s.beatsNow(), 3) << "]";
            if (k < a) continue;
            if (picsOnly && k % args.getReference (args.indexOf ("stills") + 1).getIntValue() != 0) continue;
            if (! filmx::grab (pw, ph, pic)) { std::printf ("film: no picture\n"); break; }
            if (pipe != nullptr) fwrite (pic.data(), 1, pic.size(), pipe);
            else
            {
                Image img (Image::RGB, pw, ph, false); { Image::BitmapData d (img, Image::BitmapData::writeOnly); for (int y = 0; y < ph; ++y) for (int x = 0; x < pw; ++x) { auto* q = pic.data() + ((size_t) y * (size_t) pw + (size_t) x) * 4; d.setPixelColour (x, y, Colour (q[2], q[1], q[0])); } }
                File o (out.getChildFile (String (k).paddedLeft ('0', 4) + ".jpg")); o.deleteFile(); FileOutputStream os (o); JPEGImageFormat j2; j2.setQuality (0.85f); j2.writeImageToStream (img, os);
            }
            if (k % 60 == 0) { std::printf ("film: %d/%d  %.0f ms a picture\n", k, z, (double) (Time::currentTimeMillis() - t0) / jmax (1, k - a + 1)); std::fflush (stdout); }
        }
        if (pipe != nullptr) pclose (pipe);
        out.getChildFile ("film.json").replaceWithText (json + "]\n");
        { WavAudioFormat w; File o (out.getChildFile ("film.wav")); o.deleteFile(); auto* os = o.createOutputStream().release(); std::unique_ptr<AudioFormatWriter> wr (w.createWriterFor (os, rate, 2, 24, {}, 0));
          const int n = (int) cam.heard.size() / 2; AudioBuffer<float> all (2, jmax (1, n)); for (int i = 0; i < n; ++i) { all.setSample (0, i, cam.heard[(size_t) i * 2]); all.setSample (1, i, cam.heard[(size_t) i * 2 + 1]); } wr->writeFromAudioSampleBuffer (all, 0, n); }
        std::printf ("film: done, %.1f s of sound, loudest %.2f\n", (double) cam.heard.size() / 2 / rate, [&] { float p = 0; for (auto x : cam.heard) p = jmax (p, std::abs (x)); return p; }());
        std::fflush (stdout);
        tr.stop (false, false); held = false;
        std::_Exit (0);     /* (nothing to save, nothing to keep) */
    }
}
}
int d4wnFilm (te::Engine& e, const juce::StringArray& a) { return film::run (e, a); }
#endif
