/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
#include "../ChordModePlugin.h"
#include "FourAmView.h"
#include "Views.h"
#include "../Po16.h"
#include "InstrumentIcons.h"
#include "LaneEdit.h"
#include "SampleBrowser.h"
#include "FinishWindow.h"
#include "ExternalMenus.h"

void openPluginWindow (te::Plugin& p)
{
    if (floatFrontHook() && floatFrontHook() (p)) return;      /* (it has one panel only) */
    /* inside D4WN when the setting says so and someone docks it (the lower zone); else its own window */
    if (auto* fa = dynamic_cast<FourAmPlugin*> (&p))
    {   /* 4AM: docked down below if it can be, else its panel in a window of its own */
        if (pluginDock() && pluginDock() (p)) return;
        if (floatPluginHook()) { floatPluginHook() (&p); return; }   /* (the MIX room) a window that goes with its plugin */
        DialogWindow::LaunchOptions o;
        auto v = std::make_unique<FourAmView> (*fa);
        v->setSize (1200, 480);
        o.content.setOwned (v.release());
        o.dialogTitle = "4AM";
        o.dialogBackgroundColour = Colours::black;
        o.resizable = true;
        o.useNativeTitleBar = true;
        o.launchAsync();
        return;
    }
    if (dynamic_cast<VoiceTunePlugin*> (&p) != nullptr || dynamic_cast<NoteFxPlugin*> (&p) != nullptr || dynamic_cast<te::InsertPlugin*> (&p) != nullptr)
    {
        if (pluginDock() && pluginDock() (p)) return;
        if (floatPluginHook()) floatPluginHook() (&p);
        return;
    }
    if (dynamic_cast<KitPlugin*> (&p) != nullptr) { if (pluginDock()) pluginDock() (p); return; }   /* the KIT's panel lives in the lower zone */
    if (pluginsDocked() && pluginDock() && pluginDock() (p)) return;
    p.showWindowExplicitly();
}

te::Plugin* instrumentOf (te::AudioTrack& t)
{
    for (auto* p : t.pluginList)
        if (p->isSynth() || dynamic_cast<te::SamplerPlugin*> (p) != nullptr) return p;
    return nullptr;
}

te::Plugin* soundOf (te::AudioTrack& t)
{
    for (auto* p : t.pluginList) if (dynamic_cast<KitPlugin*> (p) != nullptr) return p;
    if (auto* p = instrumentOf (t)) return p;
    for (auto* p : t.pluginList) if (dynamic_cast<te::InsertPlugin*> (p) != nullptr) return p;
    return nullptr;
}

/* an instrument just added from the list or dropped in: its panel opens at once, so you see and hear what you picked */
void openNew (te::AudioTrack* t)
{
    if (t == nullptr || ! openNewInstrument()) return;
    te::Track::Ptr keep (t);
    MessageManager::callAsync ([keep] {   /* after the plugin is up */
        auto* at = dynamic_cast<te::AudioTrack*> (keep.get());
        if (at == nullptr) return;
        te::Plugin* p = nullptr;
        for (auto* q : at->pluginList) if (dynamic_cast<KitPlugin*> (q) != nullptr) { p = q; break; }
        if (p == nullptr) p = instrumentOf (*at);
        if (p != nullptr) openPluginWindow (*p);
    });
}

void openNew (te::Plugin* p)
{
    if (p == nullptr || ! openNewInstrument()) return;
    te::Plugin::Ptr keep (p);
    MessageManager::callAsync ([keep] {
        if (keep->getOwnerTrack() == nullptr) return;      /* (undone already) */
        if (auto* x = dynamic_cast<te::ExternalPlugin*> (keep.get()); x != nullptr && x->getAudioPluginInstance() == nullptr) return;
        openPluginWindow (*keep);
    });
}

static double beatOf (te::Edit& e, te::TimePosition t) { return e.tempoSequence.toBeats (t).inBeats(); }

/* =============================================================================== Arrange === */
static Array<Arrange*>& allArranges() { static Array<Arrange*> a; return a; }

void Arrange::fitShown()
{
    for (auto* a : allArranges()) if (a->isShowing()) a->fitSong();
}

void Arrange::fitSong()
{
    double end = 0;
    for (auto* t : s.tracks())
        for (auto* c : t->getClips())
            end = jmax (end, beatOf (*s.edit, c->getPosition().getEnd()));
    if (end <= 0) end = 64.0;                     /* an empty song: 16 bars */
    end = bars::ceilTo (*s.edit, end);            /* to the end of its last bar */
    const float w = (float) jmax (100, getWidth() - headerW - 24);
    pxPerBeat = jlimit (minPx, 160.0f, w / (float) end);
    scrollBeats = 0;
    scrollY = 0;
    s.say ("FULL: the whole song");
    repaint();
}

Arrange::Arrange (Session& se, Host& h) : s (se), host (h)
{
    allArranges().add (this);
    setWantsKeyboardFocus (true);
    setupBars();
    s.addChangeListener (this);
    screen.frame = [this] (double dt) { frame (dt); };
    s.beforeSongChange.push_back ([this] { watched.removeListener (this); watched = {}; reel.clear(); thumbs.clear(); fresh.clear(); clock.playing = false; follower.rest(); });
    startTimerHz (30);
}

Arrange::~Arrange() { watched.removeListener (this); allArranges().removeFirstMatchingValue (this); s.removeChangeListener (this); }

int Arrange::rowAt (int y) const
{
    if (y < rulerH()) return -1;
    const int n = s.tracks().size();
    if (geo) { for (int i = 0; i < (int) geo->rows.size(); ++i) if (y < geo->rows[(size_t) i].bottom) return i; return n; }
    int top = rulerH() - scrollY;
    for (int i = 0; i < n; ++i)
    {
        { const int hh = shownHeads (i) * groupH; if (y < top + hh) return -1; top += hh; }   /* group header rows */
        if (hidden (i)) continue;
        const int h = rowH (i) + laneH (i) + takeH (i);
        if (y < top + h) return i;
        top += h;
    }
    return n + (y - top) / rowH (n);
}

std::vector<std::vector<te::Clip*>> Arrange::takeLanes (int i) const
{
    std::vector<std::vector<te::Clip*>> lanes;
    auto* t = s.tracks()[i];
    if (t == nullptr || compact || geo || hidden (i) || ! (bool) t->state.getProperty ("d4wnTakes", false)) return lanes;
    Array<te::Clip*> cs;
    for (auto* c : t->getClips()) cs.add (c);
    std::sort (cs.begin(), cs.end(), [] (te::Clip* a, te::Clip* b) { return a->getPosition().getStart() < b->getPosition().getStart(); });
    /* a clip keeps the lane of its take (cut pieces too); new clips take the first free lane */
    std::vector<te::TimePosition> ends;
    for (auto* c : cs)
    {
        size_t l = 0;
        if (c->state.hasProperty ("d4wnTake")) l = (size_t) jmax (0, (int) c->state["d4wnTake"]);
        else while (l < ends.size() && ends[l] > c->getPosition().getStart() + te::TimeDuration::fromSeconds (1.0e-4)) ++l;
        while (lanes.size() <= l) { lanes.push_back ({}); ends.push_back ({}); }
        ends[l] = jmax (ends[l], c->getPosition().getEnd());
        lanes[l].push_back (c);
    }
    lanes.erase (std::remove_if (lanes.begin(), lanes.end(), [] (auto& v) { return v.empty(); }), lanes.end());
    return lanes;
}

int Arrange::takeH (int i) const
{
    if (known (i)) return rowsNow->take[(size_t) i];
    auto* t = s.tracks()[i];
    if (t == nullptr || compact || geo || hidden (i) || ! (bool) t->state.getProperty ("d4wnTakes", false)) return 0;
    return jmax (1, (int) takeLanes (i).size()) * takeRowH + 4;
}

te::Clip* Arrange::takeAt (Point<int> p) const
{
    auto ts = s.tracks();
    for (int i = 0; i < ts.size(); ++i)
    {
        auto a = takeArea (i);
        if (a.isEmpty() || ! a.contains (p)) continue;
        auto lanes = takeLanes (i);
        const int l = (p.y - a.getY() - 2) / takeRowH;
        if (! isPositiveAndBelow (l, (int) lanes.size())) return nullptr;
        for (auto* c : lanes[(size_t) l])
        {
            auto range = c->getEditTimeRange();
            if (p.x >= beatToX (beatOf (*s.edit, range.getStart())) && p.x <= beatToX (beatOf (*s.edit, range.getEnd()))) return c;
        }
    }
    return nullptr;
}

te::Clip* Arrange::takeOfHead (Point<int> p, bool* onX) const
{
    if (p.x >= headerW) return nullptr;
    for (int i = 0; i < s.tracks().size(); ++i)
    {
        auto a = takeArea (i);
        if (a.isEmpty() || p.y < a.getY() || p.y >= a.getBottom()) continue;
        auto lanes = takeLanes (i);
        const int l = (p.y - a.getY() - 2) / takeRowH;
        if (! isPositiveAndBelow (l, (int) lanes.size())) return nullptr;
        if (onX != nullptr) *onX = takeX (i, l).expanded (3.0f).contains (p.toFloat());
        return lanes[(size_t) l].front();
    }
    return nullptr;
}

void Arrange::takeMenu (te::Clip& c)
{
    PopupMenu m;
    auto with = [this, id = c.itemID] (std::function<void (te::Clip&)> f) { return [this, id, f] { if (auto* x = te::findClipForID (*s.edit, id)) f (*x); repaint(); }; };
    m.addItem ("Use this part", with ([this] (te::Clip& x) { s.compTake (x); }));
    m.addItem ("Use the whole take", with ([this] (te::Clip& x) { s.compWholeTake (x); }));
    m.addSeparator();
    m.addItem ("Delete this take\tDel", with ([this] (te::Clip& x) { s.deleteTake (x); }));
    m.addItem ("Delete the takes that do not play", with ([this] (te::Clip& x) {
        if (auto* t = dynamic_cast<te::AudioTrack*> (x.getTrack())) { const int n = s.deleteSilentTakes (*t); s.say (n == 0 ? String ("Every take plays somewhere") : "Tidied up: only what plays is left - Ctrl+Z brings the rest back"); } }));
    m.addSeparator();
    m.addItem ("This piece: copy, colour, more ...", with ([this] (te::Clip& x) { s.selectOnly (&x); clipMenu(); }));
    m.showMenuAsync ({});
}

Rectangle<int> Arrange::groupRect (te::FolderTrack& g) const
{
    auto ts = s.tracks();
    for (int i = 0; i < ts.size(); ++i)
        if (headsBefore (i).contains (&g))
        {
            if (! groupShown (g)) return {};
            int y = blockTop (i);
            for (auto* h : headsBefore (i)) { if (h == &g) break; if (groupShown (*h)) y += groupH; }
            return { 0, y, getWidth(), groupH };
        }
    return {};
}

te::FolderTrack* Arrange::groupAt (int y) const
{
    if (geo || y < rulerH()) return nullptr;
    for (auto* g : s.groups()) if (groupRect (*g).contains (headerW / 2, y)) return g;
    return nullptr;
}

void Arrange::groupMenu (te::FolderTrack& g)
{
    PopupMenu m;
    te::FolderTrack::Ptr keep (&g);
    m.addItem (s.groupClosed (g) ? "Open the group" : "Close the group", [this, keep] { s.setGroupClosed (*keep, ! s.groupClosed (*keep)); repaint(); });
    m.addItem ("Rename ...", [this, keep] {
        auto* w = new AlertWindow ("Rename group", {}, MessageBoxIconType::NoIcon);
        w->addTextEditor ("n", keep->getName());
        w->addButton ("OK", 1, KeyPress (KeyPress::returnKey));
        w->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));
        w->enterModalState (true, ModalCallbackFunction::create ([this, keep, w] (int r) { if (r == 1) { keep->setName (w->getTextEditorContents ("n").toUpperCase()); s.changed(); } }), true);
    });
    PopupMenu col;
    const uint32 cols[] = { 0xffe0524a, 0xffef8a3c, 0xffe8c547, 0xff8fce4f, 0xff3fbf7f, 0xff35c2c9, 0xff3c8de8, 0xff8b5cff, 0xffe05fb2, 0xffb0b4bc };
    const char* names[] = { "Red", "Orange", "Yellow", "Lime", "Green", "Teal", "Blue", "Violet", "Pink", "Grey" };
    for (int i = 0; i < 10; ++i)
    {
        PopupMenu::Item it (String (CharPointer_UTF8 ("\xe2\x96\xa0  ")) + names[i]);
        it.colour = Colour (cols[i]);
        it.action = [this, keep, c = cols[i]] { keep->state.setProperty ("d4wnCol", Colour (c).toString(), nullptr); s.changed(); repaint(); };
        col.addItem (std::move (it));
    }
    m.addSubMenu ("Colour", col);
    if (auto* sel = s.selectedTrack(); sel != nullptr && s.groupOf (*sel) != &g)
        m.addItem ("Put " + sel->getName() + " into this group", [this, keep, sel] { s.addToGroup (*sel, *keep); repaint(); });
    m.addItem ("Effect on the whole group ...", [this, keep] {
        host.showEffectMenu ([this, keep] (const PluginDescription& d) { openNew (s.addEffect (*keep, d)); });
    });
    m.addSeparator();
    m.addItem ("Ungroup (the tracks stay)", [this, keep] { s.ungroup (*keep); repaint(); });
    m.showMenuAsync ({});
}

/* the knob a track's automation lane shows: chosen on the lane's name, volume until then */
te::AutomatableParameter* Arrange::autoParam (te::AudioTrack& t) const
{
    if (auto* a = Session::laneParam (t)) return a;
    if (auto* vp = t.getVolumePlugin()) return vp->volParam.get();
    return nullptr;
}

void Arrange::autoMenu (te::AudioTrack& t)
{
    PopupMenu m;
    auto pick = [this, &t] (te::Plugin* p, te::AutomatableParameter* a) {
        return [this, tp = &t, id = p->itemID.toString(), pid = a->paramID] {
            tp->state.setProperty ("d4wnAutoPlug", id, nullptr);
            tp->state.setProperty ("d4wnAutoParam", pid, nullptr);
            repaint();
        };
    };
    /* parameters that already have automation are lit (and listed first), the one shown has a tick */
    auto* cur = autoParam (t);
    const Colour used = theme::GLOW;
    auto item = [&] (PopupMenu& menu, te::Plugin* p, te::AutomatableParameter* a, const String& name)
    {
        const bool has = a->getCurve().getNumPoints() > 0;
        PopupMenu::Item it (has ? name + "  (automated)" : name);
        it.setTicked (a == cur).setAction (pick (p, a));
        if (has) it.setColour (used);
        menu.addItem (std::move (it));
        return has;
    };
    {
        auto skip = [] (te::Plugin* p) { return dynamic_cast<ChordModePlugin*> (p) != nullptr || dynamic_cast<VcaGainPlugin*> (p) != nullptr; };
        bool header = false;
        int n = 0;
        for (auto* p : t.pluginList.getPlugins())
            if (! skip (p))
                for (auto* a : p->getAutomatableParameters())
                    if (a->getCurve().getNumPoints() > 0 && n++ < 40)
                    {
                        if (! header) { m.addSectionHeader ("AUTOMATED ON THIS TRACK"); header = true; }
                        item (m, p, a, (dynamic_cast<te::VolumeAndPanPlugin*> (p) != nullptr ? String() : p->getName() + ": ") + a->getParameterName());
                    }
        if (header) m.addSeparator();
    }
    if (auto* vp = t.getVolumePlugin())
    {
        item (m, vp, vp->volParam.get(), "Volume");
        item (m, vp, vp->panParam.get(), "Pan");
    }
    for (auto* p : t.pluginList.getPlugins())
    {
        if (dynamic_cast<te::VolumeAndPanPlugin*> (p) != nullptr || dynamic_cast<ChordModePlugin*> (p) != nullptr || dynamic_cast<VcaGainPlugin*> (p) != nullptr) continue;
        PopupMenu sub;
        int k = 0;
        bool any = false;
        for (auto* a : p->getAutomatableParameters())
            if (k++ < 400) any = item (sub, p, a, a->getParameterName()) || any;
        if (sub.getNumItems() > 0)
        {
            PopupMenu::Item it (any ? p->getName() + "  (automated)" : p->getName());
            it.subMenu = std::make_unique<PopupMenu> (sub);
            if (any) it.setColour (used);
            m.addItem (std::move (it));
        }
    }
    m.addSeparator();
    if (auto* a = autoParam (t)) m.addItem ("Clear this automation", [this, a] { a->getCurve().clear (&s.edit->getUndoManager()); repaint(); });
    m.addItem ("Hide the lane", [this, tp = &t] { tp->state.setProperty ("d4wnAuto", false, nullptr); repaint(); });
    m.showMenuAsync ({});
}

/* the pencil in a lane: a freehand curve - the points in the way are replaced by the stroke */
void Arrange::drawAuto (int row, Point<float> p, bool first)
{
    auto* t = s.tracks()[row];
    auto* a = t != nullptr ? autoParam (*t) : nullptr;
    if (a == nullptr) return;
    auto* um = &s.edit->getUndoManager();
    auto& ts = s.edit->tempoSequence;
    auto in = laneOf (row).toFloat().reduced (0, 5);
    const double b = jmax (0.0, std::round (xToBeat (p.x) * 16.0) / 16.0);   /* a point every 64th at most */
    const float v = a->valueRange.convertFrom0to1 (jlimit (0.0f, 1.0f, (in.getBottom() - p.y) / in.getHeight()));
    auto& c = a->getCurve();
    const double lo = first ? b : jmin (drawLast, b), hi = first ? b : jmax (drawLast, b);
    for (int i = c.getNumPoints(); --i >= 0;)
    {
        const double pb = ts.toBeats (c.getPointTime (i)).inBeats();
        if (pb >= lo - 1.0e-6 && pb <= hi + 1.0e-6) c.removePoint (i, um);
    }
    c.addPoint (ts.toTime (te::BeatPosition::fromBeats (b)), v, 0.0f, um);
    drawLast = b;
    s.say (a->getParameterName().toUpperCase() + "  " + a->valueToString (v));
    repaint();
}

void Arrange::watchAutomation()
{
    auto& tr = s.edit->getTransport();
    const bool writing = s.edit->getAutomationRecordManager().isWritingAutomation();
    const bool playing = tr.isPlaying();
    auto count = [this] {
        std::map<te::AutomatableParameter*, int> m;
        for (auto* t : s.tracks())
            for (auto* p : t->pluginList.getPlugins())
                for (auto* a : p->getAutomatableParameters()) m[a] = a->getCurve().getNumPoints();
        return m;
    };
    if (playing && ! autoWasPlaying && writing) autoBefore = count();
    if (! playing && autoWasPlaying && ! autoBefore.empty())
    {
        /* what was written: its lane opens under its track, showing that knob */
        const auto now = count();
        for (auto* t : s.tracks())
            for (auto* p : t->pluginList.getPlugins())
                for (auto* a : p->getAutomatableParameters())
                {
                    auto it = now.find (a); auto was = autoBefore.find (a);
                    if (it != now.end() && it->second > (was != autoBefore.end() ? was->second : 0))
                    {
                        t->state.setProperty ("d4wnAuto", true, nullptr);
                        t->state.setProperty ("d4wnAutoPlug", p->itemID.toString(), nullptr);
                        t->state.setProperty ("d4wnAutoParam", a->paramID, nullptr);
                    }
                }
        autoBefore.clear();
        repaint();
    }
    autoWasPlaying = playing;
}

/* the automation point near the mouse in a lane, or -1 */
int Arrange::autoAt (int row, Point<float> p) const
{
    auto* t = s.tracks()[row];
    auto* a = t != nullptr ? autoParam (*t) : nullptr;
    if (a == nullptr) return -1;
    auto lane = laneOf (row).toFloat().reduced (0, 5);
    auto& cv = a->getCurve();
    for (int i = 0; i < cv.getNumPoints(); ++i)
    {
        const float x = beatToX (beatOf (*s.edit, cv.getPointTime (i)));
        const float y = lane.getBottom() - lane.getHeight() * a->valueRange.convertTo0to1 (cv.getPointValue (i));
        if (std::abs (x - p.x) < 6 && std::abs (y - p.y) < 6) return i;
    }
    return -1;
}

Rectangle<int> Arrange::addButton() const
{
    auto r = rowOf (s.tracks().size());
    return { 10, r.getY() + 10, headerW - 20, 30 };
}

int Arrange::headerButtons (int row) const
{
    auto* t = s.tracks()[row];
    if (geo) return 0;   /* BEAT has its own */
    if (compact || t == nullptr) return 2;
    if (! Session::isInstrumentTrack (*t) && ! s.isRack (*t)) return 4;   /* recording tracks always show R, and the speaker: hear the input */
    return s.pro() ? 3 : 2;
}

Rectangle<float> Arrange::headerButton (int row, int which) const
{
    auto r = rowOf (row);
    const int n = headerButtons (row);
    const int w = headStep (row);
    return Rectangle<float> ((float) (headerW - 10 - (n - which) * w), (float) r.getCentreY() - 11.0f, (float) w - 2.0f, 22.0f);
}

Rectangle<float> Arrange::soundChip (int row) const
{
    auto* t = s.tracks()[row];
    if (geo || compact || t == nullptr || soundOf (*t) == nullptr) return {};
    const auto r = rowOf (row).toFloat();
    const int groups = chainOf (row).size();
    const float x = 8.0f + (groups > 0 ? (float) groups * 5.0f + 2.0f : 0.0f);
    return { x, r.getHeight() < 44.0f ? r.getCentreY() - 10.0f : r.getY() + r.getHeight() * 0.55f, 25.0f, 20.0f };      /* a low track: in front of its name. The instrument's name beside it only selects, as ever */
}

float Arrange::fadeW (te::Clip& c, bool in) const
{
    auto* ac = dynamic_cast<te::AudioClipBase*> (&c);
    if (ac == nullptr) return 0.0f;
    const auto pos = ac->getPosition();
    const auto len = in ? ac->getFadeIn() : ac->getFadeOut();
    const auto a = in ? pos.getStart() : pos.getEnd() - len, b = in ? pos.getStart() + len : pos.getEnd();
    return jmax (0.0f, beatToX (beatOf (*s.edit, b)) - beatToX (beatOf (*s.edit, a)));
}

Rectangle<float> Arrange::clipRect (te::Clip& c, int row) const
{
    auto r = rowOf (row);
    auto range = c.getEditTimeRange();
    const float x0 = beatToX (beatOf (*s.edit, range.getStart())), x1 = beatToX (beatOf (*s.edit, range.getEnd()));
    return { x0, (float) r.getY() + 3.0f, jmax (4.0f, x1 - x0), (float) jmax (0, r.getHeight() - 6) };
}

/* a track's clips from the bottom to the top: patterns lie under what was played over them, or a take on a drum track could not be seen */
static Array<te::Clip*> upwards (te::AudioTrack& t)
{
    Array<te::Clip*> out;
    for (int level = 0; level < 3; ++level)
        for (auto* c : t.getClips())
            if ((dynamic_cast<te::StepClip*> (c) == nullptr ? 2 : Session::isEmptyPattern (*c) ? 0 : 1) == level) out.add (c);
    return out;
}

te::Clip* Arrange::clipAt (Point<int> p, te::AudioTrack* t) const
{
    if (t == nullptr) return nullptr;
    const int row = s.tracks().indexOf (t);
    const auto cs = upwards (*t);
    for (int i = cs.size(); --i >= 0;) if (clipRect (*cs[i], row).contains (p.toFloat())) return cs[i];      /* what one sees is what one takes */
    return nullptr;
}

/* everything that belongs to a place in the song: the grid, clips, automation, takes. lane: where to draw, all of the
   view or a strip of it (its left edge is the grid's, scrollBeats says which beat lies there) */
void Arrange::paintLanes (Graphics& g, Rectangle<int> lane)
{
    using namespace theme;
    auto ts = s.tracks();
    auto* selClip = s.selectedClip();

    /* the lanes */
    g.setColour (WELL);
    g.fillRect (lane);
    {
        Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (lane);
        for (int i = 0; i < ts.size(); ++i)
        {
            if (hidden (i)) continue;
            auto r = rowOf (i);
            g.setColour (i % 2 ? WELL_HI : WELL);
            g.fillRect (r.withTrimmedLeft (headerW));
            g.setColour (Colour (0x30000000));
            g.drawHorizontalLine (r.getBottom() - 1, (float) headerW, (float) lane.getRight());
        }
        /* the grid (Cubase): bars strong, beats clear, the snap grid faint where there is room for it */
        {
            bars::lines (*s.edit, scrollBeats, xToBeat ((float) lane.getRight()), pxPerBeat, s.gridBeats(), [&] (double b, int k)
            {
                g.setColour (Colour (k == 0 ? 0x3cffffff : k == 1 ? 0x2cffffff : k == 2 ? 0x15ffffff : 0x0affffff));
                g.drawVerticalLine ((int) beatToX (b), (float) lane.getY(), (float) lane.getBottom());
            });
            for (int i = 0; i < ts.size(); ++i)
            {
                if (hidden (i)) continue;
                g.setColour (Colour (0x16ffffff));
                g.drawHorizontalLine (rowOf (i).getBottom() - 1, (float) headerW, (float) lane.getRight());
            }
        }
        /* RANGE: the chosen time over the chosen tracks */
        if (hasRange())
        {
            const int r0 = jmin (rangeR0, rangeR1), r1 = jmax (rangeR0, rangeR1);
            const float y0 = (float) rowTop (r0), y1 = (float) rowOf (r1).getBottom();
            auto rr = Rectangle<float> (beatToX (rangeA), y0, (float) (rangeB - rangeA) * pxPerBeat, y1 - y0);
            g.setColour (GLOW.withAlpha (0.13f)); g.fillRect (rr);
            g.setColour (GLOW.withAlpha (0.85f)); g.drawRect (rr, 1.0f);
        }
        for (int i = 0; i < ts.size(); ++i)
            if (! hidden (i))
                for (auto* c : upwards (*ts[i]))
                    if (! c->isMuted() || takeH (i) == 0)   /* with takes shown, the row shows what plays */
                    {
                        const auto r = clipRect (*c, i);
                        /* out of sight: nothing to draw (but a wave never read before is read now, so that it is there when it comes) */
                        if (! g.clipRegionIntersects (r.expanded (4.0f).getSmallestIntegerContainer()) && (dynamic_cast<te::AudioClipBase*> (c) == nullptr || thumbs.count (c->itemID) > 0)) continue;
                        paintClip (g, *c, r, c == selClip || s.isClipSelected (c));
                    }
        /* GROUP rows: a band in the group's colour; closed, it shows where its members play */
        for (auto* gr : s.groups())
        {
            auto rr = groupRect (*gr);
            if (rr.isEmpty()) continue;
            const Colour gc = s.groupColour (*gr);
            g.setColour (gc.withAlpha (0.10f)); g.fillRect (rr.withTrimmedLeft (headerW));
            g.setColour (gc.withAlpha (0.45f)); g.drawHorizontalLine (rr.getBottom() - 1, (float) headerW, (float) lane.getRight());
            if (s.groupClosed (*gr))
            {
                Array<te::ClipTrack*> subs;
                for (auto* st : gr->getAllSubTracks (true)) if (auto* ct0 = dynamic_cast<te::ClipTrack*> (st)) subs.add (ct0);
                const float bh = jmax (2.0f, (float) (groupH - 8) / (float) jmax (1, subs.size()));
                for (int k = 0; k < subs.size(); ++k)
                    if (auto* ct = subs[k])
                        for (auto* c : ct->getClips())
                        {
                            auto range = c->getEditTimeRange();
                            const float x0 = beatToX (beatOf (*s.edit, range.getStart())), x1 = beatToX (beatOf (*s.edit, range.getEnd()));
                            g.setColour (gc.withAlpha (0.75f));
                            g.fillRect (x0, (float) rr.getY() + 4.0f + (float) k * bh, jmax (2.0f, x1 - x0), jmax (1.5f, bh - 1.0f));
                        }
            }
        }
        if (drawRow >= 0 && drawRow < ts.size())
        {
            auto r = rowOf (drawRow).toFloat().reduced (0, 3);
            auto gr = Rectangle<float> (beatToX (jmin (drawA, drawB)), r.getY(), (float) std::abs (drawB - drawA) * pxPerBeat, r.getHeight());
            g.setColour (s.colourOf (*ts[drawRow]).withAlpha (0.35f)); g.fillRect (gr);
            g.setColour (Colours::white.withAlpha (0.8f)); g.drawRect (gr, 1.0f);
        }
        if (stretching && stretchClip != nullptr)
            for (int i = 0; i < ts.size(); ++i)
                if (ts[i] == stretchClip->getTrack())
                {
                    auto r = clipRect (*stretchClip, i);
                    auto gr = r.withWidth ((float) stretchLen * pxPerBeat);
                    g.setColour (WARN.withAlpha (0.9f)); g.drawRect (gr, 2.0f);
                    const double old = r.getWidth() / pxPerBeat;
                    print (g, "STRETCH x" + String (stretchLen / jmax (1.0e-6, old), 2), gr.withHeight (14).translated (0, -15), Justification::centredRight, 11.0f, WARN);
                }
        /* automation lanes: the curve, its points; empty: the knob's value as a flat line */
        for (int i = 0; i < ts.size(); ++i)
        {
            if (laneH (i) == 0) continue;
            auto lr = laneOf (i).withTrimmedLeft (headerW);
            g.setColour (theme::dark (0xff0a0b0d));
            g.fillRect (lr);
            g.setColour (Colour (0x30000000));
            g.drawHorizontalLine (lr.getBottom() - 1, (float) headerW, (float) lane.getRight());
            auto* a = autoParam (*ts[i]);
            if (a == nullptr) continue;
            auto in = lr.toFloat().reduced (0, 5);
            const Colour tc = s.colourOf (*ts[i]);
            auto& cv = a->getCurve();
            Path path;
            for (float x = (float) headerW; x <= (float) lane.getRight(); x += 3.0f)
            {
                const auto tpos = s.edit->tempoSequence.toTime (te::BeatPosition::fromBeats (jmax (0.0, xToBeat (x))));
                const float v = a->valueRange.convertTo0to1 (cv.getNumPoints() > 0 ? cv.getValueAt (tpos, a->getCurrentValue()) : a->getCurrentValue());
                const float y = in.getBottom() - in.getHeight() * v;
                if (x == (float) headerW) path.startNewSubPath (x, y); else path.lineTo (x, y);
            }
            g.setColour (tc.withAlpha (cv.getNumPoints() > 0 ? 0.9f : 0.35f));
            g.strokePath (path, PathStrokeType (cv.getNumPoints() > 0 ? 2.0f : 1.0f));
            for (int k = 0; k < cv.getNumPoints(); ++k)
            {
                const float x = beatToX (beatOf (*s.edit, cv.getPointTime (k)));
                const float y = in.getBottom() - in.getHeight() * a->valueRange.convertTo0to1 (cv.getPointValue (k));
                g.setColour (Colours::white);
                g.fillEllipse (x - 3.5f, y - 3.5f, 7.0f, 7.0f);
                g.setColour (tc);
                g.drawEllipse (x - 3.5f, y - 3.5f, 7.0f, 7.0f, 1.5f);
            }
        }
    }

    if (patRow >= 0 && patRow < s.tracks().size()) { g.setColour (GLOW.withAlpha (0.8f)); g.drawRect (rowOf (patRow).withTrimmedLeft (headerW).toFloat(), 1.6f); }      /* the pattern goes here, as notes */
    if (dropNew)      /* where the new track will be */
    {
        auto r = Rectangle<float> ((float) headerW, (float) rowTop (ts.size()) + 4.0f, (float) (getWidth() - headerW), 40.0f).reduced (6.0f, 0.0f);
        g.setColour (GLOW.withAlpha (0.12f)); g.fillRect (r);
        g.setColour (GLOW); g.drawRect (r, 1.5f);
        print (g, "NEW TRACK", r.reduced (12, 0), Justification::centredLeft, 13.0f, GLOW);
    }

    /* TAKES: each lane of a track's overlapping clips; the one that plays is lit, the others are dim */
    {
        Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (lane);
        for (int i = 0; i < ts.size(); ++i)
        {
            auto a = takeArea (i);
            if (a.isEmpty()) continue;
            g.setColour (theme::dark (0xff08090b)); g.fillRect (a);
            const Colour tc = s.colourOf (*ts[i]);
            auto lanes = takeLanes (i);
            for (size_t l = 0; l < lanes.size(); ++l)
                for (auto* c : lanes[l])
                {
                    auto range = c->getEditTimeRange();
                    const float x0 = beatToX (beatOf (*s.edit, range.getStart())), x1 = beatToX (beatOf (*s.edit, range.getEnd()));
                    auto r = Rectangle<float> (x0, (float) a.getY() + 2.0f + (float) l * takeRowH, jmax (3.0f, x1 - x0), (float) takeRowH - 4.0f);
                    const bool plays = ! c->isMuted();
                    g.setColour (plays ? tc.withAlpha (0.85f) : theme::dark (0xff2a2d33)); g.fillRect (r);
                    g.setColour (plays ? Colours::white : tc.withAlpha (0.35f)); g.drawRect (r, 1.0f);
                    print (g, c->getName(), r.reduced (4, 0), Justification::centredLeft, 10.0f, plays ? theme::dark (0xff050607) : DIM);
                    if (takeMoved && takeB > takeA && takeHand == c->itemID)      /* the stretch under the mouse */
                    {
                        auto h = Rectangle<float> (beatToX (takeA), r.getY(), (float) (takeB - takeA) * pxPerBeat, r.getHeight());
                        g.setColour (GLOW.withAlpha (0.45f)); g.fillRect (h);
                        g.setColour (GLOW); g.drawRect (h, 1.5f);
                    }
                }
        }
    }
}

/* help in empty lanes: it stays where it is while the song moves */
void Arrange::paintHints (Graphics& g)
{
    using namespace theme;
    auto ts = s.tracks();
    Graphics::ScopedSaveState ss (g);
    g.reduceClipRegion (lanes());
    for (int i = 0; i < ts.size(); ++i)
    {
        if (laneH (i) > 0)
            if (auto* a = autoParam (*ts[i]); a != nullptr && a->getCurve().getNumPoints() == 0)
                print (g, "click: a point  |  drag a point: move  |  right-click a point: delete", laneOf (i).withTrimmedLeft (headerW).toFloat().reduced (10, 0), Justification::centredLeft, 10.5f, DIM);
        if (auto a = takeArea (i); ! a.isEmpty() && takeLanes (i).size() <= 1)
        {
            for (auto* c : ts[i]->getClips()) a.setLeft (jlimit (a.getX(), a.getRight(), (int) beatToX (beatOf (*s.edit, c->getEditTimeRange().getEnd()))));   /* behind the take, not across it */
            print (g, "TAKES: record over this part again (or overlap clips) - each take gets a lane here, drag over the parts you want to hear", a.toFloat().reduced (10, 0), Justification::centredLeft, 10.5f, DIM);
        }
    }
}

