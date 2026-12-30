#include "Hologram.h"
/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
#include "Views.h"

TopBar::TopBar (Session& se) : s (se)
{
    for (auto* b : { &play, &stop, &rec, &pre, &loop, &rewind, &capBtn, &click, &autoW, &keysBtn, &beat, &live, &track, &mix, &rig, &bug, &chordsBtn, &mode, &fileMenu, &setupMenu, &paneL, &paneB, &paneR, &recMore })
        addAndMakeVisible (b);
    addChildComponent (solo);

    play.icon = CapButton::play; play.text = {};
    stop.icon = CapButton::stop; stop.text = {};
    rec.icon = CapButton::rec; rec.text = {};
    loop.icon = CapButton::loop; loop.text = {};
    loop.setTooltip ("LOOP on / off (O, or / on the number block): the bar in the ruler plays round and round. Ctrl + drag in the ruler draws a new one");
    rewind.icon = CapButton::rewind;
    rewind.light = theme::WARN;
    rewind.onClick = [this] { toast = s.catchLastMinutes(); toastUntil = Time::getMillisecondCounter() + 4000; };
    rewind.setTooltip ("R3W1ND: D4WN keeps the last 2 minutes of every input. Played something good without REC? Click to catch it as clips.");
    /* MIDI CAPTURE next to R3W1ND: R3W1ND catches the armed inputs as they were, CAPTURE the last phrase you played */
    capBtn.textHeight = 9.0f;
    capBtn.light = theme::WARN;
    capBtn.onClick = [this] { capture(); };
    /* AUTO Q: what you record lands on the grid by itself (Cubase's Auto Q). Right-click: which grid */
    addAndMakeVisible (autoQ);
    autoQ.textHeight = 9.0f;
    autoQ.onClick = [this] {
        s.setAutoQuantize (! s.autoQuantize());
        s.say (s.autoQuantize() ? "AUTO Q: every recording lands on " + Session::gridName (s.autoQuantizeGrid()) + " by itself" : "AUTO Q off: recordings stay as played");
        repaint();
    };
    autoQ.isOn = [this] { return s.autoQuantize(); };
    autoQ.onRightClick = [this] {
        PopupMenu m;
        m.addSectionHeader ("AUTO Q: QUANTIZE TO");
        m.addItem ("The editor's grid (" + Session::gridName (s.gridBeats()) + ")", true, s.autoQuantizeGridSetting() <= 0, [this] { s.setAutoQuantizeGrid (0); });
        for (double g : { 1.0, 0.5, 0.25, 0.125 })
            m.addItem (Session::gridName (g), true, std::abs (s.autoQuantizeGridSetting() - g) < 1e-6, [this, g] { s.setAutoQuantizeGrid (g); });
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (autoQ));
    };
    autoQ.setTooltip ("AUTO Q: recorded notes land on the grid by itself. Right-click: which grid (the editor's grid, 1/4 ... 1/32)");
    capBtn.setTooltip ("CAPTURE (Ctrl+Shift+R): played something good without REC? D4WN heard every note - this puts the last thing you played on the selected instrument track as a MIDI clip");
    /* the metronome: click on/off; right-click for the count-in and when it plays */
    click.textHeight = 10.0f;
    click.isOn = [this] { return s.edit->clickTrackEnabled.get(); };
    click.onClick = [this] { s.edit->clickTrackEnabled = ! s.edit->clickTrackEnabled.get(); };
    click.onRightClick = [this] {
        auto& e = *s.edit;
        PopupMenu m, ci;
        using C = te::Edit::CountIn;
        const std::pair<C, const char*> modes[] = { { C::none, "No count-in" }, { C::oneBeat, "1 beat" }, { C::twoBeat, "2 beats" }, { C::oneBar, "1 bar" }, { C::twoBar, "2 bars" } };
        for (auto& [c, n] : modes) ci.addItem (n, true, e.getCountInMode() == c, [this, c = c] { s.edit->setCountInMode (c); });
        m.addSubMenu ("Count-in before recording", ci);
        m.addItem ("Only while recording", true, e.clickTrackRecordingOnly.get(), [this] { s.edit->clickTrackRecordingOnly = ! s.edit->clickTrackRecordingOnly.get(); });
        m.addItem ("Accent on the 1", true, e.clickTrackEmphasiseBars.get(), [this] { s.edit->clickTrackEmphasiseBars = ! s.edit->clickTrackEmphasiseBars.get(); });
        PopupMenu vol;
        for (int v : { 25, 50, 75, 100 }) vol.addItem (String (v) + " %", true, std::abs (e.clickTrackGain.get() - v / 100.0f) < 0.05f, [this, v] { s.edit->clickTrackGain = v / 100.0f; });
        m.addSubMenu ("Volume", vol);
        PopupMenu snd;
        for (int i = 0; i < Session::clickSounds().size(); ++i)
            snd.addItem (Session::clickSounds()[i], true, s.clickSound() == i, [this, i] { s.setClickSound (i); if (! s.edit->clickTrackEnabled.get()) { s.edit->clickTrackEnabled = true; repaint(); } });
        m.addSubMenu ("Sound", snd);
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (click));
    };
    click.setTooltip ("CLICK: the metronome (C). Right-click: its sound, count-in, only while recording, volume");
    /* the same menu on both, each with its own answer: PLAY can pause while STOP goes back */
    auto stopMenu = [this] (CapButton& at) {
        PopupMenu m;
        const char* what[] = { "Back to the start (or the loop's)", "Back to where PLAY began", "Stay where it stopped (pause)" };
        m.addSectionHeader ("STOP");
        for (int i = 0; i < 3; ++i) m.addItem (what[i], true, s.onStopMode() == i, [this, i] { s.setOnStopMode (i); });
        m.addSectionHeader ("PLAY OR SPACE WHILE IT PLAYS");
        m.addItem ("The same as STOP", true, s.onPlayMode() < 0, [this] { s.setOnPlayMode (-1); });
        for (int i = 0; i < 3; ++i) m.addItem (what[i], true, s.onPlayMode() == i, [this, i] { s.setOnPlayMode (i); });
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (at));
    };
    stop.onRightClick = [this, stopMenu] { stopMenu (stop); };
    play.onRightClick = [this, stopMenu] { stopMenu (play); };
    /* UNDO / REDO next to the display: a take that was no good, a clip deleted by mistake */
    for (auto* b : { &undoBtn, &redoBtn }) { addAndMakeVisible (*b); b->text = {}; }
    undoBtn.icon = CapButton::undo; redoBtn.icon = CapButton::redo;
    fullBtn.onClick = [] { Arrange::fitShown(); BeatGrid::fitShown(); };
    undoBtn.onClick = [this] {
        auto& um = s.edit->getUndoManager();
        if (s.edit->getTransport().isRecording()) s.edit->getTransport().stopRecording (false);
        if (! um.canUndo()) { s.say ("Nothing to undo"); return; }
        const auto what = um.getUndoDescription();
        s.stepBack();
        for (auto* tr : s.tracks()) s.silence (tr);
        s.say ("UNDO" + (what.isNotEmpty() ? ": " + what : String()));
        s.changed();
    };
    redoBtn.onClick = [this] {
        auto& um = s.edit->getUndoManager();
        if (! um.canRedo()) { s.say ("Nothing to redo"); return; }
        s.stepBack (true);
        s.say ("REDO");
        s.changed();
    };
    undoBtn.setTooltip ("UNDO (Ctrl+Z): back one step - a take that was no good, a clip deleted by mistake");
    redoBtn.setTooltip ("REDO (Ctrl+Shift+Z): forward again");
    /* AUTO: while it is lit and the song plays, every knob you turn is written as automation */
    keysBtn.textHeight = 10.0f;
    keysBtn.isOn = [this] { return s.computerKeys; };
    keysBtn.onClick = [this] { s.setComputerKeys (! s.computerKeys); };
    keysBtn.setTooltip ("KEYS (M): play with the computer keyboard - A W S E D F T G Y H U J K O L P are the notes, Z / X octave, C / V softer / harder. REC records it like a MIDI keyboard");
    autoW.textHeight = 10.0f;
    autoW.light = Colour (0xffff5a4a);
    autoW.isOn = [this] { return s.edit->getAutomationRecordManager().isWritingAutomation(); };
    autoW.onClick = [this] {
        auto& arm = s.edit->getAutomationRecordManager();
        arm.setWritingAutomation (! arm.isWritingAutomation());
        surface::Shared::get().autoWrite = arm.isWritingAutomation();   /* the controller's knobs now go through D4WN */
        s.syncAutomationMode();
        s.say (arm.isWritingAutomation() ? "AUTO on: play and turn a knob - it is written as automation (the lane opens under its track). Controller knobs: only the ones you taught with LEARN (L) are written"
                                         : "AUTO off: the automation plays back, knobs don't write");
    };
    autoW.onRightClick = [this] {
        PopupMenu m;
        const int n = s.overriddenCount();
        m.addItem (n > 0 ? "Automation back on (" + String (n) + (n == 1 ? " knob was turned by hand)" : " knobs were turned by hand)")
                         : String ("Automation back on (all knobs follow their automation)"), n > 0, false, [this] { s.reenableAutomation(); });
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (autoW));
    };
    autoW.setTooltip ("AUTO: write automation - play, turn any knob, it is recorded. Stop: the lane shows under the track, edit it with the pencil");
    addAndMakeVisible (duckBtn);
    duckBtn.isOn = [this] { return s.duck != nullptr && s.duck->isOn(); };
    duckBtn.onClick = [this] { s.setVoiceDuck (! duckBtn.isOn()); };
    duckBtn.onRightClick = [this] { duckMenu().showMenuAsync (PopupMenu::Options().withTargetComponent (duckBtn)); };
    duckBtn.setTooltip ("VOICE DUCK: the music steps back while you talk. Orange: it hears you. Click: on / off, it stays here with what you have set. Right-click: which microphone, how far down");
    play.isOn = [this] { return s.edit->getTransport().isPlaying(); };
    play.onClick = [this] { s.togglePlay(); };
    stop.onClick = [this] { s.stop(); };
    rec.light = theme::REC;
    rec.isOn = [this] { return s.edit->getTransport().isRecording(); };
    rec.onClick = [this] { s.toggleRecord(); };
    /* everything about recording in one place: the arrow beside REC (or a right-click on it). What is switched on there stands as
       a lit button beside the display for as long as it is on, one click there switches it off */
    recMore.textHeight = 11.0f;
    recMore.light = theme::REC;
    recMore.glyph = [] (Graphics& g, Rectangle<float> b) { const auto c = b.getCentre().translated (2.0f, 0); Path t; t.addTriangle (c.x - 4.0f, c.y - 2.5f, c.x + 4.0f, c.y - 2.5f, c.x, c.y + 3.0f); g.fillPath (t); };
    recMore.isOn = [this] { return chipMask() != 0; };
    recMore.setTooltip ("RECORDING: count-in, AUTO Q, automation, how a take lands, and what you played without REC");
    recMore.onClick = rec.onRightClick = [this] {
        PopupMenu m, grid, take, len;
        using C = te::Edit::CountIn;
        const std::pair<C, const char*> pres[] = { { C::none, "Off" }, { C::oneBeat, "1 beat" }, { C::twoBeat, "2 beats" }, { C::oneBar, "1 bar" }, { C::twoBar, "2 bars" } };
        for (auto& [c, n] : pres) len.addItem (n, true, s.edit->getCountInMode() == c, [this, c = c] { s.edit->setCountInMode (c); if (c != C::none) s.edit->state.setProperty ("d4wnPreLen", (int) c, nullptr); });
        m.addSectionHeader ("RECORDING");
        m.addSubMenu ("PRE: count-in before it starts", len, true, nullptr, pre.isOn());
        m.addItem ("AUTO Q: recorded notes land on the grid", true, s.autoQuantize(), [this] { autoQ.onClick(); });
        grid.addItem ("The editor's grid (" + Session::gridName (s.gridBeats()) + ")", true, s.autoQuantizeGridSetting() <= 0, [this] { s.setAutoQuantizeGrid (0); });
        for (double g : { 1.0, 0.5, 0.25, 0.125 }) grid.addItem (Session::gridName (g), true, std::abs (s.autoQuantizeGridSetting() - g) < 1e-6, [this, g] { s.setAutoQuantizeGrid (g); });
        m.addSubMenu ("AUTO Q: which grid", grid);
        const int cur = s.recMode();
        take.addItem ("MERGE - play over what is there (LOOP: every round heard at once)", true, cur == Session::recMerge, [this] { s.setRecMode (Session::recMerge); });
        take.addItem ("REPLACE - overwrite what is there (LOOP: the last round stays)", true, cur == Session::recReplace, [this] { s.setRecMode (Session::recReplace); });
        take.addItem ("STACKED - every take in its own lane, the newest plays (LOOP: one take per round)", true, cur == Session::recStacked, [this] { s.setRecMode (Session::recStacked); });
        take.addItem ("ONE TAKE - with LOOP: record one round, then it stops recording and just plays it", true, cur == Session::recOnce, [this] { s.setRecMode (Session::recOnce); });
        m.addSubMenu ("How a MIDI take lands: " + Session::recModeName (cur), take);
        m.addItem ("KEYS: play with the computer keyboard  (M)", true, s.computerKeys, [this] { keysBtn.onClick(); });
        m.addSectionHeader ("KNOBS");
        m.addItem ("AUTO: write what you turn as automation", true, autoW.isOn(), [this] { autoW.onClick(); });
        const int n = s.overriddenCount();
        m.addItem (n > 0 ? "Automation back on (" + String (n) + (n == 1 ? " knob was turned by hand)" : " knobs were turned by hand)") : String ("Automation back on"), n > 0, false, [this] { s.reenableAutomation(); });
        m.addSectionHeader ("TALKING OVER YOUR SONG (A VIDEO, A STREAM)");
        m.addSubMenu ("VOICE DUCK: the music steps back while you talk", duckMenu(), true, nullptr, duckBtn.isOn());
        m.addSectionHeader ("PLAYED WITHOUT REC?");
        m.addItem ("CAPTURE: the last notes you played become a clip  (Ctrl+Shift+R)", [this] { capture(); });
        m.addItem ("R3W1ND: the last 2 minutes of every input become clips", [this] { rewind.onClick(); });
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (rec));
    };
    /* PRE: the count-in before recording, one click; right-click: how long (it remembers) */
    pre.textHeight = 11.0f;
    pre.isOn = [this] { return s.edit->getCountInMode() != te::Edit::CountIn::none; };
    pre.onClick = [this] {
        using C = te::Edit::CountIn;
        auto& e = *s.edit;
        if (e.getCountInMode() != C::none) { e.state.setProperty ("d4wnPreLen", (int) e.getCountInMode(), nullptr); e.setCountInMode (C::none); }
        else e.setCountInMode ((C) (int) e.state.getProperty ("d4wnPreLen", (int) C::oneBar));
    };
    pre.onRightClick = [this] {
        using C = te::Edit::CountIn;
        PopupMenu m;
        const std::pair<C, const char*> modes[] = { { C::none, "Off" }, { C::oneBeat, "1 beat" }, { C::twoBeat, "2 beats" }, { C::oneBar, "1 bar" }, { C::twoBar, "2 bars" } };
        for (auto& [c, n] : modes) m.addItem (n, true, s.edit->getCountInMode() == c, [this, c = c] {
            s.edit->setCountInMode (c);
            if (c != C::none) s.edit->state.setProperty ("d4wnPreLen", (int) c, nullptr);
            pre.repaint(); });
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (pre));
    };
    pre.setTooltip ("PRE: count-in before recording (click: on / off, right-click: 1 beat to 2 bars)");
    loop.isOn = [this] { return s.edit->getTransport().looping.get(); };
    loop.onClick = [this] { s.toggleLoop(); };

    beat.isOn  = [this] { return lit ? lit (0) : view == 0; };  beat.onClick  = [this] { if (onView) onView (0); };
    track.isOn = [this] { return lit ? lit (1) : view == 1; };  track.onClick = [this] { if (onView) onView (1); };
    mix.isOn   = [this] { return lit ? lit (2) : view == 2; };  mix.onClick   = [this] { if (onView) onView (2); };
    live.isOn  = [this] { return view == 4; };  live.onClick  = [this] { if (onView) onView (4); };
    live.setTooltip ("LIVE: launch clips and scenes, Ableton style (F5)");
    rig.isOn   = [this] { return view == 3; };  rig.onClick   = [this] { if (onView) onView (3); };
    rig.setTooltip ("RIG: your hardware synths and drum machines, DAWless (F4)");
    chordsBtn.isOn = [this] { return chordsShown && chordsShown(); };
    chordsBtn.onClick = [this] { if (onChords) onChords(); repaint(); };
    chordsBtn.setTooltip ("CHORD MODE: one finger plays a chord, the melody always fits (F6)");
    chordsBtn.setVisible (false);   /* CHORDS lives in the lower-zone tabs now */
    bug.icon = CapButton::bug;
    bug.light = theme::REC;
    bug.onClick = [this] { if (onBug) onBug(); };
    bug.setTooltip ("Report a bug or an idea: goes straight to the SWTD Discord, no login");
    mode.isOn = [this] { return s.pro(); };
    mode.onClick = [this] { if (onMode) onMode(); };
    mode.setTooltip ("PRO: lit = everything is there. Off = BEGINNER, only what a first song needs");
    mode.light = Colour (theme::calm() ? 0xffb58ab0 : 0xffff4fc3);      /* the 4 of the logo: no room and no menu, so not their colour */
    fileMenu.onClick = [this] {
        PopupMenu m;
        m.addItem ("New song", [this] { if (onNew) onNew(); });
        m.addItem ("Open ...", [this] { if (onOpen) onOpen(); });
        m.addItem ("Save  (Ctrl+S)", [this] { if (onSave) onSave(); });
        m.addItem ("Save as ...  (Ctrl+Shift+S)", [this] { if (onSaveAs) onSaveAs(); });
        m.addItem ("Save as template ... (the start of your next songs)", [this] { if (onTemplate) onTemplate(); });
        {
            /* TIME MACHINE: every save keeps the version before (the last 10) */
            PopupMenu tm;
            for (auto& v : s.songVersions())
                tm.addItem (v.getFileNameWithoutExtension().getLastCharacters (19).replaceSection (13, 1, ":").replaceSection (16, 1, ":").replaceSection (10, 1, "  "),
                            [this, v] { if (onRestore) onRestore (v); });
            m.addSubMenu ("Time machine (earlier versions)", tm, tm.getNumItems() > 0);
        }
        m.addSeparator();
        m.addItem ("Open a plugin file ... (only that file is scanned)", [this] { if (onOpenPlugin) onOpenPlugin(); });
        m.addSeparator();
        {
            PopupMenu pk;
            pk.addItem ("With my presets of its SWTD plugins ...", [this] { if (onPack) onPack (true); });
            pk.addItem ("Without them ...", [this] { if (onPack) onPack (false); });
            m.addSubMenu ("Pack song for another computer (audio, samples, sounds)", pk);
        }
        m.addItem ("Export song (WAV, mastered) ...  (Ctrl+E)", [this] { if (onExport) onExport (false); });
        m.addItem ("Export stems (one WAV per track) ...", [this] { if (onExport) onExport (true); });
        m.addSeparator();
        m.addItem (s.pro() ? "BEGINNER: only what a first song needs" : "PRO: show everything", [this] { if (onMode) onMode(); });
        if (s.exporting()) m.addItem ("Stop the export", [this] { s.cancelExport(); });
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (fileMenu));
    };
    setupMenu.onClick = [this] { if (onSetup) onSetup(); };

    {
        int i = 0;
        for (auto* b : { &paneL, &paneB, &paneR })
        {
            b->icon = (CapButton::Icon) (CapButton::paneLeft + i);
            b->isOn = [this, i] { return zoneShown && zoneShown (i); };
            b->onClick = [this, i] { if (onZone) onZone (i); zonesChanged(); };
            b->setRepaintsOnMouseActivity (true); ++i;
        }
        paneL.setTooltip ("LEFT: the INSPECTOR, open or closed (F7)");
        paneB.setTooltip ("BOTTOM: the panel under the song (MIX, NOTES, SOUND ...), open or closed. It comes back with the tab you had");
        paneR.setTooltip ("RIGHT: the INSTRUMENTS or the CONTROL ROOM, open or closed. It comes back with the one you had");
    }
    play.setTooltip ("Play / pause (Space)");
    stop.setTooltip ("Stop; press again to go back to the start");
    rec.setTooltip ("Record onto the armed tracks (R). The arrow beside it: count-in, AUTO Q, how a take lands - with LOOP on it records round after round between the loop markers");
    beat.setTooltip ("BEAT: channel rack and playlist (F2)");
    track.setTooltip ("TRACK: arrangement and key editor (F1)");
    mix.setTooltip ("MIX: the mixer (F3)");
    setupMenu.setTooltip ("SETUP: sound card, recording, plugins, controllers, songs folder, look, hologram");
    startTimerHz (30);
}

