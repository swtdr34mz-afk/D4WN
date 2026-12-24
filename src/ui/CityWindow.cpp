/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
#include "CityWindow.h"
#include "Light.h"
#include <BinaryData.h>
using namespace theme;

namespace
{
constexpr int picW = 1770, picH = 1546;
float hash (int n) { uint32 h = (uint32) n * 374761393u; h = (h ^ (h >> 13)) * 1274126177u; return (float) ((h ^ (h >> 16)) & 0xffff) / 65536.0f; }
float noise (float x) { const int i = (int) std::floor (x); float f = x - (float) i; f = f * f * (3 - 2 * f); return hash (i) * (1 - f) + hash (i + 1) * f; }
File cityFile() { return d4wnHome().getChildFile ("city.txt"); }
int& cityState() { static int on = cityFile().loadFileAsString().trim() == "0" ? 0 : 1; return on; }
}

bool CityWindow::wanted() { return cityState() != 0; }
void CityWindow::setWanted (bool on) { cityState() = on; cityFile().getParentDirectory().createDirectory(); cityFile().replaceWithText (on ? "1" : "0"); }

/* the baked pictures, read once in the background, given back with the last window */
struct CityWindow::Pack
{
    struct Patch { Rectangle<float> area; int type = 0; Image im; };
    Image on, wiped, wipedSmall, drops, storm[2], soft;
    std::vector<Patch> patches;
    std::vector<uint8> hide[2]; int hideW = 0, hideH = 0;
    float seen (int behind, float x, float y) const { const int ix = (int) (x / 4), iy = (int) (y / 4); return ix < 0 || iy < 0 || ix >= hideW || iy >= hideH ? 1.0f : (float) hide[behind][(size_t) (iy * hideW + ix)] / 255.0f; }
    std::atomic<bool> ready { false }, tried { false }, stop { false };
    std::unique_ptr<std::thread> reader;
    Pack() { reader = std::make_unique<std::thread> ([this] { ready = read(); tried = true; }); }
    ~Pack() { stop = true; if (reader && reader->joinable()) reader->join(); }
    void wait() { while (! tried && ! stop) Thread::sleep (5); }
    bool read()
    {
        MemoryInputStream in (BinaryData::city_bin, (size_t) BinaryData::city_binSize, false);
        char tag[4]; if (in.read (tag, 4) != 4 || std::memcmp (tag, "CIT2", 4) != 0) return false;
        const int w = in.readInt(), h = in.readInt(), many = in.readInt(), n = in.readInt();
        if (w != picW || h != picH || many != 8 || n < 0 || n > 2000) return false;
        const auto* d = reinterpret_cast<const char*> (BinaryData::city_bin);
        auto image = [&] (int len) { auto i = ImageFileFormat::loadFrom (d + in.getPosition(), (size_t) len); in.skipNextBytes (len); return i; };
        Image pics[8]; for (auto& i : pics) { i = image (in.readInt()); if (! i.isValid()) return false; }
        on = night (pics[0]); wiped = night (pics[1]); pics[2] = night (pics[2]);
        wipedSmall = wiped.rescaled (picW / 6, picH / 6, Graphics::mediumResamplingQuality);
        drops = withAlpha (pics[2], pics[3], 5);
        for (int i = 0; i < 2; ++i) storm[i] = withAlpha ({}, pics[4 + i], 0);
        for (int i = 0; i < 2; ++i)
        {
            hideW = pics[6 + i].getWidth(); hideH = pics[6 + i].getHeight(); hide[i].resize ((size_t) (hideW * hideH));
            Image::BitmapData m (pics[6 + i], Image::BitmapData::readOnly);
            for (int y = 0; y < hideH; ++y) for (int x = 0; x < hideW; ++x) hide[i][(size_t) (y * hideW + x)] = m.getPixelColour (x, y).getGreen();
        }
        soft = blurred (on.rescaled (picW / 20, picH / 20, Graphics::highResamplingQuality));
        for (int i = 0; i < n && ! stop; ++i)
        {
            Patch p; const int x = in.readInt(), y = in.readInt(), pw = in.readInt(), ph = in.readInt(); p.type = in.readInt(); const int len = in.readInt();
            auto rgb = image (len); if (! rgb.isValid()) return false;
            rgb = night (rgb);
            p.area = Rectangle<int> (x, y, pw * 2, ph * 2).toFloat();
            /* soft edges, so nobody sees where a patch ends */
            p.im = Image (Image::ARGB, pw, ph, true, SoftwareImageType());
            Image::BitmapData s (rgb, Image::BitmapData::readOnly), o (p.im, Image::BitmapData::writeOnly);
            for (int yy = 0; yy < ph; ++yy) for (int xx = 0; xx < pw; ++xx)
                o.setPixelColour (xx, yy, s.getPixelColour (xx, yy).withAlpha (jlimit (0.0f, 1.0f, (float) jmin (xx, pw - 1 - xx, yy, ph - 1 - yy) / 8.0f)));
            patches.push_back (std::move (p));
        }
        return true;
    }
    static Image night (const Image& in)      /* the pictures are kept brighter, so the dark survives the JPEG. Back to the dark, with a grain so fine that it has no steps */
    {
        static const auto dark = [] { std::array<float, 256> t {}; for (int i = 0; i < 256; ++i) t[(size_t) i] = 255.0f * std::pow ((float) i / 255.0f, 1.0f / 0.55f); return t; }();
        const int w = in.getWidth(), h = in.getHeight(); Image im (Image::RGB, w, h, false, SoftwareImageType());
        Image::BitmapData s (in, Image::BitmapData::readOnly), o (im, Image::BitmapData::writeOnly); uint32 seed = 90211;
        for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x)
        {
            seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5;
            const float n = (float) (seed & 0xfff) / 4096.0f + (float) ((seed >> 12) & 0xfff) / 4096.0f - 0.5f;
            const auto c = s.getPixelColour (x, y); auto q = [n] (uint8 v) { return (uint8) jlimit (0, 255, (int) (dark[v] + n)); };
            o.setPixelColour (x, y, Colour (q (c.getRed()), q (c.getGreen()), q (c.getBlue())));
        }
        return im;
    }
    static void lamp (Image& im, float cx, float cy, float rad, Colour c, float a)     /* a light out of focus: a disc, its rim a little brighter, and some air around it */
    {
        Image::BitmapData o (im, Image::BitmapData::readWrite); const int r = (int) (rad * 2.6f) + 1;
        for (int y = jmax (0, (int) cy - r); y < jmin (im.getHeight(), (int) cy + r + 1); ++y) for (int x = jmax (0, (int) cx - r); x < jmin (im.getWidth(), (int) cx + r + 1); ++x)
        {
            const float d = std::hypot ((float) x - cx, (float) y - cy), v = a * (jlimit (0.0f, 1.0f, (rad + 0.7f - d) * 0.6f) * (0.66f + 0.30f * d / rad) + 0.13f * std::pow (jmax (0.0f, 1.0f - d / (rad * 2.6f)), 2.0f));
            if (v > 0.003f) o.setPixelColour (x, y, o.getPixelColour (x, y).overlaidWith (c.withAlpha (jmin (1.0f, v))));
        }
    }
    static Image soften (const Image& in, int rad)      /* out of focus; the colours weighted with how much is there */
    {
        const int w = in.getWidth(), h = in.getHeight(); std::vector<float> v ((size_t) (w * h * 4)), t (v.size());
        { Image::BitmapData s (in, Image::BitmapData::readOnly); for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) { const auto c = s.getPixelColour (x, y); float* q = &v[(size_t) ((y * w + x) * 4)]; q[3] = c.getFloatAlpha(); q[0] = c.getFloatRed() * q[3]; q[1] = c.getFloatGreen() * q[3]; q[2] = c.getFloatBlue() * q[3]; } }
        for (int pass = 0; pass < 4; ++pass)
        {
            const bool across = (pass & 1) == 0;
            for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) for (int c = 0; c < 4; ++c)
            { float sum = 0; for (int i = -rad; i <= rad; ++i) sum += v[(size_t) (((across ? y : jlimit (0, h - 1, y + i)) * w + (across ? jlimit (0, w - 1, x + i) : x)) * 4 + c)]; t[(size_t) ((y * w + x) * 4 + c)] = sum / (float) (2 * rad + 1); }
            v.swap (t);
        }
        Image im (Image::ARGB, w, h, true, SoftwareImageType());
        Image::BitmapData o (im, Image::BitmapData::writeOnly);
        for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) { const float* q = &v[(size_t) ((y * w + x) * 4)]; if (q[3] > 0.002f) o.setPixelColour (x, y, Colour::fromFloatRGBA (jmin (1.0f, q[0] / q[3]), jmin (1.0f, q[1] / q[3]), jmin (1.0f, q[2] / q[3]), q[3])); }
        return im;
    }
    static Image withAlpha (const Image& rgb, const Image& grey, int least)
    {
        const int w = grey.getWidth(), h = grey.getHeight();
        Image im (Image::ARGB, w, h, true, SoftwareImageType());
        Image::BitmapData a (grey, Image::BitmapData::readOnly), o (im, Image::BitmapData::writeOnly);
        std::unique_ptr<Image::BitmapData> c; if (rgb.isValid()) c = std::make_unique<Image::BitmapData> (rgb, Image::BitmapData::readOnly);
        for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x)
        {
            const int v = a.getPixelColour (x, y).getGreen();
            if (v > least) o.setPixelColour (x, y, (c != nullptr ? c->getPixelColour (x, y) : Colour (0xff8fa0d8)).withAlpha ((uint8) v));
        }
        return im;
    }
    static Image blurred (const Image& in)
    {
        const int w = in.getWidth(), h = in.getHeight(); std::vector<float> v ((size_t) (w * h * 3)), t (v.size());
        { Image::BitmapData s (in, Image::BitmapData::readOnly); for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) { const auto c = s.getPixelColour (x, y); float* q = &v[(size_t) ((y * w + x) * 3)]; q[0] = c.getFloatRed(); q[1] = c.getFloatGreen(); q[2] = c.getFloatBlue(); } }
        for (int pass = 0; pass < 4; ++pass)
        {
            const bool across = (pass & 1) == 0;
            for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) for (int c = 0; c < 3; ++c)
            { float sum = 0; for (int i = -2; i <= 2; ++i) sum += v[(size_t) (((across ? y : jlimit (0, h - 1, y + i)) * w + (across ? jlimit (0, w - 1, x + i) : x)) * 3 + c)]; t[(size_t) ((y * w + x) * 3 + c)] = sum / 5.0f; }
            v.swap (t);
        }
        Image im (Image::RGB, w, h, false, SoftwareImageType());
        Image::BitmapData o (im, Image::BitmapData::writeOnly);
        for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) { const float* q = &v[(size_t) ((y * w + x) * 3)]; o.setPixelColour (x, y, Colour::fromFloatRGBA (q[0], q[1], q[2], 1.0f)); }
        return im;
    }
    /* on the graphics card: only the window's own thread may do that */
    bool native = false;
    void toCard()
    {
        if (native) return;
        native = true;
        for (auto* i : { &on, &wiped, &wipedSmall, &drops, &storm[0], &storm[1] }) *i = NativeImageType().convert (*i);
        for (auto& p : patches) p.im = NativeImageType().convert (p.im);
    }
};

