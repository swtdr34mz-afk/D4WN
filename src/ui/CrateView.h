/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* CRATE, at the right beside INSTRUMENTS and CONTROL ROOM: the song's loops as records in a crate (Crate.h). Every record has a spine in the
 * colour of its track, its notes glow on the sleeve, and a loop that is used more than once is a small stack. Click: hear it, in the song's
 * time. Drag it into the song. Double-click: its name. */
#pragma once
#include "SampleBrowser.h"
#include "Theme.h"
#include "../Crate.h"

class CrateView : public Component, public TooltipClient, private ChangeListener, private Timer
{
public:
    explicit CrateView (Session& se) : s (se), ear (*this)
    {
        s.addChangeListener (this); addChildComponent (edit);
        edit.setFont (theme::font (13.0f)); edit.setColour (TextEditor::backgroundColourId, theme::dark (0xff07090c)); edit.setColour (TextEditor::outlineColourId, theme::SODIUM.withAlpha (0.6f)); edit.setColour (TextEditor::focusedOutlineColourId, theme::SODIUM);
        edit.onReturnKey = [this] { nameDone (true); }; edit.onFocusLost = [this] { nameDone (true); }; edit.onEscapeKey = [this] { nameDone (false); };
        startTimerHz (4);
    }
    ~CrateView() override { ear.stop(); s.removeChangeListener (this); }

    /* (tests, and the song that goes) */
    const std::vector<crate::Item>& records() const { return items; }
    void refresh() { dirty = true; fill(); }
    bool hearing() const { return ear.on; }
    void hear (const String& sig) { for (auto& it : items) if (it.sig == sig) { ear.play (it); repaint(); return; } }
    void quiet() { ear.stop(); repaint(); }
    void songGoes() { ear.stop(); items.clear(); cards.clear(); thumbs.clear(); dirty = true; }
    Rectangle<float> cardOf (int i) const { for (auto& c : cards) if (c.item == i) return c.r; return {}; }
    int filter = 0;      /* 0 all, 1 drums, 2 notes, 3 audio */

    void visibilityChanged() override { if (isVisible()) refresh(); else ear.stop(); }
    void resized() override { lay(); }
    String getTooltip() override { return tip; }

    void paint (Graphics& g) override
    {
        using namespace theme;
        coat (g, getLocalBounds(), getTopLevelComponent()->getLocalBounds(), 61);
        g.setColour (Colours::white.withAlpha (0.05f)); g.fillRect (0, 0, 1, getHeight());
        group (g, chipRow().toFloat());
        static const char* names[] = { "ALL", "DRUMS", "NOTES", "AUDIO" };
        for (int i = 0; i < 4; ++i) { const auto r = chip (i).toFloat(); const bool hot = over == -10 - i; flat (g, r.reduced (1.0f), filter == i, hot, SODIUM); print (g, names[i], r, Justification::centred, 10.5f, flatInk (filter == i, hot, SODIUM)); }
        Graphics::ScopedSaveState save (g); g.reduceClipRegion (getLocalBounds().withTrimmedTop (top));
        if (cards.empty())
        {
            auto r = getLocalBounds().withTrimmedTop (top + 20).reduced (18, 0).toFloat();
            print (g, items.empty() ? "THE CRATE IS EMPTY" : "NOTHING OF THIS KIND", r.removeFromTop (22), Justification::centred, 13.0f, TEXT.withAlpha (0.8f));
            if (items.empty()) print (g, "Make a beat or a bass line: every loop of your song comes in here by itself. Hear it, name it, drag it where you want it again.", r.removeFromTop (64), Justification::centred, 11.5f, DIM, 4);
        }
        for (auto& [y, name, colour] : heads)
        {
            const float yy = (float) (y - scroll); g.setColour (colour); g.fillRoundedRectangle (12.0f, yy + 8.0f, 7.0f, 7.0f, 2.0f);
            print (g, name.toUpperCase(), { 25.0f, yy, (float) getWidth() - 36.0f, 23.0f }, Justification::centredLeft, 10.5f, DIM);
        }
        for (auto& c : cards) if (auto r = c.r; r.getBottom() > (float) top && r.getY() < (float) getHeight()) paintCard (g, c.item, r);
        /* how far down one is */
        if (const int all = high(); all > getHeight() - top) { const float h = (float) (getHeight() - top), k = h / (float) all; g.setColour (TEXT.withAlpha (0.16f)); g.fillRoundedRectangle ((float) getWidth() - 5.0f, (float) top + (float) scroll * k, 3.0f, h * k, 1.5f); }
    }

