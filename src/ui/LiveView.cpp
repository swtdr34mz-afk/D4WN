/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* LIVE: the clip launcher (Ableton's session view). Tracks are columns, scenes are rows. A click launches a clip
 * on the next bar, a scene launches its whole row, stop cells stop a track, BACK TO ARRANGEMENT hands the tracks
 * back to the timeline. Double-click an empty slot: a new clip (a pattern on the BEAT track). */
#include "Views.h"
#include "../Surface.h"

using namespace theme;

LiveView::LiveView (Session& se) : s (se)
{
    addAndMakeVisible (editor);
    for (auto* b : { &stopAll, &backToArr }) { addAndMakeVisible (b); b->textHeight = 11.5f; }
    stopAll.onClick = [this] { stopAllTracks(); };
    backToArr.onClick = [this] {
        stopAllTracks();
        for (auto* t : s.tracks()) t->playSlotClips = false;
        repaint();
    };
    backToArr.setTooltip ("Every track plays its arrangement again");
    for (auto* b : { &morphA, &morphB, &glideBtn }) { addAndMakeVisible (b); b->textHeight = 11.0f; }
    auto pickScene = [this] (CapButton& btn, int& which) {
        PopupMenu m;
        for (int sc = 0; sc < numScenes; ++sc)
            m.addItem ("SCENE " + String (sc + 1) + (s.sceneMix (sc) ? "" : "  (no mix stored)"), s.sceneMix (sc).has_value(), which == sc,
                       [this, &btn, &which, sc] { which = sc; btn.text = String (&btn == &morphA ? "A: " : "B: ") + String (sc + 1); morph.setValue (&btn == &morphA ? 0.0 : 1.0); repaint(); });
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (btn));
    };
    morphA.onClick = [this, pickScene] { pickScene (morphA, sceneA); };
    morphB.onClick = [this, pickScene] { pickScene (morphB, sceneB); };
    morphA.setTooltip ("Scene A for the morph fader (a scene needs a stored mix: right-click its scene button)");
    morphB.setTooltip ("Scene B for the morph fader");
    addAndMakeVisible (morph);
    morph.setRange (0.0, 1.0);
    morph.setColour (Slider::thumbColourId, GLOW);
    morph.setColour (Slider::trackColourId, GLOW.withAlpha (0.4f));
    morph.setColour (Slider::backgroundColourId, theme::dark (0xff15171b));
    morph.onValueChange = [this] {
        auto a = sceneA >= 0 ? s.sceneMix (sceneA) : std::nullopt, b = sceneB >= 0 ? s.sceneMix (sceneB) : std::nullopt;
        if (a && b) s.applyMix (*a, *b, (float) morph.getValue());
    };
    morph.setTooltip ("SCENE MORPH: every fader, pan and send between scene A and B");
    glideBtn.onClick = [this] {
        glideBars = glideBars == 0 ? 1 : glideBars == 1 ? 4 : glideBars == 4 ? 8 : 0;
        glideBtn.text = glideBars == 0 ? "GLIDE: CUT" : "GLIDE: " + String (glideBars) + (glideBars == 1 ? " BAR" : " BARS");
        glideBtn.repaint();
    };
    glideBtn.setTooltip ("How a scene's stored mix arrives when the scene starts: at once, or gliding over bars");
    for (auto* b : { &recSong, &capture }) { addAndMakeVisible (b); b->textHeight = 11.0f; }
    recSong.light = REC;
    recSong.isOn = [this] { return s.recordingPerformance(); };
    recSong.onClick = [this] {
        if (s.recordingPerformance()) s.finishPerformance (numScenes);
        else { s.startPerformance(); if (playingScene >= 0) s.logSceneLaunch (playingScene, s.beatsNow()); }
        repaint();
    };
    recSong.setTooltip ("REC SONG: play your scenes; when you stop it, they are written into the arrangement as a song, with sections");
    capture.onClick = [this] { s.catchLastMinutes(); };
    capture.setTooltip ("CAPTURE: the last minutes of everything you played or sang become clips (always recording in the background)");
    addAndMakeVisible (startBtn);
    startBtn.textHeight = 11.0f;
    startBtn.setTooltip ("When a clip or scene starts after the click: at once, on the next beat, on the next bar ...");
    startBtn.onClick = [this] { startMenu(); };
    for (auto* b : { &recLenBtn, &padsBtn }) { addAndMakeVisible (b); b->textHeight = 11.0f; }
    recLenBtn.light = REC;
    recLenBtn.isOn = [this] { return rec.scene >= 0; };
    recLenBtn.onClick = [this] { recLengthMenu(); };
    recLenBtn.setTooltip ("How long a recording into an empty slot is (its red dot starts it) - then it loops by itself");
    padsBtn.setVisible (false);
    padsBtn.isOn = [this] { return padsClips; };
    padsBtn.onClick = [this] { padsClips = ! padsClips; padsBtn.text = padsClips ? "PADS: CLIPS" : "PADS: DRUMS"; repaint(); };
    padsBtn.setTooltip ("What the Launchkey's pads do here: start clips (the framed 8 x 2 slots, the arrows move the frame), or play the drums");
    s.beforeSongChange.push_back ([me = SafePointer<LiveView> (this)] { if (me != nullptr) { me->dropRec(); me->padTrack = me->padScene = 0; } });
    loadPadMap();
    s.refreshLiveInputs();
    s.addChangeListener (this);
    startTimerHz (20);
}

LiveView::~LiveView() { surface::Shared::get().clipPads = false; s.removeChangeListener (this); }

