/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* self-test `dawnhears`: the song stands, a drum plays (as a plugin's own sequencer would): Dawn dances, on the beat. The DSP: tests/ears_test.cpp */
#pragma once
#include "Safety.h"
#include "Session.h"
#include "ui/Hologram.h"
#include "ui/Light.h"
#include "ui/Views.h"

inline int earsTest (MainView& v)
{
    auto& se = v.session; int fails = 0;
    auto ok = [&] (bool good, const String& what) { std::printf ("dawn: %s %s\n", good ? "ok  " : "FAIL", what.toRawUTF8()); std::fflush (stdout); if (! good) ++fails; };
    const bool wasLight = light::now(); light::now() = false;
    se.newSong(); MessageManager::getInstance()->runDispatchLoopUntil (300); se.setupSong (Session::beats | Session::synths, Session::Mode::pro); se.setBpm (126.0); se.selectTrack (se.beatTrack()); se.changed();
    MessageManager::getInstance()->runDispatchLoopUntil (500);
    Hologram h (se); h.setBounds (0, 0, 250, 640); h.setVisible (true); int danced = 0, looks = 0;
    /* looked at 24 times a second, while a kick comes out of the speakers at `bpm` (0: silence). Put in where the master ends: a build machine has no
       sound card, or one that runs ten times too fast */
    double fed = 0;
    auto run = [&] (double seconds, double bpm) {
        danced = looks = 0; const double t0 = Time::getMillisecondCounterHiRes(), from = fed;
        for (;;)
        {
            light::now() = false; const double t = (Time::getMillisecondCounterHiRes() - t0) / 1000.0; if (t > seconds) break;
            std::vector<float> b; for (; fed < from + t * 48000.0; fed += 1.0) { const double since = bpm > 0 ? std::fmod (fed / 48000.0, 60.0 / bpm) : 1.0; b.push_back ((float) (0.5 * std::exp (-since * 18.0) * std::sin (since * 330.0))); }
            if (! b.empty()) SafetyPlugin::heard.feed (b.data(), b.data(), (int) b.size(), 48000.0);
            h.createComponentSnapshot (h.getLocalBounds(), true, 0.25f); ++looks; if (h.dancing()) ++danced;
            MessageManager::getInstance()->runDispatchLoopUntil (15);
        } };
    ok (Hologram::dances() && Hologram::clipCount() > 0, "she can dance");
    run (1.5, 0); ok (danced == 0 && ! se.edit->getTransport().isPlaying(), "silence: she stands");
    run (7.0, 126.0); ok (danced > looks / 3 && h.dancing() && ! se.edit->getTransport().isPlaying(), "a drum plays while the song stands: she dances (" + String (danced) + " of " + String (looks) + ")");
    ok (h.ear().music() && std::abs (h.ear().bpm() - 126.0) < 3.0, "the tempo she hears: " + String (h.ear().bpm(), 1));
    run (3.5, 0); ok (! h.dancing(), "it stops: she stands");
    { auto* sc = se.stepClip(); auto p = sc->getPattern (0); for (int i = 0; i < 16; i += 4) p.setNote (0, i, true); se.togglePlay(); run (3.0, 0); ok (h.dancing(), "the song plays: as before"); se.stop(); run (0.4, 0); ok (! h.dancing(), "STOP: at once, not on to its echo"); run (2.5, 0); ok (! h.dancing(), "and she stays"); }
    light::now() = wasLight; std::printf ("dawn: %s\n", fails == 0 ? "ok" : "FAILED"); std::fflush (stdout); return fails;
}
