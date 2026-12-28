/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* What sits on a track, in the inspector: the instrument on top, its effects under it in the order the sound runs
 * through them. A click opens one big in the lower zone (what is open is lit), the dot switches it, dragging a row moves
 * it, + EFFECT or a drag from the shelf on the right adds one. The effect you clicked last shows four knobs. */
#pragma once
#include "Theme.h"
#include "../Session.h"

/* an effect dragged from the shelf on the right ("fx:..."), or nothing (TrackView.cpp) */
const PluginDescription* draggedEffect (Session&, const String& dragId);
void openPluginWindow (te::Plugin&);
void openNew (te::Plugin*);

/* one line: a name, a thin bar, its value */
class SlimBar : public Component, public SettableTooltipClient
{
public:
    std::function<float()> get;
    std::function<void (float)> set;
    std::function<String()> text;
    std::function<void()> onRightClick;
    String label;
    float resetTo = 0;
    bool bipolar = false;
    void paint (Graphics& g) override
    {
        using namespace theme;
        const auto r = getLocalBounds().toFloat();
        print (g, label, r.withWidth (58), Justification::centredLeft, 10.5f, isMouseOverOrDragging() ? TEXT : TEXT.withAlpha (0.75f));
        const auto b = bar();
        const float v = get ? jlimit (0.0f, 1.0f, get()) : 0.0f;
        g.setColour (theme::dark (0xff1a2127)); g.fillRoundedRectangle (b, 2);
        g.setColour (GLOW);
        if (bipolar)
        {
            const float c = b.getCentreX(), x = b.getX() + b.getWidth() * v;
            g.fillRoundedRectangle (Rectangle<float>::leftTopRightBottom (jmin (c, x), b.getY(), jmax (c, x), b.getBottom()).expanded (std::abs (c - x) < 1.5f ? 1.5f : 0.0f, 0), 2);
        }
        else if (v > 0.001f) g.fillRoundedRectangle (b.withWidth (jmax (3.0f, b.getWidth() * v)), 2);
        const float x = b.getX() + b.getWidth() * v;
        if (isMouseOverOrDragging()) { g.setColour (Colours::white); g.fillRoundedRectangle (x - 1.5f, b.getCentreY() - 6, 3, 12, 1.5f); }
        print (g, text ? text() : String(), r.withTrimmedLeft (r.getWidth() - 46), Justification::centredRight, 10.0f, DIM);
    }
    void mouseEnter (const MouseEvent&) override { repaint(); }
    void mouseExit (const MouseEvent&) override { repaint(); }
    void mouseDown (const MouseEvent& e) override { if (e.mods.isPopupMenu()) { if (onRightClick) onRightClick(); return; } start = get ? get() : 0; }
    void mouseDrag (const MouseEvent& e) override
    {
        if (e.mods.isPopupMenu() || ! set) return;
        set (jlimit (0.0f, 1.0f, start + (float) e.getDistanceFromDragStartX() / bar().getWidth() * (e.mods.isShiftDown() ? 0.2f : 1.0f)));
        repaint();
    }
    void mouseDoubleClick (const MouseEvent&) override { if (set) set (resetTo); repaint(); }
    void mouseWheelMove (const MouseEvent&, const MouseWheelDetails& w) override { if (get && set) set (jlimit (0.0f, 1.0f, get() + w.deltaY * 0.1f)); repaint(); }
private:
    float start = 0;
    Rectangle<float> bar() const { return getLocalBounds().toFloat().withTrimmedLeft (60).withTrimmedRight (50).withSizeKeepingCentre ((float) getWidth() - 110, 4); }
};

class DeviceList : public Component, public SettableTooltipClient
{
public:
    explicit DeviceList (Session& se) : s (se)
    {
        for (int i = 0; i < 4; ++i) addChildComponent (knobs.add (new ArtKnob (30.0f, (uint32) (900 + i * 13))));
        for (auto* b : { &prev, &nextB }) { addChildComponent (b); b->textHeight = 9.0f; }
        prev.onClick = [this] { page = jmax (0, page - 1); bind(); };
        nextB.onClick = [this] { ++page; bind(); };
    }
    std::function<te::AudioTrack*()> track;    /* whose devices */
    std::function<te::Plugin*()> openNow;      /* the one that is open in the lower zone */
    std::function<void()> onAddEffect, onEditKit, onHeight;
    std::function<void (Component&)> onQuickFx;

