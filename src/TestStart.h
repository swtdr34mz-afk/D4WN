/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* Self-test `startpic`: the picture of the start screen (ui/StartPicture.h), and that questions wait until D4WN's window is open.
 * The window itself, with the real loading behind it, is what the start test looks at (D4WN_SMOKE, build.yml). `startpng`: stills. */
#pragma once
#include "ui/StartScreen.h"

inline int testStart (const StringArray& args)
{
    int fails = 0;
    auto ok = [&fails] (bool good, const String& what) { std::printf ("start: %s %s\n", good ? "ok  " : "FAIL", what.toRawUTF8()); std::fflush (stdout); if (! good) ++fails; };
    auto face = [] (const void* d, int n) { return Typeface::createSystemTypefaceFor (d, (size_t) n); };
    const StartPicture::Fonts fonts { face (BinaryData::ChakraPetchSemiBold_ttf, BinaryData::ChakraPetchSemiBold_ttfSize), face (BinaryData::ChakraPetchBold_ttf, BinaryData::ChakraPetchBold_ttfSize), face (BinaryData::AntonRegular_ttf, BinaryData::AntonRegular_ttfSize) };
    /* how much of a picture is there, how much of it is light */
    auto look = [] (const Image& im) { const Image::BitmapData d (im, Image::BitmapData::readOnly); int64 there = 0, light = 0; for (int y = 0; y < d.height; ++y) for (int x = 0; x < d.width; ++x) { const auto* p = reinterpret_cast<const PixelARGB*> (d.getPixelPointer (x, y)); there += p->getAlpha() > 0; light += p->getRed() + p->getGreen() + p->getBlue(); }
                                         return std::pair (100.0 * (double) there / (d.width * d.height), (double) light / (d.width * d.height * 3)); };
    auto same = [] (const Image& a, const Image& b) { const Image::BitmapData x (a, Image::BitmapData::readOnly), y (b, Image::BitmapData::readOnly); for (int r = 0; r < x.height; ++r) if (std::memcmp (x.getLinePointer (r), y.getLinePointer (r), (size_t) x.width * 4) != 0) return false; return true; };
    for (const bool calm : { false, true })
    {
        const String how = calm ? "CALM LIGHTS: " : "";
        StartPicture one (fonts, 0.75f, "1.0", calm, 5), two (fonts, 0.75f, "1.0", calm, 5);
        Image a, b, early, end;
        one.render (early, 4.0, 0.1f, "GOOD MORNING"); one.render (a, 4.0, 1.0f, "GOOD MORNING"); two.render (b, 4.0, 1.0f, "GOOD MORNING");
        ok (same (a, b), how + "the same moment is the same picture");
        const auto [there, light] = look (a); const auto [t0, dark] = look (early); ignoreUnused (t0);
        ok (there > 78 && there < 90 && light > 14, how + "the sign stands there: " + String (there, 1) + " % of the room, light " + String (light, 1));
        ok (dark < light - 0.3, how + "the line gets longer while it loads: " + String (dark, 1) + " -> " + String (light, 1));
        ok (a.getPixelAt (2, 2).getAlpha() == 0 && a.getPixelAt (a.getWidth() / 2, a.getHeight() / 2).getAlpha() == 255, how + "around it there is nothing");
        one.render (end, 4.7, 1.0f, "GOOD MORNING", 0.5);
        ok (look (end).first < 0.5, how + "at the end nothing is left of it");
        Image late; one.render (late, 60.0, 0.46f, "MIDI"); ok (look (late).second > 6, how + "a start that takes a minute has a picture too");
    }
    {
        const bool was = StartScreen::file().existsAsFile(); const String text = StartScreen::file().loadFileAsString();
        StartScreen::setWanted (false); const bool off = ! StartScreen::wanted(); StartScreen::setWanted (true); const bool on = StartScreen::wanted();
        if (was) StartScreen::file().replaceWithText (text); else StartScreen::file().deleteFile();
        ok (off && on && (was || StartScreen::wanted()), "SETUP > LOOK switches it off and on, it is on by itself");
    }
    {
        int came = 0; auto wait = [] (int ms) { MessageManager::getInstance()->runDispatchLoopUntil (ms); };
        opening().held = true; afterOpening (10, [&came] { ++came; }); wait (120); const int before = came;
        openingDone(); wait (120); const int then = came; afterOpening (10, [&came] { ++came; }); wait (120);
        ok (before == 0 && then == 1 && came == 2, "a question waits until the window is open: " + String (before) + " " + String (then) + " " + String (came));
    }
    if (args.contains ("startpng"))
        for (const double t : { 0.7, 2.55, 4.0 })
        {
            StartPicture p (fonts, 1.5f, DAW_VERSION, false, 7); Image im; p.render (im, t, t < 1 ? 0.14f : t < 3 ? 0.72f : 1.0f, t < 1 ? "AUDIO ENGINE" : t < 3 ? "INSTRUMENTS" : "GOOD MORNING");
            const auto f = File::getCurrentWorkingDirectory().getChildFile ("start-" + String (roundToInt (t * 100)) + ".png"); f.deleteFile(); FileOutputStream o (f); PNGImageFormat().writeImageToStream (im, o);
        }
    return fails;
}
