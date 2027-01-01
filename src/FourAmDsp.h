/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* 4AM: D4WN's own synth, a Frankenstein of the SWTD synths with a modern, fast front. (FourAmFirst.h is the one before
 * it: songs made with that one go on playing it.)
 *  OSC A / OSC B, each one of six engines: ANALOG (PROBLEM 6's VCO), SUPERSAW (YR-1998's seven saws, spread over the
 *    stereo field), WAVE (eight banks of 16 waves, morphed by SHAPE, bent by WARP), COWBELL, LOG DRUM, FM (two operators,
 *    SHAPE = how bright, WARP = feedback). UNISON stacks ANALOG, WAVE and FM. SUB and NOISE below and above them.
 *  POLY MOD as on PROBLEM 6: the filter envelope and OSC B bend OSC A. Two LFOs in time with the song.
 *  FILTER, four to switch: CRUISE, KONSEQUENT 73, PROBLEM 6, OBERBUERGERMEISTER. Each voice is stereo all the way.
 *  Voices, DRIVE and CLIPPER run at twice the rate (and the two bend without aliasing: ADAA), then come back down.
 *  FX: CHORUS, DELAY, HALL (diffused, eight lines), PUMP, then the finish: BODY, AIR, GLUE, mono below 120 Hz, a limiter.
 *  SIX MACROS: each moves a few knobs, and every sound says which and how far (Map). A macro at its home place changes
 *    nothing.
 * Every knob glides (~10 ms): turning anything while it plays never crackles. Nothing plays: nothing is computed. */
#pragma once
#include <atomic>
#include <cmath>
#include <vector>
#include <array>
#include <algorithm>
#include <complex>
#include <cstdint>
#include <cstring>
#include <string>
#include <utility>

