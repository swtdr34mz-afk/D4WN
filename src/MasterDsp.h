/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* D4WN MASTER: the mastering chain on the master bus, in the order a mastering engineer would use it:
 *   1. EQ       low end (a shelf that gives weight), tilt-ish high shelf, and a low cut below 25 Hz
 *   2. DYNAMICS three-band compressor (crossovers 150 Hz and 3 kHz, Linkwitz-Riley), tames each range on its own
 *   3. GLUE     bus compressor in the SSL manner: 2:1 or 4:1, 10 ms attack, auto release, side chain high-passed
 *   4. EXCITER  "air": the top band saturated and mixed back in
 *   5. WIDTH    mid/side width; everything below 120 Hz mono (tight bass)
 *   6. MAXIMIZER drive into a look-ahead limiter with a ceiling
 * Pure C++ so the tests can run it without an engine. */
#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <vector>

struct MasterParams
{
    std::atomic<float> lowEnd { 0.0f };      /* dB, -6..+6 at 70 Hz shelf */
    std::atomic<float> air { 0.0f };         /* dB, -6..+6 at 10 kHz shelf */
    std::atomic<float> dynamics { 0.3f };    /* 0..1 how much the three bands are levelled */
    std::atomic<float> glue { 0.3f };        /* 0..1 */
    std::atomic<float> exciter { 0.2f };     /* 0..1 */
    std::atomic<float> width { 1.1f };       /* 0..2 */
    std::atomic<float> drive { 3.0f };       /* dB into the limiter, 0..12 */
    std::atomic<float> ceilingDb { -3.2f };  /* just under the ear protection at -3 dBFS */
    std::atomic<bool> active { true };       /* the whole chain: off, the mix goes through untouched and is only measured */
    std::atomic<bool> on[6] { true, true, true, true, true, true };
    std::atomic<bool> truePeak { true };     /* the limiter also catches the peaks between the samples (what a DAC or an MP3 makes) */
    std::atomic<int> ditherBits { 0 };       /* TPDF dither for the file's bit depth (exports only) */
};

/* the assistant's ears: while it listens, the raw mix (before the chain) is measured in nine bands, plus loudness,
   peaks, and how much of the bass and the top is in the sides */
struct MasterListen
{
    static constexpr int numBands = 9;
    static constexpr float freqs[numBands] = { 60, 120, 250, 500, 1000, 2000, 4000, 8000, 12000 };
    std::atomic<bool> active { false };
    std::atomic<double> seconds { 0 };
    double bandMs[numBands] {};
    double ms = 0, kMs = 0, peak = 0, midLowMs = 0, sideLowMs = 0, midHighMs = 0, sideHighMs = 0;
    long count = 0;
    void clear() { for (auto& b : bandMs) b = 0; ms = kMs = peak = midLowMs = sideLowMs = midHighMs = sideHighMs = 0; count = 0; seconds = 0; }
};

struct MasterMeters
{
    std::atomic<float> loudness { -70.0f };  /* short-term, roughly LUFS (K-weighted, 3 s) */
    std::atomic<float> peakDb { -70.0f };
    std::atomic<float> gainReductionDb { 0.0f };
    std::atomic<float> truePeakDb { -70.0f };     /* the highest peak between the samples in this block (dBTP) */
    std::atomic<float> integrated { -70.0f };     /* integrated loudness since play started (LUFS, gated like EBU R128) */
    std::atomic<bool> resetIntegrated { false };  /* the page sets it when playback starts */
    /* for the modules' live pictures */
    std::atomic<float> bandGrDb[3] { 0.0f, 0.0f, 0.0f }, bandLvlDb[3] { -90.0f, -90.0f, -90.0f }, glueGrDb { 0.0f }, topLvlDb { -90.0f };
    static constexpr int scopeN = 256;
    std::array<std::atomic<float>, scopeN> scopeL {}, scopeR {};   /* the last output samples, every 4th: the stereo picture */
    std::atomic<int> scopePos { 0 };
};

class MasterDsp
{
public:
    void prepare (double sr)
    {
        fs = sr;
        lookahead = (int) (0.005 * sr);
        for (auto& d : delay) d.assign ((size_t) lookahead + 1, 0.0f);
        blocks.clear(); blocks.reserve (maxBlocks);
        TruePeak::phase (0);   /* the interpolator's table, made here and not on the audio thread */
        delayPos = 0;
        reset();
    }