juce::String CityWindow::check()
{
    SharedResourcePointer<Pack> p; p->wait();
    int kinds[6] {}; for (auto& x : p->patches) ++kinds[jlimit (0, 5, x.type)];
    return ! p->on.isValid() ? "the picture is missing" : kinds[1] < 60 || kinds[2] < 5 || kinds[3] < 8 || kinds[5] < 2 ? "lights are missing" : ! p->drops.isValid() || ! p->storm[1].isValid() ? "the glass is missing" : "";
}

CityWindow::CityWindow() { setInterceptsMouseClicks (false, false); setOpaque (true); last = Time::getMillisecondCounterHiRes() * 0.001; front = this; startTimerHz (24); }
CityWindow::~CityWindow() { if (front == this) front = nullptr; }
float CityWindow::k() const { return pic.getWidth() / (float) picW; }

void CityWindow::setPlace (Rectangle<int> whole)
{
    /* it always covers the whole place behind the channels: they stand in front of it like people at a window.
       A little larger than that, so the city can move behind the glass */
    const float s = jmax (((float) whole.getWidth() + 24.0f) / (float) picW, ((float) whole.getHeight() + 14.0f) / (float) picH);
    const auto p = Rectangle<float> ((float) picW * s, (float) picH * s).withCentre (whole.toFloat().getCentre()).translated ((float) -getX(), (float) -getY());
    const auto at = whole.toFloat().translated ((float) -getX(), (float) -getY());
    if (p == pic && at == spillAt) return;
    pic = p; spillAt = at; far = pic.translated (-eye.x * 10.0f, -eye.y * 5.0f);
    makeSpill(); repaint();
}

