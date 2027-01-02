/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* PERFORM: hold-to-play effects on the whole mix, in time with the song (LIVE pads):
 *  FILTER sweeps down while held, STUTTER repeats the last 1/16, TAPE STOP slows to a halt over a beat,
 *  ECHO throws a dotted-1/8 echo, WASH drowns it in reverb, RISER builds noise up over two bars.
 * MUTATE pads (after COLLAPSE): ERODE eats 1/16 slices of the mix and spreads while held, MORPH drives the mix through
 * four worlds (TOY, GLASS, RUBBER, BRUTAL), ENTANGLE swaps each 1/16 for another one from the last bar, RIPPLE makes
 * every hit echo (on the grid, then off it, then echoes of echoes). Plus GATE (a 1/16 chop) and CRUSH (bits and rate).
 * XY (the fields of the LIVE page): with `play` on, the effect is where the hand is, now - no sweep of its own. X and Y:
 * FILTER low-pass < | > high-pass, resonance. STUTTER size, fade. TAPE STOP how fast, how far. ECHO time, feedback. WASH size, mix.
 * RISER pitch, level. ERODE how much is eaten, how deep. MORPH the world, how much of it. ENTANGLE chaos, mix. RIPPLE swarm, level.
 * GATE rate, depth. CRUSH rate, bits. A controller's pad without a hand on the field plays as it always did, with the pad's settings.
 * Letting go brings everything back smoothly; echo and reverb tails ring out. Pure C++, testable on its own. */
#pragma once
#include <atomic>
#include <cmath>
#include <vector>
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <string>

class PerformFx
{
public:
    enum Fx { filter, stutter, tapeStop, echo, wash, riser, erode, morph, entangle, ripple, gate, crush, numFx };
    std::atomic<bool> held[numFx] {};
    std::atomic<bool> play[numFx] {}, again[numFx] {};      /* again: held on, but from the beginning (STUTTER takes a new slice) */
    std::atomic<float> px[numFx] {}, py[numFx] {};
    std::atomic<float> bpm { 120.0f };
    std::atomic<float> bar { 4.0f };        /* how long a bar of the song is, in beats */

    /* what the hand does on a field, in words */
    static std::string reading (int fx, float x, float y)
    {
        char b[64];
        const int px100 = (int) std::lround (x * 100), py100 = (int) std::lround (y * 100);
        switch (fx)
        {
            case filter: { bool low = true; const float hz = xyFilter (x, low);
                           if (hz <= 0) std::snprintf (b, sizeof b, "OPEN");
                           else if (hz < 1000) std::snprintf (b, sizeof b, "%s %d Hz", low ? "LOW" : "HIGH", (int) hz); else std::snprintf (b, sizeof b, "%s %.1f kHz", low ? "LOW" : "HIGH", hz * 0.001f); return b; }
            case stutter: case echo: case gate: return settingText (fx, 0, x) + "   " + settingText (fx, 1, fx == echo ? y * 0.85f : y);
            case tapeStop: std::snprintf (b, sizeof b, "%s   to %d %%", settingText (fx, 0, x).c_str(), (int) std::lround (y * 75)); return b;
            case morph: { static const char* t[] = { "TOY", "GLASS", "RUBBER", "BRUTAL" }; std::snprintf (b, sizeof b, "%s   %d %%", t[std::min (3, (int) (x * 4.0f))], py100); return b; }
            case crush: std::snprintf (b, sizeof b, "rate / %d   %d bit", (int) std::lround (1 + x * 11), (int) std::lround (12 - y * 7)); return b;
            default: std::snprintf (b, sizeof b, "%d %%   %d %%", px100, py100); return b;
        }
    }
    static float xyFilter (float x, bool& low)      /* 0: open in the middle */
    {
        low = x < 0.5f;
        if (x > 0.47f && x < 0.53f) return 0.0f;
        return low ? 70.0f * std::pow (18000.0f / 70.0f, x / 0.47f) : 25.0f * std::pow (9000.0f / 25.0f, (x - 0.53f) / 0.47f);
    }

