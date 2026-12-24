/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* The six instruments of the MASTERING, each a machine behind glass that shows what it does to the song right now:
 * EQ         a night horizon made of the song's spectrum, the curve above it like a beam
 * DYNAMICS   three pressure tubes: the plasma is the band, the piston from above holds it down
 * GLUE       an eye: the iris closes as the compressor grips
 * EXCITER    sparks that fly up from the hot wire, more the brighter the top is
 * WIDTH      the stereo picture as a cloud of light that glows on
 * MAXIMIZER  a furnace: the song between two plates that glow where it hits them */
#pragma once
#include "LightWave.h"
#include "../MasterPlugin.h"

class MasterUnit : public Component
{
public:
    MasterUnit (int module, Colour c, std::function<MasterPlugin*()> master, std::function<bool()> isPlaying)
        : m (module), colour (c), mp (std::move (master)), playing (std::move (isPlaying)), rnd (module * 77 + 5), beat (*this, [this] (double dt) { frame (dt); })
    {
        setInterceptsMouseClicks (false, false); setOpaque (true);
        beat.most = 30.0;
    }
    /* for the self-test: how bright the picture is, 0 .. 1 */
    float brightness() const { if (im.isNull()) return 0; Image::BitmapData d (im, Image::BitmapData::readOnly); double b = 0; int n = 0; for (int y = 0; y < d.height; y += 2) for (int x = 0; x < d.width; x += 2) { b += d.getPixelColour (x, y).getBrightness(); ++n; } return (float) (b / jmax (1, n)); }
    void demo() { shot = true; for (int i = 0; i < 150; ++i) step (1.0f / 45.0f); draw(); repaint(); }

    void paint (Graphics& g) override
    {
        if (im.isNull()) { step (0.0f); draw(); }
        g.setImageResamplingQuality (Graphics::mediumResamplingQuality);
        g.drawImage (im, getLocalBounds().toFloat());
        if (! overlay.isValid()) makeOverlay();
        g.drawImageAt (overlay, 0, 0);
        if (m == 1) { const char* names[3] = { "LOW", "MID", "HIGH" }; for (int b = 0; b < 3; ++b) theme::print (g, names[b], getLocalBounds().toFloat().removeFromBottom (14).withWidth ((float) getWidth() / 3.0f).translated ((float) (b * getWidth()) / 3.0f, 0), Justification::centred, 9.5f, colour.interpolatedWith (Colours::white, 0.4f).withAlpha (0.35f + 0.5f * power)); }
        if (m == 2 || m == 5) { const float dB = 6.0f * (m == 2 ? glue : squeeze); if (getHeight() >= 110) theme::print (g, dB < 0.05f ? String ("0.0 dB") : "-" + String (dB, 1) + " dB", getLocalBounds().toFloat().removeFromBottom (m == 2 ? 16.0f : 34.0f).reduced (8, 0), m == 2 ? Justification::centred : Justification::centredRight, 10.0f, colour.interpolatedWith (Colours::white, 0.55f).withAlpha (0.25f + 0.65f * power)); }
    }
    void resized() override { overlay = {}; im = {}; const float k = lightwave::grain (getWidth(), getHeight(), 27000.0f); pw = roundToInt ((float) getWidth() * k); ph = roundToInt ((float) getHeight() * k); sparks.clear(); }

private:
    const int m; const Colour colour; int pw = 0, ph = 0;      /* the picture's own size */
    std::function<MasterPlugin*()> mp; std::function<bool()> playing;
    Random rnd;
    lightwave::Lamp lamp; lightwave::Sheet sheet, out; Image im, overlay;
    float power = 0, wake = 0, clock = 0; bool shot = false, wasLit = false; int quiet = 0;

    /* what the machines remember */
    static constexpr int bands = 64, ridges = 15;
    float spec[bands] {}, ridge[ridges][bands] {}; float march = 0;
    float gr[3] {}, lvl[3] {}, slosh = 0, glue = 0, top = 0, kick = 0, squeeze = 0, squash[192] {}; double flow = 0; int squashAt = 0;
    std::vector<float> fibre, radius;          /* the eye, worked out once */
    struct Spark { float x, y, vx, vy, life, born; }; std::vector<Spark> sparks;
    std::unique_ptr<dsp::FFT> fft; std::vector<float> win;

