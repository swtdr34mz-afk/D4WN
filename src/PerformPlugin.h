/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* PERFORM on the master bus, before mastering (see PerformFx.h). Three hands can hold an effect: the mouse on a field of the LIVE
 * stage (it may let go by itself on a beat), a controller's pad, and the stage's GRID. The grid runs here, on the audio's own time. */
#pragma once
#include "Common.h"
#include "PerformFx.h"
#include "StageGrid.h"
#include "ChordMode.h"

class PerformPlugin : public te::Plugin
{
public:
    static constexpr int numFx = PerformFx::numFx, numBanks = 4;
    explicit PerformPlugin (te::PluginCreationInfo info) : te::Plugin (info) { readGrid(); }
    ~PerformPlugin() override { notifyListenersOfDeletion(); }
    static const char* getPluginName() { return "D4WN Perform"; }
    static inline const char* xmlTypeName = "d4wnPerform";
    String getName() const override { return "PERFORM"; }
    String getPluginType() override { return xmlTypeName; }
    String getShortName (int) override { return "PERF"; }
    String getSelectableDescription() override { return "D4WN performance effects"; }
    int getNumOutputChannelsGivenInputs (int n) override { return jmin (n, 2); }
    te::Plugin::BusLayout getBusses() const override { return te::Plugin::BusLayout::singleStereoInOut(); }
    void initialise (const te::PluginInitialisationInfo& info) override { rate = info.sampleRate; fx.prepare (info.sampleRate); }
    void deinitialise() override {}
    void reset() override { fx.reset(); }

    void applyToBuffer (const te::PluginRenderContext& fc) override
    {
        if (fc.destBuffer == nullptr) return;
        const double bpm = songBpm().load(), perSample = bpm / 60.0 / jmax (8000.0, rate);
        fx.bpm = (float) bpm;
        const double bar = SongBars::get().at (songBeatAt (fc.editTime.getStart().inSeconds())).second; fx.bar = (float) bar;
        /* the stage's own beat: it goes on when the song goes round its loop (and when it stands still), always on the song's bars */
        if (fc.isPlaying)
        {
            const double song = songBeatAt (fc.editTime.getStart().inSeconds());
            if (! wasPlaying) now = song;
            else if (songLoops.load()) now += std::remainder (song - now, bar);
            else if (const double d = song - now; std::abs (d) < 0.5) now = song;
            else { now = song; for (auto& u : until) if (const double x = u.load(); x > 0) u = jmax (1.0e-3, x + d); }    /* jumped to another place */
        }
        wasPlaying = fc.isPlaying;
        const SpinLock::ScopedTryLockType l (lock);
        const bool free = l.isLocked(), grid = free && gridOn.load() && fc.isPlaying;       /* just being repainted: all stays as it is */
        const auto& g = grids[(size_t) jlimit (0, numBanks - 1, bank.load())];
        float* ch[2] = { fc.destBuffer->getWritePointer (0, fc.bufferStartSample),
                         fc.destBuffer->getWritePointer (jmin (1, fc.destBuffer->getNumChannels() - 1), fc.bufferStartSample) };
        const int channels = jmin (2, fc.destBuffer->getNumChannels());
        bool ends = false; for (auto& u : until) ends = ends || u.load() > 0;
        const int part = (grid && ! g.blocks.empty()) || ends ? 64 : fc.bufferNumSamples;
        for (int at = 0; at < fc.bufferNumSamples; at += part)
        {
            const int n = jmin (part, fc.bufferNumSamples - at);
            if (free) hold (now, grid ? &g : nullptr);
            float* c[2] = { ch[0] + at, ch[1] + at };
            fx.process (c, channels, n);
            now += perSample * n;
        }
        beat = now;
        /* what the LIVE page draws: the mix as it is right now */
        int w = scopeAt.load (std::memory_order_relaxed);
        for (int i = 0; i < fc.bufferNumSamples; ++i) scope[(size_t) (w = (w + 1) % scopeSize)].store ((ch[0][i] + ch[1][i]) * 0.5f, std::memory_order_relaxed);
        scopeAt.store (w, std::memory_order_release);
        blocks.fetch_add (1);
    }

