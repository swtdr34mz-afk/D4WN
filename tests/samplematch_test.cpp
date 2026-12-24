/* D1GG3R: kicks belong to kicks, hats to hats - whatever the level, the silence in front or the sample rate */
#include "../src/SampleMatch.h"
#include <cstdio>
#include <random>
using namespace samplematch;
static int bad = 0;
static void expect (bool ok, const char* what) { if (! ok) { std::printf ("FAILED: %s\n", what); ++bad; } }
static std::vector<float> make (int kind, double v, double sr, float gain = 0.8f, double silence = 0.0, unsigned seed = 1)
{
    std::mt19937 rng (seed); std::uniform_real_distribution<float> r (-1, 1);
    std::vector<float> x ((size_t) (sr * silence), 0.0f);
    const double secs = kind == 0 ? 0.5 : kind == 1 ? 0.3 : kind == 2 ? 0.12 : 2.0;
    double ph = 0, hp = 0, prev = 0;
    for (int i = 0; i < (int) (sr * secs); ++i)
    {
        const double t = i / sr; const float n = r (rng); double y = 0;
        if (kind == 0) { ph += 6.2831853 * (48 * v + 150 * std::exp (-t * 35)) / sr; y = std::sin (ph) * std::exp (-t * 9 / v); }
        if (kind == 1) { ph += 6.2831853 * 190 * v / sr; y = 0.5 * std::sin (ph) * std::exp (-t * 22) + 0.6 * n * std::exp (-t * 16 / v); }
        if (kind == 2) { hp = 0.35 * (hp + n - prev); prev = n; y = hp * std::exp (-t * 45 / v); }
        if (kind == 3) { ph += 6.2831853 * 220 * v / sr; for (int h = 1; h < 8; ++h) y += std::sin (ph * h) / h; y *= 0.4 * std::min (1.0, t * 4); }
        x.push_back ((float) y * gain);
    }
    return x;
}
int main()
{
    auto print = [] (const std::vector<float>& x, double sr) { Print p; expect (listen (x.data(), (int) x.size(), sr, p), "heard"); return p; };
    /* the nearest neighbour of every sound is one of its own kind */
    std::vector<std::pair<int, Print>> all;
    for (int k = 0; k < 4; ++k) for (int i = 0; i < 5; ++i) all.push_back ({ k, print (make (k, 0.88 + 0.06 * i, i % 2 ? 48000 : 44100, 0.8f, 0, (unsigned) (k * 10 + i)), i % 2 ? 48000 : 44100) });
    for (size_t a = 0; a < all.size(); ++a)
    {
        float worstOwn = 0, bestOther = 9;
        for (size_t b = 0; b < all.size(); ++b)
        {
            const float d = distance (all[a].second, all[b].second);
            expect (std::abs (d - distance (all[b].second, all[a].second)) < 1e-6f, "the same both ways");
            if (all[a].first == all[b].first) worstOwn = std::max (worstOwn, d); else bestOther = std::min (bestOther, d);
        }
        if (! (worstOwn < bestOther)) { std::printf ("kind %d: own %.3f other %.3f\n", all[a].first, worstOwn, bestOther); expect (false, "its own kind comes first"); }
    }
    const auto kick = print (make (0, 1, 44100), 44100);
    expect (distance (kick, kick) == 0.0f && percent (0) == 100, "the same sample is 100 %");
    expect (distance (kick, print (make (0, 1, 44100, 0.02f), 44100)) < 0.03f, "quiet or loud: no difference");
    expect (distance (kick, print (make (0, 1, 44100, 0.8f, 0.4), 44100)) < 0.03f, "silence in front: no difference");
    expect (distance (kick, print (make (0, 1, 96000), 96000)) < 0.1f, "96 kHz: no difference");
    expect (percent (distance (kick, print (make (2, 1, 44100), 44100))) < 40, "a hat is no kick");
    Print p;
    std::vector<float> zero (5000, 0.0f), nan (5000, NAN);
    expect (! listen (zero.data(), 5000, 44100, p) && ! listen (nan.data(), 5000, 44100, p) && ! listen (nullptr, 0, 44100, p), "silence and rubbish are turned away");
    auto click = std::vector<float> (64, 0.5f); expect (listen (click.data(), 64, 44100, p), "a click is fine");
    std::printf (bad ? "%d failed\n" : "samplematch: ok\n", bad);
    return bad != 0;
}
