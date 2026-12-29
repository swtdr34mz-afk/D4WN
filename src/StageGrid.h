/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* The GRID of the LIVE stage: twelve rows, one per PERFORM effect, and blocks painted into them. A block is an effect from here to
 * there, and its hand on the XY field: where it is at the beginning, where at the end (it glides). Pure C++, testable on its own. */
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

struct StageBlock { int fx = 0; double start = 0, len = 1; float x0 = 0.5f, y0 = 0.5f, x1 = 0.5f, y1 = 0.5f; double end() const { return start + len; } };

struct StageGrid
{
    static constexpr int most = 256;
    double length = 16;                    /* beats: 1, 2, 4, 8, 16 bars */
    std::vector<StageBlock> blocks;

    /* the smallest step you can paint: 1/16, on the long ones 1/8 and a beat */
    double step() const { return length <= 16 ? 0.25 : length <= 32 ? 0.5 : 1.0; }

    /* the block of an effect at a beat (-1: none) */
    int at (int fx, double beat) const
    {
        for (size_t i = 0; i < blocks.size(); ++i) if (blocks[i].fx == fx && beat >= blocks[i].start - 1.0e-9 && beat < blocks[i].end() - 1.0e-9) return (int) i;
        return -1;
    }
    /* put in a block: what lies under it in its row gives way. Returns where it is */
    int put (StageBlock n)
    {
        n.start = std::max (0.0, n.start); n.len = std::max (0.0625, n.len);
        std::vector<StageBlock> out;
        for (auto b : blocks)
        {
            if (b.fx != n.fx || b.end() <= n.start + 1.0e-9 || b.start >= n.end() - 1.0e-9) { out.push_back (b); continue; }
            if (b.start < n.start - 1.0e-9) { auto l = b; l.len = n.start - b.start; out.push_back (l); }
            if (b.end() > n.end() + 1.0e-9) { auto r = b; r.start = n.end(); r.len = b.end() - n.end(); out.push_back (r); }
        }
        if ((int) out.size() < most) out.push_back (n);
        blocks = std::move (out);
        return (int) blocks.size() - 1;
    }

    std::string text() const
    {
        char b[128]; std::snprintf (b, sizeof b, "%g", length); std::string t (b);
        for (auto& x : blocks) { std::snprintf (b, sizeof b, ";%d,%g,%g,%.3f,%.3f,%.3f,%.3f", x.fx, x.start, x.len, (double) x.x0, (double) x.y0, (double) x.x1, (double) x.y1); t += b; }
        return t;
    }
    static StageGrid read (const std::string& t, int numFx)
    {
        StageGrid g; size_t p = t.find (';');
        const double l = std::atof (t.substr (0, p).c_str());
        g.length = l >= 1 && l <= 64 ? l : 16;          /* whole bars of the song's time signature */
        auto c01 = [] (double v) { return (float) std::min (1.0, std::max (0.0, v)); };
        while (p != std::string::npos && (int) g.blocks.size() < most)
        {
            const size_t q = t.find (';', p + 1); double v[7] = {}; int n = 0; const std::string one = t.substr (p + 1, q == std::string::npos ? q : q - p - 1);
            for (size_t a = 0; n < 7;) { v[n++] = std::atof (one.c_str() + a); const size_t k = one.find (',', a); if (k == std::string::npos) break; a = k + 1; }
            if (n == 7 && v[0] >= 0 && v[0] < numFx && v[1] >= 0 && v[1] < 64 && v[2] > 0 && v[2] <= 64)
                g.blocks.push_back ({ (int) v[0], v[1], v[2], c01 (v[3]), c01 (v[4]), c01 (v[5]), c01 (v[6]) });
            p = q;
        }
        return g;
    }
};