void LiveView::resized()
{
    const int gridBottom = (int) stopCell (0).getBottom() + 14 + 2 * padHeight() + 8 + 10;
    editor.setBounds (getLocalBounds().withTop (jmin (gridBottom, getHeight() - editorLeast)));
    auto r = getLocalBounds().reduced (12, 10).removeFromTop (34);
    /* the smallest window: the buttons give a little, so LIVE and the morph fader keep their place */
    const float give = jlimit (0.7f, 1.0f, ((float) getWidth() - 24.0f - 100.0f - 60.0f) / 844.0f);
    auto wide = [give] (int w) { return roundToInt ((float) w * give); };
    backToArr.setBounds (r.removeFromRight (getWidth() < 1350 ? wide (150) : 220));   /* a small screen: everything stays right of the title */
    r.removeFromRight (6);
    stopAll.setBounds (r.removeFromRight (wide (110)));
    r.removeFromRight (6);
    capture.setBounds (r.removeFromRight (wide (90)));
    r.removeFromRight (6);
    recSong.setBounds (r.removeFromRight (wide (100)));
    r.removeFromRight (18);
    startBtn.setBounds (r.removeFromRight (wide (120)));
    r.removeFromRight (6);
    glideBtn.setBounds (r.removeFromRight (wide (120)));
    r.removeFromRight (6);
    morphB.setBounds (r.removeFromRight (wide (56)));
    morph.setBounds (r.removeFromRight (jlimit (50, 220, r.getWidth() - wide (56) - 80)).reduced (4, 6));
    morphA.setBounds (r.removeFromRight (wide (56)));
    placeSideButtons();
}

/* over and under the scenes */
void LiveView::placeSideButtons()
{
    const auto b = sceneBtn (0), st = stopCell (0);
    padsBtn.setBounds (Rectangle<float> (b.getX(), b.getY() - (float) headH, 126.0f, 24.0f).toNearestInt());
    recLenBtn.setBounds (Rectangle<float> (b.getX(), st.getY(), 126.0f, 24.0f).toNearestInt());
}

int LiveView::colW() const
{
    const int n = jmax (1, s.tracks().size());
    return jlimit (minColW, maxColW, (getWidth() - 12 - sceneW) / n);
}

int LiveView::maxScroll() const { return jmax (0, s.tracks().size() * colW() - (getWidth() - 12 - sceneW)); }

void LiveView::mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w)
{
    if (e.position.y > stopCell (0).getBottom() || maxScroll() == 0) return;
    const float d = std::abs (w.deltaX) > std::abs (w.deltaY) ? -w.deltaX : -w.deltaY;
    const int to = jlimit (0, maxScroll(), scrollX + roundToInt (d * 400.0f));
    if (to != scrollX) { scrollX = to; repaint(); }
}

Rectangle<float> LiveView::cell (int track, int scene) const
{
    const float x0 = 12.0f - (float) jmin (scrollX, maxScroll()), y0 = 10.0f + 34 + 10 + headH;
    return { x0 + (float) (track * colW()), y0 + (float) scene * rowHeight(), (float) colW() - 6, (float) rowHeight() - 6 };
}

Rectangle<float> LiveView::stopCell (int track) const { return cell (track, numScenes).withHeight (24); }
Rectangle<float> LiveView::sceneBtn (int scene) const
{
    /* right behind the last track; with many tracks they stay in sight at the edge while the tracks scroll */
    const auto c = cell (0, scene);
    const float x = jmin (12.0f + (float) (s.tracks().size() * colW()), (float) (getWidth() - sceneW));
    return { x + 8.0f, c.getY(), 90.0f, c.getHeight() };
}

/* the PERFORM pads, under the grid: hold to play */
Rectangle<float> LiveView::pad (int i) const
{
    const float y = stopCell (0).getBottom() + 14 + (float) (i / 6) * (padHeight() + 8);   /* two rows: the classics, then MUTATE */
    const float w = jmin (140.0f, ((float) getWidth() - 24) / 6.0f);
    return { 12.0f + (float) (i % 6) * w, y, w - 8, (float) padHeight() };
}

te::ClipSlot* LiveView::slot (te::AudioTrack& t, int scene) const
{
    auto& list = t.getClipSlotList();
    list.ensureNumberOfSlots (numScenes);
    return list.getClipSlots()[scene];
}

LiveView::Start LiveView::nextStart (std::optional<double> onBeat)
{
    auto& tr = s.edit->getTransport();
    if (! tr.isPlaying()) { const double b = s.beatsNow(); tr.play (false); return { {}, b }; }
    if (auto* ctx = tr.getCurrentPlaybackContext())
        if (auto sp = ctx->getSyncPoint())
        {
            const auto next = onBeat ? te::BeatPosition::fromBeats (jmax (*onBeat, sp->beat.inBeats())) : s.edit->getLaunchQuantisation().getNext (sp->beat);
            return { te::MonotonicBeat { sp->monotonicBeat.v + (next - sp->beat) }, next.inBeats() };
        }
    return { {}, s.beatsNow() };
}

void LiveView::startMenu()
{
    PopupMenu m;
    auto& q = s.edit->getLaunchQuantisation().type;
    using Q = te::LaunchQType;
    for (auto [v, name] : { std::pair { Q::none, "NOW" }, { Q::quarter, "1 BEAT" }, { Q::half, "2 BEATS" }, { Q::bar, "1 BAR" }, { Q::twoBars, "2 BARS" }, { Q::fourBars, "4 BARS" } })
        m.addItem (String ("Clips start: ") + (v == Q::none ? "at once" : "on the next " + String (name).toLowerCase()), true, q.get() == v, [this, v = v] {
            s.edit->getLaunchQuantisation().type = v;
            s.changed();
        });
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (startBtn));
}

