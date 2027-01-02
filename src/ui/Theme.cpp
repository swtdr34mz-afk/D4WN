/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
#include "Theme.h"
#include "BinaryData.h"
#include <map>

namespace theme
{
static File lookFile() { return d4wnHome().getChildFile ("look.txt"); }
bool graphite() { static const bool on = lookFile().loadFileAsString().trim() == "graphite"; return on; }
bool graphiteNext() { return lookFile().loadFileAsString().trim() == "graphite"; }
void setGraphite (bool on) { lookFile().getParentDirectory().createDirectory(); lookFile().replaceWithText (on ? "graphite" : "night"); }
static File lightsFile() { return d4wnHome().getChildFile ("lights.txt"); }
bool calm() { static const bool on = lightsFile().loadFileAsString().trim() == "calm"; return on; }
static File tipsFile() { return d4wnHome().getChildFile ("tips.txt"); }
static bool& tipsNow() { static bool on = tipsFile().loadFileAsString().trim() == "mouse"; return on; }
bool tipsAtMouse() { return tipsNow(); }
void setTipsAtMouse (bool on) { tipsNow() = on; tipsFile().getParentDirectory().createDirectory(); tipsFile().replaceWithText (on ? "mouse" : "bottom"); }
bool calmNext() { return lightsFile().loadFileAsString().trim() == "calm"; }
void setCalm (bool on) { lightsFile().getParentDirectory().createDirectory(); lightsFile().replaceWithText (on ? "calm" : "neon"); }
Colour calmed (Colour c)
{
    float h = c.getHue(), s = c.getSaturation(), v = c.getBrightness();
    if (h > 0.44f && h < 0.64f) h += (0.46f - h) * 0.35f;      /* the blues are what tires the eyes */
    return Colour::fromHSV (h, s * 0.55f, v * (1.0f - 0.24f * s), c.getFloatAlpha());
}
Colour lamp (Colour c) { return calm() ? calmed (c) : c; }
Colour dark (uint32 argb)
{
    const Colour c (argb);
    if (! graphite()) return c;
    /* lift towards graphite #191919: take out the night blue, raise the floor, keep the steps between surfaces */
    auto ch = [&] (uint8 v) { const float avg = (c.getRed() + c.getGreen() + c.getBlue()) / 3.0f;
                              const float n = v + (avg - v) * 0.75f;
                              return (uint8) jlimit (0, 255, roundToInt (22.0f + n * 0.75f)); };
    return Colour (ch (c.getRed()), ch (c.getGreen()), ch (c.getBlue()), c.getAlpha());
}
namespace
{
    struct Res
    {
        Typeface::Ptr bold = Typeface::createSystemTypefaceFor (BinaryData::ChakraPetchSemiBold_ttf, BinaryData::ChakraPetchSemiBold_ttfSize);
        Typeface::Ptr semi = Typeface::createSystemTypefaceFor (BinaryData::ChakraPetchMedium_ttf, BinaryData::ChakraPetchMedium_ttfSize);
        Typeface::Ptr heavy = Typeface::createSystemTypefaceFor (BinaryData::ChakraPetchBold_ttf, BinaryData::ChakraPetchBold_ttfSize);
        Typeface::Ptr anton = Typeface::createSystemTypefaceFor (BinaryData::AntonRegular_ttf, BinaryData::AntonRegular_ttfSize);
        Image tag = ImageCache::getFromMemory (BinaryData::swtdr34mztag_png, BinaryData::swtdr34mztag_pngSize);
    };
    Res* res = nullptr;
    Res& R() { if (res == nullptr) res = new Res(); return *res; }
}

Colour trackColour (int i)
{
    static const uint32 pal[] = { 0xff00d4ff, 0xffff3b6b, 0xffffb020, 0xff3ddc84, 0xff8b5cff, 0xffff6a2b, 0xff2f8cff, 0xffff4fd8,
                                  0xffc6f432, 0xff19e3c4 };
    return Colour (pal[(size_t) ((i % 10) + 10) % 10]);
}

static const std::pair<uint32, const char*> paints[clipColours] = {
    { 0xff00d4ff, "Cyan" }, { 0xff2f8cff, "Blue" }, { 0xff8b5cff, "Violet" }, { 0xffff4fd8, "Pink" }, { 0xffff3b6b, "Signal red" }, { 0xffff6a2b, "Orange" },
    { 0xffffb020, "Sodium" }, { 0xffffe14d, "Yellow" }, { 0xffc6f432, "Lime" }, { 0xff3ddc84, "Green" }, { 0xff19e3c4, "Teal" }, { 0xffc4562a, "Rust" },
    { 0xff3f57b5, "Night blue" }, { 0xffa8325f, "Wine" }, { 0xff6f8f3f, "Moss" }, { 0xffd9b48a, "Sand" }, { 0xff8a93a3, "Smoke" }, { 0xffe8edf2, "White" } };
Colour clipColour (int i) { return Colour (paints[(size_t) jlimit (0, clipColours - 1, i)].first); }
const char* clipColourName (int i) { return paints[(size_t) jlimit (0, clipColours - 1, i)].second; }

Font font (float h, bool bold) { return Font (FontOptions (bold ? R().bold : R().semi).withHeight (h)); }
Font mono (float h) { return Font (FontOptions (R().heavy).withHeight (h)); }
/* fonts by point size (as a drawing program sizes them): 0 Chakra Petch SemiBold, 1 Anton */
Font fontPt (float pt, int style) { return Font (FontOptions (style == 1 ? R().anton : R().bold).withPointHeight (pt)); }
Font poster (float h) { return Font (FontOptions (R().anton).withHeight (h)); }   /* Anton: the condensed poster type (4AM's night look) */

void releaseCaches() { delete res; res = nullptr; }

/* the shape of every panel and button: softly rounded (the cut corners looked too hard) */
Path chamfer (Rectangle<float> r, float c)
{
    Path p;
    p.addRoundedRectangle (r, jmin (c * 0.75f, r.getHeight() * 0.35f, r.getWidth() * 0.35f));
    return p;
}

/* panels: plain dark, no texture - like the SWTD plugins' studio views */
void coat (Graphics& g, Rectangle<int> a, Rectangle<int> w, uint32, Colour base)
{
    if (a.isEmpty()) return;
    g.setColour (base);
    g.fillRect (a);
    ignoreUnused (w);
}

void well (Graphics& g, Rectangle<float> r, float corner)
{
    g.setColour (WELL);
    g.fillRoundedRectangle (r, corner);
    g.setGradientFill (ColourGradient (Colour (0x60000000), r.getX(), r.getY(), Colours::transparentBlack, r.getX(), r.getY() + 6, false));
    g.fillRoundedRectangle (r, corner);
    g.setColour (LINE);
    g.drawRoundedRectangle (r.reduced (0.5f), corner, 1.0f);
}

float lampLevel (uint32 seed, int i)
{
    Random rnd ((int64) seed * 7919 + i * 104729 + 17);
    const float x = rnd.nextFloat();
    return x < 0.08f ? 0.6f + 0.1f * rnd.nextFloat()     /* a tired lamp */
                     : 0.84f + 0.2f * rnd.nextFloat();
}

Colour lampTint (Colour c, uint32 seed, int i)
{
    Random rnd ((int64) seed * 6151 + i * 3571 + 5);
    const float h = c.getHue() + (rnd.nextFloat() - 0.5f) * 0.022f;
    return Colour::fromHSV (h - std::floor (h), jlimit (0.0f, 1.0f, c.getSaturation() * (0.9f + 0.18f * rnd.nextFloat())),
                            c.getBrightness() * lampLevel (seed, i), c.getFloatAlpha());
}

void dust (Graphics& g, Rectangle<float> r, uint32 seed, float amount)
{
    if (r.isEmpty()) return;
    Random rnd ((int64) seed * 2654435761u + (int64) r.getWidth() * 31 + (int64) r.getHeight());
    const int n = jlimit (0, 9, roundToInt (r.getWidth() * r.getHeight() / 5200.0f * amount * (0.5f + rnd.nextFloat())));
    for (int i = 0; i < n; ++i)
    {
        const float x = r.getX() + rnd.nextFloat() * r.getWidth(), y = r.getY() + rnd.nextFloat() * r.getHeight();
        const float s = 0.7f + rnd.nextFloat() * rnd.nextFloat() * 1.4f;
        g.setColour (Colour (0xffd8dde0).withAlpha (0.07f + 0.15f * rnd.nextFloat()));
        g.fillEllipse (x, y, s, s * (0.7f + 0.5f * rnd.nextFloat()));
    }
    /* a hair: rarely, thin, softly curved */
    if (rnd.nextFloat() < 0.22f * amount && r.getWidth() > 30 && r.getHeight() > 12)
    {
        const float x = r.getX() + rnd.nextFloat() * r.getWidth(), y = r.getY() + rnd.nextFloat() * r.getHeight();
        const float len = 6.0f + rnd.nextFloat() * jmin (18.0f, r.getWidth() * 0.3f), a = rnd.nextFloat() * MathConstants<float>::twoPi;
        const float bend = (rnd.nextFloat() - 0.5f) * len * 0.6f;
        Path p;
        p.startNewSubPath (x, y);
        p.quadraticTo (x + std::cos (a) * len * 0.5f - std::sin (a) * bend, y + std::sin (a) * len * 0.5f + std::cos (a) * bend,
                       x + std::cos (a) * len, y + std::sin (a) * len);
        g.saveState();
        g.reduceClipRegion (r.toNearestInt());
        g.setColour (Colour (0xffcfd4d6).withAlpha (0.13f));
        g.strokePath (p, PathStrokeType (0.6f));
        g.restoreState();
    }
}

void glass (Graphics& g, Rectangle<float> r)
{
    g.setGradientFill (ColourGradient (Colour (0x10ffffff), r.getX(), r.getY(), Colours::transparentWhite, r.getX() + r.getWidth() * 0.4f, r.getBottom(), false));
    g.fillRect (r);
    g.setColour (Colour (0x0cffffff));
    g.drawHorizontalLine ((int) r.getY(), r.getX(), r.getRight());
    /* old screens: faint scanlines, and the dust on the glass */
    g.setColour (Colour (0x09000000));
    for (float y = r.getY() + 1.0f; y < r.getBottom(); y += 3.0f) g.drawHorizontalLine ((int) y, r.getX(), r.getRight());
    dust (g, r, (uint32) (r.getX() * 13 + r.getY() * 7), 1.2f);
}

void glowText (Graphics& g, const String& s, Rectangle<float> r, Justification j, float h, Colour c)
{
    g.setFont (mono (h));
    const float rad[] = { 3.0f, 1.5f };
    const float k0 = calm() ? 0.4f : 1.0f, al[] = { 0.05f * k0, 0.12f * k0 };
    for (int k = 0; k < 2; ++k)
    {
        g.setColour (c.withAlpha (al[k]));
        for (int i = 0; i < 8; ++i)
        {
            float a = (float) i * MathConstants<float>::twoPi / 8;
            g.drawText (s, r.translated (std::cos (a) * rad[k], std::sin (a) * rad[k]), j, false);
        }
    }
    g.setColour (c.interpolatedWith (Colours::white, 0.4f));
    g.drawText (s, r, j, false);
}

void synth (Graphics& g, Rectangle<float> r, bool open, Colour light)
{
    const auto b = Rectangle<float> (17.0f, 13.0f).withPosition (std::floor (r.getCentreX() - 8.5f) + 0.5f, std::floor (r.getCentreY() - 6.5f) + 0.5f);
    if (open)
    {
        for (int k = 3; k >= 1; --k) { g.setColour (light.withAlpha (0.10f)); g.fillRoundedRectangle (b.expanded ((float) k * 1.5f), 2.0f + (float) k); }
        g.setColour (light); g.fillRoundedRectangle (b, 2.0f);
    }
    const Colour ink = open ? dark (0xff050607) : light.interpolatedWith (TEXT, 0.25f);
    g.setColour (ink);
    if (! open) g.drawRoundedRectangle (b, 2.0f, 1.0f);
    for (float x : { 4.0f, 8.5f }) g.fillEllipse (Rectangle<float> (2.6f, 2.6f).withCentre ({ b.getX() + x, b.getY() + 3.4f }));
    g.fillRect (b.getX() + 11.5f, b.getY() + 2.9f, 3.0f, 1.0f);
    g.fillRect (b.getX() + 1.0f, b.getY() + 6.0f, b.getWidth() - 2.0f, 1.0f);
    for (float x : { 4.0f, 8.0f, 12.0f }) g.fillRect (b.getX() + x, b.getY() + 7.0f, 1.0f, b.getHeight() - 7.5f);
}

void group (Graphics& g, Rectangle<float> r)
{
    g.setColour (theme::dark (0xff050609).withAlpha (0.82f)); g.fillRoundedRectangle (r, 6.0f);
    /* a hairline that catches the light of both sides: teal from the left, sodium from the right */
    ColourGradient line (TEAL.withAlpha (calm() ? 0.14f : 0.26f), r.getX(), r.getY(), SODIUM.withAlpha (calm() ? 0.14f : 0.28f), r.getRight(), r.getBottom(), false); line.addColour (0.5, Colours::white.withAlpha (0.045f));
    g.setGradientFill (line); g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, 1.0f);
}
Colour flatInk (bool on, bool hot, Colour light) { return on ? light.interpolatedWith (Colours::white, 0.62f) : TEXT.withAlpha (hot ? 1.0f : 0.70f); }
void flat (Graphics& g, Rectangle<float> r, bool on, bool hot, Colour light)
{
    if (on)
    {
        g.setColour (theme::dark (0xff07080b)); g.fillRoundedRectangle (r, 4.0f);
        g.setGradientFill (ColourGradient (light.withAlpha (0.20f), 0, r.getY(), light.withAlpha (0.58f), 0, r.getBottom(), false)); g.fillRoundedRectangle (r, 4.0f);      /* the tube is at the lower edge, its light climbs */
        g.setColour (light.withAlpha (0.75f)); g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, 1.0f);
        /* the tube: clear of the frame, with the dark of the key below it. No light around the key (asked for: a tester found the glow too much and the tube on the edge) */
        const float up = r.getHeight() < 25.0f ? 3.0f : 4.0f;
        g.setColour (light.interpolatedWith (Colours::white, 0.55f)); g.fillRoundedRectangle ({ r.getX() + 7.0f, std::round (r.getBottom() - up) - 2.0f, r.getWidth() - 14.0f, 2.0f }, 1.0f);
    }
    else if (hot) { g.setColour (Colours::white.withAlpha (0.075f)); g.fillRoundedRectangle (r, 4.0f); }
}
/* smoke over the city: teal on the left, a sodium glow in the middle, magenta far right. Faint: it is the wall behind the buttons */
void smog (Graphics& g, Rectangle<float> r, bool below)
{
    const float k = calm() ? 0.4f : 1.0f, y = below ? r.getBottom() + 30.0f : r.getY() - 40.0f;
    auto lamp = [&] (float at, float wide, Colour c, float a) {
        const float x = r.getX() + r.getWidth() * at; Graphics::ScopedSaveState save (g); g.reduceClipRegion (r.toNearestInt());
        g.addTransform (AffineTransform::scale (wide, 1.0f, x, y));
        g.setGradientFill (ColourGradient (c.withAlpha (a * k), x, y, c.withAlpha (0.0f), x, y + (below ? -120.0f : 120.0f), true)); g.fillRect (Rectangle<float> (x - 130.0f, r.getY() - 2.0f, 260.0f, r.getHeight() + 4.0f)); };
    if (below) { lamp (0.5f, 5.2f, SODIUM, 0.34f); lamp (0.10f, 3.2f, TEAL, 0.24f); lamp (0.92f, 3.0f, MAGENTA, 0.24f); }
    else { lamp (0.04f, 3.4f, VIOLET, 0.26f); lamp (0.45f, 4.2f, TEAL, 0.15f); lamp (0.93f, 3.6f, SODIUM, 0.24f); }
}

