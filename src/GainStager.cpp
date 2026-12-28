/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
#include "GainStager.h"
#include "Session.h"

GainStager::GainStager (Session& se) : s (se) {}
GainStager::~GainStager() { stopTimer(); }

void GainStager::lend()
{
    if (! on || s.edit == nullptr) return;
    for (auto* t : s.tracks()) if (! Session::isReturnTrack (*t)) if (auto* e = s.eqOf (t); e != nullptr && ! e->meter.active) e->lendEar();
}

void GainStager::start()
{
    if (s.assist != nullptr) s.assist->cancel();     /* both borrow the EQ */
    stop();
    on = true;
    lend();
    startTimerHz (4);
}

void GainStager::stop()
{
    stopTimer();
    if (! on) return;
    on = false;
    if (s.edit != nullptr) for (auto* t : s.tracks()) if (auto* e = s.eqOf (t)) e->takeEarBack();
}

static te::VolumeAndPanPlugin* faderOf (te::AudioTrack& t) { return t.getVolumePlugin(); }

bool GainStager::mixed() const
{
    for (auto* t : s.tracks()) if (! Session::isReturnTrack (*t)) if (auto* v = faderOf (*t)) if (v->volParam->isAutomationActive() || std::abs (v->getVolumeDb()) > 0.3f) return true;
    return false;
}

GainStager::Plan GainStager::plan (int target, bool keepMix, const Array<te::EditItemID>& leftOut) const
{
    Plan p;
    const float goal = gain::targets[jlimit (0, gain::numTargets - 1, target)];
    bool automated = false;
    for (auto* t : s.tracks()) if (! Session::isReturnTrack (*t)) if (auto* v = faderOf (*t)) automated |= v->volParam->isAutomationActive();
    for (auto* t : s.tracks())
    {
        if (Session::isReturnTrack (*t)) continue;
        auto* e = s.eqOf (t);
        if (e == nullptr) continue;
        Row r;
        r.id = t->itemID; r.name = t->getName(); r.colour = s.colourOf (*t);
        r.in = ! leftOut.contains (t->itemID);
        r.heard = e->meter.heard();
        auto* pre = s.preOf (t);
        r.now = pre != nullptr ? pre->par[PrePlugin::GAIN]->getCurrentValue() : 0.0f;
        auto* v = faderOf (*t);
        if (pre != nullptr && pre->par[PrePlugin::GAIN]->isAutomationActive()) r.why = "its GAIN is automated";
        else if (keepMix && v != nullptr && v->volParam->isAutomationActive()) r.why = "its fader is automated";
        else if (r.in && r.heard.ok())
        {
            r.change = gain::change (r.heard, goal, r.now);
            if (keepMix && v != nullptr && v->getVolumeDb() > -90.0f)
            {
                /* a fader that is automated can't be turned down with the others: then no one goes further than its own fader can follow */
                if (automated) r.change = jmax (r.change, jmin (0.0f, v->getVolumeDb() - gain::topFader));
                r.fader = -r.change;
                p.quieter = jmax (p.quieter, v->getVolumeDb() + r.fader - gain::topFader);
            }
            if (r.change != 0.0f)
                if (auto* c = s.compOf (t); c != nullptr && c->isEnabled()) r.why = "check its COMP";
        }
        if (r.change != 0.0f) ++p.count;
        p.rows.push_back (r);
    }
    if (p.count == 0) p.quieter = 0;
    if (p.quieter < 0.05f) p.quieter = 0;
    if (p.quieter > 0) for (auto& r : p.rows) r.fader -= p.quieter;       /* all of them, also the ones that keep their gain: that is what keeps the mix */
    return p;
}

int GainStager::apply (const Plan& p)
{
    if (p.count == 0) return 0;
    const OneUndoStep one (*s.edit, "AUTO GAIN");
    int n = 0;
    for (auto& r : p.rows)
        for (auto* t : s.tracks())
        {
            if (t->itemID != r.id) continue;
            if (r.change != 0.0f)
                if (auto* pre = s.ensurePre (*t))
                {
                    pre->par[PrePlugin::GAIN]->setParameter (jlimit (-gain::maxGain, gain::maxGain, r.now + r.change), sendNotification);
                    /* a gate behind it opens at the same moment as before */
                    if (auto* g = s.gateOf (t); g != nullptr && t->pluginList.indexOf (g) > t->pluginList.indexOf (pre))
                        g->threshold->setParameter (jlimit (g->threshold->valueRange.start, g->threshold->valueRange.end, g->threshold->getCurrentValue() + r.change), sendNotification);
                    ++n;
                }
            if (r.fader != 0.0f) if (auto* v = faderOf (*t); v != nullptr && v->getVolumeDb() > -90.0f) v->setVolumeDb (jmin (gain::topFader, v->getVolumeDb() + r.fader));
            break;
        }
    match::listenAgain (*s.edit);                    /* the effects get another level now */
    s.changed();
    return n;
}
