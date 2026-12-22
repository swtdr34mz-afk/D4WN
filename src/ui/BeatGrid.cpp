/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
#include "BeatGrid.h"
#include "InstrumentIcons.h"
#include "TrigStrip.h"
#include "../KitPlugin.h"

using namespace theme;
te::Plugin* instrumentOf (te::AudioTrack&);

namespace sodium   /* one lamp, everything else is ash */
{
    /* a neutral dark grey, so that the steps stand out: no haze, no beam, nothing lies over them */
    const Colour ROOM (0xff15171a), SIDE (0xff1c1f23), LIT (0xffffa333), HOT (0xffffe9bd), ASH (0xffe6e3dd), COLD (0xff9aa0a8),
                 OFF_A (0xff383d44), OFF_B (0xff2a2e34), DOWNBEAT (0xff59616b);
    inline Colour ash (float a) { return ASH.withAlpha (a); }
}

static Array<BeatGrid*>& allGrids() { static Array<BeatGrid*> a; return a; }
static File flickerFile() { return d4wnHome().getChildFile ("beat-flicker.txt"); }
bool& BeatGrid::flickerOn() { static bool on = flickerFile().loadFileAsString().trim() == "1"; return on; }

/* a steady dice: the same window always looks the same */
static uint32 dice (uint32 x) { x ^= x >> 16; x *= 0x7feb352d; x ^= x >> 15; x *= 0x846ca68b; return x ^ (x >> 16); }
static float dice01 (uint32 x) { return (float) (dice (x) & 0xffff) / 65535.0f; }

BeatGrid::BeatGrid (Session& se) : s (se)
{
    setOpaque (true);
    setWantsKeyboardFocus (true);   /* or a click here hands the keyboard to the plugin search, and Space is a letter there */
    headW = jlimit (minHead, maxHead, s.uiSetting ("beatHead", 230));
    rowZoom = jlimit (0.6f, 4.0f, (float) s.uiSetting ("beatRow", 100) / 100.0f);
    addAndMakeVisible (hBar); addAndMakeVisible (vBar);
    hBar.setTooltip ("Drag: left / right through the song  |  drag an end: zoom  |  double-click: the whole song");
    vBar.setTooltip ("Drag: up / down through the drums and tracks");
    hBar.onScroll = [this] (double b) { scroll = b; layerDirty = true; repaint(); syncBars(); };
    hBar.onZoom = [this] (double b, double len) { px = jlimit (0.5f, 400.0f, viewW() / (float) jmax (0.01, len)); scroll = jmax (0.0, b); layerDirty = true; repaint(); syncBars(); };
    hBar.onFit = [this] { fitSong(); syncBars(); };
    vBar.onScroll = [this] (double y) { scrollY = (int) y; layerDirty = true; repaint(); syncBars(); };
    s.addChangeListener (this);
    s.beforeSongChange.push_back ([this] { forget(); });
    allGrids().add (this);
    startTimerHz (30);
}

BeatGrid::~BeatGrid()
{
    allGrids().removeFirstMatchingValue (this);
    watched.removeListener (this);
    s.removeChangeListener (this);
}

void BeatGrid::forget()
{
    watched.removeListener (this);
    watched = {};
    rows.clear(); thumbs.clear(); lamps.clear();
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
        case 41: case 43: return "LOW TOM"; case 42: return "CLOSED HAT"; case 44: return "PEDAL HH"; case 45: case 47: return "MID TOM";
        case 46: return "OPEN HAT";  case 48: case 50: return "HI TOM";    case 49: return "CRASH"; case 51: return "RIDE"; case 56: return "COWBELL";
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
    if (dirty) { buildRows(); dirty = false; }
}

