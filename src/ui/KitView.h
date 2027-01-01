/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* The K1T's big panel in the lower zone, in 4AM's night look (worn neon, flickering segments, bloom):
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
                safe->lp.update(); safe->placeWave(); safe->redraw();
            });
        };
        lp.onSlice = [this] (const File& f) { SliceDialog::open (s, f); };
        addChildComponent (run);
        addChildComponent (lp.wave);   /* the sample's wave lives here (start/end drag works as before) */
        lp.update();
        startTimerHz (20);
    }

    void redraw() { dirty = true; repaint(); }
    void resized() override { cache = {}; dirty = true; placeWave(); placeRun(); }
    void paint (Graphics& g) override
    {
        const float sc = scale(), dens = nightDensity (g), px = sc * dens;
        const auto off = offset (sc);
        if (! dirty && shot.isValid() && shotScale == px) { nightDraw (g, shot, off, dens); return; }   /* only the running light moved */
        if (cache.isNull() || cacheScale != px) renderStill (px);
        auto frame = cache.createCopy();
        {
            Graphics fg (frame);
            fg.addTransform (AffineTransform::scale (px));
            build();
            drawLive (fg);
        }
        nightBloom (frame, dens);
        shot = frame; shotScale = px; dirty = false;
        nightDraw (g, frame, off, dens);
    }
    void mouseDown (const MouseEvent& e) override
    {
        const auto d = toDesign (e.position);
        build();
        drag = -1;
        for (int i = (int) ctls.size(); --i >= 0;)
            if (ctls[(size_t) i].kind == Step && ctls[(size_t) i].hit.contains (d)) { stepDown (ctls[(size_t) i].which, e.mods.isPopupMenu()); return; }
            else if (ctls[(size_t) i].hit.contains (d)) { click (ctls[(size_t) i], d, e); if (ctls[(size_t) i].kind == Knob) drag = i; return; }
    }
    void mouseDrag (const MouseEvent& e) override
    {
        if (paintTo >= 0)                       /* sweep over the steps */
        {
            const auto d = toDesign (e.position);
            for (auto& c : ctls) if (c.kind == Step && c.hit.contains (d)) setStep (c.which, paintTo == 1);
            return;
        }
        if (mdrag >= 0 && kit() != nullptr)
        {
            float v = jlimit (0.0f, 1.0f, dragStart - (float) e.getDistanceFromDragStartY() / (e.mods.isShiftDown() ? 900.0f : 220.0f));
            kit()->master[mdrag]->setParameter (v, sendNotification); redraw(); return;
        }
        if (drag < 0 || drag >= (int) ctls.size() || kit() == nullptr) return;
        auto& c = ctls[(size_t) drag];
        turn (c.which, jlimit (0.0f, 1.0f, dragStart - (float) e.getDistanceFromDragStartY() / (e.mods.isShiftDown() ? 900.0f : 220.0f)));
        lp.wave.repaint();
        redraw();
    }
    void mouseUp (const MouseEvent&) override { if (mdrag >= 0 && kit() != nullptr) kit()->master[mdrag]->parameterChangeGestureEnd(); drag = mdrag = -1; paintTo = -1; }
    void mouseDoubleClick (const MouseEvent& e) override
    {
        const auto d = toDesign (e.position);
        for (auto& c : ctls) if (c.kind == Knob && c.hit.contains (d) && kit() != nullptr) { resetKnob (c.which); return; }
        for (auto& c : ctls) if (c.kind == MKnob && c.hit.contains (d) && kit() != nullptr && ! e.mods.isPopupMenu()) { kit()->master[c.which]->setParameter (kit::masterDefault (c.which), sendNotification); redraw(); return; }
    }
    void mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w) override
    {
        const auto d = toDesign (e.position);
        for (auto& c : ctls)
            if (c.kind == Knob && c.hit.contains (d) && kit() != nullptr)
            {
                turn (c.which, jlimit (0.0f, 1.0f, valueOf (c.which) + w.deltaY * 0.06f));
                redraw();
                return;
            }
            else if (c.kind == MKnob && c.hit.contains (d) && kit() != nullptr)
            {
                auto& a = *kit()->master[c.which];
                a.setParameter (jlimit (0.0f, 1.0f, a.getCurrentValue() + w.deltaY * 0.06f), sendNotification);
                redraw();
                return;
            }
    }
    void mouseMove (const MouseEvent& e) override
    {
        const auto d = toDesign (e.position);
        int h = -1;
        for (int i = 0; i < (int) ctls.size(); ++i) if (ctls[(size_t) i].hit.contains (d)) h = i;
        if (h != hover) { hover = h; setTooltip (h >= 0 ? ctls[(size_t) h].tip : String()); redraw(); }
    }
    void mouseExit (const MouseEvent&) override { hover = -1; redraw(); }

