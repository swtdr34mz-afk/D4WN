/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* The channel EQ's filters as plain math: the plugin runs them, the channel assistant tries them on a recording. */
#pragma once
#include <algorithm>
#include <cmath>

struct StripEqMath
{
    enum Type { lowShelf, bell, highShelf };
    struct Coef { float g = 0, k = 1, a1 = 0, a2 = 0, a3 = 0, m0 = 1, m1 = 0, m2 = 0; };
    static Type typeOf (int b) { return b == 0 ? lowShelf : (b == 3 ? highShelf : bell); }

    static Coef coef (Type t, float freq, float db, float q, double sampleRate, bool console = false)
    {
        Coef c;
        if (console)
        {
            if (t == bell) q = std::clamp (q * (0.6f + 0.08f * std::abs (db)), 0.2f, 8.0f);   /* proportional Q */
            else q = std::clamp (q * 1.3f, 0.2f, 2.0f);                                        /* the shelf's dip and bump */
        }
        const float A = std::pow (10.0f, db / 40.0f);
        const float w = (float) std::tan (3.14159265358979323846 * std::min ((double) freq, sampleRate * 0.49) / sampleRate);
        switch (t)
        {
            case bell:      c.g = w;               c.k = 1.0f / (q * A); c.m0 = 1;     c.m1 = c.k * (A * A - 1); c.m2 = 0;         break;
            case lowShelf:  c.g = w / std::sqrt (A); c.k = 1.0f / q;     c.m0 = 1;     c.m1 = c.k * (A - 1);     c.m2 = A * A - 1; break;
            case highShelf: c.g = w * std::sqrt (A); c.k = 1.0f / q;     c.m0 = A * A; c.m1 = c.k * (1 - A) * A; c.m2 = 1 - A * A; break;
        }
        c.a1 = 1.0f / (1.0f + c.g * (c.g + c.k));
        c.a2 = c.g * c.a1;
        c.a3 = c.g * c.a2;
        return c;
    }
};
