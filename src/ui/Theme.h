/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* D4WN's look: near-black machined surfaces with cut (chamfered) corners, hairline edges that catch the light, one
 * glow colour (cyan) for everything that is on, track colours for what belongs to a track, Chakra Petch for print.
 * Sharp and technical rather than friendly. */
#pragma once
#include "../Common.h"

/* Ctrl / Cmd + a letter, however the system hands it over: on a Mac the key code, the character or a control
   character can carry the letter (Cmd+Z and Cmd+X did nothing on a Mac with a strict comparison) */
inline bool cmdKey (const KeyPress& k, char letter, bool shift = false)
{
    const auto m = k.getModifiers();
    if (! (m.isCommandDown() || m.isCtrlDown()) || m.isAltDown() || m.isShiftDown() != shift) return false;
    const auto lo = [] (int c) { return (int) CharacterFunctions::toLowerCase ((juce_wchar) c); };
    const int t = (int) k.getTextCharacter();
    return lo (k.getKeyCode()) == letter || lo (t) == letter || (t > 0 && t < 27 && t == letter - 'a' + 1);
}

namespace theme
{
    /* GRAPHITE look (SETUP): every dark surface lifted to a neutral graphite, the lights stay. Read once at start. */
    bool graphite();
    bool graphiteNext();                                  /* what it will be after a restart */
    void setGraphite (bool);
    Colour dark (uint32 argb);
    /* CALM LIGHTS (SETUP): easier on the eyes for long nights. The lamps are dimmer, less saturated and lean from blue
       to a soft sea green, nothing flickers. Only what is drawn changes, a song keeps its own colours. Read once at start. */
    bool calm();
    bool tipsAtMouse();                                   /* TIPS AT THE MOUSE (SETUP): what a thing does in a small balloon instead of the line at the bottom */
    void setTipsAtMouse (bool);
    bool calmNext();                                      /* what it will be after a restart (the tick in SETUP) */
    void setCalm (bool);
    Colour lamp (Colour);
    Colour calmed (Colour);                               /* what lamp() does while CALM LIGHTS is on */
    inline const Colour BG       { dark (0xff05080c) };   /* the room: night, never grey */
    inline const Colour COAT     { dark (0xff0b1015) };   /* panels */
    inline const Colour COAT_HI  { dark (0xff111820) };
    inline const Colour WELL     { dark (0xff070a0e) };   /* recessed: lanes, grids, displays */
    inline const Colour WELL_HI  { dark (0xff0b1015) };
    inline const Colour LINE     { dark (0xff18222b) };   /* hairlines */
    inline const Colour LINE_HI  { dark (0xff243039) };
    const Colour TEXT     { calm() ? 0xffd6d8d4 : 0xffe9eef0 };
    inline const Colour DIM { graphite() ? Colour (0xff8a9096) : Colour (0xff6f7882) };
    const Colour GLOW     { calm() ? 0xff74b8b0 : 0xff00d4ff };   /* the one light colour */
    const Colour REC      { 0xffff3b4e };
    const Colour WARN     { 0xffffb020 };
    /* the city at night, for the bars (asked for: Blade Runner): sodium lamps, neon signs, smoke. Cyan stays the light of the program itself */
    const Colour SODIUM   { calm() ? 0xffc39a6a : 0xffff9a3d };
    const Colour MAGENTA  { calm() ? 0xffb58ab0 : 0xffff2e93 };
    const Colour VIOLET   { calm() ? 0xff9a8fc0 : 0xffa04dff };
    const Colour TEAL     { calm() ? 0xff7fb8a8 : 0xff1fe5c4 };
    const Colour RUST     { calm() ? 0xffc08070 : 0xffff5a2a };
    const Colour CLIP     { calm() ? 0xff3f6a68 : 0xff1f6f7c };

    Colour trackColour (int index);          /* the palette new tracks get */
    constexpr int clipColours = 18;          /* what clips are painted with (COLOUR, and the clip's menu) */
    Colour clipColour (int index); const char* clipColourName (int index);

