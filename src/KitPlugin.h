/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* K1T: the BEAT track's built-in drum sampler. One PAD per lane (by its MIDI note), each a region of a sample
 * file with its own knobs (KitDsp). Slices of a loop are pads that share one file. Saved in the song. */
#pragma once
#include "Common.h"
#include "KitDsp.h"
#include "KitMaster.h"

class KitPlugin : public te::Plugin
{
public:
    explicit KitPlugin (te::PluginCreationInfo info) : te::Plugin (info) { for (auto& row : stepPitch) for (auto& x : row) x = 0.5f; for (auto& row : stepPan) for (auto& x : row) x = 0.5f;
        /* MASTER (KitMaster.h): real parameters, so they can be automated and learned */
        for (int i = 0; i < kit::NMASTER; ++i)
        {
            masterValue[i].referTo (state, kit::masterId (i), getUndoManager(), kit::masterDefault (i));
            master[i] = addParam (kit::masterId (i), kit::masterName (i), { 0.0f, 1.0f }, [i] (float v) { return masterText (i, v); }, [] (const String& t) { return t.getFloatValue() * 0.01f; });
            master[i]->attachToCurrentValue (masterValue[i]);
        }
        refresh(); state.addListener (&watch); }
    ~KitPlugin() override { state.removeListener (&watch); notifyListenersOfDeletion(); for (auto& p : master) p->detachFromCurrentValue(); }
    static const char* getPluginName() { return "D4WN Kit"; }
    static inline const char* xmlTypeName = "d4wnKit";
    String getName() const override { return "K1T"; }
    String getPluginType() override { return xmlTypeName; }
    String getShortName (int) override { return "KIT"; }
    String getSelectableDescription() override { return "K1T"; }
    bool isSynth() override { return true; }
    bool takesMidiInput() override { return true; }
    bool takesAudioInput() override { return false; }
    bool producesAudioWhenNoAudioInput() override { return true; }
    int getNumOutputChannelsGivenInputs (int) override { return 2; }
    te::Plugin::BusLayout getBusses() const override { return te::Plugin::BusLayout::singleStereoInOut(); }
    void initialise (const te::PluginInitialisationInfo& info) override { const ScopedLock sl (lock); dsp.prepare (info.sampleRate); bus.prepare (info.sampleRate); sr = info.sampleRate; }
    void deinitialise() override {}
    void reset() override { const ScopedLock sl (lock); dsp.allOff(); bus.reset(); }
    void restorePluginStateFromValueTree (const ValueTree& v) override
    {
        while (state.getNumChildren() > 0) state.removeChild (0, nullptr);
        te::copyValueTree (state, v, nullptr);
        for (auto& p : master) p->updateFromAttachedValue();
        refresh();
    }

    /* ---------------------------------------------------------------------------------------- MASTER --- */
    te::AutomatableParameter::Ptr master[kit::NMASTER];
    static String masterText (int i, float v)
    {
        if (i != kit::MA_FILTER) return String (roundToInt (v * 100.0f)) + " %";
        const float s = kit::Master::side (v), hz = kit::Master::hertz (s);
        return s == 0 ? String ("OFF") : String (s < 0 ? "LP " : "HP ") + (hz >= 1000.0f ? String (hz * 0.001f, 1) + "k" : String (roundToInt (hz)));
    }
    bool masterOn() const { return state.getProperty ("maOn", true); }
    void setMasterOn (bool on) { state.setProperty ("maOn", on, um()); }
    float masterTakes() const { return takes.load (std::memory_order_relaxed); }     /* what COMP takes away now, dB */