namespace fouram
{
/* in the order of the knob pages: the six macros first (the first knobs of a controller), then the sound */
enum Par
{
    TONE, MOTION, SPACE, DIRT, PUNCH, BREAK, CUTOFF, RESO,
    OSCA, OSCB, FILTER, BTUNE, MIX, ENVAMT, SHAPE, DETUNE,
    SHAPEB, WARP, TABLE, RATIO, UNISON, SUB, NOISE, PMENV, PMOSC,
    FATT, FDEC, FSUS, FREL, AATT, ADEC, ASUS, AREL,
    L1DEST, L1DEPTH, L1RATE, L1WAVE, L2DEST, L2DEPTH, L2RATE, L2WAVE,
    DRIVE, CHORUS, DELAY, DTIME, HALL, HSIZE, PUMP, SPREAD,
    SNAP, GLUE, BODY, AIR,
    FDRIVE, FMODE, VELO, VOLUME,
    VMODE, GLIDE, CLIP, WOBBLE, CRUSH, SHIMMER, HAZE, CHOP, CRATE, GLITCH, PSTEP, FORMANT,
    NPAR
};
static constexpr int NMACRO = 6;
struct ParInfo { const char* id; const char* name; float lo, hi, def; int choices; };
/* the defaults are part of every song (a knob at its default is not saved): never change one */
inline const ParInfo& info (int p)
{
    static const ParInfo t[NPAR] = {
        { "mTone", "TONE", 0, 1, 0.5f, 0 }, { "mMotion", "MOTION", 0, 1, 0.5f, 0 }, { "mSpace", "SPACE", 0, 1, 0.5f, 0 }, { "mDirt", "DIRT", 0, 1, 0.5f, 0 },
        { "mPunch", "PUNCH", 0, 1, 0.5f, 0 }, { "mBreak", "BREAK", 0, 1, 0.0f, 0 }, { "cutoff", "CUTOFF", 0, 1, 0.62f, 0 }, { "reso", "RESO", 0, 1, 0.2f, 0 },
        { "oscA", "OSC A", 0, 5, 1, 6 }, { "oscB", "OSC B", 0, 5, 0, 6 }, { "filter", "FILTER", 0, 3, 0, 4 },
        { "bTune", "B TUNE", -24, 24, -12, 0 }, { "mix", "A / B", 0, 1, 0.35f, 0 }, { "envAmt", "ENV AMT", -1, 1, 0.35f, 0 },
        { "shape", "SHAPE A", 0, 1, 0.5f, 0 }, { "detune", "DETUNE", 0, 1, 0.45f, 0 },
        { "shapeB", "SHAPE B", 0, 1, 0.5f, 0 }, { "warp", "WARP", 0, 1, 0, 0 }, { "table", "TABLE", 0, 7, 0, 8 }, { "ratio", "FM RATIO", 0, 7, 2, 8 },
        { "unison", "UNISON", 0, 2, 0, 3 }, { "sub", "SUB", 0, 1, 0, 0 }, { "noise", "NOISE", 0, 1, 0, 0 },
        { "pmEnv", "PM F.ENV", -1, 1, 0, 0 }, { "pmOsc", "PM OSC B", -1, 1, 0, 0 },
        { "fAtt", "F.ATTACK", 0, 1, 0.0f, 0 }, { "fDec", "F.DECAY", 0, 1, 0.45f, 0 }, { "fSus", "F.SUSTAIN", 0, 1, 0.3f, 0 }, { "fRel", "F.RELEASE", 0, 1, 0.4f, 0 },
        { "aAtt", "ATTACK", 0, 1, 0.02f, 0 }, { "aDec", "DECAY", 0, 1, 0.5f, 0 }, { "aSus", "SUSTAIN", 0, 1, 0.8f, 0 }, { "aRel", "RELEASE", 0, 1, 0.42f, 0 },
        { "l1Dest", "LFO 1 TO", 0, 6, 0, 7 }, { "l1Depth", "LFO 1", 0, 1, 0, 0 }, { "l1Rate", "LFO 1 RATE", 0, 7, 3, 8 }, { "l1Wave", "LFO 1 WAVE", 0, 4, 0, 5 },
        { "l2Dest", "LFO 2 TO", 0, 6, 3, 7 }, { "l2Depth", "LFO 2", 0, 1, 0, 0 }, { "l2Rate", "LFO 2 RATE", 0, 7, 1, 8 }, { "l2Wave", "LFO 2 WAVE", 0, 4, 0, 5 },
        { "drive", "DRIVE", 0, 1, 0.1f, 0 }, { "chorus", "CHORUS", 0, 1, 0.3f, 0 }, { "delay", "DELAY", 0, 1, 0.15f, 0 }, { "dTime", "D.TIME", 0, 4, 2, 5 },
        { "hall", "HALL", 0, 1, 0.22f, 0 }, { "hSize", "H.SIZE", 0, 1, 0.55f, 0 }, { "pump", "PUMP", 0, 1, 0, 0 }, { "spread", "SPREAD", 0, 1, 0.5f, 0 },
        { "snap", "SNAP", 0, 1, 0.15f, 0 }, { "glue", "GLUE", 0, 1, 0.25f, 0 }, { "body", "BODY", -1, 1, 0.15f, 0 }, { "air", "AIR", -1, 1, 0.2f, 0 },
        { "fDrive", "F.DRIVE", 0, 1, 0.15f, 0 }, { "fMode", "F.MODE", 0, 1, 0, 0 }, { "velo", "VELOCITY", 0, 1, 0.5f, 0 }, { "volume", "VOLUME", 0, 1, 0.7f, 0 },
        { "vMode", "VOICES", 0, 2, 0, 3 }, { "glide", "GLIDE", 0, 1, 0, 0 }, { "clip", "CLIPPER", 0, 1, 0, 0 }, { "wobble", "WOBBLE", 0, 1, 0, 0 },
        { "crush", "CRUSH", 0, 1, 0, 0 }, { "shimmer", "SHIMMER", 0, 1, 0, 0 }, { "haze", "HAZE", 0, 1, 0, 0 }, { "chop", "CHOP", 0, 1, 0, 0 },
        { "cRate", "CHOP RATE", 0, 3, 1, 4 }, { "glitch", "GLITCH", 0, 1, 0, 0 }, { "pStep", "PITCH STEP", 0, 1, 0, 0 }, { "formant", "FORMANT", 0, 1, 0, 0 } };
    return t[p];
}
enum LfoDest { toCutoff, toPitch, toShape, toMix, toPan, toVolume, toWarp };
inline const char* choiceName (int p, int v)
{
    /* short, the knob's value line has room for seven letters: S-SAW = YR-1998's supersaw, CRUISE, K-73 = KONSEQUENT 73,
       PROB-6 = PROBLEM 6, OB-SEM = OBERBUERGERMEISTER */
    static const char* eng[] = { "ANALOG", "S-SAW", "WAVE", "COWBELL", "LOGDRUM", "FM" };
    static const char* vm[] = { "POLY", "MONO", "LEGATO" };
    static const char* cr[] = { "1/8", "1/16", "1/32", "TRIP" };
    static const char* flt[] = { "CRUISE", "K-73", "PROB-6", "OB-SEM" };
    static const char* dt[] = { "1/16", "1/8", "1/8 dot", "1/4", "1/4 dot" };
    static const char* tab[] = { "BASIC", "VOX", "GLASS", "GROWL", "PULSE", "DIGITAL", "REED", "METAL" };
    static const char* rat[] = { "0.5", "1", "2", "3", "4", "1.41", "3.5", "7" };
    static const char* uni[] = { "OFF", "3", "5" };
    static const char* dst[] = { "CUTOFF", "PITCH", "SHAPE", "A / B", "PAN", "VOLUME", "WARP" };
    static const char* lr[] = { "4 BAR", "2 BAR", "1 BAR", "1/2", "1/4", "1/8", "1/8 T", "1/16" };
    static const char* lw[] = { "SINE", "TRI", "SAW", "SQUARE", "DRIFT" };
    auto at = [v] (const char** n, int c) { return n[std::clamp (v, 0, c - 1)]; };
    switch (p)
    {
        case VMODE: return at (vm, 3); case CRATE: return at (cr, 4); case OSCA: case OSCB: return at (eng, 6);
        case FILTER: return at (flt, 4); case DTIME: return at (dt, 5); case TABLE: return at (tab, 8); case RATIO: return at (rat, 8);
        case UNISON: return at (uni, 3); case L1DEST: case L2DEST: return at (dst, 7); case L1RATE: case L2RATE: return at (lr, 8);
        case L1WAVE: case L2WAVE: return at (lw, 5); default: return "";
    }
}
inline int parOf (const std::string& id) { for (int p = 0; p < NPAR; ++p) if (id == info (p).id) return p; return -1; }

/* what the six macros do in a sound: up to eight knobs each, and how far a full turn moves them */
struct Map
{
    struct To { int par = -1; float by = 0; };
    std::array<std::array<To, 8>, NMACRO> m;
    std::array<float, NMACRO> home { 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.0f };   /* where the sound was made: there they change nothing */
    void set (int macro, std::initializer_list<To> t) { auto& a = m[(size_t) macro]; a = {}; size_t i = 0; for (auto& x : t) if (i < a.size()) a[i++] = x; }
    /* "0.5 cutoff=0.7 envAmt=0.4 / 0.5 detune=0.8 ..." */
    std::string text() const
    {
        std::string s; char b[64];
        for (size_t k = 0; k < m.size(); ++k)
        {
            std::snprintf (b, sizeof b, "%s%.4f", k ? " / " : "", (double) home[k]); s += b;
            for (auto& t : m[k]) if (t.par >= 0) { std::snprintf (b, sizeof b, " %s=%.4f", info (t.par).id, (double) t.by); s += b; }
        }
        return s;
    }
    static Map from (const std::string& s, const Map& otherwise)
    {
        if (s.empty()) return otherwise;
        Map r; for (auto& a : r.m) a = {};
        size_t k = 0, n = 0, i = 0; bool first = true;
        while (i < s.size() && k < (size_t) NMACRO)
        {
            size_t e = s.find (' ', i); if (e == std::string::npos) e = s.size();
            const std::string w = s.substr (i, e - i); i = e + 1;
            if (w.empty()) continue;
            if (w == "/") { ++k; n = 0; first = true; continue; }
            auto num = [] (const std::string& q) {   /* (a comma is the decimal point of some systems: never ask the locale) */
                float v = 0, f = 1; bool neg = false, dot = false;
                for (char c : q) { if (c == '-') neg = true; else if (c == '.') dot = true; else if (c >= '0' && c <= '9') { if (dot) v += (float) (c - '0') * (f *= 0.1f); else v = v * 10.0f + (float) (c - '0'); } }
                return std::clamp (neg ? -v : v, -48.0f, 48.0f); };
            if (first) { r.home[k] = std::clamp (num (w), 0.0f, 1.0f); first = false; continue; }
            const size_t eq = w.find ('=');
            if (eq == std::string::npos || n >= 8) continue;
            if (const int p = parOf (w.substr (0, eq)); p >= NMACRO && info (p).choices == 0) r.m[k][n++] = { p, num (w.substr (eq + 1)) };
        }
        return r;
    }
};
inline const Map& usualMap()
{
    static const Map u = [] {
        Map q;
        q.set (TONE,   { { CUTOFF, 0.75f }, { ENVAMT, 0.35f }, { RESO, 0.2f }, { AIR, 0.6f } });
        q.set (MOTION, { { DETUNE, 0.5f }, { CHORUS, 0.8f }, { SPREAD, 0.9f }, { L2DEPTH, 0.5f }, { WOBBLE, 0.15f } });
        q.set (SPACE,  { { HALL, 0.85f }, { HSIZE, 0.6f }, { DELAY, 0.55f }, { SHIMMER, 0.2f } });
        q.set (DIRT,   { { DRIVE, 0.9f }, { FDRIVE, 0.9f }, { CLIP, 0.25f }, { BODY, 0.3f } });
        q.set (PUNCH,  { { SNAP, 1.0f }, { GLUE, 0.9f }, { PUMP, 0.9f }, { FDEC, -0.25f }, { SUB, 0.3f } });
        q.set (BREAK,  { { CHOP, 1.0f }, { GLITCH, 0.55f }, { CRUSH, 0.3f }, { PSTEP, 0.35f }, { FORMANT, 0.25f } });
        return q; } ();
    return u;
}

/* Init and the SIGNATURE sounds: a knob not named stays at its default, a macro not named does the usual (usualMap) */
struct Preset { const char* name; std::vector<std::pair<int, float>> v; std::vector<std::pair<int, std::vector<Map::To>>> macros = {}; };
inline Map mapOf (const Preset& p)
{
    Map m = usualMap();
    for (auto& [k, list] : p.macros) { auto& a = m.m[(size_t) k]; a = {}; for (size_t i = 0; i < list.size() && i < a.size(); ++i) a[i] = list[i]; }
    for (int k = 0; k < NMACRO; ++k) m.home[(size_t) k] = info (k).def;
    for (auto& [k, x] : p.v) if (k < NMACRO) m.home[(size_t) k] = x;
    return m;
}
inline const std::vector<Preset>& factoryPresets()
{
    static const std::vector<Preset> p = {
        { "Init", {} },
        { "SIGNATURE POLY - Neon Poly", { { OSCA, 1 }, { OSCB, 0 }, { SHAPE, 0.5f }, { SHAPEB, 0.72f }, { DETUNE, 0.42f }, { UNISON, 1 }, { BTUNE, 12 }, { MIX, 0.3f }, { NOISE, 0.03f },
            { FILTER, 2 }, { CUTOFF, 0.57f }, { RESO, 0.22f }, { ENVAMT, 0.5f }, { FMODE, 0.16f }, { FDRIVE, 0.25f }, { PMENV, 0.08f },
            { FATT, 0 }, { FDEC, 0.5f }, { FSUS, 0.22f }, { FREL, 0.5f }, { AATT, 0 }, { ADEC, 0.55f }, { ASUS, 0.7f }, { AREL, 0.5f },
            { L1DEST, toCutoff }, { L1RATE, 1 }, { L1DEPTH, 0.1f }, { L1WAVE, 4 },
            { DRIVE, 0.2f }, { CHORUS, 0.45f }, { DELAY, 0.2f }, { DTIME, 2 }, { HALL, 0.28f }, { HSIZE, 0.5f }, { SPREAD, 0.85f }, { SNAP, 0.3f }, { GLUE, 0.4f }, { BODY, 0.2f }, { AIR, 0.55f } } },
        { "SIGNATURE PAD - Glass Cathedral", { { OSCA, 2 }, { OSCB, 1 }, { TABLE, 2 }, { SHAPE, 0.35f }, { SHAPEB, 0.55f }, { DETUNE, 0.35f }, { UNISON, 2 }, { BTUNE, 0 }, { MIX, 0.42f }, { NOISE, 0.05f },
            { FILTER, 3 }, { CUTOFF, 0.58f }, { RESO, 0.25f }, { ENVAMT, 0.25f }, { FMODE, 0.1f }, { FDRIVE, 0.05f },
            { FATT, 0.68f }, { FDEC, 0.75f }, { FSUS, 0.6f }, { FREL, 0.78f }, { AATT, 0.66f }, { ADEC, 0.7f }, { ASUS, 0.9f }, { AREL, 0.8f },
            { L1DEST, toShape }, { L1RATE, 0 }, { L1DEPTH, 0.5f }, { L1WAVE, 1 }, { L2DEST, toCutoff }, { L2RATE, 1 }, { L2DEPTH, 0.14f }, { L2WAVE, 4 },
            { DRIVE, 0.06f }, { CHORUS, 0.55f }, { DELAY, 0.16f }, { DTIME, 4 }, { HALL, 0.55f }, { HSIZE, 0.82f }, { SHIMMER, 0.15f }, { SPREAD, 1 }, { SNAP, 0 }, { GLUE, 0.25f }, { AIR, 0.5f }, { VELO, 0.35f }, { VOLUME, 0.64f } },
          { { TONE, { { CUTOFF, 0.6f }, { SHAPE, 0.5f }, { AIR, 0.7f }, { NOISE, 0.12f } } }, { MOTION, { { L1DEPTH, 0.9f }, { L2DEPTH, 0.5f }, { CHORUS, 0.6f }, { DETUNE, 0.45f } } },
            { SPACE, { { HALL, 0.8f }, { HSIZE, 0.35f }, { SHIMMER, 0.7f }, { DELAY, 0.4f } } }, { PUNCH, { { PUMP, 1.2f }, { GLUE, 0.6f }, { AATT, -0.9f } } } } },
        { "SIGNATURE BASS - Concrete", { { OSCA, 0 }, { OSCB, 2 }, { TABLE, 3 }, { SHAPE, 0.38f }, { SHAPEB, 0.4f }, { DETUNE, 0.18f }, { BTUNE, 0 }, { MIX, 0.38f }, { SUB, 0.55f }, { WARP, 0.1f },
            { FILTER, 1 }, { CUTOFF, 0.3f }, { RESO, 0.3f }, { ENVAMT, 0.55f }, { FMODE, 0.4f }, { FDRIVE, 0.35f },
            { FATT, 0 }, { FDEC, 0.36f }, { FSUS, 0.15f }, { FREL, 0.25f }, { AATT, 0 }, { ADEC, 0.5f }, { ASUS, 0.85f }, { AREL, 0.22f },
            { DRIVE, 0.3f }, { CHORUS, 0.12f }, { DELAY, 0 }, { HALL, 0.04f }, { HSIZE, 0.25f }, { SPREAD, 0.5f }, { SNAP, 0.45f }, { GLUE, 0.55f }, { BODY, 0.3f }, { AIR, 0.15f }, { VELO, 0.55f } },
          { { MOTION, { { L1DEPTH, 1.0f }, { SHAPEB, 0.8f }, { CHORUS, 0.4f }, { DETUNE, 0.4f } } }, { DIRT, { { DRIVE, 1.0f }, { FDRIVE, 0.9f }, { WARP, 0.8f }, { CLIP, 0.3f } } } } },
        { "SIGNATURE PLUCK - Glass Rain", { { OSCA, 5 }, { OSCB, 5 }, { RATIO, 6 }, { SHAPE, 0.46f }, { SHAPEB, 0.2f }, { WARP, 0.05f }, { DETUNE, 0.25f }, { UNISON, 1 }, { BTUNE, 12 }, { MIX, 0.35f },
            { FILTER, 2 }, { CUTOFF, 0.66f }, { RESO, 0.1f }, { ENVAMT, 0.3f }, { FMODE, 0.1f }, { FDRIVE, 0.1f },
            { FATT, 0 }, { FDEC, 0.48f }, { FSUS, 0 }, { FREL, 0.5f }, { AATT, 0 }, { ADEC, 0.62f }, { ASUS, 0 }, { AREL, 0.6f },
            { DRIVE, 0.1f }, { CHORUS, 0.35f }, { DELAY, 0.35f }, { DTIME, 2 }, { HALL, 0.38f }, { HSIZE, 0.65f }, { SPREAD, 0.9f }, { SNAP, 0.35f }, { GLUE, 0.35f }, { AIR, 0.4f }, { VELO, 0.65f }, { VOLUME, 0.52f } },
          { { TONE, { { SHAPE, 0.6f }, { SHAPEB, 0.5f }, { CUTOFF, 0.4f }, { AIR, 0.5f } } }, { DIRT, { { WARP, 1.0f }, { DRIVE, 0.9f }, { FDRIVE, 0.6f } } } } },
        { "SIGNATURE PHONK - Drift Cowbell", { { OSCA, 3 }, { OSCB, 3 }, { SHAPE, 0.7f }, { SHAPEB, 0.7f }, { DETUNE, 0.1f }, { BTUNE, 12 }, { MIX, 0.18f },
            { FILTER, 0 }, { CUTOFF, 0.86f }, { RESO, 0.1f }, { ENVAMT, 0.1f }, { FDRIVE, 0.2f },
            { FATT, 0 }, { FDEC, 0.3f }, { FSUS, 0.2f }, { FREL, 0.3f }, { AATT, 0 }, { ADEC, 0.42f }, { ASUS, 0 }, { AREL, 0.34f },
            { CLIP, 0.3f }, { DRIVE, 0.35f }, { HAZE, 0.18f }, { CRUSH, 0.08f }, { CHORUS, 0.15f }, { DELAY, 0.22f }, { DTIME, 2 },
            { HALL, 0.22f }, { HSIZE, 0.45f }, { SPREAD, 0.5f }, { SNAP, 0.4f }, { GLUE, 0.5f }, { BODY, 0.1f }, { AIR, 0.25f }, { VELO, 0.4f }, { VOLUME, 0.75f } },
          { { MOTION, { { WOBBLE, 0.7f }, { CHORUS, 0.6f }, { HAZE, 0.3f }, { SPREAD, 0.6f } } } } },
        { "SIGNATURE SUPERSAW - Hyperlead", { { OSCA, 1 }, { OSCB, 1 }, { SHAPE, 0.72f }, { SHAPEB, 0.6f }, { DETUNE, 0.58f }, { BTUNE, 12 }, { MIX, 0.28f }, { NOISE, 0.06f },
            { FILTER, 2 }, { CUTOFF, 0.84f }, { RESO, 0.12f }, { ENVAMT, 0.25f }, { FMODE, 0.15f }, { FDRIVE, 0.12f },
            { FATT, 0 }, { FDEC, 0.5f }, { FSUS, 0.5f }, { FREL, 0.45f }, { AATT, 0 }, { ADEC, 0.6f }, { ASUS, 0.85f }, { AREL, 0.45f },
            { DRIVE, 0.15f }, { CHORUS, 0.35f }, { DELAY, 0.28f }, { DTIME, 2 }, { HALL, 0.35f }, { HSIZE, 0.6f }, { SPREAD, 1 }, { SNAP, 0.25f }, { GLUE, 0.5f }, { BODY, 0.1f }, { AIR, 0.6f }, { VELO, 0.35f } } },
        { "SIGNATURE GLITCHPOP - Bubblegum Error", { { BREAK, 0.5f }, { OSCA, 2 }, { OSCB, 0 }, { TABLE, 1 }, { SHAPE, 0.45f }, { SHAPEB, 0.7f }, { DETUNE, 0.3f }, { UNISON, 1 }, { BTUNE, 12 }, { MIX, 0.28f }, { SUB, 0.15f },
            { FILTER, 3 }, { CUTOFF, 0.7f }, { RESO, 0.3f }, { ENVAMT, 0.2f }, { FMODE, 0.05f },
            { FATT, 0 }, { FDEC, 0.4f }, { FSUS, 0.5f }, { FREL, 0.3f }, { AATT, 0 }, { ADEC, 0.5f }, { ASUS, 0.7f }, { AREL, 0.3f },
            { L1DEST, toShape }, { L1RATE, 4 }, { L1DEPTH, 0.5f }, { L1WAVE, 0 },
            { VMODE, 2 }, { GLIDE, 0.25f }, { CHOP, 0.75f }, { CRATE, 1 }, { GLITCH, 0.3f }, { PSTEP, 0.18f }, { FORMANT, 0.3f }, { CRUSH, 0.1f },
            { DRIVE, 0.15f }, { DELAY, 0.22f }, { DTIME, 1 }, { HALL, 0.28f }, { HSIZE, 0.5f }, { PUMP, 0.2f }, { SPREAD, 0.8f }, { SNAP, 0.3f }, { GLUE, 0.45f }, { AIR, 0.4f }, { VELO, 0.3f }, { VOLUME, 0.48f } } } };
    return p;
}

static constexpr float PI = 3.14159265358979f;
inline float wrap1 (float x) { return x - std::floor (x); }
inline float blep (float t, float dt)
{
    if (t < dt) { t /= dt; return t + t - t * t - 1.0f; }
    if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
    return 0.0f;
}
inline float blamp (float t, float dt)
{
    if (t < dt) { t = t / dt - 1.0f; return -t * t * t / 3.0f; }
    if (t > 1.0f - dt) { t = (t - 1.0f) / dt + 1.0f; return t * t * t / 3.0f; }
    return 0.0f;
}
inline float tanhF (float x) { if (x > 3.0f) return 1.0f; if (x < -3.0f) return -1.0f; const float x2 = x * x; return x * (27.0f + x2) / (27.0f + 9.0f * x2); }

/* YR-1998's supersaw: offsets of the seven saws and the detune curve (polynomial fit of the JP's knob) */
static constexpr float SS_OFF[7] = { -0.11002313f, -0.06288439f, -0.01952356f, 0.0f, 0.01991221f, 0.06216538f, 0.10745242f };
inline float ssDetune (float x)
{
    return ((((((((((10028.7312891634f * x - 50818.8652045924f) * x + 111363.4808729368f) * x - 138150.6761080548f) * x
             + 106649.6679158292f) * x - 53046.9642751875f) * x + 17019.9518580080f) * x - 3425.0836591318f) * x
             + 404.2703938388f) * x - 24.1878824391f) * x + 0.6717417634f) * x + 0.0030115596f;
}

/* the WAVE engine: eight banks of 16 waves each, band-limited per octave */
struct Tables
{
    static constexpr int N = 2048, FR = 16, OCT = 11, BANKS = 8;
    std::vector<float> t;   /* [bank][oct][frame][N + 1] */
    static constexpr size_t at (int b, int o, int f) { return ((size_t) ((b * OCT + o) * FR + f)) * (size_t) (N + 1); }
    static double partial (int bank, int h, double x)   /* how strong the harmonic h is at the place x (0..1) of a bank */
    {
        const double H = h, sgn = (h & 1) ? 1.0 : -1.0;
        auto bump = [H] (double c, double w) { return std::exp (-std::pow ((H - c) / w, 2)); };
        switch (bank)
        {
            case 0:   /* BASIC: sine > triangle > saw > square */
            {
                const double sine = h == 1 ? 1 : 0, tri = (h & 1) ? ((h / 2) % 2 ? -1.0 : 1.0) / (H * H) : 0, saw = 1.0 / H, sq = (h & 1) ? 1.2 / H : 0;
                const double q = x * 3.0;
                return q < 1 ? sine * (1 - q) + tri * q : q < 2 ? tri * (2 - q) + saw * (q - 1) : saw * (3 - q) + sq * (q - 2);
            }
            case 1:   /* VOX: a, e, i, o, u as two formants that move */
            {
                static const double F1[5] = { 5.5, 4, 2.2, 4.2, 2.4 }, F2[5] = { 9, 15, 20, 7, 6 };
                const double q = x * 3.999; const int a = (int) q; const double f = q - a;
                const double f1 = F1[a] + f * (F1[a + 1] - F1[a]), f2 = F2[a] + f * (F2[a + 1] - F2[a]);
                return (0.25 / H + bump (f1, 1.7) + 0.55 * bump (f2, 2.6) + 0.2 * bump (26, 5)) / std::pow (H, 0.25);
            }
            case 2: return (h == 1 ? 1.0 : 0) + 0.7 * std::pow (0.5 + 0.5 * std::cos (H * (0.9 + 1.6 * x)), 6) / std::pow (H, 0.75 - 0.35 * x);                 /* GLASS: single bright partials */
            case 3: return (1.0 / std::pow (H, 0.85)) * (0.25 + 1.5 * std::pow (std::sin (H * (0.18 + 0.55 * x) + x * 3.0), 2));                                /* GROWL: a comb that runs through a saw */
            case 4: return 2.0 / (H * 3.14159265) * std::sin (3.14159265 * H * (0.5 - 0.46 * x));                                                            /* PULSE: 50 % to 4 % */
            case 5: return ((int) (H * (1.0 + 6.0 * x)) % 3 == 0 ? 1.0 : 0.22) * sgn / std::pow (H, 0.8);                                                      /* DIGITAL */
            case 6: return ((h & 1) ? 1.0 : 0.15 + 0.7 * x) / std::pow (H, 1.25 - 0.6 * x) * (1.0 + 1.6 * bump (4.0 + 7.0 * x, 2.0));                           /* REED */
            default: return (h == 1 ? 0.8 : 0) + std::sin (H * H * (0.05 + 0.11 * x)) / std::pow (H, 0.55);                                                     /* METAL */
        }
    }
    Tables()
    {
        t.assign ((size_t) (BANKS * OCT * FR) * (size_t) (N + 1), 0.0f);
        std::vector<std::complex<double>> x ((size_t) N), tw ((size_t) N / 2);
        for (int i = 0; i < N / 2; ++i) tw[(size_t) i] = std::polar (1.0, 2.0 * 3.14159265358979 * i / N);
        for (int b = 0; b < BANKS; ++b)
            for (int f = 0; f < FR; ++f)
            {
                double gain = 0;
                for (int o = 0; o < OCT; ++o)
                {
                    const int maxH = std::max (1, std::min (N / 2 - 1, (int) (21000.0 / (27.5 * std::pow (2.0, o + 1)))));
                    std::fill (x.begin(), x.end(), std::complex<double>());
                    for (int h = 1; h <= maxH; ++h)
                    {   /* the last few fade out: no ringing at the edge */
                        const double edge = maxH > 8 ? std::min (1.0, (maxH + 1 - h) / (maxH * 0.15)) : 1.0;
                        x[(size_t) h] = std::complex<double> (0, -partial (b, h, (double) f / (FR - 1)) * edge);
                    }
                    for (int i = 1, j = 0; i < N; ++i) { int k = N >> 1; for (; j & k; k >>= 1) j ^= k; j ^= k; if (i < j) std::swap (x[(size_t) i], x[(size_t) j]); }
                    for (int len = 2; len <= N; len <<= 1)
                        for (int i = 0; i < N; i += len)
                            for (int k = 0; k < len / 2; ++k)
                            {
                                const auto u = x[(size_t) (i + k)], v = x[(size_t) (i + k + len / 2)] * tw[(size_t) (k * (N / len))];
                                x[(size_t) (i + k)] = u + v; x[(size_t) (i + k + len / 2)] = u - v;
                            }
                    if (o == 0)
                    {   /* one loudness for a wave in every octave: half by its peak, half by its power */
                        double pk = 1e-9, pw = 0;
                        for (auto& z : x) { pk = std::max (pk, std::abs (z.real())); pw += z.real() * z.real(); }
                        gain = 1.0 / std::sqrt (pk * std::sqrt (pw / N) * 1.8);
                    }
                    float* d = &t[at (b, o, f)];
                    for (int i = 0; i < N; ++i) d[i] = (float) (x[(size_t) i].real() * gain);
                    d[N] = d[0];
                }
            }
    }
    static const Tables& get() { static const Tables tb; return tb; }
    float read (const float* bankOct, float frame, float ph) const
    {
        const float fp = std::clamp (frame, 0.0f, 0.9999f) * (FR - 1), pos = ph * N;
        const int f0 = (int) fp, i = std::min (N - 1, (int) pos);
        const float fx = fp - (float) f0, px = pos - (float) i;
        const float* a = bankOct + f0 * (N + 1) + i; const float* b = a + (N + 1);
        const float u = a[0] + px * (a[1] - a[0]), w = b[0] + px * (b[1] - b[0]);
        return u + fx * (w - u);
    }
};

struct Env
{
    float v = 0; int stage = 0;   /* 0 off, 1 attack, 2 decay/sustain, 3 release */
    static float rate (float x, float sr) { return 1.0f - std::exp (-1.0f / (std::max (0.0005f, 0.0005f * std::pow (20000.0f, x)) * sr)); }
    float tick (const float* k, float s)
    {
        switch (stage)
        {
            case 1: v += (1.25f - v) * k[0]; if (v >= 1.0f) { v = 1.0f; stage = 2; } break;
            case 2: v += (s - v) * k[1]; break;
            case 3: v -= v * k[3]; if (v < 1.0e-5f) { v = 0; stage = 0; } break;
            default: break;
        }
        return v;
    }
};

/* a bend that does not fold back into the sound: the mean of the curve between two samples instead of the curve at one */
struct Adaa
{
    double x1 = 0, f1 = 0;
    void clear() { x1 = f1 = 0; }
    float tanh_ (float in)
    {
        const double x = in, a = std::abs (x), f = a + std::log1p (std::exp (-2.0 * a)) - 0.6931471805599453, d = x - x1;
        const double y = std::abs (d) < 1e-5 ? std::tanh (0.5 * (x + x1)) : (f - f1) / d;
        x1 = x; f1 = f; return (float) y;
    }
    float clip (float in, float c)
    {
        const double x = in, a = std::abs (x), f = a <= c ? 0.5 * x * x : c * a - 0.5 * c * c, d = x - x1;
        const double y = std::abs (d) < 1e-5 ? std::clamp (0.5 * (x + x1), (double) -c, (double) c) : (f - f1) / d;
        x1 = x; f1 = f; return (float) y;
    }
};

/* twice the rate back down to the song's: a half-band low-pass, 63 taps */
struct Halfband
{
    static constexpr int T = 63, C = 31;
    float h[16] {}, z[128] {}; int w = 0;
    Halfband()
    {
        auto bess = [] (double x) { double s = 1, q = 1; for (int k = 1; k < 30; ++k) { q *= (x / (2 * k)) * (x / (2 * k)); s += q; } return s; };
        double sum = 0;
        for (int i = 0; i < 16; ++i)
        {
            const double n = 2 * i + 1, r = n / 32.0;
            h[i] = (float) (std::sin (3.14159265358979 * n / 2) / (3.14159265358979 * n) * bess (8.0 * std::sqrt (1 - r * r)) / bess (8.0));
            sum += 2.0 * h[i];
        }
        for (auto& x : h) x = (float) (x * 0.5 / sum);
    }
    void clear() { std::fill (std::begin (z), std::end (z), 0.0f); }
    float down (float a, float b)
    {
        z[w] = a; z[(w + 1) & 127] = b; w = (w + 2) & 127;
        const int c = w - 1 - C;
        float y = 0.5f * z[c & 127];
        for (int i = 0; i < 16; ++i) { const int n = 2 * i + 1; y += h[i] * (z[(c - n) & 127] + z[(c + n) & 127]); }
        return y;
    }
};

struct Voice
{
    bool on = false, held = false, fresh = false, subSame = false;
    int note = 60, ch = 1; float vel = 1, age = 0, pan = 0;
    float ph[2][7] {}, pm[2][5] {}, fbk[2][5] {}, phS = 0, hpX[2][2] {}, hpY[2][2] {}, cb[2][2] {}, drift = 0, driftT = 0, pitch = 60;
    Env fe, ae;
    struct Filt { float y[4] {}, ty[4] {}, fb = 0, s1 = 0, s2 = 0, h1 = 0, h2 = 0; } f[2];
    /* what glides between two control ticks */
    float inc[2] {}, dInc[2] {}, snapE = 0, g = 0, dG = 0, gl = 1, gr = 1, hz = 1000, hpK[2] {}, wFrame[2] {}, fmIx[2] {}; const float* wav[2] {};
    uint32_t rnd = 1;
};

class Engine
{
public:
    static constexpr int NV = 12, TICK = 8;
    std::atomic<float> par[NPAR];
    std::atomic<float> bpm { 120.0f };
    std::atomic<int> chopPattern { 0xB6D6 };            /* 16 steps, bit 15 = step 1 */
    std::atomic<double> songBeat { -1.0 };               /* where the song is at the start of the block (-1: stopped) */
    Engine() { for (int p = 0; p < NPAR; ++p) par[p] = info (p).def; setMap (usualMap()); }

