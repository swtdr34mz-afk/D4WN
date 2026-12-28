/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
#include "Assist.h"
#include "Session.h"

static const Identifier onID ("d4wnAssistOn"), kindID ("d4wnAssistKind"), amountID ("d4wnAssistAmount"),
                        resultID ("d4wnAssistResult"), otherID ("d4wnAssistOther");   /* otherID: the settings that are not heard now */

static String pack (std::initializer_list<float> v) { String x; for (float f : v) x << f << " "; return x; }

static String toText (const assist::Result& r)
{
    String x = pack ({ (float) r.kind, r.hp, r.grFull, r.gate ? 1.0f : 0.0f, r.gateDb, r.spread, r.ring ? 1.0f : 0.0f });
    for (int b = 0; b < 4; ++b) x << pack ({ r.freq[b], r.full[b], r.q[b] });
    for (int i = 0; i < assist::Result::steps; ++i) x << pack ({ r.thr[i], r.out[i] });
    return x;
}
static assist::Result fromText (const String& text)
{
    assist::Result r;
    auto v = StringArray::fromTokens (text.trim(), " ", {});
    if (v.size() != 7 + 12 + 2 * assist::Result::steps) return r;
    int i = 0;
    auto next = [&] { return v[i++].getFloatValue(); };
    r.heard = true;
    r.kind = (int) next(); r.hp = next(); r.grFull = next(); r.gate = next() > 0.5f; r.gateDb = next(); r.spread = next(); r.ring = next() > 0.5f;
    for (int b = 0; b < 4; ++b) { r.freq[b] = next(); r.full[b] = next(); r.q[b] = next(); }
    for (int k = 0; k < assist::Result::steps; ++k) { r.thr[k] = next(); r.out[k] = next(); }
    return r;
}

Assistant::Assistant (Session& se) : s (se) {}
Assistant::~Assistant() { *stale = true; }

te::AudioTrack* Assistant::track() const { for (auto* t : s.tracks()) if (t->itemID == who) return t; return nullptr; }

float Assistant::seconds() const { if (auto* t = track()) if (auto* e = s.eqOf (t)) return st == State::idle ? 0.0f : e->listen.heard.load(); return 0.0f; }
float Assistant::bar (int i) const { if (auto* t = track()) if (auto* e = s.eqOf (t)) return e->listen.bars[jlimit (0, ChannelListen::numBars - 1, i)].load(); return 0.0f; }

bool Assistant::used (te::AudioTrack& t) { return t.state.getProperty (otherID).toString().isNotEmpty(); }
bool Assistant::isOn (te::AudioTrack& t) { return used (t) && (bool) t.state.getProperty (onID, false); }
int Assistant::kindOf (te::AudioTrack& t) { return (int) t.state.getProperty (kindID, -1); }
float Assistant::amount (te::AudioTrack& t) { return (float) t.state.getProperty (amountID, 0.5f); }
assist::Result Assistant::resultOf (te::AudioTrack& t) { return fromText (t.state.getProperty (resultID).toString()); }
bool Assistant::heardGood (te::AudioTrack& t) { auto r = resultOf (t); return r.heard && r.good(); }

int Assistant::guessKind (te::AudioTrack& t) const
{
    if (const int k = kindOf (t); k >= 0) return k;
    if (&t == s.beatTrack()) return assist::drums;
    const String n = t.getName().toLowerCase();
    auto has = [&n] (std::initializer_list<const char*> w) { for (auto* x : w) if (n.contains (x)) return true; return false; };
    if (has ({ "voc", "vox", "voice", "sing", "rap" })) return assist::vocals;
    if (has ({ "bass", "sub" })) return assist::bass;
    if (has ({ "git", "guit", "gtr" })) return assist::guitar;
    if (has ({ "drum", "beat", "kick", "snare", "hat", "perc" })) return assist::drums;
    return Session::isInstrumentTrack (t) ? assist::synth : assist::vocals;
}

void Assistant::listen (te::AudioTrack& t, int k)
{
    cancel();
    if (s.gain != nullptr) s.gain->stop();          /* both borrow the EQ */
    s.ensureChannelStrip (t.pluginList);
    auto* eq = s.eqOf (&t);
    if (eq == nullptr) return;
    problem = {};
    who = t.itemID; kind = k; patience = 0;
    /* an EQ that is off is not asked by the engine: on for the time being, letting everything through untouched */
    wasOff = ! eq->isEnabled();
    const double sr = s.engine.getDeviceManager().getSampleRate();
    eq->listen.start (sr > 0 ? sr : 48000.0, wasOff);
    if (wasOff) eq->state.setProperty (te::IDs::enabled, true, nullptr);
    st = State::listening;
    startTimerHz (20);
    if (onChange) onChange();
}

