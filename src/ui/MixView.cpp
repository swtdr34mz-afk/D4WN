/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* The mixer. One strip per track: track colour, the built-in channel (parametric EQ you grab right on the curve,
 * a compressor with four characters on one knob), inserts with our plugins first, pan, mute/solo, a long-throw fader
 * beside the meter, level and peak readouts, the name in the track colour. The master carries the MASTERING chain
 * (EQ, GLUE, STR34M1X). Compact strips for the lower zone of the TRACK view. */
#include "../MasterPlugin.h"
#include "../MixMap.h"
#include "BlindWindow.h"
#include "Views.h"
#include "ChannelButtons.h"
#include "ChannelRows.h"
#include "CityWindow.h"
#include "LightWave.h"
#include "MasterGate.h"

using namespace theme;

/* ----------------------------------------------------------------------------- EQ display --- */
class EqDisplay : public Component, public SettableTooltipClient
{
public:
    EqDisplay (Session& se, te::AudioTrack* tr) : s (se), ofTrack (tr != nullptr), t (tr)
    {
        setTooltip ("EQ: drag a point (left/right: frequency, up/down: gain), wheel: width, double-click: flat. The low point at the bottom is the 18 dB high-pass: drag it right"
                    + String (ofTrack ? ". FOLLOW: a middle band goes along with the note that is played, right-click: which band, and which harmonic" : ""));
    }
    Colour light = GLOW;
    void paintOverChildren (Graphics& g) override { theme::dust (g, getLocalBounds().toFloat().reduced (2.0f), (uint32) (getX() * 3 + getY() + 11), 1.0f); }

    void paint (Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour (theme::dark (0xff050607));
        g.fillPath (chamfer (r, 6));
        auto* eq = eqNow();
        const bool on = eq != nullptr && eq->isEnabled();
        g.setColour (Colour (0x10ffffff));
        for (float f : { 100.0f, 1000.0f, 10000.0f }) g.drawVerticalLine ((int) fToX (f), r.getY() + 2, r.getBottom() - 2);
        g.setColour (Colour (0x22ffffff));
        g.drawHorizontalLine ((int) dbToY (0), r.getX() + 2, r.getRight() - 2);
        if (eq != nullptr)
        {
            Path curve, fill;
            bool first = true;
            for (float x = 1; x < r.getWidth() - 1; x += 1.5f)
            {
                const float y = dbToY (eq->getDBGainAtFrequency (xToF (x)));
                if (first) { curve.startNewSubPath (x, y); fill.startNewSubPath (x, dbToY (0)); first = false; }
                else curve.lineTo (x, y);
                fill.lineTo (x, y);
            }
            fill.lineTo (r.getWidth() - 1, dbToY (0));
            fill.closeSubPath();
            const Colour c = on ? light : DIM;
            g.setColour (c.withAlpha (on ? 0.16f : 0.06f));
            g.fillPath (fill);
            g.setColour (c.withAlpha (on ? 0.95f : 0.5f));
            g.strokePath (curve, PathStrokeType (1.5f));
            for (int i = 0; i < 5; ++i)
            {
                auto p = node (i);
                g.setColour (i == hover || i == dragging ? Colours::white : c);
                if (i == 4) { Path tri; tri.addTriangle (p.x - 4, p.y + 3, p.x + 4, p.y + 3, p.x + 4, p.y - 4); g.fillPath (tri); }   /* the high-pass */
                else if (const int h = eq->followOf (i); h > 0)
                {
                    /* a band that goes along: a ring on the note, filled by how much of it is in */
                    const float part = eq->isEnabled() ? eq->shownPart (i) : 0.0f;
                    g.setColour (c.withAlpha (0.10f + 0.35f * part));
                    for (float y = 16.0f; y < r.getBottom() - 3.0f; y += 5.0f) g.fillRect (p.x - 0.5f, y, 1.0f, 2.0f);
                    if (part > 0.02f) { g.setColour (c.withAlpha (0.22f * part)); g.fillEllipse (p.x - 8.0f, p.y - 8.0f, 16.0f, 16.0f); }
                    const Colour n = i == hover || i == dragging ? Colours::white : c;
                    g.setColour (theme::dark (0xff050607)); g.fillEllipse (p.x - 4.0f, p.y - 4.0f, 8.0f, 8.0f);
                    g.setColour (n.withAlpha (part)); g.fillEllipse (p.x - 3.0f, p.y - 3.0f, 6.0f, 6.0f);
                    g.setColour (n); g.drawEllipse (p.x - 4.0f, p.y - 4.0f, 8.0f, 8.0f, 1.2f);
                }
                else g.fillEllipse (p.x - 3.0f, p.y - 3.0f, 6.0f, 6.0f);
            }
        }
        g.setColour (on ? light : theme::dark (0xff2a2f36));
        g.fillRect (5.0f, 5.0f, 5.0f, 5.0f);
        g.setColour (on ? TEXT : DIM);
        g.setFont (font (10.0f));
        g.drawText ("EQ", 13, 1, 30, 13, Justification::centredLeft);
        if (hasFollow())
        {
            const bool fo = on && eq->follows();
            const auto fr = followRect().toFloat();
            const Colour c = fo ? light : overFollow ? TEXT : DIM;
            if (fo) { g.setColour (light.withAlpha (0.22f)); g.fillEllipse (Rectangle<float> (9.0f, 9.0f).withCentre ({ fr.getX() + 6.0f, fr.getCentreY() })); }
            g.setColour (fo ? light.interpolatedWith (Colours::white, 0.25f) : theme::dark (0xff2a2f36));
            g.fillEllipse (Rectangle<float> (5.0f, 5.0f).withCentre ({ fr.getX() + 6.0f, fr.getCentreY() }));
            g.setColour (c);
            g.drawText ("FOLLOW", fr.withTrimmedLeft (12.0f), Justification::centredLeft, false);
            if (fo && getWidth() > 180)      /* the big one names the note */
            {
                const int b = eq->followOf (1) > 0 ? 1 : 2;
                if (eq->shownPart (b) > 0.3f)
                {
                    const int midi = roundToInt (69.0 + 12.0 * std::log2 (eq->shownFreq (b) / (float) eq->followOf (b) / 440.0f));
                    g.drawText (MidiMessage::getMidiNoteName (midi, true, true, 3), fr.translated (-40.0f, 0).withWidth (34.0f), Justification::centredRight, false);
                }
            }
        }
        g.setColour (LINE_HI);
        g.strokePath (chamfer (r.reduced (0.5f), 6), PathStrokeType (1.0f));
    }

    void mouseMove (const MouseEvent& e) override
    {
        const bool of = hasFollow() && followRect().contains (e.getPosition());
        const int h = of ? -1 : nearest (e.position);
        if (h != hover || of != overFollow) { hover = h; overFollow = of; repaint(); }
    }
    void mouseExit (const MouseEvent&) override { hover = -1; overFollow = false; repaint(); }

    /* FOLLOW moves the picture by itself: only then, and only when it really moved */
    void tick()
    {
        auto* eq = ofTrack && isShowing() ? eqNow() : nullptr;
        if (eq == nullptr || ! eq->follows() || ! eq->isEnabled()) return;
        const float now[4] = { eq->shownFreq (1), eq->shownPart (1), eq->shownFreq (2), eq->shownPart (2) };
        bool moved = false;
        for (int i = 0; i < 4; ++i) moved |= std::abs (now[i] - seen[i]) > (i % 2 == 0 ? now[i] * 0.004f : 0.01f);
        if (moved) { std::copy (now, now + 4, seen); repaint(); }
    }
    bool hasFollow() const { return ofTrack && getWidth() >= 84; }
    Rectangle<int> followRect() const { return { getWidth() - 56, 0, 55, 15 }; }
    void followMenu()
    {
        auto* eq = eqNow();
        if (eq == nullptr || ! ofTrack) return;
        Component::SafePointer<EqDisplay> me (this);
        PopupMenu m;
        for (int b : { 1, 2 })
        {
            m.addSectionHeader (b == 1 ? "MID 1 FOLLOWS" : "MID 2 FOLLOWS");
            for (int h = 0; h <= 6; ++h)
                m.addItem (h == 0 ? String ("Nothing (stays where you put it)") : h == 1 ? String ("The note") : "Its " + StripEqPlugin::followName (h), true, eq->followOf (b) == h, [me, b, h] {
                    if (me == nullptr) return;
                    if (auto* e = me->eqNow()) { me->s.edit->getUndoManager().beginNewTransaction ("FOLLOW"); e->setFollow (b, h); me->repaint(); }
                });
        }
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (this).withMousePosition());
    }

    void mouseDown (const MouseEvent& e) override
    {
        auto* eq = eqNow();
        if (eq == nullptr) return;
        dragging = -1;
        if (e.mods.isPopupMenu()) { followMenu(); return; }
        if (e.x < 34 && e.y < 14) { eq->setEnabled (! eq->isEnabled()); repaint(); return; }
        if (hasFollow() && followRect().contains (e.getPosition()))
        {
            s.edit->getUndoManager().beginNewTransaction ("FOLLOW");
            if (eq->follows() && ! eq->isEnabled()) eq->setEnabled (true);      /* the EQ was off: on, and it follows */
            else eq->toggleFollow();
            repaint();
            return;
        }
        dragging = nearest (e.position);
    }
    void mouseDrag (const MouseEvent& e) override
    {
        auto* eq = eqNow();
        if (eq == nullptr || dragging < 0) return;
        if (! eq->isEnabled()) eq->setEnabled (true);
        if (dragging == 4) { eq->hpFreq->setParameter (jlimit (20.0f, 500.0f, xToF (e.position.x)), sendNotification); repaint(); return; }
        auto [f, gn, q] = params (*eq, dragging);
        if (eq->followOf (dragging) == 0) f->setParameter (jlimit (20.0f, 20000.0f, xToF (e.position.x)), sendNotification);   /* the note leads: up / down only */
        gn->setParameter (jlimit (-20.0f, 20.0f, yToDb (e.position.y)), sendNotification);
        repaint();
    }
    void mouseUp (const MouseEvent&) override { dragging = -1; repaint(); }
    void mouseDoubleClick (const MouseEvent& e) override
    {
        if (e.mods.isPopupMenu() || e.y < 15) return;
        if (auto* eq = eqNow()) { int i = nearest (e.position); if (i == 4) eq->hpFreq->setParameter (20.0f, sendNotification); else if (i >= 0) std::get<1> (params (*eq, i))->setParameter (0.0f, sendNotification); repaint(); }
    }
    void mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w) override
    {
        auto* eq = eqNow();
        int i = nearest (e.position);
        if (eq == nullptr || i < 0 || i == 4) return;
        auto* q = std::get<2> (params (*eq, i));
        q->setParameter (jlimit (0.1f, 4.0f, q->getCurrentValue() * (w.deltaY > 0 ? 1.15f : 1 / 1.15f)), sendNotification);
        repaint();
    }

private:
    Session& s;
    /* the track can go while this still shows it (deleted, another song opened): then there is no EQ - it must not be
       taken for the master, and nothing of the old track may be touched */
    const bool ofTrack;
    te::SafeSelectable<te::AudioTrack> t;
    StripEqPlugin* eqNow() const { return ofTrack && t.get() == nullptr ? nullptr : s.eqOf (t.get()); }
    int hover = -1, dragging = -1;
    bool overFollow = false;
    float seen[4] {};
    static constexpr float range = 18.0f;

    float fToX (float f) const { return 1.0f + (float) (getWidth() - 2) * std::log (f / 20.0f) / std::log (1000.0f); }
    float xToF (float x) const { return 20.0f * std::pow (1000.0f, jlimit (0.0f, 1.0f, (x - 1.0f) / (float) (getWidth() - 2))); }
    float dbToY (float db) const { return (float) getHeight() * 0.5f - db / range * ((float) getHeight() * 0.5f - 6); }
    float yToDb (float y) const { return ((float) getHeight() * 0.5f - y) / ((float) getHeight() * 0.5f - 6) * range; }

    static std::tuple<te::AutomatableParameter*, te::AutomatableParameter*, te::AutomatableParameter*> params (StripEqPlugin& eq, int i)
    {
        switch (i)
        {
            case 0:  return { eq.loFreq.get(), eq.loGain.get(), eq.loQ.get() };
            case 1:  return { eq.midFreq1.get(), eq.midGain1.get(), eq.midQ1.get() };
            case 2:  return { eq.midFreq2.get(), eq.midGain2.get(), eq.midQ2.get() };
            default: return { eq.hiFreq.get(), eq.hiGain.get(), eq.hiQ.get() };
        }
    }
    Point<float> node (int i) const
    {
        auto* eq = eqNow();
        if (eq == nullptr) return {};
        if (i == 4) return { fToX (jmax (20.0f, eq->hpFreq->getCurrentValue())) + 4.0f, (float) getHeight() - 9.0f };
        auto [f, gn, q] = params (*eq, i);
        return { fToX (i < 4 ? eq->shownFreq (i) : f->getCurrentValue()), dbToY (gn->getCurrentValue()) };
    }
    int nearest (Point<float> p) const
    {
        int best = -1; float bd = 1e9f;
        for (int i = 0; i < 5; ++i) { float d = node (i).getDistanceFrom (p); if (d < bd) { bd = d; best = i; } }
        return bd < 40 ? best : -1;
    }
};

/* --------------------------------------------------------------------------------- strip --- */
class MixStrip : public Component, public DragAndDropTarget, public TooltipClient
{
    friend class ChannelRoom;
public:
    /* how a channel stands in the mixer: folded to a thin line, or wider than usual. Kept with the track */
    static inline const Identifier foldID { "d4wnFold" }, wideID { "d4wnWide" };
    std::function<void()> onLayout;             /* its width has changed */
    std::function<void (int)> onMove;           /* one place to the left / right */
    static constexpr int foldedW = 26;
    bool gateOn = true;                         /* OPEN MASTERING on the master: only in the big MIX */
    bool alone = false;                         /* the picked channel in the CONTROL ROOM on the right: never folded, moved or widened */
    bool folded() const { return ! alone && t != nullptr && (bool) t->state.getProperty (foldID, false); }
    int wantedWidth (int least) const { return folded() ? foldedW : t == nullptr ? least : jlimit (least, 420, roundToInt ((float) least * (float) t->state.getProperty (wideID, 1.0f))); }
    void setFolded (bool f) { if (t == nullptr) return; if (f) t->state.setProperty (foldID, true, nullptr); else t->state.removeProperty (foldID, nullptr); dress(); if (onLayout) onLayout(); repaint(); }
    void dress()      /* a folded channel has no controls */
    {
        const bool f = folded();
        if (f == wasFolded) return;
        wasFolded = f;
        for (auto* c : getChildren()) if (f) { c->getProperties().set ("was", c->isVisible()); c->setVisible (false); } else c->setVisible ((bool) c->getProperties().getWithDefault ("was", true));
    }
    /* PRE and WAVE open and close on all channels together, so the lines stay at one height */
    static bool open (Session& s, const char* what) { return s.uiSetting (String ("mix.") + what, String (what) == "wave" ? 1 : 0) != 0; }
    /* a click on the word opens or closes what one sees, not what was wanted: on a low screen WAVE was "on" without room, and a click did nothing.
       2: asked for by hand, then the others make room. PRE goes before it; if there is no room at all, D4WN says so */
    void pressFold (const String& what)
    {
        const bool pre = what == "pre", close = pre ? preOpen : waveOpen;
        s.setUiSetting ("mix." + what, close ? 0 : pre ? 1 : 2);
        MessageManager::callAsync ([me = Component::SafePointer<MixStrip> (this), pre, close] {
            if (me == nullptr || ! me->onLayout) return;
            me->onLayout();
            if (me == nullptr || close || (pre ? me->preOpen : me->waveOpen)) return;
            if (! pre && me->preOpen) { me->s.setUiSetting ("mix.pre", 0); me->onLayout(); }
            if (me != nullptr && ! (pre ? me->preOpen : me->waveOpen)) me->s.say (String (pre ? "PRE" : "WAVE") + " needs a taller window"); });
    }
    void demoWave()
    {
        if (t == nullptr) return;
        tube.setColour (s.colourOf (*t));
        const int every = 14 + idx % 3 * 14;
        tube.demo ([every, this] (int c, int i) { const float b = std::pow (1.0f - (float) (i % every) / (float) every, 1.6f);
            return jlimit (0.0f, 1.0f, b * (0.80f + 0.12f * (float) std::sin (i * 0.05 + idx)) + 0.06f + 0.05f * (float) std::sin (i * 0.31 + c * 1.3 + idx)); });
        pretend = true;
    }