    /* what the macros do (any thread) */
    void setMap (const Map& m)
    {
        for (size_t k = 0; k < NMACRO; ++k)
        {
            mapHome[k] = m.home[k];
            for (size_t i = 0; i < 8; ++i) { mapPar[k][i] = m.m[k][i].par; mapBy[k][i] = m.m[k][i].by; }
        }
    }
    void prepare (double rate)
    {
        sr = (float) rate;
        os = rate < 80000.0 ? 2 : 1;
        osr = sr * (float) os;
        Tables::get();
        smK = 1.0f - std::exp (-1.0f / (0.01f * sr));
        for (auto* b : { &chL, &chR }) b->assign ((size_t) (sr * 0.05f), 0.0f);
        for (auto* b : { &dlL, &dlR }) b->assign ((size_t) (sr * 2.5f), 0.0f);
        for (auto& b : glBuf) b.assign ((size_t) (sr * 2.0f), 0.0f);
        for (auto& b : preD) b.assign ((size_t) (sr * 0.018f) + 1, 0.0f);
        shBuf.assign (8192, 0.0f);
        static const float lens[8] = { 0.0311f, 0.0373f, 0.0419f, 0.0467f, 0.0541f, 0.0617f, 0.0709f, 0.0797f };
        for (int i = 0; i < 8; ++i) { fdn[i].assign ((size_t) (sr * lens[i] * 1.6f) + 64, 0.0f); fdnLen[i] = sr * lens[i]; }
        static const float ap[2][4] = { { 0.00477f, 0.00359f, 0.01273f, 0.00931f }, { 0.00501f, 0.00337f, 0.01201f, 0.00987f } };
        for (int c = 0; c < 2; ++c) for (int k = 0; k < 4; ++k) dif[c][k].assign ((size_t) (sr * ap[c][k]) + 1, 0.0f);
        reset();
    }
    void reset()
    {
        for (auto& v : voices) v = {};
        smSet = false; beatPh = 0; heldN = 0;
        clearTails();
    }
    void allOff() { for (auto& v : voices) v = {}; heldN = 0; }
    /* MIDI channel 1: the whole synth (bend +-2, CC74 shifts the cutoff around its knob). Channels 2-16: MPE, each
       note its own bend (+-48), pressure (opens the filter, a little louder) and slide (CC74, the cutoff) */
    void bend (float semis) { bendS = semis; }
    void channelBend (int ch, float semis) { if (ch >= 1 && ch <= 16) chBend[ch] = semis; }
    void channelPressure (int ch, float v) { if (ch >= 1 && ch <= 16) chPress[ch] = v; }
    void channelSlide (int ch, float v) { if (ch >= 1 && ch <= 16) chSlide[ch] = v; }
    void noteOn (int note, float vel, int ch = 1)
    {
        quiet = 0;
        const int vm = (int) std::lround (par[VMODE].load());
        if (vm > 0)
        {   /* MONO / LEGATO: one voice, the last note wins; LEGATO glides without a new attack while a note is held */
            if (heldN < 16) { for (int i = 0; i < heldN; ++i) if (held[i] == note) { held[i] = held[--heldN]; break; } held[heldN++] = note; }
            Voice& m = voices[0];
            for (int i = 1; i < NV; ++i) if (voices[i].on) { voices[i].held = false; voices[i].fe.stage = voices[i].ae.stage = 3; }
            const bool legato = vm == 2 && m.on && m.held;
            if (! m.on) { const auto r = m.rnd; m = {}; m.rnd = r + 77u; m.pitch = (float) (lastNote >= 0 ? lastNote : note); m.fresh = true; }
            m.on = m.held = true; m.note = note; m.vel = legato ? m.vel : vel; m.ch = std::clamp (ch, 1, 16); m.pan = 0;
            if (! legato) { m.age = 0; m.fe.stage = m.ae.stage = 1; m.subSame = subHere (note); }
            lastNote = note;
            return;
        }
        Voice* v = nullptr;
        for (auto& x : voices) if (x.on && x.note == note) { v = &x; break; }   /* same note again: retrigger it */
        if (v == nullptr) for (auto& x : voices) if (! x.on) { v = &x; break; }
        if (v == nullptr)
        {   /* steal: the quietest released one, else the oldest */
            for (auto& x : voices) if (! x.held && (v == nullptr || x.ae.v < v->ae.v)) v = &x;
            if (v == nullptr) for (auto& x : voices) if (v == nullptr || x.age > v->age) v = &x;
        }
        const bool fresh = ! v->on;
        if (fresh)
        {
            *v = {};
            v->rnd = 0x9E3779B9u * (uint32_t) (note + 1) + (uint32_t) ++count;
            for (auto& o : v->ph) for (auto& q : o) q = rndf (v->rnd);   /* free-running, as analog */
            v->fresh = true;
        }
        else ++count;
        v->on = v->held = true; v->note = note; v->vel = vel; v->age = 0; v->ch = std::clamp (ch, 1, 16); v->subSame = subHere (note);
        /* MPE: what its channel said just before the note counts from its first sample (a controller sets the pitch first, then the note) */
        if (const int c = v->ch; c > 1) { chBendS[c] = chBend[c]; chPressS[c] = chPress[c]; chSlideS[c] = chSlide[c]; }
        v->pan = 2.0f * wrap1 ((float) count * 0.618034f) - 1.0f;            /* each note a little off the middle, evenly */
        v->fe.stage = v->ae.stage = 1;
        v->pitch = par[GLIDE].load() > 0.001f && lastNote >= 0 ? (float) lastNote : (float) note;   /* GLIDE: from the last note played */
        lastNote = note;
    }
    void noteOff (int note, int ch = 0)
    {
        if ((int) std::lround (par[VMODE].load()) > 0)
        {
            for (int i = 0; i < heldN; ++i) if (held[i] == note) { for (int k = i; k + 1 < heldN; ++k) held[k] = held[k + 1]; --heldN; break; }
            Voice& m = voices[0];
            if (heldN > 0) { m.note = held[heldN - 1]; return; }   /* back to the note still held */
            if (m.on && m.held) { m.held = false; m.fe.stage = m.ae.stage = 3; }
            for (int i = 1; i < NV; ++i) if (voices[i].on && voices[i].held) { voices[i].held = false; voices[i].fe.stage = voices[i].ae.stage = 3; }
            return;
        }
        for (auto& v : voices)
            if (v.on && v.held && v.note == note && (ch == 0 || v.ch == ch || v.ch == 1)) { v.held = false; v.fe.stage = v.ae.stage = 3; }
    }
    float reduction() const { return limG; }   /* how much the limiter takes away (1: nothing) */
    bool idle() const { return quiet > (int) (sr * 2.6f); }

