/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* THE CRATE: every loop of the song in one place, like records in a crate (asked for: the verse's bass, the hook's drums, by name, to be
 * dragged into the arrangement). Nobody puts anything in by hand: what lies in the song or in LIVE is there, the same loop once, however
 * often it is used. What is deleted from the song stays in the crate, kept with the song, until it is thrown out.
 * The view is ui/CrateView.h. */
#pragma once
#include "Session.h"

namespace crate
{
enum Kind { drums, notes, audio };
struct Note { double at, len; int key, vel; };      /* beats from the loop's beginning */
struct Item
{
    String sig, name, trackName; te::EditItemID first, track; Kind kind = notes; Colour colour;
    int count = 0;              /* how often it is in the arrangement */
    bool live = false;          /* in a slot of LIVE */
    bool kept = false;          /* only here any more */
    double beats = 0, off = 0; ValueTree state;
};
std::vector<Item> look (Session&);
std::optional<Item> find (Session&, const String& sig);
std::vector<Note> notesOf (const Item&);
String shownName (Session&, const Item&);           /* its own name, or something better than "Clip" */
void keep (Session&, te::Clip&);                    /* before it is deleted */
void throwOut (Session&, const String& sig);
void rename (Session&, const Item&, const String&); /* every copy of it */
void select (Session&, const Item&);
te::Clip* put (Session&, const Item&, te::AudioTrack&, double beat);      /* nullptr: that track cannot play it */
}
