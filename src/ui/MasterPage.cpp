/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* The MASTERING page in MIX: D4WN MASTER as six modules side by side (EQ, DYNAMICS, GLUE, EXCITER, WIDTH,
 * MAXIMIZER), one-click characters, a loudness target that D4WN reaches by itself while the song plays, and the
 * meters that matter (loudness, peak, gain reduction). */
#include "MasterDuel.h"
#include "Views.h"
#include "../MasterPlugin.h"

using namespace theme;

namespace
{
    struct Def { int knob; const char* label; float lo, hi, reset; const char* unit; };
    const char* moduleNames[6] = { "EQ", "DYNAMICS", "GLUE", "EXCITER", "WIDTH", "MAXIMIZER" };
    const char* moduleSubs[6] = { "weight and air", "3 bands, each its own", "bus compressor, SSL style", "sparkle on top", "wide, bass stays mono", "loud, never clips" };
    const std::vector<std::vector<Def>> moduleKnobs = {
        { { MasterPlugin::lowEnd, "LOW END", -6, 6, 0, "dB" }, { MasterPlugin::air, "AIR", -6, 6, 0, "dB" } },
        { { MasterPlugin::dynamics, "AMOUNT", 0, 1, 0.3f, "%" } },
        { { MasterPlugin::glue, "AMOUNT", 0, 1, 0.3f, "%" } },
        { { MasterPlugin::exciter, "AMOUNT", 0, 1, 0.2f, "%" } },
        { { MasterPlugin::width, "WIDTH", 0, 2, 1.0f, "%" } },
        { { MasterPlugin::drive, "DRIVE", 0, 12, 3.0f, "dB" } } };
    const char* presetNames[5] = { "CLUB", "HIP HOP", "POP", "WARM", "OPEN" };
}

Rectangle<int> MasterPage::duelArea() const
{
    auto r = getLocalBounds().reduced (16);
    r = r.withTop (jmin (r.getBottom(), checkArea().getBottom() + 12));
    return r.getHeight() >= 170 ? r : Rectangle<int>();      /* a small window has no room for it */
}
void MasterPage::demoDuel() { if (auto* mp = s.masterPlugin()) mp->setActive (true); if (auto* d = dynamic_cast<MasterDuel*> (duel.get())) d->demo(); }