void cap (Graphics& g, Rectangle<float> r, float on, uint32 seed, Colour light)
{
    /* the SWTD button: digital and minimal, two colours - a dark field with a hairline in the light colour,
       on: filled with the light. Square, no gloss, no gradient */
    r = r.reduced (0.5f);
    if (on <= 0.0f)
    {
        g.setColour (theme::dark (0xff0c0d10));
        g.fillRect (r);
        g.setColour (light.withAlpha (0.28f));
        g.drawRect (r, 1.0f);
        dust (g, r.reduced (2.0f), seed, 0.6f);
    }
    else
    {
        /* lit from within like a lamp behind frosted plastic: brightest in the middle, every lamp a little different */
        float neon = 0.9f + 0.12f * breath();
        if (seed != 0 && seed == flickerSeed()) neon *= flickerLevel();
        if (ignite() < 1.0f && ! calm()) neon *= jlimit (0.15f, 1.0f, ignite() + 0.5f * (float) ((seed * 2654435761u >> 16) & 0xff) / 255.0f * (ignite() > 0.2f ? 1.0f : 0.0f));
        const Colour l = lampTint (light, seed, 0).withMultipliedBrightness (neon);
        g.setColour (l.withMultipliedBrightness (0.78f).withAlpha (on));
        g.fillRect (r);
        g.setGradientFill (ColourGradient (l.interpolatedWith (Colours::white, 0.18f).withAlpha (on * 0.55f), r.getCentreX(), r.getCentreY(),
                                           l.withAlpha (0.0f), r.getX(), r.getY(), true));
        g.fillRect (r);
        /* the light spills onto the panel around it: three soft rings */
        for (auto [e, a] : { std::pair { 1.0f, 0.32f }, { 2.5f, 0.16f }, { 4.5f, 0.08f } })
        {
            g.setColour (l.withAlpha (a * on * (calm() ? 0.45f : 1.0f)));
            g.drawRoundedRectangle (r.expanded (e), 1.5f + e, e > 1.0f ? 2.2f : 1.0f);
        }
        g.setColour (Colours::black.withAlpha (0.12f));
        g.drawRect (r, 1.0f);
        dust (g, r.reduced (2.0f), seed, 0.5f);
    }
}

