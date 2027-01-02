/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* The three workspaces:
 *   BEAT  - FL Studio style: the channel rack (step sequencer) on top, the playlist below, split.
 *   TRACK - Cubase style: the arrangement with track headers on top, the key editor (piano roll) as the lower zone.
 *   MIX   - the mixer: one strip per track and the master, inserts with our plugins first. */
#pragma once
#include <thread>
#include "../Warp.h"
#include "HeadHand.h"
#include "PlayKeys.h"
#include "../MasterMind.h"
#include "Light.h"
#include "../MasterDsp.h"
#include "../Session.h"
#include "Theme.h"
#include "../PluginLibrary.h"
#include "Frame.h"
#include "Tour.h"
#include "SetupWindow.h"
#include "TrigStrip.h"
#include "BeatGrid.h"
#include "SongBar.h"
#include "Glide.h"
#include "SearchField.h"
#include "PanelPics.h"
#include "PluginPhotos.h"
#include "LiveStage.h"
#include "NewTrack.h"
#include "TemplateCard.h"
#include "PhoneCard.h"
#include "CrateView.h"

/* shared: what the views need from the window */
struct Host
{
    virtual ~Host() = default;
    virtual void showInstrumentMenu (std::function<void (const PluginDescription*)> picked) = 0;
    virtual void showEffectMenu (std::function<void (const PluginDescription&)> picked) = 0;
    virtual void askNewTrack() {}                    /* + TRACK: four tiles (NewTrack.h) */
    virtual void askInput (te::AudioTrack&) {}       /* a new audio track: which input is it */
    virtual void openAssist (te::AudioTrack&) {}      /* ASSIST in the inspector, for this channel */
};

void openPluginWindow (te::Plugin&);
/* D4WN draws the panel of these itself: they always dock */
inline bool hasOwnPanel (te::Plugin& p)
{
    return dynamic_cast<FourAmPlugin*> (&p) != nullptr || dynamic_cast<KitPlugin*> (&p) != nullptr || dynamic_cast<VoiceTunePlugin*> (&p) != nullptr || dynamic_cast<NoteFxPlugin*> (&p) != nullptr
        || dynamic_cast<te::InsertPlugin*> (&p) != nullptr;      /* an external synth */
}
te::Plugin* instrumentOf (te::AudioTrack&);
PopupMenu forgetMenu (Session&, std::function<void()> then = {});      /* TrackView.cpp: everything a controller was taught, to take back one by one */
te::Plugin* soundOf (te::AudioTrack&);      /* what makes its sound and has a panel: the K1T, its instrument, the synth on your desk */
/* plugins open inside D4WN (the lower zone) instead of a window of their own: the setting, and who docks them */
inline File uiSettingsFile() { return d4wnHome().getChildFile ("ui.txt"); }
/* a new instrument or effect opens at once (like Cubase); off when open-new.txt says 0 */
inline File openNewFile() { return d4wnHome().getChildFile ("open-new.txt"); }
inline bool& openNewInstrument() { static bool on = openNewFile().loadFileAsString().trim() != "0"; return on; }
inline void setOpenNewInstrument (bool on) { openNewInstrument() = on; openNewFile().getParentDirectory().createDirectory(); openNewFile().replaceWithText (on ? "1" : "0"); }
void openNew (te::AudioTrack*);   /* TrackView.cpp: a new instrument's panel opens at once */
void openNew (te::Plugin*);       /* and a new effect's */
inline bool& pluginsDocked() { static bool on = ! uiSettingsFile().loadFileAsString().contains ("docked=0"); return on; }
inline void setPluginsDocked (bool on) { pluginsDocked() = on; uiSettingsFile().getParentDirectory().createDirectory(); uiSettingsFile().replaceWithText (on ? "docked=1\n" : "docked=0\n"); }
/* drawing on the graphics card (OpenGL): off when the file no-gpu.txt exists - set by hand in SETUP or by itself
   after a crash inside a graphics driver (old Intel HD drivers crash in OpenGL) */
inline File noGpuFile() { return d4wnHome().getChildFile ("no-gpu.txt"); }
inline bool gpuDrawing() { return ! noGpuFile().existsAsFile(); }
inline void setGpuDrawing (bool on) { if (on) noGpuFile().deleteFile(); else { noGpuFile().getParentDirectory().createDirectory(); noGpuFile().replaceWithText ("off\n"); } }
/* how big everything is drawn, in percent (small screens, laptops): the whole of D4WN, its menus and the plugins in it */
inline File uiSizeFile() { return d4wnHome().getChildFile ("ui-size.txt"); }
constexpr int uiSizes[] = { 100, 110, 125, 150, 175, 200 };
/* nobody has chosen a size yet: Windows and macOS enlarge D4WN themselves, Linux only by whole numbers - with 140 % on a
   16" screen of 2560 x 1440 everything came out tiny. So there the size follows how fine the screen really is.
   dpi: dots per inch of the glass, scale: what the system already enlarges */
inline int uiSizeByDpi (double dpi, double scale)
{
    if (! (dpi > 100.0 && dpi < 400.0) || scale <= 0.0) return 100;   /* (projectors and some TVs tell nonsense) */
    const double want = jmin (150.0, 100.0 * dpi / (130.0 * scale));
    int best = 100;
    for (int p : uiSizes) if (std::abs (p - want) < std::abs (best - want)) best = p;
    return best;
}
inline int uiSizeByItself()
{
   #if JUCE_LINUX || JUCE_BSD
    if (auto* d = Desktop::getInstance().getDisplays().getPrimaryDisplay())
        return uiSizeByDpi (d->dpi, d->scale / (double) Desktop::getInstance().getGlobalScaleFactor());
   #endif
    return 100;
}
inline int uiSize() { return uiSizeFile().existsAsFile() ? jlimit (100, 200, uiSizeFile().loadFileAsString().getIntValue()) : uiSizeByItself(); }
constexpr int leastW = 1100, leastH = 640;               /* below that D4WN's own places run out */
/* the screen, measured at 100 % */
inline Rectangle<int> screenAt100 (const Component* on)
{
    auto& ds = Desktop::getInstance().getDisplays();
    auto* d = on != nullptr ? ds.getDisplayForRect (on->getScreenBounds()) : ds.getPrimaryDisplay();
    return d != nullptr ? (d->userArea.toFloat() * Desktop::getInstance().getGlobalScaleFactor()).toNearestInt() : Rectangle<int> (1920, 1040);
}
inline bool uiSizeFits (int percent, Rectangle<int> screen) { return percent <= 100 || (screen.getWidth() * 100 >= leastW * percent && screen.getHeight() * 100 >= leastH * percent); }
/* the biggest that fits, up to the one asked for: a song machine at home, a laptop on the road */
inline int uiSizeFor (int wanted, Rectangle<int> screen) { int best = 100; for (int p : uiSizes) if (p <= wanted && uiSizeFits (p, screen)) best = p; return best; }
void applyUiSize (Component* window, int percent);       /* TopBar.cpp */
/* the audio guard: this file exists while an audio interface is being opened (the start, the Audio and MIDI window).
   Found at the next start = D4WN died while opening it (an ASIO driver crash): it then starts with the default device. */
inline File audioOpeningFile() { return d4wnHome().getChildFile ("audio-opening.txt"); }
void installPluginSpaceHook (std::function<void()>);
void keysToD4wnOnly (bool);
class FloatPanel;
std::function<void (te::Plugin&)>& windowGoneHook();            /* MainView: a plugin's own window was closed */
std::function<ComponentPeer*()>& mainPeerHook();                /* MainView: D4WN's own window */
std::function<void (te::Plugin*)>& floatPluginHook();   /* MainView: open a plugin in a floating window */
std::function<bool (te::Plugin&)>& floatFrontHook();    /* MainView: it floats already: to the front with it (false: it does not) */   /* WinKeys.cpp: KEYS on - the note letters do not reach plugin windows */
void pollPluginSpace();   /* WinKeys.cpp: SPACE while a plugin window holds the focus */   /* Windows: Space is PLAY even inside a plugin's panel */
void removePluginSpaceHook();
inline std::function<bool (te::Plugin&)>& pluginDock() { static std::function<bool (te::Plugin&)> f; return f; }

/* Q alone, with Ctrl or with Alt: everybody's hands know another one (on a Mac Cmd + Q ends the program; AltGr + Q is @) */
inline bool isQuantizeKey (const KeyPress& k)
{
    const auto m = k.getModifiers(); if (CharacterFunctions::toLowerCase ((juce_wchar) k.getKeyCode()) != 'q' || m.isShiftDown()) return false;
   #if JUCE_MAC
    if (m.isCommandDown()) return false;
   #endif
    return ! (m.isCtrlDown() && m.isAltDown());
}
void addQuantizeGrids (PopupMenu&, Session&);            /* TopBar.cpp */
void laneNoteMenu (PopupMenu&, Session&, int lane);      /* BeatView.cpp */
void allNotesMenu (PopupMenu&, Session&);
std::unique_ptr<Component> makePluginFolders (te::Engine&, const File& crashFile);

/* a resizer bar that says when the user moved it */
struct ZoneBar : StretchableLayoutResizerBar
{
    using StretchableLayoutResizerBar::StretchableLayoutResizerBar;
    std::function<void()> onMoved;
    void hasBeenMoved() override { StretchableLayoutResizerBar::hasBeenMoved(); if (onMoved) onMoved(); }
    /* always to be seen: a line and a short grip in its middle, lit under the mouse */
    void paint (Graphics& g) override
    {
        const bool lit = isMouseOverOrDragging();
        auto r = getLocalBounds().toFloat();
        g.fillAll (theme::dark (0xff0c0d10));
        g.setColour (theme::GLOW.withAlpha (lit ? 0.9f : 0.22f));
        g.fillRect (r.withSizeKeepingCentre (r.getWidth(), lit ? 2.0f : 1.0f));
        auto grip = r.withSizeKeepingCentre (64.0f, 6.0f);
        g.setColour (theme::dark (0xff0c0d10)); g.fillRect (grip.expanded (8, 1));
        g.setColour (theme::GLOW.withAlpha (lit ? 1.0f : 0.6f));
        for (float dy : { -2.0f, 2.0f }) g.fillRoundedRectangle (grip.withSizeKeepingCentre (64.0f, 1.5f).translated (0, dy), 0.75f);
    }
};

/* in the display, only while a track is on SOLO: which one, and a click hears every track again. The S itself can be
   far down in a long song, and a song saved with it on opened silent */
class SoloLamp : public Component, public SettableTooltipClient
{
public:
    explicit SoloLamp (Session& se) : s (se) { setMouseCursor (MouseCursor::PointingHandCursor); setVisible (false); }
    void look (bool room)   /* the top bar's clock asks */
    {
        const auto names = s.soloed();
        if (names != shown)
        {
            shown = names;
            setTooltip ("SOLO: only " + names.joinIntoString (", ") + (names.size() > 1 ? " play" : " plays") + ", everything else is silent. Click: SOLO off");
            repaint();
        }
        if (const bool on = room && names.size() > 0; on != isVisible()) { setVisible (on); if (auto* p = getParentComponent()) p->repaint (getBounds().expanded (8)); }
    }
    void paint (Graphics& g) override
    {
        g.setColour (isMouseOver() ? theme::WARN.brighter (0.25f) : theme::WARN);
        g.fillRoundedRectangle (getLocalBounds().toFloat(), 2.0f);
        g.setColour (Colour (0xff140c00));
        g.setFont (theme::font (10.0f));
        g.drawFittedText (shown.size() == 1 ? "SOLO: " + shown[0] : "SOLO: " + String (shown.size()) + " TRACKS", getLocalBounds().reduced (6, 0), Justification::centredLeft, 1, 0.8f);
    }
    void mouseEnter (const MouseEvent&) override { repaint(); }
    void mouseExit (const MouseEvent&) override { repaint(); }
    void mouseUp (const MouseEvent& e) override { if (getLocalBounds().contains (e.getPosition())) { s.soloOff(); look (true); } }
private:
    Session& s;
    StringArray shown;
};

/* ------------------------------------------------------------------------------- top bar --- */
/* the time signature's menu (TopBar.cpp) */
void timeSigMenu (PopupMenu&, Session&, double beat, bool fromDisplay);

