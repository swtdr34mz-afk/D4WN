/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* 4AM's own panel in the lower zone, drawn exactly as its design sheet (4AM-B3): a night-city screen with worn neon
 * lines and flickering segments, and the neon's bloom. No grain, colour shift, torn lines or scratches any more (25.12.2026). Two skins: CYAN (cyan with red) and PURPLE (red
 * with violet); click the 4AM logo to switch.
 * All positions are the sheet's (1600 x 640, text at its baseline, sizes in points); the panel scales to the zone.
 * TWO PAGES: MACROS (six big ones, each with a picture inside that shows what it does to the sound, and the FX) and
 * SOUND (every knob). The macros' pictures move only while something sounds or a macro turns; nothing else is drawn then.
 * Right-click any knob: LEARN a controller knob for it (good for every 4AM). Double-click: back to where the sound has it.
 * The still parts are drawn once into an image; only knobs and displays are drawn on change. The wear is random but
 * fixed per element, as no two knobs on a real panel are alike. */
#pragma once
#include "ShareCard.h"
#include "NightLook.h"
#include "PanelPics.h"
#include "../FourAmPlugin.h"
#include "../Session.h"
#include "Theme.h"

class FourAmView : public Component, private Timer, public SettableTooltipClient
{
public:
    explicit FourAmView (FourAmPlugin& plug, Session* se = nullptr) : p (&plug), s (se)
    {
        for (int k = 0; k < fouram::NMACRO; ++k) mac[(size_t) k].s = norm (k);
        skin = skinFile().loadFileAsString().getIntValue() == 1 ? 1 : 0;
        lastPreset = p->presetName();   /* (the glitch is for a change, not for opening) */
        build();
        startTimerHz (30);
    }
    static File skinFile() { return d4wnHome().getChildFile ("4am-skin.txt"); }

    void resized() override { cache = {}; dirty = true; }
    void showPage (int n) { page = lastPage() = jlimit (0, 1, n); hover = drag = -1; build(); cache = {}; redraw(); }
    void redraw() { dirty = true; repaint(); }
    /* self-test: the macros as they look while it plays */
    void demo (float t, float loud) { animT = t; level = loud; energy = 0.4f; sinceNote = 0.12f; for (int k = 0; k < fouram::NMACRO; ++k) mac[(size_t) k].s = norm (k); }
    String twoInOnePlace() const
    {
        String out;
        for (size_t i = 0; i < ctls.size(); ++i)
        {
            if (! Rectangle<float> (DW, DH).contains (ctls[i].hit)) out << ctls[i].label << " (outside) ";
            for (size_t k = i + 1; k < ctls.size(); ++k)
                if (ctls[i].hit.reduced (1).intersects (ctls[k].hit.reduced (1)) && ctls[i].hit.getCentre().getDistanceFrom (ctls[k].hit.getCentre()) < ctls[i].r + ctls[k].r + 4) out << ctls[i].label << "+" << ctls[k].label << " ";
        }
        return out;
    }
    void paint (Graphics& g) override
    {
        const float sc = scale(), dens = nightDensity (g), px = sc * dens;
        const auto off = offset (sc);
        if (cache.isNull() || cacheScale != px) { renderStill (px); dirty = true; }
        /* the whole panel, the live parts included, gets the neon's bloom - that is what makes it glow */
        if (dirty || frame.isNull())
        {
            Image work (cache.createCopy());
            {
                Graphics fg (work);
                fg.addTransform (AffineTransform::scale (px));
                drawLive (fg);
            }
            nightBloom (work, dens);
            frame = NativeImageType().convert (work);   /* (a picture in memory would go to the graphics card again each time) */
            dirty = false;
        }
        nightDraw (g, frame, off, dens);
        if (page == 0)
        {
            Graphics::ScopedSaveState keepG (g);
            g.addTransform (AffineTransform::scale (sc).translated (off));
            for (int k = 0; k < fouram::NMACRO; ++k) if (g.getClipBounds().toFloat().intersects (macroArea (k))) drawMacro (g, k);
        }
        if (glitchT > 0) glitchOverlay (g, off, dens);
    }

    void mouseDown (const MouseEvent& e) override
    {
        const auto d = toDesign (e.position);
        drag = -1;
        for (int i = (int) ctls.size(); --i >= 0;)
            if (ctls[(size_t) i].hit.contains (d)) { click (i, d, e); return; }
    }
    void mouseDrag (const MouseEvent& e) override
    {
        if (drag < 0) return;
        auto& c = ctls[(size_t) drag];
        const auto& in = fouram::info (c.par);
        const float v = jlimit (0.0f, 1.0f, dragStart - (float) e.getDistanceFromDragStartY() / (e.mods.isShiftDown() ? 900.0f : 220.0f));
        param (c.par)->setParameter (in.lo + v * (in.hi - in.lo), sendNotification);
    }
    void mouseUp (const MouseEvent&) override { if (drag >= 0) param (ctls[(size_t) drag].par)->parameterChangeGestureEnd(); drag = -1; redraw(); }
    void mouseDoubleClick (const MouseEvent& e) override
    {
        const auto d = toDesign (e.position);
        for (auto& c : ctls) if ((c.kind == Knob || c.kind == Macro) && c.hit.contains (d) && ! e.mods.isPopupMenu()) { param (c.par)->setParameter (c.par < fouram::NMACRO ? p->macroHome (c.par) : fouram::info (c.par).def, sendNotification); return; }
    }
    void mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w) override
    {
        const auto d = toDesign (e.position);
        for (auto& c : ctls)
            if ((c.kind == Knob || c.kind == Macro) && c.hit.contains (d) && ! dead (c.par))
            {
                const auto& in = fouram::info (c.par);
                param (c.par)->setParameter (in.lo + jlimit (0.0f, 1.0f, norm (c.par) + w.deltaY * 0.08f) * (in.hi - in.lo), sendNotification);
                return;
            }
    }
    void mouseMove (const MouseEvent& e) override
    {
        const auto d = toDesign (e.position);
        int h = -1;
        for (int i = 0; i < (int) ctls.size(); ++i) if (ctls[(size_t) i].hit.contains (d)) h = i;
        if (h != hover)
        {
            hover = h;
            setTooltip (h >= 0 ? ctls[(size_t) h].tip : String());
            redraw();
        }
    }
    void mouseExit (const MouseEvent&) override { hover = -1; redraw(); }