private:
    friend class VoiceView; friend class NoteFxView; friend class BodyFxView; friend class ExternalView;   /* STIMMBRUCH's panel is drawn with the same pens */
    enum Kind { Knob, Lane, Play, Machine, Choke, Filter, Btn, Step, Page, Tab, MKnob };
    struct Ctl { Kind kind; Rectangle<float> hit; int which = 0; float r = 0; String label; bool acc = false; String tip; int id = 0; };
    Session& s;
    LanePanel lp;
    std::vector<Ctl> ctls;
    Image cache; float cacheScale = 0, shotScale = 0;
    int heldStep = -1;                 /* the step whose own knobs are shown and turned (right-click), -1: the lane's */
    int page = 0;                      /* a bar of steps at a time */
    int paintTo = -1;                  /* sweeping over steps: 1 sets, 0 clears */
    bool lfoTab = true;                /* bottom right, for an ERROR KIT voice: its LFO or MASTER. The other machines have no LFO: MASTER */
    bool masterShown() const { return ! lfoTab || ! kit::isError (machine()); }
    float takesShown = 0;
    std::map<int, float> lockShow; Array<int> lockedSteps;
    Image shot; bool dirty = true;
    int drag = -1, hover = -1, mdrag = -1;
    float dragStart = 0;
    String lastSig; int laneShown = 0;

    static constexpr float DW = 1600, DH = 640;
    float scale() const { return jmax (0.2f, jmin ((float) getWidth() / DW, (float) getHeight() / DH)); }
    Point<float> offset (float sc) const { return { std::round (((float) getWidth() - DW * sc) * 0.5f), std::round (((float) getHeight() - DH * sc) * 0.5f) }; }
    Point<float> toDesign (Point<float> q) const { const float sc = scale(); return (q - offset (sc)) / sc; }
    KitPlugin* kit() const { return s.kit(); }
    int machine() const { return lp.machine(); }

    static Colour ON()  { return theme::lamp (Colour (0xff19f2ff)); }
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
            { { 20, 352, 1170, 268 }, "SHAPE" }, { { 1200, 352, 380, 268 }, "" } };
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
        ctls.push_back ({ Btn, { 1448, 36, 62, 26 }, 0, 0, "KITS", false, "Ready-made kits: ANALOG, ERROR KIT, FM KIT", 22 });
        ctls.push_back ({ Btn, { 1518, 36, 62, 26 }, 0, 0, "LOAD", false, "Load a K1T kit file", 21 });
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
        /* the lane's steps, a bar of them: a click sets one, held down the knobs lock their value on it */
        if (const int total = numSteps(); total > 0)
        {
            const int pp = s.barSteps(); const float w = stepPitch();
            page = jlimit (0, (total - 1) / pp, page);
            for (int i = 0; i < pp && page * pp + i < total; ++i)
                ctls.push_back ({ Step, { 36.0f + (float) i * w, 530, w - 8.4f, 74 }, page * pp + i, 0, String (page * pp + i + 1), false,
                                  "Click: step on or off (sweep for more). Right-click: its own sound - every knob you turn then counts for this step only" });
            if (total > pp)
                for (int p = 0; p <= (total - 1) / pp; ++p)
                    ctls.push_back ({ Page, { 1172.0f - 38.0f * (float) ((total - 1) / pp + 1 - p), 360, 32, 20 }, p, 0, String (p + 1), false, "Steps " + String (p * pp + 1) + " - " + String (jmin (total, p * pp + pp)) });
        }
        /* MASTER | LFO, VELOCITY */
        ctls.push_back ({ Tab, { 1212, 357, 92, 24 }, 0, 0, "MASTER", false, "All lanes together through a filter and a compressor. Part of the kit: saved and shared with it" });
        ctls.push_back ({ Tab, { 1312, 357, 128, 24 }, 1, 0, "LFO | VELOCITY", false, err ? "This lane's LFO and what velocity does" : "LFO and velocity targets: on the ERROR KIT voices" });
        if (masterShown())
        {
            auto mk = [this] (int i, const char* n, float cx, float cy, float r, bool acc, const char* tip) { ctls.push_back ({ MKnob, { cx - r - 8, cy - r - 8, r * 2 + 16, r * 2 + 16 }, i, r, n, acc, String (tip) + "  |  right-click: learn it on your controller  |  double-click: back" }); };
            ctls.push_back ({ Btn, { 1508, 358, 58, 22 }, 0, 0, "", false, "MASTER on or off: hear the kit with and without it", 30 });
            mk (MA_FILTER, "FILTER", 1276, 452, 40, false, "FILTER: the middle is off. Left: the highs go. Right: the lows go");
            mk (MA_COMP, "COMP", 1420, 452, 40, true, "COMP: holds the whole kit together. 0 is off, the further the denser");
            mk (MA_RESO, "RESO", 1276, 568, 20, false, "RESO: how much the filter whistles at its edge");
            mk (MA_PUNCH, "PUNCH", 1384, 568, 20, true, "PUNCH: how much of each hit gets through before the compressor grabs. 0: flat and dense, up: it snaps");
            mk (MA_MIX, "MIX", 1456, 568, 20, true, "MIX: the kit without COMP beside it (parallel compression)");
        }
        else if (err)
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
            case Page: page = c.which; heldStep = -1; readLocks(); break;
            case Lane: s.beatLane = c.which; heldStep = -1; readLocks(); s.changed(); lp.update(); placeWave(); break;
            case Play: s.previewLane (c.which); break;
            case Knob:
                if (k == nullptr) break;
                if (e.mods.isPopupMenu()) { resetKnob (c.which); break; }
                dragStart = valueOf (c.which);
                break;
            case Tab: if (kit::isError (machine())) { lfoTab = c.which == 1; redraw(); } break;
            case MKnob:
                if (k == nullptr) break;
                if (e.mods.isPopupMenu()) { s.startKnobLearn (k, k->master[c.which].get()); break; }
                mdrag = c.which; dragStart = k->master[c.which]->getCurrentValue(); k->master[c.which]->parameterChangeGestureBegin();
                break;
            case Machine: setMachine (c.which); placeWave(); break;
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
                    case 30: if (k != nullptr) k->setMasterOn (! k->masterOn()); break;
                    case 21: loadKit(); break;
                    case 22: kitMenu(); break;
                    default: break;
                }
                break;
        }
        redraw();
    }
    /* ------------------------------------------------------------------------- the steps and their locks --- */
    int numSteps() const { auto* sc = s.stepClip(); return sc != nullptr ? sc->getPattern (0).getNumNotes() : 0; }
    void setStep (int st, bool on)
    {
        auto* sc = s.stepClip();
        if (sc == nullptr || s.beatLane >= sc->getChannels().size()) return;
        auto p = sc->getPattern (0);
        if (p.getNote (s.beatLane, st) == on) return;
        p.setNote (s.beatLane, st, on);
        s.changed();
        redraw();
    }
    void stepDown (int st, bool own)
    {
        auto* sc = s.stepClip();
        if (sc == nullptr || s.beatLane >= sc->getChannels().size()) return;
        if (own) { heldStep = heldStep == st ? -1 : st; readLocks(); redraw(); return; }
        paintTo = sc->getPattern (0).getNote (s.beatLane, st) ? 0 : 1;
        setStep (st, paintTo == 1);
    }
    void readLocks()
    {
        lockShow = heldStep >= 0 ? s.kitLocks (s.beatLane, heldStep) : std::map<int, float>();
        lockedSteps = s.kitLockSteps (s.beatLane);
    }
    static bool lockable (int which) { return which != kit::SWING; }
    float valueOf (int which) const
    {
        if (heldStep >= 0) if (auto it = lockShow.find (which); it != lockShow.end()) return it->second;
        return kit() != nullptr ? kit()->knob (lp.note(), which) : 0.0f;
    }
    void turn (int which, float v)
    {
        if (kit() == nullptr) return;
        if (heldStep < 0 || ! lockable (which)) { kit()->setKnob (lp.note(), which, v); return; }
        setStep (heldStep, true);                   /* a step with its own sound plays */
        s.setKitLock (s.beatLane, heldStep, which, v);
        readLocks();
    }
    void resetKnob (int which)
    {
        if (kit() == nullptr) return;
        if (heldStep >= 0 && lockable (which)) { s.setKitLock (s.beatLane, heldStep, which, -1.0f); readLocks(); }
        else kit()->setKnob (lp.note(), which, kit::knobDefault (which));
        redraw();
    }
    /* an analog voice starts from its own good settings, not from what the last machine's knobs happened to be */
    void setMachine (int m)
    {
        const int was = machine();
        lp.setFlag ("machine", m);
        if (! kit::isAnalog (m) || m == was || kit() == nullptr) return;
        static const float v[4][6] = { { .42f, .42f, .45f, .30f, .45f, .50f }, { .42f, .40f, .45f, .25f, .40f, .45f }, { .42f, .28f, .45f, .15f, .40f, .35f }, { .55f, .40f, .35f, .20f, .50f, .40f } };
        for (int j = 0; j < 6; ++j) kit()->setKnob (lp.note(), kit::MPITCH + j, v[m - kit::M_AKICK][j]);
        if (was != kit::M_SAMPLE) kit()->setKnob (lp.note(), kit::DRIVE, kit::knobDefault (kit::DRIVE));
    }
    void kitMenu()
    {
        PopupMenu m, er, fm;
        SafePointer<KitView> safe (this);
        auto use = [safe] (std::function<void (KitPlugin&)> f, String name) {
            return [safe, f, name] { if (safe == nullptr || safe->kit() == nullptr) return; f (*safe->kit()); safe->s.say (name + " - every lane is a starting point, turn the knobs"); safe->s.changed(); safe->lp.update(); safe->placeWave(); safe->redraw(); };
        };
        m.addItem ("ANALOG KIT", use ([] (KitPlugin& k) { Session::applyAnalogKit (k); }, "ANALOG KIT"));
        for (int i = 0; i < Session::numErrorKits(); ++i) er.addItem (Session::errorKitName (i), use ([i] (KitPlugin& k) { Session::applyErrorKit (k, i); }, Session::errorKitName (i)));
        for (int i = 0; i < 5; ++i) fm.addItem (String ("FM ") + Session::kitStyleName (i), use ([i] (KitPlugin& k) { Session::applyKitStyle (k, i); }, String ("FM ") + Session::kitStyleName (i)));
        m.addSubMenu ("ERROR KIT", er);
        m.addSubMenu ("FM KIT", fm);
        m.showMenuAsync (PopupMenu::Options().withMousePosition());
    }
