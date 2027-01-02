#pragma once
#include "LiveWave.h"
#include "PanelPixels.h"
#include "PluginPhotos.h"

inline bool isDPIAware (te::Plugin&)
{
	// You should keep a DB of if plugins are DPI aware or not and recall that value
	// here. You should let the user toggle the value if the plugin appears tiny
	return true;
}

//==============================================================================
struct AudioProcessorEditorContentComp : public te::Plugin::EditorComponent
{
    AudioProcessorEditorContentComp (te::ExternalPlugin& plug) : plugin (plug)
    {
        JUCE_AUTORELEASEPOOL
        {
            if (auto pi = plugin.getAudioPluginInstance())
            {
                DockedPlugin::letGo (plug);
                editor.reset (pi->createEditorAndMakeActive());

                if (editor == nullptr)
                    editor = std::make_unique<GenericAudioProcessorEditor> (*pi);

                addAndMakeVisible (*editor);
                fitToScreen();
            }
        }

        resizeToFitEditor (true);
    }

    /* a plugin bigger than the screen (a laptop, or a big size saved in another DAW) opens smaller, same shape:
       resizable editors get a new size, the others are scaled */
    void fitToScreen()
    {
        if (editor == nullptr) return;
        const auto* d = Desktop::getInstance().getDisplays().getDisplayForPoint (Desktop::getMousePosition());
        if (d == nullptr) d = Desktop::getInstance().getDisplays().getPrimaryDisplay();
        if (d == nullptr) return;
        const float maxW = (float) d->userArea.getWidth() * 0.85f, maxH = (float) d->userArea.getHeight() * 0.85f - 40.0f;
        const float w = (float) editor->getWidth(), h = (float) editor->getHeight();
        if (w <= maxW && h <= maxH) return;
        const float k = jmin (maxW / w, maxH / h);
        if (editor->isResizable())
        {
            int nw = roundToInt (w * k), nh = roundToInt (h * k);
            if (auto* c = editor->getConstrainer())
            {
                nw = jmax (nw, c->getMinimumWidth());
                nh = jmax (nh, c->getMinimumHeight());
            }
            editor->setSize (nw, nh);
            if ((float) editor->getWidth() <= maxW + 1 && (float) editor->getHeight() <= maxH + 1) return;
        }
        /* fixed-size editors: the plugin draws itself smaller, in whole pixels (PluginFit.h) */
        const auto px = PanelPixels::of (*editor);
        const auto fit = plugfit::into (px.w, px.h, px.native, maxW * px.per, maxH * px.per, true);
        Logger::writeToLog ("PLUGIN: " + plugin.getName() + " is " + String (px.w) + " x " + String (px.h) + " pixels, bigger than the screen has room for: scale " + String (px.native * fit.user, 4));
        if (fit.user != 1.0f) editor->setScaleFactor (fit.user);
    }

    bool allowWindowResizing() override { return false; }

    /* D4WN brings back the size the plugin had when its window was closed (only plugins that can be resized) */
    bool restoreEditorSize (int w, int h)
    {
        if (editor == nullptr || ! editor->isResizable()) return false;
        Rectangle<int> r (editor->getX(), editor->getY(), w, h);
        if (auto* c = editor->getConstrainer())
            c->checkBounds (r, editor->getBounds(), {}, false, false, true, true);
        editor->setSize (r.getWidth(), r.getHeight());
        resizeToFitEditor (true);
        return true;
    }

    ComponentBoundsConstrainer* getBoundsConstrainer() override
    {
        if (editor == nullptr || allowWindowResizing())
            return {};

        return editor->getConstrainer();
    }

    void resized() override
    {
        if (editor != nullptr)
            editor->setBounds (getLocalBounds());
    }

    void childBoundsChanged (Component* c) override
    {
        if (c == editor.get())
        {
            plugin.edit.pluginChanged (plugin);
            resizeToFitEditor();
        }
    }

    void resizeToFitEditor (bool force = false)
    {
        if (force || ! allowWindowResizing())
            setSize (jmax (8, editor != nullptr ? editor->getWidth() : 0), jmax (8, editor != nullptr ? editor->getHeight() : 0));
    }

    te::ExternalPlugin& plugin;
    std::unique_ptr<AudioProcessorEditor> editor;

    AudioProcessorEditorContentComp() = delete;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AudioProcessorEditorContentComp)
};

//=============================================================================
void nativeOwner (void* window, void* owner);      /* WinKeys.cpp */

class PluginWindow : public juce::DocumentWindow, private juce::Timer
{
public:
    bool keyPressed (const KeyPress& k) override
    {
        if (k == KeyPress::spaceKey || k.getTextCharacter() == 'r' || k.getTextCharacter() == 'c')
            if (auto& f = hostKeys(); f && f (k)) return true;
        return DocumentWindow::keyPressed (k);
    }

    PluginWindow (te::Plugin&);
    ~PluginWindow() override;

