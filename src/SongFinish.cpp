/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* F1N1SH: reads the loop (which tracks, what is on them) and writes the planned song into the arrangement (Finish.h). */
#include "Session.h"
#include "ui/Theme.h"

static double beatOf (te::Edit& e, te::TimePosition t) { return e.tempoSequence.toBeats (t).inBeats(); }
static te::TimePosition timeOf (te::Edit& e, double beat) { return e.tempoSequence.toTime (te::BeatPosition::fromBeats (beat)); }

/* the loop: LOOP if it is on, else from the first clip to the end of the last one; whole bars, 16 at most */
Session::FinishLoop Session::finishLoop() const
{
    FinishLoop f;
    double a = 1.0e9, b = 0.0;
    for (auto* t : tracks())
        if (! isReturnTrack (*t))
            for (auto* c : t->getClips()) { a = jmin (a, beatOf (*edit, c->getPosition().getStart())); b = jmax (b, beatOf (*edit, c->getPosition().getEnd())); }
    if (b <= a) return f;
    const double songEnd = b;
    auto& tr = edit->getTransport();
    if (tr.looping && tr.getLoopRange().getLength().inSeconds() > 0.2)
    {
        a = beatOf (*edit, tr.getLoopRange().getStart()); b = beatOf (*edit, tr.getLoopRange().getEnd());
        f.fromLoop = true;
    }
    const auto first = bars::at (*edit, a + 0.08);
    f.start = first.start; f.bar = first.index;
    f.bars = jlimit (1, 16, (int) std::ceil (bars::count (*edit, f.start, b) - 0.02));
    f.barBeats = bars::span (*edit, f.start, f.bars) / f.bars;      /* (bars of different lengths in the loop: the mean, a block is always whole loops) */
    f.more = songEnd > f.start + f.bars * f.barBeats + 0.05 || (f.start > 0.05 && a > 0.05 && f.fromLoop);
    for (auto* t : tracks())
    {
        if (isReturnTrack (*t)) continue;
        finish::Track x;
        x.name = t->getName().toStdString();
        x.role = isRack (*t) ? (int) finish::drums : finish::roleOf (x.name);
        bool any = false, notes = false;
        for (auto* c : t->getClips())
        {
            const double s0 = beatOf (*edit, c->getPosition().getStart()), s1 = beatOf (*edit, c->getPosition().getEnd());
            if (c->isMuted() || s1 <= f.start + 0.01 || s0 >= f.start + f.bars * f.barBeats - 0.01) continue;
            if (auto* sc = dynamic_cast<te::StepClip*> (c))
            {
                for (auto pat : sc->getPatterns())
                    for (auto* ch : sc->getChannels())
                        if (! pat.getChannel (ch->getIndex()).isZero()) x.lanes |= finish::laneOf (ch->name.get().toStdString(), ch->noteNumber.get());
                any |= x.lanes != 0; notes = true;
            }
            else if (auto* mc = dynamic_cast<te::MidiClip*> (c))
            {
                if (mc->getSequence().getNumNotes() == 0) continue;
                any = notes = true;
                if (x.role == finish::drums) for (auto* n : mc->getSequence().getNotes()) x.lanes |= finish::laneOf ({}, n->getNoteNumber());
            }
            else any = true;
        }
        if (! any) continue;                            /* nothing to play in the loop */
        if (x.role == finish::other && ! notes && ! isInstrumentTrack (*t)) x.role = finish::voice;   /* recorded and not named: treated like a voice */
        f.tracks.push_back (x);
        f.ids.add (t->itemID);
    }
    /* a machine that runs its own sequencer doesn't care about clips */
    if (auto* bt = beatTrack(); bt != nullptr && linked() && ! rackPlays()) f.ownSequencer = beatInstrument() != nullptr ? beatInstrument()->getName() : bt->getName();
    return f;
}

