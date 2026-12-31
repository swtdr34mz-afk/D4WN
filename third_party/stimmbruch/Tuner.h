/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (STIMMBRUCH) */
/* STIMMBRUCH's engine: puts one voice in tune and sings along with it. The plugin and D4WN use this same file.
 *  - PITCH: every millisecond. Candidates from a slower copy, the best way through them (a path, not a guess per moment),
 *    then measured at the full rate, symmetrical round its moment: a glide or a vibrato does not bend the result
 *  - NOTES: STUDIO looks ahead 120 ms and finds the most likely line of notes, so a vibrato or a slide never makes it
 *    flicker between two neighbours. LIVE decides at once
 *  - VIBRATO is found as what it is, a slow wave round the note, and is kept, flattened or made bigger on its own
 *  - the VOICE is cut at its quietest spots, period by period, and laid out again (STUDIO, harmony): the throat stays the
 *    same. LIVE plays it back a touch faster or slower and leaps by whole periods: under a millisecond late
 *  - HARMONY: up to four voices from the same periods, inside the scale, on the chord, or on the keys you play
 * Pure C++, no allocation after prepare(). */
#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>
#include "Bend.h"

namespace voice
{
/* ------------------------------------------------------------------------------------ scales --- */
struct ScaleDef { const char* name; int n; float at[13]; };
inline constexpr ScaleDef kScales[] = {     /* the first three keep their places (D4WN's songs) */
    { "MAJOR", 7, { 0, 2, 4, 5, 7, 9, 11 } },
    { "MINOR", 7, { 0, 2, 3, 5, 7, 8, 10 } },
    { "CHROMATIC", 12, { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 } },
    { "HARMONIC MINOR", 7, { 0, 2, 3, 5, 7, 8, 11 } },
    { "MELODIC MINOR", 7, { 0, 2, 3, 5, 7, 9, 11 } },
    { "DORIAN", 7, { 0, 2, 3, 5, 7, 9, 10 } },
    { "PHRYGIAN", 7, { 0, 1, 3, 5, 7, 8, 10 } },
    { "LYDIAN", 7, { 0, 2, 4, 6, 7, 9, 11 } },
    { "MIXOLYDIAN", 7, { 0, 2, 4, 5, 7, 9, 10 } },
    { "PENTATONIC MAJOR", 5, { 0, 2, 4, 7, 9 } },
    { "PENTATONIC MINOR", 5, { 0, 3, 5, 7, 10 } },
    { "BLUES", 6, { 0, 3, 5, 6, 7, 10 } },
    { "HIJAZ", 7, { 0, 1, 4, 5, 7, 8, 10 } },
    { "RAST", 7, { 0, 2, 3.5f, 5, 7, 9, 10.5f } },
    { "BAYATI", 7, { 0, 1.5f, 3, 5, 7, 8, 10 } },
};
enum { MAJOR, MINOR, CHROMATIC, numScales = (int) (sizeof (kScales) / sizeof (kScales[0])) };
constexpr int numHarm = 4;
constexpr int OFF = 99;     /* a harmony voice: steps in the scale (7 = an octave), 99 = off, 0 = the same note (a double) */

/* the notes of a key as twelve switches, C first (quarter tones on the note below) */
inline std::array<bool, 12> maskOf (int key, int scale)
{
    std::array<bool, 12> m {}; const auto& s = kScales[scale < 0 || scale >= numScales ? (int) CHROMATIC : scale];
    for (int i = 0; i < s.n; ++i) m[(size_t) (((key + (int) s.at[i]) % 12 + 12) % 12)] = true;
    return m;
}
/* the most likely key of a set of notes (how long each pitch class sounds): 0..11 major, 12..23 minor, -1 = not enough */
inline int keyOf (const std::array<float, 12>& h, float* sure = nullptr)
{
    static const float maj[12] = { 6.35f, 2.23f, 3.48f, 2.33f, 4.38f, 4.09f, 2.52f, 5.19f, 2.39f, 3.66f, 2.29f, 2.88f },
                       mi[12]  = { 6.33f, 2.68f, 3.52f, 5.38f, 2.60f, 3.53f, 2.54f, 4.75f, 3.98f, 2.69f, 3.34f, 3.17f };
    float mean = 0; int used = 0;
    for (float v : h) mean += v / 12.0f;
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
    float vibrato = 1.0f;     /* the singer's own: 0 none .. 1 as sung .. 2 twice as wide */
    float throat = 0.0f;      /* semitones: the size of the singer, not the note (STUDIO) */
    float lead = 1.0f, harmony = 0.7f;   /* levels */
    float human = 0.4f;       /* the harmony voices: a little late, a little off, as people are */
    float width = 0.7f;
    int steps[numHarm] = { OFF, OFF, OFF, OFF };
    int key = 0, scale = CHROMATIC;
    bool autoKey = false;     /* the key is what the voice sings by itself; until that is clear every note is allowed */
    unsigned mute = 0;        /* notes left out: bit 0 = C .. bit 11 = B */
    bool useChord = false; std::array<bool, 12> chord {};   /* the chord that sounds now: the harmony takes its notes */
    bool live = false;        /* LIVE: at once. STUDIO: looks ahead */
    float bend = 0;           /* 0 none .. 1: leaps, stutters, hangs, an old speech chip (Bend.h) */
    double beat = -1, bpm = 120;      /* where the song is at the block's first sample; -1: it stands still, BEND counts on by itself */
    enum { NoKeys, KeysLead, KeysHarmony }; int keys = NoKeys;          /* what the held MIDI keys do */
    int held[numHarm] = { -1, -1, -1, -1 };                             /* the held keys, -1 = none */
};

struct Engine
{
    /* ------------------------------------------------------------------------------- setup --- */
    double sr = 48000;
    void prepare (double rate, bool live = false)
    {
        forget();
        sr = rate > 1000 ? std::min (rate, 400000.0) : 48000;
        hop = std::max (8, (int) std::lround (sr / 1000.0));
        dec = std::max (1, (int) std::lround (sr / 12000.0));
        size_t n = 1 << 14; while ((double) n < 0.75 * sr) n <<= 1;
        mask = (int64_t) n - 1;
        for (auto& r : in) r.assign (n, 0.0f);
        for (auto* r : { &mono, &slow, &mid, &edge, &outL, &outR }) r->assign (n, 0.0f);
        for (auto& r : sung) r.assign (n, 0.0f);
        thin.assign (n, 0.0f);
        buildSinc(); buildWaves();
        aSlow = pole (2300); aMid = pole (5200); aEdge = pole (700); aHiss = pole (60);
        soft = pole (5200); slew = (float) (1.0 / (0.02 * sr));
        bender.prepare (sr);
        setLive (live);
    }
    /* another way of working: another delay, everything starts anew (no allocation) */
    void setLive (bool live)
    {
        isLive = live;
        maxP = (int) std::ceil (sr / (live ? 78.0 : 62.0)); minP = (int) std::floor (sr / 1150.0);
        spanD = maxP / dec + 4;                               /* half of what a moment needs on both sides (in slow samples) */
        pathLag = live ? 4 : 24; look = live ? 0 : 120;
        const int behind = (spanD + 2) * dec + (pathLag + 2) * hop;       /* the pitch of a moment is known that much later */
        ahead = (int) (0.45 * maxP);
        deep = behind + look * hop + ahead + (live ? (int) (1.7 * maxP) + 2 * T2 : 2 * hop + T2);
        near = std::max (10, T2 / 2 + 2) + 12;
        latency = live ? near : deep;
        reset();
    }
    void reset()
    {
        for (auto& r : in) std::fill (r.begin(), r.end(), 0.0f);
        for (auto* r : { &mono, &slow, &mid, &edge, &outL, &outR, &thin }) std::fill (r->begin(), r->end(), 0.0f);
        for (auto& r : sung) std::fill (r.begin(), r.end(), 0.0f);
        slots.fill ({}); marks.fill ({}); notes.fill ({});
        std::fill (std::begin (lp), std::end (lp), 0.0f); lastIn = 0; hissLp = 0; bassLp = 0;
        now = 0; fill = 0; thinAt = 0;
        done = -(int64_t) deep;
        kFound = kPath = kNote = kCtl = -1; nMarks = 0; pushMark (0, hop * 5.0, 0.6f, false);
        eLead = 0; cur = -1; wasVoiced = false; corr = corrH = 0; rateNow = 0; keyAt = 0;
        for (int v = 0; v <= numHarm; ++v) { auto& x = vc[(size_t) v]; x = {}; x.ts = (double) done; x.rng = 0x1234567u * (uint32_t) (v + 3) + 77u; }
        lv = {}; lv.at = -(double) near - 1; listFor = ~0ull;
        for (auto& c : cost) c = 0;
        bender.reset(); place.fill (0); bent.fill (0); jump = lv.jumpBy = 0;
    }
    int latencySamples() const { return latency; }
    /* how much later than the lead the harmony comes in LIVE */
    int harmonyLate() const { return isLive ? deep - near : 0; }