    static std::unique_ptr<Component> create (te::Plugin&);

    void show();
    void stayInFront();
    void timerCallback() override { stayInFront(); }

    void setEditor (std::unique_ptr<te::Plugin::EditorComponent>);
    te::Plugin::EditorComponent* getEditor() const         { return editor.get(); }

    void recreateEditor();
    void recreateEditorAsync();

    /* the size the window had when it was last closed: per plugin in the song, and per plugin name for new ones */
    static PropertiesFile& sizes()
    {
        static PropertiesFile f (d4wnHome().getChildFile ("plugin-window-sizes.txt"), {});
        return f;
    }
    static String sizeKey (te::Plugin& p)    { return p.getName().removeCharacters (" =\t\n"); }
    Point<int> storedSize() const
    {
        int w = plugin.state.getProperty ("d4wnWinW", 0), h = plugin.state.getProperty ("d4wnWinH", 0);
        if (w <= 0 || h <= 0)
        {
            auto v = StringArray::fromTokens (sizes().getValue (sizeKey (plugin)), "x", {});
            if (v.size() == 2) { w = v[0].getIntValue(); h = v[1].getIntValue(); }
        }
        return { w, h };
    }
    void storeSize()
    {
        auto c = getContentComponent();
        if (c == nullptr || c->getWidth() < 50 || c->getHeight() < 50) return;
        plugin.state.setProperty ("d4wnWinW", c->getWidth(), nullptr);
        plugin.state.setProperty ("d4wnWinH", c->getHeight(), nullptr);
        sizes().setValue (sizeKey (plugin), String (c->getWidth()) + "x" + String (c->getHeight()));
    }
    void restoreSize()
    {
        if (editor == nullptr) return;
        auto sz = storedSize();
        if (sz.x < 50 || sz.y < 50) return;
        auto area = Desktop::getInstance().getDisplays().getPrimaryDisplay() != nullptr
                      ? Desktop::getInstance().getDisplays().getPrimaryDisplay()->userArea : Rectangle<int> (0, 0, 1920, 1080);
        float k = jmin (1.0f, (area.getWidth() - 40) / (float) sz.x, (area.getHeight() - 80) / (float) sz.y);   /* never bigger than the screen */
        const int w = roundToInt (sz.x * k), h = roundToInt (sz.y * k);
        if (auto* ext = dynamic_cast<AudioProcessorEditorContentComp*> (editor.get()))
            ext->restoreEditorSize (w, h);
        else if (editor->allowWindowResizing())
            editor->setSize (w, h);
    }
public:
    void restoreSizeForTest()  { restoreSize(); }
    void storeSizeForTest()    { storeSize(); }

private:
    void resized() override
    {
        DocumentWindow::resized();
        if (updateStoredBounds) storeSize();
    }
    void moved() override;
    void userTriedToCloseWindow() override
    {
        te::Plugin::Ptr p (&plugin);
        plugin.windowState->closeWindowExplicitly();      /* (this window is gone now) */
        MessageManager::callAsync ([p] { if (windowGoneHook()) windowGoneHook() (*p); });
    }
    void closeButtonPressed() override              { userTriedToCloseWindow(); }
    float getDesktopScaleFactor() const override    { return 1.0f; }

    std::unique_ptr<te::Plugin::EditorComponent> editor;

    te::Plugin& plugin;
    te::PluginWindowState& windowState;
    bool updateStoredBounds = false;
};

//==============================================================================
#if JUCE_LINUX
 constexpr bool shouldAddPluginWindowToDesktop = false;
#else
 constexpr bool shouldAddPluginWindowToDesktop = true;
#endif

PluginWindow::PluginWindow (te::Plugin& plug)
    : DocumentWindow (plug.getName(), Colours::black, DocumentWindow::closeButton, shouldAddPluginWindowToDesktop),
      plugin (plug), windowState (*plug.windowState)
{
    getConstrainer()->setMinimumOnscreenAmounts (0x10000, 50, 30, 50);
    setResizeLimits (100, 50, 4000, 4000);

    recreateEditor();

    setBoundsConstrained (getLocalBounds() + plugin.windowState->choosePositionForPluginWindow());

    #if JUCE_LINUX
     setAlwaysOnTop (true);
     addToDesktop();
    #endif

     updateStoredBounds = true;
}

PluginWindow::~PluginWindow()
{
    stopTimer();
    updateStoredBounds = false;
    plugin.edit.flushPluginStateIfNeeded (plugin);
    setEditor (nullptr);
}

void PluginWindow::show()
{
    setVisible (true);
    stayInFront();
    toFront (false);
    setBoundsConstrained (getBounds());
}

