/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* The start screen: a small window without a frame (StartPicture.h) that stands there while D4WN loads, before the window with the
 * projects. The loading is cut into steps; they run one after the other on the message thread while the picture is drawn on a thread
 * of its own. The bar shows the real loading, but never faster than it is nice to look at: about four and a half seconds together.
 * A click or a key skips the rest. If the loading takes longer, it waits for it.
 *
 * Windows: the thread owns the window as well (WinStart.cpp), so nothing the loading does can make it stutter. Mac and Linux only let
 * the message thread draw: there the clock of the picture waits for it, nothing is missed.
 *
 * Whatever happens to the picture: open() is called, D4WN always gets its window. */
#pragma once
#include "../Common.h"
#include "StartPicture.h"
#include "BinaryData.h"

#if JUCE_WINDOWS
struct WinStart;   /* WinStart.cpp */
WinStart* winStartOpen (int x, int y, int w, int h);
void winStartShow (WinStart*, const void* pixels, int bytesPerLine);
bool winStartTouched (WinStart*);
void winStartOnTop (WinStart*);
void winStartClose (WinStart*);
#endif

class StartScreen : private Thread, private Timer
{
public:
    static File file() { return d4wnHome().getChildFile ("start-screen.txt"); }
    static bool wanted() { return file().loadFileAsString().trim() != "off"; }                              /* SETUP > LOOK */
    static void setWanted (bool on) { file().getParentDirectory().createDirectory(); file().replaceWithText (on ? "on" : "off"); }

    using Step = std::function<void (StartScreen&)>;
    /* screen: the one D4WN's window will be on. open: show that window now. gone: this one can be thrown away */
    StartScreen (const Displays::Display* screen, const String& versionText, bool calmLights, std::vector<Step> theSteps, std::function<void()> open, std::function<void()> gone)
        : Thread ("start screen"), version (versionText), calm (calmLights), steps (std::move (theSteps)), onOpen (std::move (open)), onGone (std::move (gone))
    {
        auto face = [] (const void* d, int n) { return Typeface::createSystemTypefaceFor (d, (size_t) n); };
        fonts = { face (BinaryData::ChakraPetchSemiBold_ttf, BinaryData::ChakraPetchSemiBold_ttfSize), face (BinaryData::ChakraPetchBold_ttf, BinaryData::ChakraPetchBold_ttfSize), face (BinaryData::AntonRegular_ttf, BinaryData::AntonRegular_ttfSize) };
        const auto all = screen != nullptr ? screen->physicalBounds : Rectangle<int> (1920, 1080);
        scale = jlimit (0.7f, 2.4f, jmin ((float) all.getWidth() * 0.58f / StartPicture::DW, (float) all.getHeight() * 0.72f / StartPicture::DH));
        place = Rectangle<int> (roundToInt (StartPicture::DW * scale), roundToInt (StartPicture::DH * scale)).withCentre (all.getCentre());
        lines.push_back ({ 0.0f, "WAKING THE CITY" });
       #if ! JUCE_WINDOWS
        view = std::make_unique<Face> (*this);
        view->setBounds (Desktop::getInstance().getDisplays().physicalToLogical (place, screen));
       #if JUCE_LINUX
        view->setAlwaysOnTop (true);                 /* (Mac: only while the big window opens behind it) */
       #endif
        view->addToDesktop (0);
        view->setVisible (true); view->toFront (true);
       #endif
        begun = Time::getMillisecondCounter();
        startThread (Priority::high);
        startTimer (10);
    }
    ~StartScreen() override { stopTimer(); signalThreadShouldExit(); taken.signal(); stopThread (4000); }

    /* from the steps: from there on the bar says this ... */
    void say (float from, const String& what) { const ScopedLock l (lock); lines.push_back ({ from, what }); }
    /* ... and so far it may go now */
    void upTo (float p) { const ScopedLock l (lock); limit = p; }

    /* for the start test and the log */
    String report() const { return "start screen: loaded after " + String (loadedAfter) + " ms, window after " + String (openedAfter) + " ms, " + String (pictures.load()) + " pictures at " + String (scale, 2) + "x, " + String (cost.load(), 1) + " ms each"; }
    int picturesShown() const { return pictures; }

private:
    struct Line { float from; String what; };
    /* how far the bar would be if everything were there at once: it goes in jerks */
    static float plan (double t)
    {
        static const float s[][2] = { { 0, 0 }, { 0.55f, 0.10f }, { 1.1f, 0.26f }, { 1.75f, 0.46f }, { 2.3f, 0.60f }, { 2.95f, 0.78f }, { 3.55f, 0.92f }, { 3.95f, 1.0f }, { 99, 1.0f } };
        for (size_t i = 0; i + 1 < std::size (s); ++i)
            if (t < s[i + 1][0]) { const float f = jlimit (0.0f, 1.0f, ((float) t - s[i][0]) / jmin (0.5f, s[i + 1][0] - s[i][0])); return s[i][1] + (s[i + 1][1] - s[i][1]) * f * f * (3 - 2 * f); }
        return 1.0f;
    }

