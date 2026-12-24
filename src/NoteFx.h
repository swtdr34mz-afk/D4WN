/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* NOTE FX: what sits in front of an instrument and changes the notes before it plays them - ARP, SCALE, NOTE ECHO,
 * HUMANIZE, M1CR0 (its own engine: MicroTune.h) and the small T0X1C (its steps, ratchets, accumulators and its "random"). Plain C++, no JUCE.
 * Time is counted in beats of the song. Everything random is a hash of the place in the song (as in T0X1C), so a loop,
 * an export and TO CLIP play exactly what you heard. */
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <memory>
#include <vector>

namespace notefx
{
enum Kind { ARP, SCALE, ECHO, HUMAN, TOXIC, TUNING, HAND, numKinds };     /* (saved in songs: new ones at the end) */
inline bool isBody (int k) { return k >= HAND; }     /* played with the body (BodyFx.h): no knobs of its own, never in an export */
constexpr int numKnobs = 6, numSteps = 16, numRows = 8;

inline const char* kindName (int k) { static const char* n[] = { "ARP", "SCALE", "NOTE ECHO", "HUMANIZE", "T0X1C", "M1CR0", "H4ND" }; return n[std::clamp (k, 0, (int) numKinds - 1)]; }

constexpr int numRates = 9;
inline double rateBeats (int r) { static const double b[numRates] = { 2.0, 1.0, 2.0 / 3.0, 0.75, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125 }; return b[std::clamp (r, 0, numRates - 1)]; }
inline const char* rateName (int r) { static const char* n[numRates] = { "1/2", "1/4", "1/4T", "1/8.", "1/8", "1/8T", "1/16", "1/16T", "1/32" }; return n[std::clamp (r, 0, numRates - 1)]; }

enum Order { UP, DOWN, UPDOWN, DOWNUP, PLAYED, CONVERGE, RANDOM, CHORD, numOrders };
inline const char* orderName (int o) { static const char* n[numOrders] = { "UP", "DOWN", "UP DOWN", "DOWN UP", "AS PLAYED", "IN AND OUT", "RANDOM", "CHORD" }; return n[std::clamp (o, 0, numOrders - 1)]; }
enum Dir { FWD, BWD, PING, RND, numDirs };
inline const char* dirName (int d) { static const char* n[numDirs] = { "FORWARD", "BACKWARD", "PING PONG", "RANDOM" }; return n[std::clamp (d, 0, numDirs - 1)]; }

constexpr int numScales = 12;
inline const char* scaleName (int s)
{
    static const char* n[numScales] = { "MAJOR", "MINOR", "DORIAN", "PHRYGIAN", "LYDIAN", "MIXOLYDIAN", "HARM MINOR", "MAJ PENTA", "MIN PENTA", "BLUES", "HIRAJOSHI", "PHRYG DOM" };
    return n[std::clamp (s, 0, numScales - 1)];
}
inline int scaleMask (int s)
{
    static const int iv[numScales][8] = { { 0, 2, 4, 5, 7, 9, 11, -1 }, { 0, 2, 3, 5, 7, 8, 10, -1 }, { 0, 2, 3, 5, 7, 9, 10, -1 }, { 0, 1, 3, 5, 7, 8, 10, -1 }, { 0, 2, 4, 6, 7, 9, 11, -1 }, { 0, 2, 4, 5, 7, 9, 10, -1 },
                                          { 0, 2, 3, 5, 7, 8, 11, -1 }, { 0, 2, 4, 7, 9, -1 }, { 0, 3, 5, 7, 10, -1 }, { 0, 3, 5, 6, 7, 10, -1 }, { 0, 2, 3, 7, 8, -1 }, { 0, 1, 4, 5, 7, 8, 10, -1 } };
    int m = 0;
    for (int i = 0; i < 8 && iv[std::clamp (s, 0, numScales - 1)][i] >= 0; ++i) m |= 1 << iv[std::clamp (s, 0, numScales - 1)][i];
    return m;
}

/* the notes of a key, counted: index 0 is the root in the lowest octave */
struct Map
{
    int root = 0, size = 7, iv[12] {};
    Map (int r, int mask) : root (((r % 12) + 12) % 12) { size = 0; for (int i = 0; i < 12; ++i) if (mask & (1 << i)) iv[size++] = i; if (size == 0) iv[size++] = 0; }
    int note (int i) const { const int o = i >= 0 ? i / size : -((-i + size - 1) / size); return root + o * 12 + iv[i - o * size]; }
    int index (int n) const   /* the note of the key at or below n */
    {
        const int o = (int) std::floor ((n - root) / 12.0), pc = n - root - o * 12;
        int d = 0;
        for (int i = 0; i < size; ++i) if (iv[i] <= pc) d = i;
        return o * size + d;
    }
    bool has (int n) const { const int pc = (((n - root) % 12) + 12) % 12; for (int i = 0; i < size; ++i) if (iv[i] == pc) return true; return false; }
    int nearest (int n) const
    {
        const int lo = note (index (n)), hi = note (index (n) + 1);
        return n - lo <= hi - n ? lo : hi;
    }
};

/* T0X1C's hash (core/Engine.h) */
inline uint32_t hash32 (uint32_t a, uint32_t b, uint32_t c = 0, uint32_t d = 0)
{
    uint32_t h = a * 0x9E3779B1u ^ (b + 0x7F4A7C15u) * 0x85EBCA77u ^ (c + 0x165667B1u) * 0xC2B2AE3Du ^ (d + 0x27D4EB2Fu) * 0x9E3779B9u;
    h ^= h >> 15; h *= 0x2C1B3C6Du; h ^= h >> 12; h *= 0x297A2D39u; h ^= h >> 15;
    return h;
}
inline double unit (uint32_t a, uint32_t b, uint32_t c = 0, uint32_t d = 0) { return (hash32 (a, b, c, d) >> 8) * (1.0 / 16777216.0); }

struct Step
{
    bool on = false;
    int row = 0;            /* 0..7: up the key (or the held chord) from the key you hold */
    int vel = 100;          /* 1..127 */
    int gate = 50;          /* % of a step, 5..400 */
    int chance = 100;       /* % */
    int ratchet = 1;        /* 1..8 */
    int accum = 0;          /* -7..7 notes further every round */
    bool operator== (const Step& o) const { return on == o.on && row == o.row && vel == o.vel && gate == o.gate && chance == o.chance && ratchet == o.ratchet && accum == o.accum; }
};
using Steps = std::array<Step, numSteps>;

struct Settings
{
    int kind = ARP;
    std::array<float, numKnobs> k {};   /* the knobs, in their own units (knobInfo) */
    int choice = 0;                     /* ARP: Order, SCALE: 0 nearest / 1 silent, T0X1C: Dir */
    int key = -1, scale = 1;            /* key -1: the song's */
    int songKey = -1;                   /* 0..11 major, 12..23 minor, -1 not known */
    bool hold = false;                  /* the keys stay down after you let go */
    bool chord = false;                 /* T0X1C: the rows are the held chord's notes, not the key's */
    bool free = false;                  /* T0X1C: runs without a key held, while the song plays */
    uint32_t seed = 0x70C1C;
    Steps steps {};
};

struct Knob { const char* id; const char* name; float lo, hi, def, step; };
inline const Knob& knobInfo (int kind, int i)
{
    static const Knob n[numKinds][numKnobs] = {
        { { "rate", "RATE", 0, 8, 6, 1 }, { "gate", "GATE", 5, 200, 60, 1 }, { "octaves", "OCTAVES", 1, 4, 1, 1 }, { "swing", "SWING", 50, 75, 50, 1 }, { "chance", "CHANCE", 0, 100, 100, 1 }, { "accent", "ACCENT", 0, 100, 30, 1 } },
        { { "steps", "MOVE", -7, 7, 0, 1 }, { "octave", "OCTAVE", -3, 3, 0, 1 }, { "", "", 0, 1, 0, 1 }, { "", "", 0, 1, 0, 1 }, { "", "", 0, 1, 0, 1 }, { "", "", 0, 1, 0, 1 } },
        { { "time", "TIME", 0, 8, 3, 1 }, { "repeats", "REPEATS", 1, 8, 3, 1 }, { "fade", "FADE", 0, 100, 35, 1 }, { "pitch", "PITCH", -12, 12, 0, 1 }, { "chance", "CHANCE", 0, 100, 100, 1 }, { "", "", 0, 1, 0, 1 } },
        { { "timing", "TIMING", 0, 40, 10, 0 }, { "velocity", "VELOCITY", 0, 100, 25, 1 }, { "length", "LENGTH", 0, 100, 15, 1 }, { "chance", "CHANCE", 0, 100, 100, 1 }, { "", "", 0, 1, 0, 1 }, { "", "", 0, 1, 0, 1 } },
        { { "rate", "RATE", 0, 8, 6, 1 }, { "length", "STEPS", 1, 16, 16, 1 }, { "gate", "GATE", 10, 200, 100, 1 }, { "swing", "SWING", 50, 75, 50, 1 }, { "chance", "CHANCE", 0, 100, 100, 1 }, { "variation", "VARIATION", 0, 100, 0, 1 } },
        { { "a4", "A4", 415, 466, 440, 1 }, { "", "", 0, 1, 0, 1 }, { "", "", 0, 1, 0, 1 }, { "", "", 0, 1, 0, 1 }, { "", "", 0, 1, 0, 1 }, { "", "", 0, 1, 0, 1 } },
        { { "", "", 0, 1, 0, 1 }, { "", "", 0, 1, 0, 1 }, { "", "", 0, 1, 0, 1 }, { "", "", 0, 1, 0, 1 }, { "", "", 0, 1, 0, 1 }, { "", "", 0, 1, 0, 1 } } };
    return n[std::clamp (kind, 0, (int) numKinds - 1)][std::clamp (i, 0, numKnobs - 1)];
}
inline int knobCount (int kind) { int n = 0; while (n < numKnobs && knobInfo (kind, n).id[0] != 0) ++n; return n; }

struct Ev { double at = 0; bool on = false; int note = 60, vel = 100, ch = 1; bool live = false; uint32_t id = 0; };

class Engine
{
public:
    Engine() { pend.reserve (4096); held.reserve (64); list.reserve (512); }
    Settings set;
    double bpm = 120;
    /* for the panel: the step that plays now (-1 none), and how many keys are held */
    int stepNow = -1;
    int heldNow() const { return (int) held.size(); }

