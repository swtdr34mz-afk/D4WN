/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* OPEN MASTERING: a window into the mastering room, set into the MASTER channel. Behind the glass the song runs away from the
 * blade to both sides, your mix in sodium light, mastered in cyan - the same light as BEFORE | AFTER in there. While the song
 * plays it is the song; while it rests a slow swell keeps it alive. The blade follows the mouse. */
#pragma once
#include "Theme.h"
#include "LightWave.h"

class MasterGate : public Component
{
public:
    MasterGate() : beat (*this, [this] (double dt) { frame (dt); }) { setInterceptsMouseClicks (false, false); setOpaque (true); beat.most = 30.0; }
    void feed (float level) { live = jmax (live, jlimit (0.0f, 1.0f, level)); }        /* the master's sound right now, 0 .. 1 */
    void hover (bool on, float x) { over = on; mouse = x; }
    void step (float dt)
    {
        clock += dt; const float ease = jmin (1.0f, dt * 7.0f);
        glow += ((over ? 1.0f : 0.0f) - glow) * ease;
        const float to = over ? jlimit (0.12f, 0.88f, mouse / (float) jmax (1, getWidth())) : 0.5f + 0.24f * (float) std::sin (clock * 0.42);
        blade += (to - blade) * jmin (1.0f, dt * (over ? 11.0f : 2.2f));
        for (part += dt * 30.0f; part >= 1.0f; part -= 1.0f)
        {
            songs += ((live > 0.02f ? 1.0f : 0.0f) - songs) * 0.08f;
            at = (at + N - 1) % N; ++total;
            const int p = (int) (total % 18); const float tn = (float) (total % 100000);
            const float hit = p < 2 ? 0.5f + 0.5f * (float) p : std::pow (1.0f - (float) (p - 2) / 16.0f, 1.7f);
            const float rest = 0.16f + 0.40f * hit * (total / 18 % 4 == 2 ? 0.55f : 1.0f) + 0.13f * (0.5f + 0.5f * std::sin (tn * 0.61f)) * (0.5f + 0.5f * std::sin (tn * 0.047f));
            past[at] = live * songs + rest * (1.0f - songs); live *= 0.62f;
        }
    }
    void warm() { for (int i = 0; i < 200; ++i) step (1.0f / 30.0f); }
    void draw()
    {
        using namespace lightwave;
        const auto r = pane(); const float k = dens; const int W = roundToInt ((float) r.getWidth() * k), H = roundToInt ((float) r.getHeight() * k);
        if (W < 24 || H < 16) return;
        lamps[0].make (Colour (0xffff7a1f)); lamps[1].make (Colour (0xff18a8ff));
        sheet.size (W, H); col.resize ((size_t) H);
        const float textH = words (r.getHeight()) * k, floorY = (float) H - textH * 1.5f, mid = floorY * 0.52f, amp = floorY * 0.43f, bx = blade * (float) W;
        const int F = jlimit (4, H, (int) floorY);
        auto get = [this] (int i) { return past[(at + jlimit (0, N - 1, i)) % N]; };
        float was[2] { -1, -1 }, lean[2] {};
        for (int d = 0; d < W; ++d) for (int side = 0; side < 2; ++side)
        {
            const int x = side == 0 ? (int) bx - 1 - d : (int) bx + d;
            if (! isPositiveAndBelow (x, W)) continue;
            const float idx = (float) d / (2.1f * k) + 1.0f - part, age = (float) d / (float) W, v = curve (get, jmax (0.0f, idx));
            /* the same moment twice: as it came, and dense and loud */
            const float a = side == 0 ? 0.62f * v : std::tanh (v * 2.1f) * 0.98f;
            Moment m; m.centre = mid; m.a = m.b = 0.5f + a * amp * (1.0f + 0.10f * glow); m.body = m.a * 0.6f; m.core = (0.8f + a * 1.3f) * k;
            m.blur = (0.75f + age * age * 5.0f) * (0.4f + 0.6f * k); m.gain = (0.95f + 0.45f * glow) * (1.1f - 0.45f * age); m.thread = 0.75f;
            m.twist = (float) std::fmod (((double) total - (double) idx) * 0.16 + clock * 0.5, 6.283185307); m.turn = 0.08f / k;
            lean[side] = 0.6f * lean[side] + 0.4f * (was[side] < 0 ? 0.0f : jmin (4.0f, std::abs (m.a - was[side]))); m.lean = lean[side]; was[side] = m.a;
            across (col.data(), F, m);
            for (int y = 0; y < F; ++y) sheet.row (y)[x] = col[(size_t) y];
        }
        for (int y = F; y < H; ++y)      /* the wet floor under it */
        {
            const float down = (float) (y - F) + 0.5f, fade = 0.30f * std::exp (-down / (float) (H - F) * 1.5f);
            const float* from = sheet.row (jlimit (0, F - 1, (int) std::abs ((float) F - 1.0f - down * 1.5f))); float* to = sheet.row (y);
            const int wob = (int) std::lround ((0.6f + down * 0.10f) * std::sin (down * 0.9f - (float) clock * 3.0f)), cut = (int) bx;
            for (int x = 0; x < W; ++x) to[x] = fade * from[x < cut ? jlimit (0, jmax (0, cut - 1), x + wob) : jlimit (jmin (cut, W - 1), W - 1, x + wob)];
        }
        if (! light::now()) sheet.bloom (0.45f);
        if (im.getWidth() != W || im.getHeight() != H) im = Image (Image::RGB, W, H, true, SoftwareImageType());
        Image::BitmapData d (im, Image::BitmapData::writeOnly);
        const float air = 0.045f + 0.07f * glow + 0.10f * get (0);
        for (int y = 0; y < H; ++y)
        {
            const float* e = sheet.row (y); const float up = y < F ? 0.35f + 0.65f * (float) y / (float) F : 0.9f - 0.6f * (float) (y - F) / (float) jmax (1, H - F);
            for (int x = 0; x < W; ++x)
            {
                const float dx = ((float) x + 0.5f - bx) / k, q = dx * dx;
                const float edge = up * (1.6f / (1.0f + q * 1.6f) + 0.22f / (1.0f + q * 0.02f)) * (0.8f + 0.5f * glow);
                Sheet::put (d, x, y, lamps[dx < 0 ? 0 : 1] (e[x] + air + edge));
            }
        }
    }
    void paint (Graphics& g) override
    {
        const float k = jlimit (1.0f, 2.5f, g.getInternalContext().getPhysicalPixelScaleFactor());      /* sharp on big screens too */
        if (std::abs (k - dens) > 0.01f) { dens = k; frameIm = {}; im = {}; }
        if (im.isNull()) { if (total == 0) warm(); draw(); }
        if (! frameIm.isValid()) makeFrame();
        g.setImageResamplingQuality (Graphics::mediumResamplingQuality);
        const auto r = pane().toFloat();
        g.drawImage (frameIm, getLocalBounds().toFloat());
        g.drawImage (im, r);
        /* the words stand in the light: brightest where the blade is */
        const float dim = 0.93f + 0.07f * glow;
        const Colour warmW (0xffffe6d2), coolW (0xffd6f1ff);
        g.setColour (Colours::black.withAlpha (0.30f)); g.strokePath (text, PathStrokeType (3.6f, PathStrokeType::curved, PathStrokeType::rounded));
        g.setColour (Colours::black.withAlpha (0.45f)); g.strokePath (text, PathStrokeType (1.6f, PathStrokeType::curved, PathStrokeType::rounded));
        ColourGradient ink (warmW.withMultipliedBrightness (dim), r.getX(), 0, coolW.withMultipliedBrightness (dim), r.getRight(), 0, false);
        const double b = jlimit (0.02, 0.98, (double) blade);
        ink.addColour (jmax (0.01, b - 0.16), warmW.withMultipliedBrightness (dim)); ink.addColour (b, Colours::white); ink.addColour (jmin (0.99, b + 0.16), coolW.withMultipliedBrightness (dim));
        g.setGradientFill (ink); g.fillPath (text);
        g.drawImage (glassIm, r);
        /* the light catches the inner edge of the frame */
        ColourGradient rim (Colour (0xffff8a3a).withAlpha (0.35f + 0.45f * glow), r.getX(), 0, Colour (0xff3ab4ff).withAlpha (0.35f + 0.45f * glow), r.getRight(), 0, false);
        rim.addColour (b, Colours::white.withAlpha (0.55f + 0.4f * glow));
        g.setGradientFill (rim); g.drawRect (r.expanded (1.0f), 1.0f);
    }
    void resized() override { im = {}; frameIm = {}; glassIm = {}; }
    float brightness() const { if (im.isNull()) return 0; Image::BitmapData d (im, Image::BitmapData::readOnly); double b = 0; for (int y = 0; y < d.height; ++y) for (int x = 0; x < d.width; ++x) b += d.getPixelColour (x, y).getBrightness(); return (float) (b / jmax (1, d.width * d.height)); }
    float bladeAt() const { return blade; }

private:
    Rectangle<int> pane() const { return getLocalBounds().reduced (4); }
    static float words (int h) { return h >= 44 ? 11.5f : 10.0f; }       /* how high the letters stand */
    void makeFrame()
    {
        const int w = getWidth(), h = getHeight(); if (w < 24 || h < 16) return;
        const auto p = pane();
        frameIm = Image (Image::RGB, roundToInt ((float) w * dens), roundToInt ((float) h * dens), true, SoftwareImageType());
        {
            Graphics g (frameIm); g.addTransform (AffineTransform::scale ((float) frameIm.getWidth() / (float) w, (float) frameIm.getHeight() / (float) h)); auto r = getLocalBounds().toFloat();
            g.fillAll (theme::dark (0xff06080a));
            Path body; body.addRoundedRectangle (r.reduced (0.5f), 3.0f);
            g.setGradientFill (ColourGradient (theme::dark (0xff343a41), 0, 0, theme::dark (0xff12151a), 0, r.getBottom(), false)); g.fillPath (body);
            Random rnd (77); for (int i = 0; i < w * h / 5; ++i) { g.setColour ((rnd.nextBool() ? Colours::white : Colours::black).withAlpha (0.05f)); g.fillRect (rnd.nextInt (w), rnd.nextInt (h), 1, 1); }     /* powder coat */
            g.setColour (Colours::white.withAlpha (0.16f)); g.fillRect (3.0f, 1.0f, r.getWidth() - 6.0f, 1.0f);
            for (int i = 0; i < 3; ++i) { g.setColour (Colours::black.withAlpha (0.30f + 0.25f * (float) (2 - i) / 2.0f)); g.drawRect (p.toFloat().expanded (1.0f + (float) i * 0.8f), 1.0f); }
        }
        glassIm = Image (Image::ARGB, roundToInt ((float) p.getWidth() * dens), roundToInt ((float) p.getHeight() * dens), true, SoftwareImageType());
        {
            Image::BitmapData d (glassIm, Image::BitmapData::readWrite);
            for (int y = 0; y < d.height; ++y) for (int x = 0; x < d.width; ++x)
            {
                const float u = 2.0f * ((float) x + 0.5f) / (float) d.width - 1.0f, v = 2.0f * ((float) y + 0.5f) / (float) d.height - 1.0f;
                const float vig = lightwave::clamp01 (std::pow (std::abs (u), 9.0f) * 0.55f + std::pow (std::abs (v), 5.0f) * 0.45f);
                const float s = (u * 0.9f + v + 0.75f) / 0.40f, refl = 0.10f * std::exp (-s * s) + 0.05f * lightwave::clamp01 (-v * 1.4f - 0.4f);
                const float a = jmin (1.0f, vig * 0.8f + refl); const uint8 c = (uint8) (235.0f * refl);
                reinterpret_cast<PixelARGB*> (d.getPixelPointer (x, y))->set (PixelARGB ((uint8) (a * 255.0f), c, c, c));
            }
        }
        { Graphics g (glassIm); g.addTransform (AffineTransform::scale (dens)); theme::dust (g, p.toFloat().withZeroOrigin().reduced (2), 4711u, 0.8f); }
        frameIm = NativeImageType().convert (frameIm); glassIm = NativeImageType().convert (glassIm);
        const float th = words (p.getHeight());
        GlyphArrangement ga; ga.addLineOfText (theme::font (20.0f, true), "OPEN MASTERING", 0, 0); text.clear(); ga.createPath (text);
        const auto b = text.getBounds();
        const float k = jmin (th / b.getHeight(), ((float) p.getWidth() - 14.0f) / b.getWidth());
        text.applyTransform (AffineTransform::translation (-b.getCentreX(), -b.getCentreY()).scaled (k).translated (p.toFloat().getCentreX(), (float) p.getBottom() - th * 0.98f));
    }
    void frame (double dt)
    {
        if (! isShowing()) return;
        const bool song = live > 0.004f || songs > 0.05f;
        if (! song && ! over && glow < 0.01f)
        {
            if (light::now() || ! Process::isForegroundProcess()) return;      /* nobody looks: no work for the computer */
            if ((held += dt) < 0.045) return;
            dt = held;
        }
        held = 0; step ((float) dt); draw(); repaint();
    }
    static constexpr int N = 256; float past[N] {}; int at = 0; int64 total = 0;
    float live = 0, songs = 0, part = 0, glow = 0, blade = 0.5f, mouse = 0, dens = 1; bool over = false; double clock = 0, held = 0;
    lightwave::Lamp lamps[2]; lightwave::Sheet sheet; std::vector<float> col; Image im, frameIm, glassIm; Path text;
    lightwave::Beat beat;
};
