/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "../src/PhotoJudge.h"
#include <cstdio>
static int fails = 0;
static void ok (bool b, const char* w) { std::printf ("%s %s\n", b ? "ok  " : "FAIL", w); if (! b) ++fails; }
static photo::Shot flat (int w, int h, uint32_t c) { photo::Shot s; s.w = w; s.h = h; s.px.assign ((size_t) w * (size_t) h, c); return s; }
static void box (photo::Shot& s, int x, int y, int w, int h, uint32_t c) { for (int j = y; j < y + h; ++j) for (int i = x; i < x + w; ++i) s.px[(size_t) j * (size_t) s.w + (size_t) i] = c; }
int main()
{
    using namespace photo;
    auto panel = flat (1601, 901, 0xff181a1c); for (int i = 0; i < 12; ++i) box (panel, 60 + i * 120, 200, 60, 60, 0xffd0a040);
    const auto small = shrink (panel, 800, 540);
    ok (small.ok() && small.w == 800 && small.h == 450, "smaller, same shape");
    ok (part (small.px[(size_t) 115 * 800 + 45], 16) > 200, "a knob is where it was");
    ok (shrink (flat (300, 200, 0xff112233), 800, 540).w == 300, "a small one stays");
    auto thin = flat (4000, 60, 0xff000000); ok (shrink (thin, 800, 540).h == 12, "a flat one");
    ok (! shrink ({}, 800, 540).ok() && empty ({}), "nothing is nothing");
    ok (empty (flat (800, 450, 0xff000000)) && empty (flat (800, 450, 0xffffffff)), "black and white are empty");
    auto dot = flat (800, 450, 0xff000000); box (dot, 390, 220, 20, 10, 0xffffffff); ok (empty (dot), "a dot on black is empty");
    ok (! empty (small), "a panel is not");
    auto dark = flat (800, 450, 0xff0a0a0b); for (int i = 0; i < 10; ++i) box (dark, 40 + i * 70, 200, 30, 12, 0xff505458); ok (! empty (dark), "a very dark, plain panel is not");
    auto strip = flat (636, 108, 0xff000000); box (strip, 616, 0, 20, 108, 0xff303030); ok (empty (strip), "a strip of a panel, the rest black: not drawn yet");
    auto bars = flat (285, 285, 0xff000000); for (int i = 0; i < 9; ++i) box (bars, 66 + i * 18, 140 + i * 8, 8, 8, 0xff2060ff); ok (! empty (bars), "a few lights on black, spread out: a panel");
    auto meter = small; box (meter, 700, 100, 14, 250, 0xff20ff40); ok (alike (small, meter), "a meter moves: the same panel");
    auto loading = flat (800, 450, 0xff181a1c); ok (! alike (loading, small), "loading, then there: not the same");
    ok (! alike ({}, small) && ! alike (small, flat (640, 450, 0)), "none before, or another size: not the same");
    return fails;
}
