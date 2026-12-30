/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* Self-test `crackle`: a song plays while somebody clicks around in D4WN - another track, MIX, the synth in a track's header, a panel
 * opened and closed. Two things are listened for: a jump in the sound itself (the song asks for audio block by block, tones without
 * any highs run through every track, so a jump is easy to hear), and the sound card being kept waiting (a thread of its own asks for
 * audio meanwhile, as a driver does). `plugins=/folder` puts the VST3s found there on tracks of their own. */
#pragma once
#include "Common.h"
#include "ui/Views.h"
#include "AudioInputs.h"
#include <thread>

struct CrackleTest
{
/* a tone that never jumps by itself: its phase only goes on when it is asked for sound */
struct Tone : te::Plugin
{
    using te::Plugin::Plugin;
    static inline const char* xmlTypeName = "d4wnToneTest";
    static inline std::atomic<int> starts { 0 }, slow { 0 };      /* slow: so many blocks that take far too long */
    ~Tone() override { notifyListenersOfDeletion(); }
    te::Plugin::BusLayout getBusses() const override { return te::Plugin::BusLayout::singleStereoInOut(); }
    int getNumOutputChannelsGivenInputs (int n) override { return jmin (n, 2); }
    String getName() const override { return "Tone"; }
    String getPluginType() override { return xmlTypeName; }
    String getSelectableDescription() override { return "Tone"; }
    void initialise (const te::PluginInitialisationInfo&) override { ++starts; }
    void deinitialise() override {}
    bool isSynth() override { return true; }
    bool takesMidiInput() override { return true; }
    bool producesAudioWhenNoAudioInput() override { return true; }
    double phase = 0, hz = 110;
    void applyToBuffer (const te::PluginRenderContext& c) override
    {
        if (c.destBuffer == nullptr) return;
        if (slow > 0) { --slow; Thread::sleep (6); }
        for (int i = 0; i < c.bufferNumSamples; ++i) { const auto v = (float) (0.1 * std::sin (phase)); phase += MathConstants<double>::twoPi * hz / 48000.0; for (int k = 0; k < jmin (2, c.destBuffer->getNumChannels()); ++k) c.destBuffer->addSample (k, c.bufferStartSample + i, v); }
    }
};
/* an instrument that comes 5 ms late, as many do: the engine holds the other tracks back by as much, and those 5 ms must never get lost */
struct Late : Tone
{
    using Tone::Tone;
    static inline const char* xmlTypeName = "d4wnLateTest";
    ~Late() override { notifyListenersOfDeletion(); }
    String getName() const override { return "Late"; }
    String getPluginType() override { return xmlTypeName; }
    double getLatencySeconds() override { return 240.0 / 48000.0; }
};

/* an effect that needs to look ahead (a limiter, a mastering EQ): 10 ms late, and it says so */
struct LateFx : te::Plugin
{
    using te::Plugin::Plugin;
    static inline const char* xmlTypeName = "d4wnLateFxTest";
    ~LateFx() override { notifyListenersOfDeletion(); }
    te::Plugin::BusLayout getBusses() const override { return te::Plugin::BusLayout::singleStereoInOut(); }
    int getNumOutputChannelsGivenInputs (int n) override { return jmin (n, 2); }
    String getName() const override { return "LateFx"; }
    String getPluginType() override { return xmlTypeName; }
    String getSelectableDescription() override { return "LateFx"; }
    void initialise (const te::PluginInitialisationInfo&) override { for (auto& l : line) l.assign (480, 0.0f); at = 0; }
    void deinitialise() override {}
    double getLatencySeconds() override { return 480.0 / 48000.0; }
    std::vector<float> line[2]; int at = 0;
    void applyToBuffer (const te::PluginRenderContext& c) override
    {
        if (c.destBuffer == nullptr || line[0].empty()) return;
        for (int i = 0; i < c.bufferNumSamples; ++i, at = (at + 1) % 480)
            for (int k = 0; k < jmin (2, c.destBuffer->getNumChannels()); ++k) { auto* d = c.destBuffer->getWritePointer (k, c.bufferStartSample + i); std::swap (*d, line[k][(size_t) at]); }
    }
};

static int run (MainView& v, const StringArray& args)
{
    auto& se = v.session; auto& tv = v.track; int fails = 0;
    auto wait = [] (int ms) { MessageManager::getInstance()->runDispatchLoopUntil (ms); };
    auto ok = [&] (bool good, const String& what) { std::printf ("crackle: %s %s\n", good ? "ok  " : "FAIL", what.toRawUTF8()); std::fflush (stdout); if (! good) ++fails; };
    const double rate = 48000; const int block = 128;
    se.engine.getPluginManager().createBuiltInType<Tone>(); se.engine.getPluginManager().createBuiltInType<Late>(); se.engine.getPluginManager().createBuiltInType<LateFx>();
    d4wn::inputs::pretendOpen = true;      /* (else every audio track opens the sound card again) */
    se.edit->getTransport().stop (false, true);
    auto& io = se.engine.getDeviceManager().getHostedAudioDeviceInterface();
    te::HostedAudioDeviceInterface::Parameters hp; hp.sampleRate = rate; hp.blockSize = block; hp.inputChannels = 0; hp.useMidiDevices = true;
    io.initialise (hp); io.prepareToPlay (rate, block); wait (300);
    auto& dm = se.engine.getDeviceManager();
    std::printf ("crackle: %d outputs, %.0f Hz, %d\n", dm.getNumWaveOutDevices(), dm.getSampleRate(), dm.getBlockSize());
    if (auto* w = dm.getWaveOutDevice (0)) { w->setEnabled (true); dm.setDefaultWaveOutDevice (w->getDeviceID()); std::printf ("crackle: %s\n", w->getName().toRawUTF8()); }
    se.edit->getTransport().freePlaybackContext(); wait (100); se.edit->getTransport().ensureContextAllocated(); wait (100);

    /* three tracks with a tone, the third one late, and what lies in the folder */
    Array<te::AudioTrack*> tones;
    for (double hz : { 110.0, 82.4, 61.7 })
    {
        auto* t = se.addTrack (nullptr); if (t == nullptr) { ok (false, "a track"); return fails; }
        auto p = se.edit->getPluginCache().createNewPlugin (tones.size() == 2 ? Late::xmlTypeName : Tone::xmlTypeName, {}); dynamic_cast<Tone*> (p.get())->hz = hz;
        if (auto* own = instrumentOf (*t)) own->deleteFromParent();
        t->pluginList.insertPlugin (p, 0, nullptr); t->setName ("TONE " + String (tones.size() + 1)); tones.add (t);
    }
    for (auto* t : se.tracks()) if (! tones.contains (t)) t->setMute (true);
    for (auto& a : args) if (a.startsWith ("plugins=")) for (auto& f : File (a.substring (8)).findChildFiles (File::findFilesAndDirectories, false, "*.vst3")) { se.usePluginFiles ({ f }, nullptr); wait (4000); }
    Array<te::AudioTrack*> guests; for (auto* t : se.tracks()) if (auto* p = instrumentOf (*t)) if (dynamic_cast<te::ExternalPlugin*> (p) != nullptr) { guests.add (t); t->setMute (true); std::printf ("crackle: guest %s\n", p->getName().toRawUTF8()); }
    v.setView (1); se.selectTrack (tones[0]); tv.setLower (TrackView::mixT); wait (600);
    auto& tr = se.edit->getTransport(); tr.ensureContextAllocated(); wait (200);

    AudioBuffer<float> b (2, block); MidiBuffer m; IIRFilter h[4];
    for (auto& q : h) q.setCoefficients (IIRCoefficients::makeHighPass (rate, 5000.0, 0.7));
    float edge = 0, peak = 0; int silent = 0, longest = 0;
    /* the sound card: a thread of its own, as in life (the engine waits for it when it fades) */
    std::atomic<bool> hear { false }, run1 { true }; CriticalSection sums;
    auto ask = [&] (int blocks)
    {
        const ScopedLock sl (sums);
        for (int k = 0; k < blocks; ++k)
        {
            b.clear(); io.processBlock (b, m);
            for (int i = 0; i < block; ++i)
            {
                float x = b.getSample (0, i); peak = jmax (peak, std::abs (x)); silent = x == 0.0f ? silent + 1 : 0; longest = jmax (longest, silent);
                for (auto& q : h) x = q.processSingleSampleRaw (x);
                edge = jmax (edge, std::abs (x));
            }
        }
    };
    tr.play (false); wait (100); for (int k = 0; k < 60; ++k) { ask (12); wait (2); }
    std::thread ear ([&] { double next = Time::getMillisecondCounterHiRes(); while (run1) { if (hear) ask (1); next = jmax (next + 1000.0 * block / rate, Time::getMillisecondCounterHiRes() - 10.0); while (Time::getMillisecondCounterHiRes() < next) Thread::sleep (1); } });
    hear = true; wait (200);

    struct Deed { String name; std::function<void()> go; };
    std::vector<Deed> deeds {
        { "nothing", [] {} },
        { "a computer that is busy for a moment", [] { Tone::slow = 60; } },
        { "another track", [&] { se.selectTrack (tones[1]); } },
        { "and back", [&] { se.selectTrack (tones[0]); } },
        { "the late one", [&] { se.selectTrack (tones[2]); } },
        { "back again", [&] { se.selectTrack (tones[0]); } },
        { "an effect put in while it plays", [&] { if (auto p = se.edit->getPluginCache().createNewPlugin (te::LowPassPlugin::xmlTypeName, {})) { p->setEnabled (false); tones[1]->pluginList.insertPlugin (p, 1, nullptr); } } },
        { "and taken out", [&] { for (auto* p : tones[1]->pluginList) if (dynamic_cast<te::LowPassPlugin*> (p) != nullptr) { p->deleteFromParent(); break; } } },
        { "NOTES", [&] { tv.setLower (tv.notesNow()); } },
        { "MIX", [&] { tv.setLower (TrackView::mixT); } },
        { "4AM / K1T by its small synth", [&] { for (auto* t : se.tracks()) if (! tones.contains (t) && ! guests.contains (t) && soundOf (*t) != nullptr) { tv.pressSound (*t); break; } } },
        { "MIX again", [&] { tv.setLower (TrackView::mixT); } },
        { "BEAT", [&] { v.setView (0); } }, { "LIVE", [&] { v.setView (4); } }, { "the MIX room", [&] { v.setView (2); } }, { "TRACK", [&] { v.setView (1); } } };
    /* what one does while the song runs: windows, new tracks, effects, the channel */
    const auto shape = v.getBounds(); te::AudioTrack* made = nullptr;
    auto fx = [&] (te::AudioTrack& t, const char* type) { if (auto p = se.edit->getPluginCache().createNewPlugin (type, {})) t.pluginList.insertPlugin (p, 1, nullptr); };
    auto out = [&] (te::AudioTrack& t, auto* kind) { using K = std::remove_pointer_t<decltype (kind)>; for (auto* p : t.pluginList) if (dynamic_cast<K*> (p) != nullptr) { p->deleteFromParent(); break; } };
    for (auto& d : std::vector<Deed> {
        { "the CONTROL ROOM", [&] { tv.showSide (true); } }, { "another track in it", [&] { se.selectTrack (tones[1]); } }, { "the INSTRUMENTS", [&] { tv.showSide (false); } },
        { "the INSPECTOR closed", [&] { v.showInspector (false); } }, { "and open", [&] { v.showInspector (true); } },
        { "the window small", [&] { v.setSize (1000, 640); } }, { "the window big", [&] { v.setSize (1900, 1080); } }, { "the window as before", [&] { v.setBounds (shape); } },
        { "minimised", [&] { v.setVisible (false); } }, { "back on the screen", [&] { v.setVisible (true); } },
        { "PRO or BEGINNER", [&] { v.top.mode.onClick(); } }, { "and back to it", [&] { v.top.mode.onClick(); } },
        { "a new instrument track", [&] { made = se.addTrack (nullptr); } }, { "its synth opens", [&] { if (made != nullptr) tv.pressSound (*made); } }, { "it is deleted", [&] { se.deleteTrack (made); } },
        { "a new drum rack (nothing in it yet)", [&] { made = se.newDrumRack(); if (made != nullptr) for (int k = made->getClips().size(); --k >= 0;) made->getClips()[k]->removeFromParent(); } }, { "it goes again", [&] { se.deleteTrack (made); } },
        { "a new audio track", [&] { made = se.addAudioTrack(); } }, { "and away", [&] { se.deleteTrack (made); } }, { "a second audio track", [&] { made = se.addAudioTrack(); } }, { "away too", [&] { se.deleteTrack (made); } }, { "UNDO", [&] { se.stepBack(); } }, { "REDO", [&] { se.stepBack (true); } },
        { "a REVERB on a track", [&] { fx (*tones[1], te::ReverbPlugin::xmlTypeName); } }, { "the REVERB taken out", [&] { out (*tones[1], (te::ReverbPlugin*) nullptr); } },
        { "a send to the REVERB channel", [&] { se.setSendLevel (*tones[0], 0, 0.3f); } }, { "a second track to the REVERB", [&] { se.setSendLevel (*tones[1], 0, 0.2f); } }, { "a send to the DELAY", [&] { se.setSendLevel (*tones[1], 1, 0.3f); } },
        { "its echo 1", [] {} }, { "its echo 2", [] {} }, { "its echo 3", [] {} }, { "its echoes", [&] { wait (2500); } }, { "another track, with sends open", [&] { se.selectTrack (tones[0]); } }, { "that echo", [] {} }, { "BEAT with them", [&] { v.setView (0); } }, { "TRACK with them", [&] { v.setView (1); } },
        { "the sends closed", [&] { se.setSendLevel (*tones[0], 0, 0.0f); se.setSendLevel (*tones[1], 0, 0.0f); se.setSendLevel (*tones[1], 1, 0.0f); } }, { "their tails", [&] { wait (2500); } },
        { "an effect that looks ahead", [&] { fx (*tones[1], LateFx::xmlTypeName); } }, { "another one, on another track", [&] { fx (*tones[0], LateFx::xmlTypeName); } },
        { "the first one out", [&] { out (*tones[1], (LateFx*) nullptr); } }, { "the second one out", [&] { out (*tones[0], (LateFx*) nullptr); } } }) deeds.push_back (d);
    for (int round = 0; round < 2; ++round)
        for (auto* t : guests)
        {
            deeds.push_back ({ instrumentOf (*t)->getName() + " by its small synth", [&, t] { tv.pressSound (*t); } });
            deeds.push_back ({ "MIX after " + instrumentOf (*t)->getName(), [&] { tv.setLower (TrackView::mixT); } });
        }
    if (guests.size() > 1) for (auto* t : guests) deeds.push_back ({ "straight to " + instrumentOf (*t)->getName(), [&, t] { tv.pressSound (*t); } });

    /* 1: the sound itself */
    for (auto& d : deeds)
    {
        { const ScopedLock sl (sums); edge = peak = 0; longest = 0; } const int was = Tone::starts;
        d.go(); wait (450);
        const ScopedLock sl (sums);
        const float dB = Decibels::gainToDecibels (edge / jmax (1.0e-6f, peak), -200.0f);
        ok (peak > 0.02f && dB < -56.0f && longest < 1500, d.name + ": hardest edge " + String (dB, 0) + " dB, peak " + String (peak, 3) + ", " + String (longest) + " samples of nothing, tones started again " + String (Tone::starts - was));
    }

    hear = false; run1 = false; ear.join();
    /* the guests themselves: a long note on each while its window opens and closes, beside the same without touching anything */
    for (auto* t : guests)
    {
        for (auto* o : se.tracks()) o->setMute (o != t);
        auto* other = guests[0] == t ? tones[0] : guests[0];
        auto hold = [&] (const String& what, std::function<void()> go)
        {
            t->injectLiveMidiMessage (MidiMessage::noteOn (1, 40, (uint8) 100), {}); for (int k = 0; k < 120; ++k) { ask (6); wait (1); }
            edge = peak = 0; longest = 0; silent = 0; go(); for (int k = 0; k < 60; ++k) { ask (6); wait (3); }
            std::printf ("crackle: %s holds a note, %s: highs %.4f, peak %.3f, %d samples of nothing\n", instrumentOf (*t)->getName().toRawUTF8(), what.toRawUTF8(), edge, peak, longest);
            t->injectLiveMidiMessage (MidiMessage::noteOff (1, 40), {}); for (int k = 0; k < 200; ++k) ask (6);
        };
        se.selectTrack (other); tv.setLower (TrackView::mixT); wait (300);
        for (int k = 0; k < 3; ++k) hold ("nothing", [] {});
        for (int k = 0; k < 2; ++k) { hold ("its small synth", [&] { tv.pressSound (*t); }); hold ("MIX", [&] { tv.setLower (TrackView::mixT); }); hold ("another track", [&] { se.selectTrack (other); }); }
    }
    for (auto* o : se.tracks()) o->setMute (! tones.contains (o));

    /* 2, in a real window: how long the picture stands still, and how long the sound card waits. This machine is no studio computer, so only a real stop counts */
    std::atomic<bool> on { true }; std::atomic<double> worst { 0 }; std::atomic<int> late { 0 };
    std::thread card ([&]
    {
        AudioBuffer<float> c (2, block); MidiBuffer mm; double next = Time::getMillisecondCounterHiRes(); const double step = 1000.0 * block / rate;
        while (on)
        {
            c.clear(); const double t0 = Time::getMillisecondCounterHiRes(); io.processBlock (c, mm); const double t1 = Time::getMillisecondCounterHiRes();
            if (t1 - t0 > worst) worst = t1 - t0;
            if (t1 - t0 > step) ++late;
            next = jmax (next + step, t1 - 20.0); while (Time::getMillisecondCounterHiRes() < next) Thread::sleep (1);
        }
    });
    v.addToDesktop (0); v.setVisible (true); wait (600);
    wait (1500);
    for (auto& d : deeds)
    {
        worst = 0; late = 0; const double t0 = Time::getMillisecondCounterHiRes(); d.go(); const double took = Time::getMillisecondCounterHiRes() - t0;
        double still = 0; for (int k = 0; k < 160; ++k) { const double a = Time::getMillisecondCounterHiRes(); wait (4); still = jmax (still, Time::getMillisecondCounterHiRes() - a - 4.0); }
        std::printf ("crackle: card, %s: longest block %.1f ms, late %d, the click itself took %.0f ms, the picture stood still for %.0f ms after it\n", d.name.toRawUTF8(), worst.load(), late.load(), took, still);
    }
    on = false; card.join(); tr.stop (false, true); v.removeFromDesktop();
    std::printf ("crackle: %s\n", fails == 0 ? "all good" : "FAILED"); return fails;
}

/* how long one picture of TRACK takes in a full song (`--shot x.png 1 1580 900 x zoomcost`): at rest, and with the zoom changing from picture to picture */
static int zoomCost (MainView& v)
{
    auto& se = v.session; auto& a = v.track.arrangement(); auto wait = [] (int ms) { MessageManager::getInstance()->runDispatchLoopUntil (ms); };
    const double beat = se.edit->tempoSequence.toTime (te::BeatPosition::fromBeats (1)).inSeconds();
    auto range = [&] (double from, double to) { return te::TimeRange (te::TimePosition::fromSeconds (from * beat), te::TimePosition::fromSeconds (to * beat)); };
    AudioBuffer<float> noise (1, 48000 * 16); Random rnd (3); for (int i = 0; i < noise.getNumSamples(); ++i) noise.setSample (0, i, (rnd.nextFloat() - 0.5f) * (1.0f - (float) (i % 24000) / 24000.0f));
    const File wav = File::getCurrentWorkingDirectory().getChildFile ("zoomcost.wav"); wav.deleteFile();
    { WavAudioFormat w; std::unique_ptr<AudioFormatWriter> out (w.createWriterFor (new FileOutputStream (wav), 48000, 1, 16, {}, 0)); if (out != nullptr) out->writeFromAudioSampleBuffer (noise, 0, noise.getNumSamples()); }
    for (int t = 0; t < 16; ++t)
    {
        auto* tk = t % 4 == 3 ? se.addAudioTrack() : se.addTrack (nullptr); if (tk == nullptr) return 1;
        for (int c = 0; c < 24; ++c)
        {
            if (t % 4 == 3) { tk->insertWaveClip ("noise", wav, { range (c * 16, c * 16 + 16), te::TimeDuration() }, false); continue; }
            if (auto mc = tk->insertMIDIClip ("notes", range (c * 16, c * 16 + 16), nullptr))
                for (int i = 0; i < 64; ++i) mc->getSequence().addNote (48 + (i * 7 + t) % 24, te::BeatPosition::fromBeats (i * 0.25), te::BeatDuration::fromBeats (0.2), 100, 0, nullptr);
        }
    }
    v.setView (1); a.scrollY = 0; a.scrollBeats = 0; wait (200); a.createComponentSnapshot (a.getLocalBounds()); wait (4000);      /* the waves are read */
    auto cost = [&] (const char* what, bool zoom, Rectangle<int> part)
    {
        std::vector<double> ms; const double mid = 192;
        for (int i = 0; i < 80; ++i)
        {
            const float px = zoom ? 2.5f * std::exp ((float) i * 0.05f) : 12.0f; a.pxPerBeat = px; a.scrollBeats = jmax (0.0, mid - a.getWidth() * 0.4 / px); a.syncBars();
            const double t0 = Time::getMillisecondCounterHiRes(); a.createComponentSnapshot (part, true, 1.0f); ms.push_back (Time::getMillisecondCounterHiRes() - t0);
        }
        std::sort (ms.begin(), ms.end()); std::printf ("zoomcost: %s: %.1f ms in the middle, %.1f ms at worst\n", what, ms[40], ms.back()); return ms[40];
    };
    const auto all = a.getLocalBounds(), song = all.withTrimmedLeft (a.headerW - 2);
    cost ("at rest", false, all); cost ("zooming, all of it", true, all); cost ("zooming, without the headers (as the playhead does it)", true, song); cost ("only the ruler", true, song.withHeight (a.timeH()));
    std::printf ("zoomcost: %d x %d\n", a.getWidth(), a.getHeight());
    /* in a real window: a quick flick on the playhead, let go at once. The zoom runs out softly by itself, the playhead stands still, the song stays where it was */
    int fails = 0; v.addToDesktop (0); v.setVisible (true); wait (600);
    auto ok = [&] (bool good, const String& w) { std::printf ("zoomcost: %s %s\n", good ? "ok  " : "FAIL", w.toRawUTF8()); if (! good) ++fails; };
    auto ev = [&] (Point<float> p, Point<float> from) { return MouseEvent (Desktop::getInstance().getMainMouseSource(), p, ModifierKeys::leftButtonModifier, 0, 0, 0, 0, 0, &a, &a, Time::getCurrentTime(), from, Time::getCurrentTime(), 1, true); };
    for (float dir : { 1.0f, -1.0f })
    {
        a.pxPerBeat = 30; a.scrollBeats = 90; a.syncBars(); se.edit->getTransport().setPosition (se.edit->tempoSequence.toTime (te::BeatPosition::fromBeats (100))); wait (100);
        const Point<float> g (a.headPlace(), (float) a.barW() + 6.0f), to = g.translated (0, 80 * dir); const double b0 = se.beatsNow();
        a.mouseDown (ev (g, g)); a.mouseDrag (ev (to, g)); a.mouseUp (ev (to, g));
        float last = a.pxPerBeat, step = 1, off = 0; int n = 0; const float first = last;
        for (int i = 0; i < 60; ++i) { wait (8); const float w = a.pxPerBeat; if (w != last) ++n; step = jmax (step, w / last, last / w); off = jmax (off, std::abs (a.headPlace() - g.x)); last = w; }
        const float want = 30.0f * std::exp (0.96f * dir);
        ok (std::abs (last / want - 1.0f) < 0.01f && std::abs (first / want - 1.0f) > 0.2f && n >= 4 && off <= 1.0f && std::abs (se.beatsNow() - b0) < 0.001, "a flick " + String (dir > 0 ? "down" : "up") + " runs out by itself: " + String (first, 1) + " to " + String (last, 1) + " px in " + String (n) + " pictures, the biggest step " + String (step, 2) + ", the playhead off by " + String (off, 2));
    }
    v.removeFromDesktop(); return fails;
}

/* somebody else's plugins in the zone (`--shot x.png 1 1580 900 x zoneplugins plugins=/folder`): what size and scale they get there, at several
   heights and window sizes, and that they are seen and lie inside. A plugin with a fixed panel of 1450 x 864 is the hard case */
static int zonePlugins (MainView& v, const StringArray& args)
{
    int fails = 0; auto& se = v.session; auto& tv = v.track;
    auto wait = [] (int ms) { MessageManager::getInstance()->runDispatchLoopUntil (ms); };
    auto ok = [&] (bool good, const String& w) { std::printf ("zoneplugins: %s %s\n", good ? "ok  " : "FAIL", w.toRawUTF8()); if (! good) ++fails; };
    v.addToDesktop (0); v.setVisible (true); v.setView (1); wait (400);      /* a real window: only there a plugin has one of its own */
    for (auto& a : args) if (a.startsWith ("plugins=")) for (auto& f : File (a.substring (8)).findChildFiles (File::findFilesAndDirectories, false, "*.vst3")) { se.usePluginFiles ({ f }, nullptr); wait (4000); }
    int n = 0;
    for (auto* t : se.tracks())
        if (auto* p = dynamic_cast<te::ExternalPlugin*> (instrumentOf (*t)))
            for (auto [w, h] : { std::pair { 1580, 900 }, { 2400, 1400 }, { 1200, 700 }, { 1580, 900 } })
            {
                v.setSize (w, h); wait (200); tv.setLower (TrackView::mixT); tv.docked.clear(); se.selectTrack (t); wait (100);
                openPluginWindow (*p); wait (900);
                auto* e = tv.docked.editor.get();
                const String at = p->getName() + " at " + String (w) + " x " + String (h) + ": ";
                if (e == nullptr) { ok (false, at + "no panel in the zone"); continue; }
                const float s = tv.docked.fit.given; const bool inside = tv.docked.getScreenBounds().contains (e->getScreenBounds());
                ok (e->isVisible() == inside && inside != tv.docked.popBtn.isVisible(), at + String (e->getWidth()) + " x " + String (e->getHeight()) + ", scale " + String (s, 4) + ", zone " + String (tv.docked.getHeight()) + (inside ? "" : ": it does not fit, OWN WINDOW is offered"));
                ok (s * 8.0f == std::round (s * 8.0f) || Session::isSwtdPlugin (*p), at + "an exact scale");
                PNGImageFormat png; File f = File::getCurrentWorkingDirectory().getChildFile ("zoneplugins-" + String (++n) + ".png"); f.deleteFile(); if (auto os = f.createOutputStream()) png.writeImageToStream (v.createComponentSnapshot (v.getLocalBounds()), *os);
            }
    ok (n > 0, "a plugin was there");
    v.removeFromDesktop(); return fails;
}
};
