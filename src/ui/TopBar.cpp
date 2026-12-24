#include "Hologram.h"
/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
#include "Views.h"

TopBar::TopBar (Session& se) : s (se)
{
    for (auto* b : { &play, &stop, &rec, &pre, &loop, &rewind, &capBtn, &click, &autoW, &keysBtn, &beat, &live, &track, &mix, &rig, &bug, &chordsBtn, &mode, &fileMenu, &setupMenu })
        addAndMakeVisible (b);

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
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (click));
    };
    click.setTooltip ("CLICK: the metronome (C). Right-click: count-in, only while recording, volume");
    /* UNDO / REDO next to the display: a take that was no good, a clip deleted by mistake */
    for (auto* b : { &undoBtn, &redoBtn, &fullBtn }) { addAndMakeVisible (*b); b->textHeight = 10.0f; }
    fullBtn.onClick = [] { Arrange::fitShown(); BeatGrid::fitShown(); };
    fullBtn.setTooltip ("FULL (Shift+F): the whole song from start to end, back to the first track");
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
    play.isOn = [this] { return s.edit->getTransport().isPlaying(); };
    play.onClick = [this] { s.togglePlay(); };
    stop.onClick = [this] { s.stop(); };
    rec.light = theme::REC;
    rec.isOn = [this] { return s.edit->getTransport().isRecording(); };
    rec.onClick = [this] { s.toggleRecord(); };
    rec.onRightClick = [this] {
        PopupMenu m;
        m.addSectionHeader ("How a MIDI take lands");
        const int cur = s.recMode();
        m.addItem ("MERGE - play over what is there (LOOP: every round heard at once)", true, cur == Session::recMerge, [this] { s.setRecMode (Session::recMerge); });
        m.addItem ("REPLACE - overwrite what is there (LOOP: the last round stays)", true, cur == Session::recReplace, [this] { s.setRecMode (Session::recReplace); });
        m.addItem ("STACKED - every take in its own lane, the newest plays (LOOP: one take per round)", true, cur == Session::recStacked, [this] { s.setRecMode (Session::recStacked); });
        m.addItem ("ONE TAKE - with LOOP: record one round, then it stops recording and just plays it", true, cur == Session::recOnce, [this] { s.setRecMode (Session::recOnce); });
        m.addSeparator();
        m.addItem ("LOOP on: REC records between the loop markers, round after round", false, false, [] {});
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
    mode.setTooltip ("PRO shows everything; off: BEGINNER, as simple as it gets");
    fileMenu.onClick = [this] {
        PopupMenu m;
        m.addItem ("New song", [this] { if (onNew) onNew(); });
        m.addItem ("Open ...", [this] { if (onOpen) onOpen(); });
        m.addItem ("Save  (Ctrl+S)", [this] { if (onSave) onSave(); });
        m.addItem ("Save as ...  (Ctrl+Shift+S)", [this] { if (onSaveAs) onSaveAs(); });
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
        if (! s.pro()) { m.addSubMenu ("Size of everything", sizeMenu()); m.addSeparator(); }   /* no SETUP there */
        {
            PopupMenu pk;
            pk.addItem ("With my presets of its SWTD plugins ...", [this] { if (onPack) onPack (true); });
            pk.addItem ("Without them ...", [this] { if (onPack) onPack (false); });
            m.addSubMenu ("Pack song for another computer (audio, samples, sounds)", pk);
        }
        m.addItem ("Export song (WAV, mastered) ...  (Ctrl+E)", [this] { if (onExport) onExport (false); });
        m.addItem ("Export stems (one WAV per track) ...", [this] { if (onExport) onExport (true); });
        if (s.exporting()) m.addItem ("Stop the export", [this] { s.cancelExport(); });
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (fileMenu));
    };
    setupMenu.onClick = [this] {
        /* in groups with a heading each, so it reads at a glance */
        PopupMenu m;
        m.addItem ("Tour with D4WN - a walk through everything", [this] { if (onTour) onTour(); });

        m.addSectionHeader ("AUDIO");
        m.addItem ("Audio and MIDI ...", [this] { if (onSettings) onSettings(); });
        m.addItem ("Safe audio settings (restart the interface, 256 samples)", [this] {
            /* after a driver got confused (crackle that stays, whatever is picked): close, reopen, a safe buffer */
            auto& dm = s.engine.getDeviceManager().deviceManager;
            auto setup = dm.getAudioDeviceSetup();
            int best = 256;
            if (auto* d = dm.getCurrentAudioDevice())
            {
                auto sizes = d->getAvailableBufferSizes();
                for (int b : sizes) if (b >= 256) { best = b; break; }
                if (! sizes.isEmpty() && sizes.getLast() < 256) best = sizes.getLast();
            }
            setup.bufferSize = best;
            dm.closeAudioDevice();
            const auto err = dm.setAudioDeviceSetup (setup, true);
            if (err.isNotEmpty()) dm.restartLastAudioDevice();
            s.say (err.isNotEmpty() ? "Audio: " + err : "Audio restarted with " + String (best) + " samples");
        });
        m.addItem ("PANIC: every note off (Shift+Esc)", [this] { s.panic(); });
        PopupMenu os;
        const char* stopNames[3] = { "Back to the start (or the loop's start)", "Back to where PLAY began", "Stay where it stopped" };
        for (int k = 0; k < 3; ++k) os.addItem (stopNames[k], true, s.onStopMode() == k, [this, k] { s.setOnStopMode (k); });
        m.addSubMenu ("When you stop", os);

        m.addSectionHeader ("PLUGINS");
        m.addItem ("Find plugins ...", [this] { if (onPlugins) onPlugins(); });
        m.addItem ("Plugins open inside D4WN", true, pluginsDocked(), [] { setPluginsDocked (! pluginsDocked()); });
        {
            /* MIDI timing: recordings are moved back by the sound card's delay (you play to a click you hear late) */
            PopupMenu tm;
            const int outMs = (int) std::round (1000.0 * s.engine.getDeviceManager().getOutputLatencySeconds());
            tm.addItem ("The sound card's delay is taken off by itself: " + String (outMs) + " ms", false, true, nullptr);
            tm.addSeparator();
            tm.addSectionHeader ("STILL TOO LATE OR EARLY? EXTRA:");
            for (int ms : { -40, -30, -20, -10, 0, 10, 20, 30, 40, 60, 80 })
                tm.addItem ((ms > 0 ? "+" : "") + String (ms) + " ms" + (ms == 0 ? "  (none)" : ms > 0 ? "  (notes landed late)" : "  (notes landed early)"),
                            true, s.midiTimingExtraMs() == ms, [this, ms] { s.setMidiTimingExtraMs (ms); s.say ("MIDI recordings are moved back " + String ((int) std::round (s.midiTimingMs())) + " ms now"); });
            m.addSubMenu ("MIDI recording timing (" + String ((int) std::round (s.midiTimingMs())) + " ms)", tm);
        }
        m.addItem ("Open an instrument when I add it", true, openNewInstrument(), [] { setOpenNewInstrument (! openNewInstrument()); });
        m.addSectionHeader ("SONGS");
        m.addItem ("Songs folder: " + Session::songsFolder().getFullPathName() + " ...", [this] {
            static std::unique_ptr<FileChooser> fc;
            fc = std::make_unique<FileChooser> ("Where should new songs go?", Session::songsFolder());
            fc->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectDirectories, [this] (const FileChooser& f) {
                if (! f.getResult().isDirectory()) return;
                Session::setSongsFolder (f.getResult());
                s.say ("New songs go to " + Session::songsFolder().getFullPathName() + " now");
            });
        });
        if (Session::songsFolderSetting().existsAsFile())
            m.addItem ("Songs folder back to Documents/D4WN", [this] { Session::setSongsFolder ({}); s.say ("New songs go to " + Session::songsFolder().getFullPathName() + " again"); });
        m.addItem ("LEARN: a plugin knob to a controller knob (L)", [this] { s.startKnobLearn(); });
        m.addItem ("Forget the learned knobs of this track", [this] { s.forgetLearnedKnobs(); });

        m.addSectionHeader ("CONTROLLERS AND MIDI");
        m.addItem (s.surfaceName.isNotEmpty() ? "Controller: " + s.surfaceName : String ("Controller: none found"), false, false, nullptr);
        m.addItem ("Look for controllers again", [this] { s.engine.getDeviceManager().rescanMidiDeviceList(); Timer::callAfterDelay (800, [this] { s.enableInputs(); s.refreshLiveInputs(); }); });
        if (s.surfaceName.isNotEmpty())
        {
            m.addItem ("Teach the knobs again", [this] { s.surfaceRelearn(); });
            PopupMenu teach;
            teach.addItem ("PLAY", [this] { s.teachTransport (1); });
            teach.addItem ("STOP", [this] { s.teachTransport (2); });
            teach.addItem ("REC", [this] { s.teachTransport (3); });
            teach.addItem ("LOOP", [this] { s.teachTransport (4); });
            m.addSubMenu ("Teach the controller's transport buttons", teach);
        }
        if (s.surfaceName.startsWith ("Launchkey")) m.addItem ("Launchkey: switch on its DAW mode again", [this] { s.launchkeyHandshake(); });
        m.addItem ("MIDI monitor (in the help line)", true, s.midiMonitor, [this] { s.midiMonitor = ! s.midiMonitor; s.say (s.midiMonitor ? "MIDI monitor on: play something" : "MIDI monitor off"); });
        PopupMenu ins;
        for (auto& d : s.engine.getDeviceManager().getMidiInDevices())
            if (d != nullptr) ins.addItem (d->getName(), false, d->isEnabled(), nullptr);
        if (ins.getNumItems() == 0) ins.addItem ("No MIDI input found", false, false, nullptr);
        m.addSubMenu ("MIDI inputs D4WN sees", ins);
        PopupMenu outs;
        for (int oi = 0; oi < s.engine.getDeviceManager().getNumMidiOutDevices(); ++oi)
            if (auto* o = s.engine.getDeviceManager().getMidiOutDevice (oi)) outs.addItem (o->getName(), false, o->isEnabled(), nullptr);
        if (outs.getNumItems() == 0) outs.addItem ("No MIDI output found", false, false, nullptr);
        m.addSubMenu ("MIDI outputs D4WN sees", outs);

        m.addSectionHeader ("LOOK");
        m.addSubMenu ("Size of everything (" + String (roundToInt (Desktop::getInstance().getGlobalScaleFactor() * 100.0f)) + " %)", sizeMenu());
        m.addItem ("GRAPHITE: lighter, neutral grey (after a restart)", true, theme::graphite(), [this] { theme::setGraphite (! theme::graphite()); s.say (String ("Look: ") + (theme::graphite() ? "GRAPHITE" : "NIGHT") + " after a restart"); });
        m.addItem ("CALM LIGHTS: softer, less blue, no flicker (after a restart)", true, theme::calmNext(), [this] { theme::setCalm (! theme::calmNext()); s.say (theme::calmNext() ? "Calm lights after a restart" : "Neon lights after a restart"); });
       #if ! JUCE_WINDOWS   /* (Windows: Direct2D, always the card) */
        m.addItem ("Draw with the graphics card (off for old drivers, after a restart)", true, gpuDrawing(),
                   [this] { setGpuDrawing (! gpuDrawing()); s.say (String ("Graphics card drawing ") + (gpuDrawing() ? "on" : "off") + " after a restart"); });
       #endif

        {
            PopupMenu lg;
            const char* names[] = { "AUTO: when the sound needs the processor", "ALWAYS (old computers, long battery)", "NEVER" };
            for (int i = 0; i < 3; ++i) lg.addItem (names[i], true, light::mode() == i, [this, i] { light::setMode (i); s.say (i == light::always ? "Light graphics: she stands still, the neon rests" : i == light::never ? "Light graphics: never" : "Light graphics: by itself"); });
            m.addSubMenu (String ("Light graphics") + (light::now() ? "  (on now)" : ""), lg);
        }

        m.addSectionHeader ("THE HOLOGRAM");
        m.addItem ("Hologram in the inspector (after a restart)", true, Hologram::enabled(), [this] { Hologram::setEnabled (! Hologram::enabled()); s.say ("Hologram " + String (Hologram::enabled() ? "off" : "on") + " after a restart"); });
        m.addItem ("D4WN talks (compliments, tips, questions)", true, Hologram::talks(), [] { Hologram::setTalks (! Hologram::talks()); });
        m.addItem ("She dances to the beat while the song plays", ! Hologram::male(), Hologram::dances(), [] { Hologram::setDances (! Hologram::dances()); });
        m.addItem ("D4WN as her", true, ! Hologram::male(), [] { Hologram::setMale (false); });
        m.addItem ("D4WN as him", true, Hologram::male(), [] { Hologram::setMale (true); });
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (setupMenu));
    };

    play.setTooltip ("Play / pause (Space)");
    stop.setTooltip ("Stop; press again to go back to the start");
    rec.setTooltip ("Record onto the armed tracks (R). Right-click: MERGE / REPLACE / STACKED - with LOOP on it records round after round between the loop markers");
    beat.setTooltip ("BEAT: channel rack and playlist (F2)");
    track.setTooltip ("TRACK: arrangement and key editor (F1)");
    mix.setTooltip ("MIX: the mixer (F3)");
    setupMenu.setTooltip ("Audio/MIDI devices and the plugin scanner (SWTD plugins are listed first everywhere)");
    startTimerHz (30);
}