    /* --------------------------------------------------------------------------- the block --- */
    Settings set;
    /* L and R in place; R may be nullptr */
    void process (float* L, float* R, int n)
    {
        if (set.live != isLive) setLive (set.live);
        if (set.beat >= 0) beat = set.beat;
        const double perBeat = sr * 60.0 / std::clamp (set.bpm, 10.0, 999.0), perSample = 1.0 / perBeat;
        for (int i = 0; i < n; ++i)
        {
            const float l = clean (L[i]), r = R != nullptr ? clean (R[i]) : l;
            const int64_t w = now + fill;
            if (w % hop == 0) { place[(size_t) ((w / hop) & (S - 1))] = beat; bent[(size_t) ((w / hop) & (S - 1))] = std::clamp (set.bend, 0.0f, 1.0f); }
            beat += perSample;
            in[0][ix (w)] = l; in[1][ix (w)] = r;
            stereo = stereo || std::abs (l - r) > 1.0e-6f;
            const float m = 0.5f * (l + r);
            mono[ix (w)] = m;
            lp[0] += aSlow * (m - lp[0]); lp[1] += aSlow * (lp[0] - lp[1]); lp[2] += aSlow * (lp[1] - lp[2]); lp[3] += aSlow * (lp[2] - lp[3]);
            slow[ix (w)] = lp[3];
            lp[4] += aMid * (m - lp[4]); lp[5] += aMid * (lp[4] - lp[5]); mid[ix (w)] = lp[5];
            const float d = m - lastIn; lastIn = m;                       /* where the voice's edges are: the energy of its slope */
            lp[6] += aEdge * (d * d - lp[6]); edge[ix (w)] = lp[6];
            hissLp += aHiss * (d * d - hissLp); bassLp += aHiss * (lp[3] * lp[3] - bassLp);
            if (w % dec == 0) { const int64_t t = w / dec; thin[ix (t)] = lp[3]; thinAt = t; }
            const int64_t o = done + fill;
            float a, b;
            if (isLive) { liveSample (w, a, b); }
            else { a = outL[ix (o)] * set.lead; b = outR[ix (o)] * set.lead; outL[ix (o)] = outR[ix (o)] = 0; }
            choir (o, a, b);
            {
                const int64_t at = isLive ? w : std::max<int64_t> (0, o); const size_t k = (size_t) ((at / hop) & (S - 1));
                const float now = isLive ? lv.voiced ? lv.m + 12.0f * std::log2 (std::max (0.1f, lv.ratio)) : 0.0f : slots[k].voiced ? slots[k].m + slots[k].corr : 0.0f;
                if (R == nullptr) { a = b = 0.5f * (a + b); }
                bender.run (a, b, place[k] + (double) (at % hop) * perSample, perBeat, o < 0 && ! isLive ? 0.0f : bent[k], now > 20 ? periodOf (now) : 0.0);
            }
            if (R != nullptr) { L[i] = a; R[i] = b; } else L[i] = a;
            if (++fill == hop) { fill = 0; now += hop; done += hop; step(); }
        }
    }

    /* ----------------------------------------------------------------- for the eyes (any thread) --- */
    struct Look { std::atomic<float> sung { 0 }, tuned { 0 }, vib { 0 }, level { 0 }; std::atomic<float> harm[numHarm] {}; std::atomic<float> note { -1 }; std::atomic<uint32_t> count { 0 }; } look_;
    /* the last eight seconds, one dot every millisecond (0 = no pitch) */
    struct Dot { std::atomic<float> sung { 0 }, tuned { 0 }, note { 0 }, level { 0 }; std::atomic<float> harm[numHarm] {}; };
    static constexpr int numDots = 8192;
    std::vector<Dot> dots = std::vector<Dot> ((size_t) numDots); std::atomic<uint32_t> dotAt { 0 };
    std::array<float, 12> heard {};      /* how long each note was sung, fading slowly */
    std::atomic<int> foundKey { -1 };    /* the key heard in it: 0..11 major, 12..23 minor, -1 = not clear yet */
    std::atomic<int> useKey { 0 }, useScale { CHROMATIC };      /* what it is tuned to now */
    void forget() { heard.fill (0); foundKey = -1; candidate = -1; times = 0; }

private:
    static constexpr int T2 = 32;        /* taps between the samples */
    int hop = 48, dec = 4, maxP = 775, minP = 41, spanD = 195, pathLag = 24, look = 120, ahead = 0, latency = 0, deep = 0, near = 30;
    bool isLive = false, stereo = false;
    int64_t mask = 0;
    size_t ix (int64_t i) const { return (size_t) (i & mask); }
    static float clean (float x) { return std::isfinite (x) ? std::clamp (x, -8.0f, 8.0f) : 0.0f; }
    float pole (double hz) const { return (float) (1.0 - std::exp (-2.0 * 3.14159265358979 * std::min (hz, sr * 0.3) / sr)); }
    static float midiOf (double period, double rate) { return (float) (69.0 + 12.0 * std::log2 (rate / period / 440.0)); }
    double periodOf (float m) const { return sr / (440.0 * std::exp2 ((m - 69.0) / 12.0)); }

    std::array<std::vector<float>, 2> in;
    std::vector<float> mono, slow, mid, edge, outL, outR, thin;
    std::array<std::vector<float>, numHarm> sung;
    float lp[7] {}, lastIn = 0, hissLp = 0, bassLp = 0, aSlow = 0, aMid = 0, aEdge = 0, aHiss = 0, soft = 0.5f, slew = 0.001f, eLead = 0;
    int64_t now = 0, done = 0, thinAt = 0; int fill = 0;                 /* the next sample in, the next one out (in the input's time) */

    /* ------------------------------------------------------------- one millisecond of singing --- */
    static constexpr int C = 6;
    struct Slot
    {
        float per[C] {}, val[C] {}, cost[C + 1] {}; int8_t back[C + 1] {}; int n = 0; float quiet = 0;   /* what it could be */
        bool voiced = false; float m = 0;                                                                /* what it is */
        float note = 0, corr = 0, harm[numHarm] {}, level = 0;                                           /* where it goes */
        int8_t held[numHarm] { -1, -1, -1, -1 };
    };
    static constexpr int S = 1024;
    std::array<Slot, S> slots {};
    Slot& slot (int64_t k) { return slots[(size_t) (std::max<int64_t> (0, k) & (S - 1))]; }
    std::array<double, S> place {}; std::array<float, S> bent {}; double beat = 0; float jump = 0; Bend bender;      /* BEND: the song's beat and the knob, for every millisecond */
    int64_t kFound = -1, kPath = -1, kNote = -1, kCtl = -1;

