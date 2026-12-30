#pragma once
#include "../Session.h"

/* The playhead in the hand (TRACK and BEAT), like Cubase:
     left / right  it follows the mouse on the grid, and held at the edge of the view it pulls the song along, slowly first and then
                   faster - all the way to 0. While the song plays it is put down where you let go
     down / up     zooms in / out around it: the playhead stands still on the screen, the song opens or closes on both sides
   One hold can do both, one after the other. A hand is never quite straight: the other way counts only after a clear pull, so a
   zoom does not move the playhead and a move does not zoom. */
struct HeadHand
{
    enum class Way { none, move, zoom };
    bool on = false, coast = false, moved = false;                  /* moved: it has another place now (a zoom alone changes nothing) */
    Way way = Way::none;
    double at = 0;                                   /* beats: where it is held */
    static constexpr float zone = 18.0f;             /* so close to the edge the song starts to move */

    void grab (Point<float> p) { on = true; moved = coast = false; way = Way::none; pivot = p; downX = p.x; offX = 0; since = last = 0; }
    /* let go: a zoom still on its way runs out softly (a quick flick of the hand is not cut off) */
    void drop() { coast = on && way == Way::zoom; on = moved = false; if (! coast) way = Way::none; }
    void stop() { if (! on) { coast = false; way = Way::none; } }      /* something else zooms or moves the view */
    bool used() const { return way != Way::none; }
    bool zooming() const { return (on || coast) && way == Way::zoom; }

    /* which way the hand goes. headX: where the playhead stands on the screen; false: it has not moved yet */
    bool feel (Point<float> p, float headX, float px)
    {
        const float dx = std::abs (p.x - pivot.x), dy = std::abs (p.y - pivot.y);
        if (way == Way::none)
        {
            if (jmax (dx, dy) < 3.0f) return false;
            if (dy > dx) startZoom (pivot, headX, px); else way = Way::move;
        }
        else if (way == Way::zoom)
        {
            if (dy >= 6.0f) pivot = p;
            else if (dx > 24.0f) { way = Way::move; offX = headX - p.x; downX = p.x; since = 0; pivot = p; }
        }
        else if (dx >= 6.0f) pivot = p;
        else if (dy > 24.0f) startZoom (p, headX, px);
        if (way == Way::zoom) want = zoomPx * std::exp ((p.y - zoomY) * 0.012f);
        return true;
    }

    /* left / right: moves the view (scroll, in beats) and the playhead */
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
            offX *= (float) std::exp (-dt * 12.0);     /* at the edge the playhead comes to the mouse: 0 can be reached */
            if (std::abs (offX) < 0.5f) offX = 0;
        }
        last = now;
        const double beat = scroll + (jlimit (left, left + width, x + offX) - left) / px;
        at = jmax (0.0, fine ? beat : s.snapBeat (beat));
        moved = true;
        if (! s.edit->getTransport().isPlaying()) put (s);
    }

    /* down / up: one picture of the zoom. It runs after the hand softly, so the steps of the mouse are not seen.
       still: the playhead keeps its place on the screen; else (the song plays, no FOLLOW) it runs on and the zoom is around it.
       true: something changed */
    bool glide (double beat, bool still, float left, float least, float most, float& px, double& scroll, bool atOnce = false)
    {
        if (! zooming() || px <= 0) return false;
        const double now = Time::getMillisecondCounterHiRes(), dt = last > 0 ? jlimit (0.0, 0.05, (now - last) * 0.001) : 0.016;
        last = now;
        const float to = jlimit (least, most, want), was = px;
        const double x = still ? (double) (stand - left) : (beat - scroll) * px;
        px = atOnce || std::abs (std::log (to / px)) < 0.001f ? to : px * (float) std::exp (std::log ((double) to / px) * (1.0 - std::exp (-dt / 0.045)));
        const double from = scroll;
        if (px != was || still) scroll = jmax (0.0, beat - x / px);
        steady = still && scroll > 0;
        if (coast && px == to) stop();
        return px != was || std::abs (scroll - from) * px > 0.75;
    }
    /* its place on the screen while it is zoomed around (the view itself lies on whole pixels, that would let it tremble) */
    bool stands() const { return zooming() && steady; }
    float place() const { return stand; }

    void put (Session& s) const { s.edit->getTransport().setPosition (s.edit->tempoSequence.toTime (te::BeatPosition::fromBeats (at))); }

    /* the grip on its top, in the ruler */
    static Path grip (float x, float y)
    {
        Path p; p.startNewSubPath (x - 5.5f, y); p.lineTo (x + 5.5f, y); p.lineTo (x + 5.5f, y + 5.0f); p.lineTo (x, y + 11.0f); p.lineTo (x - 5.5f, y + 5.0f); p.closeSubPath();
        return p;
    }
    static constexpr const char* tip = "PLAYHEAD: drag it left or right, at the edge the song moves along  |  pull down: zoom in on it, up: zoom out  |  shift: without the grid  |  Home: back to bar 1";
private:
    void startZoom (Point<float> p, float headX, float px) { way = Way::zoom; pivot = p; zoomY = p.y; zoomPx = want = px; stand = headX; steady = false; last = 0; }
    Point<float> pivot; float downX = 0, offX = 0, zoomY = 0, zoomPx = 1, want = 1, stand = 0; bool steady = false; double since = 0, last = 0;
};