    /* the notes of [from, to): in has to be in time order. locked: the grid is the song's; otherwise it starts with the first key */
    void render (const std::vector<Ev>& in, double from, double to, bool locked, std::vector<Ev>& out)
    {
        const size_t first = out.size();
        if (runs())
        {
            const double r = rate(), sw = set.k[3];
            if (r != lastRate || sw != lastSwing || locked != lastLocked || ! started)
            {
                if (locked) origin = 0;
                lastRate = r; lastSwing = sw; lastLocked = locked; started = true;
                nextK = (long) std::ceil ((from - origin) / r - 0.35);
                if (timeOf (nextK) < from - 1.0e-6) ++nextK;
            }
            if (! set.hold) letGo();
            size_t i = 0;
            while (true)
            {
                const double te = i < in.size() ? in[i].at : to;
                grid (te - (i < in.size() ? eps : 0.0), locked);
                if (i >= in.size()) break;
                const bool was = ! held.empty();
                bool emptied = false;
                for (; i < in.size() && in[i].at < te + eps; ++i) { key (in[i]); emptied = emptied || held.empty(); }
                if (! held.empty() && (! was || emptied))
                {
                    /* the first key after none: the pattern begins here - a hair late still counts as on the grid */
                    if (! locked) { origin = te; nextK = 0; }
                    else
                    {
                        long k = (long) std::floor ((te - origin) / lastRate + 1.0e-6);
                        while (timeOf (k) > te + eps) --k;
                        while (timeOf (k + 1) <= te + eps) ++k;
                        if (k > lastFired && te - timeOf (k) <= 0.35 * lastRate) { phrase = k; fire (k, std::max (te, timeOf (k)), locked); lastFired = k; nextK = k + 1; }
                        else nextK = std::max (nextK, k + 1);
                    }
                    if (! (locked && lastFired == nextK - 1 && phrase == lastFired)) phrase = nextK;
                }
            }
        }
        else for (auto& e : in) pass (e);
        /* what is due */
        for (size_t i = 0; i < pend.size();)
            if (pend[i].at < to) { out.push_back (pend[i]); pend[i] = pend.back(); pend.pop_back(); }
            else ++i;
        finish (out, first, from);
    }