    void reset()
    {
        for (auto* b : { &lowShelf, &highShelf, &lowCut, &kShelf, &kHp }) for (auto& s : *b) s = {};
        for (auto& b : xLo) for (auto& s : b) s = {};
        for (auto& b : xHi) for (auto& s : b) s = {};
        for (auto& s : monoLo) s = {};
        for (auto& e : bandEnv) e = 0;
        glueEnv = 0; limGain = 1; loudAcc = 0; loudN = 0; glueGr = 0; limHoldLvl = 0; limHold = 0;
        for (auto& g : bandGr) g = 0;
        for (auto& s : glueHp) s = {};
        for (auto& h : tpIn) h = {};
        for (auto& h : tpOut) h = {};
    }

    void process (float** ch, int nCh, int n, const MasterParams& p, MasterMeters& m, MasterListen* listen = nullptr)
    {
        if (nCh < 2) return;
        updateFilters (p);
        if (listen != nullptr && listen->active) analyse (ch[0], ch[1], n, *listen);
        float* L = ch[0]; float* R = ch[1];
        float peak = 0, grMax = 0, tp = 0;
        if (m.resetIntegrated.exchange (false)) { blocks.clear(); m.integrated = -70.0f; }
        /* every knob and on/off glides to its new value over ~10 ms, sample by sample: turning a knob fast
           during playback never steps the gain or the filters (that was the crackle) */
        const float tgt[NSM] = { p.lowEnd.load(), p.air.load(), p.dynamics.load(), p.glue.load(), p.exciter.load(), p.width.load(),
                                 std::pow (10.0f, p.drive.load() / 20.0f), std::pow (10.0f, p.ceilingDb.load() / 20.0f),
                                 p.on[0] ? 1.0f : 0.0f, p.on[1] ? 1.0f : 0.0f, p.on[2] ? 1.0f : 0.0f, p.on[3] ? 1.0f : 0.0f, p.on[4] ? 1.0f : 0.0f };
        if (! smSet) { for (int k = 0; k < NSM; ++k) sm[k] = tgt[k]; smSet = true; eqCoefs(); }
        const bool onMax = p.on[5], active = p.active;
        if (! act_set) { act = active ? 1.0f : 0.0f; act_set = true; }
        float& dyn = sm[2]; float& glue = sm[3]; float& width = sm[5]; float& drive = sm[6]; float& ceiling = sm[7];

        for (int i = 0; i < n; ++i)
        {
            if (active || act > 0.0f)   /* off: no knob to glide, no filter to work out */
            {
                for (int k = 0; k < NSM; ++k) sm[k] += (tgt[k] - sm[k]) * smK;
                if ((i & 15) == 0) eqCoefs();
            }
            const float mEq = sm[8], mDyn = sm[9], mGlue = sm[10] * std::min (1.0f, glue * 50.0f), exc = sm[4] * sm[11], mWidth = sm[12];
            float x[2] = { L[i], R[i] };
            /* switched on or off it fades over ~10 ms; off means off: the samples are not touched at all */
            act += ((active ? 1.0f : 0.0f) - act) * smK;
            if (active && act > 0.9995f) act = 1.0f; else if (! active && act < 0.0005f) act = 0.0f;
            if (act > 0.0f)
            {

            /* 1 EQ */
            for (int c = 0; c < 2; ++c)
            {
                x[c] = lowCut[c].run (x[c], cLowCut);
                const float y = highShelf[c].run (lowShelf[c].run (x[c], cLow), cHigh);
                x[c] += mEq * (y - x[c]);
            }

            /* split into three bands (LR4 = two Butterworth stages each) */
            float band[3][2];
            for (int c = 0; c < 2; ++c)
            {
                const float lo = xLo[1][c].run (xLo[0][c].run (x[c], cLp150), cLp150);
                const float rest = x[c] - lo;
                const float mid = xHi[1][c].run (xHi[0][c].run (rest, cLp3k), cLp3k);
                band[0][c] = lo; band[1][c] = mid; band[2][c] = rest - mid;
            }

            /* 2 DYNAMICS: each band levelled gently (2:1, 6 dB soft knee, RMS-ish detector, smoothed gain) */
            if (mDyn > 1e-4f)
                for (int b = 0; b < 3; ++b)
                {
                    const float sq = 0.5f * (band[b][0] * band[b][0] + band[b][1] * band[b][1]);
                    const float coef = sq > bandEnv[b] ? bandAtt[b] : bandRel[b];
                    bandEnv[b] = sq + coef * (bandEnv[b] - sq);
                    const float lvlDb = 10.0f * std::log10 (std::max (1e-10f, bandEnv[b]));
                    const float thrDb = -16.0f - 14.0f * dyn, knee = 6.0f, ratio = 1.6f + dyn;
                    const float over = lvlDb - thrDb;
                    float grDb = 0.0f;
                    if (over > knee * 0.5f) grDb = over * (1.0f - 1.0f / ratio);
                    else if (over > -knee * 0.5f) { const float k = over + knee * 0.5f; grDb = (1.0f - 1.0f / ratio) * k * k / (2.0f * knee); }
                    const float target = std::min (6.0f, grDb) - dyn * 2.0f;   /* at most 6 dB, a little make-up */
                    bandGr[b] += (target - bandGr[b]) * 0.002f;                 /* no zipper, no pumping on single hits */
                    const float g = 1.0f + mDyn * (std::pow (10.0f, -bandGr[b] / 20.0f) - 1.0f);
                    band[b][0] *= g; band[b][1] *= g;
                }
            /* 4 EXCITER on the top band, before summing */
            if (exc > 1e-5f)
                for (int c = 0; c < 2; ++c)
                {
                    const float h = band[2][c];
                    band[2][c] = h + exc * 0.35f * (std::tanh (h * 3.0f) / 3.0f - h * 0.5f) * 2.0f;
                }
            for (int c = 0; c < 2; ++c) x[c] = band[0][c] + band[1][c] + band[2][c];

            /* 3 GLUE: SSL-style bus compressor, side chain without the lowest end, gain smoothed in dB */
            {
                const float h0 = glueHp[0].run (x[0], cGlueHp), h1 = glueHp[1].run (x[1], cGlueHp);
                const float sq = 0.5f * (h0 * h0 + h1 * h1);
                const float coef = sq > glueEnv ? glueAtt : glueRel;
                glueEnv = sq + coef * (glueEnv - sq);
                const float lvlDb = 10.0f * std::log10 (std::max (1e-10f, glueEnv));
                const float thrDb = -10.0f - 14.0f * glue, ratio = glue > 0.6f ? 4.0f : 2.0f, knee = 4.0f;
                const float over = lvlDb - thrDb;
                float grDb = 0.0f;
                if (over > knee * 0.5f) grDb = over * (1.0f - 1.0f / ratio);
                else if (over > -knee * 0.5f) { const float k = over + knee * 0.5f; grDb = (1.0f - 1.0f / ratio) * k * k / (2.0f * knee); }
                glueGr += (std::min (8.0f, grDb) - glueGr) * 0.003f;
                const float g = 1.0f + mGlue * (std::pow (10.0f, (-glueGr + glue * 2.5f) / 20.0f) - 1.0f);
                x[0] *= g; x[1] *= g;
            }
            /* 5 WIDTH, bass in mono */
            {
                float mid = 0.5f * (x[0] + x[1]), side = 0.5f * (x[0] - x[1]);
                const float hs = monoLo[1].run (monoLo[0].run (side, cMono), cMono) * width;   /* high-passed side: no stereo bass */
                side += mWidth * (hs - side);
                x[0] = mid + side; x[1] = mid - side;
            }

            /* 6 MAXIMIZER: drive, then a look-ahead limiter (5 ms): the gain is down before a peak arrives,
               it comes down smoothly (no clicks) and goes back up slowly (no pumping) */
            if (onMax)
            {
                x[0] *= drive; x[1] *= drive;
                delay[0][(size_t) delayPos] = x[0]; delay[1][(size_t) delayPos] = x[1];
                float lvl = std::max (std::abs (x[0]), std::abs (x[1]));
                if (p.truePeak.load (std::memory_order_relaxed))
                    lvl = std::max ({ lvl, tpIn[0].push (x[0]), tpIn[1].push (x[1]) });
                if (lvl >= limHoldLvl) { limHoldLvl = lvl; limHold = lookahead; }
                else if (limHold > 0) --limHold;
                else limHoldLvl = lvl + (limHoldLvl - lvl) * limRelEnv;
                const float target = limHoldLvl > ceiling ? ceiling / limHoldLvl : 1.0f;
                limGain += (target - limGain) * (target < limGain ? limAtt : limRel);
                const int rd = (delayPos + 1) % (lookahead + 1);
                delayPos = rd;
                for (int c = 0; c < 2; ++c)
                {
                    float y = delay[c][(size_t) rd] * limGain;
                    const float a = std::abs (y);
                    if (a > ceiling * 0.97f)   /* what is left over: a soft knee up to the ceiling, never a hard edge */
                    {
                        const float k = ceiling * 0.97f, room = ceiling - k;
                        y = std::copysign (k + room * std::tanh ((a - k) / room), y);
                    }
                    x[c] = y;
                }
                grMax = std::max (grMax, -20.0f * std::log10 (std::max (1e-6f, limGain)));
            }
            if (act < 1.0f) for (int c = 0; c < 2; ++c) { const float dry = c == 0 ? L[i] : R[i]; x[c] = dry + act * (x[c] - dry); }
            }
            L[i] = x[0]; R[i] = x[1];
            peak = std::max ({ peak, std::abs (x[0]), std::abs (x[1]) });
            tp = std::max ({ tp, tpOut[0].push (x[0]), tpOut[1].push (x[1]) });

            /* loudness: K-weighting (high shelf + high pass), mean square over ~3 s */
            for (int c = 0; c < 2; ++c)
            {
                const float k = kHp[c].run (kShelf[c].run (x[c], cKShelf), cKHp);
                loudAcc += (double) k * k;
            }
            if (++loudN >= (int) (fs * 0.4))
            {
                const double ms = loudAcc / loudN;
                loudMs = loudMs * 0.85 + ms * 0.15;          /* ~3 s window, block by block */
                m.loudness = (float) (-0.691 + 10.0 * std::log10 (std::max (1e-10, loudMs)));
                /* integrated: every 400 ms block above -70 LUFS, then only those within 10 LU of the result */
                if (-0.691 + 10.0 * std::log10 (std::max (1e-12, ms)) > -70.0 && blocks.size() < maxBlocks)
                {
                    blocks.push_back ((float) ms);
                    double sum = 0; for (auto b : blocks) sum += b;
                    const double rel = sum / (double) blocks.size() * 0.1;     /* -10 LU */
                    double s2 = 0; int n2 = 0;
                    for (auto b : blocks) if (b > rel) { s2 += b; ++n2; }
                    if (n2 > 0) m.integrated = (float) (-0.691 + 10.0 * std::log10 (s2 / n2));
                }
                loudAcc = 0; loudN = 0;
            }
        }
        dither (L, R, n, p.ditherBits.load (std::memory_order_relaxed));
        m.peakDb = 20.0f * std::log10 (std::max (1e-6f, peak));
        m.truePeakDb = 20.0f * std::log10 (std::max (1e-6f, tp));
        m.gainReductionDb = grMax;
        for (int b = 0; b < 3; ++b) { m.bandGrDb[b] = p.on[1] && active ? std::max (0.0f, bandGr[b]) : 0.0f; m.bandLvlDb[b] = 10.0f * std::log10 (std::max (1e-10f, bandEnv[b])); }
        m.glueGrDb = p.on[2] && active ? std::max (0.0f, glueGr) : 0.0f;
        m.topLvlDb = m.bandLvlDb[2].load();
        {
            int sp = m.scopePos.load();
            for (int i = 0; i < n; i += 4) { m.scopeL[(size_t) sp] = L[i]; m.scopeR[(size_t) sp] = R[i]; sp = (sp + 1) % MasterMeters::scopeN; }
            m.scopePos = sp;
        }
    }

