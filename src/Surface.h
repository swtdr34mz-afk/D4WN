/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* Controllers that work the moment they are plugged in, like Ableton's control surfaces:
 *  - PADS play the selected drum machine's voices in order (pad 1 = first voice ...), or notes on a synth track.
 *  - 8 KNOBS control the selected track's most important knobs (cutoff, resonance, envelope ...), with pick-up so
 *    nothing jumps.
 * Known controllers get their layout from a table (the Launchkey MK4 is even switched into its DAW mode). Any other
 * controller learns by itself: pads are the notes on MIDI channel 10, and the first 8 knobs turned become knobs 1-8
 * (kept per controller name). The audio side (in ChordModePlugin) only reads these atomics. */
#pragma once
#include <bitset>
#include <array>
#include <atomic>
#include <cstdint>
#include <cstring>

namespace surface
{
struct Profile
{
    const char* match;        /* part of the MIDI device name, lower case */
    const char* name;         /* shown to the user */
    int knobCh;               /* 0 = any channel */
    int knobCC[8];
    int knobCC2[8];           /* a second set the same knobs may send (Launchkey: standalone 21-28, DAW mode 85-92), 0 = none */
    int padCh;                /* 0 = any channel */
    int padNotes[16];         /* -1 = none */
    int handshake;            /* 0 none, 1 = Launchkey MK4 DAW mode */
};

/* only layouts that are documented; everything else learns by itself */
inline const Profile* profiles (int& n)
{
    static const Profile p[] = {
        /* "launchkey*mk4": every Launchkey MK4, Mini included ("Launchkey Mini MK4 37 MIDI") */
        { "launchkey*mk4", "Launchkey MK4", 0, { 21, 22, 23, 24, 25, 26, 27, 28 }, { 85, 86, 87, 88, 89, 90, 91, 92 }, 10,
          { 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51 }, 1 },
        { "lkmk4",         "Launchkey MK4", 0, { 21, 22, 23, 24, 25, 26, 27, 28 }, { 85, 86, 87, 88, 89, 90, 91, 92 }, 10,
          { 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51 }, 1 },
        { "mpk mini",      "MPK mini",       0, { 70, 71, 72, 73, 74, 75, 76, 77 }, {}, 10,
          { 36, 37, 38, 39, 40, 41, 42, 43, -1, -1, -1, -1, -1, -1, -1, -1 }, 0 },
        { "nanokontrol2",  "nanoKONTROL2",   0, { 16, 17, 18, 19, 20, 21, 22, 23 }, {}, 0,
          { -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 }, 0 },
    };
    n = (int) (sizeof (p) / sizeof (p[0]));
    return p;
}

/* "a*b": a, then later b, in a lower-case name */
inline bool nameMatches (const char* lowerName, const char* pattern)
{
    const char* star = std::strchr (pattern, '*');
    if (star == nullptr) return std::strstr (lowerName, pattern) != nullptr;
    char first[64] = {};
    std::strncpy (first, pattern, (size_t) std::min<long> (63, (long) (star - pattern)));
    const char* at = std::strstr (lowerName, first);
    return at != nullptr && std::strstr (at + std::strlen (first), star + 1) != nullptr;
}

/* network and software ports are never a controller in your hands */
inline bool isVirtualPort (const char* lowerName)
{
    static const char* words[] = { "network", "loopmidi", "rtpmidi", "virtual", "iac", "microsoft gs", "all midi", "through", "thru" };
    for (auto* w : words) if (std::strstr (lowerName, w) != nullptr) return true;
    return false;
}

/* names that are controllers (not a keyboard to leave alone) - unknown ones of these learn by themselves */
inline bool looksLikeController (const char* lowerName)
{
    static const char* words[] = { "launch", "mpk", "keystep", "minilab", "keylab", "beatstep", "nano", "apc", "mpd", "lpd",
                                   "maschine", "fire", "flkey", "oxygen", "impact", "komplete kontrol", "x-touch", "midimix",
                                   "atom", "arturia", "novation", "akai", "controller", "push" };
    for (auto* w : words) if (std::strstr (lowerName, w) != nullptr) return true;
    return false;
}

/* CCs a knob never is: bank, mod wheel, breath, volume, pan, expression, pedals, the LSB half, mode messages */
inline bool knobCandidate (int cc)
{
    if (cc == 0 || cc == 1 || cc == 2 || cc == 7 || cc == 10 || cc == 11) return false;
    if (cc >= 32 && cc <= 63) return false;
    if (cc >= 64 && cc <= 69) return false;
    if (cc >= 98 && cc <= 101) return false;   /* (N)RPN */
    return cc < 120;
}

constexpr int newChord = 0xf0;   /* in the ring of played notes: CHORD MODE begins another chord */
struct Shared
{
    static Shared& get() { static Shared s; return s; }
    std::atomic<bool> active { false };
    std::array<std::atomic<uint32_t>, 2> source {};     /* only this device (and its DAW port): an MPE keyboard next to it stays untouched */
    std::atomic<int> lastPad { -1 };
    /* transport from the controller: 1 play, 2 stop, 3 record, 4 loop (the UI does it) */
    std::atomic<int> transport { 0 };
    std::atomic<bool> transportCCs { false };   /* Launchkey: CC 115-118 are PLAY, STOP, REC, LOOP */
    /* taught transport buttons (any controller): (channel << 8 | cc), -1 = none; learnTransport 1-4 = waiting for that button */
    std::array<std::atomic<int>, 4> transportMap { -1, -1, -1, -1 };
    std::atomic<int> learnTransport { 0 }, learnedTransport { 0 };
    bool mmc (uint32_t src, const uint8_t* d, int n)   /* MIDI Machine Control: F0 7F id 06 cmd F7 */
    {
        if (! active.load() || ! from (src) || n < 6 || d[0] != 0xf0 || d[1] != 0x7f || d[3] != 0x06) return false;
        const int c = d[4];
        transport = c == 2 ? 1 : c == 1 ? 2 : c == 6 ? 3 : 0;
        return true;
    }
    /* the MIDI monitor: the last message from any live device */
    std::atomic<uint32_t> monSrc { 0 };
    std::atomic<int> monMsg { 0 }, monCount { 0 };
    void monitor (uint32_t src, int status, int d1, int d2) { monSrc = src; monMsg = (status << 16) | (d1 << 8) | d2; monCount.fetch_add (1); }
    /* every live note on/off, in order (the monitor above keeps only the last one, a chord's notes come together):
       slot = (sequence << 32) | (status << 16 | note << 8 | velocity), read by STEP input in the key editor */
    std::array<std::atomic<int64_t>, 256> notes {};
    std::atomic<int> noteHead { 0 };
    void note (int status, int d1, int d2)
    {
        const int i = noteHead.fetch_add (1);
        notes[(size_t) (i & 255)].store (((int64_t) (i + 1) << 32) | (int64_t) ((status << 16) | (d1 << 8) | d2));
    }
    /* a second (third ...) controller of a known kind, e.g. a Launchkey 61 next to a Launchkey Mini: its ports count too */
    std::array<std::atomic<uint32_t>, 6> moreMain {}, moreDaw {};
    static bool inList (const std::array<std::atomic<uint32_t>, 6>& l, uint32_t s) { for (auto& x : l) if (x.load() == s) return true; return false; }
    bool dawPort (uint32_t s) const { return s != 0 && (s == source[1].load() || inList (moreDaw, s)); }
    bool from (uint32_t s) const { return s != 0 && (s == source[0].load() || s == source[1].load() || inList (moreMain, s) || inList (moreDaw, s)); }
    /* LIVE: the Launchkey's pads are the clip grid (its DAW layout: notes 96-103 the upper row, 112-119 the lower one), the
       two buttons beside them start the rows' scenes, the arrows move the window. Codes: 0-15 pads, 16 / 17 scenes,
       18 up, 19 down, 20 left, 21 right; a ring the LIVE view reads */
    std::atomic<bool> clipPads { false };
    std::array<std::atomic<int>, 64> clipEvents {};
    std::atomic<int> clipHead { 0 };
    std::atomic<int> handshakes { 0 };                  /* counts up when a Launchkey was (re)connected: its pads start dark, in their own layout */
    void clipEvent (int code) { const int i = clipHead.load(); clipEvents[(size_t) i % clipEvents.size()] = code; clipHead = i + 1; }
    /* audio thread: a note from the DAW port (true = it was a clip pad) */
    bool clipPad (uint32_t src, int note, bool on)
    {
        if (! clipPads.load() || ! active.load() || ! dawPort (src)) return false;
        const int i = note >= 96 && note < 104 ? note - 96 : note >= 112 && note < 120 ? note - 112 + 8 : -1;
        if (i < 0) return false;
        if (on) clipEvent (i);
        return true;
    }
    static int clipButton (int cc) { return cc == 104 ? 16 : cc == 105 ? 17 : cc == 106 ? 18 : cc == 107 ? 19 : cc == 103 ? 20 : cc == 102 ? 21 : -1; }
    std::atomic<int> knobCh { 0 }, padCh { 10 };
    std::array<std::atomic<int>, 8> knobCC {};          /* -1 = not learned yet */
    std::array<std::atomic<int>, 8> knobCC2 {};         /* the same knobs' other CCs, -1 = none */
    std::array<std::atomic<int>, 16> padNote {};        /* what the pad sends (-1: any note on padCh, index = note - 36) */
    std::array<std::atomic<int>, 16> padTarget {};      /* what it plays now (set from the selection) */
    std::array<std::atomic<int>, 8> knobValue {};
    std::array<std::atomic<int>, 9> faderValue { -1, -1, -1, -1, -1, -1, -1, -1, -1 };   /* Launchkey faders, -1 = nothing new */       /* 0..127, -1 = nothing new */
    std::atomic<bool> passKnobs { true };              /* the knobs go on to the plugin as MIDI CC (its own MIDI learn works) */
    std::array<std::atomic<bool>, 8> taught {};         /* this knob was taught with LEARN: D4WN drives it, not the plugin */
    std::atomic<bool> grabKnobs { false };             /* LEARN is running: D4WN needs the knob */
    std::atomic<bool> autoWrite { false };             /* AUTO is lit (shown in the help line) */
    std::atomic<int> learnCC { -1 };                    /* an unknown CC that came in: the UI learns it */
    std::atomic<bool> learning { true };

