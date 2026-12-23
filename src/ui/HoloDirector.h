/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* The hologram's director: Dawn's clips, cut together live to the song like a music video.
 *
 *   stopped        she stands still (the still picture); after a while without a click she does something now
 *                  and then (turns, waves, fixes her hair) - a whole clip from its start, at her own pace, so it
 *                  begins and ends in her standing pose without a seam
 *   playing        a live edit: every take enters a clip somewhere in the middle (5 s in, half way, 2 s before the
 *                  middle ...), runs for a few bars and ends with a hologram glitch on a bar line; the next take is
 *                  another clip, entered somewhere else
 *   stop           a glitch, and she stands still
 *
 * How long a take runs is not "few drums = long, many drums = short". The director keeps a mood for a while -
 *   flow    long takes (4..8 bars, at least ~10 s)
 *   normal  2..4 bars
 *   frenzy  1..2 bars
 * - and picks the next mood by how much is going on (drums, tempo), but never only by that: a busy fast beat can
 * still get a long flowing take, an ambient track mostly flows, and now and then a surprise long take or a sudden
 * quick cut. A slow tempo counts as calmer (an ambient track with full drums should not flicker), and every take
 * is at least ~1.6 s long however fast the song is. Her clips play near their own speed, a little faster on fast
 * songs, a little slower on slow ones, and a take never runs past the end of its clip.
 *
 * Pure C++ so the tests can drive it without a window. */
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace holo
{
    enum Pool : int { idleScene = 1, calm = 2, groove = 4, dance = 8, wild = 16,
                      ownPose = 32 };   /* a flag: the clip does not begin and end standing (seen from the side ...): a glitch brings her in and out */

    struct ClipInfo { int pool = 0; double seconds = 1.0; };

    struct DirectorIn
    {
        double nowMs = 0;
        bool playing = false;
        double beat = 0, bpm = 120;   /* beat: a counter that only runs forward while playing */
        int energy = 0;               /* 0 no drums, 1 a few, 2 a beat, 3 a busy beat */
        double msSinceInput = 0;      /* since the user last clicked */
    };

    struct DirectorOut
    {
        int clip = -1;                /* -1: the still picture */
        double pos = 0;               /* 0..1 through the clip */
        bool glitch = false;          /* a cut happened on this tick: show the glitch */
    };

    enum Mood { flow, normal, frenzy };

    class Director
    {
    public:
        void setClips (std::vector<ClipInfo> c) { clips = std::move (c); }
        void seed (uint32_t s) { rng = s ? s : 1; }
        void idleSoon (double nowMs) { nextIdleAt = nowMs + 2000.0; }

        DirectorOut tick (const DirectorIn& in)
        {
            DirectorOut out;
            if (clips.empty()) { cur = -1; return out; }
            const double bpm = std::clamp (in.bpm, 40.0, 300.0);

            if (in.playing)
            {
                if (! wasPlaying || ! live)
                {
                    /* play: she starts right away, somewhere in the middle of a clip - a glitch takes her there */
                    out.glitch = true;
                    moodEnd = -1;
                    startTake (in, bpm, true);
                }
                else
                {
                    /* her clip runs on at its own pace (a little faster on fast songs), wherever the tempo goes */
                    const double db = std::max (0.0, in.beat - lastBeat);
                    clipSec += db * 60.0 / bpm * rate;
                    const double len = clips[(size_t) cur].seconds;
                    /* much busier drums all of a sudden: cut at the next bar line instead of waiting */
                    if (in.energy >= takeEnergy + 2 && cutBeat - in.beat > 4.0)
                        cutBeat = std::ceil (in.beat / 4.0 - 1e-9) * 4.0;
                    if (in.beat >= cutBeat - 1e-6 || clipSec >= len - 0.05)
                    {
                        out.glitch = true;
                        startTake (in, bpm, false);
                    }
                }
                lastBeat = in.beat;
            }
            else
            {
                if (wasPlaying && cur >= 0) { cur = -1; out.glitch = true; nextIdleAt = in.nowMs + idleGap(); }
                live = false;
                if (cur >= 0)
                {
                    clipSec = (in.nowMs - startMs) / 1000.0;
                    if (clipSec >= clips[(size_t) cur].seconds) { out.glitch = (clips[(size_t) cur].pool & ownPose) != 0; cur = -1; nextIdleAt = in.nowMs + idleGap(); }   /* ends standing: no cut */
                }
                if (nextIdleAt < 0) nextIdleAt = in.nowMs + idleGap();
                if (cur < 0 && in.nowMs >= nextIdleAt)
                {
                    if (in.msSinceInput > 8000.0)   /* not while someone is busy */
                    {
                        cur = pick (idleScene);
                        startMs = in.nowMs;
                        clipSec = 0;
                        out.glitch = (clips[(size_t) cur].pool & ownPose) != 0;
                    }
                    else nextIdleAt = in.nowMs + 4000.0;
                }
            }
            wasPlaying = in.playing;

            out.clip = cur;
            if (cur >= 0) out.pos = std::clamp (clipSec / clips[(size_t) cur].seconds, 0.0, 1.0);
            return out;
        }

        /* how much is going on: the drums, minus for a slow tempo (ambient), plus a little for a fast one */
        static double intensity (int energy, double bpm)
        {
            double i = (double) energy;
            if (bpm < 90.0) i -= 1.0 + (90.0 - bpm) / 30.0;
            else if (bpm > 128.0) i += std::min (0.75, (bpm - 128.0) / 40.0);
            return std::clamp (i, -1.0, 3.75);
        }

        /* the pools she draws from at this energy */
        static int poolFor (int energy) { return energy <= 0 ? (calm | groove) : energy == 1 ? (groove | dance) : energy == 2 ? dance : (wild | dance); }

        int current() const { return cur; }
        Mood mood() const { return moodNow; }
        double takeBars() const { return takeLenBars; }
        double entrySec() const { return entry; }

    private:
        std::vector<ClipInfo> clips;
        std::vector<int> recent;
        uint32_t rng = 0x9e3779b9u;
        int cur = -1, takeEnergy = 0, sameMoodCount = 0;
        bool wasPlaying = false, live = false;
        double lastBeat = 0, cutBeat = 0, clipSec = 0, rate = 1, entry = 0, startMs = 0, nextIdleAt = -1, moodEnd = -1, takeLenBars = 0;
        Mood moodNow = normal;

        uint32_t next() { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; }
        double uni() { return (double) (next() & 0xffffff) / 16777216.0; }
        double idleGap() { return 22000.0 + 26000.0 * uni(); }   /* 22..48 s between scenes */

        int pick (int poolMask)
        {
            std::vector<int> c;
            for (int i = 0; i < (int) clips.size(); ++i)
                if ((clips[(size_t) i].pool & poolMask) && std::find (recent.begin(), recent.end(), i) == recent.end()) c.push_back (i);
            if (c.empty())
            {
                for (int i = 0; i < (int) clips.size(); ++i)
                    if ((clips[(size_t) i].pool & poolMask) && (recent.empty() || i != recent.back())) c.push_back (i);
                if (c.empty()) for (int i = 0; i < (int) clips.size(); ++i) if (clips[(size_t) i].pool & poolMask) c.push_back (i);
            }
            if (c.empty()) c.push_back ((int) (next() % clips.size()));
            const int k = c[(size_t) (next() % c.size())];
            recent.push_back (k);
            if (recent.size() > 4) recent.erase (recent.begin());
            return k;
        }

        void newMood (double inten, double beatNow)
        {
            /* the weights move with how much is going on - but every mood stays possible */
            double wf, wn, wz;
            if (inten < 0.5)       { wf = 0.75; wn = 0.22; wz = 0.03; }
            else if (inten < 1.5)  { wf = 0.45; wn = 0.42; wz = 0.13; }
            else if (inten < 2.5)  { wf = 0.25; wn = 0.47; wz = 0.28; }
            else                   { wf = 0.16; wn = 0.40; wz = 0.44; }
            const double r = uni() * (wf + wn + wz);
            Mood m = r < wf ? flow : r < wf + wn ? normal : frenzy;
            /* not the same mood four times in a row (unless the music clearly asks for it) */
            const double wm = m == flow ? wf : m == normal ? wn : wz;
            if (m == moodNow && sameMoodCount >= 2 && wm < 0.6) m = (Mood) ((m + 1 + (int) (next() % 2)) % 3);
            sameMoodCount = m == moodNow ? sameMoodCount + 1 : 0;
            moodNow = m;
            moodEnd = std::ceil (beatNow / 4.0) * 4.0 + 4.0 * (8.0 + (double) (next() % 9));   /* 8..16 bars */
        }

        void startTake (const DirectorIn& in, double bpm, bool first)
        {
            const double inten = intensity (in.energy, bpm);
            if (moodEnd < 0 || in.beat >= moodEnd) newMood (inten, in.beat);

            /* which pool: the one for the drums, sometimes one step calmer or wilder - a surprise */
            int e = in.energy;
            const double sr = uni();
            if (sr < 0.12) e = std::max (0, e - 1); else if (sr > 0.9) e = std::min (3, e + 1);
            if (bpm < 85.0 && e > 1) e = 1;   /* ambient: no wild clips, whatever the drums */
            cur = pick (poolFor (e));
            takeEnergy = in.energy;
            const double len = clips[(size_t) cur].seconds;

            /* her pace: her own, a touch faster on fast songs, slower on slow ones */
            rate = std::clamp (bpm / 118.0, 0.75, 1.3);
            const double barSec = 4.0 * 60.0 / bpm;

            /* how many bars this take gets */
            double bars;
            const double u = uni();
            switch (moodNow)
            {
                case flow:   bars = u < 0.4 ? 4 : u < 0.75 ? 6 : 8; bars = std::max (bars, std::ceil (10.0 / barSec)); break;
                case frenzy: bars = u < 0.6 ? 1 : 2; break;
                default:     bars = u < 0.35 ? 2 : u < 0.7 ? 3 : 4; break;
            }
            if (uni() < 0.12) bars = std::max (bars, std::ceil ((9.0 + 4.0 * uni()) / barSec));   /* a surprise long take */
            else if (moodNow != frenzy && uni() < 0.07) bars = 1;                                   /* a surprise quick cut */
            while (bars * barSec < 1.6) bars += 1;                                                  /* never a flicker */

            /* where she enters: mostly 5 s in, often half way, sometimes 2 s in, 2 s before half way, 5 s before the end */
            const double v = uni();
            double at = v < 0.34 ? 5.0 : v < 0.58 ? len * 0.5 : v < 0.73 ? 2.0 : v < 0.88 ? len * 0.5 - 2.0 : len - 5.0;
            at += (uni() - 0.5) * 1.0;
            /* the cut lands on a bar line: the first take (from play) runs to the next bar line and then its bars */
            const double barStart = first ? std::ceil (in.beat / 4.0 - 1e-9) * 4.0 : std::round (in.beat / 4.0) * 4.0;
            cutBeat = barStart + 4.0 * (first ? bars - 1.0 : bars);
            while (cutBeat - in.beat < 1.6 / barSec * 4.0) cutBeat += 4.0;
            /* the take has to fit into the clip */
            auto need = [&] { return (cutBeat - in.beat) * 60.0 / bpm * rate; };
            while (need() > len - 0.6 && cutBeat - 4.0 - in.beat >= 1.6 / barSec * 4.0) cutBeat -= 4.0;
            at = std::clamp (at, 0.3, std::max (0.3, len - need() - 0.3));
            entry = at;
            clipSec = at;
            bars = std::round ((cutBeat - in.beat) / 4.0);
            takeLenBars = bars;
            live = true;
        }
    };
}