MasterPage::MasterPage (Session& se) : s (se)
{
    duel = std::make_unique<MasterDuel> (s);
    addChildComponent (*duel);
    for (int m = 0; m < 6; ++m)
        for (auto& d : moduleKnobs[(size_t) m])
        {
            auto* k = knobs.add (new ArtKnob (64.0f, (uint32) (1300 + d.knob)));
            addAndMakeVisible (k);
            k->get = [this, d] { auto* mp = s.masterPlugin(); return mp != nullptr ? (mp->knob (d.knob).load() - d.lo) / (d.hi - d.lo) : 0.0f; };
            k->set = [this, d] (float v) { if (auto* mp = masterOn()) mp->set (d.knob, d.lo + v * (d.hi - d.lo)); };
            k->resetTo = (d.reset - d.lo) / (d.hi - d.lo);
            k->bipolar = d.lo < 0;
            k->text = [this, d] {
                auto* mp = s.masterPlugin();
                const float v = mp != nullptr ? mp->knob (d.knob).load() : 0.0f;
                return String (d.unit) == "%" ? String ((int) std::round (v * 100)) + " %" : (v > 0 ? "+" : "") + String (v, 1) + " dB";
            };
            knobModule.add (m);
            knobLabel.add (d.label);
            k->light = moduleColour (m);
        }
    for (int m = 0; m < 6; ++m)
    {
        auto* b = powers.add (new CapButton ("", (uint32) (1400 + m)));
        addAndMakeVisible (b);
        b->isOn = [this, m] { auto* mp = s.masterPlugin(); return mp != nullptr && mp->isActive() && mp->isOn (m); };
        b->onClick = [this, m] {
            auto* mp = s.masterPlugin();
            if (mp == nullptr) return;
            const bool was = mp->isActive() && mp->isOn (m);   /* (the whole master off: a module's button switches it on) */
            masterOn();
            mp->setOn (m, ! was);
            repaint();
        };
        b->setTooltip (String ("Switch ") + moduleNames[m] + " on or off");
        b->light = moduleColour (m);
    }
    for (int i = 0; i < 5; ++i)
    {
        auto* b = presets.add (new CapButton (presetNames[i], (uint32) (1500 + i)));
        addAndMakeVisible (b);
        b->textHeight = 12.0f;
        b->isOn = [this, i] { auto* mp = s.masterPlugin(); return lastPreset == i && mp != nullptr && mp->isActive(); };
        b->onClick = [this, i] { if (auto* mp = s.masterPlugin()) { mp->preset (i); mp->setActive (true); lastPreset = i; repaint(); } };
        b->setTooltip ("Switches the mastering on with a starting point for this kind of music: then adjust to taste");
    }
    addAndMakeVisible (autoBtn);
    autoBtn.textHeight = 12.0f;
    autoBtn.isOn = [this] { return autoLoud; };
    autoBtn.onClick = [this] { autoLoud = ! autoLoud; if (auto* mp = s.masterPlugin(); autoLoud && mp != nullptr) mp->setActive (true); repaint(); };
    s.beforeSongChange.push_back ([me = Component::SafePointer<MasterPage> (this)] { if (me != nullptr) { me->autoLoud = false; me->lastPreset = 4; } });   /* never carried into the next song */
    autoBtn.setTooltip ("Play the loudest part of the song: D4WN switches the mastering on and turns DRIVE until the target loudness is reached");
    /* the switch for the whole D4WN MASTER: off until you want it, and the quick before / after */
    addAndMakeVisible (activeBtn);
    activeBtn.textHeight = 13.0f;
    activeBtn.isOn = [this] { auto* mp = s.masterPlugin(); return mp != nullptr && mp->isActive(); };
    activeBtn.onClick = [this] {
        if (auto* mp = s.masterPlugin())
        {
            mp->setActive (! mp->isActive());
            if (! mp->isActive()) autoLoud = false;
            s.say (mp->isActive() ? "MASTER ON: the mastering is in your mix and in the export" : "MASTER OFF: your mix goes out as it is");
        }
        repaint();
    };
    activeBtn.setTooltip ("The whole mastering on or off - off, your mix goes out untouched (only the ear protection stays). Click back and forth to compare");
    addAndMakeVisible (assistant);
    assistant.textHeight = 14.0f;
    assistant.isOn = [this] { auto* mp = s.masterPlugin(); return mp != nullptr && mp->isListening(); };
    assistant.onClick = [this] {
        auto* mp = s.masterPlugin();
        if (mp == nullptr) return;
        if (mp->isListening()) { mp->listen.active = false; assistantText = "Stopped."; return; }
        if (! mp->isEnabled()) mp->setEnabled (true);   /* it hears nothing while the plugin is off */
        mp->startListening();
        scanLog.clear(); scanOpen = true; scanCloseAt = 0; scanStart = Time::getMillisecondCounterHiRes();
        scanLog.add ("SUBJECT ............... " + s.edit->getName().toUpperCase().substring (0, 22));
        if (! s.edit->getTransport().isPlaying()) s.edit->getTransport().play (false);
        assistantText = "Listening ... play the loudest, fullest part of your song.";
    };
    assistant.setTooltip ("D4WN listens to your mix for 15 seconds and sets every module for it, like a mastering engineer would start");
    addAndMakeVisible (back);
    back.onClick = [this] { if (onClose) onClose(); };
    for (auto* b : { &refLoad, &refAB, &phone }) { addAndMakeVisible (b); b->textHeight = 11.0f; }
    refLoad.onClick = [this] {
        refChooser = std::make_unique<FileChooser> ("A reference song", File::getSpecialLocation (File::userMusicDirectory), "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg");
        refChooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [this] (const FileChooser& fc) {
            if (fc.getResult() == File()) return;
            if (auto* r = s.reference(); r != nullptr && r->load (fc.getResult())) { refLoad.text = "REF: " + r->name.toUpperCase().substring (0, 18); repaint(); }
        });
    };
    refLoad.setTooltip ("Load a finished song you like: compare your master with it at the same loudness");
    refAB.isOn = [this] { auto* r = s.reference(); return r != nullptr && r->listenRef.load(); };
    refAB.onClick = [this] {
        auto* r = s.reference();
        if (r == nullptr || ! r->loaded()) { refLoad.onClick(); return; }
        r->listenRef = ! r->listenRef.load();
        refAB.text = r->listenRef.load() ? "B: REFERENCE" : "A: MIX";
        repaint();
    };
    refAB.setTooltip ("A: your mix  |  B: the reference, matched to your loudness (never in an export)");
    phone.onClick = [this] {
        if (auto* p = s.streamPlugin()) openPluginWindow (*p);
        else AlertWindow::showMessageBoxAsync (MessageBoxIconType::InfoIcon, "PHONE", "Listen on your phone with STR34M1X: install it in P0RT4L, D4WN puts it on the master by itself. Then PHONE shows its QR code.");
    };
    phone.setTooltip ("Hear the mix on your phone (STR34M1X: scan the QR code)");
    for (int i = 0; i < 3; ++i)
    {
        auto* b = targets.add (new CapButton (i == 0 ? "-14 STREAMING" : i == 1 ? "-10 LOUD" : "-8 CLUB", (uint32) (1600 + i)));
        addAndMakeVisible (b);
        b->textHeight = 11.0f;
        b->isOn = [this, i] { return target == (i == 0 ? -14.0f : i == 1 ? -10.0f : -8.0f); };
        b->onClick = [this, i] { target = i == 0 ? -14.0f : i == 1 ? -10.0f : -8.0f; for (auto* t : targets) t->repaint(); };
    }
    /* CHECK: listen on a phone, in a car ... / hear what a streaming service does to the loudness */
    for (int i = 0; i < mastercheck::numPlaces; ++i)
    {
        auto* b = placeBtns.add (new CapButton (mastercheck::placeName (i), (uint32) (1650 + i)));
        addAndMakeVisible (b);
        b->textHeight = 10.5f;
        b->isOn = [this, i] { auto* mp = s.masterPlugin(); return mp != nullptr && mp->place.load() == i; };
        b->onClick = [this, i] { if (auto* mp = s.masterPlugin()) { mp->place = i; for (auto* o : placeBtns) o->repaint(); repaint (checkArea()); } };
        b->setTooltip (i == 0 ? String ("Your speakers as they are") : String (mastercheck::placeHint (i)) + "  (only while listening, never in an export)");
    }
    for (int i = 0; i < mastercheck::numServices; ++i)
    {
        auto* b = serviceBtns.add (new CapButton (mastercheck::serviceName (i), (uint32) (1660 + i)));
        addAndMakeVisible (b);
        b->textHeight = 10.5f;
        b->isOn = [this, i] { auto* mp = s.masterPlugin(); return mp != nullptr && mp->service.load() == i; };
        b->onClick = [this, i] { if (auto* mp = s.masterPlugin()) { mp->service = i; for (auto* o : serviceBtns) o->repaint(); repaint (checkArea()); } };
        b->setTooltip (i == 0 ? String ("Your master as it comes out") : "Hear it the way " + String (mastercheck::serviceName (i)) + " plays it: turned down to "
                       + String ((int) mastercheck::serviceTarget (i)) + " LUFS if it is louder (only while listening)");
    }
    startTimerHz (30);
    addMouseListener (this, true);   /* a click anywhere on the scan closes it, knobs underneath included */
}