class TopBar : public Component, public DragAndDropTarget, private Timer
{
public:
    TopBar (Session&);
    std::function<void (int)> onView;
    /* a dragged clip over TRACK or LIVE opens that view: the drop goes on there */
    bool isInterestedInDragSource (const SourceDetails& d) override { return d.description.toString().startsWith ("clip:"); }
    void itemDragMove (const SourceDetails&) override;
    void itemDropped (const SourceDetails&) override {}
    std::function<void()> onOpenPlugin;   /* FILE > Open a plugin file */
    std::function<void()> onPlugins, onNew, onOpen, onSave, onSetup, onMode, onBug, onChords;
    std::function<bool()> chordsShown;
    std::function<bool (int)> lit;       /* which view button is lit (BEAT and MIX are tabs of TRACK) */
    int sepX = -1;
    std::function<bool (int)> zoneShown, zoneHere;      /* 0 LEFT the inspector, 1 BOTTOM, 2 RIGHT the instruments: open? is there one in this room? */
    std::function<void (int)> onZone;
    /* the transport, at the bottom over the help line (asked for, as in Cubase): the same buttons' owner, another place */
    struct Dock : Component
    {
        TopBar& o; explicit Dock (TopBar& t) : o (t) {}
        void paint (Graphics& g) override { o.paintDock (g); }
        void resized() override { o.layDock(); }
        void mouseDown (const MouseEvent& e) override { o.dockDown (e); }
        void mouseDrag (const MouseEvent& e) override { o.dockDrag (e); }
        void mouseDoubleClick (const MouseEvent& e) override { o.dockDouble (e); }
    } dock { *this };
    static int tall (int window) { return window < 820 ? 44 : 52; } static int dockTall (int window) { return window < 820 ? 44 : 54; }      /* (a laptop: the song needs the room) */
    Rectangle<int> middleArea() const { return middle; }      /* free for the tools of the room one is in */
    void paintDock (Graphics&); void layDock(); void dockDown (const MouseEvent&); void dockDrag (const MouseEvent&); void dockDouble (const MouseEvent&);
    void zonesChanged() { int i = 0; for (auto* b : { &paneL, &paneB, &paneR }) { b->setEnabled (! zoneHere || zoneHere (i)); ++i; b->repaint(); } }
    void applyMode();
    int view = 0;
    void paint (Graphics&) override;
    void resized() override;
private:
    Session& s;
    CapButton play { "PLAY", 11 }, stop { "STOP", 12 }, rec { "REC", 13 }, pre { "PRE", 17 }, loop { "LOOP", 14 }, rewind { "", 15 }, click { "CLICK", 16 }, autoW { "AUTO", 18 }, keysBtn { "KEYS", 22 }, capBtn { "CAPTURE", 26 }, autoQ { "AUTO Q", 28 }, duckBtn { "DUCK", 30 }, undoBtn { "UNDO", 19 }, redoBtn { "REDO", 20 }, fullBtn { "FULL", 27 };
    CapButton recMore { "", 29 }, playMore { "", 44 }, stopMore { "", 45 }, preMore { "", 46 }, clickMore { "", 47 }, autoQMore { "", 31 }, duckMore { "", 48 }, autoMore { "", 49 };      /* the arrows */
    PopupMenu playMenu(); PopupMenu stopMenu(); PopupMenu recMenu(); PopupMenu preMenu(); PopupMenu clickMenu(); PopupMenu quantMenu(); PopupMenu autoMenu();
    int chipsShown = 0; String gridShown;
    int chipMask() const;                /* DUCK, PRE, AUTO Q, AUTO, KEYS: which ones are on */
    int chipsHere() const { return chipMask() | (VoiceDuck::isKept() ? 1 : 0); }      /* ... and whether DUCK is there */
    PopupMenu duckMenu();                /* VOICE DUCK: on, which microphone, how far down */
    bool duckLit = false;
    friend struct ToolsTest; friend struct DocPics; friend struct TakesTest; friend struct NotesTest; friend struct FadersTest; friend struct CrackleTest; friend struct BarsTest; friend struct PhotosTest;
    Array<double> taps;
public:
    void tap();
    void capture();   /* MIDI CAPTURE: the last thing played becomes a clip, the answer shows in the display */
    void typeBpm();
    /* the display counts bars, or minutes and seconds (right-click it) */
    static String clockText (double seconds, bool tenths = true);
    SoloLamp solo { s };
    void positionMenu();
    void press (const String& name) { for (auto* b : { &autoQ, &keysBtn, &autoW, &fullBtn, &rewind, &duckBtn }) if (b->text == name && b->onClick) b->onClick(); }   /* Ctrl+K: on a narrow window they are not there */
    std::function<void()> onQuantize;      /* Q: the notes in NOTES, or the picked clips */
    std::function<void()> onSaveAs;
    std::function<void (bool presets)> onPack;
    std::function<void()> onTemplate;
    std::function<void (bool stems)> onExport;
    std::function<void (const File&)> onRestore;
private:
    String toast;
    uint32 toastUntil = 0;
    CapButton beat { "BEAT", 21 }, track { "TRACK", 22 }, mix { "MIX", 23 }, rig { "RIG", 24 }, live { "LIVE", 25 };
    CapButton bug { "", 37 }, chordsBtn { "CHORDS", 38 }, mode { "PRO", 36 }, fileMenu { "FILE", 32 }, setupMenu { "SETUP", 35 };
    CapButton paneL { "", 41 }, paneB { "", 42 }, paneR { "", 43 };
    Rectangle<float> display, bpmArea, posArea, sigArea;      /* in the dock */
    std::vector<Rectangle<int>> groups, dockGroups; Rectangle<int> middle;
    double dragBpm = 0;
    double shownBeat = -1, shownBpm = -1;
    void timerCallback() override
    {
        solo.look (toastUntil == 0);
        auto b = s.beatsNow(), t = s.bpm();
        if (b != shownBeat || t != shownBpm || toastUntil != 0) { shownBeat = b; shownBpm = t; dock.repaint (display.toNearestInt().expanded (4)); }
        if (toastUntil != 0 && Time::getMillisecondCounter() > toastUntil) toastUntil = 0;
        play.repaint(); rec.repaint();
        if (chipsHere() != chipsShown || gridShown != Session::gridName (s.autoQuantizeGrid())) { layDock(); dock.repaint(); }
        if (const bool d = VoiceDuck::down; d != duckLit) { duckLit = d; duckBtn.light = d ? theme::WARN : theme::GLOW; duckBtn.repaint(); }      /* it hears you */
        /* BEAT is a tab of TRACK: when the lit one changes (also from the DRUMS tab below), repaint all of them,
           or a button keeps half of its old glow */
        int mask = 0, bit = 0;
        for (auto* b : { &beat, &track, &mix, &rig, &live }) mask |= (b->lit() ? 1 : 0) << bit++;
        if (mask != litMask) { litMask = mask; for (auto* b : { &beat, &track, &mix, &rig, &live }) b->repaint(); }
    }
    int litMask = -1;
};

/* --------------------------------------------------------------------------- arrangement --- */
class Arrange : public DragAndDropTarget, public FileDragAndDropTarget, public Component, public TooltipClient, private Timer, private ChangeListener, private ValueTree::Listener
{
public:
    friend struct TakesTest; friend struct NotesTest; friend struct FadersTest; friend class TrackView; friend struct CrackleTest; friend struct CrateTest; friend struct ToolsTest; friend struct DocPics;            /* src/TestTakes.h */
    String getTooltip() override { return tip; }
    void repaint() { changed = true; Component::repaint(); }      /* something looks different now: the strips too */
    int headsDrawn = 0, headsLeft = 0;      /* (tests) */
    Arrange (Session&, Host&);
    void mouseMove (const MouseEvent&) override;
    ~Arrange() override;
    bool compact = false;               /* in BEAT: smaller rows, no record buttons */
    /* the tools, keys 1-8 like Cubase */
    enum Tool { select = 1, range, split, glue, erase, zoom, mute, draw, hand = 10, pull, tint };      /* (9 is NOTES' line) */
    static const std::vector<int>& allTools();                         /* as they stand in the bar */
    static bool isTool (int t) { return std::find (allTools().begin(), allTools().end(), t) != allTools().end(); }
    static int toolOfKey (const KeyPress&);                            /* 1-8 like Cubase, 9 the hand, 0 WARP; -1: none */
    Colour paintColour() const;  void setPaintColour (Colour);        /* what COLOUR paints with; transparent: the track's own */
    int tool = select;
    void setTool (int);
    std::function<void()> onTool;
    static void toolIcon (Graphics&, int tool, Rectangle<float>, Colour);
    static String toolName (int tool);
    void zoomAt (float x, float factor);
    void resized() override;
    String scrollSelfTest();
    void demoRows();
    double viewLeft() const { return scrollBeats; } float headPlace() const { return headX(); } int stripsDrawn() const { return reel.drawn; } double paintCost() const { return screen.average(); }   /* tests */
    void fitSong();                       /* FULL: the whole song from its start to its end, back at the top */
    static void fitShown();               /* FULL in the top bar: every arrangement on screen */
    void paint (Graphics&) override;
    void mouseDown (const MouseEvent&) override;
    void mouseDrag (const MouseEvent&) override;
    void mouseUp (const MouseEvent&) override;
    void mouseDoubleClick (const MouseEvent&) override;
    void mouseWheelMove (const MouseEvent&, const MouseWheelDetails&) override;
    bool keyPressed (const KeyPress&) override;
    bool isInterestedInDragSource (const SourceDetails& d) override { return d.description.toString().startsWith ("inst:") || d.description.toString().startsWith ("crate:") || d.description.toString().startsWith ("fx:") || d.description.toString().startsWith ("clip:"); }
    void itemDropped (const SourceDetails&) override;
    void itemDragMove (const SourceDetails& d) override { dropRow = rowAt (d.localPosition.y); if (d.description.toString().startsWith ("crate:")) crateOver (d); repaint(); }
    void crateOver (const SourceDetails&);      /* a loop from the CRATE: where it will lie */
    void itemDragExit (const SourceDetails&) override { dropRow = -2; dropBeat = -1; dropLen = -1; dropSig = {}; repaint(); }
private:
    int dropRow = -2; String dropSig; te::EditItemID dropHome;
    Session& s;
    Host& host;
    float pxPerBeat = 22.0f; double scrollBeats = 0;
    int scrollY = 0;
    /* BEAT borrows these hands: an unseen Arrange with BEAT's own geometry moves, cuts, copies and draws there exactly as here */
    friend class BeatGrid;
    struct Borrowed { int timeH = 0, end = 0; struct Row { int y, h, bottom; }; std::vector<Row> rows; };
    std::optional<Borrowed> geo;
    static constexpr int arrH = 22;
    int headerW = 232;
    int coveredBelow = 0;                /* a plugin's panel stands on the song: so much room under the last track, that every one can be pulled out from behind it */
    /* from the top: the scroll bar (not in the small one in BEAT), the ruler down to timeH, the arranger lane, the chord lane */
    int timeH() const { return geo ? geo->timeH : compact ? 26 : barW() + 44; }   /* room to click above the loop */
    int chordY() const { return timeH() + arrH; }
    int rulerH() const { return chordY() + 22; }
    int chordAt (Point<float>) const;
    Rectangle<float> chordRect (const Session::Chord&) const;
    void chordMenu (int index);
    Rectangle<float> sectionRect (te::Clip&) const;
    te::Clip* sectionAt (Point<float>) const;
    /* ArrangeScroll.cpp: the scroll bars, a height for every track, zoom */
    static constexpr int minRow = 28, normalRow = 58, maxRow = 260;
    static constexpr float minPx = 0.5f, maxPx = 300.0f;   /* a beat's width: a whole live set ... single 64ths */
    SongBar hBar { false }, vBar { true };
    void setupBars();
    void syncBars();
    void clampScroll();
    int barW() const { return compact ? 0 : (int) SongBar::thick; }
    float viewW() const;
    int viewH() const;
    double songEnd() const;
    int contentH() const;
    void zoomAround (float x, float factor);
    void zoomKeys (float factor);
    int rowH (int i) const;                     /* its own, kept with the song */
    void setRowH (te::AudioTrack&, int);
    void setAllRows (int);
    void scaleRows (float factor, int y);
    int rowEdgeAt (Point<float>) const;
    int edgeRow = -1, edgeH = 0;                /* a header's lower edge in the hand */
    void dragRowEdge (const MouseEvent&);
    PopupMenu heightMenu (te::AudioTrack&);
    Rectangle<int> lanes() const { return getLocalBounds().withTrimmedLeft (headerW).withTrimmedTop (rulerH()).withTrimmedRight (barW()); }
    /* rows: each track, with its automation lane under it when shown (A on the header) */
    static constexpr int autoH = 66;
    bool autoShown (te::AudioTrack& t) const { return ! compact && ! geo && (bool) t.state.getProperty ("d4wnAuto", false); }
    int laneH (int i) const { if (known (i)) return rowsNow->lane[(size_t) i]; auto* t = s.tracks()[i]; return t != nullptr && ! hidden (i) && autoShown (*t) ? autoH : 0; }
    /* GROUPS: a header row above the first member; a closed group hides its members */
    static constexpr int groupH = 28;
    /* groups can sit inside groups: a track's chain of groups, outermost first */
    Array<te::FolderTrack*> chainOf (int i) const { auto* t = s.tracks()[i]; return t != nullptr ? s.groupChain (*t) : Array<te::FolderTrack*>(); }
    bool groupShown (te::FolderTrack& g) const { for (auto* a : s.groupChain (g)) if (s.groupClosed (*a)) return false; return true; }
    /* where every row is, looked up once for a whole picture (else each clip asks for all the tracks above it, again and again) */
    struct Rows { std::vector<int> block, top, h, lane, take; std::vector<char> gone; };
    const Rows* rowsNow = nullptr;             /* only while a picture is drawn */
    bool known (int i) const { return rowsNow != nullptr && isPositiveAndBelow (i, (int) rowsNow->top.size()); }
    Rows allRows() const;
    bool hidden (int i) const { if (known (i)) return rowsNow->gone[(size_t) i] != 0; if (geo) return false; for (auto* g : chainOf (i)) if (s.groupClosed (*g)) return true; return false; }
    /* the groups whose header row comes right before track i (it is their first track), outermost first */
    Array<te::FolderTrack*> headsBefore (int i) const
    {
        Array<te::FolderTrack*> out;
        auto here = chainOf (i), before = i > 0 ? chainOf (i - 1) : Array<te::FolderTrack*>();
        for (auto* g : here) if (! before.contains (g)) out.add (g);
        return out;
    }
    te::FolderTrack* headBefore (int i) const { auto h = headsBefore (i); return h.isEmpty() ? nullptr : h.getFirst(); }
    int shownHeads (int i) const { int n = 0; for (auto* g : headsBefore (i)) if (groupShown (*g)) ++n; return n; }
    int blockTop (int i) const   /* where track i's group headers (if any) begin */
    {
        if (known (i)) return rowsNow->block[(size_t) i];
        if (geo) return isPositiveAndBelow (i, (int) geo->rows.size()) ? geo->rows[(size_t) i].y : geo->end;
        int y = rulerH() - scrollY;
        for (int j = 0; j < i; ++j) { y += shownHeads (j) * groupH; if (! hidden (j)) y += rowH (j) + laneH (j) + takeH (j); }
        return y;
    }
    int rowTop (int i) const { if (known (i)) return rowsNow->top[(size_t) i]; return blockTop (i) + (geo ? 0 : shownHeads (i) * groupH); }
    Rectangle<int> rowOf (int i) const { return { 0, rowTop (i), getWidth(), hidden (i) ? 0 : rowH (i) }; }
    Rectangle<int> groupRect (te::FolderTrack&) const;
    te::FolderTrack* groupAt (int y) const;
    Rectangle<float> groupButton (te::FolderTrack& g, int which) const   /* 0 open/close, 1 mute, 2 solo */
    {
        auto r = groupRect (g).toFloat();
        if (which == 0) return { 8.0f + (float) s.groupChain (g).size() * 5.0f, r.getCentreY() - 9.0f, 18.0f, 18.0f };
        return { (float) headerW - (which == 1 ? 66.0f : 36.0f), r.getCentreY() - 10.0f, 26.0f, 20.0f };
    }
    void groupMenu (te::FolderTrack&);
    /* TAKES (Cubase's lanes): overlapping clips of a track, each in its own lane under it; click a take to comp it in */
    static constexpr int takeRowH = 26;
    std::vector<std::vector<te::Clip*>> takeLanes (int i) const;
    int takeH (int i) const;
    Rectangle<int> takeArea (int i) const { return { headerW, rowTop (i) + rowH (i) + laneH (i), getWidth() - headerW, takeH (i) }; }
    te::Clip* takeAt (Point<int>) const;
    /* dragged over a take: only that stretch of it plays. A click: the piece under the mouse */
    te::EditItemID takeHand; double takeA = 0, takeB = 0; bool takeMoved = false;
    te::EditItemID takePicked;                        /* the take clicked last: Del deletes it */
    te::Clip* takeOfHead (Point<int>, bool* onX = nullptr) const;   /* the name TAKE n on the left, its x */
    Rectangle<float> takeX (int i, int lane) const { auto a = takeArea (i); return { (float) headerW - 34.0f, (float) a.getY() + 2.0f + (float) lane * takeRowH + 1.0f, 20.0f, (float) takeRowH - 6.0f }; }
    void takeMenu (te::Clip&);
    bool dropNew = false;                             /* clips held under the last track: letting go makes a new one */
    int patRow = -1;                                  /* a pattern held over this other track: there it becomes notes */
    bool lowerWasOpen = false;                        /* before the first of two clicks on a track's name */
public:
    std::function<bool()> lowerOpen, synthShown; std::function<void (bool, te::AudioTrack*)> openLower;      /* TrackView: the panel below */
    std::function<void (te::Clip&, bool open)> clipTouched;      /* clicked: an open NOTES shows this one; double-clicked: NOTES opens */
    std::function<bool (te::AudioTrack&)> soundOpen; std::function<void (te::AudioTrack&)> pressSound;
    Rectangle<float> soundChip (int row) const;      /* the small synth in the header, in front of the instrument's name: opens and closes its panel */
private:
    Rectangle<int> laneOf (int i) const { return { 0, rowTop (i) + rowH (i), getWidth(), laneH (i) }; }
    Rectangle<float> autoChip (int i) const { if (geo) return {}; auto r = rowOf (i); return { (float) (headerW - 10 - headerButtons (i) * headStep (i) - 24), (float) r.getCentreY() - 11.0f, 22.0f, 22.0f }; }
    te::AutomatableParameter* autoParam (te::AudioTrack&) const;
    void autoMenu (te::AudioTrack&);
    int autoRow = -1, autoPoint = -1;
    int penRow = -1; double drawLast = 0;             /* the pencil drawing a curve in a lane */
    void drawAuto (int row, Point<float> p, bool first);
    /* after AUTO wrote while playing: the lane of what was written opens under its track */
    bool autoWasPlaying = false;
    std::map<te::AutomatableParameter*, int> autoBefore;
    void watchAutomation();
    int autoAt (int row, Point<float>) const;
    Rectangle<int> addButton() const;
    float beatToX (double b) const { return (float) headerW + (float) (b - scrollBeats) * pxPerBeat; }
    double xToBeat (float x) const { return scrollBeats + (x - (float) headerW) / pxPerBeat; }
    int rowAt (int y) const;
    bool isInterestedInFileDrag (const StringArray& files) override
    {
        for (auto& f : files) if (Session::isPluginFile (File (f)) || Session::isAudioFile (File (f)) || Session::isMidiFile (File (f))) return true;
        return false;
    }
    /* a file on the mouse lands exactly where the mouse is (on the grid while SNAP is on); before you let go you see it there */
    void fileDragMove (const StringArray&, int x, int y) override;
    void fileDragExit (const StringArray&) override { dropRow = -2; dropBeat = -1; dropLen = -1; repaint(); }
    void filesDropped (const StringArray& files, int x, int y) override;
    static int& dropAnswer() { static int a = -1; return a; }     /* tests: 1 mono, 2 stereo, instead of the question */
    double dropBeat = -1, dropLen = -1; String dropName;
    double fileBeat (int x) const { return x > headerW ? jmax (0.0, snapX ((float) x, false)) : 0.0; }
    bool needsTrack (int row) const { auto* t = row >= 0 ? s.tracks()[row] : nullptr; return t == nullptr || s.isRack (*t) || Session::isInstrumentTrack (*t); }
    te::Clip* clipAt (Point<int>, te::AudioTrack*) const;
    Rectangle<float> clipRect (te::Clip&, int row) const;
    float fadeW (te::Clip&, bool fadeIn) const;
    Rectangle<float> headerButton (int row, int which) const;   /* 0 mute, 1 solo, 2 record */
    int headerButtons (int row) const;
    int headStep (int row) const { return headerButtons (row) > 3 ? 27 : 32; }     /* four of them stand a little closer */