/* the light that falls out of the window, on the channels to the left and to the right of it: strong at the edge, gone after
   two or three of them. Worked out once, small; nothing of it moves */
void CityWindow::makeSpill()
{
    spill = {};
    if (pack->ready && ! spillAt.isEmpty() && ! theme::graphite())
    {
        const int w = jmax (8, roundToInt (spillAt.getWidth() / 8.0f)), h = jmax (8, roundToInt (spillAt.getHeight() / 8.0f));
        Image im (Image::ARGB, w, h, true, SoftwareImageType());
        Image::BitmapData s (pack->soft, Image::BitmapData::readOnly), o (im, Image::BitmapData::writeOnly);
        const float sw = (float) s.width, sh = (float) s.height, right = (float) getWidth();
        auto light = [&] (float px, float py, float* c)      /* smooth between the few points of the small picture */
        {
            const float fx = jlimit (0.0f, sw - 1.01f, (px - pic.getX()) / pic.getWidth() * sw - 0.5f), fy = jlimit (0.0f, sh - 1.01f, (py - pic.getY()) / pic.getHeight() * sh - 0.5f);
            const int ix = (int) fx, iy = (int) fy; const float u = fx - (float) ix, v = fy - (float) iy;
            const Colour a = s.getPixelColour (ix, iy).interpolatedWith (s.getPixelColour (ix + 1, iy), u), b = s.getPixelColour (ix, iy + 1).interpolatedWith (s.getPixelColour (ix + 1, iy + 1), u), m = a.interpolatedWith (b, v);
            c[0] = m.getFloatRed(); c[1] = m.getFloatGreen(); c[2] = m.getFloatBlue();
        };
        for (int y = 0; y < h; ++y)
        {
            const float py = spillAt.getY() + ((float) y + 0.5f) * 8.0f;
            float sides[2][3] {};      /* everything that shines near the edge shines out of it */
            for (int side = 0; side < 2; ++side) for (int i = 0; i < 9; ++i)
            { const float in = 12.0f + 30.0f * (float) i; if (in > right) break; float q[3]; light (side == 0 ? in : right - in, py, q); for (int c = 0; c < 3; ++c) sides[side][c] += std::exp (-in / 130.0f) * 0.30f * jmax (0.0f, q[c] - 0.03f); }
        for (int x = 0; x < w; ++x)
        {
            const float px = spillAt.getX() + ((float) x + 0.5f) * 8.0f;
            const float d = px < 0 ? -px : px > right ? px - right : 0.0f;
            float here[3]; light (px, py, here); const float* edge = sides[px < 0 ? 0 : 1];
            const float far1 = 0.52f * std::exp (-d / 210.0f), near1 = 0.42f * std::exp (-d / 70.0f) + 0.16f * std::exp (-d / 9.0f);
            float c[3], top = 0; for (int i = 0; i < 3; ++i) { c[i] = far1 * jmax (0.0f, here[i] - 0.035f) + near1 * edge[i]; top = jmax (top, c[i]); }
            if (top < 0.004f) continue;
            const float a = jmin (0.20f, top); o.setPixelColour (x, y, Colour::fromFloatRGBA (c[0] / top, c[1] / top, c[2] / top, a));
        }
        }
        spill = NativeImageType().convert (im);
    }
    if (onShine) onShine();
}