/* the master for a hand that turns something here: switched on if it was off */
MasterPlugin* MasterPage::masterOn()
{
    auto* mp = s.masterPlugin();
    if (mp != nullptr && ! mp->isActive()) { mp->setActive (true); s.say ("MASTER ON: the mastering is in your mix and in the export"); repaint(); }
    return mp;
}

void MasterPage::timerCallback()
{
    if (! isShowing()) return;
    auto* mp = s.masterPlugin();
    if (mp != nullptr)
    {
        auto& me = mp->meters;
        const bool playing = s.edit->getTransport().isPlaying();
        const String state = mp->isActive() ? "MASTER ON" : "MASTER OFF";
        if (activeBtn.text != state) { activeBtn.text = state; repaint(); }
        if (playing && ! wasPlaying) me.resetIntegrated = true;   /* integrated loudness: from this play on */
        wasPlaying = playing;
        maxHist[histPos] = playing ? jlimit (0.0f, 1.0f, Decibels::decibelsToGain (me.peakDb.load())) : 0.0f;
        grHist[histPos] = playing ? me.gainReductionDb.load() : 0.0f;
        histPos = (histPos + 1) % 96;
        auto& p = mp->params;
        const float bandGr = jmax (me.bandGrDb[0].load(), me.bandGrDb[1].load(), me.bandGrDb[2].load());
        const bool live = playing && mp->isActive();
        const float want[6] = { live ? jmin (1.0f, (std::abs (p.lowEnd.load()) + std::abs (p.air.load())) / 6.0f) : 0.0f,
                                live ? jmin (1.0f, bandGr / 4.0f) : 0.0f, live ? jmin (1.0f, me.glueGrDb.load() / 4.0f) : 0.0f,
                                live ? jmin (1.0f, p.exciter.load() * 2.0f) : 0.0f, live ? jmin (1.0f, std::abs (p.width.load() - 1.0f) * 2.0f) : 0.0f,
                                live ? jmin (1.0f, me.gainReductionDb.load() / 6.0f) : 0.0f };
        bool moved = false;
        for (int m = 0; m < 6; ++m) { const float v = activity[m] + (want[m] - activity[m]) * 0.3f; moved = moved || std::abs (v - activity[m]) > 0.003f; activity[m] = v; }
        if (playing || moved) repaint (moduleArea (0).getUnion (moduleArea (5)).expanded (2));
    }
    if (mp != nullptr && mp->isListening())
    {
        const double secs = mp->listen.seconds.load();
        if (secs >= listenSeconds)
        {
            auto sug = mp->finishListening (lastPreset, target);
            scanUpdate (secs, true, &sug);
            auto db = [] (float v) { return (v > 0 ? "+" : "") + String (v, 1) + " dB"; };
            assistantText = "Done. Your mix: " + String (sug.measuredLoud, 1) + " LUFS, dynamics " + String (sug.crestDb, 1) + " dB."
                          + "  Set: low end " + db (sug.lowEnd) + ", air " + db (sug.air) + ", dynamics " + String ((int) (sug.dynamics * 100)) + " %, glue "
                          + String ((int) (sug.glue * 100)) + " %, exciter " + String ((int) (sug.exciter * 100)) + " %, width " + String ((int) (sug.width * 100))
                          + " %, drive " + db (sug.drive) + (sug.bassSideRatio > 0.2f ? ".  Note: your bass is wide, WIDTH keeps it mono now." : ".");
        }
        else scanUpdate (secs, false, nullptr);
        if (secs < listenSeconds) assistantText = "Listening ... " + String ((int) secs) + " / " + String ((int) listenSeconds) + " s  -  play the loudest, fullest part of your song.";
        repaint (getLocalBounds().withTrimmedTop (90).withHeight (40));
    }
    if (mp != nullptr && autoLoud && mp->isActive() && ! mp->isListening() && s.edit->getTransport().isPlaying())
    {
        /* creep DRIVE towards the target loudness, a little at a time */
        const float loud = mp->meters.loudness.load();
        if (loud > -60.0f)
        {
            const float diff = target - loud;
            if (std::abs (diff) > 0.5f) mp->set (MasterPlugin::drive, jlimit (0.0f, 12.0f, mp->knob (MasterPlugin::drive).load() + jlimit (-0.3f, 0.3f, diff * 0.1f)));
        }
    }
    repaint (meterArea().expanded (4));
    repaint (checkArea().expanded (2));
    for (auto* k : knobs) k->repaint();
    if (scanOpen)
    {
        if (scanCloseAt > 0 && Time::getMillisecondCounterHiRes() > scanCloseAt) { scanOpen = false; repaint(); }
        else repaint (scanArea().expanded (2));
    }
}

