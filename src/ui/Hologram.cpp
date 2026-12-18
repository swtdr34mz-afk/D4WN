/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
#include "Hologram.h"
#include "BinaryData.h"
#include "Theme.h"
#include "NovaLines.h"
#include "ClickLines.h"
#include "SynthTips.h"
#include "../Session.h"
#include "../Monitor.h"

static File holoFile() { return d4wnHome().getChildFile ("hologram.txt"); }
bool Hologram::touring = false;
bool Hologram::enabled() { static int on = holoFile().loadFileAsString().trim() == "0" ? 0 : 1; return on != 0; }
void Hologram::setEnabled (bool on)
{
    holoFile().getParentDirectory().createDirectory();
    holoFile().replaceWithText (on ? "1" : "0");
}

static File whoFile() { return d4wnHome().getChildFile ("hologram_who.txt"); }
bool Hologram::male() { return whoFile().loadFileAsString().trim() == "m"; }
bool Hologram::chosen() { return whoFile().existsAsFile(); }
void Hologram::setMale (bool m)
{
    whoFile().getParentDirectory().createDirectory();
    whoFile().replaceWithText (m ? "m" : "f");
    for (auto* h : all()) { h->loadFigure(); h->repaint(); }
}
Array<Hologram*>& Hologram::all() { static Array<Hologram*> a; return a; }
Hologram::~Hologram() { all().removeFirstMatchingValue (this); }

void Hologram::loadFigure()
{
    /* her (the default) or him: the same D4WN, the same shimmer */
    const bool m = male();
    img = m ? ImageCache::getFromMemory (BinaryData::hologram_m_png, BinaryData::hologram_m_pngSize)
            : ImageCache::getFromMemory (BinaryData::hologram_png, BinaryData::hologram_pngSize);
    glow = m ? ImageCache::getFromMemory (BinaryData::hologram_m_glow_png, BinaryData::hologram_m_glow_pngSize)
             : ImageCache::getFromMemory (BinaryData::hologram_glow_png, BinaryData::hologram_glow_pngSize);
    headEnd = m ? 0.15f : 0.175f;   /* head and hair: top of the picture down to the neck */
}

double Hologram::clockOverride = -1.0;
static double clockMs() { return Hologram::clockOverride >= 0.0 ? Hologram::clockOverride * 1000.0 : Time::getMillisecondCounterHiRes(); }

/* her whole figure, with the slow life in it: the head bows a hair and rises again, the hair moves in a wind */
static void drawFigure (Graphics& g, const Image& img, Rectangle<float> dest, float t, float headEnd, bool still = true)
{
    if (! still) { g.drawImage (img, dest, RectanglePlacement::stretchToFit); return; }   /* dancing: her own moves, no wind trick (its seams would show) */
    const float iw = (float) img.getWidth(), ih = (float) img.getHeight();
    const float sx = dest.getWidth() / iw, sy = dest.getHeight() / ih;
    const float faceL = 0.40f, faceR = 0.60f;       /* the face itself stays still in the wind */
    const float nod = 1.8f * (0.5f - 0.5f * std::cos (t * MathConstants<float>::twoPi / 9.0f));
    /* body: everything below the neck, as it is */
    g.drawImage (img, (int) dest.getX(), (int) (dest.getY() + headEnd * ih * sy), (int) dest.getWidth(), (int) std::ceil (dest.getHeight() * (1.0f - headEnd)) + 1,
                 0, (int) (headEnd * ih), (int) iw, (int) (ih * (1.0f - headEnd)));
    /* head: thin rows; the higher a row, the more it dips with the nod; the hair at the sides swings */
    const int rows = jmax (1, (int) (headEnd * ih / 3.0f));
    for (int i = 0; i < rows; ++i)
    {
        const float v0 = (float) i / rows, v1 = (float) (i + 1) / rows;          /* 0 = crown, 1 = neck */
        const int srcY = (int) (v0 * headEnd * ih), srcH = jmax (1, (int) (v1 * headEnd * ih) - srcY);
        const float dy = nod * (1.0f - v0);
        const float dstY = dest.getY() + srcY * sy + dy;
        const float wind = 2.6f * std::pow (v0, 1.3f) * (std::sin (t * 2.3f + v0 * 5.0f) + 0.4f * std::sin (t * 5.1f + v0 * 11.0f));
        const int dstH = (int) std::ceil (srcH * sy) + 1;
        auto part = [&] (float a, float b, float dx)
        {
            g.drawImage (img, (int) (dest.getX() + a * iw * sx + dx), (int) dstY, (int) std::ceil ((b - a) * iw * sx) + 1, dstH,
                         (int) (a * iw), srcY, (int) ((b - a) * iw), srcH);
        };
        part (0.0f, faceL, wind);
        part (faceL, faceR, 0.0f);
        part (faceR, 1.0f, wind * 0.9f);
    }
}

