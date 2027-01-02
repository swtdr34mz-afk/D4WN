/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
#include "ClipWave.h"
#include "Views.h"
#include "BeatGrid.h"
void laneNoteMenu (PopupMenu&, Session&, int lane);      /* BeatView.cpp */
void allNotesMenu (PopupMenu&, Session&);
#include "InstrumentIcons.h"
#include "TrigStrip.h"
#include "Sodium.h"
#include "../KitPlugin.h"

using namespace theme;
te::Plugin* instrumentOf (te::AudioTrack&);
te::Plugin* soundOf (te::AudioTrack&);

static Array<BeatGrid*>& allGrids() { static Array<BeatGrid*> a; return a; }
static File flickerFile() { return d4wnHome().getChildFile ("beat-flicker.txt"); }
bool& BeatGrid::flickerOn() { static bool on = [] { const String t = flickerFile().loadFileAsString().trim(); return t.isEmpty() ? ! theme::calm() : t != "0"; }(); return on;   /* (CALM LIGHTS: off until asked for) */ }

/* a steady dice: the same window always looks the same */
static uint32 dice (uint32 x) { x ^= x >> 16; x *= 0x7feb352d; x ^= x >> 15; x *= 0x846ca68b; return x ^ (x >> 16); }
static float dice01 (uint32 x) { return (float) (dice (x) & 0xffff) / 65535.0f; }

void BeatGrid::enrol() { allGrids().add (this); }
void BeatGrid::leave() { allGrids().removeFirstMatchingValue (this); }

void BeatGrid::forget()
{
    watched.removeListener (this);
    watched = {};
    rows.clear(); minis.clear(); thumbs.clear(); fresh.clear(); lamps.clear();
    hand = Hand::none;
    scroll = 0; scrollY = 0; px = 0;
    dirty = layerDirty = true;
}

void BeatGrid::fitShown() { for (auto* g : allGrids()) if (g->isShowing()) g->fitSong(); }

/* ------------------------------------------------------------------------------- the song as rows --- */
static bool playsDrums (te::AudioTrack& t)
{
    auto* p = instrumentOf (t);
    if (p == nullptr || dynamic_cast<KitPlugin*> (p) != nullptr) return p != nullptr;
    auto* ext = dynamic_cast<te::ExternalPlugin*> (p);
    return ext != nullptr && (ext->desc.category.containsIgnoreCase ("drum") || icons::lookOf (ext->desc.name, false).kind == icons::drums);
}

static te::StepClip* firstPattern (te::AudioTrack& t)
{
    for (auto* c : t.getClips()) if (auto* sc = dynamic_cast<te::StepClip*> (c)) return sc;
    return nullptr;
}

static String drumNoteName (int n)
{
    switch (n)
    {
        case 35: case 36: return "KICK";   case 37: return "RIM";    case 38: case 40: return "SNARE";  case 39: return "CLAP";
        case 41: case 43: return "LOW TOM"; case 42: return "CH";    case 44: return "PEDAL HH"; case 45: case 47: return "MID TOM";
        case 46: return "OH";  case 48: case 50: return "HI TOM";    case 49: return "CRASH"; case 51: return "RIDE"; case 56: return "COWBELL";
        default: return MidiMessage::getMidiNoteName (n, true, true, 3);
    }
}

/* every note of a clip where it sounds in the song (trimmed and looped clips too): start, length, the note */
template <typename F> static void eachNote (te::MidiClip& mc, F&& f)
{
    const double cs = mc.getStartBeat().inBeats(), len = mc.getLengthInBeats().inBeats(), off = mc.getOffsetInBeats().inBeats();
    const bool loops = mc.isLooping() && mc.getLoopLengthBeats().inBeats() > 0.001;
    const double ls = loops ? mc.getLoopStartBeats().inBeats() : 0.0, ll = loops ? mc.getLoopLengthBeats().inBeats() : 0.0;
    for (double rep = 0; rep < (loops ? len + ll : 0.001); rep += (loops ? ll : 1.0))
        for (auto* n : mc.getSequence().getNotes())
        {
            double b = n->getStartBeat().inBeats();
            if (loops) { if (b < ls || b >= ls + ll) continue; b = b - ls + rep - std::fmod (off, ll); }
            else b -= off;
            const double l = n->getLengthBeats().inBeats();
            if (b + l <= 0 || b >= len) continue;
            f (cs + b, jmin (l, len - b), n);
        }
}

void BeatGrid::ensure()
{
    if (s.edit == nullptr) { rows.clear(); return; }
    if (watched != s.edit->state)
    {
        watched.removeListener (this);
        watched = s.edit->state;
        watched.addListener (this);
        dirty = layerDirty = true;
    }
    if (px <= 0 && getWidth() > headW + 40) px = viewW() / 8.0f;   /* two bars to start with: big windows */
    if (dirty) { buildRows(); dirty = false; syncBars(); }
}

void BeatGrid::buildRows()
{
    rows.clear();
    minis.clear();
    int y = 6;
    auto add = [&] (Row::Kind k, te::AudioTrack* t, int ch, te::AutomatableParameter* a, int h, const String& name)
    {
        if (k != Row::head && folded (*t)) { minis.push_back ({ k, t, ch, a, rows.back().y, rows.back().h, name }); return; }
        rows.push_back ({ k, t, ch, a, y, h, name });
        y += h;
    };
    for (auto* t : s.tracks())
    {
        const auto away = hiddenRows (*t);
        const float mine = heightOf (*t);
        const int stepH = roundToInt (36.0f * rowZoom * mine), tall = roundToInt (84.0f * jmax (0.8f, rowZoom) * mine);
        add (Row::head, t, -1, nullptr, 26, t->getName().toUpperCase());
        bool anyMidi = false, anyAudio = false;
        for (auto* c : t->getClips())
        {
            anyMidi = anyMidi || dynamic_cast<te::MidiClip*> (c) != nullptr;
            anyAudio = anyAudio || dynamic_cast<te::AudioClipBase*> (c) != nullptr;
        }
        if (auto* sc = firstPattern (*t))
            for (int ch = 0; ch < sc->getChannels().size(); ++ch)
            {
                if (away.contains (rowKey (*t, Row::lane, ch))) continue;
                const String n = sc->getChannels()[ch]->name.get();
                add (Row::lane, t, ch, nullptr, stepH, headW >= 190 ? (n.isNotEmpty() ? n : drumName (ch)).toUpperCase() : TrigStrip::shortName (n.isNotEmpty() ? n : drumName (ch)));   /* room for it: the whole name */
            }
        else if (playsDrums (*t))
        {
            std::set<int> used;
            for (auto* c : t->getClips()) if (auto* mc = dynamic_cast<te::MidiClip*> (c)) for (auto* n : mc->getSequence().getNotes()) used.insert (n->getNoteNumber());
            for (int n : { 36, 38, 39, 42, 46 }) used.insert (n);   /* the usual ones always: a drum without notes needs a row to get some */
            for (auto& x : StringArray::fromTokens (t->state.getProperty ("d4wnBeatDrums").toString(), " ", {})) if (x.isNotEmpty()) used.insert (jlimit (0, 127, x.getIntValue()));
            int k = 0;
            for (int n : used) if (! away.contains (rowKey (*t, Row::drumNotes, n)) && k++ < 24) add (Row::drumNotes, t, n, nullptr, stepH, drumNoteName (n));
            anyMidi = false;
        }
        else if (! anyMidi && ! anyAudio && ! Session::isInstrumentTrack (*t)) anyAudio = s.isArmed (*t);      /* room for the take that is coming */
        else if (! anyMidi && ! anyAudio) anyMidi = Session::isInstrumentTrack (*t);   /* an empty synth: a row to look at, not a hole */
        if (anyMidi) add (Row::notes, t, -1, nullptr, tall, {});
        if (anyAudio) add (Row::audio, t, -1, nullptr, roundToInt (64.0f * mine), {});
        /* what has automation, and the knob touched last (none yet: the volume, as in TRACK) */
        const bool autoIsOn = curvesShown (*t) && Session::autoOn (*t);
        auto* touchedOne = autoIsOn ? Session::laneParam (*t) : nullptr;
        if (touchedOne == nullptr && (bool) t->state.getProperty ("d4wnAuto", false))
            if (auto* vp = t->getVolumePlugin()) touchedOne = vp->volParam.get();
        if (curvesShown (*t)) for (auto* p : t->pluginList.getPlugins())
            for (auto* a : p->getAutomatableParameters())
                if (a->getCurve().getNumPoints() > 0 || (a == touchedOne && autoIsOn)) add (Row::curve, t, -1, a, 36, a->getParameterShortName (12).toUpperCase());
        y += 8;
    }
    contentH = y + 48;   /* + TRACK */
    scrollY = jlimit (0, jmax (0, contentH - viewH()), scrollY);
}

const BeatGrid::Row* BeatGrid::rowAt (float y) const
{
    if (y < (float) rulerH) return nullptr;
    for (auto& r : rows) if (y >= (float) yOf (r) && y < (float) (yOf (r) + r.h)) return &r;
    return nullptr;
}

/* every window of a row between two beats, lit or not. Rack rows follow the pattern's own step length; where no
   pattern lies there is nothing here (the paint shows dead windows there) */
std::vector<BeatGrid::Step> BeatGrid::collect (const Row& r, double from, double to) const
{
    std::vector<Step> out;
    if (r.kind == Row::lane)
    {
        for (auto* c : r.t->getClips())
        {
            auto* sc = dynamic_cast<te::StepClip*> (c);
            if (sc == nullptr || r.ch >= sc->getChannels().size()) continue;
            const double cs = sc->getStartBeat().inBeats(), ce = cs + sc->getLengthInBeats().inBeats(), first = Session::patternStart (*sc);
            const bool round = Session::repeats (*sc), marks = round && s.canRepeat (*r.t);   /* a linked machine's song: all of it bright */
            if (ce <= from || cs >= to) continue;
            auto p = sc->getPattern (0);
            const double nl = p.getNoteLength().inBeats();
            const int n = p.getNumNotes();
            if (nl <= 0.001 || n <= 0) continue;
            for (int k = jmax (0, (int) std::ceil ((cs - first) / nl - 1.0e-6), (int) std::floor ((from - first) / nl)); first + k * nl < jmin (ce, to) - 1.0e-6; ++k)
            {
                Step q;
                q.at = first + k * nl; q.len = nl; q.sc = sc; q.st = round ? k % n : k; q.copy = marks && k >= n;
                q.on = q.st < n && p.getNote (r.ch, q.st);
                if (q.on)
                {
                    const int v = p.getVelocity (r.ch, q.st);
                    q.vel = v < 0 ? 1.0f : (float) v / 127.0f;
                    q.chance = p.getProbability (r.ch, q.st);
                    q.gate = (float) p.getGate (r.ch, q.st);
                }
                out.push_back (q);
            }
        }
        return out;
    }
    const double g = 0.25;   /* MIDI drums: 16ths of the song */
    const int k0 = jmax (0, (int) std::floor (from / g + 1.0e-6)), k1 = (int) std::ceil (to / g - 1.0e-6);
    std::map<int, Step> cells;
    for (auto* c : r.t->getClips())
        if (auto* mc = dynamic_cast<te::MidiClip*> (c))
        {
            const double cs = mc->getStartBeat().inBeats(), ce = cs + mc->getLengthInBeats().inBeats();
            for (int k = jmax (k0, (int) std::floor (cs / g + 1.0e-6)); k < k1 && k * g < ce - 1.0e-6; ++k) { auto& q = cells[k]; q.at = k * g; q.len = g; q.mc = mc; }
            eachNote (*mc, [&] (double at, double len, te::MidiNote* n) {
                if (n->getNoteNumber() != r.ch) return;
                auto it = cells.find ((int) std::lround (at / g));   /* played by hand: the nearest window */
                if (it == cells.end()) return;
                auto& q = it->second;
                q.on = true; q.note = n; q.mc = mc; q.vel = (float) n->getVelocity() / 127.0f; q.gate = (float) (len / g);
            });
        }
    for (auto& [k, q] : cells) if (k >= k0) out.push_back (q);
    return out;
}

std::optional<BeatGrid::Step> BeatGrid::stepAt (const Row& r, double beat) const
{
    for (auto& q : collect (r, beat, beat + 1.0e-4)) if (beat >= q.at - 1.0e-9 && beat < q.at + q.len) return q;
    return {};
}

void BeatGrid::setOn (const Row& r, Step& q, bool on)
{
    if (q.on == on) return;
    if (q.sc != nullptr) { if (q.st >= q.sc->getPattern (0).getNumNotes()) s.fitPatterns(); q.sc->getPattern (0).setNote (r.ch, q.st, on); }
    else if (q.mc != nullptr)
    {
        auto* um = &s.edit->getUndoManager();
        if (! on) { if (q.note != nullptr) q.mc->getSequence().removeNote (*q.note, um); q.note = nullptr; }
        else
        {
            double b = q.at - q.mc->getStartBeat().inBeats() + q.mc->getOffsetInBeats().inBeats();
            if (q.mc->isLooping() && q.mc->getLoopLengthBeats().inBeats() > 0.001)
                b = q.mc->getLoopStartBeats().inBeats() + std::fmod (b, q.mc->getLoopLengthBeats().inBeats());
            q.note = q.mc->getSequence().addNote (r.ch, te::BeatPosition::fromBeats (b), te::BeatDuration::fromBeats (q.len), 100, 0, um);
        }
    }
    q.on = on;
    layerDirty = true;
}