public:
    /* tests: what a hand does */
    void testStep (int st, bool rightClick) { stepDown (st, rightClick); paintTo = -1; }
    void testTurn (int which, float v) { turn (which, v); redraw(); }
    void testFree (int which) { resetKnob (which); }
    void testMachine (int m) { setMachine (m); }
    float testValue (int which) const { return valueOf (which); }
    /* MASTER: a hand drags, double-clicks, switches. "": all good */
    String testMaster()
    {
        auto* k = kit(); if (k == nullptr) return "no kit";
        const float sc = scale(); const auto off = offset (sc); const auto src = Desktop::getInstance().getMainMouseSource();
        auto at = [&] (Kind kd, int w, int id) { build(); for (auto& c : ctls) if (c.kind == kd && c.which == w && (kd != Btn || c.id == id)) return c.hit.getCentre() * sc + off; return Point<float>(); };
        auto ev = [&] (Point<float> p, Point<float> down) { return MouseEvent (src, p, ModifierKeys (ModifierKeys::leftButtonModifier), 0, 0, 0, 0, 0, this, this, Time(), down, Time(), 1, p != down); };
        auto pull = [&] (Kind kd, int w, int id, float dy) { const auto p = at (kd, w, id); mouseDown (ev (p, p)); if (dy != 0) mouseDrag (ev (p.translated (0, dy), p)); mouseUp (ev (p.translated (0, dy), p)); };
        auto val = [&] (int i) { return k->master[i]->getCurrentValue(); };
        const bool errLane = kit::isError (machine());
        if (errLane) { if (masterShown()) pull (Tab, 1, 0, 0); if (masterShown()) return "the LFO tab does not open"; pull (Tab, 0, 0, 0); }
        if (! masterShown()) return "MASTER does not open";
        for (size_t i = 0; i < ctls.size(); ++i) for (size_t j = i + 1; j < ctls.size(); ++j) if ((ctls[i].kind == MKnob || ctls[i].id == 30) && ctls[i].hit.intersects (ctls[j].hit)) return ctls[i].label + " lies on " + ctls[j].label;
        pull (MKnob, kit::MA_COMP, 0, -110); if (std::abs (val (kit::MA_COMP) - 0.5f) > 0.02f) return "COMP does not turn: " + String (val (kit::MA_COMP));
        pull (MKnob, kit::MA_FILTER, 0, 55); if (std::abs (val (kit::MA_FILTER) - 0.25f) > 0.02f) return "FILTER does not turn: " + String (val (kit::MA_FILTER));
        { const auto p = at (MKnob, kit::MA_FILTER, 0); mouseDoubleClick (ev (p, p)); } if (val (kit::MA_FILTER) != 0.5f) return "a double-click does not switch FILTER off";
        pull (Btn, 0, 30, 0); if (k->masterOn()) return "OFF"; pull (Btn, 0, 30, 0); if (! k->masterOn()) return "ON";
        return {};
    }
