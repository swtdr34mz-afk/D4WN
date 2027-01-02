/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* The panel of an EXTERNAL SYNTH in the lower zone, 1600 x 640 like the other ones of D4WN: the two cables between the computer
 * and the synth, drawn as light. A note runs out along the cold one and lights its key, the sound comes back along the hot one
 * as loud as it is - so you see at once which of the two is missing. A cable that is not there hangs down.
 * Two lamps as in LIVE: cold is what goes out, sodium orange what comes back. */
#pragma once
#include "KitView.h"
#include "LiveStage.h"
#include "ExternalMenus.h"

class ExternalView : public Component, public SettableTooltipClient, private Timer
{
public:
    ExternalView (te::InsertPlugin& plug, Session& se) : p (&plug), keep (&plug), s (se)
    {
        setWantsKeyboardFocus (false);
        notes = plug.d4wnNotes.load();
        build();
        if (forPlugin()) readSynths();
        startTimerHz (30);
    }
    void resized() override { cache = {}; dirty = true; }
    void paint (Graphics& g) override
    {
        const float sc = scale(), dens = nightDensity (g), px = sc * dens;
        const auto off = offset (sc);
        g.fillAll (Colour (0xff030509));
        if (cache.isNull() || cacheScale != px || cacheName != title()) renderStill (px);
        if (dirty || shot.isNull())
        {
            shot = cache.createCopy();
            { Graphics fg (shot); fg.addTransform (AffineTransform::scale (px)); drawLive (fg); }
            nightBloom (shot, dens);
            { Graphics fg (shot); fg.addTransform (AffineTransform::scale (px)); litWords (fg); }
            dirty = false;
        }
        nightDraw (g, shot, off, dens);
    }

    void mouseDown (const MouseEvent& e) override
    {
        const auto q = toDesign (e.position);
        drag = false;
        if (knobC().getDistanceFrom (q) < KR * 1.35f) { drag = true; dragStart = shownMs(); dragMs = dragStart; return; }
        for (int k = 0; k < numKeys; ++k) if (keyRect (k).contains (q) && ! overBlack (k, q)) { pressKey (k); return; }
        for (int i = 0; i < 2; ++i) if (tab (i).contains (q)) { showPage (i == 1); return; }
        for (auto& c : chips) if (c.shown() && c.r.contains (q)) { c.click(); redraw(); return; }
    }
    void mouseDrag (const MouseEvent& e) override
    {
        if (! drag) return;
        dragMs = jlimit (-20.0, 100.0, std::round ((dragStart - e.getDistanceFromDragStartY() * (e.mods.isShiftDown() ? 0.02 : 0.2)) * 10.0) / 10.0);
        redraw();
    }
    void mouseUp (const MouseEvent&) override
    {
        if (drag) { drag = false; if (auto* t = track()) s.setExternalMs (*t, dragMs); }     /* (once, when you let go: each step would start the sound anew) */
        pressKey (-1);
        redraw();
    }
    void mouseDoubleClick (const MouseEvent& e) override { if (knobC().getDistanceFrom (toDesign (e.position)) < KR * 1.35f) if (auto* t = track()) { drag = false; s.setExternalMs (*t, 0); redraw(); } }
    void mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w) override
    {
        if (w.deltaY != 0 && knobC().getDistanceFrom (toDesign (e.position)) < KR * 1.35f) if (auto* t = track()) { s.setExternalMs (*t, s.externalMs (*t) + (w.deltaY > 0 ? 0.5 : -0.5)); redraw(); }
    }
    void mouseMove (const MouseEvent& e) override
    {
        const auto q = toDesign (e.position);
        int h = -1; String tip;
        if (knobC().getDistanceFrom (q) < KR * 1.35f) { h = 0; tip = hears() ? "How late the synth answers. Everything else in D4WN waits that long, so it is in time. MEASURE finds it" : "How much later (or earlier) the notes go out, on top of what D4WN works out itself"; }
        for (int i = 0; i < (int) chips.size(); ++i) if (chips[(size_t) i].shown() && chips[(size_t) i].r.contains (q)) { h = 100 + i; tip = chips[(size_t) i].tip; }
        for (int i = 0; i < 2; ++i) if (tab (i).contains (q)) { h = 60 + i; tip = i == 0 ? "Its sound for this song: played once, recorded, on a track of its own" : "All of its sounds, knob by knob, so that it can become a plugin. C0PYC4T does that, a free plugin from P0RT4L"; }
        for (int k = 0; k < numKeys; ++k) if (keyRect (k).contains (q)) { h = 50; tip = "Click a key: the synth plays it"; }
        if (h != hover) { hover = h; setTooltip (tip); redraw(); }
    }
    void mouseExit (const MouseEvent&) override { if (hover >= 0) { hover = -1; redraw(); } }

    /* the lower part has two pages: its sound for this song, or all of its sounds for a plugin (C0PYC4T) */
    bool forPlugin() const { auto* t = track(); return t != nullptr && ! (working() && ! s.externalJob->measures) && (bool) t->state.getProperty (Session::forPluginID, false); }
    void showPage (bool plugin) { if (auto* t = track()) t->state.setProperty (Session::forPluginID, plugin, nullptr); if (plugin) readSynths(); redraw(); }

    /* for the self-test */
    bool testClick (const String& start) { for (auto& c : chips) if (c.shown() && c.label().startsWith (start)) { c.click(); redraw(); return true; } return false; }
    bool has (const String& start) const { for (auto& c : chips) if (c.shown() && c.label().startsWith (start)) return true; return false; }
    String word (int i) const { return i < (int) chips.size() ? chips[(size_t) i].label() : String(); }
    void testKey (int k) { pressKey (k); }
    void testLook (std::vector<int> down, float level) { for (int n : down) { pretend[n >> 6] |= uint64 (1) << (n & 63); pulses.push_back (0.25f + 0.2f * (float) pulses.size()); } for (int i = 0; i < trail; ++i) back[(size_t) i] = level * (0.55f + 0.45f * std::sin ((float) i * 0.55f)) * (0.6f + 0.4f * std::sin ((float) i * 0.13f)); frozen = true; redraw(); }
    String outside() const   /* a word that does not fit into its button, buttons that touch */
    {
        for (auto& c : chips) { const auto t = c.label(); if (GlyphArrangement::getStringWidth (theme::fontPt (size (c), 1), t) > c.r.getWidth() - 14.0f) return t; }
        for (size_t a = 0; a < chips.size(); ++a) for (size_t b = a + 1; b < chips.size(); ++b) if (chips[a].shown() && chips[b].shown() && chips[a].r.intersects (chips[b].r)) return chips[a].label() + " / " + chips[b].label();
        return {};
    }