    void frame (double dt)
    {
        auto* p = mp();
        if (shot || p == nullptr || ! isShowing()) return;
        const bool lit = p->isActive() && p->isOn (m), run = playing();
        quiet = run || lit != wasLit || wake > 0 ? 0 : quiet + 1;
        if (quiet > 400) return;                     /* nothing plays for a while: the machines rest, no work for the computer */
        if (quiet > 90 && (quiet & 1) != 0) return;
        step ((float) dt); draw(); repaint();
    }

    void step (float dt)
    {
        auto* p = mp(); if (p == nullptr) return;
        clock += dt;
        const bool lit = shot || (p->isActive() && p->isOn (m)), run = shot || playing();
        /* switched on: the tubes strike, one unit after the other */
        if (lit && ! wasLit) wake = 0.10f + 0.13f * (float) m + 0.45f;
        wasLit = lit;
        wake = jmax (0.0f, wake - dt);
        float want = lit ? 1.0f : 0.0f;
        if (lit && wake > 0) want = wake > 0.45f ? 0.0f : (std::sin (wake * 95.0f) > -0.1f ? 1.1f : 0.12f);
        power += (want - power) * jmin (1.0f, dt * (wake > 0 ? 40.0f : 7.0f));
        if (dt == 0.0f) power = want;
        auto& me = p->meters;
        auto go = [dt] (float& v, float to, float up, float down) { v += (to - v) * jmin (1.0f, dt * (to > v ? up : down)); };
        for (int b = 0; b < 3; ++b)
        {
            const float l = run ? jlimit (0.0f, 1.0f, (me.bandLvlDb[b].load() + 54.0f) / 50.0f) : 0.0f;
            if (b == 0) kick = jmax (kick * (1.0f - jmin (1.0f, dt * 7.0f)), jmax (0.0f, l - lvl[0]) * 2.0f);
            go (lvl[b], l, 30.0f, 6.0f); go (gr[b], run && lit ? jlimit (0.0f, 1.0f, me.bandGrDb[b].load() / 6.0f) : 0.0f, 28.0f, 5.0f);
        }
        go (glue, run && lit ? jlimit (0.0f, 1.0f, me.glueGrDb.load() / 6.0f) : 0.0f, 16.0f, 4.0f);
        go (top, run ? jlimit (0.0f, 1.0f, (me.topLvlDb.load() + 60.0f) / 45.0f) : 0.0f, 30.0f, 7.0f);
        go (squeeze, run && lit ? jlimit (0.0f, 1.0f, me.gainReductionDb.load() / 6.0f) : 0.0f, 14.0f, 6.0f);
        slosh += dt * (1.5f + 5.0f * lvl[0]);
        switch (m)
        {
            case 0: spectrum (*p, run, dt); break;
            case 3: fly (*p, dt, lit); break;
            case 5:
            {
                const double w = (double) p->after.written.load() - 2.0; const float per = p->after.rate.load() / (float) DuelTap::chunk;
                if (std::abs (w - flow) > 40.0) flow = w; else flow += dt * (run ? per : 0.0) + (w - flow) * jmin (1.0, (double) dt * 3.0);
                for (int k = 0; k < jmax (1, roundToInt (dt * 90.0f)); ++k) { squashAt = (squashAt + 1) % 192; squash[squashAt] = squeeze; }
                fly (*p, dt, lit);
                break;
            }
            default: break;
        }
    }

