/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* The MASTERING page in MIX: D4WN MASTER as six modules side by side (EQ, DYNAMICS, GLUE, EXCITER, WIDTH,
 * MAXIMIZER), one-click characters, a loudness target that D4WN reaches by itself while the song plays, and the
 * meters that matter (loudness, peak, gain reduction). */
#include "MasterDuel.h"
#include "MasterUnits.h"
#include "Views.h"
#include "../MasterPlugin.h"
#include "../Say.h"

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
    return r.getHeight() >= 145 ? r : Rectangle<int>();      /* a small window has no room for it */
}
void MasterPage::demoDuel()
{
    auto* mp = s.masterPlugin(); if (mp == nullptr) return;
    mp->setActive (true); activeBtn.text = "MASTER ON";
    if (auto* d = dynamic_cast<MasterDuel*> (duel.get())) d->demo();
    auto& me = mp->meters;      /* for pictures: a loud moment */
    const float gr[3] = { 3.4f, 1.6f, 2.3f }, lv[3] = { -15.0f, -19.0f, -24.0f };
    for (int b = 0; b < 3; ++b) { me.bandGrDb[b] = gr[b]; me.bandLvlDb[b] = lv[b]; }
    me.glueGrDb = 2.6f; me.topLvlDb = -22.0f; me.gainReductionDb = 3.2f; me.loudness = -13.6f; me.integrated = -14.1f; me.truePeakDb = -3.2f; me.peakDb = -3.3f;
    for (int i = 0; i < MasterMeters::scopeN; ++i)
    {
        const double x = i * 0.21, a = 0.45 * std::sin (x * 0.37), b = 0.20 * std::sin (x * 1.93 + 0.8), c = 0.13 * std::sin (x * 3.1 + 2.0), d = 0.09 * std::sin (x * 5.7);
        me.scopeL[(size_t) i] = (float) (a + b + d); me.scopeR[(size_t) i] = (float) (a - 0.4 * b + c - d);
    }
    for (int m = 0; m < 6; ++m) activity[m] = 0.6f;
    stopTimer();
    for (auto* u : units) static_cast<MasterUnit*> (u)->demo();
    repaint();
}

String MasterPage::check()
{
    const auto was = getBounds(); String bad;
    for (int m = 0; m < 6; ++m) if (auto* u = static_cast<MasterUnit*> (units[m]); u->isVisible() && u->brightness() < 0.03f) bad << moduleNames[m] << " is dark. ";
    for (auto [w, h] : { std::pair { 1370, 1090 }, { 1070, 880 }, { 700, 640 }, { 860, 330 }, { 640, 330 }, { 2200, 1300 } })
    {
        setSize (w, h);
        for (int m = 0; m < 6; ++m)
        {
            Array<Component*> all { units[m], powers[m] }; for (int i = 0; i < knobs.size(); ++i) if (knobModule[i] == m) all.add (knobs[i]);
            if (! units[m]->isVisible()) bad << moduleNames[m] << " has no window at " << w << " x " << h << ". ";
            for (int i = 0; i < all.size(); ++i)
            {
                if (! moduleArea (m).contains (all[i]->getBounds())) bad << moduleNames[m] << ": part " << i << " sticks out at " << w << " x " << h << ". ";
                for (int k = i + 1; k < all.size(); ++k) if (all[i]->getBounds().intersects (all[k]->getBounds())) bad << moduleNames[m] << ": parts " << i << " and " << k << " overlap at " << w << " x " << h << ". ";
            }
        }
    }
    setBounds (was);
    return bad;
}
MasterPage::~MasterPage() { endThinking(); if (auto* mp = s.masterPlugin()) mp->stopListening(); if (auto* mp = s.masterPlugin()) mp->watched = false; }

