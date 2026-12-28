/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
#include "Match.h"
#include "Session.h"
#include "MasterPlugin.h"

namespace match
{
static const Identifier onID ("d4wnMatch"), dbID ("d4wnMatchDb");

struct Around : te::Plugin::D4wnAround
{
    EffectMatch m;
    te::Plugin& p;
    double rate = 0;
    explicit Around (te::Plugin& pl) : p (pl) {}
    float* ch[8] {}; int num = 0;
    bool channels (const te::PluginRenderContext& c)
    {
        num = c.destBuffer != nullptr ? jmin (8, c.destBuffer->getNumChannels()) : 0;
        for (int i = 0; i < num; ++i) ch[i] = c.destBuffer->getWritePointer (i, c.bufferStartSample);
        return num > 0 && (p.isEnabled() || p.playsOn);      /* switched off: the sound as it came in, that is as loud already */
    }
    void before (const te::PluginRenderContext& c) override { if (channels (c)) m.before (ch, num, c.bufferNumSamples, c.isRendering); }
    void after (const te::PluginRenderContext& c) override { if (channels (c)) m.after (ch, num, c.bufferNumSamples, c.isRendering); }
};

static Around* of (te::Plugin& p) { return static_cast<Around*> (p.d4wnAroundOwner.get()); }
static Around& make (te::Plugin& p, double rate = 0)
{
    if (auto* a = of (p)) return *a;
    auto n = std::make_unique<Around> (p);
    n->rate = rate > 0 ? rate : p.engine.getDeviceManager().getSampleRate();
    n->m.prepare (n->rate);
    auto* a = n.get();
    p.d4wnAroundOwner = std::move (n);
    p.d4wnAround.store (a, std::memory_order_release);
    return *a;
}
static void fromState (te::Plugin& p, Around& a)
{
    if (p.state.hasProperty (dbID)) a.m.setDb ((float) p.state[dbID]);
    a.m.setOn (isOn (p));
    if (p.state.hasProperty (dbID)) a.m.setDb ((float) p.state[dbID]);      /* (switching on asks for a new measurement: not when it is known) */
}

void install()
{
    te::Plugin::d4wnPrepare = [] (te::Plugin& p, double rate) {
        const bool had = of (p) != nullptr;
        if (! isOn (p) && ! had) return;
        auto& a = make (p, rate);
        if (! had) fromState (p, a);
        else if (a.rate != rate) { a.rate = rate; a.m.prepare (rate); }      /* another sample rate: nothing plays right now */
    };
}

bool can (te::Plugin& p) { return ! p.isSynth() && ! Session::isHiddenPlugin (p) && ! Session::isMasteringPlugin (p) && (dynamic_cast<te::ExternalPlugin*> (&p) != nullptr || dynamic_cast<VoiceTunePlugin*> (&p) != nullptr); }
bool isOn (te::Plugin& p) { return (bool) p.state.getProperty (onID, false); }

void set (te::Plugin& p, bool b)
{
    if (b == isOn (p) || ! can (p)) return;
    const OneUndoStep one (p.edit, b ? "MATCH on" : "MATCH off");
    if (b) p.state.removeProperty (dbID, nullptr);
    p.state.setProperty (onID, b, &p.edit.getUndoManager());
    if (b || of (p) != nullptr) make (p).m.setOn (b);
}

void listenAgain (te::Plugin& p) { if (isOn (p)) make (p).m.listen(); }

static void all (te::Edit& e, const std::function<void (te::Plugin&)>& f)
{
    for (auto* t : te::getAllTracks (e)) for (auto* p : t->pluginList) f (*p);
    for (auto* p : e.getMasterPluginList()) f (*p);
}
void listenAgain (te::Edit& e) { all (e, [] (te::Plugin& p) { listenAgain (p); }); }

String words (te::Plugin& p)
{
    if (! isOn (p)) return {};
    auto* a = of (p);
    if (a == nullptr || (! a->m.isSettled() && std::abs (a->m.getDb()) < 0.05f)) return "...";
    const float d = a->m.getDb();
    return (d > 0.05f ? "+" : "") + String (std::abs (d) < 0.05f ? 0.0f : d, 1) + " dB" + (a->m.isSettled() ? "" : " ...");
}

void addTo (PopupMenu& m, te::Plugin::Ptr p, std::function<void()> done)
{
    if (p == nullptr || ! can (*p)) return;
    const bool on = isOn (*p);
    m.addItem ("MATCH: as loud as without it" + (on ? "   " + words (*p) : String()), true, on, [p, on, done] { set (*p, ! on); if (done) done(); });
    if (on) m.addItem ("MATCH: listen again", [p, done] { listenAgain (*p); if (done) done(); });
}

void Tender::tend (te::Edit& e)
{
    std::map<te::EditItemID, Seen> now;
    const bool hand = ModifierKeys::getCurrentModifiersRealtime().isAnyMouseButtonDown();
    all (e, [&] (te::Plugin& p) {
        const bool want = isOn (p);
        auto* a = of (p);
        if (! want && a == nullptr) return;
        if (a == nullptr) { a = &make (p); fromState (p, *a); }
        if (a->m.isOn() != want) fromState (p, *a);             /* UNDO, REDO */
        if (! want) return;
        /* what it found belongs to the song. Not a step of its own to undo */
        if (const float d = a->m.getDb(); a->m.isSettled() && (! p.state.hasProperty (dbID) || std::abs ((float) p.state[dbID] - d) > 0.02f)) p.state.setProperty (dbID, d, nullptr);
        /* a knob: from now on it is another sound. Automation and LFOs don't count, and neither does a knob the plugin keeps moving itself */
        const auto params = p.getAutomatableParameters();
        Seen s;
        if (auto i = seen.find (p.itemID); i != seen.end()) s = std::move (i->second);
        const bool fresh = s.values.size() != (size_t) params.size();
        if (fresh) { s.values.assign ((size_t) params.size(), 0.0f); s.restless.assign ((size_t) params.size(), 0); }
        bool turned = false;
        for (int k = 0; k < params.size(); ++k)
        {
            auto* q = params[k];
            const float v = q->getCurrentValue();
            auto& r = s.restless[(size_t) k];
            const bool moved = ! fresh && std::abs (v - s.values[(size_t) k]) > 1.0e-6f;
            s.values[(size_t) k] = v;
            if (moved && ! hand) r = jmin (100, r + 2); else if (r > 0 && r < 60) --r;
            if (moved && r < 60 && ! q->isAutomationActive()) turned = true;
        }
        if (turned) a->m.listen();
        now[p.itemID] = std::move (s);
    });
    seen = std::move (now);
}
}
