/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* EXTERNAL SYNTHS: a real synth beside the computer as a track. The engine's insert plugin stands where the synth of a track
 * stands: the notes go out on a MIDI port, on one channel, and the sound comes back in through the interface. Without a sound
 * input the track only sends notes (the synth hangs on a mixer of its own).
 *
 * TIME (externalMs): how late the synth answers. With a sound input D4WN plays everything else that much later, so it is in
 * time; MEASURE finds the number by itself. Without one the notes wait for what D4WN plays (d4wnLater).
 *
 * RECORD ITS SOUND: an export runs faster than real time and can't hear a synth. The song is played once, what comes in is
 * written dry to a file and lands on a copy of the channel ("TAKE 5 SOUND"); the synth's own track is muted, nothing is lost.
 * Several synths at once. What the engine gives us for all that: tools/engine_patch.cmake, "External synths". */
#include <tracktion_graph/tracktion_graph.h>
#include "Session.h"
#include "Po16.h"
#include "ui/Theme.h"

static const Identifier hwID ("d4wnHw"), chID ("d4wnCh"), soundOfID ("d4wnSoundOf");
static const char* nameless = Session::anyExternal;

/* ---------------------------------------------------------------------------------- the track --- */
PluginDescription Session::externalDesc (const String& midiOut)
{
    PluginDescription d;
    d.name = midiOut; d.descriptiveName = "External synth"; d.pluginFormatName = "D4WN"; d.fileOrIdentifier = "d4wn-external"; d.manufacturerName = "swtdr34mz";
    d.category = "Synth"; d.isInstrument = true; d.uniqueId = d.deprecatedUid = 0x45585453;
    return d;
}

StringArray Session::externalPorts() const
{
    StringArray out;
    for (auto& n : midiOutputs())
        if (! isDawPortName (n) && ! n.startsWithIgnoreCase ("MIDIOUT2 (Launchkey") && ! Po16::isPo16 (n)) out.addIfNotAlreadyThere (n);
    return out;
}

/* the first one nobody plays on yet; Windows' own little synth is the last choice */
String Session::freeExternalPort() const
{
    const auto all = externalPorts();
    for (auto& p : all) if (! p.containsIgnoreCase ("Microsoft GS") && ! p.containsIgnoreCase ("Midi Through") && externalUser (p, nullptr).isEmpty()) return p;
    return {};
}

String Session::externalUser (const String& midiOut, const te::AudioTrack* notThis) const
{
    for (auto* t : hardwareTracks())
        if (t != notThis) if (auto* i = hardwareOf (*t); i != nullptr && i->outputDevice.get() == midiOut) return t->getName();
    return {};
}

te::AudioTrack* Session::addExternal (const String& midiOut)
{
    const OneUndoStep one (*edit, "Add external synth");
    const int n = tracks().size();
    auto t = edit->insertNewAudioTrack (endOfSong(), nullptr);
    if (t == nullptr) return nullptr;
    t->setColour (theme::trackColour (n + 1));
    t->setName (nameless);
    makeExternal (*t, midiOut);
    ensureChannelStrip (t->pluginList);
    selectTrack (t.get());
    return t.get();
}

