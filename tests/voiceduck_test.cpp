// SPDX-License-Identifier: GPL-3.0-or-later
#include "../src/VoiceDuckDsp.h"
#include <cstdio>
#include <random>
#include <vector>

static int fails = 0;
#define CHECK(c, m) do { if (! (c)) { std::printf ("FAIL: %s\n", m); ++fails; } } while (0)

static std::mt19937 rng (5);
static float db (float d) { return std::pow (10.0f, d / 20.0f); }

/* something like speech: a buzz with formant-like overtones, four syllables a second, a breath after every eight */
static std::vector<float> speech (double fs, double seconds, float peakDb)
{
    std::vector<float> v ((size_t) (fs * seconds));
    double ph = 0;
    for (size_t i = 0; i < v.size(); ++i)
    {
        const double t = i / fs, syl = std::fmod (t * 4.0, 1.0); const int n = (int) (t * 4.0);
        ph += 120.0 * (1.0 + 0.1 * std::sin (t * 5.0)) / fs;
        double s = 0; for (int h = 1; h < 20; ++h) s += std::sin (6.283185 * ph * h) / h * (h > 3 && h < 8 ? 2.0 : 1.0);
        const double env = n % 9 == 8 ? 0.0 : std::pow (std::sin (3.14159 * syl), 2.0);
        v[i] = (float) (s * 0.3 * env) * db (peakDb);
    }
    return v;
}
struct DuckGain { float db = 0, g = 1, inc = 0; int left = 0; double fs = 48000; void prepare (double r) { *this = {}; fs = r; } void process (float* const* ch, int c, int n, float d) { duckGain (*this, ch, c, n, d, fs); } };
static void noise (std::vector<float>& v, float rmsDb) { std::normal_distribution<float> d (0.0f, db (rmsDb)); for (auto& x : v) x += d (rng); }

/* how much of the time it says "talking", in blocks as the card brings them */
static double part (VoiceEar& e, const std::vector<float>& v, size_t from = 0, int block = 64)
{
    size_t yes = 0, all = 0;
    for (size_t i = 0; i + (size_t) block <= v.size(); i += (size_t) block) { e.listen (v.data() + i, block); if (i >= from) { ++all; yes += e.talking ? 1 : 0; } }
    return all > 0 ? (double) yes / (double) all : 0.0;
}

int main()
{
    for (double fs : { 44100.0, 48000.0, 96000.0 })
    {
        const size_t s = (size_t) fs;
        /* a microphone set very low (peaks around -30), a quiet room; one set high, with a fan */
        for (auto [peak, room] : { std::pair { -30.0f, -75.0f }, { -20.0f, -60.0f }, { -6.0f, -45.0f } })
        {
            VoiceEar e; e.prepare (fs);
            std::vector<float> quiet (2 * s, 0.0f); noise (quiet, room);
            CHECK (part (e, quiet) == 0.0, "the room alone is nobody");
            auto v = speech (fs, 12.0, peak); noise (v, room);
            const double p = part (e, v, s / 4);
            if (p < 0.99) std::printf ("  %.0f Hz, voice %.0f, room %.0f: %.3f\n", fs, peak, room, p);
            CHECK (p >= 0.99, "it stays down through a whole talk, breaths included");
            std::vector<float> after (3 * s, 0.0f); noise (after, room);
            CHECK (part (e, after, s) == 0.0, "it lets go within a second");
        }
        /* it is quick: a voice is known after 60 ms at most */
        {
            VoiceEar e; e.prepare (fs); std::vector<float> q (s, 0.0f); noise (q, -75.0f); part (e, q);
            std::vector<float> v (s); for (size_t i = 0; i < s; ++i) v[i] = db (-25.0f) * (float) std::sin (6.283185 * 300.0 * (double) i / fs);
            size_t i = 0; for (; i + 64 <= s && ! e.talking; i += 64) e.listen (v.data() + i, 64);
            CHECK ((double) i / fs < 0.065, "quick");
        }
        /* a key click, a knock on the desk and hum are nobody; broken numbers do no harm */
        {
            VoiceEar e; e.prepare (fs); std::vector<float> v (4 * s, 0.0f); noise (v, -72.0f);
            for (size_t i = 0; i < s / 100; ++i) v[2 * s + i] += db (-15.0f) * ((i / 7) % 2 ? 1.0f : -1.0f);
            CHECK (part (e, v) == 0.0, "a click of 10 ms is nobody");
            std::vector<float> h (4 * s, 0.0f); for (size_t i = 0; i < h.size(); ++i) h[i] = db (-32.0f) * (float) std::sin (6.283185 * 50.0 * (double) i / fs); noise (h, -72.0f);
            e.reset(); CHECK (part (e, h) == 0.0, "hum is nobody");
            const float bad[4] = { NAN, INFINITY, -INFINITY, 0.0f }; for (int i = 0; i < 1000; ++i) e.listen (bad, 4);
            auto t = speech (fs, 3.0, -20.0f); CHECK (std::isfinite (e.levelDb) && part (e, t, s) > 0.9, "broken numbers are left out");
        }
        /* the way down and back */
        {
            DuckGain d; d.prepare (fs);
            std::vector<float> a (4 * s, 1.0f), b (4 * s, 1.0f);
            auto run = [&] (size_t from, size_t to, float depth) { for (size_t i = from; i < to; i += 64) { float* ch[2] = { a.data() + i, b.data() + i }; d.process (ch, 2, (int) std::min<size_t> (64, to - i), depth); } };
            run (0, s, 0.0f); CHECK (a[s - 1] == 1.0f, "off: not one sample is touched");
            run (s, 2 * s, 16.0f);
            CHECK (20.0f * std::log10 (a[s + s / 5]) < -15.0f, "down after 0.2 s");
            CHECK (std::abs (20.0f * std::log10 (a[2 * s - 1]) + 16.0f) < 0.05f, "16 dB are 16 dB");
            run (2 * s, 4 * s, 0.0f);
            CHECK (20.0f * std::log10 (a[2 * s + s / 5]) < -8.0f && 20.0f * std::log10 (a[3 * s + s / 2]) > -0.6f, "back slowly");
            run (2 * s, 4 * s, 0.0f); run (2 * s, 4 * s, 0.0f);
            std::fill (a.begin(), a.end(), 1.0f); run (0, 64, 0.0f); CHECK (a[10] == 1.0f, "and all the way");
            float jump = 0; bool same = true;
            DuckGain k; k.prepare (fs); std::fill (a.begin(), a.end(), 1.0f); std::fill (b.begin(), b.end(), 1.0f);
            for (size_t i = 0; i < 2 * s; i += 64) { float* ch[2] = { a.data() + i, b.data() + i }; k.process (ch, 2, 64, (i / 4800) % 2 ? 24.0f : 0.0f); }
            for (size_t i = 1; i < 2 * s; ++i) { jump = std::max (jump, std::abs (a[i] - a[i - 1])); same = same && a[i] == b[i]; }
            CHECK (jump < 0.002f && same, "no jump, both sides alike");
        }
    }
    std::printf (fails == 0 ? "voice duck: all good\n" : "voice duck: %d wrong\n", fails);
    return fails;
}