    void mouseMove (const MouseEvent& e) override
    {
        const int o = at (e.getPosition()); if (o != over) { over = o; repaint(); }
        tip = o >= 0 ? (playAt (e.position, o) || ear.sig == items[(size_t) o].sig ? String ("Click: hear it, again: quiet") : String ("Click: hear it  |  drag it into the song  |  double-click: name it  |  right-click: more"))
            : o <= -10 ? String ("Only these") : String ("THE CRATE: every loop of the song, each one once. What you delete in the song stays here");
        setMouseCursor (o != -1 ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor);
    }
    void mouseExit (const MouseEvent&) override { over = -1; repaint(); }
    void mouseDown (const MouseEvent& e) override
    {
        dragged = false; const int o = at (e.getPosition()); if (edit.isVisible()) nameDone (true);
        if (o <= -10) { filter = -10 - o; scroll = 0; lay(); repaint(); return; }
        picked = o >= 0 ? items[(size_t) o].sig : String(); repaint();
        if (o >= 0 && e.mods.isPopupMenu()) menu (items[(size_t) o]);
    }
    void mouseDrag (const MouseEvent& e) override
    {
        if (dragged || e.mods.isPopupMenu() || e.getDistanceFromDragStart() < 6) return;
        const int o = at (e.getMouseDownPosition()); if (o < 0) return;
        auto* box = DragAndDropContainer::findParentDragContainerFor (this); if (box == nullptr) return;
        dragged = true; const auto& it = items[(size_t) o]; const auto r = cardOf (o);
        Image im (Image::ARGB, jmax (40, (int) r.getWidth()), (int) r.getHeight(), true); { Graphics g (im); g.setOpacity (0.9f); paintCard (g, o, im.getBounds().toFloat().withTrimmedTop (4.0f)); }
        box->startDragging ("crate:" + it.sig, this, ScaledImage (im)); s.say ("Drop it where the loop should play");
    }
    void mouseUp (const MouseEvent& e) override
    {
        if (dragged || e.mods.isPopupMenu() || e.getNumberOfClicks() > 1) return;
        if (const int o = at (e.getPosition()); o >= 0) { const auto it = items[(size_t) o]; if (ear.on && ear.sig == it.sig) ear.stop(); else ear.play (it); repaint(); }
    }
    void mouseDoubleClick (const MouseEvent& e) override { if (const int o = at (e.getPosition()); o >= 0) { ear.stop(); askName (o); } }
    void mouseWheelMove (const MouseEvent&, const MouseWheelDetails& w) override { if (edit.isVisible()) nameDone (true); scroll = jlimit (0, jmax (0, high() - (getHeight() - top)), scroll - roundToInt (w.deltaY * 220.0f)); lay(); repaint(); }

