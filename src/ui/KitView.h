/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* The K1T's big panel in the lower zone, in 4AM's night look (worn neon, flickering segments, grain, VHS shift):
 * the lanes as tabs on top, then MACHINE (ERROR KIT, D4WN, FM KIT), SOUND (the machine's knobs or the sample with its
 * wave), PLAY (choke, one shot / gate, swing, duplicate, own track), SHAPE (envelope and filter, or the ERROR KIT's
 * deeper knobs) and LFO | VELOCITY. Everything the inspector's lane editor did, on one page - the inspector stays free.
 * It uses the lane editor's own logic (a hidden LanePanel: names, values, which knobs a machine has). */
#pragma once
#include "LaneEdit.h"
#include "TrigStrip.h"
#include "ShareCard.h"
#include "NightLook.h"

class KitView : public Component, private Timer, public SettableTooltipClient
{
public:
    explicit KitView (Session& se) : s (se), lp (se)
    {
        lp.lane = [this] { return s.beatLane; };
        lp.page = 1;
        lp.onLoad = [this] {
            auto fc = std::make_shared<FileChooser> ("Load a sample", File(), "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3");
            SafePointer<KitView> safe (this);
            fc->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [safe, fc] (const FileChooser& f) {
                if (safe == nullptr || ! f.getResult().existsAsFile()) return;
                auto& s = safe->s;
                auto* sc = s.stepClip();
                auto* k = s.ensureKit();
                auto* ch = sc != nullptr ? sc->getChannels()[s.beatLane] : nullptr;
                if (k == nullptr || ch == nullptr) return;
                k->removePad (ch->noteNumber.get());
                k->setPadFile (ch->noteNumber.get(), f.getResult());
                ch->name = f.getResult().getFileNameWithoutExtension();
                s.changed();
                safe->lp.update(); safe->placeWave(); safe->repaint();
            });
        };
        lp.onSlice = [this] (const File& f) { SliceDialog::open (s, f); };
        addChildComponent (lp.wave);   /* the sample's wave lives here (start/end drag works as before) */
        lp.update();
        startTimerHz (20);
    }

    void demoLock() { heldStep = 6; demoLocks = { 6, 11 }; if (auto* sc = s.stepClip()) { auto p = sc->getPattern (0); p.setNote (0, 6, true); p.setNote (0, 11, true); } lockShow = { { kit::MPITCH, 0.72f }, { kit::MDECAY, 0.2f }, { kit::MSHAPE, 0.7f } }; repaint(); }   /* a picture */
    void resized() override { cache = {}; placeWave(); }
    void paint (Graphics& g) override
    {
        const float sc = scale();
        const auto off = offset (sc);
        if (cache.isNull() || cacheScale != sc) renderStill (sc);
        auto frame = cache.createCopy();
        {
            Graphics fg (frame);
            fg.addTransform (AffineTransform::scale (sc));
            build();
            drawLive (fg);
        }
        nightPost (frame, sc, grain, { 82, 344, 396, 612 });
        g.drawImageAt (frame, (int) off.x, (int) off.y);
    }
    void mouseDown (const MouseEvent& e) override
    {
        const auto d = toDesign (e.position);
        build();
        drag = -1;
        for (int i = (int) ctls.size(); --i >= 0;)
            if (ctls[(size_t) i].hit.contains (d)) { click (ctls[(size_t) i], d, e); if (ctls[(size_t) i].kind == Knob) drag = i; return; }
    }
    void mouseDrag (const MouseEvent& e) override
    {
        if (drag < 0 || drag >= (int) ctls.size() || kit() == nullptr) return;
        auto& c = ctls[(size_t) drag];
        kit()->setKnob (lp.note(), c.which, jlimit (0.0f, 1.0f, dragStart - (float) e.getDistanceFromDragStartY() / (e.mods.isShiftDown() ? 900.0f : 220.0f)));
        lp.wave.repaint();
        repaint();
    }
    void mouseUp (const MouseEvent&) override { drag = -1; }
    void mouseDoubleClick (const MouseEvent& e) override
    {
        const auto d = toDesign (e.position);
        for (auto& c : ctls) if (c.kind == Knob && c.hit.contains (d) && kit() != nullptr) { kit()->setKnob (lp.note(), c.which, kit::knobDefault (c.which)); repaint(); return; }
    }
    void mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w) override
    {
        const auto d = toDesign (e.position);
        for (auto& c : ctls)
            if (c.kind == Knob && c.hit.contains (d) && kit() != nullptr)
            {
                kit()->setKnob (lp.note(), c.which, jlimit (0.0f, 1.0f, kit()->knob (lp.note(), c.which) + w.deltaY * 0.06f));
                repaint();
                return;
            }
    }
    void mouseMove (const MouseEvent& e) override
    {
        const auto d = toDesign (e.position);
        int h = -1;
        for (int i = 0; i < (int) ctls.size(); ++i) if (ctls[(size_t) i].hit.contains (d)) h = i;
        if (h != hover) { hover = h; setTooltip (h >= 0 ? ctls[(size_t) h].tip : String()); repaint(); }
    }
    void mouseExit (const MouseEvent&) override { hover = -1; repaint(); }

