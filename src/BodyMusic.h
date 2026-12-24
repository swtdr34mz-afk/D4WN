/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* The notes of the NOTE FX 3Y3 and T1LT. Plain C++, no JUCE (tests/body_test.cpp). 3Y3's chords and melody are a port of its
 * web/js/music.js: seven chords and seven notes that always fit. Voices: who holds which note, so nothing hangs or is cut. */
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace bodymusic
{
struct Mood { const char* name; int scale[7], tune[5], degree[6]; };
inline const Mood& mood (int i)
{
    static const Mood m[4] = { { "DARK", { 0, 2, 3, 5, 7, 8, 10 }, { 0, 3, 5, 7, 10 }, { 0, 2, 3, 4, 5, 6 } }, { "BRIGHT", { 0, 2, 4, 5, 7, 9, 11 }, { 0, 2, 4, 7, 9 }, { 0, 1, 2, 3, 4, 5 } },
                               { "DREAMY", { 0, 2, 4, 6, 7, 9, 11 }, { 0, 2, 4, 7, 9 }, { 0, 1, 2, 4, 5, 6 } }, { "DESERT", { 0, 1, 4, 5, 7, 8, 10 }, { 0, 1, 4, 5, 7 }, { 0, 1, 3, 5, 6, 2 } } };
    return m[std::clamp (i, 0, 3)];
}
inline const char* pitchName (int n) { static const char* p[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }; return p[((n % 12) + 12) % 12]; }
inline int degreeAt (const Mood& m, int d) { return m.scale[d % 7] + 12 * (d / 7); }

inline std::vector<int> chord (int key, int md, int i, int octaves = 0)
{
    const auto& m = mood (md);
    std::vector<int> n;
    if (i == 6) n = { 0, m.scale[3] == 6 ? 2 : 5, 7, 12 };
    else { const int d = m.degree[std::clamp (i, 0, 5)]; n = { degreeAt (m, d), degreeAt (m, d + 2), degreeAt (m, d + 4), degreeAt (m, d + 6) }; }
    std::vector<int> out;
    for (int x : n) { x += 60 + key; while (x > 67) x -= 12; while (x < 55) x += 12; if (std::find (out.begin(), out.end(), x) == out.end()) out.push_back (x); }
    std::sort (out.begin(), out.end());
    for (auto& x : out) x += 12 * octaves;
    return out;
}
inline std::string chordName (int key, int md, int i)
{
    const auto& m = mood (md);
    if (i == 6) return std::string (pitchName (key)) + (m.scale[3] == 6 ? "sus2" : "sus4");
    const int d = m.degree[std::clamp (i, 0, 5)], third = degreeAt (m, d + 2) - degreeAt (m, d), fifth = degreeAt (m, d + 4) - degreeAt (m, d);
    return std::string (pitchName (key + m.scale[d])) + (fifth == 6 ? (third == 4 ? "b5" : "dim") : fifth == 8 ? "+" : third == 3 ? "m" : "");
}
inline int tune (int key, int md, int i, int octaves = 0) { const auto& m = mood (md); return 60 + key - (key > 7 ? 12 : 0) + m.tune[i % 5] + 12 * (i / 5) + 12 * octaves; }
inline int snap (int note, int key, int md)
{
    const auto& m = mood (md); int best = note, far = 99;
    for (int n = note - 3; n <= note + 3; ++n) for (int s : m.scale) if (((n - key) % 12 + 12) % 12 == s && std::abs (n - note) < far) { far = std::abs (n - note); best = n; }
    return best;
}

struct Msg { double at; bool on; int note, vel; };      /* at: seconds into the block */

/* several hands on one keyboard: a note sounds while anybody holds it */
class Voices
{
public:
    void on (double at, int n, int vel, std::vector<Msg>& out) { if (n < 0 || n > 127) return; if (count[(size_t) n]++ > 0) out.push_back ({ at, false, n, 0 }); out.push_back ({ at, true, n, vel }); }
    void off (double at, int n, std::vector<Msg>& out) { if (n < 0 || n > 127 || count[(size_t) n] == 0) return; if (--count[(size_t) n] == 0) out.push_back ({ at, false, n, 0 }); }
    void stop (double at, std::vector<Msg>& out) { for (int n = 0; n < 128; ++n) if (count[(size_t) n] > 0) { count[(size_t) n] = 0; out.push_back ({ at, false, n, 0 }); } }
    int held() const { int k = 0; for (auto c : count) k += c > 0 ? 1 : 0; return k; }
private:
    std::array<int, 128> count {};
};

/* what the eyes picked and the pads hold becomes notes. While the song plays a pick waits for the grid: a look takes its time,
   and the music must not suffer from it - a chord comes on the next 8th, a note on the next 16th */
class Picker
{
public:
    struct In { int chord = -1; uint32_t picks = 0; std::array<int, 8> pick {}; int hum = 0; uint32_t pads = 0; };      /* pick[k % 8]: the k-th pick */
    struct Set { bool look = true; int key = 9, md = 0, octaves = 0; std::array<int, 8> pad { { 57, 60, 62, 64, 67, 69, 72, 74 } }; bool chords = false; };
    void render (const In& in, const Set& s, double beat, double secs, double beatsPerSec, bool playing, std::vector<Msg>& out)
    {
        for (auto it = ringing.begin(); it != ringing.end();) { if (it->left <= secs) { v.off (std::max (0.0, it->left), it->note, out); it = ringing.erase (it); } else { it->left -= secs; ++it; } }
        if (! s.look) { pads (in.pads, s, out); return; }
        if (in.chord != wanted) { wanted = in.chord; waits = true; }
        if (waits)
            if (const double at = wanted < 0 ? 0.0 : next (beat, secs, beatsPerSec, playing, 0.5); at >= 0)
            {
                waits = false;
                const auto was = now;
                now = wanted >= 0 ? chord (s.key, s.md, wanted, s.octaves) : std::vector<int>();
                for (int n : now) v.on (at, n, 84, out);
                for (int n : was) v.off (at, n, out);
            }
        if (! begun) { begun = true; seen = in.picks; }
        if (in.picks - seen > 8) seen = in.picks - 1;
        if (seen != in.picks)
            if (const double at = next (beat, secs, beatsPerSec, playing, 0.25); at >= 0)
            {
                const int n = tune (s.key, s.md, std::clamp (in.pick[seen % 8], 0, 6), s.octaves);
                ++seen; v.on (at, n, 100, out); ringing.push_back ({ n, at + std::max (0.12, 0.7 / std::max (0.1, beatsPerSec)) });
            }
        const int h = in.hum > 0 ? snap (in.hum, s.key, s.md) : 0;
        if (h != hum) { if (h > 0) v.on (0, h, 96, out); if (hum > 0) v.off (0, hum, out); hum = h; }
    }
    void stop (std::vector<Msg>& out) { v.stop (0, out); now.clear(); ringing.clear(); hum = 0; down = 0; for (auto& p : padNotes) p.clear(); waits = false; }
    int held() const { return v.held(); }
    int chordNow() const { return now.empty() ? -1 : wanted; }
private:
    static double next (double beat, double secs, double perSec, bool playing, double grid)    /* seconds until the grid, < 0: not in this block */
    {
        if (! playing) return 0;
        const double g = std::ceil (beat / grid - 1.0e-6) * grid, at = std::max (0.0, (g - beat) / std::max (0.01, perSec));
        return at < secs ? at : -1;
    }
    void pads (uint32_t want, const Set& s, std::vector<Msg>& out)
    {
        for (int i = 0; i < 8; ++i)
        {
            const bool is = (want >> i & 1u) != 0, was = (down >> i & 1u) != 0;
            if (is && ! was) { padNotes[(size_t) i] = s.chords && i < 7 ? chord (s.key, s.md, i, s.octaves) : std::vector<int> { s.pad[(size_t) i] }; for (int n : padNotes[(size_t) i]) v.on (0, n, 100, out); }
            if (! is && was) { for (int n : padNotes[(size_t) i]) v.off (0, n, out); padNotes[(size_t) i].clear(); }
        }
        down = want & 255u;
    }
    struct Ring { int note; double left; };
    Voices v; std::vector<int> now; std::vector<Ring> ringing; std::array<std::vector<int>, 8> padNotes;
    int wanted = -1, hum = 0; uint32_t seen = 0, down = 0; bool begun = false, waits = false;
};
}