    /* how alike the voice is to itself one lag later, for all lags, symmetrical round a moment */
    void find (int64_t k)
    {
        auto& s = slot (k); s = {};
        for (int v = 0; v < numHarm; ++v) s.held[v] = (int8_t) set.held[v];
        s.level = std::sqrt (std::max (0.0f, bassLp));
        const int64_t c = k * hop / dec;
        const int maxT = std::min (511, maxP / dec + 1), minT = std::max (2, minP / dec), W = maxP / dec;
        float x[1540]; const int half = (maxT + W) / 2 + 2;                 /* the piece of the slow copy it all happens in */
        for (int i = 0; i < 2 * half; ++i) { const int64_t q = c - half + i; x[i] = q < 0 ? 0.0f : thin[ix (q)]; }
        double e[1541]; e[0] = 0; for (int i = 0; i < 2 * half; ++i) e[i + 1] = e[i] + (double) x[i] * x[i];
        const double all = e[2 * half] / (2 * half);
        s.quiet = (float) all;
        float v[514] {}; float top = 0;
        if (all > 2.0e-8)
        {
            for (int t = std::max (1, minT - 2); t <= maxT + 1; ++t)
            {
                /* high notes with a shorter piece: it hears their glides sharper */
                const int w = std::clamp (t * 5 / 2, std::min (W, 72), W), a = half - (t + w) / 2, b = a + t;
                float q0 = 0, q1 = 0, q2 = 0, q3 = 0; int j = 0;
                for (; j + 3 < w; j += 4) { q0 += x[a + j] * x[b + j]; q1 += x[a + j + 1] * x[b + j + 1]; q2 += x[a + j + 2] * x[b + j + 2]; q3 += x[a + j + 3] * x[b + j + 3]; }
                for (; j < w; ++j) q0 += x[a + j] * x[b + j];
                const double en = (e[a + w] - e[a]) + (e[b + w] - e[b]);
                v[t] = (float) (2.0 * (double) (q0 + q1 + q2 + q3) / (en + 1.0e-9 * w));
                if (t >= minT) top = std::max (top, v[t]);
            }
            for (int t = minT; t <= maxT; ++t)
            {
                if (v[t] < 0.35f || v[t] < 0.72f * top || v[t] < v[t - 1] || v[t] <= v[t + 1]) continue;
                const float a = v[t - 1], b = v[t], d = v[t + 1], q = a - 2 * b + d, off = q < -1.0e-9f ? std::clamp (0.5f * (a - d) / q, -0.5f, 0.5f) : 0.0f;
                const float per = ((float) t + off) * (float) dec, val = std::min (1.0f, b - 0.25f * (a - d) * off) - 0.030f * std::log2 (per / (float) minP);
                int at = s.n;
                if (s.n == C) { at = 0; for (int i = 1; i < C; ++i) if (s.val[i] < s.val[at]) at = i; if (s.val[at] >= val) continue; } else ++s.n;
                s.per[at] = per; s.val[at] = val;
            }
        }
        /* the best way here from the millisecond before */
        const auto& p = slot (k - 1);
        const float hiss = hissLp / (bassLp * (float) (400.0 * 400.0 / (sr * sr) * 40.0) + 1.0e-12f);            /* s, sh, t: much slope, little body */
        const float none = std::clamp (0.42f - (all < 1.0e-6 ? 0.3f : 0.0f) - (hiss > 30.0f ? 0.12f : 0.0f), 0.05f, 1.0f);
        float low = 1.0e9f;
        for (int i = 0; i <= s.n; ++i)
        {
            const bool un = i == s.n;
            float best = 1.0e9f; int8_t from = (int8_t) p.n;
            for (int j = 0; j <= p.n; ++j)
            {
                const bool pu = j == p.n;
                const float c0 = p.cost[j] + (un && pu ? 0.0f : un != pu ? 1.1f : 4.0f * std::abs (std::log2 (s.per[i] / p.per[j])));
                if (c0 < best) { best = c0; from = (int8_t) j; }
            }
            s.back[i] = from; s.cost[i] = best + (un ? none : 1.0f - s.val[i]); low = std::min (low, s.cost[i]);
        }
        for (int i = 0; i <= s.n; ++i) s.cost[i] -= low;
    }

    /* what it was a few milliseconds ago is sure now; measured there at the full rate */
    void decidePath (int64_t k)
    {
        int st = 0; auto& f = slot (kFound);
        for (int i = 1; i <= f.n; ++i) if (f.cost[i] < f.cost[st]) st = i;
        for (int64_t q = kFound; q > k; --q) st = slot (q).back[st];
        auto& s = slot (k);
        s.voiced = st < s.n && k * hop > 2 * maxP;
        if (! s.voiced) { s.m = 0; return; }
        float like = 0;
        const double P = measure (k * hop, s.per[st], &like);
        if (like < 0.30f) { s.voiced = false; s.m = 0; return; }
        s.m = midiOf (P, sr);
    }
    /* the period round one moment, between the samples */
    double measure (int64_t c, double about, float* like)
    {
        const int P = (int) std::lround (about), side = std::max (2, (int) std::ceil (about * 0.02) + dec / 2 + 1), w = std::max ((int) (1.5 * about), 4 * hop);
        float v[130] {}; int n = 0, best = 0; const int from = std::max (4, P - std::min (side, 60)), to = P + std::min (side, 60);
        const int st = std::max (1, w / 400);
        for (int t = from; t <= to; ++t, ++n)
        {
            const int64_t a = c - (t + w) / 2, b = a + t;
            float xy = 0, en = 0;
            for (int j = 0; j < w; j += st) { const float x = slow[ix (a + j)], y = slow[ix (b + j)]; xy += x * y; en += x * x + y * y; }
            v[n] = 2 * xy / (en + 1.0e-12f);
            if (v[n] > v[best]) best = n;
        }
        if (like != nullptr) *like = v[best];
        double at = from + best;
        if (best > 0 && best < n - 1) { const double a = v[best - 1], b = v[best], d = v[best + 1], q = a - 2 * b + d; if (q < -1.0e-12) at += std::clamp (0.5 * (a - d) / q, -0.5, 0.5); }
        return at;
    }

    /* --------------------------------------------------------------------- which note it is --- */
    static constexpr int MaxNotes = 200, noteHop = 4, NB = 256;
    float pitch[MaxNotes] {}; int degreeOf[MaxNotes] {}; int nPitch = 0; uint64_t listFor = ~0ull;
    float cost[MaxNotes] {}; struct Back { uint8_t from[MaxNotes]; uint8_t best = 0; int64_t gen = -1; };
    std::array<Back, NB> notes {}; int64_t gen = 0;
    int candidate = -1, times = 0; int64_t keyAt = 0;
    void findKey()              /* ten times a second; another key has to stay the better one for a second and a half */
    {
        if (now - keyAt >= 100 * hop)
        {
            keyAt = now; const int k = keyOf (heard), had = foundKey.load (std::memory_order_relaxed);
            if (k == candidate) ++times; else { candidate = k; times = 0; }
            if (k >= 0 && k != had && (had < 0 || times >= 15)) foundKey = k;
        }
        const int k = foundKey.load (std::memory_order_relaxed);
        useKey = set.autoKey ? (k < 0 ? 0 : k % 12) : ((set.key % 12) + 12) % 12;
        useScale = set.autoKey ? (k < 0 ? (int) CHROMATIC : k / 12) : std::clamp (set.scale, 0, (int) numScales - 1);
    }
    void makeList()             /* every note that may be sung, C1 to C8 */
    {
        const uint64_t f = (uint64_t) (useKey & 15) | (uint64_t) (useScale & 63) << 4 | (uint64_t) (set.mute & 0xfff) << 12;
        if (f == listFor) return;
        listFor = f; nPitch = 0; ++gen; cur = -1;
        const auto& sc = kScales[useScale];
        for (int pass = 0; pass < 2 && nPitch == 0; ++pass)
            for (int o = 1; o < 10; ++o)
                for (int i = 0; i < sc.n && nPitch < MaxNotes; ++i)
                {
                    const float p = (float) (o * 12 + useKey) + sc.at[i];
                    if (p < 22 || p > 110 || (pass == 0 && (set.mute >> (((int) std::floor (p + 0.01f)) % 12) & 1u))) continue;
                    pitch[nPitch] = p; degreeOf[nPitch] = (o * sc.n + i); ++nPitch;
                }
        for (int i = 0; i < nPitch; ++i) cost[i] = 0;
    }
    int nearest (float m) const { int a = (int) (std::lower_bound (pitch, pitch + nPitch, m) - pitch); if (a >= nPitch) a = nPitch - 1; if (a > 0 && m - pitch[a - 1] < pitch[a] - m) --a; return a; }