private:
    struct Chip { Rectangle<float> r; std::function<String()> label; String tip; std::function<bool()> on; std::function<void()> click; std::function<bool()> shown; Colour colour; float pt = 0; };
    te::InsertPlugin* p;
    te::Plugin::Ptr keep;
    Session& s;
    std::vector<Chip> chips;
    Image cache, shot; float cacheScale = 0; String cacheName; bool dirty = true, drag = false, frozen = false;
    double dragStart = 0, dragMs = 0;
    int hover = -1, notes = 0, pressed = -1;
    String sig;
    std::vector<float> pulses;                            /* notes on their way, 0..1 along the cable */
    static constexpr int trail = 48;
    std::array<float, trail> back {};                     /* the last second and a half of its sound, the newest first */
    uint64 pretend[2] = {}, lit[2] = {};

    static constexpr float DW = 1600, DH = 640, KR = 46;
    static Colour ON()  { return KitView::ON(); }
    static Colour HOT() { return LiveStage::hot(); }
    static Colour LEG() { return KitView::LEG(); }
    float scale() const { return jmax (0.2f, jmin ((float) getWidth() / DW, (float) getHeight() / DH)); }
    Point<float> offset (float sc) const { return { std::round (((float) getWidth() - DW * sc) * 0.5f), std::round (((float) getHeight() - DH * sc) * 0.5f) }; }
    Point<float> toDesign (Point<float> q) const { const float sc = scale(); return (q - offset (sc)) / sc; }
    void redraw() { dirty = true; repaint(); }
    te::AudioTrack* track() const { return dynamic_cast<te::AudioTrack*> (p->getOwnerTrack()); }
    bool there() const { auto* t = track(); return t != nullptr && (s.externalIsThere (*t) || s.copycatAt (*t) != nullptr); }
    bool hears() const { auto* t = track(); return t != nullptr && s.externalHears (*t); }
    bool working() const { return s.externalJob != nullptr && track() != nullptr && s.externalJob->isOn (track()->itemID); }
    te::AudioTrack* sound() const { auto* t = track(); return t != nullptr ? s.externalSound (*t) : nullptr; }
    double shownMs() const { auto* t = track(); return drag ? dragMs : t != nullptr ? s.externalMs (*t) : 0.0; }
    String title() const { auto n = p->getName().toUpperCase(); return n.length() > 22 ? n.substring (0, 21).trimEnd() + "." : n; }
    static String cut (const String& t, int n) { return t.length() > n ? t.substring (0, n - 2).trimEnd() + ".." : t; }

    /* ------------------------------------------------------------------------------ the places --- */
    static Rectangle<float> scene() { return { 24, 94, 1060, 372 }; }
    static Rectangle<float> body()  { return { 512, 148, 540, 282 }; }
    static Point<float> jackOut() { return { 92, 222 }; }
    static Point<float> jackIn()  { return { 92, 382 }; }
    static Point<float> knobC()   { return { 1206, 514 }; }
    static Rectangle<float> tab (int i) { return i == 0 ? Rectangle<float> (34, 486, 236, 30) : Rectangle<float> (288, 486, 262, 30); }
    bool lent() const { auto* t = track(); return t != nullptr && s.copycatAt (*t) != nullptr; }
    void readSynths()     /* (which ones C0PYC4T knows: it has to be started for that, once) */
    {
        got = s.copycatPlugin() != nullptr; asked = Time::getMillisecondCounter();
        if (! got || synthsRead) return;
        synthsRead = true;
        SafePointer<ExternalView> safe (this);
        Timer::callAfterDelay (30, [safe] { if (safe != nullptr) { safe->s.copycatSynths(); safe->redraw(); } });
    }
    bool got = false, synthsRead = false; uint32 asked = 0;
    static constexpr int firstKey = 36, numKeys = 37;     /* C2 to C5; what is played outside of them lights the same key in there */
    static bool black (int k) { return MidiMessage::isMidiNoteBlack (firstKey + k); }
    static Rectangle<float> keyRect (int k)
    {
        const auto a = Rectangle<float> (body().getX() + 22, body().getBottom() - 128, body().getWidth() - 44, 110);
        int white = 0; for (int i = 0; i < k; ++i) white += black (i) ? 0 : 1;
        const float w = a.getWidth() / 22.0f;
        if (black (k)) return { a.getX() + (float) white * w - w * 0.3f, a.getY(), w * 0.6f, a.getHeight() * 0.6f };
        return Rectangle<float> (a.getX() + (float) white * w, a.getY(), w, a.getHeight()).reduced (1.0f, 0);
    }
    static bool overBlack (int k, Point<float> q) { return ! black (k) && ((k > 0 && black (k - 1) && keyRect (k - 1).contains (q)) || (k + 1 < numKeys && black (k + 1) && keyRect (k + 1).contains (q))); }
    static Path cable (bool out)
    {
        Path c;
        const auto a = out ? jackOut() : jackIn();
        const Point<float> b (body().getX(), out ? body().getY() + 62.0f : body().getY() + 108.0f);
        c.startNewSubPath (a.x + 18, a.y);
        if (out) c.cubicTo (a.x + 170, a.y + 58, b.x - 150, b.y + 34, b.x, b.y);
        else c.cubicTo (a.x + 190, a.y + 44, b.x - 170, b.y + 110, b.x, b.y);
        return c;
    }
    static Path hanging (Point<float> from, float side, float gap)   /* a cable that ends in the air */
    {
        Path c; c.startNewSubPath (from.x + gap * side, from.y);
        c.cubicTo (from.x + 96 * side, from.y + 4, from.x + 108 * side, from.y + 26, from.x + 118 * side, from.y + 58);
        return c;
    }

    void chip (Rectangle<float> r, std::function<String()> label, const String& tip, std::function<bool()> on, std::function<void()> click, Colour c, float pt = 0, std::function<bool()> shown = [] { return true; })
    { chips.push_back ({ r, std::move (label), tip, std::move (on), std::move (click), std::move (shown), c, pt }); }
    static float size (const Chip& c) { return c.pt > 0 ? c.pt : 13.5f; }
    bool asleep() { if (lent()) s.say ("C0PYC4T has this synth now: DONE gives it back"); return lent(); }
    void menu (void (*fill) (PopupMenu&, Session&, te::AudioTrack&, extmenu::After))
    {
        auto* t = track();
        if (t == nullptr || asleep()) return;
        PopupMenu m;
        SafePointer<ExternalView> safe (this);
        fill (m, s, *t, [safe] { if (safe != nullptr) safe->redraw(); });
        m.showMenuAsync (PopupMenu::Options().withMousePosition());
    }

    void build()
    {
        auto never = [] { return false; };
        const float x = 1124, w = 432;
        chip ({ x, 152, w, 46 }, [this] { const auto o = p->outputDevice.get(); return o.isEmpty() ? String ("CHOOSE ITS MIDI PORT") : cut (o.toUpperCase(), 34) + (there() ? "" : "  (GONE)"); },
              "The MIDI port your synth hangs on: its own USB port, or the MIDI out of your interface", never, [this] { menu (extmenu::ports); }, ON());
        chip ({ x, 240, w, 46 }, [this] { auto* t = track(); const int ch = t != nullptr ? s.channelSetting (*t) : 1; return ch > 0 ? "CHANNEL " + String (ch) : String ("AS IT IS PLAYED  (MPE)"); },
              "The channel the synth listens on. It has to be the same number in the synth itself", never, [this] { menu (extmenu::channels); }, ON());
        chip ({ x, 328, w, 46 }, [this] { const auto i = p->inputDevice.get(); return i.isEmpty() ? String ("NONE  (ONLY NOTES)") : cut (i.toUpperCase(), 34) + (hears() ? "" : "  (GONE)"); },
              "The input of your interface its audio cable is in. NONE: the synth is heard outside of D4WN", never, [this] { menu (extmenu::inputs); }, HOT());
        chip ({ 1296, 474, 260, 56 }, [this] { return working() && s.externalJob->measures ? String ("LISTENING ...") : String ("MEASURE"); },
              "Six notes go out, D4WN hears when they come back and sets TIME. Choose a short, hard sound on the synth first", [this] { return working() && s.externalJob->measures; },
              [this] { if (auto* t = track(); t != nullptr && ! asleep()) s.measureExternal (*t); }, HOT(), 15.0f);

        chip ({ 44, 540, 330, 56 }, [this] { return working() && ! s.externalJob->measures ? String ("RECORDING  -  STOP") : String ("RECORD ITS SOUND"); },
              "Plays the song, the loop, or from the playhead until you press STOP, and keeps what comes back, dry, on a track of its own. What you recorded elsewhere in the song stays",
              [this] { return working() && ! s.externalJob->measures; }, [this] { recordMenu(); }, HOT(), 15.0f, [this] { return ! forPlugin(); });
        chip ({ 394, 540, 150, 56 }, [] { return String ("LIVE"); }, "The synth itself plays", [this] { auto* t = track(); return t != nullptr && sound() != nullptr && ! t->isMuted (false); },
              [this] { if (auto* t = track()) s.setExternalLive (*t, true); }, ON(), 15.0f, [this] { return sound() != nullptr && ! forPlugin(); });
        chip ({ 552, 540, 190, 56 }, [] { return String ("RECORDED"); }, "Its recorded sound plays, the synth can be switched off", [this] { auto* t = track(); return t != nullptr && sound() != nullptr && t->isMuted (false); },
              [this] { if (auto* t = track()) s.setExternalLive (*t, false); }, HOT(), 15.0f, [this] { return sound() != nullptr && ! forPlugin(); });

        /* the other page: which synth it is, and off to C0PYC4T */
        chip ({ 44, 540, 330, 56 }, [this] { auto* t = track(); const auto n = t != nullptr ? s.copycatSynth (*t) : String(); return n.isEmpty() ? String ("CHOOSE IT") : cut (n.toUpperCase(), 30); },
              "C0PYC4T knows these synths and which of their knobs it can turn by MIDI. Yours is not in the list: GENERIC CC, and teach it the knobs up there", [] { return false; }, [this] { synthMenu(); }, ON(), 15.0f, [this] { return forPlugin() && got && ! lent(); });
        chip ({ 394, 540, 250, 56 }, [] { return String ("OPEN C0PYC4T"); }, "Puts C0PYC4T on a track beside it, set to the same port, channel and input, and hands the synth over to it",
              [this] { return ready(); }, [this] { if (auto* t = track()) if (const auto what = s.lendToCopycat (*t); what.isNotEmpty()) s.say (what); }, HOT(), 15.0f, [this] { return forPlugin() && got && ! lent(); });
        chip ({ 44, 540, 330, 56 }, [] { return String ("GET C0PYC4T IN P0RT4L"); }, "Free. Install it there and come back: D4WN finds it by itself", [] { return false; },
              [] { URL ("https://swtdr34mz-afk.github.io/#p0rt4l").launchInDefaultBrowser(); }, HOT(), 15.0f, [this] { return forPlugin() && ! got && ! lent(); });
        chip ({ 44, 540, 330, 56 }, [] { return String ("SHOW C0PYC4T"); }, "Its window: CHECK, START, and how far it is", [] { return true; }, [this] { if (auto* t = track()) s.lendToCopycat (*t); }, HOT(), 15.0f, [this] { return forPlugin() && lent(); });
        chip ({ 394, 540, 250, 56 }, [] { return String ("DONE"); }, "C0PYC4T goes and the synth plays this track again. Is it still recording? Press STOP in its window first, then it packs what it has", [] { return false; },
              [this] { if (auto* t = track()) s.takeFromCopycat (*t); }, ON(), 15.0f, [this] { return forPlugin() && lent(); });
    }

    /* one answer: at once. With LOOP on there are more, and nobody can know which one is meant */
    void recordMenu()
    {
        if (working()) { s.stop(); return; }
        auto* t = track(); if (t == nullptr || asleep()) return;
        auto& tr = s.edit->getTransport(); const bool notes = Session::lastNoteOf (*t) > 0, loop = tr.looping.get() && tr.getLoopRange().getLength().inSeconds() > 0.05;
        if (! loop || ! s.externalIsThere (*t) || ! s.externalHears (*t)) { s.recordExternals ({ t }); return; }
        PopupMenu m; SafePointer<ExternalView> safe (this); auto& ts = s.edit->tempoSequence; auto barOf = [&] (te::TimePosition at, double back) { return String (bars::at (*s.edit, jmax (0.0, ts.toBeats (at).inBeats() - back)).index + 1); };
        auto go = [safe] (Session::ExternalPart part) { return [safe, part] { if (safe != nullptr) if (auto* x = safe->track()) safe->s.recordExternals ({ x }, {}, part); }; };
        const auto a = barOf (tr.getLoopRange().getStart(), -0.01), b = barOf (tr.getLoopRange().getEnd(), 0.01);
        m.addSectionHeader ("RECORD ITS SOUND"); m.addItem (a == b ? "The loop: bar " + a : "The loop: bars " + a + " to " + b, go (Session::extLoop));
        if (notes) m.addItem ("The whole song, all of its notes", go (Session::extSong));
        m.addItem ("From the playhead until STOP (its own sequencer)", go (Session::extOpen)); m.showMenuAsync (PopupMenu::Options().withMousePosition());
    }

    bool ready() const { auto* t = track(); return t != nullptr && got && there() && hears() && s.copycatSynth (*t).isNotEmpty(); }
    void synthMenu()
    {
        auto* t = track();
        if (t == nullptr) return;
        PopupMenu m;
        SafePointer<ExternalView> safe (this);
        const auto now = s.copycatSynth (*t);
        auto item = [&] (const String& n, const String& shownAs) { m.addItem (shownAs, true, n == now, [safe, n] { if (safe == nullptr) return; if (auto* x = safe->track()) safe->s.setCopycatSynth (*x, n); safe->redraw(); }); };
        m.addSectionHeader ("WHICH SYNTH IS IT?");
        auto all = s.copycatSynths(); all.sortNatural();
        for (auto& n : all) if (! n.startsWithIgnoreCase ("GENERIC")) item (n, n);
        if (all.isEmpty()) m.addItem ("C0PYC4T does not answer", false, false, [] {});
        m.addSeparator();
        m.addSectionHeader ("NOT IN THE LIST");
        for (auto& n : all) if (n.startsWithIgnoreCase ("GENERIC")) item (n, n + (n.containsIgnoreCase ("DRUM") ? "   (a drum machine)" : "   (any synth: the usual controllers, or teach it the knobs)"));
        m.showMenuAsync (PopupMenu::Options().withMousePosition());
    }

    void pressKey (int k)
    {
        auto* t = track();
        auto send = [&] (int key, bool on) { if (t != nullptr) t->injectLiveMidiMessage (on ? MidiMessage::noteOn (1, firstKey + key, (uint8) 100) : MidiMessage::noteOff (1, firstKey + key), {}); };
        if (pressed >= 0) send (pressed, false);
        pressed = k;
        if (k >= 0) send (k, true);
        redraw();
    }

    void timerCallback() override
    {
        bool move = false;
        if (! isShowing()) { notes = p->d4wnNotes.load(); p->d4wnPeak.exchange (0); pulses.clear(); }
        else if (! frozen)
        {
            const int n = p->d4wnNotes.load();
            for (int i = 0; i < jmin (6, n - notes); ++i) if (there()) pulses.push_back (-0.03f * (float) i);
            notes = n;
            for (auto& x : pulses) x += 0.075f;
            move = ! pulses.empty();
            pulses.erase (std::remove_if (pulses.begin(), pulses.end(), [] (float x) { return x > 1.0f; }), pulses.end());
            const float db = Decibels::gainToDecibels (hears() ? p->d4wnPeak.exchange (0) : 0.0f, -60.0f);
            for (int i = trail; --i > 0;) back[(size_t) i] = back[(size_t) i - 1];
            back[0] = jlimit (0.0f, 1.0f, (db + 54.0f) / 54.0f);
            for (auto v : back) move = move || v > 0.01f;
            for (int i = 0; i < 2; ++i) { const auto h = p->d4wnHeld[i].load(); move = move || h != lit[i]; lit[i] = h; }
        }
        String now; now << title() << p->outputDevice.get() << (there() ? 1 : 0) << p->inputDevice.get() << (hears() ? 1 : 0) << (track() != nullptr ? s.channelSetting (*track()) : 0) << "|" << p->manualAdjustMs.get() << "|" << (sound() != nullptr ? 1 : 0)
                        << (track() != nullptr && track()->isMuted (false) ? "m" : "") << (working() ? String (s.externalJob->progress, 2) : String()) << (p->isEnabled() ? "" : "off") << (forPlugin() ? "p" : "") << (got ? 1 : 0) << (lent() ? "l" : "");
        if (forPlugin() && isShowing() && Time::getMillisecondCounter() - asked > 1500) readSynths();
        if (now != sig) { sig = now; move = true; }
        if (move || moved) redraw();
        moved = move;                                     /* (once more after the last movement: everything dark again) */
    }
    bool moved = false;

    /* ------------------------------------------------------------------------------- pictures --- */
    static void txt (Graphics& g, const String& t, float x, float base, float pt, Colour c, int style = 0, Justification j = Justification::left, float spacing = 0.0f)
    {
        auto f = theme::fontPt (pt, style);
        if (spacing > 0) f.setExtraKerningFactor (spacing / jmax (1.0f, f.getHeight()));
        GlyphArrangement ga; ga.addLineOfText (f, t, 0, 0);
        const float w = ga.getBoundingBox (0, -1, true).getRight();
        g.setColour (c);
        ga.draw (g, AffineTransform::translation (j.testFlags (Justification::horizontallyCentred) ? x - w * 0.5f : j.testFlags (Justification::right) ? x - w : x, base));
    }

    void renderStill (float sc)
    {
        cacheScale = sc; dirty = true; cacheName = title();
        cache = Image (Image::RGB, jmax (1, (int) std::ceil (DW * sc)), jmax (1, (int) std::ceil (DH * sc)), true, SoftwareImageType());
        Graphics g (cache);
        g.addTransform (AffineTransform::scale (sc));
        g.setGradientFill (ColourGradient (Colour (0xff06101a), 0, 0, Colour (0xff030509), 0, DH, false));
        g.fillRect (0.0f, 0.0f, DW, DH);
        int seed = 3300;
        auto section = [&] (Rectangle<float> r, const char* n) {
            g.setColour (Colour (0xff03070b).withAlpha (0.84f)); g.fillPath (KitView::chamferPath (r, 14));
            KitView::worn (g, KitView::chamferPts (r, 14), ON().withAlpha (0.5f), 1.6f, ++seed);
            g.setColour (HOT()); g.fillRect (r.getX(), r.getY(), 6.0f, 24.0f);
            txt (g, n, r.getX() + 16, r.getY() + 20, 15.0f, LEG(), 1, Justification::left, 1.5f); };
        section (scene(), "THE TWO CABLES");
        section ({ 24, 484, 1060, 134 }, "");
        section ({ 1104, 94, 472, 524 }, "WHERE IT IS");
        for (auto& [n, y] : { std::pair ("MIDI PORT", 146.0f), std::pair ("CHANNEL", 234.0f), std::pair ("SOUND IN", 322.0f) }) txt (g, n, 1126, y, 12.5f, LEG().withAlpha (0.75f), 0, Justification::left, 0.8f);
        /* the name, in the metal of the other panels */
        {
            GlyphArrangement ga; ga.addLineOfText (theme::fontPt (46.0f, 1), cacheName, 26.0f, 66.0f);
            Path lp; ga.createPath (lp);
            ColourGradient cg (Colours::white, 0, 28, Colour (0xffa8e8ff), 0, 68, false);
            cg.addColour (0.48, Colour (0xffb8b8cc)); cg.addColour (0.52, Colour (0xff33404d));
            g.setGradientFill (cg); g.fillPath (lp);
            g.setColour (HOT()); g.strokePath (lp, PathStrokeType (1.3f));
            const float x = lp.getBounds().getRight() + 26.0f;
            txt (g, "D4WN  .  EXTERNAL SYNTH", x, 44, 14.0f, HOT(), 1, Justification::left, 3.0f);
            txt (g, "YOUR OWN, BESIDE THE COMPUTER", x, 64, 10.5f, LEG(), 0, Justification::left, 2.0f);
        }
        /* the synth: a dark case, a row of knobs nobody set the same way, a display */
        const auto b = body();
        g.setGradientFill (ColourGradient (Colour (0xff131a21), b.getX(), b.getY(), Colour (0xff070a0e), b.getX(), b.getBottom(), false));
        g.fillPath (KitView::chamferPath (b, 12));
        KitView::worn (g, KitView::chamferPts (b, 12), LEG().withAlpha (0.42f), 1.5f, 3399);
        g.setColour (Colours::black.withAlpha (0.55f)); g.fillRect (Rectangle<float> (b.getX() + 14, b.getBottom() - 136, b.getWidth() - 28, 126));
        Random rnd (77);
        for (int i = 0; i < 9; ++i)
        {
            const Point<float> c (b.getX() + 252.0f + (float) (i % 5) * 58.0f + (i > 4 ? 29.0f : 0.0f), b.getY() + (i > 4 ? 104.0f : 48.0f));
            const float r = i % 4 == 1 ? 21.0f : 16.5f, a = -2.3f + rnd.nextFloat() * 4.6f;
            g.setGradientFill (ColourGradient (Colour (0xff25303a), c.x - r * 0.5f, c.y - r * 0.6f, Colour (0xff06090c), c.x + r * 0.5f, c.y + r * 0.7f, true));
            g.fillEllipse (Rectangle<float> (r * 2, r * 2).withCentre (c));
            g.setColour (Colours::white.withAlpha (0.10f)); g.drawEllipse (Rectangle<float> (r * 2, r * 2).withCentre (c), 1.1f);
            g.setColour (LEG().withAlpha (0.62f + rnd.nextFloat() * 0.25f)); g.drawLine (Line<float> (c.getPointOnCircumference (r * 0.35f, a), c.getPointOnCircumference (r * 0.86f, a)), 2.2f);
        }
        const Rectangle<float> d (b.getX() + 62, b.getY() + 32, 150, 52);
        g.setColour (Colour (0xff020507)); g.fillRoundedRectangle (d, 4); g.setColour (ON().withAlpha (0.30f)); g.drawRoundedRectangle (d, 4, 1.1f);
        for (int k = 0; k < numKeys; ++k) if (! black (k)) paintKey (g, k, false);
        for (int k = 0; k < numKeys; ++k) if (black (k)) paintKey (g, k, false);
    }
    static void paintKey (Graphics& g, int k, bool on)
    {
        const auto r = keyRect (k);
        if (on)
        {
            g.setGradientFill (ColourGradient (Colours::white, r.getCentreX(), r.getBottom() - 14, ON(), r.getCentreX(), r.getY(), false)); g.fillRoundedRectangle (r, 2);
            return;
        }
        g.setGradientFill (black (k) ? ColourGradient (Colour (0xff141b22), r.getX(), r.getY(), Colour (0xff04070a), r.getX(), r.getBottom(), false)
                                     : ColourGradient (Colour (0xff263541), r.getX(), r.getY(), Colour (0xff3b4d5b), r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle (r, 2);
        if (black (k)) { g.setColour (Colours::black); g.drawRoundedRectangle (r, 2, 1.2f); }
    }

    /* one end of a cable at the computer: a round socket, its word above it */
    void jack (Graphics& g, Point<float> c, const char* word, Colour col, bool on) const
    {
        g.setColour (Colour (0xff0a1016)); g.fillEllipse (Rectangle<float> (36, 36).withCentre (c));
        g.setColour (col.withAlpha (on ? 0.95f : 0.35f)); g.drawEllipse (Rectangle<float> (36, 36).withCentre (c), 2.2f);
        g.setColour (col.withAlpha (on ? 0.9f : 0.25f)); g.fillEllipse (Rectangle<float> (12, 12).withCentre (c));
        txt (g, word, c.x - 18, c.y - 32, 14.0f, on ? LEG() : LEG().withAlpha (0.6f), 1, Justification::left, 0.8f);
    }
    static void line (Graphics& g, const Path& c, Colour col, float a, float w = 2.4f)
    {
        g.setColour (Colour (0xff10181f)); g.strokePath (c, PathStrokeType (w + 5.0f, PathStrokeType::curved, PathStrokeType::rounded));
        g.setColour (col.withAlpha (a)); g.strokePath (c, PathStrokeType (w, PathStrokeType::curved, PathStrokeType::rounded));
    }
    static void plug (Graphics& g, Point<float> at, Colour col) { g.setColour (Colour (0xff1c2730)); g.fillRoundedRectangle (Rectangle<float> (12, 26).withCentre (at.translated (0, 12)), 3); g.setColour (col.withAlpha (0.7f)); g.fillRect (Rectangle<float> (3, 11).withCentre (at.translated (0, 30))); }

    /* dark words on a lit button: after the bloom, or they are washed out */
    void litWords (Graphics& g)
    {
        const bool rec = working() && ! s.externalJob->measures;
        for (int i = 0; i < (int) chips.size(); ++i)
            if (auto& c = chips[(size_t) i]; c.shown() && c.on() && ! (rec && i > 4 && i < 7)) txt (g, c.label(), c.r.getCentreX(), c.r.getCentreY() + size (c) * 0.38f, size (c), Colour (0xff04090c), 1, Justification::horizontallyCentred);
    }

    void drawLive (Graphics& g)
    {
        const bool out = there(), in = hears(), awake = p->isEnabled();
        const auto b = body();
        /* the cold cable: the notes */
        if (out)
        {
            const auto c = cable (true);
            line (g, c, ON(), awake ? 0.55f : 0.2f);
            const float len = c.getLength();
            for (auto x : pulses)
                for (int i = 0; i < 9; ++i)
                {
                    const float at = x - (float) i * 0.012f;
                    if (at < 0 || at > 1) continue;
                    const auto q = c.getPointAlongPath (at * len);
                    g.setColour ((i == 0 ? Colours::white : ON()).withAlpha (0.9f * (1.0f - (float) i / 9.0f))); g.fillEllipse (Rectangle<float> (11.0f - (float) i, 11.0f - (float) i).withCentre (q));
                }
        }
        else
        {
            const auto c = hanging (jackOut(), 1, 18), e = hanging ({ b.getX(), b.getY() + 62 }, -1, 0);
            line (g, c, ON(), 0.3f); plug (g, c.getCurrentPosition(), ON());
            line (g, e, ON(), 0.3f); plug (g, e.getCurrentPosition(), ON());
            txt (g, p->outputDevice.get().isEmpty() ? "NO MIDI PORT YET" : "ITS MIDI PORT IS NOT PLUGGED IN", 300, 214, 13.5f, LEG(), 1, Justification::horizontallyCentred, 0.5f);
        }
        /* the hot one: its sound, as loud as it is, from the synth (right) to D4WN (left) */
        if (in)
        {
            const auto c = cable (false);
            line (g, c, HOT(), awake ? 0.4f : 0.15f);
            const float len = c.getLength();
            Path up; std::vector<Point<float>> low;
            for (int i = 0; i <= trail * 2; ++i)
            {
                const float f = (float) i / (float) (trail * 2), k = f * (float) (trail - 1);
                const float v = back[(size_t) k] + (back[(size_t) jmin (trail - 1, (int) k + 1)] - back[(size_t) k]) * (k - std::floor (k));
                const auto q = c.getPointAlongPath ((1.0f - f) * len), q2 = c.getPointAlongPath (jlimit (0.0f, len, (1.0f - f) * len + 2.0f));
                const auto dir = q2 - q; const float dl = jmax (0.001f, dir.getDistanceFromOrigin());
                const Point<float> nrm (-dir.y / dl, dir.x / dl);
                const float h = v * 17.0f * jmin (1.0f, jmin (f, 1.0f - f) * 14.0f);
                if (i == 0) up.startNewSubPath (q + nrm * h); else up.lineTo (q + nrm * h);
                low.push_back (q - nrm * h);
            }
            for (int i = (int) low.size(); --i >= 0;) up.lineTo (low[(size_t) i]);
            up.closeSubPath();
            g.setColour (HOT().withAlpha (0.42f)); g.fillPath (up);
            g.setColour (HOT().withAlpha (0.9f)); g.strokePath (up, PathStrokeType (1.4f));
        }
        else
        {
            const auto c = hanging (jackIn(), 1, 18);
            line (g, c, HOT(), 0.25f); plug (g, c.getCurrentPosition(), HOT());
            txt (g, p->inputDevice.get().isEmpty() ? "ONLY NOTES: ITS SOUND STAYS OUTSIDE" : "ITS SOUND INPUT IS NOT THERE", 352, 388, 13.5f, LEG().withAlpha (0.85f), 0, Justification::horizontallyCentred, 0.4f);
        }
        jack (g, jackOut(), "NOTES OUT", ON(), out);
        jack (g, jackIn(), "SOUND IN", HOT(), in);
        /* its display and its keys */
        const uint64 h[2] = { lit[0] | pretend[0], lit[1] | pretend[1] };
        int last = -1, n = 0;
        std::array<bool, numKeys> down {};
        for (int k = 0; k < 128; ++k)
            if ((h[k >> 6] >> (k & 63)) & 1)
            {
                last = k; ++n;
                int at = k - firstKey; while (at < 0) at += 12; while (at >= numKeys) at -= 12;
                down[(size_t) at] = true;
            }
        for (int k = 0; k < numKeys; ++k) if (down[(size_t) k] && ! black (k)) { paintKey (g, k, true); for (int o : { k - 1, k + 1 }) if (o >= 0 && o < numKeys && black (o)) paintKey (g, o, down[(size_t) o]); }
        for (int k = 0; k < numKeys; ++k) if (down[(size_t) k] && black (k)) paintKey (g, k, true);
        auto* t = track();
        const int ch = t != nullptr ? s.channelSetting (*t) : 1;
        txt (g, lent() ? String ("C0PYC4T") : ! awake ? String ("OFF") : ! out ? String ("- -") : last >= 0 ? MidiMessage::getMidiNoteName (last, true, true, 3) + (n > 1 ? " +" + String (n - 1) : String()) : ch > 0 ? "CH " + String (ch) : String ("MPE"),
             b.getX() + 137, b.getY() + 67, 23.0f, lent() ? HOT() : awake && out ? ON() : LEG().withAlpha (0.4f), 1, Justification::horizontallyCentred, 1.0f);

        /* TIME */
        {
            const auto c = knobC();
            const double ms = shownMs();
            const float v = jlimit (0.0f, 1.0f, (float) ((ms + 20.0) / 120.0)), a = MathConstants<float>::pi * (0.75f + 1.5f * v) + MathConstants<float>::halfPi;
            const bool hov = hover == 0 || drag;
            g.setGradientFill (ColourGradient (Colour (0xff1a2530), c.x - KR * 0.4f, c.y - KR * 0.5f, Colour (0xff05090d), c.x + KR * 0.5f, c.y + KR * 0.6f, true));
            g.fillEllipse (Rectangle<float> (KR * 1.46f, KR * 1.46f).withCentre (c));
            g.setColour (Colours::white.withAlpha (0.09f)); g.drawEllipse (Rectangle<float> (KR * 1.46f, KR * 1.46f).withCentre (c), 1.2f);
            const Line<float> ptr (c.getPointOnCircumference (KR * 0.55f, a), c.getPointOnCircumference (KR * 0.69f, a));
            g.setColour (HOT().withAlpha (0.25f)); g.drawLine (ptr, 8.0f); g.setColour (HOT()); g.drawLine (ptr, 3.2f);
            txt (g, String (ms, 1), c.x, c.y + 6, 15.0f, LEG(), 1, Justification::horizontallyCentred);
            KitView::ring (g, c, KR, v, HOT(), 24, 6.5f, 3377);
            txt (g, "TIME  (MS)", c.x, c.y + KR + 28, 14.0f, hov ? HOT() : LEG(), 0, Justification::horizontallyCentred, 0.8f);
            txt (g, in ? "HOW LATE IT ANSWERS" : "THE NOTES GO OUT", 1426, 558, 12.0f, LEG().withAlpha (0.8f), 0, Justification::horizontallyCentred, 0.4f);
            txt (g, in ? "D4WN MAKES UP FOR IT" : "THIS MUCH LATER", 1426, 578, 12.0f, LEG().withAlpha (0.8f), 0, Justification::horizontallyCentred, 0.4f);
        }
        txt (g, "TIMING", 1126, 416, 12.5f, LEG().withAlpha (0.75f), 0, Justification::left, 0.8f);
        g.setColour (ON().withAlpha (0.18f)); g.fillRect (1126.0f, 424.0f, 430.0f, 1.0f);

        /* its sound in the song: what the button does, or how far it is */
        {
            const bool rec = working() && ! s.externalJob->measures, plug = forPlugin();
            for (int i = 0; i < 2; ++i)
            {
                const auto r = tab (i); const bool me = plug == (i == 1);
                txt (g, i == 0 ? "ITS SOUND IN THE SONG" : "ALL OF IT, FOR A PLUGIN", r.getX() + 6, r.getY() + 18, 15.0f, me ? LEG() : LEG().withAlpha (hover == 60 + i ? 0.85f : 0.45f), 1, Justification::left, 1.5f);
                if (me) { g.setColour (HOT()); g.fillRect (r.getX() + 6, r.getY() + 25, r.getWidth() - 14, 2.0f); }
            }
            const float x = sound() != nullptr ? 766.0f : 398.0f;
            auto two = [&g] (float at, const char* a, const char* b) { txt (g, a, at, 562, 12.5f, LEG().withAlpha (0.85f)); txt (g, b, at, 582, 12.5f, LEG().withAlpha (0.85f)); };
            if (plug && ! rec)
            {
                if (lent()) two (668, "C0PYC4T HAS THE SYNTH AND ITS MIDI PORT NOW.", "DONE GIVES BOTH BACK TO THIS TRACK.");
                else if (! got) two (398, "C0PYC4T PLAYS YOUR SYNTH THROUGH ALL OF ITS KNOBS AND RECORDS IT, SO THAT", "IT CAN BECOME A PLUGIN. FREE. INSTALLED? COME BACK, IT IS FOUND BY ITSELF.");
                else { txt (g, "WHICH SYNTH", 46, 534, 10.5f, LEG().withAlpha (0.75f), 0, Justification::left, 0.8f); two (668, "IT PLAYS YOUR SYNTH THROUGH ALL OF ITS KNOBS,", "RECORDS IT AND PACKS A ZIP FOR THE DISCORD."); }
            }
            else if (rec)
            {
                const Rectangle<float> line (398, 562, 660, 10);
                g.setColour (Colour (0xff10181f)); g.fillRoundedRectangle (line, 5); g.setColour (HOT()); g.fillRoundedRectangle (line.withWidth (jmax (10.0f, line.getWidth() * s.externalJob->progress)), 5);
            }
            else if (sound() != nullptr) { txt (g, "ONE OF THE TWO PLAYS,", x, 562, 12.5f, LEG().withAlpha (0.85f)); txt (g, "THE OTHER ONE IS MUTED", x, 582, 12.5f, LEG().withAlpha (0.85f)); }
            else { txt (g, "AN EXPORT CAN'T HEAR A SYNTH THAT STANDS BESIDE THE COMPUTER.", x, 562, 12.5f, LEG().withAlpha (0.85f)); txt (g, "THIS PLAYS THE SONG ONCE AND KEEPS ITS SOUND ON A TRACK OF ITS OWN.", x, 582, 12.5f, LEG().withAlpha (0.85f)); }
        }
        for (int i = 0; i < (int) chips.size(); ++i)
        {
            auto& c = chips[(size_t) i];
            const bool rec = working() && ! s.externalJob->measures;
            if (! c.shown() || (rec && i > 4 && i < 7)) continue;
            const bool on = c.on(), hov = hover == 100 + i;
            const float pt = size (c);
            if (on)      /* lit from inside: brightest in the middle */
            {
                ColourGradient l (c.colour.interpolatedWith (Colours::white, 0.22f), c.r.getCentreX(), c.r.getCentreY(), c.colour.withMultipliedBrightness (0.72f), c.r.getX(), c.r.getCentreY(), true);
                l.addColour (0.45, c.colour);
                g.setGradientFill (l); g.fillPath (KitView::chamferPath (c.r, 6));
            }
            else KitView::worn (g, KitView::chamferPts (c.r, 6), c.colour.withAlpha (hov ? 0.95f : 0.55f), 1.3f, 5400 + i);
            if (! on) txt (g, c.label(), c.r.getCentreX(), c.r.getCentreY() + pt * 0.38f, pt, LEG(), 1, Justification::horizontallyCentred);
        }
        if (! p->isEnabled()) txt (g, lent() ? "C0PYC4T HAS IT" : "SWITCHED OFF", 1068, 114, 12.5f, HOT(), 1, Justification::right, 0.6f);
    }
};