/* in front of D4WN, not of other programs: a click into the song laid D4WN over it, and the window seemed closed (#562) */
void PluginWindow::stayInFront()
{
   #if JUCE_WINDOWS
    if (auto* main = mainPeerHook() ? mainPeerHook()() : nullptr; main != nullptr && getPeer() != nullptr && main != getPeer()) nativeOwner (getWindowHandle(), main->getNativeHandle());
   #elif JUCE_MAC
    setAlwaysOnTop (Process::isForegroundProcess());
    startTimer (400);
   #endif
}

void PluginWindow::setEditor (std::unique_ptr<te::Plugin::EditorComponent> newEditor)
{
    const bool keep = updateStoredBounds;
    updateStoredBounds = false;   /* a new editor starts at its own size: that is not the size to remember */
    const ScopeGuard back { [this, keep] { updateStoredBounds = keep; } };

    JUCE_AUTORELEASEPOOL
    {
        setConstrainer (nullptr);
        editor.reset();

        if (newEditor != nullptr)
        {
            editor = std::move (newEditor);
            setContentNonOwned (editor.get(), true);
        }

        setResizable (editor == nullptr || editor->allowWindowResizing(), false);

        if (editor != nullptr && editor->allowWindowResizing())
            setConstrainer (editor->getBoundsConstrainer());
    }
}

std::unique_ptr<Component> PluginWindow::create (te::Plugin& plugin)
{
    if (auto externalPlugin = dynamic_cast<te::ExternalPlugin*> (&plugin))
        if (externalPlugin->getAudioPluginInstance() == nullptr)
            return nullptr;

    std::unique_ptr<PluginWindow> w;

    {
        struct Blocker : public Component { void inputAttemptWhenModal() override {} };

        Blocker blocker;
        blocker.enterModalState (false);

       #if JUCE_WINDOWS && JUCE_WIN_PER_MONITOR_DPI_AWARE
        if (! isDPIAware (plugin))
        {
            ScopedDPIAwarenessDisabler disableDPIAwareness;
            w = std::make_unique<PluginWindow> (plugin);
        }
        else
       #endif
        {
            w = std::make_unique<PluginWindow> (plugin);
        }
    }

    if (w == nullptr || w->getEditor() == nullptr)
        return {};

    w->show();

    return w;
}

void PluginWindow::recreateEditor()
{
    setEditor (nullptr);
    if (auto* x = dynamic_cast<te::ExternalPlugin*> (&plugin)) Logger::writeToLog ("PLUGIN: opening the window of " + x->getName());
    setEditor (plugin.createEditor());
    if (auto* x = dynamic_cast<te::ExternalPlugin*> (&plugin)) Logger::writeToLog ("PLUGIN: " + x->getName() + " is open");
    if (auto* x = dynamic_cast<te::ExternalPlugin*> (&plugin); x != nullptr && editor != nullptr)
        for (auto* c : editor->getChildren()) if (auto* e = dynamic_cast<AudioProcessorEditor*> (c)) { PluginPhotos::get().opened (x->desc, *e); break; }      /* (the engine makes this component, not the struct above) */
    const bool keep = updateStoredBounds;
    updateStoredBounds = false;
    restoreSize();
    updateStoredBounds = keep;
}

void PluginWindow::recreateEditorAsync()
{
    setEditor (nullptr);

    Timer::callAfterDelay (50, [this, sp = SafePointer<Component> (this)]
                               {
                                   if (sp != nullptr)
                                       recreateEditor();
                               });
}

void PluginWindow::moved()
{
    if (updateStoredBounds)
    {
        plugin.windowState->lastWindowBounds = getBounds();
        plugin.edit.pluginChanged (plugin);
    }
}

//==============================================================================
class ExtendedUIBehaviour : public te::UIBehaviour
{
public:
    ExtendedUIBehaviour() = default;

    /* without these the engine never says which keys were played on the armed track: the notes did not show while
       recording */
    te::Edit* getCurrentlyFocusedEdit() override { return focusedEdit(); }
    te::Edit* getLastFocusedEdit() override      { return focusedEdit(); }

    std::unique_ptr<Component> createPluginWindow (te::PluginWindowState& pws) override
    {
        if (auto ws = dynamic_cast<te::Plugin::WindowState*> (&pws))
            return PluginWindow::create (ws->plugin);

        return {};
    }

    /* 1024 is what the engine asks for when it records, files get 256: the wave you see while you record (LiveWave.h) */
    std::unique_ptr<AudioThumbnailBase> createAudioThumbnail (int samples, AudioFormatManager& f, AudioThumbnailCache& c) override
    {
        if (samples == 1024) return std::make_unique<livewave::Wave> (samples, f, c);
        return UIBehaviour::createAudioThumbnail (samples, f, c);
    }

    void recreatePluginWindowContentAsync (te::Plugin& p) override
    {
        if (auto* w = dynamic_cast<PluginWindow*> (p.windowState->pluginWindow.get()))
            return w->recreateEditorAsync();

        UIBehaviour::recreatePluginWindowContentAsync (p);
    }
};
