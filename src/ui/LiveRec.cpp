/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* LIVE, the hands-on part: recording straight into a slot (it loops the moment it is full), the Launchkey's pads as
 * the clip grid, and dragging clips between slots and to / from the arrangement. The grid itself is in LiveView.cpp.
 *
 * Notes come from MIDI CAPTURE's memory (every live note is kept anyway), so the loop can be made a moment BEFORE it is
 * due and starts exactly on its beat. Audio is recorded by the engine into the slot; it is there a moment after its
 * end and joins its loop in time. */
#include "Views.h"
#include "../MidiCapture.h"
#include "../Surface.h"

using namespace theme;

namespace
{
constexpr double leadMs = 250.0, lateMs = 130.0;   /* the clip is made this long before its end; the last notes come in after it */
}

/* ------------------------------------------------------------------------- recording --- */
std::optional<LiveView::Sync> LiveView::sync() const
{
    auto& tr = s.edit->getTransport();
    if (! tr.isPlaying()) return {};
    if (auto* ctx = tr.getCurrentPlaybackContext())
        if (auto sp = ctx->getSyncPoint())
            return Sync { sp->monotonicBeat.v.inBeats(), sp->beat.inBeats() };
    return {};
}

int LiveView::recBars() const { return jlimit (0, 32, (int) s.edit->state.getProperty ("d4wnSlotBars", 4)); }

te::AudioTrack* LiveView::recTrack() const { return dynamic_cast<te::AudioTrack*> (te::findTrackForID (*s.edit, rec.track)); }

bool LiveView::isRecSlot (te::AudioTrack& t, int scene) const { return rec.scene == scene && rec.track == t.itemID; }

void LiveView::recLengthMenu()
{
    PopupMenu m;
    m.addSectionHeader ("Recording into a slot takes");
    for (int b : { 1, 2, 4, 8 })
        m.addItem (String (b) + (b == 1 ? " bar" : " bars") + ", then it loops", true, recBars() == b, [this, b] { s.edit->state.setProperty ("d4wnSlotBars", b, nullptr); });
    m.addItem ("As long as you play - click again and it loops from the next bar", true, recBars() == 0, [this] { s.edit->state.setProperty ("d4wnSlotBars", 0, nullptr); });
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (recLenBtn));
}

/* the red dot of an empty slot, or its pad: record. Again: it ends on the next bar (or is called off before it began) */
void LiveView::recSlot (te::AudioTrack& t, int scene)
{
    auto& tr = s.edit->getTransport();
    if (rec.scene >= 0)
    {
        if (isRecSlot (t, scene)) { endRec(); return; }
        s.say ("One slot at a time: this one is still recording - click it to end it");
        return;
    }
    auto* sl = slot (t, scene);
    if (sl == nullptr || sl->getClip() != nullptr) return;
    if (tr.isRecording()) { s.say ("REC is on: stop it first, then record into the slot"); return; }

    Rec r;
    r.track = t.itemID;
    r.scene = scene;
    r.slotID = sl->itemID;
    r.step = s.isRack (t);
    r.audio = ! r.step && ! s.isInstrumentTrack (t);
    r.barLen = s.timeSig().beats();      /* the bar at the playhead: LIVE counts in one time signature */
    r.len = recBars() * r.barLen;
    s.selectTrack (&t);   /* the keyboard plays what is recorded */
    if (r.audio)
    {
        s.openAudioInputs();
        if (waveInput (t) == nullptr) { s.say (t.getName() + " has no audio input: pick one under IN, on the left"); return; }
    }
    rec = r;
    if (tr.isPlaying())
    {
        if (const auto st = nextStart(); st.at) { rec.start = st.at->v.inBeats(); beginRec(); }
    }
    else
    {
        /* from a standstill: the song starts, the click counts you in to the next bar */
        rec.clickMine = true;
        rec.clickWas = s.edit->clickTrackEnabled.get();
        rec.clickRecOnly = s.edit->clickTrackRecordingOnly.get();
        s.edit->clickTrackEnabled = true;
        s.edit->clickTrackRecordingOnly = false;
        s.startPlay();   /* (so STOP knows where PLAY began) */
    }
    rec.since = Time::getMillisecondCounter();
    s.say ("REC into scene " + String (scene + 1) + " of " + t.getName() + (rec.len > 0 ? ": " + String (recBars()) + (recBars() == 1 ? " bar" : " bars") + ", then it loops" : String (": click it again to end it")));
    repaint();
}

te::InputDeviceInstance* LiveView::waveInput (te::AudioTrack& t) const
{
    const String want = s.inputOf (t);
    s.edit->getTransport().ensureContextAllocated();
    for (auto* in : s.edit->getAllInputDevices())
        if (in->getInputDevice().getDeviceType() == te::InputDevice::waveDevice && in->getInputDevice().isEnabled()
            && (want.isEmpty() || in->getInputDevice().getName() == want))
            return in;
    return nullptr;
}

