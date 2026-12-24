/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
#include "CityWindow.h"
#include "Hologram.h"
#include "Light.h"
#include <BinaryData.h>
using namespace theme;

namespace
{
constexpr int picW = 1770, picH = 1546, numLanes = 5;
const Rectangle<float> board ((544 - 57) * 2.0f, (360 - 53) * 2.0f, 136 * 2.0f, 304 * 2.0f);      /* the wall of light (tools/citywindow/bake.c) */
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
    Image on, wiped, wipedSmall, head, tail;
    std::vector<Patch> patches;
    uint8 lane[numLanes][128] {};
    std::atomic<bool> ready { false }, stop { false };
    std::unique_ptr<std::thread> reader;
    Pack() { reader = std::make_unique<std::thread> ([this] { ready = read(); }); }
    ~Pack() { stop = true; if (reader && reader->joinable()) reader->join(); }
    void wait() { while (! ready && ! stop) Thread::sleep (5); }
    bool read()
    {
        MemoryInputStream in (BinaryData::city_bin, (size_t) BinaryData::city_binSize, false);
        char tag[4]; if (in.read (tag, 4) != 4 || std::memcmp (tag, "CITY", 4) != 0) return false;
        const int w = in.readInt(), h = in.readInt(), a = in.readInt(), b = in.readInt(), n = in.readInt();
        if (w != picW || h != picH || a <= 0 || b <= 0 || n < 0 || n > 2000) return false;
        const auto* d = reinterpret_cast<const char*> (BinaryData::city_bin);
        auto image = [&] (int len) { auto i = ImageFileFormat::loadFrom (d + in.getPosition(), (size_t) len); in.skipNextBytes (len); return i; };
        on = image (a); wiped = image (b);
        if (! on.isValid() || ! wiped.isValid()) return false;
        wipedSmall = wiped.rescaled (picW / 6, picH / 6, Graphics::mediumResamplingQuality);
        for (int i = 0; i < n && ! stop; ++i)
        {
            Patch p; const int x = in.readInt(), y = in.readInt(), pw = in.readInt(), ph = in.readInt(); p.type = in.readInt(); const int len = in.readInt();
            auto rgb = image (len); if (! rgb.isValid()) return false;
            p.area = Rectangle<int> (x, y, pw * 2, ph * 2).toFloat();
            /* soft edges, so nobody sees where a patch ends */
            p.im = Image (Image::ARGB, pw, ph, true, SoftwareImageType());
            Image::BitmapData s (rgb, Image::BitmapData::readOnly), o (p.im, Image::BitmapData::writeOnly);
            for (int yy = 0; yy < ph; ++yy) for (int xx = 0; xx < pw; ++xx)
                o.setPixelColour (xx, yy, s.getPixelColour (xx, yy).withAlpha (jlimit (0.0f, 1.0f, (float) jmin (xx, pw - 1 - xx, yy, ph - 1 - yy) / 8.0f)));
            patches.push_back (std::move (p));
        }
        if (in.read (lane, sizeof lane) != (int) sizeof lane) return false;
        head = car (Colour (0xfff4e9c8)); tail = car (Colour (0xffff3a22));
        return true;
    }
    static Image car (Colour c)      /* two lamps out of focus in the wet air, and the light they drag along */
    {
        Image im (Image::ARGB, 96, 40, true, SoftwareImageType());
        Graphics g (im);
        const float y = 20;
        g.setGradientFill (ColourGradient (c.withAlpha (0.22f), 66, y, c.withAlpha (0.0f), 66, y + 19, true)); g.fillEllipse (47, 1, 38, 38);
        g.setGradientFill (ColourGradient (c.withAlpha (0.35f), 60, y, c.withAlpha (0.0f), 4, y, false)); g.fillEllipse (4, y - 2.5f, 64, 5);
        for (float x : { 61.0f, 70.0f }) { g.setColour (c.withAlpha (0.55f)); g.fillEllipse (x - 5, y - 5, 10, 10); g.setColour (c.brighter (0.4f).withAlpha (0.75f)); g.fillEllipse (x - 3.6f, y - 3.6f, 7.2f, 7.2f); }
        return im;
    }
    /* on the graphics card: only the window's own thread may do that */
    bool native = false;
    void toCard()
    {
        if (native) return;
        native = true;
        for (auto* i : { &on, &wiped, &wipedSmall, &head, &tail }) *i = NativeImageType().convert (*i);
        for (auto& p : patches) p.im = NativeImageType().convert (p.im);
    }
};

