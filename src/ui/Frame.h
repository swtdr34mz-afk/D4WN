/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* The frame around every view (Bitwig's idea, made simpler): on the left the INSPECTOR shows whatever was clicked
 * last (a rack lane, a clip, a track) with a NEXT STEP that does the obvious thing in one click; at the bottom the
 * DEVICES of the selected track, instrument and effects as cards with their knobs. Both stay while the view
 * in the middle changes, so nothing has to be opened and closed all the time. */
#pragma once
#include "LaneEdit.h"
#include "../Pump.h"
#include "Hologram.h"
#include "AssistCard.h"
#include "TrigStrip.h"

void openPluginWindow (te::Plugin&);

/* ---------------------------------------------------------------------------------------- INSPECTOR --- */
class Inspector : public Component, private Timer
{
public:
    std::function<int()> view;                 /* 0 BEAT, 1 TRACK, 2 MIX, ... */
    std::function<void (int)> setView;
    std::function<void (const File&)> openSlicer;
    std::function<void()> onEditKit;           /* opens the KIT panel in the lower zone */

    explicit Inspector (Session& se) : s (se), lanes (se)
    {
        addChildComponent (lanes);
        lanes.showTitle = false;
        lanes.lane = [this] { return s.beatLane; };
        lanes.onLoad = [this] {
            auto fc = std::make_shared<FileChooser> ("Load a sample", File(), "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3");
            fc->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [this, fc] (const FileChooser& f) {
                if (f.getResult().existsAsFile()) loadToLane (f.getResult()); });
        };
        lanes.onSlice = [this] (const File& f) { if (openSlicer) openSlicer (f); };
        const char* names[3] = { "SOUND", "SHAPE", "PLAY" };
        for (int i = 0; i < 3; ++i)
        {
            auto& b = pageBtn[i];
            b.text = names[i];
            b.textHeight = 10.5f;
            addChildComponent (b);
            b.isOn = [this, i] { return lanes.page == i + 1; };
            b.onClick = [this, i] { lanes.page = i + 1; lanes.update(); for (auto& x : pageBtn) x.repaint(); };
        }
        for (int i = 0; i < 3; ++i)
        {
            auto* k = trackKnobs.add (new ArtKnob (44.0f, (uint32) (800 + i)));
            addChildComponent (k);
        }
        for (int i = 0; i < 3; ++i) { addChildComponent (clipBtn[i]); clipBtn[i].textHeight = 10.5f; }
        for (int i = 0; i < 4; ++i) { addChildComponent (nextBtn[i]); nextBtn[i].textHeight = 10.5f; nextBtn[i].light = theme::GLOW; }
        for (auto* b : { &inBtn, &outBtn }) { addChildComponent (*b); b->textHeight = 10.5f; }
        inBtn.onClick = [this] { inMenu(); };
        outBtn.onClick = [this] { outMenu(); };
        addChildComponent (holo);
        addChildComponent (assistBtn);
        addChildComponent (card);
        assistBtn.setTooltip ("ASSIST: listens to this channel and sets its EQ, compressor and gate - a careful start, off with one click");
        assistBtn.isOn = [this] { auto* t = assistTrack(); return t != nullptr && Assistant::isOn (*t); };
        assistBtn.onClick = [this] { openAssist (assistTrack()); };
        card.onClose = [this] { openAssist (nullptr); };
        startTimerHz (8);
    }

    void paint (Graphics& g) override
    {
        using namespace theme;
        g.fillAll (theme::dark (0xff0d0f12));
        g.setColour (LINE);
        g.drawVerticalLine (getWidth() - 1, 0, (float) getHeight());
        auto r = getLocalBounds().reduced (14, 10).toFloat();
        print (g, "INSPECTOR", r.withHeight (14), Justification::centredLeft, 10.0f, DIM);
        g.setColour (colour);
        g.fillRoundedRectangle (r.getX(), r.getY() + 22, 10, 34, 3);
        print (g, title, Rectangle<float> (r.getX() + 18, r.getY() + 18, r.getWidth() - 18, 24), Justification::centredLeft, 17.0f);
        print (g, sub, Rectangle<float> (r.getX() + 18, r.getY() + 42, r.getWidth() - 18, 14), Justification::centredLeft, 10.0f, DIM);
        /* facts: small labelled boxes */
        for (int i = 0; i < facts.size(); ++i)
        {
            auto b = factBox (i).toFloat();
            g.setColour (WELL);
            g.fillRoundedRectangle (b, 5);
            g.setColour (LINE);
            g.drawRoundedRectangle (b.reduced (0.5f), 5, 1);
            print (g, facts[i].first, b.reduced (7, 4).withHeight (11), Justification::centredLeft, 8.5f, DIM);
            print (g, facts[i].second, b.reduced (7, 4).withTrimmedTop (12), Justification::centredLeft, 12.0f);
        }
        for (int i = 0; i < trackKnobs.size(); ++i)
            if (trackKnobs[i]->isVisible())
            {
                auto kb = trackKnobs[i]->getBounds().toFloat();
                print (g, knobNames[i], kb.withY (kb.getY() - 14).withHeight (12), Justification::centred, 9.0f, DIM);
            }
        /* ROUTING */
        if (routing)
        {
            auto ra = routeArea.toFloat();
            print (g, "ROUTING", ra.withHeight (12), Justification::centredLeft, 9.5f, DIM);
            g.setColour (LINE);
            g.drawHorizontalLine (routeArea.getY() + 15, ra.getX() + 62.0f, ra.getRight());
            const char* labels[4] = { "IN", "OUT", "SENDS", "DUCKS" };
            for (int i = 0; i < 4; ++i)
            {
                auto row = Rectangle<float> (ra.getX(), ra.getY() + 22.0f + (float) i * 32.0f, ra.getWidth(), 28.0f);
                print (g, labels[i], row.withWidth (52.0f), Justification::centredLeft, 9.5f, DIM);
                if (i >= 2) print (g, i == 2 ? sendText : duckText, row.withTrimmedLeft (56.0f), Justification::centredLeft, 11.0f, i == 3 && duckText == "-" ? DIM : TEXT);
            }
        }
        /* NEXT STEP */
        if (nextText.isNotEmpty())
        {
            auto n = nextArea().toFloat();
            g.setColour (GLOW.withAlpha (0.07f));
            g.fillRoundedRectangle (n, 9);
            g.setColour (GLOW.withAlpha (0.4f));
            g.drawRoundedRectangle (n.reduced (0.5f), 9, 1);
            print (g, "NEXT STEP", n.reduced (10, 8).withHeight (12), Justification::centredLeft, 9.5f, GLOW);
            print (g, nextText, n.reduced (10, 8).withTrimmedTop (16).withHeight (32), Justification::topLeft, 11.5f, TEXT, 2);
        }
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (14, 10);
        r.removeFromTop (64);
        const int top = r.getY();
        if (false)
        {
            auto tabs = r.removeFromTop (26);
            const int tw = (tabs.getWidth() - 4) / 3;
            for (auto& b : pageBtn) { b.setBounds (tabs.removeFromLeft (tw)); tabs.removeFromLeft (2); }
            lanes.setBounds (r.withBottom (nextArea().getY() - 6));
        }
        factTop = top;
        auto k = Rectangle<int> (r.getX(), top + factRows() * 46 + (mode == Mode::notes ? 66 : 22), r.getWidth(), 60);
        const int kw = k.getWidth() / 3;
        for (auto* kn : trackKnobs) kn->setBounds (k.removeFromLeft (kw).withSizeKeepingCentre (48, 56));
        auto b = Rectangle<int> (r.getX(), top + factRows() * 46 + 6, r.getWidth(), 30);
        const int bw = (b.getWidth() - 8) / 3;
        for (auto& c : clipBtn) { c.setBounds (b.removeFromLeft (bw)); b.removeFromLeft (4); }
        {
            /* NEXT STEP's buttons: one row of two, or two rows when there are three or four */
            int shown = 0; for (auto& b : nextBtn) if (b.isVisible()) ++shown;
            auto n = nextArea().reduced (10, 8);
            const int rows = shown > 2 ? 2 : 1;
            auto nb = n.removeFromBottom (rows * 28 + (rows - 1) * 4);
            const int nw = (nb.getWidth() - 6) / 2;
            for (int i = 0; i < 4; ++i)
            {
                auto cell = Rectangle<int> (nb.getX() + (i % 2) * (nw + 6), nb.getY() + (i / 2) * 32, nw, 28);
                if (shown == 1 && i == 0) cell = nb.withHeight (28);
                nextBtn[i].setBounds (cell);
            }
        }
        /* the hologram stands in the empty space between the controls and NEXT STEP */
        int used = top + factRows() * 46 + 40;
        for (auto* kn : trackKnobs) if (kn->isVisible()) used = jmax (used, kn->getBottom() + 18);
        inBtn.setVisible (routing); outBtn.setVisible (routing);
        if (routing)
        {
            routeArea = Rectangle<int> (r.getX(), used - 4, r.getWidth(), 22 + 4 * 32);
            inBtn.setBounds (routeArea.getX() + 56, routeArea.getY() + 22, routeArea.getWidth() - 56, 28);
            outBtn.setBounds (routeArea.getX() + 56, routeArea.getY() + 54, routeArea.getWidth() - 56, 28);
            used = routeArea.getBottom() + 12;
        }
        /* ASSIST: one button; its card stands where she stands while it is open. On a small screen it takes the room
           of what is above it, and NEXT STEP's if that is not enough */
        auto* at = assistTrack();
        const bool cardOpen = at != nullptr && assistFor == at->itemID;
        assistBtn.setVisible (at != nullptr && ! cardOpen);
        card.setVisible (cardOpen);
        if (at != nullptr && ! cardOpen) { assistBtn.setBounds (r.getX(), used, r.getWidth(), 28); used += 28 + 10; }
        if (cardOpen)
        {
            const int need = card.wantedHeight(), bottom = nextArea().getY() - 8;
            const int y = jmax (factTop, jmin (used, bottom - need));
            card.setBounds (r.getX(), y, r.getWidth(), jmin (need, getHeight() - 10 - y));
            card.toFront (false);
            used = card.getBottom() + 8;
        }
        auto free = Rectangle<int> (0, used, getWidth() - 1, nextArea().getY() - 8 - used);
        holo.setBounds (free);
        holo.setVisible (free.getHeight() > 160);
        holo.toBack();
    }

private:
    Session& s;
    LanePanel lanes;
    Hologram holo { s };
    CapButton assistBtn { "ASSIST", 850 };
    AssistCard card { s };
    te::EditItemID assistFor;                 /* the channel whose card is open */
    te::AudioTrack* assistTrack() const
    {
        if (mode == Mode::none) return nullptr;
        if (mode == Mode::lane) return s.beatTrack();
        if (mode != Mode::track) if (auto* c = s.selectedClip()) return dynamic_cast<te::AudioTrack*> (c->getTrack());
        return s.selectedTrack();
    }
    CapButton pageBtn[3] { { "", 811 }, { "", 812 }, { "", 813 } };
    OwnedArray<ArtKnob> trackKnobs;
    StringArray knobNames;
    CapButton clipBtn[3] { { "QUANTIZE", 821 }, { "HUMANIZE", 822 }, { "DUPLICATE", 823 } };
    CapButton nextBtn[4] { { "", 831 }, { "", 832 }, { "", 833 }, { "", 834 } };
    /* ROUTING of the selected track: where it comes from, where it goes (master or a group), sends, ducking */
    CapButton inBtn { "", 841 }, outBtn { "", 842 };
    String sendText, duckText;
    bool routing = false;
    Rectangle<int> routeArea;
    void inMenu();
    void quickFx (te::AudioTrack&, Component& near);
    void outMenu();
    enum class Mode { none, lane, clip, notes, track } mode = Mode::none;
    /* the key editor's selection, only notes that still belong to the selected clip */
    Array<te::MidiNote*> selectedNotes() const
    {
        Array<te::MidiNote*> out;
        auto* c = s.selectedClip();
        if (c == nullptr || s.noteSelection == nullptr) return out;
        const auto& all = c->getSequence().getNotes();
        for (auto* n : *s.noteSelection) if (all.contains (n)) out.add (n);
        return out;
    }
    String title, sub, nextText, sig;
    Colour colour = theme::GLOW;
    Array<std::pair<String, String>> facts;
    int factTop = 74;

    int factRows() const { return (facts.size() + 1) / 2; }
    Rectangle<int> factBox (int i) const
    {
        const int w = (getWidth() - 28 - 6) / 2;
        return { 14 + (i % 2) * (w + 6), factTop + (i / 2) * 46, w, 40 };
    }
    Rectangle<int> nextArea() const
    {
        int shown = 0; for (auto& b : nextBtn) if (b.isVisible()) ++shown;
        const int h = shown > 2 ? 134 : 102;
        return nextText.isEmpty() ? Rectangle<int> (14, getHeight() - 10, getWidth() - 28, 0) : Rectangle<int> (14, getHeight() - h - 10, getWidth() - 28, h);
    }

    void timerCallback() override
    {
        if (! isVisible()) return;
        /* rebuild when what is selected changes; the values themselves repaint on their own */
        const int v = view ? view() : 1;
        auto* t = s.selectedTrack();
        auto* c = s.selectedClip();
        auto* sc = s.stepClip();
        String now = String (v) + "|" + (t != nullptr ? t->itemID.toString() : String()) + "|" + (c != nullptr ? c->itemID.toString() + String (c->getSequence().getNumNotes()) : String())
                     + "|" + String (s.beatLane) + "|" + String (selectedNotes().size()) + "|" + String ((int64) (pointer_sized_int) (selectedNotes().isEmpty() ? nullptr : selectedNotes().getFirst())) + "|" + String (sc != nullptr ? sc->getChannels().size() : 0) + "|" + (t != nullptr ? String (t->pluginList.size()) : String());
        now << "|" << (s.stepClip() != nullptr ? 1 : 0);
        if (now != sig) { sig = now; rebuild(); }
        else repaint();
    }

    void rebuild()
    {
        using namespace theme;
        const int v = view ? view() : 1;
        auto* t = s.selectedTrack();
        auto* clip = s.selectedClip();
        facts.clear();
        knobNames.clear();
        nextText = {};
        for (auto& b : nextBtn) { b.setVisible (false); b.onClick = nullptr; }
        for (auto* k : trackKnobs) k->setVisible (false);
        for (auto& b : clipBtn) b.setVisible (false);
        routing = false;
        const auto notes = selectedNotes();
        mode = v == 0 ? Mode::lane : clip != nullptr && v == 1 ? (notes.isEmpty() ? Mode::clip : Mode::notes) : t != nullptr ? Mode::track : Mode::none;
        lanes.setVisible (false);                 /* the lane's sound is edited in the KIT panel down below */
        for (auto& b : pageBtn) b.setVisible (false);
        auto next = [this] (const String& text, std::initializer_list<std::pair<const char*, std::function<void()>>> acts) {
            nextText = text;
            int i = 0;
            for (auto& [label, fn] : acts) { nextBtn[i].text = label; nextBtn[i].onClick = fn; nextBtn[i].setVisible (true); ++i; }
        };

        if (mode == Mode::lane)
        {
            auto* sc = s.stepClip();
            auto* ch = sc != nullptr ? sc->getChannels()[s.beatLane] : nullptr;
            title = ch != nullptr ? ch->name.get().toUpperCase() : String ("BEAT");
            sub = s.kit() != nullptr ? "K1T  |  lane " + String (s.beatLane + 1) : "KIT: " + (s.beatInstrument() != nullptr ? s.beatInstrument()->getName() : String ("none"));
            colour = Colour (0xffff8a3d);
            if (lanes.page < 1) lanes.page = 1;
            lanes.update();
            auto* k = s.kit();
            if (k != nullptr && ch != nullptr)
            {
                const int nt = ch->noteNumber.get(), m = (int) k->flag (nt, "machine", 0), ck = (int) k->flag (nt, "choke", 0);
                facts.add ({ "MACHINE", kit::machineName (m) });
                facts.add ({ "NOTE", MidiMessage::getMidiNoteName (nt, true, true, 3) });
                facts.add ({ "CHOKE", ck == 0 || ck > 4 ? String ("off") : String (ck) });
            }
            if (k != nullptr && ch != nullptr && (int) k->flag (ch->noteNumber.get(), "machine", 0) == 0 && ! k->padFile (ch->noteNumber.get()).existsAsFile())
                next ("This lane has no sound yet.", { { "LOAD SAMPLE", [this] { lanes.onLoad(); } } });
            else if (k != nullptr && ch != nullptr && (int) k->flag (ch->noteNumber.get(), "choke", 0) == 7)
                next ("The loop is sliced into lanes. Flip it:", { { "VARY PATTERN", [this] { vary(); } }, { "MAKE A FILL", [this] { fill(); } } });
            else if (sc != nullptr)
                next ("Shape the sound in the KIT panel, or give the pattern a twist:", { { "EDIT SOUND", [this] { if (onEditKit) onEditKit(); } }, { "MAKE A FILL", [this] { fill(); } },
                                                                                            { "SWING 16THS", [this] { swingAll(); } } });
        }
        else if (mode == Mode::clip)
        {
            auto* tr = dynamic_cast<te::AudioTrack*> (clip->getTrack());
            title = clip->getName().toUpperCase();
            sub = "clip on " + (tr != nullptr ? tr->getName() : String());
            colour = tr != nullptr ? tr->getColour() : GLOW;
            const double len = clip->getLengthInBeats().inBeats();
            auto& seq = clip->getSequence();
            int off = 0, n = seq.getNumNotes();
            for (auto* nt : seq.getNotes()) { const double b = nt->getStartBeat().inBeats() * 4.0; if (std::abs (b - std::round (b)) > 0.04) ++off; }
            facts.add ({ "LENGTH", String (len / 4.0, len / 4.0 == std::floor (len / 4.0) ? 0 : 2) + " bars" });
            facts.add ({ "NOTES", String (n) });
            facts.add ({ "START", "bar " + String ((int) (clip->getStartBeat().inBeats() / 4.0) + 1) });
            facts.add ({ "LOOP", clip->isLooping() ? "on" : "off" });
            clipBtn[0].text = "QUANTIZE"; clipBtn[1].text = "HUMANIZE"; clipBtn[2].text = "DUPLICATE";
            for (int i = 0; i < 3; ++i) clipBtn[i].setVisible (true);
            clipBtn[0].onClick = [this] { s.quantizeClips (0.25); sig = {}; };
            clipBtn[1].onClick = [this] { humanize (s.selectedClip()); sig = {}; };
            clipBtn[2].onClick = [this] { s.duplicateClips (1); sig = {}; };
            if (off > 0) next (String (off) + (off == 1 ? " note sits" : " notes sit") + " off the 16th grid.", { { "QUANTIZE", [this] { s.quantizeClips (0.25); sig = {}; } } });
            else if (n >= 4) next ("Every note sits exactly on the grid - a little life?", { { "HUMANIZE", [this] { humanize (s.selectedClip()); sig = {}; } }, { "DUPLICATE", [this] { s.duplicateClips (1); } } });
            else if (n == 0) next ("The clip is empty: play it in with R, or draw notes below.", {});
        }
        else if (mode == Mode::notes)
        {
            auto* tr = dynamic_cast<te::AudioTrack*> (clip->getTrack());
            title = "NOTES";
            sub = String (notes.size()) + " selected in " + clip->getName();
            colour = tr != nullptr ? tr->getColour() : GLOW;
            int lo = 127, hi = 0, vel = 0, off = 0;
            double len = 0;
            for (auto* n : notes)
            {
                lo = jmin (lo, n->getNoteNumber()); hi = jmax (hi, n->getNoteNumber());
                vel += n->getVelocity(); len += n->getLengthBeats().inBeats();
                const double b = n->getStartBeat().inBeats() * 4.0;
                if (std::abs (b - std::round (b)) > 0.04) ++off;
            }
            auto name = [] (int nn) { return MidiMessage::getMidiNoteName (nn, true, true, 3); };
            facts.add ({ "VELOCITY", String (vel / notes.size()) });
            facts.add ({ "LENGTH", String (len / notes.size() * 4.0, 2) + " 16ths" });
            facts.add ({ "KEYS", lo == hi ? name (lo) : name (lo) + "-" + name (hi) });
            facts.add ({ "OFF GRID", String (off) });
            /* VELOCITY: all selected notes at once */
            auto* k = trackKnobs[0];
            knobNames.add ("VELOCITY");
            k->get = [this] { auto ns = selectedNotes(); int v = 0; for (auto* n : ns) v += n->getVelocity(); return ns.isEmpty() ? 0.0f : (float) v / (float) ns.size() / 127.0f; };
            k->set = [this] (float x) { auto ns = selectedNotes(); auto* c = s.selectedClip(); if (c == nullptr) return; for (auto* n : ns) n->setVelocity (jlimit (1, 127, roundToInt (x * 127.0f)), &c->edit.getUndoManager()); };
            k->text = [this] { auto ns = selectedNotes(); int v = 0; for (auto* n : ns) v += n->getVelocity(); return ns.isEmpty() ? String() : String (v / ns.size()); };
            k->resetTo = 100.0f / 127.0f;
            k->setVisible (true);
            clipBtn[0].text = "HUMANIZE"; clipBtn[1].text = "OCT +"; clipBtn[2].text = "OCT -";
            for (int i = 0; i < 3; ++i) clipBtn[i].setVisible (true);
            auto shift = [this] (int by) { auto* c = s.selectedClip(); if (c == nullptr) return; for (auto* n : selectedNotes()) n->setNoteNumber (jlimit (0, 127, n->getNoteNumber() + by), &c->edit.getUndoManager()); sig = {}; };
            clipBtn[0].onClick = [this] { humanizeNotes (selectedNotes()); sig = {}; };
            clipBtn[1].onClick = [shift] { shift (12); };
            clipBtn[2].onClick = [shift] { shift (-12); };
            if (off == 0 && notes.size() >= 3)
                next ("Every selected note sits exactly on the grid - a little life?", { { "HUMANIZE", [this] { humanizeNotes (selectedNotes()); sig = {}; } } });
            else if (off > 0)
                next (String (off) + " of them sit off the 16th grid.", { { "SNAP TO 16THS", [this] {
                    auto* c = s.selectedClip(); if (c == nullptr) return;
                    for (auto* n : selectedNotes()) n->setStartAndLength (te::BeatPosition::fromBeats (std::round (n->getStartBeat().inBeats() * 4.0) / 4.0), n->getLengthBeats(), &c->edit.getUndoManager());
                    sig = {}; } } });
        }
        else if (mode == Mode::track)
        {
            title = t->getName().toUpperCase();
            colour = t->getColour();
            te::Plugin* inst = nullptr;
            int fx = 0;
            for (auto* p : t->pluginList.getPlugins())
            {
                if (inst == nullptr && p->isSynth()) inst = p;
                else if (! Session::isHiddenPlugin (*p) && dynamic_cast<te::VolumeAndPanPlugin*> (p) == nullptr && dynamic_cast<te::LevelMeterPlugin*> (p) == nullptr) ++fx;
            }
            sub = inst != nullptr ? inst->getName() : String ("audio track");
            facts.add ({ "INSTRUMENT", inst != nullptr ? inst->getName().substring (0, 14) : String ("-") });
            facts.add ({ "EFFECTS", String (fx) });
            auto* vp = t->getVolumePlugin();
            auto* pump = s.pumpOf (t);
            Array<te::AutomatableParameter*> ps;
            if (vp != nullptr) { ps.add (vp->volParam.get()); ps.add (vp->panParam.get()); knobNames.add ("VOLUME"); knobNames.add ("PAN"); }
            if (pump != nullptr) { ps.add (pump->depth.get()); knobNames.add (pump->getSource() == PumpPlugin::tempo ? String ("PUMP") : "DUCK " + String (PumpPlugin::sourceName (pump->getSource()))); }
            for (int i = 0; i < ps.size(); ++i)
            {
                auto* ap = ps[i];
                auto* k = trackKnobs[i];
                k->get = [ap] { return ap->getCurrentNormalisedValue(); };
                k->set = [ap] (float x) { ap->setNormalisedParameter (x, sendNotification); };
                k->text = [ap] { return ap->getCurrentValueAsString(); };
                k->resetTo = ap->valueRange.convertTo0to1 (ap->getDefaultValue().value_or (ap->getCurrentValue()));
                k->bipolar = ap->valueRange.start < 0 && std::abs (ap->valueRange.end + ap->valueRange.start) < 1.0e-4f;   /* pan, detune: lit from the middle */
                k->setVisible (true);
            }
            /* ROUTING */
            routing = true;
            inBtn.text = Session::isInstrumentTrack (*t) ? String ("ALL KEYBOARDS") : (s.inputOf (*t).isNotEmpty() ? s.inputOf (*t).toUpperCase() : String ("NO INPUT"));
            auto* grp = s.groupOf (*t);
            outBtn.text = grp != nullptr ? "GROUP: " + grp->getName().toUpperCase() : String ("MASTER");
            outBtn.light = grp != nullptr ? s.groupColour (*grp) : GLOW;
            const int rev = roundToInt (s.sendLevel (*t, 0) * 100.0f), dly = roundToInt (s.sendLevel (*t, 1) * 100.0f);
            sendText = "REVERB " + String (rev) + "%   DELAY " + String (dly) + "%";
            auto* sc = s.sidechainOf (*t);
            duckText = sc != nullptr ? "under " + sc->getName() : String ("-");
            const bool ducked = pump != nullptr && pump->isEnabled();
            if (ducked && sc == nullptr) duckText = pump->getSource() == PumpPlugin::tempo ? String ("PUMP in tempo") : "to the " + String (PumpPlugin::sourceName (pump->getSource())).toLowerCase();
            if (! ducked && t != s.beatTrack() && s.beatTrack() != nullptr && inst != nullptr)
                next ("Make room for the kick: this track dips on every kick.", { { "DUCK TO KICK", [this, t] { s.duckTo (*t, PumpPlugin::kick); sig = {}; } },
                                                                                  { "QUICK FX", [this, t] { quickFx (*t, nextBtn[1]); } } });
            else if (t != s.beatTrack())
                next (fx == 0 ? "No effects yet - one click does the usual." : "One click: duck, space, echo, dirt, low cut.",
                      { { "QUICK FX", [this, t] { quickFx (*t, nextBtn[0]); } }, { "ADD EFFECT", [this] { if (onAddEffect) onAddEffect(); } } });
            else if (fx == 0)
                next ("No effects on this track yet.", { { "ADD EFFECT", [this] { if (onAddEffect) onAddEffect(); } } });
        }
        else { title = "NOTHING SELECTED"; sub = "click a track, a clip or a rack lane"; colour = DIM; }
        /* QUICK FX: always there, whatever is selected - for the track of the clip, the lane or the track */
        {
            te::AudioTrack* qt = mode == Mode::lane ? s.beatTrack()
                               : clip != nullptr ? dynamic_cast<te::AudioTrack*> (clip->getTrack()) : t;
            bool has = false; int used = 0;
            for (auto& b : nextBtn) if (b.isVisible()) { ++used; has = has || b.text == "QUICK FX"; }
            if (qt != nullptr && ! has && used < 4)
            {
                if (nextText.isEmpty()) nextText = "One click: duck, space, echo, dirt, low cut.";
                nextBtn[used].text = "QUICK FX";
                nextBtn[used].onClick = [this, qt, used] { quickFx (*qt, nextBtn[used]); };
                nextBtn[used].setVisible (true);
            }
        }
        resized();
        repaint();
    }

public:
    std::function<void()> onAddEffect;
    void openAssist (te::AudioTrack* t)       /* null: close */
    {
        assistFor = t != nullptr ? t->itemID : te::EditItemID();
        card.setTrack (t);
        resized();
        repaint();
    }
    void showNow() { sig = {}; rebuild(); }
    AssistCard& assistCard() { return card; }
    int routingSelfTest()   /* tests: the OUT menu's actions, without the menu */
    {
        auto* t = s.selectedTrack();
        if (t == nullptr) return 1;
        auto* g = s.makeGroup ({ t }, "DRUMS");
        sig = {}; rebuild();
        const bool inGroup = outBtn.text == "GROUP: DRUMS" && routing;
        s.leaveGroup (*t); s.dropEmptyGroups();
        sig = {}; rebuild();
        return (g != nullptr && inGroup && outBtn.text == "MASTER") ? 0 : 1;
    }
    /* the song is about to be replaced: drop every pointer into it */
    void forget()
    {
        assistFor = {}; card.setTrack (nullptr); card.setVisible (false); assistBtn.setVisible (false);
        routing = false; inBtn.setVisible (false); outBtn.setVisible (false);
        for (auto* k : trackKnobs) { k->setVisible (false); k->get = [] { return 0.0f; }; k->set = [] (float) {}; k->text = [] { return String(); }; }
        for (auto& b : nextBtn) { b.setVisible (false); b.onClick = nullptr; }
        for (auto& b : clipBtn) { b.setVisible (false); b.onClick = nullptr; }
        sig = "-";
        mode = Mode::none;
    }
private:
    void loadToLane (const File& f)
    {
        auto* sc = s.stepClip();
        auto* k = s.ensureKit();
        auto* ch = sc != nullptr ? sc->getChannels()[s.beatLane] : nullptr;
        if (k == nullptr || ch == nullptr) return;
        k->removePad (ch->noteNumber.get());
        k->setPadFile (ch->noteNumber.get(), f);
        ch->name = f.getFileNameWithoutExtension();
        sig = {};
        s.changed();
    }
    /* VARY PATTERN: a few steps of a sliced loop move to a neighbour (the flip a producer would do by hand) */
    void vary()
    {
        auto* sc = s.stepClip();
        if (sc == nullptr) return;
        auto p = sc->getPattern (0);
        Random rnd;
        const int n = p.getNumNotes();
        for (int ch = 0; ch < sc->getChannels().size(); ++ch)
            for (int st = 0; st < n; ++st)
                if (p.getNote (ch, st) && rnd.nextFloat() < 0.3f)
                {
                    const int to = jlimit (0, n - 1, st + (rnd.nextBool() ? 2 : -2));
                    if (! p.getNote (ch, to)) { p.setNote (ch, st, false); p.setNote (ch, to, true); }
                }
        s.changed();
    }
    /* MAKE A FILL: the last four steps busier and rising, on the lanes that play the most */
    void fill()
    {
        auto* sc = s.stepClip();
        if (sc == nullptr) return;
        auto p = sc->getPattern (0);
        const int n = p.getNumNotes(), lanesN = sc->getChannels().size();
        Random rnd;
        for (int st = jmax (0, n - 4); st < n; ++st)
        {
            const int ch = jmin (lanesN - 1, 1 + rnd.nextInt (jmax (1, jmin (3, lanesN - 1))));
            p.setNote (ch, st, true);
            p.setVelocity (ch, st, 70 + (st - (n - 4)) * 18);
        }
        s.changed();
    }
    void swingAll()
    {
        if (auto* k = s.kit())
            if (auto* sc = s.stepClip())
                for (auto* ch : sc->getChannels()) k->setKnob (ch->noteNumber.get(), kit::SWING, 0.35f);
        s.say ("Swing on every lane: the off-beat 16ths come a little later");
    }
    void humanizeNotes (const Array<te::MidiNote*>& notes)
    {
        if (notes.isEmpty()) return;
        Random rnd;
        for (auto* n : notes)
        {
            auto* um = &s.edit->getUndoManager();
            n->setStartAndLength (te::BeatPosition::fromBeats (jmax (0.0, n->getStartBeat().inBeats() + (rnd.nextDouble() - 0.5) * 0.03)), n->getLengthBeats(), um);
            n->setVelocity (jlimit (1, 127, n->getVelocity() + rnd.nextInt (17) - 8), um);
        }
    }
    static void humanize (te::MidiClip* c)
    {
        if (c == nullptr) return;
        Random rnd;
        auto* um = &c->edit.getUndoManager();
        for (auto* n : c->getSequence().getNotes())
        {
            n->setStartAndLength (te::BeatPosition::fromBeats (jmax (0.0, n->getStartBeat().inBeats() + (rnd.nextDouble() - 0.5) * 0.03)), n->getLengthBeats(), um);
            n->setVelocity (jlimit (1, 127, n->getVelocity() + rnd.nextInt (17) - 8), um);
        }
    }
};