void Assistant::endListening()
{
    if (auto* t = track())
        if (auto* eq = s.eqOf (t))
        {
            eq->listen.active = false;
            if (wasOff) eq->state.setProperty (te::IDs::enabled, false, nullptr);
            Thread::sleep (25);                       /* the audio thread finishes the block it is in */
            eq->listen.stop();
        }
    wasOff = false;
}

void Assistant::cancel()
{
    if (st == State::idle) return;
    if (st == State::listening) endListening();
    *stale = true;
    stale = std::make_shared<std::atomic<bool>> (false);
    st = State::idle;
    stopTimer();
    if (onChange) onChange();
}

void Assistant::forget() { cancel(); problem = {}; who = {}; }

void Assistant::timerCallback()
{
    auto* t = track();
    auto* eq = t != nullptr ? s.eqOf (t) : nullptr;
    if (eq == nullptr) { *stale = true; stale = std::make_shared<std::atomic<bool>> (false); st = State::idle; wasOff = false; stopTimer(); if (onChange) onChange(); return; }
    if (st != State::listening) return;
    if (! eq->listen.done) return;
    std::vector<float> l, r;
    eq->listen.take (l, r);
    const double sr = eq->listen.sampleRate();
    const bool console = eq->isConsole();
    const bool mayGate = ! Session::isInstrumentTrack (*t) && t != s.beatTrack();
    endListening();
    st = State::thinking;
    if (onChange) onChange();
    auto old = stale;
    Thread::launch ([this, old, l = std::move (l), r = std::move (r), sr, k = kind, console, mayGate]
    {
        auto res = assist::suggestChannel (l, r, sr, k, console, mayGate);
        MessageManager::callAsync ([this, old, res] {
            if (*old) return;                         /* cancelled, another song, or D4WN is closing */
            st = State::idle;
            stopTimer();
            if (auto* tr = track())
            {
                if (res.heard) apply (*tr, res, 0.5f);
                else problem = "That was too quiet or too short. Play a loud part and try again.";
            }
            if (onChange) onChange();
        });
    });
}

/* every value ASSIST may touch, as text */
String Assistant::snapshot (te::AudioTrack& t) const
{
    String x;
    if (auto* e = s.eqOf (&t))
    {
        x << pack ({ e->isEnabled() ? 1.0f : 0.0f, e->hpFreq->getCurrentValue() });
        for (auto* p : { e->loFreq.get(), e->loGain.get(), e->loQ.get(), e->midFreq1.get(), e->midGain1.get(), e->midQ1.get(),
                         e->midFreq2.get(), e->midGain2.get(), e->midQ2.get(), e->hiFreq.get(), e->hiGain.get(), e->hiQ.get() })
            x << pack ({ p->getCurrentValue() });
    }
    if (auto* c = s.compOf (&t))
        x << pack ({ c->isEnabled() ? 1.0f : 0.0f, (float) Session::compType (*c), Session::compAmount (*c), c->thresholdGain.getCurrentValue(), c->ratio.getCurrentValue(),
                     c->attackMs.getCurrentValue(), c->releaseMs.getCurrentValue(), c->outputDb.getCurrentValue() });
    if (auto* g = s.gateOf (&t)) x << pack ({ g->isEnabled() ? 1.0f : 0.0f, g->threshold->getCurrentValue() });
    else x << "0 -45 ";
    return x;
}

static void put (te::AutomatableParameter& p, float v) { if (std::abs (p.getCurrentValue() - v) > 1.0e-6f) p.setParameter (v, sendNotification); }

void Assistant::restore (te::AudioTrack& t, const String& text)
{
    auto v = StringArray::fromTokens (text.trim(), " ", {});
    if (v.size() != 14 + 8 + 2) return;
    int i = 0;
    auto next = [&] { return v[i++].getFloatValue(); };
    if (auto* e = s.eqOf (&t))
    {
        const bool on = next() > 0.5f;
        put (*e->hpFreq, next());
        for (auto* p : { e->loFreq.get(), e->loGain.get(), e->loQ.get(), e->midFreq1.get(), e->midGain1.get(), e->midQ1.get(),
                         e->midFreq2.get(), e->midGain2.get(), e->midQ2.get(), e->hiFreq.get(), e->hiGain.get(), e->hiQ.get() })
        {
            const float x = next();
            if (e->followOf ((i - 3) / 3) == 0) put (*p, x);      /* a band that goes along with the note is yours, ASSIST leaves it alone */
        }
        if (e->isEnabled() != on) e->setEnabled (on);
    }
    i = 14;
    auto* c = s.compOf (&t);
    if (c != nullptr && s.sidechainOf (t) == nullptr)
    {
        const bool on = next() > 0.5f;
        const int type = (int) next(); const float amt = next();
        Session::markComp (*c, type, amt);
        put (c->thresholdGain.getParameter(), next()); put (c->ratio.getParameter(), next());
        put (c->attackMs.getParameter(), next()); put (c->releaseMs.getParameter(), next()); put (c->outputDb.getParameter(), next());
        if (c->isEnabled() != on) c->setEnabled (on);
    }
    i = 22;
    const bool gateOn = next() > 0.5f; const float thr = next();
    if (auto* g = gateOn ? s.ensureGate (t) : s.gateOf (&t))
    {
        put (*g->threshold, thr);
        if (g->isEnabled() != gateOn) g->setEnabled (gateOn);
    }
}

