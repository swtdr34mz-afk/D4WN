/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
#include "FourAmView.h"
#include "KitView.h"
#include "VoiceView.h"
#include "NoteFxView.h"
#include "ExternalView.h"
#include "BodyFxView.h"
#include "Views.h"
#include "PanelPixels.h"

using namespace theme;

/* =========================================================================== ChannelRack === */
static PopupMenu allNotes (Session&);
static File soundFile() { return d4wnHome().getChildFile ("rack-sound.txt"); }

ChannelRack::ChannelRack (Session& se) : s (se)
{
    /* the rack's buttons in groups you see at a glance: length, actions, what the pads show, view - each with a symbol */
    {
        const Colour lenC (0xff5fb4ff), actC (0xffff9a3d), laneC (0xffb07cff), viewC (0xff7fd3c6);
        for (auto* b : { &steps16, &steps32, &steps64, &steps128 }) b->light = lenC;
        for (auto& b : pageBtn) b.light = lenC;
        for (auto* b : { &clear, &random }) b->light = actC;
        for (auto& b : laneBtn) b.light = laneC;
        for (auto* b : { &panelBtn, &playlistBtn, &racksBtn, &addCh }) b->light = viewC;
        clear.glyph = [] (Graphics& g, Rectangle<float> r) { g.drawLine ({ r.getTopLeft(), r.getBottomRight() }, 2.0f); g.drawLine ({ r.getTopRight(), r.getBottomLeft() }, 2.0f); };
        random.glyph = [] (Graphics& g, Rectangle<float> r)
        {
            g.drawRoundedRectangle (r.reduced (0.5f), 2.5f, 1.4f);
            const float d = r.getWidth() * 0.16f;
            for (auto pt : { r.getRelativePoint (0.28f, 0.28f), r.getCentre(), r.getRelativePoint (0.72f, 0.72f) }) g.fillEllipse (Rectangle<float> (d, d).withCentre (pt));
        };
        laneBtn[0].glyph = [] (Graphics& g, Rectangle<float> r)   /* STEPS: four keys */
        { const float w = r.getWidth() * 0.42f; for (int i = 0; i < 4; ++i) g.fillRoundedRectangle (r.getX() + (float) (i % 2) * (r.getWidth() - w), r.getY() + (float) (i / 2) * (r.getHeight() - w), w, w, 1.5f); };
        laneBtn[1].glyph = [] (Graphics& g, Rectangle<float> r)   /* VELOCITY: rising bars */
        { for (int i = 0; i < 4; ++i) { const float h = r.getHeight() * (0.3f + 0.23f * (float) i); g.fillRect (r.getX() + (float) i * r.getWidth() * 0.27f, r.getBottom() - h, r.getWidth() * 0.18f, h); } };
        laneBtn[2].glyph = [] (Graphics& g, Rectangle<float> r)   /* CHANCE: % */
        { g.drawLine ({ r.getBottomLeft(), r.getTopRight() }, 1.6f); const float d = r.getWidth() * 0.3f; g.drawEllipse (r.getX(), r.getY(), d, d, 1.4f); g.drawEllipse (r.getRight() - d, r.getBottom() - d, d, d, 1.4f); };
        laneBtn[3].glyph = [] (Graphics& g, Rectangle<float> r)   /* LENGTH: a held bar */
        { g.fillRect (r.getX(), r.getCentreY() - 2, r.getWidth(), 4.0f); g.fillRect (r.getX(), r.getY() + 2, 1.6f, r.getHeight() - 4); g.fillRect (r.getRight() - 1.6f, r.getY() + 2, 1.6f, r.getHeight() - 4); };
        laneBtn[4].glyph = [] (Graphics& g, Rectangle<float> r)   /* PAN: left - right */
        {
            g.drawLine (r.getX(), r.getCentreY(), r.getRight(), r.getCentreY(), 1.6f);
            Path a; a.addTriangle (r.getX(), r.getCentreY(), r.getX() + 5, r.getCentreY() - 4, r.getX() + 5, r.getCentreY() + 4);
            a.addTriangle (r.getRight(), r.getCentreY(), r.getRight() - 5, r.getCentreY() - 4, r.getRight() - 5, r.getCentreY() + 4); g.fillPath (a);
        };
        laneBtn[5].glyph = [] (Graphics& g, Rectangle<float> r)   /* PITCH: a note */
        { g.fillEllipse (r.getX(), r.getBottom() - r.getHeight() * 0.38f, r.getWidth() * 0.5f, r.getHeight() * 0.38f); g.fillRect (r.getX() + r.getWidth() * 0.42f, r.getY(), 1.8f, r.getHeight() * 0.8f);
          g.drawLine (r.getX() + r.getWidth() * 0.45f, r.getY() + 1, r.getRight(), r.getY() + r.getHeight() * 0.3f, 1.8f); };
        panelBtn.glyph = [] (Graphics& g, Rectangle<float> r) { g.drawRect (r, 1.4f); g.fillRect (r.withTrimmedLeft (r.getWidth() * 0.6f)); };
        addCh.glyph = [] (Graphics& g, Rectangle<float> r) { g.fillRect (r.withSizeKeepingCentre (r.getWidth(), 2.2f)); g.fillRect (r.withSizeKeepingCentre (2.2f, r.getHeight())); };
    }
    for (auto* b : { &steps16, &steps32, &clear, &random, &addCh }) { addAndMakeVisible (b); b->textHeight = 11.0f; }
    auto numSteps = [this] { auto* c = s.stepClip(); return c != nullptr ? c->getPattern (0).getNumNotes() : 16; };
    /* 1, 2, 4 and 8 bars: 16, 32, 64, 128 steps in 4/4, 14, 28, 56, 112 in 7/8 */
    steps16.isOn = [this, numSteps] { return numSteps() == s.barSteps(); };
    steps32.isOn = [this, numSteps] { return numSteps() == s.barSteps() * 2; };
    auto setSteps = [this] (int n) {
        if (auto* c = s.stepClip()) s.setPatternLength (*c, jmin (128, n * s.barSteps()));
    };
    steps16.onClick = [setSteps] { setSteps (1); };
    steps32.onClick = [setSteps] { setSteps (2); };
    steps64.isOn = [this, numSteps] { return numSteps() == s.barSteps() * 4; };
    steps128.isOn = [this, numSteps] { return numSteps() == jmin (128, s.barSteps() * 8); };
    steps64.onClick = [this, setSteps] { setSteps (4); viewPage = 0; resized(); };
    steps128.onClick = [this, setSteps] { setSteps (8); viewPage = 0; resized(); };
    for (auto* b : { &steps64, &steps128 }) { addAndMakeVisible (b); b->textHeight = 11.0f; }
    steps64.setTooltip ("Four bars, in pages (buttons under the steps)");
    steps128.setTooltip ("Eight bars, in pages (buttons under the steps)");
    for (int i = 0; i < 8; ++i)
    {
        addChildComponent (pageBtn[i]);
        pageBtn[i].textHeight = 11.0f;
        pageBtn[i].isOn = [this, i] { return viewPage == i; };
        pageBtn[i].onClick = [this, i] { viewPage = i; repaint(); };
        pageBtn[i].setTooltip ("Page " + String (i + 1) + " of the pattern, a bar each (the page that plays has a *)");
    }
    clear.onClick  = [this] { if (auto* c = s.stepClip()) { c->getPattern (0).clear(); repaint(); } };
    random.onClick = [this] { if (auto* c = s.stepClip()) { c->getPattern (0).randomiseSteps(); repaint(); } };
    addCh.onClick  = [this] {
        /* no beat yet (a song started with a synth only): + CHANNEL makes the BEAT track with its kit first */
        if (s.beatTrack() == nullptr) { s.addBeatTrack(); s.say ("BEAT track made - 8 lanes with the K1T, click the steps"); s.changed(); return; }
        if (s.stepClip() == nullptr) { s.setUpBeatTrack (*s.beatTrack()); s.changed(); return; }
        auto* c = s.stepClip();
        if (c->getChannels().size() >= 16) { s.say ("The rack holds 16 lanes"); return; }
        const int i = c->getChannels().size();
        c->insertNewChannel (i);
        if (auto* ch = c->getChannels()[i])
        {
            ch->noteNumber = s.freeLaneNote (i);
            ch->name = "Channel " + String (i + 1);
        }
        s.changed();
    };
    for (int i = 0; i < 6; ++i)
    {
        addAndMakeVisible (laneBtn[i]);
        laneBtn[i].textHeight = 11.0f;
        laneBtn[i].isOn = [this, i] { return lane == i; };
        laneBtn[i].onClick = [this, i] { lane = i; for (auto& b : laneBtn) b.repaint(); repaint(); };
    }
    lane = jlimit (0, 3, SystemStats::getEnvironmentVariable ("D4WN_LANE", "0").getIntValue());   /* for screenshots */
    for (auto* b : { &panelBtn, &playlistBtn, &clearStep }) { addAndMakeVisible (b); b->textHeight = 11.0f; }
    addAndMakeVisible (soundBtn);
    soundBtn.textHeight = 11.0f;
    soundBtn.light = Colour (0xff7fd3c6);
    soundShown = soundFile().loadFileAsString().trim() == "1";
    soundBtn.isOn = [this] { return soundShown; };
    soundBtn.onClick = [this] { soundShown = ! soundShown; soundFile().getParentDirectory().createDirectory(); soundFile().replaceWithText (soundShown ? "1" : "0"); resized(); repaint(); };
    soundBtn.setTooltip ("Every voice's knobs beside its steps. Closed, the steps get the whole width; right-click a step and its own knobs show");
    panelBtn.isOn = [this] { return panelOpen; };
    panelBtn.onClick = [this] { panelOpen = ! panelOpen; resized(); repaint(); };
    panelBtn.setTooltip ("Show or hide the step panel on the right");
    playlistBtn.isOn = [this] { return playlistShown && playlistShown(); };
    playlistBtn.onClick = [this] { if (onTogglePlaylist) onTogglePlaylist(); };
    playlistBtn.setTooltip ("Show or hide the playlist below");
    clearStep.onClick = [this] { if (auto* c = s.stepClip()) { c->getPattern (0).setNote (selCh, selSt, false); s.removeLocks (selCh, selSt); s.setKitLock (selCh, selSt, -1, -1.0f); repaint(); } };
    struct K { ArtKnob* k; int which; const char* tip; };
    for (auto [k, which, tip] : { K { &stepVel, 1, "Velocity of this step" }, K { &stepChance, 2, "Chance: how often this step plays" }, K { &stepLen, 3, "Length of this step" } })
    {
        addAndMakeVisible (k);
        k->get = [this, which] { return laneValue (selCh, selSt, which); };
        k->set = [this, which] (float v) {
            if (auto* c = s.stepClip()) { auto p = c->getPattern (0); if (! p.getNote (selCh, selSt)) p.setNote (selCh, selSt, true); }
            setLaneValue (selCh, selSt, which, v); repaint(); };
        k->resetTo = which == 3 ? 0.5f : 1.0f;
        k->text = [this, which] {
            const float v = laneValue (selCh, selSt, which);
            return which == 1 ? String ((int) std::round (v * 127)) : which == 2 ? String ((int) std::round (v * 100)) + " %" : String (v * 2.0f, 2) + " st";
        };
        k->setTooltip (tip);
    }
    for (int i = 0; i < 9; ++i)
    {
        auto* k = lockKnobs.add (new ArtKnob (40.0f, (uint32) (1200 + i)));
        addAndMakeVisible (k);
        k->get = [this, i] {
            auto* ap = lockParam (i);
            if (ap == nullptr) return 0.0f;
            if (auto v = s.lockAt (selCh, selSt, ap->paramID)) return *v;
            auto r = ap->getValueRange();
            return (ap->getCurrentBaseValue() - r.getStart()) / jmax (0.0001f, r.getLength());
        };
        k->set = [this, i] (float v) { if (auto* ap = lockParam (i)) { s.setLock (selCh, selSt, ap->paramID, v); repaint(); } };
        k->onRightClick = [this, i] { if (auto* ap = lockParam (i)) { s.removeLock (selCh, selSt, ap->paramID); repaint(); } };
        k->text = [this, i] { auto* ap = lockParam (i); return ap != nullptr && s.lockAt (selCh, selSt, ap->paramID) ? String ("LOCK") : String(); };
        k->setTooltip ("Turn: lock this knob on the step  |  right-click: remove the lock  |  double-click: back to the middle");
    }
    for (auto* b : { &kitBtn, &pagePrev, &pageNext }) { addAndMakeVisible (b); b->textHeight = 11.0f; }
    kitBtn.onClick = [this] {
        PopupMenu m;
        m.addItem ("K1T (built-in)", [this] { s.setBeatInstrument (nullptr); lockPage = 0; resized(); repaint(); });
        if (auto* kp = s.kit(); kp != nullptr && s.beatInstrument() == kp)
        {
            /* the K1T's sound for the first eight lanes: the ERROR KIT (LXR engine) or the FM KIT */
            PopupMenu er, st;
            for (int i = 0; i < Session::numErrorKits(); ++i)
                er.addItem (Session::errorKitName (i), [this, i] {
                    if (auto* k2 = s.kit()) { Session::applyErrorKit (*k2, i); s.say (String (Session::errorKitName (i)) + " - every lane is a starting point, more knobs on SHAPE"); s.changed(); }
                });
            for (int i = 0; i < 5; ++i)
                st.addItem (String ("FM ") + Session::kitStyleName (i), [this, i] {
                    if (auto* k2 = s.kit()) { Session::applyKitStyle (*k2, i); s.say (String ("FM KIT: ") + Session::kitStyleName (i) + " - every lane is a starting point, turn the knobs"); s.changed(); }
                });
            er.addSeparator();
            er.addItem ("Load an LXR-02 kit (.SND) ...", [this] {
                auto fc = std::make_shared<FileChooser> ("Load an LXR-02 kit", File(), "*.snd;*.SND");
                fc->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [this, fc] (const FileChooser& f) {
                    if (f.getResult() == File()) return;
                    const auto n = s.importLxrKit (f.getResult());
                    s.say (n.isEmpty() ? String ("That is no LXR-02 kit file") : "ERROR KIT: " + n + " loaded - seven voices, every knob as on the hardware");
                });
            });
            m.addItem ("ANALOG KIT", [this] { if (auto* k2 = s.kit()) { Session::applyAnalogKit (*k2); s.say ("ANALOG KIT - every lane is a starting point, turn the knobs"); s.changed(); } });
            m.addSubMenu ("ERROR KIT", er);
            m.addSubMenu ("FM KIT", st);
        }
        auto swtd = s.swtdInstruments();
        if (! swtd.isEmpty()) m.addSectionHeader ("SWTD DRUM MACHINES AND SYNTHS");
        for (auto& d : swtd) addPluginItem (m, d, [this, d] { s.setBeatInstrument (&d); lockPage = 0; resized(); repaint(); });
        if (swtd.isEmpty()) m.addItem ("No SWTD instruments found yet (P0RT4L installs them)", false, false, [] {});
        if (const auto other = s.otherInstruments(); ! other.isEmpty())   /* a drum library in a sampler: every lane can play any note of it */
        {
            PopupMenu o;
            for (auto& d : other) addPluginItem (o, d, [this, d] { s.setBeatInstrument (&d); lockPage = 0; resized(); repaint(); s.say (d.name + " plays the beat. Its drums on other keys? NOTES moves them all, right-click a lane for one"); });
            m.addSubMenu ("Other plugins", o);
        }
        if (s.linked())
        {
            m.addSeparator();
            m.addItem ("SWTD LINK: take the machine's pattern", [this] { if (s.connectLink (true)) { s.changed(); repaint(); } });
        }
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (kitBtn));
    };
    addAndMakeVisible (lockSearch);
    lockSearch.setFont (font (13.0f, false));
    lockSearch.setTextToShowWhenEmpty ("Find a knob, e.g. BD, decay, filter ...", DIM);
    lockSearch.setColour (TextEditor::backgroundColourId, WELL);
    lockSearch.setColour (TextEditor::outlineColourId, LINE_HI);
    lockSearch.setColour (TextEditor::focusedOutlineColourId, GLOW);
    lockSearch.setIndents (6, 4);
    lockSearch.onTextChange = [this] { lockPage = 0; resized(); repaint(); };
    kitBtn.setTooltip ("What plays the BEAT track: the built-in kit or one of the SWTD drum machines (then its knobs can be locked per step)");
    pagePrev.onClick = [this] { lockPage = jmax (0, lockPage - 1); resized(); repaint(); };
    pageNext.onClick = [this] { if ((lockPage + 1) * 9 < lockList().size()) ++lockPage; resized(); repaint(); };
    laneBtn[1].setTooltip ("Velocity per step: drag up and down on a step");
    laneBtn[2].setTooltip ("Chance per step: how often it plays (Elektron's trig probability)");
    laneBtn[3].setTooltip ("Length per step: short blips to long notes");
    laneBtn[4].setTooltip ("Pan per step (K1T): the middle is the lane's own pan, up = right, down = left");
    laneBtn[5].setTooltip ("Pitch per step (K1T): the middle is the lane's own tune, up to an octave up or down");
    steps16.setTooltip ("One bar of 16ths");
    steps32.setTooltip ("Two bars");
    random.setTooltip ("Throw the dice on the whole pattern");
    addChildComponent (makeBeat);
    makeBeat.textHeight = 13.0f;
    makeBeat.onClick = [this] { if (addCh.onClick) addCh.onClick(); };
    makeBeat.setTooltip ("Make the BEAT track: a drum rack with a kit of 8 sounds");
    addCh.setTooltip ("Add a channel (no BEAT track yet: makes one); right-click a name to load a sample");
    /* RACKS (FL Studio's drum racks): switch between racks, a new one, every drum on its own channel */
    addAndMakeVisible (racksBtn);
    racksBtn.textHeight = 11.0f;
    racksBtn.setTooltip ("RACKS: another drum rack with its own kit and pattern, switch racks, or put every drum on its own mixer channel");
    racksBtn.onClick = [this] {
        PopupMenu m;
        for (auto* t : s.tracks())
            if (s.isRack (*t)) m.addItem (t->getName(), true, t == s.beatTrack(), [this, t] { s.selectTrack (t); s.changed(); });
        m.addSeparator();
        m.addItem ("+ New drum rack", [this] { s.newDrumRack(); });
        m.addItem ("Every drum to its own channel (in a group)", s.stepClip() != nullptr && s.stepClip()->getChannels().size() > 1, false, [this] { s.rackToChannels(); });
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (racksBtn));
    };
    /* the notes of all drums at once (another plugin's drums may lie on other keys): the arrows an octave, the wheel a semitone */
    for (auto* b : { &noteDown, &noteBtn, &noteUp }) { addChildComponent (b); b->textHeight = 11.0f; b->light = racksBtn.light; }
    noteDown.onClick = [this] { moveNotes (-12); }; noteUp.onClick = [this] { moveNotes (12); };
    noteBtn.onClick = [this] { if (s.ownNotes()) allNotes (s).showMenuAsync (PopupMenu::Options().withTargetComponent (noteBtn)); };
    noteDown.setTooltip ("Every drum an octave lower"); noteUp.setTooltip ("Every drum an octave higher");
    noteBtn.setTooltip ("NOTES: where the drums lie on the keyboard (the first one's note). Wheel: all of them a semitone up or down  |  click: more. D4WN remembers it for this instrument");
    const char* tabTips[4] = { "STEP: velocity, chance, length and sound locks of the selected step",
                               "SAMPLE: the selected lane's sample - region, reverse, tune, slicer",
                               "SHAPE: envelope, filter and drive of the selected lane",
                               "PLAY: choke group, one shot / gate, swing, duplicate, own track" };
    for (int i = 0; i < 4; ++i)
    {
        addAndMakeVisible (tabBtn[i]);
        tabBtn[i].textHeight = 11.0f;
        tabBtn[i].setTooltip (tabTips[i]);
        tabBtn[i].isOn = [this, i] { return tab == i; };
        tabBtn[i].onClick = [this, i] {
            tab = i;
            if (i > 0) { s.ensureKit(); lanePanel->page = i; lanePanel->update(); }
            for (auto& b : tabBtn) b.repaint();
            resized(); repaint(); };
    }
    lanePanel = std::make_unique<LanePanel> (s);
    lanePanel->lane = [this] { return selCh; };
    lanePanel->onLoad = [this] { chooseSample (selCh); };
    lanePanel->onSlice = [this] (const File& f) { SliceDialog::open (s, f); };
    addChildComponent (*lanePanel);
    s.addChangeListener (this);
    rebuild();
    startTimerHz (30);
}

