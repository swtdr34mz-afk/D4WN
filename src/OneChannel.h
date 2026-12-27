/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* A keyboard that sends on another MIDI channel than 1 plays like one that sends on 1.
 *
 * A clip you draw is on channel 1. A keyboard set to channel 3 was passed on as it came, live and into a recording: a synth
 * with parts (one per channel) answered the drawn clip and stayed silent under the keys. So a keyboard with one channel goes
 * to channel 1. What needs its channels keeps them: MPE keyboards (every note on a channel of its own), a split keyboard,
 * pads on channel 10, and what goes to a hardware synth AS IT IS PLAYED.
 * One of these per MIDI port, only its MIDI thread calls map(). No JUCE here (tests/onechannel_test.cpp). */
#pragma once
#include <array>
#include <atomic>
#include <cstdint>
#include <cstring>

namespace midiuse
{
/* keyboards that are MPE by trade: their very first note is right too */
inline bool mpeByName (const char* lowerName)
{
    static const char* words[] = { "osmose", "seaboard", "linnstrument", "lumi", "erae", "exquis", "k-board", "roli", "continuum", "continumini", "push 3", "sensel" };
    for (auto* w : words) if (std::strstr (lowerName, w) != nullptr) return true;
    return false;
}

class OneChannel
{
public:
    std::atomic<bool> raw { false };      /* as it is played (a DAW port, a hardware synth on AS IT IS PLAYED) */
    std::atomic<bool> many { false };     /* its notes come on several channels: MPE or a split */

    /* the channel (1..16) this message goes on with, 0: it has none */
    int map (const uint8_t* d, int n, double ms)
    {
        if (n < 2 || d[0] < 0x80 || d[0] >= 0xf0) return 0;
        const int st = d[0] & 0xf0, ch = (d[0] & 15) + 1, d1 = d[1] & 127, d2 = n > 2 ? d[2] & 127 : 0;
        auto& sent = went[(size_t) ch][(size_t) d1];
        if (st == 0x90 && d2 > 0)
        {
            if (ch != 10 && ! many.load()) learn (ch, ms);
            if (ch != 10) lastNote = ms;
            if (sent == 0 && ch != 10) ++down;
            return sent = (uint8_t) to (ch);
        }
        if (st == 0x80 || st == 0x90)     /* a key ends where it began, whatever has been found out since */
        {
            const int was = sent != 0 ? sent : to (ch);
            if (sent != 0 && ch != 10) --down;
            sent = 0;
            return was;
        }
        if (st == 0xe0 || st == 0xd0 || (st == 0xb0 && d1 == 74)) shaped[(size_t) ch] = ms;
        if (st == 0xb0)
        {
            if (d1 == 101) rpnHigh = d2;
            else if (d1 == 100) rpnLow = d2;
            else if (d1 == 6 && rpnHigh == 0 && rpnLow == 6 && (ch == 1 || ch == 16)) { if (d2 > 0) many = true; }     /* it says itself that it is MPE */
            else if (chan == 0 && ch != 10 && ch != 16 && (d1 == 1 || d1 == 11 || d1 == 64)) chan = ch;                 /* a pedal before the first note */
        }
        return to (ch);
    }

private:
    int to (int ch) const { return raw.load() || many.load() || ch == 10 || ch != chan ? ch : 1; }

    void learn (int ch, double ms)
    {
        /* an MPE keyboard says how a note is bent and pressed just before it begins */
        const bool mpe = ch > 1 && ms - shaped[(size_t) ch] < 5.0;
        if (ch == chan && ! mpe) return;
        if (mpe || (chan != 0 && (down > 0 || ms - lastNote < 1500.0))) many = true;
        else chan = ch;                   /* the first note, or the keyboard was set to another channel meanwhile */
    }

    int chan = 0, down = 0, rpnHigh = 127, rpnLow = 127;
    double lastNote = -1.0e9;
    std::array<double, 17> shaped { -1.0e9, -1.0e9, -1.0e9, -1.0e9, -1.0e9, -1.0e9, -1.0e9, -1.0e9, -1.0e9, -1.0e9, -1.0e9, -1.0e9, -1.0e9, -1.0e9, -1.0e9, -1.0e9, -1.0e9 };
    std::array<std::array<uint8_t, 128>, 17> went {};   /* where each key that is down went */
};
} // namespace midiuse
