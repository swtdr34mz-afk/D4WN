/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
#include "PluginPhotos.h"
#include "PanelPics.h"
#include "../RobotOn.h"
#include "../Session.h"

#if JUCE_WINDOWS
void grabDiag (void*, int);
#endif
namespace
{
constexpr int photoW = 800, photoH = 540, kept = 16, looks = 10;      /* twice the size of the card */
PluginPhotos* thePhotos = nullptr;

/* the plugin's own window inside its editor */
void* nativeOf (Component& c)
{
   #if JUCE_WINDOWS
    if (auto* w = dynamic_cast<HWNDComponent*> (&c)) return w->getHWND();
   #elif JUCE_MAC
    if (auto* w = dynamic_cast<NSViewComponent*> (&c)) return w->getView();
   #elif JUCE_LINUX
    if (auto* w = dynamic_cast<XEmbedComponent*> (&c)) return (void*) w->getHostWindowID();
   #endif
    for (auto* k : c.getChildren()) if (auto* w = nativeOf (*k)) return w;
    return nullptr;
}
}

PluginPhotos& PluginPhotos::get() { if (thePhotos == nullptr) thePhotos = new PluginPhotos(); return *thePhotos; }
PluginPhotos::~PluginPhotos() { stopTimer(); writer.removeAllJobs (false, 4000); thePhotos = nullptr; }
bool& PluginPhotos::on() { static bool b = true; return b; }
File& PluginPhotos::folder() { static File f = PanelPics::folder().getSiblingFile ("photos"); return f; }

String PluginPhotos::keyOf (const PluginDescription& d)
{
    if (Session::isSwtd (d) || ! (d.pluginFormatName == "VST3" || d.pluginFormatName == "AudioUnit" || d.pluginFormatName == "LV2")) return {};
    const auto k = "photo:" + d.manufacturerName + "|" + d.name;
    get().files[k] = d.fileOrIdentifier;
    return k;
}

File PluginPhotos::fileFor (const String& key)
{
    return folder().getChildFile (File::createLegalFileName (key.fromLastOccurrenceOf ("|", false, false)).removeCharacters (".").substring (0, 60) + "_" + String::toHexString (key.hashCode64()) + ".jpg");
}

/* <class id>_snapshot.png, <class id>_snapshot_2.0x.png. A bundle with several plugins: the names don't say which is which, so none */
File PluginPhotos::shipped (const String& plugin)
{
    if (! File::isAbsolutePath (plugin) || ! plugin.containsIgnoreCase (".vst3")) return {};
    auto b = File (plugin);
    for (int i = 0; i < 4 && ! b.hasFileExtension ("vst3"); ++i) b = b.getParentDirectory();
    if (b.getParentDirectory().getParentDirectory().getFileName() == "Contents") b = b.getParentDirectory().getParentDirectory().getParentDirectory();      /* (Windows: the file inside is a .vst3 too) */
    const auto dir = b.getChildFile ("Contents/Resources/Snapshots");
    if (! dir.isDirectory()) return {};
    File best; String id; double most = 0;
    for (auto& f : dir.findChildFiles (File::findFiles, false, "*.png"))
    {
        const auto n = f.getFileNameWithoutExtension();
        if (! n.containsIgnoreCase ("_snapshot")) continue;
        const auto cid = n.upToFirstOccurrenceOf ("_", false, false).toUpperCase();
        if (id.isNotEmpty() && cid != id) return {};
        id = cid;
        const auto x = n.fromLastOccurrenceOf ("_snapshot", false, true).removeCharacters ("_x").getDoubleValue();
        if (const double s = x > 0 ? x : 1.0; s > most) { most = s; best = f; }
    }
    return best;
}

Image PluginPhotos::of (const String& key)
{
    if (! on() || robotOn()) return {};
    if (auto it = pics.find (key); it != pics.end()) { order.removeString (key); order.add (key); return it->second; }
    Image img;
    if (const auto f = fileFor (key); f.existsAsFile())
    {
        img = ImageFileFormat::loadFrom (f);
        if (! img.isValid()) f.deleteFile();     /* broken: taken again next time */
    }
    if (! img.isValid())
        if (const auto f = shipped (files[key]); f.existsAsFile() && f.getSize() < (12 << 20)) img = ImageFileFormat::loadFrom (f);
    if (img.isValid())
        if (const double k = jmin ((double) photoW / img.getWidth(), (double) photoH / img.getHeight()); k < 1.0)
        {
            const int w = jmax (1, roundToInt (img.getWidth() * k)), h = jmax (1, roundToInt (img.getHeight() * k));
            Image out (Image::RGB, w, h, true);
            { Graphics g (out); g.setImageResamplingQuality (Graphics::highResamplingQuality); g.drawImage (img, { 0.0f, 0.0f, (float) w, (float) h }); }
            img = out;
        }
    pics[key] = img; order.add (key);        /* (no picture is remembered too: the disk is asked once) */
    while (order.size() > kept) { pics.erase (order[0]); order.remove (0); }
    return img;
}

