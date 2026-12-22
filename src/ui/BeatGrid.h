/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* BEAT: the whole song as rows of lit windows. Drum machines are rows of steps, synths show
   their notes, audio its wave, automation lies under its track - on one timeline.
   A step is a window and its light says what the step does:
     velocity  how high the light stands      chance  the number on it (FLICKER: a tired lamp)
     length    how far the light reaches      mute    a power cut in that row
   A window that plays flares up and glows on for as long as its drum rings. */
#pragma once
#include "../Session.h"
#include "Theme.h"
#include "SongBar.h"

class BeatGrid : public Component, public TooltipClient, private Timer, private ChangeListener, private ValueTree::Listener
{
public:
    explicit BeatGrid (Session&);
    ~BeatGrid() override;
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
        String name, from;               /* what it is, and which machine it belongs to */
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
    int contentH = 0;
    bool dirty = true, layerDirty = true, thumbsLoading = false;
    ValueTree watched;
    Image layer; float layerScale = 1;

    static constexpr int rulerH = 40, minHead = 130, maxHead = 460;
    int headW = 230;                     /* the tracks' side: drag its edge */
    float rowZoom = 1.0f;                /* the rows' height: shift + ctrl + wheel, shift + G / H, - and + */
    void setHeadW (int);
    void setRowZoom (float, float y);
    bool onHeadEdge (Point<float> p) const { return std::abs (p.x - (float) headW) <= 4.0f; }
    SongBar hBar { false }, vBar { true };
    void syncBars();
    float viewW() const { return (float) jmax (20, getWidth() - headW - (int) SongBar::thick); }
    int viewH() const { return jmax (20, getHeight() - rulerH - (int) SongBar::thick); }
    void zoomAt (float x, float factor);
    float px = 0;                        /* pixels per beat */
    double scroll = 0; int scrollY = 0;
    float xOf (double beat) const { return (float) headW + (float) ((beat - scroll) * px); }
    double beatAt (float x) const { return scroll + (x - (float) headW) / jmax (0.001f, px); }
    int yOf (const Row& r) const { return rulerH + r.y - scrollY; }
    Rectangle<int> gridArea() const { return getLocalBounds().withTrimmedLeft (headW).withTrimmedTop (rulerH).withTrimmedRight ((int) SongBar::thick).withTrimmedBottom ((int) SongBar::thick); }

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
    void drawOff (Graphics&, Rectangle<float>, int step16, bool inClip);
    void drawOn (Graphics&, Rectangle<float>, const Step&, bool hot, float alpha);
    std::map<int64, Image> sprites;
    const Image& sprite (int w, int h, int vel, int look, bool hot);

    Rectangle<float> button (const Row&, int which) const;   /* 0 mute, 1 solo */
    Rectangle<float> followChip() const { return { 10, 9, 58, 22 }; }
    Rectangle<float> lowerChip() const { return { (float) headW - 60.0f, 9, 24, 22 }; }
    Rectangle<float> higherChip() const { return lowerChip().translated (28, 0); }
    static bool& flickerOn();
    std::map<te::EditItemID, std::unique_ptr<te::SmartThumbnail>> thumbs;

    /* the hand on a step: straight down sets it, up / down moves the blind, sideways paints */
    enum class Hand { none, pending, paint, vel, ruler, point, head } hand = Hand::none;
    bool paintOn = false, wasOn = false;
    double handBeat = 0; int handRow = -1, handPoint = -1; float handVel = 0;
    float lastX = 0;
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
