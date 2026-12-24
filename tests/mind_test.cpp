// LISTEN AND MASTER: knows what it hears, and a master never costs the bass or the punch. The case it was built for: a beat whose kick had no bass left.
#include "../src/MasterMind.h"
#include <cstdio>
#include <functional>
#include <random>
static int fails = 0;
static void check (bool ok, const std::string& what) { if (! ok) { std::printf ("FAIL: %s\n", what.c_str()); ++fails; } }
static const double fs = 48000, tau = 6.283185307179586;
using Buf = std::vector<float>;
struct Clip { Buf l, r; Clip() : l ((size_t) (fs * 15)), r (l.size()) {} };

static void hit (Clip& c, double at, double len, double gain, double pan, const std::function<double (double)>& f)
{
    const size_t a = (size_t) (at * fs), n = (size_t) (len * fs);
    for (size_t i = 0; i < n && a + i < c.l.size(); ++i) { const double v = gain * f ((double) i / fs); c.l[a + i] += (float) (v * (1 - pan)); c.r[a + i] += (float) (v * (1 + pan)); }
}
static std::mt19937 rng (11);
static double noise() { static std::normal_distribution<double> d (0, 0.4); return d (rng); }
static void drums (Clip& c, double g)
{
    for (int k = 0; k * 0.5 < 15; ++k)
    {
        hit (c, k * 0.5, 0.35, 0.8 * g, 0, [] (double t) { return std::sin (tau * (50 * t + 6 * (1 - std::exp (-t * 40)))) * std::exp (-t * 9); });
        double last = 0;
        hit (c, k * 0.5 + 0.25, 0.08, 0.25 * g, 0.2, [&last] (double t) { const double n = noise(), h = n - last; last = n; return h * std::exp (-t * 60); });
        if (k & 1) hit (c, k * 0.5, 0.2, 0.4 * g, 0, [] (double t) { return (0.5 * std::sin (tau * 190 * t) + noise()) * std::exp (-t * 22); });
    }
}
static double saw (double f, double t, int top) { double v = 0; for (int h = 1; h <= top; ++h) v += std::sin (tau * f * h * t) / h; return v; }
static double shape (double t, double len) { return std::min (1.0, t / 0.01) * std::min (1.0, std::max (0.0, (len - t) / 0.03)); }
static void bass (Clip& c, double g) { static const double f[] = { 41.2, 41.2, 49, 55, 41.2, 61.7, 55, 49 }; for (int k = 0; k * 0.5 < 15; ++k) hit (c, k * 0.5, 0.45, 0.35 * g, 0, [k] (double t) { return saw (f[k % 8], t, 8) * shape (t, 0.45); }); }
static void chords (Clip& c, double g)
{
    static const double f[3][3] = { { 220, 261.6, 329.6 }, { 174.6, 220, 261.6 }, { 196, 246.9, 293.7 } };
    for (int k = 0; k * 2 < 15; ++k) for (int n = 0; n < 3; ++n) hit (c, k * 2, 1.95, 0.12 * g, (n - 1) * 0.5, [k, n] (double t) { return saw (f[k % 3][n], t, 14) * std::min (1.0, t / 0.2) * shape (t, 1.95); });
}
static void lead (Clip& c, double g) { static const double f[] = { 523.3, 587.3, 659.3, 784, 659.3, 587.3, 880, 784 }; for (int k = 0; k * 0.4 < 15; ++k) hit (c, k * 0.4, 0.38, 0.22 * g, 0, [k] (double t) { return saw (f[k % 8], t, 9) * shape (t, 0.38); }); }

int main()
{
    struct Case { const char* name; int is; void (*make) (Clip&); };
    static const Case cases[] = {
        { "drums", mind::drums, [] (Clip& c) { drums (c, 0.8); } },
        { "bass", mind::bass, [] (Clip& c) { bass (c, 1); } },
        { "lead", mind::solo, [] (Clip& c) { lead (c, 1); } },
        { "chords", mind::chords, [] (Clip& c) { chords (c, 1); } },
        { "song", mind::song, [] (Clip& c) { drums (c, 0.6); bass (c, 0.5); chords (c, 0.7); lead (c, 0.3); } } };
    for (auto& k : cases)
        for (double target : { -14.0, -8.0 })
        {
            Clip c; k.make (c);
            auto p = mind::think (c.l, c.r, fs, {}, 4, target);
            std::printf ("%-7s %5.0f  heard %-22s %6.1f > %6.1f LUFS  bass %+.1f  punch %.1f > %.1f  hand %.1f\n", k.name, target, mind::materialName (p.material), p.before, p.after, p.bassChange, p.punchBefore, p.punchAfter, p.hand);
            const std::string n = k.name;
            check (p.ok && p.material == k.is, n + ": knows what it is");
            if (k.is == mind::drums || k.is == mind::bass || k.is == mind::song) check (p.bassChange > -1.5, n + ": the bass is still there");
            if (k.is == mind::drums) check (p.punchBefore - p.punchAfter < (target < -12 ? 1.5 : 4.0), n + ": the punch is still there");
            check (p.after < std::max (target, p.before) + 0.5, n + ": not louder than asked for");
        }
    /* what the song knows counts more than the ear, silence is no reason to master, and it can be called off */
    { Clip c; lead (c, 1); mind::Hint h; h.voice = true; h.count = 1; check (mind::think (c.l, c.r, fs, h, 4, -14).material == mind::voice, "a vocal track is a voice"); }
    { Clip c; check (! mind::think (c.l, c.r, fs, {}, 4, -14).ok, "silence: nothing to master"); }
    { Clip c; drums (c, 1); std::atomic<bool> stop { true }; check (! mind::think (c.l, c.r, fs, {}, 4, -14, -3.2f, -1, &stop).ok, "called off"); }
    std::printf (fails == 0 ? "mind: all good\n" : "mind: %d failed\n", fails);
    return fails != 0;
}