    MixStrip (Session& se, Host& h, te::AudioTrack* track, int index, bool compactStrip)
        : s (se), host (h), t (track), idx (index), compact (compactStrip),
          pan (compactStrip ? 28.0f : 36.0f, (uint32) (500 + index * 31)),
          fader ((uint32) (700 + index * 17)), eq (se, track),
          mute ("M", (uint32) (40 + index)), solo ("S", (uint32) (80 + index))
    {
        addAndMakeVisible (pan);
        addAndMakeVisible (fader);
        if (t != nullptr) { addAndMakeVisible (mute); addAndMakeVisible (solo); }
        if (! compact) { addAndMakeVisible (eq); addAndMakeVisible (dyn); addAndMakeVisible (sendRows); addChildComponent (tube); }
        addChildComponent (gate);
        if (! compact && hasSends() && ! s.pro())      /* (BEGINNER: two knobs under the pan, PRO: lines) */
            for (int b = 0; b < 2; ++b)
            {
                auto* k = sends.add (new ArtKnob (30.0f, (uint32) (800 + index * 3 + b)));
                addAndMakeVisible (k);
                k->get = [this, b] { return s.sendLevel (*t, b); };
                k->set = [this, b] (float v) { s.setSendLevel (*t, b, v); };
                k->resetTo = 0.0f;
                k->light = b == 0 ? Colour (0xff8b5cff) : Colour (0xffffb020);
                k->setTooltip (b == 0 ? "Send to the shared REVERB (the FX track appears by itself)" : "Send to the shared DELAY (the FX track appears by itself)");
            }

        fader.get = [this] { auto* v = vol(); return v != nullptr ? te::decibelsToVolumeFaderPosition (v->getVolumeDb()) : 0.0f; };
        fader.set = [this] (float x) { if (auto* v = vol()) v->setVolumeDb (te::volumeFaderPositionToDB (x)); };
        fader.scaleToPos = [] (float db) { return te::decibelsToVolumeFaderPosition (db); };
        fader.resetTo = te::decibelsToVolumeFaderPosition (0.0f);
        fader.setTooltip ("Volume (double-click: 0 dB, shift: fine, wheel, right-click: a fader of your controller)");
        if (t == nullptr || ! Session::isReturnTrack (*t))      /* the FX channels stand apart, no fader of a row belongs to them */
        {
            fader.onRightClick = pan.onRightClick = [this] { PopupMenu m; teachMenu (m); m.showMenuAsync ({}); };
            if (t != nullptr) mute.onRightClick = solo.onRightClick = fader.onRightClick;
        }
        pan.bipolar = true;
        pan.get = [this] { auto* v = vol(); return v != nullptr ? (v->getPan() + 1.0f) * 0.5f : 0.5f; };
        pan.set = [this] (float x) { if (auto* v = vol()) v->setPan (x * 2.0f - 1.0f); };
        pan.resetTo = 0.5f;
        pan.setTooltip ("Pan (double-click: centre)");
        mute.isOn = [this] { return t != nullptr && t->isMuted (false); };   /* the master has none: never ask a track it doesn't have */
        mute.onClick = [this] { if (t != nullptr) t->setMute (! t->isMuted (false)); };
        mute.light = WARN;
        solo.isOn = [this] { return t != nullptr && t->isSolo (false); };
        solo.onClick = [this] { if (t != nullptr) t->setSolo (! t->isSolo (false)); };

        if (t != nullptr)
        {
            addAndMakeVisible (assistBtn);
            assistBtn.textHeight = compact ? 9.0f : 10.0f;
            assistBtn.isOn = [this] { return Assistant::isOn (*t); };
            assistBtn.onClick = [this] {
                if (Assistant::used (*t)) { s.assist->setOn (*t, ! Assistant::isOn (*t)); repaint(); return; }
                /* from a message of its own: the view changes, and this strip may be gone by then */
                Component::SafePointer<MixStrip> me (this);
                MessageManager::callAsync ([me] { if (me != nullptr) me->host.openAssist (*me->t); });
            };
            assistBtn.onRightClick = [this] { Component::SafePointer<MixStrip> me (this); MessageManager::callAsync ([me] { if (me != nullptr) me->host.openAssist (*me->t); }); };
            assistBtn.setTooltip ("ASSIST: lit = its settings are heard, dark = the channel as before. The first click opens it in the inspector (later: right-click)");
        }

        if (! compact)
        {
            auto alive = [] { return true; };              /* the strip holds its track */
            dyn.channel ([this] { return t; }, alive, t == nullptr, false);
            sendRows.sends ([this] { return t; }, alive, hasSends());
            if (t != nullptr && s.canPrint (*t))
            {
                hasPrint = true;
                addAndMakeVisible (printOn);
                channelButtons::print (printOn, s, [this] { return t; });
                printOn.textHeight = 9.5f;
            }
        }
        if (t != nullptr) { const Colour c = s.colourOf (*t); eq.light = c; fader.light = c; pan.light = c; dyn.light = c; sendRows.light = c; }
        if (t != nullptr && ! compact) { addChildComponent (preRows); preRows.pre ([this] { return t; }, [] { return true; }); preRows.light = s.colourOf (*t); }
        keepTrack = t;
        /* BEGINNER: a plain channel - a long fader, pan, mute/solo, the name. The rest waits for PRO */
        simple = ! compact && ! s.pro();
        if (simple)
        {
            for (Component* c : { (Component*) &eq, (Component*) &dyn, (Component*) &sendRows, (Component*) &printOn })
                c->setVisible (false);
            sends.clear();
            numSlots = 0;
        }
        attach();
    }

    ~MixStrip() override { detach(); }
    te::AudioTrack* track() const { return t; }

    /* the meter's source is held while attached: a track or its meter plugin deleted meanwhile stays valid until
       the strip lets go. The master meter lives in the playback context, which the engine rebuilds when the
       audio interface changes: then the old one is simply dropped (it took its clients with it) */
    void attach()
    {
        detach();
        if (t != nullptr) { if (auto* lm = t->getLevelMeterPlugin()) { meterPlug = lm; measurer = &lm->measurer; } }
        else if (auto* ctx = s.edit->getCurrentPlaybackContext()) { context = ctx; measurer = &ctx->masterLevels; }
        if (measurer != nullptr) measurer->addClient (client);
    }
    void detach()
    {
        if (measurer != nullptr && (t != nullptr || context == s.edit->getCurrentPlaybackContext())) measurer->removeClient (client);
        measurer = nullptr; meterPlug = nullptr; context = nullptr;
    }

    /* in the small mixer ASSIST stands in the inspector, not on every strip as well; one that is on is seen here too */
    bool assistHere() const { return t != nullptr && ((simple && getHeight() > 420) || ((compact || simple || low) && Assistant::isOn (*t))); }
    bool assistWas = false;
    void assistLight()      /* in the CHANNEL line ASSIST is quiet until it is on or under the mouse */
    {
        if (t != nullptr && (compact || low || simple) && assistHere() != assistWas) { resized(); return; }
        if (t == nullptr || compact || simple) return;
        const Colour want = low || Assistant::isOn (*t) || assistBtn.isMouseOver() ? GLOW : DIM;
        if (want != assistBtn.light) { assistBtn.light = want; assistBtn.repaint(); }
    }

    String getTooltip() override
    {
        const auto p = getMouseXYRelative();
        if (t == nullptr) return {};
        if (folded()) return t->getName() + ": click to open the channel again";
        if (segPre.withHeight (headH).contains (p)) return "PRE: gain, gate and EQ in front of the inserts. Click: open / close, on all channels";
        if (segWave.withHeight (headH).contains (p)) return "WAVE: the sound of the channel, running up. Click: show / hide, on all channels";
        if (atEdge (p)) return "Drag: this channel wider. Double-click: as before";
        switch (footAt (p)) { case 0: return "This channel one place to the left"; case 1: return "Fold this channel to a thin line"; case 2: return "This channel one place to the right"; default: return {}; }
    }
    bool pretend = false;      /* a picture is being taken */
    void waveTick()
    {
        if (pretend) return;
        const bool playing = s.edit->getTransport().isPlaying();
        float now[2]; bool any = false;
        for (int c = 0; c < 2; ++c) { now[c] = waveLevel[c]; any |= now[c] > 0.002f; }
        waveLive = any || playing ? 1.0f : waveLive - 1.0f / (float) lightwave::Tube::N;      /* nothing plays: it runs out at the top, then rests */
        if (waveLive <= 0.0f) { waveLive = 0; tube.rest(); return; }
        const int beat = (int) std::floor (s.beatsNow());
        tube.setColour (s.colourOf (*t));
        tube.push (jlimit (0.0f, 1.0f, now[0]), jlimit (0.0f, 1.0f, now[1]), playing && beat != lastBeat); lastBeat = beat;
    }
    void tick()
    {
        assistLight();
        if (eq.isVisible()) eq.tick();
        if (t == nullptr && measurer != nullptr && context != s.edit->getCurrentPlaybackContext()) { measurer = nullptr; context = nullptr; }
        if (measurer == nullptr && t == nullptr) attach();
        for (int c = 0; c < 2; ++c)
        {
            const float db = client.getAndClearAudioLevel (c).dB;
            waveLevel[c] = jmax (db > -60.0f ? std::pow (Decibels::decibelsToGain (db), 0.7f) : 0.0f, waveLevel[c] * 0.70f);     /* (faster than the meter: every hit stands alone) */
            level[c] = db > level[c] ? db : jmax (-100.0f, level[c] - 1.2f);
            glowLevel[c] = level[c] > glowLevel[c] ? level[c] : jmax (-100.0f, glowLevel[c] - 0.35f);
            if (level[c] > peak) { peak = level[c]; peakHold = 60; }
        }
        if (gate.isVisible()) gate.feed (jmax (waveLevel[0], waveLevel[1]));
        if (t != nullptr && waveOpen && ! segWave.isEmpty()) waveTick();
        if (--peakHold < 0) peak = jmax (-100.0f, peak - 0.6f);
        if (level[0] == shown[0] && level[1] == shown[1] && peak == shown[2] && glowLevel[0] <= -99.0f && glowLevel[1] <= -99.0f) return;   /* idle: no repaint */
        shown[0] = level[0]; shown[1] = level[1]; shown[2] = peak;
        repaint (meterArea().toNearestInt().expanded (3));
        repaint (readouts().toNearestInt());
    }

    /* laid out from the bottom like Cubase's MixConsole: name, readouts, a fader of sensible length (not the whole
       height), mute/solo, pan; the channel section and the inserts take what is left above */
    void resized() override
    {
        const ScopeGuard place { [this] { const auto b = masterButton().toNearestInt(); gate.setVisible (b.getHeight() >= 24); if (gate.isVisible()) gate.setBounds (b); } };
        dress();
        segPre = segWave = {}; tube.setVisible (false);
        if (folded())
        {
            segInst = segIns = segChan = segSends = {};
            const int fh = compact ? 160 : jlimit (120, 460, (int) ((float) getHeight() * (simple ? 0.62f : 0.36f)));
            fader.setBounds (0, getHeight() - nameH() - 24 - 4 - fh, getWidth(), fh);
            return;
        }
        auto r = getLocalBounds().reduced (5, 0);
        r.removeFromTop (topH());
        r.removeFromBottom (nameH());
        r.removeFromBottom (24);                                      /* readouts */
        int faderH = simple ? jlimit (170, 460, (int) ((float) getHeight() * 0.62f))
                                  : jlimit (compact ? 120 : 170, compact ? 210 : 290, (int) ((float) getHeight() * (compact ? 0.62f : alone ? 0.28f : 0.36f)));      /* (alone in the CONTROL ROOM: the EQ gets more of a normal screen) */
        /* a low zone (the MIX tab under the arrangement): fader, pan, M/S and ASSIST; the channel's lines need more height */
        low = t != nullptr && ! compact && ! simple && r.getHeight() - faderH - 4 - 24 - 50 < 2 * headH + 2 * slotH + 64 + dyn.pitch;
        const bool tight = t == nullptr && ! compact && getHeight() < 540;   /* the master in a low window: no empty row, a smaller pan - room for COMP under OPEN MASTERING */
        const int above = tight && simple ? 4 + 34 + 2 + 4 : 4 + 24 + (assistHere() ? 24 : 0) + (compact ? 34 : 44) + 6;   /* what must fit over it: M/S, ASSIST, pan */
        faderH = jmin (faderH, jmax (90, r.getHeight() - above));
        /* WAVE was clicked on a screen that is not tall enough for everything (a laptop): the fader gets shorter for it, then GATE and PUMP go too (the inspector
           has them), then the line with the instrument (it is the first insert then). The same sums on every strip, the MASTER as well, so the faders stay side by side */
        lessDyn = lessInst = false;
        if (! compact && ! simple && s.uiSetting ("mix.wave", 1) == 2)
        {
            const int rowP = dyn.pitch, need = (headH + 22 + 4) + (headH + 4) + (headH + 2 * slotH + 8) + (headH + waveLeast + 4) + (headH + 4 + 28 + 4 + 4 * rowP + 3 + 4) + (headH + 2 * rowP + 2 + 4) + 2;
            const int most = r.getHeight() - 4 - 24 - 44 - 6 - need;      /* the fader, with all that above it */
            if (most >= 150) faderH = jmin (faderH, most);
            else for (int spare : { 2 * rowP, 2 * rowP + headH + 26 })
                if (most + spare >= 110 && ! lessDyn) { faderH = jmin (faderH, most + spare); lessDyn = true; lessInst = spare > 2 * rowP; }
        }
        fader.setBounds (r.removeFromBottom (faderH).withTrimmedRight (compact ? 14 : 20));
        r.removeFromBottom (4);
        if (! compact && ! simple) for (Component* c : { (Component*) &eq, (Component*) &dyn }) c->setVisible (! low);
        if (t != nullptr) assistBtn.setVisible (assistHere() || ! (compact || low || simple));
        assistWas = assistHere();
        if (assistHere()) { assistBtn.setBounds (r.removeFromBottom (22).reduced (2, 1)); r.removeFromBottom (2); }
        auto ms = r.removeFromBottom (tight ? 0 : 24);
        if (t != nullptr)
        {
            mute.setBounds (ms.removeFromLeft (ms.getWidth() / 2).reduced (2, 1));
            solo.setBounds (ms.reduced (2, 1));
        }
        pan.setBounds (r.removeFromBottom (compact || tight ? 34 : 44).withSizeKeepingCentre (compact || tight ? 34 : 46, compact || tight ? 34 : 44));
        r.removeFromBottom (tight ? 2 : 6);
        if (! sends.isEmpty() && compact)
        {
            auto sr = r.removeFromBottom (46);
            sendRow = sr;
            sends[0]->setBounds (sr.removeFromLeft (sr.getWidth() / 2).withTrimmedTop (12));
            sends[1]->setBounds (sr.withTrimmedTop (12));
            r.removeFromBottom (4);
        }
        assistLight();
        if (low)
        {
            segInst = segChan = segSends = {};
            preRows.setVisible (false);
            sendRows.setVisible (false); printOn.setVisible (false);
            useInst = false;
            segIns = r.withBottom (pan.getY() - 6);
            numSlots = jlimit (0, 8, (segIns.getHeight() - headH - 2) / slotH);
            if (numSlots == 0) segIns = {};
            slotTop = segIns.getY() + headH + 2;
        }
        else if (! compact && ! simple)
        {
            /* clean segments like Cubase's MixConsole, at the same height on every strip:
               INSTRUMENT (or INPUT / MASTERING), INSERTS, CHANNEL (EQ, COMP, GATE, PUMP), SENDS */
            r = r.withBottom (pan.getY() - 6);
            auto seg = [&r] (int h) { auto x = r.removeFromTop (h); r.removeFromTop (4); return x; };
            /* what fits: a short zone (the MIX tab under the arrangement) drops GATE/PUMP first, then the INSTRUMENT
               segment (the instrument shows as the first insert then), then the sends */
            const int A = r.getHeight(), rowP = dyn.pitch, all = (int) dyn.rows.size();
            const int insMin = headH + 2 * slotH + 6, instH = headH + 22 + 4, sendsH = headH + 2 * rowP + 4;
            const int chanBase = headH + 4 + 46 + 4 + rowP + 4;
            useSends = A >= insMin + chanBase + sendsH;
            useDyn = ! lessDyn && A >= insMin + chanBase + sendsH + (ChannelRows::pumpRow) * rowP;
            useInst = t == nullptr || (! lessInst && (lessDyn || A >= insMin + chanBase + sendsH + (ChannelRows::pumpRow) * rowP + instH));   /* (OPEN MASTERING stays: on a MacBook's screen it was gone) */
            dyn.only = useDyn ? -1 : jmin ((int) ChannelRows::compRow, all - 1);
            segInst = useInst ? seg (headH + 22) : Rectangle<int>();
            sendRows.setVisible (useSends && hasSends());
            printOn.setVisible (hasPrint && useInst);
            if (hasPrint && useInst) printOn.setBounds (segInst.withTrimmedTop (headH + 1).withTrimmedBottom (1).removeFromRight (46).reduced (3, 1));
            const int rowsH = dyn.wanted(), sH = useSends ? headH + 2 * rowP + 2 : 0;
            /* PRE: one line high, or open - when there is room for it without squeezing the rest */
            const int preH = PrePlugin::count * preRows.pitch, rest = headH + 4 + 60 + 4 + rowsH + 3 + 4 + sH + (useSends ? 4 : 0) + headH + 2 * slotH + 8;
            preOpen = open (s, "pre") && r.getHeight() - headH - 4 - preH - 2 >= rest;
            if (r.getHeight() - headH - 4 >= rest) segPre = seg (headH + (preOpen ? preH + 2 : 0));
            preRows.setVisible (t != nullptr && preOpen);
            if (preOpen) preRows.setBounds (segPre.withTrimmedTop (headH + 2).reduced (3, 0));
            const int fixed = headH + 4 + 4 + rowsH + 4 + sH + 8;
            const bool asked = s.uiSetting ("mix.wave", 1) == 2;
            int eqH = jlimit (28, 124, (r.getHeight() - fixed - (headH + 3 * slotH)) * 2 / 3);
            if (asked) eqH = jlimit (28, eqH, r.getHeight() - (headH + 4 + 4 + rowsH + 3) - sH - (useSends ? 8 : 4) - (headH + 2 * slotH + 4) - 4 - (headH + waveLeast));
            const int chanH = headH + 4 + eqH + 4 + rowsH + 3;
            int insH = jmax (headH + 2 * slotH + 4, r.getHeight() - chanH - sH - (useSends ? 8 : 4));   /* room for the instrument and + INSERT */
            /* WAVE: what the inserts don't need on a tall screen */
            waveOpen = false;
            int waveH = 0;
            if (insH - headH - 4 >= headH + 2 * slotH + 4)      /* (its word is there wherever it can be: without it nobody knew that there is a wave) */
            {
                const bool want = open (s, "wave");
                for (int n : { 8, 6, 4, 3, 2 })
                    if (const int left = insH - (headH + n * slotH + 4) - 4; want && ! waveOpen && (n >= 4 || asked) && left >= headH + (n == 8 ? 160 : waveLeast)) { waveOpen = true; waveH = left; }
                if (! waveOpen) waveH = headH;
                insH -= waveH + 4;
            }
            segIns = seg (insH);
            if (t == nullptr && ! gateOn) { segIns = segIns.getUnion (segPre.isEmpty() ? segInst : segInst.getUnion (segPre)); segPre = segInst = {}; }      /* (no button there: the inserts begin at the top) */
            if (waveH > 0) segWave = seg (waveH);
            if (waveOpen && t != nullptr && ! folded()) { tube.setBounds (segWave.withTrimmedTop (headH + 1).reduced (3, 2)); tube.setVisible (true); }
            segChan = seg (chanH);
            segSends = useSends ? seg (sH) : Rectangle<int>();
            numSlots = jlimit (0, 8, (segIns.getHeight() - headH - 2) / slotH);
            if (numSlots == 0) segIns = {};      /* (a low window: no heading over an empty box) */
            slotTop = segIns.getY() + headH + 2;
            if (t != nullptr) assistBtn.setBounds (segChan.withHeight (headH).removeFromRight (50).reduced (2, 1));
            auto c = segChan.withTrimmedTop (headH + 4).reduced (3, 0);
            eq.setBounds (c.removeFromTop (eqH));
            c.removeFromTop (4);
            dyn.setBounds (c.removeFromTop (rowsH));
            if (useSends) sendRows.setBounds (segSends.withTrimmedTop (headH + 2).reduced (3, 0));
        }
    }

