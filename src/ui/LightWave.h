/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* Sound as light. Every point of a picture is one number - how much light falls there - and the lamp turns it into a colour:
 * first the deep hue, then the hue, then white. Glow, blur and afterglow come from that by themselves, without a single line
 * being drawn. For WAVE in the mixer, for BEFORE | AFTER and for the instruments of the mastering. */
#pragma once
#include "Theme.h"
#include "Light.h"

namespace lightwave
{
/* quick ones for every single point of a picture: close enough for light */
inline float quickExp (float x) { x = 1.0f + (x < -12.0f ? -12.0f : x) * (1.0f / 16.0f); x *= x; x *= x; x *= x; return x * x; }      /* x <= 0 */
inline float quickSin (float x) { x *= 0.159154943f; x -= std::floor (x + 0.5f); const float y = x * (8.0f - 16.0f * std::abs (x)); return y * (0.775f + 0.225f * std::abs (y)); }
/* never more points than the eye needs: 1 = one per screen point, less for big pictures */
inline float grain (int w, int h, float most) { return jmin (1.0f, std::sqrt (most / jmax (1.0f, (float) w * (float) h))); }
inline float clamp01 (float v) { return v < 0.0f ? 0.0f : v > 1.0f ? 1.0f : v; }

/* light -> colour */
struct Lamp
{
    static constexpr int size = 1024; static constexpr float top = 5.0f;
    std::array<PixelARGB, size> lut {};
    Colour made { 0x00000001 };
    void make (Colour c, Colour ground = Colour (0xff030406))
    {
        c = theme::lamp (c);
        if (c == made) return;
        made = c;
        const float k[3] = { c.getFloatRed(), c.getFloatGreen(), c.getFloatBlue() }, b[3] = { ground.getFloatRed(), ground.getFloatGreen(), ground.getFloatBlue() };
        for (int i = 0; i < size; ++i)
        {
            const float e = top * (float) i / (float) (size - 1);
            uint8 out[3];
            for (int j = 0; j < 3; ++j)
            {
                /* weak light is deeper than strong light; what is very bright burns through to white */
                const float t = k[j] * k[j] * (0.35f + 0.65f * k[j]) * 1.7f + 0.045f;
                const float v = 1.0f - std::exp (-(e * t + e * e * (0.10f * k[j] + 0.022f)));
                out[j] = (uint8) jlimit (0, 255, roundToInt (255.0f * (b[j] + (1.0f - b[j]) * v)));
            }
            lut[(size_t) i] = PixelARGB (255, out[0], out[1], out[2]);
        }
    }
    const PixelARGB& operator() (float e) const { return lut[(size_t) jlimit (0, size - 1, (int) (e * ((size - 1) / top)))]; }
};

/* a slightly smoothed curve through samples: no corners, wherever between two samples you ask */
template <typename F> float curve (F&& at, float x)
{
    const int i = (int) std::floor (x); const float f = x - (float) i, f2 = f * f, f3 = f2 * f;
    return (at (i - 1) * (1.0f - 3.0f * f + 3.0f * f2 - f3) + at (i) * (4.0f - 6.0f * f2 + 3.0f * f3) + at (i + 1) * (1.0f + 3.0f * f + 3.0f * f2 - 3.0f * f3) + at (i + 2) * f3) / 6.0f;
}

/* one moment of sound, across: a skin of light at the outside, a body in it, three threads that wind around each other and
 * a white core. blur: how far out of focus it is (in points) */
struct Moment { float centre, a, b; float body, core; float blur, gain, twist, thread, turn = 0, lean = 0; };   /* turn, lean: how far the threads and the skin move until the next line (steep lines get no holes) */
inline void across (float* __restrict e, int n, const Moment& m)
{
    const float s = 1.0f / (m.blur + 0.42f * m.lean), sw = 1.0f / (m.blur * 5.0f), size = jmin (1.0f, (m.a + m.b) * 0.11f);
    const float skin = 1.25f * m.gain * size / std::sqrt (jmax (1.0f, m.blur)), halo = 0.17f * m.gain * size, fill = 0.30f * m.gain * size;
    const float w = 0.5f * (m.a + m.b), lay = m.centre + 0.5f * (m.b - m.a);
    const float t1 = lay + w * 0.78f * std::sin (m.twist), t2 = lay + w * 0.78f * std::sin (m.twist + 2.094f), t3 = lay + w * 0.78f * std::sin (m.twist + 4.189f);
    const float tb = m.blur * 0.9f, ts1 = 1.0f / (tb + 0.35f * w * m.turn * std::abs (std::cos (m.twist))), ts2 = 1.0f / (tb + 0.35f * w * m.turn * std::abs (std::cos (m.twist + 2.094f))), ts3 = 1.0f / (tb + 0.35f * w * m.turn * std::abs (std::cos (m.twist + 4.189f))), tg = m.thread * m.gain * size / std::sqrt (jmax (1.0f, m.blur * 0.9f));
    const float cs = 1.0f / (0.7f + m.core * 0.5f + m.blur * 0.4f), cg = m.gain * (0.16f + 1.5f * size * jmin (1.0f, 0.25f + m.core * 0.2f));
    const float bs = 1.0f / jmax (1.0f, m.body);
    for (int i = 0; i < n; ++i)
    {
        const float d = (float) i - m.centre, a = std::abs (d), wd = d < 0.0f ? m.a : m.b;
        const float q = (a - wd) * s, h = (a - wd) * sw, in = jmin (1.0f, jmax (0.0f, (wd - a) * s + 0.5f)), r = a * bs, c = a * cs;
        const float u1 = ((float) i - t1) * ts1, u2 = ((float) i - t2) * ts2, u3 = ((float) i - t3) * ts3;
        e[i] = skin / (1.0f + q * q) + halo / (1.0f + h * h) + in * fill * (0.45f + 0.8f / (1.0f + r * r))
             + tg * in * (1.0f / (1.0f + u1 * u1) + 0.8f / (1.0f + u2 * u2) + 0.6f / (1.0f + u3 * u3)) + cg / (1.0f + c * c);
    }
}

/* a sheet that light falls on */
struct Sheet
{
    int w = 0, h = 0;
    std::vector<float> e, small, tmp;
    void size (int W, int H) { if (W == w && H == h) return; w = W; h = H; e.assign ((size_t) (w * h), 0.0f); }
    float* row (int y) { return e.data() + (size_t) (y * w); }
    void fade (float k) { for (auto& v : e) v *= k; }
    /* a point of light, exactly between the dots too */
    void spot (float x, float y, float rad, float g)
    {
        const int r = (int) std::ceil (rad * 2.6f), x0 = jmax (0, (int) x - r), x1 = jmin (w - 1, (int) x + r + 1), y0 = jmax (0, (int) y - r), y1 = jmin (h - 1, (int) y + r + 1);
        const float k = 1.0f / (rad * rad);
        for (int j = y0; j <= y1; ++j) { float* p = row (j); const float dy = (float) j - y; for (int i = x0; i <= x1; ++i) { const float dx = (float) i - x, q = 1.0f - (dx * dx + dy * dy) * k * 0.15f; if (q > 0) p[i] += g * q * q * q * q; } }
    }
    void line (float x0, float y0, float x1, float y1, float rad, float g)
    {
        const float len = std::hypot (x1 - x0, y1 - y0); const int n = jlimit (1, 600, (int) (len / jmax (0.6f, rad * 0.8f)) + 1);
        const float k = g / jmax (1.0f, 1.6f * rad / jmax (0.4f, len / (float) n));
        for (int i = 0; i <= n; ++i) { const float t = (float) i / (float) n; spot (x0 + (x1 - x0) * t, y0 + (y1 - y0) * t, rad, k); }
    }
    /* what is bright shines onto what is around it (made small, blurred, put back) */
    void bloom (float amount) { bloomTo (e, amount); }
    void bloomTo (std::vector<float>& out, float amount)
    {
        const int sw = (w + 3) / 4, sh = (h + 3) / 4; if (sw < 4 || sh < 4) return;
        small.assign ((size_t) (sw * sh), 0.0f); tmp.assign ((size_t) (sw * sh), 0.0f);
        for (int y = 0; y < h; ++y) { const float* p = row (y); float* q = small.data() + (size_t) ((y / 4) * sw); for (int x = 0; x < w; ++x) q[x / 4] += p[x] * (1.0f / 16.0f); }
        for (int pass = 0; pass < 2; ++pass)
        {
            const int r = pass == 0 ? 2 : 4; const float n = 1.0f / (float) (2 * r + 1);
            for (int y = 0; y < sh; ++y) { const float* p = small.data() + (size_t) (y * sw); float* q = tmp.data() + (size_t) (y * sw); float s = 0; for (int x = -r; x < sw; ++x) { if (x + r < sw) s += p[x + r]; if (x - r - 1 >= 0) s -= p[x - r - 1]; if (x >= 0) q[x] = s * n; } }
            for (int x = 0; x < sw; ++x) { float s = 0; for (int y = -r; y < sh; ++y) { if (y + r < sh) s += tmp[(size_t) ((y + r) * sw + x)]; if (y - r - 1 >= 0) s -= tmp[(size_t) ((y - r - 1) * sw + x)]; if (y >= 0) small[(size_t) (y * sw + x)] = s * n; } }
        }
        for (int y = 0; y < h; ++y)
        {
            const float fy = jlimit (0.0f, (float) sh - 1.001f, ((float) y - 1.5f) * 0.25f); const int j = (int) fy; const float v = fy - (float) j;
            const float *a = small.data() + (size_t) (j * sw), *b = a + sw; float* o = out.data() + (size_t) (y * w);
            for (int x = 0; x < w; ++x) { const float fx = jlimit (0.0f, (float) sw - 1.001f, ((float) x - 1.5f) * 0.25f); const int i = (int) fx; const float u = fx - (float) i; o[x] += amount * ((a[i] * (1 - u) + a[i + 1] * u) * (1 - v) + (b[i] * (1 - u) + b[i + 1] * u) * v); }
        }
    }
    void show (Image& im, const Lamp& lamp, float level = 1.0f) { show (im, lamp, e, level); }
    void show (Image& im, const Lamp& lamp, const std::vector<float>& from, float level = 1.0f)
    {
        if (im.getWidth() != w || im.getHeight() != h) im = Image (Image::RGB, jmax (1, w), jmax (1, h), true, SoftwareImageType());
        Image::BitmapData d (im, Image::BitmapData::writeOnly);
        for (int y = 0; y < h; ++y) { const float* p = from.data() + (size_t) (y * w); for (int x = 0; x < w; ++x) put (d, x, y, lamp (p[x] * level)); }
    }
    static void put (Image::BitmapData& d, int x, int y, const PixelARGB& c)
    {
        auto* p = d.getPixelPointer (x, y);
        if (d.pixelFormat == Image::RGB) reinterpret_cast<PixelRGB*> (p)->set (c); else reinterpret_cast<PixelARGB*> (p)->set (c);
    }
};

/* pictures in step with the screen, but never more than about 60 a second (and few in light graphics) */
class Beat
{
public:
    Beat (Component& c, std::function<void (double)> f) : fn (std::move (f)), vb (&c, [this] (double t) { step (t); }) {}
    double most = 60.0;
private:
    void step (double t)
    {
        const double dt = t - last;
        if (dt < 0.92 / jmin (most, light::now() ? 15.0 : 60.0)) return;
        last = t; fn (jlimit (0.0, 0.1, dt));
    }
    std::function<void (double)> fn; double last = 0; VBlankAttachment vb;
};

/* WAVE: a channel's sound rises out of the bottom like smoke - sharp where it is new, out of focus where it is old */
class Tube : public Component
{
public:
    static constexpr int N = 512; static constexpr float step = 2.4f;     /* points a sample climbs */
    Tube() : beat (*this, [this] (double dt) { frame (dt); }) { setInterceptsMouseClicks (false, false); setOpaque (true); }
    void push (float l, float r, bool onBeat)      /* thirty times a second */
    {
        const double t = Time::getMillisecondCounterHiRes();
        if (lastPush > 0) every = jlimit (20.0, 60.0, every + 0.1 * (t - lastPush - every));
        lastPush = t; ++total;      /* (the threads climb with the sound) */
        pos = (pos + N - 1) % N; v[0][pos] = l; v[1][pos] = r; mark[pos] = onBeat;
        awake = 3 + (int) ((float) getHeight() / step);
    }
    void rest() { if (awake > 0) --awake; }
    void setColour (Colour c) { if (c != colour) { colour = c; repaint(); } }
    void demo (const std::function<float (int, int)>& f) { for (int i = 0; i < N; ++i) { v[0][i] = f (0, i); v[1][i] = f (1, i); mark[i] = i % 28 == 0; } pos = 0; fixed = true; awake = 1; render(); repaint(); }
    void paint (Graphics& g) override
    {
        if (im.isNull() || shownFor != colour || im.getWidth() != getWidth()) render();
        g.setImageResamplingQuality (Graphics::mediumResamplingQuality);
        g.drawImage (im, getLocalBounds().toFloat());
    }
    void render()
    {
        const int W = getWidth(), H = (getHeight() + 1) / 2;
        if (W < 8 || H < 8) return;
        lamp.make (colour); shownFor = colour;
        sheet.size (W, H);
        const float cx = (float) (W - 1) * 0.5f, half = (float) W * 0.40f, fr = fixed ? 0.0f : (float) jlimit (0.0, 1.0, (Time::getMillisecondCounterHiRes() - lastPush) / every);
        auto one = [this] (int c, int i) { return v[c][(pos + jlimit (0, N - 1, i)) % N]; };
        auto at = [&one] (int c) { return [&one, c] (int i) { return 0.05f * (one (c, i - 3) + one (c, i + 3)) + 0.12f * (one (c, i - 2) + one (c, i + 2)) + 0.20f * (one (c, i - 1) + one (c, i + 1)) + 0.26f * one (c, i); }; };   /* round, not a comb */
        float was = -1, lean = 0;
        for (int y = 0; y < H; ++y)
        {
            const float up = (float) (H - 1 - y) * 2.0f, age = up / (float) getHeight(), idx = up / step + 1.0f - fr;
            Moment m;
            const float l = curve (at (0), idx), r = curve (at (1), idx), old = age * age;
            m.a = 0.4f + l * half; m.b = 0.4f + r * half;
            /* it drifts and spreads the higher it gets */
            const float ph = (float) (clock * 0.9);
            m.centre = cx + old * half * 0.16f * (std::sin (up * 0.035f - ph) + 0.6f * std::sin (up * 0.071f - ph * 1.7f + 1.0f));
            m.blur = 1.15f + old * 9.0f; m.gain = std::pow (1.0f - age, 1.15f) * (0.92f + 0.45f * std::exp (-up * 0.06f));
            m.body = 0.5f * (m.a + m.b) * 0.55f; m.core = 2.6f * l; m.twist = (float) std::fmod (((double) idx - (double) total) * 0.10 + clock * 0.45, 6.283185307); m.thread = 0.55f; m.turn = 0.10f * 2.0f / step;
            lean = 0.6f * lean + 0.4f * (was < 0 ? 0.0f : jmin (4.0f, std::abs (m.a - was))); m.lean = lean; was = m.a;
            across (sheet.row (y), W, m);
            if (const int i = (int) idx; i > 0 && i < N && mark[(pos + i) % N]) for (int x = 0; x < W; ++x) sheet.row (y)[x] += 0.055f * (1.0f - age);
        }
        if (! light::now()) sheet.bloom (0.40f);
        sheet.show (im, lamp);
    }
private:
    void frame (double dt)
    {
        if (fixed || awake <= 0 || ! isShowing()) return;
        clock += dt; render(); repaint();
    }
    float v[2][N] {}; bool mark[N] {}, fixed = false;
    int pos = 0, awake = 0; int64 total = 0; double lastPush = 0, every = 33.3, clock = 0;
    Colour colour, shownFor; Lamp lamp; Sheet sheet; Image im;
    Beat beat;
};
}