void CityWindow::shine (Graphics& g, Component& c)
{
    if (front == nullptr || ! front->isVisible() || ! front->spill.isValid() || front->getParentComponent() == nullptr) return;
    if (front->getParentComponent() != &c && ! front->getParentComponent()->isParentOf (&c)) return;
    const auto off = c.getLocalPoint (front, Point<float>());
    const auto r = front->spillAt.translated (off.x, off.y);
    if (! r.intersects (g.getClipBounds().toFloat())) return;
    g.setImageResamplingQuality (Graphics::mediumResamplingQuality);
    g.setOpacity (theme::calm() ? 0.6f : 1.0f); g.drawImage (front->spill, r); g.setOpacity (1.0f);
}

void CityWindow::jump (double seconds)
{
    pack->wait(); if (! pack->ready) return;
    if (! spill.isValid()) makeSpill();
    for (double t = 0; t < seconds; t += 0.05) step (0.05);
    repaint();
}

void CityWindow::lampsStep (double dt)
{
    if (lamps.empty())
        for (int i = 0; i < (int) pack->patches.size(); ++i)
        {
            Lamp l; l.patch = i; l.seed = rnd.nextFloat() * 1000.0f;
            const int type = pack->patches[(size_t) i].type; const float d = rnd.nextFloat();
            if (type == 1) { l.kind = d < 0.02f ? 1 : d < 0.05f ? 2 : 0; l.off = rnd.nextFloat() < 0.3f; l.next = now + 15.0 + 600.0 * rnd.nextDouble(); l.a = l.off ? 1.0f : 0.0f; }
            else if (type == 5) l.kind = d < 0.35f ? 0 : d < 0.75f ? 1 : 2;
            else if (type == 2) l.kind = d < 0.35f ? 1 : 0;
            else l.kind = d < 0.42f ? 0 : d < 0.58f ? 1 : d < 0.68f ? 2 : d < 0.84f ? 3 : 4;
            lamps.push_back (l);
        }
    const bool calm = theme::calm();
    const float t = (float) std::fmod (now, 40000.0);
    for (auto& l : lamps)
    {
        const int type = pack->patches[(size_t) l.patch].type;
        float want = 0, speed = 1.0f;                      /* 0: lit as painted, 1: dark */
        if (type == 1)                                     /* a room: somebody comes home, or goes to bed after some minutes */
        {
            if (now >= l.next) { l.off = ! l.off; l.next = now + (l.kind == 1 ? 0.9 + rnd.nextDouble() * 1.4 : 90.0 + 640.0 * rnd.nextDouble()); }
            want = l.off ? 1.0f : l.kind == 2 ? 0.12f + 0.5f * noise (t * 5.0f + l.seed) : 0.0f;      /* 2: a screen flickers in there */
            speed = l.kind == 2 ? 0.25f : 0.10f;
        }
        else if (type == 2) { want = l.kind == 0 ? 0.35f + 0.2f * hash ((int) l.seed) : 0.5f - 0.45f * std::sin (t * 6.2832f / (5.0f + 4.0f * hash ((int) l.seed)) + l.seed); speed = 0.2f; }      /* most of the red eyes only look, a few breathe */
        else if (type == 5)                                /* one letter: dead, nervous, or weak */
        {
            const float n = noise (t * 9.0f + l.seed), mood = noise (t * 0.21f + l.seed * 3.0f);
            want = l.kind == 0 ? 0.92f : l.kind == 1 ? (mood > 0.74f ? (n > 0.5f ? 0.95f : 0.1f) : 0.15f) : 0.5f + 0.25f * n;
        }
        else                                               /* a sign: each was made by somebody else */
        {
            const float hum = noise (t * 13.0f + l.seed);
            switch (l.kind)
            {
                case 0:  want = 0.05f + 0.05f * std::sin (t * (0.4f + 0.5f * hash ((int) l.seed)) + l.seed); break;              /* good work: it only breathes */
                case 1:  want = 0.04f + 0.07f * hum; break;                                                                    /* cheap transformer: it hums */
                case 2:  { const float bad = noise (t * 0.09f + l.seed); want = bad > 0.88f ? (hum > 0.45f ? 0.8f : 0.1f) : 0.10f + 0.05f * hum; } break;   /* a loose contact, now and then */
                case 3:  want = 0.17f + 0.15f * std::sin (t * (0.8f + 0.5f * hash ((int) l.seed + 7)) + l.seed); break;          /* old: slow and tired */
                default: want = 0.36f + 0.06f * noise (t * 2.0f + l.seed); break;                                              /* never got enough current */
            }
        }
        if (calm && type != 1) { want = type == 2 ? 0.4f : jmin (want, 0.3f); speed = 0.03f; }
        l.a += (want - l.a) * jmin (1.0f, speed * (float) (dt * 24.0) + (speed >= 1.0f ? 1.0f : 0.0f));
    }
}

