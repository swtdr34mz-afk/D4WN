#pragma once
/* PO16 (Intech Studio): 16 pots with their own place in D4WN.
   Plugged in, it is found by its name and gets the PO16 tab in the lower zone. Every pot can be put on anything:
   the selected track's instrument knobs, its volume / pan, a plugin on one track, the master. The pots reach D4WN
   straight from the device (not through a track), so they never play into an instrument. */
#include "Session.h"

struct Po16 : te::PhysicalMidiInputDevice::Listener, private Timer
{
    explicit Po16 (Session& se) : s (se) { load(); startTimerHz (30); }
    ~Po16() override { detach(); }

    static bool isPo16 (const String& name)
    {
        const auto n = name.toLowerCase();
        return n.contains ("intech") || n.contains ("po16") || n.contains ("grid midi") || n.startsWith ("grid");
    }

    /* look for it (called whenever the MIDI devices change) */
    void scan()
    {
        te::PhysicalMidiInputDevice* found = nullptr;
        for (auto& d : s.engine.getDeviceManager().getMidiInDevices())
            if (auto* p = dynamic_cast<te::PhysicalMidiInputDevice*> (d.get()); p != nullptr && isPo16 (p->getName())) { found = p; break; }
        if (found == dev) return;
        detach();
        dev = found;
        if (dev != nullptr)
        {
            if (! dev->isEnabled()) dev->setEnabled (true);
            dev->addListener (this);
            deviceName = dev->getName();
            s.say ("PO16 found: its 16 pots are in the PO16 tab below - right-click a pot to put it on something");
            if (onFound) MessageManager::callAsync ([this] { if (onFound) onFound(); });
        }
        else deviceName = {};
        s.changed();
    }
    bool connected() const { return dev != nullptr; }

    /* ------------------------------------------------------------------ the pots, from the MIDI thread --- */
    void handleIncomingMidiMessage (const MidiMessage& m) override
    {
        if (! m.isController()) return;
        const int key = ((m.getChannel() - 1) & 15) * 128 + m.getControllerNumber();
        int slot = -1;
        if (const int a = assigning.exchange (-1); a >= 0) { slotOf[(size_t) key] = a; slot = a; mapChanged = true; }
        else slot = slotOf[(size_t) key].load();
        if (slot < 0) slot = m.getControllerNumber() % 16;   /* the PO16 sends its 16 pots as 16 CCs in a row */
        value[(size_t) slot] = m.getControllerValue();
        pending[(size_t) slot] = true;
        lastTouched = slot;
    }

    /* ------------------------------------------------------------------ what a pot drives --- */
    struct Target { te::AutomatableParameter* param = nullptr; te::VolumeAndPanPlugin* vol = nullptr; bool pan = false; String label; };

    Target resolve (const String& t) const
    {
        Target r;
        if (t.isEmpty()) return r;
        auto parts = StringArray::fromTokens (t, ":", "");
        te::Track* track = nullptr;
        int i = 1;
        if (parts[0] == "sel") track = s.selectedTrack();
        else if (parts[0] == "trk") { for (auto* x : s.tracks()) if (x->itemID.toString() == parts[1]) track = x; i = 2; }
        else if (parts[0] != "master") return r;
        const auto what = parts[i];
        if (parts[0] == "master")
        {
            if (what == "vol") { r.vol = s.edit->getMasterVolumePlugin().get(); r.label = "MASTER VOLUME"; }
            else if (what == "p") for (auto* p : s.edit->getMasterPluginList())
                if (p->itemID.toString() == parts[i + 1]) if (auto ap = p->getAutomatableParameterByID (parts[i + 2])) { r.param = ap.get(); r.label = "MASTER " + p->getName() + " " + ap->getParameterName(); }
            return r;
        }
        auto* at = dynamic_cast<te::AudioTrack*> (track);
        if (at == nullptr) return r;
        const String who = parts[0] == "sel" ? String ("SEL ") : at->getName() + " ";
        if (what == "vol") { r.vol = at->getVolumePlugin(); r.label = who + "VOLUME"; }
        else if (what == "pan") { r.vol = at->getVolumePlugin(); r.pan = true; r.label = who + "PAN"; }
        else if (what == "inst")
        {
            for (auto* p : at->pluginList)
                if (p->isSynth()) { if (auto ap = p->getAutomatableParameterByID (parts[i + 1])) { r.param = ap.get(); r.label = who + ap->getParameterName(); } break; }
        }
        else if (what == "p")
            for (auto* p : at->pluginList)
                if (p->itemID.toString() == parts[i + 1]) if (auto ap = p->getAutomatableParameterByID (parts[i + 2])) { r.param = ap.get(); r.label = who + p->getName() + " " + ap->getParameterName(); }
        return r;
    }

