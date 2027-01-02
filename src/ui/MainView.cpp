#include <map>
/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
#include "Views.h"
#include "GainWindow.h"
#include "InstrumentIcons.h"
#include "FloatPanel.h"
#include "FourAmView.h"
#include "CommandPalette.h"
#include "ExternalMenus.h"
#include "BugReport.h"
#include "CyberAlert.h"
#include "../PluginScan.h"
#include "../SayDo.h"

/* the window has just opened: its neon strikes - off, a few stutters, then steady */
void MainView::strike()
{
    struct Strike : Timer
    {
        explicit Strike (MainView& m) : v (m) { theme::ignite() = 0.05f; startTimerHz (40); }
        ~Strike() override { theme::ignite() = 1.0f; }
        void timerCallback() override
        {
            const double t = Time::getMillisecondCounterHiRes() - start;
            theme::ignite() = t > 700.0 ? 1.0f : (Random::getSystemRandom().nextFloat() < 0.35f ? 0.05f : (float) jlimit (0.2, 1.0, t / 700.0));
            if (t > 700.0) stopTimer();
            v.repaint();
        }
        MainView& v; const double start = Time::getMillisecondCounterHiRes();
    };
    if (! theme::calm()) striking = std::make_unique<Strike> (*this);
}

MainView::MainView (te::Engine& e) : session (e), engine (e), top (session), beat (session, *this), track (session, *this), mix (session, *this), rig (session), live (session)
{
    draw4am();
    addAndMakeVisible (top); addAndMakeVisible (top.dock); addAndMakeVisible (track.toolStrip());
    track.onQuantize = [this] { quantizeHere(); };
    addAndMakeVisible (help);
    addAndMakeVisible (bugBtn);
    bugBtn.textHeight = 10.5f; bugBtn.light = theme::REC;
    bugBtn.onClick = [this] { reportBug(); };
    top.onQuantize = [this] { quantizeHere(); };
    addAndMakeVisible (phoneBtn); phoneBtn.textHeight = 10.5f; for (auto* b : { &phoneBtn, &bugBtn }) { b->flat = true; b->setRepaintsOnMouseActivity (true); }
    phoneBtn.isOn = [this] { return phoneLink != nullptr && phoneLink->phones() > 0; };
    phoneBtn.onClick = [this] { openPhone(); };
    phoneBtn.setTooltip ("PHONE LINK: your phone as the mixer, LIVE, knobs, keys and REC button of D4WN, or as its big screen. Scan a code, no app needed");
    bugBtn.setTooltip ("Report a bug or an idea: goes straight to the SWTD Discord, no login");
    addChildComponent (chordBar);
    addAndMakeVisible (inspector);
    inspectorShown = session.uiSetting ("inspector", 1) != 0;
    addAndMakeVisible (fold);
    top.zoneHere = [this] (int z) { return z == 0 ? top.view != 2 && top.view != 3 : top.view == 1; };      /* (MIX is one big room) */
    top.zoneShown = [this] (int z) { return z == 0 ? inspectorShown : z == 1 ? track.lowerTab() >= 0 : track.zoneShown(); };
    top.onZone = [this] (int z) { toggleZone (z); };
    track.onSide = [this] { top.zonesChanged(); };
    inspector.view = [this] { 
        auto* sel = session.selectedTrack();
        return top.view == 1 && (track.lowerTab() == TrackView::drumsT || (track.beatShown() && sel != nullptr && session.isRack (*sel))) ? 0 : top.view; };   /* a drum in the hand: the inspector edits its lane */
    inspector.setView = [this] (int v) { setView (v); };
    inspector.openSlicer = [this] (const File& f) { SliceDialog::open (session, f); };
    auto addFx = [this] {
        auto* t = inspector.deviceTrack();
        if (t == nullptr) return;
        showEffectMenu ([this, t] (const PluginDescription& d) { openNew (session.addEffect (*t, d)); });
    };
    inspector.onAddEffect = addFx;
    inspector.onEditKit = [this] {
        /* the KIT's big panel in the lower zone (PLUGIN tab) - the inspector stays free for D4WN */
        if (auto* k = session.kit()) { if (top.view == 2) setView (1); openPluginWindow (*k); }
        else setView (0);
    };
    /* plugins dock: the beat's instrument in BEAT's plugin view, every other one in TRACK's lower zone */
    installPluginSpaceHook ([this] { session.togglePlay(); top.repaint(); });
    floatPluginHook() = [this] (te::Plugin* p) { floatPlugin (p); };
    floatFrontHook() = [this] (te::Plugin& p) { for (auto* f : floats) if (f->shown() == &p) { f->toFront (false); track.isElsewhere (p); return true; }
        /* a plain window of its own stays one too: a click on its track took it back into D4WN, the window was gone (#562) */
        if (p.windowState != nullptr && p.windowState->isWindowShowing()) { p.showWindowExplicitly(); track.isElsewhere (p); return true; }
        return false; };
    mainPeerHook() = [this] { return getPeer(); };
    windowGoneHook() = [this] (te::Plugin& p) { for (auto* f : floats) if (f->shown() == &p) return; track.isBack (p); };
    session.beforeSongGoes = [this] { floats.clear(); gainWin.reset(); };
    session.openGain = [this] { openGainWindow(); };
    DockedPlugin::covered() = [this] { return newTrack != nullptr || templateCard != nullptr || phoneCard != nullptr || palette != nullptr || startCard != nullptr; };
    keysPoll = std::make_unique<KeysPoll> (*this);
    keysPoll->startTimerHz (100);
    {   /* and the second way (see pollPluginSpace) */
        struct SpacePoll : Timer { void timerCallback() override { pollPluginSpace(); } };
        static SpacePoll poll;
        poll.startTimerHz (60);
    }
    {
        PhoneLink::Live l; l.scenes = LiveView::phoneScenes;
        l.state = [this] (te::AudioTrack& t, int sc) { return live.phoneState (t, sc); }; l.name = [this] (te::AudioTrack& t, int sc) { return live.phoneName (t, sc); };
        l.press = [this] (te::AudioTrack& t, int sc) { live.phonePress (t, sc); }; l.stop = [this] (te::AudioTrack& t) { live.phoneStop (t); };
        l.scene = [this] (int sc) { live.phoneScene (sc); }; l.stopAll = [this] { live.phoneStopAll(); }; l.playing = [this] { return live.phonePlaying(); };
        phoneLink = std::make_unique<PhoneLink> (session, l);
        phoneLink->onChange = [this] { phoneBtn.repaint(); if (phoneCard) phoneCard->look(); };
        session.beforeSongChange.push_back ([this] { if (phoneLink) phoneLink->songGoes(); track.crateView().songGoes(); });
    }
    session.beforeSongChange.push_back ([this] { track.closePlugin(); beat.setPluginMode (false); inspector.forget(); });
    pluginDock() = [this] (te::Plugin& p) {
        if (top.view == 2) return false;   /* in the MIX room a plugin opens in its own window: the room stays */
        if (! track.showPlugin (p)) return false;
        if (top.view != 1) setView (1);   /* in BEAT it opens under the steps */
        return true;
    };
    inspector.openPlugin = [this] { return top.view == 1 ? track.openPlugin() : nullptr; };
    inspector.deviceTrack = [this]() -> te::AudioTrack* { return track.lowerTab() == TrackView::drumsT && session.beatTrack() != nullptr ? session.beatTrack() : session.selectedTrack(); };
    addChildComponent (track);
    beat.embed();
    track.adopt (beat, mix);
    track.beatGrid().onEditNotes = [this] { track.setLower (TrackView::editT); };
    track.beatGrid().onOpenDrums = [this] { track.setLower (TrackView::drumsT); };
    addChildComponent (mixRoom);
    addChildComponent (rig);
    addChildComponent (live);
    top.onView = [this] (int v) { setView (v); };
    neon.tick = [this] {
        if (! isShowing()) return;
        if (++lightTicks >= 20)   /* once a second: is there room for the show? */
        {
            lightTicks = 0;
            const double at = Time::getMillisecondCounterHiRes() * 0.001, busy = light::threadSeconds();
            const double drawing = lightAt > 0 && at > lightAt ? (busy - lightBusy) / (at - lightAt) : 0.0;
            lightAt = at; lightBusy = busy;
            const bool want = light::mode() == light::always || (light::mode() == light::automatic && judge ((double) engine.getDeviceManager().getCpuUsage(), drawing));
            if (want != light::now())
            {
                light::now() = want;
                if (light::mode() == light::automatic && want && ! lightSaid) { lightSaid = true; session.say ("The sound needs the processor: light graphics for now (SETUP > LOOK)"); }
                for (auto* c : CapButton::all()) if (c->isShowing()) c->repaint();
            }
        }
        if (light::now() && theme::flickerSeed() == 0) { if (theme::breath() != 0.35f) { theme::breath() = 0.35f; top.repaint(); for (auto* c : CapButton::all()) if (c->isShowing() && c->lit()) c->repaint(); }
            for (auto* c : CapButton::all()) if (c->isShowing()) if (const bool l = c->lit(); l != c->litBefore) { c->litBefore = l; c->repaint(); }
            return; }
        static bool odd = false;
        odd = ! odd;
        if (odd && theme::flickerSeed() == 0 && ! session.edit->getTransport().isPlaying()) return;   /* the slow breathing at rest needs only half the pictures */
        const double now = Time::getMillisecondCounterHiRes();
        /* on the beat while playing (a soft throb that fades over the beat), slow breathing at rest */
        float b;
        if (session.edit->getTransport().isPlaying())
        {
            const double ph = session.beatsNow() - std::floor (session.beatsNow());
            b = (float) std::exp (-ph * 4.0);
        }
        else b = 0.5f + 0.5f * (float) std::sin (now * 0.001 * MathConstants<double>::twoPi / 4.5);
        if (theme::calm()) b = 0.5f;   /* CALM LIGHTS: nothing breathes, nothing flickers */
        const float old = theme::breath();
        theme::breath() = b;
        /* now and then one lit tube flickers for a moment, like an old neon sign */
        if (nextFlicker == 0) nextFlicker = now + 15000.0;
        if (now >= nextFlicker && theme::flickerSeed() == 0 && ! theme::calm())
        {
            Array<CapButton*> lit;
            for (auto* c : CapButton::all()) if (c->isShowing() && c->lit()) lit.add (c);
            if (! lit.isEmpty()) { theme::flickerSeed() = lit[Random::getSystemRandom().nextInt (lit.size())]->seed(); flickerEnd = now + 450.0; }
            nextFlicker = now + 20000.0 + Random::getSystemRandom().nextFloat() * 40000.0;
        }
        if (theme::flickerSeed() != 0)
        {
            if (now > flickerEnd) { theme::flickerSeed() = 0; theme::flickerLevel() = 1.0f; }
            else theme::flickerLevel() = Random::getSystemRandom().nextFloat() < 0.45f ? 0.35f + 0.2f * Random::getSystemRandom().nextFloat() : 1.0f;
        }
        /* a button that went on or off by itself (CLICK during PRE, REC after the count-in): repaint it whole, or the
           bottom strip repainted below keeps the new state and the rest the old one (half a light) */
        for (auto* c : CapButton::all())
            if (! c->isShowing()) continue;   /* a hidden button's light may ask about something already gone */
            else if (const bool l = c->lit(); l != c->litBefore) { c->litBefore = l; c->repaint(); }
        if (std::abs (b - old) < 0.004f && theme::flickerSeed() == 0) return;
        for (auto* c : CapButton::all()) if (c->isShowing() && c->lit()) c->repaint();
        top.repaint (0, 0, 220, top.getHeight());
        top.repaint (0, top.getHeight() - 20, top.getWidth(), 20);
    };
    neon.startTimerHz (20);
    top.lit = [this] (int v) {
        if (v == 0) return top.view == 1 && track.beatShown();
        if (v == 2) return top.view == 2;
        if (v == 1) return top.view == 1 && ! track.beatShown();
        return top.view == v; };
    top.onPlugins = [this] { scanPlugins(); };
    top.onOpenPlugin = [this] { openPluginFile(); };
    top.onSetup = [this] { openSetup(); };
    setupui::rememberStart();
    top.onBug = [this] { reportBug(); };
    top.onChords = [this] { toggleChords(); };
    top.chordsShown = [this] { return top.view == 1 && track.lowerTab() == TrackView::chordsT; };
    top.onSave = [this] { saveSong (false); };
    top.onSaveAs = [this] { saveSong (true); };
    top.onPack = [this] (bool presets) { packDialog (presets); };
    top.onTemplate = [this] { askTemplate(); };
    top.onExport = [this] (bool stems) { exportDialog (stems); };
    top.onRestore = [this] (const File& v) { whenSaved ([this, v] { session.restoreVersion (v); }); };
    top.onOpen = [this] { whenSaved ([this] {
        chooser = std::make_unique<FileChooser> ("Open a song", Session::songsFolder(), "*.d4wn;*.d4wnpack");
        chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [this] (const FileChooser& f) {
            if (f.getResult().existsAsFile()) session.load (f.getResult());
        });
    }); };
    top.onMode = [this] { session.setMode (session.pro() ? Session::Mode::beginner : Session::Mode::pro); applyMode(); };
    top.onNew = [this] { whenSaved ([this] { session.newSong(); askMode(); }); };
    autosaver = std::make_unique<Autosave> (session);
    hostKeys() = [this] (const KeyPress& k) { return keyPressed (k); };
    surfaceTimer = std::make_unique<SurfaceTimer> (session);
    setWantsKeyboardFocus (true);
    setView (1);   /* the song first: TRACK, with the mixer at the bottom */
    track.setLower (TrackView::mixT);
    applyMode();
    lookForSwtd();
    folderWatch = std::make_unique<FolderWatch> (*this);
    cardWatch = std::make_unique<CardWatch> (*this);
    findPluginsHook() = [sp = Component::SafePointer<MainView> (this)] { if (sp != nullptr) sp->scanPlugins(); };
    session.readCards();
    offerTour();
    const auto cmd = JUCEApplicationBase::getCommandLineParameters();
    if (! cmd.contains ("--shot") && ! cmd.contains ("--export") && ! cmd.contains ("--render"))
        afterOpening (2500, [sp = Component::SafePointer<MainView> (this)] { if (sp != nullptr) sp->offerCrashReport(); });
}

static FileSearchPath swtdFolders()
{
    FileSearchPath p;
   #if JUCE_WINDOWS
    /* P0RT4L's folder: SWTD PLUGINS since P0RT4L 2.1 (with SYNTHS, DRUMS, FX, TOOLS inside since 2.4), SWTDR34MZ before */
    for (auto* name : { "SWTD PLUGINS", "SWTDR34MZ" })
    {
        p.add (File::getSpecialLocation (File::globalApplicationsDirectory).getChildFile ("Common Files/VST3").getChildFile (name));
        p.add (File::getSpecialLocation (File::windowsLocalAppData).getChildFile ("Programs/Common/VST3").getChildFile (name));
    }
   #elif JUCE_MAC
    p.add (File ("~/Library/Audio/Plug-Ins/VST3/SWTDR34MZ"));
    p.add (File ("/Library/Audio/Plug-Ins/VST3/SWTDR34MZ"));
   #else
    p.add (File ("~/.vst3/SWTDR34MZ"));
   #endif
    p.removeNonExistentPaths();
    return p;
}

/* the SWTD plugins, by file name: so they are found wherever in the VST3 folder they were put (no other plugin is touched) */
static bool looksSwtd (const File& f)
{
    static const char* names[] = { "HERZRASEN", "DRUMFRUIT", "HEXENKESSEL", "T000R", "FRANZB", "COLLAPSE", "HD-0815", "PILSNER", "DAMPF", "DAUERWELLE",
        "PROBLEM", "TREEGONE", "SUPERLOVA", "PIPAPO", "PEEK", "HERRIN", "ULIS", "SUEDPOL", "SÜDPOL", "HOLZWEG", "U-BOOT", "SAUNA", "JEIN", "JD-NEIN",
        "DR34MLESS", "SCHULTZ", "KIRRE", "MATRATZE", "SUPER-GEMEIN", "SUPER GEMEIN", "YR-1998", "UNFASSBAR", "OASE", "OBERB", "KONSEQUENT", "DURST",
        "SCH1T", "HARTERMIST", "CRUISE", "HOLYMOLY", "SOLARIUM", "REEVES", "FIKH", "F1VE", "FAKE5", "FR4NKY", "DROHNE", "DOPPELKOPF", "BA-55", "TIMEZONE",
        "SCHALL", "STR34M1X", "PUMP3", "V0LN4", "V0LT", "CL0N3", "M1CR0", "R3PL1C4", "T0X1C", "DRECKSCHLEUDER", "MIKROWELLE", "H4ND", "SWTD" };
    const auto n = f.getFileNameWithoutExtension().toUpperCase();
    for (auto* w : names) if (n.contains (w)) return true;
    if (card::fileOf (f.getFullPathName()).existsAsFile()) return true;
    /* every newer one says who made it (a Mac .pkg puts them loose into the VST3 folder, and this list was never complete) */
    return f.isDirectory() && f.getChildFile ("Contents/Resources/moduleinfo.json").loadFileAsString().containsIgnoreCase ("\"swtdr34mz");
}