    bool useInst = true, useDyn = true, useSends = true, hasPrint = false, low = false, lessDyn = false, lessInst = false;
    static constexpr int headH = 15, waveLeast = 60;
    Rectangle<int> segInst, segIns, segChan, segSends, segPre, segWave;
    bool preOpen = false, waveOpen = false;
    /* a section that opens and closes: its line with a small arrow */
    void drawFold (Graphics& g, Rectangle<int> r, const String& name, bool isOpen, bool lit) const
    {
        if (r.isEmpty() || t == nullptr) return;
        drawSegment (g, r, name);
        auto a = r.withHeight (headH).toFloat().removeFromRight (16.0f).withSizeKeepingCentre (7.0f, 5.0f);
        Path p;
        if (isOpen) p.addTriangle (a.getX(), a.getY(), a.getRight(), a.getY(), a.getCentreX(), a.getBottom());
        else p.addTriangle (a.getX() + 1.0f, a.getY() - 1.0f, a.getRight() - 1.0f, a.getCentreY(), a.getX() + 1.0f, a.getBottom() + 1.0f);
        g.setColour (lit ? s.colourOf (*t) : DIM); g.fillPath (p);
    }
    bool preLit() const { auto* p = s.preOf (t); if (p != nullptr) for (int i = 0; i < PrePlugin::count; ++i) if (p->isSet (i)) return true; return false; }
    /* the foot under the name: to the left, fold, to the right */
    int footH() const { return alone ? 2 : 14; }
    int footAt (Point<int> p) const { if (alone || t == nullptr || p.y < getHeight() - footH() || p.x < 0 || p.x >= getWidth() || p.y >= getHeight()) return -1; const int k = jlimit (0, 2, p.x * 3 / jmax (1, getWidth())); return ! onMove && k != 1 ? 1 : k; }
    bool atEdge (Point<int> p) const { return ! alone && t != nullptr && ! folded() && p.x >= getWidth() - 5 && p.x < getWidth() && p.y < getHeight() - footH(); }
    void drawFoot (Graphics& g) const
    {
        auto f = getLocalBounds().removeFromBottom (footH()).toFloat().reduced (1.0f, 0.5f);
        g.setGradientFill (ColourGradient (theme::dark (0xff14171b), 0, f.getY(), theme::dark (0xff090b0d), 0, f.getBottom(), false)); g.fillRect (f);
        if (t == nullptr || alone) return;
        const float w = f.getWidth() / 3.0f;
        for (int k = 0; k < 3; ++k)
        {
            if (! onMove && k != 1) continue;
            auto c = f.withX (f.getX() + w * (float) k).withWidth (w);
            const bool over = foot == k;
            if (over) { g.setColour (GLOW.withAlpha (0.14f)); g.fillRect (c); }
            const auto m = c.getCentre();
            Path p;
            if (k == 0) p.addTriangle (m.x + 2.5f, m.y - 3.5f, m.x + 2.5f, m.y + 3.5f, m.x - 3.0f, m.y);
            else if (k == 2) p.addTriangle (m.x - 2.5f, m.y - 3.5f, m.x - 2.5f, m.y + 3.5f, m.x + 3.0f, m.y);
            else { p.addTriangle (m.x - 7.0f, m.y - 3.0f, m.x - 7.0f, m.y + 3.0f, m.x - 2.5f, m.y); p.addTriangle (m.x + 7.0f, m.y - 3.0f, m.x + 7.0f, m.y + 3.0f, m.x + 2.5f, m.y); p.addRectangle (m.x - 0.5f, m.y - 3.5f, 1.0f, 7.0f); }
            g.setColour (over ? GLOW : DIM.withAlpha (0.75f)); g.fillPath (p);
            if (k > 0 && onMove) { g.setColour (theme::dark (0xff000000)); g.fillRect (c.getX(), c.getY() + 2.0f, 1.0f, c.getHeight() - 4.0f); }
        }
    }
    /* the instrument (or the sampler / kit) of the track: shown in its own segment, not among the inserts */
    te::Plugin* instrument() const
    {
        if (t == nullptr) return nullptr;
        for (auto* p : inserts()) if (p->isSynth() || dynamic_cast<te::SamplerPlugin*> (p) != nullptr) return p;
        return nullptr;
    }
    Array<te::Plugin*> effectsOnly() const { auto a = inserts(); if (useInst) a.removeFirstMatchingValue (instrument()); return a; }
    /* OPEN MASTERING (MasterGate.h): the way to the best room of the house. It fills the master's whole top segment */
    Rectangle<float> masterButton() const
    {
        if (t != nullptr || compact || ! gateOn) return {};
        if (simple) return { 5.0f, 6.0f, (float) getWidth() - 10.0f, (float) jlimit (38, 60, pan.getY() - 12) };
        return (segPre.isEmpty() ? segInst : segInst.getUnion (segPre)).toFloat().reduced (1.0f, 0.0f);      /* (the master has no PRE: that line is free) */
    }
    MasterGate gate;
    Rectangle<float> instSlot() const { return segInst.withTrimmedTop (headH + 1).reduced (3, 1).toFloat(); }
    void drawSegment (Graphics& g, Rectangle<int> r, const String& name) const
    {
        if (r.isEmpty()) return;
        g.setColour (theme::dark (0xff0a0b0d));
        g.fillRect (r);
        auto h = r.removeFromTop (headH);
        g.setColour (theme::dark (0xff16181c));
        g.fillRect (h);
        print (g, name, h.toFloat().reduced (5, 0), Justification::centredLeft, 9.0f, DIM);
        g.setColour (theme::dark (0xff000000));
        g.drawHorizontalLine (r.getBottom(), (float) r.getX(), (float) r.getRight());
    }

    void paint (Graphics& g) override
    {
        auto b = getLocalBounds();
        const bool sel = t != nullptr && t == s.selectedTrack();
        coat (g, b, getTopLevelComponent()->getLocalBounds(), (uint32) (60 + idx), sel ? COAT_HI : COAT);
        CityWindow::shine (g, *this);
        const Colour col = t != nullptr ? s.colourOf (*t) : GLOW;
        g.setColour (col.withSaturation (col.getSaturation() * 0.75f).withMultipliedBrightness (0.85f));
        g.fillRect (b.removeFromTop (3));
        g.setColour (theme::dark (0xff000000));
        g.drawVerticalLine (getWidth() - 1, 0, (float) getHeight());

        if (folded())
        {
            /* a thin line: the colour, the name from bottom to top, the level */
            Graphics::ScopedSaveState st (g);
            const float bottom = meterArea().getY() - 10.0f;
            g.addTransform (AffineTransform::rotation (-MathConstants<float>::halfPi, 0, 0).translated ((float) getWidth() * 0.5f - 8.0f, bottom));
            print (g, t->getName().toUpperCase(), Rectangle<float> (0, 0, jmin (260.0f, bottom - 14.0f), 16.0f), Justification::centredLeft, 11.0f, sel ? TEXT : col.interpolatedWith (TEXT, 0.4f));
        }
        else if (! compact)
        {
            auto all = inserts();
            const bool hasMastering = t != nullptr || std::any_of (all.begin(), all.end(), [] (auto* p) { return Session::isStreamPlugin (*p); });
            auto plugins = simple ? all : effectsOnly();
            if (! simple)
            {
                auto* inst = instrument();
                const bool audioIn = t != nullptr && inst == nullptr;
                if (t != nullptr) drawSegment (g, segInst, audioIn ? "INPUT" : "INSTRUMENT");
                drawFold (g, segPre, "PRE", preOpen, preLit());
                drawSegment (g, segIns, "INSERTS");
                drawFold (g, segWave, "WAVE", waveOpen, waveOpen);
                drawSegment (g, segChan, "CHANNEL");
                if (hasSends()) drawSegment (g, segSends, "SENDS");
                auto ir = instSlot();
                if (useInst && t != nullptr) { g.setColour (theme::dark (0xff08090b)); g.fillRect (ir); }
                if (! useInst || t == nullptr) {}
                else if (inst != nullptr)
                {
                    g.setColour (col); g.fillRect (ir.withWidth (3.0f));
                    g.setColour (inst->isEnabled() ? TEXT : DIM);
                    g.setFont (font (10.5f, false));
                    g.drawFittedText (inst->getName(), ir.reduced (7, 0).toNearestInt(), Justification::centredLeft, 1, 0.8f);
                }
                else print (g, s.isArmed (*t) ? "AUDIO IN  -  ARMED" : "AUDIO IN", ir.reduced (7, 0), Justification::centredLeft, 9.5f, DIM);
            }
            for (int i = 0; i < slots(); ++i)
            {
                auto r = slot (i);
                if (i > plugins.size() + (hasMastering ? 0 : 1)) break;      /* free slots stay quiet: only what is there and + INSERT have a frame */
                g.setColour (theme::dark (0xff08090b));
                g.fillRect (r);
                g.setColour (LINE);
                g.drawRect (r, 1.0f);
                g.setFont (font (10.5f, false));
                if (i < plugins.size())
                {
                    auto* p = plugins[i];
                    const bool inst = p->isSynth() || dynamic_cast<te::SamplerPlugin*> (p) != nullptr;
                    g.setColour ((inst ? col : insertIsOn (*p) ? GLOW : DIM).withAlpha (0.9f));
                    g.fillRect (r.withWidth (2.0f));
                    g.setColour (insertIsOn (*p) ? TEXT : DIM);
                    g.drawFittedText (p->getName(), r.reduced (6, 0).toNearestInt(), Justification::centredLeft, 1, 0.8f);
                }
                else if (! hasMastering && i == plugins.size())
                {
                    g.setColour (DIM);
                    g.drawFittedText ("STR34M1X: get it in P0RT4L", r.reduced (5, 0).toNearestInt(), Justification::centredLeft, 1, 0.7f);
                }
                else if (i == plugins.size() + (hasMastering ? 0 : 1) && s.pro())
                {
                    g.setColour (DIM);
                    g.drawText ("+ INSERT", r, Justification::centred);
                }
            }
        }

        if (! sends.isEmpty())
        {
            print (g, "REVERB", sendRow.toFloat().removeFromLeft (sendRow.getWidth() * 0.5f).withHeight (12), Justification::centred, 9.0f, DIM);
            print (g, "DELAY", sendRow.toFloat().withTrimmedLeft (sendRow.getWidth() * 0.5f).withHeight (12), Justification::centred, 9.0f, DIM);
        }
        if (dragHover) { g.setColour (WARN.withAlpha (0.25f)); g.fillRect (compArea()); g.setColour (WARN); g.drawRect (compArea(), 1.5f); }

        /* the meter: two slim bars that glow like phosphor behind smoked glass - a muted cyan, warm amber only near
           the top, red only when it really clips; what fell back still glows a moment (afterglow) */
        auto m = meterArea();
        g.setColour (theme::dark (0xff040405));
        g.fillRoundedRectangle (m, jmin (5.0f, m.getWidth() * 0.5f));
        const Colour cool = theme::lampTint (GLOW.withSaturation (GLOW.getSaturation() * 0.7f).withMultipliedBrightness (0.85f), (uint32) (500 + idx), 0);
        const Colour warm = theme::lampTint (Colour (0xffd9a441), (uint32) (500 + idx), 1);
        /* two slim light pipes like the fader's: rounded, a soft halo, cool cyan warming to amber at the top */
        const float pw = jmin (3.0f, (m.getWidth() - 5.0f) / 2.0f);
        for (int c = 0; c < 2; ++c)
        {
            const float x = m.getCentreX() + (c == 0 ? -pw - 1.0f : 1.0f);
            auto bar = Rectangle<float> (x, m.getY() + 3.0f, pw, m.getHeight() - 6.0f);
            g.setColour (cool.withAlpha (0.06f));
            g.fillRoundedRectangle (bar, pw * 0.5f);
            const float after = dbToNorm (glowLevel[c]);
            if (after > 0.0f)
            {
                g.setColour (cool.withAlpha (0.14f));
                g.fillRoundedRectangle (bar.withTop (bar.getBottom() - after * bar.getHeight()), pw * 0.5f);
            }
            const float norm = dbToNorm (level[c]);
            if (norm <= 0.0f) continue;
            auto lit = bar.withTop (bar.getBottom() - norm * bar.getHeight());
            g.setColour (cool.withAlpha (0.12f));
            g.fillRoundedRectangle (lit.expanded (1.5f, 0.5f), pw);
            ColourGradient gr (cool.withAlpha (0.5f), 0, bar.getBottom(), warm, 0, bar.getY(), false);
            gr.addColour (jlimit (0.01, 0.97, (double) dbToNorm (-12.0f)), cool.withAlpha (0.9f));
            gr.addColour (jlimit (0.02, 0.98, (double) dbToNorm (-3.0f)), cool.interpolatedWith (warm, 0.6f));
            gr.addColour (0.995, level[c] > -0.3f ? REC.withSaturation (0.75f) : warm);
            g.setGradientFill (gr);
            g.fillRoundedRectangle (lit, pw * 0.5f);
            g.setColour (Colours::white.withAlpha (0.4f));
            g.fillRoundedRectangle (lit.withHeight (jmin (3.0f, lit.getHeight())), pw * 0.5f);
        }
        theme::dust (g, m, (uint32) (900 + idx * 37), 1.4f);
        if (peak > -90)
        {
            const float py = m.getBottom() - dbToNorm (peak) * m.getHeight();
            g.setColour ((peak > -0.1f ? REC : TEXT).withAlpha (0.25f));
            g.fillRect (m.getX(), py - 1.0f, m.getWidth(), 3.0f);
            g.setColour (peak > -0.1f ? REC : TEXT.withAlpha (0.85f));
            g.fillRect (m.getX(), py, m.getWidth(), 1.0f);
        }

        drawFoot (g);
        if (folded())
        {
            g.setColour (t->isMuted (false) ? WARN : t->isSolo (false) ? GLOW : col.withAlpha (0.8f));
            g.fillRect (getLocalBounds().toFloat().withTrimmedBottom ((float) footH() + 2.0f).removeFromBottom ((float) nameH() - (float) footH() - 2.0f).reduced (2.0f, 0));
            return;
        }
        if (t != nullptr && ! folded()) if (const int n = s.mixFaderOf (*t); n > 0)      /* this fader of the controller moves it now */
        {
            const auto b = Rectangle<float> ((float) fader.getX() + 3.0f, (float) fader.getY() + 1.0f, n > 9 ? 16.0f : 12.0f, 12.0f);
            g.setColour (GLOW.withAlpha (0.16f)); g.fillRoundedRectangle (b, 2.5f); g.setColour (GLOW.withAlpha (0.7f)); g.drawRoundedRectangle (b, 2.5f, 1.0f);
            print (g, String (n), b, Justification::centred, 9.0f, GLOW);
        }
        auto ro = readouts();
        auto* v = vol();
        const float db = v != nullptr ? v->getVolumeDb() : 0.0f;
        g.setColour (theme::dark (0xff040405));
        g.fillRect (ro);
        g.setFont (mono (compact ? 10.0f : 11.5f));
        auto left = ro.withWidth (ro.getWidth() * 0.5f), right = ro.withTrimmedLeft (ro.getWidth() * 0.5f);
        g.setColour (GLOW);
        g.drawText (db <= -99 ? String ("-inf") : String (db, 1), left, Justification::centred);
        g.setColour (peak > -0.1f ? REC : DIM);
        g.drawText (peak <= -90 ? String ("-") : String (peak, 1), right, Justification::centred);
        g.setColour (LINE);
        g.drawVerticalLine ((int) right.getX(), ro.getY() + 3, ro.getBottom() - 3);

        auto name = getLocalBounds().removeFromBottom (nameH()).withTrimmedBottom (footH()).toFloat();
        /* the name plate: the channel's colour as a lit panel, not paint - muted, darker at the bottom */
        if (t != nullptr)
        {
            const Colour plate = col.withSaturation (col.getSaturation() * 0.7f).withMultipliedBrightness (sel ? 0.95f : 0.72f);
            auto nr = name.reduced (1, 1);
            g.setGradientFill (ColourGradient (plate, 0, nr.getY(), plate.darker (0.45f), 0, nr.getBottom(), false));
            g.fillRect (nr);
            g.setColour (Colours::white.withAlpha (sel ? 0.35f : 0.18f));
            g.fillRect (nr.withHeight (1.0f));
        }
        else { g.setColour (theme::dark (0xff1c2026)); g.fillRect (name.reduced (1, 1)); }
        const String label = t != nullptr ? t->getName() : String ("MASTER");
        print (g, label, name.reduced (4, 0), Justification::centred, compact ? 10.5f : 12.0f, t != nullptr ? theme::dark (0xff050607) : TEXT);
    }

    /* drag a track's name onto another track's compressor: the second one ducks under the first (sidechain) */
    void mouseMove (const MouseEvent& e) override
    {
        const bool onGate = masterButton().contains (e.position); gate.hover (onGate, e.position.x - (float) gate.getX());
        const int f = folded() ? 1 : footAt (e.getPosition());
        if (f != foot) { foot = f; repaint (getLocalBounds().removeFromBottom (footH())); }
        setMouseCursor (onGate ? MouseCursor::PointingHandCursor : atEdge (e.getPosition()) ? MouseCursor::LeftRightResizeCursor : MouseCursor::NormalCursor);
    }
    void mouseExit (const MouseEvent&) override { gate.hover (false, 0); if (foot >= 0) { foot = -1; repaint (getLocalBounds().removeFromBottom (footH())); } }
    void mouseDoubleClick (const MouseEvent& e) override
    {
        if (atEdge (e.getPosition())) { t->state.removeProperty (wideID, nullptr); if (onLayout) onLayout(); }
    }
    void mouseUp (const MouseEvent&) override { widening = 0; }
    void mouseDrag (const MouseEvent& e) override
    {
        if (widening > 0)
        {
            const float least = (float) (compact ? 76 : 118), w = jlimit (least, 420.0f, (float) (widening + e.getDistanceFromDragStartX()));
            t->state.setProperty (wideID, w / least, nullptr);
            if (onLayout) onLayout();
            return;
        }
        if (footAt (e.getMouseDownPosition()) >= 0) return;
        if (t != nullptr && e.mouseDownPosition.y > getHeight() - nameH() && e.getDistanceFromDragStart() > 6)
            if (auto* c = DragAndDropContainer::findParentDragContainerFor (this))
                if (! c->isDragAndDropActive()) c->startDragging ("track:" + t->itemID.toString(), this);
    }
    Rectangle<float> compArea() const { if (compact || simple || low) return {};
        return dyn.rowBounds (jmin ((int) ChannelRows::compRow, (int) dyn.rows.size() - 1)).translated (dyn.getX(), dyn.getY()).toFloat(); }
    bool isInterestedInDragSource (const SourceDetails& d) override { return t != nullptr && (isFx (d) || (! compact && d.description.toString().startsWith ("track:") && d.sourceComponent.get() != this)); }
    static bool isFx (const SourceDetails& d) { return d.description.toString().startsWith ("fx:"); }   /* an effect from the shelf */
    /* dropped on the COMP: sidechain; anywhere else on a strip: the dragged channel moves to this place (Cubase) */
    void itemDragMove (const SourceDetails& d) override
    {
        if (isFx (d)) { if (! fxHover) { fxHover = true; repaint(); } return; }
        const bool h = compArea().contains (d.localPosition.toFloat());
        const int side = h ? 0 : (d.localPosition.x < getWidth() / 2 ? -1 : 1);
        if (h != dragHover || side != dropSide) { dragHover = h; dropSide = side; repaint(); }
    }
    void itemDragExit (const SourceDetails&) override { dragHover = fxHover = false; dropSide = 0; repaint(); }
    void itemDropped (const SourceDetails& d) override
    {
        dragHover = false;
        const int side = dropSide;
        dropSide = 0;
        if (isFx (d))
        {
            fxHover = false; repaint();
            if (auto* desc = draggedEffect (s, d.description.toString())) { const PluginDescription keep (*desc); s.selectTrack (t); auto* p = s.addEffect (*t, keep); if (! compact) openNew (p); }
            return;
        }
        const auto id = te::EditItemID::fromVar (d.description.toString().fromFirstOccurrenceOf ("track:", false, false));
        if (auto* src = dynamic_cast<te::AudioTrack*> (te::findTrackForID (*s.edit, id)); src != nullptr)
        {
            if (compArea().contains (d.localPosition.toFloat())) s.setSidechain (*t, src);
            else if (side != 0) s.moveTrackNextTo (*src, *t, side > 0);
        }
        repaint();
    }
    void paintOverChildren (Graphics& g) override
    {
        if (fxHover) { g.setColour (theme::GLOW.withAlpha (0.10f)); g.fillRect (getLocalBounds()); g.setColour (theme::GLOW); g.drawRect (getLocalBounds(), 2); }
        if (dropSide == 0) return;
        const float x = dropSide < 0 ? 1.5f : (float) getWidth() - 1.5f;
        g.setColour (theme::GLOW.withAlpha (0.25f));
        g.fillRect (Rectangle<float> (dropSide < 0 ? 0.0f : (float) getWidth() - 10.0f, 0, 10.0f, (float) getHeight()));
        g.setColour (theme::GLOW);
        g.drawLine (x, 0, x, (float) getHeight(), 3.0f);
    }