PopupMenu TopBar::duckMenu()
{
    PopupMenu m, mic, far, ear;
    const bool on = duckBtn.isOn();
    m.addItem (on ? "On (click: off)" : "Switch it on", true, on, [this] { duckBtn.onClick(); });
    const auto mics = s.duck->mics();      /* (closed inputs are not opened by looking at a menu) */
    for (auto& n : mics) mic.addItem (n, true, s.duck->mic() == n, [this, n] { s.duck->setMic (n); if (! duckBtn.isOn()) duckBtn.onClick(); });
    m.addSubMenu (mics.isEmpty() ? String ("Microphone: switch it on first") : "Microphone: " + s.duck->mic(), mic, ! mics.isEmpty());
    const std::pair<int, const char*> steps[] = { { 6, "a little" }, { 10, "still well there" }, { 16, "in the background" }, { 24, "nearly gone" } };
    for (auto& [db, what] : steps) far.addItem (String (db) + " dB, " + what, true, VoiceDuck::depth() == db, [this, db = db] { s.duck->setDepth (db); });
    m.addSubMenu ("How far down: " + String (VoiceDuck::depth()) + " dB", far);
    const std::pair<int, const char*> ears[] = { { 0, "Normal (headphones)" }, { 8, "Less (speakers on, a loud room)" }, { 16, "Only when I am loud" } };
    for (auto& [db, what] : ears) ear.addItem (what, true, VoiceDuck::extra() == db, [this, db = db] { s.duck->setExtra (db); });
    m.addSubMenu ("How easily it hears you", ear);
    if (VoiceDuck::isKept())
    {
        m.addSeparator();
        m.addItem ("Take DUCK out of the top bar (it stays in REC's menu)", [this] { if (duckBtn.isOn()) duckBtn.onClick(); VoiceDuck::keep (false); });
    }
    return m;
}

