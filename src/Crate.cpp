/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
#include "Crate.h"
#include "Bars.h"

namespace crate
{
static const Identifier box ("D4WNCRATE"), entry ("RECORD");

static std::optional<Kind> kindOf (const ValueTree& v)
{
    if (v.hasType (te::IDs::STEPCLIP)) return drums;
    if (v.hasType (te::IDs::MIDICLIP)) return notes;
    if (v.hasType (te::IDs::AUDIOCLIP)) return audio;
    return {};
}

std::vector<Note> notesOf (const Item& it)
{
    std::vector<Note> out; const auto& v = it.state;
    if (it.kind == notes)
    {
        const double loopLen = (double) v[te::IDs::loopLengthBeats], loopFrom = (double) v[te::IDs::loopStartBeats];
        for (const auto& n : v.getChildWithName (te::IDs::SEQUENCE))
        {
            if (! n.hasType (te::IDs::NOTE)) continue;
            const double b = (double) n[te::IDs::b], l = (double) n[te::IDs::l]; const int p = (int) n[te::IDs::p], vel = (int) n[te::IDs::v];
            auto add = [&] (double at) { if (at > -1.0e-4 && at < it.beats - 1.0e-4) out.push_back ({ jmax (0.0, at), jmin (l, it.beats - at), p, vel }); };
            if (loopLen > 0.01) { const double in = b - loopFrom; if (in < -1.0e-6 || in >= loopLen) continue; for (double at = in - it.off; at < it.beats && out.size() < 20000; at += loopLen) add (at); }
            else add (b - it.off);
        }
    }
    else if (it.kind == drums)
    {
        const auto patterns = v.getChildWithName (te::IDs::PATTERNS), chans = v.getChildWithName (te::IDs::CHANNELS);
        const auto pat = patterns.getChild (jmax (0, v[te::IDs::sequence].toString().getIntValue()));
        const int steps = (int) pat[te::IDs::numNotes]; const double len = pat.hasProperty (te::IDs::noteLength) ? (double) pat[te::IDs::noteLength] : 0.25;
        if (steps < 1 || len < 0.001) return out;
        for (int c = 0; c < chans.getNumChildren(); ++c)
        {
            const auto row = pat.getChild (c); BigInteger bits; bits.parseString (row[te::IDs::pattern].toString(), 2);
            const auto vels = StringArray::fromTokens (row[te::IDs::velocities].toString(), false); const int note = (int) chans.getChild (c)[te::IDs::note], usual = chans.getChild (c).hasProperty (te::IDs::velocity) ? (int) chans.getChild (c)[te::IDs::velocity] : 96;
            for (int i = bits.findNextSetBit (0); i >= 0 && i < steps; i = bits.findNextSetBit (i + 1))
                for (double at = i * len - it.off; at < it.beats - 1.0e-4 && out.size() < 20000; at += steps * len)
                    if (at > -1.0e-4) out.push_back ({ jmax (0.0, at), len, note, i < vels.size() && vels[i].isNotEmpty() ? jlimit (1, 127, vels[i].getIntValue()) : usual });
        }
    }
    std::sort (out.begin(), out.end(), [] (auto& a, auto& b) { return a.at != b.at ? a.at < b.at : a.key < b.key; });
    return out;
}

/* two clips are the same record when they sound the same on the same track: the name, the place and the colour do not count */
static String signature (const Item& it)
{
    String t; t << (int) it.kind << ":" << String (it.beats, 2);
    if (it.kind == audio) t << ":" << it.state[te::IDs::source].toString() << ":" << String (it.off, 2) << ":" << it.state[te::IDs::speed].toString() << ":" << it.state[te::IDs::pitchChange].toString() << ":" << it.state[te::IDs::isReversed].toString() << ":" << it.state[te::IDs::gain].toString() << ":" << ((bool) it.state[te::IDs::warpTime] ? it.state.getChildWithName (te::IDs::WARPTIME).getChildWithName (te::IDs::WARPMARKERS).toXmlString() : String());
    else for (auto& n : notesOf (it)) t << "|" << roundToInt (n.at * 480.0) << "," << roundToInt (n.len * 480.0) << "," << n.key << "," << n.vel;
    return it.track.toString() + "-" + String::toHexString (t.hashCode64());
}

static std::optional<Item> read (Session& s, te::Clip& c)
{
    c.flushStateToValueTree();
    const auto k = kindOf (c.state); auto* t = dynamic_cast<te::AudioTrack*> (c.getTrack());
    if (! k || t == nullptr) return {};
    if (*k == audio && (c.isMuted() || c.state.hasProperty ("d4wnTake"))) return {};      /* (the takes that are not heard) */
    Item it; it.kind = *k; it.state = c.state; it.first = c.itemID; it.track = t->itemID; it.trackName = t->getName(); it.colour = s.clipColour (c, s.colourOf (*t));
    it.beats = c.getLengthInBeats().inBeats(); it.off = c.getOffsetInBeats().inBeats(); it.name = c.getName();
    if (*k != audio && notesOf (it).empty()) return {};
    it.sig = signature (it); return it;
}

static Item readKept (const ValueTree& e)
{
    Item it; it.kept = true; it.sig = e["sig"].toString(); it.name = e["name"].toString(); it.trackName = e["trackName"].toString(); it.track = te::EditItemID::fromVar (e["track"]);
    it.kind = (Kind) jlimit (0, 2, (int) e["kind"]); it.colour = Colour::fromString (e["colour"].toString()); it.beats = (double) e["beats"]; it.off = (double) e["off"]; it.state = e.getChild (0); return it;
}

std::vector<Item> look (Session& s)
{
    std::vector<Item> out; if (s.edit == nullptr) return out;
    std::map<String, size_t> at;
    for (auto* t : s.tracks())
    {
        auto add = [&] (te::Clip& c, bool live) {
            auto it = read (s, c); if (! it) return;
            auto [where, fresh] = at.try_emplace (it->sig, out.size()); if (fresh) out.push_back (*it);
            auto& o = out[where->second]; if (live) o.live = true; else if (++o.count == 1 && ! fresh) o.first = c.itemID; };
        for (auto* c : t->getClips()) add (*c, false);
        for (auto* sl : t->getClipSlotList().getClipSlots()) if (auto* c = sl->getClip()) add (*c, true);
    }
    for (const auto& e : s.edit->state.getChildWithName (box)) { auto it = readKept (e); if (at.count (it.sig) == 0 && it.state.isValid()) { at[it.sig] = out.size(); out.push_back (it); } }
    /* track by track, as in the song; what has no track any more at the end */
    std::map<te::EditItemID, int> row; int n = 0; for (auto* t : s.tracks()) row[t->itemID] = n++;
    std::stable_sort (out.begin(), out.end(), [&] (const Item& a, const Item& b) { auto r = [&] (const Item& x) { auto f = row.find (x.track); return f != row.end() ? f->second : 1 << 20; }; return r (a) != r (b) ? r (a) < r (b) : a.kept < b.kept; });
    return out;
}

std::optional<Item> find (Session& s, const String& sig) { for (auto& it : look (s)) if (it.sig == sig) return it; return {}; }

String shownName (Session& s, const Item& it)
{
    static const StringArray plain { "", "Clip", "MIDI Clip", "Step Clip", "New Clip", "MIDI", "Pattern 1" };
    if (! plain.contains (it.name)) return it.name;
    /* nobody named it: the part of the song it is in says more than "Clip" */
    if (! it.kept && it.count > 0)
        if (auto* c = te::findClipForID (*s.edit, it.first))
            for (auto* sec : s.sections()) if (sec->getPosition().time.contains (c->getPosition().getStart())) return sec->getName() + " " + it.trackName;
    return it.name.isEmpty() || it.name == "Clip" ? it.trackName : it.name;
}

void keep (Session& s, te::Clip& c)
{
    const auto it = read (s, c); if (! it) return;
    int others = 0;      /* the same one is still somewhere else: then it is still there */
    for (auto* t : s.tracks()) { for (auto* o : t->getClips()) if (o != &c) if (auto x = read (s, *o); x && x->sig == it->sig) ++others; }
    auto* um = &s.edit->getUndoManager(); auto b = s.edit->state.getOrCreateChildWithName (box, um);
    if (others > 0 || b.getChildWithProperty ("sig", it->sig).isValid()) return;
    ValueTree e (entry);
    for (auto& [k, v] : std::initializer_list<std::pair<const char*, var>> { { "sig", it->sig }, { "name", it->name }, { "trackName", it->trackName }, { "track", it->track.toString() }, { "kind", (int) it->kind }, { "colour", it->colour.toString() }, { "beats", it->beats }, { "off", it->off } }) e.setProperty (k, v, nullptr);
    auto st = c.state.createCopy(); st.removeProperty ("d4wnTake", nullptr); st.removeProperty ("d4wnCut", nullptr);
    e.addChild (st, -1, nullptr); b.addChild (e, -1, um);
    while (b.getNumChildren() > 200) b.removeChild (0, um);
}

void throwOut (Session& s, const String& sig)
{
    auto b = s.edit->state.getChildWithName (box); auto e = b.getChildWithProperty ("sig", sig);
    if (e.isValid()) { newUndoStep (*s.edit, "Out of the crate"); b.removeChild (e, &s.edit->getUndoManager()); s.changed(); }
}

static void eachCopy (Session& s, const Item& it, const std::function<void (te::Clip&)>& f)
{
    for (auto* t : s.tracks())
    {
        if (t->itemID != it.track) continue;
        Array<te::Clip*> all; for (auto* c : t->getClips()) all.add (c); for (auto* sl : t->getClipSlotList().getClipSlots()) if (auto* c = sl->getClip()) all.add (c);
        for (auto* c : all) if (auto x = read (s, *c); x && x->sig == it.sig) f (*c);
    }
}

void rename (Session& s, const Item& it, const String& name)
{
    const auto n = name.trim(); if (n.isEmpty()) return;
    newUndoStep (*s.edit, "Rename"); eachCopy (s, it, [&] (te::Clip& c) { c.setName (n); });
    if (auto e = s.edit->state.getChildWithName (box).getChildWithProperty ("sig", it.sig); e.isValid()) e.setProperty ("name", n, &s.edit->getUndoManager());
    s.changed();
}

void select (Session& s, const Item& it)
{
    Array<te::Clip*> all; eachCopy (s, it, [&] (te::Clip& c) { if (c.getClipSlot() == nullptr) all.add (&c); });
    if (! all.isEmpty()) { s.setClipSelection (all); s.changed(); }
}

te::Clip* put (Session& s, const Item& it, te::AudioTrack& t, double beat)
{
    if (it.kind == drums ? ! s.isRack (t) : it.kind == notes ? s.isRack (t) || ! s.isInstrumentTrack (t) : s.isRack (t) || s.isInstrumentTrack (t)) return nullptr;
    auto& ts = s.edit->tempoSequence; auto time = [&ts] (double b) { return ts.toTime (te::BeatPosition::fromBeats (b)); };
    beat = jmax (0.0, beat); newUndoStep (*s.edit, "From the crate");
    /* as long as it is in beats, whatever the tempo is there */
    const auto from = time (beat), to = time (beat + it.beats); const double perBeat = (to - from).inSeconds() / jmax (0.001, it.beats);
    auto v = it.state.createCopy(); for (auto id : { "d4wnTake", "d4wnCut" }) v.removeProperty (id, nullptr);
    const auto type = it.kind == drums ? te::TrackItem::Type::step : it.kind == notes ? te::TrackItem::Type::midi : te::TrackItem::Type::wave;
    auto* c = te::insertClipWithState (t, v, shownName (s, it), type, { te::TimeRange (from, to), te::TimeDuration::fromSeconds (it.off * perBeat) }, te::DeleteExistingClips::no, false);
    if (c == nullptr) return nullptr;
    c->setMuted (false); t.playSlotClips = false; s.fitPatterns(); s.selectOnly (c); s.changed(); return c;
}
}