static File danceFile() { return d4wnHome().getChildFile ("holodance.txt"); }
bool Hologram::dances() { return danceFile().loadFileAsString().trim() != "0"; }
void Hologram::setDances (bool on) { danceFile().getParentDirectory().createDirectory(); danceFile().replaceWithText (on ? "1" : "0"); }

/* while the song plays she dances: the loop's frames are laid over the bars (8 beats, 16 when the song is fast),
   so every move lands on the same beat in every bar - at any tempo, and in step after a jump */
bool Hologram::wantsDance()
{
    if (guide || male() || ! dances()) return false;
    if (danceShotState >= 0) return danceShotState == 2;
    if (! s.edit->getTransport().isPlaying()) return false;
    /* only once there is a beat to dance to (looked at once a second, not on every frame) */
    if (clockMs() > beatCheckAt) { beatCheckAt = clockMs() + 1000.0; beatThere = s.hasBeat(); }
    return beatThere;
}

const Image& Hologram::figureNow()
{
    auto& tr = s.edit->getTransport();
    const bool shot = danceBeatOverride >= 0.0;
    if (danceFrames.empty())
    {
        const auto* d = BinaryData::hologram_dance_bin;
        const int size = BinaryData::hologram_dance_binSize;
        auto u32 = [d] (int at) { return (int) ((uint8) d[at] | ((uint8) d[at + 1] << 8) | ((uint8) d[at + 2] << 16) | ((uint32) (uint8) d[at + 3] << 24)); };
        const int n = size >= 4 ? u32 (0) : 0;
        int at = 4 + 4 * n;
        for (int i = 0; i < n && at < size; ++i) { const int len = u32 (4 + 4 * i); danceFrames.push_back ({ d + at, len }); at += len; }
        if (danceFrames.empty()) return img;
    }
    const auto pos = tr.getPosition();
    const double beat = shot ? danceBeatOverride : s.edit->tempoSequence.toBeats (pos).inBeats();
    const double bpm = s.edit->tempoSequence.getTempoAt (pos).getBpm();
    const double loopBeats = bpm > 135.0 ? 16.0 : 8.0;
    const double ph = std::fmod (std::fmod (beat, loopBeats) + loopBeats, loopBeats) / loopBeats;
    const int idx = jlimit (0, (int) danceFrames.size() - 1, (int) (ph * (double) danceFrames.size()));
    if (idx != danceShown)
    {
        auto rgb = ImageFileFormat::loadFrom (danceFrames[(size_t) idx].first, (size_t) danceFrames[(size_t) idx].second);
        if (! rgb.isValid()) return img;
        /* black is the empty air around her: the brightest channel becomes the alpha (the colours are already
           "premultiplied" by the black), the faint grain of the background goes */
        if (! danceImg.isValid() || danceImg.getWidth() != rgb.getWidth()) danceImg = Image (Image::ARGB, rgb.getWidth(), rgb.getHeight(), true);
        Image::BitmapData src (rgb, Image::BitmapData::readOnly), dst (danceImg, Image::BitmapData::writeOnly);
        for (int y = 0; y < rgb.getHeight(); ++y)
            for (int x = 0; x < rgb.getWidth(); ++x)
            {
                const auto c = src.getPixelColour (x, y);
                const int r = c.getRed(), g = c.getGreen(), b = c.getBlue();
                const int a = jmax (r, g, b);
                auto* px = (PixelARGB*) dst.getPixelPointer (x, y);
                if (a < 14) { px->setARGB (0, 0, 0, 0); continue; }
                px->setARGB ((uint8) a, (uint8) r, (uint8) g, (uint8) b);
            }
        danceShown = idx;
    }
    return danceImg;
}

static File novaFile() { return d4wnHome().getChildFile ("nova.txt"); }
bool Hologram::talks() { static int on = novaFile().loadFileAsString().trim() == "0" ? 0 : 1; return on != 0; }
void Hologram::setTalks (bool on) { novaFile().getParentDirectory().createDirectory(); novaFile().replaceWithText (on ? "1" : "0"); }

