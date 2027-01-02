/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
#include "Session.h"
#include "Stretch.h"
#include <tracktion_graph/tracktion_graph.h>
#include "PluginLibrary.h"
namespace tracktion { inline namespace engine { namespace Click { void setClickWaveFile (Engine&, bool big, const juce::String& filename); } } }   /* (the engine keeps this header to itself) */
#include "Card.h"
#include "Po16.h"
#include "ClockIn.h"
#include "ErrorKits.h"
#include "lxrKit.h"
#include "lxrParams.h"
#include "ui/Theme.h"
#include "Safety.h"
#include "Crate.h"
#include "SoftSwap.h"
#include "MasterPlugin.h"
#include "Monitor.h"
#include "KitPlugin.h"
#include "MidiCapture.h"
#include "SongEar.h"

/* ------------------------------------------------------------------------------ the drum kit --- */
/* the BEAT track's eight sounds, made here (no samples from anyone else): GM notes, so a SWTD drum machine on the
   same track plays the same pattern */
static const int kitNotes[8] = { 36, 38, 39, 42, 46, 45, 37, 56 };
static const char* kitNames[8] = { "Kick", "Snare", "Clap", "Closed Hat", "Open Hat", "Tom", "FM", "Phys" };

String drumName (int channel) { return isPositiveAndBelow (channel, 8) ? kitNames[channel] : "Channel " + String (channel + 1); }

static void renderDrum (int which, AudioBuffer<float>& b, double sr)
{
    Random rnd (1234 + which);
    float ph = 0, ph2 = 0, lp = 0, hp = 0, prev = 0;
    const int n = b.getNumSamples();
    auto* out = b.getWritePointer (0);

    for (int i = 0; i < n; ++i)
    {
        const float t = (float) (i / sr);
        const float noise = rnd.nextFloat() * 2 - 1;
        float v = 0;

        switch (which)
        {
            case 0: { /* kick: a sweep, a click, a little drive */
                float f = 45 + 110 * std::exp (-t * 28);
                ph += f / (float) sr;
                v = std::sin (MathConstants<float>::twoPi * ph) * std::exp (-t * 6.5f);
                v += noise * std::exp (-t * 400) * 0.3f;
                v = std::tanh (v * 1.8f) * 0.9f;
                break; }
            case 1: { /* snare: body and bright noise */
                ph += 190.0f / (float) sr; ph2 += 330.0f / (float) sr;
                hp = noise - prev; prev = noise;
                v = (std::sin (MathConstants<float>::twoPi * ph) * 0.5f + std::sin (MathConstants<float>::twoPi * ph2) * 0.25f) * std::exp (-t * 22)
                    + hp * 0.45f * std::exp (-t * 14);
                break; }
            case 2: { /* clap: three bursts and a tail */
                float env = 0;
                for (float s : { 0.0f, 0.011f, 0.023f }) if (t >= s) env = jmax (env, std::exp (-(t - s) * 180));
                if (t >= 0.023f) env = jmax (env, 0.6f * std::exp (-(t - 0.023f) * 16));
                lp += 0.35f * (noise - lp);
                v = (noise - lp) * env * 1.1f;
                break; }
            case 3: case 4: { /* hats: metallic squares through a high-pass */
                float m = 0;
                for (float f : { 2120.0f, 3280.0f, 4890.0f, 6110.0f, 7230.0f, 8150.0f })
                    m += std::fmod (t * f, 1.0f) < 0.5f ? 1.0f : -1.0f;
                m = m / 6 + noise * 0.6f;
                hp = m - prev; prev = m;
                v = hp * 0.5f * std::exp (-t * (which == 3 ? 60.0f : 7.5f));
                break; }
            case 5: { /* tom */
                float f = 95 + 60 * std::exp (-t * 18);
                ph += f / (float) sr;
                v = std::sin (MathConstants<float>::twoPi * ph) * std::exp (-t * 9) * 0.85f;
                break; }
            case 6: { /* rim */
                ph += 1700.0f / (float) sr;
                v = (std::sin (MathConstants<float>::twoPi * ph) * 0.7f + noise * 0.3f) * std::exp (-t * 120);
                break; }
            default: { /* bell: two detuned squares, band-limited */
                float m = (std::fmod (t * 540.0f, 1.0f) < 0.5f ? 1.0f : -1.0f) + (std::fmod (t * 800.0f, 1.0f) < 0.5f ? 1.0f : -1.0f);
                lp += 0.25f * (m - lp);
                v = lp * 0.3f * std::exp (-t * 12);
                break; }
        }
        out[i] = v;
    }
}

Array<File> Session::drumKit()
{
    auto dir = songsFolder().getChildFile ("Kit");
    dir.createDirectory();
    Array<File> files;
    const double sr = 48000;
    const float lens[8] = { 0.6f, 0.35f, 0.5f, 0.12f, 0.6f, 0.6f, 0.08f, 0.4f };

    for (int i = 0; i < 8; ++i)
    {
        auto f = dir.getChildFile (String (i + 1) + " " + kitNames[i] + " v1.wav");   /* v1: bump when the sounds change */
        files.add (f);
        if (f.existsAsFile()) continue;

        AudioBuffer<float> b (1, (int) (lens[i] * sr));
        renderDrum (i, b, sr);
        if (auto os = f.createOutputStream())
        {
            WavAudioFormat wav;
            std::unique_ptr<AudioFormatWriter> w (wav.createWriterFor (os.get(), sr, 1, 24, {}, 0));
            if (w != nullptr) { os.release(); w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples()); }
        }
    }
    return files;
}

/* --------------------------------------------------------------------------------- session --- */
/* where new songs go: Documents/D4WN, or the folder set in SETUP > SONGS (songs-folder.txt holds its path) */
File Session::songsFolderSetting() { return d4wnHome().getChildFile ("songs-folder.txt"); }
File Session::songsFolder()
{
    const File chosen (songsFolderSetting().loadFileAsString().trim());
    if (chosen.getFullPathName().isNotEmpty() && File::isAbsolutePath (chosen.getFullPathName()) && chosen.isDirectory()) return chosen;
    auto d = d4wnHome();
    d.createDirectory();
    return d;
}
void Session::setSongsFolder (const File& dir)
{
    d4wnHome().createDirectory();
    if (dir == File() || dir == d4wnHome()) songsFolderSetting().deleteFile();
    else songsFolderSetting().replaceWithText (dir.getFullPathName());
}

Session::Session (te::Engine& e) : engine (e)
{
    file = songsFolder().getChildFile ("Untitled.d4wn");
    te::EditPlaybackContext::d4wnSoftSwap = softswap::wanted;
    stretch::install();
    /* the engine silences a whole block when the computer was busy for a moment (98 %), also when the sound card had enough in store: a crack made by itself */
    engine.getDeviceManager().setCpuLimitBeforeMuting (1000.0);
    assist = std::make_unique<Assistant> (*this);
    gain = std::make_unique<GainStager> (*this);
    songEar = std::make_unique<SongEar> (e, [this] { feedVoices(); });
    card::Deck::get().refresh (engine.getPluginManager().knownPluginList.getTypes());   /* before the first song asks what an instrument is */
    newSong();
    po16 = std::make_unique<Po16> (*this);
    po16->scan();
    clockIn = std::make_unique<ClockFollow> (*this);
    duck = std::make_unique<VoiceDuck> (e);
    duck->resume();
}

Session::~Session()
{
    duck.reset();
    songEar.reset();
    clockIn.reset();
    po16.reset();
    linkPoll.reset();
    countTimer.reset();
    recWatch.reset();
    if (assist != nullptr) assist->forget();
    if (gain != nullptr) gain->stop();
    assist.reset();
    retireSong();
    surfaceOff();
}

static const Identifier consoleSongID ("d4wnConsoleSound");   /* this song has the console sound */

/* before a song is freed: stop it and close the automation being written. The engine keeps listening to every
   parameter it records, and frees that only after the plugins are gone - reading freed memory (bug #178: a new song
   while the old one played and AUTO was writing). */
void Session::retireSong()
{
    if (edit == nullptr) return;
    externalJob.reset();                    /* a synth that is being recorded or measured */
    dropRenders();                          /* an export reads this song on a thread of its own */
    if (assist != nullptr) assist->forget();
    if (gain != nullptr) gain->stop();
    if (beforeSongGoes) beforeSongGoes();   /* windows that show its plugins close first */
    focusedEdit() = nullptr;
    edit->getTransport().stop (false, true);
    edit->getAutomationRecordManager().punchOut (false);
    if (overrideOn == edit.get()) { edit->getParameterChangeHandler().removeListener (autoOverride); overrideOn = nullptr; }
}

/* a menu that is still open belongs to the old song, and what it offers holds that song's plugins. It closes, and the song
   goes right after it (a menu is taken apart a moment later) */
static void letGo (std::unique_ptr<te::Edit> old)
{
    if (old != nullptr && PopupMenu::dismissAllActiveMenus())
        MessageManager::callAsync ([keep = std::shared_ptr<te::Edit> (std::move (old))] {});
}

void Session::newSong()
{
    retireSong();
    for (auto& f : beforeSongChange) f();
    releaseSongPointers();
    letGo (std::move (edit));
    file = songsFolder().getChildFile ("Untitled.d4wn");
    edit = te::createEmptyEdit (engine, file);
    /* the engine writes a recording's path relative to the song's file - and takes that for a folder while there is no
       such file: every take in a never saved song pointed one folder too high and stayed silent */
    if (! file.existsAsFile()) { file.getParentDirectory().createDirectory(); te::EditFileOperations (*edit).writeToFile (file, false); }
    focusedEdit() = edit.get();
    songBpm() = bpm(); bars::publish (*edit);
    attachAutoOverride();
    edit->getAutomationRecordManager().setWritingAutomation (false);   /* AUTO is off when a song opens (the engine remembers it otherwise) */
    edit->getAutomationRecordManager().setReadingAutomation (true); mutesBefore.clear(); solosBefore.clear();   /* and READ on: a song that ignores its curves and says nothing would be a riddle */
    edit->playInStopEnabled = true;
    edit->state.setProperty (consoleSongID, true, nullptr);   /* new songs sound like the console */
    buildDefaultSong();
    ensureMastering();
    enableInputs();
    hushSong();                                     /* a note a controller or plugin sent while the song opened never hangs */
    edit->getUndoManager().clearUndoHistory();      /* UNDO ends where the song begins: what D4WN set up itself is not undone */
    edit->resetChangedStatus();
    focusSig = {}; focusKnobs.clear();
    changed();
}

static File recentFile() { return d4wnHome().getChildFile ("recent.txt"); }

/* an auto-named song with nothing in it (from before D4WN cleaned those up): not worth a line on the start screen */
static bool emptyAutoSong (const File& f)
{
    if (! f.getFileNameWithoutExtension().matchesWildcard ("Song ????-??-?? ??-??", true)) return false;
    if (f.getSize() > 2 * 1024 * 1024) return false;
    const auto t = f.loadFileAsString();
    return ! t.contains ("CLIP ") && ! t.contains ("<MIDICLIP") && ! t.contains ("<AUDIOCLIP") && ! t.contains ("<STEPCLIP");
}

Array<File> Session::recentSongs()
{
    Array<File> out;
    for (auto& line : StringArray::fromLines (recentFile().loadFileAsString()))
        if (File f (line.trim()); line.isNotEmpty() && f.existsAsFile() && ! out.contains (f) && ! emptyAutoSong (f)) out.add (f);
    return out;
}

void Session::dropFresh()
{
    const auto samples = std::exchange (freshAudio, File());      /* (a song from a template brought its samples) */
    if (fresh == File() || file != fresh) { fresh = File(); return; }
    const auto f = fresh;
    fresh = File();
    if (samples != File() && samples.getParentDirectory() == f.getParentDirectory()) samples.deleteRecursively();
    forgetRecent (f);
    f.deleteFile();
    f.getSiblingFile (f.getFileName() + ".autosave").deleteFile();
    const auto dir = f.getParentDirectory();
    if (dir != songsFolder() && dir.findChildFiles (File::findFilesAndDirectories, false, "*").isEmpty()) dir.deleteFile();
}

void Session::forgetRecent (const File& f)
{
    StringArray lines;
    for (auto& r : recentSongs()) if (r != f) lines.add (r.getFullPathName());
    recentFile().replaceWithText (lines.joinIntoString ("\n"));
}

void Session::noteRecent (const File& f)
{
    if (! f.existsAsFile() || f.isAChildOf (autosaveFolder()) || f.isAChildOf (songsFolder().getChildFile ("Backups"))) return;
    StringArray lines;
    lines.add (f.getFullPathName());
    for (auto& r : recentSongs()) if (r != f && lines.size() < 10) lines.add (r.getFullPathName());
    recentFile().getParentDirectory().createDirectory();
    recentFile().replaceWithText (lines.joinIntoString ("\n"));
}

bool Session::load (const File& f)
{
    if (f.hasFileExtension ("d4wnpack"))
    {
        const auto song = unpackSong (f);
        return song != File() && load (song);
    }
    auto loaded = te::loadEditFromFile (engine, f);
    if (loaded == nullptr) return false;
    retireSong();
    for (auto& fn : beforeSongChange) fn();
    releaseSongPointers();
    letGo (std::move (edit));
    edit = std::move (loaded);
    focusedEdit() = edit.get();
    songBpm() = bpm(); bars::publish (*edit);
    attachAutoOverride();
    edit->getAutomationRecordManager().setWritingAutomation (false);   /* AUTO is off when a song opens (the engine remembers it otherwise) */
    edit->getAutomationRecordManager().setReadingAutomation (true); mutesBefore.clear(); solosBefore.clear();   /* and READ on: a song that ignores its curves and says nothing would be a riddle */
    file = f;
    selTrack = selClip = {};
    for (auto* t : tracks()) ensureChannelStrip (t->pluginList);
    ensureChannelStrip (edit->getMasterPluginList());
    ensureMastering();
    connectLink (false);
    ensureKit();                                    /* songs from before K1T: their sampler becomes one */
    for (auto& v : vcas()) setVcaDb (v.id, v.db);   /* the VCA gains pick their level up again */
    for (auto* t : tracks())                        /* a song that records from the interface opens its inputs */
        if (inputOf (*t).isNotEmpty() || (hardwareOf (*t) != nullptr && hardwareOf (*t)->inputDevice.get().isNotEmpty())) { openAudioInputs(); break; }
    enableInputs();
    hushSong();                                     /* a note a controller or plugin sent while the song opened never hangs */
    edit->getUndoManager().clearUndoHistory();      /* UNDO ends where the song begins: what D4WN set up itself is not undone */
    edit->resetChangedStatus();
    focusSig = {}; focusKnobs.clear();
    noteRecent (f);
    pushKeys();
    changed();
    auto m = whatIsMissing();
    if (const auto solos = soloed(); solos.size() > 0)   /* a song saved with SOLO on opened silent, and nothing said why */
        m = "SOLO is on (" + solos.joinIntoString (", ") + "), everything else is silent. Click SOLO in the display to hear it all. " + m;
    if (m.isNotEmpty()) say (m);
    return true;
}

void Session::save()
{
    /* never half a song: write a temp file, check it reads back, keep the old version as a backup, then swap */
    const File tmp = file.getSiblingFile (file.getFileName() + ".saving");
    tmp.deleteFile();
    te::EditFileOperations (*edit).writeToFile (tmp, false);
    std::unique_ptr<XmlElement> check;
    if (tmp.getSize() > 0) check = XmlDocument::parse (tmp);
    if (check == nullptr)
    {
        tmp.deleteFile();
        say ("SAVE FAILED - the song was not written (disk full or no rights?). Try FILE > Save as somewhere else.");
        return;
    }
    if (file.existsAsFile())
    {
        auto backups = songsFolder().getChildFile ("Backups");
        backups.createDirectory();
        file.copyFileTo (backups.getChildFile (file.getFileNameWithoutExtension() + " " + Time::getCurrentTime().formatted ("%Y-%m-%d %H-%M-%S") + ".d4wn"));
        /* the last 10 versions of each song */
        auto old = backups.findChildFiles (File::findFiles, false, file.getFileNameWithoutExtension() + " ????-??-?? ??-??-??.d4wn");
        old.sort();
        for (int i = 0; i < old.size() - 10; ++i) old.getReference (i).deleteFile();
    }
    if (! tmp.moveFileTo (file)) { tmp.copyFileTo (file); tmp.deleteFile(); }
    savedSince = true;
    edit->resetChangedStatus();
    clearAutosave();
    noteRecent (file);
    fresh = freshAudio = File();   /* saved: it stays */
    say ("Saved: " + file.getFileNameWithoutExtension());
}

/* every audio clip, the LIVE slots too */
Array<te::AudioClipBase*> Session::audioClips() const
{
    Array<te::AudioClipBase*> out;
    for (auto* t : tracks())
    {
        for (auto* c : t->getClips()) if (auto* a = dynamic_cast<te::AudioClipBase*> (c)) out.add (a);
        for (auto* sl : t->getClipSlotList().getClipSlots()) if (sl != nullptr) if (auto* a = dynamic_cast<te::AudioClipBase*> (sl->getClip())) out.add (a);
    }
    return out;
}

void Session::saveTo (const File& f)
{
    /* the audio stays where it is: into another folder, its paths are written anew */
    std::vector<std::pair<te::AudioClipBase*, File>> sources;
    for (auto* a : audioClips()) if (const auto src = a->getSourceFileReference().getFile(); src.existsAsFile()) sources.push_back ({ a, src });
    const bool moved = f.getParentDirectory() != file.getParentDirectory();
    file = f.withFileExtension ("d4wn");
    const auto target = file;
    edit->editFileRetriever = [target] { return target; };
    if (moved)
    {
        if (! file.existsAsFile()) te::EditFileOperations (*edit).writeToFile (file, false);   /* (a path relative to a file that is not there yet goes wrong) */
        for (auto& [a, src] : sources) a->getSourceFileReference().setToFile (src, te::SourceFileReference::PathStyle::chooseBest, false);
    }
    save();
}

void Session::autosave()
{
    if (edit == nullptr || ! edit->hasChangedSinceSaved()) return;
    edit->flushState();
    auto dir = autosaveFolder();
    dir.createDirectory();
    if (auto xml = edit->state.createXml())
    {
        auto out = dir.getChildFile (file.getFileNameWithoutExtension() + ".d4wn");
        xml->setAttribute ("d4wnOriginal", file.getFullPathName());
        xml->writeTo (out);
        autosaved.addIfNotAlreadyThere (out.getFullPathName());   /* also under an older name (before "save as") */
    }
}

void Session::clearAutosave()
{
    /* every copy this session wrote - a song saved under a new name left its old autosave behind,
       and the next start asked to restore a song that was closed properly */
    autosaveFolder().getChildFile (file.getFileNameWithoutExtension() + ".d4wn").deleteFile();
    for (auto& p : autosaved) File (p).deleteFile();
    autosaved.clear();
}

/* opens the autosaved copy, but it belongs to the original file again (saving goes there) */
bool Session::restoreAutosave (const File& a)
{
    auto xml = XmlDocument::parse (a);
    const File original = xml != nullptr ? File (xml->getStringAttribute ("d4wnOriginal")) : File();
    if (! load (a)) return false;
    if (original != File())
    {
        file = original;
        const auto target = file;
        edit->editFileRetriever = [target] { return target; };
    }
    edit->markAsChanged();
    /* a moment after loading the engine says "nothing changed" once more: then closing D4WN would not have asked, and the song was gone */
    for (int ms : { 60, 600, 2500 }) Timer::callAfterDelay (ms, [this, alive = std::weak_ptr<bool> (aliveFlag), ed = edit.get()] { if (! alive.expired() && edit.get() == ed && ! savedSince) edit->markAsChanged(); });
    savedSince = false;
    a.deleteFile();
    return true;
}

static const Identifier beatID ("d4wnBeat"), focusID ("d4wnFocus");

/* until the start card is answered: beats and a synth, so a song opened without a choice still makes sound */
void Session::buildDefaultSong()
{
    setBpm (120.0);
    auto ts = tracks();
    for (auto* t : ts) edit->deleteTrack (t);
    addBeatTrack();
    addSynthWithChords();
    ensureChannelStrip (edit->getMasterPluginList());
    auto& tr = edit->getTransport();
    tr.setLoopRange ({ 0s, edit->tempoSequence.toTime (te::BeatPosition::fromBeats (16)) });
    tr.looping = true;
}

te::AudioTrack* Session::addBeatTrack()
{
    const OneUndoStep one (*edit, "Add BEAT");
    auto t = edit->insertNewAudioTrack (endOfSong(), nullptr);
    if (t == nullptr) return nullptr;
    t->setName ("BEAT");
    t->state.setProperty (beatID, true, nullptr);
    setUpBeatTrack (*t);
    t->setColour (theme::trackColour (1));
    ensureChannelStrip (t->pluginList);
    if (auto* c = compOf (t.get())) { setComp (*c, drums, 0.3f); }
    return t.get();
}

te::AudioTrack* Session::addSynthWithChords()
{
    auto t = edit->insertNewAudioTrack (endOfSong(), nullptr);
    if (t == nullptr) return nullptr;
    t->setName ("SYNTH");
    t->setColour (theme::trackColour (0));
    if (auto p = edit->getPluginCache().createNewPlugin (FourAmPlugin::xmlTypeName, {}))
        t->pluginList.insertPlugin (p, 0, nullptr);
    /* a new song starts empty; only the self-tests get four bars of chords to work on */
    if (starterContent)
    if (auto* c = addClip (*t, te::BeatPosition::fromBeats (0), te::BeatDuration::fromBeats (16)))
    {
        const int chords[4][3] = { { 57, 60, 64 }, { 53, 57, 60 }, { 55, 59, 62 }, { 52, 55, 59 } };
        for (int bar = 0; bar < 4; ++bar)
            for (int k : chords[bar])
                c->getSequence().addNote (k, te::BeatPosition::fromBeats (bar * 4), te::BeatDuration::fromBeats (3.5), 90, 0, nullptr);
    }
    ensureChannelStrip (t->pluginList);
    selectTrack (t.get());
    return t.get();
}

bool Session::starterContent = false;

int Session::focus() const { return (int) edit->state.getProperty (focusID, beats | synths); }

/* the answer of the start card: only the tracks that belong to it, each ready to use */
void Session::setupSong (int f, Mode m)
{
    /* a new song: UNDO ends here. (Work that would be lost by this stays in UNDO) */
    const bool untouched = ! edit->hasChangedSinceSaved();
    const ScopeGuard done { [this, untouched] { if (untouched) edit->getUndoManager().clearUndoHistory(); } };
    for (auto* t : tracks()) edit->deleteTrack (t);
    selTrack = selClip = {};
    if (f & emptySong)
    {
        /* EMPTY: no tracks at all, every workspace shown */
        edit->state.setProperty (focusID, beats | synths | voice | guitar, nullptr);
        setMode (m);
        changed();
        return;
    }
    if (f == 0) f = beats | synths;
    edit->state.setProperty (focusID, f, nullptr);
    if (f & beats) addBeatTrack();
    if (f & synths) addSynthWithChords();
    auto recTrack = [this] (const String& name, int type, float amount)
    {
        if (auto* t = addAudioTrack())
        {
            t->setName (name);
            if (auto* c = compOf (t)) { setComp (*c, type, amount); c->setEnabled (true); }
            setArmed (*t, true);
        }
    };
    if (f & voice) recTrack ("VOICE", vox, 0.35f);
    if (f & guitar) recTrack ("GUITAR", vox, 0.25f);
    setMode (m);
    changed();
}

void Session::setUpBeatTrack (te::AudioTrack& t)
{
    const te::TimeRange bar { 0s, edit->tempoSequence.toTime (te::BeatPosition::fromBeats (bars::span (*edit, 0, 4))) };
    auto* clip = dynamic_cast<te::StepClip*> (t.insertNewClip (te::TrackItem::Type::step, "Pattern 1", bar, nullptr));
    if (clip == nullptr) return;
    clip->getPattern (0).setNumNotes (bars::at (*edit, 0).sig.steps());
    clip->repeatSequence = true;   /* the pattern loops over the whole clip, like FL Studio's pattern clips */

    for (auto* ch : clip->getChannels())
    {
        const int i = ch->getIndex();
        ch->noteNumber = kitNotes[i % 8];
        ch->name = kitNames[i % 8];
    }
    if (auto k = newKit (true)) t.pluginList.insertPlugin (k, 0, nullptr);

    /* the pattern starts empty; only the self-tests get a groove (four on the floor, backbeat, offbeat hats) */
    if (! starterContent) { clip->state.setProperty ("d4wnOnce", true, nullptr); fitPatterns(); return; }   /* a click counts for its own bar */
    auto p = clip->getPattern (0);
    for (int s = 0; s < 16; ++s)
    {
        p.setNote (0, s, s % 4 == 0);
        p.setNote (1, s, s % 8 == 4);
        p.setNote (3, s, s % 2 == 0 && s % 4 != 0);
        p.setNote (4, s, s % 4 == 2);
    }
}

static const char* keysDeviceName = "D4WN KEYS";

/* what plays an instrument track: every hardware keyboard, and KEYS (the computer keyboard's virtual input) -
   not the engine's "all MIDI ins" device, which would play every note twice */
/* a controller's DAW port (Launchkey and co.) sends notes for its pad lights and buttons, not music:
   it never plays an instrument */
static bool isDawPort (const String& n)
{
    return n.containsWholeWordIgnoreCase ("DAW") || n.startsWithIgnoreCase ("MIDIIN2 (Launchkey");
}

static bool isDawInput (const te::InputDevice& d)
{
    return d.getDeviceType() == te::InputDevice::physicalMidiDevice && isDawPort (d.getName());
}

bool Session::isKeyboard (const te::InputDevice& d)
{
    return (d.getDeviceType() == te::InputDevice::physicalMidiDevice && ! isDawPort (d.getName()) && ! Po16::isPo16 (d.getName()))
        || (d.getDeviceType() == te::InputDevice::virtualMidiDevice && (d.getName() == keysDeviceName || testKeyboards().contains (d.getName())));
}

/* ------------------------------------------------------------------- which keyboard plays which track --- */
static PropertiesFile& surfaceSettings();
static const Identifier keyboardID ("d4wnKeyboard");

String Session::keysOf (te::AudioTrack& t) const { return t.state.getProperty (keyboardID).toString(); }
int Session::portUse (const String& name)
{
    const int u = surfaceSettings().getIntValue ("use:" + name, surfaceSettings().getBoolValue ("off:" + name, false) ? 0 : (int) midiuse::usual);
    return u & (midiuse::usual | midiuse::sync);
}

void Session::setPortUse (const String& name, int use)
{
    const int was = portUse (name);
    if (use == was) return;
    auto& f = surfaceSettings();
    f.removeValue ("off:" + name);        /* (up to 11.4 a port was on or off) */
    f.setValue ("use:" + name, use);
    if ((use & midiuse::sync) != 0)
    {
        for (auto& p : midiPorts()) if (p.name != name && (portUse (p.name) & midiuse::sync) != 0) f.setValue ("use:" + p.name, portUse (p.name) & ~midiuse::sync);
        f.setValue ("clockFrom", name);
        /* its own clock sent back to it: two devices that follow each other run away */
        for (auto& o : midiOutputs()) if (shortPort (o) == shortPort (name) && isClockOut (o)) setClockOut (o, false);
    }
    else if (f.getValue ("clockFrom") == name) f.removeValue ("clockFrom");
    f.saveIfNeeded();
    enableInputs();
    if (((use ^ was) & midiuse::sync) != 0) say ((use & midiuse::sync) != 0 ? "D4WN follows " + name + " now: its tempo, START and STOP" : String ("D4WN keeps the time itself again"));
    else if (use == 0) say (name + " is off: D4WN does not listen to it");
    else
    {
        StringArray w; if ((use & midiuse::notes) != 0) w.add ("notes"); if ((use & midiuse::knobs) != 0) w.add ("knobs"); if ((use & midiuse::sync) != 0) w.add ("clock");
        say (name + ": D4WN takes its " + w.joinIntoString (", "));
    }
    changed();
}

void Session::setPortOn (const String& name, bool on) { setPortUse (name, on ? (int) midiuse::usual : 0); }
String Session::clockMaster() const { return surfaceSettings().getValue ("clockFrom"); }

/* ------------------------------------------------------------------- D4WN follows a MIDI clock --- */
struct Session::ClockFollow : AsyncUpdater, private Timer
{
    explicit ClockFollow (Session& x) : s (x)
    {
        te::PhysicalMidiInputDevice::d4wnFilter = [] (te::PhysicalMidiInputDevice& d, MidiMessage& m) { return midiuse::take (d.d4wnUse.load(), m); };
        midiuse::onClock() = this;
        startTimerHz (60);
    }
    ~ClockFollow() override { midiuse::onClock() = nullptr; cancelPendingUpdate(); pull (0); }

    midiuse::Clock::State now() const { return midiuse::clock (midiuse::clockOf (port)).state (Time::getMillisecondCounterHiRes() * 0.001); }
    void pull (double percent) { if (percent == pulled) return; pulled = percent; if (s.edit != nullptr) if (auto* c = s.edit->getCurrentPlaybackContext()) c->setSpeedCompensation (percent); }
    void handleAsyncUpdate() override { timerCallback(); }

    void timerCallback() override
    {
        if (++tick % 6 == 0) { s.tendExternals(); s.tendCopycat(); s.tendDuck(); if (s.edit != nullptr) s.matches.tend (*s.edit); }
        if (const auto p = s.clockMaster(); p != port) { port = p; pull (0); leads = false; error = 0; if (port.isNotEmpty()) { const auto st = now(); starts = st.starts; stops = st.stops; } }
        if (port.isEmpty() || s.edit == nullptr) return;
        const auto st = now();
        if (st.there != leads) { leads = st.there; s.changed(); }
        auto& tr = s.edit->getTransport(); auto& ts = s.edit->tempoSequence;
        const bool oneTempo = ts.getTempos().size() == 1;       /* a song with tempo changes keeps them: only START and STOP */

        if (st.there && oneTempo && st.heard >= 24)
        {
            const double tenth = std::round (st.bpm * 10.0) / 10.0, to = std::abs (tenth - st.bpm) < 0.04 ? tenth : std::round (st.bpm * 100.0) / 100.0;
            /* the same tempo several times in a row: not every tremble of the cable */
            steady = std::abs (to - wantBpm) < 0.06 ? steady + 1 : 0; wantBpm = to;
            if (steady >= 6 && std::abs (to - s.bpm()) > (std::abs (to - tenth) < 0.001 ? 0.045 : 0.09) && to >= 40.0 && to <= 300.0) s.takeBpm (to);
        }

        if (st.stops != stops) { stops = st.stops; if (st.starts == starts && (tr.isPlaying() || tr.isRecording())) s.stopPlay(); s.changed(); }
        if (st.starts != starts)
        {
            starts = st.starts;
            if (st.running)
            {
                /* from where it starts, not from where it is by now: the first kick is never cut off. What is missing is caught up at once */
                const double late = (st.beat - std::floor (st.beat + 1.0e-6)) * 60.0 / jmax (40.0, s.bpm());
                const double from = late < 0.15 ? std::floor (st.beat + 1.0e-6) : st.beat;
                if (tr.isPlaying()) tr.stop (false, false);
                tr.setPosition (ts.toTime (te::BeatPosition::fromBeats (from)));
                s.startPlay(); s.changed();
                error = 0; since = Time::getMillisecondCounter();
            }
        }

        auto* c = s.edit->getCurrentPlaybackContext();
        if (! (st.there && st.running && st.heard >= 24 && oneTempo && tr.isPlaying() && ! tr.isRecording()) || c == nullptr || Time::getMillisecondCounter() - since < 120) { pull (0); return; }
        /* in step: the beat you hear is its beat. Whole bars don't matter: where you are in the song is yours */
        const double mine = ts.toBeats (c->getAudibleTimelineTime()).inBeats();
        double off = std::remainder (st.beat - mine, 4.0) * 60.0 / s.bpm();
        if (tr.looping.get() && std::abs (off) > 0.5) return;       /* (on its way round the loop) */
        error += (off - error) * (std::abs (off - error) > 0.05 ? 1.0 : 0.15);
        const double a = std::abs (error);
        if (a > 0.15)
        {
            if (Time::getMillisecondCounter() - jumped > 1000) { jumped = Time::getMillisecondCounter(); tr.setPosition (tr.getPosition() + te::TimeDuration::fromSeconds (error)); error = 0; }
            pull (0); return;
        }
        if (a > 0.006) busy = true; else if (a < 0.0015) busy = false;
        const int block = jmax (16, s.engine.getDeviceManager().getBlockSize());
        pull (busy ? (error > 0 ? 1.0 : -1.0) * jlimit (jmax (0.5, 60.0 / block), 8.0, a * 200.0) : 0.0);
    }

    Session& s; String port;
    bool leads = false, busy = false; int starts = 0, stops = 0, steady = 0, tick = 0;
    double wantBpm = 0, error = 0, pulled = 0; uint32 since = 0, jumped = 0;
};
bool Session::clockLeads() const { return clockIn != nullptr && clockIn->leads; }

String Session::shortPort (const String& name)
{
    auto n = name.trim().toUpperCase();
    for (auto* tail : { " MIDI", " MIDI IN", " MIDI 1", " MIDI OUT" }) if (n.endsWith (tail)) n = n.dropLastCharacters ((int) std::strlen (tail)).trim();
    for (auto* maker : { "NOVATION ", "LAUNCHKEY " }) if (n.startsWith (maker) && n.length() > (int) std::strlen (maker) + 2) n = n.fromFirstOccurrenceOf (maker, false, false).trim();
    return n;
}

te::AudioTrack* Session::keyboardOwner (const String& keyboard) const
{
    te::AudioTrack* first = nullptr;
    for (auto* t : tracks())
        if (keysOf (*t) == keyboard)
        {
            if (t->itemID == selTrack) return t;       /* a copied track asks for the same keyboard: the selected one gets it, never both */
            if (first == nullptr) first = t;
        }
    return first;
}

std::vector<Session::Port> Session::midiPorts() const
{
    std::vector<Port> out;
    for (auto& d : engine.getDeviceManager().getMidiInDevices())
    {
        if (d == nullptr || d->getDeviceType() == te::InputDevice::trackMidiDevice || d->getName() == "All MIDI Ins") continue;
        Port p; p.name = d->getName(); p.on = d->isEnabled(); p.use = portUse (p.name); p.daw = isDawPort (p.name);
        p.keyboard = isKeyboard (*d) && (! p.on || (p.use & midiuse::notes) != 0);        /* (without its notes it plays nothing) */
        if (const auto c = midiuse::clock (midiuse::clockOf (p.name)).state (Time::getMillisecondCounterHiRes() * 0.001); c.there && c.heard >= 24) p.clock = c.bpm;
        if (p.keyboard) p.plays = keyboardOwner (p.name);
        out.push_back (p);
    }
    return out;
}

void Session::routeKeyboards()
{
    auto* sel = selectedTrack();
    if (sel == nullptr) return;
    const auto mine = keysOf (*sel);
    bool there = false;            /* its keyboard is not plugged in: then it takes what is there, like any other track */
    for (auto& p : midiPorts()) there = there || (p.keyboard && p.on && p.name == mine);
    for (auto* in : edit->getAllInputDevices())
    {
        auto& dev = in->getInputDevice();
        const bool keys = isKeyboard (dev);
        if (! keys && ! isDawInput (dev)) continue;
        if (! dev.isEnabled()) continue;       /* (a switched off one hides its targets: setting it would add the track a second time, every note twice) */
        const auto now = in->getTargets();
        te::EditItemID to = sel->itemID;       /* the DAW port too: its PLAY / REC buttons and knobs reach CHORD MODE there; it plays no notes */
        if (keys)
        {
            if (auto* o = keyboardOwner (dev.getName())) to = o->itemID;
            else if (there && dev.getName() != keysDeviceName)
            {
                /* this track has a keyboard of its own: the others go on playing the track they played */
                to = {};
                for (auto id : now)
                    if (auto* t = dynamic_cast<te::AudioTrack*> (te::findTrackForID (*edit, id)); t != nullptr && t != sel && keysOf (*t).isEmpty()) { to = id; break; }
            }
        }
        if (keys && dev.getDeviceType() == te::InputDevice::physicalMidiDevice)      /* one channel goes to channel 1 (OneChannel.h), but not to a hardware synth that takes it AS IT IS PLAYED */
        {
            auto* t = dynamic_cast<te::AudioTrack*> (te::findTrackForID (*edit, to));
            midiuse::channels (midiuse::clockOf (dev.getName())).raw = t != nullptr && isHardware (*t) && channelSetting (*t) == 0;
        }
        if (now.size() == 1 && now[0] == to) continue;      /* (setting it again would switch its R off) */
        if (to.isValid()) { [[maybe_unused]] auto r = in->setTarget (to, true, nullptr, 0); }
        else for (auto id : now) { [[maybe_unused]] auto r = in->removeTarget (id, nullptr); }
    }
}

void Session::setKeys (te::AudioTrack& t, const String& keyboard)
{
    const bool armed = isArmed (t);
    if (armed) setArmed (t, false);
    if (keyboard.isEmpty()) t.state.removeProperty (keyboardID, nullptr); else t.state.setProperty (keyboardID, keyboard, nullptr);
    routeKeyboards();
    if (armed) setArmed (t, true);
    say (keyboard.isEmpty() ? t.getName() + ": every keyboard plays it while it is selected"
                            : t.getName() + " listens to " + keyboard + " now, selected or not. Your other keyboards play the track you select");
    changed();
}

/* R3W1ND keeps the last two minutes of every input. An interface with a hundred of them would fill 5 GB with that (found by
   the robot), so many inputs share 600 MB and keep less - not under 20 seconds, as long as that stays under 1.5 GB (each input and each pair
   counts: 128 pairs at 192 kHz took 12 GB for 20 seconds) */
double Session::rewindFor (int inputs, double rate)
{
    const double perSecond = jmax (1, inputs) * rate * 2.0 * sizeof (float);
    return jlimit (jmin (20.0, 1500.0e6 / jmax (1.0, perSecond)), rewindSeconds, 600.0e6 / jmax (1.0, perSecond));
}

void Session::fitRewind() const
{
    auto& dm = engine.getDeviceManager();
    int on = 0;
    for (auto* w : dm.getWaveInputDevices()) on += w->isEnabled() ? 1 : 0;
    const double secs = rewindFor (on, dm.getSampleRate());
    engine.getPropertyStorage().setProperty (te::SettingID::retrospectiveRecord, secs);
    for (auto* w : dm.getWaveInputDevices()) w->updateRetrospectiveBufferLength (secs);
}

void Session::enableInputs()
{
    auto& dm = engine.getDeviceManager();
    refreshLiveInputs();
    applyMidiTiming(); applyAudioTiming();
    if (po16 != nullptr) po16->scan();
    fitRewind();
    for (auto& m : dm.getMidiInDevices())
    {
        m->updateRetrospectiveBufferLength (rewindSeconds);
        /* always heard on the selected track, armed or not (Cubase / Ableton); R only decides what gets recorded */
        m->setMonitorMode (te::InputDevice::MonitorMode::on);
        if (auto* ph = dynamic_cast<te::PhysicalMidiInputDevice*> (m.get()))
        {
            int use = portUse (m->getName());
            if (isDawPort (m->getName()) && (use & midiuse::knobs) != 0) use |= midiuse::notes;   /* (its notes are buttons and pads) */
            const int slot = midiuse::clockOf (m->getName());
            if (midiuse::mpeByName (m->getName().toLowerCase().toRawUTF8())) midiuse::channels (slot).many = true;
            if (! isKeyboard (*m)) midiuse::channels (slot).raw = true;      /* a DAW port's buttons, a PO-16: every channel means something */
            ph->d4wnUse = use | ((slot + 1) << 8);
        }
        m->setEnabled (portIsOn (m->getName()));
    }
    edit->getTransport().ensureContextAllocated();
    for (auto* t : tracks()) if (monitorOf (*t) == monitorOn) routeInput (*t);
    if (auto* t = selectedTrack()) selectTrack (t);
}

/* ---------------------------------------------------------------------------------- tracks --- */
Array<te::AudioTrack*> Session::tracks() const { return te::getAudioTracks (*edit); }
te::AudioTrack* Session::beatTrack() const
{
    te::AudioTrack* first = nullptr;
    for (auto* t : tracks())
        if (t->state.getProperty (beatID))
        {
            if (t->itemID == rackSel) return t;
            if (first == nullptr) first = t;
        }
    return first;
}

bool Session::isRack (const te::AudioTrack& t) const { return (bool) t.state.getProperty (beatID); }
int Session::rackCount() const { int n = 0; for (auto* t : tracks()) if (isRack (*t)) ++n; return n; }

bool Session::rackIsFree (te::AudioTrack& t) const
{
    if (! isRack (t)) return false;
    for (auto* p : t.pluginList) if (dynamic_cast<te::ExternalPlugin*> (p) != nullptr && p->isSynth()) return false;
    for (auto* c : t.getClips())
    {
        auto* sc = dynamic_cast<te::StepClip*> (c);
        if (sc == nullptr) return false;
        for (auto pat : sc->getPatterns()) for (int ch = 0; ch < sc->getChannels().size(); ++ch) if (! pat.getChannel (ch).isZero()) return false;
    }
    return true;
}

te::AudioTrack* Session::addMachine (const PluginDescription& d)
{
    const OneUndoStep one (*edit, "Drum machine");
    auto* t = beatTrack();
    if (t == nullptr) t = addBeatTrack();
    else if (! rackIsFree (*t))
    {
        t = nullptr;
        for (auto* x : tracks()) if (rackIsFree (*x)) { t = x; break; }
        if (t == nullptr) t = newDrumRack();
    }
    if (t == nullptr) return nullptr;
    selectTrack (t);
    setBeatInstrument (&d);
    const auto name = d.name.toUpperCase();
    say (rackCount() > 1 ? name + " has its own BEAT track (" + t->getName() + ") with its own pattern. To swap a machine, drag the new one onto its track"
                         : name + " is the BEAT machine now - BEAT shows and plays its pattern");
    return t;
}

/* another rack was picked (or the one shown is gone): the link goes along. Before, it stayed with the first machine */
void Session::rackPicked()
{
    auto* t = beatTrack();
    const auto now = t != nullptr ? t->itemID : te::EditItemID();
    if (now == linkedRack) return;
    if (linkedRack.isValid()) linkMemory[linkedRack.getRawID()] = { linkHash, linkRackHash, linkExtras, linkPats };
    link.clear(); linkPats.clear(); linkTaken.clear(); linkParts.clear(); linkDetails = false;
    linkHash = 0; linkRackHash = 0; linkExtras = -1;
    linkedRack = now;
    if (t == nullptr || dynamic_cast<te::ExternalPlugin*> (beatInstrument()) == nullptr) return;
    if (! connectLink (false)) return;
    if (auto it = linkMemory.find (now.getRawID()); it != linkMemory.end())
    {
        linkHash = it->second.hash; linkRackHash = it->second.rackHash; linkExtras = it->second.extras;   /* what changed on its panel meanwhile is seen now */
        if (! it->second.pats.empty()) linkPats = it->second.pats;
    }
}

te::AudioTrack* Session::rackInFront() const
{
    auto* active = TopLevelWindow::getActiveTopLevelWindow();
    if (active == nullptr) return nullptr;
    auto* mine = beatTrack();
    for (auto* t : tracks())
        if (t != mine && isRack (*t))
            for (auto* p : t->pluginList)
                if (p->isSynth() && p->windowState != nullptr && p->windowState->pluginWindow.get() == active) return t;
    return nullptr;
}

te::AudioTrack* Session::newDrumRack()
{
    const OneUndoStep one (*edit, "Add BEAT");
    auto* t = addBeatTrack();
    if (t == nullptr) return nullptr;
    t->setName ("BEAT " + String (rackCount()));
    t->setColour (theme::trackColour (tracks().size()));
    selectTrack (t);
    beatLane = 0;
    changed();
    return t;
}

static Array<float> extras (const ValueTree& v, const Identifier& id)
{
    Array<float> out;
    for (auto& t : StringArray::fromTokens (v.getProperty (id).toString(), ",", "")) out.add (t.getFloatValue());
    return out;
}

float Session::stepExtra (int ch, int st, bool pitch) const
{
    auto* c = stepClip();
    auto* chan = c != nullptr ? c->getChannels()[ch] : nullptr;
    if (chan == nullptr) return 0.5f;
    auto a = extras (chan->state, pitch ? "d4wnPitch" : "d4wnPan");
    return isPositiveAndBelow (st, a.size()) ? a[st] : 0.5f;
}

void Session::setStepExtra (int ch, int st, bool pitch, float v)
{
    auto* c = stepClip();
    auto* chan = c != nullptr ? c->getChannels()[ch] : nullptr;
    if (chan == nullptr || st < 0 || st >= 128) return;
    auto a = extras (chan->state, pitch ? "d4wnPitch" : "d4wnPan");
    while (a.size() <= st) a.add (0.5f);
    a.set (st, jlimit (0.0f, 1.0f, v));
    StringArray parts;
    for (auto x : a) parts.add (String (x, 3));
    chan->state.setProperty (pitch ? "d4wnPitch" : "d4wnPan", parts.joinIntoString (","), &edit->getUndoManager());
    pushStepExtras();
}

/* K1T's sound locks: a step's own knob values. They stand in the lane itself ("step:knob=value;..."), so they go with
   it when it is copied, moved or deleted, and every change can be undone */
static const Identifier knobLocksID ("d4wnKnobs");
static std::map<std::pair<int, int>, float> knobLocks (const ValueTree& lane)
{
    std::map<std::pair<int, int>, float> out;
    for (auto& t : StringArray::fromTokens (lane.getProperty (knobLocksID).toString(), ";", ""))
    {
        const auto id = t.fromFirstOccurrenceOf (":", false, false).upToFirstOccurrenceOf ("=", false, false);
        for (int k = 0; k < kit::NKNOB; ++k)
            if (id == kit::knobId (k)) { out[{ t.getIntValue(), k }] = jlimit (0.0f, 1.0f, t.fromFirstOccurrenceOf ("=", false, false).getFloatValue()); break; }
    }
    return out;
}

std::map<int, float> Session::kitLocks (int ch, int st) const
{
    std::map<int, float> out;
    auto* c = stepClip();
    auto* chan = c != nullptr ? c->getChannels()[ch] : nullptr;
    if (chan != nullptr) for (auto& [at, v] : knobLocks (chan->state)) if (at.first == st) out[at.second] = v;
    return out;
}

Array<int> Session::kitLockSteps (int ch) const
{
    Array<int> out;
    auto* c = stepClip();
    auto* chan = c != nullptr ? c->getChannels()[ch] : nullptr;
    if (chan != nullptr && chan->state.hasProperty (knobLocksID)) for (auto& [at, v] : knobLocks (chan->state)) out.addIfNotAlreadyThere (at.first);
    return out;
}

/* value < 0: take the lock away; knob < 0: all of this step */
void Session::setKitLock (int ch, int st, int knob, float value)
{
    auto* c = stepClip();
    auto* chan = c != nullptr ? c->getChannels()[ch] : nullptr;
    if (chan == nullptr || st < 0 || st >= 128 || (value >= 0 && (knob < 0 || knob >= kit::NKNOB))) return;
    auto all = knobLocks (chan->state);
    if (value >= 0) { if (kitLocks (ch, st).size() >= 16 && all.count ({ st, knob }) == 0) return; all[{ st, knob }] = jmin (1.0f, value); }
    else for (auto it = all.begin(); it != all.end();) { if (it->first.first == st && (knob < 0 || it->first.second == knob)) it = all.erase (it); else ++it; }
    String text;
    for (auto& [at, v] : all) text << at.first << ":" << kit::knobId (at.second) << "=" << String (v, 4) << ";";
    /* a knob turned in one go is one undo step */
    auto& um = edit->getUndoManager();
    const auto now = Time::getMillisecondCounter();
    if (now - lastLockEdit > 400) um.beginNewTransaction ("P-LOCK");
    lastLockEdit = now;
    if (text.isEmpty()) chan->state.removeProperty (knobLocksID, &um); else chan->state.setProperty (knobLocksID, text, &um);
    pushStepExtras();
}

void Session::pushStepExtras()
{
    pushKeys();
    /* every rack: its kit learns where the pattern sits and the pan / pitch of each step of each lane */
    for (auto* t : tracks())
    {
        if (! isRack (*t)) continue;
        KitPlugin* k = nullptr;
        for (auto* p : t->pluginList.getPlugins()) if ((k = dynamic_cast<KitPlugin*> (p)) != nullptr) break;
        te::StepClip* sc = nullptr;
        for (auto* cl : t->getClips()) if ((sc = dynamic_cast<te::StepClip*> (cl)) != nullptr) break;
        if (k == nullptr || sc == nullptr) continue;
        auto p = sc->getPattern (0);
        const double start = patternStart (*sc);
        k->setStepGrid (start, p.getNoteLength().inBeats(), p.getNumNotes());
        std::vector<kit::StepLock> locks;
        for (auto* chan : sc->getChannels())
        {
            const int note = chan->noteNumber.get();
            k->setStepExtras (note, extras (chan->state, "d4wnPitch"), extras (chan->state, "d4wnPan"));
            if (chan->state.hasProperty (knobLocksID)) for (auto& [at, v] : knobLocks (chan->state)) locks.push_back ({ note, at.first, at.second, v });
        }
        k->setStepLocks (std::move (locks));
    }
}

void Session::rackToChannels()
{
    const OneUndoStep one (*edit, "Lanes to tracks");
    auto* rack = beatTrack();
    auto* c = stepClip();
    if (rack == nullptr || c == nullptr || c->getChannels().size() < 2) { say ("A rack needs two lanes or more to split"); return; }
    const String name = rack->getName();
    const int n = c->getChannels().size();
    /* last lane first: each new track goes right after the rack, so they end up in lane order */
    for (int ch = n - 1; ch >= 1; --ch) laneToOwnTrack (ch);
    Array<te::AudioTrack*> members;
    auto ts = tracks();
    const int at = ts.indexOf (rack);
    for (int i = at; i < ts.size() && i <= at + n - 1; ++i) members.add (ts[i]);
    if (auto* lane0 = c->getChannels()[0]) rack->setName (lane0->name.get().toUpperCase());
    makeGroup (members, name);
    say ("Every drum has its own channel now, all in the group " + name);
}

te::StepClip* Session::stepClip() const
{
    if (auto* t = beatTrack())
        for (auto* c : t->getClips())
            if (auto* s = dynamic_cast<te::StepClip*> (c)) return s;
    return nullptr;
}

te::AudioTrack* Session::selectedTrack() const
{
    if (auto* t = dynamic_cast<te::AudioTrack*> (te::findTrackForID (*edit, selTrack))) return t;
    return tracks()[0];
}

void Session::selectTrack (te::AudioTrack* t)
{
    if (t == nullptr) return;
    selTrack = t->itemID;
    if (isRack (*t) && rackSel != t->itemID) { rackSel = t->itemID; beatLane = 0; }
    rackPicked();
    routeKeyboards();   /* the keyboard plays the selected track (like FL Studio and Cubase), unless a track has it for itself */
    placeChordMode();   /* CHORD MODE and mapped PERFORM pads follow the selected track */
    changed();
}

te::MidiClip* Session::selectedClip() const { return dynamic_cast<te::MidiClip*> (te::findClipForID (*edit, selClip)); }

void Session::selectClip (te::MidiClip* c)
{
    selClip = c != nullptr ? c->itemID : te::EditItemID();
    if (c != nullptr)
        if (auto* t = dynamic_cast<te::AudioTrack*> (c->getTrack())) { selectTrack (t); return; }
    changed();
}

/* a new instrument starts silent: a note-off that got lost while it was put in (a key, a preview) cannot hang */
static void hushLater (te::Edit& e, te::EditItemID id, int ms = 400)
{
    Timer::callAfterDelay (ms, [ed = &e, id] {
        if (focusedEdit() != ed) return;   /* the song was closed meanwhile */
        if (auto* t = dynamic_cast<te::AudioTrack*> (te::findTrackForID (*ed, id)))
            for (int ch = 1; ch <= 16; ++ch) t->injectLiveMidiMessage (MidiMessage::allNotesOff (ch), {});
    });
}

/* after a song opens: all notes off on every track, once the plugins are up and again when slow ones are */
void Session::hushSong()
{
    for (int ms : { 400, 1500 })
        for (auto* t : tracks()) hushLater (*edit, t->itemID, ms);
}

te::AudioTrack* Session::addTrack (const PluginDescription* instrument)
{
    if (instrument != nullptr && isExternalDesc (*instrument)) return addExternal (instrument->name == anyExternal ? freeExternalPort() : instrument->name);
    const OneUndoStep one (*edit, "Add track");
    if (instrument != nullptr && isLinkMachine (instrument->name))
    {
        /* a SWTD drum machine becomes the BEAT machine; every further one gets a BEAT track of its own (a user: the second
           one threw the first one out) */
        if (auto* bt = addMachine (*instrument)) return bt;
    }
    auto ts = tracks();
    auto t = edit->insertNewAudioTrack (endOfSong(), nullptr);
    if (t == nullptr) return nullptr;

    te::Plugin::Ptr p = instrument != nullptr
        ? edit->getPluginCache().createNewPlugin (te::ExternalPlugin::xmlTypeName, *instrument)
        : edit->getPluginCache().createNewPlugin (FourAmPlugin::xmlTypeName, {});
    if (p != nullptr) t->pluginList.insertPlugin (p, 0, nullptr);
    t->setName (instrument != nullptr ? instrument->name.toUpperCase() : "SYNTH " + String (ts.size()));
    t->setColour (theme::trackColour (ts.size() + 1));
    ensureChannelStrip (t->pluginList);
    selectTrack (t.get());
    hushLater (*edit, t->itemID);
    return t.get();
}

/* ---------------------------------------------------------------------------------- NOTE FX --- */
PluginDescription Session::noteFxDesc (int kind)
{
    PluginDescription d;
    d.name = d.descriptiveName = notefx::kindName (kind); d.pluginFormatName = "D4WN"; d.fileOrIdentifier = "notefx" + String (kind); d.manufacturerName = "swtdr34mz"; d.category = "Note Fx";
    d.isInstrument = false; d.uniqueId = d.deprecatedUid = 0x4e4f5445 + kind;
    return d;
}
int Session::noteFxKind (const PluginDescription& d) { return d.pluginFormatName == "D4WN" && d.fileOrIdentifier.startsWith ("notefx") ? d.fileOrIdentifier.getTrailingIntValue() : -1; }

/* the place behind the input helper and the last NOTE FX: where the instrument goes */
int Session::noteFxEnd (te::PluginList& l)
{
    int at = 0;
    for (int i = 0; i < l.size(); ++i) if (dynamic_cast<ChordModePlugin*> (l[i]) != nullptr || dynamic_cast<NoteFxPlugin*> (l[i]) != nullptr) at = i + 1;
    return at;
}

void Session::tuneLast (te::AudioTrack& t)
{
    const auto all = noteFx (t);
    for (int i = 0; i < all.size() - 1; ++i)
        if (all[i]->kind == notefx::TUNING)
        {
            te::Plugin::Ptr p = all[i];
            p->removeFromParent();
            t.pluginList.insertPlugin (p, noteFxEnd (t.pluginList), nullptr);
            return;
        }
}

bool Session::isDrums (te::AudioTrack& t)
{
    for (auto* q : t.pluginList.getPlugins())
    {
        if (dynamic_cast<KitPlugin*> (q) != nullptr) return true;
        if (auto* x = dynamic_cast<te::ExternalPlugin*> (q); x != nullptr && x->isSynth() && (x->desc.category.containsIgnoreCase ("drum") || card::isKind (x->desc.name, "drums") || isLinkMachine (x->desc.name))) return true;
    }
    return false;
}

String Session::instrumentName (te::AudioTrack& t)
{
    for (auto* q : t.pluginList.getPlugins()) if (q->isSynth()) return q->getName();
    return {};
}

Array<NoteFxPlugin*> Session::noteFx (te::AudioTrack& t)
{
    Array<NoteFxPlugin*> out;
    for (auto* p : t.pluginList.getPlugins()) if (auto* n = dynamic_cast<NoteFxPlugin*> (p)) out.add (n);
    return out;
}

bool Session::takesNoteFx (te::AudioTrack& t) const
{
    if (&t == const_cast<Session*> (this)->beatTrack()) return false;   /* BEAT's notes are its drums */
    for (auto* p : t.pluginList.getPlugins()) if (p->isSynth() || dynamic_cast<te::InsertPlugin*> (p) != nullptr) return true;
    return false;
}

NoteFxPlugin* Session::addNoteFx (te::AudioTrack& t, int kind)
{
    if (! takesNoteFx (t)) { say ("NOTE FX need a track with an instrument"); return nullptr; }
    if (kind == notefx::TUNING)
    {
        if (isDrums (t)) { say ("M1CR0 tunes synths - drums have no scale"); return nullptr; }
        for (auto* n : noteFx (t)) if (n->kind == kind) { say ("M1CR0 is already on this track"); return n; }
    }
    newUndoStep (*edit, "Add note fx");
    auto p = edit->getPluginCache().createNewPlugin (NoteFxPlugin::create (kind));
    if (p == nullptr) return nullptr;
    t.pluginList.insertPlugin (p, noteFxEnd (t.pluginList), nullptr);
    tuneLast (t);
    feedVoices();
    if (auto* n = dynamic_cast<NoteFxPlugin*> (p.get()); n != nullptr && kind == notefx::TUNING)
    {
        n->instrumentIs (instrumentName (t));
        if (n->getSongKey() >= 0) n->put ("root", n->getSongKey() % 12);   /* the scale starts on the song's key */
    }
    if (auto* n = dynamic_cast<NoteFxPlugin*> (p.get()); n != nullptr && n->movers != nullptr)
        for (auto* q : t.pluginList.getPlugins()) if (q->isSynth()) { if (auto* a = body::filterOf (*q)) n->movers->give (0, *a); break; }
    static const char* hint[] = { "ARP: hold a chord", "SCALE: wrong notes go to the right ones", "NOTE ECHO: every note comes back, quieter", "HUMANIZE: a little late, a little softer or louder",
                                  "T0X1C: hold a key - the steps climb from it", "M1CR0: pick a scale - the synth plays its notes", "H4ND: START opens it in your browser - your hand plays this track", "3Y3: START opens it in your browser - look at a field and it plays", "T1LT: START opens a page with a code - scan it with your phone" };
    say (hint[jlimit (0, notefx::numKinds - 1, kind)]);
    changed();
    return dynamic_cast<NoteFxPlugin*> (p.get());
}

/* what the NOTE FX play becomes notes in the clips; the NOTE FX are switched off then (all of it one undo) */
bool Session::noteFxToClip (te::AudioTrack& t)
{
    std::vector<notefx::Settings> chain;
    bool runsFree = false;
    for (auto* n : noteFx (t)) if (n->isEnabled() && n->kind != notefx::TUNING && ! notefx::isBody (n->kind)) { chain.push_back (n->settings()); runsFree = runsFree || chain.back().free; }
    if (chain.empty())
    {
        for (auto* n : noteFx (t)) if (n->isEnabled() && notefx::isBody (n->kind)) { selectTrack (&t); say (captureMidi()); return false; }   /* what the body played last */
        say ("TO CLIP: no NOTE FX is on"); return false;
    }
    Array<te::MidiClip*> clips;
    if (auto* c = selectedClip(); c != nullptr && c->getTrack() == &t) clips.add (c);
    else for (auto* c2 : t.getClips()) if (auto* m = dynamic_cast<te::MidiClip*> (c2)) clips.add (m);
    auto& um = edit->getUndoManager();
    const double bpm = songBpm().load();
    if (clips.isEmpty())
    {
        if (! runsFree) { say ("TO CLIP: this track has no notes yet - record or draw some"); return false; }
        um.beginNewTransaction ("Note fx to clip");
        const double at = bars::floorTo (*edit, beatsNow());
        if (auto* m = addClip (t, te::BeatPosition::fromBeats (at), te::BeatDuration::fromBeats (bars::span (*edit, at, 4)))) clips.add (m);
    }
    else um.beginNewTransaction ("Note fx to clip");
    int made = 0;
    for (auto* m : clips)
    {
        auto& seq = m->getSequence();
        const bool loops = m->isLooping() && m->getLoopLengthBeats().inBeats() > 0.001;
        const double off = m->getOffsetInBeats().inBeats(), start = m->getStartBeat().inBeats();
        const double begin = loops ? m->getLoopStartBeats().inBeats() : off, end = begin + (loops ? m->getLoopLengthBeats().inBeats() : m->getLengthInBeats().inBeats());
        const double song = loops ? start - off : start - off;   /* the song's beat of the notes' beat 0 (a loop: its first round) */
        const double toSong = loops ? song - begin : song;
        std::vector<notefx::Note> in;
        Array<te::MidiNote*> gone;
        for (auto* n : seq.getNotes())
        {
            const double s0 = n->getStartBeat().inBeats(), l = n->getLengthBeats().inBeats();
            if (s0 >= end - 1.0e-6 || s0 + l <= begin + 1.0e-6) continue;   /* cut off: not heard, stays as it is */
            gone.add (n);
            if (! n->isMute()) in.push_back ({ s0 + toSong, l, n->getNoteNumber(), n->getVelocity() });
        }
        if (in.empty() && ! runsFree) continue;
        const auto now = notefx::renderNotes (chain, in, begin + toSong, end + toSong, bpm);
        for (auto* n : gone) seq.removeNote (*n, &um);
        for (auto& n : now) seq.addNote (n.note, te::BeatPosition::fromBeats (n.start - toSong), te::BeatDuration::fromBeats (n.len), n.vel, 0, &um);
        made += (int) now.size();
    }
    for (auto* n : noteFx (t)) if (n->kind != notefx::TUNING && ! notefx::isBody (n->kind)) n->setEnabled (false);   /* (a clip cannot hold a tuning) */
    say ("TO CLIP: " + String (made) + " notes written, the NOTE FX are off now. Undo brings both back");
    changed();
    return made > 0;
}

void Session::setInstrument (te::AudioTrack& t, const PluginDescription* d)
{
    if (d != nullptr && isExternalDesc (*d)) { const auto port = d->name == anyExternal ? freeExternalPort() : d->name; if (isRack (t)) addExternal (port); else makeExternal (t, port); return; }
    const OneUndoStep one (*edit, "Instrument");
    if (isRack (t)) { if (&t != beatTrack()) selectTrack (&t); setBeatInstrument (d); return; }
    if (d != nullptr && isLinkMachine (d->name) && beatTrack() != nullptr && ! isRack (t))
    {
        /* a SWTD drum machine goes where the beat is: BEAT shows and plays its pattern */
        addMachine (*d);
        return;
    }
    bool hadWindow = false;   /* the old one was open in its own window: the new one opens there too */
    /* a name somebody typed stays, one that came from the synth goes with it */
    const String was = instrumentName (t), label = t.getName();
    const bool named = label.isNotEmpty() && ! label.equalsIgnoreCase (was) && ! label.startsWith ("SYNTH");
    for (auto* p : t.pluginList.getPlugins())
        if (p->isSynth() || dynamic_cast<te::FourOscPlugin*> (p) != nullptr || dynamic_cast<FourAmPlugin*> (p) != nullptr)
        {
            hadWindow = p->windowState != nullptr && p->windowState->isWindowShowing();
            p->flushPluginStateToValueTree();      /* UNDO brings it back as it sounded, not as it was when the song was saved */
            p->deleteFromParent();
            break;
        }
    te::Plugin::Ptr p = d != nullptr ? edit->getPluginCache().createNewPlugin (te::ExternalPlugin::xmlTypeName, *d)
                                     : edit->getPluginCache().createNewPlugin (FourAmPlugin::xmlTypeName, {});
    if (p != nullptr) { t.pluginList.insertPlugin (p, noteFxEnd (t.pluginList), nullptr); placeChordMode(); hushLater (*edit, t.itemID); }   /* the input helper back in front */
    if (p != nullptr) for (auto* n : noteFx (t)) if (n->kind == notefx::TUNING) n->instrumentIs (instrumentName (t));
    if (hadWindow && d != nullptr && p != nullptr) p->showWindowExplicitly();
    if (! named) t.setName (d != nullptr ? d->name.toUpperCase() : String ("SYNTH"));
    changed();
}

/* left and right of a file in one channel, beside the samples D4WN keeps. A file that is mono already is used as it is */
static File monoCopy (te::Engine& engine, const File& f)
{
    const te::AudioFile af (engine, f);
    if (af.getNumChannels() < 2) return f;
    auto dir = File::getSpecialLocation (File::userDocumentsDirectory).getChildFile ("D4WN").getChildFile ("Samples");
    dir.createDirectory();
    const auto out = dir.getChildFile (f.getFileNameWithoutExtension() + "-mono-" + String::toHexString ((f.getFullPathName() + String (f.getSize())).hashCode64()) + ".wav");
    if (out.existsAsFile()) return out;
    AudioFormatManager fm; fm.registerBasicFormats();
    std::unique_ptr<AudioFormatReader> r (fm.createReaderFor (f));
    if (r == nullptr) return f;
    auto os = out.createOutputStream();
    if (os == nullptr) return f;
    std::unique_ptr<AudioFormatWriter> w (WavAudioFormat().createWriterFor (os.release(), r->sampleRate, 1, 24, {}, 0));
    if (w == nullptr) return f;
    AudioBuffer<float> in (2, 32768), one (1, 32768);
    for (int64 at = 0; at < r->lengthInSamples; at += 32768)
    {
        const int n = (int) jmin ((int64) 32768, r->lengthInSamples - at);
        in.clear(); r->read (&in, 0, n, at, true, true);
        for (int i = 0; i < n; ++i) one.setSample (0, i, 0.5f * (in.getSample (0, i) + in.getSample (1, i)));
        w->writeFromAudioSampleBuffer (one, 0, n);
    }
    return out;
}

int Session::importAudio (const Array<File>& files, te::AudioTrack* onto, double beat, int format)
{
    const OneUndoStep one (*edit, "Import audio");
    if (edit == nullptr) return 0;
    const auto at = edit->tempoSequence.toTime (te::BeatPosition::fromBeats (jmax (0.0, beat)));      /* exactly there: whoever calls has put it on the grid */
    te::AudioTrack* prev = onto;
    int n = 0;
    for (auto& f : files)
    {
        if (! isAudioFile (f) || ! f.existsAsFile()) continue;
        const double len = te::AudioFile (engine, f).getLength();
        if (len <= 0.0) { say (f.getFileName() + ": D4WN can't read this file"); continue; }
        te::AudioTrack* t = prev;
        if (t == nullptr || n > 0 || isInstrumentTrack (*t) || t == beatTrack())
        {
            auto nt = edit->insertNewAudioTrack (prev != nullptr ? Session::after (*prev) : endOfSong(), nullptr);
            if (nt == nullptr) break;
            nt->setName (f.getFileNameWithoutExtension().substring (0, 24));
            nt->setColour (theme::trackColour (tracks().size()));
            ensureChannelStrip (nt->pluginList);
            if (format > 0) nt->state.setProperty ("d4wnFormat", format == 1 ? "mono" : "stereo", nullptr);
            t = nt.get();
        }
        t->insertWaveClip (f.getFileNameWithoutExtension(), format == 1 ? monoCopy (engine, f) : f, { { at, te::TimeDuration::fromSeconds (len) }, te::TimeDuration() }, false);
        prev = t;
        ++n;
    }
    if (n > 0) { say (n == 1 ? files[0].getFileName() + " is in" : String (n) + " files are in"); changed(); }
    return n;
}

int Session::importMidi (const Array<File>& files, te::AudioTrack* onto, double beat)
{
    const OneUndoStep one (*edit, "Import MIDI");
    if (edit == nullptr) return 0;
    double at = jmax (0.0, std::floor (beat));
    te::AudioTrack* t = onto;
    if (t == nullptr || ! isInstrumentTrack (*t))
    {
        auto* sel = selectedTrack();
        t = (sel != nullptr && isInstrumentTrack (*sel)) ? sel : addTrack (nullptr);
    }
    if (t == nullptr) return 0;
    int n = 0;
    for (auto& f : files)
    {
        if (! isMidiFile (f) || ! f.existsAsFile()) continue;
        MidiFile mf;
        FileInputStream in (f);
        if (! in.openedOk() || ! mf.readFrom (in)) { say (f.getFileName() + ": D4WN can't read this file"); continue; }
        const int tpq = mf.getTimeFormat() > 0 ? mf.getTimeFormat() : 96;
        struct N { int note, vel; double start, len; };
        struct Part { String name; std::vector<N> notes; };
        /* one part per MIDI track; a single-track file (type 0) is split by its channels instead */
        std::map<int, Part> parts;
        double end = 0.0;
        const bool byChannel = mf.getNumTracks() == 1;
        for (int ti = 0; ti < mf.getNumTracks(); ++ti)
        {
            MidiMessageSequence seq (*mf.getTrack (ti));
            seq.updateMatchedPairs();
            String trackName;
            for (auto* e : seq)
                if (e->message.isTrackNameEvent() && trackName.isEmpty()) trackName = e->message.getTextFromTextMetaEvent().trim();
            for (auto* e : seq)
                if (e->message.isNoteOn())
                {
                    const int key = byChannel ? e->message.getChannel() : ti;
                    auto& p = parts[key];
                    if (p.name.isEmpty())
                        p.name = (! byChannel && trackName.isNotEmpty()) ? trackName
                               : (e->message.getChannel() == 10 ? String ("Drums") : "Ch " + String (e->message.getChannel()));
                    const double a = e->message.getTimeStamp() / tpq;
                    const double b = e->noteOffObject != nullptr ? e->noteOffObject->message.getTimeStamp() / tpq : a + 0.25;
                    p.notes.push_back ({ e->message.getNoteNumber(), e->message.getVelocity(), a, jmax (0.02, b - a) });
                    end = jmax (end, b);
                }
        }
        if (parts.empty()) { say (f.getFileName() + ": no notes in it"); continue; }
        const double len = jmax (bars::at (*edit, at).len(), bars::ceilTo (*edit, at + end) - at);
        const bool multi = parts.size() > 1;
        bool first = true;
        te::MidiClip* firstClip = nullptr;   /* the KEY EDITOR opens it right away: the notes are there to see */
        for (auto& [key, part] : parts)
        {
            /* the first part goes where it was dropped, every further part gets its own track, all from the same beat */
            te::AudioTrack* dest = first ? t : addTrack (nullptr);
            if (dest == nullptr) break;
            if (multi && ! first) dest->setName (part.name.substring (0, 24));
            auto* clip = addClip (*dest, te::BeatPosition::fromBeats (at), te::BeatDuration::fromBeats (len));
            if (clip == nullptr) break;
            clip->setName ((multi ? part.name : f.getFileNameWithoutExtension()).substring (0, 32));
            for (auto& x : part.notes)
                clip->getSequence().addNote (x.note, te::BeatPosition::fromBeats (x.start), te::BeatDuration::fromBeats (x.len), x.vel, 0, nullptr);
            if (firstClip == nullptr) firstClip = clip;
            first = false;
        }
        if (firstClip != nullptr) selectClip (firstClip);   /* selects its track too */
        else if (multi) selectTrack (t);
        at += len;   /* several files: one after the other */
        ++n;
    }
    if (n > 0) { say (n == 1 ? files[0].getFileName() + " is in" : String (n) + " MIDI files are in"); changed(); }
    return n;
}

te::AudioTrack* Session::addAudioTrack()
{
    const OneUndoStep one (*edit, "Add audio track");
    auto ts = tracks();
    auto t = edit->insertNewAudioTrack (endOfSong(), nullptr);
    if (t == nullptr) return nullptr;
    int n = 1;
    for (auto* x : ts) if (! isInstrumentTrack (*x) && x != beatTrack()) ++n;
    t->setName ("AUDIO " + String (n));
    t->setColour (theme::trackColour (ts.size() + 1));
    ensureChannelStrip (t->pluginList);
    openAudioInputs();
    if (auto* def = engine.getDeviceManager().getDefaultWaveInDevice()) setInput (*t, def->getName());
    selectTrack (t.get());
    return t.get();
}

bool Session::isInstrumentTrack (te::AudioTrack& t)
{
    if (isHardware (t)) return true;
    for (auto* p : t.pluginList)
        if (p->isSynth() || dynamic_cast<te::SamplerPlugin*> (p) != nullptr) return true;
    return false;
}

static const Identifier inputID ("d4wnInput");

void Session::openAudioInputs() const
{
    if (! d4wn::inputs::ensure (engine)) return;
    const_cast<Session*> (this)->enableInputs();
    if (duck != nullptr) duck->resume();      /* it waited for the inputs */
}

void Session::setVoiceDuck (bool on)
{
    if (on) openAudioInputs();
    if (! duck->setOn (on)) { say ("VOICE DUCK: no microphone here. Pick a sound card with an input in SETUP"); return; }
    if (! on) { say ("VOICE DUCK off: the music stays where it is"); return; }
    tendDuck();
    const te::AudioTrack* mine = nullptr;
    for (auto* t : tracks()) if (isVoiceTrack (*t)) mine = t;
    say ("VOICE DUCK on: talk into " + duck->mic() + " and the music goes " + String (VoiceDuck::depth()) + " dB down until you are done"
         + (mine != nullptr ? ". " + mine->getName() + " is your voice and stays up" : String()));
}

bool Session::isVoiceTrack (te::AudioTrack& t) const
{
    if (duck == nullptr || isHardware (t) || ! hearsInput (t)) return false;
    const auto in = inputOf (t); const int at = duck->place();
    if (in.isEmpty() || at < 0) return false;
    for (auto* w : engine.getDeviceManager().getWaveInputDevices())
        if (w->getName() == in) for (auto& c : w->getChannels()) if (c.indexInDevice == at) return true;
    return false;
}

void Session::tendDuck()
{
    if (duck == nullptr || edit == nullptr) return;
    const bool on = duck->isOn();
    if (! on && ! duckTended) return;
    duckTended = on;
    /* (a return rings out by itself: what goes into it is already down) */
    for (auto* t : tracks()) if (auto* v = t->getVolumePlugin()) v->d4wnSpared = ! on || isReturnTrack (*t) || isVoiceTrack (*t);
}

StringArray Session::audioInputs() const
{
    openAudioInputs();
    StringArray out;
    for (auto* w : engine.getDeviceManager().getWaveInputDevices()) out.add (w->getName());
    return out;
}

String Session::inputOf (te::AudioTrack& t) const { return t.state.getProperty (inputID).toString(); }

void Session::setInput (te::AudioTrack& t, const String& name)
{
    const bool armed = isArmed (t);
    if (armed) setArmed (t, false);
    t.state.setProperty (inputID, name, nullptr);
    routeInput (t);
    if (armed) setArmed (t, true);
    changed();
}

/* THE CLICK: made here and kept as two little files, the 1 and the other beats */
static float clickAt (int kind, bool one, double t, Random& r)
{
    const double tau = MathConstants<double>::twoPi, noise = r.nextDouble() * 2.0 - 1.0;
    auto tone = [&] (double hz, double decay) { return std::sin (tau * hz * t) * std::exp (-t * decay); };
    switch (kind)
    {
        case 1:  return (float) (0.75 * tone (one ? 1250 : 940, 85) + 0.25 * tone (one ? 2870 : 2160, 140));                                       /* a wood block */
        case 2:  return (float) (0.55 * noise * std::exp (-t * 420) + 0.45 * tone (one ? 2300 : 1750, 210) + 0.2 * tone (one ? 520 : 430, 120));    /* two sticks */
        case 3:  return (float) (0.6 * std::sin (tau * (one ? 1760 : 880) * t) * (t < 0.045 ? 1.0 : std::exp (-(t - 0.045) * 500)));                /* a digital watch */
        case 4:  { auto sq = [&] (double hz) { return std::sin (tau * hz * t) > 0 ? 1.0 : -1.0; }; return (float) (0.28 * (sq (one ? 845 : 562) + sq (one ? 1270 : 845)) * std::exp (-t * (one ? 26 : 40))); }
        default: return (float) (0.7 * tone (one ? 660 : 440, 55));                                                                                /* soft: late at night */
    }
}

int Session::clickSound() const { return jlimit (0, clickSounds().size() - 1, surfaceSettings().getIntValue ("clickSound", 0)); }
void Session::setClickSound (int kind)
{
    kind = jlimit (0, clickSounds().size() - 1, kind);
    surfaceSettings().setValue ("clickSound", kind); surfaceSettings().saveIfNeeded();
    const auto dir = d4wnHome().getChildFile ("Clicks"); dir.createDirectory();
    for (bool one : { true, false })
    {
        String path;
        if (kind > 0)
        {
            const auto f = dir.getChildFile (clickSounds()[kind].toLowerCase() + (one ? "-1.wav" : ".wav"));
            if (! f.existsAsFile())
            {
                Random r (kind * 7 + one); AudioBuffer<float> b (1, 7200);
                for (int i = 0; i < b.getNumSamples(); ++i) b.setSample (0, i, jlimit (-0.95f, 0.95f, clickAt (kind, one, i / 48000.0, r) * jmin (1.0f, (float) i / 24.0f) * jmin (1.0f, (float) (7199 - i) / 480.0f)));
                if (auto os = f.createOutputStream()) if (std::unique_ptr<AudioFormatWriter> w (WavAudioFormat().createWriterFor (os.release(), 48000, 1, 24, {}, 0)); w != nullptr) w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
            }
            path = f.getFullPathName();
        }
        te::Click::setClickWaveFile (engine, one, path);
    }
    edit->restartPlayback();
}

bool Session::isMonoInput (const String& name) const
{
    for (auto* w : engine.getDeviceManager().getWaveInputDevices()) if (w->getName() == name) return w->getChannelSet().size() == 1;
    return false;
}

te::AudioTrack* Session::addAudioTrack (bool mono)
{
    const OneUndoStep one (*edit, "Add audio track");
    auto* t = addAudioTrack();
    if (t == nullptr) return nullptr;
    for (auto& in : audioInputs()) if (isMonoInput (in) == mono) { setInput (*t, in); break; }
    return t;
}

void Session::routeInput (te::AudioTrack& t)
{
    if (isInstrumentTrack (t) || isRack (t)) return;
    const String input = inputOf (t);
    const bool wanted = monitorOf (t) == monitorOn;
    bool found = false;
    for (auto* in : edit->getAllInputDevices())
    {
        auto& dev = in->getInputDevice();
        if (dev.getDeviceType() != te::InputDevice::waveDevice || dev.isTrackDevice()) continue;
        dev.setMonitorMode (te::InputDevice::MonitorMode::automatic);
        const bool mine = ! found && (input.isEmpty() || dev.getName() == input);
        found = found || mine;
        const bool there = in->getTargets().contains (t.itemID);
        if (mine && wanted && ! there)
        {
            [[maybe_unused]] auto r = in->setTarget (t.itemID, false, nullptr, 0);
            in->setRecordingEnabled (t.itemID, false);       /* heard, not recorded: that is R */
        }
        else if (! mine && there) [[maybe_unused]] auto r = in->removeTarget (t.itemID, nullptr);
    }
}

void Session::setMonitor (te::AudioTrack& t, int m)
{
    if (isInstrumentTrack (t) || isRack (t)) return;
    if (m == monitorOn) openAudioInputs();
    if (m == monitorArmed) t.state.removeProperty ("d4wnMonitor", nullptr); else t.state.setProperty ("d4wnMonitor", m, nullptr);
    edit->getTransport().ensureContextAllocated();
    routeInput (t);
    edit->restartPlayback();
    say (m == monitorOn ? "MONITOR: you hear " + (inputOf (t).isNotEmpty() ? inputOf (t) : String ("the input")) + " through " + t.getName() + ", with its effects and sends. Headphones on, or it howls"
       : m == monitorNever ? t.getName() + ": its input is never heard, not even while it records" : t.getName() + ": its input is heard while R is on");
    changed();
}

void Session::deleteTrack (te::AudioTrack* t)
{
    const OneUndoStep one (*edit, "Delete track");
    if (t == nullptr) return;   /* the last drum rack can go too: + CHANNEL in BEAT makes a new one */
    const bool wasSelected = t->itemID == selTrack;
    const bool byHead = t->itemID == headPicked;
    const int place = tracks().indexOf (t);
    if (byHead) headPicked = {};
    if (wasSelected) selTrack = {};
    if (t->itemID == rackSel) rackSel = {};
    for (auto* p : t->pluginList) p->hideWindowForShutdown();   /* no window stays behind of a plugin that is gone */
    edit->deleteTrack (t);
    dropEmptyGroups();
    rackPicked();
    if (wasSelected)   /* the keyboard and the inspector move to the next track instead of pointing at nothing */
        if (const auto now = tracks(); ! now.isEmpty() && place >= 0)
        {
            auto* next = now[jmin (place, now.size() - 1)];
            selectTrack (next);
            if (byHead && place < now.size()) headPicked = next->itemID;      /* Del again takes the next one, down to the last; never on upwards */
        }
    routeKeyboards();   /* its keyboard is free again */
    changed();
}

bool Session::deletePickedTrack()
{
    for (auto* t : tracks())
        if (t->itemID == headPicked && headPicked == selTrack)
        {
            static uint32 last = 0;      /* the key held down repeats by itself: that must not eat the whole song */
            const uint32 now = Time::getMillisecondCounter(), since = now - last;
            last = now;
            if (since < 120) return true;
            const auto name = t->getName();
            deleteTrack (t);
            say (name + " is deleted - Ctrl+Z brings it back");
            return true;
        }
    return false;
}

/* NOTES OF ANOTHER TRACK (tools/engine_patch.cmake, "notes from a track") */
static const Identifier notesFromID ("d4wnNotesFrom");
te::AudioTrack* Session::notesFrom (te::AudioTrack& t) const
{
    const auto id = t.state[notesFromID].toString();
    if (id.isNotEmpty()) for (auto* o : tracks()) if (o != &t && o->itemID.toString() == id) return o;
    return nullptr;
}

bool Session::setNotesFrom (te::AudioTrack& t, te::AudioTrack* giver)
{
    int hops = 0;
    for (auto* x = giver; x != nullptr && hops < 64; x = notesFrom (*x), ++hops)
        if (x == &t) { say (t.getName() + " already gives its notes to " + giver->getName()); return false; }
    if (giver == nullptr) t.state.removeProperty (notesFromID, nullptr); else t.state.setProperty (notesFromID, giver->itemID.toString(), nullptr);
    silence (&t);
    edit->restartPlayback();
    say (giver != nullptr ? t.getName() + " is layered with " + giver->getName() + ": select " + giver->getName() + " and play, both sound"
                          : t.getName() + " plays only its own notes");
    changed();
    return true;
}

te::MidiClip* Session::addClip (te::AudioTrack& t, te::BeatPosition start, te::BeatDuration length)
{
    auto& ts = edit->tempoSequence;
    auto c = t.insertMIDIClip ("Clip", { ts.toTime (start), ts.toTime (start + length) }, nullptr);
    if (c != nullptr && isHardware (t)) c->setMidiChannel (te::MidiChannel (channelOf (t)));
    return c.get();
}

/* --------------------------------------------------------------------------------- plugins --- */
bool Session::isSwtd (const PluginDescription& d)
{
    return d.manufacturerName.containsIgnoreCase ("swtdr34mz") || d.manufacturerName.containsIgnoreCase ("SWTD");
}

bool Session::isSwtdPlugin (te::Plugin& p)
{
    if (auto* ext = dynamic_cast<te::ExternalPlugin*> (&p)) return isSwtd (ext->desc);
    return false;
}

/* a plugin found twice (the .vst3 bundle and the file inside it, or two copies on disk) is listed once */
static bool insideBundle (const String& path)
{
    const auto p = path.replaceCharacter ('\\', '/').toLowerCase();
    const int i = p.indexOf (".vst3/");
    return i >= 0 && i + 6 < p.length();
}

/* One of ours can be there as VST3, Audio Unit and LV2; after a scan of the Audio Units every one stood in the lists twice. It is listed once: the VST3, which
   brings BEAT's link and the plugin's card along, unless somebody has hidden that one to get rid of the double. Songs with the other one open as they are */
static int formatRank (const PluginDescription& d)
{
    return (PluginLibrary::get().isHidden (d.createIdentifierString()) ? 8 : 0) + (d.pluginFormatName == "VST3" ? 0 : d.pluginFormatName == "AudioUnit" ? 2 : 4) + (insideBundle (d.fileOrIdentifier) ? 1 : 0);
}

static Array<PluginDescription> pick (te::Engine& e, bool swtd, bool instruments)
{
    Array<PluginDescription> out;
    StringArray seen;
    auto types = e.getPluginManager().knownPluginList.getTypes();
    std::stable_sort (types.begin(), types.end(), [] (auto& a, auto& b) { return formatRank (a) < formatRank (b); });
    for (auto& d : types)
        if (Session::isSwtd (d) == swtd && d.isInstrument == instruments)
        {
            const auto key = ((swtd ? String ("swtd") : d.pluginFormatName + "|" + d.manufacturerName) + "|" + d.name.trim()).toLowerCase();
            if (seen.contains (key)) continue;
            seen.add (key);
            out.add (d);
        }
    std::sort (out.begin(), out.end(), [] (auto& a, auto& b) { return a.name.compareIgnoreCase (b.name) < 0; });
    return out;
}

/* somebody else's plugin that is there in two formats stays in the list twice (its licence or the newer version may be in either) and says which is which */
String Session::formatIfTwice (const Array<PluginDescription>& list, const PluginDescription& d)
{
    for (auto& o : list)
        if (o.pluginFormatName != d.pluginFormatName && o.name.equalsIgnoreCase (d.name) && o.manufacturerName.equalsIgnoreCase (d.manufacturerName))
            return d.pluginFormatName == "AudioUnit" ? String ("AU") : d.pluginFormatName;
    return {};
}

Array<PluginDescription> Session::swtdInstruments() const  { return pick (engine, true, true); }
Array<PluginDescription> Session::otherInstruments() const { return pick (engine, false, true); }
Array<PluginDescription> Session::swtdEffects() const
{
    /* V0LN4 lives in the MIX room (VISUAL button), not in the effect list */
    auto out = pick (engine, true, false);
    out.removeIf ([] (const PluginDescription& d) { return d.name.containsIgnoreCase ("V0LN4") || d.name.containsIgnoreCase ("VOLNA"); });
    /* the plugin of the same name for other DAWs: here the one that is built in knows the song's keys, twice would only confuse. (Songs that hold the plugin still open it) */
    out.removeIf ([] (const PluginDescription& d) { return d.name.trim().equalsIgnoreCase ("STIMMBRUCH"); });
    out.add (voiceTuneDesc());
    std::sort (out.begin(), out.end(), [] (auto& a, auto& b) { return a.name.compareIgnoreCase (b.name) < 0; });
    return out;
}
Array<PluginDescription> Session::otherEffects() const     { return pick (engine, false, false); }

PluginDescription Session::voiceTuneDesc()
{
    PluginDescription d;
    d.name = d.descriptiveName = "STIMMBRUCH"; d.pluginFormatName = "D4WN"; d.fileOrIdentifier = "voicetune"; d.manufacturerName = "swtdr34mz"; d.category = "Fx|Pitch Shift";
    d.isInstrument = false; d.uniqueId = d.deprecatedUid = 0x564f4943;
    return d;
}

/* The song's keys, beat by beat: from the chord lane, every note in it (drums left out) and what is heard in its loops and
   recordings (the voices themselves left out). D4WN knows the whole song, so a change comes on the beat it belongs to */
void Session::feedVoices()
{
    if (edit == nullptr) return;
    Array<VoiceTunePlugin*> all;
    Array<te::Track*> sung;
    Array<te::Clip*> sungClips;
    auto look = [&all] (te::PluginList& l) { const int had = all.size(); for (auto* p : l.getPlugins()) if (auto* v = dynamic_cast<VoiceTunePlugin*> (p)) all.add (v); return all.size() > had; };
    for (auto* t : te::getAudioTracks (*edit))
    {
        if (look (t->pluginList)) sung.add (t);
        for (auto* c : t->getClips()) if (auto* l = c->getPluginList()) if (look (*l)) sungClips.add (c);
    }
    for (auto* f : te::getTracksOfType<te::FolderTrack> (*edit, true)) if (look (f->pluginList)) sung.add (f);
    look (edit->getMasterPluginList());
    Array<NoteFxPlugin*> devices;
    for (auto* t : te::getAudioTracks (*edit)) devices.addArray (noteFx (*t));
    if (all.isEmpty() && devices.isEmpty()) return;
    std::vector<VoiceTunePlugin::ChordAt> lane;
    struct Song { int key = -1; std::vector<int8_t> keys; };
    auto hear = [&] (te::AudioTrack* only) -> Song      /* the whole song, or one track of it (HEARS in the panel) */
    {
    std::array<float, 12> h {};
    std::vector<voice::Notes> beats;
    auto lay = [&beats, wanted = ! all.isEmpty()] (double from, double to, int note, float weight)   /* a note rings from one beat to another */
    {
        if (! wanted || to <= 0 || to > 20000) return;
        for (auto b = (size_t) jmax (0.0, std::floor (from)); (double) b < to; ++b)
        {
            const double part = jmin (to, (double) b + 1) - jmax (from, (double) b);
            if (part <= 0) continue;
            if (b >= beats.size()) beats.resize (b + 1, voice::Notes {});
            beats[b][(size_t) ((note % 12 + 12) % 12)] += weight * (float) part;
        }
    };
    if (only == nullptr) for (auto& c : chords())
    {
        VoiceTunePlugin::ChordAt a; a.start = c.start; a.end = c.start + c.len;
        for (int i : chordmode::intervals (c.quality)) { const auto n = (size_t) (((c.root + i) % 12 + 12) % 12); a.notes[n] = true; h[n] += (float) c.len * 2.0f; lay (a.start, a.end, (int) n, 2.0f); }
        h[(size_t) ((c.root % 12 + 12) % 12)] += (float) c.len; lay (a.start, a.end, c.root, 1.0f);
        lane.push_back (a);
    }
    const double perBeat = voice::NoteEar::perSecond * 60.0 / jmax (20.0, bpm());   /* ear frames in a beat */
    for (auto* t : te::getAudioTracks (*edit))
    {
        if (only != nullptr && t != only) continue;
        const bool voices = only == nullptr && (sung.contains (t) || std::any_of (sung.begin(), sung.end(), [t] (te::Track* s) { return t->isAChildOf (*s); }));
        const bool drums = t == beatTrack() || VoiceTunePlugin::playsDrums (*t), silent = only == nullptr && t->isMuted (true);      /* (a guide track you picked may be muted) */
        for (auto* c : t->getClips())
        {
            if (auto* m = dynamic_cast<te::MidiClip*> (c))
            {
                if (drums) continue;
                const bool loops = m->isLooping() && m->getLoopLengthBeats().inBeats() > 0.001;
                const double start = m->getStartBeat().inBeats(), end = start + m->getLengthInBeats().inBeats(), off = m->getOffsetInBeats().inBeats();
                const double first = loops ? m->getLoopStartBeats().inBeats() : 0.0, len = loops ? m->getLoopLengthBeats().inBeats() : 0.0;
                const bool off1 = m->isMuted() || silent;
                for (auto* n : m->getSequence().getNotes())
                {
                    h[(size_t) (n->getNoteNumber() % 12)] += (float) jmin (4.0, n->getLengthBeats().inBeats());
                    if (off1 || n->isMute()) continue;
                    const double a = n->getStartBeat().inBeats() - first, l = n->getLengthBeats().inBeats();
                    if (loops && (a < 0 || a >= len)) continue;
                    for (double at = start - off + a; at < end; at += len) { if (at + l > start) lay (jmax (at, start), jmin (at + l, end), n->getNoteNumber(), 1.0f); if (! loops) break; }
                }
            }
            else if (auto* w = dynamic_cast<te::AudioClipBase*> (c); w != nullptr && ! all.isEmpty() && songEar != nullptr && ! voices && ! sungClips.contains (c) && ! w->isMuted() && ! silent)
            {
                const auto heard = songEar->of (w->getCurrentSourceFile());
                if (heard == nullptr) continue;
                /* as WaveNode plays it: the place in the file = (time in the clip + offset) * speed; a loop goes round */
                const auto pos = w->getPosition(); const double speed = jmax (0.01, w->getSpeedRatio()), start = pos.getStart().inSeconds(), length = pos.getLength().inSeconds(), off = pos.getOffset().inSeconds();
                const bool loops = w->isLooping(); const auto loop = w->getLoopRange(); const double ll = loops ? loop.getLength().inSeconds() : 0.0, ls = loops ? loop.getStart().inSeconds() : 0.0;
                if (loops && ll < 0.01) continue;
                const int up = roundToInt (w->getPitchChange() + (w->getTimeStretchMode() == te::TimeStretcher::disabled ? 12.0 * std::log2 (speed) : 0.0));
                const double frame = 1.0 / (voice::NoteEar::perSecond * speed) * bpm() / 60.0;
                for (size_t i = 0; i < heard->at.size(); ++i)
                {
                    const double there = heard->at[i] / speed;      /* the file at the clip's speed */
                    if (loops && (there < ls || there >= ls + ll)) continue;
                    for (double at = there - ls - off; at < length; at += ll)
                    {
                        if (at >= 0) { const double b = (start + at) * bpm() / 60.0; for (int n = 0; n < 12; ++n) if (const float v = heard->notes[i][(size_t) n]; v > 0.02f) lay (b, b + frame, n + up, 3.0f * v); }
                        if (! loops) break;
                    }
                }
            }
        }
    }
    std::vector<float> weight (beats.size());
    for (size_t b = 0; b < beats.size(); ++b)
    {
        float sum = 0; for (float v : beats[b]) sum += v;
        if (sum <= 0.05f) continue;
        for (auto& v : beats[b]) v /= sum;
        weight[b] = (float) perBeat * jmin (1.0f, sum);
    }
    return { voice::keyOf (h), voice::keysOf (beats, weight) };
    };
    const auto song = hear (nullptr);
    std::map<te::AudioTrack*, Song> alone;
    for (auto* v : all)
    {
        v->askSong = [this] { feedVoices(); };
        auto* one = v->hearsTrack();
        if (one != nullptr && alone.count (one) == 0) alone[one] = hear (one);
        const auto& k = one != nullptr ? alone[one] : song;
        v->setSong (k.key, lane, k.keys);
    }
    for (auto* n : devices) n->setSongKey (song.key);
}

/* the voice tuner sits first: after an instrument and the gate, before EQ, compressor and rooms */
static int voicePlace (te::PluginList& l)
{
    int at = 0;
    for (int i = 0; i < l.size(); ++i) if (l[i]->isSynth() || dynamic_cast<GatePlugin*> (l[i]) != nullptr || dynamic_cast<ChordModePlugin*> (l[i]) != nullptr || dynamic_cast<NoteFxPlugin*> (l[i]) != nullptr) at = i + 1;
    return at;
}

te::Plugin* Session::addEffect (te::Track& t, const PluginDescription& d, te::Plugin* before)
{
    /* the place that was asked for - never in front of the instrument */
    int wanted = before != nullptr ? t.pluginList.indexOf (before) : -1;
    if (wanted >= 0)
        for (int i = t.pluginList.size(); --i >= wanted;) if (t.pluginList[i]->isSynth()) { wanted = i + 1; break; }
    if (const int k = noteFxKind (d); k >= 0)
    {
        if (auto* at = dynamic_cast<te::AudioTrack*> (&t)) return addNoteFx (*at, k);
        say ("NOTE FX need a track with an instrument");
        return nullptr;
    }
    if (isVoiceTune (d))
    {
        te::Plugin::Ptr p = edit->getPluginCache().createNewPlugin (VoiceTunePlugin::xmlTypeName, {});
        if (p != nullptr)
        {
            t.pluginList.insertPlugin (p, wanted >= 0 ? wanted : voicePlace (t.pluginList), nullptr);
            feedVoices();
            say ("STIMMBRUCH: sing - it takes the key from your song");
        }
        changed();
        return p.get();
    }
    /* an instrument (a drum machine) is no effect: never a second one behind the first. On BEAT it takes the
       drum machine's place, anywhere else it is refused with a word */
    if (d.isInstrument)
    {
        if (&t == beatTrack()) { setBeatInstrument (&d); say (d.name + " is the BEAT's drum machine now"); }
        else say (d.name + " is an instrument - pick it as the track's instrument, not as an effect");
        return nullptr;
    }
    te::Plugin::Ptr p = edit->getPluginCache().createNewPlugin (te::ExternalPlugin::xmlTypeName, d);
    if (p != nullptr)
    {
        /* before the track's own volume/pan and meter */
        int at = t.pluginList.size();
        for (int i = 0; i < t.pluginList.size(); ++i)
            if (dynamic_cast<te::VolumeAndPanPlugin*> (t.pluginList[i]) != nullptr) { at = i; break; }
        t.pluginList.insertPlugin (p, wanted >= 0 ? wanted : at, nullptr);
    }
    changed();
    return p.get();
}

te::Plugin* Session::addClipEffect (te::Clip& c, const PluginDescription& d)
{
    auto* list = c.getPluginList();
    if (list == nullptr || d.isInstrument) { say ("CLIP FX: only on audio clips and samples - a MIDI clip gets its own track"); return nullptr; }
    if (isVoiceTune (d))
    {
        auto p = edit->getPluginCache().createNewPlugin (VoiceTunePlugin::xmlTypeName, {});
        if (p == nullptr) return nullptr;
        list->insertPlugin (p, 0, nullptr);
        feedVoices();
        changed();
        return p.get();
    }
    if (auto p = edit->getPluginCache().createNewPlugin (te::ExternalPlugin::xmlTypeName, d))
    {
        list->insertPlugin (p, -1, nullptr);
        say ("CLIP FX: " + d.name + " on " + c.getName() + " only");
        changed();
        return p.get();
    }
    return nullptr;
}

int Session::clipsToNewTrack (const Array<te::Clip*>& cs)
{
    const OneUndoStep one (*edit, "New track");
    Array<te::AudioTrack*> from;
    for (auto* c : cs) if (auto* t = dynamic_cast<te::AudioTrack*> (c->getTrack()); t != nullptr && ! isRack (*t) && c->getClipSlot() == nullptr) from.addIfNotAlreadyThere (t);
    te::AudioTrack* last = nullptr;
    for (auto* t : from)
    {
        auto copy = edit->copyTrack (t, endOfSong());
        auto* nt = dynamic_cast<te::AudioTrack*> (copy.get());
        if (nt == nullptr) continue;
        Array<te::Clip*> old; for (auto* x : nt->getClips()) old.add (x);
        for (auto* x : old) x->removeFromParent();
        for (auto* sl : nt->getClipSlotList().getClipSlots()) if (sl != nullptr) if (auto* x = sl->getClip()) x->removeFromParent();
        nt->state.removeProperty ("d4wnTakes", nullptr);
        nt->setName (t->getName() + " 2");
        for (auto* c : cs) if (c->getTrack() == t) { c->state.removeProperty ("d4wnTake", nullptr); c->state.removeProperty ("d4wnCut", nullptr); c->moveTo (*nt); }
        silence (t);
        last = nt;
    }
    if (last == nullptr) return 0;
    selectTrack (last);
    say (from.size() == 1 ? last->getName() + ": a new track with the same sound" : String (from.size()) + " new tracks with the same sounds");
    changed();
    return from.size();
}

te::AudioTrack* Session::clipOnOwnTrack (te::Clip& c)
{
    const OneUndoStep one (*edit, "Own track");
    auto* from = dynamic_cast<te::AudioTrack*> (c.getTrack());
    if (from == nullptr) return nullptr;
    auto copy = edit->copyTrack (from, after (*from));
    auto* nt = dynamic_cast<te::AudioTrack*> (copy.get());
    if (nt == nullptr) return nullptr;
    for (auto* x : nt->getClips()) x->removeFromParent();   /* the copy brings the whole track's clips: only this one stays */
    c.moveTo (*nt);
    nt->setName (from->getName() + " " + c.getName() + " FX");
    selectTrack (nt);
    say ("CLIP FX: " + c.getName() + " has its own track now (same instrument) - its inserts are for this clip only");
    changed();
    return nt;
}

/* ------------------------------------------------------------------------------- transport --- */
/* what STOP does with the playhead (SETUP): back to the start (or the loop's start), back to where PLAY began, or stay */
static PropertiesFile& playSettings()
{
    static PropertiesFile f (d4wnHome().getChildFile ("playback.txt"), {});
    return f;
}
int Session::onStopMode() const { return playSettings().getIntValue ("onStop", 0); }
void Session::setOnStopMode (int m) { playSettings().setValue ("onStop", jlimit (0, 2, m)); }
int Session::onPlayMode() const { return playSettings().getIntValue ("onPlay", -1); }
void Session::setOnPlayMode (int m) { playSettings().setValue ("onPlay", jlimit (-1, 2, m)); }

void Session::startPlay()
{
    auto& tr = edit->getTransport();
    playStartedAt = tr.getPosition();
    paused = false;
    tendExternals();
    tr.play (false);
}

void Session::stopPlay (int mode)
{
    edit->getTransport().stop (false, false);
    paused = false;
    playheadAfter (mode < 0 ? onStopMode() : mode);
}
void Session::playheadAfter (int m)
{
    auto& tr = edit->getTransport();
    if (m == 0) tr.setPosition (tr.looping.get() ? tr.getLoopRange().getStart() : te::TimePosition());
    else if (m == 1) tr.setPosition (playStartedAt);
}

void Session::toggleLoop()
{
    auto& tr = edit->getTransport();
    if (! tr.looping.get() && tr.getLoopRange().getLength().inSeconds() < 0.05)
    {
        auto& ts = edit->tempoSequence;
        const double from = bars::floorTo (*edit, ts.toBeats (tr.getPosition()).inBeats());
        tr.setLoopRange (ts.toTime (te::BeatRange (te::BeatPosition::fromBeats (from), te::BeatDuration::fromBeats (bars::span (*edit, from, 4)))));
    }
    tr.looping = ! tr.looping.get();
}

void Session::togglePlay()
{
    feedVoices();   /* (a track that is muted now says nothing about the key) */
    auto& tr = edit->getTransport();
    if (tr.isPlaying() || tr.isRecording()) { stopPlay (onPlayMode()); paused = onPlayMode() >= 0; }   /* playing, recording or counting in: PLAY stops */
    else startPlay();
    changed();
}

void Session::stop()
{
    auto& tr = edit->getTransport();
    if (tr.isPlaying()) stopPlay();
    else if (paused && onStopMode() != 2) playheadAfter (onStopMode());      /* PLAY stopped it, now STOP takes it where STOP goes */
    else tr.setPosition (0s);   /* stop again: back to the start */
    paused = false;
    changed();
}

int Session::uiSetting (const String& key, int fallback) const { return playSettings().getIntValue ("ui." + key, fallback); }
void Session::setUiSetting (const String& key, int value) { playSettings().setValue ("ui." + key, value); playSettings().saveIfNeeded(); }

te::AudioTrack* Session::armForRecord()
{
    auto* t = dynamic_cast<te::AudioTrack*> (te::findTrackForID (*edit, selTrack));
    /* the last REC armed another track by itself: this one goes to the track you are on now (it went on into the first one: the drums landed on the bass) */
    if (auto* last = dynamic_cast<te::AudioTrack*> (te::findTrackForID (*edit, autoArmed)); last != nullptr && last != t && t != nullptr) setArmed (*last, false);
    for (auto* x : tracks()) if (isArmed (*x)) return x;
    if (t == nullptr) for (auto* c : tracks()) if (! isRack (*c) && isInstrumentTrack (*c)) { t = c; break; }
    if (t == nullptr) return nullptr;
    setArmed (*t, true);
    autoArmed = t->itemID;
    return isArmed (*t) ? t : nullptr;
}

int Session::recMode() const { return jlimit (0, 3, playSettings().getIntValue ("recMode", recMerge)); }

void Session::setRecMode (int m)
{
    playSettings().setValue ("recMode", jlimit (0, 3, m));
    playSettings().saveIfNeeded();
    applyRecMode();
    say ("REC mode: " + recModeName (recMode()) + (m == recMerge ? " - plays over what is there; with LOOP every round is heard right away"
                                                  : m == recReplace ? " - overwrites what is there; with LOOP the last round stays"
                                                  : m == recOnce ? " - with LOOP: one round is recorded, then recording stops and it keeps playing in the loop"
                                                                    : " - every take in its own lane under the track, the newest plays; with LOOP one take per round"));
    changed();
}

/* the engine's MIDI inputs: merge, replace or (neither) one clip per take */
void Session::applyRecMode()
{
    const int m = recMode();
    for (auto& d : engine.getDeviceManager().getMidiInDevices())
        if (d != nullptr) { d->mergeRecordings = m == recMerge; d->replaceExistingClips = m == recReplace || m == recOnce; }
}

/* what D4WN does with a take after it was recorded: UNDO takes it back together with the take */
static const char* const afterTakeStep = "after the take";

bool Session::recordsAudio() const
{
    for (auto* t : tracks()) if (! isInstrumentTrack (*t) && ! isRack (*t) && isArmed (*t)) return true;
    return false;
}

void Session::recTick()
{
    if (edit == nullptr) return;
    auto& tr = edit->getTransport();
    const bool rec = tr.isRecording();
    const double b = beatsNow();
    if (rec && ! recWas)
    {
        recBefore.clear();
        for (auto* t : tracks()) for (auto* c : t->getClips()) recBefore.add (c->itemID.toString());
        recNotesBefore.clear();
        for (auto* t : tracks()) for (auto* c : t->getClips())
            if (auto* m = dynamic_cast<te::MidiClip*> (c)) for (auto* n : m->getSequence().getNotes()) recNotesBefore.push_back (n);
        std::sort (recNotesBefore.begin(), recNotesBefore.end());
        chordTakeStart();
        recLastBeat = b;
    }
    else if (rec && tr.looping.get() && recMode() == recOnce && b < recLastBeat - 0.5)
    {
        /* ONE TAKE: the loop came round once - recording stops, the transport keeps going and the take plays right away */
        tr.stopRecording (false);
        recLastBeat = b;
        say ("ONE TAKE: recorded - it plays in the loop now");
    }
    else if (rec && tr.looping.get() && recMode() == recMerge && b < recLastBeat - 0.5 && ! recordsAudio())      /* (sound is recorded in one go, every round is a take of its own) */
    {
        /* the loop came round: what was played lands now and plays in the next round (Cubase: cycle record, MIX) */
        tr.stopRecording (false);
        chordTakeDone();         /* before it is heard again */
        landTake();
        if (autoQuantize()) quantizeLastTake (autoQuantizeGrid());
        applyRecMode();
        tr.record (false);
        recLastBeat = b;
        recWas = true;
        recGrace = Time::getMillisecondCounter() + 400;   /* the engine needs a moment to be recording again */
        return;
    }
    if (! rec && recWas && Time::getMillisecondCounter() < recGrace) return;
    if (! rec && recWas) { Timer::callAfterDelay (700, [this, ed = edit.get()] { if (edit == nullptr || focusedEdit() != ed) return;   /* another song was opened meanwhile: its notes are not this take */
        { const OneUndoStep one (*edit, afterTakeStep); chordTakeDone(); landTake(); afterTake(); printTakes(); if (autoQuantize()) quantizeLastTake (autoQuantizeGrid()); }
        /* (what the engine still does to the new clips a moment later belongs to it too: the engine begins the next step by itself. Nothing was done: the name must not wait for the next thing you do) */
        if (edit->getUndoManager().getNumActionsInCurrentTransaction() == 0) newUndoStep (*edit, ""); }); }
    recWas = rec;
    recLastBeat = b;
    if (! rec && ! countingIn() && recWatch != nullptr) recWatch->stopTimer();
}

/* a clip opens to the left, down to this beat: its notes stay where they sound */
static void openLeft (te::MidiClip& c, double beat, UndoManager* um)
{
    const auto to = c.edit.tempoSequence.toTime (te::BeatPosition::fromBeats (beat));
    const double home = c.getStartBeat().inBeats() - c.getOffsetInBeats().inBeats();
    if (home <= beat + 1.0e-6) { c.setStart (to, true, false); return; }
    c.getSequence().moveAllBeatPositions (te::BeatDuration::fromBeats (home - beat), um);
    c.setStart (to, false, false); c.setOffset ({});
}

bool Session::notesInto (te::MidiClip& from, te::MidiClip& to, UndoManager* um)
{
    if (&from == &to || to.isLooping()) return false;
    auto& ts = from.edit.tempoSequence;
    const double zero = from.getStartBeat().inBeats() - from.getOffsetInBeats().inBeats(), first = from.getStartBeat().inBeats(), last = first + from.getLengthInBeats().inBeats();
    if (first < to.getStartBeat().inBeats() - 1.0e-6) openLeft (to, first, um);
    const double home = to.getStartBeat().inBeats() - to.getOffsetInBeats().inBeats();
    if (last > to.getStartBeat().inBeats() + to.getLengthInBeats().inBeats() + 1.0e-6) to.setEnd (ts.toTime (te::BeatPosition::fromBeats (last)), true);
    for (auto* n : from.getSequence().getNotes())
    {
        const double at = zero + n->getStartBeat().inBeats(), end = at + n->getLengthBeats().inBeats();
        if (end <= first + 1.0e-6 || at >= last - 1.0e-6) continue;      /* (cut off: not heard, not taken along) */
        auto c = n->state.createCopy(); c.setProperty (te::IDs::b, jmax (at, first) - home, nullptr); c.setProperty (te::IDs::l, jmin (end, last) - jmax (at, first), nullptr);
        to.getSequence().state.addChild (c, -1, um);
    }
    for (auto* e : from.getSequence().getControllerEvents())
        if (const double at = zero + e->getBeatPosition().inBeats(); at >= first - 1.0e-6 && at < last) { auto c = e->state.createCopy(); c.setProperty (te::IDs::b, at - home, nullptr); to.getSequence().state.addChild (c, -1, um); }
    from.removeFromParent();
    return true;
}

bool Session::isEmptyPattern (te::Clip& c)
{
    auto* sc = dynamic_cast<te::StepClip*> (&c);
    if (sc == nullptr) return false;
    for (auto p : sc->getPatterns()) for (int ch = 0; ch < sc->getChannels().size(); ++ch) if (! p.getChannel (ch).isZero()) return false;
    return true;
}

/* MERGE: a take plays over what is there, and stays one clip per track. All that was recorded since REC goes into the clip that lies there; with LOOP
   that clip is as long as the loop, so the hats of the third round stand beside the kick of the first. Over a pattern with steps in it the notes become steps */
void Session::landTake()
{
    if (edit == nullptr) return;
    if (snapTo >= 0) { snapTake (snapTo); snapTo = -1; }
    if (recMode() != recMerge) return;
    auto* um = &edit->getUndoManager();
    auto& tr = edit->getTransport(); auto& ts = edit->tempoSequence;
    const bool round = tr.looping.get();
    const auto lr = tr.getLoopRange();
    for (auto* t : tracks())
    {
        Array<te::MidiClip*> fresh, old; bool other = false;
        for (auto* c : t->getClips())
            if (auto* mc = dynamic_cast<te::MidiClip*> (c)) (recBefore.contains (mc->itemID.toString()) ? old : fresh).add (mc);
        if (fresh.isEmpty()) continue;
        auto span = fresh[0]->getPosition().time;
        for (auto* c : fresh) span = span.getUnionWith (c->getPosition().time);
        if (round && span.overlaps (lr)) span = span.getUnionWith (lr);
        Array<te::MidiClip*> under;
        for (auto* c : old) if (c->getPosition().time.overlaps (span)) { if (c->isMuted() || c->isLooping()) other = true; else under.add (c); }
        auto* sel = selectedClip();
        te::MidiClip* host = under.size() == 1 && ! other ? under[0] : under.isEmpty() ? fresh[0] : nullptr;
        if (host != nullptr)
        {
            const bool had = fresh.contains (sel);
            for (auto* c : fresh) if (c != host) notesInto (*c, *host, um);
            if (under.isEmpty() && round && ! other)      /* new: as long as the loop, if nothing else lies there */
            {
                const auto p = host->getPosition().time;
                if (p.getStart() > lr.getStart() && p.getStart() < lr.getEnd()) openLeft (*host, ts.toBeats (lr.getStart()).inBeats(), um);
                if (host->getPosition().getEnd() < lr.getEnd()) host->setEnd (lr.getEnd(), true);
            }
            if (had) selectClip (host);
        }
        else
            for (auto* c : fresh)      /* several clips there: into the one that holds it all, else it keeps its own */
                for (auto* o : under) if (o->getPosition().time.contains (c->getPosition().time)) { notesInto (*c, *o, um); break; }
        if (! isRack (*t)) continue;
        /* over steps: a pattern and a clip in one place would be two of everything */
        for (int i = t->getClips().size(); --i >= 0;)
        {
            auto* mc = dynamic_cast<te::MidiClip*> (t->getClips()[i]);
            if (mc == nullptr || recBefore.contains (mc->itemID.toString())) continue;
            struct Hit { te::StepClip* sc; int ch, st, v; };
            std::vector<Hit> hits; bool all = true; const double zero = mc->getStartBeat().inBeats() - mc->getOffsetInBeats().inBeats();
            for (auto* n : mc->getSequence().getNotes())
            {
                const double at = zero + n->getStartBeat().inBeats(); bool found = false;
                for (auto* c : t->getClips())
                    if (auto* sc = dynamic_cast<te::StepClip*> (c); sc != nullptr && ! isEmptyPattern (*sc) && at >= sc->getStartBeat().inBeats() - 0.13 && at < sc->getEndBeat().inBeats() - 0.01)
                    {
                        const double nl = sc->getPattern (0).getNoteLength().inBeats(); const int len = repeats (*sc) ? sc->getPattern (0).getNumNotes() : 1 << 20;
                        for (int ch = 0; ch < sc->getChannels().size() && ! found; ++ch)
                            if (sc->getChannels()[ch]->noteNumber.get() == n->getNoteNumber() && nl > 0.001 && len > 0) { hits.push_back ({ sc, ch, jmax (0, roundToInt ((at - patternStart (*sc)) / nl)) % len, n->getVelocity() }); found = true; }
                        if (found) break;
                    }
                all = all && found;
            }
            if (! all || hits.empty()) continue;
            for (auto& h : hits)
            {
                if (h.st >= h.sc->getPattern (0).getNumNotes()) fitPatterns();
                if (h.st < h.sc->getPattern (0).getNumNotes()) { h.sc->getPattern (0).setNote (h.ch, h.st, true); h.sc->getPattern (0).setVelocity (h.ch, h.st, (float) h.v / 127.0f); }
            }
            if (selClip == mc->itemID) selClip = {};
            mc->removeFromParent();
            say (String ((int) hits.size()) + " hits are steps of " + hits[0].sc->getName() + " now");
        }
    }
    changed();
}

te::MidiClip* Session::patternToNotes (te::StepClip& sc, te::AudioTrack& to)
{
    const OneUndoStep one (*edit, "Pattern into notes");
    auto* from = dynamic_cast<te::AudioTrack*> (sc.getTrack());
    juce::MidiMessageSequence seq; sc.generateMidiSequence (seq, false, nullptr);      /* in beats of the song */
    seq.updateMatchedPairs();
    auto clip = to.insertMIDIClip (sc.getName(), sc.getPosition().time, nullptr);
    if (clip == nullptr) return nullptr;
    clip->setOffset ({});
    auto* um = &edit->getUndoManager(); const double zero = clip->getStartBeat().inBeats();
    for (auto* e : seq)
        if (e->message.isNoteOn())
        {
            const double a = e->message.getTimeStamp() - zero, b = e->noteOffObject != nullptr ? e->noteOffObject->message.getTimeStamp() - zero : a + 0.25;
            clip->getSequence().addNote (e->message.getNoteNumber(), te::BeatPosition::fromBeats (jmax (0.0, a)), te::BeatDuration::fromBeats (jmax (0.05, b - jmax (0.0, a))), e->message.getVelocity(), 0, um);
        }
    int patterns = 0; if (from != nullptr) for (auto* c : from->getClips()) patterns += dynamic_cast<te::StepClip*> (c) != nullptr ? 1 : 0;
    if (patterns > 1) sc.removeFromParent();
    else for (int ch = 0; ch < sc.getChannels().size(); ++ch) for (auto p : sc.getPatterns()) p.setChannel (ch, {});      /* BEAT's own: it stays for new steps */
    if (from != nullptr) silence (from);
    selectOnly (clip.get()); selectClip (clip.get());
    changed();
    return clip.get();
}

/* STACKED: the new clips of the take get their own lane, and they play where they overlap the older takes. Sound always does that: notes that are merged
   are one part, but two recordings in one place were simply both heard, and with LOOP every round on top of the one before. With REPLACE and ONE TAKE
   the older sound goes, and of several rounds the last one stays */
void Session::afterTake()
{
    if (edit == nullptr) return;
    const int mode = recMode();
    for (auto* t : tracks())
    {
        const bool sound = ! isInstrumentTrack (*t) && ! isRack (*t), over = sound && (mode == recReplace || mode == recOnce);
        if (mode != recStacked && ! sound) continue;
        Array<te::Clip*> fresh;
        for (auto* c : t->getClips()) if (! recBefore.contains (c->itemID.toString())) fresh.add (c);
        if (fresh.isEmpty()) continue;
        if (over)
        {
            Array<te::TimeRange> where; bool rounds = false; for (auto* f : fresh) { where.add (f->getPosition().time); rounds = rounds || f->hasAnyTakes(); }
            for (auto& r : where) for (auto* c : Array<te::Clip*> (t->getClips())) if (recBefore.contains (c->itemID.toString()) && c->getPosition().time.overlaps (r)) te::deleteRegionOfClip (*c, r);
            if (! rounds) continue;
            const bool shown = (bool) t->state.getProperty ("d4wnTakes", false); showTakes (*t, true); playNewest (*t);
            for (auto* c : Array<te::Clip*> (t->getClips())) if (! recBefore.contains (c->itemID.toString())) { if (c->isMuted()) c->removeFromParent(); else c->state.removeProperty ("d4wnTake", nullptr); }
            if (! shown) t->state.removeProperty ("d4wnTakes", nullptr);
            clipSel.clear(); continue;
        }
        bool overlaps = false;
        for (auto* c : t->getClips())
            for (auto* f : fresh)
                if (c != f && ! fresh.contains (c) && c->getPosition().time.overlaps (f->getPosition().time)) overlaps = true;
        for (auto* f : fresh) if (f->hasAnyTakes()) overlaps = true;   /* several rounds of the loop */
        if (! overlaps) continue;
        showTakes (*t, true); playNewest (*t);
    }
    changed();
}

/* of the takes that were recorded just now the newest is heard. Was it stopped in the middle of a round, the one before plays on from there */
void Session::playNewest (te::AudioTrack& t)
{
    Array<te::Clip*> now;
    for (auto* c : t.getClips()) if (! recBefore.contains (c->itemID.toString())) now.add (c);
    std::stable_sort (now.begin(), now.end(), [] (te::Clip* a, te::Clip* b) { return (int) a->state["d4wnTake"] < (int) b->state["d4wnTake"]; });
    if (now.isEmpty()) return;
    te::EditItemID last = now.getLast()->itemID, before; const auto end = now.getLast()->getPosition().getEnd();
    for (auto* c : now) if (c != now.getLast() && c->getPosition().getEnd() > end + te::TimeDuration::fromSeconds (0.05)) before = c->itemID;
    if (auto* c = te::findClipForID (*edit, before)) compTake (*c);
    if (auto* c = te::findClipForID (*edit, last)) compTake (*c);
}


void Session::wantKeysInput()
{
    auto& dm = engine.getDeviceManager();
    for (auto& d : dm.getMidiInDevices()) if (d != nullptr && d->getName() == keysDeviceName) return;
    /* the engine adds the new input a moment later: then it is routed like every keyboard */
    dm.createVirtualMidiDevice (keysDeviceName);
    Timer::callAfterDelay (300, [this, alive = std::weak_ptr<bool> (aliveFlag)] { if (! alive.expired() && edit != nullptr) enableInputs(); });
}

void Session::setComputerKeys (bool on)
{
    computerKeys = on;
    if (on)
    {
        wantKeysInput();
        say ("KEYS on: A W S E D F T G Y H U J K O L P play, Z / X octave down / up, C / V softer / harder (M: off)");
    }
    else say ("KEYS off");
    changed();
}

void Session::keysNote (int note, bool on, int velocity)
{
    if (note < 0 || note > 127) return;
    keysDown[(size_t) note] = on;
    const auto vel = (uint8) jlimit (1, 127, velocity > 0 ? velocity : keysVelocity);
    for (auto& d : engine.getDeviceManager().getMidiInDevices())
        if (d != nullptr && d->getName() == keysDeviceName)
        {
            auto m = on ? MidiMessage::noteOn (1, note, vel) : MidiMessage::noteOff (1, note);
            m.setTimeStamp (Time::getMillisecondCounterHiRes() * 0.001);
            d->handleIncomingMidiMessage (nullptr, m);
            return;
        }
    /* no MIDI system (or the input is not there yet): at least the selected track plays it */
    if (auto* t = selectedTrack())
        t->injectLiveMidiMessage (on ? MidiMessage::noteOn (1, note, vel) : MidiMessage::noteOff (1, note), {});
}

void Session::toggleRecord()
{
    auto& tr = edit->getTransport();
    if (countingIn()) { countInTo = snapTo = -1; if (tr.isRecording()) tr.stopRecording (true); stopPlay(); say ("Count-in cancelled"); }
    else if (tr.isRecording()) { tr.stopRecording (false); say ("Recording stopped - the song plays on (STOP stops it)"); }   /* punch out: it keeps playing */
    else
    {
        applyRecMode();
        applyMidiTiming(); applyAudioTiming();      /* (the sound card may be another one by now, or its buffer) */
        /* REC with no track armed: the selected track records (an instrument its keyboard, an audio track its input) */
        if (auto* t = armForRecord()) say ("REC (" + recModeName (recMode()) + ") on " + t->getName() + " - R on a track picks where it goes, right-click REC for the mode");
        else say ("Nothing to record from: plug in a MIDI keyboard (or pick an audio input in SETUP), then REC again");
        const double pre = countInLength (true);
        if (pre > 0 && ! tr.isPlaying())
        {
            /* PRE: start the song PRE beats early with the click, punch in on the beat (our own count-in: exact and audible) */
            auto& ts = edit->tempoSequence;
            const auto at = tr.looping.get() ? tr.getLoopRange().getStart() : tr.getPosition();
            countInTo = ts.toBeats (at).inBeats();
            countInClick = edit->clickTrackEnabled.get();
            countInLoop = tr.looping.get();
            countInRecOnly = edit->clickTrackRecordingOnly.get();
            edit->clickTrackEnabled = true;
            edit->clickTrackRecordingOnly = false;   /* the count-in clicks before REC is really on */
            playStartedAt = ts.toTime (te::BeatPosition::fromBeats (countInTo));
            clipsBefore.clear();
            for (auto* t0 : tracks()) for (auto* cl : t0->getClips()) clipsBefore.add (cl->itemID.toString());
            tr.looping = false;   /* no jump into the loop while counting in */
            tr.setPosition (ts.toTime (te::BeatPosition::fromBeats (countInTo - pre - 0.12)));   /* a hair before the first count beat: the engine only clicks on a beat it passes, so the first one is heard too */
            tr.play (false);
            if (countTimer == nullptr) countTimer = std::make_unique<CountTimer> (*this);
            countTimer->startTimer (5);
            say ("Count-in: " + String (countInBeatsLeft()) + " beats, then it records");
        }
        else
        {
            /* LOOP on and stopped: the take starts at the loop's start (Cubase: cycle record) */
            if (! tr.isPlaying() && tr.looping.get()) tr.setPosition (tr.getLoopRange().getStart());
            tr.record (false);
        }
        if (recWatch == nullptr) recWatch = std::make_unique<RecWatch> (*this);
        recWas = false;
        snapTo = countInTo;                      /* (-1: no count-in) */
        recWatch->startTimer (10);
    }
    changed();
}

/* instrument tracks record MIDI from every keyboard; audio tracks record their chosen interface input */
String Session::catchLastMinutes()
{
    auto r = edit->getTransport().applyRetrospectiveRecord (false);
    changed();
    return r.wasOk() ? String ("Caught what you just played: new clips on the tracks it went to.") : r.getErrorMessage();
}

String Session::captureMidi()
{
    auto& cap = midicap::Shared::get();
    const auto take = midicap::lastTake (cap.snapshot(), Time::getMillisecondCounterHiRes(), cap.usedUntil.load());
    if (take.notes.empty()) return "MIDI CAPTURE: nothing new played yet - play on your keyboard, then press CAPTURE.";
    auto* t = selectedTrack();
    if (t != nullptr && ! isInstrumentTrack (*t) && t != beatTrack()) t = nullptr;
    if (t == nullptr)
        for (auto* tr : tracks()) if (isInstrumentTrack (*tr) && tr != beatTrack()) { t = tr; break; }
    if (t == nullptr) return "MIDI CAPTURE: add an instrument track first - the take waits.";

    auto& ts = edit->tempoSequence;
    String extra;
    /* an empty song takes the tempo of what was played */
    if (! take.played)
    {
        bool empty = true;
        for (auto* tr : tracks())
            for (auto* c : tr->getClips())
            {
                if (auto* mc = dynamic_cast<te::MidiClip*> (c)) { if (mc->getSequence().getNumNotes() > 0) empty = false; }
                else if (dynamic_cast<te::StepClip*> (c) == nullptr) empty = false;
            }
        if (empty)
        {
            std::vector<double> on;
            for (auto& n : take.notes) on.push_back ((n.on - take.notes.front().on) / 1000.0);
            if (const double g = midicap::guessBpm (on); g > 0 && std::abs (g - bpm()) >= 1.0)
            {
                setBpm (g);
                extra = " Tempo set to " + String ((int) g) + " BPM from your playing (UNDO if not).";
            }
        }
    }
    const double perSec = bpm() / 60.0;
    auto beatOf = [&] (double sec) { return ts.toBeats (te::TimePosition::fromSeconds (jmax (0.0, sec))).inBeats(); };

    /* every note in song beats */
    struct N { double on, off; int pitch, vel; };
    std::vector<N> ns;
    std::vector<std::pair<double, int>> ped;
    const double t0 = take.notes.front().on;
    double first = 1.0e12, last = 0;
    for (auto& n : take.notes)
    {
        double a, b;
        if (take.played) { a = beatOf (n.editOn); b = beatOf (n.editOff >= 0 ? n.editOff : n.editOn + (n.off - n.on) / 1000.0); }
        else { a = (n.on - t0) / 1000.0 * perSec; b = (n.off - t0) / 1000.0 * perSec; }
        ns.push_back ({ a, jmax (a + 1.0 / 64.0, b), n.pitch, n.vel });
        first = jmin (first, a); last = jmax (last, ns.back().off);
    }
    for (auto& p : take.pedal)
        ped.push_back ({ take.played ? beatOf (p.editSec) : (p.ms - t0) / 1000.0 * perSec, p.value });

    double start = bars::floorTo (*edit, first), shift = 0;
    auto wholeBars = [&] (double from, double to) { return jmax (bars::at (*edit, from).len(), bars::ceilTo (*edit, to) - from); };
    double length = wholeBars (start, last);
    if (! take.played)
    {
        /* from the bar the playhead stands in; never on top of a clip already there */
        shift = bars::floorTo (*edit, beatsNow()); length = wholeBars (shift, shift + last);
        for (auto* c : t->getClips())
        {
            const double cs = beatOf (c->getPosition().getStart().inSeconds()), ce = beatOf (c->getPosition().getEnd().inSeconds());
            if (cs < shift + length - 1.0e-6 && ce > shift + 1.0e-6) { shift = jmax (shift, bars::ceilTo (*edit, ce)); length = wholeBars (shift, shift + last); }
        }
        start = 0;
    }

    auto& um = edit->getUndoManager();
    um.beginNewTransaction ("MIDI capture");
    auto* clip = addClip (*t, te::BeatPosition::fromBeats (start + shift), te::BeatDuration::fromBeats (length));
    if (clip == nullptr) return "MIDI CAPTURE: the clip could not be made.";
    clip->setName ("CAPTURE");
    auto& seq = clip->getSequence();
    for (auto& n : ns)
        seq.addNote (n.pitch, te::BeatPosition::fromBeats (n.on - start), te::BeatDuration::fromBeats (n.off - n.on), n.vel, 0, &um);
    for (auto& [b, v] : ped)
        seq.addControllerEvent (te::BeatPosition::fromBeats (jlimit (0.0, length, b - start)), 64, v << 7, &um);
    cap.usedUntil = take.endMs;
    selectTrack (t);
    selectClip (clip);
    changed();
    const int howMany = roundToInt (bars::count (*edit, start + shift, start + shift + length));
    return "MIDI CAPTURE: " + String ((int) ns.size()) + " notes, " + String (howMany) + (howMany == 1 ? " bar" : " bars") + " on " + t->getName()
         + (take.played ? String (" - where you played them.") : " - from bar " + String (bars::at (*edit, start + shift).index + 1) + ".") + extra;
}

void Session::setArmed (te::AudioTrack& t, bool arm)
{
    const bool inst = isInstrumentTrack (t) || isRack (t);
    if (arm && ! inst) openAudioInputs();
    const String input = inputOf (t);
    bool waveFound = false;
    for (auto* in : edit->getAllInputDevices())
    {
        auto& dev = in->getInputDevice();
        const bool midi = isKeyboard (dev);
        const bool wave = dev.getDeviceType() == te::InputDevice::waveDevice;
        /* a track with a keyboard of its own records that one, the others everything that is not taken */
        const auto* owner = midi ? keyboardOwner (dev.getName()) : nullptr;
        const bool first = wave && ! dev.isTrackDevice() && ! waveFound && (input.isEmpty() || dev.getName() == input);   /* one input, not the pair and its halves */
        waveFound = waveFound || first;
        const bool wanted = inst ? midi && (owner == &t || (owner == nullptr && (keysOf (t).isEmpty() || in->getTargets().contains (t.itemID)))) : first;
        if (! wanted)
        {
            if (in->getTargets().contains (t.itemID)) in->setRecordingEnabled (t.itemID, false);
            if (wave && ! inst && ! dev.isTrackDevice() && in->getTargets().contains (t.itemID)) [[maybe_unused]] auto r = in->removeTarget (t.itemID, nullptr);
            continue;
        }
        if (arm && ! in->getTargets().contains (t.itemID))
            [[maybe_unused]] auto r = in->setTarget (t.itemID, midi, nullptr, 0);
        if (in->getTargets().contains (t.itemID))
            in->setRecordingEnabled (t.itemID, arm);
        if (wave) dev.setMonitorMode (te::InputDevice::MonitorMode::automatic);     /* (another track may listen to it too) */
    }
    /* what is heard is fixed when the graph is built, and STIMMBRUCH on the track goes over to LIVE or back with it */
    if (! inst && ! edit->getTransport().isRecording()) edit->restartPlayback();
    changed();
}

bool Session::isArmed (te::AudioTrack& t) const
{
    for (auto* in : edit->getAllInputDevices())
        if (in->isRecordingEnabled (t.itemID)) return true;
    return false;
}

double Session::bpm() const { return edit->tempoSequence.getTempos()[0]->getBpm(); }
void Session::setBpm (double b)
{
    if (clockLeads()) { say (clockMaster() + " sets the tempo (SETUP > CONTROLLERS > SYNC)"); return; }
    takeBpm (b);
}
void Session::takeBpm (double b) { edit->tempoSequence.getTempos()[0]->setBpm (jlimit (40.0, 300.0, b)); songBpm() = bpm(); }
double Session::songSeconds() const
{
    double end = 0;
    for (auto* t : tracks()) for (auto* c : t->getClips()) end = jmax (end, c->getPosition().getEnd().inSeconds());
    return end;
}

double Session::beatsNow() const { return edit->tempoSequence.toBeats (edit->getTransport().getPosition()).inBeats(); }

te::BeatDuration Session::loopLength() const
{
    auto r = edit->getTransport().getLoopRange();
    auto& ts = edit->tempoSequence;
    return ts.toBeats (r.getEnd()) - ts.toBeats (r.getStart());
}

/* ------------------------------------------------------------------------------ mode, mastering --- */
static const Identifier modeID ("d4wnMode");

Session::Mode Session::mode() const
{
    auto v = edit->state.getProperty (modeID).toString();
    return v == "beginner" ? Mode::beginner : v == "pro" ? Mode::pro : Mode::unset;
}

void Session::setMode (Mode m)
{
    edit->state.setProperty (modeID, m == Mode::beginner ? "beginner" : m == Mode::pro ? "pro" : "", nullptr);
    changed();
}

bool Session::isMasteringPlugin (const te::Plugin& p) { return p.getName().containsIgnoreCase ("STR34M1X") || dynamic_cast<const MasterPlugin*> (&p) != nullptr; }
bool Session::isStreamPlugin (const te::Plugin& p) { return p.getName().containsIgnoreCase ("STR34M1X"); }

MasterPlugin* Session::masterPlugin() const
{
    for (auto* p : edit->getMasterPluginList()) if (auto* m = dynamic_cast<MasterPlugin*> (p)) return m;
    return nullptr;
}

void Session::ensureMastering()
{
    auto& list = edit->getMasterPluginList();
    /* D4WN MASTER right after the master's own EQ/COMP, then STR34M1X, then the ear protection */
    if (masterPlugin() == nullptr)
        if (auto p = edit->getPluginCache().createNewPlugin (MasterPlugin::xmlTypeName, {}))
        {
            int at = 0;
            for (int i = 0; i < list.size(); ++i) if (isStripPlugin (*list[i])) at = i + 1;
            list.insertPlugin (p, at, nullptr);
            if (auto* m = dynamic_cast<MasterPlugin*> (p.get())) { m->preset (4); m->setActive (false); }   /* there, set gently, and off: you switch the mastering on */
        }
    /* off used to mean the whole plugin was off, its meters and CHECK too: same sound, but it goes on measuring */
    if (auto* m = masterPlugin(); m != nullptr && ! m->isEnabled()) { m->setActive (false); m->setEnabled (true); }
    bool has = false;
    for (auto* p : list) has |= isStreamPlugin (*p);
    if (! has)
        for (auto& d : engine.getPluginManager().knownPluginList.getTypes())
            if (d.name.containsIgnoreCase ("STR34M1X"))
            {
                if (auto p = edit->getPluginCache().createNewPlugin (te::ExternalPlugin::xmlTypeName, d))
                    list.insertPlugin (p, -1, nullptr);
                break;
            }
    /* the ear protection is always the very last thing */
    for (auto* p : list)
        if (p->getPluginType() == SafetyPlugin::xmlTypeName) p->deleteFromParent();
    if (auto p = edit->getPluginCache().createNewPlugin (SafetyPlugin::xmlTypeName, {}))
        list.insertPlugin (p, -1, nullptr);
    changed();
}

bool Session::isHiddenPlugin (const te::Plugin& p) { return isStripPlugin (p) || dynamic_cast<const ReferencePlugin*> (&p) != nullptr || dynamic_cast<const MonitorPlugin*> (&p) != nullptr || dynamic_cast<const GatePlugin*> (&p) != nullptr || dynamic_cast<const PumpPlugin*> (&p) != nullptr || dynamic_cast<const PerformPlugin*> (&p) != nullptr || dynamic_cast<const SafetyPlugin*> (&p) != nullptr || dynamic_cast<const VcaGainPlugin*> (&p) != nullptr || dynamic_cast<const ChordModePlugin*> (&p) != nullptr || dynamic_cast<const NoteFxPlugin*> (&p) != nullptr; }

/* ---------------------------------------------------------------------------- channel strip --- */
static const Identifier stripID ("d4wnStrip"), compTypeID ("d4wnComp"), amountID ("d4wnAmount");

const char* Session::compTypeName (int t)
{
    static const char* n[] = { "GLUE", "DRUMS", "SYNTH", "VOX/GTR", "CHANNEL" };
    return n[jlimit (0, (int) numCompTypes - 1, t)];
}

bool Session::isStripPlugin (const te::Plugin& p) { return p.state.getProperty (stripID); }

void Session::ensureChannelStrip (te::PluginList& list)
{
    bool hasEq = false, hasComp = false, hasConsole = false;
    for (auto* p : list)
        if (isStripPlugin (*p))
        {
            hasEq |= dynamic_cast<StripEqPlugin*> (p) != nullptr;
            hasComp |= dynamic_cast<te::CompressorPlugin*> (p) != nullptr;
            hasConsole |= dynamic_cast<ConsolePlugin*> (p) != nullptr;
        }
    /* the console sound: on in every song made since it exists; older songs keep their clean sound */
    const bool console = (bool) edit->state.getProperty (consoleSongID, false);
    /* before the volume fader (or at the start of the master chain) */
    int at = 0;
    for (int i = 0; i < list.size(); ++i)
        if (dynamic_cast<te::VolumeAndPanPlugin*> (list[i]) != nullptr) { at = i; break; }
        else if (list[i]->isSynth() || dynamic_cast<te::SamplerPlugin*> (list[i]) != nullptr) at = i + 1;

    if (! hasEq)
        if (auto p = edit->getPluginCache().createNewPlugin (StripEqPlugin::xmlTypeName, {}))
        {
            p->state.setProperty (stripID, true, nullptr);
            if (console) p->state.setProperty (StripEqPlugin::consoleID, true, nullptr);
            p->setEnabled (false);
            list.insertPlugin (p, at++, nullptr);
        }
    if (! hasComp)
        if (auto p = edit->getPluginCache().createNewPlugin (console ? ConsoleCompPlugin::xmlTypeName : te::CompressorPlugin::xmlTypeName, {}))
        {
            p->state.setProperty (stripID, true, nullptr);
            p->setEnabled (false);
            list.insertPlugin (p, at, nullptr);
            if (auto* c = dynamic_cast<te::CompressorPlugin*> (p.get())) setComp (*c, glue, 0.3f);
        }
    if (! hasConsole)
        if (auto p = edit->getPluginCache().createNewPlugin (ConsolePlugin::xmlTypeName, {}))
        {
            p->state.setProperty (stripID, true, nullptr);
            p->setEnabled (console);
            /* after EQ and dynamics, right before the fader (on the master: at the start, the mix bus amp) */
            int pos = 0;
            for (int i = 0; i < list.size(); ++i)
                if (dynamic_cast<te::VolumeAndPanPlugin*> (list[i]) != nullptr) { pos = i; break; }
                else if (isStripPlugin (*list[i])) pos = i + 1;
            list.insertPlugin (p, pos, nullptr);
        }
}

template <typename T> static T* findStrip (te::PluginList& l)
{
    for (auto* p : l) if (Session::isStripPlugin (*p)) if (auto* x = dynamic_cast<T*> (p)) return x;
    return nullptr;
}

StripEqPlugin* Session::eqOf (te::AudioTrack* t) const { return findStrip<StripEqPlugin> (t != nullptr ? t->pluginList : edit->getMasterPluginList()); }
te::CompressorPlugin* Session::compOf (te::AudioTrack* t) const { return findStrip<te::CompressorPlugin> (t != nullptr ? t->pluginList : edit->getMasterPluginList()); }

int Session::compType (te::CompressorPlugin& c) { return (int) c.state.getProperty (compTypeID, 0); }
float Session::compAmount (te::CompressorPlugin& c) { return (float) c.state.getProperty (amountID, 0.3f); }

/* one knob, four characters (ratio as 1/ratio, as the engine stores it):
   GLUE  - bus glue in the SSL manner: 4:1, slow-ish attack lets transients through, auto-ish release
   DRUMS - punch: 6:1, fast attack, short release
   SYNTH - gentle levelling: 2:1, slow attack and release
   VOX/GTR - smooth and present: 3:1, medium attack, medium release
   CHANNEL - the one-knob channel compressor of a modern compact British desk: 2:1, attack 8-30 ms depending on the
             material (big hits fast, small moves slow; with the console sound), release about 300 ms
   AMOUNT lowers the threshold and adds make-up so the level stays about the same */
/* the engine puts an undone knob back into the song but not into the running plugin (fader, EQ, compressor kept their
   sound): tell every knob its value again. Knobs with automation are left to it */
static const char* const monitorStep = "monitor";
void Session::stepBack (bool forward)
{
    auto& um = edit->getUndoManager();
    /* the meter on the master (monitor()) is put in by D4WN itself: nobody did that, so UNDO does not stop there, it takes the last thing you did */
    if (forward) { if (um.getRedoDescription() == monitorStep) um.redo(); um.redo(); if (um.getRedoDescription() == afterTakeStep) um.redo(); }
    else { if (um.getUndoDescription() == monitorStep) um.undo(); const bool take = um.getUndoDescription() == afterTakeStep; um.undo(); if (take) um.undo(); }
    auto refresh = [] (te::PluginList& l) {
        for (auto* p : l)
            for (auto* a : p->getAutomatableParameters())
                if (! a->isAutomationActive()) a->updateFromAttachedValue();
    };
    for (auto* t : te::getAllTracks (*edit)) refresh (t->pluginList);
    refresh (edit->getMasterPluginList());
    pushStepExtras();
    if (auto v = edit->getMasterVolumePlugin()) for (auto* a : v->getAutomatableParameters()) if (! a->isAutomationActive()) a->updateFromAttachedValue();
}

float Session::compDepth (int type) { static const float d[] = { 24.0f, 30.0f, 24.0f, 28.0f, 24.0f }; return d[jlimit (0, (int) numCompTypes - 1, type)]; }
void Session::markComp (te::CompressorPlugin& c, int type, float amount)
{
    auto* um = &c.edit.getUndoManager();
    c.state.setProperty (compTypeID, type, um);
    c.state.setProperty (amountID, amount, um);
}

void Session::setComp (te::CompressorPlugin& c, int type, float amount)
{
    struct Ch { float ratio, attack, release, maxDepthDb; };
    static const Ch ch[] = { { 1.0f / 4, 30.0f, 120.0f, 24.0f }, { 1.0f / 6, 3.0f, 60.0f, 30.0f },
                             { 1.0f / 2, 40.0f, 250.0f, 24.0f }, { 1.0f / 3, 10.0f, 100.0f, 28.0f },
                             { 1.0f / 2, 8.0f, 300.0f, 24.0f } };
    type = jlimit (0, (int) numCompTypes - 1, type);
    amount = jlimit (0.0f, 1.0f, amount);
    c.state.setProperty (compTypeID, type, nullptr);
    c.state.setProperty (amountID, amount, nullptr);
    const auto& k = ch[type];
    const float threshDb = -amount * k.maxDepthDb;
    c.ratio.getParameter().setParameter (k.ratio, sendNotification);
    c.attackMs.getParameter().setParameter (k.attack, sendNotification);
    c.releaseMs.getParameter().setParameter (k.release, sendNotification);
    c.thresholdGain.getParameter().setParameter (Decibels::decibelsToGain (threshDb), sendNotification);
    c.outputDb.getParameter().setParameter (-threshDb * (1.0f - k.ratio) * 0.5f, sendNotification);
}

Colour Session::colourOf (te::AudioTrack& t) const
{
    auto c = t.getColour();
    if (c.isTransparent() || c == Colour()) return theme::lamp (theme::trackColour (tracks().indexOf (&t)));
    return theme::lamp (c);   /* (CALM LIGHTS: only on the screen) */
}

/* ---------------------------------------------------------------------------------- hardware --- */
static const Identifier hwID ("d4wnHw"), chID ("d4wnCh");
static const char* nameless = "EXTERNAL SYNTH";

bool Session::isHardware (te::AudioTrack& t)
{
    for (auto* p : t.pluginList) if (dynamic_cast<te::InsertPlugin*> (p) != nullptr) return true;
    return false;
}

Array<te::AudioTrack*> Session::hardwareTracks() const
{
    Array<te::AudioTrack*> out;
    for (auto* t : tracks()) if (isHardware (*t)) out.add (t);
    return out;
}

te::InsertPlugin* Session::hardwareOf (te::AudioTrack& t) const
{
    for (auto* p : t.pluginList) if (auto* i = dynamic_cast<te::InsertPlugin*> (p)) return i;
    return nullptr;
}

int Session::channelOf (te::AudioTrack& t) const { return jlimit (1, 16, (int) t.state.getProperty (chID, 1)); }
int Session::channelSetting (te::AudioTrack& t) const { return jlimit (0, 16, (int) t.state.getProperty (chID, 1)); }
bool Session::isDawPortName (const String& n) { return isDawPort (n); }

void Session::setChannel (te::AudioTrack& t, int ch)
{
    t.state.setProperty (chID, jlimit (0, 16, ch), nullptr);      /* 0: the channels as they are played (MPE) */
    for (auto* c : t.getClips())
        if (auto* mc = dynamic_cast<te::MidiClip*> (c)) mc->setMidiChannel (te::MidiChannel (channelOf (t)));
    if (auto* i = hardwareOf (t)) i->d4wnChannel = channelSetting (t);
    routeKeyboards();
    changed();
}

StringArray Session::midiOutputs() const
{
    StringArray out;
    auto& dm = engine.getDeviceManager();
    for (int i = 0; i < dm.getNumMidiOutDevices(); ++i)
        if (auto* d = dm.getMidiOutDevice (i)) out.add (d->getName());
    out.addArray (testOutputs());
    return out;
}

void Session::setHardwareOut (te::AudioTrack& t, const String& out)
{
    auto& dm = engine.getDeviceManager();
    for (int k = 0; k < dm.getNumMidiOutDevices(); ++k)            /* (it may be off, from another program's days) */
        if (auto* d = dm.getMidiOutDevice (k); d != nullptr && d->getName() == out && ! d->isEnabled()) { d->setEnabled (true); break; }
    if (auto* i = hardwareOf (t))
    {
        /* it is called like its port, unless you gave the track a name of your own */
        const auto was = i->name.get(), now = out.isNotEmpty() ? shortPort (out) : String (nameless);
        if (t.state.getProperty (hwID).toString() == "external") { if (t.getName() == was) t.setName (now); i->name = now; }
        i->outputDevice = out; i->updateDeviceTypes();
    }
    changed();
}

void Session::setHardwareIn (te::AudioTrack& t, const String& in)
{
    if (in.isNotEmpty())
    {
        openAudioInputs();
        for (auto* w : engine.getDeviceManager().getWaveInputDevices()) if (w->getName() == in && ! w->isEnabled()) { w->setEnabled (true); break; }
    }
    if (auto* i = hardwareOf (t)) { i->inputDevice = in; i->updateDeviceTypes(); }
    changed();
}

void Session::setClockOut (const String& name, bool on)
{
    auto& dm = engine.getDeviceManager();
    for (int i = 0; i < dm.getNumMidiOutDevices(); ++i)
        if (auto* d = dm.getMidiOutDevice (i); d != nullptr && d->getName() == name) { d->setEnabled (true); d->setSendingClock (on); }
    changed();
}

bool Session::isClockOut (const String& name) const
{
    auto& dm = engine.getDeviceManager();
    for (int i = 0; i < dm.getNumMidiOutDevices(); ++i)
        if (auto* d = dm.getMidiOutDevice (i); d != nullptr && d->getName() == name) return d->isSendingClock();
    return false;
}

te::AudioTrack* Session::addHardware (const var& dev)
{
    auto ts = tracks();
    auto t = edit->insertNewAudioTrack (endOfSong(), nullptr);
    if (t == nullptr) return nullptr;
    t->setName (dev["name"].toString().toUpperCase());
    t->state.setProperty (hwID, dev["id"].toString(), nullptr);
    t->state.setProperty (chID, (int) dev.getProperty ("ch", 1), nullptr);
    /* the device's own colour is often a dark grey: brighten it into a usable track colour */
    auto c = Colour::fromString ("ff" + dev["colour"].toString().fromFirstOccurrenceOf ("#", false, false));
    t->setColour (c.getPerceivedBrightness() < 0.45f ? theme::trackColour (ts.size() + 1) : c);
    if (auto p = edit->getPluginCache().createNewPlugin (te::InsertPlugin::create()))
    {
        t->pluginList.insertPlugin (p, 0, nullptr);
        if (auto* i = dynamic_cast<te::InsertPlugin*> (p.get()))
        {
            i->name = dev["name"].toString();
            auto outs = midiOutputs();
            if (! outs.isEmpty()) i->outputDevice = outs[0];
            openAudioInputs();
            if (auto* w = engine.getDeviceManager().getDefaultWaveInDevice()) i->inputDevice = w->getName();
            i->updateDeviceTypes();
        }
    }
    ensureChannelStrip (t->pluginList);
    selectTrack (t.get());
    return t.get();
}

int Session::importW1r3d (const File& f, const Array<var>& library)
{
    auto json = JSON::parse (f);
    int added = 0;
    if (auto* items = json["items"].getArray())
        for (auto& it : *items)
        {
            const String id = it["dev"].toString();
            for (auto& d : library)
                if (d["id"].toString() == id)
                {
                    if (auto* t = addHardware (d))
                    {
                        const int ch = (int) it["s"].getProperty ("rxCh", d.getProperty ("ch", 1));
                        setChannel (*t, ch);
                        ++added;
                    }
                    break;
                }
        }
    return added;
}

/* ------------------------------------------------------------------------------- sound locks --- */
static const Identifier locksID ("D4WN_LOCKS"), lockID ("LOCK"), baseID ("BASES");

te::Plugin* Session::beatInstrument() const
{
    if (auto* t = beatTrack())
        for (auto* p : t->pluginList)
            if (p->isSynth() || dynamic_cast<te::SamplerPlugin*> (p) != nullptr) return p;
    return nullptr;
}

void Session::setBeatInstrument (const PluginDescription* d)
{
    const OneUndoStep one (*edit, "BEAT instrument");
    auto* t = beatTrack();
    if (t == nullptr) return;
    bool hadWindow = false;
    if (auto* old = beatInstrument()) { hadWindow = old->windowState != nullptr && old->windowState->isWindowShowing(); old->flushPluginStateToValueTree(); old->deleteFromParent(); }
    te::Plugin::Ptr p;
    if (d != nullptr) p = edit->getPluginCache().createNewPlugin (te::ExternalPlugin::xmlTypeName, *d);
    link.clear();
    linkPats.clear(); linkTaken.clear(); linkParts.clear(); linkDetails = false;
    linkMemory.erase (t->itemID.getRawID()); linkExtras = -1;
    if (linkPoll != nullptr && rackCount() < 2) linkPoll->stopTimer();
    for (auto* c : stepClips())
    {
        c->setMuted (false);
        for (auto* ch : c->getChannels()) ch->channel = te::MidiChannel (1);
    }
    if (p != nullptr) { t->pluginList.insertPlugin (p, 0, nullptr); connectLink (true); if (const auto known = notesRemembered (p->getName()); ownNotes() && ! known.isEmpty()) setLaneNotes (known); placeChordMode(); if (hadWindow) p->showWindowExplicitly(); }
    else
    {
        /* the built-in kit again */
        if (auto k = newKit (true)) t->pluginList.insertPlugin (k, 0, nullptr);
        /* back to the built-in kit's lanes */
        for (auto* c : stepClips())
        {
            while (c->getChannels().size() > 8) c->removeChannel (c->getChannels().size() - 1);
            for (int i = 0; i < c->getChannels().size(); ++i)
                if (auto* ch = c->getChannels()[i]) { ch->noteNumber = kitNotes[i % 8]; ch->name = kitNames[i % 8]; }
        }
    }
    applyLocks();
    changed();
}

static ValueTree lockTree (te::StepClip* c)
{
    if (c == nullptr) return {};
    return c->state.getOrCreateChildWithName (locksID, nullptr);
}

Array<Session::Lock> Session::locks() const
{
    Array<Lock> out;
    for (auto l : lockTree (stepClip()))
        if (l.hasType (lockID))
            out.add ({ (int) l["ch"], (int) l["st"], l["param"].toString(), (float) l["value"] });
    return out;
}

std::optional<float> Session::lockAt (int ch, int st, const String& param) const
{
    for (auto& l : locks()) if (l.ch == ch && l.st == st && l.param == param) return l.value;
    return std::nullopt;
}

void Session::setLock (int ch, int st, const String& param, float value)
{
    auto tree = lockTree (stepClip());
    if (! tree.isValid()) return;
    /* remember the knob's own value the first time it gets locked: the steps without a lock go back to it */
    auto bases = tree.getOrCreateChildWithName (baseID, nullptr);
    if (! bases.hasProperty (param))
        if (auto* inst = beatInstrument())
            for (auto* ap : inst->getAutomatableParameters())
                if (ap->paramID == param)
                {
                    auto r = ap->getValueRange();
                    bases.setProperty (param, (ap->getCurrentBaseValue() - r.getStart()) / jmax (0.0001f, r.getLength()), nullptr);
                }
    for (auto l : tree)
        if (l.hasType (lockID) && (int) l["ch"] == ch && (int) l["st"] == st && l["param"].toString() == param)
        { l.setProperty ("value", jlimit (0.0f, 1.0f, value), nullptr); applyLocks(); return; }
    ValueTree l (lockID);
    l.setProperty ("ch", ch, nullptr).setProperty ("st", st, nullptr).setProperty ("param", param, nullptr).setProperty ("value", jlimit (0.0f, 1.0f, value), nullptr);
    tree.appendChild (l, nullptr);
    applyLocks();
}

void Session::removeLock (int ch, int st, const String& param)
{
    auto tree = lockTree (stepClip());
    for (int i = tree.getNumChildren(); --i >= 0;)
    {
        auto l = tree.getChild (i);
        if (l.hasType (lockID) && (int) l["ch"] == ch && (int) l["st"] == st && (param.isEmpty() || l["param"].toString() == param))
            tree.removeChild (i, nullptr);
    }
    applyLocks();
}

void Session::removeLocks (int ch, int st) { removeLock (ch, st, {}); }

/* the locks become automation on the instrument: the locked value for the length of its step, the knob's own
   value everywhere else, repeated over the whole pattern clip */
void Session::applyLocks()
{
    auto* inst = beatInstrument();
    auto* clip = stepClip();
    if (inst == nullptr || clip == nullptr) return;
    auto tree = lockTree (clip);
    auto bases = tree.getChildWithName (baseID);
    auto all = locks();
    auto& ts = edit->tempoSequence;
    auto p = clip->getPattern (0);
    const double stepLen = p.getNoteLength().inBeats();
    const int nSteps = jmax (1, p.getNumNotes());
    const double clipStart = clip->getStartBeat().inBeats(), clipLen = clip->getLengthInBeats().inBeats();

    for (auto* ap : inst->getAutomatableParameters())
    {
        auto& curve = ap->getCurve();
        const bool locked = std::any_of (all.begin(), all.end(), [ap] (auto& l) { return l.param == ap->paramID; });
        if (! locked) { if (bases.hasProperty (ap->paramID)) { curve.clear (nullptr); bases.removeProperty (ap->paramID, nullptr); } continue; }
        auto r = ap->getValueRange();
        auto toVal = [r] (float n) { return r.getStart() + n * r.getLength(); };
        const float base = toVal ((float) bases.getProperty (ap->paramID, 0.5f));
        curve.clear (nullptr);
        const double eps = 0.001;
        curve.addPoint (ts.toTime (te::BeatPosition::fromBeats (clipStart)), base, 0.0f, nullptr);
        const double first = patternStart (*clip);
        for (double rep = 0; first + rep < clipStart + clipLen - 1e-6; rep += stepLen * nSteps)
            for (auto& l : all)
            {
                if (l.param != ap->paramID) continue;
                const double b0 = first + rep + l.st * stepLen, b1 = b0 + stepLen;
                if (b0 >= clipStart + clipLen || b0 < clipStart - 1e-6) continue;
                curve.addPoint (ts.toTime (te::BeatPosition::fromBeats (jmax (clipStart, b0 - eps))), base, 0.0f, nullptr);
                curve.addPoint (ts.toTime (te::BeatPosition::fromBeats (b0)), toVal (l.value), 0.0f, nullptr);
                curve.addPoint (ts.toTime (te::BeatPosition::fromBeats (b1 - eps)), toVal (l.value), 0.0f, nullptr);
                curve.addPoint (ts.toTime (te::BeatPosition::fromBeats (b1)), base, 0.0f, nullptr);
            }
    }
}

/* ------------------------------------------------------------------------------ sends, sidechain --- */
static const Identifier returnID ("d4wnReturn");

const Identifier& Session::returnProperty() { return returnID; }
bool Session::isReturnTrack (te::AudioTrack& t) { return t.state.hasProperty (returnID); }

te::AudioTrack* Session::returnTrack (int bus, bool create)
{
    for (auto* t : tracks()) if (isReturnTrack (*t) && (int) t->state[returnID] == bus) return t;
    if (! create) return nullptr;
    auto t = edit->insertNewAudioTrack (endOfSong(), nullptr);
    if (t == nullptr) return nullptr;
    t->state.setProperty (returnID, bus, nullptr);
    t->setName (bus == busReverb ? "FX REVERB" : "FX DELAY");
    t->setColour (Colour (0xff6f7882));
    if (auto r = edit->getPluginCache().createNewPlugin (te::AuxReturnPlugin::xmlTypeName, {}))
    {
        if (auto* ar = dynamic_cast<te::AuxReturnPlugin*> (r.get())) ar->busNumber = bus;
        t->pluginList.insertPlugin (r, 0, nullptr);
    }
    /* the reverb return gets TIMEZONE when it is installed; else (and for the delay, until our delay pedal is out) the built-in one */
    te::Plugin::Ptr fx;
    if (bus == busReverb)
        for (auto& d : pick (engine, true, false))
            if (d.name.containsIgnoreCase ("TIMEZONE")) { fx = edit->getPluginCache().createNewPlugin (te::ExternalPlugin::xmlTypeName, d); break; }
    if (fx == nullptr) fx = edit->getPluginCache().createNewPlugin (bus == busReverb ? te::ReverbPlugin::xmlTypeName : te::DelayPlugin::xmlTypeName, {});
    if (fx != nullptr) t->pluginList.insertPlugin (fx, 1, nullptr);
    ensureChannelStrip (t->pluginList);
    changed();
    return t.get();
}

static te::AuxSendPlugin* findSend (te::AudioTrack& t, int bus)
{
    for (auto* p : t.pluginList) if (auto* a = dynamic_cast<te::AuxSendPlugin*> (p); a != nullptr && a->getBusNumber() == bus) return a;
    return nullptr;
}

float Session::sendLevel (te::AudioTrack& t, int bus) const
{
    auto* a = findSend (t, bus);
    return a != nullptr ? te::decibelsToVolumeFaderPosition (a->getGainDb()) : 0.0f;
}

void Session::setSendLevel (te::AudioTrack& t, int bus, float pos)
{
    auto* a = findSend (t, bus);
    if (a == nullptr)
    {
        if (pos <= 0.001f) return;
        returnTrack (bus, true);
        auto p = edit->getPluginCache().createNewPlugin (te::AuxSendPlugin::create());
        a = dynamic_cast<te::AuxSendPlugin*> (p.get());
        if (a == nullptr) return;
        a->busNumber = bus;
        /* after the strip and inserts, before the fader: a post-insert, pre-fader-ish send that follows mutes */
        int at = t.pluginList.size();
        for (int i = 0; i < t.pluginList.size(); ++i)
            if (dynamic_cast<te::VolumeAndPanPlugin*> (t.pluginList[i]) != nullptr) { at = i + 1; break; }
        t.pluginList.insertPlugin (p, at, nullptr);
    }
    a->setGainDb (te::volumeFaderPositionToDB (jlimit (0.0f, 1.0f, pos)));
}

void Session::setSidechain (te::AudioTrack& target, te::AudioTrack* source)
{
    auto* c = compOf (&target);
    if (c == nullptr) return;
    if (source == nullptr || source == &target)
    {
        c->setSidechainSourceID ({});
        c->useSidechainTrigger = false;
    }
    else
    {
        c->setSidechainSourceID (source->itemID);
        c->guessSidechainRouting();
        c->useSidechainTrigger = true;
        /* the classic pump: hard ratio, instant attack, a release that breathes with the beat */
        setComp (*c, drums, jmax (0.5f, compAmount (*c)));
        c->ratio.getParameter().setParameter (1.0f / 8.0f, sendNotification);
        c->attackMs.getParameter().setParameter (1.0f, sendNotification);
        c->releaseMs.getParameter().setParameter (140.0f, sendNotification);
        c->setEnabled (true);
    }
    changed();
}

te::AudioTrack* Session::sidechainOf (te::AudioTrack& t) const
{
    auto* c = compOf (&t);
    if (c == nullptr || ! c->useSidechainTrigger.get()) return nullptr;
    return dynamic_cast<te::AudioTrack*> (te::findTrackForID (*edit, c->getSidechainSourceID()));
}

/* -------------------------------------------------------------------------------------- arranger --- */
Array<te::Clip*> Session::sections() const
{
    Array<te::Clip*> out;
    if (auto* a = edit->getArrangerTrack())
        for (auto* c : a->getClips()) out.add (c);
    std::sort (out.begin(), out.end(), [] (auto* x, auto* y) { return x->getPosition().getStart() < y->getPosition().getStart(); });
    return out;
}

te::Clip* Session::addSection (double startBeat, double lengthBeats)
{
    edit->ensureArrangerTrack();
    auto* a = edit->getArrangerTrack();
    if (a == nullptr) return nullptr;
    static const char* names[] = { "INTRO", "VERSE", "BUILD", "DROP", "BREAK", "OUTRO" };
    const String name = names[sections().size() % 6];
    auto& ts = edit->tempoSequence;
    auto* c = a->insertNewClip (te::TrackItem::Type::arranger, name,
                                te::TimeRange (ts.toTime (te::BeatPosition::fromBeats (startBeat)), ts.toTime (te::BeatPosition::fromBeats (startBeat + lengthBeats))), nullptr);
    if (c != nullptr) c->setColour (theme::trackColour (sections().size() + 3));
    changed();
    return c;
}

/* copy of a section right after it: everything later moves back by its length */
void Session::duplicateSection (te::Clip& sec)
{
    const auto range = sec.getEditTimeRange();
    const auto len = range.getLength();
    for (auto* t : tracks()) { t->splitAt (range.getStart()); t->splitAt (range.getEnd()); }
    Array<te::Clip*> inside;
    for (auto* t : tracks())
        for (auto* c : t->getClips())
            if (c->getPosition().getStart() >= range.getStart() && c->getPosition().getEnd() <= range.getEnd() + te::TimeDuration::fromSeconds (1e-6))
                inside.add (c);
    te::insertSpaceIntoEdit (*edit, te::TimeRange (range.getEnd(), len));
    for (auto* c : inside)
        if (auto copy = te::duplicateClip (*c)) copy->setStart (c->getPosition().getStart() + len, false, true);
    if (auto copy = te::duplicateClip (sec)) copy->setStart (range.getEnd(), false, true);
    changed();
}

void Session::deleteSection (te::Clip& sec)
{
    const auto range = sec.getEditTimeRange();
    te::deleteRegionOfTracks (*edit, range, false, te::CloseGap::yes, nullptr);
    changed();
}

/* swap with the neighbour: copy this section past the neighbour, then take the original out */
void Session::moveSection (te::Clip& sec, bool later)
{
    auto all = sections();
    const int i = all.indexOf (&sec);
    const int j = later ? i + 1 : i - 1;
    if (i < 0 || ! isPositiveAndBelow (j, all.size())) return;
    auto* first = later ? &sec : all[j];
    auto* second = later ? all[j] : &sec;
    /* move 'first' behind 'second' */
    const auto r1 = first->getEditTimeRange(), r2 = second->getEditTimeRange();
    if (std::abs ((r1.getEnd() - r2.getStart()).inSeconds()) > 1e-3) return;   /* only neighbours that touch */
    for (auto* t : tracks()) { t->splitAt (r1.getStart()); t->splitAt (r1.getEnd()); t->splitAt (r2.getEnd()); }
    Array<te::Clip*> inside;
    for (auto* t : tracks())
        for (auto* c : t->getClips())
            if (c->getPosition().getStart() >= r1.getStart() && c->getPosition().getEnd() <= r1.getEnd() + te::TimeDuration::fromSeconds (1e-6))
                inside.add (c);
    const auto len = r1.getLength();
    te::insertSpaceIntoEdit (*edit, te::TimeRange (r2.getEnd(), len));
    const auto shift = r2.getEnd() - r1.getStart();
    for (auto* c : inside)
        if (auto copy = te::duplicateClip (*c)) copy->setStart (c->getPosition().getStart() + shift, false, true);
    if (auto copy = te::duplicateClip (*first)) copy->setStart (r2.getEnd(), false, true);
    te::deleteRegionOfTracks (*edit, r1, false, te::CloseGap::yes, nullptr);
    changed();
}

void Session::loopSection (te::Clip& sec)
{
    auto& tr = edit->getTransport();
    tr.setLoopRange (sec.getEditTimeRange());
    tr.looping = true;
    tr.setPosition (sec.getPosition().getStart());
    changed();
}

/* ------------------------------------------------------------------------------------- SWTD Link --- */
static juce::AudioPluginInstance* instanceOf (te::Plugin* p)
{
    auto* ext = dynamic_cast<te::ExternalPlugin*> (p);
    return ext != nullptr ? ext->getAudioPluginInstance() : nullptr;
}

/* a hosted VST3 hands its state over wrapped (VST3PluginState, IComponent as base64); the plugin's own data is inside */
static std::unique_ptr<XmlElement> pluginXml (juce::AudioPluginInstance& inst, std::unique_ptr<XmlElement>& outer)
{
    MemoryBlock mb;
    inst.getStateInformation (mb);
    outer = juce::AudioProcessor::getXmlFromBinary (mb.getData(), (int) mb.getSize());
    if (outer == nullptr) return nullptr;
    if (auto* comp = outer->getChildByName ("IComponent"))
    {
        MemoryBlock inner;
        if (! inner.fromBase64Encoding (comp->getAllSubText())) return nullptr;
        return juce::AudioProcessor::getXmlFromBinary (inner.getData(), (int) inner.getSize());
    }
    auto plain = std::move (outer);   /* other formats: the data itself */
    return plain;
}

static void setPluginXml (juce::AudioPluginInstance& inst, const XmlElement& xml, XmlElement* outer)
{
    MemoryBlock data;
    juce::AudioProcessor::copyXmlToBinary (xml, data);
    if (outer != nullptr)
        if (auto* comp = outer->getChildByName ("IComponent"))
        {
            comp->deleteAllTextElements();
            comp->addTextElement (data.toBase64Encoding());
            data.reset();
            juce::AudioProcessor::copyXmlToBinary (*outer, data);
        }
    inst.setStateInformation (data.getData(), (int) data.getSize());
}

String Session::sampleTarget (te::Plugin* p)
{
    auto* inst = instanceOf (p);
    if (inst == nullptr) return {};
    std::unique_ptr<XmlElement> outer;
    auto xml = pluginXml (*inst, outer);
    if (xml == nullptr) return {};
    return swtd::link::sampleInProperty (ValueTree::fromXml (*xml)).isNotEmpty() ? p->getName() : String();
}

/* the machine loads the file into its selected voice: D4WN sets the machine's sampleIn property and hands the
   state back (SWTD Link) */
bool Session::handSample (te::Plugin* p, const File& f)
{
    auto* inst = instanceOf (p);
    if (inst == nullptr || ! f.existsAsFile()) return false;
    std::unique_ptr<XmlElement> outer;
    auto xml = pluginXml (*inst, outer);
    if (xml == nullptr) return false;
    auto st = ValueTree::fromXml (*xml);
    const auto prop = swtd::link::sampleInProperty (st);
    if (prop.isEmpty()) return false;
    st.setProperty (prop, swtd::link::sampleInValue (-1, f), nullptr);
    if (auto x = st.createXml()) setPluginXml (*inst, *x, outer.get());
    say (f.getFileName() + " is now on " + p->getName() + "'s selected track");
    return true;
}

static int64 linkStepsHash (const std::vector<swtd::link::Voice>&);

/* the machine's switch DAWLESS | DAW: some keep a number (0 = DAWLESS), most a word */
static bool linkPlaysItself (const String& mode) { return mode == "0" || mode == "DAWLESS"; }
static String linkOwnMode (const ValueTree& state) { return swtd::link::dawValue (state).containsOnly ("0123456789") ? "0" : "DAWLESS"; }

bool Session::connectLink (bool importPattern)
{
    linkedRack = beatTrack() != nullptr ? beatTrack()->itemID : te::EditItemID();
    link.clear();
    auto* inst = instanceOf (beatInstrument());
    if (inst == nullptr) return false;
    std::unique_ptr<XmlElement> outer;
    auto xml = pluginXml (*inst, outer);
    if (xml == nullptr) return false;
    auto state = ValueTree::fromXml (*xml);
    link = swtd::link::read (state);
    linkDetails = swtd::link::hasDetails (state);
    linkPats = swtd::link::readPatterns (state); linkTaken = swtd::link::readTaken (state);
    linkParts = swtd::link::readParts (state);
    if (link.empty()) return false;
    for (auto* c : stepClips()) c->state.removeProperty ("d4wnOnce", nullptr);   /* its patterns are its own: they repeat as they do there */

    /* who plays the pattern: the machine's own sequencer (its SEQ view, the default) or D4WN's rack (the machine
       goes to DAW mode). The machine's own setting before D4WN changed it is kept, to give it back. */
    auto* bt = beatTrack();
    const bool rack = rackPlays();
    bool dirty = false;
    if (auto key = swtd::link::dawProperty (state); key.isNotEmpty())
    {
        const Identifier k (key);
        const String want = rack ? swtd::link::dawValue (state)
                                 : linkDetails ? linkOwnMode (state)      /* (whatever it was before: now it plays) */
                                 : bt->state.getProperty ("d4wnLinkDawOrig", state[k].toString() == swtd::link::dawValue (state) ? String ("0") : state[k].toString()).toString();
        if (rack && ! bt->state.hasProperty ("d4wnLinkDawOrig")) bt->state.setProperty ("d4wnLinkDawOrig", linkDetails && state[k].toString() == "2" ? String ("0") : state[k].toString(), nullptr);
        if (state[k].toString() != want)
        {
            /* "0" stands for "not DAW" where the machine keeps a word (DAWLESS) */
            String off = want;
            if (! rack && want == "0" && swtd::link::dawValue (state) == "DAW") off = "DAWLESS";
            state.setProperty (k, off, nullptr);
            dirty = true;
        }
    }
    if (! rack)
        if (auto lt = state.getChildWithName (swtd::link::tag); lt.hasProperty ("seqView"))
        {
            const Identifier k (lt["seqView"].toString());
            if (state[k].toString() != lt["seqViewValue"].toString()) { state.setProperty (k, lt["seqViewValue"].toString(), nullptr); dirty = true; }
        }
    if (dirty)
        if (auto out = state.createXml()) setPluginXml (*inst, *out, outer.get());
    /* or through a knob */
    if (auto lt = state.getChildWithName (swtd::link::tag); lt.hasProperty ("dawParam"))
        for (auto* ap : beatInstrument()->getAutomatableParameters())
            if (ap->getParameterName() == lt["dawParam"].toString())
            {
                if (rack) { if (! bt->state.hasProperty ("d4wnLinkParamOrig")) bt->state.setProperty ("d4wnLinkParamOrig", ap->getCurrentValue(), nullptr);
                            ap->setParameter ((float) lt["dawParamValue"], sendNotification); }
                else if (bt->state.hasProperty ("d4wnLinkParamOrig")) ap->setParameter ((float) bt->state["d4wnLinkParamOrig"], sendNotification);
                break;
            }
    /* the rack's own pattern stays quiet while the machine plays its own: nothing twice */
    const auto clips = stepClips();
    for (auto* c : clips) c->setMuted (! rack);
    if (! rack) importPattern = false;
    if (rack && linkDetails)
    {
        /* its song goes into BEAT when there is nothing of yours yet (or only what was laid out before) */
        bool any = false;
        for (auto* c : clips) for (int ch = 0; ch < c->getChannels().size(); ++ch) any = any || ! c->getPattern (0).getChannel (ch).isZero();
        const auto mark = bt->state["d4wnLaid"].toString();
        if (! any && (importPattern || (clips.size() <= 1 && mark.isEmpty()))) layOutLinkSong();
        else
        {
            for (auto* c : clips) setUpLinkClip (*c, clipPattern (*c), swtd::link::split (c->state["d4wnOff"].toString()));
            if (importPattern && any && mark.isEmpty()) say ("BEAT keeps your steps - right-click the track's name in BEAT to lay out " + beatInstrument()->getName() + "'s song instead");
        }
    }
    else if (importPattern)
    {
        for (auto* c : clips) setUpLinkClip (*c, -1, {});
        importLinkPattern();
    }
    linkHash = linkStepsHash (link);
    if (linkPoll == nullptr) linkPoll = std::make_unique<LinkPoll> (*this);
    if (rack || linkDetails) linkPoll->startTimer (linkDetails ? 350 : 700); else linkPoll->stopTimer();
    Logger::writeToLog ("SWTD Link: " + String ((int) link.size()) + " voices");
    changed();
    return true;
}

static int64 linkStepsHash (const std::vector<swtd::link::Voice>& v)
{
    int64 h = 1469598103934665603LL;
    for (auto& x : v) { h = (h ^ x.length) * 1099511628211LL; for (int st : x.steps) h = (h ^ (st + 1)) * 1099511628211LL; }
    return h == 0 ? 1 : h;
}

void Session::previewLane (int ch)
{
    auto* c = stepClip();
    auto* t = beatTrack();
    if (c == nullptr || t == nullptr || edit->getTransport().isPlaying()) return;
    if (auto* chan = c->getChannels()[ch])
    {
        static const te::MPESourceID src = te::createUniqueMPESourceID();
        t->injectLiveMidiMessage (MidiMessage::noteOn (1, chan->noteNumber.get(), (uint8) jlimit (1, 127, chan->noteValue.get())), src);
        t->injectLiveMidiMessage (MidiMessage::noteOff (1, chan->noteNumber.get()), src);
    }
}

bool Session::laneMuted (int ch) const
{
    auto* c = stepClip();
    auto* chan = c != nullptr ? c->getChannels()[ch] : nullptr;
    return chan != nullptr && chan->state.hasProperty ("d4wnMuteNote");
}

int Session::laneNote (int ch) const
{
    auto* c = stepClip();
    auto* chan = c != nullptr ? c->getChannels()[ch] : nullptr;
    if (chan == nullptr) return -1;
    return chan->state.hasProperty ("d4wnMuteNote") ? (int) chan->state["d4wnMuteNote"] : chan->noteNumber.get();
}

Array<te::StepClip*> Session::rackPatterns() const
{
    auto out = stepClips();
    if (auto* t = beatTrack())
        for (auto* sl : t->getClipSlotList().getClipSlots())
            if (sl != nullptr) if (auto* sc = dynamic_cast<te::StepClip*> (sl->getClip())) out.add (sc);
    return out;
}

bool Session::ownNotes() const { return stepClip() != nullptr && beatInstrument() != nullptr && kit() == nullptr && ! linked(); }

Array<int> Session::laneNotes() const
{
    Array<int> out;
    if (auto* c = stepClip()) for (int i = 0; i < c->getChannels().size(); ++i) out.add (laneNote (i));
    return out;
}

/* the notes go with the instrument: a new BEAT track that gets it starts with them. A line per instrument: name, tab, notes */
Array<int> Session::usualNotes() { return Array<int> (kitNotes, 8); }
static File laneNotesFile() { return d4wnHome().getChildFile ("drum-notes.txt"); }
Array<int> Session::notesRemembered (const String& instrument) const
{
    Array<int> out;
    for (auto& l : StringArray::fromLines (laneNotesFile().loadFileAsString()))
        if (l.containsChar ('\t') && l.upToFirstOccurrenceOf ("\t", false, false) == instrument)
            for (auto& t : StringArray::fromTokens (l.fromFirstOccurrenceOf ("\t", false, false), " ", "")) out.add (jlimit (1, 127, t.getIntValue()));
    return out;
}

static void rememberNotes (const String& instrument, Array<int> now, const Array<int>& before)
{
    if (now.isEmpty() || instrument.isEmpty()) return;
    for (int i = now.size(); i < before.size(); ++i) now.add (before[i]);      /* a rack with fewer lanes: the others stay known */
    StringArray lines, notes;
    for (auto& l : StringArray::fromLines (laneNotesFile().loadFileAsString()))
        if (l.containsChar ('\t') && l.upToFirstOccurrenceOf ("\t", false, false) != instrument) lines.add (l);
    for (int n : now) notes.add (String (n));
    lines.add (instrument + "\t" + notes.joinIntoString (" "));
    laneNotesFile().replaceWithText (lines.joinIntoString ("\n") + "\n");
}

void Session::setLaneNotes (const Array<int>& to)
{
    const OneUndoStep one (*edit, "The notes of the drums");
    auto* um = &edit->getUndoManager();
    for (auto* c : rackPatterns())   /* the whole song, not only its first clip */
        for (int i = 0; i < jmin (to.size(), c->getChannels().size()); ++i)
            if (auto* chan = c->getChannels()[i]; chan != nullptr && to[i] > 0)
            {
                const int n = jmin (127, to[i]);
                if (chan->state.hasProperty ("d4wnMuteNote")) chan->state.setProperty ("d4wnMuteNote", n, um);
                else if (chan->noteNumber.get() != n) chan->noteNumber = n;
            }
    if (ownNotes()) { const auto name = beatInstrument()->getName(); rememberNotes (name, laneNotes(), notesRemembered (name)); }
    changed();
}

int Session::moveLaneNotes (int by)
{
    auto now = laneNotes();
    if (! ownNotes() || now.isEmpty()) return 0;
    int lo = 127, hi = 1;
    for (int n : now) { lo = jmin (lo, n); hi = jmax (hi, n); }
    by = jlimit (1 - lo, 127 - hi, by);      /* at the end of the keyboard all of them stop, not only the last one */
    if (by == 0) return 0;
    for (auto& n : now) n += by;
    setLaneNotes (now);
    return by;
}

void Session::setLaneNote (int ch, int note)
{
    Array<int> only;                          /* 0: that lane stays as it is */
    for (int i = 0; i < ch; ++i) only.add (0);
    only.add (jlimit (1, 127, note));
    setLaneNotes (only);
}

void Session::setLaneMuted (int ch, bool m)
{
    if (laneMuted (ch) == m) return;
    for (auto* c : stepClips())   /* the whole song, not only its first clip */
    {
        auto* chan = c->getChannels()[ch];
        if (chan == nullptr || chan->state.hasProperty ("d4wnMuteNote") == m) continue;
        if (m) { chan->state.setProperty ("d4wnMuteNote", chan->noteNumber.get(), nullptr); chan->noteNumber = 0; }
        else   { chan->noteNumber = (int) chan->state["d4wnMuteNote"]; chan->state.removeProperty ("d4wnMuteNote", nullptr); }
    }
    changed();
}

void Session::soloLane (int ch)
{
    auto* c = stepClip();
    if (c == nullptr) return;
    const int n = c->getChannels().size();
    bool soloed = ! laneMuted (ch);
    for (int i = 0; i < n; ++i) if (i != ch && ! laneMuted (i)) soloed = false;
    for (int i = 0; i < n; ++i) setLaneMuted (i, soloed ? false : i != ch);
}

/* AUTO lit: every track writes (latch - a moved knob keeps its new value until STOP); off: tracks only read.
   The engine records nothing on a track in READ mode, so this is what makes AUTO work for a knob moved in a plugin. */
void Session::attachAutoOverride()
{
    if (edit == nullptr || overrideOn == edit.get()) return;
    edit->getParameterChangeHandler().addListener (autoOverride);
    overrideOn = edit.get();
}

void Session::AutoOverride::pluginParameterChanged (te::AutomatableParameter& ap, bool isFollowingAutomation)
{
    if (isFollowingAutomation || te::d4wnByItself || s.edit == nullptr) return;
    touched (ap);
    if (! ap.hasAutomationPoints()) return;
    if (! s.edit->getAutomationRecordManager().isReadingAutomation()) return;      /* READ is off: no curve is in its way */
    auto& curve = ap.getCurve();
    const bool writing = s.edit->getTransport().isPlaying() && s.edit->getAutomationRecordManager().isWritingAutomation();
    if (writing)
    {
        if (curve.bypass.get()) curve.bypass = false;   /* written into: it plays again */
        return;
    }
    if (curve.bypass.get()) return;
    curve.bypass = true;
    s.say (ap.getParameterName().toUpperCase() + ": automation off for this knob, it stays where you put it - right-click AUTO: automation back on");
}

bool Session::byHand (te::AutomatableParameter& ap, int what)
{
    static std::map<te::AutomatableParameter*, std::pair<bool, uint32>> hands;   /* held, last seen */
    static std::set<uint64> gestures;                                             /* plugins that tell when a hand is on a knob */
    const auto now = Time::getMillisecondCounter();
    if (what != 0)
    {
        if (hands.size() > 4000) hands.clear();
        hands[&ap] = { what == 1, now };
        gestures.insert (ap.automatableEditElement.itemID.getRawID());
        return true;
    }
    if (auto it = hands.find (&ap); it != hands.end() && (it->second.first || now - it->second.second < 400)) return true;
    if (now - chordmode::Shared::get().lastKnob.load() < 500) return true;
    if (gestures.count (ap.automatableEditElement.itemID.getRawID()) != 0) return false;
    return ModifierKeys::getCurrentModifiersRealtime().isAnyMouseButtonDown();   /* a plugin that never tells: the mouse has to do */
}

void Session::AutoOverride::touched (te::AutomatableParameter& ap)
{
    if (! MessageManager::existsAndIsCurrentThread() || touches.size() > 24) return;
    auto* t = dynamic_cast<te::AudioTrack*> (ap.getTrack());
    auto* p = dynamic_cast<te::Plugin*> (&ap.automatableEditElement);
    if (t == nullptr || p == nullptr || dynamic_cast<ChordModePlugin*> (p) != nullptr || dynamic_cast<VcaGainPlugin*> (p) != nullptr) return;
    for (auto& x : touches) if (x.plugin == p->itemID && x.param == ap.paramID) return;
    touches.push_back ({ t->itemID, p->itemID, ap.paramID });
    if (! isTimerRunning()) startTimer (70);
}

void Session::AutoOverride::timerCallback()
{
    stopTimer();
    const auto all = std::exchange (touches, {});
    if (s.edit == nullptr) return;
    for (auto* t : s.tracks())
    {
        int n = 0; const Touch* last = nullptr;
        for (auto& x : all) if (x.track == t->itemID) { ++n; last = &x; }
        if (n == 0 || n > 2) continue;                       /* (two: an XY pad) */
        if (! autoOn (*t)) continue;
        t->state.setProperty ("d4wnAutoPlug", last->plugin.toString(), nullptr);
        t->state.setProperty ("d4wnAutoParam", last->param, nullptr);
    }
}

bool Session::autoOn (te::AudioTrack& t)
{
    if ((bool) t.state.getProperty ("d4wnAuto", false)) return true;
    if ((bool) t.state.getProperty ("d4wnBeatAuto", true))   /* BEAT's A: lit as soon as there is automation */
        for (auto* p : t.pluginList.getPlugins())
            for (auto* a : p->getAutomatableParameters()) if (a->getCurve().getNumPoints() > 0) return true;
    return false;
}

te::AutomatableParameter* Session::laneParam (te::AudioTrack& t)
{
    const auto plug = t.state.getProperty ("d4wnAutoPlug").toString(), pid = t.state.getProperty ("d4wnAutoParam").toString();
    if (pid.isNotEmpty())
        for (auto* p : t.pluginList.getPlugins())
            if (p->itemID.toString() == plug)
                for (auto* a : p->getAutomatableParameters()) if (a->paramID == pid) return a;
    return nullptr;
}

int Session::overriddenCount() const
{
    if (edit == nullptr) return 0;
    int n = 0;
    for (auto* ap : edit->getAllAutomatableParams (true))
        if (ap->hasAutomationPoints() && ap->getCurve().bypass.get()) ++n;
    return n;
}

void Session::reenableAutomation()
{
    if (edit == nullptr) return;
    for (auto* ap : edit->getAllAutomatableParams (true))
        if (ap->getCurve().bypass.get()) ap->getCurve().bypass = false;
    say ("Automation back on for every knob");
}

void Session::syncAutomationMode()
{
    if (edit == nullptr) return;
    const auto want = edit->getAutomationRecordManager().isWritingAutomation() ? te::AutomationMode::latch : te::AutomationMode::read;
    for (auto* t : te::getAllTracks (*edit))
        if (t->automationMode.get() != want) t->automationMode = want;
}

int Session::countInBeatsLeft() const
{
    if (! countingIn()) return 0;
    const double unit = 4.0 / bars::at (*edit, countInTo - 0.01).sig.den;      /* what the click counts: eighths in 7/8 */
    return jlimit (0, jmax (1, roundToInt (countInLength (false) / unit)), (int) std::ceil ((countInTo - edit->tempoSequence.toBeats (edit->getTransport().getPosition()).inBeats()) / unit));
}

/* PRE in beats: one or two bars as long as the bars before the place are */
double Session::countInLength (bool fromPlayhead) const
{
    auto& tr = edit->getTransport();
    const double to = ! fromPlayhead ? countInTo : edit->tempoSequence.toBeats (tr.looping.get() ? tr.getLoopRange().getStart() : tr.getPosition()).inBeats();
    const auto mode = edit->getCountInMode();
    const auto b = bars::at (*edit, to - 0.01);
    if (mode == te::Edit::CountIn::oneBar) return b.len();
    if (mode == te::Edit::CountIn::twoBar) return b.len() + bars::number (*edit, b.index - 1).len();
    return edit->getNumCountInBeats();
}

/* ------------------------------------------------------------------------------------ time signatures --- */
/* the loop and what is still empty mean bars, not beats: "bars 1 to 4" stays bars 1 to 4 when the bars get another length.
   Call what comes back after the change. Clips with something in them are never touched */
std::function<void()> Session::barsHeld()
{
    auto line = [this] (double b) { const auto x = bars::at (*edit, b + 1.0e-4); return std::abs (x.start - b) < 1.0e-3 ? x.index : -1; };
    auto beat = [this] (te::TimePosition t) { return edit->tempoSequence.toBeats (t).inBeats(); };
    auto& tr = edit->getTransport();
    const int l0 = line (beat (tr.getLoopRange().getStart())), l1 = line (beat (tr.getLoopRange().getEnd()));
    struct Empty { te::EditItemID id; int from, to, round = 0; };      /* round: a pattern that repeats, how many bars of it */
    std::vector<Empty> empty;
    for (auto* t : tracks())
        for (auto* c : t->getClips())
        {
            bool notes = true;
            if (auto* sc = dynamic_cast<te::StepClip*> (c)) { notes = false; for (auto p : sc->getPatterns()) for (int ch = 0; ch < sc->getChannels().size(); ++ch) notes = notes || ! p.getChannel (ch).isZero(); }
            else if (auto* mc = dynamic_cast<te::MidiClip*> (c)) notes = mc->getSequence().getNumNotes() > 0 || mc->getSequence().getNumControllerEvents() > 0;
            if (notes) continue;
            Empty e { c->itemID, line (beat (c->getPosition().getStart())), line (beat (c->getPosition().getEnd())) };
            if (auto* sc = dynamic_cast<te::StepClip*> (c); sc != nullptr && repeats (*sc)) if (const int bar = sigAt (sc).steps(), n = sc->getPattern (0).getNumNotes(); n % bar == 0) e.round = n / bar;
            if (e.from >= 0 && e.to > e.from) empty.push_back (e);
        }
    return [this, l0, l1, empty] {
        auto timeOf = [this] (int bar) { return edit->tempoSequence.toTime (te::BeatPosition::fromBeats (bars::number (*edit, bar).start)); };
        if (l0 >= 0 && l1 > l0) edit->getTransport().setLoopRange ({ timeOf (l0), timeOf (l1) });
        for (auto& e : empty)
            if (auto* c = te::findClipForID (*edit, e.id))
            {
                c->setPosition ({ { timeOf (e.from), timeOf (e.to) }, c->getPosition().getOffset() });
                if (auto* sc = dynamic_cast<te::StepClip*> (c); sc != nullptr && e.round > 0) sc->getPattern (0).setNumNotes (jmin (128 / sigAt (sc).steps(), e.round) * sigAt (sc).steps());
            } };
}

void Session::setTimeSig (double beat, bars::Sig sig, bool thisBarOnly)
{
    if (edit == nullptr || ! sig.ok()) return;
    auto* um = &edit->getUndoManager();
    newUndoStep (*edit, ("Time signature " + sig.text()).toRawUTF8());
    const bool song = beat < bars::at (*edit, 0).end() - 1.0e-6 && ! thisBarOnly && edit->tempoSequence.getNumTimeSigs() == 1;
    const int bar = bars::at (*edit, jmax (0.0, beat)).index + 1;
    const double was = bars::at (*edit, 0).len();
    const auto stay = barsHeld();
    bars::set (*edit, beat, sig, thisBarOnly, um);
    stay();
    if (song) if (auto* pf = perform()) pf->scaleGrids (was, sig.beats(), um);
    fitPatterns();
    say (song ? "The song is in " + sig.text() + " now" : thisBarOnly ? "Bar " + String (bar) + " is in " + sig.text() + ", the next one goes on as before" : sig.text() + " from bar " + String (bar) + " on");
    changed();
}

void Session::oneTimeSig (bars::Sig sig)
{
    if (edit == nullptr || ! sig.ok()) return;
    newUndoStep (*edit, ("Time signature " + sig.text()).toRawUTF8());
    const double was = bars::at (*edit, 0).len();
    const auto stay = barsHeld();
    bars::write (*edit, { { 0.0, sig } }, &edit->getUndoManager());
    stay();
    if (auto* pf = perform()) pf->scaleGrids (was, sig.beats(), &edit->getUndoManager());
    fitPatterns();
    say ("The whole song is in " + sig.text() + " now");
    changed();
}

void Session::insertBars (double beat, double beats, double copyOf)
{
    auto& ts = edit->tempoSequence;
    const auto sigs = bars::inserted (*edit, beat, beats, copyOf);
    te::insertSpaceIntoEdit (*edit, ts.toTime (te::BeatRange (te::BeatPosition::fromBeats (beat), te::BeatDuration::fromBeats (beats))));
    bars::write (*edit, sigs, &edit->getUndoManager());
    changed();
}

void Session::deleteBars (double beat, double beats)
{
    auto& ts = edit->tempoSequence;
    const auto sigs = bars::deleted (*edit, beat, beats);
    te::deleteRegionOfTracks (*edit, ts.toTime (te::BeatRange (te::BeatPosition::fromBeats (beat), te::BeatDuration::fromBeats (beats))), false, te::CloseGap::yes, nullptr);
    bars::write (*edit, sigs, &edit->getUndoManager());
    changed();
}

/* the loop in the hand, on the grid (with "bar" on the bars, whatever their length) */
std::pair<double, double> Session::dragLoop (int grab, double a, double b, double by) const
{
    const double g = jlimit (0.25, 4.0, gridBeats());
    auto line = [&] (double x) { return snapOn() ? bars::snap (*edit, jmax (0.0, x), g) : jmax (0.0, std::round (x * 16.0) / 16.0); };
    if (grab == 1) return { jmin (bars::snap (*edit, b - 0.02, snapOn() ? g : 0.0625, true), line (a + by)), b };
    if (grab == 2) return { a, jmax (bars::snapUp (*edit, a + 0.02, snapOn() ? g : 0.0625), line (b + by)) };
    const double at = line (a + by);
    return { at, at + b - a };
}

/* how long a pattern can be: 1, 2, 4 and 8 bars where it stands (16, 32, 64, 128 steps in 4/4) */
std::vector<int> Session::patternLengths (const te::Clip* c) const
{
    const int bar = sigAt (c).steps();
    std::vector<int> out;
    for (int n : { 1, 2, 4, 8 }) if (n * bar <= 128) out.push_back (n * bar);
    return out;
}

void Session::countInTick()
{
    auto& tr = edit->getTransport();
    if (! countingIn()) { countTimer->stopTimer(); return; }
    if (! tr.isPlaying())   /* stopped during the count-in */
    {
        countInTo = -1; countTimer->stopTimer();
        edit->clickTrackEnabled = countInClick; edit->clickTrackRecordingOnly = countInRecOnly; tr.looping = countInLoop;
        return;
    }
    const double now = edit->tempoSequence.toBeats (tr.getPosition()).inBeats();
    /* the recording runs from the first count on, not from the 1: its start can take a moment (many plugins, a busy screen), and what is played before it runs is
       lost, the first hit of the song. snapTake() cuts off what is too much. Audio only a 16th before: the engine cuts its takes in a loop from where it began */
    bool audio = false;
    for (auto* t : tracks()) audio = audio || (! isInstrumentTrack (*t) && ! isRack (*t) && isArmed (*t));
    if (! tr.isRecording() && (! audio || now >= countInTo - 0.25))
    {
        /* the playhead is still before the loop: it rolls in. Just switched on, LOOP threw it onto the loop's start at once, a 16th of the song was missing and
           a recorded sound lay that much too early in every round */
        if (auto* c = edit->getCurrentPlaybackContext(); c != nullptr && countInLoop)
            if (auto* head = c->getNodePlayHead())
            {
                const auto lr = tr.getLoopRange(); const Range<int64_t> round (te::toSamples (lr.getStart(), c->getSampleRate()), te::toSamples (lr.getEnd(), c->getSampleRate())); const auto here = head->getPosition();
                if (here < round.getStart()) { head->setLoopRange (true, round, false); head->setRollInToLoop (here); }
            }
        tr.looping = countInLoop;      /* (first the loop, then the take: switched while it records, the engine loses the notes) */
        tr.record (false);
    }
    if (now >= countInTo - 0.25)      /* (after the last click of the count) */
    {
        countInTo = -1;
        edit->clickTrackEnabled = countInClick;
        edit->clickTrackRecordingOnly = countInRecOnly;
        changed();
    }
}

/* the take started before the 1 (countInTick): notes up to a 16th early, or held into it, move onto the 1, others go, the clip starts on the 1. Audio keeps a
   16th before it, for a breath or a pick */
void Session::snapTake (double beat)
{
    auto& ts = edit->tempoSequence;
    auto* um = &edit->getUndoManager();
    const double lead = (edit->getNumCountInBeats() > 0 ? jmax (8.0, 2.0 * bars::at (*edit, beat - 0.01).len()) : 0.25) + 0.5;
    for (auto* t : tracks())
        for (auto* cl : [&] { Array<te::Clip*> all; all.addArray (t->getClips()); return all; }())
        {
            if (recBefore.contains (cl->itemID.toString())) continue;      /* (an older one, that only begins there) */
            const double cs = cl->getStartBeat().inBeats();
            if (cs < beat - lead || cs >= beat - 0.001) continue;
            if (cs + cl->getLengthInBeats().inBeats() <= beat + 0.001) { if (dynamic_cast<te::StepClip*> (cl) == nullptr) cl->removeFromParent(); continue; }      /* stopped before the 1 */
            if (dynamic_cast<te::WaveAudioClip*> (cl) != nullptr && cs < beat - 0.26) cl->setStart (ts.toTime (te::BeatPosition::fromBeats (beat - 0.25)), true, false);
            if (auto* mc = dynamic_cast<te::MidiClip*> (cl))
            {
                const double off = beat - cs + mc->getOffsetInBeats().inBeats();   /* the 1, in the clip's own beats */
                Array<te::MidiNote*> notes; notes.addArray (mc->getSequence().getNotes());
                for (auto* n : notes)
                    if (n->getStartBeat().inBeats() < off)
                    {
                        const double end = n->getStartBeat().inBeats() + n->getLengthBeats().inBeats();
                        if (n->getStartBeat().inBeats() < off - 0.25 && end < off + 0.05) { mc->getSequence().removeNote (*n, um); continue; }
                        n->setStartAndLength (te::BeatPosition::fromBeats (off), te::BeatDuration::fromBeats (jmax (0.05, end - off)), um);
                    }
                mc->setStart (ts.toTime (te::BeatPosition::fromBeats (beat)), true, false);
            }
        }
    changed();
}

float Session::drumsPerBar()
{
    float total = 0;
    for (auto* t : tracks())
    {
        bool drums = isRack (*t);
        if (! drums)
            for (auto* p : t->pluginList) if (isLinkMachine (p->getName())) { drums = true; break; }
        if (! drums) continue;
        float best = 0;   /* the busiest pattern or clip of this track */
        for (auto* c : t->getClips())
        {
            if (auto* sc = dynamic_cast<te::StepClip*> (c))
                for (auto pat : sc->getPatterns())
                {
                    const int steps = jmax (1, pat.getNumNotes());
                    int hits = 0;
                    for (int ch = 0; ch < sc->getChannels().size(); ++ch)
                    {
                        auto bits = pat.getChannel (ch);
                        for (int i = 0; i < steps; ++i) hits += bits[i] ? 1 : 0;
                    }
                    best = jmax (best, (float) hits / jmax (1.0f, (float) steps / 16.0f));
                }
            if (auto* mc = dynamic_cast<te::MidiClip*> (c))
            {
                const double bars = jmax (1.0, mc->getLengthInBeats().inBeats() / 4.0);
                best = jmax (best, (float) (mc->getSequence().getNumNotes() / bars));
            }
        }
        total += best;
    }
    return total;
}

bool Session::isLinkMachine (const String& n)
{
    if (auto* c = card::of (n)) return c->beat;
    for (auto* m : { "HERZRASEN", "DAUERWELLE", "DAMPF", "COLLAPSE", "DRUMFRUIT", "HD-0815", "HEXENKESSEL", "FRANZB", "PILSNER", "T000R", "DICHT", "ENDEGEL" })
        if (n.toUpperCase().contains (m)) return true;
    return false;
}

ValueTree Session::linkState()
{
    std::unique_ptr<XmlElement> outer;
    auto* inst = instanceOf (beatInstrument());
    auto xml = inst != nullptr ? pluginXml (*inst, outer) : nullptr;
    return xml != nullptr ? ValueTree::fromXml (*xml) : ValueTree();
}

void Session::setLinkState (const std::function<void (ValueTree&)>& change)
{
    std::unique_ptr<XmlElement> outer;
    auto* inst = instanceOf (beatInstrument());
    auto xml = inst != nullptr ? pluginXml (*inst, outer) : nullptr;
    if (xml == nullptr) return;
    auto t = ValueTree::fromXml (*xml);
    change (t);
    if (auto x = t.createXml()) setPluginXml (*inst, *x, outer.get());
}

/* every 1.5 s while a machine is linked: if its pattern changed in its own window, the rack takes it over */
void Session::pollLink()
{
    if (auto* other = rackInFront()) { selectTrack (other); return; }   /* steps clicked on another machine's window: BEAT follows it */
    if (link.empty() || (! rackPlays() && ! linkDetails)) return;
    auto* inst = instanceOf (beatInstrument());
    if (inst == nullptr) return;
    std::unique_ptr<XmlElement> outer;
    auto xml = pluginXml (*inst, outer);
    if (xml == nullptr) return;
    const auto tree = ValueTree::fromXml (*xml);
    if (swtd::link::hasDetails (tree))
    {
        /* its switch DAWLESS | DAW says who plays */
        const auto mode = tree[Identifier (swtd::link::dawProperty (tree))].toString();
        const auto name = beatInstrument()->getName();
        if (rackPlays() && linkPlaysItself (mode))
        {
            beatTrack()->state.setProperty ("d4wnLinkDawOrig", linkOwnMode (tree), nullptr);
            setRackPlays (false);
            say (name + " plays its own patterns now (DAWLESS). DAW on its panel: BEAT plays them again");
        }
        else if (! rackPlays() && ! linkPlaysItself (mode)) { setRackPlays (true); say ("BEAT plays " + name + "'s patterns"); }
        else if (rackPlays()) syncLinkPatterns (tree);
        return;
    }
    if (! rackPlays()) return;
    /* the machine's pattern has locks, conditions ... the rack can't play: the machine plays it itself (once per
       new lock - a user who switches back to the rack keeps it) */
    const int extras = swtd::link::hasExtras (tree) ? 1 : 0;
    const bool handOver = extras == 1 && linkExtras != 1 && linkExtras != -2;
    linkExtras = (linkExtras == -2 && extras == 1) ? -2 : extras;
    if (handOver)
    {
        const auto name = beatInstrument()->getName();
        setRackPlays (false);
        linkExtras = 1;
        say (name + " plays its own pattern now: it has locks or conditions only it can play (BEAT: PLAYS)");
        return;
    }
    auto v = swtd::link::read (tree);
    if (v.empty()) return;
    /* what the rack plays for a voice: velocity per step (0 none), the rack's pattern length */
    auto* c = stepClip();
    auto rackSteps = [c] (int note) {
        std::vector<int> out;
        if (c == nullptr) return out;
        for (int ch = 0; ch < c->getChannels().size(); ++ch)
            if (c->getChannels()[ch]->noteNumber.get() == note)
            {
                auto pat = c->getPattern (0);
                const auto on = pat.getChannel (ch);
                const auto vel = pat.getVelocities (ch);
                for (int st = 0; st < pat.getNumNotes(); ++st) out.push_back (on[st] ? jlimit (1, 127, vel[st]) : 0);
                break;
            }
        return out;
    };
    /* what the rack plays, as one number: the rack is only sent to the machine when it changed itself (an edit in
       D4WN) - not merely because the machine shows another pattern, else every pattern of the machine became a copy */
    auto rackHash = [&] { uint64 r = 1469598103934665603ull; for (auto& x : v) for (int st : rackSteps (x.note)) r = (r ^ (uint64) (st + 1)) * 1099511628211ull; return r; };
    const auto h = linkStepsHash (v);
    if (h != linkHash)
    {
        /* the machine changed (steps clicked on its panel, or another pattern picked): the rack takes it over -
           unless it is only our own steps coming back, or an empty pattern */
        linkHash = h;
        linkRackHash = rackHash();
        bool any = false, same = true;
        for (auto& x : v)
        {
            for (int st : x.steps) any = any || st > 0;
            if (rackSteps (x.note) != x.steps) same = false;
        }
        if (! any || same) return;
        link = std::move (v);
        importLinkPattern();
        say ("BEAT took over the pattern from " + beatInstrument()->getName());
        changed();
        return;
    }
    /* the machine did not change, the rack did (steps clicked in D4WN): the machine gets what the rack plays, so its
       panel, its SEQ view and its running light show the same (SWTD Link host steps) */
    auto* t = beatTrack();
    if (t == nullptr || c == nullptr) return;
    const auto rh = rackHash();
    if (rh == linkRackHash) return;
    linkRackHash = rh;
    static const te::MPESourceID src = te::createUniqueMPESourceID();
    for (auto& x : v)
    {
        const auto rs = rackSteps (x.note);
        if (! rs.empty() && rs != x.steps) t->injectLiveMidiMessage (swtd::link::hostSteps (x.note, rs), src);
    }
}

bool Session::rackPlays() const
{
    auto* bt = beatTrack();
    return bt != nullptr && (bool) bt->state.getProperty ("d4wnRackPlays", true);   /* D4WN's BEAT is the main sequencer */
}

void Session::setRackPlays (bool rack)
{
    if (auto* bt = beatTrack()) bt->state.setProperty ("d4wnRackPlays", rack, nullptr);
    linkExtras = rack ? -2 : 0;
    if (beatInstrument() == nullptr || dynamic_cast<te::ExternalPlugin*> (beatInstrument()) == nullptr)
        for (auto* c : stepClips()) c->setMuted (false);
    connectLink (rack);
    placeChordMode();
    if (link.empty() && rack)
        say ((beatInstrument() != nullptr ? beatInstrument()->getName() : String ("This machine"))
             + " does not share its pattern with D4WN yet - the rack plays its own steps");
    changed();
}

/* --------------------------------------------------------------- a machine with a song: BEAT leads --- */
Array<te::StepClip*> Session::stepClips() const
{
    Array<te::StepClip*> out;
    if (auto* t = beatTrack()) for (auto* c : t->getClips()) if (auto* sc = dynamic_cast<te::StepClip*> (c)) out.add (sc);
    return out;
}

/* ------------------------------------------------------------------------------------ REPEAT --- */
int Session::stepsOfClip (te::StepClip& c)
{
    const double nl = c.getPattern (0).getNoteLength().inBeats();
    if (nl < 0.001) return 16;
    return jlimit (16, 16384, (int) std::ceil ((c.getOffsetInBeats().inBeats() + c.getLengthInBeats().inBeats()) / nl / 16.0 - 1.0e-4) * 16);
}

/* a clip made longer: its pattern grows along (it never shrinks: made shorter and longer again, the steps are still there).
   No undo step of its own - it only makes room */
void Session::fitPatterns()
{
    if (edit == nullptr) return;
    for (auto* t : tracks())
        for (auto* c : t->getClips())
            if (auto* sc = dynamic_cast<te::StepClip*> (c); sc != nullptr && ! repeats (*sc))
                if (const int n = stepsOfClip (*sc); sc->getPattern (0).getNumNotes() < n) sc->getPattern (0).state.setProperty (te::IDs::numNotes, n, nullptr);
}

bool Session::canRepeat (te::AudioTrack& t) const
{
    if (&t == beatTrack() && ! link.empty()) return false;
    for (auto* c : t.getClips()) if (dynamic_cast<te::StepClip*> (c) != nullptr) return true;
    return false;
}

bool Session::repeats (te::AudioTrack& t) const
{
    for (auto* c : t.getClips()) if (auto* sc = dynamic_cast<te::StepClip*> (c)) return repeats (*sc);
    return false;
}

/* what a lane keeps for each of its steps, beside the steps */
static void repeatExtras (ValueTree lane, int from, int to, UndoManager* um)
{
    for (auto* id : { "d4wnPitch", "d4wnPan" })
        if (lane.hasProperty (id))
        {
            auto a = extras (lane, id);
            while (a.size() < from) a.add (0.5f);
            StringArray out;
            for (int i = 0; i < jmin (to, 128); ++i) out.add (String (a[i % from], 3));
            lane.setProperty (id, out.joinIntoString (","), um);
        }
    if (lane.hasProperty (knobLocksID))
    {
        String text;
        for (auto& [at, v] : knobLocks (lane))
            for (int st = at.first; at.first < from && st < jmin (to, 128); st += from) text << st << ":" << kit::knobId (at.second) << "=" << String (v, 4) << ";";
        lane.setProperty (knobLocksID, text, um);
    }
}

void Session::setRepeat (te::AudioTrack& t, bool on)
{
    auto* um = &edit->getUndoManager();
    newUndoStep (*edit, on ? "REPEAT on" : "REPEAT off");
    int len = 0;
    for (auto* c : t.getClips())
    {
        auto* sc = dynamic_cast<te::StepClip*> (c);
        if (sc == nullptr || repeats (*sc) == on) continue;
        auto p = sc->getPattern (0);
        const int n = jmax (1, p.getNumNotes()), all = stepsOfClip (*sc), chans = sc->getChannels().size();
        if (! on)
        {
            /* every round written out: it sounds as before, but each bar is its own now */
            if (all > n)
            {
                p.setNumNotes (all);
                for (int ch = 0; ch < chans; ++ch)
                {
                    auto bits = p.getChannel (ch);
                    auto vel = p.getVelocities (ch);
                    auto gate = p.getGates (ch);
                    auto prob = p.getProbabilities (ch);
                    for (int i = n; i < all; ++i)
                    {
                        bits.setBit (i, bits[i % n]);
                        if (vel.size() > i % n)  { while (vel.size() <= i) vel.add (te::StepClip::defaultNoteValue); vel.set (i, vel[i % n]); }
                        if (gate.size() > i % n) { while (gate.size() <= i) gate.add (1.0); gate.set (i, gate[i % n]); }
                        if (prob.size() > i % n) { while (prob.size() <= i) prob.add (1.0f); prob.set (i, prob[i % n]); }
                    }
                    p.setChannel (ch, bits);
                    if (! vel.isEmpty()) p.setVelocities (ch, vel);
                    if (! gate.isEmpty()) p.setGates (ch, gate);
                    if (! prob.isEmpty()) p.setProbabilities (ch, prob);
                    if (auto* lane = sc->getChannels()[ch]) repeatExtras (lane->state, n, all, um);
                }
            }
            sc->state.setProperty ("d4wnOnce", true, um);
        }
        else
        {
            /* the shortest round that says the same; else as far as there are steps */
            const int used = jmin (n, all);
            auto same = [&] (int round) {
                for (int ch = 0; ch < chans; ++ch)
                    for (int i = round; i < used; ++i)
                        if (p.getNote (ch, i) != p.getNote (ch, i % round) || (p.getNote (ch, i) && p.getVelocity (ch, i) != p.getVelocity (ch, i % round))) return false;
                return true; };
            int last = 0;
            for (int ch = 0; ch < chans; ++ch) last = jmax (last, jmin (used - 1, p.getChannel (ch).getHighestBit()) + 1);
            int round = bars::at (*edit, sc->getStartBeat().inBeats()).sig.steps();      /* a bar where it stands */
            while (round < used && ! (round >= last || same (round))) round *= 2;
            p.setNumNotes (jmin (round, used));
            sc->state.removeProperty ("d4wnOnce", um);
        }
        if (len == 0) len = p.getNumNotes() * 16 / bars::at (*edit, sc->getStartBeat().inBeats()).sig.steps();
    }
    if (len > 0) say (on ? "REPEAT on: " + String (jmax (1, len / 16)) + (len < 32 ? " bar runs" : " bars run") + " round and round, the copies are darker"
                         : String ("REPEAT off: every bar has its own steps"));
    pushStepExtras();
    changed();
}

void Session::setPatternLength (te::StepClip& c, int steps)
{
    if (! repeats (c) && steps < stepsOfClip (c)) { c.state.removeProperty ("d4wnOnce", &edit->getUndoManager()); say ("REPEAT is on now: " + String (steps) + " steps run round and round"); }
    c.getPattern (0).setNumNotes (steps);
    changed();
}

String Session::repeatTest()
{
    auto* t = beatTrack();
    auto* c = stepClip();
    if (t == nullptr || c == nullptr) return "no pattern";
    auto count = [&] { int n = 0; auto seq = c->generateMidiSequence (te::MidiList::TimeBase::beats); for (auto* e : seq) n += e->message.isNoteOn() ? 1 : 0; return n; };
    auto& ts = edit->tempoSequence;
    auto end = [&] (double b) { c->setEnd (ts.toTime (te::BeatPosition::fromBeats (b)), true); fitPatterns(); };
    c->setStart ({}, false, true); c->setOffset ({}); c->state.setProperty ("d4wnOnce", true, nullptr); end (16);
    auto p = c->getPattern (0);
    p.clear();
    if (p.getNumNotes() < 64) return "the pattern is not as long as its clip: " + String (p.getNumNotes());
    p.setNumNotes (64);
    p.setNote (0, 0, true); p.setVelocity (0, 0, 90); p.setNote (0, 18, true);
    if (count() != 2) return "two steps play " + String (count()) + " times";
    end (32);
    if (p.getNumNotes() != 128 || count() != 2) return "made longer, it plays " + String (count());
    end (16);
    p.setNumNotes (64); p.setNote (0, 18, false);
    setRepeat (*t, true);
    if (p.getNumNotes() != 16 || count() != 4) return "REPEAT on: " + String (p.getNumNotes()) + " steps, " + String (count()) + " hits";
    setRepeat (*t, false);
    if (p.getNumNotes() != 64 || count() != 4 || p.getVelocity (0, 48) != 90) return "REPEAT off: " + String (p.getNumNotes()) + " steps, " + String (count()) + " hits";
    p.setNote (0, 16, false);
    if (count() != 3) return "one bar changed: " + String (count());
    setRepeat (*t, true);
    if (p.getNumNotes() != 64 || count() != 3) return "different bars must all stay: " + String (p.getNumNotes());
    setRepeat (*t, false);
    /* cut in bar 3: the right half goes on where the left one stopped */
    splitClipsAt (8, c);
    te::StepClip* right = nullptr;
    for (auto* x : stepClips()) if (x != c && std::abs (x->getStartBeat().inBeats() - 8.0) < 0.01) right = x;
    if (right == nullptr) return "not cut";
    if (count() != 1) return "the left half plays " + String (count());
    c = right;
    if (count() != 2) return "the right half plays " + String (count());
    edit->getUndoManager().undo();
    return {};
}

te::StepClip* Session::addPattern (te::AudioTrack& t, double start, double beats)
{
    te::StepClip* like = nullptr;
    double end = start + beats;
    for (auto* c : t.getClips())
        if (auto* sc = dynamic_cast<te::StepClip*> (c))
        {
            const double a = sc->getStartBeat().inBeats(), b = a + sc->getLengthInBeats().inBeats();
            if (like == nullptr || a <= start) like = sc;
            if (a <= start + 0.01 && b > start + 0.01) return nullptr;   /* there is one */
            if (a > start) end = jmin (end, a);
        }
    if (like == nullptr || end - start < 0.25) return nullptr;
    newUndoStep (*edit, "New pattern");
    auto copy = te::duplicateClip (*like);
    auto* n = dynamic_cast<te::StepClip*> (copy.get());
    if (n == nullptr) return nullptr;
    n->getPattern (0).clear();
    for (auto* id : { "d4wnPat", "d4wnOff" }) n->state.removeProperty (Identifier (id), nullptr);
    n->state.removeChild (n->state.getChildWithName (locksID), nullptr);
    n->setName ("Pattern " + String (stepClips().size()));
    n->setStart (edit->tempoSequence.toTime (te::BeatPosition::fromBeats (start)), false, true);
    n->setEnd (edit->tempoSequence.toTime (te::BeatPosition::fromBeats (end)), true);
    n->setOffset ({});
    if (! repeats (*n)) n->getPattern (0).setNumNotes (stepsOfClip (*n));
    selectOnly (n);
    changed();
    return n;
}

String Session::arrangementMark() const
{
    String m;
    for (auto* c : stepClips())
        m << "|" << roundToInt (c->getStartBeat().inBeats() * 4) << "," << roundToInt (c->getLengthInBeats().inBeats() * 4) << "," << c->state["d4wnPat"].toString() << "," << c->state["d4wnOff"].toString();
    return m;
}

static int noteOfLane (te::StepClip::Channel& ch) { return ch.state.hasProperty ("d4wnMuteNote") ? (int) ch.state["d4wnMuteNote"] : ch.noteNumber.get(); }

static swtd::link::Row rowOfClip (te::StepClip& c, int ch, int note)
{
    swtd::link::Row r; r.note = note;
    auto p = c.getPattern (0);
    const auto on = p.getChannel (ch);
    const auto vel = p.getVelocities (ch);
    const auto pr = p.getProbabilities (ch);
    for (int i = 0; i < p.getNumNotes(); ++i)
    {
        r.steps.push_back (on[i] ? jlimit (1, 127, i < vel.size() ? vel[i] : 100) : 0);
        r.chance.push_back (on[i] ? jlimit (0, 100, roundToInt ((i < pr.size() ? pr[i] : 1.0f) * 100.0f)) : 100);
    }
    return r;
}

static void rowToClip (te::StepClip& c, int ch, const swtd::link::Row& r)
{
    auto p = c.getPattern (0);
    const int n = (int) r.steps.size();
    if (n >= 2 && p.getNumNotes() != n) p.setNumNotes (n);
    BigInteger on; Array<int> vel; Array<float> pr;
    for (int i = 0; i < n; ++i) { const int v = r.steps[(size_t) i]; on.setBit (i, v > 0); vel.add (v > 0 ? v : 100); pr.add ((float) r.chance[(size_t) i] / 100.0f); }
    p.setChannel (ch, on); p.setVelocities (ch, vel); p.setProbabilities (ch, pr);
}

static const swtd::link::Pattern* patternOf (const std::vector<swtd::link::Pattern>& v, int n) { for (auto& p : v) if (p.n == n) return &p; return nullptr; }
static swtd::link::Row rowOfPattern (const swtd::link::Pattern* p, int note)
{
    if (p != nullptr) for (auto& r : p->rows) if (r.note == note) return r;
    swtd::link::Row r; r.note = note; r.steps.assign (p != nullptr ? (size_t) p->length : 16u, 0); r.chance.assign (r.steps.size(), 100);
    return r;
}

/* the lanes are the machine's voices; the clip's notes go out on the channel that names its pattern */
void Session::setUpLinkClip (te::StepClip& c, int pattern, const std::vector<int>& off)
{
    const int n = jmin (16, (int) link.size());
    while (c.getChannels().size() < n) c.insertNewChannel (c.getChannels().size());
    while (c.getChannels().size() > n) c.removeChannel (c.getChannels().size() - 1);
    for (int i = 0; i < n; ++i)
        if (auto* ch = c.getChannels()[i])
        {
            if (ch->state.hasProperty ("d4wnMuteNote")) ch->state.setProperty ("d4wnMuteNote", link[(size_t) i].note, nullptr); else ch->noteNumber = link[(size_t) i].note;
            ch->name = link[(size_t) i].name;
            ch->channel = te::MidiChannel (jlimit (0, 15, pattern) + 1);
        }
    if (pattern >= 0) c.state.setProperty ("d4wnPat", pattern, nullptr); else c.state.removeProperty ("d4wnPat", nullptr);
    if (! off.empty()) c.state.setProperty ("d4wnOff", swtd::link::join (off), nullptr); else c.state.removeProperty ("d4wnOff", nullptr);
}

void Session::layOutLinkSong()
{
    auto* t = beatTrack();
    if (t == nullptr || link.empty() || linkPats.empty()) return;
    newUndoStep (*edit, "Lay out the machine's song");
    std::vector<swtd::link::Part> parts = linkParts;
    if (parts.empty()) parts.push_back ({ "Pattern 1", linkPats.front().n, 4, {} });
    Array<bool> muted;
    for (int i = 0; i < (int) link.size(); ++i) muted.add (laneMuted (i));
    selClip = {}; clipSel.clear();
    for (auto* c : stepClips()) c->removeFromParent();
    Array<te::Clip*> ours;
    for (auto* c : sections()) if ((bool) c->state["d4wnLink"]) ours.add (c);
    for (auto* c : ours) c->removeFromParent();
    const bool mark = sections().isEmpty() && ! linkParts.empty();
    double at = 0, secFrom = 0;
    for (size_t i = 0; i < parts.size(); ++i)
    {
        auto& p = parts[i];
        const double len = p.bars * 4.0;
        const te::TimeRange range (edit->tempoSequence.toTime (te::BeatPosition::fromBeats (at)), edit->tempoSequence.toTime (te::BeatPosition::fromBeats (at + len)));
        if (auto* c = dynamic_cast<te::StepClip*> (t->insertNewClip (te::TrackItem::Type::step, p.name, range, nullptr)))
        {
            c->repeatSequence = true;
            setUpLinkClip (*c, p.pattern, p.off);
            auto* pat = patternOf (linkPats, p.pattern);
            for (int ch = 0; ch < c->getChannels().size(); ++ch)
            {
                const int note = link[(size_t) ch].note;
                auto row = rowOfPattern (pat, note);
                if (std::find (p.off.begin(), p.off.end(), note) != p.off.end()) std::fill (row.steps.begin(), row.steps.end(), 0);
                rowToClip (*c, ch, row);
            }
        }
        at += len;
        if (mark && (i + 1 == parts.size() || parts[i + 1].name != p.name))   /* a part whose tracks come and go is one section */
        {
            if (auto* sec = addSection (secFrom, at - secFrom)) { sec->setName (p.name); sec->state.setProperty ("d4wnLink", true, nullptr); }
            secFrom = at;
        }
    }
    for (int i = 0; i < muted.size(); ++i) if (muted[i]) setLaneMuted (i, true);
    t->state.setProperty ("d4wnLaid", beatInstrument()->getName() + arrangementMark(), nullptr);
    say (beatInstrument()->getName() + (linkParts.empty() ? String ("'s pattern is in BEAT") : "'s song is in BEAT: " + String (roundToInt (bars::count (*edit, 0, at))) + " bars. Change it there or on its panel, both show the same"));
    changed();
}

int Session::freeLinkPattern (int start) const
{
    for (int k = 0; k < 16; ++k)
    {
        const int n = (start + k) % 16;
        auto* p = patternOf (linkPats, n);
        bool used = (p != nullptr && ! p->empty()) || std::find (linkTaken.begin(), linkTaken.end(), n) != linkTaken.end();   /* (it holds what no grid can show) */
        for (auto& q : linkParts) used = used || q.pattern == n;
        for (auto* c : stepClips()) used = used || clipPattern (*c) == n;
        if (! used) return n;
    }
    return -1;
}

static const te::MPESourceID& linkSource() { static const te::MPESourceID src = te::createUniqueMPESourceID(); return src; }

void Session::ownPattern (te::StepClip& c)
{
    auto* t = beatTrack();
    const int from = clipPattern (c), to = freeLinkPattern (jmax (0, from));
    if (t == nullptr || from < 0) return;
    if (to < 0) { say ("All 16 patterns are in use"); return; }
    newUndoStep (*edit, "Its own pattern");
    t->injectLiveMidiMessage (swtd::link::hostCopy (from, to), linkSource());   /* with its automation and ratchets */
    setUpLinkClip (c, to, swtd::link::split (c.state["d4wnOff"].toString()));
    say (c.getName() + " has a pattern of its own now: " + String (to + 1));
    changed();
}

void Session::syncLinkPatterns (const ValueTree& machine)
{
    auto* t = beatTrack();
    auto now = swtd::link::readPatterns (machine);
    auto parts = swtd::link::readParts (machine);
    if (t == nullptr) return;
    linkTaken = swtd::link::readTaken (machine);
    if (! (parts == linkParts))
    {
        const bool untouched = t->state["d4wnLaid"].toString() == beatInstrument()->getName() + arrangementMark();
        linkParts = parts;
        if (untouched) { linkPats = now; layOutLinkSong(); return; }
        say (beatInstrument()->getName() + "'s song changed - BEAT keeps yours. Right-click the track's name in BEAT to lay it out again");
    }
    const auto before = linkPats;
    linkPats = now;
    auto clips = stepClips();
    /* a clip that came from D4WN (drawn, an IDEA, another machine's): it gets a pattern that is free */
    for (auto* c : clips)
        if (clipPattern (*c) < 0 || c->getChannels().size() != jmin (16, (int) link.size()))
            if (const int n = clipPattern (*c) >= 0 ? clipPattern (*c) : freeLinkPattern (0); n >= 0) setUpLinkClip (*c, n, swtd::link::split (c->state["d4wnOff"].toString()));
    bool took = false;
    for (int n = 0; n < 16; ++n)
    {
        Array<te::StepClip*> mine;
        for (auto* c : clips) if (clipPattern (*c) == n && c->getPattern (0).getNumNotes() <= 64) mine.add (c);
        if (mine.isEmpty()) continue;
        auto* is = patternOf (now, n);
        auto* was = patternOf (before, n);
        /* the machine shows this pattern for the first time (it held something no grid could show, or a copy just arrived), or not any
           more (it fits no grid now): your steps in BEAT count. (A pattern cleared on its panel is the chosen one, that one is always shown) */
        bool yours = false;
        if (was == nullptr || is == nullptr) for (auto* c : mine) for (int ch = 0; ch < c->getChannels().size(); ++ch) yours = yours || ! c->getPattern (0).getChannel (ch).isZero();
        for (int ch = 0; ch < (int) link.size() && ch < 16; ++ch)
        {
            const int note = link[(size_t) ch].note;
            const auto m = rowOfPattern (is, note);
            Array<te::StepClip*> cs;   /* where this voice plays the pattern (in a part without it the lane is yours) */
            for (auto* c : mine)
            {
                const auto off = swtd::link::split (c->state["d4wnOff"].toString());
                if (std::find (off.begin(), off.end(), note) == off.end() && c->getChannels()[ch] != nullptr && noteOfLane (*c->getChannels()[ch]) == note) cs.add (c);
            }
            if (! yours && ! (m == rowOfPattern (was, note)))   /* changed on its panel */
            {
                for (auto* c : cs) if (! (rowOfClip (*c, ch, note) == m)) { rowToClip (*c, ch, m); took = true; }
                continue;
            }
            for (auto* c : cs)                       /* changed in BEAT: the machine and the other clips follow */
                if (const auto r = rowOfClip (*c, ch, note); ! (r == m))
                {
                    t->injectLiveMidiMessage (swtd::link::hostRow (n, r), linkSource());
                    for (auto* o : cs) if (o != c && ! (rowOfClip (*o, ch, note) == r)) { rowToClip (*o, ch, r); took = true; }
                    break;
                }
        }
    }
    if (took) changed();
}

/* the rack becomes the machine: one lane per voice, its name and note, its pattern (if it has one) */
void Session::importLinkPattern()
{
    auto* c = stepClip();
    if (c == nullptr || link.empty()) return;
    const int n = jmin (16, (int) link.size());
    while (c->getChannels().size() < n) c->insertNewChannel (c->getChannels().size());
    while (c->getChannels().size() > n) c->removeChannel (c->getChannels().size() - 1);
    bool any = false;
    for (auto& v : link) for (int x : v.steps) any = any || x > 0;
    int len = 16;
    for (auto& v : link) len = jmax (len, v.length);
    len = jmin (64, len);
    auto pat = c->getPattern (0);
    if (any) pat.setNumNotes (len);
    for (int i = 0; i < n; ++i)
    {
        auto& v = link[(size_t) i];
        if (auto* ch = c->getChannels()[i]) { ch->noteNumber = v.note; ch->name = v.name; }
        if (! any) continue;
        Array<int> vel;
        BigInteger on;
        for (int st = 0; st < len; ++st)
        {
            const int x = v.steps.empty() ? 0 : v.steps[(size_t) (st % jmax (1, v.length))];
            vel.add (x > 0 ? x : 127);
            on.setBit (st, x > 0);
        }
        pat.setChannel (i, on);
        pat.setVelocities (i, vel);
    }
}

/* ------------------------------------------------------------------------------------ clip editing --- */
static te::Clip* findClip (te::Edit& e, te::EditItemID id)
{
    for (auto* t : te::getAudioTracks (e))
        for (auto* c : t->getClips()) if (c->itemID == id) return c;
    return nullptr;
}

Array<te::Clip*> Session::selectedClips() const
{
    Array<te::Clip*> out;
    for (auto id : clipSel) if (auto* c = findClip (*edit, id)) out.add (c);
    if (out.isEmpty()) if (auto* c = selectedClip()) out.add (c);
    return out;
}

bool Session::isClipSelected (te::Clip* c) const { return c != nullptr && (clipSel.contains (c->itemID) || (clipSel.isEmpty() && c->itemID == selClip && dynamic_cast<te::MidiClip*> (c) != nullptr)); }
void Session::selectOnly (te::Clip* c) { clipSel.clear(); if (c != nullptr) { clipSel.add (c->itemID); headPicked = {}; } changed(); }
void Session::toggleClipSelected (te::Clip* c)
{
    if (c == nullptr) return;
    if (clipSel.isEmpty()) if (auto* cur = selectedClip()) if (cur != c) clipSel.add (cur->itemID);
    if (clipSel.contains (c->itemID)) clipSel.removeAllInstancesOf (c->itemID); else clipSel.add (c->itemID);
    changed();
}
void Session::setClipSelection (const Array<te::Clip*>& cs) { clipSel.clear(); for (auto* c : cs) clipSel.add (c->itemID); changed(); }

void Session::copyClips()
{
    auto cs = selectedClips();
    if (cs.isEmpty()) return;
    auto ts = tracks();
    int firstTrack = INT_MAX;
    for (auto* c : cs) firstTrack = jmin (firstTrack, ts.indexOf (dynamic_cast<te::AudioTrack*> (c->getTrack())));
    clipboard = std::make_unique<te::Clipboard::Clips>();
    for (auto* c : cs)
    {
        c->flushStateToValueTree();
        clipboard->addClip (ts.indexOf (dynamic_cast<te::AudioTrack*> (c->getTrack())) - firstTrack, c->state);
    }
}

void Session::cutClips() { copyClips(); deleteClips(); }

void Session::pasteClips()
{
    if (clipboard == nullptr) return;
    te::AudioTrack* t = selTrack.isValid() ? nullptr : nullptr;
    for (auto* x : tracks()) if (x->itemID == selTrack) t = x;
    if (t == nullptr) t = tracks().getFirst();
    if (t == nullptr) return;
    te::EditInsertPoint ip (*edit);
    te::Clipboard::ContentType::EditPastingOptions o (*edit, ip);
    o.startTrack = t;
    o.startTime = edit->getTransport().getPosition();
    clipboard->pasteIntoEdit (o);
    changed();
}

void Session::duplicateClips (int times)
{
    auto cs = selectedClips();
    if (cs.isEmpty()) return;
    auto start = cs[0]->getPosition().getStart(), end = cs[0]->getPosition().getEnd();
    for (auto* c : cs) { start = jmin (start, c->getPosition().getStart()); end = jmax (end, c->getPosition().getEnd()); }
    const auto len = end - start;
    Array<te::Clip*> last;
    for (int n = 1; n <= times; ++n)
        for (auto* c : cs)
            if (auto copy = te::duplicateClip (*c))
            {
                copy->setStart (c->getPosition().getStart() + len * (double) n, false, true);
                if (n == times) last.add (copy.get());
            }
    setClipSelection (last);   /* Ctrl+D again goes on */
}

/* a clip that goes while it plays leaves its note hanging (the note-off was in the clip): stop that track's notes */
void Session::silence (te::Track* tr)
{
    auto* t = dynamic_cast<te::AudioTrack*> (tr);
    if (t == nullptr) return;
    static const te::MPESourceID src = te::createUniqueMPESourceID();
    for (int ch = 1; ch <= 16; ++ch)
    {
        t->injectLiveMidiMessage (MidiMessage::allNotesOff (ch), src);
        t->injectLiveMidiMessage (MidiMessage::allSoundOff (ch), src);
    }
    for (int n = 0; n < 128; ++n) t->injectLiveMidiMessage (MidiMessage::noteOff (1, n), src);   /* plugins that ignore all-notes-off */
}

void Session::deleteClips()
{
    auto cs = selectedClips();
    std::set<te::Track*> hit;
    for (auto* c : cs) hit.insert (c->getTrack());
    for (auto* c : cs) { crate::keep (*this, *c); c->removeFromParent(); }      /* a loop that goes out of the song stays in the CRATE */
    for (auto* t : hit) silence (t);
    clipSel.clear();
    selectClip (nullptr);
    changed();
}

void Session::splitClipsAtPlayhead()
{
    const auto at = edit->getTransport().getPosition();
    auto cs = selectedClips();
    if (cs.isEmpty())   /* nothing selected: every clip under the playhead */
        for (auto* t : tracks()) for (auto* c : t->getClips()) if (c->getPosition().time.contains (at)) cs.add (c);
    for (auto* c : cs)
        if (c->getPosition().time.contains (at) && at > c->getPosition().getStart())
            if (auto* ct = dynamic_cast<te::ClipTrack*> (c->getTrack())) if (auto* right = ct->splitClip (*c, at)) right->state.removeProperty ("d4wnCut", nullptr);   /* your cut, not one of comping */
    clipSel.clear();
    changed();
}

void Session::muteClips()
{
    auto cs = selectedClips();
    bool anyOn = false;
    for (auto* c : cs) anyOn = anyOn || ! c->isMuted();
    for (auto* c : cs) c->setMuted (anyOn);
    changed();
}

void Session::splitClipsAt (double beat, te::Clip* clicked)
{
    const auto at = edit->tempoSequence.toTime (te::BeatPosition::fromBeats (jmax (0.0, beat)));
    Array<te::Clip*> cs;
    if (clicked != nullptr && isClipSelected (clicked)) cs = selectedClips();
    else if (clicked != nullptr) cs.add (clicked);
    for (auto* c : cs)
        if (c->getPosition().time.contains (at) && at > c->getPosition().getStart() + te::TimeDuration::fromSeconds (1.0e-4))
            if (auto* ct = dynamic_cast<te::ClipTrack*> (c->getTrack())) if (auto* right = ct->splitClip (*c, at)) right->state.removeProperty ("d4wnCut", nullptr);   /* your cut, not one of comping */
    clipSel.clear();
    changed();
}

bool Session::healHalves (te::Clip& l, te::Clip& r)
{
    if (auto *m1 = dynamic_cast<te::MidiClip*> (&l), *m2 = dynamic_cast<te::MidiClip*> (&r); m1 != nullptr && m2 != nullptr)
    {
        auto& ts = l.edit.tempoSequence;
        const double gapB = ts.toBeats (m2->getPosition().getStart()).inBeats() - ts.toBeats (m1->getPosition().getEnd()).inBeats();
        const double offB = m2->getOffsetInBeats().inBeats() - (m1->getOffsetInBeats().inBeats() + m1->getLengthInBeats().inBeats());
        if (std::abs (gapB) >= 1.0e-4 || std::abs (offB) >= 1.0e-4 || m1->isLooping() || m2->isLooping()
            || ! m1->getSequence().state.isEquivalentTo (m2->getSequence().state)) return false;
        const auto newEnd = m2->getPosition().getEnd();
        m2->removeFromParent();
        m1->setEnd (newEnd, true);
        return true;
    }
    auto* a1 = dynamic_cast<te::AudioClipBase*> (&l);
    auto* a2 = dynamic_cast<te::AudioClipBase*> (&r);
    if (a1 == nullptr || a2 == nullptr || a1->getPlaybackFile() != a2->getPlaybackFile()) return false;
    const auto p1 = a1->getPosition(), p2 = a2->getPosition();
    const double gap = (p2.getStart() - p1.getEnd()).inSeconds();
    const double src = (p2.getOffset() - (p1.getOffset() + p1.getLength())).inSeconds();
    if (std::abs (gap - src) > 2.0e-3 || std::abs (a1->getSpeedRatio() - a2->getSpeedRatio()) > 1.0e-6) return false;
    const auto newEnd = p2.getEnd();
    const auto out = a2->getFadeOut();
    a2->removeFromParent();
    a1->setEnd (newEnd, true);
    a1->setFadeOut (out);
    return true;
}

bool Session::glueToNext (te::Clip& c)
{
    auto* ct = dynamic_cast<te::ClipTrack*> (c.getTrack());
    if (ct == nullptr) return false;
    const auto end = c.getPosition().getEnd();
    te::Clip* next = nullptr;
    for (auto* o : ct->getClips())
        if (o != &c && o->getPosition().getStart() >= end - te::TimeDuration::fromSeconds (1.0e-3)
            && (next == nullptr || o->getPosition().getStart() < next->getPosition().getStart())) next = o;
    if (next == nullptr) return false;
    /* two halves of one cut heal, so long notes stay whole; other MIDI clips become one with the notes of both */
    if (healHalves (c, *next)) { clipSel.clear(); changed(); return true; }
    auto* m1 = dynamic_cast<te::MidiClip*> (&c);
    auto* m2 = dynamic_cast<te::MidiClip*> (next);
    if (m1 == nullptr && m2 == nullptr) return mergeAudio ({ &c, next });
    if (m1 == nullptr || m2 == nullptr) return false;
    Array<te::MidiClip*> both; both.add (m1); both.add (m2);
    auto r = te::mergeMidiClips (both);
    clipSel.clear(); changed();
    return r.wasOk();
}

static Array<te::Clip*> fileTakes (te::ClipTrack& t)
{
    Array<te::Clip*> cs;
    for (auto* c : t.getClips()) cs.add (c);
    std::stable_sort (cs.begin(), cs.end(), [] (te::Clip* a, te::Clip* b) { return a->getPosition().getStart() < b->getPosition().getStart(); });
    for (auto* c : cs)
    {
        if (c->state.hasProperty ("d4wnTake")) continue;
        int lane = 0;
        for (bool clash = true; clash; )
        {
            clash = false;
            for (auto* o : cs)
                if (o != c && o->state.hasProperty ("d4wnTake") && (int) o->state["d4wnTake"] == lane && o->getPosition().time.overlaps (c->getPosition().time)) { clash = true; ++lane; break; }
        }
        c->state.setProperty ("d4wnTake", lane, nullptr);
    }
    return cs;
}

static const auto takeCrumb = te::TimeDuration::fromSeconds (0.02);      /* (closer than this to the end of a take nothing is cut, see COMPING) */

void Session::showTakes (te::AudioTrack& t, bool on)
{
    t.state.setProperty ("d4wnTakes", on, nullptr);
    if (on)
    {
        /* a clip that holds several loop recordings becomes one clip per take, the newest plays */
        Array<te::Clip*> packed;
        for (auto* c : t.getClips()) if (c->hasAnyTakes()) packed.add (c);
        /* unpacked here, on this track: the engine's own unpack put each take on the NEXT tracks (into other
           instruments' tracks) and crashed in it after a loop recording (5.8 crash report: unpackTakes) */
        for (auto* c : packed)
        {
            auto* w = dynamic_cast<te::WaveAudioClip*> (c);
            if (w == nullptr) continue;
            const auto takes = w->getTakes();
            const auto names = w->getTakeDescriptions();
            const auto pos = w->getPosition();
            auto& comps = w->getCompManager();
            Array<te::Clip*> parts;
            for (int i = 0; i < takes.size(); ++i)
            {
                if (comps.isTakeComp (i)) continue;
                if (auto nc = t.insertWaveClip (i < names.size() ? names[i] : String ("Take ") + String (i + 1), takes[i], pos, false))
                {
                    /* the last round was stopped somewhere: its clip ends where its sound does */
                    if (const auto len = te::TimeDuration::fromSeconds (te::AudioFile (engine, nc->getOriginalFile()).getLength()) - pos.getOffset(); len > te::TimeDuration::fromSeconds (0.05) && pos.getStart() + len < pos.getEnd() - takeCrumb) nc->setEnd (pos.getStart() + len, true);
                    parts.add (nc.get());
                }
            }
            if (parts.isEmpty()) continue;
            w->removeFromParent();
            for (int i = 0; i < parts.size(); ++i) parts[i]->setMuted (i != parts.size() - 1);
        }
        /* every clip gets its lane (pieces of a cut keep theirs); where takes overlap, the newest lane plays */
        const auto cs = fileTakes (t);
        for (auto* c : cs)
            for (auto* o : cs)
                if (o != c && (int) o->state["d4wnTake"] > (int) c->state["d4wnTake"] && o->getPosition().time.overlaps (c->getPosition().time) && ! o->isMuted())
                    c->setMuted (true);
    }
    changed();
}

/* COMPING. A cut that comping made is marked on the piece behind it (d4wnCut): it heals by itself as soon as both sides are used
   the same way, so a take is never in more pieces than you hear. Cuts of the scissors are yours and stay. Closer than this to the
   end of a take nothing is cut: a loop's rounds are never exactly as long as each other, and that left crumbs in every lane. */
static const auto takeFade = te::TimeDuration::fromSeconds (0.005);     /* no click where one take hands over to the next */

static void cutTakes (te::ClipTrack& t, te::TimePosition at, const te::Clip* notThis = nullptr)
{
    Array<te::Clip*> under;
    for (auto* c : t.getClips())
        if (c != notThis && at > c->getPosition().getStart() + takeCrumb && at < c->getPosition().getEnd() - takeCrumb) under.add (c);
    for (auto* c : under) if (auto* right = t.splitClip (*c, at)) right->state.setProperty ("d4wnCut", true, nullptr);
}

static void compPiece (te::ClipTrack& t, te::Clip& take)
{
    const auto range = take.getPosition().time;
    cutTakes (t, range.getStart(), &take);
    cutTakes (t, range.getEnd(), &take);
    for (auto* c : t.getClips())
        if (c != &take && c->getPosition().getStart() >= range.getStart() - takeCrumb && c->getPosition().getEnd() <= range.getEnd() + takeCrumb) c->setMuted (true);
    take.setMuted (false);
}

static void compPart (te::ClipTrack& t, int lane, te::TimePosition a, te::TimePosition b)
{
    cutTakes (t, a); cutTakes (t, b);
    Array<te::Clip*> mine;
    for (auto* c : t.getClips())
        if (Session::takeOf (*c) == lane && c->getPosition().getStart() >= a - takeCrumb && c->getPosition().getEnd() <= b + takeCrumb) mine.add (c);
    for (auto* c : mine) compPiece (t, *c);
}

static void mendTakes (te::ClipTrack& t)
{
    /* the piece right behind this one in the same take, cut off by comping */
    auto behind = [&t] (te::Clip& c) -> te::Clip* {
        for (auto* o : t.getClips())
            if (o != &c && Session::takeOf (*o) == Session::takeOf (c) && (bool) o->state.getProperty ("d4wnCut", false)
                && std::abs ((o->getPosition().getStart() - c.getPosition().getEnd()).inSeconds()) < 2.0e-3) return o;
        return nullptr; };
    for (bool again = true; again; )
    {
        again = false;
        for (auto* c : t.getClips())
            if (auto* o = behind (*c); o != nullptr && o->isMuted() == c->isMuted() && Session::healHalves (*c, *o)) { again = true; break; }
    }
    for (auto* c : t.getClips())
        if (auto* a = dynamic_cast<te::AudioClipBase*> (c); a != nullptr && ! a->isMuted())
        {
            if ((bool) a->state.getProperty ("d4wnCut", false) && a->getFadeIn() < takeFade) a->setFadeIn (takeFade);
            if (behind (*a) != nullptr && a->getFadeOut() < takeFade) a->setFadeOut (takeFade);
        }
}

void Session::compTake (te::Clip& take)
{
    auto* ct = dynamic_cast<te::ClipTrack*> (take.getTrack());
    if (ct == nullptr) return;
    const OneUndoStep one (*edit, "Use this take");
    fileTakes (*ct);
    compPiece (*ct, take);
    mendTakes (*ct);
    clipSel.clear();
    changed();
}

void Session::compRange (te::Clip& take, double fromBeat, double toBeat)
{
    auto* ct = dynamic_cast<te::ClipTrack*> (take.getTrack());
    if (ct == nullptr || toBeat <= fromBeat) return;
    const OneUndoStep one (*edit, "Use a part of this take");
    fileTakes (*ct);
    compPart (*ct, takeOf (take), edit->tempoSequence.toTime (te::BeatPosition::fromBeats (jmax (0.0, fromBeat))), edit->tempoSequence.toTime (te::BeatPosition::fromBeats (jmax (0.0, toBeat))));
    mendTakes (*ct);
    clipSel.clear();
    changed();
}

void Session::compWholeTake (te::Clip& take)
{
    auto* ct = dynamic_cast<te::ClipTrack*> (take.getTrack());
    if (ct == nullptr) return;
    const OneUndoStep one (*edit, "Use the whole take");
    fileTakes (*ct);
    Array<te::Clip*> mine;
    for (auto* c : ct->getClips()) if (takeOf (*c) == takeOf (take)) mine.add (c);
    for (auto* c : mine) compPiece (*ct, *c);
    mendTakes (*ct);
    clipSel.clear();
    changed();
}

void Session::deleteTake (te::Clip& take)
{
    auto* ct = dynamic_cast<te::ClipTrack*> (take.getTrack());
    if (ct == nullptr) return;
    const OneUndoStep one (*edit, "Delete take");
    fileTakes (*ct);
    const int lane = takeOf (take);
    Array<te::Clip*> gone; std::vector<te::TimeRange> played; std::set<int> others;
    for (auto* c : ct->getClips())
        if (takeOf (*c) == lane) { gone.add (c); if (! c->isMuted()) played.push_back (c->getPosition().time); }
        else others.insert (takeOf (*c));
    if (auto* sel = selectedClip()) for (auto* c : gone) if (sel == c) { selectClip (nullptr); break; }
    for (auto* c : gone) c->removeFromParent();
    /* where it played there is no hole: from the oldest to the newest take, so the newest has the last word */
    for (auto& r : played) for (int l : others) compPart (*ct, l, r.getStart(), r.getEnd());
    mendTakes (*ct);
    silence (ct);
    clipSel.clear();
    changed();
}

int Session::deleteSilentTakes (te::AudioTrack& t)
{
    const OneUndoStep one (*edit, "Delete the takes that do not play");
    fileTakes (t);
    Array<te::Clip*> gone;
    for (auto* c : t.getClips())
        if (c->isMuted())
            for (auto* o : t.getClips())      /* only takes: a muted clip on its own is none */
                if (o != c && ! o->isMuted() && o->getPosition().time.overlaps (c->getPosition().time.expanded (takeCrumb))) { gone.add (c); break; }
    if (auto* sel = selectedClip()) for (auto* c : gone) if (sel == c) { selectClip (nullptr); break; }
    for (auto* c : gone) c->removeFromParent();
    clipSel.clear();
    changed();
    return gone.size();
}

void Session::eraseClip (te::Clip& c)
{
    clipSel.removeAllInstancesOf (c.itemID);
    if (selectedClip() == &c) selectClip (nullptr);
    auto* tr = c.getTrack();
    crate::keep (*this, c);
    c.removeFromParent();
    silence (tr);
    changed();
}

Colour Session::clipColour (const te::Clip& c, Colour fallback)
{
    const String v = c.state.getProperty ("d4wnCol", String()).toString();
    return v.isEmpty() ? fallback : theme::lamp (Colour::fromString (v));
}

void Session::colourClip (te::Clip& c, Colour col)
{
    if (col.isTransparent()) c.state.removeProperty ("d4wnCol", &edit->getUndoManager());
    else c.state.setProperty ("d4wnCol", col.toString(), &edit->getUndoManager());
}

void Session::colourClips (Colour col)
{
    for (auto* c : selectedClips()) colourClip (*c, col);
    changed();
}

/* ------------------------------------------------------------------------- all tracks at once --- */
bool Session::anyMuted() const { if (edit != nullptr) for (auto* t : te::getAllTracks (*edit)) if (t->isMuted (false)) return true; return false; }
bool Session::anySolo() const { if (edit != nullptr) for (auto* t : te::getAllTracks (*edit)) if (t->isSolo (false)) return true; return false; }

void Session::allMutes()
{
    const auto all = te::getAllTracks (*edit);
    if (anyMuted()) { mutesBefore.clear(); for (auto* t : all) if (t->isMuted (false)) { mutesBefore.add (t->itemID); t->setMute (false); } say ("Every track is heard again. Once more on MUTE: muted as before"); }
    else
    {
        int n = 0; for (auto* t : all) if (mutesBefore.contains (t->itemID)) { t->setMute (true); ++n; }
        say (n > 0 ? "Muted again: " + String (n) + (n == 1 ? " track" : " tracks") : String ("MUTE: no track is muted. M on a track mutes it"));
    }
    changed();
}

void Session::allSolos()
{
    const auto all = te::getAllTracks (*edit);
    if (anySolo()) { solosBefore.clear(); for (auto* t : all) if (t->isSolo (false)) { solosBefore.add (t->itemID); t->setSolo (false); } say ("SOLO off: every track is heard again. Once more on SOLO: as before"); }
    else
    {
        int n = 0; for (auto* t : all) if (solosBefore.contains (t->itemID)) { t->setSolo (true); ++n; }
        say (n > 0 ? "On solo again: " + String (n) + (n == 1 ? " track" : " tracks") : String ("SOLO: no track is on solo. S on a track puts it there"));
    }
    changed();
}

void Session::setReading (bool on)
{
    edit->getAutomationRecordManager().setReadingAutomation (on);
    say (on ? "READ on: the automation moves the knobs" : "READ off: the automation waits, and every knob stays where you put it");
    changed();
}

void Session::setWriting (bool on)
{
    auto& arm = edit->getAutomationRecordManager();
    if (on && ! arm.isReadingAutomation()) arm.setReadingAutomation (true);      /* what is written wants to be heard */
    arm.setWritingAutomation (on);
    surface::Shared::get().autoWrite = on;   /* the controller's knobs now go through D4WN */
    syncAutomationMode();
    say (on ? "AUTO on: play and turn a knob - it is written as automation (the lane opens under its track). Controller knobs: only the ones you taught with LEARN (L) are written"
            : "AUTO off: the automation plays back, knobs don't write");
    changed();
}

void Session::stretchClip (te::Clip& c, double newLen)
{
    auto& ts = edit->tempoSequence;
    const double start = ts.toBeats (c.getPosition().getStart()).inBeats();
    const double oldLen = ts.toBeats (c.getPosition().getEnd()).inBeats() - start;
    newLen = jmax (0.0625, newLen);
    if (oldLen <= 1.0e-6 || std::abs (newLen - oldLen) < 1.0e-6) return;
    const double f = newLen / oldLen;
    auto* um = &edit->getUndoManager();
    if (auto* m = dynamic_cast<te::MidiClip*> (&c))
    {
        const double off = m->getOffsetInBeats().inBeats();
        for (auto* n : m->getSequence().getNotes())
            n->setStartAndLength (te::BeatPosition::fromBeats ((n->getStartBeat().inBeats() - off) * f + off),
                                  te::BeatDuration::fromBeats (n->getLengthBeats().inBeats() * f), um);
        if (m->isLooping())
            m->setLoopRangeBeats ({ te::BeatPosition::fromBeats (m->getLoopStartBeats().inBeats() * f), te::BeatDuration::fromBeats (m->getLoopLengthBeats().inBeats() * f) });
    }
    else if (auto* a = dynamic_cast<te::AudioClipBase*> (&c))
    {
        a->setAutoTempo (false);
        a->setTimeStretchMode (te::TimeStretcher::soundtouchBetter);      /* (which one it is: src/Stretch.cpp; off would be a tape that runs slower) */
        const auto off = a->getPosition().getOffset();      /* in the song's time: a trimmed clip showed a bit of what was cut off */
        a->setSpeedRatio (a->getSpeedRatio() / f); a->setOffset (off * f);
    }
    c.setEnd (ts.toTime (te::BeatPosition::fromBeats (start + newLen)), true);
    changed();
}

void Session::rangeSplit (double a, double b, const Array<te::AudioTrack*>& tracks)
{
    auto& ts = edit->tempoSequence;
    for (double edge : { a, b })
    {
        const auto at = ts.toTime (te::BeatPosition::fromBeats (jmax (0.0, edge)));
        for (auto* t : tracks)
        {
            Array<te::Clip*> under;
            for (auto* c : t->getClips())
                if (c->getPosition().time.contains (at) && at > c->getPosition().getStart() + te::TimeDuration::fromSeconds (1.0e-4)) under.add (c);
            for (auto* c : under) t->splitClip (*c, at);
        }
    }
    clipSel.clear();
    changed();
}

static Array<te::Clip*> clipsInside (te::Edit& e, double a, double b, const Array<te::AudioTrack*>& tracks)
{
    Array<te::Clip*> in;
    for (auto* t : tracks)
        for (auto* c : t->getClips())
        {
            const double s = e.tempoSequence.toBeats (c->getPosition().getStart()).inBeats(), en = e.tempoSequence.toBeats (c->getPosition().getEnd()).inBeats();
            if (s >= a - 1.0e-6 && en <= b + 1.0e-6) in.add (c);
        }
    return in;
}

void Session::rangeSelect (double a, double b, const Array<te::AudioTrack*>& tracks)
{
    rangeSplit (a, b, tracks);
    setClipSelection (clipsInside (*edit, a, b, tracks));
}

void Session::rangeDelete (double a, double b, const Array<te::AudioTrack*>& tracks, bool closeGap)
{
    rangeSplit (a, b, tracks);
    { std::set<te::Track*> hit; for (auto* c : clipsInside (*edit, a, b, tracks)) { hit.insert (c->getTrack()); c->removeFromParent(); } for (auto* t : hit) silence (t); }
    if (closeGap)
    {
        const auto shift = edit->tempoSequence.toTime (te::BeatPosition::fromBeats (b)) - edit->tempoSequence.toTime (te::BeatPosition::fromBeats (a));
        const auto from = edit->tempoSequence.toTime (te::BeatPosition::fromBeats (b)) - te::TimeDuration::fromSeconds (1.0e-4);
        for (auto* t : tracks)
            for (auto* c : t->getClips())
                if (c->getPosition().getStart() >= from) c->setStart (c->getPosition().getStart() - shift, false, true);
    }
    clipSel.clear();
    selectClip (nullptr);
    changed();
}

bool Session::saveTrackPreset (te::AudioTrack& t, const String& name)
{
    t.flushStateToValueTree();
    auto v = t.state.createCopy();
    for (int i = v.getNumChildren(); --i >= 0;)
    {
        auto c = v.getChild (i);
        if (c.hasType (te::IDs::CLIPSLOTS) || c.getType().toString().containsIgnoreCase ("CLIP")) v.removeChild (i, nullptr);
    }
    v.removeProperty ("d4wnBeat", nullptr);
    auto f = trackPresetFolder().getChildFile (File::createLegalFileName (name) + ".d4track");
    trackPresetFolder().createDirectory();
    auto xml = v.createXml();
    const bool ok = xml != nullptr && xml->writeTo (f);
    say (ok ? "Track preset saved: " + name : String ("The track preset could not be written"));
    return ok;
}

te::AudioTrack* Session::loadTrackPreset (const File& f)
{
    const OneUndoStep one (*edit, "Track preset");
    auto xml = XmlDocument::parse (f);
    if (xml == nullptr) return nullptr;
    auto v = ValueTree::fromXml (*xml);
    if (! v.isValid()) return nullptr;
    te::EditItemID::remapIDs (v, nullptr, *edit);
    v.setProperty (te::IDs::name, f.getFileNameWithoutExtension(), nullptr);
    auto t = edit->insertTrack (endOfSong(), v, nullptr);
    auto* at = dynamic_cast<te::AudioTrack*> (t.get());
    if (at != nullptr) { selectTrack (at); say ("Track preset loaded: " + f.getFileNameWithoutExtension()); }
    changed();
    return at;
}

Array<File> Session::songVersions() const
{
    Array<File> out;
    if (! file.existsAsFile()) return out;
    out = songsFolder().getChildFile ("Backups").findChildFiles (File::findFiles, false, file.getFileNameWithoutExtension() + " ????-??-?? ??-??-??.d4wn");
    out.sort();
    std::reverse (out.begin(), out.end());
    return out;
}

bool Session::restoreVersion (const File& v)
{
    /* the version opens as the song itself: saving writes the song's own file, and the version before goes to the backups */
    const File own = file;
    if (! load (v)) return false;
    file = own;
    edit->markAsChanged();
    say ("Back to the version of " + v.getFileNameWithoutExtension().fromLastOccurrenceOf (file.getFileNameWithoutExtension() + " ", false, false) + " - save to keep it");
    changed();
    return true;
}

void Session::swingClips (double grid, double amount)
{
    /* every note on an off-beat of the grid moves later by up to two thirds of a grid step (a triplet) */
    auto* um = &edit->getUndoManager();
    for (auto* c : selectedClips())
        if (auto* m = dynamic_cast<te::MidiClip*> (c))
            for (auto* n : m->getSequence().getNotes())
            {
                const double b = n->getStartBeat().inBeats();
                const double step = std::round (b / grid);
                if (((long long) step) % 2 == 0 || std::abs (b - step * grid) > grid * 0.25) continue;   /* on-beats and loose notes stay */
                n->setStartAndLength (te::BeatPosition::fromBeats (step * grid + grid * amount * 2.0 / 3.0), n->getLengthBeats(), um);
            }
    changed();
}

int Session::quantizeNotes (te::MidiClip& m, const Array<te::MidiNote*>& notes, double grid)
{
    /* onto the song's lines, not the clip's: one that begins in the middle of a beat has others */
    const double home = m.getStartBeat().inBeats() - m.getOffsetInBeats().inBeats(), first = m.getStartBeat().inBeats(), last = first + m.getLengthInBeats().inBeats();
    int moved = 0;
    for (auto* n : notes)
    {
        const double at = home + n->getStartBeat().inBeats(); double b = bars::snap (*edit, at, grid);
        /* a hit just before the end of a clip is the 1 of what comes next: in a looped clip its beginning, else it stays (beyond the end nobody would hear it) */
        if (! m.isLooping() && at < last && b >= last - 1.0e-6) continue;
        if (m.isLooping() && m.getLoopLengthBeats().inBeats() > grid && n->getStartBeat().inBeats() < m.getLoopLengthBeats().inBeats() && b - home >= m.getLoopLengthBeats().inBeats() - 1.0e-6) b = home;
        if (! m.isLooping() && at >= first && b < first - 1.0e-6) b = first;
        b = jmax (0.0, b - home);
        if (std::abs (b - n->getStartBeat().inBeats()) < 1.0e-6) continue;
        n->setStartAndLength (te::BeatPosition::fromBeats (b), n->getLengthBeats(), &edit->getUndoManager()); ++moved;
    }
    return moved;
}
void Session::quantizeClips (double grid)
{
    newUndoStep (*edit, "Quantize"); int moved = 0, jumped = 0;
    const auto clips = selectedClips();
    for (auto* c : clips)
    {
        /* the clip itself first: chopped audio lands on the lines as well (asked for) */
        const double at = c->getStartBeat().inBeats(), to = bars::snap (*edit, at, grid);
        if (c->getClipSlot() == nullptr && std::abs (to - at) > 1.0e-4) { c->setStart (edit->tempoSequence.toTime (te::BeatPosition::fromBeats (to)), false, true); ++jumped; }
        if (auto* m = dynamic_cast<te::MidiClip*> (c)) moved += quantizeNotes (*m, m->getSequence().getNotes(), grid);
    }
    if (jumped > 0) say ("QUANTIZE: " + String (jumped) + (jumped == 1 ? " clip" : " clips") + (moved > 0 ? " and " + String (moved) + (moved == 1 ? " note" : " notes") : String()) + " onto " + gridName (grid));
    else say (clips.isEmpty() ? String ("QUANTIZE: pick clips or notes first") : moved == 0 ? "QUANTIZE: everything is on " + gridName (grid) + " already" : "QUANTIZE: " + String (moved) + (moved == 1 ? " note onto " : " notes onto ") + gridName (grid));
    changed();
}

bool Session::autoQuantize() const { return playSettings().getBoolValue ("autoQ", false); }
void Session::setAutoQuantize (bool on) { playSettings().setValue ("autoQ", on); changed(); }
double Session::autoQuantizeGridSetting() const { return playSettings().getDoubleValue ("autoQGrid", 0.25); }      /* (never chosen: sixteenths. The song's grid is 1/4 in a new one, and every take landed on quarters) */
double Session::autoQuantizeGrid() const { const double g = autoQuantizeGridSetting(); return g > 0 ? g : jmax (0.0625, gridBeats()); }
void Session::setAutoQuantizeGrid (double g) { playSettings().setValue ("autoQGrid", g); say ("AUTO Q: " + gridName (autoQuantizeGrid())); }

String Session::gridName (double b)
{
    if (b >= 4.0 - 1e-6) return "1 bar";
    const double n = 4.0 / b;
    const int ni = (int) std::round (n);
    if (std::abs (n - ni) < 1e-6 && ni > 0 && (ni & (ni - 1)) == 0) return "1/" + String (ni);   /* 1/4, 1/8, 1/16 ... */
    return "1/" + String ((int) std::round (n * 2.0 / 3.0)) + "T";
}

/* the notes the last recording added (any clip: a new one, or notes merged into an old one) onto the song's grid (not the clip's: one
   that was started in the middle of a beat has a grid of its own). In a LOOP the end is its beginning: a hit just before the 1 is the 1 */
void Session::quantizeLastTake (double grid)
{
    if (edit == nullptr || grid <= 0) return;
    auto* um = &edit->getUndoManager();
    auto& tr = edit->getTransport(); auto& ts = edit->tempoSequence;
    const double from = ts.toBeats (tr.getLoopRange().getStart()).inBeats(), to = ts.toBeats (tr.getLoopRange().getEnd()).inBeats();
    int moved = 0;
    for (auto* t : tracks())
        for (auto* c : t->getClips())
            if (auto* m = dynamic_cast<te::MidiClip*> (c))
            {
                const double zero = m->getStartBeat().inBeats() - m->getOffsetInBeats().inBeats();
                const double first = m->getStartBeat().inBeats(), last = first + m->getLengthInBeats().inBeats();
                for (auto* n : m->getSequence().getNotes())
                {
                    if (std::binary_search (recNotesBefore.begin(), recNotesBefore.end(), (const void*) n)) continue;
                    const double at = zero + n->getStartBeat().inBeats();
                    double b = std::round (at / grid) * grid;
                    if (tr.looping.get() && at < to && b >= to - 1.0e-6 && at > from && first <= from + 1.0e-6 && last >= to - 1.0e-6) b = from;
                    n->setStartAndLength (te::BeatPosition::fromBeats (jmax (0.0, b - zero)), n->getLengthBeats(), um);
                    ++moved;
                }
            }
    if (moved > 0) { say ("AUTO Q: " + String (moved) + " notes onto " + gridName (grid)); changed(); }
}

/* MIDI timing (see Session.h) */
static PropertiesFile& timingSettings()
{
    static PropertiesFile f (d4wnHome().getChildFile ("midi-timing.txt"), {});
    return f;
}
int Session::midiTimingExtraMs() const { return timingSettings().getIntValue ("extraMs", 0); }
int Session::audioTimingExtraMs() const { return timingSettings().getIntValue ("audioExtraMs", 0); }
void Session::setAudioTimingExtraMs (int ms) { timingSettings().setValue ("audioExtraMs", jlimit (-300, 300, ms)); applyAudioTiming(); }
void Session::applyAudioTiming() { const double ms = audioTimingExtraMs(); for (auto* w : engine.getDeviceManager().getWaveInputDevices()) if (std::abs (w->getRecordAdjustmentMs() - ms) > 0.01) w->setRecordAdjustmentMs (ms); }
void Session::setMidiTimingExtraMs (int ms) { timingSettings().setValue ("extraMs", jlimit (-200, 200, ms)); applyMidiTiming(); }
double Session::midiTimingMs() const
{
    return 1000.0 * engine.getDeviceManager().getOutputLatencySeconds() + (double) midiTimingExtraMs();
}
void Session::applyMidiTiming()
{
    /* the engine stamps a note with the time of its block PLUS the output's delay, and that time is one block behind the playhead: both have to go too, or
       every note stays about one output delay late (with a big buffer and AUTO Q that is the next 16th). Measured by the self-test `miditake` */
    auto& dm = engine.getDeviceManager();
    const double ms = midiTimingMs() + jmax (0.0, 1000.0 * dm.getOutputLatencySeconds() - dm.getBlockSizeMs());
    for (auto& d : engine.getDeviceManager().getMidiInDevices())
        if (d != nullptr) d->setManualAdjustmentMs (-ms);
}

void Session::transposeClips (int semis)
{
    auto* um = &edit->getUndoManager();
    for (auto* c : selectedClips())
        if (auto* m = dynamic_cast<te::MidiClip*> (c))
            for (auto* n : m->getSequence().getNotes()) n->setNoteNumber (jlimit (0, 127, n->getNoteNumber() + semis), um);
    changed();
}

/* every note lasts up to the next one (chords stay chords) */
void Session::legatoClips()
{
    auto* um = &edit->getUndoManager();
    for (auto* c : selectedClips())
        if (auto* m = dynamic_cast<te::MidiClip*> (c))
        {
            auto& notes = m->getSequence().getNotes();
            for (auto* n : notes)
            {
                double next = m->getLengthInBeats().inBeats();
                for (auto* o : notes)
                    if (o->getStartBeat().inBeats() > n->getStartBeat().inBeats() + 1.0e-6) next = jmin (next, o->getStartBeat().inBeats());
                n->setStartAndLength (n->getStartBeat(), te::BeatDuration::fromBeats (jmax (0.0625, next - n->getStartBeat().inBeats())), um);
            }
        }
    changed();
}

/* ------------------------------------------------------------------------------------ chord track --- */
static const Identifier chordsID ("D4WN_CHORDS"), chordID ("CHORD");

const StringArray& Session::qualityNames()
{
    static const StringArray q { "", "m", "7", "maj7", "m7", "sus2", "sus4", "dim", "aug" };
    return q;
}

String Session::chordName (const Chord& c)
{
    static const char* roots[] = { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" };
    return String (roots[((c.root % 12) + 12) % 12]) + qualityNames()[jlimit (0, qualityNames().size() - 1, c.quality)];
}

Array<int> Session::chordTones (const Chord& c)
{
    static const std::vector<std::vector<int>> iv { { 0, 4, 7 }, { 0, 3, 7 }, { 0, 4, 7, 10 }, { 0, 4, 7, 11 }, { 0, 3, 7, 10 },
                                                    { 0, 2, 7 }, { 0, 5, 7 }, { 0, 3, 6 }, { 0, 4, 8 } };
    Array<int> out;
    for (int i : iv[(size_t) jlimit (0, 8, c.quality)]) out.add ((c.root + i) % 12);
    return out;
}

Array<Session::Chord> Session::chords() const
{
    Array<Chord> out;
    for (auto v : edit->state.getChildWithName (chordsID))
        out.add ({ (double) v["start"], (double) v["len"], (int) v["root"], (int) v["q"] });
    std::sort (out.begin(), out.end(), [] (auto& a, auto& b) { return a.start < b.start; });
    return out;
}

void Session::setChords (const Array<Chord>& cs)
{
    auto um = &edit->getUndoManager();
    auto t = edit->state.getOrCreateChildWithName (chordsID, um);
    t.removeAllChildren (um);
    for (auto& c : cs)
    {
        ValueTree v (chordID);
        v.setProperty ("start", c.start, nullptr); v.setProperty ("len", c.len, nullptr);
        v.setProperty ("root", c.root, nullptr); v.setProperty ("q", c.quality, nullptr);
        t.appendChild (v, um);
    }
    changed();
}

void Session::addChord (double start, double len)
{
    auto cs = chords();
    /* a good next chord: a fourth up from the one before (C -> F -> Bb ...), minor after major now and then */
    Chord c { start, len, 0, 0 };
    for (auto& x : cs) if (x.start < start) { c.root = (x.root + 5) % 12; c.quality = x.quality; }
    cs.add (c);
    setChords (cs);
}

void Session::fitClipsToChords()
{
    auto cs = chords();
    if (cs.isEmpty()) return;
    auto* um = &edit->getUndoManager();
    for (auto* cl : selectedClips())
        if (auto* m = dynamic_cast<te::MidiClip*> (cl))
        {
            const double clipStart = edit->tempoSequence.toBeats (m->getEditTimeRange().getStart()).inBeats() - m->getOffsetInBeats().inBeats();
            for (auto* n : m->getSequence().getNotes())
            {
                const double at = clipStart + n->getStartBeat().inBeats();
                const Chord* ch = nullptr;
                for (auto& c : cs) if (at >= c.start - 1.0e-6 && at < c.start + c.len) ch = &c;
                if (ch == nullptr) continue;
                const auto tones = chordTones (*ch);
                int best = n->getNoteNumber(), bestD = 99;
                for (int d = 0; d <= 6 && bestD == 99; ++d)
                    for (int sgn : { -1, 1 })
                    {
                        const int p = n->getNoteNumber() + sgn * d;
                        if (tones.contains (((p % 12) + 12) % 12)) { best = p; bestD = d; break; }
                    }
                if (best != n->getNoteNumber()) n->setNoteNumber (jlimit (0, 127, best), um);
            }
        }
    changed();
}

void Session::chordClip (te::AudioTrack& t)
{
    const OneUndoStep one (*edit, "Chord clip");
    auto cs = chords();
    if (cs.isEmpty()) return;
    const double start = cs.getFirst().start, end = cs.getLast().start + cs.getLast().len;
    auto* clip = addClip (t, te::BeatPosition::fromBeats (start), te::BeatDuration::fromBeats (end - start));
    if (clip == nullptr) return;
    clip->setName ("Chords");
    auto& seq = clip->getSequence();
    seq.clear (nullptr);
    int prevTop = 64;
    for (auto& c : cs)
    {
        /* close voicing around middle C, nearest to the chord before (smooth voice leading) */
        const auto tones = chordTones (c);
        int bestBase = 48;
        int bestCost = INT_MAX;
        for (int base = 44; base <= 56; ++base)
        {
            if (((base % 12) + 12) % 12 != tones[0]) continue;
            for (int inv = 0; inv < tones.size(); ++inv)
            {
                int top = base + ((tones[(inv + tones.size() - 1) % tones.size()] - tones[0] + 12) % 12) + (inv > 0 ? 12 : 0);
                const int cost = std::abs (top - prevTop);
                if (cost < bestCost) { bestCost = cost; bestBase = base + inv * 100; }
            }
        }
        const int inv = bestBase / 100, base = bestBase % 100;
        int top = 0;
        for (int i = 0; i < tones.size(); ++i)
        {
            int p = base + ((tones[i] - tones[0] + 12) % 12);
            if (i < inv) p += 12;
            top = jmax (top, p);
            seq.addNote (p, te::BeatPosition::fromBeats (c.start - start), te::BeatDuration::fromBeats (c.len), 96, 0, nullptr);
        }
        seq.addNote (base - 12, te::BeatPosition::fromBeats (c.start - start), te::BeatDuration::fromBeats (c.len), 100, 0, nullptr);   /* the root below */
        prevTop = top;
    }
    selectClip (clip);
    changed();
}

/* -------------------------------------------------------------------------------------------- VCA --- */
static const Identifier vcasID ("D4WN_VCAS"), vcaID ("VCA"), memberID ("d4wnVca");

Array<Session::Vca> Session::vcas() const
{
    Array<Vca> out;
    for (auto v : edit->state.getChildWithName (vcasID)) out.add ({ (int) v["id"], v["name"].toString(), (float) v["db"] });
    return out;
}

static ValueTree vcaTree (te::Edit& e, int id)
{
    for (auto v : e.state.getChildWithName (vcasID)) if ((int) v["id"] == id) return v;
    return {};
}

static VcaGainPlugin* vcaGainOf (te::AudioTrack& t)
{
    for (auto* p : t.pluginList.getPlugins()) if (auto* g = dynamic_cast<VcaGainPlugin*> (p)) return g;
    return nullptr;
}

int Session::addVca()
{
    auto um = &edit->getUndoManager();
    auto t = edit->state.getOrCreateChildWithName (vcasID, um);
    int id = 1;
    for (auto& v : vcas()) id = jmax (id, v.id + 1);
    ValueTree v (vcaID);
    v.setProperty ("id", id, nullptr);
    v.setProperty ("name", "VCA " + String (id), nullptr);
    v.setProperty ("db", 0.0f, nullptr);
    t.appendChild (v, um);
    changed();
    return id;
}

void Session::setVcaDb (int id, float db)
{
    auto v = vcaTree (*edit, id);
    if (! v.isValid()) return;
    v.setProperty ("db", jlimit (-96.0f, 12.0f, db), &edit->getUndoManager());
    for (auto* t : tracks()) if (vcaOf (*t) == id) if (auto* g = vcaGainOf (*t)) g->db = (float) v["db"];
}

void Session::renameVca (int id, const String& n) { auto v = vcaTree (*edit, id); if (v.isValid()) { v.setProperty ("name", n, &edit->getUndoManager()); changed(); } }

void Session::deleteVca (int id)
{
    for (auto* t : tracks()) if (vcaOf (*t) == id) assignVca (*t, 0);
    auto v = vcaTree (*edit, id);
    if (v.isValid()) v.getParent().removeChild (v, &edit->getUndoManager());
    changed();
}

int Session::vcaOf (te::AudioTrack& t) const { return (int) t.state.getProperty (memberID, 0); }

int Session::vcaMembers (int id) const { int n = 0; for (auto* t : tracks()) n += vcaOf (*t) == id ? 1 : 0; return n; }

void Session::assignVca (te::AudioTrack& t, int id)
{
    t.state.setProperty (memberID, id, &edit->getUndoManager());
    auto* g = vcaGainOf (t);
    if (id == 0) { if (g != nullptr) g->deleteFromParent(); changed(); return; }
    if (g == nullptr)
        if (auto p = edit->getPluginCache().createNewPlugin (VcaGainPlugin::xmlTypeName, {}))
        {
            /* right before the track's own fader */
            int at = t.pluginList.size();
            for (int i = 0; i < t.pluginList.size(); ++i)
                if (dynamic_cast<te::VolumeAndPanPlugin*> (t.pluginList[i]) != nullptr) { at = i; break; }
            t.pluginList.insertPlugin (p, at, nullptr);
            g = dynamic_cast<VcaGainPlugin*> (p.get());
        }
    if (g != nullptr) g->db = (float) vcaTree (*edit, id)["db"];
    changed();
}

/* ------------------------------------------------------------------------------------- chord mode --- */
void Session::setChordMode (bool on)
{
    auto& sh = chordmode::Shared::get();
    sh.on = on;
    refreshLiveInputs();
}


void Session::moveTrackNextTo (te::AudioTrack& moving, te::AudioTrack& target, bool after)
{
    /* next to the target in its own group (or at the top level): one move with undo; dropped next to a track
       in a group, a track joins that group, and leaves it the same way */
    if (&moving == &target) return;
    auto parent = target.state.getParent();
    if (moving.state.getParent() == parent)
    {
        const int from = parent.indexOf (moving.state);
        int to = parent.indexOf (target.state) + (after ? 1 : 0);
        if (from < to) --to;   /* the moving one leaves its old place first */
        if (from < 0 || to < 0 || from == to) return;
        parent.moveChild (from, to, &edit->getUndoManager());
    }
    else edit->moveTrack (&moving, after ? Session::after (target) : te::TrackInsertPoint (target, true));
    dropEmptyGroups();
    changed();
}

te::TrackInsertPoint Session::endOfSong() const
{
    auto top = te::getTopLevelTracks (*edit);
    te::Track* last = nullptr;
    for (auto* t : top) if (dynamic_cast<te::AudioTrack*> (t) != nullptr || dynamic_cast<te::FolderTrack*> (t) != nullptr) last = t;
    return te::TrackInsertPoint (nullptr, last);
}

/* --------------------------------------------------------------------------------- GROUPS --- */
Array<te::FolderTrack*> Session::groups() const { return te::getTracksOfType<te::FolderTrack> (*edit, true); }

te::FolderTrack* Session::groupOf (te::Track& t) const { return dynamic_cast<te::FolderTrack*> (t.getParentTrack()); }

Array<te::FolderTrack*> Session::groupChain (te::Track& t) const
{
    Array<te::FolderTrack*> out;
    for (auto* p = groupOf (t); p != nullptr; p = groupOf (*p)) out.insert (0, p);
    return out;
}

Colour Session::groupColour (te::FolderTrack& g) const
{
    const String v = g.state.getProperty ("d4wnCol", String()).toString();
    if (v.isNotEmpty()) return Colour::fromString (v);
    const uint32 cols[] = { 0xff8b5cff, 0xff35c2c9, 0xffef8a3c, 0xff3fbf7f, 0xffe05fb2, 0xffe8c547 };
    return Colour (cols[jmax (0, groups().indexOf (&g)) % 6]);
}

te::FolderTrack* Session::makeGroup (const Array<te::AudioTrack*>& members, const String& name)
{
    const OneUndoStep one (*edit, "Group");
    if (members.isEmpty()) return nullptr;
    te::Track* first = members.getFirst();   /* inside a group, the new group goes into it: groups in groups */
    /* the group goes where the first member was, and is a submix: its own fader, meter and effects */
    auto g = edit->insertNewFolderTrack (te::TrackInsertPoint (*first, true), nullptr, true);
    if (g == nullptr) return nullptr;
    g->setName (name.isNotEmpty() ? name : "GROUP");
    te::Track* prev = nullptr;
    for (auto* m : members)
    {
        edit->moveTrack (m, te::TrackInsertPoint (g.get(), prev));
        prev = m;
    }
    dropEmptyGroups();
    changed();
    return g.get();
}

void Session::dropEmptyGroups()
{
    for (auto* g : groups())
        if (g->getAllSubTracks (false).isEmpty()) edit->deleteTrack (g);
}

void Session::addToGroup (te::AudioTrack& t, te::FolderTrack& g)
{
    auto subs = g.getAllSubTracks (false);
    edit->moveTrack (&t, te::TrackInsertPoint (&g, subs.isEmpty() ? nullptr : subs.getLast()));
    dropEmptyGroups();
    changed();
}

void Session::leaveGroup (te::AudioTrack& t)
{
    if (auto* g = groupOf (t)) { edit->moveTrack (&t, Session::after (*g)); dropEmptyGroups(); changed(); }
}

void Session::ungroup (te::FolderTrack& g)
{
    /* the members go back to the top level where the group was; the group's effects go with it */
    auto subs = g.getAllSubTracks (false);
    te::Track* prev = &g;
    for (auto* t : subs) { edit->moveTrack (t, Session::after (*prev)); prev = t; }
    edit->deleteTrack (&g);
    changed();
}

bool Session::groupClosed (te::FolderTrack& g) const { return (bool) g.state.getProperty ("d4wnClosed", false); }
void Session::setGroupClosed (te::FolderTrack& g, bool closed) { g.state.setProperty ("d4wnClosed", closed, nullptr); changed(); }

/* ------------------------------------------------------------------------------- export --- */
te::Renderer::Parameters Session::renderParams (const File& f, bool master)
{
    pushStepExtras();   /* the kit's step extras and PUMP's kick hits are current in the file too */
    if (songEar != nullptr) { feedVoices(); if (songEar->busy()) { songEar->finish (20000); feedVoices(); } }   /* STIMMBRUCH knows the keys of the whole song */
    te::Renderer::Parameters p (*edit);
    static WavAudioFormat wav;
    p.audioFormat = &wav;
    p.bitDepth = master ? 24 : 32;   /* stems and bounces in float: a hot track never clips in the file */
    p.destFile = f;
    p.sampleRateForAudio = jmax (44100.0, engine.getDeviceManager().getSampleRate());
    p.blockSizeForAudio = 512;
    p.usePlugins = true;
    p.useMasterPlugins = master;
    p.checkNodesForAudio = false;   /* an instrument track playing MIDI counts as audio too */
    /* from the start to the end of the last clip, plus room for reverb and delay tails */
    auto end = te::toPosition (edit->getLength());
    if (end <= te::TimePosition::fromSeconds (0.01)) end = edit->tempoSequence.toTime (te::BeatPosition::fromBeats (bars::span (*edit, 0, 4)));
    p.time = { te::TimePosition(), end };
    p.endAllowance = te::TimeDuration::fromSeconds (3.0);
    return p;
}

File Session::madeFile (te::AudioClipBase& c)
{
    return c.needsRender() ? te::RenderManager::getAudioFileForHash (c.edit.engine, c.edit.getTempDirectory (false), c.getHash()).getFile() : File();
}

bool Session::stillMaking() const
{
    for (auto* t : tracks())
        for (auto* c : t->getClips())
            if (auto* a = dynamic_cast<te::AudioClipBase*> (c); a != nullptr && ! a->isMuted())
            {
                if (const auto f = madeFile (*a); f != File() && (a->getCurrentSourceFile() != f || ! te::AudioFile (engine, f).isValid())) return true;
                if (! a->canUseProxy() || a->getAudioSegmentList().getSegments().isEmpty()) continue;
                if (const auto play = a->getPlaybackFile(); play.getFile() != a->getCurrentSourceFile() && ! play.isValid()) return true;      /* (stretched) */
            }
    return false;
}

void Session::nextRender()
{
    if (renderHandle != nullptr) return;
    if (renderQueue.empty()) { restoreSolo(); renderHold.reset(); mergeEdits.clear(); return; }
    /* a clip was warped or stretched a moment ago: until its new file is there the engine plays the old one, and an export would have that in it */
    if (stillMaking() && ++renderWaits < 600) { Timer::callAfterDelay (100, [this, song = renderSong] { if (song == renderSong) nextRender(); }); return; }
    renderWaits = 0;
    const bool merge = renderQueue.front().p.edit != edit.get();   /* MERGE has an edit of its own: the song plays on */
    if (renderHold == nullptr && ! merge) renderHold = std::make_unique<te::Edit::ScopedRenderStatus> (*edit, true);
    auto job = std::move (renderQueue.front());
    renderQueue.pop_front();
    renderLabel = job.label;
    job.p.destFile.getParentDirectory().createDirectory();
    job.p.destFile.deleteFile();
    auto done = job.done;
    const auto dest = renderFile = job.p.destFile;
    if (job.solo.isValid()) soloOnly (job.solo); else restoreSolo();
    renderHandle = te::EditRenderer::render (job.p, [this, done, dest, merge, song = renderSong] (tl::expected<File, std::string> r) {
        const bool ok = r.has_value();
        if (! ok) std::fprintf (stderr, "render failed: %s\n", r.error().c_str());
        MessageManager::callAsync ([this, done, dest, ok, merge, song] {
            if (song != renderSong) return;   /* its song is gone, and so is this export */
            renderHandle.reset();
            if (ok && done) done (dest);
            if (! ok) say (merge ? String ("MERGE did not work this time - your clips are as they were") : "Export failed: " + dest.getFileName());
            if (renderQueue.empty() && ok && ! merge) say ("Done: " + dest.getFileName());
            /* the finished render lets go of the plugins on the message thread: the next one starts after that */
            Timer::callAfterDelay (250, [this] { nextRender(); });
        });
    });
}

/* a stem is the whole song with only this track soloed (renders exactly what you hear from it) */
void Session::soloOnly (te::EditItemID id)
{
    if (! soloSaved)
    {
        soloBefore.clear(); muteBefore.clear();
        for (auto* t : tracks()) { if (t->isSolo (false)) soloBefore.add (t->itemID); if (t->isMuted (false)) muteBefore.add (t->itemID); }
        soloSaved = true;
    }
    for (auto* t : tracks()) { t->setSolo (t->itemID == id); if (t->itemID == id) t->setMute (false); }
}

void Session::restoreSolo()
{
    if (! soloSaved) return;
    for (auto* t : tracks()) { t->setSolo (soloBefore.contains (t->itemID)); t->setMute (muteBefore.contains (t->itemID)); }
    soloSaved = false;
}

void Session::cancelExport()
{
    renderQueue.clear();
    if (renderHandle != nullptr) renderHandle->cancel();
    else renderHold.reset();
}

/* the song goes now: nothing may still read it. Waits for the render's thread (one block at most) and gives the song
   its solo and mute buttons back. The half file goes too. */
void Session::dropRenders()
{
    ++renderSong;
    if (! exporting()) return;
    const bool running = renderHandle != nullptr;
    renderQueue.clear();
    if (renderHandle != nullptr) { renderHandle->cancel(); renderHandle.reset(); }
    restoreSolo();
    renderHold.reset();
    mergeEdits.clear();
    if (running && renderFile != File()) renderFile.deleteFile();
    renderFile = File();
    say ("The export was stopped: its song was closed");
}

void Session::exportSong (const File& f)
{
    edit->getTransport().stop (false, true);
    renderQueue.push_back ({ renderParams (f.withFileExtension ("wav"), true), [this] (const File& out) { if (revealExports) out.revealToUser(); }, "EXPORT" });
    nextRender();
}

void Session::renderPiece (const File& f, te::TimeRange range, std::function<void (const File&)> done)
{
    edit->getTransport().stop (false, true);
    auto p = renderParams (f, true);
    p.bitDepth = 32;
    p.time = range;
    p.endAllowance = {};
    renderQueue.push_back ({ p, std::move (done), "BL1ND" });
    nextRender();
}

void Session::exportStems (const File& folder)
{
    edit->getTransport().stop (false, true);
    int n = 0;
    const int count = tracks().size();
    for (auto* t : tracks())
    {
        ++n;
        auto p = renderParams (folder.getChildFile (String (n).paddedLeft ('0', 2) + " " + File::createLegalFileName (t->getName()) + ".wav"), false);
        const bool last = n == count;
        renderQueue.push_back ({ p, [this, folder, last] (const File&) { if (last && revealExports) folder.revealToUser(); }, "STEM " + t->getName(), t->itemID });
    }
    nextRender();
}

/* Ableton's "bounce to new track": the track as audio on a new track under it, the original muted (nothing lost) */
void Session::bounceInPlace (te::AudioTrack& t)
{
    if (isHardware (t)) { recordExternals ({ &t }); return; }      /* only the synth itself can play it: in real time */
    edit->getTransport().stop (false, true);
    auto f = file.getParentDirectory().getChildFile ("Bounces").getChildFile (File::createLegalFileName (t.getName()) + " " + Time::getCurrentTime().formatted ("%H%M%S") + ".wav");
    auto p = renderParams (f, false);
    const auto id = t.itemID;
    const auto name = t.getName();
    renderQueue.push_back ({ p, [this, id, name] (const File& out) {
        auto* src = dynamic_cast<te::AudioTrack*> (te::findTrackForID (*edit, id));
        if (src == nullptr) { say (name + " was deleted meanwhile - the bounce is in the Bounces folder"); return; }
        auto nt = edit->insertNewAudioTrack (Session::after (*src), nullptr);
        if (nt == nullptr) return;
        nt->setName (name + " AUDIO");
        ensureChannelStrip (nt->pluginList);
        nt->insertWaveClip (name, out, { { te::TimePosition(), te::TimeDuration::fromSeconds (jmax (0.1, te::AudioFile (engine, out).getLength())) }, te::TimeDuration() }, false);
        restoreSolo();
        if (src != nullptr) src->setMute (true);
        changed();
    }, "BOUNCE " + name, id });
    nextRender();
}

/* ---------------------------------------------------------------- controller (Surface.h) --- */
static PropertiesFile& surfaceSettings()
{
    static PropertiesFile f (d4wnHome().getChildFile ("controllers.txt"), {});
    return f;
}

void Session::surfaceOff()
{
    auto& sf = surface::Shared::get();
    if (! sf.active.load()) return;
    /* the Launchkey back to normal when D4WN closes */
    auto& dmo = engine.getDeviceManager();
    for (int oi = 0; oi < dmo.getNumMidiOutDevices(); ++oi)
    {
        auto* o = dmo.getMidiOutDevice (oi);
        if (o == nullptr || ! o->isEnabled()) continue;
        const auto on = o->getName().toLowerCase();
        if ((on.contains ("launchkey mk4") || on.contains ("lkmk4")) && (on.contains ("daw") || on.contains ("midiout2")))
            o->fireMessage (MidiMessage (0x9f, 0x0c, 0x00));
    }
    sf.active = false;
}

void Session::surfaceScan()
{
    surface::Shared::get().passKnobs = surfaceSettings().getBoolValue ("knobsToPlugin", true);
    auto& sf = surface::Shared::get();
    auto& dm = engine.getDeviceManager();
    int np = 0;
    auto* table = surface::profiles (np);
    const surface::Profile* prof = nullptr;
    te::MidiInputDevice *main = nullptr, *daw = nullptr;
    Array<te::MidiInputDevice*> knownMain, knownDaw;   /* every port of a known controller: two Launchkeys both work */
    for (auto& d : dm.getMidiInDevices())
    {
        if (d == nullptr) continue;
        const auto lower = d->getName().toLowerCase();
        const bool isDaw = lower.contains ("daw") || lower.contains ("midiin2");
        if (surface::isVirtualPort (lower.toRawUTF8())) continue;
        bool known = false;
        for (int i = 0; i < np; ++i)
            if (surface::nameMatches (lower.toRawUTF8(), table[i].match))
            {
                known = true;
                if (prof == nullptr) { prof = &table[i]; main = nullptr; daw = nullptr; }   /* a known controller wins over a guessed one */
                if (isDaw) { if (daw == nullptr) daw = d.get(); knownDaw.addIfNotAlreadyThere (d.get()); }
                else { if (main == nullptr) main = d.get(); knownMain.addIfNotAlreadyThere (d.get()); }
            }
        if (! known && prof == nullptr && main == nullptr && surface::looksLikeController (lower.toRawUTF8()) && ! isDaw && ! lower.contains ("osmose"))
            main = d.get();
    }
    surfaceAll.clear();
    for (auto* d : knownMain) surfaceAll.addIfNotAlreadyThere (d->getName());
    if (surfaceAll.isEmpty() && main != nullptr) surfaceAll.add (main->getName());
    if (main == nullptr && daw == nullptr) { if (sf.active.load()) { sf.active = false; surfaceName = {}; placeChordMode(); changed(); } return; }

    {
        /* the extra controllers' ports, kept up to date even when the first one is already set up */
        size_t im = 0, id = 0;
        for (auto* d : knownMain) if (d != main && im < sf.moreMain.size()) sf.moreMain[im++] = (uint32_t) d->getMPESourceID();
        for (auto* d : knownDaw) if (d != daw && id < sf.moreDaw.size()) sf.moreDaw[id++] = (uint32_t) d->getMPESourceID();
        while (im < sf.moreMain.size()) sf.moreMain[im++] = 0;
        while (id < sf.moreDaw.size()) sf.moreDaw[id++] = 0;
        static int lastCount = 0;
        const int count = knownMain.size() + knownDaw.size();
        if (count != lastCount && sf.active.load() && prof != nullptr && prof->handshake == 1)
            Timer::callAfterDelay (700, [this] { launchkeyHandshake(); });   /* a second Launchkey came: DAW mode for it too */
        lastCount = count;
    }
    const String devName = (main != nullptr ? main : daw)->getName();
    if (sf.active.load() && surfaceName.isNotEmpty() && surfaceName.startsWith (prof != nullptr ? String (prof->name) : devName)) return;
    sf.source[0] = main != nullptr ? (uint32_t) main->getMPESourceID() : 0u;
    sf.source[1] = daw != nullptr ? (uint32_t) daw->getMPESourceID() : 0u;
    if (prof != nullptr)
    {
        sf.knobCh = prof->knobCh;
        sf.padCh = prof->padCh;
        for (int i = 0; i < 8; ++i) { sf.knobCC[(size_t) i] = prof->knobCC[i]; sf.knobCC2[(size_t) i] = prof->knobCC2[i] > 0 ? prof->knobCC2[i] : -1; }
        for (int i = 0; i < 16; ++i) sf.padNote[(size_t) i] = prof->padNotes[i];
        sf.learning = false;
        sf.transportCCs = prof->handshake == 1;
        if (prof->handshake == 1)
        {
            launchkeyHandshake();
            /* the port only opens a moment after it is switched on: say it again */
            Timer::callAfterDelay (700, [this] { launchkeyHandshake(); });
            Timer::callAfterDelay (2500, [this] { launchkeyHandshake(); });
        }
        surfaceName = prof->name;
    }
    else
    {
        /* unknown: pads on channel 10, knobs learned by touching them (kept per controller) */
        sf.knobCh = 0;
        sf.padCh = 10;
        for (auto& p : sf.padNote) p = -1;
        for (auto& k : sf.knobCC2) k = -1;
        const auto saved = StringArray::fromTokens (surfaceSettings().getValue ("knobs:" + devName), ",", {});
        int learned = 0;
        const bool off = saved.size() == 1 && saved[0] == "off";      /* forgotten on purpose: not picked up by itself again */
        for (int i = 0; i < 8; ++i) { const bool has = ! off && i < saved.size(); sf.knobCC[(size_t) i] = has ? saved[i].getIntValue() : -1; if (has) ++learned; }
        sf.learning = ! off && learned < 8;
        surfaceName = devName;
    }
    {
        const auto tm = StringArray::fromTokens (surfaceSettings().getValue ("transport:" + surfaceName), ",", {});
        for (int i = 0; i < 4; ++i) sf.transportMap[(size_t) i] = i < tm.size() ? tm[i].getIntValue() : -1;
    }
    sf.active = true;
    focusSig = {};
    placeChordMode();
    say (surfaceName + " found: the pads play the drums, the knobs follow the selected track"
         + (sf.learning.load() ? String (" - turn your knobs once, one after the other, to teach them") : String()));
    changed();
}

/* Launchkey MK4: DAW mode on, encoders to Plugin, pads to Drum (Novation's programmer's reference).
   Sent to its DAW port; if no port says DAW, to every Launchkey port (the names differ between Windows and Mac). */
void Session::launchkeyHandshake()
{
    auto& dm = engine.getDeviceManager();
    Array<te::MidiOutputDevice*> all, daw;
    for (int oi = 0; oi < dm.getNumMidiOutDevices(); ++oi)
        if (auto* o = dm.getMidiOutDevice (oi))
        {
            const auto on = o->getName().toLowerCase();
            if (! (on.contains ("launchkey") || on.contains ("lkmk4"))) continue;
            all.add (o);
            if (on.contains ("daw") || on.contains ("midiout2") || on.contains ("2 (")) daw.add (o);
        }
    auto& to = daw.isEmpty() ? all : daw;
    surface::Shared::get().handshakes.fetch_add (1);
    StringArray names;
    for (auto* o : to)
    {
        if (! o->isEnabled()) o->setEnabled (true);
        o->fireMessage (MidiMessage (0x9f, 0x0c, 0x7f));
        /* the way Bitwig connects to the MK4: SysEx "DAW connect" off then on, for each MK4 model id */
        for (uint8 model : { (uint8) 0x12, (uint8) 0x13, (uint8) 0x14, (uint8) 0x15, (uint8) 0x16 })
        {
            const uint8 off[] = { 0x00, 0x20, 0x29, 0x02, model, 0x02, 0x00 }, on[] = { 0x00, 0x20, 0x29, 0x02, model, 0x02, 0x7f };
            o->fireMessage (MidiMessage::createSysExMessage (off, (int) sizeof (off)));
            o->fireMessage (MidiMessage::createSysExMessage (on, (int) sizeof (on)));
        }
        o->fireMessage (MidiMessage (0xb6, 0x1e, 0x02));
        o->fireMessage (MidiMessage (0xb6, 0x54, 0x01));
        o->fireMessage (MidiMessage (0xb6, 0x1f, 0x01));   /* faders (49 / 61): Volume mode - CC 5-13 on channel 16 */
        names.add (o->getName());
    }
    say (names.isEmpty() ? String ("Launchkey: no MIDI output found to switch on its DAW mode")
                         : "Launchkey: DAW mode sent to " + names.joinIntoString (", "));
}

void Session::teachTransport (int which)
{
    surface::Shared::get().learnTransport = which;
    static const char* n[] = { "", "PLAY", "STOP", "REC", "LOOP" };
    say (String ("Press the button on your controller that should be ") + n[jlimit (0, 4, which)]);
}

/* what was taught about the controller itself: 0 its knobs, 1 - 4 PLAY, STOP, REC, LOOP */
bool Session::controllerTaught (int what) const
{
    auto& sf = surface::Shared::get();
    if (! sf.active.load() || surfaceName.isEmpty()) return false;
    if (what > 0) return what <= 4 && sf.transportMap[(size_t) (what - 1)].load() >= 0;
    const auto v = surfaceSettings().getValue ("knobs:" + surfaceName);
    return v.isNotEmpty() && v != "off";
}

/* as if it had never been taught. -1: all of it. A controller D4WN knows by name gets its own knobs back; with any other the knobs are the plugin's again, and
   D4WN does not pick them up by itself: TEACH or LEARN starts it */
void Session::forgetController (int what)
{
    auto& sf = surface::Shared::get();
    if (surfaceName.isEmpty()) return;
    static const char* n[] = { "Its knobs are", "PLAY is", "STOP is", "REC is", "LOOP is" };
    sf.learnTransport = 0; sf.learnedTransport = 0;
    for (int i = 1; i <= 4; ++i) if (what < 0 || what == i) sf.transportMap[(size_t) (i - 1)] = -1;
    if (what != 0)
    {
        StringArray v; bool any = false;
        for (auto& m : sf.transportMap) { v.add (String (m.load())); any = any || m.load() >= 0; }
        if (any) surfaceSettings().setValue ("transport:" + surfaceName, v.joinIntoString (",")); else surfaceSettings().removeValue ("transport:" + surfaceName);
    }
    if (what <= 0)
    {
        sf.learnCC = -1;
        for (auto& k : sf.knobCC) k = -1;
        for (auto& k : sf.knobCC2) k = -1;
        sf.learning = false;
        int np = 0; const surface::Profile* p = nullptr;
        auto* all = surface::profiles (np);
        for (int i = 0; i < np; ++i) if (surfaceName == all[i].name) p = all + i;
        if (p != nullptr)
        {
            for (int i = 0; i < 8; ++i) { sf.knobCC[(size_t) i] = p->knobCC[i]; sf.knobCC2[(size_t) i] = p->knobCC2[i] > 0 ? p->knobCC2[i] : -1; }
            surfaceSettings().removeValue ("knobs:" + surfaceName);
        }
        else surfaceSettings().setValue ("knobs:" + surfaceName, "off");
    }
    focusSig = {};
    say (what < 0 ? "Everything you taught " + surfaceName + " is forgotten" : String (n[jlimit (0, 4, what)]) + " forgotten");
    changed();
}

void Session::surfaceRelearn()
{
    auto& sf = surface::Shared::get();
    for (auto& k : sf.knobCC) k = -1;
    sf.learning = true;
    surfaceSettings().removeValue ("knobs:" + surfaceName);
    say ("Turn knob 1, then 2, 3 ... up to 8");
}

/* the knobs that matter most on this plugin: cutoff, resonance, envelope, drive ... then whatever comes first */
static Array<te::AutomatableParameter*> bestKnobs (te::Plugin* p, const StringArray& prefer = {})
{
    Array<te::AutomatableParameter*> out;
    if (p == nullptr) return out;
    auto all = p->getAutomatableParameters();
    for (auto& id : prefer)
        for (auto* a : all) if (a->paramID == id && out.size() < 8) out.addIfNotAlreadyThere (a);
    /* word by word, the best one first: a synth has its oscillators before its filter, and "Osc 1 Freq" got the knob that belongs to the cutoff */
    struct Group { StringArray words, not_; };
    static const StringArray noFilter { "osc", "lfo", "mod ", "amt", "amount", "ratio", "type", "mode", "key", "track", "env", " eg", " eq", "eq ", "hpf", "high pass", "highpass", "hp ", "low cut", "fx", "delay", "reverb", "chorus" };
    static const std::vector<Group> groups {
        { { "cutoff", "cut off", "lpf freq", "lp freq", "filter freq", "filter 1 freq", "vcf freq", "flt freq", "frequency", "freq", "filter" }, noFilter }, { { "reso", "emph", "peak" }, { "hpf", "fx" } },
        { { "env amt", "env amount", "eg amt", "eg amount", "env depth", "contour", "env mod", "filter env" }, { "attack", "decay", "sustain", "release", "pitch", "osc", "hpf" } },
        { { "attack" }, {} }, { { "decay" }, { "delay", "reverb" } }, { { "sustain" }, {} }, { { "release" }, {} }, { { "drive", "dist", "satur", "level" }, { "dry level", "wet level" } } };
    for (auto& g : groups)
    {
        te::AutomatableParameter* best = nullptr;
        for (auto& w : g.words)
        {
            for (auto* a : all)
            {
                const auto n = a->getParameterName().toLowerCase(); if (! n.contains (w) || out.contains (a)) continue;
                bool no = false; for (auto& x : g.not_) no = no || n.contains (x); if (! no) { best = a; break; }
            }
            if (best != nullptr) break;
        }
        if (best != nullptr && out.size() < 8) out.add (best);
    }
    for (auto* a : all)
    {
        if (out.size() >= 8) break;
        const auto n = a->getParameterName().toLowerCase();
        if (n.contains ("bypass") || n.contains ("program") || n.contains ("midi cc") || n.startsWith ("cc ") || n.contains ("wet") || n == "dry level" || n.contains ("enabled")) continue;
        out.addIfNotAlreadyThere (a);
    }
    return out;
}

Array<te::AutomatableParameter*> Session::mainKnobs (te::Plugin* p) { return bestKnobs (p); }

String Session::midiDeviceName (uint32 source) const
{
    for (auto& d : engine.getDeviceManager().getMidiInDevices())
        if (d != nullptr && (uint32) d->getMPESourceID() == source) return d->getName();
    return "?";
}

PropertiesFile& Session::controllerSettings() { return surfaceSettings(); }

void Session::surfaceTick()
{
    mixTick();
    surface::Shared::get().autoWrite = edit != nullptr && edit->getAutomationRecordManager().isWritingAutomation();
    syncAutomationMode();
    if (const int lt = surface::Shared::get().learnedTransport.exchange (0); lt > 0)
    {
        auto& sf1 = surface::Shared::get();
        StringArray v;
        for (auto& m : sf1.transportMap) v.add (String (m.load()));
        surfaceSettings().setValue ("transport:" + surfaceName, v.joinIntoString (","));
        static const char* n[] = { "", "PLAY", "STOP", "REC", "LOOP" };
        say (String (n[lt]) + " learned" + (lt < 4 ? String (" - next: teach ") + n[lt + 1] + " in SETUP, or done" : String()));
    }
    {
        /* Launchkey 49 / 61 faders: 1-8 the first eight tracks' volume (as in the mixer), 9 the master */
        auto& sfF = surface::Shared::get();
        const auto ts = tracks();
        for (int i = 0; i < 9; ++i)
            if (const int v = sfF.faderValue[(size_t) i].exchange (-1); v >= 0)
            {
                te::VolumeAndPanPlugin* vp = nullptr;
                if (i == 8) vp = edit->getMasterVolumePlugin().get();
                else if (i < ts.size()) vp = ts[i]->getVolumePlugin();
                if (vp != nullptr) vp->setSliderPos ((float) v / 127.0f);
            }
    }
    if (const int tcmd = surface::Shared::get().transport.exchange (0); tcmd != 0)
    {
        auto& tr = edit->getTransport();
        if (tcmd == 1) { if (tr.isPlaying()) { stopPlay (onPlayMode()); paused = onPlayMode() >= 0; } else startPlay(); }   /* PLAY is also STOP (Launchkey Mini has no STOP) */
        else if (tcmd == 2) stop();
        else if (tcmd == 3) toggleRecord();
        else if (tcmd == 4) tr.looping = ! tr.looping.get();
        else if (tcmd == 5) say (captureMidi());                                   /* Launchkey CAPTURE MIDI */
        else if (tcmd == 6)                                                       /* QUANTISE: the selection, else the last take */
        {
            if (! selectedClips().isEmpty()) quantizeClips (autoQuantizeGrid());
            else quantizeLastTake (autoQuantizeGrid());
        }
        else if (tcmd == 7) { edit->clickTrackEnabled = ! edit->clickTrackEnabled.get(); say (edit->clickTrackEnabled.get() ? "CLICK on" : "CLICK off"); }
        else if (tcmd == 8) { auto& um = edit->getUndoManager(); if (um.canUndo()) { stepBack(); say ("UNDO"); } }
        changed();
    }
    if (midiMonitor)
    {
        auto& sf0 = surface::Shared::get();
        if (const int n = sf0.monCount.load(); n != monShown)
        {
            monShown = n;
            const int m = sf0.monMsg.load(), st = (m >> 16) & 0xff, d1 = (m >> 8) & 0xff, d2 = m & 0xff;
            const int type = st & 0xf0, ch = (st & 0x0f) + 1;
            String what = type == 0x90 ? (d2 > 0 ? "NOTE ON " : "NOTE OFF ") + String (d1) + "  vel " + String (d2)
                        : type == 0x80 ? "NOTE OFF " + String (d1)
                        : type == 0xb0 ? "CC " + String (d1) + " = " + String (d2)
                        : type == 0xe0 ? "PITCH " + String ((d2 << 7) | d1)
                        : type == 0xd0 ? "PRESSURE " + String (d1)
                        : String::toHexString (st);
            say ("MIDI IN  " + midiDeviceName (sf0.monSrc.load()) + "   ch " + String (ch) + "   " + what);
        }
    }
    if (renderHandle != nullptr)
        say (renderLabel + "  " + String (roundToInt (renderHandle->getProgress() * 100)) + " %" + (renderQueue.empty() ? String() : "  (" + String ((int) renderQueue.size()) + " more)"));
    auto& sf = surface::Shared::get();
    if (! sf.active.load()) return;
    /* learning an unknown controller's knobs */
    if (const int cc = sf.learnCC.exchange (-1); cc >= 0 && sf.learning.load())
    {
        int free = -1;
        bool known = false;
        for (int i = 0; i < 8; ++i) { known = known || sf.knobCC[(size_t) i].load() == cc; if (free < 0 && sf.knobCC[(size_t) i].load() < 0) free = i; }
        if (! known && free >= 0)
        {
            sf.knobCC[(size_t) free] = cc;
            StringArray ids;
            for (auto& k : sf.knobCC) if (k.load() >= 0) ids.add (String (k.load()));
            surfaceSettings().setValue ("knobs:" + surfaceName, ids.joinIntoString (","));
            if (free == 7) sf.learning = false;
            say ("Knob " + String (free + 1) + " learned" + (free < 7 ? " - now the next one" : " - all 8 knobs are ready"));
        }
    }
    /* what the knobs and pads mean right now: the selected track */
    auto* t = selectedTrack();
    const bool beat = t != nullptr && t == beatTrack();
    te::Plugin* inst = beat ? beatInstrument() : nullptr;
    if (! beat && t != nullptr)
        for (auto* p : t->pluginList.getPlugins())
            if (! isHiddenPlugin (*p) && p->getAutomatableParameters().size() > 0 && dynamic_cast<te::VolumeAndPanPlugin*> (p) == nullptr) { inst = p; break; }
    const int lp = sf.lastPad.load();
    StringArray prefer;
    if (beat && linked() && isPositiveAndBelow (lp, (int) link.size())) prefer = link[(size_t) lp].params;
    const String sig = (t != nullptr ? t->itemID.toString() : String()) + "|" + (inst != nullptr ? inst->itemID.toString() : String()) + "|" + String (beat ? lp : -1);
    if (sig != focusSig)
    {
        focusSig = sig;
        focusKnobs.clear();
        for (auto* a : bestKnobs (inst, prefer)) focusKnobs.add (a);
        /* knobs taught with LEARN win over D4WN's own pick (any plugin on the track) */
        for (auto& f : sf.taught) f = false;
        if (t != nullptr)
            for (int i = 0; i < 8; ++i)
            {
                const auto taught = StringArray::fromTokens (t->state.getProperty ("d4wnKnob" + String (i)).toString(), "|", {});
                if (taught.size() != 2) continue;
                sf.taught[(size_t) i] = true;
                for (auto* p : t->pluginList.getPlugins())
                    if (p->itemID.toString() == taught[0])
                        for (auto* a : p->getAutomatableParameters())
                            if (a->paramID == taught[1])
                            {
                                focusKnobs.removeObject (a);
                                while (focusKnobs.size() <= i) focusKnobs.add (nullptr);
                                focusKnobs.set (i, a);
                            }
            }
        /* 4AM: what was taught on one 4AM goes for every one of them, in every song (a knob taught on this track wins) */
        FourAmPlugin* fa = nullptr;
        if (t != nullptr && ! beat) for (auto* p : t->pluginList.getPlugins()) if (fa == nullptr) fa = dynamic_cast<FourAmPlugin*> (p);
        if (fa != nullptr)
            for (int i = 0; i < 8; ++i)
            {
                const auto id = surfaceSettings().getValue ("4amKnob" + String (i));
                if (id.isEmpty() || sf.taught[(size_t) i].load()) continue;
                if (auto a = fa->getAutomatableParameterByID (id); a != nullptr)
                {
                    bool elsewhere = false;
                    for (int k = 0; k < 8; ++k) elsewhere = elsewhere || t->state.getProperty ("d4wnKnob" + String (k)).toString() == fa->itemID.toString() + "|" + id;
                    if (elsewhere) continue;
                    if (const int had = focusKnobs.indexOf (a.get()); had >= 0) focusKnobs.set (had, nullptr);
                    while (focusKnobs.size() <= i) focusKnobs.add (nullptr);
                    focusKnobs.set (i, a.get());
                    sf.taught[(size_t) i] = true;
                }
            }
        for (auto& p : pickedUp) p = false;
        if (grabNow >= 0) { pickedUp[(size_t) grabNow] = true; grabNow = -1; }
        /* the pads: the drum machine's voices in order, or notes from C1 on a synth */
        auto* sc = beat ? stepClip() : nullptr;
        for (int i = 0; i < 16; ++i)
        {
            int n = 36 + i;
            if (beat && linked() && i < (int) link.size()) n = link[(size_t) i].note;
            else if (sc != nullptr && i < sc->getChannels().size()) n = sc->getChannels()[i]->noteNumber.get();
            sf.padTarget[(size_t) i] = n;
        }
        StringArray names;
        for (auto* a : focusKnobs) names.add (a != nullptr ? a->getParameterName().toUpperCase().substring (0, 12) : String ("-"));
        if (! names.isEmpty() && ! sf.passKnobs.load())
            say ("KNOBS " + (inst != nullptr ? inst->getName() : String()) + (beat && linked() && isPositiveAndBelow (lp, (int) link.size()) ? " " + link[(size_t) lp].name : String())
                 + ": " + names.joinIntoString ("  "));
    }
    /* knobs of a plugin that was deleted meanwhile */
    for (int i = 0; i < focusKnobs.size(); ++i) if (focusKnobs[i] != nullptr && focusKnobs[i]->getPlugin() == nullptr) focusKnobs.set (i, nullptr);
    /* LEARN: which plugin knob moved (on screen), which controller knob turned - in either order */
    if (knobLearn)
    {
        learnSnap.erase (std::remove_if (learnSnap.begin(), learnSnap.end(), [] (auto& k) { return k.first->getPlugin() == nullptr; }), learnSnap.end());
        if (learnParam != nullptr && learnParam->getPlugin() == nullptr) learnParam = nullptr;
        if (learnParam == nullptr)
        {
            float best = 0.02f;
            for (auto& [a, v] : learnSnap)
                if (std::abs (a->getCurrentNormalisedValue() - v) > best) { best = std::abs (a->getCurrentNormalisedValue() - v); learnParam = a; }
        }
        for (int i = 0; i < 8 && learnSlot < 0; ++i)
            if (sf.knobValue[(size_t) i].exchange (-1) >= 0) learnSlot = i;
        if (learnParam != nullptr && learnSlot >= 0 && t != nullptr)
        {
            for (int i = 0; i < 8; ++i)   /* one knob, one place */
                if (t->state.getProperty ("d4wnKnob" + String (i)).toString().endsWith ("|" + learnParam->paramID)) t->state.removeProperty ("d4wnKnob" + String (i), nullptr);
            t->state.setProperty ("d4wnKnob" + String (learnSlot), learnParam->getPlugin()->itemID.toString() + "|" + learnParam->paramID, nullptr);
            if (dynamic_cast<FourAmPlugin*> (learnParam->getPlugin()) != nullptr)
            {
                for (int i = 0; i < 8; ++i) if (surfaceSettings().getValue ("4amKnob" + String (i)) == learnParam->paramID) surfaceSettings().removeValue ("4amKnob" + String (i));
                surfaceSettings().setValue ("4amKnob" + String (learnSlot), learnParam->paramID);
                t->state.removeProperty ("d4wnKnob" + String (learnSlot), nullptr);   /* (kept once, for all of them) */
            }
            say ("LEARNED: controller knob " + String (learnSlot + 1) + " turns " + learnParam->getParameterName().toUpperCase());
            knobLearn = false;
            sf.grabKnobs = false;
            learnSnap.clear();
            focusSig = {};
            grabNow = learnSlot;
        }
        else
            say (learnParam == nullptr ? String ("LEARN: move the knob in the plugin (with the mouse), then turn a knob on your controller")
                                       : "LEARN: " + learnParam->getParameterName().toUpperCase() + " - now turn a knob on your controller");
        return;
    }
    /* turned knobs: with pick-up, so a knob far away from the sound's value does not jump it */
    for (int i = 0; i < 8; ++i)
    {
        const int v = sf.knobValue[(size_t) i].exchange (-1);
        if (v < 0 || i >= focusKnobs.size() || focusKnobs[i] == nullptr) continue;
        auto a = focusKnobs[i];
        const float want = (float) v / 127.0f, now = a->getCurrentNormalisedValue();
        auto& last = lastKnob[(size_t) i];
        if (! pickedUp[(size_t) i])
        {
            const bool crossed = last >= 0 && ((last <= now && want >= now) || (last >= now && want <= now));
            if (std::abs (want - now) < 0.04f || crossed) pickedUp[(size_t) i] = true;
            last = want;
            if (! pickedUp[(size_t) i]) { say (a->getParameterName().toUpperCase() + ": turn to " + String (roundToInt (now * 100)) + " % to pick it up"); continue; }
        }
        last = want;
        a->setNormalisedParameter (want, sendNotification);
        say (a->getParameterName().toUpperCase() + "  " + a->getCurrentValueAsString());
    }
}

/* the live keyboards' ids (only their notes are changed or caught) and the input plugin where it is needed */
void Session::refreshLiveInputs()
{
    auto& sh = chordmode::Shared::get();
    size_t k = 0;
    for (auto& d : engine.getDeviceManager().getMidiInDevices())
        if (d != nullptr && k < sh.liveIds.size()) sh.liveIds[k++] = d->getMPESourceID();
    while (k < sh.liveIds.size()) sh.liveIds[k++] = 0;
    size_t j = 0;
    for (auto& d : engine.getDeviceManager().getMidiInDevices())
        if (d != nullptr && isDawPort (d->getName()) && j < sh.dawIds.size()) sh.dawIds[j++] = d->getMPESourceID();
    while (j < sh.dawIds.size()) sh.dawIds[j++] = 0;
    surfaceScan();
    mixScan();
    placeChordMode();
    changed();
}

void Session::placeChordMode()
{
    auto& sh = chordmode::Shared::get();
    bool anyMap = false;
    for (auto& m : sh.padMap) anyMap = anyMap || m.load() != 0;
    const bool on = chordModeOn() || anyMap || sh.needed.load();
    auto* sel = selectedTrack();
    for (auto* t : tracks())
    {
        ChordModePlugin* cm = nullptr;
        for (auto* p : t->pluginList.getPlugins()) if (auto* c = dynamic_cast<ChordModePlugin*> (p)) cm = c;
        /* always on the selected playable track: the controller, the MIDI monitor and CHORD MODE all live in it */
        ignoreUnused (on);
        const bool want = t == sel && (isInstrumentTrack (*t) || t == beatTrack() || surface::Shared::get().clipPads.load());   /* (clip pads: on an audio track, too) */
        if (want && cm == nullptr)
        {
            if (auto p = edit->getPluginCache().createNewPlugin (ChordModePlugin::xmlTypeName, {}))
            {
                t->pluginList.insertPlugin (p, 0, nullptr);
                cm = dynamic_cast<ChordModePlugin*> (p.get());
            }
        }
        else if (! want && cm != nullptr) { cm->deleteFromParent(); cm = nullptr; }
        /* it must stay first: behind an instrument it would never see the keys, pads and transport */
        if (cm != nullptr && t->pluginList.indexOf (cm) > 0)
        {
            te::Plugin::Ptr keep (cm);
            cm->removeFromParent();
            t->pluginList.insertPlugin (keep, 0, nullptr);
        }
        if (cm != nullptr) cm->chordsHere = t != beatTrack();
    }
}

/* a chord pressed while recording: it starts on the beat it was pressed on, the one before ends there */
void Session::recordChordPress (int slot)
{
    auto& tr = edit->getTransport();
    if (! tr.isRecording()) return;
    const auto& set = chordmode::Shared::get().set();
    const double b = std::round (beatsNow());
    auto cs = chords();
    for (int i = cs.size(); --i >= 0;)
        if (cs[i].start >= b - 1.0e-6) cs.remove (i);                  /* recorded over */
        else if (cs[i].start + cs[i].len > b) cs.getReference (i).len = b - cs[i].start;
    cs.add ({ b, 4.0, set.chords[(size_t) slot].root, set.chords[(size_t) slot].quality });
    setChords (cs);
}

void Session::chordTakeStart()
{
    chordNotesBefore.clear();
    for (auto* t : tracks()) for (auto* c : t->getClips())
        if (auto* m = dynamic_cast<te::MidiClip*> (c)) for (auto* n : m->getSequence().getNotes()) chordNotesBefore.push_back (n);
    std::sort (chordNotesBefore.begin(), chordNotesBefore.end());
    chordTakeSlot = chordmode::Shared::get().current.load();
    chordTakeOn = chordModeOn();
}

void Session::chordTakeDone()
{
    if (edit == nullptr || ! (chordTakeOn || chordModeOn())) return;
    auto& sh = chordmode::Shared::get();
    auto* um = &edit->getUndoManager();
    bool any = false;
    for (auto* t : tracks())
    {
        bool here = false;   /* the track whose keys were chords (BEAT's own stay drums) */
        for (auto* p : t->pluginList.getPlugins()) if (auto* cm = dynamic_cast<ChordModePlugin*> (p)) here = cm->chordsHere;
        if (! here) continue;
        for (auto* c : t->getClips())
            if (auto* m = dynamic_cast<te::MidiClip*> (c))
            {
                std::vector<chordmode::Note> in;
                Array<te::MidiNote*> keys;
                for (auto* n : m->getSequence().getNotes())
                    if (! std::binary_search (chordNotesBefore.begin(), chordNotesBefore.end(), (const void*) n))
                    {
                        in.push_back ({ n->getStartBeat().inBeats(), n->getLengthBeats().inBeats(), n->getNoteNumber(), n->getVelocity() });
                        keys.add (n);
                    }
                if (in.empty()) continue;
                const bool all = keys.size() == m->getSequence().getNumNotes();
                for (auto* n : keys) m->getSequence().removeNote (*n, um);
                for (auto& n : chordmode::renderTake (in, sh.set(), sh.split.load(), sh.followMode.load(), sh.centre.load(), sh.wide.load(), sh.bass.load(), chordTakeSlot))
                    m->getSequence().addNote (n.note, te::BeatPosition::fromBeats (n.start), te::BeatDuration::fromBeats (n.len), n.vel, 0, um);
                if (all) m->setName ("Chords");
                any = true;
            }
    }
    const bool was = chordTakeOn;
    chordTakeStart();      /* the next round begins here */
    chordTakeOn = was;
    if (any) changed();
}

/* ------------------------------------------------------------------------------------ LIVE --- */
PerformPlugin* Session::perform()
{
    auto& list = edit->getMasterPluginList();
    for (auto* p : list.getPlugins()) if (auto* pf = dynamic_cast<PerformPlugin*> (p)) return pf;
    if (auto p = edit->getPluginCache().createNewPlugin (PerformPlugin::xmlTypeName, {}))
    {
        int at = list.size();
        for (int i = 0; i < list.size(); ++i)
            if (isMasteringPlugin (*list[i]) || dynamic_cast<SafetyPlugin*> (list[i]) != nullptr) { at = i; break; }
        list.insertPlugin (p, at, nullptr);
        return dynamic_cast<PerformPlugin*> (p.get());
    }
    return nullptr;
}

Session::Mix Session::currentMix() const
{
    Mix m;
    for (auto* t : tracks())
    {
        auto* v = t->getVolumePlugin();
        m.db.add (v != nullptr ? v->getVolumeDb() : 0.0f);
        m.pan.add (v != nullptr ? v->getPan() : 0.0f);
        m.sendA.add (sendLevel (*t, 0));
        m.sendB.add (sendLevel (*t, 1));
    }
    return m;
}

void Session::applyMix (const Mix& a, const Mix& b, float t)
{
    auto ts = tracks();
    for (int i = 0; i < ts.size(); ++i)
    {
        if (i >= a.db.size() || i >= b.db.size()) break;
        if (auto* v = ts[i]->getVolumePlugin())
        {
            /* in gain, so a fade to silence sounds like a fade */
            const float ga = Decibels::decibelsToGain (a.db[i], -100.0f), gb = Decibels::decibelsToGain (b.db[i], -100.0f);
            v->setVolumeDb (Decibels::gainToDecibels (ga + (gb - ga) * t, -100.0f));
            v->setPan (a.pan[i] + (b.pan[i] - a.pan[i]) * t);
        }
        if (std::abs (a.sendA[i] - b.sendA[i]) > 1.0e-4f || a.sendA[i] > 0) setSendLevel (*ts[i], 0, a.sendA[i] + (b.sendA[i] - a.sendA[i]) * t);
        if (std::abs (a.sendB[i] - b.sendB[i]) > 1.0e-4f || a.sendB[i] > 0) setSendLevel (*ts[i], 1, a.sendB[i] + (b.sendB[i] - a.sendB[i]) * t);
    }
}

static const Identifier scenesID ("D4WN_SCENES");
static ValueTree sceneTree (te::Edit& e, int scene, bool create)
{
    auto all = create ? e.state.getOrCreateChildWithName (scenesID, nullptr) : e.state.getChildWithName (scenesID);
    for (auto c : all) if ((int) c["n"] == scene) return c;
    if (! create) return {};
    ValueTree c ("SCENE");
    c.setProperty ("n", scene, nullptr);
    all.appendChild (c, nullptr);
    return c;
}

void Session::storeSceneMix (int scene)
{
    auto m = currentMix();
    auto v = sceneTree (*edit, scene, true);
    StringArray parts;
    for (int i = 0; i < m.db.size(); ++i) parts.add (String (m.db[i], 2) + "," + String (m.pan[i], 3) + "," + String (m.sendA[i], 3) + "," + String (m.sendB[i], 3));
    v.setProperty ("mix", parts.joinIntoString (";"), &edit->getUndoManager());
    changed();
}

std::optional<Session::Mix> Session::sceneMix (int scene) const
{
    auto v = sceneTree (*edit, scene, false);
    if (! v.isValid() || ! v.hasProperty ("mix")) return std::nullopt;
    Mix m;
    for (auto& p : StringArray::fromTokens (v["mix"].toString(), ";", ""))
    {
        auto f = StringArray::fromTokens (p, ",", "");
        m.db.add (f[0].getFloatValue()); m.pan.add (f[1].getFloatValue()); m.sendA.add (f[2].getFloatValue()); m.sendB.add (f[3].getFloatValue());
    }
    const int n = tracks().size();   /* tracks added since: as they are now */
    auto cur = currentMix();
    for (int i = m.db.size(); i < n; ++i) { m.db.add (cur.db[i]); m.pan.add (cur.pan[i]); m.sendA.add (cur.sendA[i]); m.sendB.add (cur.sendB[i]); }
    return m;
}

Session::SceneFlow Session::sceneFlow (int scene) const
{
    auto v = sceneTree (*edit, scene, false);
    return v.isValid() ? SceneFlow { (int) v.getProperty ("bars", 0), (int) v.getProperty ("then", -1) } : SceneFlow {};
}

void Session::setSceneFlow (int scene, SceneFlow f)
{
    auto v = sceneTree (*edit, scene, true);
    v.setProperty ("bars", f.bars, &edit->getUndoManager());
    v.setProperty ("then", f.then, &edit->getUndoManager());
    changed();
}

void Session::storeSceneChords (int scene)
{
    sceneTree (*edit, scene, true).setProperty ("chords", String (chordmode::setToLine (chordmode::Shared::get().set())), &edit->getUndoManager());
    changed();
}

bool Session::sceneHasChords (int scene) const { auto v = sceneTree (*edit, scene, false); return v.isValid() && v.hasProperty ("chords"); }

void Session::recallSceneChords (int scene)
{
    auto v = sceneTree (*edit, scene, false);
    if (! v.isValid() || ! v.hasProperty ("chords")) return;
    chordmode::Set st;
    if (chordmode::lineToSet (v["chords"].toString().toStdString(), st)) { chordmode::Shared::get().setSet (st); changed(); }
}

void Session::startPerformance() { perfOn = true; perfLog.clear(); changed(); }

void Session::logSceneLaunch (int scene, double beat) { if (perfOn) perfLog.add ({ beat, scene }); }

/* every scene played becomes its stretch of the song: its clips (looped) on the timeline, an arranger section
   on top, then the tracks play the arrangement again */
void Session::finishPerformance (int numScenes)
{
    perfOn = false;
    if (perfLog.isEmpty()) { changed(); return; }
    const double end = bars::ceilTo (*edit, beatsNow());
    auto& ts = edit->tempoSequence;
    auto secs = sections();
    for (auto* c : secs) c->removeFromParent();
    for (int i = 0; i < perfLog.size(); ++i)
    {
        const double a = perfLog[i].first, b = i + 1 < perfLog.size() ? perfLog[i + 1].first : jmax (bars::after (*edit, a, 1), end);
        const int sc = perfLog[i].second;
        if (b <= a || ! isPositiveAndBelow (sc, numScenes)) continue;
        const te::TimeRange range (ts.toTime (te::BeatPosition::fromBeats (a)), ts.toTime (te::BeatPosition::fromBeats (b)));
        for (auto* t : tracks())
        {
            auto& list = t->getClipSlotList();
            list.ensureNumberOfSlots (numScenes);
            auto* slotClip = list.getClipSlots()[sc] != nullptr ? list.getClipSlots()[sc]->getClip() : nullptr;
            if (slotClip == nullptr) continue;
            slotClip->flushStateToValueTree();
            const double len = jmax (0.25, slotClip->getLengthInBeats().inBeats());
            auto state = slotClip->state.createCopy();
            if (auto* c = te::insertClipWithState (*t, state, slotClip->getName(), slotClip->type, { range, te::TimeDuration() }, te::DeleteExistingClips::yes, false))
                if (auto* mc = dynamic_cast<te::MidiClip*> (c)) mc->setLoopRangeBeats ({ te::BeatPosition(), te::BeatPosition::fromBeats (len) });
        }
        edit->ensureArrangerTrack();
        if (auto* at = edit->getArrangerTrack())
            if (auto* sec = at->insertNewClip (te::TrackItem::Type::arranger, "SCENE " + String (sc + 1), range, nullptr))
                sec->setColour (theme::trackColour (sc + 3));
    }
    for (auto* t : tracks()) t->playSlotClips = false;
    perfLog.clear();
    changed();
}

/* MUTATE: a little different, still the same idea - a few notes move by a step, some jump an octave, velocities
   breathe, now and then one drops out; on a beat a few steps flip */
bool Session::clipFits (te::Clip& c, te::AudioTrack& t)
{
    if (dynamic_cast<te::StepClip*> (&c) != nullptr) return isRack (t);
    if (dynamic_cast<te::MidiClip*> (&c) != nullptr) return ! isRack (t) && isInstrumentTrack (t);
    return ! isRack (t) && ! isInstrumentTrack (t);
}

te::Clip* Session::copyClipTo (te::Clip& src, te::ClipOwner& dst, double beat)
{
    src.flushStateToValueTree();
    const auto pos = src.getPosition();
    const auto at = edit->tempoSequence.toTime (te::BeatPosition::fromBeats (jmax (0.0, beat)));
    return te::insertClipWithState (dst, src.state.createCopy(), src.getName(), src.type,
                                    { te::TimeRange (at, pos.getLength()), pos.getOffset() }, te::DeleteExistingClips::no, false);
}

double Session::slotsToArrangement (const Array<te::Clip*>& src, double fromBeat)
{
    auto& ts = edit->tempoSequence;
    double longest = 0; Array<te::AudioTrack*> on;
    for (auto* c : src) if (auto* t = dynamic_cast<te::AudioTrack*> (c->getTrack())) { longest = jmax (longest, c->getLengthInBeats().inBeats()); on.add (t); }
    if (on.isEmpty() || longest <= 0) return -1.0;
    double at = bars::ceilTo (*edit, jmax (0.0, fromBeat));
    for (bool moved = true; moved;)
    {
        moved = false;
        for (auto* t : on) for (auto* c : t->getClips())
            if (const double a = ts.toBeats (c->getPosition().getStart()).inBeats(), b = ts.toBeats (c->getPosition().getEnd()).inBeats(); a < at + longest - 1.0e-4 && b > at + 1.0e-4) { at = bars::ceilTo (*edit, b); moved = true; }
    }
    edit->getUndoManager().beginNewTransaction ("LIVE into the arrangement");
    const auto time = [&ts] (double b) { return ts.toTime (te::BeatPosition::fromBeats (b)); };
    int n = 0;
    for (int i = 0; i < src.size(); ++i)
    {
        auto* c = src[i]; auto* t = dynamic_cast<te::AudioTrack*> (c->getTrack());
        if (t == nullptr) continue;
        const double len = c->getLengthInBeats().inBeats();
        /* a scene: the shorter loops go round until the longest one is over, as LIVE plays them */
        if (c->isLooping())
        {
            if (auto* made = copyClipTo (*c, *t, at)) { made->setLength (time (at + longest) - time (at), true); ++n; }
        }
        else for (double b = at; b < at + longest - 0.01 && len > 0.01; b += len)
            if (auto* made = copyClipTo (*c, *t, b)) { if (b + len > at + longest + 0.01) made->setLength (time (at + longest) - time (b), true); if (b == at) ++n; }
    }
    if (n == 0) return -1.0;
    say ("IN THE ARRANGEMENT: " + (n == 1 ? src.getFirst()->getName() : String (n) + " clips") + " at bar " + String (bars::at (*edit, at).index + 1) + " (TRACK, F1)");
    changed();
    return at;
}

void Session::toLaunchkey (const MidiMessage& m)
{
    auto& dm = engine.getDeviceManager();
    for (int oi = 0; oi < dm.getNumMidiOutDevices(); ++oi)
        if (auto* o = dm.getMidiOutDevice (oi); o != nullptr && o->isEnabled())
        {
            const auto on = o->getName().toLowerCase();
            if ((on.contains ("launchkey") || on.contains ("lkmk4")) && (on.contains ("daw") || on.contains ("midiout2") || on.contains ("2 ("))) o->fireMessage (m);
        }
}

int Session::clipsToSlots()
{
    int n = 0, firstScene = -1;
    for (auto* src : selectedClips())
    {
        auto* t = dynamic_cast<te::AudioTrack*> (src->getTrack());
        if (t == nullptr || src->getClipSlot() != nullptr) continue;   /* only arrangement clips */
        auto& list = t->getClipSlotList();
        int scene = 0;
        while (scene < list.getClipSlots().size() && list.getClipSlots()[scene] != nullptr && list.getClipSlots()[scene]->getClip() != nullptr) ++scene;
        list.ensureNumberOfSlots (scene + 1);
        auto* sl = list.getClipSlots()[scene];
        if (sl == nullptr) continue;
        if (copyClipTo (*src, *sl, 0.0) != nullptr)
        {
            ++n;
            if (firstScene < 0) firstScene = scene;
        }
    }
    if (n > 0) { say (n == 1 ? "IN THE LIVE SLOTS: scene " + String (firstScene + 1) : String (n) + " clips are in the live slots"); changed(); }
    else say ("LIVE SLOTS: select clips in the arrangement first");
    return n;
}

te::Clip* Session::mutateClip (te::Clip& src, int intoScene)
{
    auto* t = dynamic_cast<te::AudioTrack*> (src.getTrack());
    if (t == nullptr) return nullptr;
    auto& list = t->getClipSlotList();
    list.ensureNumberOfSlots (intoScene + 1);
    auto* sl = list.getClipSlots()[intoScene];
    if (sl == nullptr || sl->getClip() != nullptr) return nullptr;
    src.flushStateToValueTree();
    auto* c = te::insertClipWithState (*sl, src.state.createCopy(), src.getName() + " *", src.type,
                                       { te::TimeRange (te::TimePosition(), src.getPosition().getLength()), te::TimeDuration() }, te::DeleteExistingClips::no, false);
    auto& rnd = Random::getSystemRandom();
    if (auto* mc = dynamic_cast<te::MidiClip*> (c))
    {
        auto& seq = mc->getSequence();
        const double len = mc->getLengthInBeats().inBeats();
        Array<te::MidiNote*> notes;
        for (auto* n : seq.getNotes()) notes.add (n);
        for (auto* n : notes)
        {
            const float r = rnd.nextFloat();
            if (r < 0.12f && notes.size() > 3) { seq.removeNote (*n, nullptr); continue; }
            if (r < 0.30f)
            {
                const double st = jlimit (0.0, len - 0.25, n->getStartBeat().inBeats() + (rnd.nextBool() ? 0.25 : -0.25));
                n->setStartAndLength (te::BeatPosition::fromBeats (st), n->getLengthBeats(), nullptr);
            }
            else if (r < 0.42f) n->setNoteNumber (jlimit (0, 127, n->getNoteNumber() + (rnd.nextBool() ? 12 : -12)), nullptr);
            n->setVelocity (jlimit (30, 127, n->getVelocity() + rnd.nextInt ({ -18, 19 })), nullptr);
        }
    }
    else if (auto* sc = dynamic_cast<te::StepClip*> (c))
    {
        auto p = sc->getPattern (0);
        const int steps = p.getNumNotes(), chans = sc->getChannels().size();
        for (int k = 0; k < jmax (2, steps / 8); ++k)
        {
            const int ch = rnd.nextInt (jmax (1, chans)), st = rnd.nextInt (jmax (1, steps));
            p.setNote (ch, st, ! p.getNote (ch, st));
        }
    }
    changed();
    return c;
}

GatePlugin* Session::gateOf (te::AudioTrack* t) const
{
    if (t == nullptr) return nullptr;
    for (auto* p : t->pluginList.getPlugins()) if (auto* g = dynamic_cast<GatePlugin*> (p)) return g;
    return nullptr;
}

/* first in the chain, before the EQ and the compressor; off until switched on */
PrePlugin* Session::preOf (te::AudioTrack* t) const
{
    if (t == nullptr) return nullptr;
    for (auto* p : t->pluginList.getPlugins()) if (auto* g = dynamic_cast<PrePlugin*> (p)) return g;
    return nullptr;
}

/* right after the instrument (or what brings the sound in), before everything that shapes it */
PrePlugin* Session::ensurePre (te::AudioTrack& t)
{
    if (auto* g = preOf (&t)) return g;
    int at = 0;
    auto& l = t.pluginList;
    for (int i = 0; i < l.size(); ++i)
        if (l[i]->isSynth() || dynamic_cast<te::SamplerPlugin*> (l[i]) != nullptr || dynamic_cast<KitPlugin*> (l[i]) != nullptr || dynamic_cast<te::AuxReturnPlugin*> (l[i]) != nullptr
            || dynamic_cast<te::InsertPlugin*> (l[i]) != nullptr      /* (an external synth: its sound comes in there) */
            || dynamic_cast<ChordModePlugin*> (l[i]) != nullptr || dynamic_cast<NoteFxPlugin*> (l[i]) != nullptr) at = i + 1;
    if (auto p = edit->getPluginCache().createNewPlugin (PrePlugin::xmlTypeName, {}))
    {
        p->state.setProperty (stripID, true, nullptr);
        l.insertPlugin (p, at, nullptr);
        return dynamic_cast<PrePlugin*> (p.get());
    }
    return nullptr;
}

GatePlugin* Session::ensureGate (te::AudioTrack& t)
{
    if (auto* g = gateOf (&t)) return g;
    if (auto p = edit->getPluginCache().createNewPlugin (GatePlugin::xmlTypeName, {}))
    {
        p->setEnabled (false);
        t.pluginList.insertPlugin (p, 0, nullptr);
        return dynamic_cast<GatePlugin*> (p.get());
    }
    return nullptr;
}

PumpPlugin* Session::pumpOf (te::AudioTrack* t) const
{
    if (t == nullptr) return nullptr;
    for (auto* p : t->pluginList.getPlugins()) if (auto* g = dynamic_cast<PumpPlugin*> (p)) return g;
    return nullptr;
}

/* after the instrument and the strip effects, right before volume/pan, so a reverb tail pumps too */
PumpPlugin* Session::ensurePump (te::AudioTrack& t)
{
    if (auto* g = pumpOf (&t)) return g;
    if (auto p = edit->getPluginCache().createNewPlugin (PumpPlugin::xmlTypeName, {}))
    {
        p->setEnabled (false);
        int at = t.pluginList.size();
        for (int i = 0; i < t.pluginList.size(); ++i)
            if (dynamic_cast<te::VolumeAndPanPlugin*> (t.pluginList[i]) != nullptr || dynamic_cast<VcaGainPlugin*> (t.pluginList[i]) != nullptr) { at = i; break; }
        t.pluginList.insertPlugin (p, at, nullptr);
        return dynamic_cast<PumpPlugin*> (p.get());
    }
    return nullptr;
}

void Session::pushKeys()
{
    feedVoices();
    auto* sc = stepClip();
    for (auto* t : te::getAudioTracks (*edit))
    {
        auto* g = pumpOf (t);
        if (g == nullptr || g->getSource() == PumpPlugin::tempo) continue;
        Array<double> offs;
        if (sc == nullptr) { g->setHits (0, 0, 0, offs); continue; }
        auto p = sc->getPattern (0);
        const double len = p.getNoteLength().inBeats();
        const int steps = p.getNumNotes();
        const auto& chans = sc->getChannels();
        int kickCh = -1;
        for (int c = 0; c < chans.size() && kickCh < 0; ++c) if (chans[c]->noteNumber.get() == 36) kickCh = c;
        for (int c = 0; c < chans.size() && kickCh < 0; ++c) if (chans[c]->name.get().containsIgnoreCase ("kick")) kickCh = c;
        if (kickCh < 0) kickCh = 0;
        for (int st = 0; st < steps; ++st)
            for (int c = 0; c < chans.size(); ++c)
                if ((g->getSource() == PumpPlugin::beat || c == kickCh) && p.getNote (c, st)) { offs.add (st * len); break; }
        const double start = patternStart (*sc);
        const double end = edit->tempoSequence.toBeats (sc->getPosition().getEnd()).inBeats();
        g->setHits (start, end, steps * len, offs);
    }
}

void Session::duckTo (te::AudioTrack& t, int source)
{
    auto* g = ensurePump (t);
    if (g == nullptr) return;
    g->setSource (source);
    g->setRate (source == PumpPlugin::beat ? 3 : 2);     /* KICK: a quarter long, BEAT: an eighth (hits come thicker) */
    g->setEnabled (true);
    pushKeys();
    say (source == PumpPlugin::kick ? "DUCK TO KICK: this track dips on every kick of the beat"
         : source == PumpPlugin::beat ? "DUCK TO BEAT: this track dips on every hit of the beat"
         : "PUMP: this track dips on every beat, kick or no kick");
    changed();
}

void Session::pumpAllLike (te::AudioTrack& from)
{
    auto* src = ensurePump (from);
    if (src == nullptr) return;
    src->setEnabled (true);
    for (auto* t : te::getAudioTracks (*edit))
        if (t != &from && isInstrumentTrack (*t) && t != beatTrack())
            if (auto* p = ensurePump (*t))
            {
                p->depth->setParameter (src->depth->getCurrentValue(), sendNotification);
                p->setRate (src->getRate()); p->setShape (src->getShape()); p->setSource (src->getSource()); p->setEnabled (true);
            }
    pushKeys();
    changed();
}

void Session::pumpAllOff()
{
    for (auto* t : te::getAudioTracks (*edit)) if (auto* p = pumpOf (t)) p->setEnabled (false);
    changed();
}

ReferencePlugin* Session::reference()
{
    auto& list = edit->getMasterPluginList();
    for (auto* p : list.getPlugins()) if (auto* r = dynamic_cast<ReferencePlugin*> (p)) return r;
    if (auto p = edit->getPluginCache().createNewPlugin (ReferencePlugin::xmlTypeName, {}))
    {
        int at = list.size();
        for (int i = 0; i < list.size(); ++i) if (dynamic_cast<SafetyPlugin*> (list[i]) != nullptr) { at = i; break; }
        list.insertPlugin (p, at, nullptr);
        return dynamic_cast<ReferencePlugin*> (p.get());
    }
    return nullptr;
}

te::Plugin* Session::streamPlugin() const
{
    for (auto* p : edit->getMasterPluginList()) if (isStreamPlugin (*p)) return p;
    return nullptr;
}

/* ------------------------------------------------------------------------------------ K1T --- */
KitPlugin* Session::kit() const
{
    auto* t = beatTrack();
    return t != nullptr ? t->pluginList.findFirstPluginOfType<KitPlugin>() : nullptr;
}

te::Plugin::Ptr Session::newKit (bool withDrums)
{
    auto p = edit->getPluginCache().createNewPlugin (KitPlugin::xmlTypeName, {});
    if (auto* k = dynamic_cast<KitPlugin*> (p.get()); k != nullptr && withDrums)
    {
        /* a new kit is a drum machine: every lane a synthesized voice with its own six knobs (SOUND switches a lane to a sample) */
        const KitPlugin::Together once (*k);
        for (int i = 0; i < 8; ++i) k->setFlag (kitNotes[i], "name", String (kitNames[i]));
        applyErrorKit (*k, 0);
        k->setFlag (42, "choke", 1);   /* the closed hat cuts the open one, as on a real kit */
        k->setFlag (46, "choke", 1);
    }
    return p;
}

/* K1T sounds: five starting points, chart drums made with FM (pitch, decay, color, shape, sweep, contour per lane) */
const char* Session::kitStyleName (int s) { static const char* n[5] = { "HOUSE", "TECH HOUSE", "FUTURE", "BIG ROOM", "AFRO" }; return n[jlimit (0, 4, s)]; }

void Session::applyKitStyle (KitPlugin& k, int style)
{
    struct V { int m; float pitch, decay, color, shape, sweep, contour; };
    using namespace kit;
    static const V styles[5][8] = {
        { { M_KICK, 0.45f, 0.45f, 0.35f, 0.25f, 0.45f, 0.55f }, { M_SNARE, 0.55f, 0.30f, 0.40f, 0.45f, 0.25f, 0.40f },
          { M_CLAP, 0.50f, 0.35f, 0.45f, 0.45f, 0.15f, 0.20f }, { M_METAL, 0.80f, 0.10f, 0.55f, 0.55f, 0.40f, 0.60f },
          { M_METAL, 0.80f, 0.38f, 0.55f, 0.55f, 0.40f, 0.40f }, { M_PERC, 0.55f, 0.25f, 0.35f, 0.40f, 0.30f, 0.50f },
          { M_PERC, 0.85f, 0.07f, 0.62f, 0.55f, 0.10f, 0.70f }, { M_TONE, 0.60f, 0.45f, 0.25f, 0.45f, 0.20f, 0.50f } },   /* HOUSE */
        { { M_KICK, 0.42f, 0.38f, 0.25f, 0.15f, 0.35f, 0.60f }, { M_SNARE, 0.62f, 0.18f, 0.60f, 0.30f, 0.10f, 0.60f },
          { M_CLAP, 0.55f, 0.28f, 0.70f, 0.35f, 0.10f, 0.10f }, { M_METAL, 0.85f, 0.08f, 0.70f, 0.65f, 0.55f, 0.60f },
          { M_METAL, 0.85f, 0.30f, 0.70f, 0.65f, 0.55f, 0.40f }, { M_PERC, 0.45f, 0.30f, 0.30f, 0.25f, 0.45f, 0.60f },
          { M_PERC, 0.90f, 0.06f, 0.70f, 0.60f, 0.05f, 0.80f }, { M_TONE, 0.35f, 0.25f, 0.10f, 0.60f, 0.30f, 0.70f } },   /* TECH HOUSE */
        { { M_KICK, 0.50f, 0.40f, 0.50f, 0.40f, 0.55f, 0.50f }, { M_SNARE, 0.60f, 0.35f, 0.45f, 0.55f, 0.35f, 0.35f },
          { M_CLAP, 0.55f, 0.40f, 0.40f, 0.60f, 0.30f, 0.40f }, { M_METAL, 0.78f, 0.10f, 0.45f, 0.45f, 0.30f, 0.50f },
          { M_METAL, 0.78f, 0.35f, 0.45f, 0.45f, 0.30f, 0.30f }, { M_PERC, 0.65f, 0.20f, 0.50f, 0.50f, 0.40f, 0.50f },
          { M_PERC, 0.80f, 0.08f, 0.55f, 0.50f, 0.15f, 0.60f }, { M_CHORD, 0.55f, 0.40f, 0.15f, 0.50f, 0.30f, 0.60f } },  /* FUTURE */
        { { M_KICK, 0.42f, 0.60f, 0.60f, 0.50f, 0.70f, 0.50f }, { M_SNARE, 0.50f, 0.50f, 0.50f, 0.60f, 0.40f, 0.30f },
          { M_CLAP, 0.45f, 0.50f, 0.35f, 0.70f, 0.20f, 0.30f }, { M_METAL, 0.82f, 0.12f, 0.60f, 0.60f, 0.45f, 0.50f },
          { M_METAL, 0.82f, 0.45f, 0.60f, 0.60f, 0.45f, 0.30f }, { M_PERC, 0.40f, 0.45f, 0.25f, 0.35f, 0.55f, 0.40f },
          { M_PERC, 0.85f, 0.10f, 0.60f, 0.50f, 0.10f, 0.60f }, { M_CHORD, 0.50f, 0.55f, 0.00f, 0.50f, 0.50f, 0.50f } },  /* BIG ROOM */
        { { M_KICK, 0.45f, 0.40f, 0.20f, 0.10f, 0.30f, 0.60f }, { M_SNARE, 0.60f, 0.20f, 0.50f, 0.35f, 0.20f, 0.50f },
          { M_CLAP, 0.60f, 0.30f, 0.55f, 0.40f, 0.10f, 0.25f }, { M_METAL, 0.84f, 0.08f, 0.50f, 0.50f, 0.35f, 0.60f },
          { M_METAL, 0.84f, 0.30f, 0.50f, 0.50f, 0.35f, 0.40f }, { M_PERC, 0.60f, 0.30f, 0.25f, 0.30f, 0.40f, 0.50f },
          { M_PERC, 0.80f, 0.10f, 0.45f, 0.40f, 0.20f, 0.60f }, { M_TONE, 0.75f, 0.30f, 0.55f, 0.50f, 0.00f, 0.60f } } }; /* AFRO */
    const auto& st = styles[jlimit (0, 4, style)];
    const KitPlugin::Together once (k);
    for (int i = 0; i < 8; ++i)
    {
        const auto& v = st[i];
        const int n = kitNotes[i];
        k.setFlag (n, "machine", v.m);
        k.setKnob (n, kit::MPITCH, v.pitch); k.setKnob (n, kit::MDECAY, v.decay); k.setKnob (n, kit::MCOLOR, v.color);
        k.setKnob (n, kit::MSHAPE, v.shape); k.setKnob (n, kit::MSWEEP, v.sweep); k.setKnob (n, kit::MCONTOUR, v.contour);
    }
}

void Session::applyAnalogKit (KitPlugin& k)
{
    struct A { int m; float v[6]; float gain; };
    static const A kits[8] = { { kit::M_AKICK,  { .42f, .42f, .45f, .30f, .45f, .50f }, .76f }, { kit::M_ASNARE, { .42f, .40f, .45f, .25f, .40f, .45f }, .74f },
                               { kit::M_CLAP,   { .50f, .33f, .45f, .40f, .12f, .15f }, .72f }, { kit::M_AHAT,   { .42f, .22f, .45f, .15f, .40f, .35f }, .72f },
                               { kit::M_AHAT,   { .42f, .58f, .45f, .15f, .30f, .35f }, .72f }, { kit::M_AKICK,  { .78f, .38f, .20f, .12f, .22f, .30f }, .74f },
                               { kit::M_ASNARE, { .86f, .12f, .55f, .35f, .60f, .75f }, .72f }, { kit::M_ANOISE, { .55f, .40f, .35f, .20f, .50f, .40f }, .72f } };
    for (int i = 0; i < 8; ++i)
    {
        const int n = kitNotes[i];
        k.setFlag (n, "machine", kits[i].m);
        k.setFlag (n, "filter", 0);
        for (int j = 0; j < 6; ++j) k.setKnob (n, kit::MPITCH + j, kits[i].v[j]);
        k.setKnob (n, kit::GAIN, kits[i].gain);
        for (int kn : { (int) kit::TUNE, (int) kit::FINE, (int) kit::DRIVE }) k.setKnob (n, kn, kit::knobDefault (kn));
    }
}

/* ERROR KIT: the LXR engine's kits (ErrorKits.h) on the first eight lanes */
int Session::numErrorKits() { int n = 0; kit::errorKits (n); return n; }
const char* Session::errorKitName (int i) { int n = 0; auto* k = kit::errorKits (n); return k[jlimit (0, n - 1, i)].name; }

void Session::applyErrorKit (KitPlugin& k, int which)
{
    int n = 0;
    const auto* kits = kit::errorKits (n);
    const auto& ek = kits[jlimit (0, n - 1, which)];
    const KitPlugin::Together once (k);
    for (int i = 0; i < 8; ++i)
    {
        const int note = kitNotes[i];
        k.setFlag (note, "machine", ek.lanes[i].machine);
        k.setFlag (note, "filter", 0);
        kit::applyErrorLane (ek.lanes[i], [&k, note] (int kn, float v) { k.setKnob (note, kn, v); });
    }
}

/* an LXR-02 kit file (.SND: 8 name bytes, then its 247 sound parameters) on the ERROR KIT: its seven voices on seven
   lanes, by role (DRUM 1 on the kick lane, SNARE, the hats on CH/OH, DRUM 2/3 and the CYMBAL on the others) */
String Session::importLxrKit (const File& f)
{
    MemoryBlock mb;
    if (! f.loadFileAsData (mb) || mb.getSize() < 8 + 64) return {};
    auto* k = ensureKit();
    if (k == nullptr) return {};
    std::vector<uint8_t> par (LXR_KIT_PARAMS, 0);
    std::memcpy (par.data(), (const uint8_t*) mb.getData() + 8, jmin ((size_t) LXR_KIT_PARAMS, mb.getSize() - 8));
    String name (CharPointer_ASCII ((const char*) mb.getData()), 8);
    name = name.retainCharacters ("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789 _-!").trim();
    const KitPlugin::Together once (*k);
    static const int lane[LXR_KIT_TRACKS] = { 0, 2, 5, 1, 6, 3, 4 };   /* D1 D2 D3 SN CY CH OH -> Kick Clap Tom Snare Rim CH OH lanes */
    for (int tr = 0; tr < LXR_KIT_TRACKS; ++tr)
    {
        const int note = kitNotes[lane[tr]];
        const int type = lxr_kitTrackType (tr);
        const int machine = type == LXR_DRUM ? kit::M_EDRUM : type == LXR_SNARE ? kit::M_ESNARE : type == LXR_CYMBAL ? kit::M_ECYMBAL : kit::M_EHAT;
        int raw[LP_NPARAM];
        lxr_kitTrack (par.data(), tr, raw);
        k->setFlag (note, "machine", machine);
        k->setFlag (note, "filter", 0);
        k->setFlag (note, "choke", tr >= 5 ? 1 : 0);   /* one hat voice on the hardware: closed cuts open */
        k->setFlag (note, "name", String (lxr_kitTrackName (tr)));
        for (int kn = kit::MPITCH; kn < kit::NKNOB; ++kn) k->setKnob (note, kn, kit::knobDefault (kn));
        for (int kn : { (int) kit::GAIN, (int) kit::TUNE, (int) kit::FINE }) k->setKnob (note, kn, kit::knobDefault (kn));
        kit::errorKnobsFromKit (machine, raw, [k, note] (int kn, float v) { k->setKnob (note, kn, v); });
        const int pan = (int) par[(size_t) (tr < 3 ? PAR_PAN1 + tr : tr == 3 ? PAR_PAN4 : tr == 4 ? PAR_PAN5 : PAR_PAN6)];
        k->setKnob (note, kit::PAN, jlimit (0.0f, 1.0f, (float) pan / 127.0f));
    }
    pushKeys();
    changed();
    return name.isEmpty() ? f.getFileNameWithoutExtension() : name;
}

KitPlugin* Session::ensureKit()
{
    if (auto* k = kit()) return k;
    auto* t = beatTrack();
    if (t == nullptr) return nullptr;
    auto* sp = t->pluginList.findFirstPluginOfType<te::SamplerPlugin>();
    if (sp == nullptr) return nullptr;
    auto p = newKit (false);
    auto* k = dynamic_cast<KitPlugin*> (p.get());
    if (k == nullptr) return nullptr;
    for (int i = 0; i < sp->getNumSounds(); ++i)
        k->setPadFile (sp->getKeyNote (i), sp->getSoundFile (i).getFile(), sp->getSoundName (i));
    const int at = t->pluginList.indexOf (sp);
    sp->deleteFromParent();
    t->pluginList.insertPlugin (p, jmax (0, at), nullptr);
    placeChordMode();
    return k;
}

/* a free note for this new lane: 36 up, not used by another one */
int Session::freeLaneNote (int lane) const
{
    auto taken = laneNotes();                /* (a muted lane's too) */
    if (isPositiveAndBelow (lane, taken.size())) taken.remove (lane);
    int from = 36;
    if (ownNotes() && ! taken.isEmpty())
    {
        /* the note this instrument had there last time, else the next one beside the others, wherever they lie */
        const auto known = notesRemembered (beatInstrument()->getName());
        if (isPositiveAndBelow (lane, known.size()) && ! taken.contains (known[lane])) return known[lane];
        from = *std::min_element (taken.begin(), taken.end());
    }
    for (int n = from; n < 128; ++n) if (! taken.contains (n)) return n;
    return 60;
}

/* the slicer: every slice a lane (its pad plays that region of the file), the pattern plays the loop as it was */
bool Session::sliceLoop (const File& f, const std::vector<double>& starts, double loopSeconds, double bpm, bool replace)
{
    const OneUndoStep one (*edit, "Slice");
    auto* c = stepClip();
    auto* k = ensureKit();
    if (c == nullptr || k == nullptr || starts.empty() || loopSeconds <= 0) return false;
    const int n = jmin (16, (int) starts.size());
    const double beats = loopSeconds * bpm / 60.0;
    const int first = replace ? 0 : c->getChannels().size();
    if (first + n > 16) { say ("The rack holds 16 lanes: make room or slice with fewer slices"); return false; }
    if (replace)
    {
        for (auto* ch : c->getChannels()) k->removePad (ch->noteNumber.get());
        while (c->getChannels().size() > 1) c->removeChannel (c->getChannels().size() - 1);
        c->getPattern (0).clear();
    }
    auto p = c->getPattern (0);
    const int steps = jlimit (16, 64, roundToInt (std::ceil (beats * 4.0 / 16.0) * 16.0));
    if (! repeats (*c)) setPatternLength (*c, steps); else if (p.getNumNotes() < steps) p.setNumNotes (steps);
    const String base = f.getFileNameWithoutExtension().substring (0, 8);
    for (int i = 0; i < n; ++i)
    {
        const int lane = first + i;
        if (lane > 0 || ! replace) c->insertNewChannel (lane);
        p.clearChannel (lane);
        auto* ch = c->getChannels()[lane];
        if (ch == nullptr) continue;
        const int note = replace ? 36 + i : freeLaneNote();
        ch->noteNumber = note;
        ch->name = base + " " + String (i + 1);
        k->setPadFile (note, f, ch->name.get());
        const double a = starts[(size_t) i] / loopSeconds, b = (i + 1 < (int) starts.size() ? starts[(size_t) i + 1] : loopSeconds) / loopSeconds;
        k->setKnob (note, kit::START, (float) a);
        k->setKnob (note, kit::END, (float) b);
        k->setKnob (note, kit::FADEOUT, 0.06f);
        k->setFlag (note, "choke", 7);   /* one slice at a time, like a REX loop: faster tempos never smear */
        const int st = roundToInt (starts[(size_t) i] * bpm / 60.0 * 4.0);
        if (st < p.getNumNotes()) p.setNote (lane, st, true);
    }
    /* the clip at least as long as the loop */
    const auto need = edit->tempoSequence.toTime (te::BeatPosition::fromBeats (bars::ceilTo (*edit, c->getStartBeat().inBeats() + beats)));
    if (c->getPosition().getEnd() < need) c->setEnd (need, true);
    say ("Sliced into " + String (n) + " lanes - the pattern plays the loop, change the steps to flip it");
    changed();
    return true;
}

/* DUPLICATE: the lane, its steps and its sound, as a new lane under it */
void Session::duplicateLane (int ch)
{
    const OneUndoStep one (*edit, "Duplicate lane");
    auto* c = stepClip();
    if (c == nullptr || c->getChannels().size() >= 16 || c->getChannels()[ch] == nullptr) return;
    auto* src = c->getChannels()[ch];
    const int note = freeLaneNote(), from = src->noteNumber.get();
    const String name = src->name.get();
    auto p = c->getPattern (0);
    const auto bits = p.getChannel (ch);
    const auto vel = p.getVelocities (ch);
    const auto gates = p.getGates (ch);
    const auto prob = p.getProbabilities (ch);
    c->insertNewChannel (ch + 1);
    auto* dst = c->getChannels()[ch + 1];
    dst->noteNumber = note;
    dst->name = name + " 2";
    p.setChannel (ch + 1, bits);
    p.setVelocities (ch + 1, vel);
    p.setGates (ch + 1, gates);
    p.setProbabilities (ch + 1, prob);
    for (auto* id : { "d4wnPitch", "d4wnPan", "d4wnKnobs" }) if (src->state.hasProperty (id)) dst->state.setProperty (id, src->state[id], nullptr);   /* each step's own pan, pitch and knobs */
    if (auto* k = kit()) k->copyPad (from, note);
    pushStepExtras();
    changed();
}

/* OWN TRACK: the lane leaves the rack for a track of its own (its own mixer channel), sound and steps with it */
void Session::laneToOwnTrack (int ch)
{
    const OneUndoStep one (*edit, "Lane to a track");
    auto* c = stepClip();
    auto* k = kit();
    if (c == nullptr || k == nullptr || c->getChannels().size() < 2 || c->getChannels()[ch] == nullptr) return;
    auto* src = c->getChannels()[ch];
    const int note = src->noteNumber.get();
    const String name = src->name.get();
    auto p = c->getPattern (0);
    const int steps = p.getNumNotes();
    const auto bits = p.getChannel (ch);
    const auto vel = p.getVelocities (ch);
    const auto range = c->getEditTimeRange();
    const auto noteLen = p.getNoteLength();

    auto ts = tracks();
    auto t = edit->insertNewAudioTrack (Session::after (*beatTrack()), nullptr);
    if (t == nullptr) return;
    t->setName (name.toUpperCase());
    t->setColour (theme::trackColour (ts.size() + 1));
    auto np = newKit (false);
    if (auto* nk = dynamic_cast<KitPlugin*> (np.get()))
    {
        nk->state.appendChild (k->padTree (note).createCopy(), nullptr);
        nk->copyMaster (k->state, nullptr);      /* it goes on through the same filter and compressor */
        nk->refresh();
    }
    t->pluginList.insertPlugin (np, 0, nullptr);
    ensureChannelStrip (t->pluginList);
    if (auto* sc = dynamic_cast<te::StepClip*> (t->insertNewClip (te::TrackItem::Type::step, name, range, nullptr)))
    {
        sc->repeatSequence = true;
        if (! repeats (*c)) sc->state.setProperty ("d4wnOnce", true, nullptr);
        sc->setOffset (c->getPosition().getOffset());
        while (sc->getChannels().size() > 1) sc->removeChannel (sc->getChannels().size() - 1);
        auto q = sc->getPattern (0);
        q.setNumNotes (steps);
        q.setNoteLength (noteLen);
        q.clear();
        if (auto* d = sc->getChannels()[0]) { d->noteNumber = note; d->name = name; }
        q.setChannel (0, bits);
        q.setVelocities (0, vel);
    }
    c->removeChannel (ch);
    k->removePad (note);
    say (name + " has its own track now - its fader is in MIX");
    changed();
}

/* ------------------------------------------------------------------------------- LEARN --- */
void Session::startKnobLearn (te::Plugin* p, te::AutomatableParameter* known)
{
    auto* t = selectedTrack();
    if (p != nullptr) if (auto* ot = dynamic_cast<te::AudioTrack*> (p->getOwnerTrack())) { t = ot; selectTrack (ot); }
    if (t == nullptr) { say ("LEARN: pick a track first"); return; }
    learnSnap.clear();
    for (auto* pl : t->pluginList.getPlugins())
        if (p == nullptr || pl == p)
            for (auto* a : pl->getAutomatableParameters()) learnSnap.push_back ({ a, a->getCurrentNormalisedValue() });
    learnParam = known;
    learnSlot = -1;
    auto& sf = surface::Shared::get();
    for (auto& v : sf.knobValue) v = -1;
    knobLearn = true;
    sf.grabKnobs = true;
    if (std::all_of (sf.knobCC.begin(), sf.knobCC.end(), [] (auto& k) { return k.load() < 0; })) sf.learning = true;      /* (its knobs were forgotten: LEARN wants one) */
    say (known != nullptr ? "LEARN: " + known->getParameterName().toUpperCase() + " - now turn a knob on your controller"
                          : String ("LEARN: move the knob in the plugin (with the mouse), then turn a knob on your controller"));
}

void Session::stopKnobLearn()
{
    knobLearn = false; learnParam = nullptr; learnSnap.clear();
    surface::Shared::get().grabKnobs = false;
    say ("LEARN: off");
}
String Session::taughtName (int i) const
{
    if (! isPositiveAndBelow (i, 8) || ! surface::Shared::get().taught[(size_t) i].load() || i >= focusKnobs.size() || focusKnobs[i] == nullptr) return {};
    return focusKnobs[i]->getParameterName();
}
int Session::knobOf (te::AutomatableParameter& a) const
{
    auto& sf = surface::Shared::get();
    const int i = focusKnobs.indexOf (&a);
    return isPositiveAndBelow (i, 8) && (sf.taught[(size_t) i].load() || ! sf.passKnobs.load()) ? i : -1;
}

bool Session::knobsToPlugin() const { return surface::Shared::get().passKnobs.load(); }

void Session::setKnobsToPlugin (bool on)
{
    surface::Shared::get().passKnobs = on;
    surfaceSettings().setValue ("knobsToPlugin", on);
    focusSig = {};
    say (on ? "KNOBS: to the plugin - right-click a knob in the plugin > MIDI learn, then turn a controller knob"
            : "KNOBS: D4WN picks the plugin's main knobs (LEARN or L teaches your own)");
    changed();
}

void Session::forgetLearnedKnobs (int only)
{
    if (auto* t = selectedTrack())
        for (int i = 0; i < 8; ++i)
        {
            if (only >= 0 && i != only) continue;
            t->state.removeProperty ("d4wnKnob" + String (i), nullptr);
            if (! t->pluginList.getPluginsOfType<FourAmPlugin>().isEmpty()) surfaceSettings().removeValue ("4amKnob" + String (i));
        }
    focusSig = {};
    say (only >= 0 ? "Controller knob " + String (only + 1) + " is free again" : String ("The controller knobs pick the plugin's knobs by themselves again"));
}

/* PANIC: a hanging note (a controller unplugged mid-note, a plugin that missed a note-off) - silence everywhere */
void Session::panic()
{
    static const te::MPESourceID src = te::createUniqueMPESourceID();
    for (auto* t : tracks())
        for (int ch = 1; ch <= 16; ++ch)
        {
            t->injectLiveMidiMessage (MidiMessage::allNotesOff (ch), src);
            t->injectLiveMidiMessage (MidiMessage::allSoundOff (ch), src);
        }
    for (auto* t : tracks())
        for (auto* p : t->pluginList.getPlugins())
            if (auto* k = dynamic_cast<KitPlugin*> (p)) k->reset();
    say ("PANIC - every note off");
}

/* everything the session itself holds of the song (controller knobs, LEARN): let go while the song still exists */
void Session::releaseSongPointers()
{
    copycatNew = nullptr;
    focusKnobs.clear();
    focusSig = {};
    learnSnap.clear();
    learnParam = nullptr;
    knobLearn = false;
    surface::Shared::get().grabKnobs = false;
}

/* ------------------------------------------------------------------------- MONITOR -------- */
MonitorPlugin* Session::monitor()
{
    auto& list = edit->getMasterPluginList();
    for (auto* p : list.getPlugins()) if (auto* m = dynamic_cast<MonitorPlugin*> (p)) return m;
    if (auto p = edit->getPluginCache().createNewPlugin (MonitorPlugin::xmlTypeName, {}))
    {
        int at = list.size();
        for (int i = 0; i < list.size(); ++i) if (dynamic_cast<SafetyPlugin*> (list[i]) != nullptr) { at = i; break; }
        newUndoStep (*edit, monitorStep); list.insertPlugin (p, at, nullptr); newUndoStep (*edit, "");      /* (a step of its own: stepBack goes past it) */
        if (auto* m = dynamic_cast<MonitorPlugin*> (p.get())) { m->trimDb = speakerTrim (speakerSet()); return m; }
    }
    return nullptr;
}

/* the speakers belong to this computer, not to the song */
static PropertiesFile& roomSettings()
{
    static PropertiesFile f (d4wnHome().getChildFile ("controlroom.settings"), {});
    return f;
}

StringArray Session::outputNames() const
{
    StringArray out;
    auto& dm = engine.getDeviceManager();
    for (int i = 0; i < dm.getNumWaveOutDevices(); ++i)
        if (auto* d = dm.getWaveOutDevice (i))
            if (d->isEnabled()) out.add (d->getDeviceID() + "|" + d->getName());
    return out;
}

int Session::speakerSet() const { return roomSettings().getIntValue ("set", 0); }
String Session::speakerOutput (int set) const
{
    auto id = roomSettings().getValue ("out" + String (set));
    if (set == 0 && id.isEmpty()) id = engine.getDeviceManager().getDefaultWaveOutDeviceID();
    return id;
}
void Session::setSpeakerOutput (int set, const String& id) { roomSettings().setValue ("out" + String (set), id); roomSettings().saveIfNeeded(); }
float Session::speakerTrim (int set) const { return (float) roomSettings().getDoubleValue ("trim" + String (set), 0.0); }
void Session::setSpeakerTrim (int set, float db)
{
    roomSettings().setValue ("trim" + String (set), db); roomSettings().saveIfNeeded();
    if (set == speakerSet()) if (auto* m = monitor()) m->trimDb = db;
}

bool Session::selectSpeakers (int set)
{
    const auto id = speakerOutput (set);
    if (id.isEmpty()) return false;
    auto& dm = engine.getDeviceManager();
    bool found = false;
    for (int i = 0; i < dm.getNumWaveOutDevices(); ++i) if (auto* d = dm.getWaveOutDevice (i)) found |= d->getDeviceID() == id;
    if (! found) return false;
    if (dm.getDefaultWaveOutDeviceID() != id) dm.setDefaultWaveOutDevice (id);
    roomSettings().setValue ("set", set); roomSettings().saveIfNeeded();
    if (auto* m = monitor()) m->trimDb = speakerTrim (set);
    changed();
    return true;
}

/* A/B: two whole versions of the mix - faders, pan, mute, solo, sends, which effects are on, the channel EQ and
   compressor settings, the master fader. Kept in the song. */
static const Identifier abID ("D4WN_MIXAB");
static ValueTree captureMixVersion (Session& s)
{
    ValueTree v ("MIX");
    auto grab = [&] (te::Track& t, te::PluginList& list, te::VolumeAndPanPlugin* vol)
    {
        ValueTree tr ("T");
        tr.setProperty ("id", t.itemID.toString(), nullptr);
        if (vol != nullptr) { tr.setProperty ("db", vol->getVolumeDb(), nullptr); tr.setProperty ("pan", vol->getPan(), nullptr); }
        tr.setProperty ("mute", t.isMuted (false), nullptr);
        tr.setProperty ("solo", t.isSolo (false), nullptr);
        if (auto* at = dynamic_cast<te::AudioTrack*> (&t)) { tr.setProperty ("sA", s.sendLevel (*at, 0), nullptr); tr.setProperty ("sB", s.sendLevel (*at, 1), nullptr); }
        for (auto* p : list)
        {
            if (dynamic_cast<te::VolumeAndPanPlugin*> (p) != nullptr || dynamic_cast<te::LevelMeterPlugin*> (p) != nullptr) continue;
            ValueTree pl ("P");
            pl.setProperty ("id", p->itemID.toString(), nullptr);
            pl.setProperty ("on", p->isEnabled(), nullptr);
            if (Session::isStripPlugin (*p)) { p->flushPluginStateToValueTree(); pl.appendChild (p->state.createCopy(), nullptr); }
            tr.appendChild (pl, nullptr);
        }
        v.appendChild (tr, nullptr);
    };
    for (auto* t : te::getAllTracks (*s.edit))
        if (auto* at = dynamic_cast<te::AudioTrack*> (t)) grab (*at, at->pluginList, at->getVolumePlugin());
        else if (auto* ft = dynamic_cast<te::FolderTrack*> (t)) grab (*ft, ft->pluginList, ft->getVolumePlugin());
    if (auto mv = s.edit->getMasterVolumePlugin()) v.setProperty ("master", mv->getVolumeDb(), nullptr);
    return v;
}
static void applyMixVersion (Session& s, const ValueTree& v)
{
    for (auto tr : v)
    {
        auto* t = te::findTrackForID (*s.edit, te::EditItemID::fromString (tr["id"].toString()));
        if (t == nullptr) continue;   /* deleted since: nothing to bring back */
        te::PluginList* list = nullptr;
        te::VolumeAndPanPlugin* vol = nullptr;
        if (auto* at = dynamic_cast<te::AudioTrack*> (t)) { list = &at->pluginList; vol = at->getVolumePlugin(); }
        else if (auto* ft = dynamic_cast<te::FolderTrack*> (t)) { list = &ft->pluginList; vol = ft->getVolumePlugin(); }
        if (vol != nullptr && tr.hasProperty ("db")) { vol->setVolumeDb ((float) tr["db"]); vol->setPan ((float) tr["pan"]); }
        t->setMute ((bool) tr["mute"]);
        t->setSolo ((bool) tr["solo"]);
        if (auto* at = dynamic_cast<te::AudioTrack*> (t))
            for (int b = 0; b < 2; ++b)
            {
                const float want = (float) tr.getProperty (b == 0 ? "sA" : "sB", 0.0f);
                if (std::abs (s.sendLevel (*at, b) - want) > 1.0e-4f) s.setSendLevel (*at, b, want);
            }
        if (list == nullptr) continue;
        /* PRE came after this version was put away (AUTO GAIN on the other one): here it does nothing */
        for (auto* p : *list)
            if (auto* pre = dynamic_cast<PrePlugin*> (p); pre != nullptr && ! tr.getChildWithProperty ("id", p->itemID.toString()).isValid())
                for (int i = 0; i < PrePlugin::count; ++i) pre->par[i]->setParameter (i == PrePlugin::GATE ? PrePlugin::gateOff : 0.0f, sendNotification);
        for (auto pl : tr)
            for (auto* p : *list)
                if (p->itemID.toString() == pl["id"].toString())
                {
                    p->setEnabled ((bool) pl["on"]);
                    if (pl.getNumChildren() > 0 && Session::isStripPlugin (*p))
                    {
                        auto saved = pl.getChild (0).createCopy();
                        saved.setProperty (te::IDs::id, p->itemID.toString(), nullptr);
                        p->restorePluginStateFromValueTree (saved);
                    }
                }
    }
    if (v.hasProperty ("master")) if (auto mv = s.edit->getMasterVolumePlugin()) mv->setVolumeDb ((float) v["master"]);
}

int Session::mixVersion() const { return (int) edit->state.getChildWithName (abID).getProperty ("now", 0); }
bool Session::hasMixVersion (int v) const { return edit->state.getChildWithName (abID).getChildWithName (v == 0 ? "A" : "B").isValid(); }

void Session::selectMixVersion (int v)
{
    auto ab = edit->state.getOrCreateChildWithName (abID, nullptr);
    const int now = mixVersion();
    if (v == now) return;
    const bool measuring = gain != nullptr && gain->listening();
    if (measuring) gain->stop();                     /* its EQs are on only for listening: that is not part of the mix */
    auto keep = captureMixVersion (*this);
    auto slot = [&] (int which) { return which == 0 ? Identifier ("A") : Identifier ("B"); };
    ab.removeChild (ab.getChildWithName (slot (now)), nullptr);
    ValueTree mine (slot (now)); mine.appendChild (keep, nullptr); ab.appendChild (mine, nullptr);
    auto other = ab.getChildWithName (slot (v));
    if (other.isValid() && other.getNumChildren() > 0) applyMixVersion (*this, other.getChild (0));
    ab.setProperty ("now", v, nullptr);
    changed();
    if (measuring) gain->start();
}

void Session::copyMixVersion()
{
    auto ab = edit->state.getOrCreateChildWithName (abID, nullptr);
    const Identifier other (mixVersion() == 0 ? "B" : "A");
    const bool measuring = gain != nullptr && gain->listening();
    if (measuring) gain->stop();
    ab.removeChild (ab.getChildWithName (other), nullptr);
    ValueTree c (other); c.appendChild (captureMixVersion (*this), nullptr); ab.appendChild (c, nullptr);
    changed();
    if (measuring) gain->start();
}

/* ------------------------------------------------------------------ plugin files, one by one --- */
bool Session::isPluginFile (const File& f)
{
    return f.hasFileExtension ("vst3;component;lv2;clap") || (f.hasFileExtension ("dll") && f.existsAsFile());
}

Array<PluginDescription> Session::scanPluginFiles (const Array<File>& files)
{
    Array<PluginDescription> out;
    auto& pm = engine.getPluginManager();
    for (auto& f : files)
    {
        if (! isPluginFile (f)) continue;
        for (auto* fmt : pm.pluginFormatManager.getFormats())
        {
            if (! fmt->fileMightContainThisPluginType (f.getFullPathName())) continue;
            OwnedArray<PluginDescription> found;
            pm.knownPluginList.scanAndAddFile (f.getFullPathName(), true, found, *fmt);
            for (auto* d : found) out.add (*d);
            if (! found.isEmpty()) break;
        }
    }
    readCards();
    return out;
}

bool Session::readCards()
{
    if (! card::Deck::get().refresh (engine.getPluginManager().knownPluginList.getTypes())) return false;
    changed();
    return true;
}

void Session::usePluginFiles (const Array<File>& files, te::AudioTrack* onto)
{
    auto found = scanPluginFiles (files);
    if (found.isEmpty()) { say ("No plugin found in " + (files.isEmpty() ? String() : files[0].getFileName()) + " (VST3, AU or LV2)"); return; }
    /* one file with a whole collection in it (Waves' WaveShell, LSP ...): never all of them at once onto the track */
    std::map<String, int> perFile;
    for (auto& d : found) ++perFile[d.fileOrIdentifier];
    String shell; int inShell = 0;
    for (int i = found.size(); --i >= 0;)
        if (const int n = perFile[found[i].fileOrIdentifier]; n > 3) { shell = File (found[i].fileOrIdentifier).getFileNameWithoutExtension(); inShell = jmax (inShell, n); found.remove (i); }
    if (inShell > 0)
    {
        say (shell + ": " + String (inShell) + " plugins are in this file - pick them in the list on the right now");
        changed();
        if (found.isEmpty()) return;
    }
    StringArray names;
    for (auto& d : found)
    {
        names.add (d.name);
        if (d.isInstrument)
        {
            if (onto != nullptr && isInstrumentTrack (*onto)) setInstrument (*onto, &d);
            else if (auto* t = addTrack (&d)) selectTrack (t);
        }
        else
        {
            auto* t = onto != nullptr ? onto : selectedTrack();
            if (t == nullptr) t = addAudioTrack();
            if (t != nullptr) addEffect (*t, d);
        }
    }
    if (inShell == 0) say ("LOADED: " + names.joinIntoString (", ") + "  (only this file was scanned)");
    changed();
}
