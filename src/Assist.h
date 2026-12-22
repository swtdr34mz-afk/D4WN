/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* ASSIST in the song: lets a channel's EQ listen, thinks in the background (ChannelAssist.h) and writes the settings
 * into the channel's own EQ, compressor and gate. ON and OFF swap two sets of settings, so OFF is exactly the sound
 * from before, and whatever is turned by hand while it is on is still there when it comes back. */
#pragma once
#include "Common.h"
#include "ChannelAssist.h"

class Session;

class Assistant : private Timer
{
public:
    explicit Assistant (Session&);
    ~Assistant() override;

    enum class State { idle, listening, thinking };
    State state() const { return st; }
    bool busyWith (te::AudioTrack& t) const { return st != State::idle && t.itemID == who; }
    float seconds() const;
    float bar (int i) const;                         /* what it has heard so far, for the picture */

    void listen (te::AudioTrack&, int kind);
    void setKind (int k) { kind = k; }               /* changed its mind while it listens */
    int listeningKind() const { return kind; }
    void cancel();
    /* the song is about to go: let go of it without touching it */
    void forget();

    /* what a channel has */
    static bool used (te::AudioTrack&);              /* it was listened to and there is something to switch */
    static bool isOn (te::AudioTrack&);
    static int kindOf (te::AudioTrack&);
    int guessKind (te::AudioTrack&) const;
    static float amount (te::AudioTrack&);
    static assist::Result resultOf (te::AudioTrack&);
    static bool heardGood (te::AudioTrack&);         /* it listened and found nothing to do */
    void setOn (te::AudioTrack&, bool);
    void setAmount (te::AudioTrack&, float, bool newStep);
    void apply (te::AudioTrack&, const assist::Result&, float amount);

    std::function<void()> onChange;
    String problem;                                  /* why the last try came to nothing */
private:
    Session& s;
    State st = State::idle;
    te::EditItemID who;
    int kind = 0;
    bool wasOff = false;
    int patience = 0;
    std::shared_ptr<std::atomic<bool>> stale = std::make_shared<std::atomic<bool>> (false);
    te::AudioTrack* track() const;
    void endListening();
    void timerCallback() override;
    String snapshot (te::AudioTrack&) const;
    void restore (te::AudioTrack&, const String&);
    void write (te::AudioTrack&, const assist::Settings&);
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Assistant)
};
