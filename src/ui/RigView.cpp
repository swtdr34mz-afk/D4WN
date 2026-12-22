/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* RIG: the DAWless view. The library holds W1R3D's devices; each one added becomes a hardware track (notes out
 * on its MIDI port and channel, sound back in on an interface input, latency compensated). Clock goes out to the
 * ports that should follow D4WN. A setup planned in W1R3D comes in with one click. */
#include "Views.h"
#include "BinaryData.h"

using namespace theme;

static Array<var> loadLibrary()
{
    auto v = JSON::parse (String::createStringFromData (BinaryData::devices_json, BinaryData::devices_jsonSize));
    Array<var> out;
    if (auto* a = v.getArray()) out = *a;
    return out;
}

RigView::RigView (Session& se) : s (se), library (loadLibrary())
{
    addAndMakeVisible (search);
    search.setFont (font (14.0f, false));
    search.setTextToShowWhenEmpty ("Search devices ...", DIM);
    search.setColour (TextEditor::backgroundColourId, WELL);
    search.setColour (TextEditor::outlineColourId, LINE_HI);
    search.setColour (TextEditor::focusedOutlineColourId, GLOW);
    search.setIndents (8, 5);
    search.onTextChange = [this] { listScroll = 0; filter(); repaint(); };
    for (auto* b : { &importBtn, &plannerBtn }) { addAndMakeVisible (b); b->textHeight = 12.0f; }
    importBtn.onClick = [this] {
        chooser = std::make_unique<FileChooser> ("Import a W1R3D setup", File(), "*.json");
        chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [this] (const FileChooser& f) {
            if (f.getResult().existsAsFile()) { s.importW1r3d (f.getResult(), library); repaint(); }
        });
    };
    importBtn.setTooltip ("Bring in a setup saved in W1R3D (.w1r3d.json): every device becomes a hardware track");
    plannerBtn.onClick = [] { URL ("https://swtdr34mz-afk.github.io/W1R3D/").launchInDefaultBrowser(); };
    plannerBtn.setTooltip ("Plan cables, clock and channels in W1R3D, then import the setup here");
    s.addChangeListener (this);
    filter();
}

RigView::~RigView() { s.removeChangeListener (this); }

void RigView::filter()
{
    shownLib.clear();
    const String q = search.getText().trim();
    for (int i = 0; i < library.size(); ++i)
    {
        const String txt = library[i]["maker"].toString() + " " + library[i]["name"].toString();
        if (q.isEmpty() || txt.containsIgnoreCase (q)) shownLib.add (i);
    }
}

void RigView::resized()
{
    auto r = getLocalBounds();
    auto left = r.removeFromLeft (libW).reduced (12, 12);
    left.removeFromTop (28);
    search.setBounds (left.removeFromTop (32));
    auto head = r.reduced (16, 12).removeFromTop (34);
    plannerBtn.setBounds (head.removeFromRight (190));
    head.removeFromRight (8);
    importBtn.setBounds (head.removeFromRight (210));
}

Rectangle<float> RigView::libRow (int i) const
{
    return { 12.0f, (float) (12 + 28 + 32 + 8 + i * rowH - listScroll), (float) libW - 24.0f, (float) rowH - 2.0f };
}

Rectangle<float> RigView::card (int i) const
{
    auto area = getLocalBounds().withTrimmedLeft (libW).reduced (16, 12).withTrimmedTop (44 + 34 + 12).toFloat();
    const int cols = jmax (1, (int) (area.getWidth() / 320.0f));
    const float w = area.getWidth() / (float) cols;
    return { area.getX() + (float) (i % cols) * w, area.getY() + (float) (i / cols) * 170.0f, w - 12.0f, 158.0f };
}

Rectangle<float> RigView::field (int i, int which) const
{
    auto c = card (i).reduced (14, 0);
    const float y = card (i).getY() + 62.0f;
    switch (which)
    {
        case 0:  return { c.getX(), y, c.getWidth() * 0.62f, 26 };                          /* MIDI out */
        case 1:  return { c.getX() + c.getWidth() * 0.65f, y, c.getWidth() * 0.35f, 26 };   /* channel */
        case 2:  return { c.getX(), y + 34, c.getWidth() * 0.62f, 26 };                     /* audio in */
        case 3:  return { c.getX() + c.getWidth() * 0.65f, y + 34, c.getWidth() * 0.35f, 26 }; /* latency */
        case 4:  return { c.getRight() - 64, card (i).getY() + 14, 30, 26 };                /* test note */
        default: return { c.getRight() - 30, card (i).getY() + 14, 30, 26 };                /* remove */
    }
}

Rectangle<float> RigView::clockChip (int i) const
{
    auto head = getLocalBounds().withTrimmedLeft (libW).reduced (16, 12).withTrimmedTop (44).removeFromTop (34).toFloat();
    return { head.getX() + 96.0f + (float) i * 150.0f, head.getY() + 4, 142.0f, 26.0f };
}