    /* STUDIO: the cheapest line of notes under what was sung. A new note has to be worth it */
    void notePath (int64_t k)
    {
        auto& s = slot (k); auto& b = notes[(size_t) ((k / noteHop) & (NB - 1))];
        int low = 0; for (int i = 1; i < nPitch; ++i) if (cost[i] < cost[low]) low = i;
        const float base = cost[low], change = s.voiced ? 12.0f : 0.5f;
        for (int i = 0; i < nPitch; ++i)
        {
            const bool stay = cost[i] - base <= change;
            b.from[i] = (uint8_t) (stay ? i : low);
            cost[i] = (stay ? cost[i] - base : change) + (s.voiced ? std::min (1.6f, std::abs (s.m - pitch[i])) : 0.0f);
        }
        low = 0; for (int i = 1; i < nPitch; ++i) if (cost[i] < cost[low]) low = i;
        b.best = (uint8_t) low; b.gen = gen;
    }

    /* a straight line and a wave through what was sung round one moment: the wave is the vibrato */
    struct Fit { float centre = 0, vib = 0, sure = 0, rate = 0; };
    /* t in steps of four milliseconds, 0 = the moment; at (seconds): where the answer is wanted; rate: what it was a moment ago */
    static constexpr int Rates = 10, Mid = 60; float waveC[Rates][2 * Mid] {}, waveS[Rates][2 * Mid] {}; double stepT = 0.004;
    static double rateOf (int q) { return 4.0 + 0.45 * q; }
    void buildWaves() { stepT = 4.0 * hop / sr; for (int q = 0; q < Rates; ++q) for (int i = 0; i < 2 * Mid; ++i) { const double a = 6.28318530718 * rateOf (q) * (i - Mid) * stepT; waveC[q][i] = (float) std::cos (a); waveS[q][i] = (float) std::sin (a); } }
    Fit fitWave (const int* t, const float* m, int n, double at, float rate) const
    {
        Fit f; if (n <= 0) return f;
        int lo = t[0], hi = t[0]; double w1 = 0, w2 = 0, y0 = 0, y1 = 0, yy = 0; const double w0 = n, off = m[0];
        for (int i = 0; i < n; ++i) { lo = std::min (lo, t[i]); hi = std::max (hi, t[i]); const double x = t[i] * stepT, y = m[i] - off; w1 += x; w2 += x * x; y0 += y; y1 += x * y; yy += y * y; }
        const float len = (float) ((hi - lo) * stepT);
        const double dl = w0 * w2 - w1 * w1, b0 = dl > 1.0e-9 && len > 0.03f ? (w0 * y1 - w1 * y0) / dl : 0, a0 = (y0 - b0 * w1) / w0;
        const double flat = std::max (0.0, yy - a0 * y0 - b0 * y1) + 1.0e-9;
        f.centre = (float) (off + a0 + b0 * at);
        if (len < 0.13f || n < 12) return f;
        double bestR = 1.0e30, bestE = 0, bs[4] {}; int bq = 0;
        for (int q = 0; q < Rates; ++q)
        {
            double c1 = 0, s1 = 0, cx = 0, sx = 0, cc = 0, cs = 0, cy = 0, sy = 0;
            for (int i = 0; i < n; ++i)
            {
                const double x = t[i] * stepT, y = m[i] - off, c = waveC[q][t[i] + Mid], z = waveS[q][t[i] + Mid];
                c1 += c; s1 += z; cx += c * x; sx += z * x; cc += c * c; cs += c * z; cy += c * y; sy += z * y;
            }
            const double soft4 = 0.02 * n, tiny = 1.0e-7 * n;
            double A[4][5] = { { w0 + tiny, w1, c1, s1, y0 }, { w1, w2 + tiny, cx, sx, y1 }, { c1, cx, cc + soft4, cs, cy }, { s1, sx, cs, n - cc + soft4, sy } };
            for (int r = 0; r < 4; ++r) { const double p = 1.0 / A[r][r]; for (int r2 = r + 1; r2 < 4; ++r2) { const double z = A[r2][r] * p; for (int c = r; c < 5; ++c) A[r2][c] -= z * A[r][c]; } }
            double b[4]; for (int r = 3; r >= 0; --r) { double y = A[r][4]; for (int c = r + 1; c < 4; ++c) y -= A[r][c] * b[c]; b[r] = y / A[r][r]; }
            /* what is left: |y|^2 - 2 b.g + b.G.b (the small numbers on the diagonal are not part of G) */
            const double e = std::max (0.0, yy - (b[0] * y0 + b[1] * y1 + b[2] * cy + b[3] * sy) - tiny * (b[0] * b[0] + b[1] * b[1]) - soft4 * (b[2] * b[2] + b[3] * b[3]));
            /* singers shake at five to seven a second and do not change that from one moment to the next */
            const double hz = rateOf (q), z = (e + 2.0e-4 * n) * (1 + 0.10 * (hz - 5.8) * (hz - 5.8) + (rate > 0 ? 0.8 * (hz - rate) * (hz - rate) : 0.0));
            if (z < bestR) { bestR = z; bestE = e; bq = q; for (int r = 0; r < 4; ++r) bs[r] = b[r]; }
        }
        const float amp = (float) std::sqrt (bs[2] * bs[2] + bs[3] * bs[3]), share = (float) (1.0 - bestE / flat);
        auto ramp = [] (float x, float a, float b) { x = std::clamp ((x - a) / (b - a), 0.0f, 1.0f); return x * x * (3 - 2 * x); };
        f.sure = ramp (share, 0.45f, 0.8f) * ramp (len, 0.13f, 0.19f) * ramp (amp, 0.04f, 0.10f) * (1 - ramp (amp, 1.6f, 2.4f));
        f.rate = f.sure > 0.3f ? (float) rateOf (bq) : 0.0f;
        const double w = 6.28318530718 * rateOf (bq) * at;
        f.vib = f.sure * (float) (bs[2] * std::cos (w) + bs[3] * std::sin (w));
        f.centre += f.sure * ((float) (off + bs[0] + bs[1] * at) - f.centre);
        return f;
    }

    /* where a millisecond goes: the note, the vibrato on its own, the harmony */
    float cur = -1, corr = 0, corrH = 0, rateNow = 0; bool wasVoiced = false;
    float tauOf() const { const float x = std::clamp (set.retune, 0.0f, 1.0f); return 0.24f * (1 - x) * (1 - x); }
    float pull (float tau, float dt) const { return tau < 0.0012f ? 1.0f : 1.0f - std::exp (-dt / tau); }

    float noteFor (const Slot& s, int64_t k, float m)          /* the note for one moment; -1: none */
    {
        if (set.keys == Settings::KeysLead)
        {
            float best = -1; for (int v = 0; v < numHarm; ++v) if (s.held[v] >= 0 && (best < 0 || std::abs (m - (float) s.held[v]) < std::abs (m - best))) best = (float) s.held[v];
            if (best >= 0) return best;
        }
        if (nPitch == 0) return m;
        if (! isLive)
        {
            /* back from the newest millisecond along the cheapest line */
            const int64_t top = kNote / noteHop, at = k / noteHop;
            int st = notes[(size_t) (top & (NB - 1))].best;
            for (int64_t q = top; q > at; --q) { const auto& b = notes[(size_t) (q & (NB - 1))]; if (b.gen != gen) break; st = b.from[st]; }
            return pitch[std::min (st, nPitch - 1)];
        }
        return stick (cur, m, wasVoiced);
    }
    float stick (float was, float m, bool on) const            /* LIVE: the nearest one, but it holds on a little */
    {
        const float a = pitch[nearest (m)];
        if (! on || was < 0) return a;
        const float w = pitch[nearest (was)];
        return std::abs (m - w) < std::abs (m - a) + 0.16f ? w : a;
    }

