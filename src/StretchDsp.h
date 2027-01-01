/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* D4WN's own time stretch for recordings: longer or shorter, the pitch stays, and every hit lands exactly where it belongs.
   The engine's (SoundTouch) looks for a place that fits and takes it: a snare came up to 40 ms early, and a hit between two
   windows could get lost. Here the hits are found first. Each one is played as it was recorded, at its exact place, and only
   the sound between two hits is made longer or shorter, in windows that are laid on each other where the waves fit.
   No JUCE in here: tests/stretch_test.cpp */
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <functional>
#include <vector>
#include "Onsets.h"

namespace stretch
{
/* this much of the recording (frames s0 to s1) becomes that much sound (o0 to o1) */
struct Piece { double o0 = 0, o1 = 0, s0 = 0, s1 = 0; };
using Read = std::function<void (int64_t at, int n, float* const* to)>;      /* n frames; silence where there is nothing */
using Write = std::function<bool (const float* const* x, int n)>;            /* false: stop */

/* where it bangs, to the sample: where the wave really starts to move */
inline std::vector<int> hits (const float* x, int n, double sr, float sensitivity = 0.5f)
{
    std::vector<int> out; if (n < 512) return out;
    const int hop = std::max (64, (int) (sr * 0.005));
    for (int o : kit::onsets (x, n, sr, sensitivity))
    {
        const int a = std::max (0, o - hop), e = std::min (n, o + 3 * hop); float top = 0; for (int i = a; i < e; ++i) top = std::max (top, std::abs (x[i]));
        if (top < 0.003f) continue;
        int i = a; while (i < e && std::abs (x[i]) < top * 0.2f) ++i;
        if (out.empty() || i > out.back() + hop) out.push_back (i);
    }
    return out;
}

class Renderer
{
public:
    Renderer (Read r, int channels, double rate) : read (std::move (r)), chans (std::max (1, channels)), sr (rate), pre ((int) (rate * 0.004)) { tape.resize ((size_t) chans); for (auto& t : tape) t.assign ((size_t) window, 0.0f); }

    /* `bangs`: the hits of the recording in frames, in order */
    bool run (const std::vector<Piece>& pieces, const std::vector<double>& bangs, int64_t total, const Write& write)
    {
        std::vector<Cell> cells; const double apart = 0.03 * sr;
        for (auto& p : pieces)
        {
            if (p.o1 - p.o0 < 1.0 || p.s1 - p.s0 < 1.0 || p.o0 >= (double) total) continue;
            const double per = (p.o1 - p.o0) / (p.s1 - p.s0); double lastO = p.o0, lastS = p.s0;
            cells.push_back ({ (int64_t) std::llround (p.o0), (int64_t) std::llround (p.s0), (int64_t) std::llround (p.s1) });
            for (auto it = std::lower_bound (bangs.begin(), bangs.end(), p.s0 + apart); it != bangs.end() && *it < p.s1 - apart; ++it)
            {
                const double o = p.o0 + (*it - p.s0) * per; if (o - lastO < apart || p.o1 - o < apart || *it - lastS < apart) continue;
                cells.back().e = (int64_t) std::llround (*it); cells.push_back ({ (int64_t) std::llround (o), (int64_t) std::llround (*it), (int64_t) std::llround (p.s1) }); lastO = o; lastS = *it;
            }
        }
        for (size_t i = 1; i < cells.size();)      /* (too close together for a fade: one part) */
            if (cells[i].o - cells[i - 1].o < 3 * pre || (i + 1 == cells.size() && (int64_t) pieces.back().o1 - cells[i].o < 3 * pre)) { if (cells[i].s >= cells[i - 1].s) cells[i - 1].e = std::max (cells[i - 1].e, cells[i].e); cells.erase (cells.begin() + (std::ptrdiff_t) i); } else ++i;
        out = &write; tail.clear(); done = 0; ok = true; hold.assign ((size_t) chans, {});
        if (cells.empty()) { silence (total); return flush(); }
        if (cells.front().o > 0) { silence (cells.front().o); }
        for (size_t i = 0; i < cells.size() && ok; ++i)
        {
            const bool first = i == 0; const int64_t end = std::min (total, i + 1 < cells.size() ? cells[i + 1].o : (int64_t) std::llround (std::max (pieces.back().o1, (double) cells[i].o + 1.0)));
            const int lead = first ? 0 : pre; const int64_t length = end - cells[i].o + lead; if (length < 1) continue;
            cell (cells[i].s - lead, cells[i].e, length, lead, i + 1 < cells.size());
        }
        if (! tail.empty()) { emit (tail); tail.clear(); }
        if (done < total) silence (total - done);
        return flush();
    }

private:
    struct Cell { int64_t o, s, e; };
    static constexpr int window = 1 << 18;
    Read read; const int chans; const double sr; const int pre; const Write* out = nullptr; bool ok = true; int64_t done = 0;
    std::vector<std::vector<float>> tape, tail, hold; int64_t tapeAt = -1;      /* (a window of the recording; what the next part is faded over; what goes out next) */