void print (Graphics& g, const String& s, Rectangle<float> r, Justification j, float h, Colour c, int lines)
{
    g.setFont (font (h * 1.08f, true));
    g.setColour (c);
    if (lines == 1 && s.endsWith (" v"))      /* a menu opens here: the same arrow as in the bars, not a letter */
    {
        const String t = keys (s.dropLastCharacters (1).trimEnd());
        const float aw = 7.0f, gap = 5.0f, w = jmin (r.getWidth() - aw - gap, std::ceil (GlyphArrangement::getStringWidth (font (h * 1.08f, true), t)) + 1.0f), all = w + gap + aw;
        const float x = j.testFlags (Justification::left) ? r.getX() : j.testFlags (Justification::right) ? r.getRight() - all : r.getCentreX() - all * 0.5f;
        g.drawFittedText (t, Rectangle<float> (x, r.getY(), w, r.getHeight()).toNearestInt(), Justification::centredLeft, 1, 0.9f);
        const float ax = x + w + gap, ay = r.getCentreY(); Path p; p.addTriangle (ax, ay - 1.5f, ax + aw, ay - 1.5f, ax + aw * 0.5f, ay + 2.5f);
        g.setColour (c.withMultipliedAlpha (0.85f)); g.fillPath (p); return;
    }
    g.drawFittedText (keys (s), r.toNearestInt(), j, lines, 0.9f);
}

