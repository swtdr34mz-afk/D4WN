/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* BEAT: the whole song as a block of windows at night (the SODIUM look). Drum machines are rows of steps, synths show
   their notes, audio its wave, automation lies under its track - on one timeline.
   A step is a window and its light says what the step does:
     velocity  how far the blind is up        chance  a tired lamp that flickers
     length    how far the light reaches      mute    a power cut in that row
   A window that plays flares up and glows on for as long as its drum rings. */
#pragma once
#include "HeadHand.h"
#include "../Session.h"
#include "Theme.h"
#include "Glow.h"
#include "SongBar.h"
#include "Glide.h"
#include "LiveWave.h"

class Arrange;
struct Host;

class BeatGrid : public Component, public TooltipClient, public DragAndDropTarget, public FileDragAndDropTarget, private Timer, private ChangeListener, private ValueTree::Listener
{
public:
    BeatGrid (Session&, Host&);
    ~BeatGrid() override;
    std::function<void (double beat)> onRulerMenu;    /* a right-click in the ruler: TRACK's menu */
    std::function<bool (te::AudioTrack&)> soundOpen; std::function<void (te::AudioTrack&)> pressSound;   /* TRACK's small synth in the header */
    std::function<bool (te::AudioTrack&)> showSynth;  /* a synth that is open below becomes this track's. true: another panel came */
    void headsChanged() { layerDirty = true; repaint(); }
    std::function<void()> onEditNotes, onOpenDrums;   /* a double-click on notes: the key editor; the menu's DRUMS */
    /* TRACK's tools work here too (the bar above is the same): which one is on, and picking one */
    std::function<int()> toolNow;
    std::function<void (int)> pickTool;
    /* dragged in: instruments and effects from the shelf, clips from LIVE, audio, MIDI and plugin files */
    bool isInterestedInDragSource (const SourceDetails&) override;
    void itemDragMove (const SourceDetails&) override;
    void itemDragExit (const SourceDetails&) override;
    void itemDropped (const SourceDetails&) override;
    bool isInterestedInFileDrag (const StringArray&) override;
    void filesDropped (const StringArray&, int x, int y) override;
    void paint (Graphics&) override;
    void resized() override;
    void mouseDown (const MouseEvent&) override;
    void mouseDrag (const MouseEvent&) override;
    void mouseUp (const MouseEvent&) override;
    void mouseDoubleClick (const MouseEvent&) override;
    void mouseWheelMove (const MouseEvent&, const MouseWheelDetails&) override;
    bool keyPressed (const KeyPress&) override;
    void mouseMove (const MouseEvent&) override;
    String getTooltip() override;
    void fitSong();
    static void fitShown();              /* FULL in the top bar */
    String handsTest();                  /* BeatHands.cpp: clips, tools, lanes, buttons, heights, dragged in */
    String selfTest();                   /* empty: all good, else what failed */
    int layersDrawn = 0; int stripsDrawn() const { return reel.drawn; }
    double viewLeft() const { return scroll; } double paintCost() const { return screen.average(); }
    float headPlace() const { if (held.stands() && ! (held.moved && clock.playing)) return held.place(); return follower.locked ? (float) headW + std::round (viewW() * 0.5f) : xOf (playBeat()); }                /* tests: how often the still picture was made anew */
    void forget();                       /* the song goes: nothing of it may be kept */

private:
    friend struct TakesTest; friend struct CrackleTest;
    Session& s;
    struct Row
    {
        enum Kind { head, lane, drumNotes, notes, audio, curve } kind;
        te::AudioTrack* t;
        int ch;                          /* lane: the channel, drumNotes: the note number */
        te::AutomatableParameter* a;
        int y, h;
        String name;
        bool isSteps() const { return kind == lane || kind == drumNotes; }
    };
    struct Step
    {
        double at = 0, len = 0.25;       /* in song beats */
        bool on = false, copy = false;   /* copy: a later round of a pattern that repeats */
        float vel = 0, chance = 1, gate = 1;
        te::StepClip* sc = nullptr; int st = 0;
        te::MidiClip* mc = nullptr; te::MidiNote* note = nullptr;
    };
    std::vector<Row> rows;
    /* a track folds up by a click on the little arrow before its name (not on the name, #549): only its head stays, with the pattern in small */
    std::vector<Row> minis;
    static bool onArrow (const Row& r, Point<float> p) { return r.kind == Row::head && p.x < 27.0f; }   /* (the name begins at 27) */
    static bool folded (te::AudioTrack& t) { return (bool) t.state.getProperty ("d4wnBeatFold", false); }
    void setFolded (te::AudioTrack*, bool);   /* no track: every one */
    void drawMini (Graphics&, const Row& head, double from, double to);
    int contentH = 0;
    bool dirty = true, layerDirty = true, thumbsLoading = false;
    ValueTree watched;
    Image layer; float layerScale = 1;   /* the names' side; the song beside it lies in strips */
    Reel reel;
    SongClock clock; Follow follower;
    ScreenBeat screen { *this };
    void frame (double dt);
    double playBeat() const { return clock.playing ? clock.beat : s.beatsNow(); }
    int64 layerShape = 0;
    int64 shape() const { return ((int64) scrollY << 32) ^ (int64) contentH; }