static Array<File> vst3Roots()
{
    Array<File> roots;
   #if JUCE_WINDOWS
    roots.add (File::getSpecialLocation (File::globalApplicationsDirectory).getChildFile ("Common Files/VST3"));
    roots.add (File::getSpecialLocation (File::windowsLocalAppData).getChildFile ("Programs/Common/VST3"));
   #elif JUCE_MAC
    roots.add (File ("~/Library/Audio/Plug-Ins/VST3"));
    roots.add (File ("/Library/Audio/Plug-Ins/VST3"));
   #else
    roots.add (File ("~/.vst3"));
    roots.add (File ("/usr/lib/vst3"));
    roots.add (File ("/usr/local/lib/vst3"));
   #endif
    return roots;
}

/* what a search left unfinished, and which skipped plugins had their second look */
static File scanPedal()  { return Session::songsFolder().getChildFile ("plugin-scan.crash"); }
static File scanRecord() { return d4wnHome().getChildFile ("plugin-second-look.txt"); }

StringArray MainView::swtdFiles()
{
    StringArray out;
    std::function<void (const File&, int)> look = [&] (const File& dir, int down)
    {
        for (auto& f : dir.findChildFiles (File::findFilesAndDirectories, false))
            if (f.hasFileExtension ("vst3")) out.add (f.getFullPathName());
            else if (down > 0 && f.isDirectory()) look (f, down - 1);
    };
    for (auto& r : vst3Roots()) if (r.isDirectory()) look (r, 2);   /* VST3 / SWTD PLUGINS / SYNTHS */
    return out;
}

void MainView::lookForSwtd()
{
    swtdScan = std::make_unique<SwtdScan> (engine);
    swtdScan->onDone = [this] (int n) { session.ensureMastering(); session.readCards(); session.changed(); Logger::writeToLog ("SWTD plugins found: " + String (n)); };
}

void MainView::FolderWatch::timerCallback()
{
    if (! primed) { seen = swtdFiles(); primed = true; }
    const bool now = Process::isForegroundProcess();
    if (now && ! front) check = true;
    front = now;
    /* (looking at a plugin holds the window up for a moment: not while the song plays or records) */
    if (! check || main.swtdScan == nullptr || main.swtdScan->isTimerRunning() || main.session.edit->getTransport().isPlaying()) return;
    check = false;
    const auto files = swtdFiles();
    bool more = false;
    for (auto& f : files) more |= ! seen.contains (f);
    seen = files;
    if (more) main.lookForSwtd();
    else main.session.readCards();   /* an update from P0RT4L: the same file, maybe another card */
}

MainView::CardWatch::CardWatch (MainView& m) : main (m) { main.engine.getPluginManager().knownPluginList.addChangeListener (this); }
MainView::CardWatch::~CardWatch() { main.engine.getPluginManager().knownPluginList.removeChangeListener (this); }

void MainView::CardWatch::timerCallback()
{
    const bool news = main.session.readCards();
    if (round == 0 && ! news) main.session.changed();      /* the shelf shows what is new, card or not */
    static const int next[] = { 2000, 5000, 15000 };
    if (round < 3) startTimer (next[round++]); else stopTimer();
}

static Array<File> looseSwtdPlugins()
{
    const auto roots = vst3Roots();
    Array<File> out;
    for (auto& r : roots)
        if (r.isDirectory())
        {
            /* only the plugins themselves: in the folder, or one folder down (SWTDR34MZ, a maker's folder) - never the file inside a .vst3 bundle */
            Array<File> cand = r.findChildFiles (File::findFilesAndDirectories, false, "*.vst3");
            for (auto& sub : r.findChildFiles (File::findDirectories, false))
                if (! sub.hasFileExtension ("vst3")) cand.addArray (sub.findChildFiles (File::findFilesAndDirectories, false, "*.vst3"));
            for (auto& f : cand)
                if (looksSwtd (f) || f.getParentDirectory().getFileName().toUpperCase().contains ("SWTD")) out.addIfNotAlreadyThere (f);
        }
    return out;
}

MainView::SwtdScan::SwtdScan (te::Engine& e) : engine (e)
{
    {
        auto& kl = engine.getPluginManager().knownPluginList;
        StringArray bundles;                 /* (the bundles the list already has, by their path) */
        for (auto& d : kl.getTypes())
            bundles.add (d.fileOrIdentifier.replaceCharacter ('\\', '/').toLowerCase());
        for (auto& d : kl.getTypes())
        {
            const auto p = d.fileOrIdentifier.replaceCharacter ('\\', '/').toLowerCase();
            const int i = p.indexOf (".vst3/");
            /* the file inside a bundle: the bundle itself is the plugin - but only dropped when the list has the bundle
               too. Some makers (Steinberg) are only ever listed by the inner file; dropping those meant a new scan at
               every start */
            if (i >= 0 && i + 6 < p.length() && bundles.contains (p.substring (0, i + 5))) kl.removeType (d);
        }
    }
    /* a plugin that is no longer where it was found (P0RT4L moved it, or it was removed) out of the list - else
       D4WN tried to open it at the old place and nothing opened */
    {
        auto& kl = engine.getPluginManager().knownPluginList;
        for (auto& d : kl.getTypes())
        {
            const File f (d.fileOrIdentifier);
            if (File::isAbsolutePath (d.fileOrIdentifier) && ! d.fileOrIdentifier.startsWith ("/fake/") && ! f.exists())
                kl.removeType (d);
        }
    }
    if (const int n = pluginscan::secondChance (engine.getPluginManager().knownPluginList, scanPedal(), scanRecord(), DAW_VERSION); n > 0)
        Logger::writeToLog ("Plugin search: " + String (n) + " skipped before, looked at once more");
    /* the loose ones first, file by file; P0RT4L's folders (all the way down) after them */
    StringArray known;
    for (auto& d : engine.getPluginManager().knownPluginList.getTypes()) known.add (d.fileOrIdentifier);
    for (auto& f : looseSwtdPlugins())
        if (! known.contains (f.getFullPathName())) files.add (f);
    auto folders = swtdFolders();
    auto& pm = engine.getPluginManager();
    for (auto* f : pm.pluginFormatManager.getFormats())
        if (f->getName() == "VST3" && folders.getNumPaths() > 0)
            scanner = std::make_unique<PluginDirectoryScanner> (pm.knownPluginList, *f, folders, true,
                                                                scanPedal(), false);
    if (scanner != nullptr || ! files.isEmpty()) startTimer (1500);
}

void MainView::SwtdScan::timerCallback()
{
    startTimer (40);
    if (! files.isEmpty())
    {
        auto& pm = engine.getPluginManager();
        const auto f = files.removeAndReturn (0);
        OwnedArray<PluginDescription> got;
        for (auto* fmt : pm.pluginFormatManager.getFormats())
            if (fmt->getName() == "VST3") pm.knownPluginList.scanAndAddFile (f.getFullPathName(), true, got, *fmt);
        found += got.size();
        return;
    }
    String name;
    if (scanner != nullptr && scanner->scanNextFile (true, name)) { ++found; return; }
    stopTimer();
    int n = 0;
    for (auto& d : engine.getPluginManager().knownPluginList.getTypes()) if (Session::isSwtd (d)) ++n;
    if (onDone) onDone (n);
}

/* a new song starts with one screen, like GarageBand: what do you want to make, and how much do you want to see.
   D4WN builds the tracks for it and shows only the workspaces that belong to it. */
class StartCard : public Component
{
    static constexpr int kTiles = 4;   /* HARDWARE (DAWless) comes back with the RIG workspace */
public:
    /* like Cubase's hub: EMPTY on top, the templates on the left, the last songs on the right */
    explicit StartCard (MainView& m) : main (m)
    {
        for (auto& f : Session::recentSongs()) if (recent.size() < 5) recent.add (f);
        addAndMakeVisible (start);
        start.textHeight = 16.0f;
        start.isOn = [this] { return chosen != 0; };
        start.onClick = [this] { go(); };
        addAndMakeVisible (openBtn);
        openBtn.textHeight = 12.0f;
        /* where the new song goes and what it is called (like Cubase) */
        addAndMakeVisible (locDefault); addAndMakeVisible (locOther); addAndMakeVisible (quitBtn);
        for (auto* b : { &locDefault, &locOther, &quitBtn }) b->textHeight = 11.0f;
        locDefault.isOn = [this] { return useDefault; };
        locOther.isOn = [this] { return ! useDefault; };
        locDefault.onClick = [this] { useDefault = true; repaint(); };
        locDefault.setTooltip (Session::songsFolder().getFullPathName() + " - change it in SETUP > SONGS");
        locOther.onClick = [this] {
            chooser = std::make_unique<FileChooser> ("Where should the song go?", otherDir.isDirectory() ? otherDir : Session::songsFolder());
            chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectDirectories, [this] (const FileChooser& f) {
                if (f.getResult().isDirectory()) { otherDir = f.getResult(); useDefault = false; repaint(); } });
        };
        quitBtn.onClick = [] { JUCEApplication::getInstance()->systemRequestedQuit(); };
        addAndMakeVisible (nameEd);
        nameEd.setFont (theme::font (14.0f));
        nameEd.setText ("Song " + Time::getCurrentTime().formatted ("%Y-%m-%d %H-%M"), false);
        nameEd.setColour (TextEditor::backgroundColourId, theme::dark (0xff0b0c0f));
        nameEd.setColour (TextEditor::outlineColourId, theme::LINE_HI);
        nameEd.setColour (TextEditor::textColourId, theme::TEXT);
        nameEd.setJustification (Justification::centredLeft);
        static const char* names[3] = { "DISCORD", "HOMEPAGE", "KO-FI" };
        static const char* urls[3] = { "https://discord.gg/QEp8KqBcdG", "https://swtdr34mz-afk.github.io", "https://ko-fi.com/swtdr34mz" };
        for (int i = 0; i < 3; ++i)
        {
            community[i].text = names[i];
            community[i].textHeight = 11.0f;
            addAndMakeVisible (community[i]);
            community[i].onClick = [i] { URL (urls[i]).launchInDefaultBrowser(); };
        }
        for (auto* b : { &tabBasic, &tabMine }) { addAndMakeVisible (*b); b->textHeight = 11.0f; }
        tabBasic.isOn = [this] { return ! mine; };  tabBasic.onClick = [this] { showMine (false); };
        tabMine.isOn = [this] { return mine; };     tabMine.onClick = [this] { showMine (true); };
        tabMine.setTooltip ("Your own templates: FILE > Save as template");
        readMine();
        mine = main.session.uiSetting ("startMine", 0) != 0 && ! own.empty();
        start.setVisible (! mine);
        openBtn.onClick = [this] {
            chooser = std::make_unique<FileChooser> ("Open a song", Session::songsFolder(), "*.d4wn;*.d4wnpack");
            chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [this] (const FileChooser& f) {
                if (f.getResult().existsAsFile()) openSong (f.getResult()); });
        };
    }

    void paint (Graphics& g) override
    {
        using namespace theme;
        g.fillAll (Colour (0xe8040506));
        auto c = cardArea().toFloat();
        g.setColour (COAT);
        g.fillPath (chamfer (c, 16));
        dawnLine (g, c.withHeight (2).withTrimmedRight (16));
        g.setColour (LINE_HI);
        g.strokePath (chamfer (c.reduced (0.5f), 16), PathStrokeType (1.0f));

        /* EMPTY */
        auto e = emptyArea().toFloat();
        const bool eh = hover == 100;
        g.setColour (eh ? GLOW.withAlpha (0.12f) : theme::dark (0xff0b0c0f));
        g.fillPath (chamfer (e, 10));
        g.setColour (eh ? GLOW : LINE_HI);
        g.strokePath (chamfer (e.reduced (0.5f), 10), PathStrokeType (eh ? 1.6f : 1.0f));
        auto f = mono (17.0f); f.setExtraKerningFactor (0.08f);
        g.setFont (f); g.setColour (TEXT);
        g.drawText ("EMPTY", e.reduced (14, 6).withHeight (24), Justification::centredLeft);
        print (g, "start from zero - no tracks", e.reduced (14, 6).withTrimmedTop (24), Justification::centredLeft, 10.5f, DIM);

        /* the header: the name, big, and what it stands for */
        {
            auto hd = inner().toFloat().withHeight (70);
            auto big = mono (46.0f); big.setExtraKerningFactor (0.32f);
            g.setFont (big);
            g.setColour (GLOW.withAlpha (0.18f));
            for (int k = 1; k <= 3; ++k) g.drawText ("D4WN", hd.translated (0, (float) k * 0.6f).expanded ((float) k, 0), Justification::centredLeft);
            g.setColour (TEXT);
            g.drawText ("D4WN", hd, Justification::centredLeft);
            print (g, "DARK 4NGEL.  WIRED.  NEURAL.", hd.withTrimmedLeft (250).withTrimmedTop (16).withHeight (22), Justification::centredLeft, 13.0f, GLOW);
            print (g, "your studio - pick a start, or open a song", hd.withTrimmedLeft (250).withTrimmedTop (38).withHeight (18), Justification::centredLeft, 11.5f, DIM);
        }
        /* TEMPLATES */
        auto lt = leftArea().toFloat();
        print (g, "TEMPLATES", lt.withHeight (18), Justification::centredLeft, 11.0f, DIM);
        print (g, mine ? (own.empty() ? String() : (int) own.size() > kMine ? String (firstMine + 1) + " - " + String (jmin ((int) own.size(), firstMine + kMine)) + " of " + String (own.size()) + ", scroll for more" : String ("a click starts a new song"))
                       : String ("pick one or more"),
               lt.withHeight (18).withTrimmedLeft ((float) (tabMine.getRight() - leftArea().getX() + 14)), Justification::centredLeft, 11.0f, DIM.withAlpha (0.7f));
        if (mine) paintMine (g);
        else for (int i = 0; i < kTiles; ++i) tile (g, i);
        recordTile (g);
        auto lv = levelRow().toFloat();
        for (int i = 0; i < 2; ++i)
        {
            auto r = levelBtn (i).toFloat();
            const bool on = (i == 1) == pro;
            cap (g, r, on ? 0.85f : 0.0f, (uint32) (520 + i));
            print (g, i == 0 ? "BEGINNER" : "PRO", r.reduced (8, 0), Justification::centred, 12.5f, on ? theme::dark (0xff050607) : TEXT);
        }
        ignoreUnused (lv);
        print (g, "COMMUNITY", communityRow().toFloat().translated (0, -20).withHeight (16), Justification::centredLeft, 11.0f, DIM);
        print (g, "show your sounds, report bugs, buy me a coffee", communityRow().toFloat().translated (0, -20).withHeight (16).withTrimmedLeft (110), Justification::centredLeft, 11.0f, DIM.withAlpha (0.7f));
        {
            auto br = bottomRight().toFloat();
            print (g, "SAVE NEW SONG IN", br.withHeight (16).translated (0, -20), Justification::centredLeft, 11.0f, DIM);
            print (g, songDir().getFullPathName(), Rectangle<float> (br.getX(), br.getY() + 32, br.getWidth(), 18), Justification::centredLeft, 10.5f, TEXT.withAlpha (0.75f));
            print (g, "PROJECT NAME", Rectangle<float> (br.getX(), (float) nameEd.getY(), 104, (float) nameEd.getHeight()), Justification::centredLeft, 11.0f, DIM);
        }

        /* RECENT */
        auto rt = rightArea().toFloat();
        g.setColour (LINE);
        g.drawVerticalLine ((int) rt.getX() - 16, rt.getY(), rt.getBottom());
        print (g, "PROJECTS", rt.withHeight (18), Justification::centredLeft, 11.0f, DIM);
        if (recent.isEmpty())
            print (g, "Your last five songs will be here.", rt.withTrimmedTop (30 + 52).withHeight (40), Justification::topLeft, 12.5f, DIM, 2);
        for (int i = 0; i < recent.size(); ++i)
        {
            auto r = recentRow (i).toFloat();
            const bool h = hover == 200 + i;
            g.setColour (h ? GLOW.withAlpha (0.10f) : theme::dark (0xff0b0c0f));
            g.fillPath (chamfer (r, 8));
            g.setColour (h ? GLOW : LINE);
            g.strokePath (chamfer (r.reduced (0.5f), 8), PathStrokeType (1.0f));
            const auto& file = recent.getReference (i);
            print (g, file.getFileNameWithoutExtension().toUpperCase(), r.reduced (14, 4).withHeight (20), Justification::centredLeft, 13.5f, TEXT);
            print (g, file.getLastModificationTime().formatted ("%d.%m.%Y  %H:%M") + "   " + file.getParentDirectory().getFileName(),
                   r.reduced (14, 4).withTrimmedTop (20).withTrimmedRight (30), Justification::centredLeft, 10.0f, DIM);
            if (h)
            {
                /* the X: off this list (the song stays on disk); right-click: more */
                auto x = removeBox (i).toFloat();
                const bool on = removeHover == i;
                g.setColour (on ? theme::REC : DIM);
                const float k = 4.5f;
                g.drawLine (x.getCentreX() - k, x.getCentreY() - k, x.getCentreX() + k, x.getCentreY() + k, 1.6f);
                g.drawLine (x.getCentreX() - k, x.getCentreY() + k, x.getCentreX() + k, x.getCentreY() - k, 1.6f);
            }
        }
    }

    void resized() override
    {
        auto lv = levelRow();
        start.setBounds (lv.removeFromRight (200));
        auto tabs = leftArea().withHeight (22).translated (0, -2).withTrimmedLeft (92);
        tabBasic.setBounds (tabs.removeFromLeft (76)); tabs.removeFromLeft (6); tabMine.setBounds (tabs.removeFromLeft (92));
        auto cm = communityRow();
        const int cw = (cm.getWidth() - 16) / 3;
        for (auto& b : community) { b.setBounds (cm.removeFromLeft (cw)); cm.removeFromLeft (8); }
        auto rt = bottomRight();
        auto btns = rt.removeFromBottom (36);
        const int bw = (btns.getWidth() - 8) / 2;
        openBtn.setBounds (btns.removeFromLeft (bw)); btns.removeFromLeft (8); quitBtn.setBounds (btns);
        rt.removeFromBottom (12);
        nameEd.setBounds (rt.removeFromBottom (32).withTrimmedLeft (110));
        rt.removeFromBottom (24);
        auto loc = rt.removeFromBottom (30);
        locDefault.setBounds (loc.removeFromLeft ((loc.getWidth() - 8) / 2)); loc.removeFromLeft (8); locOther.setBounds (loc);
    }

    void mouseMove (const MouseEvent& e) override
    {
        int h = -1;
        if (emptyArea().contains (e.getPosition())) h = 100;
        if (recordArea().contains (e.getPosition())) h = 101;
        if (const int k = mineAt (e.getPosition()); k >= 0) h = 300 + k;
        for (int i = 0; i < recent.size(); ++i) if (recentRow (i).contains (e.getPosition())) h = 200 + i;
        int rh = -1;
        for (int i = 0; i < recent.size(); ++i) if (removeBox (i).contains (e.getPosition())) rh = i;
        if (h != hover || rh != removeHover) { hover = h; removeHover = rh; repaint(); }
    }
    void mouseExit (const MouseEvent&) override { if (hover != -1) { hover = -1; repaint(); } }
    void mouseWheelMove (const MouseEvent&, const MouseWheelDetails& w) override
    {
        if (! mine || (int) own.size() <= kMine || w.deltaY == 0.0f) return;
        firstMine = jlimit (0, ((int) own.size() - kMine + 1) / 2 * 2, firstMine + (w.deltaY < 0 ? 2 : -2));
        hover = -1; repaint();
    }

    void mouseDown (const MouseEvent& e) override
    {
        if (emptyArea().contains (e.getPosition())) { empty(); return; }
        if (recordArea().contains (e.getPosition())) { recordSynth(); return; }
        for (int i = 0; i < recent.size(); ++i)
            if (recentRow (i).contains (e.getPosition()))
            {
                if (e.mods.isPopupMenu()) { recentMenu (i); return; }
                if (removeBox (i).contains (e.getPosition())) { forget (i); return; }
                openSong (recent[i]);
                return;
            }
        if (const int k = mineAt (e.getPosition()); k >= 0) { if (e.mods.isPopupMenu()) mineMenu (k); else startFrom (own[(size_t) k].file); return; }
        for (int i = 0; ! mine && i < kTiles; ++i)
            if (tileArea (i).contains (e.getPosition())) { chosen ^= flagOf (i); repaint(); start.repaint(); return; }
        for (int i = 0; i < 2; ++i)
            if (levelBtn (i).contains (e.getPosition())) { pro = i == 1; repaint(); return; }
    }