void Arrange::paint (Graphics& g)
{
    using namespace theme;
    auto window = getTopLevelComponent()->getLocalBounds();
    auto ts = s.tracks();
    auto* sel = s.selectedTrack();
    auto* selClip = s.selectedClip();
    auto lane = lanes();

    const auto began = Time::getMillisecondCounterHiRes();
    const Rows rowsHere = geo ? Rows() : allRows();
    const ScopedValueSetter<const Rows*> once (rowsNow, geo ? nullptr : &rowsHere);
    const bool gliding = clock.playing && ! compact;
    if (gliding)
    {
        /* while the song plays the lanes lie in strips that only move along; every change makes them new */
        const float scale = jlimit (1.0f, 3.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
        scrollBeats = Reel::onPixel (scrollBeats, pxPerBeat, scale);
        if (changed) { reel.stale(); changed = false; }
        reel.draw (g, lane, scrollBeats, pxPerBeat, scale, ((int64) scrollY << 32) ^ (int64) lane.getY(), true, OpenGLContext::getContextAttachedTo (*getTopLevelComponent()) != nullptr,
                   [this, lane] (Graphics& ig, double left, int width) {
                       const ScopedValueSetter<double> moved (scrollBeats, left);
                       ig.addTransform (AffineTransform::translation ((float) -lane.getX(), (float) -lane.getY()));
                       paintLanes (ig, lane.withWidth (width)); });
    }
    else paintLanes (g, lane);
    paintHints (g);

    /* the ruler */
    auto ruler = getLocalBounds().withTrimmedLeft (headerW).withTop (barW()).withBottom (timeH());
    coat (g, ruler, window, 17, theme::dark (0xff1d2025));
    auto& tr = s.edit->getTransport();
    /* the loop: a bar in the ruler with handles (bright when on, dim when off), and a tint over the lanes */
    {
        auto lr = tr.getLoopRange();
        const float x0 = beatToX (beatOf (*s.edit, lr.getStart())), x1 = beatToX (beatOf (*s.edit, lr.getEnd()));
        if (x1 > x0 + 1)
        {
            const bool on = tr.looping.get();
            auto bar = loopBar().getIntersection (ruler.toFloat());
            g.setColour (on ? GLOW.withAlpha (0.55f) : Colour (0x30ffffff));
            g.fillRoundedRectangle (bar, 3.0f);
            g.setColour (on ? GLOW : Colour (0x60ffffff));
            g.fillRect (Rectangle<float> (x0, bar.getY(), 4.0f, bar.getHeight()));
            g.fillRect (Rectangle<float> (x1 - 4.0f, bar.getY(), 4.0f, bar.getHeight()));
            if (on)
            {
                g.setColour (GLOW.withAlpha (0.05f));
                g.fillRect (Rectangle<float> (x0, (float) rulerH(), x1 - x0, (float) getHeight()).getIntersection (lane.toFloat()));
                g.setColour (GLOW.withAlpha (0.35f));
                g.drawVerticalLine ((int) x0, (float) rulerH(), (float) getHeight());
                g.drawVerticalLine ((int) x1, (float) rulerH(), (float) getHeight());
            }
        }
    }
    g.setFont (font (compact ? 11.0f : 13.0f));
    bars::numbers (*s.edit, scrollBeats, xToBeat ((float) getWidth()), pxPerBeat, [&] (const bars::Bar& bar)
    {
        const float x = beatToX (bar.start);
        if (x < headerW) return;
        g.setColour (DIM);
        g.drawVerticalLine ((int) x, (float) ruler.getY() + (compact ? 12.0f : 8.0f), (float) ruler.getBottom());
        g.setColour (TEXT.withAlpha (0.8f));
        g.drawText (String (bar.index + 1), (int) x + (compact ? 4 : 6), ruler.getY() + (compact ? 2 : 9), 48, compact ? 14 : 18, Justification::centredLeft);
    });
    /* where the time signature changes (and at bar 1, if the song is not in 4/4): a small flag on the bar's line */
    if (! bars::plain (*s.edit))
        for (auto& c : bars::changes (*s.edit))
            if (const auto r = sigFlag (c); r.getX() >= (float) headerW && r.getX() < (float) getWidth())
            {
                g.setColour (WARN.withAlpha (0.9f)); g.drawVerticalLine ((int) beatToX (c.start), (float) ruler.getY() + 1.0f, (float) ruler.getBottom());
                g.setColour (WARN.withAlpha (0.16f)); g.fillRoundedRectangle (r, 2.5f);
                print (g, c.sig.text(), r, Justification::centred, compact ? 9.5f : 10.5f, WARN);
            }

    /* the arranger lane: the song's sections */
    {
        auto lane = getLocalBounds().withTrimmedLeft (headerW).withTop (timeH()).withHeight (arrH);
        g.setColour (theme::dark (0xff0b0c0f));
        g.fillRect (lane);
        Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (lane);
        for (auto* sec : s.sections())
        {
            auto r = sectionRect (*sec).reduced (1, 2);
            g.setColour (theme::lamp (sec->getColour()).withAlpha (0.85f));
            g.fillRoundedRectangle (r, 3);
            g.setColour (Colour (0x55000000));   /* grips: the edges can be dragged */
            g.fillRect (r.withWidth (3.0f).reduced (0, 4)); g.fillRect (r.withLeft (r.getRight() - 3.0f).reduced (0, 4));
            print (g, sec->getName(), r.reduced (6, 0), Justification::centredLeft, 10.5f, theme::dark (0xff050607));
        }
        if (s.sections().isEmpty())
            print (g, "double-click: add a section (INTRO, VERSE, DROP ...)  |  drag it: move, its edges: length", lane.toFloat().reduced (8, 0), Justification::centredLeft, 10.5f, DIM);
    }

    /* the chord lane */
    {
        auto lane = getLocalBounds().withTrimmedLeft (headerW).withTop (chordY()).withHeight (rulerH() - chordY());
        g.setColour (theme::dark (0xff090a0c));
        g.fillRect (lane);
        Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (lane);
        for (auto& c : s.chords())
        {
            auto r = chordRect (c).reduced (1, 2);
            g.setColour (theme::dark (0xff1a1d22));
            g.fillRoundedRectangle (r, 3);
            g.setColour (GLOW.withAlpha (0.5f));
            g.fillRect (r.withWidth (2.0f));
            print (g, Session::chordName (c), r.reduced (7, 0), Justification::centredLeft, 11.0f, TEXT);
        }
        if (s.chords().isEmpty())
            print (g, "double-click: add a chord  |  drag it: move, its edges: length  |  right-click: chord tools", lane.toFloat().reduced (8, 0), Justification::centredLeft, 10.5f, DIM);
    }

    /* the headers */
    auto head = getLocalBounds().withWidth (headerW);
    const bool headSeen = g.clipRegionIntersects (head.withTrimmedRight (3));      /* (not in most pictures of a song that plays: `frame`) */
    if (headSeen) coat (g, head, window, 18);
    ++(headSeen ? headsDrawn : headsLeft);
    /* SNAP on/off and the grid, top left; in TRACK they live in the tool bar above */
    if (compact)
    {
        const bool on = s.snapOn();
        auto chip = [&] (Rectangle<float> r, const String& t, bool lit)
        {
            g.setColour (lit ? GLOW.withAlpha (0.22f) : Colour (0x12ffffff));
            g.fillRoundedRectangle (r, 4.0f);
            g.setColour (lit ? GLOW.withAlpha (0.8f) : Colour (0x30ffffff));
            g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, 1.0f);
            print (g, t, r, Justification::centred, 10.5f, lit ? TEXT : DIM);
        };
        chip (snapChip(), "SNAP", on);
        const double gb = s.gridBeats();
        const String gn = gb >= 4 ? "BAR" : gb >= 1 ? "1/4" : gb >= 0.5 ? "1/8" : gb >= 0.25 ? "1/16" : gb >= 0.125 ? "1/32" : "1/64";
        chip (gridChip(), on ? gn : String ("FREE"), on);
    }
    if (headSeen) print (g, "ARRANGER", Rectangle<float> (12, (float) timeH(), (float) headerW - 24, (float) arrH), Justification::centredLeft, 10.5f, DIM);
    if (headSeen) print (g, "CHORDS", Rectangle<float> (12, (float) chordY(), (float) headerW - 24, (float) (rulerH() - chordY())), Justification::centredLeft, 10.5f, DIM);
    if (headSeen)
    {
        Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (head.withTrimmedTop (rulerH()));
        /* group headers: the colour, open / close, name, how many, M and S */
        for (auto* gr : s.groups())
        {
            auto rr = groupRect (*gr).withWidth (headerW).toFloat();
            if (rr.isEmpty()) continue;
            const Colour gc = s.groupColour (*gr);
            g.setColour (gc.withAlpha (0.16f)); g.fillRect (rr);
            /* the bars of the groups it sits in, then its own */
            auto outer = s.groupChain (*gr);
            for (int k = 0; k < outer.size(); ++k) { g.setColour (s.groupColour (*outer[k])); g.fillRect (rr.withX ((float) k * 5.0f).withWidth (4.0f)); }
            g.setColour (gc); g.fillRect (rr.withX ((float) outer.size() * 5.0f).withWidth (4.0f));
            auto tri = groupButton (*gr, 0).reduced (4);
            Path p;
            if (s.groupClosed (*gr)) p.addTriangle (tri.getX(), tri.getY(), tri.getX(), tri.getBottom(), tri.getRight(), tri.getCentreY());
            else p.addTriangle (tri.getX(), tri.getY(), tri.getRight(), tri.getY(), tri.getCentreX(), tri.getBottom());
            g.setColour (TEXT); g.fillPath (p);
            const int n = gr->getAllSubTracks (false).size();
            print (g, gr->getName() + "  (" + String (n) + ")", rr.withTrimmedLeft (30.0f + (float) outer.size() * 5.0f).withTrimmedRight (76), Justification::centredLeft, 12.5f, TEXT);
            for (int b = 1; b <= 2; ++b)
            {
                auto br = groupButton (*gr, b);
                const bool on = b == 1 ? gr->isMuted (false) : gr->isSolo (false);
                cap (g, br, on ? 1.0f : 0.0f, 0, b == 1 ? WARN : GLOW);
                print (g, b == 1 ? "M" : "S", br, Justification::centred, 11.0f, on ? theme::dark (0xff050607) : (b == 1 ? WARN : GLOW));
            }
            g.setColour (Colour (0x50000000)); g.drawHorizontalLine ((int) rr.getBottom() - 1, 0, (float) headerW);
        }
        for (int i = 0; i < ts.size(); ++i)
        {
            if (hidden (i)) continue;
            auto* t = ts[i];
            auto chain = chainOf (i);
            auto r = rowOf (i).withWidth (headerW).toFloat();
            const Colour tc = s.colourOf (*t);
            if (t == sel) { g.setColour (tc.withAlpha (0.10f)); g.fillRect (r); }
            for (auto* grp : chain) { g.setColour (s.groupColour (*grp)); g.fillRect (r.withWidth (4.0f)); r.removeFromLeft (5.0f); }
            if (! chain.isEmpty()) r.removeFromLeft (2.0f);
            g.setColour (tc.withAlpha (t == sel ? 1.0f : 0.75f));
            g.fillRect (r.withWidth (t == sel ? 5.0f : 3.0f).reduced (0, 1));
            g.setColour (Colour (0x50000000));
            g.drawHorizontalLine ((int) r.getBottom() - 1, 0, (float) headerW);
            if (auto ta = takeArea (i); ! ta.isEmpty())
            {
                auto hl = Rectangle<float> (12.0f, (float) ta.getY(), (float) headerW - 24.0f, (float) ta.getHeight());
                g.setColour (theme::dark (0xff0b0c0f)); g.fillRect (hl.withX (0).withWidth ((float) headerW));
                const auto tl = takeLanes (i);
                for (int l = 0; l < (int) tl.size(); ++l)
                {
                    bool plays = false; for (auto* c : tl[(size_t) l]) plays = plays || ! c->isMuted();
                    print (g, "TAKE " + String (l + 1), hl.withY ((float) ta.getY() + 2.0f + (float) l * takeRowH).withHeight ((float) takeRowH - 4.0f), Justification::centredLeft, 10.5f, plays ? TEXT : DIM);
                    if (tl.size() > 1) print (g, String (CharPointer_UTF8 ("\xc3\x97")), takeX (i, l), Justification::centred, 13.0f, DIM);
                }
            }

            auto text = r.withTrimmedLeft (12).withTrimmedRight (headerButtons (i) * headStep (i) + 12 + (compact ? 0 : 24));
            const auto sc = soundChip (i);
            if (! sc.isEmpty()) synth (g, sc, soundOpen && soundOpen (*t), tc);
            if (compact) print (g, t->getName(), text, Justification::centredLeft, 13.0f);
            else if (r.getHeight() < 44.0f) print (g, t->getName(), text.withTrimmedLeft (sc.isEmpty() ? 0.0f : 23.0f), Justification::centredLeft, 13.0f);   /* a low track: only its name */
            else
            {
                print (g, t->getName(), text.removeFromTop (r.getHeight() * 0.55f).withTrimmedTop (6), Justification::bottomLeft, 14.0f);
                auto* inst = instrumentOf (*t);
                const String sub = inst != nullptr ? inst->getName() : (s.inputOf (*t).isNotEmpty() ? "IN: " + s.inputOf (*t) : t->state.hasProperty ("d4wnFormat") ? "AUDIO " + t->state["d4wnFormat"].toString().toUpperCase() : String ("AUDIO"));
                print (g, sub, sc.isEmpty() ? text.withTrimmedBottom (6) : text.withY (sc.getY()).withHeight (sc.getHeight()).withTrimmedLeft (23.0f), sc.isEmpty() ? Justification::topLeft : Justification::centredLeft, 11.0f, inst != nullptr ? s.colourOf (*t) : DIM);
            }
            if (! compact)
            {
                /* A: the automation lane under the track */
                auto ac = autoChip (i);
                const bool on = autoShown (*t);
                cap (g, ac, on ? 0.85f : 0.0f, (uint32) (i * 7 + 5), tc);
                print (g, "A", ac, Justification::centred, 11.0f, on ? theme::dark (0xff0b1215) : TEXT);
                if (on)
                    if (auto* a = autoParam (*t))
                    {
                        auto lh = laneOf (i).withWidth (headerW).toFloat();
                        g.setColour (theme::dark (0xff101215)); g.fillRect (lh);
                        g.setColour (tc.withAlpha (0.6f)); g.fillRect (lh.withWidth (3.0f));
                        print (g, "AUTOMATION", lh.withTrimmedLeft (12).withHeight (22).withY (lh.getY() + 6), Justification::centredLeft, 9.5f, DIM);
                        auto chip = lh.withTrimmedLeft (12).withTrimmedRight (12).withHeight (22).withY (lh.getY() + 28);
                        g.setColour (Colour (0x16ffffff)); g.fillRoundedRectangle (chip, 4.0f);
                        print (g, a->getParameterName() + "  " + String::fromUTF8 ("\xe2\x96\xbe"), chip.reduced (6, 0), Justification::centredLeft, 11.0f, TEXT);
                    }
            }
            const bool states[4] = { t->isMuted (false), t->isSolo (false), s.isArmed (*t), s.hearsInput (*t) };
            const char* names[4] = { "M", "S", "R", "" };
            for (int b = 0; b < headerButtons (i); ++b)
            {
                auto br = headerButton (i, b);
                cap (g, br, states[b] ? 0.85f : 0.0f, (uint32) (i * 7 + b), b == 2 ? REC : b == 0 ? WARN : b == 3 ? Colour (0xffffd23e) : GLOW);
                print (g, names[b], br, Justification::centred, 11.0f, states[b] ? theme::dark (0xff0b1215) : TEXT);
                if (b == 3)      /* a speaker */
                {
                    const auto c = br.getCentre();
                    const bool never = s.monitorOf (*t) == Session::monitorNever;
                    g.setColour (states[b] ? theme::dark (0xff0b1215) : never ? DIM : TEXT);
                    Path p; p.startNewSubPath (c.x - 7, c.y - 2.5f); p.lineTo (c.x - 4, c.y - 2.5f); p.lineTo (c.x, c.y - 6); p.lineTo (c.x, c.y + 6); p.lineTo (c.x - 4, c.y + 2.5f); p.lineTo (c.x - 7, c.y + 2.5f); p.closeSubPath();
                    g.fillPath (p);
                    Path w;
                    if (never) { w.startNewSubPath (c.x + 3, c.y - 3); w.lineTo (c.x + 8, c.y + 3); w.startNewSubPath (c.x + 8, c.y - 3); w.lineTo (c.x + 3, c.y + 3); }
                    else for (float q : { 4.0f, 7.5f }) w.addCentredArc (c.x, c.y, q, q, 0.0f, 0.9f, MathConstants<float>::pi - 0.9f, true);
                    g.strokePath (w, PathStrokeType (1.4f));
                }
            }
        }
        auto add = addButton().toFloat();
        g.setColour (Colour (0x26ffffff));
        g.drawRoundedRectangle (add, 4, 1.0f);
        print (g, "+ TRACK", add, Justification::centred, 12.0f, DIM);
    }
    g.setColour (Colour (0xa0000000));
    g.drawVerticalLine (headerW - 1, 0, (float) getHeight());

    if (noteUntil != 0 && Time::getMillisecondCounter() < noteUntil)
    {
        auto nr = lanes().toFloat().removeFromBottom (30).reduced (12, 4).withWidth (jmin (620.0f, (float) getWidth() - headerW - 24));
        g.setColour (Colour (0xe0101216)); g.fillRoundedRectangle (nr, 5);
        g.setColour (WARN); g.drawRoundedRectangle (nr, 5, 1);
        print (g, note, nr.reduced (10, 0), Justification::centredLeft, 11.5f, TEXT);
    }
    paintLive (g);
    paintGlow (g);
    /* the playhead: in FOLLOW it stands still and the song moves */
    const float px = headX();
    if (px >= headerW)
    {
        g.setColour (GLOW.withAlpha (0.25f));
        g.fillRect (px - 1.5f, 0.0f, 3.0f, (float) getHeight());
        g.setColour (GLOW.interpolatedWith (Colours::white, 0.4f));
        if (clock.playing) g.fillRect (px - 0.5f, 0.0f, 1.0f, (float) getHeight()); else g.drawVerticalLine ((int) px, 0, (float) getHeight());
        g.setColour (headHot || headHand.on ? Colours::white : GLOW); g.fillPath (HeadHand::grip (px + (clock.playing ? 0.0f : 0.5f), (float) barW() + 1.0f));
    }
    /* taken while the song plays: where it will go when you let go */
    if (headHand.on && headHand.moved && s.edit->getTransport().isPlaying())
    {
        const float x = beatToX (headHand.at);
        g.setColour (Colours::white.withAlpha (0.85f)); g.fillRect (x - 0.5f, (float) barW(), 1.0f, (float) getHeight()); g.fillPath (HeadHand::grip (x, (float) barW() + 1.0f));
    }
    screen.painted (Time::getMillisecondCounterHiRes() - began);
}

/* REC on an audio track: the clip that is being made, with its wave, exactly where it will lie. false: no audio is recorded here */
bool Arrange::paintLiveWave (Graphics& g, int row)
{
    using namespace theme;
    const auto take = livewave::of (*s.edit, s.tracks()[row]->itemID);
    if (! take) return false;
    fresh.keep (take);
    const auto lane = rowOf (row).toFloat().reduced (0, 3);
    if (lane.getHeight() < 6) return true;
    auto& ts = s.edit->tempoSequence; auto& tr = s.edit->getTransport();
    const auto lr = tr.getLoopRange();
    const Colour red (0xffe0483e), hot = Colour (0xffff8a80).interpolatedWith (Colours::white, 0.6f);
    for (auto& p : livewave::parts (take.from, take.wave->seconds(), tr.looping.get(), lr.getStart().inSeconds(), lr.getEnd().inSeconds(), take.wave->lead(), ts.toTime (te::BeatPosition::fromBeats (jmax (0.0, playBeat()))).inSeconds()))
    {
        const float x0 = beatToX (ts.toBeats (te::TimePosition::fromSeconds (p.song)).inBeats()), x1 = beatToX (ts.toBeats (te::TimePosition::fromSeconds (p.song + p.len)).inBeats());
        auto box = Rectangle<float> (x0, lane.getY(), x1 - x0, lane.getHeight());
        if (box.getWidth() < 0.5f || ! box.intersects (lanes().toFloat())) continue;
        const float a = p.old ? 0.4f : 1.0f;
        Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (box.getSmallestIntegerContainer());
        g.setColour (theme::dark (0xff0b0507).withAlpha (p.old ? 0.6f : 0.86f)); g.fillRect (box);      /* what lay there before does not shine through the new wave */
        g.setColour (red.withAlpha (0.16f * a)); g.fillRect (box);
        const auto strip = box.withHeight (jmin (14.0f, box.getHeight() * 0.3f));
        g.setColour (red.withAlpha (0.75f * a)); g.fillRect (strip);
        if (! p.old && strip.getHeight() > 11.0f) print (g, "REC", strip.withWidth (60.0f).reduced (5, 0), Justification::centredLeft, 10.5f, theme::dark (0xff050607));
        livewave::draw (g, *take.wave, box.withTrimmedTop (strip.getHeight() + 1.0f).reduced (0, 2), x0, p.at, p.len, (x1 - x0) / p.len, Colour (0xffff8a80).withAlpha (0.85f * a), hot, ! p.old);
        g.setColour (red.withAlpha (0.7f * a)); g.drawRect (box, 1.0f);
    }
    return true;
}

/* REC: the take grows on its track while it is played - a red box from where REC started, the notes inside */
void Arrange::paintLive (Graphics& g)
{
    if (recFrom < 0) return;
    const double now = playBeat();
    auto ts = s.tracks();
    Graphics::ScopedSaveState ss (g);
    g.reduceClipRegion (lanes());
    for (int i = 0; i < ts.size(); ++i)
    {
        auto* t = ts[i];
        int lo = 128, hi = -1;
        for (auto& l : live) if (l.t == t) { lo = jmin (lo, l.note); hi = jmax (hi, l.note); }
        if (hi < 0 && ! s.isArmed (*t)) continue;
        if (paintLiveWave (g, i)) continue;
        auto row = rowOf (i).toFloat().reduced (0, 3);
        if (row.getHeight() < 6) continue;
        const float x0 = beatToX (recFrom), x1 = beatToX (now);
        if (x1 <= x0) continue;
        auto box = Rectangle<float> (x0, row.getY(), x1 - x0, row.getHeight());
        g.setColour (Colour (0xffe0483e).withAlpha (0.16f));
        g.fillRoundedRectangle (box, 4);
        g.setColour (Colour (0xffe0483e).withAlpha (0.7f));
        g.drawRoundedRectangle (box.reduced (0.5f), 4, 1);
        if (hi < 0) continue;
        lo = jmin (lo, hi - 11); hi = jmax (hi, lo + 11);   /* at least an octave tall, so single notes don't fill the row */
        const float nh = jmax (2.0f, (row.getHeight() - 8) / (float) (hi - lo + 1));
        g.setColour (Colour (0xffff8a80));
        for (auto& l : live)
            if (l.t == t)
            {
                const float a = beatToX (l.from), b = beatToX (l.to < 0 ? now : l.to);
                const float y = row.getBottom() - 4 - (float) (l.note - lo + 1) * nh;
                g.fillRect (a, y, jmax (2.0f, b - a), jmax (1.5f, nh - 1));
            }
    }
}

void Arrange::paintClip (Graphics& g, te::Clip& c, Rectangle<float> r, bool selected)
{
    using namespace theme;
    auto* at = dynamic_cast<te::AudioTrack*> (c.getTrack());
    Colour col = Session::clipColour (c, at != nullptr ? s.colourOf (*at) : GLOW);
    if (c.isMuted()) col = Colour (0xff5a5d63);   /* muted: grey, like Cubase */
    /* a clip is a lit panel behind smoked glass: the colour muted and a little different on every clip, the name
       strip glowing from within, the body darker towards the bottom, a few specks of dust */
    const uint32 seed = (uint32) c.itemID.getRawID();
    if (! c.isMuted()) col = lampTint (col.withSaturation (col.getSaturation() * 0.78f), seed, 0);
    auto shape = chamfer (r, 5);
    g.setGradientFill (ColourGradient (col.withAlpha (selected ? 0.42f : 0.28f), 0, r.getY(), col.withAlpha (selected ? 0.24f : 0.13f), 0, r.getBottom(), false));
    g.fillPath (shape);
    auto strip = r.withHeight (14).withTrimmedRight (5);
    g.setColour (col.withMultipliedBrightness (0.78f).withAlpha (selected ? 1.0f : 0.88f));
    g.fillRect (strip);
    g.setGradientFill (ColourGradient (col.interpolatedWith (Colours::white, 0.22f).withAlpha (0.55f), strip.getX() + strip.getWidth() * 0.3f, strip.getCentreY(),
                                       col.withAlpha (0.0f), strip.getRight(), strip.getCentreY(), true));
    g.fillRect (strip);
    g.setColour (selected ? Colours::white.withAlpha (0.9f) : col.withAlpha (0.75f));
    g.strokePath (shape, PathStrokeType (selected ? 1.5f : 1.0f));
    print (g, c.getName(), r.withHeight (14).reduced (5, 0), Justification::centredLeft, 10.5f, theme::dark (0xff050607));
    if (auto* fl = c.getPluginList(); fl != nullptr && fl->size() > 0)   /* CLIP FX: a small tag in the clip's corner */
    {
        auto tag = r.withHeight (14).removeFromRight (30).reduced (3, 2);
        g.setColour (theme::dark (0xff050607).withAlpha (0.55f)); g.fillRoundedRectangle (tag, 2.0f);
        print (g, "FX", tag, Justification::centred, 9.5f, WARN);
    }
    if (r.getWidth() > 30) dust (g, r.withTrimmedTop (15).reduced (2), seed, 0.6f);

    auto body = r.withTrimmedTop (15).reduced (3, 2);
    if (auto* mc = dynamic_cast<te::MidiClip*> (&c))
    {
        ignoreUnused (mc);
        g.setColour (col.interpolatedWith (Colours::white, 0.55f).withAlpha (0.88f));   /* the notes glow in the clip's light */
        Graphics::ScopedSaveState clip (g);
        g.reduceClipRegion (body.toNearestInt());   /* never drawn outside the clip */
        eachMark (c, r, body, [&g] (double, double, Rectangle<float> m) { g.fillRect (m); });
    }
    else if (auto* ac = dynamic_cast<te::AudioClipBase*> (&c))
    {
        auto& th = thumbs[c.itemID];
        auto file = ac->getPlaybackFile();
        if (th == nullptr) th = std::make_unique<te::SmartThumbnail> (s.engine, file, *this, s.edit.get());
        const auto pos = c.getPosition();
        g.setColour (TEXT.withAlpha (0.85f));
        if (const auto* w = th->getNumSamplesFinished() <= 0 ? fresh.of (file.getFile()) : nullptr)      /* just recorded: its own wave comes in a moment */
            livewave::draw (g, *w, body, body.getX(), pos.getOffset().inSeconds(), pos.getLength().inSeconds(), body.getWidth() / jmax (0.001, pos.getLength().inSeconds()), TEXT.withAlpha (0.85f), TEXT, false);
        else th->drawChannels (g, body.toNearestInt(), te::TimeRange (te::TimePosition() + pos.getOffset(), pos.getLength()), juce::Decibels::decibelsToGain (ac->getGainDB()));
        /* fades: the faded corner shaded under a curve, a handle at its end; gain: a handle in the middle */
        const float fi = fadeW (c, true), fo = fadeW (c, false);
        g.setColour (Colour (0x70000000));
        if (fi > 1.0f) { Path p; p.startNewSubPath (r.getX(), r.getBottom()); p.quadraticTo (r.getX() + fi * 0.2f, r.getY() + 14, r.getX() + fi, r.getY() + 14); p.lineTo (r.getX(), r.getY() + 14); p.closeSubPath(); g.fillPath (p);
                         g.setColour (TEXT.withAlpha (0.7f)); Path l; l.startNewSubPath (r.getX(), r.getBottom()); l.quadraticTo (r.getX() + fi * 0.2f, r.getY() + 14, r.getX() + fi, r.getY() + 14); g.strokePath (l, PathStrokeType (1.2f)); g.setColour (Colour (0x70000000)); }
        if (fo > 1.0f) { Path p; p.startNewSubPath (r.getRight(), r.getBottom()); p.quadraticTo (r.getRight() - fo * 0.2f, r.getY() + 14, r.getRight() - fo, r.getY() + 14); p.lineTo (r.getRight(), r.getY() + 14); p.closeSubPath(); g.fillPath (p);
                         g.setColour (TEXT.withAlpha (0.7f)); Path l; l.startNewSubPath (r.getRight(), r.getBottom()); l.quadraticTo (r.getRight() - fo * 0.2f, r.getY() + 14, r.getRight() - fo, r.getY() + 14); g.strokePath (l, PathStrokeType (1.2f)); }
        if (r.getWidth() > 40.0f)
        {
            g.setColour (TEXT);
            g.fillRect (r.getX() + fi - 3.0f, r.getY() + 15.0f, 6.0f, 6.0f);
            g.fillRect (r.getRight() - fo - 3.0f, r.getY() + 15.0f, 6.0f, 6.0f);
            g.fillEllipse (r.getCentreX() - 3.0f, r.getY() + 15.0f, 6.0f, 6.0f);
            if (std::abs (ac->getGainDB()) > 0.05f)
                print (g, (ac->getGainDB() > 0 ? "+" : "") + String (ac->getGainDB(), 1) + " dB", Rectangle<float> (r.getCentreX() - 40, r.getY() + 20, 80, 12), Justification::centred, 10.0f, TEXT);
        }
    }
    else
    {
        g.setColour (TEXT.withAlpha (0.8f));
        eachMark (c, r, body, [&g] (double, double, Rectangle<float> m) { g.fillRect (m); });
    }
}

void Arrange::glideHead (bool atOnce)
{
    const bool ghost = headHand.moved && clock.playing;      /* taken elsewhere while the song plays: around the place in the hand */
    if (headHand.glide (ghost ? headHand.at : playBeat(), ghost || ! clock.playing || s.follow(), (float) headerW, minPx, maxPx, pxPerBeat, scrollBeats, atOnce))
    {
        syncBars();
        Component::repaint (getLocalBounds().withTrimmedLeft (headerW - 2));      /* the headers on the left stand still */
    }
}

/* on the playhead: its grip in the ruler, its line further down - where a clip's edge, a fade, a take or a curve lies under it, those win */
bool Arrange::onHead (Point<float> p) const
{
    if (geo || passHead || s.edit == nullptr || s.edit->getTransport().isRecording() || s.countingIn()) return false;
    const float x = headX(), d = std::abs (p.x - x);
    if (x < (float) headerW - 0.5f || x > (float) headerW + viewW() || p.x < (float) headerW) return false;
    if (p.y < (float) timeH())
    {
        const auto lb = loopBar();
        if (lb.getWidth() > 2 && lb.expanded (0, 1).contains (p) && (p.x < lb.getX() + 7 || p.x > lb.getRight() - 7)) return false;
        return d <= 6.0f;
    }
    if (d > 4.0f || tool != select) return false;
    if (p.y >= (float) rulerH())
    {
        const int r = rowAt ((int) p.y);
        if (rowEdgeAt (p) >= 0 || takeAt (p.toInt()) != nullptr || (r >= 0 && r < s.tracks().size() && laneH (r) > 0 && p.y >= (float) laneOf (r).getY())) return false;
    }
    const auto g = grabAt (p);
    return g == Grab::none || g == Grab::clips || g == Grab::sec || g == Grab::chord;
}