    static constexpr int timeH = SongBar::thick + 42, chordY = timeH + 22, rulerH = chordY + 22, minHead = 138, maxHead = 460;
    int headW = 230;                     /* the names' side: drag its edge */
    float rowZoom = 1.0f;                /* the rows' height: shift + ctrl + wheel, shift + G / H */
    void setHeadW (int);
    void setRowZoom (float, float y);
    /* on the names' side only: the first step is all yours */
    bool onHeadEdge (Point<float> p) const { return p.x > (float) headW - 6.0f && p.x <= (float) headW; }
    HeadHand held;                       /* the playhead in the hand, by its grip in the ruler */
    bool onPlayhead (Point<float> p) const;
    void glideHead (bool atOnce = false);
    float viewW() const { return (float) jmax (20, getWidth() - headW - SongBar::thick); }
    int viewH() const { return jmax (20, getHeight() - rulerH); }
    void zoomAt (float x, float factor);
    float px = 0;                        /* pixels per beat */
    double scroll = 0; int scrollY = 0;
    /* the same hands as in TRACK: scroll bars above the ruler and on the right, zoom and loop in the ruler */
    static constexpr float minPx = 0.5f, maxPx = 400.0f;
    SongBar hBar { false }, vBar { true };
    void setupBars();
    void syncBars();
    Rectangle<float> loopBar() const;
    double rulerDown = 0, loopA = 0, loopB = 0; float zoomPx = 1; int loopGrab = 0;   /* 1 left edge, 2 right edge, 3 all of it */
    bool clipHand = false;               /* the last click took a clip: Delete, copy ... mean it */
    void dragRuler (const MouseEvent&);
    /* BeatHands.cpp: TRACK's own hands with BEAT's geometry. A track's clips lie in its strip: the row with its name, or
       the tall one of a synth or an audio track. Whatever is done there, and in ARRANGER and CHORDS, they do */
    std::unique_ptr<Arrange> hands;
    void lend();                          /* the geometry as it is now */
    void takeBack();                      /* zoomed or scrolled by a tool */
    bool lentDown (const MouseEvent&, bool toStrip = false);
    const Row* stripOf (te::AudioTrack&) const;
    bool isStrip (const Row& r) const { return stripOf (*r.t) == &r; }
    int tool() const { return toolNow ? toolNow() : 1; }
    void drawStrip (Graphics&, const Row&, double from, double to);
    void drawLanes (Graphics&);
    void drawHands (Graphics&);
    void enrol(); void leave();           /* FULL finds every BEAT on screen */
    void rulerDownAt (const MouseEvent&);
    void switchFlicker();
    te::EditItemID headDown;             /* the track whose name was clicked last: Del deletes it */
    void trackMenu (const Row&);          /* TRACK's menu of a track */
    void buttonDown (const Row&, int which);
    void stepDown (const MouseEvent&, const Row&, int index);
    void stepDrag (const MouseEvent&);
    void stepUp (const MouseEvent&);
    String handsTip;
    bool foldOnUp = false;
    /* a track's rows higher or lower: drag the lower edge of one of its names (ctrl: every track) */
    static float heightOf (te::AudioTrack& t) { return jlimit (0.5f, 4.0f, (float) t.state.getProperty ("d4wnBeatH", 1.0f)); }
    int rowEdgeAt (Point<float>) const;
    float edgeH = 1.0f, edgeZoom = 1.0f; te::EditItemID edgeTrack; int edgeRow = -1;
    int seenLoop = 0;
    float xOf (double beat) const { return (float) headW + (float) ((beat - scroll) * px); }
    double beatAt (float x) const { return scroll + (x - (float) headW) / jmax (0.001f, px); }
    int yOf (const Row& r) const { return rulerH + r.y - scrollY; }
    Rectangle<int> gridArea() const { return getLocalBounds().withTrimmedLeft (headW).withTrimmedTop (rulerH); }

