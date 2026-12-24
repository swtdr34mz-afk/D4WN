/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
#include "Hologram.h"
#include "Light.h"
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
bool Hologram::enabledNext() { return holoFile().loadFileAsString().trim() != "0"; }
void Hologram::setEnabled (bool on)
{
    holoFile().getParentDirectory().createDirectory();
    holoFile().replaceWithText (on ? "1" : "0");
}

Array<Hologram*>& Hologram::all() { static Array<Hologram*> a; return a; }
Hologram::~Hologram() { all().removeFirstMatchingValue (this); }

void Hologram::loadFigure()
{
    img = ImageCache::getFromMemory (BinaryData::hologram_png, BinaryData::hologram_pngSize);
    glow = ImageCache::getFromMemory (BinaryData::hologram_glow_png, BinaryData::hologram_glow_pngSize);
    headEnd = 0.175f;   /* head and hair: top of the picture down to the neck */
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

/* her clips: 'HOLO', count, fps, width, height, x0, x1, y1 (the clips keep the top y1 of their frame), then per clip
   id, pool, frame count and the frame sizes, then the JPEGs (grey: brightness only, the colours come from the still) */
/* Windows, Linux: next to the program (a .deb puts it in /usr/share/d4wn); Mac: in the app's Resources */
static File dancePackFile()
{
    const auto exe = File::getSpecialLocation (File::currentExecutableFile);
   #if JUCE_MAC
    return exe.getParentDirectory().getSiblingFile ("Resources").getChildFile (D4WN_DANCE_PACK);
   #else
    const auto beside = exe.getSiblingFile (D4WN_DANCE_PACK);
    return beside.existsAsFile() ? beside : exe.getParentDirectory().getSiblingFile ("share/d4wn").getChildFile (D4WN_DANCE_PACK);
   #endif
}

namespace
{
    struct ClipPack
    {
        int fps = 10, w = 0, h = 0; float x0 = 0, x1 = 1, y1 = 1;
        struct Clip { int pool = 0; std::vector<std::pair<const uint8*, int>> frames; };
        std::vector<Clip> clips;
        static const ClipPack& get()
        {
            static ClipPack p = [] {
                ClipPack k;
                /* the clips are a file next to the program (CMakeLists.txt, D4WN_DANCE_PACK), read from the disk as she
                   dances; without it she just stands still */
                static std::unique_ptr<juce::MemoryMappedFile> whole;
                whole = std::make_unique<juce::MemoryMappedFile> (dancePackFile(), juce::MemoryMappedFile::readOnly);
                const auto* d = (const uint8*) whole->getData();
                const int size = d != nullptr ? (int) whole->getSize() : 0;
                if (size < 24 || std::memcmp (d, "HOLO", 4) != 0) return k;
                auto u16 = [d] (int at) { return (int) (d[at] | (d[at + 1] << 8)); };
                auto u32 = [d] (int at) { return (int) ((uint32) d[at] | ((uint32) d[at + 1] << 8) | ((uint32) d[at + 2] << 16) | ((uint32) d[at + 3] << 24)); };
                auto f32 = [&] (int at) { uint32 v = (uint32) u32 (at); float f; std::memcpy (&f, &v, 4); return f; };
                const int n = u16 (4); k.fps = u16 (6); k.w = u16 (8); k.h = u16 (10);
                k.x0 = f32 (12); k.x1 = f32 (16); k.y1 = f32 (20);
                int at = 24;
                std::vector<std::vector<int>> sizes;
                for (int i = 0; i < n && at + 8 <= size; ++i)
                {
                    Clip c; c.pool = u16 (at + 2); const int fr = u32 (at + 4); at += 8;
                    std::vector<int> sz; for (int f = 0; f < fr; ++f) { sz.push_back (u32 (at)); at += 4; }
                    k.clips.push_back (c); sizes.push_back (sz);
                }
                for (size_t i = 0; i < k.clips.size(); ++i)
                    for (int len : sizes[i]) { if (at + len > size) break; k.clips[i].frames.push_back ({ d + at, len }); at += len; }
                return k; } ();
            return p;
        }
    };
}

int Hologram::clipCount() { return (int) ClipPack::get().clips.size(); }
int Hologram::clipRate() { return jmax (1, ClipPack::get().fps); }
int Hologram::clipFrames (int c) { auto& p = ClipPack::get(); return isPositiveAndBelow (c, (int) p.clips.size()) ? (int) p.clips[(size_t) c].frames.size() : 0; }
Image Hologram::clipPicture (int c, int frame, int height)
{
    if (! isPositiveAndBelow (frame, clipFrames (c))) return {};
    const auto& f = ClipPack::get().clips[(size_t) c].frames[(size_t) frame];
    auto im = ImageFileFormat::loadFrom (f.first, (size_t) f.second);
    if (! im.isValid()) return {};
    im = im.rescaled (jmax (1, height * im.getWidth() / im.getHeight()), height, Graphics::mediumResamplingQuality).convertedToFormat (Image::RGB);
    Image out (Image::ARGB, im.getWidth(), im.getHeight(), true, SoftwareImageType());
    Image::BitmapData s (im, Image::BitmapData::readOnly), d (out, Image::BitmapData::writeOnly);
    for (int y = 0; y < s.height; ++y)
        for (int x = 0; x < s.width; ++x)
        {
            const auto p = s.getPixelColour (x, y);
            const uint8 a = jmax (p.getRed(), p.getGreen(), p.getBlue());
            if (a >= 8) reinterpret_cast<PixelARGB*> (d.getPixelPointer (x, y))->setARGB (a, p.getRed(), p.getGreen(), p.getBlue());
        }
    return out;
}

Rectangle<float> Hologram::danceArea (float sway, float hover) const
{
    /* she fills the panel from the top of her head (about 6 % down the clip frame) to just below her knees */
    const auto& p = ClipPack::get();
    const float frameH = p.h > 0 ? (float) p.h / jmax (0.1f, p.y1) : 1280.0f;   /* the clips keep only the top y1 of the frame */
    const float aspect = p.w > 0 ? (float) p.w / frameH : 0.5625f;
    const float fit = 0.80f;   /* the panel ends just below her knees (80 % down the clip frame) */
    const float h = ((float) getHeight() - 14.0f - 4.0f) / (fit - 0.06f), w = h * aspect;
    return { (getWidth() - w) * 0.5f + sway, 14.0f - 0.06f * h + hover * 0.4f, w, h };
}

const Hologram::Gray& Hologram::gray (int clip, int frame)
{
    for (auto* g : { &grayA, &grayB }) if (g->clip == clip && g->frame == frame) return *g;
    Gray& g = (grayA.clip == clip && grayA.frame == frame - 1) ? grayB : grayA;   /* keep the neighbour */
    const auto& p = ClipPack::get();
    const auto& f = p.clips[(size_t) clip].frames[(size_t) frame];
    auto im = ImageFileFormat::loadFrom (f.first, (size_t) f.second);
    g.clip = clip; g.frame = frame;
    g.rgb.assign ((size_t) (p.w * p.h * 3), 0);
    if (im.isValid() && im.getWidth() == p.w && im.getHeight() == p.h)
    {
        im = im.convertedToFormat (Image::RGB);
        Image::BitmapData b (im, Image::BitmapData::readOnly);
        for (int y = 0; y < p.h; ++y)
        {
            auto* o = &g.rgb[(size_t) (y * p.w * 3)];
            const auto* px = b.getLinePointer (y);
            for (int x = 0; x < p.w; ++x, px += b.pixelStride, o += 3) { const auto* c = reinterpret_cast<const PixelRGB*> (px); o[0] = c->getRed(); o[1] = c->getGreen(); o[2] = c->getBlue(); }
        }
    }
    return g;
}

/* one picture of her: the two frames around the playhead blended (smooth at any tempo), in the clip's own
   colours; black is the empty air around her, and she fades out at the edges of the area the clips cover */
void Hologram::composeClip (int clip, double pos)
{
    const auto& p = ClipPack::get();
    const int n = (int) p.clips[(size_t) clip].frames.size();
    if (n == 0) return;
    if (clip == clipImgClip && std::abs (pos - clipImgPos) < 1e-6) return;
    const double fp = jlimit (0.0, (double) (n - 1), pos * (double) (n - 1));
    const int i0 = (int) fp, i1 = jmin (n - 1, i0 + 1);
    const float fr = (float) (fp - i0);
    const auto& a = gray (clip, i0);
    const auto& b = gray (clip, i1);
    if (! clipImg.isValid() || clipImg.getWidth() != p.w) clipImg = Image (Image::ARGB, p.w, p.h, true);
    Image::BitmapData dst (clipImg, Image::BitmapData::writeOnly);
    /* whole numbers only: this runs for every pixel of her, 24 times a second */
    const int fi = jlimit (0, 256, roundToInt (fr * 256.0f));
    std::vector<int> edge ((size_t) p.w);
    for (int x = 0; x < p.w; ++x) { const float fx = (float) x / (float) p.w; edge[(size_t) x] = roundToInt (jlimit (0.0f, 1.0f, jmin (fx, 1.0f - fx) / 0.07f) * 256.0f); }
    for (int y = 0; y < p.h; ++y)
    {
        const int ey = roundToInt (jlimit (0.0f, 1.0f, (1.0f - (float) y / (float) p.h) / 0.12f) * 256.0f);
        const auto* pa = &a.rgb[(size_t) (y * p.w * 3)]; const auto* pb = &b.rgb[(size_t) (y * p.w * 3)];
        auto* line = dst.getLinePointer (y);
        for (int x = 0; x < p.w; ++x, pa += 3, pb += 3, line += dst.pixelStride)
        {
            const int m = edge[(size_t) x] * ey;   /* 0 .. 65536 */
            const auto mix = [&] (int q) { return (uint8) (((((int) pa[q] << 8) + ((int) pb[q] - (int) pa[q]) * fi) >> 8) * (m >> 4) >> 12); };
            const uint8 r = mix (0), g = mix (1), bl = mix (2), al = jmax (r, g, bl);
            auto* px = reinterpret_cast<PixelARGB*> (line);
            if (al < 6) px->setARGB (0, 0, 0, 0); else px->setARGB (al, r, g, bl);
        }
    }
    clipImgClip = clip; clipImgPos = pos;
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
                            MessageManager::callAsync ([this, id = t->itemID, d] { if (auto* at = dynamic_cast<te::AudioTrack*> (te::findTrackForID (*s.edit, id))) s.setInstrument (*at, &d); });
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
    line = theme::keys (text);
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

/* (the load self-test has no window manager: it measures her as if D4WN were in front) */
static bool inFront() { return Hologram::alwaysInFront || Process::isForegroundProcess(); }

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
    /* always the full rate while she is seen: her slow breathing at half of it stuttered (5.9 - 6.2), and a D4WN on
       the second screen is looked at too */
    /* light graphics: she stands still; only what she says and a glitch now and then are drawn */
    if (light::now() && ! guide)
    {
        if (getTimerInterval() != 500) { startTimer (500); repaint(); }
        if (line != lightLine || (line.isNotEmpty() && now - lineAt < 14000.0)) { lightLine = line; repaint(); }
        return;
    }
    if (getTimerInterval() != 1000 / 24) startTimerHz (24);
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
    g.setImageResamplingQuality (Graphics::highResamplingQuality);   /* she is drawn bigger than her frames: smooth, not blocky */
    const double now = clockMs();
    const float t = (float) ((now - t0) / 1000.0);
    /* the director: what she does right now (see HoloDirector.h) */
    {
        auto& tr = s.edit->getTransport();
        const bool canMove = ! light::now() && ! guide && dances() && ! ClipPack::get().clips.empty();
        holo::DirectorIn in;
        in.nowMs = now;
        in.playing = canMove && (shotPlaying >= 0 ? shotPlaying == 1 : tr.isPlaying());
        const auto pos = tr.getPosition();
        const double songBeat = s.edit->tempoSequence.toBeats (pos).inBeats();
        in.bpm = s.edit->tempoSequence.getTempoAt (pos).getBpm();
        /* her own beat counter: it runs on while the song plays, also when the song loops or jumps, and stays on
           the song's beat and bar (a loop round must not restart her clip) */
        if (in.playing)
        {
            if (! counting) { danceBeat = songBeat; counting = true; }
            else
            {
                danceBeat += jlimit (0.0, 0.25, (now - danceBeatAt) / 60000.0 * in.bpm);
                double d = std::fmod (songBeat - danceBeat, 4.0);   /* where the song's bar is against hers */
                if (d > 2.0) d -= 4.0;
                if (d < -2.0) d += 4.0;
                danceBeat += std::abs (d) > 0.25 ? d : d * 0.2;      /* off by a lot (a jump): snap; a little: glide */
            }
        }
        else counting = false;
        danceBeatAt = now;
        in.beat = danceBeat;
        if (now > energyAt)   /* how busy the drums are, looked at once a second */
        {
            energyAt = now + 1000.0;
            const float d = s.drumsPerBar();
            energy = d <= 0.0f ? 0 : d < 6.0f ? 1 : d < 14.0f ? 2 : 3;
        }
        in.energy = shotEnergy >= 0 ? shotEnergy : energy;
        in.msSinceInput = shotInputMs >= 0 ? shotInputMs
                        : (double) (Time::getCurrentTime() - Desktop::getInstance().getMainMouseSource().getLastMouseDownTime()).inMilliseconds();
        if (! canMove) in.msSinceInput = 0;   /* no idle scenes either */
        if (! directorReady)
        {
            const auto& pk = ClipPack::get();
            std::vector<holo::ClipInfo> ci;
            for (auto& c : pk.clips) ci.push_back ({ c.pool, (double) c.frames.size() / (double) jmax (1, pk.fps) });
            director.setClips (ci);
            director.seed ((uint32) Time::currentTimeMillis());
            directorReady = true;
        }
        if (idleSoonOnce) { director.idleSoon (now); idleSoonOnce = false; }
        const auto before = shown;
        shown = director.tick (in);
        if (! canMove) shown.clip = -1;
        if (shown.glitch)
            {
                prevStill = before.clip < 0;
                prevFig = (! prevStill && clipImg.isValid()) ? clipImg.createCopy() : Image();
                transStart = now;
            }
        if (shotClip >= 0) { shown.clip = shotClip; shown.pos = shotPos; }
        if (shown.clip >= 0) composeClip (shown.clip, shown.pos);
    }
    const bool still = shown.clip < 0 || ! clipImg.isValid();
    /* a cut (stop, a jump, much more drums): for a quarter of a second the projection breaks up - first the old
       picture, then the new one */
    const float transP = (float) ((now - transStart) / 260.0);
    const bool trans = transP >= 0.0f && transP < 1.0f;
    const bool showPrev = trans && transP < 0.42f && (prevStill || prevFig.isValid());
    const Image& fig = showPrev ? (prevStill ? img : prevFig) : (still ? img : clipImg);
    const bool figStill = showPrev ? prevStill : still;
    /* big: the figure is wider than the inspector, her sides and (on small screens) her legs are cut off */
    const float sc = (float) getWidth() * 1.55f / ((float) img.getWidth() * 0.84f);
    const float w = img.getWidth() * sc, h = img.getHeight() * sc;
    const float breathe = 1.0f + 0.006f * std::sin (t * MathConstants<float>::twoPi / 5.5f);
    const float sway = 1.4f * std::sin (t * MathConstants<float>::twoPi / 9.0f);
    const bool glitch = now < glitchUntil;
    float alpha = (0.42f + 0.03f * std::sin (t * 1.7f)) * (theme::calm() ? 0.65f : 1.0f);
    if (glitch) alpha *= 0.55f + 0.45f * rnd.nextFloat();
    const float hover = 2.5f * std::sin (t * MathConstants<float>::twoPi / 6.5f);   /* she floats, barely */
    const float x = (getWidth() - w) * 0.5f + sway, y = 18.0f - img.getHeight() * 0.02f * sc - h * (breathe - 1.0f) + hover;
    const auto dance = danceArea (sway, hover);
    /* the still is seen whole too, exactly where she stands in the clips (the still is the clip frame's
       middle: x 78..642 of 720, y 40..1240 of 1280), so a cut between still and dance never jumps */
    auto dest = Rectangle<float> (dance.getX() + dance.getWidth() * (78.0f / 720.0f), dance.getY() + dance.getHeight() * (40.0f / 1280.0f),
                                  dance.getWidth() * (564.0f / 720.0f), dance.getHeight() * (1200.0f / 1280.0f));
    dest = dest.withSizeKeepingCentre (dest.getWidth(), dest.getHeight() * breathe).withBottom (dest.getBottom());
    juce::ignoreUnused (x, y);
    alpha *= 0.96f + 0.08f * rnd.nextFloat();   /* the projector's own tiny unrest */
    /* without a graphics card every layer of her (ghosts, bands, tears) was scaled from the big picture again, ten times
       a frame: more work than all the rest of D4WN together. Now she is scaled once and the layers are copies. */
    /* (a Mac without it draws with CoreGraphics - on the processor too, and on a Retina screen with four times the pixels:
       the pictures are made in the screen's own size there) */
    const float ps = jmax (1.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
    const bool juceDraws = dynamic_cast<LowLevelGraphicsSoftwareRenderer*> (&g.getInternalContext()) != nullptr;
    const bool software = ! light::onCard();
    auto copy = [&] (const Image& im, int x, int y) { if (ps < 1.01f) g.drawImageAt (im, x, y); else g.drawImageTransformed (im, AffineTransform::scale (1.0f / ps).translated ((float) x, (float) y)); };
    auto drawWith = [&] (const Image& fig, float layerAlpha, bool isStill)
    {
    const float alpha0 = alpha; float alpha = alpha0 * layerAlpha;
    const auto fd = isStill ? dest : dance.withHeight (dance.getHeight() * ClipPack::get().y1);
    /* the bloom: a soft halo that breathes with her (the still's; the clips carry their own glow) */
    if (isStill && glow.isValid())
    {
        g.setOpacity (alpha * (0.55f + 0.2f * std::sin (t * MathConstants<float>::twoPi / 5.5f)));
        const auto gd = dest.expanded (dest.getWidth() * 0.06f, dest.getHeight() * 0.02f);
        if (software)
        {
            const int gw = roundToInt (dance.getWidth() * (564.0f / 720.0f) * 1.12f), gh = roundToInt (dance.getHeight() * (1200.0f / 1280.0f) * 1.04f);
            if (gw > 0 && gh > 0 && (flatGlow.getWidth() != gw || flatGlow.getHeight() != gh)) flatGlow = glow.rescaled (gw, gh);   /* (soft: no need for the fine pixels) */
            g.drawImageAt (flatGlow, roundToInt (gd.getX()), roundToInt (gd.getY()));
        }
        else g.drawImage (glow, gd, RectanglePlacement::stretchToFit);
    }
    /* the projector is never steady: slow drift plus now and then a short dip, like a lamp that hiccups */
    alpha *= 0.9f + 0.1f * holoNoise (t * 0.7f, 11.0f) + 0.06f * holoNoise (t * 5.3f, 12.0f);
    {
        const float k = std::fmod (t, 2.3f) / 2.3f;
        if (holoHash (std::floor (t / 2.3f), 13.0f) > 0.8f && k < 0.06f) alpha *= 0.55f + 0.45f * (k / 0.06f);
    }
    /* the figure, moved by dx/dy: scaled here (graphics card) or copied from this frame's scaled one (software) */
    const auto flatAt = fd.getSmallestIntegerContainer().getIntersection (getLocalBounds().expanded (20));
    if (software && ! flatAt.isEmpty())
    {
        const int fw = (int) std::ceil ((float) flatAt.getWidth() * ps), fh = (int) std::ceil ((float) flatAt.getHeight() * ps);
        if (flat.getWidth() != fw || flat.getHeight() != fh) flat = juceDraws ? Image (Image::ARGB, fw, fh, true, SoftwareImageType()) : Image (Image::ARGB, fw, fh, true);
        else flat.clear (flat.getBounds());
        Graphics fg (flat);
        fg.addTransform (AffineTransform::scale (ps));
        fg.setImageResamplingQuality (Graphics::highResamplingQuality);
        drawFigure (fg, fig, fd.translated ((float) -flatAt.getX(), (float) -flatAt.getY()), t, headEnd, isStill);
    }
    auto figure = [&] (float dx, float dy)
    {
        if (software) copy (flat, flatAt.getX() + roundToInt (dx), flatAt.getY() + roundToInt (dy));
        else drawFigure (g, fig, fd.translated (dx, dy), t, headEnd, isStill);
    };
    /* ghost images that never quite line up, and drift apart now and then */
    {
        const float drift = 1.5f + 3.5f * std::pow (holoNoise (t * 0.4f, 14.0f), 3.0f);
        g.setOpacity (alpha * 0.2f);
        if (software) figure (drift, 0.0f); else g.drawImage (fig, fd.translated (drift, 0.0f), RectanglePlacement::stretchToFit);
        g.setOpacity (alpha * 0.1f);
        if (software) figure (-drift * 0.7f, 0.0f); else g.drawImage (fig, fd.translated (-drift * 0.7f, 0.5f), RectanglePlacement::stretchToFit);
    }
    g.setOpacity (alpha);
    figure (0, 0);
    /* interference: soft bands of light wander through her at their own pace, up and down, wide and thin,
       brighter and fainter - never the same twice. Each band is three stacked clips, so its edges are soft. */
    auto band = [&] (float cy, float hgt, float bright)
    {
        for (int k = 0; k < 3; ++k)
        {
            const float hh = hgt * (1.0f - 0.3f * (float) k);
            Graphics::ScopedSaveState ss (g);
            g.reduceClipRegion (Rectangle<float> (fd.getX(), cy - hh * 0.5f, fd.getWidth(), hh).toNearestInt());
            g.setOpacity (jmin (1.0f, alpha * bright * 0.45f));
            figure (0, 0);
        }
    };
    {
        const float H = fd.getHeight();
        /* a slow wide one, drifting down */
        band (fd.getY() + H * std::fmod (t * 0.045f + 0.3f, 1.25f) - H * 0.1f, H * 0.16f, 0.6f + 0.6f * holoNoise (t * 0.5f, 21.0f));
        /* a thin quick one, upward, only some of the time */
        const float u = holoNoise (t * 0.23f, 22.0f);
        if (u > 0.45f) band (fd.getBottom() - H * std::fmod (t * 0.21f, 1.2f), H * 0.025f, (u - 0.45f) * 3.0f);
        /* now and then the whole projection rescans from the feet up, fast */
        const float cyc = 23.0f, ph = std::fmod (t + 9.0f, cyc);
        if (holoHash (std::floor ((t + 9.0f) / cyc), 23.0f) > 0.35f && ph < 1.1f)
            band (fd.getBottom() - H * (ph / 1.1f), H * 0.07f, 1.6f);
    }
    /* thin tear lines: a single row of the picture flashes and shifts for a frame or two */
    for (int i = 0; i < 3; ++i)
    {
        const float slot = std::floor (t * 6.0f + (float) i * 0.37f);
        if (holoHash (slot, 31.0f + (float) i) < 0.88f) continue;
        const float ly = fd.getY() + fd.getHeight() * holoHash (slot, 41.0f + (float) i);
        Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (Rectangle<float> (fd.getX(), ly, fd.getWidth(), 1.5f + 2.0f * holoHash (slot, 51.0f)).toNearestInt());
        g.setOpacity (jmin (1.0f, alpha * 1.8f));
        figure ((holoHash (slot, 61.0f) - 0.5f) * 10.0f, 0);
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
        g.fillEllipse (fd.getX() + fd.getWidth() * px - r, fd.getY() + fd.getHeight() * py - r, r * 2, r * 2);
    }
    };
    drawWith (fig, trans ? 0.35f + 0.65f * rnd.nextFloat() : 1.0f, figStill);
    const auto fdNow = figStill ? dest : dance.withHeight (dance.getHeight() * ClipPack::get().y1);
    if (glitch)
    {
        /* a band of the projection slips sideways for a moment */
        Graphics::ScopedSaveState ss (g);
        auto band = dest.withY (dest.getY() + dest.getHeight() * glitchY).withHeight (dest.getHeight() * glitchH);
        g.reduceClipRegion (band.toNearestInt());
        g.setColour (theme::dark (0xff0d0f12));
        g.fillRect (band);
        g.setOpacity (alpha * 1.3f);
        drawFigure (g, fig, fdNow.translated (glitchDx, 0), t, headEnd, figStill);
    }
    if (trans)
    {
        /* the cut: slices of her jump sideways, the colours split (magenta one way, cyan the other), dark gaps */
        const Colour bgc = theme::dark (0xff0d0f12);
        for (int k = 0; k < 6; ++k)
        {
            const float yy = dest.getY() + dest.getHeight() * rnd.nextFloat() * 0.85f, hh = dest.getHeight() * (0.01f + 0.06f * rnd.nextFloat());
            Graphics::ScopedSaveState ss (g);
            auto band = Rectangle<float> (dest.getX() - 20, yy, dest.getWidth() + 40, hh);
            g.reduceClipRegion (band.toNearestInt());
            g.setColour (bgc); g.fillRect (band);
            g.setOpacity (jmin (1.0f, alpha * (0.8f + 0.8f * rnd.nextFloat())));
            g.drawImage (fig, fdNow.translated ((rnd.nextFloat() - 0.5f) * 34.0f, 0), RectanglePlacement::stretchToFit);
        }
        const float split = 3.0f + 5.0f * (1.0f - std::abs (transP - 0.42f) * 2.0f);
        g.setColour (Colour (0xffff3bd5).withAlpha (0.22f * alpha * 2.0f));
        g.drawImage (fig, fdNow.translated (-split, 0), RectanglePlacement::stretchToFit, true);
        g.setColour (Colour (0xff3bf5ff).withAlpha (0.22f * alpha * 2.0f));
        g.drawImage (fig, fdNow.translated (split, 0), RectanglePlacement::stretchToFit, true);
    }
    /* she melts into the panel at the top and bottom edge */
    g.setOpacity (1.0f);
    const Colour bgc = theme::dark (0xff0d0f12);
    g.setGradientFill (ColourGradient (bgc, 0, 0, bgc.withAlpha (0.0f), 0, 34, false));
    g.fillRect (0, 0, getWidth(), 34);
    const int fadeB = 30;   /* below the knees she melts into the panel */
    g.setGradientFill (ColourGradient (bgc.withAlpha (0.0f), 0, (float) (getHeight() - fadeB), bgc, 0, (float) getHeight(), false));
    g.fillRect (0, getHeight() - fadeB, getWidth(), fadeB);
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
