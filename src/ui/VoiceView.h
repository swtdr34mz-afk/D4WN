/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* STIMMBRUCH's panel in the lower zone, 1600 x 640 like 4AM and K1T, drawn with the same pens. The middle is a window
 * onto the voice: what you sing (thin, red) and what comes out (bright), the harmony voices beside it, on the notes of
 * the key. The panel itself is drawn when something changes; only the window moves. */
#pragma once
#include "KitView.h"
#include "../VoiceTunePlugin.h"

class VoiceView : public Component, private Timer, public SettableTooltipClient
{
public:
    explicit VoiceView (VoiceTunePlugin& plug) : p (&plug), keep (&plug), scope (*this)
    {
        build();
        addAndMakeVisible (scope);
        startTimerHz (30);
    }
    void resized() override { cache = {}; dirty = true; const float sc = scale(); scope.setBounds (Rectangle<float> (SX, SY, SW, SH).transformedBy (AffineTransform::scale (sc).translated (offset (sc))).toNearestInt()); }
    void paint (Graphics& g) override
    {
        const float sc = scale(), dens = nightDensity (g), px = sc * dens;
        const auto off = offset (sc);
        g.fillAll (Colour (0xff030509));
        if (cache.isNull() || cacheScale != px) renderStill (px);
        if (dirty || shot.isNull())
        {
            shot = cache.createCopy();
            { Graphics fg (shot); fg.addTransform (AffineTransform::scale (px)); drawLive (fg); }
            nightBloom (shot, dens);
            dirty = false;
        }
        nightDraw (g, shot, off, dens);
    }

    void mouseDown (const MouseEvent& e) override
    {
        drag = -1;
        const int i = at (toDesign (e.position));
        if (i < 0) return;
        auto& c = ctls[(size_t) i];
        if (c.kind == Knob) { drag = i; dragStart = norm (c.which); p->par[c.which]->parameterChangeGestureBegin(); return; }
        click (c, e.mods.isPopupMenu());
    }
    void mouseDrag (const MouseEvent& e) override
    {
        if (drag < 0) return;
        setNorm (ctls[(size_t) drag].which, dragStart - (float) e.getDistanceFromDragStartY() / (e.mods.isShiftDown() ? 900.0f : 220.0f));
    }
    void mouseUp (const MouseEvent&) override { if (drag >= 0) p->par[ctls[(size_t) drag].which]->parameterChangeGestureEnd(); drag = -1; redraw(); }
    void mouseDoubleClick (const MouseEvent& e) override
    {
        const int i = at (toDesign (e.position));
        if (i >= 0 && ctls[(size_t) i].kind == Knob) { const int w = ctls[(size_t) i].which; p->par[w]->setParameter (VoiceTunePlugin::defaultOf (w), sendNotification); redraw(); }
    }
    void mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w) override
    {
        const int i = at (toDesign (e.position));
        if (i < 0) return;
        auto& c = ctls[(size_t) i];
        if (c.kind == Knob) { setNorm (c.which, norm (c.which) + w.deltaY * 0.08f); return; }
        if (c.kind == Voice && w.deltaY != 0)
        {
            int k = 0;
            for (int q = 0; q < numChoices; ++q) if (choices()[q].steps == p->getStep (c.which)) k = q;
            p->setStep (c.which, choices()[jlimit (0, numChoices - 1, k + (w.deltaY > 0 ? -1 : 1))].steps);
            redraw();
        }
    }
    void mouseMove (const MouseEvent& e) override
    {
        const int h = at (toDesign (e.position));
        if (h != hover) { hover = h; setTooltip (h >= 0 ? ctls[(size_t) h].tip : String()); redraw(); }
    }
    void mouseExit (const MouseEvent&) override { if (hover >= 0) { hover = -1; redraw(); } }

    /* for the self-test: click a control by its label */
    bool testClick (const String& label) { for (auto& c : ctls) if (c.kind != Knob && c.label == label) { click (c, false); return true; } return false; }