    void process (float* L, float* R, int n)
    {
        const float beat = 60.0f / std::max (40.0f, bpm.load()) * sr;
        const int rate = (int) std::lround (par[CRATE].load());
        if (idle())
        {   /* nothing plays and every tail is gone: only the song's place goes on */
            for (int i = 0; i < n; ++i) { grid (beat, rate); L[i] = R[i] = 0.0f; }
            if (! cleared) { clearTails(); cleared = true; }
            smSet = false;
            return;
        }
        cleared = false;
        float tgt[NPAR];
        for (int p = 0; p < NPAR; ++p) tgt[p] = par[p].load();
        macros (tgt);
        if (! smSet) { for (int p = 0; p < NPAR; ++p) sm[p] = tgt[p]; smSet = true; tickN = 0; }
        for (int p : { OSCA, OSCB, FILTER, TABLE, RATIO, UNISON, L1DEST, L2DEST, L1RATE, L2RATE, L1WAVE, L2WAVE, DTIME }) sw[p] = (int) std::lround (tgt[p]);
        static const float dDiv[5] = { 0.25f, 0.5f, 0.75f, 1.0f, 1.5f };
        const float dLen = std::min ((float) dlL.size() - 4.0f, beat * dDiv[std::clamp (sw[DTIME], 0, 4)]);

        for (int i = 0; i < n; ++i)
        {
            for (int p = 0; p < NPAR; ++p) sm[p] += (tgt[p] - sm[p]) * smK;
            grid (beat, rate);
            if (--tickN < 0) { tickN = TICK - 1; control(); }
            float up[2][2] {};
            bool any = false;
            for (auto& v : voices) if (v.on) { any = true; if (v.fresh) control (v); voice (v, up); }   /* (a note may begin between two control ticks: it has no wave, pitch or filter yet) */
            for (int k = 0; k < os; ++k) bends (up[k][0], up[k][1]);
            float l = os == 2 ? down[0].down (up[0][0], up[1][0]) : up[0][0], r = os == 2 ? down[1].down (up[0][1], up[1][1]) : up[0][1];
            post (l, r);
            fx (l, r, beat, dLen);
            finish (l, r);
            if (! (std::isfinite (l) && std::isfinite (r))) { l = r = 0; for (auto& v : voices) v = {}; clearTails(); }   /* broken numbers: silence and a clean start */
            if (any || std::abs (l) + std::abs (r) > 2.0e-5f) quiet = 0; else ++quiet;
            L[i] = l; R[i] = r;
        }
    }

private:
    float sr = 48000, osr = 96000, smK = 0.01f, sm[NPAR] {}, bendS = 0;
    int os = 2, sw[NPAR] {}, tickN = 0, quiet = 1 << 30;
    bool cleared = false, smSet = false;
    std::atomic<float> mapHome[NMACRO], mapBy[NMACRO][8]; std::atomic<int> mapPar[NMACRO][8];
    int held[16] {}, heldN = 0, lastNote = -1;
    Voice voices[NV];
    uint32_t count = 0;
    float glideK = 1, gPitch = 0, wowPh = 0, flPh = 0, stepPitch = 0, stepPitchS = 0, lfo[2] {};
    float kF[4] {}, kA[4] {}, sawPanL[7] {}, sawPanR[7] {}, uniPanL[5] {}, uniPanR[5] {}, uniDet[5] {}, sawInc[7] {}, snapK = 0, hpG = 0.01f;
    int uniN = 1;
    /* the 16-step grid CHOP, GLITCH and PITCH STEP share (follows the song when it plays) */
    double gridPos = 0; int step = -1; bool newStep = false;
    float chopG = 1, crushPh = 0, crushL = 0, crushR = 0, hazeLp[2] {}, fz[4][2] {}, glMix = 0, shimOut = 0;
    std::vector<float> glBuf[2], shBuf, chL, chR, dlL, dlR, fdn[8], preD[2], dif[2][4];
    int glW = 0, glLen = 1, glRead = 0, glActive = 0, glStart = 0, shW = 0, chW = 0, dlW = 0, fdWk[8] {}, preW = 0, difW[2][4] {};
    float shPh = 0, fdnLen[8] {}, fdnLp[8] {}, fdnG[8] {}, hallIn = 0.3f, hallDamp = 0.5f, chPh = 0, fdPh = 0, beatPh = 0, dlLp[2] {}, dlHp[2] {}, hallHp[2] {}, pumpG = 1;
    float stepLen = 1000, stepFrac = 0, vowelS = 0; int vowel = 0; uint32_t hiss = 22222;
    Halfband down[2]; Adaa clipA[2], drvA[2], drvB[2]; float drvLo[2] {}, drvLp[2] {}, chHp[2] {};
    float bodyLp[2] {}, airLp[2] {}, glueEnv = 0, glueG = 1, side[2] {}, limG = 1, limHold = 1; int limN = 0, limW = 0; float limBuf[2][128] {};
    float chBend[17] {}, chPress[17] {}, chSlide[17] {}, chBendS[17] {}, chPressS[17] {}, chSlideS[17] {};
    bool slideInit = [this] { for (int c = 0; c < 17; ++c) chSlide[c] = chSlideS[c] = 0.5f; return true; } ();