/* what is switched on although its button is in REC's menu */
int TopBar::chipMask() const
{
    int m = 0, k = 0;
    for (auto* b : { &duckBtn, &pre, &autoQ, &autoW, &keysBtn }) m |= (b->lit() ? 1 : 0) << k++;
    return m;
}

/* left to right: the transport, UNDO, where we are (display) and what is switched on; the rooms; PRO, FILE and SETUP. Nothing here moves
   when something is switched on: its button comes up in a place that is kept free */
void TopBar::resized()
{
    auto r = getLocalBounds().reduced (10, 9);
    compactLogo = getWidth() < 1700;
    r.removeFromLeft (compactLogo ? 52 : 160);
    r.removeFromLeft (8);
    const int w = getWidth(), tw = w < 1250 ? 36 : w < 1700 ? 40 : 48;
    const bool pro = s.pro();
    for (auto* b : { &rewind, &capBtn, &fullBtn, &chordsBtn, &bug, &rig }) b->setVisible (false);      /* (their work is in the menus, on keys, in the help line) */
    for (auto* b : { &play, &stop, &rec }) { b->setBounds (r.removeFromLeft (tw)); if (b != &rec) r.removeFromLeft (2); }
    recMore.setVisible (pro);
    if (! pro) r.removeFromLeft (2);
    if (pro) { recMore.setBounds (r.removeFromLeft (20)); r.removeFromLeft (2); }
    loop.setBounds (r.removeFromLeft (tw)); r.removeFromLeft (2);
    click.textHeight = tw < 40 ? 10.0f : 11.5f;
    click.setBounds (r.removeFromLeft (tw + 14)); r.removeFromLeft (8);
    const bool undoFits = w >= 1180;      /* smaller still: Ctrl+Z / Ctrl+Y do it, the rooms matter more */
    for (auto* b : { &undoBtn, &redoBtn }) { b->setVisible (undoFits); if (undoFits) { b->setBounds (r.removeFromLeft (tw)); r.removeFromLeft (2); } }
    r.removeFromLeft (8);
    display = r.removeFromLeft (w < 1700 ? 180 : w < 1800 ? 230 : 250).toFloat();
    posArea = display.withWidth (display.getWidth() * 0.6f);
    bpmArea = display.withTrimmedLeft (display.getWidth() * 0.6f);
    solo.setBounds (posArea.reduced (8, 2).removeFromBottom (12).toNearestInt());
    sigArea = posArea.reduced (6, 0).removeFromBottom (18).removeFromLeft (38);
    r.removeFromLeft (10);

    for (auto* b : { &setupMenu, &fileMenu }) { b->setBounds (r.removeFromRight (w < 1250 ? 66 : w < 1700 ? 70 : 84)); r.removeFromRight (4); }
    mode.setVisible (true);
    mode.setBounds (r.removeFromRight (w < 1250 ? 46 : 60));
    r.removeFromRight (w < 1250 ? 6 : 18);

    /* TRACK, BEAT, LIVE - then a line - MIX */
    Array<CapButton*> tabs;
    for (auto* b : { &track, &beat, &live }) if (b->isVisible()) tabs.add (b);
    const int gap = 22, n = tabs.size() + 1, vw = w < 1250 ? 68 : w < 1700 ? 80 : 110;
    auto group = r.removeFromRight (n * vw + (n - 1) * 2 + gap);
    for (auto* b : tabs) { b->setBounds (group.removeFromLeft (vw)); group.removeFromLeft (2); }
    sepX = group.getX() + gap / 2 - 1; group.removeFromLeft (gap); mix.setBounds (group.removeFromLeft (vw));

    /* what is open around the song: left, bottom, right - on the way to the rooms, as three parts of one window */
    r.removeFromRight (w < 1250 ? 6 : w < 1700 ? 10 : 18);
    const int pw = w < 1250 ? 26 : w < 1700 ? 34 : 38;
    for (auto* b : { &paneR, &paneB, &paneL }) { b->setBounds (r.removeFromRight (pw)); if (b != &paneL) r.removeFromRight (1); }

    /* what is on: lit, in the room that is left. Too narrow for its name: REC's arrow is lit instead. DUCK first: it stays when it is off, always in the same place */
    r.removeFromRight (8);
    chipsShown = chipsHere();
    int k = 0;
    for (auto* b : { &duckBtn, &pre, &autoQ, &autoW, &keysBtn })
    {
        const bool on = (chipsShown >> k++) & 1, fits = r.getWidth() >= 52;
        b->setVisible (on && fits);
        b->textHeight = 10.5f;
        if (on && fits) { b->setBounds (r.removeFromLeft (52)); r.removeFromLeft (3); }
    }
}

