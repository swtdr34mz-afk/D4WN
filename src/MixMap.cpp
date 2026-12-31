/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* The mixer on any controller (MixMap.h), the message thread's half: teaching, what is kept, and moving the channels. */
#include "Session.h"
#include "MixMap.h"
#include "ClockIn.h"

namespace
{
/* one taught control. The device by its name: "2- nanoKONTROL2" is the same one in another USB socket */
struct Taught { String port; int type = 0, channel = 1, number = 0, kind = 0, index = 0; float last = -1.0f; bool picked = false; int presses = 0; };
String plainPort (const String& p)
{
    const auto digits = p.initialSectionContainingOnly ("0123456789");
    return (digits.isNotEmpty() && p.substring (digits.length()).startsWith ("- ") ? p.substring (digits.length() + 2) : p).trim();
}
const char* const kindNames[] = { "", "FADER", "PAN", "MUTE", "SOLO", "REC", "MASTER", "BANK DOWN", "BANK UP" };
}

struct Session::MixState
{
    std::vector<Taught> all;
    std::vector<juce::uint32> keys;             /* as in the table */
    StringArray portsSeen;
    int bank = 0;
    int kind = 0, index = 0; bool row = false; uint32 since = 0; std::vector<juce::uint32> done;      /* teaching */
};

Session::MixState& Session::mix() const { if (mixState == nullptr) mixState = std::make_shared<MixState>(); return *mixState; }

/* the channels as the mixer shows them: the returns are not among them, they stand by the master */
Array<te::AudioTrack*> Session::mixChannels() const
{
    Array<te::AudioTrack*> out;
    for (auto* t : tracks()) if (! isReturnTrack (*t)) out.add (t);
    return out;
}

void Session::mixWrite()
{
    StringArray lines;
    for (auto& t : mix().all) lines.add (String (t.kind) + " " + String (t.index) + " " + String (t.type) + " " + String (t.channel) + " " + String (t.number) + " " + t.port);
    controllerSettings().setValue ("mixer", lines.joinIntoString ("\n"));
    controllerSettings().setValue ("mixerPorts", mix().portsSeen.joinIntoString ("\n"));
    controllerSettings().saveIfNeeded();
}

/* the table the MIDI threads read, for the devices that are there now */
void Session::mixPublish()
{
    auto& t = mixmap::Table::get();
    auto& m = mix();
    t.used = 0; m.keys.clear();
    int n = 0;
    StringArray here; for (auto& p : midiPorts()) here.add (p.name);
    for (auto& x : m.all)
    {
        m.keys.push_back (0);
        for (auto& p : here)
            if (plainPort (p) == x.port && n < mixmap::Table::most)
            {
                auto& s = t.slots[(size_t) n++];
                m.keys.back() = mixmap::keyOf (midiuse::clockOf (p), x.type, x.channel, x.number);
                s.key = m.keys.back(); s.value = -1; s.was = 0; s.presses = 0; x.presses = 0;
                break;
            }
    }
    t.used.store (n, std::memory_order_release);
}

/* at the start and whenever a device comes or goes. A layout that is known and documented is there without teaching, once */
void Session::mixScan()
{
    auto& m = mix();
    if (! m.portsSeen.contains ("read"))
    {
        m.all.clear(); m.portsSeen = StringArray::fromLines (controllerSettings().getValue ("mixerPorts")); m.portsSeen.addIfNotAlreadyThere ("read"); m.portsSeen.removeEmptyStrings();
        for (auto& l : StringArray::fromLines (controllerSettings().getValue ("mixer")))
        {
            const auto w = StringArray::fromTokens (l, " ", {});
            if (w.size() < 6) continue;
            Taught t; t.kind = w[0].getIntValue(); t.index = w[1].getIntValue(); t.type = w[2].getIntValue(); t.channel = w[3].getIntValue(); t.number = w[4].getIntValue(); t.port = w.joinIntoString (" ", 5);
            if (t.kind > mixmap::none && t.kind < mixmap::kinds && t.index >= 0 && t.index < 128) m.all.push_back (t);
        }
    }
    bool fresh = false;
    for (auto& p : midiPorts())
    {
        const auto name = plainPort (p.name);
        if (m.portsSeen.contains (name) || ! name.containsIgnoreCase ("nanokontrol2")) continue;
        m.portsSeen.add (name); fresh = true;
        auto put = [&] (int kind, int index, int number) { Taught t; t.port = name; t.kind = kind; t.index = index; t.number = number; m.all.push_back (t); };
        for (int i = 0; i < 8; ++i) { put (mixmap::volume, i, i); put (mixmap::solo, i, 32 + i); put (mixmap::mute, i, 48 + i); put (mixmap::arm, i, 64 + i); }
        put (mixmap::bankDown, 0, 58); put (mixmap::bankUp, 0, 59);
    }
    if (fresh) mixWrite();
    mixPublish();
}

