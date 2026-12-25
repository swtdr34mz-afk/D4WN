/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* M1CR0 as a NOTE FX: the last thing in front of the instrument. Every note is bent to the exact pitch of a scale
 * (scales, .scl and .kbm: micro/Tuning.h, from the M1CR0 plugin). Two ways to say it to the instrument:
 *   MPE   every note on its own channel (2..16) with its own bend, +-48 semitones: chords
 *   MONO  all on channel 1, the last note wins, bent by the instrument's own bend range
 * What an MPE keyboard does to one note (bend, pressure, slide) stays with that note. Plain C++, no JUCE. */
#pragma once
#include "micro/Tuning.h"
#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace microtune
{
struct Msg { double at = 0; uint8_t a = 0, b = 0, c = 0; int size = 3; };

/* what the SWTD instruments without a card (Card.h) can do; everything else is taken for an MPE synth until you say MONO */
enum class Fits { MPE, MONO, NOBEND, SWITCH };   /* SWITCH: has MPE, but you switch it on in the synth */
inline Fits fits (std::string n)
{
    for (auto& c : n) c = (char) std::toupper ((unsigned char) c);
    auto any = [&n] (std::initializer_list<const char*> l) { for (auto* x : l) if (n.find (x) != std::string::npos) return true; return false; };
    if (any ({ "DR34MLESS", "PUSTEKUCHEN", "BLECHLE" })) return Fits::SWITCH;
    if (any ({ "NACHTEULE", "GRAIN PIANO", "HOLZWEG", "U-BOOT", "DAMPF", "GELSCHLAG", "KLAPPERSCHLANGE", "SAITENSPRUNG", "ZUPFKUCHEN", "HEISSE LUFT", "SZPIEG" })) return Fits::NOBEND;
    if (any ({ "KONSEQUENT", "SCHULTZ", "AR5CH", "BA-55", "MATRATZE", "PAPAGEI", "HEULSUSE", "SAUNA", "FR4NKY", "SOLARIUM", "FIKH-ST", "DROHNE", "GARGOYLE", "HEILANDZACK", "STENWIND" })) return Fits::MONO;
    return Fits::MPE;
}

class Engine
{
public:
    Engine() { table = m1cr0::buildTable (m1cr0::equalDivision (12), 0, 440.0); neutral(); stack.reserve (128); }

    void setTable (const m1cr0::TuningTable& t, double at, std::vector<Msg>& out) { table = t; rebendAll (at, out); }
    /* A4 other than 440: every note by the same amount */
    void setDetune (double semitones, double at, std::vector<Msg>& out) { if (std::abs (semitones - detune) > 1.0e-6) { detune = semitones; rebendAll (at, out); } }
    void setMode (bool wantMono, int range, double at, std::vector<Msg>& out)
    {
        range = std::clamp (range, 1, 48);
        if (wantMono == mono && range == monoRange) return;
        stop (at, out, true);
        mono = wantMono; monoRange = range;
        hello();
    }
    /* tell the instrument (again) which way we talk: at the start, and after another one took its place */
    void hello()
    {
        neutral();
        queue.clear();
        if (mono) { queue.push_back ({ 0, 6, 0 }); queue.push_back ({ 0, 0, monoRange }); }
        else queue.push_back ({ 0, 6, 15 });
        queue.push_back ({ 127, 127, -1 });
    }
    /* once per block, before its notes. One message group per block: a VST3 host keeps only the last value of each controller */
    void begin (double at, std::vector<Msg>& out)
    {
        if (queue.empty()) return;
        const auto q = queue.front(); queue.erase (queue.begin());
        put (out, at, 0xB0, 101, q[0]); put (out, at, 0xB0, 100, q[1]);
        if (q[2] >= 0) put (out, at, 0xB0, 6, q[2]);
    }

    /* one short MIDI message in, what the instrument gets out. live: from a keyboard, not from a clip */
    void take (double at, uint8_t a, uint8_t b, uint8_t c, bool live, std::vector<Msg>& out)
    {
        const int type = a & 0xF0, ch = a & 0x0F, key = b & 0x7F;
        const float unit = (float) (((c & 0x7F) << 7 | (b & 0x7F)) - 8192) / 8192.0f;
        switch (type)
        {
            case 0x90: if (c > 0) { mono ? monoOn (at, ch, key, c, live, out) : polyOn (at, ch, key, c, live, out); return; } [[fallthrough]];
            case 0x80: mono ? monoOff (at, ch, key, out) : polyOff (at, ch, key, out); return;
            case 0xE0: wheel[(size_t) ch] = unit; rebendAll (at, out); return;
            case 0xD0:
                pressure[(size_t) ch] = key;
                if (mono || ch == 0) { put2 (out, at, 0xD0, key); return; }
                for (int v = 1; v < 16; ++v) if (voices[(size_t) v].on && voices[(size_t) v].inCh == ch) press (v, key, at, out);
                return;
            case 0xA0:
                if (mono) { if (! stack.empty() && stack.back().key == key) put2 (out, at, 0xD0, c); return; }
                for (int v = 1; v < 16; ++v) if (voices[(size_t) v].on && voices[(size_t) v].inCh == ch && voices[(size_t) v].key == key) press (v, c, at, out);
                return;
            case 0xB0:
                if (key == 6 || key == 38 || (key >= 96 && key <= 101)) return;   /* the keyboard's own set-up: ours counts */
                if (key == 74 && ch > 0)
                {
                    slide[(size_t) ch] = c;
                    if (! mono) for (int v = 1; v < 16; ++v) if (voices[(size_t) v].on && voices[(size_t) v].inCh == ch) glide (v, c, at, out);
                    return;
                }
                if (key == 120 || key == 123) stop (at, out, true);
                put (out, at, 0xB0, key, c);
                return;
            case 0xC0: put2 (out, at, 0xC0, key); return;
            default: return;
        }
    }

    /* a jump or a stop: the song's notes end, a hand on the keyboard stays */
    void stop (double at, std::vector<Msg>& out, bool everything = false)
    {
        for (int v = 1; v < 16; ++v) if (auto& x = voices[(size_t) v]; x.on && (everything || ! x.live)) { put (out, at, 0x80 | v, x.out, 0); x.on = false; x.age = ++clock; }
        const bool had = ! stack.empty();
        const int top = had ? stack.back().key : -1;
        stack.erase (std::remove_if (stack.begin(), stack.end(), [everything] (const Held& h) { return everything || ! h.live; }), stack.end());
        if (had && (stack.empty() || stack.back().key != top)) { if (! stack.empty()) { const auto h = stack.back(); sound (at, h, out); } else { put (out, at, 0x80, monoOut, 0); monoOut = -1; } }
        if (everything) { wheel.fill (0); pressure.fill (0); slide.fill (64); }
    }
    int playing() const { return mono ? (stack.empty() ? 0 : 1) : (int) std::count_if (voices.begin(), voices.end(), [] (const Voice& v) { return v.on; }); }
    /* for the panel: which keys are down */
    bool isDown (int key) const
    {
        for (auto& v : voices) if (v.on && v.key == key) return true;
        for (auto& h : stack) if (h.key == key) return true;
        return false;
    }

private:
    struct Voice { bool on = false, live = false; int inCh = 0, key = 0, out = 0; uint32_t age = 0; };
    struct Held { int inCh, key, vel; bool live; };
    m1cr0::TuningTable table;
    double detune = 0;
    bool mono = false; int monoRange = 2;
    std::array<Voice, 16> voices {};   /* one per channel; 0 is the master channel */
    std::vector<Held> stack; int monoOut = -1;
    std::array<float, 16> wheel {};
    std::array<int, 16> pressure {}, slide {}, sentBend {}, sentPress {}, sentSlide {};
    std::vector<std::array<int, 3>> queue { { 0, 6, 15 }, { 127, 127, -1 } };
    uint32_t clock = 0;

    static void put (std::vector<Msg>& o, double at, int a, int b, int c) { o.push_back ({ at, (uint8_t) a, (uint8_t) (b & 0x7F), (uint8_t) (c & 0x7F), 3 }); }
    static void put2 (std::vector<Msg>& o, double at, int a, int b) { o.push_back ({ at, (uint8_t) a, (uint8_t) (b & 0x7F), 0, 2 }); }
    void neutral() { sentBend.fill (-1); sentPress.fill (0); sentSlide.fill (64); slide.fill (64); }

    double semis (int inCh, int key) const
    {
        /* the wheel on channel 1 moves everything (two semitones; MONO: what the synth would do with it), an MPE note's own 48 */
        return table.semitones (key) + detune + (double) wheel[0] * (mono ? monoRange : 2.0) + (inCh > 0 ? (double) wheel[(size_t) inCh] * 48.0 : 0.0);
    }
    void bend (int ch, double by, double at, std::vector<Msg>& out)
    {
        const int v = std::clamp ((int) std::lround (8192.0 + by / (mono ? monoRange : 48.0) * 8192.0), 0, 16383);
        if (sentBend[(size_t) ch] == v) return;
        sentBend[(size_t) ch] = v;
        put (out, at, 0xE0 | ch, v & 0x7F, v >> 7);
    }
    void press (int ch, int v, double at, std::vector<Msg>& out) { if (sentPress[(size_t) ch] != v) { sentPress[(size_t) ch] = v; put2 (out, at, 0xD0 | ch, v); } }
    void glide (int ch, int v, double at, std::vector<Msg>& out) { if (sentSlide[(size_t) ch] != v) { sentSlide[(size_t) ch] = v; put (out, at, 0xB0 | ch, 74, v); } }
    void rebendAll (double at, std::vector<Msg>& out)
    {
        if (mono) { if (! stack.empty() && monoOut >= 0) bend (0, semis (stack.back().inCh, stack.back().key) - monoOut, at, out); return; }
        for (int v = 1; v < 16; ++v) if (auto& x = voices[(size_t) v]; x.on) bend (v, semis (x.inCh, x.key) - x.out, at, out);
    }
    int nearest (int key) const { return std::clamp ((int) std::lround (table.semitones (key) + detune), 0, 127); }

    void polyOn (double at, int ch, int key, int vel, bool live, std::vector<Msg>& out)
    {
        if (! table.mapped[(size_t) key]) return;
        polyOff (at, ch, key, out);
        /* the channel that has been quiet the longest: its tail had the most time. None free: the oldest note goes */
        int v = -1;
        for (int i = 1; i < 16; ++i) if (! voices[(size_t) i].on && (v < 0 || voices[(size_t) i].age < voices[(size_t) v].age)) v = i;
        if (v < 0)
        {
            for (int i = 1; i < 16; ++i) if (v < 0 || voices[(size_t) i].age < voices[(size_t) v].age) v = i;
            put (out, at, 0x80 | v, voices[(size_t) v].out, 0);
        }
        const int n = nearest (key);
        bend (v, semis (ch, key) - n, at, out);
        press (v, ch > 0 ? pressure[(size_t) ch] : 0, at, out);
        glide (v, ch > 0 ? slide[(size_t) ch] : 64, at, out);
        put (out, at, 0x90 | v, n, vel);
        voices[(size_t) v] = { true, live, ch, key, n, ++clock };
    }
    void polyOff (double at, int ch, int key, std::vector<Msg>& out)
    {
        for (int i = 1; i < 16; ++i)
            if (auto& x = voices[(size_t) i]; x.on && x.inCh == ch && x.key == key) { put (out, at, 0x80 | i, x.out, 64); x.on = false; x.age = ++clock; }
    }
    /* legato: the new note first, then the old one goes */
    void sound (double at, const Held& h, std::vector<Msg>& out)
    {
        const int n = nearest (h.key), old = monoOut;
        if (old == n) put (out, at, 0x80, old, 0);
        bend (0, semis (h.inCh, h.key) - n, at, out);
        put (out, at, 0x90, n, h.vel);
        if (old >= 0 && old != n) put (out, at, 0x80, old, 0);
        monoOut = n;
    }
    void monoOn (double at, int ch, int key, int vel, bool live, std::vector<Msg>& out)
    {
        if (! table.mapped[(size_t) key]) return;
        stack.erase (std::remove_if (stack.begin(), stack.end(), [&] (const Held& h) { return h.key == key && h.inCh == ch; }), stack.end());
        if (stack.size() > 100) stack.erase (stack.begin());
        stack.push_back ({ ch, key, vel, live });
        sound (at, stack.back(), out);
    }
    void monoOff (double at, int ch, int key, std::vector<Msg>& out)
    {
        if (stack.empty()) return;
        const bool top = stack.back().key == key && stack.back().inCh == ch;
        stack.erase (std::remove_if (stack.begin(), stack.end(), [&] (const Held& h) { return h.key == key && h.inCh == ch; }), stack.end());
        if (! top) return;
        if (! stack.empty()) { const auto h = stack.back(); sound (at, h, out); return; }
        put (out, at, 0x80, monoOut, 0); monoOut = -1;
    }
};
}
