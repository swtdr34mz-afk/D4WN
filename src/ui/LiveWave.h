/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* The wave of a recording while it is still being recorded. The engine hands every block that goes into the file to a "thumbnail"
 * (RecordingThumbnailManager); the one it makes by itself keeps only the last block of every 1024 samples, so it misses peaks.
 * This one keeps the lowest and the highest sample of every 128, and of every 64 of those for a long take seen from far away. */
#pragma once
#include "../Common.h"

namespace livewave
{
class Wave : public AudioThumbnail
{
public:
    static constexpr int fine = 128, coarse = 64;
    struct MinMax { float lo = 0, hi = 0; void add (MinMax o) { lo = jmin (lo, o.lo); hi = jmax (hi, o.hi); } };
    Wave (int samples, AudioFormatManager& f, AudioThumbnailCache& c) : AudioThumbnail (samples, f, c) {}

    void reset (int numChannels, double sampleRate, int64 total) override
    {
        AudioThumbnail::reset (numChannels, sampleRate, total);
        const SpinLock::ScopedLockType l (lock);
        rate = sampleRate; count = 0; silent = 0; chans = jlimit (1, 2, numChannels);
        for (auto& c : ch) { c.a.clear(); c.b.clear(); c.a.reserve (60 * 48000 / fine); }
    }
    /* on the engine's writing thread */
    void addBlock (int64 start, const AudioBuffer<float>& in, int offset, int num) override
    {
        const SpinLock::ScopedLockType l (lock);
        const int have = jmin (chans, in.getNumChannels());
        /* begun in the middle of the song (MERGE begins anew every time the LOOP comes round): the engine fills what it missed with silence */
        if (start == 0 && num > rate * 0.1 && in.getMagnitude (offset, num) <= 0) silent = num;
        for (int done = 0; done < num;)
        {
            const int64 at = start + done;
            const int n = (int) jmin ((int64) (num - done), fine - at % fine);
            for (int c = 0; c < have; ++c)
            {
                const auto r = FloatVectorOperations::findMinAndMax (in.getReadPointer (c, offset + done), n);
                put (ch[c].a, (size_t) (at / fine), { jmin (0.0f, r.getStart()), jmax (0.0f, r.getEnd()) });
                put (ch[c].b, (size_t) (at / fine / coarse), { jmin (0.0f, r.getStart()), jmax (0.0f, r.getEnd()) });
            }
            done += n;
        }
        count = start + num;
    }
    double seconds() const { const SpinLock::ScopedLockType l (lock); return rate > 0 ? (double) count / rate : 0.0; }
    double lead() const { const SpinLock::ScopedLockType l (lock); return rate > 0 ? (double) silent / rate : 0.0; }      /* nothing was recorded before that */
    int channels() const { return chans; }
    /* one column of the picture for every step of `per` seconds, `num` of them, the first at the step `first` */
    void columns (int c, int64 first, int num, double per, std::vector<MinMax>& out) const
    {
        out.assign ((size_t) jmax (0, num), {});
        const SpinLock::ScopedLockType l (lock);
        if (! isPositiveAndBelow (c, chans) || rate <= 0) return;
        const bool far = per * rate > fine * coarse * 2.0;
        const auto& v = far ? ch[c].b : ch[c].a;
        const double step = per * rate / (far ? fine * coarse : fine);
        for (int i = 0; i < num; ++i)
        {
            const double from = (double) (first + i) * step;
            if (from < 0) continue;
            for (auto k = (size_t) from; k < jmin (v.size(), jmax ((size_t) from + 1, (size_t) std::ceil (from + step))); ++k) out[(size_t) i].add (v[k]);
        }
    }

private:
    static void put (std::vector<MinMax>& v, size_t i, MinMax m) { if (i >= v.size()) v.resize (i + 1); v[i].add (m); }
    struct Channel { std::vector<MinMax> a, b; } ch[2];
    mutable SpinLock lock;
    double rate = 0; int64 count = 0, silent = 0; int chans = 1;
};

/* what goes into the file for this track (or slot) right now */
struct Take
{
    te::RecordingThumbnailManager::Thumbnail::Ptr keep;
    Wave* wave = nullptr;
    File file;
    double from = 0;                 /* the moment in the song it began, in seconds, a LOOP not counted */
    explicit operator bool() const { return wave != nullptr && wave->seconds() > 0; }
};
inline Take of (te::Edit& e, te::EditItemID target)
{
    for (auto* in : e.getAllInputDevices())
    {
        if (! in->isRecording (target)) continue;
        const File f = in->getRecordingFile (target);
        if (f == File()) continue;
        Take t; t.file = f; t.keep = e.engine.getRecordingThumbnailManager().getThumbnailFor (f);
        if (t.keep != nullptr) { t.wave = dynamic_cast<Wave*> (t.keep->thumb.get()); t.from = t.keep->punchInTime.inSeconds(); }
        if (t.wave != nullptr) return t;
    }
    return {};
}

/* a stretch of the take on the song: where it lies (seconds of the song) and which part of the take that is */
struct Part { double song = 0, at = 0, len = 0; bool old = false; };
/* once round the LOOP the take lies on itself: the round of now, and what is left of the one before to the right of it.
   lead: the silence it begins with, not shown. head: the playhead, the wave of now never runs ahead of it */
inline std::vector<Part> parts (double from, double len, bool looping, double a, double b, double lead = 0, double head = -1)
{
    const double round = b - a;
    auto upTo = [head] (double song, double l) { return head >= song && head < song + l ? head - song : l; };
    auto loud = [lead] (std::vector<Part> v) {
        for (auto& p : v) if (const double d = jlimit (0.0, p.len, lead - p.at); d > 0) { p.song += d; p.at += d; p.len -= d; }
        v.erase (std::remove_if (v.begin(), v.end(), [] (const Part& p) { return p.len <= 1.0e-6; }), v.end());
        return v; };
    if (! looping || round < 0.05 || from >= b || from + len <= b) return loud ({ { from, 0.0, upTo (from, len), false } });
    const double over = from + len - b, k = std::floor (over / round), start = (b - from) + k * round, done = upTo (a, len - start);
    const double before = k > 0 ? a : from, beforeAt = k > 0 ? start - round : 0.0;
    std::vector<Part> out;
    const double cut = jmax (before, a + done);      /* what is new covers what was there */
    if (cut < b) out.push_back ({ cut, beforeAt + (cut - before), b - cut, true });
    out.push_back ({ a, start, done, false });
    return loud (std::move (out));
}

/* the wave between x0 (the take's second `at`) and x0 + len * pps. Its columns are counted from the take's start, so they
   do not shimmer while the song glides by. The last of it is the brightest */
inline void draw (Graphics& g, const Wave& w, Rectangle<float> body, float x0, double at, double len, double pps, Colour calm, Colour hot, bool glow)
{
    if (pps <= 0 || len <= 0 || body.getHeight() < 3) return;
    const auto see = g.getClipBounds().toFloat();
    const double per = 1.0 / pps;
    const int64 first = (int64) std::floor (at * pps + jmax (0.0, (double) (see.getX() - 1.0f - x0)));
    const int64 last = (int64) std::ceil (at * pps + jmin (len * pps, (double) (see.getRight() + 1.0f - x0)));
    const int num = (int) jlimit ((int64) 0, (int64) 8000, last - first);
    if (num <= 0) return;
    std::vector<Wave::MinMax> col;
    const float each = body.getHeight() / (float) w.channels(), end = x0 + (float) (len * pps);
    for (int c = 0; c < w.channels(); ++c)
    {
        w.columns (c, first, num, per, col);
        const float mid = body.getY() + ((float) c + 0.5f) * each, half = each * 0.5f;
        RectangleList<float> wave, loud;
        for (int i = 0; i < num; ++i)
        {
            const float x = x0 + (float) ((double) (first + i) - at * pps);
            const float hi = jmin (1.0f, col[(size_t) i].hi) * half, lo = jmax (-1.0f, col[(size_t) i].lo) * half;
            Rectangle<float> r (x, mid - hi, 1.0f, jmax (1.0f, hi - lo));
            (col[(size_t) i].hi > 0.995f || col[(size_t) i].lo < -0.995f ? loud : wave).addWithoutMerging (r);
        }
        if (glow) g.setGradientFill (ColourGradient (calm, end - 110.0f, 0, hot, end, 0, false)); else g.setColour (calm);
        g.fillRectList (wave);
        g.setColour (Colour (0xffff2f2f)); g.fillRectList (loud);      /* too loud: it is cut off there */
    }
}

/* the waves just recorded, for the moment until the finished clip has read its own */
struct Fresh
{
    std::vector<Take> takes;
    void keep (const Take& t) { for (auto& x : takes) if (x.file == t.file) return; takes.push_back (t); if (takes.size() > 16) takes.erase (takes.begin()); }
    const Wave* of (const File& f) const { for (auto& x : takes) if (x.file == f) return x.wave; return nullptr; }
    void clear() { takes.clear(); }
};
}
