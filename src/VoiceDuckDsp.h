/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* VOICE DUCK, the sums on their own (test: tests/voiceduck_test.cpp): the ear that knows when somebody talks, and the gain that
 * takes the music down for as long and brings it back slowly. */
#pragma once
#include <algorithm>
#include <cmath>

/* Is somebody talking? The microphone is heard in steps of 20 ms, between 150 Hz and 5 kHz. The quietest step of the last eight
   seconds is the room (everybody breathes in between), a voice is what stands clearly above it: so it works with a microphone that
   is set very low and in a room with a fan, and there is nothing to set. */
struct VoiceEar
{
    float extraDb = 0.0f;               /* more: harder to wake (a loud room, music from speakers) */
    bool talking = false;
    float levelDb = -120.0f, roomDb = -120.0f;

    void prepare (double sampleRate)
    {
        fs = sampleRate > 0 ? sampleRate : 48000.0;
        step = std::max (1, (int) std::lround (0.02 * fs));
        hp = (float) std::exp (-6.283185307 * 150.0 / fs);
        lp = (float) (1.0 - std::exp (-6.283185307 * 5000.0 / fs));
        reset();
    }
    void reset()
    {
        x1 = y1 = x2 = y2 = low = 0.0f; sum = 0.0; at = 0; over = 0; hold = 0; used = 0; bucket = 0; inBucket = 0;
        for (auto& b : room) b = 200.0f;
        talking = false; levelDb = roomDb = -120.0f;
    }
    void listen (const float* x, int n)
    {
        for (int i = 0; i < n; ++i)
        {
            const float v = std::isfinite (x[i]) ? x[i] : 0.0f;
            y1 = hp * (y1 + v - x1); x1 = v;
            y2 = hp * (y2 + y1 - x2); x2 = y1;
            low += lp * (y2 - low);
            sum += (double) low * low;
            if (++at >= step) { hear ((float) (10.0 * std::log10 (sum / step + 1.0e-12))); at = 0; sum = 0.0; }
        }
    }

private:
    static constexpr int numBuckets = 16, stepsPerBucket = 25;         /* 16 x 0.5 s */
    void hear (float db)
    {
        levelDb = db;
        if (inBucket == 0) room[bucket] = 200.0f;
        room[bucket] = std::min (room[bucket], db);
        used = std::max (used, bucket + 1);
        roomDb = 200.0f;
        for (int i = 0; i < used; ++i) roomDb = std::min (roomDb, room[i]);
        if (++inBucket >= stepsPerBucket) { inBucket = 0; bucket = (bucket + 1) % numBuckets; }

        const float open = std::max (std::clamp (roomDb, -90.0f, -30.0f) + 12.0f, -60.0f) + extraDb;
        over = db > open ? over + 1 : 0;
        if (over >= 2) { talking = true; hold = 30; }                  /* 40 ms: a voice, not a click */
        else if (talking && db > open - 5.0f) hold = std::max (hold, 15);
        else if (hold > 0 && --hold == 0) talking = false;             /* 0.6 s: the gaps between words stay down */
    }
    double fs = 48000.0, sum = 0.0;
    float hp = 0, lp = 1, x1 = 0, y1 = 0, x2 = 0, y2 = 0, low = 0;
    int step = 960, at = 0, over = 0, hold = 0, used = 0, bucket = 0, inBucket = 0;
    float room[numBuckets] {};
};

/* down in about a tenth of a second, back in about one second, in decibels: neither is heard as a jump. The state is db = 0, g = 1,
   inc = 0, left = 0; every fader has one of its own (tools/engine_patch.cmake, "voice duck").
   depthDb: how far down, as a positive number; 0 = back up */
template <typename State>
inline void duckGain (State& s, float* const* ch, int nCh, int n, float depthDb, double sampleRate)
{
    const float to = -std::max (0.0f, depthDb);
    if (to == 0.0f && s.db == 0.0f && s.left == 0) return;             /* nobody talks: not one sample is touched */
    constexpr int every = 32;
    const double fs = sampleRate > 0 ? sampleRate : 48000.0;
    const float down = (float) (1.0 - std::exp (-every / (0.045 * fs))), up = (float) (1.0 - std::exp (-every / (0.40 * fs)));
    for (int i = 0; i < n; ++i)
    {
        if (s.left == 0)
        {
            s.db += (to - s.db) * (to < s.db ? down : up);
            if (std::abs (to - s.db) < 0.01f) s.db = to;
            s.inc = (std::pow (10.0f, s.db / 20.0f) - s.g) / (float) every;
            s.left = every;
        }
        s.g += s.inc;
        if (--s.left == 0) { s.g = std::pow (10.0f, s.db / 20.0f); s.inc = 0.0f; }
        for (int c = 0; c < nCh; ++c) ch[c][i] *= s.g;
    }
}
