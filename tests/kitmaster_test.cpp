/* SPDX-License-Identifier: GPL-3.0-or-later
 * K1T's MASTER: neutral is bit for bit the kit, FILTER closes and opens, COMP holds hits together and is not just louder,
 * PUNCH lets the hit through, nothing ever breaks. With an argument: prints what each setting does (and writes raw floats). */
#include "../src/KitMaster.h"
#include <cstdio>
#include <cstring>
#include <limits>
#include <random>
#include <string>
#include <vector>

static int fails = 0;
static void ok (bool good, const char* what) { if (! good) { ++fails; std::printf ("FAILED: %s\n", what); } }
using V = std::vector<float>;
struct St { V l, r; };
static const double SR = 48000;

/* two bars at 124: kick on the quarters, clap on 2 and 4, hats, a loud tom at the end */
static St loop()
{
    const int n = (int) (SR * 60 / 124 * 8); St s { V ((size_t) n, 0.0f), V ((size_t) n, 0.0f) };
    std::mt19937 g (5); std::uniform_real_distribution<float> u (-1, 1);
    auto hit = [&] (double beat, double len, float pan, auto f) { const int at = (int) (beat * SR * 60 / 124), m = (int) (len * SR); for (int i = 0; i < m && at + i < n; ++i) { const float y = f (i / SR); s.l[(size_t) (at + i)] += y * (1 - pan); s.r[(size_t) (at + i)] += y * (1 + pan); } };
    for (int b = 0; b < 8; ++b)
    {
        hit (b, 0.5, 0, [] (double t) { return (float) (0.75 * std::exp (-t * 9) * std::sin (6.28318 * (48 * t + 5.0 * (1 - std::exp (-t * 38))))); });
        if (b % 2) { float z = 0; hit (b, 0.25, 0.1f, [&, z] (double t) mutable { const float x = u (g); z += 0.35f * (x - z); return (float) (0.5 * std::exp (-t * 20) * (x - z)); }); }
        for (int h = 0; h < 4; ++h) { float z = 0; hit (b + h * 0.25, 0.08, -0.2f, [&, z, h] (double t) mutable { const float x = u (g); z += 0.7f * (x - z); return (float) ((h == 2 ? 0.28 : 0.13) * std::exp (-t * (h == 2 ? 30 : 70)) * (x - z)); }); }
    }
    hit (7.5, 0.4, 0.3f, [] (double t) { return (float) (0.6 * std::exp (-t * 8) * std::sin (6.28318 * 110 * t)); });
    return s;
}
static St play (const St& in, float fil, float res, float comp, float punch, float mix, bool on = true, int block = 256)
{
    kit::Master m; m.prepare (SR); St o = in; const float k[] = { fil, res, comp, punch, mix };
    for (size_t i = 0; i < o.l.size(); i += (size_t) block) m.process (o.l.data() + i, o.r.data() + i, (int) std::min ((size_t) block, o.l.size() - i), k, on);
    return o;
}
static double rms (const V& v) { double a = 0; for (float x : v) a += x * x; return 10 * std::log10 (a / (double) v.size() + 1e-20); }
static double peak (const V& v) { double a = 0; for (float x : v) a = std::max (a, (double) std::abs (x)); return 20 * std::log10 (a + 1e-20); }
/* how much louder the loud 10 ms are than the middling ones */
static double range (const V& v) { std::vector<double> e; for (size_t i = 0; i + 480 <= v.size(); i += 480) { double a = 0; for (size_t k = 0; k < 480; ++k) a += v[i + k] * v[i + k]; e.push_back (10 * std::log10 (a / 480 + 1e-9)); } std::sort (e.begin(), e.end()); return e[e.size() * 95 / 100] - e[e.size() * 30 / 100]; }
/* the kicks: their first 12 ms against what follows */
static double snap (const St& s) { double a = 0, b = 0; for (int k = 0; k < 8; k += 2) { const size_t at = (size_t) (k * SR * 60 / 124); for (size_t i = 0; i < 576; ++i) a += s.l[at + i] * s.l[at + i]; for (size_t i = 2880; i < 4800; ++i) b += s.l[at + i] * s.l[at + i]; } return 10 * std::log10 (a / 576 / (b / 1920)); }
static double tone (double hz, float fil, float res) { St s { V (48000), V (48000) }; for (int i = 0; i < 48000; ++i) s.l[(size_t) i] = s.r[(size_t) i] = (float) (0.1 * std::sin (6.283185307 * hz * i / SR)); auto o = play (s, fil, res, 0, 0.5f, 1); return rms (V (o.l.begin() + 24000, o.l.end())) - rms (V (s.l.begin() + 24000, s.l.end())); }

