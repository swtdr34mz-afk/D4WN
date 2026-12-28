/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* self-test `autogain`: measured, planned, set, heard, undone, saved while it listens, both mix versions, KEEP MY MIX */
#pragma once
#include "Session.h"
#include "ui/Views.h"
#include "ui/GainWindow.h"

template <typename Expect>
void testAutoGain (MainView& v, Expect expect)
{
    auto& se = v.session;
    auto wait = [] (int ms) { MessageManager::getInstance()->runDispatchLoopUntil (ms); };
    auto shot = [] (Component& c, const String& name) {
        Image img (Image::RGB, c.getWidth(), c.getHeight(), true);
        Graphics g (img); c.paintEntireComponent (g, true);
        FileOutputStream os (File::getCurrentWorkingDirectory().getChildFile (name)); os.setPosition (0); os.truncate();
        PNGImageFormat().writeImageToStream (img, os);
    };
    se.newSong(); wait (300);
    auto* hot = se.addTrack (nullptr); hot->setName ("HOT LEAD");
    auto* low = se.addAudioTrack(); low->setName ("QUIET VOICE");
    auto* fit = se.addTrack (nullptr); fit->setName ("PAD");
    auto* mute = se.addTrack (nullptr); mute->setName ("NOT PLAYED");
    wait (200);
    auto pre = [&] (te::AudioTrack* t) { auto* p = se.preOf (t); return p != nullptr ? p->par[PrePlugin::GAIN]->getCurrentValue() : 0.0f; };
    auto fader = [] (te::AudioTrack* t) { return t->getVolumePlugin()->getVolumeDb(); };
    const double sr = 48000;
    /* through the EQ as the engine does it; PRE's gain comes before. Returns whether the sound went through untouched */
    auto feed = [&] (te::AudioTrack* t, float amp, double secs) {
        auto* eq = se.eqOf (t);
        eq->baseClassInitialise ({ te::TimePosition(), sr, 480 });
        AudioBuffer<float> b (2, 480), was; bool same = true;
        const float g = amp * Decibels::decibelsToGain (pre (t));
        for (int i = 0; i < (int) (secs * sr); i += 480)
        {
            for (int k = 0; k < 480; ++k) for (int c = 0; c < 2; ++c) b.setSample (c, k, g * (float) std::sin ((i + k) * MathConstants<double>::twoPi * 440.0 / sr));
            was.makeCopyOf (b);
            te::PluginRenderContext rc (&b, 0, 480, nullptr, 0.0, { te::TimePosition::fromSeconds (i / sr), te::TimeDuration::fromSeconds (480 / sr) }, true, false, true, true);
            eq->applyToBuffer (rc);
            for (int k = 0; k < 480; ++k) same = same && b.getSample (0, k) == was.getSample (0, k);
        }
        eq->baseClassDeinitialise();
        return same;
    };
    auto play = [&] { bool ok = feed (hot, 0.7f, 3); ok = feed (low, 0.03f, 3) && ok; ok = feed (fit, 0.18f, 3) && ok; return ok; };
    auto rowOf = [] (const GainStager::Plan& p, te::AudioTrack* t) { for (auto& r : p.rows) if (r.id == t->itemID) return r; return GainStager::Row(); };

    se.eqOf (hot)->midGain1->setParameter (9.0f, sendNotification); se.eqOf (hot)->setEnabled (false);
    if (se.openGain) se.openGain();
    wait (300);
    auto* w = dynamic_cast<GainWindow*> (v.gainWin.get());
    expect (w != nullptr && w->isVisible() && se.gain->listening(), "autogain: the window opens and listens");
    if (w == nullptr) return;
    expect (w->now.count == 0 && ! w->keepMix, "autogain: nothing heard, nothing to do, fresh faders stay");
    shot (*w, "autogain0.png");
    w->doIt(); expect (w->isVisible(), "autogain: SET LEVELS does nothing before it has heard something");
    expect (play(), "autogain: an EQ that was off lets everything through while it listens");
    w->tick();
    const auto a = w->now;
    expect (std::abs (rowOf (a, hot).change + 11.9f) < 0.3f && std::abs (rowOf (a, low).change - 15.5f) < 0.3f && rowOf (a, fit).change == 0.0f && ! rowOf (a, mute).heard.ok() && a.count == 2, "autogain: the plan");
    for (auto& r : a.rows) std::printf ("autogain: %-12s level %6.1f peak %6.1f change %5.1f\n", r.name.toRawUTF8(), r.heard.level, r.heard.peak, r.change);
    expect (pre (hot) == 0.0f && se.preOf (hot) == nullptr, "autogain: nothing is touched before SET LEVELS");
    /* saved while it listens: the EQ is off in the song */
    {
        const File song = File::getSpecialLocation (File::tempDirectory).getChildFile ("d4wn-autogain.d4wn"); song.deleteFile();
        auto st = se.eqOf (hot)->state.createCopy(); st.removeProperty (te::IDs::id, nullptr);
        auto copy = se.engine.getPluginManager().createNewPlugin (*se.edit, st);
        expect (copy != nullptr && ! copy->isEnabled() && ! dynamic_cast<StripEqPlugin*> (copy.get())->isLent(), "autogain: a copy of a listening EQ is off");
    }
    const auto id = low->itemID;
    int at = 0; for (int i = 0; i < (int) a.rows.size(); ++i) if (a.rows[(size_t) i].id == id) at = i;
    w->clickRow (at); expect (w->now.count == 1, "autogain: a click leaves a channel out");
    w->clickRow (at); expect (w->now.count == 2, "autogain: and takes it back in");
    shot (*w, "autogain1.png");
    w->doIt(); wait (300);
    expect (v.gainWin == nullptr && ! se.gain->listening(), "autogain: done, the window goes");
    expect (std::abs (pre (hot) + 11.9f) < 0.3f && std::abs (pre (low) - 15.5f) < 0.3f && se.preOf (fit) == nullptr, "autogain: the gains are in PRE");
    expect (std::abs (fader (hot)) < 0.05f && std::abs (fader (low)) < 0.05f, "autogain: the faders stay");
    expect (! se.eqOf (hot)->isEnabled() && ! se.eqOf (hot)->isLent() && std::abs (se.eqOf (hot)->midGain1->getCurrentValue() - 9.0f) < 0.01f, "autogain: the EQ is off again, as it was");
    /* again: everything fits now */
    se.gain->start(); play();
    expect (se.gain->plan (1, false, {}).count == 0, "autogain: a second time there is nothing to do");
    se.gain->stop();
    se.stepBack(); wait (200);
    expect (std::abs (pre (hot)) < 0.01f && std::abs (pre (low)) < 0.01f, "autogain: one undo takes all of it back");
    se.stepBack (true); wait (200);
    expect (std::abs (pre (hot) + 11.9f) < 0.3f && std::abs (pre (low) - 15.5f) < 0.3f, "autogain: redo");
    se.stepBack(); wait (200);
    /* KEEP MY MIX: gain and fader together leave the balance as it was */
    hot->getVolumePlugin()->setVolumeDb (-3.0f); low->getVolumePlugin()->setVolumeDb (2.0f); wait (100);
    expect (se.gain->mixed(), "autogain: it sees that somebody has mixed");
    const float sumHot = pre (hot) + fader (hot), sumLow = pre (low) + fader (low), sumFit = fader (fit), sumMute = fader (mute);
    if (se.openGain) se.openGain();
    wait (200);
    w = dynamic_cast<GainWindow*> (v.gainWin.get());
    expect (w != nullptr && w->keepMix, "autogain: a mixed song starts with KEEP MY MIX");
    if (w == nullptr) return;
    play(); w->tick(); const float q = w->now.quieter; shot (*w, "autogain2.png"); w->doIt(); wait (300);
    std::printf ("autogain: keep my mix, %.1f dB quieter, faders %.1f %.1f %.1f %.1f\n", q, fader (hot), fader (low), fader (fit), fader (mute));
    auto kept = [&] (te::AudioTrack* t, float was) { return std::abs (pre (t) + fader (t) - was + q) < 0.1f; };
    expect (q > 0.5f && kept (hot, sumHot) && kept (low, sumLow) && kept (fit, sumFit) && kept (mute, sumMute) && fader (hot) <= 6.01f, "autogain: KEEP MY MIX keeps the balance");
    se.stepBack(); wait (200);
    expect (std::abs (pre (hot)) < 0.01f && std::abs (fader (hot) + 3.0f) < 0.05f && std::abs (fader (low) - 2.0f) < 0.05f, "autogain: one undo brings gain and faders back");
    /* the two mix versions, switched while it listens */
    se.gain->start(); play();
    se.copyMixVersion();
    expect (se.gain->listening() && se.gain->plan (1, false, {}).count == 0, "autogain: after a copy of the mix it measures afresh");
    play(); se.gain->apply (se.gain->plan (1, false, {})); se.gain->stop();
    expect (pre (hot) < -10.0f, "autogain: set on version A");
    se.selectMixVersion (1); expect (std::abs (pre (hot)) < 0.05f && ! se.eqOf (hot)->isEnabled(), "autogain: version B is as it was");
    se.selectMixVersion (0); expect (pre (hot) < -10.0f, "autogain: version A has its gain");
    /* a gate behind PRE keeps opening at the same moment */
    auto* t = se.addAudioTrack(); auto* g = se.ensureGate (*t); g->threshold->setParameter (-40.0f, sendNotification);
    se.gain->start(); feed (t, 0.7f, 3); se.gain->apply (se.gain->plan (1, false, {})); se.gain->stop();
    const bool behind = t->pluginList.indexOf (g) > t->pluginList.indexOf (se.preOf (t));
    expect (std::abs (g->threshold->getCurrentValue() - (behind ? -40.0f + pre (t) : -40.0f)) < 0.1f, "autogain: the gate goes along");
    /* ASSIST wants the EQ, a new song, a deleted track */
    if (se.openGain) se.openGain();
    se.assist->listen (*hot, 0); expect (! se.gain->listening(), "autogain: ASSIST gets the EQ"); se.assist->cancel();
    expect (! se.eqOf (hot)->isEnabled(), "autogain: and the EQ is off after both");
    v.gainWin.reset(); if (se.openGain) se.openGain();
    se.deleteTrack (hot); wait (400);
    se.newSong(); wait (400);
    expect (v.gainWin == nullptr && ! se.gain->listening(), "autogain: a new song closes it");
    std::printf ("autogain: ok\n");
}