    void run() override
    {
        StartPicture picture (fonts, scale, version, calm, (int) (Time::currentTimeMillis() & 0xffff));
        Image im;
       #if JUCE_WINDOWS
        auto* window = winStartOpen (place.getX(), place.getY(), picture.width(), picture.height());
        if (window == nullptr) { failed = true; return; }
       #endif
        double t = 0, last = Time::getMillisecondCounterHiRes(), done = -1.0, spent = 0; float shown = 0; bool asked = false;
        while (! threadShouldExit())
        {
            const double now = Time::getMillisecondCounterHiRes(), step = jmin (0.07, (now - last) * 0.001); last = now;
            t += step;
            float most; { const ScopedLock l (lock); most = limit; }
            const bool hurry = skip.load();
            shown = jmax (shown, jmin (hurry ? most : jmin (most, plan (t)), shown + (float) step * (hurry ? 5.0f : 1.6f)));
            if (! asked && most >= 1.0f && shown >= 0.999f && (hurry || t >= StartPicture::goAt)) { asked = true; ready = true; }
            if (fly.load()) done = done < 0 ? 0.0 : done + step;
            String line; { const ScopedLock l (lock); for (auto& x : lines) if (shown + 0.002f >= x.from) line = x.what; }
            picture.render (im, t, shown, line, done);
            spent += Time::getMillisecondCounterHiRes() - now;
           #if JUCE_WINDOWS
            { const Image::BitmapData d (im, Image::BitmapData::readOnly); winStartShow (window, d.data, d.lineStride); }
            if (winStartTouched (window)) skip = true;
            if (onTop.exchange (false)) winStartOnTop (window);
           #else
            { const ScopedLock l (paintLock); std::swap (im, front); } fresh = true;
            taken.wait (250);                                  /* the message thread is loading something: the clock waits */
           #endif
            ++pictures; cost = (float) (spent / pictures);
            if (done > (calm ? 0.40 : 0.46)) break;
            const double rest = 1000.0 / 60.0 - (Time::getMillisecondCounterHiRes() - now);
            if (rest >= 1.0) sleep ((int) rest);
        }
       #if JUCE_WINDOWS
        winStartClose (window);
       #endif
        finished = true;
    }

    void timerCallback() override
    {
        const auto now = Time::getMillisecondCounter();
       #if ! JUCE_WINDOWS
        if (fresh.exchange (false) && view != nullptr) view->repaint();
       #endif
        /* the picture stands first, then the loading begins */
        if (pictures < 2 && ! failed && now - begun < 1500) return;
        if (nextStep < steps.size())
        {
            auto f = std::move (steps[nextStep++]);
            if (f) f (*this);
            if (nextStep == steps.size()) { upTo (1.0f); loadedAt = Time::getMillisecondCounter(); loadedAfter = (int) (loadedAt - begun); }
            return;
        }
        if (! opened)
        {
            if (! ready && ! failed && now - loadedAt < 8000) return;
            opened = true; onTop = true;
           #if ! JUCE_WINDOWS
            if (view != nullptr) view->setAlwaysOnTop (true);
           #endif
            if (onOpen) onOpen();
           #if ! JUCE_WINDOWS
            if (view != nullptr) view->toFront (false);
           #endif
            openedAt = Time::getMillisecondCounter(); openedAfter = (int) (openedAt - begun);
            return;
        }
        if (now - openedAt > 50) fly = true;                   /* the big window has drawn itself behind it: now it may fall apart */
        if (finished || failed || now - openedAt > 3000)
        {
            stopTimer();
           #if ! JUCE_WINDOWS
            view.reset();
           #endif
            MessageManager::callAsync (std::move (onGone));    /* (throws this away) */
        }
    }

   #if ! JUCE_WINDOWS
    struct Face : Component
    {
        explicit Face (StartScreen& s) : o (s) { setOpaque (false); setWantsKeyboardFocus (true); setTitle ("D4WN"); }
        void paint (Graphics& g) override { { const ScopedLock l (o.paintLock); if (o.front.isValid()) g.drawImage (o.front, getLocalBounds().toFloat()); } o.taken.signal(); }
        void mouseDown (const MouseEvent&) override { o.skip = true; }
        bool keyPressed (const KeyPress&) override { o.skip = true; return true; }
        StartScreen& o;
    };
    std::unique_ptr<Face> view;
   #endif
    StartPicture::Fonts fonts; String version; bool calm; float scale = 1; Rectangle<int> place;
    std::vector<Step> steps; size_t nextStep = 0; std::function<void()> onOpen, onGone;
    CriticalSection lock, paintLock; std::vector<Line> lines; float limit = 0.10f; Image front; WaitableEvent taken;
    std::atomic<bool> skip { false }, ready { false }, fly { false }, finished { false }, failed { false }, fresh { false }, onTop { false }; std::atomic<int> pictures { 0 }; std::atomic<float> cost { 0 };
    bool opened = false; uint32 begun = 0, loadedAt = 0, openedAt = 0; int loadedAfter = 0, openedAfter = 0;
};
