/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* BL1ND: two mixes, equally loud, in random order - you only hear them. Mix versions A and B of the song (a piece of it
   is rendered from both: with live switching the faders would give it away), or any two files. src/Blind.h has the rules. */
#pragma once
#include "../Blind.h"
#include "../Loudness.h"
#include "../Session.h"
#include "Theme.h"

/* both mixes run side by side from memory; switching is a crossfade of 12 ms at the same place in the song */
struct BlindPlayer : AudioSource
{
    AudioBuffer<float> mix[2];
    double rate = 44100.0;
    std::atomic<int> hear { 0 };
    std::atomic<bool> running { false };
    std::atomic<double> place { 0.0 };                  /* 0..1, for the line */
    double at = 0.0, step = 1.0;
    float blend = 0.0f, level = 0.0f, fade = 0.002f;
    int length() const { return jmin (mix[0].getNumSamples(), mix[1].getNumSamples()); }
    void prepareToPlay (int, double sr) override { step = rate / jmax (1.0, sr); fade = (float) (1.0 / (0.012 * jmax (1.0, sr))); }
    void releaseResources() override {}
    void getNextAudioBlock (const AudioSourceChannelInfo& info) override
    {
        info.clearActiveBufferRegion();
        const int n = length(), seam = (int) (rate * 0.02);
        if (n < seam * 4 || info.buffer == nullptr) return;
        const float to = (float) hear.load(), on = running.load() ? 1.0f : 0.0f;
        const int chans = jmin (2, info.buffer->getNumChannels());
        auto read = [&] (int m, int c, double p) {
            const int i = (int) p; const float f = (float) (p - i);
            const float* d = mix[m].getReadPointer (c);
            return d[i] + (d[jmin (n - 1, i + 1)] - d[i]) * f;
        };
        for (int k = 0; k < info.numSamples; ++k)
        {
            blend += jlimit (-fade, fade, to - blend);
            level += jlimit (-fade, fade, on - level);
            if (level <= 0.0f && on <= 0.0f) break;
            for (int c = 0; c < chans; ++c)
            {
                auto both = [&] (double p) { return (blend < 1.0f ? read (0, c, p) * (1.0f - blend) : 0.0f) + (blend > 0.0f ? read (1, c, p) * blend : 0.0f); };
                float v = both (at);
                if (at > n - seam) { const float x = (float) ((at - (n - seam)) / seam); v = v * (1.0f - x) + both (at - (n - seam)) * x; }   /* round again without a click */
                info.buffer->setSample (c, info.startSample + k, std::isfinite (v) ? jlimit (-1.0f, 1.0f, v * level) : 0.0f);
            }
            at += step;
            if (at >= n - 1) at -= n - 1 - seam;
        }
        place = at / n;
    }
};

class BlindWindow : public Component, private Timer
{
public:
    explicit BlindWindow (Session& se) : s (se), game ((uint32_t) Random::getSystemRandom().nextInt())
    {
        fm.registerBasicFormats();
        setWantsKeyboardFocus (true);
        for (int i = 0; i < 2; ++i)
        {
            auto* b = listen.add (new CapButton (String (i + 1), (uint32) (1700 + i)));
            b->textHeight = 40.0f;
            b->isOn = [this, i] { return phase == play && button == i && player.running.load(); };
            b->onClick = [this, i] { hearButton (i); };
            addChildComponent (b);
        }
        const char* names[] = { "1 IS BETTER", "NO DIFFERENCE", "2 IS BETTER" };
        for (int i = 0; i < 3; ++i)
        {
            auto* b = vote.add (new CapButton (names[i], (uint32) (1710 + i)));
            b->textHeight = 11.5f;
            b->onClick = [this, i] { choose (i == 0 ? BlindGame::first : i == 1 ? BlindGame::same : BlindGame::second); };
            addChildComponent (b);
        }
        for (auto* b : { &keep, &more, &files, &close }) { b->textHeight = 11.0f; addChildComponent (b); }
        close.onClick = [this] { shut(); };
        files.onClick = [this] { chooseFiles(); };
        more.onClick = [this] { game.more(); nextRound(); };
        keep.onClick = [this] { if (! fromFiles && game.winner() >= 0) { s.selectMixVersion (game.winner()); s.say (String ("Mix version ") + (game.winner() == 0 ? "A" : "B") + " it is"); } shut(); };
        out.setSource (&player);
        s.engine.getDeviceManager().deviceManager.addAudioCallback (&out);
        startTimerHz (30);
    }
    ~BlindWindow() override
    {
        s.engine.getDeviceManager().deviceManager.removeAudioCallback (&out);
        out.setSource (nullptr);
        giveBack();
    }
    std::function<void()> onClosed;                     /* the owner deletes it once the click is over */