private:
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
                safe->lp.update(); safe->placeWave(); safe->redraw();
            }
        });
    }
    /* the light that runs under the steps: a small thing of its own, so the whole panel is not drawn again for it */
    struct Run : Component
    {
        Run() { setInterceptsMouseClicks (false, false); }
        void paint (Graphics& g) override
        {
            const auto r = getLocalBounds().toFloat();
            g.setColour (ACC().withAlpha (0.25f)); g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
            g.setColour (ACC()); g.fillRoundedRectangle (r.reduced (r.getHeight() * 0.3f), r.getHeight() * 0.3f);
        }
    } run;
    int runStep = -1;
    float stepPitch() const { return jmin (84.0f, 71.4f * 16.0f / (float) s.barSteps()); }      /* a bar of steps fills the row, whatever the time signature */
    void placeRun()
    {
        const int pp = s.barSteps(), at = runStep >= 0 && runStep / pp == page ? runStep % pp : -1;
        run.setVisible (at >= 0);
        if (at < 0) return;
        const float sc = scale(); const auto off = offset (sc);
        run.setBounds (Rectangle<float> (36.0f + (float) at * stepPitch(), 516, stepPitch() - 8.4f, 9).transformedBy (AffineTransform::scale (sc).translated (off)).toNearestInt());
    }
    void placeWave()
    {
        const bool show = kit() != nullptr && machine() == kit::M_SAMPLE;
        lp.wave.setVisible (show);
        if (! show) return;
        const float sc = scale(); const auto off = offset (sc);
        lp.wave.setBounds (Rectangle<float> (520, 122, 670, 104).transformedBy (AffineTransform::scale (sc).translated (off)).toNearestInt());
    }
    static int lampsOf (float db) { return jlimit (0, 9, roundToInt (db * 0.6f)); }    /* nine lamps, 15 dB */
    int learning() const { if (auto* k = kit(); k != nullptr && s.learningNow() != nullptr) for (int i = 0; i < kit::NMASTER; ++i) if (k->master[i].get() == s.learningNow()) return i; return -1; }
    void timerCallback() override
    {
        int now = -1;
        if (auto* sc = s.stepClip(); sc != nullptr && s.edit->getTransport().isPlaying())
        {
            auto p = sc->getPattern (0);
            const double rel = s.beatsNow() - sc->getStartBeat().inBeats(), nl = p.getNoteLength().inBeats();
            if (rel >= 0 && nl > 0 && rel < sc->getLengthInBeats().inBeats()) now = (int) std::floor (rel / nl) % jmax (1, p.getNumNotes());
        }
        if (now != runStep) { runStep = now; placeRun(); }
        String sig = String (s.beatLane) + "/" + String (machine()) + "/" + String (kit() != nullptr ? 1 : 0);
        if (auto* k = kit()) for (int w = 0; w < kit::NKNOB; ++w) sig << (int) (k->knob (lp.note(), w) * 1000) << ",";
        if (auto* k = kit(); k != nullptr && masterShown())
        {
            for (auto& p : k->master) sig << (int) (p->getCurrentValue() * 1000) << ";";
            /* the light of COMP: falls back slowly, drawn in steps of one lamp */
            takesShown = jmax (s.edit->getTransport().isPlaying() ? k->masterTakes() : 0.0f, takesShown * 0.8f);
            sig << (k->masterOn() ? "M" : "m") << lampsOf (takesShown) << learning();
        }
        if (auto* c = s.stepClip())
        {
            sig << c->getChannels().size() << "|" << numSteps() << s.sigAt (c).text();
            if (s.beatLane < c->getChannels().size())
            {
                auto p = c->getPattern (0);
                for (int i = page * s.barSteps(); i < jmin (numSteps(), (page + 1) * s.barSteps()); ++i) sig << (p.getNote (s.beatLane, i) ? "x" : ".");
                sig << c->getChannels()[s.beatLane]->state["d4wnKnobs"].toString();
            }
        }
        if (sig != lastSig)
        {
            const bool laneChanged = ! lastSig.startsWith (String (s.beatLane) + "/" + String (machine()));
            lastSig = sig;
            if (laneChanged && laneShown != s.beatLane) heldStep = -1;
            laneShown = s.beatLane;
            readLocks();
            if (laneChanged) { lp.update(); placeWave(); }
            redraw();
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
    static void ring (Graphics& g, Point<float> c, float r, float v, Colour on, int segs, float th, int seed)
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
    /* a knob whose middle is zero: lit from there to both sides */
    static void ringFromMiddle (Graphics& g, Point<float> c, float r, float v, Colour on, int segs, float th, int seed)
    {
        Random rnd (seed);
        const float a0 = MathConstants<float>::pi * 0.75f, a1 = MathConstants<float>::pi * 2.25f, da = (a1 - a0) / (float) segs * 0.32f;
        const int mid = segs / 2, at = roundToInt (v * (float) (segs - 1));
        for (int i = 0; i < segs; ++i)
        {
            const float a = a0 + (a1 - a0) * (float) i / (float) (segs - 1) + MathConstants<float>::halfPi;
            const bool lit = i >= jmin (mid, at) && i <= jmax (mid, at);
            const float flick = 0.7f + 0.3f * rnd.nextFloat();
            Path p; p.addCentredArc (c.x, c.y, r, r, 0, a - da, a + da, true);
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
        }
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
                    const bool held = c.which == heldStep, locked = lockedSteps.contains (c.which), four = s.sigAt (sc).groupStart (c.which % s.barSteps());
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
                case Page:
                {
                    const bool on = c.which == page;
                    if (on) { g.setColour (ON()); g.fillPath (chamferPath (c.hit, 4)); }
                    else worn (g, chamferPts (c.hit, 4), ON().withAlpha (hov ? 0.8f : 0.4f), 1.0f, ++seed);
                    txt (g, c.label, c.hit.getCentreX(), c.hit.getCentreY() + 4.0f, 10.5f, on ? Colours::black : LEG(), 0, Justification::horizontallyCentred);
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
                case Tab:
                {
                    const bool here = (c.which == 0) == masterShown(), dead = c.which == 1 && ! kit::isError (machine());
                    const Colour col = dead ? LEG().withMultipliedAlpha (0.3f) : here ? LEG() : LEG().withMultipliedAlpha (hov ? 0.9f : 0.5f);
                    txt (g, c.label, c.hit.getX() + 4, c.hit.getY() + 15, c.which == 0 ? 15.0f : 12.0f, col, 1, Justification::left, 1.5f);
                    if (here) { g.setColour (ON()); g.fillRect (c.hit.getX() + 4, c.hit.getBottom() - 3, c.hit.getWidth() - 12, 2.0f); }
                    break;
                }
                case MKnob:
                {
                    if (k == nullptr) break;
                    const auto ctr = c.hit.getCentre();
                    const float v = k->master[c.which]->getCurrentValue();
                    const bool lit = k->masterOn(), learn = learning() == c.which;
                    const Colour col = (c.acc ? ACC() : ON()).withMultipliedAlpha (lit ? 1.0f : 0.3f);
                    const auto rd = KitPlugin::masterText (c.which, v);
                    if (c.r >= 40)
                    {
                        const float a = MathConstants<float>::pi * (0.75f + 1.5f * v) + MathConstants<float>::halfPi;
                        ColourGradient cap (Colour (0xff1a2530), ctr.x - c.r * 0.4f, ctr.y - c.r * 0.5f, Colour (0xff05090d), ctr.x + c.r * 0.5f, ctr.y + c.r * 0.6f, true);
                        g.setGradientFill (cap); g.fillEllipse (Rectangle<float> (c.r * 1.46f, c.r * 1.46f).withCentre (ctr));
                        g.setColour (Colours::white.withAlpha (0.09f)); g.drawEllipse (Rectangle<float> (c.r * 1.46f, c.r * 1.46f).withCentre (ctr), 1.2f);
                        const Line<float> mark (ctr.getPointOnCircumference (c.r * 0.58f, a), ctr.getPointOnCircumference (c.r * 0.69f, a));
                        g.setColour (col.withMultipliedAlpha (0.25f)); g.drawLine (mark, 8.0f); g.setColour (col); g.drawLine (mark, 3.5f);
                        txt (g, c.which == kit::MA_COMP && v <= 0.0f ? String ("OFF") : rd, ctr.x, ctr.y + 5, rd.length() > 5 ? 11.0f : 13.0f, LEG().withMultipliedAlpha (lit ? 1.0f : 0.4f), 1, Justification::horizontallyCentred);
                    }
                    if (c.which == kit::MA_FILTER) ringFromMiddle (g, ctr, c.r, v, col, 27, 6.5f, ++seed);
                    else ring (g, ctr, c.r, v, col, c.r >= 40 ? 27 : 16, c.r >= 40 ? 6.5f : 4.5f, ++seed);
                    const int kn = s.knobOf (*k->master[c.which]);
                    const String name = learn ? String ("TURN A KNOB") : hov && c.r < 40 ? rd : kn >= 0 && hov ? "KNOB " + String (kn + 1) : c.label;
                    txt (g, name, ctr.x, ctr.y + c.r + (c.r >= 40 ? 24.0f : 18.0f), learn ? 10.0f : c.r >= 40 ? 15.0f : 10.5f, learn ? ACC() : hov ? col : LEG().withMultipliedAlpha (lit ? 1.0f : 0.5f), c.r >= 40 ? 1 : 0, Justification::horizontallyCentred, c.r >= 40 && ! learn ? 1.2f : 0.0f);
                    if (c.which == kit::MA_COMP)       /* what it takes away: lamps from the top down */
                    {
                        const int lamps = lit ? lampsOf (takesShown) : 0;
                        for (int j = 0; j < 9; ++j) { g.setColour (j < lamps ? ACC().withMultipliedAlpha (j > 5 ? 1.0f : 0.8f) : ACC().withAlpha (0.10f)); g.fillRect (1514.0f, 414.0f + (float) j * 9.0f, 26.0f, 5.0f); }
                        txt (g, "-dB", 1527.0f, 410.0f, 9.0f, LEG().withMultipliedAlpha (0.6f), 0, Justification::horizontallyCentred);
                    }
                    break;
                }
                case Btn:
                {
                    const bool on = c.id == 30 ? k != nullptr && k->masterOn() : c.id == 10 ? (bool) lp.flag ("gate", false) : c.id == 1 ? (bool) lp.flag ("reverse", false) : c.id == 4 ? (double) lp.flag ("fitBpm", 0.0) > 1 : false;
                    if (on) { g.setColour (ACC().withAlpha (0.25f)); g.fillPath (chamferPath (c.hit, 6)); }
                    worn (g, chamferPts (c.hit, 6), (on ? ACC() : ON()).withAlpha (hov ? 0.9f : 0.5f), 1.1f, ++seed);
                    String t = c.label;
                    if (c.id == 10) t = (bool) lp.flag ("gate", false) ? "GATE" : "ONE SHOT";
                    if (c.id == 30) t = on ? "ON" : "OFF";
                    if (c.id == 4 && (double) lp.flag ("fitBpm", 0.0) > 1) t = "FIT " + String ((double) lp.flag ("fitBpm", 0.0), 1);
                    txt (g, t, c.hit.getCentreX(), c.hit.getCentreY() + 4.5f, 11.0f, on ? ACC() : LEG(), 0, Justification::horizontallyCentred);
                    break;
                }
                case Knob:
                {
                    if (k == nullptr) break;
                    const auto ctr = c.hit.getCentre();
                    const bool lk = heldStep >= 0 && lockShow.count (c.which) > 0;
                    const float v = valueOf (c.which);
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
        if (heldStep >= 0)
            txt (g, "STEP " + String (heldStep + 1) + ": THE KNOBS ARE ITS OWN  -  DOUBLE-CLICK A KNOB TO FREE IT, RIGHT-CLICK THE STEP WHEN DONE", 1190.0f, 112.0f, 10.0f, LOCK(), 0, Justification::right);
        if (! kit::isError (machine()))
        {
            txt (g, "FILTER", machine() != kit::M_SAMPLE ? 200.0f : 430.0f, 411, 10.0f, LEG());
        }
    }
};