    void ensure();                       /* rows and listener match the song as it is now */
    void buildRows();
    const Row* rowAt (float y) const;
    std::vector<Step> collect (const Row&, double from, double to) const;
    std::optional<Step> stepAt (const Row&, double beat) const;
    Rectangle<float> windowOf (const Row&, const Step&) const;
    void setOn (const Row&, Step&, bool);
    void setVel (const Row&, const Step&, float);
    static bool laneOff (const Row&);
    bool dark (const Row&) const;        /* muted, or something else is soloed */
    float ring (const Row&) const;       /* how long this drum sounds, in seconds */
    double songEnd() const;

    /* the lamps going out and coming back */
    struct Lamp { bool on = true; uint32 at = 0; };
    mutable std::map<String, Lamp> lamps;
    float power (const Row&, uint32 now) const;
    bool lampsMoving (uint32 now) const;

    void renderLayer (float scale);      /* the names */
    void renderSong (Graphics&, double from, int width);   /* a strip of the rows */
    void drawNames (Graphics&);          /* the clips' names stay in sight while a long part scrolls by */
    void drawRuler (Graphics&);
    void drawHead (Graphics&, const Row&);
    void drawOff (Graphics&, Rectangle<float>, bool beat, bool inClip, bool copy = false);
    void drawOn (Graphics&, Rectangle<float>, const Step&, bool hot, float alpha);
    std::map<int64, Image> sprites;
    const Image& sprite (int w, int h, int vel, int look, bool hot);

    Rectangle<float> button (const Row&, int which) const;   /* 0 mute, 1 solo; a track: 2 automation, 3 record, 4 repeat, 5 its instrument */
    static bool curvesShown (te::AudioTrack& t) { return (bool) t.state.getProperty ("d4wnBeatAuto", true); }
    void automationMenu (PopupMenu&, te::AudioTrack&);
    Rectangle<float> flickerChip() const { return { 10, 20, 60, 19 }; }   /* FOLLOW is in the bar above */
    static bool& flickerOn();
    float seenKnobs = 0;
    std::map<te::EditItemID, std::unique_ptr<te::SmartThumbnail>> thumbs; livewave::Fresh fresh;

    /* the hand on a step: straight down sets it, up / down moves the blind, sideways paints */
    enum class Hand { none, pending, paint, vel, ruler, loop, newLoop, point, head, play, lent, edge, pan } hand = Hand::none;
    bool paintOn = false, wasOn = false;
    double handBeat = 0; int handRow = -1, handPoint = -1; float handVel = 0;
    float lastX = 0; double panBeats = 0; int panY = 0;
    te::StepClip* patternInSight() const;   /* the pattern under the hand's place: the first one on screen */
    void stepMenu (Row, Step);
    void headMenu (Row);
    /* POPULATE: this drum on every so many beats (from "first" on), in every pattern in sight. what: see populateMenu */
    void populate (Row, double every, double first);
    void populateMenu (PopupMenu&, Row);
    void drumsMenu (PopupMenu&, Row);    /* which drums have a row: a click shows or hides one */
    /* the drums of a track you do not want to see: LSNARE = the pattern's lane of that name (not its number: lanes move up when one goes, and
       another machine has other drums), N38 = the note 38. Only the rows go, what is in them plays on */
    static String rowKey (te::AudioTrack&, Row::Kind, int ch);
    static StringArray hiddenRows (const te::AudioTrack&);
    void showRow (te::EditItemID track, Row::Kind, int ch, bool on);
    void showVel (const Row&, const Step&, float);
    bool strong (double beat) const;
    int stepInBar (double beat) const { return roundToInt ((beat - bars::floorTo (*s.edit, beat)) * 4.0); }

    double shownBeat = -1;
    bool wasPlaying = false;
    void timerCallback() override;
    void changeListenerCallback (ChangeBroadcaster*) override { dirty = layerDirty = true; repaint(); }
    void touched (const ValueTree& v) { if (! v.hasType (te::IDs::TRANSPORT)) { layerDirty = true; if (! v.hasType (Identifier ("PATTERN"))) dirty = true; } }
    void valueTreePropertyChanged (ValueTree& v, const Identifier&) override { touched (v); }
    void valueTreeChildAdded (ValueTree& v, ValueTree&) override { touched (v); }
    void valueTreeChildRemoved (ValueTree& v, ValueTree&, int) override { touched (v); }
};
