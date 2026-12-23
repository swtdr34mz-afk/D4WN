/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* when does the show step back for the sound (see Light.h) - no JUCE, tested in tests/light_test.cpp */
#pragma once

namespace light
{
/* once a second: audio 0..1 of the time a block has, drawing 0..1 of a core. Quick to help, slow to come back - and slower
   every time it was needed again, so a song at the edge doesn't switch to and fro */
struct Judge
{
    int hot = 0, cool = 0, patience = 25;
    bool on = false;
    bool operator() (double audio, double drawing)
    {
        const bool heavy = audio > 0.60 || drawing > 0.65, easy = audio < 0.42 && drawing < 0.25;
        hot = heavy ? hot + 1 : 0; cool = easy ? cool + 1 : 0;
        if (! on && hot >= 3) { on = true; cool = 0; }
        else if (on && cool >= patience) { on = false; hot = 0; patience = patience < 800 ? patience * 2 : 1600; }
        return on;
    }
};
}
