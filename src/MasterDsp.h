/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* D4WN MASTER, the second chain (10.0), in the order a mastering engineer would use it:
 *   1. EQ         low cut, LOW END and AIR shelves, three wide bells the assistant may set
 *   2. DYNAMICS   three bands, each measured against its own usual level: only what sticks out of the song is held back. Nothing to
 *                 do = bit for bit the input (the bands are taken out of it and added back, no crossover phase)
 *   3. EXCITER    new harmonics made from the presence band, the same amount for a quiet and a loud song
 *   4. GLUE       bus compressor: it doesn't hear the lowest octave (the kick would push everything down), its release follows the music
 *   5. WIDTH      mid/side; everything below 120 Hz mono
 *   6. MAXIMIZER  first a soft clipper (4x oversampled) for the tips of drum hits - it takes the tip and leaves the body, a limiter
 *                 would pull the whole snare down - then a look-ahead limiter with two memories: a fast one for hits, a slow one for what lasts, so the bass isn't torn
 * Compressors take level away; what they take on average is given back per band (bandMake, glueMake), so the balance of the
 * mix stays what it was. The assistant (MasterMind.h) measures that on the song itself.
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
    /* what the assistant found out about this song. The defaults suit a usual mix at about -18 LUFS */
    std::atomic<float> inGain { 0.0f };                                     /* dB: brings the mix to where the chain is at home */
    std::atomic<float> lowCut { 0.0f };                                     /* Hz; 0: none. Turning the phase of a deep kick makes its peaks higher, so only where it is needed */
    std::atomic<float> bellHz[3] { 280.0f, 850.0f, 3200.0f }, bellDb[3] { 0.0f, 0.0f, 0.0f };
    std::atomic<float> bandRef[3] { -22.0f, -21.0f, -33.0f }, bandMake[3] { 0.0f, 0.0f, 0.0f };      /* dB: the usual level of each band, and what it gets back */
    std::atomic<float> glueRef { -21.0f }, glueMake { 0.0f };
    std::atomic<float> clip { 1.0f };                                       /* dB: so much of a hit's tip may be clipped before the limiter has to work */
    std::atomic<int> engine { 2 };                                          /* 1: MasterClassic.h */
    std::atomic<int> ditherBits { 0 };       /* TPDF dither for the file's bit depth (exports only) */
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
        look = std::max (8, (int) (0.005 * sr));
        for (auto& d : delay) d.assign ((size_t) look, 0.0f);
        need.assign ((size_t) look + 2, 0.0f); needAt.assign ((size_t) look + 2, 0); box.assign ((size_t) std::max (4, look - 10), 0.0f);   /* (the peaks between the samples are known 8 samples late) */
        blocks.clear(); blocks.reserve (maxBlocks);
        TruePeak::phase (0); Clipper::table();   /* the interpolator's table, made here and not on the audio thread */
        fixedFilters();
        reset();
    }

    void reset()
    {
        for (auto* b : { &lowShelf, &highShelf, &lowCut, &kShelf, &kHp, &bLo, &bHi, &glueHp, &exBp1, &exBp2, &exHp1, &exHp2, &bell0, &bell1, &bell2 }) for (auto& s : *b) s = {};
        for (auto& s : monoLo) s = {};
        for (auto& e : bandEnv) e = 0;
        for (auto& g : bandGr) g = 0;
        glueFast = glueSlow = glueGr = 0; exEnv[0] = exEnv[1] = 0;
        std::fill (need.begin(), need.end(), 0.0f); std::fill (box.begin(), box.end(), 0.0f); for (auto& d : delay) std::fill (d.begin(), d.end(), 0.0f);
        qHead = qLen = 0; clock = 0; boxSum = 0; pos = 0; boxPos = 0; slow = fast = 0; hold = 0;
        loudAcc = 0; loudN = 0;
        for (auto& h : tpIn) h = {};
        for (auto& c : clipper) c = {};
        for (auto& h : tpOut) h = {};
    }

    void process (float** ch, int nCh, int n, const MasterParams& p, MasterMeters& m)
    {
        if (nCh < 2) return;
        float* L = ch[0]; float* R = ch[1];
        float peak = 0, grMax = 0, tp = 0;
        if (m.resetIntegrated.exchange (false)) { blocks.clear(); m.integrated = -70.0f; }
        /* every knob and on/off glides to its new value over ~10 ms: turning a knob fast never steps the gain or the filters */
        const float tgt[NSM] = { p.lowEnd.load(), p.air.load(), p.dynamics.load(), p.glue.load(), p.exciter.load(), p.width.load(),
                                 p.drive.load(), p.ceilingDb.load(),
                                 p.on[0] ? 1.0f : 0.0f, p.on[1] ? 1.0f : 0.0f, p.on[2] ? 1.0f : 0.0f, p.on[3] ? 1.0f : 0.0f, p.on[4] ? 1.0f : 0.0f,
                                 p.inGain.load(), p.bandMake[0].load(), p.bandMake[1].load(), p.bandMake[2].load(), p.glueMake.load(),
                                 p.bellDb[0].load(), p.bellDb[1].load(), p.bellDb[2].load(), p.lowCut.load(),
                                 p.bandRef[0].load(), p.bandRef[1].load(), p.bandRef[2].load(), p.glueRef.load(), p.clip.load() };
        if (! smSet) { for (int k = 0; k < NSM; ++k) sm[k] = tgt[k]; smSet = true; slowCoefs (p); }
        const bool onMax = p.on[5], active = p.active;
        if (! actSet) { act = active ? 1.0f : 0.0f; actSet = true; }
        const bool useTp = p.truePeak.load (std::memory_order_relaxed);

        for (int i = 0; i < n; ++i)
        {
            float x[2] = { L[i], R[i] };
            act += ((active ? 1.0f : 0.0f) - act) * smK;
            if (active && act > 0.9995f) act = 1.0f; else if (! active && act < 0.0005f) act = 0.0f;
            if (act > 0.0f)      /* off means off: no knob to glide, no filter to work out, the samples are not touched at all */
            {
                for (int k = 0; k < NSM; ++k) sm[k] += (tgt[k] - sm[k]) * smK;
                if ((tick++ & 15) == 0) slowCoefs (p); else if ((tick & 3) == 1) shelves();
                x[0] *= gIn; x[1] *= gIn;

                /* 1 EQ */
                for (size_t c = 0; c < 2; ++c)
                {
                    float y = cutOn ? lowCut[c].run (x[c], cLowCut) : x[c];
                    y = highShelf[c].run (lowShelf[c].run (y, cLow), cHigh);
                    y = bell2[c].run (bell1[c].run (bell0[c].run (y, cBell[0]), cBell[1]), cBell[2]);
                    x[c] += sm[8] * (y - x[c]);
                }

                /* 2 DYNAMICS */
                float band[3][2];
                for (size_t c = 0; c < 2; ++c) { band[0][c] = bLo[c].run (x[c], cBandLo); band[2][c] = bHi[c].run (x[c], cBandHi); band[1][c] = x[c] - band[0][c] - band[2][c]; }
                for (int b = 0; b < 3; ++b) { const float sq = 0.5f * (band[b][0] * band[b][0] + band[b][1] * band[b][1]); bandEnv[b] = sq + (sq > bandEnv[b] ? bandAtt[b] : bandRel[b]) * (bandEnv[b] - sq); }
                if ((tick & 7) == 0)
                    for (int b = 0; b < 3; ++b)
                    {
                        const float dyn = sm[2], over = 10.0f * std::log10 (std::max (1e-10f, bandEnv[b])) - (sm[22 + b] + 6.0f - 9.0f * dyn);
                        bandWant[b] = std::min ((b == 0 ? 2.5f : 3.5f) + 2.0f * dyn, squeeze (over, 1.35f + 1.1f * dyn, 8.0f));
                    }
                if (sm[9] > 1e-4f)
                    for (int b = 0; b < 3; ++b)
                    {
                        bandGr[b] += (bandWant[b] - bandGr[b]) * grK;
                        const float g = sm[9] * (dbGain (std::min (1.0f, sm[2] * 20.0f) * (sm[14 + b] - bandGr[b])) - 1.0f);
                        x[0] += g * band[b][0]; x[1] += g * band[b][1];
                    }

                /* 3 EXCITER: 2.4 .. 8 kHz makes harmonics an octave up (and a little of the third), as loud as the band itself is */
                if (const float exc = sm[4] * sm[11]; exc > 1e-5f)
                    for (size_t c = 0; c < 2; ++c)
                    {
                        const float b = exBp2[c].run (exBp1[c].run (x[c], cExLo), cExHi);
                        exEnv[c] += (b * b - exEnv[c]) * (b * b > exEnv[c] ? exAtt : exRel);
                        const float rms = std::sqrt (exEnv[c]), u = std::clamp (b / (rms + 1e-5f), -3.0f, 3.0f);
                        const float h = (u * u - 1.0f) * 0.55f + u * u * u * 0.12f;
                        x[c] += exc * 0.55f * rms * exHp2[c].run (exHp1[c].run (h, cExOut), cExOut);
                    }

                /* 4 GLUE */
                {
                    const float h0 = glueHp[0].run (x[0], cGlueHp), h1 = glueHp[1].run (x[1], cGlueHp), sq = 0.5f * (h0 * h0 + h1 * h1);
                    glueFast = sq + (sq > glueFast ? glueAtt : glueRel) * (glueFast - sq);
                    glueSlow = sq + (sq > glueSlow ? glueAttS : glueRelS) * (glueSlow - sq);
                    if ((tick & 7) == 0) { const float glue = sm[3], over = 10.0f * std::log10 (std::max (1e-10f, std::max (glueFast * 0.7f, glueSlow))) - (sm[25] + 5.0f - 9.0f * glue); glueWant = std::min (6.0f, squeeze (over, glue > 0.6f ? 3.0f : 2.0f, 6.0f)); }
                    glueGr += (glueWant - glueGr) * grK;
                    const float g = 1.0f + sm[10] * std::min (1.0f, sm[3] * 20.0f) * (dbGain (sm[17] - glueGr) - 1.0f);
                    x[0] *= g; x[1] *= g;
                }

                /* 5 WIDTH, bass in mono */
                {
                    const float mid = 0.5f * (x[0] + x[1]); float side = 0.5f * (x[0] - x[1]);
                    side += sm[12] * (monoLo[1].run (monoLo[0].run (side, cMono), cMono) * sm[5] - side);
                    x[0] = mid + side; x[1] = mid - side;
                }

                /* 6 MAXIMIZER */
                if (onMax)
                {
                    for (size_t c = 0; c < 2; ++c) x[c] = clipper[c].run (x[c] * gDrive, gCeil, gClip);
                    float lvl = std::max (std::abs (x[0]), std::abs (x[1]));
                    if (useTp) lvl = std::max ({ lvl, tpIn[0].push (x[0]), tpIn[1].push (x[1]) });
                    const float gr = limit (lvl > gCeil ? 20.0f * std::log10 (lvl / gCeil) : 0.0f);
                    const float g = gr > 1e-4f ? dbGain (-gr) : 1.0f;
                    for (size_t c = 0; c < 2; ++c)
                    {
                        const float in = x[c]; float y = delay[c][(size_t) pos] * g; delay[c][(size_t) pos] = in;
                        const float a = std::abs (y), k = gCeil * 0.985f, room = gCeil - k;      /* what is left over: a soft knee up to the ceiling */
                        if (a > k) y = std::copysign (k + room * std::tanh ((a - k) / room), y);
                        x[c] = y;
                    }
                    if (++pos >= look) pos = 0;
                    grMax = std::max (grMax, gr); grSum += gr; ++grN;
                }
                if (act < 1.0f) { x[0] = L[i] + act * (x[0] - L[i]); x[1] = R[i] + act * (x[1] - R[i]); }
            }
            L[i] = x[0]; R[i] = x[1];
            if (! metering) continue;
            peak = std::max ({ peak, std::abs (x[0]), std::abs (x[1]) });
            tp = std::max ({ tp, tpOut[0].push (x[0]), tpOut[1].push (x[1]) });

            /* loudness: K-weighting (high shelf + high pass), mean square over ~3 s */
            for (size_t c = 0; c < 2; ++c) { const float k = kHp[c].run (kShelf[c].run (x[c], cKShelf), cKHp); loudAcc += (double) k * k; }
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
        if (! metering) return;
        m.peakDb = 20.0f * std::log10 (std::max (1e-6f, peak));
        m.truePeakDb = 20.0f * std::log10 (std::max (1e-6f, tp));
        m.gainReductionDb = onMax && active ? grMax : 0.0f;
        if (! active && act <= 0.0f) for (int i = 0; i < n; i += 4)      /* off: the pictures still show the mix */
            for (int b = 0; b < 3; ++b) { const float v = 0.5f * (L[i] + R[i]), y = b == 0 ? bLo[0].run (v, cBandLo4) : b == 2 ? bHi[0].run (v, cBandHi4) : v, sq = y * y; bandEnv[b] = sq + (sq > bandEnv[b] ? 0.99f : 0.999f) * (bandEnv[b] - sq); }
        for (int b = 0; b < 3; ++b) { m.bandGrDb[b] = p.on[1] && active ? std::max (0.0f, bandGr[b]) : 0.0f; m.bandLvlDb[b] = 10.0f * std::log10 (std::max (1e-10f, bandEnv[b])); }
        m.glueGrDb = p.on[2] && active ? std::max (0.0f, glueGr) : 0.0f;
        m.topLvlDb = m.bandLvlDb[2].load();
        {
            int sp = m.scopePos.load();
            for (int i = 0; i < n; i += 4) { m.scopeL[(size_t) sp] = L[i]; m.scopeR[(size_t) sp] = R[i]; sp = (sp + 1) % MasterMeters::scopeN; }
            m.scopePos = sp;
        }
    }

    /* for the assistant's trial runs: no meters, and how much the limiter held back on average */
    bool metering = true;
    double limiterAverage() { const double v = grN > 0 ? grSum / (double) grN : 0; grSum = 0; grN = 0; return v; }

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

    /* only the difference the clipping makes is worked out four times as fine and added: where nothing is clipped, the sound is
       the input to the last bit, 12 samples later */
    struct Clipper
    {
        static constexpr int taps = 12;      /* per phase */
        float h[2 * taps] {}, d[4 * taps] {}, line[taps] {}; int pos = 0, dp = 0, lp = 0, busy = 0;
        static const float (*table())[taps]
        {
            static float c[4][taps] = {};
            static bool made = [] {
                for (int k = 0; k < 4; ++k)
                {
                    double sum = 0;
                    for (int j = 0; j < taps; ++j)
                    {
                        const double t = (double) (j * 4 + k) - (4 * taps - 1) * 0.5, x = t / 4.0, w = 0.42 + 0.5 * std::cos (3.14159265358979 * t / (2.0 * taps)) + 0.08 * std::cos (2 * 3.14159265358979 * t / (2.0 * taps));
                        c[k][j] = (float) ((std::abs (x) < 1e-9 ? 1.0 : std::sin (3.14159265358979 * x) / (3.14159265358979 * x)) * w); sum += c[k][j];
                    }
                    for (auto& v : c[k]) v = (float) (v / sum);
                }
                return true; } ();
            (void) made; return c;
        }
        float run (float in, float ceiling, float most)
        {
            const float knee = ceiling * 0.84f, out = line[lp]; line[lp] = in; if (++lp >= taps - 1) lp = 0;
            h[pos] = h[pos + taps] = in; if (++pos >= taps) pos = 0;
            if (most < 0.999f && std::abs (in) > knee * 0.8f) busy = 2 * taps + 2;
            if (busy <= 0) return out;
            --busy;
            const auto* c = table(); const float* x = h + pos; float back = 0;
            for (int k = 0; k < 4; ++k)
            {
                float y = 0; for (int j = 0; j < taps; ++j) y += c[k][j] * x[taps - 1 - j];
                const float a = std::abs (y); float e = 0;
                if (a > knee) { const float room = ceiling - knee, soft = knee + room * std::tanh ((a - knee) / room); e = std::copysign (std::max (soft, a * most) - a, y); }
                d[dp] = e; if (++dp >= 4 * taps) dp = 0;
            }
            /* back to one sample: the same filter over the last 48 differences */
            for (int k = 0; k < 4; ++k) for (int j = 0; j < taps; ++j) back += c[k][j] * d[(dp + 4 * taps - 1 - (j * 4 + k)) % (4 * taps)];
            return out + 0.25f * back;
        }
    };

    struct Coefs { float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0; };
    struct Biquad
    {
        float z1 = 0, z2 = 0;
        float run (float x, const Coefs& c) { const float y = c.b0 * x + z1; z1 = c.b1 * x - c.a1 * y + z2; z2 = c.b2 * x - c.a2 * y; return y; }
    };
    using Pair = std::array<Biquad, 2>;
    double fs = 48000;
    Coefs cLow, cHigh, cLowCut, cBell[3], cBandLo, cBandHi, cBandLo4, cBandHi4, cMono, cGlueHp, cKShelf, cKHp, cExLo, cExHi, cExOut;
    Pair lowShelf, highShelf, lowCut, bell0, bell1, bell2, kShelf, kHp, glueHp, monoLo, bLo, bHi, exBp1, exBp2, exHp1, exHp2;
    float bandEnv[3] {}, bandAtt[3] {}, bandRel[3] {}, bandGr[3] {}, bandWant[3] {}, grK = 0.01f;
    float glueFast = 0, glueSlow = 0, glueAtt = 0, glueRel = 0, glueAttS = 0, glueRelS = 0, glueGr = 0, glueWant = 0;
    float exEnv[2] {}, exAtt = 0, exRel = 0, gIn = 1, gDrive = 1, gCeil = 0.7f, gClip = 1;
    Clipper clipper[2];
    unsigned tick = 0;
    /* the limiter: what it needs, the highest of the next 5 ms, and the way there as a straight line - no overshoot, no corner */
    std::vector<float> delay[2], need, box; std::vector<unsigned> needAt;
    int look = 240, pos = 0, boxPos = 0, qHead = 0, qLen = 0, hold = 0; unsigned clock = 0; double boxSum = 0; float slow = 0, fast = 0, slowAtt = 0, slowRel = 0, fastRel = 0;
    double grSum = 0; long grN = 0;
    float limit (float want)
    {
        /* what lasts goes into the slow memory (half a second), what sticks out of it into the fast one */
        slow += (want - slow) * (want > slow ? slowAtt : slowRel);
        const float rest = want - slow;
        if (rest >= fast) { fast = std::max (0.0f, rest); hold = look * 2; } else if (hold > 0) --hold; else fast += (std::max (0.0f, rest) - fast) * fastRel;
        const float v = std::max (want, slow + fast);
        const int cap = look + 2, bn = (int) box.size();
        while (qLen > 0 && need[(size_t) ((qHead + qLen - 1) % cap)] <= v) --qLen;
        need[(size_t) ((qHead + qLen) % cap)] = v; needAt[(size_t) ((qHead + qLen) % cap)] = clock; ++qLen;
        while (qLen > 1 && clock - needAt[(size_t) qHead] > (unsigned) look) {      /* (the newest always stays: this ends, whatever stands in there) */ qHead = (qHead + 1) % cap; --qLen; }
        const float top = need[(size_t) qHead];
        boxSum += (double) top - (double) box[(size_t) boxPos]; box[(size_t) boxPos] = top; ++clock;
        if (++boxPos >= bn) { boxPos = 0; boxSum = 0; for (float b : box) boxSum += b; }      /* no rounding error grows */
        return (float) std::max (0.0, boxSum / bn);
    }
    static float dbGain (float d) { return std::exp (d * 0.11512925f); }
    static float squeeze (float over, float ratio, float knee)
    {
        const float s = 1.0f - 1.0f / ratio;
        return over > knee * 0.5f ? over * s : over > -knee * 0.5f ? s * (over + knee * 0.5f) * (over + knee * 0.5f) / (2.0f * knee) : 0.0f;
    }
    int loudN = 0;
    double loudAcc = 0, loudMs = 0;
    bool cutOn = false; float lastLow = 99, lastHigh = 99, lastCut = 0, lastBell[3] { 99, 99, 99 }, lastBellHz[3] {};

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

    Coefs peaking (double f, double gainDb, double q) const
    {
        const double A = std::pow (10.0, gainDb / 40.0), w = 2 * 3.14159265358979323846 * f / fs, cs = std::cos (w), al = std::sin (w) / (2 * q), a0 = 1 + al / A;
        return { (float) ((1 + al * A) / a0), (float) (-2 * cs / a0), (float) ((1 - al * A) / a0), (float) (-2 * cs / a0), (float) ((1 - al / A) / a0) };
    }

    void fixedFilters()
    {
        const double top = fs * 0.45;
        cBandLo = pass (true, 130); cBandHi = pass (false, std::min (3800.0, top)); cMono = pass (false, 120); cGlueHp = pass (false, 130);
        const double keep = fs; fs = keep / 4; cBandLo4 = pass (true, 130); cBandHi4 = pass (false, std::min (3800.0, fs * 0.45)); fs = keep;
        cKShelf = shelf (false, 1500, 4.0); cKHp = pass (false, 38, 0.5);
        cExLo = pass (false, 2400); cExHi = pass (true, std::min (8000.0, top)); cExOut = pass (false, std::min (5500.0, top));
        /* the lows take their time: the hit of a kick passes, only its body is held */
        bandAtt[0] = tc (fs, 45); bandRel[0] = tc (fs, 220); bandAtt[1] = tc (fs, 18); bandRel[1] = tc (fs, 160); bandAtt[2] = tc (fs, 7); bandRel[2] = tc (fs, 90);
        glueAtt = tc (fs, 18); glueRel = tc (fs, 90); glueAttS = tc (fs, 250); glueRelS = tc (fs, 900);
        exAtt = 1.0f - tc (fs, 2); exRel = 1.0f - tc (fs, 40); grK = 1.0f - tc (fs, 4);
        slowAtt = 1.0f - tc (fs, 90); slowRel = 1.0f - tc (fs, 500); fastRel = 1.0f - tc (fs, 45);
        smK = 1.0f - tc (fs, 10);
    }
    void shelves()
    {
        if (std::abs (sm[0] - lastLow) > 1e-3f) { lastLow = sm[0]; cLow = shelf (true, 85, lastLow, 0.6); }
        if (std::abs (sm[1] - lastHigh) > 1e-3f) { lastHigh = sm[1]; cHigh = shelf (false, std::min (9500.0, fs * 0.42), lastHigh, 0.6); }
    }
    void slowCoefs (const MasterParams& p)
    {
        gIn = dbGain (sm[13]); gDrive = dbGain (sm[6]); gCeil = dbGain (sm[7]); gClip = dbGain (-sm[26]);
        shelves();
        if (std::abs (sm[21] - lastCut) > 0.05f) { lastCut = sm[21]; cutOn = lastCut > 8.0f; cLowCut = pass (false, std::clamp (lastCut, 8.0f, 300.0f)); }
        for (int k = 0; k < 3; ++k)
            if (const float hz = p.bellHz[k].load (std::memory_order_relaxed); std::abs (sm[18 + k] - lastBell[k]) > 1e-3f || hz != lastBellHz[k])
            { lastBell[k] = sm[18 + k]; lastBellHz[k] = hz; cBell[k] = peaking (std::clamp ((double) hz, 30.0, fs * 0.42), lastBell[k], 0.8); }
    }
    static constexpr int NSM = 27;
    float sm[NSM] {}, smK = 0.01f;
    float act = 1.0f; bool actSet = false;   /* how much of the chain is heard */
    bool smSet = false;
};
