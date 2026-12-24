/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* SAMPLES: the sample browser (Splice style) - folders and FAVOURITES on the left, search and chips on top, one row per
   sample: play, waveform, name with its tags, format, key, BPM, star. DOWN / UP: the next / previous one plays at once,
   LEFT: stop, RIGHT: again. Drag a row onto a track, a BEAT lane or the SAMPLER. Tags, key and BPM come from the file
   and folder names - nothing to set up.
   D1GG3R (the two waves on every row): your samples sorted by how much they sound like that one, best first. It listens to the
   files in the background (src/SampleMatch.h) and remembers them in sample-ears.bin, so the next time is quick. */
#pragma once
#include "SearchField.h"
#include "../SampleMatch.h"
#include "../Session.h"
#include "Theme.h"
#include <unordered_map>

/* the preview's way to the speakers: your volume, the sample's own level evened out (AUTO), and a limiter that never
   lets anything past -1 dBFS - a hot sample can't hurt your ears any more */
struct PreviewGuard : AudioSource
{
    AudioSource* in = nullptr;
    std::atomic<float> gain { 0.25f };   /* volume x auto level, set by the browser */
    float smooth = 0.0f, env = 1.0f;
    double sr = 44100.0;
    void prepareToPlay (int n, double rate) override { sr = rate; if (in != nullptr) in->prepareToPlay (n, rate); }
    void releaseResources() override { if (in != nullptr) in->releaseResources(); }
    void getNextAudioBlock (const AudioSourceChannelInfo& info) override
    {
        if (in == nullptr) { info.clearActiveBufferRegion(); return; }
        in->getNextAudioBlock (info);
        const float target = gain.load();
        const float ceiling = 0.89f;   /* -1 dBFS */
        const float rel = (float) std::exp (-1.0 / (0.15 * sr));
        auto& b = *info.buffer;
        const int ch = b.getNumChannels();
        for (int i = 0; i < info.numSamples; ++i)
        {
            smooth += (target - smooth) * 0.002f;
            float peak = 0.0f;
            for (int c = 0; c < ch; ++c) peak = jmax (peak, std::abs (b.getSample (c, info.startSample + i) * smooth));
            const float need = peak > ceiling ? ceiling / peak : 1.0f;
            env = need < env ? need : env + (1.0f - env) * (1.0f - rel);   /* instant down, slow back up */
            for (int c = 0; c < ch; ++c)
            {
                float v = b.getSample (c, info.startSample + i) * smooth * env;
                if (! std::isfinite (v)) v = 0.0f;
                b.setSample (c, info.startSample + i, jlimit (-ceiling, ceiling, v));
            }
        }
    }
};

class SampleBrowser : public Component, private Timer
{
public:
    explicit SampleBrowser (Session& se) : s (se), scanner (*this), peaker (*this), digger (*this)
    {
        fmt.registerBasicFormats();
        addAndMakeVisible (search);
        search.setTextToShowWhenEmpty ("Search  kick, 808, dark ...", theme::DIM);
        search.setFont (theme::font (12.5f));
        search.setColour (TextEditor::backgroundColourId, theme::dark (0xff0b0c0f));
        search.setColour (TextEditor::outlineColourId, Colour (0x22ffffff));
        search.setColour (TextEditor::focusedOutlineColourId, theme::GLOW.withAlpha (0.6f));
        search.onTextChange = [this] { refilter(); };
        search.onReturnKey = [this] { grabKeyboardFocus(); };
        setWantsKeyboardFocus (true);
        loadLists();
        loadVolume();
        guard.in = &transport;
        player.setSource (&guard);
        s.engine.getDeviceManager().deviceManager.addAudioCallback (&player);
        rescan();
        startTimerHz (30);
    }
    ~SampleBrowser() override
    {
        scanner.stopThread (3000);
        peaker.stopThread (3000);
        digger.stopThread (5000);
        transport.stop();
        transport.setSource (nullptr);
        s.engine.getDeviceManager().deviceManager.removeAudioCallback (&player);
        player.setSource (nullptr);
    }

