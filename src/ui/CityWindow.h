/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* The empty space of the mixer is a window: a city at night behind wet glass. The picture is baked (tools/citywindow);
 * what lives in it is drawn here: signs that all glow a little differently, letters that are on their way out, rooms where
 * somebody comes home or goes to bed, traffic, drops that run - and Dawn on the wall of light. It stands still when the
 * synths need the computer (LIGHT GRAPHICS). SETUP > LOOK: CITY IN THE MIXER. */
#pragma once
#include "../Common.h"
#include "Theme.h"

class CityWindow : public juce::Component, private juce::Timer
{
public:
    CityWindow();
    ~CityWindow() override;
    void setPlace (juce::Rectangle<int> whole);       /* where the whole picture stands, seen from this component's parent */
    void paint (juce::Graphics&) override;
    void resized() override {}
    static bool wanted();
    static void setWanted (bool);
    void jump (double seconds);                       /* for pictures: as if it had been open that long */
    static juce::String check();                      /* self-test: the baked file is whole */
private:
    struct Pack;
    juce::SharedResourcePointer<Pack> pack;
    juce::Rectangle<float> pic;                       /* the picture in this component's coordinates */
    double now = 0, last = 0;
    struct Lamp { int patch = 0, kind = 0; float seed = 0, a = 0; bool off = false; double next = 0; };
    std::vector<Lamp> lamps;
    struct Drop { float x = 0, y = 0, r = 0, v = 0, hold = 0, p = 0; std::vector<juce::Point<float>> trail; std::vector<double> when; };
    std::vector<Drop> drops;
    juce::Random rnd { 2049 };
    juce::Image her; int herClip = -1, herFrame = -1; double herStart = 0; float herFrom = 0;
    void timerCallback() override;
    void step (double dt);
    void lampsStep (double dt);
    void paintCars (juce::Graphics&);
    void paintHer (juce::Graphics&);
    void paintDrops (juce::Graphics&);
    juce::Point<float> at (float x, float y) const { return { pic.getX() + x * k(), pic.getY() + y * k() }; }
    float k() const;
};