int main (int argc, char** argv)
{
    const St dry = loop();
    auto same = [] (const St& a, const St& b) { return std::memcmp (a.l.data(), b.l.data(), a.l.size() * 4) == 0 && std::memcmp (a.r.data(), b.r.data(), a.r.size() * 4) == 0; };
    ok (same (play (dry, 0.5f, 0.2f, 0, 0.5f, 1), dry), "neutral changes the sound");
    ok (same (play (dry, 0.505f, 1, 0, 0, 0.3f), dry), "the middle of FILTER is not off");
    ok (same (play (dry, 0.1f, 0.8f, 1, 0.5f, 1, false), dry), "switched off it still works");
    /* FILTER */
    ok (tone (60, 0.25f, 0.2f) > -2 && tone (8000, 0.25f, 0.2f) < -36, "low-pass");
    ok (tone (60, 0.75f, 0.2f) < -36 && tone (8000, 0.75f, 0.2f) > -2, "high-pass");
    ok (tone (1000, 0.5f - 0.02f, 0.2f) > -0.8 && tone (1000, 0.5f + 0.02f, 0.2f) > -0.8, "just beside the middle it is open");
    /* COMP: denser, and mostly not louder by peak; the block size does not matter */
    const auto half = play (dry, 0.5f, 0.2f, 0.5f, 0.5f, 1), full = play (dry, 0.5f, 0.2f, 1, 0.5f, 1);
    ok (range (half.l) < range (dry.l) - 1.5 && range (full.l) < range (half.l) - 1.5, "COMP does not hold it together");
    ok (peak (full.l) < 0.05 && peak (full.r) < 0.05, "COMP goes over the top");
    ok (rms (half.l) > rms (dry.l) - 1.0 && rms (full.l) < rms (dry.l) + 7, "COMP is out of level");
    const auto sharp = play (dry, 0.5f, 0.2f, 0.7f, 1, 1), flat = play (dry, 0.5f, 0.2f, 0.7f, 0, 1);
    ok (snap (sharp) > snap (flat) + 3, "PUNCH makes no difference");
    { const auto a = play (dry, 0.3f, 0.5f, 0.7f, 0.5f, 0.6f, true, 64), b = play (dry, 0.3f, 0.5f, 0.7f, 0.5f, 0.6f, true, 1024); double d = 0; for (size_t i = 0; i < a.l.size(); ++i) d = std::max (d, (double) std::abs (a.l[i] - b.l[i])); ok (d < 1e-5, "the block size is heard"); }
    /* a sweep from end to end with everything on: finite, no clicks (a quiet tone through it has no jumps) */
    {
        kit::Master m; m.prepare (SR); double jump = 0, last = 0; bool fine = true;
        for (int b = 0; b < 800; ++b)
        {
            float l[128], r[128]; for (int i = 0; i < 128; ++i) l[i] = r[i] = (float) (0.2 * std::sin (6.283185307 * 220 * (b * 128 + i) / SR));
            const float p = (float) b / 800, k[] = { std::abs (std::fmod (p * 4, 2.0f) - 1), 0.9f, b % 200 < 100 ? 0.0f : 0.8f, 0.5f, 1 };
            m.process (l, r, 128, k, b % 300 < 250);
            for (float x : l) { fine = fine && std::isfinite (x) && std::abs (x) < 3; jump = std::max (jump, std::abs (x - last)); last = x; }
        }
        ok (fine, "a sweep breaks it"); ok (jump < 0.06, "a sweep clicks"); if (argc > 1) std::printf ("sweep: biggest step %.4f (the tone alone 0.0058)\n", jump);
    }
    /* something broken comes in: it is over when it is over */
    { kit::Master m; m.prepare (SR); const float k[] = { 0.2f, 0.9f, 1, 0.5f, 1 }; float l[64], r[64]; for (auto& x : l) x = std::numeric_limits<float>::quiet_NaN(); for (auto& x : r) x = 1e30f; m.process (l, r, 64, k, true);
      for (int b = 0; b < 2000; ++b) { for (int i = 0; i < 64; ++i) l[i] = r[i] = 0.1f; m.process (l, r, 64, k, true); } ok (std::isfinite (l[63]) && std::isfinite (r[63]) && std::abs (l[63]) < 1, "a broken sample stays in it"); }
    if (argc > 1)
    {
        auto row = [&] (const std::string& n, const St& s) { std::printf ("%-22s peak %6.1f  rms %6.1f  range %5.1f  snap %5.1f\n", n.c_str(), std::max (peak (s.l), peak (s.r)), rms (s.l), range (s.l), snap (s)); if (auto* f = std::fopen ((std::string (argv[1]) + "/" + n + ".f32").c_str(), "wb")) { for (size_t i = 0; i < s.l.size(); ++i) { std::fwrite (&s.l[i], 4, 1, f); std::fwrite (&s.r[i], 4, 1, f); } std::fclose (f); } };
        row ("dry", dry); for (float c : { 0.1f, 0.25f, 0.5f, 0.75f, 1.0f }) row ("comp" + std::to_string ((int) (c * 100)), play (dry, 0.5f, 0.2f, c, 0.5f, 1));
        row ("comp75-punch0", play (dry, 0.5f, 0.2f, 0.75f, 0, 1)); row ("comp75-punch100", play (dry, 0.5f, 0.2f, 0.75f, 1, 1));
        for (float r : { 0.0f, 0.2f, 0.6f, 1.0f }) { double m = -99, at = 0; for (double h = 100; h < 4000; h *= 1.06) { const double t = tone (h, 0.25f, r); if (t > m) { m = t; at = h; } } std::printf ("reso %.1f: top %.1f dB at %.0f Hz, 60 Hz %.1f dB\n", r, m, at, tone (60, 0.25f, r)); }
    }
    std::printf ("kitmaster: %s\n", fails == 0 ? "ok" : "FAILED");
    return fails != 0;
}