    /* ---- EQ ---- */
    void spectrum (MasterPlugin& p, bool run, float dt)
    {
        constexpr int order = 12, n = 1 << order;
        if (fft == nullptr) { fft = std::make_unique<dsp::FFT> (order); win.resize ((size_t) n); for (int i = 0; i < n; ++i) win[(size_t) i] = 0.5f - 0.5f * std::cos (6.2831853f * (float) i / (float) n); }
        float now[bands] {};
        if (run)
        {
            std::vector<float> x ((size_t) (2 * n), 0.0f);
            const auto at = p.after.rawAt.load (std::memory_order_acquire);
            for (int i = 0; i < n; ++i) x[(size_t) i] = p.after.raw[(at + (uint32_t) i) % DuelTap::rawSize].load (std::memory_order_relaxed) * win[(size_t) i];
            fft->performFrequencyOnlyForwardTransform (x.data(), true);
            const float hz = p.after.rate.load() / (float) n;
            for (int b = 0; b < bands; ++b)
            {
                const float f0 = 28.0f * std::pow (600.0f, (float) b / bands), f1 = 28.0f * std::pow (600.0f, (float) (b + 1) / bands);
                float v = 0; const int i0 = jmax (1, (int) (f0 / hz)), i1 = jmin (n / 2, jmax (i0 + 1, (int) (f1 / hz) + 1));
                for (int i = i0; i < i1; ++i) v = jmax (v, x[(size_t) i]);
                const float db = Decibels::gainToDecibels (v * 4.0f / (float) n, -120.0f) + 3.5f * std::log2 (f0 / 1000.0f);     /* music falls towards the top: levelled */
                now[b] = jlimit (0.0f, 1.0f, (db + 62.0f) / 56.0f);
            }
        }
        for (int b = 0; b < bands; ++b)
        {
            const float v = 0.25f * now[jmax (0, b - 1)] + 0.5f * now[b] + 0.25f * now[jmin (bands - 1, b + 1)];
            spec[b] += (v - spec[b]) * jmin (1.0f, dt * (v > spec[b] ? 26.0f : 7.0f));
        }
        march += dt * (run ? 7.0f : 1.2f);
        while (march >= 1.0f) { march -= 1.0f; std::memmove (ridge[1], ridge[0], sizeof (float) * bands * (ridges - 1)); std::memcpy (ridge[0], spec, sizeof (spec)); }
    }
    void drawEq (MasterPlugin& p)
    {
        const int w = sheet.w, h = sheet.h; sheet.fade (0.0f);
        const float base = (float) h * 0.94f, far = (float) h * 0.50f;
        std::vector<float> roof ((size_t) w, (float) h + 5.0f);
        for (int k = 0; k < ridges; ++k)
        {
            const float z = (k == 0 ? 0.0f : (float) (k - 1) + march) / (float) (ridges - 1), d = 1.0f / (1.0f + z * 2.4f), near = (d - 0.294f) / 0.706f;
            const float y0 = far + (base - far) * near, hi = (float) h * 0.40f * (0.35f + 0.65f * near), wide = 0.62f + 0.55f * near, a = k == 0 ? 2.0f : 1.05f * near * near + 0.16f;
            const float* r = k == 0 ? spec : ridge[k - 1];
            float last = 0;
            for (int x = 0; x < w; ++x)
            {
                const float u = (((float) x / (float) (w - 1)) - 0.5f) / wide + 0.5f;
                const float v = u < 0 || u > 1 ? 0.0f : lightwave::curve ([r] (int i) { return r[jlimit (0, bands - 1, i)]; }, u * (bands - 1));
                const float y = y0 - v * hi, lim = roof[(size_t) x];
                if (x == 0) last = y;
                const float y1 = jmin (y, last), y2 = jmax (y, last), s = 0.9f + 1.3f * (1.0f - near) * 0.5f;
                for (int j = jmax (0, (int) (y1 - 4)); j < jmin ((float) h, lim); ++j)
                {
                    const float q = (float) j < y1 ? (y1 - (float) j) / s : (float) j > y2 ? ((float) j - y2) / s : 0.0f;
                    if (q > 6 && (float) j > y2) { if (k == 0) sheet.row (j)[x] += 0.09f * v * (1.0f - ((float) j - y) / (float) h); else break; }
                    else sheet.row (j)[x] += a * (0.35f + 0.9f * v) / (1.0f + q * q);
                }
                roof[(size_t) x] = jmin (lim, y1); last = y;
            }
        }
        /* the beam: what LOW END and AIR do */
        const float lo = p.params.lowEnd.load(), hiG = p.params.air.load(), cy = (float) h * 0.24f;
        for (int x = 0; x < w; x += 3) sheet.row ((int) cy)[x] += 0.10f;
        float py = 0;
        for (int x = 0; x < w; ++x)
        {
            const double f = 20.0 * std::pow (1000.0, x / (double) w), lw = 1.0 / (1.0 + std::pow (f / 100.0, 2.0)), hw = std::pow (f / 8000.0, 2.0) / (1.0 + std::pow (f / 8000.0, 2.0));
            double bells = 0; for (int k = 0; k < 3; ++k) { const double o = std::log2 (f / p.params.bellHz[k].load()); bells += p.params.bellDb[k].load() * std::exp (-1.6 * o * o); }      /* (what the assistant set) */
            const float y = cy - (float) (lo * lw + hiG * hw + bells) / 6.5f * (float) h * 0.17f; if (x == 0) py = y;
            const float pulse = 1.0f + 0.8f * std::exp (-0.5f * square ((std::fmod (clock * 55.0f, (float) w * 1.6f) - (float) x) / 14.0f));
            for (int j = jmax (0, (int) jmin (y, py) - 14); j < jmin (h, (int) jmax (y, py) + 15); ++j) { const float d = (float) j < jmin (y, py) ? jmin (y, py) - (float) j : (float) j > jmax (y, py) ? (float) j - jmax (y, py) : 0.0f; sheet.row (j)[x] += pulse * (1.5f / (1.0f + d * d * 0.9f) + 0.16f / (1.0f + d * d * 0.04f)); }
            py = y;
        }
    }