private:
    MainView& main;
    CapButton start { "START", 510 }, openBtn { "OPEN ANOTHER ...", 511 }, quitBtn { "CLOSE D4WN", 512 };
    CapButton locDefault { "DEFAULT FOLDER", 513 }, locOther { "OTHER FOLDER ...", 514 };
    CapButton community[3] { { "", 515 }, { "", 516 }, { "", 517 } };
    TextEditor nameEd;
    File otherDir;
    bool useDefault = true;
    Rectangle<int> communityRow() const { return leftArea().removeFromBottom (36); }
    Rectangle<int> bottomRight() const { return rightArea().removeFromBottom (36 + 12 + 32 + 24 + 30); }
    File songDir() const { return useDefault || ! otherDir.isDirectory() ? Session::songsFolder() : otherDir; }
    /* a new song is saved right away in its own folder under the name given */
    void place()
    {
        auto name = File::createLegalFileName (nameEd.getText().trim());
        if (name.isEmpty()) name = "Song " + Time::getCurrentTime().formatted ("%Y-%m-%d %H-%M");
        auto dir = songDir().getChildFile (name);
        dir.createDirectory();
        main.session.saveTo (dir.getChildFile (name + ".d4wn"));
        main.session.markFresh();   /* gone again if you never save it */
    }
    std::unique_ptr<FileChooser> chooser;
    Array<File> recent;
    int chosen = 0, hover = -1;
    bool pro = false;

    /* MINE: the templates saved with FILE > Save as template, in the place of the four tiles */
    static constexpr int kMine = 8;
    CapButton tabBasic { "BASIC", 523 }, tabMine { "MINE", 524 };
    std::vector<Session::Template> own;
    bool mine = false;
    int firstMine = 0;
    void readMine()
    {
        own = Session::templates();
        firstMine = jlimit (0, jmax (0, ((int) own.size() - kMine + 1) / 2 * 2), firstMine);
        tabMine.text = own.empty() ? String ("MINE") : "MINE  " + String (own.size());
        tabMine.repaint();
    }
    void showMine (bool m)
    {
        mine = m; hover = -1; if (m) chosen = 0;
        main.session.setUiSetting ("startMine", m ? 1 : 0);
        start.setVisible (! m);                    /* (a click on one starts it) */
        for (auto* b : { &tabBasic, &tabMine, &start }) b->repaint();
        repaint();
    }
    Rectangle<int> mineArea() const { return tileArea (0).getUnion (tileArea (3)); }
    Rectangle<int> mineTile (int k) const      /* k: which of the eight places */
    {
        const auto a = mineArea();
        const int w = (a.getWidth() - 12) / 2, h = (a.getHeight() - 3 * 8) / 4;
        return { a.getX() + (k % 2) * (w + 12), a.getY() + (k / 2) * (h + 8), w, h };
    }
    int mineAt (Point<int> p) const
    {
        for (int k = 0; mine && k < kMine && firstMine + k < (int) own.size(); ++k) if (mineTile (k).contains (p)) return firstMine + k;
        return -1;
    }
    void paintMine (Graphics& g)
    {
        using namespace theme;
        if (own.empty())
        {
            const auto a = mineArea().toFloat();
            g.setColour (theme::dark (0xff0b0c0f)); g.fillPath (chamfer (a, 12));
            g.setColour (LINE); g.strokePath (chamfer (a.reduced (0.5f), 12), PathStrokeType (1.0f));
            const auto t = a.withSizeKeepingCentre (a.getWidth() - 60, 64);
            print (g, "YOUR OWN TEMPLATES", t.withHeight (22), Justification::centred, 14.5f, TEXT.withAlpha (0.8f));
            print (g, "In a song: FILE > Save as template. Its tracks, synths, effects and mixer will wait here for the next one.", t.withTrimmedTop (26), Justification::centredTop, 12.0f, DIM, 2);
            return;
        }
        for (int k = 0; k < kMine && firstMine + k < (int) own.size(); ++k)
        {
            const auto& t = own[(size_t) (firstMine + k)];
            const auto r = mineTile (k).toFloat();
            const bool h = hover == 300 + firstMine + k;
            g.setColour (h ? GLOW.withAlpha (0.10f) : theme::dark (0xff0b0c0f)); g.fillPath (chamfer (r, 8));
            g.setColour (h ? GLOW : LINE_HI); g.strokePath (chamfer (r.reduced (0.5f), 8), PathStrokeType (h ? 1.6f : 1.0f));
            /* its tracks, small: a stripe in each one's colour */
            const auto s = r.reduced (12, 9).withWidth (22);
            const int n = jmin (10, t.colours.size());
            for (int i = 0; i < n; ++i)
            {
                const float y = s.getY() + s.getHeight() * (float) i / (float) n;
                g.setColour (t.colours[i].withMultipliedSaturation (0.85f).withAlpha (h ? 1.0f : 0.75f));
                g.fillRect (s.getX(), y, s.getWidth(), jmin (5.0f, jmax (1.2f, s.getHeight() / (float) n - 1.6f)));
            }
            const auto x = r.withTrimmedLeft (46).withTrimmedRight (10).withSizeKeepingCentre (r.getWidth() - 56, 36);
            print (g, t.name.toUpperCase(), x.withHeight (19), Justification::centredLeft, 13.5f, TEXT);
            print (g, String (t.tracks) + (t.tracks == 1 ? " track   " : " tracks   ") + String (roundToInt (t.bpm)) + " BPM   " + t.sig + (t.clips ? "   with clips" : ""), x.withTrimmedTop (19), Justification::centredLeft, 10.5f, DIM);
        }
    }
    void startFrom (const File& f)
    {
        auto name = File::createLegalFileName (nameEd.getText().trim());
        if (name.isEmpty()) name = "Song " + Time::getCurrentTime().formatted ("%Y-%m-%d %H-%M");
        if (! main.session.songFromTemplate (f, songDir(), name)) return;
        if (main.session.mode() == Session::Mode::unset) main.session.setMode (pro ? Session::Mode::pro : Session::Mode::beginner);
        main.applyMode();
        main.setView (1);
        close();
    }
    void mineMenu (int i)
    {
        const File f = own[(size_t) i].file;
        const String name = own[(size_t) i].name;
        const auto spot = localAreaToGlobal (mineTile (i - firstMine));
        PopupMenu m;
        m.addSectionHeader (name);
        m.addItem ("New song from it", [this, f] { startFrom (f); });
        m.addItem ("Rename ...", [this, f, name] {
            auto* w = new AlertWindow ("RENAME TEMPLATE", {}, MessageBoxIconType::NoIcon, this);
            w->addTextEditor ("n", name);
            w->addButton ("OK", 1, KeyPress (KeyPress::returnKey)); w->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));
            w->enterModalState (true, ModalCallbackFunction::create ([sp = Component::SafePointer<StartCard> (this), w, f] (int r) {
                if (r == 1 && sp != nullptr) sp->rename (f, w->getTextEditorContents ("n")); }), true);
        });
        m.addItem ("Show in folder", [f] { f.revealToUser(); });
        m.addSeparator();
        m.addItem ("Delete ... (moves it to the trash)", [this, f, name] {
            auto opts = MessageBoxOptions::makeOptionsOkCancel (MessageBoxIconType::WarningIcon, "DELETE TEMPLATE", "Move \"" + name + "\" to the trash?\n\nThe songs you made from it stay as they are.", "Delete", "Keep it", this);
            AlertWindow::showAsync (opts, [sp = Component::SafePointer<StartCard> (this), f] (int r) {
                if (r != 1 || sp == nullptr) return;
                if (! f.moveToTrash()) f.deleteFile();
                sp->readMine(); sp->repaint(); });
        });
        m.showMenuAsync (PopupMenu::Options().withTargetScreenArea (spot));
    }
    void rename (const File& f, const String& to)
    {
        const auto legal = File::createLegalFileName (to.trim());
        const auto t = f.getSiblingFile (legal + f.getFileExtension());
        if (legal.isEmpty() || t == f) return;
        if (t.existsAsFile() && ! t.getFileName().equalsIgnoreCase (f.getFileName()))
            { AlertWindow::showAsync (MessageBoxOptions::makeOptionsOk (MessageBoxIconType::InfoIcon, "RENAME TEMPLATE", "There is a template called \"" + legal + "\" already.", {}, this), [] (int) {}); return; }
        f.moveFileTo (t);
        readMine(); repaint();
    }
    friend String mineTest (MainView&, const String&);

    static int flagOf (int i) { const int f[] = { Session::beats, Session::synths, Session::voice, Session::guitar, Session::hardware }; return f[i]; }
    Rectangle<int> cardArea() const { return getLocalBounds().withSizeKeepingCentre (jmin (1180, getWidth() - 40), jmin (720, getHeight() - 40)); }
    Rectangle<int> inner() const { return cardArea().reduced (32, 26); }
    Rectangle<int> emptyArea() const { return rightArea().withTrimmedTop (28).withHeight (46); }   /* EMPTY: the first entry under PROJECTS, like Cubase */
    Rectangle<int> body() const { return inner().withTrimmedTop (90); }
    Rectangle<int> leftArea() const { auto b = body(); return b.withWidth ((int) (b.getWidth() * 0.58f)); }
    Rectangle<int> rightArea() const { auto b = body(); return b.withTrimmedLeft ((int) (b.getWidth() * 0.58f) + 32); }
    Rectangle<int> tileArea (int i) const
    {
        auto a = leftArea().withTrimmedTop (28);
        const int w = (a.getWidth() - 12) / 2, h = tileH();   /* compact tiles: room for COMMUNITY below */
        return { a.getX() + (i % 2) * (w + 12), a.getY() + (i / 2) * (h + 12), w, h };
    }
    int tileH() const { return jlimit (90, 150, (leftArea().getHeight() - 28 - 12 - 18 - 40 - 34 - 20 - 36 - recH - 16) / 2); }
    static constexpr int recH = 62;
    Rectangle<int> recordArea() const { auto a = leftArea().withTrimmedTop (28 + 2 * tileH() + 12 + 18 + 40 + 18); return a.withWidth ((a.getWidth() - 12) / 2 * 2 + 12).withHeight (jmin (recH + 6, communityRow().getY() - 20 - 14 - a.getY())); }
    Rectangle<int> levelRow() const { return leftArea().withTrimmedTop (28 + 2 * tileH() + 12 + 18).withHeight (40); }
    Rectangle<int> levelBtn (int i) const { auto r = levelRow(); return { r.getX() + i * 128, r.getY(), 120, r.getHeight() }; }
    Rectangle<int> recentRow (int i) const { return rightArea().withTrimmedTop (28 + (i + 1) * 52).withHeight (46); }
    Rectangle<int> removeBox (int i) const { auto r = recentRow (i); return r.removeFromRight (34).withSizeKeepingCentre (24, 24); }
    int removeHover = -1;

    void refill()
    {
        recent.clear();
        for (auto& f : Session::recentSongs()) if (recent.size() < 5) recent.add (f);
        hover = removeHover = -1;
        repaint();
    }
    void forget (int i)
    {
        if (! isPositiveAndBelow (i, recent.size())) return;
        Session::forgetRecent (recent[i]);
        refill();
    }
    void recentMenu (int i)
    {
        const File f = recent[i];
        PopupMenu m;
        m.addSectionHeader (f.getFileNameWithoutExtension());
        m.addItem ("Open", [this, f] { openSong (f); });
        m.addItem ("Show in folder", [f] { f.revealToUser(); });
        m.addSeparator();
        m.addItem ("Remove from this list (the song stays on disk)", [this, i] { forget (i); });
        m.addItem ("Delete the song ... (moves it to the trash)", [this, f] {
            auto opts = MessageBoxOptions::makeOptionsOkCancel (MessageBoxIconType::WarningIcon, "DELETE SONG",
                            "Move \"" + f.getFileNameWithoutExtension() + "\" to the trash?\n\nIts recordings and samples stay where they are.",
                            "Delete", "Keep it", this);
            AlertWindow::showAsync (opts, [sp = Component::SafePointer<StartCard> (this), f] (int r) {
                if (r != 1 || sp == nullptr) return;
                Session::forgetRecent (f);
                if (! f.moveToTrash()) f.deleteFile();
                sp->refill();
            });
        });
        m.showMenuAsync (PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (recentRow (i))));
    }

    void tile (Graphics& g, int i)
    {
        using namespace theme;
        static const char* titles[] = { "BEATS", "SYNTHS", "VOICE", "GUITAR / BASS", "HARDWARE" };
        static const char* subs[] = { "Step sequencer and the K1T drum machine",
                                      "Play instruments: every SWTD synth is built in",
                                      "Sing or rap into a mic: track ready, compressor on",
                                      "Plug in and record, compressor on",
                                      "DAWless: your synths and drum machines as tracks" };
        auto r = tileArea (i).toFloat();
        const bool on = (chosen & flagOf (i)) != 0;
        const Colour col = trackColour (i == 0 ? 1 : i == 1 ? 0 : i + 1);
        g.setColour (on ? col.withAlpha (0.14f) : theme::dark (0xff0b0c0f));
        g.fillPath (chamfer (r, 12));
        g.setColour (on ? col : LINE_HI);
        g.strokePath (chamfer (r.reduced (0.5f), 12), PathStrokeType (on ? 2.0f : 1.0f));
        const float isz = jmin (r.getHeight() - 36.0f, 52.0f);
        glyph (g, i, Rectangle<float> (r.getX() + 16, r.getCentreY() - isz * 0.5f, isz, isz), on ? col : DIM);
        auto txt = r.withTrimmedLeft (isz + 32).withTrimmedRight (10).withSizeKeepingCentre (r.getWidth() - isz - 42, 60.0f);
        print (g, titles[i], txt.withHeight (22), Justification::centredLeft, 14.5f, on ? TEXT : TEXT.withAlpha (0.8f));
        print (g, subs[i], txt.withTrimmedTop (24), Justification::topLeft, 11.0f, DIM, 3);
        if (on) { g.setColour (col); g.fillRect (r.getRight() - 32, r.getY() + 18, 14.0f, 3.0f); }
    }

    /* RECORD A SYNTH: not a template but a job, so it starts right away. The two cables of its panel, small */
    void recordTile (Graphics& g)
    {
        using namespace theme;
        const auto r = recordArea().toFloat();
        const bool h = hover == 101;
        g.setColour (h ? REC.withAlpha (0.12f) : theme::dark (0xff0b0c0f));
        g.fillPath (chamfer (r, 12));
        g.setColour (h ? REC : LINE_HI);
        g.strokePath (chamfer (r.reduced (0.5f), 12), PathStrokeType (h ? 1.6f : 1.0f));
        const Rectangle<float> b (r.getX() + 16, r.getCentreY() - 17, 70, 34);
        const Rectangle<float> box (b.getX(), b.getY() + 4, 14, 22), syn (b.getRight() - 32, b.getY() + 4, 32, 24);
        g.setColour (h ? TEXT : DIM);
        g.drawRect (box, 1.5f); g.drawRect (syn, 1.5f);
        for (int k = 1; k < 5; ++k) g.drawVerticalLine (roundToInt (syn.getX() + (float) k * 6.4f), syn.getY() + 13, syn.getBottom());
        g.drawHorizontalLine ((int) syn.getY() + 13, syn.getX(), syn.getRight());
        for (int k = 0; k < 2; ++k)
        {
            Path c; const float y0 = box.getY() + (k == 0 ? 5.0f : 15.0f), y1 = syn.getY() + (k == 0 ? 4.0f : 12.0f);      /* they hang, like cables */
            c.startNewSubPath (box.getRight(), y0); c.cubicTo (box.getRight() + 8, y0 + 9, syn.getX() - 9, y1 + 9, syn.getX(), y1);
            g.setColour (k == 0 ? GLOW : REC); g.strokePath (c, PathStrokeType (1.8f));
        }
        const auto txt = r.withTrimmedLeft (100).withTrimmedRight (12).withSizeKeepingCentre (r.getWidth() - 112, 42.0f);
        print (g, "RECORD A SYNTH", txt.withHeight (20), Justification::centredLeft, 14.5f, h ? TEXT : TEXT.withAlpha (0.8f));
        print (g, "a real one, beside the computer: all of its sounds, so that it can become a plugin", txt.withTrimmedTop (22), Justification::centredLeft, 11.0f, DIM);
    }

    static void glyph (Graphics& g, int i, Rectangle<float> r, Colour c)
    {
        g.setColour (c);
        const float cx = r.getCentreX(), cy = r.getCentreY(), s = jmin (r.getWidth(), r.getHeight()) * 0.5f;
        switch (i)
        {
            case 0: /* a step grid */
                for (int y = 0; y < 3; ++y)
                    for (int x = 0; x < 4; ++x)
                    {
                        auto cell = Rectangle<float> (cx - s + (float) x * s * 0.52f, cy - s * 0.75f + (float) y * s * 0.52f, s * 0.42f, s * 0.42f);
                        if ((x + y * 2) % 3 == 0) g.fillRect (cell); else g.drawRect (cell, 1.5f);
                    }
                break;
            case 1: /* keys */
                for (int k = 0; k < 5; ++k) g.drawRect (cx - s + (float) k * s * 0.4f, cy - s * 0.6f, s * 0.4f, s * 1.2f, 1.5f);
                for (int k : { 0, 1, 3 }) g.fillRect (cx - s + (float) k * s * 0.4f + s * 0.27f, cy - s * 0.6f, s * 0.26f, s * 0.7f);
                break;
            case 2: /* a mic */
                g.fillRoundedRectangle (cx - s * 0.28f, cy - s * 0.85f, s * 0.56f, s * 1.0f, s * 0.28f);
                { Path p; p.addCentredArc (cx, cy - s * 0.15f, s * 0.5f, s * 0.5f, 0, MathConstants<float>::halfPi, MathConstants<float>::pi * 1.5f, true);
                  g.strokePath (p, PathStrokeType (1.8f)); }
                g.drawLine (cx, cy + s * 0.35f, cx, cy + s * 0.75f, 1.8f);
                g.drawLine (cx - s * 0.3f, cy + s * 0.75f, cx + s * 0.3f, cy + s * 0.75f, 1.8f);
                break;
            case 3: /* strings over a neck */
                g.drawRect (cx - s, cy - s * 0.45f, s * 2.0f, s * 0.9f, 1.5f);
                for (int k = 0; k < 4; ++k) g.drawLine (cx - s, cy - s * 0.3f + (float) k * s * 0.2f, cx + s, cy - s * 0.3f + (float) k * s * 0.2f, 1.0f);
                for (int k = 1; k < 4; ++k) g.drawLine (cx - s + (float) k * s * 0.5f, cy - s * 0.45f, cx - s + (float) k * s * 0.5f, cy + s * 0.45f, 1.5f);
                break;
            default: /* two boxes and a cable */
                g.drawRect (cx - s, cy - s * 0.7f, s * 0.8f, s * 0.6f, 1.5f);
                g.drawRect (cx + s * 0.2f, cy + s * 0.1f, s * 0.8f, s * 0.6f, 1.5f);
                { Path p; p.startNewSubPath (cx - s * 0.6f, cy - s * 0.1f); p.cubicTo (cx - s * 0.6f, cy + s * 0.6f, cx + s * 0.6f, cy - s * 0.6f, cx + s * 0.6f, cy + s * 0.1f);
                  g.strokePath (p, PathStrokeType (1.8f)); }
                break;
        }
    }

    void close()
    {
        auto& sc = main.startCard;
        MessageManager::callAsync ([&sc] { sc.reset(); });
        setVisible (false);
    }

    void go()
    {
        if (chosen == 0) return;
        main.session.setupSong (chosen, pro ? Session::Mode::pro : Session::Mode::beginner);
        place();
        main.applyMode();
        main.setView ((chosen & Session::beats) ? 0 : (chosen & Session::hardware) ? 3 : 1);
        if (chosen & (Session::voice | Session::guitar))      /* a voice needs its microphone first */
            for (auto* t : main.session.tracks())
                if (! main.session.isInstrumentTrack (*t) && ! main.session.isRack (*t) && ! (main.tour && main.tour->running())) { main.session.selectTrack (t); main.askInput (*t); break; }
        close();
    }

