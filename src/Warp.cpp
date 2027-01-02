/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
#include "Warp.h"
#include "Stretch.h"

namespace warp
{
namespace ids = te::IDs;
static constexpr double tiny = 1.0e-4;

static double lengthOf (te::AudioClipBase& c) { return te::AudioFile (c.edit.engine, c.getOriginalFile()).getLength(); }

bool can (te::Clip* c, String* why)
{
    auto no = [why] (const char* t) { if (why != nullptr) *why = t; return false; };
    if (c == nullptr) return no ("WARP: click into a recording or a loop. That moment is pinned, and you pull it where it belongs");
    auto* w = dynamic_cast<te::WaveAudioClip*> (c);
    if (w == nullptr) return no ("WARP pulls the sound inside a recording. This clip is made of notes: pull its right edge, and all of it gets longer or shorter");
    if (! w->getOriginalFile().existsAsFile() || lengthOf (*w) < 0.05) return no ("WARP: the file of this clip is missing");
    if (w->getIsReversed()) return no ("WARP: this clip plays backwards, and that can't be warped");
    if (w->isLooping()) return no ("WARP: this clip repeats by itself, and that can't be warped yet");
    return true;
}

double toFile (te::AudioClipBase& c, double beat)
{
    auto& ts = c.edit.tempoSequence; const auto p = c.getPosition();
    if (c.getAutoTempo()) return (c.getOffsetInBeats().inBeats() + beat - ts.toBeats (p.getStart()).inBeats()) / jmax (0.01, c.getLoopInfo().getBeatsPerSecond (c.getWaveInfo()));
    return (p.getOffset().inSeconds() + (ts.toTime (te::BeatPosition::fromBeats (beat)) - p.getStart()).inSeconds()) * c.getSpeedRatio();
}

double toBeat (te::AudioClipBase& c, double at)
{
    auto& ts = c.edit.tempoSequence; const auto p = c.getPosition();
    if (c.getAutoTempo()) return at * jmax (0.01, c.getLoopInfo().getBeatsPerSecond (c.getWaveInfo())) - c.getOffsetInBeats().inBeats() + ts.toBeats (p.getStart()).inBeats();
    return ts.toBeats (p.getStart() + te::TimeDuration::fromSeconds (at / jmax (0.001, c.getSpeedRatio()) - p.getOffset().inSeconds())).inBeats();
}

std::vector<Pin> pins (te::AudioClipBase& c)
{
    std::vector<Pin> out;
    for (auto m : c.state.getChildWithName (ids::WARPTIME).getChildWithName (ids::WARPMARKERS)) out.push_back ({ (double) m[ids::sourceTime], (double) m[ids::warpTime] });
    return out;
}

static std::pair<double, double> seen (te::AudioClipBase& c)
{
    auto& ts = c.edit.tempoSequence; const auto p = c.getPosition();
    return { toFile (c, ts.toBeats (p.getStart()).inBeats()), toFile (c, ts.toBeats (p.getEnd()).inBeats()) };
}

bool inside (te::AudioClipBase& c, const Pin& p) { const auto [a, b] = seen (c); return p.at > a + 0.006 && p.at < b - 0.006 && p.at > 0.006 && p.src < lengthOf (c) - 0.006; }

static bool still (const std::vector<Pin>& p) { for (auto& x : p) if (std::abs (x.src - x.at) > tiny) return false; return true; }
bool warped (te::AudioClipBase& c) { return ! still (pins (c)); }

double source (const std::vector<Pin>& p, double at)
{
    if (p.size() < 2) return at;
    if (at <= p.front().at) return p.front().src + (at - p.front().at);
    for (size_t i = 1; i < p.size(); ++i)
        if (at <= p[i].at) { const double l = p[i].at - p[i - 1].at; return l < 1.0e-9 ? p[i].src : p[i - 1].src + (at - p[i - 1].at) * (p[i].src - p[i - 1].src) / l; }
    return p.back().src + (at - p.back().at);
}

double place (const std::vector<Pin>& p, double src)
{
    std::vector<Pin> turned; for (auto& x : p) turned.push_back ({ x.at, x.src });
    return source (turned, src);
}

std::vector<Pin> base (te::AudioClipBase& c)
{
    auto p = pins (c); const double len = lengthOf (c);
    if (p.size() < 2) p = { { 0, 0 }, { len, len } };
    const auto [a, b] = seen (c);
    for (double at : { a, b })
        if (at > 0.02 && at < p.back().at - 0.02 && std::none_of (p.begin(), p.end(), [at] (const Pin& x) { return std::abs (x.at - at) < 0.005; }))
        {
            const Pin fresh { source (p, at), at };
            p.insert (std::upper_bound (p.begin(), p.end(), fresh, [] (const Pin& x, const Pin& y) { return x.at < y.at; }), fresh);
        }
    return p;
}

std::vector<Pin> with (std::vector<Pin> p, double src, double to)
{
    if (p.size() < 2 || src <= p.front().src + tiny || src >= p.back().src - tiny) return p;
    size_t i = 0; while (i < p.size() && p[i].src < src - tiny) ++i;
    if (std::abs (p[i].src - src) > tiny) p.insert (p.begin() + (long) i, { src, place (p, src) });
    /* between its neighbours: nothing is squeezed to less than an eighth or pulled longer than eight times */
    const auto &a = p[i - 1], &b = p[i + 1]; const double l = src - a.src, r = b.src - src;
    const double lo = jmax (a.at + l * 0.125, b.at - r * 8.0), hi = jmin (b.at - r * 0.125, a.at + l * 8.0);
    if (lo <= hi) p[i].at = jlimit (lo, hi, to);
    return p;
}

std::vector<Piece> pieces (te::AudioClipBase& c, const std::vector<Pin>& p)
{
    const auto [a, b] = seen (c); std::vector<double> cut { a };
    for (auto& x : p) if (x.at > cut.back() + tiny && x.at < b - tiny) cut.push_back (x.at);
    cut.push_back (b); std::vector<Piece> out;
    for (size_t i = 1; i < cut.size(); ++i) out.push_back ({ toBeat (c, cut[i - 1]), toBeat (c, cut[i]), source (p, cut[i - 1]), source (p, cut[i]) });
    return out;
}

std::vector<double> hits (Session& s, te::AudioClipBase& c, double from, double to)
{
    /* twenty seconds at a time, and what was heard once is kept */
    static constexpr double chunk = 20.0;
    static std::map<String, std::vector<double>> heard;
    const File f = c.getOriginalFile(); const double len = lengthOf (c); std::vector<double> out;
    from = jlimit (0.0, len, from); to = jlimit (0.0, len, to);
    std::unique_ptr<AudioFormatReader> reader;
    for (int k = (int) (from / chunk); k <= (int) (to / chunk) && (double) k * chunk < len; ++k)
    {
        const String key = f.getFullPathName() + "|" + String (f.getLastModificationTime().toMilliseconds()) + "|" + String (k);
        auto it = heard.find (key);
        if (it == heard.end())
        {
            if (heard.size() > 200) heard.clear();
            if (reader == nullptr) reader.reset (te::AudioFileUtils::createReaderFor (s.engine, f));
            it = heard.emplace (key, reader != nullptr ? stretch::listen (*reader, (double) k * chunk, jmin (len, (double) (k + 1) * chunk)) : std::vector<double>()).first;
        }
        for (double h : it->second) if (h >= from && h <= to && (out.empty() || h > out.back() + 0.02)) out.push_back (h);
    }
    return out;
}

static void write (Session& s, te::AudioClipBase& c, const std::vector<Pin>& p, const char* what)
{
    /* the engine makes its list of markers at the first look, and would put that into UNDO as a step of its own: taken back, it
       went on writing into a list that is in no song any more. So the list is there before the engine looks */
    if (! c.state.getChildWithName (ids::WARPTIME).getChildWithName (ids::WARPMARKERS).isValid())
    {
        const double len = lengthOf (c); ValueTree w (ids::WARPTIME), m (ids::WARPMARKERS);
        for (double t : { 0.0, len }) m.appendChild (te::createValueTree (ids::WARPMARKER, ids::sourceTime, t, ids::warpTime, t), nullptr);
        w.setProperty (ids::warpEndMarkerTime, len, nullptr); w.appendChild (m, nullptr);
        if (auto old = c.state.getChildWithName (ids::WARPTIME); old.isValid()) c.state.removeChild (old, nullptr);
        c.state.appendChild (w, nullptr);
    }
    auto& um = s.edit->getUndoManager(); um.beginNewTransaction (what);
    c.getWarpTimeManager();
    auto list = c.state.getChildWithName (ids::WARPTIME).getChildWithName (ids::WARPMARKERS);
    list.removeAllChildren (&um);
    for (auto& x : p) list.appendChild (te::createValueTree (ids::WARPMARKER, ids::sourceTime, x.src, ids::warpTime, x.at), &um);
    if (c.getTimeStretchMode() == te::TimeStretcher::disabled) c.setTimeStretchMode (te::TimeStretcher::soundtouchBetter);
    c.setWarpTime (! still (p));      /* pins that move nothing: it plays the recording itself */
    s.changed();
}

void pull (Session& s, te::AudioClipBase& c, double src, double to) { write (s, c, with (base (c), src, to), "Warp"); }

bool drop (Session& s, te::AudioClipBase& c, double src)
{
    auto p = base (c); const auto it = std::find_if (p.begin(), p.end(), [&] (const Pin& x) { return std::abs (x.src - src) < tiny && inside (c, x); });
    if (it == p.end()) return false;
    p.erase (it); write (s, c, p, "Warp: pin out"); return true;
}

void clear (Session& s, te::AudioClipBase& c) { const double len = lengthOf (c); write (s, c, { { 0, 0 }, { len, len } }, "Warp off"); }

int ontoGrid (Session& s, te::AudioClipBase& c, double grid)
{
    auto p = base (c); const auto [a, b] = seen (c); const double from = source (p, a), to = source (p, b);
    /* every hit has one line, and a line has one hit: the nearer one */
    std::map<int64, std::pair<double, double>> line;      /* the line: how far away, which hit */
    for (double h : hits (s, c, from, to))
    {
        const double beat = toBeat (c, place (p, h)); const auto n = (int64) std::llround (beat / grid); const double off = std::abs ((double) n * grid - beat);
        if (h < from + 0.03 || h > to - 0.03) continue;
        if (auto it = line.find (n); it == line.end() || off < it->second.first) line[n] = { off, h };
    }
    p.erase (std::remove_if (p.begin(), p.end(), [&c = c] (const Pin& x) { return inside (c, x); }), p.end());
    int n = 0;
    for (auto& [l, hit] : line)
    {
        const double at = toFile (c, (double) l * grid);
        if (at < a + 0.02 || at > b - 0.02) continue;
        p = with (std::move (p), hit.second, at); ++n;
    }
    if (n > 0) write (s, c, p, "Warp onto the grid");
    return n;
}
}
