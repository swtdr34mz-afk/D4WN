/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* The picture of the start screen: the D4WN sign of the homepage over a wet street at 4 in the morning. The loading bar is the
 * horizon: the further it gets, the more the sky behind the towers turns to dawn. The sign comes together out of torn lines,
 * its 4 strikes like an old tube, now and then the signal tears - and at the end the whole window does.
 *
 * Only a picture: render (image, seconds, how far it is, what it does right now). The same seconds give the same picture. No window,
 * no engine: StartScreen.h draws it on a thread of its own. Worked out in bytes, the rows shared out over a few cores. */
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <atomic>
#include <cmath>
#include <condition_variable>
#include <functional>
#include <mutex>
#include <thread>
#include <vector>

class StartPicture
{
public:
    static constexpr float DW = 1120, DH = 456;                         /* with the room around the window that the torn lines need */
    static constexpr float MX = 40, MY = 24;                            /* that room */
    static constexpr double length = 4.6, goAt = 4.15;                  /* seconds; from goAt on it falls apart */
    struct Fonts { juce::Typeface::Ptr mono, bold, big; };

    StartPicture (Fonts f, float pixelScale, juce::String versionText, bool calmLights, int seedToUse) : fonts (std::move (f)), sc (pixelScale), version (std::move (versionText)), calm (calmLights), seed (seedToUse)
    {
        W = juce::roundToInt (DW * sc); H = juce::roundToInt (DH * sc);
        for (int k = 0; k < 3; ++k) sky[k] = street (k);
        frame = window(); edge = rim();
        sign = letters(); four = theFour(); tube = darkTube(); hud = marks();
        burn = blurred (four, 17.0f, 1.5f);
        together();
        juce::Random r (4);
        for (auto& g : grain) g = (juce::int8) (r.nextInt (7) - 3);
        for (auto& d : drops) d = { r.nextFloat(), r.nextFloat(), 0.5f + r.nextFloat(), r.nextFloat() };
        out.resize ((size_t) (W * H * 4)); shiftWin.assign ((size_t) H, 0); shiftSig.assign ((size_t) H, 0); split.assign ((size_t) H, 0); seen.assign ((size_t) H, 1.0f);
    }
    int width() const { return W; }
    int height() const { return H; }

    /* p: 0..1 how far. done < 0: still going on; else the seconds since the end began */
    void render (juce::Image& im, double t, float p, const juce::String& line, double done = -1.0)
    {
        if (im.getWidth() != W || im.getHeight() != H || im.getFormat() != juce::Image::ARGB) im = juce::Image (juce::Image::ARGB, W, H, true, juce::SoftwareImageType());
        glitch (t, done);
        picture (t, p, line, done);
        put (im, t, done);
    }

    /* how the 4 burns: dead, a few tries, then steady - and a flicker now and then */
    float tubeLight (double t) const
    {
        if (calm) return smooth ((float) ((t - 0.9) / 0.6));
        if (t < 1.28) return 0.0f;
        static const float tries[][2] = { { 1.28f, 0.9f }, { 1.33f, 0.0f }, { 1.46f, 0.55f }, { 1.50f, 0.1f }, { 1.58f, 1.0f }, { 1.62f, 0.15f }, { 1.72f, 0.8f }, { 1.75f, 0.35f }, { 1.82f, 1.25f }, { 1.90f, 1.0f },
                                          { 2.96f, 0.3f }, { 3.0f, 1.0f }, { 3.05f, 0.2f }, { 3.09f, 1.0f } };
        float v = 0; for (auto& s : tries) if (t >= s[0]) v = s[1];
        return v;
    }

private:
    Fonts fonts; float sc; juce::String version; bool calm; int seed, W = 0, H = 0;
    juce::Image sky[3], frame, edge, sign, four, tube, hud, burn, cover, words; juce::String wordsAre;
    std::array<juce::int8, 65536> grain {};
    struct Drop { float x, y, z, a; }; std::array<Drop, 260> drops {};
    std::vector<juce::uint8> out; std::vector<int> shiftWin, shiftSig, split; std::vector<float> seen;
    static constexpr float HY = 356;                                    /* the horizon = the loading bar */
    static constexpr float BX = MX + 56, BW = DW - 2 * (MX + 56), SX = 556;
    static constexpr int RGB[3] = { juce::PixelARGB::indexR, juce::PixelARGB::indexG, juce::PixelARGB::indexB };
    static juce::Rectangle<float> win() { return { MX, MY, DW - 2 * MX, DH - 2 * MY }; }
    static float smooth (float x) { x = juce::jlimit (0.0f, 1.0f, x); return x * x * (3.0f - 2.0f * x); }
    static juce::uint32 hash (juce::uint32 x) { x ^= x >> 16; x *= 0x7feb352d; x ^= x >> 15; x *= 0x846ca68b; return x ^ (x >> 16); }
    float rnd (int a, int b) const { return (float) (hash ((juce::uint32) (a * 7919 + b * 104729 + seed * 31)) & 0xffff) / 65535.0f; }
    juce::Image blank() const { return juce::Image (juce::Image::ARGB, W, H, true, juce::SoftwareImageType()); }
    juce::Font font (const juce::Typeface::Ptr& t, float h, float spacing = 0) const { return juce::Font (juce::FontOptions (t).withHeight (h)).withExtraKerningFactor (spacing); }