Hologram::Hologram (Session& session) : s (session)
{
    setInterceptsMouseClicks (false, true);   /* only the answer buttons take a click */
    for (int i = 0; i < 3; ++i)
    {
        addChildComponent (answer[i]);
        answer[i].textHeight = 10.5f;
        answer[i].onClick = [this, i]
        {
            if (questionIdx == -2)
            {
                if (i == 0)
                    for (auto* t : s.tracks())
                        if (t->itemID.toString() == offerTrack)
                        {
                            const auto d = offerDesc;
                            MessageManager::callAsync ([this, t, d] { s.setInstrument (*t, &d); });
                            say ("Loaded. Play a few notes - tell me it's not better.");
                            return;
                        }
                say (i == 0 ? "That track is gone - next time." : "Fair. It's there when you want it.");
                return;
            }
            if (questionIdx < 0) return;
            const auto& q = nova::questions[questionIdx];
            s.setUiSetting (String ("nova.") + q.key, i + 1);
            say (q.replies[i]);
        };
    }
    nextThink = t0 + 1000.0;
    nextGap = 150000.0 + rnd.nextFloat() * 150000.0;
    idleSince = t0;
    all().add (this);
    setMouseCursor (MouseCursor::PointingHandCursor);
    loadFigure();
    glitchAt = t0 + 4000.0;
}

void Hologram::resized()
{
    update();
    auto b = bubbleArea().toNearestInt();
    auto row = Rectangle<int> (b.getX() + 10, b.getBottom() - 34, b.getWidth() - 20, 24);
    const int n = questionIdx == -2 ? 2 : 3, w = (row.getWidth() - 4 * (n - 1)) / n;
    for (int i = 0; i < n; ++i) { answer[i].setBounds (row.removeFromLeft (w)); row.removeFromLeft (4); }
}

Rectangle<float> Hologram::bubbleArea() const
{
    /* low on the figure, above NEXT STEP; taller when it asks */
    const float h = guide ? 138.0f : questionIdx != -1 ? 118.0f : 86.0f;
    return Rectangle<float> (12.0f, (float) getHeight() - h - 14.0f, (float) getWidth() - 24.0f, h);
}

String Hologram::pick (const char* const* lines, int n, const String& bag)
{
    /* a shuffled bag per kind of line: nothing repeats until the bag is empty */
    auto& b = bags[bag];
    if (b.isEmpty()) { for (int i = 0; i < n; ++i) b.add (i); for (int i = n - 1; i > 0; --i) b.swap (i, rnd.nextInt (i + 1)); }
    return lines[b.removeAndReturn (b.size() - 1)];
}

void Hologram::say (const String& text, int question)
{
    line = text;
    questionIdx = question;
    lineAt = lastSpoke = clockMs();
    ++spoken;
    for (int i = 0; i < 3; ++i)
    {
        answer[i].setVisible (false);
        if (question >= 0) answer[i].text = nova::questions[question].answers[i];
        if (question == -2) answer[i].text = i == 0 ? "LOAD IT" : i == 1 ? "NOT NOW" : "";
    }
    resized();
    repaint();
}

bool Hologram::synthTip (const String& trackId, const String& role)
{
    /* the genre she was told: 1 techno, 2 hip-hop, 3 something weird */
    const int g = s.uiSetting ("nova.genre", 0);
    const String genre = g == 1 ? "techno" : g == 2 ? "hiphop" : g == 3 ? "weird" : "";
    Array<PluginDescription> installed = s.swtdInstruments();
    struct Cand { const synthtips::Tip* tip; const PluginDescription* desc; };
    std::vector<Cand> have, missing;
    for (auto& tip : synthtips::tips)
    {
        const String roles (tip.roles);
        if (role.isNotEmpty() ? ! StringArray::fromTokens (roles, " ", "").contains (role) : roles.contains ("drums")) continue;
        if (role.isEmpty() && genre.isNotEmpty() && ! String (tip.genres).contains (genre)) continue;
        const PluginDescription* d = nullptr;
        for (auto& p : installed) if (synthtips::squash (p.name).contains (tip.key)) { d = &p; break; }
        (d != nullptr ? have : missing).push_back ({ &tip, d });
    }
    if (have.empty() && missing.empty()) return false;
    lastSynthTip = clockMs();
    if (! have.empty() && trackId.isNotEmpty())
    {
        const auto& c = have[(size_t) rnd.nextInt ((int) have.size())];
        offerDesc = *c.desc;
        offerTrack = trackId;
        say (String::fromUTF8 (c.tip->line) + " Want it on this track?", -2);
        return true;
    }
    const auto& pool = ! have.empty() ? have : missing;
    const auto& c = pool[(size_t) rnd.nextInt ((int) pool.size())];
    say (String::fromUTF8 (c.tip->line) + (c.desc == nullptr ? " Free in P0RT4L." : ""));
    return true;
}

