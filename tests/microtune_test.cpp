/* SPDX-License-Identifier: GPL-3.0-or-later */
/* M1CR0 as a NOTE FX: what a synth hears (its notes and bends, added up) has to be the scale */
#include "../src/MicroTune.h"
#include <cstdio>
#include <map>
using namespace microtune;
static int fails = 0;
#define CHECK(c, what) do { if (! (c)) { std::printf ("FAILED: %s\n", what); ++fails; } } while (0)

/* a synth that plays what it is told */
struct Synth
{
    double range = 48; double bend[16] {}; int pr[16] {}, sl[16] {}; std::map<int, int> on; int lost = 0;
    void hear (std::vector<Msg>& m)
    {
        for (auto& x : m)
        {
            const int t = x.a & 0xF0, c = x.a & 15;
            if (t == 0x90) { if (on.count (c * 128 + x.b)) ++lost; on[c * 128 + x.b] = x.c; }
            if (t == 0x80) { if (! on.erase (c * 128 + x.b)) ++lost; }
            if (t == 0xE0) bend[c] = ((x.c << 7 | x.b) - 8192) / 8192.0 * range;
            if (t == 0xD0) pr[c] = x.b;
            if (t == 0xB0 && x.b == 74) sl[c] = x.c;
        }
        m.clear();
    }
    std::vector<double> pitches() const { std::vector<double> p; for (auto& [k, v] : on) p.push_back (k % 128 + bend[k / 128]); std::sort (p.begin(), p.end()); return p; }
};
static bool near (std::vector<double> a, std::vector<double> b, double tol = 0.004) { if (a.size() != b.size()) return false; for (size_t i = 0; i < a.size(); ++i) if (std::abs (a[i] - b[i]) > tol) return false; return true; }

