/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* MATCH in the song (EffectMatch.h does the sums): a right-click on an effect. The switch and the gain it found are in the effect's
 * state, so a saved song, a copy and an export have them. */
#pragma once
#include "Common.h"
#include "EffectMatch.h"

namespace match
{
bool can (te::Plugin&);                       /* an effect: not a synth, not D4WN's own hidden parts, not the MASTERING */
bool isOn (te::Plugin&);
void set (te::Plugin&, bool);                 /* one UNDO step */
void listenAgain (te::Plugin&);
void listenAgain (te::Edit&);                 /* all of them: AUTO GAIN has changed what goes in */
String words (te::Plugin&);                   /* "-4.2 dB", "..." while it listens, empty: off */
void addTo (PopupMenu&, te::Plugin::Ptr, std::function<void()> done = {});
void install();                               /* once, at the start: before the first song */

/* a few times a second: UNDO, what was found goes into the song, a knob that was turned */
class Tender
{
public:
    void tend (te::Edit&);
private:
    struct Seen { std::vector<float> values; std::vector<int> restless; };
    std::map<te::EditItemID, Seen> seen;
};
}