    /* a jump, a stop, switched off: everything it plays ends. The keys of the song go, a hand on the keyboard stays */
    void stop (double at, std::vector<Ev>& out, bool everything = false)
    {
        for (int c = 0; c < 16; ++c) for (int n = 0; n < 128; ++n)
            if (auto& s = sounding[(size_t) c][(size_t) n]; s != 0) { out.push_back ({ at, false, n, 0, c + 1, false, s }); s = 0; }
        pend.clear();
        for (size_t i = 0; i < held.size();) if (everything || ! held[i].live || held[i].released) held.erase (held.begin() + (long) i); else ++i;
        if (everything) down = 0; else { down = 0; for (auto& h : held) down += h.released ? 0 : 1; }
        for (auto& r : keys) for (auto& k : r) k.on = false;
        started = false; lastFired = -1000000000; stepNow = -1;
    }

    static constexpr double eps = 1.0e-4;

private:
    struct Held { int note, vel, ch; bool live, released; uint32_t order; };
    struct Key { bool on = false, dropped = false; int note = 0, base = 0; uint32_t id = 0; double onAt = 0, delay = 0; int repeats = 0; double time = 0; std::array<int8_t, 9> shift {}; };
    std::vector<Ev> pend;
    std::vector<Held> held;
    std::vector<std::array<int, 3>> list;                       /* what the arp walks over: note, velocity, channel */
    std::array<std::array<uint32_t, 128>, 16> sounding {};
    std::array<std::array<Key, 128>, 16> keys {};               /* the devices that follow each key: where it went */
    uint32_t ids = 1, order = 0;
    int down = 0;
    double origin = 0, lastRate = -1, lastSwing = -1;
    bool lastLocked = false, started = false;
    long nextK = 0, phrase = 0, lastFired = -1000000000;