private:
    enum Kind { Knob, Lane, Play, Machine, Choke, Filter, Btn, Step };
    struct Ctl { Kind kind; Rectangle<float> hit; int which = 0; float r = 0; String label; bool acc = false; String tip; int id = 0; };
    Session& s;
    LanePanel lp;
    std::vector<Ctl> ctls;
    Image cache; float cacheScale = 0;
    std::vector<uint8> grain;
    int heldStep = -1; Array<int> demoLocks; std::map<int, float> lockShow;
    int drag = -1, hover = -1;
    float dragStart = 0;
    String lastSig;

    static constexpr float DW = 1600, DH = 640;
    float scale() const { return jmax (0.2f, jmin ((float) getWidth() / DW, (float) getHeight() / DH)); }
    Point<float> offset (float sc) const { return { std::round (((float) getWidth() - DW * sc) * 0.5f), std::round (((float) getHeight() - DH * sc) * 0.5f) }; }
    Point<float> toDesign (Point<float> q) const { const float sc = scale(); return (q - offset (sc)) / sc; }
    KitPlugin* kit() const { return s.kit(); }
    int machine() const { return lp.machine(); }

    static Colour ON()  { return Colour (0xff19f2ff); }
    static Colour ACC() { return Colour (0xffff2a4f); }
    static Colour LEG() { return Colour (0xe6bff6ff); }
    static Colour LOCK() { return Colour (0xffffb020); }   /* a value that belongs to one step */
    static Colour OFF() { return ON().withAlpha (0.08f); }

    void txt (Graphics& g, const String& t, float x, float base, float pt, Colour c, int style = 0, Justification j = Justification::left, float spacing = 0.0f) const
    {
        auto f = theme::fontPt (pt, style);
        if (spacing != 0.0f) f = f.withExtraKerningFactor (spacing / pt);
        g.setFont (f); g.setColour (c);
        g.drawSingleLineText (t, roundToInt (x), roundToInt (base), j);
    }

    /* ------------------------------------------------------------------------------------- the page --- */
    struct Sec { Rectangle<float> r; const char* name; };
    static const std::vector<Sec>& sections()
    {
        static const std::vector<Sec> v = {
            { { 20, 92, 470, 250 }, "MACHINE" }, { { 500, 92, 710, 250 }, "SOUND" }, { { 1220, 92, 360, 250 }, "PLAY" },
            { { 20, 352, 1170, 268 }, "SHAPE" }, { { 1200, 352, 380, 268 }, "LFO  |  VELOCITY" } };
        return v;
    }
    void knob (int which, float cx, float cy, float r, bool acc, const String& tip = {})
    {
        const char* nm = lp.errorName (which);
        static const char* names[kit::NKNOB] = { "START", "END", "FADE IN", "FADE OUT", "TUNE", "FINE", "LEVEL", "PAN", "ATTACK", "DECAY", "RELEASE", "CUTOFF", "RESO", "DRIVE", "SWING", "PITCH", "DECAY", "COLOR", "SHAPE", "SWEEP", "CONTOUR",
                                                 "WAVE", "PWM", "ATTACK", "SLOPE", "REPEAT", "SWP SLOPE", "FM WAVE", "MODE", "FM2 WAVE",
                                                 "CLICK", "CLICK LVL", "CLICK PIT", "CUTOFF", "RESO", "FILTER", "DRIVE", "DIST", "CRUSH",
                                                 "LEVEL", "VELO", "LFO RATE", "LFO WAVE", "LFO SYNC", "RETRIG", "LFO PHASE", "LFO AMT", "LFO TO", "VEL AMT", "VEL TO" };
        ctls.push_back ({ Knob, { cx - r - 8, cy - r - 8, r * 2 + 16, r * 2 + 16 }, which, r, nm != nullptr ? String (nm) : String (names[which]), acc, tip });
    }
    void build()
    {
        using namespace kit;
        ctls.clear();
        /* the lanes */
        if (auto* c = s.stepClip())
        {
            const int n = jmin (12, c->getChannels().size());
            const float w = 1130.0f / (float) jmax (1, n);
            for (int i = 0; i < n; ++i)
            {
                const auto full = c->getChannels()[i]->name.get();
                ctls.push_back ({ Lane, { 310.0f + (float) i * w, 24, w - 30, 48 }, i, 0, full, false, "Edit this lane" });
                ctls.push_back ({ Play, { 310.0f + (float) i * w + w - 28, 24, 22, 48 }, i, 0, "", false, "Hear it" });
            }
        }
        if (kit() == nullptr) return;
        ctls.push_back ({ Btn, { 1456, 36, 124, 26 }, 0, 0, "LOAD", false, "Load a K1T kit file", 21 });
        /* MACHINE */
        const int r1[] = { M_SAMPLE, M_EDRUM, M_ESNARE, M_ECYMBAL, M_EHAT };
        for (int i = 0; i < 5; ++i) ctls.push_back ({ Machine, { 36.0f + (float) i * 88, 150, 82, 34 }, r1[i], 0, machineName (r1[i]), false, i == 0 ? "SAMPLE: the lane plays a sample file" : "ERROR KIT: a voice of the LXR engine" });
        ctls.push_back ({ Machine, { 332, 218, 70, 34 }, M_FMDRUM, 0, machineName (M_FMDRUM), false, "FM DRUM: two sines, one bending the other" });
        ctls.push_back ({ Machine, { 406, 218, 70, 34 }, M_PHYS, 0, machineName (M_PHYS), false, "PHYS: a struck resonator - strings, wood, metal, bells" });
        static const char* an[] = { "KICK", "SNARE", "HAT", "NOISE" };
        for (int i = 0; i < 4; ++i) ctls.push_back ({ Machine, { 36.0f + (float) i * 72, 218, 68, 34 }, M_AKICK + i, 0, an[i], false, "ANALOG: a circuit-style voice with four big knobs" });
        const int r3[] = { 1, 2, 7, 3, 4, 5, 6 };
        for (int i = 0; i < 7; ++i) ctls.push_back ({ Machine, { 36.0f + (float) i * 62, 286, 58, 34 }, r3[i], 0, machineName (r3[i]), false, "FM KIT: a synthesized FM drum" });
        const int m = machine();
        const bool err = isError (m), synth = m != M_SAMPLE;
        /* SOUND */
        if (synth)
        {
            const int big[] = { MPITCH, MDECAY, MCOLOR, MSHAPE }, small[] = { MSWEEP, MCONTOUR, GAIN, PAN };
            for (int i = 0; i < 4; ++i) knob (big[i], 576.0f + (float) i * 124, 210, 46, i % 2 == 1);
            for (int i = 0; i < 4; ++i) knob (small[i], 1070.0f + (float) (i % 2) * 88, i < 2 ? 160.0f : 262.0f, 26, i % 2 == 1);
        }
        else
        {
            const char* bn[] = { "LOAD", "REVERSE", "NORMALIZE", "SLICE...", "FIT TO TEMPO" };
            for (int i = 0; i < 5; ++i) ctls.push_back ({ Btn, { 520.0f + (float) i * 136, 238, 128, 24 }, 0, 0, bn[i], false, {}, i });
            const int k6[] = { TUNE, FINE, GAIN, PAN, FADEIN, FADEOUT };
            for (int i = 0; i < 6; ++i) knob (k6[i], 560.0f + (float) i * 112, 300, 16, i % 2 == 1);
        }
        /* PLAY */
        const char* ck[] = { "OFF", "1", "2", "3", "4" };
        for (int i = 0; i < 5; ++i) ctls.push_back ({ Choke, { 1236.0f + (float) i * 66, 150, 60, 28 }, i, 0, ck[i], false, "Choke group: a sound in the same group stops the others" });
        ctls.push_back ({ Btn, { 1236, 220, 150, 28 }, 0, 0, (bool) lp.flag ("gate", false) ? "GATE" : "ONE SHOT", false, "ONE SHOT: always plays to the end  |  GATE: stops with the step", 10 });
        knob (SWING, 1500, 228, 26, true, "Swing for this lane only");
        ctls.push_back ({ Btn, { 1236, 290, 160, 30 }, 0, 0, "DUPLICATE", false, "A copy of this lane with its sound and steps", 11 });
        ctls.push_back ({ Btn, { 1404, 290, 160, 30 }, 0, 0, "OWN TRACK", false, "This lane on a track of its own (own fader and effects in MIX)", 12 });
        /* SHAPE */
        if (err)
        {
            auto ek = lp.errorKnobs();
            for (int i = 0; i < ek.size(); ++i) knob (ek[i], 80.0f + (float) (i % 9) * 128, i < 9 ? 402.0f : 470.0f, 19, (i / 3) % 2 == 1);
        }
        else
        {
            if (! synth) { knob (ATTACK, 90, 432, 28, false); knob (DECAY, 200, 432, 28, true); }   /* a machine has its own */
            knob (RELEASE, synth ? 90 : 310, 432, 28, false, synth ? "How it fades when PLAYS is on GATE" : String());
            const char* fl[] = { "OFF", "LP", "HP", "BP" };
            for (int i = 0; i < 4; ++i) ctls.push_back ({ Filter, { (synth ? 200.0f : 430.0f) + (float) i * 72, 420, 66, 26 }, i, 0, fl[i], false, "Filter type" });
            const float fx = synth ? 560.0f : 790.0f;
            knob (CUTOFF, fx, 432, 28, false); knob (RESO, fx + 110, 432, 28, true);
            if (! isAnalog (m)) knob (DRIVE, fx + 220, 432, 28, false);        /* the analog ones have a better one up there */
        }
        /* the lane's 16 steps: a click sets one, held down the knobs lock their value on it */
        for (int i = 0; i < 16; ++i) ctls.push_back ({ Step, { 36.0f + (float) i * 71.4f + (float) (i / 4) * 0.0f, 530, 63, 74 }, i, 0, String (i + 1), false, "Click: step on or off. Hold it and turn a knob: that value only on this step" });
        /* LFO | VELOCITY */
        if (err)
        {
            const int lf[] = { ELFOFREQ, ELFOWAVE, ELFOSYNC, ELFORETRIG, ELFOOFF, ELFOAMT, ELFODEST };
            for (int i = 0; i < 7; ++i) knob (lf[i], 1260.0f + (float) (i % 4) * 92, i < 4 ? 418.0f : 488.0f, 18, i % 2 == 1);
            knob (EVELAMT, 1260, 558, 18, true); knob (EVELDEST, 1352, 558, 18, false);
        }
    }

    void click (const Ctl& c, Point<float>, const MouseEvent& e)
    {
        auto* k = kit();
        switch (c.kind)
        {
            case Step: break;
            case Lane: s.beatLane = c.which; s.changed(); lp.update(); placeWave(); break;
            case Play: s.previewLane (c.which); break;
            case Knob:
                if (k == nullptr) break;
                if (e.mods.isPopupMenu()) { k->setKnob (lp.note(), c.which, kit::knobDefault (c.which)); break; }
                dragStart = k->knob (lp.note(), c.which);
                break;
            case Machine: lp.setFlag ("machine", c.which); placeWave(); break;
            case Choke: lp.setFlag ("choke", c.which); break;
            case Filter: lp.setFlag ("filter", c.which); break;
            case Btn:
                switch (c.id)
                {
                    case 0: lp.loadBtn.onClick(); break;
                    case 1: lp.revBtn.onClick(); break;
                    case 2: lp.normBtn.onClick(); break;
                    case 3: lp.sliceBtn.onClick(); break;
                    case 4: lp.fitBtn.onClick(); break;
                    case 10: lp.gateBtn.onClick(); break;
                    case 11: lp.dupBtn.onClick(); break;
                    case 12: lp.ownBtn.onClick(); break;
                    case 20: shareKit(); break;
                    case 21: loadKit(); break;
                    default: break;
                }
                break;
        }
        repaint();
    }
    void shareKit()
    {
        auto* k = kit();
        if (k == nullptr) return;
        int samples = 0;
        const auto text = k->kitText (&samples);
        auto pic = createComponentSnapshot (getLocalBounds(), true, 1.0f);
        const float sc = scale(); const auto off = offset (sc);
        pic = pic.getClippedImage (Rectangle<float> (0, 0, DW, DH).transformedBy (AffineTransform::scale (sc).translated (off)).toNearestInt().getIntersection (pic.getBounds()));
        share::open ("K1T", "My kit", ".k1t", text, pic,
                     samples > 0 ? String (samples) + (samples == 1 ? " lane plays a sample" : " lanes play samples") + " - not included, only the names" : String());
    }
    void loadKit()
    {
        auto fc = std::make_shared<FileChooser> ("Load a K1T kit", File::getSpecialLocation (File::userHomeDirectory).getChildFile ("Downloads"), "*.k1t");
        SafePointer<KitView> safe (this);
        fc->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [safe, fc] (const FileChooser& f) {
            if (safe == nullptr || ! f.getResult().existsAsFile()) return;
            if (auto* k = safe->kit())
            {
                if (! k->loadKitText (f.getResult().loadFileAsString())) { safe->s.say ("That is no K1T kit file"); return; }
                safe->s.say ("K1T: " + f.getResult().getFileNameWithoutExtension() + " loaded");
                safe->s.changed();
                safe->lp.update(); safe->placeWave(); safe->repaint();
            }
        });
    }
    void placeWave()
    {
        const bool show = kit() != nullptr && machine() == kit::M_SAMPLE;
        lp.wave.setVisible (show);
        if (! show) return;
        const float sc = scale(); const auto off = offset (sc);
        lp.wave.setBounds (Rectangle<float> (520, 122, 670, 104).transformedBy (AffineTransform::scale (sc).translated (off)).toNearestInt());
    }
    void timerCallback() override
    {
        String sig = String (s.beatLane) + "/" + String (machine()) + "/" + String (kit() != nullptr ? 1 : 0);
        if (auto* k = kit()) for (int w = 0; w < kit::NKNOB; ++w) sig << (int) (k->knob (lp.note(), w) * 1000) << ",";
        if (auto* c = s.stepClip()) sig << c->getChannels().size();
        if (sig != lastSig)
        {
            const bool laneChanged = ! lastSig.startsWith (String (s.beatLane) + "/" + String (machine()));
            lastSig = sig;
            if (laneChanged) { lp.update(); placeWave(); }
            repaint();
        }
    }

    /* ---------------------------------------------------------------------- the night look (as 4AM) --- */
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
            Path p; p.addCentredArc (c.x, c.y, r + jr, r + jr, 0, a - da + MathConstants<float>::halfPi, a + da + MathConstants<float>::halfPi, true);
            if (lit) { g.setColour (on.withMultipliedAlpha (0.14f * flick)); g.strokePath (p, PathStrokeType (th + 6.0f)); }
            g.setColour (lit ? on.withMultipliedAlpha (flick) : OFF());
            g.strokePath (p, PathStrokeType (th));
        }
    }
    void renderStill (float sc)
    {
        cacheScale = sc;
        const int w = jmax (1, (int) std::ceil (DW * sc)), h = jmax (1, (int) std::ceil (DH * sc));
        cache = Image (Image::RGB, w, h, true);
        {
            Graphics g (cache);
            g.addTransform (AffineTransform::scale (sc));
            g.setGradientFill (ColourGradient (Colour (0xff06101a), 0, 0, Colour (0xff030509), 0, DH, false));
            g.fillRect (0.0f, 0.0f, DW, DH);
            Random rnd (17);
            g.setColour (Colour (0xff0a2030).withAlpha (0.6f));
            for (float x = 0; x < DW;) { const float bw = 30.0f + (float) rnd.nextInt (61), bh = 60.0f + (float) rnd.nextInt (161); g.fillRect (x, DH - bh, bw - 4, bh); x += bw; }
            int seed = 300;
            for (auto& sct : sections())
            {
                g.setColour (Colour (0xff03070b).withAlpha (0.84f));
                g.fillPath (chamferPath (sct.r, 14));
                worn (g, chamferPts (sct.r, 14), ON().withAlpha (0.55f), 1.7f, ++seed);
                g.setColour (ACC()); g.fillRect (sct.r.getX(), sct.r.getY(), 6.0f, 26.0f);
                txt (g, sct.name, sct.r.getX() + 16, sct.r.getY() + 20, 15.0f, LEG(), 1, Justification::left, 1.5f);
            }
            {
                GlyphArrangement ga; ga.addLineOfText (theme::fontPt (60.0f, 1), "K1T", 26.0f, 72.0f);
                Path lp2; ga.createPath (lp2);
                ColourGradient cg (Colours::white, 0, 22, Colour (0xfff2b3d9), 0, 74, false);
                cg.addColour (0.48, Colour (0xffb8b8cc)); cg.addColour (0.52, Colour (0xff40334d));
                g.setGradientFill (cg); g.fillPath (lp2);
                g.setColour (ACC()); g.strokePath (lp2, PathStrokeType (1.5f));
            }
            txt (g, "D4WN  .  DRUMS", 150, 44, 14.0f, ACC(), 1, Justification::left, 3.0f);
            txt (g, "ANALOG // ERROR", 150, 66, 10.0f, LEG(), 0, Justification::left, 2.0f);
            txt (g, "ERROR KIT", 124, 143, 10.0f, LEG());
            txt (g, "ANALOG", 36, 211, 10.0f, LEG());
            txt (g, "D4WN", 332, 211, 10.0f, LEG());
            txt (g, "FM KIT", 36, 279, 10.0f, LEG());
            txt (g, "CHOKE GROUP", 1236, 143, 10.0f, LEG());
            txt (g, "PLAYS", 1236, 213, 10.0f, LEG());
            Random sr (41);
            for (int i = 0; i < 140; ++i)
            {
                const float x = sr.nextFloat() * DW, y = sr.nextFloat() * DH, l = 8.0f + sr.nextFloat() * 82.0f, a = sr.nextFloat() - 0.5f;
                g.setColour (Colour (0xffccf2ff).withAlpha (0.03f + 0.06f * sr.nextFloat()));
                g.drawLine (x, y, x + l * std::cos (a), y + l * std::sin (a), 0.4f + 0.6f * sr.nextFloat());
            }
            for (int i = 0; i < 3; ++i) { g.setColour (Colours::white.withAlpha (0.06f)); g.fillRect (0.0f, 100.0f + sr.nextFloat() * (DH - 160), DW, 2.0f + sr.nextFloat() * 4.0f); }
        }
        grain = nightGrain (w, h, 0.35f);   /* K1T: much less grain than 4AM - it is a working page */
    }
    void drawLive (Graphics& g)
    {
        auto* k = kit();
        int seed = 2000;
        for (int i = 0; i < (int) ctls.size(); ++i)
        {
            auto& c = ctls[(size_t) i];
            const bool hov = i == hover || i == drag;
            switch (c.kind)
            {
                case Lane:
                {
                    const bool on = c.which == s.beatLane;
                    if (on) { g.setColour (ON()); g.fillPath (chamferPath (c.hit, 8)); }
                    else worn (g, chamferPts (c.hit, 8), ON().withAlpha (hov ? 0.8f : 0.45f), 1.2f, ++seed);
                    txt (g, TrigStrip::shortName (c.label), c.hit.getX() + 10, c.hit.getY() + 26, 18.0f, on ? Colours::black : LEG(), 1, Justification::left, 1.0f);
                    txt (g, c.label.toUpperCase().substring (0, 14), c.hit.getX() + 10, c.hit.getY() + 41, 10.0f, on ? Colours::black.withAlpha (0.7f) : ON().withAlpha (0.5f));
                    break;
                }
                case Play:
                {
                    Path t; const auto r = c.hit.withSizeKeepingCentre (10, 12);
                    t.addTriangle (r.getX(), r.getY(), r.getX(), r.getBottom(), r.getRight(), r.getCentreY());
                    g.setColour (hov ? ACC() : ACC().withAlpha (0.55f)); g.fillPath (t);
                    break;
                }
                case Step:
                {
                    auto* sc = s.stepClip();
                    const bool on = sc != nullptr && s.beatLane < sc->getChannels().size() && sc->getPattern (0).getNote (s.beatLane, c.which);
                    const bool held = c.which == heldStep, locked = demoLocks.contains (c.which), four = c.which % 4 == 0;
                    const auto pad = c.hit.withTrimmedBottom (18);
                    if (on)
                    {
                        const Colour cc = held ? LOCK() : ON();
                        g.setColour (cc.withAlpha (0.10f)); g.fillPath (chamferPath (pad.expanded (4), 10));
                        ColourGradient cg (cc.withMultipliedBrightness (1.0f), pad.getCentreX(), pad.getCentreY(), cc.withMultipliedBrightness (0.55f), pad.getX(), pad.getY(), true);
                        g.setGradientFill (cg); g.fillPath (chamferPath (pad, 8));
                    }
                    else { g.setColour (ON().withAlpha (four ? 0.10f : 0.04f)); g.fillPath (chamferPath (pad, 8)); worn (g, chamferPts (pad, 8), (held ? LOCK() : ON()).withAlpha (hov || held ? 0.9f : four ? 0.6f : 0.32f), 1.2f, ++seed); }
                    if (locked) { g.setColour (on ? Colours::black.withAlpha (0.75f) : LOCK()); g.fillEllipse (Rectangle<float> (9, 9).withCentre ({ pad.getRight() - 12, pad.getY() + 12 })); }
                    txt (g, c.label, pad.getCentreX(), c.hit.getBottom() - 2, 11.0f, held ? LOCK() : LEG().withMultipliedAlpha (four ? 1.0f : 0.6f), four ? 1 : 0, Justification::horizontallyCentred);
                    break;
                }
                case Machine: case Choke: case Filter:
                {
                    const bool on = k != nullptr && (int) lp.flag (c.kind == Machine ? "machine" : c.kind == Choke ? "choke" : "filter", 0) == c.which;
                    if (on) { g.setColour (ON()); g.fillPath (chamferPath (c.hit, 6)); }
                    else worn (g, chamferPts (c.hit, 6), ON().withAlpha (hov ? 0.75f : 0.38f), 1.1f, ++seed);
                    txt (g, c.label, c.hit.getCentreX(), c.hit.getCentreY() + 4.5f, c.hit.getWidth() < 62 ? 10.0f : 11.5f, on ? Colours::black : LEG(), 0, Justification::horizontallyCentred);
                    break;
                }
                case Btn:
                {
                    const bool on = c.id == 10 ? (bool) lp.flag ("gate", false) : c.id == 1 ? (bool) lp.flag ("reverse", false) : c.id == 4 ? (double) lp.flag ("fitBpm", 0.0) > 1 : false;
                    if (on) { g.setColour (ACC().withAlpha (0.25f)); g.fillPath (chamferPath (c.hit, 6)); }
                    worn (g, chamferPts (c.hit, 6), (on ? ACC() : ON()).withAlpha (hov ? 0.9f : 0.5f), 1.1f, ++seed);
                    String t = c.label;
                    if (c.id == 10) t = (bool) lp.flag ("gate", false) ? "GATE" : "ONE SHOT";
                    if (c.id == 4 && (double) lp.flag ("fitBpm", 0.0) > 1) t = "FIT " + String ((double) lp.flag ("fitBpm", 0.0), 1);
                    txt (g, t, c.hit.getCentreX(), c.hit.getCentreY() + 4.5f, 11.0f, on ? ACC() : LEG(), 0, Justification::horizontallyCentred);
                    break;
                }
                case Knob:
                {
                    if (k == nullptr) break;
                    const auto ctr = c.hit.getCentre();
                    const bool lk = heldStep >= 0 && lockShow.count (c.which) > 0;
                    const float v = lk ? lockShow[c.which] : k->knob (lp.note(), c.which);
                    const Colour col = lk ? LOCK() : c.acc ? ACC() : ON();
                    if (c.r >= 40)
                    {
                        /* the four big ones: a turned cap in the ring, the value in it */
                        ColourGradient cap (Colour (0xff1a2530), ctr.x - c.r * 0.4f, ctr.y - c.r * 0.5f, Colour (0xff05090d), ctr.x + c.r * 0.5f, ctr.y + c.r * 0.6f, true);
                        g.setGradientFill (cap); g.fillEllipse (Rectangle<float> (c.r * 1.46f, c.r * 1.46f).withCentre (ctr));
                        g.setColour (Colours::white.withAlpha (0.09f)); g.drawEllipse (Rectangle<float> (c.r * 1.46f, c.r * 1.46f).withCentre (ctr), 1.2f);
                        const float a = MathConstants<float>::pi * (0.75f + 1.5f * v);
                        g.setColour (col.withAlpha (0.25f)); g.drawLine (Line<float> (ctr.getPointOnCircumference (c.r * 0.58f, a + MathConstants<float>::halfPi), ctr.getPointOnCircumference (c.r * 0.69f, a + MathConstants<float>::halfPi)), 8.0f);
                        g.setColour (col); g.drawLine (Line<float> (ctr.getPointOnCircumference (c.r * 0.58f, a + MathConstants<float>::halfPi), ctr.getPointOnCircumference (c.r * 0.69f, a + MathConstants<float>::halfPi)), 3.5f);
                        const auto rd = lp.readFor (c.which, v);
                        txt (g, rd, ctr.x, ctr.y + 5, rd.length() > 5 ? 11.0f : 14.0f, lk ? LOCK() : LEG(), 1, Justification::horizontallyCentred);
                        ring (g, ctr, c.r, v, col, 28, 7.0f, ++seed);
                        txt (g, c.label, ctr.x, ctr.y + c.r + 28.0f, 17.0f, lk ? LOCK() : hov ? col : LEG(), 1, Justification::horizontallyCentred, 1.2f);
                        break;
                    }
                    ring (g, ctr, c.r, v, col, c.r >= 26 ? 20 : (c.r >= 18 ? 16 : 12), c.r >= 26 ? 6.0f : 4.5f, ++seed);
                    const float pt = c.r >= 26 ? 12.0f : 10.0f, base = ctr.y + c.r + (c.r >= 26 ? 22.0f : 18.0f);
                    txt (g, hov ? lp.readFor (c.which, v) : c.label, ctr.x, base, pt, hov ? col : LEG(), 0, Justification::horizontallyCentred);
                    break;
                }
            }
        }
        if (k == nullptr)
        {
            txt (g, "The BEAT plays another drum machine: its own panel opens from its device card.", 520, 220, 14.0f, LEG());
            return;
        }
        if (! kit::isError (machine()))
        {
            txt (g, "FILTER", machine() != kit::M_SAMPLE ? 200.0f : 430.0f, 411, 10.0f, LEG());
            txt (g, "LFO and velocity targets: on the ERROR KIT voices", 1222, 480, 11.0f, ON().withAlpha (0.4f));
        }
    }
};
