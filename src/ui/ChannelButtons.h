/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* LOW CUT and PRINT, the same two buttons in the mixer and in the inspector */
#pragma once
#include "Theme.h"
#include "../Session.h"

namespace channelButtons
{
    using TrackOf = std::function<te::AudioTrack*()>;

    inline void lowCut (CapButton& b, Session& s, TrackOf track)
    {
        b.textHeight = 10.0f;
        b.isOn = [&s, track] { auto* t = track(); return t != nullptr && s.lowCutOf (*t) > 0; };
        b.onClick = [&s, track] { if (auto* t = track()) s.toggleLowCut (*t); };
        b.onRightClick = [&b, &s, track] {
            auto* t = track();
            if (t == nullptr) return;
            const auto id = t->itemID;
            const float now = s.lowCutOf (*t);
            PopupMenu m;
            m.addSectionHeader ("LOW CUT");
            for (int hz : { 40, 60, 80, 100, 120, 150, 200, 300 })
                m.addItem (String (hz) + " Hz", true, std::abs (now - (float) hz) < 0.5f, [&s, id, hz] {
                    for (auto* x : s.tracks()) if (x->itemID == id) s.setLowCut (*x, (float) hz); });
            m.showMenuAsync (PopupMenu::Options().withTargetComponent (b));
        };
        b.setTooltip ("LOW CUT: takes the rumble out below 80 Hz. Right-click: other frequencies");
    }

    inline void print (CapButton& b, Session& s, TrackOf track)
    {
        b.textHeight = 10.0f;
        b.light = theme::WARN;
        b.isOn = [&s, track] { auto* t = track(); return t != nullptr && s.isPrinting (*t); };
        b.onClick = [&s, track] { if (auto* t = track()) s.setPrinting (*t, ! s.isPrinting (*t)); };
        b.setTooltip ("PRINT: new takes are also written with GATE, EQ and COMP in them, on a track of their own. The dry take is kept");
    }
}