    Font font (float height, bool bold = true);
    Font poster (float height);
    Font fontPt (float pointHeight, int style);
    Font mono (float height);                /* numbers */

    Path chamfer (Rectangle<float>, float cut);   /* top-right and bottom-left corners cut */
    /* a machined panel: fine grain, light catching the top edge */
    void coat (Graphics&, Rectangle<int> area, Rectangle<int> window, uint32 seed, Colour base = COAT);
    void well (Graphics&, Rectangle<float>, float corner = 3.0f);
    void group (Graphics&, Rectangle<float>);      /* the dark field several flat buttons share */
    void flat (Graphics&, Rectangle<float>, bool on, bool hot, Colour light);      /* one of them: a neon sign while it is on */
    Colour flatInk (bool on, bool hot, Colour light);
    void smog (Graphics&, Rectangle<float>, bool below);      /* the light of the city behind a bar */
    void glass (Graphics&, Rectangle<float>);
    void glowText (Graphics&, const String&, Rectangle<float>, Justification, float height, Colour = GLOW);
    /* a blade button: dark and cut when off; on, it fills with light from inside */
    void cap (Graphics&, Rectangle<float>, float on, uint32 seed, Colour light = GLOW);
    void synth (Graphics&, Rectangle<float>, bool open, Colour light);      /* a small synth, two knobs and its keys: opens a track's instrument */
    /* worn, lived-in light: no two lamps alike - a little brightness and tint per lamp, now and then a tired one */
    float lampLevel (uint32 seed, int i);
    Colour lampTint (Colour, uint32 seed, int i);
    /* a few specks of dust and, now and then, a hair on glass - few, faint, never the same twice */
    void dust (Graphics&, Rectangle<float> glass, uint32 seed, float amount = 1.0f);
    /* the neon breathes: 0..1, on the beat while the song plays, slowly while it rests; now and then one tube flickers */
    inline float& breath() { static float b = 0.5f; return b; }
    inline uint32& flickerSeed() { static uint32 s = 0; return s; }
    inline float& flickerLevel() { static float l = 1.0f; return l; }
    inline float& ignite() { static float l = 1.0f; return l; }   /* < 1 while the tubes strike at start */
    /* on a Mac it is Cmd (Ctrl + click is a right-click there) */
    inline String keys (const String& t)
    {
       #if JUCE_MAC
        return t.contains ("Ctrl") ? t.replace ("Ctrl", "Cmd") : t;
       #else
        return t;
       #endif
    }
    void print (Graphics&, const String&, Rectangle<float>, Justification = Justification::centred, float height = 12.0f, Colour = TEXT, int lines = 1);
    void makerTag (Graphics&, Rectangle<float>);
    /* D4WN's signature: the dawn line, night violet through sunrise red and amber into morning cyan */
    void dawnLine (Graphics&, Rectangle<float>);
    void sun (Graphics&, Rectangle<float>);   /* the logo glyph: a sun rising over the horizon */
    void releaseCaches();
}

class D4wnLook : public LookAndFeel_V4
{
public:
    D4wnLook();
    Font getPopupMenuFont() override { return theme::font (16.5f, false); }
    Rectangle<int> getTooltipBounds (const String&, Point<int> mouse, Rectangle<int> screen) override;   /* TIPS AT THE MOUSE */
    void drawTooltip (Graphics&, const String&, int w, int h) override;
    /* a menu's group heading: small cyan capitals with a line under it */
    void drawPopupMenuSectionHeader (Graphics&, const Rectangle<int>&, const String&) override;
    Font getTextButtonFont (TextButton&, int h) override { return theme::font (jmin (14.0f, h * 0.55f)); }
    void drawButtonBackground (Graphics&, Button&, const Colour&, bool over, bool down) override;
    void drawButtonText (Graphics&, TextButton&, bool over, bool down) override;
    void drawPopupMenuBackground (Graphics&, int w, int h) override;
    void drawPopupMenuItem (Graphics& g, const Rectangle<int>& a, bool sep, bool act, bool hi, bool tick, bool more, const String& t, const String& k, const Drawable* i, const Colour* c) override
    { LookAndFeel_V4::drawPopupMenuItem (g, a, sep, act, hi, tick, more, theme::keys (t), theme::keys (k), i, c); }
};