    void control (int64_t k)
    {
        auto& s = slot (k);
        const float dt = (float) hop / (float) sr;
        if (! s.voiced)
        {
            wasVoiced = false; s.note = 0; s.corr = 0;
            show (s, 0, 0, 0, 0);
            return;
        }
        /* what belongs to this note, on both sides (LIVE: only before) */
        Fit f; float slowM = s.m;
        {
            int t[80] {}; float y[80] {}; int n = 0; const int st = 4, reach = isLive ? 220 : 120, before = isLive ? 220 : 172;
            const float mine = isLive ? s.m : noteFor (s, k, s.m);
            auto ok = [&] (int64_t q, float last) { const auto& z = slot (q); return z.voiced && std::abs (z.m - last) < 1.1f && (isLive || std::abs (noteFor (z, q, z.m) - mine) < 0.01f); };
            float last = s.m; y[n++] = s.m;
            for (int j = st; j <= before && k - j > 0; j += st) { if (! ok (k - j, last)) break; last = slot (k - j).m; t[n] = -j / st; y[n++] = last; }
            last = s.m;
            for (int j = st; j <= reach && k + j <= kPath && ! isLive; j += st) { if (! ok (k + j, last)) break; last = slot (k + j).m; t[n] = j / st; y[n++] = last; }
            f = fitWave (t, y, n, 0, wasVoiced ? rateNow : 0); rateNow = f.rate > 0 ? (rateNow > 0 ? rateNow + 0.05f * (f.rate - rateNow) : f.rate) : 0;
            slowM = isLive ? f.centre + (s.m - f.vib - f.centre) * 0.5f : f.centre;
            if (isLive && n < 12) slowM = s.m;
        }
        const float n = noteFor (s, k, isLive ? slowM : s.m);
        const float vib = f.vib, want = n - (s.m - vib), c = pull (tauOf(), dt), cH = std::max (c, pull (0.05f, dt));
        if (! wasVoiced)
        {
            /* STUDIO knows how far off the whole note is: right from its first moment, no sliding in */
            const float whole = n - f.centre, begin = isLive ? 1 - std::exp (-0.020f / std::max (0.001f, tauOf())) : 1.0f;
            corr = c >= 1 ? want : whole * begin; corrH = isLive ? want : whole;
        }
        corr += (want - corr) * c; corrH += (want - corrH) * cH;
        const float amount = std::clamp (set.amount, 0.0f, 1.0f);
        const float by = leapAt (k, n);
        if (by == 0 && std::abs (jump) < 0.01f) jump = 0; else jump += (by - jump) * std::min (1.0f, dt / 0.003f);
        cur = n; s.note = by != 0 ? n + by : n;
        s.corr = corr * amount + (std::clamp (set.vibrato, 0.0f, 2.0f) - 1.0f) * vib;
        s.corr += jump;
        if (std::abs (s.corr) < 1.0e-6f) s.corr = 0;
        /* the harmony */
        const float human = std::clamp (set.human, 0.0f, 1.0f), keep = std::clamp (set.vibrato, 0.0f, 2.0f);
        for (int v = 0; v < numHarm; ++v)
        {
            auto& x = vc[(size_t) v + 1];
            float iv = 0; bool on = true;
            if (set.keys == Settings::KeysHarmony) { on = s.held[v] >= 0; iv = (float) s.held[v] - n; }
            else if (set.steps[v] == OFF) on = false;
            else iv = interval (n, set.steps[v]);
            s.harm[v] = 0;
            x.sings = on;
            if (! on) { x.ivSet = false; look_.harm[v] = 0; continue; }
            if (! x.ivSet || ! wasVoiced) { x.iv = iv; x.ivSet = true; } else x.iv += (iv - x.iv) * std::min (1.0f, dt / 0.018f);
            x.wphase += dt * (0.6f + 0.23f * (float) v); if (x.wphase > 1) { x.wphase -= 1; x.wA = x.wB; x.wB = x.rnd() * 2 - 1; }
            const float q = x.wphase, w = x.wA + (x.wB - x.wA) * q * q * (3 - 2 * q);
            s.harm[v] = x.iv + corrH + (keep - 1.0f) * vib + 0.14f * human * w - 0.30f * human * keep * vib * (0.5f + 0.25f * (float) v);       /* nobody shakes exactly alike */
        }
        const float hold = heard[(size_t) ((((int) std::lround (s.m)) % 12 + 12) % 12)];
        for (auto& h : heard) h *= 1.0f - dt / 40.0f;
        heard[(size_t) ((((int) std::lround (s.m)) % 12 + 12) % 12)] = hold + dt;
        show (s, s.m, s.m + s.corr, s.note, vib);
        wasVoiced = true;
    }
    /* BEND: how far the voice leaps at this moment, always onto a note of the key */
    float leapAt (int64_t k, float n) const
    {
        const size_t q = (size_t) (k & (S - 1)); if (bent[q] <= 0.001f) return 0;
        int st = Bend::at (place[q], bent[q]).steps; if (st == 0 || n <= 0) return 0;
        if (kScales[useScale].n == 12) st = std::abs (st) == 7 ? st : st > 0 ? 4 : -4;        /* no key known: a fifth or an octave fits nearly everywhere */
        const float to = n + interval (n, st);
        return (nPitch > 0 && kScales[useScale].n != 7 ? pitch[nearest (to)] : to) - n;
    }
    /* so many steps up or down the scale; on the chord if one is known */
    float interval (float n, int steps) const
    {
        if (steps == 0) return 0;
        float h;
        const auto& sc = kScales[useScale];
        const int o = std::abs (steps) / 7, r = std::abs (steps) % 7, dir = steps > 0 ? 1 : -1;
        static const int plain[8] = { 0, 2, 4, 5, 7, 9, 11, 12 };
        if (sc.n != 7) h = n + (float) (dir * (o * 12 + plain[r]));            /* no seven steps to count: major ones, */
        else
        {
            const float rel = n - (float) useKey; const int oct = (int) std::floor (rel / 12.0f); const float in12 = rel - 12.0f * (float) oct;
            int at = 0; for (int i = 1; i < 7; ++i) if (std::abs (sc.at[i] - in12) < std::abs (sc.at[at] - in12)) at = i;
            const int to = at + dir * (o * 7 + r) + 70;
            h = (float) (useKey + 12 * oct + 12 * (to / 7 - 10)) + sc.at[to % 7];
        }
        if (set.useChord && steps % 7 != 0)     /* the nearest note of the chord, but not the lead's own */
            for (int d = 0; d < 4; ++d)
            {
                auto fits = [&] (float x) { return set.chord[(size_t) ((((int) std::lround (x)) % 12 + 12) % 12)] && std::abs (x - n) > 0.5f; };
                const float a = std::round (h) - (float) d, b = std::round (h) + (float) d;
                if (fits (a)) { h = a; break; }
                if (fits (b)) { h = b; break; }
            }
        return h - n;
    }
    void show (const Slot& s, float a, float b, float note, float vib)
    {
        const uint32_t at = dotAt.load (std::memory_order_relaxed);
        auto& d = dots[at % numDots];
        d.sung.store (a, std::memory_order_relaxed); d.tuned.store (b, std::memory_order_relaxed); d.note.store (note, std::memory_order_relaxed); d.level.store (s.level, std::memory_order_relaxed);
        for (int v = 0; v < numHarm; ++v)
        {
            const float h = a > 0 && vc[(size_t) v + 1].sings ? s.m + s.harm[v] : 0.0f;
            d.harm[v].store (h, std::memory_order_relaxed); look_.harm[v].store (h, std::memory_order_relaxed);
        }
        dotAt.store (at + 1, std::memory_order_release);
        look_.sung = a; look_.tuned = b; look_.note = note > 0 ? note : -1; look_.vib = vib; look_.level = s.level; look_.count.fetch_add (1);
    }