/* what D4WN hears, said the way a scanner would: one finding after another while it listens */
void MasterPage::scanUpdate (double secs, bool done, const MasterSuggestion* final)
{
    auto* mp = s.masterPlugin();
    if (mp == nullptr) return;
    MasterSuggestion sug = final != nullptr ? *final : suggestMaster (mp->listen, lastPreset, target);
    const bool heard = final != nullptr || mp->listen.count >= 1000;
    const char* targetName = target <= -13.0f ? "STREAMING" : target <= -9.5f ? "LOUD" : "CLUB";
    auto line = [] (const String& name, const String& value) { return name + " " + String::repeatedString (".", jmax (2, 22 - name.length())) + " " + value; };
    StringArray want;
    want.add (scanLog[0]);
    want.add (line ("SCANNING", (done ? String ("00:") + String ((int) listenSeconds).paddedLeft ('0', 2) + "  COMPLETE" : String ("00:") + String ((int) secs).paddedLeft ('0', 2))));
    const double step = listenSeconds / 8.0;
    auto db = [] (float v) { return (v > 0 ? "+" : "") + String (v, 1) + " dB"; };
    if (heard && (done || secs > step * 1))
        want.add (line ("LOW END", sug.lowEnd > 1.0f ? "THIN   " + db (sug.lowEnd) : sug.lowEnd < -1.0f ? "HEAVY  " + db (sug.lowEnd) : String ("BALANCED")));
    if (heard && (done || secs > step * 2))
        want.add (line ("SIDES BELOW 120 HZ", sug.bassSideRatio > 0.2f ? String ("WIDE - WILL BE MONO") : String ("CLEAN")));
    if (heard && (done || secs > step * 3))
        want.add (line ("TOP END", sug.air > 1.0f ? "DULL   " + db (sug.air) : sug.air < -1.0f ? "HARSH  " + db (sug.air) : String ("OPEN")));
    if (heard && (done || secs > step * 4))
        want.add (line ("DYNAMICS", String (sug.crestDb, 1) + " dB  " + (sug.crestDb > 12.0f ? "WIDE OPEN" : sug.crestDb > 7.0f ? "ALIVE" : "SQUASHED")));
    if (heard && (done || secs > step * 5))
        want.add (line ("LOUDNESS", String (sug.measuredLoud, 1) + " LUFS"));
    if (heard && (done || secs > step * 6))
        want.add (line ("TARGET (" + String (targetName) + ")", String (target, 1) + " LUFS"));
    if (heard && (done || secs > step * 7))
    {
        /* translation: what survives a phone speaker (the bass only through its harmonics) and a car (cabin boom) */
        const auto& b = mp->listen.bandMs;
        auto dbOf = [] (double v) { return 10.0 * std::log10 (std::max (1e-12, v)); };
        const double bass = dbOf (b[0] + b[1]), harm = dbOf (b[2] + b[3]), sub = dbOf (b[0]), mids = dbOf ((b[4] + b[5] + b[6]) / 3.0);
        want.add (line ("ON A PHONE", bass - harm > 8.0 ? String ("BASS MOSTLY GONE") : String ("BASS STAYS AUDIBLE")));
        want.add (line ("IN A CAR", sub - mids > 14.0 ? String ("BOOMY") : String ("TIGHT")));
    }
    if (done)
    {
        const float need = target - sug.measuredLoud;
        want.add (line ("VERDICT", need > 1.0f ? "HUMAN. NEEDS " + String (roundToInt (need)) + " dB." : need < -1.0f ? String ("HUMAN. ALREADY LOUD.") : String ("HUMAN. ON TARGET.")));
        want.add (line ("APPLYING", "LOW END, AIR, GLUE, DRIVE"));
        want.add ("DONE.");
        scanCloseAt = Time::getMillisecondCounterHiRes() + 9000.0;
    }
    if (! heard && ! done) want.add ("PLAY THE LOUDEST PART OF YOUR SONG");
    if (want.size() != scanLog.size() || want[want.size() - 1].substring (0, 10) != scanLog[scanLog.size() - 1].substring (0, 10)) scanTypedAt = Time::getMillisecondCounterHiRes();
    scanLog = want;
}

Rectangle<int> MasterPage::scanArea() const
{
    auto r = moduleArea (0).getUnion (moduleArea (5));
    const int h = jmin (getHeight() - r.getY() - 20, 310);   /* may reach over the meters below */
    return Rectangle<int> (0, r.getY() - 6, jmin (r.getWidth() - 40, 620), h).withCentre ({ r.getCentreX(), r.getY() - 6 + h / 2 });
}

void MasterPage::mouseDown (const MouseEvent& e)
{
    if (scanOpen && scanArea().contains (e.getEventRelativeTo (this).getPosition())) { scanOpen = false; repaint(); }
}

Rectangle<int> MasterPage::moduleArea (int m) const
{
    auto r = getLocalBounds().reduced (16).withTrimmedTop (150);
    const int w = (r.getWidth() - 5 * 10) / 6;
    return { r.getX() + m * (w + 10), r.getY(), w, jmin (300, jmax (170, r.getHeight() - 236)) };
}

Rectangle<int> MasterPage::meterArea() const
{
    auto r = getLocalBounds().reduced (16);
    return r.withTop (moduleArea (0).getBottom() + 14).withHeight (jmin (100, r.getBottom() - moduleArea (0).getBottom() - 14));
}