/* the start is known now: what plays on this track ends there, audio gets its file ready */
void LiveView::beginRec()
{
    auto* t = recTrack();
    if (t == nullptr) { dropRec(); return; }
    stopTrack (*t, { te::MonotonicBeat { te::BeatPosition::fromBeats (rec.start) }, 0 });
    if (! rec.audio) return;
    auto* in = waveInput (*t);
    auto* ctx = s.edit->getTransport().getCurrentPlaybackContext();
    auto now = sync();
    auto* sl = slot (*t, rec.scene);
    if (in == nullptr || ctx == nullptr || ! now || sl == nullptr) { dropRec(); s.say ("The audio input did not start"); return; }
    /* both clocks from the same audio block, or the take is a block off */
    double at = 0;
    for (int i = 0; i < 50; ++i)
    {
        const auto a = sync();
        at = ctx->getUnloopedPosition().inSeconds();
        const auto b = sync();
        if (a) now = a;
        if (a && b && a->mono == b->mono && std::abs (std::fmod (at * s.bpm() / 60.0 - a->beat + 0.02, jmax (1.0, s.edit->getTransport().looping.get() ? s.loopLength().inBeats() : 1.0e9)) - 0.02) < 0.002) break;
        Thread::sleep (1);
    }
    rec.startSec = at + (rec.start - now->mono) * 60.0 / s.bpm();
    auto prepared = in->prepareToRecord ({ te::TimeRange (te::TimePosition::fromSeconds (rec.startSec), te::TimePosition::fromSeconds (rec.startSec + 3600.0)), { sl->itemID } });
    std::vector<std::unique_ptr<te::InputDeviceInstance::RecordingContext>> ready;
    String err;
    for (auto& p : prepared) { if (p) ready.push_back (std::move (*p)); else err = p.error(); }
    if (ready.empty()) { dropRec(); s.say ("Audio: " + (err.isNotEmpty() ? err : String ("the input could not be recorded"))); return; }
    [[maybe_unused]] auto rest = in->startRecording (std::move (ready));
}

/* ends on the next bar line; before it began: called off */
void LiveView::endRec()
{
    const auto now = sync();
    if (rec.scene < 0) return;
    if (! now || rec.start < 0 || now->mono < rec.start) { dropRec(); s.say ("Recording called off"); return; }
    if (rec.closing || rec.clip.isValid()) return;
    const double bar = rec.barLen, done = now->mono - rec.start, lead = leadMs * 0.001 * s.bpm() / 60.0;
    const double len = jmax (bar, std::ceil ((done + lead) / bar) * bar);
    rec.len = rec.len > 0 ? jmin (rec.len, len) : len;
    s.say ("The loop closes on the bar");
    repaint();
}

void LiveView::clickBack()
{
    if (rec.clickMine) { s.edit->clickTrackEnabled = rec.clickWas; s.edit->clickTrackRecordingOnly = rec.clickRecOnly; rec.clickMine = false; }
}

/* forget it (an audio file on its way is thrown away) */
void LiveView::dropRec()
{
    if (rec.scene < 0) return;
    clickBack();
    if (rec.audio)
        for (auto* in : s.edit->getAllInputDevices())   /* by the slot's id: its track may be gone already */
            if (in->isRecording (rec.slotID))
            {
                te::InputDeviceInstance::StopRecordingParameters p;
                p.targetsToStop = { rec.slotID };
                p.discardRecordings = true;
                rec.scene = -1;
                [[maybe_unused]] auto res = in->stopRecording (p);
                break;
            }
    rec = {};
    repaint();
}

/* the notes played between start and end, in beats of the loop */
std::vector<LiveView::Played> LiveView::playedNotes (double endMono, Array<std::pair<double, int>>* pedal) const
{
    std::vector<Played> out;
    const auto now = rec.last;
    const double nowMs = rec.lastMs, bps = s.bpm() / 60.0;
    const double late = s.midiTimingMs() * 0.001 * bps;       /* you play to what you hear, and hear it this much late */
    const double early = 0.12 * bps;                           /* a first note a hair before the one belongs on the one */
    auto& ts = s.edit->tempoSequence;
    const double loop = s.edit->getTransport().looping.get() ? s.loopLength().inBeats() : 0.0;
    std::array<int, 128> open; open.fill (-1);
    for (auto& e : midicap::Shared::get().snapshot())
    {
        if (e.editSec < 0 || e.ms < nowMs - ((now.mono - rec.start) / bps + 2.0) * 1000.0) continue;
        /* the wall clock says roughly when, the song position exactly (the arrangement's loop may have jumped back) */
        const double about = now.mono - (nowMs - e.ms) * 0.001 * bps;
        double m = ts.toBeats (te::TimePosition::fromSeconds (e.editSec)).inBeats() + (now.mono - now.beat);
        if (loop > 0.01) m += std::round ((about - m) / loop) * loop;
        if (std::abs (m - about) > 0.5) m = about;
        const double b = m - rec.start - late;
        const int type = e.st & 0xf0, n = e.d1 & 0x7f;
        if (type == 0xb0) { if (pedal != nullptr && b >= 0 && b < endMono - rec.start) pedal->add ({ b, (int) e.d2 }); continue; }
        if (type != 0x90 && type != 0x80) continue;
        if (open[(size_t) n] >= 0) { out[(size_t) open[(size_t) n]].off = b; open[(size_t) n] = -1; }
        if (type == 0x90 && e.d2 > 0 && b >= -early && b < endMono - rec.start)
        {
            open[(size_t) n] = (int) out.size();
            out.push_back ({ jmax (0.0, b), -1.0, n, (int) e.d2 });
        }
    }
    return out;
}