    /* ------------------------------------------------------------------------------------- tags --- */
    struct Entry
    {
        File file;
        String name, ext, key;
        int bpm = 0, folder = 0;
        bool loop = false;
        StringArray tags;
        std::array<uint8, 96> peaks {};
        std::atomic<int> peakState { 0 };   /* 0 not read, 1 queued, 2 done */
        double secs = 0;
        samplematch::Print ears {};
        std::atomic<int> heard { 0 };       /* 0 not yet, 1 listened to, 2 nothing to hear in it */
        float dist = 9.0f;                  /* to the one you dig for */
    };
    static const char* const* categories()
    {
        static const char* c[] = { "ALL", "KICK", "SNARE", "HAT", "CLAP", "PERC", "BASS", "SYNTH", "VOX", "FX", "LOOP", "ONE-SHOT", nullptr };
        return c;
    }
    static void describe (Entry& e)
    {
        const String path = e.file.getFullPathName().toLowerCase().replaceCharacters ("\\", "/");
        const String base = e.file.getFileNameWithoutExtension();
        auto words = StringArray::fromTokens (path.fromLastOccurrenceOf ("/samples/", false, false).isNotEmpty() ? path.fromLastOccurrenceOf ("/samples/", false, false) : path.fromLastOccurrenceOf ("/", false, false),
                                              " _-./()[]", "");
        for (auto& p : StringArray::fromTokens (e.file.getParentDirectory().getFullPathName().toLowerCase(), "/\\", "")) words.addTokens (p, " _-()[]", "");
        words.removeEmptyStrings();
        auto has = [&] (std::initializer_list<const char*> ks) { for (auto* k : ks) if (words.contains (k)) return true; return false; };
        auto hasIn = [&] (std::initializer_list<const char*> ks) { for (auto* k : ks) if (base.toLowerCase().contains (k)) return true; return false; };
        StringArray t;
        if (has ({ "kick", "kicks", "kik", "bd", "bassdrum" }) || hasIn ({ "kick" })) t.add ("kick");
        if (has ({ "snare", "snares", "snr", "sd", "rimshot" }) || hasIn ({ "snare" })) t.add ("snare");
        if (has ({ "hat", "hats", "hh", "hihat", "hihats", "ch", "oh", "openhat", "closedhat" }) || hasIn ({ "hihat", "hi-hat", "hat" })) t.add ("hat");
        if (has ({ "clap", "claps", "clp", "snap" }) || hasIn ({ "clap" })) t.add ("clap");
        if (has ({ "perc", "percussion", "shaker", "conga", "bongo", "tom", "toms", "rim", "cowbell", "tamb", "tambourine", "cymbal", "crash", "ride" }) || hasIn ({ "perc", "shaker" })) t.add ("perc");
        if (has ({ "bass", "808", "sub", "reese" }) || hasIn ({ "bass", "808" })) t.add ("bass");
        if (has ({ "synth", "lead", "pluck", "pad", "pads", "arp", "chord", "chords", "stab", "keys", "piano", "bell", "string", "strings" }) || hasIn ({ "synth", "chord", "pad" })) t.add ("synth");
        if (has ({ "vox", "vocal", "vocals", "voice", "chant", "acapella" }) || hasIn ({ "vocal", "vox" })) t.add ("vox");
        if (has ({ "fx", "sfx", "riser", "impact", "sweep", "noise", "foley", "texture", "textures", "atmos", "atmosphere", "ambient", "drone", "uplifter", "downlifter" }) || hasIn ({ "riser", "impact", "fx" })) t.add ("fx");
        for (auto* style : { "techno", "house", "trap", "lofi", "dark", "analog", "vinyl", "tape", "dusty", "punchy", "deep", "acid", "dnb", "ambient", "cinematic", "distorted", "clean", "wide" })
            if (words.contains (style)) t.addIfNotAlreadyThere (style);
        /* BPM: "124bpm", "124 bpm" or a lone 60..200 between separators */
        int bpm = 0;
        for (int i = 0; i < words.size() && bpm == 0; ++i)
        {
            auto w = words[i];
            if (w.endsWith ("bpm") && w.dropLastCharacters (3).containsOnly ("0123456789")) bpm = w.dropLastCharacters (3).getIntValue();
            else if (w == "bpm" && i > 0 && words[i - 1].containsOnly ("0123456789")) bpm = words[i - 1].getIntValue();
        }
        if (bpm == 0)
            for (auto& w : StringArray::fromTokens (base, " _-", ""))
                if (w.containsOnly ("0123456789") && w.length() >= 2 && w.length() <= 3 && w.getIntValue() >= 60 && w.getIntValue() <= 200) { bpm = w.getIntValue(); break; }
        e.bpm = bpm;
        /* key: a token like C, C#, Db, Am, F#m, Cmin, Gmaj */
        for (auto& w : StringArray::fromTokens (base, " _-()[]", ""))
        {
            if (w.isEmpty() || w.length() > 5 || ! String ("ABCDEFG").containsChar (w[0])) continue;
            String rest = w.substring (1);
            String acc;
            if (rest.startsWith ("#") || rest.startsWith ("b")) { acc = rest.substring (0, 1); rest = rest.substring (1); }
            String q = rest.toLowerCase();
            if (q.isEmpty() || q == "m" || q == "min" || q == "maj" || q == "minor" || q == "major")
            {
                if (w.length() == 1 && words.size() < 2) continue;
                e.key = String::charToString (w[0]) + acc + (q.startsWith ("m") && q != "maj" && q != "major" ? "m" : "");
                break;
            }
        }
        e.loop = path.contains ("loop") || (bpm > 0 && ! path.contains ("one shot") && ! path.contains ("oneshot") && ! path.contains ("one_shot"));
        e.tags = t;
        e.ext = e.file.getFileExtension().substring (1).toUpperCase();
        e.name = e.file.getFileName();
    }
    bool isCategory (const Entry& e, int cat) const
    {
        switch (cat)
        {
            case 0: return true;
            case 10: return e.loop;
            case 11: return ! e.loop;
            default: return e.tags.contains (String (categories()[cat]).toLowerCase());
        }
    }

    /* ----------------------------------------------------------------------------------- layout --- */
    void resized() override
    {
        auto r = getLocalBounds();
        left = r.removeFromLeft (jlimit (150, 210, getWidth() / 6));
        {   /* the preview's volume sits at the bottom of the folder column */
            auto lb = left.reduced (8, 10);
            volR = lb.removeFromBottom (26).toFloat();
            lb.removeFromBottom (6);
            autoR = lb.removeFromBottom (24).toFloat().withWidth (jmin (150.0f, (float) lb.getWidth()));
        }
        auto top = r.reduced (10, 8).removeFromTop (24);
        search.setBounds (top.removeFromLeft (jlimit (160, 240, top.getWidth() / 4)));
        chipR.clear();
        float cx = (float) top.getX() + 10.0f;
        for (int i = 0; categories()[i] != nullptr; ++i)
        {
            const float w = GlyphArrangement::getStringWidth (theme::font (10.5f), categories()[i]) + 18.0f;
            chipR.add ({ cx, (float) top.getY() + 1.0f, w, 22.0f });
            cx += w + 5.0f;
        }
        list = r.withTrimmedTop (8 + 24 + 6 + 14).withTrimmedRight (6);
        digR = {};
        if (like != nullptr) { digR = list.withHeight (26).translated (0, -12).toFloat().withTrimmedLeft (4); list.removeFromTop (30); }
    }