/* a ring knob: value arc in light, double-click resets, drag/wheel */
class ArtKnob : public Component, public SettableTooltipClient
{
public:
    ArtKnob (float diameter, uint32 variant) : d (diameter), var (variant) {}
    std::function<float()> get;
    std::function<void (float)> set;
    std::function<String()> text;            /* optional readout in the middle */
    float resetTo = 0.5f;
    bool bipolar = false;                    /* arc from the middle (pan) */
    std::function<void()> onRightClick;
    Colour light = theme::GLOW;
    void paint (Graphics&) override;
    void mouseDown (const MouseEvent&) override;
    void mouseDrag (const MouseEvent&) override;
    void mouseDoubleClick (const MouseEvent&) override { if (set) set (resetTo); repaint(); }
    void mouseWheelMove (const MouseEvent&, const MouseWheelDetails& w) override { if (get && set) set (jlimit (0.0f, 1.0f, get() + w.deltaY * 0.1f)); repaint(); }
private:
    float d; uint32 var; float start = 0;
};

/* a long-throw fader: a lit rail up to the value in the track colour, a cut blade as cap */
class ArtFader : public Component, public SettableTooltipClient
{
public:
    explicit ArtFader (uint32 variant) : var (variant) {}
    std::function<float()> get;
    std::function<void (float)> set;
    std::function<float (float)> scaleToPos;  /* dB -> 0..1, for the scale marks */
    float resetTo = 0.75f;
    std::function<void()> onRightClick;
    Colour light = theme::GLOW;
    void paint (Graphics&) override;
    void mouseDown (const MouseEvent&) override;
    void mouseDrag (const MouseEvent&) override;
    void mouseDoubleClick (const MouseEvent&) override { if (set) set (resetTo); repaint(); }
    void mouseWheelMove (const MouseEvent&, const MouseWheelDetails& w) override { if (get && set) set (jlimit (0.0f, 1.0f, get() + w.deltaY * 0.05f)); repaint(); }
    float travel() const { return (float) getHeight() - 28.0f; }
    float top() const { return 14.0f; }
private:
    uint32 var; float start = 0;
};

class CapButton : public Component, public SettableTooltipClient
{
public:
    CapButton (String label, uint32 seed) : text (std::move (label)), var (seed) { all().add (this); }
    ~CapButton() override { all().removeFirstMatchingValue (this); }
    static Array<CapButton*>& all() { static Array<CapButton*> a; return a; }   /* the neon clock repaints the lit ones */
    uint32 seed() const { return var; }
    bool lit() const { return isOn && isOn(); }
    std::function<bool()> isOn;
    bool litBefore = false;              /* the neon clock repaints a button whose light changed */
    std::function<void()> onClick;
    Colour light = theme::GLOW;
    String text;
    float textHeight = 13.0f;
    bool flat = false;      /* part of a group (theme::group): no frame of its own, a colour only while it is on */
    enum Icon { none, play, stop, rec, loop, bug, rewind, undo, redo, more, paneLeft, paneBottom, paneRight } icon = none;
    std::function<void (Graphics&, Rectangle<float>)> glyph;   /* a small drawn symbol left of the text (colour already set) */
    void paint (Graphics&) override;
    std::function<void()> onRightClick;   /* optional: a menu on right-click */
    void mouseDown (const MouseEvent& e) override { if (e.mods.isPopupMenu() && onRightClick) onRightClick(); else if (onClick) onClick(); repaint(); }
private:
    uint32 var;
};