public:
    bool recordFits() const
    {
        const auto r = recordArea();
        for (int i = 0; i < kTiles; ++i) if (tileArea (i).intersects (r)) return false;
        return r.getHeight() >= 48 && ! levelRow().intersects (r) && ! communityRow().withTrimmedTop (-20).intersects (r) && leftArea().contains (r);
    }
    /* a song with the synth in it, its panel open on the page for C0PYC4T */
    void recordSynth()
    {
        main.session.setupSong (Session::emptySong, pro ? Session::Mode::pro : Session::Mode::beginner);
        place();
        main.applyMode();
        main.setView (1);
        main.recordSynth();
        close();
    }
private:

    void empty()
    {
        main.session.setupSong (Session::emptySong, pro ? Session::Mode::pro : Session::Mode::beginner);
        place();
        main.applyMode();
        main.setView (1);
        close();
    }

    void openSong (const File& f)
    {
        if (! main.session.load (f)) { main.session.say ("Could not open " + f.getFileName()); return; }
        if (main.session.mode() == Session::Mode::unset) main.session.setMode (pro ? Session::Mode::pro : Session::Mode::beginner);
        main.applyMode();
        main.setView (1);
        close();
    }
};

/* self-test: RECORD A SYNTH on the start screen. false: the tile touches something or there is no start screen */
bool startCardTest (MainView& v, bool click)
{
    auto* c = dynamic_cast<StartCard*> (v.startCard.get());
    if (c == nullptr || ! c->recordFits()) return false;
    if (click) c->recordSynth();
    return true;
}

/* self-test: MINE on the start screen. "": the state as text; "close"; "BASIC", "MINE": the tab; ">name": rename the first one; else a click on the one by that name */
String mineTest (MainView& v, const String& what)
{
    auto* c = dynamic_cast<StartCard*> (v.startCard.get());
    if (c == nullptr) return "no start screen";
    if (what == "close") { v.startCard.reset(); return {}; }
    if (what == "BASIC") c->tabBasic.onClick();
    else if (what == "MINE") c->tabMine.onClick();
    else if (what.startsWithChar ('>')) c->rename (c->own.front().file, what.substring (1));
    else if (what.isNotEmpty())
    {
        for (int i = 0; i < (int) c->own.size(); ++i)
            if (c->own[(size_t) i].name == what)
            {
                const auto p = c->mineTile (i - c->firstMine).getCentre().toFloat(); const auto now = Time::getCurrentTime();
                c->mouseDown (MouseEvent (Desktop::getInstance().getMainMouseSource(), p, ModifierKeys::leftButtonModifier, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, c, c, now, p, now, 1, false));
                return "clicked";
            }
        return "not there";
    }
    String s = c->mine ? "MINE" : "BASIC";
    for (int k = 0; k < StartCard::kMine; ++k)      /* every place inside its area, none over a neighbour */
        if (! c->mineArea().contains (c->mineTile (k)) || c->mineTile (k).getHeight() < 40 || (k > 1 && c->mineTile (k).intersects (c->mineTile (k - 2)))) s << " MISFIT" << k;
    if (c->tabBasic.getBottom() > c->mineArea().getY() || c->tabMine.getRight() > c->leftArea().getRight()) s << " MISFIT tabs";
    for (auto& t : c->own) s << "|" << t.name << ":" << t.tracks << ":" << String (t.bpm, 1) << ":" << t.sig << ":" << (int) t.clips << ":" << t.colours.size();
    return s;
}

/* the selected external synth, or a new one, with its panel on the page for C0PYC4T */
void MainView::recordSynth()
{
    auto* t = session.selectedTrack();
    if (t == nullptr || ! Session::isHardware (*t)) t = session.addExternal (session.copycatPort());
    if (t == nullptr) return;
    t->state.setProperty (Session::forPluginID, true, nullptr);
    openNew (t);
    session.say ("RECORD A SYNTH: its MIDI port and SOUND IN on the right, which synth it is below, then OPEN C0PYC4T");
}

/* D4WN crashed last time and the crash wasn't reported yet: the bug card opens by itself with it (one click) */
void MainView::offerCrashReport()
{
    const auto crash = logFile().getSiblingFile ("crash.txt"), seen = logFile().getSiblingFile ("crash-offered.txt");
    if (! crash.existsAsFile() || (seen.existsAsFile() && seen.getLastModificationTime() >= crash.getLastModificationTime())) return;
    seen.replaceWithText (crash.getLastModificationTime().toISO8601 (true));
    if (Time::getCurrentTime() - crash.getLastModificationTime() > RelativeTime::days (3)) return;
    reportBug();
    if (auto* c = dynamic_cast<BugReportCard*> (bugCard.get()))
        c->prefill ("Crash", "D4WN closed by itself last time. What did you do just before? (e.g. changed the audio device, opened a plugin)\n\n");
}

void MainView::reportBug()
{
    auto* c = new BugReportCard();
    c->onClose = [this] { bugCard.reset(); grabKeyboardFocus(); };
    bugCard.reset (c);
    addAndMakeVisible (c);
    c->setBounds (getLocalBounds());
}

void MainView::saveSong (bool askName, std::function<void()> then)
{
    if (! askName && ! session.isUntitled()) { session.save(); if (then) then(); return; }
    chooser = std::make_unique<FileChooser> ("Save the song", session.file.getParentDirectory().getChildFile (session.isUntitled() ? "My song.d4wn" : session.file.getFileName()), "*.d4wn");
    chooser->launchAsync (FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::warnAboutOverwriting,
                          [this, then] (const FileChooser& f) {
                              if (f.getResult() == File()) return;          /* cancelled: nothing closes */
                              session.saveTo (f.getResult());
                              if (then) then();
                          });
}

void MainView::packDialog (bool presets)
{
    const auto name = session.isUntitled() ? String ("My song") : session.file.getFileNameWithoutExtension();
    chooser = std::make_unique<FileChooser> ("Pack the song", File::getSpecialLocation (File::userDesktopDirectory).getChildFile (name + ".d4wnpack"), "*.d4wnpack");
    chooser->launchAsync (FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::warnAboutOverwriting,
                          [this, presets] (const FileChooser& f) { if (f.getResult() != File()) session.packSong (f.getResult().withFileExtension ("d4wnpack"), presets); });
}

void MainView::exportDialog (bool stems)
{
    /* a render can't hear a synth that stands beside the computer: say it before, not after */
    if (const auto deaf = session.unheardExternals(); ! deaf.isEmpty())
    {
        StringArray n; bool canRecord = true;
        for (auto* t : deaf) { n.add (t->getName()); canRecord = canRecord && session.externalIsThere (*t) && session.externalHears (*t); }
        const String who = n.joinIntoString (", ");
        auto go = [safe = Component::SafePointer<MainView> (this), stems] { if (safe != nullptr) safe->exportFiles (stems); };
        if (canRecord)
            CyberAlert::show (*this, "Record " + who + " first?", "An export can't hear a synth beside the computer. D4WN plays the song once, keeps its sound, then exports.",
                              { "Record first", "Export without", "Cancel" }, [this, go] (int i) { if (i == 0) session.recordExternals (session.unheardExternals(), go); else if (i == 1) go(); });
        else
            CyberAlert::show (*this, who + " will be missing", "An export can't hear a synth beside the computer. Choose its SOUND IN, then D4WN can record it first.",
                              { "Export without", "Cancel" }, [go] (int i) { if (i == 0) go(); });
        return;
    }
    exportFiles (stems);
}

void MainView::exportFiles (bool stems)
{
    const auto name = session.isUntitled() ? String ("My song") : session.file.getFileNameWithoutExtension();
    const auto dir = File::getSpecialLocation (File::userMusicDirectory).getChildFile ("D4WN");
    dir.createDirectory();
    if (stems)
    {
        chooser = std::make_unique<FileChooser> ("A folder for the stems", dir);
        chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectDirectories, [this, name] (const FileChooser& f) {
            if (f.getResult() != File()) session.exportStems (f.getResult().getChildFile (name + " stems"));
        });
        return;
    }
    chooser = std::make_unique<FileChooser> ("Export the song", dir.getChildFile (name + ".wav"), "*.wav");
    chooser->launchAsync (FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::warnAboutOverwriting,
                          [this] (const FileChooser& f) { if (f.getResult() != File()) session.exportSong (f.getResult()); });
}