ChannelRack::~ChannelRack() { s.removeChangeListener (this); }

void ChannelRack::changeListenerCallback (ChangeBroadcaster*)
{
    for (auto* b : { &steps16, &steps32, &steps64, &steps128 }) b->setVisible (true);   /* the pattern length: in BEGINNER too */
    addCh.setVisible (s.pro());
    for (auto& b : laneBtn) b.setVisible (s.pro());
    if (! s.pro()) lane = 0;
    s.pushStepExtras();
    rebuild();
    repaint();
}

void ChannelRack::rebuild()
{
    auto* c = s.stepClip();
    const int n = c != nullptr ? c->getChannels().size() : 0;
    if (knobs.size() == n) { resized(); return; }
    knobs.clear();
    for (int i = 0; i < n; ++i)
    {
        auto* k = knobs.add (new ArtKnob (30.0f, (uint32) (900 + i * 37)));
        k->get = [this, i] { auto* cl = s.stepClip(); auto* ch = cl != nullptr ? cl->getChannels()[i] : nullptr; return ch != nullptr ? (float) ch->noteValue.get() / 127.0f : 0.0f; };
        k->set = [this, i] (float v) { if (auto* cl = s.stepClip()) if (auto* ch = cl->getChannels()[i]) ch->noteValue = (int) std::round (v * 127); };
        k->resetTo = (float) te::StepClip::defaultNoteValue / 127.0f;
        k->setTooltip ("Velocity of this channel");
        addAndMakeVisible (k);
    }
    resized();
}

