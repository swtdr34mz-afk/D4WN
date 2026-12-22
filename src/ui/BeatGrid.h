/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* BEAT: the whole song as a block of windows at night (the SODIUM look). Drum machines are rows of steps, synths show
   their notes, audio its wave, automation lies under its track - on one timeline.
   A step is a window and its light says what the step does:
     velocity  how far the blind is up        chance  a tired lamp that flickers
     length    how far the light reaches      mute    a power cut in that row
   A window that plays flares up and glows on for as long as its drum rings. */
#pragma once
#include "../Session.h"
#include "Theme.h"
#include "Glow.h"
#include "SongBar.h"

class BeatGrid : public Component, public TooltipClient, private Timer, private ChangeListener, private ValueTree::Listener
{
public:
    explicit BeatGrid (Session&);
    ~BeatGrid() override;
    std::function<void (double beat)> onRulerMenu;    /* a right-click in the ruler: TRACK's menu */
    std::function<void()> onEditNotes, onOpenDrums;   /* a double-click on notes: the key editor; the menu's DRUMS */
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
    String selfTest();                   /* empty: all good, else what failed */
    int layersDrawn = 0;                 /* tests: how often the still picture was made anew */
    void forget();                       /* the song goes: nothing of it may be kept */

private:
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
        bool on = false;
        float vel = 0, chance = 1, gate = 1;
        te::StepClip* sc = nullptr; int st = 0;
        te::MidiClip* mc = nullptr; te::MidiNote* note = nullptr;
    };
    std::vector<Row> rows;
    /* a track folds up by a click on its name (the little arrow): only its head stays, with the pattern in small */
    std::vector<Row> minis;
    static bool folded (te::AudioTrack& t) { return (bool) t.state.getProperty ("d4wnBeatFold", false); }
    void setFolded (te::AudioTrack*, bool);   /* no track: every one */
    void drawMini (Graphics&, const Row& head, double from, double to);
    int contentH = 0;
    bool dirty = true, layerDirty = true, thumbsLoading = false;
    ValueTree watched;
    Image layer; float layerScale = 1;

    static constexpr int rulerH = SongBar::thick + 42, minHead = 138, maxHead = 460;
    int headW = 230;                     /* the names' side: drag its edge */
    float rowZoom = 1.0f;                /* the rows' height: shift + ctrl + wheel, shift + G / H */
    void setHeadW (int);
    void setRowZoom (float, float y);
    bool onHeadEdge (Point<float> p) const { return std::abs (p.x - (float) headW) <= 4.0f; }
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

    void renderLayer (float scale);
    void drawRuler (Graphics&);
    void drawHead (Graphics&, const Row&);
    void drawOff (Graphics&, Rectangle<float>, bool beat, bool inClip);
    void drawOn (Graphics&, Rectangle<float>, const Step&, bool hot, float alpha);
    std::map<int64, Image> sprites;
    const Image& sprite (int w, int h, int vel, int look, bool hot);

    Rectangle<float> button (const Row&, int which) const;   /* 0 mute, 1 solo */
    Rectangle<float> followChip() const { return { 10, 20, 56, 19 }; }
    Rectangle<float> flickerChip() const { return { 70, 20, 60, 19 }; }
    static bool& flickerOn();
    std::map<te::EditItemID, std::unique_ptr<te::SmartThumbnail>> thumbs;

    /* the hand on a step: straight down sets it, up / down moves the blind, sideways paints */
    enum class Hand { none, pending, paint, vel, ruler, loop, newLoop, point, head } hand = Hand::none;
    bool paintOn = false, wasOn = false;
    double handBeat = 0; int handRow = -1, handPoint = -1; float handVel = 0;
    float lastX = 0;
    te::StepClip* patternInSight() const;   /* the pattern under the hand's place: the first one on screen */
    void stepMenu (Row, Step);
    void headMenu (Row);
    /* POPULATE: this drum on every so many beats (from "first" on), in every pattern in sight. what: see populateMenu */
    void populate (Row, double every, double first);
    void populateMenu (PopupMenu&, Row);
    void drumsMenu (PopupMenu&, Row);    /* a machine played by MIDI: which drums have a row */
    void showVel (const Row&, const Step&, float);

    double shownBeat = -1;
    bool wasPlaying = false;
    void timerCallback() override;
    void changeListenerCallback (ChangeBroadcaster*) override { dirty = layerDirty = true; repaint(); }
    void touched (const ValueTree& v) { if (! v.hasType (te::IDs::TRANSPORT)) { layerDirty = true; if (! v.hasType (Identifier ("PATTERN"))) dirty = true; } }
    void valueTreePropertyChanged (ValueTree& v, const Identifier&) override { touched (v); }
    void valueTreeChildAdded (ValueTree& v, ValueTree&) override { touched (v); }
    void valueTreeChildRemoved (ValueTree& v, ValueTree&, int) override { touched (v); }
};