void LiveView::launch (te::AudioTrack& t, int scene, const Start& start)
{
    auto* sl = slot (t, scene);
    auto* c = sl != nullptr ? sl->getClip() : nullptr;
    if (c == nullptr) { stopTrack (t, start); return; }
    if (auto lh = c->getLaunchHandle())
    {
        /* only one clip per track plays: the others stop where this one starts */
        for (auto* other : t.getClipSlotList().getClipSlots())
            if (auto* oc = other->getClip(); oc != nullptr && oc != c)
                if (auto olh = oc->getLaunchHandle()) olh->stop (start.at);
        t.playSlotClips = true;
        lh->play (start.at);
    }
}

void LiveView::stopTrack (te::AudioTrack& t, const Start& start)
{
    for (auto* sl : t.getClipSlotList().getClipSlots())
        if (auto* c = sl->getClip())
            if (auto lh = c->getLaunchHandle()) lh->stop (start.at);
}

void LiveView::stopAllTracks()
{
    const auto start = s.edit->getTransport().isPlaying() ? nextStart() : Start();
    for (auto* t : s.tracks()) stopTrack (*t, start);
}

double LiveView::clipPhase (te::Clip& c) const
{
    const double len = jmax (0.001, c.getLengthInBeats().inBeats());
    if (auto lh = c.getLaunchHandle())
        if (auto played = lh->getPlayedRange()) return std::fmod (jmax (0.0, played->getLength().inBeats()), len) / len;   /* since IT started, not since the song did */
    return 0.0;
}

/* everything a slot's picture depends on, in one number */
juce::int64 LiveView::look (te::AudioTrack& t, int scene) const
{
    auto* sl = slot (t, scene);
    auto* c = sl != nullptr ? sl->getClip() : nullptr;
    if (isRecSlot (t, scene)) return -100 - (Time::getMillisecondCounter() / 250) % 2 - 2 * (juce::int64) (rec.start >= 0 ? jmax (0.0, rec.last.mono - rec.start) * 4.0 : 0.0) - (rec.began ? 1000000 : 0);
    if (c == nullptr) return 0;
    auto lh = c->getLaunchHandle();
    const bool playing = lh != nullptr && lh->getPlayingStatus() == te::LaunchHandle::PlayState::playing;
    const bool blink = lh != nullptr && lh->getQueuedStatus().has_value() && (Time::getMillisecondCounter() / 250) % 2 == 0;
    return 1 + (playing ? 2 : 0) + (blink ? 4 : 0) + (playing ? 8 * (juce::int64) (clipPhase (*c) * colW()) : 0);
}