    /* ------------------------------------------------------------------------------ the sign, line by line as on the homepage --- */
    static constexpr float LS = 1.36f;                                  /* the sign's size */
    static juce::AffineTransform place()
    {
        return juce::AffineTransform::shear (-0.17633f, 0).scaled (LS).translated (DW * 0.5f - 280.0f * LS + 12.0f, 168.0f);
    }
    static juce::Path strokes (int which)
    {
        juce::Path p; auto add = [&p] (const char* d, float dx) { auto q = juce::Drawable::parseSVGPath (d); q.applyTransform (juce::AffineTransform::translation (dx, 0)); p.addPath (q); };
        if (which == 0) { add ("M-14 12H86L112 38V66L86 92H12V30", 0); add ("M-14 12H16M4 12L22 92L54 40L86 92L104 12M92 12H118", 290); add ("M12 92V12L92 90V12M80 12H112M-2 92H26", 448); }
        else add ("M76 100V4L12 72H112", 146);
        return p;
    }
    static juce::Path stroked (const juce::Path& p, float w, bool round)
    {
        juce::Path o; juce::PathStrokeType s (w, round ? juce::PathStrokeType::curved : juce::PathStrokeType::mitered, round ? juce::PathStrokeType::rounded : juce::PathStrokeType::butt);
        s.createStrokedPath (o, p, {}, 4.0f); return o;
    }
    juce::Image theFour() const
    {
        auto im = blank(); juce::Graphics g (im);
        const auto f = strokes (1);
        for (auto [w, c] : { std::pair (7.4f, 0xffff34cfu), std::pair (4.4f, 0xffff96eau), std::pair (2.0f, 0xfffff6feu) }) { g.setColour (juce::Colour (c)); g.fillPath (stroked (f, w, true), place().scaled (sc)); }
        return im;
    }
    /* D, W, N layer by layer as on the homepage (the SVG in its index.html): a shadow in cyan on the left and one in magenta on the
       right, their light, then the mint face with its dark lines. The face is cut, and what shines through the cuts and stands out at
       its points are the shadows. Behind it black, as there: the street would change the colours */
    juce::Image letters() const
    {
        const auto to = place().scaled (sc); const auto shape = stroked (strokes (0), 24.0f, false);
        auto drawn = [&] (float dx) { auto im = blank(); juce::Graphics g (im); g.setColour (juce::Colours::white); g.fillPath (shape, juce::AffineTransform::translation (dx, 0).followedBy (to)); return im; };
        const auto here = drawn (0), left = drawn (-4), right = drawn (4), light = blurred (here, 12.7f, 1.0f);
        auto face = blank(), paint = blank();
        {
            juce::Graphics g (face); { juce::Path p; p.addRectangle (-200, 4, 1000, 96); g.saveState(); g.reduceClipRegion (p, to); g.setColour (juce::Colours::white); g.fillPath (shape, to); g.restoreState(); }
            g.addTransform (to); g.setColour (juce::Colours::black);
            for (auto [x0, x1, y] : { std::tuple (-20.0f, 130.0f, 50.0f), std::tuple (300.0f, 420.0f, 30.0f), std::tuple (460.0f, 580.0f, 66.0f) }) g.fillRect (x0, y - 1.75f, x1 - x0, 3.5f);
            for (auto [x0, y0, x1, y1] : { std::tuple (40.f, -10.f, 20.f, 120.f), std::tuple (330.f, -10.f, 320.f, 120.f), std::tuple (500.f, -10.f, 488.f, 120.f) }) g.drawLine (x0, y0, x1, y1, 3.5f);
        }
        { juce::Graphics g (paint); g.fillAll (juce::Colour (0xffb8f9fc)); g.addTransform (to); g.setColour (juce::Colours::black.withAlpha (0.55f)); for (float y = -12; y < 108; y += 4) g.fillRect (-200.0f, y, 1000.0f, 1.4f); }
        auto im = blank(); juce::Image::BitmapData o (im, juce::Image::BitmapData::writeOnly);
        const juce::Image::BitmapData L (left, juce::Image::BitmapData::readOnly), R (right, juce::Image::BitmapData::readOnly), G (light, juce::Image::BitmapData::readOnly), F (face, juce::Image::BitmapData::readOnly), P (paint, juce::Image::BitmapData::readOnly);
        for (int y = juce::jmax (0, (int) (90 * sc)); y < juce::jmin (H, (int) (HY * sc)); ++y) for (int x = 0; x < W; ++x)
        {
            auto at = [x, y] (const juce::Image::BitmapData& d) { return (float) reinterpret_cast<const juce::PixelARGB*> (d.getPixelPointer (x, y))->getRed() / 255.0f; };
            const float l = at (L), r = at (R); float a = 1.0f - (1.0f - l) * (1.0f - r), v[3] = { 0, 0, 0 };
            auto over = [&] (float k, float red, float green, float blue) { const float q[3] = { red, green, blue }; for (int n = 0; n < 3; ++n) v[n] = v[n] * (1.0f - k) + q[n] * k; a = a * (1.0f - k) + k; };
            over (0.35f * l, 0, 229, 255); over (0.30f * r, 255, 43, 214); over (0.55f * at (G), 54, 224, 255);
            const auto* p = reinterpret_cast<const juce::PixelARGB*> (P.getPixelPointer (x, y)); over (at (F), p->getRed(), p->getGreen(), p->getBlue());
            reinterpret_cast<juce::PixelARGB*> (o.getPixelPointer (x, y))->setARGB ((juce::uint8) juce::roundToInt (a * 255.0f), (juce::uint8) juce::roundToInt (v[0]), (juce::uint8) juce::roundToInt (v[1]), (juce::uint8) juce::roundToInt (v[2]));
        }
        return im;
    }
    juce::Image darkTube() const        /* the 4 as glass, with its holders and its two wires */
    {
        auto im = blank(); juce::Graphics g (im); g.addTransform (place().scaled (sc));
        auto wire = [&g] (const char* d) { auto p = juce::Drawable::parseSVGPath (d); g.setColour (juce::Colour (0xff1b1519)); g.strokePath (p, juce::PathStrokeType (2.2f), juce::AffineTransform::translation (146, 0)); };
        wire ("M76 100C78 112 92 118 100 126"); wire ("M112 72C124 74 130 86 134 98");
        const auto f = strokes (1);
        g.setColour (juce::Colour (0xff2a1d26)); g.fillPath (stroked (f, 7.8f, true));
        g.setColour (juce::Colour (0xff6d5063)); g.fillPath (stroked (f, 1.3f, true), juce::AffineTransform::translation (-1.2f, -1.6f));
        fittings (g);
        return im;
    }
    static void fittings (juce::Graphics& g)      /* its two caps and four holders: they stand in front of the light */
    {
        g.setColour (juce::Colour (0xff151015)); g.fillRoundedRectangle (218, 96, 8, 9, 1.5f); g.fillRoundedRectangle (254, 68, 9, 8, 1.5f);
        g.setColour (juce::Colour (0xbf8a8f96)); g.fillRoundedRectangle (219, 38, 6, 2.4f, 1); g.fillRoundedRectangle (204, 70.8f, 2.4f, 6, 1); g.fillRoundedRectangle (238, 70.8f, 2.4f, 6, 1);
        juce::Path p; p.addRoundedRectangle (186.0f, 35.0f, 6.0f, 2.4f, 1.0f); g.fillPath (p, juce::AffineTransform::rotation (-0.8203f, 189, 36));
    }
    juce::Image marks() const           /* the small signs around it */
    {
        auto im = blank(); juce::Graphics g (im); g.addTransform (juce::AffineTransform::scale (sc));
        const auto r = win().reduced (26, 24);
        g.setColour (juce::Colours::white.withAlpha (0.55f));
        for (int i = 0; i < 2; ++i)
        {
            const float x = i % 2 == 0 ? r.getX() : r.getRight(), y = i < 2 ? r.getY() : r.getBottom(), dx = i % 2 == 0 ? 1.0f : -1.0f, dy = i < 2 ? 1.0f : -1.0f;
            g.fillRect (juce::Rectangle<float> (juce::Point<float> (x, y), juce::Point<float> (x + 18 * dx, y + 1.6f * dy))); g.fillRect (juce::Rectangle<float> (juce::Point<float> (x, y), juce::Point<float> (x + 1.6f * dx, y + 18 * dy)));
        }
        g.setColour (juce::Colour (0xff00e5ff)); g.fillRect (r.getX() + 30, r.getY() + 1, 118.0f, 6.0f);
        g.setColour (juce::Colour (0xffff2bd6)); g.fillRect (r.getX() + 154, r.getY() + 1, 56.0f, 6.0f);
        g.setColour (juce::Colours::white.withAlpha (0.62f)); g.setFont (font (fonts.mono, 12.0f, 0.16f));
        g.drawText ("SWTDR34MZ // DIGITAL AUDIO WORKSTATION // 04:00", juce::Rectangle<float> (r.getRight() - 560, r.getY() - 4, 530, 16), juce::Justification::centredRight);
        g.setColour (juce::Colours::white.withAlpha (0.14f));
        const juce::Point<float> c (DW * 0.5f, 236);
        g.drawEllipse (juce::Rectangle<float> (300, 300).withCentre (c), 1.0f);
        { juce::Path d, e; d.addEllipse (juce::Rectangle<float> (336, 336).withCentre (c)); const float dash[] = { 2.0f, 11.0f }; juce::PathStrokeType (1.6f).createDashedStroke (e, d, dash, 2); g.setColour (juce::Colours::white.withAlpha (0.2f)); g.fillPath (e); }
        g.setColour (juce::Colours::white.withAlpha (0.27f)); g.fillRect (r.getX(), 235.5f, 64.0f, 1.4f); g.fillRect (r.getRight() - 64, 235.5f, 64.0f, 1.4f);
        /* D-A-WN, upright beside it */
        static const char* kana[] = { "M696 122 596 164C635 219 652 250 684 319L787 274C765 229 726 167 696 122ZM833 65 734 111C773 164 792 192 827 261L927 212C905 168 864 108 833 65ZM271 795C271 836 266 903 259 946H449C444 901 438 822 438 795V538C544 576 681 629 782 681L851 512C767 471 573 400 438 361V224C438 176 444 132 448 94H259C267 132 271 184 271 224C271 309 271 707 271 795Z",
                                      "M600 86H409C412 127 415 202 415 259C415 401 415 691 415 790C415 831 410 887 409 913H600C598 884 593 835 593 790C593 692 593 402 593 259C593 210 597 126 600 86Z",
                                      "M249 104 134 227C206 278 332 388 385 446L509 319C449 255 318 151 249 104ZM101 768 204 928C330 908 460 856 562 796C729 698 871 559 951 417L857 246C790 387 655 542 475 646C377 703 248 748 101 768Z" };
        g.setColour (juce::Colour (0xffff2bd6));
        for (int i = 0; i < 3; ++i) g.fillPath (juce::Drawable::parseSVGPath (kana[i]), juce::AffineTransform::scale (0.030f).translated (r.getRight() - 32, 78.0f + (float) i * 34.0f));
        return im;
    }