void TopBar::itemDragMove (const SourceDetails& d)
{
    const int to = live.getBounds().expanded (3).contains (d.localPosition) ? 4 : track.getBounds().expanded (3).contains (d.localPosition) ? 1 : -1;
    if (to >= 0 && to != view && onView) onView (to);
}

void TopBar::paint (Graphics& g)
{
    theme::coat (g, getLocalBounds(), getTopLevelComponent()->getLocalBounds(), 7);
    theme::dawnLine (g, getLocalBounds().removeFromBottom (2).toFloat());
    if (sepX >= 0) { g.setColour (theme::GLOW.withAlpha (0.45f)); g.fillRect ((float) sepX, 16.0f, 2.0f, (float) getHeight() - 32.0f); }

    /* the name plate: the mark and the wordmark, white, nothing else */
    auto plate = getLocalBounds().reduced (14, 12).removeFromLeft (165).toFloat();
    theme::sun (g, plate.removeFromLeft (46));
    plate.removeFromLeft (10);
    g.setColour (theme::TEXT);
    auto f = theme::mono (31.0f);
    f.setExtraKerningFactor (0.16f);
    if (! compactLogo) { g.setFont (f); g.drawText ("D4WN", plate, Justification::centredLeft); }

    /* the display behind glass: position and tempo */
    theme::well (g, display.expanded (3));
    g.setColour (theme::dark (0xff050708));
    g.fillRoundedRectangle (display, 3);
    const double beats = s.beatsNow();
    const auto in = bars::at (*s.edit, beats);
    const double inBar = jmax (0.0, beats - in.start) * in.sig.den / 4.0;      /* counted as the signature says: eighths in 7/8 */
    const int bar = in.index + 1, bt = (int) std::floor (inBar + 1.0e-9) + 1, tick = (int) std::floor (std::fmod (inBar, 1.0) * 100);
    if (s.countingIn())   /* the count-in: the beats left, big, in red */
    {
        g.setColour (theme::REC);
        g.setFont (theme::font (26.0f));
        g.drawText ("COUNT  " + String (s.countInBeatsLeft()), posArea.reduced (12, 4), Justification::centredLeft);
    }
    else if (s.uiSetting ("posTime", 0) != 0)
        theme::glowText (g, clockText (s.edit->getTransport().getPosition().inSeconds()), posArea.reduced (12, 4), Justification::centredLeft, 26.0f);
    else
        theme::glowText (g, String (bar).paddedLeft ('0', 3) + "." + String (bt) + "." + String (tick).paddedLeft ('0', 2),
                         posArea.reduced (12, 4), Justification::centredLeft, 26.0f);
    theme::glowText (g, String (s.bpm(), 1), bpmArea.reduced (10, 4).withTrimmedBottom (10), Justification::centredRight, 24.0f);
    g.setColour (theme::GLOW.withAlpha (0.55f));
    g.setFont (theme::font (10.0f));
    if (s.clockLeads()) g.setColour (theme::GLOW);
    g.drawText (s.clockLeads() ? "SYNC" : "BPM", bpmArea.reduced (10, 3).removeFromBottom (12), Justification::centredRight);
    /* how hard the computer works (audio thread): turns orange from 70 %, red from 90 % */
    {
        const float cpu = (float) s.engine.getDeviceManager().getCpuUsage();
        g.setColour (cpu > 0.9f ? theme::REC : cpu > 0.7f ? theme::WARN : theme::GLOW.withAlpha (0.55f));
        g.drawText ("CPU " + String (roundToInt (cpu * 100)) + "%", bpmArea.reduced (10, 3).removeFromBottom (12), Justification::centredLeft);
    }
    if (! solo.isVisible())
    {
        /* the time signature: a click changes it */
        const bool hot = sigArea.contains (getMouseXYRelative().toFloat());
        g.setColour (hot ? theme::TEXT : theme::GLOW); g.setFont (theme::font (11.5f));
        g.drawText (in.sig.text(), sigArea.withTrimmedLeft (6).withTrimmedBottom (2), Justification::bottomLeft);
        g.setColour (theme::GLOW.withAlpha (0.55f)); g.setFont (theme::font (10.0f));
        g.drawText (s.uiSetting ("posTime", 0) != 0 ? "SONG " + clockText (s.songSeconds(), false) : String (posArea.getWidth() > 130 ? "BAR . BEAT . TICK" : "BAR . BEAT"),
                    posArea.withLeft (sigArea.getRight()).reduced (0, 3).removeFromBottom (12), Justification::centredLeft);
    }
    if (toastUntil != 0)
    {
        g.setColour (Colour (0xf0050708));
        g.fillRect (display.reduced (2));
        theme::print (g, toast, display.reduced (12, 4), Justification::centredLeft, 12.5f, theme::WARN, 2);
    }
    theme::glass (g, display);
}