    void open (Component& over)
    {
        owner = &over;
        const auto a = over.getTopLevelComponent()->getScreenBounds();
        setBounds (a.withSizeKeepingCentre (jmin (620, a.getWidth() - 16), jmin (376, a.getHeight() - 16)));
        addToDesktop (ComponentPeer::windowIsTemporary, nullptr);
        setVisible (true);
        toFront (true);
        grabKeyboardFocus();
    }

    /* the song's two mix versions: the loop, or 24 seconds from the playhead (from the start if nothing is left) */
    void compareVersions()
    {
        fromFiles = false;
        back = s.mixVersion();
        const int other = 1 - back;
        auto& tr = s.edit->getTransport();
        const double at = tr.getPosition().inSeconds(), end = s.edit->getLength().inSeconds();
        tr.stop (false, true);
        if (s.exporting()) { fail ("An export is running. Try again when it is done."); return; }
        if (! s.hasMixVersion (other)) { fail ("There is only one mix so far. Press " + String (other == 0 ? "A" : "B") + " under MIX VERSION, change something, then come back - or compare two files."); return; }
        if (end < 1.0) { fail ("The song is empty."); return; }
        double from = at, len = 24.0;
        if (tr.looping && tr.getLoopRange().getLength().inSeconds() > 1.0) { from = tr.getLoopRange().getStart().inSeconds(); len = jmin (60.0, tr.getLoopRange().getLength().inSeconds()); }
        else if (end - from < 8.0) from = 0.0;
        len = jmin (len, end - from);
        if (len < 0.5) { from = 0.0; len = jmin (24.0, end); }
        lead = jmin (4.0, from);                        /* played before the piece, cut off after: reverbs and compressors are settled */
        const te::TimeRange range (te::TimePosition::fromSeconds (from - lead), te::TimePosition::fromSeconds (from + len));
        for (int i = 0; i < 2; ++i) piece[i] = File::getSpecialLocation (File::tempDirectory).getChildFile ("d4wn-bl1nd-" + String (i + 1) + "-" + Uuid().toString() + ".wav");
        phase = working;
        note = "Rendering both mixes";
        show();
        stretch = range;
        renderMix (back, 1);
    }
    /* one after the other: the second mix is put on when the first render has let go of the song */
    void renderMix (int which, int then)
    {
        s.renderPiece (piece[which], stretch, [sp = Component::SafePointer<BlindWindow> (this), then] (const File&) { if (sp != nullptr) sp->stage = then; });
    }
    void nextStage()
    {
        if (stage == 0 || s.exporting()) return;
        if (std::exchange (stage, 0) == 1) { const int other = 1 - back; s.selectMixVersion (other); renderMix (other, 2); return; }
        giveBack();
        load (piece[0], piece[1], lead, 60.0);
    }

    /* two finished files: a minute from the same place (a quarter in, where most songs are up and running) */
    void compareFiles (const File& a, const File& b)
    {
        s.edit->getTransport().stop (false, false);
        fromFiles = true;
        title[0] = a.getFileName(); title[1] = b.getFileName();
        std::unique_ptr<AudioFormatReader> r (fm.createReaderFor (a));
        const double secs = r != nullptr && r->sampleRate > 0 ? (double) r->lengthInSamples / r->sampleRate : 0.0;
        load (a, b, secs > 90.0 ? secs * 0.25 : 0.0, 60.0);
    }

