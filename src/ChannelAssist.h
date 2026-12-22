/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* ASSIST: looks at a few seconds of one channel and suggests a careful starting point for its EQ, compressor and gate.
 * Only faults are touched (rumble, mud, a ringing tone, harshness, a missing or hissy top, big level jumps, noise in
 * the pauses); what lies inside the normal range of its kind stays as it is. Every move is tried on the recording
 * itself, so the channel comes out as loud as it went in. No JUCE in here: the tests run it on made-up signals. */
#pragma once
#include <array>
#include <cmath>
#include <string>
#include <vector>
#include <algorithm>
#include <complex>
#include "StripEqMath.h"
#include "Console.h"

namespace assist
{
enum Kind { vocals = 0, guitar, bass, drums, synth, other, numKinds };
inline const char* kindName (int k) { static const char* n[] = { "VOCALS", "GUITAR", "BASS", "DRUMS", "SYNTH", "OTHER" }; return n[std::clamp (k, 0, numKinds - 1)]; }

static constexpr float maxEqDb = 4.0f, maxGrDb = 4.0f;

/* what is normal for a kind (vocals after the long-term average spectrum of speech, Byrne et al. 1994, the others from
   experience, with more room): the level of four zones against its middle (500 Hz - 2 kHz), per equal piece of the
   octave scale, and how far it may be off before anything is touched */
struct Profile
{
    float lowCut;                 /* below this there is nothing useful */
    float lowLo, lowHi;           /* the zone of its bottom */
    float low, mud, presence, air, tolerance;
    bool mayBrighten;             /* a dark bass or synth is meant that way */
    int compType;                 /* Session::CompType */
    float ratioInv, attack, release, calm;   /* calm: level differences up to this many dB are just playing */
};
inline const Profile& profile (int k)
{
    static const Profile p[numKinds] = {
        { 80,  100, 200,   0,  3, -10, -16, 4.5f, true,  3, 1.0f / 3, 10, 100, 7 },     /* vocals */
        { 70,   90, 180,   0,  4,  -7, -26, 5.0f, false, 3, 1.0f / 3, 10, 100, 8 },     /* guitar */
        { 28,   45, 130,  16, 10, -14, -34, 7.0f, false, 4, 1.0f / 2,  8, 300, 4 },     /* bass */
        { 28,   45, 120,  13,  4,  -2,  -4, 10.0f, true, 1, 1.0f / 6,  3,  60, 12 },    /* drums: kick and hats alone leave the middle empty */
        { 28,   45, 130,   5,  3,  -9, -20, 8.0f, false, 2, 1.0f / 2, 40, 250, 9 },     /* synth */
        { 28,   45, 130,   3,  2,  -7, -18, 8.0f, false, 4, 1.0f / 2,  8, 300, 9 } };   /* other */
    return p[std::clamp (k, 0, numKinds - 1)];
}

/* the settings for one AMOUNT, as the mixer's EQ, compressor and gate take them */
struct Settings
{
    float hp = 20, freq[4] { 80, 400, 2500, 9000 }, gain[4] {}, q[4] { 0.7f, 0.7f, 0.7f, 0.7f };
    bool eq = false, comp = false, gate = false;
    float thr = 0, ratioInv = 0.5f, attack = 8, release = 300, out = 0, gateDb = -45;
};

struct Result
{
    bool heard = false;                                   /* enough sound to say anything */
    int kind = other;
    float hp = 20, freq[4] { 80, 400, 2500, 9000 }, full[4] {}, q[4] { 0.7f, 0.7f, 0.7f, 0.7f };   /* the whole correction (AMOUNT 100 %) */
    float grFull = 0;                                     /* the compression at 100 %, dB on average */
    bool gate = false; float gateDb = -45;
    static constexpr int steps = 9;
    float thr[steps] {}, out[steps] {};                   /* threshold and level match in steps of 12.5 % */
    float zones[4] {};                                    /* measured: bottom, mud, presence, air against the middle, dB */
    float spread = 0;                                     /* measured level differences, dB */
    bool ring = false;                                    /* one of the bells sits on a ringing tone */

