// SPDX-License-Identifier: GPL-3.0-or-later
#include <memory>
#include "../src/NoteFx.h"
#include <cstdio>
#include <string>
using namespace notefx;
static int fails = 0;
#define CHECK(c, m) do { if (! (c)) { std::printf ("FAIL: %s\n", m); ++fails; } } while (0)

static Settings of (int kind) { Settings s; s.kind = kind; for (int i = 0; i < numKnobs; ++i) s.k[(size_t) i] = knobInfo (kind, i).def; return s; }
static std::string str (const std::vector<Note>& v) { std::string s; char b[64]; for (auto& n : v) { std::snprintf (b, sizeof b, "%d@%.3f+%.3f ", n.note, n.start, n.len); s += b; } return s; }

/* as the plugin does it: blocks of any size. Every note that begins must end */
static std::vector<Ev> live (Engine& e, std::vector<Ev> in, double from, double to, double block, bool locked = true)
{
    std::vector<Ev> out, part; size_t i = 0;
    for (double t = from; t < to - 1.0e-9; t += block) { part.clear(); const double end = std::min (to, t + block); for (; i < in.size() && in[i].at < end; ++i) part.push_back (in[i]); e.render (part, t, end, locked, out); }
    return out;
}
static bool balanced (const std::vector<Ev>& v)
{
    int on[17][128] = {}; double last = -1e9;
    for (auto& e : v) { if (e.at < last - 1.0e-9) return false; last = e.at; auto& o = on[e.ch][e.note]; if (e.on) { if (o) return false; o = 1; } else { if (! o) return false; o = 0; } }
    for (auto& r : on) for (int x : r) if (x) return false;
    return true;
}