    std::map<te::EditItemID, std::unique_ptr<te::SmartThumbnail>> thumbs;
    te::Clip::Ptr dragClip;
    double dragStartBeat = 0, dragOffset = 0;
    std::vector<te::AudioTrack*> dragHome;                      /* and on which track, for a drag that leaves for LIVE */
    bool handedOver = false;
    bool dragToLive (const MouseEvent&);
    std::vector<std::pair<te::Clip::Ptr, double>> dragStarts;   /* every selected clip and where it began */
    bool dragCopied = false, banding = false;
    Line<int> band;
    /* what a drag does: move clips, a clip's left / right edge, a section or a chord (body or edges) */
    enum class Grab { none, clips, clipL, clipR, sec, secL, secR, chord, chordL, chordR, fadeIn, fadeOut, gain };
    double fadeStart = 0; float gainStart = 0;   /* audio clips: fade handles in the top corners, gain in the top middle (Cubase) */
    Grab grab = Grab::none;
    int headerDrag = -1, headerDropAt = -1;
    std::vector<std::tuple<te::Clip::Ptr, double, double>> grabClips;   /* clip, start, end (beats) */
    te::Clip::Ptr grabSec;
    int grabChord = -1;
    double grabStart = 0, grabEnd = 0, grabOffset = 0;
    String tip;
    Grab grabAt (Point<float>, te::Clip** clip = nullptr, te::Clip** sec = nullptr, int* chord = nullptr) const;
    Rectangle<float> snapChip() const { return { 10, 4, 58, 19 }; }
    Rectangle<float> gridChip() const { return { 72, 4, 64, 19 }; }
    double snapX (float x, bool fine) const { const double b = xToBeat (x); return fine ? b : s.snapBeat (b); }
    void gridMenu();
public:
    void rulerMenu (double beat);       /* BEAT's ruler has the same one */
    Rectangle<float> sigFlag (const bars::Change& c) const { return { beatToX (c.start) + (compact ? 24.0f : 32.0f), (float) barW() + (compact ? 4.0f : 11.0f), 31.0f, 14.0f }; }
private:
    double rulerDown = 0, loopA = 0, loopB = 0;
    bool loopMoves = false;
    int loopGrab = 0;   /* 1 left edge, 2 right edge, 3 the whole loop */
    HeadHand headHand; bool headHot = false, passHead = false;      /* the playhead in the hand, under the mouse; a click that goes on to what lies behind it */
    bool onHead (Point<float>) const;
    void glideHead (bool atOnce = false);                  /* a picture of the zoom around it */
    Rectangle<float> loopBar() const
    {
        auto lr = s.edit->getTransport().getLoopRange();
        const float x0 = beatToX (s.edit->tempoSequence.toBeats (lr.getStart()).inBeats()), x1 = beatToX (s.edit->tempoSequence.toBeats (lr.getEnd()).inBeats());
        return { x0, (float) timeH() - 10.0f, jmax (0.0f, x1 - x0), 9.0f };
    }
    void clipMenu();
    /* tool state: a range over tracks, a clip being drawn, clips swept by the eraser / mute tool, a stretch */
    double rangeA = 0, rangeB = 0, rangeAnchor = 0; int rangeR0 = -1, rangeR1 = -1; bool ranging = false;
    bool hasRange() const { return rangeR0 >= 0 && rangeB > rangeA + 1.0e-6; }
    Array<te::AudioTrack*> rangeTracks() const;
    void rangeMenu();
    int drawRow = -1; double drawA = 0, drawB = 0;
    std::vector<te::EditItemID> swept; bool sweepMute = true, sweeping = false;
    bool stretching = false; te::Clip::Ptr stretchClip; double stretchLen = 0;
    /* WARP: a moment of a recording in the hand (src: in the recording, from / to: where it lies), and the one under the mouse */
    struct WarpHand { te::Clip::Ptr clip; double src = 0, from = 0, to = 0; bool fresh = false, moved = false; void drop() { *this = {}; } } warpHand;
    te::EditItemID warpOver; double warpAt = -1; bool warpPin = false;
    bool warpSpot (te::AudioClipBase&, float x, double& src, double& at) const;      /* true: a pin that is there already */
    std::vector<warp::Pin> warpNow (te::AudioClipBase&) const;                        /* with the one in the hand */
    void warpDown (te::Clip*, const MouseEvent&); void warpMenu (te::Clip*);
    void paintPins (Graphics&, te::AudioClipBase&, Rectangle<float> body);
    bool handOn = false; double handBeats = 0; int handY = 0;                         /* the HAND (or the middle button) has the song */
    Rectangle<float> allSwitch (int) const;                                           /* over the tracks: MUTE, SOLO, READ, WRITE for all of them */
    int allOver = -1; int allAt (Point<float>) const; void paintAll (Graphics&); void pressAll (int); String allTip (int) const;
    void sweep (Point<int>);
    String note; uint32 noteUntil = 0;
public:
    void say (const String& m) { note = m; noteUntil = Time::getMillisecondCounter() + 3500; repaint(); }
private:
public:
    static MouseCursor toolCursor (int tool);
    void paintOverChildren (Graphics& g) override
    {
        if (dropRow > -2)
        {
            auto rr = (dropRow >= 0 && dropRow < s.tracks().size() ? rowOf (dropRow) : addButton()).toFloat();
            g.setColour (theme::GLOW.withAlpha (0.10f)); g.fillRect (rr);
            if (dropBeat >= 0)
            {
                /* the sample as it will lie there; without a track of its own under the mouse: the new one */
                const bool fresh = dropSig.isEmpty() && needsTrack (dropRow);
                if (fresh && dropRow < s.tracks().size()) rr = { 0.0f, (float) (rowTop (dropRow) + rowH (dropRow) + laneH (dropRow) + takeH (dropRow)) - 3.0f, (float) getWidth(), 34.0f };
                else if (fresh) rr = { 0.0f, (float) rowTop (s.tracks().size()) + 4.0f, (float) getWidth(), 40.0f };
                const float x0 = jmax ((float) headerW, beatToX (dropBeat));
                auto c = Rectangle<float> (x0, rr.getY() + 2.0f, jmax (6.0f, (float) jmax (0.25, dropLen) * pxPerBeat), rr.getHeight() - 4.0f);
                g.setColour (theme::dark (0xff0a1014).withAlpha (0.85f)); g.fillRect (c);
                g.setColour (theme::GLOW.withAlpha (0.35f)); g.fillRect (c);
                g.setColour (theme::GLOW); g.drawRect (c, 1.5f);
                theme::print (g, (fresh ? "NEW TRACK   " : "") + dropName, c.withWidth (jmax (c.getWidth(), 360.0f)).reduced (8.0f, 0.0f), Justification::centredLeft, 12.0f, theme::TEXT);
            }
            g.setColour (theme::GLOW); g.drawRect (rr, 1.5f);
        }
        if (headerDropAt >= 0)
        {
            const float y = (float) rowTop (headerDropAt);
            g.setColour (theme::GLOW);
            g.fillRect (0.0f, y - 1.5f, (float) getWidth(), 3.0f);
        }
        if (! banding) return;
        auto r = Rectangle<int> (band.getStart(), band.getEnd()).toFloat();
        g.setColour (theme::GLOW.withAlpha (0.12f)); g.fillRect (r);
        g.setColour (theme::GLOW.withAlpha (0.8f)); g.drawRect (r, 1.0f);
    }
private:
    bool draggingRuler = false;
    bool rulerZoom = false;            /* Cubase: drag in the ruler, up/down zooms, left/right moves the song */
    double zoomAnchor = 0;
    float zoomPx = 8;

    void paintClip (Graphics&, te::Clip&, Rectangle<float>, bool selected);
    double shownBeat = -1;
    /* repaint only while something moves: no GUI load when nothing plays */
    /* what is being played in while REC runs: drawn live on its track, before the take becomes a clip */
    struct LiveNote { te::AudioTrack* t; int note; double from, to; };
    std::vector<LiveNote> live;
    double recFrom = -1;
    void liveKeys (te::AudioTrack* t, const Array<int>& on, const Array<int>& off)
    {
        if (t == nullptr || ! s.edit->getTransport().isRecording()) return;
        const double b = s.beatsNow();
        for (auto n : off) for (auto& l : live) if (l.t == t && l.note == n && l.to < 0) l.to = b;
        for (auto n : on) if (live.size() < 4000) live.push_back ({ t, n, b, -1 });
        repaint();
    }
    struct KeyWatch : te::MidiInputDevice::MidiKeyChangeDispatcher::Listener
    {
        Arrange& a;
        SharedResourcePointer<te::MidiInputDevice::MidiKeyChangeDispatcher> d;
        explicit KeyWatch (Arrange& x) : a (x) { d->listeners.add (this); }
        ~KeyWatch() override { d->listeners.remove (this); }
        void midiKeyStateChanged (te::AudioTrack* t, const Array<int>& on, const Array<int>&, const Array<int>& off) override { a.liveKeys (t, on, off); }
    } keyWatch { *this };
    void paintLive (Graphics&);
    bool paintLiveWave (Graphics&, int row);
    livewave::Fresh fresh;
    /* ArrangeGlow.cpp */
    void eachMark (te::Clip&, Rectangle<float> r, Rectangle<float> body, const std::function<void (double start, double len, Rectangle<float>)>&) const;
    void paintGlow (Graphics&);
    void timerCallback() override
    {
        auto b = s.beatsNow();
        const bool rec = s.edit->getTransport().isRecording();
        if (rec && (recFrom < 0 || b < recFrom - 0.01)) { recFrom = b; live.clear(); }   /* new take, or the loop came round */
        if (! rec && recFrom >= 0) { recFrom = -1; live.clear(); repaint(); }
        if (noteUntil != 0 && Time::getMillisecondCounter() > noteUntil) { noteUntil = 0; repaint(); }
        if (geo) return;
        watchAutomation();
        if (isShowing()) syncBars();
        if (s.edit->getTransport().isPlaying() && ! compact) { screen.backup(); return; }
        if (clock.playing) { clock.playing = false; follower.rest(); repaint(); }
        if (b == shownBeat) return;
        shownBeat = b;
        repaint();
    }
    void changeListenerCallback (ChangeBroadcaster*) override { repaint(); }
    /* ArrangeGlow.cpp: one picture while the song plays, right when the screen wants the next one */
    Reel reel;
    SongClock clock; Follow follower;
    ScreenBeat screen { *this };
    bool changed = true, headFresh = false; uint32 freshAt = 0;
    ValueTree watched;
    void frame (double dt);
    void paintLanes (Graphics&, Rectangle<int> lane);
    void paintHints (Graphics&);
    double playBeat() const { return clock.playing ? clock.beat : s.beatsNow(); }
    float headX() const { if (headHand.stands() && ! (headHand.moved && clock.playing)) return headHand.place(); return clock.playing && follower.locked ? (float) headerW + std::round (viewW() * 0.5f) : beatToX (playBeat()); }
    void touched (const ValueTree& v) { if (! v.hasType (te::IDs::TRANSPORT)) changed = true; }
    void valueTreePropertyChanged (ValueTree& v, const Identifier&) override { touched (v); }
    void valueTreeChildAdded (ValueTree& v, ValueTree&) override { touched (v); }
    void valueTreeChildRemoved (ValueTree& v, ValueTree&, int) override { touched (v); }
    void valueTreeChildOrderChanged (ValueTree& v, int, int) override { touched (v); }
};

inline double beatOf (te::Edit& e, te::TimePosition t) { return e.tempoSequence.toBeats (t).inBeats(); }

/* the knobs of a track as a menu (the automation lanes of TRACK and of the note editor) */
void addKnobs (PopupMenu&, te::AudioTrack&, te::AutomatableParameter* shown, const std::function<std::function<void()> (te::Plugin*, te::AutomatableParameter*)>& pick);

/* ---------------------------------------------------------------------------- piano roll ---
   NoteEditor.cpp: the picture and editing the selected notes. NoteHands.cpp: the tools, the mouse, scrolling and zoom.
   NoteLanes.cpp: velocity, controllers and automation under the notes. It behaves like Cubase's Key Editor. */
