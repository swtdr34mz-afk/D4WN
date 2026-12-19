/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* The hologram's director: which of her clips plays when, and how fast.
 *
 * Every clip starts and ends in her standing pose (the picture she shows when nothing plays), so one clip can
 * follow another, or the still picture, without a seam. The director only cuts in the middle of a clip when it
 * has to (stop, a jump in the song, a lot more drums), and every such cut is a hologram glitch.
 *
 *   stopped            she stands still; after a while without a click she does something now and then
 *                      (turns, fixes her hair, waves) at her own pace, then stands again
 *   play, no drums     she moves: calm sways and grooves
 *   a few drums        grooves
 *   a beat             she dances
 *   a busy beat        she dances hard
 *   stop               glitch - she stands still
 *
 * While the song plays every clip is stretched a little (within 25 %) so that it ends exactly on a bar line:
 * her moves follow the tempo, and the next clip starts on the one.
 * Pure C++ so the tests can drive it without a window. */
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace holo
{
    enum Pool : int { idleScene = 1, calm = 2, groove = 4, dance = 8, wild = 16 };

    struct ClipInfo { int pool = 0; double seconds = 1.0; };

    struct DirectorIn
    {
        double nowMs = 0;
        bool playing = false;
        double beat = 0, bpm = 120;
        int energy = 0;               /* 0 no drums, 1 a few, 2 a beat, 3 a busy beat */
        double msSinceInput = 0;      /* since the user last clicked or typed */
    };

    struct DirectorOut
    {
        int clip = -1;                /* -1: the still picture */
        double pos = 0;               /* 0..1 through the clip */
        bool glitch = false;          /* a cut happened on this tick: show the glitch */
    };

    class Director
    {
    public:
        void setClips (std::vector<ClipInfo> c) { clips = std::move (c); }
        void seed (uint32_t s) { rng = s ? s : 1; }

        DirectorOut tick (const DirectorIn& in)
        {
            DirectorOut out;
            if (clips.empty()) { cur = -1; return out; }

            if (in.playing)
            {
                const int want = poolFor (in.energy);
                if (! wasPlaying)
                {
                    /* play: she starts moving right away (from the still pose, or out of an idle scene with a glitch) */
                    out.glitch = cur >= 0;
                    startBeatClip (pick (want), in);
                }
                else if (cur < 0 || ! beatMode)
                    startBeatClip (pick (want), in), out.glitch = true;
                else
                {
                    const double p = (in.beat - startBeat) / lenBeats;
                    const bool jumped = in.beat < startBeat - 0.01 || p > 1.5;
                    if (jumped) { startBeatClip (pick (want), in); out.glitch = true; }
                    else if (p >= 1.0)
                    {
                        /* the clip ended on a bar line in the standing pose: the next one starts there, no cut */
                        startBeatClip (pick (want), in, endBeat);
                    }
                    else if (in.energy > energyAtStart + 0 && poolRank (want) > poolRank (clips[(size_t) cur].pool) && energyUpAt < 0)
                        energyUpAt = std::ceil (in.beat / 4.0) * 4.0;      /* more drums: cut over at the next bar line */
                    if (energyUpAt >= 0 && in.beat >= energyUpAt)
                    {
                        startBeatClip (pick (want), in);
                        out.glitch = true;
                    }
                }
                lastEnergy = in.energy;
            }
            else
            {
                if (wasPlaying && cur >= 0) { cur = -1; out.glitch = true; nextIdleAt = in.nowMs + idleGap(); }   /* stop: glitch, she stands */
                if (cur >= 0 && ! beatMode)
                {
                    const double p = (in.nowMs - startMs) / lenMs;
                    if (p >= 1.0) { cur = -1; nextIdleAt = in.nowMs + idleGap(); }   /* the scene ends standing: no cut */
                }
                if (nextIdleAt < 0) nextIdleAt = in.nowMs + idleGap();
                if (cur < 0 && in.nowMs >= nextIdleAt)
                {
                    if (in.msSinceInput > 8000.0)   /* not while someone is busy clicking */
                    {
                        cur = pick (idleScene);
                        beatMode = false;
                        startMs = in.nowMs;
                        lenMs = clips[(size_t) cur].seconds * 1000.0;
                    }
                    else nextIdleAt = in.nowMs + 4000.0;
                }
            }
            wasPlaying = in.playing;

            out.clip = cur;
            if (cur >= 0)
                out.pos = beatMode ? std::clamp ((in.beat - startBeat) / lenBeats, 0.0, 1.0)
                                   : std::clamp ((in.nowMs - startMs) / lenMs, 0.0, 1.0);
            return out;
        }

        static int poolFor (int energy) { return energy <= 0 ? (calm | groove) : energy == 1 ? groove : energy == 2 ? dance : (wild | dance); }
        /* how much she moves, for "more drums means more dancing" */
        static int poolRank (int pool) { return (pool & wild) ? 4 : (pool & dance) ? 3 : (pool & groove) ? 2 : 1; }

        /* the beats a clip gets at this tempo: its own length, rounded so it ends on a bar line */
        static double beatsFor (double seconds, double bpm, double startBeat)
        {
            const double natural = seconds * bpm / 60.0;
            double end = std::round ((startBeat + natural) / 4.0) * 4.0;
            while (end - startBeat < natural * 0.75) end += 4.0;
            while (end - startBeat > natural * 1.34 && end - 4.0 - startBeat >= natural * 0.75) end -= 4.0;
            return end - startBeat;
        }

        int current() const { return cur; }
        void idleSoon (double nowMs) { nextIdleAt = nowMs + 2000.0; }

    private:
        std::vector<ClipInfo> clips;
        std::vector<int> recent;
        uint32_t rng = 0x9e3779b9u;
        int cur = -1, lastEnergy = 0, energyAtStart = 0;
        bool beatMode = false, wasPlaying = false;
        double startBeat = 0, lenBeats = 1, endBeat = 0, startMs = 0, lenMs = 1, nextIdleAt = -1, energyUpAt = -1;

        uint32_t next() { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; }
        double idleGap() { return 22000.0 + (double) (next() % 26000); }   /* 22..48 s between scenes */

        int pick (int poolMask)
        {
            std::vector<int> c;
            for (int i = 0; i < (int) clips.size(); ++i)
                if ((clips[(size_t) i].pool & poolMask) && std::find (recent.begin(), recent.end(), i) == recent.end()) c.push_back (i);
            if (c.empty()) { recent.clear(); for (int i = 0; i < (int) clips.size(); ++i) if (clips[(size_t) i].pool & poolMask) c.push_back (i); }
            if (c.empty()) c.push_back (0);
            const int k = c[(size_t) (next() % c.size())];
            recent.push_back (k);
            if (recent.size() > 3) recent.erase (recent.begin());
            return k;
        }

        void startBeatClip (int k, const DirectorIn& in, double at = -1)
        {
            cur = k;
            beatMode = true;
            startBeat = at >= 0 ? at : in.beat;
            lenBeats = beatsFor (clips[(size_t) k].seconds, std::max (40.0, in.bpm), startBeat);
            endBeat = startBeat + lenBeats;
            energyAtStart = in.energy;
            energyUpAt = -1;
        }
    };
}
