#pragma once
/* A question D4WN must not let you miss (save the song? bring it back?): D4WN goes dark behind it and a panel in
   Blade Runner style sits in the middle - a muted red neon frame with cut corners, frame lines and warning stripes,
   a haze around it and faint scan lines; the neon flickers now and then like a tired tube. The safe choice is in a
   muted D4WN cyan. Enter = the first button, Esc = the last one. */

#include "Theme.h"

class CyberAlert : public Component, private Timer
{
public:
    /* done (index of the button clicked: 0 = the first) */
    /* its own window on top of everything: a plugin's editor is a real window of its own and would cover a
       panel drawn inside D4WN (the question was there, but behind the synth). One question at a time: asked again
       while it is open (X clicked twice), the open one just comes to the front. */
    static void show (Component& over, const String& title, const String& message, const StringArray& buttons, std::function<void (int)> done)
    {
        if (auto* open = current())
        {
            open->toFront (true);
            open->grabKeyboardFocus();
            return;
        }
        auto* a = new CyberAlert (title, message, buttons, std::move (done));
        current() = a;
        a->setOpaque (false);
        a->setBounds (over.getScreenBounds());
        a->addToDesktop (ComponentPeer::windowIsTemporary, nullptr);
        a->setAlwaysOnTop (true);
        a->setVisible (true);
        a->toFront (true);
        a->grabKeyboardFocus();
    }
    static CyberAlert*& current() { static CyberAlert* c = nullptr; return c; }

    static constexpr uint32 red = 0xffc4473c, cyan = 0xff35b5c6;   /* old neon red, a quieter cyan */