    /* every pad has two settings (0..1), the same for all songs: each player tunes the pads to their own style.
       The defaults give the sound the pads had before they could be set. */
    static constexpr int numPar = 2;
    static std::atomic<float>& setting (int fx, int k)
    {
        static std::atomic<float> v[numFx][numPar] = {};
        static bool init = [] { for (int f = 0; f < numFx; ++f) for (int j = 0; j < numPar; ++j) v[f][j] = defaultSetting (f, j); return true; } ();
        (void) init;
        return v[fx][k];
    }
    static float defaultSetting (int fx, int k)
    {
        static const float d[numFx][numPar] = { { 0.5f, 0.5f }, { 0.4f, 0.0f }, { 0.5f, 0.0f }, { 0.5f, 0.611f }, { 0.5f, 0.5f }, { 0.5f, 0.5f },
                                                { 0.5f, 1.0f }, { 0.5f, 1.0f }, { 0.5f, 1.0f }, { 0.5f, 0.5f }, { 0.5f, 1.0f }, { 0.5f, 1.0f } };
        return d[fx][k];
    }
    static const char* settingName (int fx, int k)
    {
        static const char* n[numFx][numPar] = { { "TIME", "DEPTH" }, { "SIZE", "FADE" }, { "TIME", "" }, { "TIME", "FEEDBACK" }, { "SIZE", "MIX" },
                                                { "TIME", "LEVEL" }, { "SPEED", "DEPTH" }, { "SPEED", "WORLDS" }, { "SPEED", "CHAOS" },
                                                { "SPEED", "LEVEL" }, { "RATE", "DEPTH" }, { "SPEED", "DEPTH" } };
        return n[fx][k];
    }
    /* how a setting reads, for the pad's settings box */
    static std::string settingText (int fx, int k, float v)
    {
        char b[48];
        auto pct = [&] (float x) { std::snprintf (b, sizeof b, "%d %%", (int) std::lround (x * 100)); return std::string (b); };
        auto times = [&] (float x) { std::snprintf (b, sizeof b, "x %.2f", x); return std::string (b); };
        switch (fx * 10 + k)
        {
            case 0:  std::snprintf (b, sizeof b, "%.2g bars", barsOf (v)); return b;
            case 1:  std::snprintf (b, sizeof b, "down to %d Hz", (int) filterLow (v)); return b;
            case 10: { static const char* t[] = { "1/32", "1/16", "1/8", "1/4" }; return t[stutterIdx (v)]; }
            case 11: return pct (v);
            case 20: std::snprintf (b, sizeof b, "%.2g beats", tapeBeats (v)); return b;
            case 30: { static const char* t[] = { "1/16", "1/8", "dotted 1/8", "1/4", "dotted 1/4" }; return t[echoIdx (v)]; }
            case 31: return pct (v * 0.9f);
            case 41: return pct (v);
            case 50: std::snprintf (b, sizeof b, "%.2g bars", 2.0f * barsOf (v)); return b;
            case 100: { static const char* t[] = { "1/8", "1/16", "1/32" }; return t[gateIdx (v)]; }
            case 71: { static const char* t[] = { "TOY", "GLASS", "RUBBER", "BRUTAL" }; return std::string ("up to ") + t[worlds (v) - 1]; }
            default: return k == 0 ? times (speedOf (v)) : pct (v);
        }
    }
    static float barsOf (float v) { return std::pow (4.0f, (v - 0.5f) * 2.0f); }                 /* 1/4 .. 4, 1 in the middle */
    static float speedOf (float v) { return std::pow (4.0f, (v - 0.5f) * 2.0f); }
    static float filterLow (float v) { return 2000.0f * std::pow (0.01f, v); }                  /* 2 kHz .. 20 Hz */
    static int stutterIdx (float v) { return std::min (3, (int) (v * 4.0f)); }
    static float tapeBeats (float v) { return std::pow (8.0f, (v - 0.5f) * 2.0f); }            /* 1/8 .. 8 beats */
    static int echoIdx (float v) { return std::min (4, (int) (v * 5.0f)); }
    static int gateIdx (float v) { return std::min (2, (int) (v * 3.0f)); }
    static int worlds (float v) { return 1 + std::min (3, (int) (v * 3.999f)); }