    /* ------------------------------------------------------------------------------------------ pads --- */
    static inline const Identifier padType { "PAD" };
    ValueTree padTree (int note) const
    {
        for (auto c : state) if (c.hasType (padType) && (int) c["note"] == note) return c;
        return {};
    }
    /* every change can be undone (Ctrl+Z); a knob turned in one go is one step */
    UndoManager* um()
    {
        auto* u = getUndoManager();
        const auto now = Time::getMillisecondCounter();
        if (u != nullptr && oneUndoStep() == 0 && now - lastEdit > 400) u->beginNewTransaction();
        lastEdit = now;
        return u;
    }
    ValueTree ensurePad (int note)
    {
        auto p = padTree (note);
        if (! p.isValid()) { p = ValueTree (padType); p.setProperty ("note", note, nullptr); state.appendChild (p, um()); }
        return p;
    }
    /* every sample a kit uses is kept in Documents/D4WN/Samples: a loop from Downloads that is moved or deleted
       later never leaves a song silent (FL Studio's "collect", done by itself) */
    static File samplesFolder() { return d4wnHome().getChildFile ("Samples"); }
    static File collect (const File& f)
    {
        const auto home = d4wnHome();
        if (! f.existsAsFile() || f.isAChildOf (home) || f.isAChildOf (File::getSpecialLocation (File::currentApplicationFile).getParentDirectory())) return f;
        samplesFolder().createDirectory();
        auto dst = samplesFolder().getChildFile (f.getFileName());
        for (int i = 2; dst.existsAsFile() && dst.getSize() != f.getSize(); ++i)
            dst = samplesFolder().getChildFile (f.getFileNameWithoutExtension() + " " + String (i) + f.getFileExtension());
        if (! dst.existsAsFile() && ! f.copyFileTo (dst)) return f;
        return dst;
    }
    void setPadFile (int note, const File& fIn, const String& name = {})
    {
        const File f = collect (fIn);
        auto p = ensurePad (note);
        p.setProperty ("file", f.getFullPathName(), um());
        p.setProperty ("name", name.isNotEmpty() ? name : f.getFileNameWithoutExtension(), um());
    }
    void removePad (int note) { auto p = padTree (note); if (p.isValid()) state.removeChild (p, um()); }
    float knob (int note, int k) const { auto p = padTree (note); return p.isValid() ? (float) p.getProperty (kit::knobId (k), kit::knobDefault (k)) : kit::knobDefault (k); }
    void setKnob (int note, int k, float v) { ensurePad (note).setProperty (kit::knobId (k), jlimit (0.0f, 1.0f, v), um()); }
    var flag (int note, const char* id, var def) const { auto p = padTree (note); return p.isValid() ? p.getProperty (id, def) : def; }
    void setFlag (int note, const char* id, var v) { ensurePad (note).setProperty (id, v, um()); }
    File padFile (int note) const { return File (flag (note, "file", String()).toString()); }
    kit::SampleRef sampleOf (int note) const { const ScopedLock sl (lock); const int i = dsp.padForNote (note); return i >= 0 ? dsp.pads[(size_t) i].smp : nullptr; }
    /* a copy of one pad under another note (for "duplicate lane") */
    void copyPad (int from, int to)
    {
        auto p = padTree (from);
        removePad (to);
        if (! p.isValid()) return;
        auto c = p.createCopy();
        c.setProperty ("note", to, nullptr);
        state.appendChild (c, um());
    }
    /* NORMALIZE: the region's peak to 0 dB, through GAIN */
    void normalise (int note)
    {
        auto s = sampleOf (note);
        if (s == nullptr) return;
        const int len = s->buf.getNumSamples();
        const int a = (int) (std::min (knob (note, kit::START), knob (note, kit::END)) * len), b = (int) (std::max (knob (note, kit::START), knob (note, kit::END)) * len);
        float pk = 0;
        for (int c = 0; c < s->buf.getNumChannels(); ++c) pk = std::max (pk, s->buf.getMagnitude (c, a, jmax (1, b - a)));
        if (pk < 1.0e-5f) return;
        setKnob (note, kit::GAIN, jlimit (0.0f, 1.0f, (-Decibels::gainToDecibels (pk) + 36.0f) / 48.0f));
    }

    /* the sample files, shared between pads (all the slices of one loop) */
    static kit::SampleRef load (const File& f)
    {
        static std::map<String, std::weak_ptr<const kit::Sample>> cache;
        auto key = f.getFullPathName() + "|" + String (f.getLastModificationTime().toMilliseconds());
        if (auto s = cache[key].lock()) return s;
        AudioFormatManager fm;
        fm.registerBasicFormats();
        std::unique_ptr<AudioFormatReader> r (fm.createReaderFor (f));
        if (r == nullptr || r->lengthInSamples < 2) return nullptr;
        auto s = std::make_shared<kit::Sample>();
        const int n = (int) std::min<juce::int64> (r->lengthInSamples, (juce::int64) r->sampleRate * 600);
        s->buf.setSize (jlimit (1, 2, (int) r->numChannels), n + 1);
        s->buf.clear();
        r->read (&s->buf, 0, n, 0, true, s->buf.getNumChannels() > 1);
        s->rate = r->sampleRate;
        for (int c = 0; c < s->buf.getNumChannels(); ++c) s->peak = std::max (s->peak, s->buf.getMagnitude (c, 0, n));
        cache[key] = s;
        return s;
    }