Rectangle<int> MasterPage::checkArea() const
{
    auto r = getLocalBounds().reduced (16);
    return r.withTop (meterArea().getBottom() + 12).withHeight (jmax (0, jmin (96, r.getBottom() - meterArea().getBottom() - 12)));
}

void MasterPage::resized()
{
    if (duel != nullptr) { duel->setVisible (! duelArea().isEmpty()); duel->setBounds (duelArea()); }
    auto head = getLocalBounds().reduced (16).removeFromTop (40);
    /* the title keeps its room; the buttons get narrower on a small screen */
    const float k = jlimit (0.42f, 1.0f, (float) (head.getWidth() - (head.getWidth() < 540 ? 145 : 200)) / 640.0f);
    auto wd = [k] (int w) { return roundToInt ((float) w * k); };
    back.setBounds (head.removeFromRight (wd (90)));
    head.removeFromRight (wd (16));
    for (int i = 2; i >= 0; --i) { targets[i]->setBounds (head.removeFromRight (wd (118))); head.removeFromRight (4); }
    head.removeFromRight (wd (8));
    autoBtn.setBounds (head.removeFromRight (wd (150)));
    for (auto* b : { (CapButton*) &autoBtn, (CapButton*) &back }) b->textHeight = k < 0.85f ? 10.0f : 12.0f;
    for (auto* b : targets) b->textHeight = k < 0.6f ? 8.0f : k < 0.85f ? 9.5f : 11.0f;
    if (k < 0.6f) autoBtn.textHeight = back.textHeight = 8.5f;
    showSubTitle = head.getWidth() > 340;
    /* three rows, so nothing runs under anything on a narrow screen: targets / CHARACTER / reference and listening */
    auto arow = getLocalBounds().reduced (16).withTrimmedTop (96).removeFromTop (34);
    const float k3 = jlimit (0.6f, 1.0f, (float) (arow.getWidth() - 30) / 740.0f);
    auto w3 = [k3] (int w) { return roundToInt ((float) w * k3); };
    assistant.setBounds (arow.removeFromRight (w3 (230)));
    arow.removeFromRight (8);
    activeBtn.setBounds (arow.removeFromRight (w3 (110)));
    arow.removeFromRight (10);
    phone.setBounds (arow.removeFromRight (w3 (80)));
    arow.removeFromRight (6);
    refAB.setBounds (arow.removeFromRight (w3 (130)));
    arow.removeFromRight (6);
    refLoad.setBounds (arow.removeFromRight (w3 (190)));
    auto row = getLocalBounds().reduced (16).withTrimmedTop (54).removeFromTop (34);
    row.removeFromLeft (110);
    const int pw = jmin (96, (row.getWidth() - 6 * jmax (0, presets.size() - 1)) / jmax (1, presets.size()));
    for (auto* b : presets) { b->setBounds (row.removeFromLeft (pw)); row.removeFromLeft (6); }

    {
        auto c = checkArea().reduced (14, 10);
        const bool fits = c.getHeight() >= 60;
        for (auto* b : placeBtns) b->setVisible (fits);
        for (auto* b : serviceBtns) b->setVisible (fits);
        if (fits)
        {
            c.removeFromLeft (96);
            const int bw = jlimit (64, 84, (c.getWidth() / 2 - 5 * 5) / 6);
            auto r1 = c.removeFromTop (c.getHeight() / 2).withSizeKeepingCentre (c.getWidth(), 26);
            auto r2 = c.withSizeKeepingCentre (c.getWidth(), 26);
            for (auto* b : placeBtns) { b->setBounds (r1.removeFromLeft (bw)); r1.removeFromLeft (5); }
            for (auto* b : serviceBtns) { b->setBounds (r2.removeFromLeft (bw)); r2.removeFromLeft (5); }
        }
    }

    for (int m = 0; m < 6; ++m)
    {
        auto a = moduleArea (m);
        powers[m]->setBounds (a.getRight() - 34, a.getY() + 7, 24, 20);
        Array<ArtKnob*> mine;
        for (int i = 0; i < knobs.size(); ++i) if (knobModule[i] == m) mine.add (knobs[i]);
        /* the knobs in a row at the bottom of the module, the live picture above them */
        auto kArea = a.withTrimmedTop (42).withTrimmedBottom (14).reduced (8, 0);
        const int sz = jlimit (30, 54, jmin (kArea.getWidth() / jmax (1, mine.size()) - 8, kArea.getHeight() / 2));
        auto row = kArea.removeFromBottom (sz);
        const int kw = row.getWidth() / jmax (1, mine.size());
        for (int i = 0; i < mine.size(); ++i)
            mine[i]->setBounds (row.withX (row.getX() + i * kw).withWidth (kw).withSizeKeepingCentre (jmax (sz, 64), sz));
    }
}