/* QUICK FX: the usual moves in one click each */
inline void Inspector::quickFx (te::AudioTrack& t, Component& near)
{
    auto* pump = s.pumpOf (&t);
    const int src = pump != nullptr && pump->isEnabled() ? pump->getSource() : -1;
    const bool beat = s.stepClip() != nullptr && &t != s.beatTrack();   /* the beat does not duck under itself */
    PopupMenu m;
    m.addSectionHeader ("DUCK - make room for the drums");
    m.addItem ("DUCK TO KICK  - dips on every kick", beat, src == PumpPlugin::kick, [this, &t] { s.duckTo (t, PumpPlugin::kick); sig = {}; });
    m.addItem ("DUCK TO BEAT  - dips on every hit", beat, src == PumpPlugin::beat, [this, &t] { s.duckTo (t, PumpPlugin::beat); sig = {}; });
    m.addItem ("PUMP  - dips on every beat, no kick needed", true, src == PumpPlugin::tempo, [this, &t] { s.duckTo (t, PumpPlugin::tempo); sig = {}; });
    if (src >= 0) m.addItem ("Duck off", [this, &t] { if (auto* p = s.pumpOf (&t)) p->setEnabled (false); s.say ("Duck off"); sig = {}; });
    if (! beat) m.addItem ("(no beat yet - add a BEAT rack for KICK / BEAT)", false, false, [] {});
    m.addSectionHeader ("SOUND");
    m.addItem ("SPACE  - reverb send 30 %", [this, &t] { s.setSendLevel (t, 0, 0.3f); s.say ("SPACE: reverb send at 30 %"); sig = {}; });
    m.addItem ("ECHO  - delay send 25 %", [this, &t] { s.setSendLevel (t, 1, 0.25f); s.say ("ECHO: delay send at 25 %"); sig = {}; });
    PluginDescription dirt;
    for (auto& d : s.swtdEffects()) if (d.name.containsIgnoreCase ("DRECKSCHLEUDER")) { dirt = d; break; }
    if (dirt.name.isNotEmpty())
        m.addItem ("DIRT  - DRECKSCHLEUDER after the synth", [this, &t, dirt] { s.addEffect (t, dirt); s.say ("DIRT: DRECKSCHLEUDER is on"); sig = {}; });
    else
        m.addItem ("DIRT  - needs DRECKSCHLEUDER (free in P0RT4L)", false, false, [] {});
    if (auto* eq = s.eqOf (&t))
        m.addItem ("LOW CUT  - clears the mud below 150 Hz", [this, eq] {
            eq->loFreq->setParameter (150.0f, sendNotification); eq->loGain->setParameter (StripEqPlugin::minGain, sendNotification);
            eq->setEnabled (true); s.say ("LOW CUT: the low end is free for the kick and the bass"); sig = {}; });
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (near));
}

