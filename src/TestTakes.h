/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* Self-test `hands`: what a user of other DAWs does without thinking. Takes put together with the mouse, deleted without anything left
 * behind, a track deleted with Del, a clip dropped under the last track, the panel below with a double-click - and the notes of one
 * track played by another, heard in the finished file. With `handpics`: pictures in the working folder. */
#pragma once
#include "MasterPlugin.h"
#include "TestCard.h"
#include "ui/Views.h"
#include "ui/FloatPanel.h"
#include "PhotoJudge.h"
#include <atomic>
#include <thread>
bool voiceClick (juce::Component&, const juce::String&);   /* BeatView.cpp: presses a button of STIMMBRUCH by its name */

struct TakesTest
{
    MainView& v; const StringArray& args; int fails = 0;
    Session& se = v.session;
    static void wait (int ms) { MessageManager::getInstance()->runDispatchLoopUntil (ms); }
    bool ok (bool good, const String& what) { std::printf ("hands: %s %s\n", good ? "ok  " : "FAIL", what.toRawUTF8()); std::fflush (stdout); if (! good) ++fails; return good; }

    /* `panelswap plugins=/folder` (two or more): the screen is filmed while one clicks from track to track. One picture goes, the next comes, nothing between them;
       a second click on the same track changes nothing; and the keyboard stays with D4WN: Space plays */
    struct Film
    {
        static constexpr int W = 48, H = 30;
        struct Frame { double ms; std::vector<uint32_t> px; photo::Shot full; };
        std::vector<Frame> frames; std::atomic<bool> stop { false }; std::thread t; double t0;
        explicit Film (juce::Rectangle<int> r) : t0 (Time::getMillisecondCounterHiRes())
        {
            t = std::thread ([this, r] {
                while (! stop)
                {
                    photo::Shot s; const double at = Time::getMillisecondCounterHiRes() - t0;
                    if (! grabScreen (r.getX(), r.getY(), r.getWidth(), r.getHeight(), s)) { std::this_thread::sleep_for (std::chrono::milliseconds (20)); continue; }
                    Frame f; f.ms = at; f.px.reserve (W * H);
                    for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) f.px.push_back (s.px[(size_t) ((y * 2 + 1) * s.h / (2 * H)) * (size_t) s.w + (size_t) ((x * 2 + 1) * s.w / (2 * W))]);
                    if (frames.empty() || apart (frames.back().px, f.px) > 0.06) { if (frames.size() < 60) f.full = std::move (s); frames.push_back (std::move (f)); }
                    std::this_thread::sleep_for (std::chrono::milliseconds (4));
                } });
        }
        ~Film() { end(); }
        void end() { stop = true; if (t.joinable()) t.join(); }
        /* the share of points that are different */
        static double apart (const std::vector<uint32_t>& a, const std::vector<uint32_t>& b)
        {
            size_t n = 0; for (size_t i = 0; i < a.size(); ++i) for (int k : { 0, 8, 16 }) if (std::abs ((int) (a[i] >> k & 255) - (int) (b[i] >> k & 255)) > 40) { ++n; break; }
            return (double) n / (double) jmax ((size_t) 1, a.size());
        }
        void save (const String& name) const
        {
            int n = 0; for (auto& f : frames) { if (! f.full.ok()) continue; Image im (Image::RGB, f.full.w / 2, f.full.h / 2, false); for (int y = 0; y < im.getHeight(); ++y) for (int x = 0; x < im.getWidth(); ++x) im.setPixelAt (x, y, Colour (f.full.px[(size_t) (y * 2) * (size_t) f.full.w + (size_t) (x * 2)]));
                auto file = File::getCurrentWorkingDirectory().getChildFile (name + "-" + String (n++).paddedLeft ('0', 2) + "-" + String ((int) f.ms) + "ms.png"); file.deleteFile(); FileOutputStream o (file); PNGImageFormat().writeImageToStream (im, o); }
        }
    };
    int panelSwap (const Array<PluginDescription>& all)
    {
        if (const auto* d = Desktop::getInstance().getDisplays().getPrimaryDisplay()) v.setBounds (v.getLocalBounds().getIntersection (d->userBounds.toNearestIntEdges().withPosition (0, 0)));
        v.setOpaque (true); v.addToDesktop (0); v.setVisible (true); v.toFront (true); wait (500);      /* a real window */
        auto& tv = v.track; auto& arr = tv.arrange; se.newSong(); wait (300); v.setView (1); for (auto* t : se.tracks()) se.edit->deleteTrack (t); wait (100);
        Array<te::AudioTrack*> ts; for (auto& d : all) { ts.add (se.addTrack (&d)); wait (1500); }
        auto click = [&] (te::AudioTrack& t) { const int row = se.tracks().indexOf (&t); const auto r = arr.rowOf (row); const Point<float> p (70.0f, (float) r.getY() + 12.0f); arr.mouseDown (ev (arr, p, p)); arr.mouseUp (ev (arr, p, p)); };
        auto editorNow = [&]() -> AudioProcessorEditor* { AudioProcessorEditor* e = nullptr; for (auto* c : tv.docked.getChildren()) if (auto* x = dynamic_cast<AudioProcessorEditor*> (c); x != nullptr && x->isVisible()) e = x; return e; };
        auto who = [] { auto* f = Component::getCurrentlyFocusedComponent(); return f == nullptr ? String ("nobody") : String (typeid (*f).name()); };
        se.selectTrack (ts[0]); if (auto* p = instrumentOf (*ts[0])) tv.showPlugin (*p); wait (1500);
        tv.layout.setItemPosition (1, 130); tv.resized(); tv.bar.onMoved(); wait (1500);
        const auto& ds = Desktop::getInstance().getDisplays(); const auto area = ds.logicalToPhysical (tv.docked.getScreenBounds());
        photo::Shot test; const bool sees = grabScreen (area.getX(), area.getY(), area.getWidth(), area.getHeight(), test); if (! sees) std::printf ("panelswap: the screen cannot be filmed here\n");
        for (int i = 1; i <= 7; ++i)
        {
            auto* t = ts[i % ts.size()]; const bool again = i == 7; if (again) t = ts[6 % ts.size()];
            String s; int worst = 0; Rectangle<int> before = editorNow() != nullptr ? editorNow()->getBounds() : Rectangle<int>();
            {
                std::vector<uint32_t> old, now; int looks = 0; double broken = 0; Film f (area); wait (120); const double at = Time::getMillisecondCounterHiRes() - f.t0; click (*t); const double took = Time::getMillisecondCounterHiRes() - f.t0 - at; wait (1500); f.end();
                if (f.frames.size() > 1)
                {
                    for (auto& x : f.frames) if (x.ms <= at) old = x.px;
                    now = f.frames.back().px; double lastOld = at, firstNew = f.frames.back().ms;
                    for (auto& x : f.frames) if (x.ms > at) { const bool o = Film::apart (x.px, old) < 0.12, n = Film::apart (x.px, now) < 0.12; s << (n ? "N" : o ? "o" : "?") << "@" << String ((int) (x.ms - at)) << " "; if (n) firstNew = jmin (firstNew, x.ms); if (! n && ! o) { ++looks; const auto* next = &x + 1; broken += (next <= &f.frames.back() ? next->ms : x.ms) - x.ms; } if (o && ! n) lastOld = x.ms; }
                    ignoreUnused (lastOld, firstNew);
                }
                if (looks > 0) s << "- broken for " << String (broken, 1) << " ms";
               #if JUCE_LINUX
                if (broken < 45.0) looks = 0;      /* X11 shows a window for a moment before it is drawn; nobody can wait for that */
               #endif
                if (i == 1 && broken < 250.0) looks = 0;      /* the first one is made in this click: the plugin draws itself once in its own size before it takes D4WN's (one picture, caught or not by chance). The swaps after it have to be clean */
                worst = looks; if (looks > 0 || i < 3) f.save ("swap" + String (i));
                s << " (click took " << String ((int) took) << " ms)";
            }
            auto* e = editorNow(); const auto b = e != nullptr ? e->getBounds() : Rectangle<int>(); wait (300); const auto later = editorNow() != nullptr ? editorNow()->getBounds() : Rectangle<int>();
            ok (e != nullptr && b == later, "swap " + String (i) + " to " + t->getName() + ": " + b.toString() + ", stays " + later.toString());
            if (sees) ok (worst == 0, "swap " + String (i) + ": nothing between the two pictures: " + s);
            if (again) ok (b == before, "a click on the same track leaves the panel as it is: " + before.toString() + " -> " + b.toString());
            const bool ours = arr.hasKeyboardFocus (true); ok (ours, "swap " + String (i) + ": the keyboard is with the arrangement (" + who() + ")");
            if (Process::isForegroundProcess())
            {
                const bool was = se.edit->getTransport().isPlaying();
                if (pressRealSpace()) { wait (400); ok (se.edit->getTransport().isPlaying() != was, "swap " + String (i) + ": a real Space plays and stops"); if (se.edit->getTransport().isPlaying()) { se.stopPlay(); wait (100); } }
            }
            else std::printf ("panelswap: D4WN is not in front, no key was pressed\n");
        }
        /* and round and round: the panels never drift */
        Array<String> sizes; for (int round = 0; round < 4; ++round) for (auto* t : ts) { click (*t); wait (350); sizes.add (t->getName() + " " + (editorNow() != nullptr ? editorNow()->getBounds().toString() : String ("-"))); }
        bool same = true; for (int i = ts.size(); i < sizes.size(); ++i) same = same && sizes[i] == sizes[i - ts.size()];
        ok (same, "round and round, always the same place: " + sizes[0] + ", " + sizes[sizes.size() - ts.size()]); if (! same) for (auto& x : sizes) std::printf ("   %s\n", x.toRawUTF8());
        {   /* LEFT, RIGHT: the song goes on beside the panel, and is worked in there */
            const auto pic = [&] (const char* name) { auto a = ds.logicalToPhysical (v.getScreenBounds()); photo::Shot s; if (! grabScreen (a.getX(), a.getY(), a.getWidth(), a.getHeight(), s)) return; Image im (Image::RGB, s.w, s.h, false); for (int y = 0; y < s.h; ++y) for (int x = 0; x < s.w; ++x) im.setPixelAt (x, y, Colour (s.px[(size_t) y * (size_t) s.w + (size_t) x]));
                auto file = File::getCurrentWorkingDirectory().getChildFile (name); file.deleteFile(); FileOutputStream o (file); PNGImageFormat().writeImageToStream (im, o); };
            for (int i = 0; i < 6; ++i) se.addTrack (nullptr);
            tv.showZone (false); click (*ts[0]); wait (300); tv.layout.setItemPosition (1, 215); tv.resized(); tv.bar.onMoved(); wait (500);
            const int full = tv.docked.getWidth(), tall = tv.docked.getHeight(); const auto was = editorNow() != nullptr ? Point<int> (editorNow()->getWidth(), editorNow()->getHeight()) : Point<int>();
            auto look = [&] { std::vector<uint32_t> px; auto* e = editorNow(); if (e == nullptr) return px; const auto r = ds.logicalToPhysical (e->getScreenBounds()); photo::Shot s; if (! grabScreen (r.getX(), r.getY(), r.getWidth(), r.getHeight(), s)) return px;
                for (int y = 0; y < Film::H; ++y) for (int x = 0; x < Film::W; ++x) px.push_back (s.px[(size_t) ((y * 2 + 1) * s.h / (2 * Film::H)) * (size_t) s.w + (size_t) ((x * 2 + 1) * s.w / (2 * Film::W))]); return px; };
            /* what is on the screen under the panel's area is what D4WN draws there: nothing of a panel has stayed behind (the bar at the bottom had a strip of one) */
            const auto clean = [&] (const String& n) { auto r = v.getScreenBounds(); r.setTop (tv.getScreenBounds().getBottom()); r.setLeft (tv.getScreenX() + arr.headerW); if (! sees || r.getHeight() < 6) return; const auto a = ds.logicalToPhysical (r); photo::Shot one, two; wait (200);
                if (! grabScreen (a.getX(), a.getY(), a.getWidth(), a.getHeight(), one)) return; v.repaint(); wait (250); if (! grabScreen (a.getX(), a.getY(), a.getWidth(), a.getHeight(), two)) return;
                int off = 0; for (size_t i = 0; i < one.px.size() && i < two.px.size(); ++i) { const Colour p (one.px[i]), q (two.px[i]); if (std::abs (p.getRed() - q.getRed()) + std::abs (p.getGreen() - q.getGreen()) + std::abs (p.getBlue() - q.getBlue()) > 40) ++off; }
                ok (off * 50 < (int) one.px.size(), n + ": nothing of a panel left in the bar at the bottom (" + String (off) + " of " + String ((int) one.px.size()) + ")"); };
            clean ("pulled down");
            const auto middle = look();
            for (int side : { 1, 2 })
            {
                tv.setPanelSide (side); wait (400); const auto d = tv.docked.getBounds(), a = arr.getBounds(); const String n = side == 1 ? "LEFT" : "RIGHT"; auto* e = editorNow();
                ok (d.getHeight() == tall && d.getWidth() < full - 180 && a.getBottom() == d.getBottom() && (side == 1 ? d.getX() == a.getX() + arr.headerW : d.getRight() == a.getRight() - SongBar::thick), n + ": as wide as the panel, the song beside it: " + d.toString() + " on " + a.toString());
                ok (e != nullptr && std::abs (e->getWidth() - was.x) <= 2 && std::abs (e->getHeight() - was.y) <= 2 && tv.docked.getLocalBounds().contains (e->getBounds()), n + ": the panel is as big as in the middle");
                if (const auto now = look(); ! middle.empty() && now.size() == middle.size()) ok (Film::apart (now, middle) < 0.25, n + ": its window has gone there too, the same picture (" + String (Film::apart (now, middle), 2) + ")");
                const Point<int> beside (side == 1 ? d.getRight() + 60 : d.getX() - 60, d.getCentreY()); ok (tv.getComponentAt (beside) == &arr && tv.getComponentAt (d.getCentre()) != &arr, n + ": beside it is the song");
                arr.scrollY = 100000; arr.clampScroll(); const auto last = arr.rowOf (se.tracks().size() - 1); ok (last.getBottom() <= tv.bar.getY() - a.getY() + 4, n + ": the last track can be pulled out from behind it (" + String (last.getBottom()) + ", " + String (tv.bar.getY() - a.getY()) + ")"); arr.scrollY = 0; arr.clampScroll(); arr.repaint(); wait (300);
                pic (side == 1 ? "side-left.png" : "side-right.png");
                clean (n);
            }
            click (*ts[1]); wait (500); { auto* e = editorNow(); ok (e != nullptr && tv.docked.getLocalBounds().contains (e->getBounds()) && tv.docked.getRight() == arr.getRight() - SongBar::thick, "RIGHT: the next track's panel stands there too, " + tv.docked.getBounds().toString()); }
            tv.layout.setItemPosition (1, 104); tv.resized(); tv.bar.onMoved(); wait (300); const bool wide = tv.docked.getWidth() == tv.getWidth(); ok (wide || arr.getWidth() - arr.headerW - tv.docked.getWidth() >= 180, "pulled up high: the whole width, or room enough beside it (" + String (tv.docked.getWidth()) + ")");
            tv.setPanelSide (0); wait (300); ok (tv.docked.getWidth() == full && arr.getBottom() <= tv.bar.getY() && arr.coveredBelow == 0, "MIDDLE: as before");
            clean ("MIDDLE");
            tv.showZone (true); click (*ts[0]); wait (400);
        }
        ok (tv.docked.keptPanels() == ts.size() - 1, "the other panels are kept (" + String (tv.docked.keptPanels()) + ")");
        {   /* FLOAT: out of D4WN's window, smaller, closed and opened again */
            auto* t = ts[1]; auto* p = instrumentOf (*t); FloatPanel::places().removeValue (FloatPanel (se, *p).placeKey()); click (*t); wait (400);
            auto sound = [&] (te::AudioTrack& x) { if (tv.lowerTab() != TrackView::pluginT) { se.selectTrack (&x); tv.openSound(); } else click (x); wait (500); };
            auto panelIn = [&] (FloatPanel& f) { AudioProcessorEditor* ed = nullptr; std::function<void (Component&)> look = [&] (Component& c) { for (auto* k : c.getChildren()) { if (auto* x = dynamic_cast<AudioProcessorEditor*> (k)) ed = x; else look (*k); } }; look (f); return ed; };
            tv.popOut.onClick(); wait (900);
            auto* f = v.floats.getLast(); ok (f != nullptr && f->isOnDesktop() && f->isShowing() && v.floats.size() == 1, "FLOAT is a window of its own");
            ok (tv.lowerTab() == TrackView::pluginT && tv.docked.shown() == nullptr && tv.docked.away.isNotEmpty(), "SOUND stays open, with a card for it (" + tv.docked.away + ")");
            click (*ts[0]); wait (400); ok (tv.docked.shown() == instrumentOf (*ts[0]), "a click on the next track shows its sound"); click (*t); wait (400); ok (tv.docked.shown() == nullptr && tv.docked.away.isNotEmpty(), "and on its own track the card again");
            if (f != nullptr && f->isOnDesktop())
            {
                const auto main = v.getScreenBounds(); const Rectangle<int> there (main.getRight() - 300, 200, 640, 520);
                auto whole = [&] { auto* ed = panelIn (*f); return ed != nullptr && ed->isVisible() && f->getLocalBounds().contains (f->getLocalArea (ed, ed->getLocalBounds())); };
                f->setBounds (there); wait (500);
                ok (f->getScreenBounds() == there && ! main.contains (there) && whole(), "it stands beyond D4WN's edge, its panel smaller with it: " + f->getScreenBounds().toString() + (panelIn (*f) != nullptr ? ", " + panelIn (*f)->getBounds().toString() : String()));
                f->setSize (330, 210); wait (500); ok (whole(), "as small as the plugin gets, never cut off: " + f->getScreenBounds().toString()); f->setBounds (there); f->keepPlace(); wait (300);
                sound (*ts[0]); ok (tv.docked.shown() == instrumentOf (*ts[0]) && editorNow() != nullptr, "another track shows its own below");
                sound (*t); ok (v.floats.size() == 1 && tv.docked.shown() == nullptr && tv.docked.away.isNotEmpty() && whole(), "its own track: it stays where it is, the zone says so (" + tv.docked.away + ")");
                f->onClose(); wait (500); ok (v.floats.isEmpty() && tv.docked.shown() == p && editorNow() != nullptr, "closed: it is in D4WN again at once"); sound (*ts[0]); sound (*t); ok (tv.docked.shown() == p && editorNow() != nullptr, "then its track shows it below again");
                tv.popOut.onClick(); wait (700); f = v.floats.getLast(); ok (f != nullptr && f->getScreenBounds() == there, "FLOAT opens it where it was" + (f != nullptr ? " (" + f->getScreenBounds().toString() + ")" : String()));
                if (f != nullptr) { f->onDock (p); wait (600); ok (v.floats.isEmpty() && tv.docked.shown() == p && editorNow() != nullptr, "DOCK BACK"); }
                /* OWN WINDOW (where a panel has no room): the same window as FLOAT. And a plain one of the system stays as well, whatever is clicked (#562) */
                sound (*t); tv.docked.popBtn.onClick(); wait (700); ok (v.floats.size() == 1 && ! p->windowState->isWindowShowing(), "OWN WINDOW is FLOAT's");
                if (! v.floats.isEmpty()) { v.floats.getLast()->onClose(); wait (300); }
                sound (*t); ok (tv.docked.shown() == p, "it is below, to be taken out"); tv.docked.clear(); p->showWindowExplicitly(); tv.isElsewhere (*p); wait (700);
                auto stays = [&] (const String& what) { ok (p->windowState->isWindowShowing() && tv.docked.shown() != p, "a plain window stays open: " + what); };
                stays ("just opened");
                click (*t); wait (400); stays ("its track clicked");
                se.selectTrack (t); tv.openSound(); wait (400); stays ("SOUND (" + tv.docked.away + ")");
                sound (*ts[0]); ok (tv.docked.shown() == instrumentOf (*ts[0]), "another track shows its own below"); stays ("another track"); click (*t); wait (400); stays ("its track, with SOUND open (" + tv.docked.away + ")");
               #if JUCE_WINDOWS
                ok (nativeOwnerOf (p->windowState->pluginWindow->getWindowHandle()) == v.getPeer()->getNativeHandle(), "a plain window belongs to D4WN's: it never goes behind it");
               #endif
                static_cast<DocumentWindow*> (p->windowState->pluginWindow.get())->closeButtonPressed(); wait (500); ok (tv.docked.shown() == p && editorNow() != nullptr, "closed: its track shows it in D4WN again");
                FloatPanel::places().removeValue (FloatPanel (se, *p).placeKey());
            }
            /* the same on a drum track (#562): a machine plays the pattern, its window is open, and every row of the track is clicked, in TRACK and in BEAT */
            for (const bool plain : { false, true })
            {
                auto* d = se.addBeatTrack(); wait (300); se.setInstrument (*d, &all.getReference (all.size() - 1)); wait (1500);
                auto* p = instrumentOf (*d); if (! ok (p != nullptr && se.isRack (*d), "a machine on a drum track")) break;
                se.selectTrack (d); tv.showPlugin (*p); wait (700);
                if (plain) { tv.docked.clear(); p->showWindowExplicitly(); tv.isElsewhere (*p); } else tv.popOut.onClick();
                wait (700); int hits = 0; String gone;
                auto there = [&] { return plain ? p->windowState->isWindowShowing() : v.floats.size() == 1 && v.floats.getLast()->shown() == p && v.floats.getLast()->isShowing(); };
                auto hit = [&] (Component& c, Point<float> at, const String& what) { dynamic_cast<MouseListener&> (c).mouseDown (ev (c, at, at)); dynamic_cast<MouseListener&> (c).mouseUp (ev (c, at, at)); ++hits; wait (60); if (! there() && gone.isEmpty()) gone = what; };
                for (int k = 0; k < 2; ++k)
                {
                    click (*ts[0]); wait (200); const auto r = arr.rowOf (se.tracks().indexOf (d));
                    for (float x : { 40.0f, 70.0f, 260.0f, 420.0f, 700.0f }) hit (arr, { x, (float) r.getY() + 12.0f }, "TRACK at " + String (x));
                }
                v.setView (0); wait (400); auto& g = tv.beatGrid(); tv.setLower (TrackView::pluginT); g.ensure();
                for (size_t i = 0; i < g.rows.size(); ++i) if (i < g.rows.size() && g.rows[i].t == d) for (float x : { 60.0f, (float) g.headW + 20.0f, (float) g.headW + 90.0f }) { g.scrollY = jmax (0, g.rows[i].y - 20); const auto y = (float) g.yOf (g.rows[i]) + 8.0f; hit (g, { x, y }, "BEAT, row " + String ((int) i) + " at " + String (x)); }
                ok (gone.isEmpty() && hits > 15, String (plain ? "a plain window" : "FLOAT") + " of a drum track stays open, " + String (hits) + " clicks on the track, BEAT " + String (g.getWidth()) + " x " + String (g.getHeight()) + ", " + String ((int) g.rows.size()) + " rows" + (gone.isNotEmpty() ? ": gone after " + gone : String()));
                v.setView (1); wait (300); v.floats.clear(); if (p->windowState->isWindowShowing()) p->windowState->closeWindowExplicitly(); se.deleteTrack (d); wait (300);
            }
            /* a plugin goes while its panel is kept */
            click (*ts[0]); wait (300); se.deleteTrack (ts[1]); wait (500); ok (tv.docked.keptPanels() == ts.size() - 2, "its track is deleted: its panel too"); se.edit->undo(); wait (500);
        }
        se.newSong(); wait (300); ok (tv.docked.keptPanels() == 0, "a new song keeps none"); v.removeFromDesktop();
        return fails;
    }

    /* `ideareal plugins=/folder`: the area at the bottom with real panels, each opened in turn after it was pulled up high */
    int panelsStay (const Array<PluginDescription>& all)
    {
        auto& tv = v.track; se.newSong(); wait (300); Array<te::AudioTrack*> ts;
        for (auto& d : all) { ts.add (se.addTrack (&d)); wait (1200); }
        auto open = [&] (te::AudioTrack& t) { se.selectTrack (&t); if (auto* p = instrumentOf (t)) tv.showPlugin (*p); wait (700); return tv.lowerComp (TrackView::pluginT)->getHeight(); };
        for (int up : { 110, 300 })
        {
            open (*ts[0]); tv.layout.setItemPosition (1, up); tv.resized(); tv.bar.onMoved(); const int tall = tv.lowerComp (TrackView::pluginT)->getHeight(); String s; bool same = true;
            for (int round = 0; round < 2; ++round) for (auto* t : ts) { const int h = open (*t); s << h << " "; same = same && h == tall; }
            ok (same, "bottom, real panels: pulled to " + String (tall) + ", then " + s);
        }
        return fails;
    }

    static MouseEvent ev (Component& c, Point<float> at, Point<float> down, int mods = ModifierKeys::leftButtonModifier, int clicks = 1)
    {
        return MouseEvent (Desktop::getInstance().getMainMouseSource(), at, ModifierKeys (mods), 0, 0, 0, 0, 0, &c, &c, Time::getCurrentTime(), down, Time::getCurrentTime(), clicks, at != down);
    }
    void click (Arrange& a, Point<float> p) { a.mouseDown (ev (a, p, p)); a.mouseUp (ev (a, p, p)); }
    void drag (Arrange& a, Point<float> from, Point<float> to, bool letGo = true)
    {
        a.mouseDown (ev (a, from, from));
        for (float k : { 0.3f, 0.7f, 1.0f }) a.mouseDrag (ev (a, from + (to - from) * k, from));
        if (letGo) a.mouseUp (ev (a, to, from));
    }
    static File tone (const String& name, double hz, double secs)
    {
        auto f = File::getCurrentWorkingDirectory().getChildFile (name); f.deleteFile();
        const int n = (int) (secs * 48000);
        AudioBuffer<float> b (1, n);
        for (int i = 0; i < n; ++i) b.setSample (0, i, 0.4f * (float) std::sin (i * MathConstants<double>::twoPi * hz / 48000.0));
        auto os = f.createOutputStream();
        if (std::unique_ptr<AudioFormatWriter> w (WavAudioFormat().createWriterFor (os.release(), 48000, 1, 24, {}, 0)); w != nullptr) w->writeFromAudioSampleBuffer (b, 0, n);
        return f;
    }
    /* how loud a frequency is between two times of a file (hz 0: the loudest sample) */
    static double loud (const File& f, double from, double to, double hz)
    {
        AudioFormatManager fm; fm.registerBasicFormats();
        std::unique_ptr<AudioFormatReader> r (fm.createReaderFor (f));
        if (r == nullptr) return -1.0;
        const int n = (int) ((to - from) * r->sampleRate);
        AudioBuffer<float> x (2, n); x.clear(); r->read (&x, 0, n, (int64) (from * r->sampleRate), true, true);
        if (hz <= 0) return x.getMagnitude (0, n);
        double re = 0, im = 0;
        for (int i = 0; i < n; ++i) { const double w = i * MathConstants<double>::twoPi * hz / r->sampleRate; re += x.getSample (0, i) * std::cos (w); im += x.getSample (0, i) * std::sin (w); }
        return 2.0 * std::sqrt (re * re + im * im) / n;
    }
    File render (const String& name, te::AudioTrack* only)
    {
        auto f = File::getCurrentWorkingDirectory().getChildFile (name); f.deleteFile();
        auto p = se.renderParamsFor (f, only == nullptr, only);
        std::atomic<bool> done { false };
        te::Edit::ScopedRenderStatus rs (*se.edit, true);
        auto h = te::EditRenderer::render (p, [&done] (tl::expected<File, std::string> r) { if (! r.has_value()) std::printf ("hands: %s\n", r.error().c_str()); done = true; });
        for (int i = 0; i < 400 && ! done; ++i) wait (25);
        return f;
    }
    void picture (Component& c, const String& name)
    {
        if (! args.contains ("handpics")) return;
        FileOutputStream os (File::getCurrentWorkingDirectory().getChildFile (name)); os.setPosition (0); os.truncate();
        PNGImageFormat().writeImageToStream (c.createComponentSnapshot (c.getLocalBounds(), true, 1.0f), os);
    }

    /* what plays at a beat: the names of the clips, sorted */
    String at (te::AudioTrack& t, double beat)
    {
        StringArray n; const auto time = se.edit->tempoSequence.toTime (te::BeatPosition::fromBeats (beat));
        for (auto* c : t.getClips()) if (! c->isMuted() && c->getPosition().time.contains (time)) n.add (c->getName());
        n.sort (false); return n.joinIntoString ("+");
    }

    int run()
    {
        v.setView (1); wait (200);
        auto& arr = v.track.arrangement();
        auto& ts = se.edit->tempoSequence;
        const double beat = ts.toTime (te::BeatPosition::fromBeats (1)).inSeconds();
        if (! se.snapOn()) se.setSnap (true);

        /* ---- three rounds of a loop, never exactly as long as each other */
        auto* t = se.addAudioTrack(); t->setName ("VOICE");
        const char* names[] = { "one", "two", "three" }; const double hz[] = { 300, 700, 1900 }, more[] = { 0.0, 0.008, -0.006 };
        for (int i = 0; i < 3; ++i)
            t->insertWaveClip (names[i], tone (String ("hand-") + names[i] + ".wav", hz[i], 16 * beat + 0.1), { { te::TimePosition(), te::TimeDuration::fromSeconds (16 * beat + more[i]) }, {} }, false);
        se.showTakes (*t, true);
        ok (at (*t, 2) == "three" && at (*t, 14) == "three", "takes: the newest one plays (" + at (*t, 2) + ")");
        arr.pxPerBeat = 30.0f; arr.scrollBeats = 0;
        wait (150);
        const int row = se.tracks().indexOf (t);
        auto lanePt = [&] (int l, double b) { auto a = arr.takeArea (row); return Point<float> (arr.beatToX (b), (float) a.getY() + 2.0f + ((float) l + 0.5f) * (float) Arrange::takeRowH); };
        ok (arr.takeLanes (row).size() == 3, "takes: three lanes");

        drag (arr, lanePt (0, 4), lanePt (0, 8), false);
        picture (v, "hands-drag.png");
        arr.mouseUp (ev (arr, lanePt (0, 8), lanePt (0, 4)));
        drag (arr, lanePt (1, 11), lanePt (1, 8));         /* from right to left as well */
        ok (at (*t, 2) == "three" && at (*t, 6) == "one" && at (*t, 9) == "two" && at (*t, 14) == "three",
            "takes: dragged over, the parts play: " + at (*t, 2) + ", " + at (*t, 6) + ", " + at (*t, 9) + ", " + at (*t, 14));
        ok (at (*t, 7.9) == "one" && at (*t, 8.1) == "two", "takes: they hand over on the grid");
        picture (v, "hands-comp.png");
        auto song = render ("hands-takes.wav", t);
        auto lvl = [&] (double b, int which) { return loud (song, b * beat, (b + 1) * beat, hz[which]); };
        const double here = lvl (5, 0), wrong = lvl (5, 2) + lvl (5, 1);
        ok (here > 0.05 && wrong < here * 0.03 && lvl (9, 1) > 0.05 && lvl (13, 2) > 0.05, "takes: and that is what you hear (" + String (here, 3) + " against " + String (wrong, 4) + ")");
        double jump = 0;
        {
            AudioFormatManager fm; fm.registerBasicFormats(); std::unique_ptr<AudioFormatReader> r (fm.createReaderFor (song));
            if (r != nullptr) { const int n = 4800; AudioBuffer<float> x (2, n); r->read (&x, 0, n, (int64) (8 * beat * r->sampleRate) - n / 2, true, true);
                for (int i = 2; i < n; ++i) jump = jmax (jump, (double) std::abs (x.getSample (0, i) - 2 * x.getSample (0, i - 1) + x.getSample (0, i - 2))); }
        }
        ok (jump < 0.4 * std::pow (MathConstants<double>::twoPi * 1900 / 44100.0, 2) * 2.0, "takes: no click where one hands over to the next (" + String (jump, 4) + ")");
        int pieces = t->getClips().size();
        drag (arr, lanePt (2, 0), lanePt (2, 16));
        ok (at (*t, 6) == "three" && t->getClips().size() == 3, "takes: the whole of one again, and every take is in one piece (" + String (pieces) + " -> " + String (t->getClips().size()) + ")");
        se.edit->getUndoManager().undo();
        ok (at (*t, 6) == "one" && at (*t, 9) == "two", "takes: UNDO brings the parts back");
        double shortest = 1000; for (auto* c : t->getClips()) shortest = jmin (shortest, c->getPosition().getLength().inSeconds());
        ok (shortest > beat * 0.9, "takes: no crumbs (shortest piece " + String (shortest, 3) + " s)");

        /* delete the take that plays in the middle: its lane goes, no hole */
        click (arr, lanePt (0, 6));
        arr.keyPressed (KeyPress (KeyPress::deleteKey));
        ok (arr.takeLanes (row).size() == 2 && at (*t, 6) == "three", "takes: Del deletes the take with every piece, another one plays there (" + at (*t, 6) + ", " + String ((int) arr.takeLanes (row).size()) + " lanes)");
        ok (se.deleteSilentTakes (*t) > 0 && at (*t, 9) == "two" && at (*t, 2) == "three", "takes: tidied up, what plays stays");
        for (auto* c : t->getClips()) if (c->isMuted()) ok (false, "takes: nothing silent is left");
        {   /* the x beside its name */
            const auto lanes = arr.takeLanes (row); const auto x = arr.takeX (row, 0).getCentre();
            click (arr, x);
            ok (arr.takeLanes (row).size() == lanes.size() - 1, "takes: the x deletes one too");
        }
        /* scissors still cut a take, and those cuts stay */
        if (! t->getClips().isEmpty())
        {
            auto* c = t->getClips()[0]; const int n = t->getClips().size(); const double b0 = ts.toBeats (c->getPosition().getStart()).inBeats();
            arr.setTool (Arrange::split); click (arr, lanePt (0, b0 + 1)); arr.setTool (Arrange::select);
            ok (t->getClips().size() == n + 1, "takes: the scissors cut in the lane");
            click (arr, lanePt (0, b0 + 0.5));
            ok (t->getClips().size() == n + 1, "takes: and the cut is still there after a click");
        }

        /* ---- the notes of another track */
        se.edit->getUndoManager().clearUndoHistory();
        auto* giver = se.addTrack (nullptr); giver->setName ("GIVER");
        auto* taker = se.addTrack (nullptr); taker->setName ("TAKER");
        if (auto* mc = se.addClip (*giver, te::BeatPosition::fromBeats (0), te::BeatDuration::fromBeats (8)))
            for (int i = 0; i < 8; ++i) mc->getSequence().addNote (60, te::BeatPosition::fromBeats (i), te::BeatDuration::fromBeats (0.7), 110, 0, nullptr);
        giver->setMute (true);
        for (auto* o : se.tracks()) if (o != taker) o->setMute (true);
        ok (loud (render ("hands-n0.wav", nullptr), 0, 3, 0) < 1.0e-4, "notes: without it the song is silent");
        ok (se.setNotesFrom (*taker, giver) && se.notesFrom (*taker) == giver, "notes: TAKER plays the notes of GIVER");
        const double whole = loud (render ("hands-n1.wav", nullptr), 0, 3, 0), alone = loud (render ("hands-n2.wav", taker), 0, 3, 0);
        ok (whole > 0.01, "notes: heard in the export, though GIVER is muted (" + String (whole, 3) + ")");
        ok (alone > 0.01, "notes: and in its own stem (" + String (alone, 3) + ")");
        ok (! se.setNotesFrom (*giver, taker), "notes: never round in a circle");
        if (auto* rack = se.beatTrack())
        {
            se.setNotesFrom (*taker, rack);
            const double r = loud (render ("hands-n3.wav", nullptr), 0, 3, 0);
            ok (r > 0.01, "notes: from the drum rack too, muted (" + String (r, 3) + ")");
        }
        /* live: the graph runs with it, start and stop, and the giver may go */
        se.togglePlay(); wait (400); se.togglePlay(); wait (150);
        se.setNotesFrom (*taker, giver);
        se.deleteTrack (giver);
        ok (se.notesFrom (*taker) == nullptr, "notes: the giver is deleted, nothing breaks");
        se.togglePlay(); wait (300); se.togglePlay(); wait (150);
        se.setNotesFrom (*taker, nullptr);
        for (auto* o : se.tracks()) o->setMute (false);

        /* ---- the note of a drum lane */
        if (se.beatTrack() != nullptr && se.stepClip() != nullptr)
        {
            const int was = se.laneNote (1);
            se.setLaneNote (1, 61); ok (se.laneNote (1) == 61, "drums: a lane plays another note");
            se.setLaneMuted (1, true); se.setLaneNote (1, 62); se.setLaneMuted (1, false);
            ok (se.laneNote (1) == 62, "drums: also while it is muted"); se.setLaneNote (1, was);
        }
        /* ---- where a plugin's panel stands: in the middle until you choose, then that place for every plugin, kept */
        {
            auto& tv = v.track; const auto keep = se.selectedTrack() != nullptr ? se.selectedTrack()->itemID : te::EditItemID(); const int was = se.uiSetting ("panelSide", 0);
            te::Plugin *one = nullptr, *two = nullptr;
            for (auto* t : se.tracks()) for (auto* p : t->pluginList) if (dynamic_cast<FourAmPlugin*> (p) != nullptr && one == nullptr) one = p; else if (dynamic_cast<KitPlugin*> (p) != nullptr && two == nullptr) two = p;
            if (one == nullptr || two == nullptr) ok (false, "panel place: a 4AM and a K1T in the song");
            else
            {
                auto show = [&] (te::Plugin& p) { const bool there = tv.showPlugin (p); wait (80); return there ? tv.sideBtn.text : String ("-"); };
                v.setView (1); se.setUiSetting ("panelSide", 0);
                ok (show (*one) == "MIDDLE", "panel place: MIDDLE to begin with");
                tv.sideBtn.onClick(); wait (60); ok (tv.sideBtn.text == "LEFT" && show (*two) == "LEFT", "panel place: LEFT, and the next plugin opens there too");
                ok (se.uiSetting ("panelSide", 0) == 1, "panel place: it is kept for the next start");
                tv.sideBtn.onClick(); tv.sideBtn.onClick(); wait (60); ok (tv.sideBtn.text == "MIDDLE" && show (*one) == "MIDDLE", "panel place: and back in the MIDDLE");
            }
            se.setUiSetting ("panelSide", was); tv.closePlugin(); if (auto* k = dynamic_cast<te::AudioTrack*> (te::findTrackForID (*se.edit, keep))) se.selectTrack (k); wait (60);
        }
        /* ---- the notes of all drums at once: another plugin plays the beat */
        {
            const auto keep = se.selectedTrack() != nullptr ? se.selectedTrack()->itemID : te::EditItemID(); auto* bt = se.newDrumRack(); v.setView (1); v.track.setLower (TrackView::drumsT); wait (150);
            auto& rk = v.beat.rack; const File kept = d4wnHome().getChildFile ("drum-notes.txt"); const auto before = kept.loadFileAsString(); kept.deleteFile();
            ok (! se.ownNotes() && ! rk.noteBtn.isVisible() && se.moveLaneNotes (12) == 0 && se.laneNotes() == Session::usualNotes(), "NOTES: the K1T keeps its own, no buttons");
            PluginDescription d; d.name = "TEST DRUMS"; d.pluginFormatName = "VST3"; d.fileOrIdentifier = "/nowhere/test.vst3"; d.isInstrument = true; PluginDescription d2 = d; d2.name = "OTHER DRUMS"; d2.fileOrIdentifier = "/nowhere/other.vst3"; d.uniqueId = d.deprecatedUid = 0x7e57; d2.uniqueId = d2.deprecatedUid = 0x7e58; auto& known = se.engine.getPluginManager().knownPluginList; known.addType (d); known.addType (d2);
            se.setBeatInstrument (&d); wait (150); const auto usual = Session::usualNotes();
            ok (se.ownNotes() && rk.noteBtn.isVisible() && rk.noteUp.isVisible() && rk.noteDown.isVisible() && rk.noteBtn.text == "NOTES C1", "NOTES: another plugin, and there it is (" + rk.noteBtn.text + ")");
            ok (! rk.noteDown.getBounds().intersects (rk.noteBtn.getBounds()) && ! rk.noteUp.getBounds().intersects (rk.noteBtn.getBounds()) && ! rk.noteUp.getBounds().intersects (rk.racksBtn.getBounds()) && rk.noteUp.getRight() < rk.racksBtn.getX(), "NOTES: beside RACKS, nothing on top of it"); picture (v, "hands-drumnotes.png");
            { rk.steps128.onClick(); wait (80); bool free = true; for (auto& b : rk.pageBtn) for (auto* q : { &rk.noteDown, &rk.noteBtn, &rk.noteUp }) free = free && ! (b.isVisible() && q->isVisible() && b.getBounds().intersects (q->getBounds())); ok (rk.pageBtn[7].isVisible() && rk.pageBtn[7].getRight() <= rk.racksBtn.getX(), "128 steps: the eighth page is not under RACKS (" + rk.pageBtn[7].getBounds().toString() + ")"); ok (free, "NOTES: eight pages, nothing on top of them (" + String ((int) rk.noteBtn.isVisible()) + ", " + String ((int) rk.noteUp.isVisible()) + ")"); picture (v, "hands-drumnotes-8.png");
              v.demoDesk(); wait (150); ok (v.track.deskShown() && rk.pageBtn[7].isVisible() && rk.pageBtn[7].getRight() <= rk.racksBtn.getX(), "128 steps: nor with the control room open (" + rk.pageBtn[7].getBounds().toString() + ", RACKS at " + String (rk.racksBtn.getX()) + ")"); picture (v, "hands-drumnotes-desk.png"); v.showInstruments(); wait (150);
              rk.steps16.onClick(); wait (80); }
            auto by = [&] (int n) { auto x = usual; for (auto& k : x) k += n; return x; };
            rk.noteUp.onClick(); rk.noteUp.onClick(); wait (60); ok (se.laneNotes() == by (24) && rk.noteBtn.text == "NOTES C3", "NOTES >: twice, all drums from C1 to C3");
            { const auto p = rk.noteBtn.getBounds().getCentre().toFloat(); MouseWheelDetails w; w.deltaX = 0; w.deltaY = 0.2f; w.isReversed = w.isSmooth = w.isInertial = false; rk.mouseWheelMove (ev (rk, p, p), w); } ok (se.laneNotes() == by (25), "NOTES: the wheel, a semitone");
            se.edit->getUndoManager().undo(); wait (30); ok (se.laneNotes() == by (24), "NOTES: UNDO");
            se.setLaneMuted (2, true); rk.noteDown.onClick(); ok (se.laneNote (2) == usual[2] + 12 && se.stepClip()->getChannels()[2]->noteNumber.get() == 0, "NOTES <: a muted lane goes along, and stays mute"); se.setLaneMuted (2, false); ok (se.laneNotes() == by (12), "NOTES: and sounds on its new note");
            for (int i = 0; i < 12; ++i) se.moveLaneNotes (12); { const auto top = se.laneNotes(); int hi = 0; for (int n : top) hi = jmax (hi, n); ok (hi == 127 && top[1] - top[0] == 2 && top[7] - top[0] == 20, "NOTES: at the end of the keyboard they keep their distances"); }
            se.setLaneNotes (by (24)); se.setLaneNote (3, 99);
            /* the pattern really plays them, and one in LIVE goes along */
            bt->getClipSlotList().ensureNumberOfSlots (1); auto* live = dynamic_cast<te::StepClip*> (te::insertNewClip (*bt->getClipSlotList().getClipSlots()[0], te::TrackItem::Type::step, "L", te::EditTimeRange (te::BeatPosition(), te::BeatDuration::fromBeats (4))));
            se.setLaneNotes (se.laneNotes()); ok (live != nullptr && live->getChannels()[0]->noteNumber.get() == 60 && live->getChannels()[3]->noteNumber.get() == 99, "NOTES: the patterns in LIVE too");
            /* remembered: a new BEAT track with the same plugin; another plugin and the K1T are left alone */
            auto* second = se.newDrumRack(); ok (se.laneNotes() == usual, "NOTES: a new BEAT track has the K1T's");
            se.setBeatInstrument (&d); auto want = by (24); want.set (3, 99); ok (se.laneNotes() == want, "NOTES: the same plugin on a new BEAT track, and its notes are there");
            { auto* sc = se.stepClip(); sc->removeChannel (7); sc->insertNewChannel (7); sc->getChannels()[7]->noteNumber = se.freeLaneNote (7); ok (se.laneNote (7) == want[7], "NOTES: a lane that comes back, too (" + String (se.laneNote (7)) + ")"); sc->insertNewChannel (8); sc->getChannels()[8]->noteNumber = se.freeLaneNote (8); ok (se.laneNote (8) == 64, "NOTES: one more lane, the next free one, beside the others (" + String (se.laneNote (8)) + ")"); }
            auto* third = se.newDrumRack(); se.setBeatInstrument (&d2); ok (se.laneNotes() == usual, "NOTES: another plugin does not get them"); se.setBeatInstrument (nullptr); ok (se.laneNotes() == usual && ! se.ownNotes(), "NOTES: back to the K1T");
            for (auto* x : { third, second, bt }) se.deleteTrack (x); known.removeType (d); known.removeType (d2);
            if (before.isNotEmpty()) kept.replaceWithText (before); else kept.deleteFile(); if (auto* k = dynamic_cast<te::AudioTrack*> (te::findTrackForID (*se.edit, keep))) se.selectTrack (k); wait (60);
        }

        /* ---- a clip under the last track, Del on a track, the panel below */
        v.setView (1); wait (150);
        for (auto* c : t->getClips()) c->removeFromParent();
        auto* mc = se.addClip (*taker, te::BeatPosition::fromBeats (0), te::BeatDuration::fromBeats (4));
        arr.scrollBeats = 0; arr.pxPerBeat = 30.0f; wait (100);
        const int tracks = se.tracks().size(), tr = se.tracks().indexOf (taker);
        const Point<float> from (arr.beatToX (2), (float) arr.rowOf (tr).getCentreY()), under (arr.beatToX (2), (float) arr.rowTop (tracks) + 20.0f);
        drag (arr, from, under, false);
        picture (v, "hands-new.png");
        ok (arr.dropNew && se.tracks().size() == tracks, "new track: shown, not made before you let go");
        arr.mouseUp (ev (arr, under, from));
        auto* made = se.tracks().getLast();
        ok (se.tracks().size() == tracks + 1 && mc->getTrack() == made && made->getClips().size() == 1 && taker->getClips().isEmpty() && Session::isInstrumentTrack (*made), "new track: the clip is on it, with the same instrument");
        se.edit->getUndoManager().undo();
        ok (se.tracks().size() == tracks && taker->getClips().size() == 1, "new track: one UNDO takes it back");

        /* ---- a sample from the browser: exactly where the mouse is */
        {
            const auto wav = tone ("hand-drop.wav", 500, 0.8);
            auto* au = se.addAudioTrack(); au->setName ("AU"); wait (50);
            const int ar = se.tracks().indexOf (au); const int n0 = se.tracks().size();
            const StringArray f { wav.getFullPathName() };
            const int x = roundToInt (arr.beatToX (5.0)) + 2, y = arr.rowOf (ar).getCentreY();
            arr.fileDragMove (f, x, y);
            picture (v, "hands-drop.png");
            ok (arr.dropRow == ar && std::abs (arr.dropBeat - 5.0) < 0.01 && arr.dropLen > 0.5, "sample: seen where it will land");
            arr.filesDropped (f, x, y);
            const double b = au->getClips().isEmpty() ? -1 : ts.toBeats (au->getClips()[0]->getPosition().getStart()).inBeats();
            ok (se.tracks().size() == n0 && std::abs (b - 5.0) < 0.01, "sample: on the track under the mouse, at beat " + String (b, 2));
            Arrange::dropAnswer() = 2;
            arr.filesDropped (f, x, arr.rowTop (n0) + 30);
            auto* fresh = se.tracks().getLast();
            ok (se.tracks().size() == n0 + 1 && fresh->getClips().size() == 1 && fresh->state["d4wnFormat"].toString() == "stereo", "sample: under the last track a new one");
            Arrange::dropAnswer() = 1;
            arr.filesDropped (f, x, arr.rowOf (tr).getCentreY());
            ok (se.tracks().size() == n0 + 2 && se.tracks()[tr + 1]->getClips().size() == 1 && ! Session::isInstrumentTrack (*se.tracks()[tr + 1]), "sample: on an instrument it gets its own track right below");
            Arrange::dropAnswer() = -1;
            for (int i = 0; i < 6; ++i) se.setClickSound (i);
            ok (d4wnHome().getChildFile ("Clicks").getNumberOfChildFiles (File::findFiles, "*.wav") >= 10, "click: every sound is there"); se.setClickSound (0);
            while (se.tracks().size() > tracks) { auto* gone = se.tracks()[tr + 1]; se.deleteTrack (gone != nullptr ? gone : se.tracks().getLast()); }
            se.edit->getUndoManager().clearUndoHistory();
        }

        const Point<float> name (30.0f, (float) arr.rowOf (tr).getY() + 14.0f);
        click (arr, name);
        arr.keyPressed (KeyPress (KeyPress::deleteKey));
        ok (se.tracks().size() == tracks - 1 && ! se.tracks().contains (taker), "Del: the track whose name was clicked is gone");
        se.edit->getUndoManager().undo();
        ok (se.tracks().size() == tracks, "Del: UNDO brings it back");
        {   /* a clip picked after it: Del means the clip */
            auto* tk = se.tracks()[tr];
            if (tk != nullptr && tk->getClips().size() == 1)
            {
                click (arr, name); click (arr, from);
                arr.keyPressed (KeyPress (KeyPress::deleteKey));
                ok (se.tracks().size() == tracks && tk->getClips().isEmpty(), "Del: after a click on a clip it is the clip");
                arr.keyPressed (KeyPress (KeyPress::deleteKey));
                ok (se.tracks().size() == tracks, "Del: once more deletes no track");
            }
        }
        if (auto* mp = se.masterPlugin())
        {   /* the mastering is emptied from one side while the other one plays: nothing runs in circles */
            te::Plugin::Ptr keep (mp); const bool was = mp->params.active; mp->params.active = true;
            AudioBuffer<float> b (2, 256); MidiBuffer none; std::atomic<bool> stop { false }; Random rnd (5);
            std::thread other ([&] { while (! stop) { mp->reset(); std::this_thread::sleep_for (std::chrono::microseconds (30)); } });
            const auto t0 = Time::getMillisecondCounter(); int blocks = 0;
            mp->baseClassInitialise ({ te::TimePosition(), 48000.0, 256 });
            while (Time::getMillisecondCounter() - t0 < 700)
            {
                for (int c = 0; c < 2; ++c) for (int i = 0; i < 256; ++i) b.setSample (c, i, rnd.nextFloat() * 1.6f - 0.8f);
                mp->applyToBuffer (te::PluginRenderContext (&b, AudioChannelSet::stereo(), 0, 256, nullptr, 0.0, te::TimeRange(), false, false, false, false)); ++blocks;
            }
            stop = true; other.join(); mp->baseClassDeinitialise(); mp->params.active = was;
            ok (blocks > 100 && b.getMagnitude (0, 256) > 0.01f && b.getMagnitude (0, 256) <= 1.0f, "mastering: emptied while it plays, " + String (blocks) + " blocks");
        }
        {   /* the tidy window: what is on is seen, the tabs go with the track, D4WN offers what was played without REC */
            auto& top = v.top; auto& tv = v.track;
            const auto was = v.getBounds();
            auto fits = [&] (bool all) {
                for (Component* bar : { (Component*) &top, (Component*) &top.dock })
                {
                    Array<Component*> on; for (auto* c : bar->getChildren()) if (c->isVisible() && c != &top.solo) on.add (c);
                    for (auto* a : on) { if (! bar->getLocalBounds().contains (a->getBounds()) || (bar == &top.dock && a->getBounds().toFloat().intersects (top.display.reduced (1.0f))) || (bar == &top && a->getBounds().intersects (tv.tools.getBounds()))) return false; for (auto* b : on) if (a != b && a->getBounds().intersects (b->getBounds())) return false; }
                }
                for (int a : Arrange::allTools()) for (int b = 0; b < 9; ++b) if (tv.tools.toolRect (a).intersects (tv.tools.item (b))) return false;
                for (int b = 0; b < 9; ++b) if (! tv.tools.item (b).isEmpty() && ! tv.tools.getLocalBounds().toFloat().contains (tv.tools.item (b))) return false;
                return ! all || (top.pre.isVisible() && top.autoQ.isVisible() && top.autoW.isVisible() && top.keysBtn.isVisible()); };
            se.edit->setCountInMode (te::Edit::CountIn::none); se.setAutoQuantize (false); wait (100);
            v.setSize (1536, 864); wait (100);
            auto where = [&] { String t; for (auto* b : { &top.pre, &top.autoQ, &top.autoQMore, &top.duckBtn, &top.autoW, &top.keysBtn }) t << (b->isVisible() ? b->getBounds().toString() : String ("-")) << " | "; return t; };
            ok (top.chipMask() == 0 && fits (true) && top.autoQMore.isVisible(), "top bar: PRE, AUTO Q with its arrow, AUTO and KEYS are there while nothing is on"); const auto chipsOff = where(); picture (v, "hands-chips-off.png");
            for (auto* b : { &top.pre, &top.autoQ, &top.autoW, &top.keysBtn }) { const bool had = b->lit(); b->onClick(); wait (150); const bool one = b->lit() != had && where() == chipsOff; b->onClick(); wait (150); ok (one && b->lit() == had && where() == chipsOff, "top bar: " + b->text + " on and off again, no button goes or moves"); }
            { const double g = se.autoQuantizeGridSetting(); se.setAutoQuantizeGrid (0.5); wait (150); const auto a = top.gridShown; se.setAutoQuantizeGrid (0.125); wait (150); ok (a == "1/8" && top.gridShown == "1/32" && (top.autoQMore.text.isEmpty() || top.autoQMore.text == "1/32 v"), "top bar: the arrow knows the grid (" + a + ", " + top.gridShown + ")"); se.setAutoQuantizeGrid (g); wait (150); }
            /* every arrow opens a menu about its own button, and nothing else */
            {
                auto words = [] (const PopupMenu& m) { String t; for (PopupMenu::MenuItemIterator it (m, true); it.next();) t << it.getItem().text << "\n"; return t; };
                struct M { const char* name; PopupMenu m; const char* has; const char* hasNot; };
                M ms[] = { { "PLAY", top.playMenu(), "Pauses", "MERGE" }, { "STOP", top.stopMenu(), "where it is", "count" }, { "REC", top.recMenu(), "STACKED", "1/16" }, { "PRE", top.preMenu(), "2 bars", "1/16" }, { "CLICK", top.clickMenu(), "Accent", "1 bar" }, { "AUTO Q", top.quantMenu(), "1/16T", "STACKED" }, { "DUCK", top.duckMenu(), "How far down", "1/16" } };
                for (auto& x : ms) { const auto t = words (x.m); ok (t.contains (x.has) && ! t.contains (x.hasNot), String ("top bar: the menu of ") + x.name); }
                const int p = se.onPlayMode(), q = se.onStopMode(); se.setOnPlayMode (2); se.setOnStopMode (1); ok (se.onPlayMode() == 2 && se.onStopMode() == 1, "PLAY pauses, STOP goes back to where PLAY began"); se.setOnPlayMode (p); se.setOnStopMode (q);
            }
            const auto place = top.track.getBounds(); const auto disp = top.display;
            top.pre.onClick(); se.setAutoQuantize (true); top.autoW.onClick(); se.setComputerKeys (true); wait (150);
            ok (fits (true) && where() == chipsOff, "top bar: all four on, in the same places"); picture (v, "hands-chips.png");
            for (int w : { 1100, 1180, 1250, 1366, 1536, 1700, 1920, 2560 })
            {
                v.setSize (w, w < 1300 ? 640 : 900); wait (30); const float off = std::abs (top.display.getCentreX() - (float) top.dock.getWidth() * 0.5f);
                bool tools = true; for (int t = 1; t <= 8; ++t) tools = tools && ! tv.tools.toolRect (t).isEmpty(); for (int k : { 0, 1, 2, 4 }) tools = tools && ! tv.tools.item (k).isEmpty();
                ok (fits (true) && tools && off < 2.0f && top.duckBtn.isVisible() && top.play.getRight() < top.stop.getRight() && top.rec.getRight() < top.display.getX() && top.fileMenu.getX() < tv.tools.getX() && top.track.getX() > tv.tools.getRight(), "the bars at " + String (w) + ": everything is there, nothing overlaps, the display in the middle"); picture (v, ("hands-top-" + String (w) + ".png").toRawUTF8());
            }
            v.setSize (1536, 864); wait (60);
            top.pre.onClick(); se.setAutoQuantize (false); top.autoW.onClick(); se.setComputerKeys (false); wait (150);
            ok (top.chipMask() == 0 && where() == chipsOff && top.track.getBounds() == place && top.display == disp, "top bar: off again, and nothing has moved"); v.setBounds (was); wait (60);
            /* tabs */
            te::AudioTrack* syn = nullptr; for (auto* t : se.tracks()) if (syn == nullptr && ! se.isRack (*t) && instrumentOf (*t) != nullptr && ! t->getClips().isEmpty()) syn = t;
            tv.setLower (TrackView::mixT); se.selectOnly (nullptr); se.selectTrack (se.beatTrack()); wait (80);
            tv.notesTab.onClick(); wait (60); ok (tv.lowerTab() == TrackView::drumsT && tv.notesTab.lit(), "tabs: NOTES on the drums are their steps");
            se.selectTrack (syn); wait (80); ok (tv.lowerTab() == TrackView::editT, "tabs: another track, its notes");
            tv.setLower (-1); se.selectOnly (nullptr); se.selectTrack (syn); wait (450); tv.notesTab.onClick(); wait (60); ok (tv.lowerTab() == TrackView::editT && se.selectedClip() != nullptr, "tabs: NOTES picks the track's clip");
            {   /* GHOSTS: a button in the header, saved in the song, and another track's notes show where they sound */
                auto& kr = tv.keys; const bool had = kr.ghosts(); if (had) kr.toggleGhosts();
                auto shot = [&] { return kr.createComponentSnapshot (kr.getLocalBounds(), true, 1.0f); };
                auto* gc = dynamic_cast<te::MidiClip*> (se.selectedClip()); auto* other = se.addAudioTrack(); auto oc = other->insertMIDIClip ("g", gc->getEditTimeRange(), nullptr);
                int pitch = 60; if (gc->getSequence().getNumNotes() > 0) pitch = gc->getSequence().getNotes()[0]->getNoteNumber() + 1;
                for (int i = 0; i < 16; ++i) { static const int up[4] = { 0, 2, 6, 4 }; oc->getSequence().addNote (pitch + up[i / 4], te::BeatPosition::fromBeats (i), te::BeatDuration::fromBeats (i % 2 == 0 ? 0.75 : 0.5), 100, 0, nullptr); }
                se.selectTrack (syn); se.selectOnly (gc); tv.setLower (TrackView::editT); wait (80); kr.fitNow(); const auto off = shot(); const auto b = kr.ghostButton().getCentre().toFloat();
                kr.mouseDown (ev (kr, b, b)); const auto on = shot(); int diff = 0;
                for (int y = 40; y < on.getHeight(); ++y) for (int x = 0; x < on.getWidth(); ++x) if (on.getPixelAt (x, y) != off.getPixelAt (x, y)) ++diff;
                ok (kr.ghosts() && diff > 100 && kr.ghostButton().getX() > 0, "GHOSTS: one click and the other track's notes are there (" + String (diff) + ")"); { const auto size = v.getBounds(); v.setSize (1580, 900); kr.fitNow(); picture (v, "hands-ghosts.png"); v.setBounds (size); kr.fitNow(); wait (30); }
                shot(); const auto b2 = kr.ghostButton().getCentre().toFloat(); kr.mouseDown (ev (kr, b2, b2)); ok (! kr.ghosts(), "GHOSTS: and gone"); if (had) kr.toggleGhosts();
                {   /* the key of the note the mouse is at, with its name */
                    const auto size = v.getBounds(); v.setSize (1580, 900); kr.fitNow(); wait (40);
                    if (auto* mc = se.selectedClip(); mc != nullptr && mc->getSequence().getNumNotes() > 0)
                    {
                        auto* n = mc->getSequence().getNote (0); const auto at = kr.placeOf (*n).getCentre();
                        kr.mouseMove (ev (kr, at, at, 0)); ok (kr.shownKey() == n->getNoteNumber(), "key editor: over a note its key is lit (" + PianoRoll::noteName (n->getNoteNumber()) + ")"); picture (v, "hands-names.png");
                        kr.mouseDown (ev (kr, at, at)); ok (kr.shownKey() == n->getNoteNumber(), "key editor: and while it is held"); kr.mouseUp (ev (kr, at, at));
                        const Point<float> none (at.x, 5.0f); kr.mouseMove (ev (kr, none, none, 0)); ok (kr.shownKey() < 0, "key editor: and dark again");
                    }
                    else ok (false, "key editor: a clip with notes");
                    v.setBounds (size); kr.fitNow();
                }
                {   /* the keys on the left play, a note is heard wherever it is touched */
                    kr.fitNow(); const float y = (float) kr.getHeight() * 0.35f; const Point<float> k1 (10.0f, y), k2 (10.0f, y + 40.0f);
                    kr.mouseDown (ev (kr, k1, k1)); const int first = kr.heldKey(); kr.mouseDrag (ev (kr, k2, k1)); const int second = kr.heldKey(); kr.mouseUp (ev (kr, k2, k1));
                    ok (first >= 0 && second >= 0 && second < first && kr.heldKey() < 0, "key editor: the keys on the left play, slide and let go (" + String (first) + ", " + String (second) + ")");
                }
                se.edit->deleteTrack (other); se.selectTrack (syn); wait (80);
            }
            se.selectOnly (nullptr); se.selectTrack (se.beatTrack()); wait (80); ok (tv.lowerTab() == TrackView::drumsT, "tabs: and back to the steps");
            wait (450); tv.soundTab.onClick(); wait (80); ok (dynamic_cast<KitPlugin*> (tv.openPlugin()) != nullptr, "tabs: SOUND of the drums is the K1T");
            wait (450); tv.soundTab.onClick(); wait (60); ok (tv.lowerTab() < 0, "tabs: once more closes it");
            se.selectTrack (syn); wait (450); tv.soundTab.onClick(); wait (80); ok (tv.openPlugin() == instrumentOf (*syn), "tabs: SOUND of a synth is its panel");
            tv.setLower (TrackView::chordsT); ok (tv.chordsTab.lit() && ! tv.moreTab.lit(), "tabs: CHORDS has its own"); wait (450); tv.chordsTab.onClick(); ok (tv.lowerTab() < 0, "tabs: CHORDS closes");
            tv.setLower (TrackView::modsT); ok (tv.moreTab.lit() && tv.moreTab.text.startsWith ("MODS"), "tabs: MORE says what is open"); tv.setLower (TrackView::mixT); ok (tv.moreTab.text.startsWith ("MORE"), "tabs: MORE again");
            {   /* the small synth in a header: opens its panel, once more brings back what was there */
                auto& bg = tv.beatGrid(); const auto shape = v.getBounds(); const auto ts = se.tracks(); const int si = ts.indexOf (syn), bi = ts.indexOf (se.beatTrack());
                auto press = [&] (int row) { const auto c = arr.soundChip (row).getCentre(); arr.mouseDown (ev (arr, c, c)); arr.mouseUp (ev (arr, c, c)); wait (80); };
                se.selectOnly (nullptr); se.selectTrack (se.beatTrack()); wait (60);
                press (si); ok (tv.openPlugin() == instrumentOf (*syn) && tv.soundOpen (*syn) && se.selectedTrack() == syn, "small synth: opens the instrument and picks its track");
                v.setSize (1580, 900); wait (60); picture (v, "hands-synth.png"); v.setBounds (shape); wait (60);
                press (bi); ok (dynamic_cast<KitPlugin*> (tv.openPlugin()) != nullptr && ! tv.soundOpen (*syn), "small synth: another track's takes its place");
                press (bi); ok (tv.lowerTab() == TrackView::mixT, "small synth: once more, the MIX is back");
                for (int i = 0; i < ts.size(); ++i) { const auto c = arr.soundChip (i); ok (c.isEmpty() == (soundOf (*ts[i]) == nullptr), "small synth: only where an instrument is"); for (int b = 0; b < arr.headerButtons (i); ++b) ok (! c.intersects (arr.headerButton (i, b)) && ! c.intersects (arr.autoChip (i)), "small synth: touches no button"); }
                const int tall = arr.rowH (si); arr.setRowH (*syn, 30); const auto low = arr.soundChip (si); ok (arr.rowOf (si).toFloat().contains (low), "small synth: inside a low track"); picture (v, "hands-synth-low.png"); arr.setRowH (*syn, tall);
                v.setView (0); wait (150); v.setSize (1580, 900); wait (100); bg.ensure();
                for (auto row : bg.rows) if (row.kind == BeatGrid::Row::head && row.t == syn) { const auto c = bg.button (row, 5).getCentre(); bg.mouseDown (ev (bg, c, c)); bg.mouseUp (ev (bg, c, c)); break; }
                wait (120); ok (tv.beatShown() && tv.openPlugin() == instrumentOf (*syn), "small synth: in BEAT too"); picture (v, "hands-synth-beat.png");
                for (auto row : bg.rows) if (row.kind == BeatGrid::Row::head && row.t == syn) { const auto c = bg.button (row, 5).getCentre(); bg.mouseDown (ev (bg, c, c)); bg.mouseUp (ev (bg, c, c)); break; }
                wait (80); ok (tv.lowerTab() < 0, "small synth: and closed in BEAT");
                {   /* a user's report: in TRACK a click on a track's name brings its synth into the area below, in BEAT each had to be opened by hand */
                    auto* two = se.addTrack (nullptr); wait (80); bg.ensure();
                    auto clickHead = [&] (te::AudioTrack* t) { bg.ensure(); for (auto row : bg.rows) if (row.kind == BeatGrid::Row::head && row.t == t) { const Point<float> p (60.0f, (float) bg.yOf (row) + 8.0f); bg.mouseDown (ev (bg, p, p)); bg.mouseUp (ev (bg, p, p)); break; } wait (80); };
                    const bool f1 = BeatGrid::folded (*syn), f2 = BeatGrid::folded (*two);
                    clickHead (two); ok (tv.lowerTab() < 0 && se.selectedTrack() == two && BeatGrid::folded (*two) == f2, "BEAT: nothing open below, a click on a name only selects");
                    tv.pressSound (*syn); wait (80); clickHead (two); ok (tv.openPlugin() == instrumentOf (*two) && se.selectedTrack() == two && BeatGrid::folded (*two) == f2, "BEAT: a synth is open, a click on another track's name brings that one's");
                    clickHead (syn); ok (tv.openPlugin() == instrumentOf (*syn) && BeatGrid::folded (*syn) == f1, "BEAT: and back"); clickHead (syn); ok (tv.openPlugin() == instrumentOf (*syn) && BeatGrid::folded (*syn) == f1, "BEAT: the next click on it does not fold (only the arrow does)");
                    if (auto* bt = se.beatTrack())
                    {
                        const bool f3 = BeatGrid::folded (*bt); clickHead (bt); ok (dynamic_cast<KitPlugin*> (tv.openPlugin()) != nullptr && BeatGrid::folded (*bt) == f3, "BEAT: the drum machine's too"); clickHead (syn); bg.ensure();
                        for (auto row : bg.rows) if (row.kind == BeatGrid::Row::lane && row.t == bt) { const Point<float> p (60.0f, (float) bg.yOf (row) + 6.0f); bg.mouseDown (ev (bg, p, p)); bg.mouseUp (ev (bg, p, p)); break; }
                        wait (80); ok (dynamic_cast<KitPlugin*> (tv.openPlugin()) != nullptr, "BEAT: a click on one of its drums as well"); picture (v, "hands-beat-follows.png");
                    }
                    tv.setLower (TrackView::editT); clickHead (two); ok (tv.lowerTab() == TrackView::editT, "BEAT: NOTES stays NOTES"); tv.setLower (-1); se.edit->deleteTrack (two); se.selectTrack (syn); wait (80);
                }
                v.setView (1); v.setBounds (shape); wait (100); tv.setLower (TrackView::mixT);
            }
            {   /* the area at the bottom, pulled up high: as tall as that with every track */
                const auto shape = v.getBounds(); v.setSize (1580, 1000); wait (60);
                auto* a = se.addTrack (nullptr); auto* b = se.addTrack (nullptr); auto* d = se.newDrumRack(); auto* lowNow = tv.lowerComp (TrackView::pluginT);
                auto pull = [&] (int up) { tv.layout.setItemPosition (1, up); tv.resized(); tv.bar.onMoved(); };
                auto open = [&] (te::AudioTrack& t) { se.selectTrack (&t); wait (30); if (auto* p = instrumentOf (t)) tv.showPlugin (*p); wait (60); return tv.lowerComp (TrackView::pluginT)->getHeight(); };
                for (int up : { 104, 160, 420 })
                {
                    open (*a); pull (up); lowNow = tv.lowerComp (TrackView::pluginT); const int tall = lowNow->getHeight(); const int one = open (*b), two = open (*a), three = open (*b); v.setSize (1581, 1000); wait (30);
                    ok (tall > 0 && one == tall && two == tall && three == tall && lowNow->getHeight() == tall, "bottom: a panel pulled up stays as tall with the next track (" + String (tall) + ": " + String (one) + " " + String (two) + " " + String (three) + ", " + String (lowNow->getHeight()) + ")");
                }
                se.selectTrack (b); tv.setLower (TrackView::editT); wait (60); pull (150); const int notes = tv.lowerComp (TrackView::editT)->getHeight(); se.selectTrack (d); wait (150);
                ok (tv.lowerTab() == TrackView::drumsT && tv.lowerComp (TrackView::drumsT)->getHeight() == notes, "bottom: NOTES too, from notes to steps (" + String (notes) + ", " + String (tv.lowerComp (TrackView::drumsT)->getHeight()) + ")");
                tv.setLower (TrackView::mixT); wait (60); ok (tv.lowerComp (TrackView::mixT)->getHeight() < notes, "bottom: MIX keeps its own height");
                for (auto* x : { a, b, d }) se.edit->deleteTrack (x);
                tv.byHand.clear(); tv.tabH.clear(); se.selectOnly (nullptr); se.selectTrack (syn); v.setBounds (shape); tv.setLower (TrackView::mixT); wait (120);
            }
            {   /* clips from track to track with the mouse, drum tracks too; a pattern lands as notes; what one clicks is what NOTES shows */
                const auto shape = v.getBounds(); v.setSize (1580, 900); wait (60);
                auto time = [&] (double b) { return se.edit->tempoSequence.toTime (te::BeatPosition::fromBeats (b)); };
                auto* one = se.addTrack (nullptr); auto* two = se.addTrack (nullptr); auto* drums = se.newDrumRack(); one->setName ("ONE"); two->setName ("TWO"); drums->setName ("DRUMS");
                auto mc = one->insertMIDIClip ("phrase", { time (0), time (4) }, nullptr); mc->getSequence().addNote (60, te::BeatPosition(), te::BeatDuration::fromBeats (1), 100, 0, nullptr);
                auto* sc = se.stepClip(); if (sc != nullptr) { sc->getPattern (0).clear(); sc->getPattern (0).setNote (0, 0, true); sc->getPattern (0).setNote (1, 4, true); }
                auto count = [] (te::AudioTrack& t) { int n = 0; for (auto* c : t.getClips()) n += dynamic_cast<te::MidiClip*> (c) != nullptr ? 1 : 0; return n; };
                auto at = [&] (te::Clip& c) { const int r = se.tracks().indexOf (dynamic_cast<te::AudioTrack*> (c.getTrack())); auto b = arr.clipRect (c, r); return Point<float> (b.getX() + jmin (60.0f, b.getWidth() * 0.4f), b.getCentreY()); };
                auto drag = [&] (te::Clip& c, te::AudioTrack& to) { te::Clip::Ptr keep (&c); const auto p = at (c); const int r = se.tracks().indexOf (&to); const Point<float> q (p.x, (float) arr.rowOf (r).getCentreY());
                    arr.mouseDown (ev (arr, p, p)); arr.mouseDrag (ev (arr, { p.x, (p.y + q.y) / 2 }, p)); arr.mouseDrag (ev (arr, q, p)); picture (v, "hands-dragclip.png"); arr.mouseUp (ev (arr, q, p)); wait (60); };
                drag (*mc, *two); ok (count (*one) == 0 && count (*two) == 1 && mc->getTrack() == two, "clips: one track down");
                drag (*mc, *one); ok (count (*one) == 1 && count (*two) == 0, "clips: and up again");
                drag (*mc, *drums); ok (mc->getTrack() == drums, "clips: onto a drum track"); drag (*mc, *two); ok (mc->getTrack() == two && std::abs (mc->getStartBeat().inBeats()) < 0.01, "clips: and from there to another one, at the same time");
                /* two picked, held at the lower one, pulled further up than the upper one can go: both go as far as they can */
                auto m2 = drums->insertMIDIClip ("other", { time (8), time (12) }, nullptr); se.setClipSelection ({ mc.get(), m2.get() }); drag (*m2, *one);
                ok (mc->getTrack() != two && m2->getTrack() != drums, "clips: two at once move together"); m2->removeFromParent(); se.selectOnly (nullptr); if (mc->getTrack() != one) drag (*mc, *one);
                if (ok (sc != nullptr, "clips: a pattern to try"))
                {
                    /* the case from a picture: the drum track is picked already, NOTES shows the bass; a click on the pattern */
                    se.selectClip (mc.get()); tv.setLower (TrackView::editT); se.selectTrack (drums); wait (60); tv.setLower (TrackView::editT); wait (30);
                    auto p = at (*sc); arr.mouseDown (ev (arr, p, p)); arr.mouseUp (ev (arr, p, p)); wait (60); ok (tv.lowerTab() == TrackView::drumsT && se.selectedClip() == nullptr, "clips: a click on a pattern, and NOTES shows its steps");
                    p = at (*mc); arr.mouseDown (ev (arr, p, p)); arr.mouseUp (ev (arr, p, p)); wait (60); ok (tv.lowerTab() == TrackView::editT && se.selectedClip() == mc.get(), "clips: a click on a clip, and NOTES shows its notes");
                    tv.setLower (TrackView::mixT); p = at (*sc); arr.mouseDown (ev (arr, p, p)); arr.mouseUp (ev (arr, p, p)); wait (40); ok (tv.lowerTab() == TrackView::mixT, "clips: one click never opens anything");
                    arr.mouseDoubleClick (ev (arr, p, p)); wait (60); ok (tv.lowerTab() == TrackView::drumsT, "clips: two clicks open a pattern's steps");
                    tv.setLower (-1); p = at (*mc); arr.mouseDoubleClick (ev (arr, p, p)); wait (60); ok (tv.lowerTab() == TrackView::editT, "clips: two clicks open a clip's notes");
                    const int had = count (*two); drag (*sc, *two); te::MidiClip* n = nullptr; for (auto* c : two->getClips()) if (auto* x = dynamic_cast<te::MidiClip*> (c)) n = x;
                    ok (count (*two) == had + 1 && n != nullptr && n->getSequence().getNumNotes() >= 2 && n->getSequence().getNotes()[0]->getNoteNumber() == 36, "clips: a pattern on a synth's track is a clip with its notes");
                    ok (se.stepClip() != nullptr && Session::isEmptyPattern (*se.stepClip()), "clips: BEAT keeps an empty pattern");
                }
                for (auto* x : { one, two, drums }) se.edit->deleteTrack (x);
                se.selectOnly (nullptr); se.selectTrack (syn); v.setBounds (shape); tv.setLower (TrackView::mixT); wait (120);
            }
            {   /* KEYBOARD: the piano for the mouse */
                const auto shape = v.getBounds(); auto& pk = *tv.playKeys; const bool had = pk.isVisible(); if (had) tv.showPlayKeys (false);
                se.selectOnly (nullptr); se.selectTrack (syn); tv.setLower (TrackView::pluginT); openPluginWindow (*instrumentOf (*syn));
                tv.playTab.onClick(); wait (500); ok (pk.isVisible() && tv.playTab.lit() && pk.getBottom() <= tv.mixTab.getY(), "KEYBOARD: one click and it is there, above the tabs");
                const int c3 = 60, eb = 63; auto at = [&] (int n, float y) { const auto r = pk.keyRect (n); return Point<float> (r.getCentreX(), r.getY() + r.getHeight() * y); };
                bool places = true; for (int w : { 700, 1000, 1200, 1920 }) { v.setSize (w + 300, 800); wait (20); for (int n = pk.lowest(); n <= pk.highest(); ++n) places = places && pk.keyAt (at (n, 0.9f)) == n && pk.getLocalBounds().toFloat().contains (pk.keyRect (n)); }
                ok (places, "KEYBOARD: every key answers where it is, at every width"); v.setBounds (shape); wait (40);
                for (int n = 0; n < 128; ++n) if (se.keysDown[(size_t) n]) se.keysNote (n, false);
                auto& cap2 = midicap::Shared::get(); ignoreUnused (cap2);
                pk.mouseDown (ev (pk, at (c3, 0.9f), at (c3, 0.9f))); ok (se.keysDown[c3], "KEYBOARD: pressed, it sounds");
                pk.mouseDrag (ev (pk, at (62, 0.9f), at (c3, 0.9f))); ok (! se.keysDown[c3] && se.keysDown[62], "KEYBOARD: slides to the next key");
                pk.mouseUp (ev (pk, at (62, 0.9f), at (c3, 0.9f))); ok (! se.keysDown[62], "KEYBOARD: let go, it is quiet");
                for (int n : { c3, eb, 67 }) { const auto p = at (n, 0.8f); pk.mouseDown (ev (pk, p, p, ModifierKeys::rightButtonModifier)); pk.mouseUp (ev (pk, p, p, ModifierKeys::rightButtonModifier)); }
                ok (se.keysDown[c3] && se.keysDown[eb] && se.keysDown[67] && pk.isHeld (eb), "KEYBOARD: right-click holds a chord");
                v.setSize (1580, 900); wait (80); picture (v, "hands-keyboard.png");
                se.selectTrack (se.beatTrack()); wait (200); ok (! se.keysDown[c3] && ! se.keysDown[eb] && ! se.keysDown[67], "KEYBOARD: another track, and nothing hangs");
                se.selectTrack (syn); wait (100); const auto p = at (c3, 0.8f); pk.mouseDown (ev (pk, p, p, ModifierKeys::rightButtonModifier));
                const bool chordsWere = se.chordModeOn(); se.setChordMode (true); se.setComputerKeys (true); tv.setLower (TrackView::chordsT); wait (120); picture (v, "hands-keyboard-chords.png"); se.setComputerKeys (false); se.setChordMode (chordsWere);
                v.setView (0); wait (150); picture (v, "hands-keyboard-beat.png"); v.setView (1);
                tv.playTab.onClick(); wait (60); ok (! pk.isVisible() && ! se.keysDown[c3], "KEYBOARD: closed, and every key is up");
                if (had) tv.showPlayKeys (true); v.setBounds (shape); tv.setLower (TrackView::mixT); wait (60);
            }
            /* BEGINNER */
            const auto mode = se.mode(); int pro = 0, few = 0;
            auto count = [&] { int n = 0; for (Component* bar : { (Component*) &top, (Component*) &top.dock }) for (auto* c : bar->getChildren()) n += c->isVisible() && c != &top.solo ? 1 : 0; for (int t = 1; t <= 8; ++t) n += tv.tools.toolRect (t).isEmpty() ? 0 : 1; for (int k = 0; k <= 6; ++k) n += tv.tools.item (k).isEmpty() ? 0 : 1;
                                for (auto* b : { &tv.mixTab, &tv.notesTab, &tv.chordsTab, &tv.soundTab, &tv.samplesTab, &tv.moreTab, &tv.playTab, &tv.zoneTab, &tv.deskTab }) n += b->isVisible() ? 1 : 0; return n + 1; };
            const auto tool = arr.tool; arr.setTool (1); se.setMode (Session::Mode::pro); v.applyMode(); v.setSize (1536, 864); wait (60); pro = count();
            se.setMode (Session::Mode::beginner); v.applyMode(); wait (60); few = count(); ok (fits (false) && ! tv.moreTab.isVisible(), "BEGINNER: nothing overlaps"); picture (v, "hands-beginner.png");
            ok (pro == 55 && few == 36, "buttons that are always there: PRO " + String (pro) + ", BEGINNER " + String (few));
            ok (top.mode.isVisible() && ! top.mode.lit() && top.mode.getX() >= top.setupMenu.getRight() && top.fileMenu.getRight() <= top.setupMenu.getX() && top.mode.getRight() < tv.tools.getX(), "FILE, SETUP, PRO at the left, PRO dark in BEGINNER");
            top.mode.onClick(); wait (80); ok (se.pro() && top.mode.lit() && tv.moreTab.isVisible(), "PRO: one click, and everything is there");
            se.setMode (mode); v.applyMode(); v.setBounds (was); arr.setTool (tool); wait (60);
            /* OPEN MASTERING: big, in both modes and in a low window, and it opens the page */
            for (const bool full : { false, true }) for (int h : { 640, 960 })
            {
                se.setMode (full ? Session::Mode::pro : Session::Mode::beginner); v.applyMode(); v.setSize (1366, h); v.setView (2); wait (120);
                const auto b = v.mixer().pressMaster(); wait (150);
                ok (b.getHeight() >= 34.0f && b.getWidth() > 100.0f && v.mixer().masterPageShown(), "OPEN MASTERING is big and opens the page: " + b.toString() + (full ? " PRO " : " BEGINNER ") + String (h));
                v.mixer().openMastering (false); wait (60);
                auto* gate = v.mixer().masterGate(); gate->warm(); gate->draw(); const float lit = gate->brightness();
                gate->hover (true, 20.0f); for (int i = 0; i < 40; ++i) gate->step (1.0f / 30.0f); const float left = gate->bladeAt();
                gate->hover (true, (float) gate->getWidth() - 20.0f); for (int i = 0; i < 40; ++i) gate->step (1.0f / 30.0f);
                ok (lit > 0.05f && left < 0.3f && gate->bladeAt() > 0.7f && gate->isVisible() && gate->getBounds().toFloat().getHeight() >= 34.0f, "OPEN MASTERING lives: light behind the glass, the blade follows the mouse (" + String (lit, 3) + ")");
                gate->hover (false, 0);
            }
            se.setMode (mode); v.applyMode(); v.setView (1); v.setBounds (was); wait (100);
            /* played without REC */
            auto& cap = midicap::Shared::get(); auto& in = v.inspector; se.selectTrack (syn); in.refused = 0; wait (200);
            auto play = [&] (int n) { const double t0 = Time::getMillisecondCounterHiRes() - n * 200.0; for (int i = 0; i < n; ++i) { cap.add (t0 + i * 200.0, -1, 0x90, (uint8) (60 + i % 5), 100); cap.add (t0 + i * 200.0 + 150.0, -1, 0x80, (uint8) (60 + i % 5), 0); } };
            play (3); wait (2400); ok (! in.offer, "played without REC: three notes are nothing");
            wait (2200); play (8); wait (2600); ok (in.offer && in.nextBtn[0].isVisible() && in.nextBtn[0].text == "KEEP IT" && in.nextText == Inspector::heardTip(), "played without REC: she offers it"); picture (v, "hands-heard.png");
            const int clips = syn->getClips().size(); if (in.nextBtn[0].onClick) in.nextBtn[0].onClick(); wait (300);
            ok (syn->getClips().size() == clips + 1 && ! in.offer, "played without REC: KEEP IT makes a clip");
            wait (4300); play (8); wait (2600); const bool asked = in.offer; if (in.nextBtn[1].onClick) in.nextBtn[1].onClick(); wait (300);
            ok (asked && ! in.offer && syn->getClips().size() == clips + 1, "played without REC: NOT NOW, and it is quiet");
            in.refused = 0; se.stepBack(); wait (200); tv.setLower (TrackView::mixT); se.selectOnly (nullptr);
        }
        {   /* the shelf on the right: a click changes nothing, the right-click says what it will do; + TRACK and the input */
            auto& z = v.track.zone; auto names = [&] { StringArray n; for (auto* t : se.tracks()) n.add (t->getName()); return n; };
            auto tileOf = [&] (const String& key) { for (int i = 0; i < z.items.size(); ++i) if (z.items[i].key == key) return i; return -1; };
            auto run = [&] (int tile, const String& start) {
                PopupMenu m = z.menuOf (tile);
                for (PopupMenu::MenuItemIterator it (m); it.next();) if (it.getItem().text.startsWith (start)) { const auto t = it.getItem().text; if (it.getItem().isEnabled && it.getItem().action) { it.getItem().action(); return t; } return "(grey) " + t; }
                return String(); };
            v.setView (1); z.showTab (0); wait (100);
            auto before = names();
            for (auto& pl : z.placed) if (z.items[pl.item].key == "builtin") { const auto c = pl.r.getCentre(); z.mouseDown (ev (z, c, c)); z.mouseUp (ev (z, c, c)); break; }
            wait (250); ok (names() == before, "shelf: a plain click changes nothing");
            ok (run (tileOf ("builtin"), "ADD NEW") == "ADD NEW TRACK" && se.tracks().size() == before.size() + 1, "shelf: right-click, ADD NEW TRACK"); wait (250);
            auto* mine = se.selectedTrack();
            ok (mine != nullptr && v.track.openPlugin() == instrumentOf (*mine), "shelf: its panel is open");
            mine->setName ("LEAD"); if (auto* fa = dynamic_cast<FourAmPlugin*> (instrumentOf (*mine))) if (auto* k = fa->getAutomatableParameter (0).get()) k->setParameter (k->valueRange.end, sendNotificationSync);
            wait (150); const auto id = mine->itemID; const float turned = instrumentOf (*mine)->getAutomatableParameter (0)->getCurrentValue();
            if (auto* c = se.addClip (*mine, te::BeatPosition(), te::BeatDuration::fromBeats (4))) dynamic_cast<te::MidiClip*> (c)->getSequence().addNote (60, te::BeatPosition(), te::BeatDuration::fromBeats (1), 100, 0, nullptr);
            auto lead = [&] { return dynamic_cast<te::AudioTrack*> (te::findTrackForID (*se.edit, id)); };
            const int count = se.tracks().size();
            const auto said = run (tileOf ("builtin"), "REPLACE"); wait (250);
            ok (said.startsWith ("REPLACE LEAD") && se.tracks().size() == count && lead()->getClips().size() == 1 && lead()->getName() == "LEAD", "shelf: REPLACE swaps the synth, notes and the name stay (" + said + ")");
            ok (std::abs (instrumentOf (*lead())->getAutomatableParameter (0)->getCurrentValue() - turned) > 0.01f, "shelf: it is a new one");
            se.stepBack(); wait (300);
            ok (lead() != nullptr && instrumentOf (*lead()) != nullptr && std::abs (instrumentOf (*lead())->getAutomatableParameter (0)->getCurrentValue() - turned) < 0.01f, "shelf: UNDO brings the old one back, with its knobs");
            se.selectTrack (se.beatTrack()); wait (60);
            ok (run (tileOf ("builtin"), "REPLACE").startsWith ("(grey)"), "shelf: a synth does not replace the drums");
            /* the effects */
            se.selectTrack (lead()); wait (60);
            auto fxAt = [&] { for (int i = 0; i < z.items.size(); ++i) if (z.items[i].fx && z.items[i].desc && Session::isVoiceTune (*z.items[i].desc)) return i; return -1; };
            if (ok (fxAt() >= 0, "shelf: STIMMBRUCH is there"))
            {
                z.showTab (0); auto* au = se.addAudioTrack (true); wait (120);
                ok (z.tab == "FX", "shelf: an audio track shows FX");
                ok (run (fxAt(), "ADD TO") == "ADD TO " + au->getName().toUpperCase(), "shelf: ADD TO says which track"); wait (250);
                ok (v.track.openPlugin() != nullptr && v.track.openPlugin()->getOwnerTrack() == au, "shelf: the new effect is open");
                se.selectTrack (lead()); wait (120); ok (z.tab == "SYNTH", "shelf: back on a synth track, SYNTH again");
                /* + TRACK */
                const int n = se.tracks().size();
                const auto add = arr.addButton().toFloat().getCentre(); click (arr, add); wait (120);
                if (ok (v.newTrack != nullptr && v.newTrack->misfit().isEmpty() && se.tracks().size() == n, "+ TRACK: four tiles " + (v.newTrack != nullptr ? v.newTrack->misfit() : String())))
                {
                    picture (v, "hands-newtrack.png");
                    const auto c = v.newTrack->tile (NewTrackCard::mic).toFloat().getCentre(); v.newTrack->mouseDown (ev (*v.newTrack, c, c)); wait (400);
                    ok (se.tracks().size() == n + 1 && v.newTrack != nullptr && v.newTrack->asksInput() && ! se.isArmed (*se.selectedTrack()), "+ TRACK: MIC makes an audio track, not armed, and asks for its input");
                    if (v.newTrack != nullptr) v.newTrack->keyPressed (KeyPress (KeyPress::escapeKey));
                    wait (100); ok (v.newTrack == nullptr && se.tracks().size() == n + 1, "+ TRACK: Esc closes it, the track stays");
                }
                v.askNewTrack(); v.newTrack->choose (NewTrackCard::drums); wait (300);
                ok (se.tracks().size() == n + 2 && se.isRack (*se.selectedTrack()) && v.newTrack == nullptr && v.track.lowerTab() == TrackView::drumsT, "+ TRACK: DRUMS, with its steps open");
                for (int w : { 1100, 1536 }) { const auto was = v.getBounds(); v.setSize (w, w == 1100 ? 640 : 864); v.askNewTrack(); wait (30); const auto m = v.newTrack->misfit(); ok (m.isEmpty(), "+ TRACK fits " + String (w) + " " + m); v.newTrack.reset(); v.setBounds (was); }
            }
            for (int k = se.tracks().size(); --k >= before.size();) se.deleteTrack (se.tracks()[k]);
            wait (200); v.track.setLower (TrackView::mixT);
        }
        {   /* Del again and again: the tracks below go one after the other, nothing above them */
            for (int k = 0; k < 3; ++k) { auto* x = se.addTrack (nullptr); x->setName ("X" + String (k)); }
            wait (200); const int all = se.tracks().size(), firstX = all - 3;
            click (arr, { 30.0f, (float) arr.rowOf (firstX).getY() + 14.0f });
            arr.keyPressed (KeyPress (KeyPress::deleteKey)); wait (160);
            ok (se.tracks().size() == all - 1 && se.selectedTrack() == se.tracks()[firstX] && se.tracks()[firstX]->getName() == "X1", "Del: the next track is selected");
            arr.keyPressed (KeyPress (KeyPress::deleteKey)); arr.keyPressed (KeyPress (KeyPress::deleteKey)); wait (160);
            ok (se.tracks().size() == all - 2, "Del: held down it does not run through the song");
            arr.keyPressed (KeyPress (KeyPress::deleteKey)); wait (160);
            ok (se.tracks().size() == all - 3, "Del: again and again, one after the other");
            arr.keyPressed (KeyPress (KeyPress::deleteKey)); wait (160);
            ok (se.tracks().size() == all - 3 && se.selectedTrack() == se.tracks().getLast(), "Del: after the last one it stops");
        }
        v.track.setLower (TrackView::mixT); wait (50);
        auto twice = [&] { click (arr, name); arr.mouseDown (ev (arr, name, name, ModifierKeys::leftButtonModifier, 2)); arr.mouseDoubleClick (ev (arr, name, name, ModifierKeys::leftButtonModifier, 2)); arr.mouseUp (ev (arr, name, name, ModifierKeys::leftButtonModifier, 2)); wait (50); };
        twice(); ok (v.track.lowerTab() < 0, "double-click on a name: the panel below closes");
        click (arr, name); click (arr, name.translated (30, 26)); ok (v.track.lowerTab() < 0, "one click selects the track and opens nothing");
        twice(); ok (v.track.lowerTab() == TrackView::pluginT && v.track.openPlugin() == instrumentOf (*se.tracks()[tr]), "double-click again: open, with the track's synth");
        {   /* open: a click on another synth track shows that one; the mixer below stays what it is */
            te::AudioTrack* other = nullptr; for (auto* o : se.tracks()) if (o != se.tracks()[tr] && ! se.isRack (*o) && instrumentOf (*o) != nullptr) other = o;
            if (other != nullptr)
            {
                const Point<float> there (30.0f, (float) arr.rowOf (se.tracks().indexOf (other)).getY() + 14.0f);
                click (arr, there); wait (50); ok (v.track.openPlugin() == instrumentOf (*other), "one click with a synth open: it becomes the clicked track's");
                v.track.setLower (TrackView::mixT); click (arr, there); ok (v.track.lowerTab() == TrackView::mixT, "one click with the mixer open: it stays the mixer");
            }
        }
        twice(); ok (v.track.lowerTab() < 0, "double-click: closed");
        v.track.setLower (TrackView::mixT); wait (50);
        {   /* the inspector: its arrow closes it, the narrow edge that stays opens it, and D4WN remembers */
            const int kept = se.uiSetting ("inspector", 1), wide = v.track.getWidth();
            auto press = [&] { const auto p = v.fold.getLocalBounds().toFloat().withHeight (30.0f).getCentre(); String over; for (int i = v.getIndexOfChildComponent (&v.fold) + 1; i < v.getNumChildComponents(); ++i) if (auto* c = v.getChildComponent (i); c->isVisible() && c->getBounds().contains (v.fold.getPosition() + p.toInt())) over << typeid (*c).name() << " "; ok (over.isEmpty(), "inspector: nothing lies over its arrow (" + over + ")"); v.fold.mouseDown (ev (v.fold, p, p)); wait (100); };
            if (! v.inspectorShown) v.showInspector (true);
            /* her arrow and F7 just close it, with Dawn in it too; the switches left of TRACK do the same, and the other two sides */
            auto& tb = v.top; auto& tk = v.track; const int shelf = se.uiSetting ("shelf", 1), low = tk.lowerTab();
            ok (tb.paneL.lit() && tb.paneR.getRight() < tb.track.getX() && tb.paneL.getX() > tb.redoBtn.getRight(), "zones: the switches stand left of TRACK");
            press(); ok (! v.inspector.isVisible() && ! tb.paneL.lit(), "zones: the arrow closes the inspector, nothing else"); press(); ok (v.inspector.isVisible(), "zones: and opens it");
            for (auto view : { 1, 0 })
            {
                v.setView (view); if (view == 0) tk.setLower (TrackView::mixT); wait (60);
                const int w0 = tk.getWidth(), aw = view == 0 ? tk.grid.getWidth() : tk.arrange.getWidth(), ah = view == 0 ? tk.grid.getHeight() : tk.arrange.getHeight();
                auto now = [&] { return view == 0 ? tk.grid.getBounds() : tk.arrange.getBounds(); };
                const int tab = tk.lowerTab();
                tb.paneL.onClick(); ok (! v.inspector.isVisible() && tk.getWidth() > w0, "zones: LEFT closes"); tb.paneL.onClick(); ok (v.inspector.isVisible() && tk.getWidth() == w0, "zones: LEFT opens");
                tb.paneR.onClick(); ok (! tk.zoneShown() && ! tb.paneR.lit() && ! tk.zoneTab.lit() && now().getWidth() > aw && se.uiSetting ("shelf", 1) == 0, "zones: RIGHT closes, and D4WN remembers"); 
                tb.paneB.onClick(); ok (tk.lowerTab() < 0 && ! tb.paneB.lit() && now().getHeight() > ah, "zones: BOTTOM closes"); if (view == 1) picture (v, "hands-zones-off.png");
                tb.paneB.onClick(); ok (tk.lowerTab() == tab && tb.paneB.lit() && now().getHeight() == ah, "zones: BOTTOM brings the same tab back"); tb.paneR.onClick(); ok (tk.zoneShown() && now().getWidth() == aw, "zones: RIGHT opens");
            }
            {   /* the CONTROL ROOM in the place of the INSTRUMENTS: the picked channel and the MASTER, one of the two sides or none */
                auto& dr = tk.controlRoom(); auto* had = se.selectedTrack(); const auto shape = v.getBounds(); const auto mode = se.mode();
                if (! tk.zoneShown() || tk.deskShown()) tk.showSide (false);
                for (auto view : { 0, 1 })
                {
                    v.setView (view); wait (60);
                    tk.deskTab.onClick(); wait (60); ok (dr.isVisible() && ! tk.zone.isVisible() && tk.deskTab.lit() && ! tk.zoneTab.lit() && se.uiSetting ("controlRoom", 0) == 1, "CONTROL ROOM: in the place of the instruments");
                    tk.zoneTab.onClick(); wait (60); ok (! dr.isVisible() && tk.zone.isVisible() && ! tk.deskTab.lit() && tk.zoneTab.lit(), "CONTROL ROOM: and the instruments in its place");
                    tk.deskTab.onClick(); tk.deskTab.onClick(); wait (60); ok (! dr.isVisible() && ! tk.zone.isVisible() && ! tk.zoneShown() && ! tb.paneR.lit(), "CONTROL ROOM: pressed again, closed");
                    if (view == 1) { tb.paneR.onClick(); wait (60); ok (tk.deskShown() && tb.paneR.lit(), "CONTROL ROOM: the switch at the top brings it back"); tk.showSide (true); }
                }
                tk.showSide (true); wait (60);
                for (auto* t : se.tracks())
                {
                    se.selectTrack (t); wait (80);
                    ok (dr.shown() == t && dr.masterArea().getRight() == dr.getWidth() && dr.channelArea().getRight() < dr.masterArea().getX() && dr.channelArea().getWidth() >= 118, "CONTROL ROOM: " + t->getName() + " on the left, the MASTER at the very right");
                }
                if (auto* t = se.selectedTrack())
                {
                    t->state.setProperty ("d4wnFold", true, nullptr); se.changed(); wait (80); ok (dr.isChannelWhole(), "CONTROL ROOM: a channel folded in the mixer is whole here"); t->state.removeProperty ("d4wnFold", nullptr);
                }
                for (const bool full : { false, true }) for (int h : { 700, 864, 1200 })
                {
                    se.setMode (full ? Session::Mode::pro : Session::Mode::beginner); v.applyMode(); v.setSize (h == 700 ? 1200 : 1580, h); wait (120);
                    ok (dr.overlaps().isEmpty(), "CONTROL ROOM: nothing overlaps, " + String (full ? "PRO " : "BEGINNER ") + String (h) + " " + dr.overlaps());
                    if (h != 1200 || full) { dr.demoMeters(); picture (v, "hands-desk-" + String (full ? "pro-" : "beginner-") + String (h) + ".png"); }
                    if (h == 1200 && full) { ok (dr.foldTest(), "CONTROL ROOM: PRE opens and closes with a click"); v.setView (2); wait (100); ok (v.mixer().foldTest(), "MIX: PRE opens and closes with a click");
                        {   /* a user's report: no way to switch the waves on. On a laptop's screen the word was not there, or a click did nothing */
                            const auto was = v.getBounds(); for (int tall : { 1200, 1000, 900, 860, 820, 780, 740 }) { v.setSize (1440, tall); wait (80); const auto bad = v.mixer().waveTest(); ok (bad.isEmpty(), "MIX: WAVE at 1440 x " + String (tall) + (bad.isEmpty() ? String (" opens and closes") : ": " + bad)); }
                            v.setBounds (was); wait (80);
                        }
                        v.setView (1); wait (60); }
                    ok (! dr.masteringButton() && ! v.mixer().masterShown(), "CONTROL ROOM: one MASTER, no OPEN MASTERING");
                    tk.showSide (false); wait (60); ok (v.mixer().masterShown() && v.mixer().pressMaster().isEmpty(), "MIX under the song: its MASTER again, without OPEN MASTERING");
                    v.setView (2); wait (60); tk.showSide (true); wait (60); ok (v.mixer().masterShown() && v.mixer().masterGate()->isVisible(), "the big MIX: MASTER and OPEN MASTERING"); v.setView (1); wait (60); ok (! v.mixer().masterShown(), "back in TRACK: one MASTER");
                }
                se.setMode (mode); v.applyMode(); v.setBounds (shape); se.selectTrack (had); tk.showSide (false); wait (80); ok (tk.zoneShown() && ! tk.deskShown(), "CONTROL ROOM: the instruments again");
            }
            v.setView (2); ok (! tb.paneL.isEnabled() && ! tb.paneB.isEnabled() && ! tb.paneR.isEnabled(), "zones: MIX is one room"); v.setView (4); ok (tb.paneL.isEnabled() && ! tb.paneB.isEnabled(), "zones: LIVE has the inspector");
            v.setView (1); ok (tb.paneB.isEnabled() && tb.paneR.isEnabled(), "zones: back in TRACK"); tk.setLower (low); se.setUiSetting ("shelf", shelf); wait (60);
            /* the closing itself */
            v.showInspector (false); wait (100);
            ok (! v.inspector.isVisible() && v.track.getWidth() == wide + 250 - MainView::Fold::edge, "inspector: closed, the song gets the room");
            v.setView (2); wait (50); ok (! v.fold.isVisible(), "inspector: no arrow in MIX"); v.setView (1); wait (50);
            press(); ok (v.inspector.isVisible() && v.track.getWidth() == wide, "inspector: open again");
            se.setUiSetting ("inspector", kept);
        }
        picture (v, "hands-end.png");
        /* ---- a microphone: mono, and heard with the speaker */
        ok (TestCard::plugIn (se.engine), "a sound card is there"); wait (400);
        const auto ins = se.audioInputs();
        ok (ins.size() == 3 && ! se.isMonoInput (ins[0]) && se.isMonoInput (ins[1]) && se.isMonoInput (ins[2]), "inputs: the pair and each one on its own (" + ins.joinIntoString (", ") + ")");
        auto* mic = se.addAudioTrack (true); auto* pair = se.addAudioTrack (false);
        ok (se.inputOf (*mic) == ins[1] && se.inputOf (*pair) == ins[0], "a mono and a stereo audio track");
        auto listen = [&] (float& l, float& r) { TestCard::peak (0) = 0; TestCard::peak (1) = 0; wait (350); l = TestCard::peak (0); r = TestCard::peak (1); };
        float l = 0, r = 0;
        TestCard::mic() = 0.3f; wait (300);
        se.selectTrack (mic); v.askInput (*mic); wait (100);      /* + TRACK > MIC: which input is it */
        if (v.newTrack != nullptr)
        {
            float most = 0; for (int k = 0; k < 40; ++k) { wait (30); for (int i = 0; i < v.newTrack->numInputs(); ++i) most = jmax (most, v.newTrack->levelOf (i)); }
            ok (v.newTrack->misfit().isEmpty() && v.newTrack->numInputs() > 0, "+ TRACK: " + String (v.newTrack->numInputs()) + " inputs, loudest " + String (most, 2) + " " + v.newTrack->misfit());
            ok (most > 0.05f, "+ TRACK: the level moves");
            picture (v, "hands-input.png");
            const int last = v.newTrack->numInputs() - 1; const auto want = v.newTrack->inputName (last); v.newTrack->pick (jmax (0, last)); ok (se.inputOf (*se.selectedTrack()) == want, "+ TRACK: a click takes that input");
            v.newTrack->keyPressed (KeyPress (KeyPress::escapeKey)); wait (100); ok (v.newTrack == nullptr, "+ TRACK: Esc closes it");
        }
        se.setInput (*mic, ins[1]); wait (300);
        listen (l, r); ok (l < 0.003f && r < 0.003f, "monitor: off, nothing is heard (" + String (l, 4) + ")");
        v.setView (1); wait (100);
        const int mr = se.tracks().indexOf (mic);
        click (arr, arr.headerButton (mr, 3).getCentre()); wait (500);
        listen (l, r); ok (l > 0.05f && std::abs (l - r) < 0.03f * l, "monitor: the speaker is on, you hear yourself in the middle (" + String (l, 3) + " / " + String (r, 3) + ")");
        {   /* VOICE DUCK: Line 1 is the voice, on a track you hear it through; the music here is the synth on Line 2, on a track of its own */
            const int depth = VoiceDuck::depth(); const auto was = VoiceDuck::wantedMic(); se.duck->setDepth (16); se.duck->setMic ("Line 1");
            const float voice = l;
            TestCard::mic() = 0.0f; se.setVoiceDuck (true); wait (900);
            ok (v.top.duckBtn.lit() && ! VoiceDuck::down && VoiceDuck::target == 0.0f, "VOICE DUCK: on, and nobody talks (" + se.duck->mics().joinIntoString (", ") + ")");
            auto* fader = mic->getVolumePlugin(); te::VolumeAndPanPlugin* other = nullptr; for (auto* t : se.tracks()) if (t != mic && ! Session::isReturnTrack (*t)) other = t->getVolumePlugin();
            ok (se.isVoiceTrack (*mic) && fader->d4wnSpared && other != nullptr && ! other->d4wnSpared && ! VoiceDuck::down, "VOICE DUCK: the track with the voice is spared, the others are not");
            TestCard::mic() = 0.3f; wait (600); listen (l, r);
            ok (VoiceDuck::down && std::abs (l - voice) < 0.05f * voice, "VOICE DUCK: your voice stays up (" + String (l, 3) + ", before " + String (voice, 3) + ")"); picture (v, "hands-duck.png");
            /* the same sound, as if it were music */
            fader->d4wnSpared = false; { const auto t0 = Time::getMillisecondCounter(); while (Time::getMillisecondCounter() - t0 < 700) { fader->d4wnSpared = false; wait (5); } }
            TestCard::peak (0) = 0; { const auto t0 = Time::getMillisecondCounter(); while (Time::getMillisecondCounter() - t0 < 60) { fader->d4wnSpared = false; Thread::sleep (1); } } const float low = TestCard::peak (0);
            ok (std::abs (Decibels::gainToDecibels (low / voice) + 16.0f) < 1.0f, "VOICE DUCK: a track that is not spared goes 16 dB down (" + String (Decibels::gainToDecibels (low / voice), 1) + ")");
            TestCard::mic() = 0.0f; wait (1000); ok (! VoiceDuck::down, "VOICE DUCK: silence, it lets go");
            se.duck->setMic ("Line 2"); TestCard::mic() = 0.3f; wait (3200); listen (l, r);
            ok (! se.isVoiceTrack (*mic) && ! VoiceDuck::down && std::abs (l - voice) < 0.05f * voice, "VOICE DUCK: another input is not the microphone, and the way back ends where it was");
            se.duck->setMic (was); se.duck->setDepth (depth); se.setVoiceDuck (false); wait (300); listen (l, r);
            const auto shapeWas = v.getBounds(); String seenAt; for (int w : { 1100, 1200, 1280, 1366, 1440, 1536, 1920 }) { v.setSize (w, 864); wait (30); if (v.top.duckBtn.isVisible()) seenAt << w << " "; }
            std::printf ("hands: DUCK has its place at %s\n", seenAt.toRawUTF8()); v.setSize (1580, 900); wait (150);      /* (on a narrow window it is in REC's menu) */
            ok (v.top.duckBtn.isVisible() && ! v.top.duckBtn.lit() && VoiceDuck::target == 0.0f && other->d4wnSpared && std::abs (l - voice) < 0.05f * voice, "VOICE DUCK: off, as before (" + String (l, 3) + ")");
            {   /* its button stays, in its place, whatever else comes and goes; one click and it is on again with the same microphone */
                const auto at = v.top.duckBtn.getBounds(); picture (v, "hands-duck-off.png"); ok ((v.top.chipMask() & 1) == 0, "VOICE DUCK: off, and its button is not lit");
                const bool q = se.autoQuantize(); if (! q) v.top.autoQ.onClick(); wait (120); ok (v.top.duckBtn.getBounds() == at && v.top.autoQ.isVisible(), "VOICE DUCK: AUTO Q does not push it away"); if (! q) v.top.autoQ.onClick();
                se.duck->setMic ("Line 1"); v.top.duckBtn.onClick(); wait (150); ok (v.top.duckBtn.lit() && v.top.duckBtn.getBounds() == at && se.duck->mic() == "Line 1" && VoiceDuck::depth() == depth, "VOICE DUCK: one click, on again as it was");
                v.top.duckBtn.onClick(); wait (150); ok (v.top.duckBtn.isVisible() && ! v.top.duckBtn.lit(), "VOICE DUCK: and off, it stays"); se.duck->setMic (was);
                VoiceDuck::keep (false); wait (150); ok (! v.top.duckBtn.isVisible(), "VOICE DUCK: taken out of the bar"); VoiceDuck::keep (true); v.setBounds (shapeWas); wait (100);
            }
        }
        ok (! se.isArmed (*mic), "monitor: and nothing records");
        picture (v, "hands-monitor.png");
        se.togglePlay(); wait (500); listen (l, r); ok (l > 0.05f, "monitor: while the song plays too"); se.togglePlay(); wait (300);
        se.setArmed (*mic, true); wait (300); se.setArmed (*mic, false); wait (400);
        listen (l, r); ok (l > 0.05f, "monitor: R on and off leaves it on");
        se.setInput (*mic, ins[2]); wait (500); listen (l, r); ok (l < 0.003f, "monitor: the other input is silent, the old one is gone (" + String (l, 4) + ")");
        se.setInput (*mic, ins[1]); wait (500); listen (l, r); ok (l > 0.05f, "monitor: back again");
        se.setMonitor (*mic, Session::monitorArmed); wait (400); listen (l, r); ok (l < 0.003f, "monitor: off again");
        se.setArmed (*mic, true); wait (500); listen (l, r); ok (l > 0.05f, "monitor: R alone still lets you hear it");
        se.setMonitor (*mic, Session::monitorNever); wait (400); listen (l, r); ok (l < 0.003f, "monitor: never, not even with R");
        se.setArmed (*mic, false); se.setMonitor (*mic, Session::monitorArmed); wait (300);
        /* STIMMBRUCH on the microphone: whoever hears himself is LIVE, played back and in a file it is STUDIO */
        {
            se.addEffect (*mic, Session::voiceTuneDesc()); wait (500);
            VoiceTunePlugin* tuner = nullptr; for (auto* p : mic->pluginList.getPlugins()) if (auto* x = dynamic_cast<VoiceTunePlugin*> (p)) tuner = x;
            ok (tuner != nullptr && ! tuner->isLiveNow(), "voice on a microphone: STUDIO while nobody listens");
            if (tuner != nullptr)
            {
                se.setMonitor (*mic, Session::monitorOn); wait (600); listen (l, r);
                ok (tuner->isLiveNow() && tuner->getLatencySeconds() < 0.002, "voice: the speaker makes it LIVE (" + String (tuner->getLatencySeconds() * 1000.0, 2) + " ms)");
                { openPluginWindow (*tuner); wait (500); const bool hit = voiceClick (v, "STUDIO"); wait (400);
                  ok (hit && ! tuner->getLive() && tuner->isLiveNow(), "voice: STUDIO clicked while you hear yourself, LIVE stays and the panel says why");
                  if (auto to = SystemStats::getEnvironmentVariable ("D4WN_VOICESHOT", {}); to.isNotEmpty()) { const auto img = v.createComponentSnapshot (v.getLocalBounds(), true, 1.0f); FileOutputStream os { File (to) }; if (os.openedOk()) { os.setPosition (0); os.truncate(); PNGImageFormat().writeImageToStream (img, os); } } }
                ok (l > 0.02f, "voice: and you hear yourself through it (" + String (l, 3) + ")");
                { te::Edit::ScopedRenderStatus rs (*se.edit, false); ok (! tuner->wantsLive(), "voice: a file gets STUDIO, speaker or not"); }
                se.togglePlay(); wait (500); se.setMonitor (*mic, Session::monitorArmed); wait (600);
                ok (! tuner->isLiveNow(), "voice: the speaker off while the song plays, STUDIO again");
                se.togglePlay(); wait (300);
                se.setArmed (*mic, true); wait (600); ok (tuner->isLiveNow(), "voice: R makes it LIVE");
                se.setMonitor (*mic, Session::monitorNever); wait (600); ok (! tuner->isLiveNow(), "voice: never heard, so no LIVE");
                se.setMonitor (*mic, Session::monitorArmed); wait (300);
                tuner->deleteFromParent(); wait (300);
            }
        }
        /* and what is recorded is one mono file */
        if (! se.isArmed (*mic)) { se.setArmed (*mic, true); wait (300); }
        const int had = mic->getClips().size();
        se.edit->getTransport().looping = false; se.edit->getTransport().setPosition ({}); se.toggleRecord(); wait (3200); se.toggleRecord(); wait (1500); if (se.edit->getTransport().isPlaying()) se.togglePlay(); wait (300);
        ok (mic->getClips().size() == had + 1 && pair->getClips().isEmpty(), "record: one take on the armed track (" + String (mic->getClips().size() - had) + ")");
        if (mic->getClips().size() > had)
            if (auto* w = dynamic_cast<te::WaveAudioClip*> (mic->getClips().getLast())) ok (te::AudioFile (se.engine, w->getCurrentSourceFile()).getNumChannels() == 1, "record: a mono file");
        /* ---- the wave is there while it is recorded, where the clip will lie, and once round the LOOP */
        {
            using livewave::parts;
            auto one = parts (1.0, 2.0, false, 0, 4), before = parts (1.0, 2.0, true, 0, 4), round = parts (1.0, 4.0, true, 0, 4), third = parts (1.0, 9.5, true, 0, 4);
            ok (one.size() == 1 && before.size() == 1 && std::abs (before[0].song - 1.0) < 1e-9, "live wave: inside the LOOP it is one piece");
            ok (round.size() == 2 && std::abs (round[1].song) < 1e-9 && std::abs (round[1].at - 3.0) < 1e-9 && std::abs (round[1].len - 1.0) < 1e-9 && round[0].old && std::abs (round[0].song - 1.0) < 1e-9 && std::abs (round[0].at) < 1e-9, "live wave: second round from the left, the first still there to its right");
            ok (third.size() == 2 && std::abs (third[1].at - 7.0) < 1e-9 && std::abs (third[1].len - 2.5) < 1e-9 && std::abs (third[0].at - 5.5) < 1e-9 && std::abs (third[0].len - 1.5) < 1e-9, "live wave: third round over the second");
            auto lead = parts (0.0, 5.0, true, 0, 4, 4.0), head = parts (0.0, 5.0, true, 0, 4, 0.0, 0.6);
            ok (lead.size() == 1 && ! lead[0].old && std::abs (lead[0].len - 1.0) < 1e-9, "live wave: the silence before REC is no round");
            ok (head.size() == 2 && std::abs (head[1].len - 0.6) < 1e-9 && std::abs (head[0].song - 0.6) < 1e-9, "live wave: never ahead of the playhead");
            auto& tr = se.edit->getTransport(); auto& ts = se.edit->tempoSequence;
            for (auto* c : mic->getClips()) c->removeFromParent();
            v.setView (1); arr.scrollBeats = 0; arr.pxPerBeat = 60.0f; TestCard::mic() = 0.0f;
            tr.looping = false; tr.setPosition ({}); se.selectTrack (mic); se.toggleRecord(); wait (900);
            TestCard::mic() = 0.5f; wait (500);
            for (int k = 0; k < 24; ++k) { TestCard::mic() = 0.12f + 0.75f * std::abs (std::sin ((float) k * 0.9f)); wait (45); }
            double onset = -1, from = -1, peak = 0;
            {
                const auto take = livewave::of (*se.edit, mic->itemID);
                ok ((bool) take && ! livewave::of (*se.edit, pair->itemID), "live wave: on the track that records, on no other");
                if (take)
                {
                    from = take.from;
                    std::vector<livewave::Wave::MinMax> c; take.wave->columns (0, 0, 1300, 0.002, c);
                    for (size_t k = 0; k < c.size(); ++k) { if (onset < 0 && c[k].hi > 0.1f) onset = (double) k * 0.002; if (onset >= 0 && k * 0.002 < onset + 0.3) peak = jmax (peak, (double) c[k].hi); }
                    std::vector<livewave::Wave::MinMax> d; take.wave->columns (0, 0, 3, 1.0, d);
                    ok (d[1].hi > 0.4f, "live wave: seen from far away too");
                    const double now = tr.getPosition().inSeconds(), end = take.from + take.wave->seconds();
                    ok (end > now - 0.25 && end < now + 0.05, "live wave: it ends at the playhead (" + String ((now - end) * 1000.0, 0) + " ms behind)");
                    ok (take.wave->channels() == 1, "live wave: mono is one wave");
                }
                ok (onset > 0.5 && std::abs (peak - 0.5) < 0.02, "live wave: silence, then the voice, at its real height (" + String (onset, 3) + " s, " + String (peak, 3) + ")");
                picture (v, "hands-livewave.png");
                v.setView (0); wait (250); { auto& bg = v.track.grid; bg.ensure(); bg.scrollY = jmax (0, bg.contentH - bg.viewH()); bg.layerDirty = true; bg.repaint(); wait (300); } picture (v, "hands-livewave-beat.png"); if (args.contains ("handpics")) { for (int k = 0; k < 6; ++k) { wait (200); v.track.grid.layerDirty = true; } picture (v, "hands-beat-waves.png"); } v.setView (1);
            }
            se.toggleRecord(); wait (1200); if (tr.isPlaying()) se.togglePlay(); wait (300);
            ok (! livewave::of (*se.edit, mic->itemID), "live wave: gone when the recording ends");
            if (auto* w = dynamic_cast<te::WaveAudioClip*> (mic->getClips().getLast()))
            {
                AudioFormatManager fm; fm.registerBasicFormats();
                std::unique_ptr<AudioFormatReader> r2 (fm.createReaderFor (w->getCurrentSourceFile()));
                double real = -1;
                if (r2 != nullptr) { AudioBuffer<float> b (1, (int) jmin ((int64) 200000, r2->lengthInSamples)); r2->read (&b, 0, b.getNumSamples(), 0, true, false); for (int k = 0; k < b.getNumSamples() && real < 0; ++k) if (b.getSample (0, k) > 0.1f) real = k / r2->sampleRate; }
                ok (real > 0 && std::abs (real - onset) < 0.004, "live wave: the file says the same (" + String (real, 3) + " s)");
                const double lies = w->getPosition().getStart().inSeconds() - w->getPosition().getOffset().inSeconds();
                ok (std::abs (lies - from) < 0.004, "live wave: and the clip lies where the wave was (" + String (lies, 3) + " / " + String (from, 3) + ")");
                picture (v, "hands-livewave-after.png");
            }
            else ok (false, "live wave: a clip came out of it");
            for (auto* c : mic->getClips()) c->removeFromParent();
            tr.setLoopRange (ts.toTime (te::BeatRange (te::BeatPosition::fromBeats (0), te::BeatDuration::fromBeats (4)))); tr.looping = true; tr.setPosition ({});
            const double loop = tr.getLoopRange().getLength().inSeconds();
            se.toggleRecord();
            for (int k = 0; k < roundToInt (loop * 1.4 * 1000.0 / 45.0); ++k) { TestCard::mic() = 0.12f + 0.75f * std::abs (std::sin ((float) k * 0.23f)); wait (45); }
            {
                const auto take = livewave::of (*se.edit, mic->itemID); const auto lr = tr.getLoopRange();
                ok (take && take.from + take.wave->seconds() > lr.getEnd().inSeconds() + 0.1 && take.wave->lead() < 0.01 && parts (take.from, take.wave->seconds(), true, lr.getStart().inSeconds(), lr.getEnd().inSeconds(), 0.0).size() == 2, "live wave: the LOOP came round, one recording that goes on in MERGE, the round before is still there");
                picture (v, "hands-livewave-loop.png");
            }
            se.toggleRecord(); wait (1200); if (tr.isPlaying()) se.togglePlay(); wait (300);
            const int mode = se.recMode(); se.setRecMode (Session::recStacked);
            while (! mic->getClips().isEmpty()) mic->getClips().getLast()->removeFromParent();
            tr.setPosition ({}); se.toggleRecord();
            for (int k = 0; k < roundToInt (loop * 1.4 * 1000.0 / 45.0); ++k) { TestCard::mic() = 0.12f + 0.75f * std::abs (std::sin ((float) k * 0.23f)); wait (45); }
            {
                const auto take = livewave::of (*se.edit, mic->itemID); const auto lr = tr.getLoopRange();
                ok (take && parts (take.from, take.wave->seconds(), true, lr.getStart().inSeconds(), lr.getEnd().inSeconds(), take.wave->lead()).size() == 2, "live wave: STACKED, the round before is still there");
                picture (v, "hands-livewave-stacked.png");
            }
            se.toggleRecord(); wait (1200); if (tr.isPlaying()) se.togglePlay(); se.setRecMode (mode); tr.looping = false; wait (300);
        }
        {   /* PLAY pauses, STOP goes back: each its own answer */
            auto& tr = se.edit->getTransport(); se.setArmed (*mic, false);
            const int sm = se.onStopMode(), pm = se.onPlayMode(); tr.looping = false;
            auto at = [&] { return tr.getPosition().inSeconds(); }; auto from = [&] (double x) { tr.setPosition (te::TimePosition::fromSeconds (x)); wait (30); };
            se.setOnStopMode (0); se.setOnPlayMode (2);
            from (1.0); se.togglePlay(); wait (500); se.togglePlay(); wait (60);
            const double paused = at();
            ok (! tr.isPlaying() && paused > 1.3 && paused < 1.8, "play: pauses where it is (" + String (paused, 2) + ")");
            se.togglePlay(); wait (300); se.togglePlay(); wait (60); ok (at() > paused + 0.2, "play: and goes on from there");
            se.stop(); wait (30); ok (at() < 0.01, "play: STOP after it goes to the start");
            from (1.0); se.togglePlay(); wait (300); se.stop(); wait (30); ok (at() < 0.01, "play: STOP while it plays too");
            se.setOnStopMode (1); from (1.0); se.togglePlay(); wait (300); se.togglePlay(); se.stop(); wait (30);
            ok (std::abs (at() - 1.0) < 0.05, "play: or back to where PLAY began"); se.stop(); wait (30); ok (at() < 0.01, "play: STOP once more, the start");
            se.setOnStopMode (0); se.setOnPlayMode (-1); from (1.0); se.togglePlay(); wait (300); se.togglePlay(); wait (30);
            ok (at() < 0.01, "play: as it always was, PLAY does what STOP does");
            se.setOnStopMode (sm); se.setOnPlayMode (pm);
        }
        {   /* the playhead in the hand: from far to the right all the way to 0, in one go */
            auto& tr = se.edit->getTransport(); auto& a = v.arrangement(); const int sm = se.onStopMode(); const bool snap = se.snapOn(); se.setSnap (true); se.setGrid (1.0);
            auto at = [&] { return se.beatsNow(); };
            auto to = [&] (double b) { tr.setPosition (se.edit->tempoSequence.toTime (te::BeatPosition::fromBeats (b))); wait (30); };
            auto hold = [&] (auto& c, Point<float> from, Point<float> p, auto done) { int ms = 0; while (ms < 9000 && ! done()) { c.mouseDrag (ev (c, p, from)); wait (16); ms += 16; } return ms; };
            v.setView (1); wait (200); a.pxPerBeat = 30.0f; a.scrollBeats = 200.0; a.scrollY = 0; a.syncBars(); to (210); a.repaint(); wait (60);
            const float y = (float) a.barW() + 6.0f;
            Point<float> g (a.headPlace(), y), left ((float) a.headerW - 30.0f, y);
            ok (a.onHead (g), "playhead: its grip in the ruler can be taken");
            a.mouseDown (ev (a, g, g)); a.mouseDrag (ev (a, g.translated (-90, 0), g)); ok (std::abs (at() - 207) < 0.01, "playhead: three beats to the left (" + String (at(), 2) + ")");
            int ms = hold (a, g, left, [&] { return a.viewLeft() <= 0.0 && at() < 0.001; });
            a.mouseUp (ev (a, left, g)); wait (30);
            ok (a.viewLeft() == 0.0 && at() < 0.001, "playhead: held at the edge it goes all the way to 0 (" + String (ms) + " ms)");
            /* and to the right */
            g = { a.headPlace(), y }; const Point<float> right ((float) a.getWidth() - 4.0f, y);
            a.mouseDown (ev (a, g, g)); hold (a, g, right, [&] { return a.viewLeft() > 20.0; }); a.mouseUp (ev (a, right, g)); wait (30);
            ok (a.viewLeft() > 20.0 && at() > a.viewLeft() + 10, "playhead: at the right edge the song goes on");
            /* its line under the tracks, a clip below it: the line moves, a click means the clip, its edge stays the edge */
            auto* t = se.addTrack (nullptr); auto* c = se.addClip (*t, te::BeatPosition::fromBeats (4), te::BeatDuration::fromBeats (8)); a.scrollBeats = 0; a.scrollY = 1000000; a.syncBars(); wait (200);
            const int row = se.tracks().indexOf (t); to (8); se.selectOnly (nullptr);
            auto rowY = [&] { return (float) a.rowOf (row).getCentreY(); };
            if (ok (rowY() < (float) a.getHeight() && rowY() > (float) a.rulerH(), "playhead: a track in sight"))
            {
                g = { a.headPlace(), rowY() }; ok (a.onHead (g), "playhead: its line over a clip can be taken");
                click (a, g); ok (se.selectedClips().contains (c) && std::abs (at() - 8) < 0.01, "playhead: only a click means the clip under it");
                drag (a, g, g.translated (60, 0)); ok (std::abs (at() - 10) < 0.01 && std::abs (c->getStartBeat().inBeats() - 4) < 0.01, "playhead: dragged, the clip stays");
                to (4); ok (! a.onHead ({ a.headPlace() + 2.0f, rowY() }), "playhead: a clip's edge under it wins");
            }
            t->edit.deleteTrack (t); a.scrollY = 0; a.syncBars(); wait (50);
            /* pulled down: zooms in around it, up: out. It stands still on the screen, whatever the hand does sideways */
            struct Zoom { float worst = 0, step = 1; int n = 0; };
            auto pull = [&] (auto& c, Point<float> from, Point<float> p, auto width) {
                Zoom z; const float x = c.headPlace(); float was = width();
                for (int i = 0; i < 45; ++i) { c.mouseDrag (ev (c, p + Point<float> ((float) (i % 3 - 1) * 5.0f, 0), from)); wait (16); const float w = width(); z.worst = jmax (z.worst, std::abs (c.headPlace() - x)); z.step = jmax (z.step, w / was, was / w); z.n += w != was; was = w; }
                return z; };
            auto tell = [] (const Zoom& z) { return " (" + String (z.n) + " steps, the biggest " + String (z.step, 2) + ", off by " + String (z.worst, 2) + " px)"; };
            a.pxPerBeat = 30; a.scrollBeats = 40; a.syncBars(); to (48); wait (60); g = { a.headPlace(), y }; const double held0 = at();
            auto aw = [&] { return a.pxPerBeat; };
            a.mouseDown (ev (a, g, g));
            auto z = pull (a, g, g.translated (0, 120), aw);
            ok (a.pxPerBeat > 115 && a.pxPerBeat < 140 && z.worst <= 1.0f && std::abs (at() - held0) < 0.001, "playhead: pulled down it zooms in, the playhead stands" + tell (z));
            ok (z.n >= 6 && z.step < 1.6f, "playhead: softly, in small steps" + tell (z));
            picture (v, "hands-playhead-zoom.png");
            z = pull (a, g, g.translated (0, -60), aw);
            ok (a.pxPerBeat > 13 && a.pxPerBeat < 17 && z.worst <= 1.0f && std::abs (at() - held0) < 0.001, "playhead: pulled up it zooms out" + tell (z));
            z = pull (a, g, g.translated (0, 0), aw); ok (std::abs (a.pxPerBeat - 30) < 0.5f && std::abs (a.scrollBeats - 40) < 0.1, "playhead: and back where it was");
            /* the same hold goes on sideways: now it moves */
            for (int i = 1; i <= 24; ++i) { a.mouseDrag (ev (a, g.translated ((float) i * 5.0f, 0), g)); wait (5); }
            ok (at() > held0 + 2 && at() < held0 + 4.5 && std::abs (a.pxPerBeat - 30) < 0.5f, "playhead: then sideways it moves on (" + String (at() - held0, 2) + ")");
            a.mouseUp (ev (a, g.translated (120, 0), g)); wait (30);
            /* near the start: the view ends at 0, nothing jumps; down on the line over the tracks too */
            a.scrollBeats = 0; a.syncBars(); to (2); g = { a.headPlace(), y }; a.mouseDown (ev (a, g, g)); pull (a, g, g.translated (0, -80), aw); ok (a.viewLeft() == 0.0 && std::abs (at() - 2) < 0.001, "playhead: zoomed out at the start, still 0 on the left");
            a.mouseUp (ev (a, g.translated (0, -80), g)); wait (30); ok (std::abs (at() - 2) < 0.001, "playhead: let go, it is where it was"); a.pxPerBeat = 30;
            /* while the song plays */
            to (20); a.scrollBeats = 10; a.syncBars(); se.togglePlay(); wait (300); g = { a.headPlace(), y }; a.mouseDown (ev (a, g, g)); pull (a, g, g.translated (0, 80), aw);
            { const double b0 = at(); const float x = a.headPlace(); ok (tr.isPlaying() && a.pxPerBeat > 70 && b0 > 20.5 && b0 < 25 && x > (float) a.headerW && x < (float) a.getWidth(), "playhead: zooms while it plays, the song goes on (" + String (b0, 2) + ")"); a.mouseUp (ev (a, g.translated (0, 80), g)); wait (60); ok (at() >= b0 && at() < b0 + 1, "playhead: and it does not jump when you let go"); }
            se.togglePlay(); wait (60); a.pxPerBeat = 30; a.scrollBeats = 0;
            /* while the song plays: put down where you let go */
            to (2); se.togglePlay(); wait (300); g = { a.headPlace(), y };
            a.mouseDown (ev (a, g, g)); a.mouseDrag (ev (a, g.translated (300, 0), g)); wait (100); const double going = at(); a.mouseDrag (ev (a, g.translated (300, 0), g)); a.mouseUp (ev (a, g.translated (300, 0), g)); wait (60);
            ok (going < 5 && at() > 11 && at() < 15 && tr.isPlaying(), "playhead: while it plays it jumps when you let go (" + String (going, 2) + " > " + String (at(), 2) + ")"); se.togglePlay(); wait (60);
            /* BEAT */
            v.setView (0); wait (300); auto& bg = v.beatGrid(); to (0); wait (60);
            bg.px = 40; bg.scroll = 100; bg.layerDirty = true; to (108); wait (100);
            g = { bg.headPlace(), y }; ok (bg.onPlayhead (g), "playhead: in BEAT its grip can be taken");
            const Point<float> bl ((float) bg.headW - 30.0f, y);
            bg.mouseDown (ev (bg, g, g)); ms = hold (bg, g, bl, [&] { return bg.scroll <= 0.0 && at() < 0.001; }); bg.mouseUp (ev (bg, bl, g)); wait (30);
            ok (bg.scroll == 0.0 && at() < 0.001, "playhead: in BEAT too it goes all the way to 0 (" + String (ms) + " ms)");
            bg.scroll = 40; bg.px = 40; to (46); wait (60); g = { bg.headPlace(), y }; bg.mouseDown (ev (bg, g, g));
            z = pull (bg, g, g.translated (0, 90), [&] { return bg.px; }); ok (bg.px > 105 && bg.px < 130 && z.worst <= 1.0f && z.step < 1.6f && std::abs (at() - 46) < 0.001, "playhead: in BEAT it zooms too" + tell (z));
            pull (bg, g, g.translated (0, 0), [&] { return bg.px; }); bg.mouseUp (ev (bg, g, g)); ok (std::abs (bg.px - 40) < 0.5f && std::abs (at() - 46) < 0.001, "playhead: and out again"); bg.scroll = 0; to (0); wait (60);
            picture (v, "hands-playhead-beat.png"); v.setView (1); to (8); wait (200); picture (v, "hands-playhead.png");
            se.setSnap (snap); se.setOnStopMode (sm);
        }
        se.setArmed (*mic, false); TestCard::mic() = 0.0f;
        std::printf (fails == 0 ? "hands: all good\n" : "hands: %d FAILED\n", fails);
        return fails;
    }
};
inline int testPanelSwap (MainView& v, const StringArray& args)
{
    Array<PluginDescription> all; for (auto& x : args) if (x.startsWith ("plugins=")) for (auto& f : File (File::getCurrentWorkingDirectory().getChildFile (x.substring (8))).findChildFiles (File::findFilesAndDirectories, false, "*.vst3")) all.addArray (v.session.scanPluginFiles ({ f }));
    if (all.size() < 2) { std::printf ("panelswap: FAIL two plugins are needed\n"); return 1; }
    return TakesTest { v, args }.panelSwap (all);
}
inline int testHands (MainView& v, const StringArray& args) { return TakesTest { v, args }.run(); }