void makerTag (Graphics& g, Rectangle<float> r)
{
    auto& img = R().tag;
    if (! img.isValid()) return;
    g.setOpacity (0.6f);
    g.drawImage (img, r, RectanglePlacement::xRight | RectanglePlacement::yMid);
    g.setOpacity (1.0f);
}
void dawnLine (Graphics& g, Rectangle<float> r)
{
    ColourGradient gr (Colour (0xff5b2bff), r.getX(), 0, GLOW, r.getRight(), 0, false);
    gr.addColour (0.25, Colour (0xffff3b6b));
    gr.addColour (0.5, Colour (0xffffb020));
    g.setGradientFill (gr);
    g.fillRect (r);
    g.setGradientFill (ColourGradient (Colour (0xffffb020).withAlpha (0.1f + 0.14f * breath()), r.getCentreX(), r.getY(), Colours::transparentBlack, r.getCentreX(), r.getBottom() + 14, false));
    g.fillRect (r.withHeight (r.getHeight() + 14).withSizeKeepingCentre (r.getWidth() * 0.6f, r.getHeight() + 14));
}

/* the mark: a half disc resting on the horizon - a D turned on its back, and the sun the moment it rises.
   One colour, no rays, no gradient. */
void sun (Graphics& g, Rectangle<float> r)
{
    const float w = jmin (r.getWidth(), r.getHeight() * 1.6f), rad = w * 0.4f;
    const float cx = r.getCentreX(), base = r.getCentreY() + rad * 0.45f;
    Path p;
    p.addCentredArc (cx, base, rad, rad, 0, -MathConstants<float>::halfPi, MathConstants<float>::halfPi, true);
    p.closeSubPath();
    /* a warm haze behind it that breathes with the song */
    const float b = breath();
    g.setGradientFill (ColourGradient (Colour (0xffffb020).withAlpha (0.12f + 0.24f * b), cx, base - rad * 0.3f,
                                       Colour (0xffff3b6b).withAlpha (0.0f), cx + rad * 2.0f, base - rad * 0.3f, true));
    g.fillEllipse (cx - rad * 2.0f, base - rad * 2.2f, rad * 4.0f, rad * 3.4f);
    g.setColour (TEXT);
    g.fillPath (p);
    g.fillRect (cx - w * 0.5f, base + rad * 0.2f, w, jmax (2.5f, rad * 0.16f));
}
} // namespace theme