bool PluginPhotos::look (AudioProcessorEditor& e, photo::Shot& small)
{
    if (! e.isShowing()) return false;
    if (PanelCard::covers (e.getScreenBounds())) return false;      /* our own card lies on it */
    auto* w = nativeOf (e);
    photo::Shot s;
    if (w == nullptr) return true;      /* (no window of its own: knobs in a list, made by JUCE) */
    if (! grabPanel (w, s)) return false;
    small = photo::shrink (s, photoW, photoH);
    return true;
}

void PluginPhotos::want (Open& o, int ms)
{
    o.waits = true; o.tries = 0; o.last = {}; o.took = 0;
    o.due = Time::getMillisecondCounter() + (uint32) ms;
    startTimer (100);
}

void PluginPhotos::opened (const PluginDescription& d, AudioProcessorEditor& e)
{
    if (! on() || robotOn()) return;
    const auto key = keyOf (d);
    if (key.isEmpty()) return;
    open.erase (std::remove_if (open.begin(), open.end(), [&] (const Open& o) { return o.editor == nullptr || o.editor == &e; }), open.end());
    open.push_back ({ key, &e });
    const auto f = fileFor (key);
    const File plugin = File::isAbsolutePath (d.fileOrIdentifier) ? File (d.fileOrIdentifier) : File();
    const bool have = f.existsAsFile() ? ! (plugin.exists() && plugin.getLastModificationTime() > f.getLastModificationTime())      /* an update: maybe a new GUI */
                                       : shipped (d.fileOrIdentifier).existsAsFile();
    if (! have || anew.contains (key)) want (open.back(), 1200);
}

bool PluginPhotos::again (const PluginDescription& d)
{
    const auto key = keyOf (d);
    if (key.isEmpty()) return false;
    anew.addIfNotAlreadyThere (key);
    for (auto& o : open) if (o.key == key && o.editor != nullptr && o.editor->isShowing()) { want (o, 500); return true; }     /* (the menu closes first) */
    return false;
}

void PluginPhotos::timerCallback()
{
    const auto now = Time::getMillisecondCounter();
    open.erase (std::remove_if (open.begin(), open.end(), [] (const Open& o) { return o.editor == nullptr; }), open.end());
    bool more = false;
    for (auto& o : open)
    {
        if (! o.waits) continue;
        if ((int32) (now - o.due) < 0) { more = true; continue; }
        photo::Shot s;
        const auto t0 = Time::getMillisecondCounterHiRes();
        const bool seen = look (*o.editor, s);
        o.took = jmax (o.took, Time::getMillisecondCounterHiRes() - t0);
        o.w = s.w; o.h = s.h;
        if (! seen) { o.due = now + 1000; more = true; continue; }
        if (! photo::empty (s))
        {
            const bool still = photo::alike (o.last, s);
            o.last = std::move (s);
            if (still) { keep (o); continue; }
        }
       #if JUCE_WINDOWS
        { static int nr = 0; if (o.tries == 4) grabDiag (nativeOf (*o.editor), ++nr); }
       #endif
        if (++o.tries >= looks)      /* it never stands still: the last look. Always empty: none, and it is tried when it opens next */
        {
            if (o.last.ok()) keep (o); else { o.waits = false; Logger::writeToLog ("PHOTO: " + o.key.substring (6) + ": nothing to see (" + (o.w > 0 ? String (o.w) + "x" + String (o.h) + ", one colour)" : String ("no window of its own)"))); }
            continue;
        }
        o.due = Time::getMillisecondCounter() + 800;
        more = true;
    }
    if (! more) stopTimer();
}

void PluginPhotos::keep (Open& o)
{
    const auto& s = o.last;
    Image img (Image::RGB, s.w, s.h, false, SoftwareImageType());
    {
        Image::BitmapData b (img, Image::BitmapData::writeOnly);
        for (int y = 0; y < s.h; ++y)
            for (int x = 0; x < s.w; ++x) b.setPixelColour (x, y, Colour (s.px[(size_t) y * (size_t) s.w + (size_t) x]));
    }
    Logger::writeToLog ("PHOTO: " + o.key.substring (6) + " " + String (s.w) + "x" + String (s.h) + ", " + String (o.took, 1) + " ms a look");
    pics[o.key] = img; order.removeString (o.key); order.add (o.key);
    anew.removeString (o.key);
    writer.addJob ([img, f = fileFor (o.key)] {        /* beside the song: packing it takes a moment */
        MemoryOutputStream m; JPEGImageFormat j; j.setQuality (0.88f);
        f.getParentDirectory().createDirectory();
        if (j.writeImageToStream (img, m)) f.replaceWithData (m.getData(), m.getDataSize());
    });
    o.waits = false; o.last = {};
    if (onNew) onNew();
}