void Arrange::mouseDown (const MouseEvent& e)
{
    grabKeyboardFocus();
    headHand.drop();
    if (e.mods.isLeftButtonDown() && ! e.mods.isPopupMenu() && ! e.mods.isCtrlDown() && ! e.mods.isCommandDown() && ! e.mods.isAltDown() && e.getNumberOfClicks() < 2 && onHead (e.position)) { headHand.grab (e.position); repaint(); return; }
    auto ts = s.tracks();
    const int row = rowAt (e.y);

    grab = Grab::none;
    grabClips.clear();
    edgeRow = -1;
    s.headPicked = {}; takePicked = {}; takeHand = {}; takeMoved = false; dropNew = false; patRow = -1;
    if (e.getNumberOfClicks() < 2 && lowerOpen) lowerWasOpen = lowerOpen();
    if (! e.mods.isPopupMenu() || e.mods.isCtrlDown())
        if (const int er = rowEdgeAt (e.position); er >= 0 && ! e.mods.isRightButtonDown()) { edgeRow = er; edgeH = rowH (er); return; }
    if (compact && snapChip().contains (e.position)) { s.setSnap (! s.snapOn()); repaint(); return; }
    if (compact && gridChip().contains (e.position)) { gridMenu(); return; }
    autoRow = autoPoint = penRow = -1;
    if (row >= 0 && row < ts.size() && ! compact)
    {
        auto* t = ts[row];
        if (autoChip (row).contains (e.position)) { t->state.setProperty ("d4wnAuto", ! autoShown (*t), nullptr); repaint(); return; }
        if (laneH (row) > 0 && e.y >= laneOf (row).getY())
        {
            if (e.x < headerW) { autoMenu (*t); return; }
            auto* a = autoParam (*t);
            if (a == nullptr) return;
            if (tool == draw && ! e.mods.isPopupMenu() && ! e.mods.isAltDown()) { penRow = row; drawAuto (row, e.position, true); return; }   /* the pencil: draw a curve */
            const int pt = autoAt (row, e.position);
            auto* um = &s.edit->getUndoManager();
            if (e.mods.isPopupMenu() || e.mods.isAltDown()) { if (pt >= 0) a->getCurve().removePoint (pt, um); else if (e.mods.isPopupMenu()) autoMenu (*t); repaint(); return; }
            auto in = laneOf (row).toFloat().reduced (0, 5);
            const double b = jmax (0.0, e.mods.isShiftDown() ? xToBeat (e.position.x) : s.snapBeat (xToBeat (e.position.x)));
            const float v = a->valueRange.convertFrom0to1 (jlimit (0.0f, 1.0f, (in.getBottom() - e.position.y) / in.getHeight()));
            autoRow = row;
            autoPoint = pt >= 0 ? pt : a->getCurve().addPoint (s.edit->tempoSequence.toTime (te::BeatPosition::fromBeats (b)), v, 0.0f, um);
            repaint();
            return;
        }
    }
    if (e.y >= chordY() && e.y < rulerH() && e.x >= headerW)
    {
        int ci = -1;
        const auto gr = grabAt (e.position, nullptr, nullptr, &ci);
        if (e.mods.isPopupMenu()) { chordMenu (ci); return; }
        if (ci >= 0)
        {
            auto cs = s.chords();
            grab = gr; grabChord = ci;
            grabStart = cs[ci].start; grabEnd = cs[ci].start + cs[ci].len;
            grabOffset = xToBeat (e.position.x) - grabStart;
        }
        return;
    }
    if (e.y >= timeH() && e.y < chordY() && e.x >= headerW)
    {
        if (auto* sec = sectionAt (e.position))
        {
            if (e.mods.isPopupMenu())
            {
                /* swapping works with a section right next to it: both trade places with all their music */
                auto all = s.sections();
                const int i = all.indexOf (sec);
                auto touches = [&] (int a, int b) { return isPositiveAndBelow (a, all.size()) && isPositiveAndBelow (b, all.size())
                                                        && std::abs ((all[a]->getEditTimeRange().getEnd() - all[b]->getEditTimeRange().getStart()).inSeconds()) < 1.0e-3; };
                PopupMenu m;
                m.addItem ("Loop this section", [this, sec] { s.loopSection (*sec); });
                m.addItem ("Duplicate (with its music)", [this, sec] { s.duplicateSection (*sec); });
                m.addItem ("Swap with the one before (with the music)", touches (i - 1, i), false, [this, sec] { s.moveSection (*sec, false); });
                m.addItem ("Swap with the one after (with the music)", touches (i, i + 1), false, [this, sec] { s.moveSection (*sec, true); });
                m.addItem ("Rename ...", [this, sec] {
                    auto* w = new AlertWindow ("Rename section", {}, MessageBoxIconType::NoIcon);
                    w->addTextEditor ("n", sec->getName());
                    w->addButton ("OK", 1, KeyPress (KeyPress::returnKey));
                    w->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));
                    w->enterModalState (true, ModalCallbackFunction::create ([this, sec, w] (int r) { if (r == 1) { sec->setName (w->getTextEditorContents ("n").toUpperCase()); s.changed(); } }), true);
                });
                m.addSeparator();
                m.addItem ("Delete with everything in it", [this, sec] { s.deleteSection (*sec); });
                m.showMenuAsync ({});
            }
            else
            {
                /* drag: the section moves (only the marker), its edges change its length; a click loops it */
                grab = grabAt (e.position);
                grabSec = sec;
                grabStart = beatOf (*s.edit, sec->getEditTimeRange().getStart());
                grabEnd = beatOf (*s.edit, sec->getEditTimeRange().getEnd());
                grabOffset = xToBeat (e.position.x) - grabStart;
            }
        }
        return;
    }
    if (e.y < timeH() && e.x >= headerW)
    {
        if (e.mods.isPopupMenu()) { rulerMenu (xToBeat ((float) e.x)); return; }
        /* on the loop bar: its edges change it, its middle moves it; a click on it switches the loop on / off */
        if (auto lb = loopBar(); lb.expanded (0, 1).contains (e.position) && lb.getWidth() > 2)
        {
            auto& tr = s.edit->getTransport();
            loopMoves = false;
            loopGrab = e.position.x < lb.getX() + 7 ? 1 : e.position.x > lb.getRight() - 7 ? 2 : 3;
            loopA = beatOf (*s.edit, tr.getLoopRange().getStart());
            loopB = beatOf (*s.edit, tr.getLoopRange().getEnd());
            rulerDown = xToBeat ((float) e.x);
            return;
        }
        /* click: the playhead goes there. Drag like Cubase: down zooms in, up zooms out, left/right pulls the song along
           (the bar you grabbed stays under the mouse). Ctrl+drag (or Alt): a new loop range */
        rulerDown = xToBeat ((float) e.x);
        if (e.mods.isCommandDown() || e.mods.isCtrlDown() || e.mods.isAltDown()) draggingRuler = true;
        else { rulerZoom = true; zoomAnchor = rulerDown; zoomPx = pxPerBeat; }
        {
            /* SNAP on: the playhead lands on the nearest grid line (a click just before bar 9 starts on 9, so
               pattern plugins start their bar in time) */
            double at = rulerDown;
            at = s.snapBeat (at);
            s.edit->getTransport().setPosition (s.edit->tempoSequence.toTime (te::BeatPosition::fromBeats (jmax (0.0, at))));
        }
        return;
    }
    if (auto* gr = groupAt (e.y))
    {
        if (e.mods.isPopupMenu()) { groupMenu (*gr); return; }
        if (groupButton (*gr, 1).contains (e.position)) { gr->setMute (! gr->isMuted (false)); repaint(); return; }
        if (groupButton (*gr, 2).contains (e.position)) { gr->setSolo (! gr->isSolo (false)); repaint(); return; }
        if (e.x < headerW && (groupButton (*gr, 0).contains (e.position) || e.getNumberOfClicks() > 1)) s.setGroupClosed (*gr, ! s.groupClosed (*gr));
        repaint();
        return;
    }
    if (bool x = false; auto* take = takeOfHead (e.getPosition(), &x))
    {
        takePicked = take->itemID;
        if (e.mods.isPopupMenu()) takeMenu (*take);
        else if (x) { takePicked = {}; s.deleteTake (*take); s.say ("The take is deleted - Ctrl+Z brings it back"); }
        else s.compWholeTake (*take);
        repaint();
        return;
    }
    if (e.x < headerW)
    {
        if (addButton().contains (e.getPosition())) { host.askNewTrack(); return; }
        auto* t = ts[row];
        if (t == nullptr) return;
        for (int b = 0; b < headerButtons (row); ++b)
            if (headerButton (row, b).contains (e.position))
            {
                if (b == 0) t->setMute (! t->isMuted (false));
                if (b == 1) t->setSolo (! t->isSolo (false));
                if (b == 2) s.setArmed (*t, ! s.isArmed (*t));
                if (b == 3)
                {
                    if (e.mods.isPopupMenu()) { PopupMenu mo; monitorMenu (mo, s, *t); mo.showMenuAsync ({}); }
                    else s.setMonitor (*t, s.monitorOf (*t) == Session::monitorOn ? Session::monitorArmed : Session::monitorOn);
                }
                repaint();
                return;
            }
        if (soundChip (row).contains (e.position) && ! e.mods.isPopupMenu()) { if (e.getNumberOfClicks() < 2 && pressSound) pressSound (*t); repaint(); return; }
        s.selectTrack (t);
        if (! s.selectedClips().isEmpty()) s.selectOnly (nullptr);
        s.headPicked = t->itemID;                       /* Del: this track */
        if (! e.mods.isPopupMenu()) headerDrag = row;   /* drag a header up or down: the track moves (Cubase) */
        if (e.mods.isPopupMenu())
        {
            PopupMenu m;
            m.addItem ("Open instrument", instrumentOf (*t) != nullptr, false, [t] { if (auto* p = instrumentOf (*t)) openPluginWindow (*p); });
            if (! Session::isInstrumentTrack (*t) && t != s.beatTrack())
            {
                PopupMenu in;
                inputsMenu (in, s, *t, {});
                m.addSubMenu ("Input", in, in.getNumItems() > 0);
                PopupMenu mo; monitorMenu (mo, s, *t); m.addSubMenu ("Monitor (hear the input)", mo);
            }
            else
            {
                PopupMenu in; keysMenu (in, s, *t, {}); m.addSubMenu ("Keyboard", in);
                if (! s.isRack (*t)) { PopupMenu with; layerMenu (with, s, *t, {}); m.addSubMenu ("Layer with track", with); }
            }
            if (Session::isHardware (*t))
            {
                PopupMenu a, b, c;
                extmenu::ports (a, s, *t, {}); extmenu::channels (b, s, *t, {}); extmenu::inputs (c, s, *t, {});
                m.addSubMenu ("MIDI port", a); m.addSubMenu ("Channel", b); m.addSubMenu ("Sound in", c);
            }
            m.addItem ("Rename...", [this, t] {
                auto* w = new AlertWindow ("Rename track", {}, MessageBoxIconType::NoIcon);
                w->addTextEditor ("n", t->getName());
                w->addButton ("OK", 1, KeyPress (KeyPress::returnKey));
                w->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));
                w->enterModalState (true, ModalCallbackFunction::create ([this, t, w] (int r) { if (r == 1) { t->setName (w->getTextEditorContents ("n")); s.changed(); } }), true);
            });
            {
                /* the track's colour: its header, its clips (those without their own colour) and its mixer strip */
                PopupMenu col;
                for (int i = 0; i < 12; ++i)
                {
                    PopupMenu::Item it (String (CharPointer_UTF8 ("\xe2\x96\xa0  ")) + "Colour " + String (i + 1));
                    it.setColour (theme::trackColour (i)).setTicked (t->getColour() == theme::trackColour (i))
                      .setAction ([this, t, i] { t->setColour (theme::trackColour (i)); s.changed(); repaint(); });
                    col.addItem (std::move (it));
                }
                m.addSubMenu ("Colour", col);
            }
            m.addItem ("Duplicate track", t != s.beatTrack(), false, [this, t] {
                if (auto nt = s.edit->copyTrack (t, Session::after (*t))) { nt->setName (t->getName() + " 2"); s.changed(); }
            });
            if (! compact) m.addSubMenu ("Track height", heightMenu (*t));
            m.addItem ("Takes (comping lanes)", ! compact, (bool) t->state.getProperty ("d4wnTakes", false), [this, t] { s.showTakes (*t, ! (bool) t->state.getProperty ("d4wnTakes", false)); repaint(); });
            {
                PopupMenu gm;
                gm.addItem ("New group with this track", [this, t] { s.makeGroup ({ t }, "GROUP"); repaint(); });
                Array<te::AudioTrack*> clipTracks;
                for (auto* c : s.selectedClips()) if (auto* ct = dynamic_cast<te::AudioTrack*> (c->getTrack())) clipTracks.addIfNotAlreadyThere (ct);
                if (clipTracks.size() > 1)
                    gm.addItem ("New group with the tracks of the selected clips (" + String (clipTracks.size()) + ")", [this, clipTracks] { s.makeGroup (clipTracks, "GROUP"); repaint(); });
                for (auto* gr : s.groups())
                    if (s.groupOf (*t) != gr)
                    {
                        te::FolderTrack::Ptr keep (gr);
                        gm.addItem ("Into " + gr->getName(), [this, t, keep] { s.addToGroup (*t, *keep); repaint(); });
                    }
                if (s.groupOf (*t) != nullptr) gm.addItem ("Take out of the group", [this, t] { s.leaveGroup (*t); repaint(); });
                m.addSubMenu ("Group", gm);
            }
            {
                PopupMenu tp;
                tp.addItem ("Save this track as a preset ...", [this, t] {
                    auto* w = new AlertWindow ("Track preset", "Its instrument, effects and mixer settings, without the clips", MessageBoxIconType::NoIcon);
                    w->addTextEditor ("n", t->getName());
                    w->addButton ("SAVE", 1, KeyPress (KeyPress::returnKey));
                    w->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));
                    w->enterModalState (true, ModalCallbackFunction::create ([this, t, w] (int r) { if (r == 1) s.saveTrackPreset (*t, w->getTextEditorContents ("n")); }), true);
                });
                auto presets = Session::trackPresetFolder().findChildFiles (File::findFiles, false, "*.d4track");
                presets.sort();
                if (! presets.isEmpty()) tp.addSeparator();
                for (auto& f : presets) tp.addItem ("New track: " + f.getFileNameWithoutExtension(), [this, f] { s.loadTrackPreset (f); });
                m.addSubMenu ("Track preset", tp);
            }
            if (s.isInstrumentTrack (*t) || s.isRack (*t))   /* another synth on this track: clips, effects and mixer stay */
                m.addItem ("Change instrument ...", [this, id = t->itemID] {
                    host.showInstrumentMenu ([this, id] (const PluginDescription* d) {
                        if (auto* tr = dynamic_cast<te::AudioTrack*> (te::findTrackForID (*s.edit, id))) s.setInstrument (*tr, d);
                    });
                });
            m.addItem (Session::isHardware (*t) ? "Record its sound (the song plays once)" : "Bounce to audio (the original is muted)", ! s.exporting(), false, [this, t] { s.bounceInPlace (*t); });
            m.addSeparator();
            m.addItem ("Delete track\tDel", [this, t] { s.deleteTrack (t); });
            if (s.isRack (*t)) m.addItem ("Every drum to its own channel (in a group)", [this, t] { s.selectTrack (t); s.rackToChannels(); });
            m.showMenuAsync ({});
        }
        else if (! compact && ! geo && synthShown && synthShown())      /* a click only selects; a synth that is open below becomes this track's */
        {
            if (auto* p = instrumentOf (*t)) openPluginWindow (*p);
        }
        return;
    }

    if (auto* take = takeAt (e.getPosition()))
    {
        takePicked = take->itemID;
        if (e.mods.isPopupMenu()) { takeMenu (*take); return; }
        const double at = jmax (0.0, snapX ((float) e.x, e.mods.isShiftDown()));
        if (tool == split || (tool == select && e.mods.isAltDown())) { s.splitClipsAt (at, take); repaint(); return; }
        if (tool == erase) { takePicked = {}; s.deleteTake (*take); repaint(); return; }
        takeHand = take->itemID; takeA = takeB = at;   /* a click or a stretch: mouseUp knows */
        return;
    }
    auto* t = ts[row];
    if (t == nullptr) return;
    grabKeyboardFocus();
    /* the tools 1-8 (Cubase): what a click does depends on the tool */
    {
        auto* hit = clipAt (e.getPosition(), t);
        const double b = jmax (0.0, snapX ((float) e.x, e.mods.isShiftDown()));
        if (e.mods.isPopupMenu() && tool == range && hasRange()) { rangeMenu(); return; }
        if (e.mods.isPopupMenu() && tool == zoom) { zoomAt ((float) e.x, 0.5f); return; }
        if (! e.mods.isPopupMenu() && tool != select)
        {
            switch (tool)
            {
                case range: rangeAnchor = rangeA = rangeB = b; rangeR0 = rangeR1 = row; ranging = true; repaint(); return;
                case split: if (hit != nullptr) s.splitClipsAt (b, hit); return;
                case glue:  if (hit != nullptr && ! s.glueToNext (*hit)) say ("GLUE: no clip to join after this one"); return;
                case erase: swept.clear(); sweeping = true; sweep (e.getPosition()); return;
                case mute:  swept.clear(); sweeping = true; sweepMute = hit == nullptr || ! hit->isMuted(); sweep (e.getPosition()); return;
                case zoom:  zoomAt ((float) e.x, e.mods.isAltDown() ? 0.5f : 2.0f); return;
                case draw:
                    if (hit != nullptr) { s.selectOnly (hit); if (auto* mc = dynamic_cast<te::MidiClip*> (hit)) s.selectClip (mc); return; }
                    if (t == s.beatTrack() && ! geo) { say ("DRAW: the beat track gets its patterns from BEAT"); return; }
                    drawRow = row; drawA = drawB = b; repaint(); return;
                default: break;
            }
        }
    }
    if (auto* c = clipAt (e.getPosition(), t))
    {
        const bool ctrl = e.mods.isCommandDown() || e.mods.isCtrlDown();
        if (ctrl && ! e.mods.isPopupMenu()) { s.toggleClipSelected (c); return; }      /* ctrl+click: add / take away */
        /* shift+click: add to the selection (and drag them all on); a selected one stays selected */
        if (e.mods.isShiftDown() && ! e.mods.isPopupMenu() && ! s.isClipSelected (c)) s.toggleClipSelected (c);
        if (! s.isClipSelected (c)) s.selectOnly (c);
        if (auto* mc = dynamic_cast<te::MidiClip*> (c)) s.selectClip (mc);
        else { if (s.selectedClip() != nullptr) s.selectClip (nullptr); s.selectTrack (t); }      /* (else NOTES would go on showing the clip before) */
        if (e.mods.isPopupMenu()) { clipMenu(); return; }
        if (clipTouched && ! geo) clipTouched (*c, false);
        grab = grabAt (e.position);
        if (grab == Grab::fadeIn || grab == Grab::fadeOut || grab == Grab::gain)
        {
            dragClip = c;
            if (auto* ac = dynamic_cast<te::AudioClipBase*> (c))
            {
                fadeStart = (grab == Grab::fadeIn ? ac->getFadeIn() : ac->getFadeOut()).inSeconds();
                gainStart = ac->getGainDB();
            }
            return;
        }
        if (grab == Grab::clipR && e.mods.isAltDown())
        {
            /* alt + the right edge: TIME STRETCH - MIDI notes scale with it, audio changes tempo and keeps its pitch */
            stretching = true; stretchClip = c;
            grabStart = beatOf (*s.edit, c->getEditTimeRange().getStart());
            stretchLen = beatOf (*s.edit, c->getEditTimeRange().getEnd()) - grabStart;
            return;
        }
        if (grab == Grab::clipL || grab == Grab::clipR)
        {
            /* an edge: every selected clip gets longer or shorter by the same amount (Cubase) */
            for (auto* x : s.selectedClips())
                grabClips.push_back ({ x, beatOf (*s.edit, x->getEditTimeRange().getStart()), beatOf (*s.edit, x->getEditTimeRange().getEnd()) });
            grabStart = beatOf (*s.edit, c->getEditTimeRange().getStart());
            grabEnd = beatOf (*s.edit, c->getEditTimeRange().getEnd());
            return;
        }
        grab = Grab::clips;
        dragClip = c;
        dragOffset = xToBeat ((float) e.x) - beatOf (*s.edit, c->getEditTimeRange().getStart());
        dragStarts.clear();
        dragHome.clear();
        for (auto* x : s.selectedClips()) { dragStarts.push_back ({ x, beatOf (*s.edit, x->getEditTimeRange().getStart()) }); dragHome.push_back (dynamic_cast<te::AudioTrack*> (x->getTrack())); }
        dragCopied = false;
    }
    else
    {
        if (e.mods.isPopupMenu()) { clipMenu(); return; }
        s.selectOnly (nullptr);
        s.selectClip (nullptr);
        s.selectTrack (t);
        band = { e.getPosition(), e.getPosition() };   /* drag on empty space: a selection frame */
        banding = true;
    }
}

void Arrange::clipMenu()
{
    const bool any = ! s.selectedClips().isEmpty();
    bool midi = false;
    for (auto* c : s.selectedClips()) midi = midi || dynamic_cast<te::MidiClip*> (c) != nullptr;
    PopupMenu m;
    m.addItem ("Cut\tCtrl+X", any, false, [this] { s.cutClips(); });
    m.addItem ("Copy\tCtrl+C", any, false, [this] { s.copyClips(); });
    m.addItem ("Paste at playhead\tCtrl+V", s.hasClipboard(), false, [this] { s.pasteClips(); });
    m.addItem ("Duplicate\tCtrl+D", any, false, [this] { s.duplicateClips (1); });
    PopupMenu rep;
    for (int n : { 2, 3, 4, 8, 16 }) rep.addItem (String (n) + " times", [this, n] { s.duplicateClips (n); });
    m.addSubMenu ("Repeat", rep, any);
    m.addSeparator();
    m.addItem ("Split at playhead\tAlt+X", [this] { s.splitClipsAtPlayhead(); });
    m.addItem ("Merge into one clip\tCtrl+J", s.mergeable() > 1, false, [this] { s.glueClips(); });
    m.addItem ("Mute / unmute\tShift+M", any, false, [this] { s.muteClips(); });
    m.addItem ("Delete\tDel", any, false, [this] { s.deleteClips(); });
    m.addItem ("Into the live slots", any, false, [this] { s.clipsToSlots(); });   /* each into its track's first free slot */
    if (s.selectedClips().size() == 1) if (auto* sc = dynamic_cast<te::StepClip*> (s.selectedClips()[0]))
        m.addItem ("Steps into notes (for the key editor)", ! Session::isEmptyPattern (*sc), false, [this, id = sc->itemID] {
            if (auto* x = dynamic_cast<te::StepClip*> (te::findClipForID (*s.edit, id))) if (auto* on = dynamic_cast<te::AudioTrack*> (x->getTrack())) if (auto* n = s.patternToNotes (*x, *on)) if (clipTouched) clipTouched (*n, true); });
    if (midi)
    {
        m.addSeparator();
        PopupMenu q;
        for (auto [name, g] : { std::pair<const char*, double> { "1/4", 1.0 }, { "1/8", 0.5 }, { "1/16", 0.25 }, { "1/32", 0.125 } })
            q.addItem (name, [this, g] { s.quantizeClips (g); });
        m.addSubMenu ("Quantize", q);
        PopupMenu sw;
        for (int pc : { 15, 30, 50, 75 })
            sw.addItem ("16ths " + String (pc) + " %", [this, pc] { s.swingClips (0.25, pc / 100.0); });
        for (int pc : { 30, 50 })
            sw.addItem ("8ths " + String (pc) + " %", [this, pc] { s.swingClips (0.5, pc / 100.0); });
        m.addSubMenu ("Swing", sw);
        PopupMenu tr;
        for (int st : { 12, 7, 5, 1, -1, -5, -7, -12 }) tr.addItem ((st > 0 ? "+" : "") + String (st) + (std::abs (st) == 12 ? " (octave)" : ""), [this, st] { s.transposeClips (st); });
        m.addSubMenu ("Transpose", tr);
        m.addItem ("Legato", [this] { s.legatoClips(); });
    }
    if (any)
    {
        /* CLIP FX: an audio clip / sample carries its own chain; a MIDI clip moves onto a copy of its track */
        m.addSeparator();
        auto* c0 = s.selectedClips().getFirst();
        if (auto* list = c0->getPluginList())
        {
            PopupMenu fx;
            fx.addItem ("+ Add an effect to this clip ...", [this, c0] {
                host.showEffectMenu ([this, c0] (const PluginDescription& d) { if (auto* p = s.addClipEffect (*c0, d)) openPluginWindow (*p); repaint(); });
            });
            for (auto* p : *list)
            {
                te::Plugin::Ptr keep (p);
                PopupMenu one;
                one.addItem ("Open", [keep] { openPluginWindow (*keep); });
                one.addItem (keep->isEnabled() ? "Bypass" : "Turn on", [this, keep] { keep->setEnabled (! keep->isEnabled()); s.changed(); repaint(); });
                one.addItem ("Remove", [this, keep] { keep->deleteFromParent(); s.changed(); repaint(); });
                fx.addSubMenu (p->getName() + (p->isEnabled() ? "" : "  (bypassed)"), one);
            }
            m.addSubMenu ("CLIP FX" + (list->size() > 0 ? "  (" + String (list->size()) + ")" : String()), fx);
        }
        else if (dynamic_cast<te::MidiClip*> (c0) != nullptr)
            m.addItem ("CLIP FX: own track for this clip", [this, c0] { s.clipOnOwnTrack (*c0); repaint(); });
        auto* c = s.selectedClips().getFirst();
        m.addItem ("Rename ...", [this, c] {
            auto* w = new AlertWindow ("Rename clip", {}, MessageBoxIconType::NoIcon);
            w->addTextEditor ("n", c->getName());
            w->addButton ("OK", 1, KeyPress (KeyPress::returnKey));
            w->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));
            w->enterModalState (true, ModalCallbackFunction::create ([this, c, w] (int r) { if (r == 1) { c->setName (w->getTextEditorContents ("n")); s.changed(); } }), true);
        });
        PopupMenu col;
        for (int i = 0; i < 12; ++i)
            col.addColouredItem (100 + i, "Colour " + String (i + 1), theme::trackColour (i), true, false, nullptr);
        col.addItem ("Track colour", [this] { for (auto* x : s.selectedClips()) x->setColour ({}); s.changed(); });
        m.addSubMenu ("Colour", col);
    }
    m.showMenuAsync ({}, [this] (int r) { if (r >= 100 && r < 112) { for (auto* x : s.selectedClips()) x->setColour (theme::trackColour (r - 100)); s.changed(); } });
}

/* up to the top bar with a clip: it goes back where it was and a copy travels on, over LIVE and into a slot */
bool Arrange::dragToLive (const MouseEvent& e)
{
    auto* main = findParentComponentOfClass<MainView>();
    if (main == nullptr || dragClip == nullptr || dragCopied || grab != Grab::clips || e.getEventRelativeTo (main).y > 60) return false;
    for (size_t i = 0; i < dragStarts.size(); ++i)
    {
        auto& [c, b] = dragStarts[i];
        if (i < dragHome.size() && dragHome[i] != nullptr && c->getTrack() != dragHome[i]) c->moveTo (*dragHome[i]);
        c->setStart (s.edit->tempoSequence.toTime (te::BeatPosition::fromBeats (b)), false, true);
    }
    const String id = "clip:" + dragClip->itemID.toString();
    Image im (Image::ARGB, 130, 38, true);
    Graphics g (im);
    if (auto* t = dynamic_cast<te::AudioTrack*> (dragClip->getTrack())) g.setColour (s.colourOf (*t).withAlpha (0.85f));
    g.fillPath (theme::chamfer (im.getBounds().toFloat(), 5));
    theme::print (g, dragClip->getName(), im.getBounds().toFloat().reduced (8, 0), Justification::centredLeft, 11.5f, theme::dark (0xff050607));
    dragClip = nullptr; dragStarts.clear(); grab = Grab::none;
    handedOver = true;
    main->startDragging (id, this, ScaledImage (im));
    s.say ("Over LIVE, then onto a slot");
    repaint();
    return true;
}

void Arrange::mouseDrag (const MouseEvent& e)
{
    if (headHand.on)
    {
        const bool first = ! headHand.used(), zoomed = headHand.zooming();
        if (! headHand.feel (e.position, headHand.moved && clock.playing ? beatToX (headHand.at) : headX(), pxPerBeat)) return;
        if (first) beginDragAutoRepeat (16);       /* held still at the edge the song goes on moving, a zoom runs out softly */
        if (headHand.zooming())
        {
            /* the top of the screen is no end: the mouse goes on */
            if (! zoomed) { auto m = e.source; m.enableUnboundedMouseMovement (true, true); }
            glideHead();
            return;
        }
        headHand.drag (s, e.position.x, e.mods.isShiftDown(), (float) headerW, viewW(), pxPerBeat, scrollBeats);
        syncBars(); repaint();
        return;
    }
    if (handedOver || dragToLive (e)) return;
    if (ranging)
    {
        const double b = jmax (0.0, snapX ((float) e.x, e.mods.isShiftDown()));
        rangeA = jmin (rangeAnchor, b); rangeB = jmax (rangeAnchor, b);
        rangeR1 = jlimit (0, jmax (0, s.tracks().size() - 1), rowAt (e.y));
        repaint();
        return;
    }
    if (takeHand.isValid())
    {
        if (! takeMoved && e.getDistanceFromDragStart() < 4) return;
        takeMoved = true;
        const double from = jmax (0.0, snapX ((float) e.getMouseDownX(), e.mods.isShiftDown())), to = jmax (0.0, snapX ((float) e.x, e.mods.isShiftDown()));
        takeA = jmin (from, to); takeB = jmax (from, to);
        repaint();
        return;
    }
    if (drawRow >= 0) { drawB = jmax (0.0, snapX ((float) e.x, e.mods.isShiftDown())); repaint(); return; }
    if (sweeping) { sweep (e.getPosition()); return; }
    if ((grab == Grab::fadeIn || grab == Grab::fadeOut || grab == Grab::gain) && dragClip != nullptr)
    {
        if (auto* ac = dynamic_cast<te::AudioClipBase*> (dragClip.get()))
        {
            if (grab == Grab::gain)
            {
                ac->setGainDB (jlimit (-48.0f, 12.0f, gainStart - (float) e.getDistanceFromDragStartY() * (e.mods.isShiftDown() ? 0.05f : 0.25f)));
                tip = "CLIP GAIN " + String (ac->getGainDB(), 1) + " dB  (double-click the handle: 0 dB)";
            }
            else
            {
                /* the fade's length follows the mouse; it is limited to the clip */
                auto pos = ac->getPosition();
                const auto at = s.edit->tempoSequence.toTime (te::BeatPosition::fromBeats (jmax (0.0, xToBeat ((float) e.x))));
                const double raw = grab == Grab::fadeIn ? (at - pos.getStart()).inSeconds() : (pos.getEnd() - at).inSeconds();
                const double secs = jlimit (0.0, pos.getLength().inSeconds(), raw);
                if (grab == Grab::fadeIn) ac->setFadeIn (te::TimeDuration::fromSeconds (secs)); else ac->setFadeOut (te::TimeDuration::fromSeconds (secs));
            }
        }
        repaint();
        return;
    }
    if (stretching)
    {
        const double minLen = s.snapOn() && ! e.mods.isShiftDown() ? s.gridLen (grabStart) : 0.0625;
        stretchLen = jmax (minLen, snapX ((float) e.x, e.mods.isShiftDown()) - grabStart);
        repaint();
        return;
    }
    if (edgeRow >= 0) { dragRowEdge (e); return; }
    if (loopGrab != 0)
    {
        if (e.getDistanceFromDragStart() < 3) return;
        /* the loop's middle pulled down or up: the same zoom as beside it */
        if (loopGrab == 3 && ! loopMoves)
        {
            if (std::abs (e.getDistanceFromDragStartY()) > std::abs (e.getDistanceFromDragStartX())) { loopGrab = 0; rulerZoom = true; zoomAnchor = rulerDown; zoomPx = pxPerBeat; mouseDrag (e); return; }
            loopMoves = true;
        }
        const auto [a, b] = s.dragLoop (loopGrab, loopA, loopB, xToBeat ((float) e.x) - rulerDown);
        auto& tr = s.edit->getTransport();
        tr.setLoopRange ({ s.edit->tempoSequence.toTime (te::BeatPosition::fromBeats (a)), s.edit->tempoSequence.toTime (te::BeatPosition::fromBeats (b)) });
        tr.looping = true;
        repaint();
        return;
    }
    if (rulerZoom)
    {
        if (e.getDistanceFromDragStart() < 3) return;
        pxPerBeat = jlimit (minPx, maxPx, zoomPx * std::exp ((float) e.getDistanceFromDragStartY() * 0.012f));
        scrollBeats = jmax (0.0, zoomAnchor - (e.position.x - (float) headerW) / pxPerBeat);
        repaint(); syncBars();
        return;
    }
    if (draggingRuler)
    {
        if (e.getDistanceFromDragStart() > 4)
        {
            const double g = s.snapOn() ? jmax (1.0, s.gridBeats()) : 0.25;
            double a = bars::snap (*s.edit, rulerDown, g), b = bars::snap (*s.edit, xToBeat ((float) e.x), g);
            if (b < a) std::swap (a, b);
            if (b - a > 0.24)
            {
                auto& tr = s.edit->getTransport();
                tr.setLoopRange ({ s.edit->tempoSequence.toTime (te::BeatPosition::fromBeats (jmax (0.0, a))), s.edit->tempoSequence.toTime (te::BeatPosition::fromBeats (b)) });
                tr.looping = true;
                repaint();
            }
        }
        return;
    }
    if (penRow >= 0) { drawAuto (penRow, e.position, false); return; }
    if (autoRow >= 0 && autoPoint >= 0)
    {
        if (auto* t = s.tracks()[autoRow])
            if (auto* a = autoParam (*t))
            {
                auto in = laneOf (autoRow).toFloat().reduced (0, 5);
                const double b = jmax (0.0, e.mods.isShiftDown() ? xToBeat ((float) e.x) : s.snapBeat (xToBeat ((float) e.x)));
                const float v = a->valueRange.convertFrom0to1 (jlimit (0.0f, 1.0f, (in.getBottom() - (float) e.y) / in.getHeight()));
                autoPoint = a->getCurve().movePoint (*a, autoPoint, s.edit->tempoSequence.toTime (te::BeatPosition::fromBeats (b)), v, false, &s.edit->getUndoManager());
                s.say (a->getParameterName().toUpperCase() + "  " + a->valueToString (v));
                repaint();
            }
        return;
    }
    if (headerDrag >= 0)
    {
        if (e.getDistanceFromDragStart() > 5)
        {
            const int n = s.tracks().size();
            int at = n;
            for (int i = 0; i < n; ++i) if (e.y < rowTop (i) + (rowH (i) + laneH (i) + takeH (i)) / 2) { at = i; break; }
            headerDropAt = at;
            setMouseCursor (MouseCursor::UpDownResizeCursor);
            repaint();
        }
        return;
    }
    if (banding)
    {
        band.setEnd (e.getPosition());
        auto r = Rectangle<int> (band.getStart(), band.getEnd()).toFloat();
        Array<te::Clip*> in;
        auto ts = s.tracks();
        for (int i = 0; i < ts.size(); ++i)
            for (auto* c : ts[i]->getClips()) if (clipRect (*c, i).intersects (r)) in.add (c);
        s.setClipSelection (in);
        repaint();
        return;
    }
    const bool fine = e.mods.isShiftDown();
    const double minLen = s.snapOn() && ! fine ? s.gridLen (grabStart) : 0.0625;
    auto toTime = [this] (double b) { return s.edit->tempoSequence.toTime (te::BeatPosition::fromBeats (jmax (0.0, b))); };
    if (e.getDistanceFromDragStart() >= 2 && ! e.mods.isPopupMenu())
    {
        if (grab == Grab::clipR || grab == Grab::clipL)
        {
            const double b = snapX ((float) e.x, fine);
            const double d = grab == Grab::clipR ? jmax (b, grabStart + minLen) - grabEnd : jmin (b, grabEnd - minLen) - grabStart;
            for (auto& [c, st, en] : grabClips)
            {
                if (grab == Grab::clipR) c->setEnd (toTime (jmax (st + 0.0625, en + d)), true);
                else c->setStart (toTime (jmin (en - 0.0625, jmax (0.0, st + d))), true, false);
            }
            repaint();
            return;
        }
        if ((grab == Grab::sec || grab == Grab::secL || grab == Grab::secR) && grabSec != nullptr)
        {
            if (grab == Grab::sec)
            {
                const double ns = jmax (0.0, snapX ((float) e.x - (float) (grabOffset * pxPerBeat), fine));
                grabSec->setStart (toTime (ns), false, true);
            }
            else if (grab == Grab::secR) grabSec->setEnd (toTime (jmax (grabStart + minLen, snapX ((float) e.x, fine))), true);
            else grabSec->setStart (toTime (jmin (grabEnd - minLen, snapX ((float) e.x, fine))), false, false);
            s.changed();
            repaint();
            return;
        }
        if ((grab == Grab::chord || grab == Grab::chordL || grab == Grab::chordR) && grabChord >= 0)
        {
            auto cs = s.chords();
            if (! isPositiveAndBelow (grabChord, cs.size())) return;
            auto& c = cs.getReference (grabChord);
            if (grab == Grab::chord) c.start = jmax (0.0, snapX ((float) e.x - (float) (grabOffset * pxPerBeat), fine));
            else if (grab == Grab::chordR) c.len = jmax (minLen, snapX ((float) e.x, fine) - grabStart);
            else { const double ns = jmin (grabEnd - minLen, jmax (0.0, snapX ((float) e.x, fine))); c.start = ns; c.len = grabEnd - ns; }
            const double keepStart = c.start;
            s.setChords (cs);
            /* setChords sorts: find the dragged chord again */
            auto now = s.chords();
            for (int i = 0; i < now.size(); ++i) if (std::abs (now[i].start - keepStart) < 1.0e-9) grabChord = i;
            repaint();
            return;
        }
    }
    if (dragClip == nullptr || e.mods.isPopupMenu() || e.getDistanceFromDragStart() < 3) return;
    /* alt+drag: a copy goes where you drop, the original stays (Cubase) */
    if (e.mods.isAltDown() && ! dragCopied)
    {
        for (auto& [c, b] : dragStarts) if (auto copy = te::duplicateClip (*c)) ignoreUnused (copy);
        dragCopied = true;
    }
    const double start = jmax (0.0, s.snapOn() && ! fine ? s.snapBeat (xToBeat ((float) e.x) - dragOffset) : xToBeat ((float) e.x) - dragOffset);
    const double delta = start - beatOf (*s.edit, s.edit->tempoSequence.toTime (te::BeatPosition::fromBeats (0))) - [this] {
        for (auto& [c, b] : dragStarts) if (c == dragClip.get()) return b;
        return 0.0; }();
    double minStart = 1.0e9;
    for (auto& [c, b] : dragStarts) minStart = jmin (minStart, b);
    const double d = jmax (-minStart, delta);
    for (auto& [c, b] : dragStarts)
        c->setStart (s.edit->tempoSequence.toTime (te::BeatPosition::fromBeats (b + d)), false, true);
    /* up and down: the clips go onto the track under the mouse (Cubase); racks keep their step clips */
    const int row = rowAt (e.y);
    dropNew = false;
    if (! geo && e.y >= rowTop (s.tracks().size()))
        for (auto& [c, b] : dragStarts)
            if (auto* t = dynamic_cast<te::AudioTrack*> (c->getTrack()); t != nullptr && ! s.isRack (*t) && c->getClipSlot() == nullptr) dropNew = true;
    if (dropNew) { patRow = -1; repaint(); return; }
    const auto& all = s.tracks();
    patRow = -1;
    if (auto* from = dynamic_cast<te::AudioTrack*> (dragClip->getTrack()); row >= 0 && from != nullptr && all.indexOf (from) >= 0 && row != all.indexOf (from))
    {
        int dr = row - all.indexOf (from);
        for (auto& [c, b] : dragStarts)      /* several: as far as the first or last of them can go */
            if (const int i = all.indexOf (dynamic_cast<te::AudioTrack*> (c->getTrack())); i >= 0) dr = jlimit (-i, all.size() - 1 - i, dr);
        bool ok = dr != 0;
        if (dragStarts.size() == 1 && dynamic_cast<te::StepClip*> (dragClip.get()) != nullptr) { patRow = row; ok = false; }      /* a pattern: on letting go */
        std::vector<std::pair<te::Clip*, te::AudioTrack*>> moves;
        for (auto& [c, b] : dragStarts)
        {
            auto* src = dynamic_cast<te::AudioTrack*> (c->getTrack());
            const int ti = src != nullptr ? all.indexOf (src) + dr : -1;
            auto* dst = ti >= 0 && ti < all.size() ? all[ti] : nullptr;
            if (dst == nullptr || dynamic_cast<te::StepClip*> (c.get()) != nullptr || c->getClipSlot() != nullptr) { ok = false; break; }
            moves.push_back ({ c.get(), dst });
        }
        if (ok) for (auto& [c, dst] : moves) c->moveTo (*dst);
    }
    repaint();   /* the clips move with the mouse, not only when it lets go */
}

void Arrange::mouseUp (const MouseEvent& e)
{
    if (headHand.on)
    {
        const bool was = headHand.moved, used = headHand.used();
        headHand.drop();
        if (was) headHand.put (s);
        if (! isShowing()) glideHead (true);       /* (in sight the rest of the zoom comes by itself: `frame`) */
        if (used) {}                               /* moved or zoomed */
        else { const ScopedValueSetter<bool> through (passHead, true); mouseDown (e.withNewPosition (e.mouseDownPosition)); mouseUp (e); }      /* only a click: it means what lies there */
        repaint();
        return;
    }
    struct Fit { Session& s; ~Fit() { s.fitPatterns(); } } fit { s };   /* a clip pulled longer: its steps too */
    if (edgeRow >= 0) { edgeRow = -1; return; }
    if (handedOver) { handedOver = false; repaint(); return; }
    if (takeHand.isValid())
    {
        if (auto* take = te::findClipForID (*s.edit, takeHand))
        {
            if (! takeMoved) s.compTake (*take);   /* this piece plays here, the others are quiet for its time */
            else if (takeB > takeA) s.compRange (*take, takeA, takeB);
        }
        takeHand = {}; takeMoved = false;
        repaint();
        return;
    }
    if (ranging) { ranging = false; if (rangeB - rangeA < 1.0e-6) rangeR0 = rangeR1 = -1; repaint(); return; }
    if (drawRow >= 0)
    {
        /* DRAW: a new empty MIDI clip, as long as you dragged (a click: one bar) */
        double a = jmin (drawA, drawB), b = jmax (drawA, drawB);
        if (b - a < 1.0e-6) b = a + bars::at (*s.edit, a).len();
        if (auto* t = s.tracks()[drawRow])
            if (geo && s.addPattern (*t, a, b - a) != nullptr) {}   /* BEAT: a rack gets a pattern */
            else if (auto* c = s.addClip (*t, te::BeatPosition::fromBeats (a), te::BeatDuration::fromBeats (b - a)))
            {
                s.selectOnly (c); s.selectClip (c); s.changed();
            }
        drawRow = -1;
        repaint();
        return;
    }
    if (sweeping) { sweeping = false; swept.clear(); repaint(); return; }
    if (stretching)
    {
        if (stretchClip != nullptr && e.getDistanceFromDragStart() >= 2) s.stretchClip (*stretchClip, stretchLen);
        stretching = false; stretchClip = nullptr; grab = Grab::none;
        repaint();
        return;
    }
    /* alt+click with the arrow: cut there (Cubase) */
    if (tool == select && e.mods.isAltDown() && dragClip != nullptr && ! dragCopied && e.getDistanceFromDragStart() < 2)
        s.splitClipsAt (jmax (0.0, snapX ((float) e.x, e.mods.isShiftDown())), dragClip.get());
    if (loopGrab != 0)
    {
        if (e.getDistanceFromDragStart() < 3) { s.toggleLoop(); }
        loopGrab = 0;
        repaint();
        return;
    }
    /* a click on a chord without moving it: its menu; on a section: loop it */
    if (e.getDistanceFromDragStart() < 2 && ! e.mods.isPopupMenu())
    {
        if (grab == Grab::chord && grabChord >= 0) chordMenu (grabChord);
        else if (grab == Grab::sec && grabSec != nullptr) s.loopSection (*grabSec);
    }
    if (headerDrag >= 0 && headerDropAt >= 0)
    {
        auto ts = s.tracks();
        if (auto* mv = ts[headerDrag])
        {
            if (headerDropAt >= ts.size()) s.moveTrackNextTo (*mv, *ts.getLast(), true);
            else if (headerDropAt != headerDrag && headerDropAt != headerDrag + 1) s.moveTrackNextTo (*mv, *ts[headerDropAt], false);
        }
        setMouseCursor (MouseCursor::NormalCursor);
    }
    headerDrag = headerDropAt = -1;
    autoRow = autoPoint = penRow = -1;
    if (patRow >= 0 && grab == Grab::clips)
        if (auto* sc = dynamic_cast<te::StepClip*> (dragClip.get())) if (auto* to = s.tracks()[patRow])
        {
            const String was = sc->getName();
            if (s.patternToNotes (*sc, *to) != nullptr) { s.say (was + " is a clip with notes on " + to->getName() + " now"); if (dragStarts.size() == 1) dragClip = nullptr; }
            dragStarts.clear();
        }
    patRow = -1;
    /* a click on one of several: only this one from now on (held and dragged, they all moved) */
    if (grab == Grab::clips && dragClip != nullptr && dragStarts.size() > 1 && e.getDistanceFromDragStart() < 3 && ! e.mods.isAnyModifierKeyDown() && ! e.mods.isPopupMenu()) s.selectOnly (dragClip.get());
    if (dropNew && grab == Grab::clips)
    {
        Array<te::Clip*> cs; for (auto& [c, b] : dragStarts) if (c->getTrack() != nullptr) cs.add (c.get());
        s.clipsToNewTrack (cs);
    }
    dropNew = false;
    /* audio clips that now overlap crossfade by themselves (Cubase) */
    if (grab == Grab::clips)
        for (auto& [c, b] : dragStarts)
            if (auto* ac = dynamic_cast<te::AudioClipBase*> (c.get())) { ac->setAutoCrossfade (true); ac->updateAutoCrossfadesAsync (true); }
    dragClip = nullptr; draggingRuler = false; rulerZoom = false; banding = false; dragStarts.clear();
    grab = Grab::none; grabClips.clear(); grabSec = nullptr; grabChord = -1;
    repaint();
}

