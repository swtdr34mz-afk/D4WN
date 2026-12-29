/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* The engine changes its graph with every little thing (a track picked, a clip moved, a plugin put in). Mostly the sound goes on over it without
 * a seam. Not when a track that was there gets another chain, when a track goes, or when the delays that line up the tracks change: there the
 * old sound and the new one do not meet, a crack. This says when, and the engine then fades over it (tools/engine_patch.cmake, "soft swap"). */
#pragma once
#include "Common.h"
#include "ChordModePlugin.h"
#include "NoteFxPlugin.h"
#include "Monitor.h"
#include "Reference.h"
#include "PerformPlugin.h"
#include "Vca.h"
#include "Safety.h"

namespace softswap
{
/* put in or taken out, these change nothing that is heard (notes only, or a straight wire until it is used) */
inline bool unheard (te::Plugin& p)
{
    return dynamic_cast<ChordModePlugin*> (&p) != nullptr || dynamic_cast<NoteFxPlugin*> (&p) != nullptr || dynamic_cast<MonitorPlugin*> (&p) != nullptr
        || dynamic_cast<ReferencePlugin*> (&p) != nullptr || dynamic_cast<PerformPlugin*> (&p) != nullptr || dynamic_cast<VcaGainPlugin*> (&p) != nullptr
        || dynamic_cast<SafetyPlugin*> (&p) != nullptr || dynamic_cast<te::LevelMeterPlugin*> (&p) != nullptr;
}

struct Chains
{
    std::map<juce::uint64, juce::Array<juce::uint64>> of;      /* track: what the sound goes through */
    double late = 0;                                           /* the latest of them all: everybody else waits as long */
};

inline Chains read (te::Edit& e)
{
    Chains c;
    auto add = [&c] (juce::uint64 id, te::PluginList& l)
    {
        auto& chain = c.of[id]; double late = 0;
        for (auto* p : l) { late += p->getLatencySeconds(); if (! unheard (*p)) chain.add (p->itemID.getRawID()); }
        c.late = jmax (c.late, late);
    };
    for (auto* t : te::getAllTracks (e))
        if (dynamic_cast<te::AudioTrack*> (t) != nullptr || dynamic_cast<te::FolderTrack*> (t) != nullptr) add (t->itemID.getRawID(), t->pluginList);
    add (0, e.getMasterPluginList());
    return c;
}

/* since the last graph of this song */
inline bool wanted (te::Edit& e)
{
    static std::map<te::Edit*, Chains> last;      /* (the message thread only) */
    static std::map<juce::uint64, juce::uint32> born;      /* a track that is just being put together: its chain grows piece by piece, and nothing sounds in it yet */
    const auto time = juce::Time::getMillisecondCounter();
    auto quiet = [&e, time] (juce::uint64 id)
    {
        const auto b = born.find (id);
        if (b == born.end() || time - b->second > 1500) return false;
        for (auto* t : te::getAudioTracks (e)) if (t->itemID.getRawID() == id) return t->getClips().isEmpty();
        return false;
    };
    auto now = read (e);
    const auto it = last.find (&e);
    bool soft = false;
    if (it != last.end())
    {
        soft = std::abs (it->second.late - now.late) > 1.0e-6;
        for (auto& [id, chain] : it->second.of) { const auto n = now.of.find (id); soft = soft || n == now.of.end() || (n->second != chain && ! quiet (id)); }
        for (auto& [id, chain] : now.of) if (it->second.of.count (id) == 0) born[id] = time;
    }
    if (last.size() > 8) last.clear();
    if (born.size() > 500) born.clear();
    last[&e] = std::move (now);
    return soft;
}
}
