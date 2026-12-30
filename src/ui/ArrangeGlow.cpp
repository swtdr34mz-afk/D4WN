/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* TRACK while the song plays: the playhead drags its light behind it, and what it plays right now flares up. */
#include "Views.h"
#include "Glow.h"

/* the marks of a clip as paintClip draws them (r: the clip, body: where its notes lie): f (start, length, where), in beats of the clip */
void Arrange::eachMark (te::Clip& c, Rectangle<float> r, Rectangle<float> body, const std::function<void (double, double, Rectangle<float>)>& f) const
{
    if (auto* mc = dynamic_cast<te::MidiClip*> (&c))
    {
        auto& notes = mc->getSequence().getNotes();
        if (notes.isEmpty()) return;
        int lo = 127, hi = 0;
        for (auto* n : notes) { lo = jmin (lo, n->getNoteNumber()); hi = jmax (hi, n->getNoteNumber()); }
        const float range = (float) jmax (12, hi - lo + 1), nh = jmax (1.5f, body.getHeight() / range);
        /* the notes where they play: shifted by the clip's offset (a clip trimmed on the left hides what lies before
           its start, like Cubase and FL Studio), repeated when it loops */
        const double len = mc->getLengthInBeats().inBeats();
        const bool loops = mc->isLooping() && mc->getLoopLengthBeats().inBeats() > 0.001;
        const double loopStart = loops ? mc->getLoopStartBeats().inBeats() : 0.0, loopLen = loops ? mc->getLoopLengthBeats().inBeats() : 0.0;
        const double off = mc->getOffsetInBeats().inBeats();
        for (double rep = 0; rep < (loops ? len : 0.001); rep += (loops ? loopLen : 1.0))
            for (auto* n : notes)
            {
                double b = n->getStartBeat().inBeats();
                if (loops) { if (b < loopStart || b >= loopStart + loopLen) continue; b = b - loopStart + rep - std::fmod (off, loopLen); }
                else b -= off;
                const double e = b + n->getLengthBeats().inBeats();
                if (e <= 0 || b >= len) continue;
                f (b, e - b, { r.getX() + (float) b * pxPerBeat, body.getBottom() - (float) (n->getNoteNumber() - lo + 1) * body.getHeight() / range, jmax (1.5f, (float) (e - b) * pxPerBeat - 1), nh });
            }
    }
    else if (auto* sc = dynamic_cast<te::StepClip*> (&c))
    {
        auto p = sc->getPattern (0);
        const int nCh = sc->getChannels().size(), nSteps = p.getNumNotes();
        const double nl = p.getNoteLength().inBeats(), len = sc->getLengthInBeats().inBeats();
        if (nCh == 0 || nSteps == 0 || nl < 0.001) return;
        const float stepW = (float) nl * pxPerBeat, chH = body.getHeight() / (float) nCh;
        const double off = sc->getOffsetInBeats().inBeats();   /* cut on the left: it goes on where it was cut */
        for (int k = jmax (0, (int) std::ceil (off / nl - 1.0e-6)); k * nl - off < len - 1.0e-6; ++k)
            for (int ch = 0; ch < nCh; ++ch)
                if ((k < nSteps || Session::repeats (*sc)) && p.getNote (ch, k % nSteps))
                    f (k * nl - off, nl, { r.getX() + (float) ((k * nl - off) * pxPerBeat) + 1, body.getY() + (float) ch * chH, jmax (1.5f, stepW - 2), jmax (1.0f, chH - 1) });
    }
}