void applyUiSize (Component* window, int percent)
{
    auto* w = dynamic_cast<ResizableWindow*> (window);
    const bool full = w != nullptr && w->isFullScreen();
    if (full) w->setFullScreen (false);
    Desktop::getInstance().setGlobalScaleFactor ((float) percent / 100.0f);
    if (w == nullptr) return;
    if (auto* d = Desktop::getInstance().getDisplays().getDisplayForRect (w->getScreenBounds()))
    {
        /* never bigger than the screen, title bar and all */
        const auto border = w->getPeer() != nullptr ? w->getPeer()->getFrameSize() : BorderSize<int>();
        auto room = border.subtractedFrom (d->userArea);
        w->setBounds (w->getBounds().withSize (jmin (w->getWidth(), room.getWidth()), jmin (w->getHeight(), room.getHeight())).constrainedWithin (room));
    }
    if (full) w->setFullScreen (true);
    w->repaint();
}

String TopBar::clockText (double seconds, bool tenths)
{
    const int64 t = (int64) std::floor (jmax (0.0, seconds) * 10.0 + 1.0e-6);
    const int64 h = t / 36000, m = t / 600 % 60, sec = t / 10 % 60;
    return (h > 0 ? String (h) + ":" + String (m).paddedLeft ('0', 2) : String (m)) + ":" + String (sec).paddedLeft ('0', 2) + (tenths ? "." + String (t % 10) : String());
}