    bool runs() const { return set.kind == ARP || set.kind == TOXIC; }
    double rate() const { return rateBeats ((int) std::lround (set.k[0])); }
    double timeOf (long k) const { return origin + (double) k * lastRate + ((k & 1) != 0 ? (lastSwing - 50.0) * 0.02 * lastRate : 0.0); }
    static int clip7 (int v) { return std::clamp (v, 1, 127); }

    void put (double at, double len, int note, int vel, int ch)
    {
        if (note < 0 || note > 127 || pend.size() > 4000) return;
        const uint32_t id = ++ids;
        pend.push_back ({ at, true, note, clip7 (vel), ch, false, id });
        pend.push_back ({ at + std::max (0.01, len), false, note, 0, ch, false, id });
    }

    void letGo() { for (size_t i = 0; i < held.size();) if (held[i].released) held.erase (held.begin() + (long) i); else ++i; }
    void key (const Ev& e)
    {
        if (e.on)
        {
            if (down <= 0) letGo();   /* HOLD: a new chord takes the old one's place */
            for (auto& h : held) if (h.note == e.note && h.ch == e.ch) { if (h.released) { h.released = false; ++down; } h.vel = e.vel; h.live = e.live; return; }
            if (held.size() < 60) { held.push_back ({ e.note, e.vel, e.ch, e.live, false, ++order }); ++down; }
        }
        else
            for (size_t i = 0; i < held.size(); ++i)
                if (held[i].note == e.note && held[i].ch == e.ch && ! held[i].released)
                {
                    --down;
                    if (set.hold) held[i].released = true; else held.erase (held.begin() + (long) i);
                    return;
                }
    }