inline void Inspector::inMenu()
{
    auto* t = s.selectedTrack();
    if (t == nullptr) return;
    PopupMenu m;
    if (Session::isInstrumentTrack (*t))
        m.addItem ("Every keyboard and controller plays the selected instrument track", false, true, [] {});
    else
    {
        const auto now = s.inputOf (*t);
        for (auto& in : s.audioInputs()) m.addItem (in, true, in == now, [this, t, in] { s.setInput (*t, in); sig = {}; });
        if (s.audioInputs().isEmpty()) m.addItem ("No interface inputs - SETUP > Audio and MIDI", false, false, [] {});
    }
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (inBtn));
}

inline void Inspector::outMenu()
{
    auto* t = s.selectedTrack();
    if (t == nullptr) return;
    auto* cur = s.groupOf (*t);
    PopupMenu m;
    m.addSectionHeader ("Where this track goes");
    m.addItem ("MASTER", true, cur == nullptr, [this, t] { s.leaveGroup (*t); s.dropEmptyGroups(); sig = {}; });
    for (auto* g : s.groups())
        m.addItem ("GROUP: " + g->getName(), true, g == cur, [this, t, g] { s.addToGroup (*t, *g); s.dropEmptyGroups(); sig = {}; });
    m.addSeparator();
    m.addSectionHeader ("Into a new group");
    for (auto* name : { "DRUMS", "SYNTHS", "BASS", "VOCALS", "FX" })
        m.addItem (String ("+ ") + name + " group", [this, t, name] { s.makeGroup ({ t }, name); s.dropEmptyGroups(); sig = {}; });
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (outBtn));
}