    void paint (Graphics& g) override
    {
        const float t = jmin (1.0f, (float) (Time::getMillisecondCounterHiRes() - born) / 160.0f);   /* a quick fade in */
        g.fillAll (Colours::black.withAlpha (0.68f * t));
        const auto p = panel();
        const float n = neon;
        const Colour R = Colour (red).withMultipliedBrightness (0.55f + 0.45f * n);

        /* the panel: cut corners, a raised tab on the top edge */
        Path shape = outline (p);
        for (int k = 8; k >= 1; --k)   /* the neon haze around it, wide and soft */
        {
            g.setColour (Colour (red).withAlpha (0.035f * t * n));
            g.strokePath (shape, PathStrokeType ((float) k * 4.0f));
        }
        g.setColour (Colour (0xff0a0b0d).withAlpha (t));
        g.fillPath (shape);
        g.setColour (R.withAlpha (t));
        g.strokePath (shape, PathStrokeType (2.0f));

        /* frame lines outside the panel, like the HUD frames */
        g.setColour (R.withAlpha (0.75f * t));
        Path lines;
        lines.startNewSubPath (p.getX() - 8, p.getY() + 60); lines.lineTo (p.getX() - 8, p.getY() + 14); lines.lineTo (p.getX() + 6, p.getY() - 8); lines.lineTo (p.getX() + 120, p.getY() - 8);
        lines.startNewSubPath (p.getRight() - 160, p.getBottom() + 8); lines.lineTo (p.getRight() - 6, p.getBottom() + 8); lines.lineTo (p.getRight() + 8, p.getBottom() - 6); lines.lineTo (p.getRight() + 8, p.getBottom() - 50);
        g.strokePath (lines, PathStrokeType (1.4f));

        /* warning stripes: top left on the tab, bottom right */
        auto stripes = [&] (float x, float y, int n, float h)
        {
            for (int i = 0; i < n; ++i)
            {
                Path s;
                const float sx = x + (float) i * 9.0f;
                s.startNewSubPath (sx, y + h); s.lineTo (sx + h * 0.6f, y); s.lineTo (sx + h * 0.6f + 4.5f, y); s.lineTo (sx + 4.5f, y + h); s.closeSubPath();
                g.fillPath (s);
            }
        };
        g.setColour (R.withAlpha (t));
        stripes (p.getX() + 30, p.getY() - 5, 7, 9.0f);
        stripes (p.getRight() - 120, p.getBottom() - 12, 8, 7.0f);

        /* title: red band with the cut corner, black letters */
        auto band = p.withHeight (44.0f).reduced (2.0f, 2.0f);
        Path b;
        b.startNewSubPath (band.getX() + 20, band.getY()); b.lineTo (band.getRight() - 150, band.getY()); b.lineTo (band.getRight() - 134, band.getY() + 10);
        b.lineTo (band.getRight(), band.getY() + 10); b.lineTo (band.getRight(), band.getBottom()); b.lineTo (band.getX(), band.getBottom()); b.lineTo (band.getX(), band.getY() + 20); b.closeSubPath();
        g.setColour (R.withAlpha (0.16f * t));   /* a dark band, lit from the neon */
        g.fillPath (b);
        g.setColour (R.withAlpha (0.55f * t));
        g.drawLine (band.getX() + 2, band.getBottom(), band.getRight() - 2, band.getBottom(), 1.0f);
        const auto tr = band.reduced (24, 0).translated (0, 3);
        g.setFont (FontOptions (20.0f, Font::bold));
        for (int k = 3; k >= 1; --k)   /* the letters glow like neon */
        {
            g.setColour (R.withAlpha (0.12f * t * n));
            for (auto d : { Point<float> ((float) k, 0), Point<float> ((float) -k, 0), Point<float> (0, (float) k), Point<float> (0, (float) -k) })
                g.drawText (title.toUpperCase(), tr.translated (d.x, d.y), Justification::centredLeft, false);
        }
        g.setColour (R.brighter (0.35f).withAlpha (t));
        g.drawText (title.toUpperCase(), tr, Justification::centredLeft, false);
        g.setColour (R.withAlpha (0.8f * t));
        g.setFont (FontOptions (10.5f, Font::bold));
        g.drawText ("// D4WN SYS", band.reduced (16, 0).translated (0, 4), Justification::centredRight, false);

        /* faint scan lines over the panel, like an old monitor */
        {
            Graphics::ScopedSaveState ss (g);
            g.reduceClipRegion (shape);
            g.setColour (Colours::white.withAlpha (0.025f * t));
            for (float y = p.getY(); y < p.getBottom(); y += 3.0f) g.fillRect (p.getX(), y, p.getWidth(), 1.0f);
        }
        /* the message */
        g.setColour (Colour (0xffe1e4e8).withAlpha (t));
        g.setFont (FontOptions (15.5f));
        g.drawFittedText (message, p.reduced (26, 0).withTrimmedTop (60).withHeight (60).toNearestInt(), Justification::topLeft, 3);

        /* the buttons: cut corners; the first one is the safe one, filled cyan */
        for (int i = 0; i < buttons.size(); ++i)
        {
            const auto r = button (i);
            Path s = cut (r, 9.0f);
            const bool first = i == 0, over = i == hover;
            if (first)
            {
                g.setColour (Colour (cyan).withAlpha ((over ? 1.0f : 0.88f) * t));
                g.fillPath (s);
                g.setColour (Colours::black.withAlpha (t));
            }
            else
            {
                const Colour c = i == buttons.size() - 1 ? Colour (0xff8a9099) : R;
                g.setColour (c.withAlpha ((over ? 0.25f : 0.08f) * t));
                g.fillPath (s);
                g.setColour (c.withAlpha (t));
                g.strokePath (s, PathStrokeType (1.6f));
                g.setColour (Colour (0xffe1e4e8).withAlpha (t));
            }
            g.setFont (FontOptions (14.0f, Font::bold));
            g.drawText (buttons[i].toUpperCase(), r, Justification::centred, false);
        }
        g.setColour (Colour (0xff8a9099).withAlpha (0.8f * t));
        g.setFont (FontOptions (10.5f));
        g.drawText ("ENTER = " + buttons[0].toUpperCase() + "   ESC = " + buttons[buttons.size() - 1].toUpperCase(),
                    p.withTop (p.getBottom() - 34).withHeight (16).reduced (26, 0), Justification::centredLeft, false);
    }

    void mouseMove (const MouseEvent& e) override
    {
        int h = -1;
        for (int i = 0; i < buttons.size(); ++i) if (button (i).contains (e.position)) h = i;
        if (h != hover) { hover = h; repaint(); }
        setMouseCursor (h >= 0 ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor);
    }
    void mouseUp (const MouseEvent& e) override
    {
        for (int i = 0; i < buttons.size(); ++i) if (button (i).contains (e.position)) { finish (i); return; }
    }
    bool keyPressed (const KeyPress& k) override
    {
        if (k == KeyPress::returnKey) { finish (0); return true; }
        if (k == KeyPress::escapeKey) { finish (buttons.size() - 1); return true; }
        return true;   /* nothing gets past while the question is open */
    }