    void grid (double until, bool locked)
    {
        for (int guard = 0; guard < 4096 && timeOf (nextK) < until; ++guard, ++nextK)
            if (! held.empty() || (set.kind == TOXIC && set.free && locked)) { fire (nextK, timeOf (nextK), locked); lastFired = nextK; }
            else stepNow = -1;
    }

    void fire (long k, double at, bool) { if (set.kind == ARP) arp (k, at); else toxic (k, at); }

    void arp (long k, double at)
    {
        const uint32_t ku = (uint32_t) (int32_t) k;
        stepNow = (int) (((k % 16) + 16) % 16);
        if (unit (set.seed, ku, 1) * 100.0 >= set.k[4]) return;
        std::sort (held.begin(), held.end(), [] (const Held& a, const Held& b) { return a.note < b.note; });
        list.clear();
        const int ord = set.choice, oct = std::clamp ((int) std::lround (set.k[2]), 1, 4);
        if (ord == PLAYED) std::sort (held.begin(), held.end(), [] (const Held& a, const Held& b) { return a.order < b.order; });
        for (int o = 0; o < oct; ++o) for (auto& h : held) list.push_back ({ h.note + 12 * o, h.vel, h.ch });
        const int n = (int) list.size();
        if (n == 0) return;
        const double len = lastRate * set.k[1] * 0.01;
        const double b = at - std::floor (at + eps);
        const double acc = std::abs (b) < 0.02 || lastRate >= 1.0 ? 1.0 : 1.0 - set.k[5] * 0.006;
        auto play = [&] (int i) { put (at, len, list[(size_t) i][0], (int) std::lround (list[(size_t) i][1] * acc), list[(size_t) i][2]); };
        if (ord == CHORD) { const int o = (int) ((((k - phrase) % oct) + oct) % oct), per = n / oct; for (int i = 0; i < per; ++i) play (o * per + i); return; }
        const long j = std::max (0L, k - phrase);
        const int turn = std::max (1, 2 * n - 2);
        int i = 0;
        switch (ord)
        {
            case DOWN: i = n - 1 - (int) (j % n); break;
            case UPDOWN: { const int q = (int) (j % turn); i = q < n ? q : turn - q; break; }
            case DOWNUP: { const int q = (int) (j % turn); i = n - 1 - (q < n ? q : turn - q); break; }
            case CONVERGE: { const int q = (int) (j % n); i = (q & 1) == 0 ? q / 2 : n - 1 - q / 2; break; }
            case RANDOM: i = (int) (unit (set.seed, ku, 2) * n) % n; break;
            default: i = (int) (j % n); break;
        }
        play (i);
    }

    /* the key in use: yours, the song's, or a minor one on the note you hold */
    Map keyMap (int tonic) const
    {
        if (set.key >= 0) return Map (set.key, scaleMask (set.scale));
        if (set.songKey >= 0) return Map (set.songKey % 12, scaleMask (set.songKey >= 12 ? 1 : 0));
        return Map (tonic, scaleMask (1));
    }