/* what is under the mouse, and which part of it: the edges are 7 px wide (less on small things) */
Arrange::Grab Arrange::grabAt (Point<float> p, te::Clip** clipOut, te::Clip** secOut, int* chordOut) const
{
    auto edgeOf = [] (Rectangle<float> r, float x, Grab body, Grab l, Grab rr)
    {
        const float e = jmin (7.0f, r.getWidth() / 4.0f);
        return x < r.getX() + e ? l : x > r.getRight() - e ? rr : body;
    };
    if (p.x < headerW) return Grab::none;
    if (p.y >= chordY() && p.y < rulerH())
    {
        const int ci = chordAt (p);
        if (chordOut != nullptr) *chordOut = ci;
        if (ci < 0) return Grab::none;
        return edgeOf (chordRect (s.chords()[ci]), p.x, Grab::chord, Grab::chordL, Grab::chordR);
    }
    if (p.y >= timeH() && p.y < chordY())
    {
        auto* sec = sectionAt (p);
        if (secOut != nullptr) *secOut = sec;
        return sec != nullptr ? edgeOf (sectionRect (*sec), p.x, Grab::sec, Grab::secL, Grab::secR) : Grab::none;
    }
    if (p.y < rulerH()) return Grab::none;
    const int row = rowAt ((int) p.y);
    auto* t = s.tracks()[row];
    if (t == nullptr) return Grab::none;
    if (auto* c = clipAt (p.toInt(), t))
    {
        if (clipOut != nullptr) *clipOut = c;
        auto cr = clipRect (*c, row);
        if (dynamic_cast<te::AudioClipBase*> (c) != nullptr && p.y < cr.getY() + 24.0f && cr.getWidth() > 40.0f)
        {
            if (p.x < cr.getX() + 12.0f + fadeW (*c, true)) { if (std::abs (p.x - (cr.getX() + fadeW (*c, true))) < 7.0f) return Grab::fadeIn; }
            if (p.x > cr.getRight() - 12.0f - fadeW (*c, false)) { if (std::abs (p.x - (cr.getRight() - fadeW (*c, false))) < 7.0f) return Grab::fadeOut; }
            if (std::abs (p.x - cr.getCentreX()) < 8.0f) return Grab::gain;
        }
        return edgeOf (cr, p.x, Grab::clips, Grab::clipL, Grab::clipR);
    }
    return Grab::none;
}

void Arrange::mouseMove (const MouseEvent& e)
{
    if (const bool hot = onHead (e.position); hot != headHot) { headHot = hot; repaint(); }
    if (headHot)
    {
        tip = HeadHand::tip;
        setMouseCursor (MouseCursor::UpDownLeftRightResizeCursor);
        return;
    }
    if (rowEdgeAt (e.position) >= 0)
    {
        tip = "Drag: this track's height  |  ctrl+drag: every track  |  double-click: normal";
        setMouseCursor (MouseCursor::UpDownResizeCursor);
        return;
    }
    if (bool x = false; takeOfHead (e.getPosition(), &x) != nullptr)
    {
        tip = x ? "Delete this take, all its pieces" : "Click: the whole take plays  |  x: delete it  |  right-click: more";
        setMouseCursor (MouseCursor::NormalCursor);
        return;
    }
    if (tool == select && e.x >= headerW && takeAt (e.getPosition()) != nullptr)
    {
        tip = "TAKE: drag over a part: only that part plays from this take (shift: without the grid)  |  click: this piece  |  Del: delete the take  |  right-click: more";
        setMouseCursor (MouseCursor::IBeamCursor);
        return;
    }
    if (e.x < headerW && e.y >= rulerH())
    {
        const int r = rowAt (e.y);
        String t = "Click: select (your keyboard plays it)  |  drag up / down: move the track  |  right-click: track menu  |  Del: delete it  |  double-click: its synth below, open and closed";
        if (r >= 0 && r < s.tracks().size())
        {
            if (soundChip (r).contains (e.position)) t = "Its instrument: click opens the panel below, once more closes it";
            if (! compact && autoChip (r).contains (e.position)) t = "A: automation lane under this track";
            for (int b2 = 0; b2 < headerButtons (r); ++b2)
                if (headerButton (r, b2).contains (e.position))
                    t = b2 == 0 ? "M: mute" : b2 == 1 ? "S: solo" : b2 == 3 ? "MONITOR: hear the input with this track's effects and sends (without it: while R is on)  |  right-click: more" : "R: record - this track records when you press REC (you hear your keyboard without it)";
        }
        tip = t;
        setMouseCursor (MouseCursor::NormalCursor);
        return;
    }
    if (e.y < timeH() && e.x >= headerW)
    {
        auto lb = loopBar();
        const bool onBar = lb.expanded (0, 1).contains (e.position) && lb.getWidth() > 2;
        const bool edgeL = onBar && e.position.x < lb.getX() + 7, edgeR = onBar && e.position.x > lb.getRight() - 7;
        setMouseCursor (edgeL || edgeR ? MouseCursor::LeftRightResizeCursor : onBar ? MouseCursor::DraggingHandCursor : MouseCursor::UpDownLeftRightResizeCursor);
        tip = onBar ? "LOOP: click: on / off  |  drag it sideways: move it  |  drag an edge: shorter or longer  |  drag down / up: zoom"
                    : "Ruler: click: playhead  |  drag down / up: zoom  |  drag left / right: move  |  ctrl+drag: loop  |  Home: bar 1";
        return;
    }
    if (tool != select && e.y >= rulerH() && e.x >= headerW)
    {
        setMouseCursor (toolCursor (tool));
        tip = toolName (tool) + (tool == range ? "  |  Del: delete, shift+Del: delete and close the gap, ctrl+C: copy, right-click: more"
                               : tool == zoom ? "  |  alt-click or right-click: out" : String()) + "  |  Esc or 1: back to the arrow";
        return;
    }
    const auto g = grabAt (e.position);
    if (g == Grab::fadeIn || g == Grab::fadeOut || g == Grab::gain)
    {
        setMouseCursor (g == Grab::gain ? MouseCursor::UpDownResizeCursor : MouseCursor::LeftRightResizeCursor);
        tip = g == Grab::gain ? "CLIP GAIN: drag up / down (shift: fine, double-click: 0 dB)" : "FADE: drag to make it longer (double-click: no fade)";
        return;
    }
    const bool edge = g == Grab::clipL || g == Grab::clipR || g == Grab::secL || g == Grab::secR || g == Grab::chordL || g == Grab::chordR;
    setMouseCursor (edge ? MouseCursor::LeftRightResizeCursor
                    : (g == Grab::sec || g == Grab::chord) ? MouseCursor::DraggingHandCursor
                    : (snapChip().contains (e.position) || gridChip().contains (e.position)) ? MouseCursor::PointingHandCursor
                    : MouseCursor::NormalCursor);
    const String t = edge ? "Drag the edge: shorter or longer  (shift: without the grid, alt on the right edge: time stretch)"
                   : g == Grab::sec ? "Section: drag to move it  |  click: loop it  |  edges: length  |  right-click: duplicate, swap, rename"
                   : g == Grab::chord ? "Chord: drag to move it  |  click: change it  |  edges: length  |  right-click: chord tools"
                   : g == Grab::clips ? "Drag: move (alt: copy, shift: without the grid)  |  alt-click: cut here  |  edges: length  |  right-click: edit menu  |  ctrl+C/V/D, Del"
                   : snapChip().contains (e.position) ? "SNAP: clips, notes, sections and chords land on the grid (off: anywhere)"
                   : gridChip().contains (e.position) ? "The grid: bar, 1/4, 1/8, 1/16, 1/32, 1/64"
                   : "Double-click: new clip  |  drag on empty space: select a frame  |  right-click: edit menu";
    if (t != tip) tip = t;
}

/* right-click the ruler: time itself - insert or remove bars across every track (Cubase's range tools, Ableton's time commands) */
void Arrange::rulerMenu (double beat)
{
    const auto in = bars::at (*s.edit, jmax (0.0, beat));
    const double bar = in.start, len = in.len();
    auto t0 = [this] (double b) { return s.edit->tempoSequence.toTime (te::BeatPosition::fromBeats (b)); };
    PopupMenu m;
    m.addSectionHeader ("BAR " + String (in.index + 1) + "  " + in.sig.text());
    m.addItem ("Loop this bar", [this, bar, len, t0] { auto& tr = s.edit->getTransport(); tr.setLoopRange ({ t0 (bar), t0 (bar + len) }); tr.looping = true; repaint(); });
    m.addItem ("Loop on / off", [this] { s.toggleLoop(); repaint(); });
    m.addSeparator();
    timeSigMenu (m, s, bar, false);
    m.addSeparator();
    m.addItem ("Insert an empty bar here", [this, bar, len] { s.insertBars (bar, len); });
    m.addItem ("Delete this bar (everything moves up)", [this, bar, len] { s.deleteBars (bar, len); });
    auto& tr = s.edit->getTransport();
    if (tr.looping)
    {
        const auto lr = tr.getLoopRange();
        m.addSeparator();
        m.addItem ("Insert the loop's length here (empty)", [this, lr] { const auto r = s.edit->tempoSequence.toBeats (lr); s.insertBars (r.getStart().inBeats(), r.getLength().inBeats()); });
        m.addItem ("Delete the loop range (everything moves up)", [this, lr] { const auto r = s.edit->tempoSequence.toBeats (lr); s.deleteBars (r.getStart().inBeats(), r.getLength().inBeats()); });
        m.addItem ("Duplicate the loop range", [this, lr] {
            const auto len = lr.getLength();
            { const auto r = s.edit->tempoSequence.toBeats (lr); s.insertBars (r.getEnd().inBeats(), r.getLength().inBeats(), r.getStart().inBeats()); }
            for (auto* t : s.tracks()) { t->splitAt (lr.getStart()); t->splitAt (lr.getEnd()); }
            for (auto* t : s.tracks())
                for (auto* c : t->getClips())
                    if (c->getPosition().getStart() >= lr.getStart() && c->getPosition().getEnd() <= lr.getEnd() + te::TimeDuration::fromSeconds (1e-6))
                        if (auto copy = te::duplicateClip (*c)) copy->setStart (c->getPosition().getStart() + len, false, true);
            s.changed();
        });
    }
    m.showMenuAsync ({});
}

void Arrange::gridMenu()
{
    PopupMenu m;
    m.addItem ("SNAP on", true, s.snapOn(), [this] { s.setSnap (! s.snapOn()); repaint(); });
    m.addSeparator();
    for (auto [name, gb] : { std::pair<const char*, double> { "1 bar", 4.0 }, { "1/4", 1.0 }, { "1/8", 0.5 }, { "1/16", 0.25 }, { "1/32", 0.125 }, { "1/64", 0.0625 } })
        m.addItem (name, true, s.snapOn() && std::abs (s.gridBeats() - gb) < 1.0e-9, [this, gb = gb] { s.setGrid (gb); repaint(); });
    m.addItem ("Free (no grid)", true, ! s.snapOn(), [this] { s.setSnap (false); repaint(); });
    m.showMenuAsync (PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (gridChip().toNearestInt())));
}

Rectangle<float> Arrange::sectionRect (te::Clip& c) const
{
    auto r = c.getEditTimeRange();
    const float x0 = beatToX (beatOf (*s.edit, r.getStart())), x1 = beatToX (beatOf (*s.edit, r.getEnd()));
    return { x0, (float) timeH(), x1 - x0, (float) arrH };
}

te::Clip* Arrange::sectionAt (Point<float> p) const
{
    for (auto* c : s.sections()) if (sectionRect (*c).contains (p)) return c;
    return nullptr;
}

void Arrange::mouseDoubleClick (const MouseEvent& e)
{
    if (const int er = rowEdgeAt (e.position); er >= 0) { if (e.mods.isCtrlDown() || e.mods.isCommandDown()) setAllRows (normalRow); else { setRowH (*s.tracks()[er], normalRow); repaint(); syncBars(); } return; }
    {
        te::Clip* c = nullptr;
        const auto gr = grabAt (e.position, &c);
        if (auto* ac = dynamic_cast<te::AudioClipBase*> (c))
        {
            if (gr == Grab::gain) { ac->setGainDB (0.0f); repaint(); return; }
            if (gr == Grab::fadeIn) { ac->setFadeIn ({}); repaint(); return; }
            if (gr == Grab::fadeOut) { ac->setFadeOut ({}); repaint(); return; }
        }
    }
    if (e.x >= headerW && e.y >= chordY() && e.y < rulerH())
    {
        if (chordAt (e.position) >= 0) return;
        /* a new chord on the bar under the mouse, up to the next chord (at most a bar) */
        const double start = bars::floorTo (*s.edit, xToBeat ((float) e.x));
        double len = bars::at (*s.edit, start).len();
        for (auto& c : s.chords()) if (c.start > start) len = jmin (len, c.start - start);
        if (len > 0) { s.addChord (start, len); chordMenu (chordAt (e.position)); }
        return;
    }
    if (e.x >= headerW && e.y >= timeH() && e.y < chordY() && sectionAt (e.position) == nullptr)
    {
        /* a new section from the bar under the mouse up to the next section (at most 8 bars) */
        double start = bars::floorTo (*s.edit, xToBeat ((float) e.x)), len = bars::span (*s.edit, start, 8);
        for (auto* c : s.sections())
        {
            const double cs = beatOf (*s.edit, c->getEditTimeRange().getStart()), ce = beatOf (*s.edit, c->getEditTimeRange().getEnd());
            if (cs > start) len = jmin (len, cs - start);
            if (start >= cs && start < ce) return;
        }
        if (len >= 1) s.addSection (start, len);
        return;
    }
    /* a track's name: the panel below opens and closes */
    if (e.x < headerW && e.y >= rulerH() && ! geo && ! compact && openLower && ! e.mods.isPopupMenu())
    {
        const int r = rowAt (e.y);
        if (! isPositiveAndBelow (r, s.tracks().size()) || ! rowOf (r).contains (e.getPosition()) || groupAt (e.y) != nullptr || autoChip (r).contains (e.position) || soundChip (r).contains (e.position)) return;
        for (int b = 0; b < headerButtons (r); ++b) if (headerButton (r, b).contains (e.position)) return;
        openLower (! lowerWasOpen, s.tracks()[r]);
        return;
    }
    if (e.x < headerW || e.y < rulerH()) return;
    if (const int r0 = rowAt (e.y); r0 >= 0 && laneH (r0) > 0 && e.y >= laneOf (r0).getY()) return;   /* automation lane: no new clip */
    auto* t = s.tracks()[rowAt (e.y)];
    if (auto* c = clipAt (e.getPosition(), t); c != nullptr) { if (tool == select && clipTouched && ! geo && ! e.mods.isPopupMenu()) clipTouched (*c, true); return; }      /* its notes, its steps */
    if (t == nullptr || s.isRack (*t)) return;
    const double bar = bars::floorTo (*s.edit, xToBeat ((float) e.x));
    if (auto* c = s.addClip (*t, te::BeatPosition::fromBeats (bar), te::BeatDuration::fromBeats (bars::span (*s.edit, bar, 4))))
        s.selectClip (c);
}

void Arrange::mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w)
{
    headHand.stop();
    if (e.mods.isCommandDown() || e.mods.isCtrlDown())
    {
        if (e.mods.isShiftDown()) { const float d = w.deltaY != 0 ? w.deltaY : w.deltaX; if (d != 0) scaleRows (d > 0 ? 1.1f : 1 / 1.1f, e.y); }   /* the tracks' height */
        else if (w.deltaY != 0) zoomAround ((float) jmax (headerW, e.x), w.deltaY > 0 ? 1.15f : 1 / 1.15f);
        return;
    }
    else if (e.mods.isShiftDown() || std::abs (w.deltaX) > std::abs (w.deltaY) || e.y < rulerH())   /* over the ruler: left / right */
        scrollBeats = jmax (0.0, scrollBeats - (w.deltaX != 0 ? w.deltaX : w.deltaY) * 200 / pxPerBeat);
    else
        scrollY -= (int) (w.deltaY * 200);
    clampScroll();
    syncBars();
    repaint();
}

bool Arrange::keyPressed (const KeyPress& k)
{
    const auto cmd = ModifierKeys::commandModifier;
    if (k.getModifiers().isShiftDown() && ! k.getModifiers().isCommandDown() && (k.getKeyCode() == 'F' || k.getKeyCode() == 'f')) { fitSong(); return true; }
    if (! compact && ! k.getModifiers().isAnyModifierKeyDown() && k.getKeyCode() >= '1' && k.getKeyCode() <= '8') { setTool (k.getKeyCode() - '0'); return true; }
    if (k != KeyPress::deleteKey && k != KeyPress::backspaceKey) { s.headPicked = {}; takePicked = {}; }
    if (hasRange())
    {
        if (k == KeyPress::deleteKey || k == KeyPress::backspaceKey) { s.rangeDelete (rangeA, rangeB, rangeTracks(), false); rangeR0 = rangeR1 = -1; return true; }
        if (k == KeyPress (KeyPress::deleteKey, ModifierKeys::shiftModifier, 0) || k == KeyPress (KeyPress::backspaceKey, ModifierKeys::shiftModifier, 0))
            { s.rangeDelete (rangeA, rangeB, rangeTracks(), true); rangeR0 = rangeR1 = -1; return true; }
        if (cmdKey (k, 'c')) { s.rangeSelect (rangeA, rangeB, rangeTracks()); s.copyClips(); return true; }
        if (cmdKey (k, 'x')) { s.rangeSelect (rangeA, rangeB, rangeTracks()); s.cutClips(); rangeR0 = rangeR1 = -1; return true; }
    }
    if (k == KeyPress::escapeKey && (tool != select || hasRange())) { rangeR0 = rangeR1 = -1; setTool (select); return true; }
    if (! compact && k.getModifiers() == ModifierKeys (ModifierKeys::shiftModifier) && (k.getKeyCode() == 'G' || k.getKeyCode() == 'g' || k.getKeyCode() == 'H' || k.getKeyCode() == 'h'))
    {
        scaleRows (k.getKeyCode() == 'H' || k.getKeyCode() == 'h' ? 1.2f : 1 / 1.2f, rulerH());   /* shift: the tracks' height */
        return true;
    }
    /* zoom like Cubase: G out, H in; Z: the whole song fits (Ableton) */
    if (k == KeyPress ('g', 0, 0) || k == KeyPress ('h', 0, 0))
    {
        zoomKeys (k.getKeyCode() == 'H' || k.getTextCharacter() == 'h' ? 1.25f : 0.8f);
        return true;
    }
    /* Home: back to bar 1, the view too */
    if (k == KeyPress::homeKey)
    {
        scrollBeats = 0;
        s.edit->getTransport().setPosition (te::TimePosition());
        repaint();
        return true;
    }
    if (k == KeyPress ('z', 0, 0))
    {
        double end = 16;
        for (auto* t : s.tracks()) for (auto* c : t->getClips()) end = jmax (end, beatOf (*s.edit, c->getEditTimeRange().getEnd()));
        pxPerBeat = jlimit (minPx, maxPx, (float) (getWidth() - headerW - 20 - barW()) / (float) (end + 4));
        scrollBeats = 0;
        repaint();
        return true;
    }
    if (k == KeyPress::deleteKey || k == KeyPress::backspaceKey)
    {
        if (takePicked.isValid())
        {
            auto* take = te::findClipForID (*s.edit, takePicked);
            takePicked = {};
            if (take != nullptr) { s.deleteTake (*take); s.say ("The take is deleted - Ctrl+Z brings it back"); return true; }
        }
        if (s.deletePickedTrack()) return true;          /* its name was the last thing you clicked */
        s.deleteClips();
        return true;
    }
    if (cmdKey (k, 'c')) { s.copyClips(); return true; }
    if (cmdKey (k, 'x')) { s.cutClips(); return true; }
    if (cmdKey (k, 'v')) { s.pasteClips(); return true; }
    if (cmdKey (k, 'd')) { s.duplicateClips (1); return true; }
    if (cmdKey (k, 'a')) { Array<te::Clip*> all; for (auto* t : s.tracks()) for (auto* c : t->getClips()) all.add (c); s.setClipSelection (all); return true; }
    if (k == KeyPress ('x', ModifierKeys::altModifier, 0)) { s.splitClipsAtPlayhead(); return true; }
    if (k == KeyPress ('m', ModifierKeys::shiftModifier, 0)) { s.muteClips(); return true; }
    if (k == KeyPress ('j', cmd, 0)) { s.glueClips(); return true; }
    if (k == KeyPress::escapeKey) { s.selectOnly (nullptr); return true; }
    return false;
}

/* ============================================================================ PianoRoll === */
PianoRoll::PianoRoll (Session& se) : s (se)
{
    setWantsKeyboardFocus (true);
    loadStepPrefs();
    s.noteSelection = &sel;
    s.addChangeListener (this);
    startTimerHz (30);
}

PianoRoll::~PianoRoll() { holdKey (-1); s.removeChangeListener (this); }

void PianoRoll::changeListenerCallback (ChangeBroadcaster*)
{
    auto* c = s.selectedClip();
    auto id = c != nullptr ? c->itemID : te::EditItemID();
    if (id != shownClip) { holdKey (-1); shownClip = id; sel.clear(); stepPos = 0; stepDone.clear(); stepChord.clear(); stepHeld.clear(); if (folded) refold(); needFit = true; autoFit(); }
    else if (folded) refold();
    repaint();
}

void PianoRoll::refold()
{
    rows.clear();
    if (auto* c = s.selectedClip())
        for (auto* n : c->getSequence().getNotes()) rows.push_back (n->getNoteNumber());
    std::sort (rows.begin(), rows.end());
    rows.erase (std::unique (rows.begin(), rows.end()), rows.end());
    if (rows.empty()) { folded = false; return; }
}

void PianoRoll::stepTick()
{
    auto& sf = surface::Shared::get();
    const int head = sf.noteHead.load();
    while (seenNote < head)
    {
        const int64_t v = sf.notes[(size_t) (seenNote & 255)].load();
        if ((int) (v >> 32) != seenNote + 1)
        {
            if (head - seenNote > 256) { seenNote = head; break; }   /* fell behind a whole ring: start fresh */
            break;                                                    /* not written yet: next tick */
        }
        ++seenNote;
        const int msg = (int) (v & 0xffffff), status = (msg >> 16) & 0xf0, note = (msg >> 8) & 0x7f, vel = msg & 0x7f;
        auto* c = s.selectedClip();
        if (c == nullptr || s.edit->getTransport().isPlaying()) { stepHeld.clear(); stepChord.clear(); stepSplit = stepMade = false; continue; }
        if (status == surface::newChord) { if (stepMade) stepNext(); stepMade = true; continue; }
        if (status == 0x90 && vel > 0)
        {
            /* the next chord while fingers of the last one still lie on the keys: it is the next step, not more of this one */
            if (stepSplit && ! stepChord.empty()) stepNext();
            if (std::find (stepHeld.begin(), stepHeld.end(), note) != stepHeld.end()) continue;   /* the same key twice (two tracks) */
            stepHeld.push_back (note);
            if (std::find (stepChord.begin(), stepChord.end(), note) != stepChord.end()) continue;
            /* past the clip's end: it grows by whole bars */
            const double need = stepPos + stepLen, len = c->getLengthInBeats().inBeats();
            if (need > len + 1.0e-6)
            {
                const double from = c->getStartBeat().inBeats(), grown = bars::ceilTo (*s.edit, from + need) - from;
                c->setEnd (s.edit->tempoSequence.toTime (c->getStartBeat() + te::BeatDuration::fromBeats (grown)), true);
            }
            c->getSequence().addNote (note, te::BeatPosition::fromBeats (stepPos), te::BeatDuration::fromBeats (stepLen * 0.95),
                                      stepVel ? vel : 100, 0, &s.edit->getUndoManager());
            stepChord.push_back (note);
            if (folded) refold();
        }
        else if (status == 0x80 || (status == 0x90 && vel == 0))
        {
            const auto had = stepHeld.size();
            stepHeld.erase (std::remove (stepHeld.begin(), stepHeld.end(), note), stepHeld.end());
            if (stepHeld.size() < had && ! stepChord.empty()) stepSplit = true;
            if (stepHeld.empty() && ! stepChord.empty())   /* every key up: the chord is done, the marker moves on */
            {
                stepNext();
            }
        }
        repaint();
    }
}

/* played through the real CHORD MODE, note by note as the engine would hand them over */
String PianoRoll::stepTest()
{
    auto* c = s.selectedClip();
    if (c == nullptr) return "no clip";
    auto& sh = chordmode::Shared::get();
    auto& seq = c->getSequence();
    te::Plugin::Ptr made = s.edit->getPluginCache().createNewPlugin (ChordModePlugin::xmlTypeName, {});
    auto* cm = dynamic_cast<ChordModePlugin*> (made.get());
    if (cm == nullptr) return "no CHORD MODE";
    const bool on0 = sh.on.load(), step0 = stepInput; const double len0 = stepLen, pos0 = stepPos; const auto id0 = sh.liveIds[15].load();
    sh.liveIds[15] = 0x7e57u;
    auto play = [&] (std::vector<std::pair<int, bool>> keys) {
        for (auto [n, down] : keys)
        {
            tracktion::MidiMessageArray m;
            m.addMidiMessage (down ? MidiMessage::noteOn (1, n, (uint8) 90) : MidiMessage::noteOff (1, n), 0.0, 0x7e57u);
            cm->applyToBuffer (te::PluginRenderContext (nullptr, 0, 64, &m, 0.0, {}, false, false, false, false));
            if (stepInput) stepTick();
        } };
    auto at = [&] (double b) { std::vector<int> v; for (auto* n : seq.getNotes()) if (std::abs (n->getStartBeat().inBeats() - b) < 1.0e-4) v.push_back (n->getNoteNumber()); std::sort (v.begin(), v.end()); return v; };
    auto wanted = [&] (int key) { auto v = chordmode::voice (sh.set().chords[(size_t) chordmode::slotOf (key, sh.split.load())], sh.centre.load(), sh.wide.load(), sh.bass.load()); std::sort (v.begin(), v.end()); return v; };
    auto run = [&]() -> String {
        seenNote = surface::Shared::get().noteHead.load();
        seq.clear (nullptr);
        stepInput = true; stepLen = 1.0; stepPos = 0; stepDone.clear(); stepNext(); stepChord.clear(); stepPos = 0;
        const int a = sh.split.load() - 12, b = a + 5, d = a + 7;   /* three white keys under the split */
        sh.on = true;
        play ({ { a, true }, { a, false }, { b, true }, { b, false } });
        if (at (0) != wanted (a) || at (1) != wanted (b)) return "CHORD MODE: STEP does not write the chords you hear";
        play ({ { a, true }, { d, true }, { a, false }, { d, false } });      /* tied: the next key before the last is up */
        if (at (2) != wanted (a) || at (3) != wanted (d)) return "CHORD MODE: two chords tied together land in one step";
        if (std::abs (stepPos - 4.0) > 1.0e-6) return "the marker is at " + String (stepPos, 2);
        sh.on = false;
        play ({ { 60, true }, { 64, true }, { 67, true }, { 60, false }, { 65, true }, { 64, false }, { 69, true }, { 67, false }, { 65, false }, { 69, false } });
        if (at (4) != std::vector<int> { 60, 64, 67 }) return "a chord played by hand is not what was played";
        if (at (5) != std::vector<int> { 65 } && at (5) != std::vector<int> { 65, 69 }) return "the chord after it does not begin on the next step";
        play ({ { 60, true }, { 64, true }, { 64, false }, { 60, false } });
        return {}; };
    const String err = run();
    sh.on = on0; sh.liveIds[15] = id0; stepInput = step0; stepLen = len0; stepPos = pos0; stepNext(); stepDone.clear(); stepPos = pos0;
    seq.clear (nullptr);
    return err;
}

/* the chord is done, the marker moves on */
void PianoRoll::stepNext()
{
    stepSplit = stepMade = false;
    stepHeld.clear();
    if (stepChord.empty()) return;
    stepDone.push_back ({ stepPos, stepChord });
    stepChord.clear();
    stepPos += stepLen;
    /* keep the marker in view */
    const float x = beatToX (stepPos + stepLen);
    if (x > (float) getWidth() - 20.0f) scrollBeats = (float) jmax (0.0, stepPos + stepLen - (getWidth() - keyW - 40) / pxPerBeat);
}

void PianoRoll::stepRest()
{
    stepSplit = stepMade = false;
    stepHeld.clear(); stepChord.clear();
    stepDone.push_back ({ stepPos, {} });
    stepPos += stepLen;
    repaint();
}

/* BACKSPACE in STEP: the last chord (or rest) comes out again and the marker goes back */
void PianoRoll::stepUndo()
{
    if (stepDone.empty()) return;
    const auto last = stepDone.back();
    stepDone.pop_back();
    if (auto* c = s.selectedClip())
    {
        Array<te::MidiNote*> gone;
        for (auto* n : c->getSequence().getNotes())
            if (std::abs (n->getStartBeat().inBeats() - last.first) < 1.0e-4
                && std::find (last.second.begin(), last.second.end(), n->getNoteNumber()) != last.second.end())
                gone.add (n);
        sel.removeIf ([&gone] (te::MidiNote* n) { return gone.contains (n); });
        for (auto* n : gone) c->getSequence().removeNote (*n, &s.edit->getUndoManager());
        if (folded) refold();
    }
    stepPos = last.first;
    stepSplit = stepMade = false;
    stepChord.clear();
    repaint();
}

void PianoRoll::loadStepPrefs()
{
    const auto t = StringArray::fromTokens (d4wnHome().getChildFile ("step-input.txt").loadFileAsString(), " ", "");
    if (t.size() >= 2) { stepLen = jlimit (0.25, 4.0, t[0].getDoubleValue()); stepVel = t[1].getIntValue() != 0; }
}

void PianoRoll::saveStepPrefs() const
{
    d4wnHome().getChildFile ("step-input.txt").replaceWithText (String (stepLen) + " " + String (stepVel ? 1 : 0));
}

void PianoRoll::stepLengthMenu()
{
    PopupMenu m;
    m.addSectionHeader ("STEP LENGTH");
    const std::pair<const char*, double> lens[] = { { "1/1", 4.0 }, { "1/2", 2.0 }, { "1/4", 1.0 }, { "1/8", 0.5 }, { "1/16", 0.25 } };
    for (auto& l : lens)
    {
        const double b = l.second;
        m.addItem (l.first, true, std::abs (stepLen - b) < 1.0e-6, [this, b] { stepLen = b; saveStepPrefs(); repaint(); });
    }
    m.showMenuAsync (PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (lenBtn)));
}

/* undo can take notes away: keep only those still in the clip */
void PianoRoll::prune()
{
    auto* c = s.selectedClip();
    if (c == nullptr) { sel.clear(); bandBase.clear(); drag = nullptr; bandToggle = nullptr; return; }
    auto& notes = c->getSequence().getNotes();
    sel.removeIf ([&notes] (te::MidiNote* n) { return ! notes.contains (n); });
    bandBase.removeIf ([&notes] (te::MidiNote* n) { return ! notes.contains (n); });
    if (drag != nullptr && ! notes.contains (drag)) drag = nullptr;
    if (bandToggle != nullptr && ! notes.contains (bandToggle)) bandToggle = nullptr;
}

void PianoRoll::fitToClip()
{
    auto* c = s.selectedClip();
    if (c == nullptr || getWidth() <= keyW) return;
    pxPerBeat = jlimit (12.0f, 200.0f, (float) (getWidth() - keyW - 10) / (float) jmax (4.0, c->getLengthInBeats().inBeats()));
    scrollBeats = 0;
    int hi = 0, lo = 127;
    for (auto* n : c->getSequence().getNotes()) { hi = jmax (hi, n->getNoteNumber()); lo = jmin (lo, n->getNoteNumber()); }
    const float rows = (float) (getHeight() - headH - velH) / noteH;
    topNote = hi > 0 ? (float) ((hi + lo) / 2) + rows * 0.5f : 84.0f;
    if (folded) { refold(); topNote = (float) this->rows.size() - 0.5f; }
}

bool PianoRoll::notesInView() const
{
    auto* c = s.selectedClip();
    if (c == nullptr || c->getSequence().getNotes().isEmpty()) return true;
    const float top = (float) headH, bottom = (float) (getHeight() - velH);
    for (auto* n : c->getSequence().getNotes())
    {
        const float y = noteToY (n->getNoteNumber());
        if (y >= top - 1.0f && y + noteH <= bottom + 1.0f) return true;
    }
    return false;
}

void PianoRoll::autoFit()
{
    auto* c = s.selectedClip();
    if (c == nullptr || getWidth() <= keyW || getHeight() <= headH + velH || ! isShowing()) return;
    const int count = c->getSequence().getNotes().size();
    if (needFit || (count != fitNotes && ! notesInView()))
    {
        fitToClip();
        needFit = false;
        repaint();
    }
    fitNotes = count;
}

te::MidiNote* PianoRoll::noteAt (Point<float> p) const
{
    auto* c = s.selectedClip();
    if (c == nullptr) return nullptr;
    for (auto* n : c->getSequence().getNotes())
    {
        Rectangle<float> r (beatToX (n->getStartBeat().inBeats()), noteToY (n->getNoteNumber()),
                            (float) n->getLengthBeats().inBeats() * pxPerBeat, noteH);
        if (r.contains (p)) return n;
    }
    return nullptr;
}

/* the song's scale for the key editor: off, the CHORD MODE set's key, or a key of your own (kept in the song) */
static int scaleSetting (Session& s) { return (int) s.edit->state.getProperty ("d4wnScale", 100); }
static bool inScale (Session& s, int note, bool& isRoot)
{
    int v = scaleSetting (s), key = 0;
    bool minor = false;
    isRoot = false;
    if (v < 0) return false;
    if (v == 100) { const auto& set = chordmode::Shared::get().set(); key = set.key; minor = set.minor; }
    else { key = v % 12; minor = v >= 12; }
    static const int maj[7] = { 0, 2, 4, 5, 7, 9, 11 }, min[7] = { 0, 2, 3, 5, 7, 8, 10 };
    const int pc = ((note - key) % 12 + 12) % 12;
    isRoot = pc == 0;
    for (int i = 0; i < 7; ++i) if ((minor ? min : maj)[i] == pc) return true;
    return false;
}