    /* right-click a fader, pan, M or S: move or press it on the controller, and it is this channel's (MixMap.h) */
    void teachMenu (PopupMenu& m)
    {
        auto* se = &s;
        m.addSectionHeader ("YOUR CONTROLLER");
        if (t == nullptr)
        {
            m.addItem ("Teach: a fader for the MASTER", [se] { se->mixTeach (mixmap::master); });
            m.addItem ("Forget it", se->mixCount (mixmap::master) > 0, false, [se] { se->mixForget (mixmap::master); });
        }
        else
        {
            const auto id = t->itemID;
            auto at = [se, id] { const auto all = se->mixChannels(); for (int i = 0; i < all.size(); ++i) if (all[i]->itemID == id) return i % se->mixBankSize() == se->mixFaderOf (*all[i]) - 1 ? se->mixFaderOf (*all[i]) - 1 : i; return -1; };
            for (auto [name, kind] : { std::pair<const char*, int> { "Teach: a fader for the volume", mixmap::volume }, { "Teach: a knob for the pan", mixmap::pan }, { "Teach: a button for MUTE", mixmap::mute }, { "Teach: a button for SOLO", mixmap::solo }, { "Teach: a button for REC", mixmap::arm } })
                m.addItem (name, [se, at, k = kind] { if (const int i = at(); i >= 0) se->mixTeach (k, i); });
            m.addSeparator();
            m.addItem ("Forget this channel's", se->mixFaderOf (*t) > 0, false, [se, at] { if (const int i = at(); i >= 0) for (int k = mixmap::volume; k <= mixmap::arm; ++k) se->mixForget (k, i); });
        }
        m.addSeparator();
        m.addItem ("Teach all faders, from left to right", [se] { se->mixTeach (mixmap::volume, 0, true); });
    }

    void mouseDown (const MouseEvent& e) override
    {
        /* (from a message of its own: the mixer may build its channels anew, and this one is gone then) */
        auto later = [this] (std::function<void (MixStrip&)> f) { MessageManager::callAsync ([me = Component::SafePointer<MixStrip> (this), f] { if (me != nullptr) f (*me); }); };
        if (folded() && ! e.mods.isPopupMenu()) { later ([] (MixStrip& m) { m.setFolded (false); }); return; }
        if (const int f = footAt (e.getPosition()); f >= 0 && ! e.mods.isPopupMenu())
        {
            if (f == 1) later ([] (MixStrip& m) { m.setFolded (true); });
            else later ([f] (MixStrip& m) { if (m.onMove) m.onMove (f == 0 ? -1 : 1); });
            return;
        }
        if (atEdge (e.getPosition())) { widening = getWidth(); return; }
        for (auto* what : { "pre", "wave" })
            if (t != nullptr && (String (what) == "pre" ? segPre : segWave).withHeight (headH).contains (e.getPosition()))
            {
                pressFold (what);
                return;
            }
        if (t != nullptr && e.y > getHeight() - nameH())
        {
            s.selectTrack (t);
            if (e.mods.isPopupMenu())
            {
                /* the strip's VCA: none, one of the VCAs, or a new one */
                PopupMenu m, v;
                const int cur = s.vcaOf (*t);
                v.addItem ("None", true, cur == 0, [this] { s.assignVca (*t, 0); });
                for (auto& x : s.vcas()) v.addItem (x.name, true, cur == x.id, [this, id = x.id] { s.assignVca (*t, id); });
                v.addSeparator();
                v.addItem ("New VCA", [this] { s.assignVca (*t, s.addVca()); });
                m.addSubMenu ("VCA", v);
                if (! Session::isReturnTrack (*t)) { PopupMenu c; teachMenu (c); m.addSubMenu ("Your controller", c); }
                m.addItem ("AUTO GAIN: all channels at the right level ...", [se = &s] { if (se->openGain) se->openGain(); });
                if (Session::isReturnTrack (*t))
                {
                    const int bus = (int) t->state[Session::returnProperty()];
                    bool used = false; for (auto* x : s.tracks()) used |= ! Session::isReturnTrack (*x) && s.sendLevel (*x, bus) > 0.001f;
                    const auto id = t->itemID; auto* se = &s;
                    m.addItem (used ? "Remove (a channel still sends to it)" : "Remove (a send brings it back)", ! used, false, [se, id] { for (auto* x : se->tracks()) if (x->itemID == id) { se->deleteTrack (x); break; } });
                }
                m.showMenuAsync ({});
            }
            return;
        }
        if (masterButton().contains (e.position)) { if (onOpenMastering) onOpenMastering(); return; }
        if (compact) return;
        if (t != nullptr && ! simple && useInst && instSlot().contains (e.position))
        {
            if (auto* inst = instrument())
            {
                te::Plugin::Ptr p (inst);
                if (! e.mods.isPopupMenu()) { openPluginWindow (*p); return; }
                PopupMenu m;
                m.addItem ("Open", [p] { openPluginWindow (*p); });
                m.addItem ("Bypass", true, ! insertIsOn (*p), [this, p] { insertSetOn (*p, ! insertIsOn (*p)); repaint(); });
                m.showMenuAsync ({});
            }
            return;
        }
        auto plugins = simple ? inserts() : effectsOnly();
        for (int i = 0; i < slots(); ++i)
        {
            if (! slot (i).contains (e.position)) continue;
            if (i < plugins.size())
            {
                te::Plugin::Ptr p = plugins[i];
                if (e.mods.isPopupMenu())
                {
                    PopupMenu m;
                    m.addItem ("Open", [p] { openPluginWindow (*p); });
                    m.addItem ("Bypass", true, ! insertIsOn (*p), [this, p] { insertSetOn (*p, ! insertIsOn (*p)); repaint(); });
                    match::addTo (m, p, [this] { repaint(); });
                    m.addSeparator();
                    m.addItem ("Remove", ! Session::isMasteringPlugin (*p), false, [this, p] { p->deleteFromParent(); s.changed(); });
                    m.showMenuAsync ({});
                }
                else openPluginWindow (*p);
            }
            else if (s.pro())
            {
                host.showEffectMenu ([this] (const PluginDescription& d) {
                    if (t != nullptr) { auto* p = s.addEffect (*t, d); if (! compact) openNew (p); }
                    else if (auto p = s.edit->getPluginCache().createNewPlugin (te::ExternalPlugin::xmlTypeName, d))
                    { s.edit->getMasterPluginList().insertPlugin (p, -1, nullptr); s.changed(); }
                });
            }
            return;
        }
    }

public:
    std::function<void()> onOpenMastering;
    /* WAVE at this height (PRO): its word is there, each click does what one sees. "": all good */
    String waveTest()
    {
        auto press = [this] { const auto p = segWave.withHeight (headH).getCentre().toFloat(); const auto src = Desktop::getInstance().getMainMouseSource();
            mouseDown (MouseEvent (src, p, ModifierKeys (ModifierKeys::leftButtonModifier), 0, 0, 0, 0, 0, this, this, Time::getCurrentTime(), p, Time::getCurrentTime(), 1, false)); MessageManager::getInstance()->runDispatchLoopUntil (80); };
        const int had = s.uiSetting ("mix.wave", 1), pre = s.uiSetting ("mix.pre", 0); String bad;
        s.setUiSetting ("mix.wave", 1); s.setUiSetting ("mix.pre", 0); if (onLayout) onLayout();
        if (segWave.isEmpty()) bad = "the word WAVE is not there";
        else
        {
            if (waveOpen) press();
            if (waveOpen) bad = "open, a click does not close it";
            press(); if (bad.isEmpty() && ! (waveOpen && tube.isVisible() && tube.getHeight() >= waveLeast - 6)) bad = "a click does not open it";
            if (bad.isEmpty() && (numSlots < 2 || fader.getHeight() < 110 || eq.getHeight() < 28 || segIns.intersects (segWave) || segWave.intersects (segChan) || segChan.getBottom() > pan.getY() || (! segSends.isEmpty() && segSends.getBottom() > pan.getY()))) bad = "open, but it does not fit";
            press(); if (bad.isEmpty() && waveOpen) bad = "the next click does not close it";
            s.setUiSetting ("mix.pre", 1); if (onLayout) onLayout(); press(); if (bad.isEmpty() && ! waveOpen) bad = "with PRE open a click does not open it";
        }
        s.setUiSetting ("mix.wave", had); s.setUiSetting ("mix.pre", pre); if (onLayout) onLayout();
        return bad;
    }
    bool foldTest()      /* PRE clicked twice, as the mouse does it (PRO, a tall window) */
    {
        if (segPre.isEmpty()) return false;
        Component::SafePointer<MixStrip> me (this);
        const int h0 = segPre.getHeight();
        auto click = [me] {
            if (me == nullptr) return -1;
            const auto p = me->segPre.withHeight (8).getCentre().toFloat(); const auto now = Time::getCurrentTime();
            me->mouseDown (MouseEvent (Desktop::getInstance().getMainMouseSource(), p, ModifierKeys::leftButtonModifier, 0, 0, 0, 0, 0, me.getComponent(), me.getComponent(), now, p, now, 1, false));
            MessageManager::getInstance()->runDispatchLoopUntil (60);
            return me != nullptr ? me->segPre.getHeight() : -1;
        };
        const int h1 = click(), h2 = click();
        std::printf ("mixer: PRE %d -> %d -> %d\n", h0, h1, h2);
        return h1 != h0 && h2 == h0;
    }
    void demoLevels (float l, float r, float afterglow) { level[0] = l; level[1] = r; glowLevel[0] = glowLevel[1] = afterglow; peak = jmax (l, r) + 2.0f; repaint(); }   /* screenshots */
private:
    Session& s;
    Host& host;
    te::AudioTrack* t;
    int idx;
    bool compact;
    ArtKnob pan;
    ChannelRows dyn { s }, sendRows { s }, preRows { s };
    ArtFader fader;
    EqDisplay eq;
    lightwave::Tube tube;
    float waveLive = 0, waveLevel[2] {};
    bool wasFolded = false;
    int lastBeat = 0, foot = -1, widening = 0;
    CapButton mute, solo, assistBtn { "ASSIST", 905u }, printOn { "PRINT", 907u };
    OwnedArray<ArtKnob> sends;
    Rectangle<int> sendRow;
    bool dragHover = false, fxHover = false;
    int dropSide = 0;   /* -1: lands left of this strip, 1: right of it */
    bool hasSends() const { return t != nullptr && ! Session::isReturnTrack (*t); }
    te::LevelMeasurer::Client client;
    te::LevelMeasurer* measurer = nullptr;
    te::Plugin::Ptr meterPlug;                 /* keeps a track's meter alive while attached */
    te::EditPlaybackContext* context = nullptr;
    te::Track::Ptr keepTrack;                  /* the track stays valid while this strip shows it */
    float level[2] = { -100.0f, -100.0f }, glowLevel[2] = { -100.0f, -100.0f }, peak = -100.0f, shown[3] = { 1, 1, 1 };
    int peakHold = 0;
    static constexpr int slotH = 20;

    int topH() const { return t == nullptr && ! compact && simple && gateOn ? 48 : 8; }
    int numSlots = 5, slotTop = 120;
    bool simple = false;
    int slots() const { return s.pro() ? numSlots : jmin (1, numSlots); }
    int nameH() const { return (compact ? 22 : 28) + footH(); }
public:
    Colour colour() const { return t != nullptr ? s.colourOf (*t) : GLOW; }
    float sounds() const { return dbToNorm (jmax (level[0], level[1])); }
private:
    static float dbToNorm (float db) { return jlimit (0.0f, 1.0f, te::decibelsToVolumeFaderPosition (db)); }
    te::VolumeAndPanPlugin* vol() const { return t != nullptr ? t->getVolumePlugin() : s.edit->getMasterVolumePlugin().get(); }

    Array<te::Plugin*> inserts() const
    {
        Array<te::Plugin*> out;
        auto& list = t != nullptr ? t->pluginList : s.edit->getMasterPluginList();
        for (auto* p : list)
            if (dynamic_cast<te::VolumeAndPanPlugin*> (p) == nullptr && dynamic_cast<te::LevelMeterPlugin*> (p) == nullptr && ! Session::isHiddenPlugin (*p)
                && dynamic_cast<te::AuxSendPlugin*> (p) == nullptr && dynamic_cast<te::AuxReturnPlugin*> (p) == nullptr)
                out.add (p);
        return out;
    }

    Rectangle<float> slot (int i) const
    {
        const float y0 = (float) slotTop;
        return { 5.0f, y0 + (float) (i * slotH), (float) getWidth() - 10.0f, (float) slotH - 2.0f };
    }
    Rectangle<float> meterArea() const
    {
        auto f = fader.getBounds().toFloat();
        const float w = compact ? 9.0f : 12.0f;
        if (folded()) return Rectangle<float> (w, f.getHeight() - 8.0f).withCentre (f.getCentre());
        return { f.getRight() + 2, f.getY() + fader.top() - 2, w, fader.travel() + 4 };
    }
    Rectangle<float> readouts() const
    {
        auto f = fader.getBounds();
        return Rectangle<int> (4, f.getBottom() + 2, getWidth() - 8, 19).toFloat();
    }
};

/* =============================================================================== MixView === */
/* a VCA: only a fader (relative to its members' own), its name and how many it moves */
/* a GROUP's channel: the members play through it - fader, pan, M/S, its effects, a meter (Cubase's group channel) */
class GroupStrip : public Component, public SettableTooltipClient, public DragAndDropTarget
{
public:
    /* an effect from the shelf: on the whole group */
    bool isInterestedInDragSource (const SourceDetails& d) override { return MixStrip::isFx (d); }
    void itemDragEnter (const SourceDetails&) override { fxHover = true; repaint(); }
    void itemDragExit (const SourceDetails&) override { fxHover = false; repaint(); }
    void itemDropped (const SourceDetails& d) override
    {
        fxHover = false; repaint();
        if (auto* desc = draggedEffect (s, d.description.toString())) { const PluginDescription keep (*desc); s.addEffect (*g, keep); }
    }
    void paintOverChildren (Graphics& gr) override { if (fxHover) { gr.setColour (theme::GLOW); gr.drawRect (getLocalBounds(), 2); } }
    bool fxHover = false;
    GroupStrip (Session& se, Host& h, te::FolderTrack& folder, int index)
        : s (se), host (h), g (&folder), fader ((uint32) (900 + index * 13)), pan (34.0f, (uint32) (950 + index)),
          mute ("M", (uint32) (960 + index)), solo ("S", (uint32) (970 + index))
    {
        for (auto* c : { (Component*) &fader, (Component*) &pan, (Component*) &mute, (Component*) &solo }) addAndMakeVisible (c);
        const Colour gc = s.groupColour (folder);
        fader.light = gc; pan.light = gc;
        fader.get = [this] { auto* v = g->getVolumePlugin(); return v != nullptr ? te::decibelsToVolumeFaderPosition (v->getVolumeDb()) : 0.0f; };
        fader.set = [this] (float x) { if (auto* v = g->getVolumePlugin()) v->setVolumeDb (te::volumeFaderPositionToDB (x)); repaint(); };
        fader.scaleToPos = [] (float db) { return te::decibelsToVolumeFaderPosition (db); };
        fader.resetTo = te::decibelsToVolumeFaderPosition (0.0f);
        fader.setTooltip ("GROUP: all its tracks together (double-click: 0 dB)");
        pan.bipolar = true;
        pan.get = [this] { auto* v = g->getVolumePlugin(); return v != nullptr ? (v->getPan() + 1.0f) * 0.5f : 0.5f; };
        pan.set = [this] (float x) { if (auto* v = g->getVolumePlugin()) v->setPan (x * 2.0f - 1.0f); };
        pan.resetTo = 0.5f;
        mute.isOn = [this] { return g->isMuted (false); };
        mute.onClick = [this] { g->setMute (! g->isMuted (false)); };
        mute.light = WARN;
        solo.isOn = [this] { return g->isSolo (false); };
        solo.onClick = [this] { g->setSolo (! g->isSolo (false)); };
        setTooltip ("GROUP: its tracks play through here - click + INSERT for an effect on the whole group (reverb on all synths, glue on all drums)");
        for (auto* p : g->pluginList)
            if (auto* lm = dynamic_cast<te::LevelMeterPlugin*> (p)) { meterPlug = lm; measurer = &lm->measurer; measurer->addClient (client); break; }
    }
    ~GroupStrip() override { if (measurer != nullptr) measurer->removeClient (client); }