void LiveView::paint (Graphics& g)
{
    auto window = getTopLevelComponent()->getLocalBounds();
    coat (g, getLocalBounds(), window, 97, BG.brighter (0.02f));
    auto head = getLocalBounds().reduced (12, 10).removeFromTop (34).toFloat();
    g.setColour (TEXT);
    auto f = mono (24.0f); f.setExtraKerningFactor (0.08f);
    g.setFont (f);
    g.drawText ("LIVE", head.removeFromLeft (90), Justification::centredLeft);
    if (const auto hint = head.withTrimmedRight (1146); hint.getWidth() > 300)
        print (g, "right-click a scene: mix, chords, FLOW  |  a clip: MUTATE", hint, Justification::centredLeft, 11.0f, DIM);

    auto ts = s.tracks();
    const uint32 now = Time::getMillisecondCounter();
    const auto dirty = g.getClipBounds().toFloat();
    const float tracksEnd = sceneBtn (0).getX() - 6.0f;
    {
    Graphics::ScopedSaveState tracksOnly (g);
    g.reduceClipRegion (Rectangle<float> (0, 0, tracksEnd, (float) getHeight()).toNearestInt());
    for (int ti = 0; ti < ts.size(); ++ti)
    {
        auto* t = ts[ti];
        if (const auto c0 = cell (ti, 0); c0.getRight() < dirty.getX() || c0.getX() > jmin (dirty.getRight(), tracksEnd)) continue;
        const Colour col = s.colourOf (*t);
        auto h = cell (ti, 0).withY (cell (ti, 0).getY() - headH).withHeight ((float) headH - 6);
        g.setColour (col.withAlpha (t->playSlotClips.get() ? 1.0f : 0.55f));
        g.fillRect (h.withHeight (3.0f));
        print (g, t->getName(), h.withTrimmedTop (4), Justification::centredLeft, 12.5f, t->playSlotClips.get() ? TEXT : DIM);

        for (int sc = 0; sc < numScenes; ++sc)
        {
            auto r = cell (ti, sc);
            if (! r.expanded (2).intersects (dirty)) continue;
            auto* sl = slot (*t, sc);
            auto* c = sl != nullptr ? sl->getClip() : nullptr;
            const bool dropHere = dropAt == std::pair<int, int> { ti, sc };
            if (isRecSlot (*t, sc) && c == nullptr)
            {
                /* waiting: a red frame that blinks; recording: it fills up */
                const double done = rec.began ? jmax (0.0, rec.last.mono - rec.start) : 0.0;
                g.setColour (theme::dark (0xff1a0a0c));
                g.fillPath (chamfer (r, 5));
                if (rec.began)
                {
                    Graphics::ScopedSaveState part (g);
                    if (rec.len > 0) g.reduceClipRegion (r.withWidth (r.getWidth() * (float) jlimit (0.0, 1.0, done / rec.len)).getSmallestIntegerContainer());
                    g.setColour (REC.withAlpha (0.55f));
                    g.fillPath (chamfer (r, 5));
                }
                if (rec.began || (now / 250) % 2 == 0) { g.setColour (REC); g.strokePath (chamfer (r.reduced (1), 5), PathStrokeType (2.0f)); }
                const int bar = (int) (done / 4.0) + 1;
                print (g, ! rec.began ? String ("GET READY") : "REC  " + String (bar) + (rec.len > 0 ? " / " + String (roundToInt (rec.len / 4.0)) : String()), r.reduced (10, 0), Justification::centredLeft, 11.5f, TEXT);
                continue;
            }
            if (c == nullptr)
            {
                g.setColour (theme::dark (0xff0b0c0f));
                g.fillPath (chamfer (r, 5));
                g.setColour (dropHere ? GLOW : LINE);
                g.strokePath (chamfer (r.reduced (0.5f), 5), PathStrokeType (dropHere ? 2.0f : 1.0f));
                /* the red dot: record into this slot (bright on the track the keyboard plays) */
                g.setColour (REC.withAlpha (s.selectedTrack() == t ? 0.75f : 0.28f));
                g.fillEllipse (recDot (r));
                continue;
            }
            auto lh = c->getLaunchHandle();
            const bool playing = lh != nullptr && lh->getPlayingStatus() == te::LaunchHandle::PlayState::playing;
            const bool queued = lh != nullptr && lh->getQueuedStatus().has_value();
            g.setColour (col.withAlpha (playing ? 0.85f : 0.35f));
            g.fillPath (chamfer (r, 5));
            if (queued && (now / 250) % 2 == 0) { g.setColour (Colours::white); g.strokePath (chamfer (r.reduced (1), 5), PathStrokeType (2.0f)); }
            /* the play triangle, and while playing how far through the clip it is */
            Path p;
            auto tri = r.withWidth (r.getHeight()).reduced (r.getHeight() * 0.3f);
            if (playing) p.addRectangle (tri.reduced (2)); else p.addTriangle (tri.getX(), tri.getY(), tri.getX(), tri.getBottom(), tri.getRight(), tri.getCentreY());
            g.setColour (playing ? theme::dark (0xff050607) : TEXT);
            g.fillPath (p);
            if (dropHere) { g.setColour (GLOW); g.strokePath (chamfer (r.reduced (1), 5), PathStrokeType (2.0f)); }
            print (g, c->getName(), r.withTrimmedLeft (r.getHeight()).reduced (2, 0), Justification::centredLeft, 11.5f, playing ? theme::dark (0xff050607) : TEXT);
            if (playing)
            {
                g.setColour (theme::dark (0xff050607));
                g.fillRect (r.getX() + 4, r.getBottom() - 4, (float) clipPhase (*c) * (r.getWidth() - 8), 2.0f);
            }
        }
        auto st = stopCell (ti);
        g.setColour (theme::dark (0xff0b0c0f));
        g.fillPath (chamfer (st, 4));
        g.setColour (DIM);
        g.fillRect (Rectangle<float> (8, 8).withCentre (st.getCentre()));
    }
    if (surface::Shared::get().clipPads.load() && ! ts.isEmpty())   /* what the Launchkey's pads are */
    {
        const auto a = cell (padTrack, padScene), b = cell (jmin (padTrack + 7, ts.size() - 1), padScene + 1);
        g.setColour (GLOW.withAlpha (0.8f));
        g.drawRoundedRectangle (a.getUnion (b).expanded (2.5f), 4.0f, 1.5f);
    }
    }
    if (const int ms = maxScroll(); ms > 0)   /* more tracks than fit: where you are (the wheel moves it) */
    {
        const float w = tracksEnd - 12.0f, y = stopCell (0).getBottom() + 5.0f, part = w / (w + (float) ms);
        g.setColour (LINE); g.fillRect (12.0f, y, w, 3.0f);
        g.setColour (GLOW.withAlpha (0.7f)); g.fillRect (12.0f + (w - w * part) * (float) jmin (scrollX, ms) / (float) ms, y, w * part, 3.0f);
    }
    for (int sc = 0; sc < numScenes; ++sc)
    {
        auto b = sceneBtn (sc);
        cap (g, b, 0.0f, (uint32) (1100 + sc));
        Path p;
        auto tri = b.withWidth (b.getHeight()).reduced (b.getHeight() * 0.32f);
        p.addTriangle (tri.getX(), tri.getY(), tri.getX(), tri.getBottom(), tri.getRight(), tri.getCentreY());
        g.setColour (GLOW);
        g.fillPath (p);
        print (g, "SCENE " + String (sc + 1), b.withTrimmedLeft (b.getHeight()), Justification::centredLeft, 11.0f, sc == playingScene ? GLOW : TEXT);
        if (s.sceneMix (sc)) { g.setColour (WARN); g.fillEllipse (b.getRight() - 9, b.getY() + 4, 5, 5); }   /* has a mix */
        if (s.sceneHasChords (sc)) { g.setColour (GLOW); g.fillEllipse (b.getRight() - 9, b.getBottom() - 9, 5, 5); }   /* has a chord set */
        /* the flow: "4 BARS" and an arrow to what comes next */
        const auto f = s.sceneFlow (sc);
        if (f.bars > 0)
        {
            auto lab = b.withX (b.getRight() + 6).withWidth (54.0f);
            print (g, String (f.bars) + (f.bars == 1 ? " BAR" : " BARS"), lab, Justification::centredLeft, 9.5f, DIM);
            const float x = lab.getRight() + 4 + (float) (sc % 4) * 9.0f;   /* side by side, so two arrows never cover each other */
            g.setColour (sc == playingScene ? GLOW : GLOW.withAlpha (0.45f));
            if (f.then >= 0 || f.then == -1)
            {
                const int to = f.then == -1 ? (sc + 1) % numScenes : f.then;
                const float y0 = b.getCentreY(), y1 = sceneBtn (to).getCentreY();
                Path p;
                p.startNewSubPath (x, y0);
                p.cubicTo (x + 26 + std::abs (y1 - y0) * 0.12f, y0, x + 26 + std::abs (y1 - y0) * 0.12f, y1, x + 2, y1);
                g.strokePath (p, PathStrokeType (1.6f));
                Path head; head.addTriangle (x + 1, y1, x + 8, y1 - 4, x + 8, y1 + 4);
                g.fillPath (head);
            }
            else print (g, f.then == -2 ? "?" : "STOP", Rectangle<float> (x, b.getY(), 40, b.getHeight()), Justification::centredLeft, 11.0f, GLOW);
        }
    }
    /* PERFORM pads: hold to play */
    if (! ts.isEmpty())
    {
        static const char* names[] = { "FILTER", "STUTTER", "TAPE STOP", "ECHO", "WASH", "RISER",
                                       "ERODE", "MORPH", "ENTANGLE", "RIPPLE", "GATE", "CRUSH" };
        static const char* subs[] = { "sweep down", "1/16 repeat", "slow to a halt", "dotted 1/8", "reverb throw", "2 bar build",
                                      "eats 1/16s, spreads", "toy > glass > rubber > brutal", "swaps the 1/16s", "hits echo out",
                                      "1/16 chop", "bits and rate" };
        auto* pf = s.perform();
        for (int i = 0; i < PerformFx::numFx; ++i)
        {
            auto r = pad (i);
            const bool on = pf != nullptr && pf->fx.held[i].load();
            g.setColour (on ? WARN.withAlpha (0.3f) : theme::dark (0xff121418));
            g.fillRoundedRectangle (r, 8);
            g.setColour (on ? WARN : Colour (0x22ffffff));
            g.drawRoundedRectangle (r.reduced (0.5f), 8, on ? 2.0f : 1.0f);
            const int code = chordmode::Shared::get().padMap[(size_t) i].load();
            if (r.getHeight() < 46.0f && learning != i && code == 0) { print (g, names[i], r, Justification::centred, 12.0f, on ? Colours::white : TEXT); continue; }
            print (g, names[i], r.withTrimmedBottom (r.getHeight() * 0.4f).translated (0, 4), Justification::centred, 13.0f, on ? Colours::white : TEXT);
            const bool learn = learning == i && (Time::getMillisecondCounter() / 300) % 2 == 0;
            print (g, learning == i ? String ("PRESS A PAD ...") : (code != 0 ? subs[i] + String ("  |  ") + codeName (code) : String (subs[i])),
                   r.withTop (r.getBottom() - r.getHeight() * 0.42f), Justification::centred, 10.0f, learn ? WARN : DIM);
        }
        print (g, "PERFORM  -  hold  |  right-click: settings, learn a controller pad", pad (5).translated (pad (5).getWidth() + 16, 0).withWidth (300), Justification::centredLeft, 10.5f, DIM);
        print (g, "MUTATE  -  most go deeper the longer you hold", pad (11).translated (pad (11).getWidth() + 16, 0).withWidth (300), Justification::centredLeft, 10.5f, DIM);
    }
    if (ts.isEmpty()) print (g, "Add a track first (TRACK > + TRACK)", getLocalBounds().toFloat(), Justification::centred, 16.0f, DIM);
}

