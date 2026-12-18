/* MIDI CAPTURE without the engine: the last phrase, held notes, the pedal, song positions, the tempo guess */
#include "../src/MidiCapture.h"
#include <cstdio>
using namespace midicap;
static int fails = 0;
#define CHECK(c, msg) do { if (! (c)) { std::printf ("FAIL: %s\n", msg); ++fails; } } while (0)

static void note (std::vector<Event>& ev, double ms, double len, int pitch, double edit = -1)
{
    ev.push_back ({ ms, edit, 0x90, (uint8_t) pitch, 100 });
    ev.push_back ({ ms + len, edit < 0 ? -1 : edit + len / 1000.0, 0x80, (uint8_t) pitch, 0 });
}
static std::vector<Event> sorted (std::vector<Event> ev)
{
    std::stable_sort (ev.begin(), ev.end(), [] (const Event& a, const Event& b) { return a.ms < b.ms; });
    return ev;
}

int main()
{
    /* two phrases 10 s apart: only the last one */
    {
        std::vector<Event> ev;
        for (int i = 0; i < 4; ++i) note (ev, 1000 + i * 500, 400, 60 + i);
        for (int i = 0; i < 6; ++i) note (ev, 15000 + i * 500, 400, 70 + i);
        auto t = lastTake (sorted (ev), 20000);
        CHECK (t.notes.size() == 6, "last phrase only");
        CHECK (t.notes.front().pitch == 70, "starts with the last phrase");
        CHECK (! t.played, "stopped song");
        CHECK (std::abs (t.notes[0].off - t.notes[0].on - 400) < 1e-6, "length kept");
        /* caught once: not again */
        auto t2 = lastTake (sorted (ev), 20000, t.endMs);
        CHECK (t2.notes.empty(), "nothing new after a capture");
    }
    /* a long note bridges the silence: one phrase */
    {
        std::vector<Event> ev;
        note (ev, 0, 9000, 48);
        note (ev, 500, 300, 60);
        note (ev, 8000, 300, 62);
        auto t = lastTake (sorted (ev), 12000);
        CHECK (t.notes.size() == 3, "held note keeps the phrase together");
    }
    /* a key still held: ends now */
    {
        std::vector<Event> ev { { 100, -1, 0x90, 64, 90 } };
        auto t = lastTake (ev, 2100);
        CHECK (t.notes.size() == 1 && std::abs (t.notes[0].off - 2100) < 1e-6, "held key ends now");
    }
    /* note on with velocity 0 = note off, other channels apart */
    {
        std::vector<Event> ev { { 0, -1, 0x90, 60, 80 }, { 10, -1, 0x91, 60, 80 }, { 200, -1, 0x90, 60, 0 }, { 300, -1, 0x81, 60, 0 } };
        auto t = lastTake (ev, 1000);
        CHECK (t.notes.size() == 2, "two channels");
        CHECK (std::abs (t.notes[0].off - 200) < 1e-6 && std::abs (t.notes[1].off - 300) < 1e-6, "vel 0 is a note off");
    }
    /* played while the song ran: song positions kept, pedal in */
    {
        std::vector<Event> ev;
        for (int i = 0; i < 4; ++i) note (ev, 5000 + i * 250, 200, 60, 2.0 + i * 0.25);
        ev.push_back ({ 4990, 1.99, 0xb0, 64, 127 });
        ev.push_back ({ 6100, 3.1, 0xb0, 64, 0 });
        auto t = lastTake (sorted (ev), 9000);
        CHECK (t.played, "song positions");
        CHECK (std::abs (t.notes[1].editOn - 2.25) < 1e-9, "position of note 2");
        CHECK (t.pedal.size() == 2, "sustain pedal caught");
    }
    /* ignored: other CCs */
    CHECK (! wanted (0xb0, 1) && wanted (0xb0, 64) && wanted (0x93, 10) && ! wanted (0xe0, 0), "wanted");
    /* the ring: same key twice in one block (two inputs) = once */
    {
        auto& s = Shared::get();
        s.add (100.0, -1, 0x90, 60, 100);
        s.add (100.5, -1, 0x90, 60, 100);
        s.add (300.0, -1, 0x80, 60, 0);
        CHECK (s.snapshot().size() == 2, "duplicate dropped");
    }
    /* tempo: eighths at 96 BPM with a few rests; straight quarters at 124 */
    {
        std::vector<double> on;
        const double e = 30.0 / 96.0;
        for (int i = 0; i < 32; ++i) if (i % 5 != 3) on.push_back (0.37 + i * e);
        CHECK (std::abs (guessBpm (on) - 96) <= 1, "96 BPM eighths");
        on.clear();
        for (int i = 0; i < 16; ++i) on.push_back (i * 60.0 / 124.0);
        const double b = guessBpm (on);
        CHECK (std::abs (b - 124) <= 1 || std::abs (b - 62) <= 1, "124 BPM quarters");
        on = { 0, 0.13, 0.71, 0.9, 1.37, 2.02, 2.11, 2.9, 3.33 };
        CHECK (guessBpm (on) == 0, "free playing: no tempo");
        CHECK (guessBpm ({ 0, 0.5, 1 }) == 0, "too few notes");
    }
    if (fails == 0) std::printf ("capture: all ok\n");
    return fails == 0 ? 0 : 1;
}