    bool good() const { return hp <= 20.5f && ! gate && grFull < 0.6f && std::none_of (full, full + 4, [] (float g) { return std::abs (g) >= 1.0f; }); }

    Settings at (float amount) const
    {
        Settings s;
        amount = std::clamp (amount, 0.0f, 1.0f);
        const auto& p = profile (kind);
        s.ratioInv = p.ratioInv; s.attack = p.attack; s.release = p.release; s.gateDb = gateDb;
        for (int b = 0; b < 4; ++b)
        {
            s.freq[b] = freq[b]; s.q[b] = q[b];
            s.gain[b] = std::clamp (full[b] * amount, -maxEqDb, maxEqDb);
            s.eq = s.eq || std::abs (s.gain[b]) > 0.05f;
        }
        const bool any = amount > 0.02f && ! good();
        s.hp = any ? hp : 20.0f;
        s.eq = s.eq || s.hp > 20.5f;
        s.gate = any && gate;
        const float x = amount * (steps - 1); const int i = std::min (steps - 2, (int) x); const float f = x - (float) i;
        s.thr = thr[i] + (thr[i + 1] - thr[i]) * f;
        s.out = out[i] + (out[i + 1] - out[i]) * f;
        s.comp = any && (grFull >= 0.6f || std::abs (s.out) > 0.25f);   /* its output also keeps the level the same */
        return s;
    }
};

/* --- the pieces ------------------------------------------------------------------------------------------------ */
inline double db10 (double p) { return 10.0 * std::log10 (std::max (1.0e-14, p)); }
inline float percentile (std::vector<float> v, float p)
{
    if (v.empty()) return -100.0f;
    const size_t i = (size_t) std::clamp (p * (float) (v.size() - 1) + 0.5f, 0.0f, (float) (v.size() - 1));
    std::nth_element (v.begin(), v.begin() + (long) i, v.end());
    return v[i];
}

inline void fft (std::vector<std::complex<float>>& a)
{
    const size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; ++i) { size_t bit = n >> 1; for (; j & bit; bit >>= 1) j ^= bit; j ^= bit; if (i < j) std::swap (a[i], a[j]); }
    for (size_t len = 2; len <= n; len <<= 1)
    {
        const double ang = -2.0 * 3.14159265358979 / (double) len;
        std::vector<std::complex<float>> w (len / 2);
        for (size_t k = 0; k < len / 2; ++k) w[k] = { (float) std::cos (ang * (double) k), (float) std::sin (ang * (double) k) };
        for (size_t i = 0; i < n; i += len)
            for (size_t k = 0; k < len / 2; ++k) { const auto u = a[i + k], v = a[i + k + len / 2] * w[k]; a[i + k] = u + v; a[i + k + len / 2] = u - v; }
    }
}

/* the mixer's EQ on a recording, the settings standing still */
inline void runEq (std::vector<float>& d, const Settings& s, double sr, bool console)
{
    if (s.hp > 20.5f)
    {
        const float hw = (float) std::tan (3.14159265358979 * s.hp / sr), g1 = hw / (1.0f + hw), a1 = 1.0f / (1.0f + hw * (hw + 1.0f)), a2 = hw * a1, a3 = hw * a2;
        float z = 0, i1 = 0, i2 = 0;
        for (auto& x : d)
        {
            const float v = g1 * (x - z), lp = v + z; z = lp + v;
            const float y = x - lp, v3 = y - i2, v1 = a1 * i1 + a2 * v3, v2 = i2 + a2 * i1 + a3 * v3;
            i1 = 2 * v1 - i1; i2 = 2 * v2 - i2; x = y - v1 - v2;
        }
    }
    for (int b = 0; b < 4; ++b)
    {
        if (std::abs (s.gain[b]) < 0.005f) continue;
        const auto k = StripEqMath::coef (StripEqMath::typeOf (b), s.freq[b], s.gain[b], s.q[b], sr, console);
        float i1 = 0, i2 = 0;
        for (auto& x : d)
        {
            const float v3 = x - i2, v1 = k.a1 * i1 + k.a2 * v3, v2 = i2 + k.a2 * i1 + k.a3 * v3;
            i1 = 2 * v1 - i1; i2 = 2 * v2 - i2; x = k.m0 * x + k.m1 * v1 + k.m2 * v2;
        }
    }
}

