/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
#include "SayDo.h"
#include "Assist.h"
#include "Pump.h"

namespace say
{
Song look (Session& s)
{
    Song o; o.bpm = s.bpm();
    const auto groups = s.groups();
    for (auto* g : groups) o.groups.push_back (g->getName());
    const auto all = s.tracks(); auto* beat = s.beatTrack();
    for (int i = 0; i < all.size(); ++i)
    {
        auto& t = *all[i]; Track x;
        x.name = t.getName(); x.fx = Session::isReturnTrack (t); x.plays = Session::isInstrumentTrack (t);
        x.instrument = Session::instrumentName (t); if (x.instrument == x.name) x.instrument = {};
        if (! x.fx)
        {
            x.kinds = kindsOf (x.name);
            /* the name says nothing: what plays on it, or what ASSIST was told */
            if (Session::isDrums (t) || s.isRack (t)) x.kinds |= kDrums;
            else if (x.kinds == 0)
                switch (Assistant::kindOf (t)) { case assist::vocals: x.kinds = kVocals; break; case assist::bass: x.kinds = kBass; break; case assist::guitar: x.kinds = kGuitar; break;
                                                 case assist::drums: x.kinds = kDrums; break; case assist::synth: x.kinds = kSynth; break; default: break; }
        }
        x.rack = &t == beat || (beat == nullptr && s.isRack (t));
        if (auto* g = s.groupOf (t)) x.group = groups.indexOf (g);
        if (auto* v = t.getVolumePlugin()) x.db = v->getVolumeDb();
        x.reverb = s.sendLevel (t, Session::busReverb); x.delay = s.sendLevel (t, Session::busDelay);
        if (&t == s.selectedTrack()) o.selected = i;
        o.tracks.push_back (x);
    }
    for (auto& list : { s.swtdEffects(), s.otherEffects() }) for (auto& d : list) if (Session::noteFxKind (d) < 0) o.effects.addIfNotAlreadyThere (d.name);
    o.genreOf = [] (const String& t) { return Session::ideaGenreOf (t); };
    return o;
}

namespace
{
/* what the engine does not write into the undo list by itself (mute, solo, a plugin's switch): both ways, by hand */
struct ByHand : UndoableAction
{
    std::vector<std::pair<std::function<void()>, std::function<void()>>> steps;      /* do, take back */
    bool perform() override { for (auto& x : steps) x.first(); return true; }
    bool undo() override { for (size_t i = steps.size(); i-- > 0;) steps[i].second(); return true; }
};
template <typename F> void onTrack (Session& s, te::EditItemID id, F&& f) { for (auto* t : s.tracks()) if (t->itemID == id) { f (*t); return; } }
template <typename F> void onPlugin (Session& s, te::EditItemID id, F&& f) { for (auto* t : te::getAllTracks (*s.edit)) for (auto* p : t->pluginList) if (p->itemID == id) { f (*p); return; } }
}

void run (Session& s, const std::vector<Action>& actions, const String& preview)
{
    auto hand = std::make_unique<ByHand>();      /* always one entry, so Ctrl+Z never reaches back past this command */
    auto flip = [&s, &hand] (te::Plugin* p, bool on) { if (p == nullptr) return; const auto id = p->itemID; const bool was = p->isEnabled();
        hand->steps.push_back ({ [&s, id, on] { onPlugin (s, id, [on] (te::Plugin& x) { x.setEnabled (on); }); }, [&s, id, was] { onPlugin (s, id, [was] (te::Plugin& x) { x.setEnabled (was); }); } }); };
    auto& um = s.edit->getUndoManager();
    const auto all = s.tracks(); const auto groups = s.groups();      /* kept: the numbers mean these, whatever the first command moves */
    um.beginNewTransaction (preview.substring (0, 80));
    OneUndoStep one;
    for (auto& a : actions)
    {
        Array<te::AudioTrack*> t; for (int k : a.tracks) if (auto* x = all[k]) t.add (x);
        auto* source = all[a.source];
        switch (a.verb)
        {
            case Verb::group:    s.makeGroup (t, a.text); break;
            case Verb::ungroup:  if (auto* g = groups[a.source]) s.ungroup (*g); break;
            case Verb::duck:
                for (auto* x : t)
                {
                    if (a.duckTo != toTrack) { s.duckTo (*x, a.duckTo == toKick ? PumpPlugin::kick : a.duckTo == toBeat ? PumpPlugin::beat : PumpPlugin::tempo); continue; }
                    s.ensureChannelStrip (x->pluginList);
                    if (auto* c = s.compOf (x)) Session::markComp (*c, Session::drums, jmax (0.5f, Session::compAmount (*c)));      /* (so that undo knows what it was) */
                    s.setSidechain (*x, source);
                }
                break;
            case Verb::unduck:
                for (auto* x : t)
                {
                    flip (s.pumpOf (x), false);
                    if (s.sidechainOf (*x) != nullptr) { s.setSidechain (*x, nullptr); flip (s.compOf (x), false); }      /* its hard setting was only for the ducking */
                }
                break;
            case Verb::mute: case Verb::unmute: for (auto* x : t) { const auto id = x->itemID; const bool on = a.verb == Verb::mute, was = x->isMuted (false); hand->steps.push_back ({ [&s, id, on] { onTrack (s, id, [on] (auto& y) { y.setMute (on); }); }, [&s, id, was] { onTrack (s, id, [was] (auto& y) { y.setMute (was); }); } }); } break;
            case Verb::solo: case Verb::unsolo: for (auto* x : t) { const auto id = x->itemID; const bool on = a.verb == Verb::solo, was = x->isSolo (false); hand->steps.push_back ({ [&s, id, on] { onTrack (s, id, [on] (auto& y) { y.setSolo (on); }); }, [&s, id, was] { onTrack (s, id, [was] (auto& y) { y.setSolo (was); }); } }); } break;
            case Verb::rename:   if (auto* x = t.getFirst()) x->setName (a.text); break;
            case Verb::tempo:    s.setBpm (a.value); break;
            case Verb::reverb:   for (auto* x : t) s.setSendLevel (*x, Session::busReverb, (float) a.value); break;
            case Verb::delay:    for (auto* x : t) s.setSendLevel (*x, Session::busDelay, (float) a.value); break;
            case Verb::effect:
                for (auto& list : { s.swtdEffects(), s.otherEffects() })
                {
                    bool found = false;
                    for (auto& d : list) if (d.name == a.text && Session::noteFxKind (d) < 0) { for (auto* x : t) s.addEffect (*x, d); found = true; break; }
                    if (found) break;
                }
                break;
            case Verb::volume:
                for (auto* x : t) if (auto* v = x->getVolumePlugin())
                {
                    const auto id = x->itemID; const float was = v->getVolumeDb(), to = jlimit (-60.0f, 6.0f, (a.text == "by" ? was : 0.0f) + (float) a.value);
                    auto put = [&s, id] (float db) { onTrack (s, id, [db] (auto& y) { if (auto* w = y.getVolumePlugin()) w->setVolumeDb (db); }); };
                    hand->steps.push_back ({ [put, to] { put (to); }, [put, was] { put (was); } });
                }
                break;
            case Verb::pan:      for (auto* x : t) if (auto* v = x->getVolumePlugin())
                {
                    const auto id = x->itemID; const float was = v->getPan(), to = (float) a.value;
                    auto put = [&s, id] (float p) { onTrack (s, id, [p] (auto& y) { if (auto* w = y.getVolumePlugin()) w->setPan (p); }); };
                    hand->steps.push_back ({ [put, to] { put (to); }, [put, was] { put (was); } });
                }
                break;
            case Verb::select:   s.selectTrack (t.getFirst()); break;
            case Verb::remove:   for (auto* x : t) s.deleteTrack (x); break;
            case Verb::newAudio: case Verb::newSynth:
                if (auto* x = a.verb == Verb::newAudio ? s.addAudioTrack() : s.addTrack (nullptr)) { if (a.text.isNotEmpty()) x->setName (a.text); s.selectTrack (x); }
                break;
            case Verb::assist:   break;      /* (the window opens its card: MainView::openPalette) */
            case Verb::idea:     s.makeIdea (a.text, (int) (Time::currentTimeMillis() / 1000 % 9973)); break;
        }
    }
    um.perform (hand.release());
    /* a new instrument still settles for a moment (its knobs, CHORD MODE): that belongs to this step, too */
    bool made = false; for (auto& a : actions) made = made || a.verb == Verb::idea || a.verb == Verb::newSynth || a.verb == Verb::newAudio || a.verb == Verb::effect;
    if (! made) um.beginNewTransaction();
    s.say (preview + "   (Ctrl+Z takes it back)");
    s.changed();
}
}
