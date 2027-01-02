/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* self-test `photos` [plugins=/folder with vst3s] [blank=NAME,NAME]: the photos of somebody else's plugins (ui/PluginPhotos.h). With real ones their panels
 * are opened on the screen, D4WN has to take its photo by itself, and it lands in photos/ in the folder it was started from */
#pragma once
#include "Session.h"
#include "ui/Views.h"
#include "ui/InstrumentIcons.h"

#if JUCE_MAC && JUCE_MODULE_AVAILABLE_juce_opengl
/* a panel that draws on the graphics card, four fields in four colours: as most big makers' do on a Mac, where the view itself stays empty (MacGrab.mm) */
struct CardPanel : Component, private OpenGLRenderer
{
    CardPanel() { setOpaque (true); setSize (400, 260); gl.setRenderer (this); gl.setContinuousRepainting (true); gl.attachTo (*this); }
    ~CardPanel() override { gl.detach(); }
    void paint (Graphics&) override {}
    void newOpenGLContextCreated() override {}
    void openGLContextClosing() override {}
    void renderOpenGL() override
    {
        using namespace ::juce::gl;
        const double k = gl.getRenderingScale(); const int w = roundToInt (200 * k), h = roundToInt (130 * k); const float c[4][3] = { { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 }, { 1, 1, 0 } };
        glEnable (GL_SCISSOR_TEST);
        for (int i = 0; i < 4; ++i) { glScissor (i % 2 * w, i / 2 * h, w, h); glClearColor (c[i][0], c[i][1], c[i][2], 1); glClear (GL_COLOR_BUFFER_BIT); }
        glDisable (GL_SCISSOR_TEST); ++frames;
    }
    OpenGLContext gl; std::atomic<int> frames { 0 };
};
#endif