    /* for the self-test */
    enum Phase { idle, working, play, result };
    Phase phase = idle;
    BlindPlayer player;
    BlindGame game;
    String note;
    float loudness[2] { -70, -70 };
    bool keyPressed (const KeyPress& k) override
    {
        if (k == KeyPress::escapeKey) { shut(); return true; }
        if (phase != play) return true;
        const auto c = k.getTextCharacter();
        if (c == '1' || k == KeyPress::leftKey) hearButton (0);
        else if (c == '2' || k == KeyPress::rightKey) hearButton (1);
        else if (k == KeyPress::spaceKey) hearButton (1 - button);
        else if (k == KeyPress::returnKey) choose (button == 0 ? BlindGame::first : BlindGame::second);
        else if (c == '0') choose (BlindGame::same);
        return true;                                    /* nothing here reaches the song */
    }
    bool ready() const { return heard[0] > 0.8 && heard[1] > 0.8; }

    void paint (Graphics& g) override
    {
        using namespace theme;
        auto r = getLocalBounds().toFloat();
        g.fillAll (dark (0xff0c0d10));
        g.setColour (GLOW.withAlpha (0.45f)); g.drawRect (r, 1.0f);
        print (g, "BL1ND", { 24, 16, 200, 30 }, Justification::centredLeft, 22.0f, TEXT);
        auto body = r.reduced (24, 0).withTrimmedTop (56).withTrimmedBottom (66);
        if (phase == play)
        {
            print (g, "ROUND " + String (game.round() + 1) + " / " + String (game.rounds()), { r.getWidth() - 224, 16, 200, 30 }, Justification::centredRight, 13.0f, GLOW);
            print (g, "Same place, same loudness, random order. Which one is better?", body.removeFromTop (20), Justification::centredLeft, 12.5f, DIM);
            const float y = (float) listen[0]->getBottom() + 16.0f, w = r.getWidth() - 48.0f;
            g.setColour (Colour (0xff1c1f25)); g.fillRect (24.0f, y, w, 3.0f);
            g.setColour (GLOW); g.fillRect (24.0f, y, w * (float) jlimit (0.0, 1.0, player.place.load()), 3.0f);
            print (g, ready() ? "1 / 2 or SPACE: switch      RETURN: the one you hear is better      0: no difference" : "Listen to both first", { 24, y + 10, w, 18 }, Justification::centredLeft, 10.0f, DIM);
        }
        else if (phase == result)
        {
            const int w = game.winner();
            print (g, w < 0 ? String ("NO WINNER") : fromFiles ? title[w] : String (w == 0 ? "MIX A" : "MIX B"), body.removeFromTop (52), Justification::centredLeft, 34.0f, w < 0 ? TEXT : GLOW);
            const int all = jmax (1, game.votes[0] + game.votes[1] + game.draws);
            const String names[] = { fromFiles ? title[0] : String ("A"), fromFiles ? title[1] : String ("B"), "no difference" };
            const int n[] = { game.votes[0], game.votes[1], game.draws };
            const float nameW = fromFiles ? 190.0f : 100.0f;
            for (int i = 0; i < 3; ++i)
            {
                auto row = body.removeFromTop (26);
                print (g, names[i], row.removeFromLeft (nameW), Justification::centredLeft, 12.0f, i == w ? TEXT : DIM);
                print (g, String (n[i]), row.removeFromRight (30), Justification::centredRight, 13.0f, TEXT);
                auto bar = row.withSizeKeepingCentre (row.getWidth(), 8.0f);
                g.setColour (Colour (0xff1c1f25)); g.fillRect (bar);
                g.setColour (i == w ? GLOW : Colour (0xff5a6068)); g.fillRect (bar.withWidth (bar.getWidth() * (float) n[i] / (float) all));
            }
            body.removeFromTop (12);
            const float d = loudness[1] - loudness[0];
            String t (game.verdict());
            t << "\n\n" << (std::abs (d) < 0.3f ? String ("Both were equally loud from the start.")
                                                 : (fromFiles ? title[d > 0 ? 1 : 0] : String (d > 0 ? "B" : "A")) + " was " + String (std::abs (d), 1) + " dB louder. That was evened out here, because louder nearly always sounds better.");
            lines (g, t, body);
        }
        else
        {
            lines (g, phase == working ? note + String ("....").substring (0, (int) (Time::getMillisecondCounter() / 400 % 4)) : note, body);
        }
    }
    void resized() override
    {
        auto r = getLocalBounds().reduced (24, 0);
        auto foot = r.removeFromBottom (58).withTrimmedBottom (24);
        close.setBounds (foot.removeFromRight (90)); foot.removeFromRight (8);
        files.setBounds (foot.removeFromRight (120)); foot.removeFromRight (8);
        more.setBounds (foot.removeFromRight (100)); foot.removeFromRight (8);
        keep.setBounds (foot.removeFromLeft (110));
        auto big = r.withTrimmedTop (86).withHeight (110);
        listen[0]->setBounds (big.removeFromLeft (big.getWidth() / 2 - 6)); big.removeFromLeft (12);
        listen[1]->setBounds (big);
        auto v = r.withTrimmedTop (86 + 110 + 52).withHeight (34);
        const int w = (v.getWidth() - 16) / 3;
        for (auto* b : vote) { b->setBounds (v.removeFromLeft (w)); v.removeFromLeft (8); }
    }
    void mouseDown (const MouseEvent& e) override { dragger.startDraggingComponent (this, e); }
    void mouseDrag (const MouseEvent& e) override { dragger.dragComponent (this, e, nullptr); }

private:
    Session& s;
    AudioFormatManager fm;
    AudioSourcePlayer out;
    OwnedArray<CapButton> listen, vote;
    CapButton keep { "KEEP IT", 1720 }, more { "SIX MORE", 1721 }, files { "TWO FILES ...", 1722 }, close { "CLOSE", 1723 };
    std::unique_ptr<FileChooser> chooser;
    Component::SafePointer<Component> owner;
    ComponentDragger dragger;
    File piece[2];
    String title[2];
    double lead = 0.0, heard[2] { 0, 0 };
    int button = 0, back = -1;
    uint32 lastTick = 0;
    bool fromFiles = false, closing = false;

