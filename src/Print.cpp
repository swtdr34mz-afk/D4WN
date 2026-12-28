/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* LOW CUT and PRINT. LOW CUT is one button for the channel EQ's high-pass.
 * PRINT: a recording is always dry on disk. With PRINT on, every finished take is written a second time with the
 * channel's gate, EQ and compressor in it, onto a track of its own right below ("VOICE PRINT"). There those three are
 * off, so their sound is never heard twice; effects, sends and the fader come along live. The dry take stays where it
 * was, muted. */
#include "Session.h"
#include "Gate.h"
#include "StripEq.h"

static const Identifier printID ("d4wnPrint"), printOfID ("d4wnPrintOf"), cutID ("d4wnCut");

/* ------------------------------------------------------------------------------- LOW CUT --- */
float Session::lowCutOf (te::AudioTrack& t) const
{
    auto* eq = eqOf (&t);
    const float hz = eq != nullptr && eq->isEnabled() ? eq->hpFreq->getCurrentValue() : 20.0f;
    return hz > 20.5f ? hz : 0.0f;
}

void Session::setLowCut (te::AudioTrack& t, float hz)
{
    auto* eq = eqOf (&t);
    if (eq == nullptr) return;
    edit->getUndoManager().beginNewTransaction ("LOW CUT");
    if (hz > 20.5f)
    {
        t.state.setProperty (cutID, hz, nullptr);
        eq->hpFreq->setParameter (jlimit (21.0f, 500.0f, hz), sendNotification);
        eq->setEnabled (true);
        say ("LOW CUT on " + t.getName() + ": " + String (roundToInt (hz)) + " Hz (right-click: other frequencies)");
    }
    else
    {
        if (const float now = lowCutOf (t); now > 0) t.state.setProperty (cutID, now, nullptr);   /* on again: the same frequency */
        eq->hpFreq->setParameter (20.0f, sendNotification);
        say ("LOW CUT off");
    }
}

float Session::lowCutShown (te::AudioTrack& t) const
{
    const float now = lowCutOf (t);
    return now > 0 ? now : jlimit (21.0f, 500.0f, (float) t.state.getProperty (cutID, 80.0f));
}

void Session::moveLowCut (te::AudioTrack& t, float hz)
{
    auto* eq = eqOf (&t);
    if (eq == nullptr) return;
    hz = jlimit (21.0f, 500.0f, hz);
    t.state.setProperty (cutID, hz, nullptr);
    eq->hpFreq->setParameter (hz, sendNotification);
    if (! eq->isEnabled()) eq->setEnabled (true);
}

void Session::toggleLowCut (te::AudioTrack& t)
{
    setLowCut (t, lowCutOf (t) > 0 ? 0.0f : lowCutShown (t));
}

/* --------------------------------------------------------------------------------- PRINT --- */
bool Session::canPrint (te::AudioTrack& t) const
{
    return ! isInstrumentTrack (t) && ! isRack (t) && ! isReturnTrack (t) && ! t.state.hasProperty (printOfID);
}

bool Session::isPrinting (te::AudioTrack& t) const { return (bool) t.state.getProperty (printID, false); }

void Session::setPrinting (te::AudioTrack& t, bool on)
{
    t.state.setProperty (printID, on, nullptr);
    say (on ? "PRINT on: new takes also land with gate, EQ and COMP in them, on their own track below. The dry take stays, muted"
            : "PRINT off: takes are recorded dry, the channel's sound stays adjustable");
}

/* the file with the channel's gate, EQ and compressor in it; an empty file if there is nothing to print or it failed */
File Session::printedFile (te::AudioTrack& t, const File& source, String& what) const
{
    /* the plugins in the order they stand in; copies, because the real ones are playing */
    OwnedArray<te::Plugin::Ptr> chain;
    StringArray names;
    auto* comp = compOf (&t);
    for (auto* p : t.pluginList)
    {
        const bool gate = dynamic_cast<GatePlugin*> (p) != nullptr, eq = p == eqOf (&t), cmp = p == comp, pre = dynamic_cast<PrePlugin*> (p) != nullptr;
        if (! (gate || eq || cmp || pre) || ! p->isEnabled()) continue;
        if (eq && eqOf (&t)->isLent()) continue;               /* it is off, AUTO GAIN only listens there */
        if (cmp && sidechainOf (t) != nullptr) continue;       /* it ducks under another track: that is mixing, not the voice */
        auto st = p->state.createCopy();
        st.removeProperty (te::IDs::id, nullptr);
        if (auto copy = engine.getPluginManager().createNewPlugin (*edit, st))
        {
            chain.add (new te::Plugin::Ptr (copy));
            names.add (pre ? "PRE" : gate ? "GATE" : eq ? "EQ" : "COMP");
        }
    }
    what = names.joinIntoString (", ");
    if (chain.isEmpty()) return {};

    AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<AudioFormatReader> in (fm.createReaderFor (source));
    if (in == nullptr || in->lengthInSamples <= 0 || in->numChannels < 1) return {};
    const int nch = jmin (2, (int) in->numChannels), block = 512;
    const double sr = in->sampleRate;
    auto out = source.getSiblingFile (source.getFileNameWithoutExtension() + " PRINT.wav").getNonexistentSibling();
    auto os = out.createOutputStream();
    if (os == nullptr) return {};
    std::unique_ptr<AudioFormatWriter> w (WavAudioFormat().createWriterFor (os.get(), sr, (unsigned) nch, 24, {}, 0));
    if (w == nullptr) return {};
    os.release();

    for (auto* p : chain) (*p)->baseClassInitialise ({ te::TimePosition(), sr, block });
    AudioBuffer<float> b (2, block);
    bool ok = true;
    for (int64 at = 0; ok && at < in->lengthInSamples; at += block)
    {
        const int n = (int) jmin ((int64) block, in->lengthInSamples - at);
        b.clear();
        ok = in->read (&b, 0, n, at, true, true);
        if (nch == 1) b.copyFrom (1, 0, b, 0, 0, n);
        const auto start = te::TimePosition::fromSeconds ((double) at / sr);
        te::PluginRenderContext rc (&b, 0, n, nullptr, 0.0, { start, te::TimeDuration::fromSeconds (n / sr) }, true, false, true, true);
        for (auto* p : chain) (*p)->applyToBuffer (rc);
        ok = ok && w->writeFromAudioSampleBuffer (b, 0, n);
    }
    for (auto* p : chain) (*p)->baseClassDeinitialise();
    w.reset();
    if (! ok) { out.deleteFile(); return {}; }
    return out;
}

