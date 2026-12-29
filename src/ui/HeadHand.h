#pragma once
#include "../Session.h"

/* The playhead in the hand (TRACK and BEAT): it follows the mouse on the grid, and held at the edge of the view it pulls the song
   along, slowly first and then faster - all the way to 0. While the song plays it is put down where you let go. */
struct HeadHand
{
    bool on = false, moved = false;
    double at = 0;                                   /* beats: where it is held */
    static constexpr float zone = 18.0f;             /* so close to the edge the song starts to move */

    void grab (float x) { on = true; moved = false; downX = x; since = last = 0; }
    void drop() { on = moved = false; }

    /* what the mouse asks for: moves the view (scroll, in beats) and the playhead */
    void drag (Session& s, float x, bool fine, float left, float width, float px, double& scroll)
    {
        const double now = Time::getMillisecondCounterHiRes();
        const bool back = x < left + zone && x <= downX, on2 = x > left + width - zone && x >= downX;
        if (! back && ! on2) since = 0;
        else
        {
            if (since <= 0) { since = now; last = now - 16; }
            const double dt = jlimit (0.0, 0.05, (now - last) * 0.001), held = (now - since) * 0.001;
            const float deep = back ? left + zone - x : x - (left + width - zone);
            const double speed = (200.0 + 26.0 * jlimit (0.0f, 60.0f, deep)) * (1.0 + 2.5 * held);      /* pixels a second */
            scroll = jmax (0.0, scroll + (back ? -1.0 : 1.0) * speed * dt / px);
        }
        last = now;
        const double beat = scroll + (jlimit (left, left + width, x) - left) / px;
        at = jmax (0.0, fine ? beat : s.snapBeat (beat));
        if (! s.edit->getTransport().isPlaying()) put (s);
    }
    void put (Session& s) const { s.edit->getTransport().setPosition (s.edit->tempoSequence.toTime (te::BeatPosition::fromBeats (at))); }

    /* the grip on its top, in the ruler */
    static Path grip (float x, float y)
    {
        Path p; p.startNewSubPath (x - 5.5f, y); p.lineTo (x + 5.5f, y); p.lineTo (x + 5.5f, y + 5.0f); p.lineTo (x, y + 11.0f); p.lineTo (x - 5.5f, y + 5.0f); p.closeSubPath();
        return p;
    }
private:
    float downX = 0; double since = 0, last = 0;
};