    static void lines (Graphics& g, const String& t, Rectangle<float> r)
    {
        AttributedString a;
        a.append (t, theme::font (13.0f), theme::TEXT);
        a.setLineSpacing (3.0f);
        a.setWordWrap (AttributedString::byWord);
        a.draw (g, r);
    }
    void show()
    {
        for (auto* b : listen) b->setVisible (phase == play);
        for (auto* b : vote) b->setVisible (phase == play);
        keep.setVisible (phase == result && ! fromFiles && game.winner() >= 0);
        keep.text = game.winner() == 0 ? "KEEP A" : "KEEP B";
        more.setVisible (phase == result);
        files.setVisible (phase == idle || phase == result);
        close.setVisible (true);
        repaint();
    }
    void fail (const String& why) { phase = idle; note = why; show(); }
    /* the song gets its own mix version back, whatever happens */
    void giveBack()
    {
        if (phase == working && ! fromFiles && s.exporting()) s.cancelExport();
        if (back >= 0 && s.mixVersion() != back) s.selectMixVersion (back);
        back = -1;
        if (phase != working) for (auto& f : piece) if (f != File()) { f.deleteFile(); f = File(); }
    }
    void shut()
    {
        if (closing) return;
        closing = true;
        player.running = false;
        giveBack();
        for (auto& f : piece) if (f != File()) f.deleteFile();
        stopTimer();
        setVisible (false);
        if (onClosed) onClosed();
    }
    void chooseFiles()
    {
        player.running = false;
        chooser = std::make_unique<FileChooser> ("Two mixes of the same song", File(), "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg");
        chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::canSelectMultipleItems, [this] (const FileChooser& f) {
            auto r = f.getResults();
            if (r.size() == 0) return;
            if (r.size() != 2) { fail ("Pick exactly two files (hold CTRL or CMD for the second one)."); return; }
            compareFiles (r[0], r[1]);
        });
    }

    bool read (const File& f, double from, double secs, double wantRate, AudioBuffer<float>& into, double& rate)
    {
        std::unique_ptr<AudioFormatReader> r (fm.createReaderFor (f));
        if (r == nullptr || r->sampleRate < 1000.0 || r->numChannels < 1) return false;
        const int64 start = (int64) (from * r->sampleRate);
        const int n = (int) jmin ((int64) (secs * r->sampleRate), r->lengthInSamples - start);
        if (n < (int) (r->sampleRate * 0.4)) return false;
        AudioBuffer<float> b (2, n);
        b.clear();
        if (! r->read (&b, 0, n, start, true, true)) return false;
        if (r->numChannels == 1) b.copyFrom (1, 0, b, 0, 0, n);
        rate = r->sampleRate;
        if (wantRate > 0 && std::abs (wantRate - rate) > 0.5)
        {
            const double ratio = rate / wantRate;
            AudioBuffer<float> x (2, (int) ((n - 8) / ratio));
            for (int c = 0; c < 2; ++c) { LagrangeInterpolator li; li.process (ratio, b.getReadPointer (c), x.getWritePointer (c), x.getNumSamples()); }
            b = std::move (x);
            rate = wantRate;
        }
        into = std::move (b);
        return true;
    }
    void load (const File& a, const File& b, double from, double secs)
    {
        player.running = false;
        phase = idle;
        AudioBuffer<float> x, y;
        double ra = 0, rb = 0;
        if (! read (a, from, secs, 0.0, x, ra)) { fail (fromFiles ? a.getFileName() + " can't be read, or it is too short." : String ("Mix A could not be rendered.")); return; }
        if (! read (b, from, secs, ra, y, rb)) { fail (fromFiles ? b.getFileName() + " can't be read, or it is shorter than the other one." : String ("Mix B could not be rendered.")); return; }
        for (auto& f : piece) if (f != File()) { f.deleteFile(); f = File(); }
        const int n = jmin (x.getNumSamples(), y.getNumSamples());
        float diff = 0.0f;
        for (int c = 0; c < 2; ++c) for (int i = 0; i < n; ++i) diff = jmax (diff, std::abs (x.getSample (c, i) - y.getSample (c, i)));
        AudioBuffer<float>* m[] = { &x, &y };
        for (int i = 0; i < 2; ++i)
        {
            auto meter = std::make_unique<LoudnessMeter>();
            meter->prepare (ra);
            meter->process (m[i]->getReadPointer (0), m[i]->getReadPointer (1), n);
            loudness[i] = meter->integrated();
            if (loudness[i] <= -69.0f) { fail ((fromFiles ? title[i] : String (i == 0 ? "Mix A" : "Mix B")) + " is silent here. Pick another place in the song."); return; }
        }
        if (diff < 1.0e-4f) { fail ("Both sound exactly the same here. Change something in one of them, or pick another place in the song."); return; }
        const float quiet = jmin (loudness[0], loudness[1]);
        for (int i = 0; i < 2; ++i) m[i]->applyGain (Decibels::decibelsToGain (quiet - loudness[i]));   /* only ever down: nothing can clip */
        {
            s.engine.getDeviceManager().deviceManager.removeAudioCallback (&out);
            player.mix[0] = std::move (x); player.mix[1] = std::move (y);
            player.rate = ra; player.at = 0.0; player.level = 0.0f;
            s.engine.getDeviceManager().deviceManager.addAudioCallback (&out);
        }
        game = BlindGame ((uint32_t) Random::getSystemRandom().nextInt());
        nextRound();
    }
    void nextRound()
    {
        heard[0] = heard[1] = 0.0;
        if (game.over()) { player.running = false; phase = result; show(); return; }
        phase = play;
        show();
        hearButton (0);
    }
    void hearButton (int i)
    {
        if (phase != play) return;
        button = i;
        player.hear = game.behind (i);
        player.running = true;
        repaint();
        for (auto* b : listen) b->repaint();
    }
    void choose (BlindGame::Pick p)
    {
        if (phase != play || ! ready()) return;
        game.pick (p);
        nextRound();
    }
    void timerCallback() override
    {
        const auto now = Time::getMillisecondCounter();
        const double dt = lastTick == 0 ? 0.0 : jmin (0.1, (now - lastTick) / 1000.0);
        lastTick = now;
        if (phase == working) nextStage();
        if (phase == working && ! fromFiles && ! s.exporting()) { if (++stalled > 30) { giveBack(); fail ("Rendering did not work. The song is as it was."); } }
        else stalled = 0;
        if (phase == play)
        {
            const bool was = ready();
            if (player.running.load()) heard[button] += dt;
            for (auto* b : vote) b->setAlpha (ready() ? 1.0f : 0.35f);
            if (ready() != was) repaint();
            repaint (0, listen[0]->getBottom() + 12, getWidth(), 12);
        }
        else if (phase == working) repaint();
    }
    int stalled = 0, stage = 0;
    te::TimeRange stretch;
};
