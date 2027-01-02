/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* self-test `phoneglide`: a finger on the phone turns knobs and faders while a note sounds, over the real line, with a good Wi-Fi and with a busy
   one. It is listened for scratches: every sweep beside the same sweep without any steps. `plugins=/folder` takes the VST3s there as well */
#pragma once
#include "TestPhone.h"
#include "TestCrackle.h"

struct PhoneGlideTest
{
    MainView& v; Session& se = v.session; int fails = 0; StringArray args;
    bool ok (bool good, const String& what) { std::printf ("phoneglide: %s %s\n", good ? "ok  " : "FAIL", what.toRawUTF8()); std::fflush (stdout); if (! good) ++fails; return good; }
    static void wait (int ms) { MessageManager::getInstance()->runDispatchLoopUntil (ms); }
    static constexpr double rate = 48000; static constexpr int block = 256;
    std::vector<float> heard; CriticalSection lock; std::atomic<bool> hear { false };

    /* a synth that takes every value as it comes, once per block: many do. Here the steps of a finger can be heard */
    struct Rough : CrackleTest::Tone
    {
        static inline const char* xmlTypeName = "d4wnRoughTest"; te::AutomatableParameter::Ptr gain; CachedValue<float> g;
        Rough (te::PluginCreationInfo i) : Tone (i) { gain = addParam ("gain", "Cutoff", { 0.0f, 1.0f }); g.referTo (state, "gain", getUndoManager(), 0.5f); gain->attachToCurrentValue (g); hz = 220; }
        ~Rough() override { notifyListenersOfDeletion(); gain->detachFromCurrentValue(); }
        String getName() const override { return "Rough"; } String getPluginType() override { return xmlTypeName; }
        void applyToBuffer (const te::PluginRenderContext& c) override { Tone::applyToBuffer (c); if (c.destBuffer != nullptr) c.destBuffer->applyGain (c.bufferStartSample, c.bufferNumSamples, gain->getCurrentValue()); }
    };

    /* how far the hardest short burst of highs stands out of the highs around it, and how loud it is against the whole (dB) */
    struct Ears { float burst = -200, level = -200; };
    Ears listen (bool pure)
    {
        if (pure)      /* a sine at 220 Hz: whatever is over it was made by the steps. Burst: how loud that is */
        {
            std::vector<float> x; { const ScopedLock l (lock); x.swap (heard); } IIRFilter h[3]; for (auto& q : h) q.setCoefficients (IIRCoefficients::makeHighPass (rate, 1000.0, 0.7)); float peak = 1.0e-6f, top = 0; int k = 0; double sum = 0, all = 0;
            for (size_t i = 0; i < x.size(); ++i) { float y = x[i]; peak = jmax (peak, std::abs (y)); for (auto& q : h) y = q.processSingleSampleRaw (y); if (i < 4800) continue; sum += y * y; all += y * y; if (++k == 240) { top = jmax (top, (float) std::sqrt (sum / 240)); sum = 0; k = 0; } }
            Ears r; r.level = Decibels::gainToDecibels (peak, -200.0f); r.burst = Decibels::gainToDecibels (top / peak, -200.0f); ignoreUnused (all); return r;
        }
        std::vector<float> x; { const ScopedLock l (lock); x.swap (heard); }
        IIRFilter h[3]; for (auto& q : h) q.setCoefficients (IIRCoefficients::makeHighPass (rate, 6000.0, 0.7));
        constexpr int n = 96; std::vector<float> e; float peak = 1.0e-6f; double sum = 0; int k = 0;
        for (float s : x) { peak = jmax (peak, std::abs (s)); for (auto& q : h) s = q.processSingleSampleRaw (s); sum += s * s; if (++k == n) { e.push_back ((float) std::sqrt (sum / n)); sum = 0; k = 0; } }
        Ears r; for (size_t i = 24; i + 24 < e.size(); ++i)
        {
            std::vector<float> m (e.begin() + (long) i - 12, e.begin() + (long) i + 13); std::nth_element (m.begin(), m.begin() + 12, m.end());
            const float level = Decibels::gainToDecibels (e[i] / peak, -200.0f); if (level < -84.0f) continue;      /* (nobody hears that) */
            const float burst = Decibels::gainToDecibels (e[i] / jmax (1.0e-7f, m[12]), -200.0f); if (burst > r.burst) { r.burst = burst; r.level = level; }
        }
        return r;
    }