/* writes them into the slot's clip; called twice: just before the loop starts, and again for the last notes */
int LiveView::fillClip (te::Clip& c, double endMono)
{
    const double len = endMono - rec.start;
    Array<std::pair<double, int>> pedal;
    const auto notes = playedNotes (endMono, rec.filled ? nullptr : &pedal);
    const double q = s.autoQuantize() ? s.autoQuantizeGrid() : 0.0;
    int n = 0;
    if (auto* stc = dynamic_cast<te::StepClip*> (&c))
    {
        auto p = stc->getPattern (0);
        const int steps = p.getNumNotes();
        for (auto& x : notes)
            for (auto* ch : stc->getChannels())
                if (ch->noteNumber.get() == x.pitch)
                {
                    const int st = roundToInt (x.on * 4.0) % jmax (1, steps);
                    p.setNote (ch->getIndex(), st, true);
                    p.setVelocity (ch->getIndex(), st, jlimit (1, 127, x.vel));
                    ++n;
                    break;
                }
    }
    else if (auto* mc = dynamic_cast<te::MidiClip*> (&c))
    {
        auto& seq = mc->getSequence();
        auto* um = &s.edit->getUndoManager();
        for (auto& x : notes)
        {
            double on = x.on;
            if (q > 0) { on = std::round (on / q) * q; if (on >= len - 1.0e-6) on = 0.0; }   /* early for the next round's one: it is the one */
            const double held = x.off >= 0 ? x.off - x.on : len;
            const double dur = jlimit (1.0 / 32.0, jmax (1.0 / 32.0, len - on), held);
            te::MidiNote* there = nullptr;
            for (auto* o : seq.getNotes()) if (o->getNoteNumber() == x.pitch && std::abs (o->getStartBeat().inBeats() - on) < 1.0e-4) there = o;
            if (there == nullptr) seq.addNote (x.pitch, te::BeatPosition::fromBeats (on), te::BeatDuration::fromBeats (dur), x.vel, 0, um);
            else if (std::abs (there->getLengthBeats().inBeats() - dur) > 1.0e-3) there->setStartAndLength (there->getStartBeat(), te::BeatDuration::fromBeats (dur), um);
            ++n;
        }
        for (auto& [b, v] : pedal) seq.addControllerEvent (te::BeatPosition::fromBeats (b), 64, v << 7, um);
    }
    rec.filled = true;
    return n;
}

/* a finished audio take in its slot: exactly the bars it was recorded for, looping, following the song's tempo */
void LiveView::adoptAudio (te::Clip& c, double beats)
{
    auto* wc = dynamic_cast<te::WaveAudioClip*> (&c);
    if (wc == nullptr) return;
    const double secs = te::AudioFile (s.engine, wc->getCurrentSourceFile()).getLength();
    if (auto* sl = c.getClipSlot()) c.setName ("Take " + String (sl->getIndex() + 1));
    wc->setUsesProxy (false);
    wc->getLoopInfo().setNumBeats (secs * s.bpm() / 60.0);
    wc->setAutoTempo (true);
    wc->setPosition ({ te::TimeRange (te::TimePosition(), te::TimeDuration::fromSeconds (beats * 60.0 / s.bpm())), te::TimeDuration() });
    wc->setLoopRangeBeats ({ te::BeatPosition(), te::BeatPosition::fromBeats (beats) });
}

te::Clip* LiveView::newSlotClip (te::AudioTrack& t, int scene, double beats, const String& name)
{
    auto* sl = slot (t, scene);
    if (sl == nullptr || sl->getClip() != nullptr) return nullptr;
    const bool beat = s.isRack (t);
    auto* c = te::insertNewClip (*sl, beat ? te::TrackItem::Type::step : te::TrackItem::Type::midi, name,
                                 te::EditTimeRange (te::BeatPosition(), te::BeatDuration::fromBeats (beats)));
    if (auto* stc = dynamic_cast<te::StepClip*> (c))
    {
        stc->repeatSequence = true;
        if (auto* main = s.stepClip())
            for (auto* ch : stc->getChannels())
                if (auto* src = main->getChannels()[ch->getIndex()]) { ch->noteNumber = src->noteNumber.get(); ch->name = src->name.get(); }
        stc->getPattern (0).setNumNotes (jlimit (1, 128, roundToInt (beats * 4.0)));
    }
    return c;
}

