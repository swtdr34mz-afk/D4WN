/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* ASSIST on made-up signals: each fault must be found and only that one, a good channel stays untouched, and the
 * result is as loud as before. */
#include <cstdio>
#include <random>
#define D4WN_CONSOLE_DSP_ONLY
#include "../src/ChannelAssist.h"
#include "../src/ChannelListen.h"
using namespace assist;
static int fails = 0;
static void check (bool ok, const char* what) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", what); if (! ok) ++fails; }
static constexpr double sr = 48000, PI = 3.14159265358979;

/* a sung line: a gliding harmonic voice with formants, words with short gaps; every word its own level */
static std::vector<float> voice (double secs, float jumpDb, double gapNoiseDb = -200, double tiltDb = -14)
{
    std::mt19937 rng (3); std::normal_distribution<float> nd (0, 1);
    std::vector<float> d ((size_t) (secs * sr));
    double ph = 0;
    const double notes[] = { 196, 220, 262, 247, 294, 220, 330, 175 };
    float br = 0;
    for (size_t i = 0; i < d.size(); ++i)
    {
        const double t = (double) i / sr, w = t / 0.8; const int k = (int) w; const double x = w - k;
        const double f = notes[k % 8] * (1 + 0.012 * std::sin (2 * PI * 5.2 * t));
        ph += f / sr;
        const double env = x < 0.75 ? std::min (1.0, x * 20) * std::min (1.0, (0.75 - x) * 12) : 0;
        const double lvl = std::pow (10.0, (k % 2 ? -jumpDb : 0.0f) / 20.0);
        double y = 0;
        for (int h = 1; h * f < 15000; ++h)
        {
            const double hf = h * f;
            double g = std::pow (hf / 500.0, tiltDb / 6.02 * 0.5) * 0.12;                                     /* source tilt */
            g *= 1.0 + 1.2 * std::exp (-std::pow (std::log2 (hf / (450 + 150 * (k % 3))) / 0.6, 2)) + 1.0 * std::exp (-std::pow (std::log2 (hf / (1300 + 300 * (k % 2))) / 0.5, 2)) + 0.9 * std::exp (-std::pow (std::log2 (hf / 3000) / 0.5, 2));
            y += g * std::sin (2 * PI * h * ph + h * h);
        }
        const float n = nd (rng); br += (n - br) * 0.3f;
        y += (n - br) * 0.01;
        d[i] = (float) (y * env * lvl * 0.5 + (gapNoiseDb > -150 ? nd (rng) * std::pow (10.0, gapNoiseDb / 20) : 0.0));
    }
    return d;
}
static Result run (const std::vector<float>& d, int kind = vocals, bool console = true, bool gate = true) { return suggestChannel (d, d, sr, kind, console, gate); }
static void show (const char* n, const Result& r)
{
    std::printf ("%s: hp %.0f | %.0f:%.1f %.0f:%.1f %.0f:%.1f %.0f:%.1f | spread %.1f gr %.1f | gate %d %.0f | %s / %s / %s\n", n, r.hp, r.freq[0], r.full[0], r.freq[1], r.full[1], r.freq[2], r.full[2], r.freq[3], r.full[3], r.spread, r.grFull, r.gate, r.gateDb, eqWords (r).c_str(), compWords (r).c_str(), gateWords (r).c_str());
    std::printf ("   zones %.1f %.1f %.1f %.1f\n", r.zones[0], r.zones[1], r.zones[2], r.zones[3]);
}
/* how far off the loudness is after the whole chain at this amount */
static double loudDiff (const std::vector<float>& d, const Result& r, float amount, bool console)
{
    const int block = (int) (0.05 * sr);
    std::vector<char> on; std::vector<float> lv;
    for (size_t i = 0; i + (size_t) block <= d.size(); i += (size_t) block) { double e = 0; for (int k = 0; k < block; ++k) e += d[i + (size_t) k] * d[i + (size_t) k]; lv.push_back ((float) db10 (e / block)); }
    const float loud = percentile (lv, 0.95f); for (auto l : lv) on.push_back (l > loud - 30);
    auto s = r.at (amount); auto x = d;
    runEq (x, s, sr, console); if (s.comp) runComp (x, s, sr, console, on, block, false);
    return loudness (x, sr, on, block) - loudness (d, sr, on, block);
}

