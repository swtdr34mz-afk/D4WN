/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* The frame around every view: on the left the INSPECTOR shows whatever was clicked last (a rack lane, a clip, a track),
 * the instrument and effects of its track (DeviceList.h), its sends and its channel, and a NEXT STEP when there is one.
 * It stays while the view in the middle changes. */
#pragma once
#include "ChannelButtons.h"
#include "LaneEdit.h"
#include "DeviceList.h"
#include "ExternalMenus.h"
#include "../Pump.h"
#include "Hologram.h"
#include "Light.h"
#include "AssistCard.h"
#include "TrigStrip.h"

void openPluginWindow (te::Plugin&);

/* ---------------------------------------------------------------------------------------- INSPECTOR --- */
class Inspector : public Component, public DragAndDropTarget, private Timer
{
public:
    /* an effect from the shelf: anywhere on this column, the list shows where it lands */
    bool isInterestedInDragSource (const SourceDetails& d) override { return listView.isVisible() && d.description.toString().startsWith ("fx:"); }
    void itemDragEnter (const SourceDetails& d) override { itemDragMove (d); }
    void itemDragMove (const SourceDetails& d) override
    {
        const auto q = listView.getLocalPoint (this, d.localPosition);
        if (listView.getLocalBounds().contains (q)) listView.autoScroll (q.x, q.y, 24, 8);
        devices.dragOver (devices.getLocalPoint (this, d.localPosition));
    }
    void itemDragExit (const SourceDetails&) override { devices.dragGone(); }
    void itemDropped (const SourceDetails& d) override { devices.dropped (d.description.toString(), devices.getLocalPoint (this, d.localPosition)); }
    DeviceList& deviceList() { return devices; }
    std::function<te::AudioTrack*()> deviceTrack;
    std::function<te::Plugin*()> openPlugin;   /* what is open in the lower zone */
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
        for (auto* b : { &inBtn, &outBtn, &portBtn, &chanBtn, &soundBtn }) { addChildComponent (*b); b->textHeight = 10.5f; }
        inBtn.onClick = [this] { inMenu(); };
        outBtn.onClick = [this] { outMenu(); };
        portBtn.onClick = [this] { extMenu (extmenu::ports, portBtn); };
        chanBtn.onClick = [this] { extMenu (extmenu::channels, chanBtn); };
        soundBtn.onClick = [this] { extMenu (extmenu::inputs, soundBtn); };
        portBtn.setTooltip ("The MIDI port this synth hangs on");
        chanBtn.setTooltip ("The MIDI channel it listens on");
        soundBtn.setTooltip ("The input its sound comes in on. NONE: it is heard outside of D4WN");
        addChildComponent (holo);
        addChildComponent (listView);
        listView.setViewedComponent (&devices, false);
        listView.setScrollBarsShown (true, false);
        listView.setScrollBarThickness (6);
        devices.track = [this] { return deviceTrack ? deviceTrack() : s.selectedTrack(); };
        devices.openNow = [this] { return openPlugin ? openPlugin() : nullptr; };
        devices.onAddEffect = [this] { if (onAddEffect) onAddEffect(); };
        devices.onEditKit = [this] { if (onEditKit) onEditKit(); };
        devices.onQuickFx = [this] (Component& near) { if (auto* t = devices.track()) quickFx (*t, near); };
        devices.onHeight = [this] { resized(); };
        for (auto& b : bars) addChildComponent (b);
        addChildComponent (assistBtn);
        addChildComponent (cutBtn); addChildComponent (printBtn);
        channelButtons::lowCut (cutBtn, s, [this] { return assistTrack(); });
        channelButtons::print (printBtn, s, [this] { return assistTrack(); });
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
        if (routing)
        {
            print (g, "SENDS", Rectangle<float> (r.getX(), (float) sendsY, 100, 14), Justification::centredLeft, 9.5f, DIM);
            print (g, "CHANNEL", Rectangle<float> (r.getX(), (float) channelY, 100, 14), Justification::centredLeft, 9.5f, DIM);
            if (duckText.isNotEmpty()) print (g, duckText, Rectangle<float> (r.getX() + 70, (float) channelY, r.getWidth() - 70, 14), Justification::centredRight, 9.5f, WARN);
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
        /* then what is on the track, its channel, ASSIST - and she stands in the space that is left */
        int used = facts.isEmpty() ? top : top + factRows() * 46 + (clipBtn[0].isVisible() ? 44 : 4);
        for (auto* kn : trackKnobs) if (kn->isVisible()) used = jmax (used, kn->getBottom() + 12);
        const bool list = devices.track() != nullptr && mode != Mode::none;
        const int nBars = routing ? 4 + (bars[4].get ? 1 : 0) : 0, channelH = routing ? 18 + 2 * 22 + 8 + 18 + (nBars - 2) * 22 + 6 + 26 + 12 + (external ? 32 : 0) : 0;
        listView.setVisible (list);
        if (list)
        {
            auto roomNow = [&] { return nextArea().getY() - 8 - used - channelH - 38; };
            if (mode == Mode::track && nextText.isNotEmpty() && ! offer && roomNow() < devices.wantedHeight())   /* a small screen: what is there goes before a tip */
            {
                nextText = {};
                for (auto& b : nextBtn) b.setVisible (false);
            }
            const int room = roomNow();
            devices.setSize (r.getWidth(), jmax (10, devices.wantedHeight()));
            const int h = jlimit (80, jmax (80, devices.wantedHeight()), room);
            const bool scrolls = h < devices.wantedHeight();
            listView.setBounds (r.getX(), used, r.getWidth() + (scrolls ? 9 : 0), h);
            used += h + 10;
        }
        inBtn.setVisible (routing); outBtn.setVisible (routing);
        for (auto* b : { &portBtn, &chanBtn, &soundBtn }) b->setVisible (routing && external);
        for (int i = 0; i < 5; ++i) bars[i].setVisible (routing && i < nBars);
        if (routing)
        {
            sendsY = used; used += 18;
            for (int i = 0; i < 2; ++i) { bars[i].setBounds (r.getX(), used, r.getWidth(), 22); used += 22; }
            used += 8; channelY = used; used += 18;
            for (int i = 2; i < nBars; ++i) { bars[i].setBounds (r.getX(), used, r.getWidth(), 22); used += 22; }
            used += 6;
            const int half = (r.getWidth() - 6) / 2;
            inBtn.setBounds (r.getX(), used, half, 26); outBtn.setBounds (r.getX() + half + 6, used, half, 26);
            used += 26;
            if (external)      /* an external synth: its port, its channel, where its sound comes in */
            {
                used += 6;
                const int side = (r.getWidth() - 12 - 54) / 2;
                portBtn.setBounds (r.getX(), used, side, 26); chanBtn.setBounds (r.getX() + side + 6, used, 54, 26); soundBtn.setBounds (r.getRight() - side, used, side, 26);
                used += 26;
            }
            used += 12;
        }
        /* ASSIST: one button; its card stands where she stands while it is open. On a small screen it takes the room
           of what is above it, and NEXT STEP's if that is not enough */
        auto* at = assistTrack();
        const bool cardOpen = at != nullptr && assistFor == at->itemID;
        assistBtn.setVisible (at != nullptr && ! cardOpen);
        card.setVisible (cardOpen);
        /* a track that records audio: LOW CUT beside ASSIST, and PRINT between where it comes from and where it goes */
        const bool rec = at != nullptr && mode != Mode::lane && s.canPrint (*at);
        cutBtn.setVisible (rec && ! cardOpen); printBtn.setVisible (rec && routing);
        if (rec && routing)
        {
            const int y = inBtn.getY(), w = (r.getWidth() - 12 - 54) / 2;
            inBtn.setBounds (r.getX(), y, w, 26); printBtn.setBounds (r.getX() + w + 6, y, 54, 26); outBtn.setBounds (r.getRight() - w, y, w, 26);
        }
        if (at != nullptr && ! cardOpen)
        {
            auto row = Rectangle<int> (r.getX(), used, r.getWidth(), 28);
            if (rec) { cutBtn.setBounds (row.removeFromLeft ((r.getWidth() - 6) / 2)); row.removeFromLeft (6); }
            assistBtn.setBounds (row);
            used += 28 + 10;
        }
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
    DeviceList devices { s };
    Viewport listView;
    SlimBar bars[5];                          /* REVERB, DELAY, VOLUME, PAN, PUMP */
    int sendsY = 0, channelY = 0;
    StringArray tipsDone; uint32 tipSince = 0;
    CapButton assistBtn { "ASSIST", 850 }, cutBtn { "LOW CUT", 851 }, printBtn { "PRINT", 852 };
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
    CapButton inBtn { "", 841 }, outBtn { "", 842 }, portBtn { "", 843 }, chanBtn { "", 844 }, soundBtn { "", 845 };
    bool external = false;                    /* the selected track is an external synth */
    String duckText;
    bool routing = false;
    void inMenu();
    void extMenu (void (*fill) (PopupMenu&, Session&, te::AudioTrack&, extmenu::After), Component& near)
    {
        auto* t = s.selectedTrack();
        if (t == nullptr) return;
        PopupMenu m;
        fill (m, s, *t, [this] { sig = {}; });
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (near));
    }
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
    int slow = 0;
    String title, sub, nextText, lastTip, sig;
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
        const int h = shown > 2 ? 134 : shown > 0 ? 102 : 62;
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
        now << "|" << (s.stepClip() != nullptr ? 1 : 0) << "|" << (heardSomething() ? 1 : 0);
        if (t != nullptr && Session::isHardware (*t)) if (auto* hw = s.hardwareOf (*t)) now << "|" << hw->outputDevice.get() << (s.externalIsThere (*t) ? 1 : 0) << hw->inputDevice.get() << (s.externalHears (*t) ? 1 : 0) << s.channelSetting (*t) << (hw->manualAdjustMs.get() == 0.0 ? 0 : 1);
        if (now != sig) { sig = now; rebuild(); }
        else if (++slow % (light::now() ? 4 : 2) == 0 || ModifierKeys::currentModifiers.isAnyMouseButtonDown())
            repaint (0, 0, getWidth(), holo.isVisible() ? holo.getY() : getHeight());   /* (she draws herself: eight times a second her whole picture came on top) */
        devices.update();
        /* a tip for a track stands for a while, then the space is hers again; it does not come back */
        if (mode == Mode::track && nextText.isNotEmpty() && ! offer && Time::getMillisecondCounter() - tipSince > 20000 && ! nextArea().contains (getMouseXYRelative()))
        {
            tipsDone.addIfNotAlreadyThere (nextText);
            sig = {};
        }
    }

    /* CAPTURE without its button: D4WN hears every note anyway (MidiCapture.h). Six or more, then a pause, and REC was off: she offers
       to keep it, for a minute. Two times NOT NOW in a row and she stops asking until the next start. The notes are only looked
       through once per pause, not on every tick */
    bool offer = false; int refused = 0; uint64_t heardCount = 0; double heardAt = 0, recUntil = -1, offerUntil = 0; bool heardNew = false;
    static String heardTip() { return "That was good. You were not recording. I was."; }
    bool heardSomething()
    {
        auto& cap = midicap::Shared::get();
        const double now = Time::getMillisecondCounterHiRes();
        const auto w = cap.written.load();
        if (w != heardCount) { heardCount = w; heardAt = now; heardNew = true; }
        if (s.edit->getTransport().isRecording() || s.countingIn()) { recUntil = now; heardNew = offer = false; }
        if (offer && (now > offerUntil || cap.usedUntil.load() >= offerNotes)) offer = false;
        if (heardNew && now - heardAt > 1500.0)
        {
            heardNew = false;
            const auto take = midicap::lastTake (cap.snapshot(), now, jmax (recUntil, cap.usedUntil.load()));
            offer = refused < 2 && take.notes.size() >= 6;
            if (offer) { offerUntil = now + 60000.0; offerNotes = take.notes.back().on; }
        }
        return offer;
    }
    double offerNotes = 0;
    friend struct TakesTest; friend struct CrackleTest;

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
        routing = external = false;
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
            colour = tr != nullptr ? theme::lamp (tr->getColour()) : GLOW;
            const double len = clip->getLengthInBeats().inBeats();
            auto& seq = clip->getSequence();
            int off = 0, n = seq.getNumNotes();
            for (auto* nt : seq.getNotes()) { const double b = nt->getStartBeat().inBeats() * 4.0; if (std::abs (b - std::round (b)) > 0.04) ++off; }
            const double from = clip->getStartBeat().inBeats(), inBars = bars::count (*s.edit, from, from + len), whole = std::round (inBars);
            facts.add ({ "LENGTH", String (inBars, std::abs (inBars - whole) < 0.001 ? 0 : 2) + (std::abs (inBars - 1.0) < 0.001 ? " bar" : " bars") });
            facts.add ({ "NOTES", String (n) });
            facts.add ({ "START", "bar " + String (bars::at (*s.edit, from).index + 1) });
            facts.add ({ "LOOP", clip->isLooping() ? "on" : "off" });
            clipBtn[0].text = "QUANTIZE"; clipBtn[1].text = "HUMANIZE"; clipBtn[2].text = "DUPLICATE";
            for (int i = 0; i < 3; ++i) clipBtn[i].setVisible (true);
            clipBtn[0].onClick = [this] { s.quantizeClips (s.autoQuantizeGrid()); sig = {}; };
            clipBtn[1].onClick = [this] { humanize (s.selectedClip()); sig = {}; };
            clipBtn[2].onClick = [this] { s.duplicateClips (1); sig = {}; };
            if (off > 0) next (String (off) + (off == 1 ? " note sits" : " notes sit") + " off the 16th grid. QUANTIZE puts them on it.", {});
            else if (n >= 4) next ("Every note sits exactly on the grid. HUMANIZE gives them a little life.", {});      /* (the button is right above) */
            else if (n == 0) next ("The clip is empty: play it in with R, or draw notes below.", {});
        }
        else if (mode == Mode::notes)
        {
            auto* tr = dynamic_cast<te::AudioTrack*> (clip->getTrack());
            title = "NOTES";
            sub = String (notes.size()) + " selected in " + clip->getName();
            colour = tr != nullptr ? theme::lamp (tr->getColour()) : GLOW;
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
                next ("They all sit exactly on the grid. HUMANIZE gives them a little life.", {});
            else if (off > 0)
                next (String (off) + " of them sit off the 16th grid.", { { "SNAP TO 16THS", [this] {
                    auto* c = s.selectedClip(); if (c == nullptr) return;
                    for (auto* n : selectedNotes()) n->setStartAndLength (te::BeatPosition::fromBeats (std::round (n->getStartBeat().inBeats() * 4.0) / 4.0), n->getLengthBeats(), &c->edit.getUndoManager());
                    sig = {}; } } });
        }
        else if (mode == Mode::track)
        {
            title = t->getName().toUpperCase();
            colour = theme::lamp (t->getColour());
            te::Plugin* inst = nullptr;
            for (auto* p : t->pluginList.getPlugins())
            {
                if (inst == nullptr && p->isSynth()) inst = p;
            }
            external = Session::isHardware (*t);
            sub = external ? String ("external synth") : inst != nullptr ? String ("instrument track") : String ("audio track");
            auto* vp = t->getVolumePlugin();
            auto* pump = s.pumpOf (t);
            const bool ducked = pump != nullptr && pump->isEnabled();
            const te::EditItemID id = t->itemID;
            for (int b = 0; b < 2; ++b)
            {
                auto live = [this, id] { return dynamic_cast<te::AudioTrack*> (te::findTrackForID (*s.edit, id)); };
                auto& k = bars[b];
                k.label = b == 0 ? "REVERB" : "DELAY";
                k.get = [this, live, b] { auto* a = live(); return a != nullptr ? s.sendLevel (*a, b) : 0.0f; };
                k.set = [this, live, b] (float v) { if (auto* a = live()) s.setSendLevel (*a, b, v); };
                k.text = [this, live, b] { auto* a = live(); return String (a != nullptr ? roundToInt (s.sendLevel (*a, b) * 100.0f) : 0) + " %"; };
                k.resetTo = 0; k.bipolar = false;
                k.setTooltip (b == 0 ? "How much of this track goes to the REVERB track" : "How much of this track goes to the DELAY track");
            }
            auto bar = [this] (SlimBar& k, const String& label, te::AutomatableParameter* ap, const String& tip) {
                k.label = label;
                if (ap == nullptr) { k.get = nullptr; k.set = nullptr; k.text = nullptr; return; }
                te::AutomatableParameter::Ptr p (ap);
                k.get = [p] { return p->getCurrentNormalisedValue(); };
                k.set = [p] (float x) { p->setNormalisedParameter (x, sendNotification); };
                k.text = [p] { return p->getCurrentValueAsString(); };
                k.resetTo = ap->valueRange.convertTo0to1 (ap->getDefaultValue().value_or (ap->getCurrentValue()));
                k.bipolar = ap->valueRange.start < 0 && std::abs (ap->valueRange.end + ap->valueRange.start) < 1.0e-4f;
                k.setTooltip (tip);
            };
            bar (bars[2], "VOLUME", vp != nullptr ? vp->volParam.get() : nullptr, "Drag left / right, shift: finer, double-click: back to 0 dB");
            bar (bars[3], "PAN", vp != nullptr ? vp->panParam.get() : nullptr, "Drag left / right, double-click: centre");
            bar (bars[4], pump != nullptr && pump->getSource() != PumpPlugin::tempo ? "DUCK" : "PUMP", ducked ? pump->depth.get() : nullptr, "How deep it dips");
            /* where it comes from, where it goes */
            routing = true;
            const auto keys = s.keysOf (*t);
            inBtn.setTooltip (! Session::isInstrumentTrack (*t) ? String ("The input this track records") : keys.isEmpty() ? String ("Which keyboard plays this track. ALL KEYS: every one, while the track is selected") : "Only " + keys + " plays this track, selected or not");
            inBtn.text = "IN: " + (Session::isInstrumentTrack (*t) ? (keys.isEmpty() ? String ("ALL KEYS") : Session::shortPort (keys)) : (s.inputOf (*t).isNotEmpty() ? s.inputOf (*t).toUpperCase() : String ("NONE")));
            if (auto* giver = s.notesFrom (*t)) inBtn.text = "IN: LAYER WITH " + giver->getName().toUpperCase();
            auto* grp = s.groupOf (*t);
            outBtn.text = "OUT: " + (grp != nullptr ? grp->getName().toUpperCase() : String ("MASTER"));
            outBtn.light = grp != nullptr ? s.groupColour (*grp) : GLOW;
            auto* sc = s.sidechainOf (*t);
            duckText = sc != nullptr ? "DUCKS UNDER " + sc->getName().toUpperCase() : ! ducked ? String() : pump->getSource() == PumpPlugin::tempo ? String ("PUMPS IN TEMPO") : "DUCKS TO THE " + String (PumpPlugin::sourceName (pump->getSource()));
            if (external)
            {
                auto* hw = s.hardwareOf (*t);
                const auto port = hw->outputDevice.get(), in = hw->inputDevice.get();
                portBtn.text = port.isEmpty() ? String ("MIDI: NONE") : Session::shortPort (port) + (s.externalIsThere (*t) ? "" : " (GONE)");
                chanBtn.text = s.channelSetting (*t) > 0 ? "CH " + String (s.channelSetting (*t)) : String ("MPE");
                soundBtn.text = in.isEmpty() ? String ("SOUND: NONE") : in.toUpperCase() + (s.externalHears (*t) ? "" : " (GONE)");
                const String soundTip = "Bring its sound in here: which input of your interface is its audio cable in?", timeTip = "Is it in time? D4WN sends six notes and listens how late they come back.";
                if (port.isEmpty()) next ("Which MIDI port does it hang on?", { { "MIDI PORT", [this] { extMenu (extmenu::ports, portBtn); } } });
                else if (in.isEmpty() && ! tipsDone.contains (soundTip)) next (soundTip, { { "SOUND IN", [this] { extMenu (extmenu::inputs, soundBtn); } }, { "NOT NOW", [this, soundTip] { tipsDone.addIfNotAlreadyThere (soundTip); sig = {}; } } });
                else if (s.externalHears (*t) && s.externalMs (*t) == 0.0 && ! tipsDone.contains (timeTip)) next (timeTip, { { "MEASURE", [this, id] { if (auto* x = extmenu::find (s, id)) s.measureExternal (*x); } }, { "NOT NOW", [this, timeTip] { tipsDone.addIfNotAlreadyThere (timeTip); sig = {}; } } });
            }
            const String kickTip = "Make room for the kick: this track dips on every kick.";
            if (nextText.isEmpty() && ! external && ! ducked && t != s.beatTrack() && s.beatTrack() != nullptr && inst != nullptr && ! tipsDone.contains (kickTip))
                next (kickTip, { { "DUCK TO KICK", [this, id] { if (auto* x = extmenu::find (s, id)) s.duckTo (*x, PumpPlugin::kick); sig = {}; } }      /* (by its number: the track may be gone by the time you click) */,
                                 { "NOT NOW", [this, kickTip] { tipsDone.addIfNotAlreadyThere (kickTip); sig = {}; } } });
        }
        else { title = "NOTHING SELECTED"; sub = "click a track, a clip or a rack lane"; colour = DIM; }
        /* played, but REC was off: the best tip there is */
        if (offer)
        {
            for (auto& b : nextBtn) { b.setVisible (false); b.onClick = nullptr; }
            next (heardTip(), { { "KEEP IT", [this] { offer = false; refused = 0; s.say (s.captureMidi()); sig = {}; } }, { "NOT NOW", [this] { offer = false; ++refused; sig = {}; } } });
        }
        if (nextText.isNotEmpty() && nextText != lastTip) tipSince = Time::getMillisecondCounter();
        lastTip = nextText;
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
    String externalWords() const { return external && portBtn.isVisible() ? portBtn.text + " | " + chanBtn.text + " | " + soundBtn.text : String(); }   /* tests */
    AssistCard& assistCard() { return card; }
    int routingSelfTest()   /* tests: the OUT menu's actions, without the menu */
    {
        auto* t = s.selectedTrack();
        if (t == nullptr) return 1;
        auto* g = s.makeGroup ({ t }, "DRUMS");
        sig = {}; rebuild();
        const bool inGroup = outBtn.text == "OUT: DRUMS" && routing;
        s.leaveGroup (*t); s.dropEmptyGroups();
        sig = {}; rebuild();
        return (g != nullptr && inGroup && outBtn.text == "OUT: MASTER") ? 0 : 1;
    }
    /* the song is about to be replaced: drop every pointer into it */
    void forget()
    {
        assistFor = {}; card.setTrack (nullptr); card.setVisible (false); assistBtn.setVisible (false); cutBtn.setVisible (false); printBtn.setVisible (false);
        routing = external = false; for (auto* b : { &inBtn, &outBtn, &portBtn, &chanBtn, &soundBtn }) b->setVisible (false);
        for (auto* k : trackKnobs) { k->setVisible (false); k->get = [] { return 0.0f; }; k->set = [] (float) {}; k->text = [] { return String(); }; }
        for (auto& b : nextBtn) { b.setVisible (false); b.onClick = nullptr; }
        for (auto& b : clipBtn) { b.setVisible (false); b.onClick = nullptr; }
        for (auto& b : bars) { b.setVisible (false); b.get = nullptr; b.set = nullptr; b.text = nullptr; }
        devices.forget(); listView.setVisible (false);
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
    if (s.eqOf (&t) != nullptr)
        m.addItem ("LOW CUT  - clears the mud below 150 Hz", [this, &t] { s.setLowCut (t, 150.0f); sig = {}; });
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (near));
}