/* ------------------------------------------------------------------------------- teaching --- */
/* row: one after the other, from the first channel on, until nothing new has moved for a while */
void Session::mixTeach (int kind, int index, bool row)
{
    auto& m = mix();
    m.kind = kind; m.index = index; m.row = row; m.since = Time::getMillisecondCounter(); m.done.clear();
    mixmap::Table::get().teach (kind);
    mixAsk();
}

void Session::mixTeachStop() { mix().kind = 0; mixmap::Table::get().teach (mixmap::none); }
bool Session::mixTeaching() const { return mix().kind != 0; }

void Session::mixAsk()
{
    auto& m = mix();
    const bool button = mixmap::isButton (m.kind);
    const auto ts = mixChannels();
    const String what = m.kind == mixmap::master ? String ("the MASTER") : m.kind == mixmap::bankDown ? String ("BANK, back") : m.kind == mixmap::bankUp ? String ("BANK, on")
                      : (m.kind == mixmap::volume ? String() : String (kindNames[m.kind]) + " of ") + "channel " + String (m.index + 1) + (! m.row && isPositiveAndBelow (m.index, ts.size()) ? " (" + ts[m.index]->getName() + ")" : String());
    say ("TEACH: " + String (button ? "press the button" : "move the fader or knob") + " for " + what + (m.row && ! m.done.empty() ? ", or wait: done" : ""));
}

void Session::mixForget (int kind, int index)
{
    auto& all = mix().all;
    all.erase (std::remove_if (all.begin(), all.end(), [&] (const Taught& t) { return kind == 0 || (t.kind == kind && (index < 0 || t.index == index)); }), all.end());
    mixWrite(); mixPublish(); changed();
}

int Session::mixCount (int kind) const { int n = 0; for (auto& t : mix().all) n += kind == 0 || t.kind == kind ? 1 : 0; return n; }

String Session::mixSummary() const
{
    StringArray out;
    const std::pair<int, const char*> say1[] = { { mixmap::volume, "fader" }, { mixmap::pan, "pan" }, { mixmap::mute, "mute" }, { mixmap::solo, "solo" }, { mixmap::arm, "rec" } };
    for (auto& [k, name] : say1) if (const int n = mixCount (k); n > 0) out.add (String (n) + " " + name + (n > 1 && k != mixmap::arm ? "s" : ""));
    if (mixCount (mixmap::master) > 0) out.add ("master");
    if (mixCount (mixmap::bankDown) + mixCount (mixmap::bankUp) > 0) out.add ("bank");
    return out.joinIntoString (", ");
}

/* one bank is as wide as the row of faders (8, or what was taught) */
int Session::mixBankSize() const { int most = 0; for (auto& t : mix().all) if (! (t.kind >= mixmap::master)) most = jmax (most, t.index + 1); return most > 0 ? most : 8; }
void Session::mixGoBank (int by)
{
    auto& m = mix();
    const int w = mixBankSize(), n = mixChannels().size();
    m.bank = jlimit (0, jmax (0, (n - 1) / w), m.bank + by);
    for (auto& t : m.all) { t.picked = false; t.last = -1.0f; }
    say ("FADERS: channels " + String (m.bank * w + 1) + " - " + String (jmin (n, (m.bank + 1) * w)));
    changed();
}

/* which fader of a controller moves this channel now: 1, 2 ... or 0 */
int Session::mixFaderOf (const te::AudioTrack& t) const
{
    const int at = mixChannels().indexOf (const_cast<te::AudioTrack*> (&t)) - mix().bank * mixBankSize();
    auto& m = mix();
    if (at >= 0) for (size_t i = 0; i < m.all.size() && i < m.keys.size(); ++i) if (m.keys[i] != 0 && m.all[i].kind == mixmap::volume && m.all[i].index == at) return at + 1;      /* (only of a device that is there) */
    return 0;
}

bool Session::mixPickUp() const { return controllerSettings().getBoolValue ("mixerPickUp", true); }
void Session::setMixPickUp (bool on) { controllerSettings().setValue ("mixerPickUp", on); for (auto& t : mix().all) t.picked = false; }

