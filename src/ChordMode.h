/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* CHORD MODE: play a song's chords with one finger and a melody that is never wrong.
 *  - a SET: eight chords that belong together (by mood), on the white keys under the split (C D E F G A B C = 1..8)
 *  - FOLLOW: every key above the split moves to a note that fits the chord playing now (its scale, or only its tones)
 *  - sets are small text files (Documents/D4WN/Chord Sets) to share; a few hidden ones open with a code
 * Pure C++ (no engine), so it can be tested on its own. */
#pragma once
#include <array>
#include <atomic>
#include <string>
#include <vector>
#include <cstdint>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace chordmode
{
struct Chord { int root = 0, quality = 0; };   /* quality as in Session: "", m, 7, maj7, m7, sus2, sus4, dim, aug */

inline const std::vector<int>& intervals (int q)
{
    static const std::vector<std::vector<int>> iv { { 0, 4, 7 }, { 0, 3, 7 }, { 0, 4, 7, 10 }, { 0, 4, 7, 11 }, { 0, 3, 7, 10 },
                                                    { 0, 2, 7 }, { 0, 5, 7 }, { 0, 3, 6 }, { 0, 4, 8 } };
    return iv[(size_t) std::clamp (q, 0, 8)];
}

inline std::string chordName (const Chord& c)
{
    static const char* roots[] = { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" };
    static const char* qs[] = { "", "m", "7", "maj7", "m7", "sus2", "sus4", "dim", "aug" };
    return std::string (roots[((c.root % 12) + 12) % 12]) + qs[std::clamp (c.quality, 0, 8)];
}

struct Set
{
    std::string name, mood;
    int key = 0;              /* the key's root */
    bool minor = false;       /* natural minor, else major */
    std::array<Chord, 8> chords {};
    bool hidden = false;      /* opens with a code */
    std::string code;
};

inline const std::vector<Set>& builtInSets()
{
    static const std::vector<Set> sets {
        { "EMOTIONAL", "pop / ballad", 0, false, {{ {0,0}, {7,0}, {9,1}, {5,0}, {2,1}, {4,1}, {5,3}, {7,6} }} },
        { "DARK", "minor / tension", 9, true, {{ {9,1}, {5,0}, {0,0}, {7,0}, {2,1}, {4,0}, {10,0}, {4,1} }} },
        { "SYNTHWAVE", "80s night drive", 9, true, {{ {9,1}, {5,0}, {7,0}, {4,1}, {0,0}, {2,1}, {5,3}, {4,0} }} },
        { "HOUSE", "deep / soulful", 5, true, {{ {5,4}, {10,4}, {1,3}, {3,0}, {0,4}, {8,3}, {3,2}, {0,2} }} },
        { "TRAP", "dark minor", 0, true, {{ {0,1}, {8,0}, {3,0}, {10,0}, {5,1}, {7,0}, {7,1}, {1,0} }} },
        { "LO-FI", "jazzy / warm", 5, false, {{ {5,3}, {4,4}, {9,4}, {2,4}, {7,4}, {0,2}, {10,3}, {9,2} }} },
        { "CINEMATIC", "epic minor", 2, true, {{ {2,1}, {10,0}, {5,0}, {0,0}, {7,1}, {9,0}, {3,0}, {9,1} }} },
        { "TRANCE", "uplifting", 9, true, {{ {9,1}, {5,0}, {0,0}, {7,0}, {4,1}, {2,1}, {7,5}, {4,6} }} },
        { "SOUL", "gospel colours", 3, false, {{ {3,3}, {0,4}, {5,4}, {10,2}, {8,3}, {7,4}, {0,2}, {1,2} }} },
        { "TECHNO", "hypnotic", 9, true, {{ {9,1}, {7,5}, {5,5}, {9,6}, {2,1}, {0,5}, {4,1}, {10,5} }} },
        /* the hidden ones: a code in CHORD MODE opens them */
        { "UPSIDE DOWN", "the 80s show", 4, true, {{ {4,1}, {0,3}, {7,0}, {11,0}, {9,1}, {2,0}, {0,0}, {11,2} }}, true, "ELEVEN" },
        { "GAME OVER", "arcade minor", 9, true, {{ {9,1}, {7,0}, {5,0}, {4,0}, {2,1}, {0,0}, {11,7}, {4,2} }}, true, "IDDQD" },
        { "SUNRISE", "D4WN's own", 2, false, {{ {2,3}, {11,4}, {7,3}, {9,6}, {4,4}, {6,4}, {7,5}, {9,0} }}, true, "D4WN" },
    };
    return sets;
}

/* the scale a melody follows over a chord: the set's key if the chord sits in it, else a mode built on the chord */
inline std::array<bool, 12> scaleFor (const Chord& c, int key, bool minor)
{
    static const int majorSteps[] = { 0, 2, 4, 5, 7, 9, 11 }, minorSteps[] = { 0, 2, 3, 5, 7, 8, 10 };
    std::array<bool, 12> sc {};
    for (int s : (minor ? minorSteps : majorSteps)) sc[(size_t) ((key + s) % 12)] = true;
    bool inKey = true;
    for (int i : intervals (c.quality)) inKey = inKey && sc[(size_t) ((c.root + i) % 12)];
    if (inKey) return sc;
    /* outside the key: a mode of the chord itself */
    static const int ionian[] = { 0, 2, 4, 5, 7, 9, 11 }, aeolian[] = { 0, 2, 3, 5, 7, 8, 10 }, mixo[] = { 0, 2, 4, 5, 7, 9, 10 },
                     dorian[] = { 0, 2, 3, 5, 7, 9, 10 }, locrian[] = { 0, 1, 3, 5, 6, 8, 10 }, wholeTone[] = { 0, 2, 4, 6, 8, 10, 10 };
    const int* m = ionian;
    switch (c.quality)
    {
        case 1: m = aeolian; break;
        case 2: m = mixo; break;
        case 4: m = dorian; break;
        case 7: m = locrian; break;
        case 8: m = wholeTone; break;
        default: break;
    }
    sc = {};
    for (int i = 0; i < 7; ++i) sc[(size_t) ((c.root + m[i]) % 12)] = true;
    return sc;
}

enum Follow { off, scale, chordTones };

/* the note a melody key turns into (nearest allowed note, up on a tie) */
inline int follow (int note, const Chord& c, int key, bool minor, int mode)
{
    if (mode == off) return note;
    std::array<bool, 12> ok {};
    if (mode == chordTones) for (int i : intervals (c.quality)) ok[(size_t) ((c.root + i) % 12)] = true;
    else ok = scaleFor (c, key, minor);
    for (int d = 0; d < 7; ++d)
        for (int sgn : { 1, -1 })
        {
            const int p = note + sgn * d;
            if (p >= 0 && p < 128 && ok[(size_t) (p % 12)]) return p;
        }
    return note;
}

/* the chord's notes: close voicing around 'centre', optional root an octave below */
inline std::vector<int> voice (const Chord& c, int centre, bool wide, bool bass)
{
    std::vector<int> out;
    int base = centre - 6;
    while (((base % 12) + 12) % 12 != c.root) ++base;
    for (size_t i = 0; i < intervals (c.quality).size(); ++i)
    {
        int p = base + intervals (c.quality)[i];
        if (wide && i == 1) p += 12;   /* open the third up an octave: a spread, pad-like voicing */
        out.push_back (p);
    }
    if (bass) out.push_back (base - 12);
    return out;
}

inline int whiteCount (int note)   /* how many white keys lie below 'note' */
{
    static const int w[12] = { 0, 1, 1, 2, 2, 3, 4, 4, 5, 5, 6, 6 };
    return (note / 12) * 7 + w[note % 12];
}
inline bool isWhite (int note) { const int p = note % 12; return ! (p == 1 || p == 3 || p == 6 || p == 8 || p == 10); }

/* a white key under the split -> chord slot 0..7: from the C an octave under the split up to B are 1..7, the B under
   that C is the 8th; further down it repeats. Black keys: no chord. */
inline int slotOf (int note, int split)
{
    if (! isWhite (note)) return -1;
    return ((whiteCount (note) - whiteCount (split - 12)) % 8 + 8) % 8;
}

/* a set in one line, to keep it in a song (a scene's chords): name|key|minor|r,q r,q ... */
inline std::string setToLine (const Set& s)
{
    std::string t = s.name + "|" + std::to_string (s.key) + "|" + (s.minor ? "1" : "0") + "|";
    for (auto& c : s.chords) t += std::to_string (c.root) + "," + std::to_string (c.quality) + " ";
    return t;
}
inline bool lineToSet (const std::string& line, Set& s)
{
    size_t a = line.find ('|'), b = line.find ('|', a + 1), c = line.find ('|', b + 1);
    if (a == std::string::npos || b == std::string::npos || c == std::string::npos) return false;
    s.name = line.substr (0, a);
    s.key = std::atoi (line.substr (a + 1, b - a - 1).c_str());
    s.minor = line[b + 1] == '1';
    size_t p = c + 1;
    for (int i = 0; i < 8 && p < line.size(); ++i)
    {
        int r = 0, q = 0;
        if (std::sscanf (line.c_str() + p, "%d,%d", &r, &q) != 2) return false;
        s.chords[(size_t) i] = { r, q };
        p = line.find (' ', p);
        if (p == std::string::npos) break;
        ++p;
    }
    return true;
}

/* a recorded take, turned into what was heard: chord keys become their chords, melody keys follow the chord that
   was playing (in time order), so the clip plays the same without CHORD MODE */
struct Note { double start, len; int note, vel; };
inline std::vector<Note> renderTake (std::vector<Note> in, const Set& set, int split, int mode, int centre, bool wide, bool bass, int startSlot)
{
    std::sort (in.begin(), in.end(), [] (auto& a, auto& b) { return a.start < b.start; });
    std::vector<Note> out;
    int cur = startSlot;
    for (auto& n : in)
    {
        if (n.note < split)
        {
            const int slot = slotOf (n.note, split);
            if (slot < 0) continue;
            cur = slot;
            for (int p : voice (set.chords[(size_t) slot], centre, wide, bass)) out.push_back ({ n.start, n.len, p, n.vel });
        }
        else out.push_back ({ n.start, n.len, follow (n.note, set.chords[(size_t) cur], set.key, set.minor, mode), n.vel });
    }
    return out;
}

/* the settings both the UI and the audio side read */
struct Shared
{
    std::atomic<bool> on { false };
    std::atomic<int> split { 60 }, followMode { scale }, centre { 60 };
    std::atomic<bool> wide { false }, bass { true };
    /* the set: two copies, the message thread writes the one not playing, then flips (the audio side reads chords only) */
    std::array<Set, 2> sets { builtInSets()[0], builtInSets()[0] };
    std::atomic<int> live { 0 };
    const Set& set() const { return sets[(size_t) live.load()]; }
    void setSet (const Set& s) { const int other = 1 - live.load(); sets[(size_t) other] = s; live = other; }
    std::atomic<int> current { 0 };           /* the chord slot playing now (for the melody and the pads) */
    std::atomic<int> lastPressed { -1 };      /* for recording into the chord track: set by the audio side, read by the UI */
    std::atomic<uint32_t> pressCount { 0 };
    /* the live keyboards' source ids: only their notes are changed, a clip's notes play as written */
    std::array<std::atomic<uint32_t>, 16> liveIds {};
    bool isLive (uint32_t id) const { for (auto& l : liveIds) if (l.load() != 0 && l.load() == id) return true; return false; }
    /* controller DAW ports (Launchkey and co.): routed to the selected track for their buttons, but they play no notes */
    std::array<std::atomic<uint32_t>, 4> dawIds {};
    bool isDaw (uint32_t id) const { for (auto& l : dawIds) if (l.load() != 0 && l.load() == id) return true; return false; }
    /* PERFORM pads from a controller (Launchkey pads etc.): which note/CC holds which pad; learned in LIVE.
       code: 0 none, 0x100 | note, 0x200 | cc. The audio side sets the pad's flag in 'performHeld'. */
    std::array<std::atomic<int>, 12> padMap {};
    std::array<std::atomic<bool>, 12> padHeld {};               /* read by the PERFORM plugin on the master */
    std::atomic<int> lastLive { 0 };                           /* the last live note/CC (same code), for learning */
    std::atomic<uint32_t> liveCount { 0 };
    std::atomic<uint32_t> lastKnob { 0 };   /* ms: a controller's knob (a CC) went to an instrument just now */
    std::atomic<bool> needed { false };                         /* the input plugin is on the track (chord mode or mapped pads) */
    /* pads clicked in the UI: played like keys (slot + 1, negative = release) */
    std::atomic<int> padEvent { 0 };
    static Shared& get() { static Shared s; return s; }
};
}