/* 20 times a second: from "waiting for the bar" to "it loops" */
void LiveView::recTick()
{
    if (joining.first.isValid())
    {
        /* the audio take has started, a little late: onto its own beat (the engine only moves a clip that plays) */
        auto* c = te::findClipForID (*s.edit, joining.first);
        auto lh = c != nullptr ? c->getLaunchHandle() : nullptr;
        const auto n = sync();
        if (lh == nullptr || ! n) joining = {};
        else if (lh->getPlayingStatus() == te::LaunchHandle::PlayState::playing)
        {
            if (auto r = lh->getPlayedMonotonicRange()) lh->nudge (te::BeatDuration::fromBeats (jmax (0.0, r->v.getStart().inBeats() - joining.second)));
            joining = {};
        }
    }
    if (rec.scene < 0) return;
    auto* t = recTrack();
    auto* sl = t != nullptr ? slot (*t, rec.scene) : nullptr;
    if (sl == nullptr) { dropRec(); return; }
    const double bps = s.bpm() / 60.0;
    const auto now = sync();
    if (! now)
    {
        if (rec.start < 0 && Time::getMillisecondCounter() - rec.since < 3000) return;   /* the song is only just starting */
        /* STOP in the middle: what was played stays, rounded up to the bar */
        const double done = rec.start >= 0 ? rec.last.mono - rec.start : 0.0;
        if (done < 0.5) { dropRec(); return; }
        const double bar = rec.barLen, len = jmax (bar, std::ceil (done / bar - 0.02) * bar);
        clickBack();
        if (rec.audio)
        {
            for (auto* in : s.edit->getAllInputDevices())
                if (in->isRecording (sl->itemID))
                {
                    te::InputDeviceInstance::StopRecordingParameters p;
                    p.targetsToStop = { sl->itemID };
                    p.unloopedTimeToEndRecording = te::TimePosition::fromSeconds (rec.startSec + done / bps);
                    rec.scene = -1;   /* STOP while the loop was closing: its own callback has nothing left to do */
                    if (auto res = in->stopRecording (p)) for (auto* c : *res) adoptAudio (*c, len);
                    break;
                }
        }
        else
        {
            auto* c = sl->getClip() != nullptr ? sl->getClip() : newSlotClip (*t, rec.scene, len, "Take " + String (rec.scene + 1));
            if (c != nullptr && fillClip (*c, rec.start + len) == 0) c->removeFromParent();
        }
        rec = {};
        s.changed();
        return;
    }
    const auto was = rec.last;
    const bool two = rec.lastMs > 0;
    rec.last = *now;
    rec.lastMs = Time::getMillisecondCounterHiRes();
    if (rec.start < 0)
    {
        /* just after PLAY the engine may still tell the time of the last run: only a clock that is seen running counts */
        if (! two || now->mono <= was.mono || std::abs ((now->mono - was.mono) - (now->beat - was.beat)) > 0.01 || now->mono - was.mono > 1.0) return;
        const double at = bars::ceilTo (*s.edit, now->beat + 0.5);
        rec.start = now->mono + (at - now->beat);
        beginRec();
        return;
    }
    if (now->mono >= rec.start && ! rec.began) { rec.began = true; t->playSlotClips = true; }
    if (rec.len <= 0) return;
    const double end = rec.start + rec.len;
    if (rec.audio)
    {
        if (rec.closing || now->mono < end - 0.6 * bps) return;
        rec.closing = true;
        for (auto* in : s.edit->getAllInputDevices())
            if (in->isRecording (sl->itemID))
            {
                te::InputDeviceInstance::StopRecordingParameters p;
                p.targetsToStop = { sl->itemID };
                p.unloopedTimeToEndRecording = te::TimePosition::fromSeconds (rec.startSec + rec.len / bps);
                in->stopRecording (p, [me = SafePointer<LiveView> (this), end] (tl::expected<te::Clip::Array, String> res) {
                    if (me == nullptr || me->rec.scene < 0) return;
                    if (! res) me->s.say ("Audio: " + res.error());
                    else for (auto* c : *res)
                    {
                        me->adoptAudio (*c, me->rec.len);
                        /* it is a moment late: it joins its own loop where it would be by now */
                        if (auto lh = c->getLaunchHandle()) lh->play (std::nullopt);
                        me->joining = { c->itemID, end };
                    }
                    me->clickBack();
                    me->rec = {};
                    me->s.changed();
                });
                return;
            }
        dropRec();
        s.say ("The audio input stopped: nothing was recorded");
        return;
    }
    if (now->mono >= end - leadMs * 0.001 * bps && ! rec.clip.isValid())
    {
        s.edit->getUndoManager().beginNewTransaction ("record into a slot");
        auto* c = newSlotClip (*t, rec.scene, rec.len, "Take " + String (rec.scene + 1));
        if (c == nullptr) { dropRec(); return; }
        rec.clip = c->itemID;
        fillClip (*c, end);
        if (auto lh = c->getLaunchHandle()) lh->play (te::MonotonicBeat { te::BeatPosition::fromBeats (end) });
        clickBack();
        s.changed();
    }
    else if (rec.clip.isValid() && now->mono >= end + lateMs * 0.001 * bps)
    {
        auto* c = sl->getClip();
        const int n = c != nullptr ? fillClip (*c, end) : 0;
        if (n == 0 && c != nullptr) { c->removeFromParent(); s.say ("Nothing was played: the slot stays empty"); }
        else if (auto* mc = dynamic_cast<te::MidiClip*> (c)) { s.selectClip (mc); s.say (String (n) + " notes - it loops"); }
        rec = {};
        s.changed();
    }
}

/* ------------------------------------------------------------------------- the pads --- */
/* Novation's palette, the colours closest to a track's */
int LiveView::padColour (Colour c)
{
    static const int byHue[] = { 5, 9, 13, 17, 21, 29, 37, 41, 45, 49, 53, 57 };   /* every 30 degrees, red first */
    if (c.getSaturation() < 0.15f) return 3;
    return byHue[roundToInt (c.getHue() * 12.0f) % 12];
}

/* what one pad shows: status byte (90 steady, 91 flashing, 92 pulsing) and colour */
std::pair<int, int> LiveView::padLight (int i) const
{
    const auto ts = s.tracks();
    const int ti = padTrack + i % 8, sc = padScene + i / 8;
    if (ti >= ts.size()) return { 0x90, 0 };
    auto& t = *ts[ti];
    if (isRecSlot (t, sc)) return { rec.began ? 0x92 : 0x91, 5 };
    auto* sl = slot (t, sc);
    auto* c = sl != nullptr ? sl->getClip() : nullptr;
    if (c == nullptr) return { 0x90, s.selectedTrack() == &t ? 7 : 0 };   /* dim red: this pad records */
    const int col = padColour (s.colourOf (t));
    auto lh = c->getLaunchHandle();
    if (lh != nullptr && lh->getQueuedStatus().has_value()) return { 0x91, col };
    return { lh != nullptr && lh->getPlayingStatus() == te::LaunchHandle::PlayState::playing ? 0x92 : 0x90, col };
}