void RigView::paint (Graphics& g)
{
    auto window = getTopLevelComponent()->getLocalBounds();
    g.fillAll (BG);

    /* the library */
    auto left = getLocalBounds().removeFromLeft (libW);
    coat (g, left, window, 91);
    g.setColour (theme::dark (0xff000000));
    g.drawVerticalLine (libW - 1, 0, (float) getHeight());
    print (g, "LIBRARY  " + String (shownLib.size()), left.reduced (14, 12).removeFromTop (24).toFloat(), Justification::centredLeft, 13.0f, DIM);
    {
        Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (left.withTrimmedTop (12 + 28 + 32 + 6));
        for (int k = 0; k < shownLib.size(); ++k)
        {
            auto r = libRow (k);
            if (r.getBottom() < 0 || r.getY() > (float) getHeight()) continue;
            auto& d = library.getReference (shownLib[k]);
            if (k == hoverLib) { g.setColour (Colour (0x10ffffff)); g.fillRect (r); }
            g.setColour (Colour::fromString ("ff" + d["colour"].toString().substring (1)).brighter (0.3f));
            g.fillRect (r.withWidth (3.0f));
            print (g, d["name"].toString(), r.withTrimmedLeft (12).withTrimmedRight (30), Justification::centredLeft, 13.0f);
            print (g, d["maker"].toString(), r.withTrimmedLeft (12).withTrimmedRight (30), Justification::centredRight, 10.5f, DIM);
            if (k == hoverLib) print (g, "+", r.withTrimmedLeft (r.getWidth() - 24), Justification::centred, 16.0f, GLOW);
        }
    }

    /* header: what the rig is, clock out per port */
    auto head = getLocalBounds().withTrimmedLeft (libW).reduced (16, 12);
    auto title = head.removeFromTop (44).toFloat();
    g.setColour (TEXT);
    auto f = mono (24.0f); f.setExtraKerningFactor (0.08f);
    g.setFont (f);
    g.drawText ("RIG", title.removeFromLeft (80), Justification::centredLeft);
    print (g, "your hardware as tracks: notes out, sound back in, one clock", title.withTrimmedRight (420), Justification::centredLeft, 12.5f, DIM);
    auto outs = s.midiOutputs();
    print (g, "CLOCK OUT", Rectangle<float> ((float) head.getX(), clockChip (0).getY(), 90, 26), Justification::centredLeft, 11.0f, DIM);
    if (outs.isEmpty()) print (g, "no MIDI outputs found - connect an interface, then AUDIO > MIDI", clockChip (0).withWidth (480), Justification::centredLeft, 12.0f, DIM);
    for (int i = 0; i < jmin (6, outs.size()); ++i)
    {
        auto c = clockChip (i);
        const bool on = s.isClockOut (outs[i]);
        cap (g, c, on ? 0.85f : 0.0f, (uint32) (700 + i));
        print (g, outs[i], c.reduced (8, 0), Justification::centred, 11.0f, on ? theme::dark (0xff050607) : TEXT);
    }

    /* the devices */
    auto hw = s.hardwareTracks();
    if (hw.isEmpty())
    {
        auto empty = getLocalBounds().withTrimmedLeft (libW).withTrimmedTop (130).toFloat();
        print (g, "Add your synths and drum machines from the library", empty.removeFromTop (40), Justification::centred, 18.0f, TEXT);
        print (g, "or import the setup you planned in W1R3D. Each device becomes a track you can sequence, record and mix.",
               empty.removeFromTop (30), Justification::centred, 13.0f, DIM);
    }
    for (int i = 0; i < hw.size(); ++i)
    {
        auto* t = hw[i];
        auto c = card (i);
        const Colour col = s.colourOf (*t);
        {
            Graphics::ScopedSaveState ss (g);
            g.reduceClipRegion (chamfer (c, 10));
            coat (g, c.toNearestInt(), window, (uint32) (800 + i), COAT_HI);
            g.setColour (col);
            g.fillRect (c.withHeight (3.0f));
        }
        g.setColour (LINE_HI);
        g.strokePath (chamfer (c, 10), PathStrokeType (1.0f));
        print (g, t->getName(), c.reduced (14, 0).withTop (c.getY() + 12).withHeight (24), Justification::centredLeft, 17.0f);
        auto* ins = s.hardwareOf (*t);
        const bool armed = s.isArmed (*t);
        print (g, armed ? "ARMED" : "", c.reduced (14, 0).withTop (c.getY() + 36).withHeight (16), Justification::centredLeft, 10.0f, REC);

        const String vals[4] = { ins != nullptr && ins->outputDevice.get().isNotEmpty() ? ins->outputDevice.get() : String ("- no MIDI out -"),
                                 "CH " + String (s.channelOf (*t)),
                                 ins != nullptr && ins->inputDevice.get().isNotEmpty() ? ins->inputDevice.get() : String ("- no audio in -"),
                                 ins != nullptr ? String (ins->manualAdjustMs.get(), 1) + " ms" : String() };
        const char* labels[4] = { "MIDI OUT", "", "AUDIO IN", "LATENCY" };
        for (int k = 0; k < 4; ++k)
        {
            auto r = field (i, k);
            g.setColour (theme::dark (0xff06070a));
            g.fillRect (r);
            g.setColour (LINE);
            g.drawRect (r, 1.0f);
            if (labels[k][0] != 0) print (g, labels[k], r.withTrimmedLeft (6).withWidth (64), Justification::centredLeft, 9.5f, DIM);
            print (g, vals[k], r.withTrimmedLeft (labels[k][0] != 0 ? 70.0f : 0.0f).reduced (4, 0), labels[k][0] != 0 ? Justification::centredLeft : Justification::centred, 12.0f, k == 1 ? col : TEXT);
        }
        cap (g, field (i, 4), 0.0f, (uint32) (900 + i));
        g.setColour (TEXT);
        Path p; auto tr = field (i, 4).reduced (10, 7);
        p.addTriangle (tr.getX(), tr.getY(), tr.getX(), tr.getBottom(), tr.getRight(), tr.getCentreY());
        g.fillPath (p);
        cap (g, field (i, 5), 0.0f, (uint32) (950 + i));
        print (g, "X", field (i, 5), Justification::centred, 12.0f, DIM);
    }
}