    void prepare (double sampleRate)
    {
        sr = (float) sampleRate;
        const int n = (int) (sr * 4.0f);
        for (auto* b : { &hist[0], &hist[1], &dly[0], &dly[1] }) b->assign ((size_t) n, 0.0f);
        for (auto& c : comb) for (auto& v : c) v.assign ((size_t) (sr * 0.05f), 0.0f);
        for (auto& c : mcomb) c.assign ((size_t) std::max (8.0f, sr * 0.0023f), 0.0f);
        /* (the lines may be shorter now: every place in them starts over) */
        dw = 0; echoA = echoB = -1; echoFade = 1; stutterStart = stutterPos = stutterSeam = 0;
        reset();
    }
    void reset()
    {
        for (auto* b : { &hist[0], &hist[1], &dly[0], &dly[1] }) std::fill (b->begin(), b->end(), 0.0f);
        for (auto& c : comb) for (auto& v : c) std::fill (v.begin(), v.end(), 0.0f);
        cutoff = 1.0f; lpz[0] = lpz[1] = 0; for (auto& z : svf) z = 0; xyMix = 0; hpz[0] = hpz[1] = hpx[0] = hpx[1] = 0;
        tapeRate = 1.0f; tapePos = 0; tapeMix = 0; stutterOn = false; stutMix = 0; riserAmt = 0; washAmt = 0; echoIn = 0;
        w = 0; sliceN = 0; slicePos = 0;
        for (auto& t : heldT) t = 0;
        acid = 0; erodeG = 1; for (auto& e : eaten) e = false;
        morphAmt = morphMix = 0; for (auto& z : mz) z = 0; for (auto& c : mcomb) std::fill (c.begin(), c.end(), 0.0f);
        entMix = 0; entOff = entPrev = 0; entFade = 1;
        for (auto& v : rv) v.on = false; envF = envS = 0; hitGap = 0;
        gateMix = 0; gateG = 1; crushMix = 0; crushPh = 0; crushL = crushR = 0;
    }
    bool active() const
    {
        for (auto& h : held) if (h.load()) return true;
        bool ripples = false;
        for (auto& v : rv) ripples = ripples || v.on;
        return xyMix > 1.0e-4f || cutoff < 0.999f || tapeMix > 1.0e-4f || stutMix > 1.0e-4f || riserAmt > 1.0e-4f || washAmt > 1.0e-4f || echoIn > 1.0e-4f
            || acid > 1.0e-4f || erodeG < 0.999f || morphAmt > 1.0e-4f || morphMix > 1.0e-4f || entMix > 1.0e-4f || gateMix > 1.0e-4f || crushMix > 1.0e-4f
            || ripples || tailLeft > 0;
    }