void MainView::whenSaved (std::function<void()> then)
{
    if (! session.unsaved()) { session.dropFresh(); then(); return; }   /* a new song left untouched leaves no trace */
    CyberAlert::show (*this, "Save the song?", "\"" + session.file.getFileNameWithoutExtension() + "\" has changes that are not saved.",
                      { "Save", "Don't save", "Cancel" }, [this, then] (int i) {
        if (i == 0) saveSong (false, then);
        else if (i == 1) { session.clearAutosave(); session.dropFresh(); then(); }
    });
}

/* after a crash: the autosaved copy is offered once at start */
void MainView::offerRestore()
{
    auto found = Session::autosaveFolder().findChildFiles (File::findFiles, false, "*.d4wn");
    if (found.isEmpty()) return;
    std::sort (found.begin(), found.end(), [] (const File& a, const File& b) { return a.getLastModificationTime() > b.getLastModificationTime(); });
    const auto f = found[0];
    CyberAlert::show (*this, "Bring your song back?",
                      "D4WN did not close properly last time. There is an autosaved copy of \""
                      + f.getFileNameWithoutExtension() + "\" from " + f.getLastModificationTime().toString (true, true, false) + ".",
                      { "Restore", "Throw away" }, [this, f] (int i)
    {
        if (i != 0) { f.deleteFile(); return; }
        if (! session.restoreAutosave (f)) return;
        intoSong();
    });
}

void MainView::askMode()
{
    startCard = std::make_unique<StartCard> (*this);
    addAndMakeVisible (*startCard);
    startCard->setBounds (getLocalBounds());
}

void MainView::applyMode()
{
    top.applyMode();
    if ((top.view == 0 && ! session.shows (Session::beats)) || (top.view == 3 && ! session.shows (Session::hardware)) || (top.view == 4 && ! session.pro())) setView (1);
    track.modeChanged(); beat.repaint(); mix.repaint();
    session.changed();
}

MainView::~MainView()
{
    PanelPics::get().own ("4AM", nullptr);
    setupWin.reset();
    phoneCard.reset(); phoneLink.reset();      /* (no hand from outside reaches a song that is closing) */
    floatPluginHook() = nullptr; floatFrontHook() = nullptr; mainPeerHook() = nullptr; windowGoneHook() = nullptr;
    DockedPlugin::covered() = nullptr;
    session.beforeSongGoes = nullptr;
    session.openGain = nullptr;
    gainWin.reset();
    floats.clear();   /* the floating plugin windows go before the song they show */
    pluginDock() = nullptr;
    removePluginSpaceHook();
    session.edit->getTransport().stop (false, true);
}

void MainView::setView (int v)
{
    /* one main view: BEAT is the big step view in the arrangement's place; MIX at the top is a room of its own */
    const bool beatView = v == 0;
    if (beatView) v = 1;
    if (v == 2 && top.view != 2) mixRoom.hold (mix);                       /* the mixer moves into the MIX room ... */
    if (v != 2 && mix.getParentComponent() == &mixRoom) track.adopt (beat, mix);   /* ... and back down */
    if (v == 1) track.setBeat (beatView);
    top.view = v;
    track.setVisible (v == 1);
    mixRoom.setVisible (v == 2);
    rig.setVisible (v == 3);
    live.setVisible (v == 4);
    top.zonesChanged(); top.repaint();
    resized();
}

void MainView::paint (Graphics& g) { g.fillAll (theme::BG); }

void MainView::resized()
{
    auto r = getLocalBounds();
    top.setBounds (r.removeFromTop (TopBar::tall (getHeight())));
    help.setBounds (r.removeFromBottom (22));
    top.dock.setBounds (r.removeFromBottom (TopBar::dockTall (getHeight())));
    track.toolStrip().setVisible (top.view == 1); track.toolStrip().setBounds (top.middleArea() + top.getPosition());      /* the tools stand in the bar, in the rooms that have some */
    { auto h = help.getBounds(); bugBtn.setBounds (h.removeFromRight (bugW + 6).withTrimmedRight (6).reduced (0, 1)); phoneBtn.setBounds (h.removeFromRight (phoneW + 6).withTrimmedRight (6).reduced (0, 1)); }
    chordBar.setVisible (chordBarShown);
    if (chordBarShown) chordBar.setBounds (r.removeFromBottom (112));
    /* the frame: the inspector on the left, with what is on the track */
    const bool framed = top.view != 3 && top.view != 2;
    inspector.setVisible (inspectorShown && framed);
    if (inspector.isVisible()) inspector.setBounds (r.removeFromLeft (250));
    fold.setVisible (framed);
    fold.setBounds (inspector.isVisible() ? inspector.getBounds().removeFromTop (30).removeFromRight (36) : framed ? r.removeFromLeft (Fold::edge) : Rectangle<int>());
    fold.setTooltip (inspectorShown ? "Close the INSPECTOR (F7)" : "Open the INSPECTOR (F7)");
    fold.repaint();
    for (Component* c : { (Component*) &track, (Component*) &mixRoom, (Component*) &rig, (Component*) &live })
        c->setBounds (r);
    if (startCard) startCard->setBounds (getLocalBounds());
    if (bugCard) bugCard->setBounds (getLocalBounds());
    if (newTrack) newTrack->setBounds (getLocalBounds());
    if (templateCard) templateCard->setBounds (getLocalBounds());
    if (phoneCard) phoneCard->setBounds (getLocalBounds());
    if (palette) palette->setBounds (getLocalBounds());
    if (setupShade) setupShade->setBounds (getLocalBounds());
    if (tour) { tour->setBounds (getLocalBounds()); if (tour->running()) tour->toFront (false); }
}

/* PHONE LINK: opening the card switches it on, there is nothing else anybody could want there */
void MainView::openPhone()
{
    if (phoneCard != nullptr) { phoneCard.reset(); return; }
    phoneCard = std::make_unique<PhoneCard> (*phoneLink);
    phoneCard->onClose = [sp = Component::SafePointer<MainView> (this)] { if (sp != nullptr) { sp->phoneCard.reset(); sp->grabKeyboardFocus(); } };
    addAndMakeVisible (*phoneCard); phoneCard->setBounds (getLocalBounds()); phoneCard->toFront (true);
    phoneLink->setOn (true); phoneCard->look();
}

CommandPalette* MainView::commandPalette() const { return dynamic_cast<CommandPalette*> (palette.get()); }
void MainView::closePalette() { palette.reset(); }
/* THE ROBOT (Robot.h): whatever covers the window goes away; a sentence typed into Ctrl+K and sent */
void MainView::closeCardsForRobot()
{
    startCard.reset(); bugCard.reset(); striking.reset(); tour.reset(); newTrack.reset(); templateCard.reset(); phoneCard.reset();
    closePalette(); closeSetup();
}
void MainView::sayForRobot (int n)
{
    static const char* words[] = { "mute everything but the drums", "group kick, snare and hats", "duck the bass to the kick", "reverb on the lead", "solo the pad", "make me a synthwave bass", "120 bpm",
                                   "delete the last track", "louder", "all tracks 3 dB down", "undo", "loop the first four bars", "alles stumm", "new drum track", "tempo 90", "export" };
    openPalette();
    if (auto* p = commandPalette()) { p->type (words[(size_t) n % std::size (words)]); if (n % 3 != 0) p->enter(); }
}
void MainView::openPalette()
{
    using Cmd = CommandPalette::Cmd;
    Array<Cmd> c;
    auto add = [&] (const String& g, const String& n, const String& k, std::function<void()> f) { c.add ({ n, k, g, std::move (f) }); };
    add ("VIEW", "BEAT: steps and kit", "F2", [this] { setView (0); });
    add ("VIEW", "TRACK: arrangement", "F1", [this] { setView (1); });
    add ("VIEW", "MIX: the mixer", "F3", [this] { setView (2); });
    add ("VIEW", "LIVE: clips and scenes", "F5", [this] { setView (4); });
    add ("VIEW", "CHORD MODE bar", "F6", [this] { toggleChords(); });
    add ("VIEW", "INSPECTOR on / off", "F7", [this] { toggleZone (0); });
    add ("VIEW", "BOTTOM panel on / off", "", [this] { toggleZone (1); });
    add ("VIEW", "INSTRUMENTS on / off", "", [this] { if (top.view == 1) track.showSide (0); });
    add ("VIEW", "CONTROL ROOM on / off (channel + master)", "", [this] { if (top.view == 1) track.showSide (1); });
    add ("VIEW", "CRATE on / off (every loop of the song)", "", [this] { if (top.view == 1) track.showSide (2); });
    for (int t : Arrange::allTools()) { const auto n = Arrange::toolName (t); add ("TOOLS", n.fromFirstOccurrenceOf (t <= 8 || t == Arrange::hand || t == Arrange::pull ? " " : "", false, false), t <= 8 ? String (t) : t == Arrange::hand ? "9" : t == Arrange::pull ? "0" : "", [this, t] { if (top.view > 1) setView (1); track.setTool (t); }); }
    add ("VIEW", "Key editor", "", [this] { setView (1); track.setLower (0); });
    add ("VIEW", "MOD: modulators", "", [this] { setView (1); track.setLower (2); });
    add ("VIEW", "Mastering", "", [this] { setView (2); mix.openMastering (true); });
    add ("FILE", "New song", "", [this] { whenSaved ([this] { session.newSong(); askMode(); }); });
    add ("FILE", "Open a song", "", [this] { top.onOpen(); });
    add ("FILE", "Import audio ...", "", [this] {   /* WAV, AIFF, FLAC, MP3, OGG: at the playhead, on the selected audio track or new ones */
        auto fc = std::make_shared<FileChooser> ("Import audio", File::getSpecialLocation (File::userMusicDirectory), "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg");
        fc->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::canSelectMultipleItems, [this, fc] (const FileChooser& f) {
            if (f.getResults().isEmpty()) return;
            auto& tr = session.edit->getTransport();
            const double beat = session.edit->tempoSequence.toBeats (tr.getPosition()).inBeats();
            session.importAudio (f.getResults(), session.selectedTrack(), std::floor (beat));
        });
    });
    add ("FILE", "Save", "Ctrl+S", [this] { saveSong (false); });
    add ("FILE", "Save as", "Ctrl+Shift+S", [this] { saveSong (true); });
    add ("FILE", "Save as template: the start of your next songs", "", [this] { askTemplate(); });
    add ("FILE", "Export the song (WAV, mastered)", "Ctrl+E", [this] { exportDialog (false); });
    add ("FILE", "Export stems (one WAV per track)", "", [this] { exportDialog (true); });
    add ("PLAY", "Play / stop", "Space", [this] { session.togglePlay(); });
    add ("PLAY", "Record", "R", [this] { session.toggleRecord(); });
    add ("PLAY", "Metronome on / off", "C", [this] { session.edit->clickTrackEnabled = ! session.edit->clickTrackEnabled.get(); top.repaint(); });
    for (auto* t : { "4/4", "3/4", "5/4", "6/8", "7/8", "9/8", "12/8" })
        add ("PLAY", "Time signature " + String (t) + ": from the bar at the playhead on", "", [this, t] { session.setTimeSig (jmax (0.0, session.beatsNow()), bars::Sig::parse (t)); });
    add ("PLAY", "Count-in: 1 bar", "", [this] { session.edit->setCountInMode (te::Edit::CountIn::oneBar); });
    add ("PLAY", "Count-in: off", "", [this] { session.edit->setCountInMode (te::Edit::CountIn::none); });
    add ("PLAY", "Tap tempo", "T", [this] { top.tap(); });
    add ("PLAY", "PANIC: every note off", "Shift+Esc", [this] { session.panic(); });
    add ("EDIT", "LEARN: plugin knob to controller knob", "L", [this] { session.startKnobLearn(); });
    add ("EDIT", "Forget the learned controller knobs", "", [this] { session.forgetLearnedKnobs(); });
    add ("PLAY", "Loop on / off", "O", [this] { session.toggleLoop(); });
    add ("PLAY", "R3W1ND: catch the last minutes", "", [this] { session.catchLastMinutes(); });
    add ("PLAY", "AUTO Q: recordings snap to the grid, on / off", "", [this] { top.press ("AUTO Q"); });
    add ("PLAY", "AUTO: write automation while it plays, on / off", "", [this] { top.press ("AUTO"); });
    add ("PLAY", "KEYS: play with the computer keyboard, on / off", "", [this] { top.press ("KEYS"); });
    add ("PLAY", "VOICE DUCK: the music steps back while you talk, on / off", "", [this] { top.press ("DUCK"); });
    add ("VIEW", "FULL: the whole song", "Shift+F", [this] { top.press ("FULL"); });
    add ("PLAY", "MIDI CAPTURE: the last thing played as a clip", "Ctrl+Shift+R", [this] { top.capture(); });
    add ("EDIT", "Undo", "Ctrl+Z", [this] { session.stepBack(); });
    add ("EDIT", "Redo", "Ctrl+Shift+Z", [this] { session.stepBack (true); });
    add ("EDIT", "Duplicate clips", "Ctrl+D", [this] { session.duplicateClips (1); });
    add ("EDIT", "Split clips at the playhead", "Alt+X", [this] { session.splitClipsAtPlayhead(); });
    add ("EDIT", "Merge clips", "Ctrl+J", [this] { session.glueClips(); });
    add ("EDIT", "QUANTIZE: notes onto the grid", "Q", [this] { quantizeHere(); });
    for (auto& p : session.externalPorts()) add ("TRACK", "External synth on " + p, "", [this, d = Session::externalDesc (p)] { openNew (session.addTrack (&d)); });
    add ("TRACK", "RECORD A SYNTH, so that it can become a plugin (C0PYC4T)", "", [this] { recordSynth(); });
    add ("TRACK", "External synth (your own, on a MIDI port)", "", [this, d = Session::externalDesc (Session::anyExternal)] { openNew (session.addTrack (&d)); });
    if (auto* xt = session.selectedTrack(); xt != nullptr && Session::isHardware (*xt))
    {
        add ("TRACK", "Record the sound of " + xt->getName(), "", [this] { if (auto* t = session.selectedTrack()) session.recordExternals ({ t }); });
        add ("TRACK", "MEASURE how late " + xt->getName() + " answers", "", [this] { if (auto* t = session.selectedTrack(); t != nullptr && Session::isHardware (*t)) session.measureExternal (*t); });
    }
    add ("TRACK", "Audio track, mono (mic, guitar)", "", [this] { session.addAudioTrack (true); session.changed(); });
    add ("TRACK", "Audio track, stereo (synth, mixer)", "", [this] { session.addAudioTrack (false); session.changed(); });
    add ("FILE", "F1N1SH: a whole song out of this loop", "", [this] { setView (1); track.finishSong(); });
    add ("MIX", "AUTO GAIN: every channel at the right level (gain staging)", "", [this] { openGainWindow(); });
    add ("MIX", "MATCH: all effects of the selected track as loud as without them", "", [this] {
        if (auto* t = session.selectedTrack())
        {
            const OneUndoStep one (*session.edit, "MATCH");
            int n = 0; for (auto* p : t->pluginList.getPlugins()) if (match::can (*p)) { match::set (*p, true); ++n; }
            session.say (n == 0 ? "MATCH: " + t->getName() + " has no effects" : "MATCH is on for " + String (n) + (n == 1 ? " effect" : " effects") + " on " + t->getName() + ". Play the song, it listens for 3 seconds");
        }
    });
    add ("TRACK", "Bounce the selected track to audio", "", [this] { if (auto* t = session.selectedTrack()) session.bounceInPlace (*t); });
    add ("TRACK", "PUMP on all synth tracks", "", [this] { if (auto* t = session.selectedTrack()) session.pumpAllLike (*t); });
    add ("TRACK", "PUMP off everywhere", "", [this] { session.pumpAllOff(); });
    add ("CHORDS", "CHORD MODE on / off", "", [this] { session.setChordMode (! session.chordModeOn()); setView (1); track.setLower (TrackView::chordsT); });
    for (auto& set : chordmode::builtInSets())
        if (! set.hidden)
            add ("CHORDS", "Chord set: " + String (set.name), "", [this, set] { chordmode::Shared::get().setSet (set); setView (1); track.setLower (TrackView::chordsT); session.changed(); });
    auto twice = [] (const String& f) { return f.isEmpty() ? String() : "  " + f; };
    for (auto& d : session.swtdInstruments()) add ("INSTRUMENT", "New track: " + d.name, "", [this, d] { openNew (session.addTrack (&d)); });
    const auto otherInstruments = session.otherInstruments();
    for (auto& d : otherInstruments) if (! PluginLibrary::get().isHidden (d.createIdentifierString())) add ("INSTRUMENT", "New track: " + d.name + twice (Session::formatIfTwice (otherInstruments, d)), "", [this, d] { openNew (session.addTrack (&d)); });
    add ("INSTRUMENT", "New track: 4AM", "", [this] { openNew (session.addTrack (nullptr)); });
    for (int k = 0; k < notefx::numKinds; ++k) add ("NOTE FX", String ("In front of the synth: ") + notefx::kindName (k), "", [this, k] { if (auto* t = session.selectedTrack()) if (auto* n = session.addNoteFx (*t, k)) openPluginWindow (*n); });
    for (auto& d : session.swtdEffects()) add ("EFFECT", "On the selected track: " + d.name, "", [this, d] { if (auto* t = session.selectedTrack()) openNew (session.addEffect (*t, d)); });
    const auto otherEffects = session.otherEffects();
    for (auto& d : otherEffects) if (! PluginLibrary::get().isHidden (d.createIdentifierString())) add ("EFFECT", "On the selected track: " + d.name + twice (Session::formatIfTwice (otherEffects, d)), "", [this, d] { if (auto* t = session.selectedTrack()) openNew (session.addEffect (*t, d)); });
    {
        const char* what[] = { "AUDIO: sound card, buffer, panic", "RECORDING: MIDI timing, learned knobs", "PLUGINS: find them, their windows", "CONTROLLERS: keyboards, MIDI in and out",
                               "SONGS: the folder they are saved in", "LOOK: size, GRAPHITE, CALM LIGHTS, tips at the mouse, graphics", "HOLOGRAM: dance, talk, the tour" };
        for (int i = 0; i < setupui::numPages; ++i) add ("SETUP", what[i], "", [this, i] { openSetup (i); });
    }
    add ("VIEW", session.pro() ? "BEGINNER: only what a first song needs" : "PRO: show everything", "", [this] { top.onMode(); });
    add ("SETUP", "Find plugins", "", [this] { scanPlugins(); });
    if (session.surfaceName.isNotEmpty()) add ("SETUP", "Controller " + session.surfaceName + ": teach the knobs again", "", [this] { session.surfaceRelearn(); });
    add ("SETUP", "Report a bug or an idea", "", [this] { reportBug(); });
    add ("KEYS", "Find anything (this)", "Ctrl+K", {});
    add ("KEYS", "Piano roll: select all / copy / paste / duplicate", "Ctrl+A/C/V/D", {});
    add ("KEYS", "Piano roll: transpose / octave", "Up/Down, Shift", {});
    add ("KEYS", "Piano roll: frame select", "Ctrl+drag", {});
    add ("KEYS", "Arrangement: copy a clip", "Alt+drag", {});
    add ("KEYS", "Clips: mute", "Shift+M", {});
    add ("KEYS", "Zoom out / in / fit the song", "G / H / Z", {});
    add ("KEYS", "Loop range: drag in the ruler", "", {});
    auto made = std::make_unique<CommandPalette> (c, [this] { MessageManager::callAsync ([this] { palette.reset(); grabKeyboardFocus(); }); });
    made->understand = [this, song = say::look (session)] (const String& t, const CommandPalette::Picks& p) { return say::understand (t, song, p); };
    made->doIt = [this] (const std::vector<say::Action>& a, const String& what)
    {
        te::EditItemID ear; bool more = false; const auto all = session.tracks();
        for (auto& x : a) if (x.verb != say::Verb::assist) more = true; else if (auto* t = all[x.tracks[0]]; t != nullptr && ! ear.isValid()) ear = t->itemID;
        if (more) say::run (session, a, what);
        for (auto* t : session.tracks()) if (ear.isValid() && t->itemID == ear) { openAssist (*t); break; }      /* "the vocal sounds dull" */
    };
    made->type ({});
    palette = std::move (made);
    addAndMakeVisible (*palette);
    palette->setBounds (getLocalBounds());
}