void PianoRoll::paint (Graphics& g)
{
    followGrid();
    prune();
    using namespace theme;
    auto window = getTopLevelComponent()->getLocalBounds();
    auto a = area();
    auto* c = s.selectedClip();

    coat (g, getLocalBounds().withHeight (headH), window, 27, theme::dark (0xff1d2025));
    g.setColour (WELL);
    g.fillRect (a);

    if (c == nullptr)
    {
        print (g, "KEY EDITOR", getLocalBounds().withHeight (headH).toFloat().reduced (12, 0), Justification::centredLeft, 13.0f, DIM);
        print (g, "Pick a MIDI clip above, or double-click a lane to make one", a.toFloat(), Justification::centred, 15.0f, DIM);
        return;
    }
    print (g, "KEY EDITOR  -  " + c->getTrack()->getName() + "  /  " + c->getName(), getLocalBounds().withHeight (headH).toFloat().reduced (12, 0), Justification::centredLeft, 13.0f);
    {
        /* GHOSTS  STEP  [1/4]  [x] VEL  at the right of the header; the hints to their left */
        auto h = getLocalBounds().withHeight (headH).reduced (8, 4);
        velBtn = h.removeFromRight (62);
        h.removeFromRight (6);
        lenBtn = h.removeFromRight (46);
        h.removeFromRight (6);
        stepBtn = h.removeFromRight (58);
        h.removeFromRight (10);
        ghostBtn = h.removeFromRight (66);
        cap (g, ghostBtn.toFloat(), ghosts() ? 0.85f : 0.0f, 0x5e8, GLOW);
        print (g, "GHOSTS", ghostBtn.toFloat(), Justification::centred, 11.0f, ghosts() ? Colours::black.withAlpha (0.85f) : TEXT);
        cap (g, stepBtn.toFloat(), stepInput ? 1.0f : 0.0f, 0x5e7, WARN);
        print (g, "STEP", stepBtn.toFloat(), Justification::centred, 11.0f, stepInput ? Colours::black.withAlpha (0.85f) : TEXT);
        well (g, lenBtn.toFloat());
        const double lens[] = { 4.0, 2.0, 1.0, 0.5, 0.25 };
        const char* names[] = { "1/1", "1/2", "1/4", "1/8", "1/16" };
        String ln = "1/4";
        for (int k = 0; k < 5; ++k) if (std::abs (stepLen - lens[k]) < 1.0e-6) ln = names[k];
        print (g, ln, lenBtn.toFloat(), Justification::centred, 11.0f, stepInput ? TEXT : DIM);
        auto box = velBtn.toFloat().withWidth (14.0f).withSizeKeepingCentre (14.0f, 14.0f).withX ((float) velBtn.getX() + 2);
        well (g, box, 2.0f);
        if (stepVel) { g.setColour (WARN); g.fillRoundedRectangle (box.reduced (3.5f), 1.5f); }
        print (g, "VEL", velBtn.toFloat().withTrimmedLeft (20), Justification::centredLeft, 11.0f, stepVel ? TEXT : DIM);
        const auto hints = stepInput ? String ("STEP: play a chord, let go - next step   space: rest   backspace: take the last one out")
                                     : String ("click: note   ctrl+drag: select   ctrl+A: all   drag: move   edge: length   right-click: delete   ctrl+right-click: menu   ctrl+wheel: zoom");
        /* never over the clip's name: the long hint, the short one, or none */
        auto wide = [] (const String& t, float size) { GlyphArrangement ga; ga.addLineOfText (theme::font (size), t, 0, 0); return ga.getBoundingBox (0, -1, true).getWidth() + 4.0f; };
        const float room = (float) h.getRight() - 10.0f - (12.0f + wide ("KEY EDITOR  -  " + c->getTrack()->getName() + "  /  " + c->getName(), 13.0f) + 16.0f);
        const String brief = stepInput ? "STEP: play a chord, let go" : "right-click: delete   ctrl+right-click: menu";
        const String say = room >= wide (hints, 11.0f) ? hints : room >= wide (brief, 11.0f) ? brief : String();
        print (g, say, h.toFloat().withTrimmedRight (10), Justification::centredRight, 11.0f, stepInput ? WARN : DIM);
    }

    {
        Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (a);
        /* rows: black keys darker, every C marked */
        for (int n = yToNote ((float) a.getBottom()); n <= yToNote ((float) a.getY()) + 1; ++n)
        {
            if (! shown (n)) continue;
            const int pc = ((n % 12) + 12) % 12;
            const bool black = pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10;
            g.setColour (black ? theme::dark (0xff121418) : WELL_HI);
            g.fillRect ((float) a.getX(), noteToY (n), (float) a.getWidth(), noteH);
            /* the scale's notes lit a little, the root a little more (FL Studio / Ableton style) */
            bool root = false;
            if (inScale (s, n, root))
            {
                g.setColour (GLOW.withAlpha (root ? 0.11f : 0.065f));
                g.fillRect ((float) a.getX(), noteToY (n), (float) a.getWidth(), noteH);
            }
            g.setColour (Colour (pc == 0 ? 0x30ffffff : 0x0cffffff));
            g.drawHorizontalLine ((int) (noteToY (n) + noteH), (float) a.getX(), (float) a.getRight());
        }
        /* the grid */
        const double len = c->getLengthInBeats().inBeats();
        const double song = songOf();
        bars::lines (*s.edit, song + scrollBeats, song + xToBeat ((float) a.getRight()), pxPerBeat, grid, [&] (double b, int k)
        {
            if (b < song - 1.0e-6) return;
            g.setColour (Colour (k <= 1 ? 0x30ffffff : k == 2 ? 0x18ffffff : 0x09ffffff));
            g.drawVerticalLine ((int) beatToX (b - song), (float) a.getY(), (float) a.getBottom());
        });
        /* outside the clip: dimmed */
        g.setColour (Colour (0x70000000));
        g.fillRect (Rectangle<float> (beatToX (len), (float) a.getY(), (float) getWidth(), (float) a.getHeight()));

        /* ghost notes: what the other MIDI clips play at the same time, faint, so parts fit together */
        if (ghosts())
            eachGhost ([&] (double b, te::MidiNote& n, Colour tint)
            {
                if (! shown (n.getNoteNumber())) return;      /* (folded: only the rows that are there) */
                Rectangle<float> r (beatToX (b), noteToY (n.getNoteNumber()), jmax (3.0f, (float) n.getLengthBeats().inBeats() * pxPerBeat - 1), noteH - 1);
                g.setColour (tint.withAlpha (0.24f));
                g.fillRoundedRectangle (r, 2.0f);
                g.setColour (tint.withAlpha (0.55f));
                g.drawRoundedRectangle (r, 2.0f, 0.8f);
            });
        /* the notes: lit, brighter with velocity */
        for (auto* n : c->getSequence().getNotes())
        {
            Rectangle<float> r (beatToX (n->getStartBeat().inBeats()), noteToY (n->getNoteNumber()),
                                jmax (3.0f, (float) n->getLengthBeats().inBeats() * pxPerBeat - 1), noteH - 1);
            const float v = (float) n->getVelocity() / 127.0f;
            /* every note its own lamp: a little brighter or dimmer, a touch of a different tint */
            const Colour lamp = lampTint (GLOW.withSaturation (GLOW.getSaturation() * 0.8f), (uint32) (n->getNoteNumber() * 131 + roundToInt (n->getStartBeat().inBeats() * 97)), 0);
            g.setColour (lamp.withAlpha (0.16f));
            g.fillRoundedRectangle (r.expanded (1.5f), 3.0f);
            g.setGradientFill (ColourGradient (lamp.interpolatedWith (Colours::white, 0.35f * v), r.getX(), r.getY(),
                                               lamp.darker (0.6f - 0.3f * v), r.getX(), r.getBottom(), false));
            g.fillRoundedRectangle (r, 2.5f);
            const bool on = sel.contains (n);
            g.setColour (on ? Colours::white : Colour (0x90000000));
            g.drawRoundedRectangle (r, 2.5f, on ? 1.6f : 1.0f);
            /* its name, where there is room for all of it (a note that begins left of what is seen: at the edge) */
            if (noteH >= 11.0f)
            {
                const auto label = r.withLeft (jmax (r.getX(), (float) keyW)).reduced (4.0f, 0); const auto name = noteName (n->getNoteNumber());
                if (label.getWidth() >= (float) name.length() * 6.0f + 1.0f) print (g, name, label, Justification::centredLeft, jmin (11.0f, noteH - 3.0f), v < 0.5f ? Colours::white.withAlpha (0.8f) : Colours::black.withAlpha (0.75f));
            }
        }

        /* the playhead, inside the clip */
        const double clipStart = beatOf (*s.edit, c->getEditTimeRange().getStart());
        const double rel = s.beatsNow() - clipStart;
        if (rel >= 0 && rel <= len)
        {
            g.setColour (GLOW.interpolatedWith (Colours::white, 0.4f));
            g.drawVerticalLine ((int) beatToX (rel), (float) a.getY(), (float) a.getBottom());
        }
    }

    /* the velocity lane: one bar per note, drag across to draw (FL Studio / Cubase) */
    {
        auto vl = velLane();
        g.setColour (theme::dark (0xff0d0e11));
        g.fillRect (vl);
        g.setColour (Colour (0x22ffffff));
        g.drawHorizontalLine (vl.getY(), (float) vl.getX(), (float) vl.getRight());
        Graphics::ScopedSaveState ss2 (g);
        g.reduceClipRegion (vl);
        auto inner = vl.toFloat().reduced (0, 6);
        for (auto* n : c->getSequence().getNotes())
        {
            const float x = beatToX (n->getStartBeat().inBeats()), v = (float) n->getVelocity() / 127.0f;
            const bool on = sel.contains (n);
            auto bar = Rectangle<float> (x, inner.getBottom() - inner.getHeight() * v, 4.0f, inner.getHeight() * v);
            g.setColour ((on ? Colours::white : GLOW).withAlpha (0.25f + 0.6f * v));
            g.fillRect (bar);
            g.fillEllipse (x - 1.5f, bar.getY() - 3.5f, 7.0f, 7.0f);
        }
        print (g, "VELOCITY", vl.toFloat().withX (4).withWidth ((float) keyW - 8), Justification::centredLeft, 9.5f, DIM);
    }

    /* the keyboard */
    auto keys = getLocalBounds().withWidth (keyW).withTrimmedTop (headH).withTrimmedBottom (velH);
    g.setColour (Colour (0xffe9e6dc));
    g.fillRect (keys);
    {
    Graphics::ScopedSaveState keysOnly (g);   /* a half-hidden top key does not cover the title */
    g.reduceClipRegion (keys);
    const int lit = litKey(), named = lit >= 0 ? lit : overRow;
    for (int n = yToNote ((float) keys.getBottom()); n <= yToNote ((float) keys.getY()) + 1; ++n)
    {
        if (! shown (n)) continue;
        const int pc = ((n % 12) + 12) % 12;
        const bool black = pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10;
        const float y = noteToY (n);
        if (black)
        {
            g.setColour (theme::dark (0xff1b1c1f));
            g.fillRoundedRectangle (0.0f, y + 1, (float) keyW * 0.62f, noteH - 2, 2.0f);
            if (n == lit) { g.setColour (theme::GLOW.withAlpha (0.85f)); g.fillRoundedRectangle (0.0f, y + 1, (float) keyW * 0.62f, noteH - 2, 2.0f); }
        }
        else
        {
            if (n == lit) { g.setColour (theme::GLOW.withAlpha (0.7f)); g.fillRect (0.0f, y + 1, (float) keyW - 1.0f, noteH - 1); }
            g.setColour (Colour (0x30000000));
            g.drawHorizontalLine ((int) (y + noteH), 0, (float) keyW);
        }
        if (folded)
        {
            /* folded: every row is named, the rows between are gone */
            g.setColour (black ? theme::TEXT : Colour (0xff4a4d52));
            g.setFont (font (10.0f));
            g.drawText (MidiMessage::getMidiNoteName (n, true, true, 3), keys.getX() + 2, (int) y, keyW - 6, (int) noteH, Justification::centredRight);
            g.setColour (Colour (0x30000000));
            g.drawHorizontalLine ((int) (y + noteH), 0, (float) keyW);
        }
        else if (n == named)
        {
            /* the row the mouse is at: a black key's name stands on the key */
            const auto box = black ? Rectangle<float> (0, y, (float) keyW * 0.62f, noteH) : Rectangle<float> ((float) keyW * 0.62f - 6.0f, y, (float) keyW * 0.38f + 2.0f, noteH);
            theme::print (g, noteName (n), box, Justification::centred, 11.0f, black && n != lit ? theme::TEXT : Colours::black);
        }
        else if (pc == 0)
        {
            g.setColour (Colour (0xff4a4d52));
            g.setFont (font (10.0f));
            g.drawText ("C" + String (n / 12 - 2), keys.getX() + keyW - 26, (int) y, 22, (int) noteH, Justification::centredRight);
        }
    }
    }
    g.setColour (Colour (0xb0000000));
    g.drawVerticalLine (keyW - 1, (float) headH, (float) getHeight());
}

void PianoRoll::mouseDown (const MouseEvent& e)
{
    followGrid();
    auto* c = s.selectedClip();
    if (c != nullptr && e.y < headH)
    {
        if (stepBtn.contains (e.getPosition()))
        {
            if (! stepInput) { stepPos = jmax (0.0, bars::snap (*s.edit, playheadInClip() + songOf(), stepLen, true) - songOf()); stepDone.clear(); }
            toggleStepInput();
        }
        else if (ghostBtn.contains (e.getPosition())) toggleGhosts();
        else if (lenBtn.contains (e.getPosition())) stepLengthMenu();
        else if (velBtn.contains (e.getPosition())) { stepVel = ! stepVel; saveStepPrefs(); s.say (stepVel ? "STEP: velocity as you play it" : "STEP: every note at velocity 100"); repaint(); }
        return;
    }
    if (c != nullptr && velLane().contains (e.getPosition()) && ! e.mods.isPopupMenu())
    {
        painting = true;
        paintVelocity (e.position);
        return;
    }
    if (const int k = keyAt (e.position); k >= 0 && ! e.mods.isPopupMenu()) { grabKeyboardFocus(); holdKey (k); return; }
    if (c == nullptr || ! area().contains (e.getPosition())) return;
    grabKeyboardFocus();
    prune();
    auto* um = &s.edit->getUndoManager();
    const bool ctrl = e.mods.isCommandDown() || e.mods.isCtrlDown();

    /* ctrl+drag: a selection frame (ctrl+click on a note: add it / take it away) */
    if (ctrl && ! e.mods.isPopupMenu())
    {
        bandStart = e.position;
        band = {};
        banding = true;
        bandBase = e.mods.isShiftDown() ? sel : Array<te::MidiNote*>();
        bandToggle = noteAt (e.position);
        return;
    }
    /* ctrl + right-click: the edit menu; right-click: delete (drag on with it held: delete every note you pass) */
    if (e.mods.isPopupMenu() && ctrl) { if (auto* n = noteAt (e.position)) if (! sel.contains (n)) { sel.clear(); sel.add (n); } noteMenu(); return; }
    if (e.mods.isPopupMenu())
    {
        if (auto* n = noteAt (e.position))
        {
            const bool many = sel.contains (n) && sel.size() > 1;
            if (many) { for (auto* x : sel) c->getSequence().removeNote (*x, um); sel.clear(); }
            else { c->getSequence().removeNote (*n, um); sel.removeAllInstancesOf (n); }
        }
        drag = nullptr;
        mode = erase;
        repaint();
        return;
    }
    if (auto* n = noteAt (e.position))
    {
        if (e.mods.isAltDown()) { c->getSequence().removeNote (*n, um); sel.removeAllInstancesOf (n); drag = nullptr; repaint(); return; }
        if (! sel.contains (n)) { if (! e.mods.isShiftDown()) sel.clear(); sel.add (n); }
        drag = n;
        const float x0 = beatToX (n->getStartBeat().inBeats()), x1 = beatToX ((n->getStartBeat() + n->getLengthBeats()).inBeats());
        const float edge = jmin (7.0f, (x1 - x0) * 0.3f);   /* both ends: drag to make it longer or shorter */
        mode = e.position.x > x1 - edge ? resize : e.position.x < x0 + edge ? resizeL : move;
        audition (n->getNoteNumber());      /* its ends too: a short note is hardly anything else */
    }
    else
    {
        if (! sel.isEmpty()) { sel.clear(); repaint(); return; }   /* first click on empty space: deselect */
        const double b = snap (xToBeat (e.position.x));
        if (b < 0 || b >= c->getLengthInBeats().inBeats()) return;
        drag = c->getSequence().addNote (yToNote (e.position.y), te::BeatPosition::fromBeats (b), te::BeatDuration::fromBeats (lastLen), 100, 0, um);
        sel.clear();
        sel.add (drag);
        mode = resize;
        audition (drag->getNoteNumber());
    }
    grabBeat = xToBeat (e.position.x);
    grabNote = yToNote (e.position.y);
    starts.clear();
    for (auto* n : sel) starts.add ({ n->getStartBeat().inBeats(), n->getLengthBeats().inBeats(), n->getNoteNumber() });
    startBeat = drag->getStartBeat().inBeats();
    startLen = drag->getLengthBeats().inBeats();
    startNote = drag->getNoteNumber();
}

/* the velocity of the notes under the mouse's x (only the selected ones, when there is a selection) */
void PianoRoll::paintVelocity (Point<float> p)
{
    auto* c = s.selectedClip();
    if (c == nullptr) return;
    auto inner = velLane().toFloat().reduced (0, 6);
    const int v = jlimit (1, 127, roundToInt ((inner.getBottom() - p.y) / inner.getHeight() * 127.0f));
    for (auto* n : c->getSequence().getNotes())
    {
        const float x = beatToX (n->getStartBeat().inBeats());
        if (std::abs (p.x - (x + 2.0f)) > 5.0f) continue;
        if (! sel.isEmpty() && ! sel.contains (n)) continue;
        n->setVelocity (v, &s.edit->getUndoManager());
    }
    repaint();
}

void PianoRoll::mouseDrag (const MouseEvent& e)
{
    if (keyDown >= 0) { if (const int k = keyAt (e.position.withX (4.0f)); k >= 0 && k != keyDown) holdKey (k); return; }
    if (painting)
    {
        /* drawing across: every note passed on the way, at the height under the mouse */
        paintVelocity (e.position);
        return;
    }
    if (banding)
    {
        band = Rectangle<float> (bandStart, e.position);
        Array<te::MidiNote*> now = bandBase;
        if (auto* c = s.selectedClip())
            for (auto* n : c->getSequence().getNotes())
            {
                Rectangle<float> r (beatToX (n->getStartBeat().inBeats()), noteToY (n->getNoteNumber()),
                                    jmax (3.0f, (float) n->getLengthBeats().inBeats() * pxPerBeat), noteH);
                if (r.intersects (band)) now.addIfNotAlreadyThere (n);
            }
        sel = now;
        repaint();
        return;
    }
    if (mode == erase)
    {
        if (auto* c = s.selectedClip())
            if (auto* n = noteAt (e.position)) { c->getSequence().removeNote (*n, &s.edit->getUndoManager()); sel.removeAllInstancesOf (n); repaint(); }
        return;
    }
    if (drag == nullptr) return;
    auto* um = &s.edit->getUndoManager();
    const double d = xToBeat (e.position.x) - grabBeat;
    if (mode == move)
    {
        double step = std::round (d / grid) * grid;
        int dn = yToNote (e.position.y) - grabNote;
        for (auto& st : starts) { step = jmax (step, -st.start); dn = jlimit (-st.note, 127 - st.note, dn); }
        for (int i = 0; i < sel.size(); ++i)
        {
            sel[i]->setStartAndLength (te::BeatPosition::fromBeats (starts[i].start + step), te::BeatDuration::fromBeats (starts[i].len), um);
            sel[i]->setNoteNumber (starts[i].note + dn, um);
        }
        if (drag != nullptr && drag->getNoteNumber() != lastHeard) audition (drag->getNoteNumber());
    }
    else if (mode == resizeL)
    {
        /* the left end: earlier start, the end stays where it was */
        const double dl = std::round (d / grid) * grid;
        for (int i = 0; i < sel.size(); ++i)
        {
            const double end = starts[i].start + starts[i].len;
            const double st = jlimit (0.0, end - grid, starts[i].start + dl);
            sel[i]->setStartAndLength (te::BeatPosition::fromBeats (st), te::BeatDuration::fromBeats (end - st), um);
        }
    }
    else if (mode == resize)
    {
        const double dl = std::round (d / grid) * grid;
        for (int i = 0; i < sel.size(); ++i)
            sel[i]->setStartAndLength (te::BeatPosition::fromBeats (starts[i].start), te::BeatDuration::fromBeats (jmax (grid, starts[i].len + dl)), um);
        lastLen = jmax (grid, startLen + dl);
    }
    repaint();
}

/* the keys on the left: held, they play the clip's track, and slide from one to the next */
int PianoRoll::keyAt (Point<float> p) const
{
    if (s.selectedClip() == nullptr || p.x < 0.0f || p.x >= (float) keyW || p.y < (float) headH || p.y >= (float) (getHeight() - velH)) return -1;
    const int n = yToNote (p.y);
    return n >= 0 && n < 128 ? n : -1;
}

void PianoRoll::holdKey (int note)
{
    static const te::MPESourceID src = te::createUniqueMPESourceID();
    if (keyDown >= 0 && s.edit != nullptr)
        if (auto* t = dynamic_cast<te::AudioTrack*> (te::findTrackForID (*s.edit, keyTrack))) t->injectLiveMidiMessage (MidiMessage::noteOff (1, keyDown), src);
    keyDown = -1;
    if (auto* c = s.selectedClip(); note >= 0 && c != nullptr)
        if (auto* t = dynamic_cast<te::AudioTrack*> (c->getTrack())) { keyDown = note; keyTrack = t->itemID; t->injectLiveMidiMessage (MidiMessage::noteOn (1, note, (uint8) 100), src); }
    repaint();
}

/* a short hit of the note on the clip's track, so you hear what you touch - unless the song plays just this note now */
void PianoRoll::audition (int note)
{
    lastHeard = note;
    auto* c = s.selectedClip();
    if (c == nullptr) return;
    if (s.edit->getTransport().isPlaying())
    {
        const double at = playheadInClip();
        for (auto* n : c->getSequence().getNotes())
            if (n->getNoteNumber() == note && at >= n->getStartBeat().inBeats() - 0.5 && at < (n->getStartBeat() + n->getLengthBeats()).inBeats()) return;
    }
    auto* t = dynamic_cast<te::AudioTrack*> (c->getTrack());
    if (t == nullptr) return;
    static const te::MPESourceID src = te::createUniqueMPESourceID();
    t->injectLiveMidiMessage (MidiMessage::noteOn (1, note, (uint8) 100), src);
    /* the note-off goes to the same track, even if another clip or track is selected by then (else the note hangs) */
    Component::SafePointer<PianoRoll> self (this);
    Timer::callAfterDelay (260, [self, note, id = t->itemID] {
        if (self == nullptr || self->s.edit == nullptr) return;
        if (auto* tr = dynamic_cast<te::AudioTrack*> (te::findTrackForID (*self->s.edit, id))) tr->injectLiveMidiMessage (MidiMessage::noteOff (1, note), src);
    });
}

void PianoRoll::mouseUp (const MouseEvent& e)
{
    if (keyDown >= 0) { holdKey (-1); return; }
    if (painting) { painting = false; return; }
    if (banding && band.getWidth() < 3 && band.getHeight() < 3 && bandToggle != nullptr)
    {
        sel = bandBase.isEmpty() ? sel : bandBase;
        if (sel.contains (bandToggle)) sel.removeAllInstancesOf (bandToggle); else sel.add (bandToggle);
    }
    ignoreUnused (e);
    banding = false;
    bandToggle = nullptr;
    drag = nullptr;
    mode = none;
    lastHeard = -1;
    lookAt (e.position);
    repaint();
}

void PianoRoll::paintOverChildren (Graphics& g)
{
    if (stepInput)
    {
        /* the step position: where the next played note goes */
        if (auto* c = s.selectedClip())
        {
            ignoreUnused (c);
            const float x = beatToX (stepPos);
            g.setColour (theme::WARN.withAlpha (0.18f)); g.fillRect (x, (float) headH, (float) stepLen * pxPerBeat, (float) getHeight() - headH - velH);
            g.setColour (theme::WARN); g.fillRect (x - 1.0f, (float) headH, 2.0f, (float) getHeight() - headH);
            theme::print (g, "STEP", Rectangle<float> (x + 4, (float) headH + 2, 60, 14), Justification::centredLeft, 10.5f, theme::WARN);
        }
    }
    if (! banding) return;
    g.setColour (theme::GLOW.withAlpha (0.12f)); g.fillRect (band);
    g.setColour (theme::GLOW.withAlpha (0.8f)); g.drawRect (band, 1.0f);
}

/* ------- editing the selected notes ------- */
void PianoRoll::selectAll()
{
    sel.clear();
    if (auto* c = s.selectedClip()) for (auto* n : c->getSequence().getNotes()) sel.add (n);
    repaint();
}

void PianoRoll::deleteSelected()
{
    auto* c = s.selectedClip();
    if (c == nullptr) return;
    for (auto* n : sel) c->getSequence().removeNote (*n, &s.edit->getUndoManager());
    sel.clear();
    repaint();
}

void PianoRoll::copySelected()
{
    noteClip.clear();
    double first = 1.0e9;
    for (auto* n : sel) first = jmin (first, n->getStartBeat().inBeats());
    for (auto* n : sel) noteClip.add ({ n->getStartBeat().inBeats() - first, n->getLengthBeats().inBeats(), n->getNoteNumber(), n->getVelocity() });
}

void PianoRoll::paste (double at)
{
    auto* c = s.selectedClip();
    if (c == nullptr || noteClip.isEmpty()) return;
    auto* um = &s.edit->getUndoManager();
    sel.clear();
    for (auto& n : noteClip)
        if (at + n.start < c->getLengthInBeats().inBeats())
            sel.add (c->getSequence().addNote (n.note, te::BeatPosition::fromBeats (at + n.start), te::BeatDuration::fromBeats (n.len), n.vel, 0, um));
    repaint();
}

double PianoRoll::selectionEnd() const
{
    double e = 0;
    for (auto* n : sel) e = jmax (e, (n->getStartBeat() + n->getLengthBeats()).inBeats());
    return bars::snapUp (*s.edit, e + songOf(), grid) - songOf();
}

double PianoRoll::selectionStart() const
{
    double b = 1.0e9;
    for (auto* n : sel) b = jmin (b, n->getStartBeat().inBeats());
    return b;
}

void PianoRoll::transposeSelected (int st)
{
    for (auto* n : sel) n->setNoteNumber (jlimit (0, 127, n->getNoteNumber() + st), &s.edit->getUndoManager());
    repaint();
}

void PianoRoll::nudgeSelected (double beats)
{
    for (auto* n : sel) if (n->getStartBeat().inBeats() + beats < 0) return;
    for (auto* n : sel) n->setStartAndLength (n->getStartBeat() + te::BeatDuration::fromBeats (beats), n->getLengthBeats(), &s.edit->getUndoManager());
    repaint();
}

void PianoRoll::quantizeSelected()
{
    for (auto* n : sel)
        n->setStartAndLength (te::BeatPosition::fromBeats (jmax (0.0, bars::snap (*s.edit, n->getStartBeat().inBeats() + songOf(), grid) - songOf())), n->getLengthBeats(), &s.edit->getUndoManager());
    repaint();
}

void PianoRoll::setVelocity (int v)
{
    for (auto* n : sel) n->setVelocity (v, &s.edit->getUndoManager());
    repaint();
}

/* what the other MIDI clips play while this one sounds: the beat in this clip, the note, the track's colour */
void PianoRoll::eachGhost (const std::function<void (double, te::MidiNote&, Colour)>& f) const
{
    auto* c = s.selectedClip();
    if (c == nullptr) return;
    const double cs = beatOf (*s.edit, c->getEditTimeRange().getStart()), ce = cs + c->getLengthInBeats().inBeats();
    for (auto* t : s.tracks())
        for (auto* oc0 : t->getClips())
        {
            auto* oc = dynamic_cast<te::MidiClip*> (oc0);
            if (oc == nullptr || oc == c) continue;
            const double os = beatOf (*s.edit, oc->getEditTimeRange().getStart()), oe = os + oc->getLengthInBeats().inBeats();
            if (oe <= cs || os >= ce) continue;
            const double off = oc->getOffsetInBeats().inBeats();
            const Colour tint = theme::lamp (t->getColour()).interpolatedWith (Colours::white, 0.35f);
            for (auto* n : oc->getSequence().getNotes())
                if (const double b = os + n->getStartBeat().inBeats() - off; b >= os && b < oe) f (b - cs, *n, tint);
        }
}

void PianoRoll::toggleGhosts()
{
    s.edit->state.setProperty ("d4wnGhosts", ! ghosts(), nullptr);
    /* they may well play above or below what you see */
    int all = 0, seen = 0, above = 0;
    if (ghosts()) eachGhost ([&] (double, te::MidiNote& n, Colour) { ++all; const float y = noteToY (n.getNoteNumber()); if (y + noteH > (float) headH && y < (float) (getHeight() - velH)) ++seen; else if (y < (float) headH) ++above; });
    s.say (! ghosts() ? "GHOSTS off" : all == 0 ? "GHOSTS on: no other track plays notes at this place" : seen > 0 ? "GHOSTS: what the other tracks play here, faint, in their colours"
           : above * 2 > all ? "GHOSTS on: the other tracks play higher, scroll up to see them" : "GHOSTS on: the other tracks play lower, scroll down to see them");
    repaint();
}

void PianoRoll::noteMenu()
{
    prune();
    const bool any = ! sel.isEmpty();
    PopupMenu m;
    m.addItem ("Select all\tCtrl+A", [this] { selectAll(); });
    m.addSeparator();
    m.addItem ("Cut\tCtrl+X", any, false, [this] { copySelected(); deleteSelected(); });
    m.addItem ("Copy\tCtrl+C", any, false, [this] { copySelected(); });
    m.addItem ("Paste at playhead\tCtrl+V", ! noteClip.isEmpty(), false, [this] { paste (playheadInClip()); });
    m.addItem ("Duplicate\tCtrl+D", any, false, [this] { copySelected(); paste (selectionEnd()); });
    m.addItem ("Delete\tDel", any, false, [this] { deleteSelected(); });
    m.addSeparator();
    m.addItem ("Quantize to grid\tQ", any, false, [this] { quantizeSelected(); });
    m.addItem ("Fold: only the notes it uses\tF", true, folded, [this] { toggleFold(); });
    m.addItem ("STEP: play chords in, one step each\tI", true, stepInput, [this] { toggleStepInput(); });
    PopupMenu tr;
    for (int st : { 12, 7, 5, 1, -1, -5, -7, -12 }) tr.addItem ((st > 0 ? "+" : "") + String (st), [this, st] { transposeSelected (st); });
    m.addSubMenu ("Transpose", tr, any);
    PopupMenu vel;
    for (int v : { 127, 110, 100, 80, 60, 40 }) vel.addItem (String (v), [this, v] { setVelocity (v); });
    m.addSubMenu ("Velocity", vel, any);
    PopupMenu gr;
    for (auto [name, g] : { std::pair<const char*, double> { "1/4", 1.0 }, { "1/8", 0.5 }, { "1/16", 0.25 }, { "1/32", 0.125 } })
        gr.addItem (name, true, s.snapOn() && grid == g, [this, g] { s.setGrid (g); repaint(); });
    gr.addItem ("Free (no grid)", true, ! s.snapOn(), [this] { s.setSnap (false); repaint(); });
    m.addSeparator();
    m.addSubMenu ("Grid", gr);
    PopupMenu sc;
    static const char* keys[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    const int cur = scaleSetting (s);
    auto setScale = [this] (int v) { s.edit->state.setProperty ("d4wnScale", v, &s.edit->getUndoManager()); repaint(); };
    sc.addItem ("Off", true, cur < 0, [setScale] { setScale (-1); });
    sc.addItem ("Like the CHORD MODE set", true, cur == 100, [setScale] { setScale (100); });
    PopupMenu majors, minors;
    for (int k = 0; k < 12; ++k) { majors.addItem (keys[k], true, cur == k, [setScale, k] { setScale (k); }); minors.addItem (String (keys[k]) + "m", true, cur == 12 + k, [setScale, k] { setScale (12 + k); }); }
    sc.addSubMenu ("Major", majors);
    sc.addSubMenu ("Minor", minors);
    m.addSubMenu ("Scale", sc);
    m.addItem ("Move notes into the scale", any && cur >= 0, false, [this] { fitToScale(); });
    m.addItem ("Humanize (timing and velocity, a little)", any, false, [this] { humanize(); });
    /* the MIDI tools of Ableton 12 and FL Studio that matter most, on the selected notes (or all of them) */
    PopupMenu tools;
    for (auto [name, id] : { std::pair<const char*, int> { "Chop (into the grid)", 1 }, { "Strum up", 2 }, { "Strum down", 3 }, { "Arpeggiate up", 4 },
                             { "Arpeggiate down", 5 }, { "Flam", 6 }, { "Reverse", 7 }, { "Invert (upside down)", 8 }, { "Double speed", 9 },
                             { "Half speed", 10 }, { "Legato (each note to the next)", 11 }, { "Random velocity", 12 }, { "Octave up on every 2nd note", 13 } })
        tools.addItem (name, [this, id = id] { tool (id); });
    m.addSubMenu ("Tools", tools);
    m.addItem ("Ghost notes of the other tracks", true, ghosts(), [this] { toggleGhosts(); });
    m.showMenuAsync ({});
}

void PianoRoll::tool (int id)
{
    auto* c = s.selectedClip();
    if (c == nullptr) return;
    auto* um = &s.edit->getUndoManager();
    auto& seq = c->getSequence();
    Array<te::MidiNote*> ns;
    if (sel.isEmpty()) for (auto* n : seq.getNotes()) ns.add (n); else ns = sel;
    if (ns.isEmpty()) return;
    std::sort (ns.begin(), ns.end(), [] (te::MidiNote* a, te::MidiNote* b) {
        return a->getStartBeat() != b->getStartBeat() ? a->getStartBeat() < b->getStartBeat() : a->getNoteNumber() < b->getNoteNumber(); });
    auto st = [] (te::MidiNote* n) { return n->getStartBeat().inBeats(); };
    auto len = [] (te::MidiNote* n) { return n->getLengthBeats().inBeats(); };
    auto set = [um] (te::MidiNote* n, double s0, double l) { n->setStartAndLength (te::BeatPosition::fromBeats (jmax (0.0, s0)), te::BeatDuration::fromBeats (jmax (1.0 / 64, l)), um); };
    double first = 1e9, last = 0;
    for (auto* n : ns) { first = jmin (first, st (n)); last = jmax (last, st (n) + len (n)); }
    /* chords: notes that start together */
    auto chords = [&] {
        Array<Array<te::MidiNote*>> out;
        for (auto* n : ns)
            if (! out.isEmpty() && std::abs (st (out.getLast().getFirst()) - st (n)) < 1.0e-6) out.getReference (out.size() - 1).add (n);
            else out.add ({ n });
        return out;
    };
    Random rnd;
    switch (id)
    {
        case 1:   /* chop */
            for (auto* n : ns)
            {
                const double s0 = st (n), l = len (n);
                if (l <= grid + 1.0e-6) continue;
                set (n, s0, grid);
                for (double b = s0 + grid; b < s0 + l - 1.0e-6; b += grid)
                    sel.add (seq.addNote (n->getNoteNumber(), te::BeatPosition::fromBeats (b), te::BeatDuration::fromBeats (jmin (grid, s0 + l - b)), n->getVelocity(), 0, um));
            }
            break;
        case 2: case 3:   /* strum: each note of a chord a 1/64 later, low to high or high to low */
            for (auto& ch : chords())
                for (int i = 0; i < ch.size(); ++i)
                {
                    auto* n = ch[id == 2 ? i : ch.size() - 1 - i];
                    set (n, st (n) + i / 64.0 * 2.0, len (n) - i / 64.0 * 2.0);
                }
            break;
        case 4: case 5:   /* arpeggiate: a chord becomes its notes one after the other in the grid */
            for (auto& ch : chords())
            {
                const double s0 = st (ch[0]), span = len (ch[0]);
                int k = 0;
                for (double b = s0; b < s0 + span - 1.0e-6; b += grid, ++k)
                {
                    auto* src = ch[id == 4 ? k % ch.size() : ch.size() - 1 - k % ch.size()];
                    if (k < ch.size()) set (src, b, grid);
                    else sel.add (seq.addNote (src->getNoteNumber(), te::BeatPosition::fromBeats (b), te::BeatDuration::fromBeats (grid), src->getVelocity(), 0, um));
                }
            }
            break;
        case 6:   /* flam: a quiet note just before */
            for (auto* n : ns)
                seq.addNote (n->getNoteNumber(), te::BeatPosition::fromBeats (jmax (0.0, st (n) - 1.0 / 32)), te::BeatDuration::fromBeats (1.0 / 32), jmax (1, n->getVelocity() / 2), 0, um);
            break;
        case 7:   /* reverse: the time mirrored */
            for (auto* n : ns) set (n, first + last - (st (n) + len (n)), len (n));
            break;
        case 8:   /* invert: the pitches mirrored around the middle */
        {
            int lo = 127, hi = 0;
            for (auto* n : ns) { lo = jmin (lo, n->getNoteNumber()); hi = jmax (hi, n->getNoteNumber()); }
            for (auto* n : ns) n->setNoteNumber (lo + hi - n->getNoteNumber(), um);
            break;
        }
        case 9: case 10:   /* double / half speed */
        {
            const double f = id == 9 ? 0.5 : 2.0;
            for (auto* n : ns) set (n, first + (st (n) - first) * f, len (n) * f);
            break;
        }
        case 11:   /* legato */
            for (int i = 0; i < ns.size(); ++i)
            {
                double next = -1;
                for (int j = i + 1; j < ns.size(); ++j) if (st (ns[j]) > st (ns[i]) + 1.0e-6) { next = st (ns[j]); break; }
                if (next > 0) set (ns[i], st (ns[i]), next - st (ns[i]));
            }
            break;
        case 12:
            for (auto* n : ns) n->setVelocity (jlimit (1, 127, 70 + rnd.nextInt (57)), um);
            break;
        case 13:
            for (int i = 1; i < ns.size(); i += 2) ns[i]->setNoteNumber (jmin (127, ns[i]->getNoteNumber() + 12), um);
            break;
        default: break;
    }
    repaint();
}

void PianoRoll::fitToScale()
{
    auto* c = s.selectedClip();
    if (c == nullptr) return;
    auto* um = &s.edit->getUndoManager();
    for (auto* n : sel)
    {
        bool r = false;
        int p = n->getNoteNumber();
        for (int d = 0; d < 6; ++d)
        {
            if (inScale (s, p - d, r)) { p -= d; break; }
            if (inScale (s, p + d, r)) { p += d; break; }
        }
        if (p != n->getNoteNumber()) n->setNoteNumber (jlimit (0, 127, p), um);
    }
    repaint();
}

/* a little life: timing within +-1/64, velocity +-8 - like a player, not a machine */
void PianoRoll::humanize()
{
    auto* c = s.selectedClip();
    if (c == nullptr) return;
    auto* um = &s.edit->getUndoManager();
    Random rnd;
    for (auto* n : sel)
    {
        const double st = jmax (0.0, n->getStartBeat().inBeats() + (rnd.nextDouble() - 0.5) * 0.03125);
        n->setStartAndLength (te::BeatPosition::fromBeats (st), n->getLengthBeats(), um);
        n->setVelocity (jlimit (1, 127, n->getVelocity() + rnd.nextInt ({ -8, 9 })), um);
    }
    repaint();
}

double PianoRoll::playheadInClip() const
{
    auto* c = s.selectedClip();
    if (c == nullptr) return 0;
    const double rel = s.beatsNow() - beatOf (*s.edit, c->getEditTimeRange().getStart());
    return jlimit (0.0, c->getLengthInBeats().inBeats(), snap (rel));
}

bool PianoRoll::keyPressed (const KeyPress& k)
{
    prune();
    const auto cmd = ModifierKeys::commandModifier, shift = ModifierKeys::shiftModifier;
    if (k == KeyPress ('a', cmd, 0)) { selectAll(); return true; }
    if (k == KeyPress ('f', 0, 0)) { toggleFold(); return true; }
    if (k == KeyPress ('i', 0, 0)) { toggleStepInput(); return true; }
    if (stepInput && (k == KeyPress::rightKey || k == KeyPress::spaceKey) && ! k.getModifiers().isAnyModifierKeyDown()) { stepRest(); return true; }
    if (stepInput && k == KeyPress::leftKey && ! k.getModifiers().isAnyModifierKeyDown()) { stepPos = jmax (0.0, stepPos - stepLen); stepDone.clear(); repaint(); return true; }
    if (stepInput && k == KeyPress::backspaceKey && ! stepDone.empty()) { stepUndo(); return true; }
    if (k == KeyPress::deleteKey || k == KeyPress::backspaceKey) { deleteSelected(); return true; }
    if (k == KeyPress ('c', cmd, 0)) { copySelected(); return true; }
    if (k == KeyPress ('x', cmd, 0)) { copySelected(); deleteSelected(); return true; }
    if (k == KeyPress ('v', cmd, 0)) { paste (playheadInClip()); return true; }
    if (k == KeyPress ('d', cmd, 0)) { copySelected(); paste (selectionEnd()); return true; }
    if (k == KeyPress ('q', 0, 0)) { quantizeSelected(); return true; }
    if (k == KeyPress (KeyPress::upKey, 0, 0)) { transposeSelected (1); return true; }
    if (k == KeyPress (KeyPress::downKey, 0, 0)) { transposeSelected (-1); return true; }
    if (k == KeyPress (KeyPress::upKey, shift, 0)) { transposeSelected (12); return true; }
    if (k == KeyPress (KeyPress::downKey, shift, 0)) { transposeSelected (-12); return true; }
    if (k == KeyPress (KeyPress::leftKey, 0, 0)) { nudgeSelected (-grid); return true; }
    if (k == KeyPress (KeyPress::rightKey, 0, 0)) { nudgeSelected (grid); return true; }
    if (k == KeyPress::escapeKey) { sel.clear(); repaint(); return true; }
    return false;
}

void PianoRoll::lookAt (Point<float> p)
{
    const bool here = s.selectedClip() != nullptr && area().toFloat().contains (p);
    auto* n = here ? noteAt (p) : nullptr;
    const int row = here ? n != nullptr ? n->getNoteNumber() : jlimit (0, 127, yToNote (p.y)) : keyAt (p);
    if (row == overRow && overNote == (n != nullptr)) return;
    overRow = row; overNote = n != nullptr; repaint (0, 0, keyW, getHeight());
}

void PianoRoll::mouseMove (const MouseEvent& e)
{
    lookAt (e.position);
    auto* n = noteAt (e.position);
    bool edge = false;
    if (n != nullptr)
    {
        const float x0 = beatToX (n->getStartBeat().inBeats()), x1 = beatToX ((n->getStartBeat() + n->getLengthBeats()).inBeats());
        const float w = jmin (7.0f, (x1 - x0) * 0.3f);
        edge = e.position.x > x1 - w || e.position.x < x0 + w;
    }
    setMouseCursor (edge ? MouseCursor::LeftRightResizeCursor : MouseCursor::NormalCursor);
}

void PianoRoll::mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w)
{
    if (e.mods.isCommandDown() || e.mods.isCtrlDown())
    {
        /* zoom around the mouse (Cubase): the beat under the pointer stays where it is */
        const float mx = jmax ((float) keyW, (float) e.x);
        const double anchor = xToBeat (mx);
        pxPerBeat = jlimit (12.0f, 400.0f, pxPerBeat * (w.deltaY > 0 ? 1.15f : 1 / 1.15f));
        scrollBeats = jmax (0.0f, (float) (anchor - (mx - (float) keyW) / pxPerBeat));
    }
    else if (e.mods.isShiftDown())
        scrollBeats = jmax (0.0f, scrollBeats - w.deltaY * 100 / pxPerBeat);
    else
        topNote = folded ? jlimit (0.0f, (float) rows.size() + 4.0f, topNote + w.deltaY * 6) : jlimit (20.0f, 127.0f, topNote + w.deltaY * 12);
    repaint();
}