    void forget() { rows.clear(); notes.clear(); openId = {}; sig = "-"; bind(); }   /* the song is about to be replaced */

    /* called by the inspector, a few times a second */
    void update()
    {
        auto* t = target();
        auto* o = openNow ? openNow() : nullptr;
        String now = t != nullptr ? t->itemID.toString() : String();
        if (t != nullptr) for (auto* p : t->pluginList.getPlugins()) if (shown (*p) || dynamic_cast<NoteFxPlugin*> (p) != nullptr) now << "|" << p->itemID.toString() << (p->isEnabled() ? "" : "x");
        if (t != nullptr && s.takesNoteFx (*t)) now << "n";
        if (o != lastOpen) { lastOpen = o; if (o != nullptr && ! o->isSynth()) openId = o->itemID; page = 0; now << "!"; }
        String m; for (auto& r : rows) m << match::words (*r.p) << "|";
        if (m != matchSig) { matchSig = m; repaint(); }
        if (now != sig) { sig = now; rebuild(); }
    }
    int wantedHeight() const { return bottom; }

    /* ------------------------------------------------------------------------- an effect in the air --- */
    void dragOver (Point<int> at) { const int to = gapAt (at.y); if (to != dropGap) { dropGap = to; repaint(); } }
    void dragGone() { if (dropGap >= 0) { dropGap = -1; repaint(); } }
    void dropped (const String& id, Point<int> at)
    {
        const int to = gapAt (at.y);
        dragGone();
        auto* t = target();
        if (auto* d = draggedEffect (s, id); t != nullptr && d != nullptr) openNew (s.addEffect (*t, PluginDescription (*d), before (to)));
        update();
    }
    int gapY (int fx) const { return fx < numFx() ? rows[firstFx() + (size_t) fx].r.getY() : addRow.getY(); }   /* where effect number fx begins */