std::function<bool (te::Plugin&)>& floatFrontHook() { static std::function<bool (te::Plugin&)> f; return f; }
std::function<void (te::Plugin&)>& windowGoneHook() { static std::function<void (te::Plugin&)> f; return f; }
std::function<ComponentPeer*()>& mainPeerHook() { static std::function<ComponentPeer*()> f; return f; }
std::function<void (te::Plugin*)>& floatPluginHook() { static std::function<void (te::Plugin*)> f; return f; }

void MainView::floatPlugin (te::Plugin* p)
{
    if (p == nullptr) return;
    for (auto* f : floats) if (f->shown() == p) { f->toFront (true); return; }
    auto* f = floats.add (new FloatPanel (session, *p));
    f->onClose = [this, f] { MessageManager::callAsync ([sp = Component::SafePointer<MainView> (this), f] { if (sp != nullptr) sp->closeFloat (f); }); };
    f->onDock = [this, f] (te::Plugin* pl) {
        MessageManager::callAsync ([sp = Component::SafePointer<MainView> (this), f, pl = te::Plugin::Ptr (pl)] {
            if (sp == nullptr) return;
            sp->closeFloat (f);
            if (pl != nullptr) openPluginWindow (*pl);
        });
    };
    if (auto* peer = getPeer()) { f->goOut (*peer, getScreenBounds().reduced (40), 28 * ((floats.size() - 1) % 6)); return; }      /* a window of its own: to any screen */
    addAndMakeVisible (f);
    /* first as big as there is room, then the size the plugin likes */
    auto room = getLocalBounds().reduced (40);
    f->setBounds (room.withSizeKeepingCentre ((int) (room.getWidth() * 0.8), (int) (room.getHeight() * 0.8)));
    f->open();
    const auto w = f->wanted();
    const int off = 28 * ((floats.size() - 1) % 6);
    f->setBounds (room.withSizeKeepingCentre (jmin (w.x, room.getWidth()), jmin (w.y, room.getHeight())).translated (off, off));
    f->toFront (true);
}

void MainView::closeFloat (FloatPanel* f)
{
    if (! floats.contains (f)) return;
    te::Plugin::Ptr p = f->shown();
    floats.removeObject (f);
    if (p != nullptr && windowGoneHook()) windowGoneHook() (*p);
}

static const char* keysMap = "awsedftgyhujkolp;'";   /* C to F an octave up, like a piano: white keys on A S D ..., black on W E T Y U O P */

void MainView::releaseKeys()
{
    for (int i = 0; i < 18; ++i)
        if (keysHeld[i]) { session.keysNote (keysPlaying[i], false); keysHeld[i] = false; }
}

std::unique_ptr<ComponentTraverser> MainView::createKeyboardFocusTraverser()
{
    struct T : KeyboardFocusTraverser
    {
        Component* getDefaultComponent (Component* parent) override
        {
            auto* c = KeyboardFocusTraverser::getDefaultComponent (parent);
            return dynamic_cast<TextEditor*> (c) != nullptr ? nullptr : c;
        }
    };
    return std::make_unique<T>();
}

/* clicks in every view, then: is the keyboard in a text box? Space starts and stops? 0: good */
int MainView::focusSelfTest()
{
    int bad = 0;
    std::vector<TextEditor*> boxes;
    std::function<void (Component&)> walk = [&] (Component& c) { for (auto* k : c.getChildren()) { if (auto* t = dynamic_cast<TextEditor*> (k)) boxes.push_back (t); else walk (*k); } };
    for (int view : { 0, 1, 2, 4 })
    {
        setView (view);
        MessageManager::getInstance()->runDispatchLoopUntil (120);
        /* as a click does it: whatever lies there is asked to take the keyboard */
        for (int x = 20; x < getWidth(); x += 97)
            for (int y = 90; y < getHeight(); y += 71)
            {
                auto* c = getComponentAt (x, y);
                if (c == nullptr || dynamic_cast<TextEditor*> (c) != nullptr || c->findParentComponentOfClass<TextEditor>() != nullptr) continue;
                c->grabKeyboardFocus();
                if (auto* f = Component::getCurrentlyFocusedComponent(); dynamic_cast<TextEditor*> (f) != nullptr)
                {
                    if (bad++ < 5) std::printf ("focus: view %d at %d, %d: %s hands the keyboard to a text box\n", view, x, y, typeid (*c).name());
                    grabKeyboardFocus();
                }
            }
        boxes.clear(); walk (*this);
        for (auto* b : boxes)
            if (b->isShowing() && b->isEmpty() && b->keyPressed (KeyPress (KeyPress::spaceKey, 0, ' '))) { ++bad; std::printf ("focus: view %d: a text box eats Space\n", view); }
    }
    return bad;
}

void MainView::pollKeys()
{
    {
        /* Ctrl+S: a plugin's own window (or a docked plugin) keeps the keys to itself - read the keyboard directly */
        const auto mods = ModifierKeys::getCurrentModifiersRealtime();
        const bool down = mods.isCommandDown() && KeyPress::isKeyCurrentlyDown ('S') && Process::isForegroundProcess();
        if (down && ! saveKeyWas && Time::getMillisecondCounter() - saveKeyAt > 400 && ! session.edit->getTransport().isRecording())
        {
            saveKeyAt = Time::getMillisecondCounter();
            saveSong (mods.isShiftDown());
        }
        saveKeyWas = down;
    }
    keysToD4wnOnly (session.computerKeys);
    auto* focus = Component::getCurrentlyFocusedComponent();
    const bool typing = dynamic_cast<TextEditor*> (focus) != nullptr;
    if (! session.computerKeys || typing || ! Process::isForegroundProcess()
        || ModifierKeys::getCurrentModifiersRealtime().isCommandDown() || ModifierKeys::getCurrentModifiersRealtime().isAltDown())
    {
        releaseKeys();
        return;
    }
    for (int i = 0; i < 18; ++i)
    {
        const bool down = KeyPress::isKeyCurrentlyDown (KeyPress (keysMap[i], 0, 0).getKeyCode());
        if (down == keysHeld[i]) continue;
        keysHeld[i] = down;
        if (down) { keysPlaying[i] = session.keysOctave * 12 + 12 + i; session.keysNote (keysPlaying[i], true); }
        else session.keysNote (keysPlaying[i], false);
    }
    const char* ctl = "zxcv";
    for (int i = 0; i < 4; ++i)
    {
        const bool down = KeyPress::isKeyCurrentlyDown (KeyPress (ctl[i], 0, 0).getKeyCode());
        if (down && ! keysOctaveDown[i])
        {
            if (i < 2) { session.keysOctave = jlimit (0, 8, session.keysOctave + (i == 0 ? -1 : 1)); session.say ("KEYS: octave C" + String (session.keysOctave)); }
            else { session.keysVelocity = jlimit (20, 127, session.keysVelocity + (i == 2 ? -20 : 20)); session.say ("KEYS: velocity " + String (session.keysVelocity)); }
        }
        keysOctaveDown[i] = down;
    }
}

bool MainView::keyPressed (const KeyPress& k)
{
    if (k.getTextCharacter() == 'm' && ! k.getModifiers().isAnyModifierKeyDown()) { session.setComputerKeys (! session.computerKeys); top.repaint(); return true; }
    if (session.computerKeys && ! k.getModifiers().isCommandDown() && ! k.getModifiers().isAltDown()
        && String ("awsedftgyhujkolp;'zxcv").containsChar (CharacterFunctions::toLowerCase (k.getTextCharacter())))
        return true;   /* KEYS on: these letters are notes, not shortcuts */

    if (k == KeyPress ('k', ModifierKeys::commandModifier, 0) || k.getTextCharacter() == '?') { openPalette(); return true; }
    if (isQuantizeKey (k)) { quantizeHere(); return true; }
    if (k == KeyPress::spaceKey) { session.togglePlay(); return true; }
    if (k == KeyPress::F1Key) { setView (1); return true; }
    if (k == KeyPress::F2Key) { setView (0); return true; }
    if (k == KeyPress::F3Key) { setView (2); return true; }
    if (k == KeyPress::F5Key) { setView (4); return true; }
    if (k == KeyPress::F6Key) { toggleChords(); return true; }
    if (k == KeyPress (KeyPress::escapeKey, ModifierKeys::shiftModifier, 0)) { session.panic(); return true; }
    if (k == KeyPress ('l', 0, 0)) { session.startKnobLearn(); return true; }
    /* the tools 1-8 like Cubase, in TRACK */
    if (const int t = top.view == 1 ? Arrange::toolOfKey (k) : -1; t > 0) { track.setTool (t); return true; }
    if (k == KeyPress::F7Key) { toggleZone (0); return true; }
    if (k.getTextCharacter() == 'r' && ! k.getModifiers().isAnyModifierKeyDown()) { session.toggleRecord(); return true; }
    if (k.getTextCharacter() == 'c' && ! k.getModifiers().isAnyModifierKeyDown()) { session.edit->clickTrackEnabled = ! session.edit->clickTrackEnabled.get(); top.repaint(); return true; }
    if ((k.getTextCharacter() == 'o' && ! k.getModifiers().isAnyModifierKeyDown()) || k.getKeyCode() == KeyPress::numberPadDivide) { session.toggleLoop(); top.repaint(); return true; }
    if (k.getTextCharacter() == 't' && ! k.getModifiers().isAnyModifierKeyDown()) { top.tap(); return true; }
    if (cmdKey (k, 's') || cmdKey (k, 's', true))
    {
        if (Time::getMillisecondCounter() - saveKeyAt > 400) { saveKeyAt = Time::getMillisecondCounter(); saveSong (cmdKey (k, 's', true)); }
        return true;
    }
    if (k == KeyPress ('r', ModifierKeys::commandModifier | ModifierKeys::shiftModifier, 0)) { top.capture(); return true; }
    if (k == KeyPress ('e', ModifierKeys::commandModifier, 0)) { exportDialog (false); return true; }
    if (cmdKey (k, 'z')) { session.stepBack(); return true; }
    if (cmdKey (k, 'z', true) || cmdKey (k, 'y')) { session.stepBack (true); return true; }
    /* the clip commands also when the arrangement itself does not have the keyboard */
    if (top.view == 1)
    {
        if (cmdKey (k, 'x')) { session.cutClips(); return true; }
        if (cmdKey (k, 'c')) { session.copyClips(); return true; }
        if (cmdKey (k, 'v')) { session.pasteClips(); return true; }
        if (cmdKey (k, 'd')) { session.duplicateClips (1); return true; }
    }
    return false;
}

/* our own plugins first, then the built-in synth, then everything else */
static void addShelves (PopupMenu&, const Array<PluginDescription>&, std::function<void (const PluginDescription&)>);

void MainView::showInspector (bool on)
{
    inspectorShown = on;
    session.setUiSetting ("inspector", on ? 1 : 0);
    resized(); top.zonesChanged();
}

void MainView::toggleZone (int z)
{
    if (! top.zoneHere (z)) return;
    if (z == 0) showInspector (! inspectorShown);
    else if (z == 1) track.openLower (track.lowerTab() < 0);
    else track.showZone (! track.zoneShown());
    top.zonesChanged();
}

void MainView::intoSong()
{
    /* the song is back: straight into it, no start card over it */
    if (startCard != nullptr) { startCard->setVisible (false); MessageManager::callAsync ([sp = Component::SafePointer<MainView> (this)] { if (sp != nullptr) sp->startCard.reset(); }); }
    if (session.mode() == Session::Mode::unset) session.setMode (Session::Mode::pro);
    applyMode();
    setView (1);
}

void MainView::openGainWindow()
{
    if (gainWin != nullptr) { gainWin->toFront (true); return; }
    gainWin = std::make_unique<GainWindow> (session);
    gainWin->onClosed = [this] { MessageManager::callAsync ([sp = Component::SafePointer<MainView> (this)] { if (sp != nullptr && sp->gainWin != nullptr && ! sp->gainWin->isVisible()) sp->gainWin.reset(); }); };
    gainWin->open (*this);
}

void MainView::openAssist (te::AudioTrack& t)
{
    te::EditItemID id = t.itemID;
    inspectorShown = true;
    if (top.view != 1) setView (1);
    resized();
    for (auto* x : session.tracks())
        if (x->itemID == id) { session.selectClip (nullptr); session.selectTrack (x); inspector.showNow(); inspector.openAssist (x); }
}

/* 4AM lives in D4WN: its picture is its own panel, drawn as it looks now (a fresh one, in no track) */
void MainView::draw4am()
{
    PanelPics::get().own ("4AM", [this] {
        if (session.edit == nullptr) return Image();
        const auto plug = session.edit->getPluginCache().createNewPlugin (FourAmPlugin::xmlTypeName, {});
        auto* p = dynamic_cast<FourAmPlugin*> (plug.get());
        if (p == nullptr) return Image();
        FourAmView view (*p, &session);
        view.setSize (800, 320);
        return view.createComponentSnapshot (view.getLocalBounds(), true, 1.0f);
    });
}

