/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* 4AM, D4WN's own synth (FourAmDsp.h), as an engine plugin: six macros first, then every knob, all automatable and saved
 * in the song. Pitch bend +-2.
 * TWO SOUNDS: "sound" 2 in the state is the 4AM of today. Songs and presets without it were made with the first 4AM
 * (up to 16.7) and go on playing that one (FourAmFirst.h), until someone clicks NEW SOUND on the panel (renew). */
#pragma once
#include "Common.h"
#include "FourAmDsp.h"
#include "FourAmFirst.h"

class FourAmPlugin : public te::Plugin
{
public:
    explicit FourAmPlugin (te::PluginCreationInfo info) : te::Plugin (info)
    {
        auto* um = getUndoManager();
        bool made = false;   /* (a pasted or loaded one brings its knobs along) */
        for (int p = 0; p < fouram::NPAR; ++p) made = made || state.hasProperty (fouram::info (p).id);
        if (info.isNewPlugin && ! made && ! state.hasProperty ("presetName") && ! state.hasProperty (soundID)) state.setProperty (soundID, 2, nullptr);
        for (int p = 0; p < fouramfirst::NPAR; ++p) firstPar[p] = fouram::parOf (fouramfirst::info (p).id);
        for (int p = 0; p < fouram::NPAR; ++p)
        {
            const auto& in = fouram::info (p);
            values[p].referTo (state, in.id, um, in.def);
            NormalisableRange<float> range (in.lo, in.hi, in.choices > 0 ? 1.0f : 0.0f);
            params[p] = addParam (in.id, in.name, range,
                                  [p] (float v) { return text (p, v); }, [] (const String& s) { return s.getFloatValue(); });
            params[p]->attachToCurrentValue (values[p]);
        }
        readState();
    }
    ~FourAmPlugin() override
    {
        notifyListenersOfDeletion();
        for (auto& p : params) if (p != nullptr) p->detachFromCurrentValue();
    }
    static const char* getPluginName() { return "4AM"; }
    static inline const char* xmlTypeName = "d4wn4am";
    String getName() const override { return "4AM"; }
    String getPluginType() override { return xmlTypeName; }
    String getShortName (int) override { return "4AM"; }
    String getSelectableDescription() override { return "4AM synth"; }
    bool isSynth() override { return true; }
    bool takesMidiInput() override { return true; }
    bool takesAudioInput() override { return false; }
    bool producesAudioWhenNoAudioInput() override { return true; }
    int getNumOutputChannelsGivenInputs (int) override { return 2; }
    te::Plugin::BusLayout getBusses() const override { return te::Plugin::BusLayout::singleStereoInOut(); }
    void initialise (const te::PluginInitialisationInfo& info) override { const ScopedLock sl (lock); engine.prepare (info.sampleRate); engine.allOff(); first.prepare (info.sampleRate); first.allOff(); sr = info.sampleRate; }   /* a fresh start: no voice left sounding */
    void deinitialise() override {}
    void reset() override { const ScopedLock sl (lock); engine.allOff(); first.allOff(); }
    void restorePluginStateFromValueTree (const ValueTree& v) override
    {
        te::copyValueTree (state, v, nullptr);
        for (auto* p : getAutomatableParameters()) p->updateFromAttachedValue();
        readState();
    }
    void valueTreeChanged() override { readState(); te::Plugin::valueTreeChanged(); }   /* (undo too) */

