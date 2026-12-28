#pragma once
/* THE ROBOT: uses D4WN like somebody who clicks everything, for as long as you let it. Not for users, a test:
 *     D4WN --robot seed=7 steps=3000 [plugins=/folder/with/vst3s] [only=hand|song|undo] [view=1] [quiet]
 * (tools/robot.sh starts it in a home folder of its own, with many seeds one after the other)
 * It has two sides, mixed: the "song" side calls what the buttons call (tracks, instruments, clips, undo, save and open,
 * LIVE, export ...), the "hand" side sends real mouse and keyboard events to whatever is on the screen, menus and
 * windows included. The same seed does the same things (the audio thread's timing is its own).
 * What counts as a mistake: a crash, a hang (nothing for hangSeconds), and a song that is not the same after saving and
 * opening it. Every step stands in robot.log before it is done, so the last line is the one that did it.
 * It never writes to Discord or opens a browser: robotOn() is asked there. */
#include "Session.h"
#include "Finish.h"
#include "RobotOn.h"
#include "ui/Views.h"
#include <atomic>
#include <map>
#include <set>
#include <csignal>
#include <thread>
#if JUCE_LINUX || JUCE_MAC
 #include <pthread.h>
 #include <unistd.h>
#endif

/* what a song is made of, in words: the same before it is saved and after it is opened */
inline StringArray describeSong (Session& s)
{
    StringArray d;
    d.add ("tempo " + String (s.bpm(), 2) + ", groups " + String (s.groups().size()) + ", sections " + String (s.sections().size()) + ", chords " + String (s.chords().size()) + ", vcas " + String (s.vcas().size()));
    for (auto* t : s.tracks())
    {
        String l = "track " + t->getName() + (t->isMuted (false) ? " muted" : "") + (t->isSolo (false) ? " solo" : "") + ", plugins";
        for (auto* p : t->pluginList) if (p->getName() != "CHORD MODE") /* (it follows the selected track) */ l << " " << p->getName() << (p->isEnabled() ? "" : "(off)");
        d.add (l);
        auto cs = t->getClips();
        for (auto* c : cs)
        {
            if (c->getLengthInBeats().inBeats() < 1.0e-6) continue;   /* (a take of nothing: the engine drops it when the song opens) */
            String k = "  clip " + c->getName() + " " + String (c->getStartBeat().inBeats() + 1.0e-5, 3) + " + " + String (c->getLengthInBeats().inBeats() + 1.0e-5, 3) + (c->isMuted() ? " muted" : "");
            if (auto* mc = dynamic_cast<te::MidiClip*> (c)) k << ", " << mc->getSequence().getNumNotes() << " notes";
            if (auto* sc = dynamic_cast<te::StepClip*> (c)) { if (s.linked() && ! s.rackPlays()) k = k.replace (" muted", "");   /* (the machine plays itself: BEAT is quiet) */ int on = 0; auto pat = sc->getPattern (0); for (int ch = 0; ch < sc->getChannels().size(); ++ch) for (int n = 0; n < pat.getNumNotes(); ++n) on += pat.getNote (ch, n) ? 1 : 0; k << ", " << on << " steps of " << (Session::repeats (*sc) ? pat.getNumNotes() : jmin (pat.getNumNotes(), Session::stepsOfClip (*sc))); }   /* (a pattern that does not repeat only grows, room behind the clip's end is no difference) */
            d.add (k);
        }
        int slots = 0; for (auto* sl : t->getClipSlotList().getClipSlots()) slots += sl != nullptr && sl->getClip() != nullptr ? 1 : 0;
        if (slots > 0) d.add ("  " + String (slots) + " live clips");
    }
    return d;
}

class Robot : private Timer
{
public:
    struct Setup { int64 seed = 1; int steps = 1500, view = -1; bool hand = true, song = true, undo = false, quiet = false; StringArray plugins; int hangSeconds = 90; };
    static Setup parse (const StringArray& args)
    {
        Setup s;
        for (auto& a : args)
        {
            const auto k = a.upToFirstOccurrenceOf ("=", false, false), v = a.fromFirstOccurrenceOf ("=", false, false).unquoted();
            if (k == "seed") s.seed = v.getLargeIntValue();
            if (k == "steps") s.steps = jmax (1, v.getIntValue());
            if (k == "view") s.view = v.getIntValue();
            if (k == "hang") s.hangSeconds = jmax (5, v.getIntValue());
            if (k == "plugins") s.plugins = StringArray::fromTokens (v, ":", "");
            if (k == "only") { s.hand = v == "hand"; s.song = v != "hand"; s.undo = v == "undo"; }
            if (k == "quiet") s.quiet = true;
        }
        s.plugins.removeEmptyStrings();
        return s;
    }

    Robot (Component& window, MainView& mv, Setup st, std::function<void (int)> finished)
        : win (window), v (mv), s (mv.session), set (st), done (std::move (finished)), rnd (st.seed)
    {
        robotOn() = true;
        te::MidiOutputDevice::d4wnStandIns = { "ROBOT SYNTH MIDI 1", "ROBOT BOX" };
        log = std::fopen ("robot.log", "w");
        for (auto& p : set.plugins)                                /* files, or a folder full of them */
        {
            Array<File> fs;
            if (File (p).hasFileExtension ("vst3")) fs.add (File (p));
            else fs = File (p).findChildFiles (File::findFilesAndDirectories, false, "*.vst3");
            if (! fs.isEmpty()) found.addArray (s.scanPluginFiles (fs));
        }
        note ("start: seed " + String (set.seed) + ", " + String (set.steps) + " steps, " + String (found.size()) + " plugins from outside");
        buildSongSide();
       #if JUCE_LINUX || JUCE_MAC
        mainThread = pthread_self();
       #endif
        beat = Time::getMillisecondCounter();
        watch = std::thread ([this] { watchdog(); });
        startTimer (1500);
    }
    static int memoryMb()
    {
       #if JUCE_LINUX
        const auto t = StringArray::fromTokens (File ("/proc/self/statm").loadFileAsString(), " ", "");
        return (int) (t[1].getLargeIntValue() * (int64) sysconf (_SC_PAGESIZE) / (1024 * 1024));
       #else
        return 0;
       #endif
    }
    ~Robot() override
    {
        stopTimer();
        over = true;
        if (watch.joinable()) watch.join();
        if (log != nullptr) std::fclose (log);
    }

private:
    Component& win;
    MainView& v;
    Session& s;
    Setup set;
    const File here = File::getCurrentWorkingDirectory();
    std::function<void (int)> done;
    Random rnd;
    Array<PluginDescription> found;
    FILE* log = nullptr;
    int step = 0, fails = 0, handSteps = 0, songSteps = 0, waited = 0;
    bool busy = false;
    std::atomic<uint32> beat { 0 };
    std::atomic<bool> over { false };
    std::thread watch;
   #if JUCE_LINUX || JUCE_MAC
    pthread_t mainThread {};
   #endif

