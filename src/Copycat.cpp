/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* RECORD A SYNTH, so that it can become a plugin: D4WN hands an EXTERNAL SYNTH over to C0PYC4T. C0PYC4T gets an audio track of its
 * own beside it, set to the same port, channel, sound input and synth, and opens. It does the playing, recording and packing.
 *
 * Its notes go past D4WN, straight to the port, and on Windows a port can be open once only. So as long as there is a C0PYC4T in the
 * song (put there by D4WN or by hand), the ports it is set to are lent to it: closed here, back when it is gone (engine patch,
 * "lent ports"). The synth's own track sleeps meanwhile. */
#include "Session.h"
#include "Copycat.h"
#include "ui/Theme.h"

void openPluginWindow (te::Plugin&);

static const Identifier lentID ("d4wnCopycatOf"), synthID ("d4wnSynth"), withID ("d4wnWithCopycat");

bool Session::isCopycat (const te::Plugin& p)
{
    auto* x = dynamic_cast<const te::ExternalPlugin*> (&p);
    return x != nullptr && x->desc.name.startsWithIgnoreCase ("C0PYC4T");
}

std::unique_ptr<PluginDescription> Session::copycatPlugin() const
{
    std::unique_ptr<PluginDescription> best;
    for (auto& d : engine.getPluginManager().knownPluginList.getTypes())
        if (d.name.startsWithIgnoreCase ("C0PYC4T") && File (d.fileOrIdentifier).exists() && (best == nullptr || d.lastFileModTime > best->lastFileModTime)) best = std::make_unique<PluginDescription> (d);
    return best;
}

static StringArray& knownSynths() { static StringArray s; return s; }
static StringArray programsOf (AudioPluginInstance& i)
{
    StringArray out;
    for (int k = 0; k < i.getNumPrograms(); ++k) out.add (i.getProgramName (k));
    return out;
}

/* the synths C0PYC4T knows are its programs, yours included. Asked once per start, it takes a moment */
StringArray Session::copycatSynths()
{
    if (knownSynths().isEmpty())
        if (const auto d = copycatPlugin())
        {
            String error;
            if (auto i = engine.getPluginManager().pluginFormatManager.createPluginInstance (*d, 48000.0, 512, error)) knownSynths() = programsOf (*i);
        }
    return knownSynths();
}

String Session::copycatPort()
{
    const auto known = copycatSynths();
    for (auto& p : externalPorts()) if (externalUser (p, nullptr).isEmpty() && copycat::guess (p, known) >= 0) return p;
    return freeExternalPort();
}

String Session::copycatSynth (te::AudioTrack& t) const
{
    if (const auto s = t.state.getProperty (synthID).toString(); s.isNotEmpty()) return s;
    auto* i = hardwareOf (t);
    const int k = i != nullptr ? copycat::guess (i->outputDevice.get(), knownSynths()) : -1;
    return k >= 0 ? knownSynths()[k] : String();
}

void Session::setCopycatSynth (te::AudioTrack& t, const String& name)
{
    t.state.setProperty (synthID, name, nullptr);
    changed();
}

te::ExternalPlugin* Session::copycatAt (te::AudioTrack& t) const
{
    for (auto* x : tracks())
        if (x->state.getProperty (lentID).toString() == t.itemID.toString())
            for (auto* p : x->pluginList) if (isCopycat (*p)) return dynamic_cast<te::ExternalPlugin*> (p);
    return nullptr;
}

/* its port, channel and the name on the package. An empty port: it lets go of it */
static bool setCopycat (te::ExternalPlugin& p, const String& port, int channel)
{
    auto* i = p.getAudioPluginInstance();
    if (i == nullptr) return false;
    MemoryBlock state;
    i->getStateInformation (state);
    if (! copycat::editState (state, [&] (XmlElement& x) {
            x.setAttribute ("outPort", port);
            if (port.isEmpty()) x.setAttribute ("inPort", String());
            if (channel > 0) x.setAttribute ("channel", channel);
            return true; })) return false;
    i->setStateInformation (state.getData(), (int) state.getSize());
    return true;
}

static StringArray portsOf (te::ExternalPlugin& p)
{
    StringArray out;
    if (auto* i = p.getAudioPluginInstance())
    {
        MemoryBlock state;
        i->getStateInformation (state);
        copycat::editState (state, [&out] (XmlElement& x) { for (auto* n : { "outPort", "inPort" }) if (const auto s = x.getStringAttribute (n); s.isNotEmpty()) out.addIfNotAlreadyThere (s); return false; });
    }
    return out;
}

void Session::lendPorts (const StringArray& ports)
{
    if (ports == te::IODevice::d4wnLent()) return;
    te::IODevice::d4wnLend (ports);
    engine.getDeviceManager().rescanMidiDeviceList();
    externalSig = "-";
    changed();
}

