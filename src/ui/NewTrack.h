/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* + TRACK: four tiles instead of the long list (which is one click further). A microphone or a guitar is asked for its input
 * right there: every input with its level, the one that moves is it. Nothing is armed before REC: an armed track is heard, and
 * a microphone beside the speakers would howl. */
#pragma once
#include "Theme.h"
#include "../Session.h"

class NewTrackCard : public Component, private Timer
{
public:
    enum Kind { synth, drums, mic, external };
    std::function<void (int)> onKind;
    std::function<void()> onList, onSetup, onClose;      /* onClose deletes this */

    explicit NewTrackCard (Session& se) : s (se)
    {
        for (auto* b : { &list, &rec, &ready, &setup, &mono, &stereo, &more }) { addChildComponent (*b); b->textHeight = 13.0f; }
        rec.light = theme::REC;
        for (auto* b : { &mono, &stereo }) { const bool pair = b == &stereo; b->light = colourOf (mic); b->isOn = [this, pair] { return pairs == pair; }; b->onClick = [this, pair] { showPairs (pair); }; }
        more.onClick = [this] { first = first + most() < (int) ins.size() ? first + most() : 0; repaint(); };
        list.onClick = [this] { gone ([f = onList] { if (f) f(); }); };
        ready.onClick = [this] { gone(); };
        setup.onClick = [this] { gone ([f = onSetup] { if (f) f(); }); };
        rec.onClick = [this] {
            const auto id = track; auto* se = &s;
            gone ([se, id] {
                auto* t = dynamic_cast<te::AudioTrack*> (te::findTrackForID (*se->edit, id));
                if (t == nullptr || se->edit->getTransport().isRecording()) return;
                se->selectTrack (t);
                if (! se->isArmed (*t)) se->setArmed (*t, true);
                se->toggleRecord(); }); };
        setWantsKeyboardFocus (true);
        setInterceptsMouseClicks (true, true);
        list.setVisible (true);
    }
    ~NewTrackCard() override { letGo(); }

    /* the second page: which input is it */
    void askInput (te::AudioTrack& t)
    {
        track = t.itemID; name = t.getName(); asking = true;
        s.audioInputs();       /* (opens them) */
        first = 0; pairs = s.inputOf (t).isNotEmpty() && ! s.isMonoInput (s.inputOf (t));
        look();
        list.setVisible (false);
        startTimerHz (30);
        resized(); repaint();
    }
    bool asksInput() const { return asking; }
    /* a microphone is one input, a synth or a mixer two. Each has its page: on a big interface the pairs were not seen behind all the single ones */
    void showPairs (bool b) { pairs = b; first = 0; look(); resized(); repaint(); }
    int numInputs() const { return (int) ins.size(); }
    float levelOf (int i) const { return ins[(size_t) i]->level; }
    String inputName (int i) const { return ins[(size_t) i]->name; }
    void pick (int i)
    {
        if (auto* t = dynamic_cast<te::AudioTrack*> (te::findTrackForID (*s.edit, track)); t != nullptr && isPositiveAndBelow (i, (int) ins.size())) s.setInput (*t, ins[(size_t) i]->name);
        repaint();
    }
    void choose (int kind) { gone ([f = onKind, kind] { if (f) f (kind); }); }