juce::String CityWindow::check()
{
    SharedResourcePointer<Pack> p; p->wait();
    int kinds[6] {}; for (auto& x : p->patches) ++kinds[jlimit (0, 5, x.type)];
    return ! p->on.isValid() ? "the picture is missing" : kinds[1] < 60 || kinds[2] < 5 || kinds[3] < 10 || kinds[5] < 3 ? "lights are missing" : "";
}

CityWindow::CityWindow() { setInterceptsMouseClicks (false, false); setOpaque (true); last = Time::getMillisecondCounterHiRes() * 0.001; startTimerHz (24); }
CityWindow::~CityWindow() = default;
float CityWindow::k() const { return pic.getWidth() / (float) picW; }

void CityWindow::setPlace (Rectangle<int> whole)
{
    /* it always covers the whole place behind the channels: they stand in front of it like people at a window */
    const float s = jmax ((float) whole.getWidth() / (float) picW, (float) whole.getHeight() / (float) picH);
    const auto p = Rectangle<float> ((float) picW * s, (float) picH * s).withCentre (whole.toFloat().getCentre()).translated ((float) -getX(), (float) -getY());
    if (p != pic) { pic = p; repaint(); }
}

void CityWindow::jump (double seconds)
{
    pack->wait();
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
            if (type == 1) { l.kind = d < 0.05f ? 1 : d < 0.12f ? 2 : 0; l.off = rnd.nextFloat() < 0.3f; l.next = now + 15.0 + 600.0 * rnd.nextDouble(); l.a = l.off ? 1.0f : 0.0f; }
            else if (type == 5) l.kind = d < 0.35f ? 0 : d < 0.75f ? 1 : 2;
            else l.kind = d < 0.26f ? 0 : d < 0.52f ? 1 : d < 0.68f ? 2 : d < 0.86f ? 3 : 4;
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
            speed = 0.25f;
        }
        else if (type == 2) { const float ph = std::fmod (t / (1.7f + 1.6f * hash ((int) l.seed)) + l.seed, 1.0f); want = ph < 0.35f ? 0.0f : 0.88f; speed = 0.22f; }
        else if (type == 5)                                /* one letter: dead, nervous, or weak */
        {
            const float n = noise (t * 9.0f + l.seed), mood = noise (t * 0.21f + l.seed * 3.0f);
            want = l.kind == 0 ? 0.92f : l.kind == 1 ? (mood > 0.55f ? (n > 0.5f ? 0.95f : 0.1f) : 0.15f) : 0.5f + 0.25f * n;
        }
        else                                               /* a sign: each was made by somebody else */
        {
            const float hum = noise (t * 13.0f + l.seed);
            switch (l.kind)
            {
                case 0:  want = 0.05f + 0.05f * std::sin (t * (0.4f + 0.5f * hash ((int) l.seed)) + l.seed); break;              /* good work: it only breathes */
                case 1:  want = 0.04f + 0.13f * hum; break;                                                                    /* cheap transformer: it hums */
                case 2:  { const float bad = noise (t * 0.09f + l.seed); want = bad > 0.80f ? (hum > 0.45f ? 0.8f : 0.1f) : 0.10f + 0.05f * hum; } break;   /* a loose contact, now and then */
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
    /* the drops that run: they stick, let go, wander a little, and wipe the glass behind them */
    if (drops.empty())
        for (int i = 0; i < 11; ++i) { Drop d; d.x = rnd.nextFloat() * (float) picW; d.y = rnd.nextFloat() * (float) picH; d.r = 9 + 6 * rnd.nextFloat(); d.p = rnd.nextFloat() * 6.28f; d.hold = rnd.nextFloat() * 5; drops.push_back (d); }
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
    step (jmin (1.0, t - last)); last = t;
    repaint();
}

void CityWindow::paintCars (Graphics& g)
{
    struct Lane { float x0, y0, x1, y1, speed; bool white; float size; int cars; };
    static const Lane lanes[numLanes] = { { -40, 330, 1040, 250, 0.026f, true, 0.55f, 17 }, { 1040, 285, -40, 372, 0.022f, false, 0.58f, 16 }, { 470, 560, 452, -30, 0.030f, true, 0.5f, 9 },
                                          { -60, 520, 1060, 395, 0.040f, true, 1.0f, 9 }, { 1060, 470, -60, 600, 0.036f, false, 1.08f, 9 } };
    for (int i = 0; i < numLanes; ++i)
    {
        const auto& l = lanes[i];
        const float ang = std::atan2 (l.y1 - l.y0, l.x1 - l.x0);
        for (int c = 0; c < l.cars; ++c)
        {
            const float own = hash (i * 100 + c), u = (float) std::fmod ((double) c / l.cars + own * 0.05 + now * l.speed * (0.94 + 0.12 * own), 1.0);
            const float see = (float) pack->lane[i][jlimit (0, 127, (int) (u * 127.0f))] / 255.0f;
            if (see < 0.03f) continue;                      /* behind a tower */
            const float off = (hash (i * 100 + c + 50) - 0.5f) * 14.0f + 2.0f * (float) std::sin (now * 0.7 + c);
            const auto p = at ((l.x0 + (l.x1 - l.x0) * u - 57) * 2.0f, (l.y0 + (l.y1 - l.y0) * u - 53 + off) * 2.0f);
            const auto& im = l.white != (i == 2 && c % 2 == 0) ? pack->head : pack->tail;
            const float s = l.size * k() * 1.15f;
            g.setOpacity (see * (i < 3 ? 0.62f : 0.8f));
            g.drawImageTransformed (im, AffineTransform::translation (-66.0f, -20.0f).scaled (s).rotated (ang).translated (p));
        }
    }
    g.setOpacity (1.0f);
}

void CityWindow::paintHer (Graphics& g)
{
    const auto r = Rectangle<float> (board.getWidth(), board.getHeight()).withPosition (board.getPosition()).reduced (7.0f);
    const auto box = Rectangle<float> (at (r.getX(), r.getY()), at (r.getRight(), r.getBottom()));
    if (! g.getClipBounds().toFloat().intersects (box)) return;
    const int clips = Hologram::clipCount();
    float tear = 0;
    if (clips > 0)
    {
        const int fps = Hologram::clipRate();
        if (herClip < 0 || now - herStart > 7.5 + 4.0 * hash (herClip + (int) herStart)) { const int was = herClip; do herClip = rnd.nextInt (clips); while (clips > 1 && herClip == was); herStart = now; herFrom = 0.15f + 0.3f * rnd.nextFloat(); herFrame = -1; }
        const int n = Hologram::clipFrames (herClip), f = n > 0 ? (int) (herFrom * (float) n + (now - herStart) * fps) % n : -1;
        if (f >= 0 && (f != herFrame || ! her.isValid())) { her = NativeImageType().convert (Hologram::clipPicture (herClip, f, 120)); herFrame = f; }      /* (small: she is far away and out of focus) */
        const double since = now - herStart;
        if (since < 0.35 || noise ((float) now * 0.8f) > 0.94f) tear = 1.0f;
    }
    Graphics::ScopedSaveState st (g);
    g.reduceClipRegion (box.toNearestInt());
    const float bright = 0.85f + 0.15f * noise ((float) now * 7.0f);
    g.setGradientFill (ColourGradient (Colour (0xff1fb6d8).withAlpha (0.20f * bright), box.getCentreX(), box.getCentreY(), Colour (0xff0a2b3a).withAlpha (0.10f), box.getCentreX(), box.getBottom(), true)); g.fillRect (box);
    if (her.isValid())
    {
        const float h = box.getHeight() * 1.10f, w = h * (float) her.getWidth() / (float) her.getHeight();
        const auto place = Rectangle<float> (w, h).withCentre ({ box.getCentreX(), box.getY() + h * 0.5f - box.getHeight() * 0.035f });
        g.setImageResamplingQuality (Graphics::mediumResamplingQuality);
        const int bands = tear > 0 ? 7 : 1;
        for (int b = 0; b < bands; ++b)                    /* the wall loses its lines for a moment: a cut */
        {
            Graphics::ScopedSaveState s2 (g);
            const auto band = Rectangle<float> (box.getX(), box.getY() + box.getHeight() * (float) b / (float) bands, box.getWidth(), box.getHeight() / (float) bands + 1.0f);
            if (bands > 1) g.reduceClipRegion (band.toNearestInt());
            const float dx = bands > 1 ? (hash ((int) (now * 18) * 7 + b) - 0.5f) * 0.28f * box.getWidth() : 0.0f;
            g.setOpacity (0.95f * bright); g.drawImage (her, place.translated (dx, 0));
            g.setOpacity (0.35f * bright); g.drawImage (her, place.translated (dx + 1.5f * k(), 0));
        }
    }
    g.setOpacity (1.0f);
    /* rows of light, a darker one that wanders, and her name */
    for (float y = box.getY(); y < box.getBottom(); y += jmax (2.0f, 5.0f * k())) { g.setColour (Colours::black.withAlpha (0.20f)); g.fillRect (box.getX(), y, box.getWidth(), jmax (0.8f, 1.6f * k())); }
    const float roll = box.getY() + (float) std::fmod (now * 0.11, 1.0) * box.getHeight();
    g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.0f), 0, roll - 40 * k(), Colours::white.withAlpha (0.05f), 0, roll, false)); g.fillRect (box.getX(), roll - 40 * k(), box.getWidth(), 40 * k());
    const auto name = box.withTop (box.getBottom() - 74.0f * k());
    g.setGradientFill (ColourGradient (Colours::black.withAlpha (0.0f), 0, name.getY() - 40 * k(), Colours::black.withAlpha (0.55f), 0, name.getBottom(), false)); g.fillRect (name.withTop (name.getY() - 40 * k()));
    g.setFont (font (50.0f * k()));
    for (float o : { 3.0f, 1.5f }) for (int q = 0; q < 6; ++q) { g.setColour (Colour (0xffff2f8a).withAlpha (0.10f * bright)); g.drawText ("D4WN", name.translated (o * k() * std::cos ((float) q), o * k() * std::sin ((float) q)), Justification::centred, false); }
    g.setColour (Colour (0xffff9cc8).withAlpha (0.75f * bright)); g.drawText ("D4WN", name, Justification::centred, false);
}