void ChannelRack::resized()
{
    auto area = getLocalBounds();
    if (panelOpen) area.removeFromRight (panelW);
    auto head = area.removeFromTop (44).reduced (10, 8);
    head.removeFromLeft (nameW + knobW + 10);
    { int n = 1; for (auto* b : { &steps16, &steps32, &steps64, &steps128 }) { b->text = String (jmin (128, s.barSteps() * n)); n *= 2; } }
    for (auto* b : { &steps16, &steps32, &steps64, &steps128 }) { b->setBounds (head.removeFromLeft (b == &steps128 ? 44 : 38)); head.removeFromLeft (4); }
    head.removeFromLeft (10);
    for (auto* b : { &clear, &random }) { b->setBounds (head.removeFromLeft (86)); head.removeFromLeft (4); }
    head.removeFromLeft (10);
    for (int i = 0; i < 6; ++i) { laneBtn[i].setBounds (head.removeFromLeft (i == 1 ? 98 : i == 4 ? 66 : i == 5 ? 76 : 86)); head.removeFromLeft (2); }
    makeBeat.setVisible (s.stepClip() == nullptr);
    makeBeat.setBounds (getLocalBounds().withSizeKeepingCentre (160, 44).withY (headH + 130));
    /* the view buttons sit on the SEQ row, right */
    auto row2 = Rectangle<int> (0, 46, getWidth() - (panelOpen ? panelW : 0) - 12, 28);
    const bool tight = row2.getWidth() - nameW - 14 < 620;      /* a small window: everything closer together */
    soundBtn.setBounds (row2.removeFromRight (tight ? 62 : 84));
    playlistBtn.setBounds (soundBtn.getBounds().translated (0, -400));   /* DRUMS sits under the arrangement: no playlist of its own */
    row2.removeFromRight (4);
    panelBtn.setBounds (row2.removeFromRight (tight ? 78 : 96));
    row2.removeFromRight (4);
    addCh.setBounds (row2.removeFromRight (tight ? 94 : 110));
    row2.removeFromRight (4);
    racksBtn.setBounds (row2.removeFromRight (tight ? 58 : 76));
    row2.removeFromRight (4);
    /* the pages end before RACKS and leave room for NOTES: narrow ones show only their number */
    {
        const int np = numPages(), room = row2.getRight() - nameW - 14;
        pageW = (room - (s.ownNotes() ? 148 : 0)) / np - 4;
        if (pageW < 24) pageW = room / np - 4;      /* no room for NOTES then: the pages take it all (right-click a lane has the same) */
        pageW = jlimit (16, 66, pageW);
    }
    placeNotes (row2);

    fitRows();
    for (auto* k : knobs) k->setVisible (false);   /* the channel velocity lives in the bars now (VEL) */
    /* the steps fill the room between the names and the value bars, 16 per page, like the machine */
    {
        const int x0 = nameW + 14, room = stepsRight() - x0;
        const auto sig = s.sigAt (s.stepClip());
        stepW = jlimit (sig.steps() > 16 ? 12 : 18, 110, (room - (sig.groups() - 1) * groupGap) / sig.steps());
        pageNames (lastStep);
    }
    {
        /* second header row: SEQ and the pages 1-16, 17-32 ... */
        const int np = numPages();
        viewPage = jlimit (0, np - 1, viewPage);
        auto pr = Rectangle<int> (nameW + 14, 46, 70 * 8, 28);
        for (int i = 0; i < 8; ++i) { pageBtn[i].setVisible (i < np && s.stepClip() != nullptr); pageBtn[i].setBounds (pr.removeFromLeft (pageW)); pr.removeFromLeft (4); }
    }
    firstRow = jlimit (0, jmax (0, knobs.size() - visRows()), firstRow);
    auto p = panelArea().reduced (18, 0);
    {
        auto tr = p.withTop (10).withHeight (28);
        const int tw = (tr.getWidth() - 6) / 4;
        for (auto& b : tabBtn) { b.setVisible (false); b.setBounds (tr.removeFromLeft (tw)); tr.removeFromLeft (2); }   /* the lane pages are in the INSPECTOR */
    }
    const bool has = s.stepClip() != nullptr;   /* no beat yet: no step panel, only + BEAT */
    for (auto* b : { &clear, &random, &panelBtn }) b->setVisible (has);
    soundBtn.setVisible (has && ! panelOpen);
    lanePanel->setVisible (has && panelOpen && tab > 0);
    if (has && panelOpen && tab > 0) lanePanel->setBounds (p.withTop (tabsH + 12).withBottom (getHeight() - 10));
    const bool stepPage = has && panelOpen && tab == 0;
    for (auto* k : { &stepVel, &stepChance, &stepLen }) k->setVisible (stepPage);
    clearStep.setVisible (stepPage);
    if (stepPage)
    {
        auto row = p.withTop (110 + tabsH).withHeight (84);
        const int kw = row.getWidth() / 3;
        stepVel.setBounds (row.removeFromLeft (kw));
        stepChance.setBounds (row.removeFromLeft (kw));
        stepLen.setBounds (row);
        clearStep.setBounds (p.withTop (getHeight() - 52).withHeight (32).removeFromLeft (120));
        auto lk = p.withTop (lockSectionY());
        auto kitRow = lk.removeFromTop (30);
        pageNext.setBounds (kitRow.removeFromRight (28));
        kitRow.removeFromRight (2);
        pagePrev.setBounds (kitRow.removeFromRight (28));
        kitRow.removeFromRight (8);
        kitBtn.setBounds (kitRow);
        lk.removeFromTop (6);
        lockSearch.setBounds (lk.removeFromTop (28));
        lk.removeFromTop (24);
        const int cw = lk.getWidth() / 3;
        for (int i = 0; i < 9; ++i)
        {
            auto* k = lockKnobs[i];
            auto cellR = Rectangle<int> (lk.getX() + (i % 3) * cw, lk.getY() + (i / 3) * 78, cw, 62);
            k->setBounds (cellR.withTrimmedTop (0).withHeight (52));
            k->setVisible (lockParam (i) != nullptr && cellR.getBottom() < getHeight() - 60);
        }
    }
    else for (auto* k : lockKnobs) k->setVisible (false);
    for (auto* b : { &kitBtn, &pagePrev, &pageNext }) b->setVisible (stepPage);
    lockSearch.setVisible (stepPage && s.beatInstrument() != nullptr && s.beatInstrument()->getNumAutomatableParameters() > 0);
}

/* NOTES beside RACKS, where the pages of a long pattern leave room; the arrows go first */
void ChannelRack::placeNotes (Rectangle<int> row)
{
    const int left = nameW + 14 + (s.stepClip() != nullptr ? numPages() * (pageW + 4) : 0), room = row.getRight() - left;
    const bool on = s.ownNotes() && room >= 84, arrows = on && room >= 84 + 60;
    if (on) noteBtn.text = "NOTES " + MidiMessage::getMidiNoteName (s.laneNote (0), true, true, 3);
    if (arrows) { noteUp.setBounds (row.removeFromRight (28)); row.removeFromRight (2); }
    noteBtn.setBounds (row.removeFromRight (84)); row.removeFromRight (2); noteDown.setBounds (row.removeFromRight (28));
    noteBtn.setVisible (on); noteUp.setVisible (arrows); noteDown.setVisible (arrows);
    noteBtn.repaint();
}

void ChannelRack::moveNotes (int by)
{
    const int went = s.moveLaneNotes (by);
    if (went == 0) { s.say ("NOTES: the drums are at the end of the keyboard"); return; }
    s.previewLane (0);
    s.say ("NOTES: the first drum plays " + MidiMessage::getMidiNoteName (s.laneNote (0), true, true, 3) + ", the others move along. D4WN remembers it for " + s.beatInstrument()->getName());
}

Rectangle<float> ChannelRack::nameRect (int ch) const
{
    if (! rowShown (ch)) return {};
    return { 10.0f, rowY (ch) + 3.0f, (float) nameW - 66.0f, (float) rowH - 6.0f };
}

int ChannelRack::perPage() const { return s.barSteps(); }      /* a page is a bar */

/* 1-16, 17-32 ..., a star on the one that plays */
void ChannelRack::pageNames (int playing)
{
    const int pp = perPage(), n = s.stepClip() != nullptr ? s.stepClip()->getPattern (0).getNumNotes() : pp;
    for (int i = 0; i < 8; ++i)
    {
        const String t = (pageW < 52 ? String (i + 1) : String (i * pp + 1) + "-" + String (i * pp + pp)) + (n > pp && playing >= 0 && playing / pp == i ? String (pageW < 52 ? "*" : " *") : String());
        if (pageBtn[i].text != t) { pageBtn[i].text = t; pageBtn[i].repaint(); }
    }
}

int ChannelRack::numPages() const
{
    auto* c = s.stepClip();
    const int n = c != nullptr ? c->getPattern (0).getNumNotes() : 16;
    return jlimit (1, 8, (n + perPage() - 1) / perPage());
}

int ChannelRack::visRows() const { return jmax (1, (getHeight() - headH - 8) / jmax (1, rowH)); }

int ChannelRack::stepsRight() const
{
    const int right = getWidth() - (panelOpen ? panelW : 0) - 12;
    return numBars() > 0 && ! panelOpen ? right - numBars() * 64 - 14 : right;
}

Rectangle<float> ChannelRack::muteRect (int ch, bool solo) const
{
    if (! rowShown (ch)) return {};
    return { (float) nameW - 50.0f + (solo ? 24.0f : 0.0f), rowY (ch) + (float) rowH * 0.5f - 10.0f, 21.0f, 20.0f };
}

/* a step picked with the right mouse button needs its knobs, whatever SOUND says */
int ChannelRack::numBars() const { return s.stepClip() != nullptr && (soundShown || stepSelSt >= 0) ? 7 : 0; }

void ChannelRack::fitRows()
{
    auto* c = s.stepClip();
    const int n = jlimit (1, 8, c != nullptr ? c->getChannels().size() : 8);
    rowH = jlimit (34, 56, (getHeight() - headH - 8) / n);
}

Rectangle<float> ChannelRack::barRect (int ch, int i) const
{
    if (! rowShown (ch) || panelOpen || i >= numBars()) return {};
    const float x0 = (float) stepsRight() + 14.0f;
    return { x0 + (float) i * 64.0f, rowY (ch) + 5.0f, 60.0f, (float) rowH - 10.0f };
}

/* the bars: a linked machine's first knobs of the voice, else the K1T sound (machine or sample) */
te::AutomatableParameter* ChannelRack::linkParam (int ch, int i) const
{
    if (! s.linked() || ! isPositiveAndBelow (ch, (int) s.linkVoices().size())) return nullptr;
    auto& names = s.linkVoices()[(size_t) ch].params;
    if (! isPositiveAndBelow (i, names.size()) || s.beatInstrument() == nullptr) return nullptr;
    for (auto* ap : s.beatInstrument()->getAutomatableParameters()) if (ap->getParameterName() == names[i]) return ap;
    return nullptr;
}

static int kitBarKnob (KitPlugin* k, int note, int i)
{
    const bool machine = k != nullptr && (int) k->flag (note, "machine", 0) != 0;
    static const int sampleK[6] = { kit::TUNE, kit::DECAY, kit::CUTOFF, kit::RESO, kit::DRIVE, kit::GAIN };
    static const int machineK[6] = { kit::MPITCH, kit::MDECAY, kit::MCOLOR, kit::MSHAPE, kit::MSWEEP, kit::GAIN };
    return i == 0 ? -1 : (machine ? machineK : sampleK)[i - 1];   /* bar 0: the lane's velocity */
}

String ChannelRack::barName (int ch, int i) const
{
    if (stepMode (ch))
    {
        if (s.linked() && i > 0) { if (auto* ap = linkParam (ch, i - 1)) return ap->getParameterShortName (4).toUpperCase(); return {}; }
        static const char* stepN[5] = { "VEL", "CHN", "LEN", "PAN", "PIT" };
        return i < 5 ? String (stepN[i]) : String();
    }
    if (s.linked() && i > 0) { if (auto* ap = linkParam (ch, i - 1)) return ap->getParameterShortName (4).toUpperCase(); return {}; }
    if (i == 0) return "VEL";
    static const char* sn[6] = { "TUN", "DEC", "CUT", "RES", "DRV", "LEV" };
    static const char* mn[6] = { "PIT", "DEC", "COL", "SHP", "SWP", "LEV" };
    static const char* ed[6] = { "PIT", "DEC", "FM", "FMP", "SWP", "LEV" };    /* ERROR KIT: BD/TOM, SN/CLAP, CYMBAL+HIHAT */
    static const char* es[6] = { "PIT", "DEC", "NOI", "MIX", "SWP", "LEV" };
    static const char* em[6] = { "PIT", "DEC", "M1P", "M1A", "M2P", "LEV" };
    auto* k = s.kit();
    const int m = k != nullptr ? (int) k->flag (s.laneNote (ch), "machine", 0) : 0;
    static const char* an[6] = { "PIT", "DEC", "TON", "DRV", "SNP", "LEV" };
    if (kit::isAnalog (m)) return an[i - 1];
    if (kit::isError (m)) return (m == kit::M_EDRUM ? ed : m == kit::M_ESNARE ? es : em)[i - 1];
    return m != 0 ? mn[i - 1] : sn[i - 1];
}

float ChannelRack::barValue (int ch, int i) const
{
    auto* c = s.stepClip();
    if (c == nullptr) return 0;
    if (stepMode (ch))
    {
        if (i == 0 || ! s.linked()) return laneValue (ch, stepSelSt, i + 1);   /* VEL, CHANCE, LENGTH, PAN, PITCH of the step */
        auto* ap = linkParam (ch, i - 1);
        if (ap == nullptr) return 0;
        if (auto v = s.lockAt (ch, stepSelSt, ap->paramID)) return *v;
        return ap->getCurrentNormalisedValue();
    }
    if (i == 0) { auto* chan = c->getChannels()[ch]; return chan != nullptr ? (float) chan->noteValue.get() / 127.0f : 0.0f; }
    if (s.linked()) { auto* ap = linkParam (ch, i - 1); return ap != nullptr ? ap->getCurrentNormalisedValue() : 0.0f; }
    auto* k = s.kit();
    return k != nullptr ? k->knob (s.laneNote (ch), kitBarKnob (k, s.laneNote (ch), i)) : 0.0f;
}

void ChannelRack::setBarValue (int ch, int i, float v)
{
    v = jlimit (0.0f, 1.0f, v);
    auto* c = s.stepClip();
    if (c == nullptr) return;
    if (stepMode (ch))
    {
        if (i == 0 || ! s.linked()) { setLaneValue (ch, stepSelSt, i + 1, v); return; }
        if (auto* ap = linkParam (ch, i - 1)) s.setLock (ch, stepSelSt, ap->paramID, v);   /* a sound lock on this step */
        return;
    }
    if (i == 0) { if (auto* chan = c->getChannels()[ch]) chan->noteValue = (int) std::round (v * 127); return; }
    if (s.linked()) { if (auto* ap = linkParam (ch, i - 1)) ap->setNormalisedParameter (v, sendNotification); return; }
    if (auto* k = s.kit()) k->setKnob (s.laneNote (ch), kitBarKnob (k, s.laneNote (ch), i), v);
}

void ChannelRack::mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w)
{
    if (noteBtn.isVisible() && noteBtn.getBounds().contains (e.getPosition())) { noteWheel += w.deltaY; if (std::abs (noteWheel) >= 0.08f) { moveNotes (noteWheel > 0 ? 1 : -1); noteWheel = 0; } return; }
    auto* c = s.stepClip();
    if (c == nullptr || c->getChannels().size() <= visRows()) { Component::mouseWheelMove (e, w); return; }
    firstRow = jlimit (0, c->getChannels().size() - visRows(), firstRow + (w.deltaY < 0 ? 1 : -1));
    resized();
    repaint();
}

