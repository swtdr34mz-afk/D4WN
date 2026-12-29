#pragma once
#include "Common.h"

/* Time signatures. A beat is a quarter note everywhere in D4WN (EngineBehaviour in Main.cpp, tools/engine_patch.cmake),
   so a bar is num * 4 / den beats long: 4 in 4/4, 3 in 3/4, 3.5 in 7/8. They may change inside a song, always on a bar
   line. NOBODY divides beats by 4 to find a bar: ask here. Message thread only. */
namespace bars
{
struct Sig
{
    int num = 4, den = 4;
    double beats() const { return num * 4.0 / den; }
    int steps() const { return roundToInt (beats() * 4.0); }          /* its 16ths */
    String text() const { return String (num) + "/" + String (den); }
    bool operator== (const Sig& o) const { return num == o.num && den == o.den; }
    bool operator!= (const Sig& o) const { return ! (*this == o); }
    /* what D4WN can do: the lower number 4, 8 or 16, a bar of one to eight quarters */
    bool ok() const { return (den == 4 || den == 8 || den == 16) && num > 0 && beats() >= 1.0 && beats() <= 8.0; }
    /* the strong places inside a bar, in 16ths: 7/8 is 2+2+3, 6/8 is 3+3, 5/4 is quarters */
    bool groupStart (int step) const
    {
        if (den == 4) return step % 4 == 0;
        const int unit = 16 / den;
        if (step % unit != 0) return false;
        const int k = step / unit, group = num % 3 == 0 ? 3 : 2;
        return k % group == 0 && ! (num % 3 != 0 && num % 2 == 1 && k == num - 1);
    }
    int groupOf (int step) const { int n = -1; for (int i = 0; i <= step && i < 64; ++i) n += groupStart (i) ? 1 : 0; return jmax (0, n); }   /* the which-th group it is in */
    int groups() const { return groupOf (steps() - 1) + 1; }
    static Sig parse (const String& s) { return { s.upToFirstOccurrenceOf ("/", false, false).trim().getIntValue(), s.fromFirstOccurrenceOf ("/", false, false).trim().getIntValue() }; }
};

struct Bar
{
    int index = 0;                       /* 0 is bar 1 */
    double start = 0;
    Sig sig;
    double len() const { return sig.beats(); }
    double end() const { return start + len(); }
};

inline Sig sigOf (const te::TimeSigSetting& t) { return { jmax (1, t.numerator.get()), jmax (1, t.denominator.get()) }; }

/* the bar a beat lies in (a hair before a line counts as on it) */
inline Bar at (const te::Edit& e, double beat)
{
    Bar b;
    const auto& all = e.tempoSequence.getTimeSigs();
    for (int i = 0; i < all.size(); ++i)
    {
        const double s = i == 0 ? 0.0 : all[i]->startBeatNumber.get().inBeats();
        if (i > 0)
        {
            if (s > beat + 1.0e-6) break;
            b.index += jmax (1, roundToInt ((s - b.start) / b.len()));
        }
        b.start = s; b.sig = sigOf (*all[i]);
    }
    const int n = (int) std::floor ((beat - b.start) / b.len() + 1.0e-6);
    b.index += n; b.start += n * b.len();
    return b;
}

/* the bar with this number (0 is the first) */
inline Bar number (const te::Edit& e, int index)
{
    Bar b;
    const auto& all = e.tempoSequence.getTimeSigs();
    for (int i = 0; i < all.size(); ++i)
    {
        const double s = i == 0 ? 0.0 : all[i]->startBeatNumber.get().inBeats();
        const int n = i == 0 ? 0 : b.index + jmax (1, roundToInt ((s - b.start) / b.len()));
        if (i > 0 && n > index) break;
        b.index = n; b.start = s; b.sig = sigOf (*all[i]);
    }
    b.start += (index - b.index) * b.len(); b.index = index;
    return b;
}

inline Bar next (const te::Edit& e, const Bar& b) { return at (e, b.end()); }

inline double floorTo (const te::Edit& e, double beat) { return at (e, beat).start; }
inline double ceilTo (const te::Edit& e, double beat)
{
    const auto b = at (e, beat);
    return beat - b.start < 1.0e-4 ? b.start : b.end();
}
inline double roundTo (const te::Edit& e, double beat)
{
    const auto b = at (e, beat);
    return beat - b.start < b.len() * 0.5 ? b.start : b.end();
}
/* n bars on from a beat (from the same place in its bar) */
inline double after (const te::Edit& e, double beat, int n)
{
    const auto b = at (e, beat);
    return number (e, b.index + n).start + (beat - b.start);
}
inline double span (const te::Edit& e, double beat, int n) { return after (e, beat, n) - beat; }
/* how many bars two beats are apart */
inline double count (const te::Edit& e, double a, double b)
{
    const auto x = at (e, a), y = at (e, b);
    return y.index + (b - y.start) / y.len() - x.index - (a - x.start) / x.len();
}

/* the grid: gb beats, "1 bar" is any value from 4 on. Counted from the bar's own line, so it is right after 7/8 too */
inline bool isBar (double gb) { return gb > 3.99; }
inline double snap (const te::Edit& e, double beat, double gb, bool down = false)
{
    if (isBar (gb)) return down ? floorTo (e, beat) : roundTo (e, beat);
    const auto b = at (e, beat);
    const double in = (beat - b.start) / gb, q = down ? std::floor (in + 1.0e-6) : std::round (in);
    const double line = b.start + q * gb;
    return ! down && b.end() - beat < std::abs (line - beat) ? b.end() : jmin (b.end(), line);      /* (in 7/8 the last quarter is half a one) */
}

inline double snapUp (const te::Edit& e, double beat, double gb)
{
    if (isBar (gb)) return ceilTo (e, beat);
    const auto b = at (e, beat);
    return jmin (b.end(), b.start + std::ceil ((beat - b.start) / gb - 1.0e-6) * gb);
}

/* the places where the signature changes (the first one is the song's own, at 0) */
struct Change { double start; Sig sig; };
inline std::vector<Change> changes (const te::Edit& e)
{
    std::vector<Change> out;
    for (auto* t : e.tempoSequence.getTimeSigs()) out.push_back ({ out.empty() ? 0.0 : t->startBeatNumber.get().inBeats(), sigOf (*t) });
    return out;
}

/* the whole list anew: always on bar lines, never two on one, none that changes nothing. A change that no longer stands on
   a line goes to the nearest one, so it stays by the music it was made for */
inline void write (te::Edit& e, std::vector<Change> list, UndoManager* um)
{
    auto& ts = e.tempoSequence;
    std::vector<Change> good;
    for (auto& c : list)
    {
        if (! c.sig.ok()) continue;
        if (good.empty()) { good.push_back ({ 0.0, c.sig }); continue; }
        auto& p = good.back();
        const double n = std::round ((c.start - p.start) / p.sig.beats());
        if (n < 0.5) { p.sig = c.sig; if (good.size() > 1 && good[good.size() - 2].sig == p.sig) good.pop_back(); continue; }
        if (c.sig != p.sig) good.push_back ({ p.start + n * p.sig.beats(), c.sig });
    }
    if (good.empty()) return;
    while (ts.getNumTimeSigs() > (int) good.size()) ts.getTimeSig (0)->state.getParent().removeChild (ts.getTimeSig (ts.getNumTimeSigs() - 1)->state, um);
    for (int i = 0; i < (int) good.size(); ++i)
    {
        const auto& c = good[(size_t) i];
        if (i < ts.getNumTimeSigs())
        {
            auto v = ts.getTimeSig (i)->state;
            v.setProperty (te::IDs::numerator, c.sig.num, um); v.setProperty (te::IDs::denominator, c.sig.den, um); v.setProperty (te::IDs::startBeat, c.start, um);
        }
        else
        {
            auto v = ts.getTimeSig (i - 1)->state.createCopy();
            v.setProperty (te::IDs::numerator, c.sig.num, nullptr); v.setProperty (te::IDs::denominator, c.sig.den, nullptr); v.setProperty (te::IDs::startBeat, c.start, nullptr);
            ts.getTimeSig (0)->state.getParent().addChild (v, ts.getTimeSig (0)->state.getParent().indexOf (ts.getTimeSig (i - 1)->state) + 1, um);
        }
    }
    ts.updateTempoData();
}

/* from this beat's bar on, up to the next change - or this bar alone, the next one goes on as before */
inline void set (te::Edit& e, double beat, Sig s, bool alone, UndoManager* um)
{
    if (! s.ok()) return;
    const auto b = at (e, jmax (0.0, beat));
    std::vector<Change> out;
    bool in = false;
    auto put = [&] { out.push_back ({ b.start, s }); if (alone) out.push_back ({ b.start + s.beats(), b.sig }); in = true; };
    for (auto& c : changes (e))
    {
        if (! in && c.start > b.start - 1.0e-4) { put(); if (c.start < b.start + 1.0e-4) continue; }
        if (in && alone && c.start < b.end() + 1.0e-4) out.pop_back();       /* its own change right behind it */
        out.push_back (c);
    }
    if (! in) put();
    write (e, out, um);
}

/* the signatures after room was put in at a beat (from: the bars it is a copy of, else like the bar there) */
inline std::vector<Change> inserted (const te::Edit& e, double beat, double beats, double from)
{
    std::vector<Change> out;
    const auto all = changes (e);
    for (auto& c : all) if (c.start < beat - 1.0e-4) out.push_back (c);
    out.push_back ({ beat, at (e, from >= 0 ? from : beat).sig });
    if (from >= 0) for (auto& c : all) if (c.start > from + 1.0e-4 && c.start < from + beats - 1.0e-4) out.push_back ({ c.start - from + beat, c.sig });
    out.push_back ({ beat + beats, at (e, beat).sig });
    for (auto& c : all) if (c.start > beat + 1.0e-4) out.push_back ({ c.start + beats, c.sig });
    return out;
}

inline std::vector<Change> deleted (const te::Edit& e, double beat, double beats)
{
    std::vector<Change> out;
    const auto all = changes (e);
    for (auto& c : all) if (c.start < beat - 1.0e-4) out.push_back (c);
    out.push_back ({ beat, at (e, beat + beats).sig });
    for (auto& c : all) if (c.start > beat + beats + 1.0e-4) out.push_back ({ c.start - beats, c.sig });
    return out;
}

/* every line of a grid between two beats: f (beat, strength) - 0 a phrase (every four bars), 1 a bar, 2 a beat, 3 the grid
   itself. Where there is no room only every 2nd, 4th ... bar */
template <typename F>
void lines (const te::Edit& e, double from, double to, float pxPerBeat, double gb, F&& f)
{
    auto b = at (e, from);
    int every = 1;
    while (pxPerBeat * b.len() * every < (every == 1 ? 36.0 : 24.0) && every < 4096) every *= every == 1 ? 4 : 2;
    if (every > 1) b = number (e, (int) std::floor (b.index / (double) every) * every);
    while (b.start < to)
    {
        f (b.start, b.index % 4 == 0 ? 0 : 1);
        if (every == 1)
        {
            const double beat = b.sig.den == 4 ? 1.0 : 4.0 / b.sig.den;
            const bool beats = pxPerBeat * beat >= 10.0, fine = gb < beat - 1.0e-6 && pxPerBeat * gb >= 9.0;
            if (fine)
            {
                for (int k = 1; k * gb < b.len() - 1.0e-6; ++k) { const double x = k * gb / beat; f (b.start + k * gb, std::abs (x - std::round (x)) < 1.0e-6 ? 2 : 3); }
                if (std::abs (beat / gb - std::round (beat / gb)) > 1.0e-6) for (int k = 1; k * beat < b.len() - 1.0e-6; ++k) f (b.start + k * beat, 2);
            }
            else if (beats) for (int k = 1; k * beat < b.len() - 1.0e-6; ++k) f (b.start + k * beat, 2);
        }
        b = every == 1 ? next (e, b) : number (e, b.index + every);
    }
}

/* the numbers in a ruler: f (bar, does the signature change here), only as many as fit */
template <typename F>
void numbers (const te::Edit& e, double from, double to, float pxPerBeat, F&& f)
{
    auto b = at (e, jmax (0.0, from));
    int every = 1;
    while (pxPerBeat * b.len() * every < (every == 1 ? 40.0 : 48.0) && every < 4096) every *= every == 1 ? 4 : 2;
    b = number (e, b.index / every * every);
    while (b.start < to) { f (b); b = number (e, b.index + every); }
}

/* for the audio thread */
inline void publish (const te::Edit& e)
{
    auto& p = SongBars::get(); int n = 0;
    for (auto& c : changes (e)) if (n < SongBars::most) { p.start[(size_t) n] = c.start; p.len[(size_t) n] = c.sig.beats(); ++n; }
    p.num.store (n, std::memory_order_release);
}

inline bool plain (const te::Edit& e) { return e.tempoSequence.getNumTimeSigs() == 1 && sigOf (*e.tempoSequence.getTimeSig (0)) == Sig(); }
}
