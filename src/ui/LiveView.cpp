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
    addChildComponent (editor);
    addAndMakeVisible (stage);
    stage.onMenu = [this] (int i) { padMenu (i); };
    stage.padText = [] (int i) { const int code = chordmode::Shared::get().padMap[(size_t) i].load(); return code != 0 ? codeName (code) : String(); };
    static const char* tips[] = { "PLAY: an effect is there as long as you press", "HOLD: it stays where you let go, a click takes it away", "LOOP: your movement goes on by itself, in time with the song - a click takes it away" };
    for (int i = 0; i < 3; ++i)
    {
        addAndMakeVisible (modeBtn[i]); modeBtn[i].textHeight = 11.0f; modeBtn[i].setTooltip (tips[i]);
        modeBtn[i].isOn = [this, i] { return stage.mode() == i; };
        modeBtn[i].onClick = [this, i] { stage.setMode (i); for (auto& b : modeBtn) b.repaint(); stageButtons(); };
    }
    for (auto* b : { &offBtn, &keysBtn, &viewBtn[0], &viewBtn[1], &lenBtn, &runBtn, &bankBtn[0], &bankBtn[1], &bankBtn[2], &bankBtn[3], &sizeBtn, &clearBtn }) { addAndMakeVisible (b); b->textHeight = 11.0f; }
    offBtn.isOn = [this] { return stage.anyRunning() || stage.rows.running(); };
    offBtn.light = WARN;
    offBtn.onClick = [this] { stage.allOff(); stage.rows.run (false); runBtn.repaint(); };
    for (int i = 0; i < 2; ++i) { viewBtn[i].isOn = [this, i] { return stage.gridView() == (i == 1); }; viewBtn[i].onClick = [this, i] { showGrid (i == 1); }; }
    viewBtn[0].setTooltip ("FIELDS: twelve effects to play with the mouse");
    viewBtn[1].setTooltip ("GRID: paint the effects into the bars, they come in time with the song");
    lenBtn.setTooltip ("How long an effect stays: while you press, until you click it away, or for some bars");
    lenBtn.onClick = [this] {
        PopupMenu m;
        m.addItem ("While I press", true, stage.mode() == LiveStage::playing, [this] { stage.setMode (LiveStage::playing); stageButtons(); });
        m.addItem ("Until I click it away", true, stage.mode() != LiveStage::playing && stage.bars() == 0, [this] { stage.setBars (0); stageButtons(); });
        for (int b : { 1, 2, 4, 8, 16 }) m.addItem (String (b) + (b == 1 ? " bar" : " bars"), true, stage.mode() != LiveStage::playing && stage.bars() == b, [this, b] { stage.setBars (b); stageButtons(); });
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (lenBtn));
    };
    runBtn.isOn = [this] { return stage.rows.running(); };
    runBtn.onClick = [this] { stage.rows.run (! stage.rows.running()); offBtn.repaint(); };
    runBtn.setTooltip ("RUN: the GRID plays along with the song (on the other pages and in the export too)");
    for (int i = 0; i < 4; ++i) { bankBtn[i].isOn = [this, i] { return stage.rows.bank() == i; }; bankBtn[i].onClick = [this, i] { stage.rows.setBank (i); stageButtons(); }; bankBtn[i].setTooltip ("Four grids: switch while it plays"); }
    sizeBtn.setTooltip ("How long the GRID is before it starts again");
    sizeBtn.onClick = [this] {
        PopupMenu m;
        for (int b : { 1, 2, 4, 8, 16 }) m.addItem (String (b) + (b == 1 ? " bar" : " bars"), b * s.timeSig().beats() <= 64.0, std::abs (stage.rows.length() - b * s.timeSig().beats()) < 0.01, [this, b] { stage.rows.setLength (b * s.timeSig().beats()); stageButtons(); });
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (sizeBtn));
    };
    clearBtn.onClick = [this] { stage.rows.clear(); };
    clearBtn.setTooltip ("Take all blocks of this GRID away (UNDO brings them back)");
    offBtn.setTooltip ("Every effect lets go");
    keysBtn.isOn = [this] { return keysOpen; };
    keysBtn.onClick = [this] { showKeys (! keysOpen); };
    keysBtn.setTooltip ("The KEY EDITOR for the selected clip (double-click a clip opens it too)");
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
    s.beforeSongChange.push_back ([me = SafePointer<LiveView> (this)] { if (me != nullptr) { me->dropRec(); me->padTrack = me->padScene = 0; me->thumbs.clear(); } });
    loadPadMap();
    s.refreshLiveInputs();
    s.addChangeListener (this);
    startTimerHz (20);
}