    struct Act { const char* name; int weight; std::function<void()> go; };
    std::vector<Act> acts;
    int weights = 0;

    /* ------------------------------------------------------------------------------------------- the log --- */
    void note (const String& t)
    {
        if (log != nullptr) { std::fprintf (log, "%d %s\n", step, t.toRawUTF8()); std::fflush (log); }
        if (! set.quiet) { std::printf ("%d %s\n", step, t.toRawUTF8()); std::fflush (stdout); }
    }
    void fail (const String& t) { ++fails; note ("FAILED: " + t); if (set.quiet) { std::printf ("robot, seed %lld, step %d: FAILED: %s\n", (long long) set.seed, step, t.toRawUTF8()); std::fflush (stdout); } }

    void watchdog()
    {
        while (! over)
        {
            Thread::sleep (500);
            if (over || Time::getMillisecondCounter() - beat < (uint32) set.hangSeconds * 1000u) continue;
            std::printf ("robot, seed %lld, step %d: HANG - nothing for %d s\n", (long long) set.seed, step, set.hangSeconds); std::fflush (stdout);
           #if JUCE_LINUX || JUCE_MAC
            pthread_kill (mainThread, SIGABRT);       /* its stack is the interesting one */
            Thread::sleep (20000);
           #endif
            std::_Exit (86);
        }
    }

    /* ----------------------------------------------------------------------------------------- one step --- */
    void timerCallback() override
    {
        if (busy) { if (auto* mm = ModalComponentManager::getInstance(); mm->getNumModalComponents() > 0 && Time::getMillisecondCounter() - beat > 3000) { note ("closing a window that waits"); if (++waited == 1) note (SystemStats::getStackBacktrace().replace ("\n", "\n      ")); mm->cancelAllModalComponents(); PopupMenu::dismissAllActiveMenus(); } return; }
        const ScopedValueSetter<bool> sv (busy, true);
        beat = Time::getMillisecondCounter();
        if (step == 0) { closeCards(); if (s.mode() == Session::Mode::unset) { s.setupSong (Session::beats | Session::synths, Session::Mode::pro); v.applyMode(); } if (set.view >= 0) v.setView (set.view); }
        if (++step > set.steps) { finish(); return; }
        if (step % 250 == 0) note ("memory " + String (memoryMb()) + " MB, " + String (s.tracks().size()) + " tracks, " + String (allClips().size()) + " clips");
        tidyWindows();
        const bool hand = set.hand && (! set.song || rnd.nextInt (100) < 55);
        if (hand) { ++handSteps; useHand(); } else { ++songSteps; useSong(); }
        look();
        beat = Time::getMillisecondCounter();
        startTimer (rnd.nextInt (12) == 0 ? 150 + rnd.nextInt (500) : 5 + rnd.nextInt (30));    /* mostly in a hurry, sometimes it listens */
    }

    /* after every step: what has to be true of every song */
    std::set<uint64> told;
    void look()
    {
        if (s.edit == nullptr) return;
        for (auto* t : s.tracks())
        {
            String miss;
            if (t->getVolumePlugin() == nullptr) miss << " fader";
            if (t->getLevelMeterPlugin() == nullptr) miss << " meter";
            if (s.eqOf (t) == nullptr) miss << " EQ";
            if (s.compOf (t) == nullptr) miss << " COMP";
            if (miss.isNotEmpty() && told.insert (t->itemID.getRawID()).second) fail (t->getName() + " has no" + miss);
        }
    }

    void finish()
    {
        stopTimer();
        note ("the last look: save, open, compare");
        PopupMenu::dismissAllActiveMenus();
        ModalComponentManager::getInstance()->cancelAllModalComponents();
        if (s.exporting()) s.cancelExport();
        roundTrip();
        std::printf ("robot, seed %lld: %d steps (%d by hand, %d on the song), %d mistakes, %d MB\n", (long long) set.seed, set.steps, handSteps, songSteps, fails, memoryMb());
        std::fflush (stdout);
        over = true;
        auto d = done; const int f = fails;
        MessageManager::callAsync ([d, f] { d (f); });
    }

    /* cards over the whole window (start, bug, setup) would keep the hand busy for ever: closed again after a while */
    int cardSince = 0;
    void closeCards() { v.closeCardsForRobot(); }
    void tidyWindows()
    {
        if (step - cardSince > 60) { cardSince = step; closeCards(); if (ModalComponentManager::getInstance()->getNumModalComponents() > 0 && rnd.nextInt (2) == 0) ModalComponentManager::getInstance()->cancelAllModalComponents(); }
        /* file dialogs: nothing on this computer is to be overwritten */
        for (int i = Desktop::getInstance().getNumComponents(); --i >= 0;)
            if (auto* c = Desktop::getInstance().getComponent (i))
                if (dynamic_cast<FileChooserDialogBox*> (c) != nullptr) { note ("closing a file dialog"); c->exitModalState (0); }
    }

