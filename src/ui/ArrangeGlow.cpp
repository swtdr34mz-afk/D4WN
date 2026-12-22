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
        for (int k = 0; k * nl < len - 1.0e-6; ++k)
            for (int ch = 0; ch < nCh; ++ch)
                if (p.getNote (ch, k % nSteps))
                    f (k * nl, nl, { r.getX() + (float) k * stepW + 1, body.getY() + (float) ch * chH, jmax (1.5f, stepW - 2), jmax (1.0f, chH - 1) });
    }
}

void Arrange::paintGlow (Graphics& g)
{
    using namespace theme;
    const bool playing = s.edit->getTransport().isPlaying();
    const double ph = s.beatsNow(), bps = jmax (0.5, s.bpm() / 60.0);
    const float x = beatToX (ph);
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