    void toxic (long k, double at)
    {
        const int len = std::clamp ((int) std::lround (set.k[1]), 1, numSteps);
        const long cycle = (long) std::floor ((double) k / len);
        const int raw = (int) (k - cycle * len);
        const uint32_t cu = (uint32_t) (int32_t) cycle, ku = (uint32_t) (int32_t) k;
        int pos = raw;
        if (set.choice == BWD) pos = len - 1 - raw;
        else if (set.choice == PING && (cycle & 1) != 0) pos = len - 1 - raw;
        else if (set.choice == RND) pos = (int) (unit (set.seed, ku, 3) * len) % len;
        stepNow = pos;
        Step s = set.steps[(size_t) pos];
        /* VARIATION: some steps of this round are not the ones you wrote */
        if (set.k[5] > 0 && unit (set.seed, cu, (uint32_t) pos, 4) * 100.0 < set.k[5] * (s.on ? 1.0 : 0.3))
        {
            const double what = unit (set.seed, cu, (uint32_t) pos, 5);
            if (! s.on) { s = {}; s.on = true; s.vel = 78; s.row = (int) (unit (set.seed, cu, (uint32_t) pos, 6) * numRows) % numRows; }
            else if (what < 0.6) s.row = (int) (unit (set.seed, cu, (uint32_t) pos, 6) * numRows) % numRows;
            else if (what < 0.8) s.ratchet = s.ratchet > 1 ? 1 : 2 + (int) (what * 10) % 3;
            else s.on = false;
        }
        if (! s.on || unit (set.seed, ku, 7) * 100.0 >= s.chance * set.k[4] * 0.01) return;
        int deg = s.row;
        if (s.accum != 0) { const int m = (int) (((long) std::abs (s.accum) * (((cycle % 840) + 840) % 840)) % numRows); deg += s.accum > 0 ? m : -m; }
        std::sort (held.begin(), held.end(), [] (const Held& a, const Held& b) { return a.note < b.note; });
        const int root = held.empty() ? 48 + (set.key >= 0 ? set.key : set.songKey >= 0 ? set.songKey % 12 : 0) : held[0].note;
        const int ch = held.empty() ? 1 : held[0].ch, hv = held.empty() ? 100 : held[0].vel;
        int note = root;
        if (set.chord && ! held.empty())
        {
            const int n = (int) held.size(), o = (int) std::floor ((double) deg / n);
            note = held[(size_t) (deg - o * n)].note + 12 * o;
        }
        else if (deg != 0) { const auto m = keyMap (root); note = m.note (m.index (root) + deg); }
        const int r = std::clamp (s.ratchet, 1, 8);
        const double hit = lastRate / r, gate = hit * s.gate * 0.01 * set.k[2] * 0.01;
        for (int i = 0; i < r; ++i) put (at + hit * i, r > 1 ? std::min (gate, hit * 0.95) : gate, note, (int) std::lround (s.vel * (0.35 + 0.65 * hv / 100.0)), ch);
    }

