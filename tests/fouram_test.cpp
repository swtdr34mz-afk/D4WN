/* 4AM without the engine: every oscillator engine through every filter plays, stays finite and sane, dies away after
   the release; knobs turned fast never click; and it is cheap enough to play eight voices. */
#define _GLIBCXX_ASSERTIONS 1   /* (Linux: a place outside of a buffer stops the test) */
#include "../src/FourAmDsp.h"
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
            CHECK (fin && pk > 0.05 && pk < 1.2, "preset level");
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
