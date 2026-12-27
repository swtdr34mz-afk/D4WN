/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* RECORD A SYNTH: what D4WN has to know of C0PYC4T, the plugin that plays a real synth through all its knobs and records it. It
 * keeps the synth's MIDI port, its channel and its name in its state, in a SYNTH element; everything else in there is its own. */
#pragma once
#include "Common.h"

namespace copycat
{
/* a plugin's own data: JUCE's XML in a box, and perhaps something behind it that has to stay as it is */
inline bool editChunk (MemoryBlock& chunk, const std::function<bool (XmlElement&)>& f)
{
    auto xml = AudioProcessor::getXmlFromBinary (chunk.getData(), (int) chunk.getSize());
    auto* synth = xml != nullptr ? xml->getChildByName ("SYNTH") : nullptr;
    if (synth == nullptr) return false;
    if (! f (*synth)) return true;                                    /* only read */
    const auto* d = static_cast<const uint8*> (chunk.getData());
    const size_t box = (size_t) ByteOrder::littleEndianInt (d + 4) + 9;
    MemoryBlock fresh;
    AudioProcessor::copyXmlToBinary (*xml, fresh);
    if (chunk.getSize() > box) fresh.append (d + box, chunk.getSize() - box);
    chunk = fresh;
    return true;
}

/* the same in the state a VST3 host gets: one more XML around it. f says whether it changed something */
inline bool editState (MemoryBlock& state, const std::function<bool (XmlElement&)>& f)
{
    auto outer = AudioProcessor::getXmlFromBinary (state.getData(), (int) state.getSize());
    auto* part = outer != nullptr ? outer->getChildByName ("IComponent") : nullptr;
    if (part == nullptr) return editChunk (state, f);
    MemoryBlock chunk;
    if (! chunk.fromBase64Encoding (part->getAllSubText())) return false;
    bool changed = false;
    if (! editChunk (chunk, [&] (XmlElement& x) { changed = f (x); return changed; })) return false;
    if (! changed) return true;
    part->deleteAllTextElements();
    part->addTextElement (chunk.toBase64Encoding());
    state.reset();
    AudioProcessor::copyXmlToBinary (*outer, state);
    return true;
}

/* which of its synths hangs on this port? By the words of both names: "Prophet Rev2" is its PROPHET REV2, "Moog Subsequent 37" its
   MOOG SUB 37. -1: no idea, better ask */
inline int guess (const String& port, const StringArray& synths)
{
    auto words = [] (const String& s) {
        StringArray w; String now; int kind = 0;
        for (auto c : s.toUpperCase())
        {
            const int k = CharacterFunctions::isDigit (c) ? 2 : CharacterFunctions::isLetter (c) ? 1 : 0;
            if (k != kind) { if (now.isNotEmpty()) w.add (now); now.clear(); kind = k; }
            if (k > 0) now << String::charToString (c);
        }
        if (now.isNotEmpty()) w.add (now);
        return w; };
    static const StringArray makers { "SEQUENTIAL", "MOOG", "WALDORF", "ELEKTRON", "ARTURIA", "ALESIS", "VERMONA", "DREADBOX", "DSI", "ERICA", "ASM", "ROLAND", "KORG", "NOVATION", "UDO", "BEHRINGER", "GENERIC", "MKII", "II" };
    auto said = words (port);
    if (const int m = said.indexOf ("MIDI"); m > 0) said.removeRange (m, said.size());     /* "Take 5 MIDI 1": the 1 is the port's */
    int best = -1, top = 0;
    for (int i = 0; i < synths.size(); ++i)
    {
        int points = 0; bool named = false, maker = false;
        for (auto& w : words (synths[i]))
            if (makers.contains (w)) { if (said.contains (w)) { ++points; maker = true; } }
        for (auto& w : words (synths[i]))
        {
            if (makers.contains (w)) continue;
            const bool number = CharacterFunctions::isDigit (w[0]);
            bool hit = false;
            for (auto& p : said) hit = hit || p == w || (! number && w.length() >= 3 && p.length() >= 3 && (p.startsWith (w) || w.startsWith (p)));
            if (! number && w.length() < 3) { if (hit && maker) { named = true; points += 2; } continue; }
            points += hit ? (number ? 2 : 3) : (number ? -1 : -2);
            named = named || (hit && ! number);
        }
        if (named && points > top) { top = points; best = i; }
    }
    return best;
}
}
