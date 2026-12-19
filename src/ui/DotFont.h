/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* The SWTD dot type: 5x7 dots like an LED matrix display, drawn round with a soft glow. Own glyphs, no font file. */
#pragma once
#include "../Common.h"

namespace dots
{
inline const char* glyph (juce_wchar c)
{
    switch (c)
    {
        case 'A': return " ### #   ##   #######   ##   ##   #";
        case 0xC4: return " # #       ### #   #######   ##   #";   /* Ä */
        case 0xD6: return " # #       ### #   ##   ##   # ### ";   /* Ö */
        case 0xDC: return " # #      #   ##   ##   ##   # ### ";   /* Ü */
        case 'B': return "#### #   ##   ##### #   ##   ##### ";
        case 'C': return " ### #   ##    #    #    #   # ### ";
        case 'D': return "#### #   ##   ##   ##   ##   ##### ";
        case 'E': return "######    #    #### #    #    #####";
        case 'F': return "######    #    #### #    #    #    ";
        case 'G': return " ### #   ##    # ####   ##   # ####";
        case 'H': return "#   ##   ##   #######   ##   ##   #";
        case 'I': return " ###   #    #    #    #    #   ### ";
        case 'J': return "  ###   #    #    #    # #  #  ##  ";
        case 'K': return "#   ##  # # #  ##   # #  #  # #   #";
        case 'L': return "#    #    #    #    #    #    #####";
        case 'M': return "#   ### ### # ##   ##   ##   ##   #";
        case 'N': return "#   ###  ## # ##  ###   ##   ##   #";
        case 'O': return " ### #   ##   ##   ##   ##   # ### ";
        case 'P': return "#### #   ##   ##### #    #    #    ";
        case 'Q': return " ### #   ##   ##   ## # ##  #  ## #";
        case 'R': return "#### #   ##   ##### # #  #  # #   #";
        case 'S': return " #####    #     ###     #    ##### ";
        case 'T': return "#####  #    #    #    #    #    #  ";
        case 'U': return "#   ##   ##   ##   ##   ##   # ### ";
        case 'V': return "#   ##   ##   ##   ##   # # #   #  ";
        case 'W': return "#   ##   ##   ## # ## # ## # # # # ";
        case 'X': return "#   ##   # # #   #   # # #   ##   #";
        case 'Y': return "#   ##   # # #   #    #    #    #  ";
        case 'Z': return "#####    #   #   #   #   #    #####";
        case '0': return " ### #   ##  ### # ###  ##   # ### ";
        case '1': return "  #   ##    #    #    #    #   ### ";
        case '2': return " ### #   #    #   #   #   #   #####";
        case '3': return "#####   #   #     #     ##   # ### ";
        case '4': return "   #   ##  # # #  # #####   #    # ";
        case '5': return "######    ####     #    ##   # ### ";
        case '6': return "  ##  #   #    #### #   ##   # ### ";
        case '7': return "#####    #   #   #   #    #    #   ";
        case '8': return " ### #   ##   # ### #   ##   # ### ";
        case '9': return " ### #   ##   # ####    #   #  ##  ";
        case '-': return "               #####               ";
        case '&': return " ##  #  # # #   #   # # ##  #  ## #";
        case '!': return "  #    #    #    #    #         #  ";
        case '.': return "                                #  ";
        default:  return nullptr;   /* space and anything unknown: a gap */
    }
}

/* the width of text at a dot pitch (dot spacing) */
inline float width (const String& t, float pitch) { return t.isEmpty() ? 0.0f : ((float) t.length() * 6.0f - 1.0f) * pitch; }

/* draws text centred in r; pitch = distance between dot centres; glow adds a soft halo per dot */
inline void draw (Graphics& g, const String& textIn, Rectangle<float> r, float pitch, Colour c, bool glow = true, bool dimOff = false)
{
    const String t = textIn.toUpperCase();
    const float w = width (t, pitch), h = 7.0f * pitch;
    float x0 = r.getCentreX() - w * 0.5f;
    const float y0 = r.getCentreY() - h * 0.5f;
    const float d = pitch * 0.78f;
    for (int i = 0; i < t.length(); ++i, x0 += 6.0f * pitch)
    {
        const char* gl = glyph (t[i]);
        for (int row = 0; row < 7; ++row)
            for (int col = 0; col < 5; ++col)
            {
                const bool on = gl != nullptr && (int) std::strlen (gl) > row * 5 + col && gl[row * 5 + col] == '#';
                const float cx = x0 + (float) col * pitch + pitch * 0.5f, cy = y0 + (float) row * pitch + pitch * 0.5f;
                if (! on)
                {
                    if (dimOff) { g.setColour (c.withAlpha (0.06f)); g.fillEllipse (cx - d * 0.5f, cy - d * 0.5f, d, d); }
                    continue;
                }
                /* every dot its own little lamp: a touch brighter or dimmer, now and then a tired one */
                const uint32 h = (uint32) ((i * 131 + row * 17 + col * 7 + t.hashCode()) * 2654435761u) >> 24;
                const Colour lamp = c.withMultipliedBrightness (h < 14 ? 0.62f : 0.86f + 0.2f * (float) h / 255.0f);
                if (glow && pitch >= 3.0f)
                {
                    /* a soft bloom around every lamp: wide and faint, then closer and brighter */
                    g.setColour (lamp.withAlpha (0.07f));
                    g.fillEllipse (cx - d * 1.35f, cy - d * 1.35f, d * 2.7f, d * 2.7f);
                    g.setColour (lamp.withAlpha (0.17f));
                    g.fillEllipse (cx - d * 0.9f, cy - d * 0.9f, d * 1.8f, d * 1.8f);
                }
                g.setColour (lamp);
                g.fillEllipse (cx - d * 0.5f, cy - d * 0.5f, d, d);
                if (glow && pitch >= 3.0f)
                {
                    g.setColour (lamp.interpolatedWith (Colours::white, 0.55f).withAlpha (0.7f));   /* the hot core */
                    g.fillEllipse (cx - d * 0.22f, cy - d * 0.22f, d * 0.44f, d * 0.44f);
                }
            }
    }
}
} // namespace dots