    void process (float* const* ch, int nch, int n)
    {
        if (hist[0].empty() || nch < 1) return;
        float* L = ch[0];
        float* R = nch > 1 ? ch[1] : ch[0];
        const int H = (int) hist[0].size();
        const float beat = 60.0f / std::max (40.0f, bpm.load()) * sr;
        const float k = 1.0f / (0.02f * sr);   /* ~20 ms smoothing */

        for (int f = 0; f < numFx; ++f)
        {
            hand[f] = play[f].load() && held[f].load();
            const float x = std::min (1.0f, std::max (0.0f, px[f].load())), y = std::min (1.0f, std::max (0.0f, py[f].load()));
            if (hand[f] && ! wasHand[f]) { xs[f] = x; ys[f] = y; }      /* it begins where the hand comes down */
            wasHand[f] = hand[f]; xt[f] = x; yt[f] = y;
            /* the hand's place, else the pad's settings. Let go: it rings out as it was, nothing jumps back */
            const bool byHand = f == stutter || f == echo || f == wash || f == gate || f == tapeStop;
            if (held[f].load() || ! parSet)
                for (int j = 0; j < numPar; ++j) parTo[f][j] = hand[f] && byHand && ! (f == tapeStop && j == 1) ? (j == 0 ? x : f == echo ? y * 0.85f : y) : setting (f, j).load();
            for (int j = 0; j < numPar; ++j) if (! (parSet && glides (f, j))) par[f][j] = parTo[f][j];
        }
        parSet = true;
        bool any = false;
        for (auto& h : held) any = any || h.load();
        if (! any && ! active()) { for (int i = 0; i < n; ++i) { hist[0][(size_t) w] = L[i]; hist[1][(size_t) w] = R[i]; w = (w + 1) % H; } return; }
        tailLeft = (int) (sr * 6.0f);

        for (int i = 0; i < n; ++i)
        {
            hist[0][(size_t) w] = L[i];
            hist[1][(size_t) w] = R[i];
            float l = L[i], r = R[i];
            for (int f : { (int) stutter, (int) echo, (int) wash, (int) gate }) par[f][1] += (parTo[f][1] - par[f][1]) * k;
            par[wash][0] += (parTo[wash][0] - par[wash][0]) * k;
            for (int f = 0; f < numFx; ++f) if (hand[f]) { xs[f] += (xt[f] - xs[f]) * k; ys[f] += (yt[f] - ys[f]) * k; }

            /* STUTTER: the 1/16 before the press, again and again */
            static const float stutDiv[4] = { 8.0f, 4.0f, 2.0f, 1.0f };
            const int slice = std::max (128, (int) (beat / stutDiv[stutterIdx (par[stutter][0])]));
            const bool stH = held[stutter].load();
            stutMix += ((stH ? 1.0f : 0.0f) - stutMix) * k * 4.0f;   /* ~5 ms crossfade in and out: no click on press or release */
            if (stH && ! stutterOn) { stutterOn = true; stutterStart = (w - slice + H) % H; stutterPos = 0; stutterSeam = slice - 64; stutGain = 1.0f; }
            if (again[stutter].load() && stutterOn && stH)      /* a new slice, faded over from where the old one was */
            {
                again[stutter] = false;
                const int was = (stutterStart + stutterPos) % H; stutterStart = (w - slice + H) % H;
                stutterSeam = (was - stutterStart + H) % H; stutterPos = 0; stutGain = 1.0f;
            }
            if (stutterOn)
            {
                const int p = (stutterStart + stutterPos) % H;
                const float fade = std::min (1.0f, ((float) stutterPos + 1.0f) / 64.0f);
                /* the loop's own seam: fade the slice's end into its start */
                const int q = (stutterStart + stutterPos + stutterSeam) % H;
                const float sl = stutterPos < 64 ? hist[0][(size_t) p] * fade + hist[0][(size_t) q] * (1 - fade) : hist[0][(size_t) p];
                const float sr2 = stutterPos < 64 ? hist[1][(size_t) p] * fade + hist[1][(size_t) q] * (1 - fade) : hist[1][(size_t) p];
                stutGainS += (stutGain - stutGainS) * k * 4.0f;
                l += (sl * stutGainS - l) * stutMix; r += (sr2 * stutGainS - r) * stutMix;
                if (++stutterPos >= std::max (64, slice - 64)) { stutterSeam = stutterPos; stutterPos = 0; stutGain *= 1.0f - 0.3f * par[stutter][1]; }   /* FADE: each repeat quieter */
                if (! stH && stutMix < 1.0e-4f) stutterOn = false;
            }

            /* TAPE STOP: the playback rate falls to zero over a beat (reads behind the write head) */
            const bool tpH = held[tapeStop].load();
            if (tpH)
            {
                const float floor = hand[tapeStop] ? 0.75f * ys[tapeStop] : 0.0f, d = 1.0f / (beat * tapeBeats (par[tapeStop][0]));
                tapeRate = tapeRate > floor ? std::max (floor, tapeRate - d) : std::min (floor, tapeRate + d); tapeMix = 1.0f;
            }
            else tapeMix += (0.0f - tapeMix) * k * 3.0f;              /* letting go: crossfade back to the live mix */
            if (tapeMix > 1.0e-4f)
            {
                const float dl = l, dr = r;
                tapePos += 1.0f - tapeRate;                         /* how far it lags behind */
                tapePos = std::min (tapePos, (float) H - 4.0f);
                float rp = (float) w - tapePos;
                while (rp < 0) rp += (float) H;
                const int whole = (int) rp, a = whole % H, b = (a + 1) % H;      /* (a hair below 0 and H on top rounds to H) */
                const float f = rp - (float) whole;
                l = (hist[0][(size_t) a] * (1 - f) + hist[0][(size_t) b] * f) * std::min (1.0f, tapeRate * 4.0f);
                r = (hist[1][(size_t) a] * (1 - f) + hist[1][(size_t) b] * f) * std::min (1.0f, tapeRate * 4.0f);
                l = dl + (l - dl) * tapeMix; r = dr + (r - dr) * tapeMix;
            }
            else { tapePos = 0; tapeRate = 1.0f; }

            /* FILTER: low-pass sweeping down over a bar while held */
            const bool sweep = held[filter].load() && ! hand[filter];
            const float cutTarget = sweep ? 0.0f : 1.0f;
            cutoff += (cutTarget - cutoff) * (sweep ? 3.0f / (beat * bar * barsOf (par[filter][0])) : k);
            if (cutoff < 0.999f)
            {
                const float lo = filterLow (par[filter][1]);
                const float hz = lo * std::pow (20000.0f / lo, cutoff);
                const float g = 1.0f - std::exp (-2.0f * 3.14159265f * hz / sr);
                lpz[0] += g * (l - lpz[0]); lpz[1] += g * (r - lpz[1]);
                lpz[0] += 0.0f;
                l = lpz[0]; r = lpz[1];
            }
            else { lpz[0] = l; lpz[1] = r; }
            /* the filter under the hand: left low-pass, right high-pass, up resonance (a state variable filter, safe while it moves) */
            xyMix += ((hand[filter] ? 1.0f : 0.0f) - xyMix) * k * 2.0f;
            if (xyMix > 1.0e-4f)
            {
                /* two filters side by side, each parked wide open while the hand is on the other half: one that was switched over in the middle clicked */
                if ((i & 7) == 0)
                {
                    bool low = true; const float hz = xyFilter (xs[filter], low), most = 0.45f * sr;
                    svLow = low; svG[0] = std::tan (3.14159265f * std::min (most, low && hz > 0 ? hz : 18000.0f) / sr); svG[1] = std::tan (3.14159265f * std::min (most, ! low && hz > 0 ? hz : 25.0f) / sr);
                    svR = 1.0f / (0.7f + 7.0f * ys[filter] * ys[filter]);
                }
                svSide += ((svLow ? 0.0f : 1.0f) - svSide) * k * 2.0f;
                float* io[2] = { &l, &r };
                for (int c = 0; c < 2; ++c)
                {
                    const float in = *io[c]; float way[2];
                    for (int j = 0; j < 2; ++j)
                    {
                        float& a = svf[j * 4 + c * 2]; float& b = svf[j * 4 + c * 2 + 1]; const float g = svG[j];
                        const float hp = (in - (svR + g) * a - b) / (1.0f + g * (g + svR)), bp = g * hp + a, lp = g * bp + b;
                        a = g * hp + bp; b = g * bp + lp; way[j] = j == 0 ? lp : hp;
                    }
                    float y = (way[0] + (way[1] - way[0]) * svSide) * (0.6f + 0.4f * std::min (1.0f, svR));      /* the peak takes no headroom */
                    if (std::abs (y) > 1.0f) y = (y > 0 ? 1.0f : -1.0f) * (1.0f + std::tanh (std::abs (y) - 1.0f));
                    *io[c] = in + (y - in) * xyMix;
                }
            }
            else { for (auto& z : svf) z = 0; svSide = xs[filter] > 0.5f ? 1.0f : 0.0f; }

            /* ECHO: dotted 1/8, fed only while held */
            echoIn += ((held[echo].load() ? 1.0f : 0.0f) - echoIn) * k;
            {
                const int D = (int) dly[0].size();
                const int len = std::min (D - 1, (int) (beat * echoLen[echoIdx (par[echo][0])]));
                if (echoB < 0) echoA = echoB = len;
                if (len != echoB && echoFade >= 1.0f) { echoA = echoB; echoB = len; echoFade = 0; }     /* another time: faded over, no jump */
                echoFade = std::min (1.0f, echoFade + 1.0f / (0.03f * sr));
                const int rp = (dw - echoB + D) % D, ra = (dw - echoA + D) % D;
                const float el = dly[0][(size_t) rp] * echoFade + dly[0][(size_t) ra] * (1 - echoFade), er = dly[1][(size_t) rp] * echoFade + dly[1][(size_t) ra] * (1 - echoFade);
                const float efb = 0.9f * par[echo][1];
                dly[0][(size_t) dw] = l * echoIn + er * efb;   /* ping-pong */
                dly[1][(size_t) dw] = r * echoIn + el * efb;
                dw = (dw + 1) % D;
                l += el; r += er;
            }

            /* WASH: a dense comb reverb fed while held */
            washAmt += ((held[wash].load() ? 1.0f : 0.0f) - washAmt) * k * 0.5f;
            {
                float in = (l + r) * 0.5f * washAmt, outL = 0, outR = 0;
                static const float fb[4] = { 0.84f, 0.85f, 0.86f, 0.87f };
                static const float len[4] = { 0.0297f, 0.0371f, 0.0411f, 0.0437f };
                for (int c = 0; c < 4; ++c)
                    for (int s = 0; s < 2; ++s)
                    {
                        auto& v = comb[c][s];
                        const int L2 = std::max (16, std::min ((int) v.size() - 1, (int) (len[c] * sr) + s * 23));
                        const int p = (int) (cw % (unsigned) L2);
                        const float y = v[(size_t) p];
                        v[(size_t) p] = in + y * std::min (0.97f, fb[c] + (par[wash][0] - 0.5f) * 0.2f);
                        (s == 0 ? outL : outR) += y * 0.25f;
                    }
                ++cw;
                l += outL * 1.6f * par[wash][1]; r += outR * 1.6f * par[wash][1];
            }

            /* RISER: noise high-passed, swelling over two bars */
            if (hand[riser]) riserAmt += (0.05f + 0.95f * xs[riser] - riserAmt) * k;
            else if (held[riser].load()) riserAmt = std::min (1.0f, riserAmt + 1.0f / (beat * bar * 2.0f * barsOf (par[riser][0])));
            else riserAmt = std::max (0.0f, riserAmt - k);
            if (riserAmt > 1.0e-4f)
            {
                rng = rng * 1664525u + 1013904223u;
                const float noise = ((float) (rng >> 9) / 4194304.0f - 1.0f);
                const float hz = 300.0f + 9000.0f * riserAmt * riserAmt;
                const float a = std::exp (-2.0f * 3.14159265f * hz / sr);
                for (int s = 0; s < 2; ++s)
                {
                    const float y = a * (hpz[s] + noise - hpx[s]);
                    hpx[s] = noise; hpz[s] = y;
                }
                const float lvl = (hand[riser] ? 0.12f + 0.38f * riserAmt : riserAmt * riserAmt * 0.5f) * (hand[riser] ? ys[riser] : par[riser][1]);
                l += hpz[0] * lvl; r += hpz[1] * lvl;
            }

            mutate (l, r, i, beat, k, H);

            L[i] = l;
            if (nch > 1) R[i] = r;
            w = (w + 1) % H;
        }
        for (int f = 0; f < numFx; ++f) heldT[f] = held[f].load() ? heldT[f] + n : 0;
        tailLeft = std::max (0, tailLeft - n);
    }

private:
    float rnd() { rng = rng * 1664525u + 1013904223u; return (float) (rng >> 8) / 16777216.0f; }
    float heldBeats (int f, int i, float beat) const { return held[f].load() ? (float) (heldT[f] + i) / beat : 0.0f; }
    float rd (int c, float back, int H) const   /* the mix as it was 'back' samples ago (interpolated) */
    {
        float p = (float) w - back;
        while (p < 0) p += (float) H;
        const int a = (int) p % H, b = (a + 1) % H;
        const float f = p - std::floor (p);
        return hist[c][(size_t) a] * (1 - f) + hist[c][(size_t) b] * f;
    }