/* -------------------------------------------------------------------- 60 times a second --- */
void Session::mixTick()
{
    if (edit == nullptr) return;
    auto& table = mixmap::Table::get();
    auto& m = mix();
    if (m.kind != 0)
    {
        const auto now = Time::getMillisecondCounter();
        if (const auto key = table.heard.exchange (0); key != 0 && std::find (m.done.begin(), m.done.end(), key) == m.done.end())
        {
            Taught t; t.type = (int) (key >> 11) & 3; t.channel = ((int) (key >> 7) & 15) + 1; t.number = (int) key & 127; t.kind = m.kind; t.index = m.index;
            for (auto& p : midiPorts()) if (midiuse::clockOf (p.name) == (int) ((key >> 13) & 31)) t.port = plainPort (p.name);
            if (m.row && m.done.empty()) m.all.erase (std::remove_if (m.all.begin(), m.all.end(), [&] (const Taught& o) { return o.kind == t.kind && o.port == t.port; }), m.all.end());
            /* what this control did before, and what did this job before on this device, is over (two controllers can stand side by side) */
            m.all.erase (std::remove_if (m.all.begin(), m.all.end(), [&] (const Taught& o) { return (o.port == t.port && o.type == t.type && o.channel == t.channel && o.number == t.number) || (o.kind == t.kind && o.index == t.index && o.port == t.port); }), m.all.end());
            t.picked = ! m.row;            /* a single one: it is in the hand, it takes over at once */
            m.all.push_back (t); m.done.push_back (key); m.since = now;
            m.portsSeen.addIfNotAlreadyThere (t.port);
            mixWrite(); mixPublish();
            const String name = m.kind >= mixmap::master ? String (kindNames[m.kind]) : String (kindNames[m.kind]) + " " + String (m.index + 1);
            if (! m.row || m.index >= 31) { mixTeachStop(); say (name + " is taught" + (m.kind == mixmap::volume && ! m.row ? ": it moves channel " + String (m.index + 1) : String())); }
            else { ++m.index; mixAsk(); }
            changed();
        }
        else if (now - m.since > (m.row && ! m.done.empty() ? 6000u : 20000u))
        {
            const int n = (int) m.done.size(); const auto kind = String (kindNames[m.kind]).toLowerCase();
            mixTeachStop();
            say (n == 0 ? String ("TEACH: nothing moved. Is the controller there, with KNOBS on in SETUP > CONTROLLERS?") : "TAUGHT: " + String (n) + " x " + kind + ", channels 1 - " + String (n));
            changed();
        }
        else if (now - statusTime > 2500) mixAsk();
        return;
    }
    if (table.used.load() == 0) return;
    const auto ts = mixChannels();
    const int first = m.bank * mixBankSize();
    for (size_t i = 0; i < m.all.size() && i < m.keys.size(); ++i)
    {
        if (m.keys[i] == 0) continue;
        auto& x = m.all[i];
        mixmap::Table::Slot* slot = nullptr;
        for (int k = 0; k < table.used.load(); ++k) if (table.slots[(size_t) k].key.load() == m.keys[i]) { slot = &table.slots[(size_t) k]; break; }
        if (slot == nullptr) continue;
        if (mixmap::isButton (x.kind))
        {
            const int now = slot->presses.load(), times = now - x.presses;
            x.presses = now;
            if (times <= 0) continue;
            if (x.kind == mixmap::bankDown) { mixGoBank (-times); return; }
            if (x.kind == mixmap::bankUp) { mixGoBank (times); return; }
            auto* t = ts[first + x.index];
            if (t == nullptr || (times & 1) == 0) continue;
            if (x.kind == mixmap::mute) t->setMute (! t->isMuted (false));
            else if (x.kind == mixmap::solo) t->setSolo (! t->isSolo (false));
            else setArmed (*t, ! isArmed (*t));
            const bool on = x.kind == mixmap::mute ? t->isMuted (false) : x.kind == mixmap::solo ? t->isSolo (false) : isArmed (*t);
            say (t->getName() + "  " + kindNames[x.kind] + (on ? " ON" : " OFF"));
            changed();
            continue;
        }
        const int raw = slot->value.exchange (-1);
        if (raw < 0) continue;
        auto* t = x.kind == mixmap::master ? nullptr : ts[first + x.index];
        auto* vp = x.kind == mixmap::master ? edit->getMasterVolumePlugin().get() : t != nullptr ? t->getVolumePlugin() : nullptr;
        if (vp == nullptr) continue;
        const bool isPan = x.kind == mixmap::pan;
        const String who = x.kind == mixmap::master ? String ("MASTER") : t->getName();
        float want = (float) raw / 16383.0f;
        if (isPan && std::abs (want - 0.5f) < 0.012f) want = 0.5f;      /* 64 of 127 is the middle */
        const float now = isPan ? (vp->getPan() + 1.0f) * 0.5f : te::decibelsToVolumeFaderPosition (vp->getVolumeDb());
        /* a fader far from the channel's level waits until it has reached it. One that was moved with the mouse since: again */
        if (mixPickUp())
        {
            if (x.picked && x.last >= 0 && std::abs (now - x.last) > 0.06f) x.picked = false;
            if (! x.picked)
            {
                const bool crossed = x.last >= 0 && ((x.last <= now && want >= now) || (x.last >= now && want <= now));
                x.picked = crossed || std::abs (want - now) < 0.04f;
                if (! x.picked) { x.last = want; say (who + (isPan ? "  PAN" : "  VOLUME") + ": move it " + (want < now ? "up" : "down") + " to pick it up"); continue; }
            }
        }
        x.last = want;
        if (isPan) { vp->setPan (want * 2.0f - 1.0f); const int p = roundToInt ((want - 0.5f) * 200.0f); say (who + "  PAN  " + (p == 0 ? String ("C") : String (std::abs (p)) + (p < 0 ? " L" : " R"))); }
        else { const float db = te::volumeFaderPositionToDB (want); vp->setVolumeDb (db); say (who + "  " + (db < -95.0f ? String ("-inf") : String (db, 1)) + " dB"); }
    }
}