int main()
{
    const auto good = voice (12, 2);
    auto r = run (good); show ("good voice", r);
    check (r.heard && r.good(), "a good voice stays as it is");
    check (! r.at (1.0f).eq && ! r.at (1.0f).comp && ! r.at (1.0f).gate, "... at every amount");

    { auto d = good; for (size_t i = 0; i < d.size(); ++i) d[i] += 0.05f * (float) std::sin (2 * PI * 38 * (double) i / sr);
      r = run (d); show ("rumble", r); check (r.hp >= 70 && r.hp <= 100, "rumble: low cut"); check (std::abs (r.full[1]) < 1 && std::abs (r.full[2]) < 1, "... nothing else"); }
    { auto d = good; Settings s; s.freq[1] = 300; s.gain[1] = 11; s.q[1] = 0.6f; runEq (d, s, sr, false);
      r = run (d); show ("mud", r); check (r.full[1] <= -1.5f, "mud goes down"); check (r.at (1).gain[1] >= -4.01f, "... by 4 dB at most"); }
    { auto d = good; Settings s; s.freq[2] = 2400; s.gain[2] = 18; s.q[2] = 6; runEq (d, s, sr, false);
      r = run (d); show ("ringing", r); check (r.ring && std::abs (std::log2 (r.freq[2] / 2400)) < 0.17, "the ringing tone is found where it is"); check (r.full[2] < -2, "... and turned down"); }
    { auto d = good; Settings s; s.freq[3] = 5000; s.gain[3] = -18; runEq (d, s, sr, false);
      r = run (d); show ("dull", r); check (r.full[3] > 1 || r.full[2] > 1, "a dull voice gets air"); }
    { auto d = good; Settings s; s.freq[2] = 4000; s.gain[2] = 13; s.q[2] = 0.6f; runEq (d, s, sr, false);
      r = run (d); show ("harsh", r); check (r.full[2] < -1.0f, "a harsh voice gets softer"); }
    for (bool console : { true, false })
    {
        const auto d = voice (12, 14);
        r = run (d, vocals, console); show ("jumps", r);
        check (r.grFull > 2, "level jumps: the compressor works");
        auto s = r.at (1.0f); auto x = d; std::vector<char> on (d.size() / 2400, 1);
        const float gr = runComp (x, s, sr, console, on, 2400, false);
        check (gr <= maxGrDb + 0.3f, "... 4 dB on average at most");
        for (float a : { 0.1f, 0.37f, 0.5f, 0.85f, 1.0f }) { const double e = loudDiff (d, r, a, console); std::printf ("  amount %.2f: %.2f dB\n", a, e); check (std::abs (e) < 0.5, "as loud as before"); }
    }
    { r = run (voice (12, 2, -58)); show ("hiss in the pauses", r); check (r.gate && r.gateDb > -58 && r.gateDb < -25, "noise in the pauses: gate");
      r = run (voice (12, 2, -58), vocals, true, false); check (! r.gate, "no gate where there is none"); }
    { std::vector<float> d (12 * 48000); for (size_t i = 0; i < d.size(); ++i) { const double t = (double) i / sr; d[i] = 0; for (int h = 1; h < 30; ++h) d[i] += (float) (0.2 / h * std::sin (2 * PI * 220 * h * t)); }
      r = run (d, guitar); show ("held note", r); check (! r.ring, "a held note is not a ringing tone"); }
    { std::vector<float> d (12 * 48000, 0.0f); r = run (d); check (! r.heard, "silence: nothing heard"); check (! r.at (0.5f).eq && ! r.at (0.5f).comp, "... nothing set"); }
    for (int k = 0; k < numKinds; ++k) { r = run (good, k); show (kindName (k), r); for (int a = 0; a <= 10; ++a) { auto s = r.at ((float) a / 10); bool fine = std::isfinite (s.thr) && std::isfinite (s.out); for (float g : s.gain) fine = fine && std::abs (g) <= 4.001f; if (! fine) check (false, "limits"); } }

    {   /* the ear: waits for sound, leaves out long silence, stops after 8 seconds */
        ChannelListen l; l.start (sr, false);
        std::vector<float> z (512, 0.0f), s (512); for (int i = 0; i < 512; ++i) s[(size_t) i] = 0.3f * (float) std::sin (2 * PI * 440 * i / sr);
        for (int i = 0; i < 1000; ++i) l.push (z.data(), z.data(), 512, sr);
        check (l.heard.load() == 0.0f && ! l.done, "waits for the first sound");
        int blocks = 0; while (! l.done && blocks < 3000) { l.push (s.data(), s.data(), 512, sr); ++blocks; if (blocks == 300) for (int i = 0; i < 1000; ++i) l.push (z.data(), z.data(), 512, sr); }
        std::vector<float> a, b; l.take (a, b);
        std::printf ("%d blocks, %.1f s kept\n", blocks, (double) a.size() / sr);
        check (l.done && ! l.active && std::abs (blocks * 512 / sr - 8.0) < 0.3 && a.size() < 11 * 48000 && a.size() == b.size(), "eight seconds of sound, the silence left out");
    }
    std::printf ("%d failures\n", fails);
    return fails != 0;
}