void CityWindow::step (double dt)
{
    now += dt;
    lampsStep (dt);
    /* light in the clouds: far away, without a sound, every few minutes. Then one sees how big it is out there */
    if (storm >= 0) { storm += dt; if (storm > 4.2) { storm = -1; nextStorm = now + 110.0 + 200.0 * rnd.nextDouble(); } }
    else if (now >= nextStorm && ! theme::calm()) storm = 0;
    carStep (dt);
    /* the channels in the glass: quick to come, slow to go */
    mirrors.clear(); if (room) room (mirrors);
    shown.resize (mirrors.size(), 0.0f);
    for (size_t i = 0; i < mirrors.size(); ++i) shown[i] += (mirrors[i].level - shown[i]) * (1.0f - std::exp (-(float) dt * (mirrors[i].level > shown[i] ? 7.0f : 1.6f)));
    /* the drops that run: they stick, let go, wander a little, and wipe the glass behind them */
    if (drops.empty())
        for (int i = 0; i < 6; ++i) { Drop d; d.x = rnd.nextFloat() * (float) picW; d.y = rnd.nextFloat() * (float) picH; d.r = 9 + 6 * rnd.nextFloat(); d.p = rnd.nextFloat() * 6.28f; d.hold = rnd.nextFloat() * 5; drops.push_back (d); }
    for (auto& d : drops)
    {
        d.hold -= (float) dt;
        float want = 0;
        if (d.hold < 0) { want = jmax (8.0f, (24 + 11 * (d.r - 8)) * (1 + 0.8f * std::sin ((float) now * 2.1f + d.p))); if (rnd.nextFloat() < 0.35f * (float) dt) d.hold = 0.5f + 3.5f * rnd.nextFloat(); }
        d.v += (want - d.v) * (1 - std::exp (-(float) dt * 3.5f));
        const float dy = d.v * (float) dt;
        d.y += dy; d.x += (std::sin (d.y * 0.021f + d.p) * 0.10f + std::sin (d.y * 0.0067f + d.p * 2) * 0.13f) * dy;
        if (d.trail.empty() || d.trail.back().getDistanceFrom ({ d.x, d.y }) > 9.0f) { d.trail.push_back ({ d.x, d.y }); d.when.push_back (now); }
        while (! d.when.empty() && (now - d.when.front() > 24.0 || d.when.size() > 180)) { d.when.erase (d.when.begin()); d.trail.erase (d.trail.begin()); }
        if (d.y > (float) picH + 40 && now - (d.when.empty() ? 0.0 : d.when.back()) > 0.0) { d.y = -20 - 160 * rnd.nextFloat(); d.x = rnd.nextFloat() * (float) picW; d.r = 9 + 6 * rnd.nextFloat(); d.v = 0; d.hold = rnd.nextFloat() * 6; d.trail.clear(); d.when.clear(); }
    }
}

void CityWindow::timerCallback()
{
    const double t = Time::getMillisecondCounterHiRes() * 0.001;
    if (! isShowing()) { last = t; return; }
    if (! pack->ready) { if (now >= 0) last = t; return; }
    /* the sound comes first: on a busy computer it is a still picture that moves on once a second */
    const double least = light::now() || ! light::onCard() ? 1.0 : 0.0;
    if (t - last < least) return;
    /* you move your head, the city moves behind the glass - slowly, and only a little */
    if (auto* top = getTopLevelComponent(); top != nullptr && least < 0.5 && ! theme::calm())
    {
        const auto m = top->getMouseXYRelative().toFloat(); const auto size = top->getLocalBounds().toFloat();
        const Point<float> to = size.contains (m) ? Point<float> (m.x / jmax (1.0f, size.getWidth()) * 2 - 1, m.y / jmax (1.0f, size.getHeight()) * 2 - 1) : eye;
        eye += (to - eye) * (float) (1.0 - std::exp (-(t - last) * 0.9));
    }
    if (! spill.isValid() && ! spillAt.isEmpty() && ! theme::graphite()) makeSpill();
    step (jmin (1.0, t - last)); last = t;
    repaint();
}