static File padFile() { return d4wnHome().getChildFile ("perform-pads.txt"); }
static File fxFile() { return d4wnHome().getChildFile ("perform-settings.txt"); }

/* the pads' own settings: the same in every song, so everyone's LIVE pads become their own */
static void loadFxSettings()
{
    auto t = StringArray::fromTokens (fxFile().loadFileAsString(), " ", "");
    for (int f = 0; f < PerformFx::numFx; ++f)
        for (int k = 0; k < PerformFx::numPar; ++k)
            if (const int i = f * PerformFx::numPar + k; i < t.size())
                PerformFx::setting (f, k) = jlimit (0.0f, 1.0f, t[i].getFloatValue());
}
static void saveFxSettings()
{
    StringArray t;
    for (int f = 0; f < PerformFx::numFx; ++f)
        for (int k = 0; k < PerformFx::numPar; ++k) t.add (String (PerformFx::setting (f, k).load(), 3));
    fxFile().getParentDirectory().createDirectory();
    fxFile().replaceWithText (t.joinIntoString (" "));
}

/* the settings box of a pad: one slider per setting, with what it means in words */
class PadSettings : public Component
{
public:
    PadSettings (int f, const String& name) : fx (f), title (name)
    {
        for (int k = 0; k < PerformFx::numPar; ++k)
        {
            if (*PerformFx::settingName (fx, k) == 0) continue;
            auto* sl = sliders.add (new Slider (Slider::LinearHorizontal, Slider::TextBoxRight));
            sl->setRange (0.0, 1.0, 0.0);
            sl->setTextBoxStyle (Slider::TextBoxRight, true, 130, 20);
            sl->textFromValueFunction = [this, k] (double v) { return String (PerformFx::settingText (fx, k, (float) v)); };
            sl->setValue (PerformFx::setting (fx, k).load(), dontSendNotification);
            sl->setDoubleClickReturnValue (true, PerformFx::defaultSetting (fx, k));
            sl->onValueChange = [sl, this, k] { PerformFx::setting (fx, k) = (float) sl->getValue(); };
            sl->onDragEnd = [] { saveFxSettings(); };
            sl->getProperties().set ("k", k);
            addAndMakeVisible (sl);
        }
        reset.setButtonText ("RESET");
        reset.onClick = [this] {
            for (int k = 0; k < PerformFx::numPar; ++k) PerformFx::setting (fx, k) = PerformFx::defaultSetting (fx, k);
            for (auto* sl : sliders) sl->setValue (PerformFx::setting (fx, (int) sl->getProperties()["k"]).load(), dontSendNotification);
            saveFxSettings();
        };
        addAndMakeVisible (reset);
        setSize (380, 44 + sliders.size() * 34 + 34);
    }
    void paint (Graphics& g) override
    {
        print (g, title + "  -  settings (double-click: default)", getLocalBounds().removeFromTop (30).reduced (10, 0).toFloat(), Justification::centredLeft, 12.0f, TEXT);
        for (auto* sl : sliders)
            print (g, PerformFx::settingName (fx, (int) sl->getProperties()["k"]), Rectangle<float> (10.0f, (float) sl->getY(), 80.0f, (float) sl->getHeight()), Justification::centredLeft, 11.0f, DIM);
    }
    void resized() override
    {
        int y = 36;
        for (auto* sl : sliders) { sl->setBounds (90, y, getWidth() - 100, 28); y += 34; }
        reset.setBounds (getWidth() - 90, y + 2, 80, 24);
    }
private:
    int fx;
    String title;
    OwnedArray<Slider> sliders;
    TextButton reset;
};

