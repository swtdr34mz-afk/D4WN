/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
#pragma once
#include "../Common.h"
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
    static bool male();            /* the figure: her (default) or him - D4WN either way */
    static bool chosen();          /* asked on the first start already? */
    static void setMale (bool);    /* switches every D4WN on screen at once */
    static inline double danceBeatOverride = -1.0;   /* shots: dance as if the song stood at this beat */
    static inline int danceShotState = -1;            /* shots: 0 stopped, 1 playing without a beat, 2 playing with one */
    static bool dances();          /* she dances to the beat while the song plays */
    static void setDances (bool);
    void paint (Graphics&) override;
    void visibilityChanged() override { update(); }
    void parentHierarchyChanged() override { update(); }
    void resized() override;
    void mouseUp (const MouseEvent&) override;   /* click her: a cheeky line */
    static bool enabled();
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
    float headEnd = 0.175f;
    /* the dance: a loop of frames (JPEG, black background) kept packed; only the one on screen is unpacked */
    std::vector<std::pair<const char*, int>> danceFrames;
    Image danceImg;
    int danceShown = -1;
    const Image& figureNow();
    float danceMix = 0.0f;          /* 0 = standing still, 1 = dancing: she fades from one into the other */
    double danceMixAt = 0.0, beatCheckAt = 0.0;
    bool beatThere = false;
    bool wantsDance();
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