te::AudioTrack* Session::printTrackOf (te::AudioTrack& t, bool make)
{
    const String id = t.itemID.toString();
    for (auto* x : tracks()) if (x->state.getProperty (printOfID).toString() == id) return x;
    if (! make) return nullptr;
    /* a copy of the channel: fader, sends, group and effects sound the same; what is in the recording now is off */
    auto copy = edit->copyTrack (&t, after (t));
    auto* nt = dynamic_cast<te::AudioTrack*> (copy.get());
    if (nt == nullptr) return nullptr;
    auto clips = nt->getClips();
    for (int i = clips.size(); --i >= 0;) clips[i]->removeFromParent();
    for (int i = nt->state.getNumProperties(); --i >= 0;)      /* no input, not printing itself, no takes, no ASSIST */
        if (const auto n = nt->state.getPropertyName (i); n.toString().startsWith ("d4wn") && n.toString() != "d4wnVca") nt->state.removeProperty (n, nullptr);
    nt->state.setProperty (printOfID, id, nullptr);
    nt->setName (t.getName() + " PRINT");
    nt->setMute (false);
    nt->setSolo (t.isSolo (false));
    if (auto* g = gateOf (nt)) g->setEnabled (false);
    if (auto* g = preOf (nt)) for (int i = 0; i < PrePlugin::count; ++i) g->par[i]->setParameter (i == PrePlugin::GATE ? PrePlugin::gateOff : 0.0f, sendNotification);
    if (auto* e = eqOf (nt))      /* flat, too: switched on later it must not cut a second time */
    {
        e->setEnabled (false);
        e->hpFreq->setParameter (20.0f, sendNotification);
        for (auto& g : { e->loGain, e->midGain1, e->midGain2, e->hiGain }) g->setParameter (0.0f, sendNotification);
        for (auto& f : e->follow) f->setParameter (0.0f, sendNotification);
    }
    if (auto* c = compOf (nt); c != nullptr && sidechainOf (t) == nullptr) c->setEnabled (false);
    return nt;
}

bool Session::printClip (te::WaveAudioClip& c)
{
    auto* t = dynamic_cast<te::AudioTrack*> (c.getTrack());
    if (t == nullptr) return false;
    String what;
    const auto out = printedFile (*t, c.getCurrentSourceFile(), what);
    if (out == File())
    {
        say (what.isEmpty() ? "PRINT: gate, EQ and COMP are off on " + t->getName() + " - the take stays as it is"
                            : "PRINT did not work this time - the dry take is there and plays");
        return false;
    }
    edit->getUndoManager().beginNewTransaction ("PRINT");
    auto* nt = printTrackOf (*t, true);
    if (nt == nullptr) { out.deleteFile(); return false; }
    const auto pos = c.getPosition();
    nt->deleteRegion (pos.time, nullptr);                      /* a new take replaces the printed one there */
    auto nc = nt->insertWaveClip (c.getName(), out, pos, false);
    if (nc == nullptr) { out.deleteFile(); return false; }
    c.setMuted (true);
    say ("PRINT: the take with " + what + " in it plays on " + nt->getName() + ", the dry one is kept, muted, on " + t->getName());
    changed();
    return true;
}

/* after a recording: every new audio take of a track with PRINT on */
void Session::printTakes()
{
    if (edit == nullptr) return;
    Array<te::WaveAudioClip*> fresh;
    for (auto* t : tracks())
        if (isPrinting (*t) && canPrint (*t))
            for (auto* c : t->getClips())
                if (auto* w = dynamic_cast<te::WaveAudioClip*> (c))
                    if (! recBefore.contains (c->itemID.toString()) && ! c->isMuted()) fresh.add (w);
    /* several rounds of a loop: in the order they were played, so the newest is what is heard */
    std::sort (fresh.begin(), fresh.end(), [] (te::WaveAudioClip* x, te::WaveAudioClip* y) { return x->itemID.getRawID() < y->itemID.getRawID(); });
    for (auto* w : fresh) { recBefore.add (w->itemID.toString()); printClip (*w); }
}