/* ============================================================================ TrackView === */
/* SAMPLER tab: the selected drum lane's sample, its shape and how it plays (the same pages as the inspector, big) */
namespace
{
struct SamplerTab : Component, public FileDragAndDropTarget, private ChangeListener
{
    explicit SamplerTab (Session& se) : s (se), lanes (se)
    {
        addAndMakeVisible (lanes);
        lanes.lane = [this] { return s.beatLane; };
        lanes.onLoad = [this] {
            auto fc = std::make_shared<FileChooser> ("Load a sample", File(), "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3");
            fc->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [this, fc] (const FileChooser& f) {
                auto file = f.getResult();
                auto* sc = s.stepClip();
                auto* k = s.ensureKit();
                auto* ch = sc != nullptr ? sc->getChannels()[s.beatLane] : nullptr;
                if (! file.existsAsFile() || k == nullptr || ch == nullptr) return;
                k->removePad (ch->noteNumber.get());
                k->setPadFile (ch->noteNumber.get(), file);
                ch->name = file.getFileNameWithoutExtension();
                s.changed();
            });
        };
        lanes.onSlice = [this] (const File& f) { SliceDialog::open (s, f); };
        const char* names[3] = { "SAMPLE", "SHAPE", "PLAY" };
        for (int i = 0; i < 3; ++i)
        {
            auto& b = pages[i];
            b.text = names[i];
            b.textHeight = 11.0f;
            addAndMakeVisible (b);
            b.isOn = [this, i] { return lanes.page == i + 1; };
            b.onClick = [this, i] { lanes.page = i + 1; lanes.update(); for (auto& x : pages) x.repaint(); };
        }
        s.addChangeListener (this);
    }
    ~SamplerTab() override { s.removeChangeListener (this); }
    /* a sample dropped anywhere on SAMPLER: into the selected lane (no beat yet: one is made) */
    bool isInterestedInFileDrag (const StringArray& files) override
    {
        for (auto& f : files) if (File (f).hasFileExtension ("wav;aif;aiff;flac;ogg;mp3")) return true;
        return false;
    }
    void fileDragEnter (const StringArray&, int, int) override { dropHover = true; repaint(); }
    void fileDragExit (const StringArray&) override { dropHover = false; repaint(); }
    void filesDropped (const StringArray& files, int, int) override
    {
        dropHover = false;
        File file;
        for (auto& f : files) if (File (f).hasFileExtension ("wav;aif;aiff;flac;ogg;mp3")) { file = File (f); break; }
        if (! file.existsAsFile()) return;
        if (s.beatTrack() == nullptr) s.addBeatTrack();
        auto* sc = s.stepClip();
        auto* k = s.ensureKit();
        if (sc == nullptr || k == nullptr) { s.say ("Samples go into the built-in K1T: switch KIT to \"K1T\" first"); repaint(); return; }
        if (sc->getChannels().isEmpty()) { sc->insertNewChannel (0); if (auto* c0 = sc->getChannels()[0]) c0->noteNumber = s.freeLaneNote(); }
        auto* ch = sc->getChannels()[jlimit (0, sc->getChannels().size() - 1, s.beatLane)];
        if (ch == nullptr) return;
        k->removePad (ch->noteNumber.get());
        k->setPadFile (ch->noteNumber.get(), file);
        ch->name = file.getFileNameWithoutExtension();
        s.say (file.getFileName() + " is on lane " + String (s.beatLane + 1));
        s.changed();
        resized();
        repaint();
    }
    bool dropHover = false;
    void changeListenerCallback (ChangeBroadcaster*) override { if (isVisible()) { lanes.update(); repaint(); } }
    void visibilityChanged() override { if (isVisible()) lanes.update(); }
    void paint (Graphics& g) override
    {
        g.fillAll (theme::BG);
        if (s.kit() == nullptr || s.stepClip() == nullptr)
            theme::print (g, "No drum lanes yet: drop a sample here", getLocalBounds().toFloat(), Justification::centred, 13.0f, theme::DIM);
    }
    void paintOverChildren (Graphics& g) override
    {
        if (! dropHover) return;
        g.setColour (theme::GLOW.withAlpha (0.12f)); g.fillRect (getLocalBounds());
        g.setColour (theme::GLOW); g.drawRect (getLocalBounds().reduced (2), 2);
        theme::print (g, "DROP: the sample goes onto lane " + String (s.beatLane + 1), getLocalBounds().toFloat(), Justification::centred, 15.0f, theme::GLOW);
    }
    void resized() override
    {
        auto r = getLocalBounds().reduced (10, 6);
        auto top = r.removeFromTop (28);
        for (auto& b : pages) { b.setBounds (top.removeFromLeft (96)); top.removeFromLeft (4); }
        r.removeFromTop (6);
        lanes.setBounds (r);
        lanes.setVisible (s.kit() != nullptr && s.stepClip() != nullptr);
    }
    Session& s;
    LanePanel lanes;
    CapButton pages[3] { { "", 301 }, { "", 302 }, { "", 303 } };
};

/* REMOTE tab: the controller - found or not, the last thing it sent, what its 8 knobs drive on this track, LEARN */
struct RemoteTab : Component, private Timer
{
    explicit RemoteTab (Session& se) : s (se)
    {
        for (auto* b : { &learn, &forget, &rescan, &relearn, &toPlugin }) { addAndMakeVisible (b); b->textHeight = 11.0f; }
        toPlugin.isOn = [this] { return s.knobsToPlugin(); };
        toPlugin.onClick = [this] { s.setKnobsToPlugin (! s.knobsToPlugin()); repaint(); };
        toPlugin.setTooltip ("On: the controller's knobs go to the plugin as MIDI (its own right-click MIDI learn works). Off: D4WN puts the plugin's main knobs on them");
        learn.onClick = [this] { s.startKnobLearn(); };
        learn.setTooltip ("LEARN (L): move a knob in a plugin, then turn a controller knob - that knob drives it on this track");
        forget.onClick = [this] { s.forgetLearnedKnobs(); repaint(); };
        forget.setTooltip ("This track's knobs go back to following the selection");
        rescan.onClick = [this] { s.surfaceScan(); repaint(); };
        rescan.setTooltip ("Look for the controller again (plugged in after D4WN started)");
        relearn.onClick = [this] { s.surfaceRelearn(); repaint(); };
        relearn.setTooltip ("Teach D4WN your controller's knobs again: turn knob 1, then 2 ... 8");
        startTimerHz (8);
    }
    void timerCallback() override { if (isShowing()) repaint(); }
    void paint (Graphics& g) override
    {
        using namespace theme;
        g.fillAll (BG);
        auto r = getLocalBounds().reduced (14, 10);
        r.removeFromTop (36);
        auto& sf = surface::Shared::get();
        const bool found = s.surfaceName.isNotEmpty();
        print (g, found ? s.surfaceName : String ("No controller found"), r.removeFromTop (26).toFloat(), Justification::centredLeft, 17.0f, found ? GLOW : DIM);
        const int msg = sf.monMsg.load();
        print (g, sf.monCount.load() > 0 ? "LAST: " + String::toHexString ((msg >> 16) & 0xff).toUpperCase() + " " + String ((msg >> 8) & 0x7f) + " " + String (msg & 0x7f)
                                         : String ("LAST: nothing received yet"),
               r.removeFromTop (20).toFloat(), Justification::centredLeft, 11.5f, DIM);
        r.removeFromTop (10);
        auto* t = s.selectedTrack();
        print (g, t != nullptr ? "THE 8 KNOBS ON " + t->getName().toUpperCase() : String ("THE 8 KNOBS"), r.removeFromTop (20).toFloat(), Justification::centredLeft, 11.0f, TEXT);
        const int cw = jmax (120, r.getWidth() / 4);
        for (int i = 0; i < 8; ++i)
        {
            auto cell = Rectangle<int> (r.getX() + (i % 4) * cw, r.getY() + (i / 4) * 48, cw - 8, 42).toFloat();
            g.setColour (theme::dark (0xff15171b)); g.fillRoundedRectangle (cell, 5);
            const String learned = t != nullptr ? t->state.getProperty ("d4wnKnob" + String (i)).toString() : String();
            const int v = sf.knobValue[(size_t) i].load();
            g.setColour (GLOW.withAlpha (0.8f)); g.fillRect (cell.removeFromBottom (3).withWidth (cell.getWidth() * jlimit (0, 127, v) / 127.0f));
            print (g, String (i + 1), cell.removeFromLeft (26), Justification::centred, 14.0f, GLOW);
            print (g, learned.isNotEmpty() ? "LEARNED: " + learned.fromFirstOccurrenceOf ("|", false, false) : String ("follows the selection"),
                   cell.reduced (4, 0), Justification::centredLeft, 10.5f, learned.isNotEmpty() ? TEXT : DIM);
        }
    }
    void resized() override
    {
        auto top = getLocalBounds().reduced (14, 10).removeFromTop (28);
        for (auto* b : { &toPlugin, &learn, &forget, &rescan, &relearn }) { b->setBounds (top.removeFromLeft (b == &relearn || b == &toPlugin ? 170 : 130)); top.removeFromLeft (6); }
    }
    Session& s;
    CapButton toPlugin { "KNOBS TO PLUGIN", 315 };
    CapButton learn { "LEARN", 311 }, forget { "FORGET KNOBS", 312 }, rescan { "FIND AGAIN", 313 }, relearn { "TEACH THE KNOBS", 314 };
};
}

/* PO16 (Intech Studio): its 16 pots as on the device, 4 x 4. Right-click a pot: what it should drive */
struct Po16Tab : Component, private Timer
{
    explicit Po16Tab (Session& se) : s (se) { startTimerHz (20); }
    void timerCallback() override { if (isShowing()) repaint(); }
    Rectangle<float> potArea (int i) const
    {
        auto r = getLocalBounds().reduced (14, 10).toFloat();
        r.removeFromTop (34);
        const float cell = jmin ((r.getWidth() * 0.62f) / 4.0f, r.getHeight() / 4.0f);
        return { r.getX() + (float) (i % 4) * cell, r.getY() + (float) (i / 4) * cell, cell, cell };
    }
    int potAt (Point<float> p) const { for (int i = 0; i < 16; ++i) if (potArea (i).contains (p)) return i; return -1; }
    void paint (Graphics& g) override
    {
        using namespace theme;
        g.fillAll (BG);
        auto& po = *s.po16;
        auto head = getLocalBounds().reduced (14, 10).removeFromTop (28).toFloat();
        print (g, po.connected() ? "PO16  -  " + po.deviceName : String ("PO16 - not connected"), head, Justification::centredLeft, 15.0f, po.connected() ? GLOW : DIM);
        print (g, "right-click a pot: what it drives   |   drag a pot: turn it here", head, Justification::centredRight, 11.0f, DIM);
        const int last = po.lastTouched.load();
        for (int i = 0; i < 16; ++i)
        {
            auto c = potArea (i).reduced (6);
            const auto lbl = po.label (i);
            auto kr = c.withHeight (c.getHeight() - 18).withSizeKeepingCentre (jmin (c.getWidth(), c.getHeight() - 18), jmin (c.getWidth(), c.getHeight() - 18)).reduced (4);
            const float v = po.current (i);
            const float a0 = MathConstants<float>::pi * 1.25f, a1 = MathConstants<float>::pi * 2.75f;
            Path track; track.addCentredArc (kr.getCentreX(), kr.getCentreY(), kr.getWidth() * 0.5f, kr.getWidth() * 0.5f, 0, a0, a1, true);
            g.setColour (dark (0xff2a2e35)); g.strokePath (track, PathStrokeType (3.0f, PathStrokeType::curved, PathStrokeType::rounded));
            if (lbl.isNotEmpty())
            {
                Path on; on.addCentredArc (kr.getCentreX(), kr.getCentreY(), kr.getWidth() * 0.5f, kr.getWidth() * 0.5f, 0, a0, a0 + (a1 - a0) * v, true);
                g.setColour (i == last ? WARN : GLOW); g.strokePath (on, PathStrokeType (3.0f, PathStrokeType::curved, PathStrokeType::rounded));
            }
            g.setColour (dark (0xff16181c)); g.fillEllipse (kr.reduced (kr.getWidth() * 0.16f));
            const float ang = a0 + (a1 - a0) * v - MathConstants<float>::halfPi;
            g.setColour (TEXT);
            g.drawLine (kr.getCentreX(), kr.getCentreY(), kr.getCentreX() + std::cos (ang) * kr.getWidth() * 0.3f, kr.getCentreY() + std::sin (ang) * kr.getWidth() * 0.3f, 2.0f);
            print (g, String (i + 1) + "  " + (lbl.isNotEmpty() ? lbl : String ("free")), c.removeFromBottom (16), Justification::centred, 9.5f, lbl.isNotEmpty() ? TEXT : DIM);
        }
        /* the right side: which pot moved last, and what it does */
        auto info = getLocalBounds().reduced (14, 10).toFloat();
        info.removeFromTop (40);
        info.removeFromLeft (potArea (3).getRight() - info.getX() + 24);
        if (last >= 0)
            print (g, "POT " + String (last + 1) + ": " + (po.label (last).isNotEmpty() ? po.label (last) : String ("free - right-click it")), info.removeFromTop (22), Justification::centredLeft, 13.0f, WARN);
        print (g, "SEL = it follows the selected track. A pot on one track says that track's name.", info.removeFromTop (20), Justification::centredLeft, 10.5f, DIM);
    }
    void mouseDown (const MouseEvent& e) override
    {
        const int i = potAt (e.position);
        if (i < 0) return;
        if (e.mods.isPopupMenu()) { menu (i); return; }
        dragPot = i; dragStart = s.po16->current (i);
    }
    void mouseDrag (const MouseEvent& e) override
    {
        if (dragPot >= 0) s.po16->set (dragPot, dragStart - (float) e.getDistanceFromDragStartY() / 200.0f);
    }
    void mouseUp (const MouseEvent&) override { dragPot = -1; }

    void menu (int i)
    {
        auto& po = *s.po16;
        PopupMenu m;
        m.addSectionHeader ("POT " + String (i + 1) + (po.label (i).isNotEmpty() ? ": " + po.label (i) : String()));
        auto* t = s.selectedTrack();
        /* the selected track's instrument: the knobs people reach for first, then all */
        te::Plugin* inst = nullptr;
        if (t != nullptr) for (auto* p : t->pluginList) if (p->isSynth()) { inst = p; break; }
        auto paramMenus = [&] (te::Plugin* p, const String& prefix, PopupMenu& into)
        {
            const char* best[] = { "cutoff", "reso", "attack", "decay", "sustain", "release", "drive", "env", "lfo", "mix", "detune", "glide", "volume" };
            int added = 0;
            for (auto* ap : p->getAutomatableParameters())
            {
                const auto n = ap->getParameterName().toLowerCase();
                bool good = false;
                for (auto* b : best) good = good || n.contains (b);
                if (! good || added >= 16) continue;
                const String key = prefix + ap->paramID;
                into.addItem (ap->getParameterName(), true, po.target[(size_t) i] == key, [this, i, key] { s.po16->setTarget (i, key); });
                ++added;
            }
            PopupMenu all;
            int k = 0;
            for (auto* ap : p->getAutomatableParameters())
            {
                if (++k > 200) break;
                const String key = prefix + ap->paramID;
                all.addItem (ap->getParameterName(), true, po.target[(size_t) i] == key, [this, i, key] { s.po16->setTarget (i, key); });
            }
            into.addSubMenu ("All knobs of " + p->getName(), all);
        };
        if (t != nullptr)
        {
            PopupMenu sel;
            sel.addItem ("Volume", true, po.target[(size_t) i] == "sel:vol", [this, i] { s.po16->setTarget (i, "sel:vol"); });
            sel.addItem ("Pan", true, po.target[(size_t) i] == "sel:pan", [this, i] { s.po16->setTarget (i, "sel:pan"); });
            if (inst != nullptr) { sel.addSeparator(); sel.addSectionHeader ("THE INSTRUMENT (whatever it is)"); paramMenus (inst, "sel:inst:", sel); }
            m.addSubMenu ("Follow the selected track", sel);

            PopupMenu fixed;
            const String id = t->itemID.toString();
            fixed.addItem ("Volume", true, po.target[(size_t) i] == "trk:" + id + ":vol", [this, i, id] { s.po16->setTarget (i, "trk:" + id + ":vol"); });
            fixed.addItem ("Pan", true, po.target[(size_t) i] == "trk:" + id + ":pan", [this, i, id] { s.po16->setTarget (i, "trk:" + id + ":pan"); });
            for (auto* p : t->pluginList)
            {
                if (dynamic_cast<te::VolumeAndPanPlugin*> (p) != nullptr || dynamic_cast<te::LevelMeterPlugin*> (p) != nullptr) continue;
                if (p->getAutomatableParameters().isEmpty()) continue;
                PopupMenu pm;
                paramMenus (p, "trk:" + id + ":p:" + p->itemID.toString() + ":", pm);
                fixed.addSubMenu (p->getName(), pm);
            }
            m.addSubMenu ("Only " + t->getName(), fixed);
        }
        PopupMenu master;
        master.addItem ("Master volume", true, po.target[(size_t) i] == "master:vol", [this, i] { s.po16->setTarget (i, "master:vol"); });
        for (auto* p : s.edit->getMasterPluginList())
        {
            if (p->getAutomatableParameters().isEmpty()) continue;
            PopupMenu pm;
            paramMenus (p, "master:p:" + p->itemID.toString() + ":", pm);
            master.addSubMenu (p->getName(), pm);
        }
        m.addSubMenu ("Master", master);
        m.addSeparator();
        m.addItem ("Free this pot", po.target[(size_t) i].isNotEmpty(), false, [this, i] { s.po16->setTarget (i, {}); });
        m.addItem ("This is the wrong pot - turn the right one now", po.connected(), false, [this, i] { s.po16->whichPot (i); });
        m.showMenuAsync (PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (potArea (i).toNearestInt())));
    }
    Session& s;
    int dragPot = -1;
    float dragStart = 0;
};

static std::unique_ptr<Component> makeSamplerTab (Session& s) { return std::make_unique<SamplerTab> (s); }
static std::unique_ptr<Component> makeRemoteTab (Session& s) { return std::make_unique<RemoteTab> (s); }
static std::unique_ptr<Component> makePo16Tab (Session& s) { return std::make_unique<Po16Tab> (s); }

TrackView::TrackView (Session& s, Host& h) : s_ (s), arrange (s, h), grid (s, h), keys (s), mods (s), zone (s), desk (s, h)
{
    arrange.lowerOpen = [this] { return lower >= 0; };
    arrange.synthShown = [this] { return lower == pluginT; };
    arrange.soundOpen = grid.soundOpen = [this] (te::AudioTrack& t) { return soundOpen (t); };
    arrange.pressSound = grid.pressSound = [this] (te::AudioTrack& t) { pressSound (t); };
    arrange.openLower = [this] (bool on, te::AudioTrack* t) {
        if (on && lower < 0 && t != nullptr && pluginsDocked()) if (auto* p = instrumentOf (*t)) { openPluginWindow (*p); if (lower >= 0) return; }      /* its synth */
        if (! on) setLower (-1);
        else if (lower < 0) setLower (lowerShut == pluginT && docked.shown() == nullptr ? (int) editT : lowerShut); };
    arrange.clipTouched = [this] (te::Clip& c, bool open) {
        const int want = dynamic_cast<te::StepClip*> (&c) != nullptr ? (int) drumsT : dynamic_cast<te::MidiClip*> (&c) != nullptr ? (int) editT : -1;
        if (want < 0 || want == lower || ! (open || lower == editT || lower == drumsT)) return;
        setLower (want); };
    addAndMakeVisible (arrange);
    addChildComponent (grid);
    grid.onRulerMenu = [this] (double beat) { arrange.rulerMenu (beat); };
    addAndMakeVisible (tools);
    grid.toolNow = [this] { return arrange.tool; };
    grid.pickTool = [this] (int t) { arrange.setTool (t); };
    arrange.onTool = [this] { tools.repaint(); grid.repaint(); };
    addAndMakeVisible (zone);
    addAndMakeVisible (zoneTab);
    zoneTab.textHeight = 11.0f;
    zoneTab.isOn = [this] { return zoneOpen && ! deskSide; };
    zoneTab.onClick = [this] { showSide (false); };
    addChildComponent (desk);
    addAndMakeVisible (deskTab); deskTab.textHeight = 11.0f;
    deskTab.isOn = [this] { return deskShown(); };
    deskTab.onClick = [this] { showSide (true); };
    deskTab.setTooltip ("CONTROL ROOM: the channel of the selected track with everything on it, and the MASTER beside it, in the place of the INSTRUMENTS");
    zoneOpen = s.uiSetting ("shelf", 1) != 0; deskSide = s.uiSetting ("controlRoom", 0) != 0;
    zone.setVisible (zoneOpen && ! deskSide); desk.setVisible (deskShown());
    zoneTab.setTooltip ("The instruments on the right: drag one into the song for a new track, onto a track to swap, or right-click it");
    playKeys = std::make_unique<PlayKeys> (s); addChildComponent (*playKeys);
    addAndMakeVisible (playTab); playTab.textHeight = 11.0f;
    playTab.isOn = [this] { return playKeys->isVisible(); };
    playTab.onClick = [this] { showPlayKeys (! playKeys->isVisible()); };
    playTab.setTooltip ("KEYBOARD: no MIDI keyboard? Play the selected track with the mouse, REC records it");
    if (s.uiSetting ("playKeys", 0) != 0) playKeys->open (true);
    addAndMakeVisible (keys);
    addChildComponent (mods);
    addAndMakeVisible (bar);
    samplerC = makeSamplerTab (s);
    chordsC = std::make_unique<ChordBar> (s);
    remoteC = makeRemoteTab (s);
    po16C = makePo16Tab (s);
    addChildComponent (po16C.get());
    if (s.po16 != nullptr)
        s.po16->onFound = [safe = Component::SafePointer<TrackView> (this)] { if (auto* tv = safe.getComponent()) tv->setLower (po16T); };
    samplesC = std::make_unique<SampleBrowser> (s);
    for (auto* c : { samplerC.get(), chordsC.get(), remoteC.get(), samplesC.get() }) addChildComponent (c);
    for (auto* b : { &mixTab, &notesTab, &chordsTab, &soundTab, &samplesTab, &moreTab }) { addAndMakeVisible (b); b->textHeight = 12.0f; }
    mixTab.isOn = [this] { return lower == mixT; };                              mixTab.onClick = [this] { tabClick (mixT); };
    notesTab.isOn = [this] { return lower == editT || lower == drumsT; };        notesTab.onClick = [this] { openNotes(); };
    chordsTab.isOn = [this] { return lower == chordsT; };                        chordsTab.onClick = [this] { tabClick (chordsT); };
    soundTab.isOn = [this] { return lower == pluginT; };                         soundTab.onClick = [this] { openSound(); };
    samplesTab.isOn = [this] { return lower == samplesT; };                      samplesTab.onClick = [this] { tabClick (samplesT); };
    moreTab.isOn = [this] { return moreName (lower) != nullptr; };               moreTab.onClick = [this] { moreMenu(); };
    mixTab.setTooltip ("MIX: the faders (F3)  |  double-click: big");
    notesTab.setTooltip ("NOTES: the notes of the selected track, on a drum track its steps  |  double-click: big");
    chordsTab.setTooltip ("CHORDS: one finger plays a chord, the melody always fits (F6)  |  double-click: big");
    soundTab.setTooltip ("SOUND: the synth or drum machine of the selected track, or the effect you clicked  |  double-click: big");
    samplesTab.setTooltip ("SAMPLES: your samples like on Splice - play, DOWN: the next one plays, LEFT: stop, star = FAVOURITES, the two waves = what else sounds like this, drag onto a track or lane  |  double-click: big");
    moreTab.setTooltip ("MORE: the SAMPLER of a drum lane, MODS that move any knob, REMOTE for your controller, AUTO GAIN");
    s.addChangeListener (this);
    addChildComponent (docked);
    docked.session = &s;
    docked.onGone = [this] { closePlugin(); };
    /* only where the old panel was open: another tab stays in front */
    docked.onSwapped = [this] (te::Plugin& p) { if (lower != pluginT || ! showPlugin (p)) closePlugin(); };
    for (auto* b : { &popOut, &sizeBtn, &sideBtn }) { addChildComponent (b); b->textHeight = 11.0f; }
    sideBtn.onClick = [this] { setPanelSide ((panelSide() + 1) % 3); };
    sideBtn.setTooltip ("Where the panel stands: in the MIDDLE, LEFT or RIGHT. Left and right the song goes on beside it, to work there too. Pull it up and it gets wider; when only a strip is left it takes the whole width");
    sizeBtn.setTooltip ("The size of this panel: FIT fills the zone, a fixed size stays readable (scroll if the zone is smaller)");
    sizeBtn.onClick = [this] { sizeMenu(); };
    popOut.text = "FLOAT";
    popOut.setTooltip ("Take this plugin into a window of its own: drag it by its title, onto your second screen too, size it at its corner. It opens there again next time. DOCK BACK brings it here");
    auto takeOut = [this] (bool ownWindow) {
        te::Plugin::Ptr p = docked.shown();
        docked.clear();
        setLower (notesNow());
        if (p == nullptr) return;
        if (! ownWindow && floatPluginHook()) floatPluginHook() (p.get());
        else p->showWindowExplicitly();
    };
    popOut.onClick = [takeOut] { takeOut (false); };
    popOut.onRightClick = [this, takeOut] {
        PopupMenu m;
        m.addItem ("Float (drag it to any screen)", [takeOut] { takeOut (false); });
        m.addItem ("A plain window of the system", ! docked.hasOwnPanel(), false, [takeOut] { takeOut (true); });
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (popOut));
    };
    layout.setItemLayout (0, 120, -1.0, -0.55);
    layout.setItemLayout (1, 10, 10, 10);
    /* dragging the bar sets one height for every tab (and leaves the big view) */
    /* every start: the lower zone at its small default (a third). A height you drag is kept per tab, for this session
       only - a big BEAT must never make the MIX start big the next time. */
    bar.onMoved = [this] { if (auto* lc = lowerComp (lower)) { maxed = false; tabH[heightOf (lower)] = lc->getHeight(); byHand[heightOf (lower)] = true; } };
    layout.setItemLayout (2, 120, -1.0, -0.45);
}

Component* TrackView::lowerComp (int which) const
{
    switch (which)
    {
        case editT:    return (Component*) &keys;
        case mixT:     return mixC;
        case modsT:    return (Component*) &mods;
        case pluginT:  return (Component*) &docked;
        case drumsT:   return drumsC;
        case samplerT: return samplerC.get();
        case chordsT:  return chordsC.get();
        case remoteT:  return remoteC.get();
        case samplesT: return samplesC.get();
        case po16T:    return po16C.get();
        default:       return nullptr;
    }
}

void TrackView::adopt (Component& drums, MixView& mix)
{
    drumsC = &drums; mixC = &mix;
    addChildComponent (drums);
    addChildComponent (mix);
    mix.place (false, deskShown());
    setLower (lower);
}

void TrackView::tabClick (int which)
{
    const auto now = Time::getMillisecondCounter();
    if (which == lastTab && now - lastTabAt < 400)
    {
        maxed = ! maxed;
        lastTab = -1;
        setLower (which);
        return;
    }
    lastTab = which; lastTabAt = now;
    setLower (lower == which ? -1 : which);
}

const char* TrackView::moreName (int which)
{
    return which == samplerT ? "SAMPLER" : which == modsT ? "MODS" : which == remoteT ? "REMOTE" : which == po16T ? "PO16" : nullptr;
}

void TrackView::moreMenu()
{
    PopupMenu m;
    auto add = [this, &m] (int which, const char* what) { m.addItem (String (moreName (which)) + "  -  " + what, true, lower == which, [this, which] { setLower (lower == which ? -1 : which); }); };
    add (samplerT, "the selected drum lane: start, end, tune, filter, slicing");
    add (modsT, "LFO, steps, random: they move any knob");
    add (remoteT, "your controller, what its knobs do, LEARN");
    if (s_.po16 != nullptr && s_.po16->connected()) add (po16T, "the 16 pots of your Intech Studio PO16");
    m.addSeparator();
    m.addItem ("AUTO GAIN  -  every channel at the right level, before you mix", [this] { if (s_.openGain) s_.openGain(); });
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (moreTab));
}

int TrackView::notesNow() const
{
    auto* t = s_.selectedTrack();
    if (auto* c = s_.selectedClip(); c != nullptr && c->getTrack() == t) return editT;      /* (drawn or played notes, on a drum track too; a clip of another track does not count) */
    return t != nullptr && s_.isRack (*t) ? drumsT : editT;
}

/* the notes of the selected track, not of the one before */
void TrackView::takeClip()
{
    if (auto* t = s_.selectedTrack())
        if (auto* had = s_.selectedClip(); had == nullptr || had->getTrack() != t)
        {
            /* no clip in the hand: the one under the playhead, else the track's first */
            te::MidiClip* first = nullptr;
            const auto now = s_.edit->getTransport().getPosition();
            for (auto* c : t->getClips())
                if (auto* mc = dynamic_cast<te::MidiClip*> (c)) if (first == nullptr || mc->getPosition().time.contains (now)) first = mc;
            if (first != nullptr) s_.selectClip (first);
        }
}

void TrackView::openNotes()
{
    const int want = notesNow();
    if (want == editT && lower != editT) takeClip();
    tabClick (want);
}

void TrackView::openSound()
{
    if (lower == pluginT) { tabClick (pluginT); return; }
    auto* t = s_.selectedTrack();
    te::Plugin* p = nullptr;
    if (t != nullptr)
    {
        if (auto* on = docked.shown(); on != nullptr && on->getOwnerTrack() == t) p = on;      /* the effect that was open there */
        if (p == nullptr) p = soundOf (*t);
        if (p == nullptr) for (auto* q : t->pluginList) if (dynamic_cast<te::ExternalPlugin*> (q) != nullptr || dynamic_cast<VoiceTunePlugin*> (q) != nullptr) { p = q; break; }
    }
    if (p != nullptr) openPluginWindow (*p);
    else { docked.clear(); setLower (pluginT); }
    lastTab = pluginT; lastTabAt = Time::getMillisecondCounter();      /* (a double-click: big) */
}