/* which tracks can be heard while it listens: the song knows what they are, that is worth more than any ear */
struct MasterPage::Ears
{
    struct One { te::EditItemID id; te::Plugin::Ptr keep; te::LevelMeterPlugin* meter = nullptr; te::LevelMeasurer::Client client; float top = -100; };
    OwnedArray<One> all;
    explicit Ears (Session& s)
    {
        for (auto* t : s.tracks()) if (auto* m = t->getLevelMeterPlugin(); m != nullptr && ! Session::isReturnTrack (*t)) { auto* o = all.add (new One()); o->id = t->itemID; o->keep = m; o->meter = m; m->measurer.addClient (o->client); }
    }
    ~Ears() { for (auto* o : all) o->meter->measurer.removeClient (o->client); }
    void poll() { for (auto* o : all) for (int c = 0; c < 2; ++c) o->top = jmax (o->top, o->client.getAndClearAudioLevel (c).dB); }
    mind::Hint result (Session& s) const
    {
        mind::Hint h; float loudest = -100; for (auto* o : all) loudest = jmax (loudest, o->top);
        if (loudest < -60) { h.unknown = true; return h; }
        for (auto* o : all)
        {
            if (o->top < loudest - 30.0f) continue;      /* that quiet it doesn't decide anything */
            te::AudioTrack* t = nullptr; for (auto* x : s.tracks()) if (x->itemID == o->id) t = x;
            if (t == nullptr) continue;
            ++h.count;
            const unsigned k = say::kindsOf (t->getName()); const String inst = Session::instrumentName (*t).toUpperCase();
            static const char* winds[] = { "HEISSE LUFT", "PUSTEKUCHEN", "BLECHLE", "TRAUERKLOSS", "STENWIND", "PEQUOD", "KAVIAR" };
            auto* cd = card::of (inst); const String kind = cd != nullptr ? cd->kind : String();
            bool wind = kind == "wind" || kind == "brass"; for (auto* w : winds) wind = wind || (cd == nullptr && inst.contains (w));
            if (Session::isDrums (*t) || s.isRack (*t) || (k & say::kDrums) != 0) h.drums = true;
            else if ((k & say::kBass) != 0) h.bass = true;
            else if ((k & (say::kVocals | say::kChoir)) != 0) h.voice = true;
            else if (wind || (k & (say::kBrass | say::kLead)) != 0) h.single = true;
            else if ((k & (say::kPad | say::kKeys | say::kGuitar | say::kStrings | say::kArp)) != 0) h.tones = true;
            else if (kind == "bass") h.bass = true;
            else if (kind == "voice") h.voice = true;
            else if (kind == "keys" || kind == "strings" || kind == "guitar" || kind == "pad") h.tones = true;
            else h.unknown = true;      /* a synth can be anything, an audio track too: then the ear decides */
        }
        return h;
    }
};
static String subject (Session& s) { const String n = s.edit->getName().toUpperCase().substring (0, 22); return n.trim().isEmpty() ? String ("THIS SONG") : n; }

MasterPage::MasterPage (Session& se) : s (se)
{
    for (int m = 0; m < 6; ++m)
        addAndMakeVisible (units.add (new MasterUnit (m, moduleColour (m), [this] { return s.masterPlugin(); }, [this] { return s.edit != nullptr && s.edit->getTransport().isPlaying(); })));
    duel = std::make_unique<MasterDuel> (s);
    addChildComponent (*duel);
    for (int m = 0; m < 6; ++m)
        for (auto& d : moduleKnobs[(size_t) m])
        {
            auto* k = knobs.add (new ArtKnob (84.0f, (uint32) (1300 + d.knob)));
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
        b->onClick = [this, i] { if (auto* mp = s.masterPlugin()) { lastPreset = i; if (plan.ok && mp->heardSomething()) think(); else { mp->preset (i); mp->setActive (true); } repaint(); } };
        b->setTooltip ("Switches the mastering on with a starting point for this kind of music: then adjust to taste");
    }
    addAndMakeVisible (autoBtn);
    autoBtn.textHeight = 12.0f;
    autoBtn.isOn = [this] { return autoLoud; };
    autoBtn.onClick = [this] { autoLoud = ! autoLoud; if (auto* mp = s.masterPlugin(); autoLoud && mp != nullptr) mp->setActive (true); repaint(); };
    s.beforeSongChange.push_back ([me = Component::SafePointer<MasterPage> (this)] { if (me != nullptr) { me->autoLoud = false; me->lastPreset = 4; me->endThinking(); me->plan = {}; me->ears.reset(); me->heardBtn.setVisible (false); } });   /* never carried into the next song */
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
        if (mp->isListening()) { mp->stopListening(); ears.reset(); scanOpen = false; assistantText = "Stopped."; repaint(); return; }
        if (! mp->isEnabled()) mp->setEnabled (true);   /* it hears nothing while the plugin is off */
        endThinking(); forced = -1; mp->startListening(); listenFrom();
        scanLog.clear(); scanQueue.clear(); scanOpen = true; scanCloseAt = 0; scanStart = Time::getMillisecondCounterHiRes();
        scanLog.add ("SUBJECT ............... " + subject (s));
        if (! s.edit->getTransport().isPlaying()) s.edit->getTransport().play (false);
        assistantText = "Listening ... play the loudest, fullest part of your song.";
    };
    assistant.setTooltip ("D4WN listens to your mix for 15 seconds and finds out what kind of music it is, tries several masters on it and keeps the best: the bass and the punch of your mix have to be there at the end");
    addChildComponent (heardBtn); heardBtn.textHeight = 11.0f;
    heardBtn.setTooltip ("What LISTEN AND MASTER took your music for. Wrong? Click, say what it is, and it thinks again");
    heardBtn.onClick = [this] {
        PopupMenu m; m.addSectionHeader ("This is ...");
        for (int k = 0; k < mind::numMaterials; ++k) m.addItem (k + 1, mind::materialName (k), true, plan.material == k);
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (heardBtn), [me = Component::SafePointer<MasterPage> (this)] (int k) { if (me != nullptr && k > 0) { me->forced = k - 1; me->think(); } });
    };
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
        b->onClick = [this, i] { target = i == 0 ? -14.0f : i == 1 ? -10.0f : -8.0f; for (auto* t : targets) t->repaint(); if (auto* mp = s.masterPlugin(); plan.ok && mp != nullptr && mp->heardSomething()) think(); };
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