private:
    enum Kind { Knob, Macro, Page, Peek, Renew, Choice, Pattern, ChopOn, Preset, PrevNext, Save, Share, Logo, Card, EngLabel };
    struct Ctl { Kind kind; int par; Rectangle<float> hit; float r = 0; int value = 0; String label; bool acc = false; int segs = 20; float th = 6; String tip; };
    FourAmPlugin* p;
    Session* s;
    te::Plugin::Ptr keep { p };   /* (after p: members start in this order) */
    std::vector<Ctl> ctls;
    Image cache, frame; float cacheScale = 0;
    int skin = 0, drag = -1, hover = -1, glitchT = 0;
    float dragStart = 0;
    std::vector<float> lastVals;
    String lastPreset;
    int lastPattern = -1;
    bool dirty = true, wasFirst = false;
    static int& lastPage() { static int n = 0; return n; }
    int page = lastPage();
    /* a macro as it is drawn: the value springs after the knob */
    struct Mac { float s = 0, vel = 0; };
    std::array<Mac, fouram::NMACRO> mac;
    float animT = 3.0f, energy = 0, sinceNote = 9, level = 0;
    int notesSeen = 0, learnShown = -2;
    uint32 lastTick = 0;

    static constexpr float DW = 1600, DH = 640;
    float scale() const { return jmax (0.2f, jmin ((float) getWidth() / DW, (float) getHeight() / DH)); }
    Point<float> offset (float sc) const { return { std::round (((float) getWidth() - DW * sc) * 0.5f), std::round (((float) getHeight() - DH * sc) * 0.5f) }; }
    Point<float> toDesign (Point<float> q) const { const float sc = scale(); return (q - offset (sc)) / sc; }

    Colour ON() const   { return theme::lamp (skin == 0 ? Colour (0xff19f2ff) : Colour (0xffff2a4f)); }
    Colour ACC() const  { return skin == 0 ? Colour (0xffff2a4f) : Colour (0xffb45cff); }
    Colour LEG() const  { return skin == 0 ? Colour (0xe6bff6ff) : Colour (0xe6f4c8d6); }
    Colour OFF() const  { return ON().withAlpha (0.08f); }
    Colour DIM() const  { return Colours::black.withAlpha (0.55f); }

    te::AutomatableParameter* param (int k) const { return p->params[k].get(); }
    float val (int k) const { return param (k)->getCurrentValue(); }
    float norm (int k) const { const auto& in = fouram::info (k); return (val (k) - in.lo) / (in.hi - in.lo); }
    int choice (int k) const { return roundToInt (val (k)); }

    /* text the way the sheet sets it: at its baseline, size in points, optional letter spacing */
    void txt (Graphics& g, const String& s, float x, float base, float pt, Colour c, int style = 0, Justification j = Justification::left, float spacing = 0.0f) const
    {
        auto f = theme::fontPt (pt, style);
        if (spacing != 0.0f) f = f.withExtraKerningFactor (spacing / pt);
        g.setFont (f); g.setColour (c);
        g.drawSingleLineText (s, roundToInt (x), roundToInt (base), j);
    }

    struct Sec { Rectangle<float> r; const char* name; };
    std::vector<Sec> sections() const
    {
        if (page == 0) return { { { 20, 92, 1560, 342 }, "MACROS" }, { { 20, 444, 560, 176 }, "SOUND" }, { { 590, 444, 990, 176 }, "FX" } };
        return { { { 20, 92, 560, 250 }, "OSC A  |  OSC B" }, { { 590, 92, 350, 250 }, "FILTER" }, { { 950, 92, 270, 250 }, "LFO 1  |  LFO 2" },
            { { 1230, 92, 350, 250 }, "PHONK  |  AFRO" }, { { 20, 352, 390, 268 }, "ENVELOPES" }, { { 420, 352, 390, 268 }, "LO-FI  |  DREAMCORE" },
            { { 820, 352, 370, 268 }, "CHOP  |  GLITCHPOP" }, { { 1200, 352, 380, 268 }, "FX  |  FINISH" } };
    }
    static Point<float> macroAt (int k) { return { 150.0f + 260.0f * (float) k, 258.0f }; }
    static Rectangle<float> macroArea (int k) { return Rectangle<float> (252, 252).withCentre (macroAt (k)); }
    /* a knob the first 4AM does not have (its songs play on as they were) */
    bool dead (int par) const { return p->isFirst() && par >= 0 && fouramHasNot (par); }
    static bool fouramHasNot (int par) { for (int q = 0; q < fouramfirst::NPAR; ++q) if (String (fouramfirst::info (q).id) == fouram::info (par).id) return false; return true; }
    String macroMoves (int k) const
    {
        if (p->isFirst()) { static const char* was[] = { "CUTOFF . ENV . RESO", "DETUNE . CHORUS . WIDTH", "HALL . DELAY", "DRIVE . F.DRIVE" }; return k < 4 ? was[k] : "WITH THE NEW SOUND"; }
        StringArray a; const auto m = p->map();
        for (auto& t : m.m[(size_t) k]) if (t.par >= 0 && a.size() < 3) a.add (String (fouram::info (t.par).name).replace ("SPREAD", "WIDTH"));
        return a.joinIntoString (" . ");
    }
    void knob (int par, float cx, float cy, float r, int segs, float th, const String& label, bool acc, Kind k = Knob, const String& tip = {})
    {
        ctls.push_back ({ k, par, { cx - r - 8, cy - r - 8, r * 2 + 16, r * 2 + 16 }, r, 0, label, acc, segs, th, tip });
    }
    void build()
    {
        using namespace fouram;
        ctls.clear();
        ctls.push_back ({ Logo, -1, { 20, 14, 150, 72 }, 0, 0, "", false, 0, 0, "Click: skin CYAN / PURPLE" });
        ctls.push_back ({ PrevNext, -1, { 486, 24, 32, 52 }, 0, -1, "<", false, 0, 0, "The preset before" });
        ctls.push_back ({ Preset, -1, { 520, 24, 560, 52 }, 0, 0, "", false, 0, 0, "Presets: load, save your own" });
        ctls.push_back ({ PrevNext, -1, { 1082, 24, 24, 52 }, 0, 1, ">", false, 0, 0, "The next preset" });
        const char* vm[] = { "POLY", "MONO", "LEGATO" };
        for (int q = 0; q < 3; ++q) ctls.push_back ({ Choice, VMODE, { 1110.0f + q * 78, 30, 72, 34 }, 0, q, vm[q], false, 0, 0, "Voices" });
        for (int q = 0; q < 2; ++q) ctls.push_back ({ Page, -1, { 1364.0f + q * 78, 30, 72, 34 }, 0, q, q ? "SOUND" : "MACROS", true, 0, 0, q ? "Every knob" : "The six macros and the FX" });
        ctls.push_back ({ Save, -1, { 1520, 34, 60, 30 }, 0, 0, "SAVE", false, 0, 0, "Save this sound as a preset" });
        if (p->isFirst()) ctls.push_back ({ Renew, -1, { 900, 32, 168, 36 }, 0, 0, "NEW SOUND", true, 0, 0, "This sound was made with the first 4AM and plays as it did. Click: the 4AM of today (undo brings it back)" });
        wasFirst = p->isFirst();
        const String learn = "  |  right-click: LEARN a controller knob  |  double-click: back";
        if (page == 0)
        {
            const char* mtip[] = { "TONE: dark to bright", "MOTION: still to moving and wide", "SPACE: dry to far away", "DIRT: clean to torn", "PUNCH: soft to hard, and it pumps", "BREAK: whole to chopped and glitching" };
            for (int k = 0; k < NMACRO; ++k) ctls.push_back ({ Macro, TONE + k, macroArea (k), 104, 0, info (TONE + k).name, k == 3 || k == 5, 0, 0, String (mtip[k]) + learn });
            ctls.push_back ({ Peek, -1, { 30, 470, 540, 140 }, 0, 0, "", false, 0, 0, "Click: every knob of the sound" });
            const int fx[] = { DRIVE, CLIP, CHORUS, DELAY, HALL, SHIMMER, PUMP, GLUE, CHOP, VOLUME };
            const char* fn[] = { "DRIVE", "CLIPPER", "CHORUS", "DELAY", "HALL", "SHIMMER", "PUMP", "GLUE", "CHOP", "VOLUME" };
            for (int q = 0; q < 10; ++q) knob (fx[q], 648.0f + q * 97, 530, 31, 22, 7, fn[q], q == 0 || q == 1 || q == 6 || q == 8);
            for (auto& c : ctls) if (c.kind == Knob) c.tip = String (info (c.par).name) + learn;
            return;
        }
        ctls.push_back ({ EngLabel, OSCA, { 36, 192, 165, 24 }, 0, 0, "A", false, 0, 0, "Click: next engine (right-click: back)" });
        ctls.push_back ({ EngLabel, OSCB, { 212, 192, 165, 24 }, 0, 0, "B", false, 0, 0, "Click: next engine (right-click: back)" });
        ctls.push_back ({ EngLabel, TABLE, { 392, 126, 174, 26 }, 0, 0, "WAVES", false, 0, 0, "The bank of the WAVE engine: SHAPE runs through it" });
        ctls.push_back ({ EngLabel, RATIO, { 392, 158, 174, 26 }, 0, 0, "FM RATIO", false, 0, 0, "The FM engine's second sine: SHAPE = how bright, WARP = feedback" });
        ctls.push_back ({ EngLabel, UNISON, { 392, 190, 174, 26 }, 0, 0, "UNISON", false, 0, 0, "Copies of ANALOG, WAVE and FM, spread by DETUNE and WIDTH" });
        const int oK[] = { SHAPE, SHAPEB, DETUNE, WARP, MIX, BTUNE, SUB, NOISE, PMENV, PMOSC };
        const char* oN[] = { "SHAPE A", "SHAPE B", "DETUNE", "WARP", "A / B", "B TUNE", "SUB", "NOISE", "PM ENV", "PM B" };
        for (int q = 0; q < 10; ++q) knob (oK[q], 57.0f + q * 54, 274, 20, 18, 5, oN[q], q == 1 || q == 4 || q == 5);
        const char* ft[] = { "CRUISE", "K-73", "PROB-6", "OB-SEM" };
        for (int q = 0; q < 4; ++q) ctls.push_back ({ Choice, FILTER, { 606.0f + q * 81, 238, 75, 22 }, 0, q, ft[q], false, 0, 0, "The filter" });
        const int fK[] = { CUTOFF, RESO, ENVAMT, FDRIVE, FMODE };
        const char* fN[] = { "CUTOFF", "RESO", "ENV", "DRIVE", "MODE" };
        for (int q = 0; q < 5; ++q) knob (fK[q], 633.0f + q * 66, 293, 19, 16, 5, fN[q], false);
        for (int q = 0; q < 2; ++q)
        {
            const float y = 168.0f + (float) q * 104;
            knob (q ? L2DEPTH : L1DEPTH, 1002, y, 28, 20, 6, q ? "LFO 2" : "LFO 1", q == 1);
            ctls.push_back ({ EngLabel, q ? L2DEST : L1DEST, { 1050, y - 42, 156, 25 }, 0, 0, "TO", false, 0, 0, "What the LFO moves" });
            ctls.push_back ({ EngLabel, q ? L2RATE : L1RATE, { 1050, y - 12, 156, 25 }, 0, 0, "RATE", false, 0, 0, "In time with the song" });
            ctls.push_back ({ EngLabel, q ? L2WAVE : L1WAVE, { 1050, y + 18, 156, 25 }, 0, 0, "WAVE", false, 0, 0, "DRIFT wanders by itself" });
        }
        ctls.push_back ({ Card, GLIDE, { 1246, 128, 318, 42 }, 0, 0, "808 GLIDE", false, 0, 0, "Click: on/off (legato). Drag the number: the glide time" });
        ctls.push_back ({ Card, OSCA, { 1246, 180, 318, 42 }, 0, 3, "COWBELL", false, 0, 0, "Click: OSC A becomes the bell" });
        ctls.push_back ({ Card, OSCA, { 1246, 232, 318, 42 }, 0, 4, "LOG DRUM", false, 0, 0, "Click: OSC A becomes the log drum" });
        ctls.push_back ({ Card, CLIP, { 1246, 284, 318, 42 }, 0, 0, "CLIPPER", false, 0, 0, "Click: on/off. Drag the number: how hard" });
        for (int q = 0; q < 4; ++q) knob (FATT + q, 62.0f + q * 42, 540, 14, 12, 4, String::charToString ((juce_wchar) "ADSR"[q]), false);
        for (int q = 0; q < 4; ++q) knob (AATT + q, 247.0f + q * 42, 540, 14, 12, 4, String::charToString ((juce_wchar) "ADSR"[q]), true);
        const char* lf[] = { "WOBBLE", "CRUSH", "SHIMMER", "HAZE" };
        const int lfK[] = { WOBBLE, CRUSH, SHIMMER, HAZE };
        for (int q = 0; q < 4; ++q) knob (lfK[q], 482.0f + q * 88, 435, 28, 20, 6, lf[q], q % 2 == 1);
        ctls.push_back ({ ChopOn, CHOP, { 848, 388, 220, 14 }, 0, 0, "", false, 0, 0, "Click: CHOP on/off" });
        ctls.push_back ({ Pattern, -1, { 850, 410, 336, 30 }, 0, 0, "", false, 0, 0, "Click a step: the chop pattern" });
        const char* cg[] = { "GLITCH", "PITCH", "FORMANT" };
        const int cgK[] = { GLITCH, PSTEP, FORMANT };
        for (int q = 0; q < 3; ++q) knob (cgK[q], 895.0f + q * 115, 502, 28, 20, 6, cg[q], q == 1);
        const char* cr[] = { "1/8", "1/16", "1/32", "TRIP" };
        for (int q = 0; q < 4; ++q) ctls.push_back ({ Choice, CRATE, { 852.0f + q * 84, 592, 76, 22 }, 0, q, cr[q], false, 0, 0, "The chop grid" });
        const char* fxN[] = { "DRIVE", "CHORUS", "DELAY", "HALL", "SIZE", "PUMP", "SNAP", "GLUE", "BODY", "AIR", "WIDTH", "VOLUME" };
        const int fxK[] = { DRIVE, CHORUS, DELAY, HALL, HSIZE, PUMP, SNAP, GLUE, BODY, AIR, SPREAD, VOLUME };
        for (int q = 0; q < 12; ++q) knob (fxK[q], 1235.0f + (q % 6) * 62, 436.0f + (q / 6) * 108, 21, 18, 5, fxN[q], q % 2 == 1);
        ctls.push_back ({ EngLabel, DTIME, { 1410, 358, 160, 22 }, 0, 0, "DELAY", false, 0, 0, "The delay's time" });
        for (auto& c : ctls) if (c.kind == Knob) c.tip = String (info (c.par).name) + learn;
    }

    void click (int i, Point<float> d, const MouseEvent& e)
    {
        using namespace fouram;
        auto& c = ctls[(size_t) i];
        switch (c.kind)
        {
            case Knob: case Macro:
                if (dead (c.par)) { if (s != nullptr) s->say ("This sound was made with the first 4AM. NEW SOUND (at the top) brings " + String (info (c.par).name)); break; }
                if (e.mods.isPopupMenu())
                {   /* LEARN; once more: never mind */
                    if (s == nullptr) break;
                    if (s->learningNow() == param (c.par)) s->stopKnobLearn(); else s->startKnobLearn (p, param (c.par));
                    break;
                }
                drag = i; dragStart = norm (c.par); param (c.par)->parameterChangeGestureBegin();
                break;
            case Page: showPage (c.value); return;
            case Peek: showPage (1); return;
            case Renew: p->renew(); build(); break;
            case Choice: param (c.par)->setParameter ((float) c.value, sendNotification); break;
            case EngLabel:
            {
                if (dead (c.par)) break;
                const int n = info (c.par).choices - (p->isFirst() && (c.par == OSCA || c.par == OSCB) ? 1 : 0);   /* (the first 4AM has no FM) */
                param (c.par)->setParameter ((float) ((choice (c.par) + (e.mods.isPopupMenu() ? n - 1 : 1)) % n), sendNotification);
                break;
            }
            case Card:
                if (c.par == OSCA) param (OSCA)->setParameter (choice (OSCA) == c.value ? 1.0f : (float) c.value, sendNotification);
                else
                {
                    const bool glide = c.par == GLIDE;
                    const bool on = val (c.par) > 0.001f && (! glide || choice (VMODE) > 0);
                    if (on && d.x > c.hit.getRight() - 70) { drag = i; dragStart = norm (c.par); param (c.par)->parameterChangeGestureBegin(); break; }
                    if (glide) param (VMODE)->setParameter (on ? 0.0f : 2.0f, sendNotification);
                    param (c.par)->setParameter (on ? 0.0f : (glide ? 0.35f : 0.4f), sendNotification);
                }
                break;
            case ChopOn: param (CHOP)->setParameter (val (CHOP) > 0.001f ? 0.0f : 0.8f, sendNotification); break;
            case Pattern:
            {
                const int s = jlimit (0, 15, (int) ((d.x - c.hit.getX()) / 21.0f));
                p->setChopPattern (p->chopPattern() ^ (1 << (15 - s)));
                if (val (CHOP) < 0.001f) param (CHOP)->setParameter (0.8f, sendNotification);   /* touching the pattern switches CHOP on */
                break;
            }
            case Preset:
            {   /* the menu opens right under the preset display, not at the panel's corner */
                const float sc = scale(); const auto off = offset (sc);
                p->presetMenu (this, localAreaToGlobal (ctls[(size_t) i].hit.transformedBy (AffineTransform::scale (sc).translated (off)).toNearestInt()));
                break;
            }
            case PrevNext: p->stepPreset (c.value < 0 ? -1 : 1); break;
            case Save: p->saveAs(); break;
            case Share:
            {
                FourAmView still (*p, s);              /* the picture: the panel at its own size */
                still.setSize ((int) DW, (int) DH);
                const auto nm = p->presetName(), shown = nm.contains (" - ") ? nm.fromFirstOccurrenceOf (" - ", false, false) : nm;
                share::open ("4AM", shown == "Init" ? String ("My sound") : shown, ".4am", p->presetText(), still.createComponentSnapshot (still.getLocalBounds(), true, 1.0f));
                break;
            }
            case Logo:
                skin = 1 - skin;
                skinFile().getParentDirectory().createDirectory();
                skinFile().replaceWithText (String (skin));
                cache = {};
                PanelPics::get().redraw ("4AM");
                break;
        }
        redraw();
    }

    void timerCallback() override
    {
        bool changed = false, macro = false;
        if ((int) lastVals.size() != fouram::NPAR) { lastVals.assign (fouram::NPAR, -1e9f); changed = true; }
        for (int k = 0; k < fouram::NPAR; ++k)
            if (val (k) != lastVals[(size_t) k]) { lastVals[(size_t) k] = val (k); if (k < fouram::NMACRO) macro = true; else changed = true; }
        if (p->presetName() != lastPreset) { lastPreset = p->presetName(); glitchT = 8; changed = true; }
        if (p->isFirst() != wasFirst) { build(); changed = true; }
        if (p->chopPattern() != lastPattern) { lastPattern = p->chopPattern(); changed = true; }
        if (glitchT > 0) { --glitchT; repaint(); }
        if (page == 1 && val (fouram::WOBBLE) > 0.001f) changed = true;   /* the PITCH DRIFT line moves */
        const int ln = learning();
        if (ln != learnShown) { learnShown = ln; changed = true; }
        if (changed) redraw();
        if (page != 0) return;

        /* the macros' pictures: only while something sounds, turns or learns */
        const auto now = Time::getMillisecondCounter();
        const float dt = jlimit (0.001f, 0.1f, (float) (now - lastTick) * 0.001f);
        lastTick = now;
        if (const int n = p->uiNotes.load(); n != notesSeen) { notesSeen = n; energy = 1; sinceNote = 0; }
        level += (p->uiLevel.load() - level) * 0.35f;
        if (level < 0.0005f) level = 0;
        bool turning = false;
        for (int k = 0; k < fouram::NMACRO; ++k)
        {
            auto& m = mac[(size_t) k];
            for (int q = 0; q < 2; ++q) { m.vel += ((norm (k) - m.s) * 170.0f - m.vel * 19.0f) * dt * 0.5f; m.s = jlimit (0.0f, 1.0f, m.s + m.vel * dt * 0.5f); }
            if (std::abs (m.vel) < 0.002f && std::abs (norm (k) - m.s) < 0.001f) { m.s = norm (k); m.vel = 0; } else turning = true;
        }
        const bool sounds = level > 0.002f || energy > 0.02f;
        if (! sounds && ! turning && ! macro && ln < 0) return;
        animT += dt * (sounds ? 1.0f : 0.35f);
        sinceNote += dt;
        energy *= std::exp (-dt * 2.4f);
        if (energy < 0.01f) energy = 0;
        const float sc = scale(); const auto off = offset (sc);
        repaint (Rectangle<float> (20, 120, 1560, 300).transformedBy (AffineTransform::scale (sc).translated (off)).getSmallestIntegerContainer());
    }
    /* the knob of this 4AM that LEARN waits for (-1: none) */
    int learning() const
    {
        if (s == nullptr) return -1;
        auto* a = s->learningNow();
        if (a != nullptr) for (int k = 0; k < fouram::NPAR; ++k) if (param (k) == a) return k;
        return -1;
    }

    /* ------------------------------------------------------------------- the six macros, alive --- */
    static float hash (int i, int q) { const float x = std::sin ((float) i * 127.1f + (float) q * 311.7f) * 43758.547f; return x - std::floor (x); }
    static void glow (Graphics& g, const Path& pp, Colour c, float w, float a)
    {
        if (a < 0.01f) return;
        g.setColour (c.withMultipliedAlpha (a * 0.10f)); g.strokePath (pp, PathStrokeType (w * 6.0f, PathStrokeType::curved, PathStrokeType::rounded));
        g.setColour (c.withMultipliedAlpha (a * 0.22f)); g.strokePath (pp, PathStrokeType (w * 2.8f, PathStrokeType::curved, PathStrokeType::rounded));
        g.setColour (c.withMultipliedAlpha (a)); g.strokePath (pp, PathStrokeType (w, PathStrokeType::curved, PathStrokeType::rounded));
    }
    static void circle (Path& pp, float r, float ry = 0, float y = 0) { pp.addEllipse (-r, y - (ry > 0 ? ry : r), r * 2, (ry > 0 ? ry : r) * 2); }
    void drawMacro (Graphics& g, int k)
    {
        const float pi = MathConstants<float>::pi, v = mac[(size_t) k].s, t = animT, e = energy;
        const bool off = dead (k), hot = learning() == k, hov = ! off && ((hover >= 0 && ctls[(size_t) hover].kind == Macro && ctls[(size_t) hover].par == k) || (drag >= 0 && ctls[(size_t) drag].par == k));
        const Colour C = off ? ON().withAlpha (0.15f) : ON(), A = off ? C : ACC(), L = off ? C : LEG().withAlpha (1.0f), col = k == 3 || k == 5 ? A : C;
        const float beat = p->uiBeat.load(), b = beat >= 0 && level > 0.002f ? beat : jmin (1.0f, sinceNote * 2.0f);
        Graphics::ScopedSaveState keepG (g);
        const auto c = macroAt (k);
        g.addTransform (AffineTransform::scale (0.56f).translated (c));   /* (drawn in a field of 420 x 420) */
        {   /* the dark glass it lives behind */
            ColourGradient cg ((skin == 0 ? Colour (0xff0b1a26) : Colour (0xff1e0a22)), 0, 0, (skin == 0 ? Colour (0xff03070b) : Colour (0xff0a030b)), 0, 170, true);
            g.setGradientFill (cg); g.fillEllipse (-168, -168, 336, 336);
            /* the light of the picture on the glass, stronger the further it is turned and the louder it plays */
            const float hz = off ? 0.0f : 0.05f + 0.10f * v + 0.10f * jmin (1.0f, level * 2.0f) + 0.08f * e;
            ColourGradient hc (col.withAlpha (hz), 0, 0, col.withAlpha (0.0f), 0, 160, true); hc.addColour (0.55, col.withAlpha (hz * 0.45f));
            g.setGradientFill (hc); g.fillEllipse (-168, -168, 336, 336);
            g.setColour (col.withMultipliedAlpha (0.16f)); g.drawEllipse (-168, -168, 336, 336, 1.5f);
        }
        auto lamp = [&g] (Colour q, float rr, float a) {
            ColourGradient lc (q.withMultipliedAlpha (a), 0, 0, q.withMultipliedAlpha (a * 0.35f), 0, rr, true); lc.addColour (0.5, q.withMultipliedAlpha (a * 0.85f));
            g.setGradientFill (lc); g.fillEllipse (-rr, -rr, rr * 2, rr * 2); };
        g.saveState();
        { Path glass; glass.addEllipse (-166, -166, 332, 332); g.reduceClipRegion (glass); }
        static const float fill[] = { 1.08f, 1.2f, 1.06f, 1.14f, 1.16f, 1.26f };
        g.addTransform (AffineTransform::scale (fill[k]));
        switch (k)
        {
            case 0:
            {   /* TONE: an iris of partials that opens, the low ones first */
                const int n = 40;
                for (int i = 0; i < n; ++i)
                {
                    const float a = (float) i / n * 2 * pi - pi * 0.5f, f = std::abs ((float) i - n * 0.5f) / (n * 0.5f), op = jlimit (0.0f, 1.0f, (v * 1.35f - (1 - f)) * 4.0f);
                    const float l = 12 + op * (62 + 26 * std::sin (t * 3 + (float) i * 1.7f) * (0.25f + jmin (1.0f, level * 2.5f) + 0.5f * e));
                    Path pp; pp.startNewSubPath (std::cos (a) * 48, std::sin (a) * 48); pp.lineTo (std::cos (a) * (48 + l), std::sin (a) * (48 + l));
                    glow (g, pp, C, 2.6f + 1.2f * hash (i, 1), (0.22f + 0.78f * op) * (0.75f + 0.25f * hash (i, 2)));
                }
                const float r = 36 + 7 * e;
                g.setColour (L.withMultipliedAlpha (0.08f + 0.10f * v)); g.fillEllipse (-r - 9, -r - 9, r * 2 + 18, r * 2 + 18);
                lamp (L, r, 0.25f + 0.72f * v);
                break;
            }
            case 1:
                /* MOTION: seven strands, the supersaw's seven saws, that drift apart */
                for (int j = 0; j < 7; ++j)
                {
                    const float sp = (float) (j - 3) * v * 0.42f;
                    Path pp;
                    for (int i = 0; i <= 72; ++i)
                    {
                        const float a = (float) i / 72 * 2 * pi, rr = 88 + std::sin (a * 3 + t * (1 + (float) j * 0.13f) + sp * 3) * (5 + 34 * v) + (float) (j - 3) * 9 * v + e * 8, q = a + t * 0.25f + sp;
                        const Point<float> w (std::cos (q) * rr, std::sin (q) * rr * 0.88f);
                        if (i == 0) pp.startNewSubPath (w); else pp.lineTo (w);
                    }
                    glow (g, pp, j == 3 ? L : C, j == 3 ? 2.6f : 2.0f, j == 3 ? 0.95f : 0.4f + 0.2f * hash (j, 3));
                }
                break;
            case 2:
            {   /* SPACE: a tunnel, and dust that falls into it */
                for (int i = 0; i < 9; ++i)
                {
                    float f = (float) i / 9 + t * 0.07f; f -= std::floor (f);
                    const float rr = 10 + std::pow (f, 1.8f) * (74 + 78 * v);
                    Path pp; circle (pp, rr, rr * (1 - 0.25f * v), (1 - f) * 14 * v);
                    glow (g, pp, C, 2.0f, std::sin (jmin (1.0f, f * 1.15f) * pi) * (0.3f + 0.6f * v));
                }
                for (int i = 0; i < 46; ++i)
                {
                    float f = hash (i, 3) + t * (0.03f + 0.05f * hash (i, 4)); f -= std::floor (f);
                    const float rr = 20 + f * (62 + 84 * v), a = hash (i, 5) * 2 * pi, z = 1.2f + 2.2f * hash (i, 6) + e;
                    g.setColour ((i % 9 ? C : L).withMultipliedAlpha (std::sin (f * pi) * (0.2f + 0.75f * v)));
                    g.fillEllipse (std::cos (a) * rr - z, std::sin (a) * rr - z, 2 * z, 2 * z);
                }
                break;
            }
            case 3:
            {   /* DIRT: a clean wave that is pushed flat and tears */
                const int q = (int) (t * 14);
                for (int w = 0; w < 2; ++w)
                {
                    Path pp;
                    for (int i = 0; i <= 110; ++i)
                    {
                        const float u = (float) i / 110 * 2 - 1, x = std::sin ((u + 1) * pi * 2.5f + t * 4) * (50 + 18 * e), lim = 62 - 26 * v, cl = jlimit (-lim, lim, x * (1 + v * 4));
                        const float y = (x * (1 - v) + cl * v + (hash (i, q + w) - 0.5f) * v * v * 74) * std::sqrt (jmax (0.0f, 1 - u * u));
                        if (i == 0) pp.startNewSubPath (u * 142, y); else pp.lineTo (u * 142, y);
                    }
                    glow (g, pp, w ? A.interpolatedWith (Colours::white, off ? 0.0f : 0.7f) : A, w ? 1.6f : 3.4f, w ? 0.85f : 0.6f);
                }
                for (int i = 0; i < (int) (26 * v); ++i)
                {
                    float f = hash (i, 8) + t * (0.5f + hash (i, 7)); f -= std::floor (f);
                    g.setColour (A.interpolatedWith (Colour (0xffffb070), off ? 0.0f : 0.5f).withMultipliedAlpha (1 - f));
                    g.fillRect ((hash (i, 2) - 0.5f) * 220, (hash (i, 1) - 0.5f) * 40 - f * 90, 3.0f, 3 + 5 * (1 - f));
                }
                break;
            }
            case 4:
            {   /* PUNCH: a heart that hits on the beat (the song stands: on each note) */
                const float h = std::exp (-b * 5), r = 54 - 20 * v * (1 - h) + 46 * v * h;
                lamp (C, r, 0.12f + 0.75f * h * v);
                Path pp; circle (pp, r); glow (g, pp, C, 4.5f, 0.95f);
                for (int i = 0; i < 3; ++i)
                {
                    const float q = b + (float) i * 0.12f;
                    Path w; circle (w, jmin (158.0f, r + 12 + q * 92 * v)); glow (g, w, L, 2.4f, jmax (0.0f, (1 - q) * v * 0.75f));
                }
                break;
            }
            default:
            {   /* BREAK: a whole disc, cut in slices that jump */
                const int q = (int) (t * 8);
                for (int i = 0; i < 13; ++i)
                {
                    const float y = -104 + (float) i * 16, w = std::sqrt (jmax (0.0f, 112.0f * 112.0f - (y + 8) * (y + 8)));
                    const float dx = hash (i, q) < v * 0.8f ? (hash (i, q + 5) - 0.5f) * v * 130 : 0.0f;
                    if (hash (i, q + 2) < v * 0.3f) continue;
                    g.setColour (A.withMultipliedAlpha (0.10f)); g.fillRect (-w + dx - 3, y - 3, w * 2 + 6, 16.0f);
                    g.setColour (A.withMultipliedAlpha (0.25f + 0.45f * hash (i, 2) + 0.2f * e)); g.fillRect (-w + dx, y, w * 2, 10.0f);
                    if (std::abs (dx) > 4) { g.setColour (C.withMultipliedAlpha (0.7f)); g.fillRect (-w + dx * 1.5f, y + 10, w * 0.9f, 3.0f); }
                }
                break;
            }
        }
        g.restoreState();
        /* the ring: how far it is turned. Every segment is a little different, a few flicker */
        const int n = 46;
        const float home = p->macroHome (k);
        for (int i = 0; i < n; ++i)
        {
            const float f = (float) i / (n - 1), a = pi * 0.75f + f * pi * 1.5f + pi * 0.5f;
            const bool lit = f <= v + 1e-4f;
            Path pp; pp.addCentredArc (0, 0, 186, 186, 0, a, a + 0.066f, true);
            float w = 0.70f + 0.30f * hash (i, k); if (lit && hash (i, k + 9) > 0.93f) w *= 0.6f + 0.4f * std::sin (t * 17 + (float) i);
            if (hot) { g.setColour (A.withMultipliedAlpha (0.25f + 0.75f * (0.5f + 0.5f * std::sin (t * 26 - (float) i * 0.28f)))); g.strokePath (pp, PathStrokeType (10)); continue; }
            if (lit) { g.setColour (col.withMultipliedAlpha (0.16f * w)); g.strokePath (pp, PathStrokeType (24)); g.setColour (col.withMultipliedAlpha (w)); g.strokePath (pp, PathStrokeType (hov ? 12.0f : 10.0f)); }
            else { g.setColour (ON().withAlpha (0.10f)); g.strokePath (pp, PathStrokeType (8)); }
        }
        {   /* home: a small mark outside */
            const float a = pi * 0.75f + home * pi * 1.5f;
            g.setColour (L.withMultipliedAlpha (0.7f)); g.fillEllipse (std::cos (a) * 206 - 4, std::sin (a) * 206 - 4, 8, 8);
        }
    }

    /* a neon line that has seen nights: it wobbles, runs uneven, drops out here and there and has a faint ghost beside
       it (the VHS colour shift). Seeded by the line's place: the same every time it is drawn. */
    static void worn (Graphics& g, const std::vector<Point<float>>& pts, Colour c, float w, int seed)
    {
        if (pts.size() < 2) return;
        Random rnd (seed);
        std::vector<Point<float>> out;
        for (size_t i = 0; i + 1 < pts.size(); ++i)
        {
            const auto a = pts[i], b = pts[i + 1];
            const int n = jmax (1, (int) (a.getDistanceFrom (b) / 3.0f));
            for (int k = 0; k < n; ++k) out.push_back (a + (b - a) * ((float) k / (float) n));
        }
        out.push_back (pts.back());
        for (int ghost = 0; ghost < 2; ++ghost)
        {
            const float dx = ghost == 0 ? 1.6f : 0.0f, dy = ghost == 0 ? 0.8f : 0.0f, a = ghost == 0 ? 0.35f : 1.0f, wm = ghost == 0 ? 0.7f : 1.0f;
            size_t i = 0;
            while (i + 1 < out.size())
            {
                const int run = 3 + rnd.nextInt (12);
                if (rnd.nextFloat() < 0.10f) { i += (size_t) (1 + rnd.nextInt (3)); continue; }
                Path pp;
                for (size_t k = i; k < jmin (out.size(), i + (size_t) run + 1); ++k)
                {
                    const float j = w * 0.35f;
                    const Point<float> q (out[k].x + dx + rnd.nextFloat() * 2 * j - j, out[k].y + dy + rnd.nextFloat() * 2 * j - j);
                    if (k == i) pp.startNewSubPath (q); else pp.lineTo (q);
                }
                g.setColour (c.withMultipliedAlpha (a * (0.55f + 0.45f * rnd.nextFloat())));
                g.strokePath (pp, PathStrokeType (w * wm * (0.7f + 0.55f * rnd.nextFloat()), PathStrokeType::curved, PathStrokeType::rounded));
                i += (size_t) run;
            }
        }
    }
    static Path chamferPath (Rectangle<float> r, float c)
    {
        Path pp;
        pp.startNewSubPath (r.getX() + c, r.getY()); pp.lineTo (r.getRight(), r.getY()); pp.lineTo (r.getRight(), r.getBottom() - c);
        pp.lineTo (r.getRight() - c, r.getBottom()); pp.lineTo (r.getX(), r.getBottom()); pp.lineTo (r.getX(), r.getY() + c); pp.closeSubPath();
        return pp;
    }
    static std::vector<Point<float>> chamferPts (Rectangle<float> r, float c)
    {
        return { { r.getX() + c, r.getY() }, { r.getRight(), r.getY() }, { r.getRight(), r.getBottom() - c }, { r.getRight() - c, r.getBottom() },
                 { r.getX(), r.getBottom() }, { r.getX(), r.getY() + c }, { r.getX() + c, r.getY() } };
    }

    void renderStill (float sc)
    {
        cacheScale = sc;
        const int w = jmax (1, (int) std::ceil (DW * sc)), h = jmax (1, (int) std::ceil (DH * sc));
        cache = Image (Image::RGB, w, h, true);
        {
            Graphics g (cache);
            g.addTransform (AffineTransform::scale (sc));
            const Colour bgTop = skin == 0 ? Colour (0xff06101a) : Colour (0xff120614), bgBot = skin == 0 ? Colour (0xff030509) : Colour (0xff050205);
            g.setGradientFill (ColourGradient (bgTop, 0, 0, bgBot, 0, DH, false));
            g.fillRect (0.0f, 0.0f, DW, DH);
            Random rnd (9);
            g.setColour ((skin == 0 ? Colour (0xff0a2030) : Colour (0xff2a0a2e)).withAlpha (0.6f));
            for (float x = 0; x < DW;) { const float bw = 30.0f + (float) rnd.nextInt (61), bh = 60.0f + (float) rnd.nextInt (161); g.fillRect (x, DH - bh, bw - 4, bh); x += bw; }
            int seed = 100;
            for (auto& q : sections())
            {
                g.setColour ((skin == 0 ? Colour (0xff03070b) : Colour (0xff0a030b)).withAlpha (0.84f));
                g.fillPath (chamferPath (q.r, 14));
                worn (g, chamferPts (q.r, 14), ON().withAlpha (0.55f), 1.7f, ++seed);
                g.setColour (ACC()); g.fillRect (q.r.getX(), q.r.getY(), 6.0f, 26.0f);
                txt (g, q.name, q.r.getX() + 16, q.r.getY() + 20, 15.0f, LEG(), 1, Justification::left, 1.5f);
            }
            {
                GlyphArrangement ga; ga.addLineOfText (theme::fontPt (76.0f, 1), "4AM", 26.0f, 80.0f);
                Path lp; ga.createPath (lp);
                ColourGradient cg (Colours::white, 0, 14, Colour (0xfff2b3d9), 0, 82, false);
                cg.addColour (0.48, Colour (0xffb8b8cc)); cg.addColour (0.52, Colour (0xff40334d));
                g.setGradientFill (cg); g.fillPath (lp);
                g.setColour (ACC()); g.strokePath (lp, PathStrokeType (1.5f));
            }
            txt (g, "DRIFT  .  PHONK  .  NIGHT", 178, 46, 14.0f, ACC(), 1, Justification::left, 3.0f);
            txt (g, "D4WN // EST. 2026", 178, 68, 11.0f, LEG(), 0, Justification::left, 2.0f);
            if (page == 0) return;
            txt (g, "FILTER ENV", 125, 503, 11.0f, LEG(), 0, Justification::horizontallyCentred);
            txt (g, "AMP ENV", 310, 503, 11.0f, LEG(), 0, Justification::horizontallyCentred);
            txt (g, "PITCH DRIFT", 625, 610, 10.0f, LEG(), 0, Justification::horizontallyCentred);
            const Colour subC = ON().withAlpha (0.9f).withMultipliedBrightness (0.6f);
            const char* sub[] = { "tape wow & flutter", "bits and rate", "octave-up hall", "VHS: soft top, hiss" };
            for (int i = 0; i < 4; ++i) txt (g, sub[i], 482.0f + (float) i * 88, 503, 8.5f, subC, 0, Justification::horizontallyCentred);
            const char* csub[] = { "random stutters", "snaps in steps", "vocal chop" };
            for (int i = 0; i < 3; ++i) txt (g, csub[i], 895.0f + (float) i * 115, 570, 8.5f, subC, 0, Justification::horizontallyCentred);
        }
    }

    void ring (Graphics& g, Point<float> c, float r, float v, Colour on, int segs, float th, int seed) const
    {
        Random rnd (seed);
        const float a0 = MathConstants<float>::pi * 0.75f, a1 = MathConstants<float>::pi * 2.25f;
        static const float fl[6] = { 1, 1, 1, 0.85f, 0.6f, 0.35f };
        for (int i = 0; i < segs; ++i)
        {
            const float t = (float) i / (float) (segs - 1), a = a0 + (a1 - a0) * t, da = (a1 - a0) / (float) segs * 0.32f;
            const bool lit = t <= v + 1e-4f;
            const float flick = fl[rnd.nextInt (6)];
            const float jr = lit ? rnd.nextFloat() * 1.6f - 0.8f : 0.0f;
            const float d0 = da * (lit ? 0.8f + 0.3f * rnd.nextFloat() : 1.0f);
            Path s; s.addCentredArc (c.x, c.y, r + jr, r + jr, 0, a - d0 + MathConstants<float>::halfPi, a + da + MathConstants<float>::halfPi, true);
            if (lit) { g.setColour (on.withMultipliedAlpha (0.14f * flick)); g.strokePath (s, PathStrokeType (th + 6.0f)); }
            g.setColour (lit ? on.withMultipliedAlpha (flick) : OFF());
            g.strokePath (s, PathStrokeType (th));
        }
    }
    void seven (Graphics& g, float x, float y, float hgt, const String& s, Colour c) const
    {
        static const char* segs[] = { "abcdef", "bc", "abged", "abgcd", "fgbc", "afgcd", "afgedc", "abc", "abcdefg", "abcdfg" };
        const float w = hgt * 0.5f, t = hgt * 0.11f;
        for (auto ch : s)
        {
            const String on = ch == '-' ? "g" : (ch >= '0' && ch <= '9' ? segs[ch - '0'] : "");
            const Rectangle<float> geo[] = { { x + t, y, w - 2 * t, t }, { x + w - t, y + t, t, hgt / 2 - t * 1.5f }, { x + w - t, y + hgt / 2 + t / 2, t, hgt / 2 - t * 1.5f },
                                             { x + t, y + hgt - t, w - 2 * t, t }, { x, y + hgt / 2 + t / 2, t, hgt / 2 - t * 1.5f }, { x, y + t, t, hgt / 2 - t * 1.5f },
                                             { x + t, y + hgt / 2 - t / 2, w - 2 * t, t } };
            for (int k = 0; k < 7; ++k) { g.setColour (on.containsChar ((juce_wchar) ('a' + k)) ? c : c.withAlpha (0.08f)); g.fillRect (geo[k]); }
            x += w + hgt * 0.18f;
        }
    }
    void drawLive (Graphics& g)
    {
        using namespace fouram;
        int seed = 1000;
        for (int i = 0; i < (int) ctls.size(); ++i)
        {
            auto& c = ctls[(size_t) i];
            const Colour col = c.acc ? ACC() : ON();
            const bool hov = i == hover || i == drag;
            switch (c.kind)
            {
                case Macro:
                {   /* (its picture is drawn on top, by itself) */
                    const float x = c.hit.getCentreX(); const int k = c.par;
                    const bool off = dead (k), learn = learning() == k;
                    txt (g, c.label, x, 400, 21.0f, off ? OFF().withAlpha (0.3f) : (hov ? col : LEG()), 1, Justification::horizontallyCentred, 4.0f);
                    String line = learn ? String ("TURN A CONTROLLER KNOB") : macroMoves (k);
                    if (! learn && ! off) if (const int kn = s != nullptr ? s->knobOf (*param (k)) : -1; kn >= 0) line = "KNOB " + String (kn + 1) + "  |  " + line;
                    txt (g, line, x, 420, 10.5f, learn ? ACC() : ON().withAlpha (off ? 0.3f : 0.75f), 0, Justification::horizontallyCentred);
                    break;
                }
                case Page:
                {
                    const bool on = page == c.value;
                    if (on) { g.setColour (ACC()); g.fillPath (chamferPath (c.hit, 7)); }
                    else worn (g, chamferPts (c.hit, 7), ACC().withAlpha (0.6f), 1.2f, ++seed);
                    txt (g, c.label, c.hit.getCentreX(), c.hit.getY() + 23, 12.0f, on ? Colours::black : LEG(), 0, Justification::horizontallyCentred);
                    break;
                }
                case Renew:
                    g.setColour (ACC().withAlpha (hov ? 0.4f : 0.2f)); g.fillPath (chamferPath (c.hit, 7));
                    worn (g, chamferPts (c.hit, 7), ACC(), 1.4f, ++seed);
                    txt (g, c.label, c.hit.getCentreX(), c.hit.getY() + 24, 14.0f, Colours::white, 1, Justification::horizontallyCentred, 1.0f);
                    break;
                case Peek: break;
                case Knob:
                {
                    const auto ctr = c.hit.getCentre();
                    const bool gone = dead (c.par), learn = learning() == c.par;
                    ring (g, ctr, c.r, gone ? -1.0f : norm (c.par), learn ? ACC() : col, c.segs, c.th, ++seed);
                    const float pt = c.r >= 28 ? 12.0f : 10.0f, base = ctr.y + c.r + (c.r >= 28 ? 22.0f : (c.r >= 18 ? 17.0f : 21.0f));
                    txt (g, learn ? String ("TURN ONE") : hov && ! gone ? FourAmPlugin::text (c.par, val (c.par)) : c.label, ctr.x, base, pt, gone ? ON().withAlpha (0.25f) : learn ? ACC() : hov ? col : LEG(), 0, Justification::horizontallyCentred);
                    break;
                }
                case Choice:
                {
                    const bool on = choice (c.par) == c.value;
                    if (c.par == VMODE)
                    {
                        if (on) { g.setColour (ON()); g.fillPath (chamferPath (c.hit, 7)); }
                        else worn (g, chamferPts (c.hit, 7), ON().withAlpha (0.5f), 1.2f, ++seed);
                        txt (g, c.label, c.hit.getCentreX(), c.hit.getY() + 23, 13.0f, on ? Colours::black : LEG(), 0, Justification::horizontallyCentred);
                        break;
                    }
                    if (on) { g.setColour (ON()); g.fillRect (c.hit); }
                    else { g.setColour (OFF()); g.drawRect (c.hit, 1.0f); }
                    txt (g, c.label, c.hit.getCentreX(), c.hit.getY() + 16, 11.0f, on ? Colours::black : LEG(), 0, Justification::horizontallyCentred);
                    break;
                }
                case EngLabel:
                    txt (g, c.label + "  " + String (choiceName (c.par, choice (c.par))), c.hit.getCentreX(), c.hit.getY() + 17, 12.0f, dead (c.par) ? ON().withAlpha (0.25f) : hov ? ON() : LEG(), 0, Justification::horizontallyCentred);
                    g.setColour (OFF()); g.drawRect (c.hit, 1.0f);
                    break;
                case Card:
                {
                    bool on = false; String desc;
                    if (c.par == OSCA) { on = choice (OSCA) == c.value; desc = c.value == 3 ? "the Memphis bell as an oscillator" : "Amapiano bass, the pitch drops in"; }
                    else if (c.par == GLIDE) { on = val (GLIDE) > 0.001f && choice (VMODE) > 0; desc = "mono, slides between notes"; }
                    else { on = val (c.par) > 0.001f; desc = "hard 808 clip, loud and dirty"; }
                    g.setColour (on ? ACC().withAlpha (0.22f) : DIM()); g.fillPath (chamferPath (c.hit, 8));
                    worn (g, chamferPts (c.hit, 8), on ? ACC() : OFF(), 1.4f, ++seed);
                    txt (g, c.label, c.hit.getX() + 14, c.hit.getY() + 19, 15.0f, on ? ACC() : LEG());
                    txt (g, desc, c.hit.getX() + 14, c.hit.getY() + 35, 10.0f, on ? LEG() : ON().withAlpha (0.38f));
                    if (on && c.par != OSCA) seven (g, c.hit.getRight() - 52, c.hit.getY() + 10, 22, String (jmin (99, roundToInt (norm (c.par) * 100))).paddedLeft ('0', 2), ACC());
                    break;
                }
                case ChopOn:
                    txt (g, val (CHOP) > 0.001f ? "CHOP PATTERN" : "CHOP PATTERN  (off - click)", c.hit.getX() + 2, c.hit.getY() + 12, 11.0f, val (CHOP) > 0.001f ? LEG() : ON().withAlpha (0.4f));
                    break;
                case Pattern:
                {
                    const int pat = p->chopPattern();
                    const bool active = val (CHOP) > 0.001f;
                    for (int s = 0; s < 16; ++s)
                    {
                        const bool on = ((pat >> (15 - s)) & 1) != 0;
                        g.setColour (on ? ACC().withMultipliedAlpha (active ? 1.0f : 0.4f) : OFF());
                        g.fillRect (c.hit.getX() + (float) s * 21, c.hit.getY(), 17.0f, 30.0f);
                    }
                    break;
                }
                case Preset:
                {
                    g.setColour (Colours::black.withAlpha (0.7f)); g.fillRect (c.hit);
                    const String nm = p->presetName(), shown = nm.contains (" - ") ? nm.fromFirstOccurrenceOf (" - ", false, false) : nm;
                    txt (g, "PLAY >  " + shown.toUpperCase(), c.hit.getX() + 20, c.hit.getY() + 36, 26.0f, Colours::white.withAlpha (0.92f), 1, Justification::left, 2.0f);
                    break;
                }
                case PrevNext: if (hov) txt (g, c.label, c.hit.getCentreX(), c.hit.getY() + 36, 24.0f, ON(), 0, Justification::horizontallyCentred); break;   /* the sketch shows no arrows: only on hover */
                case Save: txt (g, c.label, c.hit.getCentreX(), c.hit.getY() + 20, 14.0f, ACC(), 0, Justification::horizontallyCentred); break;
                case Share: txt (g, c.label, c.hit.getCentreX(), c.hit.getY() + 20, 14.0f, hov ? Colours::white : ON(), 0, Justification::horizontallyCentred); break;
                case Logo: break;
            }
        }
        const float sA = val (SHAPE), sB = p->isFirst() ? sA : val (SHAPEB);
        if (page == 0)
        {
            oscWave (g, { 38, 482, 160, 84 }, choice (OSCA), sA, ON(), 11);
            oscWave (g, { 212, 482, 160, 84 }, choice (OSCB), sB, ACC(), 12);
            filterCurve (g, { 386, 482, 178, 84 });
            txt (g, String ("A  ") + choiceName (OSCA, choice (OSCA)), 118, 592, 12.0f, LEG(), 0, Justification::horizontallyCentred);
            txt (g, String ("B  ") + choiceName (OSCB, choice (OSCB)), 292, 592, 12.0f, LEG(), 0, Justification::horizontallyCentred);
            txt (g, choiceName (FILTER, choice (FILTER)), 475, 592, 12.0f, LEG(), 0, Justification::horizontallyCentred);
            return;
        }
        oscWave (g, { 36, 126, 165, 62 }, choice (OSCA), sA, ON(), 11);
        oscWave (g, { 212, 126, 165, 62 }, choice (OSCB), sB, ACC(), 12);
        filterCurve (g, { 606, 126, 318, 104 });
        envShape (g, { 40, 395, 170, 90 }, FATT, ON(), 21);
        envShape (g, { 225, 395, 170, 90 }, AATT, ACC(), 22);
        {
            std::vector<Point<float>> pts;
            const float t = (float) (Time::getMillisecondCounter() % 100000) * 0.001f, wv = 0.25f + val (WOBBLE);
            for (int i = 0; i <= 330; i += 3)
                pts.push_back ({ 460.0f + (float) i, 565.0f + wv * (std::sin ((float) i * 0.06f + t * 2.0f) * 10.0f + std::sin ((float) i * 0.37f + t * 9.0f) * 3.0f) });
            worn (g, pts, ON(), 1.8f, 33);
        }
    }
    void oscWave (Graphics& g, Rectangle<float> r, int eng, float sh, Colour c, int seed) const
    {
        g.setColour (DIM()); g.fillRect (r);
        std::vector<Point<float>> pts;
        for (int i = 0; i <= (int) r.getWidth() - 12; i += 2)
        {
            const float t = (float) i / (r.getWidth() - 12) * 2.0f, ph = t - std::floor (t);
            float v = 0;
            switch (eng)
            {
                case 1: for (int j = -1; j < 2; ++j) { const float q = t + (float) j * (0.04f + 0.16f * val (fouram::DETUNE)) + 1.0f; v += (2 * (q - std::floor (q)) - 1) * (j == 0 ? 0.55f : 0.14f + 0.16f * sh); } break;
                case 2: if (p->isFirst()) v = std::sin (2 * MathConstants<float>::pi * t) * 0.6f + 0.3f * std::sin (6 * MathConstants<float>::pi * t + sh * 4);
                        else { const auto& tb = fouram::Tables::get(); v = 0.85f * tb.read (&tb.t[fouram::Tables::at (choice (fouram::TABLE), 4, 0)], sh, ph); } break;   /* (the wave itself) */
                case 3: v = (ph < 0.5f ? 0.4f : -0.4f) + (std::fmod (ph * 1.48f, 1.0f) < 0.5f ? 0.3f : -0.3f); break;
                case 5: v = 0.9f * std::sin (2 * MathConstants<float>::pi * t + sh * 5 * std::sin (4 * MathConstants<float>::pi * t)); break;
                case 4: v = std::sin (2 * MathConstants<float>::pi * t * (1.0f + 1.5f * std::exp (-t * 3))) * std::exp (-t * 0.8f); break;
                default: v = sh < 0.34f ? 1 - 4 * std::abs (ph - 0.5f) : (sh < 0.67f ? 2 * ph - 1 : (ph < 0.5f ? 0.8f : -0.8f)); break;
            }
            pts.push_back ({ r.getX() + 6 + (float) i, r.getY() + r.getHeight() * 0.5f - v * r.getHeight() * 0.42f });
        }
        worn (g, pts, c, 1.6f, seed);
    }
    void filterCurve (Graphics& g, Rectangle<float> r) const
    {
        g.setColour (DIM()); g.fillRect (r);
        g.setColour (OFF());
        for (float x = r.getX(); x < r.getRight(); x += 31.0f) g.drawVerticalLine ((int) x, r.getY(), r.getBottom());
        const float cut = norm (fouram::CUTOFF), res = val (fouram::RESO), mode = val (fouram::FMODE);
        const int type = choice (fouram::FILTER);
        std::vector<Point<float>> pts;
        for (int i = 0; i <= (int) r.getWidth(); i += 3)
        {
            const float f = (float) i / r.getWidth(), order = type == 3 ? 4.0f : 8.0f, x = std::pow (f / jmax (0.02f, cut), order);
            const float lp = 1.0f / (1.0f + x), hp = x / (1.0f + x);
            const float gn = (type == 0 || type == 3) ? lp * (1 - mode) + hp * mode : lp;
            const float peak = res * 0.55f * std::exp (-std::pow ((f - cut) / 0.05f, 2.0f));
            pts.push_back ({ r.getX() + (float) i, jmax (r.getY() + 4, r.getBottom() - 4 - (gn * 0.68f + peak * 0.58f) * r.getHeight()) });
        }
        worn (g, pts, ON(), 2.4f, 41);
    }
    void envShape (Graphics& g, Rectangle<float> r, int base, Colour c, int seed) const
    {
        g.setColour (DIM()); g.fillRect (r);
        const float a = norm (base) * 0.3f + 0.02f, d = norm (base + 1) * 0.3f + 0.04f, s = norm (base + 2), rl = norm (base + 3) * 0.3f + 0.04f;
        const float x0 = r.getX() + 8, wd = 154, y0 = r.getY() + 82, ht = 74;
        const float tot = a + d + 0.2f + rl;
        worn (g, { { x0, y0 }, { x0 + wd * a / tot, y0 - ht }, { x0 + wd * (a + d) / tot, y0 - ht * s }, { x0 + wd * (a + d + 0.2f) / tot, y0 - ht * s }, { x0 + wd, y0 } }, c, 2.2f, seed);
    }
    void glitchOverlay (Graphics& g, Point<float> off, float dens)
    {
        if (cache.isNull()) return;
        Random rnd (glitchT * 97 + 3);
        Graphics::ScopedSaveState keepG (g);
        g.addTransform (AffineTransform::scale (1.0f / dens).translated (off));   /* (from here on in the picture's own pixels) */
        for (int i = 0; i < 4; ++i)
        {
            const int y = rnd.nextInt (jmax (1, cache.getHeight() - roundToInt (20 * dens))), h = roundToInt ((float) (3 + rnd.nextInt (10)) * dens), dx = roundToInt ((float) (rnd.nextInt (40) - 20) * dens);
            g.drawImage (cache, dx, y, cache.getWidth(), h, 0, y, cache.getWidth(), h);
        }
    }
};