void LiveView::loadPadMap()
{
    loadFxSettings();
    auto t = StringArray::fromTokens (padFile().loadFileAsString(), " ", "");
    auto& sh = chordmode::Shared::get();
    for (int i = 0; i < (int) sh.padMap.size(); ++i) sh.padMap[(size_t) i] = t[i].getIntValue();
}

void LiveView::savePadMap()
{
    StringArray t;
    for (auto& m : chordmode::Shared::get().padMap) t.add (String (m.load()));
    padFile().getParentDirectory().createDirectory();
    padFile().replaceWithText (t.joinIntoString (" "));
}

String LiveView::codeName (int code)
{
    if (code == 0) return "-";
    return (code & 0x200) ? "CC " + String (code & 0xff) : MidiMessage::getMidiNoteName (code & 0xff, true, true, 3);
}

void LiveView::padMenu (int i)
{
    auto& sh = chordmode::Shared::get();
    PopupMenu m;
    m.addSectionHeader ("PAD " + String (i + 1) + ":  " + codeName (sh.padMap[(size_t) i].load()));
    m.addItem ("Settings ...", [this, i] {
        static const char* nm[] = { "FILTER", "STUTTER", "TAPE STOP", "ECHO", "WASH", "RISER", "ERODE", "MORPH", "ENTANGLE", "RIPPLE", "GATE", "CRUSH" };
        CallOutBox::launchAsynchronously (std::make_unique<PadSettings> (i, nm[i]), pad (i).toNearestInt() + getScreenPosition(), nullptr);
    });
    m.addItem ("Learn: press a pad or key on your controller", [this, i] {
        auto& sh2 = chordmode::Shared::get();
        learning = i;
        learnSeen = sh2.liveCount.load();
        sh2.needed = true;
        s.refreshLiveInputs();
        repaint();
    });
    m.addItem ("Forget", sh.padMap[(size_t) i].load() != 0, false, [this, i] { chordmode::Shared::get().padMap[(size_t) i] = 0; savePadMap(); s.refreshLiveInputs(); repaint(); });
    m.showMenuAsync ({});
}

void LiveView::timerCallback()
{
    flowTick();
    if (learning >= 0)
    {
        auto& sh = chordmode::Shared::get();
        if (sh.liveCount.load() != learnSeen)
        {
            const int code = sh.lastLive.load();
            for (auto& m : sh.padMap) if (m.load() == code) m = 0;   /* one key, one pad */
            sh.padMap[(size_t) learning] = code;
            learning = -1;
            sh.needed = false;
            savePadMap();
            s.refreshLiveInputs();
        }
    }
    recTick();
    padTick();
    if (! isShowing()) return;
    placeSideButtons();
    {
        const String t = recBars() == 0 ? String ("REC: FREE") : "REC: " + String (recBars()) + (recBars() == 1 ? " BAR" : " BARS");
        if (recLenBtn.text != t) { recLenBtn.text = t; recLenBtn.repaint(); }
    }
    {
        const auto bars = te::toBarFraction (s.edit->getLaunchQuantisation().type.get());
        const String t = bars <= 0 ? String ("START: NOW") : bars < 0.99 ? "START: " + String (roundToInt (bars * 4.0)) + (bars < 0.3 ? " BEAT" : " BEATS")
                                   : "START: " + String (roundToInt (bars)) + (bars < 1.5 ? " BAR" : " BARS");
        if (startBtn.text != t) { startBtn.text = t; startBtn.repaint(); }
    }
    if (learning >= 0) repaint();
    /* an idle grid costs nothing, a playing clip only its own cell */
    auto ts = s.tracks();
    const size_t n = (size_t) (ts.size() * numScenes) + 2;
    const bool all = looks.size() != n;
    if (all) { looks.assign (n, -1); repaint(); }
    for (int ti = 0; ti < ts.size(); ++ti)
        for (int sc = 0; sc < numScenes; ++sc)
        {
            auto& was = looks[(size_t) (ti * numScenes + sc)];
            const auto is = look (*ts[ti], sc);
            if (is == was) continue;
            const bool started = ((is ^ was) & 3) != 0;
            was = is;
            auto r = cell (ti, sc);
            repaint ((started ? r.withTop (cell (ti, 0).getY() - headH) : r).expanded (3).getSmallestIntegerContainer());
        }
    juce::int64 held = 0;
    if (auto* pf = s.perform()) for (int i = 0; i < PerformFx::numFx; ++i) held |= pf->fx.held[i].load() ? (juce::int64) 1 << i : 0;
    if (auto& was = looks[n - 2]; was != held) { was = held; repaint (0, (int) stopCell (0).getBottom(), getWidth(), 2 * padHeight() + 40); }
    if (auto& was = looks[n - 1]; was != playingScene) { was = playingScene; repaint(); }
}