    /* a sine by turns: nothing above -110 dB that should not be there */
    static float sinP (float t) { float x = t - std::floor (t + 0.5f); x = x > 0.25f ? 0.5f - x : x < -0.25f ? -0.5f - x : x; const float y = x * 2.0f * PI, q = y * y; return y * (1.0f + q * (-1.6666667e-1f + q * (8.3333310e-3f + q * (-1.9840874e-4f + q * 2.7525562e-6f)))); }
    static float rndf (uint32_t& s) { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (float) (s >> 8) / 16777216.0f; }
    static bool subHere (int note) { return note < 40; }   /* an octave below a low E nobody hears: the sub doubles the note itself there */

    void clearTails()
    {
        for (auto* b : { &chL, &chR, &dlL, &dlR, &shBuf }) std::fill (b->begin(), b->end(), 0.0f);
        for (auto& b : fdn) std::fill (b.begin(), b.end(), 0.0f);
        for (auto& b : glBuf) std::fill (b.begin(), b.end(), 0.0f);
        for (auto& b : preD) std::fill (b.begin(), b.end(), 0.0f);
        for (auto& c : dif) for (auto& b : c) std::fill (b.begin(), b.end(), 0.0f);
        for (auto* a : { fdnLp }) std::fill (a, a + 8, 0.0f);
        for (auto* a : { dlLp, dlHp, hallHp, hazeLp, drvLo, drvLp, chHp, bodyLp, airLp, side }) a[0] = a[1] = 0;
        for (auto& a : fz) a[0] = a[1] = 0;
        for (int c = 0; c < 2; ++c) { down[c].clear(); clipA[c].clear(); drvA[c].clear(); drvB[c].clear(); std::fill (std::begin (limBuf[c]), std::end (limBuf[c]), 0.0f); }
        /* back to the start of every line (at a lower sample rate they are shorter than before) */
        chW = dlW = glW = shW = preW = limW = 0; for (auto& w : fdWk) w = 0; for (auto& c : difW) for (auto& w : c) w = 0;
        glActive = glRead = glStart = 0; glLen = 1; glMix = 0; shimOut = 0; shPh = 0; glueEnv = 0; glueG = 1; limG = limHold = 1; limN = 0; crushL = crushR = 0;
    }
    /* each macro moves the knobs its sound gave it, by how far it stands from home */
    void macros (float* t) const
    {
        float d[NMACRO];
        for (size_t k = 0; k < NMACRO; ++k) d[k] = t[k] - mapHome[k].load (std::memory_order_relaxed);
        for (size_t k = 0; k < NMACRO; ++k)
            for (size_t i = 0; i < 8; ++i)
                if (const int p = mapPar[k][i].load (std::memory_order_relaxed); p >= NMACRO && p < NPAR)
                    t[p] += d[k] * mapBy[k][i].load (std::memory_order_relaxed);
        for (int p = NMACRO; p < NPAR; ++p) t[p] = std::clamp (t[p], info (p).lo, info (p).hi);
    }
    float lfoAt (int which) const
    {
        static const double beats[8] = { 16, 8, 4, 2, 1, 0.5, 1.0 / 3.0, 0.25 };
        const double q = gridPos / beats[std::clamp (sw[which ? L2RATE : L1RATE], 0, 7)], fl = std::floor (q);
        const float x = (float) (q - fl);
        switch (sw[which ? L2WAVE : L1WAVE])
        {
            case 1: return 1.0f - 4.0f * std::abs (x - 0.5f);
            case 2: return 1.0f - 2.0f * x;
            case 3: return x < 0.5f ? 1.0f : -1.0f;
            case 4:
            {   /* DRIFT: from one random place to the next, softly */
                auto at = [which] (int64_t k) { uint32_t s = (uint32_t) (k * 2654435761LL) ^ (which ? 0x9d2c5680u : 0x5bd1e995u); if (s == 0) s = 1; rndf (s); return rndf (s) * 2.0f - 1.0f; };
                const float a = at ((int64_t) fl), b = at ((int64_t) fl + 1), e = x * x * (3.0f - 2.0f * x);
                return a + (b - a) * e;
            }
            default: return std::sin (2.0f * PI * x);
        }
    }
    float lfoOn (int dest) const { float s = 0; if (sw[L1DEST] == dest) s += lfo[0] * sm[L1DEPTH]; if (sw[L2DEST] == dest) s += lfo[1] * sm[L2DEPTH]; return s; }