class PianoRoll : public Component, public TooltipClient, private Timer, private ChangeListener
{
public:
    friend struct NotesTest; friend struct FadersTest;             /* src/TestNotes.h */
    bool ghosts() const { return (bool) s.edit->state.getProperty ("d4wnGhosts", false); }      /* in the song */
    void toggleGhosts();
    void eachGhost (const std::function<void (double, te::MidiNote&, Colour)>&) const;
    void fitNow() { fitToClip(); }      /* (tests: nothing is showing there) */
    Rectangle<int> ghostButton() const { return ghostBtn; }
    int heldKey() const { return keyDown; }
    int shownKey() const { return litKey(); }      /* (tests) */
    bool glows (int note) const { return note >= 0 && note < 128 && glowing[(size_t) note]; }
    Rectangle<float> placeOf (te::MidiNote& n) const { return { beatToX (n.getStartBeat().inBeats()), noteToY (n.getNoteNumber()), (float) n.getLengthBeats().inBeats() * pxPerBeat, noteH }; }
    void mouseExit (const MouseEvent&) override { overNote = false; if (overRow >= 0) { overRow = -1; repaint (0, 0, keyW, getHeight()); } }
    static String noteName (int n) { return MidiMessage::getMidiNoteName (n, true, true, 3); }
    String getTooltip() override { if (ghostBtn.contains (getMouseXYRelative())) return "GHOSTS: the notes of the other tracks, faint, each in its track's colour. Only to look at, your clicks go to this clip";
                                   if (keyAt (getMouseXYRelative().toFloat()) >= 0) return "Hold a key to hear it, slide to the next one";
                                   return tipHere(); }
    explicit PianoRoll (Session&);
    ~PianoRoll() override;
    void paint (Graphics&) override;
    void mouseDown (const MouseEvent&) override;
    void mouseDrag (const MouseEvent&) override;
    void mouseUp (const MouseEvent&) override;
    void mouseMove (const MouseEvent&) override;
    void mouseWheelMove (const MouseEvent&, const MouseWheelDetails&) override;
    void modifierKeysChanged (const ModifierKeys&) override { hand (getMouseXYRelative().toFloat()); }
    void resized() override;
    /* the tools, with the numbers they have in TRACK: 1 arrow, 3 scissors, 4 glue, 5 eraser, 6 zoom, 7 mute, 8 pencil, and 9 line */
    static constexpr int lineTool = 9;
    int tool = Arrange::select;
    void setTool (int);
    bool toolShown (int t) const { return t == Arrange::select || (t >= Arrange::split && t <= lineTool && (s.pro() || t == Arrange::split || t == Arrange::erase || t == Arrange::draw || t == tool)); }
    Rectangle<int> toolButton (int t) const { if (! toolShown (t)) return {}; int at = 0; for (int k = 1; k < t; ++k) at += toolShown (k) ? 1 : 0; return { 8 + at * 28, 3, 26, headH - 5 }; }
    int toolsEnd() const { int x = 8; for (int k = 1; k <= lineTool; ++k) x = jmax (x, toolButton (k).getRight()); return x + 14; }
    static String toolName (int t);
    /* what stands under the notes: velocity, a MIDI controller of the clip, or a knob of the track with its automation */
    struct Lane { enum { velocity, midi, knob }; int kind = velocity; int cc = 0; String plug, pid;
                  bool operator== (const Lane& o) const { return kind == o.kind && cc == o.cc && plug == o.plug && pid == o.pid; } };
    struct Pt { double beat; float v; };                 /* a point of a lane: beats as the notes count them, 0..1 */
    std::vector<Lane> lanes { Lane() };
    static constexpr int mostLanes = 4;
    void addLane (const Lane&); void setLane (int i, const Lane&); void removeLane (int i);
    std::vector<Pt> pointsOf (const Lane&) const;
    Rectangle<int> laneRect (int i) const;
    static String laneName (const Lane&, te::AutomatableParameter*);
    te::AutomatableParameter* knobOf (const Lane&) const;
    te::AudioTrack* myTrack() const;
    void laneMenu (int i);                               /* -1: a new one */
    SongBar hBar { false }, vBar { true };
    ZoomSlide hZoom { false }, vZoom { true };
    float beatWidth() const { return pxPerBeat; } float rowHeight() const { return noteH; }      /* (tests) */
    Point<float> spot (double beat, int note) const { return { beatToX (beat), noteToY (note) + noteH * 0.5f }; }
    Array<te::MidiNote*> selected() const { return sel; }
    void fitAll();                                       /* the whole clip, all its notes */
    void fitToScale();
    /* for the self-test: fold, then two chords by step input (C-E-G, then F-A-C), velocity off */
    int selfTest()
    {
        if (! folded) toggleFold();
        if (! stepInput) toggleStepInput();
        stepVel = false; stepLen = 1.0; stepPos = 0;
        auto& sf = surface::Shared::get();
        for (auto chord : { std::array<int, 3> { 60, 64, 67 }, std::array<int, 3> { 65, 69, 72 } })
        {
            for (int nn : chord) sf.note (0x90, nn, 40);
            stepTick();
            for (int nn : chord) sf.note (0x80, nn, 0);
            stepTick();
        }
        sf.note (0x90, 62, 90); stepTick();   /* a third chord, then BACKSPACE takes it out again */
        sf.note (0x80, 62, 0); stepTick();
        stepUndo();
        return (int) rows.size();
    }
    double stepAt() const { return stepPos; }
    void humanize();
    String stepTest();                   /* STEP with CHORD MODE and with chords tied together */
    void change (int id);                /* Tools in the menu: chop, strum, legato ... */
private:
    Session& s;
    static constexpr int keyW = 64, headH = 28, rulerH = 20;
    static constexpr float minPx = 2.0f, maxPx = 800.0f, minRow = 5.0f, maxRow = 44.0f;
    float noteH = 13.0f, pxPerBeat = 64.0f; double scrollBeats = 0;
    static constexpr int top() { return headH + rulerH; }
    float viewW() const { return (float) jmax (20, getWidth() - keyW - SongBar::thick); }
    int noteBottom() const { return jmax (top() + 1, getHeight() - SongBar::thick - lanesH()); }
    float viewH() const { return (float) jmax (1, noteBottom() - top()); }
    int rowCount() const { return folded ? (int) rows.size() : 128; }
    void clampView(); void syncBars(); void moved() { clampView(); syncBars(); repaint(); }
    void zoomX (float x, float to); void zoomY (float y, float to);       /* to this width of a beat / height of a row, the place under x / y stays */
    float headOrMiddle() const;
    void keepRowH(); uint32 rowHChanged = 0;
    /* the clip in its own beats: home is where its beat 0 lies in the song (a clip cut on its left begins later than that), a loop goes round */
    struct Span { double home = 0, from = 0, to = 0, loop = 0; };
    Span span() const;
    double headHere() const;             /* the playhead in the clip's beats, -1: not in it */
    float topNote = 84.0f;               /* the pitch at the top edge */
    double grid = 0.25;                  /* in beats: follows the song's SNAP / GRID (free: 1/64) */
    void followGrid() { grid = s.snapOn() ? jmin (1.0, s.gridBeats()) : 0.0625; }
    int laneSize = 70;                   /* a lane under the notes: drag its upper edge */
    int laneH() const { const int n = (int) lanes.size(), room = getHeight() - SongBar::thick - top(); return n == 0 ? 0 : jmin (laneSize, jmax (24, (room - 60) / n)); }
    int lanesH() const { return laneH() * (int) lanes.size(); }
    Rectangle<int> area() const { return { keyW, top(), jmax (0, getWidth() - keyW - SongBar::thick), noteBottom() - top() }; }
    Rectangle<int> laneAddBtn() const { return { 0, getHeight() - SongBar::thick, keyW, SongBar::thick }; }
    Rectangle<int> laneShutBtn (int i) const { auto r = laneRect (i); return { keyW - 17, r.getBottom() - 16, 14, 13 }; }
    int laneAt (Point<int> p) const { for (int i = 0; i < (int) lanes.size(); ++i) if (laneRect (i).contains (p)) return i; return -1; }
    void paintLanes (Graphics&); void paintRuler (Graphics&, const Span&); void paintTools (Graphics&);
    /* NoteLanes.cpp */
    static constexpr double fine = 1.0 / 16.0;                                   /* a drawn curve has a point every 64th at most */
    te::EditItemID lanesOf;                                                      /* the track whose lanes these are */
    void loadLanes(); void saveLanes();
    Array<te::MidiControllerEvent*> eventsOf (int cc) const;
    float valueAt (Point<float> p, int lane) const { auto r = laneRect (lane).toFloat().reduced (0, 6); return jlimit (0.0f, 1.0f, (r.getBottom() - p.y) / jmax (1.0f, r.getHeight())); }
    float yOf (float v, int lane) const { auto r = laneRect (lane).toFloat().reduced (0, 6); return r.getBottom() - r.getHeight() * v; }
    String valueText (const Lane&, float v) const;
    void putPoint (const Lane&, double beat, float v); void clearBetween (const Lane&, double a, double b);
    int pointAt (int lane, Point<float>) const; void deletePoints();
    void penLane (int lane, Point<float>, bool first); void lineLane (int lane, Point<float> from, Point<float> to);
    void laneDown (int lane, const MouseEvent&, int how); void laneDrag (const MouseEvent&);
    void paintVelocity (Point<float> from, Point<float> to, int lane);
    void grabPoints (int lane, Point<float>);
    int laneIn = -1, ptLane = -1; std::vector<int> ptSel; std::vector<Pt> ptStart; Array<te::MidiControllerEvent*> ptEvents; size_t ptCount = 0;
    Array<int> velStart; double penBeat = 0; float penV = 0; Point<float> lineA, lineB;
    /* NoteHands.cpp */
    String tipHere();
    int handOver (Point<float>, const ModifierKeys&) const;   /* the tool that works here now: alt makes the arrow a pencil */
    void hand (Point<float>);            /* its cursor */
    int edgeAt (te::MidiNote&, float x) const;                                   /* -1 its start, 1 its end, 0 neither */
    te::MidiNote* newNote (Point<float>);
    void splitAt (te::MidiNote&, float x, bool free); void glueNext (te::MidiNote&); void lineOfNotes (Point<float>, Point<float>);
    void eraseAt (Point<float>); void muteAt (Point<float>);
    void takeStarts(); void walk (int dir, bool extend); void show (te::MidiNote&);
    double free (const MouseEvent& e, double b) const { return e.mods.isShiftDown() ? b : bars::snap (*s.edit, b + songOf(), grid) - songOf(); }
    bool wasMoved = false, copyDrag = false, togglePending = false, onePending = false, muteTo = true, axisX = false, axisSet = false;
    Point<float> downAt; int sizeFrom = 0; double rulerBeat = 0; float rulerPx = 0;
    std::vector<te::MidiNote*> swept;
    float beatToX (double b) const { return (float) keyW + (float) (b - scrollBeats) * pxPerBeat; }
    double xToBeat (float x) const { return scrollBeats + (x - (float) keyW) / pxPerBeat; }
    /* FOLD (Cubase): only the pitches the clip uses get a row; topNote then counts rows, not pitches */
    bool folded = false;
    std::vector<int> rows;               /* ascending pitches while folded */
    void refold();
    bool shown (int n) const { return ! folded || std::binary_search (rows.begin(), rows.end(), n); }
    float rowOfPitch (int n) const { return (float) (std::lower_bound (rows.begin(), rows.end(), n) - rows.begin()); }
    float noteToY (int n) const { return (float) top() + (topNote - (folded ? rowOfPitch (n) : (float) n)) * noteH; }
    int yToNote (float y) const
    {
        const int v = (int) std::ceil (topNote - (y - (float) top()) / noteH);
        if (! folded || rows.empty()) return v;
        return rows[(size_t) jlimit (0, (int) rows.size() - 1, v)];
    }
    /* STEP (Cubase step input): with PLAY off, a held chord goes in at the step position; letting go of every key moves
       the step on by the step length. Velocity as played, or all at 100 (VEL off) */
    bool stepInput = false;
    double stepPos = 0, stepLen = 1.0;   /* beats: 1.0 = 1/4 */
    bool stepVel = true;
    int seenNote = 0;
    bool stepSplit = false, stepMade = false;       /* a key of this chord went up already / CHORD MODE made one in this step */
    void stepNext();
    std::vector<int> stepHeld, stepChord;           /* keys down now / pitches of the chord being played */
    std::vector<std::pair<double, std::vector<int>>> stepDone;   /* written chords, for BACKSPACE */
    Rectangle<int> stepBtn, lenBtn, velBtn, ghostBtn, quantBtn, quantMore;         /* in the header */
    void stepTick();
    void stepUndo();
    void stepRest();
    void loadStepPrefs();
    void saveStepPrefs() const;
    void stepLengthMenu();
    void toggleFold() { folded = ! folded; if (folded) { refold(); topNote = (float) rows.size() - 0.5f; } else fitToClip(); moved(); }
    void toggleStepInput()
    {
        stepInput = ! stepInput;
        stepHeld.clear(); stepChord.clear();
        seenNote = surface::Shared::get().noteHead.load();
        s.say (stepInput ? "STEP: play a chord - it goes in at the marker; let go and the marker moves on (space: rest, backspace: take the last one out)"
                         : "STEP off");
        repaint();
    }
    te::MidiNote* noteAt (Point<float>) const;
    double songOf() const { return span().home; }   /* where the clip starts in the song: its bars are the song's */
    double snap (double b) const { return bars::snap (*s.edit, b + songOf(), grid, true) - songOf(); }

    te::MidiNote* drag = nullptr;
    enum { none, move, resize, resizeL, erase, insert, endHere, mute, line, ruler, laneEdge, velHeights, velPaint, pen, points } mode = none;
    int lastHeard = -1;
    void audition (int note);   /* you hear the note you touch, set or move */
    int keyDown = -1; te::EditItemID keyTrack;      /* the key on the left that is held with the mouse */
    int keyAt (Point<float>) const;
    void holdKey (int note);    /* -1: let go */
    /* the key that belongs to what the mouse is at: lit with its name on a note, only its name on an empty row */
    int overRow = -1; bool overNote = false;
    int litKey() const { return keyDown >= 0 ? keyDown : drag != nullptr ? drag->getNoteNumber() : overNote ? overRow : -1; }
    void lookAt (Point<float>);
    /* what is played right now, on a MIDI keyboard, with KEYS or on the KEYBOARD: its keys and rows light up */
    surface::Played played; std::bitset<128> glowing; te::EditItemID playedOn;
    void watchKeys(); void paintPlayedRows (Graphics&); void paintPlayedBeyond (Graphics&);
    String letterOf (int note) const;    /* the letter that plays it while KEYS is on */
    /* the selection: the notes the next edit acts on */
    Array<te::MidiNote*> sel, bandBase;
    struct Start { double start, len; int note; };
    Array<Start> starts;
    struct Copied { double start, len; int note, vel; };
    Array<Copied> noteClip;
    bool banding = false, bandZoom = false; int bandLane = -1;
    Point<float> bandStart;
    Rectangle<float> band;
    te::MidiNote* bandToggle = nullptr;
    double lastLen = 0.25;
public:
    bool keyPressed (const KeyPress&) override;
    void paintOverChildren (Graphics&) override;
private:
    void selectAll();
    void deleteSelected();
    void copySelected();
    void paste (double atBeat);
    double selectionEnd() const;
    double selectionStart() const;
    double playheadInClip() const;
    void transposeSelected (int);
    void nudgeSelected (double);
    void setVelocity (int);
    void noteMenu();
    void prune();
    double grabBeat = 0, startBeat = 0, startLen = 0;
    int grabNote = 0, startNote = 0;
    te::EditItemID shownClip;
    double shownBeat = -1;
    void timerCallback() override;
    void changeListenerCallback (ChangeBroadcaster*) override;
    void fitToClip();
    /* the notes of the clip are on screen at once, however high or low they were played: a new clip is fitted as soon as
       the editor can be seen, and a clip whose notes all lie off screen (a fresh take) is brought back into view */
    bool needFit = true;
    int fitNotes = -1;
public:
    void quantizeSelected();
    void autoFit();
    bool notesInView() const;
};

