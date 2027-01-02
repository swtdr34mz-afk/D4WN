#pragma once
/* A plugin in a window of its own: it floats over the song, can be dragged by its title, onto another screen too, and sized at its corner. It never
   hides behind D4WN, and opens where it was the last time. (In self-tests without a window it is a part of D4WN's picture.)
   It hosts the same DockedPlugin as the lower zone, so our own panels (4AM, K1T) and other plugins work alike. */

#include "Views.h"
void nativeOwner (void* window, void* owner);      /* WinKeys.cpp */
void* nativeOwnerOf (void* window);

class FloatPanel : public Component, private Timer
{
public:
    static constexpr int titleH = 28, edge = 6;

    FloatPanel (Session& s, te::Plugin& p) : session (s), plugin (&p)
    {
        body.session = &s;
        addAndMakeVisible (body);
        addAndMakeVisible (dockBtn);
        addAndMakeVisible (closeBtn);
        dockBtn.textHeight = closeBtn.textHeight = 10.0f;
        dockBtn.setTooltip ("Back into the lower zone (or double-click the title bar)");
        closeBtn.setTooltip ("Close this window (the plugin keeps playing)");
        dockBtn.onClick = [this] { if (onDock) onDock (plugin.get()); };
        closeBtn.onClick = [this] { if (onClose) onClose(); };
        corner = std::make_unique<ResizableCornerComponent> (this, &limits);
        addAndMakeVisible (*corner);
        limits.setMinimumSize (320, 200);
        body.onGone = [this] { if (onClose) onClose(); };
        body.onSwapped = [this] (te::Plugin& p) {
            auto* ext = dynamic_cast<te::ExternalPlugin*> (&p);
            auto* inst = ext != nullptr ? ext->getAudioPluginInstance() : nullptr;
            const bool ours = hasOwnPanel (p);
            if (! ours && (inst == nullptr || ! inst->hasEditor())) { if (onClose) onClose(); return; }
            limits.setMinimumSize (320, 200);
            plugin = &p;
            body.show (&p);
            repaint();
        };
        startTimer (400);
    }

    ~FloatPanel() override { keepPlace(); mover.stopTimer(); body.clear(); }

    static PropertiesFile& places() { static PropertiesFile f (d4wnHome().getChildFile ("floats.txt"), {}); return f; }
    String placeKey() const { return plugin != nullptr ? plugin->getName().removeCharacters (" =\t\n") : String(); }
    void keepPlace()
    {
        if (! out || ! isOnDesktop() || getWidth() < 100 || placeKey().isEmpty()) return;
        places().setValue (placeKey(), getBounds().toString()); places().saveIfNeeded();
    }
    /* is enough of its title on a screen that is there now? */
    static bool reachable (Rectangle<int> r)
    {
        for (auto& d : Desktop::getInstance().getDisplays().displays)
            if (const auto on = d.userBounds.toNearestInt().getIntersection (r.withHeight (titleH)); on.getWidth() >= 120 && on.getHeight() >= titleH / 2) return true;
        return false;
    }
    /* onto the desktop, in front of D4WN's window: where it was the last time, else over D4WN in the size the plugin likes */
    void goOut (ComponentPeer& main, Rectangle<int> room, int off)
    {
        body.onItsOwn = true;
        setOpaque (true); setWantsKeyboardFocus (true);
        setBounds (room.withSizeKeepingCentre (room.getWidth() * 8 / 10, room.getHeight() * 8 / 10));
       #if ! JUCE_WINDOWS
        setAlwaysOnTop (true);
       #endif
        addToDesktop (ComponentPeer::windowHasDropShadow);
       #if JUCE_WINDOWS
        nativeOwner (getWindowHandle(), main.getNativeHandle());
       #else
        ignoreUnused (main);
       #endif
        setVisible (true);
        const auto last = Rectangle<int>::fromString (places().getValue (placeKey()));
        const bool again = last.getWidth() >= 320 && last.getHeight() >= 200 && reachable (last);
        if (again) setBounds (last);
        open();
        if (! again) { const auto w = wanted(); setBounds (room.withSizeKeepingCentre (jmin (w.x, room.getWidth()), jmin (w.y, room.getHeight())).translated (off, off)); }
        out = true;
        toFront (true);
    }
    bool keyPressed (const KeyPress& k) override { return isOnDesktop() && hostKeys() && hostKeys() (k); }      /* Space and all the others: D4WN's */

    /* after the bounds are set: the plugin comes in at the size the window has */
    void open()
    {
        body.show (plugin.get());
    }

    /* the size the plugin likes: its editor's own size, our panels at 75 % */
    Point<int> wanted() const
    {
        if (plugin != nullptr && hasOwnPanel (*plugin))
            return { 1200 + 2 * edge, 480 + titleH + edge };
        if (auto* ext = dynamic_cast<te::ExternalPlugin*> (plugin.get()))
            if (auto* inst = ext->getAudioPluginInstance(); inst != nullptr && inst->hasEditor())
                if (auto* ed = inst->getActiveEditor())
                    return { ed->getWidth() + 16 + 2 * edge, ed->getHeight() + 16 + titleH + edge };
        return { 900, 520 };
    }