/* ------------------------------------------------------------------------------------ look --- */
D4wnLook::D4wnLook()
{
    using namespace theme;
    setColour (PopupMenu::backgroundColourId, theme::dark (0xff1b1e22));
    setColour (PopupMenu::textColourId, TEXT);
    setColour (PopupMenu::headerTextColourId, GLOW);
    setColour (PopupMenu::highlightedBackgroundColourId, GLOW.withAlpha (0.25f));
    setColour (PopupMenu::highlightedTextColourId, Colours::white);
    setColour (ResizableWindow::backgroundColourId, BG);
    setColour (DocumentWindow::backgroundColourId, BG);
    setColour (TextButton::buttonColourId, theme::dark (0xff2b2f34));
    setColour (TextButton::textColourOffId, TEXT);
    setColour (TextEditor::backgroundColourId, WELL);
    setColour (TextEditor::textColourId, TEXT);
    setColour (TextEditor::outlineColourId, LINE);
    setColour (ScrollBar::thumbColourId, LINE_HI);
    setColour (TooltipWindow::backgroundColourId, theme::dark (0xff1b1e22));
    setColour (TooltipWindow::textColourId, TEXT);
    setColour (ListBox::backgroundColourId, WELL);
    setColour (ListBox::textColourId, TEXT);
    setColour (TableHeaderComponent::backgroundColourId, COAT);
    setColour (TableHeaderComponent::textColourId, TEXT);
    setColour (ComboBox::backgroundColourId, WELL);
    setColour (ComboBox::textColourId, TEXT);
    setColour (Label::textColourId, TEXT);
    setColour (AlertWindow::backgroundColourId, COAT);
    setColour (AlertWindow::textColourId, TEXT);
    setDefaultSansSerifTypeface (font (14.0f, false).getTypefacePtr());
}

void D4wnLook::drawPopupMenuSectionHeader (Graphics& g, const Rectangle<int>& area, const String& name)
{
    auto r = area.reduced (14, 0);
    g.setColour (theme::GLOW.withAlpha (0.9f));
    g.setFont (theme::font (12.5f, true));
    g.drawText (name, r.withTrimmedTop (6), Justification::centredLeft, true);
    g.setColour (theme::GLOW.withAlpha (0.22f));
    g.fillRect (r.getX(), r.getBottom() - 2, r.getWidth(), 1);
}

/* TIPS AT THE MOUSE: the name in the light colour, then one line for each "  |  " of the text */
static TextLayout tipLayout (const String& text)
{
    AttributedString a;
    a.setJustification (Justification::topLeft);
    a.setLineSpacing (2.0f);
    const String t = theme::keys (text).replace ("  |  ", "\n");
    const String head = t.upToFirstOccurrenceOf (":", true, false);
    const bool named = head.endsWithChar (':') && head.length() < 30 && head == head.toUpperCase();
    if (named) a.append (head, theme::font (13.5f), theme::GLOW);
    a.append (named ? t.substring (head.length()) : t, theme::font (13.5f), theme::TEXT);
    TextLayout l;
    l.createLayout (a, 340.0f);
    return l;
}

Rectangle<int> D4wnLook::getTooltipBounds (const String& text, Point<int> mouse, Rectangle<int> screen)
{
    const auto l = tipLayout (text);
    const int w = (int) std::ceil (l.getWidth()) + 24, h = (int) std::ceil (l.getHeight()) + 16;
    /* below and right of the mouse; where the screen ends, on its other side. Never under the mouse itself */
    return Rectangle<int> (mouse.x + 14 + w > screen.getRight() ? mouse.x - w - 8 : mouse.x + 14,
                           mouse.y + 20 + h > screen.getBottom() ? mouse.y - h - 8 : mouse.y + 20, w, h).constrainedWithin (screen);
}

void D4wnLook::drawTooltip (Graphics& g, const String& text, int w, int h)
{
    const auto r = Rectangle<int> (w, h).toFloat();
    g.fillAll (theme::dark (0xff14171b));
    g.setColour (theme::GLOW.withAlpha (0.45f));
    g.drawRect (r, 1.0f);
    tipLayout (text).draw (g, r.reduced (12, 8));
}

void D4wnLook::drawPopupMenuBackground (Graphics& g, int w, int h)
{
    g.fillAll (theme::dark (0xff101215));
    g.setColour (theme::LINE_HI);
    g.drawRect (0, 0, w, h);
    g.setColour (theme::GLOW);
    g.fillRect (0, 0, w, 2);
}

void D4wnLook::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool over, bool down)
{
    theme::cap (g, b.getLocalBounds().toFloat().reduced (1.5f), b.getToggleState() ? 0.8f : 0.0f, (uint32) b.getName().hashCode());
    if (over || down) { g.setColour (Colours::white.withAlpha (down ? 0.08f : 0.04f)); g.fillRoundedRectangle (b.getLocalBounds().toFloat().reduced (2), 3); }
}

void D4wnLook::drawButtonText (Graphics& g, TextButton& b, bool, bool)
{
    theme::print (g, b.getButtonText(), b.getLocalBounds().toFloat().reduced (4, 0), Justification::centred,
                  jmin (14.0f, (float) b.getHeight() * 0.48f), b.getToggleState() ? theme::dark (0xff0b1215) : theme::TEXT);
}