void LiveView::mouseUp (const MouseEvent&)
{
    if (heldPad >= 0) if (auto* pf = s.perform()) pf->uiHeld[heldPad] = false;
    heldPad = -1;
    /* let go without dragging: the clip starts */
    if (pressed.first >= 0)
        if (auto* t = s.tracks()[pressed.first])
        {
            launch (*t, pressed.second, nextStart());
            if (auto* sl = slot (*t, pressed.second)) if (auto* mc = dynamic_cast<te::MidiClip*> (sl->getClip())) s.selectClip (mc);
        }
    pressed = { -1, -1 };
    repaint();
}

void LiveView::launchScene (int scene, std::optional<double> onBeat)
{
    /* one start for the whole row: from a standstill the first track used to begin at once and the rest a bar later */
    const auto start = nextStart (onBeat);
    for (auto* t : s.tracks()) launch (*t, scene, start);
    s.recallSceneChords (scene);
    playingScene = scene;
    flowQueued = false;
    sceneStartBeat = start.beat;
    s.logSceneLaunch (scene, sceneStartBeat);
    if (auto mix = s.sceneMix (scene))
    {
        if (glideBars == 0) s.applyMix (*mix, *mix, 0.0f);
        else { glideFrom = s.currentMix(); glideTo = mix; glideStart = sceneStartBeat; glideLen = glideBars * 4.0; }
    }
}

/* FLOW: a scene with bars set hands over to its next one by itself, a beat before its end (launches are on the bar) */
void LiveView::flowTick()
{
    const double now = s.beatsNow();
    if (glideFrom && glideTo)
    {
        const double t = (now - glideStart) / glideLen;
        if (t >= 0) s.applyMix (*glideFrom, *glideTo, (float) jlimit (0.0, 1.0, t));
        if (t >= 1) { glideFrom.reset(); glideTo.reset(); }
    }
    if (playingScene < 0 || flowQueued || ! s.edit->getTransport().isPlaying()) return;
    const auto f = s.sceneFlow (playingScene);
    if (f.bars <= 0) return;
    const double end = sceneStartBeat + f.bars * 4.0;
    if (now < end - 1.0) return;
    flowQueued = true;
    int next = f.then;
    if (next == -1) next = (playingScene + 1) % numScenes;
    if (next == -2) next = Random::getSystemRandom().nextInt (numScenes);
    /* on the beat the scene ends, whatever START is set to */
    if (next == -3) { const auto start = nextStart (end); for (auto* t : s.tracks()) stopTrack (*t, start); playingScene = -1; return; }
    launchScene (jlimit (0, numScenes - 1, next), end);
}

void LiveView::sceneMenu (int sc)
{
    PopupMenu m, bars, then;
    m.addSectionHeader ("SCENE " + String (sc + 1));
    m.addItem ("Store the mix here (faders, pans, sends)", [this, sc] { s.storeSceneMix (sc); });
    m.addItem ("Store the CHORD MODE set here (it switches with the scene)", [this, sc] { s.storeSceneChords (sc); });
    m.addItem ("Morph: as A", s.sceneMix (sc).has_value(), sceneA == sc, [this, sc] { sceneA = sc; morphA.text = "A: " + String (sc + 1); morph.setValue (0.0); });
    m.addItem ("Morph: as B", s.sceneMix (sc).has_value(), sceneB == sc, [this, sc] { sceneB = sc; morphB.text = "B: " + String (sc + 1); morph.setValue (1.0); });
    m.addSeparator();
    const auto f = s.sceneFlow (sc);
    bars.addItem ("Stays (no flow)", true, f.bars == 0, [this, sc, f] { s.setSceneFlow (sc, { 0, f.then }); });
    for (int b : { 1, 2, 4, 8, 16, 32 })
        bars.addItem (String (b) + (b == 1 ? " bar" : " bars"), true, f.bars == b, [this, sc, f, b] { s.setSceneFlow (sc, { b, f.then }); });
    m.addSubMenu ("FLOW: plays for", bars);
    then.addItem ("the next scene", true, f.then == -1, [this, sc, f] { s.setSceneFlow (sc, { jmax (1, f.bars == 0 ? 4 : f.bars), -1 }); });
    then.addItem ("a random scene", true, f.then == -2, [this, sc, f] { s.setSceneFlow (sc, { jmax (1, f.bars == 0 ? 4 : f.bars), -2 }); });
    then.addItem ("stop", true, f.then == -3, [this, sc, f] { s.setSceneFlow (sc, { jmax (1, f.bars == 0 ? 4 : f.bars), -3 }); });
    then.addSeparator();
    for (int o = 0; o < numScenes; ++o)
        then.addItem ("scene " + String (o + 1) + (o == sc ? " (itself: a loop)" : ""), true, f.then == o, [this, sc, f, o] { s.setSceneFlow (sc, { jmax (1, f.bars == 0 ? 4 : f.bars), o }); });
    m.addSubMenu ("FLOW: then", then);
    m.showMenuAsync ({});
}