    /* measure the raw mix (runs on the audio thread only while the assistant listens) */
    void analyse (const float* L, const float* R, int n, MasterListen& a)
    {
        if (! anaReady)
        {
            for (int b = 0; b < MasterListen::numBands; ++b) cBand[b] = bandpass (MasterListen::freqs[b], 1.4);
            cSplitLo = pass (true, 150); cSplitHi = pass (false, 4000);
            anaReady = true;
        }
        for (int i = 0; i < n; ++i)
        {
            const float mid = 0.5f * (L[i] + R[i]), side = 0.5f * (L[i] - R[i]);
            for (int b = 0; b < MasterListen::numBands; ++b) { const float y = anaBand[b].run (mid, cBand[b]); a.bandMs[b] += (double) y * y; }
            const float ml = anaLoM.run (mid, cSplitLo), sl = anaLoS.run (side, cSplitLo);
            const float mh = anaHiM.run (mid, cSplitHi), sh = anaHiS.run (side, cSplitHi);
            a.midLowMs += (double) ml * ml; a.sideLowMs += (double) sl * sl; a.midHighMs += (double) mh * mh; a.sideHighMs += (double) sh * sh;
            a.ms += 0.5 * ((double) L[i] * L[i] + (double) R[i] * R[i]);
            const float k = anaK2.run (anaK1.run (mid, cKShelf), cKHp);
            a.kMs += (double) k * k;
            a.peak = std::max (a.peak, (double) std::max (std::abs (L[i]), std::abs (R[i])));
        }
        a.count += n;
        a.seconds = a.count / fs;
    }

private:
    /* true peak: the waveform between the samples at 1/4, 1/2 and 3/4, from a 16-tap windowed-sinc interpolator
       (4x oversampling like a true-peak meter, a few dozen multiplies per sample; it lags 8 samples, the
       limiter looks 5 ms ahead) */
    struct TruePeak
    {
        static constexpr int taps = 16;
        float h[2 * taps] {};   /* written twice, so the last 16 samples are always in one piece */
        int pos = 0;
        static const float* phase (int k)
        {
            static float c[3][taps] = {};
            static bool made = [] {
                for (int k = 0; k < 3; ++k)
                {
                    const double t = (k + 1) * 0.25;
                    for (int j = 0; j < taps; ++j)
                    {
                        const double d = (j - (taps / 2 - 1)) - t, w = 0.5 + 0.5 * std::cos (3.14159265358979 * d / (taps / 2 + 0.5));
                        c[k][j] = (float) ((std::abs (d) < 1e-9 ? 1.0 : std::sin (3.14159265358979 * d) / (3.14159265358979 * d)) * w);
                    }
                }
                return true; } ();
            (void) made;
            return c[k];
        }
        float push (float v)
        {
            h[pos] = h[pos + taps] = v; pos = (pos + 1) % taps;
            const float* x = h + pos;
            float m = std::abs (x[taps / 2 - 1]);
            for (int k = 0; k < 3; ++k)
            {
                const float* c = phase (k);
                float y[4] {};          /* four sums side by side: the compiler makes one vector of them */
                for (int j = 0; j < taps; j += 4)
                    for (int q = 0; q < 4; ++q) y[q] += c[j + q] * x[j + q];
                m = std::max (m, std::abs (y[0] + y[1] + y[2] + y[3]));
            }
            return m;
        }
    };
    TruePeak tpIn[2], tpOut[2];
    static constexpr size_t maxBlocks = 27000;   /* three hours of 400 ms blocks */
    std::vector<float> blocks;
    unsigned rng = 0x1234567u;
    float rnd() { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return (float) (rng & 0xffffff) / 16777216.0f; }
    void dither (float* L, float* R, int n, int bits)
    {
        if (bits <= 0 || bits > 24) return;
        const float q = 1.0f / (float) (1 << (bits - 1));   /* one step of the file */
        for (int i = 0; i < n; ++i) { L[i] += (rnd() - rnd()) * q; R[i] += (rnd() - rnd()) * q; }
    }