/* somebody is still out there. Every one takes another way: height, direction, how far away, how fast; and each looks different */
void CityWindow::takeOff()
{
    const float left = (0.0f - pic.getX()) / k() - 120.0f, right = ((float) getWidth() - pic.getX()) / k() + 120.0f, top = (0.0f - pic.getY()) / k(), tall = (float) getHeight() / k();
    float h = 0.3f;
    for (int tries = 0; tries < 30; ++tries)      /* not where the last three went */
    {
        h = 0.14f + 0.62f * rnd.nextFloat(); bool same = false;
        for (float l : lastHeights) same = same || std::abs (l - h) < 0.11f;
        if (! same) break;
    }
    lastHeights[0] = lastHeights[1]; lastHeights[1] = lastHeights[2]; lastHeights[2] = h;
    const bool east = rnd.nextBool(), near1 = rnd.nextFloat() < 0.4f; const float wide = right - left;
    const float rise = (rnd.nextFloat() - 0.5f) * jmin (0.30f * tall, 0.55f * wide), bend = (rnd.nextFloat() - 0.5f) * jmin (0.22f * tall, 0.4f * wide);
    car = {};
    car.a = { east ? left : right, top + h * tall - rise * 0.5f }; car.c = { east ? right : left, top + h * tall + rise * 0.5f };
    car.b = { left + wide * (0.3f + 0.4f * rnd.nextFloat()), top + h * tall + bend };
    car.length = jmax (1.0f, car.a.getDistanceFrom (car.b) + car.b.getDistanceFrom (car.c));
    car.behind = near1 ? 1 : 0; car.size = near1 ? 0.62f + 0.26f * rnd.nextFloat() : 0.36f + 0.14f * rnd.nextFloat();
    car.speed = (near1 ? 62.0f : 34.0f) * (0.8f + 0.5f * rnd.nextFloat()); car.bright = near1 ? 0.88f : 0.74f;
    /* what it is: a flat coupe, a taxi with its sign, a long lorry with a row of small lamps, a pod with one light. Drawn twice as
       large, then taken out of focus like everything out there */
    static const uint32 white[] = { 0xffd3e2ff, 0xfff2efe2, 0xffffdca6, 0xffffbe78 }, red[] = { 0xffff2e1c, 0xffe8202a, 0xffff5230 }, below[] = { 0xff20c8e8, 0xffff9a3c, 0xffe83a9a, 0xff8f7dff };
    const Colour front1 (white[rnd.nextInt (4)]), back (red[rnd.nextInt (3)]), glow1 (below[rnd.nextInt (4)]), hull (Colour::fromHSV (rnd.nextFloat(), 0.35f, 0.10f, 1.0f));
    const int kind = rnd.nextInt (4);
    static const float lengths[] = { 104, 96, 156, 62 }, heights[] = { 22, 28, 34, 28 };
    const float len = lengths[kind] * (0.92f + 0.16f * rnd.nextFloat()), high = heights[kind], x0 = 130.0f - len * 0.5f, x1 = 130.0f + len * 0.5f, y = 62.0f;
    Image im (Image::ARGB, 260, 124, true, SoftwareImageType());
    {
        Graphics g (im);
        /* what carries it: light on the wet air under it */
        {
            Graphics::ScopedSaveState flat (g); const float rad = len * 0.60f, squash = 0.24f;
            g.addTransform (AffineTransform::scale (1.0f, squash).translated (0, y + high * 0.42f));
            ColourGradient air (glow1.withAlpha (0.42f), 130, 0, glow1.withAlpha (0.0f), 130 + rad, 0, true); air.addColour (0.35, glow1.withAlpha (0.20f)); air.addColour (0.7, glow1.withAlpha (0.05f));
            g.setGradientFill (air); g.fillEllipse (130 - rad, -rad, rad * 2, rad * 2);
        }
        /* the cone of its lamps */
        Path cone; cone.startNewSubPath (x1 - 3, y + 1); cone.lineTo (258, y - 15); cone.lineTo (258, y + 24); cone.closeSubPath();
        g.setGradientFill (ColourGradient (front1.withAlpha (0.20f), x1, y, front1.withAlpha (0.0f), jmin (257.0f, x1 + 74), y, false)); g.fillPath (cone);
        Path body, cabin;
        if (kind == 2) { body.addRoundedRectangle (x0, y - high * 0.62f, len * 0.76f, high, 5.0f); body.addRoundedRectangle (x0 + len * 0.70f, y - high * 0.30f, len * 0.30f, high * 0.68f, 7.0f); cabin.addRoundedRectangle (x0 + len * 0.84f, y - high * 0.20f, len * 0.11f, high * 0.22f, 2.0f); }
        else
        {
            const float roof = kind == 0 ? 0.36f : 0.44f;      /* where the roof begins, from behind */
            body.startNewSubPath (x0, y + high * 0.10f); body.quadraticTo (x0 + 1, y - high * 0.16f, x0 + len * 0.10f, y - high * 0.18f);
            body.cubicTo (x0 + len * (roof - 0.16f), y - high * 0.62f, x0 + len * (roof + 0.18f), y - high * 0.66f, x0 + len * (roof + 0.32f), y - high * 0.16f);
            body.quadraticTo (x1 - 2, y - high * 0.10f, x1, y + high * 0.12f); body.quadraticTo (x1 - 5, y + high * 0.36f, x1 - len * 0.16f, y + high * 0.36f); body.lineTo (x0 + len * 0.12f, y + high * 0.36f); body.quadraticTo (x0 + 2, y + high * 0.34f, x0, y + high * 0.10f); body.closeSubPath();
            cabin.startNewSubPath (x0 + len * (roof - 0.08f), y - high * 0.19f); cabin.quadraticTo (x0 + len * (roof + 0.08f), y - high * 0.60f, x0 + len * (roof + 0.26f), y - high * 0.19f); cabin.closeSubPath();
        }
        const auto edge = Colour (0xff7fc4e0);
        g.setGradientFill (ColourGradient (hull.interpolatedWith (edge, 0.42f).withAlpha (0.96f), 0, y - high * 0.6f, hull.withAlpha (0.96f), 0, y + high * 0.05f, false)); g.fillPath (body);      /* the city on its roof */
        g.setColour (glow1.withAlpha (0.34f)); g.fillRoundedRectangle (x0 + len * 0.14f, y + high * 0.30f, len * 0.66f, 3.4f, 1.7f);
        g.setColour (Colour (0xffffd9a0).withAlpha (0.36f)); g.fillPath (cabin);
    }
    im = Pack::soften (im, 2);
    Pack::lamp (im, x1 - 3, y + 2, kind == 3 ? 9.0f : 10.0f, front1, kind == 3 ? 0.75f : 0.92f); if (kind != 3) Pack::lamp (im, x1 - 13, y + 3, 9.0f, front1, 0.50f);
    Pack::lamp (im, x0 + 3, y, 8.5f, back, 0.85f); if (kind == 0) Pack::lamp (im, x0 + 14, y, 7.0f, back, 0.40f);
    if (kind == 1) Pack::lamp (im, 126, y - high * 0.62f - 5, 7.0f, Colour (0xffffb03a), 0.75f);
    if (kind == 2) for (float x = x0 + 14; x < x0 + len * 0.72f; x += 17.0f) Pack::lamp (im, x, y - high * 0.62f, 4.6f, Colour (0xffff9a3c), 0.5f);
    car.im = im; car.on = true;
}