void BeatGrid::setVel (const Row& r, const Step& q, float v)
{
    const int m = jlimit (1, 127, roundToInt (v * 127.0f));
    if (q.sc != nullptr) q.sc->getPattern (0).setVelocity (r.ch, q.st, m);
    else if (q.note != nullptr) q.note->setVelocity (m, &s.edit->getUndoManager());
    layerDirty = true;
}

bool BeatGrid::laneOff (const Row& r)
{
    if (r.kind != Row::lane) return false;
    auto* sc = firstPattern (*r.t);
    auto* chan = sc != nullptr ? sc->getChannels()[r.ch] : nullptr;
    return chan != nullptr && chan->state.hasProperty ("d4wnMuteNote");
}

bool BeatGrid::dark (const Row& r) const
{
    if (r.t->isMuted (true)) return true;
    if (s.edit->areAnyTracksSolo() && ! r.t->isSolo (true)) return true;
    return laneOff (r);
}

/* how long a drum rings: the K1T's own DECAY knob, a machine we only know by name gets what such a drum usually does */
float BeatGrid::ring (const Row& r) const
{
    if (r.kind == Row::lane)
        if (auto* k = r.t->pluginList.findFirstPluginOfType<KitPlugin>())
            if (auto* sc = firstPattern (*r.t))
                if (auto* chan = sc->getChannels()[r.ch])
                {
                    const int note = chan->state.hasProperty ("d4wnMuteNote") ? (int) chan->state["d4wnMuteNote"] : chan->noteNumber.get();
                    const float d = k->knob (note, (int) k->flag (note, "machine", 0) != 0 ? kit::MDECAY : kit::DECAY);
                    return 0.07f + 0.9f * d * d + 0.25f * d;
                }
    const auto n = r.name.contains (" ") && ! r.name.contains ("TOM") ? TrigStrip::shortName (r.name) : r.name;
    if (n.contains ("OH") || n.contains ("CRASH") || n.contains ("RIDE")) return 0.5f;
    if (n.contains ("H") && ! n.contains ("HI TOM") && ! n.contains ("PH")) return 0.09f;
    if (n.contains ("KICK") || n.contains ("BD") || n.contains ("TOM")) return 0.32f;
    return 0.18f;
}

double BeatGrid::songEnd() const
{
    double e = 16.0;
    for (auto* t : s.tracks()) for (auto* c : t->getClips()) e = jmax (e, s.edit->tempoSequence.toBeats (c->getPosition().getEnd()).inBeats());
    return e;
}

void BeatGrid::fitSong()
{
    scroll = 0; scrollY = 0;
    px = jlimit (minPx, maxPx, viewW() / (float) songEnd());
    layerDirty = true;
    repaint();
}

/* ------------------------------------------------------------------------------------- the lamps --- */
float BeatGrid::power (const Row& r, uint32 now) const
{
    const bool on = ! dark (r);
    const String key = r.t->itemID.toString() + ":" + String ((int) r.kind) + ":" + String (r.ch) + (r.a != nullptr ? r.a->paramID : String());
    auto it = lamps.find (key);
    if (it == lamps.end()) it = lamps.emplace (key, Lamp { on, 0 }).first;
    auto& l = it->second;
    if (l.on != on) { l.on = on; l.at = now; }
    const float off = 0.25f, t = l.at == 0 ? 1.0f : jlimit (0.0f, 1.0f, (float) (now - l.at) / 520.0f);
    if (t >= 1.0f) return on ? 1.0f : off;
    /* the tubes stutter: more and more often the new state */
    const bool there = dice01 ((uint32) (now / 45) * 31u + (uint32) r.y) < t * 1.15f;
    return there == on ? 1.0f : off;
}

bool BeatGrid::lampsMoving (uint32 now) const
{
    for (auto& [k, l] : lamps) if (l.at != 0 && now - l.at < 600) return true;
    return false;
}

/* a lit window with its light around it, drawn once per size, brightness and look. vel 0..12; look: where the lamp stands */
const Image& BeatGrid::sprite (int w, int h, int vel, int look, bool hot)
{
    const int64 key = ((int64) w << 32) | ((int64) h << 16) | (vel << 8) | (look << 1) | (hot ? 1 : 0);
    if (auto it = sprites.find (key); it != sprites.end()) return it->second;
    if (sprites.size() > 400) sprites.clear();
    const int m = roundToInt (10.0f * layerScale);
    const float v = (float) vel / 12.0f, sc = layerScale;
    Image im (Image::ARGB, w + 2 * m, h + 2 * m, true);
    {   /* the light on the wall */
        Graphics g (im);
        const float a = (hot ? 0.13f : 0.030f + 0.060f * v);
        for (int i = m; i >= 1; --i)
        {
            const float k = 1.0f - (float) i / (float) (m + 1);
            g.setColour (sodium::LIT.withAlpha (a * k * k * 1.6f / jmax (1.0f, sc)));
            g.fillRoundedRectangle (Rectangle<float> ((float) m, (float) m, (float) w, (float) h).expanded ((float) i), (float) i * 0.9f);
        }
    }
    Graphics g (im);
    const Rectangle<int> face (m, m, w, h);
    g.reduceClipRegion (face);
    const float lv = hot ? 1.0f : 0.58f + 0.42f * v;
    const float cx = (float) m + (float) w * (0.30f + 0.13f * (float) look), cy = (float) m + (float) h * (0.62f + 0.06f * (float) (look % 2));
    ColourGradient gr (sodium::HOT.interpolatedWith (Colours::white, hot ? 0.5f : 0.0f).withMultipliedBrightness (lv), cx, cy,
                       sodium::LIT.withMultipliedBrightness (0.42f * lv + (hot ? 0.25f : 0.0f)), cx + (float) jmax (w, h) * 0.95f, cy, true);
    gr.addColour (0.42, sodium::LIT.withMultipliedBrightness (hot ? 1.0f : 0.88f * lv));
    g.setGradientFill (gr);
    g.fillRect (face);
    /* the blind: down as far as the hit is soft; its slats let lines of light through */
    const float down = (float) h * (1.0f - v) * 0.92f, pitch = 4.0f * sc, slat = 2.9f * sc;
    g.setColour (sodium::ROOM.withAlpha (hot ? 0.50f : 0.84f));
    for (float y = 0; y < down; y += pitch) g.fillRect ((float) m, (float) m + y, (float) w, jmin (slat, down - y));
    if (down > 1.0f) { g.setColour (sodium::ROOM.withAlpha (0.9f)); g.fillRect ((float) m, (float) m + down - sc, (float) w, 1.4f * sc); }
    /* the glass bars, and the sill catching light */
    g.setColour (sodium::ROOM.withAlpha (0.30f));
    if (h > 18 * sc) g.fillRect ((float) m, (float) m + (float) h * 0.5f, (float) w, sc);
    g.setColour (Colours::white.withAlpha (0.20f * lv));
    g.fillRect ((float) m, (float) (m + h) - sc, (float) w, sc);
    return sprites[key] = im;
}

Rectangle<float> BeatGrid::windowOf (const Row& r, const Step& q) const
{
    const float x0 = xOf (q.at), x1 = xOf (q.at + q.len), gap = jlimit (0.5f, 3.0f, (x1 - x0) * 0.09f);
    return { x0 + gap * 0.5f, (float) yOf (r) + 2.5f, jmax (0.6f, x1 - x0 - gap), (float) r.h - 5.0f };
}

/* a window without light: still there, you see its glass. The first step of every beat stands out clearly */
void BeatGrid::drawOff (Graphics& g, Rectangle<float> r, bool beat, bool inClip, bool copy)
{
    const float a = ! inClip ? 0.45f : copy ? 0.62f : 1.0f;
    if (r.getWidth() < 6.0f) { g.setColour (sodium::ash ((beat ? 0.30f : 0.12f) * a)); g.fillRect (r); return; }
    const float d = (beat ? 0.290f : 0.105f) + 0.02f * dice01 ((uint32) (roundToInt (r.getX()) * 7 + roundToInt (r.getY()) * 131));
    g.setGradientFill (ColourGradient (sodium::ash (d * 0.70f * a), 0, r.getY(), sodium::ash (d * 1.25f * a), 0, r.getBottom(), false));
    g.fillRect (r);
    g.setColour (sodium::ash ((beat ? 0.42f : 0.17f) * a)); g.drawRect (r, 1.0f);              /* its frame */
    g.setColour (sodium::ash ((beat ? 0.80f : 0.34f) * a)); g.fillRect (r.withTop (r.getBottom() - (beat ? 2.0f : 1.0f)));   /* the sill */
}

void BeatGrid::drawOn (Graphics& g, Rectangle<float> r, const Step& q, bool hot, float alpha)
{
    /* a short step lights a part of its window, a long one reaches into the next */
    const float full = r.getWidth(), lit = jmax (jmin (full, 3.0f), full * jlimit (0.12f, 1.0f, q.gate));
    if (r.getWidth() < 6.0f)
    {
        g.setColour ((hot ? sodium::HOT : sodium::LIT).withAlpha (alpha * (0.45f + 0.55f * q.vel)));
        g.fillRect (r);
        return;
    }
    if (q.gate > 1.02f)
    {
        const float reach = (float) (jmin (8.0f, q.gate) - 1.0f) * (float) (q.len * px);
        auto spill = Rectangle<float> (r.getRight(), r.getY() + r.getHeight() * 0.30f, reach, r.getHeight() * 0.70f);
        g.setGradientFill (ColourGradient (sodium::LIT.withAlpha (0.50f * alpha), spill.getX(), 0, sodium::LIT.withAlpha (0.10f * alpha), spill.getRight(), 0, false));
        g.fillRect (spill);
    }
    auto face = r.withWidth (lit);
    const int w = jmax (1, roundToInt (face.getWidth() * layerScale)), h = jmax (1, roundToInt (face.getHeight() * layerScale));
    const auto& im = sprite (w, h, jlimit (0, 12, roundToInt (q.vel * 12.0f)), (int) (dice ((uint32) roundToInt (q.at * 16.0) * 13u + (uint32) roundToInt (r.getY() + (float) scrollY)) & 3), hot);
    const float m = (float) (im.getWidth() - w) * 0.5f / layerScale;
    g.setOpacity (alpha);
    g.drawImage (im, face.expanded (m), RectanglePlacement::stretchToFit);
    g.setOpacity (1.0f);
}

/* ------------------------------------------------------------------------------ the picture --- */
Rectangle<float> BeatGrid::button (const Row& r, int which) const
{
    if (r.kind != Row::head && r.kind != Row::lane) return {};
    const bool wide = headW >= 190;   /* A M S R, as in TRACK; M and S alone when the names' side is narrow */
    if (which > 1 && (! wide || r.kind != Row::head)) return {};
    if (which == 5) return headW < 212 || soundOf (*r.t) == nullptr ? Rectangle<float>() : Rectangle<float> ((float) headW - 138.0f, (float) yOf (r) + (float) r.h * 0.5f - 9.0f, 22.0f, 18.0f);
    if (which == 4) return headW < 212 || ! s.canRepeat (*r.t) ? Rectangle<float>() : Rectangle<float> ((float) headW - 113.0f, (float) yOf (r) + (float) r.h * 0.5f - 9.0f, 19.0f, 18.0f);
    if (which == 3 && ! s.pro() && Session::isInstrumentTrack (*r.t)) return {};
    const int col = ! wide ? 2 + which : which == 2 ? 0 : which == 3 ? 3 : 1 + which;
    return { (float) headW - 92.0f + (float) col * 21.0f, (float) yOf (r) + (float) r.h * 0.5f - 9.0f, 19.0f, 18.0f };
}