void Session::makeExternal (te::AudioTrack& t, const String& midiOut)
{
    const OneUndoStep one (*edit, "External synth");
    te::AudioTrack::Ptr keep (&t);
    String was;                                    /* a track that is called like its old synth is called like the new one */
    for (int i = t.pluginList.size(); --i >= 0;)
        if (te::Plugin::Ptr p = t.pluginList[i]; p->isSynth() || dynamic_cast<te::SamplerPlugin*> (p.get()) != nullptr) { was = p->getName(); p->deleteFromParent(); }
    auto p = edit->getPluginCache().createNewPlugin (te::InsertPlugin::create());
    auto* ins = dynamic_cast<te::InsertPlugin*> (p.get());
    if (ins == nullptr) return;
    auto* um = &edit->getUndoManager();
    ins->name = String (nameless);
    t.pluginList.insertPlugin (p, noteFxEnd (t.pluginList), nullptr);
    t.state.setProperty (hwID, "external", um);
    if (was.isNotEmpty() && t.getName().equalsIgnoreCase (was)) t.setName (nameless);
    /* two on one port: the second one gets the next free channel */
    int ch = 1;
    for (bool free = false; ! free && ch < 16;)
    {
        free = true;
        for (auto* o : hardwareTracks())
            if (auto* i = hardwareOf (*o); o != &t && i != nullptr && midiOut.isNotEmpty() && i->outputDevice.get() == midiOut && channelSetting (*o) == ch) { free = false; ++ch; break; }
    }
    t.state.setProperty (chID, ch, um);
    for (auto* n : noteFx (t)) if (n->kind == notefx::TUNING) n->instrumentIs (instrumentName (t));
    setHardwareOut (t, midiOut);
    placeChordMode();
    externalSig = "-";
    tendExternals();
    say (midiOut.isEmpty() ? String ("EXTERNAL SYNTH: choose its MIDI port") : shortPort (midiOut) + ": it plays this track's notes. SOUND IN brings its sound into D4WN");
}

bool Session::externalIsThere (te::AudioTrack& t) const
{
    auto* i = hardwareOf (t);
    return i != nullptr && i->getSendDeviceType() == te::InsertPlugin::midiDevice && midiOutputs().contains (i->outputDevice.get());
}

bool Session::externalHears (te::AudioTrack& t) const
{
    auto* i = hardwareOf (t);
    return i != nullptr && i->getReturnDeviceType() == te::InsertPlugin::audioDevice;
}

double Session::externalMs (te::AudioTrack& t) const { auto* i = hardwareOf (t); return i != nullptr ? i->manualAdjustMs.get() : 0.0; }
void Session::setExternalMs (te::AudioTrack& t, double ms)
{
    ms = jlimit (-50.0, 200.0, std::round (ms * 10.0) / 10.0);
    if (auto* i = hardwareOf (t); i != nullptr && i->manualAdjustMs.get() != ms) { newUndoStep (*edit, "External synth: time"); i->manualAdjustMs = ms; }
    changed();
}

void Session::tendExternals()
{
    if (edit == nullptr) return;
    const auto all = hardwareTracks();
    auto& dm = engine.getDeviceManager();
    /* a synth that went (deleted, switched off, on another port now) gets the end of every note it still plays */
    StringArray playing;
    for (auto* t : all) if (auto* i = hardwareOf (*t); i != nullptr && i->isEnabled() && i->outputDevice.get().isNotEmpty()) playing.add (t->itemID.toString() + "|" + i->outputDevice.get());
    if (playing != externalPlaying)
    {
        for (auto& was : externalPlaying)
            if (! playing.contains (was))
                for (int k = 0; k < dm.getNumMidiOutDevices(); ++k)
                    if (auto* d = dm.getMidiOutDevice (k); d != nullptr && d->getName() == was.fromFirstOccurrenceOf ("|", false, false)) d->sendNoteOffMessages();
        externalPlaying = playing;
    }
    if (all.isEmpty()) return;
    auto* dev = dm.deviceManager.getCurrentAudioDevice();
    auto* c = edit->getCurrentPlaybackContext();
    const double rate = dev != nullptr ? jmax (8000.0, dev->getCurrentSampleRate()) : 44100.0;
    /* D4WN's own sound leaves the speakers this much after the notes leave the port */
    const double own = dev != nullptr ? (dev->getOutputLatencyInSamples() + (c != nullptr ? c->getLatencySamples() : 0)) / rate : 0.0;
    const bool plays = edit->getTransport().isPlaying();
    StringArray ports, ins;      /* (open ones: a port that is lent or switched off is listed too) */
    for (int k = 0; k < dm.getNumMidiOutDevices(); ++k) if (auto* d = dm.getMidiOutDevice (k); d != nullptr && d->isEnabled()) ports.add (d->getName());
    for (auto* w : dm.getWaveInputDevices()) if (w->isEnabled()) ins.add (w->getName());
    String now;
    for (auto* t : all)
        if (auto* i = hardwareOf (*t))
        {
            i->d4wnChannel = channelSetting (*t);
            /* (stopped nothing waits: what you play comes at once) */
            i->d4wnLater = plays && i->inputDevice.get().isEmpty() ? jlimit (0.0, 0.24, own + i->manualAdjustMs.get() * 0.001) : 0.0;
            now << t->itemID.toString() << (ports.contains (i->outputDevice.get()) ? "+" : "-") << (ins.contains (i->inputDevice.get()) ? "+" : "-");
        }
    if (now == externalSig) return;
    const bool again = externalSig.isNotEmpty();
    externalSig = now;
    /* one was plugged in or pulled out: the engine looks for its ports again */
    bool other = false;
    for (auto* t : all)
        if (auto* i = hardwareOf (*t))
        {
            const auto a = i->getSendDeviceType(), b = i->getReturnDeviceType();
            i->updateDeviceTypes();
            other = other || a != i->getSendDeviceType() || b != i->getReturnDeviceType();
        }
    if (again && other) edit->restartPlayback();
    changed();
}

