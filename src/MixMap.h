/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* The mixer on any controller: its faders, knobs and buttons move the channels. Taught by moving them once, kept per device
 * (not in the song): fader 3 is the third channel in every song, BANK goes eight further.
 * This half runs on the MIDI threads (ClockIn.h `take` asks it for every message of a real port), so it works whatever track
 * is selected. The other half is src/MixMap.cpp (Session::mix...). No locks except while something is being taught. */
#pragma once
#include <juce_core/juce_core.h>
#include <array>
#include <atomic>

namespace mixmap
{
enum Kind { none = 0, volume, pan, mute, solo, arm, master, bankDown, bankUp, kinds };
enum Type { cc = 0, note, bend };
inline bool isButton (int kind) { return kind == mute || kind == solo || kind == arm || kind == bankDown || kind == bankUp; }

/* a control of a device: port (ClockIn.h numbers them), what it sends, its channel and number */
inline juce::uint32 keyOf (int port, int type, int channel, int number) { return 0x80000000u | (juce::uint32) ((port & 31) << 13 | (type & 3) << 11 | ((channel - 1) & 15) << 7 | (number & 127)); }

class Table
{
public:
    static Table& get() { static Table t; return t; }
    static constexpr int most = 160;
    struct Slot { std::atomic<juce::uint32> key { 0 }; std::atomic<int> value { -1 }, presses { 0 }, was { 0 }; };
    std::array<Slot, most> slots;
    std::atomic<int> used { 0 };

    /* teaching: the first control that really moves (a button: that is pressed) lands in `heard` */
    std::atomic<int> teaching { none };
    std::atomic<juce::uint32> heard { 0 };
    std::atomic<int> heardValue { 0 };
    void teach (int kind) { const juce::SpinLock::ScopedLockType l (lock); lastKey = 0; heard = 0; teaching = kind; }

    /* a MIDI thread: true = it is ours, not for the tracks */
    bool take (int port, const juce::uint8* d, int n)
    {
        if (n < 3) return false;
        const int st = d[0] & 0xf0, ch = (d[0] & 15) + 1;
        int type, number = d[1], value;                                       /* 0..16383 */
        if (st == 0xb0 && d[1] < 120) { type = cc; value = d[2] << 7 | d[2]; }
        else if (st == 0x90 || st == 0x80) { type = note; value = st == 0x90 && d[2] > 0 ? 16383 : 0; }
        else if (st == 0xe0) { type = bend; number = 0; value = d[1] | d[2] << 7; }
        else return false;
        const auto key = keyOf (port, type, ch, number);
        if (const int kind = teaching.load(); kind != none && (isButton (kind) ? type != bend : type != note))
        {
            const juce::SpinLock::ScopedLockType l (lock);
            if (isButton (kind)) { if (value > 8191) { heardValue = value; heard = key; } return true; }
            if (lastKey != key) { lastKey = key; low = high = value; }
            low = juce::jmin (low, value); high = juce::jmax (high, value);
            if (high - low >= 384) { heardValue = value; heard = key; }       /* three steps of 127: moved, not trembled */
            return true;
        }
        const int count = used.load (std::memory_order_acquire);
        for (int i = 0; i < count; ++i)
            if (auto& s = slots[(size_t) i]; s.key.load (std::memory_order_relaxed) == key)
            {
                if (value > 8191 && s.was.exchange (value) <= 8191) s.presses.fetch_add (1); else s.was = value;
                s.value.store (value, std::memory_order_release);
                return true;
            }
        return false;
    }
private:
    juce::SpinLock lock;
    juce::uint32 lastKey = 0; int low = 0, high = 0;
};
} // namespace mixmap