void BeatGrid::drawHead (Graphics& g, const Row& r)
{
    const float y = (float) yOf (r);
    const bool sel = r.t == s.selectedTrack();
    /* every row is a field of its own: the track's head is the brightest, its drums lie under it, set in a little, and
       a line closes each of them - it runs on through the steps, so the eye finds the way from the name to its row */
    {
        const bool head = r.kind == Row::head;
        const bool here = r.isSteps() && r.kind == Row::lane && r.t == s.beatTrack() && r.ch == s.beatLane && sel;
        const float x = head ? 0.0f : 12.0f, w = (float) headW - x, h = (float) r.h;
        g.setColour (here ? sodium::LIT.withAlpha (0.13f) : sodium::ash (head ? 0.13f : 0.055f)); g.fillRect (x, y, w, h);
        g.setColour (s.colourOf (*r.t).withAlpha (sel ? 0.95f : 0.55f)); g.fillRect (x, y, 3.0f, h);   /* whose it is: the track's colour */
        g.setColour (sodium::ash (head ? 0.42f : 0.24f));
        g.fillRect (x, y + h - 1.0f, w, 1.0f);
        if (head) g.fillRect (0.0f, y, (float) headW, 1.0f);
        g.setColour (sodium::ash (head ? 0.30f : 0.13f)); g.fillRect ((float) headW, y + h - 1.0f, (float) (getWidth() - headW), 1.0f);
        g.setColour (sodium::ash (0.42f)); g.fillRect ((float) headW - 2.0f, y, 1.0f, h);                /* names | steps */
    }
    if (r.kind == Row::head)
    {
        /* the arrow: down = open, right = folded up */
        Path tri;
        const float cx = 15.0f, cy = y + (float) r.h * 0.5f;
        if (folded (*r.t)) tri.addTriangle (cx - 4.0f, cy - 6.0f, cx - 4.0f, cy + 6.0f, cx + 5.0f, cy);
        else tri.addTriangle (cx - 6.0f, cy - 4.0f, cx + 6.0f, cy - 4.0f, cx, cy + 5.0f);
        g.setColour (sel ? sodium::LIT : sodium::ash (0.75f)); g.fillPath (tri);
        print (g, r.name, { 27, y, (float) headW - (! button (r, 5).isEmpty() ? 169.0f : ! button (r, 4).isEmpty() ? 146.0f : headW >= 190 ? 125.0f : 81.0f), (float) r.h }, Justification::centredLeft, 13.5f, sel ? sodium::LIT : sodium::ASH);
    }
    else if (r.isSteps())
    {
        const bool lane = r.kind == Row::lane && r.t == s.beatTrack() && r.ch == s.beatLane && sel;
        print (g, r.name, { 27, y, (float) headW - (headW >= 190 ? 104.0f : 81.0f), (float) r.h }, Justification::centredLeft, 12.5f, lane ? sodium::LIT : sodium::ash (0.85f));
    }
    else if (r.kind == Row::curve) print (g, r.name, { 27, y, (float) headW - 33, (float) r.h }, Justification::centredLeft, 10.0f, sodium::ash (0.6f));
    else if (auto* p = r.kind == Row::notes ? instrumentOf (*r.t) : nullptr) print (g, p->getName().toUpperCase(), { 27, y, (float) headW - 33, 22 }, Justification::centredLeft, 10.0f, sodium::ash (0.55f));
    else if (r.kind == Row::audio) print (g, "AUDIO", { 27, y, (float) headW - 33, 22 }, Justification::centredLeft, 10.0f, sodium::ash (0.55f));
    if (auto b = button (r, 5); ! b.isEmpty()) synth (g, b, soundOpen && soundOpen (*r.t), sodium::LIT);
    if (auto b = button (r, 4); ! b.isEmpty())   /* REPEAT: two arrows that chase each other */
    {
        const bool on = s.repeats (*r.t);
        if (on) { g.setColour (sodium::LIT); g.fillRect (b); } else { g.setColour (sodium::ash (0.20f)); g.drawRect (b, 1.0f); }
        g.setColour (on ? sodium::ROOM : sodium::ash (0.5f));
        const auto c = b.getCentre();
        for (float d : { -1.0f, 1.0f })
        {
            const float y2 = c.y + 2.6f * d, tip = c.x - 5.5f * d;
            g.fillRect (Rectangle<float>::leftTopRightBottom (c.x - 4.5f, y2 - 0.7f, c.x + 4.5f, y2 + 0.7f));
            Path a; a.addTriangle (tip, y2, tip + 3.4f * d, y2 - 2.6f, tip + 3.4f * d, y2 + 2.6f); g.fillPath (a);
        }
    }
    for (int k = 0; k < 4; ++k)
    {
        auto b = button (r, k);
        if (b.isEmpty()) continue;
        bool curves = false;
        if (k == 2) { for (auto& x : rows) curves = curves || (x.t == r.t && x.kind == Row::curve); for (auto& x : minis) curves = curves || (x.t == r.t && x.kind == Row::curve); }
        const bool on = k == 0 ? (r.kind == Row::head ? r.t->isMuted (false) : laneOff (r)) : k == 1 ? r.kind == Row::head && r.t->isSolo (false) : k == 2 ? curves : s.isArmed (*r.t);
        if (on) { g.setColour (k == 0 ? sodium::ash (0.75f) : k == 3 ? Colour (0xffff3b30) : sodium::LIT); g.fillRect (b); }
        else { g.setColour (sodium::ash (0.20f)); g.drawRect (b, 1.0f); }
        print (g, String::charToString ("MSAR"[k]), b, Justification::centred, 10.5f, on ? sodium::ROOM : sodium::ash (0.5f));
    }
}

void BeatGrid::drawRuler (Graphics& g)
{
    g.setColour (sodium::ROOM); g.fillRect (0, 0, getWidth(), timeH);
    print (g, "FLICKER", flickerChip(), Justification::centredLeft, 10.5f, flickerOn() ? sodium::LIT : sodium::ash (0.45f));
    Graphics::ScopedSaveState ss (g);
    g.reduceClipRegion (headW, 0, getWidth() - headW, timeH);
    auto& tr = s.edit->getTransport();
    if (const auto lb = loopBar(); lb.getWidth() > 1.0f)
    {
        const bool on = tr.looping.get();
        g.setColour (on ? sodium::LIT.withAlpha (0.55f) : sodium::ash (0.16f)); g.fillRect (lb);
        g.setColour (on ? sodium::HOT : sodium::ash (0.4f)); g.fillRect (lb.withWidth (3.0f)); g.fillRect (lb.withLeft (lb.getRight() - 3.0f));
    }
    int every = 1;
    while (px * 4.0f * (float) every < 44.0f) every *= 2;
    const bool plain = bars::plain (*s.edit);
    bars::Sig last;
    for (auto b = bars::at (*s.edit, jmax (0.0, scroll)); xOf (b.start) < (float) getWidth(); b = bars::next (*s.edit, b))
    {
        const float x = xOf (b.start);
        const bool num = b.index % every == 0, turn = ! plain && (b.index == 0 || b.sig != bars::number (*s.edit, b.index - 1).sig);
        if (num || turn) print (g, String (b.index + 1).paddedLeft ('0', 3), { x + 3, (float) SongBar::thick + 5, 60, 16 }, Justification::centredLeft, 12.5f, sodium::ash (0.9f));
        /* a new time signature: said beside the bar's number */
        if (turn) print (g, b.sig.text(), { x + 30, (float) SongBar::thick + 5, 40, 16 }, Justification::centredLeft, 12.5f, sodium::HOT);
        g.setColour (turn ? sodium::HOT : sodium::ash (num ? 0.55f : 0.25f)); g.fillRect (x, (float) SongBar::thick + 6, 1.0f, 24.0f);
        const double beat = 4.0 / b.sig.den;
        if (px * beat > 14.0) for (int q = 1; q < b.sig.num; ++q) { g.setColour (sodium::ash (0.35f)); g.fillRect (xOf (b.start + q * beat), (float) SongBar::thick + 24, 1.0f, 6.0f); }
    }
    /* the playhead with its grip */
    if (const float x = headPlace(); x >= (float) headW - 0.5f)
    {
        g.setColour (sodium::HOT); g.fillRect (x - 0.75f, (float) SongBar::thick, 1.5f, (float) (timeH - SongBar::thick)); g.fillPath (HeadHand::grip (x, (float) SongBar::thick + 1.0f));
        if (held.on && held.moved && s.edit->getTransport().isPlaying()) { g.setColour (Colours::white); g.fillPath (HeadHand::grip (xOf (held.at), (float) SongBar::thick + 1.0f)); }
    }
}

/* a strong step: where a group of the bar begins (every fourth in 4/4, 2+2+3 in 7/8) */
bool BeatGrid::strong (double beat) const
{
    const auto b = bars::at (*s.edit, beat);
    return b.sig.groupStart (roundToInt ((beat - b.start) * 4.0));
}

/* everything that stands still, drawn once and kept: the frames while playing only add light and move it along */
void BeatGrid::renderLayer (float scale)
{
    if (layerScale != scale) { sprites.clear(); layerScale = scale; }
    const int w = jmax (1, roundToInt ((float) headW * scale)), h = jmax (1, roundToInt ((float) getHeight() * scale));
    if (! layer.isValid() || layer.getWidth() != w || layer.getHeight() != h) layer = Image (Image::RGB, w, h, false);
    Graphics g (layer);
    g.addTransform (AffineTransform::scale (scale));
    g.fillAll (sodium::ROOM);
    /* the names' side: a panel of its own, down to the bottom */
    g.setColour (sodium::ash (0.035f)); g.fillRect (0, rulerH, headW, getHeight() - rulerH);
    g.reduceClipRegion (0, rulerH, headW, getHeight() - rulerH);
    for (auto& r : rows)
        if (const int y = yOf (r); y + r.h >= rulerH && y <= getHeight()) drawHead (g, r);
    reel.stale();
    thumbsLoading = false;
    layerDirty = false;
    ++layersDrawn;
}

/* the picture's left edge is the grid's own (headW), its top the first row's */
void BeatGrid::renderSong (Graphics& g, double left, int width)
{
    const ScopedValueSetter<double> moved (scroll, left);
    g.fillAll (sodium::ROOM);
    g.addTransform (AffineTransform::translation ((float) -headW, (float) -rulerH));
    const double from = jmax (0.0, left - 1.0 - 24.0 / px), to = left + (width + 24) / (double) px;   /* a little of the neighbours: light reaches over */
    for (auto& r : rows)
    {
        const float y = (float) yOf (r);
        if (y + (float) r.h < (float) rulerH || y > (float) getHeight()) continue;
        Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (headW, jmax (rulerH, (int) y - 12), width, r.h + 24);
        if (r.kind == Row::head) { if (isStrip (r) || folded (*r.t)) drawStrip (g, r, from, to); if (folded (*r.t)) drawMini (g, r, from, to); }
        else if (r.isSteps())
        {
            const auto steps = collect (r, from, to);
            /* dead windows where nothing is written yet */
            for (int k = (int) (from * 4.0); k * 0.25 < to; ++k)
            {
                Step q; q.at = k * 0.25;
                if (std::none_of (steps.begin(), steps.end(), [&] (const Step& p) { return q.at < p.at + p.len - 1.0e-6 && q.at + 0.25 > p.at + 1.0e-6; }))
                    drawOff (g, windowOf (r, q), strong (q.at), false);
            }
            for (auto& q : steps) drawOff (g, windowOf (r, q), strong (q.at) && std::fmod (q.at * 4.0 + 1.0e-4, 1.0) < 0.001, true, q.copy);
            for (auto& q : steps)
                if (q.on)
                {
                    auto wr = windowOf (r, q);
                    drawOn (g, wr, q, false, q.copy ? 0.42f : 1.0f);   /* a copy: the light of the one it repeats, seen from afar */
                    if (q.chance < 0.995f && wr.getWidth() > 16.0f)   /* the odds, for when nothing flickers */
                    {
                        auto tag = wr.withTop (wr.getBottom() - 11.0f).withWidth (jmin (wr.getWidth(), 24.0f));
                        g.setColour (sodium::ROOM.withAlpha (0.8f)); g.fillRect (tag);
                        print (g, String (roundToInt (q.chance * 100.0f)), tag, Justification::centred, 9.0f, sodium::HOT);
                    }
                }
        }
        else if (r.kind == Row::notes || r.kind == Row::audio)
        {
            for (auto* c : r.t->getClips())
            {
                const double cs = c->getStartBeat().inBeats(), ce = cs + c->getLengthInBeats().inBeats();
                auto* mc = dynamic_cast<te::MidiClip*> (c);
                auto* ac = dynamic_cast<te::AudioClipBase*> (c);
                if (ce <= from || cs >= to || (r.kind == Row::notes ? mc == nullptr : ac == nullptr)) continue;
                const Rectangle<float> box (xOf (cs) + 1, y + 2, (float) ((ce - cs) * px) - 2, (float) r.h - 4);
                const bool sel = clipHand && s.isClipSelected (c);
                g.setColour (sodium::COLD.withAlpha (c->isMuted() ? 0.03f : 0.09f)); g.fillRect (box);
                g.setColour (sel ? sodium::LIT.withAlpha (0.8f) : sodium::COLD.withAlpha (0.45f)); g.fillRect (box.withHeight (1.0f));
                if (mc != nullptr)
                {
                    int lo = 127, hi = 0;
                    for (auto* n : mc->getSequence().getNotes()) { lo = jmin (lo, n->getNoteNumber()); hi = jmax (hi, n->getNoteNumber()); }
                    if (hi < lo) continue;
                    const float span = (float) jmax (11, hi - lo), nh = jmax (2.0f, (box.getHeight() - 12.0f) / (span + 1.0f) * 0.55f);
                    g.setColour (sodium::ASH.withAlpha (c->isMuted() ? 0.2f : 0.72f));
                    eachNote (*mc, [&] (double at, double len, te::MidiNote* n) {
                        g.fillRect (xOf (at) + 1, box.getBottom() - 8.0f - (float) (n->getNoteNumber() - lo) * (box.getHeight() - 14.0f) / span, jmax (1.5f, (float) (len * px) - 2.0f), nh); });
                }
                else
                {
                    auto* th = &clipwave::of (thumbs[c->itemID], s.engine, *ac, *this); const File file = clipwave::file (s.engine, *ac).getFile();
                    const bool inHand = hands->warpHand.clip == c; const auto as = inHand ? hands->warpNow (*ac) : std::vector<warp::Pin>();
                    thumbsLoading = thumbsLoading || ! th->isFullyLoaded() || (th->getNumSamplesFinished() <= 0 && file.existsAsFile());      /* (nothing read yet counts as loaded, for the engine) */
                    const auto pos = c->getPosition();
                    g.setColour (sodium::ASH.withAlpha (c->isMuted() ? 0.2f : 0.7f));
                    if (const auto* w = th->getNumSamplesFinished() <= 0 ? fresh.of (file) : nullptr)
                        livewave::draw (g, *w, box.reduced (0, 3), box.getX(), pos.getOffset().inSeconds(), pos.getLength().inSeconds(), box.getWidth() / jmax (0.001, pos.getLength().inSeconds()), sodium::ASH.withAlpha (0.7f), sodium::ASH, false);
                    else clipwave::draw (g, *th, *ac, box.reduced (0, 3), Decibels::decibelsToGain (ac->getGainDB()), inHand ? &as : nullptr);
                    if (tool() == Arrange::pull) { lend(); hands->paintPins (g, *ac, box); }
                }
            }
        }
        else if (r.kind == Row::curve)
        {
            auto& cv = r.a->getCurve();
            const float top = y + 5, hh = (float) r.h - 10;
            Path p;
            for (float x = (float) headW - 6.0f; x <= (float) (headW + width) + 6.0f; x += 3.0f)
            {
                const float v = r.a->valueRange.convertTo0to1 (cv.getNumPoints() == 0 ? r.a->getCurrentValue()
                                                                                            : cv.getValueAt (s.edit->tempoSequence.toTime (te::BeatPosition::fromBeats (jmax (0.0, beatAt (x)))), r.a->getCurrentValue()));
                if (x < (float) headW - 5.0f) p.startNewSubPath (x, top + hh * (1 - v)); else p.lineTo (x, top + hh * (1 - v));
            }
            g.setColour (sodium::ASH.withAlpha (0.6f));
            g.strokePath (p, PathStrokeType (1.2f));
            for (int i = 0; i < cv.getNumPoints(); ++i)
            {
                const float x = xOf (s.edit->tempoSequence.toBeats (cv.getPointTime (i)).inBeats()), v = r.a->valueRange.convertTo0to1 (cv.getPointValue (i));
                g.setColour (sodium::LIT); g.fillRect (Rectangle<float> (5, 5).withCentre ({ x, top + hh * (1 - v) }));
            }
        }
    }
}