void MasterPage::paint (Graphics& g)
{
    g.fillAll (BG);
    auto head = getLocalBounds().reduced (16).removeFromTop (40).toFloat();
    g.setColour (TEXT);
    auto f = mono (head.getWidth() < 540.0f ? 18.0f : 24.0f); f.setExtraKerningFactor (0.08f);
    g.setFont (f);
    g.drawText ("MASTERING", head.removeFromLeft (190), Justification::centredLeft);
    if (showSubTitle) print (g, "D4WN MASTER", head.withWidth (140), Justification::centredLeft, 12.0f, DIM);
    print (g, "CHARACTER", Rectangle<float> (16, 54 + 16, 100, 34), Justification::centredLeft, 11.0f, DIM);
    if (assistantText.isNotEmpty())
        print (g, assistantText, Rectangle<float> (16, 112, (float) refLoad.getX() - 28, 34), Justification::centredLeft, 11.0f, GLOW.withAlpha (0.9f), 2);

    auto* mp = s.masterPlugin();
    for (int m = 0; m < 6; ++m)
    {
        auto a = moduleArea (m).toFloat();
        const bool on = mp != nullptr && mp->isActive() && mp->isOn (m);
        const Colour mc = moduleColour (m);
        g.setColour (COAT);
        g.fillRoundedRectangle (a, 8);
        if (on && activity[m] > 0.02f)   /* it glows the harder it works */
        {
            g.setColour (mc.withAlpha (0.06f + 0.18f * activity[m]));
            g.fillRoundedRectangle (a, 8);
        }
        g.setColour (on ? mc.withAlpha (0.45f + 0.45f * activity[m]) : LINE);
        g.drawRoundedRectangle (a.reduced (0.5f), 8, on ? 1.2f + activity[m] : 1.0f);
        if (on) paintVisual (g, m, visArea (m));
        print (g, moduleNames[m], a.reduced (14, 0).withY (a.getY() + 7).withHeight (20), Justification::centredLeft, 14.0f, on ? mc.interpolatedWith (Colours::white, 0.35f) : DIM);
        print (g, moduleSubs[m], a.reduced (14, 0).withY (a.getY() + 25).withHeight (14), Justification::centredLeft, 10.5f, DIM);
    }
    for (int i = 0; i < knobs.size(); ++i)
    {
        auto kb = knobs[i]->getBounds().toFloat();
        print (g, knobLabel[i], kb.withY (kb.getY() - 15).withHeight (14).expanded (10, 0), Justification::centred, 10.5f, DIM);
    }

    /* meters: loudness against the target, peak, gain reduction */
    auto m = meterArea().toFloat();
    if (m.getHeight() < 40 || mp == nullptr) return;
    g.setColour (COAT);
    g.fillRoundedRectangle (m, 8);
    const float loud = mp->meters.loudness.load(), gr = mp->meters.gainReductionDb.load();
    const float integ = mp->meters.integrated.load(), tp = mp->meters.truePeakDb.load();
    auto cols = m.reduced (20, 12);
    const float w = cols.getWidth() / 3;
    auto draw = [&] (int i, const String& name, const String& value, Colour c) {
        auto r = cols.withX (cols.getX() + i * w).withWidth (w);
        print (g, name, r.removeFromTop (16), Justification::centredLeft, 10.5f, DIM);
        glowText (g, value, r.withHeight (40), Justification::centredLeft, 30.0f, c);
    };
    draw (0, "LOUDNESS (LUFS)  target " + String ((int) target), loud < -60 ? String ("--") : String (loud, 1), std::abs (loud - target) < 1.0f ? GLOW : WARN);
    draw (1, "TRUE PEAK (dBTP)", tp < -60 ? String ("--") : String (tp, 1), tp > -3.1f ? WARN : GLOW);
    draw (2, "LIMITER", gr < 0.05f ? String ("0.0") : "-" + String (gr, 1), gr > 6 ? WARN : GLOW);

    /* CHECK */
    auto c = checkArea().toFloat();
    if (c.getHeight() >= 60)
    {
        g.setColour (COAT);
        g.fillRoundedRectangle (c, 8);
        auto in = c.reduced (14, 10);
        auto lab = in.removeFromLeft (96);
        print (g, "LISTEN ON", lab.removeFromTop (lab.getHeight() / 2), Justification::centredLeft, 10.5f, DIM);
        print (g, "STREAMING", lab, Justification::centredLeft, 10.5f, DIM);
        const int place = mp->place.load(), svc = mp->service.load();
        auto txt = in.withTrimmedLeft ((float) (jmax (placeBtns.getLast()->getRight(), serviceBtns.getLast()->getRight()) - in.getX() + 16));
        if (place > 0) print (g, mastercheck::placeHint (place), txt.removeFromTop (txt.getHeight() / 2), Justification::centredLeft, 10.5f, GLOW.withAlpha (0.9f), 2);
        else txt.removeFromTop (txt.getHeight() / 2);
        if (svc > 0)
        {
            const float down = -mastercheck::serviceGainDb (svc, integ);
            static const char* proper[] = { "", "Spotify", "YouTube", "Apple Music", "Tidal" };
            const String name = proper[jlimit (0, 4, svc)];
            const String msg = integ < -60 ? name + " plays at " + String ((int) mastercheck::serviceTarget (svc)) + " LUFS - play the song to measure it"
                             : down > 0.5f ? name + " turns this master down " + String (down, 1) + " dB. The loudness above " + String ((int) mastercheck::serviceTarget (svc)) + " LUFS buys nothing there - only less punch."
                                           : name + " plays it as it is: at or under " + String ((int) mastercheck::serviceTarget (svc)) + " LUFS.";
            print (g, msg, txt, Justification::centredLeft, 10.5f, down > 3.0f ? WARN : GLOW.withAlpha (0.9f), 2);
        }
    }

}