void CityWindow::paintDrops (Graphics& g)
{
    const auto place = AffineTransform::scale (k()).translated (pic.getX(), pic.getY());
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
            FillType f (pack->wiped, place); f.setOpacity (0.22f + 0.2f * (float) part);
            g.setFillType (f); g.fillPath (wide);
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
    g.drawImage (pack->on, pic);
    paintHer (g);
    const auto clip = g.getClipBounds().toFloat();
    for (auto& l : lamps)
    {
        if (l.a < 0.012f) continue;
        const auto& p = pack->patches[(size_t) l.patch];
        const auto r = Rectangle<float> (at (p.area.getX(), p.area.getY()), at (p.area.getRight(), p.area.getBottom()));
        if (! r.intersects (clip)) continue;
        g.setOpacity (jmin (1.0f, l.a)); g.drawImage (p.im, r);
    }
    g.setOpacity (1.0f);
    paintCars (g);
    paintDrops (g);
    /* the room is dark: the frame of the window takes some light */
    if (theme::calm()) g.fillAll (Colours::black.withAlpha (0.30f));
    const auto b = getLocalBounds().toFloat();
    const float e = jmin (70.0f, b.getWidth() * 0.2f);
    for (int side = 0; side < 2; ++side) { const float x0 = side == 0 ? 0.0f : b.getRight(), x1 = side == 0 ? e : b.getRight() - e; g.setGradientFill (ColourGradient (Colours::black.withAlpha (0.65f), x0, 0, Colours::black.withAlpha (0.0f), x1, 0, false)); g.fillRect (Rectangle<float>::leftTopRightBottom (jmin (x0, x1), 0, jmax (x0, x1), b.getBottom())); }
    g.setGradientFill (ColourGradient (Colours::black.withAlpha (0.0f), 0, b.getBottom() - 90, Colours::black.withAlpha (0.5f), 0, b.getBottom(), false)); g.fillRect (b.withTop (b.getBottom() - 90));
}