/* ---- PHONE LINK: a slot as the phone shows it, and a finger on it: a clip starts, a recording ends, an empty one stops its track */
char LiveView::phoneState (te::AudioTrack& t, int sc)
{
    if (isRecSlot (t, sc)) return 'r';
    auto* sl = slot (t, sc); auto* c = sl != nullptr ? sl->getClip() : nullptr;
    if (c == nullptr) return '-';
    auto lh = c->getLaunchHandle();
    if (lh != nullptr && lh->getQueuedStatus().has_value()) return 'q';
    return lh != nullptr && lh->getPlayingStatus() == te::LaunchHandle::PlayState::playing ? 'p' : 'c';
}
String LiveView::phoneName (te::AudioTrack& t, int sc) { auto* sl = slot (t, sc); auto* c = sl != nullptr ? sl->getClip() : nullptr; return c != nullptr ? (c->getName().isNotEmpty() ? c->getName() : String ("Clip")) : String(); }
void LiveView::phonePress (te::AudioTrack& t, int sc)
{
    auto* sl = slot (t, sc);
    if (isRecSlot (t, sc)) endRec();
    else if (sl != nullptr && sl->getClip() != nullptr) launch (t, sc, nextStart());
    else phoneStop (t);
    repaint();
}
void LiveView::phoneStop (te::AudioTrack& t) { stopTrack (t, s.edit->getTransport().isPlaying() ? nextStart() : Start()); repaint(); }

void LiveView::padsOn (bool on)
{
    auto& sf = surface::Shared::get();
    if (sf.clipPads.load() == on) return;
    sf.clipPads = on;
    s.toLaunchkey (MidiMessage (0xb6, 0x1d, on ? 0x02 : 0x01));   /* pads: DAW layout / drum layout */
    padSeen = sf.clipHead.load();
    lights.fill (-1);
    s.placeChordMode();   /* the pads work on an audio track, too */
}

void LiveView::showPads()
{
    scrollX = jlimit (0, maxScroll(), scrollX);
    const float edge = sceneBtn (0).getX() - 6.0f;
    if (cell (padTrack, 0).getX() < 12.0f) scrollX = padTrack * colW();
    else if (const int last = jmin (padTrack + 7, s.tracks().size() - 1); last >= 0 && cell (last, 0).getRight() > edge)
        scrollX = jmin (maxScroll(), jmin (padTrack * colW(), scrollX + (int) std::ceil (cell (last, 0).getRight() - edge)));
    repaint();
}

void LiveView::padHit (int code)
{
    const auto ts = s.tracks();
    if (code < 16)
    {
        const int ti = padTrack + code % 8, sc = padScene + code / 8;
        if (ti >= ts.size()) return;
        auto& t = *ts[ti];
        auto* sl = slot (t, sc);
        if (isRecSlot (t, sc)) endRec();
        else if (sl != nullptr && sl->getClip() != nullptr) launch (t, sc, nextStart());
        else if (s.selectedTrack() == &t) recSlot (t, sc);
        else stopTrack (t, s.edit->getTransport().isPlaying() ? nextStart() : Start());   /* an empty pad of another track stops it */
        return;
    }
    switch (code)
    {
        case 16: case 17: launchScene (jmin (numScenes - 1, padScene + code - 16)); break;
        case 18: padScene = jmax (0, padScene - 1); showPads(); break;
        case 19: padScene = jmin (numScenes - 2, padScene + 1); showPads(); break;
        case 20: padTrack = jmax (0, padTrack - 1); showPads(); break;
        case 21: padTrack = jlimit (0, jmax (0, ts.size() - 8), padTrack + 1); showPads(); break;
        default: break;
    }
}

void LiveView::padTick()
{
    auto& sf = surface::Shared::get();
    const bool here = sf.active.load() && sf.transportCCs.load();   /* a Launchkey is plugged in */
    if (padsBtn.isVisible() != here) { padsBtn.setVisible (here); repaint(); }
    padsOn (here && padsClips && isShowing());
    if (const int n = sf.handshakes.load(); n != shakeSeen)
    {
        /* plugged in again (or only just ready): the layout and all lights once more */
        shakeSeen = n;
        lights.fill (-1);
        if (sf.clipPads.load()) s.toLaunchkey (MidiMessage (0xb6, 0x1d, 0x02));
    }
    if (! sf.clipPads.load()) return;
    padTrack = jlimit (0, jmax (0, s.tracks().size() - 8), padTrack);
    for (int head = sf.clipHead.load(); padSeen != head;)
    {
        if (head - padSeen > (int) sf.clipEvents.size()) padSeen = head - (int) sf.clipEvents.size();
        padHit (sf.clipEvents[(size_t) (padSeen++) % sf.clipEvents.size()].load());
    }
    for (int i = 0; i < 16; ++i)
    {
        const auto [st, col] = padLight (i);
        const int now = (st << 8) | col;
        if (lights[(size_t) i] == now) continue;
        const int note = i < 8 ? 96 + i : 112 + i - 8;
        if ((lights[(size_t) i] >> 8) != 0x90 && st == 0x90) s.toLaunchkey (MidiMessage (0x90, note, 0));   /* ends a pulse */
        lights[(size_t) i] = now;
        s.toLaunchkey (MidiMessage (st, note, col));
    }
}

/* ------------------------------------------------------------------------- dragging --- */
te::Clip* LiveView::draggedClip (Session& s, const var& description)
{
    const auto d = description.toString();
    return d.startsWith ("clip:") ? te::findClipForID (*s.edit, te::EditItemID::fromString (d.substring (5))) : nullptr;
}

