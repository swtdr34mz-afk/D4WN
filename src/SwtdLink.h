/* SwtdLink.h - SWTD Link: how a SWTD drum machine tells a host (D4WN) what it is made of.
 *
 * The plugin adds a child SWTDLINK to its saved state (getStateInformation). A host reads it from the state
 * and needs no other channel. Version 1:
 *
 *   <SWTDLINK version="1" daw="daw">
 *     <VOICE name="BASS DRUM" note="36" params="BD LEVEL|BD TUNE|..." len="16" steps="100,0,0,0,..."/>
 *     ...
 *   </SWTDLINK>
 *
 *   name    the voice's name, as on the panel
 *   note    the MIDI note that plays it
 *   params  the host names of its knobs (getParameterName), "|" between them; the host finds the knob by name
 *   len     the playing pattern's length for this voice, in steps
 *   steps   one velocity per step (1..127), 0 = no trig: the pattern that plays now
 *   steps may be empty: the machine has no pattern to hand over (the host keeps its own).
 *   daw / dawValue  the state property (on the state's top) that quiets the plugin's own sequencer and the value
 *           that does it ("mode" = "DAW", or "daw" = "1"). A host that plays the pattern itself sets it and loads
 *           the state back, once. A machine without such a mode leaves both out.
 *   dawParam / dawParamValue  the same done by a parameter instead (its host name and the 0..1 value to set),
 *           for machines whose sequencer mode is a knob (dawParam()).
 *   extras  1: the pattern has parameter locks, conditions ... that a host playing notes cannot play (extras()).
 *   sampleIn  the state property a host sets to "<note>|<file>" to hand the machine a sample (sampleIn()).
 *   seqView / seqViewValue  the state property (on the state's top) that makes the editor open in its SEQ view (the
 *           step sequencer). A host where the machine plays its own pattern sets it, so the steps are there at once.
 *
 * Host -> machine (version 1, optional): a host that plays the pattern itself (DAW mode) sends what it plays, one
 * voice at a time, as a SysEx in the machine's MIDI input, so the machine's own pattern (its panel, its running
 * light) is the same as the host's:  F0 7D 53 57 4C 01 <note> <len> <v0> .. <v len-1> F7
 * (7D: non-commercial ID, "SWL", version 1; v = 0 no trig, 1..127 a trig with that velocity). hostSteps() makes it,
 * readHostSteps() reads it - without allocating, fit for the audio thread.
 *
 * THE WHOLE MACHINE (optional, version 1 still): a machine with several patterns and a song adds, after the voices,
 *   <PATTERN n="0" name="" len="16"><ROW note="36" steps="100,0,.." chance="100,50,.."/> ..</PATTERN>  every pattern in use
 *   <PART name="INTRO" pattern="0" bars="8" off="36,39"/>                                               the song, in order
 *           off: the voices that are silent in this part
 *   details  1: the machine adds its own details (locks, ratchets, swing) to the notes a host plays. dawValue is then the
 *           value for "a host with this link leads". The host plays a voice's note on MIDI channel n + 1 and so says
 *           which pattern it means; the step is the place in the song. The host does not hand the playing back
 *           ("extras" stays 0) and rolls the chances itself.
 *   taken="2,14"  patterns a host must not take for a free one, though they are not in the list: they hold something no grid can
 *           show (triplets, a speed of its own, random steps), or the machine has fewer than 16. Every other pattern that is not in
 *           the list is free: the first row a host sends makes it an empty pattern with that row
 * Host -> machine then:  F0 7D 53 57 4C 02 <n> <note> <len> (<velocity> <chance>) x len F7   one voice of one pattern
 *                        F0 7D 53 57 4C 03 <from> <to> F7   a pattern with everything in it copied to another
 *
 * Change it here only (swtd-common), then copy it to every plugin (tools/sync.sh). */
#pragma once
#include <juce_data_structures/juce_data_structures.h>
#if JUCE_MODULE_AVAILABLE_juce_audio_processors
 #include <juce_audio_processors/juce_audio_processors.h>
#endif
#if JUCE_MODULE_AVAILABLE_juce_audio_basics
 #include <juce_audio_basics/juce_audio_basics.h>