Rectangle<float> ChannelRack::padRect (int ch, int step, int numSteps) const
{
    const int pp = perPage();
    if (numSteps > pp)   /* more steps than fit: only the steps of the page in view have a pad */
    {
        if (step / pp != viewPage) return {};
        step -= viewPage * pp;
    }
    if (! rowShown (ch)) return {};
    const float x0 = (float) (nameW + 14);
    return { x0 + (float) step * stepW + (float) s.sigAt (s.stepClip()).groupOf (step) * groupGap, rowY (ch) + 3.0f, (float) stepW - 4.0f, (float) rowH - 6.0f };
}

/* the step look (D4WN night style): an empty step is only its outline, like the transport buttons; a set step is a
   light pipe like the faders - a soft halo, a core that swells along its length, fine LED lines, a hot spot. The
   light is the step's velocity; the playhead makes it flare. */
static Rectangle<float> stepFace (Rectangle<float> cell)
{
    return cell.reduced (jmin (2.0f, cell.getWidth() * 0.06f), 1.0f);
}
static Path stepPath (Rectangle<float> r)
{
    const float c = jmin (4.0f, r.getHeight() * 0.3f);
    Path p;
    p.startNewSubPath (r.getX(), r.getY()); p.lineTo (r.getRight() - c, r.getY()); p.lineTo (r.getRight(), r.getY() + c);
    p.lineTo (r.getRight(), r.getBottom()); p.lineTo (r.getX() + c, r.getBottom()); p.lineTo (r.getX(), r.getBottom() - c); p.closeSubPath();
    return p;
}
static void drawStepOff (Graphics& g, Rectangle<float> r, bool alt)
{
    g.setColour (theme::GLOW.withAlpha (alt ? 0.22f : 0.34f));
    g.strokePath (stepPath (r.reduced (0.5f)), PathStrokeType (1.0f));
}
static void drawStepOn (Graphics& g, Rectangle<float> r, float level, bool hot, uint32 seed, Colour light)
{
    const Colour tone = light.withSaturation (light.getSaturation() * 0.8f);
    for (int k = 3; k >= 1; --k)   /* the halo */
    {
        g.setColour (tone.withAlpha ((hot ? 0.09f : 0.05f) * (float) (4 - k) * level));
        g.fillPath (stepPath (r.expanded (2.2f * (float) k)));
    }
    ColourGradient gr (tone.interpolatedWith (Colours::white, hot ? 0.55f : 0.25f), r.getX(), r.getY(), tone.withAlpha (0.55f), r.getRight(), r.getBottom(), false);
    for (int i = 1; i < 5; ++i)   /* the diffuser is not perfect: the light swells and fades along the step */
        gr.addColour ((double) i / 5.0, tone.withMultipliedBrightness (theme::lampLevel (seed, i)).withAlpha (0.55f + 0.4f * level));
    g.setGradientFill (gr);
    g.fillPath (stepPath (r));
    g.setColour (Colour (0x26000000));   /* the LED strip shows through as hairlines */
    for (float x = r.getX() + 2.0f; x < r.getRight() - 1.0f; x += 2.5f) g.fillRect (x, r.getY() + 1.0f, 0.6f, r.getHeight() - 2.0f);
    g.setGradientFill (ColourGradient (Colours::white.withAlpha (hot ? 0.75f : 0.4f * level), r.getX(), r.getCentreY(), Colours::transparentWhite, r.getX() + r.getWidth() * 0.6f, r.getCentreY(), false));
    g.fillPath (stepPath (r));
    g.setColour (Colours::white.withAlpha (hot ? 0.8f : 0.25f));
    g.strokePath (stepPath (r.reduced (0.5f)), PathStrokeType (0.8f));
}
/* a value as a segmented HUD bar: name and number above, the segments below */
static void drawValueBar (Graphics& g, Rectangle<float> br, const String& name, float v, Colour col)
{
    using namespace theme;
    auto top = br.removeFromTop (br.getHeight() * 0.5f);
    print (g, name, top.withTrimmedLeft (1), Justification::centredLeft, 9.0f, TEXT.withAlpha (0.75f));
    print (g, String (roundToInt (v * 127)), top, Justification::centredRight, 9.5f, col);
    auto bar = br.reduced (0, 1).withHeight (jmin (7.0f, br.getHeight() - 2));
    const int n = 16;
    const float sw = bar.getWidth() / (float) n;
    for (int i = 0; i < n; ++i)
    {
        const bool lit = (float) i / (float) n < v - 0.001f;
        g.setColour (lit ? col.withAlpha (0.55f + 0.45f * ((float) i / (float) n)) : col.withAlpha (0.1f));
        g.fillRect (bar.getX() + (float) i * sw, bar.getY(), sw * 0.62f, bar.getHeight());
    }
}

void ChannelRack::paint (Graphics& g)
{
    using namespace theme;
    coat (g, getLocalBounds(), getTopLevelComponent()->getLocalBounds(), 37);
    auto* c = s.stepClip();
    print (g, s.beatTrack() != nullptr ? s.beatTrack()->getName().toUpperCase() : String ("CHANNEL RACK"), getLocalBounds().removeFromTop (44).toFloat().reduced (14, 0).withWidth ((float) nameW), Justification::centredLeft, 14.0f);
    if (c == nullptr)
    {
        print (g, "No BEAT track in this song yet.\nClick + BEAT below (or drop a drum loop here) - D4WN makes one with a kit of 8 sounds.",
               getLocalBounds().reduced (40).withTrimmedTop (headH + 40).toFloat(), Justification::centredTop, 16.0f, TEXT.withAlpha (0.6f), 3);
        return;
    }

    auto p = c->getPattern (0);
    const int nSteps = p.getNumNotes();
    auto& chans = c->getChannels();
    const auto allLocks = s.locks();
    std::vector<Array<int>> knobLocked;             /* K1T: the steps with knobs of their own */
    for (int i = 0; i < chans.size(); ++i) knobLocked.push_back (s.kitLockSteps (i));

    /* the step under the playhead */
    int now = -1;
    if (s.edit->getTransport().isPlaying())
    {
        const double rel = s.beatsNow() - c->getStartBeat().inBeats(), nl = p.getNoteLength().inBeats();
        if (rel >= 0 && rel < c->getLengthInBeats().inBeats()) now = (int) std::floor (rel / nl) % jmax (1, nSteps);
    }

    print (g, "SEQ", Rectangle<float> (14.0f, 46.0f, 60.0f, 28.0f), Justification::centredLeft, 13.0f, DIM);
    if (chans.size() > visRows())
        print (g, String (firstRow + 1) + "-" + String (jmin (chans.size(), firstRow + visRows())) + " of " + String (chans.size()) + "  (scroll)",
               Rectangle<float> (60.0f, 46.0f, (float) nameW - 50.0f, 28.0f), Justification::centredLeft, 9.5f, DIM);
    /* the step numbers over the grid, every beat brighter (as a HUD scale) */
    const auto sig = s.sigAt (c);
    if (rowShown (firstRow))
        for (int st = 0; st < nSteps; ++st)
        {
            auto r = padRect (firstRow, st, nSteps);
            if (r.isEmpty()) continue;
            const int local = st % perPage();
            print (g, String (st + 1).paddedLeft ('0', 2), r.withY (r.getY() - 13.0f).withHeight (11.0f), Justification::centred, 8.5f,
                   sig.groupStart (local) ? GLOW.withAlpha (0.8f) : DIM.withAlpha (0.6f));
        }
    for (int ch = 0; ch < chans.size(); ++ch)
    {
        if (! rowShown (ch)) continue;
        /* the row: a band, the voice's code big and its name small (like the machine), M and S */
        const bool hit = now >= 0 && p.getNote (ch, now), sel = ch == s.beatLane, muted = s.laneMuted (ch);
        auto band = Rectangle<float> (6.0f, rowY (ch) + 1.0f, (float) (stepsRight() - 2), (float) rowH - 2.0f);
        if (sel) { g.setColour (GLOW.withAlpha (0.05f)); g.fillRect (band); g.setColour (GLOW); g.fillRect (band.getX(), band.getY() + 3, 2.5f, band.getHeight() - 6); }
        g.setColour (Colour (0x0fffffff)); g.fillRect (band.getX() + 4, band.getBottom(), band.getWidth() - 4, 1.0f);
        auto nr = nameRect (ch);
        const String full = chans[ch]->name.get().isNotEmpty() ? chans[ch]->name.get() : drumName (ch);
        print (g, TrigStrip::shortName (full), nr.withHeight (nr.getHeight() * 0.62f).withTrimmedLeft (6), Justification::bottomLeft, 15.0f,
               muted ? DIM : hit ? Colours::white : sel ? GLOW : TEXT);
        print (g, full.toUpperCase(), nr.withTrimmedTop (nr.getHeight() * 0.62f).withTrimmedLeft (6), Justification::topLeft, 8.5f, DIM);
        for (int k = 0; k < 2; ++k)
        {
            auto mr = muteRect (ch, k == 1);
            const bool lit = k == 0 ? muted : (! muted && [&] { for (int o = 0; o < chans.size(); ++o) if (o != ch && ! s.laneMuted (o)) return false; return chans.size() > 1; }());
            const Colour mc = k == 0 ? WARN : GLOW;
            if (lit) { g.setColour (mc.withAlpha (0.85f)); g.fillPath (stepPath (mr)); }
            else { g.setColour (mc.withAlpha (0.35f)); g.strokePath (stepPath (mr.reduced (0.5f)), PathStrokeType (1.0f)); }
            print (g, k == 0 ? "M" : "S", mr, Justification::centred, 10.0f, lit ? Colours::black : mc.withAlpha (0.8f));
        }
        /* the voice's knobs as value bars */
        for (int i = 0; i < numBars(); ++i)
        {
            auto br = barRect (ch, i);
            if (br.isEmpty()) continue;
            const String nm = barName (ch, i);
            if (nm.isEmpty()) continue;
            const float v = barValue (ch, i);
            const bool sm = stepMode (ch);
            bool locked = false;
            if (sm && s.linked() && i > 0) if (auto* ap = linkParam (ch, i - 1)) locked = s.lockAt (ch, stepSelSt, ap->paramID).has_value();
            drawValueBar (g, br.reduced (2, 0), nm, v, sm ? (locked || i == 0 || ! s.linked() ? Colour (0xffffa53d) : Colour (0xff8a6a40)) : GLOW);
        }

        for (int st = 0; st < nSteps; ++st)
        {
            auto r = padRect (ch, st, nSteps);
            if (r.isEmpty()) continue;
            const bool on = p.getNote (ch, st);
            const float vel = (float) p.getVelocity (ch, st) / 127.0f;
            if (lane == 0)
            {
                const auto face = stepFace (r);
                if (on)
                {
                    const float lvl = (s.laneMuted (ch) ? 0.35f : 1.0f) * (0.5f + 0.5f * (vel < 0 ? 1.0f : vel));
                    drawStepOn (g, face, lvl, st == now, (uint32) (ch * 131 + st * 7 + 3), GLOW);
                }
                else drawStepOff (g, face, sig.groupOf (st % sig.steps()) % 2 == 1);
                r = face;
                if (on)
                {
                    /* what was changed on this step, readable at a glance: length as a bar, chance as a number */
                    const double gate = p.getGate (ch, st);
                    if (std::abs (gate - 1.0) > 0.01)
                    {
                        g.setColour (Colour (0xcc050607));
                        g.fillRect (r.getX() + 3, r.getBottom() - 4, (float) jlimit (0.1, 1.0, gate / 2.0) * (r.getWidth() - 6), 2.0f);
                    }
                    const float chance = p.getProbability (ch, st);
                    if (chance < 0.995f)
                    {
                        g.setColour (theme::dark (0xff050607));
                        g.setFont (mono (9.0f));
                        g.drawText (String ((int) std::round (chance * 100)), r.reduced (2, 1), Justification::topLeft);
                    }
                }
                if (on)
                {
                    /* one dot per sound lock, in its knob's colour */
                    int dots = 0;
                    if (knobLocked[(size_t) ch].contains (st)) { g.setColour (Colour (0xffffb020)); g.fillEllipse (r.getRight() - 6.0f, r.getY() + 3.0f, 4.0f, 4.0f); ++dots; }
                    if (auto* inst = s.beatInstrument())
                        for (auto& l : allLocks)
                            if (l.ch == ch && l.st == st && dots < 3)
                            {
                                int pi = 0;
                                for (auto* ap : inst->getAutomatableParameters()) { if (ap->paramID == l.param) break; ++pi; }
                                g.setColour (lockColour (pi));
                                g.fillEllipse (r.getRight() - 6.0f - (float) dots * 5.0f, r.getY() + 3.0f, 4.0f, 4.0f);
                                ++dots;
                            }
                }
                if (stepMode (ch) && st == stepSelSt)
                {
                    g.setColour (Colour (0xffffa53d));
                    g.drawRoundedRectangle (r.expanded (1.5f), 4.0f, 2.0f);
                }
                if (panelOpen && ch == selCh && st == selSt)
                {
                    g.setColour (Colours::white.withAlpha (0.9f));
                    g.drawRoundedRectangle (r.expanded (1.5f), 4.0f, 1.5f);
                }
            }
            else
            {
                /* the lane: a bar per step, the value as its height */
                g.setColour (theme::dark (0xff08090b));
                g.fillPath (chamfer (r, 5));
                g.setColour (LINE_HI);
                g.strokePath (chamfer (r.reduced (0.5f), 5), PathStrokeType (1.0f));
                if (on)
                {
                    const float v = laneValue (ch, st);
                    g.setColour (GLOW.withAlpha (st == now ? 1.0f : 0.8f));
                    if (lane >= 4)
                    {
                        /* pan and pitch go both ways from the middle (the lane's own setting) */
                        auto in = r.reduced (3);
                        const float mid = in.getCentreY(), y = in.getBottom() - v * in.getHeight();
                        g.fillRect (in.getX(), jmin (mid, y), in.getWidth(), jmax (1.5f, std::abs (y - mid)));
                        g.setColour (LINE_HI); g.drawHorizontalLine ((int) mid, in.getX(), in.getRight());
                        if (lane == 5 && std::abs (v - 0.5f) > 0.01f)
                        {
                            g.setColour (TEXT); g.setFont (mono (9.0f));
                            const int semis = roundToInt ((v - 0.5f) * 24.0f);
                            g.drawText ((semis > 0 ? "+" : "") + String (semis), r.reduced (2, 1), Justification::topLeft);
                        }
                    }
                    else
                    {
                        auto bar = r.reduced (3).withTop (r.getBottom() - 3 - v * (r.getHeight() - 6));
                        g.fillRect (bar);
                    }
                }
            }
            if (st == now && ! on) { g.setColour (GLOW.withAlpha (0.3f)); g.fillPath (stepPath (lane == 0 ? stepFace (padRect (ch, st, nSteps)) : r.reduced (2))); }
        }
    }
    paintPanel (g);
}