    void resized() override
    {
        auto c = card().reduced (24, 18);
        if (! asking) { list.setBounds (c.removeFromBottom (32).withSizeKeepingCentre (300, 32)); return; }
        auto row = c.removeFromBottom (44);
        const bool any = ! ins.empty();
        mono.setVisible (! known.empty()); stereo.setVisible (! known.empty()); more.setVisible ((int) ins.size() > most());
        auto head = card().reduced (24, 14).removeFromTop (26);
        stereo.setBounds (head.removeFromRight (84)); head.removeFromRight (8); mono.setBounds (head.removeFromRight (84));
        more.setBounds (row.removeFromRight (90));
        rec.setVisible (any); ready.setVisible (true); setup.setVisible (! any);
        rec.setBounds (row.removeFromLeft (200)); if (any) row.removeFromLeft (12);
        if (! any) { row = row.withX (c.getX()); setup.setBounds (row.removeFromLeft (200)); row.removeFromLeft (12); }
        ready.setBounds (row.removeFromLeft (140));
    }
    void paint (Graphics& g) override
    {
        using namespace theme;
        g.fillAll (Colours::black.withAlpha (0.6f));
        const auto c = card().toFloat();
        g.setColour (theme::dark (0xff090c10)); g.fillPath (chamfer (c, 14));
        g.setColour (GLOW.withAlpha (0.7f)); g.strokePath (chamfer (c.reduced (0.5f), 14), PathStrokeType (1.2f));
        auto r = c.reduced (24, 18);
        if (asking) { paintInputs (g, r); return; }
        print (g, "+ TRACK", r.removeFromTop (20), Justification::centredLeft, 14.0f, GLOW);
        static const char* names[] = { "SYNTH", "DRUMS", "AUDIO INPUT", "EXTERNAL SYNTH" };
        static const char* subs[] = { "The 4AM, ready to play", "The K1T, its steps are open", "Mic, guitar, synth: mono or stereo", "A real one, on a MIDI port" };
        for (int i = 0; i < 4; ++i)
        {
            const auto b = tile (i).toFloat();
            const Colour col = colourOf (i);
            const bool on = i == hover;
            g.setColour (on ? col.withAlpha (0.13f) : theme::dark (0xff0b0c0f)); g.fillPath (chamfer (b, 10));
            g.setColour (col.withAlpha (on ? 1.0f : 0.4f)); g.strokePath (chamfer (b.reduced (0.5f), 10), PathStrokeType (on ? 1.8f : 1.1f));
            icon (g, i, { b.getX() + 22, b.getCentreY() - 22, 44, 44 }, on ? col : col.withAlpha (0.75f));
            const auto t = b.withTrimmedLeft (86).withTrimmedRight (10).withSizeKeepingCentre (b.getWidth() - 96, 48);
            print (g, names[i], t.withHeight (24), Justification::centredLeft, 17.0f, TEXT);
            print (g, subs[i], t.withTrimmedTop (26), Justification::centredLeft, 12.5f, DIM);
        }
    }
    void mouseMove (const MouseEvent& e) override
    {
        const int h = at (e.getPosition());
        if (h != hover) { hover = h; repaint(); }
        setMouseCursor (h >= 0 ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor);
    }
    void mouseDown (const MouseEvent& e) override
    {
        const int h = at (e.getPosition());
        if (h >= 0) { if (asking) pick (first + h); else choose (h); }
        else if (! card().contains (e.getPosition())) gone();
    }
    bool keyPressed (const KeyPress& k) override
    {
        if (k == KeyPress::escapeKey || (asking && k == KeyPress::returnKey)) { gone(); return true; }
        return false;      /* (Space, R ... stay D4WN's) */
    }
    Rectangle<int> tile (int i) const
    {
        auto c = card().reduced (24, 18).withTrimmedTop (32).withTrimmedBottom (46);
        const int w = (c.getWidth() - 14) / 2, h = (c.getHeight() - 14) / 2;
        return { c.getX() + (i % 2) * (w + 14), c.getY() + (i / 2) * (h + 14), w, h };
    }
    Rectangle<int> inputRow (int i) const
    {
        const auto c = card().reduced (24, 18).withTrimmedTop (62);
        const int w = (c.getWidth() - 12 * (columns() - 1)) / columns();
        return { c.getX() + (i / perColumn) * (w + 12), c.getY() + (i % perColumn) * 42, w, 36 };
    }
    /* "": everything has its place */
    String misfit() const
    {
        const auto c = card();
        if (! getLocalBounds().contains (c)) return "the card is bigger than the window";
        for (int i = 0; ! asking && i < 4; ++i) if (! c.contains (tile (i)) || tile (i).getHeight() < 60 || tile (i).intersects (list.getBounds())) return "tile " + String (i);
        for (int i = 0; asking && i < jmin ((int) ins.size(), most()); ++i) if (! c.contains (inputRow (i)) || inputRow (i).intersects (ready.getBounds())) return "input " + String (i);
        if (asking && mono.isVisible() && (! c.contains (stereo.getBounds()) || ! c.contains (mono.getBounds()) || mono.getBounds().intersects (inputRow (0)) || (more.isVisible() && more.getBounds().intersects (ready.getBounds())))) return "MONO, STEREO or MORE";
        return {};
    }

private:
    Session& s;
    CapButton list { "THE WHOLE LIST ...", 981 }, rec { "REC", 982 }, ready { "NOT YET", 983 }, setup { "SETUP > AUDIO", 984 }, mono { "MONO", 985 }, stereo { "STEREO", 986 }, more { "MORE ...", 987 };
    bool pairs = false; int first = 0;      /* which page of the inputs */
    int hover = -1;
    bool asking = false;
    te::EditItemID track;
    String name;
    struct In { te::WaveInputDevice* dev; String name; bool mono; te::LevelMeasurer::Client client; float level = 0; };
    std::vector<std::unique_ptr<In>> ins;
    std::vector<te::WaveInputDevice*> known;
    static constexpr int perColumn = 7;
    int columns() const { return jlimit (1, 3, ((int) ins.size() + perColumn - 1) / perColumn); }
    int most() const { return columns() * perColumn; }

