/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
#pragma once
#include "../Common.h"
#include "../PluginFit.h"

bool pluginPixels (void* window, int& w, int& h);      /* WinKeys.cpp: the plugin's own window inside this one, in true pixels (Windows only) */

/* a plugin's panel in pixels of the screen, and how many of them make one unit of D4WN's */
struct PanelPixels
{
    int w = 0, h = 0; float native = 1.0f, per = 1.0f;
    static PanelPixels of (AudioProcessorEditor& e)
    {
        PanelPixels p;
        if (auto* peer = e.getPeer()) p.native = (float) peer->getPlatformScaleFactor();
        p.per = p.native * Component::getApproximateScaleFactorForComponent (&e);
        p.w = roundToInt ((float) e.getWidth() * p.per); p.h = roundToInt ((float) e.getHeight() * p.per);
       #if JUCE_WINDOWS
        for (auto* c : e.getChildren())
            if (auto* hw = dynamic_cast<HWNDComponent*> (c))
                if (int w = 0, h = 0; pluginPixels (hw->getHWND(), w, h) && std::abs (w - p.w) <= 3 && std::abs (h - p.h) <= 3) { p.w = w; p.h = h; }
       #endif
        return p;
    }
};
