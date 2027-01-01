/* 4AM without the engine: every oscillator engine through every filter plays, stays finite and sane, dies away after
   the release; knobs turned fast never click; and it is cheap enough to play eight voices. */
#define _GLIBCXX_ASSERTIONS 1   /* (Linux: a place outside of a buffer stops the test) */
#include "../src/FourAmDsp.h"
#include "../src/FourAmFirst.h"
#include <memory>
#include <cstdio>
#include <chrono>
#include <vector>
#include <string>
static int fails = 0;
#define CHECK(c, msg) do { if (! (c)) { std::printf ("FAIL: %s\n", msg); ++fails; } } while (0)
using namespace fouram;

static void wav (const char* path, const std::vector<float>& l, const std::vector<float>& r, int sr)
{
    FILE* f = std::fopen (path, "wb"); if (! f) return;
    const int n = (int) l.size(), bytes = n * 4;
    auto w32 = [&] (int v) { std::fwrite (&v, 4, 1, f); }; auto w16 = [&] (short v) { std::fwrite (&v, 2, 1, f); };
    std::fwrite ("RIFF", 1, 4, f); w32 (36 + bytes); std::fwrite ("WAVEfmt ", 1, 8, f); w32 (16); w16 (1); w16 (2); w32 (sr); w32 (sr * 4); w16 (4); w16 (16);
    std::fwrite ("data", 1, 4, f); w32 (bytes);
    for (int i = 0; i < n; ++i) { short a = (short) (std::max (-1.0f, std::min (1.0f, l[i])) * 32767), b = (short) (std::max (-1.0f, std::min (1.0f, r[i])) * 32767); w16 (a); w16 (b); }
    std::fclose (f);
}

