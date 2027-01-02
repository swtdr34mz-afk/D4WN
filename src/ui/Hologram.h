/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
#pragma once
#include "HoloDirector.h"
#include "DawnClips.h"
#include "../Common.h"
#include "../Ears.h"
#include "Theme.h"
class Session;

/* The figure in the inspector's empty space: a hologram, barely there. It breathes, sways a hair,
   scanlines run down it and now and then the projection glitches. D4WN: now and then she says something -
   a compliment, a mixing tip, a question to get to know you. */
class Hologram : public Component, private Timer
{
public:
    explicit Hologram (Session&);
    ~Hologram() override;
    static int clipCount();            /* how many dance clips the file next to the program has (0: it is missing) */
    static int readableClips();        /* how many of them can really be read (the start check of the builds) */
    static inline double danceBeatOverride = -1.0;   /* shots: dance as if the song stood at this beat */
    static inline int shotPlaying = -1;               /* shots: 0 stopped, 1 playing */
    void sameChance() { rnd.setSeed (7); t0 = 0; }                              /* tests: two of her flicker alike */
    static inline int shotClip = -1; static inline double shotPos = 0;   /* pictures: exactly this moment of this clip (-2: she stands) */
    static inline int shotEnergy = -1;                /* shots: the drums (0..3) */
    static inline double shotInputMs = -1;            /* shots: time since the last click */
    static bool dances();          /* she dances to the beat while the song plays */
    static void setDances (bool);
    void paint (Graphics&) override;
    void visibilityChanged() override { update(); }
    void parentHierarchyChanged() override { update(); }
    void resized() override;
    void mouseUp (const MouseEvent&) override;   /* click her: a cheeky line */
    static bool enabled();         /* as D4WN started */
    static bool enabledNext();     /* after the next start */
    static void setEnabled (bool);
    static bool talks();
    static void setTalks (bool);
    void say (const String& text, int question = -1);   /* also for tests */
    String saying() const { return line; }
    bool synthTip (const String& trackId, const String& role);   /* which SWTD synth for this; also for tests */
    static double clockOverride;
    bool guide = false;            /* the tour's D4WN: always shown, never talks by herself, her lines stay */
    static bool touring;           /* while the tour runs, the inspector's D4WN keeps quiet */   /* seconds; >= 0 freezes her clock (tests, the animation preview) */
private:
    void update();
    void timerCallback() override;
    void think();
    void glitchLine();            /* the next line of the error thread that runs through her */
    int clicks = 0;                  /* once a second: does she have something to say? */
    String pick (const char* const* lines, int n, const String& bag);
    Rectangle<float> bubbleArea() const;
    Session& s;
    Image img, glow;
    Image flat, flatGlow;
    String lightLine;            /* software drawing: this frame's figure already at its size, so its layers are plain copies */
    float headEnd = 0.175f;
    /* her clips (see HoloDirector.h): grey frames packed as JPEGs, only the two around the playhead unpacked */
    holo::Director director;
    holo::DirectorOut shown;
    bool directorReady = false;
    double danceBeat = 0, danceBeatAt = 0, heardBeat = 0; bool counting = false, songWas = false;
    ears::Ears hearing;
public:
    static inline bool alwaysInFront = false;
    bool dancing() const { return shown.clip >= 0; }      /* (tests) */
    const ears::Ears& ear() const { return hearing; }
    static inline bool idleSoonOnce = false;   /* shots: the next idle scene comes in two seconds */
private:
    Image stand;                         /* how she stands: the first picture of a quiet clip */
    Image clipImg;                       /* the current frame in hologram colours */
    int clipImgClip = -1; double clipImgPos = -1;
    struct Gray { int clip = -1, frame = -1; std::vector<uint8> rgb; };
    Gray grayA, grayB;
    std::unique_ptr<holo::ClipReader> reader;
    int energy = 0; double energyAt = 0;
    double transStart = -1e9;            /* a cut between two pictures: the glitch that hides it */
    Image prevFig; Rectangle<float> prevRel { 0, 0, 1, 1 }; bool prevStill = true;
    const Gray& gray (int clip, int frame);
    float guideTextH (float width) const;
    void composeClip (int clip, double pos);
    Rectangle<float> danceArea (float sway, float hover) const;   /* where a clip frame sits: head to knees fill the panel */
    void loadFigure();
    static Array<Hologram*>& all();
    double t0 = Time::getMillisecondCounterHiRes();
    double glitchAt = 0, glitchUntil = 0;
    float glitchY = 0, glitchH = 0, glitchDx = 0;
    Random rnd;
    /* talking */
    String line;
    int questionIdx = -1;
    double lineAt = 0, lastSpoke = 0, nextThink = 0, nextGap = 0;
    double playingSince = 0, idleSince = 0;
    int lastTracks = -1, spoken = 0;
    bool wasRecording = false, greeted = false, praisedThisPlay = false, longLoopSaid = false;
    std::map<String, Array<int>> bags;
    /* synth tips: which SWTD instrument for what; an installed one comes with LOAD IT */
    PluginDescription offerDesc;
    String offerTrack;
    std::set<String> tipped, knownTracks;
    double lastSynthTip = 0;
    CapButton answer[3] { { "", 901 }, { "", 902 }, { "", 903 } };
};