    void tick()
    {
        for (int c = 0; c < 2; ++c)
        {
            const float db = client.getAndClearAudioLevel (c).dB;
            level[c] = db > level[c] ? db : jmax (-100.0f, level[c] - 1.2f);
        }
        if (level[0] == shown[0] && level[1] == shown[1]) return;
        shown[0] = level[0]; shown[1] = level[1];
        repaint (meter().toNearestInt().expanded (2));
    }

    Array<te::Plugin*> effects() const
    {
        Array<te::Plugin*> out;
        for (auto* p : g->pluginList)
            if (dynamic_cast<te::VolumeAndPanPlugin*> (p) == nullptr && dynamic_cast<te::LevelMeterPlugin*> (p) == nullptr) out.add (p);
        return out;
    }
    /* insert slots like every channel: as many as fit above the pan knob */
    int numSlots() const { return jlimit (1, 8, (pan.getY() - 40) / 20); }
    Rectangle<float> slot (int i) const { return { 5.0f, 34.0f + (float) i * 20.0f, (float) getWidth() - 10.0f, 18.0f }; }
    Rectangle<float> meter() const { auto f = fader.getBounds().toFloat(); return { f.getRight() + 2.0f, f.getY() + 14.0f, 10.0f, f.getHeight() - 28.0f }; }

    void paint (Graphics& gr) override
    {
        auto r = getLocalBounds().toFloat().reduced (1, 0);
        coat (gr, r.toNearestInt(), getTopLevelComponent()->getLocalBounds(), 400);
        CityWindow::shine (gr, *this);
        const Colour gc = s.groupColour (*g);
        gr.setColour (gc.withAlpha (0.08f)); gr.fillRect (r);
        print (gr, "GROUP  " + String (g->getAllSubTracks (false).size()), r.withHeight (28.0f), Justification::centred, 10.0f, DIM);
        auto fxs = effects();
        for (int i = 0; i < numSlots(); ++i)
        {
            auto sr = slot (i);
            gr.setColour (theme::dark (0xff08090b)); gr.fillRect (sr);
            gr.setColour (LINE); gr.drawRect (sr, 1.0f);
            if (i < fxs.size())
            {
                gr.setColour ((fxs[i]->isEnabled() ? GLOW : DIM).withAlpha (0.9f)); gr.fillRect (sr.withWidth (2.0f));
                gr.setColour (fxs[i]->isEnabled() ? TEXT : DIM); gr.setFont (font (10.5f, false));
                gr.drawFittedText (fxs[i]->getName(), sr.reduced (6, 0).toNearestInt(), Justification::centredLeft, 1, 0.8f);
            }
            else if (i == fxs.size()) { gr.setColour (DIM); gr.setFont (font (10.5f, false)); gr.drawText ("+ INSERT", sr, Justification::centred); }
        }
        auto m = meter();
        gr.setColour (theme::dark (0xff040405)); gr.fillRect (m);
        for (int c = 0; c < 2; ++c)
        {
            auto bar = m.reduced (1).withWidth ((m.getWidth() - 3) / 2).translated ((float) c * (m.getWidth() - 1) / 2, 0);
            const float norm = jlimit (0.0f, 1.0f, te::decibelsToVolumeFaderPosition (level[c]));
            gr.setColour (level[c] > -1.0f ? WARN : GLOW);
            gr.fillRect (bar.withTop (bar.getBottom() - norm * bar.getHeight()));
        }
        auto nm = r.removeFromBottom (32.0f);
        gr.setColour (gc.withAlpha (0.9f)); gr.fillRect (nm);
        print (gr, g->getName(), nm.reduced (4, 0), Justification::centred, 11.0f, theme::dark (0xff0b0c0e));
        auto* v = g->getVolumePlugin();
        const float db = v != nullptr ? v->getVolumeDb() : 0.0f;
        print (gr, db <= -95.0f ? String ("-inf") : String (db, 1), r.removeFromBottom (24.0f), Justification::centred, 11.0f, GLOW);
    }
    void resized() override
    {
        auto r = getLocalBounds().withTrimmedBottom (56);
        const int fh = jlimit (150, 290, (int) (getHeight() * 0.36f));
        fader.setBounds (r.removeFromBottom (fh).reduced (20, 0).translated (-6, 0));
        r.removeFromBottom (4);
        auto ms = r.removeFromBottom (24).reduced (6, 0);
        mute.setBounds (ms.removeFromLeft (ms.getWidth() / 2).reduced (2, 1));
        solo.setBounds (ms.reduced (2, 1));
        pan.setBounds (r.removeFromBottom (44).withSizeKeepingCentre (44, 44));

    }
    void mouseDown (const MouseEvent& e) override
    {
        auto fxs = effects();
        for (int i = 0; i < numSlots(); ++i)
            if (slot (i).contains (e.position) && i >= fxs.size())
            {
                host.showEffectMenu ([this] (const PluginDescription& d) { s.addEffect (*g, d); repaint(); });
                return;
            }
        for (int i = 0; i < fxs.size() && i < numSlots(); ++i)
            if (slot (i).contains (e.position))
            {
                te::Plugin::Ptr p (fxs[i]);
                if (! e.mods.isPopupMenu()) { openPluginWindow (*p); return; }
                PopupMenu m;
                m.addItem ("Open", [p] { openPluginWindow (*p); });
                m.addItem ("Bypass", true, ! insertIsOn (*p), [this, p] { insertSetOn (*p, ! insertIsOn (*p)); repaint(); });
                match::addTo (m, p, [this] { repaint(); });
                m.addSeparator();
                m.addItem ("Remove", [this, p] { p->deleteFromParent(); s.changed(); repaint(); });
                m.showMenuAsync ({});
                return;
            }
        if (e.mods.isPopupMenu())
        {
            te::FolderTrack::Ptr keep (g);
            PopupMenu m;
            m.addItem ("Ungroup (the tracks stay)", [this, keep] { s.ungroup (*keep); });
            m.showMenuAsync ({});
        }
    }
private:
    Session& s;
    Host& host;
    te::FolderTrack::Ptr g;
    te::Plugin::Ptr meterPlug;
    te::LevelMeasurer* measurer = nullptr;
    te::LevelMeasurer::Client client;
    float level[2] { -100.0f, -100.0f }, shown[2] { 1.0f, 1.0f };
    ArtFader fader;
    ArtKnob pan;
    CapButton mute, solo;
};

class VcaStrip : public Component
{
public:
    VcaStrip (Session& se, int vcaId, bool compactView) : s (se), id (vcaId), compact (compactView)
    {
        addAndMakeVisible (fader);
        fader.light = Colour (0xffffb020);
        fader.get = [this] { for (auto& v : s.vcas()) if (v.id == id) return te::decibelsToVolumeFaderPosition (v.db); return 0.0f; };
        fader.set = [this] (float x) { s.setVcaDb (id, te::volumeFaderPositionToDB (x)); repaint(); };
        fader.scaleToPos = [] (float db) { return te::decibelsToVolumeFaderPosition (db); };
        fader.resetTo = te::decibelsToVolumeFaderPosition (0.0f);
        fader.setTooltip ("VCA: moves all its tracks together; their own faders stay (double-click: 0 dB)");
    }
    void paint (Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (1, 0);
        coat (g, r.toNearestInt(), getTopLevelComponent()->getLocalBounds(), 300 + id);
        CityWindow::shine (g, *this);
        String name = "VCA";
        float db = 0;
        for (auto& v : s.vcas()) if (v.id == id) { name = v.name; db = v.db; }
        auto nm = r.removeFromBottom (32.0f);
        g.setColour (Colour (0xffffb020).withAlpha (0.85f));
        g.fillRect (nm);
        print (g, name.toUpperCase(), nm, Justification::centred, 11.0f, theme::dark (0xff0b0c0e));
        print (g, String (s.vcaMembers (id)) + " TRACKS", r.removeFromTop (26.0f), Justification::centred, 10.0f, DIM);
        print (g, db <= -95.0f ? String ("-inf") : String (db, 1), r.removeFromBottom (24.0f), Justification::centred, 11.0f, GLOW);
    }
    void resized() override
    {
        auto r = getLocalBounds().withTrimmedTop (30).withTrimmedBottom (60);
        const int fh = jlimit (170, 290, (int) (getHeight() * 0.36f));
        fader.setBounds (r.removeFromBottom (fh).reduced (compact ? 14 : 24, 0));
    }
    void mouseDown (const MouseEvent& e) override
    {
        if (! e.mods.isPopupMenu() && e.y < getHeight() - 32) return;
        PopupMenu m;
        m.addItem ("Rename ...", [this] {
            auto* w = new AlertWindow ("Rename VCA", {}, MessageBoxIconType::NoIcon);
            String cur; for (auto& v : s.vcas()) if (v.id == id) cur = v.name;
            w->addTextEditor ("n", cur);
            w->addButton ("OK", 1, KeyPress (KeyPress::returnKey));
            w->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));
            w->enterModalState (true, ModalCallbackFunction::create ([this, w] (int r) { if (r == 1) s.renameVca (id, w->getTextEditorContents ("n")); }), true);
        });
        m.addItem ("Delete VCA", [this] { s.deleteVca (id); });
        m.showMenuAsync ({});
    }
private:
    Session& s;
    int id;
    bool compact;
    ArtFader fader { 900 };
};

/* a small machine at the foot of the empty space: a bolted plate with a plus in it. A click, the plus turns, and an arm runs
   out with what can be added */
class AddMachine : public Component, public SettableTooltipClient, private Timer
{
public:
    static constexpr int size = 40, plateW = 88, plates = 3;
    std::function<void (int)> onPick;        /* 0 instrument, 1 audio, 2 drums */
    std::function<void()> onWidth;
    AddMachine() { setTooltip ("+ : add a channel - an instrument, an audio track or a drum machine"); setTitle ("Add a channel"); setMouseCursor (MouseCursor::PointingHandCursor); }
    int wanted() const { return size + (open || pos > 0.001f ? plates * (plateW + 4) + 14 : 0); }
    void setOpen (bool o)
    {
        if (o == open) return;
        open = o; since = Time::getMillisecondCounter();
        if (o && onWidth) onWidth();
        startTimerHz (60);
    }
    void jump() { open = true; pos = 1; if (onWidth) onWidth(); repaint(); }      /* for pictures */

    void paint (Graphics& g) override
    {
        const Rectangle<float> box (1.0f, 1.0f, (float) size - 2.0f, (float) size - 2.0f);
        const auto c = box.getCentre();
        if (pos > 0.0f)
        {
            /* two rails and the plates on them, one after the other */
            const float reach = (float) (plates * (plateW + 4) + 8) * jmin (1.0f, pos * 1.25f);
            for (float y : { 11.0f, 27.0f })
            {
                g.setGradientFill (ColourGradient (Colour (0xff3a4148), 0, y, Colour (0xff0d0f12), 0, y + 3.0f, false)); g.fillRect (box.getRight() - 4.0f, y, reach, 3.0f);
                g.setColour (Colours::black.withAlpha (0.6f)); for (float x = 6.0f; x < reach; x += 7.0f) g.fillRect (box.getRight() - 4.0f + x, y + 1.0f, 2.0f, 1.0f);
            }
            static const char* names[] = { "INSTRUMENT", "AUDIO", "DRUMS" };
            for (int i = plates; --i >= 0;)
            {
                const float p = jlimit (0.0f, 1.0f, pos * 1.7f - (float) (plates - 1 - i) * 0.35f), e = 1.0f - std::pow (1.0f - p, 3.0f);
                if (p <= 0.0f) continue;
                const auto r = plate (i).withX (box.getRight() - (float) plateW + 0.0f + e * (plate (i).getX() - box.getRight() + (float) plateW));
                Graphics::ScopedSaveState st (g); g.reduceClipRegion (Rectangle<int> (size - 2, 0, getWidth(), size));
                steel (g, r, over == i);
                for (float x : { r.getX() + 4.5f, r.getRight() - 4.5f }) screw (g, { x, r.getY() + 4.5f }, x + (float) i);
                const bool lit = p > 0.98f;
                g.setColour (lit ? (over == i ? Colours::white : GLOW) : Colour (0xff2a2f36)); g.fillEllipse (r.getX() + 7.0f, r.getCentreY() - 2.0f, 4.0f, 4.0f);
                if (lit) { g.setColour (GLOW.withAlpha (over == i ? 0.35f : 0.18f)); g.fillEllipse (r.getX() + 3.0f, r.getCentreY() - 6.0f, 12.0f, 12.0f); }
                print (g, names[i], r.withTrimmedLeft (14.0f), Justification::centred, 9.5f, over == i ? Colours::white : TEXT.withAlpha (lit ? 0.85f : 0.4f));
            }
        }
        steel (g, box, over == home);
        for (auto p : { Point<float> (6, 6), Point<float> ((float) size - 6, 6), Point<float> (6, (float) size - 6), Point<float> ((float) size - 6, (float) size - 6) }) screw (g, p, p.x * 1.7f + p.y);
        /* the socket: a sunk ring with a ladder of light, the plus cut into the middle */
        const float R = 12.0f;
        g.setGradientFill (ColourGradient (Colour (0xff050608), c.x, c.y - R, Colour (0xff23282e), c.x, c.y + R, false)); g.fillEllipse (c.x - R, c.y - R, R * 2, R * 2);
        g.setColour (Colour (0xff08090b)); g.fillEllipse (c.x - R + 1.5f, c.y - R + 1.5f, R * 2 - 3, R * 2 - 3);
        const float turn = pos * MathConstants<float>::pi * 0.75f;
        for (int i = 0; i < 12; ++i)
        {
            const float a = turn + (float) i * MathConstants<float>::twoPi / 12.0f, on = open ? 1.0f : over == home ? 0.75f : i % 3 == 0 ? 0.4f : 0.12f;
            Path t; t.addRectangle (-0.8f, -R + 2.6f, 1.6f, 2.4f);
            g.setColour (GLOW.withAlpha (on)); g.fillPath (t, AffineTransform::rotation (a).translated (c));
        }
        Path plus; plus.addRoundedRectangle (-5.0f, -1.1f, 10.0f, 2.2f, 0.6f); plus.addRoundedRectangle (-1.1f, -5.0f, 2.2f, 10.0f, 0.6f);
        const auto at = AffineTransform::rotation (turn).translated (c);
        if (open || over == home) { g.setGradientFill (ColourGradient (GLOW.withAlpha (0.35f), c, GLOW.withAlpha (0.0f), c.translated (R - 1.0f, 0), true)); g.fillEllipse (c.x - R + 1, c.y - R + 1, R * 2 - 2, R * 2 - 2); }
        g.setColour (open || over == home ? Colours::white : GLOW.withAlpha (0.8f)); g.fillPath (plus, at);
        theme::dust (g, box, 8123u, 1.3f);
    }
    bool hitTest (int x, int) override { return x < size || pos > 0.5f; }
    void mouseMove (const MouseEvent& e) override { const int o = which (e.position); if (o != over) { over = o; repaint(); } since = Time::getMillisecondCounter(); }
    void mouseExit (const MouseEvent&) override { over = -1; since = Time::getMillisecondCounter(); repaint(); if (open) startTimerHz (60); }
    void mouseUp (const MouseEvent& e) override
    {
        if (e.mods.isPopupMenu() || ! contains (e.getPosition())) return;
        const int o = which (e.position);
        if (o == home) { setOpen (! open); return; }
        if (o >= 0 && open) { setOpen (false); if (onPick) MessageManager::callAsync ([f = onPick, o] { f (o); }); }
    }
private:
    static constexpr int home = 99;
    bool open = false;
    float pos = 0;
    int over = -1;
    uint32 since = 0;
    static Rectangle<float> plate (int i) { return { (float) (size + 4 + i * (plateW + 4)), 5.0f, (float) plateW, (float) size - 10.0f }; }
    int which (Point<float> p) const { if (p.x < (float) size) return home; for (int i = 0; i < plates; ++i) if (plate (i).contains (p)) return i; return -1; }
    static void steel (Graphics& g, Rectangle<float> r, bool lit)
    {
        g.setColour (Colours::black.withAlpha (0.55f)); g.fillPath (chamfer (r.translated (0, 1.5f), 3));
        g.setGradientFill (ColourGradient (Colour (lit ? 0xff333a41 : 0xff272c32), 0, r.getY(), Colour (lit ? 0xff181c20 : 0xff101316), 0, r.getBottom(), false)); g.fillPath (chamfer (r, 3));
        Random n ((int) (r.getX() * 7 + r.getWidth()));      /* brushed: no two lines alike */
        for (float y = r.getY() + 2.0f; y < r.getBottom() - 2.0f; y += 1.0f) { g.setColour (Colours::white.withAlpha (0.018f * n.nextFloat())); g.fillRect (r.getX() + 2.0f, y, r.getWidth() - 4.0f, 1.0f); }
        g.setColour (Colours::white.withAlpha (0.16f)); g.fillRect (r.getX() + 3.0f, r.getY() + 0.6f, r.getWidth() - 6.0f, 0.8f);
        g.setColour (Colour (0xff050608)); g.strokePath (chamfer (r, 3), PathStrokeType (1.0f));
    }
    static void screw (Graphics& g, Point<float> p, float a)
    {
        g.setGradientFill (ColourGradient (Colour (0xff59626b), p.x - 1.5f, p.y - 1.5f, Colour (0xff14171a), p.x + 2, p.y + 2, false)); g.fillEllipse (p.x - 2.0f, p.y - 2.0f, 4.0f, 4.0f);
        Path s; s.addRectangle (-1.6f, -0.35f, 3.2f, 0.7f); g.setColour (Colour (0xff08090b)); g.fillPath (s, AffineTransform::rotation (a).translated (p));
    }
    void timerCallback() override
    {
        const float to = open ? 1.0f : 0.0f;
        pos += jlimit (-0.075f, 0.055f, to - pos);
        if (open && over < 0 && Time::getMillisecondCounter() - since > 6000) setOpen (false);      /* nobody there: it runs back in */
        if (std::abs (to - pos) < 0.001f)
        {
            pos = to;
            if (! open) { stopTimer(); if (onWidth) onWidth(); }
            else if (over >= 0) stopTimer();
        }
        repaint();
    }
};