void CityWindow::carStep (double dt)
{
    if (dt > 0.4) { car.on = false; return; }      /* the computer is busy: nobody flies in jumps */
    if (! car.on) { if (now >= nextCar && getWidth() > 0 && ! pic.isEmpty()) takeOff(); return; }
    car.u += car.speed * (float) dt / car.length;
    if (car.u >= 1.0f) { car.on = false; nextCar = now + 28.0 + 62.0 * rnd.nextDouble(); }
}

void CityWindow::paintCar (Graphics& g)
{
    if (! car.on) return;
    const float u = car.u, v = 1.0f - u;
    const auto p = car.a * (v * v) + car.b * (2 * u * v) + car.c * (u * u), dir = (car.b - car.a) * v + (car.c - car.b) * u;
    const float a = car.bright * pack->seen (car.behind, p.x, p.y + 1.5f * (float) std::sin (now * 0.9));
    if (a < 0.01f) return;
    const bool west = dir.x < 0; const float tilt = std::atan2 (dir.y, std::abs (dir.x)) * (west ? -0.6f : 0.6f), s = car.size * k();
    g.setOpacity (jmin (1.0f, a));
    g.drawImageTransformed (car.im, AffineTransform::translation (-130.0f, -62.0f).scaled (west ? -s : s, s).rotated (tilt).translated (out (p.x, p.y + 1.5f * (float) std::sin (now * 0.9))));
    g.setOpacity (1.0f);
}

void CityWindow::paintStorm (Graphics& g)
{
    if (storm < 0) return;
    auto swell = [this] (double at, double up, double down) { const double t = storm - at; return (float) (t < 0 ? 0.0 : t < up ? t / up : std::exp (-(t - up) / down)); };
    const float end = jlimit (0.0f, 1.0f, (float) (4.2 - storm) / 0.8f);
    const float a = (0.50f * swell (0.0, 0.22, 0.45) + 0.28f * swell (1.5, 0.30, 0.7)) * end, b = (0.22f * swell (0.35, 0.25, 0.5) + 0.46f * swell (0.95, 0.20, 0.8)) * end;
    const auto whole = Rectangle<float> (out (0, 0), out ((float) picW, (float) picH));
    g.setOpacity (jmin (0.6f, a)); g.drawImage (pack->storm[0], whole);
    g.setOpacity (jmin (0.6f, b)); g.drawImage (pack->storm[1], whole);
    g.setOpacity (1.0f);
}

/* it is dark outside, so the room mirrors in the glass: every channel that sounds, soft and in its colour */
void CityWindow::paintMirrors (Graphics& g)
{
    const float w = (float) getWidth(), h = (float) getHeight();
    if (theme::graphite()) return;
    for (size_t i = 0; i < mirrors.size() && i < shown.size(); ++i)
    {
        const float v = shown[i]; if (v < 0.03f) continue;
        const auto& m = mirrors[i];
        const float d = m.x < 0 ? -m.x : m.x - w, x = m.x < 0 ? d * 0.62f : w - d * 0.62f;       /* as far behind the glass as it stands before it */
        if (x < -60 || x > w + 60) continue;
        auto& im = blobs[m.colour.getARGB()];
        if (! im.isValid())
        {
            Image b (Image::ARGB, 24, 48, true, SoftwareImageType());
            { Image::BitmapData o (b, Image::BitmapData::writeOnly); for (int yy = 0; yy < 48; ++yy) for (int xx = 0; xx < 24; ++xx) { const float dx = ((float) xx - 11.5f) / 11.5f, up = (47.0f - (float) yy) / 47.0f; o.setPixelColour (xx, yy, m.colour.withAlpha (std::pow (jmax (0.0f, 1 - dx * dx), 2.0f) * std::pow (1 - up, 1.7f) * jmin (1.0f, up * 9.0f))); } }
            im = NativeImageType().convert (b);
        }
        const float tall = h * (0.16f + 0.46f * v), wide = 130.0f;
        g.setOpacity (jmin (1.0f, 0.17f * v)); g.drawImage (im, Rectangle<float> (x - wide * 0.5f, h - 46.0f - tall, wide, tall));
    }
    g.setOpacity (1.0f);
}