    void paint (Graphics& g) override
    {
        using namespace theme;
        if (target() == nullptr) return;
        auto* open = openNow ? openNow() : nullptr;
        paintNotes (g, open);
        if (firstFx() > 0) print (g, "INSTRUMENT", Rectangle<float> (0, (float) instHead, (float) getWidth(), 14), Justification::centredLeft, 9.5f, DIM);
        print (g, "EFFECTS", Rectangle<float> (0, (float) fxHead, 80, 14), Justification::centredLeft, 9.5f, DIM);
        print (g, "QUICK FX", quick().toFloat(), Justification::centredRight, 9.5f, hot == hotQuick ? TEXT : GLOW.withAlpha (0.85f));
        for (int i = 0; i < (int) rows.size(); ++i)
        {
            auto& w = rows[(size_t) i];
            const bool inst = w.p->isSynth(), lit = w.p.get() == open, on = w.p->isEnabled(), big = i == wide(), lifted = i == moving;
            const auto r = w.r.toFloat().reduced (0.5f);
            if (lit) { g.setColour (GLOW.withAlpha (0.08f)); g.fillRoundedRectangle (r.expanded (2), 7); }
            g.setColour (lit ? theme::dark (0xff062029) : WELL); g.fillRoundedRectangle (r, 5);
            if (hot == i || lifted) { g.setColour (GLOW.withAlpha (lifted ? 0.18f : 0.05f)); g.fillRoundedRectangle (r, 5); }
            g.setColour (lit ? GLOW : big ? GLOW.withAlpha (0.45f) : LINE_HI); g.drawRoundedRectangle (r, 5, 1);
            const float h = inst ? 40.0f : 30.0f, cy = r.getY() + h * 0.5f;
            if (on) { g.setColour (GLOW.withAlpha (0.25f)); g.fillEllipse (Rectangle<float> (14, 14).withCentre ({ 14, cy })); g.setColour (GLOW); g.fillEllipse (Rectangle<float> (8, 8).withCentre ({ 14, cy })); }
            else { g.setColour (DIM); g.drawEllipse (Rectangle<float> (7, 7).withCentre ({ 14, cy }), 1.3f); }
            const String more = inst ? preset (*w.p) : on ? (match::isOn (*w.p) ? "MATCH " + match::words (*w.p) : String()) : String ("off");
            const float moreW = more.isEmpty() ? 0.0f : jmin (90.0f, GlyphArrangement::getStringWidth (font (10.0f), more) + 6.0f), right = r.getRight() - (inst ? 10.0f : 26.0f);
            print (g, name (*w.p), Rectangle<float> (28, r.getY(), right - moreW - 30, h), Justification::centredLeft, inst ? 15.0f : 12.5f, on ? TEXT : DIM);
            if (more.isNotEmpty()) print (g, more, Rectangle<float> (right - moreW, r.getY(), moreW, h), Justification::centredRight, 10.0f, DIM);
            if (! inst)   /* the grip */
            {
                g.setColour (lit || hot == i ? GLOW.withAlpha (0.8f) : DIM.withAlpha (0.55f));
                for (int k = 0; k < 6; ++k) g.fillEllipse (r.getRight() - 16.0f + (float) (k % 2) * 4.5f, cy - 6.0f + (float) (k / 2) * 4.5f, 2, 2);
            }
        }
        for (int i = 0; i < knobs.size(); ++i)
            if (knobs[i]->isVisible()) { auto k = knobs[i]->getBounds().toFloat(); print (g, labels[i], k.withY (k.getBottom() + 1).withHeight (11).expanded (9, 0), Justification::centred, 8.5f, DIM); }
        /* + EFFECT */
        {
            const auto r = addRow.toFloat().reduced (0.5f);
            Path p; p.addRoundedRectangle (r, 5);
            Path d; const float dash[2] = { 4, 3 };
            PathStrokeType (1.0f).createDashedStroke (d, p, dash, 2);
            g.setColour (GLOW.withAlpha (hot == hotAdd ? 0.9f : 0.35f)); g.fillPath (d);
            print (g, "+  EFFECT", r.withTrimmedLeft (10), Justification::centredLeft, 12.0f, GLOW);
            print (g, "or drag one here", r.withTrimmedRight (10), Justification::centredRight, 9.5f, DIM);
        }
        if (dropGap >= 0)
        {
            const bool end = dropGap >= numFx();
            const float y = (float) gapY (dropGap) - 2.0f;
            if (end && moving < 0) { g.setColour (GLOW.withAlpha (0.16f)); g.fillRoundedRectangle (addRow.toFloat(), 5); g.setColour (GLOW); g.drawRoundedRectangle (addRow.toFloat().reduced (1), 5, 2); }
            else { g.setColour (GLOW.withAlpha (0.25f)); g.fillRoundedRectangle (0, y - 4, (float) getWidth(), 8, 4); g.setColour (GLOW); g.fillRoundedRectangle (0, y - 1.5f, (float) getWidth(), 3, 1.5f); }
        }
    }

