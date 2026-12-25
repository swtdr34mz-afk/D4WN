/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (H4ND · SWTD AUDIO) */
/* H4ND's mapper in C++: a line by line port of web/js/mapper.js (the browser's), so the plugin and the app play the
 * same hand the same way. tests/mapper_tests.cpp runs test/fixture.json (made from the JS) through it.
 *
 *   HEIGHT    -> a CC (cutoff, CC 74, to start with)
 *   DISTANCE  -> a CC (volume, CC 7): the nearer the hand, the louder
 *   SIDE (x)  -> the chord's root, on the scale, like a theremin's pitch
 *   FINGERS   -> the chord: 1 finger one note, 2 a fifth, 3 a triad, 4 a seventh, 5 a ninth
 *   FIST      -> FREEZE: notes and CCs stay as they are (HOLD: while the fist is closed, LATCH: a fist on, a fist off)
 *   HAND 2    -> two more CCs (its height and its side)
 *
 * No allocation anywhere: it runs on the audio thread. Times in ms. */
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string>

namespace h4nd
{
struct Scale {
    const char *name;
    int len;
    int steps[12];
};
inline const std::array<Scale, 10> &scales()
{
    static const std::array<Scale, 10> s{{
        {"MAJOR", 7, {0, 2, 4, 5, 7, 9, 11}},
        {"MINOR", 7, {0, 2, 3, 5, 7, 8, 10}},
        {"DORIAN", 7, {0, 2, 3, 5, 7, 9, 10}},
        {"PHRYGIAN", 7, {0, 1, 3, 5, 7, 8, 10}},
        {"LYDIAN", 7, {0, 2, 4, 6, 7, 9, 11}},
        {"MIXOLYDIAN", 7, {0, 2, 4, 5, 7, 9, 10}},
        {"HARM MINOR", 7, {0, 2, 3, 5, 7, 8, 11}},
        {"PENTA MAJOR", 5, {0, 2, 4, 7, 9}},
        {"PENTA MINOR", 5, {0, 3, 5, 7, 10}},
        {"CHROMATIC", 12, {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11}},
    }};
    return s;
}
inline const char *noteNameOf(int n)
{
    static const char *N[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    return N[((n % 12) + 12) % 12];
}
inline std::string noteName(int n) { return std::string(noteNameOf(n)) + std::to_string((int)std::floor(n / 12.0) - 1); }

/* the controls (the plugin's parameters, the app's MAP), with the app's defaults */
struct Params {
    int hand = 0;          /* 0 ANY, 1 LEFT, 2 RIGHT */
    int smooth = 20;       /* ms */
    int channel = 1;
    int hOn = 1, hCC = 74, hLo = 10, hHi = 120, hInv = 0;
    int dOn = 1, dCC = 7, dLo = 30, dHi = 127, dInv = 0;
    int nOn = 1, scale = 8, root = 9, octave = 3, range = 2;
    int velMode = 1, vel = 100;
    int freeze = 1;        /* 0 OFF, 1 HOLD, 2 LATCH */
    int freezeBtn = 0;
    int h2On = 1, h2yCC = 1, h2xCC = 71;
};

struct Hand {
    bool valid = false;
    char side = 'R';       /* 'L' / 'R' */
    double x = 0, y = 0, dist = 0, fist = 0;
    int fingers = 0;
};
struct Frame {
    int n = 0;
    std::array<Hand, 2> hands;
};

struct Event {
    enum Type : uint8_t { CC, ON, OFF } type = CC;
    uint8_t a = 0, b = 0;  /* CC: number, value; ON: note, velocity; OFF: note */
};
/* (at most: 4 CCs, 5 offs, 5 ons) */
struct Events {
    std::array<Event, 16> e{};
    int n = 0;
    void add(Event::Type t, int a, int b)
    {
        if (n < (int)e.size())
            e[(size_t)n++] = {t, (uint8_t)(a & 127), (uint8_t)(b & 127)};
    }
};

constexpr double LOST_MS = 300.0, FIST_ON_MS = 50.0, FEWER_MS = 0.0, FIST_ON = 0.7, FIST_OFF = 0.45, MIN_GAP_MS = 4.0;

inline double clamp01(double v) { return v < 0 ? 0 : v > 1 ? 1 : v; }

struct Notes {
    std::array<int, 5> n{};
    int count = 0;
    bool has(int v) const
    {
        for (int i = 0; i < count; ++i)
            if (n[(size_t)i] == v)
                return true;
        return false;
    }
    void add(int v)
    {
        if (count < 5 && !has(v))
            n[(size_t)count++] = v;
    }
};

/* the chord's name, as the app shows it ("Am7", "C6/9", "Dsus2") */
inline std::string chordName(const Notes &notes)
{
    if (notes.count == 0)
        return "";
    const int root = notes.n[0];
    std::string rn = noteNameOf(root);
    if (notes.count == 1)
        return rn;
    bool iv[12] = {};
    for (int i = 1; i < notes.count; ++i)
        iv[((notes.n[(size_t)i] - root) % 12 + 12) % 12] = true;
    if (notes.count == 2)
        return iv[7] ? rn + "5" : rn + "+" + std::to_string((notes.n[1] - root) % 12);
    std::string q;
    if (iv[4] && iv[8] && !iv[7])
        q = "aug";
    else if (iv[3] && iv[6] && !iv[7])
        q = "dim";
    else if (iv[3])
        q = "m";
    else if (iv[4])
        q = "";
    else if (iv[2] || iv[5])
        q = iv[2] ? "sus2" : "sus4";
    std::string ext;
    if (iv[11])
        ext = q == "m" ? "(maj7)" : "maj7";
    else if (iv[10])
        ext = "7";
    else if (iv[9] && notes.count > 3)
        ext = "6";
    if (q == "dim" && iv[10]) {
        q = "m7b5";
        ext = "";
    }
    if (notes.count >= 5) {
        const int top = (notes.n[4] - root) % 12;
        if (top == 2)
            ext = ext == "7" ? "9" : ext == "maj7" ? "maj9" : ext == "6" ? "6/9" : !ext.empty() ? ext + "add9" : "add9";
        else if (top == 1)
            ext += "b9";
        else if (top == 5)
            ext += "11";
        else if (top == 9 && iv[2] && (q.empty() || q == "sus2")) {
            q = "";
            ext = "6/9";
        }
    }
    if (q.rfind("sus", 0) == 0)
        return rn + ext + q;
    return rn + q + ext;
}

class Mapper
{
public:
    Params p;
    Notes notes;
    int degree = -1;
    struct Values {
        int h = -1, d = -1, h2y = -1, h2x = -1;
    } values;

    Mapper() { reset(); }

    void setParams(const Params &np)
    {
        const Params old = p;
        p = np;
        if (old.scale != p.scale || old.root != p.root || old.octave != p.octave || old.range != p.range)
            degree = -1;
    }

    void reset()
    {
        notes = {};
        degree = -1;
        shown = 0;
        fewerSince = -1;
        fistSince = -1;
        fist = false;
        latched = false;
        lastSeen = -1e9;
        lastSeen2 = -1e9;
        lastT = -1;
        for (auto &c : cc)
            c = {};
        values = {};
        main = {};
        second = {};
    }

    bool frozen() const { return p.freezeBtn == 1 || (p.freeze == 1 && fist) || (p.freeze == 2 && latched); }
    bool latchedNow() const { return latched; }

    /* which hand plays (a), which is hand 2 (b) - indices into the frame, -1: none */
    void pick(const Frame &f, int &a, int &b) const
    {
        a = b = -1;
        if (p.hand == 0) {
            a = f.n > 0 ? 0 : -1;
            b = f.n > 1 ? 1 : -1;
        } else {
            const char want = p.hand == 1 ? 'L' : 'R';
            for (int i = 0; i < f.n; ++i) {
                if (f.hands[(size_t)i].side == want && a < 0)
                    a = i;
                else if (b < 0)
                    b = i;
            }
        }
    }

    /* one frame (or nullptr: the clock moves on only) */
    void update(const Frame *frame, double t, Events &ev)
    {
        ev.n = 0;
        const double dt = lastT < 0 ? 0 : std::max(0.0, t - lastT);
        lastT = t;
        if (frame) {
            int a, b;
            pick(*frame, a, b);
            if (a >= 0) {
                main = frame->hands[(size_t)a];
                main.valid = true;
                lastSeen = t;
            }
            if (b >= 0) {
                second = frame->hands[(size_t)b];
                second.valid = true;
                lastSeen2 = t;
            }
        }
        const bool here = t - lastSeen < LOST_MS && main.valid;
        const bool here2 = t - lastSeen2 < LOST_MS && second.valid;
        const Hand &h = main;

        /* the fist */
        if (here) {
            if (h.fist >= FIST_ON) {
                if (fistSince < 0)
                    fistSince = t;
            } else if (h.fist < FIST_OFF)
                fistSince = -1;
            const bool now = fistSince >= 0 && t - fistSince >= FIST_ON_MS;
            if (now && !fist && p.freeze == 2)
                latched = !latched;
            fist = now ? true : fistSince < 0 ? false : fist;
        } else {
            fistSince = -1;
            fist = false;
            latched = false;   /* the hand gone: a LATCHed chord lets go too */
        }
        const bool fr = frozen();

        /* the CCs */
        auto out = [&](int key, int on, int num, bool has, double target, int lo, int hi, int inv) {
            if (!on)
                return;
            Cc &c = cc[(size_t)key];
            if (has) {
                const double v = clamp01(inv ? 1 - target : target);
                if (c.s < 0 || p.smooth <= 0)
                    c.s = v;
                else
                    c.s += (v - c.s) * (1 - std::exp(-dt / p.smooth));
            }
            if (c.s < 0 || fr)
                return;
            const int val = (int)std::floor(lo + (hi - lo) * c.s + 0.5);   /* (Math.round) */
            if (val != c.sent && t - c.at >= MIN_GAP_MS) {
                c.sent = val;
                c.at = t;
                ev.add(Event::CC, num, val);
                (key == 0 ? values.h : key == 1 ? values.d : key == 2 ? values.h2y : values.h2x) = val;
            }
        };
        out(0, p.hOn, p.hCC, here, h.y, p.hLo, p.hHi, p.hInv);
        out(1, p.dOn, p.dCC, here, h.dist, p.dLo, p.dHi, p.dInv);
        out(2, p.h2On, p.h2yCC, here2, second.y, 0, 127, 0);
        out(3, p.h2On, p.h2xCC, here2, second.x, 0, 127, 0);

        /* the notes */
        if (fr)
            return;
        Notes want;
        if (p.nOn && here && !fist && fistSince >= 0)
            want = notes;   /* (a fist on its way: nothing is cut) */
        else if (p.nOn && here && !fist) {
            const int raw = std::max(0, std::min(5, h.fingers));
            if (raw >= shown) {
                shown = raw;
                fewerSince = -1;
            } else {
                if (fewerSince < 0)
                    fewerSince = t;
                if (t - fewerSince >= FEWER_MS) {
                    shown = raw;
                    fewerSince = -1;
                }
            }
            if (shown > 0)
                want = chord(h.x, shown);
        } else {
            if (!here || fist) {
                shown = 0;
                fewerSince = -1;
            }
        }
        /* new notes first, then the offs: legato on a mono synth */
        if (want.count) {
            const int vel = p.velMode == 1 ? std::max(1, std::min(127, (int)std::floor(40 + 87 * clamp01(h.dist) + 0.5))) : p.vel;
            for (int i = 0; i < want.count; ++i)
                if (!notes.has(want.n[(size_t)i]))
                    ev.add(Event::ON, want.n[(size_t)i], vel);
        }
        for (int i = 0; i < notes.count; ++i)
            if (!want.has(notes.n[(size_t)i]))
                ev.add(Event::OFF, notes.n[(size_t)i], 0);
        notes = want;
    }

    Notes chord(double x, int fingers)
    {
        static const int C7[5][5] = {{0}, {0, 4}, {0, 2, 4}, {0, 2, 4, 6}, {0, 2, 4, 6, 8}};
        static const int C5[5][5] = {{0}, {0, 3}, {0, 1, 3}, {0, 1, 3, 4}, {0, 1, 2, 3, 4}};
        static const int C12[5][5] = {{0}, {0, 7}, {0, 4, 7}, {0, 4, 7, 11}, {0, 4, 7, 11, 14}};
        const Scale &sc = scales()[(size_t)std::max(0, std::min(9, p.scale))];
        const int len = sc.len;
        const int count = len * p.range + 1;
        const double pos = clamp01(x) * count;
        if (degree < 0 || pos < degree - 0.35 || pos > degree + 1.35)
            degree = std::min(count - 1, (int)std::floor(pos));
        const int base = 12 * (p.octave + 1) + p.root;
        const int(*shape)[5] = len == 12 ? C12 : len == 5 ? C5 : C7;
        Notes out;
        for (int k = 0; k < fingers; ++k) {
            const int o = shape[fingers - 1][k];
            int n;
            if (len == 12)
                n = base + degree + o;
            else {
                const int d = degree + o;
                n = base + 12 * (d / len) + sc.steps[d % len];
            }
            if (n >= 0 && n <= 127)
                out.add(n);
        }
        return out;
    }

    void allOff(Events &ev)
    {
        ev.n = 0;
        for (int i = 0; i < notes.count; ++i)
            ev.add(Event::OFF, notes.n[(size_t)i], 0);
        notes = {};
        shown = 0;
    }

    /* the hand that plays, as last seen (for the panel) */
    const Hand &mainHand() const { return main; }
    bool fistNow() const { return fist; }

private:
    struct Cc {
        double s = -1;
        int sent = -1;
        double at = -1e9;
    };
    std::array<Cc, 4> cc{};
    int shown = 0;
    double fewerSince = -1, fistSince = -1, lastSeen = -1e9, lastSeen2 = -1e9, lastT = -1;
    bool fist = false, latched = false;
    Hand main, second;
};
} // namespace h4nd