/* `autogainlive`: with a sound card (ALSA's null will do) the song really plays, and what was set is measured again */
template <typename Expect>
void testAutoGainLive (MainView& v, Expect expect)
{
    auto& se = v.session;
    auto wait = [] (int ms) { MessageManager::getInstance()->runDispatchLoopUntil (ms); };
    wait (4000);                       /* the sound card is looked at once more shortly after the start */
    if (se.openGain) se.openGain();
    auto* w = v.gainWin.get();
    if (w == nullptr) { expect (false, "autogainlive: no window"); return; }
    se.edit->getTransport().looping = true;
    auto measure = [&] {
        for (int i = 0; i < 100; ++i) { wait (100); int n = 0; for (auto& r : w->now.rows) n += r.heard.pieces >= 16 ? 1 : 0; if (n >= 2) break; }
        w->tick();
        for (auto& r : w->now.rows) std::printf ("autogainlive: %-12s pieces %3d level %6.1f peak %6.1f now %5.1f change %5.1f\n", r.name.toRawUTF8(), r.heard.pieces, r.heard.level, r.heard.peak, r.now, r.change);
    };
    w->keyPressed (KeyPress (KeyPress::spaceKey));
    measure();
    const auto first = w->now;
    expect (se.edit->getTransport().isPlaying() && first.count > 0, "autogainlive: it hears the playing song");
    se.gain->apply (first); wait (600);
    se.gain->start(); measure();
    for (auto& r : w->now.rows) if (r.heard.ok()) expect (std::abs (r.change) < 1.6f, "autogainlive: measured again, it fits");
    se.edit->getTransport().stop (false, false);
    w->shut(); wait (300);
    std::printf ("autogainlive: ok\n");
}

