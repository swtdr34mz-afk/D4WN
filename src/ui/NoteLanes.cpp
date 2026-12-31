/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* The lanes under the notes (Cubase's controller lanes): the velocity, a MIDI controller that belongs to the clip, or a
   knob of the track with its automation - the very same curve TRACK shows under the track. Kept with the track. */
#include "Views.h"

using MidiEv = te::MidiControllerEvent;

/* ---------------------------------------------------------------------------- which lanes --- */
te::AudioTrack* PianoRoll::myTrack() const { auto* c = s.selectedClip(); return c != nullptr ? dynamic_cast<te::AudioTrack*> (c->getTrack()) : nullptr; }

te::AutomatableParameter* PianoRoll::knobOf (const Lane& l) const
{
    if (l.kind == Lane::knob) if (auto* t = myTrack())
        for (auto* p : t->pluginList.getPlugins())
            if (p->itemID.toString() == l.plug) for (auto* a : p->getAutomatableParameters()) if (a->paramID == l.pid) return a;
    return nullptr;
}

String PianoRoll::laneName (const Lane& l, te::AutomatableParameter* a)
{
    if (l.kind == Lane::velocity) return "VELOCITY";
    if (l.kind == Lane::knob) return a != nullptr ? a->getParameterName().toUpperCase() : String ("GONE");
    switch (l.cc)
    {
        case MidiEv::pitchWheelType: return "PITCH BEND";
        case MidiEv::channelPressureType: return "AFTER TOUCH";
        case 1: return "MOD WHEEL";
        case 2: return "BREATH";
        case 7: return "CC VOLUME";
        case 10: return "CC PAN";
        case 11: return "EXPRES SION";
        case 64: return "SUSTAIN";
        case 71: return "RESO NANCE";
        case 74: return "CUTOFF CC 74";
        default: return "CC " + String (l.cc);
    }
}

void PianoRoll::loadLanes()
{
    auto* t = myTrack();
    const auto id = t != nullptr ? t->itemID : te::EditItemID();
    if (id == lanesOf) return;
    lanesOf = id; ptSel.clear(); laneIn = -1;
    lanes.clear();
    if (t == nullptr) { lanes.push_back (Lane()); return; }
    const auto kept = t->state.getProperty ("d4wnNoteLanes").toString();
    for (auto& x : StringArray::fromLines (kept))
    {
        Lane l;
        if (x.startsWith ("cc ")) { l.kind = Lane::midi; l.cc = x.substring (3).getIntValue(); }
        else if (x.startsWith ("knob ")) { l.kind = Lane::knob; l.plug = x.substring (5).upToFirstOccurrenceOf (" ", false, false); l.pid = x.substring (5).fromFirstOccurrenceOf (" ", false, false); if (knobOf (l) == nullptr) continue; }
        else if (x != "velocity") continue;
        if ((int) lanes.size() < mostLanes) lanes.push_back (l);
    }
    if (! lanes.empty()) return;
    lanes.push_back (Lane());
    /* a track that has automation already shows it at once */
    te::AutomatableParameter* a = Session::laneParam (*t);
    if (a == nullptr || a->getCurve().getNumPoints() == 0) { a = nullptr; for (auto* p : t->pluginList.getPlugins()) for (auto* x : p->getAutomatableParameters()) if (a == nullptr && x->getCurve().getNumPoints() > 0) a = x; }
    if (a != nullptr) for (auto* p : t->pluginList.getPlugins()) if (p->getAutomatableParameters().contains (a)) lanes.push_back ({ Lane::knob, 0, p->itemID.toString(), a->paramID });
}

void PianoRoll::saveLanes()
{
    auto* t = myTrack();
    if (t == nullptr) return;
    StringArray out;
    for (auto& l : lanes) out.add (l.kind == Lane::velocity ? String ("velocity") : l.kind == Lane::midi ? "cc " + String (l.cc) : "knob " + l.plug + " " + l.pid);
    t->state.setProperty ("d4wnNoteLanes", out.joinIntoString ("\n"), nullptr);
}

void PianoRoll::addLane (const Lane& l)
{
    if (std::find (lanes.begin(), lanes.end(), l) != lanes.end() || (int) lanes.size() >= mostLanes) return;
    lanes.push_back (l); ptSel.clear(); saveLanes(); moved();
}
void PianoRoll::setLane (int i, const Lane& l) { if (isPositiveAndBelow (i, (int) lanes.size())) { lanes[(size_t) i] = l; ptSel.clear(); saveLanes(); moved(); } }
void PianoRoll::removeLane (int i) { if (isPositiveAndBelow (i, (int) lanes.size()) && lanes.size() > 1) { lanes.erase (lanes.begin() + i); ptSel.clear(); saveLanes(); moved(); } }

Rectangle<int> PianoRoll::laneRect (int i) const { return { 0, noteBottom() + i * laneH(), jmax (0, getWidth() - SongBar::thick), laneH() }; }

void PianoRoll::laneMenu (int i)
{
    auto* t = myTrack();
    if (t == nullptr) return;
    if (i < 0 && (int) lanes.size() >= mostLanes) { s.say ("Four lanes are the most: click a lane's name to show something else there"); return; }
    PopupMenu m;
    Component::SafePointer<PianoRoll> self (this);
    auto put = [self, i] (Lane l) -> std::function<void()> { return [self, i, l] { if (self == nullptr) return; if (i < 0) self->addLane (l); else self->setLane (i, l); }; };
    const Lane now = i >= 0 ? lanes[(size_t) i] : Lane { -1 };
    m.addSectionHeader (i < 0 ? "A NEW LANE SHOWS" : "THIS LANE SHOWS");
    auto add = [&] (PopupMenu& menu, const Lane& l, const String& name) {
        const bool has = l.kind == Lane::midi && ! eventsOf (l.cc).isEmpty();
        PopupMenu::Item it (has ? name + "  (used)" : name);
        it.setTicked (now == l).setAction (put (l)); if (has) it.setColour (theme::GLOW);
        menu.addItem (std::move (it)); };
    add (m, Lane(), "Velocity");
    add (m, { Lane::midi, MidiEv::pitchWheelType }, "Pitch bend");
    add (m, { Lane::midi, 1 }, "Mod wheel (CC 1)");
    add (m, { Lane::midi, 64 }, "Sustain pedal (CC 64)");
    add (m, { Lane::midi, 11 }, "Expression (CC 11)");
    add (m, { Lane::midi, 74 }, "Cutoff (CC 74)");
    add (m, { Lane::midi, MidiEv::channelPressureType }, "Aftertouch");
    PopupMenu more;
    for (int from = 0; from < 128; from += 32) { PopupMenu part; for (int c = from; c < from + 32; ++c) add (part, { Lane::midi, c }, "CC " + String (c)); more.addSubMenu ("CC " + String (from) + " - " + String (from + 31), part); }
    m.addSubMenu ("More controllers", more);
    m.addSeparator();
    m.addSectionHeader ("AUTOMATION OF " + t->getName().toUpperCase());
    addKnobs (m, *t, knobOf (now), [put] (te::Plugin* p, te::AutomatableParameter* a) { return put ({ Lane::knob, 0, p->itemID.toString(), a->paramID }); });
    if (i >= 0)
    {
        m.addSeparator();
        if (now.kind != Lane::velocity)
        {
            m.addItem ("Delete the selected points\tDel", ptLane == i && ! ptSel.empty(), false, [self] { if (self != nullptr) self->deletePoints(); });
            m.addItem ("Clear this lane", ! pointsOf (now).empty(), false, [self, now] {
                if (self == nullptr) return;
                if (auto* a = self->knobOf (now)) a->getCurve().clear (&self->s.edit->getUndoManager()); else self->clearBetween (now, -1.0e9, 1.0e9);
                self->ptSel.clear(); self->repaint(); });
        }
        if ((int) lanes.size() < mostLanes) m.addItem ("One more lane ...", [self] { if (self != nullptr) MessageManager::callAsync ([self] { if (self != nullptr) self->laneMenu (-1); }); });
        m.addItem ("Take this lane away", lanes.size() > 1, false, [self, i] { if (self != nullptr) self->removeLane (i); });
    }
    m.showMenuAsync ({});
}

/* ------------------------------------------------------------------------ what is in them --- */
static float normOf (int cc, int value) { return cc == MidiEv::pitchWheelType ? (float) value / 16383.0f : (float) (value >> 7) / 127.0f; }
static int valueOf (int cc, float v) { return cc == MidiEv::pitchWheelType ? jlimit (0, 16383, std::abs (v - 0.5f) < 0.012f ? 8192 : roundToInt (v * 16383.0f)) : jlimit (0, 127, roundToInt (v * 127.0f)) << 7; }      /* (the middle holds: no bend) */

Array<te::MidiControllerEvent*> PianoRoll::eventsOf (int cc) const
{
    Array<MidiEv*> out;
    if (auto* c = s.selectedClip()) for (auto* e : c->getSequence().getControllerEvents()) if (e->getType() == cc) out.add (e);
    std::stable_sort (out.begin(), out.end(), [] (MidiEv* a, MidiEv* b) { return a->getBeatPosition() < b->getBeatPosition(); });
    return out;
}

std::vector<PianoRoll::Pt> PianoRoll::pointsOf (const Lane& l) const
{
    std::vector<Pt> out;
    if (l.kind == Lane::midi) for (auto* e : eventsOf (l.cc)) out.push_back ({ e->getBeatPosition().inBeats(), normOf (l.cc, e->getControllerValue()) });
    if (auto* a = knobOf (l))
    {
        auto& cv = a->getCurve(); const double home = songOf();
        for (int i = 0; i < cv.getNumPoints(); ++i) out.push_back ({ beatOf (*s.edit, cv.getPointTime (i)) - home, a->valueRange.convertTo0to1 (cv.getPointValue (i)) });
    }
    return out;
}

String PianoRoll::valueText (const Lane& l, float v) const
{
    if (auto* a = knobOf (l)) return a->valueToString (a->valueRange.convertFrom0to1 (jlimit (0.0f, 1.0f, v)));
    if (l.kind == Lane::midi && l.cc == MidiEv::pitchWheelType) { const int x = valueOf (l.cc, v) - 8192; return (x > 0 ? "+" : "") + String (roundToInt (x / 81.92)) + " %"; }
    if (l.kind == Lane::midi && l.cc == 64) return v >= 0.5f ? "ON" : "OFF";
    return String (roundToInt (v * 127.0f));
}

void PianoRoll::putPoint (const Lane& l, double beat, float v)
{
    auto* um = &s.edit->getUndoManager();
    beat = jmax (0.0, beat); v = jlimit (0.0f, 1.0f, v);
    if (auto* a = knobOf (l)) a->getCurve().addPoint (s.edit->tempoSequence.toTime (te::BeatPosition::fromBeats (jmax (0.0, beat + songOf()))), a->valueRange.convertFrom0to1 (v), 0.0f, um);
    else if (l.kind == Lane::midi) if (auto* c = s.selectedClip()) c->getSequence().addControllerEvent (te::BeatPosition::fromBeats (beat), l.cc, valueOf (l.cc, v), um);
}

void PianoRoll::clearBetween (const Lane& l, double from, double to)
{
    auto* um = &s.edit->getUndoManager();
    from -= 1.0e-4; to += 1.0e-4;
    if (auto* a = knobOf (l))
    {
        auto& cv = a->getCurve(); const double home = songOf();
        for (int i = cv.getNumPoints(); --i >= 0;) if (const double b = beatOf (*s.edit, cv.getPointTime (i)) - home; b >= from && b <= to) cv.removePoint (i, um);
    }
    else if (l.kind == Lane::midi) if (auto* c = s.selectedClip()) for (auto* e : eventsOf (l.cc)) if (const double b = e->getBeatPosition().inBeats(); b >= from && b <= to) c->getSequence().removeControllerEvent (*e, um);
}

/* ------------------------------------------------------------------------------ the hands --- */
int PianoRoll::pointAt (int lane, Point<float> p) const
{
    const auto pts = pointsOf (lanes[(size_t) lane]);
    int best = -1; float near = 8.0f;
    for (int i = 0; i < (int) pts.size(); ++i) { const Point<float> q (beatToX (pts[(size_t) i].beat), yOf (pts[(size_t) i].v, lane)); if (const float d = q.getDistanceFrom (p); d < near) { near = d; best = i; } }
    return best;
}

/* what is held: where every point was, so a drag never drifts */
void PianoRoll::grabPoints (int lane, Point<float>)
{
    ptLane = lane; ptStart = pointsOf (lanes[(size_t) lane]); ptCount = ptStart.size();
    ptEvents = lanes[(size_t) lane].kind == Lane::midi ? eventsOf (lanes[(size_t) lane].cc) : Array<MidiEv*>();
}

void PianoRoll::deletePoints()
{
    if (! isPositiveAndBelow (ptLane, (int) lanes.size())) { ptSel.clear(); return; }
    const auto l = lanes[(size_t) ptLane];
    auto* um = &s.edit->getUndoManager();
    std::sort (ptSel.begin(), ptSel.end());
    if (auto* a = knobOf (l)) { for (size_t k = ptSel.size(); k-- > 0;) if (ptSel[k] < a->getCurve().getNumPoints()) a->getCurve().removePoint (ptSel[k], um); }
    else if (auto* c = s.selectedClip()) { const auto ev = eventsOf (l.cc); for (int k : ptSel) if (isPositiveAndBelow (k, ev.size())) c->getSequence().removeControllerEvent (*ev[k], um); }
    ptSel.clear(); repaint();
}

void PianoRoll::laneDown (int i, const MouseEvent& e, int how)
{
    const auto l = lanes[(size_t) i];
    const auto p = e.position;
    laneIn = i;
    if (e.mods.isPopupMenu() && e.mods.isAltDown() && l.kind != Lane::velocity) how = Arrange::erase;      /* as over the notes */
    else if (e.mods.isPopupMenu()) { laneIn = -1; laneMenu (i); return; }
    if (l.kind == Lane::knob && knobOf (l) == nullptr) { laneIn = -1; laneMenu (i); return; }
    if (how == lineTool) { mode = line; lineA = lineB = p; repaint(); return; }
    if (l.kind == Lane::velocity)
    {
        if (how == Arrange::draw) { mode = velPaint; penV = p.y; penBeat = xToBeat (p.x); lineA = p; paintVelocity (p, p, i); return; }
        /* the arrow: the bar under the mouse, with it all selected notes */
        te::MidiNote* hit = nullptr; float near = 7.0f;
        for (auto* n : s.selectedClip()->getSequence().getNotes())
        {
            const float x = beatToX (n->getStartBeat().inBeats()) + 2.0f, d = std::abs (x - p.x), y = yOf ((float) n->getVelocity() / 127.0f, i);
            if (d < near && p.y >= y - 9.0f && (hit == nullptr || d < near - 0.5f || sel.contains (n))) { near = jmax (d, 0.6f); hit = n; }
        }
        if (hit != nullptr)
        {
            if (! sel.contains (hit)) { if (! e.mods.isShiftDown()) sel.clear(); sel.add (hit); }
            takeStarts(); drag = hit; mode = velHeights;
            s.say ("VELOCITY " + String (hit->getVelocity()));
            repaint(); return;
        }
    }
    else
    {
        if (how == Arrange::draw) { mode = pen; ptSel.clear(); penLane (i, p, true); return; }
        if (how == Arrange::erase) { mode = pen; penV = -1.0f; ptSel.clear(); const double w = 6.0 / pxPerBeat; penBeat = xToBeat (p.x); clearBetween (l, penBeat - w, penBeat + w); repaint(); return; }
        penV = 0;
        if (ptLane != i || pointsOf (l).size() != ptCount) ptSel.clear();
        int hit = pointAt (i, p);
        if (hit < 0)      /* on the line: a new point there */
        {
            float v = -1.0f;
            if (auto* a = knobOf (l)) v = a->valueRange.convertTo0to1 (a->getCurve().getNumPoints() > 0 ? a->getCurve().getValueAt (s.edit->tempoSequence.toTime (te::BeatPosition::fromBeats (jmax (0.0, xToBeat (p.x) + songOf()))), a->getCurrentValue()) : a->getCurrentValue());
            else for (auto& q : pointsOf (l)) if (q.beat <= xToBeat (p.x)) v = q.v;
            if (v >= 0 && std::abs (yOf (v, i) - p.y) < 7.0f)
            {
                const double b = jmax (0.0, free (e, xToBeat (p.x)));
                clearBetween (l, b, b); putPoint (l, b, v); ptSel.clear();
                const auto pts = pointsOf (l); for (int k = 0; k < (int) pts.size(); ++k) if (std::abs (pts[(size_t) k].beat - b) < 1.0e-3) hit = k;
            }
        }
        if (hit >= 0)
        {
            if (std::find (ptSel.begin(), ptSel.end(), hit) == ptSel.end()) { if (! e.mods.isShiftDown()) ptSel.clear(); ptSel.push_back (hit); }
            sel.clear();
            grabPoints (i, p); mode = points; grabBeat = xToBeat (p.x);
            s.say (laneName (l, knobOf (l)) + "  " + valueText (l, ptStart[(size_t) hit].v));
            repaint(); return;
        }
        grabPoints (i, p);
    }
    /* on nothing: a frame */
    banding = true; bandLane = i; bandStart = p; band = {};
    bandBase = e.mods.isShiftDown() ? sel : Array<te::MidiNote*>();
    if (! e.mods.isShiftDown()) { ptSel.clear(); sel.clear(); }
    repaint();
}

void PianoRoll::laneDrag (const MouseEvent& e)
{
    const int i = banding ? bandLane : laneIn;
    if (! isPositiveAndBelow (i, (int) lanes.size())) return;
    const auto l = lanes[(size_t) i];
    const auto p = e.position;
    auto* um = &s.edit->getUndoManager();
    if (banding)
    {
        if (l.kind == Lane::velocity)
        {
            sel = bandBase;
            for (auto* n : s.selectedClip()->getSequence().getNotes()) if (const float x = beatToX (n->getStartBeat().inBeats()) + 2.0f; x >= band.getX() && x <= band.getRight()) sel.addIfNotAlreadyThere (n);
        }
        else
        {
            ptSel.clear();
            for (int k = 0; k < (int) ptStart.size(); ++k) if (band.contains (beatToX (ptStart[(size_t) k].beat), yOf (ptStart[(size_t) k].v, i))) ptSel.push_back (k);
        }
    }
    else if (mode == velPaint) { paintVelocity (lineA, p, i); lineA = p; }
    else if (mode == velHeights)
    {
        const int by = roundToInt ((valueAt (p, i) - valueAt (downAt, i)) * 127.0f);
        for (int k = 0; k < sel.size() && k < velStart.size(); ++k) sel[k]->setVelocity (jlimit (1, 127, velStart[k] + by), um);
        if (drag != nullptr) s.say ("VELOCITY " + String (drag->getVelocity()));
    }
    else if (mode == pen)
    {
        if (penV < 0) { const double w = 6.0 / pxPerBeat, b = xToBeat (p.x); clearBetween (l, jmin (penBeat, b) - w, jmax (penBeat, b) + w); penBeat = b; }
        else penLane (i, p, false);
    }
    else if (mode == points && ptStart.size() == ptCount && ! ptSel.empty())
    {
        double by = free (e, xToBeat (p.x)) - free (e, grabBeat);
        float up = valueAt (p, i) - valueAt (downAt, i);
        if (e.mods.isCommandDown() || e.mods.isCtrlDown()) { if (! axisSet) { axisSet = true; axisX = std::abs (p.x - downAt.x) >= std::abs (p.y - downAt.y); } if (axisX) up = 0; else by = 0; }
        std::sort (ptSel.begin(), ptSel.end());
        auto in = [this] (int k) { return std::binary_search (ptSel.begin(), ptSel.end(), k); };
        for (int k : ptSel)      /* never past a neighbour that stays */
        {
            const double b = ptStart[(size_t) k].beat;
            by = jmax (by, k == 0 ? jmin (0.0, -b) : in (k - 1) ? by : jmin (0.0, ptStart[(size_t) k - 1].beat + 0.004 - b));
            if (k + 1 < (int) ptStart.size() && ! in (k + 1)) by = jmin (by, jmax (0.0, ptStart[(size_t) k + 1].beat - 0.004 - b));
        }
        auto move1 = [&] (int k) {
            const auto& q = ptStart[(size_t) k]; const float v = jlimit (0.0f, 1.0f, q.v + up);
            if (auto* a = knobOf (l)) a->getCurve().movePoint (*a, k, s.edit->tempoSequence.toTime (te::BeatPosition::fromBeats (jmax (0.0, q.beat + by + songOf()))), a->valueRange.convertFrom0to1 (v), false, um);
            else if (auto* c = s.selectedClip(); c != nullptr && k < ptEvents.size() && c->getSequence().getControllerEvents().contains (ptEvents[k])) { ptEvents[k]->setBeatPosition (te::BeatPosition::fromBeats (q.beat + by), um); ptEvents[k]->setControllerValue (valueOf (l.cc, v), um); } };
        if (by > 0) for (size_t k = ptSel.size(); k-- > 0;) move1 (ptSel[k]); else for (int k : ptSel) move1 (k);
        s.say (laneName (l, knobOf (l)) + "  " + valueText (l, jlimit (0.0f, 1.0f, ptStart[(size_t) ptSel.front()].v + up)));
    }
    repaint();
}

/* the pencil over the bars: every note passed on the way gets the height of the stroke there (several selected: only those) */
void PianoRoll::paintVelocity (Point<float> a, Point<float> b, int lane)
{
    auto* c = s.selectedClip();
    if (c == nullptr) return;
    if (a.x > b.x) std::swap (a, b);
    for (auto* n : c->getSequence().getNotes())
    {
        const float x = beatToX (n->getStartBeat().inBeats()) + 2.0f;
        if (x < a.x - 5.0f || x > b.x + 5.0f || (sel.size() > 1 && ! sel.contains (n))) continue;
        const float f = b.x - a.x < 1.0f ? 1.0f : jlimit (0.0f, 1.0f, (x - a.x) / (b.x - a.x));
        n->setVelocity (jlimit (1, 127, roundToInt (valueAt (a + (b - a) * f, lane) * 127.0f)), &s.edit->getUndoManager());
    }
    s.say ("VELOCITY " + String (jmax (1, roundToInt (valueAt (b, lane) * 127.0f))));
    repaint();
}

/* the pencil in a curve: what lies in the way is replaced by the stroke. A controller has steps, so the way between is filled */
void PianoRoll::penLane (int i, Point<float> p, bool first)
{
    const auto l = lanes[(size_t) i];
    const double b = jmax (0.0, std::round (xToBeat (p.x) / fine) * fine);
    const float v = valueAt (p, i);
    if (first) { clearBetween (l, b, b); putPoint (l, b, v); }
    else
    {
        clearBetween (l, jmin (penBeat, b), jmax (penBeat, b));
        const int n = l.kind == Lane::midi ? jmax (1, roundToInt (std::abs (b - penBeat) / fine)) : 1;
        if (b != penBeat) putPoint (l, penBeat, penV);
        for (int k = 1; k <= n; ++k) if (b != penBeat || k == n) putPoint (l, penBeat + (b - penBeat) * k / n, penV + (v - penV) * (float) k / (float) n);
    }
    penBeat = b; penV = v;
    s.say (laneName (l, knobOf (l)) + "  " + valueText (l, v));
    repaint();
}

/* LINE in a lane: a straight ramp from where it began to where you let go */
void PianoRoll::lineLane (int i, Point<float> a, Point<float> b)
{
    if (! isPositiveAndBelow (i, (int) lanes.size())) return;
    if (a.x > b.x) std::swap (a, b);
    const auto l = lanes[(size_t) i];
    if (l.kind == Lane::velocity) { paintVelocity (a, b, i); return; }
    auto at = [this] (float x) { const double q = xToBeat (x); return jmax (0.0, ModifierKeys::currentModifiers.isShiftDown() ? q : bars::snap (*s.edit, q + songOf(), grid) - songOf()); };
    const double x0 = at (a.x), x1 = at (b.x);
    const float v0 = valueAt (a, i), v1 = valueAt (b, i);
    clearBetween (l, x0, x1);
    putPoint (l, x0, v0);
    if (x1 > x0 + 1.0e-4)
    {
        const int n = l.kind == Lane::midi ? jlimit (1, 2048, roundToInt ((x1 - x0) / fine)) : 1;
        for (int k = 1; k <= n; ++k) putPoint (l, x0 + (x1 - x0) * k / n, v0 + (v1 - v0) * (float) k / (float) n);
    }
    ptSel.clear();
    s.say (laneName (l, knobOf (l)) + "  " + valueText (l, v0) + "  to  " + valueText (l, v1));
}

/* ---------------------------------------------------------------------------- the picture --- */
void PianoRoll::paintLanes (Graphics& g)
{
    using namespace theme;
    auto* c = s.selectedClip();
    auto* t = myTrack();
    const auto sp = span();
    const Colour tc = t != nullptr ? s.colourOf (*t) : GLOW;
    const double here = headHere();
    for (int i = 0; i < (int) lanes.size() && c != nullptr; ++i)
    {
        const auto& l = lanes[(size_t) i];
        auto* a = knobOf (l);
        const auto all = laneRect (i); const auto r = all.withLeft (keyW).toFloat();
        g.setColour (theme::dark (0xff0d0e11)); g.fillRect (all);
        float shown = -1.0f;                 /* the number beside the name */
        {
            Graphics::ScopedSaveState ss (g);
            g.reduceClipRegion (r.toNearestInt());
            bars::lines (*s.edit, sp.home + scrollBeats, sp.home + xToBeat (r.getRight()), pxPerBeat, grid, [&] (double b, int k) {
                if (b >= -1.0e-6 && k < 3) { g.setColour (Colour (k <= 1 ? 0x20ffffff : 0x10ffffff)); g.fillRect (beatToX (b - sp.home), r.getY(), 1.0f, r.getHeight()); } });
            if (l.kind == Lane::velocity)
            {
                const float floor = yOf (0.0f, i);
                for (auto* n : c->getSequence().getNotes())
                {
                    const float x = beatToX (n->getStartBeat().inBeats()), v = (float) n->getVelocity() / 127.0f, y = yOf (v, i);
                    const bool on = sel.contains (n);
                    g.setColour ((on ? Colours::white : n->isMute() ? DIM : GLOW).withAlpha (0.25f + 0.6f * v));
                    g.fillRect (Rectangle<float> (x, y, 4.0f, floor - y));
                    g.fillEllipse (x - 1.5f, y - 3.5f, 7.0f, 7.0f);
                    if (on && shown < 0) shown = v;
                }
            }
            else
            {
                const bool bend = l.kind == Lane::midi && l.cc == MidiEv::pitchWheelType;
                const float base = bend ? yOf (0.5f, i) : r.getBottom();
                if (bend) { g.setColour (Colour (0x30ffffff)); g.fillRect (r.getX(), base, r.getWidth(), 1.0f); }
                const auto pts = pointsOf (l);
                Path p; float x0 = r.getX(), x1 = r.getRight(); bool begun = false;      /* (a path that has only begun still calls itself empty) */
                if (a != nullptr)
                {
                    auto& cv = a->getCurve();
                    for (float x = r.getX(); ; x = jmin (x + 2.0f, r.getRight()))
                    {
                        const float v = a->valueRange.convertTo0to1 (pts.empty() ? a->getCurrentValue() : cv.getValueAt (s.edit->tempoSequence.toTime (te::BeatPosition::fromBeats (jmax (0.0, xToBeat (x) + sp.home))), a->getCurrentValue()));
                        if (! begun) p.startNewSubPath (x, yOf (v, i)); else p.lineTo (x, yOf (v, i));
                        begun = true;
                        if (x >= r.getRight()) break;
                    }
                    shown = a->valueRange.convertTo0to1 (pts.empty() || here < 0 ? a->getCurrentValue() : cv.getValueAt (s.edit->tempoSequence.toTime (te::BeatPosition::fromBeats (jmax (0.0, here + sp.home))), a->getCurrentValue()));
                }
                else if (! pts.empty())      /* a controller stays where it is until the next one comes */
                {
                    x0 = beatToX (pts.front().beat); x1 = jmax (x0, beatToX (sp.to));
                    p.startNewSubPath (x0, yOf (pts.front().v, i));
                    for (size_t k = 1; k < pts.size(); ++k) { const float x = beatToX (pts[k].beat); p.lineTo (x, yOf (pts[k - 1].v, i)); p.lineTo (x, yOf (pts[k].v, i)); }
                    p.lineTo (jmax (x1, p.getCurrentPosition().x), yOf (pts.back().v, i)); x1 = p.getCurrentPosition().x;
                    for (auto& q : pts) if (q.beat <= here) shown = q.v;
                }
                if (! p.isEmpty())
                {
                    const bool live = ! pts.empty();
                    if (live) { Path f (p); f.lineTo (x1, base); f.lineTo (x0, base); f.closeSubPath(); g.setColour (tc.withAlpha (0.20f)); g.fillPath (f); }
                    g.setColour (tc.withAlpha (live ? 0.95f : 0.4f)); g.strokePath (p, PathStrokeType (live ? 1.6f : 1.0f));
                }
                const bool mine = ptLane == i && pts.size() == ptCount;
                float last = -100.0f;
                for (int k = 0; k < (int) pts.size(); ++k)
                {
                    const float x = beatToX (pts[(size_t) k].beat), y = yOf (pts[(size_t) k].v, i);
                    if (x < r.getX() - 6.0f || x > r.getRight() + 6.0f) continue;
                    const bool on = mine && std::find (ptSel.begin(), ptSel.end(), k) != ptSel.end();
                    if (! on && l.kind == Lane::midi && x - last < 7.0f) continue;      /* a drawn stroke: not a wall of squares */
                    last = x;
                    const auto box = Rectangle<float> (6.0f, 6.0f).withCentre ({ x, y });
                    g.setColour (on ? GLOW : Colours::white); g.fillRect (on ? box.expanded (1.0f) : box);
                    g.setColour (theme::dark (0xff0d0e11)); g.drawRect (on ? box.expanded (1.0f) : box, 1.0f);
                }
                if (pts.empty()) print (g, a != nullptr ? "click the line: a point  |  alt or pencil: draw  |  line tool: a ramp" : "alt or pencil: draw  |  line tool: a ramp", r.withTrimmedTop (r.getHeight() > 40.0f ? 6.0f : 0.0f).withHeight (jmin (16.0f, r.getHeight())).withTrimmedLeft (10), Justification::centredLeft, 10.5f, DIM);
            }
            g.setColour (Colour (0x50000000));
            if (const float x = beatToX (sp.to); x < r.getRight()) g.fillRect (r.withLeft (jmax (x, r.getX())));
            if (sp.from > scrollBeats) g.fillRect (r.withRight (jlimit (r.getX(), r.getRight(), beatToX (sp.from))));
            if (here >= 0) { g.setColour (GLOW.interpolatedWith (Colours::white, 0.4f)); g.drawVerticalLine ((int) beatToX (here), r.getY(), r.getBottom()); }
        }
        /* its name, what it says now, and the x */
        const auto head = all.withWidth (keyW - 1).toFloat();
        g.setColour (theme::dark (0xff14161a)); g.fillRect (head);
        g.setColour ((l.kind == Lane::velocity ? GLOW : tc).withAlpha (0.7f)); g.fillRect (head.withWidth (3.0f));
        const bool tall = head.getHeight() >= 42.0f;
        auto text = head.withTrimmedLeft (7.0f).withTrimmedRight (2.0f).reduced (0, 3.0f);
        g.setColour (TEXT); g.setFont (font (9.5f));
        g.drawFittedText (laneName (l, a), text.removeFromTop (tall ? 24.0f : head.getHeight() - 6.0f).toNearestInt(), Justification::topLeft, 2, 0.8f);
        if (tall && shown >= 0) print (g, valueText (l, shown), text.withHeight (13.0f), Justification::centredLeft, 10.0f, DIM);
        if (tall) { Path tri; const auto q = Point<float> (12.0f, head.getBottom() - 9.0f); tri.addTriangle (q.x - 4, q.y - 2, q.x + 4, q.y - 2, q.x, q.y + 3); g.setColour (DIM); g.fillPath (tri); }
        if (lanes.size() > 1) { const auto x = laneShutBtn (i).toFloat().reduced (4.0f, 3.5f); g.setColour (DIM); g.drawLine (x.getX(), x.getY(), x.getRight(), x.getBottom(), 1.4f); g.drawLine (x.getX(), x.getBottom(), x.getRight(), x.getY(), 1.4f); }
        g.setColour (Colour (i == 0 ? 0x38ffffff : 0x22ffffff)); g.fillRect (all.toFloat().withHeight (1.0f));
    }
    const auto add = laneAddBtn().toFloat();
    g.setColour (theme::dark (0xff1d2025)); g.fillRect (add);
    print (g, "+ LANE", add, Justification::centred, 10.0f, (int) lanes.size() < mostLanes ? GLOW : DIM);
}