#define NOVA_PICK(arr) pick (nova::arr, (int) std::size (nova::arr), #arr)

void Hologram::think()
{
    if (guide || touring || ! talks()) return;
    const double now = clockMs();
    auto& tr = s.edit->getTransport();
    const bool playing = tr.isPlaying(), recording = tr.isRecording();
    const int tracks = s.tracks().size();
    if (Desktop::getInstance().getMainMouseSource().getLastMouseDownTime().toMilliseconds() > Time::currentTimeMillis() - 1500) idleSince = now;
    const bool busy = recording || (line.isNotEmpty() && now - lineAt < 12000.0);
    if (playing) { if (playingSince == 0) { playingSince = now; praisedThisPlay = false; longLoopSaid = false; } }
    else playingSince = 0;

    /* things that just happened get an answer fast */
    if (wasRecording && ! recording) { wasRecording = false; say (NOVA_PICK (tookTake)); return; }
    wasRecording = recording;
    /* a new track with the plain 4AM, or a track named "bass", "pad" ...: which SWTD synth fits */
    {
        const bool firstLook = knownTracks.empty() && lastTracks < 0;
        for (auto* t : s.tracks())
        {
            const auto id = t->itemID.toString();
            const bool fresh = knownTracks.insert (id).second && ! firstLook;
            if (busy || recording || now - lastSynthTip < 45000.0) continue;
            if (s.isRack (*t)) continue;   /* the D4WN rack is a drum machine already */
            const auto role = synthtips::roleOf (t->getName());
            const bool plain = t->pluginList.getPluginsOfType<te::FourOscPlugin>().size() > 0 || t->pluginList.getPluginsOfType<FourAmPlugin>().size() > 0;
            if (plain && (fresh || (role.isNotEmpty() && tipped.count (id + role) == 0)))
            {
                tipped.insert (id + role);
                if (synthTip (id, role)) { lastTracks = tracks; return; }
            }
        }
    }
    if (lastTracks >= 0 && tracks > lastTracks && ! busy && now - lastSpoke > 30000.0) { lastTracks = tracks; say (NOVA_PICK (newTrack)); return; }
    lastTracks = tracks;
    if (busy) return;

    if (! greeted && now - t0 > 15000.0)
    {
        greeted = true;
        const int h = Time::getCurrentTime().getHours();
        if (h >= 5 && h < 11) say (NOVA_PICK (morning));
        else if (h >= 11 && h < 18) say (NOVA_PICK (day));
        else if (h >= 18 && h < 23) say (NOVA_PICK (evening));
        else say (NOVA_PICK (night));
        return;
    }
    if (now - lastSpoke < nextGap) return;

    if (playing && now - playingSince > 300000.0 && ! longLoopSaid) { longLoopSaid = true; nextGap = 150000.0 + rnd.nextFloat() * 150000.0; say (NOVA_PICK (longLoop)); return; }
    if (playing && now - playingSince > 40000.0 && ! praisedThisPlay)
    {
        praisedThisPlay = true;
        nextGap = 150000.0 + rnd.nextFloat() * 150000.0;
        /* every third time a question, else a compliment or a tip from what she hears */
        if (spoken % 3 == 2)
            for (int k = 0; k < (int) std::size (nova::questions); ++k)
            {
                const int q = (k + spoken) % (int) std::size (nova::questions);
                if (s.uiSetting (String ("nova.") + nova::questions[q].key, 0) == 0) { say (nova::questions[q].text, q); return; }
            }
        if (rnd.nextBool())
        {
            if (auto* m = s.monitor())
            {
                /* a quick look at the mix: low-mid build-up, harsh top, no weight, clipping */
                constexpr int n = 4096;
                HeapBlock<float> l (n), r (n);
                m->lastSamples (l, r, n);
                auto band = [&] (float hz)
                {
                    const double w = 2.0 * MathConstants<double>::pi * hz / s.engine.getDeviceManager().getSampleRate();
                    double s1 = 0, s2 = 0; const double c = 2.0 * std::cos (w);
                    for (int i = 0; i < n; ++i) { const double v = 0.5 * (l[i] + r[i]) + c * s1 - s2; s2 = s1; s1 = v; }
                    return std::sqrt (s1 * s1 + s2 * s2 - c * s1 * s2) / n;
                };
                float peak = 0; for (int i = 0; i < n; ++i) peak = jmax (peak, std::abs (l[i]), std::abs (r[i]));
                const double sub = band (60) + band (90), low = band (120), mud = band (250) + band (320), mid = band (1000), top = band (3500) + band (4500);
                const double all = sub + low + mud + mid + top + 1.0e-9;
                if (peak > 0.02f)
                {
                    if (peak > 0.99f) { say (NOVA_PICK (tipLoud)); return; }
                    if (mud / all > 0.42) { say (NOVA_PICK (tipMud)); return; }
                    if (top / all > 0.35) { say (NOVA_PICK (tipHarsh)); return; }
                    if ((sub + low) / all < 0.12) { say (NOVA_PICK (tipThin)); return; }
                }
            }
            if (rnd.nextInt (7) == 0) { glitchLine(); return; }   /* the thread runs through her idle talk too */
            say (NOVA_PICK (tipGeneral));
            return;
        }
        if (rnd.nextInt (4) == 0 && synthTip ({}, {})) return;
        bool drums = false, bass = false;
        for (auto* t : s.tracks()) { drums = drums || s.isRack (*t); bass = bass || t->getName().containsIgnoreCase ("bass"); }
        const int r = rnd.nextInt (3);
        if (r == 0 && drums) say (NOVA_PICK (praiseDrums));
        else if (r == 1 && bass) say (NOVA_PICK (praiseBass));
        else say (NOVA_PICK (praiseGeneral));
        return;
    }
    if (! playing && now - idleSince > 240000.0) { idleSince = now; nextGap = 200000.0 + rnd.nextFloat() * 200000.0; say (NOVA_PICK (idle)); }
}