/* ---------------------------------------------------------------------------------- knob --- */
void ArtKnob::paint (Graphics& g)
{
    /* the SWTD knob, as in the plugins: a ring of segments that light up to the value, a dot in the middle
       and a pointer - one look for every knob in D4WN */
    auto b = getLocalBounds().toFloat();
    const float size = jmin (d, b.getWidth(), b.getHeight() - (text ? 9.0f : 0.0f));
    auto r = b.withSizeKeepingCentre (size, size).reduced (1.5f);
    if (text) r = r.withY (b.getY() + 1.5f);
    const float v = get ? jlimit (0.0f, 1.0f, get()) : 0.5f;
    const float a0 = -0.75f * MathConstants<float>::pi, a1 = 0.75f * MathConstants<float>::pi;
    const float av = a0 + (a1 - a0) * v;
    const float cx = r.getCentreX(), cy = r.getCentreY(), R = r.getWidth() * 0.5f;
    const int n = jlimit (11, 25, roundToInt (size / 2.6f));
    const float len = jmax (3.0f, R * 0.26f), w = jmax (1.6f, R * 1.5f * MathConstants<float>::pi / (float) n * 0.55f);
    const float mid = 0.5f;
    {
        /* the glow: one soft arc behind the lit segments that fades outwards - not a halo per segment */
        const float lo = bipolar ? (v >= mid ? a0 + (a1 - a0) * mid : av) : a0;
        const float hi = bipolar ? (v >= mid ? av : a0 + (a1 - a0) * mid) : av;
        if (hi - lo > 0.01f)
        {
            const Colour l = light.withMultipliedBrightness (0.92f + 0.1f * theme::breath());
            const float rm = R - len * 0.5f;
            for (auto [extra, a] : { std::pair { 0.55f, 0.05f }, { 0.35f, 0.07f }, { 0.18f, 0.09f } })
            {
                Path arc;
                arc.addCentredArc (cx, cy, rm + len * extra * 0.5f, rm + len * extra * 0.5f, 0.0f, lo, hi, true);
                g.setColour (l.withAlpha (a));
                g.strokePath (arc, PathStrokeType (len * (1.0f + extra * 2.0f), PathStrokeType::curved, PathStrokeType::rounded));
            }
        }
    }
    for (int i = 0; i < n; ++i)
    {
        const float t = (float) i / (float) (n - 1);
        const float a = a0 + (a1 - a0) * t;
        const bool lit = bipolar ? (v >= mid ? (t >= mid - 1.0e-3f && t <= v + 0.5f / n) : (t <= mid + 1.0e-3f && t >= v - 0.5f / n))
                                 : t <= v + 0.5f / (float) n;
        const float r0 = R - len, r1 = R;
        Line<float> seg (cx + std::sin (a) * r0, cy - std::cos (a) * r0, cx + std::sin (a) * r1, cy - std::cos (a) * r1);
        if (lit)
        {
            const Colour l = theme::lampTint (light, var, i);
            g.setColour (l);
            g.drawLine (seg, w);
            g.setColour (l.interpolatedWith (Colours::white, 0.45f).withAlpha (0.6f));   /* the hot core of the lamp */
            g.drawLine (seg, jmax (0.7f, w * 0.3f));
            continue;
        }
        else g.setColour (theme::LINE_HI.withAlpha (0.85f));
        g.drawLine (seg, w);
    }
    /* the pointer from the dot to the inside of the ring */
    const float dot = jmax (3.0f, R * 0.22f);
    g.setColour (theme::dark (0xff0b0c0f));
    g.fillEllipse (cx - dot - 1.0f, cy - dot - 1.0f, (dot + 1.0f) * 2.0f, (dot + 1.0f) * 2.0f);
    g.setColour (theme::TEXT);
    g.drawLine (cx, cy, cx + std::sin (av) * (R - len - 2.5f), cy - std::cos (av) * (R - len - 2.5f), jmax (2.0f, R * 0.12f));
    g.fillEllipse (cx - dot, cy - dot, dot * 2.0f, dot * 2.0f);
    if (text) { g.setColour (theme::DIM); g.setFont (theme::mono (10.0f)); g.drawText (text(), b.removeFromBottom (11), Justification::centred); }
}

void ArtKnob::mouseDown (const MouseEvent& e) { if (e.mods.isPopupMenu() && onRightClick) { onRightClick(); repaint(); return; } start = get ? get() : 0.0f; }
void ArtKnob::mouseDrag (const MouseEvent& e)
{
    if (! set || e.mods.isPopupMenu()) return;
    const float sens = e.mods.isShiftDown() ? 600.0f : 150.0f;
    set (jlimit (0.0f, 1.0f, start - (float) e.getDistanceFromDragStartY() / sens));
    repaint();
}