    struct Coefs { float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0; };
    struct Biquad
    {
        float z1 = 0, z2 = 0;
        float run (float x, const Coefs& c) { const float y = c.b0 * x + z1; z1 = c.b1 * x - c.a1 * y + z2; z2 = c.b2 * x - c.a2 * y; return y; }
    };
    double fs = 48000;
    Coefs cLow, cHigh, cLowCut, cLp150, cLp3k, cMono, cGlueHp, cKShelf, cKHp;
    std::array<Biquad, 2> lowShelf, highShelf, lowCut, kShelf, kHp, glueHp, monoLo;
    std::array<std::array<Biquad, 2>, 2> xLo, xHi;
    float bandEnv[3] {}, bandAtt[3] {}, bandRel[3] {}, bandGr[3] {}, glueEnv = 0, glueAtt = 0, glueRel = 0, glueGr = 0, limGain = 1, limRel = 0, limAtt = 0, limRelEnv = 0, limHoldLvl = 0;
    int limHold = 0;
    std::vector<float> delay[2];
    int lookahead = 96, delayPos = 0, loudN = 0;
    double loudAcc = 0, loudMs = 0;
    float lastLow = 99, lastHigh = 99;
    bool anaReady = false;
    Coefs cBand[MasterListen::numBands], cSplitLo, cSplitHi;
    Biquad anaBand[MasterListen::numBands], anaLoM, anaLoS, anaHiM, anaHiS, anaK1, anaK2;

