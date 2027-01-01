/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* The song being worked on: one Tracktion Edit. Track 0 is the BEAT track (a step clip and the built-in drum
 * sampler, like FL Studio's channel rack); the other tracks are instrument / audio tracks (like Cubase). The views
 * only read and change the song through here. */
#pragma once
#include "Finish.h"
#include "Common.h"
#include "AudioInputs.h"
#include "VoiceDuck.h"
#include "Bars.h"
#include "SwtdLink.h"
#include "StripEq.h"
#include "PrePlugin.h"
#include "Vca.h"
#include "Console.h"
#include "FourAmPlugin.h"
#include "ChordModePlugin.h"
#include "PerformPlugin.h"
#include "Gate.h"
#include "Pump.h"
#include "VoiceTunePlugin.h"
#include "NoteFxPlugin.h"
#include "Surface.h"
#include "Reference.h"
class MasterPlugin;
class KitPlugin;

struct Po16;
#include "Assist.h"
#include "GainStager.h"
#include "Match.h"
class Session : public ChangeBroadcaster
{
public:
    explicit Session (te::Engine&);
    ~Session() override;

    te::Engine& engine;
    struct ClockFollow; std::unique_ptr<ClockFollow> clockIn;   /* D4WN follows a MIDI clock (ClockIn.h) */
    std::unique_ptr<Po16> po16;   /* the Intech Studio PO16 and its 16 pots (Po16.h) */
    std::unique_ptr<te::Edit> edit;
    File file;

    /* tracks */
    Array<te::AudioTrack*> tracks() const;
    te::AudioTrack* beatTrack() const;                       /* the drum rack DRUMS shows: the selected one, else the last one picked */
    bool isRack (const te::AudioTrack&) const;
    int rackCount() const;
    bool rackIsFree (te::AudioTrack&) const;                   /* the built-in kit without a step yet: the first drum machine moves in there */
    te::AudioTrack* addMachine (const PluginDescription&);     /* a SWTD drum machine: into a free rack, else onto a BEAT track of its own */
    te::AudioTrack* newDrumRack();                             /* another BEAT rack with its own kit and pattern (FL Studio) */
    void rackToChannels();
    /* PAN and PITCH per step (K1T): 0..1, 0.5 = the lane's own; kept on the step channel, handed to the kit */
    float stepExtra (int ch, int st, bool pitch) const;
    void setStepExtra (int ch, int st, bool pitch, float v);
    /* K1T's sound locks: knobs (kit::Knob) with their own value on one step */
    std::map<int, float> kitLocks (int ch, int st) const;
    Array<int> kitLockSteps (int ch) const;
    void setKitLock (int ch, int st, int knob, float value);   /* value < 0: remove it; knob < 0: all of this step */
    uint32 lastLockEdit = 0;
    void pushStepExtras();
    void pushKeys();                                   /* PUMP on KICK / BEAT learns the rack's hits */
    void duckTo (te::AudioTrack&, int source);         /* QUICK FX: PUMP on, keyed to TEMPO / KICK / BEAT */
    /* IDEA (Ideas.cpp): pick a genre and what you want (parts, section, mood, energy, length, key, tempo) and get
       editable parts to start from - offline and free. Every MAKE IT is a new variation. */
    struct IdeaChoice
    {
        int genre = 0;                 /* ideaNames (0) */
        uint32 parts = 1u << 7;        /* bits of ideaNames (1): drums by default */
        int section = -1;              /* ideaNames (2): intro, verse, pre-chorus, chorus, bridge, main, build-up, drop, break, outro; -1 = none */
        int mood = 0, energy = 1;      /* ideaNames (3) / (4) */
        int bars = 4;                  /* 1, 2, 4, 8 */
        int key = -1;                  /* -1 = auto (the chord lane, else the mood's key), else 0..11 = C..B */
        bool tempo = false;            /* take the genre's tempo */
        int variation = 0;
        String toText() const;
        static IdeaChoice fromText (const String&);
        int bpm = 0;                   /* 0: somewhere in the genre's range */
    };
    enum IdeaPart { ipChords, ipPad, ipBass, ipLead, ipHook, ipCounter, ipArp, ipDrums, ipPerc, ipFill, ipRiser, ipCount };
    static const StringArray& ideaNames (int row);   /* 0 genres, 1 parts, 2 sections, 3 moods, 4 energy, 5 lengths, 6 keys */
    static String ideaGenreTempo (int genre);        /* "120-128 BPM" */
    String makeIdea (const IdeaChoice&);             /* returns what it made, for the status line */
    String makeIdea (const String& text, int variation);   /* words ("dnb bass") -> a choice; returns the first track's name */
    static String ideaGenreOf (const String& text);   /* the genre these words mean */
    static StringArray ideaWords (const String& text, IdeaChoice&);      /* typed into IDEA: sets what it understands, returns the rest */
    struct IdeaFit { int part = -1; bool drums = false; String name; te::EditItemID track; };      /* the picked track: BRUMMBAER is a bass, so a bass is suggested */
    IdeaFit ideaFit();
    static int ideaPartFor (const String& instrument);
    static uint32 ideaParts (const IdeaChoice&);
    int ideaOnto (const IdeaChoice&);                /* the part that goes onto the picked track, -1: none */
    void applyRockKit (KitPlugin&, bool metal);
    te::EditItemID ideaHome;                         /* where the last idea was asked for */
    void undoIdea();                                 /* AGAIN: the last idea's tracks and clips go */
    Array<te::EditItemID> ideaTracks, ideaClips;     /* what the last idea made: new tracks / clips on your own track */
    te::StepClip* stepClip() const;
    te::AudioTrack* selectedTrack() const;
    void selectTrack (te::AudioTrack*);
    te::MidiClip* selectedClip() const;
    void selectClip (te::MidiClip*);
    te::AudioTrack* addTrack (const PluginDescription* instrument);   /* null: the built-in 4AM synth */
    void setInstrument (te::AudioTrack&, const PluginDescription*);
    GatePlugin* gateOf (te::AudioTrack*) const;                        /* audio tracks only (voice, guitar): made when first needed */
    GatePlugin* ensureGate (te::AudioTrack&);
    PrePlugin* preOf (te::AudioTrack*) const;                          /* PRE: gain, gate and EQ in front of the inserts, made when first needed */
    PrePlugin* ensurePre (te::AudioTrack&);
    PumpPlugin* pumpOf (te::AudioTrack*) const;
    PumpPlugin* ensurePump (te::AudioTrack&);
    void pumpAllLike (te::AudioTrack& from);    /* same pump on every instrument track */
    void pumpAllOff();   /* PUMP: ducks in time, last before the fader */  /* swap the track's instrument (null: 4AM) */
    te::AudioTrack* addAudioTrack();
    /* audio files (WAV, AIFF, FLAC, MP3, OGG) as clips: the first onto `onto` at `beat` (an instrument track, the BEAT
       or none: a new audio track below), more files each on a new track below; returns how many landed */
    int importAudio (const Array<File>&, te::AudioTrack* onto, double beat, int format = 0);   /* format of a new track: 1 mono, 2 stereo */
    static bool isAudioFile (const File& f) { return f.hasFileExtension ("wav;aif;aiff;flac;ogg;mp3"); }
    /* a MIDI file (e.g. a pattern dragged out of a plugin) becomes a MIDI clip where it was let go */
    int importMidi (const Array<File>&, te::AudioTrack* onto, double beat);
    static bool isMidiFile (const File& f) { return f.hasFileExtension ("mid;midi"); }
    /* DAWless: a hardware instrument is a track whose notes go out to a MIDI port and whose sound comes back in
       through an interface input (one insert does both, latency compensated) */
    te::AudioTrack* addHardware (const var& device);                  /* an entry of res/devices.json */
    Array<te::AudioTrack*> hardwareTracks() const;
    static bool isHardware (te::AudioTrack&);
    te::InsertPlugin* hardwareOf (te::AudioTrack&) const;
    int channelOf (te::AudioTrack&) const;
    void setChannel (te::AudioTrack&, int);
    StringArray midiOutputs() const;
    void setHardwareOut (te::AudioTrack&, const String& midiOut);
    void setHardwareIn (te::AudioTrack&, const String& audioIn);
    void setClockOut (const String& midiOut, bool on);
    bool isClockOut (const String& midiOut) const;
    int importW1r3d (const File&, const Array<var>& library);           /* returns the number of devices added */

    /* EXTERNAL SYNTHS (External.cpp): a real synth beside the computer is a track like any other. Its notes go out on a MIDI
       port, its sound comes back in through the interface - or it stays outside, then the track only sends notes */
    static PluginDescription externalDesc (const String& midiOut);      /* how the instrument menus name it */
    static constexpr const char* anyExternal = "EXTERNAL SYNTH";          /* (as a name: on the first port that is free) */
    static bool isExternalDesc (const PluginDescription& d) { return d.fileOrIdentifier == "d4wn-external"; }
    te::AudioTrack* addExternal (const String& midiOut);                /* empty: its port is chosen later */
    void makeExternal (te::AudioTrack&, const String& midiOut);         /* the instrument of this track from now on */
    String freeExternalPort() const;
    StringArray externalPorts() const;                                  /* MIDI outputs without the controllers' own ports */
    String externalUser (const String& midiOut, const te::AudioTrack* notThis) const;   /* the track that plays on it already */
    bool externalIsThere (te::AudioTrack&) const;                       /* its MIDI port is plugged in */
    bool externalHears (te::AudioTrack&) const;                         /* its sound comes in */
    int channelSetting (te::AudioTrack&) const;                         /* 1..16, 0: as it is played (MPE) */
    double externalMs (te::AudioTrack&) const;                          /* how late the synth answers */
    void setExternalMs (te::AudioTrack&, double);
    Array<te::AudioTrack*> unheardExternals() const;                    /* what an export would miss: it cannot hear them */
    /* what is played for it: the song from its first beat to its last note, only the loop, or from the playhead until STOP (a synth that plays its own sequencer
       has no notes here, and nobody knows where it ends). Auto: the song when there are notes, else the loop, else until STOP. What was recorded elsewhere stays */
    enum ExternalPart { extAuto, extSong, extLoop, extOpen };
    void recordExternals (const Array<te::AudioTrack*>&, std::function<void()> then = {}, ExternalPart = extAuto);   /* plays it once and keeps their sound */
    static double lastNoteOf (te::AudioTrack&);                         /* where its clips of notes end, in seconds; 0: there are none */
    te::AudioTrack* externalSound (te::AudioTrack&) const;              /* the track with its recorded sound */
    void setExternalLive (te::AudioTrack&, bool live);                  /* the synth itself, or its recorded sound */
    void measureExternal (te::AudioTrack&);                             /* finds externalMs by itself */
    struct ExternalJob { virtual ~ExternalJob() = default; bool measures = false; te::EditItemID track; float progress = 0; virtual bool isOn (te::EditItemID) const = 0; };
    std::unique_ptr<ExternalJob> externalJob;                           /* runs right now: a recording or a measurement */
    void stopExternalJob();
    bool placeExternalSound (te::AudioTrack&, const File&, double from = 0, double length = 0, bool whole = true);   /* (External.cpp) */
    void tendExternals();                                               /* a few times a second: channel, delay, ports that come and go */
    static bool isDawPortName (const String&);
    /* RECORD A SYNTH (Copycat.cpp): C0PYC4T plays and records it, so that it can become a plugin */
    static inline const Identifier forPluginID { "d4wnForPlugin" };       /* the panel shows that page */
    static bool isCopycat (const te::Plugin&);
    std::unique_ptr<PluginDescription> copycatPlugin() const;           /* installed? */
    StringArray copycatSynths();                                        /* the ones it knows */
    String copycatPort();                                               /* a free port with a synth on it that C0PYC4T knows, else any free one */
    String copycatSynth (te::AudioTrack&) const;                        /* the one that was chosen, or what its port is called like */
    void setCopycatSynth (te::AudioTrack&, const String&);
    te::ExternalPlugin* copycatAt (te::AudioTrack&) const;              /* the C0PYC4T that has this synth right now */
    String lendToCopycat (te::AudioTrack&);                             /* what is missing for it, or nothing: it opens */
    void takeFromCopycat (te::AudioTrack&);
    void tendCopycat();
    void lendPorts (const StringArray&);
    void wakeAfterCopycat (te::AudioTrack&);
    StringArray copycatHas; int copycatTick = 0, copycatGone = 0; te::Plugin::Ptr copycatNew;   /* (on its way into its track) */
    String externalSig;
    StringArray externalPlaying;                                    /* mic, guitar, hardware synth */
    void deleteTrack (te::AudioTrack*);
    static bool isInstrumentTrack (te::AudioTrack&);
    StringArray audioInputs() const;                                    /* names of the interface inputs (opens them first) */
    void openAudioInputs() const;                                       /* mic / interface inputs, only when a song needs them */
    String inputOf (te::AudioTrack&) const;
    void setInput (te::AudioTrack&, const String&);
    bool isMonoInput (const String& name) const;
    te::AudioTrack* addAudioTrack (bool mono);                   /* with the first input of that kind */
    enum Monitor { monitorArmed = 0, monitorOn = 1, monitorNever = 2 };   /* the speaker on an audio track: hear its input, with its effects and sends */
    static StringArray clickSounds() { return { "CLASSIC", "WOOD", "STICK", "BEEP", "COWBELL", "SOFT" }; }
    int clickSound() const;
    void setClickSound (int);
    int monitorOf (te::AudioTrack& t) const { return (int) t.state.getProperty ("d4wnMonitor", 0); }
    void setMonitor (te::AudioTrack&, int);
    bool hearsInput (te::AudioTrack& t) const { const int m = monitorOf (t); return m == monitorOn || (m == monitorArmed && isArmed (t)); }
    void routeInput (te::AudioTrack&);                           /* its input, and no other, plays into this track */
    int clipsToNewTrack (const Array<te::Clip*>&);               /* dropped under the last track: a new one with the same sound; how many tracks it made */
    te::AudioTrack* notesFrom (te::AudioTrack&) const;           /* this track plays the notes of that one as well */
    bool setNotesFrom (te::AudioTrack&, te::AudioTrack* giver);  /* false: it would go round in a circle */
    void setLaneNote (int ch, int note);                         /* the note a drum lane plays, in every pattern */
    /* all of them at once. Only where the notes are yours to choose: the K1T and a linked machine keep their own */
    bool ownNotes() const;
    Array<int> laneNotes() const;
    void setLaneNotes (const Array<int>&);                       /* lane by lane; 0, or a shorter list: that one stays */
    int moveLaneNotes (int semitones);                           /* the whole set, its distances stay; how far it went */
    Array<int> notesRemembered (const String& instrument) const; /* what this instrument had last, in any song */
    static Array<int> usualNotes();                              /* the K1T's: C1, D1, D#1 ... */
    Array<te::StepClip*> rackPatterns() const;                   /* the rack's patterns in the song and in LIVE */
    te::MidiClip* addClip (te::AudioTrack&, te::BeatPosition start, te::BeatDuration length);

    /* plugins: our own (swtdr34mz) first */
    Array<PluginDescription> swtdInstruments() const, otherInstruments() const, swtdEffects() const, otherEffects() const;
    static String formatIfTwice (const Array<PluginDescription>& list, const PluginDescription&);      /* "AU", "VST3": only if the list has it in another format too */
    te::Plugin* addEffect (te::Track&, const PluginDescription&, te::Plugin* before = nullptr);   /* before: that place in the chain, else at its end */
    /* STIMMBRUCH, the voice tuner that is built in: listed with our effects */
    static PluginDescription voiceTuneDesc();
    static bool isVoiceTune (const PluginDescription& d) { return d.pluginFormatName == "D4WN" && d.fileOrIdentifier == "voicetune"; }
    void feedVoices();   /* the song's keys and its chords go to every STIMMBRUCH */
    std::unique_ptr<class SongEar> songEar;                                 /* hears the key of loops and recordings ahead (SongEar.h) */
    /* CLIP FX: effects on one clip only. An audio clip / sample carries them itself; a MIDI clip sounds through its
       track's instrument, so it moves onto a copy of its track (same instrument, same inserts) - its own chain */
    te::Plugin* addClipEffect (te::Clip&, const PluginDescription&);
    te::AudioTrack* clipOnOwnTrack (te::Clip&);
    /* plugin files dropped in or opened one by one: only these files are scanned (no folder scan), remembered for next time */
    static bool isPluginFile (const File&);
    Array<PluginDescription> scanPluginFiles (const Array<File>&);
    bool readCards();                                                 /* what the plugins say about themselves (Card.h): the new and the changed ones. True: something is different */
    void usePluginFiles (const Array<File>&, te::AudioTrack* onto);   /* instruments: new track (or onto's instrument), effects: onto / selected track */
    static bool isSwtd (const PluginDescription&);
    static bool isSwtdPlugin (te::Plugin&);

    /* transport */
    void togglePlay();
    void toggleLoop();        /* without a range yet: four bars from the playhead */
    void stop();
    void toggleRecord();
    /* KEYS: the computer keyboard as a MIDI keyboard (no keyboard with you). It plays through a virtual MIDI input,
       so the selected track hears it and REC records it like any keyboard */
    std::function<void()> beforeSongGoes;   /* MainView: the floating plugin windows close before the song is freed */
    bool computerKeys = false;
    std::shared_ptr<bool> aliveFlag = std::make_shared<bool> (true);   /* for delayed calls: gone with the session */
    int keysOctave = 4;                  /* the A key is C of this octave (C4 = 60) */
    int keysVelocity = 100;
    void setComputerKeys (bool on);
    void wantKeysInput();                 /* the virtual input is there (KEYS and KEYBOARD play through it) */
    void keysNote (int note, bool on, int velocity = -1);      /* no velocity: keysVelocity */
    std::array<bool, 128> keysDown {};    /* what KEYS and KEYBOARD hold right now, to be seen on the keys */
    static bool isKeyboard (const te::InputDevice&);
    /* two keyboards, two tracks: a track may listen to one keyboard only (empty: every keyboard, while it is selected). That keyboard
       then plays this track always, selected or not, and no other one. Kept in the song */
    String keysOf (te::AudioTrack&) const;
    void setKeys (te::AudioTrack&, const String& keyboard);
    struct Port { String name; bool on = true, keyboard = true; te::AudioTrack* plays = nullptr;    /* plays: only this track (none: the selected one) */
                  int use = 3; bool daw = false; double clock = 0; };                                 /* use: midiuse::notes | knobs | sync; clock: the tempo it sends (0: none) */
    std::vector<Port> midiPorts() const;                              /* every MIDI input, for SETUP and the IN menu */
    void setPortOn (const String& name, bool on);                     /* kept for every song */
    static bool portIsOn (const String& name) { return portUse (name) != 0; }
    static int portUse (const String& name);                          /* what D4WN takes from it (ClockIn.h): NOTES, KNOBS, SYNC */
    void setPortUse (const String& name, int use);                    /* SYNC: only one at a time */
    String clockMaster() const;                                       /* the port D4WN follows (empty: D4WN keeps the time) */
    bool clockLeads() const;                                          /* ... and its clock is running in now */
    static String shortPort (const String& name);                     /* "Launchkey Mini MK4 37 MIDI" -> "MINI MK4 37" */
    te::AudioTrack* keyboardOwner (const String& keyboard) const;
    void routeKeyboards();
    static StringArray& testOutputs() { static StringArray a; return a; }     /* self-tests: names that stand in for MIDI outputs */
    static StringArray& testKeyboards() { static StringArray a; return a; }   /* self-tests: virtual inputs that count as keyboards */
    /* how a MIDI take lands (Cubase): MERGE plays over what is there (with LOOP: every round is heard at once),
       REPLACE overwrites it, STACKED keeps every take in its own lane under the track (the newest plays) */
    enum RecMode { recMerge = 0, recReplace = 1, recStacked = 2, recOnce = 3 };   /* ONE TAKE: one round of the LOOP is recorded, then it just plays */
    int recMode() const;
    void setRecMode (int);
    static String recModeName (int m) { return m == recReplace ? "REPLACE" : m == recStacked ? "STACKED" : m == recOnce ? "ONE TAKE" : "MERGE"; }
    te::AudioTrack* armForRecord();
    static bool starterContent;   /* tests only: new songs get a groove and chords; for users a new song is empty */
    double songSeconds() const;            /* where the last clip ends */
    int uiSetting (const String& key, int fallback) const;   /* small UI things kept between starts (zone height ...) */
    void setUiSetting (const String& key, int value);   /* nothing armed: the selected track gets armed (its keyboard or input), like Cubase */
    /* R3W1ND: D4WN always keeps the last minutes of every input; this turns them into clips */
    String catchLastMinutes();
    static constexpr double rewindSeconds = 120.0;
    static double rewindFor (int inputs, double rate);   /* fewer seconds when an interface has very many inputs */
    void fitRewind() const;
    /* MIDI CAPTURE: the last thing played on a keyboard (REC or not) becomes a MIDI clip on the selected
       instrument track - where it was played if the song ran, else from the playhead's bar (MidiCapture.h) */
    String captureMidi();
    void setArmed (te::AudioTrack&, bool);
    bool isArmed (te::AudioTrack&) const;
    double bpm() const;
    void setBpm (double);                     /* by hand; while a MIDI clock leads it stays the clock's */
    void takeBpm (double);
    double beatsNow() const;          /* the playhead in beats */
    te::BeatDuration loopLength() const;

    /* files */
    void save();
    void saveTo (const File&);                    /* save as: the song lives there from now on */
    bool isUntitled() const { return file.getFileNameWithoutExtension() == "Untitled"; }
    bool unsaved() const { return edit != nullptr && edit->hasChangedSinceSaved(); }
    /* a new song is written to disk the moment it starts. Never saved by you after that (left untouched, or closed
       with DON'T SAVE)? Then it goes again - file, its folder if nothing else is in it, its line on the start screen */
    File fresh, freshAudio;
    bool savedSince = false;                /* a song brought back from its copy was saved by hand meanwhile */
    void markFresh() { fresh = file; }
    void dropFresh();
    /* crash safety: a copy every two minutes in Songs/Autosave, gone again after a clean quit */
    static File autosaveFolder() { return songsFolder().getChildFile ("Autosave"); }
    void autosave();
    void clearAutosave();
    StringArray autosaved;   /* the autosave files written in this session */
    bool restoreAutosave (const File&);
    bool load (const File&);
    /* PACK SONG (SongPack.cpp): one file with the song, its audio and the presets of its SWTD plugins; load() opens it */
    bool packSong (const File& to, bool presets);
    File unpackSong (const File& pack);
    File unpackSong (const File& pack, const File& parent, const String& name);
    struct Packed { bool ok = false; int audio = 0, presets = 0, gone = 0; };
    Packed writePack (ValueTree song, const File& to, bool presets, const String& about);
    /* MY TEMPLATES (SongPack.cpp): a song kept as the start of others, with its samples; without clips: its tracks and all that is on them */
    struct Template { File file; String name, sig; int tracks = 0; double bpm = 120.0; bool clips = false; Array<Colour> colours; };
    static File templatesFolder();
    static std::vector<Template> templates();
    bool saveTemplate (const String& name, bool withClips);
    bool songFromTemplate (const File& tpl, const File& parent, const String& name);
    String templateOfSong() const;                                    /* the name of the template it was started from, or "" */
    String whatIsMissing();
    /* over the tracks: MUTE and SOLO of every track at once; off, and once more as it was before */
    bool anyMuted() const, anySolo() const; void allMutes(), allSolos();
    void setReading (bool); void setWriting (bool);                   /* READ: does the automation move the knobs; WRITE (AUTO): are knobs written */
    Array<te::EditItemID> mutesBefore, solosBefore;
    StringArray soloed() const;                                       /* the tracks and groups on SOLO: while there is one, all others are silent */
    void soloOff();
    void newSong();
    void retireSong();   /* stop the song and close its automation writing, before it is freed */
    static File songsFolder();
    static void setSongsFolder (const File&);   /* SETUP > SONGS: the default for new songs (empty = Documents/D4WN) */
    static File songsFolderSetting();
    static Array<File> recentSongs();          /* newest first, only files that are still there */
    static void forgetRecent (const File&);                   /* off the start screen's list (the file stays) */
    static void noteRecent (const File&);

    /* BEGINNER keeps it as simple as GarageBand, PRO shows everything (Cubase); chosen per song at the start */
    enum class Mode { unset, beginner, pro };
    Mode mode() const;
    void setMode (Mode);
    bool pro() const { return mode() != Mode::beginner; }

    /* what the song is about, chosen at the start (GarageBand style); D4WN shows only what belongs to it */
    enum Focus { beats = 1, synths = 2, voice = 4, guitar = 8, hardware = 16, emptySong = 1 << 12 };   /* emptySong: no tracks, everything shown */
    int focus() const;
    void setupSong (int focus, Mode);
    bool shows (Focus f) const { return pro() || (focus() & f) != 0; }

    /* the mastering chain on the master bus: STR34M1X is built in when it is installed */
    void ensureMastering();
    static bool isMasteringPlugin (const te::Plugin&);   /* not removable: D4WN MASTER, STR34M1X */
    static bool isStreamPlugin (const te::Plugin&);
    MasterPlugin* masterPlugin() const;

    /* every channel has a built-in strip: a parametric EQ and a compressor with four characters, off until switched on */
    enum CompType { glue = 0, drums, synth, vox, channel, numCompTypes };
    static const char* compTypeName (int);
    void ensureChannelStrip (te::PluginList&);
    /* LOW CUT (the EQ's high-pass as one button) and PRINT (takes with the channel's sound in them): Print.cpp */
    float lowCutOf (te::AudioTrack&) const;                /* Hz, 0 = off */
    void setLowCut (te::AudioTrack&, float hz);
    void toggleLowCut (te::AudioTrack&);
    float lowCutShown (te::AudioTrack&) const;             /* the frequency, also while it is off */
    void moveLowCut (te::AudioTrack&, float hz);           /* while dragging: no message, no undo step of its own */
    bool canPrint (te::AudioTrack&) const;                 /* tracks that record audio */
    bool isPrinting (te::AudioTrack&) const;
    void setPrinting (te::AudioTrack&, bool);
    te::AudioTrack* printTrackOf (te::AudioTrack&, bool make);
    bool printClip (te::WaveAudioClip&);
    File printedFile (te::AudioTrack&, const File& source, String& what) const;
    void printTakes();
    StripEqPlugin* eqOf (te::AudioTrack*) const;           /* null track: the master */
    te::CompressorPlugin* compOf (te::AudioTrack*) const;
    static int compType (te::CompressorPlugin&);
    static float compAmount (te::CompressorPlugin&);
    static void setComp (te::CompressorPlugin&, int type, float amount);
    static float compDepth (int type);                                     /* how far AMOUNT 100 % pulls the threshold down */
    static void markComp (te::CompressorPlugin&, int type, float amount);  /* only what the knob and the name show */
    void stepBack (bool forward = false);                                  /* UNDO / REDO, heard at once */
    std::unique_ptr<Assistant> assist;                                     /* ASSIST: listens to a channel and sets its strip */
    std::unique_ptr<VoiceDuck> duck;                                       /* VOICE DUCK: the music steps back while you talk */
    void setVoiceDuck (bool on);
    bool isVoiceTrack (te::AudioTrack&) const;                             /* you hear the microphone of VOICE DUCK through this track */
    bool duckTended = false;
    void tendDuck();                                                       /* a few times a second: which faders go down */
    std::unique_ptr<GainStager> gain;                                      /* AUTO GAIN: measures every channel and sets the GAIN in its PRE */
    match::Tender matches;                                                 /* MATCH: effects as loud as without them */
    std::function<void()> openGain;                                        /* the window: MainView */
    static bool isStripPlugin (const te::Plugin&);
    static bool isHiddenPlugin (const te::Plugin&);   /* strip + safety: not shown as inserts */
    Colour colourOf (te::AudioTrack&) const;

    /* SOUND LOCKS (Elektron's parameter locks): a knob of the BEAT track's instrument set to its own value on one
       step. Stored with the pattern, played as step automation written onto the parameter. */
    te::Plugin* beatInstrument() const;                               /* the BEAT track's sound source */
    void setBeatInstrument (const PluginDescription*);                /* null: back to the built-in kit */
    /* K1T: the built-in drum sampler of the BEAT track (a pad per lane) */
    KitPlugin* kit() const;
    static void applyKitStyle (KitPlugin&, int style);                /* K1T sounds: HOUSE, TECH HOUSE, FUTURE, BIG ROOM, AFRO */
    static const char* kitStyleName (int);
    static void applyAnalogKit (KitPlugin&);                         /* the analog-style voices on the first eight lanes */
    static void applyErrorKit (KitPlugin&, int which);                /* ERROR KIT (LXR engine): ERROR HOUSE, 808, TECHNO, ELECTRO, GLITCH */
    static int numErrorKits();
    static const char* errorKitName (int);
    String importLxrKit (const File&);                                 /* an LXR-02 kit (.SND) on the ERROR KIT; its name, empty if it failed */
    te::AudioTrack* addBeatTrack();                                   /* a BEAT track with kit and pattern */
    void setUpBeatTrack (te::AudioTrack&);
    int beatLane = 0;
    const Array<te::MidiNote*>* noteSelection = nullptr;               /* the key editor's selected notes (for the inspector) */
    std::vector<std::function<void()>> beforeSongChange;             /* let go of the old song's plugins (docked editors) */                                                 /* the rack lane the inspector shows */
    KitPlugin* ensureKit();                                           /* an old song's sampler becomes a kit */
    te::Plugin::Ptr newKit (bool withDrums);
    int freeLaneNote (int lane = -1) const;
    bool sliceLoop (const File&, const std::vector<double>& startsSeconds, double loopSeconds, double bpm, bool replace);
    void duplicateLane (int ch);
    void laneToOwnTrack (int ch);
    /* SWTD Link: a SWTD drum machine as BEAT instrument names the rack's lanes, gives each voice its own knobs and
       hands over its pattern; its own sequencer goes quiet, the rack plays it */
    const std::vector<swtd::link::Voice>& linkVoices() const { return link; }
    ValueTree linkState();                                            /* what the linked machine says about itself now (self-tests) */
    void setLinkState (const std::function<void (ValueTree&)>&);      /* as if it was changed on its panel (self-tests) */
    bool linked() const { return ! link.empty(); }
    bool connectLink (bool importPattern);                            /* false: the instrument has no SWTD Link */
    void importLinkPattern();
    /* a machine that hands over all its patterns and its song (DICHT): BEAT leads. The song is laid out once, a clip for
       every part; a clip knows its pattern (d4wnPat), clips with the same pattern share their steps, and the machine's
       panel shows the same. What notes cannot carry (automation, ratchets, swing) the machine adds itself. */
    Array<te::StepClip*> stepClips() const;                           /* BEAT's, in the order of the song */
    bool linkHasSong() const { return linkDetails && ! linkParts.empty() && rackPlays(); }
    void layOutLinkSong();
    void ownPattern (te::StepClip&);                                  /* this clip leaves the others alone from now on */
    /* REPEAT: a pattern runs round and round in its clip (as it always was), or every bar of the clip has steps of its
       own (how new songs start). Then the pattern is as long as the clip */
    static bool repeats (te::StepClip& c) { return ! (bool) c.state.getProperty ("d4wnOnce", false); }
    bool canRepeat (te::AudioTrack&) const;                    /* there is a pattern, and no linked machine that has its own */
    bool repeats (te::AudioTrack&) const;
    void setRepeat (te::AudioTrack&, bool);                    /* nothing sounds different by it, if it can be helped */
    std::vector<int> patternLengths (const te::Clip*) const;
    bars::Sig sigAt (const te::Clip* c) const { return edit != nullptr ? bars::at (*edit, c != nullptr ? c->getStartBeat().inBeats() : 0.0).sig : bars::Sig(); }
    int barSteps() { return sigAt (stepClip()).steps(); }   /* a page of steps is a bar: 16 in 4/4, 14 in 7/8 */
    void setPatternLength (te::StepClip&, int steps);          /* shorter than the clip: then it repeats */
    void fitPatterns();
    static int stepsOfClip (te::StepClip&);                    /* how many steps reach to the clip's end, in whole bars */
    /* where step 1 lies: before the clip's start when its left part was cut off */
    static double patternStart (te::StepClip& c) { return c.getStartBeat().inBeats() - c.getOffsetInBeats().inBeats(); }
    String repeatTest();
    te::StepClip* addPattern (te::AudioTrack&, double start, double beats);   /* an empty pattern on a rack's track, up to the next one */
    int clipPattern (te::StepClip& c) const { return linkDetails ? (int) c.state.getProperty ("d4wnPat", -1) : -1; }
    void pollLink();
    void syncAutomationMode();
    /* A knob with automation, turned by hand while nothing is written (AUTO off, or stopped): its automation steps
       aside (the curve is bypassed) and the knob stays where you put it - as in other DAWs. Writing into it (AUTO on,
       playing) or "automation back on" (right-click AUTO) brings it back. */
    struct AutoOverride : te::ParameterChangeHandler::Listener, private Timer
    {
        Session& s;
        explicit AutoOverride (Session& ss) : s (ss) {}
        void pluginParameterChanged (te::AutomatableParameter&, bool isFollowingAutomation) override;
        /* A on, a knob touched: its lane shows. Collected for a moment: a preset moves many knobs, that is no touch */
        struct Touch { te::EditItemID track, plugin; String param; };
        std::vector<Touch> touches;
        void touched (te::AutomatableParameter&);
        void timerCallback() override;
    };
    AutoOverride autoOverride { *this };
    te::Edit* overrideOn = nullptr;               /* the edit the listener is attached to */
    void attachAutoOverride();
    /* a knob the plugin moved: was it a hand (its gesture, a controller's knob), or the plugin itself (its sequencer, a kit)? */
    static bool byHand (te::AutomatableParameter&, int what);
    static bool autoOn (te::AudioTrack&);                       /* A: its automation is shown (TRACK or BEAT) */
    static te::AutomatableParameter* laneParam (te::AudioTrack&);   /* the knob picked or last touched, or none */
    int overriddenCount() const;                  /* knobs whose automation stepped aside */
    void reenableAutomation();                                        /* AUTO: tracks write, else they read */
    void previewLane (int ch);
    /* M / S per rack lane: a muted lane plays note 0 (nothing), its own note is kept on the channel */
    bool laneMuted (int ch) const;
    void setLaneMuted (int ch, bool);
    void soloLane (int ch);                                           /* again on the soloed lane: all back on */
    int laneNote (int ch) const;                                      /* the lane's own note, muted or not */                                        /* hear one lane of the rack (stopped only) */                                                  /* edits made in the machine's own window come over */
    float drumsPerBar();   /* how busy the beat is: hits per bar in the racks and on SWTD drum machines (0 = no beat) */
    static bool isLinkMachine (const String& name);                   /* the SWTD drum machines that speak SWTD Link */
    bool rackPlays() const;                                           /* false: the machine's own sequencer plays (default) */
    void setRackPlays (bool);
    /* SWTD Link sampleIn: a machine that takes samples from D4WN (its name, empty: none) and handing it one */
    String sampleTarget (te::Plugin*);
    bool handSample (te::Plugin*, const File&);
    struct Lock { int ch, st; String param; float value; };          /* value 0..1 of the parameter's range */
    Array<Lock> locks() const;
    std::optional<float> lockAt (int ch, int st, const String& param) const;
    void setLock (int ch, int st, const String& param, float value);
    void removeLock (int ch, int st, const String& param);
    void removeLocks (int ch, int st);
    void applyLocks();

    /* SENDS: two shared effect tracks, REVERB (bus 0) and DELAY (bus 1), created the first time a send is turned up */
    enum { busReverb = 0, busDelay = 1 };
    float sendLevel (te::AudioTrack&, int bus) const;            /* 0..1 fader position */
    void setSendLevel (te::AudioTrack&, int bus, float);
    te::AudioTrack* returnTrack (int bus, bool create);
    static bool isReturnTrack (te::AudioTrack&);
    static const Identifier& returnProperty();
    /* SIDECHAIN: one track's compressor ducks under another track (kick -> bass) */
    void setSidechain (te::AudioTrack& target, te::AudioTrack* source);   /* null: off */
    te::AudioTrack* sidechainOf (te::AudioTrack&) const;

    /* ARRANGER: named song sections (INTRO, VERSE, DROP ...) that move, duplicate and delete with everything in them */
    Array<te::Clip*> sections() const;
    te::Clip* addSection (double startBeat, double lengthBeats);
    void duplicateSection (te::Clip&);
    void deleteSection (te::Clip&);
    void moveSection (te::Clip&, bool later);        /* swaps it with its neighbour */
    void loopSection (te::Clip&);
    /* F1N1SH (SongFinish.cpp): a song out of the loop */
    struct FinishLoop
    {
        double start = 0, barBeats = 4;                 /* beats */
        int bars = 0, bar = 0;                          /* how many, the first one's number (0 is bar 1) */
        bool fromLoop = false, more = false;            /* LOOP was on; there is more on the timeline than this */
        std::vector<finish::Track> tracks;
        Array<te::EditItemID> ids;
        String ownSequencer;                            /* a machine that plays its own pattern, whatever the clips say */
    };
    FinishLoop finishLoop() const;
    bool finishSong (const FinishLoop&, const finish::Plan&);   /* one step to undo */

    /* LIVE: performance effects on the mix, scene mixes and morphing, the flow from scene to scene */
    PerformPlugin* perform();
    ReferencePlugin* reference();                               /* on the master, after mastering, before the ear protection */
    /* MONITOR (the MIX room): what you hear, measured; speaker sets; two versions of the mix */
    class MonitorPlugin* monitor();                             /* on the master, after the reference, before the ear protection */
    int speakerSet() const;                                     /* 0 MAIN, 1 ALT, 2 PHONES */
    bool selectSpeakers (int set);                              /* false: that set has no output yet */
    String speakerOutput (int set) const;                       /* the output's id ("" = not set) */
    void setSpeakerOutput (int set, const String& outputId);
    float speakerTrim (int set) const;
    void setSpeakerTrim (int set, float db);
    StringArray outputNames() const;                            /* id|name of every output of the interface */
    int mixVersion() const;                                     /* A/B: 0 = A, 1 = B */
    bool hasMixVersion (int v) const;
    void selectMixVersion (int v);                              /* keeps the one you leave, brings back the other */
    void copyMixVersion();                                      /* the one you hear onto the other */
    te::Plugin* streamPlugin() const;                            /* STR34M1X on the master, if installed */                                   /* on the master, made when first needed */
    struct Mix { Array<float> db, pan; Array<float> sendA, sendB; };
    Mix currentMix() const;
    void applyMix (const Mix& a, const Mix& b, float t);         /* t 0..1 between two mixes */
    void storeSceneMix (int scene);
    std::optional<Mix> sceneMix (int scene) const;
    struct SceneFlow { int bars = 0; int then = -1; };          /* bars 0: stays; then -1 next, -2 random, -3 stop, else that scene */
    SceneFlow sceneFlow (int scene) const;
    void storeSceneChords (int scene);                          /* the CHORD MODE set the scene switches to */
    void recallSceneChords (int scene);
    bool sceneHasChords (int scene) const;
    /* PERFORMANCE -> SONG: scene launches while recording become an arrangement */
    void logSceneLaunch (int scene, double beat);
    void startPerformance();
    void finishPerformance (int numScenes);                     /* writes the arrangement, arranger sections included */
    bool recordingPerformance() const { return perfOn; }
    /* a copy of a clip in a LIVE slot, or on a track at a beat; what fits: patterns on drum racks, notes on instruments, audio on audio tracks */
    Array<te::AudioClipBase*> audioClips() const;
    te::Clip* copyClipTo (te::Clip&, te::ClipOwner&, double beat);
    bool clipFits (te::Clip&, te::AudioTrack&);
    void toLaunchkey (const MidiMessage&);                      /* to its DAW port */
    int clipsToSlots();                                         /* the selected arrangement clips, each into its track's first free live slot */
    te::Clip* mutateClip (te::Clip&, int intoScene);           /* a variation in another slot of the same track */
    void setSceneFlow (int scene, SceneFlow);

    /* CHORD MODE: the selected track plays chords and a melody that follows them (ChordMode.h) */
    void setChordMode (bool on);
    bool chordModeOn() const { return chordmode::Shared::get().on.load(); }
    void placeChordMode();
    /* the plugged-in controller (Surface.h): found by name, knobs follow the selection */
    /* EXPORT: the song (with mastering), stems (one WAV per track, no mastering) or one track bounced in place.
       Renders on a background thread, one after the other; progress shows in the help line. */
    void exportSong (const File& wav);
    void exportStems (const File& folder);
    void bounceInPlace (te::AudioTrack&);
    void renderPiece (const File& wav, te::TimeRange, std::function<void (const File&)> done);   /* a stretch of the song as you hear it (BL1ND) */
    bool stillMaking() const;                                   /* warped and stretched clips whose file is not there yet */
    bool exporting() const { return renderHandle != nullptr || ! renderQueue.empty() || renderHold != nullptr; }
    void cancelExport();
    bool revealExports = true;
    te::Renderer::Parameters renderParamsFor (const File& f, bool master, te::AudioTrack* only) { auto p = renderParams (f, master); if (only != nullptr) p.tracksToDo = te::toBitSet ({ only }); return p; }
    /* SNAP and GRID for the arrangement and the key editor (kept in the song) */
    bool snapOn() const { return edit != nullptr && (bool) edit->state.getProperty ("d4wnSnap", true); }
    double gridBeats() const { return edit != nullptr ? (double) edit->state.getProperty ("d4wnGrid", 1.0) : 1.0; }
    void setSnap (bool on) { edit->state.setProperty ("d4wnSnap", on, nullptr); changed(); }
    void setGrid (double g) { edit->state.setProperty ("d4wnGrid", g, nullptr); edit->state.setProperty ("d4wnSnap", true, nullptr); changed(); }
    double snapBeat (double b) const { return snapOn() ? bars::snap (*edit, b, gridBeats()) : b; }
    double gridLen (double at) const { const double g = gridBeats(); return bars::isBar (g) ? bars::at (*edit, at).len() : g; }   /* one step of the grid there, in beats */
    /* the time signature from this beat's bar on (or of this bar alone); the notes and clips stay where they are */
    void setTimeSig (double beat, bars::Sig, bool thisBarOnly = false);
    std::function<void()> barsHeld();
    void oneTimeSig (bars::Sig);                            /* no more changes: the whole song in this one */
    bars::Sig timeSig() const { return bars::at (*edit, jmax (0.0, beatsNow())).sig; }
    void insertBars (double beat, double beats, double copyOf = -1);   /* empty room for every track, the signatures move along (copyOf: with the signatures from there) */
    void deleteBars (double beat, double beats);
    std::pair<double, double> dragLoop (int grab, double a, double b, double by) const;   /* 1 its start, 2 its end, 3 all of it */
    void moveTrackNextTo (te::AudioTrack& moving, te::AudioTrack& target, bool after);
    te::TrackInsertPoint endOfSong() const;
    /* right after a track, in its own group (te's TrackInsertPoint (t, false) puts it before a first track) */
    static te::TrackInsertPoint after (te::Track& t) { return te::TrackInsertPoint (t.getParentTrack(), &t); }                       /* after the last top-level track */
    /* GROUPS (Cubase folder + group channel, Bitwig group track): members play through the group's fader and effects */
    Array<te::FolderTrack*> groups() const;
    te::FolderTrack* groupOf (te::Track&) const;
    Array<te::FolderTrack*> groupChain (te::Track&) const;      /* its groups, outermost first */
    Colour groupColour (te::FolderTrack&) const;
    te::FolderTrack* makeGroup (const Array<te::AudioTrack*>& members, const String& name);
    void addToGroup (te::AudioTrack&, te::FolderTrack&);
    void leaveGroup (te::AudioTrack&);
    void ungroup (te::FolderTrack&);
    bool groupClosed (te::FolderTrack&) const;
    void setGroupClosed (te::FolderTrack&, bool closed);
    void dropEmptyGroups();   /* the mixer's drag and drop: the arrangement follows */
    void surfaceScan();
    void surfaceTick();
    void surfaceRelearn();
    bool controllerTaught (int what) const;             /* 0 its knobs, 1 - 4 PLAY, STOP, REC, LOOP */
    void forgetController (int what);                   /* the same, -1: all of it */
    /* THE MIXER ON ANY CONTROLLER (MixMap.h, MixMap.cpp): kinds are mixmap::Kind, index 0 is the first channel of the bank */
    Array<te::AudioTrack*> mixChannels() const;
    void mixTeach (int kind, int index = 0, bool row = false);
    void mixTeachStop();
    bool mixTeaching() const;
    void mixForget (int kind = 0, int index = -1);      /* 0: everything */
    int mixCount (int kind = 0) const;
    String mixSummary() const;                          /* "8 faders, 8 mutes, master", or nothing */
    int mixFaderOf (const te::AudioTrack&) const;       /* 1 ... or 0: no fader moves it now */
    int mixBankSize() const; void mixGoBank (int by);
    bool mixPickUp() const; void setMixPickUp (bool);
    void mixScan(); void mixTick();
    void mixReadAgainForTest() { mixState.reset(); mixScan(); }
    void mixForgetAllForTest() { mixState.reset(); }
    static PropertiesFile& controllerSettings();
    static Array<te::AutomatableParameter*> mainKnobs (te::Plugin*);      /* the eight that matter on this instrument, as a controller gets them */
    /* LIVE's clips into the arrangement, all from one bar on: the first from here where their tracks have room. Returns that beat, -1: nothing */
    double slotsToArrangement (const Array<te::Clip*>&, double fromBeat);
    int onStopMode() const;            /* 0: back to the start (default), 1: back to where PLAY began, 2: stay */
    void setOnStopMode (int);
    int onPlayMode() const;            /* PLAY (or space) while it plays: the same three, -1: as STOP does (default) */
    void setOnPlayMode (int);
    bool paused = false;               /* PLAY stopped it: STOP still has its own place to go to */
    void playheadAfter (int mode);
    void startPlay();
    void stopPlay (int mode = -1);     /* -1: what STOP does */
    te::TimePosition playStartedAt;
    void launchkeyHandshake();
    void teachTransport (int which);   /* 1 play, 2 stop, 3 rec, 4 loop: the next button pressed */
    void surfaceOff();
    String surfaceName;                       /* empty: none */
    StringArray surfaceAll;                   /* every controller that is there: two Launchkeys are two */
    bool midiMonitor = false;                 /* shows every incoming MIDI message in the help line */
    int monShown = 0;
    String midiDeviceName (uint32 source) const;
    String status;                            /* a short message for the help line ("KNOB 1: CUTOFF 64 %") */
    uint32 statusTime = 0;
    struct RenderJob { te::Renderer::Parameters p; std::function<void (const File&)> done; String label; te::EditItemID solo; };
    Array<te::EditItemID> soloBefore, muteBefore;
    bool soloSaved = false;
    void soloOnly (te::EditItemID);
    void restoreSolo();
    std::vector<std::unique_ptr<te::Edit>> mergeEdits;   /* the small edits MERGE renders from; they go when the queue is done */
    std::deque<RenderJob> renderQueue;
    static File madeFile (te::AudioClipBase&);                  /* the file the engine makes of a warped or reversed clip; none: it plays its recording */
    int renderWaits = 0;
    std::shared_ptr<te::EditRenderer::Handle> renderHandle;
    std::unique_ptr<te::Edit::ScopedRenderStatus> renderHold;   /* the edit stays off the audio device for the whole queue */
    String renderLabel;
    void nextRender();
    void dropRenders();
    int renderSong = 0;     /* counts up when a song goes: what an export of the old one still sends is not for the new one */
    File renderFile;
    te::Renderer::Parameters renderParams (const File&, bool master);
    String focusSig;
    ReferenceCountedArray<te::AutomatableParameter> focusKnobs;   /* held: a plugin removed meanwhile stays valid */
public:
    /* LEARN: a knob in a plugin + a knob on the controller = they belong together (saved with the track) */
    void startKnobLearn (te::Plugin* p = nullptr, te::AutomatableParameter* known = nullptr);
    void stopKnobLearn();
    te::AutomatableParameter* learningNow() const { return knobLearn ? learnParam.get() : nullptr; }
    int knobOf (te::AutomatableParameter&) const;   /* which of the controller's 8 knobs turns it now, -1: none */
    String taughtName (int i) const;                 /* what LEARN put on the controller's knob i on this track, "": nothing */
    void forgetLearnedKnobs (int only = -1);          /* of the selected track; one of the eight, or all */
    bool knobsToPlugin() const;          /* the controller knobs go to the plugin (its MIDI learn) - or D4WN picks */
    void setKnobsToPlugin (bool);
    void panic();
    void silence (te::Track*);   /* every note of this track off (a clip was removed while it played) */
    void releaseSongPointers();                                                     /* every note off, everywhere, now */
    bool knobLearning() const { return knobLearn; }
private:
    struct MixState; mutable std::shared_ptr<MixState> mixState; MixState& mix() const; void mixWrite(); void mixPublish(); void mixAsk();
    bool knobLearn = false;
    std::vector<std::pair<te::AutomatableParameter::Ptr, float>> learnSnap;
    te::AutomatableParameter::Ptr learnParam;
    int learnSlot = -1, grabNow = -1;   /* the knob just learned takes over at once */
public:
    std::array<bool, 8> pickedUp {};
    std::array<float, 8> lastKnob { -1, -1, -1, -1, -1, -1, -1, -1 };
    void say (const String& m) { status = m; statusTime = Time::getMillisecondCounter(); }
    void refreshLiveInputs();
    void hushSong();
    void enableInputs();                                     /* the plugin sits on the selected instrument track only */
    void recordChordPress (int slot);                          /* while recording: into the chord track */
    /* CHORD MODE and REC: the engine records the keys; what is new since chordTakeStart becomes what was heard, in new clips
       and in clips the take was merged into, round after round of a loop */
    void chordTakeStart();
    void chordTakeDone();

    /* VCA FADERS: one fader moves several tracks together (their own faders stay) */
    struct Vca { int id = 0; String name; float db = 0; };
    Array<Vca> vcas() const;
    int addVca();                                              /* returns its id */
    void setVcaDb (int id, float db);
    void renameVca (int id, const String&);
    void deleteVca (int id);
    void assignVca (te::AudioTrack&, int id);                  /* 0: none */
    int vcaOf (te::AudioTrack&) const;
    int vcaMembers (int id) const;

    /* CHORD TRACK: chords over the song; MIDI can be fitted to them, and a chord clip made from them */
    struct Chord { double start = 0, len = 4; int root = 0, quality = 0; };
    static const StringArray& qualityNames();                 /* "", "m", "7", "maj7", "m7", "sus2", "sus4", "dim", "aug" */
    static String chordName (const Chord&);
    static Array<int> chordTones (const Chord&);               /* pitch classes 0..11, root first */
    Array<Chord> chords() const;
    void setChords (const Array<Chord>&);
    void addChord (double startBeat, double lenBeats);
    void fitClipsToChords();                                   /* the selected MIDI clips' notes move to the nearest chord tone */
    void chordClip (te::AudioTrack&);                          /* a MIDI clip on the track: every chord as a voiced chord */

    /* CLIP EDITING (arrangement): a selection of clips and what Cubase does with it */
    Array<te::Clip*> selectedClips() const;
    bool isClipSelected (te::Clip*) const;
    void selectOnly (te::Clip*);
    void toggleClipSelected (te::Clip*);
    void setClipSelection (const Array<te::Clip*>&);
    void copyClips();
    void cutClips();
    void pasteClips();                                 /* at the playhead, onto the selected track */
    void duplicateClips (int times = 1);               /* right after the selection */
    void deleteClips();
    void splitClipsAtPlayhead();
    void glueClips();                                  /* MERGE: the selected clips become one per track - MIDI keeps every note, audio is written into one new file */
    int mergeable() const;                             /* how many of the selected clips glueClips() would merge (0: nothing to do) */
    bool mergeAudio (Array<te::Clip*>);                /* audio clips of one track (Merge.cpp) */
    void muteClips();
    /* TAKES / COMPING: lanes for a track's overlapping clips (loop recordings are unpacked into them) */
    void showTakes (te::AudioTrack&, bool on);
    void compTake (te::Clip&);                                   /* this take plays for its time, the others there are cut and muted */
    void compRange (te::Clip&, double fromBeat, double toBeat);  /* only this stretch of its take plays from it (dragged over with the mouse) */
    void compWholeTake (te::Clip&);                              /* every piece of its take */
    void deleteTake (te::Clip&);                                 /* the take with all its pieces, its lane goes too; where it played, the newest other take does */
    int deleteSilentTakes (te::AudioTrack&);                     /* tidy up: only what plays stays */
    static int takeOf (const te::Clip& c) { return (int) c.state.getProperty ("d4wnTake", 0); }
    te::EditItemID headPicked;                                   /* the track whose name was clicked last: Del takes it away */
    bool deletePickedTrack();
    /* the tools 1-8 (Cubase): one clip at a time, where the mouse is */
    void splitClipsAt (double beat, te::Clip* clicked);          /* clicked one selected: every selected clip under that beat */
    bool glueToNext (te::Clip&);                                 /* with the next clip on its track: two halves of one cut heal, others merge */
    void eraseClip (te::Clip&);
    static bool healHalves (te::Clip& left, te::Clip& right);    /* two halves of one cut, nothing moved in between: one clip again */
    void colourClips (Colour);                                   /* transparent: back to the track's colour */
    void colourClip (te::Clip&, Colour);                         /* only this one, and nobody is told (a sweep over many) */
    static Colour clipColour (const te::Clip&, Colour fallback);
    void stretchClip (te::Clip&, double newLengthBeats);         /* MIDI: notes scale; audio: tempo changes, pitch stays */
    /* RANGE: a time span over some tracks */
    void rangeSplit (double a, double b, const Array<te::AudioTrack*>&);
    void rangeDelete (double a, double b, const Array<te::AudioTrack*>&, bool closeGap);
    void rangeSelect (double a, double b, const Array<te::AudioTrack*>&);   /* split at the edges, select what is inside */
    bool follow() const { return edit != nullptr && (bool) edit->state.getProperty ("d4wnFollow", false); }
    void setFollow (bool on) { if (edit != nullptr) edit->state.setProperty ("d4wnFollow", on, nullptr); }
    /* TRACK PRESETS (Bitwig): a track's instrument, effects, mixer and colour, without its clips */
    static File trackPresetFolder() { return d4wnHome().getChildFile ("Track Presets"); }
    /* NOTE FX: devices in front of the instrument (NoteFx.h) */
    static PluginDescription noteFxDesc (int kind);
    static int noteFxKind (const PluginDescription&);   /* -1: something else */
    static int noteFxEnd (te::PluginList&);
    static void tuneLast (te::AudioTrack&);             /* M1CR0 stays the last NOTE FX: it bends what the others play */
    static bool isDrums (te::AudioTrack&);
    static String instrumentName (te::AudioTrack&);
    static Array<NoteFxPlugin*> noteFx (te::AudioTrack&);
    bool takesNoteFx (te::AudioTrack&) const;
    NoteFxPlugin* addNoteFx (te::AudioTrack&, int kind);
    bool noteFxToClip (te::AudioTrack&);
    bool saveTrackPreset (te::AudioTrack&, const String& name);
    te::AudioTrack* loadTrackPreset (const File&);
    /* SONG TIME MACHINE: the saved versions of this song, newest first; going back keeps the song's own file */
    Array<File> songVersions() const;
    bool restoreVersion (const File&);
    /* SWING for MIDI clips: the off-beat notes of the grid come later (0 = straight, 1 = full triplet feel) */
    void swingClips (double grid, double amount);
    void quantizeClips (double grid);
    int quantizeNotes (te::MidiClip&, const Array<te::MidiNote*>&, double grid);      /* how many it moved */
    /* AUTO Q: recordings land on the grid by themselves. Grid 0 = the editor's grid */
    bool autoQuantize() const;
    void setAutoQuantize (bool);
    double autoQuantizeGridSetting() const;
    double autoQuantizeGrid() const;
    void setAutoQuantizeGrid (double);
    void quantizeLastTake (double grid);                 /* the notes of the last recording only */
    static String gridName (double beats);
    /* MIDI timing: you hear the click late by the sound card's delay and play to it - a recording is moved back by that
       much (plus an extra you set in SETUP), so it lands where you heard it */
    void applyMidiTiming(); void applyAudioTiming();
    int midiTimingExtraMs() const;
    void setMidiTimingExtraMs (int);
    int audioTimingExtraMs() const;                      /* audio recordings this much earlier: for a sound card that tells a wrong delay */
    void setAudioTimingExtraMs (int);
    double midiTimingMs() const;                          /* what is taken off now, in ms */
    std::vector<const void*> recNotesBefore;
    std::vector<const void*> chordNotesBefore; int chordTakeSlot = 0; bool chordTakeOn = false;
    void transposeClips (int semitones);
    void legatoClips();
    bool hasClipboard() const { return clipboard != nullptr; }

    void changed() { fitPatterns(); songBpm() = bpm(); if (edit != nullptr) bars::publish (*edit); feedVoices(); sendChangeMessage(); }   /* undo, load, ...: the audio thread gets the tempo too */
    std::vector<swtd::link::Voice> link;
    std::vector<int> linkTaken;                  /* patterns of the machine no clip may get: they fit no grid, or it has fewer than 16 */
    std::vector<swtd::link::Pattern> linkPats;   /* as the machine had them when last asked */
    std::vector<swtd::link::Part> linkParts;
    bool linkDetails = false;
    /* the link belongs to the rack that is selected; what was known of the others is kept here till they are picked again */
    struct LinkMemory { int64 hash = 0; uint64 rackHash = 0; int extras = -1; std::vector<swtd::link::Pattern> pats; };
    std::map<uint64, LinkMemory> linkMemory;
    te::EditItemID linkedRack;
    void rackPicked();
    te::AudioTrack* rackInFront() const;       /* another rack's machine whose own window is being used */
    void setUpLinkClip (te::StepClip&, int pattern, const std::vector<int>& off);
    void syncLinkPatterns (const ValueTree& machine);
    int freeLinkPattern (int start) const;
    String arrangementMark() const;              /* BEAT's clips as text: untouched since the song was laid out? */
    int64 linkHash = 0;
    uint64 linkRackHash = 0;   // the rack's steps last sent to the machine (or seen when the machine changed)
    int linkExtras = -1;   /* the machine's pattern has locks/conditions: 1 yes, 0 no, -1 not seen, -2 the user chose the rack */
    /* PRE: D4WN's own count-in - the song plays from N beats before, the click on, and REC punches in on the beat */
    double countInTo = -1;
    bool countInClick = false, countInLoop = false, countInRecOnly = false;
    double snapTo = -1;
    StringArray clipsBefore;   /* the clips that were there before the take: the new ones are the take */   /* the take's 1: notes played up to a 16th early are pulled onto it when the take ends */
    void countInTick();
    struct CountTimer : Timer { Session& s; explicit CountTimer (Session& x) : s (x) {} void timerCallback() override { s.countInTick(); } };
    std::unique_ptr<CountTimer> countTimer;
    /* while REC runs: a new round of the loop in MERGE commits the last one (heard at once); a finished take in
       STACKED goes into its own lane */
    struct RecWatch : Timer { Session& s; explicit RecWatch (Session& x) : s (x) {} void timerCallback() override { s.recTick(); } };
    std::unique_ptr<RecWatch> recWatch;
    double recLastBeat = -1;
    bool recWas = false;
    uint32 recGrace = 0;
    StringArray recBefore;
    te::EditItemID autoArmed;      /* armed by REC, not by its R: the next REC goes where you are then */
    void recTick();
    void applyRecMode();
    void landTake();               /* what was just played becomes part of what is there */
    void afterTake();
    void playNewest (te::AudioTrack&); bool recordsAudio() const;      /* (sound: what it does after a take; is an audio track armed?) */
public:
    bool countingIn() const { return countInTo >= 0; }
    int countInBeatsLeft() const;
    double countInLength (bool fromPlayhead) const;
    void snapTake (double beat);
    /* the notes of one MIDI clip move into another one of the song, where they sound now; the first one is gone */
    static bool notesInto (te::MidiClip& from, te::MidiClip& to, UndoManager*);
    /* a pattern as notes, on this track: for the key editor, or for any other instrument. What was its only pattern stays, empty */
    te::MidiClip* patternToNotes (te::StepClip&, te::AudioTrack&);
    static bool isEmptyPattern (te::Clip&);   /* also for tests */
private:
    struct LinkPoll : Timer { Session& s; explicit LinkPoll (Session& x) : s (x) {} void timerCallback() override { s.pollLink(); } };
    std::unique_ptr<LinkPoll> linkPoll;
    Array<te::EditItemID> clipSel;
    bool perfOn = false;
    Array<std::pair<double, int>> perfLog;
    std::unique_ptr<te::Clipboard::Clips> clipboard;

private:
    te::EditItemID selTrack, selClip, rackSel;
    void buildDefaultSong();
    te::AudioTrack* addSynthWithChords();
    static Array<File> drumKit();
    JUCE_DECLARE_NON_COPYABLE (Session)
};

String drumName (int channel);