    /* ---- DYNAMICS ---- */
    void drawTubes()
    {
        const int w = sheet.w, h = sheet.h; sheet.fade (0.0f);
        const float bw = (float) w / 3.0f, r = jmin (bw * 0.33f, 26.0f, ((float) h - 26.0f) * 0.22f), y0 = 7.0f, y1 = (float) h - 18.0f, len = y1 - y0;
        for (int b = 0; b < 3; ++b)
        {
            const float cx = bw * ((float) b + 0.5f), lev = lvl[b] * (1.0f - 0.30f * gr[b]), piston = y0 + 6.0f + gr[b] * len * 0.55f;
            const float surf = jmax (piston + 7.0f, y1 - lev * len * 0.86f), speed = 1.0f + (float) b * 0.6f;
            for (int x = jmax (0, (int) (cx - r - 6)); x <= jmin (w - 1, (int) (cx + r + 6)); ++x)
            {
                const float d = ((float) x - cx) / r, ad = std::abs (d);
                const float s = surf + (1.5f + 4.0f * lvl[b]) * (0.6f * std::sin (d * 3.1f + slosh * 2.1f * speed + (float) b) + 0.4f * std::sin (d * 5.7f - slosh * 3.3f * speed));
                for (int y = (int) y0; y <= (int) y1; ++y)
                {
                    /* glass, round at both ends */
                    const float end = (float) y < y0 + r ? (y0 + r - (float) y) / r : (float) y > y1 - r ? ((float) y - y1 + r) / r : 0.0f, rim = std::sqrt (d * d + end * end), wallQ = (rim - 0.96f) * r * 0.8f;
                    float e = 0.55f / (1.0f + wallQ * wallQ) * (d < 0 ? 1.0f : 0.6f) + (rim < 1.0f ? 0.30f * lightwave::quickExp (-square ((d + 0.55f) * 6.5f)) : 0.0f);
                    if (rim < 0.96f)
                    {
                        const float round = std::sqrt (1.0f - rim * rim), dy = (float) y - s;
                        if (dy > 0)      /* the plasma: hot at the surface, turning slowly inside */
                        {
                            const float n = lightwave::quickSin (d * 4.0f + (float) y * 0.075f + slosh * speed * 1.3f) * lightwave::quickSin (d * 2.3f - (float) y * 0.052f - slosh * speed * 0.9f + (float) b);
                            e += round * (0.34f + 0.30f * n * n + 0.95f * lightwave::quickExp (-dy * 0.075f)) * (0.55f + 0.7f * lvl[b]);
                        }
                        e += 1.5f / (1.0f + dy * dy * 0.45f) * (0.25f + 0.75f * lvl[b]);
                        const float dp = (float) y - piston;     /* the piston and the light it presses down with */
                        if (dp <= 0) e += 0.10f + 0.13f * round + ((int) (piston - (float) y) % 7 == 0 ? 0.16f : 0.0f);
                        e += (0.55f + 1.9f * gr[b]) / (1.0f + dp * dp * 0.7f) + (dp > 0 ? 0.55f * gr[b] * round * lightwave::quickExp (-dp * 0.07f) : 0.0f);
                    }
                    sheet.row (y)[x] += e;
                }
            }
            /* it strikes across while the band is held down */
            if (gr[b] > 0.06f && surf - piston > 9.0f)
            {
                float x = cx + (rnd.nextFloat() - 0.5f) * r, y = piston; const int n = 7;
                for (int k = 1; k <= n; ++k) { const float nx = cx + (rnd.nextFloat() - 0.5f) * r * 1.3f, ny = piston + (surf - piston) * (float) k / n; sheet.line (x, y, nx, ny, 0.8f, 1.5f * jmin (1.0f, gr[b] * 2.5f)); x = nx; y = ny; }
            }
        }
    }

