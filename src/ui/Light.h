/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* LIGHT GRAPHICS: the sound comes first. When the synths need the processor (or the drawing eats a core), the show steps
 * back by itself - the hologram stands still, the neon stops breathing, the song scrolls with half the pictures - and comes
 * back when there is room again. SETUP > Light graphics: AUTO, ALWAYS, NEVER. */
#pragma once
#include "../Common.h"
#include "LightJudge.h"
#if ! JUCE_WINDOWS
 #include <time.h>
#endif

namespace light
{
enum Mode { automatic, always, never };
inline File file() { return d4wnHome().getChildFile ("light-graphics.txt"); }
inline int& mode() { static int m = [] { const auto t = file().loadFileAsString().trim(); return t == "always" ? (int) always : t == "never" ? (int) never : (int) automatic; }(); return m; }
inline bool& now() { static bool on = mode() == always; return on; }
inline void setMode (int m)
{
    mode() = m; now() = m == always;
    file().getParentDirectory().createDirectory();
    file().replaceWithText (m == always ? "always" : m == never ? "never" : "auto");
}

/* does the graphics card draw D4WN? (Mac, Linux: OpenGL once it answered; Windows: Direct2D) */
inline bool& onCard()
{
   #if JUCE_WINDOWS
    static bool on = true;
   #else
    static bool on = false;
   #endif
    return on;
}

/* how long this thread has worked, in seconds (0: not known here) */
inline double threadSeconds()
{
   #if JUCE_WINDOWS
    return 0;
   #else
    timespec t {}; return clock_gettime (CLOCK_THREAD_CPUTIME_ID, &t) == 0 ? (double) t.tv_sec + (double) t.tv_nsec * 1.0e-9 : 0.0;
   #endif
}
}