    /* every TICK samples: whatever costs an exp, a log or a square root */
    void control()
    {
        for (int c = 1; c <= 16; ++c)
        {   /* MPE moves glide a hair (controllers send them in steps) */
            const float k = std::min (1.0f, smK * TICK);
            chBendS[c] += (chBend[c] - chBendS[c]) * std::min (1.0f, 2.0f * k);
            chPressS[c] += (chPress[c] - chPressS[c]) * k;
            chSlideS[c] += (chSlide[c] - chSlideS[c]) * k;
        }
        for (int k = 0; k < 2; ++k) lfo[k] += (lfoAt (k) - lfo[k]) * std::min (1.0f, smK * TICK * 4.0f);
        for (int k = 0; k < 4; ++k) { kF[k] = Env::rate (sm[FATT + k], sr); kA[k] = Env::rate (sm[AATT + k], sr); }
        glideK = sm[GLIDE] < 0.001f ? 1.0f : 1.0f - std::exp (-(float) TICK / (0.002f * std::pow (500.0f, sm[GLIDE]) * sr));
        /* WOBBLE (tape wow and flutter) and PITCH STEP (jumps on the chop grid) move every voice */
        wowPh = wrap1 (wowPh + 0.55f * TICK / sr); flPh = wrap1 (flPh + 6.3f * TICK / sr);
        stepPitchS += (stepPitch - stepPitchS) * 0.15f;
        const float lp = lfoOn (toPitch);
        gPitch = bendS + sm[WOBBLE] * (0.3f * std::sin (2.0f * PI * wowPh) + 0.06f * std::sin (2.0f * PI * flPh)) + stepPitchS + 12.0f * lp * std::abs (lp);
        /* the stereo places of the seven saws and of the unison copies */
        static const float sp[7] = { -0.95f, 0.65f, -0.35f, 0.0f, 0.35f, -0.65f, 0.95f }, up3[3] = { 0, -0.9f, 0.9f }, up5[5] = { 0, -0.55f, 0.55f, 0.95f, -0.95f }, ud[5] = { 0, -0.55f, 0.6f, -1.0f, 0.93f };
        const float w = sm[SPREAD];
        for (int j = 0; j < 7; ++j) { sawPanL[j] = std::sqrt (1.0f - sp[j] * w); sawPanR[j] = std::sqrt (1.0f + sp[j] * w); sawInc[j] = 1.0f + SS_OFF[j] * ssDetune (sm[DETUNE]); }
        uniN = sw[UNISON] == 2 ? 5 : sw[UNISON] == 1 ? 3 : 1;
        const float un = 1.0f / std::sqrt (0.6f + 0.4f * (float) uniN), cents = 4.0f * sm[DETUNE] + 34.0f * sm[DETUNE] * sm[DETUNE];
        for (int j = 0; j < uniN; ++j)
        {
            const float p = (uniN == 5 ? up5[j] : uniN == 3 ? up3[j] : 0.0f) * w;
            uniPanL[j] = un * std::sqrt (1.0f - p); uniPanR[j] = un * std::sqrt (1.0f + p); uniDet[j] = std::exp2 (ud[j] * cents / 1200.0f);
        }
        hpG = std::tan (PI * std::min (20.0f * std::exp2 (sm[FMODE] * 9.0f), 0.4f * osr) / osr);
        snapK = std::exp (-(float) 1 / (0.010f * sr));
        for (auto& v : voices) if (v.on) control (v);

        const float rt = 0.4f + 7.5f * sm[HSIZE] * sm[HSIZE], scale = 0.6f + 0.8f * sm[HSIZE];
        float mean = 0;
        for (int k = 0; k < 8; ++k) { fdnG[k] = std::pow (10.0f, -3.0f * fdnLen[k] * scale / sr / rt); mean += fdnG[k] * 0.125f; }
        hallIn = std::sqrt (1.0f - mean * mean);
        hallDamp = 1.0f - std::exp (-2.0f * PI * (9500.0f - 4500.0f * sm[HSIZE]) / sr);
        /* GLUE: 3:1 over -20 dB, a little gain back */
        const float db = 20.0f * std::log10 (std::max (1e-5f, glueEnv)), over = std::max (0.0f, db + 20.0f);
        glueG = std::pow (10.0f, (sm[GLUE] * (5.0f - over * 0.67f)) / 20.0f);
    }
    void control (Voice& v)
    {
        if (v.fresh || (tickCount++ & 7) == 0) v.driftT = rndf (v.rnd) * 2.0f - 1.0f;
        v.drift += (v.driftT - v.drift) * 0.0016f;   /* PROBLEM 6's slow drift (a few cents) */
        const bool mpe = v.ch > 1;
        const float press = chPressS[v.ch], slide = chSlideS[v.ch] - 0.5f, fenv = v.fe.v;
        v.pitch += ((float) v.note - v.pitch) * (v.fresh && sm[GLIDE] < 0.001f ? 1.0f : glideK);
        const float snap = sm[SNAP] * sm[SNAP] * std::exp (-v.age / (0.006f * sr));
        const float base = v.pitch + gPitch + (mpe ? chBendS[v.ch] : 0.0f) + 5.0f * snap;
        const float nA = base + v.drift * 0.06f + sm[PMENV] * std::abs (sm[PMENV]) * fenv * 24.0f;
        const float nB = base + sm[BTUNE] - v.drift * 0.05f + sm[DETUNE] * 0.09f;
        const float hz[2] = { 440.0f * std::exp2 ((nA - 69.0f) / 12.0f), 440.0f * std::exp2 ((nB - 69.0f) / 12.0f) };
        const float steps = (float) (TICK * os), shp = lfoOn (toShape) * 0.5f;
        for (int k = 0; k < 2; ++k)
        {
            const float to = std::min (0.45f, hz[k] / osr);
            if (v.fresh) v.inc[k] = to;
            v.dInc[k] = (to - v.inc[k]) / steps;
            v.hpK[k] = std::exp (-2.0f * PI * hz[k] / osr);                    /* the JP's high-pass at the played pitch */
            const float s = std::clamp (sm[k ? SHAPEB : SHAPE] + shp, 0.0f, 1.0f);
            v.wFrame[k] = s;
            const int o = std::clamp ((int) std::floor (std::log2 (std::max (1.0f, hz[k]) / 27.5f)), 0, Tables::OCT - 1);
            v.wav[k] = &Tables::get().t[Tables::at (std::clamp (sw[TABLE], 0, Tables::BANKS - 1), o, 0)];
            /* FM: brighter with SHAPE and with the filter's envelope, and never past what fits below half the rate */
            v.fmIx[k] = std::min (s * s * 1.5f * (0.3f + 0.7f * fenv), 0.16f * std::max (0.0f, 0.4f * osr / hz[k] - 1.0f) / ratio());
        }
        const float velF = 1.0f - sm[VELO] * (1.0f - v.vel);
        const float oct = sm[CUTOFF] * 10.0f + sm[ENVAMT] * fenv * 6.0f * velF + ((float) v.note - 60.0f) / 12.0f * 0.5f + slide * 4.0f + press * 1.5f + lfoOn (toCutoff) * 3.0f;
        v.hz = std::clamp (20.0f * std::exp2 (oct), 15.0f, std::min (21000.0f, 0.42f * osr));
        const float g = sw[FILTER] == 3 ? std::tan (PI * v.hz / osr) : 1.0f - std::exp (-2.0f * PI * v.hz / osr);
        if (v.fresh) v.g = g;
        v.dG = (g - v.g) / steps;
        const float p = std::clamp (v.pan * sm[SPREAD] * 0.35f + lfoOn (toPan) * 0.9f, -0.95f, 0.95f), vol = 1.0f - std::abs (volDepth()) * (0.5f - 0.5f * lfoVol());
        v.gl = std::sqrt (1.0f - p) * vol; v.gr = std::sqrt (1.0f + p) * vol;
        v.fresh = false;
    }
    uint32_t tickCount = 0;
    float volDepth() const { return std::min (1.0f, (sw[L1DEST] == toVolume ? sm[L1DEPTH] : 0.0f) + (sw[L2DEST] == toVolume ? sm[L2DEPTH] : 0.0f)); }
    float lfoVol() const { return sw[L1DEST] == toVolume ? lfo[0] : lfo[1]; }
    float ratio() const { static const float r[8] = { 0.5f, 1, 2, 3, 4, 1.41f, 3.5f, 7 }; return r[std::clamp (sw[RATIO], 0, 7)]; }

    /* one voice, one sample of the song (os samples of its own), added to out */
    void voice (Voice& v, float (&out)[2][2])
    {
        v.age += 1.0f;
        v.fe.tick (kF, sm[FSUS]);
        const float aenv = v.ae.tick (kA, sm[ASUS]);
        if (v.ae.stage == 0) { v.on = false; return; }
        v.snapE = v.age < 2.0f ? 1.0f : v.snapE * snapK;
        const float amp = aenv * (1.0f - sm[VELO] * (1.0f - v.vel)) * (1.0f + 0.3f * chPressS[v.ch]) * (1.0f + 1.4f * sm[SNAP] * v.snapE);
        const float mix = std::clamp (sm[MIX] + 0.5f * lfoOn (toMix), 0.0f, 1.0f), pmo = sm[PMOSC] * std::abs (sm[PMOSC]) * 3.0f;
        const float warp = std::clamp (sm[WARP] + lfoOn (toWarp), 0.0f, 1.0f);
        for (int k = 0; k < os; ++k)
        {
            v.inc[0] += v.dInc[0]; v.inc[1] += v.dInc[1]; v.g += v.dG;
            float al = 0, ar = 0, bl = 0, br = 0;
            if (mix > 0.0005f || pmo != 0.0f) osc (sw[OSCB], v, 1, v.inc[1], warp, bl, br);
            osc (sw[OSCA], v, 0, v.inc[0] * std::max (0.0f, 1.0f + pmo * 0.5f * (bl + br)), warp, al, ar);   /* POLY MOD: OSC B bends OSC A */
            float l = al + (bl - al) * mix, r = ar + (br - ar) * mix;
            if (sm[NOISE] > 1e-4f) { const float q = sm[NOISE] * 0.5f; l += (rndf (v.rnd) - 0.5f) * q; r += (rndf (v.rnd) - 0.5f) * q; }
            l = filter (sw[FILTER], v, v.f[0], l); r = filter (sw[FILTER], v, v.f[1], r);
            if (sm[SUB] > 1e-4f)
            {   /* SUB: round and in the middle, past the filter */
                v.phS = wrap1 (v.phS + v.inc[0] * (v.subSame ? 1.0f : 0.5f));
                const float s = sinP (v.phS), b = s * (1.0f + 0.15f * (1.0f - s * s)) * 0.75f * sm[SUB];
                l += b; r += b;
            }
            out[k][0] += l * amp * v.gl; out[k][1] += r * amp * v.gr;
        }
    }

    void osc (int eng, Voice& v, int which, float dt, float warp, float& l, float& r)
    {
        dt = std::min (0.45f, dt);
        float* ph = v.ph[which];
        const float shape = v.wFrame[which];
        switch (eng)
        {
            case 1:
            {   /* SUPERSAW (YR-1998), its seven saws from left to right */
                const float c = -0.55366f * shape + 0.99785f, s = -0.73764f * shape * shape + 1.2841f * shape + 0.044372f;
                float a[2] {};
                for (int j = 0; j < 7; ++j)
                {
                    const float inc = dt * sawInc[j];
                    const float y = (2.0f * ph[j] - 1.0f - blep (ph[j], inc)) * (j == 3 ? c : s);
                    a[0] += y * sawPanL[j]; a[1] += y * sawPanR[j];
                    ph[j] += inc; if (ph[j] >= 1.0f) ph[j] -= 1.0f;
                }
                for (int q = 0; q < 2; ++q) { const float y = v.hpK[which] * (v.hpY[which][q] + a[q] - v.hpX[which][q]); v.hpX[which][q] = a[q]; v.hpY[which][q] = y; a[q] = y * 0.42f; }
                l = a[0]; r = a[1];
                return;
            }
            case 3:
            {   /* COWBELL: two squares a fifth-and-a-bit apart (the 808's 540/800 Hz), through a band-pass: the Memphis bell */
                float sum = 0;
                for (int k = 0; k < 2; ++k)
                {
                    const float d = std::min (0.45f, dt * (k ? 1.48f : 1.0f)), p = ph[k];
                    sum += ((p < 0.5f ? 1.0f : -1.0f) + blep (p, d) - blep (wrap1 (p + 0.5f), d)) * 0.5f;
                    ph[k] = wrap1 (ph[k] + d);
                }
                const float w = PI * std::min (0.3f, dt * 2.4f), w2 = w * w, g = w * (1.0f + w2 * (0.33333f + w2 * (0.13333f + w2 * 0.07f))), k = 0.6f;
                auto& st = v.cb[which];
                const float a1 = 1.0f / (1.0f + g * (g + k)), a2 = g * a1, v3 = sum - st[1], v1 = a1 * st[0] + a2 * v3, v2 = st[1] + g * v1;
                st[0] = 2.0f * v1 - st[0]; st[1] = 2.0f * v2 - st[1];
                l = r = (v1 * 1.6f + sum * 0.25f) * (0.7f + 0.3f * shape);
                return;
            }
            case 4:
            {   /* LOG DRUM (Amapiano): a sine that drops an octave into the note, a wooden knock on top, a little push */
                const float pe = v.age < 0.4f * sr ? std::exp (-v.age / (0.035f * sr)) : 0.0f, kn = v.age < 0.15f * sr ? std::exp (-v.age / (0.012f * sr)) : 0.0f;
                const float d = std::min (0.45f, dt * (1.0f + (1.0f + sm[DETUNE]) * pe));
                const float body = std::sin (2.0f * PI * ph[0]), knock = std::sin (2.0f * PI * ph[1]) * kn * (0.3f + 0.4f * shape);
                l = r = tanhF ((body + knock) * (1.2f + 1.5f * shape)) * 0.8f;
                ph[0] = wrap1 (ph[0] + d); ph[1] = wrap1 (ph[1] + std::min (0.45f, d * 2.76f));
                return;
            }
            default: break;
        }
        /* ANALOG, WAVE and FM: one to five copies, spread by UNISON */
        const float rat = ratio();
        for (int j = 0; j < uniN; ++j)
        {
            const float d = std::min (0.45f, dt * uniDet[j]), p = ph[j];
            float o;
            if (eng == 2)
            {   /* WAVE: SHAPE runs through the bank, WARP bends the phase */
                float q = p;
                if (warp > 0.001f) { const float b = 0.5f + 0.44f * warp; q = p < b ? p * 0.5f / b : 0.5f + (p - b) * 0.5f / (1.0f - b); }
                o = Tables::get().read (v.wav[which], shape, std::min (q, 0.999999f)) * 0.8f;
            }
            else if (eng == 5)
            {   /* FM: one sine bends the other, WARP feeds the first one back into itself */
                float& m = v.pm[which][j]; float& fb = v.fbk[which][j];
                const float y = sinP (m + fb * warp * 0.22f);
                fb = 0.5f * (fb + y);
                m = wrap1 (m + std::min (0.45f, d * rat));
                o = sinP (p + y * v.fmIx[which]) * 0.72f;
            }
            else
            {   /* ANALOG (PROBLEM 6's VCO): triangle > saw > square > narrow pulse */
                const float pw = shape < 2.0f / 3.0f ? 0.5f : 0.5f - 0.44f * (shape - 2.0f / 3.0f) * 3.0f;
                float saw = 2.0f * p - 1.0f - blep (p, d);
                saw -= 0.07f * (saw * saw - 0.3333f);
                float q = p + 1.0f - pw; q -= std::floor (q);
                const float sq = (p < pw ? 1.0f : -1.0f) + blep (p, d) - blep (q, d) - (2.0f * pw - 1.0f);
                if (shape < 1.0f / 3.0f)
                {
                    float h = p + 0.5f; h -= std::floor (h);
                    const float tri = 1.0f - 4.0f * std::abs (p - 0.5f) + 4.0f * d * (blamp (p, d) - blamp (h, d)), k = shape * 3.0f;
                    o = tri * (1.0f - k) + saw * k;
                }
                else { const float k = std::min (1.0f, (shape - 1.0f / 3.0f) * 3.0f); o = saw * (1.0f - k) + sq * k * 0.85f; }
                o *= 0.7f;
            }
            l += o * uniPanL[j]; r += o * uniPanR[j];
            ph[j] += d; if (ph[j] >= 1.0f) ph[j] -= 1.0f;
        }
    }