/* ------------------------------------------------------------------------------------ its sound --- */
/* (the engine leaves M and S out of UNDO. Here the switch belongs to the step: UNDO after a recording must not leave a silent synth) */
static void muteWithUndo (te::Track& t, bool on) { t.state.setProperty (te::IDs::mute, on, &t.edit.getUndoManager()); }

te::AudioTrack* Session::externalSound (te::AudioTrack& t) const
{
    const auto id = t.itemID.toString();
    for (auto* x : tracks()) if (x->state.getProperty (soundOfID).toString() == id) return x;
    return nullptr;
}

void Session::setExternalLive (te::AudioTrack& t, bool live)
{
    auto* snd = externalSound (t);
    newUndoStep (*edit, live ? "The synth itself" : "Its recorded sound");
    muteWithUndo (t, ! live && snd != nullptr);
    if (snd == nullptr) { changed(); return; }
    muteWithUndo (*snd, live);
    say (live ? t.getName() + " plays itself again, its recorded sound is muted" : "The recorded sound of " + t.getName() + " plays, the synth is muted");
    changed();
}

Array<te::AudioTrack*> Session::unheardExternals() const
{
    Array<te::AudioTrack*> out;
    bool solo = false;
    for (auto* t : tracks()) solo = solo || t->isSolo (true);
    for (auto* t : hardwareTracks())
    {
        if (t->isMuted (true) || (solo && ! t->isSolo (true) && ! t->isSoloIsolate (true))) continue;
        for (auto* c : t->getClips())
            if (auto* m = dynamic_cast<te::MidiClip*> (c); m != nullptr && ! m->isMuted() && m->getSequence().getNumNotes() > 0) { out.add (t); break; }
    }
    return out;
}

namespace
{
/* one synth while the song is recorded: what comes in goes to its file, from the moment that belongs to the song's first beat */
struct SoundFile : te::InsertPlugin::D4wnTap
{
    te::Plugin::Ptr keep; te::InsertPlugin* ins = nullptr;
    te::EditItemID track; String name; File file;
    std::unique_ptr<AudioFormatWriter::ThreadedWriter> w;
    int channels = 2;
    tracktion::graph::PlayHead* head = nullptr;
    bool begun = false; int64 begin = 0, next = 0;       /* the audio thread's own */
    int64 from = 0;                                      /* the place in the song the file begins at, in samples */
    std::atomic<float> top { 0 }, lately { 0 };
    std::atomic<bool> lost { false };