    /* K1T kits to share: every pad's sound (machine, knobs, flags). Samples travel by their file name only - never a
       full path (it would show the user's folders); on loading, a sample is looked for in Documents/D4WN/Samples */
    String kitText (int* samples = nullptr) const
    {
        ValueTree k ("K1T");
        int n = 0;
        for (int i = 0; i < kit::NMASTER; ++i) k.setProperty (kit::masterId (i), masterValue[i].get(), nullptr);
        k.setProperty ("maOn", masterOn(), nullptr);
        for (auto c : state)
            if (c.hasType (padType))
            {
                auto p = c.createCopy();
                if (p.hasProperty ("file")) { p.setProperty ("file", File (p["file"].toString()).getFileName(), nullptr); ++n; }
                k.appendChild (p, nullptr);
            }
        if (samples != nullptr) *samples = n;
        return k.toXmlString();
    }
    bool loadKitText (const String& text)
    {
        auto k = ValueTree::fromXml (text);
        if (! k.hasType ("K1T")) return false;
        if (auto* u = getUndoManager(); u != nullptr && oneUndoStep() == 0) u->beginNewTransaction();
        for (int i = state.getNumChildren(); --i >= 0;) if (state.getChild (i).hasType (padType)) state.removeChild (i, getUndoManager());
        for (auto c : k)
            if (c.hasType (padType))
            {
                auto p = c.createCopy();
                if (p.hasProperty ("file")) p.setProperty ("file", samplesFolder().getChildFile (File::createLegalFileName (p["file"].toString())).getFullPathName(), nullptr);
                state.appendChild (p, getUndoManager());
            }
        copyMaster (k, getUndoManager());       /* (a kit from before MASTER: all neutral) */
        refresh();
        return true;
    }

    /* MASTER of another kit, or of a kit file */
    void copyMaster (const ValueTree& from, UndoManager* u)
    {
        for (int i = 0; i < kit::NMASTER; ++i) { state.setProperty (kit::masterId (i), jlimit (0.0f, 1.0f, (float) from.getProperty (kit::masterId (i), kit::masterDefault (i))), u); master[i]->updateFromAttachedValue(); }
        state.setProperty ("maOn", (bool) from.getProperty ("maOn", true), u);
    }

    /* the state into the engine (message thread) */
    /* many changes in one go: the engine hears of them once, at the end (a new kit set some hundred knobs and was read anew for each) */
    struct Together
    {
        explicit Together (KitPlugin& kp) : k (kp), was (kp.refreshing) { k.refreshing = true; }
        ~Together() { k.refreshing = was; if (! was) k.refresh(); }
        KitPlugin& k; const bool was;
    };
    void refresh()
    {
        if (refreshing) return;
        const ScopedValueSetter<bool> busy (refreshing, true);
        std::array<kit::Pad, kit::Engine::maxPads> pads;
        int n = 0;
        missing = 0;
        for (auto c : state)
        {
            if (! c.hasType (padType) || n >= kit::Engine::maxPads) continue;
            auto& p = pads[(size_t) n++];
            p.note = (int) c["note"];
            File f (c["file"].toString());
            if (! f.existsAsFile() && c["file"].toString().isNotEmpty())
            {
                /* moved to another computer or the file is gone: look in the D4WN samples by name */
                auto there = samplesFolder().getChildFile (c["file"].toString().replaceCharacter ('\\', '/').fromLastOccurrenceOf ("/", false, false));   /* (a path of another system too) */
                if (there.existsAsFile()) { c.setProperty ("file", there.getFullPathName(), nullptr); f = there; }
                else ++missing;
            }
            if (f.existsAsFile()) p.smp = load (f);
            for (int k = 0; k < kit::NKNOB; ++k) p.k[k] = (float) c.getProperty (kit::knobId (k), kit::knobDefault (k));
            p.reverse = (bool) c.getProperty ("reverse", false);
            p.gate = (bool) c.getProperty ("gate", false);
            p.filter = jlimit (0, 3, (int) c.getProperty ("filter", 0));
            p.choke = jlimit (0, 8, (int) c.getProperty ("choke", 0));
            p.machine = jlimit (0, (int) kit::NMACHINE - 1, (int) c.getProperty ("machine", 0));
            p.loopBpm = (double) c.getProperty ("fitBpm", 0.0);
        }
        const ScopedLock sl (lock);
        for (int i = 0; i < kit::Engine::maxPads; ++i) dsp.pads[(size_t) i] = pads[(size_t) i];
        dsp.numPads = n;
        busOn = masterOn();
    }