    void menu (crate::Item it)
    {
        PopupMenu m; auto* t = trackOf (it); const double head = s.beatsNow();
        m.addSectionHeader (crate::shownName (s, it));
        m.addItem (ear.on && ear.sig == it.sig ? "Quiet" : "Hear it", [this, it] { if (ear.on && ear.sig == it.sig) ear.stop(); else ear.play (it); repaint(); });
        m.addItem ("Put it at the playhead", t != nullptr, false, [this, it, head] { if (auto* x = trackOf (it)) if (crate::put (s, it, *x, bars::snap (*s.edit, head, 1.0)) == nullptr) s.say ("That loop cannot play on " + x->getName()); });
        m.addItem ("Name it ...", [this, sig = it.sig] { for (size_t i = 0; i < items.size(); ++i) if (items[i].sig == sig) askName ((int) i); });
        if (it.count > 0) m.addItem (it.count == 1 ? String ("Show it in the song") : "Show all " + String (it.count) + " in the song", [this, it] { crate::select (s, it); });
        if (it.kept) { m.addSeparator(); m.addItem ("Throw it out of the crate", [this, it] { ear.stop(); crate::throwOut (s, it.sig); refresh(); }); }
        m.showMenuAsync ({});
    }

private:
    /* ---- the picture of one */
    void paintCard (Graphics& g, int i, Rectangle<float> r)
    {
        using namespace theme;
        const auto& it = items[(size_t) i]; const bool hot = over == i, on = ear.on && ear.sig == it.sig, sel = picked == it.sig; const Colour c = it.colour.withMultipliedSaturation (calm() ? 0.6f : 1.0f);
        const float dim = it.kept ? 0.45f : 1.0f;
        /* used more than once: a stack, the sleeves behind it look out at the top */
        for (int k = jmin (2, it.count - 1); k >= 1; --k) { const auto b = r.reduced ((float) k * 5.0f, 0.0f).translated (0.0f, (float) -k * 2.5f).withHeight (10.0f); g.setColour (theme::dark (0xff12161d))); g.fillRoundedRectangle (b, 3.0f); g.setColour (c.withAlpha (0.65f / (float) k)); g.drawRoundedRectangle (b, 3.0f, 1.0f); }
        g.setColour (theme::dark (hot || on ? 0xff10141b : 0xff0a0c10)); g.fillRoundedRectangle (r, 4.0f);
        g.setGradientFill (ColourGradient (c.withAlpha ((on ? 0.30f : 0.13f) * dim), r.getX(), r.getBottom(), c.withAlpha (0.0f), r.getX() + r.getWidth() * 0.9f, r.getY(), false)); g.fillRoundedRectangle (r, 4.0f);
        /* the spine */
        { Path p; p.addRoundedRectangle (r.getX(), r.getY(), 6.0f, r.getHeight(), 4.0f, 4.0f, true, false, true, false); g.setColour (c.withMultipliedBrightness (0.85f).withAlpha (dim)); g.fillPath (p); }
        g.setColour (on || sel ? c.withAlpha (0.95f) : Colours::white.withAlpha (hot ? 0.14f : 0.06f)); g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, on || sel ? 1.3f : 1.0f);
        auto in = r.withTrimmedLeft (14.0f).withTrimmedRight (8.0f); auto head = in.removeFromTop (20.0f);
        const int b = roundToInt (it.beats / jmax (1.0, s.timeSig().beats()) * 4.0); const String size = b % 4 == 0 ? String (b / 4) + (b == 4 ? " BAR" : " BARS") : String (it.beats, std::abs (it.beats - std::round (it.beats)) < 0.01 ? 0 : 1) + " BEATS";
        print (g, it.kept ? "ONLY HERE" : it.count > 1 ? size + "  x" + String (it.count) : it.count == 0 ? size + "  LIVE" : size, head.removeFromRight (82.0f), Justification::centredRight, 9.5f, it.kept ? WARN.withAlpha (0.8f) : DIM);
        print (g, crate::shownName (s, it), head, Justification::centredLeft, 12.5f, TEXT.withAlpha (it.kept ? 0.7f : 1.0f));
        in.removeFromBottom (7.0f); in.removeFromTop (2.0f);
        if (it.kind == crate::audio) { wave (g, it, in, c.withAlpha (dim)); }
        else
        {
            const auto& ns = marks (it); int lo = 127, hi = 0; std::vector<int> rows; for (auto& n : ns) { lo = jmin (lo, n.key); hi = jmax (hi, n.key); rows.push_back (n.key); }
            std::sort (rows.begin(), rows.end()); rows.erase (std::unique (rows.begin(), rows.end()), rows.end());
            const bool dr = it.kind == crate::drums; const int lanes = dr ? (int) rows.size() : jmax (8, hi - lo + 1); const float h = jlimit (1.5f, dr ? 5.0f : 4.0f, in.getHeight() / (float) jmax (1, lanes) - (dr ? 1.0f : 0.0f));
            const float from = dr ? 0.0f : ((float) lanes - (float) (hi - lo + 1)) * 0.5f;
            for (const auto pass : { 0, 1 })
            {
                g.setColour (pass == 0 ? c.withAlpha (0.22f * dim) : c.interpolatedWith (Colours::white, 0.45f).withAlpha (0.95f * dim));
                for (auto& n : ns)
                {
                    const float row = dr ? (float) (std::lower_bound (rows.begin(), rows.end(), n.key) - rows.begin()) : (float) (n.key - lo) + from;
                    Rectangle<float> q (in.getX() + (float) (n.at / it.beats) * in.getWidth(), in.getBottom() - (row + 0.5f) * in.getHeight() / (float) jmax (1, lanes) - h * 0.5f, jmax (2.0f, (float) (n.len / it.beats) * in.getWidth() - 1.0f), h);
                    g.fillRect (pass == 0 ? q.expanded (1.5f) : q);
                }
            }
        }
        if (on) { const float x = in.getX() + (float) (ear.place / it.beats) * in.getWidth(); g.setColour (SODIUM.withAlpha (0.25f)); g.fillRect (x - 2.0f, in.getY() - 2.0f, 4.0f, in.getHeight() + 4.0f); g.setColour (SODIUM.interpolatedWith (Colours::white, 0.5f)); g.fillRect (x - 0.5f, in.getY() - 2.0f, 1.2f, in.getHeight() + 4.0f); }
    }
    void wave (Graphics& g, const crate::Item& it, Rectangle<float> r, Colour c)
    {
        auto* clip = it.first.isValid() ? dynamic_cast<te::WaveAudioClip*> (te::findClipForID (*s.edit, it.first)) : nullptr;
        const File f = clip != nullptr ? clip->getCurrentSourceFile() : File();
        if (! f.existsAsFile()) { g.setColour (c.withAlpha (0.3f)); g.fillRect (r.withSizeKeepingCentre (r.getWidth(), 1.0f)); return; }
        auto& th = thumbs[it.sig]; if (th == nullptr) th = std::make_unique<te::SmartThumbnail> (s.engine, te::AudioFile (s.engine, f), *this, s.edit.get());
        const double perBeat = clip->getPosition().getLength().inSeconds() / jmax (0.01, it.beats), from = it.off * perBeat; g.setColour (c.interpolatedWith (Colours::white, 0.35f));
        th->drawChannels (g, r.toNearestInt(), { te::TimePosition::fromSeconds (from), te::TimePosition::fromSeconds (jmin (th->getTotalLength() > 0 ? th->getTotalLength() : 1.0e6, from + it.beats * perBeat)) }, 1.0f);
    }
    const std::vector<crate::Note>& marks (const crate::Item& it) { auto& m = drawn[it.sig]; if (m.empty()) m = crate::notesOf (it); return m; }

    /* ---- hearing one: its notes go to its own track, in the song's tempo; a recording comes as it is */
    struct Ear : Timer
    {
        CrateView& o; bool on = false; String sig; double place = 0, beats = 1, last = 0; std::vector<crate::Note> notes; te::EditItemID track; uint32 at = 0; std::map<int, double> down; double span = 0, run = 0;
        AudioFormatManager fmt; AudioSourcePlayer player; AudioTransportSource transport; PreviewGuard guard; std::unique_ptr<AudioFormatReaderSource> source; bool hooked = false; double from = 0, secs = 0;
        explicit Ear (CrateView& v) : o (v) { fmt.registerBasicFormats(); guard.in = &transport; player.setSource (&guard); guard.gain = 0.6f; }
        ~Ear() override { stop(); player.setSource (nullptr); }
        te::AudioTrack* t() const { for (auto* x : o.s.tracks()) if (x->itemID == track) return x; return nullptr; }
        void play (const crate::Item& it)
        {
            stop(); track = it.track; beats = jmax (0.25, it.beats); sig = it.sig; place = last = 0;
            if (it.kind == crate::audio)
            {
                auto* c = it.first.isValid() ? dynamic_cast<te::WaveAudioClip*> (te::findClipForID (*o.s.edit, it.first)) : nullptr;
                const File f = c != nullptr ? c->getCurrentSourceFile() : te::SourceFileReference::findFileFromString (*o.s.edit, it.state[te::IDs::source].toString());
                auto* r = fmt.createReaderFor (f); if (r == nullptr) { o.s.say ("Its recording is not there any more"); return; }
                secs = it.beats * 60.0 / o.s.bpm(); from = it.off * 60.0 / o.s.bpm(); source = std::make_unique<AudioFormatReaderSource> (r, true); transport.setSource (source.get(), 0, nullptr, r->sampleRate, 2); transport.setPosition (from); transport.start();
                if (! hooked) { o.s.engine.getDeviceManager().deviceManager.addAudioCallback (&player); hooked = true; }
            }
            else
            {
                if (t() == nullptr) { o.s.say ("Its track is gone: drag it onto another one"); return; }
                notes = crate::notesOf (it);
                /* the song runs: in time with it */
                if (o.s.edit->getTransport().isPlaying()) { place = std::fmod (jmax (0.0, o.s.beatsNow()), beats); last = place; }
            }
            on = true; at = Time::getMillisecondCounter(); run = place; startTimer (4); tick();
        }
        void stop()
        {
            stopTimer(); on = false; if (auto* x = o.s.edit != nullptr ? t() : nullptr) for (auto& [k, until] : down) x->injectLiveMidiMessage (MidiMessage::noteOff (1, k), src()); down.clear();
            transport.stop(); transport.setSource (nullptr); source.reset(); if (hooked) { o.s.engine.getDeviceManager().deviceManager.removeAudioCallback (&player); hooked = false; }
            sig.clear(); notes.clear();
        }
        static te::MPESourceID src() { static const auto id = te::createUniqueMPESourceID(); return id; }
        void tick()
        {
            const auto now = Time::getMillisecondCounter(); const double step = (double) (now - at) * 0.001 * o.s.bpm() / 60.0; at = now;
            if (source != nullptr) { place = (transport.getCurrentPosition() - from) / jmax (0.01, secs) * beats; if (! transport.isPlaying() || place >= beats) { stop(); } o.repaint(); return; }
            auto* x = t(); if (x == nullptr) { stop(); return; }
            const double before = run; run += step;
            for (auto i = down.begin(); i != down.end();) if (i->second <= run) { x->injectLiveMidiMessage (MidiMessage::noteOff (1, i->first), src()); i = down.erase (i); } else ++i;
            for (auto& n : notes)
                for (double k = std::floor (before / beats) * beats; k <= run; k += beats)
                    if (const double b = k + n.at; (b >= before || (before == place && step == 0.0 && b >= before - 1.0e-6)) && b < run + (step == 0.0 ? 1.0e-6 : 0.0))
                    {
                        if (down.count (n.key)) x->injectLiveMidiMessage (MidiMessage::noteOff (1, n.key), src());
                        x->injectLiveMidiMessage (MidiMessage::noteOn (1, n.key, (uint8) jlimit (1, 127, n.vel)), src()); down[n.key] = b + jmax (0.03, n.len * 0.98);
                    }
            place = std::fmod (run, beats); if (++span >= 8) { span = 0; o.repaint(); }
        }
        void timerCallback() override { tick(); }
    };

    /* ---- what is in it */
    void changeListenerCallback (ChangeBroadcaster*) override { dirty = true; }
    void timerCallback() override { if (dirty && isShowing() && ! isMouseButtonDown() && ! edit.isVisible()) fill(); }
    void fill()
    {
        dirty = false; items = crate::look (s); drawn.clear();
        for (auto i = thumbs.begin(); i != thumbs.end();) if (std::none_of (items.begin(), items.end(), [&] (auto& it) { return it.sig == i->first; })) i = thumbs.erase (i); else ++i;
        lay(); repaint();
    }
    void lay()
    {
        cards.clear(); heads.clear(); int y = top + 4; String shown ("-");
        for (int i = 0; i < (int) items.size(); ++i)
        {
            const auto& it = items[(size_t) i]; if (filter > 0 && (int) it.kind != filter - 1) continue;
            if (const auto id = it.track.toString(); id != shown) { shown = id; auto* t = trackOf (it); heads.push_back ({ y, t != nullptr ? t->getName() : it.trackName + " (gone)", t != nullptr ? s.colourOf (*t) : theme::DIM }); y += 26; }
            cards.push_back ({ i, { 10.0f, (float) (y - scroll), (float) getWidth() - 20.0f, (float) tall } }); y += tall + 10;
        }
        bottom = y; if (const int most = jmax (0, high() - (getHeight() - top)); scroll > most) { scroll = most; lay(); }
    }
    int high() const { return bottom - top; }
    te::AudioTrack* trackOf (const crate::Item& it) const { for (auto* t : s.tracks()) if (t->itemID == it.track) return t; return nullptr; }
    Rectangle<int> chipRow() const { return { 8, 8, getWidth() - 16, 30 }; }
    Rectangle<int> chip (int i) const { const auto r = chipRow().reduced (3); const int w = r.getWidth() / 4; return { r.getX() + i * w, r.getY(), w, r.getHeight() }; }
    int at (Point<int> p) const
    {
        for (int i = 0; i < 4; ++i) if (chip (i).contains (p)) return -10 - i;
        if (p.y >= top) for (auto& c : cards) if (c.r.contains (p.toFloat())) return c.item;
        return -1;
    }
    bool playAt (Point<float>, int) const { return false; }
    void askName (int i)
    {
        naming = items[(size_t) i].sig; const auto r = cardOf (i); edit.setBounds (r.withHeight (24.0f).reduced (8.0f, 1.0f).toNearestInt()); edit.setText (crate::shownName (s, items[(size_t) i]), false); edit.setVisible (true); edit.grabKeyboardFocus(); edit.selectAll();
    }
    void nameDone (bool take)
    {
        if (! edit.isVisible()) return; edit.setVisible (false); const auto text = edit.getText().trim(), sig = naming; naming.clear();
        if (take) for (auto& it : items) if (it.sig == sig) { if (text.isNotEmpty() && text != crate::shownName (s, it)) crate::rename (s, crate::Item (it), text); break; }
        refresh(); grabKeyboardFocus();
    }

    static constexpr int top = 44, tall = 62;
    Session& s; std::vector<crate::Item> items; struct Card { int item; Rectangle<float> r; }; std::vector<Card> cards; struct Head { int y; String name; Colour colour; }; std::vector<Head> heads;
    std::map<String, std::vector<crate::Note>> drawn; std::map<String, std::unique_ptr<te::SmartThumbnail>> thumbs;
    bool dirty = true, dragged = false; int over = -1, scroll = 0, bottom = 0; String tip, picked, naming; TextEditor edit; Ear ear;
    friend struct CrateTest;
};