LiveView::~LiveView() { surface::Shared::get().clipPads = false; s.removeChangeListener (this); }

void LiveView::resized()
{
    const int top = stageTop(), body = top + 32, small = body + 2 * padHeight() + 8;
    editor.setBounds (getLocalBounds().withTop (jmin (small + 10, getHeight() - editorLeast)));
    editor.setVisible (keysOpen);
    stage.setBounds (Rectangle<int>::leftTopRightBottom (12, body, getWidth() - 12, keysOpen ? small : getHeight() - 12));
    {
        auto h = Rectangle<int> (12, top, getWidth() - 24, 24);
        keysBtn.setBounds (h.removeFromRight (80)); h.removeFromRight (6); offBtn.setBounds (h.removeFromRight (90)); h.removeFromRight (18);
        auto l = h.withTrimmedLeft (86); for (auto& b : viewBtn) { b.setBounds (l.removeFromLeft (74)); l.removeFromLeft (2); }
        auto q = h;
        lenBtn.setBounds (h.removeFromRight (112)); h.removeFromRight (10);
        for (int i = 2; i >= 0; --i) { modeBtn[i].setBounds (h.removeFromRight (74)); h.removeFromRight (i > 0 ? 2 : 0); }
        clearBtn.setBounds (q.removeFromRight (74)); q.removeFromRight (2); sizeBtn.setBounds (q.removeFromRight (84)); q.removeFromRight (10);
        for (int i = 3; i >= 0; --i) { bankBtn[i].setBounds (q.removeFromRight (32)); q.removeFromRight (2); }
        q.removeFromRight (8); runBtn.setBounds (q.removeFromRight (74));
        stageButtons();
    }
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

Rectangle<float> LiveView::pad (int i) const { return stage.field (i) + stage.getPosition().toFloat(); }

void LiveView::showGrid (bool on) { if (on) keysOpen = false; stage.showGrid (on); resized(); for (auto& b : viewBtn) b.repaint(); keysBtn.repaint(); repaint(); }
void LiveView::stageButtons()
{
    const bool on = stage.gridView();
    for (auto& b : modeBtn) { b.setVisible (! on); b.repaint(); }
    lenBtn.setVisible (! on);
    for (auto* b : { &runBtn, &bankBtn[0], &bankBtn[1], &bankBtn[2], &bankBtn[3], &sizeBtn, &clearBtn }) { b->setVisible (on); b->repaint(); }
    auto bars = [] (int b) { return String (b) + (b == 1 ? " BAR" : " BARS"); };
    lenBtn.text = stage.mode() == LiveStage::playing ? String ("WHILE PRESSED") : stage.bars() == 0 ? String ("NO END") : bars (stage.bars());
    sizeBtn.text = bars (jmax (1, roundToInt (stage.rows.length() / s.timeSig().beats())));
    lenBtn.repaint(); offBtn.repaint();
}
void LiveView::showKeys (bool on) { if (on && stage.gridView()) stage.showGrid (false); keysOpen = on; for (auto& b : viewBtn) b.repaint(); resized(); keysBtn.repaint(); repaint(); }

/* the notes, the steps or the wave of a clip, small */
void LiveView::drawInside (Graphics& g, te::Clip& c, Rectangle<float> r, Colour col, bool playing)
{
    const double len = jmax (0.25, c.getLengthInBeats().inBeats());
    g.setColour (col.interpolatedWith (Colours::white, playing ? 0.7f : 0.45f).withAlpha (playing ? 0.95f : 0.6f));
    if (auto* mc = dynamic_cast<te::MidiClip*> (&c))
    {
        int lo = 127, hi = 0;
        auto& notes = mc->getSequence().getNotes();
        for (auto* n : notes) { lo = jmin (lo, n->getNoteNumber()); hi = jmax (hi, n->getNoteNumber()); }
        if (hi - lo < 7) { const int mid = (hi + lo) / 2; lo = mid - 4; hi = mid + 4; }
        const float h = jlimit (1.5f, 3.0f, r.getHeight() / (float) (hi - lo + 1));
        for (auto* n : notes)
            if (const double at = n->getStartBeat().inBeats(); at >= 0 && at < len)
                g.fillRect (r.getX() + (float) (at / len) * r.getWidth(), r.getBottom() - h - (float) (n->getNoteNumber() - lo) / (float) (hi - lo) * (r.getHeight() - h),
                            jmax (1.5f, (float) (jmin (len - at, n->getLengthBeats().inBeats()) / len) * r.getWidth() - 0.8f), h);
    }
    else if (auto* st = dynamic_cast<te::StepClip*> (&c))
    {
        const int ch = jmin (8, st->getChannels().size()); auto pat = st->getPattern (0); const int n = jmax (1, pat.getNumNotes());
        for (int k = 0; k < ch; ++k)
            for (int i = 0; i < n; ++i)
                if (pat.getNote (k, i)) g.fillRect (r.getX() + (float) i / (float) n * r.getWidth(), r.getBottom() - (float) (k + 1) * r.getHeight() / (float) ch, jmax (1.5f, r.getWidth() / (float) n - 1.0f), jmax (1.5f, r.getHeight() / (float) ch - 1.0f));
    }
    else if (auto* ac = dynamic_cast<te::AudioClipBase*> (&c))
    {
        auto& th = thumbs[c.itemID];
        if (th == nullptr) th = std::make_unique<te::SmartThumbnail> (s.engine, ac->getPlaybackFile(), *this, s.edit.get());
        const auto pos = c.getPosition();
        th->drawChannels (g, r.toNearestInt(), te::TimeRange (te::TimePosition() + pos.getOffset(), pos.getLength()), Decibels::decibelsToGain (ac->getGainDB()));
    }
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
        print (g, "right-click a scene: mix, chords, FLOW  |  a clip: MUTATE, into the arrangement", hint, Justification::centredLeft, 11.0f, DIM);

    auto ts = s.tracks();
    const uint32 now = Time::getMillisecondCounter();
    const auto dirty = g.getClipBounds().toFloat();
    const float tracksEnd = sceneBtn (0).getX() - 6.0f;
    {
    Graphics::ScopedSaveState tracksOnly (g);
    g.reduceClipRegion (Rectangle<float> (0, 0, tracksEnd, (float) getHeight()).toNearestInt());
    if (playingScene >= 0 && ! ts.isEmpty())       /* the scene that plays: its row lies in light */
    {
        const auto row = cell (0, playingScene).withX (0).withRight (tracksEnd).expanded (0, 3);
        g.setGradientFill (ColourGradient (LiveStage::hot().withAlpha (0.01f), 0, 0, LiveStage::hot().withAlpha (0.08f), tracksEnd, 0, false)); g.fillRect (row);
    }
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
                if (const auto take = rec.began && rec.audio ? livewave::of (*s.edit, rec.slotID) : livewave::Take())   /* what you sing or play, across the slot */
                {
                    Graphics::ScopedSaveState part (g);
                    const auto body = r.reduced (4, 3);
                    g.reduceClipRegion (body.getSmallestIntegerContainer());
                    const double len = take.wave->seconds(), all = rec.len > 0 ? rec.len * 60.0 / s.bpm() : len;
                    if (all > 0) livewave::draw (g, *take.wave, body, body.getX(), 0, jmin (len, all), body.getWidth() / all, Colours::white.withAlpha (0.45f), Colours::white.withAlpha (0.8f), false);
                }
                if (rec.began || (now / 250) % 2 == 0) { g.setColour (REC); g.strokePath (chamfer (r.reduced (1), 5), PathStrokeType (2.0f)); }
                const double bl = rec.barLen;
                const int bar = (int) (done / bl) + 1;
                print (g, ! rec.began ? String ("GET READY") : "REC  " + String (bar) + (rec.len > 0 ? " / " + String (roundToInt (rec.len / bl)) : String()), r.reduced (10, 0), Justification::centredLeft, 11.5f, TEXT);
                continue;
            }
            if (c == nullptr)
            {
                g.setColour (theme::dark (0xff05080b).withAlpha (0.8f));
                g.fillRect (r);
                g.setColour (dropHere ? GLOW : LINE.withMultipliedAlpha (0.55f));
                g.drawRect (r, dropHere ? 2.0f : 1.0f);
                /* the red dot: record into this slot (bright on the track the keyboard plays) */
                g.setColour (REC.withAlpha (s.selectedTrack() == t ? 0.75f : 0.16f));
                g.fillEllipse (recDot (r));
                continue;
            }
            auto lh = c->getLaunchHandle();
            const bool playing = lh != nullptr && lh->getPlayingStatus() == te::LaunchHandle::PlayState::playing;
            const bool queued = lh != nullptr && lh->getQueuedStatus().has_value();
            /* black glass, the track's colour only as the light of its notes; what plays burns (the stage's two lamps) */
            const Colour deep = theme::dark (0xff05080b), hot = LiveStage::hot(), mine = playing ? hot : col.withMultipliedSaturation (0.72f).withMultipliedBrightness (0.92f);
            const float phase = playing ? (float) clipPhase (*c) : 0.0f; const bool tall = r.getHeight() > 34;
            {
                Graphics::ScopedSaveState in (g);
                g.reduceClipRegion (r.getSmallestIntegerContainer());
                g.setGradientFill (ColourGradient (deep.interpolatedWith (mine, playing ? 0.10f : 0.05f), 0, r.getY(), deep.interpolatedWith (mine, playing ? 0.30f : 0.17f), 0, r.getBottom(), false));
                g.fillRect (r);
                const float x = r.getX() + phase * r.getWidth();
                if (playing) { g.setGradientFill (ColourGradient (hot.withAlpha (0.10f), r.getX(), 0, hot.withAlpha (0.62f), x + 0.01f, 0, false)); g.fillRect (r.withRight (x)); }
                drawInside (g, *c, r.reduced (5, 3).withTrimmedTop (tall ? 13.0f : 0.0f), mine, playing);
                if (! tall)       /* a low row: the name stands on night, not on the notes */
                { const float w = jmin (r.getWidth(), 26.0f + GlyphArrangement::getStringWidth (font (11.0f, true), c->getName())); g.setGradientFill (ColourGradient (deep.withAlpha (0.86f), r.getX() + w * 0.75f, 0, deep.withAlpha (0.0f), r.getX() + w, 0, false)); g.fillRect (r.withWidth (w)); }
                if (playing) { g.setColour (hot.interpolatedWith (Colours::white, 0.75f)); g.fillRect (x - 0.75f, r.getY(), 1.5f, r.getHeight()); }
                g.setColour (playing ? hot : col.withAlpha (0.85f)); g.fillRect (r.withWidth (2.0f));
            }
            if (playing) { g.setColour (hot.withAlpha (0.10f)); g.drawRect (r.expanded (2.5f), 2.5f); }
            g.setColour (playing ? hot.withAlpha (0.95f) : col.interpolatedWith (Colours::white, 0.2f).withAlpha (0.20f)); g.drawRect (r, 1.0f);
            if (queued && (now / 250) % 2 == 0) { g.setColour (Colours::white); g.drawRect (r, 1.6f); }
            if (dropHere) { g.setColour (GLOW); g.drawRect (r, 2.0f); }
            const auto head2 = r.getHeight() > 34 ? r.withHeight (16.0f).reduced (6, 0) : r.reduced (6, 0);
            Path p; const auto tri = Rectangle<float> (7, 8).withCentre ({ head2.getX() + 4.0f, head2.getCentreY() + (r.getHeight() > 34 ? 1.0f : 0.0f) });
            if (playing) p.addRectangle (tri.reduced (0, 0.5f)); else p.addTriangle (tri.getX(), tri.getY(), tri.getX(), tri.getBottom(), tri.getRight(), tri.getCentreY());
            g.setColour (Colours::white.withAlpha (playing ? 1.0f : 0.8f));
            g.fillPath (p);
            print (g, c->getName(), head2.withTrimmedLeft (13).translated (0, r.getHeight() > 34 ? 1.0f : 0.0f), Justification::centredLeft, 10.5f, Colours::white.withAlpha (playing ? 1.0f : 0.82f));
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
        cap (g, b, sc == playingScene ? 0.75f : 0.0f, (uint32) (1100 + sc));
        Path p;
        auto tri = b.withWidth (b.getHeight()).reduced (b.getHeight() * 0.32f);
        p.addTriangle (tri.getX(), tri.getY(), tri.getX(), tri.getBottom(), tri.getRight(), tri.getCentreY());
        g.setColour (sc == playingScene ? Colours::white : GLOW);
        g.fillPath (p);
        print (g, "SCENE " + String (sc + 1), b.withTrimmedLeft (b.getHeight()), Justification::centredLeft, 11.0f, sc == playingScene ? Colours::white : TEXT);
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
    {
        const auto h = Rectangle<float> (12.0f, (float) stageTop(), (float) modeBtn[0].getX() - 24.0f, 24.0f);
        g.setColour (TEXT); auto pf = mono (15.0f); pf.setExtraKerningFactor (0.14f); g.setFont (pf); g.drawText ("STAGE", h, Justification::centredLeft);
        const auto say = h.withLeft ((float) viewBtn[1].getRight() + 16).withRight ((float) (stage.gridView() ? runBtn : modeBtn[0]).getX() - 10);
        if (say.getWidth() > 330) print (g, stage.gridView() ? "click or drag: paint  |  right-click: take away  |  name: hear it" : "press a field and move  |  right-click: settings, controller pads", say, Justification::centredLeft, 10.5f, DIM);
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
        stage.learning = i;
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
            learning = stage.learning = -1;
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
    if (auto& was = looks[n - 2]; was != (juce::int64) offBtn.lit()) { was = offBtn.lit(); stageButtons(); }
    if (auto& was = looks[n - 1]; was != playingScene) { was = playingScene; repaint(); }
}

void LiveView::mouseUp (const MouseEvent&)
{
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
        else { glideFrom = s.currentMix(); glideTo = mix; glideStart = sceneStartBeat; glideLen = bars::span (*s.edit, sceneStartBeat, glideBars); }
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
    const double end = bars::after (*s.edit, sceneStartBeat, f.bars);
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
    Array<te::Clip*> row; for (auto* t : s.tracks()) if (auto* sl = slot (*t, sc); sl != nullptr && sl->getClip() != nullptr) row.add (sl->getClip());
    m.addItem ("This scene into the arrangement (from the playhead on)", ! row.isEmpty(), false, [this, sc] {
        Array<te::Clip*> now; for (auto* t : s.tracks()) if (auto* sl = slot (*t, sc); sl != nullptr && sl->getClip() != nullptr) now.add (sl->getClip());
        s.slotsToArrangement (now, s.beatsNow()); });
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
                    m.addItem ("Into the arrangement (from the playhead on)", [this, sl] { if (auto* c = sl->getClip()) s.slotsToArrangement ({ c }, s.beatsNow()); });
                    m.addItem ("Or drag it over TRACK at the top and drop it there", false, false, [] {});
                    m.addSeparator();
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
                if (auto* sl = slot (*ts[ti], sc); sl != nullptr && sl->getClip() != nullptr) { if (auto* mc = dynamic_cast<te::MidiClip*> (sl->getClip())) { s.selectClip (mc); showKeys (true); } return; }
                if (rec.scene >= 0 || recDot (cell (ti, sc)).expanded (7).contains (e.position)) return;
                const bool beat = s.isRack (*ts[ti]);
                auto* c = newSlotClip (*ts[ti], sc, s.timeSig().beats() * (beat ? 1 : 4), (beat ? "Pattern " : "Clip ") + String (sc + 1));
                if (c == nullptr) return;
                if (auto* mc = dynamic_cast<te::MidiClip*> (c)) { s.selectClip (mc); showKeys (true); }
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
    if (const auto x = stage.selfTest(); x.isNotEmpty()) return x;
    if (stage.getBottom() > getHeight() || stage.getHeight() < 60) return "the stage does not fit";
    showKeys (true); const bool over = editor.getBounds().intersects (stage.getBounds()); showKeys (false);
    if (over) return "the KEY EDITOR lies over the stage";
    return recSelfTest();
}

void LiveView::demoStage (bool keys, bool grid)
{
    auto ts = s.tracks(); Random r (7);
    for (auto* t : ts) for (int sc = 0; sc < numScenes; ++sc) if (auto* sl = slot (*t, sc)) if (auto* old = sl->getClip()) old->removeFromParent();
    static const int scale[] = { 0, 3, 5, 7, 10 };
    for (int ti = 0; ti < jmin (7, ts.size()); ++ti)
        for (int sc = 0; sc < 5; ++sc)
        {
            if (ti > 0 && (ti * 5 + sc * 3) % 4 == 0) continue;
            auto* sl = slot (*ts[ti], sc); if (sl == nullptr) continue;
            if (auto* old = sl->getClip()) old->removeFromParent();
            auto* c = newSlotClip (*ts[ti], sc, 16, (s.isRack (*ts[ti]) ? "Pattern " : "Idea ") + String (sc + 1));
            if (auto* mc = dynamic_cast<te::MidiClip*> (c))
                for (int k = 0; k < (ti % 3 == 0 ? 6 : 22); ++k)
                    mc->getSequence().addNote (45 + 12 * (ti % 3) + scale[r.nextInt (5)] + 12 * r.nextInt (2), te::BeatPosition::fromBeats (ti % 3 == 0 ? k * 2.5 : k * 0.75), te::BeatDuration::fromBeats (ti % 3 == 0 ? 2.2 : 0.5), 100, 0, nullptr);
            else if (auto* st = dynamic_cast<te::StepClip*> (c))
            { auto p = st->getPattern (0); for (int i = 0; i < 64; ++i) { p.setNote (0, i, i % 4 == 0); p.setNote (1, i, i % 8 == 4); p.setNote (2, i, i % 2 == sc % 2); p.setNote (4, i, r.nextInt (7) == 0); } }
        }
    launchScene (1); showKeys (keys);
    MessageManager::getInstance()->runDispatchLoopUntil (2600); if (grid) { showGrid (true); stage.demoGrid(); } else stage.demo(); MessageManager::getInstance()->runDispatchLoopUntil (grid ? 3300 : 2100); stageButtons();
}
