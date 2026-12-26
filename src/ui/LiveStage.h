/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* THE STAGE of the LIVE page: twelve effects, each a field to play with the mouse. Press and move: left-right and up-down are
 * two things of the effect (PerformFx.h, XY), the field shows what it does to the sound that runs right now.
 *   PLAY   the effect is there as long as you press
 *   HOLD   it stays where you let go; a click takes it away
 *   LOOP   your movement goes on by itself, in time with the song, until you click it away
 * HOLD and LOOP can have an end: after 1, 2, 4, 8 or 16 bars the effect lets go by itself.
 * The other side of it is the GRID (StageRows.h): the effects painted into the bars, and the chosen block's field beside it.
 * Several can run at once. Right-click: the pad's settings for a controller, learn a controller pad. */
#pragma once
#include "Theme.h"
#include "Light.h"
#include "../Session.h"
#include "../PerformPlugin.h"
#include "StageRows.h"
#include "StageLight.h"

class LiveStage : public Component, private Timer
{
public:
    enum Mode { playing, holding, looping };
    explicit LiveStage (Session&);
    ~LiveStage() override;
    void paint (Graphics&) override;
    void resized() override;
    void mouseDown (const MouseEvent&) override;
    void mouseDrag (const MouseEvent&) override;
    void mouseUp (const MouseEvent&) override;
    void mouseMove (const MouseEvent&) override;
    void mouseExit (const MouseEvent&) override { over = -1; repaint(); }

    void setMode (int m);
    int mode() const { return how; }
    void allOff();
    int bars() const { return forBars; }                 /* how long HOLD and LOOP last (0: until you click) */
    void setBars (int);
    bool gridView() const { return grid; }
    void showGrid (bool);
    StageRows rows;                                      /* the GRID */
    static Colour cold(), hot();
    bool anyRunning() const;
    Rectangle<float> field (int i) const;
    static const char* nameOf (int i);
    std::function<void (int)> onMenu;                    /* right-click */
    std::function<String (int)> padText;                 /* what a controller does with it, "" none */
    int learning = -1;
    /* self-test and pictures */
    String selfTest();
    void demo();
    void demoGrid();

private:
    void timerCallback() override;
    struct Step { double beat; float x, y; };
    struct Field
    {
        float x = 0.35f, y = 0.55f, lit = 0;             /* lit: 0..1, follows on and off softly */
        bool on = false, hand = false, wasOn = false, moved = false;
        std::vector<Step> move; double from = 0, len = 0, until = 0;  /* len > 0: it loops */
        std::vector<Point<float>> trail;
    };
    std::array<Field, PerformFx::numFx> f;
    double beatNow() const;
    void place (int i, Point<float> at);
    void push (int i);                                   /* to the sound */
    void listen();                                       /* the mix as it is */
    void drawField (Graphics&, int i, Rectangle<float>);
    void drawSide (Graphics&);                           /* GRID: the chosen block's field, from A to B */
    Rectangle<float> side() const;
    void sideHand (Point<float>, bool both);
    void slide (int i);                                  /* only where the hand is */
    void render (int i, Rectangle<float>, float dt);     /* the scene of an effect (StageLight.h) */
    std::array<stagelight::Scene, PerformFx::numFx> scene; std::array<Image, PerformFx::numFx> pic; std::array<float, PerformFx::numFx> waited {};
    double since = 0; int turn = 0;

    Session& s;
    bool grid = false, sideB = false, sideGrab = false, sideBoth = false, posing = false; double quiet = 1; int forBars = 0;
    int how = playing, grabbed = -1, over = -1, seenBlocks = 0; bool sound = false;
    std::array<float, 256> shape {};                     /* the wave, on a zero crossing */
    std::array<float, 28> bands {};                      /* low to high */
    std::array<float, 96> past {};                       /* loudness, the newest last */
    float loud = 0, hit = 0, slow = 0;
    double clock = 0, freeBeat = 0, lastMs = 0; uint32 idleAt = 0;
    std::vector<float> window;
};