void Arrange::paintGlow (Graphics& g)
{
    using namespace theme;
    const bool playing = s.edit->getTransport().isPlaying();
    const double ph = playBeat(), bps = jmax (0.5, s.bpm() / 60.0);
    const float x = headX();
    const float len = playing ? 130.0f : 28.0f;
    if (x > (float) headerW && x < (float) getWidth() + len) glow::trail (g, x, lanes(), len, playing ? 0.34f : 0.12f, GLOW);
    if (! playing) return;
    Graphics::ScopedSaveState ss (g);
    g.reduceClipRegion (lanes());
    const bool anySolo = s.edit->areAnyTracksSolo();
    auto ts = s.tracks();
    for (int i = 0; i < ts.size(); ++i)
    {
        auto* t = ts[i];
        if (hidden (i) || t->isMuted (true) || (anySolo && ! t->isSolo (true)) || rowOf (i).getBottom() < rulerH() || rowOf (i).getY() > getHeight()) continue;
        for (auto* c : t->getClips())
        {
            const double cs = c->getStartBeat().inBeats(), cl = c->getLengthInBeats().inBeats(), at = ph - cs;
            if (c->isMuted() || at < 0 || at > cl + 1.5 * bps) continue;
            auto r = clipRect (*c, i);
            const auto body = r.withTrimmedTop (15).reduced (3, 2);
            const Colour col = Session::clipColour (*c, s.colourOf (*t)), hot = col.interpolatedWith (Colours::white, 0.75f);
            Graphics::ScopedSaveState in (g);
            g.reduceClipRegion (r.expanded (4.0f).toNearestInt());
            if (at < cl)   /* the clip that plays: its frame wakes up a little */
            {
                g.setColour (col.interpolatedWith (Colours::white, 0.3f).withAlpha (0.55f));
                g.drawRoundedRectangle (r.reduced (0.5f), 3.0f, 1.5f);
            }
            if (auto* ac = dynamic_cast<te::AudioClipBase*> (c))
            {
                /* the wave: what was just heard still glows */
                auto it = thumbs.find (c->itemID);
                if (it == thumbs.end() || it->second == nullptr || at >= cl) continue;
                const float back = 90.0f;
                g.reduceClipRegion (Rectangle<float> (x - back, body.getY(), back, body.getHeight()).toNearestInt());
                const auto pos = c->getPosition();
                const te::TimeRange heard (te::TimePosition() + pos.getOffset(), pos.getLength());
                const float gain = juce::Decibels::decibelsToGain (ac->getGainDB());
                auto shine = [&] (Colour k, float a) { g.setGradientFill (ColourGradient (k.withAlpha (0.0f), x - back, 0, k.withAlpha (a), x, 0, false)); };
                shine (col, 0.38f); g.fillRect (body);
                shine (col.interpolatedWith (Colours::white, 0.25f).withMultipliedSaturation (1.3f), 0.75f);   /* its halo: the same wave, a little bigger */
                it->second->drawChannels (g, body.toNearestInt(), heard, gain * 1.45f);
                shine (Colours::white, 1.0f);
                it->second->drawChannels (g, body.toNearestInt(), heard, gain);
                continue;
            }
            const bool steps = dynamic_cast<te::StepClip*> (c) != nullptr;
            eachMark (*c, r, body, [&] (double b, double l, Rectangle<float> m) {
                if (b > at + 1.0e-3) return;
                /* a drum flares and dies away; a note glows as long as it sounds, brightest at its start */
                const double since = (at - b) / bps, after = (at - b - l) / bps;
                const float a = steps ? (float) std::exp (-since / 0.20) : after <= 0 ? 0.72f + 0.28f * (float) std::exp (-since / 0.15) : 0.72f * (float) std::exp (-after / 0.16);
                if (a < 0.04f) return;
                m = m.getIntersection (r);
                for (int k = 3; k >= 1; --k) { g.setColour (col.interpolatedWith (Colours::white, 0.2f).withAlpha (0.16f * a)); g.fillRoundedRectangle (m.expanded ((float) k * 1.6f), (float) k * 1.6f); }
                g.setColour (hot.withAlpha (a)); g.fillRect (m);
            });
        }
    }
}