struct PhotosTest
{
static int run (MainView& v, const StringArray& args)
{
    auto& se = v.session; int fails = 0;
    auto ok = [&] (bool good, const String& w) { std::printf ("photos: %s %s\n", good ? "ok  " : "FAIL", w.toRawUTF8()); if (! good) ++fails; return good; };
    auto wait = [] (int ms) { MessageManager::getInstance()->runDispatchLoopUntil (ms); };
    const auto dir = File::getSpecialLocation (File::tempDirectory).getChildFile ("d4wn-photos-" + String (Random::getSystemRandom().nextInt (1000000)));
    dir.createDirectory();
    PluginPhotos::folder() = dir.getChildFile ("kept"); PluginPhotos::on() = true;

    /* the maker's own picture in the bundle */
    auto desc = [&] (const String& name, const String& maker, const String& file, const String& format = "VST3") {
        PluginDescription d; d.name = d.descriptiveName = name; d.manufacturerName = maker; d.category = "Instrument|Synth"; d.isInstrument = true; d.pluginFormatName = format; d.fileOrIdentifier = file; return d; };
    auto png = [&] (const String& bundle, const String& name, int w, Colour c) {
        const auto f = dir.getChildFile (bundle + ".vst3/Contents/Resources/Snapshots/" + name); f.getParentDirectory().createDirectory();
        Image i (Image::RGB, w, w / 2, true, SoftwareImageType()); { Graphics g (i); g.fillAll (c); }
        FileOutputStream o (f); PNGImageFormat().writeImageToStream (i, o); };
    const String a ("84E8DE5F92554F5396FAE4133C935A18"), b ("41347FD6FED64094AFBB12B7DBA1D441");
    png ("One", a + "_snapshot.png", 300, Colours::red); png ("One", a + "_snapshot_2.0x.png", 600, Colours::lime);
    png ("Two", a + "_snapshot.png", 300, Colours::red); png ("Two", b + "_snapshot.png", 300, Colours::blue);
    const auto one = desc ("One", "Else", dir.getChildFile ("One.vst3").getFullPathName()), two = desc ("Two", "Else", dir.getChildFile ("Two.vst3").getFullPathName());
    const auto inner = dir.getChildFile ("One.vst3/Contents/x86_64-win/One.vst3").getFullPathName(), so = dir.getChildFile ("One.vst3/Contents/x86_64-linux/One.so").getFullPathName();
    ok (PluginPhotos::shipped (one.fileOrIdentifier).getFileName() == a + "_snapshot_2.0x.png" && PluginPhotos::shipped (inner) == PluginPhotos::shipped (one.fileOrIdentifier) && PluginPhotos::shipped (so) == PluginPhotos::shipped (one.fileOrIdentifier), "the maker's picture, the bigger one, by any way to the plugin");
    ok (PluginPhotos::shipped (two.fileOrIdentifier) == File() && PluginPhotos::shipped (dir.getChildFile ("None.vst3").getFullPathName()) == File() && PluginPhotos::shipped ("AudioUnit:Synths/aumu") == File(), "two plugins in one file, none, an AU: no guess");
    ok (PluginPhotos::get().of (pictureOf (one)).getWidth() == 600 && ! PluginPhotos::get().of (pictureOf (two)).isValid(), "it is shown, and none is none");
    ok (pictureOf (desc ("PROBLEM 6", "swtdr34mz", "x")) == "PROBLEM 6" && pictureOf (Session::noteFxDesc (0)).isEmpty() && pictureOf (Session::externalDesc (Session::anyExternal)).isEmpty()
        && pictureOf (one) != pictureOf (desc ("One", "Another", one.fileOrIdentifier)), "ours keep theirs, D4WN's own have none, two makers are two");
    ok (! PluginPhotos::get().again (two), "a new picture of a closed one waits for it");

    /* real ones */
    std::function<void (Component&)> ownWindow = [&] (Component& c) {
        if (auto* dock = dynamic_cast<DockedPlugin*> (&c); dock != nullptr && dock->isShowing())
            for (auto* k : dock->getChildren()) if (auto* b = dynamic_cast<CapButton*> (k); b != nullptr && b->isVisible() && b->text == "OWN WINDOW") { auto f = b->onClick; f(); return; }
        for (int i = c.getNumChildComponents(); --i >= 0;) ownWindow (*c.getChildComponent (i)); };
    Array<File> found; StringArray blank;      /* blank=A,B: these show nothing on this machine (no OpenGL), so no photo may come of it */
    for (auto& x : args) if (x.startsWith ("blank=")) blank = StringArray::fromTokens (x.substring (6), ",", {});
    for (auto& x : args) if (x.startsWith ("plugins=")) found = File::getCurrentWorkingDirectory().getChildFile (x.substring (8)).findChildFiles (File::findFilesAndDirectories, false, "*.vst3");
    Array<PluginDescription> all;
    for (auto& f : found) { const auto l = se.scanPluginFiles ({ f }); if (ok (! l.isEmpty(), f.getFileName() + " is a plugin")) all.add (l[0]); }
   #if JUCE_MAC && JUCE_MODULE_AVAILABLE_juce_opengl
    if (! found.isEmpty())
    {
        CardPanel panel; panel.setTopLeftPosition (80, 80); panel.addToDesktop (ComponentPeer::windowHasTitleBar); panel.setVisible (true); panel.toFront (true);
        for (int i = 0; i < 50 && panel.frames < 5; ++i) wait (100);
        wait (500); photo::Shot s; const bool got = grabPanel (panel.getWindowHandle(), s) && ! photo::empty (s);
        auto at = [&] (double x, double y) { return ! s.ok() ? String ("-") : Colour (s.px[(size_t) (y * s.h) * (size_t) s.w + (size_t) (x * s.w)]).toDisplayString (false); };
        const String seen = String (s.w) + " x " + String (s.h) + ": " + at (0.25, 0.25) + " " + at (0.75, 0.25) + " / " + at (0.25, 0.75) + " " + at (0.75, 0.75);
        if (panel.frames > 0) ok (got && at (0.25, 0.25) != at (0.75, 0.25) && at (0.25, 0.25) != at (0.25, 0.75), "a panel on the graphics card: its photo (" + seen + ")"); else std::printf ("photos: this Mac draws no OpenGL, not tried\n");
    }
   #endif
   #if JUCE_MAC
    /* Audio Units (a user's report: no photo of them). Apple's own are on every Mac */
    if (! found.isEmpty())
        for (auto* id : { "AudioUnit:Synths/aumu,dls ,appl", "AudioUnit:Effects/aufx,nbeq,appl" })
            for (auto* fm : se.engine.getPluginManager().pluginFormatManager.getFormats())
                if (fm->getName() == "AudioUnit") { OwnedArray<PluginDescription> got; se.engine.getPluginManager().knownPluginList.scanAndAddFile (id, true, got, *fm); if (ok (! got.isEmpty(), String (id) + " is an Audio Unit")) all.add (*got[0]); }
   #endif
    if (! all.isEmpty())
    {
        const auto out = File::getCurrentWorkingDirectory().getChildFile ("photos"); out.createDirectory();
        if (const auto* d = Desktop::getInstance().getDisplays().getPrimaryDisplay()) v.setBounds (v.getLocalBounds().getIntersection (d->userBounds.toNearestIntEdges().withPosition (0, 0)));      /* on the screen as a whole */
        std::printf ("photos: the window is %d x %d\n", v.getWidth(), v.getHeight());
        v.setOpaque (true);      /* as in its real window: Windows shows no Direct2D panel inside a see-through one */
        v.addToDesktop (0); v.setVisible (true); v.toFront (true); v.setView (1); wait (400);
        auto* base = se.addTrack (nullptr);
        for (const auto& d : all)
        {
            const File f (File::isAbsolutePath (d.fileOrIdentifier) ? File (d.fileOrIdentifier) : File()); te::Plugin* p = nullptr;
            if (d.isInstrument) { if (auto* t = se.addTrack (&d)) { se.selectTrack (t); p = instrumentOf (*t); } }
            else { se.selectTrack (base); se.addEffect (*base, d); for (auto* q : base->pluginList) if (auto* x = dynamic_cast<te::ExternalPlugin*> (q)) if (x->desc.name == d.name) p = x; }
            if (! ok (p != nullptr, d.name + " is in the song")) continue;
            const auto key = pictureOf (d); PluginPhotos::get().of (key);
            if (! v.floats.isEmpty()) { v.floats.clear(); wait (300); }      /* the one before has a window of its own, and that stays in front */
            const auto t0 = Time::getMillisecondCounter();
            openPluginWindow (*p); wait (900);
            ownWindow (v); wait (300);      /* it does not fit into the zone: as somebody would */
            auto have = [&] { return PluginPhotos::get().of (key).isValid(); };
            for (int i = 0; i < 160 && ! have(); ++i) wait (100);
            if (blank.contains (f.getFileNameWithoutExtension())) { ok (! have(), d.name + ": it shows nothing here, so no photo"); if (p->windowState != nullptr) p->windowState->closeWindowExplicitly(); continue; }
            if (! ok (have(), d.name + ": its photo after " + String (Time::getMillisecondCounter() - t0) + " ms")) continue;
            wait (400);
            const auto kept = PluginPhotos::folder().findChildFiles (File::findFiles, false, File::createLegalFileName (d.name) + "_*.jpg");
            ok (kept.size() == 1 && ImageFileFormat::loadFrom (kept[0]).isValid(), d.name + ": kept, " + (kept.isEmpty() ? String() : String (kept[0].getSize() / 1024) + " kB"));
            if (! kept.isEmpty()) kept[0].copyFileTo (out.getChildFile (kept[0].getFileName()));
            ok (PluginPhotos::get().again (d), d.name + ": a new one while its panel is open"); wait (4000);
            ok (have(), d.name + ": still there");
            auto& c = PanelCard::get(); c.over (key, v, { 0, 0, 20, 20 }, 300, 10); wait (600);
            ok (c.showing() == key, d.name + ": the card shows it"); c.leave (v); wait (300);
            if (d.isInstrument)      /* and the shelf, with the mouse on its icon */
            {
                auto& z = v.track.zone; z.showTab (z.tabs.indexOf (icons::shelfOf (d))); wait (200);
                for (auto& pl : z.placed) if (z.items[pl.item].name == d.name)
                {
                    const auto at = pl.r.getCentre(); const auto now = Time::getCurrentTime();
                    z.mouseMove (MouseEvent (Desktop::getInstance().getMainMouseSource(), at, {}, 0, 0, 0, 0, 0, &z, &z, now, at, now, 0, false)); wait (1100);
                    ok (c.showing() == key, d.name + ": beside the shelf, its icon stays an icon"); wait (900); break;
                }
                z.mouseExit (MouseEvent (Desktop::getInstance().getMainMouseSource(), {}, {}, 0, 0, 0, 0, 0, &z, &z, Time::getCurrentTime(), {}, Time::getCurrentTime(), 0, false)); wait (300);
            }
        }
        v.removeFromDesktop();
    }
    PluginPhotos::on() = false; delete &PluginPhotos::get(); dir.deleteRecursively();
    return fails;
}
};

inline int photosTest (MainView& v, const StringArray& args) { return PhotosTest::run (v, args); }