    /* ------------------------------------------------------------------------------------------ the hand --- */
    void collect (Component* c, Array<Component*>& all)
    {
        if (c == nullptr || ! c->isVisible() || c->getWidth() < 3 || c->getHeight() < 3) return;
        all.add (c);
        for (auto* k : c->getChildren()) collect (k, all);
    }
    /* a window to use: menus and dialogs first, they are in front of everything */
    Component* pickWindow()
    {
        Array<Component*> small;
        for (int i = 0; i < Desktop::getInstance().getNumComponents(); ++i)
            if (auto* c = Desktop::getInstance().getComponent (i))
                if (c->isShowing() && c != &win && c->getPeer() != nullptr && dynamic_cast<TooltipWindow*> (c) == nullptr) small.add (c);
        if (! small.isEmpty() && rnd.nextInt (10) < 7) return small[rnd.nextInt (small.size())];
        return &win;
    }
    void send (ComponentPeer& p, Point<float> at, ModifierKeys m, int64 time)
    {
        ModifierKeys::currentModifiers = m;
        p.handleMouseEvent (MouseInputSource::InputSourceType::mouse, at, m, MouseInputSource::defaultPressure, MouseInputSource::defaultOrientation, time);
    }
    void useHand()
    {
        if (rnd.nextInt (100) < 14) { key(); return; }
        auto* w = pickWindow();
        Array<Component*> all;
        collect (w, all);
        if (all.isEmpty()) return;
        Component::SafePointer<Component> c = all[rnd.nextInt (all.size())];
        auto local = Point<int> (rnd.nextInt (c->getWidth()), rnd.nextInt (c->getHeight()));
        Component::SafePointer<Component> top = w;
        auto place = [&] (Component& from, Point<int> q) { return w->getLocalPoint (&from, q).toFloat(); };
        const auto a = place (*c, local);
        if (! w->getLocalBounds().toFloat().contains (a)) return;
        const int what = rnd.nextInt (100);
        ModifierKeys keys;
        if (const int k = rnd.nextInt (20); k < 3) keys = ModifierKeys (k == 0 ? ModifierKeys::shiftModifier : k == 1 ? ModifierKeys::commandModifier : ModifierKeys::altModifier);
        const String who = String (typeid (*c).name()).retainCharacters ("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789").substring (0, 40) + " " + String ((int) a.x) + "," + String ((int) a.y);
        auto time = Time::currentTimeMillis();
        auto alive = [&] { return top != nullptr && top->getPeer() != nullptr; };
        auto press = [&] (ModifierKeys b, Point<float> q) { if (alive()) send (*top->getPeer(), q, keys.withoutMouseButtons().withFlags (b.getRawFlags()), time += 8); };
        const ModifierKeys left (ModifierKeys::leftButtonModifier), right (ModifierKeys::rightButtonModifier), none;
        if (what < 52)
        {
            const int n = what < 12 ? 2 : 1;                       /* twice: a double-click */
            note ("hand " + String (n == 2 ? "double-click " : "click ") + who);
            press (none, a);
            for (int i = 0; i < n; ++i) { press (left, a); press (none, a); }
        }
        else if (what < 64)
        {
            note ("hand right-click " + who);
            press (none, a); press (right, a); press (none, a);
        }
        else if (what < 90)
        {
            /* a drag: somewhere near, or right across the window */
            const auto far = rnd.nextInt (3) == 0;
            const auto wb = w->getLocalBounds().toFloat();
            const auto b = far ? Point<float> (rnd.nextFloat() * wb.getWidth(), rnd.nextFloat() * wb.getHeight())
                               : a + Point<float> ((float) rnd.nextInt (161) - 80.0f, (float) rnd.nextInt (161) - 80.0f);
            note ("hand drag " + who + " to " + String ((int) b.x) + "," + String ((int) b.y));
            press (none, a); press (left, a);
            const int n = 3 + rnd.nextInt (6);
            for (int i = 1; i <= n; ++i) press (left, a + (b - a) * ((float) i / (float) n));
            press (none, b);
        }
        else
        {
            MouseWheelDetails d; d.deltaX = 0; d.deltaY = rnd.nextFloat() - 0.5f; d.isReversed = false; d.isSmooth = false; d.isInertial = false;
            note ("hand wheel " + who);
            press (none, a);
            if (alive()) { ModifierKeys::currentModifiers = keys; for (int i = 0; i < 3 && alive(); ++i) top->getPeer()->handleMouseWheel (MouseInputSource::InputSourceType::mouse, a, time += 8, d); }
        }
        ModifierKeys::currentModifiers = {};
    }
    void key()
    {
        struct K { int code; int mods; juce_wchar c; };
        const int cmd = ModifierKeys::commandModifier, sh = ModifierKeys::shiftModifier, alt = ModifierKeys::altModifier;
        const K ks[] = { { KeyPress::spaceKey, 0, ' ' }, { KeyPress::spaceKey, 0, ' ' }, { KeyPress::F1Key, 0, 0 }, { KeyPress::F2Key, 0, 0 }, { KeyPress::F3Key, 0, 0 }, { KeyPress::F5Key, 0, 0 },
                         { KeyPress::F6Key, 0, 0 }, { KeyPress::F7Key, 0, 0 }, { KeyPress::escapeKey, 0, 0 }, { KeyPress::escapeKey, sh, 0 }, { KeyPress::deleteKey, 0, 0 }, { KeyPress::returnKey, 0, '\r' },
                         { KeyPress::leftKey, 0, 0 }, { KeyPress::rightKey, 0, 0 }, { KeyPress::upKey, 0, 0 }, { KeyPress::downKey, 0, 0 }, { KeyPress::upKey, sh, 0 }, { KeyPress::homeKey, 0, 0 },
                         { 'z', cmd, 0 }, { 'z', cmd, 0 }, { 'z', cmd | sh, 0 }, { 'y', cmd, 0 }, { 'a', cmd, 0 }, { 'c', cmd, 0 }, { 'x', cmd, 0 }, { 'v', cmd, 0 }, { 'd', cmd, 0 }, { 'k', cmd, 0 },
                         { 'r', 0, 'r' }, { 'o', 0, 'o' }, { 'l', 0, 'l' }, { 'm', 0, 'm' }, { 'q', 0, 'q' }, { 'j', 0, 'j' }, { 'g', 0, 'g' }, { 'h', 0, 'h' }, { 'g', sh, 'G' }, { 'f', sh, 'F' },
                         { 'x', alt, 0 }, { '1', 0, '1' }, { '2', 0, '2' }, { '3', 0, '3' }, { '4', 0, '4' }, { '5', 0, '5' }, { '6', 0, '6' }, { '7', 0, '7' }, { '8', 0, '8' }, { 'r', cmd | sh, 0 } };
        const auto k = ks[rnd.nextInt ((int) std::size (ks))];
        const KeyPress kp (k.code, ModifierKeys (k.mods), k.c);
        note ("key " + kp.getTextDescription());
        auto* w = pickWindow();
        if (auto* p = w->getPeer())
        {
            if (Component::getCurrentlyFocusedComponent() == nullptr) w->grabKeyboardFocus();
            ModifierKeys::currentModifiers = ModifierKeys (k.mods);
            p->handleKeyPress (kp);
            ModifierKeys::currentModifiers = {};
        }
    }