void MasterPage::paintOverChildren (Graphics& g)
{
    if (scanOpen)
    {
        /* the scan: the modules dim, a terminal on top; the newest line types itself */
        g.setColour (Colour (0xcc050607));
        g.fillRect (moduleArea (0).getUnion (moduleArea (5)).toFloat().expanded (4));
        auto a = scanArea().toFloat();
        g.setColour (theme::dark (0xff060809));
        g.fillRoundedRectangle (a, 6);
        g.setColour (GLOW.withAlpha (0.25f));
        g.drawRoundedRectangle (a.reduced (0.5f), 6, 1.0f);
        auto txt = a.reduced (22, 14);
        g.setFont (mono (14.5f));
        const double since = Time::getMillisecondCounterHiRes() - scanTypedAt;
        for (int i = 0; i < scanLog.size() && txt.getHeight() > 20; ++i)
        {
            String l = scanLog[i];
            const bool newest = i == scanLog.size() - 1;
            if (newest) l = l.substring (0, jmax (1, (int) (since / 22.0)));
            const bool verdict = l.startsWith ("VERDICT") || l.startsWith ("DONE");
            const bool value = l.contains ("HEAVY") || l.contains ("THIN") || l.contains ("DULL") || l.contains ("HARSH") || l.contains ("WIDE -") || l.contains ("SQUASHED");
            const Colour ink = verdict ? TEXT : value ? Colour (0xffd9a441) : GLOW.withAlpha (0.85f);
            g.setColour (ink);
            auto row = txt.removeFromTop (22);
            /* name, dots up to a fixed column, the value there - so the values line up */
            const int dots = l.indexOf (" ..");
            if (dots > 0)
            {
                const String name = l.substring (0, dots), value = l.substring (dots).trimCharactersAtStart (" .");
                const float col = row.getX() + 230.0f;
                g.drawText (name, row, Justification::centredLeft);
                const float nameW = GlyphArrangement::getStringWidth (g.getCurrentFont(), name + " ");
                String d;
                while (GlyphArrangement::getStringWidth (g.getCurrentFont(), d + ".") < col - row.getX() - nameW - 8) d << ".";
                g.setColour (ink.withMultipliedAlpha (0.45f));
                g.drawText (d, row.withTrimmedLeft (nameW), Justification::centredLeft);
                g.setColour (ink);
                g.drawText (value, row.withLeft (col), Justification::centredLeft);
            }
            else g.drawText (l, row, Justification::centredLeft);
        }
        if (std::fmod (Time::getMillisecondCounterHiRes(), 500.0) < 280.0) { g.setColour (GLOW.withAlpha (0.8f)); g.fillRect (txt.getX(), txt.getY() + 4, 9.0f, 15.0f); }
        print (g, "click to close", a.removeFromBottom (18).reduced (10, 0), Justification::centredRight, 9.0f, DIM);
        theme::glass (g, a);
    }
}

Colour MasterPage::moduleColour (int m)
{
    static const uint32 c[6] = { 0xff4ddc8a, 0xff4aa3ff, 0xffff9a3d, 0xffffd24a, 0xffb07cff, 0xffff4d5a };
    return Colour (c[jlimit (0, 5, m)]);
}

/* the room above the knobs, under the module's name */
Rectangle<float> MasterPage::visArea (int m) const
{
    auto a = moduleArea (m).toFloat().withTrimmedTop (44).reduced (12, 0);
    float top = a.getBottom();
    for (int i = 0; i < knobs.size(); ++i) if (knobModule[i] == m) top = jmin (top, (float) knobs[i]->getY() - 18.0f);
    return a.withBottom (top - 4);
}