/* what a plugin menu is about to list: its pictures are fetched before the mouse gets there */
static void picturesFor (const Array<PluginDescription>& ours)
{
    StringArray n;
    for (auto& d : ours) if (hasPanelPic (d)) n.add (d.name);
    PanelPics::get().ahead (n);
}

/* + TRACK (NewTrack.h) */
void MainView::askNewTrack()
{
    newTrack = std::make_unique<NewTrackCard> (session);
    newTrack->onClose = [sp = Component::SafePointer<MainView> (this)] { if (sp != nullptr) { sp->newTrack.reset(); sp->grabKeyboardFocus(); } };
    newTrack->onSetup = [sp = Component::SafePointer<MainView> (this)] { if (sp != nullptr) sp->openSetup (0); };
    newTrack->onList = [sp = Component::SafePointer<MainView> (this)] { if (sp != nullptr) sp->showInstrumentMenu ([sp] (const PluginDescription* d) { if (sp != nullptr) openNew (sp->session.addTrack (d)); }); };
    newTrack->onKind = [sp = Component::SafePointer<MainView> (this)] (int k) {
        if (sp == nullptr) return;
        auto& se = sp->session;
        if (k == NewTrackCard::synth) openNew (se.addTrack (nullptr));
        else if (k == NewTrackCard::external) { const auto d = Session::externalDesc (Session::anyExternal); openNew (se.addTrack (&d)); }
        else if (k == NewTrackCard::mic) { if (auto* t = se.addAudioTrack (true)) sp->askInput (*t); }
        else { se.newDrumRack(); if (sp->top.view == 1 && ! sp->track.beatShown()) sp->track.setLower (TrackView::drumsT); }
        se.changed();
    };
    addAndMakeVisible (*newTrack);
    newTrack->setBounds (getLocalBounds());
    newTrack->toFront (true);
    if (isShowing()) newTrack->grabKeyboardFocus();
}

/* SAVE AS TEMPLATE (TemplateCard.h). The start screen opens on MINE from then on */
void MainView::askTemplate()
{
    if (startCard != nullptr) return;
    templateCard = std::make_unique<TemplateCard> (session);
    templateCard->onClose = [sp = Component::SafePointer<MainView> (this)] { if (sp != nullptr) { sp->templateCard.reset(); sp->grabKeyboardFocus(); } };
    templateCard->onSaved = [this] { session.setUiSetting ("startMine", 1); };
    addAndMakeVisible (*templateCard);
    templateCard->setBounds (getLocalBounds());
    templateCard->toFront (true);
    if (isShowing()) templateCard->start();
}

void MainView::askInput (te::AudioTrack& t) { askNewTrack(); newTrack->askInput (t); }

static String withMaker (const Array<PluginDescription>& list, const PluginDescription& d)
{
    const auto f = Session::formatIfTwice (list, d);
    return d.name + "  (" + d.manufacturerName + (f.isEmpty() ? String() : ", " + f) + ")";
}

void MainView::showInstrumentMenu (std::function<void (const PluginDescription*)> picked)
{
    auto swtd = session.swtdInstruments(), other = session.otherInstruments();
    picturesFor (swtd);
    PopupMenu m;
    { Array<PluginDescription> all (swtd); all.addArray (other); addShelves (m, all, [picked] (const PluginDescription& d) { picked (&d); }); }
    if (swtd.isEmpty()) m.addItem ("Find plugins...", [this] { scanPlugins(); });
    for (auto& k : icons::shelvesOf (swtd))   /* as on the shelf on the right */
    {
        bool head = false;
        for (auto& d : swtd)
            if (icons::shelfOf (d) == k)
            {
                if (! head) m.addSectionHeader ("SWTD " + k);
                head = true;
                addPluginItem (m, d, [picked, d] { picked (&d); });
            }
    }
    m.addSectionHeader ("BUILT-IN");
    addPictureItem (m, "4AM synth", "4AM", [picked] { picked (nullptr); });
    draw4am();
    extmenu::instruments (m, session, picked);
    m.addItem ("Audio track, mono (mic, guitar)", [this] { session.addAudioTrack (true); });
    m.addItem ("Audio track, stereo (synth, mixer)", [this] { session.addAudioTrack (false); });
    if (! other.isEmpty())
    {
        PopupMenu sub;
        for (auto& d : other) if (! PluginLibrary::get().isHidden (d.createIdentifierString())) addPluginItem (sub, d, [picked, d] { picked (&d); }, withMaker (other, d));
        m.addSubMenu ("Other instruments", sub);
    }
    m.showMenuAsync ({});
}

/* the user's shelves first in every plugin menu: the stars, then each folder (only what fits: instruments or effects) */
static void addShelves (PopupMenu& m, const Array<PluginDescription>& all, std::function<void (const PluginDescription&)> pick)
{
    auto& lib = PluginLibrary::get();
    auto find = [&] (const String& id) -> const PluginDescription* { for (auto& d : all) if (d.createIdentifierString() == id) return &d; return nullptr; };
    bool any = false;
    for (auto& id : lib.favourites)
        if (auto* d = find (id)) { if (! any) m.addSectionHeader (String::fromUTF8 ("\xe2\x98\x85 FAVOURITES")); any = true; addPluginItem (m, *d, [pick, dd = *d] { pick (dd); }); }
    for (auto& f : lib.folders)
    {
        PopupMenu sub;
        for (auto& id : f.ids) if (auto* d = find (id)) addPluginItem (sub, *d, [pick, dd = *d] { pick (dd); });
        if (sub.getNumItems() > 0) m.addSubMenu (f.name, sub);
    }
    if (any || ! lib.folders.isEmpty()) m.addSeparator();
}

void MainView::showEffectMenu (std::function<void (const PluginDescription&)> picked)
{
    auto swtd = session.swtdEffects(), other = session.otherEffects();
    picturesFor (swtd);
    PopupMenu m;
    { Array<PluginDescription> all (swtd); all.addArray (other); addShelves (m, all, picked); }
    m.addSectionHeader ("SWTD EFFECTS");
    if (swtd.isEmpty()) m.addItem ("Find plugins...", [this] { scanPlugins(); });
    for (auto& d : swtd) addPluginItem (m, d, [picked, d] { picked (d); });
    if (! other.isEmpty())
    {
        PopupMenu sub;
        for (auto& d : other) if (! PluginLibrary::get().isHidden (d.createIdentifierString())) addPluginItem (sub, d, [picked, d] { picked (d); }, withMaker (other, d));
        m.addSubMenu ("Other effects", sub);
    }
    m.showMenuAsync ({});
}

/* Find plugins: SCAN / REMOVE ALL on top, below every plugin D4WN knows, in one folder per maker.
   The JUCE list stays hidden inside - it only does the scanning. */
namespace
{
struct PluginFolders : Component, private ChangeListener
{
    PluginFolders (AudioPluginFormatManager& f, KnownPluginList& k, const File& dead)
        : formats (f), known (k), scanner (f, k, dead, nullptr, true)
    {
        addChildComponent (scanner);
        for (auto* b : { &scan, &folder, &clear, &openAll }) { addAndMakeVisible (b); b->textHeight = 11.0f; }
        folder.setTooltip ("Scan only one folder you pick (e.g. a test folder) instead of all plugin folders");
        folder.onClick = [this] {
            folderChooser = std::make_unique<FileChooser> ("Scan only this folder", File());
            folderChooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectDirectories, [this] (const FileChooser& fc) {
                const auto dir = fc.getResult();
                if (! dir.isDirectory()) return;
                /* one format after the other: a second search started at once ended the first (on a Mac the Audio Units,
                   which don't care about the folder, threw out the VST3 search every time) */
                queue.clear();
                for (auto* fmt : formats.getFormats())
                {
                    if (! fmt->canScanForPlugins() || fmt->getName() == "AudioUnit") continue;
                    auto files = fmt->searchPathsForPlugins (FileSearchPath (dir.getFullPathName()), true, false);
                    if (! files.isEmpty()) queue.push_back ({ fmt, files });
                }
                nextInQueue();
            });
        };
        scan.setTooltip ("Look for new plugins (pick the format) - plugins of any maker work in D4WN");
        scan.onClick = [this] {
            PopupMenu m;
            for (auto* fmt : formats.getFormats())
                if (fmt->canScanForPlugins())
                    m.addItem (fmt->getName(), [this, fmt] { scanner.scanFor (*fmt); });
            m.showMenuAsync (PopupMenu::Options().withTargetComponent (&scan));
        };
        clear.setTooltip ("Forget the whole list (SCAN finds them again)");
        clear.onClick = [this] { known.clear(); pluginscan::forgetSkipped (known, scanPedal(), scanRecord()); };   /* also those that crashed once: maybe updated since */
        addChildComponent (again);
        again.textHeight = 11.0f;
        again.onClick = [this] {
            const auto files = skipped();
            pluginscan::forgetSkipped (known, scanPedal(), scanRecord());
            queue.clear();
            for (auto* fmt : formats.getFormats())
            {
                StringArray mine;
                for (auto& f : files) if (fmt->canScanForPlugins() && fmt->fileMightContainThisPluginType (f)) mine.add (f);
                if (! mine.isEmpty()) queue.push_back ({ fmt, mine });
            }
            nextInQueue();
            rebuild();
        };
        openAll.setTooltip ("Open or close all folders");
        openAll.onClick = [this] {
            bool any = false;
            for (int i = 0; i < root.getNumSubItems(); ++i) any |= root.getSubItem (i)->isOpen();
            for (int i = 0; i < root.getNumSubItems(); ++i) root.getSubItem (i)->setOpen (! any);
        };
        tree.setRootItem (&root);
        tree.setRootItemVisible (false);
        tree.setDefaultOpenness (false);
        tree.setColour (TreeView::backgroundColourId, theme::BG);
        tree.setIndentSize (18);
        addAndMakeVisible (tree);
        known.addChangeListener (this);
        rebuild();
    }
    /* skipped because they crashed or hung while being looked at (only those still on the disk) */
    StringArray skipped() const
    {
        StringArray out;
        for (auto& id : known.getBlacklistedFiles()) if (! File::isAbsolutePath (id) || File (id).exists()) out.add (id);
        return out;
    }
    std::vector<std::pair<AudioPluginFormat*, StringArray>> queue;
    void nextInQueue()
    {
        if (scanner.isScanning()) { Timer::callAfterDelay (300, [sp = Component::SafePointer<PluginFolders> (this)] { if (sp != nullptr) sp->nextInQueue(); }); return; }
        if (queue.empty()) return;
        auto q = queue.front(); queue.erase (queue.begin());
        scanner.scanFor (*q.first, q.second);
        if (! queue.empty()) Timer::callAfterDelay (300, [sp = Component::SafePointer<PluginFolders> (this)] { if (sp != nullptr) sp->nextInQueue(); });
    }
    ~PluginFolders() override { known.removeChangeListener (this); tree.setRootItem (nullptr); }

    struct Row : TreeViewItem
    {
        Row (PluginFolders& o, String m, PluginDescription d, int n) : owner (o), maker (std::move (m)), desc (std::move (d)), count (n) {}
        bool mightContainSubItems() override { return count > 0; }
        int getItemHeight() const override { return count > 0 ? 28 : 22; }
        String getUniqueName() const override { return count > 0 ? "m:" + maker : desc.createIdentifierString(); }
        void paintOpenCloseButton (Graphics& g, const Rectangle<float>& area, Colour, bool) override
        {
            Path p;
            auto c = area.getCentre();
            if (isOpen()) p.addTriangle (c.x - 4, c.y - 2, c.x + 4, c.y - 2, c.x, c.y + 3);
            else          p.addTriangle (c.x - 2, c.y - 4, c.x - 2, c.y + 4, c.x + 3, c.y);
            g.setColour (isOpen() ? theme::GLOW : theme::DIM);
            g.fillPath (p);
        }
        void paintItem (Graphics& g, int w, int h) override
        {
            using namespace theme;
            auto r = Rectangle<float> (0, 0, (float) w, (float) h);
            if (count > 0)
            {
                print (g, maker.toUpperCase(), r.withTrimmedLeft (4), Justification::centredLeft, 12.5f, isOpen() ? GLOW : TEXT);
                print (g, String (count) + (count == 1 ? " plugin" : " plugins"), r.withTrimmedRight (8), Justification::centredRight, 10.5f, DIM);
            }
            else
            {
                if (isSelected()) { g.setColour (GLOW.withAlpha (0.12f)); g.fillRect (r); }
                print (g, desc.name, r.withTrimmedLeft (4), Justification::centredLeft, 11.5f, TEXT);
                print (g, String (desc.isInstrument ? "INSTRUMENT" : "EFFECT") + "   " + desc.pluginFormatName, r.withTrimmedRight (8), Justification::centredRight, 10.0f, DIM);
            }
        }
        void itemClicked (const MouseEvent& e) override
        {
            if (count > 0 && ! e.mods.isPopupMenu()) { setOpen (! isOpen()); return; }
            if (! e.mods.isPopupMenu()) return;
            PopupMenu m;
            auto& o = owner;
            if (count > 0)
            {
                const String mk = maker;
                m.addItem ("Remove all from " + mk, [&o, mk] {
                    for (auto& d : o.known.getTypes()) if (o.makerOf (d) == mk) o.known.removeType (d);
                });
            }
            else
            {
                const PluginDescription d = desc;
                m.addItem ("Remove from the list", [&o, d] { o.known.removeType (d); });
                m.addItem ("Scan again", [&o, d] {
                    for (auto* fmt : o.formats.getFormats())
                        if (fmt->getName() == d.pluginFormatName) o.scanner.scanFor (*fmt, { d.fileOrIdentifier });
                });
            }
            m.showMenuAsync ({});
        }
        PluginFolders& owner;
        String maker;
        PluginDescription desc;
        int count;
    };
    struct Root : TreeViewItem { bool mightContainSubItems() override { return true; } };

    String makerOf (const PluginDescription& d) const
    {
        auto m = d.manufacturerName.trim();
        return m.isEmpty() ? String ("UNKNOWN MAKER") : m.toUpperCase();   /* "Arturia" and "ARTURIA" are one folder */
    }
    void rebuild()
    {
        auto state = tree.getOpennessState (true);
        root.clearSubItems();
        std::map<String, Array<PluginDescription>> byMaker;
        for (auto& d : known.getTypes()) byMaker[makerOf (d)].add (d);
        StringArray makers;
        for (auto& [m, _] : byMaker) makers.add (m);
        makers.sortNatural();
        for (auto& m : makers)
        {
            auto& list = byMaker[m];
            std::sort (list.begin(), list.end(), [] (auto& a, auto& b) { return a.name.compareNatural (b.name) < 0; });
            auto* folder = new Row (*this, m, {}, list.size());
            for (auto& d : list) folder->addSubItem (new Row (*this, m, d, 0));
            root.addSubItem (folder);
        }
        if (state != nullptr) tree.restoreOpennessState (*state, true);
        total = known.getNumTypes();
        const auto skip = skipped();
        again.setVisible (! skip.isEmpty());
        if (! skip.isEmpty())
        {
            StringArray names;
            for (auto& id : skip) names.add (File::isAbsolutePath (id) ? File (id).getFileNameWithoutExtension() : id);
            again.text = "TRY " + String (skip.size()) + " SKIPPED AGAIN";
            again.setTooltip ("These crashed or did not answer while D4WN looked at them: " + names.joinIntoString (", "));
        }
        resized();
        repaint();
    }
    void changeListenerCallback (ChangeBroadcaster*) override { rebuild(); }
    void paint (Graphics& g) override
    {
        g.fillAll (theme::BG);
        theme::print (g, String (total) + " plugins from " + String (root.getNumSubItems()) + " makers  |  right-click: remove",
                      getLocalBounds().reduced (12, 10).removeFromTop (30).withTrimmedLeft (544).toFloat(), Justification::centredLeft, 10.5f, theme::DIM);
    }
    void resized() override
    {
        auto r = getLocalBounds().reduced (12, 10);
        auto top = r.removeFromTop (30);
        scan.setBounds (top.removeFromLeft (130)); top.removeFromLeft (6);
        folder.setBounds (top.removeFromLeft (130)); top.removeFromLeft (6);
        clear.setBounds (top.removeFromLeft (120)); top.removeFromLeft (6);
        openAll.setBounds (top.removeFromLeft (130));
        if (again.isVisible()) again.setBounds (r.removeFromBottom (30).removeFromLeft (230));
        r.removeFromTop (8);
        tree.setBounds (r.withTrimmedBottom (again.isVisible() ? 8 : 0));
        scanner.setBounds (0, 0, 10, 10);
    }
    AudioPluginFormatManager& formats;
    KnownPluginList& known;
    PluginListComponent scanner;
    CapButton scan { "SCAN FOR NEW", 401 }, folder { "SCAN A FOLDER", 404 }, clear { "REMOVE ALL", 402 }, openAll { "OPEN / CLOSE ALL", 403 }, again { "TRY SKIPPED AGAIN", 405 };
    std::unique_ptr<FileChooser> folderChooser;
    TreeView tree;
    Root root;
    int total = 0;
};
}

