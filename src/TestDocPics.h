/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* `docpics`: every picture of the manual and the README that shows the rooms and the bars, in one go and always of the same
   song. After a change to the look:  D4WN --shot x.png 1 1600 960 x docpics   (they land in docpics/ beside it) */
#pragma once
#include "Session.h"
#include "ui/Views.h"

struct DocPics
{
    MainView& v; Session& se = v.session;
    const File dir = File::getCurrentWorkingDirectory().getChildFile ("docpics");
    static void wait (int ms) { MessageManager::getInstance()->runDispatchLoopUntil (ms); }
    void save (const Image& img, const String& name) { FileOutputStream os (dir.getChildFile (name + ".png")); os.setPosition (0); os.truncate(); PNGImageFormat().writeImageToStream (img, os); std::printf ("docpics: %s\n", name.toRawUTF8()); std::fflush (stdout); }
    void window (const String& name, int w = 1600, int h = 960)
    {
        v.setSize (w, h); wait (700); Image img (Image::RGB, w, h, true); { Graphics g (img); v.paintEntireComponent (g, true); } wait (500);      /* (the first look starts reading waves and panels) */
        { Graphics g (img); v.paintEntireComponent (g, true); } save (img, name);
    }

    int run()
    {
        dir.createDirectory(); auto& tv = v.track; v.setSize (1600, 960);
        se.newSong(); wait (400); se.setupSong (Session::beats | Session::synths, Session::Mode::pro); v.applyMode(); v.setView (1); wait (400);
        for (auto* w : { "house drums", "house bass", "house chords", "house melody" }) { se.makeIdea (w, 1); wait (250); }
        auto& tr = se.edit->getTransport(); tr.setPosition (se.edit->tempoSequence.toTime (te::BeatPosition::fromBeats (5.5)));
        if (tv.deskShown() || tv.crateShown() || ! tv.zoneOpen) tv.showSide (0);

        tv.setLower (TrackView::mixT); window ("d4wn");
        if (! tv.deskShown()) tv.showSide (1); window ("control-room");
        tv.showSide (2); window ("crate-room"); tv.showSide (0);
        for (auto* t : se.tracks()) if (t->pluginList.findFirstPluginOfType<FourAmPlugin>() != nullptr) { se.selectTrack (t); break; }
        tv.openSound(); window ("track", 1500, 900);
        for (auto* t : se.tracks()) for (auto* c : t->getClips()) if (auto* m = dynamic_cast<te::MidiClip*> (c); m != nullptr && m->getSequence().getNumNotes() > 6) { se.selectTrack (t); se.setClipSelection ({ c }); }
        tv.setLower (TrackView::drumsT); window ("notes", 1600, 960);

        for (auto* n : { "AUTO Q", "KEYS", "AUTO" }) v.top.press (n); se.setSnap (true); wait (200); tv.setLower (TrackView::mixT); v.setSize (1536, 864); wait (400);
        save (v.createComponentSnapshot (v.top.getBounds(), true, 2.0f), "bar-top"); save (v.createComponentSnapshot (v.getLocalArea (&v.top.dock, v.top.dock.getLocalBounds()), true, 2.0f), "bar-transport"); for (auto* n : { "AUTO Q", "KEYS", "AUTO" }) v.top.press (n);

        v.setView (0); window ("beat", 1600, 900);
        { Array<te::Clip*> all; for (auto* t : se.tracks()) for (auto* c : t->getClips()) all.add (c); se.setClipSelection (all); se.clipsToSlots(); se.clipsToSlots(); } v.setView (4); wait (200); v.live.phoneScene (0); window ("live"); se.stopPlay();
        v.setView (2); window ("mix"); v.setView (3); window ("rig");
        v.setView (1); se.setMode (Session::Mode::beginner); v.applyMode(); window ("beginner", 1536, 864); se.setMode (Session::Mode::pro); v.applyMode();
        v.setView (2); v.demoDuel(); wait (600); window ("mastering");      /* (last: its page stays open) */
        return 0;
    }
};