void CityWindow::paintDrops (Graphics& g)
{
    const float flash = storm < 0 ? 0.0f : jmin (1.0f, (float) storm * 3.0f) * jlimit (0.0f, 1.0f, (float) (4.2 - storm));      /* (the clear glass behind a drop is a picture without the light in the clouds) */
    const auto place = AffineTransform::scale (k()).translated (far.getX(), far.getY());
    for (auto& d : drops)
    {
        /* behind it the glass is clear; it fogs over and fills with drops again */
        const int n = (int) d.trail.size();
        for (int part = 0; part < 4 && n > 2; ++part)
        {
            const double from = 24.0 - part * 6.0, to = from - 6.0;
            Path p; bool first = true;
            for (int i = 0; i < n; ++i) { const double age = now - d.when[(size_t) i]; if (age > from || age < to - 0.7) continue; const auto q = at (d.trail[(size_t) i].x, d.trail[(size_t) i].y); if (first) p.startNewSubPath (q); else p.lineTo (q); first = false; }
            if (first) continue;
            Path wide; PathStrokeType (d.r * 1.25f * k(), PathStrokeType::curved, PathStrokeType::butt).createStrokedPath (wide, p);
            FillType f (pack->wiped, place); f.setOpacity ((0.22f + 0.2f * (float) part) * (1.0f - jmin (1.0f, 3.0f * flash)));
            g.setFillType (f); g.fillPath (wide);
            if (car.on) { Graphics::ScopedSaveState only (g); if (g.reduceClipRegion (wide)) paintCar (g); }      /* (that picture knows nothing of the car) */
        }
        const auto c = at (d.x, d.y);
        const float r = d.r * k(), ry = r * 1.35f;
        if (! getLocalBounds().toFloat().expanded (20).contains (c)) continue;
        Path shape;                                        /* narrow on top, heavy below */
        shape.startNewSubPath (c.x, c.y - ry);
        shape.cubicTo (c.x + r * 0.55f, c.y - ry * 0.75f, c.x + r, c.y - ry * 0.1f, c.x + r, c.y + ry * 0.35f);
        shape.cubicTo (c.x + r, c.y + ry * 0.85f, c.x + r * 0.5f, c.y + ry, c.x, c.y + ry);
        shape.cubicTo (c.x - r * 0.5f, c.y + ry, c.x - r, c.y + ry * 0.85f, c.x - r, c.y + ry * 0.35f);
        shape.cubicTo (c.x - r, c.y - ry * 0.1f, c.x - r * 0.55f, c.y - ry * 0.75f, c.x, c.y - ry);
        /* the city upside down in it */
        FillType f (pack->wipedSmall, AffineTransform::translation (-d.x / 6.0f, -d.y / 6.0f).scaled (-6.0f * r / 230.0f, -6.0f * ry / 290.0f).translated (c));
        g.setFillType (f); g.fillPath (shape);
        g.setGradientFill (ColourGradient (Colour (0xff9fd4ff).withAlpha (0.02f), c.x, c.y - ry * 0.3f, Colour (0xffffc9a8).withAlpha (0.20f), c.x, c.y + ry, false)); g.fillPath (shape);      /* it gathers the light below */
        ColourGradient rim (Colours::black.withAlpha (0.0f), c.x, c.y + ry * 0.1f, Colours::black.withAlpha (0.46f), c.x + r * 1.05f, c.y + ry * 0.1f, true); rim.addColour (0.55, Colours::black.withAlpha (0.04f));
        g.setGradientFill (rim); g.fillPath (shape);
        g.setColour (Colours::white.withAlpha (0.28f)); g.fillEllipse (c.x - r * 0.45f, c.y - ry * 0.35f, r * 0.38f, r * 0.28f);
        g.setColour (Colour (0xffbfe6ff).withAlpha (0.12f)); g.strokePath (shape, PathStrokeType (0.7f));
    }
}

void CityWindow::paint (Graphics& g)
{
    g.fillAll (theme::dark (0xff05080c));
    if (! pack->ready || pic.isEmpty()) return;
    pack->toCard();
    if (lamps.empty()) step (0.04);
    g.setImageResamplingQuality (Graphics::mediumResamplingQuality);
    far = pic.translated (-eye.x * 10.0f, -eye.y * 5.0f);
    g.drawImage (pack->on, far);
    const auto clip = g.getClipBounds().toFloat();
    for (auto& l : lamps)
    {
        if (l.a < 0.012f) continue;
        const auto& p = pack->patches[(size_t) l.patch];
        const auto r = Rectangle<float> (out (p.area.getX(), p.area.getY()), out (p.area.getRight(), p.area.getBottom()));
        if (! r.intersects (clip)) continue;
        g.setOpacity (jmin (1.0f, l.a)); g.drawImage (p.im, r);
    }
    g.setOpacity (1.0f);
    paintStorm (g);
    paintCar (g);
    if (theme::calm()) g.fillAll (Colours::black.withAlpha (0.25f));
    /* no frame and no cut: above and below it sinks into the dark of the room, at the sides the channels take its light */
    const auto b = getLocalBounds().toFloat(); const Colour night = theme::dark (0xff05080c);
    auto fade = [&g] (Rectangle<float> r, Colour c, Point<float> from, Point<float> to) { g.setGradientFill (ColourGradient (c, from.x, from.y, c.withAlpha (0.0f), to.x, to.y, false)); g.fillRect (r); };
    fade (b.withHeight (b.getHeight() * 0.26f), night, { 0, 0 }, { 0, b.getHeight() * 0.26f });
    fade (b.withTop (b.getBottom() - 170), night, { 0, b.getBottom() - 8 }, { 0, b.getBottom() - 170 });
    const float e = jmin (110.0f, b.getWidth() * 0.26f);
    fade (b.withWidth (e), night.withAlpha (0.55f), { 0, 0 }, { e, 0 });
    fade (b.withLeft (b.getRight() - e), night.withAlpha (0.55f), { b.getRight(), 0 }, { b.getRight() - e, 0 });
    /* the glass itself: its drops stay where they are. And what mirrors in it from this side */
    g.drawImage (pack->drops, pic);
    paintDrops (g);
    paintMirrors (g);
}
