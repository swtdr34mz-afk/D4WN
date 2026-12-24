/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* The panel of a NOTE FX in the lower zone, 1600 x 640 like the other ones of D4WN. ARP, SCALE, NOTE ECHO and HUMANIZE:
 * a window that shows what comes out of a chord, and the knobs. T0X1C: its step grid, flat and in its own colours. */
#pragma once
#include "KitView.h"
#include "../NoteFxPlugin.h"

class NoteFxView : public Component, public FileDragAndDropTarget, private Timer, public SettableTooltipClient
{
public:
    NoteFxView (NoteFxPlugin& plug, Session* se) : p (&plug), keep (&plug), s (se), tox (plug.kind == notefx::TOXIC)
    {
        setWantsKeyboardFocus (false);
        build();
        startTimerHz (30);
    }
    void resized() override { cache = {}; dirty = true; }
    void paint (Graphics& g) override
    {
        const float sc = scale();
        const auto off = offset (sc);
        g.fillAll (Colour (0xff030509));
        if (cache.isNull() || cacheScale != sc) renderStill (sc);
        if (dirty || shot.isNull())
        {
            shot = cache.createCopy();
            { Graphics fg (shot); fg.addTransform (AffineTransform::scale (sc)); drawLive (fg); }
            if (! tox) nightPost (shot, sc, grain, { 6, 82, 320, 626 });
            dirty = false;
        }
        g.drawImageAt (shot, (int) off.x, (int) off.y);
        if (const int st = playing(); st >= 0)   /* the step that plays: laid over it, nothing else is drawn again */
        {
            g.addTransform (AffineTransform::scale (sc).translated (off));
            if (tox) { g.setColour (Colours::white.withAlpha (0.20f)); g.fillRoundedRectangle (cell (st, 0).getUnion (cell (st, notefx::numRows - 1)).expanded (3), 8); }
        }
    }

    void mouseDown (const MouseEvent& e) override
    {
        drag = -1; draw = -1;
        const auto q = toDesign (e.position);
        for (int i = 0; i < (int) knobs.size(); ++i)
            if (knobs[(size_t) i].getDistanceFrom (q) < KR * 1.35f)
            {
                if (e.mods.isPopupMenu()) { if (s != nullptr) s->startKnobLearn (p, p->par[i].get()); return; }
                drag = i; dragStart = norm (i); p->par[i]->parameterChangeGestureBegin(); return;
            }
        if (tox && gridArea().contains (q)) { begin(); paintGrid (q, true, e.mods.isPopupMenu()); return; }
        for (auto& c : chips) if (c.r.contains (q)) { begin(); c.click(); redraw(); return; }
    }
    void mouseDrag (const MouseEvent& e) override
    {
        if (drag >= 0) { setNorm (drag, dragStart - (float) e.getDistanceFromDragStartY() / (e.mods.isShiftDown() ? 900.0f : 220.0f)); return; }
        if (draw >= 0) paintGrid (toDesign (e.position), false, erase);
    }
    void mouseUp (const MouseEvent&) override { if (drag >= 0) p->par[drag]->parameterChangeGestureEnd(); drag = draw = -1; redraw(); }
    void mouseDoubleClick (const MouseEvent& e) override
    {
        const auto q = toDesign (e.position);
        for (int i = 0; i < (int) knobs.size(); ++i) if (knobs[(size_t) i].getDistanceFrom (q) < KR * 1.35f) { p->par[i]->setParameter (notefx::knobInfo (p->kind, i).def, sendNotification); redraw(); }
    }
    void mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w) override
    {
        const auto q = toDesign (e.position);
        for (int i = 0; i < (int) knobs.size(); ++i)
            if (knobs[(size_t) i].getDistanceFrom (q) < KR * 1.35f && w.deltaY != 0)
            {
                const auto& k = notefx::knobInfo (p->kind, i);
                const float one = k.step > 0 ? k.step / (k.hi - k.lo) : 0.0f, want = w.deltaY * 0.08f;
                setNorm (i, norm (i) + (std::abs (want) < one ? (want > 0 ? one : -one) : want));
            }
    }
    void mouseMove (const MouseEvent& e) override
    {
        const auto q = toDesign (e.position);
        int h = -1; String tip;
        for (int i = 0; i < (int) knobs.size(); ++i) if (knobs[(size_t) i].getDistanceFrom (q) < KR * 1.35f) { h = i; tip = knobTip (i); }
        for (int i = 0; i < (int) chips.size(); ++i) if (chips[(size_t) i].r.contains (q)) { h = 100 + i; tip = chips[(size_t) i].tip; }
        if (tox && gridArea().contains (q)) { h = 1000; tip = laneTip(); }
        if (h != hover) { hover = h; setTooltip (tip); redraw(); }
    }
    void mouseExit (const MouseEvent&) override { if (hover >= 0) { hover = -1; redraw(); } }

    /* M1CR0: .scl and .kbm files */
    bool isInterestedInFileDrag (const StringArray& f) override { return p->kind == notefx::TUNING && (f.joinIntoString (" ").containsIgnoreCase (".scl") || f.joinIntoString (" ").containsIgnoreCase (".kbm")); }
    void filesDropped (const StringArray& f, int, int) override { for (auto& x : f) if (File (x).hasFileExtension ("scl;kbm")) take (File (x)); }

    /* for the self-test */
    bool testClick (const String& label) { for (auto& c : chips) if (c.label() == label) { begin(); c.click(); redraw(); return true; } return false; }
    void testStep (int st, int row) { begin(); paintGrid (cell (st, row).getCentre(), true, false); draw = -1; }

