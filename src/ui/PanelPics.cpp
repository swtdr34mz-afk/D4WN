/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
#include "PanelPics.h"
#include "PluginPhotos.h"
#include "../RobotOn.h"
#include "../Session.h"

namespace
{
constexpr int cardW = 400, cardH = 270, kept = 16;
PanelPics* thePics = nullptr;
PanelCard* theCard = nullptr;
}

/* ============================================================================ the pictures === */
PanelPics& PanelPics::get() { if (thePics == nullptr) thePics = new PanelPics(); return *thePics; }

PanelPics::~PanelPics()
{
    signalThreadShouldExit();
    { const ScopedLock sl (lock); if (stream != nullptr) stream->cancel(); }
    notify();
    stopThread (12000);
    thePics = nullptr;
}

String& PanelPics::source() { static String s { "https://swtdr34mz-afk.github.io/hub.json" }; return s; }

File& PanelPics::folder()
{
   #if JUCE_MAC
    static File f = File::getSpecialLocation (File::userApplicationDataDirectory).getChildFile ("Application Support/D4WN/panels");
   #else
    static File f = File::getSpecialLocation (File::userApplicationDataDirectory).getChildFile ("D4WN/panels");
   #endif
    return f;
}

String PanelPics::keyOf (const String& name)
{
    auto n = name.toUpperCase();
    const std::pair<const char*, const char*> umlauts[] = { { "\xc3\x84", "AE" }, { "\xc3\x96", "OE" }, { "\xc3\x9c", "UE" }, { "\xc3\xa4", "AE" }, { "\xc3\xb6", "OE" }, { "\xc3\xbc", "UE" }, { "\xc3\x9f", "SS" } };
    for (auto& [from, to] : umlauts) n = n.replace (String::fromUTF8 (from), to);
    n = n.retainCharacters ("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 -_&");
    n = n.replaceCharacters ("-_&", "   ").trim();
    if (n.endsWith (" VST3")) n = n.dropLastCharacters (5); else if (n.endsWith (" VST")) n = n.dropLastCharacters (4);
    return n.removeCharacters (" ");
}

PanelPics::List PanelPics::parse (const String& json, const String& from)
{
    List l;
    const auto root = from.upToLastOccurrenceOf ("/", true, false);
    const auto v = JSON::parse (json);
    for (auto* part : { "plugins", "tools" })   /* the plugins first: a name both have is the plugin */
        if (auto* a = v[part].getArray())
            for (auto& p : *a)
            {
                const Entry e { File::createLegalFileName (p["id"].toString()).removeCharacters ("."), p["image"].toString() };
                if (e.id.isEmpty() || ! e.url.startsWith (root) || e.url.contains ("..")) continue;   /* only from where the list itself is */
                auto put = [&] (const String& n) { if (const auto k = keyOf (n); k.isNotEmpty()) l.emplace (k, e); };
                put (p["name"].toString()); put (p["id"].toString());
                if (auto* was = p["was"].getArray()) for (auto& w : *was) put (w.toString());   /* its old names: not everybody has updated */
            }
    return l;
}

/* <id>_<fingerprint of the address>.jpg: a new GUI is a new address, so a new file */
/* ("_3": the small pictures made up to 11.0 came out empty on Windows - they are fetched again) */
File PanelPics::fileFor (const Entry& e) { return folder().getChildFile (e.id + "_3" + String::toHexString (e.url.hashCode64()) + ".jpg"); }

bool PanelPics::fetch (const String& from, MemoryBlock& into, int most)
{
    into.reset();
    if (! from.startsWith ("http")) return File (from.upToFirstOccurrenceOf ("?", false, false)).loadFileAsData (into);
    if (! webThere()) return false;
    WebInputStream in (URL (from), false);
    in.withConnectionTimeout (8000);
    { const ScopedLock sl (lock); if (threadShouldExit()) return false; stream = &in; }
    bool ok = in.connect (nullptr) && in.getStatusCode() == 200;
    HeapBlock<char> buf (32768);
    while (ok && ! threadShouldExit())
    {
        const int n = in.read (buf, 32768);
        if (n < 0) ok = false;
        if (n <= 0) break;
        into.append (buf, (size_t) n);
        if ((int) into.getSize() > most) ok = false;
    }
    { const ScopedLock sl (lock); stream = nullptr; }
    const auto len = in.getTotalLength();
    return ok && ! threadShouldExit() && into.getSize() > 0 && (int64) into.getSize() >= len;   /* (packed on the way: more than it said) */
}