    /* 0..1 where the target is now (the pot drawing follows it) */
    float current (int i) const
    {
        const auto r = resolve (target[(size_t) i]);
        if (r.param != nullptr) return r.param->getCurrentNormalisedValue();
        if (r.vol != nullptr) return r.pan ? (r.vol->getPan() + 1.0f) * 0.5f : r.vol->getSliderPos();
        const int v = value[(size_t) i].load();
        return v < 0 ? 0.0f : (float) v / 127.0f;
    }
    void set (int i, float v01)
    {
        const auto r = resolve (target[(size_t) i]);
        v01 = jlimit (0.0f, 1.0f, v01);
        if (r.param != nullptr) r.param->setNormalisedParameter (v01, sendNotification);
        else if (r.vol != nullptr) { if (r.pan) r.vol->setPan (v01 * 2.0f - 1.0f); else r.vol->setSliderPos (v01); }
    }
    String label (int i) const { const auto r = resolve (target[(size_t) i]); return r.label.isNotEmpty() ? r.label : (target[(size_t) i].isEmpty() ? String() : String ("(not here)")); }
    void setTarget (int i, const String& t) { target[(size_t) i] = t; save(); s.say ("PO16 pot " + String (i + 1) + ": " + (t.isEmpty() ? String ("free") : label (i))); }
    void whichPot (int i) { assigning = i; s.say ("PO16: turn the pot that should be number " + String (i + 1)); }

    std::array<String, 16> target;
    std::array<std::atomic<int>, 16> value { -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 };
    std::atomic<int> lastTouched { -1 };
    String deviceName;
    std::function<void()> onFound;

private:
    void timerCallback() override
    {
        for (int i = 0; i < 16; ++i)
            if (pending[(size_t) i].exchange (false)) set (i, (float) value[(size_t) i].load() / 127.0f);
        if (mapChanged.exchange (false)) save();
    }
    void detach() { if (dev != nullptr) dev->removeListener (this); dev = nullptr; }
    File file() const { return d4wnHome().getChildFile ("po16.txt"); }
    void save()
    {
        StringArray lines;
        for (int i = 0; i < 16; ++i) lines.add ("target" + String (i) + "=" + target[(size_t) i]);
        for (int k = 0; k < 2048; ++k) if (const int sl = slotOf[(size_t) k].load(); sl >= 0) lines.add ("pot" + String (k) + "=" + String (sl));
        file().replaceWithText (lines.joinIntoString ("\n"));
    }
    void load()
    {
        for (auto& x : slotOf) x = -1;
        StringArray lines;
        lines.addLines (file().loadFileAsString());
        for (auto& l : lines)
        {
            const auto k = l.upToFirstOccurrenceOf ("=", false, false), v = l.fromFirstOccurrenceOf ("=", false, false);
            if (k.startsWith ("target")) { const int i = k.substring (6).getIntValue(); if (i >= 0 && i < 16) target[(size_t) i] = v; }
            else if (k.startsWith ("pot")) { const int c = k.substring (3).getIntValue(); if (c >= 0 && c < 2048) slotOf[(size_t) c] = v.getIntValue(); }
        }
        bool any = false;
        for (auto& t : target) any = any || t.isNotEmpty();
        if (! any)   /* a start that works at once: the first eight on the selected instrument, then volume and pan */
        {
            target[14] = "sel:vol";
            target[15] = "sel:pan";
        }
    }

    Session& s;
    te::PhysicalMidiInputDevice* dev = nullptr;
    std::array<std::atomic<int>, 2048> slotOf {};
    std::array<std::atomic<bool>, 16> pending {};
    std::atomic<int> assigning { -1 };
    std::atomic<bool> mapChanged { false };
};