/* a folded track: every drum a thin line of lit marks, notes and audio as the clips they lie in */
void BeatGrid::drawMini (Graphics& g, const Row& head, double from, double to)
{
    int n = 0, k = 0;
    for (auto& m : minis) if (m.t == head.t && m.isSteps()) ++n;
    const float y = (float) yOf (head) + 3.0f, h = (float) head.h - 6.0f;
    const bool off = head.t->isMuted (true) || (s.edit->areAnyTracksSolo() && ! head.t->isSolo (true));
    g.setColour (sodium::ash (0.05f)); g.fillRect ((float) headW, y, (float) jmax (400, getWidth() - headW), h);
    for (auto& m : minis)
    {
        if (m.t != head.t) continue;
        if (m.isSteps())
        {
            const float lh = h / (float) jmax (1, n), ly = y + lh * (float) k++;
            const float a = off || laneOff (m) ? 0.2f : 1.0f;
            for (auto& q : collect (m, from, to))
                if (q.on) { g.setColour (sodium::LIT.withAlpha (a * (0.4f + 0.6f * q.vel))); g.fillRect (xOf (q.at) + 1.0f, ly, jmax (1.5f, (float) (q.len * px) - 3.0f), jmax (1.0f, lh - 0.8f)); }
        }
        else if (m.kind == Row::notes || m.kind == Row::audio)
            for (auto* c : m.t->getClips())
            {
                const double cs = c->getStartBeat().inBeats(), ce = cs + c->getLengthInBeats().inBeats();
                if (ce <= from || cs >= to) continue;
                g.setColour (sodium::COLD.withAlpha (off ? 0.12f : 0.35f)); g.fillRect (xOf (cs) + 1.0f, y + h * 0.3f, (float) ((ce - cs) * px) - 2.0f, h * 0.4f);
            }
    }
}

void BeatGrid::setFolded (te::AudioTrack* one, bool on)
{
    for (auto* t : s.tracks())
        if (one == nullptr || t == one) { if (on) t->state.setProperty ("d4wnBeatFold", true, nullptr); else t->state.removeProperty ("d4wnBeatFold", nullptr); }
    dirty = layerDirty = true;
    repaint();
}

