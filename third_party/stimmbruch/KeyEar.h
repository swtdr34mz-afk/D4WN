/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (STIMMBRUCH) */
/* An ear for the key: listens to a beat, chords or a whole mix and says in which key it is, how far its tuning is from
 * A = 440 Hz, and when the key changes.
 *   NoteEar   ten times a second: which notes ring. A note is a narrow peak, what a kick or a snare leaves behind is a broad
 *             one; what a lower tone explains as its overtone is no note of its own
 *   KeyPath   what speaks for a key are the notes it holds. A chord that fits the old key as well as a new one is no evidence,
 *             a note the old key does not have is. The evidence adds up until a new key is the cheaper way - and the way back
 *             says where it really began
 *   KeyEar    both together, live
 * Pure C++, no allocation after prepare(). */
#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <vector>

namespace voice
{
constexpr int numKeys = 24;                     /* 0..11 major, 12..23 minor */
using Notes = std::array<float, 12>;            /* C..B, together 1 (or all 0: nothing to hear) */

/* how well each key fits these notes; 0 is the best of them, the others are below */
inline void keyFit (const Notes& now, float* fit)
{
    static constexpr float OUT = 0.12f, RAISED = 0.45f;
    static const std::array<std::array<float, 12>, 2> weight = []
    {
        std::array<std::array<float, 12>, 2> w { { { 1.30f, OUT, 1.00f, OUT, 1.12f, 1.00f, OUT, 1.20f, OUT, 1.00f, OUT * 1.3f, 0.92f },
                                                   { 1.30f, OUT, 1.00f, 1.12f, OUT, 1.00f, OUT, 1.20f, 1.00f, OUT * 1.3f, 1.00f, RAISED } } };
        for (auto& m : w) for (auto& v : m) v = std::log (v);
        return w;
    }();
    float best = -1.0e9f;
    for (int k = 0; k < numKeys; ++k)
    {
        const auto& p = weight[(size_t) (k / 12)]; float x = 0;
        for (int i = 0; i < 12; ++i) x += now[(size_t) ((i + k) % 12)] * p[(size_t) i];
        fit[k] = x; best = std::max (best, x);
    }
    for (int k = 0; k < numKeys; ++k) fit[k] -= best;
}
constexpr float keyChange = 14.0f;              /* what a new key costs, in ear frames (1 / NoteEar::perSecond) */

/* the keys of a whole song that is known in advance: one entry for each beat of notes, weighed in ear frames; -1 where the song
 * has too little to say. The last chord before a change often fits both keys, and then only the bars tell where it is: a new
 * key begins with a bar, and most of all with one of four */
inline std::vector<int8_t> keysOf (const std::vector<Notes>& steps, const std::vector<float>& frames, int bar = 4)
{
    const size_t n = steps.size(); std::vector<int8_t> out (n, (int8_t) -1), from (n * numKeys);
    float cost[numKeys] {}, fit[numKeys], heard = 0;
    for (size_t i = 0; i < n; ++i)
    {
        int cheap = 0; for (int k = 1; k < numKeys; ++k) if (cost[k] < cost[cheap]) cheap = k;
        const float low = cost[cheap], change = keyChange + (i % (size_t) (4 * bar) == 0 ? 0.0f : i % (size_t) bar == 0 ? 4.0f : 8.0f); keyFit (steps[i], fit); const float w = i < frames.size() ? frames[i] : 0; heard += w;
        for (int k = 0; k < numKeys; ++k) { const bool stay = cost[k] - low <= change; from[i * numKeys + (size_t) k] = (int8_t) (stay ? k : cheap); cost[k] = (stay ? cost[k] - low : change) - w * fit[k]; }
    }
    if (n == 0 || heard < 20) return out;
    int k = 0; for (int j = 1; j < numKeys; ++j) if (cost[j] < cost[k]) k = j;
    for (size_t i = n; i-- > 0;) { out[i] = (int8_t) k; k = from[i * numKeys + (size_t) k]; }
    return out;
}

struct NoteEar
{
    static constexpr int N = 8192;
    static constexpr double perSecond = 10.75;
    void prepare (double rate)
    {
        sr = rate; dec = std::max (1, (int) std::lround (sr / 11025.0)); low = sr / dec; hop = (int) std::lround (low / perSecond);
        ring.assign (N, 0.0f); re.assign (N, 0.0f); im.assign (N, 0.0f); win.resize (N); mag.assign (N / 2, 0.0f); old.assign (N / 2, 0.0f);
        for (int i = 0; i < N; ++i) win[(size_t) i] = (float) (0.5 - 0.5 * std::cos (6.283185307179586 * i / N));
        const double q[2] = { 0.5412, 1.3066 };
        for (int k = 0; k < 2; ++k) { const double w = 6.283185307179586 * std::min (4000.0, sr * 0.3) / sr, c = std::cos (w), a = std::sin (w) / (2 * q[k]), n = 1 + a; f[k][0] = (float) ((1 - c) / 2 / n); f[k][1] = (float) ((1 - c) / n); f[k][2] = f[k][0]; f[k][3] = (float) (-2 * c / n); f[k][4] = (float) ((1 - a) / n); }
        reset(); forget();
    }
    void reset() { std::fill (ring.begin(), ring.end(), 0.0f); std::fill (old.begin(), old.end(), 0.0f); for (auto& s : z) s[0] = s[1] = 0; at = 0; phase = 0; due = 0; filled = 0; }
    void forget() { tuneC = tuneS = 0; }
    double seconds() const { return 0.5 * N / low; }        /* the notes of a frame lie this far back (the middle of its window) */
    double cents() const { return 100 * tuneOff(); }
    /* each (sample in the block, notes) for every frame that has any */
    template <typename Each> void process (const float* L, const float* R, int n, Each&& each)
    {
        for (int i = 0; i < n; ++i)
        {
            float x = R != nullptr ? 0.5f * (L[i] + R[i]) : L[i]; if (! std::isfinite (x)) x = 0;
            for (int k = 0; k < 2; ++k) { const float y = f[k][0] * x + z[k][0]; z[k][0] = f[k][1] * x - f[k][3] * y + z[k][1]; z[k][1] = f[k][2] * x - f[k][4] * y; x = y; }
            if (++phase < dec) continue;
            phase = 0; ring[(size_t) at] = x; at = (at + 1) & (N - 1); ++filled;
            if (++due >= hop) { due = 0; Notes notes {}; if (filled > N / 2 && listen (notes)) each (i, notes); }
        }
    }

private:
    static constexpr int Tones = 160;
    struct Tone { double hz; float own; }; std::array<Tone, Tones> tone {};
    double sr = 48000, low = 12000, tuneC = 0, tuneS = 0; int dec = 4, hop = 1115, at = 0, phase = 0, due = 0; int64_t filled = 0;
    std::vector<float> ring, re, im, win, mag, old; float f[2][5] {}, z[2][2] {};
    double tuneOff() const { return tuneC * tuneC + tuneS * tuneS > 25 ? std::atan2 (tuneS, tuneC) / 6.283185307179586 : 0.0; }
    void fft()
    {
        for (int i = 1, j = 0; i < N; ++i) { int b = N >> 1; for (; j & b; b >>= 1) j ^= b; j ^= b; if (i < j) { std::swap (re[(size_t) i], re[(size_t) j]); std::swap (im[(size_t) i], im[(size_t) j]); } }
        for (int len = 2; len <= N; len <<= 1)
        {
            const double a = -6.283185307179586 / len, wr = std::cos (a), wi = std::sin (a);
            for (int i = 0; i < N; i += len) { double cr = 1, ci = 0; for (int k = 0; k < len / 2; ++k) { const size_t p = (size_t) (i + k), q = p + (size_t) len / 2; const float xr = (float) (re[q] * cr - im[q] * ci), xi = (float) (re[q] * ci + im[q] * cr); re[q] = re[p] - xr; im[q] = im[p] - xi; re[p] += xr; im[p] += xi; const double t = cr * wr - ci * wi; ci = cr * wi + ci * wr; cr = t; } }
        }
    }
    bool listen (Notes& now)
    {
        for (int i = 0; i < N; ++i) { re[(size_t) i] = ring[(size_t) ((at + i) & (N - 1))] * win[(size_t) i]; im[(size_t) i] = 0; }
        fft();
        /* a hit is gone a moment later: only what was there before counts */
        float top = 0; const double bin = low / N; const int a = std::max (8, (int) (50 / bin)), b = std::min (N / 2 - 8, (int) (2100 / bin));
        for (int i = 0; i < N / 2; ++i) { const float m = std::sqrt (re[(size_t) i] * re[(size_t) i] + im[(size_t) i] * im[(size_t) i]) / N; mag[(size_t) i] = std::min (m, old[(size_t) i] * 1.6f + 1.0e-9f); old[(size_t) i] = 0.5f * old[(size_t) i] + 0.5f * m; }
        for (int i = a; i < b; ++i) top = std::max (top, mag[(size_t) i]);
        if (top < 2.0e-5f) return false;
        float all = 0; const double ref = tuneOff(); int count = 0;
        for (int i = a; i < b && count < Tones; ++i)
        {
            const float m = mag[(size_t) i]; if (m < top * 0.012f || m < mag[(size_t) i - 1] || m <= mag[(size_t) i + 1]) continue;
            float round = 1.0e-9f; for (int j = 3; j <= 6; ++j) round += 0.125f * (mag[(size_t) (i - j)] + mag[(size_t) (i + j)]);
            const float narrow = std::clamp ((m / round - 4) / 4, 0.0f, 1.0f); if (narrow <= 0) continue;
            const double la = std::log (mag[(size_t) i - 1] + 1.0e-12), lb = std::log (m), lc = std::log (mag[(size_t) i + 1] + 1.0e-12), q = la - 2 * lb + lc, hz = (i + (q < -1.0e-9 ? std::clamp (0.5 * (la - lc) / q, -0.5, 0.5) : 0.0)) * bin;
            float own = m;
            for (int j = 0; j < count; ++j) { const double r = hz / tone[(size_t) j].hz; const int h = (int) std::lround (r); if (h >= 2 && h <= 9 && std::abs (r - h) < 0.012 * h) own -= tone[(size_t) j].own * (h == 2 ? 0.8f : 1.6f / (float) h); }
            own = std::max (0.0f, own); tone[(size_t) count++] = { hz, own };
            const double pitch = 69 + 12 * std::log2 (hz / 440.0);
            if (hz > 110) { const double d = 6.283185307179586 * (pitch - std::round (pitch)), w = narrow * std::sqrt (m / top); tuneC += w * std::cos (d); tuneS += w * std::sin (d); }
            if (hz < 130) continue;             /* down there a kick is as narrow as a bass note */
            const double p = pitch - ref; const int n = (int) std::lround (p); const float v = narrow * std::sqrt (own / top) * (float) std::max (0.0, 1.0 - 2.2 * std::abs (p - n));
            now[(size_t) (((n % 12) + 12) % 12)] += v; all += v;
        }
        tuneC *= 0.995; tuneS *= 0.995;
        if (all <= 0) return false;
        for (auto& v : now) v /= all;
        return true;
    }
};

struct KeyEar
{
    std::atomic<int> key { -1 };                /* what it is in now, -1 = not clear yet */
    std::atomic<float> cents { 0 }, sure { 0 }; /* its tuning against 440 Hz; how clear it is, 0..1 */
    std::array<std::atomic<float>, 12> tones {};/* how strong each note is, for the eyes */