    /* ---- GLUE ---- */
    void drawEye()
    {
        const int w = sheet.w, h = sheet.h; const float cx = (float) w * 0.5f, cy = (float) h * 0.5f, R = jmin ((float) w * 0.5f, (float) h * 0.5f) - 9.0f;
        if (fibre.size() != (size_t) (w * h))
        {
            fibre.assign ((size_t) (w * h), 0.0f); radius.assign ((size_t) (w * h), 0.0f);
            Random r2 (91); float th[24], fr[24], ph[24];
            for (int i = 0; i < 24; ++i) { fr[i] = (float) (5 + i * 4 + r2.nextInt (4)); ph[i] = r2.nextFloat() * 6.283f; th[i] = r2.nextFloat() * 2.0f - 1.0f; }
            for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x)
            {
                const float dx = (float) x - cx, dy = (float) y - cy, r = std::sqrt (dx * dx + dy * dy) / R, a = std::atan2 (dy, dx); float v = 0;
                for (int i = 0; i < 24; ++i) v += std::sin (a * fr[i] + ph[i] + r * th[i] * 5.0f) / std::sqrt ((float) i + 2.0f);
                fibre[(size_t) (y * w + x)] = square (jlimit (0.0f, 1.0f, 0.42f + 0.17f * v)); radius[(size_t) (y * w + x)] = r;
            }
        }
        const float look = 0.015f * std::sin (clock * 0.7f) + 0.02f * kick, pupil = jlimit (0.10f, 0.5f, 0.43f - 0.31f * glue + look), grip = 0.55f + 0.9f * glue + 0.35f * kick;
        const float lid = shot ? 0.0f : std::pow (jmax (0.0f, std::sin (clock * 0.37f) - 0.0f), 260.0f);      /* rarely, it blinks */
        const float open = (1.0f - lid) * 1.02f;
        for (int y = 0; y < h; ++y)
        {
            float* e = sheet.row (y); const float v = std::abs ((float) y - cy) / R;
            for (int x = 0; x < w; ++x)
            {
                const size_t k = (size_t) (y * w + x); const float r = radius[k]; float o = 0;
                if (r < 0.80f && v < open)
                {
                    const float q = (r - pupil) * R * 0.34f, edge = (r - 0.76f) * R * 0.42f;
                    if (r > pupil) { const float u = (r - pupil) / (0.78f - pupil); o += grip * (0.10f + 1.35f * fibre[k] * (1.0f - 0.55f * u) + 0.45f * lightwave::quickExp (-u * 5.0f)); if (edge > -4) o *= jlimit (0.0f, 1.0f, -edge * 0.25f); }
                    else o += 0.03f + 1.5f * glue * glue * lightwave::quickExp (-square (r / pupil * 2.1f));         /* deep inside it glows back */
                    o += 0.8f * grip / (1.0f + q * q);
                }
                const float ring = (r - 0.80f) * R * 0.8f; o += 0.5f / (1.0f + ring * ring);
                e[x] = o;
            }
        }
        /* the light in it */
        if (open > 0.6f) { sheet.spot (cx - R * 0.24f, cy - R * 0.29f, R * 0.085f, 1.7f); sheet.spot (cx + R * 0.20f, cy + R * 0.27f, R * 0.04f, 0.5f); }
        /* the scale around it: 0 .. 6 dB, and where it stands */
        for (int i = 0; i <= 60; ++i)
        {
            const float t = (float) i / 60.0f, a = (-0.75f + 1.5f * t) * MathConstants<float>::pi; const bool on = t <= glue && glue > 0.01f, big = i % 10 == 0;
            sheet.line (cx + std::sin (a) * R * (big ? 0.88f : 0.92f), cy - std::cos (a) * R * (big ? 0.88f : 0.92f), cx + std::sin (a) * R * 0.97f, cy - std::cos (a) * R * 0.97f, 0.75f, on ? 1.9f : big ? 0.42f : 0.20f);
        }
        const float a = (-0.75f + 1.5f * glue) * MathConstants<float>::pi; sheet.spot (cx + std::sin (a) * R * 0.945f, cy - std::cos (a) * R * 0.945f, 3.2f, 2.4f);
    }

    /* ---- EXCITER (and what drips in the furnace) ---- */
    void fly (MasterPlugin& p, float dt, bool lit)
    {
        const int w = pw, h = ph; if (w < 10 || h < 10) return;
        const float amount = p.params.exciter.load();
        const float rate = m == 3 ? (lit ? 9.0f + 520.0f * std::sqrt (amount) * top * top : 0.0f) : (lit && squeeze > 0.05f ? 130.0f * squeeze : 0.0f);
        float n = rate * dt; int k = (int) n; if (rnd.nextFloat() < n - (float) k) ++k;
        for (int i = 0; i < k && sparks.size() < 420; ++i)
        {
            if (m == 3)
            {
                const float a = (rnd.nextFloat() - 0.5f) * 1.5f, v = (float) h * (0.35f + 1.15f * rnd.nextFloat() * (0.45f + 0.75f * top)); const float t = 0.5f + rnd.nextFloat() * 0.9f;
                sparks.push_back ({ (float) w * (0.5f + (rnd.nextFloat() - 0.5f) * 0.42f), (float) h * 0.86f, std::sin (a) * v * 0.75f, -std::cos (a) * v, t, t });
            }
            else
            {
                const bool up = rnd.nextBool(); const float t = 0.25f + rnd.nextFloat() * 0.55f;
                sparks.push_back ({ (float) w * (0.45f + 0.55f * rnd.nextFloat()), up ? 13.0f : (float) h - 13.0f, -20.0f - 60.0f * rnd.nextFloat(), (up ? 1.0f : -1.0f) * (10.0f + 60.0f * rnd.nextFloat()), t, t });
            }
        }
        for (auto& s : sparks)
        {
            s.x += s.vx * dt; s.y += s.vy * dt; s.life -= dt;
            if (m == 3) { s.vy += (float) h * 0.85f * dt; s.vx += std::sin (s.y * 0.06f + clock * 2.0f + s.born * 9.0f) * 60.0f * dt; } else s.vy += 90.0f * dt;
        }
        sparks.erase (std::remove_if (sparks.begin(), sparks.end(), [h] (const Spark& s) { return s.life <= 0 || s.y > (float) h + 4; }), sparks.end());
        if (m == 3)
        {
            /* the light stays in the air for a while */
            sheet.size (w, h); sheet.fade (std::exp (-dt * 9.0f));
            for (auto& s : sparks) { const float b = s.life / s.born; sheet.line (s.x, s.y, s.x - s.vx * dt, s.y - s.vy * dt, 0.85f + 0.6f * b, 1.25f * b * (0.5f + 0.5f * rnd.nextFloat())); }
        }
    }
    void drawSparks (MasterPlugin& p)
    {
        const int w = sheet.w, h = sheet.h; const float y = (float) h * 0.88f, hot = 0.35f + 0.6f * p.params.exciter.load() + 1.1f * top;
        out.size (w, h); out.e = sheet.e;
        for (int x = 0; x < w; ++x)      /* the wire */
        {
            const float u = ((float) x - (float) w * 0.5f) / ((float) w * 0.36f), a = std::exp (-u * u * u * u), yy = y + 1.2f * std::sin ((float) x * 0.9f) * a;
            for (int j = 0; j < h; ++j) { const float d = (float) j - yy; const float up = d < 0 ? 0.13f * lightwave::quickExp (d / ((float) h * 0.30f)) : 0.0f; out.row (j)[x] += a * hot * (1.5f / (1.0f + d * d * 0.55f) + up); }
        }
        for (float u : { 0.12f, 0.88f }) out.line ((float) w * u, y, (float) w * u, (float) h - 3.0f, 1.4f, 0.5f);
    }

    /* ---- WIDTH ---- */
    void drawCloud (MasterPlugin& p, float level)
    {
        auto& me = p.meters; const int w = sheet.w, h = sheet.h; const float cx = (float) w * 0.5f, by = (float) h - 9.0f, k = jmin ((float) w * 0.62f, (float) h * 0.98f);
        sheet.fade (0.82f);
        const int pos = me.scopePos.load(); float lx = 0, ly = 0;
        if (level > 0.01f)
            for (int i = 0; i < MasterMeters::scopeN; ++i)
            {
                const int j = (pos + i) % MasterMeters::scopeN; const float L = me.scopeL[(size_t) j].load(), R = me.scopeR[(size_t) j].load();
                const float side = (L - R) * 0.7f, mid = std::abs (L + R) * 0.7f, len = std::hypot (side, mid) + 1.0e-5f, z = std::pow (jmin (1.0f, len), 0.55f) / len;     /* quiet parts are pulled out */
                const float x = cx + side * z * k, y = by - mid * z * k * 0.93f;
                if (i > 0) { const float d = std::hypot (x - lx, y - ly); if (d < 60.0f) sheet.line (lx, ly, x, y, 1.0f, 0.05f + 0.60f / (3.0f + d)); }
                sheet.spot (x, y, 1.8f, 0.20f); lx = x; ly = y;
            }
        out.size (w, h); for (size_t i = 0; i < out.e.size(); ++i) { const float v = sheet.e[i]; out.e[i] = 1.9f * v / (1.0f + 0.62f * v); }     /* (a mono song is a pillar, not a hole in the picture) */
        /* the opening WIDTH allows, and the bass that stays in the middle */
        const float a = jlimit (0.03f, 1.25f, p.params.width.load() * 0.62f), breathe = 0.85f + 0.15f * std::sin (clock * 1.3f);
        for (float sgn : { -1.0f, 1.0f }) { const float ex = cx + sgn * std::sin (a) * k, ey = by - std::cos (a) * k; for (int i = 0; i < 40; ++i) { const float t = (float) i / 39.0f; out.spot (cx + (ex - cx) * t, by + (ey - by) * t, 1.3f, 0.62f * breathe * (1.0f - 0.7f * t)); } }
        for (int j = 1; j <= 3; ++j) for (int i = 0; i <= 60; ++i) { const float an = -a + 2.0f * a * (float) i / 60.0f, r = k * (float) j / 3.2f; out.spot (cx + std::sin (an) * r, by - std::cos (an) * r, 0.8f, 0.17f); }
        for (int y = 4; y < (int) by; ++y) { const float t = (by - (float) y) / by; for (int x = jmax (0, (int) cx - 12); x < jmin (w, (int) cx + 13); ++x) { const float d = ((float) x - cx); out.row (y)[x] += (0.25f + 1.4f * lvl[0]) * (1.0f - t * 0.85f) * (0.7f / (1.0f + d * d * 0.8f)); } }
        out.spot (cx, by, 4.0f, 0.9f + lvl[0]);
    }

    /* ---- MAXIMIZER ---- */
    void drawFurnace (MasterPlugin& p)
    {
        const int w = sheet.w, h = sheet.h; const float mid = (float) h * 0.5f, plate = 11.0f, amp = mid - plate, ceil = jmax (0.1f, Decibels::decibelsToGain (p.params.ceilingDb.load()));
        std::vector<float> col ((size_t) h); const double newest = (double) p.after.written.load() - 1.0;
        auto one = [&p] (float DuelTap::Step::* what, int i) { return p.after.get (jmax (0, i)).*what; };
        auto at = [&one] (float DuelTap::Step::* what) { return [&one, what] (int i) { return 0.10f * (one (what, i - 2) + one (what, i + 2)) + 0.24f * (one (what, i - 1) + one (what, i + 1)) + 0.32f * one (what, i); }; };
        float was = 0, lean = 0;
        for (int x = 0; x < w; ++x)
        {
            const float back = (float) (w - 1 - x), idx = (float) jmax (0.0, newest - flow) + back / 1.6f, age = back / (float) w;
            const float pk = lightwave::curve (at (&DuelTap::Step::peak), idx) / ceil, lo = lightwave::curve (at (&DuelTap::Step::low), idx) / ceil, hi = lightwave::curve (at (&DuelTap::Step::high), idx) / ceil;
            lightwave::Moment mo; mo.centre = mid; mo.a = mo.b = 0.4f + jmin (1.02f, std::pow (pk, 0.85f)) * amp; mo.body = lo * amp * 0.8f; mo.core = 1.0f + hi * amp * 0.5f; mo.blur = 1.2f + age * age * 5.0f; mo.gain = 1.05f - 0.6f * age;
            mo.twist = (float) std::fmod ((flow - (double) back / 1.6) * 0.075, 6.283185307); mo.thread = 0.5f; mo.turn = 0.075f / 1.6f; lean = 0.6f * lean + 0.4f * (x == 0 ? 0.0f : jmin (4.0f, std::abs (mo.a - was))); mo.lean = lean; was = mo.a;
            lightwave::across (col.data(), h, mo);
            const float sq = lightwave::curve ([this] (int i) { float v = 0; for (int k = -3; k <= 3; ++k) v += squash[(squashAt + 384 - jlimit (0, 191, i + k)) % 192]; return v / 7.0f; }, back * 0.9f), heat = 0.45f + 2.6f * sq * (1.0f - 0.6f * age);
            for (int y = 0; y < h; ++y)
            {
                const float d = jmin (std::abs ((float) y - plate), std::abs ((float) y - ((float) h - plate))), in = (float) y > plate && (float) y < (float) h - plate ? 1.0f : 0.0f;
                sheet.row (y)[x] = col[(size_t) y] * (0.25f + 0.75f * in) + heat / (1.0f + d * d * 0.8f) + sq * (in > 0 ? 0.75f : 0.35f) * lightwave::quickExp (-d * 0.12f) + (in > 0 ? 0.0f : 0.07f);
            }
        }
        for (auto& s : sparks) sheet.line (s.x, s.y, s.x - s.vx * 0.035f, s.y - s.vy * 0.035f, 0.8f, 1.1f * s.life / s.born);
    }

    void draw()
    {
        auto* p = mp(); const int w = pw, h = ph;
        if (p == nullptr || w < 20 || h < 20) return;
        lamp.make (colour); sheet.size (w, h);
        lightwave::Sheet* from = &sheet;
        switch (m)
        {
            case 0: drawEq (*p); break;
            case 1: drawTubes(); break;
            case 2: drawEye(); break;
            case 3: drawSparks (*p); from = &out; break;
            case 4: drawCloud (*p, shot || playing() ? 1.0f : 0.0f); from = &out; break;
            case 5: drawFurnace (*p); break;
            default: break;
        }
        if (! light::now()) { if (from == &sheet && m != 3) sheet.bloom (0.5f); else out.bloom (0.55f); }
        /* off: only the embers are left */
        from->show (im, lamp, 0.13f + 0.87f * power * (0.95f + 0.05f * theme::breath()));
    }

    /* the glass in front of it: curved, a little dusty, a lamp far away in it */
    void makeOverlay()
    {
        const int w = getWidth(), h = getHeight(); if (w < 8 || h < 8) return;
        overlay = Image (Image::ARGB, w, h, true, SoftwareImageType());
        {
            Image::BitmapData d (overlay, Image::BitmapData::readWrite);
            for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x)
            {
                const float u = 2.0f * ((float) x + 0.5f) / (float) w - 1.0f, v = 2.0f * ((float) y + 0.5f) / (float) h - 1.0f;
                const float vig = lightwave::clamp01 (std::pow (std::abs (u), 5.0f) * 0.55f + std::pow (std::abs (v), 5.0f) * 0.55f) + (y % 3 == 0 ? 0.13f : 0.0f);
                const float s = (u * 0.55f + v + 0.95f) / 0.42f, refl = 0.085f * std::exp (-s * s) * (1.0f - 0.5f * std::abs (u)) + (v < -0.96f ? 0.08f : 0.0f);
                const float a = jmin (1.0f, vig * 0.85f + refl); const uint8 c = (uint8) (a > 0 ? 235.0f * refl : 0.0f);
                reinterpret_cast<PixelARGB*> (d.getPixelPointer (x, y))->set (PixelARGB ((uint8) (a * 255.0f), c, c, (uint8) jmin (255.0f * a, c * 1.05f)));
            }
        }
        { Graphics g (overlay); theme::dust (g, getLocalBounds().toFloat().reduced (3), (uint32) (900 + m), 1.4f); }
        overlay = NativeImageType().convert (overlay);
    }
    lightwave::Beat beat;
};