private:
    enum Kind { Knob, Key, Hears, Scale, More, Mode, Voice, Chords, Choir, Style };
    struct Ctl { Kind kind; Rectangle<float> hit; int which = 0; float r = 0; String label; bool acc = false; String tip; };
    struct Choice { int steps; const char* name; const char* small; };
    static constexpr int numChoices = 13;
    static const Choice* choices()
    {
        static const Choice c[numChoices] = { { 7, "+OCT", "octave up" }, { 5, "+6TH", "sixth up" }, { 4, "+5TH", "fifth up" }, { 3, "+4TH", "fourth up" }, { 2, "+3RD", "third up" },
            { 0, "DOUBLE", "the same note" }, { voice::OFF, "OFF", "silent" }, { -2, "-3RD", "third down" }, { -3, "-4TH", "fourth down" }, { -4, "-5TH", "fifth down" },
            { -5, "-6TH", "sixth down" }, { -7, "-OCT", "octave down" }, { -14, "-2 OCT", "two octaves down" } };
        return c;
    }
    static const Choice& choiceOf (int steps) { for (int i = 0; i < numChoices; ++i) if (choices()[i].steps == steps) return choices()[i]; return choices()[6]; }

    VoiceTunePlugin* p;
    te::Plugin::Ptr keep;
    std::vector<Ctl> ctls;
    Image cache, shot; float cacheScale = 0; bool dirty = true;
    int drag = -1, hover = -1; float dragStart = 0;
    String sig;

    static constexpr float DW = 1600, DH = 640, SX = 44, SY = 128, SW = 960, SH = 318;
    float scale() const { return jmax (0.2f, jmin ((float) getWidth() / DW, (float) getHeight() / DH)); }
    Point<float> offset (float sc) const { return { std::round (((float) getWidth() - DW * sc) * 0.5f), std::round (((float) getHeight() - DH * sc) * 0.5f) }; }
    Point<float> toDesign (Point<float> q) const { const float sc = scale(); return (q - offset (sc)) / sc; }
    int at (Point<float> d) const { for (int i = (int) ctls.size(); --i >= 0;) if (ctls[(size_t) i].hit.contains (d)) return i; return -1; }
    void redraw() { dirty = true; repaint(); }
    float norm (int w) const { return p->par[w]->getCurrentNormalisedValue(); }
    void setNorm (int w, float v) { p->par[w]->setNormalisedParameter (jlimit (0.0f, 1.0f, v), sendNotification); redraw(); }

    static Colour ON()  { return KitView::ON(); }
    static Colour ACC() { return KitView::ACC(); }
    static Colour LEG() { return KitView::LEG(); }
    static void txt (Graphics& g, const String& t, float x, float base, float pt, Colour c, int style = 0, Justification j = Justification::left, float spacing = 0.0f)
    {
        auto f = theme::fontPt (pt, style);
        if (spacing > 0) f.setExtraKerningFactor (spacing / jmax (1.0f, f.getHeight()));
        GlyphArrangement ga; ga.addLineOfText (f, t, 0, 0);
        const float w = ga.getBoundingBox (0, -1, true).getRight();
        g.setColour (c);
        ga.draw (g, AffineTransform::translation (j.testFlags (Justification::horizontallyCentred) ? x - w * 0.5f : j.testFlags (Justification::right) ? x - w : x, base));
    }
    struct Sec { Rectangle<float> r; const char* name; };
    static const std::vector<Sec>& sections()
    {
        static const std::vector<Sec> s { { { 24, 94, 1000, 372 }, "VOICE" }, { { 24, 482, 1000, 136 }, "KEY" }, { { 1044, 94, 532, 222 }, "TUNE" }, { { 1044, 332, 532, 286 }, "HARMONY" } };
        return s;
    }

    void build()
    {
        auto add = [this] (Kind k, Rectangle<float> r, int which, const String& label, const String& tip) { Ctl c; c.kind = k; c.hit = r; c.which = which; c.label = label; c.tip = tip; ctls.push_back (c); };
        auto knob = [this] (int which, float x, float y, float r, bool acc, const String& label, const String& tip) { Ctl c; c.kind = Knob; c.hit = Rectangle<float> (r * 2.5f, r * 2.5f).withCentre ({ x, y }); c.which = which; c.r = r; c.label = label; c.acc = acc; c.tip = tip; ctls.push_back (c); };
        static const char* styles[5] = { "NATURAL", "POP", "HARD", "DUET", "CHOIR" };
        static const char* stTips[5] = { "Only helps: slow, vibrato stays", "In tune and still a person", "Straight onto the note, at once", "You and a second voice, a third above", "Four voices around you" };
        for (int i = 0; i < 5; ++i) add (Style, { 1044.0f + (float) i * 107.0f, 34, 99, 34 }, i, styles[i], stTips[i]);
        /* the key */
        add (Key, { 44, 518, 92, 36 }, -1, "AUTO", "The key of your song: from the chord lane and the notes. If the song has none, from the voice itself");
        static const char* kn[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        for (int i = 0; i < 12; ++i) add (Key, { 148.0f + (float) i * 71.4f, 518, 63, 36 }, i, kn[i], "The key's first note");
        add (Hears, { 44, 564, 92, 36 }, 0, "HEARS", "Whose key AUTO takes: the whole song, or one track of it - a synth, or a guide track (it may be muted)");
        static const char* sn[3] = { "MAJOR", "MINOR", "EVERY NOTE" };
        static const char* st[3] = { "Seven notes, the bright one", "Seven notes, the dark one", "All twelve: the nearest one wins" };
        for (int i = 0; i < 3; ++i) add (Scale, { 148.0f + (float) i * 142.8f, 564, 134.4f, 36 }, i, sn[i], st[i]);
        add (More, { 576.4f, 564, 134.4f, 36 }, 0, "MORE", "Twelve more scales: the modes, pentatonics, BLUES, HIJAZ, and RAST and BAYATI with their quarter tones");
        static const char* rn[2] = { "STUDIO", "LIVE" };
        static const char* rt[2] = { "Looks ahead and knows the note before you are there: the best sound. D4WN makes the delay good, and a track you hear yourself on is LIVE by itself: switch its speaker and R off, and it is STUDIO again", "Under a millisecond late, always. THROAT rests, the harmony comes a little after you" };
        for (int i = 0; i < 2; ++i) add (Mode, { 765.2f + (float) i * 119.6f, 564, 112, 36 }, i, rn[i], rt[i]);
        knob (0, 1146, 196, 58, false, "RETUNE", "How fast it goes to the note. Down: slow, slides and vibrato stay. All the way up: HARD, at once");
        knob (7, 1290, 146, 27, true, "VIBRATO", "Your own vibrato: down to none it is a robot, 100 % is as you sang it, even with HARD, 200 % twice as wide");
        knob (1, 1400, 146, 27, false, "AMOUNT", "How far it goes to the note. Less than 100 % leaves a bit of you in it");
        knob (2, 1510, 146, 27, true, "THROAT", "The size of the singer: down is a bigger body, up a smaller one. The note stays (STUDIO)");
        knob (3, 1345, 248, 27, false, "LEAD", "The level of your own voice. All the way down: only the harmony");
        knob (8, 1455, 248, 27, true, "BEND", "Circuit bending: the voice leaps to other notes of the key, stutters and hangs in time with the song, up to a broken speech chip. OFF: nothing of it");
        for (int i = 0; i < voice::numHarm; ++i) add (Voice, { 1064.0f + (float) i * 124.0f, 372, 116, 62 }, i, "VOICE " + String (i + 1), "What this voice sings, counted in the key. Click to choose, or turn the mouse wheel");
        static const char* cn[4] = { "NONE", "DUO", "TRIO", "FULL" };
        for (int i = 0; i < 4; ++i) add (Choir, { 1064.0f + (float) i * 81.0f, 448, 73, 30 }, i, cn[i], i == 0 ? "Only you" : "Sets the voices for you");
        add (Chords, { 1400, 448, 152, 30 }, 0, "FOLLOW CHORDS", "The voices take the notes of the chord that is on (from the CHORDS lane)");
        knob (4, 1146, 540, 34, false, "HARMONY", "How loud the other voices are");
        knob (5, 1310, 540, 34, true, "HUMAN", "They come in a little late and a little off, as people do");
        knob (6, 1474, 540, 34, false, "WIDTH", "Spreads the other voices left and right. You stay in the middle");
    }

    void setVoices (int a, int b, int c, int d) { const int v[4] = { a, b, c, d }; for (int i = 0; i < 4; ++i) p->setStep (i, v[i]); }
    /* the track is heard while you sing (its speaker, or R): then it is LIVE, STUDIO or not, and the panel says why */
    bool forcedLive() const { return ! p->getLive() && p->isLiveNow(); }
    uint32 whyUntil = 0;
    void setPar (int w, float v) { p->par[w]->setParameter (v, sendNotification); }
    void click (const Ctl& c, bool)
    {
        const int o = voice::OFF;
        switch (c.kind)
        {
            case Key: p->setKey (c.which); if (c.which >= 0 && p->getScale() == voice::CHROMATIC) p->setScale (voice::MAJOR); break;
            case Hears:
            {
                const auto list = p->canHear(); auto* now = p->hearsTrack();
                PopupMenu m; m.addSectionHeader ("STIMMBRUCH HEARS"); m.addItem (1, "The whole song", true, now == nullptr); m.addSeparator();
                Array<te::EditItemID> ids;
                for (auto* t : list) { ids.add (t->itemID); m.addItem (1 + ids.size(), t->getName(), true, t == now); }
                SafePointer<VoiceView> safe (this); const float sc = scale();
                m.showMenuAsync (PopupMenu::Options().withTargetScreenArea (localAreaToGlobal ((c.hit * sc + offset (sc)).toNearestInt())), [safe, ids] (int r) {
                    if (safe == nullptr || r <= 0) return;
                    te::AudioTrack* pick = nullptr; if (r > 1) for (auto* t : safe->p->canHear()) if (t->itemID == ids[r - 2]) pick = t;
                    safe->p->edit.getUndoManager().beginNewTransaction ("STIMMBRUCH hears");
                    if (safe->p->getKey() >= 0) safe->p->setKey (-1);      /* whoever picks a track wants AUTO */
                    if (safe->p->getScale() == voice::CHROMATIC) safe->p->setScale (voice::MAJOR);
                    safe->p->setHears (pick); safe->redraw(); });
                break;
            }
            case Scale: if (p->getKey() < 0 && c.which != voice::CHROMATIC) { const int k = p->usedKey(); p->setKey (k >= 0 && k < 24 ? k % 12 : 0); } p->setScale (c.which); break;
            case Mode: p->setLive (c.which == 1); if (c.which == 0 && forcedLive()) whyUntil = Time::getMillisecondCounter() + 2500; break;
            case More:
            {
                PopupMenu m;
                for (int i = 3; i < voice::numScales; ++i) m.addItem (i + 1, voice::kScales[i].name, true, p->getScale() == i);
                SafePointer<VoiceView> safe (this);
                const float sc = scale();
                m.showMenuAsync (PopupMenu::Options().withTargetScreenArea (localAreaToGlobal ((c.hit * sc + offset (sc)).toNearestInt())), [safe] (int r) {
                    if (safe == nullptr || r <= 0) return;
                    if (safe->p->getKey() < 0) { const int k = safe->p->usedKey(); safe->p->setKey (k >= 0 && k != 24 ? k % 12 : 0); }
                    safe->p->setScale (r - 1); safe->redraw(); });
                break;
            }
            case Chords: p->setChords (! p->getChords()); break;
            case Choir: if (c.which == 0) setVoices (o, o, o, o); else if (c.which == 1) setVoices (2, o, o, o); else if (c.which == 2) setVoices (2, -3, o, o); else setVoices (2, 4, -3, -7); break;
            case Style:
                setPar (1, 1.0f);
                if (c.which == 0) { setPar (0, 0.15f); setPar (7, 1.0f); setVoices (o, o, o, o); }
                if (c.which == 1) { setPar (0, 0.6f); setPar (7, 1.0f); setVoices (o, o, o, o); }
                if (c.which == 2) { setPar (0, 1.0f); setPar (7, 0.0f); setVoices (o, o, o, o); }
                if (c.which == 3) { setPar (0, 0.5f); setPar (4, 0.55f); setPar (5, 0.5f); setVoices (2, o, o, o); }
                if (c.which == 4) { setPar (0, 0.6f); setPar (4, 0.5f); setPar (5, 0.6f); setPar (6, 0.9f); setVoices (2, 4, -3, -7); }
                break;
            case Voice:
            {
                PopupMenu m;
                for (int i = 0; i < numChoices; ++i) m.addItem (i + 1, String (choices()[i].name) + "   " + choices()[i].small, true, choices()[i].steps == p->getStep (c.which));
                SafePointer<VoiceView> safe (this);
                const int w = c.which;
                const float sc = scale();
                m.showMenuAsync (PopupMenu::Options().withTargetScreenArea (localAreaToGlobal ((c.hit * sc + offset (sc)).toNearestInt())), [safe, w] (int r) { if (safe != nullptr && r > 0) { safe->p->setStep (w, choices()[r - 1].steps); safe->redraw(); } });
                break;
            }
            case Knob: break;
        }
        redraw();
    }

    void timerCallback() override
    {
        int from = 0;
        String now; now << p->usedKey (&from) << "/" << from << "/" << p->getKey() << "/" << p->getScale() << "/" << (int) p->getLive() << "/" << (int) p->isLiveNow() << "/" << (int) p->getChords() << "/" << (int) p->hasLane() << "/" << (int) p->isEnabled() << "/" << (int) (Time::getMillisecondCounter() < whyUntil);
        if (auto* t = p->hearsTrack()) now << "/" << t->getName();
        for (int i = 0; i < 4; ++i) now << "," << p->getStep (i);
        for (int i = 0; i < VoiceTunePlugin::numPar; ++i) now << "," << roundToInt (norm (i) * 500);
        if (now != sig) { sig = now; redraw(); }
        if (isShowing()) scope.tick();
    }

    void renderStill (float sc)
    {
        cacheScale = sc; dirty = true;
        const int w = jmax (1, (int) std::ceil (DW * sc)), h = jmax (1, (int) std::ceil (DH * sc));
        cache = Image (Image::RGB, w, h, true, SoftwareImageType());
        Graphics g (cache);
        g.addTransform (AffineTransform::scale (sc));
        g.setGradientFill (ColourGradient (Colour (0xff06101a), 0, 0, Colour (0xff030509), 0, DH, false));
        g.fillRect (0.0f, 0.0f, DW, DH);
        int seed = 700;
        for (auto& s : sections())
        {
            g.setColour (Colour (0xff03070b).withAlpha (0.84f)); g.fillPath (KitView::chamferPath (s.r, 14));
            KitView::worn (g, KitView::chamferPts (s.r, 14), ON().withAlpha (0.5f), 1.6f, ++seed);
            g.setColour (ACC()); g.fillRect (s.r.getX(), s.r.getY(), 6.0f, 24.0f);
            txt (g, s.name, s.r.getX() + 16, s.r.getY() + 20, 15.0f, LEG(), 1, Justification::left, 1.5f);
        }
        {
            GlyphArrangement ga; ga.addLineOfText (theme::fontPt (46.0f, 1), "STIMMBRUCH", 26.0f, 66.0f);
            Path lp; ga.createPath (lp);
            ColourGradient cg (Colours::white, 0, 28, Colour (0xfff2b3d9), 0, 68, false);
            cg.addColour (0.48, Colour (0xffb8b8cc)); cg.addColour (0.52, Colour (0xff40334d));
            g.setGradientFill (cg); g.fillPath (lp);
            g.setColour (ACC()); g.strokePath (lp, PathStrokeType (1.3f));
            const float x = lp.getBounds().getRight() + 26.0f;
            txt (g, "D4WN  .  VOICE", x, 44, 14.0f, ACC(), 1, Justification::left, 3.0f);
            txt (g, "TUNE // HARMONY", x, 64, 10.0f, LEG(), 0, Justification::left, 2.0f);
        }
    }

    void chip (Graphics& g, const Ctl& c, bool on, bool hov, int seed, const String& t, float pt = 12.0f) const
    {
        if (on) { g.setColour (ON()); g.fillPath (KitView::chamferPath (c.hit, 6)); }
        else KitView::worn (g, KitView::chamferPts (c.hit, 6), ON().withAlpha (hov ? 0.8f : 0.36f), 1.1f, seed);
        txt (g, t, c.hit.getCentreX(), c.hit.getCentreY() + pt * 0.40f, pt, on ? Colours::black : LEG(), on ? 1 : 0, Justification::horizontallyCentred);
    }
    int choirNow() const
    {
        const int o = voice::OFF; const int s[4] = { p->getStep (0), p->getStep (1), p->getStep (2), p->getStep (3) };
        auto is = [&s] (int a, int b, int c, int d) { return s[0] == a && s[1] == b && s[2] == c && s[3] == d; };
        return is (o, o, o, o) ? 0 : is (2, o, o, o) ? 1 : is (2, -3, o, o) ? 2 : is (2, 4, -3, -7) ? 3 : -1;
    }
    void drawLive (Graphics& g)
    {
        int seed = 5000, from = 0;
        const int used = p->usedKey (&from);
        const auto mask = used < 0 ? voice::maskOf (0, voice::CHROMATIC) : voice::maskOf (used % 12, used / 12);
        for (int i = 0; i < (int) ctls.size(); ++i)
        {
            auto& c = ctls[(size_t) i];
            const bool hov = i == hover || i == drag;
            ++seed;
            switch (c.kind)
            {
                case Key:
                {
                    const bool on = p->getScale() == voice::CHROMATIC ? false : p->getKey() == c.which;
                    chip (g, c, on, hov, seed, c.label, c.which < 0 ? 12.0f : 14.0f);
                    /* a small light under each note of the scale in use */
                    if (c.which >= 0 && ! on && used != 24 && used >= 0 && mask[(size_t) c.which]) { g.setColour (c.which == used % 12 ? ACC() : ON().withAlpha (0.8f)); g.fillRect (c.hit.getCentreX() - 9, c.hit.getBottom() - 6, 18.0f, 2.5f); }
                    break;
                }
                case Hears:
                {
                    auto* t = p->hearsTrack(); const bool rests = p->getKey() >= 0 || p->getScale() == voice::CHROMATIC;
                    if (t != nullptr) { g.setColour (ACC().withAlpha (rests ? 0.08f : 0.18f)); g.fillPath (KitView::chamferPath (c.hit, 6)); }
                    KitView::worn (g, KitView::chamferPts (c.hit, 6), (t != nullptr ? ACC() : ON()).withAlpha ((hov ? 0.9f : t != nullptr ? 0.8f : 0.36f) * (rests ? 0.6f : 1.0f)), 1.1f, seed);
                    txt (g, "HEARS", c.hit.getCentreX(), c.hit.getY() + 14.0f, 10.0f, LEG().withMultipliedAlpha (rests ? 0.4f : 0.65f), 0, Justification::horizontallyCentred, 0.6f);
                    String n = t != nullptr ? t->getName().toUpperCase() : String ("THE SONG"); if (n.length() > 11) n = n.substring (0, 10).trimEnd() + ".";
                    txt (g, n, c.hit.getCentreX(), c.hit.getY() + 28.5f, 11.0f, (t != nullptr ? Colours::white : LEG()).withMultipliedAlpha (rests ? 0.5f : 1.0f), 0, Justification::horizontallyCentred);
                    break;
                }
                case Scale: chip (g, c, p->getScale() == c.which && (p->getKey() >= 0 || c.which == voice::CHROMATIC), hov, seed, c.label); break;
                case Mode: chip (g, c, p->isLiveNow() == (c.which == 1), hov, seed, c.label); break;
                case More: { const int s = p->getScale(); chip (g, c, s >= 3, hov, seed, s >= 3 ? String (voice::kScales[s].name) : c.label, s >= 3 && String (voice::kScales[s].name).length() > 12 ? 10.0f : 12.0f); break; }
                case Choir: chip (g, c, choirNow() == c.which, hov, seed, c.label, 11.0f); break;
                case Style: chip (g, c, false, hov, seed, c.label, 11.5f); break;
                case Chords:
                {
                    const bool on = p->getChords();
                    if (on) { g.setColour (ACC().withAlpha (0.22f)); g.fillPath (KitView::chamferPath (c.hit, 6)); }
                    KitView::worn (g, KitView::chamferPts (c.hit, 6), (on ? ACC() : ON()).withAlpha (hov ? 0.9f : on ? 0.8f : 0.36f), 1.1f, seed);
                    txt (g, c.label, c.hit.getCentreX(), c.hit.getCentreY() + 4.4f, 11.0f, on ? Colours::white : LEG(), 0, Justification::horizontallyCentred);
                    break;
                }
                case Voice:
                {
                    const auto& ch = choiceOf (p->getStep (c.which));
                    const bool on = ch.steps != voice::OFF;
                    if (on) { g.setColour (voiceColour (c.which).withAlpha (0.13f)); g.fillPath (KitView::chamferPath (c.hit, 8)); }
                    KitView::worn (g, KitView::chamferPts (c.hit, 8), (on ? voiceColour (c.which) : ON()).withAlpha (hov ? 0.95f : on ? 0.8f : 0.3f), 1.2f, seed);
                    txt (g, ch.name, c.hit.getCentreX(), c.hit.getY() + 33, 20.0f, on ? voiceColour (c.which).brighter (0.3f) : LEG().withMultipliedAlpha (0.45f), 1, Justification::horizontallyCentred);
                    txt (g, on ? String (ch.small) : c.label.toLowerCase(), c.hit.getCentreX(), c.hit.getY() + 51, 10.0f, LEG().withMultipliedAlpha (on ? 0.85f : 0.45f), 0, Justification::horizontallyCentred);
                    break;
                }
                case Knob:
                {
                    const auto ctr = c.hit.getCentre();
                    const float v = norm (c.which);
                    const Colour col = c.acc ? ACC() : ON();
                    ColourGradient cap (Colour (0xff1a2530), ctr.x - c.r * 0.4f, ctr.y - c.r * 0.5f, Colour (0xff05090d), ctr.x + c.r * 0.5f, ctr.y + c.r * 0.6f, true);
                    const float cr = c.r * 1.46f;
                    g.setGradientFill (cap); g.fillEllipse (Rectangle<float> (cr, cr).withCentre (ctr));
                    g.setColour (Colours::white.withAlpha (0.09f)); g.drawEllipse (Rectangle<float> (cr, cr).withCentre (ctr), 1.2f);
                    const float a = MathConstants<float>::pi * (0.75f + 1.5f * v) + MathConstants<float>::halfPi;
                    const Line<float> ptr (ctr.getPointOnCircumference (c.r * 0.55f, a), ctr.getPointOnCircumference (c.r * 0.69f, a));
                    g.setColour (col.withAlpha (0.25f)); g.drawLine (ptr, 8.0f); g.setColour (col); g.drawLine (ptr, 3.2f);
                    const bool big = c.r > 50;
                    String t = p->par[c.which]->getCurrentValueAsString();
                    if (big) t = t.upToFirstOccurrenceOf (" ", false, false);
                    txt (g, t, ctr.x, ctr.y + (big ? 6.0f : 4.5f), big ? 16.0f : t.length() > 5 ? 9.5f : 11.5f, LEG(), 1, Justification::horizontallyCentred);
                    KitView::ring (g, ctr, c.r, v, col, big ? 32 : 22, big ? 7.5f : 6.0f, seed);
                    txt (g, c.label, ctr.x, ctr.y + c.r + (big ? 30.0f : 26.0f), big ? 17.0f : 13.0f, hov ? col : LEG(), big ? 1 : 0, Justification::horizontallyCentred, big ? 1.2f : 0.6f);
                    break;
                }
            }
        }
        /* what it hears, in words */
        const String who = p->getScale() == voice::CHROMATIC ? "EVERY NOTE" : from == 0 ? VoiceTunePlugin::keyName (used) : used < 0 ? String ("AUTO: LISTENING, EVERY NOTE UNTIL THEN") : VoiceTunePlugin::keyName (used) + (from == 1 ? (p->hearsTrack() != nullptr ? "  FROM " + p->hearsTrack()->getName().toUpperCase().substring (0, 16) : String ("  FROM YOUR SONG")) : String ("  HEARD FROM THE VOICE"));
        txt (g, who, 1008, 502, 12.0f, used < 0 ? LEG().withMultipliedAlpha (0.7f) : ON(), 1, Justification::right, 0.6f);
        if (forcedLive()) { const bool asked = Time::getMillisecondCounter() < whyUntil; txt (g, "LIVE BECAUSE YOU HEAR YOURSELF.  FOR STUDIO SWITCH SPEAKER AND R OFF", 148.0f, 502.0f, 12.0f, asked ? ACC() : LEG(), 0, Justification::left, 0.4f); }
        if (! p->isEnabled()) txt (g, "SWITCHED OFF", 1008, 114, 12.0f, ACC(), 1, Justification::right, 0.6f);
        else { txt (g, "SUNG", 880, 114, 11.0f, ACC(), 0, Justification::right); txt (g, "TUNED", 940, 114, 11.0f, ON(), 0, Justification::right); txt (g, "HARMONY", 1008, 114, 11.0f, voiceColour (0), 0, Justification::right); }
    }
    static Colour voiceColour (int v) { static const uint32 c[4] = { 0xffb48cff, 0xff7fb2ff, 0xffff9ecb, 0xff8fe3c4 }; return Colour (c[jlimit (0, 3, v)]); }

    /* ----------------------------------------------------------------------------- the window --- */
    struct Scope : Component
    {
        explicit Scope (VoiceView& vv) : v (vv) { setInterceptsMouseClicks (false, false); setOpaque (true); }
        VoiceView& v;
        uint32 seenDots = 0xffffffff; float lo = 55, hi = 73; String keySig;
        static constexpr int span = 600, each = 10;    /* across: six seconds, one point for ten of the engine's milliseconds */
        void tick()
        {
            auto& e = v.p->engine;
            const uint32 now = e.dotAt.load (std::memory_order_acquire);
            const String ks = String (v.p->usedKey());
            if (now == seenDots && ks == keySig) return;
            seenDots = now; keySig = ks;
            /* the window follows the voice, slowly */
            float a = 999, b = -999;
            for (int i = 1; i <= span; ++i)
            {
                auto& d = e.dots[(now - now % each - (uint32) (i * each)) % (uint32) voice::Engine::numDots];
                const float s = d.sung.load(); if (s <= 0) continue;
                a = jmin (a, s); b = jmax (b, s);
                for (int h = 0; h < 4; ++h) if (const float q = d.harm[h].load(); q > 0) { a = jmin (a, q); b = jmax (b, q); }
            }
            if (b > a)
            {
                float wl = a - 2.5f, wh = b + 2.5f; const float grow = jmax (0.0f, 15.0f - (wh - wl)) * 0.5f; wl -= grow; wh += grow;
                const bool jump = std::abs (wl - lo) > 12 || std::abs (wh - hi) > 12;
                lo += (wl - lo) * (jump ? 1.0f : 0.08f); hi += (wh - hi) * (jump ? 1.0f : 0.08f);
            }
            repaint();
        }
        void paint (Graphics& g) override
        {
            auto& e = v.p->engine;
            const float w = (float) getWidth(), h = (float) getHeight(), sc = v.scale(), left = 52.0f * sc;
            g.fillAll (Colour (0xff04090e));
            auto y = [&] (float m) { return h - (m - lo) / (hi - lo) * h; };
            const int used = v.p->usedKey();
            const auto mask = used < 0 ? voice::maskOf (0, voice::CHROMATIC) : voice::maskOf (used % 12, used / 12);
            static const char* nn[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
            const float row = h / (hi - lo);
            const int cur = roundToInt (v.p->engine.look_.note.load());
            for (int m = (int) std::floor (lo) - 1; m <= (int) std::ceil (hi) + 1; ++m)
            {
                const int pc = ((m % 12) + 12) % 12;
                if (! mask[(size_t) pc]) continue;
                const bool root = used >= 0 && used < 24 && pc == used % 12, now = m == cur;
                g.setColour (ON().withAlpha (now ? 0.16f : root ? 0.075f : 0.035f)); g.fillRect (left, y ((float) m) - row * 0.42f, w - left, row * 0.84f);
                g.setColour (ON().withAlpha (now ? 0.7f : root ? 0.30f : 0.14f)); g.fillRect (left, y ((float) m) - 0.5f, w - left, 1.0f);
                g.setColour (now ? Colours::white : LEG().withMultipliedAlpha (root ? 0.95f : 0.6f));
                if (row > 7.0f * sc) { g.setFont (theme::fontPt (jmin (12.0f, row / sc * 0.8f) * sc, root || now ? 1 : 0)); g.drawText (String (nn[pc]) + String (m / 12 - 1), Rectangle<float> (0, y ((float) m) - 9 * sc, left - 8 * sc, 18 * sc), Justification::centredRight); }
            }
            uint32 end = e.dotAt.load (std::memory_order_acquire); end -= end % each;
            auto line = [&] (auto get, Colour c, float thick, bool glow) {
                Path p; bool pen = false; float last = 0;
                for (int i = span; i >= 1; --i)
                {
                    const float m = get (e.dots[(end - (uint32) (i * each)) % (uint32) voice::Engine::numDots]);
                    if (m <= 0 || (pen && std::abs (m - last) > 5)) { pen = false; if (m <= 0) continue; }
                    const float x = left + (w - left - 8 * sc) * (1.0f - (float) (i - 1) / (float) span);
                    if (pen) p.lineTo (x, y (m)); else p.startNewSubPath (x, y (m));
                    pen = true; last = m;
                }
                if (p.isEmpty()) return;
                if (glow) { g.setColour (c.withAlpha (0.13f)); g.strokePath (p, PathStrokeType (thick * 4.2f, PathStrokeType::curved, PathStrokeType::rounded)); g.setColour (c.withAlpha (0.25f)); g.strokePath (p, PathStrokeType (thick * 2.2f, PathStrokeType::curved, PathStrokeType::rounded)); }
                g.setColour (c); g.strokePath (p, PathStrokeType (thick, PathStrokeType::curved, PathStrokeType::rounded));
            };
            {
                Graphics::ScopedSaveState ss (g);
                g.reduceClipRegion ((int) left, 0, getWidth() - (int) left, getHeight());
                for (int q = 0; q < 4; ++q) line ([q] (auto& d) { return d.harm[q].load(); }, voiceColour (q).withAlpha (0.75f), 2.2f * sc, false);
                line ([] (auto& d) { return d.sung.load(); }, ACC().withAlpha (0.9f), 1.5f * sc, false);
                line ([] (auto& d) { return d.tuned.load(); }, ON(), 3.0f * sc, true);
            }
            bool any = false; for (int i = 1; i <= span && ! any; i += 4) any = e.dots[(end - (uint32) (i * each)) % (uint32) voice::Engine::numDots].sung.load() > 0;
            if (! any) { g.setColour (LEG().withMultipliedAlpha (0.6f)); g.setFont (theme::fontPt (15.0f * sc, 0)); g.drawText ("SING, OR PRESS PLAY", getLocalBounds().withTrimmedLeft ((int) left), Justification::centred); }
        }
    } scope;
};
