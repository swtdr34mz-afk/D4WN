/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
#include "Stretch.h"
#include "StretchDsp.h"

namespace te = tracktion::engine;
using namespace juce;

namespace stretch
{
std::vector<double> listen (AudioFormatReader& r, double from, double to)
{
    std::vector<double> out; const double sr = r.sampleRate; if (sr <= 0 || r.lengthInSamples < 512) return out;
    static constexpr double chunk = 20.0, before = 0.1;      /* (a little of what came before: a hit right at the seam is one, the seam itself is none) */
    for (double a = from; a < to; a += chunk)
    {
        const double lead = jmin (before, a); const auto start = (int64) ((a - lead) * sr); const int n = (int) jmin ((int64) ((jmin (chunk, to - a) + lead + 0.05) * sr), r.lengthInSamples - start); if (n < 512) break;
        AudioBuffer<float> b ((int) jlimit (1u, 2u, r.numChannels), n); r.read (&b, 0, n, start, true, true);
        if (b.getNumChannels() > 1) { b.addFrom (0, 0, b, 1, 0, n); b.applyGain (0, 0, n, 0.5f); }
        for (int h : hits (b.getReadPointer (0), n, sr))
            if (const double t = (double) (start + h) / sr; (h > 8 || start == 0) && t >= a && t < jmin (to, a + chunk) && (out.empty() || t > out.back() + 0.02)) out.push_back (t);
    }
    return out;
}

static std::optional<bool> render (const te::AudioClipBase::ProxyRenderingInfo& info, te::Engine& engine, const te::AudioFile& source, te::AudioFileWriter& writer, ThreadPoolJob* job, std::atomic<float>& progress)
{
    const auto& list = info.audioSegmentList->getSegments(); const double sr = source.getSampleRate(); const int chans = source.getNumChannels();
    if (sr <= 0 || chans < 1) return {};
    for (auto& s : list) if (std::abs (s.getTranspose()) > 1.0e-4f) return {};      /* (another pitch: the engine's own) */
    std::unique_ptr<AudioFormatReader> reader (te::AudioFileUtils::createReaderFor (engine, source.getFile())); if (reader == nullptr) return {};

    /* the engine's parts, without the bit they hang over for its crossfades */
    std::vector<Piece> p; bool moved = false; double a = 1.0e18, b = 0;
    for (int i = 0; i < list.size(); ++i)
    {
        const auto& s = list.getReference (i); Piece q; q.o0 = s.getRange().getStart().inSeconds() * sr; q.o1 = s.getRange().getEnd().inSeconds() * sr; q.s0 = (double) s.getSampleRange().getStart();
        const double ratio = q.o1 - q.o0 > 1.0 ? (double) s.getSampleRange().getLength() / (q.o1 - q.o0) : (double) s.getStretchRatio();
        if (i + 1 < list.size()) q.o1 = jmin (q.o1, list.getReference (i + 1).getRange().getStart().inSeconds() * sr);
        q.s1 = q.s0 + (q.o1 - q.o0) * ratio;
        if (i + 1 < list.size()) if (const double next = (double) list.getReference (i + 1).getSampleRange().getStart(); std::abs (next - q.s1) < 200.0) q.s1 = next;      /* (no gap from rounding) */
        moved = moved || std::abs ((q.s1 - q.s0) - (q.o1 - q.o0)) > 2.0; a = jmin (a, q.s0); b = jmax (b, q.s1); p.push_back (q);
    }
    std::vector<double> bangs; if (moved) for (double t : listen (*reader, jmax (0.0, a / sr), b / sr)) bangs.push_back (t * sr);

    const auto total = (int64) (1 + (int) (info.clipTime.getLength().inSeconds() * sr / 1024)) * 1024; int64 done = 0; AudioBuffer<float> out;
    Renderer r ([&] (int64_t at, int n, float* const* to) { AudioBuffer<float> view (to, chans, n); reader->read (&view, 0, n, at, true, true); }, chans, sr);
    return r.run (p, bangs, total, [&] (const float* const* x, int n) {
        if (job != nullptr && job->shouldExit()) return false;
        out.setSize (chans, n, false, false, true); for (int c = 0; c < chans; ++c) out.copyFrom (c, 0, x[c], n);
        done += n; progress = (float) done / (float) jmax ((int64) 1, total); return writer.appendBuffer (out, n); });
}

void install() { te::AudioClipBase::ProxyRenderingInfo::d4wnStretch = render; }
}