void RigView::mouseMove (const MouseEvent& e)
{
    int h = -1;
    if (e.x < libW)
        for (int k = 0; k < shownLib.size(); ++k) if (libRow (k).contains (e.position)) { h = k; break; }
    if (h != hoverLib) { hoverLib = h; repaint (0, 0, libW, getHeight()); }
}

void RigView::mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w)
{
    if (e.x < libW)
    {
        listScroll = jlimit (0, jmax (0, shownLib.size() * rowH - (getHeight() - 90)), listScroll - (int) (w.deltaY * 240));
        repaint (0, 0, libW, getHeight());
    }
}

void RigView::mouseDown (const MouseEvent& e)
{
    if (e.x < libW)
    {
        for (int k = 0; k < shownLib.size(); ++k)
            if (libRow (k).contains (e.position) && e.y > 12 + 28 + 32 + 6) { s.addHardware (library[shownLib[k]]); repaint(); return; }
        return;
    }
    auto outs = s.midiOutputs();
    for (int i = 0; i < jmin (6, outs.size()); ++i)
        if (clockChip (i).contains (e.position)) { s.setClockOut (outs[i], ! s.isClockOut (outs[i])); repaint(); return; }

    auto hw = s.hardwareTracks();
    for (int i = 0; i < hw.size(); ++i)
    {
        auto* t = hw[i];
        if (! card (i).contains (e.position)) continue;
        s.selectTrack (t);
        if (field (i, 0).contains (e.position))
        {
            PopupMenu m;
            for (auto& o : outs) m.addItem (o, [this, t, o] { s.setHardwareOut (*t, o); repaint(); });
            if (outs.isEmpty()) m.addItem ("No MIDI outputs found", false, false, [] {});
            m.showMenuAsync ({});
        }
        else if (field (i, 1).contains (e.position))
        {
            PopupMenu m;
            for (int ch = 1; ch <= 16; ++ch) m.addItem ("Channel " + String (ch), true, s.channelOf (*t) == ch, [this, t, ch] { s.setChannel (*t, ch); repaint(); });
            m.showMenuAsync ({});
        }
        else if (field (i, 2).contains (e.position))
        {
            PopupMenu m;
            for (auto& in : s.audioInputs()) m.addItem (in, [this, t, in] { s.setHardwareIn (*t, in); repaint(); });
            if (s.audioInputs().isEmpty()) m.addItem ("No audio inputs found", false, false, [] {});
            m.showMenuAsync ({});
        }
        else if (field (i, 3).contains (e.position))
        {
            dragTrack = t;
            if (auto* ins = s.hardwareOf (*t)) dragStart = ins->manualAdjustMs.get();
        }
        else if (field (i, 4).contains (e.position))
        {
            static const te::MPESourceID src = te::createUniqueMPESourceID();
            const int ch = s.channelOf (*t);
            t->injectLiveMidiMessage (MidiMessage::noteOn (ch, 60, (uint8) 100), src);
            Timer::callAfterDelay (400, [t, ch, keep = te::Track::Ptr (t), ed = s.edit.get()] { if (focusedEdit() == ed) t->injectLiveMidiMessage (MidiMessage::noteOff (ch, 60), src); });
        }
        else if (field (i, 5).contains (e.position)) s.deleteTrack (t);
        repaint();
        return;
    }
}

void RigView::mouseDrag (const MouseEvent& e)
{
    if (dragTrack == nullptr) return;
    if (auto* ins = s.hardwareOf (*dragTrack))
        ins->manualAdjustMs = jlimit (-50.0, 200.0, std::round ((dragStart - e.getDistanceFromDragStartY() * 0.25) * 10) / 10);
    repaint();
}