/* --------------------------------------------------------------------------- channel rack --- */
class ChannelRack : public Component, public TooltipClient, public FileDragAndDropTarget, private Timer, private ChangeListener
{
public:
    String getTooltip() override { return lane == 0 ? "Click a step: on/off  |  drag across: paint  |  right-click: clear  |  click a name: listen, right-click it: load a sample" : "Drag up and down on a step to set its value"; }
    ChannelRack (Session&);
    ~ChannelRack() override;
    void paint (Graphics&) override;
    void resized() override;
    void mouseDown (const MouseEvent&) override;
    void mouseDrag (const MouseEvent&) override;
    /* a sample dropped on a lane: onto that lane; a long loop: the slicer */
    bool isInterestedInFileDrag (const StringArray&) override;
    void filesDropped (const StringArray&, int x, int y) override;
private:
    Session& s;
    static constexpr int headH = 82, nameW = 150, knobW = 0;   /* two header rows: tools, then SEQ pages (HERZRASEN style) */
    /* the panel's pages: STEP (the selected step) and the selected lane's sound (K1T) */
    CapButton tabBtn[4] { { "STEP", 56 }, { "SAMPLE", 57 }, { "SHAPE", 58 }, { "PLAY", 59 } };
    int tab = 0;
    std::unique_ptr<LanePanel> lanePanel;
    void selectLane (int ch);
    void loadSampleTo (int ch, const File&);
    void chooseSample (int ch);
    static constexpr int tabsH = 0;
    int rowH = 40;
    OwnedArray<ArtKnob> knobs;
    CapButton makeBeat { "+ BEAT", 56 };
    CapButton steps64 { "64", 57 }, steps128 { "128", 58 };
    CapButton pageBtn[8] { { "1", 59 }, { "2", 60 }, { "3", 61 }, { "4", 62 }, { "5", 63 }, { "6", 64 }, { "7", 65 }, { "8", 66 } };
    int viewPage = 0;
    int perPage() const;    /* the steps of a bar: more than that go into pages */
    void pageNames (int playing);
    bars::Sig shownSig;
    int numPages() const;
    CapButton steps16 { "16", 41 }, steps32 { "32", 42 }, clear { "CLEAR", 43 }, random { "RANDOM", 44 }, addCh { "CHANNEL", 45 }, racksBtn { "RACKS", 53 };
    /* what the pads show and edit: the steps, or per step (Elektron style) velocity, chance, length */
    CapButton laneBtn[6] { { "STEPS", 46 }, { "VELOCITY", 47 }, { "CHANCE", 48 }, { "LENGTH", 49 }, { "PAN", 54 }, { "PITCH", 55 } };
    int lane = 0;
    /* the step panel on the right (Elektron/HERZRASEN style): everything about one step, with room for knobs */
    CapButton soundBtn { "SOUND", 67 };   /* the voice's knobs as bars beside the steps; closed: the steps get the whole width */
    bool soundShown = false;
    CapButton panelBtn { "PANEL", 50 }, playlistBtn { "PLAYLIST", 51 }, clearStep { "CLEAR STEP", 52 };
public:
    void hidePlaylistButton() { playlistBtn.setVisible (false); }
    void showLaneTab (int t) { if (t >= 0 && t < 4) tabBtn[t].onClick(); }   /* for the self-test pictures */
private:
    ArtKnob stepVel { 52.0f, 61 }, stepChance { 52.0f, 62 }, stepLen { 52.0f, 63 };
    OwnedArray<ArtKnob> lockKnobs;                     /* 9 per page: the instrument's knobs, locked per step */
    CapButton kitBtn { "KIT", 53 }, pagePrev { "<", 54 }, pageNext { ">", 55 };
    int lockPage = 0;
    SearchField lockSearch;
    te::AutomatableParameter* lockParam (int i) const;
    Array<te::AutomatableParameter*> lockList() const;   /* the instrument's knobs matching the search */
    int lockSectionY() const { return 214 + tabsH; }
    static Colour lockColour (int paramIndex) { return theme::trackColour (paramIndex + 2); }
    bool panelOpen = false;
    int selCh = 0, selSt = 0;
    static constexpr int panelW = 300, groupGap = 8;
    int stepW = 30;
    /* HERZRASEN-style rows: code + name, M / S, 16 steps, the voice's knobs as value bars; they scroll */
    int firstRow = 0, dragBarCh = -1, dragBarI = -1;
    int stepSelCh = -1, stepSelSt = -1;   /* right-click on a step: the bars of its row edit that step (locks) */
    bool stepMode (int ch) const { return ch == stepSelCh && stepSelSt >= 0; }
    float dragBarStart = 0;
    int visRows() const;
    float rowY (int ch) const { return (float) (headH + (ch - firstRow) * rowH); }
    bool rowShown (int ch) const { return ch >= firstRow && ch < firstRow + visRows(); }
    Rectangle<float> muteRect (int ch, bool solo) const;
    Rectangle<float> barRect (int ch, int i) const;
    int numBars() const;
    String barName (int ch, int i) const;
    float barValue (int ch, int i) const;
    void setBarValue (int ch, int i, float v);
    te::AutomatableParameter* linkParam (int ch, int i) const;
    void fitRows();           /* the rows share the height: big pads when there is room */
    int stepsRight() const;   /* where the step area ends: the bars start after it */
public:
    void mouseWheelMove (const MouseEvent&, const MouseWheelDetails&) override;
    void mouseUp (const MouseEvent&) override { dragBarCh = -1; }
private:
    Rectangle<int> panelArea() const { return panelOpen && s.stepClip() != nullptr ? getLocalBounds().removeFromRight (panelW) : Rectangle<int>(); }
    void paintPanel (Graphics&);
    float laneValue (int ch, int st, int which) const;
    void setLaneValue (int ch, int st, int which, float v);
    float laneValue (int ch, int st) const { return laneValue (ch, st, lane); }
    void setLaneValue (int ch, int st, float v) { setLaneValue (ch, st, lane, v); }
public:
    std::function<void()> onTogglePlaylist;
    std::function<bool()> playlistShown;
private:
    int lastStep = -1, paintValue = -1;
    Point<float> paintLast;   /* where the last drag event was: a fast swipe skips no step */
    Rectangle<float> padRect (int ch, int step, int numSteps) const;
    Rectangle<float> nameRect (int ch) const;
    void rebuild();
    void preview (int ch);
    void channelMenu (int ch);
    friend struct TakesTest;
    CapButton noteDown { "<", 68 }, noteBtn { "NOTES", 69 }, noteUp { ">", 70 };      /* where the drums lie, all at once */
    int pageW = 66; void placeNotes (Rectangle<int> row); void moveNotes (int by); float noteWheel = 0;
    void timerCallback() override;
    void changeListenerCallback (ChangeBroadcaster*) override;
};

/* ------------------------------------------------------------------------------ mixer --- */
/* the MASTERING page in MIX (D4WN MASTER) */
class MasterPage : public Component, private Timer
{
public:
    explicit MasterPage (Session&);
    ~MasterPage() override;
    void paint (Graphics&) override;
    void resized() override;
    std::function<void()> onClose;
    void listenNow() { assistant.onClick(); }      /* self-test */
    bool busy() const { return thinking || ears != nullptr; }
    const mind::Plan& found() const { return plan; }
    void thinkAs (int character, int material) { lastPreset = character; forced = material; think(); }
    StringArray lines() const { return findings(); }
    void demoScan()   /* screenshots: a finished scan */
    {
        plan = {}; plan.ok = true; plan.material = mind::song; plan.before = -18.4; plan.after = -14.1; plan.lowEnd = -0.8; plan.air = 1.4; plan.dynamics = 0.2; plan.glue = 0.3; plan.bassChange = 0.1; plan.punchBefore = 5.8; plan.punchAfter = 5.5; plan.trials = 24; plan.heard.noteMid = 55;
        scanLog = findings(); scanQueue.clear(); scanOpen = true; scanStart = 0; scanTypedAt = 0; repaint();
    }
private:
    Session& s;
    OwnedArray<ArtKnob> knobs;
    Array<int> knobModule;
    StringArray knobLabel;
    /* the live pictures of the six modules */
    float activity[6] {};
    Rectangle<float> visArea (int module) const;
    OwnedArray<Component> units;          /* the six machines (MasterUnits.h) */
    float metersShown[5] {}, knobShown[16] {};
    Image rack; Rectangle<int> rackFor;   /* the metal they sit in, painted once */
    void paintRack (Graphics&);
    bool isFlat() const { return moduleArea (0).getHeight() < 240; }
    static Colour moduleColour (int m);
    OwnedArray<CapButton> powers, presets, targets, placeBtns, serviceBtns;
    Rectangle<int> checkArea() const;
    Rectangle<int> duelArea() const;      /* BEFORE | AFTER, in whatever is left below */
    std::unique_ptr<Component> duel;
public:
    void demoDuel();
    String check();      /* self-test: every machine is lit, and nothing lies on anything in any window */
private:
    bool wasPlaying = false;
    bool showSubTitle = true;
    CapButton activeBtn { "MASTER OFF", 1709 };
    CapButton autoBtn { "AUTO LOUDNESS", 1700 }, back { "MIXER", 1701 }, assistant { "LISTEN AND MASTER", 1702 },
              refLoad { "REFERENCE ...", 1703 }, refAB { "A: MIX", 1704 }, phone { "PHONE", 1705 };
    std::unique_ptr<FileChooser> refChooser;
    String assistantText;
    /* LISTEN AND MASTER: which tracks sound while it listens, then the thinking on a thread of its own */
    struct Ears; std::unique_ptr<Ears> ears;
    mind::Hint hint; mind::Plan plan, fresh; int forced = -1;
    std::thread thinker; std::atomic<bool> stopThinking { false }, thought { false }; bool thinking = false;
    void think (); void endThinking();
    void listenFrom();
    void attend();
    StringArray findings() const, scanQueue; double scanNext = 0;
    CapButton heardBtn { "", 1706 };
    bool autoLoud = false;
    float target = -14.0f;
    int lastPreset = 4;
    /* the scan log: while D4WN listens, its findings type themselves line by line, like an interrogation */
    StringArray scanLog;
    double scanStart = 0, scanTypedAt = 0, scanCloseAt = 0;
    bool scanOpen = false;
    MasterPlugin* masterOn();   /* switched on if it was off */
    void scanUpdate (double secs, bool done = false);
    Rectangle<int> scanArea() const;
    void mouseDown (const MouseEvent&) override;
    void paintOverChildren (Graphics&) override;
    Rectangle<int> moduleArea (int) const;
    Rectangle<int> meterArea() const;
    void timerCallback() override;
};

class MixStrip;
class GroupStrip;
class MixView : public Component, public DragAndDropContainer, private Timer, private ChangeListener
{
public:
    MixView (Session&, Host&, bool compact = false);
    ~MixView() override;
    void paint (Graphics&) override;
    void resized() override;
private:
    Session& s;
    Host& host;
    bool compact, shownPro = true, big = false, masterElsewhere = false;
    Viewport viewport;
    Component content;
    OwnedArray<MixStrip> strips;
    OwnedArray<Component> vcaStrips;
    Array<int> shownVcas;
    OwnedArray<GroupStrip> groupStrips;
    Array<te::EditItemID> shownGroups;
    Array<Component*> order;              /* left to right: each group's channel right after its tracks */
    std::unique_ptr<MixStrip> master;
    Array<te::EditItemID> shown;
    int stripW() const { return compact ? 76 : 118; }
    std::unique_ptr<class AddMachine> adder;   /* the little machine right of the last channel: + */
    Array<Component*> docked;             /* the FX channels: they belong to all, so they stand left of the MASTER */
    std::unique_ptr<class CityWindow> city;   /* the empty space is a window onto the city */
    void placeCity();
    void lightOnChannels();
    int endOfStrips = 0;                  /* where the free space begins */
    void moveStrip (te::EditItemID, int dir);
    std::unique_ptr<MasterPage> masterPage;
public:
    void openMastering (bool);
    /* in the big MIX, or under the song: there without OPEN MASTERING, and without its MASTER while the CONTROL ROOM shows it */
    void place (bool inMix, bool masterElsewhere);
    bool masterShown() const;
    Rectangle<float> pressMaster();       /* (tests: a click in the middle of OPEN MASTERING; its place) */
    class MasterGate* masterGate();         /* (pictures and tests) */
    bool masterPageShown() const { return masterPage != nullptr; }
    void demoMeters();
    void demoScan() { openMastering (true); if (masterPage) masterPage->demoScan(); }
    MasterPage* masterPageNow() { openMastering (true); return masterPage.get(); }
    void demoDuel() { openMastering (true); if (masterPage) masterPage->demoDuel(); }
    String checkMastering() { return masterPage != nullptr ? masterPage->check() : String ("no page"); }
    void demoWave();
    bool foldTest();                      /* PRE of the first channel, clicked twice */
    String waveTest();                    /* its WAVE, clicked on and off ("": good) */
    StringArray selfCheck();              /* folding, widths, moving, the FX channels by the MASTER: what went wrong */
    void openAdder();
    void cityAfter (double seconds);      /* pictures */
    Rectangle<int> cityArea() const;
    void cityFly();
    void cityLook (float x, float y, bool storm);
private:
    void rebuild();
    void timerCallback() override;
    void changeListenerCallback (ChangeBroadcaster*) override;
};

/* The CONTROL ROOM on the right of TRACK and BEAT, in the place of the INSTRUMENTS (one of the two, never both): the
   channel of the picked track, whole, and at the very right the MASTER, always in view. The strips are the mixer's own. */
class ChannelRoom : public Component, private Timer, private ChangeListener
{
public:
    ChannelRoom (Session&, Host&);
    ~ChannelRoom() override;
    void paint (Graphics&) override;
    void resized() override;
    void visibilityChanged() override;
    void refresh();
    te::AudioTrack* shown() const;
    Rectangle<int> channelArea() const, masterArea() const;   /* (tests) */
    bool masteringButton() const;
    bool isChannelWhole() const; bool foldTest(); String overlaps() const;
    void demoMeters(); void demoWave();                       /* (pictures) */
private:
    Session& s;
    Host& host;
    std::unique_ptr<MixStrip> picked, master;
    bool shownPro = true;
    static constexpr int headH = 24, gap = 4;
    void timerCallback() override;
    void changeListenerCallback (ChangeBroadcaster*) override { refresh(); }
};

/* ----------------------------------------------------------------------------- MIX ROOM --- */
/* MIX at the top: a room of its own for mixing and mastering. PRO: the channel in detail on the left, the big mixer
   with the song's parts above it, MONITOR on the right (what you hear, on which speakers, A/B versions of the
   mix, loudness, true peak, correlation, spectrum). BEGINNER: the mixer and a simple panel (target, traffic light,
   mono check, reference). The mixer itself is the same one as in the lower zone - it moves in here. */
class MixRoom : public Component, private ChangeListener, private Timer
{
public:
    MixRoom (Session&, Host&);
    ~MixRoom() override;
    void hold (MixView&);           /* the mixer moves in */
    void paint (Graphics&) override;
    void resized() override;
    void mouseDown (const MouseEvent&) override;
    void visibilityChanged() override;
private:
    Session& s;
    Host& host;
    MixView* mixer = nullptr;
    std::unique_ptr<Component> detail, room, simple;
    bool shownPro = true;
    void changeListenerCallback (ChangeBroadcaster*) override;
    void timerCallback() override;
    Rectangle<int> songBar() const;
    Array<std::pair<Rectangle<float>, te::Clip*>> parts;
};