std::pair<int, int> LiveView::cellAt (Point<float> p) const
{
    if (p.x < sceneBtn (0).getX() - 6.0f)
        for (int ti = 0; ti < s.tracks().size(); ++ti)
            for (int sc = 0; sc < numScenes; ++sc)
                if (cell (ti, sc).contains (p)) return { ti, sc };
    return { -1, -1 };
}

bool LiveView::isInterestedInDragSource (const SourceDetails& d) { return d.description.toString().startsWith ("clip:"); }

void LiveView::itemDragMove (const SourceDetails& d)
{
    if (const auto at = cellAt (d.localPosition.toFloat()); at != dropAt) { dropAt = at; repaint(); }
}

void LiveView::itemDropped (const SourceDetails& d)
{
    const auto [ti, sc] = cellAt (d.localPosition.toFloat());
    dropAt = { -1, -1 };
    repaint();
    if (ti >= 0) dropClip (draggedClip (s, d.description), ti, sc, ModifierKeys::getCurrentModifiers().isCommandDown() || ModifierKeys::getCurrentModifiers().isAltDown());
}

/* from another slot: it moves (ctrl or alt: a copy); from the arrangement: a copy, the arrangement stays */
bool LiveView::dropClip (te::Clip* c, int track, int scene, bool copy)
{
    auto* t = s.tracks()[track];
    auto* sl = t != nullptr ? slot (*t, scene) : nullptr;
    if (c == nullptr || sl == nullptr || sl->getClip() == c || isRecSlot (*t, scene)) return false;
    if (! s.clipFits (*c, *t)) { s.say ("That clip cannot play on " + t->getName()); return false; }
    s.edit->getUndoManager().beginNewTransaction ("drag a clip");
    auto* from = c->getClipSlot();
    te::Clip::Ptr keep (c);
    if (s.copyClipTo (*c, *sl, 0.0) == nullptr) return false;
    if (from != nullptr && ! copy) { auto* ct = keep->getTrack(); keep->removeFromParent(); s.silence (ct); }
    s.changed();
    return true;
}

void LiveView::mouseDrag (const MouseEvent& e)
{
    if (pressed.first < 0 || e.getDistanceFromDragStart() < 6) return;
    auto* t = s.tracks()[pressed.first];
    auto* sl = t != nullptr ? slot (*t, pressed.second) : nullptr;
    auto* c = sl != nullptr ? sl->getClip() : nullptr;
    const auto r = cell (pressed.first, pressed.second);
    pressed = { -1, -1 };   /* a drag, not a launch */
    if (c == nullptr) return;
    if (auto* box = DragAndDropContainer::findParentDragContainerFor (this); box != nullptr && ! box->isDragAndDropActive())
    {
        Image im (Image::ARGB, (int) r.getWidth(), (int) r.getHeight(), true);
        Graphics g (im);
        g.setColour (s.colourOf (*t).withAlpha (0.85f));
        g.fillPath (chamfer (im.getBounds().toFloat(), 5));
        print (g, c->getName(), im.getBounds().toFloat().reduced (8, 0), Justification::centredLeft, 11.5f, theme::dark (0xff050607));
        box->startDragging ("clip:" + c->itemID.toString(), this, ScaledImage (im));
        s.say ("Drop it on a slot (ctrl: a copy), or go over TRACK at the top and drop it into the arrangement");
    }
}