    void noteOut (int64) override {}
    void soundIn (const float* const* ch, int n, int num, int64 sample) override
    {
        if (w == nullptr || n < 1) return;
        if (! begun)
        {
            if (head == nullptr || ! head->isPlaying()) return;
            begin = next = sample - head->referenceSamplePositionToTimelinePositionUnlooped (sample) + from + ins->getLatencyNumSamples();
            begun = true;
        }
        if (sample + num <= next) return;
        if (sample > next) { quiet (sample - next); next = sample; }        /* the sound card dropped something: the rest stays in time */
        const int skip = (int) (next - sample), len = num - skip;
        const float* p[2] = { ch[0] + skip, ch[jmin (n, 2) - 1] + skip };
        if (! w->write (p, len)) lost = true;
        next = sample + num;
        float t = 0;
        for (int c = 0; c < channels; ++c) for (int i = 0; i < len; ++i) t = jmax (t, std::abs (p[c][i]));
        if (t > top.load()) top = t;
        if (t > lately.load()) lately = t;
    }
    void quiet (int64 len)
    {
        static const float zeros[512] = {};
        const float* p[2] = { zeros, zeros };
        for (len = jmin (len, (int64) 480000); len > 0; len -= 512) if (! w->write (p, (int) jmin (len, (int64) 512))) lost = true;
    }
    ~SoundFile() override { if (ins != nullptr) ins->d4wnSetTap (nullptr); }
};

struct SoundTake : Session::ExternalJob, private Timer
{
    SoundTake (Session& x, const Array<te::AudioTrack*>& which, std::function<void()> f, Session::ExternalPart what) : s (x), then (std::move (f)), disk ("external synths"), part (what)
    {
        auto& dm = s.engine.getDeviceManager();
        const double rate = dm.getSampleRate();
        auto& tr = s.edit->getTransport();
        disk.startThread();
        const auto folder = s.file.getParentDirectory().getChildFile ("Bounces");
        folder.createDirectory();
        for (auto* t : which)
        {
            auto one = std::make_unique<SoundFile>();
            one->ins = s.hardwareOf (*t); one->keep = one->ins; one->track = t->itemID; one->name = t->getName();
            for (auto* w : dm.getWaveInputDevices()) if (w->getName() == one->ins->inputDevice.get()) one->channels = jlimit (1, 2, (int) w->getChannelSet().size());
            one->file = folder.getChildFile (File::createLegalFileName (t->getName()) + " " + Time::getCurrentTime().formatted ("%H%M%S") + ".wav").getNonexistentSibling();
            if (auto os = one->file.createOutputStream())
                if (auto* w = WavAudioFormat().createWriterFor (os.get(), rate, (unsigned) one->channels, 32, {}, 0)) { os.release(); one->w = std::make_unique<AudioFormatWriter::ThreadedWriter> (w, disk, 1 << 17); }
            end = jmax (end, Session::lastNoteOf (*t));
            if (one->w == nullptr) { failed = true; return; }
            synths.push_back (std::move (one));
        }
        if (part == Session::extLoop) { from = tr.getLoopRange().getStart().inSeconds(); end = tr.getLoopRange().getEnd().inSeconds(); }
        if (part == Session::extOpen) { from = tr.getPosition().inSeconds(); end = 0; }
        for (auto& o : synths) o->from = (int64) std::llround (from * rate);
        /* the song from there on, without going round, nothing soloed away, no click */
        looped = tr.looping.get(); at = tr.getPosition(); click = s.edit->clickTrackEnabled.get();
        for (auto* t : s.tracks()) { if (t->isSolo (false)) { solos.add (t->itemID); t->setSolo (false); } }
        for (auto* t : which)
        {
            if (t->isMuted (false)) { mutes.add (t->itemID); t->setMute (false); }
            if (auto* old = s.externalSound (*t); old != nullptr && ! old->isMuted (false)) { hushed.add (old->itemID); old->setMute (true); }      /* (not both at once) */
        }
        tr.looping = false; s.edit->clickTrackEnabled = false;
        tr.setPosition (te::TimePosition::fromSeconds (from));
        s.tendExternals();
        tr.ensureContextAllocated();
        context = s.edit->getCurrentPlaybackContext();
        for (auto& o : synths) { o->head = context != nullptr ? context->getNodePlayHead() : nullptr; o->ins->d4wnSetTap (o.get()); }
        tr.play (false);
        started = Time::getMillisecondCounter();
        track = which.isEmpty() ? te::EditItemID() : which[0]->itemID;
        startTimerHz (10);
    }
    ~SoundTake() override { drop(); }
    bool isOn (te::EditItemID id) const override { for (auto& o : synths) if (o->track == id) return true; return false; }
    bool failed = false;

private:
    Session& s;
    std::function<void()> then;
    TimeSliceThread disk;
    std::vector<std::unique_ptr<SoundFile>> synths;
    te::EditPlaybackContext* context = nullptr;
    const Session::ExternalPart part;
    double from = 0, end = 0, silentSince = -1;
    bool looped = false, click = false, done = false;
    te::TimePosition at;
    Array<te::EditItemID> solos, mutes, hushed;
    uint32 started = 0; int shown = -1;

