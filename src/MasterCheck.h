/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* CHECK in MASTERING: how the master will sound out there - only while listening, never in an export.
 *   LISTEN ON   the master through a phone speaker, earbuds, a laptop, a car or a club system
 *   STREAMING   the master the way Spotify, YouTube, Apple Music or Tidal play it after their loudness
 *               normalisation: a master louder than their target is simply turned down
 * Pure C++ so the tests can run it without an engine. */
#pragma once
#include <algorithm>
#include <cmath>

namespace mastercheck
{
    enum Place { off, phone, earbuds, laptop, car, club, numPlaces };
    inline const char* placeName (int p) { static const char* n[] = { "OFF", "PHONE", "EARBUDS", "LAPTOP", "CAR", "CLUB" }; return n[std::clamp (p, 0, numPlaces - 1)]; }
    inline const char* placeHint (int p)
    {
        static const char* h[] = { "",
            "Phone speaker: nothing below 350 Hz, mono. Can you still follow the bassline and the kick?",
            "Earbuds: extra bass, a bit of sparkle, very close. Is the low end too much, are the highs sharp?",
            "Laptop: thin and narrow. Do the vocal and the lead still sit in front?",
            "Car: a boomy cabin around 60-120 Hz. Does the bass drone or stay tight?",
            "Club: big subs, mono bass, dull top. Does the kick hit and does the sub stay clean?" };
        return h[std::clamp (p, 0, numPlaces - 1)];
    }

    enum Service { none, spotify, youtube, apple, tidal, numServices };
    inline const char* serviceName (int s) { static const char* n[] = { "OFF", "SPOTIFY", "YOUTUBE", "APPLE", "TIDAL" }; return n[std::clamp (s, 0, numServices - 1)]; }
    /* their reference level: a louder master is turned down to it (none of them turns a loud master up) */
    inline float serviceTarget (int s) { static const float t[] = { 0.0f, -14.0f, -14.0f, -16.0f, -14.0f }; return t[std::clamp (s, 0, numServices - 1)]; }
    inline float serviceGainDb (int s, float integratedLufs)
    {
        if (s <= none || integratedLufs < -60.0f) return 0.0f;
        return std::min (0.0f, serviceTarget (s) - integratedLufs);
    }

    class ListenSim
    {
    public:
        void prepare (double sr) { fs = sr; place = -1; }
        void process (float* L, float* R, int n, int want)
        {
            if (want != place) set (want);
            if (place == off) return;
            for (int i = 0; i < n; ++i)
            {
                float x[2] = { L[i], R[i] };
                if (mono) { const float m = 0.5f * (x[0] + x[1]); x[0] = x[1] = m; }
                for (int c = 0; c < 2; ++c)
                    for (int k = 0; k < numStages; ++k) x[c] = st[k][c].run (x[c], cf[k]);
                if (width < 1.0f) { const float m = 0.5f * (x[0] + x[1]), sd = 0.5f * (x[0] - x[1]) * width; x[0] = m + sd; x[1] = m - sd; }
                for (int c = 0; c < 2; ++c)
                {
                    float y = x[c] * trim;
                    if (crunch > 0) y = std::tanh (y * crunch) / crunch;   /* a tiny speaker at its limit */
                    x[c] = y;
                }
                L[i] = x[0]; R[i] = x[1];
            }
        }

    private:
        struct Coefs { float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0; };
        struct Biquad
        {
            float z1 = 0, z2 = 0;
            float run (float x, const Coefs& c) { const float y = c.b0 * x + z1; z1 = c.b1 * x - c.a1 * y + z2; z2 = c.b2 * x - c.a2 * y; return y; }
        };
        static constexpr int numStages = 5;
        Coefs cf[numStages];
        Biquad st[numStages][2];
        double fs = 48000;
        int place = -1;
        bool mono = false;
        float width = 1.0f, trim = 1.0f, crunch = 0.0f;

        Coefs norm (double b0, double b1, double b2, double a0, double a1, double a2) const
        { return { (float) (b0 / a0), (float) (b1 / a0), (float) (b2 / a0), (float) (a1 / a0), (float) (a2 / a0) }; }
        Coefs pass (bool lp, double f, double q = 0.7071) const
        {
            const double w = 2 * 3.14159265358979 * std::min (f, fs * 0.45) / fs, cs = std::cos (w), al = std::sin (w) / (2 * q);
            return lp ? norm ((1 - cs) / 2, 1 - cs, (1 - cs) / 2, 1 + al, -2 * cs, 1 - al)
                      : norm ((1 + cs) / 2, -(1 + cs), (1 + cs) / 2, 1 + al, -2 * cs, 1 - al);
        }
        Coefs peak (double f, double db, double q) const
        {
            const double A = std::pow (10.0, db / 40), w = 2 * 3.14159265358979 * f / fs, cs = std::cos (w), al = std::sin (w) / (2 * q);
            return norm (1 + al * A, -2 * cs, 1 - al * A, 1 + al / A, -2 * cs, 1 - al / A);
        }
        Coefs shelf (bool low, double f, double db) const
        {
            const double A = std::pow (10.0, db / 40), w = 2 * 3.14159265358979 * f / fs, cs = std::cos (w), al = std::sin (w) / 2 * std::sqrt (2.0);
            const double sA = 2 * std::sqrt (A) * al;
            return low ? norm (A * ((A + 1) - (A - 1) * cs + sA), 2 * A * ((A - 1) - (A + 1) * cs), A * ((A + 1) - (A - 1) * cs - sA),
                               (A + 1) + (A - 1) * cs + sA, -2 * ((A - 1) + (A + 1) * cs), (A + 1) + (A - 1) * cs - sA)
                       : norm (A * ((A + 1) + (A - 1) * cs + sA), -2 * A * ((A - 1) + (A + 1) * cs), A * ((A + 1) + (A - 1) * cs - sA),
                               (A + 1) - (A - 1) * cs + sA, 2 * ((A - 1) - (A + 1) * cs), (A + 1) - (A - 1) * cs - sA);
        }

        void set (int p)
        {
            place = std::clamp (p, 0, numPlaces - 1);
            for (auto& c : cf) c = {};
            for (auto& s : st) for (auto& b : s) b = {};
            mono = false; width = 1.0f; trim = 1.0f; crunch = 0.0f;
            switch (place)
            {
                case phone:   mono = true;  cf[0] = pass (false, 350); cf[1] = pass (false, 350); cf[2] = peak (2500, 4, 1.0); cf[3] = pass (true, 7000); trim = 1.6f; crunch = 1.4f; break;
                case earbuds: cf[0] = pass (false, 25); cf[1] = shelf (true, 90, 4); cf[2] = peak (3000, -2, 1.2); cf[3] = shelf (false, 8000, 2); trim = 0.8f; break;
                case laptop:  cf[0] = pass (false, 200); cf[1] = pass (false, 200); cf[2] = peak (1200, 3, 0.8); cf[3] = pass (true, 14000); width = 0.6f; trim = 1.4f; break;
                case car:     cf[0] = shelf (true, 60, 6); cf[1] = peak (110, 3, 2.0); cf[2] = pass (true, 11000); cf[3] = peak (800, -2, 0.7); width = 0.8f; trim = 0.7f; break;
                case club:    mono = true;  cf[0] = shelf (true, 50, 5); cf[1] = shelf (false, 9000, -3); cf[2] = pass (false, 30); trim = 0.75f; break;
                default: break;
            }
        }
    };
}