void Hologram::update()
{
    const bool run = (guide || enabled()) && isShowing() && getHeight() > 160 && img.isValid();
    if (run && ! isTimerRunning()) startTimerHz (24);
    if (! run && isTimerRunning()) stopTimer();
}

void Hologram::timerCallback()
{
    if (clockMs() > nextThink) { nextThink = clockMs() + 1000.0; think(); }
    if (! guide && ! enabled()) { stopTimer(); repaint(); return; }
    const double now = clockMs();
    if (now > glitchAt && glitchUntil < now)
    {
        glitchUntil = now + 120.0 + rnd.nextFloat() * 220.0;
        glitchY = rnd.nextFloat();
        glitchH = 0.02f + rnd.nextFloat() * 0.06f;
        glitchDx = (rnd.nextBool() ? 1.0f : -1.0f) * (3.0f + rnd.nextFloat() * 6.0f);
        glitchAt = now + 5000.0 + rnd.nextFloat() * 9000.0;
    }
    repaint();
}

/* small deterministic noise for the projector: the same time gives the same picture (shots, tests) */
static float holoHash (float x, float seed)
{
    const float v = std::sin (x * 127.1f + seed * 311.7f) * 43758.5453f;
    return v - std::floor (v);
}
static float holoNoise (float x, float seed)   /* smooth 0..1 */
{
    const float i = std::floor (x), f = x - i, u = f * f * (3.0f - 2.0f * f);
    return holoHash (i, seed) + (holoHash (i + 1.0f, seed) - holoHash (i, seed)) * u;
}