    void mouseDown (const MouseEvent& e) override
    {
        pressed = -1; moving = -1; notePressed = -1; noteGap = -1;
        if (noteDown (e)) return;
        if (quick().contains (e.getPosition()) && target() != nullptr) { if (onQuickFx) onQuickFx (*this); return; }
        if (addRow.contains (e.getPosition()) && target() != nullptr) { if (onAddEffect) onAddEffect(); return; }
        const int i = rowAt (e.getPosition());
        if (i < 0) return;
        auto p = rows[(size_t) i].p;
        if (e.mods.isPopupMenu()) { menu (p); return; }
        if (e.x < 26) { p->setEnabled (! p->isEnabled()); repaint(); return; }
        if (p->isSynth())
            if (auto* fa = dynamic_cast<FourAmPlugin*> (p.get()); fa != nullptr && e.x > getWidth() - 76) { fa->presetMenu (this); return; }
        pressed = i;
    }
    void mouseDrag (const MouseEvent& e) override
    {
        if (notePressed >= 0) { if (std::abs (e.getDistanceFromDragStartY()) >= 5) { noteGap = noteGapAt (e.y); setMouseCursor (MouseCursor::DraggingHandCursor); repaint(); } return; }
        if (pressed < 0 || pressed >= (int) rows.size() || rows[(size_t) pressed].p->isSynth() || std::abs (e.getDistanceFromDragStartY()) < 5) return;
        moving = pressed;
        setMouseCursor (MouseCursor::DraggingHandCursor);
        dragOver (e.getPosition());
        if (auto* v = findParentComponentOfClass<Viewport>()) { const auto q = v->getLocalPoint (this, e.getPosition()); v->autoScroll (q.x, q.y, 24, 8); }
        repaint();
    }
    void mouseUp (const MouseEvent& e) override
    {
        if (notePressed >= 0) { noteUp(); return; }
        const int i = pressed, m = moving;
        pressed = moving = -1;
        setMouseCursor (MouseCursor::NormalCursor);
        if (m >= 0) { const int to = gapAt (e.y); dragGone(); moveTo (m, to); return; }
        if (i >= 0 && i < (int) rows.size()) openRow (i);
    }
    void mouseMove (const MouseEvent& e) override
    {
        const int h = noteAdd().contains (e.getPosition()) ? (int) hotNoteAdd : noteClip().contains (e.getPosition()) ? (int) hotNoteClip : noteAt (e.getPosition()) >= 0 ? (int) hotNote + noteAt (e.getPosition())
                    : quick().contains (e.getPosition()) ? (int) hotQuick : addRow.contains (e.getPosition()) ? (int) hotAdd : rowAt (e.getPosition());
        if (h == hot) return;
        hot = h;
        setTooltip (h == hotNoteAdd ? "NOTE FX sit in front of the instrument and change the notes: ARP, SCALE, NOTE ECHO, HUMANIZE, T0X1C, M1CR0" : h == hotNoteClip ? "Writes what the NOTE FX play into the clip as normal notes and switches them off. Undo brings it back"
                    : h >= hotNote ? "Click: open it below  |  the dot: on / off  |  drag it up or down: another order  |  right-click: more"
                    : h == hotQuick ? "One click: duck, space, echo, dirt, low cut" : h == hotAdd ? "Add an effect at the end - or drag one from EFFECTS on the right to where you want it"
                    : h >= 0 && h < (int) rows.size() && rows[(size_t) h].p->isSynth() ? "Click: open it below  |  the dot: on / off  |  right-click: more"
                    : h >= 0 ? "Click: open it below  |  the dot: on / off  |  drag it up or down: another place in the chain  |  right-click: more" : "");
        repaint();
    }
    void mouseExit (const MouseEvent&) override { hot = -1; repaint(); }
    void resized() override { place(); }

    /* ---------------------------------------------------------------------- what a hand does (tests too) --- */
    void openRow (int i)
    {
        auto p = rows[(size_t) i].p;
        const bool already = openNow && openNow() == p.get();
        if (p->isSynth()) openId = {};
        else openId = already && openId == p->itemID ? te::EditItemID() : p->itemID;   /* once more: its knobs fold in */
        page = 0;
        rebuild();
        if (already) return;
        if (dynamic_cast<KitPlugin*> (p.get()) != nullptr) { if (onEditKit) onEditKit(); }
        else openPluginWindow (*p);
    }
    void moveTo (int row, int gap)   /* before effect number gap (numFx(): to the end) */
    {
        auto* t = target();
        if (t == nullptr || row < 0 || row >= (int) rows.size()) return;
        const int me = row - (int) firstFx();
        if (gap == me || gap == me + 1) return;   /* where it is */
        auto p = rows[(size_t) row].p;
        te::Plugin* b = before (gap);
        s.edit->getUndoManager().beginNewTransaction ("Move effect");
        p->removeFromParent();
        t->pluginList.insertPlugin (p, b != nullptr ? t->pluginList.indexOf (b) : -1, nullptr);
        s.changed();
        update();
    }
    int numRows() const { return (int) rows.size(); }
    int numFx() const { return (int) (rows.size() - firstFx()); }
    size_t firstFx() const { size_t n = 0; while (n < rows.size() && rows[n].p->isSynth()) ++n; return n; }
    te::Plugin* rowPlugin (int i) const { return rows[(size_t) i].p.get(); }
    Point<int> rowPoint (int i) const { return rows[(size_t) i].r.getPosition() + Point<int> (60, 14); }
    int shownKnobs() const { int n = 0; for (auto* k : knobs) n += k->isVisible() ? 1 : 0; return n; }

private:
    Session& s;
    struct Row { te::Plugin::Ptr p; Rectangle<int> r; };
    std::vector<Row> rows;
    Rectangle<int> addRow;
    int fxHead = 0, bottom = 60, hot = -1, pressed = -1, moving = -1, dropGap = -1, page = 0;
    enum { hotAdd = 1000, hotQuick = 1001, hotNoteAdd = 1002, hotNoteClip = 1003, hotNote = 2000 };
    te::EditItemID openId;           /* the effect whose knobs are out */
    te::Plugin* lastOpen = nullptr;  /* (only compared) */
    String sig, matchSig;
    OwnedArray<ArtKnob> knobs;
    StringArray labels;
    CapButton prev { "<", 951 }, nextB { ">", 952 };