void BeatGrid::paint (Graphics& g)
{
    ensure();
    if (s.edit == nullptr) { g.fillAll (sodium::ROOM); return; }
    const float scale = jlimit (1.0f, 3.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
    const auto began = Time::getMillisecondCounterHiRes();
    scroll = Reel::onPixel (scroll, px, scale);
    if (layerDirty || ! layer.isValid() || scale != layerScale || shape() != layerShape || layer.getWidth() != jmax (1, roundToInt ((float) headW * scale))) { renderLayer (scale); layerShape = shape(); }
    const bool playing = s.edit->getTransport().isPlaying();
    g.setColour (sodium::ROOM); g.fillRect (headW, 0, getWidth() - headW, rulerH);
    g.drawImage (layer, getLocalBounds().withWidth (headW).toFloat(), RectanglePlacement::stretchToFit);
    reel.draw (g, gridArea(), scroll, px, scale, shape(), playing, OpenGLContext::getContextAttachedTo (*getTopLevelComponent()) != nullptr,
               [this] (Graphics& ig, double left, int width) { renderSong (ig, left, width); });
    drawNames (g);
    lend();
    drawRuler (g);
    drawLanes (g);

    const uint32 now = Time::getMillisecondCounter();
    const double ph = playBeat(), bps = jmax (0.5, s.bpm() / 60.0);
    const float phx = headPlace();
    drawHands (g);
    Graphics::ScopedSaveState ss (g);
    g.reduceClipRegion (gridArea());
    for (auto& r : rows)   /* the rows without power, before the light: it runs over them too */
        if (const float lvl = r.kind == Row::head ? 1.0f : power (r, now); lvl < 1.0f)
        {
            g.setColour (sodium::ROOM.withAlpha (1.0f - lvl));
            g.fillRect ((float) headW, (float) yOf (r) - 1.0f, (float) (getWidth() - headW), (float) r.h + 2.0f);
        }
    /* the playhead's searchlight in the smog: it drags its light behind it */
    if (phx > (float) headW - 2.0f && phx < (float) getWidth() + 130.0f)
    {
        const float len = playing ? 130.0f : 28.0f;
        glow::trail (g, phx, gridArea(), len, playing ? 0.36f : 0.14f, sodium::LIT);
    }
    for (auto& r : rows)
    {
        const float y = (float) yOf (r), lvl = power (r, now);
        if (y + (float) r.h < (float) rulerH || y > (float) getHeight() || r.kind == Row::head) continue;
        if (lvl < 0.5f) continue;   /* no power: nothing flares */
        if (! playing) continue;
        if (r.isSteps())
        {
            const double tau = (double) ring (r), back = tau * 4.0 * bps;
            for (auto& q : collect (r, jmax (0.0, ph - back), ph + 2.0e-3))
                if (q.on && q.at <= ph + 1.0e-3) drawOn (g, windowOf (r, q), q, true, (float) std::exp (-jmax (0.0, ph - q.at) / bps / tau) * (0.55f + 0.45f * q.vel));
            if (flickerOn())
                for (auto& q : collect (r, jmax (0.0, scroll), beatAt ((float) getWidth())))
                    if (q.on && q.chance < 0.995f)
                    {
                        /* the rarer it plays, the more tired its lamp */
                        const uint32 seed = (uint32) roundToInt (q.at * 16.0) * 977u + (uint32) r.y;
                        const float d = dice01 (seed + (now / 90) * 13u);
                        if (d > 0.35f + 0.65f * q.chance) { g.setColour (sodium::ROOM.withAlpha (0.65f)); g.fillRect (windowOf (r, q)); }
                    }
        }
        else if (r.kind == Row::notes)
            for (auto* c : r.t->getClips())
                if (auto* mc = dynamic_cast<te::MidiClip*> (c); mc != nullptr && ! c->isMuted())
                {
                    const double cs = c->getStartBeat().inBeats();
                    if (ph < cs || ph >= cs + c->getLengthInBeats().inBeats()) continue;
                    int lo = 127, hi = 0;
                    for (auto* n : mc->getSequence().getNotes()) { lo = jmin (lo, n->getNoteNumber()); hi = jmax (hi, n->getNoteNumber()); }
                    const float bh = (float) r.h - 4, span = (float) jmax (11, hi - lo), nh = jmax (2.0f, (bh - 12.0f) / (span + 1.0f) * 0.55f);
                    eachNote (*mc, [&] (double at, double len, te::MidiNote* n) {
                        if (at > ph || at + len <= ph) return;
                        Rectangle<float> b (xOf (at) + 1, y + 2 + bh - 8.0f - (float) (n->getNoteNumber() - lo) * (bh - 14.0f) / span, jmax (1.5f, (float) (len * px) - 2.0f), nh);
                        g.setColour (sodium::LIT.withAlpha (0.18f)); g.fillRect (b.expanded (2.0f));
                        g.setColour (sodium::HOT); g.fillRect (b);
                    });
                }
    }
    /* what is being recorded: its wave, as in TRACK */
    if (auto& tr = s.edit->getTransport(); tr.isRecording())
        for (auto& r : rows)
            if (r.kind == Row::audio)
                if (const auto take = livewave::of (*s.edit, r.t->itemID))
                {
                    fresh.keep (take);
                    const auto lr = tr.getLoopRange(); auto& ts = s.edit->tempoSequence;
                    for (auto& p : livewave::parts (take.from, take.wave->seconds(), tr.looping.get(), lr.getStart().inSeconds(), lr.getEnd().inSeconds(), take.wave->lead(), ts.toTime (te::BeatPosition::fromBeats (jmax (0.0, ph))).inSeconds()))
                    {
                        const float x0 = xOf (ts.toBeats (te::TimePosition::fromSeconds (p.song)).inBeats()), x1 = xOf (ts.toBeats (te::TimePosition::fromSeconds (p.song + p.len)).inBeats());
                        const Rectangle<float> box (x0, (float) yOf (r) + 2, x1 - x0, (float) r.h - 4);
                        if (box.getWidth() < 0.5f) continue;
                        g.setColour (sodium::ROOM.withAlpha (p.old ? 0.6f : 0.9f)); g.fillRect (box);
                        g.setColour (sodium::LIT.withAlpha (p.old ? 0.05f : 0.12f)); g.fillRect (box);
                        g.setColour (sodium::LIT.withAlpha (p.old ? 0.3f : 0.9f)); g.fillRect (box.withHeight (1.0f));
                        livewave::draw (g, *take.wave, box.reduced (0, 3), x0, p.at, p.len, (x1 - x0) / p.len, sodium::LIT.withAlpha (p.old ? 0.35f : 0.85f), sodium::HOT, ! p.old);
                    }
                }
    g.setColour (sodium::HOT); g.fillRect (phx - 0.75f, (float) rulerH, 1.5f, (float) (getHeight() - rulerH));
    if (held.on && held.moved && playing) { g.setColour (Colours::white.withAlpha (0.8f)); g.fillRect (xOf (held.at) - 0.5f, (float) rulerH, 1.0f, (float) (getHeight() - rulerH)); }
    if (rows.empty())
        print (g, "Nobody home yet.\nClick here for a drum rack, or drag an instrument in from the right.", gridArea().toFloat().reduced (40), Justification::centred, 16.0f, sodium::ash (0.7f), 3);
    screen.painted (Time::getMillisecondCounterHiRes() - began);
}

void BeatGrid::resized()
{
    const int k = SongBar::thick;
    hBar.setBounds (headW, 0, jmax (0, getWidth() - headW - k), k);
    vBar.setBounds (getWidth() - k, rulerH, k, jmax (0, getHeight() - rulerH));
    px = px > 0 && getWidth() > headW + 40 ? px : 0; dirty = layerDirty = true;
    syncBars();
}

/* ------------------------------------------------------------------------- TRACK's hands in BEAT --- */
void BeatGrid::setupBars()
{
    for (auto* b : { &hBar, &vBar }) { addAndMakeVisible (b); b->tint = sodium::LIT; }
    hBar.setTooltip ("Drag: left / right through the song  |  drag an end: zoom  |  double-click: the whole song  |  click beside it: a page further");
    vBar.setTooltip ("Drag: up / down through the rows  |  shift+G / shift+H: lower or higher rows");
    auto moved = [this] { layerDirty = true; repaint(); syncBars(); };
    hBar.onScroll = [this] (double b) { scroll = jmax (0.0, b); repaint(); syncBars(); };
    hBar.onZoom = [this, moved] (double b, double len) { px = jlimit (minPx, maxPx, viewW() / (float) jmax (0.01, len)); scroll = jmax (0.0, b); moved(); };
    hBar.onFit = [this] { fitSong(); syncBars(); };
    vBar.onScroll = [this, moved] (double y) { scrollY = (int) y; moved(); };
}

void BeatGrid::syncBars()
{
    const bool there = s.edit != nullptr && px > 0 && ! rows.empty();
    hBar.setVisible (there); vBar.setVisible (there);
    if (! there) return;
    if (const int y = jlimit (0, jmax (0, contentH - viewH()), scrollY); y != scrollY) { scrollY = y; layerDirty = true; repaint(); }
    const double seen = viewW() / px;
    hBar.set (jmax (songEnd() + 64.0, 128.0, scroll + seen), scroll, seen);   /* room after the last clip to go on, as in TRACK */
    vBar.set (jmax (contentH, viewH()), scrollY, viewH());
}

Rectangle<float> BeatGrid::loopBar() const
{
    const auto lr = s.edit->getTransport().getLoopRange();
    const float x0 = xOf (s.edit->tempoSequence.toBeats (lr.getStart()).inBeats()), x1 = xOf (s.edit->tempoSequence.toBeats (lr.getEnd()).inBeats());
    return { x0, (float) timeH - 11.0f, jmax (0.0f, x1 - x0), 9.0f };
}

/* down zooms in, up zooms out, left / right pulls the song along; ctrl: a new loop; the loop by its edges or whole */
void BeatGrid::dragRuler (const MouseEvent& e)
{
    if (e.getDistanceFromDragStart() < 3) return;
    auto& tr = s.edit->getTransport();
    auto setLoop = [&] (double a, double b) {
        tr.setLoopRange ({ s.edit->tempoSequence.toTime (te::BeatPosition::fromBeats (jmax (0.0, a))), s.edit->tempoSequence.toTime (te::BeatPosition::fromBeats (b)) });
        tr.looping = true; };
    if (hand == Hand::loop && loopGrab == 3 && std::abs (e.getDistanceFromDragStartY()) > std::abs (e.getDistanceFromDragStartX())) hand = Hand::ruler;
    else if (hand == Hand::loop && loopGrab == 3) loopGrab = 4;   /* it moves now, whatever the hand does next */
    if (hand == Hand::ruler)
    {
        px = jlimit (minPx, maxPx, zoomPx * std::exp ((float) e.getDistanceFromDragStartY() * 0.012f));
        scroll = jmax (0.0, rulerDown - (double) ((e.position.x - (float) headW) / px));
        layerDirty = true;
    }
    else if (hand == Hand::loop)
    {
        const auto [a, b] = s.dragLoop (loopGrab, loopA, loopB, beatAt (e.position.x) - rulerDown);
        setLoop (a, b);
    }
    else
    {
        const double g = s.snapOn() ? jmax (1.0, s.gridBeats()) : 0.25;
        double a = bars::snap (*s.edit, rulerDown, g), b = bars::snap (*s.edit, beatAt (e.position.x), g);
        if (b < a) std::swap (a, b);
        if (b - a > 0.24) setLoop (a, b);
    }
    syncBars(); repaint();
}

void BeatGrid::setHeadW (int w)
{
    w = jlimit (minHead, jmin ((int) maxHead, jmax ((int) minHead, getWidth() / 2)), w);
    if (w == headW) return;
    headW = w;
    s.setUiSetting ("beatHead", w);
    resized(); repaint();
}

/* the rows higher or lower; the one at y stays where it is */
void BeatGrid::setRowZoom (float z, float y)
{
    z = jlimit (0.6f, 4.0f, z);
    ensure();
    int i = 0;
    for (int k = 0; k < (int) rows.size(); ++k) if ((float) yOf (rows[(size_t) k]) <= y) i = k;
    const int was = rows.empty() ? 0 : yOf (rows[(size_t) i]);
    rowZoom = z;
    s.setUiSetting ("beatRow", roundToInt (z * 100.0f));
    buildRows();
    if (! rows.empty()) scrollY = jlimit (0, jmax (0, contentH - viewH()), scrollY + yOf (rows[(size_t) i]) - was);
    layerDirty = true; repaint();
}

void BeatGrid::zoomAt (float x, float factor)
{
    held.stop();
    const double at = beatAt (x);
    px = jlimit (minPx, maxPx, px * factor);
    scroll = jmax (0.0, at - (x - (float) headW) / px);
    layerDirty = true; repaint();
}

/* one picture while the song plays, right when the screen wants the next one */
void BeatGrid::glideHead (bool atOnce)
{
    const bool ghost = held.moved && clock.playing;
    if (held.glide (ghost ? held.at : playBeat(), ghost || ! clock.playing || s.follow(), (float) headW, minPx, maxPx, px, scroll, atOnce)) { syncBars(); repaint(); }
}

void BeatGrid::frame (double dt)
{
    if (! isShowing()) held.stop();
    if (held.zooming() && isShowing() && s.edit != nullptr && ! s.edit->getTransport().isPlaying()) { glideHead(); return; }
    if (! isShowing() || s.edit == nullptr || px <= 0 || ! s.edit->getTransport().isPlaying()) return;
    clock.tick (s, dt);
    if (s.follow())
    {
        auto& tr = s.edit->getTransport();
        const auto lr = tr.getLoopRange();
        auto& ts = s.edit->tempoSequence;
        scroll = follower.tick (ScreenBeat::now(), dt, scroll, px, std::round (viewW() * 0.5f) * 2.0, clock.beat, clock.jumped, hand != Hand::none || hBar.isMouseButtonDown(),
                                tr.looping.get(), ts.toBeats (lr.getStart()).inBeats(), ts.toBeats (lr.getEnd()).inBeats());
    }
    else follower.rest();
    if (held.zooming()) glideHead();
    repaint();
}

void BeatGrid::timerCallback()
{
    if (! isShowing() || s.edit == nullptr) return;
    if (dirty) { s.fitPatterns(); ensure(); }
    syncBars();
    const uint32 now = Time::getMillisecondCounter();
    const bool playing = s.edit->getTransport().isPlaying();
    const double b = s.beatsNow();
    if (playing) screen.backup();
    else if (clock.playing) { clock.playing = false; follower.rest(); }
    {   /* the loop is no part of the song's data that tells us when it changes */
        auto& tr = s.edit->getTransport();
        const auto lr = tr.getLoopRange();
        const int now2 = roundToInt (lr.getStart().inSeconds() * 1000.0) * 31 + roundToInt (lr.getEnd().inSeconds() * 1000.0) * 7 + (tr.looping.get() ? 1 : 0);
        if (now2 != seenLoop) { seenLoop = now2; repaint(); }
    }
    {   /* a lane still empty shows where its knob stands */
        float sum = 0;
        for (auto& r : rows) if (r.kind == Row::curve && r.a->getCurve().getNumPoints() == 0) sum += r.a->getCurrentValue() + 1.0f;
        if (sum != seenKnobs) { seenKnobs = sum; layerDirty = true; }
    }
    if (thumbsLoading) layerDirty = true;
    if (playing != wasPlaying || (! playing && b != shownBeat) || layerDirty || dirty || lampsMoving (now)) repaint();
    shownBeat = b; wasPlaying = playing;
}

/* ------------------------------------------------------------------------------------ the hand --- */
String BeatGrid::getTooltip()
{
    ensure();       /* (the help line asks by itself, also right after a track went and before the next picture: the robot) */
    const auto p = getMouseXYRelative().toFloat();
    if (flickerChip().contains (p)) return "FLICKER: steps with a chance below 100 % flicker while the song plays";
    if (onHeadEdge (p)) return "Drag: more or less room for the names";
    if (handsTip.isNotEmpty()) return handsTip;
    if (onPlayhead (p)) return HeadHand::tip;
    if (p.y < (float) timeH) return s.edit != nullptr && p.x >= (float) headW && loopBar().expanded (0, 1).contains (p) ? "The loop: drag its ends or its middle, a click switches it on / off  |  right-click: more"
                                                    : "Click: the playhead goes there  |  drag down / up: zoom in / out, left / right: move the song  |  ctrl + drag: a new loop  |  right-click: more";
    for (auto& r : rows)
    {
        if (p.y < (float) yOf (r) || p.y >= (float) (yOf (r) + r.h)) continue;
        if (button (r, 5).contains (p)) return "Its instrument: click opens the panel below, once more closes it";
        if (button (r, 0).contains (p)) return "MUTE: the lights go out";
        if (button (r, 1).contains (p)) return r.kind == Row::head ? "SOLO: everyone else sits in the dark" : "SOLO this drum in its rack";
        if (button (r, 2).contains (p)) return "A: this track's automation, shown or hidden. While it is on, turn any knob: its lane shows up  |  right-click the name: pick a knob";
        if (button (r, 4).contains (p)) return s.repeats (*r.t) ? "REPEAT is on: the pattern runs round and round, a step counts for every round (the copies are darker). Click: every bar gets its own steps"
                                                                : "REPEAT is off: a step counts for its own bar only. Click: the first bars run round and round";
        if (button (r, 3).contains (p)) return "R: record - this track records when you press REC";
        if (p.x < (float) headW) return r.isSteps() ? "Click: hear it  |  right-click: POPULATE - fill it on every 1/4, 1/8 ...  |  clear, shift" : onArrow (r, p) ? "Click: fold the track in or out  |  shift + click: every track" : r.kind == Row::head ? "Click: select the track, an open synth below becomes its own  |  drag up / down: move the track  |  right-click: more" : "Click: select the track  |  right-click: automation";
        if (r.isSteps()) return "Click: on / off  |  drag sideways: paint  |  drag up / down: velocity (the blind)  |  right-click: populate, chance, length";
        if (r.kind == Row::notes) return "Double-click: the notes in the key editor";
        if (r.kind == Row::curve) return "Click: a point  |  drag it: move  |  right-click it: delete";
    }
    return {};
}

void BeatGrid::showVel (const Row& r, const Step& q, float v)
{
    s.say (r.name + "  STEP " + String ((q.sc != nullptr ? q.st : stepInBar (q.at)) + 1) + "  VELOCITY " + String (roundToInt (v * 127.0f)));
}

void BeatGrid::switchFlicker()
{
    flickerOn() = ! flickerOn();
    flickerFile().getParentDirectory().createDirectory(); flickerFile().replaceWithText (flickerOn() ? "1" : "0");
    repaint();
}

/* on the playhead's grip in the ruler (further down the steps want the mouse) */
bool BeatGrid::onPlayhead (Point<float> p) const
{
    if (s.edit == nullptr || p.x < (float) headW || p.y >= (float) timeH || std::abs (p.x - headPlace()) > 6.0f || s.edit->getTransport().isRecording() || s.countingIn()) return false;
    const auto lb = loopBar();
    return ! (lb.getWidth() > 2 && lb.expanded (0, 1).contains (p) && (p.x < lb.getX() + 7 || p.x > lb.getRight() - 7));
}

void BeatGrid::rulerDownAt (const MouseEvent& e)
{
    const auto p = e.position;
    if (e.mods.isPopupMenu()) { if (onRulerMenu) onRulerMenu (jmax (0.0, beatAt (p.x))); return; }
    if (! e.mods.isCommandDown() && ! e.mods.isCtrlDown() && ! e.mods.isAltDown() && ! held.on && onPlayhead (p)) { hand = Hand::play; held.grab (p); return; }
    held.drop();
    rulerDown = beatAt (p.x); zoomPx = px;
    if (const auto lb = loopBar(); lb.getWidth() > 2 && lb.expanded (0, 1).contains (p))
    {
        const auto lr = s.edit->getTransport().getLoopRange();
        loopGrab = p.x < lb.getX() + 7 ? 1 : p.x > lb.getRight() - 7 ? 2 : 3;
        loopA = s.edit->tempoSequence.toBeats (lr.getStart()).inBeats(); loopB = s.edit->tempoSequence.toBeats (lr.getEnd()).inBeats();
        hand = Hand::loop;
        return;
    }
    hand = e.mods.isCommandDown() || e.mods.isCtrlDown() || e.mods.isAltDown() ? Hand::newLoop : Hand::ruler;
    s.edit->getTransport().setPosition (s.edit->tempoSequence.toTime (te::BeatPosition::fromBeats (jmax (0.0, s.snapBeat (jmax (0.0, rulerDown))))));
    repaint();
    return;
}

/* the steps and the curves; clips, tools and names: BeatHands.cpp */
void BeatGrid::stepDown (const MouseEvent& e, const Row& r, int index)
{
    const auto p = e.position;
    const double beat = jmax (0.0, beatAt (p.x));
    if (r.isSteps())
    {
        auto q = stepAt (r, beat);
        if (! q)
        {
            /* a dead window: the pattern moves in up to this bar (never over the next one) */
            if (e.mods.isPopupMenu()) return;
            const auto bar = bars::at (*s.edit, beat);
            const double barEnd = bar.end();
            if (r.kind == Row::lane)
            {
                te::Clip* last = nullptr; bool after = false;
                for (auto* c : r.t->getClips())
                    if (dynamic_cast<te::StepClip*> (c) != nullptr)
                    {
                        if (c->getStartBeat().inBeats() <= beat) { if (last == nullptr || c->getStartBeat() > last->getStartBeat()) last = c; }
                        else if (c->getStartBeat().inBeats() < barEnd) after = true;
                    }
                if (last == nullptr || after)
                {
                    if (s.addPattern (*r.t, bar.start, bar.len()) != nullptr) { ensure(); if (auto n = stepAt (r, beat)) setOn (r, *n, true); s.say ("A new pattern in bar " + String (bar.index + 1)); }
                    dirty = layerDirty = true;
                    return;
                }
                last->setEnd (s.edit->tempoSequence.toTime (te::BeatPosition::fromBeats (barEnd)), true);
                s.say ("The pattern plays on to bar " + String (bar.index + 1));
            }
            else
            {
                bool there = false;
                for (auto* c : r.t->getClips()) there = there || (c->getStartBeat().inBeats() < barEnd && c->getStartBeat().inBeats() + c->getLengthInBeats().inBeats() > bar.start);
                if (there) return;
                s.addClip (*r.t, te::BeatPosition::fromBeats (bar.start), te::BeatDuration::fromBeats (bar.len()));
                if (auto n = stepAt (r, beat)) setOn (r, *n, true);
            }
            dirty = layerDirty = true;
            s.changed();
            return;
        }
        if (e.mods.isPopupMenu()) { stepMenu (r, *q); return; }
        if (const int t = tool(); t != 1)   /* the pencil paints steps on, the eraser off */
        {
            wasOn = false; paintOn = t == 8;
            setOn (r, *q, paintOn);
            hand = Hand::paint; handBeat = beat; handRow = index; lastX = p.x;
            repaint();
            return;
        }
        wasOn = q->on;
        paintOn = ! q->on;
        if (! wasOn) { setOn (r, *q, true); q = stepAt (r, beat); }   /* lights at once; a lit one waits: the hand may only want the blind */
        handVel = q ? q->vel : 1.0f;
        hand = Hand::pending; handBeat = beat; handRow = index; lastX = p.x;
        repaint();
        return;
    }
    if (r.kind == Row::curve)
    {
        auto& cv = r.a->getCurve();
        auto* um = &s.edit->getUndoManager();
        const float top = (float) yOf (r) + 5, hh = (float) r.h - 10;
        int near = -1;
        for (int i = 0; i < cv.getNumPoints(); ++i)
            if (std::abs (xOf (s.edit->tempoSequence.toBeats (cv.getPointTime (i)).inBeats()) - p.x) < 7.0f) near = i;
        if (e.mods.isPopupMenu()) { if (near >= 0) cv.removePoint (near, um); dirty = layerDirty = true; repaint(); return; }
        const float v = r.a->valueRange.convertFrom0to1 (jlimit (0.0f, 1.0f, 1.0f - (p.y - top) / hh));
        handPoint = near >= 0 ? near : cv.addPoint (s.edit->tempoSequence.toTime (te::BeatPosition::fromBeats (s.snapBeat (beat))), v, 0.0f, um);
        hand = Hand::point; handRow = index; layerDirty = true; repaint();
        return;
    }
    for (auto* c : r.t->getClips())
        if (c->getStartBeat().inBeats() <= beat && c->getStartBeat().inBeats() + c->getLengthInBeats().inBeats() > beat)
        {
            if (auto* mc = dynamic_cast<te::MidiClip*> (c)) s.selectClip (mc);
            else s.selectOnly (c);
            clipHand = true;
            layerDirty = true; repaint();
            return;
        }
}

void BeatGrid::stepDrag (const MouseEvent& e)
{
    if (s.edit == nullptr) return;
    const auto p = e.position;
    if (hand == Hand::head) { setHeadW (roundToInt (p.x)); return; }
    if (hand == Hand::play)
    {
        const bool first = ! held.used(), zoomed = held.zooming();
        if (! held.feel (p, held.moved && clock.playing ? xOf (held.at) : headPlace(), px)) return;
        if (first) beginDragAutoRepeat (16);
        if (held.zooming())
        {
            if (! zoomed) { auto m = e.source; m.enableUnboundedMouseMovement (true, true); }
            glideHead();
            return;
        }
        held.drag (s, p.x, e.mods.isShiftDown(), (float) headW, viewW(), px, scroll);
        layerDirty = true; syncBars(); repaint();
        return;
    }
    if (hand == Hand::ruler || hand == Hand::loop || hand == Hand::newLoop) { dragRuler (e); return; }
    ensure();
    if (! isPositiveAndBelow (handRow, (int) rows.size())) return;
    const Row r = rows[(size_t) handRow];
    if (hand == Hand::point && r.kind == Row::curve)
    {
        const float top = (float) yOf (r) + 5, hh = (float) r.h - 10;
        const float v = r.a->valueRange.convertFrom0to1 (jlimit (0.0f, 1.0f, 1.0f - (p.y - top) / hh));
        handPoint = r.a->getCurve().movePoint (*r.a, handPoint, s.edit->tempoSequence.toTime (te::BeatPosition::fromBeats (jmax (0.0, s.snapBeat (jmax (0.0, beatAt (p.x)))))), v, false, &s.edit->getUndoManager());
        s.say (r.name + "  " + r.a->valueToString (v));
        layerDirty = true; repaint();
        return;
    }
    if (! r.isSteps()) return;
    if (hand == Hand::pending)
    {
        const int dx = std::abs (e.getDistanceFromDragStartX()), dy = std::abs (e.getDistanceFromDragStartY());
        if (jmax (dx, dy) < 5) return;
        hand = dy > dx ? Hand::vel : Hand::paint;
        if (hand == Hand::paint && wasOn) if (auto q = stepAt (r, handBeat)) setOn (r, *q, false);   /* the first one goes out too */
    }
    if (hand == Hand::vel)
    {
        const float v = jlimit (0.01f, 1.0f, handVel - (float) e.getDistanceFromDragStartY() / (e.mods.isShiftDown() ? 400.0f : 110.0f));
        if (auto q = stepAt (r, handBeat)) { setVel (r, *q, v); showVel (r, *q, v); }
    }
    else if (hand == Hand::paint)
    {
        /* every window the hand went over, however fast */
        const int n = jmax (1, (int) (std::abs (p.x - lastX) / 4.0f));
        for (int k = 0; k <= n; ++k)
            if (auto q = stepAt (r, jmax (0.0, beatAt (lastX + (p.x - lastX) * (float) k / (float) n)))) setOn (r, *q, paintOn);
        lastX = p.x;
    }
    repaint();
}

void BeatGrid::stepUp (const MouseEvent& e)
{
    if (hand == Hand::play && s.edit != nullptr)
    {
        if (held.moved) held.put (s); else if (! held.used()) rulerDownAt (e.withNewPosition (e.mouseDownPosition));      /* only a click: as beside it */
        held.drop();
        if (! isShowing()) glideHead (true);
    }
    if (hand == Hand::loop && s.edit != nullptr && e.getDistanceFromDragStart() < 3) s.toggleLoop();
    if (hand == Hand::pending && wasOn && s.edit != nullptr)   /* only a click: the light goes out */
    {
        ensure();
        if (isPositiveAndBelow (handRow, (int) rows.size()))
            if (auto q = stepAt (rows[(size_t) handRow], handBeat)) setOn (rows[(size_t) handRow], *q, false);
    }
    hand = Hand::none; handRow = handPoint = -1;
    repaint();
}

void BeatGrid::mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w)
{
    held.stop();
    if (px <= 0) return;
    if (e.mods.isCommandDown() || e.mods.isCtrlDown())
    {
        const float d = w.deltaY != 0 ? w.deltaY : w.deltaX;
        if (e.mods.isShiftDown()) setRowZoom (rowZoom * std::pow (2.0f, d * 0.8f), e.position.y);
        else zoomAt (jmax ((float) headW, e.position.x), std::pow (2.0f, d * 1.6f));   /* what is under the mouse stays there */
        return;
    }
    else if (e.mods.isShiftDown() || std::abs (w.deltaX) > std::abs (w.deltaY) || e.position.y < (float) rulerH)   /* over the ruler: left / right, as in TRACK */
        scroll = jmax (0.0, scroll - (double) ((std::abs (w.deltaX) > std::abs (w.deltaY) ? w.deltaX : w.deltaY) * 260.0f / px));
    else scrollY = jlimit (0, jmax (0, contentH - viewH()), scrollY - roundToInt (w.deltaY * 220.0f));
    layerDirty = true;
    repaint();
}