int main()
{
    std::vector<Msg> o;
    const auto& lib = m1cr0::library();
    const auto just = m1cr0::buildTable (lib[1].scale, 0, 440.0);
    {   /* chords, every scale: exact */
        for (auto& l : lib)
        {
            const auto t = m1cr0::buildTable (l.scale, 0, 440.0);
            Engine e; Synth s; e.setTable (t, 0, o); e.begin (0, o);
            std::vector<double> want;
            for (int k : { 55, 60, 64, 67, 71 }) { e.take (0, 0x90, (uint8_t) k, 100, false, o); want.push_back (t.semitones (k)); }
            s.hear (o); std::sort (want.begin(), want.end());
            CHECK (near (s.pitches(), want), l.scale.name.c_str());
            for (int k : { 55, 60, 64, 67, 71 }) e.take (1, 0x80, (uint8_t) k, 0, false, o);
            s.hear (o); CHECK (s.on.empty() && s.lost == 0, "every note ends");
        }
    }
    {   /* set-up: one group per block, notes never on channel 1 */
        Engine e; e.begin (0, o); CHECK (o.size() == 3 && o[0].b == 101 && o[1].c == 6 && o[2].c == 15, "MPE is switched on in the synth"); o.clear();
        e.begin (0, o); CHECK (o.size() == 2 && o[0].c == 127, "then closed"); o.clear(); e.begin (0, o); CHECK (o.empty(), "then quiet");
        e.take (0, 0x90, 60, 100, false, o); CHECK (o.back().a > 0x90 && o.size() == 2 && (o[0].a & 0xF0) == 0xE0, "bend first, then the note"); o.clear();
    }
    {   /* more notes than channels, the same key again, a wheel, a new scale while it sounds */
        Engine e; Synth s; e.setTable (just, 0, o);
        for (int k = 40; k < 70; ++k) { e.take (0, 0x90, (uint8_t) k, 90, false, o); s.hear (o); }
        CHECK (s.on.size() == 15 && s.lost == 0, "15 voices, the oldest go");
        for (int k = 40; k < 70; ++k) e.take (0, 0x80, (uint8_t) k, 0, false, o);
        s.hear (o); CHECK (s.on.empty(), "and none hangs");
        for (int i = 0; i < 5; ++i) { e.take (0, 0x90, 64, 90, false, o); s.hear (o); } CHECK (s.on.size() == 1 && s.lost == 0, "the same key again");
        e.take (0, 0xE0, 0x7F, 0x7F, true, o); s.hear (o); CHECK (near (s.pitches(), { just.semitones (64) + 2 }, 0.01), "the wheel: two semitones on top");
        e.take (0, 0xE0, 0, 64, true, o); const auto eq = m1cr0::buildTable (lib[0].scale, 0, 432.0); e.setTable (eq, 0, o); s.hear (o); CHECK (near (s.pitches(), { eq.semitones (64) }), "a new tuning moves held notes");
        e.setDetune (0.25, 0, o); s.hear (o); CHECK (near (s.pitches(), { eq.semitones (64) + 0.25 }), "A4 moves everything");
    }
    {   /* an MPE keyboard: two notes, each its own bend, pressure, slide; the next note starts clean */
        Engine e; Synth s; e.setTable (just, 0, o);
        e.take (0, 0x91, 60, 90, true, o); e.take (0, 0x92, 64, 90, true, o); e.take (0, 0xE2, 0, 64 + 2, true, o); e.take (0, 0xD2, 77, 0, true, o); e.take (0, 0xB2, 74, 100, true, o); s.hear (o);
        CHECK (near (s.pitches(), { just.semitones (60), just.semitones (64) + 48.0 * 256 / 8192 }), "one note bends, the other stays");
        CHECK (s.pr[1] == 0 && s.pr[2] == 77 && s.sl[2] == 100, "its pressure and slide too");
        e.stop (0, o, true); s.hear (o); CHECK (s.on.empty(), "all off");
        for (int i = 0; i < 15; ++i) { e.take (0, 0x90, (uint8_t) (50 + i), 90, false, o); } s.hear (o); CHECK (s.pr[2] == 0 && s.sl[2] == 64, "a used channel is clean again");
    }
    {   /* stop: the song's notes go, the hand stays */
        Engine e; Synth s; e.take (0, 0x90, 60, 90, false, o); e.take (0, 0x90, 72, 90, true, o); e.stop (0, o); s.hear (o); CHECK (near (s.pitches(), { 72 }), "stop leaves the hand"); e.take (0, 0x80, 72, 0, true, o); s.hear (o); CHECK (s.on.empty(), "until it lets go");
        e.setMode (true, 2, 0, o); s.hear (o); e.take (0, 0x90, 60, 90, false, o); e.take (0, 0x90, 72, 90, true, o); e.stop (0, o); s.hear (o); CHECK (near (s.pitches(), { 72 }), "mono too");
    }
    for (int range : { 1, 2, 12 })   /* MONO: the last note, legato, back to the one still held */
    {
        Engine e; Synth s; s.range = range; e.setTable (just, 0, o); e.setMode (true, range, 0, o);
        for (int i = 0; i < 4; ++i) e.begin (0, o);
        CHECK (o.size() == 8 && o[2].b == 6 && o[2].c == 0 && o[5].c == range, "mono: MPE off, the range"); s.hear (o);
        e.take (0, 0x90, 60, 90, false, o); e.take (0, 0x90, 64, 90, false, o); s.hear (o); CHECK (near (s.pitches(), { just.semitones (64) }), "mono: the last one");
        e.take (0, 0x80, 64, 0, false, o); s.hear (o); CHECK (near (s.pitches(), { just.semitones (60) }), "mono: back to the held one");
        e.take (0, 0x80, 60, 0, false, o); s.hear (o); CHECK (s.on.empty() && s.lost == 0, "mono: silent");
        e.setMode (false, 2, 0, o); o.clear(); e.begin (0, o); CHECK (o[2].c == 15, "back to MPE"); o.clear();
    }
    {   /* files: a .kbm with keys that play nothing */
        auto k = m1cr0::parseKbm ("! test\n12\n0\n127\n60\n69\n440.0\n12\n0\nx\n2\nx\n4\n5\nx\n7\nx\n9\nx\n11\n"); CHECK (k.keyMap.has_value(), "kbm reads");
        Engine e; Synth s; e.setTable (m1cr0::buildTable (lib[0].scale, *k.keyMap), 0, o);
        e.take (0, 0x90, 61, 90, false, o); e.take (0, 0x90, 62, 90, false, o); s.hear (o); CHECK (near (s.pitches(), { 62 }), "kbm: an x plays nothing");
        auto again = m1cr0::parseScl (m1cr0::writeScl (lib[1].scale), "x"); CHECK (again.scale && std::abs (again.scale->cents[4] - lib[1].scale.cents[4]) < 0.001, "scl: written and read");
    }
    CHECK (fits ("Reeves") == Fits::MPE && fits ("KONSEQUENT 73") == Fits::MONO && fits ("Holzweg") == Fits::NOBEND && fits ("WUESTENWIND") == Fits::MONO && fits ("DR34MLESS") == Fits::SWITCH, "who can what");
    std::printf (fails == 0 ? "m1cr0: ok\n" : "m1cr0: %d failed\n", fails);
    return fails == 0 ? 0 : 1;
}