    /* ---------------------------------------------------------------------------------------- audio --- */
    void applyToBuffer (const te::PluginRenderContext& fc) override
    {
        if (fc.destBuffer == nullptr || fc.bufferNumSamples <= 0) return;
        te::clearChannels (*fc.destBuffer, 0, -1, fc.bufferStartSample, fc.bufferNumSamples);
        const ScopedLock sl (lock);
        const int n = fc.bufferNumSamples;
        const double bpm = songBpm().load();
        float* L = fc.destBuffer->getWritePointer (0, fc.bufferStartSample);
        float* R = fc.destBuffer->getWritePointer (jmin (1, fc.destBuffer->getNumChannels() - 1), fc.bufferStartSample);
        /* what happens in this block, at which sample: the MIDI, and notes held back by SWING */
        struct Ev { int at, pad; float vel; bool on; float tune = 0, pan = 0; int note = -1, step = -1; };
        Ev evs[256];
        int ne = 0;
        for (int i = 0; i < numPending; )
        {
            if (pending[i].samplesLeft < n) { if (ne < 256) evs[ne++] = { pending[i].samplesLeft, pending[i].pad, pending[i].vel, true, pending[i].tune, pending[i].pan, pending[i].note, pending[i].step }; pending[i] = pending[--numPending]; }
            else { pending[i].samplesLeft -= n; ++i; }
        }
        if (fc.bufferForMidiMessages != nullptr)
        {
            if (fc.bufferForMidiMessages->isAllNotesOff) { dsp.allOff(); numPending = 0; }
            for (auto& m : *fc.bufferForMidiMessages)
            {
                const int at = jlimit (0, n - 1, roundToInt (m.getTimeStamp() * sr));
                if (m.isNoteOn())
                {
                    const int pad = dsp.padForNote (m.getNoteNumber());
                    if (pad < 0) continue;
                    /* PAN / PITCH of the step this hit belongs to */
                    float tune = 0, panS = 0;
                    int step = -1;
                    if (fc.isPlaying && stepLen > 0 && numSteps > 0)
                    {
                        const double b = songBeatAt (fc.editTime.getStart().inSeconds() + m.getTimeStamp());
                        const int st = ((int) std::floor ((b - gridStart) / stepLen + 0.25) % numSteps + numSteps) % numSteps;
                        const int note = m.getNoteNumber();
                        if (isPositiveAndBelow (note, 128) && st < maxSteps) { step = st; tune = (stepPitch[note][st] - 0.5f) * 24.0f; panS = stepPan[note][st] - 0.5f; }
                    }
                    int delay = 0;
                    const float sw = dsp.pads[(size_t) pad].k[kit::SWING];
                    if (sw > 0.001f && fc.isPlaying)
                    {
                        /* SWING: a hit on an off-beat 16th comes up to half a 16th later */
                        const double b = songBeatAt (fc.editTime.getStart().inSeconds() + m.getTimeStamp()) * 4.0;
                        const double r = std::round (b);
                        if (std::abs (b - r) < 0.03 && (((long long) r) & 1) != 0) delay = (int) (sw * 0.5 * 15.0 / bpm * sr);
                    }
                    if (delay > 0 && at + delay >= n)
                    {
                        if (numPending < maxPending) pending[numPending++] = { at + delay - n, pad, m.getFloatVelocity(), tune, panS, m.getNoteNumber(), step };
                    }
                    else if (ne < 256) evs[ne++] = { at + delay, pad, m.getFloatVelocity(), true, tune, panS, m.getNoteNumber(), step };
                }
                else if (m.isNoteOff())
                {
                    const int pad = dsp.padForNote (m.getNoteNumber());
                    if (pad >= 0 && ne < 256) evs[ne++] = { at, pad, 0, false };
                }
                else if (m.isAllNotesOff() || m.isAllSoundOff()) dsp.allOff();
            }
        }
        std::sort (evs, evs + ne, [] (const Ev& a, const Ev& b) { return a.at < b.at; });
        int pos = 0;
        for (int i = 0; i <= ne; ++i)
        {
            const int upto = i < ne ? jlimit (pos, n, evs[i].at) : n;
            if (upto > pos) dsp.render (L + pos, R + pos, upto - pos, bpm);
            pos = upto;
            if (i < ne) { if (evs[i].on)
            {
                kit::StepLock hit[16]; int nl = 0;
                if (evs[i].step >= 0) for (auto& l : stepLocks) if (l.note == evs[i].note && l.step == evs[i].step && nl < 16) hit[nl++] = l;
                dsp.noteOn (evs[i].pad, evs[i].vel, evs[i].tune, evs[i].pan, hit, nl);
            } else dsp.noteOff (evs[i].pad); }
        }
        float ma[kit::NMASTER]; for (int i = 0; i < kit::NMASTER; ++i) ma[i] = master[i]->getCurrentValue();
        bus.process (L, R, n, ma, busOn);
        takes.store (bus.reduction(), std::memory_order_relaxed);
    }