void Hologram::paint (Graphics& g)
{
    if ((! guide && ! enabled()) || ! img.isValid() || getHeight() < 160) return;
    const double now = clockMs();
    const float t = (float) ((now - t0) / 1000.0);
    /* standing still <-> dancing: the projector re-projects her - the old picture fades out, a glitch, the new
       one fades in (0.5 s), never two of her at once and never a jump */
    {
        const float dt = (float) jlimit (0.0, 0.2, (now - danceMixAt) / 1000.0);
        danceMixAt = now;
        const float before = danceMix;
        danceMix = wantsDance() ? jmin (1.0f, danceMix + dt / 0.5f) : jmax (0.0f, danceMix - dt / 0.5f);
        if ((before < 0.5f) != (danceMix < 0.5f) && glitchUntil < now)
        {
            glitchUntil = now + 160.0; glitchY = 0.15f + 0.5f * rnd.nextFloat(); glitchH = 0.05f + 0.06f * rnd.nextFloat();
            glitchDx = (rnd.nextBool() ? 1.0f : -1.0f) * 6.0f;
        }
    }
    const Image& danceFig = danceMix > 0.0f ? figureNow() : img;
    /* big: the figure is wider than the inspector, her sides and (on small screens) her legs are cut off */
    const float sc = (float) getWidth() * (male() ? 1.45f : 1.55f) / ((float) img.getWidth() * 0.84f);
    const float w = img.getWidth() * sc, h = img.getHeight() * sc;
    const float breathe = 1.0f + 0.006f * std::sin (t * MathConstants<float>::twoPi / 5.5f);
    const float sway = 1.4f * std::sin (t * MathConstants<float>::twoPi / 9.0f);
    const bool glitch = now < glitchUntil;
    float alpha = 0.42f + 0.03f * std::sin (t * 1.7f);
    if (glitch) alpha *= 0.55f + 0.45f * rnd.nextFloat();
    const float hover = 2.5f * std::sin (t * MathConstants<float>::twoPi / 6.5f);   /* she floats, barely */
    const float x = (getWidth() - w) * 0.5f + sway, y = 18.0f - img.getHeight() * 0.02f * sc - h * (breathe - 1.0f) + hover;
    auto dest = Rectangle<float> (x, y, w, h * breathe);
    alpha *= 0.96f + 0.08f * rnd.nextFloat();   /* the projector's own tiny unrest */
    auto drawWith = [&] (const Image& fig, float layerAlpha)
    {
    const float alpha0 = alpha; float alpha = alpha0 * layerAlpha;
    /* the bloom: a soft halo that breathes with her */
    if (glow.isValid())
    {
        g.setOpacity (alpha * (0.55f + 0.2f * std::sin (t * MathConstants<float>::twoPi / 5.5f)));
        g.drawImage (glow, dest.expanded (w * 0.06f, h * 0.02f), RectanglePlacement::stretchToFit);
    }
    /* the projector is never steady: slow drift plus now and then a short dip, like a lamp that hiccups */
    alpha *= 0.9f + 0.1f * holoNoise (t * 0.7f, 11.0f) + 0.06f * holoNoise (t * 5.3f, 12.0f);
    {
        const float k = std::fmod (t, 2.3f) / 2.3f;
        if (holoHash (std::floor (t / 2.3f), 13.0f) > 0.8f && k < 0.06f) alpha *= 0.55f + 0.45f * (k / 0.06f);
    }
    /* ghost images that never quite line up, and drift apart now and then */
    {
        const float drift = 1.5f + 3.5f * std::pow (holoNoise (t * 0.4f, 14.0f), 3.0f);
        g.setOpacity (alpha * 0.2f);
        g.drawImage (fig, dest.translated (drift, 0.0f), RectanglePlacement::stretchToFit);
        g.setOpacity (alpha * 0.1f);
        g.drawImage (fig, dest.translated (-drift * 0.7f, 0.5f), RectanglePlacement::stretchToFit);
    }
    g.setOpacity (alpha);
    drawFigure (g, fig, dest, t, headEnd, &fig == &img);
    /* interference: soft bands of light wander through her at their own pace, up and down, wide and thin,
       brighter and fainter - never the same twice. Each band is three stacked clips, so its edges are soft. */
    auto band = [&] (float cy, float hgt, float bright)
    {
        for (int k = 0; k < 3; ++k)
        {
            const float hh = hgt * (1.0f - 0.3f * (float) k);
            Graphics::ScopedSaveState ss (g);
            g.reduceClipRegion (Rectangle<float> (dest.getX(), cy - hh * 0.5f, dest.getWidth(), hh).toNearestInt());
            g.setOpacity (jmin (1.0f, alpha * bright * 0.45f));
            drawFigure (g, fig, dest, t, headEnd, &fig == &img);
        }
    };
    {
        const float H = dest.getHeight();
        /* a slow wide one, drifting down */
        band (dest.getY() + H * std::fmod (t * 0.045f + 0.3f, 1.25f) - H * 0.1f, H * 0.16f, 0.6f + 0.6f * holoNoise (t * 0.5f, 21.0f));
        /* a thin quick one, upward, only some of the time */
        const float u = holoNoise (t * 0.23f, 22.0f);
        if (u > 0.45f) band (dest.getBottom() - H * std::fmod (t * 0.21f, 1.2f), H * 0.025f, (u - 0.45f) * 3.0f);
        /* now and then the whole projection rescans from the feet up, fast */
        const float cyc = 23.0f, ph = std::fmod (t + 9.0f, cyc);
        if (holoHash (std::floor ((t + 9.0f) / cyc), 23.0f) > 0.35f && ph < 1.1f)
            band (dest.getBottom() - H * (ph / 1.1f), H * 0.07f, 1.6f);
    }
    /* thin tear lines: a single row of the picture flashes and shifts for a frame or two */
    for (int i = 0; i < 3; ++i)
    {
        const float slot = std::floor (t * 6.0f + (float) i * 0.37f);
        if (holoHash (slot, 31.0f + (float) i) < 0.88f) continue;
        const float ly = dest.getY() + dest.getHeight() * holoHash (slot, 41.0f + (float) i);
        Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (Rectangle<float> (dest.getX(), ly, dest.getWidth(), 1.5f + 2.0f * holoHash (slot, 51.0f)).toNearestInt());
        g.setOpacity (jmin (1.0f, alpha * 1.8f));
        drawFigure (g, fig, dest.translated ((holoHash (slot, 61.0f) - 0.5f) * 10.0f, 0), t, headEnd, &fig == &img);
    }
    /* dust in the beam: specks that drift up through the light and twinkle */
    for (int i = 0; i < 26; ++i)
    {
        const float fi = (float) i;
        const float sp = 0.025f + 0.05f * holoHash (fi, 71.0f);
        const float py = 1.0f - std::fmod (t * sp + holoHash (fi, 72.0f), 1.0f);
        const float px = 0.3f + 0.4f * holoHash (fi, 73.0f) + 0.02f * std::sin (t * (0.5f + holoHash (fi, 74.0f)) + fi);
        const float tw = std::pow (0.5f + 0.5f * std::sin (t * (1.0f + 2.0f * holoHash (fi, 75.0f)) + fi * 2.1f), 4.0f);
        const float r = 0.6f + 1.0f * holoHash (fi, 76.0f);
        g.setColour (theme::GLOW.withAlpha (jmin (1.0f, 0.55f * tw * alpha * 2.0f)));
        g.fillEllipse (dest.getX() + dest.getWidth() * px - r, dest.getY() + dest.getHeight() * py - r, r * 2, r * 2);
    }
    };
    if (danceMix <= 0.0f || &danceFig == &img) drawWith (img, 1.0f);
    else if (danceMix < 0.5f) drawWith (img, 1.0f - 2.0f * danceMix);
    else drawWith (danceFig, 2.0f * danceMix - 1.0f);
    if (glitch)
    {
        /* a band of the projection slips sideways for a moment */
        Graphics::ScopedSaveState ss (g);
        auto band = dest.withY (dest.getY() + dest.getHeight() * glitchY).withHeight (dest.getHeight() * glitchH);
        g.reduceClipRegion (band.toNearestInt());
        g.setColour (theme::dark (0xff0d0f12));
        g.fillRect (band);
        g.setOpacity (alpha * 1.3f);
        const Image& gf = danceMix >= 0.5f ? danceFig : img;
        drawFigure (g, gf, dest.translated (glitchDx, 0), t, headEnd, &gf == &img);
    }
    /* she melts into the panel at the top and bottom edge */
    g.setOpacity (1.0f);
    const Colour bgc = theme::dark (0xff0d0f12);
    g.setGradientFill (ColourGradient (bgc, 0, 0, bgc.withAlpha (0.0f), 0, 34, false));
    g.fillRect (0, 0, getWidth(), 34);
    g.setGradientFill (ColourGradient (bgc.withAlpha (0.0f), 0, (float) getHeight() - 60, bgc, 0, (float) getHeight(), false));
    g.fillRect (0, getHeight() - 60, getWidth(), 60);
    /* scanlines that run down slowly, only over the figure */
    g.setOpacity (1.0f);
    const float off = std::fmod (t * (9.0f + 6.0f * holoNoise (t * 0.3f, 81.0f)), 4.0f);
    g.setColour (theme::dark (0xff0d0f12).withAlpha (0.28f + 0.12f * holoNoise (t * 0.9f, 82.0f)));
    for (float yy = dest.getY() + off; yy < dest.getBottom(); yy += 4.0f)
        g.fillRect (dest.getX(), yy, dest.getWidth(), 1.0f);

    /* D4WN speaks: glass box, cyan edge, the text types itself, then fades */
    if (line.isNotEmpty())
    {
        const double age = now - lineAt;
        const double typed = age / 1000.0 * 38.0;
        const double hold = guide ? 1.0e12 : questionIdx != -1 ? 30000.0 : (double) line.length() / 38.0 * 1000.0 + 8000.0;
        if (age > hold + 900.0) { line = {}; questionIdx = -1; for (auto& a : answer) a.setVisible (false); resized(); return; }
        const float fade = age > hold ? (float) (1.0 - (age - hold) / 900.0) : 1.0f;
        auto b = bubbleArea();
        Path box = theme::chamfer (b, 8.0f);
        g.setOpacity (1.0f);
        g.setColour (theme::GLOW.withAlpha (0.10f * fade));
        g.strokePath (box, PathStrokeType (5.0f));
        g.setColour (theme::dark (0xff081016).withAlpha (0.86f * fade));
        g.fillPath (box);
        g.setColour (theme::GLOW.withAlpha (0.8f * fade));
        g.strokePath (box, PathStrokeType (1.0f));
        auto tx = b.reduced (12, 8);
        g.setColour (theme::GLOW.withAlpha (fade));
        g.setFont (theme::font (10.0f));
        g.drawText ("//  D4WN", tx.removeFromTop (14), Justification::centredLeft);
        const int shown = jmin (line.length(), (int) typed);
        AttributedString as;
        as.append (line.substring (0, shown), theme::font (13.0f, false), theme::TEXT.withAlpha (fade));
        as.setWordWrap (AttributedString::byWord);
        TextLayout tl; tl.createLayout (as, tx.getWidth());
        tl.draw (g, tx.withHeight (tl.getHeight() + 2));
        if (shown < line.length() || std::fmod (age / 500.0, 2.0) < 1.0)
        {
            /* the cursor sits after the last typed letter */
            const auto lastLine = tl.getNumLines() > 0 ? &tl.getLine (tl.getNumLines() - 1) : nullptr;
            const float cx = tx.getX() + (lastLine != nullptr ? lastLine->getLineBoundsX().getEnd() : 0.0f) + 3.0f;
            const float cy = tx.getY() + (lastLine != nullptr ? lastLine->lineOrigin.y - lastLine->ascent : 0.0f);
            g.setColour (theme::GLOW.withAlpha (fade));
            g.fillRect (cx, cy + 1.0f, 6.0f, 13.0f);
        }
        if (questionIdx != -1 && shown >= line.length())
            for (auto& a : answer) if (! a.isVisible() && a.text.isNotEmpty()) a.setVisible (true);
    }
}