    static String clock (double secs) { return String ((int) secs / 60) + ":" + String ((int) secs % 60).paddedLeft ('0', 2); }
    String names() const { StringArray n; for (auto& o : synths) n.add (o->name); return n.joinIntoString (", "); }
    void drop()                 /* nothing is kept, everything as before */
    {
        stopTimer();
        if (done) return;
        done = true;
        for (auto& o : synths) { o->ins->d4wnSetTap (nullptr); o->w.reset(); o->file.deleteFile(); }
        giveBack();
    }
    void giveBack()
    {
        if (s.edit == nullptr) return;
        auto& tr = s.edit->getTransport();
        if (tr.isPlaying()) tr.stop (false, false);
        for (auto* t : s.tracks()) { if (solos.contains (t->itemID)) t->setSolo (true); if (mutes.contains (t->itemID)) t->setMute (true); if (hushed.contains (t->itemID)) t->setMute (false); }
        solos.clear(); mutes.clear(); hushed.clear();
        s.edit->clickTrackEnabled = click;
        tr.looping = looped; tr.setPosition (at);
    }
    void timerCallback() override
    {
        auto& tr = s.edit->getTransport();
        const double pos = tr.getPosition().inSeconds();
        if (part == Session::extOpen && ! tr.isPlaying() && Time::getMillisecondCounter() - started > 600) { finish(); return; }      /* STOP: that was it */
        if (! tr.isPlaying() || s.edit->getCurrentPlaybackContext() != context)
        {
            drop();
            s.say ("Stopped: the sound of " + names() + " was not kept");
            s.stopExternalJob();                      /* (this is gone now) */
            return;
        }
        const double gone = jmax (0.0, pos - from), all = end - from;
        progress = all > 0 ? (float) jlimit (0.0, 1.0, gone / all) : 0.0f;
        if ((int) gone != shown)
        {
            shown = (int) gone;
            s.say ("RECORDING " + names() + ": " + clock (all > 0 ? jmin (gone, all) : gone) + (part == Session::extOpen ? String ("  -  STOP ends it, and it is kept") : " of " + clock (all) + "  -  STOP ends it, then nothing is kept")); s.sendChangeMessage();
        }
        if (part == Session::extOpen || pos < end) return;
        if (part == Session::extLoop) { if (pos > end + 0.35) finish(); return; }      /* the loop and not more (a little lies hidden behind the clip's right edge) */
        /* its last note rings out: a second of silence, or eight seconds at most */
        float loud = 0;
        for (auto& o : synths) loud = jmax (loud, o->lately.exchange (0));
        if (loud > 0.0008f) silentSince = -1; else if (silentSince < 0) silentSince = pos;
        if (pos > end + 8.0 || (silentSince >= 0 && pos > silentSince + 1.0)) finish();
    }
    void finish()
    {
        stopTimer();
        done = true;
        for (auto& o : synths) { o->ins->d4wnSetTap (nullptr); o->w.reset(); }
        giveBack();
        StringArray kept, silent; bool lost = false;
        {
            const OneUndoStep one (*s.edit, "The sound of an external synth");
            for (auto& o : synths)
            {
                auto* t = dynamic_cast<te::AudioTrack*> (te::findTrackForID (*s.edit, o->track));
                if (o->top < 0.0003f || t == nullptr) { o->file.deleteFile(); silent.add (o->name); continue; }
                lost = lost || o->lost;
                if (s.placeExternalSound (*t, o->file, from, part == Session::extLoop ? end - from : 0.0, part == Session::extSong)) kept.add (o->name);
            }
        }
        s.say (! silent.isEmpty() ? "Nothing came in from " + silent.joinIntoString (", ") + ". Is SOUND IN the right input, and is the synth turned up?"
             : lost ? "The computer was too slow for a moment: listen to the sound of " + kept.joinIntoString (", ") + " before you keep it"
                    : kept.joinIntoString (", ") + ": its sound is on a track of its own now, the synth is muted. LIVE in its panel brings it back");
        s.changed();
        auto next = silent.isEmpty() ? then : std::function<void()>();
        s.stopExternalJob();                          /* (this is gone now: only what is in `next` goes on) */
        if (next) MessageManager::callAsync (next);
    }
};

/* MEASURE: five notes go out, and how long until each one is heard */
struct Measurement : Session::ExternalJob, te::InsertPlugin::D4wnTap, private Timer
{
    Measurement (Session& x, te::AudioTrack& t) : s (x), rate (jmax (8000.0, x.engine.getDeviceManager().getSampleRate())), sound ((size_t) (rate * 0.6))
    {
        measures = true; track = t.itemID;
        ins = s.hardwareOf (t); keep = ins;
        s.edit->getTransport().ensureContextAllocated();
        ins->d4wnSetTap (this);
        since = Time::getMillisecondCounter();
        startTimer (20);
    }
    ~Measurement() override { stopTimer(); if (ins != nullptr) ins->d4wnSetTap (nullptr); if (down) key (false); }
    bool isOn (te::EditItemID id) const override { return id == track; }