    float filter (int type, const Voice& v, Voice::Filt& f, float x)
    {
        const float res = sm[RESO], drive = sm[FDRIVE], mode = sm[FMODE], g = v.g;
        x *= 1.0f + drive * 3.0f;
        switch (type)
        {
            case 1:
            {   /* KONSEQUENT 73: MULTIDRIVE pushes the ladder and the stage after it; resonance shaped by the cutoff
                   (whistles in the mids, not down low) */
                const float md = std::max (drive, mode), lo = std::min (10.0f, 10.0f * (v.hz - 20.0f) / (v.hz + 2000.0f));   /* (near enough to its log curve) */
                x *= 1.0f + 0.414f * md;
                const float m = lo < 7.5f ? 0.8f + 0.4f * lo / 7.5f : 1.2f - 0.3f * std::min (1.0f, (lo - 7.5f) / 1.9f);
                const float y = ladder (f, x, g, std::min (1.05f, res * m)), gd = 1.0f + md * md * 3.0f;
                return tanhF (y * gd) / std::sqrt (gd) * 1.3f;
            }
            case 2:
            {   /* PROBLEM 6: a cleaner 4-pole (keeps its bass with resonance) and the 2-pole high-pass, set by F.MODE */
                const float in = x - res * 3.9f * (f.y[3] - 0.5f * x);
                f.y[0] += g * (tanhF (in * 0.7f) / 0.7f - f.y[0]);
                f.y[1] += g * (f.y[0] - f.y[1]); f.y[2] += g * (f.y[1] - f.y[2]); f.y[3] += g * (f.y[2] - f.y[3]);
                float y = f.y[3] * (1.0f + 0.5f * res);
                if (mode > 0.001f)
                {
                    const float gh = hpG;
                    const float a1 = 1.0f / (1.0f + gh * (gh + 1.414f)), a2 = gh * a1, a3 = gh * a2;
                    const float v3 = y - f.h2, v1 = a1 * f.h1 + a2 * v3, v2 = f.h2 + a2 * f.h1 + a3 * v3;
                    f.h1 = 2.0f * v1 - f.h1; f.h2 = 2.0f * v2 - f.h2;
                    y = y - 1.414f * v1 - v2;
                }
                return y;
            }
            case 3:
            {   /* OBERBUERGERMEISTER: the SEM's 2-pole state-variable (OTAs that bend, diodes that tame the peak); F.MODE sweeps LP > notch > HP */
                const float k = 2.0f - 1.95f * res;
                const float u = (x - k * f.s1 - f.s2) * 0.38f;
                const float sl = std::abs (u) < 1e-6f ? 1.0f : tanhF (u + 0.12f * u * u) / u;
                const float b = f.s1 * 0.3f, kk = k + 0.25f * b * b / (1.0f + b * b), gg = g * sl;
                const float a1 = 1.0f / (1.0f + gg * (gg + kk)), a2 = gg * a1;
                const float v3 = x - f.s2, v1 = a1 * f.s1 + a2 * v3, v2 = f.s2 + gg * v1;
                f.s1 = std::clamp (2.0f * v1 - f.s1, -5.0f, 5.0f); f.s2 = std::clamp (2.0f * v2 - f.s2, -5.0f, 5.0f);
                const float lp = v2, hp = x - kk * v1 - v2, m = mode * 2.0f;
                return m < 1.0f ? lp + hp * m : lp * (2.0f - m) + hp;          /* LP > notch > HP */
            }
            default: return ladder (f, x, g, res, mode);   /* CRUISE: the transistor ladder; F.MODE blends it over to its high-pass */
        }
    }
    static float ladder (Voice::Filt& f, float x, float g, float k, float hp = 0.0f)
    {   /* four tanh stages, the feedback averaged over a sample */
        const float fb = 0.5f * (f.y[3] + f.fb);
        f.fb = f.y[3];
        const float u = tanhF (x * (1.0f + 2.0f * k) - 4.0f * k * fb);
        f.y[0] += g * (u - f.ty[0]);       f.ty[0] = tanhF (f.y[0]);
        f.y[1] += g * (f.ty[0] - f.ty[1]); f.ty[1] = tanhF (f.y[1]);
        f.y[2] += g * (f.ty[1] - f.ty[2]); f.ty[2] = tanhF (f.y[2]);
        f.y[3] += g * (f.ty[2] - f.ty[3]); f.ty[3] = tanhF (f.y[3]);
        const float lp = f.y[3] * (1.0f + 0.6f * k);
        if (hp <= 0.0f) return lp;
        return lp + hp * (u - 4.0f * f.y[0] + 6.0f * f.y[1] - 4.0f * f.y[2] + f.y[3] - lp);
    }

    void grid (float beat, int rate)
    {
        static const float per[4] = { 2.0f, 4.0f, 8.0f, 6.0f };   /* steps per beat: 1/8, 1/16, 1/32, triplet 1/16 */
        const double sb = songBeat.load (std::memory_order_relaxed), q = per[std::clamp (rate, 0, 3)];
        gridPos += 1.0 / beat;
        if (sb >= 0.0 && std::abs (gridPos - sb) > 0.25) gridPos = sb;   /* the song jumped: follow it */
        const double at = gridPos * q;
        const int st = (int) std::floor (at);
        newStep = st != step; step = st;
        stepLen = beat / (float) q;
        stepFrac = (float) (at - std::floor (at));
        if (newStep && quiet == 0)
        {
            uint32_t rs = (uint32_t) ((uint32_t) step * 2654435761u) ^ 0x5bd1e995u; if (rs == 0) rs = 1;
            const float r1 = rndf (rs), r2 = rndf (rs), r3 = rndf (rs);
            static const float jumps[4] = { 12, -12, 7, 12 };                 /* octaves and the fifth: never out of the key's way */
            stepPitch = r1 < sm[PSTEP] ? jumps[(int) (r2 * 3.99f)] : 0.0f;
            /* GLITCH: this step repeats a short piece of the last one, stuttering */
            if (r3 < sm[GLITCH] * 0.7f) { glActive = 1; static const float lens[3] = { 0.5f, 0.25f, 0.125f }; glLen = std::max (64, (int) (stepLen * lens[(int) (r2 * 2.99f)])); glRead = 0; const int N = (int) glBuf[0].size(); glStart = ((glW - (int) stepLen) % N + N) % N; }
            else glActive = 0;
            vowel = (vowel + 1 + (int) (r1 * 3.0f)) % 5;
        }
    }

    /* CLIPPER and DRIVE, at the voices' rate */
    void bends (float& l, float& r)
    {
        float io[2] = { l, r };
        if (sm[CLIP] > 1e-4f)
        {   /* CLIPPER: the hard 808 clip */
            const float g = 1.0f + sm[CLIP] * 10.0f, m = std::min (1.0f, sm[CLIP] * 4.0f);
            for (int c = 0; c < 2; ++c) io[c] += (clipA[c].clip (io[c] * g, 0.55f) * 1.1f - io[c]) * m;
        }
        if (sm[DRIVE] > 1e-4f)
        {   /* DRIVE (DRECKSCHLEUDER-style): tape-ish, a little lopsided, darker as it is pushed; below 90 Hz it only leans in */
            const float d = sm[DRIVE], g = 1.0f + d * 9.0f, m = std::min (1.0f, d * 3.0f), bias = 0.1f * d, lo = 2.0f * PI * 90.0f / osr, lpA = drvK (d);
            for (int c = 0; c < 2; ++c)
            {
                drvLo[c] += (io[c] - drvLo[c]) * lo;
                const float low = drvB[c].tanh_ (drvLo[c] * (1.0f + d)) / (1.0f + 0.4f * d);
                const float y = (drvA[c].tanh_ ((io[c] - drvLo[c]) * g + bias) - tanhF (bias)) / std::sqrt (g) * 1.45f;
                drvLp[c] += (y - drvLp[c]) * lpA;
                io[c] += (low + drvLp[c] - io[c]) * m;
            }
        }
        l = io[0]; r = io[1];
    }
    float drvK (float d) const { const float w = 2.0f * PI * (18000.0f - 9000.0f * d) / osr; return w / (1.0f + w); }