    /* ------------------------------------------------------------------------------------------ the song --- */
    /* what the mixer and the inspector offer to remove: not the fader, the meter, the sends, D4WN's own EQ and COMP */
    static bool canGo (te::Plugin& q)
    {
        return ! Session::isHiddenPlugin (q) && ! q.isSynth() && dynamic_cast<te::VolumeAndPanPlugin*> (&q) == nullptr && dynamic_cast<te::LevelMeterPlugin*> (&q) == nullptr
            && dynamic_cast<te::AuxSendPlugin*> (&q) == nullptr && dynamic_cast<te::AuxReturnPlugin*> (&q) == nullptr;
    }
    te::AudioTrack* anyTrack() { auto t = s.tracks(); return t.isEmpty() ? nullptr : t[rnd.nextInt (t.size())]; }
    Array<te::Clip*> allClips() { Array<te::Clip*> all; for (auto* t : s.tracks()) for (auto* c : t->getClips()) all.add (c); return all; }
    te::Clip* anyClip() { auto a = allClips(); return a.isEmpty() ? nullptr : a[rnd.nextInt (a.size())]; }
    double anyBeat (int bars = 16) { return (double) rnd.nextInt (bars * 16) * 0.25; }
    void pickClips() { Array<te::Clip*> some; for (auto* c : allClips()) if (rnd.nextInt (3) == 0) some.add (c); if (auto* c = anyClip()) some.addIfNotAlreadyThere (c); s.setClipSelection (some); }
    const PluginDescription* anyInstrument() { Array<const PluginDescription*> i; for (auto& d : found) if (d.isInstrument) i.add (&d); return i.isEmpty() || rnd.nextInt (3) == 0 ? nullptr : i[rnd.nextInt (i.size())]; }
    PluginDescription anyEffect()
    {
        Array<PluginDescription> e;
        for (auto& d : found) if (! d.isInstrument) e.add (d);
        e.add (Session::voiceTuneDesc());
        for (int k = 0; k < notefx::numKinds; ++k) e.add (Session::noteFxDesc (k));
        return e[rnd.nextInt (e.size())];
    }
    File songFile (int n) { return Session::songsFolder().getChildFile ("Robot " + String (n) + ".d4wn"); }

    StringArray describe() { return describeSong (s); }
    void roundTrip()
    {
        if (s.edit == nullptr || s.exporting()) return;
        s.stop();
        const auto f = songFile (rnd.nextInt (3));
        s.saveTo (f);
        const auto before = describe();
        if (! f.existsAsFile()) { fail ("the song was not written: " + s.status); return; }
        if (! s.load (f)) { fail ("the song just saved does not open"); return; }
        const auto after = describe();
        if (before != after)
        {
            int n = 0;
            auto only = [this, &n] (const StringArray& x, StringArray y, const char* what) { n = 0; for (auto& l : x) { const int at = y.indexOf (l); if (at >= 0) y.remove (at); else if (++n <= 6) note (what + l); } };
            only (before, after, "  only before: "); int all = n;
            only (after, before, "  only after:  "); all += n;
            if (all == 0) return;   /* (the same clips, only listed in another order) */
            fail ("the song is not the same after saving and opening it");
            f.copyFileTo (here.getChildFile ("robot-" + String (set.seed) + "-" + String (step) + ".d4wn"));
        }
    }

    void useSong()
    {
        /* a menu or a question is open: nobody gets to the song behind it - it is answered or closed first */
        if (ModalComponentManager::getInstance()->getNumModalComponents() > 0 || PopupMenu::dismissAllActiveMenus())
        {
            note ("closing what is open");
            ModalComponentManager::getInstance()->cancelAllModalComponents();
            return;
        }
        int w = rnd.nextInt (weights);
        for (auto& a : acts)
            if ((w -= a.weight) < 0)
            {
                note (String ("song ") + a.name);
                if (s.edit == nullptr) return;
                if (set.undo && ! noUndo.contains (a.name)) checkUndo (a); else a.go();
                return;
            }
    }

    /* only=undo: one UNDO takes a step back completely, one REDO brings it back */
    const StringArray noUndo { "UNDO", "REDO", "save and open, compare", "open another song", "a new song", "time machine", "play or stop", "record", "stop", "autosave", "export, bounce, or stop that", "CAPTURE",
                               "BEGINNER or PRO", "a mode in words", "another view", "another tab", "a plugin's window", "MASTERING", "another sample rate or buffer", "LIVE plays", "keys", "the window's size", "AUTO writes", "mix A and B", "mute or solo", "arm" };
    std::map<String, int> undoWrong;
    static String firstDifference (const StringArray& a, const StringArray& b) { for (int i = 0; i < jmax (a.size(), b.size()); ++i) if (a[i] != b[i]) return "was '" + a[i].trim() + "', is '" + b[i].trim() + "'"; return {}; }
    void checkUndo (Act& a)
    {
        s.stop();
        auto& um = s.edit->getUndoManager();
        um.beginNewTransaction();
        const auto was = describe();
        a.go();
        const auto now = describe();
        if (now == was || &um != &s.edit->getUndoManager()) return;
        um.beginNewTransaction();
        s.stepBack();
        const auto back = describe();
        if (back != was && undoWrong[a.name]++ < 2) fail (String ("UNDO after '") + a.name + "': " + firstDifference (was, back));
        s.stepBack (true);
        const auto again = describe();
        if (again != now && undoWrong[String (a.name) + " (redo)"]++ < 2) fail (String ("REDO after '") + a.name + "': " + firstDifference (now, again));
    }