    void noteOut (int64 sample) override { if (waiting.exchange (false)) { sent = sample; sound.assign (sound.size(), 0.0f); listening = true; } }
    void soundIn (const float* const* ch, int n, int num, int64 sample) override
    {
        for (int i = 0; i < num; ++i)
        {
            float v = 0;
            for (int c = 0; c < n; ++c) v = jmax (v, std::abs (ch[c][i]));
            if (! listening) { if (v > noise.load (std::memory_order_relaxed) && ! ready) noise = v; continue; }
            const int64 k = sample + i - sent;
            if (k >= (int64) sound.size()) { listening = false; ready = true; }
            else if (k >= 0) sound[(size_t) k] = v;
        }
    }

private:
    Session& s;
    te::Plugin::Ptr keep; te::InsertPlugin* ins = nullptr;
    const double rate;
    std::vector<float> sound;
    std::atomic<bool> waiting { false }, ready { false };
    bool listening = false; int64 sent = 0;              /* the audio thread's own */
    std::atomic<float> noise { 0 };
    std::vector<double> found;
    bool down = false; int note = 60, tries = 0, step = 0; uint32 since = 0;

    void key (bool on)
    {
        down = on;
        if (s.edit == nullptr) return;
        if (auto* t = dynamic_cast<te::AudioTrack*> (te::findTrackForID (*s.edit, track)))
            t->injectLiveMidiMessage (on ? MidiMessage::noteOn (1, note, (uint8) 115) : MidiMessage::noteOff (1, note), {});
    }
    void timerCallback() override
    {
        const auto now = Time::getMillisecondCounter();
        const int ms = (int) (now - since);
        switch (step)
        {
            case 0:                                      /* what the cable hums on its own */
                if (ms < 40) noise = 0;
                if (ms < 500) return;
                step = 1; break;
            case 1:
                ready = false; waiting = true; key (true); ++tries; since = now; step = 2;
                progress = (float) tries / 6.0f; s.sendChangeMessage();
                break;
            case 2:
                if (ms > 180 && down) key (false);
                if (ready) { listen(); since = now; step = 3; }
                else if (ms > 2500) end ("The audio is not running: SETUP > AUDIO");
                break;
            case 3:
                if (ms < 350) return;
                if (tries == 2 && found.empty()) note = 36;      /* a drum machine: its kick */
                if (tries >= (found.empty() ? 4 : 6)) { result(); return; }
                since = now; step = 1; break;
            default: break;
        }
    }
    void listen()
    {
        float top = 0;
        for (auto v : sound) top = jmax (top, v);
        const float hum = noise.load();
        if (top < jmax (0.002f, hum * 3.0f)) return;            /* nothing that was not there before */
        const float edge = jmax (top * 0.1f, hum * 1.5f);
        for (size_t i = 0; i < sound.size(); ++i) if (sound[i] >= edge) { found.push_back ((double) i); return; }
    }
    void result()
    {
        if (found.size() < 3) { end ("MEASURE: nothing came back. Is the MIDI cable in, is SOUND IN the right input, is the synth turned up?"); return; }
        std::sort (found.begin(), found.end());
        const double mid = found[found.size() / 2], spread = (found.back() - found.front()) / rate * 1000.0;
        auto* dev = s.engine.getDeviceManager().deviceManager.getCurrentAudioDevice();
        const double ms = (mid - (dev != nullptr ? dev->getInputLatencyInSamples() : 0)) / rate * 1000.0;
        auto* t = dynamic_cast<te::AudioTrack*> (te::findTrackForID (*s.edit, track));
        if (t == nullptr) { end ({}); return; }
        if (ms > 200.0) { end ("MEASURE: " + String (roundToInt (ms)) + " ms is too long for a synth. Choose a sound that starts at once and try again"); return; }
        const auto name = t->getName();
        s.setExternalMs (*t, ms);
        end (name + " answers after " + String (ms, 1) + " ms: D4WN makes up for it now" + (spread > 8.0 ? ". It was not the same every time (" + String (spread, 0) + " ms apart): a short, hard sound measures better" : String()));
    }
    void end (const String& text)
    {
        stopTimer();
        if (down) key (false);
        ins->d4wnSetTap (nullptr); ins = nullptr;
        if (text.isNotEmpty()) s.say (text);
        s.changed();
        s.stopExternalJob();                             /* (this is gone now) */
    }
};
} // namespace