void MixView::moveStrip (te::EditItemID id, int dir)
{
    /* the next channel on that side changes places with it (a group's own channel is stepped over) */
    int at = -1;
    auto trackAt = [this] (int i) -> te::AudioTrack* { auto* m = dynamic_cast<MixStrip*> (order[i]); return m != nullptr ? m->track() : nullptr; };
    for (int i = 0; i < order.size(); ++i) if (auto* t = trackAt (i)) if (t->itemID == id) at = i;
    if (at < 0) return;
    for (int i = at + dir; isPositiveAndBelow (i, order.size()); i += dir)
        if (auto* other = trackAt (i)) { s.edit->getUndoManager().beginNewTransaction ("Move channel"); s.moveTrackNextTo (*trackAt (at), *other, dir > 0); return; }
}
StringArray MixView::selfCheck()
{
    StringArray bad;
    auto need = [&bad] (bool ok, const String& what) { if (! ok) bad.add (what); };
    auto strip = [this] (te::AudioTrack* t) -> MixStrip* { for (auto* m : strips) if (m->track() == t) return m; return nullptr; };
    auto* a = s.addTrack (nullptr); a->setName ("ONE");
    auto* b = s.addAudioTrack(); b->setName ("TWO");
    s.setSendLevel (*a, 0, 0.4f); s.setSendLevel (*a, 1, 0.3f);
    changeListenerCallback (nullptr); resized();
    auto* rev = s.returnTrack (0, false);
    need (rev != nullptr && docked.size() == 2 && docked.contains (strip (rev)) && ! order.contains (strip (rev)), "the FX channels are docked");
    if (rev != nullptr) need (strip (rev)->getParentComponent() == this && strip (rev)->getRight() <= master->getX() && strip (rev)->getX() >= viewport.getRight(), "left of the MASTER, outside the scrolling part");
    const int w0 = strip (a)->getWidth(), all0 = strip (b)->getX();
    strip (a)->setFolded (true);
    need (strip (a)->getWidth() == MixStrip::foldedW && strip (b)->getX() == all0 - w0 + MixStrip::foldedW, "a folded channel is a thin line and the rest moves up");
    for (auto* c : strip (a)->getChildren()) need (! c->isVisible(), "nothing to grab on a folded channel");
    strip (a)->setFolded (false);
    need (strip (a)->getWidth() == w0 && strip (b)->getX() == all0, "open again as before");
    a->state.setProperty (MixStrip::wideID, 1.8f, nullptr); resized();
    need (strip (a)->getWidth() == roundToInt ((float) w0 * 1.8f) && strip (b)->getWidth() == w0, "one channel wider, the others not");
    a->state.setProperty (MixStrip::wideID, 0.3f, nullptr); resized();
    need (strip (a)->getWidth() == w0, "never narrower than usual");
    a->state.removeProperty (MixStrip::wideID, nullptr);
    auto place = [this] (te::AudioTrack* t) { int i = 0; for (auto* c : order) { if (auto* m = dynamic_cast<MixStrip*> (c); m != nullptr && m->track() == t) return i; ++i; } return -1; };
    const int pa = place (a), pb = place (b);
    moveStrip (a->itemID, 1); changeListenerCallback (nullptr);
    need (place (a) == pb && place (b) == pa, "one place to the right");
    moveStrip (a->itemID, -1); changeListenerCallback (nullptr);
    need (place (a) == pa && place (b) == pb, "and back");
    for (int i = 0; i < 12; ++i) { moveStrip (a->itemID, -1); changeListenerCallback (nullptr); }
    need (place (a) == 0, "stops at the left end");
    while (place (a) < pa) { moveStrip (a->itemID, 1); changeListenerCallback (nullptr); }
    if (rev != nullptr) { strip (rev)->setFolded (true); need (strip (rev)->getWidth() == MixStrip::foldedW, "FX channels fold too"); strip (rev)->setFolded (false); }
    /* the + runs out and back */
    adder->jump(); need (adder->wanted() > AddMachine::size, "the + opens"); adder->setOpen (false);
    resized();
    return bad;
}
String MixView::waveTest() { return strips.isEmpty() ? String ("no channel") : strips[0]->waveTest(); }
bool MixView::foldTest() { return ! strips.isEmpty() && strips[0]->foldTest(); }
void MixView::place (bool inMix, bool elsewhere)
{
    if (big == inMix && masterElsewhere == elsewhere) return;
    big = inMix; masterElsewhere = elsewhere;
    if (master != nullptr) { master->gateOn = big; master->setVisible (big || ! masterElsewhere); master->resized(); master->repaint(); }
    resized();
}
bool MixView::masterShown() const { return master != nullptr && master->isVisible(); }
void MixView::placeCity()
{
    if (city == nullptr) return;
    const auto room = viewport.getBounds();
    const auto space = room.withLeft (jmin (room.getRight(), room.getX() + endOfStrips - AddMachine::size - 6));
    const bool show = CityWindow::wanted() && space.getWidth() >= 150 && space.getHeight() >= 420 && content.getWidth() <= room.getWidth();
    /* it goes on behind the FX channels, up to the MASTER */
    const bool was = city->isVisible();
    if (show) { city->setBounds (space); city->setPlace (room.withRight (masterShown() ? jmax (room.getRight(), master->getX()) : room.getRight())); }
    city->setVisible (show);
    if (was != show) lightOnChannels();
}
void MixView::lightOnChannels()
{
    for (auto* c : order) c->repaint();
    for (auto* c : docked) c->repaint();
    for (auto* c : vcaStrips) c->repaint();
    repaint();
}
Rectangle<int> MixView::cityArea() const { return city != nullptr && city->isVisible() ? city->getBounds() : Rectangle<int>(); }
void MixView::cityFly() { if (city != nullptr) city->fly(); }
void MixView::cityLook (float x, float y, bool storm) { if (city != nullptr) { city->lookFrom (x, y); if (storm) city->strike(); } }
void MixView::cityAfter (double secs) { if (city != nullptr) city->jump (secs); }
void MixView::demoWave() { for (auto* st : strips) st->demoWave(); }
void MixView::openAdder() { adder->jump(); }

MixView::MixView (Session& se, Host& h, bool compactView) : s (se), host (h), compact (compactView)
{
    /* another song is about to replace this one: let go of its meters and tracks first (they die with it) */
    s.beforeSongChange.push_back ([this] { order.clear(); docked.clear(); strips.clear(); groupStrips.clear(); shownGroups.clear(); master.reset(); shown.clear(); });
    if (! compact) { city = std::make_unique<CityWindow>(); addChildComponent (*city);
        city->onShine = [this] { lightOnChannels(); };
        city->room = [this] (std::vector<CityWindow::Mirror>& m) {
            for (auto* st : strips) if (st->isVisible()) m.push_back ({ st->colour(), city->getLocalPoint (st, Point<float> ((float) st->getWidth() * 0.5f, 0)).x, st->sounds() });
        };
    }
    addAndMakeVisible (viewport);
    viewport.setViewedComponent (&content, false);
    viewport.setScrollBarsShown (false, true);
    viewport.setScrollBarThickness (8);
    s.addChangeListener (this);
    adder = std::make_unique<AddMachine>();
    adder->onWidth = [this] {
        resized();
        if (adder->wanted() > AddMachine::size && adder->getRight() > viewport.getViewPositionX() + viewport.getWidth()) viewport.setViewPosition (adder->getRight() - viewport.getWidth(), 0);
    };
    adder->onPick = [this] (int what) {
        if (what == 0) host.showInstrumentMenu ([this] (const PluginDescription* d) { openNew (s.addTrack (d)); });
        else if (what == 1) { if (auto* t = s.addAudioTrack()) host.askInput (*t); }
        else s.newDrumRack();
    };
    content.addAndMakeVisible (*adder);
    rebuild();
    startTimerHz (30);
}

MixView::~MixView() { s.removeChangeListener (this); docked.clear(); }

void MixView::changeListenerCallback (ChangeBroadcaster*)
{
    Array<te::EditItemID> ids;
    for (auto* t : s.tracks()) ids.add (t->itemID);
    Array<int> v;
    for (auto& x : s.vcas()) v.add (x.id);
    Array<te::EditItemID> gids;
    for (auto* gt : s.groups()) gids.add (gt->itemID);
    placeCity();
    if (ids != shown || shownPro != s.pro() || v != shownVcas || gids != shownGroups) rebuild();
    for (auto* st : groupStrips) st->repaint();
    for (auto* st : vcaStrips) st->repaint();
    for (auto* st : strips) st->repaint();
    if (master) master->repaint();
}

void MixView::rebuild()
{
    order.clear();
    docked.clear();
    strips.clear();
    shown.clear();
    groupStrips.clear();
    shownGroups.clear();
    shownPro = s.pro();
    int i = 0, gi = 0;
    std::map<te::FolderTrack*, GroupStrip*> made;
    for (auto* gt : s.groups()) { shownGroups.add (gt->itemID); made[gt] = groupStrips.add (new GroupStrip (s, host, *gt, gi++)); content.addAndMakeVisible (made[gt]); }
    auto ts = s.tracks();
    for (int k = 0; k < ts.size(); ++k)
    {
        auto* t = ts[k];
        shown.add (t->itemID);
        auto* st = strips.add (new MixStrip (s, host, t, i++, compact));
        st->onLayout = [this] { resized(); for (auto* x : strips) { x->resized(); x->repaint(); } if (master) { master->resized(); master->repaint(); } };      /* (PRE and WAVE change nothing about a strip's size: it has to be told) */
        if (Session::isReturnTrack (*t)) { addAndMakeVisible (st); docked.add (st); }      /* REVERB and DELAY belong to all channels: they stand by the MASTER */
        else { content.addAndMakeVisible (st); order.add (st); st->onMove = [this, id = t->itemID] (int dir) { moveStrip (id, dir); }; }
        /* a group ends here when the next track is not in it any more: its channel follows (inner groups first) */
        auto chain = s.groupChain (*t);
        auto next = k + 1 < ts.size() ? s.groupChain (*ts[k + 1]) : Array<te::FolderTrack*>();
        for (int c = chain.size(); --c >= 0;)
            if (! next.contains (chain[c]) && made.count (chain[c]) > 0) order.add (made[chain[c]]);
    }
    vcaStrips.clear();
    shownVcas.clear();
    for (auto& v : s.vcas()) { shownVcas.add (v.id); content.addAndMakeVisible (vcaStrips.add (new VcaStrip (s, v.id, compact))); }
    master = std::make_unique<MixStrip> (s, host, nullptr, 99, compact);
    master->onOpenMastering = [this] { openMastering (true); };
    master->gateOn = big;
    addChildComponent (*master); master->setVisible (big || ! masterElsewhere);
    resized();
}

void MixView::demoMeters()
{
    float l = -14.0f;
    for (auto* st : strips) { st->demoLevels (l, l - 2.5f, l + 5.0f); l += 5.0f; }
    if (master) master->demoLevels (-4.0f, -5.0f, -1.5f);
}

void MixView::timerCallback()
{
    if (! isShowing()) return;
    for (auto* st : strips) st->tick();
    for (auto* st : groupStrips) st->tick();
    if (master) master->tick();
}

MasterGate* MixView::masterGate() { return master != nullptr ? &master->gate : nullptr; }
Rectangle<float> MixView::pressMaster()
{
    if (master == nullptr || ! master->isVisible() || ! isVisible()) return {};
    const auto b = master->masterButton();
    const auto now = Time::getCurrentTime();
    master->mouseDown (MouseEvent (Desktop::getInstance().getMainMouseSource(), b.getCentre(), ModifierKeys::leftButtonModifier, 0, 0, 0, 0, 0, master.get(), master.get(), now, b.getCentre(), now, 1, false));
    return b;
}
void MixView::openMastering (bool open)
{
    if (open && masterPage == nullptr)
    {
        masterPage = std::make_unique<MasterPage> (s);
        masterPage->onClose = [this] { MessageManager::callAsync ([sp = Component::SafePointer<MixView> (this)] { if (sp != nullptr) sp->openMastering (false); }); };
        addAndMakeVisible (*masterPage);
    }
    else if (! open) masterPage.reset();
    resized();
}

void MixView::resized()
{
    auto r = getLocalBounds();
    if (masterPage != nullptr) { masterPage->setBounds (r); masterPage->toFront (false); return; }
    const int w = stripW();
    if (master && master->isVisible()) { master->setBounds (r.removeFromRight (compact ? 92 : 150)); r.removeFromRight (4); }
    for (int i = docked.size(); --i >= 0;) docked[i]->setBounds (r.removeFromRight (static_cast<MixStrip*> (docked[i])->wantedWidth (w)));
    if (! docked.isEmpty()) r.removeFromRight (6);
    viewport.setBounds (r);
    auto widthOf = [w] (Component* c) { if (auto* m = dynamic_cast<MixStrip*> (c)) return m->wantedWidth (w); return jmax (w, 104) + 6; };
    int total = vcaStrips.size() * w + 16 + adder->wanted();
    for (auto* st : order) total += widthOf (st);
    const bool scroll = total > r.getWidth();
    content.setSize (jmax (r.getWidth(), total), r.getHeight() - (scroll ? 8 : 0));
    int x = 0;
    for (auto* st : order)
    {
        const bool grp = dynamic_cast<GroupStrip*> (st) != nullptr;
        const int sw = grp ? jmax (w, 104) : widthOf (st);
        st->setBounds (x, 0, sw, content.getHeight());
        x += sw + (grp ? 6 : 0);
    }
    x += 8;
    for (auto* st : vcaStrips) { st->setBounds (x, 0, w, content.getHeight()); x += w; }
    endOfStrips = x + AddMachine::size;
    placeCity();
    adder->setBounds (vcaStrips.isEmpty() ? x - 2 : x + 4, content.getHeight() - AddMachine::size - 6, adder->wanted(), AddMachine::size);
}

void MixView::paint (Graphics& g)
{
    g.fillAll (BG);
    if (city != nullptr) CityWindow::shine (g, *this);
    auto free = Rectangle<int>::leftTopRightBottom (jmin (viewport.getRight(), endOfStrips + 340), 0, viewport.getRight(), getHeight()).toFloat();
    if (! compact && free.getWidth() > 200 && (city == nullptr || ! city->isVisible())) makerTag (g, free.removeFromBottom (36).reduced (16, 8));
}

/* =================================================================== the CONTROL ROOM on the right === */
ChannelRoom::ChannelRoom (Session& se, Host& h) : s (se), host (h)
{
    s.beforeSongChange.push_back ([this] { picked.reset(); master.reset(); });      /* (as in the mixer: they hold the old song's meters) */
    s.addChangeListener (this);
}
ChannelRoom::~ChannelRoom() { s.removeChangeListener (this); }

void ChannelRoom::visibilityChanged()
{
    if (isVisible()) { refresh(); startTimerHz (30); }
    else { stopTimer(); picked.reset(); master.reset(); }       /* closed it costs nothing */
}

void ChannelRoom::refresh()
{
    if (! isVisible()) return;
    auto* t = s.selectedTrack();
    if (t != nullptr && ! s.tracks().contains (t)) t = nullptr;
    const bool fresh = shownPro != s.pro();
    shownPro = s.pro();
    auto dress = [this] (std::unique_ptr<MixStrip>& m) {
        m->alone = true;
        m->onLayout = [this] { for (auto* x : { picked.get(), master.get() }) if (x != nullptr) { x->resized(); x->repaint(); } };
        addAndMakeVisible (*m);
    };
    bool built = false;
    if (master == nullptr || fresh)
    {
        master = std::make_unique<MixStrip> (s, host, nullptr, 99, false);
        master->gateOn = false;
        dress (master); built = true;
    }
    if ((picked != nullptr ? picked->track() : nullptr) != t || fresh)
    {
        picked.reset();
        if (t != nullptr) { picked = std::make_unique<MixStrip> (s, host, t, jmax (0, s.tracks().indexOf (t)), false); dress (picked); }
        built = true;
    }
    if (built) resized();
    for (auto* x : { picked.get(), master.get() }) if (x != nullptr) x->repaint();
    repaint();
}

te::AudioTrack* ChannelRoom::shown() const { return picked != nullptr ? picked->track() : nullptr; }
Rectangle<int> ChannelRoom::channelArea() const { return picked != nullptr ? picked->getBounds() : Rectangle<int>(); }
Rectangle<int> ChannelRoom::masterArea() const { return master != nullptr ? master->getBounds() : Rectangle<int>(); }
bool ChannelRoom::masteringButton() const { return master != nullptr && (master->gate.isVisible() || ! master->masterButton().isEmpty()); }
bool ChannelRoom::isChannelWhole() const { return picked != nullptr && ! picked->folded() && picked->mute.isVisible(); }
bool ChannelRoom::foldTest() { return picked != nullptr && picked->foldTest(); }
String ChannelRoom::overlaps() const
{
    for (auto* m : { picked.get(), master.get() })
        if (m != nullptr)
        {
            auto kids = m->getChildren();
            for (int i = 0; i < kids.size(); ++i)
            {
                if (! kids[i]->isVisible() || kids[i]->getBounds().isEmpty()) continue;
                if (! m->getLocalBounds().contains (kids[i]->getBounds())) return "outside: " + kids[i]->getBounds().toString();
                for (int k = i + 1; k < kids.size(); ++k)
                    if (kids[k]->isVisible() && kids[i]->getBounds().intersects (kids[k]->getBounds())) return kids[i]->getBounds().toString() + " / " + kids[k]->getBounds().toString();
            }
        }
    return {};
}
void ChannelRoom::demoMeters()
{
    if (picked) picked->demoLevels (-9.0f, -11.5f, -5.0f);
    if (master) master->demoLevels (-4.0f, -5.0f, -1.5f);
}
void ChannelRoom::demoWave() { if (picked) picked->demoWave(); }
void ChannelRoom::timerCallback()
{
    if (! isShowing()) return;
    if (picked) picked->tick();
    if (master) master->tick();
}

void ChannelRoom::resized()
{
    auto r = getLocalBounds().withTrimmedLeft (4).withTrimmedTop (headH);
    const int w = (r.getWidth() - gap) / 2;
    if (master) master->setBounds (r.removeFromRight (w)); else r.removeFromRight (w);
    r.removeFromRight (gap);
    if (picked) picked->setBounds (r);
}

void ChannelRoom::paint (Graphics& g)
{
    g.fillAll (BG);
    auto r = getLocalBounds().withTrimmedLeft (4);
    const int w = (r.getWidth() - gap) / 2;
    auto top = r.removeFromTop (headH);
    coat (g, top, getTopLevelComponent()->getLocalBounds(), 71);
    auto plate = [&g] (Rectangle<int> b, const String& name, Colour c) {
        auto f = b.toFloat().reduced (8.0f, 5.0f);
        g.setColour (c.withAlpha (0.20f)); g.fillRoundedRectangle (f.withWidth (3.0f).expanded (2.0f, 1.0f), 3.0f);
        g.setColour (c); g.fillRoundedRectangle (f.withWidth (3.0f), 1.5f);
        f.removeFromLeft (10.0f);
        print (g, name, f, Justification::centredLeft, 13.0f, TEXT);
    };
    auto* t = shown();
    plate (top.removeFromRight (w), "MASTER", GLOW);
    top.removeFromRight (gap);
    plate (top, t != nullptr ? t->getName().toUpperCase() : String ("-"), t != nullptr ? s.colourOf (*t) : DIM);
    if (t == nullptr)
    {
        auto e = r.withWidth (r.getWidth() - w - gap);
        coat (g, e, getTopLevelComponent()->getLocalBounds(), 72);
        print (g, "Click a track:", e.toFloat().withSizeKeepingCentre ((float) e.getWidth() - 12.0f, 16.0f).translated (0, -9.0f), Justification::centred, 11.0f, DIM);
        print (g, "its channel is here", e.toFloat().withSizeKeepingCentre ((float) e.getWidth() - 12.0f, 16.0f).translated (0, 9.0f), Justification::centred, 11.0f, DIM);
    }
}