/* --------------------------------------------------------------------------------- populate --- */
void BeatGrid::populate (Row r, double every, double first)
{
    if (s.edit == nullptr || ! r.isSteps()) return;
    const double from = scroll, to = beatAt ((float) headW + viewW());
    Array<te::Clip*> in;
    auto look = [&] {
        in.clear();
        for (auto* c : r.t->getClips())
        {
            const double cs = c->getStartBeat().inBeats(), ce = cs + c->getLengthInBeats().inBeats();
            if (cs < to - 1.0e-6 && ce > from + 1.0e-6 && (r.kind == Row::lane ? dynamic_cast<te::StepClip*> (c) != nullptr : dynamic_cast<te::MidiClip*> (c) != nullptr)) in.add (c);
        }
    };
    s.edit->getUndoManager().beginNewTransaction();
    look();
    if (in.isEmpty() && r.kind == Row::drumNotes)   /* nothing here yet: a clip over the bars in sight */
    {
        const double a = bars::floorTo (*s.edit, from), b = jmax (bars::at (*s.edit, a).end(), bars::ceilTo (*s.edit, to));
        bool blocked = false;
        for (auto* c : r.t->getClips()) blocked = blocked || (c->getStartBeat().inBeats() < b && c->getStartBeat().inBeats() + c->getLengthInBeats().inBeats() > a);
        if (! blocked) { s.addClip (*r.t, te::BeatPosition::fromBeats (a), te::BeatDuration::fromBeats (b - a)); look(); }
    }
    if (in.isEmpty()) { s.say ("No pattern here to fill"); return; }
    /* counted from the bar's own line, so it is right in 7/8 too */
    auto lit = [this, every, first] (double beat) { const double m = std::fmod (beat - bars::floorTo (*s.edit, beat) - first + 64.0 * every, every); return m < 0.01 || every - m < 0.01; };
    int hits = 0;
    for (auto* c : in)
    {
        if (auto* sc = dynamic_cast<te::StepClip*> (c); sc != nullptr && r.kind == Row::lane)
        {
            auto p = sc->getPattern (0);
            const double nl = p.getNoteLength().inBeats(), from0 = c->getStartBeat().inBeats() - c->getOffsetInBeats().inBeats();
            for (int k = 0; k < p.getNumNotes(); ++k) { const bool on = lit (from0 + k * nl); if (p.getNote (r.ch, k) != on) p.setNote (r.ch, k, on); hits += on; }
        }
        else if (dynamic_cast<te::MidiClip*> (c) != nullptr)
        {
            const double cs = c->getStartBeat().inBeats(), ce = cs + c->getLengthInBeats().inBeats();
            for (int k = (int) std::ceil (cs * 4.0 - 1.0e-6); k * 0.25 < ce - 1.0e-6; ++k)   /* looked up one by one: in a loop each note exists once */
                if (auto q = stepAt (r, k * 0.25 + 0.01)) { const bool on = lit (k * 0.25); if (q->on != on) setOn (r, *q, on); hits += on; }
        }
    }
    layerDirty = dirty = true;
    s.changed();
    s.say (r.name + ": " + (hits > 0 ? String (hits) + " steps" : String ("cleared")));
    repaint();
}

void BeatGrid::populateMenu (PopupMenu& m, Row r)
{
    Component::SafePointer<BeatGrid> me (this);
    const auto id = r.t->itemID; const int ch = r.ch; const auto kind = r.kind;
    auto go = [me, id, ch, kind] (double every, double first) {
        return [me, id, ch, kind, every, first] {
            if (me == nullptr) return;
            me->ensure();
            for (auto& x : me->rows) if (x.t->itemID == id && x.ch == ch && x.kind == kind) { const Row copy = x; me->populate (copy, every, first); return; } }; };
    m.addSectionHeader ("POPULATE " + r.name);
    m.addItem ("Every 1/4  -  four on the floor", go (1.0, 0.0));
    m.addItem ("Every 1/8", go (0.5, 0.0));
    m.addItem ("Every 1/16  -  all steps", go (0.25, 0.0));
    m.addItem ("Offbeat  -  between the kicks", go (1.0, 0.5));
    m.addItem ("On 2 and 4  -  snare, clap", go (2.0, 1.0));
    m.addItem ("Every 1/2", go (2.0, 0.0));
    m.addItem ("Every bar", go (1000.0, 0.0));
    m.addItem ("Clear", go (1.0e6, -1.0));
    m.addSeparator();
}

