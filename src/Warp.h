/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* WARP: a moment in a recording is pinned and pulled to another place, the sound between two pins gets longer or shorter,
   its pitch stays. The pins are the engine's own warp markers in the clip, so they are saved with the song, go along when
   a clip is cut or copied, and UNDO knows them. Two times: `src` in the recording, `at` in the recording as it is warped */
#pragma once
#include "Session.h"

namespace warp
{
struct Pin { double src = 0, at = 0; };
struct Piece { double b0 = 0, b1 = 0, s0 = 0, s1 = 0; };      /* from beat to beat in the song, from second to second in the recording */

bool can (te::Clip*, String* why = nullptr);                  /* (why not, as a sentence for the one who clicked) */
double toFile (te::AudioClipBase&, double beat);              /* a place in the song -> `at` */
double toBeat (te::AudioClipBase&, double at);

std::vector<Pin> pins (te::AudioClipBase&);                   /* as saved; empty: never warped */
std::vector<Pin> base (te::AudioClipBase&);                   /* the same with an end on both sides: what one sees of a clip stays where it begins and ends */
bool inside (te::AudioClipBase&, const Pin&);                 /* one you can take, not one of the ends */
bool warped (te::AudioClipBase&);                             /* does it sound different from the recording? */
double source (const std::vector<Pin>&, double at);
double place (const std::vector<Pin>&, double src);
std::vector<Pin> with (std::vector<Pin>, double src, double to);      /* one more, or one that moves; never over its neighbours */
std::vector<Piece> pieces (te::AudioClipBase&, const std::vector<Pin>&);

std::vector<double> hits (Session&, te::AudioClipBase&, double from, double to);      /* where it bangs, in seconds of the recording */

/* each of them one step for UNDO */
void pull (Session&, te::AudioClipBase&, double src, double to);
bool drop (Session&, te::AudioClipBase&, double src);
void clear (Session&, te::AudioClipBase&);
int ontoGrid (Session&, te::AudioClipBase&, double grid);     /* every hit onto the next line of the grid; how many */
}