    static float tc (double sr, double ms) { return (float) std::exp (-1.0 / (0.001 * ms * sr)); }

    /* RBJ cookbook */
    Coefs shelf (bool low, double f, double gainDb, double q = 0.707) const
    {
        const double A = std::pow (10.0, gainDb / 40.0), w = 2 * 3.14159265358979323846 * f / fs, cs = std::cos (w), sn = std::sin (w);
        const double al = sn / (2 * q), sq = 2 * std::sqrt (A) * al;
        double b0, b1, b2, a0, a1, a2;
        if (low) { b0 = A * ((A + 1) - (A - 1) * cs + sq); b1 = 2 * A * ((A - 1) - (A + 1) * cs); b2 = A * ((A + 1) - (A - 1) * cs - sq);
                   a0 = (A + 1) + (A - 1) * cs + sq; a1 = -2 * ((A - 1) + (A + 1) * cs); a2 = (A + 1) + (A - 1) * cs - sq; }
        else     { b0 = A * ((A + 1) + (A - 1) * cs + sq); b1 = -2 * A * ((A - 1) + (A + 1) * cs); b2 = A * ((A + 1) + (A - 1) * cs - sq);
                   a0 = (A + 1) - (A - 1) * cs + sq; a1 = 2 * ((A - 1) - (A + 1) * cs); a2 = (A + 1) - (A - 1) * cs - sq; }
        return { (float) (b0 / a0), (float) (b1 / a0), (float) (b2 / a0), (float) (a1 / a0), (float) (a2 / a0) };
    }
    Coefs bandpass (double f, double q) const
    {
        const double w = 2 * 3.14159265358979323846 * f / fs, cs = std::cos (w), al = std::sin (w) / (2 * q), a0 = 1 + al;
        return { (float) (al / a0), 0.0f, (float) (-al / a0), (float) (-2 * cs / a0), (float) ((1 - al) / a0) };
    }
    Coefs pass (bool lowpass, double f, double q = 0.70710678) const
    {
        const double w = 2 * 3.14159265358979323846 * f / fs, cs = std::cos (w), al = std::sin (w) / (2 * q), a0 = 1 + al;
        if (lowpass) return { (float) ((1 - cs) / 2 / a0), (float) ((1 - cs) / a0), (float) ((1 - cs) / 2 / a0), (float) (-2 * cs / a0), (float) ((1 - al) / a0) };
        return { (float) ((1 + cs) / 2 / a0), (float) (-(1 + cs) / a0), (float) ((1 + cs) / 2 / a0), (float) (-2 * cs / a0), (float) ((1 - al) / a0) };
    }

