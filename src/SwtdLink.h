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

inline juce::String dawProperty (const juce::ValueTree& state) { return state.getChildWithName (tag)["daw"].toString(); }
inline juce::String dawValue (const juce::ValueTree& state) { return state.getChildWithName (tag).getProperty ("dawValue", "1").toString(); }
}
