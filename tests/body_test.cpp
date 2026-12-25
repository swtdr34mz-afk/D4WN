/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
#include "../src/BodyMusic.h"
#include <cstdio>
#include <map>
using namespace bodymusic;
static int bad = 0;
static void ok (bool c, const char* what) { if (! c) { ++bad; std::printf ("FAILED %s\n", what); } }
int main()
{
    /* the same as 3Y3's own page says */
    const char* am[7] = { "Am", "C", "Dm", "Em", "F", "G", "Asus4" };
    for (int i = 0; i < 7; ++i) ok (chordName (9, 0, i) == am[i], am[i]);
    ok (chord (9, 0, 0) == std::vector<int> ({ 57, 60, 64, 67 }) && tune (9, 0, 0) == 57 && tune (9, 0, 5) == 69, "Am and the melody");
    for (int k = 0; k < 12; ++k) for (int m = 0; m < 4; ++m) for (int i = 0; i < 7; ++i)
    {
        auto in = [&] (int n) { for (int s : mood (m).scale) if (((n - k) % 12 + 12) % 12 == s) return true; return false; };
        for (int n : chord (k, m, i)) ok (in (n) && n >= 55 && n <= 67, "chord in the key");
        ok (in (tune (k, m, i)), "note in the key"); ok (in (snap (60 + i, k, m)), "hum in the key");
    }
    /* played in blocks: every note that starts ends, picks land on the grid, nothing is lost */
    auto run = [] (Picker& p, Picker::In& in, const Picker::Set& s, double& beat, int blocks, bool playing, std::vector<Msg>& all, double& t) {
        for (int b = 0; b < blocks; ++b) { std::vector<Msg> o; const double secs = 512 / 48000.0; p.render (in, s, beat, secs, 2.0, playing, o); for (auto m : o) { m.at += t; all.push_back (m); } t += secs; if (playing) beat += secs * 2.0; } };
    {
        Picker p; Picker::In in; Picker::Set s; double beat = 0.1, t = 0; std::vector<Msg> a;
        run (p, in, s, beat, 10, true, a, t); ok (a.empty(), "nothing by itself");
        in.chord = 2; run (p, in, s, beat, 60, true, a, t); ok (a.size() == 4 && std::abs ((0.1 + a[0].at * 2) * 2 - std::round ((0.1 + a[0].at * 2) * 2)) < 1e-6, "a chord on the 8th");
        for (int k = 0; k < 3; ++k) { in.pick[in.picks % 8] = k; ++in.picks; } const size_t from = a.size(); run (p, in, s, beat, 200, true, a, t);
        int on = 0; for (size_t i = from; i < a.size(); ++i) if (a[i].on) { ++on; const double g = (0.1 + a[i].at * 2) * 4; ok (std::abs (g - std::round (g)) < 1e-6, "notes on the 16th"); } ok (on == 3, "three picks, three notes");
        in.hum = 64; run (p, in, s, beat, 5, false, a, t); ok (p.held() == 5, "a hum joins"); in.hum = 0; in.chord = -1; run (p, in, s, beat, 5, false, a, t); ok (p.held() == 0, "STOP");
        std::map<int, int> h; for (auto& m : a) { if (m.on) ok (h[m.note]++ == 0, "never twice"); else ok (h[m.note]-- == 1, "an off for every on"); } for (auto& [n, c] : h) ok (c == 0, "nothing hangs");
    }
    {   /* pads: at once, the same note from two chords is not cut */
        Picker p; Picker::In in; Picker::Set s; s.look = false; s.chords = true; double beat = 0, t = 0; std::vector<Msg> a;
        in.pads = 1; run (p, in, s, beat, 1, true, a, t); ok (a.size() == 4 && a[0].at == 0, "a pad at once"); in.pads = 3; run (p, in, s, beat, 1, true, a, t); in.pads = 2; run (p, in, s, beat, 1, true, a, t);
        ok (p.held() == (int) chord (9, 0, 1).size(), "the second chord is whole"); std::vector<Msg> o; p.stop (o); ok (p.held() == 0 && ! o.empty(), "stop");
    }
    std::printf ("body: %s\n", bad == 0 ? "ok" : "FAILED"); return bad != 0;
}