String BeatGrid::rowKey (te::AudioTrack& t, Row::Kind k, int ch)
{
    if (k != Row::lane) return "N" + String (ch);
    auto* sc = firstPattern (t);
    if (sc == nullptr) return {};
    auto name = [sc] (int i) { const String n = sc->getChannels()[i]->name.get(); return (n.isNotEmpty() ? n : drumName (i)).toUpperCase().removeCharacters ("|"); };
    if (ch >= sc->getChannels().size()) return {};
    int same = 0;
    for (int i = 0; i < ch; ++i) same += name (i) == name (ch);
    return "L" + name (ch) + (same > 0 ? "#" + String (same + 1) : String());
}

StringArray BeatGrid::hiddenRows (const te::AudioTrack& t)
{
    auto a = StringArray::fromTokens (t.state.getProperty ("d4wnBeatHidden").toString(), "|", {});
    a.removeEmptyStrings();
    return a;
}

void BeatGrid::showRow (te::EditItemID track, Row::Kind kind, int ch, bool on)
{
    auto* t = dynamic_cast<te::AudioTrack*> (te::findTrackForID (*s.edit, track));
    if (t == nullptr) return;
    auto away = hiddenRows (*t);
    const String key = rowKey (*t, kind, ch);
    if (on) away.removeString (key); else away.addIfNotAlreadyThere (key);
    if (kind == Row::drumNotes)
    {   /* one that was put there by hand, maybe by mistake: hidden, it is as if it never was */
        auto mine = StringArray::fromTokens (t->state.getProperty ("d4wnBeatDrums").toString(), " ", {});
        mine.removeEmptyStrings();
        if (on) mine.addIfNotAlreadyThere (String (ch)); else mine.removeString (String (ch));
        if (mine.isEmpty()) t->state.removeProperty ("d4wnBeatDrums", nullptr); else t->state.setProperty ("d4wnBeatDrums", mine.joinIntoString (" "), nullptr);
    }
    if (away.isEmpty()) t->state.removeProperty ("d4wnBeatHidden", nullptr); else t->state.setProperty ("d4wnBeatHidden", away.joinIntoString ("|"), nullptr);
    if (! on) s.say ("Hidden. It still plays what is in it. Right-click the track's name > Drums shown: a click brings it back");
    dirty = layerDirty = true; repaint();
}

void BeatGrid::drumsMenu (PopupMenu& m, Row r)
{
    auto* pattern = firstPattern (*r.t);
    const bool lanes = pattern != nullptr && (r.kind == Row::lane || r.kind == Row::head);
    if (! lanes && r.kind != Row::drumNotes && ! (r.kind == Row::head && pattern == nullptr && playsDrums (*r.t))) return;
    PopupMenu list;
    Component::SafePointer<BeatGrid> me (this);
    const auto id = r.t->itemID;
    const auto kind = lanes ? Row::lane : Row::drumNotes;
    auto toggle = [&] (int n, const String& name, bool shown) {
        list.addItem (name, true, shown, [me, id, kind, n, shown] { if (me != nullptr) me->showRow (id, kind, n, ! shown); }); };
    if (lanes)
    {
        const auto away = hiddenRows (*r.t);
        for (int ch = 0; ch < pattern->getChannels().size(); ++ch)
        {
            const String n = pattern->getChannels()[ch]->name.get();
            toggle (ch, (n.isNotEmpty() ? n : drumName (ch)).toUpperCase(), ! away.contains (rowKey (*r.t, kind, ch)));
        }
    }
    else
    {
        std::set<int> here, all;
        for (auto* from : { &rows, &minis }) for (auto& x : *from) if (x.t == r.t && x.kind == Row::drumNotes) here.insert (x.ch);
        all = here;
        for (int n = 35; n <= 75; ++n) all.insert (n);
        for (auto& k : hiddenRows (*r.t)) if (k.startsWithChar ('N')) all.insert (jlimit (0, 127, k.substring (1).getIntValue()));
        for (int n : all)
        {
            const String note = MidiMessage::getMidiNoteName (n, true, true, 3), name = drumNoteName (n);
            toggle (n, note + (name != note ? "  " + name : String()), here.count (n) > 0);
        }
    }
    if (r.kind != Row::head) m.addItem ("Hide this drum", [me, id, kind, n = r.ch] { if (me != nullptr) me->showRow (id, kind, n, false); });
    m.addSubMenu ("Drums shown (click: show / hide)", list);
    m.addSeparator();
}

void BeatGrid::stepMenu (Row r, Step q)
{
    PopupMenu m, vel, ch, len;
    Component::SafePointer<BeatGrid> me (this);
    const double at = q.at + q.len * 0.5;
    const auto id = r.t->itemID; const int lane = r.ch; const auto kind = r.kind;
    /* the menu may stay open while the song changes: the step is looked up again when something is picked */
    auto with = [me, id, lane, kind, at] (std::function<void (BeatGrid&, const Row&, Step&)> f) {
        return [me, id, lane, kind, at, f] {
            if (me == nullptr) return;
            me->ensure();
            for (auto& x : me->rows)
                if (x.t->itemID == id && x.ch == lane && x.kind == kind)
                {
                    if (auto st = me->stepAt (x, at)) { if (! st->on) { me->setOn (x, *st, true); st = me->stepAt (x, at); } if (st) f (*me, x, *st); }
                    me->layerDirty = true; me->repaint();
                    return;
                }
        };
    };
    for (int v : { 127, 110, 90, 64, 40, 20 })
        vel.addItem (String (v), true, q.on && roundToInt (q.vel * 127) == v, with ([v] (BeatGrid& g, const Row& x, Step& st) { g.setVel (x, st, (float) v / 127.0f); }));
    for (int c : { 100, 90, 75, 50, 33, 25, 10 })
        ch.addItem (String (c) + " %", true, q.on && roundToInt (q.chance * 100) == c, with ([c] (BeatGrid&, const Row& x, Step& st) { if (st.sc != nullptr) st.sc->getPattern (0).setProbability (x.ch, st.st, (float) c / 100.0f); }));
    for (double l : { 0.25, 0.5, 0.75, 1.0, 1.5, 2.0 })
        len.addItem (String (l, 2) + " steps", true, q.on && std::abs (q.gate - (float) l) < 0.01f, with ([l] (BeatGrid& g, const Row& x, Step& st) {
            if (st.sc != nullptr) st.sc->getPattern (0).setGate (x.ch, st.st, l);
            else if (st.note != nullptr) st.note->setStartAndLength (st.note->getStartBeat(), te::BeatDuration::fromBeats (st.len * l), &g.s.edit->getUndoManager()); }));
    PopupMenu fill;
    populateMenu (fill, r);
    m.addSectionHeader (r.name + "  " + String ((q.sc != nullptr ? q.st : stepInBar (q.at)) + 1));
    m.addSubMenu ("Velocity", vel);
    m.addSubMenu ("Chance", ch, q.sc != nullptr);
    m.addSubMenu ("Length", len);
    m.addSubMenu ("Populate " + r.name, fill);
    if (q.sc != nullptr && s.clipPattern (*q.sc) >= 0)
    {
        int same = 0;
        for (auto* c : s.stepClips()) same += s.clipPattern (*c) == s.clipPattern (*q.sc);
        m.addSeparator();
        m.addItem ("Only this part: a pattern of its own", same > 1, false, [me, cid = q.sc->itemID] { if (me != nullptr) for (auto* c : me->s.stepClips()) if (c->itemID == cid) { me->s.ownPattern (*c); break; } });
        m.addSeparator();
    }
    if (q.on) m.addItem ("Off", with ([] (BeatGrid& g, const Row& x, Step& st) { g.setOn (x, st, false); }));
    m.showMenuAsync ({});
}

te::StepClip* BeatGrid::patternInSight() const
{
    const double to = beatAt ((float) headW + viewW());
    for (auto* c : s.stepClips()) if (c->getStartBeat().inBeats() < to && c->getStartBeat().inBeats() + c->getLengthInBeats().inBeats() > scroll + 0.01) return c;
    return s.stepClip();
}

void BeatGrid::automationMenu (PopupMenu& au, te::AudioTrack& t)
{
    Component::SafePointer<BeatGrid> me (this);
    /* automation: a lane appears with its first point, at the value the knob has now */
    const auto id = t.itemID;
    for (auto* p : t.pluginList.getPlugins())
    {
        PopupMenu sub;
        int n = 0;
        for (auto* a : p->getAutomatableParameters())
            if (a->getCurve().getNumPoints() == 0 && n++ < 60)
                sub.addItem (a->getParameterName(), [me, id, plug = p->itemID, pid = a->paramID] {
                    if (me == nullptr) return;
                    for (auto* tt : me->s.tracks()) if (tt->itemID == id)
                        for (auto* q : tt->pluginList.getPlugins()) if (q->itemID == plug)
                            for (auto* x : q->getAutomatableParameters()) if (x->paramID == pid)
                                x->getCurve().addPoint (te::TimePosition(), x->getCurrentValue(), 0.0f, &me->s.edit->getUndoManager());
                    me->dirty = me->layerDirty = true; me->repaint(); });
        if (n > 0) au.addSubMenu (p->getName(), sub);
    }
}

void BeatGrid::headMenu (Row r)
{
    PopupMenu m;
    Component::SafePointer<BeatGrid> me (this);
    if (r.isSteps()) populateMenu (m, r);
    if (r.kind == Row::lane) { if (r.t != s.beatTrack()) s.selectTrack (r.t); laneNoteMenu (m, s, r.ch); allNotesMenu (m, s); }
    if (r.kind == Row::head)
    {
        for (bool shut : { false, true })
            m.addItem (shut ? "Fold every track up" : "Fold every track out", [me, shut] { if (me != nullptr) me->setFolded (nullptr, shut); });
        m.addItem ("Rename, colour, group, duplicate, delete ...", [me, id = r.t->itemID] {
            if (me == nullptr) return;
            me->ensure();
            for (auto& x : me->rows)
                if (x.kind == Row::head && x.t->itemID == id) { me->trackMenu (x); return; }
        });
        if (s.canRepeat (*r.t))
            m.addItem ("REPEAT: the pattern runs round and round", true, s.repeats (*r.t), [me, id = r.t->itemID] {
                if (me != nullptr) if (auto* t = dynamic_cast<te::AudioTrack*> (te::findTrackForID (*me->s.edit, id))) me->s.setRepeat (*t, ! me->s.repeats (*t)); });
        m.addSeparator();
    }
    if (r.kind == Row::head && r.t == s.beatTrack() && s.linkHasSong())
    {
        const auto name = s.beatInstrument()->getName();
        m.addItem ("Lay out " + name + "'s song here (replaces the patterns)", [me] { if (me != nullptr) me->s.layOutLinkSong(); });
        m.addSeparator();
    }
    if (r.kind == Row::head && r.t == s.beatTrack()) allNotesMenu (m, s);
    drumsMenu (m, r);
    if (r.kind == Row::lane)
    {
        const int ch = r.ch;
        auto pat = [me, ch] (std::function<void (te::StepClip::Pattern&, int)> f) {
            return [me, ch, f] { if (me == nullptr) return; if (auto* c = me->patternInSight()) { auto p = c->getPattern (0); f (p, ch); } me->layerDirty = true; me->repaint(); }; };
        m.addItem ("Randomise", pat ([] (te::StepClip::Pattern& p, int c) { p.randomiseChannel (c); }));
        m.addItem ("Shift left", pat ([] (te::StepClip::Pattern& p, int c) { p.shiftChannel (c, false); }));
        m.addItem ("Shift right", pat ([] (te::StepClip::Pattern& p, int c) { p.shiftChannel (c, true); }));
        m.addSeparator();
        PopupMenu len;
        for (int n : s.patternLengths (patternInSight())) len.addItem (String (n) + " steps", [me, n] { if (me == nullptr) return; if (auto* c = me->patternInSight()) me->s.setPatternLength (*c, n); me->dirty = me->layerDirty = true; me->repaint(); });
        m.addSubMenu ("Pattern length", len);
        m.addItem ("Open in DRUMS", [me] { if (me != nullptr && me->onOpenDrums) me->onOpenDrums(); });
        m.addSeparator();
    }
    PopupMenu au;
    automationMenu (au, *r.t);
    m.addSubMenu ("Automate", au);
    const auto id = r.t->itemID;
    if (r.kind == Row::curve)
        m.addItem ("Clear this automation", [me, id, pid = r.a->paramID] {
            if (me == nullptr) return;
            me->ensure();
            for (auto& x : me->rows) if (x.kind == Row::curve && x.t->itemID == id && x.a->paramID == pid) { x.a->getCurve().clear (&me->s.edit->getUndoManager()); break; }
            me->dirty = me->layerDirty = true; me->repaint(); });
    m.showMenuAsync ({});
}