    /* SCALE, NOTE ECHO, HUMANIZE: every key goes through, changed */
    void pass (const Ev& e)
    {
        auto& k = keys[(size_t) std::clamp (e.ch - 1, 0, 15)][(size_t) std::clamp (e.note, 0, 127)];
        const uint32_t place = (uint32_t) (int32_t) std::lround (e.at * 96.0);
        if (e.on)
        {
            if (k.on) release (k, e.at, e.ch);
            k = {}; k.on = true; k.onAt = e.at; k.note = e.note; k.base = e.note;
            int vel = e.vel;
            if (set.kind == SCALE)
            {
                const bool known = set.key >= 0 || set.songKey >= 0;
                const auto m = keyMap (e.note);
                if (known && set.choice == 1 && ! m.has (e.note)) k.dropped = true;
                const int in = known ? m.nearest (e.note) : e.note, move = (int) std::lround (set.k[0]);
                k.note = (known && move != 0 ? m.note (m.index (in) + move) : in + (known ? 0 : move)) + 12 * (int) std::lround (set.k[1]);
            }
            if (set.kind == HUMAN)
            {
                if (unit (set.seed, place, (uint32_t) e.note, 1) * 100.0 >= set.k[3]) k.dropped = true;
                k.delay = unit (set.seed, place, (uint32_t) e.note, 2) * set.k[0] * 0.001 * bpm / 60.0;
                vel = (int) std::lround (vel * (1.0 + (unit (set.seed, place, (uint32_t) e.note, 3) * 2.0 - 1.0) * set.k[1] * 0.006));
            }
            if (k.note < 0 || k.note > 127) k.dropped = true;
            if (k.dropped) return;
            k.id = ids + 1; ids += 10;
            pend.push_back ({ e.at + k.delay, true, k.note, clip7 (vel), e.ch, false, k.id });
            if (set.kind == ECHO)
            {
                k.repeats = std::clamp ((int) std::lround (set.k[1]), 1, 8); k.time = rateBeats ((int) std::lround (set.k[0]));
                const int p = (int) std::lround (set.k[3]);
                double v = vel;
                for (int r = 1; r <= k.repeats; ++r)
                {
                    v *= 1.0 - set.k[2] * 0.01;
                    int n = k.note + p * r;
                    if (p != 0 && (set.key >= 0 || set.songKey >= 0)) n = keyMap (n).nearest (n);   /* they stay in the key */
                    const bool miss = v < 3.0 || n < 0 || n > 127 || pend.size() > 3900 || unit (set.seed, place, (uint32_t) e.note, (uint32_t) (10 + r)) * 100.0 >= set.k[4];
                    k.shift[(size_t) r] = miss ? (int8_t) -128 : (int8_t) std::clamp (n - k.note, -127, 127);
                    if (! miss) pend.push_back ({ e.at + k.time * r, true, n, clip7 ((int) std::lround (v)), e.ch, false, k.id + (uint32_t) r });
                }
            }
        }
        else if (k.on) release (k, e.at, e.ch);
    }
    void release (Key& k, double at, int ch)
    {
        k.on = false;
        if (k.dropped) return;
        double len = std::max (0.01, at - k.onAt);
        if (set.kind == HUMAN) len *= 1.0 - unit (set.seed, (uint32_t) (int32_t) std::lround (k.onAt * 96.0), (uint32_t) k.base, 4) * set.k[2] * 0.008;
        const double off = std::max (at, k.onAt + k.delay + len);
        pend.push_back ({ set.kind == HUMAN ? std::max (k.onAt + k.delay + 0.01, off) : at, false, k.note, 0, ch, false, k.id });
        for (int r = 1; r <= k.repeats; ++r)
            if (k.shift[(size_t) r] != -128) pend.push_back ({ at + k.time * r, false, k.note + k.shift[(size_t) r], 0, ch, false, k.id + (uint32_t) r });
    }

