/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* AUTO GAIN in the song: every channel's EQ lends its ear (GainMeter.h), the result goes into the GAIN of PRE, in front of the
 * channel's EQ, compressor and effects. The faders stay free, or go the other way (KEEP MY MIX). One UNDO takes all of it back. */
#pragma once
#include "Common.h"
#include "GainMeter.h"

class Session;

class GainStager : private Timer
{
public:
    explicit GainStager (Session&);
    ~GainStager() override;
    void start();                                    /* all channels, from the beginning */
    void stop();                                     /* every EQ is as it was */
    bool listening() const { return on; }

    struct Row
    {
        te::EditItemID id;
        String name, why;                            /* why: it is left alone, or something to know */
        Colour colour;
        gain::Heard heard;
        float now = 0, change = 0, fader = 0;        /* PRE's GAIN, what is added to it, what the fader gets (KEEP MY MIX) */
        bool in = true;                              /* not taken out by hand */
    };
    struct Plan { std::vector<Row> rows; float quieter = 0; int count = 0; };   /* quieter: KEEP MY MIX had to turn everything down by this */
    Plan plan (int target, bool keepMix, const Array<te::EditItemID>& leftOut) const;
    int apply (const Plan&);                         /* returns how many channels were set */
    bool mixed() const;                              /* somebody moved the faders already */
private:
    Session& s;
    bool on = false;
    void lend();
    void timerCallback() override { lend(); }        /* a track that came in the meantime is heard too */
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GainStager)
};