#endif
#include <vector>

namespace swtd::link
{
struct Voice
{
    juce::String name;
    int note = 36;
    juce::StringArray params;
    int length = 16;
    std::vector<int> steps;   /* velocity per step, 0 = none */
};

inline const juce::Identifier tag { "SWTDLINK" };

/* plugin side: add to the state before it is saved */
inline juce::ValueTree make (const std::vector<Voice>& voices, const juce::String& dawProperty, const juce::String& dawValue)
{
    juce::ValueTree t (tag);
    t.setProperty ("version", 1, nullptr);
    if (dawProperty.isNotEmpty()) { t.setProperty ("daw", dawProperty, nullptr); t.setProperty ("dawValue", dawValue, nullptr); }
    for (auto& v : voices)
    {
        juce::ValueTree c ("VOICE");
        c.setProperty ("name", v.name, nullptr);
        c.setProperty ("note", v.note, nullptr);
        c.setProperty ("params", v.params.joinIntoString ("|"), nullptr);
        c.setProperty ("len", v.length, nullptr);
        juce::StringArray st;
        for (int x : v.steps) st.add (juce::String (x));
        c.setProperty ("steps", st.joinIntoString (","), nullptr);
        t.addChild (c, -1, nullptr);
    }
    return t;
}

/* plugin side: add to the state before it is saved (a ValueTree state, or an XmlElement one) */
inline void write (juce::ValueTree& state, const std::vector<Voice>& voices, const juce::String& dawProperty = {}, const juce::String& dawValue = "1")
{
    state.removeChild (state.getChildWithName (tag), nullptr);
    state.addChild (make (voices, dawProperty, dawValue), -1, nullptr);
}

inline void write (juce::XmlElement& state, const std::vector<Voice>& voices, const juce::String& dawProperty = {}, const juce::String& dawValue = "1")
{
    while (auto* old = state.getChildByName (tag.toString())) state.removeChildElement (old, true);
    if (auto x = make (voices, dawProperty, dawValue).createXml()) state.addChildElement (x.release());
}

/* plugin side, after write(): the sequencer goes quiet through a parameter (host name, 0..1 value) */
inline void dawParam (juce::XmlElement& state, const juce::String& paramName, float value)
{
    if (auto* t = state.getChildByName (tag.toString())) { t->setAttribute ("dawParam", paramName); t->setAttribute ("dawParamValue", (double) value); }
}

/* plugin side, after write(): which state property opens the editor in its SEQ view */
inline void seqView (juce::XmlElement& state, const juce::String& prop, const juce::String& value)
{
    if (auto* t = state.getChildByName (tag.toString())) { t->setAttribute ("seqView", prop); t->setAttribute ("seqViewValue", value); }
}
inline void seqView (juce::ValueTree& state, const juce::String& prop, const juce::String& value)
{
    auto t = state.getChildWithName (tag);
    t.setProperty ("seqView", prop, nullptr);
    t.setProperty ("seqViewValue", value, nullptr);
}

/* extras="1": the playing pattern holds what a host playing notes cannot play (parameter locks, trig conditions,
   retrigs ...). A host that plays the pattern itself should hand the playing back to the machine (D4WN does, and
   says why), or the machine would sound plainer than its panel shows. */
inline void extras (juce::ValueTree& state, bool has) { state.getChildWithName (tag).setProperty ("extras", has ? 1 : 0, nullptr); }
inline bool hasExtras (const juce::ValueTree& state) { return (int) state.getChildWithName (tag).getProperty ("extras", 0) != 0; }

/* sampleIn: the state property (on the state's top) through which a host hands the machine a sound file, e.g. one
   dragged from its sample browser onto the machine's window: the host sets it to "<note>|<full path>" (note -1: the
   voice selected on the machine) and loads the state back; the machine loads the file into that voice and forgets
   the property. A machine that takes no samples leaves it out. */
inline void sampleIn (juce::ValueTree& state, const juce::String& prop) { state.getChildWithName (tag).setProperty ("sampleIn", prop, nullptr); }
inline juce::String sampleInProperty (const juce::ValueTree& state) { return state.getChildWithName (tag)["sampleIn"].toString(); }
inline juce::String sampleInValue (int note, const juce::File& f) { return juce::String (note) + "|" + f.getFullPathName(); }

#if JUCE_MODULE_AVAILABLE_juce_audio_processors
/* the host names of a voice's knobs: every parameter whose id (split at '_') or name (split at spaces) holds one
   of the voice's words, e.g. {"kick"} finds kick_level, send_kick, col_kick; {"bd1"} finds "BD1 ATTACK" */
inline juce::StringArray knobs (juce::AudioProcessor& p, const juce::StringArray& words)
{
    juce::StringArray out;
    for (auto* prm : p.getParameters())
    {
        const juce::String name = prm->getName (128);
        juce::StringArray toks = juce::StringArray::fromTokens (name.toLowerCase(), " ", {});
        if (auto* w = dynamic_cast<juce::AudioProcessorParameterWithID*> (prm))
            toks.addArray (juce::StringArray::fromTokens (w->paramID.toLowerCase(), "_", {}));
        for (auto& wd : words)
            if (toks.contains (wd.toLowerCase())) { out.addIfNotAlreadyThere (name); break; }
    }
    return out;
}
#endif

/* host side: the voices, empty when the plugin has no SWTD Link */
inline std::vector<Voice> read (const juce::ValueTree& state)
{
    std::vector<Voice> out;
    auto t = state.getChildWithName (tag);
    if (! t.isValid() || (int) t["version"] < 1) return out;
    for (auto c : t)
    {
        if (! c.hasType ("VOICE")) continue;
        Voice v;
        v.name = c["name"].toString();
        v.note = juce::jlimit (0, 127, (int) c["note"]);
        v.params = juce::StringArray::fromTokens (c["params"].toString(), "|", {});
        v.params.removeEmptyStrings();
        v.length = juce::jlimit (1, 512, (int) c.getProperty ("len", 16));
        for (auto& s : juce::StringArray::fromTokens (c["steps"].toString(), ",", {}))
            v.steps.push_back (juce::jlimit (0, 127, s.getIntValue()));
        out.push_back (std::move (v));
    }
    return out;
}

#if JUCE_MODULE_AVAILABLE_juce_audio_basics
/* host side: the steps one voice plays now (velocity per step, 0 = none), as the SysEx above */
inline juce::MidiMessage hostSteps (int note, const std::vector<int>& steps)
{
    std::vector<juce::uint8> d { 0x7D, 0x53, 0x57, 0x4C, 0x01 };
    d.push_back ((juce::uint8) juce::jlimit (0, 127, note));
    const int len = juce::jlimit (1, 127, (int) steps.size());
    d.push_back ((juce::uint8) len);
    for (int i = 0; i < len; ++i) d.push_back ((juce::uint8) juce::jlimit (0, 127, i < (int) steps.size() ? steps[(size_t) i] : 0));
    return juce::MidiMessage::createSysExMessage (d.data(), (int) d.size());
}

/* machine side: true for a host-steps SysEx; note, length and up to maxSteps velocities into out (no allocation) */
inline bool readHostSteps (const juce::MidiMessage& m, int& note, int& len, int* out, int maxSteps)
{
    if (! m.isSysEx()) return false;
    const auto* d = m.getSysExData();
    const int n = m.getSysExDataSize();
    if (n < 7 || d[0] != 0x7D || d[1] != 0x53 || d[2] != 0x57 || d[3] != 0x4C || d[4] != 0x01) return false;
    note = d[5];
    len = juce::jlimit (0, juce::jmin (maxSteps, n - 7), (int) d[6]);
    for (int i = 0; i < len; ++i) out[i] = d[7 + i];
    return len > 0;
}
#endif

/* ------------------------------------------------------------------------------ the whole machine --- */
struct Row { int note = 36; std::vector<int> steps, chance; bool operator== (const Row& o) const { return note == o.note && steps == o.steps && chance == o.chance; } };
struct Pattern { int n = 0, length = 16; juce::String name; std::vector<Row> rows; bool empty() const { for (auto& r : rows) for (int v : r.steps) if (v > 0) return false; return true; } };
struct Part { juce::String name; int pattern = 0, bars = 8; std::vector<int> off; bool operator== (const Part& o) const { return name == o.name && pattern == o.pattern && bars == o.bars && off == o.off; } };

inline juce::String join (const std::vector<int>& v) { juce::StringArray a; for (int x : v) a.add (juce::String (x)); return a.joinIntoString (","); }
inline std::vector<int> split (const juce::String& t) { std::vector<int> v; for (auto& x : juce::StringArray::fromTokens (t, ",", {})) if (x.isNotEmpty()) v.push_back (x.getIntValue()); return v; }

/* machine side, after write() */
inline void whole (juce::ValueTree& state, const std::vector<Pattern>& patterns, const std::vector<Part>& parts)
{
    auto t = state.getChildWithName (tag);
    t.setProperty ("details", 1, nullptr);
    for (auto& p : patterns)
    {
        juce::ValueTree c ("PATTERN");
        c.setProperty ("n", p.n, nullptr); c.setProperty ("name", p.name, nullptr); c.setProperty ("len", p.length, nullptr);
        for (auto& r : p.rows)
        {
            juce::ValueTree w ("ROW");
            w.setProperty ("note", r.note, nullptr); w.setProperty ("steps", join (r.steps), nullptr); w.setProperty ("chance", join (r.chance), nullptr);
            c.addChild (w, -1, nullptr);
        }
        t.addChild (c, -1, nullptr);
    }
    for (auto& p : parts)
    {
        juce::ValueTree c ("PART");
        c.setProperty ("name", p.name, nullptr); c.setProperty ("pattern", p.pattern, nullptr); c.setProperty ("bars", p.bars, nullptr); c.setProperty ("off", join (p.off), nullptr);
        t.addChild (c, -1, nullptr);
    }
}

/* machine side, after whole(): see taken above */
inline void taken (juce::ValueTree& state, const std::vector<int>& patterns)
{
    auto t = state.getChildWithName (tag);
    if (patterns.empty()) t.removeProperty ("taken", nullptr); else t.setProperty ("taken", join (patterns), nullptr);
}
inline void taken (juce::XmlElement& state, const std::vector<int>& patterns)
{
    if (auto* t = state.getChildByName (tag.toString())) { if (patterns.empty()) t->removeAttribute ("taken"); else t->setAttribute ("taken", join (patterns)); }
}

/* the same for a machine whose state is an XmlElement. fits false: a host cannot show all that plays (a speed of its own,
   random hits ...), the machine plays itself */
inline void whole (juce::XmlElement& state, bool fits, const std::vector<Pattern>& patterns = {}, const std::vector<Part>& parts = {})
{
    auto* x = state.getChildByName (tag.toString());
    if (x == nullptr) return;
    juce::ValueTree holder ("X");
    holder.addChild (juce::ValueTree::fromXml (*x), -1, nullptr);
    extras (holder, ! fits);
    if (fits) whole (holder, patterns, parts);
    state.removeChildElement (x, true);
    if (auto y = holder.getChildWithName (tag).createXml()) state.addChildElement (y.release());
}

/* host side */
inline bool hasDetails (const juce::ValueTree& state) { return (int) state.getChildWithName (tag).getProperty ("details", 0) != 0; }
inline std::vector<int> readTaken (const juce::ValueTree& state) { return split (state.getChildWithName (tag)["taken"].toString()); }
inline std::vector<Pattern> readPatterns (const juce::ValueTree& state)
{
    std::vector<Pattern> out;
    for (auto c : state.getChildWithName (tag))
    {
        if (! c.hasType ("PATTERN")) continue;
        Pattern p; p.n = juce::jlimit (0, 15, (int) c["n"]); p.name = c["name"].toString(); p.length = juce::jlimit (1, 64, (int) c.getProperty ("len", 16));
        for (auto w : c)
        {
            Row r; r.note = juce::jlimit (0, 127, (int) w["note"]); r.steps = split (w["steps"].toString()); r.chance = split (w["chance"].toString());
            r.steps.resize ((size_t) p.length, 0); r.chance.resize ((size_t) p.length, 100);
            for (auto& v : r.steps) v = juce::jlimit (0, 127, v);
            for (auto& v : r.chance) v = juce::jlimit (0, 100, v);
            p.rows.push_back (std::move (r));
        }
        out.push_back (std::move (p));
    }
    return out;
}
inline std::vector<Part> readParts (const juce::ValueTree& state)
{
    std::vector<Part> out;
    for (auto c : state.getChildWithName (tag))
        if (c.hasType ("PART")) out.push_back ({ c["name"].toString(), juce::jlimit (0, 15, (int) c["pattern"]), juce::jlimit (1, 512, (int) c["bars"]), split (c["off"].toString()) });
    return out;
}

#if JUCE_MODULE_AVAILABLE_juce_audio_basics
inline juce::MidiMessage hostRow (int pattern, const Row& r)
{
    const int len = juce::jlimit (1, 64, (int) r.steps.size());
    std::vector<juce::uint8> d { 0x7D, 0x53, 0x57, 0x4C, 0x02, (juce::uint8) juce::jlimit (0, 15, pattern), (juce::uint8) juce::jlimit (0, 127, r.note), (juce::uint8) len };
    for (int i = 0; i < len; ++i) { d.push_back ((juce::uint8) juce::jlimit (0, 127, r.steps[(size_t) i])); d.push_back ((juce::uint8) juce::jlimit (0, 100, i < (int) r.chance.size() ? r.chance[(size_t) i] : 100)); }
    return juce::MidiMessage::createSysExMessage (d.data(), (int) d.size());
}
inline juce::MidiMessage hostCopy (int from, int to)
{
    const juce::uint8 d[] { 0x7D, 0x53, 0x57, 0x4C, 0x03, (juce::uint8) juce::jlimit (0, 15, from), (juce::uint8) juce::jlimit (0, 15, to) };
    return juce::MidiMessage::createSysExMessage (d, (int) sizeof (d));
}
/* machine side, no allocation: 0 none of these, 2 a row (its len into both arrays), 3 a copy (from: pattern, to: note) */
inline int readHost (const juce::MidiMessage& m, int& pattern, int& note, int& len, juce::uint8* steps, juce::uint8* chance, int maxSteps)
{
    if (! m.isSysEx()) return 0;
    const auto* d = m.getSysExData();
    const int n = m.getSysExDataSize();
    if (n < 7 || d[0] != 0x7D || d[1] != 0x53 || d[2] != 0x57 || d[3] != 0x4C) return 0;
    pattern = d[5]; note = d[6]; len = 0;
    if (pattern > 15) return 0;
    if (d[4] == 3) return note > 15 ? 0 : 3;
    if (d[4] != 2 || n < 10) return 0;
    len = juce::jmin (maxSteps, (int) d[7], (n - 8) / 2);
    for (int i = 0; i < len; ++i) { steps[i] = d[8 + 2 * i]; chance[i] = d[9 + 2 * i]; }
    return len > 0 ? 2 : 0;
}
#endif

inline juce::String dawProperty (const juce::ValueTree& state) { return state.getChildWithName (tag)["daw"].toString(); }
inline juce::String dawValue (const juce::ValueTree& state) { return state.getChildWithName (tag).getProperty ("dawValue", "1").toString(); }
/* what came while the panel was writing a pattern (the audio thread did not get the lock): given to the machine with the next
 * block, each message with its own place in the song */
struct LateMidi
{
    juce::MidiBuffer kept;
    double from = 0.0;
    int samples = 0;
    void keep (const juce::MidiBuffer& midi, int n, double ppq)
    {
        if (samples == 0) from = ppq;
        if (samples < 1 << 20) kept.addEvents (midi, 0, n, samples);
        samples += n;
    }
    /* fn (message, beats); spb: beats a sample */
    template <class Fn> void give (double spb, Fn fn)
    {
        if (samples == 0) return;
        for (const auto m : kept) fn (m.getMessage(), from + m.samplePosition * spb);
        kept.clear();
        samples = 0;
    }
};
}