std::unique_ptr<Component> makePluginFolders (te::Engine& e, const File& dead)
{
    auto& pm = e.getPluginManager();
    return std::make_unique<PluginFolders> (pm.pluginFormatManager, pm.knownPluginList, dead);
}

/* one plugin file, no folder scan: for testing a new plugin without waiting for a big plugin folder */
void MainView::openPluginFile()
{
    chooser = std::make_unique<FileChooser> ("Open a plugin file (VST3, AU, LV2)", File(), "*.vst3;*.component;*.lv2;*.dll");
    chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::canSelectDirectories
                              | FileBrowserComponent::canSelectMultipleItems,
                          [this] (const FileChooser& fc) {
                              Array<File> fs;
                              for (auto& f : fc.getResults()) if (Session::isPluginFile (f)) fs.add (f);
                              if (! fs.isEmpty()) session.usePluginFiles (fs, nullptr);
                          });
}

void MainView::scanPlugins()
{
    auto& pm = engine.getPluginManager();
    const auto dead = scanPedal();
    pluginscan::secondChance (pm.knownPluginList, dead, scanRecord(), DAW_VERSION);
    auto* list = new PluginFolders (pm.pluginFormatManager, pm.knownPluginList, dead);
    list->setSize (760, 560);
    DialogWindow::LaunchOptions o;
    o.content.setOwned (list);
    o.dialogTitle = "Plugins - by maker";
    o.dialogBackgroundColour = theme::COAT;
    o.resizable = true;
    o.useNativeTitleBar = true;
    o.launchAsync();
}

/* SETUP: a window of its own over a darker D4WN */
void MainView::openSetup (int page)
{
    if (setupWin != nullptr) { setupWin->show (page); setupWin->toFront (true); return; }
    struct Shade : Component
    {
        std::function<void()> gone;
        void paint (Graphics& g) override { g.fillAll (Colours::black.withAlpha (0.66f)); }
        void mouseDown (const MouseEvent&) override { if (gone) gone(); }
    };
    auto shade = std::make_unique<Shade>();
    shade->gone = [this] { if (setupWin != nullptr) setupWin->close(); };
    setupShade = std::move (shade);
    addAndMakeVisible (*setupShade);
    setupShade->setBounds (getLocalBounds());
    SetupWindow::Hooks h;
    h.plugins  = [this] { scanPlugins(); };
    h.allAudio = [this] { audioSettings(); };
    h.tour     = [this] { startTour (1); };
    h.mode     = [this] { top.onMode(); };
    h.closed   = [this] { MessageManager::callAsync ([sp = Component::SafePointer<MainView> (this), w = Component::SafePointer<SetupWindow> (setupWin.get())] { if (sp != nullptr && w != nullptr && sp->setupWin.get() == w) sp->closeSetup(); }); };
    h.reopen   = [sp = Component::SafePointer<MainView> (this)] (int p) { if (sp != nullptr) sp->openSetup (p); };
    h.key      = [this] (const KeyPress& k) { return keyPressed (k); };
    setupWin = std::make_unique<SetupWindow> (session, h);
    setupWin->open (*this, page);
}

void MainView::closeSetup()
{
    setupWin.reset();
    setupShade.reset();
    grabKeyboardFocus();
}

void MainView::audioSettings()
{
    /* while this window is open the audio guard's file says so: a driver that crashes while it opens (ASIO) makes the
       next start use the default device instead of crashing again */
    struct Guarded : Component
    {
        explicit Guarded (AudioDeviceManager& dm) : sel (dm, 0, 256, 0, 256, true, true, true, false)
        {
            addAndMakeVisible (sel);
            audioOpeningFile().getParentDirectory().createDirectory();
            audioOpeningFile().replaceWithText ("Audio and MIDI window");
            setSize (560, 460);
        }
        ~Guarded() override { audioOpeningFile().deleteFile(); }
        void resized() override { sel.setBounds (getLocalBounds()); }
        AudioDeviceSelectorComponent sel;
    };
    auto* sel = new Guarded (engine.getDeviceManager().deviceManager);
    DialogWindow::LaunchOptions o;
    o.content.setOwned (sel);
    o.dialogTitle = "Audio and MIDI";
    o.dialogBackgroundColour = theme::COAT;
    o.useNativeTitleBar = true;
    o.launchAsync();
}

/* what the thing under the mouse says about itself - or, if it says nothing, what the panel it sits on says */
String MainView::tipOf (Component* c)
{
    for (auto* p = c; p != nullptr; p = p->getParentComponent())
        if (auto* tc = dynamic_cast<TooltipClient*> (p)) if (const auto t = tc->getTooltip(); t.isNotEmpty()) return t;
    return {};
}

String MainView::Balloon::getTipFor (Component& c)
{
    if (! theme::tipsAtMouse() || ModifierKeys::currentModifiers.isAnyMouseButtonDown()
        || c.isCurrentlyBlockedByAnotherModalComponent() || ! Process::isForegroundProcess()) return {};
    return tipOf (&c);
}

void MainView::HelpLine::timerCallback()
{
    String t;
    int zooms = 0;
    auto& d = Desktop::getInstance();
    if (auto* c = d.findComponentAt (d.getMousePosition()))
    {
        if (! theme::tipsAtMouse()) t = tipOf (c);
        for (auto* p = c; p != nullptr && zooms == 0; p = p->getParentComponent())
            zooms = dynamic_cast<PianoRoll*> (p) != nullptr ? 1 : dynamic_cast<Arrange*> (p) != nullptr || dynamic_cast<BeatGrid*> (p) != nullptr ? 2 : 0;
    }
    if (hintForced > 0) zooms = hintForced;
    if (zooms != zoomHere) { zoomHere = zooms; repaint(); }
    /* the controller's last word (a knob turned, a controller found) for a few seconds */
    if (auto* mv = findParentComponentOfClass<MainView>())
        if (mv->session.status.isNotEmpty() && Time::getMillisecondCounter() - mv->session.statusTime < 3500)
            t = mv->session.status;
    if (t != text) { text = t; repaint(); }
}

void MainView::HelpLine::paint (Graphics& g)
{
    g.fillAll (theme::dark (0xff0b0c0f));
    g.setColour (theme::LINE);
    g.drawHorizontalLine (0, 0, (float) getWidth());
    g.setColour (theme::GLOW);
    g.fillRect (10, 8, 5, 5);
   #if JUCE_MAC
    const String key ("Cmd");
   #else
    const String key ("Ctrl");
   #endif
    String hint = zoomHere == 0 ? String() : key + " + mouse wheel: zoom" + ("  |  " + key + (zoomHere == 2 ? " + Shift + wheel: track heights" : " + Shift + wheel: note heights"));
    const String line = text.isNotEmpty() ? text : String ("Space: play  |  R: record  |  F1-F5: workspaces  |  Shift+F: the whole song  |  Ctrl+K: find anything");
    /* the zoom on the right while the mouse is over the song or the notes - as long as the line itself leaves room */
    auto wide = [] (const String& t) { return 7.0f * (float) t.length() * 0.92f; };
    auto area = getLocalBounds().toFloat().withTrimmedLeft (24).withTrimmedRight (bugW + phoneW + 20);
    if (zoomHere != 0 && wide (line) + wide (hint) + 30.0f > area.getWidth()) hint = key + " + mouse wheel: zoom";
    if (wide (line) + wide (hint) + 30.0f > area.getWidth()) hint = {};
    if (hint.isNotEmpty()) theme::print (g, hint, area.removeFromRight (wide (hint)), Justification::centredRight, 11.5f, theme::GLOW.withAlpha (0.9f));
    theme::print (g, line, area, Justification::centredLeft, 11.5f, text.isNotEmpty() ? theme::TEXT.withAlpha (0.85f) : theme::DIM);
}

/* ------------------------------------------------------------------------------ the tour --- */
/* visible up to the window (isShowing() needs a real window, the self-test has none) */
static bool seen (Component& root, Component* c)
{
    for (; c != nullptr && c != &root; c = c->getParentComponent()) if (! c->isVisible()) return false;
    return c == &root;
}

static Rectangle<int> areaOf (Component& root, Component* c)
{
    return seen (root, c) && ! c->getLocalBounds().isEmpty() ? root.getLocalArea (c, c->getLocalBounds()) : Rectangle<int>();
}

template <class T> static T* findShowing (Component& c)
{
    for (auto* ch : c.getChildren())
    {
        if (! ch->isVisible()) continue;
        if (auto* t = dynamic_cast<T*> (ch)) return t;
        if (auto* t = findShowing<T> (*ch)) return t;
    }
    return nullptr;
}

static CapButton* capIn (Component& under, const String& text)
{
    for (auto* c : CapButton::all()) if (c->text == text && under.isParentOf (c) && seen (*under.getTopLevelComponent(), c)) return c;
    return nullptr;
}

static CapButton* capIcon (Component& under, int icon)
{
    for (auto* c : CapButton::all()) if ((int) c->icon == icon && under.isParentOf (c) && seen (*under.getTopLevelComponent(), c)) return c;
    return nullptr;
}

void MainView::offerTour()
{
    if (noTour() || Tour::offeredAlready (session)) return;
    Component::SafePointer<MainView> sp (this);
    afterOpening (1500, [sp]
    {
        if (sp == nullptr) return;
        if (sp->startCard != nullptr || sp->bugCard != nullptr || ! sp->isShowing()) { sp->offerTour(); return; }
        sp->startTour (0);
    });
}

void MainView::startTour (int from)
{
    if (! inspectorShown) showInspector (true);      /* she lives there */
    if (tour == nullptr) buildTour();
    tour->setBounds (getLocalBounds());
    tour->start (from);
}

void MainView::buildTour()
{
    tour = std::make_unique<Tour> (session);
    addChildComponent (*tour);
    auto tracks0 = std::make_shared<int> (0), clips0 = std::make_shared<int> (0);
    auto clipCount = [this] { int n = 0; for (auto* t : session.tracks()) n += t->getClips().size(); return n; };
    auto cap = [this] (const char* t) { return [this, t] { return areaOf (*this, capIn (top, t)); }; };
    auto lit = [this] (const char* t) { return [this, t] { auto* c = capIn (top, t); return c != nullptr && c->lit(); }; };
    auto& st = tour->steps;
    st.push_back ({ "Hey, I'm D4WN - Dark 4ngel. Wired. Neural. Give me two minutes and you'll know your way around in here. I light up one spot at a time - you do the clicking.", {}, {}, {}, false,
                    [this] { setView (1); } });
    st.push_back ({ "Up here you switch rooms: TRACK for your song, BEAT for patterns, LIVE for jamming, MIX for the mixer.", {},
                    [this] { Rectangle<int> r; for (auto* t : { "BEAT", "TRACK", "MIX", "RIG", "LIVE" }) { auto a = areaOf (*this, capIn (top, t)); if (! a.isEmpty()) r = r.isEmpty() ? a : r.getUnion (a); } return r; } });
    st.push_back ({ "Every instrument is waiting over here. Drag one into your song and it becomes a new track. Or right-click it.", "There's your new track - already selected.",
                    [this] { return areaOf (*this, findShowing<InstrumentZone> (track)).getUnion (areaOf (*this, findShowing<Arrange> (track))); },
                    [this, tracks0] { return session.tracks().size() > *tracks0; }, false,
                    [this, tracks0] { setView (1); *tracks0 = session.tracks().size(); } });
    st.push_back ({ "This is your song. Every track is a row, the clips sit on it. Drag a clip anywhere you like - even onto another track.", {},
                    [this] { return areaOf (*this, findShowing<Arrange> (track)); } });
    st.push_back ({ "Out of ideas? Click IDEA and I'll write a few bars onto your track.", "Not bad, huh? Click IDEA again any time for another one.",
                    [this] { return seen (*this, &track) ? getLocalArea (&track, track.ideaArea()) : Rectangle<int>(); },
                    [clipCount, clips0] { return clipCount() > *clips0; }, false,
                    [clipCount, clips0] { *clips0 = clipCount(); } });
    st.push_back ({ "Now listen to it. Hit PLAY - the space bar does the same.", "There it is.", [this] { return areaOf (*this, capIcon (top.dock, (int) CapButton::play)); },
                    [this] { return session.edit->getTransport().isPlaying(); } });
    st.push_back ({ "And STOP when you've heard enough.", {}, [this] { return areaOf (*this, capIcon (top.dock, (int) CapButton::stop)); },
                    [this] { return ! session.edit->getTransport().isPlaying(); } });
    st.push_back ({ "Zoomed in somewhere and lost? Shift+F shows the whole song again, start to end. Ctrl+K finds everything else.", {},
                    [this] { return areaOf (*this, findShowing<Arrange> (track)); } });
    st.push_back ({ "Right-click any clip: copy, split, quantize, colour - and CLIP FX. That puts effects on this one clip only. Click a spot in the ruler and the playhead jumps there; with SNAP on it lands right on the beat.", {},
                    [this] { return areaOf (*this, findShowing<Arrange> (track)); } });
    st.push_back ({ "Double-click a clip and its notes open down here in NOTES, with tools like in Cubase: drag, stretch, double-click for a note, or take the pencil. Ctrl + mouse wheel zooms right where your mouse is. And STEP up top: with the song stopped, every chord you play on your keyboard lands on the next beat - VEL decides if it keeps how hard you hit.", {},
                    [this] { return areaOf (*this, findShowing<PianoRoll> (track)); }, {}, false,
                    [this] {
                        setView (1);
                        for (auto* t : session.tracks())
                            for (auto* c : t->getClips())
                                if (auto* mc = dynamic_cast<te::MidiClip*> (c)) { session.selectClip (mc); track.setLower (TrackView::editT); return; }
                        track.setLower (TrackView::editT);
                    } });
    st.push_back ({ "On the left you see what sits on the track: the instrument, then its effects, top to bottom. Click one and it opens big at the bottom. + EFFECT adds one, or drag it over from the right.", {},
                    [this] { return areaOf (*this, &inspector.deviceList()); } });
    st.push_back ({ "And this is where I live: the inspector. It shows whatever you clicked last. And when I have a tip for you, NEXT STEP pops up down there.", {},
                    [this] { return areaOf (*this, &inspector); } });
    st.push_back ({ "Drums? Click BEAT.", "Welcome to the beat room.", cap ("BEAT"), lit ("BEAT") });
    st.push_back ({ "Every row is a sound, every window a step. Click a few and the lights go on. Drag one up or down for how hard it hits, right-click it for chance and length.", "That's a groove already.",
                    [this] { return areaOf (*this, findShowing<BeatGrid> (track)); }, {}, true,
                    [this] { if (findShowing<BeatGrid> (track) == nullptr) setView (0); } });
    st.push_back ({ "Click MIX - the mixer gets a room of its own.", {}, cap ("MIX"), lit ("MIX") });
    st.push_back ({ "Faders, pan, EQ, sends. Grab a fader and you'll hear it right away.", "Sounds better already.",
                    [this] { return areaOf (*this, &mix); }, {}, true,
                    [this] { if (! mixRoom.isVisible()) setView (2); } });
    st.push_back ({ "When you want to record: pick a track and hit REC. PRE beside it counts you in. Forgot to hit it? I listen anyway, and I will ask.", {}, [this] { return areaOf (*this, capIcon (top.dock, (int) CapButton::rec)); }, {}, false,
                    [this] { setView (1); } });
    st.push_back ({ "SETUP has your sound card, the folder your songs go to, how D4WN looks, and whether I talk to you. The tour is in there too - in case you ever miss me.", {}, cap ("SETUP") });
    st.push_back ({ "That's it. You know your way around now - go make something loud. I'll be right here." });
}

void MainView::quantizeHere()
{
    auto* roll = findShowing<PianoRoll> (track); const auto clips = session.selectedClips();
    if (clips.size() <= 1 && roll != nullptr && session.selectedClip() != nullptr) roll->quantizeSelected(); else session.quantizeClips (session.autoQuantizeGrid());
}
void MainView::showShelfTab (int t) { if (auto* z = findShowing<InstrumentZone> (track)) z->showTab (t); }
void MainView::showShelfTab (const String& name) { if (auto* z = findShowing<InstrumentZone> (track)) z->showTab (z->tabs.indexOf (name)); }
StringArray MainView::shelfTabs() { auto* z = findShowing<InstrumentZone> (track); return z != nullptr ? z->tabs : StringArray(); }