/* the mixer's compressor on a recording (console: D4WN's own, otherwise the engine's); returns how much it turned
   down on average while there was sound */
inline float runComp (std::vector<float>& d, const Settings& s, double sr, bool console, const std::vector<char>& on, int block, bool progAttack)
{
    double sum = 0; long cnt = 0;
    if (console)
    {
        ConsoleCompDsp c; c.prepare (sr); c.progAttack = progAttack;
        for (size_t i = 0; i < d.size(); i += 16)
        {
            const int n = (int) std::min<size_t> (16, d.size() - i);
            c.process (&d[i], &d[i], n, s.thr, s.ratioInv, s.attack, s.release, s.out);
            if (on[std::min (on.size() - 1, i / (size_t) block)]) { sum += c.lastGrDb(); ++cnt; }
        }
    }
    else
    {
        const double lt = std::log10 (0.01), aF = std::pow (10.0, lt / (s.attack * sr / 1000.0)), rF = std::pow (10.0, lt / (s.release * sr / 1000.0));
        const float og = std::pow (10.0f, s.out / 20.0f), th = std::pow (10.0f, s.thr / 20.0f);
        double lvl = 0; float last = 0;
        for (size_t i = 0; i < d.size(); ++i)
        {
            last = last * 0.9f + std::abs (d[i]) * 0.1f;
            lvl = (lvl - last) * (last > th ? aF : rF) + last;
            float g = 1.0f;
            if (lvl > th) g = (float) ((th + (lvl - th) * s.ratioInv) / lvl);
            d[i] *= g * og;
            if ((i & 15) == 0 && on[std::min (on.size() - 1, i / (size_t) block)]) { sum -= 20.0 * std::log10 (std::max (1.0e-6f, g)); ++cnt; }
        }
    }
    return cnt > 0 ? (float) (sum / (double) cnt) : 0.0f;
}

/* loudness as the ear weighs it (BS.1770's K curve), over the parts with sound */
inline double loudness (const std::vector<float>& d, double sr, const std::vector<char>& on, int block)
{
    const auto sh = StripEqMath::coef (StripEqMath::highShelf, 1500.0f, 4.0f, 0.7f, sr);
    const float hw = (float) std::tan (3.14159265358979 * 38.0 / sr), a1 = 1.0f / (1.0f + hw * (hw + 2.0f)), a2 = hw * a1, a3 = hw * a2;
    float i1 = 0, i2 = 0, j1 = 0, j2 = 0; double sum = 0; long n = 0;
    for (size_t i = 0; i < d.size(); ++i)
    {
        float x = d[i];
        { const float v3 = x - i2, v1 = sh.a1 * i1 + sh.a2 * v3, v2 = i2 + sh.a2 * i1 + sh.a3 * v3; i1 = 2 * v1 - i1; i2 = 2 * v2 - i2; x = sh.m0 * x + sh.m1 * v1 + sh.m2 * v2; }
        { const float v3 = x - j2, v1 = a1 * j1 + a2 * v3, v2 = j2 + a2 * j1 + a3 * v3; j1 = 2 * v1 - j1; j2 = 2 * v2 - j2; x = x - 2 * v1 - v2; }
        if (on[std::min (on.size() - 1, i / (size_t) block)]) { sum += (double) x * x; ++n; }
    }
    return db10 (n > 0 ? sum / (double) n : 0.0);
}