/* the list from the web, once per start (a minute's rest after a try that failed) */
bool PanelPics::readList()
{
    if (fresh || source().isEmpty()) return false;
    const auto now = Time::getMillisecondCounter();
    if (triedAt != 0 && now - triedAt < 60000) return false;
    triedAt = jmax (1u, now);
    MemoryBlock mb;
    if (! fetch (source(), mb, 8 << 20)) return false;
    auto l = parse (mb.toString(), source());
    if (l.empty()) return false;
    list = std::move (l);
    fresh = haveList = true;
    folder().createDirectory();
    folder().getChildFile ("hub.json").replaceWithData (mb.getData(), mb.getSize());
    return true;
}

bool PanelPics::load (const String& key, bool show)
{
    const auto it = list.find (key);
    if (it == list.end()) return false;
    const auto e = it->second;
    const auto f = fileFor (e);
    /* only the bytes here: an Image made on this thread lives on the graphics card on Windows (Direct2D) and reads and
       draws empty there - the frame stood with nothing in it. The message thread turns the bytes into the picture */
    MemoryBlock mb;
    const bool fresh = ! f.existsAsFile();
    if (fresh) { if (! fetch (e.url, mb, 12 << 20)) { Logger::writeToLog ("PANELS: " + e.id + " not fetched"); return false; } }
    else if (! show) return true;
    else if (! f.loadFileAsData (mb)) return false;
    shownUrl[key] = e.url;
    /* Windows (Direct2D): reading a picture's pixels gave black, so nothing here reads pixels. The file keeps the
       bytes as they came; the message thread decodes them and draws them smaller with a Graphics, as every panel does */
    MessageManager::callAsync ([key, id = e.id, mb, f, fresh, show] {
        auto img = ImageFileFormat::loadFrom (mb.getData(), mb.getSize());
        if (! img.isValid()) { Logger::writeToLog ("PANELS: " + id + " not a picture (" + String ((int) mb.getSize()) + " bytes)"); if (! fresh) f.deleteFile(); return; }   /* a broken file: fetched again next time */
        if (fresh)
        {
            Logger::writeToLog ("PANELS: " + id + " " + String (img.getWidth()) + "x" + String (img.getHeight()));
            f.getParentDirectory().createDirectory();
            if (f.replaceWithData (mb.getData(), mb.getSize()))
                for (auto& old : f.getParentDirectory().findChildFiles (File::findFiles, false, id + "_*.jpg"))
                    if (old != f) old.deleteFile();   /* the GUI before (and the empty ones up to 11.0) */
        }
        if (! show || thePics == nullptr) return;
        {   /* twice the size it is shown in */
            const double k = jmin (1.0, 2.0 * cardW / img.getWidth(), 2.0 * cardH / img.getHeight());
            if (k < 1.0)
            {
                const int w = jmax (1, roundToInt (img.getWidth() * k)), h = jmax (1, roundToInt (img.getHeight() * k));
                Image out (Image::RGB, w, h, true);
                { Graphics g (out); g.setImageResamplingQuality (Graphics::highResamplingQuality); g.drawImage (img, { 0.0f, 0.0f, (float) w, (float) h }); }
                img = out;
            }
        }
        if (! show || thePics == nullptr) return;
        auto& p = *thePics;
        p.pics[key] = img;
        p.order.removeString (key); p.order.add (key);
        while (p.order.size() > kept) { p.pics.erase (p.order[0]); p.order.remove (0); }
        if (p.onNew) p.onNew();
    });
    return true;
}

