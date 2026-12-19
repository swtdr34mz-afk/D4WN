/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The hologram's director: still when stopped, moving on play, dancing harder with more drums, glitch on stop,
   clips that end on bar lines, idle scenes only when nobody is busy. */
#include "../src/ui/HoloDirector.h"
#include <cstdio>
static int fails = 0;
#define CHECK(c, what) do { if (! (c)) { std::printf ("FAIL: %s\n", what); ++fails; } } while (0)

int main()
{
    using namespace holo;
    std::vector<ClipInfo> clips;
    const int pools[] = { idleScene | calm, dance | wild, dance | wild, calm, calm | groove, dance, groove, idleScene | calm, groove,
                          dance, idleScene | calm, calm, groove, idleScene | groove, wild | dance, groove, idleScene };
    const double secs[] = { 3, 15, 15, 15, 15, 15, 15, 15, 15, 15, 7, 7, 7, 7, 7, 7, 3 };
    for (int i = 0; i < 17; ++i) clips.push_back ({ pools[i], secs[i] });

    Director d; d.setClips (clips);
    DirectorIn in; in.bpm = 120;
    double playStart = 0;
    auto run = [&] (double ms, bool playing, int energy, double input = 60000) {
        in.nowMs = ms; in.playing = playing; in.energy = energy; in.msSinceInput = input;
        if (playing) in.beat = (ms - playStart) / 500.0;   /* 120 BPM */
        return d.tick (in);
    };

    /* stopped and busy: she stands */
    for (double t = 0; t < 60000; t += 40) CHECK (run (t, false, 0, 1000).clip == -1, "stopped while the user works: still");

    /* play without drums: she moves at once, calm or groove */
    playStart = 60000;
    auto o = run (60000, true, 0);
    CHECK (o.clip >= 0 && ! o.glitch, "play: she moves right away, no glitch from standing");
    CHECK ((clips[(size_t) o.clip].pool & (calm | groove)) != 0, "no drums: calm or groove");

    /* every clip ends on a bar line; the next starts there without a glitch */
    int changes = 0, glitches = 0, last = o.clip;
    for (double t = 60000; t < 120000; t += 20)
    {
        auto r = run (t, true, 0);
        if (r.glitch) ++glitches;
        if (r.clip != last) { ++changes; const double b = in.beat; CHECK (std::abs (b / 4.0 - std::round (b / 4.0)) < 0.06, "a new clip starts on a bar line"); last = r.clip; }
    }
    CHECK (changes >= 3 && glitches == 0, "clips follow each other seamlessly while the energy stays");

    /* a busy beat comes in: at the next bar line she switches to dancing (with a glitch) */
    bool sw = false;
    for (double t = 120000; t < 126000; t += 20)
    {
        auto r = run (t, true, 3);
        if ((clips[(size_t) r.clip].pool & (dance | wild)) != 0) { sw = true; CHECK (in.beat - (120000 - playStart) / 500.0 <= 4.05, "within a bar"); break; }
    }
    CHECK (sw, "more drums cut over to dancing within a bar");

    /* stop: glitch, still */
    o = run (130000, false, 3);
    CHECK (o.glitch && o.clip == -1, "stop: glitch and she stands");

    /* stopped, nobody clicking: now and then an idle scene, at her own pace, ending in the still pose */
    int scenes = 0; last = -1;
    for (double t = 130000; t < 330000; t += 40)
    {
        auto r = run (t, false, 0, 60000);
        if (r.clip >= 0 && last < 0) { ++scenes; CHECK ((clips[(size_t) r.clip].pool & idleScene) != 0, "idle: only idle scenes"); }
        CHECK (! r.glitch, "idle scenes come and go without a cut");
        last = r.clip;
    }
    std::printf ("idle scenes in 200 s: %d\n", scenes);
    CHECK (scenes >= 3 && scenes <= 10, "idle scenes now and then, not all the time");

    /* the stretch stays natural: 75 %..134 % of the clip's own length */
    for (double bpm : { 70.0, 95.0, 120.0, 140.0, 174.0 })
        for (double s : { 3.0, 7.0, 15.0 })
        {
            const double b = Director::beatsFor (s, bpm, 0), nat = s * bpm / 60.0;
            CHECK (b / nat >= 0.74 && b / nat <= 1.35 && std::fmod (b, 4.0) == 0.0, "stretch within limits, ends on a bar");
        }
    if (fails == 0) std::printf ("holo: all good\n");
    return fails ? 1 : 0;
}