    void prepare (double rate) { ear.prepare (rate); sr = rate; song.assign (Beats, (int8_t) -1); forget(); }
    void reset() { ear.reset(); }               /* the sound stopped or jumped: what was learnt stays */
    void forget()                               /* another song */
    {
        ear.forget(); std::fill (song.begin(), song.end(), (int8_t) -1); key = -1; sure = 0; cents = 0; frames = 0; path = 0; nextBeat = -10;
        for (auto& c : cost) c = 0;
        for (auto& t : tones) t = 0;
    }
    /* beat: where in the song this block begins (below 0: there is no song), step: beats per sample */
    void process (const float* L, const float* R, int n, double beat = -1, double step = 0)
    {
        if (beat >= 0 && std::abs (beat - nextBeat) > 1.0) path = 0;        /* jumped: the way up to here is another one */
        ear.process (L, R, n, [&] (int i, const Notes& now) { think (now, beat >= 0 ? beat + i * step - ear.seconds() * sr * step : -1.0); });
        if (beat >= 0) nextBeat = beat + n * step;
    }
    /* the key at a place of the song that was heard before; -1 = not heard yet */
    int keyAt (double beat) const { const auto b = (int64_t) std::floor (beat); return b >= 0 && b < Beats ? song[(size_t) b] : -1; }

private:
    static constexpr int Beats = 16384, Back = 512;
    NoteEar ear; std::vector<int8_t> song; double sr = 48000, nextBeat = -10; float cost[numKeys] {}; int64_t frames = 0; int path = 0;
    struct Step { int8_t from[numKeys]; float beat; }; std::array<Step, Back> steps {};
    void think (const Notes& now, double beat)
    {
        for (size_t i = 0; i < 12; ++i) tones[i].store (tones[i].load (std::memory_order_relaxed) + 0.16f * (now[i] - tones[i].load (std::memory_order_relaxed)), std::memory_order_relaxed);
        cents.store ((float) ear.cents(), std::memory_order_relaxed);
        float fit[numKeys]; keyFit (now, fit);
        int cheap = 0; for (int k = 1; k < numKeys; ++k) if (cost[k] < cost[cheap]) cheap = k;
        const float low = cost[cheap]; auto& s = steps[(size_t) (frames & (Back - 1))]; s.beat = (float) beat;
        for (int k = 0; k < numKeys; ++k) { const bool stay = cost[k] - low <= keyChange; s.from[k] = (int8_t) (stay ? k : cheap); cost[k] = (stay ? cost[k] - low : keyChange) - fit[k]; }
        ++frames; ++path;
        int st = 0; for (int k = 1; k < numKeys; ++k) if (cost[k] < cost[st]) st = k;
        float second = 1.0e9f; for (int k = 0; k < numKeys; ++k) if (k != st) second = std::min (second, cost[k]);
        const float clear = second - cost[st]; sure.store (std::min (1.0f, clear / 2.0f), std::memory_order_relaxed);
        if (frames < 12) return;
        if (key.load (std::memory_order_relaxed) >= 0 || clear > 0.35f) key.store (st, std::memory_order_relaxed);
        /* the way back: what it was in all along */
        if (beat >= 0 && clear > 0.8f)
        {
            int k = st;
            for (int64_t q = frames - 1; q >= 0 && q > frames - std::min<int64_t> (path, Back - 1) - 1; --q) { const auto& e = steps[(size_t) (q & (Back - 1))]; if (e.beat >= 0 && e.beat < Beats) song[(size_t) e.beat] = (int8_t) k; k = e.from[k]; }
        }
    }
};
} // namespace voice
