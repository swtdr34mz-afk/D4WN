/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* What D4WN takes from a MIDI input (SETUP > CONTROLLERS), three switches per port:
 *   NOTES   keys, pads, pitch bend, pressure, mod wheel, pedals, the bends and slides of an MPE keyboard
 *   KNOBS   every other controller, program changes, PLAY / STOP / REC (MMC)
 *   SYNC    D4WN follows its MIDI clock: tempo, START, STOP, CONTINUE and the song position. One port at a time.
 * The engine asks `filter` for every message (tools/engine_patch.cmake, PhysicalMidiInputDevice::d4wnFilter). A clock is
 * never passed on to the tracks, but every port's is read: SETUP says which device sends one, before you ask for it. */
#pragma once
#include "Common.h"
#include "OneChannel.h"
#include "MixMap.h"

namespace midiuse
{
enum { notes = 1, knobs = 2, sync = 4, usual = notes | knobs };

/* a MIDI message: which switch lets it in (0: always) */
inline int kindOf (const juce::uint8* d, int n)
{
    if (n < 1) return 0;
    const int st = d[0] & 0xf0, ch = (d[0] & 15) + 1;
    if (d[0] >= 0xf8 || d[0] == 0xf1 || d[0] == 0xf2 || d[0] == 0xf3) return sync;
    if (d[0] == 0xf0) return n >= 6 && d[1] == 0x7f && d[3] == 0x06 ? knobs : 0;
    if (st == 0x80 || (st == 0x90 && n > 2 && d[2] == 0)) return 0;             /* a key let go always counts: nothing hangs when the switch goes off */
    if (st == 0x90 || st == 0xa0 || st == 0xd0 || st == 0xe0) return notes;
    if (st == 0xc0) return knobs;
    const int cc = n > 1 ? d[1] : 0;
    const bool plays = cc == 1 || cc == 2 || cc == 4 || cc == 6 || cc == 11 || cc == 38 || (cc >= 64 && cc <= 69) || cc == 88 || (cc >= 98 && cc <= 101)
                    || (cc == 74 && ch > 1 && ch < 16);                         /* (MPE: the slide, on a channel of its own) */
    return cc >= 120 ? 0 : plays ? notes : knobs;
}

/* the clock of one device. message(): its MIDI thread, state(): any other */
class Clock
{
public:
    struct State { bool there = false, running = false; double bpm = 0, beat = 0; int starts = 0, stops = 0, heard = 0; };

    void message (const juce::uint8* d, int n, double now)
    {
        const juce::SpinLock::ScopedLockType l (lock);
        switch (d[0])
        {
            case 0xf8:
                if (count > 0 && now - at[(size_t) ((count - 1) % size)] > 0.5) count = 0;      /* it was away */
                at[(size_t) (count % size)] = now; ++count;
                if (armed) { armed = false; running = true; ticks = 0; } else if (running) ++ticks;
                break;
            case 0xfa: base = 0; armed = true; running = false; ++starts; break;
            case 0xfb: armed = true; running = false; ++starts; break;
            case 0xfc: if (running) base += (double) (ticks + 1) / 24.0; running = armed = false; ++stops; break;
            case 0xf2: if (n > 2 && ! running) base = (double) (d[1] | (d[2] << 7)) / 4.0; break;
            default: break;
        }
    }

    State state (double now) const
    {
        const juce::SpinLock::ScopedLockType l (lock);
        State s; s.starts = starts; s.stops = stops; s.heard = count; s.beat = base; s.running = running || armed;
        if (count < 7) return s;
        double step = 0, last = 0;
        fit (juce::jmin (count, size), step, last);
        if (count > 24)       /* the tempo has just changed: only the last beat counts */
        {
            double s2 = 0, l2 = 0; fit (24, s2, l2);
            if (std::abs (s2 / step - 1.0) > 0.01) { step = s2; last = l2; }
        }
        s.there = now - at[(size_t) ((count - 1) % size)] < 0.5 && step > 0.002;
        if (step > 0) s.bpm = 60.0 / (step * 24.0);
        if (running) s.beat = base + (double) ticks / 24.0 + (s.there ? (now - last) / step / 24.0 : 0.0);
        return s;
    }

private:
    static constexpr int size = 96;
    /* a straight line through the last n ticks: one that came late over USB does not move it */
    void fit (int n, double& step, double& last) const
    {
        const double t0 = at[(size_t) ((count - 1) % size)];
        double sx = 0, sy = 0, sxx = 0, sxy = 0;
        for (int i = 0; i < n; ++i) { const double x = -i, y = at[(size_t) ((count - 1 - i) % size)] - t0; sx += x; sy += y; sxx += x * x; sxy += x * y; }
        const double dn = n * sxx - sx * sx;
        step = dn != 0 ? (n * sxy - sx * sy) / dn : 0; last = t0 + (sy - step * sx) / n;
    }
    juce::SpinLock lock;
    std::array<double, size> at {};
    int count = 0, starts = 0, stops = 0; juce::int64 ticks = 0;
    bool armed = false, running = false; double base = 0;
};

/* the clocks by port name (message thread); a device knows its number: use | (number + 1) << 8 */
constexpr int maxClocks = 32;
inline Clock& clock (int i) { static std::array<Clock, maxClocks> c; return c[(size_t) juce::jlimit (0, maxClocks - 1, i)]; }
inline int clockOf (const juce::String& port)
{
    static juce::StringArray names;
    if (const int i = names.indexOf (port); i >= 0) return i;
    if (names.size() >= maxClocks) return maxClocks - 1;
    names.add (port); return names.size() - 1;
}

/* the channels of each port's notes (OneChannel.h), numbered like the clocks */
inline OneChannel& channels (int i) { static std::array<OneChannel, maxClocks> c; return c[(size_t) juce::jlimit (0, maxClocks - 1, i)]; }

/* the MIDI thread: true = not for the tracks. onClock: START, STOP, CONTINUE came */
inline std::atomic<juce::AsyncUpdater*>& onClock() { static std::atomic<juce::AsyncUpdater*> a { nullptr }; return a; }
inline bool take (int use, juce::MidiMessage& m)
{
    const auto* d = m.getRawData(); const int n = m.getRawDataSize();
    const int kind = kindOf (d, n);
    if (kind == sync)
    {
        const double now = juce::Time::getMillisecondCounterHiRes() * 0.001, stamp = m.getTimeStamp();
        if (const int c = (use >> 8) - 1; c >= 0) clock (c).message (d, n, stamp > now - 0.05 && stamp <= now ? stamp : now);
        if ((use & sync) != 0 && d[0] >= 0xfa && d[0] <= 0xfc) if (auto* a = onClock().load()) a->triggerAsyncUpdate();
        return true;
    }
    if (kind != 0 && (use & kind) == 0) return true;
    if (const int c = (use >> 8) - 1; c >= 0 && mixmap::Table::get().take (c, d, n)) return true;      /* the mixer's: a taught fader or button */
    if (const int c = (use >> 8) - 1; c >= 0)
        if (const int ch = channels (c).map (d, n, juce::Time::getMillisecondCounterHiRes()); ch > 0 && ch != m.getChannel()) m.setChannel (ch);
    return false;
}
} // namespace midiuse