/* ============================================================================== MIX ROOM === */
#include "../Monitor.h"

namespace
{
MonitorPlugin* findMonitor (Session& s)
{
    for (auto* p : s.edit->getMasterPluginList()) if (auto* m = dynamic_cast<MonitorPlugin*> (p)) return m;
    return nullptr;
}

void label (Graphics& g, const String& t, Rectangle<int> r)
{
    print (g, t, r.toFloat(), Justification::centredLeft, 10.0f, DIM);
}

/* ---- the channel in detail: big EQ, compressor, inserts, sends (the selected track, or the master) ---- */
struct ChannelDetail : Component, private ChangeListener
{
    ChannelDetail (Session& se, Host& h) : s (se), host (h)
    {
        addAndMakeVisible (addFx); addFx.textHeight = 10.5f;
        for (auto* k : { &dyn, &sendRows }) { addAndMakeVisible (k); k->pitch = 27; }
        addFx.onClick = [this] { if (auto* tr = track()) host.showEffectMenu ([this, tr] (const PluginDescription& d) { openNew (s.addEffect (*tr, d)); }); };
        addFx.setTooltip ("Add an effect to this channel");
        s.addChangeListener (this);
        refresh();
        look.fn = [this] { if (eq != nullptr && ! gone()) eq->tick(); };      /* FOLLOW moves the curve */
        look.startTimerHz (30);
    }
    ~ChannelDetail() override { s.removeChangeListener (this); }
    struct Look : Timer { std::function<void()> fn; void timerCallback() override { fn(); } } look;

    te::Track* track() const { return gone() ? nullptr : t != nullptr ? (te::Track*) t : (te::Track*) s.edit->getMasterTrack(); }
    te::PluginList* list() const { return gone() ? nullptr : t != nullptr ? &t->pluginList : &s.edit->getMasterPluginList(); }
    Array<te::Plugin*> effects() const
    {
        Array<te::Plugin*> out;
        if (auto* l = list())
            for (auto* p : *l)
                if (! Session::isHiddenPlugin (*p) && dynamic_cast<te::VolumeAndPanPlugin*> (p) == nullptr && dynamic_cast<te::LevelMeterPlugin*> (p) == nullptr
                    && dynamic_cast<te::AuxSendPlugin*> (p) == nullptr && dynamic_cast<te::AuxReturnPlugin*> (p) == nullptr)
                    out.add (p);
        return out;
    }

    void changeListenerCallback (ChangeBroadcaster*) override { refresh(); }
    void refresh()
    {
        auto* now = s.selectedTrack();
        if (now != t || eq == nullptr)
        {
            t = now;
            eq = std::make_unique<EqDisplay> (s, t);
            addAndMakeVisible (*eq);
            const Colour c = t != nullptr ? s.colourOf (*t) : GLOW;
            eq->light = c; dyn.light = c; sendRows.light = c;
            auto alive = [this] { return ! gone(); };
            dyn.channel ([this] { return t; }, alive, t == nullptr, true);
            sendRows.sends ([this] { return t; }, alive, true);
            sendRows.setVisible (t != nullptr && ! Session::isReturnTrack (*t));
            resized();
        }
        if (effects().size() != shownFx) { shownFx = effects().size(); resized(); }
        repaint();
        for (auto* c : getChildren()) c->repaint();
    }

    Rectangle<int> insertArea;
    Rectangle<int> row (int i) const { return insertArea.withHeight (24).translated (0, i * 26); }

    void paint (Graphics& g) override
    {
        g.fillAll (theme::dark (0xff0c0d10));
        g.setColour (Colour (0x14ffffff));
        g.drawVerticalLine (getWidth() - 1, 0, (float) getHeight());
        if (gone() || eq == nullptr) return;
        auto r = getLocalBounds().reduced (14, 10);
        const Colour c = t != nullptr ? s.colourOf (*t) : GLOW;
        g.setColour (c); g.fillRect (r.getX(), r.getY() + 3, 4, 22);
        print (g, t != nullptr ? t->getName().toUpperCase() : String ("MASTER"), r.removeFromTop (28).withTrimmedLeft (12).toFloat(), Justification::centredLeft, 17.0f, TEXT);
        print (g, "click a channel's name in the mixer to show it here", r.removeFromTop (14).withTrimmedLeft (12).toFloat(), Justification::centredLeft, 9.5f, DIM);
        label (g, "EQ   drag the points", eq->getBounds().translated (0, -16).withHeight (14));
        label (g, "CHANNEL", dyn.getBounds().translated (0, -16).withHeight (14));
        label (g, "INSERTS", insertArea.translated (0, -16).withHeight (14));
        auto fx = effects();
        for (int i = 0; i < fx.size() && row (i).getBottom() <= insertArea.getBottom(); ++i)
        {
            auto rr = row (i).toFloat();
            g.setColour (theme::dark (0xff15171b)); g.fillRect (rr);
            const bool on = fx[i]->isEnabled();
            g.setColour (on ? c : Colour (0x33ffffff)); g.fillEllipse (rr.getX() + 8, rr.getCentreY() - 4, 8, 8);
            print (g, fx[i]->getName(), rr.withTrimmedLeft (24), Justification::centredLeft, 11.0f, on ? TEXT : DIM);
        }
        if (fx.isEmpty()) print (g, "no effects yet", row (0).toFloat(), Justification::centredLeft, 10.5f, DIM);
        if (sendRows.isVisible()) label (g, "SENDS", sendRows.getBounds().translated (0, -16).withHeight (14));
    }

    void resized() override
    {
        /* top down: EQ, compressor, sends, then the inserts take what is left */
        auto r = getLocalBounds().reduced (14, 10);
        r.removeFromTop (42 + 22);
        if (eq != nullptr) eq->setBounds (r.removeFromTop (jlimit (120, 220, getHeight() / 4)));
        r.removeFromTop (26);
        dyn.setBounds (r.removeFromTop (dyn.wanted()));
        if (sendRows.isVisible()) { r.removeFromTop (24); sendRows.setBounds (r.removeFromTop (sendRows.wanted())); }
        r.removeFromTop (26);
        const int rows = jmax (1, effects().size());
        insertArea = r.withHeight (jmin (r.getHeight() - 32, rows * 26));
        addFx.setBounds (r.getX(), insertArea.getBottom() + 4, 120, 26);
    }

    void mouseDown (const MouseEvent& e) override
    {
        auto fx = effects();
        for (int i = 0; i < fx.size(); ++i)
            if (row (i).contains (e.getPosition()))
            {
                te::Plugin::Ptr p (fx[i]);
                if (e.x < row (i).getX() + 22) { p->setEnabled (! p->isEnabled()); repaint(); return; }
                if (! e.mods.isPopupMenu()) { openPluginWindow (*p); return; }
                PopupMenu m;
                m.addItem ("Open", [p] { openPluginWindow (*p); });
                m.addItem ("Bypass", true, ! p->isEnabled(), [this, p] { p->setEnabled (! p->isEnabled()); repaint(); });
                match::addTo (m, p, [this] { repaint(); });
                m.addSeparator();
                m.addItem ("Remove", [this, p] { p->deleteFromParent(); s.changed(); });
                m.showMenuAsync ({});
                return;
            }
    }

    Session& s;
    Host& host;
    /* the track was deleted and the panel not refreshed yet: touch nothing of it (a crash in 1.6) */
    bool gone() const { return t != nullptr && ! s.tracks().contains (t); }
    te::AudioTrack* t = nullptr;
    std::unique_ptr<EqDisplay> eq;
    int shownFx = -1;
    CapButton addFx { "+ INSERT", 923 };
    ChannelRows dyn { s }, sendRows { s };
};

/* ---- MONITOR (the right side of MIX): what you hear, where, which mix; the meters ---- */
struct ControlRoom : Component, private Timer
{
    explicit ControlRoom (Session& se) : s (se)
    {
        const char* srcNames[] = { "MIX", "REFERENCE" };
        for (int i = 0; i < 2; ++i)
        {
            auto* b = src.add (new CapButton (srcNames[i], (uint32) (930 + i)));
            b->isOn = [this, i] { auto* r = refPlug(); return (r != nullptr && r->listenRef.load()) == (i == 1); };
            b->onClick = [this, i] {
                if (i == 1 && (refPlug() == nullptr || ! refPlug()->loaded())) { loadRef(); return; }
                if (auto* r = s.reference()) r->listenRef = i == 1;
                repaintAll();
            };
        }
        src[1]->setTooltip ("A finished song you like, at the same loudness as your mix (right-click: another song)");
        src[1]->onRightClick = [this] { loadRef(); };
        for (int v = 0; v < 2; ++v)
        {
            auto* b = ab.add (new CapButton (v == 0 ? "A" : "B", (uint32) (935 + v)));
            b->isOn = [this, v] { return s.mixVersion() == v; };
            b->onClick = [this, v] { s.selectMixVersion (v); repaintAll(); };
            b->setTooltip ("Mix version " + String (v == 0 ? "A" : "B") + ": faders, pan, sends, effects on/off, EQ and compressor - switch and compare");
        }
        copy.onClick = [this] { s.copyMixVersion(); s.say ("This mix copied onto " + String (s.mixVersion() == 0 ? "B" : "A")); repaintAll(); };
        copy.setTooltip ("Copy the version you hear onto the other one");
        blind.onClick = [this] { openBlind(); };
        blind.setTooltip ("BL1ND: A and B (or two files) equally loud and in random order - which one do you like when you can't see it?");
        const char* spk[] = { "MAIN", "ALT", "PHONES" };
        for (int i = 0; i < 3; ++i)
        {
            auto* b = speakers.add (new CapButton (spk[i], (uint32) (940 + i)));
            b->isOn = [this, i] { return s.speakerSet() == i; };
            b->onClick = [this, i] { if (! s.selectSpeakers (i)) speakerMenu (i); repaintAll(); };
            b->onRightClick = [this, i] { speakerMenu (i); };
            b->setTooltip ("Listen on these speakers (right-click: which output, and its level)");
        }
        const char* chk[] = { "MONO", "DIM", "L <> R", "PHASE R" };
        const char* tips[] = { "Both sides summed: does the mix still work in mono (club, phone)?", "20 dB quieter, for talking",
                               "Left and right swapped: is something lopsided?", "Right side upside down: shows what cancels in mono" };
        for (int i = 0; i < 4; ++i)
        {
            auto* b = checks.add (new CapButton (chk[i], (uint32) (950 + i)));
            b->isOn = [this, i] { auto* m = findMonitor (s); return m != nullptr && flag (*m, i).load(); };
            b->onClick = [this, i] { if (auto* m = s.monitor()) flag (*m, i) = ! flag (*m, i).load(); repaintAll(); };
            b->light = i == 0 ? GLOW : WARN;
            b->setTooltip (tips[i]);
        }
        resetBtn.onClick = [this] { if (auto* m = findMonitor (s)) m->resetMeters(); };
        for (int i = 0; i < 2; ++i)
        {
            auto* b = views.add (new CapButton (i == 0 ? "SCOPE" : "SPECTRUM", (uint32) (956 + i)));
            b->isOn = [this, i] { return showScope == (i == 0); };
            b->onClick = [this, i] { showScope = i == 0; repaintAll(); };
            b->setTooltip (i == 0 ? "SCOPE: left against right as a glowing line - wide, narrow, lopsided, or cancelling in mono (pointing sideways)"
                                  : "SPECTRUM: where the energy of the mix sits, low to high");
            addAndMakeVisible (b);
        }
        visual.onClick = [this] { openVisual(); };
        visual.setTooltip ("V0LN4: the SWTD visual for your mix - for the projector or the livestream");
        addAndMakeVisible (visual);
        resetBtn.setTooltip ("Start measuring the loudness again (also when you play from the start)");
        for (auto* b : src) addAndMakeVisible (b);
        for (auto* b : ab) addAndMakeVisible (b);
        for (auto* b : speakers) addAndMakeVisible (b);
        for (auto* b : checks) addAndMakeVisible (b);
        for (auto* b : { &copy, &blind, &resetBtn }) addAndMakeVisible (b);
        for (auto* c : getChildren()) if (auto* b = dynamic_cast<CapButton*> (c)) b->textHeight = 10.5f;
        startTimerHz (20);
    }
    static std::atomic<bool>& flag (MonitorPlugin& m, int i) { std::atomic<bool>* f[] = { &m.mono, &m.dim, &m.swap, &m.flip }; return *f[i]; }
    ReferencePlugin* refPlug() const
    {
        for (auto* p : s.edit->getMasterPluginList()) if (auto* r = dynamic_cast<ReferencePlugin*> (p)) return r;
        return nullptr;
    }
    void repaintAll() { repaint(); for (auto* c : getChildren()) c->repaint(); }

    void openBlind()
    {
        if (blindWin != nullptr) { blindWin->toFront (true); return; }
        blindWin = std::make_unique<BlindWindow> (s);
        blindWin->onClosed = [this] { MessageManager::callAsync ([sp = Component::SafePointer<ControlRoom> (this)] { if (sp != nullptr) { sp->blindWin.reset(); sp->repaintAll(); } }); };
        blindWin->open (*this);
        blindWin->compareVersions();
    }

    void openVisual()
    {
        auto& master = s.edit->getMasterPluginList();
        for (auto* p : master)
            if (p->getName().containsIgnoreCase ("V0LN4")) { openPluginWindow (*p); return; }
        for (auto& d : s.engine.getPluginManager().knownPluginList.getTypes())
            if (d.name.containsIgnoreCase ("V0LN4"))
            {
                if (auto p = s.edit->getPluginCache().createNewPlugin (te::ExternalPlugin::xmlTypeName, d))
                {
                    int at = 0;   /* right after the master's own EQ/COMP: it only watches, the sound passes through */
                    for (int i = 0; i < master.size(); ++i) if (Session::isStripPlugin (*master[i])) at = i + 1;
                    master.insertPlugin (p, at, nullptr);
                    openPluginWindow (*p);
                    s.changed();
                }
                return;
            }
        s.say ("V0LN4 is not installed yet: get it in P0RT4L (free), then SETUP > PLUGINS");
    }

    void loadRef()
    {
        chooser = std::make_unique<FileChooser> ("A reference song", File(), "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg");
        chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [this] (const FileChooser& fc) {
            auto f = fc.getResult();
            if (! f.existsAsFile()) return;
            if (auto* r = s.reference()) if (r->load (f)) { r->listenRef = true; s.say ("REFERENCE: " + r->name); }
            repaintAll();
        });
    }