void PanelPics::run()
{
    if (! haveList)   /* as last time, so the first picture doesn't wait for the web */
    {
        list = parse (folder().getChildFile ("hub.json").loadFileAsString(), source());
        haveList = ! list.empty();
    }
    while (! threadShouldExit())
    {
        String key; bool show = false;
        {
            const ScopedLock sl (lock);
            if (! wanted.isEmpty()) { key = wanted[0]; wanted.remove (0); show = true; }
        }
        if (show)
        {
            if (! load (key, true) && readList()) load (key, true);
            continue;
        }
        if (readList())   /* nobody waits: is there a newer picture of what was shown? */
        {
            const auto was = shownUrl;
            for (auto& [k, url] : was) if (auto it = list.find (k); it != list.end() && it->second.url != url) load (k, true);
            continue;
        }
        { const ScopedLock sl (lock); if (! later.isEmpty()) { key = later[0]; later.remove (0); } }
        if (key.isNotEmpty()) { if (fresh) load (key, false); continue; }
        wait (-1);
    }
}

void PanelPics::ahead (const StringArray& names)
{
    if (robotOn() || source().isEmpty()) return;
    { const ScopedLock sl (lock); for (auto& n : names) if (const auto k = keyOf (n); k.isNotEmpty()) later.addIfNotAlreadyThere (k); }
    startThread (Priority::low);
    notify();
}

void PanelPics::own (const String& name, std::function<Image()> draw)
{
    const auto k = keyOf (name);
    pics.erase (k); order.removeString (k);
    if (draw) owns[k] = std::move (draw); else owns.erase (k);
}

Image PanelPics::of (const String& name)
{
    if (PluginPhotos::isKey (name)) return PluginPhotos::get().of (name);
    const auto k = keyOf (name);
    if (auto it = owns.find (k); it != owns.end())
    {
        if (auto p = pics.find (k); p != pics.end()) return p->second;
        return pics[k] = it->second();
    }
    if (k.isEmpty() || robotOn() || source().isEmpty()) return {};
    if (auto it = pics.find (k); it != pics.end()) { order.removeString (k); order.add (k); return it->second; }
    { const ScopedLock sl (lock); wanted.removeString (k); wanted.insert (0, k); while (wanted.size() > 4) wanted.remove (wanted.size() - 1); }
    startThread (Priority::low);
    notify();
    return {};
}

/* ============================================================================ the window === */
PanelCard& PanelCard::get() { if (theCard == nullptr) theCard = new PanelCard(); return *theCard; }
bool PanelCard::covers (Rectangle<int> r) { return theCard != nullptr && theCard->isVisible() && theCard->getScreenBounds().intersects (r); }
void PanelCard::gone (Component& by) { if (theCard != nullptr) theCard->leave (by); }

PanelCard::PanelCard()
{
    setInterceptsMouseClicks (false, false);
    setWantsKeyboardFocus (false);
    setAccessible (false);
    setAlwaysOnTop (true);
    setOpaque (true);   /* without it this window stayed empty on Windows up to 11.3: its frame was on the screen, the picture was not (JUCE + Direct2D; measured, see HANDOFF) */
    PanelPics::get().onNew = [] { if (theCard != nullptr && theCard->owner != nullptr) theCard->startTimer (1); };
    PluginPhotos::get().onNew = PanelPics::get().onNew;
}

PanelCard::~PanelCard() { if (thePics != nullptr) thePics->onNew = nullptr; theCard = nullptr; }

void PanelCard::over (const String& plugin, Component& by, Rectangle<int> beside, int row, int waitMs)
{
    const auto now = Time::getMillisecondCounter();
    if (owner == &by && name == plugin) return;
    const bool open = isVisible() || (leftAt != 0 && now - leftAt < 300);   /* from one to the next: at once */
    name = plugin; owner = &by; next = beside; rowY = row;
    due = now + (uint32) (open ? 30 : waitMs);
    PanelPics::get().of (plugin);   /* it can be on its way already */
    startTimer (open ? 30 : waitMs);
}

void PanelCard::leave (Component& by)
{
    if (owner != &by) return;
    owner = nullptr;
    leftAt = jmax (1u, Time::getMillisecondCounter());
    startTimer (60);   /* the next one may be lit in a moment: no flicker */
}