    void buildSongSide()
    {
        auto add = [this] (const char* n, int weight, std::function<void()> f) { acts.push_back ({ n, weight, std::move (f) }); weights += weight; };
        /* tracks */
        add ("add a synth track", 8, [this] { if (s.tracks().size() < 24) s.selectTrack (s.addTrack (anyInstrument())); });
        add ("add an audio track", 3, [this] { if (s.tracks().size() < 24) s.addAudioTrack(); });
        add ("add a drum rack", 3, [this] { if (s.rackCount() < 4) s.newDrumRack(); });
        add ("delete a track", 6, [this] { s.deleteTrack (anyTrack()); });
        add ("select a track", 12, [this] { s.selectTrack (anyTrack()); });
        add ("another instrument", 8, [this] { if (auto* t = anyTrack()) if (Session::isInstrumentTrack (*t)) s.setInstrument (*t, anyInstrument()); });
        add ("a drum machine", 3, [this] { for (auto& d : found) if (d.isInstrument && Session::isLinkMachine (d.name) && s.tracks().size() < 24) { s.addMachine (d); return; } });
        add ("BEAT's sound source", 3, [this] { auto* d = anyInstrument(); s.setBeatInstrument (d); });
        /* external synths: their ports are stand-ins, there is no real one here */
        add ("add an external synth", 3, [this] { if (s.tracks().size() < 24) { const auto p = s.externalPorts(); const auto d = Session::externalDesc (p.isEmpty() || rnd.nextInt (4) == 0 ? String() : p[rnd.nextInt (p.size())]); s.addTrack (&d); } });
        add ("turn an external synth", 6, [this] {
            const auto h = s.hardwareTracks(); if (h.isEmpty()) return;
            auto& t = *h[rnd.nextInt (h.size())]; const auto p = s.externalPorts(), in = s.audioInputs();
            switch (rnd.nextInt (8))
            {
                case 0: if (! p.isEmpty()) s.setHardwareOut (t, p[rnd.nextInt (p.size())]); break;
                case 1: s.setHardwareIn (t, in.isEmpty() || rnd.nextInt (3) == 0 ? String() : in[rnd.nextInt (in.size())]); break;
                case 2: s.setChannel (t, rnd.nextInt (17)); break;
                case 3: s.setExternalMs (t, rnd.nextInt (60)); break;
                case 4: if (! set.undo) s.recordExternals ({ &t }); break;       /* (these two go on for a while: nothing to compare yet) */
                case 5: if (! set.undo) s.measureExternal (t); break;
                case 6: s.setExternalLive (t, rnd.nextBool()); break;
                default: if (auto* x = instrumentOf (t)) openPluginWindow (*x); break;
            } });
        add ("mute or solo", 6, [this] { if (auto* t = anyTrack()) { if (rnd.nextBool()) t->setMute (! t->isMuted (false)); else t->setSolo (! t->isSolo (false)); } });
        add ("arm", 4, [this] { if (auto* t = anyTrack(); t != nullptr && ! Session::isReturnTrack (*t)) s.setArmed (*t, ! s.isArmed (*t)); });
        add ("move a track", 4, [this] { auto* a = anyTrack(); auto* b = anyTrack(); if (a != nullptr && b != nullptr && a != b) s.moveTrackNextTo (*a, *b, rnd.nextBool()); });
        add ("a group", 4, [this] { Array<te::AudioTrack*> m; for (auto* t : s.tracks()) if (rnd.nextInt (3) == 0) m.add (t); if (m.size() > 1) s.makeGroup (m, "Group"); });
        add ("into a group, out of it", 5, [this] { auto g = s.groups(); auto* t = anyTrack(); if (t == nullptr) return; if (! g.isEmpty() && rnd.nextBool()) s.addToGroup (*t, *g[rnd.nextInt (g.size())]); else s.leaveGroup (*t); });
        add ("a group goes or closes", 3, [this] { auto g = s.groups(); if (g.isEmpty()) return; auto* f = g[rnd.nextInt (g.size())]; if (rnd.nextBool()) s.ungroup (*f); else s.setGroupClosed (*f, ! s.groupClosed (*f)); });
        add ("lanes for takes", 2, [this] { if (auto* t = anyTrack()) s.showTakes (*t, rnd.nextBool()); });
        add ("comping", 8, [this] {
            Array<te::Clip*> c; for (auto* t : s.tracks()) if ((bool) t->state.getProperty ("d4wnTakes", false)) for (auto* x : t->getClips()) c.add (x);
            if (c.isEmpty()) return;
            auto& x = *c[rnd.nextInt (c.size())]; const double at = anyBeat();
            switch (rnd.nextInt (6)) { case 0: s.compTake (x); break; case 1: s.compWholeTake (x); break; case 2: s.deleteTake (x); break; case 3: if (auto* t = dynamic_cast<te::AudioTrack*> (x.getTrack())) s.deleteSilentTakes (*t); break; default: s.compRange (x, at, at + 0.25 * (1 + rnd.nextInt (16))); } });
        add ("notes of another track", 3, [this] { auto* a = anyTrack(); auto* b = anyTrack(); if (a != nullptr && ! s.isRack (*a) && Session::isInstrumentTrack (*a)) s.setNotesFrom (*a, rnd.nextInt (3) == 0 ? nullptr : b); });
        add ("a track preset there and back", 2, [this] { if (auto* t = anyTrack()) if (s.saveTrackPreset (*t, "robot") && s.tracks().size() < 24) s.loadTrackPreset (Session::trackPresetFolder().getChildFile ("robot.d4track")); });
        /* effects, the channel */
        add ("an effect", 10, [this] { if (auto* t = anyTrack()) if (t->pluginList.size() < 14) s.addEffect (*t, anyEffect()); });
        add ("an effect goes", 6, [this] { if (auto* t = anyTrack()) { Array<te::Plugin*> p; for (auto* q : t->pluginList) if (canGo (*q)) p.add (q); if (! p.isEmpty()) p[rnd.nextInt (p.size())]->deleteFromParent(); } });
        add ("an effect on or off", 4, [this] { if (auto* t = anyTrack()) if (t->pluginList.size() > 0) { auto* p = t->pluginList[rnd.nextInt (t->pluginList.size())]; p->setEnabled (! p->isEnabled()); } });
        add ("knobs", 14, [this] {
            if (auto* t = anyTrack()) if (t->pluginList.size() > 0)
            {
                auto* p = t->pluginList[rnd.nextInt (t->pluginList.size())];
                auto ps = p->getAutomatableParameters();
                for (int i = 0; i < 4 && ps.size() > 0; ++i) { auto* q = ps[rnd.nextInt (ps.size())]; q->setNormalisedParameter (rnd.nextFloat(), sendNotification); }
            } });
        add ("EQ and COMP", 4, [this] { auto* t = anyTrack(); if (t == nullptr) return; if (auto* c = s.compOf (t)) Session::setComp (*c, rnd.nextInt (5), rnd.nextFloat()); });
        add ("MATCH", 2, [this] { if (auto* t = anyTrack()) for (auto* p : t->pluginList.getPlugins()) if (match::can (*p) && rnd.nextBool()) { if (match::isOn (*p) && rnd.nextBool()) match::listenAgain (*p); else match::set (*p, ! match::isOn (*p)); } });
        add ("AUTO GAIN", 2, [this] {
            if (s.edit->getTransport().isPlaying() || s.edit->getTransport().isRecording()) return;
            s.gain->start();
            std::vector<float> x (24000); const float amp = 0.02f + 0.9f * rnd.nextFloat();
            for (size_t i = 0; i < x.size(); ++i) x[i] = amp * (float) std::sin ((double) i * 0.05);
            for (auto* t : s.tracks()) if (auto* e = s.eqOf (t); e != nullptr && rnd.nextBool()) for (int i = 0; i < 4; ++i) e->meter.push (x.data(), x.data(), (int) x.size(), 48000.0);
            const auto p = s.gain->plan (rnd.nextInt (gain::numTargets), rnd.nextBool(), {});
            s.gain->stop();
            s.gain->apply (p);
        });
        add ("PUMP, GATE, PRE", 4, [this] { auto* t = anyTrack(); if (t == nullptr) return; const int k = rnd.nextInt (4); if (k == 0) s.ensurePump (*t); else if (k == 1) s.pumpAllOff(); else if (k == 2) s.ensurePre (*t); else s.duckTo (*t, rnd.nextInt (3)); });
        add ("sends", 5, [this] { if (auto* t = anyTrack()) s.setSendLevel (*t, rnd.nextInt (2), rnd.nextFloat()); });
        add ("sidechain", 3, [this] { auto* a = anyTrack(); auto* b = anyTrack(); if (a != nullptr && a != b) s.setSidechain (*a, rnd.nextInt (3) == 0 ? nullptr : b); });
        add ("LOW CUT, PRINT", 2, [this] { if (auto* t = anyTrack()) { if (rnd.nextBool()) s.toggleLowCut (*t); else if (s.canPrint (*t)) s.setPrinting (*t, ! s.isPrinting (*t)); } });
        add ("MODS", 5, [this] {
            auto* t = anyTrack(); if (t == nullptr || t->getModifierList() == nullptr) return;
            auto mods = t->getModifierList()->getModifiers();
            if (mods.isEmpty() || (rnd.nextInt (3) == 0 && mods.size() < 4)) { const Identifier* id[] = { &te::IDs::LFO, &te::IDs::STEP, &te::IDs::RANDOM, &te::IDs::ENVELOPEFOLLOWER, &te::IDs::MIDITRACKER }; t->getModifierList()->insertModifier (ValueTree (*id[rnd.nextInt (5)]), -1, nullptr); s.selectTrack (t); v.showLowerTab (2); return; }
            auto m = mods[rnd.nextInt (mods.size())];
            if (rnd.nextInt (5) == 0) { m->remove(); return; }
            if (t->pluginList.size() == 0) return;
            auto ps = t->pluginList[rnd.nextInt (t->pluginList.size())]->getAutomatableParameters();
            if (ps.size() > 0) ps[rnd.nextInt (ps.size())]->addModifier (*m, rnd.nextFloat()); });
        add ("LIVE plays", 5, [this] {
            Array<te::Clip*> in; for (auto* t : s.tracks()) for (auto* sl : t->getClipSlotList().getClipSlots()) if (sl != nullptr && sl->getClip() != nullptr) in.add (sl->getClip());
            if (in.isEmpty()) return;
            auto* c = in[rnd.nextInt (in.size())];
            if (auto h = c->getLaunchHandle()) { if (rnd.nextInt (3) == 0) h->stop ({}); else { if (auto* t = dynamic_cast<te::AudioTrack*> (c->getTrack())) t->playSlotClips = true; h->play ({}); if (! s.edit->getTransport().isPlaying()) s.startPlay(); } } });
        add ("VCA", 3, [this] { auto a = s.vcas(); const int k = rnd.nextInt (4); if (a.isEmpty() || (k == 0 && a.size() < 4)) { s.addVca(); return; } auto& q = a.getReference (rnd.nextInt (a.size())); if (k == 1) s.deleteVca (q.id); else if (k == 2) s.setVcaDb (q.id, rnd.nextFloat() * 20.0f - 12.0f); else if (auto* t = anyTrack()) s.assignVca (*t, q.id); });
        add ("mix A and B", 3, [this] { if (rnd.nextInt (3) == 0) s.copyMixVersion(); else s.selectMixVersion (rnd.nextInt (2)); });
        /* clips */
        add ("a clip with notes", 10, [this] { if (auto* t = anyTrack()) if (Session::isInstrumentTrack (*t) && allClips().size() < 120) if (auto* c = s.addClip (*t, te::BeatPosition::fromBeats (anyBeat()), te::BeatDuration::fromBeats (1 + rnd.nextInt (16)))) for (int i = 0; i < 12; ++i) c->getSequence().addNote (36 + rnd.nextInt (48), te::BeatPosition::fromBeats (rnd.nextInt (32) * 0.25), te::BeatDuration::fromBeats (0.25 + rnd.nextInt (8) * 0.25), 40 + rnd.nextInt (87), 0, &s.edit->getUndoManager()); });
        add ("IDEA", 8, [this] {
            if (allClips().size() > 120 || s.tracks().size() > 20) return;
            Session::IdeaChoice c; c.genre = rnd.nextInt (Session::ideaNames (0).size()); c.parts = 1u << rnd.nextInt (Session::ipCount); if (rnd.nextBool()) c.parts |= 1u << rnd.nextInt (Session::ipCount);
            c.section = rnd.nextInt (11) - 1; c.mood = rnd.nextInt (3); c.energy = rnd.nextInt (3); c.bars = 1 << rnd.nextInt (4); c.key = rnd.nextInt (13) - 1; c.tempo = rnd.nextInt (3) == 0; c.variation = rnd.nextInt (50);
            s.makeIdea (c); });
        add ("IDEA again", 2, [this] { s.undoIdea(); });
        add ("pick clips", 12, [this] { pickClips(); });
        add ("copy or cut", 6, [this] { if (rnd.nextBool()) s.copyClips(); else s.cutClips(); });
        add ("paste", 6, [this] { if (allClips().size() < 120) s.pasteClips(); });
        add ("duplicate", 6, [this] { if (allClips().size() < 120) s.duplicateClips (1 + rnd.nextInt (3)); });
        add ("delete clips", 5, [this] { s.deleteClips(); });
        add ("split and glue", 8, [this] { auto* c = anyClip(); if (c == nullptr) return; if (rnd.nextBool()) { if (allClips().size() < 160) s.splitClipsAt (c->getStartBeat().inBeats() + c->getLengthInBeats().inBeats() * rnd.nextFloat(), c); } else if (rnd.nextBool()) s.glueToNext (*c); else s.glueClips(); });
        add ("mute, erase, colour, stretch", 6, [this] { auto* c = anyClip(); if (c == nullptr) return; const int k = rnd.nextInt (4); if (k == 0) s.muteClips(); else if (k == 1) s.eraseClip (*c); else if (k == 2) s.colourClips (Colour ((uint32) rnd.nextInt()).withAlpha (1.0f)); else s.stretchClip (*c, 0.5 + rnd.nextInt (32) * 0.5); });
        add ("move or trim a clip", 8, [this] { auto* c = anyClip(); if (c == nullptr) return; auto& ts = s.edit->tempoSequence; if (rnd.nextBool()) c->setStart (ts.toTime (te::BeatPosition::fromBeats (anyBeat())), false, true); else c->setEnd (ts.toTime (te::BeatPosition::fromBeats (c->getStartBeat().inBeats() + 0.25 + anyBeat (4))), rnd.nextBool()); });
        add ("onto another track", 5, [this] { auto* c = anyClip(); auto* t = anyTrack(); if (c != nullptr && t != nullptr && s.clipFits (*c, *t) && allClips().size() < 160) s.copyClipTo (*c, *t, anyBeat()); });
        add ("a range", 5, [this] { const double a = anyBeat(), b = a + 1 + anyBeat (4); Array<te::AudioTrack*> t; for (auto* q : s.tracks()) if (rnd.nextBool()) t.add (q); const int k = rnd.nextInt (3); if (k == 0) s.rangeSplit (a, b, t); else if (k == 1) s.rangeDelete (a, b, t, rnd.nextBool()); else s.rangeSelect (a, b, t); });
        add ("swing, quantize", 4, [this] { if (rnd.nextBool()) s.swingClips (0.25, rnd.nextFloat()); else s.quantizeClips (0.25); });
        add ("an effect on a clip", 3, [this] { if (auto* c = anyClip()) s.addClipEffect (*c, anyEffect()); });
        add ("a variation, into LIVE", 4, [this] { auto* c = anyClip(); if (c == nullptr) return; if (rnd.nextBool()) s.mutateClip (*c, rnd.nextInt (8)); else { pickClips(); s.clipsToSlots(); } });
        /* BEAT */
        add ("steps", 12, [this] { if (auto* c = s.stepClip()) { auto p = c->getPattern (0); const int n = c->getChannels().size(); for (int i = 0; i < 6 && n > 0 && p.getNumNotes() > 0; ++i) { const int ch = rnd.nextInt (n), st = rnd.nextInt (p.getNumNotes()); p.setNote (ch, st, ! p.getNote (ch, st)); } } });
        add ("a step's extras", 6, [this] { const int ch = rnd.nextInt (8), st = rnd.nextInt (32); const int k = rnd.nextInt (3); if (k == 0) s.setStepExtra (ch, st, rnd.nextBool(), rnd.nextFloat()); else if (k == 1) s.setKitLock (ch, st, rnd.nextInt (6) - 1, rnd.nextFloat() - 0.2f); else s.setLaneMuted (ch, rnd.nextBool()); });
        add ("a pattern's length", 4, [this] { if (auto* c = s.stepClip()) s.setPatternLength (*c, 1 + rnd.nextInt (128)); });
        add ("another pattern", 4, [this] { if (auto* t = s.beatTrack()) s.addPattern (*t, anyBeat(), 4 + rnd.nextInt (4) * 4); });
        add ("REPEAT", 2, [this] { if (auto* t = s.beatTrack()) s.setRepeat (*t, rnd.nextBool()); });
        add ("the kit", 4, [this] { if (auto* k = s.kit()) { const int w = rnd.nextInt (3); if (w == 0) Session::applyKitStyle (*k, rnd.nextInt (5)); else if (w == 1) Session::applyErrorKit (*k, rnd.nextInt (Session::numErrorKits())); else s.duplicateLane (rnd.nextInt (8)); } });
        add ("a lane or the rack onto tracks", 2, [this] { if (s.tracks().size() > 12) return; if (rnd.nextInt (4) == 0) s.rackToChannels(); else s.laneToOwnTrack (rnd.nextInt (8)); });
        /* time */
        add ("play or stop", 16, [this] { s.togglePlay(); });
        add ("stop", 5, [this] { s.stop(); });
        add ("record", 6, [this] { if (rnd.nextInt (3) == 0) s.setRecMode (rnd.nextInt (4)); s.toggleRecord(); });
        add ("LOOP", 6, [this] { s.toggleLoop(); });
        add ("a new loop", 4, [this] { const double a = anyBeat(); auto& ts = s.edit->tempoSequence; s.edit->getTransport().setLoopRange ({ ts.toTime (te::BeatPosition::fromBeats (a)), ts.toTime (te::BeatPosition::fromBeats (a + 0.5 + anyBeat (4))) }); });
        add ("the playhead jumps", 8, [this] { s.edit->getTransport().setPosition (s.edit->tempoSequence.toTime (te::BeatPosition::fromBeats (anyBeat (24)))); });
        add ("tempo", 5, [this] { s.setBpm (40.0 + rnd.nextInt (200)); });
        add ("keys", 10, [this] { s.keysNote (36 + rnd.nextInt (48), rnd.nextInt (3) != 0); });
        add ("CAPTURE", 3, [this] { if (rnd.nextBool()) s.captureMidi(); else s.catchLastMinutes(); });
        add ("panic", 2, [this] { s.panic(); });
        add ("AUTO writes", 3, [this] { auto& a = s.edit->getAutomationRecordManager(); a.setWritingAutomation (! a.isWritingAutomation()); s.syncAutomationMode(); });
        /* chords, sections, scenes */
        add ("chords", 5, [this] { const int k = rnd.nextInt (4); if (k < 2) s.addChord (anyBeat(), 4); else if (k == 2) { pickClips(); s.fitClipsToChords(); } else if (auto* t = anyTrack()) if (Session::isInstrumentTrack (*t)) s.chordClip (*t); });
        add ("CHORD MODE", 2, [this] { s.setChordMode (! s.chordModeOn()); });
        add ("sections", 6, [this] { auto a = s.sections(); const int k = rnd.nextInt (5); if (a.isEmpty() || k == 0) { if (a.size() < 10) s.addSection (anyBeat(), 4 + rnd.nextInt (4) * 4); return; } auto& c = *a[rnd.nextInt (a.size())]; if (k == 1 && allClips().size() < 120) s.duplicateSection (c); else if (k == 2) s.deleteSection (c); else if (k == 3) s.moveSection (c, rnd.nextBool()); else s.loopSection (c); });
        add ("a scene's mix and chords", 3, [this] { const int n = rnd.nextInt (8), k = rnd.nextInt (3); if (k == 0) s.storeSceneMix (n); else if (k == 1) s.storeSceneChords (n); else s.recallSceneChords (n); });
        add ("another sample rate or buffer", 1, [this] {
            auto& dm = s.engine.getDeviceManager().deviceManager;
            auto* d = dm.getCurrentAudioDevice(); if (d == nullptr) return;
            auto set2 = dm.getAudioDeviceSetup();
            const auto rates = d->getAvailableSampleRates(); const auto sizes = d->getAvailableBufferSizes();
            Array<double> good; for (auto r : rates) if (r >= 44100.0 && r <= 96000.0) good.add (r);
            Array<int> sz; for (auto z : sizes) if (z >= 128 && z <= 2048) sz.add (z);
            if (! good.isEmpty() && rnd.nextInt (3) != 0) set2.sampleRate = good[rnd.nextInt (good.size())]; else if (! sz.isEmpty()) set2.bufferSize = sz[rnd.nextInt (sz.size())];
            dm.setAudioDeviceSetup (set2, true);
            note ("  " + String (set2.sampleRate, 0) + " Hz, " + String (set2.bufferSize)); });
        /* undo, the song itself */
        add ("UNDO", 22, [this] { for (int i = 1 + rnd.nextInt (6); --i >= 0;) s.stepBack(); });
        add ("REDO", 10, [this] { for (int i = 1 + rnd.nextInt (4); --i >= 0;) s.stepBack (true); });
        add ("save and open, compare", 4, [this] { roundTrip(); });
        add ("open another song", 2, [this] { const auto f = songFile (rnd.nextInt (3)); if (f.existsAsFile()) s.load (f); });
        add ("a new song", 1, [this] { { s.newSong(); s.setupSong (Session::beats | Session::synths, rnd.nextInt (4) == 0 ? Session::Mode::beginner : Session::Mode::pro); v.applyMode(); } });
        add ("autosave", 2, [this] { s.autosave(); });
        add ("time machine", 1, [this] { auto f = s.songVersions(); if (! f.isEmpty() && ! s.exporting()) s.restoreVersion (f[rnd.nextInt (f.size())]); });
        add ("F1N1SH", 2, [this] { if (allClips().size() > 40) return; const auto l = s.finishLoop(); if (l.bars > 0) s.finishSong (l, finish::plan (rnd.nextInt (finish::numForms), l.bars, l.tracks, (uint32_t) rnd.nextInt (100))); });
        add ("export, bounce, or stop that", 3, [this] { if (s.exporting()) { if (rnd.nextBool()) s.cancelExport(); return; } if (rnd.nextBool()) s.exportSong (Session::songsFolder().getChildFile ("robot.wav")); else if (auto* t = anyTrack()) if (s.tracks().size() < 24) s.bounceInPlace (*t); });
        /* views */
        add ("another view", 12, [this] { const int w[] = { 0, 1, 1, 2, 4 }; v.setView (w[rnd.nextInt (5)]); });
        add ("another tab", 10, [this] { v.showLowerTab (rnd.nextInt (10) - 1); });
        add ("a plugin's window", 5, [this] { if (auto* t = anyTrack()) if (t->pluginList.size() > 0) { auto* p = t->pluginList[rnd.nextInt (t->pluginList.size())]; if (! Session::isHiddenPlugin (*p)) { if (rnd.nextInt (3) == 0) v.floatPlugin (p); else p->showWindowExplicitly(); } } });
        add ("the window's size", 2, [this] { win.setSize (1100 + rnd.nextInt (500), 680 + rnd.nextInt (280)); });
        add ("MASTERING", 2, [this] { v.openMastering(); });
        add ("BEGINNER or PRO", 1, [this] { s.setMode (s.pro() ? Session::Mode::beginner : Session::Mode::pro); v.applyMode(); });
        add ("a mode in words", 3, [this] { v.sayForRobot (rnd.nextInt (1000)); });
    }
};