    Shared()
    {
        for (auto& k : knobCC) k = -1;
        for (auto& k : knobCC2) k = -1;
        for (auto& p : padNote) p = -1;
        for (int i = 0; i < 16; ++i) padTarget[(size_t) i] = 36 + i;
        for (auto& v : knobValue) v = -1;
    }

    /* audio thread: a knob? (true = swallowed) */
    bool knob (uint32_t src, int ch, int cc, int value)
    {
        if (! active.load() || ! from (src)) return false;
        if (const int lt = learnTransport.load(); lt > 0 && value > 0)
        {
            transportMap[(size_t) (lt - 1)] = (ch << 8) | cc;
            learnTransport = 0;
            learnedTransport = lt;
            return true;
        }
        for (size_t i = 0; i < transportMap.size(); ++i)
            if (transportMap[i].load() == ((ch << 8) | cc)) { if (value > 0) transport = (int) i + 1; return true; }
        if (clipPads.load() && dawPort (src))
            if (const int b = clipButton (cc); b >= 0) { if (value > 0) clipEvent (b); return true; }
        if (transportCCs.load() && cc >= 115 && cc <= 118) { if (value > 0) transport = cc - 114; return true; }
        /* Launchkey 49 / 61 faders in Volume mode: CC 5-13 on channel 16 of its DAW port */
        if (transportCCs.load() && dawPort (src) && ch == 16 && cc >= 5 && cc <= 13) { faderValue[(size_t) (cc - 5)] = value; return true; }
        /* Launchkey workflow buttons on its DAW port: 74 CAPTURE MIDI, 75 QUANTISE, 76 METRONOME, 77 UNDO */
        if (transportCCs.load() && dawPort (src) && cc >= 74 && cc <= 77) { if (value > 0) transport = cc - 74 + 5; return true; }
        const int kc = knobCh.load();
        if (kc != 0 && ch != kc) return false;
        for (size_t i = 0; i < knobCC.size(); ++i)
            if (knobCC[i].load() == cc || knobCC2[i].load() == cc)
            {
                if (passKnobs.load() && ! taught[i].load() && ! grabKnobs.load()) return false;   /* on to the plugin (AUTO writes only the knobs you taught) */
                knobValue[i] = value;
                return true;
            }
        if (learning.load() && knobCandidate (cc) && (ch == 1 || ch == 16)) { learnCC = cc; knobValue[7] = -1; return true; }
        return false;
    }