/* the small synth in a track's header: its panel, and once more: what was there before */
bool TrackView::soundOpen (te::AudioTrack& t) const
{
    auto* p = soundOf (t);
    if (p == nullptr) return false;
    if (lower == pluginT && docked.shown() == p) return true;
    return p->windowState != nullptr && p->windowState->isWindowShowing();
}

void TrackView::pressSound (te::AudioTrack& t)
{
    auto* p = soundOf (t);
    if (p == nullptr) return;
    if (s_.selectedTrack() != &t) { s_.selectTrack (&t); if (! s_.selectedClips().isEmpty()) s_.selectOnly (nullptr); }
    if (lower == pluginT && docked.shown() == p) { maxed = false; setLower (beforeSound == editT || beforeSound == drumsT ? notesNow() : beforeSound); return; }
    if (soundOpen (t)) { p->windowState->closeWindowExplicitly(); arrange.repaint(); grid.headsChanged(); return; }
    if (lower != pluginT) beforeSound = lower;
    openPluginWindow (*p);
    arrange.repaint(); grid.headsChanged();
}

/* NOTES is open and another track is picked: its notes, or its steps */
void TrackView::changeListenerCallback (ChangeBroadcaster*)
{
    if (const int n = s_.mergeable(); n != tools.mergeShown) { tools.mergeShown = n; tools.repaint(); }
    auto* t = s_.selectedTrack();
    const auto id = t != nullptr ? t->itemID : te::EditItemID();
    if (id == trackSeen) return;
    trackSeen = id;
    if (t == nullptr || (lower != editT && lower != drumsT)) return;
    const int want = notesNow();
    if (want == editT) takeClip();
    if (want != lower) setLower (want);
}

void TrackView::sizeMenu()
{
    if (! docked.hasOwnPanel()) return;
    PopupMenu m;
    const int cur = docked.ownSize();
    m.addSectionHeader ("Panel size");
    m.addItem (1, "FIT (fills the zone)", true, cur <= 0);
    for (int pc : { 75, 90, 100, 115, 125, 150 })
        m.addItem (pc, String (pc) + " %", true, cur == pc);
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (sizeBtn), [this] (int r) {
        if (r <= 0 || ! docked.hasOwnPanel()) return;
        const int pc = r == 1 ? 0 : r;
        docked.setOwnSize (pc);
        maxed = false; byHand[pluginT] = true;
        tabH[pluginT] = pc > 0 ? docked.ownHeightFor (pc) : (int) (jmax (200, getHeight() - 64) * 0.6);
        setLower (pluginT);
    });
}

void TrackView::showPlayKeys (bool on)
{
    s_.setUiSetting ("playKeys", on ? 1 : 0);
    playKeys->open (on); resized(); repaint();
}

void TrackView::showZone (bool on)
{
    zoneOpen = on; s_.setUiSetting ("shelf", on ? 1 : 0);
    zone.setVisible (on && ! deskSide); desk.setVisible (on && deskSide);
    if (mixC != nullptr && mixC->getParentComponent() == this) mixC->place (false, deskShown());
    resized(); repaint();
}

void TrackView::showSide (bool controlRoom)
{
    const bool close = zoneOpen && deskSide == controlRoom;
    deskSide = controlRoom; s_.setUiSetting ("controlRoom", controlRoom ? 1 : 0);
    showZone (! close);
    if (onSide) onSide();
}

void TrackView::setLower (int which)
{
    if (which < 0 && lower >= 0) lowerShut = lower;
    lower = which;
    for (int w = editT; w <= po16T; ++w)
        if (auto* c = lowerComp (w); c != nullptr && c->getParentComponent() == this) c->setVisible (w == which);   /* the mixer may be up in the MIX room */
    popOut.setVisible (which == pluginT && docked.shown() != nullptr);
    sideBtn.setVisible (popOut.isVisible() && ! beatOn);
    { static const char* names[] = { "MIDDLE", "LEFT", "RIGHT" }; sideBtn.text = names[panelSide()]; }
    sizeBtn.setVisible (which == pluginT && docked.hasOwnPanel());
    if (docked.hasOwnPanel())
    {
        const int pc = docked.ownSize();
        sizeBtn.text = pc > 0 ? "SIZE: " + String (pc) + " %" : "SIZE: FIT";
        /* our own panel opens tall enough to read (FIT: 60 % of the height, a fixed size: its own height) */
        if (which == pluginT && tabH.count (pluginT) == 0)
            tabH[pluginT] = pc > 0 ? docked.ownHeightFor (pc) : (int) (jmax (200, getHeight() - 64) * 0.6);
    }
    moreTab.text = String (moreName (which) != nullptr ? moreName (which) : "MORE") + "  v";
    bar.setVisible (which >= 0);
    arrange.repaint(); grid.headsChanged();      /* the small synths in the headers */
    if (which < 0) maxed = false;
    /* the mixer needs height for its channel sections: it opens taller */
    const double avail = jmax (200.0, (double) getHeight() - 64.0);
    const int own = heightOf (which), dragged = tabH.count (own) > 0 ? tabH[own] : 0;
    const bool hand = ! maxed && dragged > 0 && byHand.count (own) > 0;
    const int wantH = which == pluginT && ! docked.hasOwnPanel() ? docked.heightWanted() : 0;      /* (its smallest sensible size: the zone opens as tall as that, if it can) */
    const double share = maxed ? 0.88 : wantH > 0 && wantH <= 0.75 * avail ? jlimit (0.15, 0.75, jmax ((double) wantH, dragged > 0 ? (double) dragged : 0.36 * avail) / avail) : dragged > 0 ? jlimit (0.15, 0.75, dragged / avail) : 0.36;   /* every tab opens at the bottom, a third of the height; only a double-click makes it big */
    layout.setItemLayout (0, maxed ? 70 : 100, -1.0, -(1.0 - share));
    /* the mixer at the bottom: never more than it needs (knob, M/S, fader) unless you drag it bigger or double-click */
    const double maxH = -1.0;
    const int wants = which == mixT ? 290 : which == drumsT ? 370 : which == po16T ? 380 : 120;
    const int least = jmin (wants, jmax (120, (int) avail - 110));
    layout.setItemLayout (2, least, maxH, -share);   /* the mixer needs its knob, M/S and fader; DRUMS shows 8 rows */
    if (hand)      /* to the pixel, as far up as the bar goes: it was cut to three quarters, so a panel pulled up higher came back smaller with the next track */
    {
        const int room = roomBelow() - 10, h = jlimit (jmin (least, room - 100), jmax (120, room - 100), dragged);
        layout.setItemLayout (0, 100, -1.0, room - h);
        layout.setItemLayout (2, jmin (least, h), maxH, h);
    }
    for (auto* b : { &mixTab, &notesTab, &chordsTab, &soundTab, &samplesTab, &moreTab }) b->repaint();
    resized();
}

void TrackView::paint (Graphics& g)
{
    g.fillAll (theme::BG);
    theme::coat (g, getLocalBounds().removeFromBottom (30), getTopLevelComponent()->getLocalBounds(), 83);
}

void TrackView::setBeat (bool on)
{
    if (on == beatOn) return;
    beatOn = on;
    grid.setVisible (on);
    arrange.setVisible (! on);
    if (on) { lowerBefore = lower; setLower (-1); }                  /* the whole height for the steps; a tab opens what you need under them */
    else setLower (lower >= 0 ? lower : lowerBefore);
    resized();
}

void TrackView::resized()
{
    if (lower >= 0 && getHeight() != laidOutH) { laidOutH = getHeight(); setLower (lower); return; }   /* the lower zone never covers the tabs, whatever the window's height */
    auto r = getLocalBounds();
    tools.setBounds (r.removeFromTop (34));
    Component& upper = beatOn ? (Component&) grid : (Component&) arrange;
    auto tabs = r.removeFromBottom (30).reduced (8, 4);
    zoneTab.setBounds (tabs.removeFromRight (110)); tabs.removeFromRight (4);
    deskTab.setBounds (tabs.removeFromRight (116)); tabs.removeFromRight (4);
    playTab.setBounds (tabs.removeFromRight (100)); tabs.removeFromRight (6);
    if (playKeys->isVisible()) playKeys->setBounds (r.removeFromBottom (PlayKeys::tall));
    /* a narrow window with a plugin open: every tab gives a little, INSTRUMENTS stays whole */
    const bool more = s_.pro() || moreName (lower) != nullptr;      /* (BEGINNER: only while one of them is open, by its key) */
    const int need = 5 * 112 + (more ? 112 : 0) + 12 + (popOut.isVisible() ? 100 : 0) + (sideBtn.isVisible() ? 90 : 0) + (sizeBtn.isVisible() ? 110 : 0);
    const float give = jlimit (0.55f, 1.0f, (float) tabs.getWidth() / (float) need);
    auto wide = [give] (int w) { return roundToInt ((float) w * give); };
    moreTab.setVisible (more);
    for (auto* b : { &mixTab, &notesTab, &chordsTab, &soundTab, &samplesTab, &moreTab })
        if (b->isVisible()) { b->setBounds (tabs.removeFromLeft (wide (108))); tabs.removeFromLeft (wide (4)); }
    tabs.removeFromLeft (wide (12));
    for (auto* b : { &popOut, &sideBtn, &sizeBtn }) if (b->isVisible()) { b->setBounds (tabs.removeFromLeft (wide (b == &popOut ? 90 : b == &sideBtn ? 80 : 106))); tabs.removeFromLeft (wide (4)); }
    if (deskShown()) desk.setBounds (r.removeFromRight (jlimit (272, 320, getWidth() / 5)));
    else if (zoneOpen) zone.setBounds (r.removeFromRight (jlimit (230, 320, getWidth() / 5)));
    auto alone = [this] { docked.bare = false; if (arrange.coveredBelow != 0) { arrange.coveredBelow = 0; arrange.repaint(); } };
    if (lower < 0) { alone(); upper.setBounds (r); return; }
    auto* lc = lowerComp (lower);
    if (lc == nullptr) { alone(); upper.setBounds (r); return; }
    if (placeBeside (r)) return;
    alone();
    Component* comps[] = { &upper, &bar, lc };
    layout.layOutComponents (comps, 3, r.getX(), r.getY(), r.getWidth(), r.getHeight(), true, true);
}

/* LEFT, RIGHT: the panel stands on the song, as wide as it is itself, and the song goes on beside it down to the tabs. LEFT leaves the names of the
   tracks free: a click on one brings its panel */
bool TrackView::placeBeside (Rectangle<int> r)
{
    const int side = panelSide();
    if (side == 0 || lower != pluginT || beatOn || maxed || docked.shown() == nullptr) return false;
    Component* none[] = { nullptr, nullptr, nullptr };
    layout.layOutComponents (none, 3, r.getX(), r.getY(), r.getWidth(), r.getHeight(), true, true);      /* (only the heights) */
    const int barAt = r.getY() + layout.getItemCurrentPosition (1), barH = layout.getItemCurrentAbsoluteSize (1), h = r.getBottom() - barAt - barH;
    const int w = docked.widthAt (h), left = r.getX() + arrange.headerW, right = r.getRight() - SongBar::thick;
    if (w <= 0 || right - left - w < 180) return false;      /* a strip of a bar or two is no use to anybody */
    const int x = side == 1 ? left : right - w;
    docked.bare = true;
    if (arrange.coveredBelow != h + barH) { arrange.coveredBelow = h + barH; arrange.repaint(); }
    arrange.setBounds (r); arrange.resized();
    bar.setBounds (x, barAt, w, barH); docked.setBounds (x, barAt + barH, w, h);
    docked.toFront (false); bar.toFront (false);
    return true;
}

void TrackView::setPanelSide (int side)
{
    s_.setUiSetting ("panelSide", side);
    setLower (lower); docked.repaint(); repaint();
}

void TrackView::closePlugin()
{
    docked.clear();
    if (lower == 3) setLower (notesNow());
}

void TrackView::isElsewhere (te::Plugin& p)
{
    if (lower != pluginT) return;
    docked.show (nullptr); docked.away = p.getName().toUpperCase(); docked.repaint();
    setLower (pluginT);
}

/* The panel's window takes the keyboard when it comes, on Windows into a frame where no key is heard: after a click on a track Space did nothing.
   It goes back to who had it, and once more a moment later (some take it late) - unless somebody has clicked meanwhile */
void TrackView::keysStayHere()
{
    auto* had = Component::getCurrentlyFocusedComponent();
    if (had == nullptr || docked.isParentOf (had)) had = beatOn ? (Component*) &grid : (Component*) &arrange;
    for (int ms : { 1, 150, 450 })
        Timer::callAfterDelay (ms, [me = Component::SafePointer<TrackView> (this), to = Component::SafePointer<Component> (had), clicks = Desktop::getInstance().getMouseButtonClickCounter()] {
            if (me == nullptr || to == nullptr || ! to->isShowing() || ! Process::isForegroundProcess() || Desktop::getInstance().getMouseButtonClickCounter() != clicks) return;
            auto* now = Component::getCurrentlyFocusedComponent();
            if (now == nullptr || now == to || me->docked.isParentOf (now)) to->grabKeyboardFocus(); });
}

bool TrackView::showPlugin (te::Plugin& p)
{
    auto* ext = dynamic_cast<te::ExternalPlugin*> (&p);
    auto* inst = ext != nullptr ? ext->getAudioPluginInstance() : nullptr;
    const bool ours = hasOwnPanel (p);
    if (! ours && (inst == nullptr || ! inst->hasEditor())) return false;   /* nothing to dock: its own window */
    if (docked.shown() != &p) keysStayHere();
    docked.show (&p);
    setLower (3);
    if (docked.heightWanted() > 0) setLower (3);
    return true;
}

/* ======================================================================== InstrumentZone === */
/* The plugin shelf on the right, like Cubase's MediaBay/plugin collections but quicker: SYNTH, INSTR, DRUM or FX,
   then a shelf (ALL, the stars, your own folders), then the icons. Drag into the song = new track, onto a track = swap the
   instrument / add the effect, onto a folder chip = file it; right-click = the same by name. A click alone does nothing. */
InstrumentZone::InstrumentZone (Session& se) : s (se)
{
    addAndMakeVisible (search);
    search.setTextToShowWhenEmpty ("Search", theme::DIM);
    search.setFont (theme::font (13.0f));
    search.setColour (TextEditor::backgroundColourId, theme::dark (0xff0b0c0f));
    search.setColour (TextEditor::outlineColourId, Colour (0x22ffffff));
    search.setColour (TextEditor::focusedOutlineColourId, theme::GLOW.withAlpha (0.6f));
    search.onTextChange = [this] { scrollY = 0; layoutTiles(); repaint(); };
    search.onEscapeKey = [this] { search.clear(); layoutTiles(); repaint(); };
    s.addChangeListener (this);
    PluginLibrary::get().addChangeListener (this);
    rebuild();
}

InstrumentZone::~InstrumentZone() { s.removeChangeListener (this); PluginLibrary::get().removeChangeListener (this); }

void InstrumentZone::rebuild()
{
    Array<Item> now;
    auto add = [&] (const PluginDescription& d, const String& on, bool ours)
    {
        Item it;
        const bool fx = ! d.isInstrument;
        it.name = d.name;
        it.tab = on;
        it.group = String (ours ? "SWTD " : "OTHER ") + on;
        it.key = d.createIdentifierString();
        it.id = (fx ? "fx:" : "inst:") + it.key;
        it.drum = on == icons::drumShelf;
        it.fx = fx;
        it.desc = d;
        now.add (it);
    };
    /* all of them, one after the other: the tab shows its own, the search looks through all */
    const auto ours = s.swtdInstruments(), others = s.otherInstruments(), oursFx = s.swtdEffects(), othersFx = s.otherEffects();
    { Array<PluginDescription> all (ours); all.addArray (others); all.addArray (oursFx); all.addArray (othersFx); tabs = icons::shelvesOf (all); }
    if (! tabs.contains (tab)) tab = tabs[0];
    for (auto& t : tabs)
    {
        auto* on = s.selectedTrack();
        const bool audio = on != nullptr && ! s.isInstrumentTrack (*on) && ! s.isRack (*on);
        auto notes = [&] {
            for (int k = 0; k < notefx::numKinds; ++k) { add (Session::noteFxDesc (k), t, true); now.getReference (now.size() - 1).group = "NOTE FX  /  BEFORE THE SYNTH"; } };
        if (t == icons::fxShelf && ! audio) notes();      /* (on an audio track they are no use: at the end) */
        for (auto& d : ours) if (icons::shelfOf (d) == t) add (d, t, true);
        for (auto& d : oursFx) if (icons::shelfOf (d) == t) add (d, t, true);
        if (t == icons::synthShelf) { Item it; it.name = "4AM"; it.tab = t; it.group = "BUILT IN"; it.id = "inst:builtin"; it.key = "builtin"; now.add (it); }
        if (t == icons::synthShelf) { Item it; it.desc = Session::externalDesc (Session::anyExternal); it.name = it.desc->name; it.tab = t; it.group = "BUILT IN"; it.id = "inst:external"; it.key = "external"; now.add (it); }
        for (auto& d : others) if (icons::shelfOf (d) == t) add (d, t, false);
        for (auto& d : othersFx) if (icons::shelfOf (d) == t) add (d, t, false);
        if (t == icons::fxShelf && audio) notes();
    }
    items = now;
    layoutTiles();
    repaint();
}

void InstrumentZone::resized() { layoutTiles(); }

/* another track was picked: an audio track wants effects, so FX comes up by itself. Whoever clicks a tab decides */
void InstrumentZone::followTrack()
{
    auto* t = s.selectedTrack();
    const auto id = t != nullptr ? t->itemID : te::EditItemID();
    if (id == trackSeen) return;
    trackSeen = id;
    if (t == nullptr || ! search.isEmpty()) return;
    if (! s.isInstrumentTrack (*t) && ! s.isRack (*t)) { if (tab != icons::fxShelf) { tabBefore = tab; tab = icons::fxShelf; scrollY = 0; } }
    else if (tabBefore.isNotEmpty()) { tab = tabBefore; tabBefore = {}; scrollY = 0; }
}

/* is item i on the current shelf (and found by the search)? */
bool InstrumentZone::shows (const Item& it) const
{
    auto& lib = PluginLibrary::get();
    const String q = search.getText().trim();
    if (q.isNotEmpty())   /* searching looks everywhere: all tabs, hidden ones too */
        return it.name.containsIgnoreCase (q) || it.group.containsIgnoreCase (q) || (it.desc && it.desc->manufacturerName.containsIgnoreCase (q));
    if (it.tab != tab) return false;
    if (shelf == -1) return lib.isFavourite (it.key);
    if (shelf >= 0)  return lib.inFolder (shelf, it.key);
    return ! lib.isHidden (it.key);
}

void InstrumentZone::layoutTiles()
{
    placed.clear();
    headers.clear();
    chips.clear();
    auto& lib = PluginLibrary::get();
    if (shelf >= lib.folders.size()) shelf = -2;
    auto top = getLocalBounds().reduced (10, 8);
    {
        /* side by side; more than fit go on a second row */
        const int most = jmax (4, top.getWidth() / 62), rows = (tabs.size() + most - 1) / most, across = (tabs.size() + rows - 1) / rows;
        tabRects.clearQuick();
        for (int row = 0; row < rows; ++row)
        {
            if (row > 0) top.removeFromTop (4);
            auto tr = top.removeFromTop (24).toFloat();
            const int here = jmin (across, tabs.size() - row * across);
            const float tw = tr.getWidth() / (float) here;
            for (int i = 0; i < here; ++i) tabRects.add (tr.removeFromLeft (tw).reduced (2, 0));
        }
    }
    top.removeFromTop (6);
    search.setBounds (top.removeFromTop (28));
    top.removeFromTop (6);
    /* the shelf chips, wrapping: ALL, the stars, the folders, + */
    float cx = (float) top.getX(), cy = (float) top.getY();
    auto chip = [&] (int id, const String& text)
    {
        const float w = jmax (30.0f, GlyphArrangement::getStringWidth (theme::font (11.0f), text) + 16.0f);
        if (cx + w > (float) top.getRight() && cx > (float) top.getX()) { cx = (float) top.getX(); cy += 26; }
        chips.add ({ id, text, { cx, cy, w, 22 } });
        cx += w + 5;
    };
    chip (-2, "ALL");
    chip (-1, String::fromUTF8 ("\xe2\x98\x85"));
    for (int i = 0; i < lib.folders.size(); ++i) chip (i, lib.folders[i].name);
    chip (-3, "+");
    topH = (int) cy + 22 + 10;

    auto area = getLocalBounds().reduced (10, 0).withTrimmedTop (topH);
    const int cols = area.getWidth() > 240 ? 3 : 2;   /* square tiles, three in a row */
    const float gap = 7.0f, tw = ((float) area.getWidth() - gap * (float) (cols - 1)) / (float) cols, th = tw;
    float y = (float) area.getY() - (float) scrollY;
    String group;
    int col = 0;
    for (int i = 0; i < items.size(); ++i)
    {
        auto& it = items.getReference (i);
        if (! shows (it)) continue;
        if (it.group != group)
        {
            if (col != 0) { y += th + gap; col = 0; }
            group = it.group;
            headers.add ({ group, y });
            y += 24;
        }
        placed.add ({ i, { (float) area.getX() + (float) col * (tw + gap), y, tw, th } });
        if (++col == cols) { col = 0; y += th + gap; }
    }
    if (col != 0) y += th + gap;
    if (placed.isEmpty()) y += 54;   /* (the "nothing found" line) */
    findRow = { (float) area.getX(), y + 4, (float) area.getWidth(), 34 };
    y += 46;
    contentH = (int) (y + (float) scrollY) - area.getY();
}

void InstrumentZone::paint (Graphics& g)
{
    g.fillAll (theme::dark (0xff0c0d10));
    g.setColour (Colour (0x14ffffff));
    g.drawVerticalLine (0, 0, (float) getHeight());
    for (int i = 0; i < tabRects.size(); ++i)
    {
        const bool lit = tabs[i] == tab && search.isEmpty();   /* (a search looks through all of them) */
        g.setColour (lit ? theme::GLOW.withAlpha (0.16f) : Colour (0x0affffff));
        g.fillRoundedRectangle (tabRects[i], 5.0f);
        theme::print (g, tabs[i], tabRects[i], Justification::centred, 11.0f, lit ? theme::GLOW : theme::DIM);
    }
    for (auto& c : chips)
    {
        const bool on = c.id == shelf && search.isEmpty(), drop = c.id == dropChip;
        g.setColour (drop ? theme::GLOW.withAlpha (0.35f) : on ? theme::GLOW.withAlpha (0.2f) : Colour (0x10ffffff));
        g.fillRoundedRectangle (c.r, 11.0f);
        if (on || drop) { g.setColour (theme::GLOW.withAlpha (0.7f)); g.drawRoundedRectangle (c.r.reduced (0.5f), 11.0f, 1.0f); }
        theme::print (g, c.text, c.r, Justification::centred, 11.0f, c.id == -1 ? Colour (0xffffc94a) : on ? theme::TEXT : theme::DIM);
    }
    Graphics::ScopedSaveState ss (g);
    g.reduceClipRegion (getLocalBounds().withTrimmedTop (topH - 4));
    auto& lib = PluginLibrary::get();
    for (auto& [name, y] : headers)
        theme::print (g, name, Rectangle<float> (12, y + 2, (float) getWidth() - 24, 18), Justification::centredLeft, 10.5f, theme::DIM);
    for (auto& p : placed)
    {
        const auto& it = items.getReference (p.item);
        icons::draw (g, p.r, it.name, it.drum, p.item == hover);
        if (lib.isFavourite (it.key))
            theme::print (g, String::fromUTF8 ("\xe2\x98\x85"), p.r.reduced (4).removeFromTop (14).removeFromRight (14), Justification::centred, 11.0f, Colour (0xffffc94a));
        if (lib.isHidden (it.key))
            { g.setColour (Colour (0x99000000)); g.fillRoundedRectangle (p.r, 6.0f); }
    }
    if (placed.isEmpty())
    {
        const String msg = search.isEmpty() && shelf == -1 ? "Right-click a plugin: Favourite"
                         : search.isEmpty() && shelf >= 0 ? "Drag plugins onto this folder, or right-click one: Add to folder"
                         : "Nothing found";
        theme::print (g, msg, getLocalBounds().toFloat().withTrimmedTop ((float) topH + 10).withHeight (40).reduced (12, 0), Justification::centred, 12.0f, theme::DIM);
    }
    g.setColour (Colour (0x10ffffff));
    g.fillRoundedRectangle (findRow, 5.0f);
    theme::print (g, "One missing?", findRow.reduced (10, 0), Justification::centredLeft, 11.0f, theme::DIM);
    theme::print (g, "FIND PLUGINS", findRow.reduced (10, 0), Justification::centredRight, 11.0f, theme::GLOW);
}

int InstrumentZone::tileAt (Point<float> p) const
{
    if (p.y < (float) topH - 4) return -1;
    for (auto& t : placed) if (t.r.contains (p)) return t.item;
    return -1;
}

int InstrumentZone::chipAt (Point<float> p) const
{
    for (auto& c : chips) if (c.r.contains (p)) return c.id;
    return -99;
}

void InstrumentZone::mouseMove (const MouseEvent& e)
{
    const int h = tileAt (e.position);
    if (h != hover) { hover = h; repaint(); }
    const auto pic = ! isPositiveAndBelow (h, items.size()) ? String() : items[h].key == "builtin" ? items[h].name : items[h].desc ? pictureOf (*items[h].desc) : String();
    if (pic.isNotEmpty())   /* what it looks like, beside the shelf */
        PanelCard::get().over (pic, *this, getScreenBounds(), e.getScreenPosition().y, 450);
    else PanelCard::gone (*this);
    setMouseCursor (h >= 0 || (e.position.y >= (float) topH - 4 && findRow.contains (e.position)) || chipAt (e.position) != -99 || tabAt (e.position) >= 0 ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor);
}

void InstrumentZone::newFolder (std::function<void (int)> then)
{
    auto* w = new AlertWindow ("New folder", "A name, like FAVOURITE SYNTHS, BASS or DRUM SYNTHS", MessageBoxIconType::NoIcon);
    w->addTextEditor ("name", "MY FOLDER");
    w->addButton ("Make it", 1, KeyPress (KeyPress::returnKey));
    w->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));
    w->enterModalState (true, ModalCallbackFunction::create ([this, w, then] (int r) {
        if (r == 1 && w->getTextEditorContents ("name").trim().isNotEmpty())
        {
            const int i = PluginLibrary::get().addFolder (w->getTextEditorContents ("name"));
            if (then) then (i);
        }
    }), true);
}

void InstrumentZone::chipMenu (int id)
{
    auto& lib = PluginLibrary::get();
    PopupMenu m;
    m.addItem ("New folder...", [this] { newFolder ([this] (int i) { shelf = i; layoutTiles(); repaint(); }); });
    if (id >= 0)
    {
        m.addItem ("Rename...", [this, id] {
            auto* w = new AlertWindow ("Rename folder", {}, MessageBoxIconType::NoIcon);
            w->addTextEditor ("name", PluginLibrary::get().folders[id].name);
            w->addButton ("OK", 1, KeyPress (KeyPress::returnKey));
            w->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));
            w->enterModalState (true, ModalCallbackFunction::create ([w, id] (int r) { if (r == 1) PluginLibrary::get().renameFolder (id, w->getTextEditorContents ("name")); }), true);
        });
        m.addItem ("Move left", id > 0, false, [id] { PluginLibrary::get().moveFolder (id, -1); });
        m.addItem ("Move right", id < lib.folders.size() - 1, false, [id] { PluginLibrary::get().moveFolder (id, 1); });
        m.addSeparator();
        m.addItem ("Delete folder (the plugins stay)", [this, id] { PluginLibrary::get().deleteFolder (id); shelf = -2; });
    }
    if (id == -2)
    {
        m.addSeparator();
        m.addItem ("Show hidden plugins again", ! lib.hidden.isEmpty(), false, [] { auto& l = PluginLibrary::get(); l.hidden.clear(); l.save(); });
    }
    m.showMenuAsync (PopupMenu::Options().withMousePosition());
}

void InstrumentZone::tileMenu (int i) { menuOf (i).showMenuAsync (PopupMenu::Options().withMousePosition()); }

PopupMenu InstrumentZone::menuOf (int i)
{
    auto& lib = PluginLibrary::get();
    const auto it = items[i];
    PopupMenu m, folders;
    m.addSectionHeader (it.name.toUpperCase());
    {
        /* the track's name stands in the line: you see what it is about before you click */
        auto* t = s.selectedTrack();
        const auto id = t != nullptr ? t->itemID : te::EditItemID();
        auto now = [this, id] { return dynamic_cast<te::AudioTrack*> (te::findTrackForID (*s.edit, id)); };
        const String name = t != nullptr ? t->getName().toUpperCase() : String();
        if (it.fx)
        {
            const bool fits = t != nullptr && (Session::noteFxKind (*it.desc) < 0 || s.isInstrumentTrack (*t) || s.isRack (*t));
            m.addItem (t == nullptr ? String ("ADD TO TRACK  (select one first)") : "ADD TO " + name, fits, false, [this, now, it] { if (auto* x = now()) openNew (s.addEffect (*x, *it.desc)); });
        }
        else
        {
            m.addItem ("ADD NEW TRACK", [this, it] { openNew (s.addTrack (it.desc.has_value() ? &*it.desc : nullptr)); s.changed(); });
            /* a drum track takes a drum machine, a synth track the others */
            const bool machine = it.desc.has_value() && Session::isLinkMachine (it.desc->name);
            const bool fits = t != nullptr && (s.isRack (*t) ? it.desc.has_value() && it.key != "external" && it.tab != icons::synthShelf : s.isInstrumentTrack (*t) && ! machine);
            m.addItem (fits ? "REPLACE " + name + (! t->getClips().isEmpty() ? "  (its notes stay)" : "") : String ("REPLACE  (select a ") + (machine ? "drum" : "synth") + " track first)", fits, false,
                       [this, now, it] { if (auto* x = now()) { s.setInstrument (*x, it.desc.has_value() ? &*it.desc : nullptr); openNew (x); s.changed(); } });
        }
    }
    m.addSeparator();
    m.addItem (lib.isFavourite (it.key) ? "Remove from favourites" : String::fromUTF8 ("\xe2\x98\x85 Favourite"), [k = it.key] { PluginLibrary::get().toggleFavourite (k); });
    for (int f = 0; f < lib.folders.size(); ++f)
        folders.addItem (lib.folders[f].name, true, lib.inFolder (f, it.key), [f, k = it.key] {
            auto& l = PluginLibrary::get();
            if (l.inFolder (f, k)) l.removeFrom (f, k); else l.addTo (f, k);
        });
    if (lib.folders.size() > 0) folders.addSeparator();
    folders.addItem ("New folder...", [this, k = it.key] { newFolder ([k] (int f) { PluginLibrary::get().addTo (f, k); }); });
    m.addSubMenu ("Add to folder", folders);
    if (shelf >= 0) m.addItem ("Remove from " + lib.folders[shelf].name, [f = shelf, k = it.key] { PluginLibrary::get().removeFrom (f, k); });
    m.addSeparator();
    if (it.key != "builtin" && it.key != "external")
        m.addItem (lib.isHidden (it.key) ? "Show it again" : "Hide it (never used)", [k = it.key] { PluginLibrary::get().setHidden (k, ! PluginLibrary::get().isHidden (k)); });
    if (it.desc.has_value() && PluginPhotos::keyOf (*it.desc).isNotEmpty())
        m.addItem ("Take a new picture of it", [this, it] {
            s.say (PluginPhotos::get().again (*it.desc) ? "One moment, leave its panel as you want it in the picture" : it.name.toUpperCase() + ": the picture is taken when you open its panel next");
        });
    return m;
}

void InstrumentZone::mouseDown (const MouseEvent& e)
{
    PanelCard::gone (*this);
    dragging = false;
    if (const int t = tabAt (e.position); t >= 0) { search.clear(); showTab (t); return; }
    const int c = chipAt (e.position);
    if (c != -99)
    {
        if (e.mods.isPopupMenu()) { chipMenu (c); return; }
        if (c == -3) { newFolder ([this] (int i) { shelf = i; layoutTiles(); repaint(); }); return; }
        shelf = c; scrollY = 0; search.clear(); layoutTiles(); repaint();
        return;
    }
    if (e.mods.isPopupMenu()) { const int i = tileAt (e.position); if (i >= 0) tileMenu (i); }
}

void InstrumentZone::mouseDrag (const MouseEvent& e)
{
    if (e.mods.isPopupMenu()) return;
    const int i = tileAt (e.mouseDownPosition);
    if (i < 0 || e.getDistanceFromDragStart() < 6) return;
    if (! dragging)
    {
        /* the whole window carries it, not only TRACK: the devices at the bottom are outside of it */
        DragAndDropContainer* c = nullptr;
        for (auto* q = getParentComponent(); q != nullptr; q = q->getParentComponent()) if (auto* k = dynamic_cast<DragAndDropContainer*> (q)) c = k;
        if (c != nullptr && ! c->isDragAndDropActive())
        {
            dragging = true;
            Image img (Image::ARGB, 120, 98, true);
            { Graphics g (img); icons::draw (g, img.getBounds().toFloat(), items[i].name, items[i].drum, true); }
            c->startDragging (items[i].id, this, ScaledImage (img));
        }
    }
    /* over a folder chip: it lights up and takes the plugin on release */
    const int over = chipAt (e.position);
    const int d = over >= -1 ? over : -99;
    if (d != dropChip) { dropChip = d; repaint(); }
}

void InstrumentZone::mouseUp (const MouseEvent& e)
{
    if (dragging)
    {
        if (dropChip >= -1 && isPositiveAndBelow (tileAt (e.mouseDownPosition), items.size()))
        {
            const auto k = items[tileAt (e.mouseDownPosition)].key;
            if (dropChip == -1) { if (! PluginLibrary::get().isFavourite (k)) PluginLibrary::get().toggleFavourite (k); }
            else PluginLibrary::get().addTo (dropChip, k);
        }
        dropChip = -99;
        repaint();
        return;
    }
    if (e.mods.isPopupMenu() || e.getDistanceFromDragStart() > 5) return;
    if (e.position.y >= (float) topH - 4 && findRow.contains (e.position)) { if (auto f = findPluginsHook()) f(); return; }
    const int i = tileAt (e.position);
    if (i < 0) return;
    auto& it = items.getReference (i);
    s.say (it.name.toUpperCase() + (it.fx ? ": drag it onto a track, or right-click it" : ": drag it into the song for a new track, or right-click it"));
}

void InstrumentZone::mouseWheelMove (const MouseEvent&, const MouseWheelDetails& w)
{
    PanelCard::gone (*this);
    scrollY = jlimit (0, jmax (0, contentH - (getHeight() - topH - 20)), scrollY - (int) (w.deltaY * 240));
    layoutTiles();
    repaint();
}

const PluginDescription* InstrumentZone::fromDragId (te::Engine& e, const String& id, bool& builtin)
{
    builtin = id == "inst:builtin";
    if (builtin) return nullptr;
    static PluginDescription found;
    if (id == "inst:external") { found = Session::externalDesc (Session::anyExternal); return &found; }
    for (int k = 0; k < notefx::numKinds; ++k) if (const auto n = Session::noteFxDesc (k); id.fromFirstOccurrenceOf (":", false, false) == n.createIdentifierString()) { found = n; return &found; }
    if (const auto v = Session::voiceTuneDesc(); id.fromFirstOccurrenceOf (":", false, false) == v.createIdentifierString()) { found = v; return &found; }
    if (auto d = e.getPluginManager().knownPluginList.getTypeForIdentifierString (id.fromFirstOccurrenceOf (":", false, false)))
    {
        found = *d;
        return &found;
    }
    return nullptr;
}

const PluginDescription* draggedEffect (Session& s, const String& dragId)
{
    bool builtin = false;
    return dragId.startsWith ("fx:") ? InstrumentZone::fromDragId (s.engine, dragId, builtin) : nullptr;
}

void Arrange::fileDragMove (const StringArray& files, int x, int y)
{
    dropRow = jmin (rowAt (y), s.tracks().size());
    dropBeat = fileBeat (x);
    if (dropLen < 0 || (files.size() > 0 && ! files[0].contains (dropName)))
    {
        const File f (files[0]);
        dropName = f.getFileNameWithoutExtension();
        const double secs = Session::isAudioFile (f) ? te::AudioFile (s.engine, f).getLength() : 0.0;
        dropLen = secs > 0 ? s.edit->tempoSequence.toBeats (te::TimePosition::fromSeconds (secs)).inBeats() : 4.0;
    }
    repaint();
}