/* the time signature, for the display (the song, or from the playhead on) and for a right-click in the ruler (from that bar) */
void timeSigMenu (PopupMenu& m, Session& s, double beat, bool fromDisplay)
{
    const auto bar = bars::at (*s.edit, beat);
    const bool mixed = s.edit->tempoSequence.getNumTimeSigs() > 1;
    auto other = [&s] (double at, bool alone, bars::Sig now)
    {
        auto* w = new AlertWindow ("Time signature", "For example 7/8, 5/4 or 15/16", MessageBoxIconType::NoIcon);
        w->addTextEditor ("sig", now.text());
        w->addButton ("OK", 1, KeyPress (KeyPress::returnKey));
        w->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));
        w->enterModalState (true, ModalCallbackFunction::create ([&s, w, at, alone] (int r) {
            if (r != 1) return;
            const auto sig = bars::Sig::parse (w->getTextEditorContents ("sig"));
            if (sig.ok()) s.setTimeSig (at, sig, alone);
            else s.say ("That time signature does not work here: the lower number is 4, 8 or 16, a bar has 1/4 to 8/4");
        }), true);
    };
    auto list = [&] (PopupMenu& to, double at, bool alone, bars::Sig now)
    {
        for (auto [n, d] : { std::pair<int, int> { 4, 4 }, { 3, 4 }, { 2, 4 }, { 5, 4 }, { 6, 4 }, { 7, 4 }, { 0, 0 }, { 6, 8 }, { 5, 8 }, { 7, 8 }, { 9, 8 }, { 11, 8 }, { 12, 8 } })
        {
            if (n == 0) { to.addSeparator(); continue; }
            const bars::Sig sig { n, d };
            to.addItem (sig.text(), true, sig == now, [&s, at, alone, sig] { s.setTimeSig (at, sig, alone); });
        }
        to.addSeparator();
        to.addItem ("Another one ...", [other, at, alone, now] { other (at, alone, now); });
    };
    const String no (bar.index + 1);
    PopupMenu from, one;
    list (one, bar.start, true, bar.sig);
    if (fromDisplay && ! mixed)
    {
        /* one signature for the song: the list itself, no way round */
        list (m, 0.0, false, bar.sig);
        m.addSeparator();
    }
    if (! (fromDisplay && ! mixed && bar.index == 0))
    {
        list (from, bar.start, false, bar.sig);
        m.addSubMenu (bar.index == 0 && ! mixed ? String ("Time signature of the song") : "Time signature from bar " + no + " on", from);
    }
    m.addSubMenu ("Only bar " + no, one);
    if (mixed)
    {
        if (const auto before = bar.index > 0 ? bars::number (*s.edit, bar.index - 1).sig : bar.sig; before != bar.sig)
            m.addItem ("No change at bar " + no + ": on in " + before.text(), [&s, at = bar.start, before] { s.setTimeSig (at, before); });
        const auto first = bars::at (*s.edit, 0).sig;
        m.addItem ("The whole song in " + first.text(), [&s, first] { s.oneTimeSig (first); });
    }
}

