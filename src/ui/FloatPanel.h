#pragma once
/* A plugin in a window INSIDE D4WN: it floats over the song, can be dragged by its title and sized at its corner, and
   never hides behind D4WN or lands on the wrong screen (a separate OS window still exists: right-click FLOAT).
   It hosts the same DockedPlugin as the lower zone, so our own panels (4AM, K1T) and other plugins work alike. */

#include "Views.h"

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
            const bool ours = dynamic_cast<FourAmPlugin*> (&p) != nullptr || dynamic_cast<KitPlugin*> (&p) != nullptr || dynamic_cast<VoiceTunePlugin*> (&p) != nullptr || dynamic_cast<NoteFxPlugin*> (&p) != nullptr;
            if (! ours && (inst == nullptr || ! inst->hasEditor())) { if (onClose) onClose(); return; }
            plugin = &p;
            body.show (&p);
            repaint();
        };
        startTimer (400);
    }

    ~FloatPanel() override { mover.stopTimer(); body.clear(); }

    /* after the bounds are set: the plugin comes in at the size the window has */
    void open()
    {
        body.show (plugin.get());
    }

    /* the size the plugin likes: its editor's own size, our panels at 75 % */
    Point<int> wanted() const
    {
        if (dynamic_cast<FourAmPlugin*> (plugin.get()) != nullptr || dynamic_cast<KitPlugin*> (plugin.get()) != nullptr || dynamic_cast<VoiceTunePlugin*> (plugin.get()) != nullptr || dynamic_cast<NoteFxPlugin*> (plugin.get()) != nullptr)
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
    void mouseUp (const MouseEvent&) override { mover.stopTimer(); }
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
        if (parent == nullptr) return;
        const auto topLeft = parent->getLocalPoint (nullptr, Desktop::getMousePosition() - grab);
        if (topLeft == getPosition()) return;
        limits.setBoundsForComponent (this, getBounds().withPosition (topLeft), false, false, false, false);
    }
    ComponentBoundsConstrainer limits;
    std::unique_ptr<ResizableCornerComponent> corner;
    bool front = true;

    void timerCallback() override
    {
        /* the song was closed or the plugin taken off its track: the window goes */
        if (plugin == nullptr || &plugin->edit != focusedEdit()
            || (plugin->getOwnerTrack() == nullptr && plugin->getOwnerList() == nullptr))
            if (onClose) onClose();
    }
};