/* ---------------------------------------------------------------------------------------- DEVICES --- */
class DeviceCard : public Component
{
public:
    DeviceCard (Session& se, te::Plugin& pl, Colour c) : s (se), p (&pl), col (c)
    {
        for (int i = 0; i < 8; ++i)
        {
            auto* k = knobs.add (new ArtKnob (32.0f, (uint32) (900 + i * 13)));
            addChildComponent (k);
        }
        addAndMakeVisible (prev); addAndMakeVisible (nextB);
        prev.textHeight = nextB.textHeight = 10.0f;
        prev.onClick = [this] { page = jmax (0, page - 1); bind(); };
        nextB.onClick = [this] { if ((page + 1) * 8 < params().size()) ++page; bind(); };
        bind();
    }
    std::function<void()> onEditKit;
    te::Plugin* plugin() const { return p.get(); }

    void paint (Graphics& g) override
    {
        using namespace theme;
        auto r = getLocalBounds().toFloat().reduced (1);
        g.setColour (WELL);
        g.fillRoundedRectangle (r, 9);
        g.setColour (LINE_HI);
        g.drawRoundedRectangle (r, 9, 1);
        g.setColour (p != nullptr && p->isEnabled() ? col : DIM);
        g.fillRoundedRectangle (r.withHeight (3).reduced (8, 0), 1.5f);
        if (p == nullptr) return;
        g.fillEllipse (12, 14, 8, 8);
        print (g, name(), Rectangle<float> (26, 9, r.getWidth() - 90, 18), Justification::centredLeft, 11.0f, p->isEnabled() ? TEXT : DIM);
        const int np = params().size();
        if (np > 8) print (g, String (page * 8 + 1) + "-" + String (jmin (np, page * 8 + 8)), Rectangle<float> (r.getRight() - 96, 9, 34, 18), Justification::centredRight, 9.0f, DIM);
        for (int i = 0; i < knobs.size(); ++i)
            if (knobs[i]->isVisible())
            {
                auto kb = knobs[i]->getBounds().toFloat();
                print (g, labels[i], kb.withY (kb.getBottom()).withHeight (12).expanded (6, 0), Justification::centred, 8.5f, DIM);
            }
        if (dynamic_cast<KitPlugin*> (p.get()) != nullptr)
            print (g, "Every lane's sound: click a lane in BEAT,\nthe inspector edits it.", r.reduced (14, 40), Justification::centredLeft, 10.5f, TEXT.withAlpha (0.6f), 3);
        else if (np == 0)
            print (g, "No knobs to show - click the name to open it", r.reduced (14, 40), Justification::centredLeft, 10.5f, TEXT.withAlpha (0.6f), 2);
    }
    void resized() override
    {
        prev.setBounds (getWidth() - 58, 8, 24, 20);
        nextB.setBounds (getWidth() - 30, 8, 24, 20);
        auto g = getLocalBounds().reduced (10).withTrimmedTop (30);
        const int cw = g.getWidth() / 4, ch = jmax (40, g.getHeight() / 2);
        for (int i = 0; i < knobs.size(); ++i)
            knobs[i]->setBounds (Rectangle<int> (g.getX() + (i % 4) * cw, g.getY() + (i / 4) * ch, cw, ch - 12).withSizeKeepingCentre (40, jmin (40, ch - 12)));
    }
    void mouseDown (const MouseEvent& e) override
    {
        if (p == nullptr) return;
        if (e.mods.isPopupMenu() || e.y > 30) { if (e.mods.isPopupMenu()) menu(); return; }
        if (e.x < 24) { p->setEnabled (! p->isEnabled()); repaint(); return; }
        if (dynamic_cast<KitPlugin*> (p.get()) != nullptr) { if (onEditKit) onEditKit(); }
        else openPluginWindow (*p);   /* (4AM: its own panel in the lower zone) */
    }

private:
    Session& s;
    te::Plugin::Ptr p;
    Colour col;
    OwnedArray<ArtKnob> knobs;
    StringArray labels;
    int page = 0;
    CapButton prev { "<", 951 }, nextB { ">", 952 };