bool Session::finishSong (const FinishLoop& f, const finish::Plan& plan)
{
    if (plan.blocks.empty() || f.tracks.empty()) return false;
    auto& tr = edit->getTransport();
    tr.stop (false, true);
    setClipSelection ({});
    selectClip (nullptr);
    auto& um = edit->getUndoManager();
    um.beginNewTransaction ("F1N1SH");
    const double L = f.bars * f.barBeats, from = f.start, to = f.start + L, lastBar = bars::at (*edit, to - 0.01).len();
    std::vector<bars::Change> sigs { { 0.0, bars::at (*edit, from).sig } };
    for (auto& c : bars::changes (*edit)) if (c.start > from + 0.01 && c.start < to - 0.01) sigs.push_back ({ c.start - from, c.sig });

    /* the loop, taken out as copies: everything on the timeline makes room */
    struct Src { ValueTree state; String name; te::TrackItem::Type type; double a, b; te::TimeDuration offset; bool whole = false; double loopLen = 0; };
    std::vector<std::vector<Src>> src (f.tracks.size());
    for (size_t i = 0; i < f.tracks.size(); ++i)
    {
        auto* t = dynamic_cast<te::AudioTrack*> (te::findTrackForID (*edit, f.ids[(int) i]));
        if (t == nullptr) { say ("F1N1SH: a track is gone. Open it again"); return false; }
        for (auto* c : t->getClips())
        {
            const double a = beatOf (*edit, c->getPosition().getStart()), b = beatOf (*edit, c->getPosition().getEnd());
            if (c->isMuted() || b <= from + 0.01 || a >= to - 0.01) continue;
            c->flushStateToValueTree();
            Src x { c->state.createCopy(), c->getName(), c->type, a, b, c->getPosition().getOffset() };
            const bool covers = a <= from + 0.01 && b >= to - 0.01;
            if (auto* sc = dynamic_cast<te::StepClip*> (c))
            {
                /* a pattern that repeats by itself just gets longer, if the loop holds it a whole number of times */
                const auto pats = sc->getPatterns();
                double len = 0;
                if (pats.size() == 1) len = pats.getReference (0).getNumNotes() * pats.getReference (0).getNoteLength().inBeats();
                x.whole = covers && std::abs (a - from) < 0.01 && repeats (*sc) && len > 0 && std::abs (std::remainder (L, len)) < 0.01;
            }
            else if (auto* mc = dynamic_cast<te::MidiClip*> (c))
            {
                if (mc->isLooping()) { x.loopLen = mc->getLoopLengthBeats().inBeats(); x.whole = covers && std::abs (a - from) < 0.01 && x.loopLen > 0.01 && std::abs (std::remainder (L, x.loopLen)) < 0.01; }
                else x.whole = std::abs (a - from) < 0.01 && std::abs (x.offset.inSeconds()) < 1.0e-4;
            }
            src[i].push_back (std::move (x));
        }
        /* two clips on top of each other can't both be made longer */
        if (src[i].size() > 1) for (auto& x : src[i]) x.whole = false;
    }
    for (auto* t : tracks())
    {
        if (isReturnTrack (*t)) continue;
        Array<te::Clip*> all; for (auto* c : t->getClips()) all.add (c);
        for (auto* c : all) c->removeFromParent();
    }
    for (auto* c : sections()) c->removeFromParent();
    edit->ensureArrangerTrack();

    auto keepLanes = [] (te::Clip& c, const finish::Track& t, int lanes)
    {
        if (t.role != finish::drums || t.lanes == 0 || (lanes & t.lanes) == t.lanes) return;
        auto* um2 = &c.edit.getUndoManager();
        if (auto* sc = dynamic_cast<te::StepClip*> (&c))
        {
            for (auto pat : sc->getPatterns())
                for (auto* ch : sc->getChannels())
                    if ((finish::laneOf (ch->name.get().toStdString(), ch->noteNumber.get()) & lanes) == 0) pat.setChannel (ch->getIndex(), {});
        }
        else if (auto* mc = dynamic_cast<te::MidiClip*> (&c))
        {
            Array<te::MidiNote*> gone;
            for (auto* n : mc->getSequence().getNotes()) if ((finish::laneOf ({}, n->getNoteNumber()) & lanes) == 0) gone.add (n);
            for (auto* n : gone) mc->getSequence().removeNote (*n, um2);
        }
    };

    std::vector<te::AudioTrack*> dst;
    for (auto id : f.ids) dst.push_back (dynamic_cast<te::AudioTrack*> (te::findTrackForID (*edit, id)));
    auto put = [&] (size_t i, const Src& x, double at, double b0, double b1, int lanes)   /* the source moved so that the loop's start is at 'at', cut to b0..b1 */
    {
        const double a = at + x.a - from, b = at + x.b - from;
        if (jmin (b, b1) - jmax (a, b0) < 0.02) return;
        auto* c = te::insertClipWithState (*dst[i], x.state.createCopy(), x.name, x.type, { te::TimeRange (timeOf (*edit, a), timeOf (*edit, b)), x.offset }, te::DeleteExistingClips::no, false);
        if (c == nullptr) return;
        if (b > b1 + 0.001) c->setEnd (timeOf (*edit, b1), true);
        if (a < b0 - 0.001) c->setStart (timeOf (*edit, b0), true, false);
        keepLanes (*c, f.tracks[i], lanes);
    };

    double at = 0.0;
    const int nBlocks = (int) plan.blocks.size();
    std::vector<double> starts;
    for (auto& b : plan.blocks) { starts.push_back (at); at += b.bars * f.barBeats; }
    starts.push_back (at);
    for (size_t i = 0; i < f.tracks.size(); ++i)
        for (int k = 0; k < nBlocks;)
        {
            const auto& blk = plan.blocks[(size_t) k];
            const int lanes = i < blk.on.size() ? blk.on[i] : 0;
            /* blocks in a row that sound the same on this track become one clip */
            int e = k + 1;
            const bool isDrums = f.tracks[i].role == finish::drums;
            while (e < nBlocks && i < plan.blocks[(size_t) e].on.size() && plan.blocks[(size_t) e].on[i] == lanes && ! (isDrums && plan.blocks[(size_t) e - 1].cut)) ++e;
            const double b0 = starts[(size_t) k], b1 = starts[(size_t) e] - (isDrums && plan.blocks[(size_t) e - 1].cut ? lastBar : 0.0);
            k = e;
            if (lanes == 0) continue;
            for (auto& x : src[i])
            {
                if (! x.whole) { for (double r = b0; r < b1 - 0.01; r += L) put (i, x, r, b0, jmin (b1, r + L), lanes); continue; }
                auto* c = te::insertClipWithState (*dst[i], x.state.createCopy(), x.name, x.type, { te::TimeRange (timeOf (*edit, b0), timeOf (*edit, b1)), x.offset }, te::DeleteExistingClips::no, false);
                if (c == nullptr) continue;
                if (auto* mc = dynamic_cast<te::MidiClip*> (c); mc != nullptr && x.loopLen <= 0.0)
                    mc->setLoopRangeBeats ({ te::BeatPosition(), te::BeatPosition::fromBeats (L) });
                c->setPosition ({ te::TimeRange (timeOf (*edit, b0), timeOf (*edit, b1)), x.loopLen > 0.0 ? x.offset : te::TimeDuration() });
                keepLanes (*c, f.tracks[i], lanes);
            }
        }
    if (auto* arr = edit->getArrangerTrack())
        for (int k = 0; k < nBlocks;)
        {
            int e = k + 1;
            while (e < nBlocks && plan.blocks[(size_t) e].name == plan.blocks[(size_t) k].name) ++e;
            const String name (plan.blocks[(size_t) k].name);
            if (auto* c = arr->insertNewClip (te::TrackItem::Type::arranger, name, te::TimeRange (timeOf (*edit, starts[(size_t) k]), timeOf (*edit, starts[(size_t) e])), nullptr))
                c->setColour (theme::trackColour (3 + std::abs (name.hashCode()) % 8));
            k = e;
        }
    /* the song counts like the loop did, round after round */
    {
        std::vector<bars::Change> all;
        for (double r = 0; r < jmax (L, at) - 0.01; r += L) for (auto& c : sigs) all.push_back ({ r + c.start, c.sig });
        bars::write (*edit, all, &um);
    }
    um.beginNewTransaction();
    tr.looping = false;
    tr.setPosition (te::TimePosition());
    pushStepExtras();
    changed();
    const int secs = roundToInt (timeOf (*edit, at).inSeconds());
    say ("F1N1SH: " + String (plan.bars()) + " bars, " + String (secs / 60) + ":" + String (secs % 60).paddedLeft ('0', 2) + ". CTRL+Z brings the loop back");
    return true;
}