    te::Plugin* shown() const { return plugin.get(); }
    std::function<void()> onClose;
    std::function<void (te::Plugin*)> onDock;

    void paint (Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        if (isOnDesktop()) g.fillAll (Colour (0xff15181c));
        g.setColour (Colours::black.withAlpha (0.55f));
        g.fillRoundedRectangle (r, 7.0f);
        g.setColour (Colour (0xff15181c));
        g.fillRoundedRectangle (r.reduced (1.0f), 6.0f);
        auto t = r.reduced (1.0f).removeFromTop ((float) titleH);
        g.setColour (Colour (0xff1e2329));
        g.fillRoundedRectangle (t, 6.0f);
        g.setColour (theme::GLOW.withAlpha (front ? 0.85f : 0.35f));
        g.drawRoundedRectangle (r.reduced (0.5f), 7.0f, 1.0f);
        g.setColour (front ? Colours::white.withAlpha (0.88f) : Colours::white.withAlpha (0.5f));
        g.setFont (FontOptions (12.0f, Font::bold));
        const String name = plugin != nullptr ? plugin->getName().toUpperCase() : String();
        g.drawText (name, t.reduced (12.0f, 0.0f).withTrimmedRight (152.0f), Justification::centredLeft, true);
    }

    void resized() override
    {
        auto r = getLocalBounds();
        auto t = r.removeFromTop (titleH).reduced (6, 4);
        closeBtn.setBounds (t.removeFromRight (30));
        t.removeFromRight (4);
        dockBtn.setBounds (t.removeFromRight (86));
        body.setBounds (r.reduced (edge, 0).withTrimmedBottom (edge));
        if (const auto more = body.tooMuch(); isOnDesktop() && (more.x > 0 || more.y > 0))      /* the plugin does not get any smaller: then this is the smallest window */
        {
            const int w = getWidth() + more.x, h = getHeight() + more.y;
            limits.setMinimumSize (jmin (w, 1600), jmin (h, 1000));
            MessageManager::callAsync ([me = Component::SafePointer<FloatPanel> (this), w, h] { if (me != nullptr && (me->getWidth() < w || me->getHeight() < h)) me->setSize (jmax (w, me->getWidth()), jmax (h, me->getHeight())); });
        }
        corner->setBounds (getWidth() - 16, getHeight() - 16, 16, 16);
        corner->toFront (false);
    }

    /* moving by the title: the window follows the mouse itself while the button is held. A plugin's own window
       (a VST editor) slides under the mouse while you drag and takes the mouse away - before, the window stopped
       after a few centimetres; now it keeps following until you let go */
    void mouseDown (const MouseEvent& e) override
    {
        toFront (true);
        if (e.y < titleH)
        {
            limits.setMinimumOnscreenAmounts (titleH, 60, 40, 60);
            grab = Desktop::getMousePosition() - getScreenPosition();
            mover.startTimerHz (90);
        }
    }
    void mouseDrag (const MouseEvent& e) override { if (e.mouseDownPosition.y < titleH) follow(); }
    void mouseUp (const MouseEvent&) override { mover.stopTimer(); keepPlace(); }
    void mouseDoubleClick (const MouseEvent& e) override { if (e.y < titleH && onDock) onDock (plugin.get()); }

    void setFront (bool f) { if (f != front) { front = f; repaint(); } }

private:
    Session& session;
    te::Plugin::Ptr plugin;
    DockedPlugin body;
    CapButton dockBtn { "DOCK BACK", 91 }, closeBtn { "X", 92 };
    Point<int> grab;
    struct Mover : Timer
    {
        FloatPanel& p;
        explicit Mover (FloatPanel& x) : p (x) {}
        void timerCallback() override
        {
            if (! ModifierKeys::getCurrentModifiersRealtime().isLeftButtonDown()) { stopTimer(); return; }
            p.follow();
        }
    } mover { *this };
    void follow()
    {
        auto* parent = getParentComponent();
        const auto topLeft = parent != nullptr ? parent->getLocalPoint (nullptr, Desktop::getMousePosition() - grab) : Desktop::getMousePosition() - grab;
        if (topLeft == getPosition()) return;
        limits.setBoundsForComponent (this, getBounds().withPosition (topLeft), false, false, false, false);
    }
    ComponentBoundsConstrainer limits;
    std::unique_ptr<ResizableCornerComponent> corner;
    bool front = true, out = false;

    void timerCallback() override
    {
       #if JUCE_MAC
        if (isOnDesktop()) setAlwaysOnTop (Process::isForegroundProcess());      /* in front of D4WN, not of other programs */
       #endif
        /* the song was closed or the plugin taken off its track: the window goes */
        if (plugin == nullptr || &plugin->edit != focusedEdit()
            || (plugin->getOwnerTrack() == nullptr && plugin->getOwnerList() == nullptr))
            if (onClose) onClose();
    }
};
