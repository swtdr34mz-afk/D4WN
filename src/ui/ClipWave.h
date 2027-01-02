/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* an audio clip's wave: drawn from the recording itself, pin by pin, so a clip that is warped or stretched looks right at once and
   not when its new file is there */
#pragma once
#include "../Warp.h"

namespace clipwave
{
inline bool plain (te::AudioClipBase& c) { return ! c.getIsReversed() && ! c.isLooping() && c.getOriginalFile().existsAsFile(); }
inline te::AudioFile file (te::Engine& e, te::AudioClipBase& c) { return plain (c) ? te::AudioFile (e, c.getOriginalFile()) : c.getPlaybackFile(); }

/* the clip's picture for its file; another file (turned round, say): a new one */
inline te::SmartThumbnail& of (std::unique_ptr<te::SmartThumbnail>& th, te::Engine& e, te::AudioClipBase& c, Component& on)
{
    auto f = file (e, c);
    if (th == nullptr) th = std::make_unique<te::SmartThumbnail> (e, f, on, &c.edit);
    else if (th->file.getFile() != f.getFile()) th->setNewFile (f);
    return *th;
}

/* `as`: the pins as they will be (one in the hand) */
inline void draw (Graphics& g, te::SmartThumbnail& th, te::AudioClipBase& c, Rectangle<float> body, float gain, const std::vector<warp::Pin>* as = nullptr)
{
    const auto pos = c.getPosition();
    if (! plain (c)) { th.drawChannels (g, body.toNearestInt(), te::TimeRange (te::TimePosition() + pos.getOffset(), pos.getLength()), gain); return; }
    const auto parts = warp::pieces (c, as != nullptr ? *as : warp::pins (c)); if (parts.empty()) return;
    const double b0 = parts.front().b0, all = jmax (1.0e-6, parts.back().b1 - b0); const auto whole = body.toNearestInt(); const auto seen = g.getClipBounds();
    auto x = [&] (double b) { return whole.getX() + roundToInt ((b - b0) / all * (double) whole.getWidth()); };
    for (auto& q : parts)
    {
        const Rectangle<int> r (x (q.b0), whole.getY(), x (q.b1) - x (q.b0), whole.getHeight());
        if (r.getWidth() <= 0 || q.s1 <= q.s0 || ! r.intersects (seen)) continue;
        th.drawChannels (g, r, te::TimeRange (te::TimePosition::fromSeconds (q.s0), te::TimePosition::fromSeconds (q.s1)), gain);
    }
}
}