void Arrange::frame (double dt)
{
    if (! isShowing()) headHand.stop();
    if (headHand.zooming() && isShowing() && s.edit != nullptr && ! s.edit->getTransport().isPlaying()) { glideHead(); return; }
    if (geo || compact || ! isShowing() || s.edit == nullptr || ! s.edit->getTransport().isPlaying()) return;
    if (watched != s.edit->state)
    {
        watched.removeListener (this);
        watched = s.edit->state;
        watched.addListener (this);
        changed = true;
    }
    clock.tick (s, dt);
    if (s.follow())
    {
        auto& tr = s.edit->getTransport();
        const auto lr = tr.getLoopRange();
        auto& ts = s.edit->tempoSequence;
        scrollBeats = follower.tick (ScreenBeat::now(), dt, scrollBeats, pxPerBeat, std::round (viewW() * 0.5f) * 2.0, clock.beat, clock.jumped, isMouseButtonDown (true),
                                     tr.looping.get(), ts.toBeats (lr.getStart()).inBeats(), ts.toBeats (lr.getEnd()).inBeats());
    }
    else follower.rest();
    if (headHand.zooming()) glideHead();
    /* what tells nobody that it looks different (a wave still being read, a knob without a curve): new too, a strip at a time */
    if (const uint32 now = Time::getMillisecondCounter(); now - freshAt > 200) { freshAt = now; reel.freshen(); headFresh = true; }
    /* the headers on the left stand still while the song plays: with every change, else five times a second */
    if (changed || headFresh) { headFresh = false; Component::repaint(); }
    else Component::repaint (getLocalBounds().withTrimmedLeft (headerW - 2));
}

String glideMathTest()
{
    /* the engine's place in steps of 1024 samples at 48 kHz, a screen with 60 pictures a second */
    const double dt = 1.0 / 60.0, block = 1024.0 / 48000.0, bps = 2.0;
    SongClock c; Follow f;
    double scroll = 0, worst = 0, was = 0; const float px = 40.0f; const double view = 1000.0;
    c.step (0, -1);
    for (int i = 1; i <= 60 * 60; ++i)
    {
        const double t = i * dt;
        c.step (std::floor (t / block) * block, dt);
        const double beat = c.at * bps;
        scroll = f.tick (t, dt, scroll, px, view, beat, c.jumped, false, false, 0, 0);
        if (t > 3) worst = jmax (worst, std::abs ((beat - was) - dt * bps) * px);
        was = beat;
        if (beat < 12.4 && scroll != 0) return "the song moves before the playhead is in the middle";
        if (t > 8 && (! f.locked || std::abs ((beat - scroll) * px - view * 0.5) > 0.001)) return "the playhead leaves the middle at " + String (t, 2) + " s";
    }
    if (worst > 0.25) return "it runs unevenly: " + String (worst, 3) + " px";
    /* put elsewhere: it swings back softly, never over, and is there within a second */
    double t = 60, at = 200.0;
    double off = 1.0e9;
    for (int i = 0; i < 60; ++i, t += dt, at += dt * bps)
    {
        scroll = f.tick (t, dt, scroll, px, view, at, i == 0, false, false, 0, 0);
        const double d = std::abs ((at - scroll) * px - view * 0.5);
        if (d > off + 0.01) return "it swings over";
        off = d;
    }
    if (off > 0.01) return "it does not come back: " + String (off, 2) + " px";
    /* scrolled by hand: it waits, then comes back */
    scroll += 30.0;
    const double held = scroll;
    for (int i = 0; i < 60; ++i, t += dt, at += dt * bps) scroll = f.tick (t, dt, scroll, px, view, at, false, false, false, 0, 0);
    if (scroll != held) return "it does not let the hand look around";
    for (int i = 0; i < 120; ++i, t += dt, at += dt * bps) scroll = f.tick (t, dt, scroll, px, view, at, false, false, false, 0, 0);
    if (std::abs ((at - dt * bps - scroll) * px - view * 0.5) > 0.01) return "it stays away after the hand";
    /* a loop in sight as a whole: the view rests */
    f.rest(); scroll = 0; double lo = 1.0e9, hi = -1;
    for (int i = 0; i < 600; ++i, t += dt)
    {
        scroll = f.tick (t, dt, scroll, px, view, 40.0 + std::fmod (i * dt * bps, 8.0), i > 0 && std::fmod (i * dt * bps, 8.0) < dt * bps, false, true, 40.0, 48.0);
        if (i > 120) { lo = jmin (lo, scroll); hi = jmax (hi, scroll); }
    }
    if (hi - lo > 1.0e-6 || (40.0 - scroll) * px < 0 || (48.0 - scroll) * px > view) return "a loop in sight makes it move";
    return {};
}