    String name() const
    {
        if (auto* fa = dynamic_cast<FourAmPlugin*> (p.get())) return "4AM  |  " + fa->presetName().upToFirstOccurrenceOf (" - ", false, false) + "  v";
        if (dynamic_cast<PumpPlugin*> (p.get()) != nullptr) return "PUMP";
        return p->getName().toUpperCase();
    }
    Array<te::AutomatableParameter*> params() const
    {
        Array<te::AutomatableParameter*> out;
        if (p != nullptr) for (auto* ap : p->getAutomatableParameters()) out.add (ap);
        return out;
    }
    void bind()
    {
        auto ps = params();
        labels.clear();
        prev.setVisible (ps.size() > 8);
        nextB.setVisible (ps.size() > 8);
        for (int i = 0; i < knobs.size(); ++i)
        {
            auto* k = knobs[i];
            auto* ap = page * 8 + i < ps.size() ? ps[page * 8 + i] : nullptr;
            k->setVisible (ap != nullptr);
            labels.add (ap != nullptr ? ap->getParameterShortName (9).toUpperCase() : String());
            if (ap == nullptr) continue;
            k->get = [ap] { return ap->getCurrentNormalisedValue(); };
            k->set = [ap] (float x) { ap->setNormalisedParameter (x, sendNotification); };
            k->text = [ap] { return ap->getCurrentValueAsString().substring (0, 7); };
            k->resetTo = ap->valueRange.convertTo0to1 (ap->getDefaultValue().value_or (ap->getCurrentValue()));
            k->bipolar = ap->valueRange.start < 0 && std::abs (ap->valueRange.end + ap->valueRange.start) < 1.0e-4f;
            k->setTooltip (ap->getParameterName() + "  |  right-click: LEARN a controller knob for it");
            k->onRightClick = [this, ap] { s.startKnobLearn (p.get(), ap); };
            k->repaint();
        }
        repaint();
    }
    void menu()
    {
        PopupMenu m;
        auto* t = dynamic_cast<te::AudioTrack*> (p->getOwnerTrack());
        m.addItem ("Open", [this] { if (dynamic_cast<KitPlugin*> (p.get()) != nullptr) { if (onEditKit) onEditKit(); } else openPluginWindow (*p); });
        m.addItem (p->isEnabled() ? "Bypass" : "Switch on", [this] { p->setEnabled (! p->isEnabled()); repaint(); });
        if (auto* fa = dynamic_cast<FourAmPlugin*> (p.get())) m.addItem ("Presets ...", [this, fa] { fa->presetMenu (this); });
        if (t != nullptr && ! p->isSynth())
        {
            const int i = t->pluginList.indexOf (p.get());
            m.addItem ("Move left", i > 1, false, [t, pp = p, i] { pp->removeFromParent(); t->pluginList.insertPlugin (pp, i - 1, nullptr); });
            m.addItem ("Move right", true, false, [t, pp = p, i] { pp->removeFromParent(); t->pluginList.insertPlugin (pp, i + 1, nullptr); });
        }
        if (t != nullptr)
        {
            /* instruments too (one added twice by mistake): the last one leaves the track silent, so it says so */
            int synths = 0;
            for (auto* q : t->pluginList.getPlugins()) synths += q->isSynth() ? 1 : 0;
            m.addSeparator();
            m.addItem (p->isSynth() && synths <= 1 ? "Remove (the track is silent then)" : "Remove", [this] {
                auto keep = p;
                p->deleteFromParent();
                s.changed();
            });
        }
        m.showMenuAsync ({});
    }
};