void Session::stopExternalJob()
{
    /* it may be the one that asks: it goes when its own call is over */
    if (auto j = std::shared_ptr<ExternalJob> (externalJob.release())) MessageManager::callAsync ([j] {});
}

double Session::lastNoteOf (te::AudioTrack& t)
{
    double end = 0;
    for (auto* c : t.getClips()) if (auto* m = dynamic_cast<te::MidiClip*> (c); m != nullptr && ! m->isMuted() && m->getSequence().getNumNotes() > 0) end = jmax (end, m->getPosition().getEnd().inSeconds());
    return end;
}

void Session::recordExternals (const Array<te::AudioTrack*>& which, std::function<void()> then, ExternalPart part)
{
    if (auto& tr = edit->getTransport(); part == extAuto)
    {
        double last = 0; for (auto* t : which) last = jmax (last, lastNoteOf (*t));
        part = last > 0 ? extSong : tr.looping.get() && tr.getLoopRange().getLength().inSeconds() > 0.05 ? extLoop : extOpen;
    }
    if (which.isEmpty()) return;
    if (externalJob != nullptr) { say ("One thing at a time: a synth is being recorded or measured"); return; }
    if (exporting()) { say ("An export is running: wait for it, or stop it in FILE"); return; }
    for (auto* t : which)
    {
        if (! externalIsThere (*t)) { say (t->getName() + " is not there: choose its MIDI port in its panel"); return; }
        if (! externalHears (*t)) { say (t->getName() + " has no sound input: choose SOUND IN in its panel, then its sound can be recorded"); return; }
    }
    if (engine.getDeviceManager().deviceManager.getCurrentAudioDevice() == nullptr) { say ("No sound card is running: SETUP > AUDIO"); return; }
    if (edit->getTransport().isPlaying() || edit->getTransport().isRecording()) stopPlay();
    auto take = std::make_unique<SoundTake> (*this, which, std::move (then), part);
    if (take->failed) { say ("The recording could not be written: is the disk full, or the song's folder read-only?"); return; }
    externalJob = std::move (take);
    changed();
}

