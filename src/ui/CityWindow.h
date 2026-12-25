/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* The empty space of the mixer is a window: a dark city behind wet glass. The picture is baked (tools/citywindow);
 * what lives in it is drawn here: signs that all glow a little differently, rooms where somebody comes home or goes to bed,
 * light in the clouds and now and then the lights of one car, far away, drops that run. The glass stays while the
 * city behind it moves a little when you do (parallax), the channels mirror in it while they sound, and its light falls on
 * the channels next to it (shine), so it has no edge. It stands still when the synths need the computer (LIGHT GRAPHICS).
 * SETUP > LOOK: CITY IN THE MIXER. */
#pragma once
#include "../Common.h"
#include "Theme.h"
#include <map>

class CityWindow : public juce::Component, private juce::Timer
{
public:
    CityWindow();
    ~CityWindow() override;
    void setPlace (juce::Rectangle<int> whole);       /* where the whole picture stands, seen from this component's parent */
    void paint (juce::Graphics&) override;
    void resized() override {}
    static bool wanted();
    static juce::Image faraway();                     /* the city out of focus, small: what glows behind the glass of 4AM */
    static void setWanted (bool);
    void jump (double seconds);                       /* for pictures: as if it had been open that long */
    static juce::String check();                      /* self-test: the baked file is whole */
    static void shine (juce::Graphics&, juce::Component&);      /* the light it throws on what stands beside it */
    std::function<void()> onShine;                    /* that light has changed: paint the channels again */
    struct Mirror { juce::Colour colour; float x = 0, level = 0; };
    std::function<void (std::vector<Mirror>&)> room;  /* the channels as the glass sees them, x in this component */
    void fly() { car.on = false; nextCar = now; }                     /* for pictures: a car, now */
    void strike() { storm = 0.0; }                    /* for pictures: light in the clouds, now */
    void lookFrom (float x, float y) { eye = { x, y }; }
private:
    struct Pack;
    juce::SharedResourcePointer<Pack> pack;
    juce::Rectangle<float> pic, far;                  /* the glass in this component's coordinates, and the city behind it */
    juce::Point<float> eye;                           /* where you look from, -1 .. 1 */
    juce::Image spill; juce::Rectangle<float> spillAt;
    void makeSpill();
    static inline CityWindow* front = nullptr;
    double storm = -1, nextStorm = 70;                /* seconds since the light in the clouds began */
    /* one car at a time, never the same way twice */
    struct Car { bool on = false; juce::Point<float> a, b, c; float u = 0, length = 1, speed = 0, bright = 1; juce::Image im; } car;
    double nextCar = 14; float lastHeights[3] { -1, -1, -1 };
    void takeOff(); void carStep (double dt); void paintCar (juce::Graphics&);
    std::vector<Mirror> mirrors; std::vector<float> shown;
    std::map<juce::uint32, juce::Image> blobs;
    void paintMirrors (juce::Graphics&);
    void paintStorm (juce::Graphics&);
    double now = 0, last = 0;
    struct Lamp { int patch = 0, kind = 0; float seed = 0, a = 0; bool off = false; double next = 0; };
    std::vector<Lamp> lamps;
    struct Drop { float x = 0, y = 0, r = 0, v = 0, hold = 0, p = 0; std::vector<juce::Point<float>> trail; std::vector<double> when; };
    std::vector<Drop> drops;
    juce::Random rnd { 2049 };
    void timerCallback() override;
    void step (double dt);
    void lampsStep (double dt);
    void paintDrops (juce::Graphics&);
    juce::Point<float> at (float x, float y) const { return { pic.getX() + x * k(), pic.getY() + y * k() }; }
    juce::Point<float> out (float x, float y) const { return { far.getX() + x * k(), far.getY() + y * k() }; }
    float k() const;
};