    void updateFilters (const MasterParams& p)
    {
        if (cLp150.b0 == 1 && cLp150.b1 == 0)
        {
            cLowCut = pass (false, 25); cLp150 = pass (true, 150); cLp3k = pass (true, 3000); cMono = pass (false, 120);
            cGlueHp = pass (false, 100); cKShelf = shelf (false, 1500, 4.0); cKHp = pass (false, 38, 0.5);
            bandAtt[0] = tc (fs, 40); bandRel[0] = tc (fs, 300); bandAtt[1] = tc (fs, 20); bandRel[1] = tc (fs, 200);
            bandAtt[2] = tc (fs, 10); bandRel[2] = tc (fs, 120);
            glueAtt = tc (fs, 10); glueRel = tc (fs, 300);
            limAtt = 1.0f - tc (fs, 1.2); limRel = 1.0f - tc (fs, 120); limRelEnv = tc (fs, 40);
        }
        smK = 1.0f - tc (fs, 10);
    }
    void eqCoefs()
    {
        if (std::abs (sm[0] - lastLow) > 1e-3f) { lastLow = sm[0]; cLow = shelf (true, 70, lastLow); }
        if (std::abs (sm[1] - lastHigh) > 1e-3f) { lastHigh = sm[1]; cHigh = shelf (false, 10000, lastHigh); }
    }
    static constexpr int NSM = 13;
    float sm[NSM] {}, smK = 0.01f;
    float act = 1.0f; bool act_set = false;   /* how much of the chain is heard */
    bool smSet = false;
};

