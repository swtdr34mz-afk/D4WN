/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* MIDI CAPTURE: D4WN always keeps every note you play on a keyboard (controller or KEYS), REC or not. CAPTURE
 * turns the last thing you played into a MIDI clip on the selected instrument track (Ableton Capture MIDI,
 * Cubase Retrospective Record). Played while the song ran: the notes land where you played them. Played while
 * it stood still: the take starts on a bar at the playhead, at the song's tempo - in an empty song D4WN guesses
 * the tempo from your playing.
 * No engine here: the audio side writes into Shared, the take is cut and timed by plain functions (tests). */
#pragma once
#include <array>
#include <atomic>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace midicap
{
struct Event
{
    double ms = 0;          /* when it was played (wall clock, ms) */
    double editSec = -1;    /* where the song was at that moment; < 0: the song stood still */
    uint8_t st = 0, d1 = 0, d2 = 0;
};

/* written on the audio thread(s), read on the message thread; a ring of the last 32768 events */
struct Shared
{
    static Shared& get() { static Shared s; return s; }
    static constexpr uint64_t size = 1u << 15;
    std::array<Event, size> ring {};
    std::atomic<uint64_t> written { 0 };
    std::atomic<double> usedUntil { -1.0 };   /* a take caught once is not caught again */
    std::atomic_flag busy = ATOMIC_FLAG_INIT;

    void add (double ms, double editSec, uint8_t st, uint8_t d1, uint8_t d2) noexcept
    {
        while (busy.test_and_set (std::memory_order_acquire)) {}
        const auto w = written.load (std::memory_order_relaxed);
        bool same = false;
        if (w > 0)
        {
            /* the same key reaching two tracks' inputs in one block: keep it once */
            const auto& p = ring[(w - 1) & (size - 1)];
            same = p.st == st && p.d1 == d1 && p.d2 == d2 && std::abs (p.ms - ms) < 3.0;
        }
        if (! same)
        {
            ring[w & (size - 1)] = { ms, editSec, st, d1, d2 };
            written.store (w + 1, std::memory_order_release);
        }
        busy.clear (std::memory_order_release);
    }

    std::vector<Event> snapshot()
    {
        while (busy.test_and_set (std::memory_order_acquire)) {}
        const auto w = written.load (std::memory_order_relaxed);
        const auto n = std::min (w, size);
        std::vector<Event> out;
        out.reserve ((size_t) n);
        for (uint64_t i = w - n; i < w; ++i) out.push_back (ring[i & (size - 1)]);
        busy.clear (std::memory_order_release);
        return out;
    }
};

/* only what makes a take: notes and the sustain pedal */
inline bool wanted (uint8_t st, uint8_t d1)
{
    const int type = st & 0xf0;
    return type == 0x90 || type == 0x80 || (type == 0xb0 && d1 == 64);
}

struct Note { double on, off, editOn, editOff; int pitch, vel, ch; };
struct Pedal { double ms, editSec; int value; };
struct Take
{
    std::vector<Note> notes;
    std::vector<Pedal> pedal;
    bool played = false;      /* the song ran the whole time: use the song positions */
    double endMs = 0;
};

/* the last phrase: notes closer than 'gapSec' of silence belong together; at most 'maxSec' long */
inline Take lastTake (const std::vector<Event>& ev, double nowMs, double usedUntilMs = -1, double gapSec = 4.0, double maxSec = 600.0)
{
    std::vector<Note> notes;
    std::vector<Pedal> pedal;
    std::array<int, 16 * 128> open;
    open.fill (-1);
    for (const auto& e : ev)
    {
        if (usedUntilMs >= 0 && e.ms <= usedUntilMs) continue;
        const int type = e.st & 0xf0, ch = e.st & 0x0f, k = ch * 128 + (e.d1 & 0x7f);
        if (type == 0xb0 && e.d1 == 64) { pedal.push_back ({ e.ms, e.editSec, e.d2 }); continue; }
        const bool on = type == 0x90 && e.d2 > 0, off = type == 0x80 || (type == 0x90 && e.d2 == 0);
        if (on || off)
        {
            if (open[(size_t) k] >= 0)   /* a note still held ends here (also when the same key comes again) */
            {
                auto& n = notes[(size_t) open[(size_t) k]];
                n.off = e.ms; n.editOff = e.editSec;
                open[(size_t) k] = -1;
            }
            if (on)
            {
                open[(size_t) k] = (int) notes.size();
                notes.push_back ({ e.ms, -1, e.editSec, -1, e.d1 & 0x7f, std::max (1, (int) e.d2), ch });
            }
        }
    }
    for (auto& n : notes) if (n.off < 0) { n.off = std::max (nowMs, n.on + 1); n.editOff = -1; }   /* still held */

    Take t;
    if (notes.empty()) return t;
    std::sort (notes.begin(), notes.end(), [] (const Note& a, const Note& b) { return a.on < b.on; });
    /* group by silence; the last group is the take */
    const double gap = gapSec * 1000.0;
    size_t first = 0;
    double reach = notes[0].off + gap;
    for (size_t i = 1; i < notes.size(); ++i)
    {
        if (notes[i].on > reach) first = i;
        reach = std::max (i == first ? 0.0 : reach, notes[i].off + gap);
    }
    double end = 0;
    for (size_t i = first; i < notes.size(); ++i) end = std::max (end, notes[i].off);
    const double from = std::max (notes[first].on, end - maxSec * 1000.0);
    for (size_t i = first; i < notes.size(); ++i) if (notes[i].on >= from) t.notes.push_back (notes[i]);
    for (auto& p : pedal) if (p.ms >= from - 2000.0 && p.ms <= end + gap) t.pedal.push_back (p);
    t.endMs = end;
    t.played = true;
    for (auto& n : t.notes) if (n.editOn < 0 || (n.editOff < 0 && n.off < nowMs)) { t.played = false; break; }
    if (t.played)
        for (auto& p : t.pedal) if (p.editSec < 0) { t.played = false; break; }
    return t;
}

/* a tempo from the note starts (seconds), or 0 when the playing does not show one clearly.
   Tries 70..160 BPM with the first note on the beat; eighths that fit count, a pull towards ~115 BPM decides
   between a tempo and its double. */
inline double guessBpm (const std::vector<double>& onsets)
{
    std::vector<double> on;
    for (double o : onsets) if (on.empty() || o - on.back() > 0.06) on.push_back (o);   /* chords: one start */
    if (on.size() < 8) return 0;
    const double pi = 3.14159265358979323846;
    double best = 0, bestScore = -1, bestFit = 0;
    for (double bpm = 70.0; bpm <= 160.0; bpm += 0.5)
    {
        const double eighth = 30.0 / bpm;
        double fit = 0;
        for (double o : on) fit += std::cos (2.0 * pi * (o - on[0]) / eighth);
        fit /= (double) on.size();
        const double l = std::log2 (bpm / 115.0);
        const double score = fit * std::exp (-l * l / (2.0 * 0.45 * 0.45));
        if (score > bestScore) { bestScore = score; best = bpm; bestFit = fit; }
    }
    return bestFit > 0.8 ? std::round (best) : 0.0;
}
}