    /* self-test: the panel drawn on a picture */
    static Image picture (int w, int h, float neonNow = 1.0f)
    {
        Image im (Image::ARGB, w, h, true);
        Graphics g (im);
        g.fillAll (Colour (0xff15181c));
        CyberAlert a ("Save the song?", "\"My Beat\" has changes that are not saved.", { "Save", "Don't save", "Cancel" }, nullptr);
        a.born = 0.0; a.stopTimer(); a.neon = neonNow;
        a.setBounds (0, 0, w, h);
        a.paint (g);
        return im;
    }

private:
    CyberAlert (const String& t, const String& m, const StringArray& b, std::function<void (int)> d)
        : title (t), message (m), buttons (b), done (std::move (d))
    {
        setWantsKeyboardFocus (true);
        setAlwaysOnTop (true);
        born = Time::getMillisecondCounterHiRes();
        startTimerHz (30);
    }

    String title, message;
    StringArray buttons;
    std::function<void (int)> done;
    double born = 0.0;
    int hover = -1;

    float neon = 1.0f;   /* how bright the neon is right now */
    int flickLeft = 0;   /* frames of a flicker still to go */
    Random rnd;
    /* the tube: mostly steady with a faint hum, now and then a short stutter (a dip or two, sometimes nearly out) */
    void timerCallback() override
    {
        if (flickLeft > 0)
        {
            --flickLeft;
            neon = rnd.nextFloat() < 0.5f ? 0.15f + rnd.nextFloat() * 0.35f : 0.85f + rnd.nextFloat() * 0.15f;
        }
        else
        {
            neon = 0.93f + 0.07f * rnd.nextFloat();
            if (rnd.nextFloat() < 0.012f) flickLeft = 2 + rnd.nextInt (6);
        }
        repaint();
    }

    Rectangle<float> panel() const
    {
        const float w = jmin (620.0f, (float) getWidth() - 40.0f), h = 240.0f;
        return { ((float) getWidth() - w) * 0.5f, ((float) getHeight() - h) * 0.5f, w, h };
    }
    Rectangle<float> button (int i) const
    {
        const auto p = panel();
        const float bw = 160.0f, bh = 42.0f, gap = 14.0f;
        return { p.getX() + 26.0f + (float) i * (bw + gap), p.getBottom() - bh - 38.0f, bw, bh };
    }
    static Path cut (Rectangle<float> r, float c)
    {
        Path s;
        s.startNewSubPath (r.getX() + c, r.getY()); s.lineTo (r.getRight(), r.getY()); s.lineTo (r.getRight(), r.getBottom() - c);
        s.lineTo (r.getRight() - c, r.getBottom()); s.lineTo (r.getX(), r.getBottom()); s.lineTo (r.getX(), r.getY() + c); s.closeSubPath();
        return s;
    }
    static Path outline (Rectangle<float> p)
    {
        Path s;
        const float c = 22.0f;
        s.startNewSubPath (p.getX() + c, p.getY());
        s.lineTo (p.getRight() - 150, p.getY());
        s.lineTo (p.getRight() - 134, p.getY() + 10);
        s.lineTo (p.getRight() - 10, p.getY() + 10);
        s.lineTo (p.getRight(), p.getY() + 20);
        s.lineTo (p.getRight(), p.getBottom() - c);
        s.lineTo (p.getRight() - c, p.getBottom());
        s.lineTo (p.getX() + 180, p.getBottom());
        s.lineTo (p.getX() + 168, p.getBottom() - 8);
        s.lineTo (p.getX() + 10, p.getBottom() - 8);
        s.lineTo (p.getX(), p.getBottom() - 18);
        s.lineTo (p.getX(), p.getY() + c);
        s.closeSubPath();
        return s;
    }
    void finish (int i)
    {
        auto d = done;
        Component::SafePointer<Component> self (this);
        if (current() == this) current() = nullptr;
        setVisible (false);
        if (isOnDesktop()) removeFromDesktop();
        if (auto* p = getParentComponent()) p->removeChildComponent (this);
        MessageManager::callAsync ([self, d, i] { if (d) d (i); delete self.getComponent(); });
    }

    JUCE_DECLARE_NON_COPYABLE (CyberAlert)
};