/* what the assistant decides after listening: the settings a mastering engineer would start from for this mix */
struct MasterSuggestion { float lowEnd, air, dynamics, glue, exciter, width, drive; float measuredLoud, crestDb, bassSideRatio; };

/* genre: 0 club, 1 hip hop, 2 pop, 3 warm, 4 open (balanced); targetLufs: where the loudness should end up */
inline MasterSuggestion suggestMaster (const MasterListen& a, int genre, float targetLufs)
{
    MasterSuggestion s {};
    if (a.count < 1000) return s;
    double band[MasterListen::numBands];
    for (int b = 0; b < MasterListen::numBands; ++b) band[b] = 10.0 * std::log10 (std::max (1e-12, a.bandMs[b] / a.count));
    const double ref = band[4];                                   /* everything relative to 1 kHz */
    /* the target: a modern master's tonal balance (per band, relative to 1 kHz), shifted per genre */
    double target[MasterListen::numBands] = { 3.5, 3.0, 1.5, 0.5, 0, -1.5, -3.5, -6.5, -9.0 };
    const double bassShift[] = { 2.0, 2.5, 0.0, 1.0, 0.0 }, airShift[] = { 0.5, 0.0, 1.5, -1.5, 0.5 };
    target[0] += bassShift[genre]; target[1] += bassShift[genre] * 0.7;
    target[7] += airShift[genre]; target[8] += airShift[genre];
    const double lowDiff = 0.5 * ((target[0] - (band[0] - ref)) + (target[1] - (band[1] - ref)));
    const double airDiff = 0.5 * ((target[7] - (band[7] - ref)) + (target[8] - (band[8] - ref)));
    const double presDiff = target[6] - (band[6] - ref);
    s.lowEnd = (float) std::clamp (lowDiff * 0.7, -6.0, 6.0);
    s.air = (float) std::clamp (airDiff * 0.7, -6.0, 6.0);

    /* dynamics: a wide crest factor needs more levelling, an already squashed mix less */
    const double rms = std::sqrt (a.ms / a.count);
    s.crestDb = (float) (20.0 * std::log10 (std::max (1e-9, a.peak) / std::max (1e-9, rms)));
    const float c = s.crestDb;
    s.dynamics = c > 18 ? 0.45f : c > 14 ? 0.35f : c > 10 ? 0.25f : 0.12f;
    s.glue = c > 18 ? 0.45f : c > 14 ? 0.35f : c > 10 ? 0.25f : 0.15f;
    if (genre == 3) s.glue = std::min (0.6f, s.glue + 0.1f);

    /* exciter when the presence and top are missing */
    s.exciter = (float) std::clamp (0.12 + 0.06 * std::max (0.0, 0.5 * (airDiff + presDiff)), 0.05, 0.45);

    /* width: a narrow mix gets opened, a very wide one reined in; bass that sits in the sides is a red flag */
    const double sideHigh = a.sideHighMs / std::max (1e-12, a.midHighMs);
    s.bassSideRatio = (float) (a.sideLowMs / std::max (1e-12, a.midLowMs));
    s.width = sideHigh < 0.05 ? 1.3f : sideHigh < 0.15 ? 1.2f : sideHigh < 0.4 ? 1.1f : 0.95f;

    /* drive: from the measured loudness to the target; the chain's own make-up adds roughly 2 dB */
    s.measuredLoud = (float) (-0.691 + 10.0 * std::log10 (std::max (1e-12, a.kMs / a.count)));
    s.drive = (float) std::clamp ((double) targetLufs - s.measuredLoud - 3.0, 0.0, 8.0);   /* more than 8 dB of limiting only crushes */
    return s;
}