/* each module shows what it does, live */
void MasterPage::paintVisual (Graphics& g, int m, Rectangle<float> r)
{
    auto* mp = s.masterPlugin();
    if (mp == nullptr || r.getHeight() < 14 || r.getWidth() < 30) return;
    const Colour c = moduleColour (m);
    auto& me = mp->meters;
    auto& p = mp->params;
    Graphics::ScopedSaveState ss (g);
    g.reduceClipRegion (r.toNearestInt());
    g.setColour (Colour (0x30000000)); g.fillRoundedRectangle (r, 4);
    switch (m)
    {
        case 0:   /* EQ: the curve LOW END and AIR make, over the music's three bands */
        {
            g.setColour (c.withAlpha (0.14f));
            for (int b = 0; b < 3; ++b)
            {
                const float lvl = jlimit (0.0f, 1.0f, (me.bandLvlDb[b].load() + 60.0f) / 60.0f);
                auto br = Rectangle<float> (r.getX() + r.getWidth() * (float) b / 3.0f + 2, r.getBottom() - lvl * r.getHeight(), r.getWidth() / 3.0f - 4, lvl * r.getHeight());
                g.fillRect (br);
            }
            const float lo = p.lowEnd.load(), hi = p.air.load();
            Path curve;
            for (int x = 0; x <= (int) r.getWidth(); x += 2)
            {
                const double f = 20.0 * std::pow (1000.0, x / (double) r.getWidth());
                const double lw = 1.0 / (1.0 + std::pow (f / 90.0, 2.0)), hw = std::pow (f / 8000.0, 2.0) / (1.0 + std::pow (f / 8000.0, 2.0));
                const float db = (float) (lo * lw + hi * hw);
                const float y = r.getCentreY() - db / 7.0f * r.getHeight() * 0.5f;
                if (x == 0) curve.startNewSubPath (r.getX(), y); else curve.lineTo (r.getX() + (float) x, y);
            }
            g.setColour (Colour (0x30ffffff)); g.drawHorizontalLine ((int) r.getCentreY(), r.getX(), r.getRight());
            g.setColour (c); g.strokePath (curve, PathStrokeType (2.0f));
            break;
        }
        case 1:   /* DYNAMICS: how hard each band is held back right now */
        {
            const char* names[3] = { "LO", "MID", "HI" };
            const float bw = r.getWidth() / 3.0f;
            for (int b = 0; b < 3; ++b)
            {
                auto col = Rectangle<float> (r.getX() + bw * (float) b + 6, r.getY() + 4, bw - 12, r.getHeight() - 16);
                g.setColour (Colour (0x18ffffff)); g.fillRoundedRectangle (col, 2);
                const float gr = jlimit (0.0f, 1.0f, me.bandGrDb[b].load() / 6.0f);
                g.setColour (c); g.fillRoundedRectangle (col.withHeight (jmax (1.5f, gr * col.getHeight())), 2);
                theme::print (g, names[b], col.withY (col.getBottom()).withHeight (12), Justification::centred, 8.5f, theme::DIM);
            }
            break;
        }
        case 2:   /* GLUE: a needle like on the bus compressor */
        {
            auto ctr = Point<float> (r.getCentreX(), r.getBottom() - 4);
            const float rad = jmin (r.getWidth() * 0.45f, r.getHeight() - 8);
            Path arc; arc.addCentredArc (ctr.x, ctr.y, rad, rad, 0, -1.1f, 1.1f, true);
            g.setColour (Colour (0x40ffffff)); g.strokePath (arc, PathStrokeType (1.5f));
            for (int k = 0; k <= 4; ++k)
            {
                const float an = -1.1f + 2.2f * (float) k / 4.0f;
                g.drawLine (Line<float> (ctr.getPointOnCircumference (rad - 5, an), ctr.getPointOnCircumference (rad, an)), 1.2f);
            }
            const float gr = jlimit (0.0f, 1.0f, me.glueGrDb.load() / 8.0f);
            const float an = 1.1f - 2.2f * gr;   /* rest on the right, it falls to the left as it compresses */
            g.setColour (c); g.drawLine (Line<float> (ctr, ctr.getPointOnCircumference (rad - 2, an)), 2.0f);
            g.fillEllipse (Rectangle<float> (6, 6).withCentre (ctr));
            break;
        }
        case 3:   /* EXCITER: sparks in the top, more the further it is turned up and the louder the top is */
        {
            const float amount = p.exciter.load(), top = jlimit (0.0f, 1.0f, (me.topLvlDb.load() + 60.0f) / 50.0f);
            const int n = (int) (amount * top * 60.0f);
            Random rnd ((int64) (Time::getMillisecondCounter() / 60));
            for (int i = 0; i < n; ++i)
            {
                const float x = r.getX() + rnd.nextFloat() * r.getWidth(), y = r.getY() + std::pow (rnd.nextFloat(), 1.6f) * r.getHeight();
                const float sz = 1.0f + rnd.nextFloat() * 2.5f;
                g.setColour (c.withAlpha (0.4f + 0.6f * rnd.nextFloat()));
                g.fillEllipse (x - sz * 0.5f, y - sz * 0.5f, sz, sz);
            }
            break;
        }
        case 4:   /* WIDTH: the stereo picture (mid up, sides left and right) */
        {
            auto sq = r.withSizeKeepingCentre (jmin (r.getWidth(), r.getHeight() * 1.6f), r.getHeight());
            g.setColour (Colour (0x30ffffff));
            g.drawVerticalLine ((int) sq.getCentreX(), sq.getY(), sq.getBottom());
            const int pos = me.scopePos.load();
            for (int i = 0; i < MasterMeters::scopeN; ++i)
            {
                const int k = (pos + i) % MasterMeters::scopeN;
                const float L = me.scopeL[(size_t) k].load(), R = me.scopeR[(size_t) k].load();
                const float x = sq.getCentreX() + (L - R) * 0.5f * sq.getWidth() * 0.9f, y = sq.getBottom() - std::abs (L + R) * 0.5f * sq.getHeight() * 0.95f;
                g.setColour (c.withAlpha (0.15f + 0.6f * (float) i / MasterMeters::scopeN));
                g.fillRect (x - 0.8f, y - 0.8f, 1.6f, 1.6f);
            }
            break;
        }
        case 5:   /* MAXIMIZER: the output, flattened at the red line, and how much it takes off */
        {
            const float ceil = Decibels::decibelsToGain (p.ceilingDb.load());
            const float bw = r.getWidth() / 96.0f;
            for (int i = 0; i < 96; ++i)
            {
                const int k = (histPos + i) % 96;
                const float h = maxHist[k] / jmax (0.1f, ceil) * (r.getHeight() - 10) * 0.5f;
                const float x = r.getX() + (float) i * bw;
                g.setColour (grHist[k] > 0.5f ? c : c.withAlpha (0.55f));
                g.fillRect (x, r.getCentreY() - h, jmax (1.0f, bw - 0.5f), h * 2.0f);
            }
            g.setColour (Colour (0xffff4d5a).withAlpha (0.9f));
            g.drawHorizontalLine ((int) (r.getCentreY() - (r.getHeight() - 10) * 0.5f), r.getX(), r.getRight());
            g.drawHorizontalLine ((int) (r.getCentreY() + (r.getHeight() - 10) * 0.5f), r.getX(), r.getRight());
            const float gr = me.gainReductionDb.load();
            theme::print (g, gr < 0.05f ? String ("0.0 dB") : "-" + String (gr, 1) + " dB", r.reduced (4, 2), Justification::topRight, 9.5f, Colours::white.withAlpha (0.8f));
            break;
        }
        default: break;
    }
}