/* -------------------------------------------------------------------------------- RIG --- */
class RigView : public Component, private ChangeListener
{
public:
    explicit RigView (Session&);
    ~RigView() override;
    void paint (Graphics&) override;
    void resized() override;
    void mouseDown (const MouseEvent&) override;
    void mouseDrag (const MouseEvent&) override;
    void mouseUp (const MouseEvent&) override { dragTrack = nullptr; }
    void mouseMove (const MouseEvent&) override;
    void mouseWheelMove (const MouseEvent&, const MouseWheelDetails&) override;
private:
    Session& s;
    Array<var> library;
    Array<int> shownLib;
    SearchField search;
    CapButton importBtn { "IMPORT W1R3D SETUP", 71 }, plannerBtn { "OPEN W1R3D PLANNER", 72 };
    std::unique_ptr<FileChooser> chooser;
    static constexpr int libW = 300, rowH = 30;
    int listScroll = 0, hoverLib = -1;
    te::AudioTrack* dragTrack = nullptr;
    double dragStart = 0;
    void filter();
    Rectangle<float> libRow (int) const;
    Rectangle<float> card (int) const;
    Rectangle<float> field (int card, int which) const;
    Rectangle<float> clockChip (int) const;
    void changeListenerCallback (ChangeBroadcaster*) override { repaint(); }
};

/* ------------------------------------------------------------------------------- LIVE --- */
class LiveView : public Component, public TooltipClient, public DragAndDropTarget, private Timer, private ChangeListener
{
public:
    String selfTest();
    void demoStage (bool keys, bool grid);   /* a picture of the page being played */
    void demoRec();   /* a picture of a slot being recorded, the pads' frame shown */
    explicit LiveView (Session&);
    ~LiveView() override;
    void paint (Graphics&) override;
    void resized() override;
    void mouseDown (const MouseEvent&) override;
    void mouseDoubleClick (const MouseEvent&) override;
    String getTooltip() override { return "Click a clip: launch  |  the red dot of an empty slot: record into it  |  double-click an empty slot: new clip  |  drag a clip: move it (ctrl: copy)  |  square: stop the track"; }
    /* dragging clips (LiveRec.cpp) */
    static te::Clip* draggedClip (Session&, const var& description);
    bool isInterestedInDragSource (const SourceDetails&) override;
    void itemDragMove (const SourceDetails&) override;
    void itemDragExit (const SourceDetails&) override { dropAt = { -1, -1 }; repaint(); }
    void itemDropped (const SourceDetails&) override;
    void mouseDrag (const MouseEvent&) override;
    /* the same from the phone (PhoneLink.h) */
    char phoneState (te::AudioTrack&, int scene); String phoneName (te::AudioTrack&, int scene); void phonePress (te::AudioTrack&, int scene); void phoneStop (te::AudioTrack&);
    void phoneScene (int scene) { launchScene (scene); repaint(); } void phoneStopAll() { stopAllTracks(); playingScene = -1; repaint(); } int phonePlaying() const { return playingScene; }
    static constexpr int phoneScenes = 8;
private:
    Session& s;
    /* recording into a slot (LiveRec.cpp): beats are the engine's monotonic ones, they never jump */
    struct Sync { double mono = 0, beat = 0; };
    struct Rec
    {
        te::EditItemID track, clip, slotID;
        int scene = -1;                    /* -1: nothing is being recorded */
        bool audio = false, step = false, began = false, closing = false, filled = false, clickMine = false, clickWas = false, clickRecOnly = false;
        double start = -1, len = 0, barLen = 4;        /* len 0: until you click it again */
        double startSec = 0;               /* audio: the same moment on the engine's clock */
        Sync last;
        double lastMs = 0;
        uint32 since = 0;
    } rec;
    std::pair<te::EditItemID, double> joining;   /* an audio take that starts late, and the beat it should have started on */
    struct Played { double on, off; int pitch, vel; };
    std::optional<Sync> sync() const;
    int recBars() const;
    te::AudioTrack* recTrack() const;
    bool isRecSlot (te::AudioTrack&, int scene) const;
    te::InputDeviceInstance* waveInput (te::AudioTrack&) const;
    void recLengthMenu();
    void recSlot (te::AudioTrack&, int scene);
    void beginRec();
    void endRec();
    void dropRec();
    void clickBack();
    void recTick();
    std::vector<Played> playedNotes (double endMono, Array<std::pair<double, int>>* pedal) const;
    int fillClip (te::Clip&, double endMono);
    void adoptAudio (te::Clip&, double beats);
    te::Clip* newSlotClip (te::AudioTrack&, int scene, double beats, const String& name);
    CapButton recLenBtn { "REC: 4 BARS", 146 }, padsBtn { "PADS: CLIPS", 147 };
    /* the Launchkey's pads: a window of 8 tracks x 2 scenes */
    bool padsClips = true;
    int padTrack = 0, padScene = 0, padSeen = 0, shakeSeen = 0;
    std::array<int, 16> lights {};
    static int padColour (Colour);
    std::pair<int, int> padLight (int) const;
    void padsOn (bool);
    void padHit (int code);
    void padTick();
    void showPads();
    void placeSideButtons();
    static Rectangle<float> recDot (Rectangle<float> c) { return Rectangle<float> (9, 9).withCentre ({ c.getX() + 17.0f, c.getCentreY() }); }
    String recSelfTest();
    /* dragging */
    std::pair<int, int> pressed { -1, -1 }, dropAt { -1, -1 };
    std::pair<int, int> cellAt (Point<float>) const;
    bool dropClip (te::Clip*, int track, int scene, bool copy);
    PianoRoll editor { s };    /* the selected clip, below the grid (Ableton's detail view): in place of the big stage */
    LiveStage stage { s };     /* PERFORM: twelve fields to play with the mouse */
    CapButton modeBtn[3] { { "PLAY", 148 }, { "HOLD", 149 }, { "LOOP", 150 } }, offBtn { "ALL OFF", 151 }, keysBtn { "KEYS", 152 };
    CapButton viewBtn[2] { { "FIELDS", 153 }, { "GRID", 154 } }, lenBtn { "NO END", 155 }, runBtn { "RUN", 156 }, bankBtn[4] { { "1", 157 }, { "2", 158 }, { "3", 159 }, { "4", 160 } }, sizeBtn { "4 BARS", 161 }, clearBtn { "CLEAR", 162 };
    void stageButtons();       /* the ones of FIELDS or of GRID */
    void showGrid (bool);
    bool keysOpen = false;
    void showKeys (bool);
    int stageTop() const { return (int) stopCell (0).getBottom() + 12; }
    /* what is in a clip, small */
    void drawInside (Graphics&, te::Clip&, Rectangle<float>, Colour, bool playing);
    std::map<te::EditItemID, std::unique_ptr<te::SmartThumbnail>> thumbs;
    CapButton stopAll { "STOP ALL", 73 }, backToArr { "BACK TO ARRANGEMENT", 74 };
    static constexpr int numScenes = 8, maxColW = 136, minColW = 100, sceneW = 200, headH = 30, editorLeast = 130;
    /* a low window (a MacBook): the rows and pads get flatter, so the KEY EDITOR never lies over the pads */
    float room() const { return jlimit (0.0f, 1.0f, (float) (getHeight() - editorLeast - 172 - (numScenes * 24 + 2 * 32)) / (float) (numScenes * 20 + 2 * 32)); }
    int rowHeight() const { return 24 + roundToInt (room() * 20.0f); }
    int padHeight() const { return 32 + roundToInt (room() * 32.0f); }
    int colW() const;                      /* the tracks share the width; past the smallest column they scroll */
    int maxScroll() const;
    int scrollX = 0;
    /* SCENE MORPH: a fader between the mixes of scene A and B; a scene with a mix glides there when it starts */
    CapButton morphA { "A: -", 140 }, morphB { "B: -", 141 }, glideBtn { "GLIDE: 1 BAR", 142 };
    Slider morph { Slider::LinearHorizontal, Slider::NoTextBox };
    int sceneA = -1, sceneB = -1, glideBars = 1;
    /* glide in progress */
    std::optional<Session::Mix> glideFrom, glideTo;
    double glideStart = 0, glideLen = 4;
    /* FLOW: which scene plays, since when, what comes next */
    int playingScene = -1;
    double sceneStartBeat = 0;
    bool flowQueued = false;
    void launchScene (int scene, std::optional<double> onBeat = {});
    void sceneMenu (int scene);
    void flowTick();
    /* PERFORM pads */
    Rectangle<float> pad (int i) const;
    int learning = -1;
    uint32 learnSeen = 0;
    void padMenu (int);
    void loadPadMap();
    void savePadMap();
    static String codeName (int);
    CapButton recSong { "REC SONG", 143 }, capture { "CAPTURE", 144 };
public:
    void mouseUp (const MouseEvent&) override;
private:
    Rectangle<float> cell (int track, int scene) const;
    Rectangle<float> stopCell (int track) const;
    Rectangle<float> sceneBtn (int scene) const;
    te::ClipSlot* slot (te::AudioTrack&, int scene) const;
    /* when a launch happens: one moment for every track it touches (now, if nothing was playing) */
    struct Start { std::optional<te::MonotonicBeat> at; double beat = 0; };
    Start nextStart (std::optional<double> onBeat = {});
    void launch (te::AudioTrack&, int scene, const Start&);
    void stopTrack (te::AudioTrack&, const Start&);
    void stopAllTracks();
    CapButton startBtn { "START: 1 BAR", 145 };
    void startMenu();
    /* only what changed is drawn again: a clip that plays, waits or stopped */
    juce::int64 look (te::AudioTrack&, int scene) const;
    std::vector<juce::int64> looks;
    double clipPhase (te::Clip&) const;    /* how far through the clip it is, 0..1 */
    void mouseWheelMove (const MouseEvent&, const MouseWheelDetails&) override;
    void timerCallback() override;
    void changeListenerCallback (ChangeBroadcaster*) override { placeSideButtons(); repaint(); }
};

/* ------------------------------------------------------------------------ the workspaces --- */
/* hosts a plugin's own editor inside a workspace instead of a floating window (our drum machines dock into BEAT) */
/* Panels of plugins are kept when another one is shown: the next click on their track brings them back as they were, at once. Made anew each time
   (up to 15.8) they jumped into place before one's eyes. */
class DockedPlugin : public Component, public FileDragAndDropTarget, private Timer
{
    friend struct CrackleTest; friend struct TakesTest; friend struct NotesTest; friend struct FadersTest;
public:
    DockedPlugin()
    {
        everywhere().add (this);
        startTimer (150);
        addChildComponent (popBtn);
        popBtn.onClick = [this] {
            if (onOut && ! onItsOwn) { onOut(); return; }
            te::Plugin::Ptr p = plugin;
            clear();
            checkFit();
            repaint();
            if (onGone) onGone();
            if (p == nullptr) return;
            p->showWindowExplicitly();
        };
    }
    ~DockedPlugin() override { everywhere().removeFirstMatchingValue (this); clear(); }
    /* somebody else shows this plugin's panel now, or it is unloaded: a plugin has only one. (nullptr: everybody lets go) */
    static void letGo (te::Plugin&, DockedPlugin* but = nullptr);
    static void letGo (AudioProcessor&);
    bool onItsOwn = false;               /* in a window of its own: a card in D4WN does not lie over it */
    String away;                         /* nothing here, because this plugin has a window of its own */
    bool awayPlain = false;              /* (a plain one of the system: it has no DOCK BACK) */
    te::Plugin* awayOf = nullptr;        /* (only to compare) */
    int keptPanels() const { return (int) kept.size(); }
    bool bare = false;                   /* it stands beside the song: no surface around it, only an edge */
    int widthAt (int height) const;      /* how wide the zone has to be for this panel at this height (0: nothing here) */
    /* how much the panel is bigger than its room: some do not get any smaller */
    Point<int> tooMuch() const { return editor == nullptr ? Point<int>() : Point<int> (jmax (0, editor->getWidth() + 16 - getWidth()), jmax (0, editor->getHeight() + 16 - getHeight())); }
    static std::function<bool()>& covered() { static std::function<bool()> f; return f; }      /* is a card in front of everything? */
    std::function<void()> onOut;         /* OWN WINDOW: the same as FLOAT (not set: a plain window) */
    std::function<void()> onGone;        /* the plugin was taken off its track (or went to its own window) */
    std::function<void (te::Plugin&)> onSwapped;   /* the track got another instrument: this one */
    Session* session = nullptr;          /* for the K1T's own panel */
    static KeyListener& hostKeyListener();   /* SPACE on a docked panel: the transport */
    void checkFit();
    void show (te::Plugin*);
    void clear();
    void resized() override;
    void moved() override { followWindow(); }
    void followWindow();                 /* Linux: the plugin's window goes along when only its place changes (JUCE moves it with a new size only) */
    void paint (Graphics&) override;
    te::Plugin* shown() const { return plugin.get(); }
    /* our own panels (K1T, 4AM): FIT (0) fills the zone, or a fixed size in % (100 = 1600 x 640) with scroll bars */
    bool hasOwnPanel() const { return own != nullptr; }
    int ownSize() const;
    void setOwnSize (int percent);
    int heightWanted() const { return fit.moreH; }      /* somebody else's plugin that has no sensible smaller size: the zone's height that would do (0: it is fine) */
    int ownHeightFor (int percent) const { return percent <= 0 ? 0 : (int) std::ceil (640.0f * (float) percent / 100.0f) + 20; }
    /* a sample from the SAMPLES browser (or the file browser) onto a machine that takes samples (SWTD Link) */
    bool isInterestedInFileDrag (const StringArray&) override;
    void fileDragEnter (const StringArray&, int, int) override { dropHover = true; repaint(); }
    void fileDragExit (const StringArray&) override { dropHover = false; repaint(); }
    void filesDropped (const StringArray&, int, int) override;
    void paintOverChildren (Graphics&) override;
private:
    bool dropHover = false;
    te::Plugin::Ptr plugin;
    te::EditItemID home;                 /* the track it plays on, if it is that track's instrument */
    /* (not getOwnerList(): the engine answers with the master's list for a plugin that is nowhere any more) */
    static bool stillInSong (te::Plugin& p) { return p.state.getRoot() == p.edit.state; }
    void leave();
    std::unique_ptr<AudioProcessorEditor> editor;
    AudioProcessor* editorOf = nullptr;
    /* where the panel was put, for which room, and its true shape: it is touched again only when the room is another one. (Asked for its shape after
       every rounding it lost a pixel with each click, and a plugin draws itself anew for a pixel) */
    struct Fit { Rectangle<int> area; int w = 0, h = 0; double shape = 0; int fullW = 0, fullH = 0, lastW = 0, lastH = 0, moreH = 0; float given = 1.0f; } fit;
    struct Kept { te::Plugin::Ptr plugin; AudioProcessor* of; std::unique_ptr<AudioProcessorEditor> editor; te::EditItemID home; Fit fit; };
    std::vector<Kept> kept;              /* hidden, the last one shown is the last here */
    static constexpr int keepsAtMost = 6;
    static Array<DockedPlugin*>& everywhere() { static Array<DockedPlugin*> a; return a; }
    void park();
    static void drop (std::unique_ptr<AudioProcessorEditor>&, AudioProcessor*);
    void clearShown();
    std::unique_ptr<Component> own;      /* our own instruments' panels (4AM) */
    Viewport ownView;                    /* holds the panel at a fixed size */
    String ownKey() const;               /* the size is kept per instrument (k1t / 4am) */
    void placeOwn();
    Image surface;                       /* the device surface behind (drawn once per size) */
    bool tooBig = false;
    /* a fixed panel of somebody else (Fit): its full size in pixels, the scale it was given, what it measured then */
    void fitForeign (Rectangle<int>);
    CapButton popBtn { "OWN WINDOW", 88 };
    void timerCallback() override
    {
        if (plugin != nullptr && ! stillInSong (*plugin)) { leave(); return; }
        /* a plugin's editor is a window of the system and lies above everything D4WN draws: while a card is open it steps aside */
        for (size_t i = kept.size(); i-- > 0;) if (! stillInSong (*kept[i].plugin)) { drop (kept[i].editor, kept[i].of); kept.erase (kept.begin() + (int) i); }
        if (editor != nullptr && ! onItsOwn && covered() && covered()()) { editor->setVisible (false); return; }
        checkFit();   /* some plugins change their size later */
    }
};