    const float* at (int ch, int64_t pos, int n)
    {
        if (tapeAt < 0 || pos < tapeStart || pos + n > tapeStart + window)
        {
            tapeStart = pos - window / 8; tapeAt = 0; std::vector<float*> to; for (auto& t : tape) { std::fill (t.begin(), t.end(), 0.0f); to.push_back (t.data()); }
            read (tapeStart, window, to.data());
        }
        return tape[(size_t) ch].data() + (pos - tapeStart);
    }
    int64_t tapeStart = 0;

    void emit (const std::vector<std::vector<float>>& x, int from = 0, int n = -1)
    {
        if (n < 0) n = (int) x[0].size() - from;
        for (int c = 0; c < chans; ++c) hold[(size_t) c].insert (hold[(size_t) c].end(), x[(size_t) c].begin() + from, x[(size_t) c].begin() + from + n);
        done += n; if ((int) hold[0].size() >= 8192) flush();
    }
    bool flush()
    {
        if (ok && ! hold[0].empty()) { std::vector<const float*> p; for (auto& h : hold) p.push_back (h.data()); ok = (*out) (p.data(), (int) hold[0].size()); }
        for (auto& h : hold) h.clear();
        return ok;
    }
    void silence (int64_t n) { std::vector<std::vector<float>> z ((size_t) chans, std::vector<float> (4096, 0.0f)); while (n > 0 && ok) { const int k = (int) std::min<int64_t> (n, 4096); emit (z, 0, k); n -= k; } }

