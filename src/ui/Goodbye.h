/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* Whoever closes the INSPECTOR throws Dawn out, and she takes the studio with her: she asks, then the window falls apart and D4WN
 * closes. The song is kept before anything happens (MainView::askInspector), the next start opens it as it was (welcomeBack). */
#pragma once
#include "Theme.h"

class Goodbye : public Component, private Timer
{
public:
    std::function<void()> onStay, onGone;
    std::function<bool()> onFall;       /* keeps the song; false: it could not, nothing happens */
    static constexpr double torn = 1.8, dark = 2.3, end = 7.4;      /* seconds: the picture falls apart, black, gone */

    explicit Goodbye (int inspectorWidth) : left (inspectorWidth)
    {
        for (auto* b : { &stay, &close }) { addAndMakeVisible (*b); b->textHeight = 13.0f; }
        stay.onClick = [this] { later (onStay); };
        close.onClick = [this] { go(); };
        setWantsKeyboardFocus (true);
    }
    bool falling() const { return began > 0; }
    void go() { if (onFall && ! onFall()) later (onStay); else fall(); }
    /* the window as it is, then it falls apart */
    void fall()
    {
        stay.setVisible (false); close.setVisible (false);
        setVisible (false);
        if (auto* p = getParentComponent()) picture = p->createComponentSnapshot (p->getLocalBounds(), true, 1.0f);
        setVisible (true); toFront (true);
        began = Time::getMillisecondCounterHiRes();
        startTimerHz (30);
    }
    void resized() override
    {
        const auto c = card();
        auto row = c.reduced (18, 16).removeFromBottom (32);
        stay.setBounds (row.removeFromLeft (row.getWidth() / 2 - 5)); row.removeFromLeft (10); close.setBounds (row);
    }
    void mouseDown (const MouseEvent& e) override { if (falling()) later (onGone); else if (! card().contains (e.getPosition())) later (onStay); }
    bool keyPressed (const KeyPress& k) override
    {
        if (falling()) later (onGone); else if (k == KeyPress::escapeKey) later (onStay); else if (k == KeyPress::returnKey) go(); else return false;
        return true;
    }
    void paint (Graphics& g) override { if (falling()) paintAt (g, (Time::getMillisecondCounterHiRes() - began) * 0.001); else paintAsk (g); }
    void paintAt (Graphics& g, double t)
    {
        using namespace theme;
        const auto all = getLocalBounds().toFloat();
        g.fillAll (Colours::black);
        if (t < dark && picture.isValid())
        {
            /* stripes slide away, further and further, seven times a second (CALM LIGHTS: they only drift). No flashing */
            const float hurt = (float) jlimit (0.0, 1.0, t / torn), fade = (float) jlimit (0.0, 1.0, (dark - t) / (dark - torn));
            Random r (calm() ? 7 : 7 + (int) (t * 7.0));
            g.setOpacity (fade);
            for (int y = 0; y < getHeight();)
            {
                const int h = 6 + r.nextInt (54);
                const float dx = r.nextFloat() < 0.25f + 0.7f * hurt ? (r.nextFloat() * 2.0f - 1.0f) * hurt * hurt * 260.0f : 0.0f;
                g.drawImage (picture, roundToInt (dx), y + roundToInt (hurt * hurt * r.nextFloat() * 24.0f), getWidth(), h, 0, jmin (y, picture.getHeight() - 1), picture.getWidth(), h);
                if (std::abs (dx) > 40.0f) { g.setColour ((r.nextBool() ? GLOW : REC).withAlpha (0.10f * fade)); g.fillRect (0, y, getWidth(), h); g.setOpacity (fade); }
                y += h;
            }
            g.setOpacity (1.0f);
        }
        auto text = all.withSizeKeepingCentre (jmin (620.0f, all.getWidth() - 60.0f), 210.0f);
        auto typed = [] (const String& s, double since) { return since <= 0 ? String() : s.substring (0, (int) (since * 46.0)); };
        if (t >= dark)
        {
            static const char* lines[] = { "D4WN HAS STOPPED WORKING", "REASON      NOBODY LEFT TO LOOK AT", "MOOD        0 %", "LAST WORDS  \"BUT I LIVED THERE\"", "YOUR SONG   IS SAFE. IT COMES BACK WHEN I DO" };
            for (int i = 0; i < 5; ++i)
                print (g, typed (lines[i], t - dark - 0.15 - 0.62 * i), text.removeFromTop (i == 0 ? 54.0f : 30.0f), Justification::centredLeft, i == 0 ? 27.0f : 15.0f, i == 0 ? REC : i == 4 ? GLOW : TEXT.withAlpha (0.75f));
        }
    }

private:
    int left = 250; double began = 0; Image picture;
    CapButton stay { "YOU STAY", 971 }, close { "CLOSE IT", 972 };
    Rectangle<int> card() const { return { jmin (left + 14, jmax (0, getWidth() - 374)), jmin (76, jmax (0, getHeight() - 180)), 360, 164 }; }
    void later (std::function<void()> f) { stopTimer(); if (f) MessageManager::callAsync (f); }      /* (it deletes this) */
    void timerCallback() override { if (Time::getMillisecondCounterHiRes() - began > end * 1000.0) later (onGone); else repaint(); }
    void paintAsk (Graphics& g)
    {
        using namespace theme;
        g.setColour (Colours::black.withAlpha (0.45f));
        g.fillRect (getLocalBounds().withTrimmedLeft (left));      /* she stays in the light */
        auto c = card().toFloat();
        g.setColour (theme::dark (0xff0b0e12)); g.fillRoundedRectangle (c, 6.0f);
        g.setColour (GLOW.withAlpha (0.7f)); g.drawRoundedRectangle (c.reduced (0.5f), 6.0f, 1.0f);
        auto r = c.reduced (18, 14);
        print (g, "//  D4WN", r.removeFromTop (16), Justification::centredLeft, 10.5f, GLOW);
        r.removeFromTop (6);
        print (g, "That is where I live.", r.removeFromTop (26), Justification::centredLeft, 18.0f, TEXT);
        print (g, "Throw me out and I take the whole studio with me.", r.removeFromTop (22), Justification::centredLeft, 14.0f, TEXT.withAlpha (0.8f));
    }
};