/* --------------------------------------------------------------------------------- fader --- */
void ArtFader::paint (Graphics& g)
{
    using namespace theme;
    const float cx = (float) getWidth() * 0.5f + 6.0f, t0 = top(), t1 = t0 + travel();
    /* the scale, left of the rail */
    if (scaleToPos)
    {
        g.setFont (mono (9.5f));
        for (float db : { 6.0f, 0.0f, -6.0f, -12.0f, -24.0f, -48.0f })
        {
            const float y = t1 - scaleToPos (db) * travel();
            g.setColour (db == 0 ? TEXT.withAlpha (0.8f) : DIM.withAlpha (0.7f));
            g.drawHorizontalLine ((int) y, cx - 10, cx - 6);
            g.drawText (db > 0 ? "+" + String ((int) db) : String ((int) db), Rectangle<float> (0, y - 6, cx - 12, 12), Justification::centredRight);
        }
    }
    const float v = get ? jlimit (0.0f, 1.0f, get()) : 0.75f;
    const float cy = t1 - v * travel();
    /* the SWTD fader: a ladder of segments behind smoked glass. Lit ones glow like filaments - a soft halo, a
       brighter core, hottest right under the cap and cooler further down; unlit ones still shimmer faintly.
       The colour is the channel's, but muted: light, not paint */
    /* a light pipe behind frosted glass: one smooth line of light, brighter towards the cap, a soft halo in three
       layers, an LED strip showing through only as fine lines. The diffuser is not perfect: the light swells and
       fades a little along the way (every fader its own) */
    const float w = 3.0f;
    const Colour tone = light.withSaturation (light.getSaturation() * 0.72f).withMultipliedBrightness (0.92f);
    auto slot = Rectangle<float> (cx - 4.5f, t0 - 3.0f, 9.0f, t1 - t0 + 6.0f);
    g.setColour (theme::dark (0xff040506));
    g.fillRoundedRectangle (slot, 4.5f);
    g.setColour (Colour (0x0dffffff));
    g.drawRoundedRectangle (slot.reduced (0.25f), 4.5f, 0.5f);
    /* the unlit pipe: barely there */
    g.setColour (tone.withAlpha (0.06f));
    g.fillRoundedRectangle (Rectangle<float> (cx - w * 0.5f, t0, w, t1 - t0), w * 0.5f);
    if (v > 0.001f)
    {
        auto pipe = Rectangle<float> (cx - w * 0.5f, cy, w, t1 - cy);
        /* the halo */
        for (int k = 3; k >= 1; --k)
        {
            g.setGradientFill (ColourGradient (tone.withAlpha (0.07f * (4 - k)), cx, cy, tone.withAlpha (0.015f), cx, t1, false));
            g.fillRoundedRectangle (pipe.expanded (1.6f * (float) k, 1.0f), (w + 3.2f * (float) k) * 0.5f);
        }
        /* the pipe: an uneven diffuser - brightness swells along the length */
        ColourGradient gr (tone.interpolatedWith (Colours::white, 0.3f), cx, cy, tone.withAlpha (0.45f), cx, t1, false);
        const int steps = jmax (2, (int) ((t1 - cy) / 14.0f));
        for (int i = 1; i < steps; ++i)
        {
            const float f = (float) i / (float) steps;
            const float lvl = theme::lampLevel (var, i);
            gr.addColour (f, tone.withMultipliedBrightness (lvl).interpolatedWith (Colours::white, 0.28f * (1.0f - f)).withAlpha (0.95f - 0.5f * f));
        }
        g.setGradientFill (gr);
        g.fillRoundedRectangle (pipe, w * 0.5f);
        /* the LED strip shows through as hairlines */
        g.setColour (Colour (0x22000000));
        for (float y = t1 - 2.0f; y > cy + 2.0f; y -= 2.5f) g.fillRect (cx - w * 0.5f, y, w, 0.6f);
        /* the hot spot right under the cap */
        g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.55f), cx, cy, tone.withAlpha (0.0f), cx, cy + 22.0f, false));
        g.fillRoundedRectangle (pipe.withHeight (jmin (22.0f, pipe.getHeight())), w * 0.5f);
    }
    theme::dust (g, slot, var, 1.4f);
    /* the cap: a dark glass blade, its edge catching the channel's light */
    auto capR = Rectangle<float> (cx - 16.0f, cy - 5.0f, 32.0f, 10.0f);
    g.setColour (Colour (0xdd0a0b0e));
    g.fillRoundedRectangle (capR, 1.5f);
    g.setColour (tone.withAlpha (0.35f));
    g.drawRoundedRectangle (capR, 1.5f, 1.0f);
    g.setColour (tone.withAlpha (0.25f));
    g.fillRect (capR.getX() + 2.0f, cy - 2.5f, capR.getWidth() - 4.0f, 5.0f);
    g.setColour (theme::TEXT.withAlpha (0.92f));
    g.fillRect (capR.getX() + 4.0f, cy - 0.75f, capR.getWidth() - 8.0f, 1.5f);
}

void ArtFader::mouseDown (const MouseEvent& e) { if (e.mods.isPopupMenu() && onRightClick) { onRightClick(); return; } start = get ? get() : 0.0f; }
void ArtFader::mouseDrag (const MouseEvent& e)
{
    if (! set || (e.mods.isPopupMenu() && onRightClick)) return;
    const float sens = e.mods.isShiftDown() ? travel() * 4 : travel();
    set (jlimit (0.0f, 1.0f, start - (float) e.getDistanceFromDragStartY() / sens));
    repaint();
}