int main()
{
    const std::vector<Note> chord { { 0, 4, 60, 100 }, { 0, 4, 64, 100 }, { 0, 4, 67, 100 }, { 4, 4, 57, 100 }, { 4, 4, 60, 100 }, { 4, 4, 64, 100 } };
    {   /* ARP */
        auto s = of (ARP);
        auto n = renderNotes ({ s }, chord, 0, 8, 120);
        CHECK (n.size() == 32, "arp: 16ths over two bars");
        CHECK (n[0].note == 60 && n[1].note == 64 && n[2].note == 67 && n[3].note == 60 && std::abs (n[1].start - 0.25) < 1e-6 && std::abs (n[1].len - 0.15) < 1e-6, "arp: up");
        CHECK (n[16].note == 57 && std::abs (n[16].start - 4) < 1e-6, "arp: a new chord begins at its lowest");
        s.choice = DOWN; n = renderNotes ({ s }, chord, 0, 8, 120); CHECK (n[0].note == 67 && n[1].note == 64, "arp: down");
        s.choice = UPDOWN; n = renderNotes ({ s }, chord, 0, 4, 120); CHECK (n[2].note == 67 && n[3].note == 64 && n[4].note == 60 && n[5].note == 64, "arp: up down turns without a double");
        s.choice = CHORD; n = renderNotes ({ s }, chord, 0, 1, 120); CHECK (n.size() == 12, "arp: chord");
        s.choice = UP; s.k[2] = 2; n = renderNotes ({ s }, chord, 0, 4, 120); CHECK (n[3].note == 72 && n[5].note == 79 && n[6].note == 60, "arp: two octaves");
        s.k[2] = 1; s.k[3] = 75; n = renderNotes ({ s }, chord, 0, 4, 120); CHECK (std::abs (n[1].start - 0.375) < 1e-6 && std::abs (n[2].start - 0.5) < 1e-6, "arp: swing");
        s.k[3] = 50; s.k[1] = 200; for (int o = 0; o < numOrders; ++o) for (int r = 0; r < numRates; ++r) { s.choice = o; s.k[0] = (float) r; Engine e; e.set = s; std::vector<Ev> in; for (auto& c : chord) if (c.start < 1) { in.push_back ({ c.start, true, c.note, c.vel, 1 }); } for (auto& c : chord) if (c.start < 1) in.push_back ({ 3.1, false, c.note, 0, 1 }); auto v = live (e, in, 0, 12, 0.0213); if (! balanced (v)) { std::printf ("order %d rate %d\n", o, r); CHECK (false, "arp: every note ends"); } }
    }
    {   /* the same in blocks as in one go, a key a little late, stopped */
        for (int kind : { ARP, TOXIC, ECHO, HUMAN, SCALE })
        {
            auto s = of (kind); s.steps = firstSteps(); s.songKey = 12; if (kind == TOXIC) s.k[5] = 40;
            std::vector<Ev> in; for (auto& c : chord) { in.push_back ({ c.start, true, c.note, c.vel, 1 }); in.push_back ({ c.start + c.len - 0.1, false, c.note, 0, 1 }); }
            std::stable_sort (in.begin(), in.end(), [] (auto& a, auto& b) { return a.at < b.at; });
            Engine a, b; a.set = b.set = s;
            auto va = live (a, in, 0, 24, 0.0107), vb = live (b, in, 0, 24, 0.37);
            bool same = va.size() == vb.size(); for (size_t i = 0; same && i < va.size(); ++i) same = std::abs (va[i].at - vb[i].at) < 1e-6 && va[i].note == vb[i].note && va[i].on == vb[i].on && va[i].vel == vb[i].vel;
            CHECK (same, (std::string (kindName (kind)) + ": the block size does not matter").c_str());
            CHECK (balanced (va) && va.size() > 10, (std::string (kindName (kind)) + ": every note ends").c_str());
        }
        Engine e; e.set = of (ARP);
        auto v = live (e, { { 1.05, true, 60, 100, 1, true }, { 1.9, false, 60, 0, 1, true } }, 0, 3, 0.02);
        CHECK (! v.empty() && std::abs (v[0].at - 1.05) < 1e-6 && std::abs (v[2].at - 1.25) < 1e-6, "a key a hair late plays at once, the next is on the grid");
        Engine f; f.set = of (ARP);
        v = live (f, { { 1.13, true, 60, 100, 1, true } }, 0, 3, 0.02, false);
        CHECK (! v.empty() && std::abs (v[0].at - 1.13) < 1e-6 && std::abs (v[2].at - 1.38) < 1e-6, "stopped: it begins with the key");
        std::vector<Ev> end; f.stop (3, end, true); v.insert (v.end(), end.begin(), end.end()); CHECK (balanced (v), "stop ends everything");
        Engine h; h.set = of (ARP); h.set.hold = true;
        v = live (h, { { 0, true, 60, 100, 1, true }, { 0.5, false, 60, 0, 1, true }, { 4, true, 65, 100, 1, true }, { 4.5, false, 65, 0, 1, true } }, 0, 8, 0.02);
        int c60 = 0, c65 = 0; for (auto& x : v) if (x.on) { (x.note == 60 ? c60 : c65)++; if (x.note == 60) CHECK (x.at < 4, "hold: the new key takes over"); }
        CHECK (c60 == 16 && c65 == 16, "hold: goes on after you let go");
    }
    {   /* SCALE */
        auto s = of (SCALE); s.key = 0; s.scale = 0;
        auto one = [&] (int n) { auto v = renderNotes ({ s }, { { 0, 1, n, 100 } }, 0, 4, 120); return v.empty() ? -1 : v[0].note; };
        CHECK (one (60) == 60 && one (61) == 60 && one (66) == 65 && one (71) == 71, "scale: nearest");
        s.k[0] = 2; CHECK (one (60) == 64 && one (62) == 65 && one (71) == 74, "scale: two notes up in the key");
        s.k[0] = -1; CHECK (one (60) == 59, "scale: one down");
        s.k[0] = 0; s.k[1] = -1; CHECK (one (60) == 48, "scale: an octave down");
        s.k[1] = 0; s.choice = 1; CHECK (one (61) == -1 && one (60) == 60, "scale: silent outside");
        s = of (SCALE); CHECK (one (61) == 61, "scale: no key known: as played");
        s.songKey = 21; CHECK (one (61) == 60 && one (69) == 69, "scale: the song's A minor");
    }
    {   /* ECHO */
        auto s = of (ECHO);
        auto n = renderNotes ({ s }, { { 0, 0.25, 60, 100 } }, 0, 8, 120);
        CHECK (n.size() == 4 && std::abs (n[1].start - 0.75) < 1e-6 && std::abs (n[3].start - 2.25) < 1e-6 && n[1].vel == 65 && n[2].vel == 42 && std::abs (n[2].len - 0.25) < 1e-6, "echo: three, quieter");
        s.k[3] = 7; n = renderNotes ({ s }, { { 0, 0.25, 60, 100 } }, 0, 8, 120); CHECK (n[1].note == 67 && n[2].note == 74, "echo: climbs");
        s.k[3] = 4; s.songKey = 0; n = renderNotes ({ s }, { { 0, 0.25, 60, 100 } }, 0, 8, 120); CHECK (n[1].note == 64 && n[2].note == 67 && n[3].note == 72, "echo: climbs in the key");
    }
    {   /* HUMANIZE */
        auto s = of (HUMAN); std::vector<Note> in; for (int i = 0; i < 64; ++i) in.push_back ({ i * 0.25, 0.2, 60, 100 });
        auto n = renderNotes ({ s }, in, 0, 16, 120); bool moved = false, ok = n.size() == 64; int lo = 127, hi = 0;
        for (size_t i = 0; ok && i < n.size(); ++i) { const double d = n[i].start - in[i].start; ok = d > -1e-6 && d < 0.021; moved = moved || d > 0.005; lo = std::min (lo, n[i].vel); hi = std::max (hi, n[i].vel); }
        CHECK (ok && moved && lo < 92 && hi > 108, "humanize: a little late, louder and softer");
        s.k[3] = 50; const auto m = renderNotes ({ s }, in, 0, 16, 120).size(); CHECK (m > 18 && m < 46, "humanize: chance");
        s.k[3] = 100; s.k[0] = s.k[1] = s.k[2] = 0; CHECK (str (renderNotes ({ s }, in, 0, 16, 120)) == str (in), "humanize: at zero nothing changes");
    }
    {   /* T0X1C */
        auto s = of (TOXIC); s.key = 9; s.scale = 1;
        for (int i = 0; i < 16; i += 4) { s.steps[(size_t) i].on = true; s.steps[(size_t) i].row = i / 4 * 2; }
        auto n = renderNotes ({ s }, { { 0, 8, 57, 100 } }, 0, 8, 120);
        CHECK (n.size() == 8 && n[0].note == 57 && n[1].note == 60 && n[2].note == 64 && n[3].note == 67 && std::abs (n[1].start - 1) < 1e-6, "t0x1c: up the key from the held one");
        s.chord = true; n = renderNotes ({ s }, { { 0, 8, 57, 100 }, { 0, 8, 61, 100 }, { 0, 8, 64, 100 } }, 0, 4, 120);
        CHECK (n[0].note == 57 && n[1].note == 64 && n[2].note == 57 + 12 + 4 && n[3].note == 57 + 24, "t0x1c: the chord's notes");
        s.chord = false; s.steps[0].ratchet = 4; n = renderNotes ({ s }, { { 0, 8, 57, 100 } }, 0, 1, 120); CHECK (n.size() == 4 && std::abs (n[1].start - 0.0625) < 1e-6, "t0x1c: ratchets");
        s.steps[0].ratchet = 1; s.steps[0].accum = 1; n = renderNotes ({ s }, { { 0, 40, 57, 100 } }, 0, 40, 120); CHECK (n[0].note == 57 && n[4].note == 59 && n[8].note == 60 && n[32].note == 57, "t0x1c: the accumulator climbs and comes back");
        s.steps[0].accum = 0; CHECK (renderNotes ({ s }, {}, 0, 4, 120).empty(), "t0x1c: no key, no note");
        s.free = true; CHECK (renderNotes ({ s }, {}, 0, 4, 120).size() == 4, "t0x1c: free runs without");
        s.k[1] = 3; CHECK (std::abs (renderNotes ({ s }, {}, 0, 4, 120)[1].start - 0.75) < 1e-6, "t0x1c: three steps");
        for (int d = 0; d < numDirs; ++d) { s.choice = d; s.k[5] = 100; s.steps = randomSteps (77); Engine e; e.set = s; auto v = live (e, {}, 0, 64, 0.0213); std::vector<Ev> end; e.stop (64, end, true); v.insert (v.end(), end.begin(), end.end()); CHECK (balanced (v) && v.size() > 100, "t0x1c: every note ends"); }
        s = of (TOXIC); s.steps = randomSteps (5); s.k[4] = 60; s.k[5] = 50;
        CHECK (str (renderNotes ({ s }, { { 0, 64, 50, 90 } }, 0, 64, 120)) == str (renderNotes ({ s }, { { 0, 64, 50, 90 } }, 0, 64, 120)), "t0x1c: the same again");
        int on = 0; for (uint32_t q = 1; q < 40; ++q) for (auto& x : randomSteps (q)) { on += x.on; CHECK (x.row >= 0 && x.row < 8, "random: on the grid"); } CHECK (on > 39 * 7 && on < 39 * 13, "random: neither empty nor full");
        auto r = firstSteps(), q = r; shift (q, 1, 16); shift (q, -1, 16); CHECK (q == r, "shift and back"); mutate (q, 3); CHECK (! (q == r), "mutate changes something");
    }
    {   /* one after another */
        auto a = of (ARP), e = of (ECHO); auto n = renderNotes ({ a, e }, chord, 0, 8, 120); CHECK (n.size() > 40, "arp into echo");
    }
    std::printf (fails == 0 ? "note fx: ok\n" : "note fx: %d failed\n", fails);
    return fails == 0 ? 0 : 1;
}