/* layers: this track plays along with another one, live from its keyboard as well as from its clips */
inline void layerMenu (PopupMenu& m, Session& s, te::AudioTrack& t, std::function<void()> after)
{
    auto* giver = s.notesFrom (t);
    auto from = [&s, id = t.itemID, after] (te::EditItemID g) { return [&s, id, after, g] {
        te::AudioTrack *me = nullptr, *it = nullptr;
        for (auto* x : s.tracks()) { if (x->itemID == id) me = x; if (g.isValid() && x->itemID == g) it = x; }
        if (me != nullptr) s.setNotesFrom (*me, it);
        if (after) after(); }; };
    m.addItem ("None", true, giver == nullptr, from ({}));
    for (auto* x : s.tracks())
        if (x != &t && (s.isRack (*x) || Session::isInstrumentTrack (*x))) m.addItem (x->getName(), true, x == giver, from (x->itemID));
}

/* which keyboard plays an instrument track */
inline void keysMenu (PopupMenu& m, Session& s, te::AudioTrack& t, std::function<void()> after)
{
    const auto now = s.keysOf (t);
    auto pick = [&s, id = t.itemID, after] (const String& k) { return [&s, id, after, k] {
        for (auto* x : s.tracks()) if (x->itemID == id) { s.setKeys (*x, k); break; }
        if (after) after(); }; };
    m.addItem ("ALL KEYS  - every keyboard, while this track is selected", true, now.isEmpty(), pick ({}));
    m.addSectionHeader ("ONLY THIS ONE  - always, selected or not");
    bool there = now.isEmpty(), any = false;
    for (auto& p : s.midiPorts())
    {
        if (! p.keyboard) continue;
        there = there || p.name == now; any = true;
        m.addItem (p.name + (! p.on ? "   (off in SETUP)" : p.plays != nullptr && p.plays != &t ? "   (plays " + p.plays->getName() + " now)" : String()), p.on, p.name == now, pick (p.name));
    }
    if (! there) m.addItem (now + "   (not plugged in)", false, true, [] {});
    if (! any) m.addItem ("No keyboard found - SETUP > CONTROLLERS > LOOK AGAIN", false, false, [] {});
}

