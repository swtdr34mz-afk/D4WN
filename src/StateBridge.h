/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* A plugin's sound between two formats: a song made with the VST3 opens on a Mac that only has the AU, and the other way
 * round. Hosts wrap the same bytes of a JUCE plugin in different paper (VST3: a small XML, AU: a property list with the key
 * "jucePluginState"); here they are taken out of one and put into the other. Without it the plugin would open with its INIT.
 * Also: every text in such a state can be looked at and changed (the paths of samples, for PACK SONG). Only juce_core. */
#pragma once
#include <juce_core/juce_core.h>

namespace statebridge
{
using namespace juce;

/* AudioProcessor::copyXmlToBinary / getXmlFromBinary, without the processor */
inline constexpr uint32 xmlMagic = 0x21324356;
inline void xmlToBinary (const XmlElement& x, MemoryBlock& out)
{
    MemoryOutputStream o (out, false);
    o.writeInt ((int) xmlMagic); o.writeInt (0);
    x.writeTo (o, XmlElement::TextFormat().singleLine());
    o.writeByte (0);
    o.flush();
    if (out.getSize() >= 9) { const auto n = ByteOrder::swapIfBigEndian ((uint32) (out.getSize() - 9)); out.copyFrom (&n, 4, 4); }
}
/* used: how many of the bytes the XML took (JUCE hangs its own data behind it) */
inline std::unique_ptr<XmlElement> binaryToXml (const void* data, size_t size, size_t* used = nullptr)
{
    if (size <= 8 || ByteOrder::littleEndianInt (data) != xmlMagic) return {};
    const int n = (int) ByteOrder::littleEndianInt (addBytesToPointer (data, 4));
    if (n <= 0) return {};
    const size_t len = jmin ((size_t) n, size - 8);
    if (used != nullptr) *used = jmin (size, 8 + len + 1);
    return parseXML (String::fromUTF8 (static_cast<const char*> (data) + 8, (int) len));
}

/* ------------------------------------------------------------------------------------------ VST3 --- */
inline bool fromVst3 (const MemoryBlock& chunk, MemoryBlock& raw)
{
    auto x = binaryToXml (chunk.getData(), chunk.getSize());
    if (x == nullptr || ! x->hasTagName ("VST3PluginState")) return false;
    auto* c = x->getChildByName ("IComponent");
    return c != nullptr && raw.fromBase64Encoding (c->getAllSubText()) && raw.getSize() > 0;
}
inline MemoryBlock toVst3 (const MemoryBlock& raw)
{
    XmlElement x ("VST3PluginState");
    x.createNewChildElement ("IComponent")->addTextElement (raw.toBase64Encoding());
    MemoryBlock out; xmlToBinary (x, out); return out;
}

/* -------------------------------------------------------------------------------------------- AU --- */
/* a binary property list (bplist00): the data under one key of its top dictionary */
inline bool fromBplist (const MemoryBlock& b, const char* key, MemoryBlock& out)
{
    const auto* d = static_cast<const uint8*> (b.getData()); const size_t n = b.getSize();
    if (n < 40 || std::memcmp (d, "bplist00", 8) != 0) return false;
    auto num = [&] (size_t at, size_t len) -> uint64 { uint64 v = 0; if (len > 8 || at + len > n) return ~(uint64) 0; for (size_t i = 0; i < len; ++i) v = (v << 8) | d[at + i]; return v; };
    const size_t offSize = d[n - 26], refSize = d[n - 25];
    const uint64 count = num (n - 24, 8), top = num (n - 16, 8), table = num (n - 8, 8);
    if (offSize == 0 || refSize == 0 || offSize > 8 || refSize > 8 || count > n || top >= count || table >= n) return false;
    auto place = [&] (uint64 i) -> size_t { return i < count ? (size_t) num ((size_t) table + (size_t) i * offSize, offSize) : n; };
    auto head = [&] (size_t at, size_t& len, size_t& body) -> int {
        if (at >= n) return -1;
        len = d[at] & 15; body = at + 1;
        if (len == 15) { if (body >= n || (d[body] >> 4) != 1) return -1; const size_t w = (size_t) 1 << (d[body] & 15); const auto v = num (body + 1, w); if (v > n) return -1; len = (size_t) v; body += 1 + w; }
        return d[at] >> 4; };
    size_t len = 0, body = 0;
    if (head (place (top), len, body) != 13 || body + len * refSize * 2 > n) return false;
    const size_t want = std::strlen (key);
    for (size_t i = 0; i < len; ++i)
    {
        size_t kl = 0, kb = 0, vl = 0, vb = 0;
        if (head (place (num (body + i * refSize, refSize)), kl, kb) != 5 || kl != want || kb + kl > n || std::memcmp (d + kb, key, want) != 0) continue;
        if (head (place (num (body + (len + i) * refSize, refSize)), vl, vb) != 4 || vb + vl > n) return false;
        out.replaceAll (d + vb, vl);
        return vl > 0;
    }
    return false;
}
inline bool fromAu (const MemoryBlock& chunk, MemoryBlock& raw)
{
    if (fromBplist (chunk, "jucePluginState", raw)) return true;
    const auto text = String::fromUTF8 (static_cast<const char*> (chunk.getData()), (int) jmin (chunk.getSize(), (size_t) 1 << 26));
    if (! text.startsWith ("<?xml") || ! text.contains ("<plist")) return false;
    const auto b64 = text.fromFirstOccurrenceOf ("<key>jucePluginState</key>", false, false).fromFirstOccurrenceOf ("<data>", false, false).upToFirstOccurrenceOf ("</data>", false, false).removeCharacters (" \t\r\n");
    MemoryOutputStream o (raw, false);
    return b64.isNotEmpty() && Base64::convertFromBase64 (o, b64) && o.getDataSize() > 0;
}
/* id: how JUCE names an AU, "AudioUnit:Synths/aumu,Oase,Swtd" */
inline bool toAu (const MemoryBlock& raw, const String& id, MemoryBlock& out)
{
    const auto codes = StringArray::fromTokens (id.fromLastOccurrenceOf ("/", false, false).fromLastOccurrenceOf (":", false, false), ",", {});
    if (codes.size() != 3) return false;
    auto code = [] (const String& s) { uint32 v = 0; const auto t = s.paddedRight (' ', 4); for (int i = 0; i < 4; ++i) v = (v << 8) | (uint8) t[i]; return String ((int) v); };
    String x;
    x << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<!DOCTYPE plist PUBLIC \"-//Apple//DTD PLIST 1.0//EN\" \"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">\n<plist version=\"1.0\"><dict>"
      << "<key>type</key><integer>" << code (codes[0]) << "</integer><key>subtype</key><integer>" << code (codes[1]) << "</integer><key>manufacturer</key><integer>" << code (codes[2])
      << "</integer><key>version</key><integer>0</integer><key>name</key><string>Untitled</string><key>jucePluginState</key><data>"
      << Base64::toBase64 (raw.getData(), raw.getSize()) << "</data></dict></plist>\n";
    out.replaceAll (x.toRawUTF8(), x.getNumBytesAsUTF8());
    return true;
}

/* the chunk of a song for the plugin that is really here: format is JUCE's name of it. true: it was translated */
inline bool translate (const String& format, const String& id, MemoryBlock& chunk)
{
    MemoryBlock raw;
    if (format == "AudioUnit") return fromVst3 (chunk, raw) && toAu (raw, id, chunk);
    if (format == "VST3" && fromAu (chunk, raw)) { chunk = toVst3 (raw); return true; }
    return false;
}

/* --------------------------------------------------------------------------- the texts inside --- */
/* f sees every attribute of a JUCE plugin's own XML state (VST3 or AU) and may change it. true: something changed */
inline bool eachText (MemoryBlock& chunk, const std::function<bool (String&)>& f, const String& auId = {})
{
    MemoryBlock raw;
    const bool vst3 = fromVst3 (chunk, raw), au = ! vst3 && fromAu (chunk, raw);
    if (! vst3 && ! au) return false;
    size_t used = 0;
    auto x = binaryToXml (raw.getData(), raw.getSize(), &used);
    if (x == nullptr) return false;
    bool any = false;
    std::function<void (XmlElement&)> walk = [&] (XmlElement& e) {
        for (int i = 0; i < e.getNumAttributes(); ++i) { String v = e.getAttributeValue (i); if (f (v)) { e.setAttribute (e.getAttributeName (i), v); any = true; } }
        for (auto* c : e.getChildIterator()) walk (*c); };
    walk (*x);
    if (! any) return false;
    MemoryBlock now; xmlToBinary (*x, now);
    now.append (addBytesToPointer (raw.getData(), used), raw.getSize() - used);
    if (vst3)
    {
        auto head = binaryToXml (chunk.getData(), chunk.getSize());   /* (the controller's part stays) */
        auto* c = head->getChildByName ("IComponent"); c->deleteAllTextElements(); c->addTextElement (now.toBase64Encoding());
        MemoryBlock out; xmlToBinary (*head, out); chunk = out;
        return true;
    }
    return toAu (now, auId, chunk);
}
}