    /* ------------------------------------------------------------------------------ which sound --- */
    bool isFirst() const { return soundIs.load() != 2; }
    /* NEW SOUND: a song of the first 4AM changes over to the one of today (one undo step) */
    void renew()
    {
        if (! isFirst()) return;
        if (auto* u = getUndoManager(); u != nullptr && oneUndoStep() == 0) u->beginNewTransaction();
        bool same = false;
        for (auto& o : fouramfirst::factoryPresets())
            if (presetName() == o.name)
            {   /* a factory sound nobody touched: its new version */
                same = true;
                for (int q = 0; q < fouramfirst::NPAR; ++q)
                {
                    float was = fouramfirst::info (q).def;
                    for (auto& [k, v] : o.v) if (k == q) was = v;
                    if (firstPar[q] >= 0 && std::abs (params[firstPar[q]]->getCurrentValue() - was) > 0.002f) same = false;
                }
                break;
            }
        if (same) for (int i = 0; i < (int) factory().size(); ++i) if (presetName() == factory()[(size_t) i].name) { loadFactory (i); return; }
        /* your own: SHAPE was one knob for both oscillators, and DETUNE was the WAVE's warp */
        params[fouram::SHAPEB]->setParameter (params[fouram::SHAPE]->getCurrentValue(), sendNotification);
        if (roundToInt (params[fouram::OSCA]->getCurrentValue()) == 2 || roundToInt (params[fouram::OSCB]->getCurrentValue()) == 2)
            params[fouram::WARP]->setParameter (params[fouram::DETUNE]->getCurrentValue() * 0.8f, sendNotification);
        state.setProperty (soundID, 2, getUndoManager());
    }
    fouram::Map map() const { return fouram::Map::from (state.getProperty (macrosID).toString().toStdString(), fouram::usualMap()); }
    float macroHome (int k) const { return isFirst() ? fouram::info (k).def : homes[(size_t) k].load(); }
    /* for the panel's pictures: how loud it is, how many notes were played, where in the beat the song is */
    std::atomic<float> uiLevel { 0 }, uiBeat { 0 };
    std::atomic<int> uiNotes { 0 };

    static String text (int p, float v)
    {
        const auto& in = fouram::info (p);
        if (in.choices > 0) return fouram::choiceName (p, roundToInt (v));
        if (p == fouram::BTUNE) return (v > 0 ? "+" : "") + String (roundToInt (v)) + " st";
        if (in.lo < 0) return (v > 0 ? "+" : "") + String (roundToInt (v * 100)) + "%";
        return String (roundToInt (v * 100)) + "%";
    }

    void applyToBuffer (const te::PluginRenderContext& fc) override
    {
        if (fc.destBuffer == nullptr || fc.bufferNumSamples <= 0) return;
        te::clearChannels (*fc.destBuffer, 0, -1, fc.bufferStartSample, fc.bufferNumSamples);
        const ScopedLock sl (lock);
        const double beat = fc.isPlaying ? songBeatAt (fc.editTime.getStart().inSeconds()) : -1.0;
        const bool old = isFirst();
        if (old != wasFirst) { wasFirst = old; engine.allOff(); first.allOff(); }
        if (old) { for (int p = 0; p < fouramfirst::NPAR; ++p) first.par[p] = firstPar[p] >= 0 ? params[firstPar[p]]->getCurrentValue() : fouramfirst::info (p).def; set (first, beat); render (first, fc); }
        else { for (int p = 0; p < fouram::NPAR; ++p) engine.par[p] = params[p]->getCurrentValue(); set (engine, beat); render (engine, fc); }
        uiBeat = beat >= 0 ? (float) (beat - std::floor (beat)) : -1.0f;
    }
    template <typename E> void set (E& e, double beat) { e.bpm = (float) songBpm().load(); e.chopPattern = chopNow.load(); e.songBeat = beat; }
    template <typename E> void render (E& engine, const te::PluginRenderContext& fc)
    {
        const int n = fc.bufferNumSamples;
        float* L = fc.destBuffer->getWritePointer (0, fc.bufferStartSample);
        float* R = fc.destBuffer->getWritePointer (jmin (1, fc.destBuffer->getNumChannels() - 1), fc.bufferStartSample);
        int pos = 0;
        if (fc.bufferForMidiMessages != nullptr)
        {
            if (fc.bufferForMidiMessages->isAllNotesOff) engine.allOff();
            for (auto& m : *fc.bufferForMidiMessages)
            {
                const int at = jlimit (0, n, roundToInt (m.getTimeStamp() * sr));
                if (at > pos) { engine.process (L + pos, R + pos, at - pos); pos = at; }
                const int ch = m.getChannel();
                if (m.isNoteOn()) { ++uiNotes; engine.noteOn (m.getNoteNumber(), m.getFloatVelocity(), ch); }
                else if (m.isNoteOff()) engine.noteOff (m.getNoteNumber(), ch);
                else if (m.isPitchWheel())
                {
                    const float v = (float) (m.getPitchWheelValue() - 8192) / 8192.0f;
                    if (ch <= 1) engine.bend (v * 2.0f); else engine.channelBend (ch, v * 48.0f);   /* MPE: +-48 */
                }
                else if (m.isChannelPressure()) engine.channelPressure (ch, (float) m.getChannelPressureValue() / 127.0f);
                else if (m.isController() && m.getControllerNumber() == 74) engine.channelSlide (ch, (float) m.getControllerValue() / 127.0f);
                else if (m.isAllNotesOff() || m.isAllSoundOff()) engine.allOff();
            }
        }
        if (pos < n) engine.process (L + pos, R + pos, n - pos);
        float pk = 0;
        for (int i = 0; i < n; i += 4) pk = jmax (pk, std::abs (L[i]), std::abs (R[i]));
        uiLevel = jmax (pk, uiLevel.load() * 0.9f);
    }