    /* audio thread: one of the controller's 8 knobs (passed on to the plugin, not taught to D4WN)? */
    bool isKnob (int cc) const
    {
        for (size_t i = 0; i < knobCC.size(); ++i)
            if (knobCC[i].load() == cc || knobCC2[i].load() == cc) return true;
        return false;
    }

    /* audio thread: a pad? returns the note to play instead, or -1 (not a pad) */
    int pad (uint32_t src, int ch, int note) const
    {
        if (! active.load() || ! from (src)) return -1;
        const int pc = padCh.load();
        if (pc != 0 && ch != pc) return -1;
        bool anyFixed = false;
        for (size_t i = 0; i < padNote.size(); ++i)
        {
            const int pn = padNote[i].load();
            if (pn >= 0) anyFixed = true;
            if (pn == note) { const_cast<Shared*> (this)->lastPad = (int) i; return padTarget[i].load(); }
        }
        if (! anyFixed && pc != 0 && note >= 36 && note < 52) { const_cast<Shared*> (this)->lastPad = note - 36; return padTarget[(size_t) (note - 36)].load(); }
        return -1;
    }
};

/* which notes are held right now, read from the ring above by whoever shows them (message thread). A set, no counting: two
   tracks that hear the same key send it twice */
struct Played
{
    std::bitset<128> down;
    int seen = Shared::get().noteHead.load();
    void forget() { down.reset(); seen = Shared::get().noteHead.load(); }
    void read()
    {
        auto& sf = Shared::get();
        const int head = sf.noteHead.load();
        if (head - seen > (int) sf.notes.size()) { forget(); return; }      /* fell behind a whole ring */
        while (seen < head)
        {
            const int64_t v = sf.notes[(size_t) (seen & 255)].load();
            if ((int) (v >> 32) != seen + 1) return;                        /* not written yet: next time */
            ++seen;
            const int status = (int) (v >> 16) & 0xf0, vel = (int) v & 0x7f; const auto note = (size_t) ((v >> 8) & 0x7f);
            if (status == 0x90 || status == 0x80) down.set (note, status == 0x90 && vel > 0);
        }
    }
};
} // namespace surface