void BeatGrid::buildRows()
{
    rows.clear();
    int y = 6;
    const int stepH = roundToInt (46.0f * rowZoom), tall = roundToInt (90.0f * jmax (0.8f, rowZoom));
    auto add = [&] (Row::Kind k, te::AudioTrack* t, int ch, te::AutomatableParameter* a, int h, const String& name, const String& from = {}) { rows.push_back ({ k, t, ch, a, y, h, name, from }); y += h; };
    for (auto* t : s.tracks())
    {
        auto* machine = instrumentOf (*t);
        const String from = machine != nullptr ? machine->getName().toUpperCase() : String();
        add (Row::head, t, -1, nullptr, 34, t->getName().toUpperCase(), from.equalsIgnoreCase (t->getName()) ? String() : from);
        const String who = t->getName().toUpperCase();
        bool anyMidi = false, anyAudio = false;
        for (auto* c : t->getClips())
        {
            anyMidi = anyMidi || dynamic_cast<te::MidiClip*> (c) != nullptr;
            anyAudio = anyAudio || dynamic_cast<te::AudioClipBase*> (c) != nullptr;
        }
        if (auto* sc = firstPattern (*t))
            for (int ch = 0; ch < sc->getChannels().size(); ++ch)
            {
                const String n = sc->getChannels()[ch]->name.get();
                add (Row::lane, t, ch, nullptr, stepH, (n.isNotEmpty() ? n : drumName (ch)).toUpperCase(), who);
            }
        else if (playsDrums (*t))
        {
            std::set<int> used;
            for (auto* c : t->getClips()) if (auto* mc = dynamic_cast<te::MidiClip*> (c)) for (auto* n : mc->getSequence().getNotes()) used.insert (n->getNoteNumber());
            for (int n : { 36, 38, 39, 42, 46 }) used.insert (n);   /* the usual ones always: a drum without notes needs a row to get some */
            for (auto& x : StringArray::fromTokens (t->state.getProperty ("d4wnBeatDrums").toString(), " ", {})) if (x.isNotEmpty()) used.insert (jlimit (0, 127, x.getIntValue()));
            int k = 0;
            for (int n : used) if (k++ < 24) add (Row::drumNotes, t, n, nullptr, stepH, drumNoteName (n), who);
            anyMidi = false;
        }
        else if (! anyMidi && ! anyAudio) anyMidi = Session::isInstrumentTrack (*t);   /* an empty synth: a row to look at, not a hole */
        if (anyMidi) add (Row::notes, t, -1, nullptr, tall, {}, from);
        if (anyAudio) add (Row::audio, t, -1, nullptr, roundToInt ((float) tall * 0.75f), {});
        for (auto* p : t->pluginList.getPlugins())
            for (auto* a : p->getAutomatableParameters())
                if (a->getCurve().getNumPoints() > 0) add (Row::curve, t, -1, a, 40, a->getParameterShortName (12).toUpperCase());
        y += 8;
    }
    contentH = y + 8;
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
            const double cs = sc->getStartBeat().inBeats(), ce = cs + sc->getLengthInBeats().inBeats();
            if (ce <= from || cs >= to) continue;
            auto p = sc->getPattern (0);
            const double nl = p.getNoteLength().inBeats();
            const int n = p.getNumNotes();
            if (nl <= 0.001 || n <= 0) continue;
            for (int k = jmax (0, (int) std::floor ((from - cs) / nl)); cs + k * nl < jmin (ce, to) - 1.0e-6; ++k)
            {
                Step q;
                q.at = cs + k * nl; q.len = nl; q.sc = sc; q.st = k % n;
                q.on = p.getNote (r.ch, q.st);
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
    if (q.sc != nullptr) q.sc->getPattern (0).setNote (r.ch, q.st, on);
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
    const auto n = r.name.contains (" ") ? TrigStrip::shortName (r.name) + " " + r.name : r.name;
    if (n.contains ("OH") || n.contains ("OPEN") || n.contains ("CRASH") || n.contains ("RIDE")) return 0.5f;
    if (n.contains ("HAT") || n.contains ("HH") || n == "CH") return 0.09f;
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
    px = jmax (0.5f, (viewW() - 6.0f) / (float) songEnd());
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
    const float off = 0.42f, t = l.at == 0 ? 1.0f : jlimit (0.0f, 1.0f, (float) (now - l.at) / 520.0f);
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
    const int m = roundToInt (7.0f * layerScale);
    const float v = (float) vel / 12.0f, sc = layerScale;
    Image im (Image::ARGB, w + 2 * m, h + 2 * m, true);
    Graphics g (im);
    const Rectangle<float> face ((float) m, (float) m, (float) w, (float) h);
    if (hot)   /* only what plays right now throws light around it */
        for (int i = m; i >= 1; --i)
        {
            const float k = 1.0f - (float) i / (float) (m + 1);
            g.setColour (sodium::LIT.withAlpha (0.16f * k * k / jmax (1.0f, sc)));
            g.fillRoundedRectangle (face.expanded ((float) i), 3.0f * sc + (float) i);
        }
    /* the velocity: the bright part stands as high as the hit is strong, above it the lamp only glimmers */
    const float round = jmin (3.0f * sc, (float) w * 0.2f), stand = (float) h * jlimit (0.16f, 1.0f, v);
    Path shape; shape.addRoundedRectangle (face, round);
    g.reduceClipRegion (shape);
    g.setColour (sodium::LIT.withMultipliedBrightness (hot ? 0.75f : 0.40f)); g.fillRect (face);
    g.setColour (hot ? sodium::HOT : sodium::LIT.interpolatedWith (sodium::HOT, 0.10f + 0.05f * (float) look)); g.fillRect (face.withTop (face.getBottom() - stand));
    g.setColour (Colours::white.withAlpha (hot ? 0.8f : 0.45f)); g.fillRect (face.withTop (face.getBottom() - stand).withHeight (jmax (1.0f, 1.5f * sc)));
    return sprites[key] = im;
}

Rectangle<float> BeatGrid::windowOf (const Row& r, const Step& q) const
{
    const float x0 = xOf (q.at), x1 = xOf (q.at + q.len), gap = jlimit (0.5f, 4.0f, (x1 - x0) * 0.09f);
    return { x0 + gap * 0.5f, (float) yOf (r) + 2.5f, jmax (0.6f, x1 - x0 - gap), (float) r.h - 5.0f };
}

/* an empty step. The beats take turns in two greys, and the first step of each beat (1, 5, 9, 13) is clearly lighter:
   that is where a four on the floor goes */
void BeatGrid::drawOff (Graphics& g, Rectangle<float> r, int k, bool inClip)
{
    const bool first = k % 4 == 0;
    Colour c = first ? sodium::DOWNBEAT : (k / 4) % 2 == 0 ? sodium::OFF_A : sodium::OFF_B;
    if (! inClip) c = c.interpolatedWith (sodium::ROOM, 0.55f);
    g.setColour (c);
    if (r.getWidth() < 6.0f) { g.fillRect (r); return; }
    g.fillRoundedRectangle (r, 3.0f);
    if (first) { g.setColour (sodium::ash (inClip ? 0.55f : 0.22f)); g.fillRect (r.withHeight (2.0f).reduced (2.0f, 0)); }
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
        auto spill = Rectangle<float> (r.getRight() - 1.0f, r.getBottom() - r.getHeight() * 0.35f, reach, r.getHeight() * 0.35f);
        g.setColour (sodium::LIT.withAlpha (0.45f * alpha));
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
    return { (float) headW - 66.0f + (float) which * 29.0f, (float) yOf (r) + (float) r.h * 0.5f - 11.0f, 26.0f, 22.0f };
}

void BeatGrid::drawHead (Graphics& g, const Row& r)
{
    const float y = (float) yOf (r), hh = (float) r.h, room = (float) headW;
    const bool sel = r.t == s.selectedTrack();
    const Colour tc = s.colourOf (*r.t);
    g.setColour (tc.withAlpha (sel ? 1.0f : 0.6f)); g.fillRect (0.0f, y, sel ? 5.0f : 3.0f, hh);
    /* two lines: what it is, and under it where it comes from */
    auto two = [&] (const String& top, const String& under, float x, float right, float size, Colour c)
    {
        const float w = jmax (20.0f, right - x);
        const float big = jlimit (12.0f, 22.0f, size * (0.6f + 0.4f * rowZoom));
        if (under.isEmpty() || hh < 36.0f) { print (g, top, { x, y, w, hh }, Justification::centredLeft, big, c); return; }
        const float mid = y + hh * 0.5f;
        print (g, top, { x, mid - big - 1.0f, w, big + 4.0f }, Justification::centredLeft, big, c);
        print (g, under, { x, mid + 4.0f, w, 13.0f }, Justification::centredLeft, 10.5f, sodium::ash (0.55f));
    };
    if (r.kind == Row::head)
    {
        g.setColour (tc.withAlpha (sel ? 0.20f : 0.10f)); g.fillRect (3.0f, y, room - 3.0f, hh);
        const float right = room - 74.0f;
        const float w = jmin (right - 14.0f, GlyphArrangement::getStringWidth (font (15.0f), r.name) + 10.0f);
        print (g, r.name, { 14, y, w, hh }, Justification::centredLeft, 15.0f, sel ? sodium::LIT : sodium::ASH);
        if (r.from.isNotEmpty() && right - 14.0f - w > 50.0f) print (g, r.from, { 14.0f + w, y + 1, right - 14.0f - w, hh }, Justification::centredLeft, 11.0f, sodium::ash (0.55f));
    }
    else if (r.isSteps())
    {
        const bool lane = r.kind == Row::lane && r.t == s.beatTrack() && r.ch == s.beatLane && sel;
        if (lane) { g.setColour (sodium::LIT.withAlpha (0.12f)); g.fillRect (5.0f, y + 1, room - 5.0f, hh - 2); }
        two (r.name, r.from, 18.0f, room - 72.0f, 15.0f, lane ? sodium::LIT : sodium::ASH);
    }
    else if (r.kind == Row::curve) two (r.name, "AUTOMATION", 18.0f, room - 8.0f, 13.0f, sodium::ash (0.8f));
    else if (r.kind == Row::notes) two (r.from.isNotEmpty() ? r.from : String ("NOTES"), "NOTES - DOUBLE-CLICK: EDIT", 18.0f, room - 8.0f, 14.0f, sodium::ash (0.85f));
    else if (r.kind == Row::audio) two ("AUDIO", {}, 18.0f, room - 8.0f, 14.0f, sodium::ash (0.85f));
    g.setColour (Colour (0x50000000)); g.fillRect (0.0f, y + hh - 1.0f, room, 1.0f);
    for (int k = 0; k < 2; ++k)
    {
        auto b = button (r, k);
        if (b.isEmpty()) continue;
        const bool on = k == 0 ? (r.kind == Row::head ? r.t->isMuted (false) : laneOff (r)) : r.kind == Row::head && r.t->isSolo (false);
        g.setColour (on ? (k == 0 ? WARN : GLOW) : Colour (0xff2c3137)); g.fillRoundedRectangle (b, 3.0f);
        print (g, k == 0 ? "M" : "S", b, Justification::centred, 12.0f, on ? Colour (0xff0b0d10) : sodium::ash (0.8f));
    }
}

void BeatGrid::drawRuler (Graphics& g)
{
    g.setColour (sodium::SIDE); g.fillRect (0, 0, getWidth(), rulerH);
    auto chip = [&] (Rectangle<float> c, const String& t, bool on, float size)
    {
        g.setColour (on ? GLOW.withAlpha (0.22f) : Colour (0xff2c3137)); g.fillRoundedRectangle (c, 3.0f);
        print (g, t, c, Justification::centred, size, on ? TEXT : sodium::ash (0.75f));
    };
    chip (followChip(), "FOLLOW", s.follow(), 10.5f);
    if (headW > 200) print (g, "SIZE", lowerChip().withX (lowerChip().getX() - 38.0f).withWidth (34.0f), Justification::centredRight, 10.5f, sodium::ash (0.5f));
    chip (lowerChip(), "-", false, 15.0f);
    chip (higherChip(), "+", false, 15.0f);
    Graphics::ScopedSaveState ss (g);
    g.reduceClipRegion (headW, 0, getWidth() - headW, rulerH);
    auto& tr = s.edit->getTransport();
    if (tr.looping.get())
    {
        const auto lr = tr.getLoopRange();
        const float x0 = xOf (s.edit->tempoSequence.toBeats (lr.getStart()).inBeats()), x1 = xOf (s.edit->tempoSequence.toBeats (lr.getEnd()).inBeats());
        g.setColour (sodium::LIT.withAlpha (0.55f)); g.fillRect (x0, (float) rulerH - 3.0f, x1 - x0, 2.0f);
    }
    int every = 1;
    while (px * 4.0f * (float) every < 44.0f) every *= 2;
    for (int bar = jmax (0, (int) (scroll / 4.0)); xOf (bar * 4.0) < (float) getWidth(); ++bar)
    {
        const float x = xOf (bar * 4.0);
        if (bar % every == 0) print (g, String (bar + 1), { x + 5, 5, 60, 18 }, Justification::centredLeft, 14.0f, sodium::ASH);
        g.setColour (sodium::ash (bar % every == 0 ? 0.55f : 0.25f)); g.fillRect (x, 8.0f, 2.0f, (float) rulerH - 8.0f);
        if (px > 14.0f)
            for (int q = 1; q < 4; ++q)
            {
                const float qx = xOf (bar * 4.0 + q);
                g.setColour (sodium::ash (0.35f)); g.fillRect (qx, 25.0f, 1.0f, (float) rulerH - 25.0f);
                if (px > 44.0f) print (g, String (bar + 1) + "." + String (q + 1), { qx + 5, 7, 40, 16 }, Justification::centredLeft, 11.0f, sodium::ash (0.55f));
            }
    }
}

/* everything that stands still, drawn once and kept: the frames while playing only add light */
void BeatGrid::renderLayer (float scale)
{
    if (layerScale != scale) { sprites.clear(); layerScale = scale; }
    const int w = jmax (1, roundToInt ((float) getWidth() * scale)), h = jmax (1, roundToInt ((float) getHeight() * scale));
    if (! layer.isValid() || layer.getWidth() != w || layer.getHeight() != h) layer = Image (Image::RGB, w, h, false);
    Graphics g (layer);
    g.addTransform (AffineTransform::scale (scale));
    g.fillAll (sodium::ROOM);
    g.setColour (sodium::SIDE); g.fillRect (0, rulerH, headW, getHeight() - rulerH);
    const double from = jmax (0.0, scroll), to = beatAt ((float) getWidth());
    thumbsLoading = false;
    Graphics::ScopedSaveState all (g);
    g.reduceClipRegion (0, rulerH, getWidth(), getHeight() - rulerH);
    /* the beats as lines through everything, the bars strong */
    if (px * 4.0f > 10.0f)
        for (int b = (int) from; b < to; ++b)
        {
            const bool bar = b % 4 == 0;
            if (! bar && px < 14.0f) continue;
            g.setColour (sodium::ash (bar ? 0.42f : 0.13f));
            if (const float x = xOf (b); x >= (float) headW) g.fillRect (x - (bar ? 1.0f : 0.5f), (float) rulerH, bar ? 2.0f : 1.0f, (float) (getHeight() - rulerH));
        }
    for (auto& r : rows)
    {
        const float y = (float) yOf (r);
        if (y + (float) r.h < (float) rulerH || y > (float) getHeight()) continue;
        drawHead (g, r);
        if (r.kind == Row::head) { g.setColour (s.colourOf (*r.t).withAlpha (0.08f)); g.fillRect ((float) headW, y, (float) (getWidth() - headW), (float) r.h); continue; }
        Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (headW, jmax (rulerH, (int) y - 12), getWidth() - headW, r.h + 24);
        if (r.isSteps())
        {
            const auto steps = collect (r, from, to);
            /* dead windows where nothing is written yet */
            for (int k = (int) (from * 4.0); k * 0.25 < to; ++k)
            {
                Step q; q.at = k * 0.25;
                if (std::none_of (steps.begin(), steps.end(), [&] (const Step& p) { return q.at < p.at + p.len - 1.0e-6 && q.at + 0.25 > p.at + 1.0e-6; }))
                    drawOff (g, windowOf (r, q), k, false);
            }
            for (auto& q : steps) drawOff (g, windowOf (r, q), std::fmod (q.at + 1.0e-6, 1.0) < 0.001 ? (int) std::lround (q.at) * 4 : (int) std::floor (q.at) * 4 + 1, true);
            for (auto& q : steps)
                if (q.on)
                {
                    auto wr = windowOf (r, q);
                    drawOn (g, wr, q, false, 1.0f);
                    if (q.chance < 0.995f && wr.getWidth() > 16.0f)   /* the odds, for when nothing flickers */
                    {
                        auto tag = wr.withTop (wr.getBottom() - 14.0f).withWidth (jmin (wr.getWidth(), 30.0f));
                        g.setColour (sodium::ROOM.withAlpha (0.8f)); g.fillRect (tag);
                        print (g, String (roundToInt (q.chance * 100.0f)), tag, Justification::centred, 11.0f, sodium::HOT);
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
                const bool sel = s.isClipSelected (c);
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
                    auto& th = thumbs[c->itemID];
                    if (th == nullptr) th = std::make_unique<te::SmartThumbnail> (s.engine, ac->getPlaybackFile(), *this, s.edit.get());
                    thumbsLoading = thumbsLoading || ! th->isFullyLoaded();
                    const auto pos = c->getPosition();
                    g.setColour (sodium::ASH.withAlpha (c->isMuted() ? 0.2f : 0.7f));
                    th->drawChannels (g, box.reduced (0, 3).toNearestInt(), te::TimeRange (te::TimePosition() + pos.getOffset(), pos.getLength()), Decibels::decibelsToGain (ac->getGainDB()));
                }
            }
        }
        else if (r.kind == Row::curve)
        {
            auto& cv = r.a->getCurve();
            const float top = y + 5, hh = (float) r.h - 10;
            Path p;
            for (float x = (float) headW; x <= (float) getWidth(); x += 3.0f)
            {
                const float v = r.a->valueRange.convertTo0to1 (cv.getValueAt (s.edit->tempoSequence.toTime (te::BeatPosition::fromBeats (jmax (0.0, beatAt (x)))), r.a->getCurrentValue()));
                if (x == (float) headW) p.startNewSubPath (x, top + hh * (1 - v)); else p.lineTo (x, top + hh * (1 - v));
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
    layerDirty = false;
    ++layersDrawn;
}

void BeatGrid::paint (Graphics& g)
{
    ensure();
    if (s.edit == nullptr) { g.fillAll (sodium::ROOM); return; }
    const float scale = jlimit (1.0f, 3.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
    if (layerDirty || ! layer.isValid() || scale != layerScale) renderLayer (scale);
    g.drawImage (layer, getLocalBounds().toFloat(), RectanglePlacement::stretchToFit);
    drawRuler (g);

    const uint32 now = Time::getMillisecondCounter();
    const bool playing = s.edit->getTransport().isPlaying();
    const double ph = s.beatsNow(), bps = jmax (0.5, s.bpm() / 60.0);
    const float phx = xOf (ph);
    Graphics::ScopedSaveState ss (g);
    g.reduceClipRegion (gridArea());
    for (auto& r : rows)
    {
        const float y = (float) yOf (r), lvl = power (r, now);
        if (y + (float) r.h < (float) rulerH || y > (float) getHeight() || r.kind == Row::head) continue;
        if (lvl < 1.0f)
        {
            g.setColour (sodium::ROOM.withAlpha (1.0f - lvl));
            g.fillRect ((float) headW, y - 1.0f, (float) (getWidth() - headW), (float) r.h + 2.0f);
            if (lvl < 0.6f) continue;   /* no power: nothing flares */
        }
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
    g.setColour (Colours::white); g.fillRect (phx - 1.0f, (float) rulerH, 2.0f, (float) (getHeight() - rulerH));
    if (rows.empty())
        print (g, "Nobody home yet.\nClick here for a drum rack, or pick an instrument on the right.", gridArea().toFloat().reduced (40), Justification::centred, 16.0f, sodium::ash (0.7f), 3);
}

void BeatGrid::resized()
{
    px = px > 0 && getWidth() > headW + 40 ? px : 0;
    dirty = layerDirty = true;
    const int k = SongBar::thick;
    hBar.setBounds (headW, getHeight() - k, jmax (0, getWidth() - headW - k), k);
    vBar.setBounds (getWidth() - k, rulerH, k, jmax (0, getHeight() - rulerH - k));
}

void BeatGrid::syncBars()
{
    if (s.edit == nullptr || px <= 0) return;
    if (const int y = jlimit (0, jmax (0, contentH - viewH()), scrollY); y != scrollY) { scrollY = y; layerDirty = true; repaint(); }
    const double seen = viewW() / px;
    hBar.set (jmax (songEnd() + 16.0, scroll + seen), scroll, seen);
    vBar.set (jmax (contentH, viewH()), scrollY, viewH());
}

void BeatGrid::setHeadW (int w)
{
    w = jlimit (minHead, jmin ((int) maxHead, jmax ((int) minHead, getWidth() / 2)), w);
    if (w == headW) return;
    headW = w;
    s.setUiSetting ("beatHead", w);
    resized(); repaint(); syncBars();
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
    layerDirty = true; repaint(); syncBars();
}

void BeatGrid::zoomAt (float x, float factor)
{
    const double at = beatAt (x);
    px = jlimit (0.5f, 400.0f, px * factor);
    scroll = jmax (0.0, at - (x - (float) headW) / px);
    layerDirty = true; repaint(); syncBars();
}

bool BeatGrid::keyPressed (const KeyPress& k)
{
    const int c = CharacterFunctions::toLowerCase ((juce_wchar) k.getKeyCode());
    const bool shift = k.getModifiers() == ModifierKeys (ModifierKeys::shiftModifier);
    if (s.computerKeys || (c != 'g' && c != 'h') || (k.getModifiers().isAnyModifierKeyDown() && ! shift)) return false;   /* Space and all the rest: MainView */
    if (shift) setRowZoom (rowZoom * (c == 'h' ? 1.2f : 1 / 1.2f), (float) rulerH);
    else
    {
        const float ph = xOf (s.beatsNow());
        zoomAt (ph >= (float) headW && ph < (float) headW + viewW() ? ph : (float) headW + viewW() * 0.5f, c == 'h' ? 1.25f : 0.8f);
    }
    return true;
}

void BeatGrid::mouseMove (const MouseEvent& e)
{
    setMouseCursor (onHeadEdge (e.position) ? MouseCursor::LeftRightResizeCursor : MouseCursor::NormalCursor);
}

void BeatGrid::timerCallback()
{
    if (! isShowing() || s.edit == nullptr) return;
    const uint32 now = Time::getMillisecondCounter();
    const bool playing = s.edit->getTransport().isPlaying();
    const double b = s.beatsNow();
    if (playing && s.follow() && hand == Hand::none)
    {
        const float x = xOf (b);
        if (x > (float) headW + viewW() - 4.0f || x < (float) headW) { scroll = jmax (0.0, std::floor (b / 4.0) * 4.0); layerDirty = true; }   /* the page turns on the bar */
    }
    ensure();
    syncBars();
    if (thumbsLoading) layerDirty = true;
    if (playing || playing != wasPlaying || b != shownBeat || layerDirty || dirty || lampsMoving (now)) repaint();
    shownBeat = b; wasPlaying = playing;
}

/* ------------------------------------------------------------------------------------ the hand --- */
String BeatGrid::getTooltip()
{
    const auto p = getMouseXYRelative().toFloat();
    if (followChip().contains (p)) return "FOLLOW: the view turns the page with the playhead";
    if (lowerChip().contains (p) || higherChip().contains (p)) return "SIZE: the rows lower / higher  (shift + G / H, or ctrl + shift + wheel)";
    if (onHeadEdge (p)) return "Drag: more or less room for the names";
    if (p.y < (float) rulerH) return "Click: the playhead goes there  |  ctrl + wheel, G / H: zoom  |  shift + wheel: sideways";
    for (auto& r : rows)
    {
        if (p.y < (float) yOf (r) || p.y >= (float) (yOf (r) + r.h)) continue;
        if (button (r, 0).contains (p)) return "MUTE: the lights go out";
        if (button (r, 1).contains (p)) return r.kind == Row::head ? "SOLO: everyone else sits in the dark" : "SOLO this drum in its rack";
        if (p.x < (float) headW) return r.isSteps() ? "Click: hear it  |  right-click: POPULATE - fill it on every 1/4, 1/8 ...  |  clear, shift" : "Click: select the track  |  right-click: automation";
        if (r.isSteps()) return "Click: on / off  |  drag sideways: paint  |  drag up / down: velocity  |  right-click: populate, chance, length";
        if (r.kind == Row::notes) return "Double-click: the notes in the key editor";
        if (r.kind == Row::curve) return "Click: a point  |  drag it: move  |  right-click it: delete";
    }
    return {};
}

void BeatGrid::showVel (const Row& r, const Step& q, float v)
{
    s.say (r.name + "  STEP " + String ((q.sc != nullptr ? q.st : (int) std::lround (q.at * 4.0) % 16) + 1) + "  VELOCITY " + String (roundToInt (v * 127.0f)));
}

void BeatGrid::mouseDown (const MouseEvent& e)
{
    if (isShowing()) grabKeyboardFocus();
    ensure();
    hand = Hand::none;
    if (s.edit == nullptr) return;
    const auto p = e.position;
    if (onHeadEdge (p) && ! e.mods.isPopupMenu()) { hand = Hand::head; return; }
    if (rows.empty()) { if (p.y > (float) rulerH) { s.addBeatTrack(); s.changed(); } return; }
    if (followChip().contains (p)) { s.setFollow (! s.follow()); repaint(); return; }
    if (lowerChip().contains (p) || higherChip().contains (p)) { setRowZoom (rowZoom * (higherChip().contains (p) ? 1.25f : 0.8f), (float) rulerH); return; }
    if (p.y < (float) rulerH) { if (p.x >= (float) headW) { hand = Hand::ruler; mouseDrag (e); } return; }
    auto* hit = rowAt (p.y);
    if (hit == nullptr) return;
    const Row r = *hit;   /* a copy: selecting a track rebuilds the rows */
    const int index = (int) (hit - rows.data());
    if (r.t != s.selectedTrack()) s.selectTrack (r.t);   /* the inspector and the devices show what the hand is on */
    if (r.kind == Row::lane && s.beatLane != r.ch) { s.beatLane = r.ch; s.changed(); }

    for (int k = 0; k < 2; ++k)
        if (button (r, k).contains (p))
        {
            if (r.kind == Row::head) { if (k == 0) r.t->setMute (! r.t->isMuted (false)); else r.t->setSolo (! r.t->isSolo (false)); }
            else if (k == 0) s.setLaneMuted (r.ch, ! s.laneMuted (r.ch));
            else s.soloLane (r.ch);
            layerDirty = true; repaint();
            return;
        }
    if (p.x < (float) headW)
    {
        if (e.mods.isPopupMenu()) headMenu (r);
        else if (r.kind == Row::lane) s.previewLane (r.ch);
        else if (r.kind == Row::drumNotes)   /* the machine plays it */
        {
            s.keysNote (r.ch, true);
            Timer::callAfterDelay (150, [me = Component::SafePointer<BeatGrid> (this), n = r.ch] { if (me != nullptr) me->s.keysNote (n, false); });
        }
        return;
    }
    const double beat = jmax (0.0, beatAt (p.x));
    if (r.isSteps())
    {
        auto q = stepAt (r, beat);
        if (! q)
        {
            /* a dead window: the pattern moves in up to this bar (never over the next one) */
            if (e.mods.isPopupMenu()) return;
            const double barEnd = (std::floor (beat / 4.0) + 1.0) * 4.0;
            if (r.kind == Row::lane)
            {
                te::Clip* last = nullptr; bool after = false;
                for (auto* c : r.t->getClips())
                    if (dynamic_cast<te::StepClip*> (c) != nullptr)
                    {
                        if (c->getStartBeat().inBeats() <= beat) { if (last == nullptr || c->getStartBeat() > last->getStartBeat()) last = c; }
                        else if (c->getStartBeat().inBeats() < barEnd) after = true;
                    }
                if (last == nullptr || after) { s.say ("No pattern here - drag one in from TRACK"); return; }
                last->setEnd (s.edit->tempoSequence.toTime (te::BeatPosition::fromBeats (barEnd)), true);
                s.say ("The pattern plays on to bar " + String (roundToInt (barEnd / 4.0)));
            }
            else
            {
                bool there = false;
                for (auto* c : r.t->getClips()) there = there || (c->getStartBeat().inBeats() < barEnd && c->getStartBeat().inBeats() + c->getLengthInBeats().inBeats() > barEnd - 4.0);
                if (there) return;
                s.addClip (*r.t, te::BeatPosition::fromBeats (barEnd - 4.0), te::BeatDuration::fromBeats (4));
                if (auto n = stepAt (r, beat)) setOn (r, *n, true);
            }
            dirty = layerDirty = true;
            s.changed();
            return;
        }
        if (e.mods.isPopupMenu()) { stepMenu (r, *q); return; }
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
            layerDirty = true; repaint();
            return;
        }
}

void BeatGrid::mouseDrag (const MouseEvent& e)
{
    if (s.edit == nullptr) return;
    const auto p = e.position;
    if (hand == Hand::head) { setHeadW (roundToInt (p.x)); return; }
    if (hand == Hand::ruler)
    {
        s.edit->getTransport().setPosition (s.edit->tempoSequence.toTime (te::BeatPosition::fromBeats (jmax (0.0, s.snapBeat (jmax (0.0, beatAt (p.x)))))));
        repaint();
        return;
    }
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

void BeatGrid::mouseUp (const MouseEvent&)
{
    if (hand == Hand::pending && wasOn && s.edit != nullptr)   /* only a click: the light goes out */
    {
        ensure();
        if (isPositiveAndBelow (handRow, (int) rows.size()))
            if (auto q = stepAt (rows[(size_t) handRow], handBeat)) setOn (rows[(size_t) handRow], *q, false);
    }
    hand = Hand::none; handRow = handPoint = -1;
    repaint();
}

void BeatGrid::mouseDoubleClick (const MouseEvent& e)
{
    ensure();
    if (auto* r = rowAt (e.position.y); r != nullptr && r->kind == Row::notes && e.position.x > (float) headW && onEditNotes) onEditNotes();
}

void BeatGrid::mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w)
{
    if (px <= 0) return;
    if (e.mods.isCommandDown() || e.mods.isCtrlDown())
    {
        const float d = w.deltaY != 0 ? w.deltaY : w.deltaX;
        if (e.mods.isShiftDown()) setRowZoom (rowZoom * std::pow (2.0f, d * 0.8f), e.position.y);
        else zoomAt (jmax ((float) headW, e.position.x), std::pow (2.0f, d * 1.6f));   /* what is under the mouse stays there */
        return;
    }
    else if (e.mods.isShiftDown() || std::abs (w.deltaX) > std::abs (w.deltaY))
        scroll = jmax (0.0, scroll - (double) ((std::abs (w.deltaX) > std::abs (w.deltaY) ? w.deltaX : w.deltaY) * 260.0f / px));
    else scrollY = jlimit (0, jmax (0, contentH - viewH()), scrollY - roundToInt (w.deltaY * 220.0f));
    layerDirty = true;
    repaint(); syncBars();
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
        const double a = std::floor (from / 4.0) * 4.0, b = jmax (a + 4.0, std::ceil (to / 4.0 - 1.0e-6) * 4.0);
        bool blocked = false;
        for (auto* c : r.t->getClips()) blocked = blocked || (c->getStartBeat().inBeats() < b && c->getStartBeat().inBeats() + c->getLengthInBeats().inBeats() > a);
        if (! blocked) { s.addClip (*r.t, te::BeatPosition::fromBeats (a), te::BeatDuration::fromBeats (b - a)); look(); }
    }
    if (in.isEmpty()) { s.say ("No pattern here to fill"); return; }
    auto lit = [every, first] (double beat) { const double m = std::fmod (beat - first + 64.0 * every, every); return m < 0.01 || every - m < 0.01; };
    int hits = 0;
    for (auto* c : in)
    {
        if (auto* sc = dynamic_cast<te::StepClip*> (c); sc != nullptr && r.kind == Row::lane)
        {
            auto p = sc->getPattern (0);
            const double nl = p.getNoteLength().inBeats();
            for (int k = 0; k < p.getNumNotes(); ++k) { const bool on = lit (k * nl); if (p.getNote (r.ch, k) != on) p.setNote (r.ch, k, on); hits += on; }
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
    m.addItem ("Every bar", go (4.0, 0.0));
    m.addItem ("Clear", go (1.0e6, -1.0));
    m.addSeparator();
}

void BeatGrid::drumsMenu (PopupMenu& m, Row r)
{
    if (r.kind != Row::drumNotes && ! (r.kind == Row::head && firstPattern (*r.t) == nullptr && playsDrums (*r.t))) return;
    PopupMenu more;
    Component::SafePointer<BeatGrid> me (this);
    for (int n = 35; n <= 75; ++n)
    {
        bool shown = false;
        for (auto& x : rows) shown = shown || (x.t == r.t && x.kind == Row::drumNotes && x.ch == n);
        const String note = MidiMessage::getMidiNoteName (n, true, true, 3), name = drumNoteName (n);
        more.addItem (note + (name != note ? "  " + name : String()), ! shown, shown, [me, id = r.t->itemID, n] {
            if (me == nullptr) return;
            for (auto* t : me->s.tracks()) if (t->itemID == id) t->state.setProperty ("d4wnBeatDrums", (t->state.getProperty ("d4wnBeatDrums").toString() + " " + String (n)).trim(), nullptr);
            me->dirty = me->layerDirty = true; me->repaint(); });
    }
    m.addSubMenu ("Show another drum (note)", more);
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
    m.addSectionHeader (r.name + "  STEP " + String (q.sc != nullptr ? q.st + 1 : (int) std::lround (q.at * 4.0) % 16 + 1));
    m.addSubMenu ("Velocity", vel);
    m.addSubMenu ("Chance", ch, q.sc != nullptr);
    m.addSubMenu ("Length", len);
    m.addSubMenu ("Populate " + r.name, fill);
    if (q.on) m.addItem ("Off", with ([] (BeatGrid& g, const Row& x, Step& st) { g.setOn (x, st, false); }));
    m.showMenuAsync ({});
}

void BeatGrid::headMenu (Row r)
{
    PopupMenu m;
    Component::SafePointer<BeatGrid> me (this);
    if (r.isSteps()) populateMenu (m, r);
    drumsMenu (m, r);
    if (r.kind == Row::lane)
    {
        const int ch = r.ch;
        auto pat = [me, ch] (std::function<void (te::StepClip::Pattern&, int)> f) {
            return [me, ch, f] { if (me == nullptr) return; if (auto* c = me->s.stepClip()) { auto p = c->getPattern (0); f (p, ch); } me->layerDirty = true; me->repaint(); }; };
        m.addItem ("Randomise", pat ([] (te::StepClip::Pattern& p, int c) { p.randomiseChannel (c); }));
        m.addItem ("Shift left", pat ([] (te::StepClip::Pattern& p, int c) { p.shiftChannel (c, false); }));
        m.addItem ("Shift right", pat ([] (te::StepClip::Pattern& p, int c) { p.shiftChannel (c, true); }));
        m.addSeparator();
        PopupMenu len;
        for (int n : { 16, 32, 64, 128 }) len.addItem (String (n) + " steps", pat ([n] (te::StepClip::Pattern& p, int) { p.setNumNotes (n); }));
        m.addSubMenu ("Pattern length", len);
        m.addItem ("Open in DRUMS", [me] { if (me != nullptr && me->onOpenDrums) me->onOpenDrums(); });
        m.addSeparator();
    }
    /* automation: a lane appears with its first point, at the value the knob has now */
    PopupMenu au;
    const auto id = r.t->itemID;
    for (auto* p : r.t->pluginList.getPlugins())
    {
        PopupMenu sub;
        int n = 0;
        for (auto* a : p->getAutomatableParameters())
            if (a->getCurve().getNumPoints() == 0 && n++ < 60)
                sub.addItem (a->getParameterName(), [me, id, plug = p->itemID, pid = a->paramID] {
                    if (me == nullptr) return;
                    for (auto* t : me->s.tracks()) if (t->itemID == id)
                        for (auto* q : t->pluginList.getPlugins()) if (q->itemID == plug)
                            for (auto* x : q->getAutomatableParameters()) if (x->paramID == pid)
                                x->getCurve().addPoint (te::TimePosition(), x->getCurrentValue(), 0.0f, &me->s.edit->getUndoManager());
                    me->dirty = me->layerDirty = true; me->repaint(); });
        if (n > 0) au.addSubMenu (p->getName(), sub);
    }
    m.addSubMenu ("Automate", au);
    m.addItem ("Steps with a chance flicker while playing", true, flickerOn(), [me] {
        flickerOn() = ! flickerOn(); flickerFile().getParentDirectory().createDirectory(); flickerFile().replaceWithText (flickerOn() ? "1" : "0");
        if (me != nullptr) me->repaint(); });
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
        const int hw = headW; const float z = rowZoom;
        const Point<float> edge ((float) headW, 200.0f);
        mouseDown (ev (edge, edge)); mouseDrag (ev (edge.translated (60, 0), edge)); mouseUp (ev (edge, edge));
        if (headW != jmin ((int) maxHead, hw + 60)) return "the names' side does not get wider";
        setHeadW (hw);
        const int h0 = rows[(size_t) li].h;
        const auto plus = higherChip().getCentre();
        mouseDown (ev (plus, plus)); mouseUp (ev (plus, plus)); ensure();
        if (rows[(size_t) li].h <= h0) return "+ does not make the rows higher";
        setRowZoom (z, 0); ensure();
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
    return {};
}