int main()
{
    const int sr = 48000, B = 256;
    std::vector<float> l (B), r (B), demoL, demoR;
    const bool demo = std::getenv ("FOURAM_DEMO") != nullptr;
    for (int ea = 0; ea < 5; ++ea)
        for (int fl = 0; fl < 4; ++fl)
        {
            Engine e; e.prepare (sr);
            e.par[OSCA] = (float) ea; e.par[FILTER] = (float) fl; e.par[RESO] = 0.5f;
            if (fl == 3) { e.par[VMODE] = 1; e.par[GLIDE] = 0.3f; e.par[SHIMMER] = 0.6f; e.par[HAZE] = 0.5f; e.par[CHOP] = 0.8f; e.par[GLITCH] = 0.7f; e.par[PSTEP] = 0.5f; e.par[FORMANT] = 0.5f; e.par[CRUSH] = 0.4f; e.par[CLIP] = 0.5f; e.par[WOBBLE] = 0.6f; }   /* everything new at once */
            double peak = 0, tail = 0; bool fin = true;
            for (int b = 0; b < 600; ++b)
            {
                if (b == 5) for (int k : { 48, 55, 60, 63, 67 }) e.noteOn (k, 0.9f);
                if (b == 200) for (int k : { 48, 55, 60, 63, 67 }) e.noteOff (k);
                e.process (l.data(), r.data(), B);
                for (int i = 0; i < B; ++i)
                {
                    fin = fin && std::isfinite (l[i]) && std::isfinite (r[i]);
                    if (b < 300) peak = std::max (peak, (double) std::max (std::abs (l[i]), std::abs (r[i])));
                    if (b > 560) tail = std::max (tail, (double) std::abs (l[i]));
                    if (demo && b < 330) { demoL.push_back (l[i]); demoR.push_back (r[i]); }
                }
            }
            std::printf ("%-8s > %-8s peak %.2f tail %.4f\n", choiceName (OSCA, ea), choiceName (FILTER, fl), peak, tail);
            CHECK (fin, "finite");
            CHECK (peak > 0.05 && peak < 1.5, "a sane level");
            CHECK (tail < 0.01, "dies away after the release (hall included)");
        }
    /* knobs turned fast: every continuous knob between its ends on every block, against it standing still */
    for (int p = 0; p < NPAR; ++p)
    {
        if (info (p).choices > 0 || p == BTUNE || p == PMOSC || p == PMENV || p == GLIDE || p == WOBBLE || p == PSTEP || p == GLITCH || p == CHOP) continue;   /* pitch moves and rhythm pieces move by design */   /* switches jump; pitch moves are pitch */
        auto rough = [&] (bool move, bool atHi = false) {
            Engine e; e.prepare (sr); e.par[OSCA] = 0; e.par[OSCB] = 0; e.par[SHAPE] = 0.0f; e.par[DETUNE] = 0; e.par[MIX] = 0;
            e.par[CHORUS] = 0; e.par[HALL] = 0; e.par[DELAY] = 0; e.par[DRIVE] = 0;
            float y1 = 0, y2 = 0, worst = 0;
            e.noteOn (57, 1.0f);
            for (int b = 0; b < 300; ++b)
            {
                e.par[p] = move ? ((b & 1) ? info (p).hi : info (p).lo) : (atHi ? info (p).hi : info (p).lo);
                e.process (l.data(), r.data(), B);
                for (int i = 0; i < B; ++i) { if (b > 40) worst = std::max (worst, std::abs (l[i] - 2 * y1 + y2)); y2 = y1; y1 = l[i]; }
            }
            return worst;
        };
        const float still = std::max ({ rough (false), rough (false, true), 0.002f }), moving = rough (true);   /* (a distortion at full is rough by itself) */
        if (moving > still * 4.0f + 0.01f) std::printf ("knob %s clicks: %.4f vs %.4f\n", info (p).name, moving, still);
        CHECK (moving <= still * 4.0f + 0.01f, "turning a knob fast does not click");
    }
    /* MPE: each note bends on its own channel; pressure and slide stay sane */
    {
        Engine e; e.prepare (sr); e.par[OSCA] = 0; e.par[OSCB] = 0; e.par[HALL] = 0; e.par[DELAY] = 0; e.par[CHORUS] = 0;
        e.noteOn (60, 0.8f, 2); e.noteOn (64, 0.8f, 3);
        bool fin = true; double pk = 0;
        for (int b = 0; b < 200; ++b)
        {
            e.channelBend (2, (float) (b % 40) - 20.0f); e.channelPressure (3, (b % 10) / 10.0f); e.channelSlide (2, (b % 7) / 7.0f);
            e.process (l.data(), r.data(), B);
            for (int i = 0; i < B; ++i) { fin = fin && std::isfinite (l[i]); pk = std::max (pk, (double) std::abs (l[i])); }
        }
        CHECK (fin && pk < 1.5 && pk > 0.02, "MPE: bend, pressure and slide per note");
    }
    /* MPE: a bend that comes before its note is there from the start (a semitone up: the same as the next key) */
    {
        auto crossings = [&] (int note, float before) {
            Engine e; e.prepare (sr); e.par[OSCA] = 0; e.par[OSCB] = 0; e.par[MIX] = 0; e.par[DETUNE] = 0; e.par[HALL] = 0; e.par[DELAY] = 0; e.par[CHORUS] = 0; e.par[CUTOFF] = 0.35f; e.par[RESO] = 0; e.par[ENVAMT] = 0;
            e.channelBend (2, before); e.noteOn (note, 0.8f, 2);
            int c = 0; float last = 0;
            for (int b = 0; b < 400; ++b) { e.process (l.data(), r.data(), B); for (int i = 0; i < B; ++i) { c += last < 0 && l[i] >= 0; last = l[i]; } }
            return c; };
        const int plain = crossings (60, 0), bent = crossings (60, 12), octave = crossings (72, 0);
        std::printf ("MPE bend before the note: %d, bent %d, an octave up %d\n", plain, bent, octave);
        CHECK (std::abs (bent - octave) <= 3 && bent > plain * 3 / 2, "MPE: a bend sent before the note counts");
    }
    /* the presets: each plays at a sane level and dies away; FOURAM_PRESETS=<file.wav> renders them */
    {
        std::vector<float> pl, pr;
        for (auto& p : factoryPresets())
        {
            Engine e; e.prepare (sr); e.bpm = 120;
            for (int k = 0; k < NPAR; ++k) e.par[k] = info (k).def;
            for (auto& [k, v] : p.v) e.par[k] = v;
            const bool bass = std::string (p.name).find ("BASS") != std::string::npos;
            const std::vector<std::vector<int>> chords = bass ? std::vector<std::vector<int>> { { 33 }, { 33 }, { 36 }, { 31 }, { 33 }, { 40 }, { 38 }, { 36 } }
                                                              : std::vector<std::vector<int>> { { 57, 60, 64, 71 }, { 53, 57, 60, 67 }, { 55, 59, 62, 69 }, { 52, 55, 59, 66 } };
            const int stepB = bass ? 47 : 188;   /* blocks per chord: 1/4 bar vs a bar at 120 bpm */
            double pk = 0; bool fin = true;
            for (int b = 0; b < stepB * (int) chords.size() + 500; ++b)
            {
                const int c = b / stepB;
                if (b % stepB == 0 && c < (int) chords.size()) { if (c > 0) for (int k : chords[(size_t) c - 1]) e.noteOff (k); for (int k : chords[(size_t) c]) e.noteOn (k, 0.85f); }
                if (b % stepB == stepB * 3 / 4 && bass && c < (int) chords.size()) for (int k : chords[(size_t) c]) e.noteOff (k);
                if (b == stepB * (int) chords.size()) for (int k : chords.back()) e.noteOff (k);
                e.process (l.data(), r.data(), B);
                for (int i = 0; i < B; ++i) { fin = fin && std::isfinite (l[i]); pk = std::max (pk, (double) std::abs (l[i])); pl.push_back (l[i]); pr.push_back (r[i]); }
            }
            std::printf ("preset %-34s peak %.2f\n", p.name, pk);
            CHECK (fin && pk > 0.05 && pk < 0.72, "preset level");
        }
        if (const char* f = std::getenv ("FOURAM_PRESETS")) wav (f, pl, pr, sr);
    }
    /* the sample rate changes under it (SETUP > AUDIO, an export at another rate): a lower one has shorter delay lines */
    {
        Engine e; e.par[OSCA] = 1; e.par[DELAY] = 0.5f; e.par[HALL] = 0.6f; e.par[CHORUS] = 0.6f; e.par[SHIMMER] = 0.4f; e.par[GLITCH] = 1.0f; e.par[CHOP] = 0.3f;
        bool fin = true;
        for (int rate : { 96000, 44100, 192000, 48000, 88200, 44100 })
        {
            e.prepare (rate); e.noteOn (48, 0.8f);
            for (int b = 0; b < rate * 27 / 10 / B; ++b) { e.process (l.data(), r.data(), B); for (int i = 0; i < B; ++i) fin = fin && std::isfinite (l[i]) && std::abs (l[i]) < 8.0f; }
        }
        std::printf ("another sample rate: %s\n", fin ? "ok" : "not finite");
        CHECK (fin, "4AM goes on after the sample rate was changed");
    }
    /* ------------------------------------------------------------ what came with the second 4AM --- */
    auto play = [&] (Engine& e, std::vector<int> keys, int blocks, std::vector<float>& ol, std::vector<float>& orr) {
        ol.clear(); orr.clear();
        for (int k : keys) e.noteOn (k, 1.0f);
        for (int b = 0; b < blocks; ++b) { e.process (l.data(), r.data(), B); ol.insert (ol.end(), l.begin(), l.end()); orr.insert (orr.end(), r.begin(), r.end()); } };
    auto dry = [] (Engine& e) { for (int p : { CHORUS, HALL, DELAY, DRIVE, PUMP, GLUE, SNAP, BODY, AIR, DIRT }) e.par[p] = p == DIRT ? 0.5f : 0.0f; };
    auto rms = [] (const std::vector<float>& v) { double a = 0; for (size_t i = v.size() / 2; i < v.size(); ++i) a += v[i] * v[i]; return std::sqrt (a / (double) (v.size() / 2)); };
    /* SPREAD at full: no single note may lose a side (in the first 4AM a C4 had no right channel), and one supersaw note is wide */
    {
        double worst = 1, corr = 0; std::vector<float> a, b;
        for (int note = 36; note < 97; ++note)
        {
            Engine e; e.prepare (sr); dry (e); e.par[SPREAD] = 1; e.par[OSCA] = 1; e.par[MIX] = 0; e.par[DETUNE] = 0.6f; play (e, { note }, 250, a, b);
            worst = std::min (worst, std::min (rms (a), rms (b)) / std::max (rms (a), rms (b)));
            if (note == 72) { double x = 0, y = 0, z = 0; for (size_t i = 4000; i < a.size(); ++i) { x += a[i] * a[i]; y += b[i] * b[i]; z += a[i] * b[i]; } corr = z / std::sqrt (x * y); }
        }
        std::printf ("stereo: quieter side / louder side at worst %.2f, one supersaw note left-right %.2f\n", worst, corr);
        CHECK (worst > 0.5, "every note plays on both sides"); CHECK (corr < 0.9, "a supersaw note is wide");
    }
    /* the lows stay in the middle */
    {
        std::vector<float> a, b; Engine e; e.prepare (sr); dry (e); e.par[SPREAD] = 1; e.par[OSCA] = 0; e.par[SHAPE] = 0; e.par[UNISON] = 2; e.par[DETUNE] = 1; e.par[MIX] = 0; play (e, { 28 }, 700, a, b);
        double m = 0, s = 0; for (size_t i = 20000; i < a.size(); ++i) { m += std::pow (a[i] + b[i], 2); s += std::pow (a[i] - b[i], 2); }
        std::printf ("lows: sides %.1f dB under the middle\n", 10 * std::log10 (m / s)); CHECK (m > s * 30, "the lows stay in the middle");
    }
    /* macros: at home they change nothing; each one away from home changes the sound; the text of a map comes back whole */
    {
        for (auto& p : factoryPresets())
        {
            const Map m = mapOf (p), back = Map::from (m.text(), {});
            bool same = true;
            for (size_t k = 0; k < NMACRO; ++k) { same = same && std::abs (m.home[k] - back.home[k]) < 1e-3; for (size_t i = 0; i < 8; ++i) same = same && m.m[k][i].par == back.m[k][i].par && std::abs (m.m[k][i].by - back.m[k][i].by) < 1e-3; }
            CHECK (same, "a macro map survives its text");
            std::vector<float> a, b, c, d;
            auto make = [&] (int macro, float at) { auto e = std::make_unique<Engine>(); e->prepare (sr); for (auto& [k, v] : p.v) e->par[k] = v; e->setMap (m); if (macro >= 0) e->par[macro] = at; return e; };
            play (*make (-1, 0), { 57, 64 }, 400, a, b);
            for (int k = 0; k < NMACRO; ++k)
                for (float at : { 0.0f, 1.0f })
                {
                    play (*make (k, at), { 57, 64 }, 400, c, d);
                    double diff = 0; bool fin = true; float pk = 0; for (size_t i = 0; i < a.size(); ++i) { diff += std::abs (a[i] - c[i]); fin = fin && std::isfinite (c[i]); pk = std::max (pk, std::abs (c[i])); }
                    diff /= (double) a.size();
                    if (std::abs (m.home[(size_t) k] - at) > 0.2f && diff < 1e-3) std::printf ("%s: %s at %.0f does nothing (%.5f)\n", p.name, info (k).name, (double) at, diff);
                    CHECK (std::abs (m.home[(size_t) k] - at) < 0.2f || diff > 1e-3, "every macro does something in every sound");
                    CHECK (fin && pk < 0.72f, "a macro at its end stays below -3 dBFS");
                }
        }
        CHECK (Map::from ("garbage // = 7 cutoff=", usualMap()).home[0] >= 0, "a broken map does not hurt");
    }
    /* drive and clipper: what lies between the harmonics of a high note (folded back) stays low. The first 4AM: -20 to -27 dB */
    for (int what : { DRIVE, CLIP })
    {
        std::vector<float> a, b; Engine e; e.prepare (sr); dry (e); e.par[OSCA] = 0; e.par[SHAPE] = 0.3333f; e.par[DETUNE] = 0; e.par[MIX] = 0; e.par[CUTOFF] = 1; e.par[RESO] = 0; e.par[ENVAMT] = 0; e.par[FDRIVE] = 0; e.par[SPREAD] = 0;
        e.par[what] = 0.6f; play (e, { 96 }, 1100, a, b);
        const double f0 = 440 * std::pow (2, 27 / 12.0); const int N = 8192, at = 40000; double in = 0, out = 0;
        for (int k = 20; k < N * 18000 / sr; k += 1)
        {
            const double f = (double) k * sr / N, d = std::abs (f / f0 - std::round (f / f0)) * f0; double re = 0, im = 0;
            if (k % 3 && d > 60) continue;
            for (int i = 0; i < N; ++i) { const double w = 0.35875 - 0.48829 * std::cos (2 * 3.14159265358979 * i / N) + 0.14128 * std::cos (4 * 3.14159265358979 * i / N) - 0.01168 * std::cos (6 * 3.14159265358979 * i / N), ph = 2 * 3.14159265358979 * k * (double) i / N; re += a[(size_t) (at + i)] * w * std::cos (ph); im += a[(size_t) (at + i)] * w * std::sin (ph); }
            (d < 60 ? in : out) += (re * re + im * im) * (d < 60 ? 1 : 3);
        }
        std::printf ("%s on a C7: %.1f dB between the harmonics\n", info (what).name, 10 * std::log10 (out / in));
        CHECK (out < in * 1e-4, "a bend does not fold back");
    }
    /* a long release really is long, and a screaming patch stays below -3 dBFS */
    {
        std::vector<float> a, b; Engine e; e.prepare (sr); dry (e); e.par[AREL] = 1; play (e, { 60 }, 100, a, b); e.noteOff (60); play (e, {}, 750, a, b);
        CHECK (rms (a) > 0.01, "a release at full still sounds a second later");
        Engine s; s.prepare (sr); for (int p : { RESO, FDRIVE, DRIVE, CLIP, CUTOFF, WARP, SHIMMER, HALL, HSIZE, DELAY, SUB, NOISE, SNAP, GLUE, BODY, AIR, FORMANT, VOLUME, CHORUS }) s.par[p] = 1; s.par[OSCA] = 5; s.par[OSCB] = 5; s.par[PMOSC] = 1;
        bool ok = true;
        for (int f = 0; f < 4; ++f) { s.par[FILTER] = (float) f; play (s, { 36, 48, 55, 60, 64, 67, 72, 79 }, 800, a, b); for (float x : a) ok = ok && std::isfinite (x) && std::abs (x) < 0.72f; }
        CHECK (ok, "everything at full: finite and below -3 dBFS");
    }
    /* nothing plays: nothing is computed, and the next note is there at once */
    {
        std::vector<float> a, b; Engine e; e.prepare (sr); e.par[HALL] = 0.2f; play (e, { 60 }, 50, a, b); e.noteOff (60);
        int n = 0; while (! e.idle() && n < 20 * sr / B) { e.process (l.data(), r.data(), B); ++n; }
        std::printf ("asleep %.1f s after the note\n", n * (double) B / sr); CHECK (e.idle(), "4AM goes to sleep");
        play (e, { 64 }, 20, a, b); CHECK (! e.idle() && *std::max_element (a.begin(), a.end()) > 0.02f, "a note wakes it");
    }
    /* a song cuts the blocks wherever a note lies: pieces of any length, every engine, every wave bank, every voice mode */
    {
        uint32_t rnd = 7; auto die = [&] (int n) { rnd ^= rnd << 13; rnd ^= rnd >> 17; rnd ^= rnd << 5; return (int) (rnd % (uint32_t) n); };
        bool fin = true; double late = 0;
        for (int ea = 0; ea < 6; ++ea) for (int eb = 0; eb < 6; ++eb) for (int vm = 0; vm < 3; ++vm)
        {
            auto e = std::make_unique<Engine>(); e->prepare (vm == 1 ? 96000 : sr); e->par[OSCA] = (float) ea; e->par[OSCB] = (float) eb; e->par[VMODE] = (float) vm; e->par[TABLE] = (float) die (8); e->par[UNISON] = (float) die (3); e->par[GLIDE] = die (2) ? 0.3f : 0.0f;
            int key = 60;
            for (int k = 0; k < 500; ++k)
            {
                const int n = 1 + die (B - 1); if (die (4) == 0) e->noteOn (key = 30 + die (70), 0.8f, 1 + die (4)); if (die (5) == 0) e->noteOff (key); if (die (60) == 0) e->allOff();
                if (die (40) == 0) { e->par[OSCA] = (float) die (6); e->par[TABLE] = (float) die (8); }
                e->process (l.data(), r.data(), n); for (int i = 0; i < n; ++i) { fin = fin && std::isfinite (l[i]) && std::abs (l[i]) < 0.72f; late += std::abs (l[i]); }
            }
        }
        CHECK (fin && late > 1, "notes anywhere between two ticks, with every engine");
    }
    /* the first 4AM: songs made with it. Its numbers must never move (sum over a preset each, measured on 16.7) */
    {
        static const double was[] = { 6916.06, 8174.10, 6844.61, 17492.14, 2198.34, 6838.61, 9539.09 }; int nr = 0;
        for (auto& p : fouramfirst::factoryPresets())
        {
            fouramfirst::Engine e; e.prepare (sr); for (auto& [k, v] : p.v) e.par[k] = v;
            e.noteOn (57, 0.8f); e.noteOn (64, 0.8f); double sum = 0;
            for (int b = 0; b < 300; ++b) { e.process (l.data(), r.data(), B); for (int i = 0; i < B; ++i) sum += std::abs (l[i]) + std::abs (r[i]); }
            std::printf ("first 4AM, %-40s %.2f\n", p.name, sum); CHECK (std::abs (sum / was[nr] - 1) < 0.01, "the first 4AM sounds as it did"); ++nr;
        }
    }
    /* cost: eight supersaw voices through the ladder, with all FX */
    {
        Engine e; e.prepare (sr); e.par[OSCA] = 1; e.par[OSCB] = 1; e.par[DELAY] = 0.3f; e.par[HALL] = 0.4f; e.par[DRIVE] = 0.3f;
        for (int k = 0; k < 8; ++k) e.noteOn (48 + k * 3, 0.8f);
        const auto t0 = std::chrono::steady_clock::now();
        for (int b = 0; b < sr * 5 / B; ++b) e.process (l.data(), r.data(), B);
        const double s = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("8 supersaw voices + FX: %.1f %% of one core\n", s / 5.0 * 100.0);
        CHECK (s / 5.0 < 0.5, "cheap enough");
    }
    if (demo) wav (std::getenv ("FOURAM_DEMO"), demoL, demoR, sr);
    std::printf (fails ? "4am: %d failed\n" : "4am: all good\n", fails);
    return fails ? 1 : 0;
}