    /* --------------------------------------------------------------------------------- the street --- */
    juce::Image street (int key) const  /* 0: deep night, 1: the first light, 2: dawn */
    {
        auto im = blank(); juce::Graphics g (im); g.addTransform (juce::AffineTransform::scale (sc));
        const float k = (float) key * 0.5f; g.fillAll (juce::Colour (0xff010203));
        juce::ColourGradient cg (juce::Colour (0xff0a3a40).withAlpha (0.20f + 0.30f * k), DW * 0.5f, 250, juce::Colour (0x000a3a40), DW * 0.5f + 520, 250, true);
        g.setGradientFill (cg); g.fillAll();
        return im;
    }
    juce::Image window() const          /* its shape: two corners cut off */
    {
        auto im = blank(); juce::Graphics g (im); g.addTransform (juce::AffineTransform::scale (sc)); g.setColour (juce::Colours::white); g.fillPath (shape()); return im;
    }
    juce::Image rim() const             /* its edge catches a little light, more of it near the horizon */
    {
        auto im = blank(); juce::Graphics g (im); g.addTransform (juce::AffineTransform::scale (sc));
        juce::ColourGradient cg (juce::Colours::white.withAlpha (0.26f), 0, MY, juce::Colours::white.withAlpha (0.10f), 0, DH - MY, false); cg.addColour (0.70, juce::Colour (0xff36e0ff).withAlpha (0.35f)); cg.addColour (0.5, juce::Colours::white.withAlpha (0.14f));
        g.setGradientFill (cg); g.strokePath (shape(), juce::PathStrokeType (2.0f)); return im;
    }
    static juce::Path shape()
    {
        const auto r = win(); const float c = 22; juce::Path p;
        p.startNewSubPath (r.getX(), r.getY()); p.lineTo (r.getRight() - c, r.getY()); p.lineTo (r.getRight(), r.getY() + c); p.lineTo (r.getRight(), r.getBottom());
        p.lineTo (r.getX() + c, r.getBottom()); p.lineTo (r.getX(), r.getBottom() - c); p.closeSubPath(); return p;
    }
    /* light around it, without corners: three box blurs on a small copy */
    juce::Image blurred (const juce::Image& src, float radius, float gain) const
    {
        const int q = 4, w = (W + q - 1) / q, h = (H + q - 1) / q, r = juce::jmax (1, juce::roundToInt (radius * sc / (float) q));
        std::vector<float> a ((size_t) (w * h * 3), 0.0f), b (a.size());
        { juce::Image::BitmapData s (src, juce::Image::BitmapData::readOnly);
          for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) { const auto* p = reinterpret_cast<const juce::PixelARGB*> (s.getPixelPointer (x, y)); float* o = a.data() + (size_t) ((y / q * w + x / q) * 3); o[0] += p->getRed(); o[1] += p->getGreen(); o[2] += p->getBlue(); } }
        for (int pass = 0; pass < 3; ++pass)
        {
            const float n = 1.0f / (float) (2 * r + 1);
            for (int y = 0; y < h; ++y) for (int c = 0; c < 3; ++c) { float s = 0; auto at = [&] (int x) { return x < 0 || x >= w ? 0.0f : a[(size_t) ((y * w + x) * 3 + c)]; }; for (int x = -r; x < r; ++x) s += at (x); for (int x = 0; x < w; ++x) { s += at (x + r); b[(size_t) ((y * w + x) * 3 + c)] = s * n; s -= at (x - r); } }
            for (int x = 0; x < w; ++x) for (int c = 0; c < 3; ++c) { float s = 0; auto at = [&] (int y) { return y < 0 || y >= h ? 0.0f : b[(size_t) ((y * w + x) * 3 + c)]; }; for (int y = -r; y < r; ++y) s += at (y); for (int y = 0; y < h; ++y) { s += at (y + r); a[(size_t) ((y * w + x) * 3 + c)] = s * n; s -= at (y - r); } }
        }
        auto im = blank(); juce::Image::BitmapData d (im, juce::Image::BitmapData::writeOnly); const float k = gain / (float) (q * q);
        for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x)
        {
            const float fx = juce::jlimit (0.0f, (float) w - 1.001f, ((float) x + 0.5f) / (float) q - 0.5f), fy = juce::jlimit (0.0f, (float) h - 1.001f, ((float) y + 0.5f) / (float) q - 0.5f); const int i = (int) fx, j = (int) fy; const float u = fx - (float) i, v = fy - (float) j;
            juce::uint8 c[3]; for (int n = 0; n < 3; ++n) { auto at = [&] (int xx, int yy) { return a[(size_t) ((yy * w + xx) * 3 + n)]; }; c[n] = (juce::uint8) juce::jlimit (0.0f, 255.0f, k * ((at (i, j) * (1 - u) + at (i + 1, j) * u) * (1 - v) + (at (i, j + 1) * (1 - u) + at (i + 1, j + 1) * u) * v)); }
            reinterpret_cast<juce::PixelARGB*> (d.getPixelPointer (x, y))->setARGB (255, c[0], c[1], c[2]);
        }
        return im;
    }

    /* what never changes against each other becomes one layer: the dead tube, the letters and the small signs (sign), what
       they cover (cover, the same in all four bytes), the burning 4 with its light (burn) */
    void together()
    {
        cover = blank(); auto front = blank(); { juce::Graphics g (front); g.addTransform (place().scaled (sc)); fittings (g); }
        juce::Image::BitmapData S (sign, juce::Image::BitmapData::readWrite), T (tube, juce::Image::BitmapData::readOnly), U (hud, juce::Image::BitmapData::readOnly), F (four, juce::Image::BitmapData::readOnly), B (burn, juce::Image::BitmapData::readWrite), C (cover, juce::Image::BitmapData::writeOnly); const juce::Image::BitmapData N (front, juce::Image::BitmapData::readOnly);
        for (int y = 0; y < H; ++y)
        {
            auto *s = S.getLinePointer (y), *b = B.getLinePointer (y), *c = C.getLinePointer (y); const auto *d = T.getLinePointer (y), *u = U.getLinePointer (y), *f = F.getLinePointer (y), *o = N.getLinePointer (y);
            for (int x = 0; x < W; ++x, s += 4, b += 4, c += 4, d += 4, u += 4, f += 4, o += 4)
            {
                const int sa = s[juce::PixelARGB::indexA], both = 255 - (255 - sa) * (255 - d[juce::PixelARGB::indexA]) / 255;
                for (int n = 0; n < 4; ++n) { s[n] = add (s[n] + d[n] * (255 - sa) / 255 + u[n]); b[n] = (juce::uint8) (juce::jmin (255, b[n] * (n == RGB[1] ? 110 : 256) / 256 * (255 - f[juce::PixelARGB::indexA]) / 255 + f[n]) * (255 - o[juce::PixelARGB::indexA]) / 255); c[n] = (juce::uint8) both; }
            }
        }
        tube = {}; hud = {}; four = {};
    }

    /* the rows of a picture, shared out: a big window on a big screen is a lot of bytes */
    struct Crew
    {
       #ifndef D4WN_START_CREW
        #define D4WN_START_CREW juce::jlimit (0, 3, (int) std::thread::hardware_concurrency() / 2 - 1)
       #endif
        Crew() { for (int i = D4WN_START_CREW; --i >= 0;) men.emplace_back ([this] { work(); }); }
        ~Crew() { { std::lock_guard<std::mutex> l (m); home = true; } go.notify_all(); for (auto& t : men) t.join(); }
        void rows (int from, int to, const std::function<void (int)>& f)
        {
            if (men.empty() || to - from < 16) { for (int y = from; y < to; ++y) f (y); return; }
            { std::lock_guard<std::mutex> l (m); job = &f; next = from; end = to; busy = (int) men.size(); ++turn; }
            go.notify_all(); share();
            std::unique_lock<std::mutex> l (m); ready.wait (l, [this] { return busy == 0; }); job = nullptr;
        }
    private:
        void share() { for (;;) { const int y = next.fetch_add (8); if (y >= end) return; for (int i = y; i < juce::jmin (end, y + 8); ++i) (*job) (i); } }
        void work()
        {
            for (int mine = 0;;)
            {
                { std::unique_lock<std::mutex> l (m); go.wait (l, [&] { return home || turn != mine; }); if (home) return; mine = turn; }
                share();
                { std::lock_guard<std::mutex> l (m); if (--busy > 0) continue; } ready.notify_one();
            }
        }
        std::vector<std::thread> men; std::mutex m; std::condition_variable go, ready; const std::function<void (int)>* job = nullptr; std::atomic<int> next { 0 }; int end = 0, busy = 0, turn = 0; bool home = false;
    } crew;

    /* ---------------------------------------------------------------------------------- the faults --- */
    void band (std::vector<int>& to, float y0, float y1, float dx) { for (int y = juce::jmax (0, (int) (y0 * sc)); y < juce::jmin (H, (int) (y1 * sc)); ++y) to[(size_t) y] += (int) (dx * sc); }
    void glitch (double t, double done)
    {
        std::fill (shiftWin.begin(), shiftWin.end(), 0); std::fill (shiftSig.begin(), shiftSig.end(), 0); std::fill (split.begin(), split.end(), 0); std::fill (seen.begin(), seen.end(), 1.0f);
        if (calm) return;
        const float top = 130, bottom = 345;
        /* it comes together: lines from both sides, fewer and closer from step to step */
        if (t < 1.25)
        {
            const int step = (int) (t / 0.045); const float far = juce::jmax (0.0f, 1.0f - (float) ((t - 0.22) / 0.95)), near2 = far * far;
            float y = 0; int n = 0;
            while (y < DH)
            {
                const float h = 4.0f + 26.0f * rnd (step / 2, n) * (0.4f + far), v = rnd (step, n + 500);
                const float dx = (rnd (step, n + 900) - 0.5f) * 620.0f * near2 * (rnd (step, n + 1300) < 0.35f + 0.65f * far ? 1.0f : 0.08f);
                for (int r = juce::jmax (0, (int) (y * sc)); r < juce::jmin (H, (int) ((y + h) * sc)); ++r) { shiftSig[(size_t) r] += (int) (dx * sc); split[(size_t) r] = (int) ((2.0f + 16.0f * near2) * sc); seen[(size_t) r] = v < far * 1.1f - 0.05f ? 0.0f : 1.0f - 0.5f * far * rnd (step, n + 1700); }
                y += h; ++n;
            }
        }
        /* small ones, at no beat */
        for (int i = juce::jmax (0, (int) ((t - 1.75) / 0.34)); i < (int) ((t - 1.0) / 0.34); ++i)      /* (it may take longer than planned: they go on) */
        {
            const double at = 1.35 + 0.34 * i + 0.22 * rnd (i, 1), len = 0.05 + 0.08 * rnd (i, 2);
            if (t < at || t > at + len) continue;
            const float y = top + (bottom - top) * rnd (i, 3), h = 5 + 22 * rnd (i, 4), dx = (rnd (i, 5) < 0.5f ? -1.0f : 1.0f) * (6 + 30 * rnd (i, 6));
            band (shiftSig, y, y + h, dx); band (split, y - 6, y + h + 10, 5); if (rnd (i, 7) < 0.5f) band (shiftSig, y + h * 1.6f, y + h * 1.6f + 5, -dx * 1.6f);
        }
        /* the big one: the sign breaks into slabs, stands apart for a moment and jumps back. The window breaks with it */
        if (const double a = t < 7 ? t - 2.42 : std::fmod (t - 2.42, 5.0); a >= 0 && a < 0.46)
        {
            const float open = a < 0.05 ? 0.35f : a < 0.10 ? 1.15f : a < 0.32 ? 1.0f - 0.12f * (float) ((a - 0.1) / 0.22) : a < 0.38 ? 0.3f : a < 0.42 ? -0.12f : 0.05f;
            static const float cut[] = { 0, 60, 128, 176, 204, 219, 251, 287, 330, 372, 398, 452, DH };
            static const float far[] = { 0, 9, -26, 92, -64, 148, -118, 58, -22, 14, -8, 0 };
            for (int i = 0; i < 12; ++i) { band (shiftSig, cut[i], cut[i + 1], far[i] * open); band (shiftWin, cut[i], cut[i + 1], juce::jlimit (-1.0f, 1.0f, far[i] / 60.0f) * 26.0f * open); band (split, cut[i], cut[i + 1], (3.0f + std::abs (far[i]) * 0.10f) * std::abs (open)); }
        }
        if (const double a = t - 3.42; a >= 0 && a < 0.16) { const float k = a < 0.05 ? 1.0f : a < 0.10 ? -0.5f : 0.25f; band (shiftSig, 176, 212, 44 * k); band (shiftSig, 212, 226, -70 * k); band (shiftSig, 262, 290, -30 * k); band (split, 160, 300, 9 * std::abs (k)); band (shiftWin, 212, 226, -18 * k); }
        /* the end: it flies apart line by line */
        if (done >= 0)
        {
            const float k = (float) juce::jlimit (0.0, 1.0, done / 0.42), far = k * k * k; const int step = (int) (done / 0.04);
            float y = 0; int n = 0;
            while (y < DH)
            {
                const float h = 3.0f + 30.0f * rnd (n, 41) * (1.1f - k);
                const float dx = (rnd (n, 43) < 0.5f ? -1.0f : 1.0f) * (0.15f + rnd (n, 47)) * 900.0f * far + (rnd (step, n + 77) - 0.5f) * 90.0f * k;
                band (shiftWin, y, y + h, dx); band (split, y, y + h, 22.0f * k);
                for (int r = juce::jmax (0, (int) (y * sc)); r < juce::jmin (H, (int) ((y + h) * sc)); ++r) seen[(size_t) r] = rnd (step, n + 141) < far * 0.9f ? 0.0f : 1.0f;
                y += h; ++n;
            }
        }
    }

    /* ---------------------------------------------------------------------------------- one picture --- */
    static juce::uint8 add (int a) { return (juce::uint8) juce::jmin (255, a); }
    void picture (double t, float p, const juce::String& line, double done)
    {
        p = juce::jlimit (0.0f, 1.0f, p);
        const float dawn = p * 2.0f; const int k0 = juce::jmin (1, (int) dawn); const int mix = juce::roundToInt ((dawn - (float) k0) * 256.0f);
        text (p, line, t);
        const juce::Image::BitmapData A (sky[k0], juce::Image::BitmapData::readOnly), B (sky[k0 + 1], juce::Image::BitmapData::readOnly), S (sign, juce::Image::BitmapData::readOnly), V (cover, juce::Image::BitmapData::readOnly),
                                      F (burn, juce::Image::BitmapData::readOnly), X (words, juce::Image::BitmapData::readOnly);
        const float hum = calm ? 1.0f : 0.94f + 0.06f * std::sin ((float) t * 53.0f) * std::sin ((float) t * 7.1f), on = calm ? smooth ((float) t / 0.6f) : smooth ((float) ((t - 0.18) / 0.35));
        const int f4 = juce::roundToInt (256.0f * tubeLight (t) * hum), lit = juce::roundToInt (256.0f * on);
        const int ground = H, stride = W * 4;
        const float scan = calm ? -1000.0f : (float) std::fmod (t * 0.72 + 0.35, 1.45) * DH;
        crew.rows (0, ground, [&] (int y)
        {
            const auto *a = A.getLinePointer (y), *b = B.getLinePointer (y); auto* o = out.data() + (size_t) (y * stride);
            const float sd = std::abs ((float) y / sc - scan); const int beam = sd < 26 ? juce::roundToInt ((1.0f - sd / 26.0f) * (sd < 1.2f ? 34.0f : 9.0f)) : 0;
            for (int i = 0; i < stride; ++i) o[i] = (juce::uint8) ((a[i] * (256 - mix) + b[i] * mix) >> 8);
            /* the signal on top. Its three colours may lie beside each other */
            const int dx = shiftSig[(size_t) y], sp = split[(size_t) y], see = juce::roundToInt (256.0f * seen[(size_t) y]), sg = see * lit >> 8, fl = f4 * see >> 8;
            const auto *s = S.getLinePointer (y), *v = V.getLinePointer (y), *f = F.getLinePointer (y);
            auto over = [&] (int by, int first, int step)
            {
                const int x0 = juce::jlimit (0, W, by), x1 = juce::jlimit (0, W, W + by), off = by * 4;
                for (int i = x0 * 4 + first; i < x1 * 4; i += step)
                {
                    const int j = i - off;
                    o[i] = (juce::uint8) juce::jmin (255, (o[i] * (256 - (v[j] * sg >> 8)) >> 8) + (s[j] * sg >> 8) + (f[j] * fl >> 8));
                }
            };
            if (sp == 0) over (dx, 0, 1);
            else { over (dx + sp, RGB[0], 4); over (dx, RGB[1], 4); over (dx - sp, RGB[2], 4); }
            if (beam > 0) for (int i = 0; i < stride; i += 4) { o[i + RGB[1]] = add (o[i + RGB[1]] + beam); o[i + RGB[2]] = add (o[i + RGB[2]] + beam * 5 / 4); }
        });
        bar (p, t);
        /* what is written below lies on top of the water */
        crew.rows ((int) ((HY - 8) * sc), H, [&] (int y)
        {
            const auto* s = X.getLinePointer (y); auto* o = out.data() + (size_t) (y * stride); const int dx = shiftSig[(size_t) y] / 3, sp = split[(size_t) y] / 3, see = juce::roundToInt (256.0f * seen[(size_t) y] * on);
            for (int n = 0; n < 3; ++n)
            {
                const int by = dx + (1 - n) * sp, off = by * 4;
                for (int i = juce::jlimit (0, W, by) * 4 + RGB[n]; i < juce::jlimit (0, W, W + by) * 4; i += 4) if (s[i - off] != 0) o[i] = add (o[i] + (s[i - off] * see >> 8));
            }
        });
    }
    void glowDot (float cx, float cy, float rx, float ry, const float (&c)[3], float k, const juce::Image::BitmapData* behind = nullptr)      /* light added, in points; behind the sign if asked */
    {
        const float strength = k; const int x0 = juce::jmax (0, (int) ((cx - rx) * sc)), x1 = juce::jmin (W - 1, (int) ((cx + rx) * sc)), y0 = juce::jmax (0, (int) ((cy - ry) * sc)), y1 = juce::jmin (H - 1, (int) ((cy + ry) * sc));
        for (int y = y0; y <= y1; ++y) for (int x = x0; x <= x1; ++x)
        {
            const float u = ((float) x / sc - cx) / rx, v = ((float) y / sc - cy) / ry, q = 1.0f - u * u - v * v; if (q <= 0) continue;
            if (behind != nullptr) k = strength * (1.0f - (float) *behind->getPixelPointer (x, y) / 255.0f);
            auto* o = out.data() + (size_t) ((y * W + x) * 4); const float a = q * q * q * k * 255.0f; for (int n = 0; n < 3; ++n) { auto& to = o[RGB[n]]; to = add (to + (int) (c[n] * a)); }
        }
    }
    /* the loading bar on the horizon: slanted cells, the newest one white-hot */
    void bar (float p, double t)
    {
        static const float cyan[3] = { 0.10f, 0.88f, 1.0f }, white[3] = { 0.85f, 1.0f, 1.0f }; const float on = calm ? 1.0f : smooth ((float) ((t - 0.2) / 0.3)), front = BX + BW * p, y = HY;
        for (int yy = (int) ((y - 1.5f) * sc); yy < (int) ((y + 1.5f) * sc); ++yy) for (int x = (int) (BX * sc); x < (int) ((BX + BW) * sc); ++x)
        {
            const float fx = (float) x / sc, lit = juce::jlimit (0.0f, 1.0f, (front - fx) * sc); auto* o = out.data() + (size_t) ((yy * W + x) * 4);
            for (int n = 0; n < 3; ++n) { auto& to = o[RGB[n]]; to = add (to + (int) (on * (26.0f + lit * 215.0f * cyan[n]))); }
        }
        glowDot (front, y, 60, 16, cyan, 0.40f * on); glowDot (front, y, 12, 6, white, 0.95f * on);
    }
    void rain (double t, float p)
    {
        for (auto& d : drops)
        {
            const float speed = 1.35f + d.z * 0.9f, y = (float) std::fmod ((double) d.y + t * speed, 1.0), len = 16.0f + 30.0f * d.z, x = MX + (DW - 2 * MX) * d.x - y * 62.0f, py = MY + y * (HY - MY + 60 * d.z);
            const float near2 = juce::jmax (0.0f, 1.0f - std::abs (x - DW * 0.5f) / 520.0f), k = (0.020f + 0.055f * d.a * d.a) * (0.5f + near2) * (0.8f + 0.5f * p);
            const float c[3] = { 140 + 100 * p, 185, 225 - 70 * p };
            for (int i = 0; i < (int) (len * sc); ++i)
            {
                const int yy = (int) (py * sc) + i; const float fx = (x - (float) i / sc * 0.16f) * sc; const int xx = (int) fx; if (yy < 0 || yy >= H || xx < 1 || xx >= W - 1) continue;
                const float q = (float) i / (len * sc), a = k * q * (2.0f - q) * 1.5f, u = fx - (float) xx; auto* o = out.data() + (size_t) ((yy * W + xx) * 4); for (int n = 0; n < 3; ++n) { auto &l = o[RGB[n]], &r = o[RGB[n] + 4]; l = add (l + (int) (c[n] * a * (1 - u))); r = add (r + (int) (c[n] * a * u)); }
            }
            /* where it hits the water */
            if (y > 0.86f && d.a > 0.6f) { const float g = (y - 0.86f) / 0.14f, rx = 3 + 12 * g, gy = HY + 16 + 100 * d.z * d.a; const int n = 90; for (int i = 0; i < n; ++i) { const float w = (float) i / (float) n * 6.2832f; const int xx = (int) ((x + std::cos (w) * rx) * sc), yy = (int) ((gy + std::sin (w) * rx * 0.28f) * sc);
                if (xx > 0 && xx < W && yy > 0 && yy < H) { auto* o = out.data() + (size_t) ((yy * W + xx) * 4); for (int q = 0; q < 3; ++q) o[RGB[q]] = add (o[RGB[q]] + (int) (c[q] * 0.075f * (1 - g) * juce::jmin (1.0f, rx / 11.0f))); } } }
        }
    }
    void text (float p, const juce::String& line, double t)
    {
        const int shown = juce::jlimit (0, line.length(), line.length());
        juce::ignoreUnused (t);
        const auto now = line.substring (0, shown) + "|" + juce::String (juce::roundToInt (p * 100.0f));
        if (now == wordsAre && words.isValid()) return;
        wordsAre = now; words = blank();
        juce::Graphics g (words); g.addTransform (juce::AffineTransform::scale (sc));
        const float y = HY + 9;
        g.setColour (juce::Colour (0xffbfeff2)); g.setFont (font (fonts.mono, 14.0f, 0.14f)); g.drawText (line, juce::Rectangle<float> (BX - 1, y, 640, 18), juce::Justification::centredLeft);
        g.drawText (juce::String (juce::roundToInt (p * 100.0f)).paddedLeft ('0', 3) + " %", juce::Rectangle<float> (BX + BW - 160, y, 162, 18), juce::Justification::centredRight);
        g.setColour (juce::Colours::white.withAlpha (0.36f)); g.setFont (font (fonts.mono, 11.0f, 0.18f)); g.drawText ("D4WN " + version, juce::Rectangle<float> (BX + BW - 290, DH - MY - 39, 200, 14), juce::Justification::centredRight);
        {
            const auto r = win().reduced (26, 24);
            g.setColour (juce::Colours::white.withAlpha (0.4f)); g.fillRect (r.getX(), r.getBottom() - 1.6f, 18.0f, 1.6f); g.fillRect (r.getX(), r.getBottom() - 18, 1.6f, 18.0f); g.fillRect (r.getRight() - 18, r.getBottom() - 1.6f, 18.0f, 1.6f); g.fillRect (r.getRight() - 1.6f, r.getBottom() - 18, 1.6f, 18.0f);
            g.setColour (juce::Colours::white.withAlpha (0.42f)); g.setFont (font (fonts.mono, 11.0f, 0.18f)); g.drawText (juce::CharPointer_UTF8 ("FREE \xc2\xb7 OFFLINE \xc2\xb7 NO ACCOUNT"), juce::Rectangle<float> (BX - 2, r.getBottom() - 15, 400, 14), juce::Justification::centredLeft);
            g.setColour (juce::Colours::white.withAlpha (0.36f)); float x = BX + BW - 72;
            for (int w : { 2, 1, 3, 1, 2, 1, 3, 1, 2, 1, 3, 2, 1, 3, 1, 2, 1, 3 }) { g.fillRect (x, r.getBottom() - 14, (float) w, 11.0f); x += (float) w + 2.1f; }
        }
    }

    /* into the window: its shape, its edge, the torn lines, the switching on */
    void put (juce::Image& im, double t, double done)
    {
        juce::Image::BitmapData d (im, juce::Image::BitmapData::writeOnly); const juce::Image::BitmapData M (frame, juce::Image::BitmapData::readOnly), E (edge, juce::Image::BitmapData::readOnly);
        const float open = calm ? 1.0f : smooth ((float) (t / 0.2)), mid = HY * sc, away = done < 0 ? 1.0f : (float) juce::jlimit (0.0, 1.0, 1.0 - (done - 0.12) / 0.33), flash = done < 0 || calm ? 0.0f : (float) juce::jmax (0.0, 1.0 - done / 0.14);
        /* the last light bursts out of the horizon, not over everything */
        const int go = (int) ((juce::uint32) (t * 30.0) * 7919u) & 0xffff;
        crew.rows (0, H, [&] (int y)
        {
            auto* o = d.getLinePointer (y);
            /* switched on like an old screen: a line that opens. The line is where the bar will be */
            const float up = ((float) y - mid) / juce::jmax (0.004f, open); const int sy = (int) (mid + up);
            std::memset (o, 0, (size_t) W * 4);
            if (sy < 0 || sy >= H) return;
            const float a = away * (done >= 0 ? seen[(size_t) sy] : 1.0f); if (a <= 0.0f) return;
            const float raw = open < 1.0f ? (1.0f - open) * 210.0f * std::exp (-std::abs ((float) y - mid) / (26.0f * sc)) : 0.0f, fy = std::abs ((float) sy - mid) / sc, burst = flash * (0.85f * std::exp (-fy / 34.0f) + 0.10f);
            const int more[3] = { (int) (raw * 0.80f + burst * 120.0f), (int) (raw * 0.95f + burst * 235.0f), (int) (raw + burst * 255.0f) }, all = juce::roundToInt (a * 256.0f);
            const int lineDark = (int) ((float) y / juce::jmax (1.0f, sc)) % 3 == 0 ? 245 : 256, dx = shiftWin[(size_t) sy], x0 = juce::jlimit (0, W, dx), x1 = juce::jlimit (0, W, W + dx);
            const auto *m = M.getLinePointer (sy) + (x0 - dx) * 4, *e = E.getLinePointer (sy) + (x0 - dx) * 4, *s = out.data() + (size_t) (sy * W * 4 + (x0 - dx) * 4); o += x0 * 4;
            for (int x = x0; x < x1; ++x, o += 4, m += 4, e += 4, s += 4)
            {
                const int al = m[juce::PixelARGB::indexA] * all >> 8; if (al == 0) continue;
                const int gr = grain[(size_t) ((y * 251 + x + go) & 0xffff)];
                for (int n = 0; n < 3; ++n) { const int c = RGB[n], v = juce::jlimit (0, 255, juce::jmax (0, (s[c] * lineDark >> 8) * 265 / 256 - 8 + gr) + e[c] + more[n]); o[c] = (juce::uint8) (al == 255 ? v : v * al / 255); }
                o[juce::PixelARGB::indexA] = (juce::uint8) al;
            }
        });
    }
};
