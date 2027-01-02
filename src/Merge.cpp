/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* MERGE (Ctrl+J, the button above the song, the GLUE tool): the selected clips become one, track by track.
 * MIDI: one clip with the notes of all. Audio: two halves of one cut simply heal; anything else is written into one new
 * file in the song's "Bounces" folder, from the start of the first clip to the end of the last one. In it is what
 * belongs to the clips (gain, fades, speed, pitch, CLIP FX); the gaps are silence. The channel (its plugins, fader, pan)
 * is not in it and goes on working live, so it sounds as before. The old files stay on disk, UNDO brings the clips back. */
#include "Session.h"

/* the audio clips of a selection that can be heard, track by track, from left to right */
static std::vector<Array<te::Clip*>> audioByTrack (const Array<te::Clip*>& cs)
{
    std::vector<Array<te::Clip*>> out;
    for (auto* c : cs)
    {
        if (dynamic_cast<te::AudioClipBase*> (c) == nullptr || c->isMuted() || c->getClipTrack() == nullptr) continue;
        auto it = std::find_if (out.begin(), out.end(), [&] (auto& g) { return g[0]->getClipTrack() == c->getClipTrack(); });
        if (it == out.end()) out.push_back ({ c }); else it->add (c);
    }
    return out;
}

int Session::mergeable() const
{
    if (clipSel.size() < 2 || edit == nullptr) return 0;
    int n = 0, midi = 0;
    const auto cs = selectedClips();
    for (auto* c : cs) midi += dynamic_cast<te::MidiClip*> (c) != nullptr;
    if (midi > 1) n += midi;
    for (auto& g : audioByTrack (cs)) if (g.size() > 1) n += g.size();
    return n;
}

void Session::glueClips()
{
    const auto cs = selectedClips();
    Array<te::MidiClip*> mcs;
    for (auto* c : cs) if (auto* m = dynamic_cast<te::MidiClip*> (c)) mcs.add (m);
    const auto audio = audioByTrack (cs);
    bool any = false;
    if (mcs.size() > 1)
    {
        auto r = te::mergeMidiClips (mcs);
        if (! r.wasOk()) Logger::writeToLog ("glue: " + r.getErrorMessage());
        clipSel.clear();
        any = true;
        changed();
    }
    for (auto& g : audio) if (g.size() > 1) { mergeAudio (g); any = true; }
    if (! any) say ("MERGE: select two or more clips on one track first (Shift+click, or draw a frame around them)");
}