private:
    enum Lane { NOTES, VEL, GATE, CHANCE, RATCHET, ACCUM, numLanes };
    struct Chip { Rectangle<float> r; std::function<String()> label; String tip; std::function<bool()> on; std::function<void()> click; Colour colour; };
    NoteFxPlugin* p;
    te::Plugin::Ptr keep;
    Session* s;
    const bool tox;
    std::vector<Chip> chips;
    std::vector<Point<float>> knobs;
    Image cache, shot; float cacheScale = 0; bool dirty = true;
    std::vector<uint8> grain;
    int drag = -1, hover = -1, draw = -1, lane = NOTES, seenStep = -2;
    bool drawOn = true, erase = false;
    float dragStart = 0;
    String sig;

    static constexpr float DW = 1600, DH = 640, KR = 44;
    /* T0X1C's own colours */
    static Colour LIME() { return Colour (0xffc6f432); }
    static Colour ORANGE() { return Colour (0xfff58a5f); }
    static Colour VIOLET() { return Colour (0xffb4a4f4); }
    static Colour BLUE() { return Colour (0xff83b4f4); }
    static Colour CREAM() { return Colour (0xffe9d7a0); }
    static Colour PAD() { return Colour (0xff1d1e22); }
    static Colour ON()  { return KitView::ON(); }
    static Colour ACC() { return KitView::ACC(); }
    static Colour LEG() { return KitView::LEG(); }

    float scale() const { return jmax (0.2f, jmin ((float) getWidth() / DW, (float) getHeight() / DH)); }
    Point<float> offset (float sc) const { return { std::round (((float) getWidth() - DW * sc) * 0.5f), std::round (((float) getHeight() - DH * sc) * 0.5f) }; }
    Point<float> toDesign (Point<float> q) const { const float sc = scale(); return (q - offset (sc)) / sc; }
    void redraw() { dirty = true; repaint(); }
    void begin() { p->edit.getUndoManager().beginNewTransaction ("Note fx"); }
    float norm (int i) const { return p->par[i]->getCurrentNormalisedValue(); }
    void setNorm (int i, float v) { p->par[i]->setNormalisedParameter (jlimit (0.0f, 1.0f, v), sendNotification); redraw(); }
    int playing() const { return p->isEnabled() && p->heldNow.load() + (p->get ("free") != 0 ? 1 : 0) > 0 ? p->stepNow.load() : -1; }

    static void txt (Graphics& g, const String& t, float x, float base, float pt, Colour c, int style = 0, Justification j = Justification::left, float spacing = 0.0f)
    {
        auto f = theme::fontPt (pt, style);
        if (spacing > 0) f.setExtraKerningFactor (spacing / jmax (1.0f, f.getHeight()));
        GlyphArrangement ga; ga.addLineOfText (f, t, 0, 0);
        const float w = ga.getBoundingBox (0, -1, true).getRight();
        g.setColour (c);
        ga.draw (g, AffineTransform::translation (j.testFlags (Justification::horizontallyCentred) ? x - w * 0.5f : j.testFlags (Justification::right) ? x - w : x, base));
    }

    /* ------------------------------------------------------------------------------ the parts --- */
    Rectangle<float> window() const { return { 44, 128, 960, 334 }; }
    static Rectangle<float> gridArea() { return { 92, 122, 912, 400 }; }
    static Rectangle<float> cell (int st, int row) { const auto a = gridArea(); const float w = a.getWidth() / 16.0f, h = a.getHeight() / 8.0f; return Rectangle<float> (a.getX() + w * (float) st, a.getY() + h * (float) (notefx::numRows - 1 - row), w, h).reduced (3.0f); }

    void chip (Rectangle<float> r, std::function<String()> label, const String& tip, std::function<bool()> on, std::function<void()> click, Colour c = {}) { chips.push_back ({ r, std::move (label), tip, std::move (on), std::move (click), c }); }
    void chip (Rectangle<float> r, const String& label, const String& tip, std::function<bool()> on, std::function<void()> click, Colour c = {}) { chip (r, std::function<String()> ([label] { return label; }), tip, std::move (on), std::move (click), c); }
    void toggle (Rectangle<float> r, const String& label, const Identifier& id, const String& tip, Colour c = {}) { chip (r, label, tip, [this, id] { return p->get (id) != 0; }, [this, id] { p->put (id, p->get (id) != 0 ? 0 : 1); }, c); }
    void keyChips (float x, float y, float w, Colour c = {})
    {
        chip ({ x, y, w, 36 }, [this] { return keyText(); }, "The key. AUTO takes it from your song: the chord lane and the notes", [] { return false; }, [this] {
            PopupMenu m; m.addItem (1, "AUTO: the song's key", true, p->get ("key") < 0); m.addSeparator();
            for (int i = 0; i < 12; ++i) m.addItem (2 + i, MidiMessage::getMidiNoteName (i, true, false, 3), true, p->get ("key") == i);
            show (m, [this] (int r) { p->put ("key", r - 2); }); }, c);
        chip ({ x, y + 46, w, 36 }, [this] { return p->get ("key") < 0 ? String ("SONG'S SCALE") : String (notefx::scaleName (p->get ("scale"))); }, "The scale", [] { return false; }, [this] {
            PopupMenu m;
            for (int i = 0; i < notefx::numScales; ++i) m.addItem (1 + i, notefx::scaleName (i), true, p->get ("key") >= 0 && p->get ("scale") == i);
            show (m, [this] (int r) { if (p->get ("key") < 0) p->put ("key", p->getSongKey() >= 0 ? p->getSongKey() % 12 : 0); p->put ("scale", r - 1); }); }, c);
    }
    String keyText() const
    {
        const int k = p->get ("key"), song = p->getSongKey();
        if (k >= 0) return "KEY  " + MidiMessage::getMidiNoteName (k, true, false, 3);
        return song < 0 ? String ("KEY  AUTO") : "AUTO  " + MidiMessage::getMidiNoteName (song % 12, true, false, 3) + (song >= 12 ? " MINOR" : " MAJOR");
    }
    void show (PopupMenu& m, std::function<void (int)> f)
    {
        SafePointer<NoteFxView> safe (this);
        m.showMenuAsync (PopupMenu::Options().withMousePosition(), [safe, f] (int r) { if (safe != nullptr && r > 0) { safe->begin(); f (r); safe->redraw(); } });
    }
    void toClip() { if (s != nullptr) if (auto* t = dynamic_cast<te::AudioTrack*> (p->getOwnerTrack())) s->noteFxToClip (*t); }

    void build()
    {
        using namespace notefx;
        auto none = [] { return false; };
        const String clipTip = "Writes what you hear into the clip as normal notes (the selected clip, or all of this track) and switches the NOTE FX off. Undo brings it back";
        if (tox)
        {
            static const char* ln[numLanes] = { "NOTES", "VEL", "GATE", "CHANCE", "RATCHET", "ACCUM" };
            static const char* lt[numLanes] = { "Which note each step plays", "How loud each step is", "How long each step is", "How often each step plays", "How many hits in one step", "The step climbs (or falls) by this every round, and comes back" };
            for (int i = 0; i < numLanes; ++i) chip ({ 92.0f + (float) i * 152.0f, 74, 144, 36 }, ln[i], lt[i], [this, i] { return lane == i; }, [this, i] { lane = i; }, BLUE());
            const float y = 548;
            auto b = [&] (int i, const String& n, const String& tip, std::function<void()> f, Colour c) { chip ({ 92.0f + (float) i * 114.0f, y, 106, 60 }, n, tip, none, std::move (f), c); };
            b (0, "RANDOM", "A new pattern. Again: another one", [this] { p->setSteps (randomSteps ((uint32_t) Random::getSystemRandom().nextInt (1 << 30))); }, VIOLET());
            b (1, "MUTATE", "Changes a few steps of it", [this] { auto x = p->steps(); mutate (x, (uint32_t) Random::getSystemRandom().nextInt (1 << 30)); p->setSteps (x); }, VIOLET());
            b (2, "<", "Everything one step earlier", [this] { move (-1); }, CREAM());
            b (3, ">", "Everything one step later", [this] { move (1); }, CREAM());
            b (4, "CLEAR", "Empty", [this] { p->setSteps ({}); }, Colour (0xffa86a78));
            chip ({ 92.0f + 5 * 114.0f, y, 334, 60 }, "TO CLIP", clipTip, none, [this] { toClip(); }, LIME());
            chip ({ 1044, 74, 168, 36 }, "KEY", "The rows go up the key, from the lowest note you hold", [this] { return p->get ("chord") == 0; }, [this] { p->put ("chord", 0); }, ORANGE());
            chip ({ 1220, 74, 168, 36 }, "CHORD", "The rows are the notes of the chord you hold, then the same an octave up", [this] { return p->get ("chord") != 0; }, [this] { p->put ("chord", 1); }, ORANGE());
            chip ({ 1396, 74, 180, 36 }, std::function<String()> ([this] { return String (dirName (p->get ("choice"))); }), "Which way it walks through the steps. Click: the next one", none, [this] { p->put ("choice", (p->get ("choice") + 1) % numDirs); }, ORANGE());
            for (int i = 0; i < 6; ++i) knobs.push_back ({ 1134.0f + (float) (i % 3) * 176.0f, i < 3 ? 202.0f : 360.0f });
            keyChips (1044, 454, 256, VIOLET());
            toggle ({ 1320, 454, 124, 82 }, "HOLD", "hold", "The keys stay down after you let go, until you play new ones or press STOP", LIME());
            toggle ({ 1452, 454, 124, 82 }, "FREE", "free", "Runs with the song, without a key held", LIME());
            return;
        }
        const int n = p->knobs;
        const float gap = n <= 2 ? 220.0f : 176.0f;
        for (int i = 0; i < n; ++i)
        {
            const int inRow = n <= 3 ? n : n == 4 ? 2 : 3, row = i / inRow, cnt = jmin (inRow, n - row * inRow);
            knobs.push_back ({ 1310.0f + ((float) (i % inRow) - (float) (cnt - 1) * 0.5f) * gap, n <= 3 ? 206.0f : row == 0 ? 178.0f : 330.0f });
        }
        if (p->kind == ARP)
        {
            for (int i = 0; i < numOrders; ++i) chip ({ 44.0f + (float) i * 121.0f, 540, 113, 44 }, orderName (i), "The order of the notes", [this, i] { return p->get ("choice") == i; }, [this, i] { p->put ("choice", i); });
            toggle ({ 1064, 456, 492, 60 }, "HOLD", "hold", "The keys stay down after you let go, until you play new ones or press STOP");
        }
        if (p->kind == SCALE)
        {
            keyChips (44, 524, 300);
            chip ({ 364, 524, 300, 82 }, "TO THE NEAREST", "A wrong note goes to the nearest right one", [this] { return p->get ("choice") == 0; }, [this] { p->put ("choice", 0); });
            chip ({ 684, 524, 300, 82 }, "SILENT", "A wrong note does not play", [this] { return p->get ("choice") == 1; }, [this] { p->put ("choice", 1); });
        }
        if (p->kind == ECHO) keyChips (44, 524, 300);
        if (p->kind == TUNING) { buildTuning(); return; }
        chip ({ 1064, 536, 492, 64 }, "TO CLIP", clipTip, none, [this] { toClip(); });
    }
    /* ------------------------------------------------------------------------------ M1CR0 --- */
    void take (const File& f)
    {
        begin();
        const auto wrong = p->loadFile (f);
        if (s != nullptr) s->say (wrong.isEmpty() ? "M1CR0: " + f.getFileName() : f.getFileName() + ": " + wrong);
        redraw();
    }
    void browse()
    {
        chooser = std::make_unique<FileChooser> ("Load a scale (.scl) or a keyboard map (.kbm)", File::getSpecialLocation (File::userHomeDirectory).getChildFile ("Downloads"), "*.scl;*.kbm");
        SafePointer<NoteFxView> safe (this);
        chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::canSelectMultipleItems, [safe] (const FileChooser& c) { if (safe != nullptr) for (auto& f : c.getResults()) safe->take (f); });
    }
    static String cut (const String& t, int n) { return t.length() > n ? t.substring (0, n - 2).trimEnd() + ".." : t; }
    void buildTuning()
    {
        auto none = [] { return false; };
        chip ({ 44, 524, 300, 82 }, std::function<String()> ([this] { return cut (p->scaleTitle(), 28); }), "The scale: 27 are built in, or your own .scl", none, [this] {
            PopupMenu m, sub; std::string cat; int id = 0;
            const auto now = p->scaleTitle();
            auto flush = [&] { if (sub.getNumItems() > 0) m.addSubMenu (String (cat).toUpperCase(), sub); sub.clear(); };
            for (auto& l : m1cr0::library()) { if (l.category != cat) { flush(); cat = l.category; } const auto n = String::fromUTF8 (l.scale.name.c_str()); sub.addItem (++id, n, true, n == now); }
            flush();
            show (m, [this] (int r) { p->setLibrary (String::fromUTF8 (m1cr0::library()[(size_t) (r - 1)].scale.name.c_str())); }); });
        chip ({ 364, 524, 300, 82 }, "LOAD .SCL / .KBM", "Your own scales. There are thousands in the Scala archive - or drop the files on this panel", none, [this] { browse(); });
        chip ({ 684, 524, 300, 36 }, std::function<String()> ([this] { return p->hasMap() ? String ("ROOT: FROM THE KEY MAP") : "ROOT  " + MidiMessage::getMidiNoteName (p->get ("root"), true, false, 3); }), "The key that plays the first note of the scale", none, [this] {
            PopupMenu m; for (int i = 0; i < 12; ++i) m.addItem (1 + i, MidiMessage::getMidiNoteName (i, true, false, 3), ! p->hasMap(), p->get ("root") == i);
            show (m, [this] (int r) { p->put ("root", r - 1); }); });
        chip ({ 684, 570, 300, 36 }, std::function<String()> ([this] { return p->hasMap() ? "KEY MAP  " + cut (p->state["kbmName"].toString(), 18) + "   X" : String ("NO KEY MAP"); }), "A .kbm says which key plays which note, and the pitch. Click: away with it", [this] { return p->hasMap(); }, [this] { p->state.removeProperty ("kbm", p->getUndoManager()); });
        chip ({ 1064, 322, 238, 56 }, "MPE SYNTH", "Every note is bent on its own channel: chords. The synth has to know MPE", [this] { return p->get ("mono") == 0; }, [this] { p->put ("mono", 0); });
        chip ({ 1318, 322, 238, 56 }, "MONO SYNTH", "One note at a time, for synths without MPE", [this] { return p->get ("mono") != 0; }, [this] { p->put ("mono", 1); });
        chip ({ 1064, 392, 492, 44 }, std::function<String()> ([this] { return p->get ("mono") != 0 ? "BEND RANGE  " + String (p->bendRange()) : String ("BEND RANGE  48  (MPE)"); }), "MONO: the same number as the pitch bend range in the synth", none, [this] {
            if (p->get ("mono") == 0) return;
            PopupMenu m; for (int r : { 1, 2, 3, 4, 5, 7, 12, 24, 48 }) m.addItem (r, String (r) + (r == 1 ? " semitone" : " semitones"), true, r == p->bendRange());
            show (m, [this] (int r) { p->put ("bendRange", r); }); });
    }
    String synthHint() const
    {
        auto* t = dynamic_cast<te::AudioTrack*> (p->getOwnerTrack());
        const String n = t != nullptr ? Session::instrumentName (*t) : String();
        switch (microtune::fits (n.toStdString()))
        {
            case microtune::Fits::NOBEND: return n + " has no pitch bend:|M1CR0 cannot tune it. Take another synth.";
            case microtune::Fits::SWITCH: return n + " can do it:|switch MPE on in the synth itself first.";
            case microtune::Fits::MONO: return p->get ("mono") != 0 ? n + " plays one note at a time here.|Same bend range in the synth, then it is in tune." : n + " has no MPE:|chords will sound wrong. Take MONO SYNTH.";
            default: return p->get ("mono") != 0 ? String ("One note at a time.|Same bend range in the synth, then it is in tune.") : String ("Chords and MPE keyboards work.|If all notes bend together: switch MPE on in the synth.");
        }
    }
    /* two octaves of keys and what they play: how far each one is from the piano */
    void drawTuning (Graphics& g)
    {
        const auto w = window();
        g.setColour (Colour (0xff04090e)); g.fillRect (w);
        const auto t = p->table();
        const double shift = p->detune();
        const float cw = w.getWidth() / 25.0f, mid = w.getY() + 112.0f, half = 74.0f, keysY = w.getY() + 236.0f;
        for (int c : { -50, -25, 0, 25, 50 })
        {
            const float y = mid - (float) c / 50.0f * half;
            g.setColour (ON().withAlpha (c == 0 ? 0.34f : 0.10f)); g.fillRect (w.getX(), y, w.getWidth(), 1.0f);
        }
        const int root = 48 + (p->hasMap() ? 0 : p->get ("root"));
        for (int i = 0; i < 25; ++i)
        {
            const int k = 48 + i;
            const float x = w.getX() + (float) i * cw;
            const bool black = MidiMessage::isMidiNoteBlack (k), down = p->isDown (k), on = t.mapped[(size_t) k];
            const Rectangle<float> key (x + 2, keysY, cw - 4, black ? 46.0f : 62.0f);
            g.setColour (down ? ON() : black ? Colour (0xff101a24) : Colour (0xff2a3947)); g.fillRect (key);
            g.setColour ((i % 12 == (root - 48) % 12 && ! p->hasMap() ? ACC() : ON()).withAlpha (i % 12 == (root - 48) % 12 && ! p->hasMap() ? 0.9f : 0.25f)); g.drawRect (key, 1.2f);
            if (! on) { txt (g, "-", x + cw * 0.5f, mid + 5, 15.0f, LEG().withAlpha (0.4f), 0, Justification::horizontallyCentred); continue; }
            const double sem = t.semitones (k) + shift;
            const int near = std::abs (sem - k) < 0.505 ? k : roundToInt (sem);   /* a quarter tone: the key's own name */
            const float cents = (float) ((sem - near) * 100.0), y = mid - cents / 50.0f * half;
            const Colour col = down ? Colours::white : std::abs (cents) < 0.5f ? ON().withAlpha (0.55f) : ON();
            g.setColour (col.withMultipliedAlpha (0.20f)); g.fillRect (Rectangle<float>::leftTopRightBottom (x + 7, jmin (y, mid), x + cw - 7, jmax (y, mid)));
            g.setColour (col); g.fillRect (x + 6, y - 2.0f, cw - 12, 4.0f);
            if (near >= 0 && near < 128) txt (g, MidiMessage::getMidiNoteName (near, true, false, 3), x + cw * 0.5f, keysY - 28, 13.5f, down ? Colours::white : LEG(), 1, Justification::horizontallyCentred);
            const int c = roundToInt (cents);
            txt (g, c == 0 ? String ("0") : (c > 0 ? "+" : "") + String (c), x + cw * 0.5f, keysY - 10, 11.5f, c == 0 ? LEG().withAlpha (0.5f) : ACC(), 0, Justification::horizontallyCentred);
        }
        const auto sc = p->scale();
        txt (g, cut (String::fromUTF8 (sc.description.c_str()), 110), w.getX() + 14, w.getBottom() - 11, 12.5f, LEG().withAlpha (0.85f), 0);
        txt (g, String (sc.size()) + (sc.size() == 1 ? " NOTE" : " NOTES") + "   KEYS C3 - C5   CENTS", 1004, 114, 11.0f, ACC(), 0, Justification::right);
        StringArray h; h.addTokens (synthHint(), "|", {});
        for (int i = 0; i < h.size(); ++i) txt (g, h[i], 1310, 478.0f + (float) i * 24.0f, 14.0f, i == 0 ? LEG() : LEG().withAlpha (0.7f), i == 0 ? 1 : 0, Justification::horizontallyCentred);
    }
    std::unique_ptr<FileChooser> chooser;

    String knobTip (int i) const
    {
        const String id (notefx::knobInfo (p->kind, i).id);
        const String more = "  |  right-click: LEARN a controller knob";
        const char* t = id == "a4" ? "The concert pitch. 440 is normal" : id == "rate" ? "How fast" : id == "gate" ? "How long each note is" : id == "octaves" ? "How many octaves it climbs" : id == "swing" ? "Every second step comes later. 50: straight"
                      : id == "accent" ? "How much softer the notes between the beats are" : id == "steps" ? "Every note moves up or down, note by note of the key" : id == "octave" ? "Octaves up or down"
                      : id == "time" ? "How long until the note comes back" : id == "repeats" ? "How many times" : id == "fade" ? "How much quieter each time" : id == "pitch" ? "Each repeat goes up or down by this, in the key"
                      : id == "timing" ? "How late a note may come" : id == "velocity" ? "How different the notes' loudness is" : id == "length" ? (p->kind == notefx::TOXIC ? "How many steps, then it starts again" : "Some notes end earlier")
                      : id == "variation" ? "This many steps are not the ones you wrote, others every round" : "How often a note plays";
        return t + more;
    }

    /* ------------------------------------------------------------------------------ the steps --- */
    String laneTip() const
    {
        static const char* t[numLanes] = { "Click: a note, again: gone. Draw across for a line", "Draw: louder up, softer down", "Draw: longer up. Over the middle it runs into the next step", "Draw: how often it plays", "Draw: one to eight hits", "Draw: up climbs, down falls, the middle stays" };
        return t[lane];
    }
    void move (int by) { auto x = p->steps(); notefx::shift (x, by, roundToInt (p->par[1]->getCurrentValue())); p->setSteps (x); }
    float laneValue (const notefx::Step& x) const
    {
        switch (lane) { case VEL: return (float) x.vel / 127.0f; case GATE: return jlimit (0.0f, 1.0f, (float) x.gate / 200.0f); case CHANCE: return (float) x.chance / 100.0f;
                        case RATCHET: return (float) x.ratchet / 8.0f; case ACCUM: return 0.5f + (float) x.accum / 14.0f; default: return 0; }
    }
    static void setLane (notefx::Step& x, int l, float v)
    {
        switch (l) { case VEL: x.vel = jlimit (1, 127, roundToInt (v * 127.0f)); break; case GATE: x.gate = jlimit (5, 200, roundToInt (v * 200.0f)); break; case CHANCE: x.chance = jlimit (0, 100, roundToInt (v * 100.0f)); break;
                     case RATCHET: x.ratchet = jlimit (1, 8, (int) std::ceil (v * 8.0f)); break; case ACCUM: x.accum = jlimit (-7, 7, roundToInt ((v - 0.5f) * 14.0f)); break; default: break; }
    }
    void paintGrid (Point<float> q, bool first, bool right)
    {
        const auto a = gridArea();
        const int st = jlimit (0, 15, (int) ((q.x - a.getX()) / a.getWidth() * 16.0f)), row = jlimit (0, notefx::numRows - 1, notefx::numRows - 1 - (int) ((q.y - a.getY()) / a.getHeight() * 8.0f));
        auto x = p->steps(); const auto was = x;
        auto& c = x[(size_t) st];
        if (first) { erase = right; drawOn = ! (c.on && c.row == row) && ! right; draw = st; }
        if (lane == NOTES) { if (drawOn) { c.on = true; c.row = row; } else if (first || c.on) c.on = false; }
        else { setLane (c, lane, 1.0f - (q.y - a.getY()) / a.getHeight()); if (right) setLane (c, lane, lane == VEL ? 0.79f : lane == GATE ? 0.25f : lane == CHANCE ? 1.0f : lane == RATCHET ? 0.1f : 0.5f); }
        if (! (x == was)) { p->setSteps (x); redraw(); }
    }

    void timerCallback() override
    {
        String now; now << p->getSongKey() << (p->isEnabled() ? "+" : "-") << p->state["steps"].toString() << "/" << p->get ("choice") << "/" << p->get ("key") << "/" << p->get ("scale") << "/" << p->get ("hold") << p->get ("chord") << p->get ("free");
        if (p->kind == notefx::TUNING)
        {
            now << p->scaleTitle() << p->state["scl"].toString().hashCode() << "k" << p->state["kbm"].toString().hashCode() << "r" << p->get ("root") << "m" << p->get ("mono") << "b" << p->bendRange();
            for (int k = 48; k <= 72; ++k) now << (p->isDown (k) ? "1" : "0");
            if (auto* t = dynamic_cast<te::AudioTrack*> (p->getOwnerTrack())) now << Session::instrumentName (*t);
        }
        for (int i = 0; i < p->knobs; ++i) now << "," << roundToInt (norm (i) * 1000);
        if (now != sig) { sig = now; redraw(); }
        const int st = playing();
        if (tox && st != seenStep && isShowing())
        {
            const float sc = scale(); const auto off = offset (sc);
            for (int c : { st, seenStep }) if (c >= 0) repaint ((cell (c, 0).getUnion (cell (c, 7)).expanded (6) * sc + off).getSmallestIntegerContainer());
        }
        seenStep = st;
    }

    /* ------------------------------------------------------------------------------- pictures --- */
    void renderStill (float sc)
    {
        cacheScale = sc; dirty = true;
        const int w = jmax (1, (int) std::ceil (DW * sc)), h = jmax (1, (int) std::ceil (DH * sc));
        cache = Image (Image::RGB, w, h, true, SoftwareImageType());
        Graphics g (cache);
        g.addTransform (AffineTransform::scale (sc));
        if (tox)
        {
            g.fillAll (Colour (0xff050506));
            txt (g, "T0X1C", 92, 56, 40.0f, LIME(), 1);
            txt (g, "D4WN  .  NOTE FX", 262, 42, 13.0f, CREAM(), 1, Justification::left, 2.0f);
            txt (g, "THE SMALL ONE: ONE TRACK, SIXTEEN STEPS", 262, 58, 9.5f, Colours::white.withAlpha (0.5f), 0, Justification::left, 1.0f);
            return;
        }
        g.setGradientFill (ColourGradient (Colour (0xff06101a), 0, 0, Colour (0xff030509), 0, DH, false));
        g.fillRect (0.0f, 0.0f, DW, DH);
        int seed = 1700;
        auto section = [&] (Rectangle<float> r, const char* n) {
            g.setColour (Colour (0xff03070b).withAlpha (0.84f)); g.fillPath (KitView::chamferPath (r, 14));
            KitView::worn (g, KitView::chamferPts (r, 14), ON().withAlpha (0.5f), 1.6f, ++seed);
            g.setColour (ACC()); g.fillRect (r.getX(), r.getY(), 6.0f, 24.0f);
            txt (g, n, r.getX() + 16, r.getY() + 20, 15.0f, LEG(), 1, Justification::left, 1.5f); };
        const bool low = p->kind != notefx::HUMAN;
        section ({ 24, 94, 1000, low ? 384.0f : 524.0f }, p->kind == notefx::TUNING ? "WHAT THE KEYS PLAY" : "WHAT COMES OUT");
        if (low) section ({ 24, 490, 1000, 128 }, p->kind == notefx::ARP ? "ORDER" : p->kind == notefx::SCALE ? "KEY  /  WRONG NOTES" : p->kind == notefx::TUNING ? "SCALE  /  ROOT" : "KEY OF THE REPEATS");
        section ({ 1044, 94, 532, 524 }, "SETTINGS");
        {
            GlyphArrangement ga; ga.addLineOfText (theme::fontPt (46.0f, 1), notefx::kindName (p->kind), 26.0f, 66.0f);
            Path lp; ga.createPath (lp);
            ColourGradient cg (Colours::white, 0, 28, Colour (0xffa8e8ff), 0, 68, false);
            cg.addColour (0.48, Colour (0xffb8b8cc)); cg.addColour (0.52, Colour (0xff33404d));
            g.setGradientFill (cg); g.fillPath (lp);
            g.setColour (ACC()); g.strokePath (lp, PathStrokeType (1.3f));
            const float x = lp.getBounds().getRight() + 26.0f;
            txt (g, "D4WN  .  NOTE FX", x, 44, 14.0f, ACC(), 1, Justification::left, 3.0f);
            txt (g, "BEFORE THE INSTRUMENT", x, 64, 10.0f, LEG(), 0, Justification::left, 2.0f);
        }
        grain = nightGrain (w, h, 0.3f);
    }

    void drawLive (Graphics& g)
    {
        if (tox) drawGrid (g); else if (p->kind == notefx::TUNING) drawTuning (g); else drawWindow (g);
        for (int i = 0; i < (int) knobs.size(); ++i) drawKnob (g, i);
        for (int i = 0; i < (int) chips.size(); ++i)
        {
            auto& c = chips[(size_t) i];
            const bool on = c.on(), hov = hover == 100 + i;
            const String t = c.label();
            const float pt = c.r.getHeight() > 50 ? 15.0f : t.length() > 9 && c.r.getWidth() < 150 ? 10.5f : 12.5f;
            if (tox)
            {
                /* flat keys with the word at the bottom right, as on the big one; a button that is no switch is lit all the time */
                const bool key = c.r.getHeight() > 50 && c.colour != LIME();
                const bool full = on || t == "TO CLIP" || key;
                g.setColour (full ? c.colour.withMultipliedBrightness (key ? (hov ? 0.72f : 0.6f) : hov ? 1.0f : 0.94f) : hov ? PAD().brighter (0.12f) : PAD());
                g.fillRoundedRectangle (c.r, 7);
                txt (g, t, c.r.getRight() - 12, c.r.getHeight() > 50 ? c.r.getBottom() - 13 : c.r.getCentreY() + pt * 0.38f, pt, full ? Colours::black : c.colour, 1, Justification::right);
                continue;
            }
            if (on) { g.setColour (ON()); g.fillPath (KitView::chamferPath (c.r, 6)); }
            else KitView::worn (g, KitView::chamferPts (c.r, 6), (t == "TO CLIP" ? ACC() : ON()).withAlpha (hov ? 0.85f : t == "TO CLIP" ? 0.6f : 0.36f), 1.2f, 5200 + i);
            txt (g, t, c.r.getCentreX(), c.r.getCentreY() + pt * 0.38f, pt, on ? Colours::black : LEG(), on ? 1 : 0, Justification::horizontallyCentred);
        }
        if (! p->isEnabled()) txt (g, "SWITCHED OFF", tox ? 1004.0f : 1008.0f, tox ? 56.0f : p->kind == notefx::TUNING ? 84.0f : 114.0f, 12.0f, tox ? ORANGE() : ACC(), 1, Justification::right, 0.6f);
    }

    void drawKnob (Graphics& g, int i)
    {
        const auto c = knobs[(size_t) i];
        const float v = norm (i);
        const Colour col = tox ? (i == 5 ? VIOLET() : ORANGE()) : i % 2 == 1 ? ACC() : ON();
        const bool hov = hover == i || drag == i;
        const float a = MathConstants<float>::pi * (0.75f + 1.5f * v) + MathConstants<float>::halfPi;
        const String t = p->par[i]->getCurrentValueAsString();
        if (tox)
        {
            /* flat: a dark disc, a clean arc */
            g.setColour (hov ? PAD().brighter (0.10f) : PAD()); g.fillEllipse (Rectangle<float> (KR * 1.55f, KR * 1.55f).withCentre (c));
            const float a0 = MathConstants<float>::pi * 1.25f, a1 = MathConstants<float>::pi * 2.75f;
            Path tr; tr.addCentredArc (c.x, c.y, KR, KR, 0, a0, a1, true); g.setColour (Colour (0xff2b2d33)); g.strokePath (tr, PathStrokeType (7, PathStrokeType::curved, PathStrokeType::rounded));
            Path ar; ar.addCentredArc (c.x, c.y, KR, KR, 0, a0, a0 + (a1 - a0) * jmax (0.004f, v), true); g.setColour (col); g.strokePath (ar, PathStrokeType (7, PathStrokeType::curved, PathStrokeType::rounded));
            txt (g, t, c.x, c.y + 6, t.length() > 5 ? 13.0f : 16.0f, Colours::white, 1, Justification::horizontallyCentred);
            txt (g, notefx::knobInfo (p->kind, i).name, c.x, c.y + KR + 22, 12.5f, hov ? col : Colours::white.withAlpha (0.72f), 0, Justification::horizontallyCentred, 0.6f);
            return;
        }
        const float cr = KR * 1.46f;
        ColourGradient cap (Colour (0xff1a2530), c.x - KR * 0.4f, c.y - KR * 0.5f, Colour (0xff05090d), c.x + KR * 0.5f, c.y + KR * 0.6f, true);
        g.setGradientFill (cap); g.fillEllipse (Rectangle<float> (cr, cr).withCentre (c));
        g.setColour (Colours::white.withAlpha (0.09f)); g.drawEllipse (Rectangle<float> (cr, cr).withCentre (c), 1.2f);
        const Line<float> ptr (c.getPointOnCircumference (KR * 0.55f, a), c.getPointOnCircumference (KR * 0.69f, a));
        g.setColour (col.withAlpha (0.25f)); g.drawLine (ptr, 8.0f); g.setColour (col); g.drawLine (ptr, 3.2f);
        txt (g, t, c.x, c.y + 5, t.length() > 5 ? 11.0f : 13.5f, LEG(), 1, Justification::horizontallyCentred);
        KitView::ring (g, c, KR, v, col, 24, 6.5f, 900 + i);
        txt (g, notefx::knobInfo (p->kind, i).name, c.x, c.y + KR + 28, 14.0f, hov ? col : LEG(), 0, Justification::horizontallyCentred, 0.8f);
    }

    /* what these settings make of a chord: the keys faint, what the instrument gets bright */
    void drawWindow (Graphics& g)
    {
        auto w = window(); if (p->kind == notefx::HUMAN) w.setHeight (468);
        g.setColour (Colour (0xff04090e)); g.fillRect (w);
        const auto st = p->settings();
        const int song = st.key >= 0 ? st.key : p->getSongKey() >= 0 ? p->getSongKey() % 12 : 0;
        const bool minor = st.key >= 0 ? st.scale != 0 : p->getSongKey() < 0 || p->getSongKey() >= 12;
        std::vector<notefx::Note> in;
        const int r = 48 + song;
        if (p->kind == notefx::ARP) for (int c = 0; c < 2; ++c) for (int n : { 0, minor ? 3 : 4, 7 }) in.push_back ({ (double) c * 4, 4, r + n + (c == 1 ? (minor ? -4 : 5) : 0), 100 });
        else if (p->kind == notefx::SCALE) for (int i = 0; i < 16; ++i) in.push_back ({ i * 0.5, 0.42, r + (i < 13 ? i : 24 - i), 100 });
        else if (p->kind == notefx::ECHO) { static const int m[4] = { 0, 7, 3, 10 }; for (int i = 0; i < 4; ++i) in.push_back ({ i * 2.0, 0.22, r + m[i], 110 }); }
        else for (int i = 0; i < 32; ++i) { static const int m[8] = { 0, 7, 3, 7, 10, 7, 3, 12 }; in.push_back ({ i * 0.25, 0.2, r + m[i % 8], 96 }); }
        const auto made = notefx::renderNotes ({ st }, in, 0, 8, songBpm().load());
        int lo = 127, hi = 0;
        for (const std::vector<notefx::Note>* v : { (const std::vector<notefx::Note>*) &in, &made }) for (auto& n : *v) { lo = jmin (lo, n.note); hi = jmax (hi, n.note); }
        lo -= 2; hi += 2; if (hi - lo < 18) { const int more = 18 - (hi - lo); lo -= more / 2; hi += more - more / 2; }
        const float row = w.getHeight() / (float) (hi - lo + 1), bw = w.getWidth() / 8.0f;
        auto at = [&] (const notefx::Note& n) { return Rectangle<float> (w.getX() + (float) n.start * bw, w.getBottom() - (float) (n.note - lo + 1) * row, jmax (3.0f, (float) n.len * bw - 1.5f), row).reduced (0, jmin (2.0f, row * 0.12f)); };
        for (int i = 0; i <= 16; ++i) { g.setColour (ON().withAlpha (i % 8 == 0 ? 0.28f : i % 2 == 0 ? 0.12f : 0.05f)); g.fillRect (w.getX() + (float) i * bw * 0.5f, w.getY(), 1.0f, w.getHeight()); }
        if (p->kind == notefx::SCALE && (st.key >= 0 || p->getSongKey() >= 0))
        {
            const notefx::Map m (song, notefx::scaleMask (st.key >= 0 ? st.scale : minor ? 1 : 0));
            for (int n = lo; n <= hi; ++n) if (m.has (n)) { g.setColour (ON().withAlpha (((n - song) % 12 + 12) % 12 == 0 ? 0.11f : 0.05f)); g.fillRect (w.getX(), w.getBottom() - (float) (n - lo + 1) * row, w.getWidth(), row); }
        }
        Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (w.getSmallestIntegerContainer());
        for (auto& n : in) { const auto b = at (n); g.setColour (ACC().withAlpha (0.10f)); g.fillRect (b); g.setColour (ACC().withAlpha (0.55f)); g.drawRect (b, 1.2f); }
        for (auto& n : made)
        {
            const auto b = at (n); const float v = 0.25f + 0.75f * (float) n.vel / 127.0f;
            g.setColour (ON().withAlpha (0.16f * v)); g.fillRect (b.expanded (3));
            g.setColour (ON().withAlpha (v)); g.fillRect (b);
        }
        txt (g, "KEYS", 900, 114, 11.0f, ACC(), 0, Justification::right); txt (g, "NOTES", 960, 114, 11.0f, ON(), 0, Justification::right);
    }

    void drawGrid (Graphics& g)
    {
        const auto x = p->steps();
        const int len = roundToInt (p->par[1]->getCurrentValue());
        for (int st = 0; st < 16; ++st)
        {
            const auto& c = x[(size_t) st];
            const float dim = st < len ? 1.0f : 0.35f;
            for (int row = 0; row < 8; ++row)
            {
                const auto r = cell (st, row);
                if (lane == NOTES)
                {
                    const bool on = c.on && c.row == row;
                    g.setColour ((on ? ORANGE().withMultipliedBrightness (0.55f + 0.45f * (float) c.vel / 127.0f) : st % 4 == 0 ? PAD().brighter (0.07f) : PAD()).withMultipliedAlpha (dim));
                    g.fillRoundedRectangle (r, 6);
                    if (on)
                    {
                        /* the step's details, small: hits as marks, chance and climb as words */
                        g.setColour (Colours::black.withAlpha (0.72f));
                        if (c.ratchet > 1) for (int k = 0; k < c.ratchet; ++k) g.fillRect (r.getX() + 6 + (float) k * (r.getWidth() - 12) / (float) c.ratchet, r.getBottom() - 9, (r.getWidth() - 12) / (float) c.ratchet - 2.0f, 4.0f);
                        String t; if (c.chance < 100) t = String (c.chance) + "%"; else if (c.accum != 0) t = (c.accum > 0 ? "+" : "") + String (c.accum);
                        if (t.isNotEmpty()) txt (g, t, r.getCentreX(), r.getY() + 21, 12.0f, Colours::black, 0, Justification::horizontallyCentred);
                    }
                }
                else { g.setColour (PAD().withMultipliedAlpha (0.6f * dim)); g.fillRoundedRectangle (r, 6); }
            }
            if (lane != NOTES)
            {
                const auto col = cell (st, 0).getUnion (cell (st, 7));
                const float v = laneValue (c);
                auto bar = col;
                if (lane == ACCUM) bar = v >= 0.5f ? col.withTop (col.getBottom() - col.getHeight() * v).withBottom (col.getCentreY() + 3) : col.withTop (col.getCentreY() - 3).withBottom (col.getBottom() - col.getHeight() * v);
                else bar = col.withTop (col.getBottom() - jmax (5.0f, col.getHeight() * v));
                g.setColour ((c.on ? BLUE() : Colour (0xff4a4d55)).withMultipliedAlpha (dim)); g.fillRoundedRectangle (bar, 6);
                const String t = lane == VEL ? String (c.vel) : lane == GATE ? String (c.gate) : lane == CHANCE ? String (c.chance) : lane == RATCHET ? "x" + String (c.ratchet) : (c.accum > 0 ? "+" : "") + String (c.accum);
                txt (g, t, col.getCentreX(), col.getBottom() - 10, 12.0f, c.on && (lane != ACCUM || c.accum < -5) ? Colours::black : Colours::white.withAlpha (0.8f * dim), 1, Justification::horizontallyCentred);
            }
        }
        if (lane == NOTES)
            for (int row = 0; row < 8; ++row) txt (g, String (row + 1), 78, cell (0, row).getCentreY() + 5, 13.0f, Colours::white.withAlpha (row == 0 ? 0.9f : 0.5f), 1, Justification::right);
    }
};