/* ----------------------------------------------------------------------------------- self-test --- */
String BeatGrid::selfTest()
{
    ensure();
    int li = -1;
    for (int i = 0; i < (int) rows.size() && li < 0; ++i) if (rows[(size_t) i].kind == Row::lane) li = i;
    if (li < 0) return "no drum rows";
    auto src = Desktop::getInstance().getMainMouseSource();
    auto ev = [&] (Point<float> at, Point<float> down, int mods = ModifierKeys::leftButtonModifier) {
        return MouseEvent (src, at, ModifierKeys (mods), 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, this, this, Time(), down, Time(), 1, at != down); };
    auto mid = [&] (int row, double beat) { return Point<float> (xOf (beat + 0.125), (float) yOf (rows[(size_t) row]) + (float) rows[(size_t) row].h * 0.5f); };
    auto at = [&] (int row, double beat) { ensure(); return stepAt (rows[(size_t) row], beat + 0.1); };
    scroll = 0; scrollY = 0;
    for (double b : { 0.0, 0.25, 0.5, 0.75, 1.0 }) if (auto q = at (li, b)) setOn (rows[(size_t) li], *q, false);
    /* a click lights a window, another puts it out */
    auto p = mid (li, 0.25);
    mouseDown (ev (p, p)); mouseUp (ev (p, p));
    if (auto q = at (li, 0.25); ! q || ! q->on) return "click on";
    /* up / down moves the blind and leaves the light on */
    mouseDown (ev (p, p)); mouseDrag (ev (p.translated (0, 60), p)); mouseUp (ev (p.translated (0, 60), p));
    if (auto q = at (li, 0.25); ! q || ! q->on || q->vel > 0.6f) return "velocity drag";
    mouseDown (ev (p, p)); mouseUp (ev (p, p));
    if (auto q = at (li, 0.25); ! q || q->on) return "click off";
    /* sideways paints, in one fast move */
    auto a = mid (li, 0.0), z = mid (li, 1.0);
    mouseDown (ev (a, a)); mouseDrag (ev (z, a)); mouseUp (ev (z, a));
    for (double b : { 0.0, 0.25, 0.5, 0.75, 1.0 }) if (auto q = at (li, b); ! q || ! q->on) return "paint at " + String (b, 2);
    mouseDown (ev (a, a)); mouseDrag (ev (z, a)); mouseUp (ev (z, a));
    for (double b : { 0.0, 0.5, 1.0 }) if (auto q = at (li, b); ! q || q->on) return "wipe at " + String (b, 2);
    /* a power cut */
    auto m = button (rows[(size_t) li], 0).getCentre();
    mouseDown (ev (m, m)); mouseUp (ev (m, m)); ensure();
    if (! dark (rows[(size_t) li])) return "mute";
    mouseDown (ev (m, m)); mouseUp (ev (m, m)); ensure();
    if (dark (rows[(size_t) li])) return "unmute";
    /* a click on the arrow folds the track's steps up, another one out again; a click on its name, or two, leaves them as they are (#549) */
    {
        auto* t = rows[(size_t) li].t;
        auto lanes = [&] { ensure(); int n = 0; for (auto& x : rows) n += x.t == t && x.kind == Row::lane; return n; };
        const int all = lanes(), high = contentH;
        auto click = [&] (float x0) { ensure(); for (auto& x : rows) if (x.t == t && x.kind == Row::head) { const Point<float> c (x0, (float) yOf (x) + (float) x.h * 0.5f); mouseDown (ev (c, c)); mouseUp (ev (c, c)); return; } };
        click (60.0f); click (60.0f); click (60.0f); if (lanes() != all || contentH != high) return "a click on the name folds the track";
        click (14.0f); if (lanes() != 0 || contentH >= high || (int) minis.size() < all) return "a click on the arrow does not fold it up";
        click (60.0f); if (lanes() != 0) return "a click on the name folds the track out";
        click (14.0f); if (lanes() != all || contentH != high) return "a second click does not fold it out";
    }
    /* a drum's row is hidden and comes back, with what is in it; folded up too (#561) */
    {
        auto* t = rows[(size_t) li].t; const int ch = rows[(size_t) li].ch;
        auto has = [&] (Row::Kind k, int n) { ensure(); for (auto* from : { &rows, &minis }) for (auto& x : *from) if (x.t == t && x.kind == k && x.ch == n) return true; return false; };
        const int high = (ensure(), contentH); auto* sc = firstPattern (*t); auto pat = sc->getPattern (0); const bool was = pat.getNote (ch, 3); pat.setNote (ch, 3, true);
        showRow (t->itemID, Row::lane, ch, false); if (has (Row::lane, ch) || contentH >= high) return "a hidden drum is still there";
        if (! has (Row::lane, ch + 1)) return "hiding one drum hides the next one too";
        if (! sc->getPattern (0).getNote (ch, 3)) return "hiding a drum takes its steps";
        setFolded (t, true); if (has (Row::lane, ch)) return "a hidden drum is in the folded track"; setFolded (t, false);
        showRow (t->itemID, Row::lane, ch, true); if (! has (Row::lane, ch) || contentH != high) return "a hidden drum does not come back";
        if (t->state.hasProperty ("d4wnBeatHidden")) return "nothing is hidden, but the song says so";
        sc->getPattern (0).setNote (ch, 3, was); ensure();
    }
    /* POPULATE: 1/4, offbeat, 2 and 4, clear; the other drums keep theirs */
    {
        const Row k = rows[(size_t) li];
        auto lit = [&] { String o; for (auto& q : collect (k, 0.0, 4.0)) if (q.on) o << roundToInt (q.at * 4.0) << " "; return o.trim(); };
        populate (k, 1.0, 0.0);  if (lit() != "0 4 8 12") return "populate 1/4: " + lit();
        populate (k, 1.0, 0.5);  if (lit() != "2 6 10 14") return "populate offbeat: " + lit();
        populate (k, 2.0, 1.0);  if (lit() != "4 12") return "populate 2 and 4: " + lit();
        populate (k, 0.25, 0.0); if (StringArray::fromTokens (lit(), " ", {}).size() != 16) return "populate all: " + lit();
        populate (k, 1.0e6, -1.0); if (lit().isNotEmpty()) return "clear: " + lit();
        ensure();
    }
    /* the names' side and the rows' height */
    {
        const int mine = headW; setHeadW (230); ensure();
        const int hw = headW; const float z = rowZoom;
        const Point<float> edge ((float) headW, 200.0f);
        mouseDown (ev (edge, edge)); mouseDrag (ev (edge.translated (60, 0), edge)); mouseUp (ev (edge, edge));
        if (headW != jmin ((int) maxHead, hw + 60)) return "the names' side does not get wider";
        setHeadW (hw);
        const int h0 = rows[(size_t) li].h;
        setRowZoom (z * 1.25f, 0); ensure();
        if (rows[(size_t) li].h <= h0) return "the zoom does not make the rows higher";
        setRowZoom (z, 0); setHeadW (jmin (mine, 460)); ensure();
    }
    /* TRACK's hands: the bars, zoom and loop in the ruler */
    {
        const float px0 = px; auto& tr = s.edit->getTransport();
        px = 40.0f; scroll = 0; syncBars();
        auto on = [&] (SongBar& b, Point<float> at, Point<float> down) { return MouseEvent (src, at, ModifierKeys (ModifierKeys::leftButtonModifier), 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, &b, &b, Time(), down, Time(), 1, at != down); };
        auto pull = [&] (SongBar& b, Point<float> from, Point<float> by) { b.mouseDown (on (b, from, from)); b.mouseDrag (on (b, from + by, from)); b.mouseUp (on (b, from + by, from)); };
        if (hBar.getWidth() < 100 || vBar.getHeight() < 100) return "no scroll bars";
        pull (hBar, hBar.thumb().getCentre(), { 80, 0 });
        if (scroll <= 1.0) return "the bar on top does not go right";
        pull (hBar, hBar.thumb().getCentre(), { 4000, 0 });
        if (beatAt ((float) headW + viewW()) < songEnd()) return "the bar on top does not reach the song's end";
        scroll = 0; syncBars();
        pull (hBar, { hBar.thumb().getRight() - 3.0f, 6.0f }, { 60, 0 });
        if (px >= 40.0f || scroll > 0.01) return "the bar's end does not zoom out";
        const float z = rowZoom;
        setRowZoom (4.0f, 0); syncBars();
        if (contentH > viewH()) { pull (vBar, vBar.thumb().getCentre(), { 0, 4000 }); if (scrollY != contentH - viewH()) return "the bar on the right does not reach the last row"; }
        scrollY = 0; setRowZoom (z, 0); ensure();
        const auto loop = tr.getLoopRange(); const bool looped = tr.looping.get();
        px = 40.0f; scroll = 0;
        const Point<float> q (xOf (10.0), (float) SongBar::thick + 8.0f);
        for (float dir : { 1.0f, -1.0f })
        {
            const float before = px;
            mouseDown (ev (q, q)); mouseDrag (ev (q.translated (0, 60 * dir), q)); mouseUp (ev (q.translated (0, 60 * dir), q));
            if (dir > 0 ? px < before * 1.5f : px > before / 1.5f) return "the ruler does not zoom";
            if (std::abs (beatAt (q.x) - 10.0) > 0.05) return "the bar in the hand ran away";
        }
        if (tr.getLoopRange() != loop) return "zooming changed the loop";
        px = 40.0f; scroll = 0;
        auto beats = [&] { const auto lr = tr.getLoopRange(); return String (s.edit->tempoSequence.toBeats (lr.getStart()).inBeats(), 2) + "-" + String (s.edit->tempoSequence.toBeats (lr.getEnd()).inBeats(), 2); };
        const Point<float> a4 (xOf (4.0), q.y), b12 (xOf (12.0), q.y);
        const int ctrl = ModifierKeys::leftButtonModifier | ModifierKeys::ctrlModifier;
        mouseDown (ev (a4, a4, ctrl)); mouseDrag (ev (b12, a4, ctrl)); mouseUp (ev (b12, a4, ctrl));
        if (beats() != "4.00-12.00" || ! tr.looping.get()) return "ctrl + drag draws no loop: " + beats();
        const Point<float> r1 (loopBar().getRight() - 3.0f, loopBar().getCentreY());
        mouseDown (ev (r1, r1)); mouseDrag (ev (r1.translated (160, 0), r1)); mouseUp (ev (r1.translated (160, 0), r1));
        if (beats() != "4.00-16.00") return "the loop's end: " + beats();
        const auto c1 = loopBar().getCentre();
        mouseDown (ev (c1, c1)); mouseDrag (ev (c1.translated (160, 0), c1)); mouseUp (ev (c1.translated (160, 0), c1));
        if (beats() != "8.00-20.00") return "the loop does not move: " + beats();
        const auto c2 = loopBar().getCentre();
        mouseDown (ev (c2, c2)); mouseUp (ev (c2, c2));
        if (tr.looping.get()) return "a click does not switch the loop off";
        tr.setLoopRange (loop); tr.looping = looped;
        px = px0; scroll = 0; layerDirty = true; syncBars();
    }
    /* a dead window: the pattern moves in */
    const double end = songEnd();
    const float was = px; px = 8.0f;
    auto d = mid (li, end + 1.0);
    mouseDown (ev (d, d)); mouseUp (ev (d, d));
    const bool grew = at (li, end + 1.0).has_value();
    px = was;
    if (! grew) return "pattern grows";
    /* a drum machine played by MIDI: notes are windows too, a clip that starts late and loops included */
    if (auto* t = s.addTrack (nullptr))
    {
        auto* c = s.addClip (*t, te::BeatPosition::fromBeats (4), te::BeatDuration::fromBeats (4));
        c->getSequence().addNote (36, te::BeatPosition::fromBeats (1.02), te::BeatDuration::fromBeats (0.2), 80, 0, nullptr);
        Row r { Row::drumNotes, t, 36, nullptr, 0, 36, "KICK" };
        auto q = stepAt (r, 5.1);
        const bool found = q && q->on && std::abs (q->vel - 80.0f / 127.0f) < 0.01f;
        auto n = stepAt (r, 6.1);
        if (n) setOn (r, *n, true);
        const int notes = c->getSequence().getNotes().size();
        if (auto x = stepAt (r, 5.1)) setOn (r, *x, false);
        const int left = c->getSequence().getNotes().size();
        /* populate a MIDI machine: looped clip too, and only this drum */
        populate (r, 1.0, 0.0);
        int on = 0, wrong = 0;
        for (auto& x : collect (r, 4.0, 8.0)) if (x.on) { ++on; wrong += std::fmod (x.at + 1.0e-6, 1.0) > 0.01; }
        s.deleteTrack (t);
        dirty = true; ensure();
        if (on != 4 || wrong != 0) return "populate MIDI drums: " + String (on) + " on, " + String (wrong) + " wrong";
        if (! found || notes != 2 || left != 1) return "MIDI drums";
    }
    return handsTest();
}
