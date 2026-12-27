/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Dawn's director: a live edit to the song - takes that enter her clips in the middle, cut on bar lines with a
   glitch, with moods instead of "more drums = more cuts"; still when stopped, idle scenes when nobody clicks. */
#include "../src/ui/HoloDirector.h"
#include <cstdio>
#include <map>
#include <string>
static int fails = 0;
#define CHECK(c, what) do { if (! (c)) { std::printf ("FAIL: %s\n", what); ++fails; } } while (0)

using namespace holo;

struct Stats { int takes = 0; double sumSec = 0, minSec = 1e9, maxSec = 0; std::map<int, int> bars; int longTakes = 0; int offBar = 0; int entryAtZero = 0; double maxPos = 0; std::map<int, int> entries; };

static Stats run (Director& d, double bpm, int energy, double minutes, uint32_t seed)
{
    d.seed (seed);
    Stats st;
    DirectorIn in; in.bpm = bpm; in.energy = energy; in.playing = true;
    double lastCutT = -1; int lastClip = -2;
    const double step = 1000.0 / 60.0;   /* 60 ticks a second */
    for (double ms = 0; ms < minutes * 60000.0; ms += step)
    {
        in.nowMs = 1e6 + ms;
        in.beat = 0.37 + ms / 60000.0 * bpm;   /* play starts mid-bar */
        auto o = d.tick (in);
        st.maxPos = std::max (st.maxPos, o.pos);
        if (o.glitch)
        {
            const double t = ms / 1000.0;
            if (lastCutT >= 0)
            {
                const double sec = t - lastCutT;
                ++st.takes; st.sumSec += sec; st.minSec = std::min (st.minSec, sec); st.maxSec = std::max (st.maxSec, sec);
                if (sec >= 9.5) ++st.longTakes;
                const double b = in.beat / 4.0;
                if (std::abs (b - std::round (b)) > 0.02) ++st.offBar;
                ++st.bars[(int) std::lround (d.takeBars())];
            }
            if (d.entrySec() < 0.31) ++st.entryAtZero;
            ++st.entries[(int) std::lround (d.entrySec())];
            CHECK (o.clip != lastClip || lastClip < 0, "a cut goes to another clip");
            lastClip = o.clip; lastCutT = t;
        }
    }
    return st;
}

int main()
{
    std::vector<ClipInfo> clips;
    /* the 29 long clips, as in the pack: idle 1, calm 2, groove 4, dance 8, wild 16 */
    const int pools[] = { 8 | 16, 8 | 16, 1 | 2, 2 | 4, 8, 4, 1 | 2, 4, 8, 8 | 16, 4, 4, 8, 1 | 4 | 8, 2 | 4, 1 | 2, 4 | 8, 8 | 16,
                          1 | 2, 1 | 2 | 32, 1 | 2, 1 | 2 | 4,   /* the four quiet poses, one of them from the side */
                          1 | 2, 1 | 2, 1 | 2, 1 | 2, 1 | 2 | 4, 1 | 2 | 4, 1 | 2 };   /* and seven more */
    for (int p : pools) clips.push_back ({ p, 15.0 });

    {   /* stopped, busy: still; play: at once, mid-clip, with a glitch */
        Director d; d.setClips (clips);
        DirectorIn in; in.bpm = 120;
        for (double t = 0; t < 30000; t += 40) { in.nowMs = t; in.msSinceInput = 1000; CHECK (d.tick (in).clip == -1, "stopped and busy: still"); }
        in.playing = true; in.energy = 2; in.nowMs = 30000; in.beat = 0.5;
        auto o = d.tick (in);
        CHECK (o.clip >= 0 && o.glitch, "play: a glitch, she dances at once");
        CHECK (d.entrySec() > 1.0, "play: she enters a clip in the middle, not at its start");
        in.playing = false; in.nowMs = 31000;
        o = d.tick (in);
        CHECK (o.glitch && o.clip == -1, "stop: glitch, she stands");
        int scenes = 0, last = -1, sides = 0;
        for (double t = 31000; t < 2031000; t += 40)
        {
            in.nowMs = t; in.msSinceInput = 60000;
            auto r = d.tick (in);
            if (r.clip >= 0 && last < 0) { ++scenes; CHECK ((clips[(size_t) r.clip].pool & idleScene) != 0, "idle: only idle scenes"); CHECK (r.pos < 0.05, "an idle scene starts at its beginning (standing)"); }
            const int moved = r.clip >= 0 ? r.clip : last;
            const bool side = r.clip != last && moved >= 0 && (clips[(size_t) moved].pool & ownPose) != 0;
            CHECK (r.glitch == side, "idle scenes come and go without a cut, only a pose of its own with one");
            if (side) ++sides;
            last = r.clip;
        }
        std::printf ("idle scenes in 2000 s: %d (cuts %d)\n", scenes, sides);
        CHECK (scenes >= 25 && scenes <= 65 && sides >= 2, "idle scenes now and then, the side pose among them");
    }

    const struct { const char* name; double bpm; int energy; } cases[] = {
        { "techno 128, busy beat", 128, 3 }, { "house 122, a beat", 122, 2 }, { "hip hop 90, a few drums", 90, 1 },
        { "play, no drums 120", 120, 0 }, { "ambient 72, busy drums", 72, 3 }, { "dnb 174, busy", 174, 3 } };
    std::map<std::string, double> avg;
    for (auto& c : cases)
    {
        Stats s {};
        for (uint32_t seed = 1; seed <= 6; ++seed)
        {
            Director fresh; fresh.setClips (clips);
            auto r = run (fresh, c.bpm, c.energy, 10.0, seed * 7919u);
            s.takes += r.takes; s.sumSec += r.sumSec; s.minSec = std::min (s.minSec, r.minSec); s.maxSec = std::max (s.maxSec, r.maxSec);
            s.longTakes += r.longTakes; s.offBar += r.offBar; s.maxPos = std::max (s.maxPos, r.maxPos);
            for (auto& [k, v] : r.bars) s.bars[k] += v;
            for (auto& [k, v] : r.entries) s.entries[k] += v;
        }
        const double mean = s.sumSec / std::max (1, s.takes);
        avg[c.name] = mean;
        std::printf ("%-26s takes %4d  mean %5.1f s  min %4.1f  max %5.1f  long %3d (%2.0f%%)  bars:", c.name, s.takes, mean, s.minSec, s.maxSec,
                     s.longTakes, 100.0 * s.longTakes / std::max (1, s.takes));
        for (auto& [k, v] : s.bars) std::printf (" %d:%d", k, v);
        std::printf ("  entries at %d spots\n", (int) s.entries.size());
        CHECK (s.offBar == 0, "every cut lands on a bar line");
        CHECK (s.minSec >= 1.55, "no take shorter than ~1.6 s");
        CHECK (s.maxPos <= 1.0, "a take never runs past the end of its clip");
        CHECK (s.longTakes > 0, "even here, now and then a long take of ~10 s");
        CHECK (s.entries.size() >= 5, "she enters her clips at many different spots");
    }
    CHECK (avg["techno 128, busy beat"] < avg["house 122, a beat"] + 1.0, "busier: a little more cutting");
    CHECK (avg["ambient 72, busy drums"] > avg["techno 128, busy beat"] * 1.5, "ambient with drums: calm, long takes");
    CHECK (avg["play, no drums 120"] > avg["techno 128, busy beat"] * 1.5, "no drums: flowing");
    if (fails == 0) std::printf ("holo: all good\n");
    return fails ? 1 : 0;
}