void ChannelRack::paintPanel (Graphics& g)
{
    using namespace theme;
    auto a = panelArea();
    if (a.isEmpty()) return;
    g.setColour (theme::dark (0xff0d0f12));
    g.fillRect (a);
    g.setColour (LINE);
    g.drawVerticalLine (a.getX(), 0, (float) getHeight());
    if (tab > 0) return;   /* the lane pages paint themselves */
    auto r = a.reduced (18, 0).toFloat().withTrimmedTop ((float) tabsH);
    print (g, "STEP", r.withTop (r.getY() + 14).withHeight (18), Justification::centredLeft, 11.0f, DIM);
    auto* c = s.stepClip();
    const String chName = c != nullptr && c->getChannels()[selCh] != nullptr ? c->getChannels()[selCh]->name.get() : String();
    print (g, String (selSt + 1) + "  " + chName.toUpperCase(), r.withTop (r.getY() + 32).withHeight (28), Justification::centredLeft, 20.0f);
    print (g, "right-click a step to pick it", r.withTop (r.getY() + 62).withHeight (16), Justification::centredLeft, 11.0f, DIM);
    const char* names[] = { "VELOCITY", "CHANCE", "LENGTH" };
    for (int i = 0; i < 3; ++i)
    {
        auto k = (i == 0 ? stepVel : i == 1 ? stepChance : stepLen).getBounds().toFloat();
        print (g, names[i], k.withY (k.getY() - 16).withHeight (14), Justification::centred, 10.5f, DIM);
    }
    auto locks = r.withTop ((float) lockSectionY() - 10);
    g.setColour (LINE);
    g.drawHorizontalLine ((int) locks.getY(), locks.getX(), locks.getRight());
    auto* inst = s.beatInstrument();
    kitBtn.text = (s.linked() ? String ("LINK: ") : String ("KIT: ")) + (inst != nullptr ? inst->getName().toUpperCase() : String ("NONE"));
    print (g, "SOUND LOCKS", Rectangle<float> (locks.getX(), (float) lockSectionY() + 32, 140, 16), Justification::centredLeft, 10.5f, DIM);
    const int nParams = inst != nullptr ? inst->getNumAutomatableParameters() : 0;
    if (nParams == 0)
        print (g, "Pick one of the SWTD drum machines as KIT: then every knob of it can be locked to a step, and the locks show as coloured dots.",
               locks.withTop ((float) lockSectionY() + 56).withHeight (80), Justification::topLeft, 12.0f, TEXT.withAlpha (0.6f), 4);
    else
    {
        print (g, "PAGE " + String (lockPage + 1) + "/" + String (jmax (1, (lockList().size() + 8) / 9)), Rectangle<float> (locks.getRight() - 90, (float) lockSectionY() + 32, 90, 16), Justification::centredRight, 10.0f, DIM);
        for (int i = 0; i < 9; ++i)
        {
            auto* k = lockKnobs[i];
            auto* ap = lockParam (i);
            if (ap == nullptr || ! k->isVisible()) continue;
            const bool locked = s.lockAt (selCh, selSt, ap->paramID).has_value();
            k->light = locked ? lockColour (inst->getAutomatableParameters().indexOf (ap)) : DIM;
            auto kb = k->getBounds().toFloat();
            print (g, ap->getParameterShortName (12).toUpperCase(), kb.withY (kb.getBottom()).withHeight (13), Justification::centred, 9.5f, locked ? TEXT : DIM);
        }
    }
}

Array<te::AutomatableParameter*> ChannelRack::lockList() const
{
    Array<te::AutomatableParameter*> out;
    auto* inst = s.beatInstrument();
    if (inst == nullptr) return out;
    const String q = lockSearch.getText().trim();
    /* SWTD Link: only the knobs of the voice on the selected lane (search still finds all) */
    const StringArray* voice = nullptr;
    if (q.isEmpty() && s.linked() && isPositiveAndBelow (selCh, (int) s.linkVoices().size()))
        voice = &s.linkVoices()[(size_t) selCh].params;
    for (auto* ap : inst->getAutomatableParameters())
        if (voice != nullptr ? voice->contains (ap->getParameterName())
                             : (q.isEmpty() || ap->getParameterName().containsIgnoreCase (q))) out.add (ap);
    /* knobs that are already locked somewhere come first */
    auto all = s.locks();
    std::stable_sort (out.begin(), out.end(), [&all] (auto* a, auto* b) {
        auto has = [&all] (auto* p) { return std::any_of (all.begin(), all.end(), [p] (auto& l) { return l.param == p->paramID; }); };
        return has (a) && ! has (b); });
    return out;
}

te::AutomatableParameter* ChannelRack::lockParam (int i) const
{
    auto list = lockList();
    const int idx = lockPage * 9 + i;
    return idx < list.size() ? list[idx] : nullptr;
}

void ChannelRack::timerCallback()
{
    if (! isShowing()) return;
    auto* c = s.stepClip();
    if (c == nullptr) return;
    const int n = c->getPattern (0).getNumNotes();
    const double nl = c->getPattern (0).getNoteLength().inBeats();
    const int now = s.edit->getTransport().isPlaying() ? (int) std::floor ((s.beatsNow() - c->getStartBeat().inBeats()) / nl) % jmax (1, n) : -1;
    if (now != lastStep)
    {
        lastStep = now;
        pageNames (now);
        repaint();
    }
    if (shownSig != s.sigAt (c)) { shownSig = s.sigAt (c); resized(); repaint(); }      /* another time signature: other pages */
}

void ChannelRack::mouseDown (const MouseEvent& e)
{
    auto* c = s.stepClip();
    if (c == nullptr) return;
    auto p = c->getPattern (0);
    paintValue = -1;
    paintLast = e.position;
    dragBarCh = -1;
    for (int ch = 0; ch < c->getChannels().size(); ++ch)
    {
        if (muteRect (ch, false).contains (e.position)) { s.setLaneMuted (ch, ! s.laneMuted (ch)); repaint(); return; }
        if (muteRect (ch, true).contains (e.position)) { s.soloLane (ch); repaint(); return; }
        for (int i = 0; i < numBars(); ++i)
            if (barRect (ch, i).contains (e.position) && barName (ch, i).isNotEmpty())
            {
                selectLane (ch);
                if (e.getNumberOfClicks() > 1)
                {
                    if (stepMode (ch) && s.linked() && i > 0) { if (auto* ap = linkParam (ch, i - 1)) s.removeLock (ch, stepSelSt, ap->paramID); }
                    else setBarValue (ch, i, i == 0 ? (float) te::StepClip::defaultNoteValue / 127.0f : stepMode (ch) && i == 2 ? 0.5f : stepMode (ch) && i == 1 ? 1.0f : 0.5f);
                    repaint(); return;
                }
                dragBarCh = ch; dragBarI = i; dragBarStart = barValue (ch, i);
                return;
            }
        if (nameRect (ch).contains (e.position))
        {
            selectLane (ch);
            if (e.mods.isPopupMenu()) channelMenu (ch);
            else preview (ch);
            return;
        }
        for (int st = 0; st < p.getNumNotes(); ++st)
            if (padRect (ch, st, p.getNumNotes()).contains (e.position))
            {
                if (lane > 0)
                {
                    if (! p.getNote (ch, st)) { p.setNote (ch, st, true); }
                    setLaneValue (ch, st, jlimit (0.0f, 1.0f, (padRect (ch, st, p.getNumNotes()).getBottom() - e.position.y) / padRect (ch, st, p.getNumNotes()).getHeight()));
                    paintValue = 2;
                    repaint();
                    return;
                }
                if (e.mods.isPopupMenu())
                {
                    /* right-click (HERZRASEN style): the bars of this row now edit this step - its velocity, chance,
                       length, pan, pitch, and on a linked machine its knobs as sound locks. Again: back to the voice. */
                    selCh = ch; selSt = st; s.beatLane = ch;
                    if (stepSelCh == ch && stepSelSt == st) { stepSelCh = stepSelSt = -1; }
                    else
                    {
                        stepSelCh = ch; stepSelSt = st;
                        if (! p.getNote (ch, st)) p.setNote (ch, st, true);
                        s.say ("STEP " + String (st + 1) + " of " + c->getChannels()[ch]->name.get() + ": the bars set this step - right-click it again to go back");
                    }
                    if (panelOpen) lanePanel->update();
                    resized();
                    repaint();
                    return;
                }
                const bool knobsGo = stepSelSt >= 0 && ! soundShown;
                stepSelCh = stepSelSt = -1;
                selCh = ch; selSt = st;
                s.beatLane = ch;
                if (tab > 0) lanePanel->update();
                /* left toggles; a drag paints the same value (FL Studio style) */
                paintValue = p.getNote (ch, st) ? 0 : 1;
                p.setNote (ch, st, paintValue == 1);   /* (silent: setting steps never plays the sound; click the lane's name to hear it) */
                if (knobsGo) { paintValue = -1; resized(); }   /* the grid just got wider under the mouse: no painting with this click */
                repaint();
                return;
            }
    }
}

void ChannelRack::mouseDrag (const MouseEvent& e)
{
    if (dragBarCh >= 0)
    {
        /* drag sideways (or up/down) on a bar: its value, fine with shift */
        const float d = ((float) e.getDistanceFromDragStartX() - (float) e.getDistanceFromDragStartY()) / (e.mods.isShiftDown() ? 600.0f : 150.0f);
        setBarValue (dragBarCh, dragBarI, dragBarStart + d);
        repaint();
        return;
    }
    auto* c = s.stepClip();
    if (c == nullptr || paintValue < 0) return;
    auto p = c->getPattern (0);
    if (paintValue == 2)
    {
        for (int ch = 0; ch < c->getChannels().size(); ++ch)
            for (int st = 0; st < p.getNumNotes(); ++st)
            {
                auto r = padRect (ch, st, p.getNumNotes());
                if (e.position.x >= r.getX() && e.position.x < r.getRight() && ch == firstRow + (int) ((e.mouseDownPosition.y - headH) / rowH) && p.getNote (ch, st))
                    setLaneValue (ch, st, jlimit (0.0f, 1.0f, (r.getBottom() - e.position.y) / r.getHeight()));
            }
        repaint();
        return;
    }
    const auto from = paintLast;
    const int n = jmax (1, (int) (from.getDistanceFrom (e.position) / 6.0f));
    for (int k = 0; k <= n; ++k)
    {
        const auto q = from + (e.position - from) * ((float) k / (float) n);
        for (int ch = 0; ch < c->getChannels().size(); ++ch)
            for (int st = 0; st < p.getNumNotes(); ++st)
                if (padRect (ch, st, p.getNumNotes()).contains (q) && p.getNote (ch, st) != (paintValue == 1))
                {
                    p.setNote (ch, st, paintValue == 1);
                    repaint();
                }
    }
    paintLast = e.position;
}