    /* ------------------------------------------------------------------------------------ D1GG3R --- */
    void dig (Entry* e)
    {
        if (e == nullptr || scanning) return;
        digger.stopThread (5000);
        if (like == nullptr) folderBefore = folder;
        like = e;
        folder = -2;                        /* everywhere; a click on a folder narrows it down */
        scroll = 0; sel = 0;
        digger.startThread (Thread::Priority::background);
        resized();
        refilter();
    }
    void digDone()
    {
        if (like == nullptr) return;
        digger.signalThreadShouldExit();
        auto* was = like;
        like = nullptr;
        folder = folderBefore;
        resized();
        refilter();
        sel = shown.indexOf (was);
        if (sel >= 0) ensureVisible (sel);
        repaint();
    }
    int heardCount() const { int n = 0; for (auto* e : entries) if (e->heard.load() != 0) ++n; return n; }
    /* for the self-test */
    bool busy() const { return scanning || digger.isThreadRunning(); }
    Entry* find (const String& name) const { for (auto* e : entries) if (e->name == name) return e; return nullptr; }
    StringArray names() const { StringArray n; for (auto* e : shown) n.add (e->name); return n; }
    Rectangle<float> digButton (int i) const { return { (float) xDig, rowRect (i).getY(), 24.0f, rowRect (i).getHeight() }; }
    Rectangle<float> digClose() const { return digR.withLeft (digR.getRight() - 74.0f); }
    void lookAgain() { rescan(); }

    void paint (Graphics& g) override
    {
        using namespace theme;
        g.fillAll (dark (0xff0c0d10));
        /* folders */
        g.setColour (Colour (0xff23262c));
        g.drawVerticalLine (left.getRight(), 6.0f, (float) getHeight() - 6);
        folderR.clear();
        auto fr = left.reduced (8, 10);
        auto row = [&] (const String& text, int count, int id, Colour c)
        {
            auto rr = fr.removeFromTop (26).toFloat();
            fr.removeFromTop (4);
            if (rr.getBottom() > autoR.getY() - 6.0f) return;   /* many folders: the list stops above the volume */
            folderR.add ({ id, rr });
            const bool sel = id == folder;
            if (sel) { g.setColour (GLOW.withAlpha (0.15f)); g.fillRoundedRectangle (rr, 4); g.setColour (GLOW); g.drawRoundedRectangle (rr.reduced (0.5f), 4, 1); }
            print (g, text, rr.reduced (10, 0), Justification::centredLeft, 11.0f, sel ? GLOW : c);
            if (count >= 0) print (g, String (count), rr.reduced (8, 0), Justification::centredRight, 10.0f, DIM);
        };
        int favCount = 0;
        for (auto* e : entries) if (favs.contains (e->file.getFullPathName())) ++favCount;
        row (String::fromUTF8 ("\xe2\x98\x85  FAVOURITES"), favCount, -1, Colour (0xffffc94a));
        for (int i = 0; i < folders.size(); ++i)
        {
            int n = 0; for (auto* e : entries) if (e->folder == i) ++n;
            row (i == 0 ? String ("D4WN SAMPLES") : folders[i].getFileName().toUpperCase(), n, i, TEXT);
        }
        row ("+ ADD FOLDER", -1, -3, DIM);
        if (scanning) print (g, "scanning ...", fr.removeFromTop (20).toFloat().reduced (10, 0), Justification::centredLeft, 9.5f, DIM);
        /* chips */
        for (int i = 0; i < chipR.size(); ++i)
        {
            const bool on = i == cat;
            g.setColour (on ? GLOW.withAlpha (0.16f) : Colour (0xff16181d)); g.fillRoundedRectangle (chipR[i], 11);
            g.setColour (on ? GLOW : Colour (0xff2c3038)); g.drawRoundedRectangle (chipR[i].reduced (0.5f), 11, 1);
            print (g, categories()[i], chipR[i], Justification::centred, 10.5f, on ? GLOW : DIM);
        }
        /* preview volume: drag, wheel, double-click = -12 dB; AUTO evens out how loud the samples are */
        {
            g.setColour (autoLevel ? GLOW.withAlpha (0.16f) : Colour (0xff16181d)); g.fillRoundedRectangle (autoR, 11);
            g.setColour (autoLevel ? GLOW : Colour (0xff2c3038)); g.drawRoundedRectangle (autoR.reduced (0.5f), 11, 1);
            print (g, autoLevel ? "AUTO LEVEL: ON" : "AUTO LEVEL: OFF", autoR, Justification::centred, 10.0f, autoLevel ? GLOW : DIM);
            g.setColour (Colour (0xff16181d)); g.fillRoundedRectangle (volR, 4);
            const float k = jlimit (0.0f, 1.0f, (volDb + 48.0f) / 54.0f);
            g.setColour (GLOW.withAlpha (0.28f)); g.fillRoundedRectangle (volR.withWidth (jmax (4.0f, volR.getWidth() * k)), 4);
            g.setColour (Colour (0xff2c3038)); g.drawRoundedRectangle (volR.reduced (0.5f), 4, 1);
            print (g, "VOL", volR.reduced (8, 0), Justification::centredLeft, 10.0f, TEXT);
            print (g, volDb <= -47.5f ? String ("off") : (volDb > 0 ? "+" : "") + String (volDb, 1) + " dB", volR.reduced (8, 0), Justification::centredRight, 10.0f, TEXT);
        }
        if (like != nullptr)
        {
            g.setColour (GLOW.withAlpha (0.10f)); g.fillRoundedRectangle (digR, 4);
            g.setColour (GLOW.withAlpha (0.55f)); g.drawRoundedRectangle (digR.reduced (0.5f), 4, 1);
            waves (g, digR.withWidth (24.0f).translated (4.0f, 0.0f), GLOW);
            auto t = digR.withTrimmedLeft (34.0f).withTrimmedRight (82.0f);
            const int n = heardCount();
            const String state = n < entries.size() ? "listening  " + String (n) + " / " + String (entries.size()) : String (entries.size()) + " samples compared";
            const float sw = jmin (t.getWidth() * 0.4f, GlyphArrangement::getStringWidth (font (10.0f), state) + 12.0f);
            print (g, state, t.removeFromRight (sw), Justification::centredRight, 10.0f, DIM);
            print (g, "SOUNDS LIKE  " + like->name, t, Justification::centredLeft, 11.5f, TEXT);
            g.setColour (GLOW.withAlpha (0.35f)); g.drawVerticalLine ((int) digClose().getX(), digR.getY() + 5, digR.getBottom() - 5);
            print (g, "CLOSE", digClose(), Justification::centred, 10.5f, GLOW);
        }
        /* header */
        auto hdr = Rectangle<float> ((float) list.getX(), (float) list.getY() - 14.0f, (float) list.getWidth(), 12.0f);
        cols (list.getX());
        if (like == nullptr)
        {
        print (g, "SAMPLE", hdr.withX ((float) xWave).withWidth (80), Justification::centredLeft, 8.5f, DIM);
        print (g, "FORMAT", hdr.withX ((float) xFmt).withWidth (60), Justification::centredLeft, 8.5f, DIM);
        print (g, "KEY", hdr.withX ((float) xKey).withWidth (40), Justification::centredLeft, 8.5f, DIM);
        print (g, "BPM", hdr.withX ((float) xBpm).withWidth (40), Justification::centredLeft, 8.5f, DIM);
        print (g, String (shown.size()) + " samples", hdr.withTrimmedRight (6), Justification::centredRight, 8.5f, DIM);
        }
        /* rows */
        Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (list);
        const int first = jmax (0, scroll / rowH), last = jmin (shown.size(), first + list.getHeight() / rowH + 2);
        for (int i = first; i < last; ++i) paintRow (g, i);
        if (shown.isEmpty())
            print (g, entries.isEmpty() ? (scanning ? "Looking for samples ..." : "No samples yet: + ADD FOLDER (your sample folders, Splice, Downloads ...)")
                                        : "Nothing found", list.toFloat().withHeight (40), Justification::centred, 12.0f, DIM);
    }