    int missing = 0;          /* samples not found at the last refresh */
private:
    uint32 lastEdit = 0;
    bool refreshing = false;
    /* any change of the pads (an edit, undo, redo, a song loaded) goes into the engine */
    struct Watch : ValueTree::Listener
    {
        KitPlugin& k;
        explicit Watch (KitPlugin& kp) : k (kp) {}
        void valueTreePropertyChanged (ValueTree& v, const Identifier& id) override
        {
            if (v == k.state) for (int i = 0; i < kit::NMASTER; ++i) if (id == Identifier (kit::masterId (i))) return;   /* (these go straight to the engine: the pads need not be read again) */
            k.refresh();
        }
        void valueTreeChildAdded (ValueTree&, ValueTree&) override { k.refresh(); }
        void valueTreeChildRemoved (ValueTree&, ValueTree&, int) override { k.refresh(); }
        void valueTreeRedirected (ValueTree&) override { k.refresh(); }
    } watch { *this };
    CriticalSection lock;
    kit::Engine dsp;
    kit::Master bus; bool busOn = true;
    std::atomic<float> takes { 0.0f };
    CachedValue<float> masterValue[kit::NMASTER];
    double sr = 48000.0;
    struct Pending { int samplesLeft, pad; float vel; float tune = 0, pan = 0; int note = -1, step = -1; };
    static constexpr int maxSteps = 128;
    std::vector<kit::StepLock> stepLocks;
    /* PAN / PITCH per step, by MIDI note and step (0.5 = none); where the pattern starts and how long a step is */
    float stepPitch[128][maxSteps], stepPan[128][maxSteps];
    double gridStart = 0, stepLen = 0;
    int numSteps = 0;
public:
    void setStepGrid (double start, double len, int steps) { const ScopedLock sl (lock); gridStart = start; stepLen = len; numSteps = jlimit (0, (int) maxSteps, steps); }
    void setStepLocks (std::vector<kit::StepLock> l) { { const ScopedLock sl (lock); stepLocks.swap (l); } }   /* (the old ones are freed out here) */
    void setStepExtras (int note, const juce::Array<float>& pitch, const juce::Array<float>& pan)
    {
        if (! isPositiveAndBelow (note, 128)) return;
        const ScopedLock sl (lock);
        for (int st = 0; st < maxSteps; ++st)
        {
            stepPitch[note][st] = st < pitch.size() ? pitch[st] : 0.5f;
            stepPan[note][st] = st < pan.size() ? pan[st] : 0.5f;
        }
    }
private:
    static constexpr int maxPending = 64;
    Pending pending[maxPending];
    int numPending = 0;
};