    /* ------------------------------------------------------------- the voice's own periods --- */
    struct Mark { double at = 0, per = 0; float cut = 0.6f; bool voiced = false; };   /* cut: where in the period it is quietest */
    static constexpr int M = 2048;
    std::array<Mark, M> marks {};
    int64_t nMarks = 0;
    void pushMark (double at, double per, float cut, bool voiced) { marks[(size_t) (nMarks++ & (M - 1))] = { at, per, cut, voiced }; }
    const Mark& mark (int64_t i) const { return marks[(size_t) (std::max<int64_t> (0, i) & (M - 1))]; }

    void findMarks()
    {
        const int still = 5 * hop;
        for (int guard = 0; guard < 64; ++guard)
        {
            const Mark last = mark (nMarks - 1);
            const int64_t la = (int64_t) std::floor (last.at);
            if (la / hop >= kPath) return;
            const auto& s = slot (la / hop + 1);
            if (! s.voiced)
            {
                double at = last.at + still;
                if ((int64_t) at / hop + 1 > kPath || (int64_t) at + still > now) return;
                at = std::floor (at);
                const auto& t = slot ((int64_t) at / hop + 1);
                if (t.voiced)       /* a note begins: on its strongest spot */
                {
                    const int P = (int) periodOf (t.m);
                    if ((int64_t) at + P + 4 > now) return;
                    float best = -1; int64_t b = (int64_t) at;
                    for (int64_t q = (int64_t) at - still / 2; q < (int64_t) at + P; ++q) { const float v = edge[ix (q)]; if (v > best) { best = v; b = q; } }
                    at = (double) b;
                    pushMark (at, P, 0.62f, true);
                }
                else pushMark (at, still, 0.5f, false);
                continue;
            }
            const double Pd = periodOf (s.m); const int P = std::max (8, (int) std::lround (Pd)), sway = std::max (3, P / 9), a0 = P / 2, a1 = P / 3;
            if (la + P + sway + a1 + 4 >= now) return;
            if ((la + P) / hop + 1 > kPath) return;
            const int st = std::max (1, P / 96), n = std::min (400, (a0 + a1) / st);
            float ref[400], xx = 1.0e-12f; for (int j = 0; j < n; ++j) { ref[j] = mid[ix (la - a0 + j * st)]; xx += ref[j] * ref[j]; }
            auto like = [&] (int64_t q) {
                float xy = 0, yy = 1.0e-12f;
                for (int j = 0; j < n; ++j) { const float y = mid[ix (q - a0 + j * st)]; xy += ref[j] * y; yy += y * y; }
                return xy / std::sqrt (xx * yy);
            };
            float best = -9; int64_t b = la + P;
            const int big = std::max (1, P / 100);
            for (int64_t q = la + P - sway; q <= la + P + sway; q += big) { const float c = like (q) - 0.04f * (float) std::abs ((double) (q - la) - Pd) / (float) sway; if (c > best) { best = c; b = q; } }
            if (big > 1) { const int64_t m = b; float bb = like (m); for (int64_t q = m - big + 1; q < m + big; ++q) { const float c = like (q); if (c > bb) { bb = c; b = q; } } }
            const double ya = like (b - 1), yb = like (b), yc = like (b + 1), curve = ya - 2 * yb + yc;
            const double part = curve < -1.0e-10 ? std::clamp (0.5 * (ya - yc) / curve, -0.5, 0.5) : 0.0;
            const double to = (double) b + part + (last.at - (double) la);
            /* the quietest spot of the period that just went by */
            const int span = std::max (2, P / 8); float el = 1.0e30f, sum = 0; int at = P / 2;
            const int q0 = (int) (0.30f * (float) P), q1 = (int) (0.86f * (float) P);
            for (int j = q0 - span; j < q0 + span; ++j) sum += edge[ix (la + j)];
            for (int j = q0; j < q1; ++j) { if (sum < el) { el = sum; at = j; } sum += edge[ix (la + j + span)] - edge[ix (la + j - span)]; }
            const float cut = last.voiced ? last.cut + 0.25f * ((float) at / (float) P - last.cut) : (float) at / (float) P;
            pushMark (to, to - last.at, std::clamp (cut, 0.32f, 0.84f), true);
        }
    }

    /* ------------------------------------------------------------------- between two samples --- */
    static constexpr int PH = 512;
    std::vector<float> sinc[3];                     /* full width, and two narrower ones for reading faster (a smaller throat) */
    void buildSinc()
    {
        const double cuts[3] = { 1.0, 0.84, 0.70 };
        auto bessel = [] (double x) { double s = 1, t = 1; for (int k = 1; k < 40; ++k) { t *= (x / 2 / k) * (x / 2 / k); s += t; } return s; };
        for (int b = 0; b < 3; ++b)
        {
            sinc[b].resize ((size_t) ((PH + 1) * T2));
            for (int p = 0; p <= PH; ++p)
            {
                double sum = 0; const double f = (double) p / PH;
                for (int j = 0; j < T2; ++j)
                {
                    const double x = j - (T2 / 2 - 1) - f, u = x / (T2 / 2), win = std::abs (u) < 1 ? bessel (8.6 * std::sqrt (1 - u * u)) / bessel (8.6) : 0;
                    const double a = 3.14159265358979 * x * cuts[b], y = (std::abs (a) < 1.0e-9 ? 1.0 : std::sin (a) / a) * win;
                    sinc[b][(size_t) (p * T2 + j)] = (float) y; sum += y;
                }
                for (int j = 0; j < T2; ++j) sinc[b][(size_t) (p * T2 + j)] /= (float) sum;
            }
        }
    }
    float read (const std::vector<float>& r, double p, int band = 0) const
    {
        const double fl = std::floor (p); const int64_t i = (int64_t) fl; const float f = (float) (p - fl) * PH; const int q = (int) f; const float z = f - (float) q;
        if (band == 0 && f < 0.002f) return r[ix (i)];
        const float* a = &sinc[band][(size_t) (q * T2)]; const float* b = q < PH ? a + T2 : a;
        const int64_t from = i - (T2 / 2 - 1);
        float s[4] {}, u[4] {};
        const size_t at = ix (from);
        if (at + T2 <= r.size()) { const float* x = &r[at]; for (int j = 0; j < T2; j += 4) for (int l = 0; l < 4; ++l) { s[l] += x[j + l] * a[j + l]; u[l] += x[j + l] * b[j + l]; } }
        else for (int j = 0; j < T2; ++j) { const float x = r[ix (from + j)]; s[j & 3] += x * a[j]; u[j & 3] += x * b[j]; }
        const float s0 = s[0] + s[1] + s[2] + s[3], u0 = u[0] + u[1] + u[2] + u[3];
        return s0 + z * (u0 - s0);
    }

    /* ------------------------------------------------------------------- laying them out --- */
    struct Voice
    {
        /* from one old period (A, at ts) into the next one (B, at ts + T): A rings out, B begins at its quietest spot */
        double ts = 0, T = 240, A = 0, B = 0; int64_t a = 0; bool haveB = false, singsA = false, onA = false;
        float thr = 1, gA = 1;
        float iv = 0, wphase = 0, wA = 0, wB = 0; bool ivSet = false, sings = false; uint32_t rng = 1;
        float e = 0, fit = 1, level = 0, lpf = 0, pan = 9, gl = 1, gr = 1;
        float rnd() { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return (float) (rng & 0xffffff) / 16777216.0f; }
    };
    std::array<Voice, numHarm + 1> vc;
    static float ease (double x) { return x <= 0 ? 0.0f : x >= 1 ? 1.0f : (float) (0.5 - 0.5 * std::cos (3.14159265358979 * x)); }

