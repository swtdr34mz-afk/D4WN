/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* STIMMBRUCH's engine: puts a voice in tune and sings along with it.
 *  - the PITCH of one voice (a difference function on a slower copy, refined at the full rate), with its place in time
 *  - the VOICE is cut into its own periods and these are laid out again closer or wider (PSOLA). The throat stays the
 *    same, so nobody turns into a chipmunk; what has no pitch (s, t, breath) goes through as it is
 *  - TUNE: the nearest note of the scale, pulled there slowly (vibrato and slides live on) or at once (hard)
 *  - HARMONY: up to four more voices made from the same periods, a third, a fifth ... inside the scale, or on the chord
 *  - the KEY from outside (the song), or heard from the voice itself
 * Pure C++ (no engine), so it can be tested on its own. No allocation after prepare(). */
#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace voice
{
enum { MAJOR, MINOR, CHROMATIC, numScales };
constexpr int numHarm = 4;
/* what a harmony voice sings: steps in the scale (7 = an octave), 99 = off, 0 = the same note (a double) */
constexpr int OFF = 99;

inline std::array<bool, 12> maskOf (int key, int scale)
{
    static const int maj[] = { 0, 2, 4, 5, 7, 9, 11 }, mi[] = { 0, 2, 3, 5, 7, 8, 10 };
    std::array<bool, 12> m {};
    if (scale == CHROMATIC) { m.fill (true); return m; }
    for (int s : (scale == MINOR ? mi : maj)) m[(size_t) (((key + s) % 12 + 12) % 12)] = true;
    return m;
}

/* the most likely key of a set of notes (how long each pitch class sounds): 0..11 major, 12..23 minor, -1 = not enough */
inline int keyOf (const std::array<float, 12>& h, float* sure = nullptr)
{
    static const float maj[12] = { 6.35f, 2.23f, 3.48f, 2.33f, 4.38f, 4.09f, 2.52f, 5.19f, 2.39f, 3.66f, 2.29f, 2.88f },
                       mi[12]  = { 6.33f, 2.68f, 3.52f, 5.38f, 2.60f, 3.53f, 2.54f, 4.75f, 3.98f, 2.69f, 3.34f, 3.17f };
    float mean = 0; int used = 0;
    for (float v : h) { mean += v / 12.0f; }
    for (float v : h) if (v > mean * 0.25f) ++used;
    if (sure != nullptr) *sure = 0;
    if (mean <= 0 || used < 3) return -1;
    float best = -2, second = -2; int at = -1;
    for (int k = 0; k < 24; ++k)
    {
        const float* p = k < 12 ? maj : mi;
        float pm = 0; for (int i = 0; i < 12; ++i) pm += p[i] / 12.0f;
        float a = 0, b = 0, c = 0;
        for (int i = 0; i < 12; ++i) { const float x = h[(size_t) ((i + k) % 12)] - mean, y = p[i] - pm; a += x * y; b += x * x; c += y * y; }
        const float r = a / std::sqrt (b * c + 1.0e-12f);
        if (r > best) { second = best; best = r; at = k; } else if (r > second) second = r;
    }
    if (sure != nullptr) *sure = best - second;
    return best > 0.45f ? at : -1;
}

struct Settings
{
    float retune = 0.5f;      /* 0 natural (slow) .. 1 hard (at once) */
    float amount = 1.0f;      /* how far towards the note */
    float throat = 0.0f;      /* semitones: the size of the singer, not the note */
    float lead = 1.0f, harmony = 0.7f;   /* levels */
    float human = 0.4f;       /* the harmony voices: a little late, a little off, as people are */
    float width = 0.7f;
    int steps[numHarm] = { OFF, OFF, OFF, OFF };
    int key = 0, scale = CHROMATIC;
    bool useChord = false; std::array<bool, 12> chord {};   /* the chord that sounds now: the harmony takes its notes */
};

struct Engine
{
    /* ------------------------------------------------------------------------------- setup --- */
    double sr = 48000;
    int hop = 128, dec = 4, maxP = 600, minP = 44, latency = 0;
    void prepare (double rate, double lowestHz)
    {
        sr = rate > 1000 ? rate : 48000;
        dec = std::max (1, (int) std::lround (sr / 12000.0));
        hop = dec * 32;
        maxP = (int) std::ceil (sr / std::clamp (lowestHz, 50.0, 300.0));
        minP = (int) std::floor (sr / 1100.0);
        W = maxP + maxP / 4;
        latency = (int) (maxP * 2.7) + hop + 8;
        const double wc = 2.0 * 3.14159265358979 * std::min (2800.0, sr * 0.2) / sr;
        lpA = (float) (1.0 - std::exp (-wc));
        soft = (float) (1.0 - std::exp (-2.0 * 3.14159265358979 * 5200.0 / sr)); slew = (float) (1.0 / (0.02 * sr));
        reset();
    }
    void reset()
    {
        for (auto& r : in) std::fill (r.begin(), r.end(), 0.0f);
        for (auto& r : out) std::fill (r.begin(), r.end(), 0.0f);
        std::fill (mono.begin(), mono.end(), 0.0f); std::fill (slow.begin(), slow.end(), 0.0f);
        for (auto& q : sung) std::fill (q.begin(), q.end(), 0.0f);
        eLead = 0; contour.fill ({}); marks.fill ({});
        now = latency; done = 0; lpS[0] = lpS[1] = lpS[2] = 0;
        lastSlot = -1; ctlSlot = -1; lastP = 0; nMarks = 0; pushMark (0, maxP / 2);
        cur = -1; corr = corrH = 0; slowM = 0; heard.fill (0); m1 = m2 = 0; wasVoiced = false;
        for (int v = 0; v <= numHarm; ++v) { auto& x = vc[v]; x = {}; x.ts = 1; x.rng = 0x1234567u * (uint32_t) (v + 3) + 77u; }
        fill = 0;
    }

    /* --------------------------------------------------------------------------- the block --- */
    Settings set;
    /* L and R in place; R may be nullptr. on = false: only the delay, so nothing jumps when it is switched */
    void process (float* L, float* R, int n)
    {
        for (int i = 0; i < n; ++i)
        {
            const float l = clean (L[i]), r = R != nullptr ? clean (R[i]) : l;
            const int64_t w = now + fill;
            in[0][ix (w)] = l; in[1][ix (w)] = r;
            const float m = 0.5f * (l + r);
            mono[ix (w)] = m;
            lpS[0] += lpA * (m - lpS[0]); lpS[1] += lpA * (lpS[0] - lpS[1]); lpS[2] += lpA * (lpS[1] - lpS[2]);
            slow[ix (w)] = lpS[2];
            stereo = stereo || std::abs (l - r) > 1.0e-6f;
            const int64_t o = done + fill;
            choir (o);
            L[i] = out[0][ix (o)]; if (R != nullptr) R[i] = out[1][ix (o)]; else L[i] = 0.5f * (out[0][ix (o)] + out[1][ix (o)]);
            out[0][ix (o)] = out[1][ix (o)] = 0;
            if (++fill == hop) { fill = 0; now += hop; done += hop; step(); }
        }
    }
    /* the harmony voices come in here: each as loud as the lead (a voice an octave up would lose its body), softer on top */
    void choir (int64_t o)
    {
        const auto& s = slot (o / hop);
        const float a = 1.0f / (0.06f * (float) sr), d = mono[ix (o)];
        if (s.voiced) eLead += (d * d - eLead) * a;
        for (int v = 0; v < numHarm; ++v)
        {
            auto& x = vc[v + 1];
            const float y0 = sung[v][ix (o)];
            sung[v][ix (o)] = 0;
            if (y0 == 0.0f && x.level == 0.0f && x.lp == 0.0f) continue;
            if (s.voiced) x.e += (y0 * y0 - x.e) * a;
            const float want = std::clamp (std::sqrt ((eLead + 1.0e-9f) / (x.e + 1.0e-9f)), 0.5f, 3.5f);
            x.fit += (want - x.fit) * a * 2.0f;
            const float lv = set.steps[v] == OFF ? 0.0f : set.harmony;
            x.level += (lv - x.level) * slew; if (x.level < 1.0e-5f && lv == 0.0f) x.level = 0;
            x.lp += (y0 - x.lp) * soft; if (std::abs (x.lp) < 1.0e-15f) x.lp = 0;
            const float y = (0.45f * y0 + 0.55f * x.lp) * x.fit * x.level;
            static const float side[numHarm] = { -0.7f, 0.7f, -1.0f, 1.0f };
            const float p = side[v] * std::clamp (set.width, 0.0f, 1.0f);
            if (v < 4 && p != x.pan) { x.pan = p; x.gl = 1.41421f * std::cos (0.785398f * (1 + p)); x.gr = 1.41421f * std::sin (0.785398f * (1 + p)); }
            out[0][ix (o)] += y * x.gl; out[1][ix (o)] += y * x.gr;
        }
    }
    int latencySamples() const { return latency; }

    /* ----------------------------------------------------------------- for the eyes (any thread) --- */
    struct Look { std::atomic<float> sung { 0 }, tuned { 0 }; std::atomic<float> harm[numHarm] {}; std::atomic<int> note { -1 }, heardKey { -1 }; std::atomic<uint32_t> count { 0 }; } look;
    /* the last seconds of sung and tuned notes, for the display: one dot every 10 ms or so */
    struct Dot { std::atomic<float> sung { 0 }, tuned { 0 }; std::atomic<float> harm[numHarm] {}; };
    static constexpr int numDots = 1024;
    std::array<Dot, numDots> dots; std::atomic<uint32_t> dotAt { 0 };
    std::array<float, 12> heard {};      /* how long each note was sung, fading slowly */

private:
    static constexpr int N = 1 << 15;
    static size_t ix (int64_t i) { return (size_t) (i & (N - 1)); }
    static float clean (float x) { return std::isfinite (x) ? std::clamp (x, -8.0f, 8.0f) : 0.0f; }
    std::array<std::vector<float>, 2> in { std::vector<float> (N), std::vector<float> (N) }, out { std::vector<float> (N), std::vector<float> (N) };
    std::vector<float> mono = std::vector<float> (N), slow = std::vector<float> (N);
    int64_t now = 0, done = 0;           /* the next sample in, the next sample out (in the input's time) */
    int fill = 0, W = 700;
    float lpA = 0.3f, lpS[3] {}, soft = 0.5f, slew = 0.001f, eLead = 0;
    std::array<std::vector<float>, numHarm> sung { std::vector<float> (N), std::vector<float> (N), std::vector<float> (N), std::vector<float> (N) };
    bool stereo = false;

    /* ------------------------------------------------------------------------------- pitch --- */
    struct Slot { float period = 0; bool voiced = false; float midi = 0, corr = 0, corrH = 0, harm[numHarm] {}; };
    static constexpr int S = 1024;
    std::array<Slot, S> contour {};
    int64_t lastSlot = -1, ctlSlot = -1;
    float lastP = 0;
    std::array<float, 1024> diff {};
    Slot& slot (int64_t k) { return contour[(size_t) (std::max<int64_t> (0, k) & (S - 1))]; }

    void findPitch()
    {
        const int64_t end = now;                       /* one past the newest */
        const int Wd = W / dec, maxT = std::min ((int) diff.size() - 2, maxP / dec + 1), minT = std::max (2, minP / dec);
        double e = 0;
        for (int j = 0; j < Wd; ++j) { const float x = slow[ix (end - 1 - (int64_t) j * dec)]; e += x * x; }
        e /= Wd;
        float per = 0, bestCost = 9;
        if (e > 1.0e-7)                                /* about -70 dB */
        {
            float sum = 0; diff[0] = 1;
            float a[1024], b[2048];
            for (int j = 0; j < Wd; ++j) a[j] = slow[ix (end - 1 - (int64_t) j * dec)];
            for (int j = 0; j < Wd + maxT + 1 && j < 2048; ++j) b[j] = slow[ix (end - 1 - (int64_t) j * dec)];
            for (int t = 1; t <= maxT; ++t)
            {
                float d = 0;
                const float* c = b + t;
                for (int j = 0; j < Wd; ++j) { const float q = a[j] - c[j]; d += q * q; }
                sum += d;
                diff[(size_t) t] = sum > 1.0e-12f ? d * (float) t / sum : 1.0f;
            }
            const float limit = lastP > 0 ? 0.42f : 0.28f;
            for (int t = minT; t < maxT; ++t)
            {
                const float d = diff[(size_t) t];
                if (d > limit || d > diff[(size_t) t - 1] || d > diff[(size_t) t + 1]) continue;
                float cost = d + 0.035f * std::log2 ((float) t / (float) minT);
                if (lastP > 0) cost += 0.10f * std::min (1.5f, std::abs (std::log2 ((float) (t * dec) / lastP)));
                if (cost < bestCost) { bestCost = cost; per = (float) (t * dec); }
            }
        }
        if (per > 0) per = refine (end, (int) per);
        lastP = per;
        /* it belongs to the middle of what was compared */
        const float tau = per > 0 ? per : (float) maxP * 0.5f;
        const int64_t k = (end - (int64_t) ((float) W + tau) / 2) / hop;
        for (int64_t q = lastSlot + 1; q <= k; ++q)   /* (what is decided stays) */
        { auto& s = slot (q); s = {}; s.period = per; s.voiced = per > 0; }
        lastSlot = std::max (lastSlot, k);
    }

    float refine (int64_t end, int per)
    {
        const int from = std::max (minP / 2, per - dec), to = per + dec;
        float d[2 * 16 + 3]; int n = 0, best = 0;
        const int len = std::min (W, per * 3);
        for (int t = from; t <= to && n < 33; ++t, ++n)
        {
            float s = 0;
            for (int j = 0; j < len; ++j) { const float q = slow[ix (end - 1 - j)] - slow[ix (end - 1 - j - t)]; s += q * q; }
            d[n] = s;
            if (s < d[best]) best = n;
        }
        float at = (float) (from + best);
        if (best > 0 && best < n - 1) { const float a = d[best - 1], b = d[best], c = d[best + 1], q = a - 2 * b + c; if (q > 1.0e-12f) at += 0.5f * (a - c) / q; }
        return at;
    }

    /* ------------------------------------------------------------------ which note, how far --- */
    int cur = -1; float corr = 0, corrH = 0, slowM = 0, m1 = 0, m2 = 0; bool wasVoiced = false;

    int degree (int note, int steps) const   /* so many steps up or down the scale from a note that is in it */
    {
        const auto mk = maskOf (set.key, set.scale);
        if (steps == 0) return note;
        if (set.scale == CHROMATIC)
        {
            static const int up[8] = { 0, 2, 4, 5, 7, 9, 11, 12 };
            const int o = std::abs (steps) / 7, r = std::abs (steps) % 7;
            return note + (steps > 0 ? 1 : -1) * (o * 12 + up[r]);
        }
        int n = note, left = std::abs (steps);
        const int dir = steps > 0 ? 1 : -1;
        for (int g = 0; left > 0 && g < 40; ++g) { n += dir; if (mk[(size_t) ((n % 12 + 12) % 12)]) --left; }
        return n;
    }

    void control (int64_t k)
    {
        auto& s = slot (k);
        const float dt = (float) hop / (float) sr;
        if (! s.voiced)
        {
            wasVoiced = false;
            look.note = -1; look.sung = 0; look.tuned = 0; for (auto& h : look.harm) h = 0;
            look.count.fetch_add (1);
            return;
        }
        float m = 69.0f + 12.0f * std::log2 ((float) sr / s.period / 440.0f);
        if (wasVoiced) { const float med = std::max (std::min (m, m1), std::min (std::max (m, m1), m2)); m2 = m1; m1 = m; m = med; } else m1 = m2 = m;
        s.midi = m;
        if (! wasVoiced || std::abs (m - slowM) > 1.5f) slowM = m;
        slowM += (m - slowM) * std::min (1.0f, dt / 0.030f);
        const auto mk = maskOf (set.key, set.scale);
        int near = -1; float nd = 99;
        for (int n = (int) std::floor (slowM) - 6; n <= (int) std::floor (slowM) + 7; ++n)
            if (mk[(size_t) ((n % 12 + 12) % 12)] && std::abs (slowM - (float) n) < nd) { nd = std::abs (slowM - (float) n); near = n; }
        if (cur < 0 || ! wasVoiced || ! mk[(size_t) ((cur % 12 + 12) % 12)] || std::abs (slowM - (float) cur) > nd + 0.30f) cur = near;
        const float want = (float) cur - m;
        const float x = std::clamp (set.retune, 0.0f, 1.0f), tau = 0.24f * (1.0f - x) * (1.0f - x);
        const float c = tau < 0.0015f ? 1.0f : 1.0f - std::exp (-dt / tau), cH = std::max (c, 1.0f - std::exp (-dt / 0.05f));
        if (! wasVoiced) { corr = want * c; corrH = want; }
        corr += (want - corr) * c; corrH += (want - corrH) * cH;
        s.corr = corr * std::clamp (set.amount, 0.0f, 1.0f);
        s.corrH = corrH;
        heard[(size_t) ((((int) std::lround (m)) % 12 + 12) % 12)] += dt;
        for (auto& h : heard) h *= 1.0f - dt / 40.0f;
        for (int v = 0; v < numHarm; ++v)
        {
            auto& x2 = vc[v + 1];
            if (set.steps[v] == OFF) { look.harm[v] = 0; x2.iv = 0; x2.ivSet = false; continue; }
            int h = degree (cur, set.steps[v]);
            if (set.useChord && set.steps[v] % 7 != 0)   /* the nearest note of the chord, but not the lead's own */
                for (int d = 0; d < 4; ++d)
                {
                    const int a = h - d, b = h + d;
                    auto fits = [&] (int n) { return set.chord[(size_t) ((n % 12 + 12) % 12)] && n != cur; };
                    if (fits (a)) { h = a; break; }
                    if (fits (b)) { h = b; break; }
                }
            const float iv = (float) (h - cur);
            if (! x2.ivSet || ! wasVoiced) { x2.iv = iv; x2.ivSet = true; } else x2.iv += (iv - x2.iv) * std::min (1.0f, dt / 0.018f);
            /* a slow wander of a few cents, each voice its own */
            x2.wphase += dt * (0.6f + 0.23f * (float) v); if (x2.wphase > 1) { x2.wphase -= 1; x2.wA = x2.wB; x2.wB = x2.rnd() * 2 - 1; }
            const float t = x2.wphase, w = x2.wA + (x2.wB - x2.wA) * t * t * (3 - 2 * t);
            s.harm[v] = x2.iv + corrH + 0.14f * std::clamp (set.human, 0.0f, 1.0f) * w;
            look.harm[v] = m + s.harm[v];
        }
        look.sung = m; look.tuned = m + s.corr; look.note = cur; look.count.fetch_add (1);
        wasVoiced = true;
    }

    /* ------------------------------------------------------------- the voice's own periods --- */
    struct Mark { double at = 0; double left = 0; };   /* between two samples: rounded marks would drift, and drift is a wrong note */
    static constexpr int M = 1024;
    std::array<Mark, M> marks {};
    int64_t nMarks = 0;
    void pushMark (double at, double left) { marks[(size_t) (nMarks++ & (M - 1))] = { at, left }; }
    const Mark& mark (int64_t i) const { return marks[(size_t) (std::max<int64_t> (0, i) & (M - 1))]; }

    void findMarks()
    {
        for (int guard = 0; guard < 64; ++guard)
        {
            const Mark last = mark (nMarks - 1);
            const int64_t la = (int64_t) last.at;
            const auto& s = slot (la / hop);
            if (la / hop > lastSlot) return;
            if (! s.voiced)
            {
                const int step = std::min (maxP / 2, (int) (sr * 0.005));
                int64_t at = la + step;
                if (at / hop > lastSlot || at + step > now) return;
                const auto& t = slot (at / hop);
                if (t.voiced && at + (int64_t) t.period < now)   /* a note begins: on its strongest spot */
                {
                    float best = -1; int64_t b = at;
                    for (int64_t q = at - step / 2; q < at + (int64_t) t.period; ++q) { const float v = std::abs (slow[ix (q)]); if (v > best) { best = v; b = q; } }
                    at = b;
                }
                pushMark ((double) at, (double) at - last.at);
                continue;
            }
            const int P = std::max (8, (int) std::lround (s.period)), sway = std::max (2, P / 7), half = P / 3;
            if (la + P + sway + half + 3 >= now) return;
            float best = -9; int64_t b = la + P;
            const int st = std::max (1, P / 64);
            auto like = [&] (int64_t q, float pull = 0.05f) {
                float xy = 0, yy = 1.0e-9f, xx = 1.0e-9f;
                for (int j = -P / 2; j < half; j += st) { const float x = slow[ix (la + j)], y = slow[ix (q + j)]; xy += x * y; yy += y * y; xx += x * x; }
                return xy / std::sqrt (xx * yy) - pull * (float) std::abs ((int) (q - la) - P) / (float) sway;
            };
            for (int64_t q = la + P - sway; q <= la + P + sway; q += st) { const float c = like (q); if (c > best) { best = c; b = q; } }
            if (st > 1) { const int64_t mid = b; for (int64_t q = mid - st + 1; q < mid + st; ++q) { const float c = like (q); if (c > best) { best = c; b = q; } } }
            const float ya = like (b - 1, 0), yb = like (b, 0), yc = like (b + 1, 0), curve = ya - 2 * yb + yc;
            const double part = curve < -1.0e-9f ? std::clamp (0.5 * (double) (ya - yc) / (double) curve, -0.5, 0.5) : 0.0;
            const double to = (double) b + part + (last.at - (double) la);
            pushMark (to, to - last.at);
        }
    }

    /* ------------------------------------------------------------------- laying them out --- */
    struct Voice
    {
        double ts = 0; int64_t m = 0; float iv = 0, wphase = 0, wA = 0, wB = 0, gain = 0; bool ivSet = false; uint32_t rng = 1;
        float e = 0, fit = 1, level = 0, lp = 0, pan = 9, gl = 1, gr = 1;
        float rnd() { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return (float) (rng & 0xffffff) / 16777216.0f; }
    } vc[numHarm + 1];

    static float cubic (const std::vector<float>& r, double p)
    {
        const int64_t i = (int64_t) std::floor (p);
        const float f = (float) (p - (double) i);
        const float b = r[ix (i)];
        if (f < 1.0e-5f) return b;
        if (f > 0.99999f) return r[ix (i + 1)];
        const float a = r[ix (i - 1)], c = r[ix (i + 1)], d = r[ix (i + 2)];
        return b + 0.5f * f * (c - a + f * (2 * a - 5 * b + 4 * c - d + f * (3 * (b - c) + d - a)));
    }

    void grain (const Mark& mk, double right, double ts, float thr, float g, int choirVoice)
    {
        const double lo = mk.left / thr, hi = right / thr;
        const int64_t a = (int64_t) std::ceil (ts - lo), b = (int64_t) std::floor (ts + hi);
        /* the window by a turning pointer, one for each half */
        const double wl = 3.14159265358979 / std::max (1.0, lo), wr = 3.14159265358979 / std::max (1.0, hi);
        for (int64_t i = std::max (a, done); i <= b; ++i)
        {
            const double d = (double) i - ts;
            const float w = 0.5f + 0.5f * (float) std::cos (d < 0 ? d * wl : d * wr);
            const double p = mk.at + d * thr;
            if (choirVoice >= 0) sung[(size_t) choirVoice][ix (i)] += g * w * cubic (mono, p);
            else if (! stereo) { const float x = w * cubic (in[0], p); out[0][ix (i)] += g * x; out[1][ix (i)] += g * x; }
            else { out[0][ix (i)] += g * w * cubic (in[0], p); out[1][ix (i)] += g * w * cubic (in[1], p); }
        }
    }

    void lay (int v)
    {
        auto& x = vc[v];
        const bool harm = v > 0;
        const float human = std::clamp (set.human, 0.0f, 1.0f);
        const double late = harm ? human * sr * (0.006 + 0.0045 * (double) v) : 0.0;
        const bool on = ! harm || (set.steps[v - 1] != OFF && set.harmony > 0.0001f);
        const double until = (double) (done + hop + maxP + 2);
        for (int guard = 0; guard < 200 && x.ts < until; ++guard)
        {
            const double src = x.ts - late;
            /* the last period that begins at or just before this place */
            while (x.m + 2 < nMarks && mark (x.m + 1).at <= src + 0.5) ++x.m;
            if (x.m + 1 >= nMarks) break;
            const Mark mk = mark (x.m);
            const double right = mark (x.m + 1).at - mk.at;
            const auto& s = slot ((int64_t) std::max (0.0, src) / hop);
            const bool sings = slot ((int64_t) mk.at / hop).voiced && s.voiced && s.period > 0;
            if (on)
            {
                float thr = std::pow (2.0f, std::clamp (set.throat, -12.0f, 12.0f) / 12.0f), g = harm ? 1.0f : set.lead;
                if (! sings) { thr = 1; if (harm) g *= 0.28f; }          /* one s is enough for the whole choir */
                float ratio = 1;
                if (sings)
                {
                    const float semis = harm ? s.harm[v - 1] : s.corr;
                    ratio = std::pow (2.0f, std::clamp (semis, -26.0f, 26.0f) / 12.0f);
                    if (harm) thr *= std::pow (2.0f, std::clamp (semis, -12.0f, 12.0f) * (semis > 0 ? 0.22f : 0.08f) / 12.0f);   /* a higher singer is a smaller one */
                    g /= std::sqrt (ratio);
                }
                x.gain += (g - x.gain) * 0.5f;
                grain (mk, right, x.ts, thr, x.gain, harm ? v - 1 : -1);
                if (sings)
                {
                    /* in tune already: period by period as it came, and back onto its own place bit by bit */
                    if (std::abs (ratio - 1.0f) < 1.0e-4f) x.ts += right - 0.05 * (x.ts - late - mk.at);
                    else x.ts += std::max (8.0, (double) s.period / ratio);
                    continue;
                }
            }
            else x.gain = 0;
            /* no pitch here: on to the next period, exactly where it was */
            const double next = mark (x.m + 1).at + late;
            x.ts = next > x.ts + 4 ? next : x.ts + std::max (8.0, right);
        }
    }

    void step()
    {
        findPitch();
        while (ctlSlot < lastSlot)
        {
            control (++ctlSlot);
            if (ctlSlot % std::max (1, (int) (0.010 * sr / hop)) != 0) continue;
            const uint32_t at = dotAt.load (std::memory_order_relaxed);
            auto& d = dots[at % numDots];
            d.sung = look.sung.load(); d.tuned = look.tuned.load();
            for (int v = 0; v < numHarm; ++v) d.harm[v] = look.harm[v].load();
            dotAt.store (at + 1, std::memory_order_release);
        }
        findMarks();
        for (int v = 0; v <= numHarm; ++v) lay (v);
    }
};
} // namespace voice