void MasterPage::attend()
{
    auto* mp = s.masterPlugin();
    if (mp != nullptr && mp->isListening())
    {
        if (ears != nullptr) ears->poll();
        const double secs = mp->take.seconds();
        /* a short loop, a song that has ended, a voice with long pauses: a few seconds are enough too */
        const double waited = (Time::getMillisecondCounterHiRes() - scanStart) / 1000.0;
        const bool ended = waited > 2.0 && ! s.edit->getTransport().isPlaying();
        if (secs < MasterPlugin::enough && (ended || waited > 40.0))
        {
            mp->stopListening(); ears.reset(); scanOpen = false;
            assistantText = "I heard too little to judge. Play the fullest part of your song and try again."; repaint();
        }
        else if (mp->take.full() || (secs >= MasterPlugin::enough && (ended || waited > 30.0)))
        {
            mp->stopListening();
            if (ears != nullptr) { hint = ears->result (s); ears.reset(); }
            scanUpdate (secs, true); think();
        }
        else
        {
            scanUpdate (secs);
            assistantText = "Listening ... " + String ((int) secs) + " / " + String ((int) MasterPlugin::listenSeconds) + " s  -  play the loudest, fullest part of your song.";
        }
        repaint (getLocalBounds().withTrimmedTop (90).withHeight (40));
    }
    if (thinking && thought.load())
    {
        thinker.join(); thinking = false; thought = false;
        if (fresh.ok && mp != nullptr)
        {
            plan = fresh;
            auto& um = s.edit->getUndoManager(); um.beginNewTransaction ("LISTEN AND MASTER");
            mp->use (plan); for (int m = 0; m < 6; ++m) mp->setOn (m, true); mp->setActive (true); um.beginNewTransaction();
            mp->meters.resetIntegrated = true;
            heardBtn.text = String ("HEARD: ") + mind::materialName (plan.material); heardBtn.setVisible (true);
            auto all = findings();
            if (scanOpen) { scanLog.removeRange (2, scanLog.size()); scanQueue = all; scanQueue.removeRange (0, 2); if (scanLog.size() < 2) { scanLog = all; scanLog.removeRange (2, all.size()); } scanCloseAt = 0; }
            assistantText = String (plan.before, 1) + " to " + String (plan.after, 1) + " LUFS" + (plan.heard.lowShare > -9 ? String (", bass ") + (plan.bassChange >= 0 ? "+" : "") + String (plan.bassChange, 1) + " dB" : String()) + ". Ctrl+Z takes it back.";
        }
        else { assistantText = "I heard nothing to master. Play your song and try again."; scanOpen = false; }
        repaint();
    }
    if (scanOpen && ! scanQueue.isEmpty() && Time::getMillisecondCounterHiRes() > scanNext)
    {
        scanLog.add (scanQueue[0]); scanQueue.remove (0); scanTypedAt = Time::getMillisecondCounterHiRes(); scanNext = scanTypedAt + 22.0 * scanLog[scanLog.size() - 1].length() * 0.55 + 120.0;
        if (scanQueue.isEmpty()) scanCloseAt = scanTypedAt + 9000.0;
    }
}