void Arrange::filesDropped (const StringArray& files, int x, int y)
{
    fileDragExit (files);
    Array<File> plugins, audio, midi;
    for (auto& f : files) (Session::isMidiFile (File (f)) ? midi : Session::isAudioFile (File (f)) ? audio : plugins).add (File (f));
    const int row = rowAt (y);
    const double at = fileBeat (x);
    auto* t = row >= 0 ? s.tracks()[row] : nullptr;
    if (! midi.isEmpty()) s.importMidi (midi, t, at);
    if (! plugins.isEmpty()) s.usePluginFiles (plugins, t);
    if (audio.isEmpty()) return;
    if (! needsTrack (row)) { s.importAudio (audio, t, at); return; }
    auto put = [this, audio, at, id = t != nullptr ? t->itemID : te::EditItemID()] (int format) {
        te::AudioTrack* after = nullptr;
        if (id.isValid()) for (auto* o : s.tracks()) if (o->itemID == id) after = o;
        s.importAudio (audio, after, at, format);
        repaint(); };
    if (dropAnswer() > 0) { put (dropAnswer()); return; }
    PopupMenu m;
    const bool mono = te::AudioFile (s.engine, audio[0]).getNumChannels() == 1;
    m.addSectionHeader ("NEW TRACK FOR " + audio[0].getFileNameWithoutExtension().toUpperCase().substring (0, 40));
    m.addItem (String ("Mono") + (mono ? "  -  as the file is" : "  -  left and right together"), [put] { put (1); });
    m.addItem (String ("Stereo") + (mono ? "" : "  -  as the file is"), [put] { put (2); });
    m.showMenuAsync (PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (Rectangle<int> (x, y, 1, 1))));
}

void Arrange::itemDropped (const SourceDetails& d)
{
    const int row = rowAt (d.localPosition.y);
    dropRow = -2;
    if (d.description.toString().startsWith ("clip:"))
    {
        /* a clip from LIVE: a copy, where it is dropped */
        auto* c = LiveView::draggedClip (s, d.description);
        auto* to = s.tracks()[row];
        if (c == nullptr || to == nullptr) return;
        if (! s.clipFits (*c, *to)) { s.say ("That clip cannot play on " + to->getName()); return; }
        const double at = jmax (0.0, xToBeat ((float) d.localPosition.x));
        s.edit->getUndoManager().beginNewTransaction ("drag a clip");
        if (auto* n = s.copyClipTo (*c, *to, s.snapOn() ? s.snapBeat (at) : at)) { to->playSlotClips = false; s.selectOnly (n); }
        s.changed();
        repaint();
        return;
    }
    bool builtin = false;
    auto* desc = InstrumentZone::fromDragId (s.engine, d.description.toString(), builtin);
    if (desc == nullptr && ! builtin) return;
    auto* t = s.tracks()[row];
    if (d.description.toString().startsWith ("fx:"))
    {
        if (t != nullptr && desc != nullptr) openNew (s.addEffect (*t, *desc));
        repaint();
        return;
    }
    if (t != nullptr && (s.isInstrumentTrack (*t) || s.isRack (*t))) { s.setInstrument (*t, desc); openNew (t); }
    else openNew (s.addTrack (desc));
    repaint();
}

/* ------------------------------------------------------------------------- chord lane --- */
Rectangle<float> Arrange::chordRect (const Session::Chord& c) const
{
    const float x0 = beatToX (c.start), x1 = beatToX (c.start + c.len);
    return { x0, (float) chordY(), x1 - x0, (float) (rulerH() - chordY()) };
}

int Arrange::chordAt (Point<float> p) const
{
    auto cs = s.chords();
    for (int i = 0; i < cs.size(); ++i) if (chordRect (cs[i]).contains (p)) return i;
    return -1;
}

void Arrange::chordMenu (int index)
{
    auto cs = s.chords();
    PopupMenu m;
    if (isPositiveAndBelow (index, cs.size()))
    {
        static const char* roots[] = { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" };
        PopupMenu root, q, len;
        for (int r = 0; r < 12; ++r)
            root.addItem (roots[r], true, cs[index].root == r, [this, index, r] { auto c = s.chords(); c.getReference (index).root = r; s.setChords (c); });
        static const char* qn[] = { "major", "minor", "7", "maj7", "m7", "sus2", "sus4", "dim", "aug" };
        for (int k = 0; k < 9; ++k)
            q.addItem (qn[k], true, cs[index].quality == k, [this, index, k] { auto c = s.chords(); c.getReference (index).quality = k; s.setChords (c); });
        for (auto [name, b] : { std::pair<const char*, double> { "1 beat", 1.0 }, { "2 beats", 2.0 }, { "1 bar", bars::span (*s.edit, cs[index].start, 1) }, { "2 bars", bars::span (*s.edit, cs[index].start, 2) }, { "4 bars", bars::span (*s.edit, cs[index].start, 4) } })
            len.addItem (name, true, std::abs (cs[index].len - b) < 1.0e-6, [this, index, b] { auto c = s.chords(); c.getReference (index).len = b; s.setChords (c); });
        m.addSectionHeader (Session::chordName (cs[index]));
        m.addSubMenu ("Root", root);
        m.addSubMenu ("Type", q);
        m.addSubMenu ("Length", len);
        m.addItem ("Delete chord", [this, index] { auto c = s.chords(); c.remove (index); s.setChords (c); });
        m.addSeparator();
    }
    m.addItem ("Make a chord clip on the selected track", ! cs.isEmpty(), false, [this] {
        auto* t = s.selectedTrack();
        auto cs2 = s.chords();
        const double a = cs2.getFirst().start, b = cs2.getLast().start + cs2.getLast().len;
        bool busy = false;   /* clips already there: the chords get a track of their own instead of covering them */
        if (t != nullptr)
            for (auto* c : t->getClips())
            {
                const double cs0 = s.edit->tempoSequence.toBeats (c->getEditTimeRange().getStart()).inBeats(), ce = s.edit->tempoSequence.toBeats (c->getEditTimeRange().getEnd()).inBeats();
                busy = busy || (cs0 < b && ce > a);
            }
        if (t == nullptr || busy || ! Session::isInstrumentTrack (*t) || t == s.beatTrack()) { t = s.addTrack (nullptr); if (t != nullptr) t->setName ("CHORDS"); }
        if (t != nullptr) s.chordClip (*t);
    });
    m.addItem ("Fit the selected MIDI clips to the chords", ! cs.isEmpty() && ! s.selectedClips().isEmpty(), false, [this] { s.fitClipsToChords(); });
    m.addItem ("Clear all chords", ! cs.isEmpty(), false, [this] { s.setChords ({}); });
    m.showMenuAsync ({});
}

/* ============================================================================ the tools 1-8 === */
String Arrange::toolName (int t)
{
    switch (t)
    {
        case select: return "1 ARROW: select, move, edges";
        case range:  return "2 RANGE: drag over time and tracks";
        case split:  return "3 SCISSORS: click a clip to cut it there";
        case glue:   return "4 GLUE: click a clip to join it with the next one";
        case erase:  return "5 ERASER: click or sweep over clips to delete them";
        case zoom:   return "6 ZOOM: click in";
        case mute:   return "7 MUTE: click or sweep over clips to mute them";
        case draw:   return "8 PENCIL: drag on empty space for a new MIDI clip";
        default:     return {};
    }
}

void Arrange::toolIcon (Graphics& g, int t, Rectangle<float> r, Colour c)
{
    r = r.withSizeKeepingCentre (jmin (r.getWidth(), r.getHeight()), jmin (r.getWidth(), r.getHeight()));
    const float x = r.getX(), y = r.getY(), w = r.getWidth();
    auto P = [&] (float px, float py) { return Point<float> (x + px * w, y + py * w); };
    const PathStrokeType st (jmax (1.4f, w * 0.09f), PathStrokeType::curved, PathStrokeType::rounded);
    g.setColour (c);
    Path p;
    switch (t)
    {
        case select:
            p.startNewSubPath (P (0.28f, 0.12f)); p.lineTo (P (0.28f, 0.82f)); p.lineTo (P (0.45f, 0.65f)); p.lineTo (P (0.58f, 0.92f));
            p.lineTo (P (0.68f, 0.87f)); p.lineTo (P (0.55f, 0.61f)); p.lineTo (P (0.78f, 0.60f)); p.closeSubPath();
            g.fillPath (p); return;
        case range:
            g.setColour (c.withAlpha (0.35f)); g.fillRect (Rectangle<float> (P (0.24f, 0.24f), P (0.76f, 0.76f)));
            g.setColour (c);
            p.startNewSubPath (P (0.34f, 0.16f)); p.lineTo (P (0.18f, 0.16f)); p.lineTo (P (0.18f, 0.84f)); p.lineTo (P (0.34f, 0.84f));
            p.startNewSubPath (P (0.66f, 0.16f)); p.lineTo (P (0.82f, 0.16f)); p.lineTo (P (0.82f, 0.84f)); p.lineTo (P (0.66f, 0.84f));
            g.strokePath (p, st); return;
        case split:
            g.drawEllipse (Rectangle<float> (P (0.14f, 0.62f), P (0.40f, 0.88f)), st.getStrokeThickness());
            g.drawEllipse (Rectangle<float> (P (0.60f, 0.62f), P (0.86f, 0.88f)), st.getStrokeThickness());
            p.startNewSubPath (P (0.34f, 0.64f)); p.lineTo (P (0.70f, 0.10f));
            p.startNewSubPath (P (0.66f, 0.64f)); p.lineTo (P (0.30f, 0.10f));
            g.strokePath (p, st); return;
        case glue:
            p.addRoundedRectangle (Rectangle<float> (P (0.18f, 0.42f), P (0.72f, 0.88f)), w * 0.08f);
            g.strokePath (p, st);
            p.clear(); p.startNewSubPath (P (0.45f, 0.42f)); p.lineTo (P (0.45f, 0.26f)); p.lineTo (P (0.62f, 0.12f));
            g.strokePath (p, st);
            g.fillEllipse (Rectangle<float> (P (0.70f, 0.08f), P (0.84f, 0.22f))); return;
        case erase:
        {
            Path body; body.addRoundedRectangle (Rectangle<float> (P (0.2f, 0.36f), P (0.8f, 0.66f)), w * 0.06f);
            body.applyTransform (AffineTransform::rotation (-0.6f, r.getCentreX(), r.getCentreY()));
            g.strokePath (body, st);
            Path half; half.addRectangle (Rectangle<float> (P (0.2f, 0.36f), P (0.45f, 0.66f)));
            half.applyTransform (AffineTransform::rotation (-0.6f, r.getCentreX(), r.getCentreY()));
            g.fillPath (half);
            p.startNewSubPath (P (0.3f, 0.9f)); p.lineTo (P (0.85f, 0.9f)); g.strokePath (p, st); return;
        }
        case zoom:
            g.drawEllipse (Rectangle<float> (P (0.14f, 0.14f), P (0.64f, 0.64f)), st.getStrokeThickness());
            p.startNewSubPath (P (0.58f, 0.58f)); p.lineTo (P (0.86f, 0.86f));
            p.startNewSubPath (P (0.27f, 0.39f)); p.lineTo (P (0.51f, 0.39f));
            p.startNewSubPath (P (0.39f, 0.27f)); p.lineTo (P (0.39f, 0.51f));
            g.strokePath (p, st); return;
        case mute:
            p.startNewSubPath (P (0.12f, 0.38f)); p.lineTo (P (0.28f, 0.38f)); p.lineTo (P (0.48f, 0.2f)); p.lineTo (P (0.48f, 0.8f));
            p.lineTo (P (0.28f, 0.62f)); p.lineTo (P (0.12f, 0.62f)); p.closeSubPath();
            g.fillPath (p);
            p.clear(); p.startNewSubPath (P (0.62f, 0.36f)); p.lineTo (P (0.88f, 0.64f)); p.startNewSubPath (P (0.88f, 0.36f)); p.lineTo (P (0.62f, 0.64f));
            g.strokePath (p, st); return;
        case draw:
        {
            Path pen; pen.addRectangle (Rectangle<float> (P (0.40f, 0.04f), P (0.60f, 0.70f)));
            pen.startNewSubPath (P (0.40f, 0.70f)); pen.lineTo (P (0.50f, 0.92f)); pen.lineTo (P (0.60f, 0.70f)); pen.closeSubPath();
            pen.applyTransform (AffineTransform::rotation (0.7f, r.getCentreX(), r.getCentreY()));
            g.strokePath (pen, st);
            return;
        }
        default: return;
    }
}

MouseCursor Arrange::toolCursor (int t)
{
    if (t == select) return MouseCursor::NormalCursor;
    if (t == range) return MouseCursor::IBeamCursor;
    static std::map<int, MouseCursor> made;
    if (auto it = made.find (t); it != made.end()) return it->second;
    Image im (Image::ARGB, 26, 26, true);
    {
        Graphics g (im);
        for (auto d : { Point<float> (-1, 0), Point<float> (1, 0), Point<float> (0, -1), Point<float> (0, 1) })
            toolIcon (g, t, Rectangle<float> (3, 3, 20, 20) + d, Colours::black);
        toolIcon (g, t, Rectangle<float> (3, 3, 20, 20), Colours::white);
    }
    /* the hot spot: where the tool touches (scissors and pencil at their tip, the rest in the middle) */
    const Point<int> hot = t == split ? Point<int> (13, 4) : t == draw ? Point<int> (5, 21) : Point<int> (13, 13);
    return made.emplace (t, MouseCursor (ScaledImage (im), hot)).first->second;
}

void Arrange::setTool (int t)
{
    tool = jlimit ((int) select, (int) draw, t);
    if (tool != range) rangeR0 = rangeR1 = -1;
    setMouseCursor (toolCursor (tool));
    if (onTool) onTool();
    repaint();
}

void Arrange::zoomAt (float x, float factor) { zoomAround (x, factor); }

Array<te::AudioTrack*> Arrange::rangeTracks() const
{
    Array<te::AudioTrack*> out;
    auto ts = s.tracks();
    for (int i = jmin (rangeR0, rangeR1); i <= jmax (rangeR0, rangeR1); ++i) if (auto* t = ts[i]) out.add (t);
    return out;
}

void Arrange::rangeMenu()
{
    PopupMenu m;
    m.addItem ("Delete\tDel", [this] { s.rangeDelete (rangeA, rangeB, rangeTracks(), false); rangeR0 = rangeR1 = -1; repaint(); });
    m.addItem ("Delete and close the gap\tShift+Del", [this] { s.rangeDelete (rangeA, rangeB, rangeTracks(), true); rangeR0 = rangeR1 = -1; repaint(); });
    m.addItem ("Copy\tCtrl+C", [this] { s.rangeSelect (rangeA, rangeB, rangeTracks()); s.copyClips(); });
    m.addItem ("Cut\tCtrl+X", [this] { s.rangeSelect (rangeA, rangeB, rangeTracks()); s.cutClips(); rangeR0 = rangeR1 = -1; repaint(); });
    m.addItem ("Split at the edges", [this] { s.rangeSplit (rangeA, rangeB, rangeTracks()); });
    m.addItem ("Select the clips inside", [this] { s.rangeSelect (rangeA, rangeB, rangeTracks()); setTool (select); });
    m.addSeparator();
    m.addItem ("Loop this range", [this] {
        auto& ts = s.edit->tempoSequence;
        s.edit->getTransport().setLoopRange ({ ts.toTime (te::BeatPosition::fromBeats (rangeA)), ts.toTime (te::BeatPosition::fromBeats (rangeB)) });
        s.edit->getTransport().looping = true; repaint(); });
    m.showMenuAsync ({});
}

void Arrange::sweep (Point<int> p)
{
    auto* t = s.tracks()[rowAt (p.y)];
    if (t == nullptr) return;
    auto* c = clipAt (p, t);
    if (c == nullptr || std::find (swept.begin(), swept.end(), c->itemID) != swept.end()) return;
    swept.push_back (c->itemID);
    if (tool == erase) s.eraseClip (*c);
    else { c->setMuted (sweepMute); if (sweepMute) s.silence (c->getTrack()); s.changed(); }
    repaint();
}

/* the bar above the arrangement: tools, SNAP and grid, Q, colour, FOLLOW */
Rectangle<float> TrackView::Tools::item (int i) const
{
    float x0 = 0; for (int t = 1; t <= 8; ++t) x0 = jmax (x0, toolRect (t).getRight());
    x0 += 22.0f;
    const bool pro = s.pro();
    const float wm = s.mergeable() > 1 ? 84.0f : 0.0f;
    const float all = 66 + (pro ? 72.0f + 80.0f + 48.0f : 18.0f) + 74 + 6 + 82 + 18 + wm;
    const bool tight = wm > 0 && x0 + all > (float) getWidth() - 6.0f;   /* a small window: MERGE stands where IDEA and F1N1SH are, as long as the clips are selected */
    const float ws[] = { 66, pro ? 72.0f : 0.0f, 0, 0, pro ? 80.0f : 0.0f, tight ? 0.0f : 74.0f, tight ? 0.0f : 82.0f, wm };
    if (ws[i] <= 0) return {};
    float x = x0;
    for (int k = 0; k < i; ++k) if (ws[k] > 0) x += ws[k] + (k == 1 || k == 4 || k == 6 || (! pro && k == 0) ? 18.0f : 6.0f);
    return { x, 5.0f, ws[i], 24.0f };
}

void TrackView::Tools::paint (Graphics& g)
{
    using namespace theme;
    coat (g, getLocalBounds(), getTopLevelComponent()->getLocalBounds(), 19, theme::dark (0xff17191d));
    g.setColour (Colour (0x40000000)); g.drawHorizontalLine (getHeight() - 1, 0, (float) getWidth());
    for (int t = 1; t <= 8; ++t)
    {
        auto r = toolRect (t);
        if (r.isEmpty()) continue;
        const bool on = arr.tool == t;
        cap (g, r, on ? 1.0f : 0.0f, 0, GLOW);
        Arrange::toolIcon (g, t, r.reduced (8, 4).translated (-2, 0), on ? theme::dark (0xff050607) : GLOW.interpolatedWith (TEXT, 0.35f));
        print (g, String (t), r.removeFromRight (10).removeFromBottom (12).translated (-2, 0), Justification::centred, 9.0f, on ? theme::dark (0xff050607) : DIM);
    }
    auto chip = [&] (Rectangle<float> r, const String& t, bool lit)
    {
        cap (g, r, lit ? 1.0f : 0.0f, 0, GLOW);
        print (g, t, r, Justification::centred, 11.5f, lit ? theme::dark (0xff050607) : GLOW.interpolatedWith (TEXT, 0.35f));
    };
    const bool on = s.snapOn();
    const double gb = s.gridBeats();
    const int per = roundToInt (4.0 / gb);   /* grid steps per bar: 6, 12, 24 are triplets */
    const bool tri = gb < 4 && std::abs (4.0 / gb - per) < 1.0e-6 && per % 3 == 0;
    const String gn = gb >= 4 ? "BAR" : tri ? "1/" + String (per * 2 / 3) + "T"
                    : gb >= 1 ? "1/4" : gb >= 0.5 ? "1/8" : gb >= 0.25 ? "1/16" : gb >= 0.125 ? "1/32" : "1/64";
    chip (item (0), "SNAP", on);
    if (! item (1).isEmpty()) chip (item (1), gn + "  v", on);
    if (! item (4).isEmpty()) chip (item (4), "FOLLOW", s.follow());
    for (auto [i, name] : { std::pair (5, "IDEA"), std::pair (6, "F1N1SH") })
        if (const auto r = item (i); ! r.isEmpty()) { cap (g, r, 0.0f, 0, WARN); print (g, name, r, Justification::centred, 11.5f, WARN); }
    const auto merge = item (7);                       /* only while two or more clips are selected that can become one */
    if (! merge.isEmpty()) { cap (g, merge, 0.0f, 0, GLOW); print (g, "MERGE " + String (s.mergeable()), merge, Justification::centred, 11.5f, GLOW.interpolatedWith (TEXT, 0.35f)); }
    const float after = (merge.isEmpty() ? item (6) : merge).getRight();
    print (g, Arrange::toolName (arr.tool), Rectangle<float> (after + 16, 0, (float) getWidth() - after - 24, (float) getHeight()),
           Justification::centredLeft, 11.0f, DIM);
}

void TrackView::Tools::mouseDown (const MouseEvent& e)
{
    for (int t = 1; t <= 8; ++t) if (toolRect (t).contains (e.position)) { arr.setTool (t); repaint(); return; }
    if (item (0).contains (e.position)) { s.setSnap (! s.snapOn()); repaint(); arr.repaint(); return; }
    if (item (1).contains (e.position))
    {
        PopupMenu m;
        const std::pair<double, const char*> grids[] = { { 4.0, "Bar" }, { 1.0, "1/4" }, { 0.5, "1/8" }, { 0.25, "1/16" }, { 0.125, "1/32" }, { 0.0625, "1/64" },
                                                         { 2.0 / 3.0, "1/4 triplet" }, { 1.0 / 3.0, "1/8 triplet" }, { 1.0 / 6.0, "1/16 triplet" } };
        for (auto& [b, n] : grids)
        {
            if (b == 2.0 / 3.0) m.addSeparator();
            m.addItem (n, true, std::abs (s.gridBeats() - b) < 1.0e-6, [this, b = b] { s.setGrid (b); if (! s.snapOn()) s.setSnap (true); repaint(); arr.repaint(); });
        }
        m.showMenuAsync (PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (item (1).toNearestInt())));
        return;
    }
    if (item (4).contains (e.position)) { s.setFollow (! s.follow()); repaint(); return; }
    if (item (5).contains (e.position)) { idea (e.mods.isPopupMenu()); return; }
    if (item (6).contains (e.position)) { finishSong(); return; }
    if (item (7).contains (e.position)) { s.glueClips(); return; }
}

/* IDEA: a line to type in ("punk drums and bass, 8 bars"), and a menu of tags that goes along with it - the genre, what you want (more than one), the section, the mood, the energy, the length, the key
   and the genre's tempo. It keeps your choice for next time; every MAKE IT is a new variation, AGAIN replaces the last one. */
namespace
{
struct IdeaPanel : Component
{
    using Choice = Session::IdeaChoice;
    Choice c; bool canAgain = false;
    std::function<void (Choice, int)> done;   /* 1 MAKE IT, 2 AGAIN, 3 DICE */
    struct Chip { Rectangle<float> r; int row, index; String text; };
    std::vector<Chip> chips;
    static constexpr int rows = 8;
    static const char* rowName (int r) { static const char* n[] = { "GENRE", "WHAT", "SECTION", "MOOD", "ENERGY", "LENGTH", "KEY", "TEMPO" }; return n[r]; }
    /* every segment its own colour */
    static Colour rowColour (int r)
    {
        static const uint32 c[] = { 0xff00d4ff, 0xffffb020, 0xffff4fd8, 0xffa07bff, 0xffff5a5a, 0xff3ddc84, 0xffffe14d, 0xff4d9bff };
        return Colour (c[jlimit (0, 7, r)]);
    }
    std::vector<Rectangle<float>> bands;   /* the segment behind every row */

    Session& s; Session::IdeaFit fit;      /* the track you are on */
    Choice base; StringArray lost;         /* before anything was typed; the words nobody understood */
    TextEditor line;

    IdeaPanel (Session& se, Choice ch, bool again) : c (ch), canAgain (again), s (se), fit (se.ideaFit())
    {
        if (fit.part >= 0) c.parts = 1u << fit.part;      /* a bass on the track: a bass is suggested */
        base = c;
        addAndMakeVisible (line);
        line.setFont (theme::font (16.0f)); line.setJustification (Justification::centredLeft); line.setInputRestrictions (120); line.setIndents (12, 0);
        line.setColour (TextEditor::backgroundColourId, theme::dark (0xff0b0c0f)); line.setColour (TextEditor::textColourId, theme::TEXT);
        line.setColour (TextEditor::outlineColourId, theme::LINE_HI); line.setColour (TextEditor::focusedOutlineColourId, theme::GLOW);
        line.setTextToShowWhenEmpty (String ("Type it:  ") + (fit.part == Session::ipBass ? "heavy punk bass, 8 bars" : fit.part == Session::ipDrums ? "metal drums, 160 bpm" : "sad grunge chords in e minor, 8 bars"), theme::DIM.withAlpha (0.75f));
        line.onTextChange = [this] { typed(); };
        line.onReturnKey = [this] { finish (1); };
        line.onEscapeKey = [this] { if (auto* box = findParentComponentOfClass<CallOutBox>()) box->dismiss(); };
        setWantsKeyboardFocus (true); layout (680);
    }
    void parentHierarchyChanged() override { if (isShowing()) MessageManager::callAsync ([sp = Component::SafePointer<IdeaPanel> (this)] { if (sp != nullptr && sp->isShowing()) sp->line.grabKeyboardFocus(); }); }
    void typed()
    {
        c = base; lost = Session::ideaWords (line.getText(), c);
        if (! line.getText().endsWithChar (' ') && lost.size() > 0 && line.hasKeyboardFocus (true) && line.getText().toLowerCase().endsWith (lost[lost.size() - 1])) lost.remove (lost.size() - 1);      /* (still being typed) */
        layout (getWidth()); repaint();
    }
    /* what will happen, in one line under the field */
    String told() const
    {
        if (! lost.isEmpty()) return "I don't know \"" + lost.joinIntoString ("\", \"") + "\". Take a tag below for it";
        const int on = s.ideaOnto (c); const uint32 parts = Session::ideaParts (c), beat = (1u << Session::ipDrums) | (1u << Session::ipPerc) | (1u << Session::ipFill);
        if (on < 0) return fit.part < 0 || fit.name.isEmpty() ? String ("New tracks for all of it") : "New tracks. " + fit.name + " stays as it is";
        const uint32 rest = parts & ~(on == Session::ipDrums ? beat : 1u << on);
        return (on == Session::ipDrums ? String ("DRUMS") : Session::ideaNames (1)[on].toUpperCase()) + " onto the track you are on: " + fit.name + (rest != 0 ? ", the rest gets new tracks" : "");
    }

    static int barsIndex (int bars) { return bars == 1 ? 0 : bars == 2 ? 1 : bars == 8 ? 3 : 2; }
    bool on (int row, int i) const
    {
        switch (row)
        {
            case 0: return c.genre == i;
            case 1: return (c.parts & (1u << i)) != 0;
            case 2: return c.section == i;
            case 3: return c.mood == i;
            case 4: return c.energy == i;
            case 5: return barsIndex (c.bars) == i;
            case 6: return c.key + 1 == i;
            case 7: return c.tempo;
        }
        return false;
    }
    void toggle (int row, int i)
    {
        switch (row)
        {
            case 0: c.genre = i; break;
            case 1: c.parts ^= 1u << i; break;
            case 2: c.section = c.section == i ? -1 : i; break;   /* click it again: no section */
            case 3: c.mood = i; break;
            case 4: c.energy = i; break;
            case 5: { const int b[] = { 1, 2, 4, 8 }; c.bars = b[i]; break; }
            case 6: c.key = i - 1; break;
            case 7: c.tempo = ! c.tempo; break;
        }
        if (row == 0) c.bpm = 0;
        base = c;                          /* (typing goes on from here) */
        layout (getWidth());
        repaint();
    }
    Rectangle<float> button (int k) const   /* 0 DICE, 1 MAKE IT, 2 AGAIN */
    {
        const float w = 120.0f, h = 30.0f, y = (float) getHeight() - h - 30.0f;
        return { (float) getWidth() - 14.0f - (3 - k) * (w + 8.0f), y, w, h };
    }
    void layout (int width)
    {
        chips.clear(); bands.clear();
        const float x0 = 100.0f, right = (float) width - 18.0f, ch = 24.0f, gap = 6.0f;
        float y = 82.0f;
        Font f (FontOptions (12.0f, Font::bold));
        for (int row = 0; row < rows; ++row)
        {
            StringArray items = row < 7 ? Session::ideaNames (row) : StringArray { c.bpm > 0 ? "Take this tempo (" + String (c.bpm) + " BPM)" : "Take the genre's tempo (" + Session::ideaGenreTempo (c.genre) + ")" };
            float x = x0;
            for (int i = 0; i < items.size(); ++i)
            {
                const float w = GlyphArrangement::getStringWidth (f, items[i]) + 22.0f;
                if (x + w > right) { x = x0; y += ch + gap; }
                chips.push_back ({ { x, y, w, ch }, row, i, items[i] });
                x += w + gap;
            }
            const float top = chips.empty() ? y : [&] { float t = y; for (auto& k : chips) if (k.row == row) t = jmin (t, k.r.getY()); return t; }();
            bands.push_back ({ 8.0f, top - 7.0f, (float) width - 16.0f, y + ch - top + 14.0f });
            y += ch + 20.0f;
        }
        line.setBounds (8, 12, width - 16, 34);
        setSize (width, (int) y + 64);
    }
    void paint (Graphics& g) override
    {
        g.fillAll (theme::COAT);
        theme::print (g, told(), { 12.0f, 50.0f, (float) getWidth() - 24.0f, 18.0f }, Justification::centredLeft, 12.0f, lost.isEmpty() ? theme::DIM : theme::WARN);
        /* the segments: a tinted band, a stripe of the colour on the left, the name in the colour */
        for (int r = 0; r < (int) bands.size(); ++r)
        {
            const auto b = bands[(size_t) r];
            const auto col = rowColour (r);
            g.setColour (col.withAlpha (0.07f));
            g.fillRoundedRectangle (b, 6.0f);
            g.setColour (col.withAlpha (0.22f));
            g.drawRoundedRectangle (b.reduced (0.5f), 6.0f, 1.0f);
            g.setColour (col.withAlpha (0.85f));
            g.fillRoundedRectangle (b.withWidth (3.0f).reduced (0.0f, 6.0f), 1.5f);
            theme::print (g, rowName (r), { b.getX() + 12.0f, b.getY() + 7.0f, 76.0f, 24.0f }, Justification::centredLeft, 10.5f, col);
        }
        for (auto& k : chips)
        {
            const bool sel = on (k.row, k.index);
            const auto col = rowColour (k.row);
            g.setColour (sel ? col.withAlpha (0.2f) : theme::WELL);
            g.fillRoundedRectangle (k.r, 12.0f);
            g.setColour (sel ? col.withAlpha (0.95f) : col.withAlpha (0.18f).overlaidWith (theme::LINE_HI.withAlpha (0.6f)));
            g.drawRoundedRectangle (k.r.reduced (0.5f), 12.0f, sel ? 1.5f : 1.0f);
            theme::print (g, k.text, k.r, Justification::centred, 11.5f, sel ? col : theme::TEXT);
        }
        const char* names[] = { "DICE", "MAKE IT", "AGAIN" };
        for (int k = 0; k < 3; ++k)
        {
            if (k == 2 && ! canAgain) continue;
            const auto r = button (k);
            g.setColour (k == 1 ? theme::GLOW.withAlpha (0.22f) : theme::WELL);
            g.fillRoundedRectangle (r, 4.0f);
            g.setColour (k == 1 ? theme::GLOW : theme::LINE_HI);
            g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, 1.2f);
            theme::print (g, names[k], r, Justification::centred, 12.0f, k == 1 ? theme::GLOW : theme::TEXT);
        }
        theme::print (g, "Pick as many under WHAT as you like - each gets its own track. Your choice stays for next time. Right-click IDEA: AGAIN at once.",
                      { 14.0f, (float) getHeight() - 24.0f, (float) getWidth() - 28.0f, 16.0f }, Justification::centredLeft, 10.0f, theme::DIM);
    }
    void mouseDown (const MouseEvent& e) override
    {
        for (auto& k : chips) if (k.r.contains (e.position)) { toggle (k.row, k.index); return; }
        for (int k = 0; k < 3; ++k)
            if (button (k).contains (e.position) && (k != 2 || canAgain)) { finish (k == 0 ? 3 : k == 1 ? 1 : 2); return; }
    }
    void mouseMove (const MouseEvent& e) override
    {
        bool over = false;
        for (auto& k : chips) over |= k.r.contains (e.position);
        for (int k = 0; k < 3; ++k) over |= button (k).contains (e.position);
        setMouseCursor (over ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor);
    }
    bool keyPressed (const KeyPress& k) override
    {
        if (k == KeyPress::returnKey) { finish (1); return true; }
        return false;
    }
    void finish (int action)
    {
        auto f = done; auto ch = c;
        if (auto* box = findParentComponentOfClass<CallOutBox>()) box->dismiss();
        if (f) MessageManager::callAsync ([f, ch, action] { f (ch, action); });
    }
};

File ideaFile() { return d4wnHome().getChildFile ("idea.txt"); }
}

TrackView::Tools::Tools (Session& se, Arrange& a) : s (se), arr (a) {}
TrackView::Tools::~Tools() = default;
void TrackView::Tools::finishSong()
{
    if (finishWin != nullptr) { finishWin->toFront (true); return; }
    finishWin = std::make_unique<FinishWindow> (s);
    finishWin->onClosed = [this] { MessageManager::callAsync ([sp = Component::SafePointer<Tools> (this)] { if (sp != nullptr) sp->finishWin.reset(); }); };
    finishWin->onBuilt = [this] { arr.fitSong(); };
    finishWin->open (*this);
}

void TrackView::Tools::idea (bool again)
{
    if (! ideaLoaded)
    {
        ideaLoaded = true;
        if (ideaFile().existsAsFile()) ideaChoice = Session::IdeaChoice::fromText (ideaFile().loadFileAsString());
    }
    const bool canAgain = ! s.ideaTracks.isEmpty() || ! s.ideaClips.isEmpty();
    if (again && canAgain) { makeIdea (ideaChoice, true); return; }
    auto panel = std::make_unique<IdeaPanel> (s, ideaChoice, canAgain);
    const int fits = panel->fit.part;
    Component::SafePointer<Tools> safe (this);
    panel->done = [safe, fits] (Session::IdeaChoice ch, int action) {
        if (safe == nullptr) return;
        if (action == 3)
        {
            /* DICE: a genre and a few tags picked for you, made at once */
            Random r;
            ch.genre = r.nextInt (Session::ideaNames (0).size());
            ch.parts = 0;
            const int n = 1 + r.nextInt (3);
            for (int k = 0; k < n; ++k) ch.parts |= 1u << r.nextInt (Session::ipCount);
            ch.section = r.nextFloat() < 0.35f ? r.nextInt (5) : -1;
            ch.mood = r.nextInt (6);
            ch.energy = r.nextInt (3);
            const int b[] = { 2, 4, 4, 8 }; ch.bars = b[r.nextInt (4)]; ch.bpm = 0;
            if (fits >= 0) ch.parts = 1u << fits;                      /* what the track is for stays */
        }
        safe->makeIdea (ch, action == 2);
    };
    auto area = localAreaToGlobal (item (5).toNearestInt());
    auto& box = CallOutBox::launchAsynchronously (std::move (panel), area, nullptr);
    ignoreUnused (box);
}

Image TrackView::Tools::ideaMenuPicture (Session& se, const String& text, Session::IdeaChoice* got, String* told)   /* self-test: the menu as a picture, with this typed into it */
{
    Session::IdeaChoice c; c.parts = (1u << Session::ipDrums) | (1u << Session::ipBass); c.section = 2; c.tempo = true;
    IdeaPanel p (se, c, true);
    if (text.isNotEmpty()) p.line.setText (text, true);
    p.typed();
    if (got != nullptr) *got = p.c;
    if (told != nullptr) *told = p.told();
    return p.createComponentSnapshot (p.getLocalBounds(), true, 1.0f);
}

Image TrackView::ideaMenuPicture (Session& se, const String& text, Session::IdeaChoice* got, String* told) { return Tools::ideaMenuPicture (se, text, got, told); }

void TrackView::Tools::makeIdea (Session::IdeaChoice ch, bool again)
{
    if (again) s.undoIdea();
    ch.variation = ideaChoice.variation + 1;   /* every time a new one */
    ideaChoice = ch;
    ideaFile().replaceWithText (ideaChoice.toText());
    s.makeIdea (ideaChoice);
    arr.repaint();
    repaint();
}

void TrackView::Tools::mouseMove (const MouseEvent& e)
{
    String t;
    for (int k = 1; k <= 8; ++k) if (toolRect (k).contains (e.position)) t = Arrange::toolName (k) + "  (key " + String (k) + ")";
    if (item (0).contains (e.position)) t = "SNAP: clips, notes, sections and chords land on the grid (off: anywhere)";
    if (item (1).contains (e.position)) t = "The grid: bar down to 1/64, triplets too";
    if (item (4).contains (e.position)) t = "FOLLOW: the view turns the page with the playhead (off: it stays where you are)";
    if (item (6).contains (e.position)) t = "F1N1SH: turns your loop into a whole song - intro, build, drop, break, outro. You see the plan first";
    if (item (7).contains (e.position)) t = "MERGE: the selected clips of a track become one clip (Ctrl+J). Gain, fades and CLIP FX go in, the channel's sound stays adjustable";
    if (item (5).contains (e.position)) t = "IDEA: type what you want or pick it - parts to start from, for the track you are on, free and offline (right-click: AGAIN)";
    tip = t;
    setMouseCursor (t.isNotEmpty() ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor);
}