/* ------------------------------------------------------------------------- self-test --- */
/* plays notes into MIDI CAPTURE like a keyboard would, and looks at the loop that comes out */
String LiveView::recSelfTest()
{
    auto& tr = s.edit->getTransport();
    auto wait = [] (int ms) { MessageManager::getInstance()->runDispatchLoopUntil (ms); };
    const double bpm0 = s.bpm();
    const auto bars0 = s.edit->state.getProperty ("d4wnSlotBars");
    s.setBpm (120);
    auto play = [this] (bool on, int note) {
        midicap::Shared::get().add (Time::getMillisecondCounterHiRes(), s.edit->getTransport().getPosition().inSeconds(), on ? 0x90 : 0x80, (uint8_t) note, on ? 100 : 0);
    };
    struct Back { LiveView& v; double bpm; var bars; ~Back() { v.s.edit->getTransport().stop (false, false); v.dropRec(); v.s.setBpm (bpm); v.s.edit->state.setProperty ("d4wnSlotBars", bars, nullptr); } } back { *this, bpm0, bars0 };
    s.edit->state.setProperty ("d4wnSlotBars", 1, nullptr);
    te::AudioTrack* synth = nullptr;
    for (auto* t : s.tracks()) if (synth == nullptr && ! s.isRack (*t) && s.isInstrumentTrack (*t)) synth = t;
    auto* drums = s.beatTrack();
    if (synth == nullptr || drums == nullptr) return "no tracks to record on";

    /* a machine without a sound card (the build servers): time stands still, only what needs no time is looked at */
    tr.play (false);
    wait (800);
    const auto t0 = sync();
    wait (300);
    const auto t1 = sync();
    const bool clock = t0 && t1 && t1->mono > t0->mono;
    tr.stop (false, false);
    if (clock) wait (4500);   /* the engine is still looking for devices just after the start, and stops for it */
    std::printf ("livegrid: recording %s\n", clock ? "is played through" : "not tested, no sound card here");
    if (! clock)
    {
        auto* c = dynamic_cast<te::MidiClip*> (newSlotClip (*synth, 5, 4, "t"));
        if (c == nullptr) return "no slot clip";
        c->getSequence().addNote (64, te::BeatPosition(), te::BeatDuration::fromBeats (1), 100, 0, nullptr);
    }
    if (clock)
    {
    for (auto* t : { synth, drums })
    {
        const String who = t == drums ? " (drums)" : " (synth)";
        const int sc = 5, note = t == drums && s.stepClip() != nullptr ? s.stepClip()->getChannels()[1]->noteNumber.get() : 64;
        tr.stop (false, false);
        const bool click0 = s.edit->clickTrackEnabled.get();
        recSlot (*t, sc);
        for (int i = 0; i < 200 && ! rec.began; ++i) wait (20);
        if (! rec.began) return "recording never began" + who;
        while (rec.scene >= 0 && rec.last.mono - rec.start < 1.0) wait (5);
        const double hit = sync() ? sync()->mono - rec.start : 0.0;
        play (true, note);
        wait (120);
        play (false, note);
        const double end = rec.start + rec.len;
        for (int i = 0; i < 300 && rec.scene >= 0; ++i) wait (10);
        if (rec.scene >= 0) return "recording never ended" + who;
        auto* c = slot (*t, sc)->getClip();
        if (c == nullptr) return "nothing in the slot" + who;
        if (std::abs (c->getLengthInBeats().inBeats() - 4.0) > 0.01) return "the loop is not one bar" + who;
        if (auto* mc = dynamic_cast<te::MidiClip*> (c))
        {
            if (mc->getSequence().getNumNotes() != 1) return "not one note, but " + String (mc->getSequence().getNumNotes());
            const double at = mc->getSequence().getNote (0)->getStartBeat().inBeats();
            const double heard = hit - s.midiTimingMs() * 0.001 * s.bpm() / 60.0;   /* the sound card's delay is taken off, as in playedNotes */
            const double want = s.autoQuantize() ? std::round (heard / s.autoQuantizeGrid()) * s.autoQuantizeGrid() : heard;
            if (std::abs (at - want) > 0.15) return "the note is at " + String (at, 3) + ", played at " + String (heard, 3);
        }
        else if (auto* stc = dynamic_cast<te::StepClip*> (c))
        {
            int set = 0;
            for (int st = 0; st < 16; ++st) set += stc->getPattern (0).getNote (1, st) ? 1 : 0;
            if (set != 1) return "drums: " + String (set) + " steps instead of one";
        }
        auto lh = c->getLaunchHandle();
        if (lh == nullptr || lh->getPlayingStatus() != te::LaunchHandle::PlayState::playing) return "it does not loop" + who;
        if (const auto n = sync()) if (std::abs (std::fmod (jmax (0.0, n->mono - end), 4.0) / 4.0 - clipPhase (*c)) > 0.1) return "the loop is not on its beat" + who;
        if (s.edit->clickTrackEnabled.get() != click0) return "the click was not put back";
    }
    /* nothing played: the slot stays empty; called off before it began: too */
    recSlot (*synth, 6);
    for (int i = 0; i < 700 && rec.scene >= 0; ++i) wait (10);
    if (slot (*synth, 6)->getClip() != nullptr) return "an empty recording left a clip";
    /* STOP in the middle keeps what was played */
    recSlot (*synth, 6);
    for (int i = 0; i < 300 && ! rec.began; ++i) wait (10);
    wait (300); play (true, 60); wait (300); play (false, 60); wait (100);
    tr.stop (false, false);
    wait (200);
    if (rec.scene >= 0 || slot (*synth, 6)->getClip() == nullptr) return "STOP lost the take";
    /* an audio input, if there is one */
    s.addAudioTrack();
    if (auto* at = s.tracks().getLast(); (wait (5000), waveInput (*at) != nullptr))
    {
        recSlot (*at, 1);
        for (int i = 0; i < 300 && ! rec.began; ++i) wait (10);
        if (! rec.began) return "audio: recording never began";
        const double end = rec.start + rec.len;
        for (int i = 0; i < 500 && rec.scene >= 0; ++i) wait (10);
        wait (400);
        auto* c = slot (*at, 1)->getClip();
        if (c == nullptr) return "audio: nothing in the slot";
        auto lh = c->getLaunchHandle();
        const auto n = sync();
        if (! n || lh->getPlayingStatus() != te::LaunchHandle::PlayState::playing) return "audio: it does not loop";
        const double want = std::fmod (n->mono - end, 4.0) / 4.0, is = clipPhase (*c);
        std::printf ("livegrid: audio input recorded, %.3f s, phase %.3f (%.3f)\n", te::AudioFile (s.engine, dynamic_cast<te::WaveAudioClip*> (c)->getCurrentSourceFile()).getLength(), is, want);
        if (std::abs (want - is) > 0.06) return "audio: the loop is not on its beat";
    }
    else std::printf ("livegrid: no audio input here\n");
    }

    /* an audio take: its bars, looping */
    {
        s.addAudioTrack();
        auto* a = s.tracks().getLast();
        const auto f = File::createTempFile ("wav");
        {
            WavAudioFormat fmt;
            std::unique_ptr<AudioFormatWriter> w (fmt.createWriterFor (new FileOutputStream (f), 48000.0, 1, 16, {}, 0));
            AudioBuffer<float> b (1, 96000);
            b.clear();
            if (w != nullptr) w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
        }
        auto wc = te::insertWaveClip (*slot (*a, 0), "t", f, { te::TimeRange (te::TimePosition::fromSeconds (7.0), te::TimeDuration::fromSeconds (2.0)), {} }, te::DeleteExistingClips::no);
        if (wc == nullptr) return "no audio clip";
        adoptAudio (*wc, 4.0);
        if (! wc->isLooping() || std::abs (wc->getLoopLengthBeats().inBeats() - 4.0) > 0.01 || std::abs (wc->getLengthInBeats().inBeats() - 4.0) > 0.01) return "an audio take is not a one bar loop";
        const int ai = s.tracks().indexOf (a), si = s.tracks().indexOf (synth);
        if (dropClip (wc.get(), si, 7, true)) return "audio went onto a synth";
        /* dragging: moved, copied, and into the arrangement */
        auto* c = slot (*synth, 5)->getClip();
        if (! dropClip (c, si, 7, true) || slot (*synth, 5)->getClip() == nullptr || slot (*synth, 7)->getClip() == nullptr) return "a copy by dragging";
        if (! dropClip (slot (*synth, 7)->getClip(), si, 4, false) || slot (*synth, 7)->getClip() != nullptr) return "a move by dragging";
        auto* moved = dynamic_cast<te::MidiClip*> (slot (*synth, 4)->getClip());
        if (moved == nullptr || moved->getSequence().getNumNotes() != 1) return "the moved clip lost its notes";
        auto* arr = s.copyClipTo (*moved, *synth, 32.0);
        if (arr == nullptr || arr->getClipSlot() != nullptr || std::abs (s.edit->tempoSequence.toBeats (arr->getPosition().getStart()).inBeats() - 32.0) > 0.01) return "into the arrangement";
        arr->removeFromParent();
        ignoreUnused (ai);
    }

    /* audio beside a new song's file is found, and still is when the song is saved into another folder */
    {
        const auto old = s.file;
        const auto wav = old.getSiblingFile ("d4wn selftest.wav");
        const auto dir = File::getSpecialLocation (File::tempDirectory).getChildFile ("d4wn-selftest-save");
        if (auto* a = dynamic_cast<te::WaveAudioClip*> (slot (*s.tracks().getLast(), 0)->getClip()))
        {
            a->getSourceFileReference().getFile().copyFileTo (wav);
            a->getSourceFileReference().setToFile (wav, te::SourceFileReference::PathStyle::alwaysRelative, false);
            if (a->getSourceFileReference().getFile() != wav) return "audio beside a new song is looked for in " + a->getSourceFileReference().getFile().getFullPathName();
            dir.createDirectory();
            s.saveTo (dir.getChildFile ("moved.d4wn"));
            const bool ok = a->getSourceFileReference().getFile().existsAsFile();
            s.file = old;
            s.edit->editFileRetriever = [old] { return old; };
            slot (*s.tracks().getLast(), 0)->getClip()->removeFromParent();
            wav.deleteFile();
            dir.deleteRecursively();
            if (! ok) return "saved into another folder, the song lost its audio";
        }
    }

    /* the pads: a Launchkey that is not there, its presses and its lights */
    {
        auto& sf = surface::Shared::get();
        const bool act = sf.active.load(), cc = sf.transportCCs.load();
        const auto src = sf.source[1].load();
        sf.active = true; sf.transportCCs = true; sf.source[1] = 77u; sf.clipPads = true;
        padSeen = sf.clipHead.load();
        padTrack = jlimit (0, jmax (0, s.tracks().size() - 8), s.tracks().indexOf (synth));
        padScene = 4;
        const int col = s.tracks().indexOf (synth) - padTrack;
        const bool pad = sf.clipPad (77u, 112 + col, true), other = sf.clipPad (78u, 112 + col, true), arrow = sf.knob (77u, 1, 106, 127);
        const int code = sf.clipEvents[(size_t) padSeen % sf.clipEvents.size()].load();
        String bad;
        if (! pad || other || ! arrow || code != 8 + col || sf.clipHead.load() - padSeen != 2) bad = "the pads are not heard";
        s.selectTrack (synth);
        if (bad.isEmpty() && padLight (8 + col).second == 0) bad = "a clip's pad is dark";
        padHit (8 + col);
        wait (100);
        auto lh = slot (*synth, 5)->getClip()->getLaunchHandle();
        if (bad.isEmpty() && lh->getPlayingStatus() != te::LaunchHandle::PlayState::playing && ! lh->getQueuedStatus()) bad = "a pad does not start its clip";
        if (bad.isEmpty() && padLight (8 + col).first == 0x90) bad = "a started clip's pad does not move";
        padHit (18);
        if (bad.isEmpty() && padScene != 3) bad = "the arrow does not move the window";
        sf.clipPads = false; sf.active = act; sf.transportCCs = cc; sf.source[1] = src;
        padScene = padTrack = 0;
        if (bad.isNotEmpty()) return bad;
    }
    return {};
}

void LiveView::demoRec()
{
    auto ts = s.tracks();
    if (ts.size() < 3) return;
    s.selectTrack (ts[2]);
    s.edit->state.setProperty ("d4wnSlotBars", 2, nullptr);
    recSlot (*ts[2], 0);
    for (int i = 0; i < 500 && ! (rec.began && rec.last.mono - rec.start > 5.0); ++i) MessageManager::getInstance()->runDispatchLoopUntil (20);
    stopTimer();
    padScene = 0;
    surface::Shared::get().clipPads = true;
    padsBtn.setVisible (true);
    placeSideButtons();
    repaint();
}