    /* the grids as the song keeps them (after loading, painting, UNDO) */
    static inline const Identifier gridID { "stageGrid" }, onID { "stageOn" }, bankID { "stageBank" };
    /* another time signature: as many bars as before, of the new length */
    void scaleGrids (double from, double to, UndoManager* um)
    {
        if (std::abs (from - to) < 1.0e-6 || state[gridID].toString().isEmpty()) return;
        auto t = StringArray::fromTokens (state[gridID].toString(), "|", "");
        for (auto& x : t) if (x.isNotEmpty())
        {
            auto g = StageGrid::read (x.toStdString(), numFx);
            g.length = jmin (64.0, jmax (1.0, std::round (g.length / from)) * to);
            x = String (g.text());
        }
        state.setProperty (gridID, t.joinIntoString ("|"), um);
    }
    void readGrid()
    {
        const auto t = StringArray::fromTokens (state[gridID].toString(), "|", "");
        std::array<StageGrid, numBanks> n;
        for (int i = 0; i < numBanks; ++i) n[(size_t) i] = StageGrid::read (t[i].toStdString(), numFx);
        { const SpinLock::ScopedLockType l (lock); std::swap (grids, n); }
        gridOn = (bool) state.getProperty (onID, false); bank = (int) state.getProperty (bankID, 0);
    }
    void valueTreePropertyChanged (ValueTree& v, const Identifier& id) override { te::Plugin::valueTreePropertyChanged (v, id); if (v == state && (id == gridID || id == onID || id == bankID)) readGrid(); }
    void restorePluginStateFromValueTree (const ValueTree& v) override { te::copyValueTree (state, v, nullptr); readGrid(); }

    PerformFx fx;
    /* the mouse: where it is, and the beat it lets go by itself (0: when you do) */
    std::atomic<bool> uiHeld[numFx] {}; std::atomic<float> uiX[numFx] {}, uiY[numFx] {}; std::atomic<double> until[numFx] {};
    std::atomic<bool> songLoops { false };
    std::atomic<bool> gridOn { false }; std::atomic<int> bank { 0 };
    std::atomic<bool> gridHeld[numFx] {}; std::atomic<float> gridX[numFx] {}, gridY[numFx] {};     /* what the grid does now, to be drawn */
    std::atomic<double> beat { 0 };
    static constexpr int scopeSize = 4096;
    std::array<std::atomic<float>, scopeSize> scope {}; std::atomic<int> scopeAt { 0 }, blocks { 0 };

private:
    void hold (double at, const StageGrid* g)
    {
        auto& sh = chordmode::Shared::get();
        const double pos = g != nullptr ? at - std::floor (at / g->length) * g->length : 0;
        for (int i = 0; i < numFx; ++i)
        {
            if (const double u = until[i].load(); u > 0 && at >= u) { until[i] = 0; uiHeld[i] = false; }
            const bool ui = uiHeld[i].load(), pad = sh.padHeld[(size_t) i].load();
            const int b = g != nullptr ? g->at (i, pos) : -1;
            if (b >= 0)
            {
                const auto& k = g->blocks[(size_t) b]; const float t = (float) jlimit (0.0, 1.0, (pos - k.start) / k.len);
                gridX[i] = k.x0 + (k.x1 - k.x0) * t; gridY[i] = k.y0 + (k.y1 - k.y0) * t;
                if (last[i] >= 0 && last[i] != b) fx.again[i] = true;       /* block after block: it starts anew */
            }
            last[i] = b; gridHeld[i] = b >= 0;
            if (ui) { fx.px[i] = uiX[i].load(); fx.py[i] = uiY[i].load(); } else if (b >= 0) { fx.px[i] = gridX[i].load(); fx.py[i] = gridY[i].load(); }
            fx.play[i] = ui || b >= 0;
            fx.held[i] = ui || b >= 0 || pad;                                /* mouse, grid or controller */
        }
    }
    SpinLock lock; std::array<StageGrid, numBanks> grids;
    double rate = 44100, now = 0; bool wasPlaying = false; int last[numFx] {};
};
