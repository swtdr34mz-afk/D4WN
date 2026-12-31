/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* STIMMBRUCH's engine (its own, longer test lives in its repository): untouched voices stay untouched, flat ones land on the note, the harmony is in the key, nothing breaks. */
#include "../third_party/stimmbruch/Tuner.h"
#include <cstdio>
#include <memory>
static int bad = 0;
static void ok (bool c, const char* what, double v = 0) { std::printf ("%s %s (%.2f)\n", c ? "ok  " : "FAIL", what, v); if (! c) ++bad; }
static double hz (double m) { return 440.0 * std::pow (2.0, (m - 69.0) / 12.0); }
static std::vector<float> sing (double sr, double sec, double midi, double vib = 0, double s = 0)
{
    std::vector<float> x ((size_t) (sr * sec)); double ph = 0; unsigned rng = 1;
    for (size_t i = 0; i < x.size(); ++i)
    {
        const double t = (double) i / sr, f = hz (midi + vib * std::sin (6.2831853 * 5.5 * t)); ph += f / sr;
        double v = 0; for (int k = 1; k * f < 5000; ++k) v += std::sin (6.2831853 * k * ph) / k * std::exp (-std::pow ((k * f - 700) / 1100, 2));
        rng = rng * 1664525u + 1013904223u;
        x[i] = (float) (0.4 * v + s * ((double) (rng >> 8) / 8388608.0 - 1.0));
    }
    return x;
}
/* how strong one frequency is in the second half */
static double power (const std::vector<float>& x, double f, double sr)
{
    double a = 0, b = 0; const size_t from = x.size() / 2, n = x.size() - from;
    for (size_t i = from; i < x.size(); ++i) { const double w = 0.5 - 0.5 * std::cos (6.2831853 * (double) (i - from) / (double) n), p = 6.2831853 * f * (double) i / sr; a += w * x[i] * std::cos (p); b += w * x[i] * std::sin (p); }
    return 20 * std::log10 (std::sqrt (a * a + b * b) / (double) n * 4 + 1e-9);
}
static std::vector<float> run (voice::Engine& e, std::vector<float> x, int block, std::vector<float>* right = nullptr)
{
    const size_t n = x.size(); x.resize (n + (size_t) e.latencySamples() + (size_t) block, 0.0f);
    auto r = x;
    for (size_t i = 0; i + (size_t) block <= x.size(); i += (size_t) block) e.process (&x[i], &r[i], block);
    x.erase (x.begin(), x.begin() + e.latencySamples()); r.erase (r.begin(), r.begin() + e.latencySamples()); x.resize (n); r.resize (n);
    if (right != nullptr) *right = r;
    return x;
}
int main()
{
    auto ep = std::make_unique<voice::Engine>(); auto& e = *ep;
    for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        e.prepare (sr, false); e.set = {}; e.set.amount = 0; e.set.retune = 1;
        auto x = sing (sr, 1.0, 57.3, 0.4, 0.01), y = run (e, x, 97);
        double d = 0, p = 0; for (size_t i = 2000; i + 2000 < x.size(); ++i) { d += std::pow (x[i] - y[i], 2); p += x[i] * x[i]; }
        ok (10 * std::log10 (d / p + 1e-30) < -80, "AMOUNT 0: the voice as it was", 10 * std::log10 (d / p + 1e-30));
        e.prepare (sr, false); e.set.amount = 1;
        y = run (e, sing (sr, 2.0, 56.6), 512);
        ok (power (y, hz (57), sr) > power (y, hz (56.6), sr) + 25, "40 cents flat, HARD: on the note", power (y, hz (57), sr) - power (y, hz (56.6), sr));
    }
    const double sr = 48000;
    for (double m : { 41.0, 48.0, 60.0, 72.0, 81.0 })
    {
        e.prepare (sr, false); e.set = {}; e.set.retune = 1; e.set.key = ((int) m) % 12; e.set.scale = voice::MAJOR; e.set.harmony = 1; e.set.human = 0; e.set.lead = 0; e.set.steps[0] = 2;
        auto y = run (e, sing (sr, 2.0, m + 0.3), 256);
        const double third = power (y, hz (m + 4), sr), root = power (y, hz (m), sr), minor = power (y, hz (m + 3), sr);
        ok (third > root + 20 && third > minor + 20, "a third above the root is a major third", third - std::max (root, minor));
    }
    {   /* on the chord: over A minor the third above C is E, over F it is F */
        e.prepare (sr, false); e.set = {}; e.set.retune = 1; e.set.key = 0; e.set.scale = voice::MAJOR; e.set.harmony = 1; e.set.human = 0; e.set.lead = 0; e.set.steps[0] = 3; e.set.useChord = true; e.set.chord[9] = e.set.chord[0] = e.set.chord[4] = true;
        auto y = run (e, sing (sr, 2.0, 60), 256);
        ok (power (y, hz (64), sr) > power (y, hz (65), sr) + 20, "FOLLOW CHORDS: E over A minor, not F", power (y, hz (64), sr) - power (y, hz (65), sr));
    }
    {   /* soft: the vibrato lives, hard: it is gone */
        double w[2];
        for (int h = 0; h < 2; ++h) { e.prepare (sr, false); e.set = {}; e.set.retune = h ? 1.0f : 0.1f; e.set.vibrato = h ? 0.0f : 1.0f; float lo = 999, hi = 0; auto x = sing (sr, 2.0, 60, 0.4); std::vector<float> r = x; for (size_t i = 0; i + 64 <= x.size(); i += 64) { e.process (&x[i], &r[i], 64); if (i > x.size() / 2) { lo = std::min (lo, e.look_.tuned.load()); hi = std::max (hi, e.look_.tuned.load()); } } w[h] = hi - lo; }
        ok (w[0] > 0.6 && w[1] < 0.02, "vibrato stays when soft, not when hard", w[0]);
    }
    {
        std::array<float, 12> h {}; for (int n : { 9, 11, 0, 2, 4, 5, 7 }) h[(size_t) n] = 1; h[9] = 3; h[4] = 2; h[0] = 2;
        ok (voice::keyOf (h) == 21, "A minor is heard as A minor", voice::keyOf (h));
        ok (voice::keyOf ({}) == -1, "nothing sung, no key");
    }
    {   /* BEND: nothing at zero, always the same in the same place, only notes of the key, no clicks, STUDIO and LIVE */
        for (const bool live : { false, true })
        {
            auto bend = [&] (float amt, int block, double from, std::vector<float> x) {
                e.prepare (sr, live); e.set = {}; e.set.live = live; e.set.retune = 1; e.set.key = 0; e.set.scale = voice::MAJOR; e.set.bend = amt; e.set.bpm = 120;
                const size_t n = x.size(); x.resize (n + (size_t) e.latencySamples() + (size_t) block, 0.0f); auto r = x;
                for (size_t i = 0; i + (size_t) block <= x.size(); i += (size_t) block) { e.set.beat = from + (double) i / sr * 2.0; e.process (&x[i], &r[i], block); }
                x.erase (x.begin(), x.begin() + e.latencySamples()); x.resize (n); return x; };
            const auto in = sing (sr, 6, 60.3);
            const auto none = bend (0, 256, 0, in), full = bend (1, 256, 0, in), other = bend (1, 64, 0, in);
            double d = 0, diff = 0, lift = 0, a = 0, b = 0; for (size_t i = 0; i < in.size(); ++i) { d = std::max (d, (double) std::abs (full[i] - other[i])); diff += std::abs (full[i] - none[i]); lift += std::abs (none[i]); if (i > 24000) { a += none[i] * none[i]; b += full[i] * full[i]; } }
            ok (d < 0.03, live ? "BEND, LIVE: the block size changes nothing" : "BEND, STUDIO: the block size changes nothing", d);
            ok (diff > 0.3 * lift, "BEND does something", diff / lift);
            ok (std::abs (10 * std::log10 (b / a)) < 2.5, "BEND is as loud as the voice", 10 * std::log10 (b / a));
            int leaps = 0, wrong = 0; const uint32_t at = e.dotAt.load();
            for (uint32_t q = 200; q < 5900; ++q) { const float n = e.dots[(at - q) % voice::Engine::numDots].note.load(); if (n <= 0) continue; static const bool key[12] = { 1, 0, 1, 0, 1, 1, 0, 1, 0, 1, 0, 1 }; leaps += std::abs (n - 60) > 0.5f; wrong += ! key[((int) std::lround (n)) % 12]; }
            ok (leaps > 200, "BEND leaps", leaps); ok (wrong == 0, "and stays in the key", wrong);
            /* the same bar again from another start: the same things happen */
            int same = 0; for (int i = 0; i < 64; ++i) { const auto x1 = voice::Bend::at (i * 0.25 + 0.01, 0.8f), x2 = voice::Bend::at (i * 0.25 + 0.2, 0.8f); same += x1.kind == x2.kind && x1.from == x2.from; }
            ok (same == 64, "BEND: one place, one thing", same);
            /* the song jumps about (a loop), and stops: no click. What is steep is held against the same song without jumps */
            auto steepest = [&] (double loop) {
                e.prepare (sr, live); e.set.bend = 0.9f; auto x = sing (sr, 12, 50); float last = 0, step = 0;
                for (size_t i = 0; i + 128 <= x.size(); i += 128) { const double bt = std::fmod ((double) i / sr * 2.0, loop); e.set.beat = loop < 100 && i > x.size() * 3 / 4 ? -1 : bt; e.process (&x[i], nullptr, 128); for (size_t k = i; k < i + 128; ++k) { step = std::max (step, std::abs (x[k] - last)); last = x[k]; } }
                return step; };
            const float calm = steepest (1000); float most = 0; for (double l : { 0.37, 1.37, 2.11, 3.3, 5.19 }) most = std::max (most, steepest (l));
            ok (most < 1.35f * calm, "BEND: no click when the song jumps", most / calm);
        }
    }
    {   /* noise, silence, jumps, broken numbers, everything on: finite, not loud, and quiet again */
        e.prepare (sr, false); e.set = {}; e.set.retune = 1; e.set.harmony = 1; for (int i = 0; i < 4; ++i) e.set.steps[i] = i * 3 - 7;
        unsigned rng = 7; float pk = 0; bool fin = true; double q = 0;
        for (int b = 0; b < 3000; ++b)
        {
            float l[128], r[128];
            for (int i = 0; i < 128; ++i) { rng = rng * 1664525u + 1013904223u; const float n = (float) ((double) (rng >> 8) / 8388608.0 - 1.0); const int part = b / 300; l[i] = part > 7 ? 0.0f : part % 3 == 0 ? 0.5f * n : part % 3 == 1 ? 0.0f : 0.5f * (float) std::sin (0.02 * (1 + b % 7) * (b * 128 + i)); r[i] = l[i] * 0.5f; }
            if (b == 400) l[3] = NAN;
            if (b == 401) r[5] = INFINITY;
            if (b % 97 == 0) { e.set.steps[b % 4] = b % 5 ? (b / 97) % 15 - 7 : voice::OFF; e.set.bend = (float) (b % 5) * 0.25f; e.set.beat = b % 7 ? b * 0.01 : -1; e.set.throat = (float) (b % 13) - 6; e.set.key = b % 12; e.set.scale = b % 3; }
            e.process (l, r, 128);
            for (int i = 0; i < 128; ++i) { fin = fin && std::isfinite (l[i]) && std::isfinite (r[i]); if (b != 401 && b != 402 && b < 380) pk = std::max (pk, std::abs (l[i])); if (b > 2900) q += std::abs (l[i]); }
        }
        ok (fin, "always a number"); ok (pk < 8, "never runs away", pk); ok (q < 1e-3, "silence after it", q);
    }
    std::printf (bad ? "%d FAILED\n" : "all good\n", bad);
    return bad ? 1 : 0;
}