void Hologram::mouseUp (const MouseEvent& e)
{
    if (guide || questionIdx != -1 || e.mouseWasDraggedSinceMouseDown()) return;
    ++clicks;
    const int r = rnd.nextInt (100);
    if (clicks > 3 && r < 14) { glitchLine(); return; }
    if (r < 42) { say (pick (nova::snark, (int) std::size (nova::snark), "snark")); return; }
    say (pick (nova::clicked, (int) std::size (nova::clicked), "clicked"));
}

/* the glitch thread: the next line of it, in order, remembered across sessions; the projection stutters with it */
static File glitchFile() { return d4wnHome().getChildFile ("hologram_trace.txt"); }
void Hologram::glitchLine()
{
    const int n = (int) std::size (nova::glitch);
    const int i = jmax (0, glitchFile().loadFileAsString().trim().getIntValue());
    glitchFile().getParentDirectory().createDirectory();
    glitchFile().replaceWithText (String ((i + 1) % (n + 8)));      /* after the last one: a quiet stretch, then it starts over */
    if (i >= n) { say (pick (nova::snark, (int) std::size (nova::snark), "snark")); return; }
    String text (nova::glitch[i]);
    /* now and then a few letters come through broken */
    if (rnd.nextInt (3) == 0)
        for (int k = 0; k < 2 + rnd.nextInt (3); ++k)
        {
            const int at = rnd.nextInt (jmax (1, text.length()));
            if (CharacterFunctions::isLetter (text[at])) text = text.replaceSection (at, 1, String::charToString ((juce_wchar) "#%&/\\_0"[rnd.nextInt (7)]));
        }
    const double now = clockMs();
    glitchUntil = now + 260.0 + rnd.nextFloat() * 260.0;
    glitchY = rnd.nextFloat() * 0.7f; glitchH = 0.05f + rnd.nextFloat() * 0.12f; glitchDx = (rnd.nextFloat() - 0.5f) * 30.0f;
    say (text);
}
