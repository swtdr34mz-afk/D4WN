/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* ASSIST's ear: keeps a few seconds of one channel in memory while the song plays. The audio thread writes, the
 * message thread starts it, watches the progress and takes the recording away when it is done. Waits for the first
 * sound, leaves out long silence. Costs nothing while it is off. */
#pragma once
#include <atomic>
#include <cmath>
#include <vector>
#include <algorithm>

struct ChannelListen
{
    static constexpr double wantSeconds = 8.0, maxSeconds = 30.0;
    static constexpr int numBars = 40;
    std::atomic<bool> active { false }, done { false };
    std::atomic<float> heard { 0.0f };          /* seconds with sound so far */
    std::atomic<float> bars[numBars] {};        /* the loudest peak in each part of the 8 seconds, for the picture */
    std::atomic<bool> passThrough { false };    /* the EQ itself was off: it does nothing but listen */

    /* message thread, only while not active */
    void start (double sampleRate, bool pass)
    {
        rate = sampleRate; passThrough = pass;
        l.assign ((size_t) (rate * maxSeconds), 0.0f); r = l;
        pos = 0; blockLen = 0; blockPeak = 0; quiet = 0; active_ = 0;
        for (auto& b : bars) b = 0.0f;
        heard = 0.0f; done = false;
        active.store (true, std::memory_order_release);
    }
    /* message thread: stop listening. The buffers stay until the next start or take(), the audio thread may still be
       inside push() for this one block */
    void stop() { active = false; passThrough = false; }
    /* message thread, once `done`: the audio thread has let go of the buffers by then */
    void take (std::vector<float>& left, std::vector<float>& right)
    {
        const size_t n = (size_t) pos;
        l.resize (n); r.resize (n);
        left = std::move (l); right = std::move (r);
        l = {}; r = {};
    }
    double sampleRate() const { return rate; }

    /* audio thread */
    void push (const float* L, const float* R, int n, double sr)
    {
        if (done.load (std::memory_order_relaxed)) return;
        if (sr != rate) { finish(); return; }                     /* the sound card changed on the way */
        const int cap = (int) l.size(), hundred = (int) (0.1 * rate);
        for (int i = 0; i < n; ++i)
        {
            blockPeak = std::max (blockPeak, std::max (std::abs (L[i]), std::abs (R[i])));
            if (pos < cap && (pos > 0 || blockPeak > 0.003f) && quiet < 15) { l[(size_t) pos] = L[i]; r[(size_t) pos] = R[i]; ++pos; }
            if (++blockLen >= hundred)
            {
                if (blockPeak > 0.003f) { active_ += 0.1; quiet = 0; heard = (float) active_; }
                else ++quiet;                                     /* after 1.5 s of silence it waits */
                const int bar = std::min (numBars - 1, (int) (active_ / wantSeconds * numBars));
                bars[bar] = std::max (bars[bar].load(), blockPeak);
                blockLen = 0; blockPeak = 0;
                if (active_ >= wantSeconds || pos >= cap) { finish(); return; }
            }
        }
    }

private:
    void finish() { active.store (false); done.store (true, std::memory_order_release); }
    std::vector<float> l, r;
    double rate = 48000, active_ = 0;
    int pos = 0, blockLen = 0, quiet = 0;
    float blockPeak = 0;
};