    /* the window: up from one place, down at another, each change as wide as asked; adds up to one where they meet */
    void piece (int v, double ts, double at, double from, double to, double mid0, double half, bool up, float thr, float g)
    {
        const int64_t i0 = std::max (done, (int64_t) std::ceil (ts + from)), i1 = (int64_t) std::ceil (ts + to);
        const int band = thr > 1.22f ? 2 : thr > 1.03f ? 1 : 0;
        for (int64_t i = i0; i < i1; ++i)
        {
            const double d = (double) i - ts;
            const float e = ease ((d - mid0 + half) / (2 * half)), w = g * (up ? e : 1.0f - e);
            if (w == 0.0f) continue;
            const double p = at + d * thr;
            if (v > 0) sung[(size_t) v - 1][ix (i)] += w * read (mono, p, band);
            else { const float l = w * read (in[0], p, band); outL[ix (i)] += l; outR[ix (i)] += stereo ? w * read (in[1], p, band) : l; }
        }
    }

    /* everything between two marks of the new voice */
    void stretch (int v, double late)
    {
        auto& x = vc[(size_t) v]; const bool harm = v > 0;
        const double src = x.ts - late; const int64_t k = (int64_t) std::floor (std::max (0.0, src)) / hop;
        const auto& s = slot (k); const Mark mk = mark (x.a);
        const bool sings = s.voiced && mk.voiced;
        x.haveB = false; x.singsA = sings;
        double per, cut = mk.cut, wide = 0.5; float loud = 1; const float thA = x.thr; float thB = 1;
        if (sings)
        {
            const float semis = std::clamp (harm ? s.harm[v - 1] : s.corr, -30.0f, 30.0f);
            const double P = periodOf (s.m), ratio = std::exp2 (semis / 12.0);
            thB = std::exp2 (std::clamp (set.throat, -12.0f, 12.0f) / 12.0f);
            if (harm) thB *= std::exp2 (std::clamp (semis, -12.0f, 12.0f) * (semis > 0 ? 0.22f : 0.08f) / 12.0f);   /* a higher singer is a smaller one */
            x.T = std::max (6.0, P / ratio); per = P / thB;
            wide = std::clamp (0.42 + 0.8 * std::abs (std::log2 (per / x.T)), 0.42, 0.62);
            /* closer together than they were: small steps just meet, large ones ring into each other as in a throat */
            if (per > x.T)
            {
                double u = std::clamp ((per / x.T - 1.03) / 0.22, 0.0, 1.0); u = u * u * (3 - 2 * u); per = x.T + u * (per - x.T);
                loud = (float) std::pow (x.T / per, 0.5 * u);           /* (many of them at once add up) */
            }
            if (std::abs (semis) < 1.0e-5f && ! harm && x.a + 1 < nMarks)
            {   /* in tune already: period by period as it came, and back onto its own place bit by bit */
                const double to = mark (x.a + 1).at;
                if (to - mk.at > 6) { x.T = to - mk.at - 0.03 * (src - mk.at); x.B = to; ++x.a; x.haveB = true; if (thB == 1) per = x.T; }
            }
        }
        else
        {
            /* no pitch here: on to the next period, exactly where it was */
            cut = 0.5;
            int64_t n = x.a + 1; while (n + 1 < nMarks && mark (n).at < src + 2 * hop) ++n;
            if (n < nMarks && mark (n).at > src + 6) { x.T = mark (n).at - src; x.B = mark (n).at; x.a = n; x.haveB = true; }
            else x.T = 5.0 * hop;
            per = x.T;
        }
        if (! x.haveB)      /* which old period comes next: the one nearest in time */
        {
            const double want = src + x.T;
            int64_t n = x.a; while (n + 1 < nMarks && std::abs (mark (n + 1).at - want) <= std::abs (mark (n).at - want)) ++n;
            if (harm && n == x.a && sings && n > 1 && mark (n - 1).voiced && x.rnd() < 0.5f) --n;     /* the same breath twice would buzz */
            x.a = n; x.B = mark (n).at;
        }
        const float gTo = harm && ! sings ? 0.28f : loud, gB = std::abs (x.gA - gTo) < 1.0e-4f ? gTo : x.gA + (gTo - x.gA) * 0.5f;          /* one s is enough for the whole choir */
        if (x.onA)
        {
            const double half = 0.5 * wide * per, out = cut * per, begin = x.T - (1.0 - cut) * per;
            piece (v, x.ts, x.A, 0, out + half, out, half, false, thA, x.gA);
            piece (v, x.ts + x.T, x.B, std::min (0.0, begin - half - x.T), 0, begin - x.T, half, true, thB, gB);
        }
        x.thr = thB; x.gA = gB; x.ts += x.T; x.A = x.B;
    }

    void lay (int v)
    {
        auto& x = vc[(size_t) v];
        const double late = v > 0 && ! isLive ? std::clamp (set.human, 0.0f, 1.0f) * sr * (0.006 + 0.0045 * (double) v) : 0.0;
        const bool on = v == 0 || ((x.sings || x.level > 0) && set.harmony > 0.0001f);
        const double until = (double) (done + hop + ahead);
        if (on && ! x.onA && x.ts < (double) done) { x.ts = (double) (done + ahead); x.gA = 0; while (x.a + 1 < nMarks && mark (x.a + 1).at <= x.ts - late) ++x.a; x.A = mark (x.a).at; }
        x.onA = on;
        if (! on) return;
        for (int guard = 0; guard < 400 && x.ts < until; ++guard) stretch (v, late);
    }

    /* the harmony voices come in here: each as loud as the lead, softer on top */
    void choir (int64_t o, float& l, float& r)
    {
        const auto& s = slot (std::max<int64_t> (0, o) / hop);
        const float a = (float) (1.0 / (0.06 * sr)), d = mono[ix (o)];
        const bool v0 = s.voiced && o > 0;
        int choirs = 0; for (int v = 1; v <= numHarm; ++v) choirs += vc[(size_t) v].sings ? 1 : 0;
        static const float share[numHarm + 1] = { 1.0f, 1.0f, 0.76f, 0.64f, 0.57f }; const float many = share[choirs];      /* more voices, not simply more level */
        if (v0) eLead += (d * d - eLead) * a;
        for (int v = 0; v < numHarm; ++v)
        {
            auto& x = vc[(size_t) v + 1];
            const float y0 = sung[(size_t) v][ix (o)];
            sung[(size_t) v][ix (o)] = 0;
            const float want1 = x.sings ? set.harmony * many : 0.0f;
            if (y0 == 0.0f && x.level == 0.0f && x.lpf == 0.0f && want1 == 0.0f) continue;
            if (v0) x.e += (y0 * y0 - x.e) * a;
            const float want = std::clamp (std::sqrt ((eLead + 1.0e-9f) / (x.e + 1.0e-9f)), 0.5f, 3.0f);
            x.fit += (want - x.fit) * a * 2.0f;
            x.level += (want1 - x.level) * slew * 0.5f; if (x.level < 1.0e-5f && want1 == 0.0f) x.level = 0;
            x.lpf += (y0 - x.lpf) * soft; if (std::abs (x.lpf) < 1.0e-15f) x.lpf = 0;
            const float y = (0.45f * y0 + 0.55f * x.lpf) * x.fit * x.level;
            static const float side[numHarm] = { -0.7f, 0.7f, -1.0f, 1.0f };
            const float p = side[v] * std::clamp (set.width, 0.0f, 1.0f);
            if (p != x.pan) { x.pan = p; x.gl = 1.41421f * std::cos (0.785398f * (1 + p)); x.gr = 1.41421f * std::sin (0.785398f * (1 + p)); }
            l += y * x.gl; r += y * x.gr;
        }
    }