    /* ------------------------------------------------------------------------------------ mouse --- */
    void mouseDown (const MouseEvent& e) override
    {
        grabKeyboardFocus();
        dragged = false;
        volDrag = false;
        if (autoR.contains (e.position)) { autoLevel = ! autoLevel; applyGain(); saveVolume(); repaint(); return; }
        if (volR.contains (e.position)) { volDrag = true; volFrom = volDb; return; }
        if (like != nullptr && digR.contains (e.position))
        {
            if (digClose().contains (e.position)) digDone();
            else if (playing == like) stop(); else play (like);
            return;
        }
        for (auto& [id, r] : folderR)
            if (r.contains (e.position))
            {
                if (id == -3) { addFolder(); return; }
                if (e.mods.isPopupMenu() && id >= 0) { folderMenu (id); return; }
                folder = id; scroll = 0; refilter(); return;
            }
        for (int i = 0; i < chipR.size(); ++i) if (chipR[i].contains (e.position)) { cat = i; scroll = 0; refilter(); return; }
        const int i = rowAt (e.position);
        if (i < 0) return;
        sel = i;
        auto* en = shown[i];
        const auto rr = rowRect (i);
        if (e.position.x < (float) xWave)                                   /* play / stop */
        {
            if (playing == en) stop(); else play (en);
        }
        else if (e.position.x > rr.getRight() - 30)                          /* star */
        {
            toggleFav (*en);
        }
        else if (e.position.x >= (float) xDig)                               /* what else sounds like this? */
        {
            dragged = true;
            dig (en);
            return;
        }
        else if (e.position.x < (float) xName && e.position.x >= (float) xWave)   /* click in the waveform: play from there */
        {
            play (en, (e.position.x - (float) xWave) / (float) (xName - 12 - xWave));
        }
        else if (e.mods.isPopupMenu()) rowMenu (*en);
        else play (en);
        repaint();
    }
    void mouseDrag (const MouseEvent& e) override
    {
        if (volDrag) { setVolume (volFrom + (float) e.getDistanceFromDragStartX() * 0.2f - (float) e.getDistanceFromDragStartY() * 0.2f); return; }
        if (dragged || e.getDistanceFromDragStart() < 6 || ! isPositiveAndBelow (sel, shown.size())) return;
        dragged = true;
        /* onto a track, a BEAT lane, the SAMPLER or the arrangement - they all take files */
        DragAndDropContainer::performExternalDragDropOfFiles ({ shown[sel]->file.getFullPathName() }, false, this);
    }
    void mouseUp (const MouseEvent&) override { if (volDrag) saveVolume(); volDrag = false; }
    void mouseDoubleClick (const MouseEvent& e) override { if (volR.contains (e.position)) { setVolume (-12.0f); saveVolume(); } }
    void mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w) override
    {
        if (volR.contains (e.position)) { setVolume (volDb + w.deltaY * 8.0f); saveVolume(); return; }
        scroll = jlimit (0, jmax (0, shown.size() * rowH - list.getHeight()), scroll - roundToInt (w.deltaY * 240.0f));
        repaint();
    }
    bool keyPressed (const KeyPress& k) override
    {
        if (k == KeyPress::escapeKey && like != nullptr) { digDone(); return true; }
        if (shown.isEmpty()) return false;
        if (k == KeyPress::downKey || k == KeyPress::upKey)
        {
            sel = jlimit (0, shown.size() - 1, (sel < 0 ? -1 : sel) + (k == KeyPress::downKey ? 1 : -1));
            if (sel < 0) sel = 0;
            ensureVisible (sel);
            play (shown[sel]);
            return true;
        }
        if (k == KeyPress::leftKey) { stop(); return true; }
        if (k == KeyPress::rightKey) { if (isPositiveAndBelow (sel, shown.size())) play (shown[sel]); return true; }
        if (k == KeyPress::returnKey && isPositiveAndBelow (sel, shown.size())) { toggleFav (*shown[sel]); return true; }
        return false;
    }

