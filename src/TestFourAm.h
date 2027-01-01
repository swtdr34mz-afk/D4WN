/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* self-test `fouramtest`: a new 4AM plays today's sound, one from an older song the first one, NEW SOUND changes it over and undo
 * brings it back; presets of both; LEARN on a macro goes for every 4AM; both pages of the panel, drawn (4am-*.png) */
#pragma once
#include "Session.h"
#include "ui/FourAmView.h"

inline int fourAmTest (MainView& v)
{
    auto& se = v.session;
    int fails = 0;
    auto ok = [&] (bool good, const String& what) { if (! good) { ++fails; std::printf ("4am: FAILED %s\n", what.toRawUTF8()); } };
    auto wait = [] (int ms) { MessageManager::getInstance()->runDispatchLoopUntil (ms); };
    auto of = [] (te::AudioTrack& t) { FourAmPlugin* f = nullptr; for (auto* p : t.pluginList.getPlugins()) if (f == nullptr) f = dynamic_cast<FourAmPlugin*> (p); return f; };
    se.newSong(); se.setupSong (Session::synths, Session::Mode::pro); wait (300);
    auto* ta = se.addTrack (nullptr); auto* tb = se.addTrack (nullptr); wait (100);
    FourAmPlugin::Ptr a = of (*ta), b = of (*tb);
    if (a == nullptr || b == nullptr) { ok (false, "two tracks with a 4AM"); return fails; }
    auto* fa = dynamic_cast<FourAmPlugin*> (a.get()); auto* fb = dynamic_cast<FourAmPlugin*> (b.get());
    auto val = [] (FourAmPlugin* f, int k) { return f->params[k]->getCurrentValue(); };
    ok (! fa->isFirst(), "a new 4AM has today's sound");

    /* as an older song has it: no "sound" in its state */
    auto make = [&] (std::function<void (ValueTree&)> f) {
        ValueTree t ("PLUGIN"); t.setProperty ("type", FourAmPlugin::xmlTypeName, nullptr); f (t);
        return te::Plugin::Ptr (se.edit->getPluginCache().getOrCreatePluginFor (t)); };
    auto oldOne = make ([] (ValueTree& t) { t.setProperty ("id", "987654", nullptr); t.setProperty ("cutoff", 0.3f, nullptr); });
    auto* fo = dynamic_cast<FourAmPlugin*> (oldOne.get());
    ok (fo != nullptr && fo->isFirst(), "a 4AM from an older song plays the first one");
    auto plain = make ([] (ValueTree& t) { t.setProperty ("id", "987655", nullptr); });
    ok (dynamic_cast<FourAmPlugin*> (plain.get()) != nullptr && dynamic_cast<FourAmPlugin*> (plain.get())->isFirst(), "... one nobody ever turned a knob on, too");
    auto copy = make ([&] (ValueTree& t) { auto c = fa->state.createCopy(); c.setProperty ("id", "987656", nullptr); t = c; });
    ok (dynamic_cast<FourAmPlugin*> (copy.get()) != nullptr && ! dynamic_cast<FourAmPlugin*> (copy.get())->isFirst(), "a saved new one stays new");

    /* presets: every factory sound is today's; a file of the first 4AM brings the first one back; a file made now keeps all */
    for (int i = 0; i < (int) FourAmPlugin::factory().size(); ++i) { fa->loadFactory (i); ok (! fa->isFirst() && std::abs (val (fa, fouram::BREAK) - fa->macroHome (fouram::BREAK)) < 1e-4f, "factory sound " + String (i)); }
    const auto box = File::getSpecialLocation (File::tempDirectory).getChildFile ("d4wn-4am"); box.createDirectory();
    fa->params[fouram::WARP]->setParameter (0.37f, sendNotification);
    const auto now = box.getChildFile ("now.4am"), was = box.getChildFile ("was.4am"); now.replaceWithText (fa->presetText()); was.replaceWithText ("<FOURAM cutoff=\"0.4\" oscA=\"2\" shape=\"0.9\" detune=\"0.5\"/>");
    fb->loadUser (now); ok (! fb->isFirst() && std::abs (val (fb, fouram::WARP) - 0.37f) < 1e-3f && fb->map().text() == fa->map().text(), "a preset keeps its knobs and its macros");
    fb->loadUser (was); ok (fb->isFirst() && std::abs (val (fb, fouram::CUTOFF) - 0.4f) < 1e-3f, "a preset of the first 4AM plays the first 4AM");
    fb->renew(); wait (50); ok (! fb->isFirst() && std::abs (val (fb, fouram::SHAPEB) - 0.9f) < 1e-3f && std::abs (val (fb, fouram::WARP) - 0.4f) < 1e-3f, "NEW SOUND takes the knobs along");
    se.edit->getUndoManager().undo(); wait (50); ok (fb->isFirst(), "undo brings the first one back");

    /* pictures: both pages, the first 4AM's, small and large; and how long one takes */
    auto shot = [&] (FourAmPlugin& f, int page, int w, const String& name) {
        FourAmView view (f, &se); view.setSize (w, w * 2 / 5); view.showPage (page); view.demo (1.3f, 0.5f);
        Image img (Image::RGB, view.getWidth(), view.getHeight(), true); Graphics g (img); view.paint (g);
        const double t0 = Time::getMillisecondCounterHiRes(); for (int i = 0; i < 20; ++i) { view.demo (1.3f + (float) i * 0.03f, 0.5f); view.paint (g); }
        std::printf ("4am: page %d at %d: %.1f ms a picture while it moves\n", page, w, (Time::getMillisecondCounterHiRes() - t0) / 20.0);
        FileOutputStream os (File::getCurrentWorkingDirectory().getChildFile (name)); os.setPosition (0); os.truncate(); PNGImageFormat().writeImageToStream (img, os);
        const auto two = view.twoInOnePlace(); ok (two.isEmpty(), "two knobs in one place: " + two); };
    fa->loadFactory (1);
    shot (*fa, 0, 1600, "4am-macros.png");
    { fa->loadFactory (7); const float at[] = { 0.85f, 0.9f, 0.9f, 0.85f, 0.9f, 0.8f }; for (int k = 0; k < 6; ++k) fa->params[k]->setParameter (at[k], sendNotification); shot (*fa, 0, 1600, "4am-turned.png"); fa->loadFactory (1); } shot (*fa, 1, 1600, "4am-sound.png"); shot (*fb, 0, 1600, "4am-first.png"); shot (*fa, 0, 1000, "4am-small.png");

    /* a screen with two pixels a point (Retina): as sharp as the panel drawn twice as large (#545) */
    {
        auto fine = [] (const Image& im) {
            const Image::BitmapData d (im, Image::BitmapData::readOnly); int64 sum = 0;
            for (int y = 0; y < d.height; ++y) for (int x = 0; x + 1 < d.width; x += 2) sum += std::abs ((int) d.getPixelColour (x, y).getGreen() - (int) d.getPixelColour (x + 1, y).getGreen());
            return (double) sum / jmax (1, d.width * d.height); };
        auto both = [&] (Component& c, int w, const String& name) {
            c.setSize (w * 2, w * 4 / 5); const double want = fine (c.createComponentSnapshot (c.getLocalBounds(), true, 1.0f));
            c.setSize (w, w * 2 / 5); const auto im = c.createComponentSnapshot (c.getLocalBounds(), true, 2.0f); const double got = fine (im);
            std::printf ("4am: %s on a Retina screen: %.2f of %.2f\n", name.toRawUTF8(), got, want);
            FileOutputStream os (File::getCurrentWorkingDirectory().getChildFile ("sharp-" + name + ".png")); os.setPosition (0); os.truncate(); PNGImageFormat().writeImageToStream (im, os);
            ok (got > want * 0.8, name + " is sharp on a Retina screen"); };
        FourAmView view (*fa, &se); view.showPage (1); both (view, 800, "4AM");
        { Image to (Image::RGB, 1600, 640, true); Graphics g (to); g.addTransform (AffineTransform::scale (2.0f)); view.paint (g);
          const double t0 = Time::getMillisecondCounterHiRes(); for (int i = 0; i < 20; ++i) { view.redraw(); view.paint (g); }
          std::printf ("4am: a knob turned on a Retina screen: %.1f ms a picture\n", (Time::getMillisecondCounterHiRes() - t0) / 20.0); }
        view.showPage (0);
    }

    /* LEARN on a macro: knob 5 of the controller, then the same knob on the other 4AM */
    auto& sf = surface::Shared::get();
    sf.active = true;
    fb->loadFactory (0);
    se.selectTrack (ta); se.surfaceTick();
    se.startKnobLearn (fa, fa->params[fouram::PUNCH].get());
    ok (se.learningNow() == fa->params[fouram::PUNCH].get(), "LEARN waits for a knob");
    shot (*fa, 0, 1600, "4am-learn.png");
    sf.knobValue[4] = 64; se.surfaceTick(); se.surfaceTick();
    sf.knobValue[4] = 127; se.surfaceTick();
    ok (val (fa, fouram::PUNCH) > 0.99f && se.knobOf (*fa->params[fouram::PUNCH]) == 4, "knob 5 turns PUNCH");
    se.selectTrack (tb); se.surfaceTick();
    sf.knobValue[4] = 64; se.surfaceTick(); sf.knobValue[4] = 0; se.surfaceTick();
    ok (val (fb, fouram::PUNCH) < 0.01f, "... and PUNCH of every other 4AM");
    se.startKnobLearn (fb, fb->params[fouram::TONE].get()); se.stopKnobLearn(); ok (se.learningNow() == nullptr, "a second right-click stops LEARN");
    se.forgetLearnedKnobs(); se.surfaceTick();
    sf.active = false;
    box.deleteRecursively();
    std::printf (fails ? "4am: %d FAILED\n" : "4am: all good\n", fails);
    return fails;
}