/* grouped by job, left to right: who we are, the transport (one joined group), where we are (display),
   the workspaces (one segmented control, centred), and the things you need now and then on the right */
void TopBar::resized()
{
    auto r = getLocalBounds().reduced (10, 9);
    /* a laptop's width: the logo alone, a smaller display and narrower keys - so BEAT, TRACK, LIVE and MIX always fit */
    const bool tight = getWidth() < 1800;
    compactLogo = getWidth() < 1700;
    r.removeFromLeft (compactLogo ? 52 : 160);
    r.removeFromLeft (8);
    const int tw = getWidth() < 1700 ? 36 : tight ? 45 : 50;
    /* narrower still (a laptop with everything drawn bigger): what has a key and stands in Ctrl+K makes room for the rooms */
    for (auto* b : { &capBtn, &autoQ, &keysBtn }) b->setVisible (getWidth() >= 1500);
    for (auto* b : { &rewind, &autoW, &fullBtn }) b->setVisible (getWidth() >= 1200);
    for (auto* b : { &play, &stop, &rec, &pre, &loop, &rewind, &capBtn, &autoQ, &click, &autoW, &keysBtn })
    {
        if (! b->isVisible()) continue;
        b->setBounds (r.removeFromLeft (b == &capBtn || b == &autoQ ? tw + 18 : tw));
        r.removeFromLeft (2);
    }
    r.removeFromLeft (10);
    display = r.removeFromLeft (getWidth() < 1700 ? 180 : tight ? 230 : 250).toFloat();
    posArea = display.withWidth (display.getWidth() * 0.6f);
    bpmArea = display.withTrimmedLeft (display.getWidth() * 0.6f);
    r.removeFromLeft (8);
    const bool undoFits = getWidth() >= 1340;   /* smaller still: Ctrl+Z / Ctrl+Y do it, the rooms matter more */
    for (auto* b : { &undoBtn, &redoBtn }) { b->setVisible (undoFits); if (undoFits) { b->setBounds (r.removeFromLeft (tw + 8)); r.removeFromLeft (2); } }
    if (fullBtn.isVisible()) { fullBtn.setBounds (r.removeFromLeft (tw + 8)); r.removeFromLeft (12); }

    for (auto* b : { &setupMenu, &fileMenu, &mode, &chordsBtn, &bug })
    {
        if (! b->isVisible()) continue;
        b->setBounds (r.removeFromRight (b == &bug ? 44 : (b == &chordsBtn ? 84 : 66)));
        r.removeFromRight (b == &mode ? 14 : 4);
    }
    r.removeFromRight (8);

    /* TRACK, BEAT, LIVE - then a line - MIX */
    Array<CapButton*> tabs;
    for (auto* b : { &track, &beat, &live }) if (b->isVisible()) tabs.add (b);
    const int gap = mix.isVisible() ? 22 : 0;
    const int n = tabs.size() + (mix.isVisible() ? 1 : 0);
    const int vw = jmin (82, (r.getWidth() - (n - 1) * 2 - gap) / jmax (1, n));
    auto group = r.withSizeKeepingCentre (n * vw + (n - 1) * 2 + gap, r.getHeight());
    for (auto* b : tabs) { b->setBounds (group.removeFromLeft (vw)); group.removeFromLeft (2); }
    sepX = -1;
    if (mix.isVisible()) { sepX = group.getX() + gap / 2 - 1; group.removeFromLeft (gap); mix.setBounds (group.removeFromLeft (vw)); }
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
    const int bar = (int) std::floor (beats / 4) + 1, bt = (int) std::floor (std::fmod (beats, 4.0)) + 1;
    const int tick = (int) std::floor (std::fmod (beats, 1.0) * 100);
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
    g.drawText ("BPM", bpmArea.reduced (10, 3).removeFromBottom (12), Justification::centredRight);
    /* how hard the computer works (audio thread): turns orange from 70 %, red from 90 % */
    {
        const float cpu = (float) s.engine.getDeviceManager().getCpuUsage();
        g.setColour (cpu > 0.9f ? theme::REC : cpu > 0.7f ? theme::WARN : theme::GLOW.withAlpha (0.55f));
        g.drawText ("CPU " + String (roundToInt (cpu * 100)) + "%", bpmArea.reduced (10, 3).removeFromBottom (12), Justification::centredLeft);
    }
    g.drawText (s.uiSetting ("posTime", 0) != 0 ? "TIME  /  SONG " + clockText (s.songSeconds(), false) : String ("BAR . BEAT . TICK"), posArea.reduced (12, 3).removeFromBottom (12), Justification::centredLeft);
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

PopupMenu TopBar::sizeMenu()
{
    PopupMenu m;
    const auto screen = screenAt100 (this);
    const int now = roundToInt (Desktop::getInstance().getGlobalScaleFactor() * 100.0f);
    for (int p : uiSizes)
    {
        const bool fits = uiSizeFits (p, screen);
        m.addItem (String (p) + " %" + (p == 100 ? "  (as it was)" : fits ? "" : "  (too big for this screen)"), fits, p == now, [this, p] {
            uiSizeFile().getParentDirectory().createDirectory(); uiSizeFile().replaceWithText (String (p));
            /* once the menu is gone: it stands on the old size */
            Timer::callAfterDelay (60, [w = Component::SafePointer<Component> (getTopLevelComponent()), p] { if (w != nullptr) applyUiSize (w, p); });
            s.say ("Size: " + String (p) + " %"); });
    }
    return m;
}

String TopBar::clockText (double seconds, bool tenths)
{
    const int64 t = (int64) std::floor (jmax (0.0, seconds) * 10.0 + 1.0e-6);
    const int64 h = t / 36000, m = t / 600 % 60, sec = t / 10 % 60;
    return (h > 0 ? String (h) + ":" + String (m).paddedLeft ('0', 2) : String (m)) + ":" + String (sec).paddedLeft ('0', 2) + (tenths ? "." + String (t % 10) : String());
}

void TopBar::positionMenu()
{
    const bool time = s.uiSetting ("posTime", 0) != 0;
    PopupMenu m;
    auto set = [this] (int v) { return [this, v] { s.setUiSetting ("posTime", v); repaint(); }; };
    m.addItem ("BARS: bar . beat . tick", true, ! time, set (0));
    m.addItem ("TIME: minutes : seconds", true, time, set (1));
    m.addSeparator();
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
    setupMenu.setVisible (pro);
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