/* --- the assistant ---------------------------------------------------------------------------------------------- */
inline Result suggestChannel (const std::vector<float>& left, const std::vector<float>& right, double sr, int kind, bool console, bool mayGate)
{
    Result r; r.kind = std::clamp (kind, 0, numKinds - 1);
    const auto& p = profile (r.kind);
    for (int b = 0; b < 4; ++b) r.q[b] = 0.7f;
    const size_t n = std::min (left.size(), right.size());
    const int block = std::max (1, (int) (0.05 * sr));
    if (n < (size_t) (2.0 * sr)) return r;
    std::vector<float> m (n);
    for (size_t i = 0; i < n; ++i) m[i] = 0.5f * (left[i] + right[i]);

    /* where there is sound: 50 ms pieces within 30 dB of the loud ones */
    std::vector<float> rms, peak;
    for (size_t i = 0; i + (size_t) block <= n; i += (size_t) block)
    {
        double e = 0; float pk = 0;
        for (int k = 0; k < block; ++k) { const float x = m[i + (size_t) k]; e += (double) x * x; pk = std::max (pk, std::max (std::abs (left[i + (size_t) k]), std::abs (right[i + (size_t) k]))); }
        rms.push_back ((float) db10 (e / block)); peak.push_back (20.0f * std::log10 (std::max (1.0e-6f, pk)));
    }
    const float loud = percentile (rms, 0.95f);
    if (loud < -55.0f) return r;
    std::vector<char> on (rms.size());
    int active = 0;
    for (size_t i = 0; i < rms.size(); ++i) { on[i] = rms[i] > std::max (loud - 30.0f, -65.0f); active += on[i]; }
    if (active * 0.05 < 1.0) return r;
    r.heard = true;

    /* the spectrum in sixths of an octave, 20 Hz to 16 kHz, summed over the pieces with sound */
    size_t N = 8192; while ((double) N < 0.12 * sr) N <<= 1;
    constexpr int perOct = 6, bands = 58;
    const double f0 = 20.0;
    std::vector<std::vector<double>> frames;
    std::vector<double> avg (bands, 0.0);
    std::vector<std::complex<float>> buf (N);
    std::vector<float> win (N);
    for (size_t i = 0; i < N; ++i) win[i] = 0.5f - 0.5f * (float) std::cos (2.0 * 3.14159265358979 * (double) i / (double) N);
    for (size_t s = 0; s + N <= n; s += N / 2)
    {
        if (! on[std::min (on.size() - 1, (s + N / 2) / (size_t) block)]) continue;
        for (size_t i = 0; i < N; ++i) buf[i] = m[s + i] * win[i];
        fft (buf);
        std::vector<double> f (bands, 0.0);
        for (int b = 0; b < bands; ++b)
        {
            const double lo = f0 * std::pow (2.0, (b - 0.5) / perOct) * (double) N / sr, hi = f0 * std::pow (2.0, (b + 0.5) / perOct) * (double) N / sr;
            /* narrow bands at the bottom share a bin: weigh by overlap */
            for (int k = std::max (1, (int) std::floor (lo - 0.5)); k <= (int) std::ceil (hi + 0.5) && k < (int) N / 2; ++k)
            {
                const double w = std::min (hi, k + 0.5) - std::max (lo, k - 0.5);
                if (w > 0) f[(size_t) b] += w * (double) std::norm (buf[(size_t) k]);
            }
            avg[(size_t) b] += f[(size_t) b];
        }
        frames.push_back (std::move (f));
    }
    if (frames.empty()) return r;
    auto freqOf = [&] (int b) { return (float) (f0 * std::pow (2.0, (double) b / perOct)); };
    auto zone = [&] (float lo, float hi) { double e = 0; int c = 0; for (int b = 0; b < bands; ++b) if (freqOf (b) >= lo && freqOf (b) <= hi) { e += avg[(size_t) b]; ++c; } return db10 (c > 0 ? e / c : 0.0); };
    const double mid = zone (500, 2000);

    /* RUMBLE: below the lowest useful note something is still moving */
    double under = 0, all = 0;
    for (int b = 0; b < bands; ++b) { if (freqOf (b) < p.lowCut * 0.8f) under += avg[(size_t) b]; all += avg[(size_t) b]; }
    if (db10 (under) - db10 (all) > -26.0) r.hp = p.lowCut;

    /* TONE: only what is further off than its tolerance; that is brought back inside, not to the exact middle */
    const float tol = p.tolerance;
    r.zones[0] = (float) (zone (p.lowLo, p.lowHi) - mid); r.zones[1] = (float) (zone (200, 450) - mid);
    r.zones[2] = (float) (zone (2500, 6000) - mid); r.zones[3] = (float) (zone (8000, 14000) - mid);
    auto over = [tol] (double dev, float extra = 0.0f) { const double t = tol + extra; return dev > t ? dev - 0.4 * t : dev < -t ? dev + 0.4 * t : 0.0; };
    const double low = over (r.zones[0] - p.low), mud = over (r.zones[1] - p.mud),
                 pres = over (r.zones[2] - p.presence), air = over (r.zones[3] - p.air, 1.0f);
    auto limit = [] (double x) { return (float) std::clamp (x, -2.0 * maxEqDb, 2.0 * maxEqDb); };
    r.freq[0] = std::sqrt (p.lowLo * p.lowHi); 
    /* a missing bottom is mostly just a high part: only drums get some back, and only when there is something to lift */
    r.full[0] = limit (low > 0 ? -low : r.kind == drums && low > -9.0 ? -low * 0.7 : 0.0);
    r.freq[1] = 300.0f; r.full[1] = limit (std::min (0.0, -mud));                     /* mud is only ever taken out */
    r.freq[2] = 3800.0f; r.full[2] = limit (pres > 0 ? -pres : p.mayBrighten ? std::max (0.0, -pres * 0.7 - std::abs (r.full[1])) : 0.0);
    r.freq[3] = 9000.0f; r.full[3] = limit (air > 0 ? -air : p.mayBrighten ? std::max (0.0, -air * 0.7 - std::abs (r.full[1])) : 0.0)   /* (mud out already makes it clearer) */;

    /* A RINGING TONE: one narrow band stands out, in nearly every moment. Several at once are the harmonics of a held
       note and stay */
    auto excess = [&] (const std::vector<double>& s, int b) {
        std::vector<float> around;
        for (int k = b - 7; k <= b + 7; ++k) if (k >= 0 && k < bands && std::abs (k - b) > 1) around.push_back ((float) db10 (s[(size_t) k]));
        return (float) db10 (s[(size_t) b]) - percentile (around, 0.5f);
    };
    int best = -1, peaks = 0; float bestEx = 0;
    if (r.kind != bass && r.kind != synth)
        for (int b = 0; b < bands; ++b)
        {
            if (freqOf (b) < 180 || freqOf (b) > 7000) continue;
            const float e = excess (avg, b);
            const double here = avg[(size_t) b];
            if (e < 6.5f || here < avg[(size_t) std::max (0, b - 1)] || here < avg[(size_t) std::min (bands - 1, b + 1)]) continue;
            ++peaks;
            if (freqOf (b) < 480 && r.kind != drums) continue;         /* down there it is the notes themselves */
            if (e > bestEx) { bestEx = e; best = b; }
        }
    if (best >= 0 && peaks <= 2)
    {
        int often = 0;
        for (auto& f : frames) often += excess (f, best) > 4.0f;
        if (often >= (int) (0.7 * (double) frames.size()))
        {
            /* the exact spot between the bands */
            const double a = db10 (avg[(size_t) std::max (0, best - 1)]), c = db10 (avg[(size_t) best]), d = db10 (avg[(size_t) std::min (bands - 1, best + 1)]);
            const double den = a - 2 * c + d, shift = std::abs (den) > 1e-6 ? std::clamp (0.5 * (a - d) / den, -0.5, 0.5) : 0.0;
            const float f = (float) (f0 * std::pow (2.0, (best + shift) / perOct));
            const int slot = f < 1100.0f ? 1 : 2;
            const float cut = limit (-(bestEx - 3.0f));
            if (cut < r.full[slot] + 1.0f) { r.freq[slot] = f; r.full[slot] = std::min (cut, r.full[slot]); r.q[slot] = 2.5f; r.ring = true; }
        }
    }
    for (auto& g : r.full) if (std::abs (g) < 1.0f) g = 0;            /* too small to be worth a move */

    /* LEVEL JUMPS: how far apart are loud and quiet moments? A quarter of a second at a time, so a word or a hit
       counts, not its tail */
    std::vector<float> phrase;
    for (size_t i = 0; i + 5 <= rms.size(); i += 5)
    {
        float x = -100; for (size_t k = i; k < i + 5; ++k) x = std::max (x, rms[k]);
        if (x > loud - 30.0f) phrase.push_back (x);
    }
    r.spread = percentile (phrase, 0.92f) - percentile (phrase, 0.2f);
    r.grFull = std::clamp ((r.spread - p.calm) * 0.9f, 0.0f, 2.0f * maxGrDb);
    if (r.grFull < 1.2f) r.grFull = 0;

    /* NOISE IN THE PAUSES: quiet but not silent, and far enough below the playing to be told apart */
    if (mayGate)
    {
        std::vector<float> rest, play;
        for (size_t i = 0; i < on.size(); ++i) (on[i] ? play : rest).push_back (peak[i]);
        if (rest.size() * 10 >= on.size())
        {
            const float noise = percentile (rest, 0.6f), quietest = percentile (play, 0.08f), thr = noise + 6.0f;
            if (noise > -72.0f && thr < quietest - 4.0f) { r.gate = true; r.gateDb = std::clamp (thr, -80.0f, -10.0f); }
        }
    }

    /* try it on the recording: the threshold for the wanted compression, and the level it needs to stay as loud */
    std::vector<float> cut; std::vector<char> con;                    /* ten seconds with sound are enough */
    for (size_t i = 0; i < on.size() && con.size() < 200; ++i)
        if (on[i] || (i > 0 && on[i - 1])) { cut.insert (cut.end(), m.begin() + (long) (i * (size_t) block), m.begin() + (long) ((i + 1) * (size_t) block)); con.push_back (on[i]); }
    const double before = loudness (cut, sr, con, block);
    const bool prog = p.compType == 4;
    for (int st = 0; st < Result::steps; ++st)
    {
        auto s = r.at ((float) st / (float) (Result::steps - 1));
        auto eqd = cut; runEq (eqd, s, sr, console);
        s.out = 0;
        /* at 0 %: the point where it would just begin to work, so everything between moves evenly */
        const float want = r.grFull > 0 ? std::max (0.06f, std::min (maxGrDb, r.grFull * (float) st / (float) (Result::steps - 1))) : 0.0f;
        float thr = 0;
        auto done = eqd;
        if (want > 0.05f)
        {
            float lo = -40, hi = 0;
            for (int it = 0; it < 7; ++it) { s.thr = 0.5f * (lo + hi); done = eqd; (runComp (done, s, sr, console, con, block, prog) > want ? lo : hi) = s.thr; }
            thr = hi; s.thr = thr; done = eqd; runComp (done, s, sr, console, con, block, prog);
        }
        r.thr[st] = thr;
        r.out[st] = (float) std::clamp (before - loudness (done, sr, con, block), -9.0, 12.0);
    }
    return r;
}