    /* the PHONK / LO-FI / CHOP pieces */
    void post (float& l, float& r)
    {
        /* FORMANT: two vowel resonances; on the chop grid it talks (a, e, i, o, u) */
        if (sm[FORMANT] > 1e-4f)
        {
            static const float F1[5] = { 730, 530, 270, 570, 300 }, F2[5] = { 1090, 1840, 2290, 840, 870 };
            const float target = sm[CHOP] > 0.01f ? (float) vowel : sm[FORMANT] * 4.0f;
            vowelS += (target - vowelS) * 0.002f;
            const int a = std::clamp ((int) vowelS, 0, 3); const float f = std::clamp (vowelS - (float) a, 0.0f, 1.0f);
            const float f1 = F1[a] + f * (F1[a + 1] - F1[a]), f2 = F2[a] + f * (F2[a + 1] - F2[a]);
            float io[2] = { l, r };
            for (int c = 0; c < 2; ++c)
            {
                float y = 0;
                for (int k = 0; k < 2; ++k)
                {
                    const float g = std::tan (PI * std::min (0.45f * sr, k ? f2 : f1) / sr), kq = 0.18f;
                    const float a1 = 1.0f / (1.0f + g * (g + kq)), a2 = g * a1;
                    float& s1 = fz[k * 2][c]; float& s2 = fz[k * 2 + 1][c];
                    const float v3 = io[c] - s2, v1 = a1 * s1 + a2 * v3, v2 = s2 + g * v1;
                    s1 = 2.0f * v1 - s1; s2 = 2.0f * v2 - s2;
                    y += v1 * (k ? 0.6f : 1.0f) * kq * 4.0f;
                }
                io[c] += (y * 1.4f - io[c]) * std::min (1.0f, sm[FORMANT] * 2.5f);
            }
            l = io[0]; r = io[1];
        }
        /* CHOP: the 16-step gate, soft edges */
        {
            const int s16 = ((step % 16) + 16) % 16;
            const bool open = ((chopPattern.load() >> (15 - s16)) & 1) != 0 && stepFrac < 0.72f;
            chopG += ((open ? 1.0f : 0.0f) - chopG) * 0.012f;
            const float g = 1.0f + sm[CHOP] * (chopG - 1.0f);
            l *= g; r *= g;
        }
        /* GLITCH: stutters (from what just played) */
        {
            const int N = (int) glBuf[0].size();
            glBuf[0][(size_t) glW] = l; glBuf[1][(size_t) glW] = r;
            glMix += ((glActive ? 1.0f : 0.0f) - glMix) * 0.01f;
            if (glMix > 1e-4f)
            {
                const int p = (glStart + glRead) % N;
                const float w = std::min (1.0f, std::min ((float) glRead, (float) (glLen - glRead)) / 48.0f);
                l += (glBuf[0][(size_t) p] * w - l) * glMix; r += (glBuf[1][(size_t) p] * w - r) * glMix;
                if (++glRead >= glLen) glRead = 0;
            }
            glW = (glW + 1) % N;
        }
        /* CRUSH: fewer bits, lower rate */
        if (sm[CRUSH] > 1e-4f)
        {
            const float c = sm[CRUSH], q = std::exp2 (12.0f - c * 8.5f);
            if ((crushPh += 1.0f / (1.0f + c * 15.0f)) >= 1.0f) { crushPh -= 1.0f; crushL = std::round (l * q) / q; crushR = std::round (r * q) / q; }
            const float m = std::min (1.0f, c * 3.0f);
            l += (crushL - l) * m; r += (crushR - r) * m;
        }
        /* HAZE: VHS - the top goes soft, a little hiss while it plays */
        if (sm[HAZE] > 1e-4f)
        {
            const float a = 1.0f - std::exp (-2.0f * PI * (18000.0f - 14500.0f * sm[HAZE]) / sr);
            hazeLp[0] += (l - hazeLp[0]) * a; hazeLp[1] += (r - hazeLp[1]) * a;
            const float act = std::min (1.0f, (std::abs (l) + std::abs (r)) * 20.0f);
            uint32_t& s = hiss; s ^= s << 13; s ^= s >> 17; s ^= s << 5;
            const float n = ((float) (s >> 8) / 16777216.0f - 0.5f) * 0.006f * sm[HAZE] * act;
            l = hazeLp[0] + n; r = hazeLp[1] - n;
        }
    }
    static float tap (const std::vector<float>& b, int w, float back)
    {
        const int N = (int) b.size();
        float p = (float) w - back; while (p < 0) p += (float) N;
        const int a = (int) p % N, c = a + 1 == N ? 0 : a + 1; const float f = p - std::floor (p);
        return b[(size_t) a] * (1 - f) + b[(size_t) c] * f;
    }
    void fx (float& l, float& r, float beat, float dLen)
    {
        (void) beat;
        /* CHORUS (YR-1998-style ensemble): three voices a side; the lows stay where they are */
        {
            const int N = (int) chL.size();
            const float hp = 2.0f * PI * 160.0f / sr, c = sm[CHORUS];
            chHp[0] += (l - chHp[0]) * hp; chHp[1] += (r - chHp[1]) * hp;
            chL[(size_t) chW] = l - chHp[0]; chR[(size_t) chW] = r - chHp[1];
            chPh = wrap1 (chPh + 0.42f / sr);
            if (c > 1e-4f)
            {
                float wl = 0, wr = 0;
                for (int k = 0; k < 3; ++k)
                {
                    const float a = chPh + (float) k / 3.0f, m = sinF (a), q = sinF (a * 1.0f + 0.25f);
                    wl += tap (k == 1 ? chR : chL, chW, (6.5f + 1.9f * (float) k + 2.3f * m) * 0.001f * sr);
                    wr += tap (k == 1 ? chL : chR, chW, (7.3f + 1.7f * (float) k + 2.3f * q) * 0.001f * sr);
                }
                l = l * (1.0f - 0.25f * c) + wl * 0.42f * c; r = r * (1.0f - 0.25f * c) + wr * 0.42f * c;
            }
            chW = (chW + 1) % N;
        }
        /* DELAY (CRUISE-style): ping-pong in time, each repeat darker and thinner */
        {
            const int N = (int) dlL.size(), rp = ((dlW - (int) dLen) % N + N) % N;
            const float el = dlL[(size_t) rp], er = dlR[(size_t) rp], a = 2.0f * PI * 4500.0f / sr, a2 = a / (1.0f + a), hp = 2.0f * PI * 180.0f / sr, d = sm[DELAY];
            dlLp[0] += (er - dlLp[0]) * a2; dlLp[1] += (el - dlLp[1]) * a2;
            dlHp[0] += (dlLp[0] - dlHp[0]) * hp; dlHp[1] += (dlLp[1] - dlHp[1]) * hp;
            const float fb = 0.25f + 0.4f * d;
            dlL[(size_t) dlW] = (l + r) * 0.5f * d + (dlLp[0] - dlHp[0]) * fb;
            dlR[(size_t) dlW] = (dlLp[1] - dlHp[1]) * fb;
            dlW = (dlW + 1) % N;
            l += el * d; r += er * d;
        }
        hall (l, r);
        /* PUMP: ducks on every beat and breathes back */
        {
            beatPh = (float) (gridPos - std::floor (gridPos));
            const float shapeP = std::min (1.0f, beatPh * 2.2f);
            const float tgt = 1.0f - sm[PUMP] * 0.9f * (1.0f - shapeP * shapeP * (3.0f - 2.0f * shapeP));
            pumpG += (tgt - pumpG) * 0.02f;
            l *= pumpG; r *= pumpG;
        }
    }
    static float sinF (float turns) { const float x = turns - std::floor (turns), y = x < 0.5f ? 16.0f * x * (0.5f - x) : -16.0f * (x - 0.5f) * (1.0f - x); return 0.775f * y + 0.225f * y * std::abs (y); }
    /* HALL (TIMEZONE-style): a short wait, four diffusers a side, eight moving lines in a Hadamard mix, damped */
    void hall (float& l, float& r)
    {
        const float h = sm[HALL], hp = 2.0f * PI * 170.0f / sr;
        hallHp[0] += (l - hallHp[0]) * hp; hallHp[1] += (r - hallHp[1]) * hp;
        float in[2] = { (l - hallHp[0]) * h, (r - hallHp[1]) * h };
        /* SHIMMER: the hall's own sound, an octave up, back into it */
        float sh = 0;
        {
            const int N = (int) shBuf.size(), Wn = 2048;
            shBuf[(size_t) shW] = shimOut; shW = (shW + 1) % N;
            if (sm[SHIMMER] > 1e-4f)
            {
                shPh += 1.0f; if (shPh >= (float) Wn) shPh -= (float) Wn;
                for (int k = 0; k < 2; ++k)
                {
                    float q = shPh + (float) k * Wn * 0.5f; if (q >= (float) Wn) q -= (float) Wn;
                    const float w = sinF (0.5f * q / (float) Wn);               /* reads twice as fast: an octave up */
                    sh += tap (shBuf, shW, (float) Wn - q + 2.0f) * w * w;
                }
                sh = tanhF (sh) * sm[SHIMMER] * 0.6f;
            }
        }
        for (int c = 0; c < 2; ++c)
        {
            auto& p = preD[c]; const float y = p[(size_t) preW]; p[(size_t) preW] = in[c] + sh; in[c] = y;
            for (int k = 0; k < 4; ++k)
            {
                auto& b = dif[c][k]; int& w = difW[c][k];
                const float z = b[(size_t) w], g = k < 2 ? 0.7f : 0.6f, u = in[c] - g * z;
                b[(size_t) w] = u; in[c] = z + g * u; w = w + 1 == (int) b.size() ? 0 : w + 1;
            }
        }
        preW = preW + 1 == (int) preD[0].size() ? 0 : preW + 1;
        fdPh = wrap1 (fdPh + 0.27f / sr);
        float o[8], x[8]; const float scale = 0.6f + 0.8f * sm[HSIZE];
        for (int k = 0; k < 8; ++k)
        {
            o[k] = tap (fdn[k], fdWk[k], fdnLen[k] * scale + 10.0f + 9.0f * sinF (fdPh + (float) k * 0.125f));
            fdnLp[k] += (o[k] - fdnLp[k]) * hallDamp;
            x[k] = fdnLp[k] * fdnG[k];
        }
        for (int s = 1; s < 8; s <<= 1) for (int i = 0; i < 8; i += 2 * s) for (int j = i; j < i + s; ++j) { const float a = x[j], b = x[j + s]; x[j] = a + b; x[j + s] = a - b; }
        for (int k = 0; k < 8; ++k)
        {
            fdn[k][(size_t) fdWk[k]] = x[k] * 0.35355339f + in[k & 1] * hallIn * ((k & 2) ? -0.5f : 0.5f);
            fdWk[k] = fdWk[k] + 1 == (int) fdn[k].size() ? 0 : fdWk[k] + 1;
        }
        const float wl = o[0] + o[2] - o[4] + o[6], wr = o[1] - o[3] + o[5] + o[7];
        shimOut = (wl + wr) * 0.35f;
        l += wl * 0.95f; r += wr * 0.95f;
    }
    /* the finish: BODY and AIR, GLUE, the lows in the middle, VOLUME, and a limiter that only works when it must */
    void finish (float& l, float& r)
    {
        const float kB = 2.0f * PI * 130.0f / sr, a = 2.0f * PI * 7000.0f / sr, kA = a / (1.0f + a);
        const float gB = sm[BODY] >= 0 ? sm[BODY] * 1.0f : sm[BODY] * 0.75f, gA = sm[AIR] >= 0 ? sm[AIR] * 1.3f : sm[AIR] * 0.8f;
        bodyLp[0] += (l - bodyLp[0]) * kB; bodyLp[1] += (r - bodyLp[1]) * kB;
        airLp[0] += (l - airLp[0]) * kA; airLp[1] += (r - airLp[1]) * kA;
        l += gB * bodyLp[0] + gA * (l - airLp[0]); r += gB * bodyLp[1] + gA * (r - airLp[1]);
        const float pk = std::max (std::abs (l), std::abs (r));
        glueEnv += (pk - glueEnv) * (pk > glueEnv ? 1.0f / (0.008f * sr) : 1.0f / (0.14f * sr));
        glueS += (glueG - glueS) * (4.0f * smK);
        l *= glueS; r *= glueS;
        const float m = 0.5f * (l + r); float s = 0.5f * (l - r);
        const float kS = 2.0f * PI * 120.0f / sr;
        side[0] += (s - side[0]) * kS; s -= side[0]; side[1] += (s - side[1]) * kS; s -= side[1];
        const float vol = sm[VOLUME] * sm[VOLUME] * 0.72f;
        l = (m + s) * vol; r = (m - s) * vol;
        /* the limiter looks 64 samples ahead, -3 dBFS */
        constexpr int LA = 64; constexpr float top = 0.708f;
        const float p2 = std::max (std::abs (l), std::abs (r)), need = p2 > top ? top / p2 : 1.0f;
        if (need < limHold) { limHold = need; limN = LA; } else if (limN > 0) --limN; else limHold += (1.0f - limHold) * (1.0f / (0.08f * sr));
        limG += (limHold - limG) * (limHold < limG ? 0.075f : 0.02f);
        limBuf[0][limW] = l; limBuf[1][limW] = r;
        const int rd = (limW - LA) & 127; limW = (limW + 1) & 127;
        l = std::clamp (limBuf[0][rd] * limG, -top, top); r = std::clamp (limBuf[1][rd] * limG, -top, top);
    }
    float glueS = 1;
};
} // namespace fouram