void LiveView::mouseDown (const MouseEvent& e)
{
    pressed = { -1, -1 };
    auto ts = s.tracks();
    for (int sc = 0; sc < numScenes; ++sc)
        if (sceneBtn (sc).contains (e.position)) { if (e.mods.isPopupMenu()) sceneMenu (sc); else launchScene (sc); return; }
    for (int i = 0; i < PerformFx::numFx; ++i)
        if (pad (i).contains (e.position))
            {
                if (e.mods.isPopupMenu()) { padMenu (i); return; }
                if (auto* pf = s.perform()) { pf->uiHeld[i] = true; heldPad = i; repaint(); }
                return;
            }
    if (e.position.x >= sceneBtn (0).getX() - 6.0f) return;   /* tracks scrolled under the scenes are not there */
    for (int ti = 0; ti < ts.size(); ++ti)
    {
        if (stopCell (ti).contains (e.position)) { stopTrack (*ts[ti], s.edit->getTransport().isPlaying() ? nextStart() : Start()); return; }
        for (int sc = 0; sc < numScenes; ++sc)
            if (cell (ti, sc).contains (e.position))
            {
                auto* sl = slot (*ts[ti], sc);
                if (e.mods.isPopupMenu() && sl != nullptr && sl->getClip() != nullptr)
                {
                    PopupMenu m;
                    m.addItem ("MUTATE: a variation in the next free slot", [this, sl, ti, sc] {
                        auto tsl = s.tracks();
                        if (auto* c = sl->getClip())
                            for (int o = sc + 1; o < numScenes; ++o)
                                if (auto* free = slot (*tsl[ti], o); free != nullptr && free->getClip() == nullptr) { s.mutateClip (*c, o); break; }
                        repaint();
                    });
                    m.addItem ("Delete clip", [this, sl] { if (auto* c = sl->getClip()) { auto* ct = c->getTrack(); c->removeFromParent(); s.silence (ct); } s.changed(); });
                    m.showMenuAsync ({});
                    return;
                }
                if (sl != nullptr && sl->getClip() != nullptr) pressed = { ti, sc };   /* it starts when you let go: until then it may be a drag */
                else if (! e.mods.isPopupMenu() && (isRecSlot (*ts[ti], sc) || recDot (cell (ti, sc)).expanded (7).contains (e.position))) { recSlot (*ts[ti], sc); return; }
                s.selectTrack (ts[ti]);
                return;
            }
    }
}

void LiveView::mouseDoubleClick (const MouseEvent& e)
{
    if (e.position.x >= sceneBtn (0).getX() - 6.0f) return;
    auto ts = s.tracks();
    for (int ti = 0; ti < ts.size(); ++ti)
        for (int sc = 0; sc < numScenes; ++sc)
            if (cell (ti, sc).contains (e.position))
            {
                if (rec.scene >= 0 || recDot (cell (ti, sc)).expanded (7).contains (e.position)) return;
                const bool beat = s.isRack (*ts[ti]);
                auto* c = newSlotClip (*ts[ti], sc, beat ? 4 : 16, (beat ? "Pattern " : "Clip ") + String (sc + 1));
                if (c == nullptr) return;
                if (auto* mc = dynamic_cast<te::MidiClip*> (c)) s.selectClip (mc);
                s.changed();
                repaint();
                return;
            }
}

/* a scene from a standstill starts every track together, START is followed, many tracks stay reachable */
String LiveView::selfTest()
{
    auto put = [this] (te::AudioTrack& t, int sc, double beats) {
        auto* sl = slot (t, sc);
        if (sl != nullptr && sl->getClip() == nullptr)
            te::insertNewClip (*sl, te::TrackItem::Type::midi, "t", te::EditTimeRange (te::TimePosition(), s.edit->tempoSequence.toTime (te::BeatPosition::fromBeats (beats))));
        return sl != nullptr ? sl->getClip() : nullptr;
    };
    auto& tr = s.edit->getTransport();
    tr.stop (false, false);
    while (s.tracks().size() < 4) s.addTrack (nullptr);
    auto ts = s.tracks();
    te::Clip* a = put (*ts[1], 2, 4), *b = put (*ts[2], 2, 4);
    if (a == nullptr || b == nullptr) return "no clips";
    launchScene (2);
    auto qa = a->getLaunchHandle()->getQueuedEventPosition(), qb = b->getLaunchHandle()->getQueuedEventPosition();
    if (qa.has_value() != qb.has_value() || (qa && std::abs (qa->v.inBeats() - qb->v.inBeats()) > 1.0e-6)) return "a scene from a standstill: the tracks do not start together";
    tr.stop (false, false);
    playingScene = -1;
    /* twenty tracks: every column can be brought on screen, left of the scenes */
    while (s.tracks().size() < 20) s.addTrack (nullptr);
    scrollX = maxScroll();
    if (cell (s.tracks().size() - 1, 0).getRight() > sceneBtn (0).getX()) return "the last track is not reachable";
    if (sceneBtn (0).getRight() > (float) getWidth()) return "the scenes are off screen";
    scrollX = 0;
    if (cell (0, 0).getX() < 0) return "the first track is not reachable";
    return recSelfTest();
}
