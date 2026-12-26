/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* All scenes of the LIVE stage in one picture, without D4WN:  g++ -O2 -std=c++20 tools/stage_scenes.cpp -o /tmp/ss && /tmp/ss out.ppm [lit 0..1] */
#include "../src/ui/StageLight.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
int main (int argc, char** argv)
{
    using namespace stagelight; const float lit = argc > 2 ? (float) std::atof (argv[2]) : 1.0f; const int w = 128, h = 104, S = 1, g = 4;
    const int TW = 6 * (w * S + g), TH = 2 * (h * S + g); std::vector<unsigned char> out ((size_t) (TW * TH * 3), 4);
    float shape[256], bands[28], past[96]; for (int i = 0; i < 256; ++i) shape[i] = 0.75f * std::sin ((float) i * 0.06f) * (0.6f + 0.4f * std::sin ((float) i * 0.021f)) + 0.22f * std::sin ((float) i * 0.31f);
    for (int i = 0; i < 28; ++i) bands[i] = 0.85f * std::exp (-(float) i * 0.045f) * (0.55f + 0.45f * hash (i * 3));
    for (int i = 0; i < 96; ++i) past[i] = 0.25f + 0.7f * std::exp (-(float) ((95 - i) % 15) * 0.2f);
    const float at[12][2] = { { 0.33f, 0.75f }, { 0.4f, 0.5f }, { 0.6f, 0.2f }, { 0.55f, 0.7f }, { 0.7f, 0.6f }, { 0.7f, 0.7f }, { 0.55f, 0.8f }, { 0.4f, 0.8f }, { 0.7f, 0.8f }, { 0.35f, 0.4f }, { 0.5f, 0.85f }, { 0.55f, 0.6f } };
    double ms = 0;
    for (int f = 0; f < 12; ++f)
    {
        Scene sc; sc.fx = f; sc.size (w, h); Scene::What q; q.x = at[f][0]; q.y = at[f][1]; q.lit = lit; q.cut = 900; q.res = 1.0f / (0.7f + 7.0f * q.y * q.y); q.parts = f == 10 ? 16 : 8; q.idx = 1;
        for (int k = 0; k < 40; ++k) { Sound s { shape, bands, past, 0.7f, 0.5f, 5.3 + k * 0.066, 3.0f + (float) k * 0.033f, 0.033f }; const auto a = std::chrono::steady_clock::now(); sc.draw (s, q, false); ms += std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - a).count(); }
        const int ox = (f % 6) * (w * S + g), oy = (f / 6) * (h * S + g);
        sc.show ([&] (int x, int y, float r, float gg, float b) { for (int j = 0; j < S; ++j) for (int i = 0; i < S; ++i) { auto* p = &out[(size_t) (((oy + y * S + j) * TW + ox + x * S + i) * 3)]; p[0] = (unsigned char) (255 * r); p[1] = (unsigned char) (255 * gg); p[2] = (unsigned char) (255 * b); } }, { 0.20f, 0.66f, 0.76f }, { 1.0f, 0.54f, 0.10f }, 1.0f);
    }
    /* every size, every setting, wild sound: all numbers stay numbers */
    for (int k = 0; k < 600; ++k)
    {
        for (auto& v : shape) v = 2 * hash (rand()) - 1; for (auto& v : bands) v = hash (rand()); for (auto& v : past) v = hash (rand());
        Scene sc; sc.fx = k % 12; sc.size (17 + rand() % 200, 17 + rand() % 150); Scene::What q; q.x = (float) (rand() % 5) / 4; q.y = (float) (rand() % 5) / 4; q.lit = (float) (rand() % 3) / 2; q.cut = k % 5 ? 20.0f * std::pow (1000.0f, hash (k)) : -1; q.res = 0.13f + hash (k); q.low = k % 2; q.parts = 1 << (rand() % 6); q.idx = rand() % 6;
        for (int j = 0; j < 3; ++j) { Sound snd { shape, bands, past, hash (k), hash (k + 1), k % 7 ? hash (k + 2) * 3000 : 0.0, hash (k + 3) * 3000, 0.004f + 0.1f * hash (k + 4) }; sc.draw (snd, q, k % 3 == 0); }
        for (auto* pl : { &sc.cold, &sc.hot }) for (float v : pl->e) if (! std::isfinite (v) || v < -0.5f || v > 1.0e4f) { std::printf ("scene %d: %f\n", sc.fx, v); return 1; }
    }
    std::printf ("%.2f ms for all twelve\n", ms / 40);
    if (auto* o = std::fopen (argc > 1 ? argv[1] : "scenes.ppm", "wb")) { std::fprintf (o, "P6 %d %d 255\n", TW, TH); std::fwrite (out.data(), 1, out.size(), o); std::fclose (o); }
}