    void mutate (float& l, float& r, int i, float beat, float k, int H)
    {
        /* the 1/16 grid these pads share */
        const float S = std::max (64.0f, beat / 4.0f);
        bool newSlice = false;
        if ((slicePos += 1.0f) >= S) { slicePos -= S; ++sliceN; newSlice = true; }

        /* ERODE: slices get eaten; the acid spreads to neighbours while held, heals when let go */
        {
            const bool h = held[erode].load();
            if (hand[erode]) acid = xs[erode];
            else if (h) acid = std::min (1.0f, 0.15f + heldBeats (erode, i, beat) * speedOf (par[erode][0]) / 16.0f) * par[erode][1];
            else acid = std::max (0.0f, acid - 1.0f / (beat * 4.0f));
            if (newSlice)
            {
                const int s = sliceN & 15, prev = (sliceN + 15) & 15, next = (sliceN + 1) & 15;
                if (eaten[s] && rnd () > 0.35f + 0.65f * acid) eaten[s] = false;           /* healing */
                else if (! eaten[s] && (rnd () < acid * 0.5f || ((eaten[prev] || eaten[next]) && rnd () < acid * 0.7f))) eaten[s] = true;
                if (acid <= 0.0f) for (auto& e : eaten) e = false;
            }
            const float tgt = (acid > 0.0f && eaten[sliceN & 15]) ? (hand[erode] ? 1.0f - ys[erode] : 0.0f) : 1.0f;
            erodeG += (tgt - erodeG) * k * 6.0f;   /* ~3 ms edges */
            l *= erodeG; r *= erodeG;
        }

        /* ENTANGLE: each 1/16 is played by another 1/16 of the last bar: pairs (a half bar away), then a rotation,
           then anything */
        {
            const bool h = held[entangle].load();
            entMix += ((h ? (hand[entangle] ? ys[entangle] : 1.0f) : 0.0f) - entMix) * k * 4.0f;
            if (entMix > 1.0e-4f)
            {
                if (newSlice && h)
                {
                    const float e = hand[entangle] ? xs[entangle] : std::min (1.0f, 0.2f + heldBeats (entangle, i, beat) * speedOf (par[entangle][0]) / 12.0f) * par[entangle][1], x = rnd();
                    int sl = 0;
                    if (e < 0.4f) sl = x < 0.6f ? 8 : 0;
                    else if (e < 0.7f) sl = x < 0.7f ? 4 + (sliceN % 3) * 4 : 8;
                    else sl = 1 + (int) (rnd() * 15.0f);
                    entPrev = entOff; entOff = std::min ((float) H - S * 2.0f - 8.0f, (float) sl * S); entFade = 0;
                }
                entFade = std::min (1.0f, entFade + 1.0f / 96.0f);
                const float a0 = rd (0, entOff, H) * entFade + rd (0, entPrev, H) * (1 - entFade);
                const float a1 = rd (1, entOff, H) * entFade + rd (1, entPrev, H) * (1 - entFade);
                l += (a0 - l) * entMix; r += (a1 - r) * entMix;
            }
            else entOff = entPrev = 0;
        }

        /* RIPPLE: every hit echoes: on the grid at first, off the grid the longer it is held, then the echoes echo */
        {
            const float x = std::abs (l) + std::abs (r);
            envF += (x - envF) * (x > envF ? 0.3f : 0.002f);
            envS += (x - envS) * 0.0005f;
            if (hitGap > 0) --hitGap;
            const bool h = held[ripple].load();
            if (h && hitGap == 0 && envF > envS * 1.8f + 0.01f)
            {
                hitGap = (int) (S * 0.75f);
                const float rr = hand[ripple] ? xs[ripple] : std::min (1.0f, 0.2f + heldBeats (ripple, i, beat) * speedOf (par[ripple][0]) / 16.0f);
                const float rl = 2.0f * (hand[ripple] ? 0.8f * ys[ripple] : par[ripple][1]);
                const int taps = 1 + (int) (rr * 3.0f);
                for (int t = 0; t < taps; ++t)
                {
                    const float d = rr < 0.5f ? S * (float) (2 + 2 * t + (int) (rnd() * 2.0f))         /* 1/8, 3/16 ... on the grid */
                                              : S * (1.0f + 6.0f * rnd());                              /* waves: off it */
                    spawn (d, rl * 0.6f * (0.5f + 0.4f * rr) / (1.0f + t * 0.6f), rnd() * 2 - 1, (int) (S * 1.2f));
                    if (rr > 0.6f) spawn (d * 1.8f, rl * 0.35f * rr * 0.6f, rnd() * 2 - 1, (int) (S * 1.2f));   /* SWARM */
                }
            }
            for (auto& v : rv)
                if (v.on)
                {
                    if (v.wait > 0) { --v.wait; continue; }
                    const float ph = (float) v.pos / (float) v.len, win = 0.5f - 0.5f * std::cos (6.2831853f * ph);
                    const float back = (float) (v.age);
                    const float s0 = rd (0, back, H) * win * v.g, s1 = rd (1, back, H) * win * v.g;
                    l += s0 * (1 - std::max (0.0f, v.pan)); r += s1 * (1 + std::min (0.0f, v.pan));
                    if (++v.pos >= v.len) v.on = false;
                }
        }

        /* MORPH: the mix goes through four worlds while held: TOY, GLASS, RUBBER, BRUTAL (2 beats each) */
        {
            const bool h = held[morph].load();
            if (hand[morph]) morphAmt += (0.5f + 3.5f * xs[morph] - morphAmt) * k;
            else if (h) morphAmt = std::min ((float) worlds (par[morph][1]), 0.5f + heldBeats (morph, i, beat) * 0.5f * speedOf (par[morph][0]));
            else morphAmt = std::max (0.0f, morphAmt - 4.0f / (0.25f * sr));
            if (morphAmt > 1.0e-4f || morphMix > 1.0e-4f)
            {
                static const float HP[5] = { 20, 450, 250, 30, 60 }, LP[5] = { 20000, 5500, 16000, 900, 5000 };
                static const float FB[5] = { 0, 0.35f, 0.82f, 0, 0 }, WOB[5] = { 0, 0, 0, 1, 0.15f }, DRV[5] = { 0, 0.15f, 0, 0.35f, 1 };
                const int a = std::min (3, (int) morphAmt);
                const float f = morphAmt - (float) a;
                auto lerp = [&] (const float* t) { return t[a] + f * (t[a + 1] - t[a]); };
                if ((i & 7) == 0)
                {
                    mLfo += 8.0f * 6.2831853f / (beat * 2.0f);   /* RUBBER bounces in 1/8 */
                    const float wob = lerp (WOB);
                    const float lp = std::min (0.45f * sr, lerp (LP) * (1.0f + wob * 1.5f * (0.5f + 0.5f * std::sin (mLfo))));
                    mgLp = 1.0f - std::exp (-6.2831853f * lp / sr);
                    mgHp = 1.0f - std::exp (-6.2831853f * lerp (HP) / sr);
                    mFb = lerp (FB); mDrv = lerp (DRV);
                }
                morphMix += (std::min (1.0f, morphAmt * 2.0f) * (hand[morph] ? ys[morph] : 1.0f) - morphMix) * k * 3.0f;
                const float mix = morphMix;
                float io[2] = { l, r };
                for (int c = 0; c < 2; ++c)
                {
                    float y = io[c];
                    mz[c] += mgHp * (y - mz[c]); y -= mz[c];                     /* high-pass */
                    auto& cb = mcomb[c];                                         /* GLASS: a bright ringing comb */
                    const int N = (int) cb.size(), p = (int) (mcw % (unsigned) N);
                    const float o = cb[(size_t) p];
                    cb[(size_t) p] = y + o * mFb;
                    y = y * (1.0f - mFb * 0.5f) + o * mFb * 0.6f;
                    mz[c + 2] += mgLp * (y - mz[c + 2]); y = mz[c + 2];           /* low-pass */
                    if (mDrv > 0.0f) y = std::tanh (y * (1.0f + mDrv * 7.0f)) / (1.0f + mDrv * 2.0f) * (1.0f + mDrv);
                    io[c] += (y - io[c]) * mix;
                }
                ++mcw;
                l = io[0]; r = io[1];
            }
        }

        /* GATE: a 1/16 chop with soft edges */
        {
            gateMix += ((held[gate].load() ? 1.0f : 0.0f) - gateMix) * k * 4.0f;
            if (gateMix > 1.0e-4f)
            {
                static const uint16_t pat = 0xB6D6;   /* x.xx.xx.x.xx.xx. */
                static const float gDiv[3] = { 2.0f, 1.0f, 0.5f };
                const float G = S * gDiv[gateIdx (par[gate][0])];
                if ((gatePos += 1.0f) >= G) { gatePos -= G; ++gateN; }
                const bool open = (pat >> (15 - (gateN & 15)) & 1) != 0 && gatePos < G * 0.7f;
                gateG += ((open ? 1.0f : 0.0f) - gateG) * k * 6.0f;
                const float g = 1.0f + gateMix * par[gate][1] * (gateG - 1.0f);
                l *= g; r *= g;
            }
            else gateG = 1.0f;
        }

        /* CRUSH: fewer bits and a lower rate, deeper the longer it is held */
        {
            const bool h = held[crush].load();
            crushMix += ((h ? 1.0f : 0.0f) - crushMix) * k * 2.0f;
            if (crushMix > 1.0e-4f)
            {
                const float d = std::min (1.0f, 0.3f + heldBeats (crush, i, beat) * speedOf (par[crush][0]) / 8.0f) * par[crush][1];
                if (h) { crushDepth = hand[crush] ? xs[crush] : d; crushBits = hand[crush] ? ys[crush] : d; }
                const float step = 1.0f / (1.0f + crushDepth * 11.0f), q = std::pow (2.0f, 11.0f - crushBits * 7.0f);
                if ((crushPh += step) >= 1.0f) { crushPh -= 1.0f; crushL = std::round (l * q) / q; crushR = std::round (r * q) / q; }
                l += (crushL - l) * crushMix; r += (crushR - r) * crushMix;
            }
        }
    }
    void spawn (float delay, float g, float pan, int len)
    {
        const int H = (int) hist[0].size(), pre = (int) (sr * 0.005f);
        delay = std::min (delay, (float) (H - len - pre - 8));   /* reads stay inside the history */
        for (auto& v : rv)
            if (! v.on) { v = {}; v.on = true; v.wait = (int) delay; v.len = len; v.age = (int) delay + pre; v.g = g; v.pan = pan; return; }
    }
    /* a ripple voice: after 'wait' samples it plays the hit back (reading 'age' samples behind the write head) */
    struct RVoice { bool on = false; int wait = 0, pos = 0, len = 1, age = 0; float g = 0, pan = 0; };
    RVoice rv[16];
    float envF = 0, envS = 0;
    int hitGap = 0;
    int heldT[numFx] {};
    float slicePos = 0; int sliceN = 0;
    float acid = 0, erodeG = 1; bool eaten[16] {};
    float entMix = 0, entOff = 0, entPrev = 0, entFade = 1;
    float morphAmt = 0, morphMix = 0, mz[4] {}, mgLp = 1, mgHp = 0, mFb = 0, mDrv = 0, mLfo = 0; std::vector<float> mcomb[2]; unsigned mcw = 0;   /* (they count for days) */
    float gateMix = 0, gateG = 1, crushMix = 0, crushPh = 0, crushL = 0, crushR = 0, crushDepth = 0.3f;
    float stutMix = 0, tapeMix = 0, stutGain = 1, stutGainS = 1, gatePos = 0;
    static bool glides (int f, int j) { return (j == 1 && (f == stutter || f == echo || f == wash || f == gate)) || (j == 0 && f == wash); }
    float parTo[numFx][numPar] {}; bool parSet = false;
    int stutterSeam = 0, echoA = -1, echoB = -1; float echoFade = 1;   /* what a changed length fades from */
    int gateN = 0;
    /* the hand: where it is (smoothed), where it wants to be */
    float xs[numFx] {}, ys[numFx] {}, xt[numFx] {}, yt[numFx] {}; bool wasHand[numFx] {}, hand[numFx] {};
    float svf[8] {}, svG[2] { 0.1f, 0.001f }, svR = 1.0f, svSide = 0, xyMix = 0, crushBits = 0.3f; bool svLow = true;
    float par[numFx][numPar] {};
    static constexpr float echoLen[5] = { 0.25f, 0.5f, 0.75f, 1.0f, 1.5f };

    float sr = 44100.0f;
    std::vector<float> hist[2], dly[2];
    std::vector<float> comb[4][2];
    int w = 0, dw = 0; unsigned cw = 0;
    bool stutterOn = false;
    int stutterStart = 0, stutterPos = 0, tailLeft = 0;
    float tapeRate = 1.0f, tapePos = 0, cutoff = 1.0f, lpz[2] {}, echoIn = 0, washAmt = 0, riserAmt = 0, hpz[2] {}, hpx[2] {};
    uint32_t rng = 12345;
};