    void speakerMenu (int set)
    {
        PopupMenu m, trim;
        m.addSectionHeader (String ("MAIN|ALT|PHONES").upToFirstOccurrenceOf ("|", false, false) == "" ? "" : StringArray { "MAIN", "ALT", "PHONES" }[set] + String (": output"));
        const auto cur = s.speakerOutput (set);
        for (auto& o : s.outputNames())
        {
            const auto id = o.upToFirstOccurrenceOf ("|", false, false), name = o.fromFirstOccurrenceOf ("|", false, false);
            m.addItem (name, true, id == cur, [this, set, id] { s.setSpeakerOutput (set, id); s.selectSpeakers (set); repaintAll(); });
        }
        if (s.outputNames().isEmpty()) m.addItem ("No outputs: SETUP > AUDIO", false, false, {});
        for (float db : { -12.0f, -9.0f, -6.0f, -3.0f, 0.0f, 3.0f, 6.0f })
            trim.addItem ((db > 0 ? "+" : "") + String ((int) db) + " dB", true, std::abs (s.speakerTrim (set) - db) < 0.1f, [this, set, db] { s.setSpeakerTrim (set, db); repaintAll(); });
        m.addSeparator();
        m.addSubMenu ("Level of these speakers", trim);
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (speakers[set]));
    }

    void timerCallback() override
    {
        if (! isShowing()) return;
        auto& tr = s.edit->getTransport();
        const bool playing = tr.isPlaying();
        if (playing && ! wasPlaying && tr.getPosition().inSeconds() < 0.2)
            if (auto* m = findMonitor (s)) m->resetMeters();
        wasPlaying = playing;
        if (findMonitor (s) == nullptr) s.monitor();   /* another song was opened meanwhile */
        if (auto* m = findMonitor (s))
        {
            if (showScope) updateScope (*m);
            else m->spectrum (spec, numBands);
            for (int b = 0; b < numBands; ++b) shownSpec[b] = spec[b] > shownSpec[b] ? spec[b] : shownSpec[b] * 0.86f + spec[b] * 0.14f;
            mom = m->loud.momentary; st = m->loud.shortTerm; integ = m->loud.integrated(); tp = m->truePeakDb; corr = m->correlation;
        }
        repaint (meterArea);
    }

    void paint (Graphics& g) override
    {
        g.fillAll (theme::dark (0xff0c0d10));
        g.setColour (Colour (0x14ffffff));
        g.drawVerticalLine (0, 0, (float) getHeight());
        auto r = getLocalBounds().reduced (14, 10);
        print (g, "MONITOR", r.removeFromTop (28).toFloat(), Justification::centredLeft, 17.0f, TEXT);
        label (g, "LISTEN TO", src[0]->getBounds().translated (0, -16).withHeight (14).withWidth (200));
        if (auto* rp = refPlug(); rp != nullptr && rp->loaded()) print (g, rp->name, src[1]->getBounds().translated (0, 26).withHeight (12).toFloat(), Justification::centredLeft, 9.0f, DIM);
        label (g, "MIX VERSION", ab[0]->getBounds().translated (0, -16).withHeight (14).withWidth (200));
        label (g, "SPEAKERS   right-click: output", speakers[0]->getBounds().translated (0, -16).withHeight (14).withWidth (260));
        auto outs = s.outputNames();
        for (int i = 0; i < 3; ++i)
        {
            String n = "not set";
            for (auto& o : outs) if (o.upToFirstOccurrenceOf ("|", false, false) == s.speakerOutput (i)) n = o.fromFirstOccurrenceOf ("|", false, false);
            const float trimDb = s.speakerTrim (i);
            print (g, n + (std::abs (trimDb) > 0.05f ? "  " + String (trimDb, 0) + " dB" : String()), speakers[i]->getBounds().translated (0, 26).withHeight (12).toFloat(), Justification::centred, 8.5f, DIM);
        }
        label (g, "CHECK", checks[0]->getBounds().translated (0, -16).withHeight (14));
        paintMeters (g);
    }

    void paintMeters (Graphics& g)
    {
        auto r = meterArea.toFloat();
        label (g, "LOUDNESS (LUFS)", meterArea.withHeight (14).withWidth (200));
        r.removeFromTop (18);
        auto num = [&] (const String& name, float v, Rectangle<float> cell, Colour c)
        {
            g.setColour (theme::dark (0xff15171b)); g.fillRect (cell);
            print (g, v <= -69.5f ? String ("--") : String (v, 1), cell.withTrimmedBottom (14), Justification::centred, 19.0f, c);
            print (g, name, cell.removeFromBottom (16), Justification::centred, 8.5f, DIM);
        };
        auto row1 = r.removeFromTop (54);
        const float cw = (row1.getWidth() - 12) / 3;
        num ("MOMENTARY", mom, row1.removeFromLeft (cw), TEXT); row1.removeFromLeft (6);
        num ("SHORT-TERM", st, row1.removeFromLeft (cw), TEXT); row1.removeFromLeft (6);
        num ("INTEGRATED", integ, row1, GLOW);
        r.removeFromTop (6);
        auto row2 = r.removeFromTop (54);
        const float half = (row2.getWidth() - 6) / 2;
        num ("TRUE PEAK dBTP", tp, row2.removeFromLeft (half), tp > -1.0f ? WARN : TEXT);
        row2.removeFromLeft (6);
        /* correlation: -1 (cancels in mono) ... +1 (mono) */
        {
            auto cell = row2;
            g.setColour (theme::dark (0xff15171b)); g.fillRect (cell);
            print (g, "CORRELATION", cell.removeFromBottom (16), Justification::centred, 8.5f, DIM);
            auto bar = cell.reduced (10, 0).withSizeKeepingCentre (cell.getWidth() - 20, 8);
            g.setColour (Colour (0x22ffffff)); g.fillRect (bar);
            g.setColour (Colour (0x44ffffff)); g.fillRect (bar.getCentreX() - 0.5f, bar.getY() - 4, 1.0f, bar.getHeight() + 8);
            const float x = bar.getX() + (corr + 1.0f) * 0.5f * bar.getWidth();
            g.setColour (corr < 0 ? WARN : GLOW);
            g.fillRect (jmin (x, bar.getCentreX()), bar.getY(), std::abs (x - bar.getCentreX()), bar.getHeight());
            print (g, String (corr, 2), cell.withTrimmedTop (2).withHeight (12), Justification::centredRight, 9.0f, DIM);
        }
        r.removeFromTop (34);
        if (showScope)
        {
            if (! scope.isValid()) if (auto* m = findMonitor (s)) updateScope (*m);   /* the first frame right away */
            g.setColour (theme::dark (0xff050607)); g.fillRect (r);
            if (scope.isValid()) g.drawImage (scope, r, RectanglePlacement::centred);
            print (g, "M", r.withHeight (14).reduced (6, 0), Justification::centred, 9.0f, DIM);
            print (g, "L", r.withTrimmedTop (r.getHeight() * 0.5f - 7).withHeight (14).reduced (8, 0), Justification::centredLeft, 9.0f, DIM);
            print (g, "R", r.withTrimmedTop (r.getHeight() * 0.5f - 7).withHeight (14).reduced (8, 0), Justification::centredRight, 9.0f, DIM);
            theme::glass (g, r);
            return;
        }
        auto sp = r;
        g.setColour (theme::dark (0xff050607)); g.fillRect (sp);
        for (float f : { 100.0f, 1000.0f, 10000.0f })
        {
            const float x = sp.getX() + sp.getWidth() * (float) (std::log (f / 20.0) / std::log (1000.0));
            g.setColour (Colour (0x14ffffff));
            g.drawVerticalLine ((int) x, sp.getY(), sp.getBottom());
            print (g, f >= 1000 ? String ((int) (f / 1000)) + "k" : String ((int) f), Rectangle<float> (x + 2, sp.getBottom() - 12, 30, 12), Justification::centredLeft, 8.0f, DIM);
        }
        const float bw = sp.getWidth() / numBands;
        for (int b = 0; b < numBands; ++b)
        {
            const float h = shownSpec[b] * (sp.getHeight() - 4);
            g.setColour (GLOW.withAlpha (0.25f + 0.6f * shownSpec[b]));
            g.fillRect (sp.getX() + b * bw + 0.5f, sp.getBottom() - h, jmax (1.0f, bw - 1.0f), h);
        }
        theme::glass (g, sp);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (14, 10);
        r.removeFromTop (28 + 22);
        auto row = [&] (OwnedArray<CapButton>& bs, int h, int extra) {
            auto x = r.removeFromTop (h);
            const int w = (x.getWidth() - 6 * (bs.size() - 1)) / bs.size();
            for (auto* b : bs) { b->setBounds (x.removeFromLeft (w)); x.removeFromLeft (6); }
            r.removeFromTop (extra);
        };
        row (src, 26, 16 + 22);
        {
            auto x = r.removeFromTop (26);
            ab[0]->setBounds (x.removeFromLeft (54)); x.removeFromLeft (6);
            ab[1]->setBounds (x.removeFromLeft (54)); x.removeFromLeft (12);
            blind.setBounds (x.removeFromRight (64)); x.removeFromRight (6);
            copy.setBounds (x);
            r.removeFromTop (38);
        }
        row (speakers, 26, 16 + 22);
        row (checks, 26, 22);
        auto m = r.withHeight (jmin (r.getHeight(), 18 + 54 + 6 + 54 + 34 + 260));
        resetBtn.setBounds (m.getRight() - 64, m.getY() - 2, 64, 18);
        const int vy = m.getY() + 18 + 54 + 6 + 54 + 8;
        views[0]->setBounds (m.getX(), vy, 70, 20);
        views[1]->setBounds (m.getX() + 76, vy, 84, 20);
        visual.setBounds (m.getRight() - 70, vy, 70, 20);
        meterArea = m;
    }

    Session& s;
    OwnedArray<CapButton> src, ab, speakers, checks;
    CapButton copy { "COPY TO OTHER", 938 }, resetBtn { "RESET", 939 }, visual { "V0LN4", 958 };
    CapButton blind { "BL1ND", 962 };
    std::unique_ptr<BlindWindow> blindWin;
    OwnedArray<CapButton> views;
    bool showScope = true;
    Image scope;
    float scopeGain = 1.0f;

    /* the scope like the one on the homepage: a cyan line that leaves a trail (30 % fades each frame), a wide soft
       pass and a thin bright one. Mid up, side across (a goniometer): mono is a vertical line, wide is a cloud,
       a line lying sideways cancels in mono */
    void updateScope (MonitorPlugin& m)
    {
        auto area = meterArea.withTrimmedTop (18 + 54 + 6 + 54 + 34);
        const int sz = jmax (40, jmin (area.getWidth(), area.getHeight()));
        if (! scope.isValid() || scope.getWidth() != sz) scope = Image (Image::ARGB, sz, sz, true);
        constexpr int n = 1024;
        float l[n], r[n];
        m.lastSamples (l, r, n);
        float peak = 1.0e-4f;
        for (int i = 0; i < n; ++i) peak = jmax (peak, std::abs (l[i]), std::abs (r[i]));
        const float want = jlimit (1.0f, 30.0f, 0.7f / peak);           /* auto gain: quiet mixes still fill it */
        scopeGain += (want - scopeGain) * (want < scopeGain ? 0.5f : 0.05f);
        Graphics g (scope);
        g.setColour (theme::dark (0xff050607).withAlpha (0.3f));
        g.fillAll();
        const float c = sz * 0.5f, k = sz * 0.36f * scopeGain;
        g.setColour (Colour (0x10ffffff));
        g.drawLine (c, 6, c, (float) sz - 6, 1.0f);
        g.drawLine (6, c, (float) sz - 6, c, 1.0f);
        Path p;
        for (int i = 0; i < n; i += 2)
        {
            const float mid = (l[i] + r[i]) * 0.7071f, side = (r[i] - l[i]) * 0.7071f;
            const float x = c + jlimit (-1.2f, 1.2f, side * k / c) * c * 0.8f, y = c - jlimit (-1.2f, 1.2f, mid * k / c) * c * 0.8f;
            if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
        }
        g.setColour (Colour::fromFloatRGBA (0.0f, 200 / 255.0f, 210 / 255.0f, 0.18f));
        g.strokePath (p, PathStrokeType (1.8f));
        g.setColour (Colour::fromFloatRGBA (0.0f, 246 / 255.0f, 1.0f, 0.55f));
        g.strokePath (p, PathStrokeType (0.9f));
    }
    std::unique_ptr<FileChooser> chooser;
    Rectangle<int> meterArea;
    static constexpr int numBands = 72;
    float spec[numBands] {}, shownSpec[numBands] {};
    float mom = -70, st = -70, integ = -70, tp = -70, corr = 1;
    bool wasPlaying = false;
};

/* ---- BEGINNER: one target, a traffic light, mono check, a reference, mastering in one click ---- */
struct SimpleRoom : Component, private Timer
{
    SimpleRoom (Session& se, std::function<void()> onMaster) : s (se), openMaster (std::move (onMaster))
    {
        const char* names[] = { "SPOTIFY", "YOUTUBE", "CLUB" };
        for (int i = 0; i < 3; ++i)
        {
            auto* b = targets.add (new CapButton (names[i], (uint32) (960 + i)));
            b->isOn = [this, i] { return target == i; };
            b->onClick = [this, i] { target = i; repaintAll(); };
            addAndMakeVisible (b);
        }
        mono.isOn = [this] { auto* m = findMonitor (s); return m != nullptr && m->mono.load(); };
        mono.onClick = [this] { if (auto* m = s.monitor()) m->mono = ! m->mono.load(); repaintAll(); };
        mono.setTooltip ("Does the song still sound good in mono (phone, club)?");
        ref.isOn = [this] { for (auto* p : s.edit->getMasterPluginList()) if (auto* r = dynamic_cast<ReferencePlugin*> (p)) return r->listenRef.load(); return false; };
        ref.onClick = [this] {
            auto* r = s.reference();
            if (r != nullptr && r->loaded()) { r->listenRef = ! r->listenRef.load(); repaintAll(); return; }
            chooser = std::make_unique<FileChooser> ("A song you like", File(), "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg");
            chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [this] (const FileChooser& fc) {
                if (auto* rp = s.reference(); rp != nullptr && rp->load (fc.getResult())) rp->listenRef = true;
                repaintAll();
            });
        };
        ref.setTooltip ("Compare with a song you like - at the same loudness");
        master.onClick = [this] { if (openMaster) openMaster(); };
        master.setTooltip ("MASTERING: D4WN listens to your song and sets everything for the target");
        for (auto* b : { &mono, &ref, &master }) addAndMakeVisible (b);
        for (auto* c : getChildren()) if (auto* b = dynamic_cast<CapButton*> (c)) b->textHeight = 11.5f;
        startTimerHz (10);
    }
    float targetLufs() const { return target == 2 ? -9.0f : -14.0f; }
    void repaintAll() { repaint(); for (auto* c : getChildren()) c->repaint(); }
    void timerCallback() override
    {
        if (! isShowing()) return;
        if (auto* m = findMonitor (s)) loud = m->loud.shortTerm;
        repaint (lightArea);
    }
    void paint (Graphics& g) override
    {
        g.fillAll (theme::dark (0xff0c0d10));
        g.setColour (Colour (0x14ffffff));
        g.drawVerticalLine (0, 0, (float) getHeight());
        auto r = getLocalBounds().reduced (16, 12);
        print (g, "FINISH THE SONG", r.removeFromTop (30).toFloat(), Justification::centredLeft, 18.0f, TEXT);
        print (g, "1  Where will people hear it?", targets[0]->getBounds().translated (0, -22).withHeight (18).withWidth (260).toFloat(), Justification::centredLeft, 11.5f, TEXT);
        print (g, "2  Play the loudest part", lightArea.translated (0, -22).withHeight (18).toFloat(), Justification::centredLeft, 11.5f, TEXT);
        /* the traffic light */
        auto l = lightArea.toFloat();
        const bool silent = loud < -60.0f;
        const float diff = loud - targetLufs();
        const int state = silent ? -1 : diff < -3.0f ? 0 : diff > 1.0f ? 2 : 1;
        const Colour cols[] = { Colour (0xffffb020), GLOW, Colour (0xffff4a4a) };
        const char* words[] = { "TOO QUIET", "GOOD", "TOO LOUD" };
        for (int i = 0; i < 3; ++i)
        {
            auto c = l.removeFromLeft (l.getWidth() / (3 - i)).reduced (4, 0);
            g.setColour (i == state ? cols[i].withAlpha (0.85f) : theme::dark (0xff15171b));
            g.fillRoundedRectangle (c, 6);
            print (g, words[i], c, Justification::centred, 12.0f, i == state ? theme::dark (0xff050607) : DIM);
        }
        print (g, silent ? String ("nothing playing") : String (loud, 1) + " LUFS - the target is " + String ((int) targetLufs()),
               lightArea.translated (0, lightArea.getHeight() + 4).withHeight (16).toFloat(), Justification::centredLeft, 10.0f, DIM);
        print (g, "3  Check it", mono.getBounds().translated (0, -22).withHeight (18).withWidth (260).toFloat(), Justification::centredLeft, 11.5f, TEXT);
        print (g, "4  Make it shine", master.getBounds().translated (0, -22).withHeight (18).withWidth (260).toFloat(), Justification::centredLeft, 11.5f, TEXT);
    }
    void resized() override
    {
        auto r = getLocalBounds().reduced (16, 12);
        r.removeFromTop (30 + 30);
        auto t = r.removeFromTop (32);
        const int w = (t.getWidth() - 12) / 3;
        for (auto* b : targets) { b->setBounds (t.removeFromLeft (w)); t.removeFromLeft (6); }
        r.removeFromTop (34);
        lightArea = r.removeFromTop (46);
        r.removeFromTop (54);
        auto c = r.removeFromTop (32);
        mono.setBounds (c.removeFromLeft ((c.getWidth() - 6) / 2)); c.removeFromLeft (6); ref.setBounds (c);
        r.removeFromTop (34);
        master.setBounds (r.removeFromTop (40));
    }
    Session& s;
    std::function<void()> openMaster;
    OwnedArray<CapButton> targets;
    CapButton mono { "MONO CHECK", 970 }, ref { "MY FAVOURITE SONG", 971 }, master { "MASTER IT", 972 };
    std::unique_ptr<FileChooser> chooser;
    Rectangle<int> lightArea;
    int target = 0;
    float loud = -70.0f;
};
}

MixRoom::MixRoom (Session& se, Host& h) : s (se), host (h)
{
    detail = std::make_unique<ChannelDetail> (s, host);
    room = std::make_unique<ControlRoom> (s);
    simple = std::make_unique<SimpleRoom> (s, [this] { if (mixer != nullptr) mixer->openMastering (true); });
    for (auto* c : { detail.get(), room.get(), simple.get() }) addChildComponent (c);
    s.addChangeListener (this);
    startTimerHz (10);
}
MixRoom::~MixRoom() { s.removeChangeListener (this); }

void MixRoom::hold (MixView& m) { mixer = &m; m.place (true, false); addAndMakeVisible (m); resized(); }
void MixRoom::visibilityChanged() { if (isVisible()) { s.monitor(); resized(); } }
void MixRoom::changeListenerCallback (ChangeBroadcaster*) { if (shownPro != s.pro()) resized(); repaint (songBar()); }
void MixRoom::timerCallback() { if (isShowing() && s.edit->getTransport().isPlaying()) repaint (songBar()); }

Rectangle<int> MixRoom::songBar() const
{
    auto r = getLocalBounds();
    if (shownPro) { r.removeFromLeft (300); r.removeFromRight (330); }
    else r.removeFromRight (340);
    return r.removeFromTop (34).reduced (8, 4);
}

void MixRoom::paint (Graphics& g)
{
    g.fillAll (BG);
    auto bar = songBar();
    parts.clear();
    auto secs = s.sections();
    auto f = bar.toFloat();
    if (secs.isEmpty())
    {
        print (g, "SONG PARTS: add INTRO, VERSE, DROP ... in the arranger lane (TRACK) to jump between them here", f, Justification::centredLeft, 10.0f, DIM);
        return;
    }
    const double end = s.edit->getLength().inSeconds();
    if (end <= 0) return;
    const double now = s.edit->getTransport().getPosition().inSeconds();
    for (auto* c : secs)
    {
        const auto pos = c->getPosition();
        auto cell = Rectangle<float> (f.getX() + f.getWidth() * (float) (pos.getStart().inSeconds() / end), f.getY(),
                                      f.getWidth() * (float) (pos.getLength().inSeconds() / end) - 3, f.getHeight());
        const bool here = now >= pos.getStart().inSeconds() && now < pos.getEnd().inSeconds();
        const Colour col = c->getColour().isTransparent() ? GLOW : theme::lamp (c->getColour());
        g.setColour (here ? col.withAlpha (0.35f) : theme::dark (0xff15171b)); g.fillRect (cell);
        g.setColour (col.withAlpha (here ? 1.0f : 0.5f)); g.fillRect (cell.withHeight (2));
        print (g, c->getName().toUpperCase(), cell.reduced (6, 0), Justification::centredLeft, 10.5f, here ? TEXT : DIM);
        parts.add ({ cell, c });
    }
    g.setColour (Colours::white.withAlpha (0.8f));
    g.fillRect (f.getX() + f.getWidth() * (float) (now / end), f.getY() - 2, 1.5f, f.getHeight() + 4);
}

void MixRoom::mouseDown (const MouseEvent& e)
{
    for (auto& [r, c] : parts)
        if (r.contains (e.position)) { s.edit->getTransport().setPosition (c->getPosition().getStart()); repaint (songBar()); return; }
}

void MixRoom::resized()
{
    shownPro = s.pro();
    auto r = getLocalBounds();
    detail->setVisible (shownPro);
    room->setVisible (shownPro);
    simple->setVisible (! shownPro);
    if (shownPro) { detail->setBounds (r.removeFromLeft (300)); room->setBounds (r.removeFromRight (330)); }
    else simple->setBounds (r.removeFromRight (340));
    r.removeFromTop (34);
    if (mixer != nullptr && mixer->getParentComponent() == this) mixer->setBounds (r);
}
