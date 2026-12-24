/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* LISTEN AND MASTER, the head. It hears what kind of music it is (MasterEar.h, and what the song itself knows about its tracks),
 * decides like a careful mastering engineer - first of all: do no harm - and then TRIES it: the recorded 15 seconds run through the
 * chain, the result is measured against the mix at the same loudness, and whatever got lost (bass, punch, balance) is given back
 * or taken less of. Only what passed that test is set.
 *
 * Where the numbers come from: the long-term spectrum of 12345 popular songs (Elowsson and Friberg, AES 142, 2017): how it falls,
 * that songs differ most in the bass and the top (so a deviation there means little), that drums raise both, and the advice to
 * correct only partly and only what stands out. A target like that is for whole songs - a drum loop or a flute is never bent to it. */
#pragma once
#include "MasterDsp.h"
#include "MasterEar.h"
#include <future>
#include <string>

namespace mind
{
enum Material { drums, bass, voice, solo, chords, beat, song, numMaterials };
inline const char* materialName (int m) { static const char* n[] = { "ONLY DRUMS", "ONLY A BASS", "A VOICE ALONE", "ONE INSTRUMENT ALONE", "CHORDS, NO DRUMS", "DRUMS AND BASS", "A WHOLE SONG" }; return n[m]; }

/* what the song knows: which kinds of tracks are playing. Nothing known: all false */
struct Hint { bool drums = false, bass = false, voice = false, single = false, tones = false, unknown = false; int count = 0; bool any() const { return count > 0 && ! unknown; } };

inline int materialOf (const ear::Heard& h, const Hint& k)
{
    if (k.any())
    {
        const bool tonal = k.tones || k.single;
        if (k.voice && ! k.drums && ! k.bass && ! tonal) return voice;
        if (k.drums && ! k.bass && ! tonal && ! k.voice) return drums;
        if (k.bass && ! k.drums && ! tonal && ! k.voice) return bass;
        if (k.single && k.count == 1) return solo;
        if (tonal && ! k.drums && ! k.voice && ! k.bass) return chords;
        if (k.drums && k.bass && ! tonal && ! k.voice) return beat;
        if (k.drums && (tonal || k.voice)) return song;
        if (! k.drums) return h.lowShare > -12 ? song : chords;
    }
    /* by ear alone (limits from 100 recordings and renders of every kind, tests/mind_test.cpp holds the synthetic ones) */
    const bool low = h.lowShare > -5;
    if (! low)
    {
        if (h.single > 0.28 && h.glide > 11 && h.sideAll < 0.05 && h.lowShare < -8) return voice;
        if (h.percussive < 0.13 && h.single > 0.55 && h.sideAll < 0.4) return solo;
        if (h.percussive > 0.5) return drums;                                                                   /* hats, claps, a shaker */
        return h.lowShare > -9 && h.percussive > 0.33 ? song : chords;
    }
    if (h.topShare < -40 && h.single > 0.22 && h.wander > 3.5 && h.sideAll < 0.02) return bass;                /* nothing on top, and it walks */
    if (h.lowShare < 0 && h.single > 0.28 && h.glide > 17 && h.sideAll < 0.01 && h.percussive < 0.42) return voice;
    if (h.sideAll < 0.004 && (h.single < 0.1 || h.wander < 2.7 || h.wander > 25 || h.percussive > 0.7) && h.percussive > 0.33) return drums;      /* its lowest note stays where it is: a kick */
    if (h.sideAll < 0.004) return beat;
    return song;
}

/* what may be done to which music */
struct Rules
{
    double lowMin, lowMax, airMin, airMax;      /* LOW END, AIR (dB) */
    double tone;                                /* how much of what stands out is corrected */
    double dynamics, glue, exciter, widthMax;
    double limitMost, punchMost, tilt, clip;    /* the limiter's average, how much punch may go, how far bass, middle and top may drift apart (dB) */
};
inline const Rules& rules (int m)
{
    static const Rules r[numMaterials] = {
        /* drums  */ { -0.5, 1.5, -1.0, 1.5, 0.25, 0.12, 0.18, 0.05, 1.00, 3.0, 2.0, 1.8, 2.0 },
        /* bass   */ { -0.5, 1.0,  0.0, 0.0, 0.00, 0.28, 0.15, 0.00, 1.00, 3.0, 2.0, 1.5, 0.0 },
        /* voice  */ { -1.0, 0.0, -1.5, 2.0, 0.30, 0.32, 0.25, 0.10, 1.00, 3.0, 3.0, 1.5, 0.5 },
        /* solo   */ { -0.5, 0.0, -1.0, 1.0, 0.20, 0.15, 0.15, 0.03, 1.00, 2.5, 2.0, 1.5, 0.0 },
        /* chords */ { -1.0, 1.0, -1.5, 1.5, 0.25, 0.10, 0.20, 0.06, 1.08, 2.5, 1.5, 1.2, 0.0 },
        /* beat   */ { -0.5, 1.5, -0.7, 1.5, 0.30, 0.16, 0.22, 0.10, 1.05, 3.5, 2.5, 1.8, 1.5 },
        /* song   */ { -1.5, 3.0, -2.5, 3.0, 0.50, 0.24, 0.30, 0.15, 1.15, 4.0, 3.0, 1.5, 1.0 } };
    return r[m];
}

/* the average song in third octaves, dB against 1 kHz; more drums: a little more of both ends */
inline double usual (double hz, double percussive)
{
    auto density = [] (double f) { const double x = 60.0 * std::log2 (f / 30.0); return x < 100 ? -0.000907 * x * x + 0.256 * x - 32.942 : -0.000183 * x * x + 0.0213 * x - 16.735; };
    const double d = density (std::max (30.0, hz)) - density (1000.0) + 10.0 * std::log10 (hz / 1000.0), p = std::clamp ((percussive - 0.35) * 8.0, -1.5, 1.5);
    /* music made for clubs and streaming since then carries more below 100 Hz */
    return d + (hz < 110 ? 3.0 + p : hz > 5000 ? 1.0 + p : 0.0);
}
/* so much is normal: songs differ most at the ends */
inline double tolerance (double hz) { return hz < 110 ? 5.0 : hz < 200 ? 3.5 : hz < 4500 ? 2.5 : hz < 9000 ? 3.5 : 5.0; }

struct Plan
{
    int material = song; ear::Heard heard; bool ok = false, byEar = true;
    double inGain = 0, lowCut = 0, lowEnd = 0, air = 0, bellDb[3] {}, dynamics = 0, glue = 0, exciter = 0, width = 1, drive = 0;
    double bandRef[3] { -22, -21, -33 }, bandMake[3] {}, glueRef = -21, glueMake = 0, clip = 1.5;
    /* the test: the master against the mix, at the same loudness */
    double before = -70, clean = -70, after = -70;      /* LUFS. clean: the mix untouched, only turned down until its peaks fit */
    double hand = 1, cost = 0;             /* how much of the plan stood the test: 1, 0.5 or 0 */
    double bassChange = 0, bodyChange = 0, topChange = 0, punchBefore = 0, punchAfter = 0, limiter = 0;
    bool reached = true, clipOff = false; int trials = 0;
};

inline void into (const Plan& p, MasterParams& m)
{
    m.engine = 2; m.inGain = (float) p.inGain; m.lowCut = (float) p.lowCut; m.lowEnd = (float) p.lowEnd; m.air = (float) p.air; m.dynamics = (float) p.dynamics; m.glue = (float) p.glue;
    m.exciter = (float) p.exciter; m.width = (float) p.width; m.drive = (float) p.drive; m.glueRef = (float) p.glueRef; m.glueMake = (float) p.glueMake; m.clip = (float) p.clip;
    for (int k = 0; k < 3; ++k) { m.bellDb[k] = (float) p.bellDb[k]; m.bandRef[k] = (float) p.bandRef[k]; m.bandMake[k] = (float) p.bandMake[k]; }
}

struct Trial { double lufs, punch, limiter; ear::Bands bands; };
inline Trial tryIt (const Plan& p, const std::vector<float>& L, const std::vector<float>& R, double fs, bool dyn, bool lim, float ceiling)
{
    MasterDsp d; d.metering = false; d.prepare (fs); MasterParams m; into (p, m); m.ceilingDb = ceiling; m.on[1] = m.on[2] = dyn; m.on[5] = lim; MasterMeters me;
    auto l = L, r = R; const size_t lead = std::min (l.size() / 4, (size_t) (fs * 1.5));
    /* a run-up first: the followers are where they would be in the middle of the song */
    { std::vector<float> a (L.begin(), L.begin() + (long) lead), b (R.begin(), R.begin() + (long) lead); float* c[2] = { a.data(), b.data() }; d.process (c, 2, (int) lead, m, me); d.limiterAverage(); }
    for (size_t i = 0; i < l.size(); i += 4096) { float* c[2] = { l.data() + i, r.data() + i }; d.process (c, 2, (int) std::min<size_t> (4096, l.size() - i), m, me); }
    return { ear::loudness (l, r, fs).integrated, ear::punch (l, r, fs), d.limiterAverage(), ear::spectrum (l, r, fs) };
}

/* the plan, tried out and corrected until it holds */
inline Plan settle (Plan p, const std::vector<float>& L, const std::vector<float>& R, double fs, float ceiling, double target, const std::atomic<bool>* stop)
{
    const auto& h = p.heard; Rules r = rules (p.material);
    /* who asks for LOUD or CLUB wants it to give a little more */
    { const double push = std::clamp (-14.0 - target, 0.0, 6.0); r.limitMost += 0.5 * push; r.punchMost += 0.25 * push; r.tilt += 0.2 * push; r.clip += r.clip > 0 ? 0.25 * push : 0.0; }
    /* where the compressors measure from: this song's own levels, after the EQ */
    p.drive = 0; p.clip = 0; auto eq = tryIt (p, L, R, fs, false, false, ceiling); ++p.trials;
    p.bandRef[0] = ear::region (eq.bands, 25, 130); p.bandRef[1] = ear::region (eq.bands, 160, 3500); p.bandRef[2] = ear::region (eq.bands, 4000, 16000);
    for (auto& b : p.bandRef) b = std::max (b, -48.0);
    p.glueRef = ear::region (eq.bands, 160, 16000);

    /* what they take, they give back: band by band */
    auto shape = [] (const ear::Bands& b, double lo, double hi) { return ear::region (b, lo, hi); };
    for (int k = 0; k < 2; ++k)
    {
        auto t = tryIt (p, L, R, fs, true, false, ceiling); ++p.trials;
        const double lo = shape (eq.bands, 25, 130) - shape (t.bands, 25, 130), mi = shape (eq.bands, 200, 3000) - shape (t.bands, 200, 3000), hi = shape (eq.bands, 5000, 14000) - shape (t.bands, 5000, 14000);
        const double all = k == 0 ? std::clamp (0.5 * (lo + mi), 0.0, 4.0) * 0.0 + std::max (0.0, std::min ({ lo, mi, std::max (hi, 0.0) })) : 0.0;
        p.glueMake += all; const double give[] = { lo - all, mi - all, hi - all };
        for (int b = 0; b < 3; ++b) p.bandMake[b] = std::clamp (p.bandMake[b] + (p.bandRef[b] > -47 ? give[b] : 0.0), -2.0, 5.0);
    }

    /* loud enough - but the music decides how far it goes. Then: is everything still there? */
    const double punch0 = ear::punch (L, R, fs); p.punchBefore = punch0; p.clip = p.clipOff ? 0.0 : r.clip; /* the mix as it is, only turned down until its peaks fit: that much is always possible without touching anything */
    double pk = 0; for (size_t i = 0; i < L.size(); ++i) pk = std::max ({ pk, (double) std::abs (L[i]), (double) std::abs (R[i]) });
    const double clean = p.before - std::max (0.0, 20 * std::log10 (std::max (1e-6, pk)) - ceiling);
    double goal = std::max (target, std::min (clean, -7.0)); p.drive = std::clamp (goal + 18.0, 0.0, 12.0); Trial t {};
    const auto mix = ear::spectrum (L, R, fs);
    auto against = [&mix] (const ear::Bands& b, double lo, double hi, double lo2, double hi2) { return (ear::region (b, lo, hi) - ear::region (mix, lo, hi)) - (ear::region (b, lo2, hi2) - ear::region (mix, lo2, hi2)); };
    const bool hasLow = h.lowShare > -9, hasTop = h.topShare > -40;
    /* closing in from both sides: the loudest that still holds against the quietest that was too much */
    double tooMuch = 1.0e9, held = -1.0e9; Plan good = p; Trial goodTrial {}; bool any = false;
    for (int k = 0; k < 10; ++k)
    {
        if (stop != nullptr && stop->load()) { p.ok = false; return p; }
        t = tryIt (p, L, R, fs, true, true, ceiling); ++p.trials;
        const double low = hasLow ? against (t.bands, 32, 110, 200, 3000) - 0.8 * p.lowEnd : 0, high = hasTop ? against (t.bands, 5000, 14000, 200, 3000) - 0.7 * p.air : 0;
        /* a snare pressed flat looks like more bass and more top: the middle is missing */
        const double drift = std::max ({ low, 0.5 * (low + high), high * 0.8 }) - r.tilt;
        const double over = std::max ({ t.limiter - r.limitMost, (punch0 - t.punch) - r.punchMost, t.limiter > 0.15 ? drift : 0.0 });
        /* the bass has to be there at the end, as much as was meant */
        const double lost = hasLow ? std::min (p.lowEnd, 0.0) * 0.8 - against (t.bands, 32, 110, 200, 3000) : 0.0;
        if (lost > 0.25 && k < 7) { p.bandMake[0] = std::clamp (p.bandMake[0] + lost, -2.0, 6.0); p.dynamics *= 0.9; if (p.dynamics < 0.01) p.lowEnd = std::min (p.lowEnd + lost, 3.0); any = false; held = -1.0e9; continue; }
        double next;
        if (over > 0.15 && t.lufs > clean + 0.2) { tooMuch = std::min (tooMuch, t.lufs); next = std::max ({ clean, held > -100 ? 0.5 * (held + tooMuch) : -100.0, t.lufs - std::clamp (over * 0.7, 0.4, 2.5) }); if (held > -100 && tooMuch - held < 0.5) break; }
        else
        {
            if (t.lufs > held) { held = t.lufs; const int n = p.trials; good = p; good.trials = n; goodTrial = t; any = true; }
            if (std::abs (goal - t.lufs) < 0.25 || (goal > t.lufs && p.drive >= 11.99) || (goal < t.lufs && p.drive <= 0.01) || tooMuch - held < 0.5) break;
            next = tooMuch < 100 ? std::min (goal, 0.5 * (held + tooMuch)) : goal;
        }
        p.drive = std::clamp (p.drive + (next - t.lufs) * 1.08, 0.0, 12.0);
    }
    if (any) { const int n = p.trials; p = good; p.trials = n; t = goodTrial; }
    p.clean = clean; p.after = t.lufs; p.punchAfter = t.punch; p.limiter = t.limiter; p.reached = t.lufs > target - 0.6;
    if (hasLow) p.bassChange = against (t.bands, 32, 110, 200, 3000);
    p.bodyChange = against (t.bands, 160, 400, 500, 3000);
    if (hasTop) p.topChange = against (t.bands, 5000, 14000, 200, 3000);
    p.cost = std::max (0.0, std::max (target, std::min (clean, -7.0)) - p.after) * 0.8 + std::max (0.0, std::abs (hasLow ? p.bassChange - 0.8 * p.lowEnd : 0) - 0.5) * 1.3 + std::max (0.0, std::abs (hasTop ? p.topChange - 0.7 * p.air : 0) - 0.8) * 0.7
             + std::max (0.0, std::abs (p.bodyChange - 0.5 * p.bellDb[0]) - 0.6) * 0.6 + std::max (0.0, p.punchBefore - p.punchAfter - 0.5) + 0.25 * p.limiter - 0.25 * p.hand;
    return p;
}

/* character: 0 club, 1 hip hop, 2 pop, 3 warm, 4 open. target: LUFS */
inline Plan think (const std::vector<float>& L0, const std::vector<float>& R0, double fs, const Hint& hint, int character, double target, float ceiling = -3.2f, int force = -1, const std::atomic<bool>* stop = nullptr)
{
    Plan p; p.heard = ear::listen (L0, R0, fs); auto& h = p.heard;
    if (! h.enough) return p;
    p.ok = true; p.material = force >= 0 && force < numMaterials ? force : materialOf (h, hint); p.byEar = ! hint.any();
    const auto& r = rules (p.material); character = std::clamp (character, 0, 4);
    /* long silences are not music: they would hide what the compressors do */
    std::vector<float> L, R; { const size_t b = (size_t) (fs * 0.4); double top = 0; std::vector<double> e; for (size_t i = 0; i + b <= L0.size(); i += b) { double s = 0; for (size_t k = i; k < i + b; ++k) s += (double) L0[k] * L0[k] + (double) R0[k] * R0[k]; e.push_back (s); top = std::max (top, s); }
        for (size_t k = 0; k < e.size(); ++k) if (e[k] > top * 1e-4) { L.insert (L.end(), L0.begin() + (long) (k * b), L0.begin() + (long) ((k + 1) * b)); R.insert (R.end(), R0.begin() + (long) (k * b), R0.begin() + (long) ((k + 1) * b)); } if (L.size() > (size_t) (fs * 14)) { L.resize ((size_t) (fs * 14)); R.resize (L.size()); } }

    p.before = ear::loudness (L, R, fs).integrated;
    p.inGain = std::clamp (-18.0 - p.before, -12.0, 18.0);

    /* 1 the low cut: under what is there, never into it */
    if (p.material == voice) p.lowCut = std::clamp (h.noteLow > 0 ? h.noteLow * 0.6 : 70.0, 40.0, 95.0);
    else if (p.material == solo) p.lowCut = std::clamp (h.noteLow > 0 ? h.noteLow * 0.5 : 0.0, 0.0, 120.0);

    /* 2 the tone. Whole songs: what stands out of the usual, and only the part that stands out. Everything else: only the top, against its own middle */
    auto level = [&h] (double lo, double hi) { double s = 0; int n = 0; for (int b = 0; b < ear::numBands; ++b) if (const double f = ear::bandHz (b); f >= lo && f <= hi) { s += h.mid[(size_t) b]; ++n; } return n > 0 ? s / n : -100.0; };
    auto wanted = [&h] (double lo, double hi) { double s = 0; int n = 0; for (int b = 0; b < ear::numBands; ++b) if (const double f = ear::bandHz (b); f >= lo && f <= hi) { s += usual (f, h.percussive); ++n; } return n > 0 ? s / n : 0.0; };
    const double lowTaste[] = { 1.0, 1.4, 0.0, 0.6, 0.0 }, airTaste[] = { 0.4, 0.0, 0.9, -0.9, 0.0 };
    {
        const double base = level (200, 4000) - wanted (200, 4000);
        auto stands = [&] (double lo, double hi, double tol) { const double d = level (lo, hi) - wanted (lo, hi) - base; return d > tol ? d - tol : d < -tol ? d + tol : 0.0; };
        if (p.material == song || p.material == beat || p.material == chords)
        {
            if (p.material != chords) p.lowEnd = -r.tone * stands (40, 100, tolerance (60));
            p.air = -r.tone * stands (8000, 13000, tolerance (10000));
            if (p.material == song)
            {
                const double lo[] = { 200, 630, 2500 }, hi[] = { 400, 1100, 4100 };
                for (int k = 0; k < 3; ++k) p.bellDb[k] = std::clamp (-r.tone * stands (lo[k], hi[k], 2.0), -2.5, k == 0 ? 1.0 : 2.0);
            }
        }
        else if (p.material == voice) p.air = std::clamp (-(level (6000, 11000) - level (500, 2000) + 24.0) * 0.3, -1.5, 2.0);
        /* the character is a taste: a little of it, where there is something to flavour */
        const double taste = p.material == song ? 1.0 : p.material == beat ? 0.8 : p.material == drums ? 0.6 : 0.0;
        p.lowEnd += lowTaste[character] * taste; p.air += airTaste[character] * taste;
        p.lowEnd = std::clamp (p.lowEnd, r.lowMin, r.lowMax); p.air = std::clamp (p.air, r.airMin, r.airMax);
        if (h.lowShare < -15) p.lowEnd = std::min (p.lowEnd, 0.0);      /* no bass there: lifting it would only lift the rumble */
        if (h.topShare < -40 || p.material == bass) p.air = std::min (p.air, 0.5);       /* dark on purpose: lifting nothing only lifts the noise */
    }

    /* 3 how much hand. Music that is already dense needs little */
    const double open = std::clamp ((h.crest - 7.0) / 8.0, 0.25, 1.0);
    p.dynamics = r.dynamics * open; p.glue = r.glue * open; if (character == 3) p.glue = std::min (0.6, p.glue * 1.25);
    p.exciter = h.topShare < -40 ? 0.0 : r.exciter * std::clamp (0.6 + (-14.0 - h.topShare) * 0.08, 0.2, 1.6);
    p.width = h.sideAll < 1e-3 || r.widthMax <= 1.0 ? 1.0 : h.sideAll > 0.35 ? 1.0 : h.sideAll < 0.06 ? r.widthMax : 1.0 + (r.widthMax - 1.0) * 0.5;

    /* 4 three candidates run against each other: the whole plan, half of it, and nothing but the level. The best one wins */
    std::vector<std::future<Plan>> runs;
    for (double hand : { 1.0, 0.5, 0.0 })
    {
        Plan c = p; c.hand = hand; c.dynamics *= hand; c.glue *= hand; c.exciter *= hand; if (hand < 0.1) c.clipOff = true;
        runs.push_back (std::async (std::launch::async, [c, &L, &R, fs, ceiling, target, stop] { return settle (c, L, R, fs, ceiling, target, stop); }));
    }
    Plan best = runs[0].get(); int trials = best.trials;
    for (size_t k = 1; k < runs.size(); ++k) { auto c = runs[k].get(); trials += c.trials; if (c.cost < best.cost - 0.15) best = c; }
    best.trials = trials;
    return best;
}
}
