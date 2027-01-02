/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Dawn's ears: made-up music in, is there music, how fast, where is the beat */
#include "../src/Ears.h"
#include <cstdio>
#include <functional>
#include <memory>
#include <vector>
static int fails = 0;
static void ok (bool good, const char* what, double a = 0, double b = 0) { std::printf ("%s %s (%.2f, %.3f)\n", good ? "ok  " : "FAIL", what, a, b); if (! good) ++fails; }

struct Room
{
    std::unique_ptr<ears::In> in = std::make_unique<ears::In>(); ears::Ears e; double rate = 48000, t = 0, song = 120; uint32_t rng = 1;
    float noise() { rng = rng * 1664525u + 1013904223u; return (float) (int32_t) rng / 2147483648.0f; }
    /* `f (time)` is the sound; looked at 24 times a second, as she is */
    void play (double seconds, const std::function<float (double)>& f, const std::function<void()>& seenNow = {})
    {
        const int block = 441; std::vector<float> b ((size_t) block); double look = t;
        for (const double end = t + seconds; t < end;)
        {
            for (auto& x : b) { x = f (t); t += 1.0 / rate; }
            in->feed (b.data(), b.data(), block, rate);
            if (t >= look) { look += 1.0 / 24.0; e.update (*in, song); if (seenNow) seenNow(); }
        }
    }
};
static float kick (double since) { return since < 0 || since > 0.25 ? 0.0f : (float) (0.7 * std::exp (-since * 18.0) * std::sin (6.2831853 * (50.0 * since + 8.0 * (1 - std::exp (-since * 30.0))))); }

int main()
{
    auto four = [] (Room& r, double bpm) { return [&r, bpm] (double t) { const double b = t * bpm / 60.0, i = std::floor (b), q = std::fmod (b * 2.0 + 1.0, 2.0) * 30.0 / bpm; const bool sn = ((int) i & 1) != 0; const double s = (b - i) * 60.0 / bpm;
        return kick (s) + (sn && s < 0.12 ? 0.25f * r.noise() * (float) std::exp (-s * 30.0) : 0.0f) + (q < 0.04 ? 0.1f * r.noise() * (float) std::exp (-q * 90.0) : 0.0f); }; };
    /* a drum machine runs by itself: at the song's tempo, and at its own */
    for (double bpm : { 84.0, 100.0, 120.0, 128.0, 140.0, 172.0 })
        for (double song : { bpm, 120.0 })
            for (double rate : { 44100.0, 48000.0, 96000.0 })
            {
                Room r; r.rate = rate; r.song = song; r.play (0.5, [] (double) { return 0.0f; }); ok (! r.e.music(), "silence");
                double began = 0; r.play (8.0, four (r, bpm), [&] { if (began == 0 && r.e.music()) began = r.t; });
                ok (r.e.music() && began < 2.8, "she hears it", bpm, began);
                double worst = 0, last = r.e.beat(); bool fwd = true; r.play (4.0, four (r, bpm), [&] { double d = r.e.beat() - r.t * r.e.bpm() / 60.0; d = r.e.bpm() > bpm * 1.5 || r.e.bpm() < bpm * 0.75 ? 0 : d - std::floor (d + 0.5); worst = std::max (worst, std::abs (d)); fwd = fwd && r.e.beat() >= last; last = r.e.beat(); });
                const double ratio = r.e.bpm() / bpm; ok (std::abs (ratio - 1) < 0.012 || (song != bpm && (std::abs (ratio - 2) < 0.02 || std::abs (ratio - 0.5) < 0.006)), "the tempo", song, r.e.bpm());
                ok (worst < 0.12, "on the beat, all the time", bpm, worst); ok (fwd, "never backwards"); ok (r.e.energy() >= 1, "a beat", r.e.energy());
                r.play (3.0, [] (double) { return 0.0f; }); ok (! r.e.music(), "it stops: she stops");
            }
    { Room r; r.song = 100; r.play (4, four (r, 100)); r.play (1.2, [] (double) { return 0.0f; }); ok (r.e.music(), "a break of two beats is no end"); }
    { Room r; r.play (1, [] (double) { return 0.0f; }); const double at = r.t; r.play (0.8, [&] (double t) { return 0.2f * (float) (std::exp (-(t - at) * 5) * std::sin (t * 2000)); }); r.play (3, [] (double) { return 0.0f; }); ok (! r.e.music(), "one key is not music yet"); }
    { Room r; bool any = false; r.play (20, [&] (double) { return 0.002f * r.noise(); }, [&] { any = any || r.e.music(); }); ok (! any, "the hiss of an input is no music"); }
    { Room r; r.song = 90; r.play (6, [] (double t) { return 0.08f * (float) (std::sin (t * 1382) + std::sin (t * 1741)); }); ok (r.e.music() && r.e.energy() == 0 && std::abs (r.e.bpm() - 90) < 0.01, "a pad that stands: quiet moves, in the song's tempo", r.e.energy(), r.e.bpm()); }
    { Room r; r.play (4, four (r, 120)); r.play (30, [] (double) { return 0.0f; }); r.song = 140; r.play (6, four (r, 140)); ok (std::abs (r.e.bpm() - 140) < 0.1, "another tempo after a pause", r.e.bpm()); }
    { Room r; for (int i = 0; i < 200; ++i) { std::vector<float> b (512, NAN); r.in->feed (b.data(), b.data(), 512, 48000); } r.play (5, four (r, 120)); ok (r.e.music() && std::isfinite (r.e.beat()), "broken numbers do not deafen her"); }
    { Room r; auto f = four (r, 120); r.in->count = 0xfffffe00u; r.play (12, f); ok (r.e.music() && std::abs (r.e.bpm() - 120) < 0.1, "days later, the counter goes round"); }
    std::printf (fails == 0 ? "ears: ok\n" : "ears: FAILED\n"); return fails != 0;
}