private:
    Session& s;
    SearchField search;
    AudioFormatManager fmt;
    AudioSourcePlayer player;
    AudioTransportSource transport;
    PreviewGuard guard;
    float volDb = -12.0f, volFrom = 0.0f, sampleGain = 1.0f;
    bool autoLevel = true, volDrag = false;
    Rectangle<float> volR, autoR;
    void applyGain() { guard.gain = (volDb <= -47.5f ? 0.0f : Decibels::decibelsToGain (volDb)) * (autoLevel ? sampleGain : 1.0f); }
    void setVolume (float db) { volDb = jlimit (-48.0f, 6.0f, db); applyGain(); repaint(); }
    static File volFile() { return d4wnHome().getChildFile ("sample-preview.txt"); }
    void loadVolume()
    {
        auto v = StringArray::fromTokens (volFile().loadFileAsString(), " ", "");
        if (v.size() >= 2) { volDb = jlimit (-48.0f, 6.0f, v[0].getFloatValue()); autoLevel = v[1].getIntValue() != 0; }
        applyGain();
    }
    void saveVolume() { d4wnHome().createDirectory(); volFile().replaceWithText (String (volDb, 1) + " " + String (autoLevel ? 1 : 0)); }
    std::unique_ptr<AudioFormatReaderSource> readerSource;
    OwnedArray<Entry> entries;
    Array<Entry*> shown;
    Array<File> folders;
    StringArray favs;
    Entry* playing = nullptr;
    Entry* like = nullptr;                  /* D1GG3R: the one everything is compared with */
    int folderBefore = 0, xDig = 0;
    Rectangle<float> digR;
    uint32 lastSort = 0;
    std::atomic<bool> heardMore { false };
    int folder = 0, cat = 0, sel = -1, scroll = 0;
    static constexpr int rowH = 34;
    bool scanning = false, dragged = false;
    Rectangle<int> left, list;
    Array<Rectangle<float>> chipR;
    Array<std::pair<int, Rectangle<float>>> folderR;
    int xPlay = 0, xWave = 0, xName = 0, xFmt = 0, xKey = 0, xBpm = 0;
    CriticalSection entryLock;

    static File foldersFile() { return d4wnHome().getChildFile ("sample-folders.txt"); }
    static File favFile() { return d4wnHome().getChildFile ("sample-favourites.txt"); }
    void loadLists()
    {
        auto def = d4wnHome().getChildFile ("Samples");
        def.createDirectory();
        folders.add (def);
        for (auto& l : StringArray::fromLines (foldersFile().loadFileAsString()))
            if (File::isAbsolutePath (l.trim()) && File (l.trim()).isDirectory() && ! folders.contains (File (l.trim()))) folders.add (File (l.trim()));
        favs = StringArray::fromLines (favFile().loadFileAsString());
        favs.removeEmptyStrings();
    }
    void saveFolders()
    {
        StringArray l;
        for (int i = 1; i < folders.size(); ++i) l.add (folders[i].getFullPathName());
        d4wnHome().createDirectory();
        foldersFile().replaceWithText (l.joinIntoString ("\n"));
    }
    void toggleFav (Entry& e)
    {
        const auto p = e.file.getFullPathName();
        if (favs.contains (p)) favs.removeString (p); else favs.add (p);
        d4wnHome().createDirectory();
        favFile().replaceWithText (favs.joinIntoString ("\n"));
        s.say (favs.contains (p) ? e.name + " is in FAVOURITES" : e.name + " is out of FAVOURITES");
        if (folder == -1) refilter(); else repaint();
    }
    void addFolder()
    {
        auto fc = std::make_shared<FileChooser> ("A folder with samples (Splice, Downloads, your packs ...)", File::getSpecialLocation (File::userHomeDirectory));
        fc->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectDirectories, [this, fc] (const FileChooser& f) {
            auto d = f.getResult();
            if (! d.isDirectory() || folders.contains (d)) return;
            folders.add (d);
            saveFolders();
            folder = folders.size() - 1;
            rescan();
        });
    }
    void folderMenu (int id)
    {
        PopupMenu m;
        m.addItem ("Scan again", [this] { rescan(); });
        m.addItem ("Show in the file browser", [this, id] { folders[id].revealToUser(); });
        if (id > 0) m.addItem ("Remove this folder (the files stay)", [this, id] { folders.remove (id); saveFolders(); folder = 0; rescan(); });
        m.showMenuAsync ({});
    }
    void rowMenu (Entry& e)
    {
        PopupMenu m;
        m.addItem ("What else sounds like this?", [this, sb = Component::SafePointer<SampleBrowser> (this), f = e.file] { if (sb != nullptr) for (auto* x : entries) if (x->file == f) { dig (x); break; } });
        m.addItem (favs.contains (e.file.getFullPathName()) ? "Out of FAVOURITES" : "Into FAVOURITES", [this, &e] { toggleFav (e); });
        m.addItem ("Show in the file browser", [&e] { e.file.revealToUser(); });
        if (auto* bi = s.beatInstrument())
            if (s.sampleTarget (bi).isNotEmpty())
            {
                te::Plugin::Ptr p = bi;
                m.addItem ("To " + bi->getName() + " (its selected track)", [this, p, f = e.file] { s.handSample (p.get(), f); });
            }
        m.showMenuAsync ({});
    }

    /* columns: play | waveform | name + tags | format | key | bpm | star */
    void cols (int x0)
    {
        const int w = list.getWidth();
        xPlay = x0 + 6;
        xWave = x0 + 34;
        xName = xWave + jlimit (110, 220, w / 6) + 12;
        xStar = x0 + w - 30;
        xDig = xStar - 28;
        xBpm = xDig - 54;
        xKey = xBpm - 50;
        xFmt = xKey - 60;
    }
    int xStar = 0;
    Rectangle<float> rowRect (int i) const { return { (float) list.getX(), (float) (list.getY() + i * rowH - scroll), (float) list.getWidth(), (float) rowH - 2 }; }
    int rowAt (Point<float> p) const
    {
        if (! list.toFloat().contains (p)) return -1;
        const int i = (int) ((p.y - (float) list.getY() + (float) scroll) / (float) rowH);
        return isPositiveAndBelow (i, shown.size()) ? i : -1;
    }
    void ensureVisible (int i)
    {
        if (i * rowH < scroll) scroll = i * rowH;
        else if ((i + 1) * rowH > scroll + list.getHeight()) scroll = (i + 1) * rowH - list.getHeight();
    }

    void paintRow (Graphics& g, int i)
    {
        using namespace theme;
        auto* e = shown[i];
        auto r = rowRect (i);
        const bool isPlaying = e == playing, isSel = i == sel;
        if (isPlaying || isSel)
        {
            g.setColour (isPlaying ? Colour (0xff12222a) : Colour (0xff15171c)); g.fillRect (r);
            if (isPlaying) { g.setColour (GLOW); g.fillRect (r.withWidth (3.0f)); }
        }
        g.setColour (Colour (0xff1b1d22)); g.drawHorizontalLine ((int) r.getBottom() + 1, r.getX(), r.getRight());
        const float cy = r.getCentreY();
        /* play */
        auto pb = Rectangle<float> (18, 18).withCentre ({ (float) xPlay + 12.0f, cy });
        g.setColour (isPlaying ? GLOW : Colour (0xff1e5f6e)); g.fillEllipse (pb);
        g.setColour (isPlaying ? Colours::black : Colour (0xffe6faff));
        if (isPlaying) g.fillRect (pb.withSizeKeepingCentre (7, 7));
        else { Path t; t.addTriangle (pb.getCentreX() - 3, cy - 5, pb.getCentreX() - 3, cy + 5, pb.getCentreX() + 5, cy); g.fillPath (t); }
        /* waveform */
        const float ww = (float) (xName - 12 - xWave), wh = r.getHeight() - 8;
        if (e->peakState.load() == 0) { e->peakState = 1; peaker.notify(); }
        const double pos = isPlaying && transport.getLengthInSeconds() > 0 ? transport.getCurrentPosition() / transport.getLengthInSeconds() : -1.0;
        for (int k = 0; k < 96; ++k)
        {
            const float v = e->peakState.load() == 2 ? (float) e->peaks[(size_t) k] / 255.0f : 0.06f;
            const float x = (float) xWave + (float) k * ww / 96.0f;
            const float h = jmax (1.0f, v * wh * 0.5f);
            const bool played = pos >= 0 && (double) k / 96.0 <= pos;
            g.setColour (played ? GLOW : isPlaying ? Colour (0xff5f8a96) : Colour (0xff9aa3ad));
            g.fillRect (x, cy - h, jmax (1.0f, ww / 96.0f - 0.6f), h * 2.0f);
        }
        /* name and tags */
        const float nw = (float) (xFmt - 10 - xName), pw = like != nullptr ? 42.0f : 0.0f;
        print (g, e->name, Rectangle<float> ((float) xName, r.getY() + 2, nw - pw, 15), Justification::centredLeft, 11.5f, TEXT);
        if (like != nullptr)
            print (g, e == like ? String ("this") : String (samplematch::percent (e->dist)) + " %", Rectangle<float> ((float) xName + nw - pw, r.getY() + 2, pw - 4, 15), Justification::centredRight, 11.0f, GLOW);
        waves (g, digButton (i), e == like ? GLOW : Colour (0xff5a5f69));
        float tx = (float) xName;
        StringArray chips; chips.add (e->loop ? "loop" : "oneshot"); chips.addArray (e->tags);
        for (auto& c : chips)
        {
            const float w = GlyphArrangement::getStringWidth (font (8.5f), c) + 10.0f;
            if (tx + w > (float) xName + nw) break;
            auto cr = Rectangle<float> (tx, r.getY() + 19, w, 11);
            g.setColour (Colour (0xff1a1c21)); g.fillRoundedRectangle (cr, 2);
            g.setColour (Colour (0xff383c45)); g.drawRoundedRectangle (cr.reduced (0.5f), 2, 1);
            print (g, c, cr, Justification::centred, 8.5f, Colour (0xffaab2bc));
            tx += w + 4;
        }
        print (g, e->ext, Rectangle<float> ((float) xFmt, r.getY(), 56, r.getHeight()), Justification::centredLeft, 10.5f, DIM);
        print (g, e->key, Rectangle<float> ((float) xKey, r.getY(), 46, r.getHeight()), Justification::centredLeft, 10.5f, TEXT);
        print (g, e->bpm > 0 ? String (e->bpm) : String(), Rectangle<float> ((float) xBpm, r.getY(), 46, r.getHeight()), Justification::centredLeft, 10.5f, TEXT);
        const bool fav = favs.contains (e->file.getFullPathName());
        print (g, String::fromUTF8 (fav ? "\xe2\x98\x85" : "\xe2\x98\x86"), Rectangle<float> ((float) xStar, r.getY(), 24, r.getHeight()), Justification::centred, 15.0f,
               fav ? Colour (0xffffc94a) : Colour (0xff5a5f69));
    }

    /* D1GG3R's sign: two waves, one above the other */
    static void waves (Graphics& g, Rectangle<float> r, Colour c)
    {
        Path p;
        const auto m = r.getCentre();
        for (float dy : { -3.0f, 3.0f })
        {
            p.startNewSubPath (m.x - 6.5f, m.y + dy + 1.0f);
            p.cubicTo (m.x - 3.0f, m.y + dy - 4.0f, m.x + 3.0f, m.y + dy + 4.0f, m.x + 6.5f, m.y + dy - 1.0f);
        }
        g.setColour (c);
        g.strokePath (p, PathStrokeType (1.4f, PathStrokeType::curved, PathStrokeType::rounded));
    }

    /* ----------------------------------------------------------------------------------- preview --- */
    void play (Entry* e, float from = 0.0f)
    {
        transport.stop();
        transport.setSource (nullptr);
        readerSource.reset();
        playing = nullptr;
        if (e == nullptr) return;
        if (auto* reader = fmt.createReaderFor (e->file))
        {
            readerSource = std::make_unique<AudioFormatReaderSource> (reader, true);
            transport.setSource (readerSource.get(), 0, nullptr, reader->sampleRate, 2);
            /* AUTO: how loud is it? the loudest of the first 20 seconds sets it to about -12 dBFS (never more than +12 dB up) */
            sampleGain = 1.0f;
            if (autoLevel)
            {
                Range<float> lr[2];
                const int chans = jmin (2, (int) reader->numChannels);
                reader->readMaxLevels (0, jmin (reader->lengthInSamples, (int64) (reader->sampleRate * 20.0)), lr, chans);
                float pk = 0.0f;
                for (int c = 0; c < chans; ++c) pk = jmax (pk, std::abs (lr[c].getStart()), std::abs (lr[c].getEnd()));
                sampleGain = pk > 1.0e-4f ? jlimit (0.05f, 4.0f, 0.25f / pk) : 1.0f;
            }
            applyGain();
            transport.setPosition (jlimit (0.0, transport.getLengthInSeconds(), (double) from * transport.getLengthInSeconds()));
            transport.start();
            playing = e;
        }
        repaint();
    }
    void stop() { transport.stop(); playing = nullptr; repaint(); }
    void timerCallback() override
    {
        if (playing != nullptr && ! transport.isPlaying()) playing = nullptr;
        if (like != nullptr && heardMore.load() && Time::getMillisecondCounter() - lastSort > 700)   /* new ones: sort them in, your row stays yours */
        {
            heardMore = false;
            lastSort = Time::getMillisecondCounter();
            auto* mine = isPositiveAndBelow (sel, shown.size()) ? shown[sel] : nullptr;
            const int y = sel * rowH - scroll;
            const bool atTop = scroll == 0;
            refilter();
            if (mine != nullptr && shown.contains (mine))
            {
                sel = shown.indexOf (mine);
                if (! atTop) scroll = jlimit (0, jmax (0, shown.size() * rowH - list.getHeight()), sel * rowH - y);
            }
        }
        if (playing != nullptr || peaksChanged.exchange (false) || scanDone.exchange (false)) repaint();
    }

    /* ------------------------------------------------------------------------------ filter / scan --- */
    void refilter()
    {
        shown.clear();
        const String q = search.getText().trim().toLowerCase();
        auto words = StringArray::fromTokens (q, " ", "");
        for (auto* e : entries)
        {
            if (folder == -1 ? ! favs.contains (e->file.getFullPathName()) : (folder >= 0 && e->folder != folder)) continue;
            if (! isCategory (*e, cat)) continue;
            if (like != nullptr && e != like && (like->heard.load() != 1 || e->heard.load() != 1)) continue;
            bool ok = true;
            for (auto& w : words)
                if (! e->name.toLowerCase().contains (w) && ! e->tags.contains (w) && e->key.toLowerCase() != w && String (e->bpm) != w
                    && ! e->file.getParentDirectory().getFileName().toLowerCase().contains (w)) { ok = false; break; }
            if (ok) shown.add (e);
        }
        if (like != nullptr)
        {
            for (auto* e : shown) e->dist = e == like ? -1.0f : samplematch::distance (like->ears, e->ears);
            std::stable_sort (shown.begin(), shown.end(), [] (Entry* a, Entry* b) { return a->dist < b->dist; });
        }
        sel = jmin (sel, shown.size() - 1);
        scroll = jlimit (0, jmax (0, shown.size() * rowH - list.getHeight()), scroll);
        repaint();
    }
    void rescan()
    {
        stop();
        scanner.stopThread (3000);
        peaker.stopThread (3000);
        digger.stopThread (5000);
        if (like != nullptr) { like = nullptr; folder = folderBefore; resized(); }
        entries.clear();
        shown.clear();
        scanning = true;
        scanner.startThread();
        repaint();
    }
    std::atomic<bool> peaksChanged { false }, scanDone { false };

    struct Scanner : Thread
    {
        SampleBrowser& b;
        explicit Scanner (SampleBrowser& x) : Thread ("D4WN sample scan"), b (x) {}
        void run() override
        {
            OwnedArray<Entry> found;
            for (int fi = 0; fi < b.folders.size() && ! threadShouldExit(); ++fi)
                for (const auto& it : RangedDirectoryIterator (b.folders[fi], true, "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg", File::findFiles))
                {
                    if (threadShouldExit() || found.size() > 40000) break;
                    auto* e = found.add (new Entry());
                    e->file = it.getFile();
                    e->folder = fi;
                    describe (*e);
                }
            if (threadShouldExit()) return;
            std::sort (found.begin(), found.end(), [] (Entry* a, Entry* c) { return a->name.compareNatural (c->name) < 0; });
            MessageManager::callAsync ([sb = Component::SafePointer<SampleBrowser> (&b), list = std::make_shared<OwnedArray<Entry>> (std::move (found))] () mutable {
                if (sb == nullptr) return;
                sb->entries.swapWith (*list);
                sb->scanning = false;
                sb->refilter();
                sb->peaker.startThread();
            });
        }
    } scanner;

    /* the waveforms: read in the background, only for the rows somebody looks at */
    struct Peaker : Thread
    {
        SampleBrowser& b;
        explicit Peaker (SampleBrowser& x) : Thread ("D4WN sample peaks"), b (x) {}
        void run() override
        {
            AudioFormatManager f;
            f.registerBasicFormats();
            while (! threadShouldExit())
            {
                Entry* next = nullptr;
                for (auto* e : b.entries) if (e->peakState.load() == 1) { next = e; break; }
                if (next == nullptr) { wait (300); continue; }
                std::unique_ptr<AudioFormatReader> r (f.createReaderFor (next->file));
                if (r != nullptr && r->lengthInSamples > 0)
                {
                    const int64 n = r->lengthInSamples;
                    next->secs = (double) n / r->sampleRate;
                    const int64 per = jmax ((int64) 1, n / 96);
                    AudioBuffer<float> buf ((int) jmax (1u, r->numChannels), (int) jmin ((int64) 4096, per));
                    float maxAll = 0.0001f;
                    std::array<float, 96> pk {};
                    for (int k = 0; k < 96 && ! threadShouldExit(); ++k)
                    {
                        const int64 start = (int64) k * per;
                        const int len = (int) jmin ((int64) buf.getNumSamples(), n - start);
                        if (len <= 0) break;
                        r->read (&buf, 0, len, start, true, true);
                        float m = 0;
                        for (int c = 0; c < buf.getNumChannels(); ++c) m = jmax (m, buf.getMagnitude (c, 0, len));
                        pk[(size_t) k] = m;
                        maxAll = jmax (maxAll, m);
                    }
                    for (int k = 0; k < 96; ++k) next->peaks[(size_t) k] = (uint8) jlimit (0, 255, roundToInt (pk[(size_t) k] / maxAll * 255.0f));
                }
                next->peakState = 2;
                b.peaksChanged = true;
            }
        }
    } peaker;

    /* D1GG3R's ears: listens to every sample once - the ones with the same tags first - and keeps what it heard */
    struct Digger : Thread
    {
        SampleBrowser& b;
        explicit Digger (SampleBrowser& x) : Thread ("D4WN D1GG3R"), b (x) {}
        struct Known { samplematch::Print p; bool ok; };
        std::unordered_map<int64, Known> known;
        bool loaded = false;
        static File file() { return d4wnHome().getChildFile ("sample-ears.bin"); }
        static constexpr int magic = 0x44473301;   /* another way of listening = another number */
        void load()
        {
            loaded = true;
            FileInputStream in (file());
            if (! in.openedOk() || in.readInt() != magic || in.readInt() != samplematch::SIZE) return;
            while (in.getNumBytesRemaining() >= 9 + samplematch::SIZE)
            {
                const int64 id = in.readInt64();
                Known k; k.ok = in.readBool();
                in.read (k.p.data(), samplematch::SIZE);
                known[id] = k;
            }
        }
        void save()
        {
            d4wnHome().createDirectory();
            TemporaryFile tmp (file());
            {
                FileOutputStream out (tmp.getFile());
                if (! out.openedOk()) return;
                out.writeInt (magic); out.writeInt (samplematch::SIZE);
                for (auto& [id, k] : known) { out.writeInt64 (id); out.writeBool (k.ok); out.write (k.p.data(), (size_t) samplematch::SIZE); }
            }
            tmp.overwriteTargetFileWithTemporary();
        }
        void hear (Entry& e, AudioFormatManager& f, bool& fresh)
        {
            const int64 id = (e.file.getFullPathName() + "|" + String (e.file.getSize()) + "|" + String (e.file.getLastModificationTime().toMilliseconds())).hashCode64();
            auto it = known.find (id);
            if (it == known.end())
            {
                Known k { {}, false };
                std::unique_ptr<AudioFormatReader> r (f.createReaderFor (e.file));
                if (r != nullptr && r->lengthInSamples > 0 && r->sampleRate > 1000.0 && r->numChannels > 0)
                {
                    const int n = (int) jmin (r->lengthInSamples, (int64) (r->sampleRate * (samplematch::SECONDS + 1.0)));   /* + a second of silence in front */
                    AudioBuffer<float> buf ((int) jmin (2u, r->numChannels), n);
                    buf.clear();
                    r->read (&buf, 0, n, 0, true, true);
                    if (buf.getNumChannels() > 1) buf.addFrom (0, 0, buf, 1, 0, n);
                    k.ok = samplematch::listen (buf.getReadPointer (0), n, r->sampleRate, k.p);
                }
                it = known.emplace (id, k).first;
                fresh = true;
            }
            e.ears = it->second.p;
            e.heard = it->second.ok ? 1 : 2;
            b.heardMore = true;
        }
        void run() override
        {
            if (! loaded) load();
            AudioFormatManager f;
            f.registerBasicFormats();
            bool fresh = false;
            Entry* like = b.like;
            if (like != nullptr && like->heard.load() == 0) hear (*like, f, fresh);
            for (int pass = 0; pass < 2; ++pass)
                for (auto* e : b.entries)
                {
                    if (threadShouldExit()) break;
                    if (e->heard.load() != 0) continue;
                    if (pass == 0 && (like == nullptr || like->tags.isEmpty() || ! e->tags.contains (like->tags[0]))) continue;
                    hear (*e, f, fresh);
                }
            if (fresh) save();
        }
    } digger;
};
