/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* The pictures of the LIVE stage: twelve scenes of one night, made of light only. Two lamps and no more: a COLD one (the haze of
 * the city) and a HOT one (sodium, for what your hand holds). Every point is how much of each falls there; the lamps turn it into
 * a colour, weak light deep, strong light burning through to white. No outlines, no grain. Pure C++: tools/stage_scenes.cpp draws
 * them all into one picture without D4WN.
 *   FILTER skyline of the spectrum, the beam cuts it   STUTTER one moment on many plates    TAPE STOP a long exposure
 *   ECHO a corridor                                    WASH fog and lamps far away          RISER the fire towers
 *   ERODE a front whose windows go out                 MORPH the iris                       ENTANGLE the traffic
 *   RIPPLE black water                                 GATE shafts of light                 CRUSH the photo, enlarged */
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace stagelight
{
inline float mix (float a, float b, float t) { return a + (b - a) * t; }
inline float c01 (float v) { return v < 0 ? 0.0f : v > 1 ? 1.0f : v; }
inline float smooth (float a, float b, float v) { v = c01 ((v - a) / (b - a)); return v * v * (3 - 2 * v); }
inline float ex (float x) { x = 1.0f + (x < -12.0f ? -12.0f : x) * (1.0f / 16.0f); x *= x; x *= x; x *= x; return x * x; }     /* e^x, x <= 0 */
inline float hash (int n) { uint32_t x = (uint32_t) n * 0x9e3779b9u; x ^= x >> 15; x *= 0x85ebca6bu; x ^= x >> 13; x *= 0xc2b2ae35u; x ^= x >> 16; return (float) (x & 0xffff) / 65535.0f; }
/* soft clouds, one table for all */
struct Clouds
{
    static constexpr int N = 128; std::array<float, N * N> v {};
    Clouds()
    {
        float amp = 0.5f;
        for (int cells = 4; cells <= 32; cells *= 2, amp *= 0.5f)
            for (int y = 0; y < N; ++y) for (int x = 0; x < N; ++x)
            {
                const float fx = (float) x * (float) cells / N, fy = (float) y * (float) cells / N; const int i = (int) fx, j = (int) fy; float u = fx - (float) i, w = fy - (float) j; u = u * u * (3 - 2 * u); w = w * w * (3 - 2 * w);
                auto h = [&] (int a, int b) { return hash ((a % cells) + (b % cells) * 57 + cells * 7919); };
                v[(size_t) (y * N + x)] += amp * mix (mix (h (i, j), h (i + 1, j), u), mix (h (i, j + 1), h (i + 1, j + 1), u), w);
            }
    }
    float at (float x, float y) const
    {
        x *= N; y *= N; const float a = std::floor (x), b = std::floor (y), u = x - a, w = y - b; const int i = (int) a & (N - 1), j = (int) b & (N - 1), i2 = (i + 1) & (N - 1), j2 = (j + 1) & (N - 1);
        return mix (mix (v[(size_t) (j * N + i)], v[(size_t) (j * N + i2)], u), mix (v[(size_t) (j2 * N + i)], v[(size_t) (j2 * N + i2)], u), w);
    }
};
inline const Clouds& clouds() { static const Clouds c; return c; }

struct Plane
{
    int w = 0, h = 0; std::vector<float> e, s, t;
    void size (int W, int H) { if (W == w && H == h) return; w = W; h = H; e.assign ((size_t) (w * h), 0.0f); }
    float* row (int y) { return e.data() + (size_t) y * (size_t) w; }
    void clear() { std::fill (e.begin(), e.end(), 0.0f); }
    void fade (float k) { for (auto& v : e) v *= k; }
    void spot (float x, float y, float rad, float g)
    {
        const int r = (int) std::ceil (rad * 2.6f), x0 = std::max (0, (int) x - r), x1 = std::min (w - 1, (int) x + r + 1), y0 = std::max (0, (int) y - r), y1 = std::min (h - 1, (int) y + r + 1); const float k = 0.15f / (rad * rad);
        for (int j = y0; j <= y1; ++j) { float* p = row (j); const float dy = (float) j - y; for (int i = x0; i <= x1; ++i) { const float dx = (float) i - x, q = 1.0f - (dx * dx + dy * dy) * k; if (q > 0) p[i] += g * q * q * q * q; } }
    }
    void line (float x0, float y0, float x1, float y1, float rad, float g)
    {
        const float len = std::hypot (x1 - x0, y1 - y0); const int n = std::min (400, (int) (len / std::max (0.6f, rad * 0.8f)) + 1); const float k = g / std::max (1.0f, 1.6f * rad / std::max (0.4f, len / (float) n));
        for (int i = 0; i < n; ++i) { const float u = ((float) i + 0.5f) / (float) n; spot (x0 + (x1 - x0) * u, y0 + (y1 - y0) * u, rad, k); }
    }
    /* bright things shine on what is around them */
    void bloom (float amount, int wide = 4)
    {
        const int sw = (w + 3) / 4, sh = (h + 3) / 4; if (sw < 4 || sh < 4) return;
        s.assign ((size_t) (sw * sh), 0.0f); t.assign ((size_t) (sw * sh), 0.0f);
        for (int y = 0; y < h; ++y) { const float* p = row (y); float* q = s.data() + (size_t) ((y / 4) * sw); for (int x = 0; x < w; ++x) q[x / 4] += p[x] * (1.0f / 16.0f); }
        for (int pass = 0; pass < 2; ++pass)
        {
            const int r = pass == 0 ? 2 : wide; const float n = 1.0f / (float) (2 * r + 1);
            for (int y = 0; y < sh; ++y) { const float* p = s.data() + (size_t) (y * sw); float* q = t.data() + (size_t) (y * sw); float a = 0; for (int x = -r; x < sw; ++x) { if (x + r < sw) a += p[x + r]; if (x - r - 1 >= 0) a -= p[x - r - 1]; if (x >= 0) q[x] = a * n; } }
            for (int x = 0; x < sw; ++x) { float a = 0; for (int y = -r; y < sh; ++y) { if (y + r < sh) a += t[(size_t) ((y + r) * sw + x)]; if (y - r - 1 >= 0) a -= t[(size_t) ((y - r - 1) * sw + x)]; if (y >= 0) s[(size_t) (y * sw + x)] = a * n; } }
        }
        for (int y = 0; y < h; ++y)
        {
            const float fy = std::min ((float) sh - 1.001f, std::max (0.0f, ((float) y - 1.5f) * 0.25f)); const int j = (int) fy; const float v = fy - (float) j; const float *a = s.data() + (size_t) (j * sw), *b = a + sw; float* o = row (y);
            for (int x = 0; x < w; ++x) { const float fx = std::min ((float) sw - 1.001f, std::max (0.0f, ((float) x - 1.5f) * 0.25f)); const int i = (int) fx; const float u = fx - (float) i; o[x] += amount * mix (mix (a[i], a[i + 1], u), mix (b[i], b[i + 1], u), v); }
        }
    }
    /* a wet floor from this line down: what stands above it, broken by the water */
    void floor (int from, float t0, float much)
    {
        for (int y = from; y < h; ++y)
        {
            const float d = (float) (y - from), deep = d / (float) std::max (1, h - from); float* o = row (y);
            for (int x = 0; x < w; ++x)
            {
                const float wob = std::sin (d * 1.3f - t0 * 2.0f + (float) x * 0.05f) * (0.6f + deep * 2.6f), up = d * (1.7f + deep) + wob;
                const int sy = std::max (0, (int) ((float) from - 1 - up)), sx = std::min (w - 1, std::max (0, x + (int) (wob * 0.7f)));
                o[x] = o[x] * 0.4f + e[(size_t) sy * (size_t) w + (size_t) sx] * much * (1.0f - 0.65f * deep);
            }
        }
    }
};

struct Sound { const float* shape; const float* bands; const float* past; float loud, hit; double beat; float t, dt; };     /* 256 points -1..1, 28 low to high, 96 the newest last */
struct Rgb { float r, g, b; };

class Scene
{
public:
    int fx = 0; Plane cold, hot;
    void size (int w, int h) { cold.size (w, h); hot.size (w, h); W = w; H = h; }

    /* what: the numbers of the effect that shape the picture (see the callers in LiveStage.cpp) */
    struct What { float x = 0, y = 0, lit = 0; float cut = -1, res = 0; bool low = true; int parts = 8, idx = 0; uint32_t pattern = 0xB6D6; };
    void draw (const Sound& s, const What& q, bool plain)
    {
        if (W < 16 || H < 16) return;
        L = q.lit; h1 = 1.0f / (float) H; w1 = 1.0f / (float) W;
        if (fx == 2 || fx == 8) { const float k = std::pow (fx == 2 ? 0.02f : 0.10f, s.dt); hot.fade (k); } else hot.clear();
        haze (s);
        switch (fx) { case 0: skyline (s, q); break; case 1: plates (s, q); break; case 2: exposure (s, q); break; case 3: corridor (s, q); break; case 4: fog (s, q); break; case 5: towers (s, q); break;
                      case 6: front (s, q); break; case 7: iris (s, q); break; case 8: traffic (s, q); break; case 9: water (s, q); break; case 10: shafts (s, q); break; default: photo (s, q); break; }
        if (! plain) { if (fx != 2 && fx != 8) hot.bloom (0.55f); cold.bloom (0.35f); }
    }

    /* the two lamps. put (x, y, r, g, b) */
    template <typename F> void show (F&& put, Rgb c, Rgb o, float level) const
    {
        auto t = [] (float k) { return k * k * (0.35f + 0.65f * k) * 1.7f + 0.03f; };
        const float C[3] = { t (c.r), t (c.g), t (c.b) }, O[3] = { t (o.r), t (o.g) * 0.96f, t (o.b) * 0.45f }, C2[3] = { 0.08f * c.r + 0.02f, 0.08f * c.g + 0.02f, 0.08f * c.b + 0.02f }, O2[3] = { 0.10f * o.r + 0.02f, 0.13f * o.g + 0.02f, 0.10f * o.b + 0.012f };
        const float ground[3] = { 0.010f, 0.014f, 0.020f }, burn = L, keep = 1.0f - 0.82f * L;    /* held: the scene's own light turns from cold to hot */
        for (int y = 0; y < H; ++y)
            for (int x = 0; x < W; ++x)
            {
                const size_t i = (size_t) y * (size_t) W + (size_t) x; const float s = hot.e[i] * level, a = cold.e[i] * level + s * keep * 0.50f, b = s * burn; float v[3];
                for (int k = 0; k < 3; ++k) v[k] = ground[k] + (1.0f - ground[k]) * (1.0f - ex (-std::min (11.0f, a * C[k] + a * a * C2[k] + b * O[k] + b * b * O2[k])));
                put (x, y, v[0], v[1], v[2]);
            }
    }

private:
    int W = 0, H = 0; float L = 0, h1 = 0, w1 = 0;
    std::array<float, 32> tall {};

    /* the air of the city: brighter towards the ground, slowly moving */
    void haze (const Sound& s)
    {
        const auto& c = clouds(); const float at = (float) fx * 0.137f;
        for (int y = 0; y < H; ++y)
        {
            const float v = (float) y * h1, base = 0.05f + 0.34f * ex (-std::abs (v - 0.72f) * 5.0f); float* p = cold.row (y);
            for (int x = 0; x < W; ++x) p[x] = base * (0.35f + 1.1f * c.at (at + (float) x * w1 * 0.55f + s.t * 0.006f, at + v * 0.5f - s.t * 0.002f)) * (0.8f + 0.3f * s.loud);
        }
    }

    void skyline (const Sound& s, const What& q)
    {
        const int ground = (int) ((float) H * 0.82f), n = 28; const float bw = (float) W / (float) n;
        auto resp = [&] (float u) { if (q.cut <= 0) return 1.0f; const float f = 20.0f * std::pow (1000.0f, u) / q.cut, d = std::sqrt ((1 - f * f) * (1 - f * f) + f * f * q.res * q.res); return (q.low ? 1.0f : f * f) / std::max (0.02f, d); };
        const float cutU = q.cut > 0 ? std::log (std::max (1.0f, q.cut / 20.0f)) / std::log (1000.0f) : -1;
        for (int k = 0; k < n; ++k)
        {
            const float u = ((float) k + 0.5f) / (float) n, g = mix (1.0f, std::min (1.25f, resp (u)), 0.35f + 0.65f * L);
            tall[(size_t) k] = mix (tall[(size_t) k], 0.10f + 0.16f * hash (k * 7 + 3) + 0.62f * s.bands[k] * g, 0.45f);
            const int x0 = (int) ((float) k * bw), x1 = std::max (x0 + 2, (int) ((float) (k + 1) * bw)), top = std::max (2, ground - (int) (tall[(size_t) k] * (float) ground * 0.92f)), step = 3;
            for (int y = top; y < ground; ++y)
            {
                float* c = cold.row (y); float* p = hot.row (y); const float deep = (float) (y - top) / (float) std::max (1, ground - top);
                for (int x = x0; x < std::min (W, x1); ++x)
                {
                    c[x] *= 0.22f + 0.45f * deep * deep;                                          /* a dark body before the haze */
                    if ((y - top) % step == 1 && (x - x0) % 2 == 1 && x < x1 - 1 && hash (k * 991 + (y / step) * 31 + x * 7) > 0.42f) p[x] += (0.35f + 2.0f * s.bands[k]) * g * (0.35f + 0.9f * hash (x * 13 + y));
                    if (y == top) p[x] += 0.10f + 0.22f * g * s.bands[k];
                }
            }
        }
        /* the beam at the corner of the filter, the way through as a thread of light in the sky */
        if (cutU > 0 && cutU < 1)
        {
            const float cx = cutU * (float) W, sharp = 0.25f + 1.6f * q.y;
            for (int y = 0; y < ground; ++y) { const float v = (float) y / (float) ground, wd = 1.2f + (1.0f - v) * (float) W * 0.05f; float* p = hot.row (y); for (int x = 0; x < W; ++x) { const float d = ((float) x - cx) / wd; p[x] += sharp * (0.25f + 0.75f * v) / (1.0f + d * d) * (0.12f + 0.5f * L); } }
        }
        float ly = -1;
        for (int x = 0; x < W; ++x) { const float y = (float) ground * (0.42f - 0.17f * std::min (1.9f, std::max (-2.4f, std::log2 (std::max (0.05f, resp ((float) x * w1)))))); if (ly >= 0) hot.line ((float) x - 1, ly, (float) x, y, 0.62f, 0.40f + 0.75f * L); ly = y; }
        hot.floor (ground, s.t, 0.55f); cold.floor (ground, s.t, 0.7f);
    }

    void plates (const Sound& s, const What& q)
    {
        const int n = q.parts, now = (int) (std::fmod (std::max (0.0, s.beat), 2.0) / 2.0 * n); const float pw = (float) W / (float) n;
        for (int k = 0; k < n; ++k)
        {
            const float x0 = (float) k * pw + 1.0f, x1 = (float) (k + 1) * pw - 1.0f, on = k == now ? 1.0f : 0.26f + 0.3f * (k < now ? 1.0f - (float) (now - k) / (float) n : 0.0f), amp = std::pow (1.0f - 0.3f * q.y * L, (float) k);
            for (int y = 2; y < H - 2; ++y)
            {
                const float v = (float) y * h1; float* c = cold.row (y); float* p = hot.row (y);
                for (int x = (int) x0; x < std::min (W, (int) std::ceil (x1)); ++x)
                {
                    const float u = c01 (((float) x - x0) / std::max (1.0f, x1 - x0)), i = u * 140.0f; const int a = std::min (254, (int) i); const float wv = mix (s.shape[a], s.shape[a + 1], i - (float) a) * amp, half = 0.03f + 0.36f * std::abs (wv), d = std::abs (v - 0.5f + 0.10f * wv);
                    p[x] += on * (2.1f / (1.0f + std::pow (std::max (0.0f, d - half) * (float) H * 0.55f, 2.0f)) * (d < half ? 0.35f + 0.65f * d / half : 1.0f) + 0.16f * ex (-d * 7.0f));       /* the moment, exposed */
                    c[x] = c[x] * (0.55f + 0.5f * on) + 0.02f;
                }
            }
            for (int y = 0; y < H; ++y) { const int e = std::min (W - 1, (int) (x1 + 0.5f)); cold.row (y)[e] *= 0.15f; hot.row (y)[e] *= 0.1f; }
        }
        /* the edges of the slats */
        for (int y = 0; y < H; y += H - 1) for (int x = 0; x < W; ++x) hot.row (y)[x] *= 0.2f;
    }

    void exposure (const Sound& s, const What& q)
    {
        const float stop = std::min (1.0f, std::max (0.12f, 0.12f + q.x * 0.95f)), least = 0.75f * q.y, dt = std::max (0.004f, s.dt);
        for (int k = 0; k < 3; ++k)
        {
            float ph = -s.t * mix (1.4f, 3.2f, s.loud) + (float) k * 2.094f, ly = -1;
            for (int x = 0; x <= W; ++x)
            {
                const float u = (float) x * w1, rate = std::max (least, 1.0f - u / stop); ph += rate * 26.0f * w1;
                const float a = (float) H * (0.10f + 0.26f * (0.25f + 0.75f * s.loud)) * std::min (1.0f, 0.10f + rate * 2.0f), y = (float) H * 0.48f + std::sin (ph) * a;
                if (ly >= 0) hot.line ((float) x - 1, ly, (float) x, y, 0.9f, dt * (9.0f - 2.0f * (float) k) * (0.55f + 0.9f * (1.0f - rate)));      /* slower: longer on the film */
                ly = y;
            }
        }
        const float sx = stop * (float) W; if (sx < (float) W - 1) for (int y = 0; y < H; ++y) { const float v = (float) y * h1 - 0.48f; hot.spot (sx, (float) y, 1.0f, dt * 2.4f * ex (-v * v * 30.0f)); }
    }

    void corridor (const Sound& s, const What& q)
    {
        const float fb = 0.42f + 0.55f * q.y, near = 0.83f - 0.075f * (float) q.idx, run = (float) std::fmod (std::max (0.0, s.beat) * 2.0, 1.0), cx = (float) W * 0.5f, cy = (float) H * 0.46f;
        for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x)      /* floor, walls: light far away at the end */
        {
            const float dx = std::abs ((float) x - cx) / ((float) W * 0.5f), dy = std::abs ((float) y - cy) / ((float) H * 0.54f), z = std::max (dx, dy); cold.row (y)[x] = cold.row (y)[x] * 0.4f + 0.55f * ex (-z * 5.0f) + ((float) y > cy && dy > dx ? 0.13f * (1.0f - z) : 0.0f);
        }
        for (int k = 0; k < 12; ++k)
        {
            const float z = std::pow (near, (float) k + run) * 1.12f, v = std::pow (fb, (float) k) * (0.30f + 0.95f * s.past[std::max (0, 95 - k * 6)]) * smooth (1.05f, 0.70f, z), hw = (float) W * 0.5f * z, hh = (float) H * 0.52f * z, rad = 0.50f + 0.65f * z;
            if (hw < 2 || v < 0.01f) continue;
            const float g = v * 2.2f;
            hot.line (cx - hw, cy - hh, cx + hw, cy - hh, rad, g); hot.line (cx - hw, cy - hh, cx - hw, cy + hh, rad, g * 0.8f); hot.line (cx + hw, cy - hh, cx + hw, cy + hh, rad, g * 0.8f);
            const float y = cy + hh; if (y < (float) H) for (int x = (int) (cx - hw); x < (int) (cx + hw); x += 2) hot.spot ((float) x, y, rad * 1.8f, g * 0.13f);      /* on the wet floor only a shine */
        }
    }

    void fog (const Sound& s, const What& q)
    {
        const auto& c = clouds(); const float big = 0.9f - 0.55f * q.x, wet = 0.35f + 0.65f * q.y;
        for (int k = 0; k < 26; ++k)      /* the street far away, out of focus */
        {
            const float far = hash (k + 61), x = std::fmod (hash (k * 3) + (hash (k + 9) - 0.5f) * s.t * 0.004f + 2.0f, 1.0f) * (float) W, y = (0.44f + 0.20f * (far - 0.5f) * (0.4f + far)) * (float) H, rad = (float) H * (0.010f + 0.042f * far * far) * (0.7f + 0.8f * wet), g = (0.25f + 1.6f * s.bands[k]) * (1.25f - 0.8f * far) * (0.35f + 0.65f * hash (k + 5));
            for (int j = std::max (0, (int) (y - rad - 2)); j < std::min (H, (int) (y + rad + 3)); ++j) for (int i = std::max (0, (int) (x - rad - 2)); i < std::min (W, (int) (x + rad + 3)); ++i)
            { const float d = std::hypot ((float) i - x, (float) j - y); hot.row (j)[i] += g * smooth (rad + 1.3f, rad - 0.9f, d) * (0.65f + 0.35f * d / rad); }
        }
        for (int y = 0; y < H; ++y)
        {
            const float v = (float) y * h1; float *p = hot.row (y), *o = cold.row (y);
            for (int x = 0; x < W; ++x)
            {
                const float u = (float) x * w1, wx = c.at (u * big + s.t * 0.010f, v * big + 0.3f), wy = c.at (u * big + 0.6f, v * big - s.t * 0.008f), f = c.at (u * big * 0.8f + wx * 0.45f + s.t * 0.012f, v * big * 1.1f + wy * 0.45f);
                const float bank = smooth (0.34f, 0.72f, f + 0.35f * (v - 0.45f)), lit = 0.25f + 1.2f * s.loud;
                p[x] = p[x] * (1.0f - 0.72f * bank * wet) + bank * wet * lit * (0.10f + 0.75f * ex (-std::abs (v - 0.50f) * 4.5f)) * 0.85f;
                o[x] = o[x] * 0.5f + bank * 0.22f;
            }
        }
    }

    void towers (const Sound& s, const What& q)
    {
        const auto& c = clouds(); const int ground = (int) ((float) H * 0.86f); const float up = mix (0.12f + 0.2f * s.loud, q.x, L), noise = 0.4f + 0.6f * q.y;
        static const float at[5][3] = { { 0.13f, 0.26f, 0.55f }, { 0.31f, 0.36f, 0.8f }, { 0.55f, 0.48f, 1.0f }, { 0.74f, 0.30f, 0.7f }, { 0.90f, 0.22f, 0.5f } };
        for (int k = 0; k < 5; ++k)
        {
            const float cx = at[k][0] * (float) W, mouth = (float) ground - at[k][1] * (float) ground, sz = at[k][2], flame = (0.10f + 0.95f * up * sz) * mouth, sway = std::sin (s.t * 1.3f + (float) k * 2) * 0.05f;
            for (int y = std::max (0, (int) (mouth - flame * 1.25f)); y < (int) mouth; ++y)
            {
                const float v = (mouth - (float) y) / std::max (1.0f, flame), hw = (float) W * 0.055f * sz * (0.35f + 1.2f * std::sqrt (std::max (0.0f, v)) * (1.15f - 0.7f * v)) * (0.6f + 0.7f * up); float* p = hot.row (y);
                const int a = std::max (0, (int) (cx - hw * 3)), b = std::min (W, (int) (cx + hw * 3 + 1));
                for (int x = a; x < b; ++x)
                {
                    const float n1 = c.at ((float) x * w1 * 0.9f + (float) k * 0.3f, (float) y * h1 * 0.55f + s.t * (0.32f + 0.4f * up)), n2 = c.at ((float) x * w1 * 2.1f, (float) y * h1 * 1.2f + s.t * (0.6f + 0.5f * up) + (float) k * 0.7f);
                    const float d = std::abs ((float) x - cx - (sway + (n1 - 0.47f) * 1.3f * v) * (float) W * 0.16f) / std::max (0.6f, hw), body = c01 (1.15f - d) * c01 (1.25f - v - (n2 - 0.35f) * 1.4f * noise * v);
                    p[x] += 3.4f * body * body * (1.15f - 0.55f * v) + 0.10f * up * ex (-d * 1.1f) * (1.0f - c01 (v - 0.2f));
                }
            }
            /* the tower: a dark needle, a few lamps */
            const float tw = (float) W * 0.016f * (0.7f + sz);
            for (int y = (int) mouth; y < ground; ++y) { const float d = ((float) y - mouth) / std::max (1.0f, (float) ground - mouth), wd = tw * (0.6f + 1.5f * d * d); for (int x = std::max (0, (int) (cx - wd)); x <= std::min (W - 1, (int) (cx + wd)); ++x) { cold.row (y)[x] *= 0.16f; if ((y % 5) == 1 && hash (x * 3 + y * 11 + k) > 0.70f) hot.row (y)[x] += 0.55f; } }
        }
        for (int k = 0; k < 30; ++k)      /* what the fire throws up */
        {
            const int b = k % 5; const float u = std::fmod (hash (k) + s.t * (0.10f + 0.35f * hash (k + 90)) * (0.4f + 1.4f * up), 1.0f), mouth = (float) ground * (1.0f - at[b][1]);
            const float x = at[b][0] * (float) W + (hash (k + 7) - 0.5f + 0.4f * std::sin (s.t + (float) k)) * u * (float) W * 0.24f, y = mouth * (1.0f - u); hot.spot (x, y, 0.55f, 2.6f * up * (1 - u) * noise);
        }
        hot.floor (ground, s.t, 0.45f); cold.floor (ground, s.t, 0.6f);
    }

    void front (const Sound& s, const What& q)
    {
        const int n = 16, m = 9, now = (int) std::fmod (std::max (0.0, s.beat) * 4.0, 16.0), bar = (int) (s.beat / 4.0); const float acid = mix (0.10f, q.x, L), deep = mix (0.6f, q.y, L), bw = (float) W / (float) n, bh = (float) H * 0.98f / (float) m;
        for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) cold.row (y)[x] *= 0.40f;
        for (int k = 0; k < n; ++k)
            for (int j = 0; j < m; ++j)
            {
                const float h = hash (k * 31 + j * 7 + bar * 3), gone = c01 ((acid * 1.25f - h) * 4.0f) * deep, band = s.bands[k * 27 / 15], full = band * (float) m > (float) j ? 1.0f : 0.16f + 0.14f * hash (k * 5 + j * 77);
                const float x0 = (float) k * bw + bw * 0.20f, x1 = (float) (k + 1) * bw - bw * 0.20f, y1 = (float) H - (float) j * bh - bh * 0.22f, y0 = y1 - bh * 0.56f, flick = gone > 0.05f && hash ((int) (s.t * 14.0f) * 17 + k * 3 + j) < gone * 0.5f ? 0.25f : 1.0f;
                const float g = (1.0f - 0.94f * gone) * full * flick * (k == now ? 2.3f : 1.05f);
                for (int y = std::max (0, (int) y0); y < std::min (H, (int) y1 + 1); ++y) for (int x = std::max (0, (int) x0); x < std::min (W, (int) x1 + 1); ++x)
                { const float v = ((float) y - y0) / std::max (1.0f, y1 - y0); hot.row (y)[x] += g * (0.55f + 0.75f * (1.0f - v)) * (0.8f + 0.4f * hash (x * 3 + k)); }      /* a room: its lamp is at the ceiling */
                if (gone > 0.3f)       /* what comes off runs down */
                { const float u = std::fmod (h * 7.0f + s.t * (0.5f + h), 1.0f), x = (x0 + x1) * 0.5f + (h - 0.5f) * bw * 0.5f, y = y1 + u * (float) H * 0.45f; hot.line (x, y - 5.0f * (1 - u), x, y, 0.55f, 0.9f * gone * (1 - u)); }
            }
    }

    void iris (const Sound& s, const What& q)
    {
        const float w = q.x * 3.999f; const int A = std::min (3, (int) w), B = std::min (3, A + 1); const float fr = w - (float) A, cx = (float) W * 0.5f, cy = (float) H * 0.48f, R = (float) H * 0.42f, pupil = (float) H * (0.115f + 0.05f * s.loud + 0.05f * s.hit);
        std::array<float, 128> edge; std::array<float, 256> fib;
        auto world = [&] (int k, float th) {
            switch (k) { case 0: return 0.84f / std::max (std::abs (std::cos (th)), std::abs (std::sin (th)));                                                       /* TOY */
                         case 1: { const float s6 = 6.2831853f / 6, a = std::fmod (th + 20 * s6, s6) - s6 / 2; return 0.97f / std::cos (a); }                         /* GLASS */
                         case 2: return 1.0f + 0.15f * std::sin (th * 3 + s.t * 3) + 0.09f * std::sin (th * 5 - s.t * 4);                                            /* RUBBER */
                         default: return 1.0f + 0.30f * (hash ((int) (th * 7.0f) * 13 + (int) (s.t * 8)) - 0.4f) + 0.22f * ((int) (th * 5.73f) & 1); } };             /* BRUTAL */
        for (int k = 0; k < 128; ++k) { const float th = (float) k / 128.0f * 6.2831853f; edge[(size_t) k] = mix (world (A, th), world (B, th), fr) + 0.10f * s.shape[(k * 2) % 250] * (0.3f + q.y); }
        for (int k = 0; k < 256; ++k) fib[(size_t) k] = 0.10f + 0.95f * hash (k * 3 + 1) * hash (k * 3 + 1) + 0.35f * hash (k / 5 + 700) + 0.65f * s.bands[std::min (27, k < 128 ? k * 28 / 128 : (255 - k) * 28 / 128)] * hash (k + 900);
        for (int y = 0; y < H; ++y)
            for (int x = 0; x < W; ++x)
            {
                const float dx = (float) x - cx, dy = (float) y - cy, d = std::sqrt (dx * dx + dy * dy); float th = std::atan2 (dy, dx); if (th < 0) th += 6.2831853f;
                const float i = th / 6.2831853f * 127.99f; const int a = (int) i & 127, b = (a + 1) & 127; const float f = i - std::floor (i), sh = mix (edge[(size_t) a], edge[(size_t) b], f), i2 = i * 2.0f, fi = mix (fib[(size_t) ((int) i2 & 255)], fib[(size_t) (((int) i2 + 1) & 255)], i2 - std::floor (i2));
                const float r = d / (R * mix (1.0f, sh, 0.75f)), rp = d / (pupil * sh);
                if (r < 1.25f)
                {
                    const float in = c01 ((rp - 1.0f) * 3.0f), out = c01 ((1.0f - r) * 7.0f), wave = 0.70f + 0.30f * std::sin (r * 26.0f + fi * 7.0f);
                    hot.row (y)[x] += in * out * fi * wave * (0.45f + 3.0f * c01 (1.0f - r) * c01 (1.0f - r) + 0.7f * ex (-(rp - 1.3f) * (rp - 1.3f) * 14.0f)) * (0.75f + 0.8f * q.y)                       /* the fibres */
                                    + 0.75f * ex (-(rp - 1.04f) * (rp - 1.04f) * 260.0f) + 0.16f * ex (-(r - 1.0f) * (r - 1.0f) * 130.0f);      /* the edge of the pupil, the rim */
                    cold.row (y)[x] *= 1.0f - 0.85f * c01 ((1.1f - rp) * 4.0f);
                    if (rp < 1.0f) hot.row (y)[x] += L * (0.10f + 0.5f * s.hit) * ex (-rp * rp * 7.0f);                                               /* held: something looks back */
                }
            }
        hot.line (cx - R * 0.42f, cy - R * 0.50f, cx - R * 0.22f, cy - R * 0.56f, 1.3f, 0.9f);      /* a window in it */
    }

    void traffic (const Sound& s, const What& q)
    {
        const int n = 11, seed = (int) std::floor (s.beat * 2.0); const float ch = mix (0.25f, q.x, L), into = (float) (s.beat * 2.0 - std::floor (s.beat * 2.0)), dt = std::max (0.004f, s.dt);
        std::array<int, 11> id {}; for (int k = 0; k < n; ++k) id[(size_t) k] = k;
        auto order = [&] (int sd) { auto o = id; for (int k = 0; k < (int) (ch * 14.0f); ++k) std::swap (o[(size_t) (hash (sd * 17 + k) * 10.99f)], o[(size_t) (hash (sd * 23 + k + 5) * 10.99f)]); return o; };
        const auto was = order (seed - 1), is = order (seed); float e = std::min (1.0f, into * 3.0f); e = e * e * (3 - 2 * e);
        for (int k = 0; k < n; ++k)
        {
            auto lane = [&] (float i) { return (float) H * (0.10f + 0.80f * i / (float) (n - 1)); };
            const float a = lane ((float) k), b = lane (mix ((float) was[(size_t) k], (float) is[(size_t) k], e)), v = s.bands[k * 27 / 10], g = (0.20f + 1.5f * v) * (0.4f + 0.6f * q.y);
            auto y = [&] (float u) { return mix (a, b, smooth (0.18f, 0.82f, u)); };
            float ly = y (0); for (int x = 2; x <= W; x += 2) { const float yy = y ((float) x * w1); hot.line ((float) x - 2, ly, (float) x, yy, 0.6f + 0.5f * v, dt * 4.6f * g); ly = yy; }
            for (int c = 0; c < 2; ++c)       /* the cars */
            { const float u = std::fmod (hash (k * 5 + c * 77) + (float) std::fmod (s.beat * (0.10 + 0.13 * hash (k + 31)), 1.0), 1.0f); hot.spot (u * (float) W, y (u), 1.2f, dt * 60.0f * (0.35f + v)); hot.line ((u - 0.07f) * (float) W, y (std::max (0.0f, u - 0.07f)), u * (float) W, y (u), 0.7f, dt * 14.0f * (0.3f + v)); }
        }
    }

    void water (const Sound& s, const What& q)
    {
        const float hz = 0.20f; const float px = (q.x - 0.5f) * 2.6f, pz = 1.0f + 3.0f * q.y * q.y;
        for (int y = 0; y < H; ++y)
        {
            const float v = (float) y * h1; float *p = hot.row (y), *o = cold.row (y);
            if (v < hz) { for (int x = 0; x < W; ++x) { const float u = (float) x * w1; o[x] = o[x] * 0.5f + 0.75f * ex (-(hz - v) * 16.0f); if (hash (x * 7) > 0.86f && v > hz - 0.02f - 0.05f * hash (x)) p[x] += 0.9f * (0.3f + s.bands[(int) (u * 27.9f)]); } continue; }
            const float z = 0.42f / (v - hz + 0.055f);
            for (int x = 0; x < W; ++x)
            {
                const float u = (float) x * w1, X = (u - 0.5f) * z * 1.5f, dx = X - px, dz = (z - pz) * 1.0f, d = std::sqrt (dx * dx + dz * dz), age = d * 0.42f;
                const float hgt = age < 0.98f ? s.past[(int) (95.0f - age * 95.0f)] * (1.0f - age) : 0.0f, ph = d * 9.0f - s.t * 7.0f, amp = (0.10f + 1.1f * hgt) * (0.4f + 0.8f * L), slope = std::cos (ph) * amp * dz / std::max (0.15f, d) + 0.10f * std::sin (z * 14.0f + X * 3.0f + s.t * 1.2f), tilt = std::cos (ph) * amp * dx / std::max (0.15f, d);
                /* the light at the horizon, seen in the water */
                const float ray = (u - 0.5f) * 2.0f + tilt * 1.6f, glint = ex (-ray * ray * 6.0f) * (0.45f + 0.8f * s.loud), crest = std::pow (c01 (0.5f + 0.5f * std::cos (ph)), 6.0f) * amp * ex (-d * 0.55f);
                p[x] += std::pow (c01 (0.55f + slope * 1.4f), 4.0f) * glint * 1.6f + crest * 1.7f;
                o[x] = 0.05f + 0.55f * ex (-(v - hz) * 7.0f) * (0.5f + slope);
            }
        }
        if (L > 0) hot.spot ((0.5f + px / (pz * 1.5f)) * (float) W, (hz - 0.055f + 0.42f / pz) * (float) H, 2.0f, 2.2f * L * (0.4f + s.hit));
    }

    void shafts (const Sound& s, const What& q)
    {
        const auto& c = clouds(); const int n = q.parts, now = (int) (std::fmod (std::max (0.0, s.beat), 4.0) / 4.0 * n), ground = (int) ((float) H * 0.86f); const float shut = mix (0.72f, 0.10f + 0.9f * q.y, L);
        std::array<float, 34> g {}; for (int k = 0; k < n; ++k) { const bool open = (q.pattern >> (15 - (k & 15)) & 1) != 0; const float v = 0.22f + 0.95f * s.past[95 - std::min (95, ((now - k + n) % n) * 2)]; g[(size_t) k] = (open ? v : v * (1.0f - shut) * 0.6f) * (k == now && open ? 2.6f : 1.0f); }
        for (int y = 0; y < ground; ++y)
        {
            const float v = (float) y / (float) ground; float *p = hot.row (y), *o = cold.row (y);
            for (int x = 0; x < W; ++x)
            {
                const float u = (float) x * w1 + (0.5f - v) * 0.10f, k = u * (float) n, f = k - std::floor (k), d = std::abs (f - 0.5f) * 2.0f, soft = 0.30f + 0.75f * v; const int i = (int) std::floor (k); if (i < 0 || i >= n) continue;
                const float beam = 1.0f - smooth (0.46f - soft * 0.45f, 0.50f + soft * 0.5f, d), dust = 0.15f + 1.7f * c.at (u * 0.7f + s.t * 0.01f, v * 0.55f - s.t * 0.015f);
                p[x] += g[(size_t) i] * beam * dust * (2.1f * ex (-v * 2.3f) + 0.20f);
                o[x] = o[x] * 0.5f + 0.10f * beam * g[(size_t) i];
            }
        }
        hot.floor (ground, s.t, 0.75f); cold.floor (ground, s.t, 0.6f);
    }

    void photo (const Sound& s, const What& q)
    {
        const int n = std::max (9, (int) std::lround (mix (72.0f, 11.0f, q.x))), m = std::max (5, (int) std::lround ((float) n * (float) H / (float) W)); const float lev = std::pow (2.0f, mix (5.0f, 1.0f, q.y)), cw = (float) W / (float) n, chh = (float) H / (float) m;
        for (int j = 0; j < m; ++j) for (int k = 0; k < n; ++k)
        {
            const float u = ((float) k + 0.5f) / (float) n, v = ((float) j + 0.5f) / (float) m, i = u * 200.0f; const int a = (int) i; const float wv = mix (s.shape[a], s.shape[a + 1], i - (float) a), d = std::abs (v - 0.5f + wv * 0.33f), body = std::abs (v - 0.5f) < std::abs (wv) * 0.33f && (v - 0.5f) * wv < 0 ? 0.30f : 0.0f;
            float g = 1.55f * ex (-d * d * 260.0f) + 0.34f * ex (-d * 6.5f) + body + 0.10f * hash (k * 3 + j * 91); g = std::floor (g * lev + 0.5f) / lev;
            const float gap = std::min (1.0f, cw * 0.11f);
            for (int y = (int) ((float) j * chh); y < std::min (H, (int) ((float) (j + 1) * chh)); ++y) for (int x = (int) ((float) k * cw); x < std::min (W, (int) ((float) (k + 1) * cw)); ++x)
            { const bool line = cw > 3.4f && ((float) x - (float) k * cw < gap || (float) y - (float) j * chh < gap); hot.row (y)[x] += line ? g * 0.35f : g; cold.row (y)[x] *= line ? 0.4f : 0.7f; }
        }
    }
};
}