    /* ------------------------------------------------------------------------------------- presets --- */
    /* Init and three SIGNATURE sounds to learn from; your own ones live in Documents/D4WN/Presets/4AM */
    using Preset = fouram::Preset;
    static const std::vector<Preset>& factory() { return fouram::factoryPresets(); }
    static File userFolder() { return d4wnHome().getChildFile ("Presets").getChildFile ("4AM"); }
    String presetName() const { return state.getProperty ("presetName", "Init").toString(); }
    void applyValues (const std::function<float (int)>& value, const String& name, int sound, const String& macros)
    {
        if (auto* u = getUndoManager(); u != nullptr && oneUndoStep() == 0) u->beginNewTransaction();
        for (int p = 0; p < fouram::NPAR; ++p) params[p]->setParameter (value (p), sendNotification);
        state.setProperty (soundID, sound, getUndoManager());
        state.setProperty (macrosID, macros, getUndoManager());
        state.setProperty ("presetName", name, getUndoManager());
    }
    void loadFactory (int i)
    {
        const auto& pr = factory()[(size_t) jlimit (0, (int) factory().size() - 1, i)];
        applyValues ([&pr] (int p) { for (auto& [k, v] : pr.v) if (k == p) return v; return fouram::info (p).def; }, pr.name, 2, String (fouram::mapOf (pr).text()));
    }
    void loadUser (const File& f)
    {
        auto xml = parseXML (f);
        if (xml == nullptr) return;
        applyValues ([&xml] (int p) { return (float) xml->getDoubleAttribute (fouram::info (p).id, fouram::info (p).def); }, f.getFileNameWithoutExtension(),
                     xml->getIntAttribute ("sound", 1), xml->getStringAttribute ("macros"));   /* (a file without it: the first 4AM) */
    }
    String presetText() const
    {
        XmlElement x ("FOURAM");
        for (int p = 0; p < fouram::NPAR; ++p) x.setAttribute (fouram::info (p).id, params[p]->getCurrentValue());
        x.setAttribute ("sound", isFirst() ? 1 : 2);
        x.setAttribute ("macros", state.getProperty (macrosID).toString());
        return x.toString();
    }
    /* a .4am from somewhere else (Discord): copied into your presets, then loaded */
    void importFile()
    {
        auto fc = std::make_shared<FileChooser> ("Load a 4AM preset", File::getSpecialLocation (File::userHomeDirectory).getChildFile ("Downloads"), "*.4am");
        fc->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [this, fc, keep = te::Plugin::Ptr (this)] (const FileChooser& f) {
            const auto src = f.getResult();
            if (! src.existsAsFile() || parseXML (src) == nullptr) return;
            userFolder().createDirectory();
            const auto dst = userFolder().getNonexistentChildFile (src.getFileNameWithoutExtension(), ".4am", false);
            src.copyFileTo (dst);
            loadUser (dst);
        });
    }
    void saveUser (const String& name)
    {
        userFolder().createDirectory();
        userFolder().getChildFile (File::createLegalFileName (name) + ".4am").replaceWithText (presetText());
        state.setProperty ("presetName", name, getUndoManager());
    }
    void presetMenu (Component* near, Rectangle<int> screenArea = {})   /* screenArea: open right under that spot */
    {
        PopupMenu m;
        m.addSectionHeader ("4AM  -  " + presetName());
        const auto& f = factory();
        for (int i = 0; i < (int) f.size(); ++i) m.addItem (f[(size_t) i].name, true, presetName() == f[(size_t) i].name, [this, i] { loadFactory (i); });
        auto files = userFolder().findChildFiles (File::findFiles, false, "*.4am");
        files.sort();
        if (! files.isEmpty())
        {
            m.addSeparator();
            for (auto& fl : files) m.addItem (fl.getFileNameWithoutExtension(), true, presetName() == fl.getFileNameWithoutExtension(), [this, fl] { loadUser (fl); });
        }
        m.addSeparator();
        m.addItem ("Save as ...", [this] { saveAs(); });
        m.addItem ("Load a preset file ... (from Discord)", [this] { importFile(); });
        m.addItem ("Open the presets folder", [] { userFolder().createDirectory(); userFolder().startAsProcess(); });
        m.showMenuAsync (! screenArea.isEmpty() ? PopupMenu::Options().withTargetScreenArea (screenArea)
                         : near != nullptr ? PopupMenu::Options().withTargetComponent (near) : PopupMenu::Options());
    }

    void saveAs()
    {
        auto* w = new AlertWindow ("SAVE 4AM PRESET", "Name:", MessageBoxIconType::NoIcon);
        w->addTextEditor ("n", presetName() == "Init" ? String ("My sound") : (presetName().contains (" - ") ? presetName().fromFirstOccurrenceOf (" - ", false, false) : presetName()));
        w->addButton ("SAVE", 1, KeyPress (KeyPress::returnKey));
        w->addButton ("CANCEL", 0, KeyPress (KeyPress::escapeKey));
        w->enterModalState (true, ModalCallbackFunction::create ([this, w] (int r) {
            if (r == 1 && w->getTextEditorContents ("n").trim().isNotEmpty()) saveUser (w->getTextEditorContents ("n").trim());
        }), true);
    }
    /* < > on the panel: through the factory sounds, then your own */
    void stepPreset (int dir)
    {
        StringArray names; juce::Array<File> files;
        for (auto& f : factory()) { names.add (f.name); files.add ({}); }
        auto user = userFolder().findChildFiles (File::findFiles, false, "*.4am"); user.sort();
        for (auto& f : user) { names.add (f.getFileNameWithoutExtension()); files.add (f); }
        int i = names.indexOf (presetName());
        i = ((i < 0 ? 0 : i + dir) % names.size() + names.size()) % names.size();
        if (files[i] == File()) loadFactory (i); else loadUser (files[i]);
    }
    /* CHOP's 16 steps, saved with the song */
    int chopPattern() const { return (int) state.getProperty ("chopPattern", 0xB6D6); }
    void setChopPattern (int v) { state.setProperty ("chopPattern", v & 0xffff, getUndoManager()); }

    te::AutomatableParameter::Ptr params[fouram::NPAR];
private:
    static inline const Identifier soundID { "sound" }, macrosID { "macros" };
    void readState()
    {
        soundIs = (int) state.getProperty (soundID, 1);
        chopNow = chopPattern();
        const auto text = state.getProperty (macrosID).toString();
        if (text == mapText && mapRead) return;
        mapText = text; mapRead = true;
        const auto m = map();
        for (size_t k = 0; k < homes.size(); ++k) homes[k] = m.home[k];
        engine.setMap (m);
    }
    std::atomic<int> soundIs { 1 }, chopNow { 0xB6D6 };
    std::array<std::atomic<float>, fouram::NMACRO> homes {};
    String mapText; bool mapRead = false, wasFirst = false;
    int firstPar[fouramfirst::NPAR] {};
    CachedValue<float> values[fouram::NPAR];
    fouram::Engine engine;
    fouramfirst::Engine first;
    CriticalSection lock;
    double sr = 48000;
};