void MasterPage::timerCallback()
{
    auto* mp = s.masterPlugin();
    if (mp != nullptr) mp->watched = isShowing();
    attend();      /* also while you look at something else */
    if (! isShowing()) return;
    if (mp != nullptr)
    {
        auto& me = mp->meters;
        const bool playing = s.edit->getTransport().isPlaying();
        const String state = mp->isActive() ? "MASTER ON" : "MASTER OFF";
        if (activeBtn.text != state) { activeBtn.text = state; repaint(); }
        if (playing && ! wasPlaying) me.resetIntegrated = true;   /* integrated loudness: from this play on */
        wasPlaying = playing;
        auto& p = mp->params;
        const float bandGr = jmax (me.bandGrDb[0].load(), me.bandGrDb[1].load(), me.bandGrDb[2].load());
        const bool live = playing && mp->isActive();
        const float want[6] = { live ? jmin (1.0f, (std::abs (p.lowEnd.load()) + std::abs (p.air.load())) / 6.0f) : 0.0f,
                                live ? jmin (1.0f, bandGr / 4.0f) : 0.0f, live ? jmin (1.0f, me.glueGrDb.load() / 4.0f) : 0.0f,
                                live ? jmin (1.0f, p.exciter.load() * 2.0f) : 0.0f, live ? jmin (1.0f, std::abs (p.width.load() - 1.0f) * 2.0f) : 0.0f,
                                live ? jmin (1.0f, me.gainReductionDb.load() / 6.0f) : 0.0f };
        bool moved = false;
        for (int m = 0; m < 6; ++m) { const float v = activity[m] + (want[m] - activity[m]) * 0.3f; moved = moved || std::abs (v - activity[m]) > 0.003f; activity[m] = v; }
        if (moved) for (int m = 0; m < 6; ++m) repaint (moduleArea (m).withHeight (46));   /* (the machines paint themselves) */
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
    if (mp != nullptr)
    {
        /* only what has changed: the rest of the computer belongs to the music */
        const float now[5] = { mp->meters.loudness.load(), mp->meters.truePeakDb.load(), mp->meters.gainReductionDb.load(), mp->meters.integrated.load(), target };
        if (std::memcmp (now, metersShown, sizeof (now)) != 0) { std::memcpy (metersShown, now, sizeof (now)); repaint (meterArea().expanded (4)); if (mp->service.load() != 0) repaint (checkArea().expanded (2)); }
        for (int i = 0; i < knobs.size(); ++i) if (const float v = knobs[i]->get(); std::abs (v - knobShown[i]) > 1.0e-4f) { knobShown[i] = v; knobs[i]->repaint(); }
    }
    if (scanOpen)
    {
        if (scanCloseAt > 0 && Time::getMillisecondCounterHiRes() > scanCloseAt) { scanOpen = false; repaint(); }
        else repaint (scanArea().expanded (2));
    }
}

void MasterPage::listenFrom() { ears = std::make_unique<Ears> (s); }

void MasterPage::endThinking()
{
    if (! thinker.joinable()) return;
    stopThinking = true; thinker.join(); thinking = false; thought = false; stopThinking = false;
}

/* tries its masters on what it heard, on a thread of its own; the timer takes the result */
void MasterPage::think()
{
    auto* mp = s.masterPlugin(); if (mp == nullptr || ! mp->heardSomething()) return;
    endThinking();
    std::vector<float> l, r; double fs = 48000; mp->copyTake (l, r, fs);
    thinking = true; assistantText = "Thinking: three masters compete, the best one stays ..."; repaint();
    thinker = std::thread ([this, l = std::move (l), r = std::move (r), fs, h = hint, c = lastPreset, t = (double) target, f = forced] {
        fresh = mind::think (l, r, fs, h, c, t, -3.2f, f, &stopThinking); thought = true; });
}

/* what it found and did, line by line, the way a scanner would say it */
StringArray MasterPage::findings() const
{
    auto line = [] (const String& name, const String& value) { return name + " " + String::repeatedString (".", jmax (2, 22 - name.length())) + " " + value; };
    auto db = [] (double v) { return (v > 0 ? "+" : "") + String (v, 1) + " dB"; };
    const auto& p = plan; const auto& h = p.heard; StringArray o;
    o.add (line ("SUBJECT", subject (s)));
    o.add (line ("LISTENING", "00:" + String ((int) (s.masterPlugin() != nullptr && s.masterPlugin()->heardSomething() ? s.masterPlugin()->take.seconds() + 0.01 : 15.0)).paddedLeft ('0', 2) + "  COMPLETE"));
    o.add (line ("THIS IS", mind::materialName (p.material)));
    const bool low = h.lowShare > -9;
    if (low) o.add (line ("LOW END", p.lowEnd < -0.3 ? "HEAVY  " + db (p.lowEnd) : p.lowEnd > 0.3 ? "ROOM FOR MORE  " + db (p.lowEnd) : String ("GOOD - STAYS AS IT IS")));
    else o.add (line ("LOW END", p.lowCut > 8 ? "EMPTY - CUT BELOW " + String (roundToInt (p.lowCut)) + " HZ" : String ("NONE - NOTHING ADDED")));
    if (h.sideLow > 0.2) o.add (line ("SIDES BELOW 120 HZ", "WIDE - WILL BE MONO"));
    o.add (line ("TOP END", p.air > 0.3 ? "DULL   " + db (p.air) : p.air < -0.3 ? "HARSH  " + db (p.air) : h.topShare < -40 ? String ("DARK ON PURPOSE - STAYS") : String ("OPEN - STAYS AS IT IS")));
    if (p.material == mind::song && (std::abs (p.bellDb[0]) > 0.4 || std::abs (p.bellDb[2]) > 0.4)) o.add (line ("BODY / PRESENCE", db (p.bellDb[0]) + " / " + db (p.bellDb[2])));
    o.add (line ("MASTERS TRIED", String (p.trials) + (p.hand > 0.9 ? "  -  FULL HAND WON" : p.hand > 0.1 ? "  -  LIGHT HAND WON" : "  -  HANDS OFF WON")));
    o.add (line ("LOUDNESS", String (p.before, 1) + "  >  " + String (p.after, 1) + " LUFS"));
    if (low) o.add (line ("BASS AFTERWARDS", (std::abs (p.bassChange) < 0.05 ? String ("0.0 dB") : db (p.bassChange)) + (p.bassChange > -0.6 || p.lowEnd < -0.3 ? "  STILL THERE" : "")));
    o.add (line ("PUNCH", String (p.punchBefore, 1) + "  >  " + String (p.punchAfter, 1) + " dB" + (p.punchBefore - p.punchAfter < 1.2 ? "  KEPT" : "")));
    o.add (line ("VERDICT", ! p.reached ? "HUMAN. LOUDER WOULD HURT IT." : p.hand < 0.1 && std::abs (p.lowEnd) < 0.3 && p.limiter < 0.3 ? String ("HUMAN. GOOD AS IT IS.") : String ("HUMAN. ON TARGET.")));
    o.add ("DONE.");
    return o;
}

/* while it listens */
void MasterPage::scanUpdate (double secs, bool done)
{
    auto* mp = s.masterPlugin(); if (mp == nullptr || ! scanOpen) return;
    auto line = [] (const String& name, const String& value) { return name + " " + String::repeatedString (".", jmax (2, 22 - name.length())) + " " + value; };
    StringArray want;
    want.add (line ("SUBJECT", subject (s)));
    want.add (line ("LISTENING", String ("00:") + String ((int) secs).paddedLeft ('0', 2) + (done ? "  COMPLETE" : "")));
    if (secs < 0.3) want.add ("PLAY THE LOUDEST PART OF YOUR SONG");
    if (want.size() != scanLog.size()) scanTypedAt = Time::getMillisecondCounterHiRes();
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
    const int room = r.getHeight() - 236, tall = room - 260;      /* a big screen: BEFORE | AFTER first, then the machines grow */
    return { r.getX() + m * (w + 10), r.getY(), w, jmax (jmin (300, jmax (170, room)), jmin (420, tall)) };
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
    heardBtn.setBounds (row.getWidth() >= 150 ? row.removeFromRight (jmin (240, row.getWidth() - 10)) : Rectangle<int>());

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
        /* the knobs in a row at the bottom of the module, the machine above them */
        const bool flat = isFlat();      /* a low window: the knobs stand beside the machine instead */
        if (flat)
        {
            auto side = a.withTrimmedTop (44).withTrimmedBottom (12).withTrimmedLeft (6).removeFromLeft (jlimit (38, 74, a.getWidth() * 2 / 5));
            const int each = side.getHeight() / jmax (1, mine.size());
            for (auto* k : mine) { auto c = side.removeFromTop (each).withTrimmedTop (14); k->setBounds (c.withSizeKeepingCentre (c.getWidth(), jmin (72, c.getHeight()))); }
        }
        else
        {
            auto fit = [&a] (int n) { return jlimit (38, 78, jmin ((a.getWidth() - 16) / n - 6, (a.getHeight() - 60) * 2 / 5)); };
            const int sz = fit (jmax (1, mine.size()));
            auto row = a.reduced (8, 0).withTrimmedBottom (12).removeFromBottom (fit (1) + 10);
            const int kw = row.getWidth() / jmax (1, mine.size());
            for (int i = 0; i < mine.size(); ++i)
                mine[i]->setBounds (row.withX (row.getX() + i * kw).withWidth (kw).withSizeKeepingCentre (jmin (kw, jmax (sz, 64)), sz + 10));
        }
    }
    for (int m = 0; m < 6; ++m)
    {
        auto v = visArea (m).toNearestInt();
        units[m]->setBounds (v); units[m]->setVisible (v.getHeight() >= 30 && v.getWidth() >= 24);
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
    paintRack (g);
    for (int m = 0; m < 6; ++m)
    {
        auto a = moduleArea (m).toFloat();
        const bool on = mp != nullptr && mp->isActive() && mp->isOn (m);
        const Colour mc = moduleColour (m);
        /* a line of light along the top edge, brighter the harder it works, and the light it throws on the metal */
        const float live = on ? 0.45f + 0.55f * activity[m] : 0.0f; auto edge = a.reduced (13, 0).withHeight (2.0f).translated (0, 2.0f);
        if (on)
        {
            g.setGradientFill (ColourGradient (mc.withAlpha (0.20f * live), a.getCentreX(), a.getY(), mc.withAlpha (0.0f), a.getCentreX(), a.getY() + 46.0f, false)); g.fillRoundedRectangle (a.reduced (2).withHeight (46), 6);
            for (float ex : { 4.0f, 2.0f }) { g.setColour (mc.withAlpha (0.13f * live)); g.fillRoundedRectangle (edge.expanded (ex), ex); }
        }
        g.setColour (on ? mc.interpolatedWith (Colours::white, 0.25f + 0.4f * activity[m]).withAlpha (0.5f + 0.5f * live) : LINE_HI); g.fillRoundedRectangle (edge, 1.0f);
        print (g, moduleNames[m], a.withTrimmedLeft (14).withTrimmedRight (38).withY (a.getY() + 7).withHeight (20), Justification::centredLeft, a.getWidth() < 150 ? 13.0f : 16.0f, on ? mc.interpolatedWith (Colours::white, 0.45f) : DIM);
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
    auto plate = [&g] (Rectangle<float> r) {
        g.setGradientFill (ColourGradient (theme::dark (0xff161c22), r.getX(), r.getY(), theme::dark (0xff090c10), r.getX(), r.getBottom(), false)); g.fillRoundedRectangle (r, 7);
        g.setColour (Colours::white.withAlpha (0.08f)); g.drawRoundedRectangle (r.reduced (0.5f), 7, 1.0f);
    };
    plate (m);
    const float loud = mp->meters.loudness.load(), gr = mp->meters.gainReductionDb.load(), tp = mp->meters.truePeakDb.load(), integ = mp->meters.integrated.load();
    /* three measures: the number, and a ladder of lamps under it */
    auto cols = m.reduced (18, 9);
    const float w = (cols.getWidth() - 2 * 26.0f) / 3;
    const Colour red (0xffff4d5a);
    auto draw = [&] (int i, const String& name, const String& value, Colour c, float v, float mark, bool fromRight, float hotFrom) {
        auto r = cols.withX (cols.getX() + (float) i * (w + 26.0f)).withWidth (w);
        const bool tall = r.getHeight() >= 66;
        auto top = tall ? r.removeFromTop (r.getHeight() - 24) : r;
        print (g, name, top.withTrimmedLeft (tall ? 0.0f : 120.0f), tall ? Justification::centredRight : Justification::centredLeft, 10.5f, DIM);
        glowText (g, value, top, Justification::centredLeft, jlimit (24.0f, 36.0f, top.getHeight() * 0.8f), c);
        if (! tall) return;
        auto well = r.withTrimmedTop (6); g.setColour (Colours::black.withAlpha (0.55f)); g.fillRoundedRectangle (well.expanded (3, 2), 3);
        const int n = jmax (12, (int) (well.getWidth() / 6.0f)); const float sw = well.getWidth() / (float) n;
        for (int k = 0; k < n; ++k)
        {
            const float t = ((float) k + 0.5f) / (float) n, u = fromRight ? 1.0f - t : t; const bool lit = u <= v; const Colour l = u >= hotFrom ? red : c;
            auto seg = Rectangle<float> (well.getX() + (float) k * sw + 0.8f, well.getY() + 2, sw - 1.6f, well.getHeight() - 4);
            if (lit) { g.setColour (l.withAlpha (0.13f)); g.fillRoundedRectangle (seg.expanded (2.4f), 2.4f); }
            const float edge = lit ? jlimit (0.0f, 1.0f, 1.0f - (v - u) * 9.0f) : 0.0f;       /* the newest lamps burn hottest */
            g.setColour (lit ? l.interpolatedWith (Colours::white, 0.12f + 0.55f * edge).withAlpha (0.55f + 0.45f * edge) : l.withAlpha (0.10f)); g.fillRoundedRectangle (seg, 1.0f);
        }
        if (mark >= 0) { const float x = well.getX() + mark * well.getWidth(); g.setColour (Colours::white.withAlpha (0.18f)); g.fillRect (x - 2.5f, well.getY() - 3, 5.0f, well.getHeight() + 6); g.setColour (Colours::white); g.fillRect (x - 0.75f, well.getY() - 3, 1.5f, well.getHeight() + 6); }
    };
    auto pos = [] (float db, float lo, float hi) { return jlimit (0.0f, 1.0f, (db - lo) / (hi - lo)); };
    draw (0, "LOUDNESS (LUFS)  target " + String ((int) target), loud < -60 ? String ("--") : String (loud, 1), std::abs (loud - target) < 1.0f ? GLOW : WARN, pos (loud, -36, -4), pos (target, -36, -4), false, 2.0f);
    draw (1, "TRUE PEAK (dBTP)", tp < -60 ? String ("--") : String (tp, 1), tp > -3.1f ? WARN : GLOW, pos (tp, -36, 0), -1.0f, false, pos (-3.1f, -36, 0));
    draw (2, "LIMITER TAKES OFF (dB)", gr < 0.05f ? String ("0.0") : "-" + String (gr, 1), gr > 6 ? WARN : GLOW, pos (gr, 0, 12), -1.0f, true, 0.5f);

    /* CHECK */
    auto c = checkArea().toFloat();
    if (c.getHeight() >= 60)
    {
        plate (c);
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
            const bool value = l.contains ("HEAVY") || l.contains ("THIN") || l.contains ("DULL") || l.contains ("HARSH") || l.contains ("WIDE -") || l.contains ("WOULD HURT") || l.contains ("SQUASHED");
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
    if (isFlat()) { float left = a.getX(); for (int i = 0; i < knobs.size(); ++i) if (knobModule[i] == m) left = jmax (left, (float) knobs[i]->getRight() + 8.0f); return a.withLeft (left).withTrimmedBottom (14); }
    float top = a.getBottom();
    for (auto* k : knobs) if (! k->getBounds().isEmpty()) top = jmin (top, (float) k->getY() - 18.0f);     /* (all windows end on one line) */
    return a.withBottom (top - 4);
}

/* the metal: a dark, powder-coated case for every machine, bolted down, a deep window for the light */
void MasterPage::paintRack (Graphics& g)
{
    const auto all = moduleArea (0).getUnion (moduleArea (5)).expanded (6);
    if (all.isEmpty()) return;
    const float sc = jlimit (1.0f, 2.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
    if (rackFor != all || ! rack.isValid() || std::abs ((float) rack.getWidth() - (float) all.getWidth() * sc) > 2.0f)
    {
        rackFor = all;
        rack = Image (Image::ARGB, roundToInt ((float) all.getWidth() * sc), roundToInt ((float) all.getHeight() * sc), true, SoftwareImageType());
        Graphics q (rack); q.addTransform (AffineTransform::scale (sc)); q.addTransform (AffineTransform::translation ((float) -all.getX(), (float) -all.getY()));
        for (int m = 0; m < 6; ++m)
        {
            auto a = moduleArea (m).toFloat(); const Colour mc = moduleColour (m); Random rnd (m * 31 + 7);
            for (float e : { 5.0f, 3.0f, 1.5f }) { q.setColour (Colours::black.withAlpha (0.22f)); q.fillRoundedRectangle (a.expanded (e).translated (0, 1.5f), 8 + e); }
            q.setGradientFill (ColourGradient (theme::dark (0xff1c232a), a.getX(), a.getY(), theme::dark (0xff0a0d11), a.getX() + a.getWidth() * 0.35f, a.getBottom(), false)); q.fillRoundedRectangle (a, 7);
            /* the coat: fine grains that catch the lamp, wear at the edges */
            {
                Graphics::ScopedSaveState st (q); Path c; c.addRoundedRectangle (a, 7); q.reduceClipRegion (c);
                for (int i = 0, n = (int) (a.getWidth() * a.getHeight() / 7.0f); i < n; ++i)
                { const float x = a.getX() + rnd.nextFloat() * a.getWidth(), y = a.getY() + rnd.nextFloat() * a.getHeight(); q.setColour ((rnd.nextBool() ? Colours::white : Colours::black).withAlpha (0.015f + 0.05f * rnd.nextFloat())); q.fillRect (x, y, 0.9f, 0.9f); }
                q.setGradientFill (ColourGradient (Colours::white.withAlpha (0.055f), a.getX() + a.getWidth() * 0.2f, a.getY(), Colours::white.withAlpha (0.0f), a.getX() + a.getWidth() * 0.8f, a.getY() + a.getHeight() * 0.5f, true)); q.fillRect (a);
                for (int i = 0; i < 5; ++i) { const float x = a.getX() + rnd.nextFloat() * a.getWidth(), y = a.getY() + rnd.nextFloat() * a.getHeight(), l = 5 + 16 * rnd.nextFloat(), an = rnd.nextFloat() * 3.0f; q.setColour (Colours::white.withAlpha (0.035f)); q.drawLine (x, y, x + l * std::cos (an), y + l * std::sin (an), 0.6f); }
            }
            q.setGradientFill (ColourGradient (Colours::white.withAlpha (0.20f), a.getX(), a.getY(), Colours::white.withAlpha (0.02f), a.getX(), a.getBottom(), false)); q.drawRoundedRectangle (a.reduced (0.5f), 7, 1.0f);
            q.setColour (Colours::black.withAlpha (0.55f)); q.drawRoundedRectangle (a.reduced (1.6f), 6, 1.0f);
            /* the window: a milled edge, then deep black */
            if (units[m]->isVisible())
            {
                auto v = units[m]->getBounds().toFloat();
                q.setGradientFill (ColourGradient (Colours::black.withAlpha (0.9f), v.getX(), v.getY() - 5, theme::dark (0xff39434c), v.getX(), v.getBottom() + 5, false)); q.fillRoundedRectangle (v.expanded (5), 6);
                q.setGradientFill (ColourGradient (theme::dark (0xff0b0e12), v.getX(), v.getY() - 3, theme::dark (0xff1a2026), v.getX(), v.getBottom() + 3, false)); q.fillRoundedRectangle (v.expanded (3.6f), 5);
                q.setColour (mc.withAlpha (0.16f)); q.drawRoundedRectangle (v.expanded (1.5f), 3, 1.0f);
                q.setColour (Colours::black); q.fillRect (v.expanded (0.8f));
            }
            /* four bolts, none at the same angle */
            for (int i = 0; i < 4; ++i)
            {
                const Point<float> c (i % 2 == 0 ? a.getX() + 7.0f : a.getRight() - 7.0f, i < 2 ? a.getY() + 8.0f : a.getBottom() - 8.0f); const float an = rnd.nextFloat() * 3.14f;
                q.setColour (Colours::black.withAlpha (0.6f)); q.fillEllipse (Rectangle<float> (7.5f, 7.5f).withCentre (c.translated (0.4f, 0.7f)));
                q.setGradientFill (ColourGradient (Colour (0xff59636c), c.x - 2.5f, c.y - 2.5f, Colour (0xff181d22), c.x + 2.5f, c.y + 2.5f, false)); q.fillEllipse (Rectangle<float> (6.0f, 6.0f).withCentre (c));
                q.setColour (Colours::black.withAlpha (0.8f)); q.drawLine (c.x - 2.1f * std::cos (an), c.y - 2.1f * std::sin (an), c.x + 2.1f * std::cos (an), c.y + 2.1f * std::sin (an), 1.0f);
            }
        }
        rack = NativeImageType().convert (rack);
    }
    g.setImageResamplingQuality (Graphics::highResamplingQuality);
    g.drawImage (rack, all.toFloat());
}