/* an effect dragged from the shelf on the right ("fx:..."), or nothing (TrackView.cpp) */
const PluginDescription* draggedEffect (Session&, const String& dragId);

class DeviceStrip : public Component, public DragAndDropTarget, private Timer
{
public:
    /* an effect from the shelf: dropped between two devices it goes right there, anywhere else at the end */
    bool isInterestedInDragSource (const SourceDetails& d) override { return target() != nullptr && d.description.toString().startsWith ("fx:"); }
    void itemDragEnter (const SourceDetails& d) override { itemDragMove (d); }
    void itemDragMove (const SourceDetails& d) override
    {
        /* at the edges of a long chain it moves along */
        if (d.localPosition.x > getWidth() - 40) view.setViewPosition (view.getViewPositionX() + 14, 0);
        else if (d.localPosition.x < 60) view.setViewPosition (jmax (0, view.getViewPositionX() - 14), 0);
        const int to = gapAt (d.localPosition);
        if (to != dropGap) { dropGap = to; placeDrop(); }
    }
    void itemDragExit (const SourceDetails&) override { dropGap = -1; placeDrop(); }
    void itemDropped (const SourceDetails& d) override
    {
        const int to = gapAt (d.localPosition);
        dropGap = -1; placeDrop();
        auto* t = target();
        if (auto* desc = draggedEffect (s, d.description.toString()); t != nullptr && desc != nullptr)
        {
            te::Plugin* before = to < cards.size() ? cards[to]->plugin() : nullptr;
            if (before == nullptr && cards.size() > 0)   /* behind the last one */
                for (auto* p : t->pluginList.getPlugins()) if (before == nullptr && dynamic_cast<te::VolumeAndPanPlugin*> (p) != nullptr) before = p;
            s.addEffect (*t, PluginDescription (*desc), before);
        }
    }
    int gaps() const { return cards.size(); }
    Point<int> gapPoint (int i) const { return { view.getX() - view.getViewPositionX() + (i < cards.size() ? cards[i]->getX() : add.getX() + 20), getHeight() / 2 }; }   /* (for the self-test) */
    std::function<void()> onAddEffect, onEditKit;
    std::function<te::AudioTrack*()> track;   /* whose devices: the selected track (in BEAT: the beat track) */
    void forget() { cards.clear(); sig = "-"; }   /* the song is about to be replaced */
    explicit DeviceStrip (Session& se) : s (se)
    {
        addAndMakeVisible (view);
        view.setViewedComponent (&content, false);
        view.setScrollBarsShown (false, true);
        content.addAndMakeVisible (add);
        add.textHeight = 18.0f;
        add.setTooltip ("Add an effect to this track - or drag one here from the EFFECTS on the right");
        add.onClick = [this] { if (onAddEffect) onAddEffect(); };
        content.addChildComponent (drop);
        startTimerHz (6);
    }
    void paint (Graphics& g) override
    {
        using namespace theme;
        g.fillAll (theme::dark (0xff0f1114));
        g.setColour (LINE);
        g.drawHorizontalLine (0, 0, (float) getWidth());
        Graphics::ScopedSaveState ss (g);
        g.addTransform (AffineTransform::rotation (-MathConstants<float>::halfPi, 14, (float) getHeight() / 2));
        auto* t = track ? track() : s.selectedTrack();
        print (g, (t != nullptr ? t->getName().toUpperCase() : String ("NO TRACK")) + "  DEVICES",
               Rectangle<float> (14 - (float) getHeight() / 2 + 10, (float) getHeight() / 2 - 8, (float) getHeight() - 20, 16), Justification::centred, 9.5f, DIM);
    }
    void resized() override
    {
        view.setBounds (getLocalBounds().withTrimmedLeft (28).reduced (0, 8));
        layout();
    }

private:
    Session& s;
    Viewport view;
    Component content;
    OwnedArray<DeviceCard> cards;
    CapButton add { "+", 961 };
    String sig;
    /* where the dragged effect will land */
    struct Drop : Component
    {
        Drop() { setInterceptsMouseClicks (false, false); }
        void paint (Graphics& g) override
        {
            const auto r = getLocalBounds().toFloat();
            if (r.getWidth() > 30) { g.setColour (theme::GLOW.withAlpha (0.16f)); g.fillRoundedRectangle (r, 6); g.setColour (theme::GLOW); g.drawRoundedRectangle (r.reduced (1), 6, 2); return; }
            g.setColour (theme::GLOW.withAlpha (0.22f)); g.fillRoundedRectangle (r, 5);
            g.setColour (theme::GLOW); g.fillRoundedRectangle (r.withSizeKeepingCentre (3, r.getHeight()), 1.5f);
        }
    } drop;
    int dropGap = -1;
    te::AudioTrack* target() const { return track ? track() : s.selectedTrack(); }
    /* 0: before the first device ... cards.size(): at the end. Nothing goes in front of an instrument */
    int gapAt (Point<int> q) const
    {
        const int x = q.x - view.getX() + view.getViewPositionX();
        int to = cards.size();
        for (int i = cards.size(); --i >= 0;)
        {
            if (cards[i]->plugin() != nullptr && cards[i]->plugin()->isSynth()) break;
            if (x < cards[i]->getBounds().getCentreX()) to = i;
        }
        return to;
    }
    void placeDrop()
    {
        drop.setVisible (dropGap >= 0);
        if (dropGap < 0) return;
        if (dropGap < cards.size()) drop.setBounds (jmax (0, cards[dropGap]->getX() - 10), 0, 12, cards[dropGap]->getHeight());
        else drop.setBounds (add.getBounds());
        drop.toFront (false);
        drop.repaint();
    }

