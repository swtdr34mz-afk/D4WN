/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
#include "../src/OneChannel.h"
#include <cstdio>
static int fails = 0;
static void ok (bool good, const char* what) { std::printf ("%s %s\n", good ? "ok  " : "FAIL", what); if (! good) ++fails; }
struct Port
{
    midiuse::OneChannel c; double ms = 10000;
    int send (int st, int ch, int a, int b) { const uint8_t d[] = { (uint8_t) (st | (ch - 1)), (uint8_t) a, (uint8_t) b }; return c.map (d, 3, ms); }
    int on (int ch, int k) { return send (0x90, ch, k, 100); }
    int off (int ch, int k) { return send (0x80, ch, k, 0); }
    int cc (int ch, int n, int v) { return send (0xb0, ch, n, v); }
    int bend (int ch) { return send (0xe0, ch, 0, 64); }
};
int main()
{
    { Port p; ok (p.on (1, 60) == 1 && p.on (1, 64) == 1 && p.bend (1) == 1 && p.off (1, 60) == 1, "a keyboard on channel 1: nothing changes"); }
    { Port p; bool good = p.on (3, 60) == 1 && p.on (3, 64) == 1; p.ms += 300; good = good && p.cc (3, 64, 127) == 1 && p.bend (3) == 1 && p.cc (3, 1, 9) == 1 && p.off (3, 60) == 1 && p.off (3, 64) == 1;
      p.ms += 200; good = good && p.on (3, 62) == 1 && p.send (0x90, 3, 62, 0) == 1; ok (good && ! p.c.many, "a keyboard on channel 3 plays on 1: keys, pedal, wheels, the note off with velocity 0"); }
    { Port p; ok (p.cc (3, 64, 127) == 1 && p.on (3, 60) == 1, "the pedal is down before the first note"); }
    { Port p; p.on (3, 60); p.off (3, 60); p.ms += 2000; bool good = p.bend (3) == 1; p.ms += 200; ok (good && p.on (3, 61) == 1, "a pitch wheel between two notes makes no MPE keyboard of it"); }
    { Port p; bool good = p.on (3, 60) == 1 && p.off (3, 60) == 1; p.ms += 5000; good = good && p.on (5, 60) == 1 && p.off (5, 60) == 1; p.ms += 5000; ok (good && p.on (1, 60) == 1 && ! p.c.many, "set to another channel meanwhile"); }
    { Port p; bool good = true; for (int i = 0; i < 6; ++i) { const int ch = 2 + i; p.bend (ch); p.cc (ch, 74, 64); p.send (0xd0, ch, 0, 0); p.ms += 0.5; good = good && p.on (ch, 60 + i) == ch && p.bend (ch) == ch; p.ms += 80; } for (int i = 0; i < 6; ++i) good = good && p.off (2 + i, 60 + i) == 2 + i;
      ok (good && p.c.many, "an MPE keyboard: every note keeps its channel, from the first one on"); }
    { Port p; ok (p.on (2, 60) == 1 && p.on (3, 64) == 3 && p.on (4, 67) == 4 && p.off (2, 60) == 1 && p.off (3, 64) == 3 && p.on (2, 60) == 2 && p.off (2, 60) == 2, "an MPE keyboard that does not shape its notes first: known from the second note, the first ends where it began"); }
    { Port p; p.cc (1, 101, 0); p.cc (1, 100, 6); p.cc (1, 6, 15); ok (p.on (2, 60) == 2, "it says itself that it is MPE"); }
    { Port p; bool good = p.on (2, 40) == 1; p.ms += 100; good = good && p.on (1, 70) == 1; p.ms += 100; ok (good && p.on (2, 41) == 2 && p.on (1, 72) == 1, "a split keyboard keeps its two channels"); }
    { Port p; ok (p.on (10, 36) == 10 && p.on (4, 60) == 1 && p.on (10, 38) == 10 && p.off (10, 36) == 10 && p.on (4, 62) == 1 && ! p.c.many, "pads on channel 10 stay there, the keys beside them go to 1"); }
    { Port p; p.c.raw = true; bool good = p.on (3, 60) == 3; p.c.raw = false; good = good && p.off (3, 60) == 3 && p.on (3, 60) == 1; p.c.raw = true; ok (good && p.off (3, 60) == 1 && p.on (3, 61) == 3, "to a hardware synth as it is played; a key held over the change ends where it began"); }
    { Port p; const uint8_t f8[] = { 0xf8 }, sx[] = { 0xf0, 0x7f, 0xf7 }; ok (p.c.map (f8, 1, 0) == 0 && p.c.map (sx, 3, 0) == 0, "a clock and a SysEx have no channel"); }
    ok (midiuse::mpeByName ("osmose port 1") && ! midiuse::mpeByName ("keylab mkii 61 midi") && ! midiuse::mpeByName ("launchkey mk4 61"), "MPE by name");
    std::printf ("%s\n", fails == 0 ? "PASSED" : "FAILED"); return fails == 0 ? 0 : 1;
}