void TopBar::positionMenu()
{
    const bool time = s.uiSetting ("posTime", 0) != 0;
    PopupMenu m;
    auto set = [this] (int v) { return [this, v] { s.setUiSetting ("posTime", v); repaint(); }; };
    m.addItem ("BARS: bar . beat . tick", true, ! time, set (0));
    m.addItem ("TIME: minutes : seconds", true, time, set (1));
    m.addSeparator();
    PopupMenu sig;
    timeSigMenu (sig, s, jmax (0.0, s.beatsNow()), true);
    m.addSubMenu ("Time signature", sig);
    m.addItem ("Song length: " + clockText (s.songSeconds(), false), false, false, [] {});
    m.addItem ("Back to the start", [this] { s.edit->getTransport().setPosition (0s); });
    m.showMenuAsync ({});
}

/* TAP: the tempo from the last taps (T key or right-click the BPM) */
void TopBar::tap()
{
    const double now = Time::getMillisecondCounterHiRes();
    if (! taps.isEmpty() && now - taps.getLast() > 2000) taps.clear();
    taps.add (now);
    if (taps.size() > 8) taps.remove (0);
    if (taps.size() >= 2)
    {
        const double ms = (taps.getLast() - taps.getFirst()) / (taps.size() - 1);
        s.setBpm (jlimit (40.0, 300.0, std::round (600000.0 / ms) / 10.0));
    }
    repaint();
}

