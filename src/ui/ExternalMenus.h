/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* The three questions of an external synth, asked the same way everywhere (its panel, the inspector, the instrument menus):
 * on which MIDI port is it, on which channel does it listen, where does its sound come in. */
#pragma once
#include "../Session.h"

namespace extmenu
{
using namespace juce;
using After = std::function<void()>;
inline te::AudioTrack* find (Session& s, te::EditItemID id) { return dynamic_cast<te::AudioTrack*> (te::findTrackForID (*s.edit, id)); }

/* the instrument menus: every port is a synth you can put on a track */
inline void instruments (PopupMenu& m, Session& s, std::function<void (const PluginDescription*)> picked)
{
    PopupMenu sub;
    for (auto& p : s.externalPorts())
    {
        const auto user = s.externalUser (p, nullptr);
        sub.addItem (p + (user.isNotEmpty() ? "   (" + user + " plays on it: the next channel)" : String()), [picked, d = Session::externalDesc (p)] { picked (&d); });
    }
    if (sub.getNumItems() == 0) sub.addItem ("No MIDI output found: is the interface or the synth plugged in?", false, false, [] {});
    sub.addSeparator();
    sub.addItem ("Choose the port later", [picked, d = Session::externalDesc ({})] { picked (&d); });
    m.addSubMenu ("External synth  (your own, on a MIDI port)", sub);
}

inline void ports (PopupMenu& m, Session& s, te::AudioTrack& t, After after)
{
    auto* i = s.hardwareOf (t);
    const auto now = i != nullptr ? i->outputDevice.get() : String();
    m.addSectionHeader ("MIDI PORT  -  where its notes go out");
    const auto all = s.externalPorts();
    for (auto& p : all)
    {
        const auto user = s.externalUser (p, &t);
        m.addItem (p + (user.isNotEmpty() ? "   (" + user + " too)" : String()) + (s.isClockOut (p) ? "   (gets the clock)" : String()), true, p == now, [&s, id = t.itemID, p, after] {
            if (auto* x = find (s, id)) { newUndoStep (*s.edit, "External synth: port"); s.setHardwareOut (*x, p); s.say (Session::shortPort (p) + " plays " + x->getName() + " now, on " + (s.channelSetting (*x) > 0 ? "channel " + String (s.channelSetting (*x)) : String ("the channels as they are played"))); }
            if (after) after(); });
    }
    if (now.isNotEmpty() && ! all.contains (now)) m.addItem (now + "   (not plugged in)", false, true, [] {});
    if (all.isEmpty()) m.addItem ("No MIDI output found: is the interface or the synth plugged in?", false, false, [] {});
    if (now.isNotEmpty())
    {
        m.addSeparator();
        m.addItem ("Send it the clock too  (its sequencer and arpeggiator run with D4WN)", all.contains (now), s.isClockOut (now), [&s, now, after] { s.setClockOut (now, ! s.isClockOut (now)); if (after) after(); });
    }
}

inline void channels (PopupMenu& m, Session& s, te::AudioTrack& t, After after)
{
    const int now = s.channelSetting (t);
    auto set = [&s, id = t.itemID, after] (int ch) { return [&s, id, after, ch] { if (auto* x = find (s, id)) s.setChannel (*x, ch); if (after) after(); }; };
    m.addSectionHeader ("CHANNEL  -  the same number as in the synth");
    for (int ch = 1; ch <= 16; ++ch) m.addItem ("Channel " + String (ch), true, now == ch, set (ch));
    m.addSeparator();
    m.addItem ("As it is played  (MPE: every note on a channel of its own)", true, now == 0, set (0));
}

inline void inputs (PopupMenu& m, Session& s, te::AudioTrack& t, After after)
{
    auto* i = s.hardwareOf (t);
    const auto now = i != nullptr ? i->inputDevice.get() : String();
    auto set = [&s, id = t.itemID, after] (const String& in) { return [&s, id, after, in] {
        if (auto* x = find (s, id)) { newUndoStep (*s.edit, "External synth: sound in"); s.setHardwareIn (*x, in); s.say (in.isEmpty() ? x->getName() + " only gets notes, its sound stays outside" : x->getName() + " is heard through " + in); }
        if (after) after(); }; };
    m.addSectionHeader ("SOUND IN  -  where you plugged its audio cable in");
    const auto all = s.audioInputs();
    for (auto& in : all) m.addItem (in, true, in == now, set (in));
    if (now.isNotEmpty() && ! all.contains (now)) m.addItem (now + "   (not there)", false, true, [] {});
    if (all.isEmpty()) m.addItem ("No sound inputs found: SETUP > AUDIO", false, false, [] {});
    m.addSeparator();
    m.addItem ("None: only notes, it is heard outside of D4WN", true, now.isEmpty(), set ({}));
}
}