/* -------------------------------------------------------------------------------- button --- */
void CapButton::paint (Graphics& g)
{
    const bool on = isOn && isOn();
    auto r = getLocalBounds().toFloat().reduced (2.0f);
    if (icon >= paneLeft)
    {
        /* LEFT | BOTTOM | RIGHT: a small D4WN window, the part it opens glows. The cap itself stays dark: only the room you are in is a lit cap */
        const bool can = isEnabled(), hot = can && isMouseOver();
        if (flat) theme::flat (g, r.expanded (1.0f), false, hot, light); else theme::cap (g, r, 0.0f, var, light);
        const float w = jmin (20.0f, r.getWidth() - 6.0f), h = std::floor (w * 0.74f);
        const auto win = Rectangle<float> (w, h).withCentre (r.getCentre()).withPosition (std::floor (r.getCentreX() - w * 0.5f) + 0.5f, std::floor (r.getCentreY() - h * 0.5f) + 0.5f);
        const auto in = win.reduced (2.5f);
        const auto part = icon == paneLeft ? in.withWidth (in.getWidth() * 0.36f) : icon == paneRight ? in.withTrimmedLeft (in.getWidth() * 0.64f) : in.withTrimmedTop (in.getHeight() * 0.54f);
        const Colour ink = (flat ? theme::TEXT : light.interpolatedWith (theme::TEXT, 0.35f)).withAlpha (! can ? 0.22f : hot ? 1.0f : on ? 0.9f : 0.6f);
        if (on && can)
        {
            const float lvl = theme::lampLevel (var, 0);
            for (int k = 3; k >= 1; --k) { g.setColour (light.withAlpha (0.10f * lvl)); g.fillRoundedRectangle (part.expanded ((float) k * 1.5f), 1.0f + (float) k); }
            g.setGradientFill (ColourGradient (light.interpolatedWith (Colours::white, 0.45f), part.getCentreX(), part.getY(), light.withMultipliedBrightness (lvl), part.getCentreX(), part.getBottom(), false));
            g.fillRect (part);
        }
        else { g.setColour (ink.withMultipliedAlpha (0.35f)); g.drawRect (part, 1.0f); }
        g.setColour (ink); g.drawRoundedRectangle (win, 2.0f, 1.2f);
        return;
    }
    if (flat) { r = getLocalBounds().toFloat().reduced (1.0f); theme::flat (g, r, on, isMouseOver() && isEnabled(), light); } else theme::cap (g, r, on ? 0.85f : 0.0f, var, light);
    const Colour off = flat ? (isEnabled() ? theme::flatInk (false, isMouseOver(), light) : theme::TEXT.withAlpha (0.25f)) : light.interpolatedWith (theme::TEXT, 0.35f);
    const Colour litInk = flat ? theme::flatInk (true, false, light) : theme::dark (0xff050607);
    const Colour ink = on ? litInk : (icon == rec ? theme::REC : off);
    if (icon == more)      /* the arrow beside a button: narrow, so nothing of it is given away */
    {
        const auto c = r.getCentre(); Path p; p.addTriangle (c.x - 4.0f, c.y - 2.0f, c.x + 4.0f, c.y - 2.0f, c.x, c.y + 3.0f);
        g.setColour (isMouseOver() && ! on ? theme::TEXT : ink.withMultipliedAlpha (on ? 1.0f : 0.85f)); g.fillPath (p); return;
    }
    if (icon == none && glyph)
    {
        auto gr = r.reduced (6, 0);
        const float gs = jmin (gr.getHeight() * 0.55f, 14.0f);
        auto box = gr.removeFromLeft (gs + 4).withSizeKeepingCentre (gs, gs);
        g.setColour (on ? litInk : off);
        glyph (g, box);
        theme::print (g, text, gr, Justification::centred, textHeight, on ? litInk : off);
        return;
    }
    if (icon == none) { theme::print (g, text, r.reduced (3, 0), Justification::centred, textHeight, on ? litInk : off); return; }
    const float s = jmin (r.getHeight() * 0.24f, 9.0f);
    auto c = r.getCentre();
    Path p;
    g.setColour (ink);
    switch (icon)
    {
        case more: break;
        case play: p.addTriangle (c.x - s * 0.55f, c.y - s * 0.65f, c.x - s * 0.55f, c.y + s * 0.65f, c.x + s * 0.7f, c.y); g.fillPath (p); break;
        case rewind:
        {
            p.addTriangle (c.x - s * 0.95f, c.y, c.x, c.y - s * 0.6f, c.x, c.y + s * 0.6f);
            p.addTriangle (c.x - s * 0.05f, c.y, c.x + s * 0.9f, c.y - s * 0.6f, c.x + s * 0.9f, c.y + s * 0.6f);
            g.fillPath (p);
            break;
        }
        case stop: g.fillRect (Rectangle<float> (s * 1.15f, s * 1.15f).withCentre (c)); break;
        case rec:  g.fillEllipse (Rectangle<float> (s * 1.3f, s * 1.3f).withCentre (c)); break;
        case loop:
        {
            Path a; a.addCentredArc (c.x, c.y, s * 0.75f, s * 0.6f, 0, 0.5f, MathConstants<float>::twoPi - 0.3f, true);
            g.strokePath (a, PathStrokeType (2.0f));
            Path h; h.addTriangle (c.x + s * 0.45f, c.y - s * 0.95f, c.x + s * 0.95f, c.y - s * 0.55f, c.x + s * 0.3f, c.y - s * 0.3f);
            g.fillPath (h);
            break;
        }
        case undo:
        case redo:
        {
            /* an arrow that turns back; REDO is its mirror */
            const float d = icon == undo ? 1.0f : -1.0f;
            p.startNewSubPath (c.x - d * s * 0.75f, c.y - s * 0.3f);
            p.lineTo (c.x + d * s * 0.2f, c.y - s * 0.3f);
            p.cubicTo (c.x + d * s * 1.15f, c.y - s * 0.3f, c.x + d * s * 1.15f, c.y + s * 0.85f, c.x + d * s * 0.2f, c.y + s * 0.85f);
            p.lineTo (c.x - d * s * 0.3f, c.y + s * 0.85f);
            g.strokePath (p, PathStrokeType (1.8f));
            Path h; h.addTriangle (c.x - d * s * 1.15f, c.y - s * 0.3f, c.x - d * s * 0.5f, c.y - s * 0.85f, c.x - d * s * 0.5f, c.y + s * 0.25f);
            g.fillPath (h);
            break;
        }
        case bug:
        {
            auto b = Rectangle<float> (s * 0.9f, s * 1.2f).withCentre (c.translated (0, 1));
            g.fillEllipse (b);
            g.fillEllipse (Rectangle<float> (s * 0.6f, s * 0.5f).withCentre ({ c.x, b.getY() - 1 }));
            for (int i = -1; i <= 1; ++i)
            {
                const float y = c.y + (float) i * s * 0.35f + 1;
                g.drawLine (b.getX() - s * 0.35f, y - 2, b.getX(), y, 1.4f);
                g.drawLine (b.getRight(), y, b.getRight() + s * 0.35f, y - 2, 1.4f);
            }
            break;
        }
        default: break;
    }
    if (text.isNotEmpty())
        theme::print (g, text, r.withTrimmedLeft (r.getWidth() * 0.55f), Justification::centredLeft, textHeight, ink);
}