float ChannelRack::laneValue (int ch, int st, int which) const
{
    auto* c = s.stepClip();
    if (c == nullptr) return 0;
    auto p = c->getPattern (0);
    switch (which)
    {
        case 1:  return jmax (0, p.getVelocity (ch, st)) / 127.0f;
        case 2:  return p.getProbability (ch, st);
        case 4:  return s.stepExtra (ch, st, false);
        case 5:  return s.stepExtra (ch, st, true);
        default: return (float) jlimit (0.0, 1.0, p.getGate (ch, st) / 2.0);
    }
}

void ChannelRack::setLaneValue (int ch, int st, int which, float v)
{
    auto* c = s.stepClip();
    if (c == nullptr) return;
    auto p = c->getPattern (0);
    switch (which)
    {
        case 1:  p.setVelocity (ch, st, jlimit (1, 127, (int) std::round (v * 127))); break;
        case 2:  p.setProbability (ch, st, jlimit (0.05f, 1.0f, v)); break;
        case 4:  s.setStepExtra (ch, st, false, v); break;
        case 5:  s.setStepExtra (ch, st, true, std::round (v * 24.0f) / 24.0f); break;   /* whole semitones */
        default: p.setGate (ch, st, jlimit (0.05, 2.0, (double) v * 2.0)); break;
    }
}

void ChannelRack::preview (int ch) { s.previewLane (ch); }

/* which note a drum lane plays: drum libraries put their sounds on other keys than the K1T */
void laneNoteMenu (PopupMenu& m, Session& s, int ch)
{
    const int now = s.laneNote (ch);
    if (now < 0 || s.linked() || s.kit() != nullptr) return;    /* the K1T and a linked machine keep their own */
    PopupMenu notes;
    for (int o = 0; o < 9; ++o)
    {
        PopupMenu oct; bool here = false;
        for (int n = o * 12 + 12; n < jmin (128, o * 12 + 24); ++n)
        {
            const String gm = MidiMessage::getRhythmInstrumentName (n);
            here = here || n == now;
            oct.addItem (MidiMessage::getMidiNoteName (n, true, true, 3) + "   " + String (n) + (gm.isNotEmpty() ? "   " + gm : String()), true, n == now, [&s, ch, n] { s.setLaneNote (ch, n); s.previewLane (ch); });
        }
        notes.addSubMenu (MidiMessage::getMidiNoteName (o * 12 + 12, true, true, 3) + " ...", oct, true, nullptr, here);
    }
    m.addSubMenu ("Note it plays: " + MidiMessage::getMidiNoteName (now, true, true, 3) + " (" + String (now) + ")", notes);
}

/* all of them at once: a drum machine whose sounds begin on C3 */
static PopupMenu allNotes (Session& s)
{
    const auto now = s.laneNotes();
    auto name = [] (int n) { return MidiMessage::getMidiNoteName (n, true, true, 3); };
    auto move = [&s] (int by) { return [&s, by] { if (s.moveLaneNotes (by) != 0) s.previewLane (0); }; };
    PopupMenu first, all;
    const auto usual = Session::usualNotes();
    for (int n = 12; n < 121; n += 12) first.addItem (name (n), true, n == now[0], move (n - now[0]));
    all.addItem ("An octave up", move (12));
    all.addItem ("An octave down", move (-12));
    all.addItem ("A semitone up", move (1));
    all.addItem ("A semitone down", move (-1));
    all.addSubMenu ("The first drum on", first);
    all.addSeparator();
    Array<int> row, k1t;
    for (int i = 0; i < now.size(); ++i) { row.add (jmin (127, now[0] + i)); k1t.add (i < usual.size() ? usual[i] : now[i]); }
    all.addItem ("One key after the other from " + name (now[0]), true, now == row, [&s, row] { s.setLaneNotes (row); });
    all.addItem ("As on the K1T (" + name (k1t[0]) + ", " + name (k1t[1]) + " ...)", true, now == k1t, [&s, k1t] { s.setLaneNotes (k1t); });
    all.addSeparator();
    all.addItem ("D4WN remembers them for " + s.beatInstrument()->getName(), false, false, [] {});
    return all;
}
void allNotesMenu (PopupMenu& m, Session& s) { if (s.ownNotes()) m.addSubMenu ("Notes of all drums", allNotes (s)); }

void ChannelRack::channelMenu (int ch)
{
    PopupMenu m;
    m.addItem ("Load sample...", [this, ch] { chooseSample (ch); });
    m.addItem ("Slice a loop...", [this] {
        auto fc = std::make_shared<FileChooser> ("Slice a loop", File(), "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3");
        fc->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [this, fc] (const FileChooser& f) {
            if (f.getResult().existsAsFile()) SliceDialog::open (s, f.getResult()); });
    });
    m.addSeparator();
    PopupMenu fill;
    for (int n : { 2, 4, 8, 16 })
        fill.addItem ("Every " + String (n) + " steps", [this, ch, n] {
            if (auto* c = s.stepClip()) { auto p = c->getPattern (0); for (int st = 0; st < p.getNumNotes(); ++st) p.setNote (ch, st, st % n == 0); repaint(); } });
    m.addSubMenu ("Fill", fill);
    m.addItem ("Clear steps", [this, ch] { if (auto* c = s.stepClip()) { c->getPattern (0).clearChannel (ch); repaint(); } });
    m.addItem ("Randomise", [this, ch] { if (auto* c = s.stepClip()) { c->getPattern (0).randomiseChannel (ch); repaint(); } });
    m.addItem ("Shift right", [this, ch] { if (auto* c = s.stepClip()) { c->getPattern (0).shiftChannel (ch, true); repaint(); } });
    m.addItem ("Shift left", [this, ch] { if (auto* c = s.stepClip()) { c->getPattern (0).shiftChannel (ch, false); repaint(); } });
    m.addSeparator();
    laneNoteMenu (m, s, ch); allNotesMenu (m, s);
    m.addItem ("Rename...", [this, ch] {
        auto* c = s.stepClip();
        if (c == nullptr || c->getChannels()[ch] == nullptr) return;
        auto* w = new AlertWindow ("Rename lane", {}, MessageBoxIconType::NoIcon);
        w->addTextEditor ("name", c->getChannels()[ch]->name.get());
        w->addButton ("OK", 1, KeyPress (KeyPress::returnKey));
        w->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));
        w->enterModalState (true, ModalCallbackFunction::create ([this, ch, w] (int r) {
            if (r == 1) if (auto* cl = s.stepClip()) if (auto* chan = cl->getChannels()[ch]) { chan->name = w->getTextEditorContents ("name").trim(); s.changed(); }
        }), true);
    });
    m.addItem ("Duplicate", s.kit() != nullptr, false, [this, ch] { s.duplicateLane (ch); });
    m.addItem ("Own track (own mixer channel)", s.kit() != nullptr, false, [this, ch] { s.laneToOwnTrack (ch); });
    m.addItem ("Remove channel", [this, ch] { if (auto* c = s.stepClip()) if (c->getChannels().size() > 1) { c->removeChannel (ch); s.changed(); } });
    m.showMenuAsync ({});
}

void ChannelRack::selectLane (int ch)
{
    selCh = ch;
    s.beatLane = ch;
    if (tab > 0) lanePanel->update();
    repaint();
}

void ChannelRack::chooseSample (int ch)
{
    auto fc = std::make_shared<FileChooser> ("Load a sample", File(), "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3");
    fc->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [this, ch, fc] (const FileChooser& f) {
        if (f.getResult().existsAsFile()) loadSampleTo (ch, f.getResult()); });
}

void ChannelRack::loadSampleTo (int ch, const File& file)
{
    auto* c = s.stepClip();
    auto* k = s.ensureKit();
    if (c == nullptr || k == nullptr) { s.say ("Samples go into the built-in K1T: switch KIT to \"K1T\" first"); return; }
    auto* chan = c->getChannels()[ch];
    if (chan == nullptr) return;
    const int note = chan->noteNumber.get();
    k->removePad (note);                      /* a fresh sound: no knobs of the old one */
    k->setPadFile (note, file);
    chan->name = file.getFileNameWithoutExtension();
    selectLane (ch);
    s.changed();
}

bool ChannelRack::isInterestedInFileDrag (const StringArray& files)
{
    for (auto& f : files) if (File (f).hasFileExtension ("wav;aif;aiff;flac;ogg;mp3")) return true;
    return false;
}

void ChannelRack::filesDropped (const StringArray& files, int x, int y)
{
    const File f (files[0]);
    auto smp = KitPlugin::load (f);
    if (smp == nullptr) return;
    const double secs = smp->buf.getNumSamples() / smp->rate;
    if (s.beatTrack() == nullptr) s.addBeatTrack();
    auto* c = s.stepClip();
    if (c == nullptr) return;
    int ch = -1;
    for (int i = 0; i < c->getChannels().size(); ++i) if (rowShown (i) && y >= rowY (i) && y < rowY (i) + rowH && x < getWidth() - (panelOpen ? panelW : 0)) ch = i;
    /* a long sound is a loop: cut it; a short one is a hit for the lane under the mouse (or a new lane) */
    if (secs > 1.2) { SliceDialog::open (s, f); return; }
    if (ch < 0)
    {
        if (c->getChannels().size() >= 16) return;
        ch = c->getChannels().size();
        c->insertNewChannel (ch);
        if (auto* chan = c->getChannels()[ch]) chan->noteNumber = s.freeLaneNote (ch);
    }
    loadSampleTo (ch, f);
}

/* ============================================================================== BeatView === */
void nativeToFront (void* window);      /* WinKeys.cpp: the panel's window over the one before it, painted before that one goes (Windows; nothing elsewhere) */
static void panelInFront (AudioProcessorEditor& e)
{
   #if JUCE_WINDOWS
    for (auto* c : e.getChildren()) if (auto* w = dynamic_cast<HWNDComponent*> (c)) nativeToFront (w->getHWND());
   #else
    ignoreUnused (e);
   #endif
}

void DockedPlugin::show (te::Plugin* p)
{
    if (p == plugin.get() && (editor != nullptr || own != nullptr)) return;
    /* the one before stays on the screen until the new one is in its place */
    struct Before { Component::SafePointer<Component> c; ~Before() { if (c != nullptr) c->setVisible (false); } } before { editor.get() };
    park();
    clearShown();
    away = {}; awayOf = nullptr;
    plugin = p;
    home = {};
    if (p != nullptr)
        if (auto* t = dynamic_cast<te::AudioTrack*> (p->getOwnerTrack()); t != nullptr && instrumentOf (*t) == p) home = t->itemID;
    if (auto* fa = dynamic_cast<FourAmPlugin*> (p)) { own = std::make_unique<FourAmView> (*fa, session); placeOwn(); return; }
    if (dynamic_cast<KitPlugin*> (p) != nullptr && session != nullptr) { own = std::make_unique<KitView> (*session); placeOwn(); return; }
    if (auto* v = dynamic_cast<VoiceTunePlugin*> (p)) { own = std::make_unique<VoiceView> (*v); placeOwn(); return; }
    if (auto* n = dynamic_cast<NoteFxPlugin*> (p); n != nullptr && notefx::isBody (n->kind)) { own = std::make_unique<BodyFxView> (*n, session); placeOwn(); return; }
    if (auto* n = dynamic_cast<NoteFxPlugin*> (p)) { own = std::make_unique<NoteFxView> (*n, session); placeOwn(); return; }
    if (auto* x = dynamic_cast<te::InsertPlugin*> (p); x != nullptr && session != nullptr) { own = std::make_unique<ExternalView> (*x, *session); placeOwn(); return; }
    auto* ext = dynamic_cast<te::ExternalPlugin*> (p);
    auto* inst = ext != nullptr ? ext->getAudioPluginInstance() : nullptr;
    if (inst == nullptr || ! inst->hasEditor()) return;
    if (p->windowState != nullptr) p->windowState->closeWindowExplicitly();   /* one editor at a time */
    letGo (*p, this);
    for (size_t i = 0; i < kept.size(); ++i)
        if (kept[i].plugin.get() == p && kept[i].of == inst)
        {
            editor = std::move (kept[i].editor); fit = kept[i].fit; editorOf = inst;
            kept.erase (kept.begin() + (int) i);
            resized();                                  /* (only if the room has changed meanwhile) */
            const auto at = editor->getBounds();
            editor->setVisible (true); editor->toFront (false);
            if (std::abs (editor->getWidth() - at.getWidth()) <= 2 && std::abs (editor->getHeight() - at.getHeight()) <= 2) { fit.w = editor->getWidth(); fit.h = editor->getHeight(); } else { fit.area = {}; resized(); }
            checkFit();
            panelInFront (*editor);
            repaint();
            return;
        }
    Logger::writeToLog ("PLUGIN: opening the panel of " + p->getName());
    editor.reset (inst->createEditorIfNeeded());
    if (editor != nullptr)
    {
        editorOf = inst;
        editor->addKeyListener (&hostKeyListener());
        editor->setTopLeftPosition (20000, 0);          /* out of sight until it has its size */
        addAndMakeVisible (*editor); resized(); panelInFront (*editor); PluginPhotos::get().opened (ext->desc, *editor);
    }
}