/* self-test `matching`: MATCH around a plugin that makes it 9 dB louder - heard in an export, found while it plays, UNDO, a copy, a turned knob */
template <typename Expect>
void testMatch (MainView& v, Expect expect)
{
    auto& se = v.session;
    auto wait = [] (int ms) { MessageManager::getInstance()->runDispatchLoopUntil (ms); };
    se.newSong(); wait (300);
    auto& ts = se.edit->tempoSequence;
    auto range = [&] (double a, double b) { return te::TimeRange (ts.toTime (te::BeatPosition::fromBeats (a)), ts.toTime (te::BeatPosition::fromBeats (b))); };
    auto* t = se.addAudioTrack(); t->setName ("LOUD"); t->setSolo (true);      /* (the test song has a beat) */
    auto wav = File::createTempFile (".wav");
    {
        AudioBuffer<float> b (1, 44100 * 8); for (int i = 0; i < b.getNumSamples(); ++i) b.setSample (0, i, 0.05f * (float) std::sin (i * 0.05));
        if (auto* os = wav.createOutputStream().release()) if (std::unique_ptr<AudioFormatWriter> w { WavAudioFormat().createWriterFor (os, 44100, 1, 24, {}, 0) }) w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
    }
    t->insertWaveClip ("tone", wav, { range (0, 16), te::TimeDuration() }, false);
    auto level = [&] {
        File f = File::createTempFile (".wav");
        se.renderPiece (f, range (4, 8), [] (const File&) {});
        for (int i = 0; i < 600 && se.exporting(); ++i) wait (25);
        AudioFormatManager fm; fm.registerBasicFormats(); std::unique_ptr<AudioFormatReader> r (fm.createReaderFor (f)); double sum = 0; int n = 1;
        if (r != nullptr) { n = (int) r->lengthInSamples; AudioBuffer<float> x (2, n); r->read (&x, 0, n, 0, true, true); for (int i = 0; i < n; ++i) sum += x.getSample (0, i) * x.getSample (0, i); }
        r.reset(); f.deleteFile();
        return 10.0 * std::log10 (sum / n + 1.0e-10);
    };
    /* the effect: PRE. It is no insert of yours, so the menu does not offer it, but the way through the engine is the same */
    auto* p = se.ensurePre (*t);
    expect (! match::can (*p) && ! match::can (*se.eqOf (t)), "match: not for D4WN's own hidden parts");
    const double dry = level();
    auto* gain = p->par[PrePlugin::GAIN].get(); gain->setParameter (9.0f, sendNotification);
    const double loud = level();
    auto* um = &se.edit->getUndoManager();
    um->beginNewTransaction(); p->state.setProperty ("d4wnMatch", true, um); se.matches.tend (*se.edit);
    /* what the audio thread does: 4 seconds through the plugin, as the engine calls it */
    auto play = [&] {
        AudioBuffer<float> b (2, 480); double in = 0, out = 0;
        p->baseClassInitialise ({ te::TimePosition(), 48000.0, 480 });
        for (int i = 0; i < 400; ++i)
        {
            for (int k = 0; k < 480; ++k) for (int c = 0; c < 2; ++c) b.setSample (c, k, 0.05f * (float) std::sin ((i * 480 + k) * 0.05));
            if (i > 350) for (int k = 0; k < 480; ++k) in += b.getSample (0, k) * b.getSample (0, k);
            te::PluginRenderContext rc (&b, 0, 480, nullptr, 0.0, { te::TimePosition::fromSeconds (i * 0.01), te::TimeDuration::fromSeconds (0.01) }, true, false, false, true);
            p->applyToBufferWithAutomation (rc);
            if (i > 350) for (int k = 0; k < 480; ++k) out += b.getSample (0, k) * b.getSample (0, k);
        }
        p->baseClassDeinitialise();
        se.matches.tend (*se.edit);
        return 10.0 * std::log10 (out / in);
    };
    const double left = play();
    const double matched = level();
    std::printf ("match: dry %.2f, louder %.2f, matched %.2f dB in the file, %.2f dB left live, says %s\n", dry, loud, matched, left, match::words (*p).toRawUTF8());
    expect (std::abs (loud - dry - 9.0) < 0.3 && std::abs (matched - dry) < 0.2 && std::abs (left) < 0.1, "match: as loud as without it, live and in the export");
    expect (std::abs ((float) p->state["d4wnMatchDb"] + 9.0f) < 0.1f, "match: the song knows the gain");
    /* a knob */
    gain->setParameter (4.0f, sendNotification); se.matches.tend (*se.edit);
    expect (match::words (*p).endsWith ("..."), "match: a knob was turned, it listens again");
    expect (std::abs (play()) < 0.1 && std::abs ((float) p->state["d4wnMatchDb"] + 4.0f) < 0.1f, "match: and finds the new level");
    /* off is off, also by UNDO */
    um->beginNewTransaction(); p->state.setProperty ("d4wnMatch", false, um); se.matches.tend (*se.edit);
    expect (std::abs (play() - 4.0) < 0.05 && match::words (*p).isEmpty(), "match: off is the effect as it is");
    se.stepBack(); se.matches.tend (*se.edit);
    expect (match::isOn (*p) && std::abs (play()) < 0.1, "match: UNDO brings it back with its gain");
    /* the menu, on a real effect */
    auto* fx = se.addEffect (*t, Session::voiceTuneDesc());
    expect (fx != nullptr && match::can (*fx), "match: an effect can have it");
    if (fx != nullptr)
    {
        match::set (*fx, true); expect (match::isOn (*fx) && match::words (*fx) == "...", "match: on, it listens");
        PopupMenu m; match::addTo (m, fx); expect (m.getNumItems() == 2, "match: the menu has the switch and LISTEN AGAIN");
        se.selectTrack (t); wait (500);
        { auto img = v.createComponentSnapshot (v.getLocalBounds(), true, 1.0f); FileOutputStream os (File::getCurrentWorkingDirectory().getChildFile ("match.png")); os.setPosition (0); os.truncate(); PNGImageFormat().writeImageToStream (img, os); }
        se.stepBack(); wait (300); expect (! match::isOn (*fx), "match: one UNDO");
    }
    se.newSong(); wait (300); wav.deleteFile();
    std::printf ("match: ok\n");
}