void Assistant::write (te::AudioTrack& t, const assist::Settings& x)
{
    if (auto* e = s.eqOf (&t))
    {
        te::AutomatableParameter* p[4][3] = { { e->loFreq.get(), e->loGain.get(), e->loQ.get() }, { e->midFreq1.get(), e->midGain1.get(), e->midQ1.get() },
                                              { e->midFreq2.get(), e->midGain2.get(), e->midQ2.get() }, { e->hiFreq.get(), e->hiGain.get(), e->hiQ.get() } };
        put (*e->hpFreq, x.hp);
        for (int b = 0; b < 4; ++b) if (e->followOf (b) == 0) { put (*p[b][0], x.freq[b]); put (*p[b][1], x.gain[b]); put (*p[b][2], x.q[b]); }
        if (e->isEnabled() != x.eq) e->setEnabled (x.eq);
    }
    auto* c = s.compOf (&t);
    if (c != nullptr && s.sidechainOf (t) == nullptr)      /* a compressor that ducks under another track is left alone */
    {
        const auto& prof = assist::profile (resultOf (t).kind);
        Session::markComp (*c, prof.compType, jlimit (0.0f, 1.0f, -x.thr / Session::compDepth (prof.compType)));
        put (c->ratio.getParameter(), x.ratioInv); put (c->attackMs.getParameter(), x.attack); put (c->releaseMs.getParameter(), x.release);
        put (c->thresholdGain.getParameter(), Decibels::decibelsToGain (x.thr)); put (c->outputDb.getParameter(), x.out);
        if (c->isEnabled() != x.comp) c->setEnabled (x.comp);
    }
    if (auto* g = x.gate ? s.ensureGate (t) : s.gateOf (&t))
    {
        if (x.gate) put (*g->threshold, x.gateDb);
        if (g->isEnabled() != x.gate) g->setEnabled (x.gate);
    }
}

void Assistant::apply (te::AudioTrack& t, const assist::Result& r, float amt)
{
    auto& um = s.edit->getUndoManager();
    um.beginNewTransaction ("ASSIST");
    if (isOn (t)) restore (t, t.state.getProperty (otherID).toString());   /* listened again: from the sound before */
    const String before = snapshot (t);
    t.state.setProperty (kindID, r.kind, &um);
    t.state.setProperty (amountID, amt, &um);
    t.state.setProperty (resultID, toText (r), &um);
    if (r.good()) { t.state.setProperty (onID, false, &um); t.state.setProperty (otherID, "", &um); }   /* nothing to do: the channel keeps its sound */
    else
    {
        t.state.setProperty (otherID, before, &um);
        t.state.setProperty (onID, true, &um);
        write (t, r.at (amt));
    }
    um.beginNewTransaction();
    s.changed();
}

void Assistant::setOn (te::AudioTrack& t, bool on)
{
    if (! used (t) || on == isOn (t)) return;
    auto& um = s.edit->getUndoManager();
    um.beginNewTransaction (on ? "ASSIST on" : "ASSIST off");
    const String now = snapshot (t), other = t.state.getProperty (otherID).toString();
    restore (t, other);
    t.state.setProperty (otherID, now, &um);
    t.state.setProperty (onID, on, &um);
    um.beginNewTransaction();
    s.changed();
}

void Assistant::setAmount (te::AudioTrack& t, float a, bool newStep)
{
    if (! used (t)) return;
    if (! isOn (t)) setOn (t, true);
    auto& um = s.edit->getUndoManager();
    if (newStep) um.beginNewTransaction ("ASSIST amount");
    a = jlimit (0.0f, 1.0f, a);
    t.state.setProperty (amountID, a, &um);
    write (t, resultOf (t).at (a));
}