/* the shown panel of a plugin goes to the kept ones. It is still visible: show() hides it when the next one stands */
void DockedPlugin::park()
{
    if (editor == nullptr || plugin == nullptr || editorOf == nullptr || ! stillInSong (*plugin)) return;
    kept.push_back ({ plugin, editorOf, std::move (editor), home, fit });
    editorOf = nullptr;
    while ((int) kept.size() > keepsAtMost) { drop (kept.front().editor, kept.front().of); kept.erase (kept.begin()); }
}

void DockedPlugin::drop (std::unique_ptr<AudioProcessorEditor>& e, AudioProcessor* of)
{
    if (e == nullptr) return;
    if (of != nullptr) of->editorBeingDeleted (e.get());
    e->removeKeyListener (&hostKeyListener());
    e.reset();
}

void DockedPlugin::letGo (te::Plugin& p, DockedPlugin* but)
{
    for (auto* d : Array<DockedPlugin*> (everywhere()))
    {
        if (d == but) continue;
        for (size_t i = d->kept.size(); i-- > 0;) if (d->kept[i].plugin.get() == &p) { drop (d->kept[i].editor, d->kept[i].of); d->kept.erase (d->kept.begin() + (int) i); }
        if (d->plugin.get() == &p && d->editor != nullptr) { d->clearShown(); d->repaint(); }
    }
}

void DockedPlugin::letGo (AudioProcessor& of)
{
    for (auto* d : Array<DockedPlugin*> (everywhere()))
    {
        for (size_t i = d->kept.size(); i-- > 0;) if (d->kept[i].of == &of) { drop (d->kept[i].editor, d->kept[i].of); d->kept.erase (d->kept.begin() + (int) i); }
        if (d->editor != nullptr && d->editorOf == &of) { d->clearShown(); d->repaint(); }
    }
}

/* SPACE (and R, C) on a docked plugin's panel: D4WN's transport, not swallowed by the plugin. The hosted editor
   eats every key; a key listener sees them first */
KeyListener& DockedPlugin::hostKeyListener()
{
    struct L : KeyListener
    {
        bool keyPressed (const KeyPress& k, Component*) override
        {
            if (k == KeyPress::spaceKey || k.getTextCharacter() == 'r' || k.getTextCharacter() == 'c')
                if (auto& f = hostKeys(); f) return f (k);
            return false;
        }
    };
    static L l;
    return l;
}

/* its plugin was deleted, alone or with its track, or swapped for another: the old panel goes, and a new instrument on
   the same track shows its own panel in its place */
void DockedPlugin::leave()
{
    te::Plugin::Ptr next;
    if (home.isValid() && plugin != nullptr)
        if (auto* t = dynamic_cast<te::AudioTrack*> (te::findTrackForID (plugin->edit, home))) next = instrumentOf (*t);
    clear();
    repaint();
    if (next != nullptr && onSwapped) onSwapped (*next);
    else if (onGone) onGone();
}

void DockedPlugin::clear()
{
    clearShown();
    for (auto& k : kept) drop (k.editor, k.of);
    kept.clear();
}

void DockedPlugin::clearShown()
{
    drop (editor, editorOf); editorOf = nullptr;
    ownView.setViewedComponent (nullptr, false);
    ownView.setVisible (false);
    own.reset();
    plugin = nullptr;
    fit = {};
}

/* ------------------------------------------------------------ size of our own panels (K1T, 4AM) --- */
static PropertiesFile& panelSizes()
{
    static PropertiesFile f (d4wnHome().getChildFile ("panelsizes.txt"), {});
    return f;
}

String DockedPlugin::ownKey() const { return dynamic_cast<KitPlugin*> (plugin.get()) != nullptr ? "k1t" : "4am"; }
int DockedPlugin::ownSize() const   { return own != nullptr ? panelSizes().getIntValue (ownKey(), 0) : 0; }

void DockedPlugin::setOwnSize (int percent)
{
    if (own == nullptr) return;
    panelSizes().setValue (ownKey(), jlimit (0, 200, percent));
    panelSizes().saveIfNeeded();
    placeOwn();
}

void DockedPlugin::placeOwn()
{
    if (own == nullptr) return;
    const int pc = ownSize();
    if (pc <= 0)
    {
        ownView.setViewedComponent (nullptr, false);
        ownView.setVisible (false);
        addAndMakeVisible (*own);
    }
    else
    {
        if (ownView.getParentComponent() == nullptr) addChildComponent (ownView);
        ownView.setScrollBarsShown (true, true, false, false);
        ownView.setScrollBarThickness (10);
        own->setSize ((int) std::round (1600.0f * (float) pc / 100.0f), (int) std::round (640.0f * (float) pc / 100.0f));
        ownView.setViewedComponent (own.get(), false);
        ownView.setVisible (true);
    }
    resized();
}

void DockedPlugin::resized()
{
    if (own != nullptr)
    {
        if (ownView.isVisible())
        {
            /* smaller than the zone: centred; bigger: the zone with scroll bars */
            auto r = getLocalBounds();
            const bool scrollW = own->getWidth() > r.getWidth(), scrollH = own->getHeight() > r.getHeight();
            const int w = jmin (r.getWidth(),  own->getWidth()  + (scrollH ? 10 : 0));
            const int h = jmin (r.getHeight(), own->getHeight() + (scrollW ? 10 : 0));
            ownView.setBounds (r.withSizeKeepingCentre (w, h));
        }
        else own->setBounds (getLocalBounds());
        return;
    }
    if (editor == nullptr) return;
    auto area = getLocalBounds().reduced (8);
    /* fill the space if the editor can be resized, keep its own size and centre it if not */
    if (editor->isResizable())
    {
        const bool asLeft = std::abs (editor->getWidth() - fit.w) <= 2 && std::abs (editor->getHeight() - fit.h) <= 2;
        if (! asLeft || fit.area.getWidth() != area.getWidth() || fit.area.getHeight() != area.getHeight())
        {
            if (! asLeft || fit.shape <= 0) fit.shape = (double) editor->getWidth() / jmax (1, editor->getHeight());      /* new, or it has taken another shape by itself */
            int w = area.getWidth(), h = (int) (w / fit.shape);
            if (h > area.getHeight()) { h = area.getHeight(); w = (int) (h * fit.shape); }
            editor->setSize (w, h);
            fit.area = area; fit.w = editor->getWidth(); fit.h = editor->getHeight();
        }
    }
    else if (plugin != nullptr && ! Session::isSwtdPlugin (*plugin)) fitForeign (area);
    else
    {
        /* a fixed-size editor of ours bigger than the zone: smaller (as on a laptop), never cut off */
        editor->setScaleFactor (1.0f);
        const float sc = jmin (1.0f, (float) area.getWidth() / (float) jmax (1, editor->getWidth()), (float) area.getHeight() / (float) jmax (1, editor->getHeight()));
        if (sc < 0.999f) editor->setScaleFactor (jmax (0.4f, sc));
    }
    editor->setCentrePosition (area.getCentre());
    followWindow();
    checkFit();
}

void DockedPlugin::followWindow()
{
   #if JUCE_LINUX
    if (editor == nullptr || ! getLocalBounds().expanded (2).contains (editor->getBounds())) return;      /* its room has moved and got smaller: it goes along when it has its new size, or it would lie over the bar at the bottom */
    for (auto* c : editor->getChildren()) if (auto* x = dynamic_cast<XEmbedComponent*> (c)) x->updateEmbeddedBounds();
   #endif
}

int DockedPlugin::widthAt (int height) const
{
    const double inside = jmax (1, height - 16);
    if (own != nullptr) return ownView.isVisible() ? own->getWidth() + (own->getHeight() > height ? 10 : 0) : roundToInt (height * 2.5);
    if (editor == nullptr) return 0;
    if (! editor->isResizable()) return editor->getWidth() + 22;
    const double shape = fit.shape > 0 ? fit.shape : (double) editor->getWidth() / jmax (1, editor->getHeight());
    return (int) std::ceil (inside * shape) + 18;
}

/* it hears of a new scale only when there is one, never of two in a row, and only of one that gives it whole pixels (PluginFit.h) */
void DockedPlugin::fitForeign (Rectangle<int> area)
{
    if (editor->getPeer() == nullptr || area.getWidth() < 60 || area.getHeight() < 60) return;
    const auto px = PanelPixels::of (*editor);
    if (px.w != fit.lastW || px.h != fit.lastH)      /* new, or it has changed its size by itself */
    {
        fit.lastW = px.w; fit.lastH = px.h;
        fit.fullW = roundToInt ((float) px.w / fit.given); fit.fullH = roundToInt ((float) px.h / fit.given);
    }
    const auto to = plugfit::into (fit.fullW, fit.fullH, px.native, (float) area.getWidth() * px.per, (float) area.getHeight() * px.per);
    if (to.user > 0.0f)
    {
        if (to.user == fit.given) return;
        fit.given = to.user;
        editor->setScaleFactor (fit.given);
        const auto now = PanelPixels::of (*editor); fit.lastW = now.w; fit.lastH = now.h;
        Logger::writeToLog ("PLUGIN: " + plugin->getName() + " is " + String (fit.fullW) + " x " + String (fit.fullH) + " pixels, drawn at " + String (px.native * fit.given, 4) + ": " + String (fit.lastW) + " x " + String (fit.lastH));
    }
    else if (to.needH > 0.0f) fit.moreH = jmax (fit.moreH, (int) std::ceil (to.needH / px.per) + 30);      /* (its margin, and the bar above the zone) */
}

/* a plugin that cannot get smaller would hang over the arrangement (on Windows it is a window of its own and is not
   cut off): then it is hidden, and the zone says why and offers its own window */
void DockedPlugin::checkFit()
{
    if (editor == nullptr) { popBtn.setVisible (false); tooBig = false; return; }   /* (our own panels always fit: they scale) */
    const auto room = getScreenBounds().expanded (2);
    const auto need = editor->getScreenBounds();
    const bool fits = room.contains (need) || ! isShowing();
    if (fits != editor->isVisible()) { editor->setVisible (fits); repaint(); }
    popBtn.setVisible (! fits);
    popBtn.setBounds (getLocalBounds().withSizeKeepingCentre (160, 34).translated (0, 46));
    tooBig = ! fits;
}

/* behind a docked plugin: the surface of a device - dark gunmetal powder coat, a fine "+" grid, vent slots, screws,
   serial numbers and a few worn neon hairlines (the D4WN night style). Drawn once per size. */