    /* in order, ends before beginnings; a note that is on already ends first, and only its own end ends it */
    void finish (std::vector<Ev>& out, size_t first, double from)
    {
        std::sort (out.begin() + (long) first, out.end(), [] (const Ev& a, const Ev& b) { return std::abs (a.at - b.at) > 1.0e-9 ? a.at < b.at : a.on != b.on ? ! a.on : a.id < b.id; });
        done.clear();
        for (size_t i = first; i < out.size(); ++i)
        {
            auto e = out[i];
            e.at = std::max (e.at, from);
            auto& s = sounding[(size_t) std::clamp (e.ch - 1, 0, 15)][(size_t) e.note];
            if (e.on) { if (s != 0) done.push_back ({ e.at, false, e.note, 0, e.ch, false, s }); s = e.id; done.push_back (e); }
            else if (s == e.id) { s = 0; done.push_back (e); }
        }
        out.resize (first);
        out.insert (out.end(), done.begin(), done.end());
    }
    std::vector<Ev> done;
};

struct Note { double start = 0, len = 0; int note = 60, vel = 100; };

/* TO CLIP: notes of the song through the devices, one after another. begin..end in beats of the song */
inline std::vector<Note> renderNotes (const std::vector<Settings>& chain, const std::vector<Note>& notes, double begin, double end, double bpm)
{
    std::vector<Ev> evs;
    for (auto& n : notes)
    {
        if (n.start >= end - 1.0e-6 || n.start + n.len <= begin) continue;
        evs.push_back ({ std::max (begin, n.start), true, n.note, n.vel, 1, false, 0 });
        evs.push_back ({ std::min (end, n.start + n.len), false, n.note, 0, 1, false, 0 });
    }
    auto sorted = [] (std::vector<Ev>& v) { std::stable_sort (v.begin(), v.end(), [] (const Ev& a, const Ev& b) { return std::abs (a.at - b.at) > 1.0e-9 ? a.at < b.at : a.on != b.on ? ! a.on : false; }); };
    sorted (evs);
    for (auto& st : chain)
    {
        auto e = std::make_unique<Engine>();
        e->set = st; e->bpm = bpm;
        std::vector<Ev> next, part;
        size_t i = 0;
        for (double t = begin; t < end - 1.0e-9; t += 0.25)
        {
            const double to = std::min (end, t + 0.25);
            part.clear();
            for (; i < evs.size() && evs[i].at < to; ++i) part.push_back (evs[i]);
            e->render (part, t, to, true, next);
        }
        e->stop (end, next, true);
        evs = next;
    }
    std::vector<Note> done;
    std::array<int, 128> open; open.fill (-1);
    for (auto& e : evs)
    {
        auto& o = open[(size_t) std::clamp (e.note, 0, 127)];
        if (o >= 0) { done[(size_t) o].len = e.at - done[(size_t) o].start; o = -1; }
        if (e.on && e.at < end - 1.0e-6) { o = (int) done.size(); done.push_back ({ e.at, end - e.at, e.note, e.vel }); }
    }
    done.erase (std::remove_if (done.begin(), done.end(), [] (const Note& n) { return n.len < 1.0e-3; }), done.end());
    return done;
}

/* ----------------------------------------------------------------------------- T0X1C's generators --- */
inline Steps randomSteps (uint32_t seed)
{
    Steps s;
    int row = 0;
    for (int i = 0; i < numSteps; ++i)
    {
        auto u = [&] (uint32_t n) { return unit (seed, (uint32_t) i, n); };
        auto& x = s[(size_t) i];
        x.on = i == 0 || u (1) < (i % 4 == 0 ? 0.85 : i % 2 == 0 ? 0.65 : 0.45);
        row += (int) std::floor (u (2) * 5.0) - 2;                  /* a line, not dice */
        if (row < 0) row = -row;
        if (row > 7) row = 14 - row;
        if (i % 8 == 0 && u (3) < 0.7) row = 0;
        x.row = row;
        x.vel = i % 4 == 0 ? 112 : 74 + (int) (u (4) * 30);
        x.gate = u (5) < 0.2 ? 100 : 35 + (int) (u (6) * 40);
        x.ratchet = u (7) > 0.9 ? 2 + (int) (u (8) * 2.99) : 1;
        x.chance = u (9) > 0.8 ? 60 : 100;
        x.accum = u (10) > 0.94 ? 2 : 0;
    }
    return s;
}
inline void mutate (Steps& s, uint32_t seed)
{
    for (int i = 0; i < numSteps; ++i)
    {
        if (unit (seed, (uint32_t) i, 20) > 0.25) continue;
        auto& x = s[(size_t) i];
        const double w = unit (seed, (uint32_t) i, 21);
        if (! x.on) { x.on = w < 0.5; x.row = (int) (unit (seed, (uint32_t) i, 22) * numRows) % numRows; }
        else if (w < 0.6) x.row = std::clamp (x.row + (unit (seed, (uint32_t) i, 23) < 0.5 ? -1 : 1) * (1 + (int) (w * 4)), 0, numRows - 1);
        else if (w < 0.8) x.ratchet = x.ratchet > 1 ? 1 : 2;
        else if (i != 0) x.on = false;
    }
}
inline void shift (Steps& s, int by, int len) { len = std::clamp (len, 1, numSteps); const auto o = s; for (int i = 0; i < len; ++i) s[(size_t) (((i + by) % len + len) % len)] = o[(size_t) i]; }
/* what a fresh one plays */
inline Steps firstSteps()
{
    Steps s;
    static const int r[16] = { 0, -1, 2, 4, 0, -1, 7, 4, 0, 2, -1, 4, 0, -1, 6, 4 };
    for (int i = 0; i < 16; ++i) { s[(size_t) i].on = r[i] >= 0; s[(size_t) i].row = std::max (0, r[i]); s[(size_t) i].vel = i % 4 == 0 ? 112 : 88; }
    s[14].ratchet = 2;
    return s;
}
}