/* the inputs of the interface: pairs, and every one on its own */
inline void inputsMenu (PopupMenu& m, Session& s, te::AudioTrack& t, std::function<void()> after)
{
    const auto now = s.inputOf (t);
    const auto all = s.audioInputs();
    for (bool mono : { true, false })
    {
        bool head = false;
        for (auto& in : all)
        {
            if (s.isMonoInput (in) != mono) continue;
            if (! head) { m.addSectionHeader (mono ? "MONO  -  a microphone, a guitar" : "STEREO  -  a synth, a mixer"); head = true; }
            m.addItem (in, true, in == now, [&s, id = t.itemID, in, after] { for (auto* x : s.tracks()) if (x->itemID == id) { s.setInput (*x, in); break; } if (after) after(); });
        }
    }
    if (all.isEmpty()) m.addItem ("No interface inputs - SETUP > AUDIO", false, false, [] {});
}

/* the speaker: hear what comes in */
inline void monitorMenu (PopupMenu& m, Session& s, te::AudioTrack& t)
{
    const int now = s.monitorOf (t);
    auto to = [&s, id = t.itemID] (int k) { return [&s, id, k] { for (auto* x : s.tracks()) if (x->itemID == id) { s.setMonitor (*x, k); break; } }; };
    m.addItem ("On  -  always hear the input", true, now == Session::monitorOn, to (Session::monitorOn));
    m.addItem ("While R is on", true, now == Session::monitorArmed, to (Session::monitorArmed));
    m.addItem ("Never  -  I hear myself through the interface", true, now == Session::monitorNever, to (Session::monitorNever));
}

inline void Inspector::inMenu()
{
    auto* t = s.selectedTrack();
    if (t == nullptr) return;
    PopupMenu m;
    if (Session::isInstrumentTrack (*t))
    {
        keysMenu (m, s, *t, [this] { sig = {}; });
        if (! s.isRack (*t)) { m.addSectionHeader ("LAYER WITH  - one keyboard, both sound"); layerMenu (m, s, *t, [this] { sig = {}; }); }
    }
    else
    {
        inputsMenu (m, s, *t, [this] { sig = {}; });
        m.addSectionHeader ("MONITOR");
        monitorMenu (m, s, *t);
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