void PanelCard::timerCallback()
{
    stopTimer();
    if (owner == nullptr || ! owner->isShowing()) { setVisible (false); if (isOnDesktop()) removeFromDesktop(); pic = {}; return; }
    if (const auto now = Time::getMillisecondCounter(); now < due) { startTimer ((int) (due - now) + 1); return; }
    show();
    startTimer (500);   /* its owner went without a word: so does it */
}

void PanelCard::show()
{
    const auto img = PanelPics::get().of (name);
    if (! img.isValid()) { setVisible (false); return; }
    const double k = jmin ((double) cardW / img.getWidth(), (double) cardH / img.getHeight());
    const int w = roundToInt (img.getWidth() * k) + 8, h = roundToInt (img.getHeight() * k) + 8;
    const auto* d = Desktop::getInstance().getDisplays().getDisplayForRect (next);
    if (d == nullptr) return;
    const auto r = place (next, d->userBounds.toNearestIntEdges(), w, h, rowY);
    if (r.isEmpty()) { setVisible (false); return; }
    const bool same = pic == img && getBounds() == r && isVisible();
    pic = img; shown = name;
    if (same) return;
    setBounds (r);
    if (! isOnDesktop()) addToDesktop (ComponentPeer::windowIsTemporary | ComponentPeer::windowIgnoresMouseClicks | ComponentPeer::windowIgnoresKeyPresses);
    setVisible (true);
    repaint();
}

/* right of it, else left of it, as high as the row. No room on either side: nowhere */
Rectangle<int> PanelCard::place (Rectangle<int> b, Rectangle<int> screen, int w, int h, int rowY)
{
    const int gap = 8, y = jlimit (screen.getY() + 4, jmax (screen.getY() + 4, screen.getBottom() - h - 4), rowY - h / 2);
    if (b.getRight() + gap + w <= screen.getRight()) return { b.getRight() + gap, y, w, h };
    if (b.getX() - gap - w >= screen.getX()) return { b.getX() - gap - w, y, w, h };
    return {};
}

void PanelCard::paint (Graphics& g)
{
    g.fillAll (Colour (0xff08090b));
    if (! pic.isValid()) return;
    g.setImageResamplingQuality (Graphics::highResamplingQuality);
    g.drawImage (pic, getLocalBounds().reduced (4).toFloat(), RectanglePlacement::centred);
    g.setColour (theme::GLOW.withAlpha (0.35f));
    g.drawRect (getLocalBounds(), 1);
}

/* ============================================================================ a menu's item === */
namespace
{
struct PluginItem : PopupMenu::CustomComponent
{
    PluginItem (String n, String of) : text (std::move (n)), picture (std::move (of)) {}
    ~PluginItem() override { PanelCard::gone (*this); }
    void getIdealSize (int& w, int& h) override { getLookAndFeel().getIdealPopupMenuItemSize (text, false, 0, w, h); }
    void paint (Graphics& g) override
    {
        const bool lit = isItemHighlighted();
        getLookAndFeel().drawPopupMenuItem (g, getLocalBounds(), false, true, lit, false, false, text, {}, nullptr, nullptr);
        if (lit == was) return;
        was = lit;
        if (lit) { if (auto* top = getTopLevelComponent()) PanelCard::get().over (picture, *this, top->getScreenBounds(), getScreenBounds().getCentreY(), 140); }
        else PanelCard::gone (*this);
    }
    String text, picture; bool was = false;
};
}

bool hasPanelPic (const PluginDescription& d) { return Session::isSwtd (d) && d.pluginFormatName != "D4WN"; }

void addPictureItem (PopupMenu& m, const String& text, const String& pictureOf, std::function<void()> action)
{
    PopupMenu::Item it (text);
    it.action = std::move (action);
    it.customComponent = new PluginItem (text, pictureOf);
    m.addItem (std::move (it));
}

String pictureOf (const PluginDescription& d) { return hasPanelPic (d) ? d.name : PluginPhotos::keyOf (d); }

void addPluginItem (PopupMenu& m, const PluginDescription& d, std::function<void()> action, const String& text)
{
    const auto& t = text.isEmpty() ? d.name : text;
    if (const auto p = pictureOf (d); p.isNotEmpty()) addPictureItem (m, t, p, std::move (action));
    else m.addItem (t, std::move (action));
}