void TopBar::mouseDown (const MouseEvent& e)
{
    if (e.mods.isPopupMenu() && bpmArea.contains (e.position))
    {
        PopupMenu m;
        m.addItem ("Tap  (T)", [this] { tap(); });
        m.addItem ("Half time", [this] { s.setBpm (s.bpm() / 2); });
        m.addItem ("Double time", [this] { s.setBpm (s.bpm() * 2); });
        m.addItem ("Type it in ...", [this] { typeBpm(); });
        m.showMenuAsync ({});
        return;
    }
    if (sigArea.contains (e.position) && ! solo.isVisible())
    {
        PopupMenu m;
        timeSigMenu (m, s, jmax (0.0, s.beatsNow()), true);
        m.showMenuAsync (PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (sigArea.toNearestInt())));
        return;
    }
    if (e.mods.isPopupMenu() && posArea.contains (e.position)) { positionMenu(); return; }
    dragBpm = s.bpm();
    if (posArea.contains (e.position)) s.edit->getTransport().setPosition (0s);
}

void TopBar::mouseDrag (const MouseEvent& e)
{
    if (bpmArea.contains (e.mouseDownPosition))
        s.setBpm (std::round ((dragBpm - e.getDistanceFromDragStartY() * (e.mods.isShiftDown() ? 0.05 : 0.5)) * 10) / 10);
}

void TopBar::mouseDoubleClick (const MouseEvent& e)
{
    if (bpmArea.contains (e.position)) typeBpm();
}

void TopBar::typeBpm()
{
    auto* w = new AlertWindow ("Tempo", "BPM", MessageBoxIconType::NoIcon);
    w->addTextEditor ("bpm", String (s.bpm(), 1));
    w->addButton ("OK", 1, KeyPress (KeyPress::returnKey));
    w->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));
    w->enterModalState (true, ModalCallbackFunction::create ([this, w] (int r) {
        if (r == 1) s.setBpm (w->getTextEditorContents ("bpm").getDoubleValue());
    }), true);
}

/* BEGINNER: only what a first song needs */
void TopBar::applyMode()
{
    const bool pro = s.pro();
    setupMenu.setVisible (true);   /* a beginner needs the sound card first of all */
    beat.setVisible (true);   /* BEAT and MIX open TRACK's lower zone big (DRUMS, MIX tabs) */
    mix.setVisible (true);
    rig.setVisible (false);   /* RIG (DAWless) comes back later; its code stays */
    live.setVisible (pro);
    resized();
    repaint();
}

void TopBar::capture()
{
    toast = s.captureMidi();
    toastUntil = Time::getMillisecondCounter() + 5000;
    s.say (toast);
}