    static bool shown (te::Plugin& p)
    {
        if (dynamic_cast<PumpPlugin*> (&p) != nullptr) return true;
        if (Session::isHiddenPlugin (p)) return false;
        return dynamic_cast<te::VolumeAndPanPlugin*> (&p) == nullptr && dynamic_cast<te::LevelMeterPlugin*> (&p) == nullptr;
    }
    void timerCallback() override
    {
        auto* t = track ? track() : s.selectedTrack();
        String now = t != nullptr ? t->itemID.toString() : String();
        if (t != nullptr) for (auto* p : t->pluginList.getPlugins()) if (shown (*p)) now << "|" << p->itemID.toString();
        if (now != sig) { sig = now; rebuild(); }
        else if (isVisible()) for (auto* c : cards) c->repaint();   /* knobs follow the controller and automation */
    }
    void rebuild()
    {
        cards.clear();
        auto* t = track ? track() : s.selectedTrack();
        if (t != nullptr)
            for (auto* p : t->pluginList.getPlugins())
                if (shown (*p))
                {
                    auto* c = cards.add (new DeviceCard (s, *p, p->isSynth() ? t->getColour() : theme::GLOW));
                    c->onEditKit = [this] { if (onEditKit) onEditKit(); };
                    content.addAndMakeVisible (c);
                }
        layout();
        repaint();
    }
    void layout()
    {
        const int h = view.getHeight() - (view.getHorizontalScrollBar().isVisible() ? 8 : 0);
        int x = 0;
        for (auto* c : cards)
        {
            const int w = c->plugin() != nullptr && c->plugin()->isSynth() ? 300 : 230;
            c->setBounds (x, 0, w, h);
            x += w + 8;
        }
        add.setBounds (x, 0, 44, h);
        content.setSize (jmax (view.getWidth(), x + 52), h);
    }
};