class BeatView : public Component, private ChangeListener
{
public:
    BeatView (Session&, Host&);
    ~BeatView() override;
    void paint (Graphics&) override;
    void resized() override;
private:
    friend struct TakesTest;
    Session& s;
    ChannelRack rack;
    Arrange playlist;
    DockedPlugin docked;
    bool showPlaylist = true, pluginMode = false;
    CapButton rackTab { "D4WN RACK", 91 }, pluginTab { "PLUGIN", 92 }, playsBtn { "PLAYS", 93 };
    bool hasDockable() const;
public:
    void setPluginMode (bool);
    /* in TRACK's DRUMS tab: the arrangement is right above, so no playlist of its own */
    bool embedded = false;
    void embed() { embedded = true; showPlaylist = false; playlist.setVisible (false); bar.setVisible (false); rack.onTogglePlaylist = nullptr; rack.hidePlaylistButton(); resized(); }
private:
    void changeListenerCallback (ChangeBroadcaster*) override;
    StretchableLayoutManager layout;
    StretchableLayoutResizerBar bar { &layout, 1, false };
};

/* the arrangement on top; the lower zone shows the key editor or a compact mixer (Cubase's lower zone) */
/* the right zone (Cubase 14+): every instrument as a big icon. Drag it into the song = new track, onto a track = swap; right-click
   = both by name. A plain click changes nothing: too easy to hit by accident in the middle of a song */
class InstrumentZone : public Component, private ChangeListener
{
public:
    explicit InstrumentZone (Session&);
    ~InstrumentZone() override;
    void paint (Graphics&) override;
    void resized() override;
    void mouseMove (const MouseEvent&) override;
    void mouseExit (const MouseEvent&) override { hover = -1; PanelCard::gone (*this); repaint(); }
    void mouseDown (const MouseEvent&) override;
    void mouseDrag (const MouseEvent&) override;
    void mouseUp (const MouseEvent&) override;
    void mouseWheelMove (const MouseEvent&, const MouseWheelDetails&) override;
    static const PluginDescription* fromDragId (te::Engine&, const String& id, bool& builtin);
    StringArray tabs { "SYNTH", "INSTR", "DRUM", "FX" };   /* icons::shelvesOf: a plugin's card can bring a new one */
    void showTab (int t) { tabBefore = {}; tab = tabs[jlimit (0, tabs.size() - 1, t)]; scrollY = 0; layoutTiles(); repaint(); }
private:
    Session& s;
    SearchField search;
    struct Item { String name, group, id, key, tab, format; bool drum = false, fx = false; std::optional<PluginDescription> desc; };
    Array<Item> items;
    struct Placed { int item; Rectangle<float> r; };
    Array<Placed> placed;
    Array<std::pair<String, float>> headers;
    struct Chip { int id; String text; Rectangle<float> r; };   /* -2 ALL, -1 stars, >= 0 a folder, -3 new */
    Array<Chip> chips;
    Array<Rectangle<float>> tabRects;
    int tabAt (Point<float> p) const { for (int i = 0; i < tabRects.size(); ++i) if (tabRects[i].contains (p)) return i; return -1; }
    String tab { "SYNTH" }, tabBefore;      /* an audio track shows FX by itself, the next instrument track brings the old one back */
    te::EditItemID trackSeen;
    void followTrack();
    int shelf = -2, dropChip = -99, topH = 120;
    int hover = -1, scrollY = 0, contentH = 0;
    bool dragging = false;
    Rectangle<float> findRow;   /* under the last tile: something missing? */
    void rebuild();
    void layoutTiles();
    bool shows (const Item&) const;
    int tileAt (Point<float>) const;
    int chipAt (Point<float>) const;
    void tileMenu (int);
    friend struct TakesTest; friend struct NotesTest; friend struct FadersTest; friend struct CrackleTest; friend struct BarsTest; friend struct PhotosTest;
    PopupMenu menuOf (int);
    void chipMenu (int);
    void newFolder (std::function<void (int)>);
    void changeListenerCallback (ChangeBroadcaster*) override { followTrack(); rebuild(); }
};

/* ---------------------------------------------------------------------- MOD (modulators) --- */
class ModCard;
class ModView : public Component, private ChangeListener
{
public:
    explicit ModView (Session&);
    ~ModView() override;
    void paint (Graphics&) override;
    void resized() override;
private:
    Session& s;
    OwnedArray<CapButton> adders;
    Viewport viewport;
    Component content;
    OwnedArray<ModCard> cards;
    te::EditItemID shownTrack;
    void add (int kind);
    void rebuild();
    void changeListenerCallback (ChangeBroadcaster*) override;
};

class TrackView : public Component, public DragAndDropContainer, public FileDragAndDropTarget, private ChangeListener
{
    friend struct CrateTest; friend struct ToolsTest; friend struct DocPics; friend struct TakesTest; friend struct NotesTest; friend struct FadersTest; friend struct CrackleTest; friend struct BarsTest; friend struct PhotosTest;
public:
    static Image ideaMenuPicture (Session&, const String& typed = {}, Session::IdeaChoice* got = nullptr, String* told = nullptr);   /* self-test: the IDEA menu as a picture */
    /* a sample dragged from SAMPLES over the NOTES tab opens the drums, so it can go onto the docked machine */
    bool isInterestedInFileDrag (const StringArray& f) override { return f.size() > 0 && File (f[0]).hasFileExtension ("wav;aif;aiff;flac;ogg;mp3"); }
    void fileDragMove (const StringArray&, int x, int y) override { if (lower != drumsT && notesTab.getBounds().contains (x, y)) setLower (drumsT); }
    void filesDropped (const StringArray& f, int, int) override   /* dropped anywhere else: new audio tracks at the start */
    {
        Array<File> fs; for (auto& x : f) fs.add (File (x));
        s_.importAudio (fs, nullptr, 0.0);
    }
    TrackView (Session&, Host&);
    ~TrackView() override { s_.removeChangeListener (this); }
    void paint (Graphics&) override;
    void resized() override;
    /* the lower zone (Cubase's MixConsole / Editor / Drum Machine ... tabs): everything under the arrangement */
    enum { editT = 0, mixT, modsT, pluginT, drumsT, samplerT, chordsT, remoteT, samplesT, po16T };
    void setLower (int which);           /* -1 closed */
    int lowerTab() const { return lower; }
    /* BEAT: the arrangement makes room for the big step view; tabs, instruments and devices stay */
    void setBeat (bool);
    void modeChanged() { desk.refresh(); if (lower >= 0) setLower (lower); else resized(); tools.repaint(); repaint(); }      /* BEGINNER / PRO: other tools, other tabs */
    bool beatShown() const { return beatOn; }
    BeatGrid& beatGrid() { return grid; }
    void showTab (int which, bool big) { maxed = big; setLower (which); }
    void openBig (int which) { showTab (which, false); }   /* never big by itself: the height stays the one you set (or a third) */
    void finishSong() { tools.finishSong(); }   /* F1N1SH */
    void adopt (Component& drums, MixView& mix);   /* MainView's beat rack and its full mixer live down here */
    bool showPlugin (te::Plugin&);       /* the plugin's own panel in the lower zone */
    te::Plugin* openPlugin() const { return lower == pluginT ? docked.shown() : nullptr; }   /* the one that is on show there */
    void closePlugin();
    void isBack (te::Plugin&);           /* its own window was closed: here again, if the zone is still waiting for it */
    void isElsewhere (te::Plugin&);      /* its panel floats: the zone says so instead of showing another track's */
    void keysStayHere();                 /* a plugin's panel takes the keyboard as it opens: back to where it was */
    void setTool (int t) { arrange.setTool (t); }
    Arrange& arrangement() { return arrange; }
    int editorSelfTest() { setLower (editT); return keys.selfTest(); }
    String editorStepTest() { setLower (editT); return keys.stepTest(); }
    Component& toolStrip() { return tools; }                   /* stands in the bar at the top (MainView::resized) */
    std::function<void()> onQuantize;
    Rectangle<int> ideaArea() { return getLocalArea (&tools, tools.item (5).toNearestInt()); }   /* the tour points at IDEA */
private:
    Session& s_;
    Arrange arrange;
    BeatGrid grid;
    bool beatOn = false; int lowerBefore = 0;
    struct Tools : Component, TooltipClient
    {
        Tools (Session& se, Arrange& a);
        ~Tools() override;
        void finishSong();                     /* F1N1SH: the window with the plan */
        std::unique_ptr<class FinishWindow> finishWin;
        Session& s; Arrange& arr;
        String tip;
        String getTooltip() override { return tip; }
        void paint (Graphics&) override;
        void mouseDown (const MouseEvent&) override;
        void mouseMove (const MouseEvent&) override;
        /* BEGINNER: arrow, scissors, eraser and pencil (another one only while it is in the hand) */
        bool toolShown (int t) const { return s.pro() || t == 1 || t == 3 || t == 5 || t == 8 || t == Arrange::tint || arr.tool == t; }
        static constexpr int tools = 13, items = 9;      /* (room for) */
        using ToolSpots = std::array<Rectangle<float>, tools>; using ItemSpots = std::array<Rectangle<float>, items>;
        static Component* colourCard (Arrange&);         /* the colours to pick from */
        Rectangle<float> toolRect (int t) const ;
        Rectangle<float> item (int i) const;   /* 0 SNAP, 1 its grid, 2 Q, 3 its grid, 4 FOLLOW, 5 IDEA, 6 F1N1SH, 7 MERGE (while there is something to merge), 8 the colour COLOUR paints with */
        void lay (ToolSpots& tool, ItemSpots& items, std::vector<Rectangle<float>>& groups) const;
        int over = -1;      /* what is under the mouse: a tool, 20 + an item */
        int at (Point<float>) const; void mouseExit (const MouseEvent&) override { over = -1; repaint(); }
        int mergeShown = 0; double gridsShown = 0; std::function<void()> onQuantize;
        void idea (bool again);   /* the IDEA menu; again: the last idea goes and the next variation comes (right-click IDEA) */
        void makeIdea (Session::IdeaChoice, bool again);
        static Image ideaMenuPicture (Session&, const String&, Session::IdeaChoice*, String*);
        Session::IdeaChoice ideaChoice; bool ideaLoaded = false;
    } tools { s_, arrange };
    DockedPlugin docked;
    CapButton soundTab { "SOUND", 86 }, popOut { "OWN WINDOW", 87 }, sizeBtn { "SIZE: FIT", 89 }, sideBtn { "MIDDLE", 87 };
    int panelSide() const { return jlimit (0, 2, s_.uiSetting ("panelSide", 0)); }      /* 0 in the middle, 1 left, 2 right: then the song goes on beside it. One place for every plugin, kept between starts */
    void setPanelSide (int);
    bool placeBeside (Rectangle<int>);   /* false: no room beside it */
    void sizeMenu();                     /* K1T / 4AM: FIT or a fixed size (readable on a small screen) */
    PianoRoll keys;
    Component* drumsC = nullptr;
    MixView* mixC = nullptr;
    std::unique_ptr<Component> samplerC, chordsC, remoteC, samplesC, po16C;
    CapButton samplesTab { "SAMPLES", 95 };
    /* four tabs that go with the selected track, and MORE for what one needs now and then */
    CapButton mixTab { "MIX", 82 }, notesTab { "NOTES", 81 }, chordsTab { "CHORDS", 85 }, moreTab { "MORE", 88 }, playTab { "KEYBOARD", 90 }, zoneTab { "INSTRUMENTS", 84 }, crateTab { "CRATE", 92 }, deskTab { "CONTROL ROOM", 91 };
    int notesNow() const;                /* the notes of a clip, or the steps of a drum track */
    void openNotes();
    void takeClip();
    void openSound();                    /* the selected track's instrument (or its first effect) */
    void moreMenu();
    static const char* moreName (int which);
    bool soundOpen (te::AudioTrack&) const;
    void pressSound (te::AudioTrack&);
    std::unique_ptr<PlayKeys> playKeys;      /* the piano for the mouse, above the tabs */
    void showPlayKeys (bool on);
    int beforeSound = -1;      /* the tab the small synth in a header took the place of: it comes back */
    te::EditItemID trackSeen;
    void changeListenerCallback (ChangeBroadcaster*) override;      /* another track: NOTES goes along */
    Component* lowerComp (int which) const;
    void tabClick (int which);
    int lastTab = -1; uint32 lastTabAt = 0;
    bool maxed = false;                  /* double-click a tab: the lower zone almost fills the screen */
    std::map<int, int> tabH;             /* the height each tab opens with (this session only) */
    std::map<int, bool> byHand;          /* you dragged it there: it stays exactly there, whatever track or plugin comes */
    static int heightOf (int tab) { return tab == drumsT ? (int) editT : tab; }      /* NOTES is one tab, notes or steps */
    int roomBelow() const { return jmax (200, getHeight() - 30 - (playKeys != nullptr && playKeys->isVisible() ? PlayKeys::tall : 0)); }
    ModView mods;
    InstrumentZone zone;
    ChannelRoom desk;
    CrateView crate_;
    bool zoneOpen = true; int side = 0;      /* the right side: open? 0 the INSTRUMENTS, 1 the CONTROL ROOM, 2 the CRATE */
public:
    void showZone (bool on);             /* the right side, with what was in it last; D4WN remembers */
    void showSide (int which);           /* 0 INSTRUMENTS, 1 CONTROL ROOM, 2 CRATE; pressed again: closed */
    CrateView& crateView() { return crate_; }
    bool crateShown() const { return zoneOpen && side == 2; }
    std::function<void()> onSide;        /* (the switch at the top follows) */
    ChannelRoom& controlRoom() { return desk; }
    bool deskShown() const { return zoneOpen && side == 1; }
    bool zoneShown() const { return zoneOpen; }
    void openLower (bool on) { arrange.openLower (on, nullptr); }      /* the tab that was open last */
private:
    int lower = 0, laidOutH = 0, lowerShut = 0;
    StretchableLayoutManager layout;
    ZoneBar bar { &layout, 1, false };
};