static Image deviceSurface (int w, int h)
{
    Image im (Image::RGB, jmax (1, w), jmax (1, h), true);
    Graphics g (im);
    g.setGradientFill (ColourGradient (Colour (0xff0d1116), 0, 0, Colour (0xff06080b), 0, (float) h, false));
    g.fillAll();
    Random r (12);
    /* the powder coat: fine speckle */
    for (int i = 0; i < w * h / 40; ++i)
    {
        g.setColour (Colours::white.withAlpha (0.012f + 0.02f * r.nextFloat()));
        g.fillRect ((float) r.nextInt (jmax (1, w)), (float) r.nextInt (jmax (1, h)), 1.0f, 1.0f);
    }
    /* the + grid */
    g.setColour (theme::GLOW.withAlpha (0.07f));
    for (int x = 40; x < w; x += 80)
        for (int y = 30; y < h; y += 80) { g.fillRect ((float) x - 3, (float) y, 7.0f, 1.0f); g.fillRect ((float) x, (float) y - 3, 1.0f, 7.0f); }
    /* vent slots along both sides, in blocks */
    for (int side = 0; side < 2; ++side)
    {
        const float x0 = side == 0 ? 26.0f : (float) w - 26.0f - 70.0f;
        for (float y = 40; y < (float) h - 60; y += 120)
            for (int k = 0; k < 6; ++k)
            {
                auto sl = Rectangle<float> (x0, y + (float) k * 11, 70, 5);
                g.setColour (Colour (0xff020304)); g.fillRoundedRectangle (sl, 2.5f);
                g.setColour (Colours::white.withAlpha (0.05f)); g.drawHorizontalLine ((int) sl.getBottom(), sl.getX() + 2, sl.getRight() - 2);
            }
    }
    /* screws in the corners */
    for (auto pt : { Point<float> (14, 14), Point<float> ((float) w - 14, 14), Point<float> (14, (float) h - 14), Point<float> ((float) w - 14, (float) h - 14) })
    {
        g.setGradientFill (ColourGradient (Colour (0xff3a4048), pt.x - 3, pt.y - 3, Colour (0xff101317), pt.x + 3, pt.y + 3, false));
        g.fillEllipse (pt.x - 5, pt.y - 5, 10, 10);
        g.setColour (Colour (0xff050607)); g.drawLine (pt.x - 3.5f, pt.y + 1.0f, pt.x + 3.5f, pt.y - 1.0f, 1.2f);
    }
    /* serial numbers and a hazard tag, small */
    g.setFont (theme::font (9.0f, false));
    g.setColour (theme::GLOW.withAlpha (0.22f));
    for (int i = 0; i < 6; ++i)
        g.drawText ("D4WN-" + String (1000 + r.nextInt (8999)) + "  " + String (r.nextFloat() * 9.0f, 4) + "   0 . " + String (r.nextInt (9)) + "  " + String (r.nextInt (9)),
                    (i % 2 == 0 ? 110 : w - 330), 60 + (i / 2) * 140, 220, 12, Justification::left);
    for (int i = 0; i < 6; ++i)
    {
        g.setColour (Colour (0xffff2a4f).withAlpha (0.35f));
        g.fillRect ((float) w - 120.0f + (float) i * 14.0f, (float) h - 34.0f, 8.0f, 6.0f);
    }
    /* worn neon hairlines */
    for (int i = 0; i < 4; ++i)
    {
        const float y = 20.0f + r.nextFloat() * ((float) h - 40.0f);
        float x = 0;
        while (x < (float) w)
        {
            const float run = 20.0f + r.nextFloat() * 160.0f;
            if (r.nextFloat() > 0.25f) { g.setColour (theme::GLOW.withAlpha (0.05f + 0.08f * r.nextFloat())); g.fillRect (x, y, run, 1.0f); }
            x += run + r.nextFloat() * 60.0f;
        }
    }
    /* scratches */
    for (int i = 0; i < w * h / 9000; ++i)
    {
        const float x = r.nextFloat() * (float) w, y = r.nextFloat() * (float) h, l = 6.0f + r.nextFloat() * 50.0f, a = r.nextFloat() - 0.5f;
        g.setColour (Colours::white.withAlpha (0.02f + 0.04f * r.nextFloat()));
        g.drawLine (x, y, x + l * std::cos (a), y + l * std::sin (a), 0.6f);
    }
    return im;
}

static bool isSoundFile (const String& path)
{
    return File (path).hasFileExtension ("wav;aif;aiff;flac;ogg;mp3");
}

bool DockedPlugin::isInterestedInFileDrag (const StringArray& files)
{
    return session != nullptr && plugin != nullptr && files.size() > 0 && isSoundFile (files[0])
        && session->sampleTarget (plugin.get()).isNotEmpty();
}

void DockedPlugin::filesDropped (const StringArray& files, int, int)
{
    dropHover = false;
    repaint();
    if (session != nullptr && plugin != nullptr && ! files.isEmpty()) session->handSample (plugin.get(), File (files[0]));
}

void DockedPlugin::paintOverChildren (Graphics& g)
{
    if (! dropHover) return;
    g.setColour (theme::lamp (Colour (0xff35e0ff)).withAlpha (0.8f));
    g.drawRect (getLocalBounds().reduced (2), 3);
}

void DockedPlugin::paint (Graphics& g)
{
    if (bare) { g.fillAll (theme::dark (0xff0b0d10)); g.setColour (theme::GLOW.withAlpha (0.22f)); g.drawRect (getLocalBounds(), 1); }
    else {
    if (surface.getWidth() != getWidth() || surface.getHeight() != getHeight()) surface = deviceSurface (getWidth(), getHeight());
    g.drawImageAt (surface, 0, 0); }
    if (own != nullptr) return;
    if (editor == nullptr) theme::print (g, plugin == nullptr && away.isNotEmpty() ? (away + (awayPlain ? " has its own window (close it, and it is here again)" : " has its own window (its DOCK BACK brings it here)")).toRawUTF8() : plugin == nullptr ? "Nothing on this track yet. Drag a plugin onto it from the right" : "This plugin has no panel of its own", getLocalBounds().toFloat(), Justification::centred, 15.0f, theme::DIM);
    else if (tooBig)
        theme::print (g, (plugin != nullptr ? plugin->getName().toUpperCase() : String()) + " needs more room (" + String (editor->getWidth()) + " x " + String (editor->getHeight())
                         + ").\nMake D4WN bigger, hide the INSPECTOR (F7) - or give it its own window:",
                      getLocalBounds().toFloat().reduced (20).withTrimmedBottom (40), Justification::centred, 14.0f, theme::TEXT.withAlpha (0.7f), 3);
}

BeatView::BeatView (Session& se, Host& h) : s (se), rack (se), playlist (se, h)
{
    docked.session = &s;
    playlist.compact = true;
    rack.onTogglePlaylist = [this] { showPlaylist = ! showPlaylist; playlist.setVisible (showPlaylist); bar.setVisible (showPlaylist); resized(); };
    rack.playlistShown = [this] { return showPlaylist; };
    addAndMakeVisible (rack);
    addAndMakeVisible (playlist);
    addAndMakeVisible (bar);
    addChildComponent (docked);
    for (auto* b : { &rackTab, &pluginTab }) { addChildComponent (b); b->textHeight = 11.5f; }
    rackTab.isOn = [this] { return ! pluginMode; };
    pluginTab.isOn = [this] { return pluginMode; };
    rackTab.onClick = [this] { setPluginMode (false); };
    pluginTab.onClick = [this] { setPluginMode (true); };
    addChildComponent (playsBtn);
    playsBtn.textHeight = 11.0f;
    playsBtn.isOn = [this] { return s.rackPlays(); };
    playsBtn.onClick = [this] {
        const bool rack = ! s.rackPlays();
        s.setRackPlays (rack);
        docked.clear();                 /* the machine's panel opens again, now in the right view */
        if (! embedded) setPluginMode (! rack);
    };
    playsBtn.setTooltip ("Who plays the beat: the drum machine's own sequencer (its SEQ view) or D4WN's step rack");
    rackTab.setTooltip ("D4WN's step sequencer");
    pluginTab.setTooltip ("The drum machine's own panel, right here instead of a floating window");
    layout.setItemLayout (0, 160, -1.0, -0.6);
    layout.setItemLayout (1, 6, 6, 6);
    layout.setItemLayout (2, 100, -1.0, -0.4);
    s.addChangeListener (this);
}

BeatView::~BeatView() { s.removeChangeListener (this); docked.clear(); }

bool BeatView::hasDockable() const { return dynamic_cast<te::ExternalPlugin*> (s.beatInstrument()) != nullptr; }

void BeatView::setPluginMode (bool on)
{
    /* in the DRUMS tab the drum machine's panel opens in the lower zone's PLUGIN tab, like every plugin */
    if (on && embedded) { if (auto* p = s.beatInstrument()) openPluginWindow (*p); on = false; }
    pluginMode = on && hasDockable();
    if (pluginMode) docked.show (s.beatInstrument()); else docked.clear();
    docked.setVisible (pluginMode);
    rack.setVisible (! pluginMode);
    rackTab.repaint(); pluginTab.repaint();
    resized();
}

void BeatView::changeListenerCallback (ChangeBroadcaster*)
{
    const bool dockable = hasDockable();
    const bool wasVisible = pluginTab.isVisible();
    if (embedded)
    {
        /* one tab bar only: no RACK / PLUGIN tabs of its own; who plays the beat stays a button */
        rackTab.setVisible (false);
        pluginTab.setVisible (false);
        auto* inst = s.beatInstrument();
        playsBtn.setVisible (dockable && s.linked());
        if (dockable) playsBtn.text = s.rackPlays() ? String ("PLAYS: D4WN RACK") : "PLAYS: " + inst->getName().toUpperCase();
        resized();
        return;
    }
    rackTab.setVisible (dockable);
    pluginTab.setVisible (dockable);
    if (dockable)
    {
        auto* inst = s.beatInstrument();
        pluginTab.text = inst->getName().toUpperCase();
        playsBtn.setVisible (s.linked());
        playsBtn.text = s.rackPlays() ? String ("PLAYS: D4WN RACK") : "PLAYS: " + inst->getName().toUpperCase();
        /* our own drum machines open in their own panel by default: the workflow the user already knows */
        if (! wasVisible && Session::isSwtdPlugin (*inst)) setPluginMode (true);
        else if (pluginMode && docked.shown() != inst) setPluginMode (true);
    }
    else if (pluginMode) setPluginMode (false);
    if (! dockable) playsBtn.setVisible (false);
    resized();
}

void BeatView::paint (Graphics& g) { g.fillAll (theme::BG); }

void BeatView::resized()
{
    auto r = getLocalBounds();
    if (embedded && playsBtn.isVisible()) playsBtn.setBounds (r.removeFromTop (30).reduced (10, 3).removeFromRight (230));
    if (rackTab.isVisible())
    {
        auto tabs = r.removeFromTop (34).reduced (10, 4);
        rackTab.setBounds (tabs.removeFromLeft (110));
        tabs.removeFromLeft (2);
        pluginTab.setBounds (tabs.removeFromLeft (150));
        playsBtn.setBounds (tabs.removeFromRight (230));
    }
    Component* top = pluginMode ? (Component*) &docked : (Component*) &rack;
    if (! showPlaylist) { top->setBounds (r); return; }
    Component* comps[] = { top, &bar, &playlist };
    layout.layOutComponents (comps, 3, r.getX(), r.getY(), r.getWidth(), r.getHeight(), true, true);
}

KitView* findKitView (Component& c)
{
    if (auto* k = dynamic_cast<KitView*> (&c)) return k;
    for (auto* x : c.getChildren()) if (auto* k = findKitView (*x)) return k;
    return nullptr;
}
String kitMasterTest (Session& s) { KitView v (s); v.setSize (1600, 640); return v.testMaster(); }
bool kitTest (Component& c, const String& what, int a, float v) { if (auto* k = findKitView (c)) { if (what == "right") k->testStep (a, true); else if (what == "left") k->testStep (a, false); else if (what == "free") k->testFree (a); else if (what == "machine") k->testMachine (a); else k->testTurn (a, v); return true; } return false; }
float kitTestValue (Component& c, int which) { auto* k = findKitView (c); return k != nullptr ? k->testValue (which) : -1.0f; }

/* the self-test presses STIMMBRUCH's buttons by their names */
bool voiceClick (Component& c, const String& label)
{
    if (auto* k = dynamic_cast<VoiceView*> (&c)) return k->testClick (label);
    for (auto* x : c.getChildren()) if (voiceClick (*x, label)) return true;
    return false;
}

/* the self-test on that panel: "outside" (a word that does not fit), "look" (as if something played), or a button by its word */
bool externalTest (Component& panel, const String& what, String* answer)
{
    auto* x = dynamic_cast<ExternalView*> (&panel);
    if (x == nullptr) return false;
    if (what == "outside") { if (answer != nullptr) *answer = x->outside(); return true; }
    if (what == "plugin page") { x->showPage (true); return x->forPlugin(); }
    if (what.startsWith ("has ")) return x->has (what.substring (4));
    if (what == "look") { x->testLook ({ 48, 55, 60, 63 }, 0.8f); return true; }
    return x->testClick (what);
}

/* the self-test finds the open panel of an external synth */
Component* externalPanel (Component& c)
{
    if (dynamic_cast<ExternalView*> (&c) != nullptr) return &c;
    for (auto* x : c.getChildren()) if (auto* e = externalPanel (*x)) return e;
    return nullptr;
}

/* for the self-test: a button of the open NOTE FX by its word, or "step" */
bool noteFxTest (Component& c, const String& what, int a, int b)
{
    if (auto* n = dynamic_cast<NoteFxView*> (&c)) { if (what == "step") { n->testStep (a, b); return true; } return n->testClick (what); }
    if (auto* n = dynamic_cast<BodyFxView*> (&c)) { if (what == "fits") return n->outside().isEmpty(); return n->testClick (what); }
    for (auto* k : c.getChildren()) if (noteFxTest (*k, what, a, b)) return true;
    return false;
}