    /* ------------------------------------------------------------------------------------ NOTE FX --- */
    std::vector<Row> notes;
    bool takesNotes = false;
    int instHead = 0, notePressed = -1, noteGap = -1;
    Rectangle<int> noteAdd() const { return takesNotes ? Rectangle<int> (getWidth() - 44, -3, 44, 20) : Rectangle<int>(); }
    Rectangle<int> noteClip() const { return takesNotes && ! notes.empty() ? Rectangle<int> (getWidth() - 112, -3, 62, 20) : Rectangle<int>(); }
    int noteAt (Point<int> q) const { for (int i = 0; i < (int) notes.size(); ++i) if (notes[(size_t) i].r.contains (q)) return i; return -1; }
    int noteGapAt (int y) const { for (int i = 0; i < (int) notes.size(); ++i) if (y < notes[(size_t) i].r.getCentreY()) return i; return (int) notes.size(); }
    void paintNotes (Graphics& g, te::Plugin* open)
    {
        using namespace theme;
        if (! takesNotes) return;
        print (g, "NOTE FX", Rectangle<float> (0, 0, 80, 14), Justification::centredLeft, 9.5f, DIM);
        print (g, "+ ADD", noteAdd().toFloat(), Justification::centredRight, 9.5f, hot == hotNoteAdd ? TEXT : GLOW.withAlpha (0.85f));
        if (! notes.empty()) print (g, "TO CLIP", noteClip().toFloat(), Justification::centredRight, 9.5f, hot == hotNoteClip ? TEXT : Colour (0xffffb454).withAlpha (0.9f));
        for (int i = 0; i < (int) notes.size(); ++i)
        {
            auto& w = notes[(size_t) i];
            const bool lit = w.p.get() == open, on = w.p->isEnabled(), h = hot == hotNote + i;
            const auto r = w.r.toFloat().reduced (0.5f);
            if (lit) { g.setColour (GLOW.withAlpha (0.08f)); g.fillRoundedRectangle (r.expanded (2), 7); }
            g.setColour (lit ? theme::dark (0xff062029) : WELL); g.fillRoundedRectangle (r, 5);
            if (h || (notePressed == i && noteGap >= 0)) { g.setColour (GLOW.withAlpha (notePressed == i ? 0.18f : 0.05f)); g.fillRoundedRectangle (r, 5); }
            g.setColour (lit ? GLOW : LINE_HI); g.drawRoundedRectangle (r, 5, 1);
            const float cy = r.getCentreY();
            if (on) { g.setColour (GLOW.withAlpha (0.25f)); g.fillEllipse (Rectangle<float> (14, 14).withCentre ({ 14, cy })); g.setColour (GLOW); g.fillEllipse (Rectangle<float> (8, 8).withCentre ({ 14, cy })); }
            else { g.setColour (DIM); g.drawEllipse (Rectangle<float> (7, 7).withCentre ({ 14, cy }), 1.3f); }
            print (g, w.p->getName(), r.withTrimmedLeft (28).withTrimmedRight (60), Justification::centredLeft, 12.0f, on ? TEXT : DIM);
            if (! on) print (g, "off", r.withTrimmedRight (26), Justification::centredRight, 10.0f, DIM);
            g.setColour (lit || h ? GLOW.withAlpha (0.8f) : DIM.withAlpha (0.55f));
            for (int k = 0; k < 6; ++k) g.fillEllipse (r.getRight() - 16.0f + (float) (k % 2) * 4.5f, cy - 6.0f + (float) (k / 2) * 4.5f, 2, 2);
        }
        if (noteGap >= 0 && notePressed >= 0)
        {
            const float y = (noteGap < (int) notes.size() ? (float) notes[(size_t) noteGap].r.getY() : (float) notes.back().r.getBottom() + 4.0f) - 2.0f;
            g.setColour (GLOW.withAlpha (0.25f)); g.fillRoundedRectangle (0, y - 4, (float) getWidth(), 8, 4); g.setColour (GLOW); g.fillRoundedRectangle (0, y - 1.5f, (float) getWidth(), 3, 1.5f);
        }
    }
    bool noteDown (const MouseEvent& e)
    {
        if (noteAdd().contains (e.getPosition()))
        {
            PopupMenu m;
            static const char* what[] = { "ARP  -  a chord becomes a pattern", "SCALE  -  no wrong notes", "NOTE ECHO  -  notes that come back", "HUMANIZE  -  less like a machine", "T0X1C  -  sixteen steps from one key", "M1CR0  -  other tunings: maqam, gamelan, .scl", "H4ND  -  play and turn knobs with your hand, by webcam", "3Y3  -  play with your eyes, your head, your voice or one key", "T1LT  -  your phone: tilt it, turn it, shake it, tap its pads" };
            SafePointer<DeviceList> safe (this);
            for (int k = 0; k < notefx::numKinds; ++k) m.addItem (what[k], [safe, k] { if (safe != nullptr) if (auto* t = safe->target()) if (auto* n = safe->s.addNoteFx (*t, k)) openPluginWindow (*n); });
            m.showMenuAsync ({});
            return true;
        }
        if (noteClip().contains (e.getPosition())) { if (auto* t = target()) s.noteFxToClip (*t); return true; }
        const int i = noteAt (e.getPosition());
        if (i < 0) return false;
        auto p = notes[(size_t) i].p;
        SafePointer<DeviceList> safe (this);
        if (e.mods.isPopupMenu())
        {
            PopupMenu m;
            m.addItem ("Open", [p] { openPluginWindow (*p); });
            m.addItem (p->isEnabled() ? "Switch off" : "Switch on", [safe, p] { p->setEnabled (! p->isEnabled()); if (safe != nullptr) safe->repaint(); });
            m.addItem ("Move up", i > 0, false, [safe, i] { if (safe != nullptr) safe->moveNote (i, i - 1); });
            m.addItem ("Move down", i < (int) notes.size() - 1, false, [safe, i] { if (safe != nullptr) safe->moveNote (i, i + 2); });
            m.addSeparator();
            m.addItem ("Remove", [safe, p] { p->setEnabled (false); if (safe != nullptr) { safe->s.edit->getUndoManager().beginNewTransaction ("Remove note fx"); p->deleteFromParent(); safe->s.changed(); safe->update(); } });
            m.showMenuAsync ({});
            return true;
        }
        if (e.x < 26) { p->setEnabled (! p->isEnabled()); repaint(); return true; }
        notePressed = i;
        return true;
    }
    void noteUp()
    {
        const int i = notePressed, to = noteGap;
        notePressed = noteGap = -1;
        setMouseCursor (MouseCursor::NormalCursor);
        repaint();
        if (i < 0 || i >= (int) notes.size()) return;
        if (to >= 0) moveNote (i, to); else openPluginWindow (*notes[(size_t) i].p);
    }
    void moveNote (int i, int gap)
    {
        auto* t = target();
        if (t == nullptr || i < 0 || i >= (int) notes.size() || gap == i || gap == i + 1) return;
        auto p = notes[(size_t) i].p;
        te::Plugin::Ptr b = gap < (int) notes.size() ? notes[(size_t) gap].p : nullptr;
        s.edit->getUndoManager().beginNewTransaction ("Move note fx");
        p->removeFromParent();
        t->pluginList.insertPlugin (p, b != nullptr ? t->pluginList.indexOf (b.get()) : Session::noteFxEnd (t->pluginList), nullptr);
        Session::tuneLast (*t);
        s.changed();
        update();
    }