/* in short words, for the card */
inline std::string eqWords (const Result& r)
{
    std::vector<std::pair<float, std::string>> w;
    if (r.hp > 20.5f) w.push_back ({ 9.0f, "rumble out" });
    auto add = [&] (float g, const char* less, const char* more) { if (std::abs (g) >= 1.0f) w.push_back ({ std::abs (g), g < 0 ? less : more }); };
    add (r.full[0], "less boom", "more bottom");
    const bool ring1 = r.ring && r.q[1] > 2.0f, ring2 = r.ring && r.q[2] > 2.0f;
    add (r.full[1], ring1 ? "ringing tamed" : "less mud", "more body");
    add (r.full[2], ring2 ? "ringing tamed" : "less harsh", "clearer");
    add (r.full[3], "less hiss", "more air");
    if (w.empty()) return "fine as it is";
    std::stable_sort (w.begin(), w.end(), [] (auto& a, auto& b) { return a.first > b.first; });
    return w.size() == 1 ? w[0].second : w[0].second + ", " + w[1].second;
}
inline std::string compWords (const Result& r) { return r.grFull < 0.6f ? "level is even" : r.grFull < 4.0f ? "a bit calmer" : "jumps evened out"; }
inline std::string gateWords (const Result& r) { return r.gate ? "pauses quieter" : "not needed"; }
}