    Rectangle<int> card() const
    {
        const int inRows = jlimit (2, perColumn, (int) ins.size());
        const int w = asking ? 520 + 240 * (columns() - 1) : 760, h = asking ? 62 + inRows * 42 + 36 + 62 : 344;
        return getLocalBounds().withSizeKeepingCentre (jmin (w, getWidth() - 20), jmin (h, getHeight() - 20));
    }
    int at (Point<int> p) const
    {
        for (int i = 0; ! asking && i < 4; ++i) if (tile (i).contains (p)) return i;
        for (int i = 0; asking && i < jmin ((int) ins.size() - first, most()); ++i) if (inputRow (i).contains (p)) return i;
        return -1;
    }
    static Colour colourOf (int i) { return i == synth ? theme::GLOW : i == drums ? theme::trackColour (1) : i == mic ? Colour (0xffffb545) : Colour (0xffff8a3c); }

    void gone (std::function<void()> then = {})
    {
        stopTimer(); letGo();
        MessageManager::callAsync ([f = onClose, then] { if (f) f(); if (then) then(); });
    }
    std::vector<te::WaveInputDevice*> devices() const
    {
        std::vector<te::WaveInputDevice*> v;
        for (auto* w : s.engine.getDeviceManager().getWaveInputDevices()) v.push_back (w);
        return v;
    }
    /* an interface that was pulled out took its inputs with it: only the ones that are still there are touched */
    void letGo()
    {
        const auto now = devices();
        for (auto& i : ins) if (std::find (now.begin(), now.end(), i->dev) != now.end()) i->dev->levelMeasurer.removeClient (i->client);
        ins.clear();
    }
    void look()
    {
        letGo();
        known = devices();
            for (auto* w : known)
                if ((w->getChannelSet().size() != 1) == pairs)
                {
                    ins.push_back (std::make_unique<In>());
                    auto& i = *ins.back(); i.dev = w; i.name = w->getName(); i.mono = ! pairs;
                    w->levelMeasurer.addClient (i.client);
                }
    }
    void timerCallback() override
    {
        if (te::findTrackForID (*s.edit, track) == nullptr) { gone(); return; }      /* (undone, or another song) */
        if (devices() != known) { first = 0; look(); resized(); }
        for (auto& i : ins)
        {
            float db = -100.0f;
            for (int ch = 0; ch < (i->mono ? 1 : 2); ++ch) db = jmax (db, i->client.getAndClearAudioLevel (ch).dB);
            i->level = jmax (jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f), i->level * 0.86f);
        }
        repaint();
    }
    void paintInputs (Graphics& g, Rectangle<float> r)
    {
        using namespace theme;
        const Colour amber = colourOf (mic);
        print (g, name, r.removeFromTop (20), Justification::centredLeft, 14.0f, amber);
        print (g, ins.empty() ? (known.empty() ? "No input found. Is the interface plugged in?" : pairs ? "This interface has no pair of inputs." : "This interface has no single inputs.") : "Which input is it? Make a sound: the one that moves.", r.removeFromTop (28), Justification::centredLeft, 15.0f, TEXT);
        auto* t = dynamic_cast<te::AudioTrack*> (te::findTrackForID (*s.edit, track));
        const String now = t != nullptr ? s.inputOf (*t) : String();
        for (int k = 0; k < jmin ((int) ins.size() - first, most()); ++k)
        {
            const int i = first + k;
            const auto b = inputRow (k).toFloat();
            const bool on = ins[(size_t) i]->name == now;
            g.setColour (on ? amber.withAlpha (0.12f) : theme::dark (0xff0b0c0f)); g.fillPath (chamfer (b, 7));
            g.setColour (on ? amber : k == hover ? TEXT.withAlpha (0.5f) : LINE_HI); g.strokePath (chamfer (b.reduced (0.5f), 7), PathStrokeType (on ? 1.6f : 1.0f));
            auto in = b.reduced (12, 0);
            const auto bar = in.removeFromRight (jmin (150.0f, in.getWidth() * 0.4f)).withSizeKeepingCentre (jmin (150.0f, b.getWidth() * 0.38f), 6.0f);
            print (g, ins[(size_t) i]->name + (ins[(size_t) i]->mono ? "" : "   STEREO"), in.withTrimmedRight (8), Justification::centredLeft, 13.0f, on ? TEXT : TEXT.withAlpha (0.75f));
            g.setColour (Colour (0xff151b20)); g.fillRect (bar);
            const float v = ins[(size_t) i]->level;
            if (v > 0.01f) { g.setGradientFill (ColourGradient (GLOW, bar.getX(), 0, amber, bar.getRight(), 0, false)); g.fillRect (bar.withWidth (bar.getWidth() * v)); }
        }
    }
    static void icon (Graphics& g, int k, Rectangle<float> r, Colour c)
    {
        g.setColour (c);
        const float x = r.getX(), y = r.getY(), w = r.getWidth(), h = r.getHeight();
        if (k == synth)
        {
            g.drawRect (x, y + 7, w, h - 14, 1.8f);
            for (int i = 1; i < 5; ++i) g.fillRect (x + (float) i * w / 5.0f - 0.7f, y + 7, 1.4f, h - 14);
            for (int i : { 1, 2, 4 }) g.fillRect (x + (float) i * w / 5.0f - 3.0f, y + 7, 6.0f, (h - 14) * 0.55f);
        }
        else if (k == drums)
            for (int a = 0; a < 3; ++a) for (int b = 0; b < 4; ++b)
            {
                const Rectangle<float> q (x + (float) b * w / 4.0f + 1, y + 5 + (float) a * (h - 10) / 3.0f, w / 4.0f - 3, (h - 10) / 3.0f - 3);
                if ((b + a * 3) % 4 == 0) g.fillRect (q); else g.drawRect (q, 1.3f);
            }
        else if (k == mic)
        {
            g.drawRoundedRectangle (x + w * 0.35f, y + 2, w * 0.3f, h * 0.52f, w * 0.15f, 1.9f);
            Path p; p.addCentredArc (x + w * 0.5f, y + h * 0.42f, w * 0.29f, h * 0.31f, 0, MathConstants<float>::halfPi, MathConstants<float>::pi * 1.5f, true); g.strokePath (p, PathStrokeType (1.9f));
            g.drawLine (x + w * 0.5f, y + h * 0.73f, x + w * 0.5f, y + h - 3, 1.9f); g.drawLine (x + w * 0.32f, y + h - 3, x + w * 0.68f, y + h - 3, 1.9f);
        }
        else
        {
            g.drawRect (x, y + 5, w * 0.42f, h * 0.34f, 1.8f); g.drawRect (x + w * 0.58f, y + h * 0.58f, w * 0.42f, h * 0.34f, 1.8f);
            Path p; p.startNewSubPath (x + w * 0.21f, y + 5 + h * 0.34f); p.cubicTo (x + w * 0.21f, y + h * 0.95f, x + w * 0.79f, y + h * 0.05f, x + w * 0.79f, y + h * 0.58f); g.strokePath (p, PathStrokeType (1.8f));
        }
    }
};