    /* -------------------------------------------------------------------------------- LIVE --- */
    /* the lead without looking ahead: read a touch faster or slower, and leap by one whole period when it gets too near
     * the newest sample or too far from it. What was measured is a few milliseconds old, so it is thought ahead */
    struct Live
    {
        double at = 0, jump = 0, per = 0; float mixTo = 0, dMix = 0; bool jumping = false;
        bool voiced = false, was = false; float m = 0, cur = -1, corr = 0, ratio = 1, want = 1, rate = 0, jumpBy = 0;
        static constexpr int H = 256; float hist[H] {}; int64_t t[H] {}; int n = 0;
    } lv;

    void liveThink()
    {
        const float dt = (float) hop / (float) sr;
        auto& s = slot (kFound); int st = 0; for (int i = 1; i <= s.n; ++i) if (s.cost[i] < s.cost[st]) st = i;
        const bool tone = kFound > 0 && st < s.n;
        float like = 0; double P = 0; int64_t c = 0;
        double about = lv.voiced && lv.per > 0 ? lv.per : 0;
        if (tone && (about == 0 || std::abs (std::log2 (about / s.per[st])) > 0.4)) about = s.per[st];        /* the path knows the octave */
        if (about > 0)
        {
            const double w = std::max (1.5 * about, 4.0 * hop);
            c = now - (int64_t) ((about * 1.03 + w) / 2) - dec - 3;
            if (c > 2 * maxP) { P = measure (c, about, &like); }
        }
        const bool on = P > 0 && like > (lv.voiced ? 0.55f : 0.75f) && (tone || lv.voiced) && bassLp > 1.0e-8f;
        if (! on) { lv.voiced = false; lv.was = false; lv.n = 0; lv.want = 1; lv.per = 0; return; }
        lv.per = P; const float m = midiOf (P, sr);
        if (! lv.voiced || std::abs (m - lv.m) > 2.0f) lv.n = 0;
        lv.m = m; lv.voiced = true;
        const int q = lv.n % Live::H; lv.hist[q] = m; lv.t[q] = c; ++lv.n;
        /* where the voice is by now */
        int t[70] {}; float y[70] {}; int n = 0; const int have = std::min (lv.n, 224); const double lag = (double) (now - c) / sr;
        for (int j = 0; j < have; j += 4) { const float z = lv.hist[(lv.n - 1 - j) % Live::H]; if (j > 0 && std::abs (z - m) > 2.5f) break; t[n] = -j / 4; y[n++] = z; }
        const Fit f = fitWave (t, y, n, lag, lv.was ? lv.rate : 0); lv.rate = f.rate > 0 ? (lv.rate > 0 ? lv.rate + 0.05f * (f.rate - lv.rate) : f.rate) : 0;
        float sx = 0, sy = 0, sxx = 0, sxy = 0; int ns = 0;
        for (int j = 0; j < std::min (lv.n, 9); ++j) { const int z = (lv.n - 1 - j) % Live::H; const float ti = (float) ((double) (lv.t[z] - c) / sr); sx += ti; sy += lv.hist[z]; sxx += ti * ti; sxy += ti * lv.hist[z]; ++ns; }
        const float dv = (float) ns * sxx - sx * sx, sl = ns > 5 && dv > 1.0e-12f ? std::clamp (((float) ns * sxy - sx * sy) / dv, -40.0f, 40.0f) : 0.0f;
        const float ahead = m + 0.85f * sl * (float) ((double) (now - c) / sr), vib = f.vib;
        const float centre = n >= 12 ? f.centre + 0.5f * (ahead - vib - f.centre) : ahead;
        float note = -1;
        if (set.keys == Settings::KeysLead) for (int v = 0; v < numHarm; ++v) if (set.held[v] >= 0 && (note < 0 || std::abs (m - (float) set.held[v]) < std::abs (m - note))) note = (float) set.held[v];
        if (note < 0) note = nPitch > 0 ? stick (lv.cur, centre, lv.was) : m;
        lv.cur = note;
        const float want = note - (ahead - vib), k = pull (tauOf(), dt);
        if (! lv.was) lv.corr = want * std::max (k, 1 - std::exp (-0.020f / std::max (0.001f, tauOf())));
        lv.corr += (want - lv.corr) * k; lv.was = true;
        const float semis = std::clamp (lv.corr * std::clamp (set.amount, 0.0f, 1.0f) + (std::clamp (set.vibrato, 0.0f, 2.0f) - 1) * vib, -12.0f, 12.0f);
        lv.jumpBy = leapAt (now / hop - 1, note);
        lv.want = std::exp2 (std::clamp (semis + lv.jumpBy, -14.0f, 14.0f) / 12.0f);
    }
    /* the exact period for a leap: what lies there must fit what lies here */
    double leap (double at, double per, int dir)
    {
        const int P = (int) std::lround (per), side = std::max (3, P / 24), w = std::max (P / 2, hop); const int64_t a = (int64_t) at;
        const int st = std::max (1, w / 160);
        float best = -9; int b = P; float v[3] {};
        auto like = [&] (int p) { float xy = 0, en = 1.0e-12f; for (int j = 0; j < w; j += st) { const float x = mid[ix (a - j)], y = mid[ix (a - j - p)]; xy += x * y; en += x * x + y * y; } return 2 * xy / en; };
        for (int p = P - side; p <= P + side; ++p) { const float c = like (p); if (c > best) { best = c; b = p; } }
        v[0] = like (b - 1); v[1] = best; v[2] = like (b + 1);
        const float q = v[0] - 2 * v[1] + v[2];
        return (double) dir * (b + (q < -1.0e-9f ? std::clamp (0.5f * (v[0] - v[2]) / q, -0.5f, 0.5f) : 0.0f));
    }
    void liveSample (int64_t w, float& l, float& r)
    {
        lv.ratio += (lv.want - lv.ratio) * 0.03f * (float) (48000.0 / sr);
        if (lv.want == 1.0f && std::abs (lv.ratio - 1.0f) < 1.0e-6f) lv.ratio = 1.0f;
        lv.at += lv.ratio;
        const double gap = (double) w - lv.at, tight = T2 / 2 + 1;
        const double P = lv.voiced && lv.per > 0 ? lv.per : 5.0 * hop, len = std::min (0.6 * P, 5.0 * hop);
        if (! lv.jumping && w > 4 * maxP)
        {
            double go = 0;
            if (gap < tight + len * std::max (0.0, (double) lv.ratio - 1.0) + 1) { if (lv.voiced) go = leap (lv.at, P, -1); else if (gap < tight) go = -(near - gap); }
            else if (lv.voiced && gap > near + 1.04 * P + 2) go = leap (lv.at, P, 1);
            else if (! lv.voiced && gap > near + 0.5) go = gap - near;
            if (go != 0) { lv.jump = go; lv.jumping = true; lv.mixTo = 0; lv.dMix = (float) (1.0 / std::max (8.0, len)); }
        }
        const double top = (double) w - tight;             /* never beyond the newest sample */
        float a = read (in[0], std::min (lv.at, top)), b = stereo ? read (in[1], std::min (lv.at, top)) : a;
        if (lv.jumping)
        {
            lv.mixTo += lv.dMix;
            const float z = ease (lv.mixTo); const double p = std::min (lv.at + lv.jump, top);
            const float a2 = read (in[0], p), b2 = stereo ? read (in[1], p) : a2;
            a += z * (a2 - a); b += z * (b2 - b);
            if (lv.mixTo >= 1) { lv.at += lv.jump; lv.jumping = false; }
        }
        l = a * set.lead; r = b * set.lead;
    }

    /* ---------------------------------------------------------------- every millisecond --- */
    void step()
    {
        findKey(); makeList();
        while ((kFound + 1) * hop / dec + spanD + 1 <= thinAt)
        {
            find (++kFound);
            if (kFound - pathLag > kPath) decidePath (++kPath);
        }
        if (isLive) liveThink();
        else while (kNote + 1 <= kPath) { ++kNote; if (kNote % noteHop == 0) notePath (kNote); }
        findMarks();
        while (kCtl + 1 <= kPath - look) control (++kCtl);
        if (! isLive) lay (0);
        for (int v = 1; v <= numHarm; ++v) lay (v);
    }
};
} // namespace voice