/* ------------------------------------------------------------------------- CHORD MODE bar --- */
class ChordBar : public Component, private Timer
{
public:
    explicit ChordBar (Session&);
    void paint (Graphics&) override;
    void resized() override;
    void refresh();
private:
    Session& s;
    CapButton onBtn { "ON", 120 }, setBtn { "SET", 121 }, followBtn { "FOLLOW", 122 }, splitBtn { "SPLIT", 123 },
              voiceBtn { "CLOSE", 124 }, bassBtn { "BASS", 125 }, setsMenu { "SETS / CODE", 126 };
    struct Pad : Component
    {
        Pad (ChordBar& b, int i) : bar (b), slot (i) {}
        ChordBar& bar;
        int slot;
        Session& s() { return bar.s; }
        void paint (Graphics&) override;
        void mouseDown (const MouseEvent&) override;
        void mouseUp (const MouseEvent&) override;
    };
    OwnedArray<Pad> pads;
    int shownCurrent = -1;
    uint32 seenPresses = 0;
    StringArray unlocked;
    String toast;
    uint32 toastUntil = 0;
    void timerCallback() override;
    void setMenu();
    void fileMenu();
};

/* the window's content: top bar + the three views */
class StartCard;
class MainView : public Component, public DragAndDropContainer, public Host, public ApplicationCommandTarget, public FileDragAndDropTarget
{
public:
    static String tipOf (Component*);                                   /* what the thing under the mouse says about itself */
    String balloonFor (Component& c) { return balloon.getTipFor (c); }   /* self-test */
    friend struct TakesTest; friend struct NotesTest; friend struct FadersTest; friend struct CrackleTest; friend struct BarsTest; friend struct PhotosTest;
    void showShelfTab (int t);   /* (pictures) */
    void closeCardsForRobot();   /* Robot.h */
    void sayForRobot (int n);
    void showShelfTab (const String& name);
    StringArray shelfTabs();
    light::Judge judge; int lightTicks = 0; double lightAt = 0, lightBusy = 0; bool lightSaid = false;
    static inline int hintForced = 0;   /* (a picture of the zoom hint: no mouse there) */
    MainView (te::Engine&);
    bool isInterestedInFileDrag (const StringArray& files) override { for (auto& f : files) if (Session::isPluginFile (File (f))) return true; return false; }
    void filesDropped (const StringArray& files, int, int) override { Array<File> fs; for (auto& f : files) fs.add (File (f)); session.usePluginFiles (fs, nullptr); }
    void openPluginFile();
    SoloLamp& soloLamp() { return top.solo; }   /* tests */
    int editorSelfTest() { setView (1); return track.editorSelfTest(); }
    String editorStepTest() { setView (1); return track.editorStepTest(); }
    ~MainView() override;
    /* the keyboard never wanders into a text box by itself: a click on something that takes no keys, or a view that
       closes, would hand it to the first one (the plugin search) and Space, R, C ... became letters there */
    std::unique_ptr<ComponentTraverser> createKeyboardFocusTraverser() override;
    int focusSelfTest();
    void paint (Graphics&) override;
    void resized() override;
    /* plugins in windows inside D4WN (FLOAT) */
    OwnedArray<FloatPanel> floats;
    void floatPlugin (te::Plugin*);
    void closeFloat (FloatPanel*);
    bool keyPressed (const KeyPress&) override;
    /* KEYS: the computer keyboard plays notes (Session::computerKeys); polled, so a held key gives one long note */
    struct KeysPoll : Timer { MainView& v; explicit KeysPoll (MainView& m) : v (m) {} void timerCallback() override { v.pollKeys(); } };
    std::unique_ptr<KeysPoll> keysPoll;
    bool keysHeld[18] {}, keysOctaveDown[4] {};
    int keysPlaying[18] {};
    void pollKeys();
    bool saveKeyWas = false;   /* Ctrl+S read straight from the keyboard: it saves even while a plugin window has the focus */
    uint32 saveKeyAt = 0;
    void releaseKeys();
    void setView (int);
    void toggleChords() { if (top.view == 1 && track.lowerTab() == TrackView::chordsT) track.setLower (-1); else { setView (1); track.setLower (TrackView::chordsT); } top.repaint(); }
    void showInstrumentMenu (std::function<void (const PluginDescription*)>) override;
    void draw4am();
    void showEffectMenu (std::function<void (const PluginDescription&)>) override;
    void askNewTrack() override;
    void askTemplate();                       /* FILE > Save as template (TemplateCard.h) */
    void askInput (te::AudioTrack&) override;
    std::unique_ptr<NewTrackCard> newTrack;
    std::unique_ptr<TemplateCard> templateCard;
    void quantizeHere();                   /* Q: the notes of NOTES while it is open, else the picked clips */
    void openPhone(); PhoneLink* phone() const { return phoneLink.get(); } PhoneCard* phoneCardShown() const { return phoneCard.get(); }
    std::unique_ptr<class GainWindow> gainWin;
    void openGainWindow();                     /* AUTO GAIN */
    void openAssist (te::AudioTrack&) override;
    AssistCard& assistCard() { return inspector.assistCard(); }

    ApplicationCommandTarget* getNextCommandTarget() override { return nullptr; }
    void getAllCommands (Array<CommandID>&) override {}
    void getCommandInfo (CommandID, ApplicationCommandInfo&) override {}
    bool perform (const InvocationInfo&) override { return false; }

    Session session;
    void showRack() { beat.setPluginMode (false); }
    void showChords() { chordBarShown = true; resized(); }
    void showMod() { track.setLower (2); }
    void showLowerTab (int t) { setView (1); track.setLower (t); }
    void showSamples() { track.setLower (8); }
    BeatGrid& beatGrid() { return track.beatGrid(); }
    Arrange& arrangement() { return track.arrangement(); }
private:
    te::Engine& engine;
    TopBar top;
    BeatView beat;
    TrackView track;
    MixView mix;
    MixRoom mixRoom { session, *this };
    RigView rig;
    LiveView live; friend struct PhoneTest; friend struct CrateTest; friend struct ToolsTest; friend struct DocPics;
    /* the frame: INSPECTOR left - it stays while the view in the middle changes */
    Inspector inspector { session };
    bool inspectorShown = true;
    void showInspector (bool on);
    void toggleZone (int);                /* the three switches left of TRACK */
    /* its arrow: beside the title while it is open, on a narrow edge at the left once it is closed */
    struct Fold : Component, SettableTooltipClient
    {
        static constexpr int edge = 16;
        MainView& v;
        explicit Fold (MainView& m) : v (m) { setRepaintsOnMouseActivity (true); }
        void mouseDown (const MouseEvent&) override { v.toggleZone (0); }
        void paint (Graphics& g) override
        {
            using namespace theme;
            const bool open = v.inspectorShown, hot = isMouseOver();
            auto r = getLocalBounds().toFloat();
            if (! open)
            {
                g.fillAll (theme::dark (0xff0d0f12)); g.setColour (LINE); g.drawVerticalLine (getWidth() - 1, 0, (float) getHeight());
                if (hot) { g.setColour (GLOW.withAlpha (0.10f)); g.fillRect (r); }
                r = r.withHeight (34.0f);
            }
            const auto c = r.getCentre(); const float d = open ? 3.5f : -3.5f;
            Path p; p.startNewSubPath (c.x + d * 0.6f, c.y - 5.0f); p.lineTo (c.x - d * 0.6f, c.y); p.lineTo (c.x + d * 0.6f, c.y + 5.0f);
            g.setColour (hot ? GLOW : DIM); g.strokePath (p, PathStrokeType (1.6f));
        }
    } fold { *this };
    /* the help line at the bottom: says what is under the mouse, always (no pop-ups in the way) */
    static constexpr int bugW = 58;
    CapButton bugBtn { "BUG ?", 39 }, phoneBtn { "PHONE", 40 };
    std::unique_ptr<PhoneLink> phoneLink; std::unique_ptr<PhoneCard> phoneCard;      /* PHONE LINK, and the card with its code */
    static constexpr int phoneW = 64;
    struct HelpLine : Component, Timer { HelpLine() { startTimerHz (12); } void timerCallback() override; void paint (Graphics&) override; String text; int zoomHere = 0; /* 1 the key editor, 2 TRACK / BEAT */ };
    HelpLine help;
    /* TIPS AT THE MOUSE (SETUP > LOOK): the same words as in the line at the bottom, in a balloon beside the mouse */
    struct Balloon : TooltipWindow { Balloon() : TooltipWindow (nullptr, 600) {} String getTipFor (Component&) override; } balloon;
    ChordBar chordBar { session };
    bool chordBarShown = false;
    friend class StartCard;
    friend bool startCardTest (MainView&, bool);
    friend String mineTest (MainView&, const String&);
    std::unique_ptr<FileChooser> chooser;
    std::unique_ptr<Component> startCard, bugCard, palette;
    void scanPlugins();
    void audioSettings();
    /* our own plugins are found by themselves: P0RT4L puts them in <VST3>/SWTDR34MZ, D4WN scans that folder
       quietly after start, one file per tick, so the window never freezes */
    struct SwtdScan : Timer
    {
        explicit SwtdScan (te::Engine&);
        void timerCallback() override;
        te::Engine& engine;
        std::unique_ptr<PluginDirectoryScanner> scanner;
        Array<File> files;          /* SWTD plugins lying loose in the VST3 folder, found by name */
        int found = 0;
        std::function<void (int)> onDone;
    };
    std::unique_ptr<SwtdScan> swtdScan;
    /* installed while D4WN is open (P0RT4L): back in D4WN, the new ones are looked at right away, not at the next start */
    struct FolderWatch : Timer
    {
        explicit FolderWatch (MainView& m) : main (m) { startTimer (1000); }
        void timerCallback() override;
        MainView& main;
        StringArray seen;
        bool front = true, check = false, primed = false;
    };
    std::unique_ptr<FolderWatch> folderWatch;
    /* whoever found a new plugin (SCAN FOR NEW never read its card: an instrument stood under SYNTH until D4WN was started again):
       the list changed, so the cards are read. And three more times: a card can land on the disk after its plugin */
    struct CardWatch : private ChangeListener, private Timer
    {
        explicit CardWatch (MainView& m);
        ~CardWatch() override;
    private:
        void changeListenerCallback (ChangeBroadcaster*) override { round = 0; startTimer (250); }
        void timerCallback() override;
        MainView& main;
        int round = 0;
    };
    std::unique_ptr<CardWatch> cardWatch;
    void lookForSwtd();
public:
    void backInFront() { if (folderWatch != nullptr) { folderWatch->check = true; } }   /* (the self-test) */
    static StringArray swtdFiles();   /* every .vst3 in the VST3 folders, by path (nothing is opened) */
    void openMastering() { mix.openMastering (true); }
    void demoMeters() { mix.demoMeters(); }
    void showInstruments() { if (! track.zoneShown() || track.deskShown() || track.crateShown()) track.showSide (0); }
    void demoDesk() { const int side = session.uiSetting ("controlRoom", 0), open = session.uiSetting ("shelf", 1); if (! track.deskShown()) track.showSide (true); session.setUiSetting ("controlRoom", side); session.setUiSetting ("shelf", open); /* (a picture changes nothing) */ MessageManager::getInstance()->runDispatchLoopUntil (200); track.controlRoom().demoMeters(); track.controlRoom().demoWave(); }
    MasterPage* masterPageNow() { setView (2); return mix.masterPageNow(); }
    void demoScan() { setView (2); mix.demoScan(); }
    void demoDuel() { setView (2); mix.demoDuel(); }
    String checkMastering() { return mix.checkMastering(); }
    MixView& mixer() { return mix; }
    void recordSynth();
    void reportBug();
    void offerCrashReport();
    void lowerZone (int w) { track.setLower (w); }
    void askMode();
    void applyMode();
    /* save, ask for a name the first time; whenSaved asks "save changes?" before the song is closed */
    void saveSong (bool askName, std::function<void()> then = {});
    void whenSaved (std::function<void()> then);
    void offerRestore();
    void intoSong();
    void packDialog (bool presets);
    void exportDialog (bool stems);
    void exportFiles (bool stems);                     /* the file chooser and the export itself */
    void openPalette();
    class CommandPalette* commandPalette() const;      /* self-test */
    void closePalette();
    void startTour (int from = 0);
    void openSetup (int page = 0);
    void closeSetup();
    SetupWindow* setup() { return setupWin.get(); }
    void lowerTab (int which) { track.setLower (which); }   /* (tests) */
    int routingTest() { return inspector.routingSelfTest(); }
    Inspector& insp() { return inspector; }
    Tour* tourComp() { return tour.get(); }
    static bool& noTour() { static bool b = false; return b; }   /* self-tests: no offer on the first start */
private:
    std::unique_ptr<Tour> tour;
    std::unique_ptr<SetupWindow> setupWin;
    std::unique_ptr<Component> setupShade;     /* D4WN goes darker behind SETUP; a click on it closes SETUP */
    void buildTour();
    void offerTour();
    /* the neon clock: breath on the beat, a tube that flickers now and then */
    std::unique_ptr<Timer> striking;
public:
    void strike();
private:
    struct NeonClock : Timer { std::function<void()> tick; void timerCallback() override { if (tick) tick(); } } neon;
    double nextFlicker = 0, flickerEnd = 0;
    struct SurfaceTimer : Timer
    {
        Session& s; int devices = -1, n = 0, lastXruns = 0; String lastAudio;
        explicit SurfaceTimer (Session& x) : s (x) { startTimerHz (30); }
        void timerCallback() override
        {
            if (++n % 60 == 0)   /* every two seconds: a controller plugged in or out? */
            {
                const int now = (int) s.engine.getDeviceManager().getMidiInDevices().size();
                if (now != devices) { devices = now; s.enableInputs(); s.refreshLiveInputs(); }
                /* the audio interface: only watched, never restarted from here (a driver resetting itself, e.g. after
                   its buffer was changed in its own panel, must not be disturbed). What D4WN really gets is shown
                   whenever it changes, with the dropouts the driver counts. */
                auto& dm = s.engine.getDeviceManager().deviceManager;
                auto* dev = dm.getCurrentAudioDevice();
                if (dev == nullptr) s.say ("NO AUDIO - no audio interface open: SETUP > AUDIO");
                else
                {
                    const String now = dev->getName() + "  |  " + String (dev->getCurrentSampleRate(), 0) + " Hz  |  " + String (dev->getCurrentBufferSizeSamples()) + " samples";
                    const int xr = dev->getXRunCount();
                    if (now != lastAudio) { lastAudio = now; lastXruns = xr; Logger::writeToLog ("AUDIO: " + now); s.say ("AUDIO: " + now); }
                    else if (xr > lastXruns + 4)
                    {
                        s.say ("DROPOUTS (" + String (xr) + ") - the computer cannot keep up: a bigger buffer (SETUP > AUDIO) or fewer plugins");
                        Logger::writeToLog ("AUDIO dropouts: " + String (xr) + " on " + now);
                        lastXruns = xr;
                    }
                }
            }
            s.surfaceTick();
        }
    };
    std::unique_ptr<SurfaceTimer> surfaceTimer;
    struct Autosave : Timer { Session& s; explicit Autosave (Session& x) : s (x) { startTimer (120000); } void timerCallback() override { s.autosave(); } };
    std::unique_ptr<Autosave> autosaver;
};