bool Session::mergeAudio (Array<te::Clip*> cs)
{
    for (int i = cs.size(); --i >= 0;) if (dynamic_cast<te::AudioClipBase*> (cs[i]) == nullptr || cs[i]->isMuted()) cs.remove (i);
    if (cs.size() < 2) return false;
    if (exporting() && mergeEdits.empty()) { say ("MERGE: wait until the export is done"); return true; }
    auto byStart = [] (te::Clip* a, te::Clip* b) { return a->getPosition().getStart() < b->getPosition().getStart(); };
    std::stable_sort (cs.begin(), cs.end(), byStart);
    const int count = cs.size();
    auto& um = edit->getUndoManager();
    um.beginNewTransaction ("Merge clips");
    for (int i = 0; i + 1 < cs.size();) if (healHalves (*cs[i], *cs[i + 1])) cs.remove (i + 1); else ++i;
    if (cs.size() == 1)
    {
        selectOnly (cs[0]);
        say ("MERGED: " + String (count) + " pieces of one take are one clip again");
        return true;
    }

    /* an edit of its own with copies of just these clips: nothing of the song is touched until the file is there */
    edit->flushState();                                          /* the CLIP FX as they stand now */
    auto side = te::Edit::createSingleTrackEdit (engine, te::Edit::forRendering);
    auto* on = side != nullptr ? te::getFirstAudioTrack (*side) : nullptr;
    if (on == nullptr) return false;
    side->setTempDirectory (edit->getTempDirectory (false));     /* stretched audio is there already */
    side->editFileRetriever = [f = edit->editFileRetriever()] { return f; };   /* the song's files are found from where the song is */
    if (edit->filePathResolver) side->filePathResolver = edit->filePathResolver;
    side->tempoSequence.copyFrom (edit->tempoSequence);
    side->pitchSequence.copyFrom (edit->pitchSequence);
    struct Was { te::EditItemID id; te::ClipPosition pos; };
    std::vector<Was> was;
    double rate = 0; bool sameRate = true;                       /* the files' own rate if they share one: then no sample is touched */
    bool follows = true;                                         /* all of them go along with the tempo: so does the new one */
    auto start = cs[0]->getPosition().getStart(), end = cs[0]->getPosition().getEnd();
    for (auto* c : cs)
    {
        auto* a = dynamic_cast<te::AudioClipBase*> (c);
        auto copy = te::insertClipCopy (*on, te::ClipCopy::fromClip (*c)); if (copy == nullptr) return false;
        /* warped: that edit makes no such files, so its copy plays the one the song has (or is about to have) */
        if (const auto made = a->getWarpTime() ? madeFile (*a) : File(); made != File())
            if (auto* w = dynamic_cast<te::WaveAudioClip*> (copy)) { w->setWarpTime (false); w->getSourceFileReference().setToFile (made, te::SourceFileReference::PathStyle::alwaysAbsolute, false); }
        was.push_back ({ c->itemID, c->getPosition() });
        start = jmin (start, c->getPosition().getStart());
        end = jmax (end, c->getPosition().getEnd());
        const double r = te::AudioFile (engine, c->getSourceFileReference().getFile()).getSampleRate();
        sameRate = sameRate && (rate <= 0 || std::abs (r - rate) < 1.0);
        rate = jmax (rate, r);
        follows = follows && a->getAutoTempo();
    }
    on->pluginList.clear();                                      /* no fader, no pan: the channel plays them on */
    const auto name = cs[0]->getName();
    auto& ts = edit->tempoSequence;
    const auto nearEnd = end - te::TimeDuration::fromSeconds (1.0e-3);   /* one tempo from start to end, or it stays in seconds */
    follows = follows && std::abs (ts.getBpmAt (start) - ts.getBpmAt (nearEnd)) < 1.0e-6 && &ts.getTempoAt (start) == &ts.getTempoAt (nearEnd);

    auto f = file.getParentDirectory().getChildFile ("Bounces").getChildFile (File::createLegalFileName (name).substring (0, 60).trim() + " MERGED " + Time::getCurrentTime().formatted ("%H%M%S") + ".wav").getNonexistentSibling();
    for (auto& j : renderQueue) if (j.p.destFile == f) f = f.getSiblingFile (f.getFileNameWithoutExtension() + " " + String (renderQueue.size() + 1) + ".wav");
    te::Renderer::Parameters p (*side);
    static WavAudioFormat wav;
    p.audioFormat = &wav;
    p.bitDepth = 32;
    p.destFile = f;
    p.sampleRateForAudio = sameRate && rate >= 44100.0 ? rate : jmax (44100.0, rate, engine.getDeviceManager().getSampleRate());
    p.blockSizeForAudio = 512;
    p.usePlugins = true;                                         /* the CLIP FX */
    p.useMasterPlugins = false;
    p.checkNodesForAudio = false;
    p.time = { start, end };
    p.endAllowance = {};
    mergeEdits.push_back (std::move (side));
    renderQueue.push_back ({ p, [this, was, start, end, follows, count, first = cs[0]->itemID] (const File& out) {
        Array<te::Clip*> old;
        for (auto& w : was)
        {
            auto* c = te::findClipForID (*edit, w.id);
            if (c == nullptr || c->getPosition() != w.pos) { out.deleteFile(); say ("MERGE: the clips were changed meanwhile, so they stay as they are"); return; }
            old.add (c);
        }
        auto* one = te::findClipForID (*edit, first);
        auto* ct = one->getClipTrack();
        edit->getUndoManager().beginNewTransaction ("Merge clips");
        const auto colour = one->state.getPropertyAsValue (te::IDs::colour, nullptr).getValue();
        const auto title = one->getName(); const auto paint = one->state["d4wnCol"];
        for (auto* c : old) c->removeFromParent();
        auto nc = te::insertWaveClip (*ct, title, out, { { start, end }, te::TimeDuration() }, te::DeleteExistingClips::no);
        if (nc == nullptr) { edit->getUndoManager().undoCurrentTransactionOnly(); say ("MERGE did not work this time - your clips are as they were"); changed(); return; }
        if (! colour.isVoid()) nc->state.setProperty (te::IDs::colour, colour, &edit->getUndoManager());
        if (! paint.isVoid()) nc->state.setProperty ("d4wnCol", paint, &edit->getUndoManager());
        if (follows)
        {
            const auto len = nc->getPosition();
            nc->getLoopInfo().setNumBeats ((end - start).inSeconds() * edit->tempoSequence.getBpmAt (start) / 60.0);
            nc->setAutoTempo (true);
            nc->setPosition (len);
        }
        selectOnly (nc.get());
        say ("MERGED: " + String (count) + " clips are one now (Ctrl+Z brings them back)");
    }, "MERGE" });
    nextRender();
    return true;
}