    int run()
    {
        auto& f = Session::controllerSettings(); const bool wasOn = f.getBoolValue ("phone", false); const auto wasKey = f.getValue ("phoneKey");
        auto& pm = se.engine.getPluginManager(); pm.createBuiltInType<CrackleTest::Tone>(); pm.createBuiltInType<Rough>(); d4wn::inputs::pretendOpen = true;
        se.newSong(); wait (300); se.setupSong (Session::beats | Session::synths, Session::Mode::pro); v.applyMode(); v.setView (1); wait (300); se.edit->getTransport().stop (false, true);
        auto& dm = se.engine.getDeviceManager(); auto& io = dm.getHostedAudioDeviceInterface();
        te::HostedAudioDeviceInterface::Parameters hp; hp.sampleRate = rate; hp.blockSize = block; hp.inputChannels = 0; hp.useMidiDevices = true; io.initialise (hp); io.prepareToPlay (rate, block); wait (300);
        if (auto* w = dm.getWaveOutDevice (0)) { w->setEnabled (true); dm.setDefaultWaveOutDevice (w->getDeviceID()); }
        auto& tr = se.edit->getTransport(); tr.freePlaybackContext(); wait (100); tr.ensureContextAllocated(); wait (100);

        auto* tone = se.addTrack (nullptr); tone->setName ("TONE"); { auto p = se.edit->getPluginCache().createNewPlugin (CrackleTest::Tone::xmlTypeName, {}); dynamic_cast<CrackleTest::Tone*> (p.get())->hz = 220; if (auto* own = instrumentOf (*tone)) own->deleteFromParent(); tone->pluginList.insertPlugin (p, 0, nullptr); }
        auto* four = se.addTrack (nullptr); four->setName ("4AM"); wait (300); Array<te::AudioTrack*> synths { four };
        for (auto& a : args) if (a.startsWith ("plugins=")) for (auto& file : File (a.substring (8)).findChildFiles (File::findFilesAndDirectories, false, "*.vst3")) { const int had = se.tracks().size(); se.usePluginFiles ({ file }, nullptr); wait (4000); if (se.tracks().size() > had) synths.add (se.tracks().getLast()); }

        std::atomic<bool> on { true };
        std::thread card ([&] { AudioBuffer<float> b (2, block); MidiBuffer m; double next = Time::getMillisecondCounterHiRes(); while (on) { b.clear(); io.processBlock (b, m); if (hear) { const ScopedLock l (lock); for (int i = 0; i < block; ++i) heard.push_back (b.getSample (0, i)); }
            next = jmax (next + 1000.0 * block / rate, Time::getMillisecondCounterHiRes() - 15.0); while (Time::getMillisecondCounterHiRes() < next) Thread::sleep (1); } });

        auto& link = *v.phone(); link.setOn (false); ok (link.setOn (true), "the line is open"); PhoneTest::Browser phone; ok (phone.open (link.port(), link.key()), "a phone is there"); wait (200);
        auto only = [&] (te::AudioTrack* t) { for (auto* o : se.tracks()) o->setMute (o != t); se.selectTrack (t); se.changed(); wait (300); };
        /* there and back in 0.9 s. how: 0 without steps, 1 a good Wi-Fi, 2 a page that sends seldom, 3 a busy Wi-Fi */
        auto path = [] (double ms) { const double x = jlimit (0.0, 1.0, ms / 900.0); return (float) (0.08 + 0.84 * (x < 0.5 ? 2 * x : 2 - 2 * x)); };
        struct Thing { bool pure; String name, what; std::function<void (float)> still; std::function<void()> before, after; };
        auto sweep = [&] (const Thing& t, int how)
        {
            if (t.before) t.before(); wait (250); { const ScopedLock l (lock); heard.clear(); } hear = true; const double t0 = Time::getMillisecondCounterHiRes();
            if (how == 0) { while (Time::getMillisecondCounterHiRes() - t0 < 950) { t.still (path (Time::getMillisecondCounterHiRes() - t0)); wait (1); } }
            else
            {
                std::atomic<bool> done { false }; std::thread finger ([&] { Random r (5); for (double at = 0; at < 960;) { phone.send (t.what.replace ("$", String (path (at), 4))); const double gap = how == 1 ? 16.0 : how == 2 ? 35.0 : r.nextFloat() < 0.4f ? 60.0 + 70.0 * r.nextFloat() : 12.0; at += gap; while (Time::getMillisecondCounterHiRes() - t0 < at) Thread::sleep (1); } done = true; });
                while (! done) wait (5); finger.join(); wait (120);
            }
            hear = false; if (t.after) t.after(); return listen (t.pure);
        };
        static const char* ways[] = { "without steps", "Wi-Fi", "seldom", "busy Wi-Fi" };
        const bool table = args.contains ("phoneraw");
        auto judge = [&] (const Thing& t)
        {
            const auto base = sweep (t, 0); String s = t.name + ": " + String (roundToInt (base.burst)) + " dB without steps"; bool good = true; const float most = t.pure ? jmax (-58.0f, base.burst + 4.0f) : jmax (12.0f, base.burst + 5.0f); if (t.pure && base.level < -50.0f) { good = false; s << " (nothing to hear)"; }
            for (int raw = table ? 1 : 0; raw >= 0; --raw) for (int how = 1; how < 4; ++how)
            {
                PhoneLink::rawForTest = raw != 0; auto e = sweep (t, how); for (int go = 0; go < 3 && raw == 0 && e.burst > most; ++go) e = sweep (t, how);      /* (once more: this machine has other things to do as well) */
                s << (how == 1 ? (raw ? ", as it came in " : ", gliding ") : "/") << String (roundToInt (e.burst)); if (raw == 0) good = good && e.burst <= most;
            }
            PhoneLink::rawForTest = false; ok (good, s);
        };
        ignoreUnused (ways);

        only (tone); tr.play (false); wait (300); const auto id = tone->itemID.toString();
        auto vol = [] (te::VolumeAndPanPlugin* p) { return [p] (float x) { p->volParam->setNormalisedParameter (x, sendNotification); }; };
        if (! args.contains ("synths")) {
        judge ({ true, "a track's fader", "{\"a\":\"vol\",\"t\":\"" + id + "\",\"v\":$}", vol (tone->getVolumePlugin()), {}, {} });
        tone->getVolumePlugin()->setVolumeDb (0.0f); judge ({ true, "PAN", "{\"a\":\"pan\",\"t\":\"" + id + "\",\"v\":$}", [&] (float x) { tone->getVolumePlugin()->panParam->setNormalisedParameter (x, sendNotification); }, {}, {} }); tone->getVolumePlugin()->setPan (0.0f);
        judge ({ true, "the MASTER", "{\"a\":\"master\",\"v\":$}", vol (se.edit->getMasterVolumePlugin().get()), {}, {} }); se.edit->getMasterVolumePlugin()->setVolumeDb (-3.0f); }
        if (auto* pf = se.perform(); pf != nullptr && ! args.contains ("synths"))
            for (int i : { 0, 3, 5, 7 })
            {
                auto still = [pf, i] (float x) { pf->uiX[i] = x; pf->uiY[i] = 0.3f + 0.4f * x; };
                judge ({ i < 5, "LIVE effect " + String (i + 1), "{\"a\":\"fx\",\"i\":" + String (i) + ",\"on\":1,\"x\":$,\"y\":0.5}", still, [pf, i, still] { still (0.08f); pf->until[i] = 0; pf->uiHeld[i] = true; }, [&phone, pf, i] { phone.send ("{\"a\":\"fx\",\"i\":" + String (i) + ",\"on\":0}"); wait (60); pf->uiHeld[i] = false; wait (500); } });
            }
        if (auto* rough = se.addTrack (nullptr))
        {
            { auto p = se.edit->getPluginCache().createNewPlugin (Rough::xmlTypeName, {}); if (auto* own = instrumentOf (*rough)) own->deleteFromParent(); rough->pluginList.insertPlugin (p, 0, nullptr); } wait (200); only (rough); link.knobPage = 0; const auto all = link.knobs();
            if (ok (! all.isEmpty() && all[0]->getParameterName() == "Cutoff", "a synth that smooths nothing itself"))
            {
                const Thing t { true, "", "{\"a\":\"knob\",\"i\":0,\"v\":$}", {}, [&] { all[0]->setNormalisedParameter (0.08f, sendNotification); }, {} }; float e[2][3];
                bool good = false;
                for (int go = 0; go < 3 && ! good; ++go)      /* (a build machine has other things to do as well) */
                {
                    for (int raw = 0; raw < 2; ++raw) for (int how = 1; how < 4; ++how) { PhoneLink::rawForTest = raw != 0; e[raw][how - 1] = sweep (t, how).burst; } PhoneLink::rawForTest = false;
                    good = e[0][0] < e[1][0] + 1.5f && e[0][1] < e[1][1] - 3.0f && e[0][2] < e[1][2] - 6.0f;
                }
                ok (good, "its knob from the phone: the steps are " + String (roundToInt (e[0][0])) + "/" + String (roundToInt (e[0][1])) + "/" + String (roundToInt (e[0][2])) + " dB loud, as they came in " + String (roundToInt (e[1][0])) + "/" + String (roundToInt (e[1][1])) + "/" + String (roundToInt (e[1][2])));
            }
            se.deleteTrack (rough); wait (200);
        }
        for (auto* t : synths)
        {
            if (t == four && args.contains ("synths")) continue;
            only (t); auto* inst = instrumentOf (*t); if (inst == nullptr) continue; link.knobPage = 0; const auto all = link.knobs();
            { StringArray n, cut; for (auto* p : Session::mainKnobs (inst)) n.add (p->getParameterName()); for (auto* p : all) if (const auto x = p->getParameterName().toLowerCase(); x.contains ("cut") || x.contains ("freq")) cut.add (p->getParameterName());
              std::printf ("phoneglide:      %s has %s (%s)\n", inst->getName().toRawUTF8(), n.joinIntoString (", ").toRawUTF8(), cut.joinIntoString (", ").substring (0, 200).toRawUTF8());
              bool has = false; for (auto& c : cut) has = has || (c.containsIgnoreCase ("cutoff") && ! c.containsIgnoreCase ("env")); ok (! has || n[0].containsIgnoreCase ("cutoff"), inst->getName() + ": the first knob is the cutoff (" + n[0] + ")"); }
            auto note = [&] (bool down) { for (int k : { 57, 64 }) t->injectLiveMidiMessage (down ? MidiMessage::noteOn (1, k, (uint8) 90) : MidiMessage::noteOff (1, k), {}); };
            for (int i = 0; i < jmin (8, all.size()); ++i)
            {
                auto* p = all[i]; if (p->isDiscrete()) continue; const float was = p->getCurrentNormalisedValue();
                judge ({ false, inst->getName() + ", " + p->getParameterName(), "{\"a\":\"knob\",\"i\":" + String (i) + ",\"v\":$}", [p] (float x) { p->setNormalisedParameter (x, sendNotification); }, [&, p] { p->setNormalisedParameter (0.08f, sendNotification); note (true); wait (500); }, [&, p, was] { note (false); p->setNormalisedParameter (was, sendNotification); wait (350); } });
            }
        }
        /* where it ends is where the finger was, and a hand in D4WN wins */
        if (auto* vp = tone->getVolumePlugin())
        {
            only (tone); auto say = [&] (float x) { phone.send ("{\"a\":\"vol\",\"t\":\"" + id + "\",\"v\":" + String (x, 4) + "}"); };
            say (0.3f); wait (20); say (0.62f); wait (400); ok (std::abs (vp->getSliderPos() - 0.62f) < 0.002f && ! link.gliding(), "the fader ends where the finger left it (" + String (vp->getSliderPos(), 3) + ")");
            say (0.2f); wait (110); say (0.9f); wait (30); vp->volParam->setNormalisedParameter (0.5f, sendNotification); wait (300); ok (std::abs (vp->getSliderPos() - 0.5f) < 0.002f, "moved in D4WN meanwhile: that counts (" + String (vp->getSliderPos(), 3) + ")");
        }
        phone.close(); link.setOn (false); on = false; card.join(); tr.stop (false, true); d4wn::inputs::pretendOpen = false;
        f.setValue ("phone", wasOn); f.setValue ("phoneKey", wasKey);
        std::printf ("phoneglide: %s\n", fails == 0 ? "ok" : "FAIL"); return fails;
    }
};