void Session::measureExternal (te::AudioTrack& t)
{
    if (externalJob != nullptr) { if (externalJob->measures) stopExternalJob(); return; }
    if (! externalIsThere (t)) { say ("MEASURE sends a note: choose the MIDI port first"); return; }
    if (! externalHears (t)) { say ("MEASURE listens to the synth: choose SOUND IN first"); return; }
    if (engine.getDeviceManager().deviceManager.getCurrentAudioDevice() == nullptr) { say ("No sound card is running: SETUP > AUDIO"); return; }
    if (edit->getTransport().isPlaying() || edit->getTransport().isRecording()) stopPlay();
    say ("MEASURE: six notes go out. A short, hard sound on the synth works best");
    externalJob = std::make_unique<Measurement> (*this, t);
    changed();
}

/* the file onto its own track: a copy of the channel (fader, sends, effects, group), without the synth. Recorded again: the new
   sound takes the old one's place, and only there: a part recorded elsewhere in the song stays (it used to go, and every loop needed a
   track of its own). The channel stays as you mixed it */
bool Session::placeExternalSound (te::AudioTrack& t, const File& f, double from, double length, bool whole)
{
    double len = te::AudioFile (engine, f).getLength(); if (length > 0.0) len = jmin (len, length);
    if (len <= 0.0) { f.deleteFile(); return false; }
    auto* nt = externalSound (t);
    if (nt == nullptr)
    {
        auto copy = edit->copyTrack (&t, after (t));
        nt = dynamic_cast<te::AudioTrack*> (copy.get());
        if (nt == nullptr) return false;
        for (int i = nt->pluginList.size(); --i >= 0;)
            if (te::Plugin::Ptr p = nt->pluginList[i]; p->isSynth() || dynamic_cast<NoteFxPlugin*> (p.get()) != nullptr || dynamic_cast<ChordModePlugin*> (p.get()) != nullptr) p->deleteFromParent();
        for (int i = nt->state.getNumProperties(); --i >= 0;)
            if (const auto n = nt->state.getPropertyName (i); n.toString().startsWith ("d4wn") && n.toString() != "d4wnVca") nt->state.removeProperty (n, &edit->getUndoManager());
        for (auto* c : Array<te::Clip*> (nt->getClips())) c->removeFromParent();      /* (the notes are the synth's) */
        nt->state.setProperty (soundOfID, t.itemID.toString(), &edit->getUndoManager());
        nt->setName (t.getName() + " SOUND");
    }
    const te::TimeRange here (te::TimePosition::fromSeconds (from), te::TimeDuration::fromSeconds (len));
    const Array<te::Clip*> clips (nt->getClips());
    for (auto* c : clips) if (whole) c->removeFromParent(); else if (c->getPosition().time.overlaps (here)) te::deleteRegionOfClip (*c, here);
    auto c = nt->insertWaveClip (t.getName(), f, { here, te::TimeDuration() }, false);
    if (c == nullptr) return false;
    muteWithUndo (*nt, false);
    muteWithUndo (t, true);
    changed();
    return true;
}