    /* one part, from s on: `length` frames of sound, and nothing of the recording from `e` on (there the next hit begins). Its first `lead`
       frames are faded over the end of the part before; its own last ones are kept for the next, when there is one */
    void cell (int64_t s, int64_t e, int64_t length, int lead, bool more)
    {
        int64_t left = length; bool begin = true;
        auto give = [&] (std::vector<std::vector<float>>& b) {
            int from = 0; const int n = (int) b[0].size();
            if (begin && lead > 0 && ! tail.empty())
            {
                const int k = std::min ({ lead, n, (int) tail[0].size() });
                for (int c = 0; c < chans; ++c) for (int i = 0; i < k; ++i) { const float w = ((float) i + 0.5f) / (float) k; auto& v = b[(size_t) c][(size_t) i]; v = tail[(size_t) c][(size_t) i] * (1.0f - w) + v * w; }
            }
            begin = false; tail.clear(); left -= n;
            if (more && left < pre)      /* the end of it waits for the next part */
            {
                const int keep = std::min<int> (n, pre - (int) left); from = n - keep;
                if (held.empty()) held.assign ((size_t) chans, {});
                for (int c = 0; c < chans; ++c) held[(size_t) c].insert (held[(size_t) c].end(), b[(size_t) c].begin() + from, b[(size_t) c].end());
                emit (b, 0, from);
            }
            else emit (b); };
        held.clear();
        auto copy = [&] (int64_t from, int64_t n) {
            while (n > 0 && ok) { const int k = (int) std::min<int64_t> (n, 8192); std::vector<std::vector<float>> b ((size_t) chans); for (int c = 0; c < chans; ++c) { const auto* x = at (c, from, k); b[(size_t) c].assign (x, x + k); } give (b); from += k; n -= k; } };

        const int64_t have = e - s;
        if (std::abs (length - have) <= 2) { copy (s, length); tail = held; return; }
        /* the hit itself, as it is */
        const int64_t attack = std::min<int64_t> ({ (int64_t) (0.045 * sr) + lead, length / 2, have / 2 }); copy (s, attack);
        int64_t flow = s + attack, o = attack; const double R = (double) (e - flow), Q = (double) (length - attack); const int64_t lowest = s + attack / 2;
        const int H = (int) std::min (0.030 * sr, R / 4.0), D = (int) std::min (0.014 * sr, R / 4.0);
        std::vector<std::vector<float>> b ((size_t) chans);
        if (H < 48)      /* hardly anything there to work with: it dies away */
        {
            const int n = (int) (length - o), fade = std::max (1, (int) std::min<double> (R, 0.003 * sr));
            for (int c = 0; c < chans; ++c) { const auto* x = at (c, flow, n); b[(size_t) c].resize ((size_t) n); for (int i = 0; i < n; ++i) { const double to = R - (double) i; b[(size_t) c][(size_t) i] = to <= 0 ? 0.0f : x[i] * (float) std::min (1.0, to / (double) fade); } }
            give (b); tail = held; return;
        }
        while (o < length && ok)
        {
            const int n = (int) std::min<int64_t> (H, length - o);
            const double want = std::min ((double) (s + attack) + (double) (o - attack) * R / Q, (double) (e - 2 * H));
            if (std::abs (want - (double) flow) <= (double) D * 0.5 && flow + n + H <= e) { copy (flow, n); flow += n; o += n; continue; }
            float fit = 0; const int64_t to = seek (flow, (int64_t) want, H, D, lowest, e - 2 * H, fit);
            for (int c = 0; c < chans; ++c)
            {
                const auto* y = at (c, std::min (flow, to), (int) std::abs (flow - to) + H); const auto *f = y + (flow - std::min (flow, to)), *t = y + (to - std::min (flow, to)); b[(size_t) c].resize ((size_t) n);
                for (int i = 0; i < n; ++i)
                {
                    const float w = 0.5f - 0.5f * std::cos (3.14159265f * ((float) i + 0.5f) / (float) n), v = 1.0f - w;
                    b[(size_t) c][(size_t) i] = (f[i] * v + t[i] * w) / std::sqrt (v * v + w * w + 2.0f * v * w * fit);      /* (waves that don't fit would get quieter in the middle) */
                }
            }
            give (b); flow = to + n; o += n;
        }
        tail = held;
    }

    /* near `want`: the place whose wave goes on like the one that is playing */
    int64_t seek (int64_t flow, int64_t want, int H, int D, int64_t lowest, int64_t highest, float& fit)
    {
        int64_t a = std::max (lowest, want - D), z = std::max (a, std::min (highest, want + D)); if (a > highest) a = z = std::max (lowest, highest);
        const int span = (int) (z - a); auto mix = [&] (int64_t pos, int n, std::vector<float>& m) { m.assign ((size_t) n, 0.0f); for (int c = 0; c < std::min (2, chans); ++c) { const auto* x = at (c, pos, n); for (int i = 0; i < n; ++i) m[(size_t) i] += x[i]; } };
        mix (flow, H, ref); mix (a, span + H, area);
        auto like = [&] (int d, int step) { double xy = 0, xx = 1e-9, yy = 1e-9; for (int i = 0; i < H; i += step) { const double p = ref[(size_t) i], q = area[(size_t) (d + i)]; xy += p * q; xx += p * p; yy += q * q; } return xy / std::sqrt (xx * yy); };
        int best = span / 2; double top = -2;
        for (int d = 0; d <= span; d += 4) if (const double v = like (d, 4); v > top) { top = v; best = d; }
        top = -2; const int c0 = best; for (int d = std::max (0, c0 - 4); d <= std::min (span, c0 + 4); ++d) if (const double v = like (d, 1); v > top) { top = v; best = d; }
        fit = (float) std::clamp (top, 0.0, 1.0); return a + best;
    }
    std::vector<float> ref, area; std::vector<std::vector<float>> held;
};
}