/* what is missing, or nothing: then it is on its way */
String Session::lendToCopycat (te::AudioTrack& t)
{
    auto* i = hardwareOf (t);
    if (i == nullptr) return "This track has no external synth";
    if (auto* there = copycatAt (t))
    {
        if (portsOf (*there).isEmpty() && externalIsThere (t))       /* (back by UNDO: it had let go of the port) */
        {
            copycatHas = { i->outputDevice.get() }; copycatTick = 6; lendPorts (copycatHas);
            Timer::callAfterDelay (300, [this, ed = edit.get(), p = te::Plugin::Ptr (there), port = i->outputDevice.get(), ch = jmax (1, channelSetting (t))] { if (edit.get() == ed) setCopycat (*dynamic_cast<te::ExternalPlugin*> (p.get()), port, ch); });
        }
        openPluginWindow (*there);
        return {};
    }
    const auto d = copycatPlugin();
    if (d == nullptr) return "C0PYC4T is not installed yet: get it in P0RT4L (free)";
    if (! externalIsThere (t)) return i->outputDevice.get().isEmpty() ? "Choose its MIDI port first" : "Its MIDI port is not plugged in";
    if (! externalHears (t)) return i->inputDevice.get().isEmpty() ? "Choose where its sound comes in first (SOUND IN)" : "Its sound input is not there";
    const auto synth = copycatSynth (t);
    if (synth.isEmpty()) return "Choose which synth it is first";
    if (exporting() || externalJob != nullptr) return "Something is being recorded or exported: wait for it, or stop it";
    stop();

    te::AudioTrack::Ptr nt;
    te::Plugin::Ptr& p = copycatNew;
    {
        const OneUndoStep one (*edit, "C0PYC4T records it");
        auto* um = &edit->getUndoManager();
        p = edit->getPluginCache().createNewPlugin (te::ExternalPlugin::xmlTypeName, *d);
        auto* x = dynamic_cast<te::ExternalPlugin*> (p.get());
        if (x == nullptr || x->getAudioPluginInstance() == nullptr) { const auto why = x != nullptr ? x->getLoadError() : String ("no plugin"); copycatNew = nullptr; return "C0PYC4T did not start: " + why; }
        nt = edit->insertNewAudioTrack (after (t), nullptr);
        if (nt == nullptr) { copycatNew = nullptr; return "No track for C0PYC4T"; }
        nt->setName ("C0PYC4T");
        nt->setColour (theme::REC);
        nt->state.setProperty (lentID, t.itemID.toString(), um);
        nt->pluginList.insertPlugin (p, 0, nullptr);
        ensureChannelStrip (nt->pluginList);
        t.state.setProperty (withID, true, um);
        i->setEnabled (false);
    }
    setInput (*nt, i->inputDevice.get());
    selectTrack (&t);
    setArmed (*nt, true);                       /* it has to hear the synth all the time, not only while the song runs */
    const auto port = i->outputDevice.get();
    const int channel = jmax (1, channelSetting (t));
    copycatHas = { port }; copycatTick = 6;     /* (the next look at its ports is after they are set) */
    lendPorts (copycatHas);
    say (port + " goes to C0PYC4T ...");
    /* (the engine closes the port a moment later; only then C0PYC4T can open it) */
    Timer::callAfterDelay (300, [this, ed = edit.get(), port, channel, synth] {
        const auto p = std::exchange (copycatNew, nullptr);
        if (edit.get() != ed || p == nullptr) return;
        auto* x = dynamic_cast<te::ExternalPlugin*> (p.get());
        auto* inst = x != nullptr && x->getOwnerTrack() != nullptr ? x->getAudioPluginInstance() : nullptr;
        if (inst == nullptr) return;            /* (UNDO in between) */
        knownSynths() = programsOf (*inst);
        if (const int k = knownSynths().indexOf (synth); k >= 0) inst->setCurrentProgram (k);
        const bool ok = setCopycat (*x, port, channel);
        x->flushPluginStateToValueTree();
        copycatTick = 0;
        say (ok ? synth + " on " + shortPort (port) + ": press CHECK in C0PYC4T, then START" : String ("C0PYC4T is open: choose its MIDI OUT up there"));
        openPluginWindow (*x);
    });
    changed();
    return {};
}

/* done: C0PYC4T lets go of the port, its track goes, and the synth is a track like before */
void Session::takeFromCopycat (te::AudioTrack& t)
{
    auto* p = copycatAt (t);
    if (p == nullptr) return;
    te::AudioTrack::Ptr nt (dynamic_cast<te::AudioTrack*> (p->getOwnerTrack()));
    const te::AudioTrack::Ptr keep (&t);
    setCopycat (*p, {}, 0);
    {
        const OneUndoStep one (*edit, "C0PYC4T is done");
        if (nt != nullptr) deleteTrack (nt.get());
        wakeAfterCopycat (t);
    }
    selectTrack (&t);
    say (t.getName() + " is back. The ZIP is in Documents / SWTD AUDIO / C0PYC4T");
}

void Session::wakeAfterCopycat (te::AudioTrack& t)
{
    t.state.removeProperty (withID, &edit->getUndoManager());
    if (auto* i = hardwareOf (t)) i->setEnabled (true);
}

/* a few times a second: whose ports are whose, also when somebody deletes the track, loads a song or moves C0PYC4T to another port */
void Session::tendCopycat()
{
    if (edit == nullptr) return;
    te::Plugin::Array all;
    for (auto* p : edit->getPluginCache().getPlugins())
        if (isCopycat (*p))
        {
            /* its track was deleted: the engine keeps it for a while (UNDO), the port must not wait for that */
            auto* x = dynamic_cast<te::ExternalPlugin*> (p);
            if (x->getOwnerTrack() == nullptr && x != copycatNew.get()) { if (! portsOf (*x).isEmpty()) setCopycat (*x, {}, 0); }
            else all.add (p);
        }
    if (all.isEmpty())
    {
        /* (it closes the port while it is taken apart: a moment later it is free for D4WN) */
        if (! copycatHas.isEmpty() && ++copycatGone > 5) { copycatHas.clear(); lendPorts ({}); }
    }
    else
    {
        copycatGone = 0;
        if (copycatTick++ % 30 == 5)
        {
            StringArray now;
            for (auto* p : all) now.mergeArray (portsOf (*dynamic_cast<te::ExternalPlugin*> (p)));
            if (now != copycatHas) { copycatHas = now; lendPorts (copycatHas); }
        }
    }
    for (auto* t : hardwareTracks())
        if (t->state.getProperty (withID) && copycatAt (*t) == nullptr) wakeAfterCopycat (*t);
}
