/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* LIVE: the clip launcher (Ableton's session view). Tracks are columns, scenes are rows. A click launches a clip
 * on the next bar, a scene launches its whole row, stop cells stop a track, BACK TO ARRANGEMENT hands the tracks
 * back to the timeline. Double-click an empty slot: a new clip (a pattern on the BEAT track). */
#include "Views.h"

using namespace theme;

LiveView::LiveView (Session& se) : s (se)
{
    addAndMakeVisible (editor);
    for (auto* b : { &stopAll, &backToArr }) { addAndMakeVisible (b); b->textHeight = 11.5f; }
    stopAll.onClick = [this] { for (auto* t : s.tracks()) stopTrack (*t); };
    backToArr.onClick = [this] {
        for (auto* t : s.tracks()) { stopTrack (*t); t->playSlotClips = false; }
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
    loadPadMap();
    s.refreshLiveInputs();
    s.addChangeListener (this);
    startTimerHz (20);
}

LiveView::~LiveView() { s.removeChangeListener (this); }

void LiveView::resized()
{
    const int gridBottom = (int) stopCell (0).getBottom() + 14 + padH + 10;
    editor.setBounds (getLocalBounds().withTop (jmin (gridBottom, getHeight() - 160)));
    auto r = getLocalBounds().reduced (12, 10).removeFromTop (34);
    backToArr.setBounds (r.removeFromRight (220));
    r.removeFromRight (6);
    stopAll.setBounds (r.removeFromRight (110));
    r.removeFromRight (6);
    capture.setBounds (r.removeFromRight (90));
    r.removeFromRight (6);
    recSong.setBounds (r.removeFromRight (100));
    r.removeFromRight (18);
    glideBtn.setBounds (r.removeFromRight (120));
    r.removeFromRight (6);
    morphB.setBounds (r.removeFromRight (56));
    morph.setBounds (r.removeFromRight (220).reduced (4, 6));
    morphA.setBounds (r.removeFromRight (56));
}

Rectangle<float> LiveView::cell (int track, int scene) const
{
    const float x0 = 12.0f, y0 = 10.0f + 34 + 10 + headH;
    return { x0 + (float) track * colW, y0 + (float) scene * rowH, (float) colW - 6, (float) rowH - 6 };
}

Rectangle<float> LiveView::stopCell (int track) const { return cell (track, numScenes).withHeight (24); }
Rectangle<float> LiveView::sceneBtn (int scene) const
{
    auto c = cell (s.tracks().size(), scene);
    return c.withWidth (90.0f).translated (8, 0);
}

/* the PERFORM pads, under the grid: hold to play */
Rectangle<float> LiveView::pad (int i) const
{
    const float y = stopCell (0).getBottom() + 14;
    const float w = jmin (140.0f, ((float) getWidth() - 24) / 6.0f);
    return { 12.0f + (float) i * w, y, w - 8, (float) padH };
}

te::ClipSlot* LiveView::slot (te::AudioTrack& t, int scene) const
{
    auto& list = t.getClipSlotList();
    list.ensureNumberOfSlots (numScenes);
    return list.getClipSlots()[scene];
}

std::optional<te::MonotonicBeat> LiveView::nextBar()
{
    auto& tr = s.edit->getTransport();
    if (! tr.isPlaying()) { tr.play (false); return std::nullopt; }
    if (auto* ctx = tr.getCurrentPlaybackContext())
        if (auto sp = ctx->getSyncPoint())
        {
            const auto next = s.edit->getLaunchQuantisation().getNext (sp->beat);
            return te::MonotonicBeat { sp->monotonicBeat.v + (next - sp->beat) };
        }
    return std::nullopt;
}

void LiveView::launch (te::AudioTrack& t, int scene)
{
    auto* sl = slot (t, scene);
    auto* c = sl != nullptr ? sl->getClip() : nullptr;
    if (c == nullptr) { stopTrack (t); return; }
    if (auto lh = c->getLaunchHandle())
    {
        const auto at = nextBar();
        /* only one clip per track plays: the others stop where this one starts */
        for (auto* other : t.getClipSlotList().getClipSlots())
            if (auto* oc = other->getClip(); oc != nullptr && oc != c)
                if (auto olh = oc->getLaunchHandle()) olh->stop (at);
        t.playSlotClips = true;
        lh->play (at);
    }
    if (auto* mc = dynamic_cast<te::MidiClip*> (c)) s.selectClip (mc);
}

void LiveView::stopTrack (te::AudioTrack& t)
{
    const auto at = s.edit->getTransport().isPlaying() ? nextBar() : std::nullopt;
    for (auto* sl : t.getClipSlotList().getClipSlots())
        if (auto* c = sl->getClip())
            if (auto lh = c->getLaunchHandle()) lh->stop (at);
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
    print (g, "right-click a scene: mix, chords, FLOW  |  a clip: MUTATE", head.withTrimmedRight (1020), Justification::centredLeft, 11.0f, DIM);

    auto ts = s.tracks();
    const uint32 now = Time::getMillisecondCounter();
    for (int ti = 0; ti < ts.size(); ++ti)
    {
        auto* t = ts[ti];
        const Colour col = s.colourOf (*t);
        auto h = cell (ti, 0).withY (cell (ti, 0).getY() - headH).withHeight ((float) headH - 6);
        g.setColour (col.withAlpha (t->playSlotClips.get() ? 1.0f : 0.55f));
        g.fillRect (h.withHeight (3.0f));
        print (g, t->getName(), h.withTrimmedTop (4), Justification::centredLeft, 12.5f, t->playSlotClips.get() ? TEXT : DIM);

        for (int sc = 0; sc < numScenes; ++sc)
        {
            auto r = cell (ti, sc);
            auto* sl = slot (*t, sc);
            auto* c = sl != nullptr ? sl->getClip() : nullptr;
            if (c == nullptr)
            {
                g.setColour (theme::dark (0xff0b0c0f));
                g.fillPath (chamfer (r, 5));
                g.setColour (LINE);
                g.strokePath (chamfer (r.reduced (0.5f), 5), PathStrokeType (1.0f));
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
            print (g, c->getName(), r.withTrimmedLeft (r.getHeight()).reduced (2, 0), Justification::centredLeft, 11.5f, playing ? theme::dark (0xff050607) : TEXT);
            if (playing)
            {
                const double len = jmax (0.001, c->getLengthInBeats().inBeats());
                const double pos = std::fmod (s.beatsNow(), len);
                g.setColour (theme::dark (0xff050607));
                g.fillRect (r.getX() + 4, r.getBottom() - 4, (float) jlimit (0.0, 1.0, pos / len) * (r.getWidth() - 8), 2.0f);
            }
        }
        auto st = stopCell (ti);
        g.setColour (theme::dark (0xff0b0c0f));
        g.fillPath (chamfer (st, 4));
        g.setColour (DIM);
        g.fillRect (Rectangle<float> (8, 8).withCentre (st.getCentre()));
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
        static const char* names[] = { "FILTER", "STUTTER", "TAPE STOP", "ECHO", "WASH", "RISER" };
        static const char* subs[] = { "sweep down", "1/16 repeat", "slow to a halt", "dotted 1/8", "reverb throw", "2 bar build" };
        auto* pf = s.perform();
        for (int i = 0; i < PerformFx::numFx; ++i)
        {
            auto r = pad (i);
            const bool on = pf != nullptr && pf->fx.held[i].load();
            g.setColour (on ? WARN.withAlpha (0.3f) : theme::dark (0xff121418));
            g.fillRoundedRectangle (r, 8);
            g.setColour (on ? WARN : Colour (0x22ffffff));
            g.drawRoundedRectangle (r.reduced (0.5f), 8, on ? 2.0f : 1.0f);
            print (g, names[i], r.withTrimmedBottom (r.getHeight() * 0.4f).translated (0, 4), Justification::centred, 13.0f, on ? Colours::white : TEXT);
            const int code = chordmode::Shared::get().padMap[(size_t) i].load();
            const bool learn = learning == i && (Time::getMillisecondCounter() / 300) % 2 == 0;
            print (g, learning == i ? String ("PRESS A PAD ...") : (code != 0 ? subs[i] + String ("  |  ") + codeName (code) : String (subs[i])),
                   r.withTop (r.getBottom() - r.getHeight() * 0.42f), Justification::centred, 10.0f, learn ? WARN : DIM);
        }
        print (g, "PERFORM  -  hold  |  right-click: learn a controller pad", pad (5).translated (pad (5).getWidth() + 16, 0).withWidth (300), Justification::centredLeft, 10.5f, DIM);
    }
    if (ts.isEmpty()) print (g, "Add a track first (TRACK > + TRACK)", getLocalBounds().toFloat(), Justification::centred, 16.0f, DIM);
}

static File padFile() { return d4wnHome().getChildFile ("perform-pads.txt"); }

void LiveView::loadPadMap()
{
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
    if (isShowing()) repaint();
}

void LiveView::mouseUp (const MouseEvent&)
{
    if (heldPad >= 0) if (auto* pf = s.perform()) pf->uiHeld[heldPad] = false;
    heldPad = -1;
    repaint();
}

void LiveView::launchScene (int scene, bool fromFlow)
{
    for (auto* t : s.tracks()) launch (*t, scene);
    s.recallSceneChords (scene);
    playingScene = scene;
    flowQueued = false;
    /* the next bar is where it starts */
    sceneStartBeat = std::ceil (s.beatsNow() / 4.0 - 1.0e-6) * 4.0;
    if (! s.edit->getTransport().isPlaying()) sceneStartBeat = s.beatsNow();
    s.logSceneLaunch (scene, sceneStartBeat);
    if (auto mix = s.sceneMix (scene))
    {
        if (glideBars == 0) s.applyMix (*mix, *mix, 0.0f);
        else { glideFrom = s.currentMix(); glideTo = mix; glideStart = sceneStartBeat; glideLen = glideBars * 4.0; }
    }
    ignoreUnused (fromFlow);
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
    if (next == -3) { for (auto* t : s.tracks()) stopTrack (*t); playingScene = -1; return; }
    const int from = playingScene;
    launchScene (jlimit (0, numScenes - 1, next), true);
    sceneStartBeat = end;
    ignoreUnused (from);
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
    for (int ti = 0; ti < ts.size(); ++ti)
    {
        if (stopCell (ti).contains (e.position)) { stopTrack (*ts[ti]); return; }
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
                if (sl != nullptr && sl->getClip() != nullptr) launch (*ts[ti], sc);
                s.selectTrack (ts[ti]);
                return;
            }
    }
}

void LiveView::mouseDoubleClick (const MouseEvent& e)
{
    auto ts = s.tracks();
    for (int ti = 0; ti < ts.size(); ++ti)
        for (int sc = 0; sc < numScenes; ++sc)
            if (cell (ti, sc).contains (e.position))
            {
                auto* sl = slot (*ts[ti], sc);
                if (sl == nullptr || sl->getClip() != nullptr) return;
                const bool beat = ts[ti] == s.beatTrack();
                auto* c = te::insertNewClip (*sl, beat ? te::TrackItem::Type::step : te::TrackItem::Type::midi,
                                             (beat ? "Pattern " : "Clip ") + String (sc + 1),
                                             te::EditTimeRange (te::BeatPosition(), te::BeatDuration::fromBeats (beat ? 4 : 16)));
                if (auto* stc = dynamic_cast<te::StepClip*> (c))
                {
                    stc->repeatSequence = true;
                    if (auto* main = s.stepClip())
                        for (auto* ch : stc->getChannels())
                            if (auto* src = main->getChannels()[ch->getIndex()]) { ch->noteNumber = src->noteNumber.get(); ch->name = src->name.get(); }
                }
                if (auto* mc = dynamic_cast<te::MidiClip*> (c)) s.selectClip (mc);
                s.changed();
                repaint();
                return;
            }
}