    te::AudioTrack* target() const { return track ? track() : s.selectedTrack(); }
    static bool shown (te::Plugin& p)
    {
        if (dynamic_cast<PumpPlugin*> (&p) != nullptr) return p.isEnabled();      /* off: nothing to see */
        if (dynamic_cast<te::AuxSendPlugin*> (&p) != nullptr || dynamic_cast<te::AuxReturnPlugin*> (&p) != nullptr) return false;   /* REVERB and DELAY have their own lines */
        if (Session::isHiddenPlugin (p)) return false;
        return dynamic_cast<te::VolumeAndPanPlugin*> (&p) == nullptr && dynamic_cast<te::LevelMeterPlugin*> (&p) == nullptr;
    }
    static String name (te::Plugin& p) { return dynamic_cast<PumpPlugin*> (&p) != nullptr ? String ("PUMP") : dynamic_cast<FourAmPlugin*> (&p) != nullptr ? String ("4AM") : p.getName().toUpperCase(); }
    static String preset (te::Plugin& p)
    {
        if (auto* fa = dynamic_cast<FourAmPlugin*> (&p)) return fa->presetName().upToFirstOccurrenceOf (" - ", false, false) + "  v";
        return p.isEnabled() ? String() : String ("off");
    }
    Rectangle<int> quick() const { return { getWidth() - 70, fxHead - 3, 70, 20 }; }
    int wide() const { for (int i = 0; i < (int) rows.size(); ++i) if (! rows[(size_t) i].p->isSynth() && rows[(size_t) i].p->itemID == openId) return i; return -1; }
    int rowAt (Point<int> q) const { for (int i = 0; i < (int) rows.size(); ++i) if (rows[(size_t) i].r.contains (q)) return i; return -1; }
    int gapAt (int y) const
    {
        for (int i = 0; i < numFx(); ++i) if (y < rows[firstFx() + (size_t) i].r.getCentreY()) return i;
        return numFx();
    }
    /* the plugin a new one goes in front of; behind the last effect: in front of the track's own volume */
    te::Plugin* before (int gap) const
    {
        if (gap < numFx()) return rows[firstFx() + (size_t) gap].p.get();
        if (numFx() == 0) return nullptr;
        if (auto* t = target()) for (auto* p : t->pluginList.getPlugins()) if (dynamic_cast<te::VolumeAndPanPlugin*> (p) != nullptr) return p;
        return nullptr;
    }
    void rebuild()
    {
        rows.clear(); notes.clear(); takesNotes = false;
        if (auto* t = target())
        {
            takesNotes = s.takesNoteFx (*t);
            for (auto* n : Session::noteFx (*t)) notes.push_back ({ n, {} });
            for (auto* p : t->pluginList.getPlugins()) if (p->isSynth() && shown (*p)) rows.push_back ({ p, {} });
            for (auto* p : t->pluginList.getPlugins()) if (! p->isSynth() && shown (*p)) rows.push_back ({ p, {} });
        }
        hot = -1; pressed = moving = dropGap = -1;
        place();
        bind();
        if (onHeight) onHeight();
        repaint();
    }
    void place()
    {
        const int w = getWidth(), big = wide();
        int y = 0;
        if (takesNotes)
        {
            y += 18;
            for (auto& n : notes) { n.r = { 0, y, w, 26 }; y += 30; }
            y += notes.empty() ? 2 : 8;
        }
        instHead = y;
        if (firstFx() > 0) y += 18;
        for (size_t i = 0; i < firstFx(); ++i) { rows[i].r = { 0, y, w, 40 }; y += 44; }
        if (firstFx() > 0) y += 8;
        fxHead = y; y += 18;
        for (size_t i = firstFx(); i < rows.size(); ++i)
        {
            const int h = (int) i == big && ! rows[i].p->getAutomatableParameters().isEmpty() ? 90 : 30;
            rows[i].r = { 0, y, w, h };
            y += h + 4;
        }
        addRow = { 0, y, w, 30 };
        bottom = y + 32;
        if (big >= 0)
        {
            const auto r = rows[(size_t) big].r;
            const bool pages = rows[(size_t) big].p->getAutomatableParameters().size() > 4;
            auto k = Rectangle<int> (r.getX() + 6, r.getY() + 32, r.getWidth() - 12, 40);
            if (pages) { prev.setBounds (k.removeFromLeft (16).withSizeKeepingCentre (16, 26)); nextB.setBounds (k.removeFromRight (16).withSizeKeepingCentre (16, 26)); }
            const int cw = k.getWidth() / 4;
            for (auto* b : knobs) b->setBounds (k.removeFromLeft (cw).withSizeKeepingCentre (38, 38));
        }
    }
    void bind()
    {
        Array<te::AutomatableParameter*> ps;
        te::Plugin::Ptr p;
        if (const int big = wide(); big >= 0) { p = rows[(size_t) big].p; for (auto* ap : p->getAutomatableParameters()) ps.add (ap); }
        page = jlimit (0, jmax (0, (ps.size() - 1) / 4), page);
        prev.setVisible (ps.size() > 4); nextB.setVisible (ps.size() > 4);
        labels.clear();
        for (int i = 0; i < knobs.size(); ++i)
        {
            auto* k = knobs[i];
            auto* ap = page * 4 + i < ps.size() ? ps[page * 4 + i] : nullptr;
            k->setVisible (ap != nullptr);
            labels.add (ap != nullptr ? ap->getParameterShortName (9).toUpperCase() : String());
            if (ap == nullptr) { k->get = [] { return 0.0f; }; k->set = [] (float) {}; k->text = [] { return String(); }; k->onRightClick = nullptr; continue; }
            k->get = [ap] { return ap->getCurrentNormalisedValue(); };
            k->set = [ap] (float x) { ap->setNormalisedParameter (x, sendNotification); };
            k->text = [ap] { return ap->getCurrentValueAsString().substring (0, 6); };
            k->resetTo = ap->valueRange.convertTo0to1 (ap->getDefaultValue().value_or (ap->getCurrentValue()));
            k->bipolar = ap->valueRange.start < 0 && std::abs (ap->valueRange.end + ap->valueRange.start) < 1.0e-4f;
            k->setTooltip (ap->getParameterName() + "  |  right-click: LEARN a controller knob for it");
            k->onRightClick = [this, ap, p] { s.startKnobLearn (p.get(), ap); };
        }
        repaint();
    }
    void menu (te::Plugin::Ptr p)
    {
        PopupMenu m;
        int row = -1; for (int i = 0; i < (int) rows.size(); ++i) if (rows[(size_t) i].p == p) row = i;
        const int fx = row - (int) firstFx();
        SafePointer<DeviceList> safe (this);
        m.addItem ("Open", [safe, row] { if (safe != nullptr && row < safe->numRows()) safe->openRow (row); });
        m.addItem (p->isEnabled() ? "Switch off" : "Switch on", [safe, p] { p->setEnabled (! p->isEnabled()); if (safe != nullptr) safe->repaint(); });
        if (auto* fa = dynamic_cast<FourAmPlugin*> (p.get())) m.addItem ("Presets ...", [safe, fa, p] { if (safe != nullptr) fa->presetMenu (safe.getComponent()); });
        if (fx >= 0)
        {
            m.addItem ("Move up", fx > 0, false, [safe, row, fx] { if (safe != nullptr) safe->moveTo (row, fx - 1); });
            m.addItem ("Move down", fx < numFx() - 1, false, [safe, row, fx] { if (safe != nullptr) safe->moveTo (row, fx + 2); });
        }
        match::addTo (m, p, [safe] { if (safe != nullptr) safe->repaint(); });
        /* instruments too (one added twice by mistake): the last one leaves the track silent, so it says so */
        m.addSeparator();
        m.addItem (p->isSynth() && firstFx() <= 1 ? "Remove (the track is silent then)" : "Remove", [safe, p] { if (safe != nullptr) safe->s.edit->getUndoManager().beginNewTransaction ("Remove effect"); p->deleteFromParent(); if (safe != nullptr) { safe->s.changed(); safe->update(); } });
        m.showMenuAsync ({});
    }
};
