#include <thread>
#include <set>
#include <exception>
bool d4wnOnlySoftwareGpu();   /* src/WinGpu.cpp */
int d4wnColourOnScreen (void* window);
/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
#include "ui/FourAmView.h"
#include "ui/Views.h"
#include "ui/StartScreen.h"
#include "SayDo.h"
#include "ui/CommandPalette.h"
#include "TestCard.h"
#include "TestExternal.h"
#include "TestInputs.h"
#include "TestGain.h"
#include "TestBars.h"
#include "ui/MasterGate.h"
#include "TestTakes.h"
#include "TestPhotos.h"
#include "TestTemplates.h"
#include "TestNotes.h"
#include "TestFourAm.h"
#include "TestFaders.h"
#include "TestPhone.h"
#include "TestEars.h"
#include "TestCrate.h"
#include "TestTools.h"
#include "TestDocPics.h"
#include "TestAudioRec.h"
#include "TestMidiTake.h"
#include "TestIdea.h"
#include "TestStart.h"
#include "ui/ChannelRows.h"
#include "ui/Light.h"
#include "StateBridge.h"
#include "ui/InstrumentIcons.h"
#include "ui/PluginWindow.h"
#include "ui/SampleBrowser.h"
#include "ui/BlindWindow.h"
#include "ui/FinishWindow.h"
#include "ui/CyberAlert.h"
#include "Safety.h"
#include "MasterPlugin.h"
#include "Monitor.h"
#include "ClockIn.h"
#include <thread>
#include "Po16.h"
#include <ctime>
#include "KitPlugin.h"
#include "Surface.h"
#include "BinaryData.h"
#include "ui/Hologram.h"
#include "ui/CityWindow.h"
#include "ui/BugReport.h"
#include "PluginScan.h"
#include "SwitchTest.h"
#include "TestCrackle.h"
#include "TestPhoneGlide.h"
#include "Robot.h"

#if D4WN_FILM
int d4wnFilm (te::Engine&, const juce::StringArray&);   /* Film.cpp */
#endif
namespace tracktion { inline namespace engine { extern std::function<void (const juce::PluginDescription&, juce::MemoryBlock&)> d4wnStateBridge; extern std::function<void (juce::AudioProcessor&)> d4wnUnloads; } }   /* tools/engine_patch.cmake */

#if JUCE_WINDOWS
std::string windowsCrashReport (void* exceptionPointers);   /* WinKeys.cpp */
void windowsCrashDump (void* exceptionPointers, const wchar_t* file);
void windowsCrashTest();
#if JUCE_WINDOWS
void quietCrashDialogs();
#endif
#endif

File logFile() { return d4wnHome().getChildFile ("d4wn.log"); }

/* D4WN --shot <file.png> <view 0|1|2> [w h]: renders a view to a PNG without a window (for checks and CI) */
class D4wnApp : public JUCEApplication
{
public:
    const String getApplicationName() override { return DAW_APP_NAME; }
    const String getApplicationVersion() override { return DAW_VERSION; }
    /* one D4WN at a time - except test, screenshot and render runs, which must never hand off to a running D4WN
       (a test would "pass" without having run) */
    bool moreThanOneInstanceAllowed() override
    {
        const auto cmd = JUCEApplicationBase::getCommandLineParameters();
        return cmd.contains ("--shot") || cmd.contains ("--film") || cmd.contains ("--export") || cmd.contains ("--render") || cmd.contains ("--appicon") || cmd.contains ("--switchtest") || cmd.contains ("--tunetest") || cmd.contains ("--robot") || cmd.contains ("--song ")
            || cmd.contains (pluginscan::uid);   /* the plugin-scan helper is a second copy of D4WN */
    }

    void initialise (const String& cmd) override
    {
        /* started as the plugin-scan helper: only that, no window, no engine */
        if (cmd.contains (pluginscan::uid))
        {
            auto w = std::make_unique<pluginscan::Worker>();
            if (w->initialiseFromCommandLine (cmd, pluginscan::uid))
            {
               #if JUCE_MAC
                Process::setDockIconVisible (false);
               #endif
               #if JUCE_WINDOWS
                quietCrashDialogs();   /* a plugin that crashes here: no Windows error box */
               #else
                pluginscan::endQuietly();
               #endif
                scanWorker = std::move (w);
                return;
            }
        }
        LookAndFeel::setDefaultLookAndFeel (&look);
        logFile().getParentDirectory().createDirectory();
        if (logFile().getSize() > 2000000) logFile().deleteFile();
        logger.reset (new FileLogger (logFile(), "D4WN " + String (DAW_VERSION) + " - " + SystemStats::getOperatingSystemName(), 0));
        Logger::setCurrentLogger (logger.get());
        /* the engine's built-in synth is called 4AM in D4WN (its engine name belongs to Tracktion's Waveform) */
        LocalisedStrings::setCurrentMappings (new LocalisedStrings ("language: English\n\"4OSC\" = \"4AM CLASSIC\"\n\"4OSC Plugin\" = \"4AM CLASSIC\"\n", false));
        /* a crash leaves its trace in the log (the autosave brings the song back at the next start) */
        SystemStats::setApplicationCrashHandler ([] (void* info) {
            String report = "CRASH " + String (DAW_VERSION) + "\n";
           #if JUCE_WINDOWS
            report << String (windowsCrashReport (info));
           #else
            ignoreUnused (info);
           #endif
            report << SystemStats::getStackBacktrace();
            if (auto* l = Logger::getCurrentLogger()) l->writeToLog (report);
            logFile().getSiblingFile ("crash.txt").replaceWithText (report);   /* the last crash, easy to find and send */
           #if JUCE_WINDOWS
            windowsCrashDump (info, logFile().getSiblingFile ("crash.dmp").getFullPathName().toWideCharPointer());
           #endif
        });
        /* an exception nobody caught ends a program without a crash in Windows' eyes (abort, no report):
           D4WN writes down what it was first */
        std::set_terminate ([] {
            String report = "CRASH " + String (DAW_VERSION) + " - uncaught exception: ";
            try { if (auto e = std::current_exception()) std::rethrow_exception (e); report << "(none)"; }
            catch (const std::exception& ex) { report << ex.what(); }
            catch (...) { report << "(not a std::exception)"; }
            report << "\n" << SystemStats::getStackBacktrace();
            if (auto* l = Logger::getCurrentLogger()) l->writeToLog (report);
            logFile().getSiblingFile ("crash.txt").replaceWithText (report);
            std::abort();
        });
        /* D4WN_SMOKE=seconds: start normally, quit after that long (the Windows build checks the real start with it) */
        if (const int smoke = SystemStats::getEnvironmentVariable ("D4WN_SMOKE", {}).getIntValue(); smoke > 0)
            Timer::callAfterDelay (smoke * 1000, [this]
            {
                /* the window is open by then, and the start screen has been and gone */
                const bool open = window != nullptr && window->isShowing(), through = startScreen == nullptr && (! StartScreen::wanted() || startPictures > 30);
                std::printf ("smoke: %s, window %s\n", startReport.toRawUTF8(), open ? "open" : "NOT OPEN");
                if (! open || ! through) JUCEApplicationBase::getInstance()->setApplicationReturnValue (4);
                const int clips = Hologram::readableClips();   /* (her clips are a file of their own: it must have come along) */
                std::printf ("smoke: alive, %d dance clips\n", clips); std::fflush (stdout);
                if (clips == 0 || clips != Hologram::clipCount()) JUCEApplicationBase::getInstance()->setApplicationReturnValue (3);
                JUCEApplicationBase::quit();
            });
        auto args = StringArray::fromTokens (cmd, true);
        if (! args[0].startsWith ("--") && StartScreen::wanted()) { startWithScreen(); return; }
       #if JUCE_WINDOWS
        if (args[0] == "--crashtest") { windowsCrashTest(); quit(); return; }
       #endif
        makeEngine(); openAudio(); teachEngine();
        if (args[0] == "--appicon")   /* the program icon (resources/d4wn-icon.png): the sun of the logo on a dark tile */
        {
            const int n = 1024;
            Image img (Image::ARGB, n, n, true);
            {
                Graphics g (img);
                auto r = Rectangle<float> (0, 0, (float) n, (float) n).reduced (n * 0.06f);
                g.setGradientFill (ColourGradient (theme::dark (0xff1c2026), r.getX(), r.getY(), theme::dark (0xff07080a), r.getX(), r.getBottom(), false));
                g.fillRoundedRectangle (r, n * 0.2f);
                g.setColour (Colour (0x22ffffff));
                g.drawRoundedRectangle (r.reduced (2), n * 0.2f, 4.0f);
                theme::sun (g, r.reduced (n * 0.17f).translated (0, -n * 0.03f));
                theme::dawnLine (g, Rectangle<float> (r.getX() + n * 0.2f, r.getBottom() - n * 0.2f, r.getWidth() - n * 0.4f, n * 0.022f));
            }
            File (args[1]).deleteFile();
            File outFile (args[1]);
            FileOutputStream out (outFile);
            PNGImageFormat().writeImageToStream (img, out);
            quit(); return;
        }
        if (args[0] == "--icons")
        {
            StringArray names { "HERZRASEN", "DRUMFRUIT INSECT", "HEXENKESSEL", "T000R!", "MF FRANZBAER", "COLLAPSE", "PROBLEM 6", "PROBLEM 12", "F1VE", "TREEGONE",
                                "SUPERLOVA", "PIPAPO", "HERRIN", "BA-55", "SUEDPOL 1A", "HOLZWEG", "U-BOOT", "SAUNA", "DROHNE", "4AM" };
            if (args.size() > 2) names = StringArray::fromTokens (args[2], ",", "");   /* --icons out.png "A,B,C": just these */
            Image img (Image::RGB, 5 * 150 + 10, 4 * 128 + 10, true);
            Graphics g (img);
            g.fillAll (theme::dark (0xff0c0d10));
            for (int i = 0; i < names.size(); ++i)
                icons::draw (g, Rectangle<float> (10.0f + (float) (i % 5) * 150, 10.0f + (float) (i / 5) * 128, 140, 118), names[i], i < 6, i == 2);
            File (args[1]).deleteFile();
            File outFile (args[1]);
            FileOutputStream out (outFile);
            PNGImageFormat().writeImageToStream (img, out);
            quit(); return;
        }
        if (args[0] == "--render" || args[0] == "--export") Session::starterContent = true;   /* tests: something to hear */
        if (args[0].startsWith ("--")) PluginPhotos::on() = false;   /* tests: only the one that is about them */
        if (args[0].startsWith ("--")) PanelPics::source().clear();   /* tests and pictures: nothing from the web */
        if (args[0] == "--shot") { shot (args); return; }
       #if D4WN_FILM
        if (args[0] == "--film") { setApplicationReturnValue (d4wnFilm (*engine, args)); quit(); return; }
       #endif
        if (args[0] == "--render") { render (args); return; }
        if (args[0] == "--tunetest") { tuneTest (args); return; }
        if (args[0] == "--song") { setApplicationReturnValue (hearSong (args)); quit(); return; }
        if (args[0] == "--switchtest") { setApplicationReturnValue (switchtest::run (*engine, args.size() > 1 ? args[1].unquoted() : String())); quit(); return; }
        if (args[0] == "--export")   /* the in-app export path: song + stems + bounce, on the render thread */
        {
            int code = 1;
            {
                Session s (*engine);
                s.setupSong (Session::beats | Session::synths, Session::Mode::pro);
                s.revealExports = false;
                /* its own folder only: never the folder it was started from (an empty argument wiped it once) */
                const File dir (args.size() > 1 && args[1].trim().isNotEmpty()
                                    ? File::getCurrentWorkingDirectory().getChildFile (args[1]).getChildFile ("d4wn-export-test")
                                    : File::getSpecialLocation (File::tempDirectory).getChildFile ("d4wn-export-test"));
                dir.deleteRecursively();
                if (SystemStats::getEnvironmentVariable ("D4WN_BLOCK", {}).isNotEmpty())
                {
                    dir.createDirectory();
                    for (int k = 0; k < 3; ++k)
                    {
                        auto p = s.renderParamsFor (dir.getChildFile ("block" + String (k) + ".wav"), k == 0, k == 0 ? nullptr : s.tracks()[k - 1]);
                        te::Renderer::renderToFile ("x", p);
                    }
                }
                else if (SystemStats::getEnvironmentVariable ("D4WN_TWICE", {}).isNotEmpty()) { s.exportSong (dir.getChildFile ("a.wav")); s.exportSong (dir.getChildFile ("b.wav")); }
                else if (SystemStats::getEnvironmentVariable ("D4WN_STEMS_ONLY", {}).isEmpty()) s.exportSong (dir.getChildFile ("song.wav"));
                if (SystemStats::getEnvironmentVariable ("D4WN_TWICE", {}).isEmpty())
                {
                    s.exportStems (dir.getChildFile ("stems"));
                    if (auto* t = s.tracks()[1]) s.bounceInPlace (*t);
                }
                const auto start = Time::getMillisecondCounter();
                while (s.exporting() && Time::getMillisecondCounter() - start < 120000)
                    MessageManager::getInstance()->runDispatchLoopUntil (50);
                MessageManager::getInstance()->runDispatchLoopUntil (200);
                AudioFormatManager fm; fm.registerBasicFormats();
                for (auto& f : dir.findChildFiles (File::findFiles, true, "*.wav"))
                {
                    std::unique_ptr<AudioFormatReader> rd (fm.createReaderFor (f));
                    float lo = 0, hi = 0;
                    if (rd) { Range<float> r[2]; rd->readMaxLevels (0, rd->lengthInSamples, r, (int) jmin (2u, rd->numChannels)); lo = r[0].getStart(); hi = r[0].getEnd(); }
                    std::printf ("%s: %.1f s, peak %.3f\n", f.getFileName().toRawUTF8(), rd ? rd->lengthInSamples / rd->sampleRate : 0.0, rd ? jmax (-lo, hi) : 0.0f);
                }
                std::printf ("tracks after bounce: %d, original muted: %d\n", s.tracks().size(), s.tracks()[1] != nullptr && s.tracks()[1]->isMuted (false));
                code = dir.getChildFile ("song.wav").existsAsFile() ? 0 : 1;
            }
            setApplicationReturnValue (code);
            quit();
            return;
        }
        window = std::make_unique<Window> (*engine);
        window->open();
        if (args.size() > 0 && args[0] == "--robot")   /* a test: somebody who clicks everything (Robot.h, tools/robot.sh) */
            if (auto* mv = dynamic_cast<MainView*> (window->getContentComponent()))
                theRobot = std::make_unique<Robot> (*window, *mv, Robot::parse (args), [this] (int fails) { setApplicationReturnValue (fails > 0 ? 1 : 0); quit(); });
    }

    /* ---------------------------------------------------------------- loading, in steps: one after the other, or under the start screen */
    void makeEngine()
    {
        /* the master carries more than four things (EQ, COMP, MASTER, STR34M1X, REFERENCE, MONITOR, SAFETY ...):
           the engine's default limit of four silently refused the rest */
        /* the audio guard: did the last run die while an audio interface was being opened? Then the saved device is
           not opened again (it would crash again, at every start) - D4WN starts with the default one and says so */
        const auto audioMark = audioOpeningFile();
        const auto cmd = getCommandLineParameters();
        const bool audioRecover = audioMark.existsAsFile() && ! cmd.contains ("--shot") && ! cmd.contains ("--export");
        const String lastAudio = audioRecover ? audioMark.loadFileAsString().trim() : String();
        struct Behaviour : te::EngineBehaviour
        {
            explicit Behaviour (bool r) : recover (r) {}
            bool recover;
            te::EditLimits getEditLimits() override { te::EditLimits l; l.maxNumMasterPlugins = 32; l.maxPluginsOnTrack = 32; return l; }
            /* the interface is opened below by D4WN itself, without its inputs until a song needs them (no mic
               question on a Mac) */
            bool autoInitialiseDeviceManager() override { return false; }
            bool shouldOpenAudioInputByDefault() override { return false; }
            /* a beat is a quarter note in every time signature (tools/engine_patch.cmake, Bars.h) */
            bool lengthOfOneBeatDependsOnTimeSignature() override { return false; }
            /* the inputs in pairs, and every one on its own as well: a microphone is mono */
            bool isDescriptionOfWaveDevicesSupported() override { return true; }
            void describeWaveDevices (std::vector<te::WaveDeviceDescription>& d, AudioIODevice& device, bool isInput) override
            {
                d.clear();      /* (the engine hands over what the interface before this one had) */
                const int n = (isInput ? device.getInputChannelNames() : device.getOutputChannelNames()).size();
                for (int i = 0; i < n; i += 2) d.push_back (te::WaveDeviceDescription::withNumChannels ({}, (uint32_t) i, i + 1 < n ? 2u : 1u, true));
                if (isInput) for (int i = 0; i < n; ++i) if (i % 2 == 1 || i + 1 < n) d.push_back (te::WaveDeviceDescription::withNumChannels ({}, (uint32_t) i, 1u, true));
            }
        };
        engine = std::make_unique<te::Engine> (DAW_APP_NAME, std::make_unique<ExtendedUIBehaviour>(), std::make_unique<Behaviour> (audioRecover));
        /* every plugin is written down before it is loaded: a crash has a name then */
        auto& pm = engine->getPluginManager();
        pm.createPluginInstance = [load = pm.createPluginInstance] (const PluginDescription& d, double rate, int block, String& error)
        {
            Logger::writeToLog ("PLUGIN: loading " + d.name + " " + d.version + " (" + d.pluginFormatName + ", " + d.manufacturerName + ") " + d.fileOrIdentifier);
            const auto t0 = Time::getMillisecondCounter();
            auto p = load (d, rate, block, error);
            Logger::writeToLog ("PLUGIN: " + d.name + (p != nullptr ? " loaded, " + String (Time::getMillisecondCounter() - t0) + " ms, " + String (p->getTotalNumInputChannels()) + " in, " + String (p->getTotalNumOutputChannels()) + " out" : " did not load: " + error));
            return p;
        };
        if (audioRecover)
        {
            Logger::writeToLog ("Audio guard: the last run died while opening audio (" + lastAudio + ") - starting with the default device");
            engine->getPropertyStorage().removeProperty (te::SettingID::audio_device_setup);
            afterOpening (2500, [] {
                tellUser (MessageBoxIconType::WarningIcon, "AUDIO",
                    "Last time D4WN closed while opening the audio interface (its driver crashed).\n\n"
                    "So it starts with the standard audio device now. Your songs are fine.\n\n"
                    "Try the interface again in SETUP > AUDIO - or use Windows Audio, that works with every interface.");
            });
        }
    }

    void openAudio()
    {
        const auto audioMark = audioOpeningFile();
        audioMark.getParentDirectory().createDirectory();
        audioMark.replaceWithText ("start");
        d4wn::inputs::start (*engine);   /* the stored (or, after a crash, the standard) device - inputs only if wanted */
        audioMark.deleteFile();
    }

    void teachEngine()
    {
        /* plugins are looked at in a helper process: one that crashes there doesn't take D4WN down */
        engine->getPluginManager().knownPluginList.setCustomScanner (std::make_unique<pluginscan::Scanner>());
        engine->getPluginManager().createBuiltInType<SafetyPlugin>();
        engine->getPluginManager().createBuiltInType<MasterPlugin>();
        engine->getPluginManager().createBuiltInType<StripEqPlugin>();
        engine->getPluginManager().createBuiltInType<ConsolePlugin>();
        engine->getPluginManager().createBuiltInType<FourAmPlugin>();
        engine->getPluginManager().createBuiltInType<ConsoleCompPlugin>();
        engine->getPluginManager().createBuiltInType<VcaGainPlugin>();
        engine->getPluginManager().createBuiltInType<ChordModePlugin>();
        engine->getPluginManager().createBuiltInType<PerformPlugin>();
        engine->getPluginManager().createBuiltInType<GatePlugin>();
        engine->getPluginManager().createBuiltInType<PrePlugin>();
        engine->getPluginManager().createBuiltInType<PumpPlugin>();
        engine->getPluginManager().createBuiltInType<VoiceTunePlugin>();
        match::install();
        te::d4wnHand = [] (te::AutomatableParameter& p, int what) { return Session::byHand (p, what); };
        te::d4wnUnloads = [] (AudioProcessor& p) { DockedPlugin::letGo (p); };
        te::d4wnStateBridge = [] (const PluginDescription& d, MemoryBlock& chunk) { statebridge::translate (d.pluginFormatName, d.fileOrIdentifier, chunk); };
        engine->getPluginManager().createBuiltInType<NoteFxPlugin>();
        engine->getPluginManager().createBuiltInType<KitPlugin>();
        engine->getPluginManager().createBuiltInType<ReferencePlugin>();
        engine->getPluginManager().createBuiltInType<MonitorPlugin>();
    }

    /* the start as everybody sees it: the sign over the city, the loading under it, then the window (StartScreen.h) */
    void startWithScreen()
    {
        opening().held = true;
        Desktop::getInstance().setGlobalScaleFactor ((float) uiSizeFor (uiSize(), screenAt100 (nullptr)) / 100.0f);
        const auto dot = String (CharPointer_UTF8 (" \xc2\xb7 "));
        std::vector<StartScreen::Step> steps;
        steps.push_back ([this] (StartScreen& s) { makeEngine(); s.say (0.10f, "AUDIO ENGINE"); s.upTo (0.26f); });
        steps.push_back ([this, dot] (StartScreen& s) {
            openAudio();
            auto* dev = engine->getDeviceManager().deviceManager.getCurrentAudioDevice();
            s.say (0.26f, dev != nullptr ? "SOUND CARD" + dot + String (roundToInt (dev->getCurrentSampleRate())) + " HZ" : "NO SOUND CARD" + dot + "SEE SETUP"); s.upTo (0.46f); });
        steps.push_back ([this] (StartScreen&) { teachEngine(); });
        steps.push_back ([this, dot] (StartScreen& s) {
            window = std::make_unique<Window> (*engine);
            int keys = 0; for (auto& d : engine->getDeviceManager().getMidiInDevices()) if (dynamic_cast<te::PhysicalMidiInputDevice*> (d.get()) != nullptr) ++keys;
            s.say (0.46f, "MIDI" + dot + (keys == 0 ? String ("NOTHING CONNECTED") : String (keys) + (keys == 1 ? " INPUT" : " INPUTS")));
            auto* mv = dynamic_cast<MainView*> (window->getContentComponent());
            const int synths = mv != nullptr ? mv->session.swtdInstruments().size() : 0;
            s.say (0.60f, "INSTRUMENTS" + dot + (synths == 0 ? String ("4AM IS WARM") : String (synths) + " FOUND"));
            s.say (0.78f, "MIXER AND STAGE"); s.say (0.92f, "STRIKING THE NEON"); s.say (0.998f, "GOOD MORNING"); });
        startScreen = std::make_unique<StartScreen> (Window::screenOfLastTime(), String (DAW_VERSION), theme::calm(), std::move (steps),
            [this] { if (window != nullptr) window->open(); openingDone(); },
            [this] { if (startScreen == nullptr) return; startPictures = startScreen->picturesShown(); startReport = startScreen->report(); Logger::writeToLog (startReport); startScreen.reset(); });
    }

    void shutdown() override
    {
        startScreen.reset(); opening().later.clear();   /* (closed while it was still loading) */
        if (scanWorker != nullptr) { scanWorker.reset(); return; }
        if (auto* l = Logger::getCurrentLogger()) l->writeToLog ("D4WN closed normally");   /* no such line: it did not end on its own */
        theRobot.reset();
        window.reset();
        engine.reset();
        theme::releaseCaches();
        LookAndFeel::setDefaultLookAndFeel (nullptr);
        Logger::setCurrentLogger (nullptr);
        logger.reset();
    }

    void unhandledException (const std::exception* e, const String& file, int line) override
    {
        const String report = "CRASH " + String (DAW_VERSION) + " - unhandled exception: " + (e != nullptr ? String (e->what()) : String ("?"))
                            + " at " + file + ":" + String (line) + "\n" + SystemStats::getStackBacktrace();
        if (auto* l = Logger::getCurrentLogger()) l->writeToLog (report);
        logFile().getSiblingFile ("crash.txt").replaceWithText (report);
    }

    void systemRequestedQuit() override
    {
        if (robotOn()) return;   /* the robot found QUIT: it is not done yet */
        if (window != nullptr)
            if (auto* mv = dynamic_cast<MainView*> (window->getContentComponent()))
            {
                mv->whenSaved ([this] {
                    if (auto* m = dynamic_cast<MainView*> (window->getContentComponent())) m->session.clearAutosave();
                    quit();
                });
                return;
            }
        quit();
    }

private:
    struct Window : public DocumentWindow
    {
        explicit Window (te::Engine& e) : DocumentWindow (String (DAW_APP_NAME) + " " + DAW_VERSION, theme::BG, allButtons, false)   /* (not on the desktop before open(): the start screen stands there) */
        {
            Desktop::getInstance().setGlobalScaleFactor ((float) uiSizeFor (uiSize(), screenAt100 (nullptr)) / 100.0f);   /* SETUP > LOOK */
            setUsingNativeTitleBar (true);
            setContentOwned (new MainView (e), false);
            /* draw on the graphics card: smooth meters, playheads and scrolling (falls back to software by itself) */
            /* off with D4WN_NO_GL=1 or "gl"=0 in the settings, for graphics drivers that draw black */
            glCrashCheck();
            /* Windows: JUCE draws with Direct2D, that is the graphics card already - OpenGL on top only adds old drivers' bugs */
           #if JUCE_WINDOWS
            useGl = false;
           #else
            useGl = settings().getBoolValue ("gl", true) && gpuDrawing() && SystemStats::getEnvironmentVariable ("D4WN_NO_GL", {}).isEmpty();
           #endif
            if (useGl)
            {
                gl.setComponentPaintingEnabled (true);
                gl.attachTo (*getContentComponent());
                glCheck();
            }
            setResizable (true, false);
            setResizeLimits (leastW, leastH, 10000, 10000);
            /* a pleasant first size: at most 1600 x 960 and 85 % of the screen */
            auto area = Desktop::getInstance().getDisplays().getPrimaryDisplay()->userArea;
            centreWithSize (jmin (1600, (int) (area.getWidth() * 0.85)), jmin (960, (int) (area.getHeight() * 0.85)));
        }
        /* everything is loaded: here it is */
        void open()
        {
            opened = true;
            addToDesktop();
            const auto area = Desktop::getInstance().getDisplays().getPrimaryDisplay()->userArea;
            /* the last size and place, maximised included - on whichever screen it was, never off-screen
               (JUCE's window state knows about several displays and their scaling) */
            if (auto saved = settings().getValue ("windowState"); saved.isNotEmpty())
            {
                restoreWindowStateFromString (saved);
                const auto all = Desktop::getInstance().getDisplays().getTotalBounds (true);
                if (getBounds().getIntersection (all).getWidth() < 300 || getWidth() < leastW || getHeight() < leastH)
                    centreWithSize (jmin (1600, (int) (area.getWidth() * 0.85)), jmin (960, (int) (area.getHeight() * 0.85)));
            }
            setVisible (true);
            /* no real graphics card (only Windows' software stand-in): draw in software - Direct2D crashed there */
            if (d4wnOnlySoftwareGpu())
                if (auto* peer = getPeer())
                {
                    const auto engines = peer->getAvailableRenderingEngines();
                    for (int i = 0; i < engines.size(); ++i)
                        if (engines[i].containsIgnoreCase ("software")) { peer->setCurrentRenderingEngine (i); light::onCard() = false; break; }
                }
            /* in front of the folder it was started from (Windows keeps a new window behind it otherwise) */
            Process::makeForegroundProcess();
            toFront (true);
            Timer::callAfterDelay (400, [sp = Component::SafePointer<Component> (this)] { if (sp != nullptr) { Process::makeForegroundProcess(); sp->toFront (true); } });
            getContentComponent()->grabKeyboardFocus();
            if (auto* mv = dynamic_cast<MainView*> (getContentComponent()))
                {
                    mv->strike();
                    if (mv->session.mode() == Session::Mode::unset) mv->askMode();
                    mv->offerRestore();
                }
        }
        /* the screen the window was on last time (nullptr: the main one) */
        static const Displays::Display* screenOfLastTime()
        {
            auto& all = Desktop::getInstance().getDisplays();
            const auto r = Rectangle<int>::fromString (settings().getValue ("windowState").replace ("fs", "").trim());
            return r.isEmpty() ? all.getPrimaryDisplay() : all.getDisplayForPoint (r.getCentre());
        }
        bool opened = false;   /* (closed while it was still loading: the window has no place yet, the old one stays) */
        ~Window() override { if (opened) settings().setValue ("windowState", getWindowStateAsString()); glAsk.reset(); if (useGl) gl.detach(); clearContentComponent(); }
        OpenGLContext gl;
        bool useGl = true;
        /* the last crash happened inside a graphics driver's OpenGL (old Intel HD: ig4icd64 etc.)? Then D4WN draws without
           the graphics card from now on (SETUP can switch it back). Looked at once per crash. */
        static void glCrashCheck()
        {
            const auto crash = logFile().getSiblingFile ("crash.txt"), seen = d4wnHome().getChildFile ("gpu-crash-seen.txt");
            if (! crash.existsAsFile()) return;
            const auto when = String (crash.getLastModificationTime().toMilliseconds());
            if (seen.loadFileAsString().trim() == when) return;
            seen.getParentDirectory().createDirectory();
            seen.replaceWithText (when);
            const auto t = crash.loadFileAsString().toLowerCase();
            const bool gpu = t.contains ("opengl32.dll") || t.contains ("icd64.dll") || t.contains ("icd32.dll") || t.contains ("nvoglv") || t.contains ("atioglxx")
                          || t.contains ("igxelpicd") || t.contains ("igdumd");
            if (! gpu) return;
            setGpuDrawing (false);
            Logger::writeToLog ("The last crash was inside the graphics driver (OpenGL): drawing without the graphics card now");
            afterOpening (3000, [] {
                tellUser (MessageBoxIconType::InfoIcon, "GRAPHICS",
                    "Last time D4WN crashed inside the graphics card's driver.\n\n"
                    "So it draws without the graphics card now - a little less smooth, but safe. Your songs are fine.\n\n"
                    "Updated your graphics driver? Switch it back on in SETUP > LOOK.");
            });
        }
        /* a computer without a real graphics card (Windows Sandbox, remote desktop, a virtual machine: "GDI Generic" /
           "Microsoft Basic Render", OpenGL 1.1, no shaders) shows only a black window with OpenGL - no crash, nothing.
           So D4WN looks at the card once it is up; if it can't draw D4WN, or never comes up at all, D4WN draws without
           it from then on (SETUP can switch it back). */
        std::atomic<int> glVerdict { 0 };   /* 0 not yet, 1 fine, 2 can't draw */
        std::unique_ptr<Timer> glAsk;
        void glCheck()
        {
            /* asked once the card is really there: a question before that is lost, and D4WN 3.5 to 8.0 took the silence for a
               "no" and drew everything on the processor from then on */
            struct Ask : Timer
            {
                explicit Ask (Window& ww) : w (ww) { startTimer (100); }
                Window& w; int waited = 0; bool asked = false;
                void timerCallback() override
                {
                    if (! w.useGl || w.glVerdict == 1) { stopTimer(); light::onCard() = w.useGl; return; }
                    if (w.glVerdict == 2)
                    {
                        stopTimer();
                        Logger::writeToLog ("OpenGL can't draw D4WN here: drawing without the graphics card");
                        w.gl.detach(); w.useGl = false; setGpuDrawing (false);
                        if (auto* c = w.getContentComponent()) c->repaint();
                        return;
                    }
                    if (! w.isShowing() || w.isMinimised()) return;
                    waited += 100;
                    if (! asked && w.gl.isAttached() && w.gl.getRawContext() != nullptr)
                    {
                        asked = true;
                        w.gl.executeOnGLThread ([this] (OpenGLContext& c) {
                            const String renderer ((const char*) juce::gl::glGetString (juce::gl::GL_RENDERER)), version ((const char*) juce::gl::glGetString (juce::gl::GL_VERSION));
                            const bool weak = ! c.areShadersAvailable() || renderer.containsIgnoreCase ("GDI Generic") || renderer.containsIgnoreCase ("Basic Render")
                                              || version.getFloatValue() < 2.0f;
                            Logger::writeToLog ("Graphics card: " + renderer + ", OpenGL " + version + (weak ? " - too weak to draw D4WN" : ""));
                            w.glVerdict = weak ? 2 : 1;
                        }, false);
                    }
                    if (waited < 10000) return;
                    stopTimer();
                    Logger::writeToLog ("OpenGL never came up: drawing without the graphics card");
                    w.gl.detach(); w.useGl = false;                 /* only this time - the next start tries again */
                    if (auto* c = w.getContentComponent()) c->repaint();
                }
            };
            glAsk = std::make_unique<Ask> (*this);
        }
        void closeButtonPressed() override { JUCEApplication::getInstance()->systemRequestedQuit(); }

        static PropertiesFile& settings()
        {
            static PropertiesFile::Options o = [] { PropertiesFile::Options x; x.applicationName = "D4WN"; x.filenameSuffix = ".settings"; x.osxLibrarySubFolder = "Application Support"; return x; }();
            static PropertiesFile f (o);
            return f;
        }
    };

    int selfTestFails = 0;
    void expect (bool ok, const char* what) { if (! ok) { ++selfTestFails; std::printf ("SELF-TEST FAILED: %s\n", what); } }
    void shot (const StringArray& args)
    {
        const File out (File::getCurrentWorkingDirectory().getChildFile (args[1]));
        const int w = args[3].getIntValue() > 0 ? args[3].getIntValue() : 1600, h = args[4].getIntValue() > 0 ? args[4].getIntValue() : 960;
        {
            MainView::noTour() = true;
            Session::starterContent = true;
            MainView v (*engine);
            v.setBounds (0, 0, w, h);
            v.setView (args[2].getIntValue());
            if (args[5] == "start") v.askMode();
            if (args[5] == "voice") { v.session.setupSong (Session::voice | Session::synths, Session::Mode::beginner); v.applyMode(); v.setView (args[2].getIntValue()); }
            if (args[5] == "bug" || args[5] == "bugsent") v.reportBug();
            if (args[5] == "bugsent")
                for (auto* c : v.getChildren())
                    if (auto* b = dynamic_cast<BugReportCard*> (c)) b->showSent();
            if (args[5] == "master") v.openMastering();
            if (args.contains ("mcheck"))
                if (auto* mp = v.session.masterPlugin()) { mp->place = 1; mp->service = 1; }
            if (args.contains ("norack"))   /* the last drum rack deleted: every view still draws */
                for (auto* t : v.session.tracks()) if (v.session.isRack (*t)) v.session.deleteTrack (t);
            if (args.contains ("eq"))
                if (auto* eq = v.session.eqOf (v.session.tracks()[1]))
                {
                    eq->setEnabled (true);
                    eq->loGain->setParameter (6.0f, sendNotification); eq->midGain1->setParameter (-8.0f, sendNotification);
                    eq->midGain2->setParameter (5.0f, sendNotification); eq->midQ2->setParameter (2.0f, sendNotification); eq->hiGain->setParameter (-6.0f, sendNotification);
                    std::printf ("eq: 50 Hz %.1f, 400 Hz %.1f, 2500 Hz %.1f, 15 kHz %.1f dB\n", eq->getDBGainAtFrequency (50), eq->getDBGainAtFrequency (400), eq->getDBGainAtFrequency (2500), eq->getDBGainAtFrequency (15000));
                }
            if (args.contains ("clipops"))
                if (auto* synth = v.session.tracks()[1])
                {
                    auto count = [&] { return synth->getClips().size(); };
                    v.session.selectOnly (synth->getClips()[0]);
                    v.session.duplicateClips (2);
                    const int afterDup = count();
                    v.session.selectOnly (synth->getClips()[0]);
                    v.session.copyClips();
                    v.session.selectTrack (synth);
                    v.session.edit->getTransport().setPosition (v.session.edit->tempoSequence.toTime (te::BeatPosition::fromBeats (64)));
                    v.session.pasteClips();
                    const int afterPaste = count();
                    v.session.edit->getTransport().setPosition (v.session.edit->tempoSequence.toTime (te::BeatPosition::fromBeats (66)));
                    v.session.selectOnly (nullptr);
                    v.session.splitClipsAtPlayhead();
                    const int afterSplit = count();
                    Array<te::Clip*> two { synth->getClips()[afterSplit - 2], synth->getClips()[afterSplit - 1] };
                    v.session.setClipSelection (two);
                    v.session.glueClips();
                    std::printf ("clipops: dup %d, paste %d, split %d, glue %d\n", afterDup, afterPaste, afterSplit, count());
                    v.session.edit->getTransport().setPosition (te::TimePosition());
                }
            if (args.contains ("mod"))
                if (auto* synth = v.session.tracks()[1])
                {
                    v.session.selectTrack (synth);
                    auto* ml = synth->getModifierList();
                    auto lfo = ml->insertModifier (ValueTree (te::IDs::LFO), -1, nullptr);
                    auto steps = ml->insertModifier (ValueTree (te::IDs::STEP), -1, nullptr);
                    int n = 0;
                    for (auto* p : synth->pluginList.getPlugins())
                        for (auto* ap : p->getAutomatableParameters())
                            if (n < 2 && (ap->getParameterName().containsIgnoreCase ("cutoff") || ap->getParameterName().containsIgnoreCase ("pan"))) { ap->addModifier (*lfo, 0.6f); ++n; }
                    if (auto* st = dynamic_cast<te::StepModifier*> (steps.get())) for (int i = 0; i < 16; ++i) st->setStep (i, i % 4 == 0 ? 1.0f : -0.5f);
                    std::printf ("mod: %d modulators, %d targets\n", ml->getModifiers().size(), n);
                    v.showMod();
                }
            if (args.contains ("perf"))
                if (auto* synth = v.session.tracks()[1])
                {
                    auto& list = synth->getClipSlotList();
                    list.ensureNumberOfSlots (8);
                    for (int sc : { 0, 1 })
                        if (auto* c = dynamic_cast<te::MidiClip*> (te::insertNewClip (*list.getClipSlots()[sc], te::TrackItem::Type::midi, "Slot " + String (sc + 1),
                                                                     te::EditTimeRange (te::BeatPosition(), te::BeatDuration::fromBeats (4)))))
                            c->getSequence().addNote (60 + sc * 7, te::BeatPosition(), te::BeatDuration::fromBeats (1), 100, 0, nullptr);
                    const int before = synth->getClips().size();
                    auto* mut = v.session.mutateClip (*list.getClipSlots()[0]->getClip(), 2);
                    v.session.startPerformance();
                    v.session.logSceneLaunch (0, 16); v.session.logSceneLaunch (1, 32); v.session.logSceneLaunch (0, 40);
                    v.session.edit->getTransport().setPosition (v.session.edit->tempoSequence.toTime (te::BeatPosition::fromBeats (48)));
                    v.session.finishPerformance (8);
                    std::printf ("perf: clips %d -> %d, sections %d, mutate %s\n", before, synth->getClips().size(), v.session.sections().size(), mut != nullptr ? "ok" : "none");
                    v.session.edit->getTransport().setPosition (te::TimePosition());
                }
            if (args.contains ("scrollbars"))   /* TRACK: the scroll bars, the tracks' heights, zoom */
            {
                v.setView (1);
                MessageManager::getInstance()->runDispatchLoopUntil (200);
                const String err = v.arrangement().scrollSelfTest();
                expect (err.isEmpty(), ("scrollbars: " + err).toRawUTF8());
                if (err.isEmpty()) std::printf ("scrollbars: ok\n");
            }
            if (args.contains ("focustest"))   /* a click anywhere: Space still starts and stops */
            {
                expect (v.focusSelfTest() == 0, "keyboard: a click hands it to a text box");
                auto& tr = v.session.edit->getTransport();
                v.setView (0);
                v.beatGrid().grabKeyboardFocus();
                for (int k = 0; k < 2; ++k)
                {
                    const bool was = tr.isPlaying();
                    for (Component* c = Component::getCurrentlyFocusedComponent() != nullptr ? Component::getCurrentlyFocusedComponent() : &v; c != nullptr; c = c->getParentComponent())
                        if (c->keyPressed (KeyPress (KeyPress::spaceKey, 0, ' '))) break;
                    MessageManager::getInstance()->runDispatchLoopUntil (150);
                    expect (tr.isPlaying() != was, "BEAT: Space starts and stops");
                }
                std::printf ("focustest: ok\n");
                v.setView (args[2].getIntValue());
            }
            if (args.contains ("beatfold")) v.session.tracks()[0]->state.setProperty ("d4wnBeatFold", true, nullptr);
            if (args.contains ("rowheights")) v.arrangement().demoRows();
            if (args.contains ("beatgrid"))   /* BEAT: the hand on the windows, power cuts, dead windows, MIDI drums */
            {
                v.setView (0);
                const auto fail = v.beatGrid().selfTest();
                expect (fail.isEmpty(), ("BEAT view: " + fail).toRawUTF8());
                std::printf ("beatgrid: %s\n", fail.isEmpty() ? "ok" : fail.toRawUTF8());
                v.setView (args[2].getIntValue());
            }
            if (args.contains ("beatdemo"))   /* a picture with everything in it: a second rack, automation, chance, length, a power cut */
            {
                auto& se = v.session;
                auto* bt = se.beatTrack();
                auto p = se.stepClip()->getPattern (0);
                for (int st = 0; st < p.getNumNotes(); ++st)
                    for (int ch = 0; ch < 5; ++ch) if (p.getNote (ch, st)) p.setVelocity (ch, st, 40 + (st * 37 + ch * 53) % 88);
                p.setNote (0, 11, true); p.setProbability (0, 11, 0.5f); p.setNote (4, 14, true); p.setGate (4, 14, 1.9);
                p.setNote (2, 12, true); p.setGate (2, 12, 0.4);
                if (auto* a = bt->getVolumePlugin()) { auto& cv = a->volParam->getCurve(); auto& ts = se.edit->tempoSequence;
                    for (auto [b, val] : { std::pair { 0.0, 0.5f }, { 3.0, 0.5f }, { 5.0, 0.8f }, { 8.0, 0.6f } }) cv.addPoint (ts.toTime (te::BeatPosition::fromBeats (b)), val, 0.0f, nullptr); }
                se.selectTrack (bt);
                se.setLaneMuted (5, true);
                v.setView (0);
                if (args.contains ("beatfar"))
                {
                    if (auto* c = se.stepClip()) c->setEnd (se.edit->tempoSequence.toTime (te::BeatPosition::fromBeats (128)), true);
                    v.beatGrid().fitSong();
                }
                if (args.contains ("beatplay"))
                {
                    se.edit->getTransport().setPosition (se.edit->tempoSequence.toTime (te::BeatPosition::fromBeats (5.58)));   /* two hats just hit */
                    se.edit->getTransport().play (false);
                    MessageManager::getInstance()->runDispatchLoopUntil (500);
                    const int l0 = v.beatGrid().layersDrawn;
                    const auto t0 = Time::getMillisecondCounterHiRes();
                    double spent = 0; int frames = 0;
                    while (Time::getMillisecondCounterHiRes() - t0 < 2300)
                    {
                        MessageManager::getInstance()->runDispatchLoopUntil (20);
                        const auto a = Time::getMillisecondCounterHiRes();
                        auto im = v.beatGrid().createComponentSnapshot (v.beatGrid().getLocalBounds(), true, 1.0f);
                        spent += Time::getMillisecondCounterHiRes() - a; ++frames;
                    }
                    std::printf ("beatplay: %.1f ms a frame, still picture made %d times in %d frames\n", spent / frames, v.beatGrid().layersDrawn - l0, frames);
                }
            }
            if (args.contains ("trackplay"))   /* a picture: TRACK while it plays, with a wave */
            {
                v.setView (1);
                auto& e = *v.session.edit;
                const auto wav = File::getSpecialLocation (File::tempDirectory).getChildFile ("d4wn-trackplay.wav");
                {
                    AudioBuffer<float> b (1, 44100 * 8);
                    for (int i = 0; i < b.getNumSamples(); ++i) { const float t = (float) (i % 22050) / 44100.0f; b.setSample (0, i, 0.8f * std::exp (-t * 7.0f) * std::sin (t * 900.0f) * (0.6f + 0.4f * std::sin ((float) i * 0.00004f))); }
                    wav.deleteFile();
                    if (auto os = wav.createOutputStream())
                        if (std::unique_ptr<AudioFormatWriter> w (WavAudioFormat().createWriterFor (os.release(), 44100, 1, 16, {}, 0)); w != nullptr) w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
                }
                v.session.importAudio ({ wav }, nullptr, 0.0);
                MessageManager::getInstance()->runDispatchLoopUntil (900);
                v.createComponentSnapshot (v.getLocalBounds(), true, 1.0f);   /* the first look starts reading the wave */
                MessageManager::getInstance()->runDispatchLoopUntil (900);
                e.getTransport().setPosition (e.tempoSequence.toTime (te::BeatPosition::fromBeats (5.04)));
                e.getTransport().play (false);
                MessageManager::getInstance()->runDispatchLoopUntil (600);
            }
            if (args.contains ("uiload"))   /* how much of one processor core each view takes, resting and playing (a real window, drawn in software) */
            {
                struct Win : DocumentWindow { Win (Component& c) : DocumentWindow ("uiload", Colours::black, 0) { setContentNonOwned (&c, true); setVisible (true); } };
                Win win (v);
                Hologram::alwaysInFront = ! args.contains ("behind");
                auto cpu = [] { return 1000.0 * (double) std::clock() / CLOCKS_PER_SEC; };
                auto& tr = v.session.edit->getTransport();
                for (bool play : { false, true })
                    for (int view : args.contains ("again") ? std::vector<int> { 1, 0, 1, 4, 1, 2, 1 } : std::vector<int> { 1, 0, 4, 2 })      /* again: does a room one has left go on working? */
                    {
                        if ((args.contains ("trackplay") && (view != 1 || ! play)) || (args.contains ("beatplay") && (view != 0 || ! play))) { if (! play) MessageManager::getInstance()->runDispatchLoopUntil (700); continue; }
                        if (args.contains ("mixonly") && (view != 2 || play)) continue;
                        v.setView (view);
                        if (play) tr.play (false); else tr.stop (false, false);
                        MessageManager::getInstance()->runDispatchLoopUntil (900);
                        const double c0 = cpu(), t0 = Time::getMillisecondCounterHiRes();
                        MessageManager::getInstance()->runDispatchLoopUntil (args.contains ("mixonly") || args.contains ("trackplay") || args.contains ("beatplay") ? 12000 : 3000);
                        const double pc = 100.0 * (cpu() - c0) / (Time::getMillisecondCounterHiRes() - t0);
                        const char* names[] = { "BEAT", "TRACK", "MIX", "RIG", "LIVE" };
                        std::printf ("uiload: %-5s %-7s %5.1f %%%s\n", names[view], play ? "playing" : "resting", pc, play && ! tr.isPlaying() ? "   (it does not play)" : "");
                        std::fflush (stdout);
                    }
                tr.stop (false, false);
                {   /* the headers of TRACK are left alone while the song plays */
                    auto& ar = v.arrangement(); v.setView (1); MessageManager::getInstance()->runDispatchLoopUntil (300); tr.play (false); MessageManager::getInstance()->runDispatchLoopUntil (300);
                    ar.headsDrawn = ar.headsLeft = 0; MessageManager::getInstance()->runDispatchLoopUntil (2000);
                    std::printf ("uiload: TRACK, headers drawn %d times, left alone %d times\n", ar.headsDrawn, ar.headsLeft);
                    if (tr.isPlaying() && ar.headsDrawn + ar.headsLeft > 40) expect (ar.headsDrawn * 3 < ar.headsLeft, "TRACK: the headers are drawn again and again while the song plays");
                    tr.stop (false, false);
                }
                if (auto kp = v.session.newKit (true))
                    if (auto* k = dynamic_cast<KitPlugin*> (kp.get()))
                    {
                        auto all = [k] (float q) { for (int note = 36; note < 44; ++note) for (int i = 0; i < kit::NKNOB; ++i) k->setKnob (note, i, q + 0.001f * (float) i); };
                        const double t0 = Time::getMillisecondCounterHiRes(); all (0.31f); const double t1 = Time::getMillisecondCounterHiRes();
                        { const KitPlugin::Together once (*k); all (0.57f); } const double t2 = Time::getMillisecondCounterHiRes();
                        std::printf ("uiload: a whole kit set knob by knob %.1f ms, in one go %.1f ms\n", t1 - t0, t2 - t1);
                    }
                win.clearContentComponent();
            }
            if (args.contains ("livegrid"))
            {
                v.setView (4);
                std::function<LiveView* (Component*)> find = [&find] (Component* c) -> LiveView* {
                    if (auto* l = dynamic_cast<LiveView*> (c)) return l;
                    for (auto* ch : c->getChildren()) if (auto* l = find (ch)) return l;
                    return nullptr;
                };
                auto* l = find (&v);
                const String fail = l != nullptr ? l->selfTest() : String ("no LIVE view");
                expect (fail.isEmpty(), ("LIVE: " + fail).toRawUTF8());
                std::printf ("livegrid: %s\n", fail.isEmpty() ? "ok" : fail.toRawUTF8());
                if (l != nullptr && args.contains ("liverec")) l->demoRec();
                if (l != nullptr && args.contains ("livestage")) l->demoStage (args.contains ("keys"), args.contains ("fxgrid"));
                if (! args.contains ("livestay")) v.setView (args[2].getIntValue());
            }
            if (args.contains ("panelgone"))   /* an instrument deleted or swapped: its panel must not stay behind */
            {
                auto& se = v.session;
                auto wait = [] { MessageManager::getInstance()->runDispatchLoopUntil (500); };
                std::function<void (Component*, Array<FourAmView*>&)> collect = [&collect] (Component* c, Array<FourAmView*>& out) {
                    if (auto* f = dynamic_cast<FourAmView*> (c)) out.add (f);
                    for (auto* ch : c->getChildren()) collect (ch, out);
                };
                auto panels = [&] { Array<FourAmView*> a; collect (&v, a); return a.size(); };
                const int before = panels();
                for (bool floating : { false, true })
                {
                    const String how = floating ? " (floating)" : " (docked)";
                    auto open = [&] (te::AudioTrack& t) { if (auto* p = instrumentOf (t)) { if (floating) floatPluginHook() (p); else openPluginWindow (*p); } };
                    auto* t = se.addTrack (nullptr);
                    open (*t);
                    expect (panels() == before + 1, (String ("the panel opens") + how).toRawUTF8());
                    /* swapped */
                    te::Plugin::Ptr old = instrumentOf (*t);
                    se.setInstrument (*t, nullptr);
                    wait();
                    expect (instrumentOf (*t) != old.get() && panels() == before + 1, (String ("swapped: one panel") + how).toRawUTF8());
                    /* deleted alone */
                    instrumentOf (*t)->deleteFromParent();
                    wait();
                    expect (panels() == before, (String ("instrument deleted: its panel is gone") + how).toRawUTF8());
                    /* deleted with its track */
                    auto* t2 = se.addTrack (nullptr);
                    open (*t2);
                    expect (panels() == before + 1, (String ("the panel opens again") + how).toRawUTF8());
                    se.deleteTrack (t2);
                    wait();
                    expect (panels() == before, (String ("track deleted: the panel is gone") + how).toRawUTF8());
                    se.deleteTrack (t);
                }
                std::printf ("panelgone: done\n");
            }
            if (args.contains ("masteroff"))   /* the mastering waits to be switched on; a song from before the switch keeps it */
            {
                auto* mp = v.session.masterPlugin();
                expect (mp != nullptr && ! mp->isActive(), "a new song: MASTER is there and off");
                if (mp != nullptr)
                {
                    auto old = mp->state.createCopy();
                    old.removeProperty ("active", nullptr);
                    mp->restorePluginStateFromValueTree (old);
                    mp->state.removeProperty ("active", nullptr);
                    mp->restorePluginStateFromValueTree (old);
                    expect (mp->isActive(), "a song from before the switch keeps its mastering");
                    mp->setActive (false);
                    mp->preset (0); expect (mp->params.engine.load() == 2 && ! mp->isActive(), "a character: the new chain"); mp->setActive (true);
                    mp->setActive (false);
                }
                std::printf ("masteroff: done\n");
            }
            if (args.contains ("keyfit"))   /* the key editor shows a clip's notes at once, also very high or very low ones */
            {
                bool ok = false;
                if (auto* t = v.session.addTrack (nullptr))
                {
                    PianoRoll pr (v.session);
                    pr.setSize (900, 420);
                    pr.addToDesktop (0);
                    pr.setVisible (true);
                    auto* hi = v.session.addClip (*t, te::BeatPosition::fromBeats (64), te::BeatDuration::fromBeats (4));
                    for (int k = 0; k < 3; ++k) hi->getSequence().addNote (118 + k, te::BeatPosition::fromBeats (k), te::BeatDuration::fromBeats (0.5), 100, 0, nullptr);
                    auto* lo = v.session.addClip (*t, te::BeatPosition::fromBeats (72), te::BeatDuration::fromBeats (4));
                    v.session.selectClip (hi); pr.autoFit();
                    ok = pr.notesInView();
                    v.session.selectClip (lo); pr.autoFit();                                   /* empty clip, then a take lands far below */
                    for (int k = 0; k < 3; ++k) lo->getSequence().addNote (8 + k, te::BeatPosition::fromBeats (k), te::BeatDuration::fromBeats (0.5), 100, 0, nullptr);
                    pr.autoFit();
                    ok = ok && pr.notesInView();
                    pr.removeFromDesktop();
                    v.session.deleteTrack (t);
                }
                std::printf ("keyfit: %s\n", ok ? "ok" : "FAIL");
            }
            if (args.contains ("midimulti"))   /* a multitrack MIDI file: every MIDI track on its own D4WN track, named */
            {
                MidiFile mf; mf.setTicksPerQuarterNote (96);
                const char* names[] = { "Bass", "Lead", "Pads" };
                for (int i = 0; i < 3; ++i)
                {
                    MidiMessageSequence q;
                    q.addEvent (MidiMessage::textMetaEvent (3, names[i]), 0);
                    for (int k = 0; k <= i; ++k)
                    {
                        q.addEvent (MidiMessage::noteOn (1 + i, 40 + 12 * i + k, (uint8) 100), 96.0 * k);
                        q.addEvent (MidiMessage::noteOff (1 + i, 40 + 12 * i + k), 96.0 * k + 48);
                    }
                    mf.addTrack (q);
                }
                auto tmp = File::getSpecialLocation (File::tempDirectory).getChildFile ("d4wn-multi.mid");
                { tmp.deleteFile(); FileOutputStream o (tmp); mf.writeTo (o); }
                const int before = v.session.tracks().size();
                v.session.importMidi ({ tmp }, nullptr, 0.0);
                auto ts = v.session.tracks();
                bool ok = ts.size() == before + 2;   /* the first part lands on the selected track, two new ones */
                int found = 0;
                for (auto* t : ts)
                    for (auto* c : t->getClips())
                        if (auto* m = dynamic_cast<te::MidiClip*> (c))
                            for (int i = 0; i < 3; ++i)
                                if (m->getName() == names[i] && m->getSequence().getNotes().size() == i + 1 && m->getPosition().getStart() == te::TimePosition()) ++found;
                ok = ok && found == 3;
                std::printf ("midimulti: %s (%d tracks, %d parts)\n", ok ? "ok" : "FAIL", ts.size() - before, found);
                tmp.deleteFile();
            }
            if (args.contains ("winsize"))   /* a plugin window keeps its size after it is closed and opened again */
            {
                te::Plugin* pl = nullptr;
                for (auto* t : te::getAudioTracks (*v.session.edit))
                    for (auto* p : t->pluginList) if (pl == nullptr && dynamic_cast<FourAmPlugin*> (p) != nullptr) pl = p;
                bool ok = pl == nullptr;
                if (pl != nullptr)
                {
                    struct Ed : te::Plugin::EditorComponent { Ed() { setSize (400, 300); } bool allowWindowResizing() override { return true; }
                                                              ComponentBoundsConstrainer* getBoundsConstrainer() override { return nullptr; } };
                    pl->state.setProperty ("d4wnWinW", 777, nullptr);
                    pl->state.setProperty ("d4wnWinH", 555, nullptr);
                    PluginWindow w (*pl);
                    w.setEditor (std::make_unique<Ed>());
                    w.restoreSizeForTest();                                              /* opening comes back at the stored size */
                    auto* c = w.getContentComponent();
                    ok = c != nullptr && c->getWidth() == 777 && c->getHeight() == 555;
                    if (c != nullptr) { c->setSize (640, 480); w.storeSizeForTest(); }  /* a resize is written back */
                    ok = ok && (int) pl->state["d4wnWinW"] == 640 && (int) pl->state["d4wnWinH"] == 480;
                    pl->state.removeProperty ("d4wnWinW", nullptr); pl->state.removeProperty ("d4wnWinH", nullptr);
                }
                std::printf ("winsize: %s\n", ok ? "ok" : "FAIL");
            }
            if (args.contains ("po16"))   /* PO16: a pot drives what it is put on; "the wrong pot" re-learns its CC */
            {
                auto& po = *v.session.po16;
                const auto keep = po.target;
                po.setTarget (0, "sel:vol");
                po.set (0, 0.5f);
                expect (std::abs (po.current (0) - 0.5f) < 0.02f, "PO16: pot 1 on the selected track's volume");
                po.handleIncomingMidiMessage (MidiMessage::controllerEvent (1, 33, 100));
                expect (po.value[1].load() == 100, "PO16: CC 33 is pot 2");
                po.whichPot (5);
                po.handleIncomingMidiMessage (MidiMessage::controllerEvent (2, 70, 64));
                expect (po.value[5].load() == 64, "PO16: the re-learned pot");
                po.handleIncomingMidiMessage (MidiMessage::controllerEvent (2, 70, 10));
                expect (po.value[5].load() == 10, "PO16: it stays learned");
                expect (! po.label (0).isEmpty(), "PO16: a label for the pot");
                for (int i = 0; i < 16; ++i) po.setTarget (i, keep[(size_t) i]);
                std::printf ("po16: ok\n");
                if (args.contains ("po16tab")) v.showLowerTab (TrackView::po16T);
            }
            if (args.contains ("freshsong"))   /* a new song never saved leaves no trace; a saved one stays */
            {
                auto& se = v.session;
                const auto dir = File::getSpecialLocation (File::tempDirectory).getChildFile ("d4wn-fresh-test");
                dir.deleteRecursively(); dir.createDirectory();
                const auto f = dir.getChildFile ("Song 2026-12-20 13-54.d4wn");
                se.saveTo (f); se.markFresh();
                expect (f.existsAsFile(), "FRESH: the new song is on disk");
                se.dropFresh();
                expect (! f.existsAsFile() && ! dir.exists(), "FRESH: untouched and closed - file and folder are gone");
                dir.createDirectory();
                se.saveTo (f); se.markFresh(); se.save();
                se.dropFresh();
                expect (f.existsAsFile(), "FRESH: saved once by you - it stays");
                Session::forgetRecent (f);
                dir.deleteRecursively();
                /* SETUP > SONGS: new songs go there; back to the default when cleared */
                const auto mine = File::getSpecialLocation (File::tempDirectory).getChildFile ("d4wn-my-songs");
                mine.createDirectory();
                const auto before = Session::songsFolderSetting().loadFileAsString();
                Session::setSongsFolder (mine);
                expect (Session::songsFolder() == mine, "SONGS FOLDER: the chosen folder is the default");
                Session::setSongsFolder ({});
                expect (Session::songsFolder() == d4wnHome(), "SONGS FOLDER: cleared - Documents/D4WN again");
                if (before.isNotEmpty()) Session::songsFolderSetting().replaceWithText (before);
                mine.deleteRecursively();
                /* another song is opened while this one is being exported (the robot, seed 972173: the export's thread went on
                   reading the song that was gone) - in the middle of it, and right after the button was pressed */
                {
                    const auto out = File::getSpecialLocation (File::tempDirectory).getChildFile ("d4wn-export-test"), song = File::createTempFile (".d4wn");
                    out.deleteRecursively(); out.createDirectory();
                    auto wait = [] (int ms) { MessageManager::getInstance()->runDispatchLoopUntil (ms); };
                    se.saveTo (song);
                    for (int round = 0; round < 6; ++round)
                    {
                        const auto wav = out.getChildFile ("mix" + String (round) + ".wav");
                        if (round % 2 == 0) se.exportSong (wav); else se.exportStems (out);
                        expect (se.exporting(), "EXPORT: it runs");
                        if (round > 1) wait (round * 15);
                        if (round == 2) se.newSong(); else se.load (song);
                        expect (! se.exporting(), "EXPORT: another song, and the old export is over");
                        wait (400);
                        expect (! se.exporting(), "EXPORT: and nothing of it comes back");
                        int solo = 0; for (auto* t : se.tracks()) solo += t->isSolo (false) ? 1 : 0;
                        expect (solo == 0, "EXPORT: no solo is left behind");
                    }
                    se.load (song);
                    const auto wav = out.getChildFile ("last.wav");
                    se.exportSong (wav);
                    for (int i = 0; i < 1200 && se.exporting(); ++i) wait (25);
                    expect (wav.getSize() > 10000, "EXPORT: the next one is written as always");
                    Session::forgetRecent (song); song.deleteFile(); out.deleteRecursively();
                }
                std::printf ("freshsong: ok\n");
            }
            if (args.contains ("cyberalert"))   /* the save question: a picture to look at */
            {
                auto im = CyberAlert::picture (1200, 700);
                File ("/tmp/cyberalert.png").deleteFile();
                FileOutputStream o (File ("/tmp/cyberalert.png")); PNGImageFormat().writeImageToStream (im, o);
                expect (im.getPixelAt (600, 350).getAlpha() > 0, "SAVE QUESTION: the panel draws");
                if (args.contains ("cyberfilm"))   /* the flicker as frames, 30 a second */
                {
                    File ("/tmp/caf").createDirectory();
                    Random r (7);
                    int left = 0;
                    for (int fr = 0; fr < 150; ++fr)
                    {
                        float nv = 0.93f + 0.07f * r.nextFloat();
                        if (left > 0) { --left; nv = r.nextFloat() < 0.5f ? 0.15f + r.nextFloat() * 0.35f : 0.85f + r.nextFloat() * 0.15f; }
                        else if (fr == 30 || fr == 95 || fr == 120) left = 3 + r.nextInt (4);
                        auto f = CyberAlert::picture (1200, 700, nv);
                        File out ("/tmp/caf/" + String (fr).paddedLeft ('0', 4) + ".png"); out.deleteFile();
                        FileOutputStream os (out); PNGImageFormat().writeImageToStream (f, os);
                    }
                }
            }
            if (args.contains ("samplevol"))   /* the sample preview can't get loud: a sine at +12 dBFS comes out at -1 dBFS at most */
            {
                ToneGeneratorAudioSource tone; tone.setAmplitude (4.0f); tone.setFrequency (440.0);
                PreviewGuard pg; pg.in = &tone; pg.gain = 4.0f;
                pg.prepareToPlay (512, 48000.0);
                AudioBuffer<float> b (2, 512);
                float mx = 0.0f; bool finite = true;
                for (int k = 0; k < 400; ++k)
                {
                    AudioSourceChannelInfo info (&b, 0, 512);
                    pg.getNextAudioBlock (info);
                    for (int c = 0; c < 2; ++c) for (int i = 0; i < 512; ++i) { const float v = b.getSample (c, i); finite &= std::isfinite (v); mx = jmax (mx, std::abs (v)); }
                }
                expect (finite && mx <= 0.8913f, "SAMPLE PREVIEW: never louder than -1 dBFS");
                pg.gain = 0.0f;
                float tail = 0.0f;
                for (int k = 0; k < 200; ++k) { AudioSourceChannelInfo info (&b, 0, 512); pg.getNextAudioBlock (info); tail = b.getMagnitude (0, 512); }
                expect (tail < 1.0e-3f, "SAMPLE PREVIEW: VOL off is silent");
                std::printf ("samplevol: peak %.3f, off %.5f\n", mx, tail);
                v.showSamples();
            }
            if (args.contains ("showcase"))   /* the homepage picture: a few IDEA parts, one open in the key editor */
            {
                auto& se = v.session;
                for (auto* w : { "synthwave drums", "synthwave bass", "synthwave chords", "synthwave melody" }) se.makeIdea (w, 1);
                se.changed();
            }
            if (args.contains ("steps128"))   /* 128 steps: four pages of 32 */
                if (auto* sc = v.session.stepClip())
                {
                    auto p = sc->getPattern (0);
                    p.setNumNotes (128);
                    for (int st = 0; st < 128; st += 4) p.setNote (0, st, true);
                    p.setNote (1, 100, true);
                    expect (sc->getPattern (0).getNumNotes() == 128, "BEAT: 128 steps");
                    v.session.changed();
                }
            if (args.contains ("recarm"))   /* REC with nothing armed: the selected instrument track gets armed */
            {
                auto& se = v.session;
                for (auto* t : se.tracks()) se.setArmed (*t, false);
                auto* synth = se.tracks()[1];
                se.selectTrack (synth);
                auto* armed = se.armForRecord();
                bool keys = false;
                for (auto* in : se.edit->getAllInputDevices()) keys = keys || in->getInputDevice().getDeviceType() == te::InputDevice::physicalMidiDevice;
                expect (keys ? armed == synth : armed == nullptr, "REC: the selected instrument track is armed when nothing else is (when a keyboard is there)");
                std::printf ("recarm: %s\n", armed != nullptr ? armed->getName().toRawUTF8() : "none");
            }
            if (args.contains ("delcheck"))   /* a track goes while the mixer still shows it: nothing may touch freed memory */
            {
                auto& se = v.session;
                v.setView (2);
                MessageManager::getInstance()->runDispatchLoopUntil (100);
                if (auto* t = se.tracks()[1]) se.deleteTrack (t);
                int lit = 0;
                for (auto* c : CapButton::all()) lit += c->lit() ? 1 : 0;   /* before the mixer rebuilt itself */
                auto img = v.createComponentSnapshot (v.getLocalBounds(), true, 1.0f);
                MessageManager::getInstance()->runDispatchLoopUntil (200);
                std::printf ("delcheck: %d tracks left, %d lit\n", se.tracks().size(), lit);
                v.setView (args[2].getIntValue());
            }
            if (args.contains ("onestep"))   /* self-test (found by the robot): what one person does once is one UNDO and one REDO - a new BEAT kept no kit, IDEA left an empty track */
            {
                auto& se = v.session;
                auto wait = [] (int ms) { MessageManager::getInstance()->runDispatchLoopUntil (ms); };
                te::AudioTrack* made = nullptr;
                Session::IdeaChoice pad, drums; pad.parts = 1u << Session::ipPad; drums.genre = 3; drums.parts = (1u << Session::ipDrums) | (1u << Session::ipBass);
                const std::vector<std::pair<const char*, std::function<void()>>> does {
                    { "a synth track", [&] { made = se.addTrack (nullptr); } }, { "an audio track", [&] { se.addAudioTrack(); } }, { "a BEAT track", [&] { se.newDrumRack(); } },
                    { "IDEA, a pad", [&] { se.makeIdea (pad); } }, { "IDEA again", [&] { se.undoIdea(); } }, { "IDEA, drums and bass", [&] { se.makeIdea (drums); } },
                    { "BEAT's kit anew", [&] { se.setBeatInstrument (nullptr); } }, { "a lane onto its own track", [&] { se.laneToOwnTrack (1); } }, { "a lane twice", [&] { se.duplicateLane (0); } },
                    { "every lane its own track", [&] { se.rackToChannels(); } }, { "another synth", [&] { if (auto* t = se.selectedTrack()) se.setInstrument (*t, nullptr); } },
                    { "a track goes", [&] { se.deleteTrack (se.tracks().getLast()); } } };
                for (auto& [name, go] : does)
                {
                    wait (30);
                    const auto was = describeSong (se); go(); const auto now = describeSong (se);
                    if (SystemStats::getEnvironmentVariable ("D4WN_MEM", {}).isNotEmpty()) std::printf ("  %s: %d MB, %d tracks\n", name, Robot::memoryMb(), se.tracks().size());
                    se.stepBack(); const auto back = describeSong (se);
                    se.stepBack (true); const auto again = describeSong (se);
                    expect (back == was, (String ("one UNDO takes back: ") + name).toRawUTF8());
                    expect (again == now, (String ("one REDO brings back: ") + name).toRawUTF8());
                }
                /* a new song: UNDO ends where it begins */
                se.newSong(); se.setupSong (Session::beats | Session::synths, Session::Mode::pro);
                const auto fresh = describeSong (se);
                for (int i = 0; i < 12; ++i) se.stepBack();
                expect (describeSong (se) == fresh && se.tracks().size() == 2, "UNDO in a new song takes nothing away that D4WN set up");
                expect (Session::rewindFor (2, 48000.0) == 120.0 && Session::rewindFor (12, 48000.0) == 120.0 && Session::rewindFor (128, 48000.0) == 20.0 && Session::rewindFor (384, 192000.0) < 3.0, "R3W1ND: two minutes, less on an interface with very many inputs");
                std::printf ("onestep: %d things done, undone, redone\n", (int) does.size());
            }
            if (args.contains ("goneknob"))   /* self-test (found by the robot): a knob held longer than its plugin lives, and the big channel panel while another song opens */
            {
                auto& se = v.session;
                auto wait = [] (int ms) { MessageManager::getInstance()->runDispatchLoopUntil (ms); };
                auto* t = se.addTrack (nullptr);
                Array<te::AutomatableParameter::Ptr> held;
                WeakReference<te::Selectable> plug;
                {
                    te::Plugin::Ptr p; for (auto* q : t->pluginList) if (q->isSynth()) p = q;
                    expect (p != nullptr, "goneknob: a synth to take away");
                    if (p != nullptr) { for (auto* a : p->getAutomatableParameters()) held.add (a); expect (held[0] != nullptr && held[0]->getPlugin() == p.get(), "goneknob: a knob knows its plugin"); }
                }
                se.startKnobLearn();
                v.setView (2); wait (300);
                const File song = File::createTempFile (".d4wn");
                se.saveTo (song); se.newSong();                             /* the old song and all its plugins are freed here */
                for (auto& a : held) { expect (a->getPlugin() == nullptr, "goneknob: the knob knows that its plugin is gone"); a->setNormalisedParameter (0.4f, sendNotification); a->parameterChangeGestureBegin(); a->parameterChangeGestureEnd(); }
                for (int i = 0; i < 4; ++i) { se.load (song); auto img = v.createComponentSnapshot (v.getLocalBounds(), true, 1.0f); wait (80); }
                song.deleteFile();
                std::printf ("goneknob: %d knobs held\n", held.size());
            }
            if (args.contains ("clickall"))   /* every visible button in every view clicked once: nothing may crash */
            {
                int clicks = 0;
                auto shown = [&v] (Component* c) { for (; c != nullptr && c != &v; c = c->getParentComponent()) if (! c->isVisible()) return false; return c == &v; };
                const StringArray skip { "BUG", "KO-FI", "DISCORD", "QUIT", "EXIT", "EXPORT", "BOUNCE", "MANUAL" };
                for (int view : { 1, 0, 2, 4, 3, 1 })
                {
                    v.setView (view);
                    MessageManager::getInstance()->runDispatchLoopUntil (60);
                    Array<Component::SafePointer<CapButton>> now;
                    for (auto* c : CapButton::all()) if (shown (c)) now.add (c);
                    for (auto& c : now)
                    {
                        if (c == nullptr || ! shown (c) || ! c->onClick) continue;
                        bool skipIt = false;
                        for (auto& w : skip) skipIt = skipIt || c->text.toUpperCase().contains (w);
                        if (skipIt) continue;
                        c->onClick();
                        ++clicks;
                        MessageManager::getInstance()->runDispatchLoopUntil (15);
                        PopupMenu::dismissAllActiveMenus();
                        if (auto* mm = ModalComponentManager::getInstance()) mm->cancelAllModalComponents();
                        for (auto* b : CapButton::all()) ignoreUnused (b->lit());
                    }
                }
                v.session.edit->getTransport().stop (false, true);
                std::printf ("clickall: %d clicks, %d tracks\n", clicks, v.session.tracks().size());
            }
            if (args.contains ("printrec"))   /* PRINT on a real recording: REC, STOP, and again as a loop (only where there is an audio input) */
            {
                auto& se = v.session;
                auto wait = [] (int ms) { MessageManager::getInstance()->runDispatchLoopUntil (ms); };
                auto& tr = se.edit->getTransport();
                auto* t = se.addAudioTrack(); t->setName ("VOICE");
                wait (5000);
                bool input = false;
                for (auto* in : se.edit->getAllInputDevices()) input = input || in->getInputDevice().getDeviceType() == te::InputDevice::waveDevice;
                if (! input) std::printf ("printrec: no audio input here, nothing checked\n");
                else
                {
                    se.edit->setCountInMode (te::Edit::CountIn::none);
                    se.setLowCut (*t, 100.0f); se.setPrinting (*t, true);
                    auto takes = [] (te::AudioTrack* x) { int n = 0; if (x != nullptr) for (auto* c : x->getClips()) n += dynamic_cast<te::WaveAudioClip*> (c) != nullptr ? 1 : 0; return n; };
                    auto record = [&] (double at, bool stopAll) {
                        tr.stop (false, false); wait (200);
                        tr.setPosition (te::TimePosition::fromSeconds (at));
                        se.toggleRecord(); wait (300);
                        expect (tr.isRecording(), "PRINT REC: it records");
                        wait (1200);
                        if (stopAll) se.stopPlay(); else se.toggleRecord();
                        wait (2500);
                    };
                    tr.looping = false;
                    record (0.0, true);
                    auto* pt = se.printTrackOf (*t, false);
                    expect (takes (t) == 1 && takes (pt) == 1, "PRINT REC: STOP leaves the dry take and the printed one");
                    if (pt != nullptr && takes (pt) == 1 && takes (t) == 1)
                    {
                        auto* d = dynamic_cast<te::WaveAudioClip*> (t->getClips()[0]); auto* q = dynamic_cast<te::WaveAudioClip*> (pt->getClips()[0]);
                        const double a = te::AudioFile (se.engine, d->getCurrentSourceFile()).getLength(), b = te::AudioFile (se.engine, q->getCurrentSourceFile()).getLength();
                        std::printf ("printrec: dry %.3f s, printed %.3f s\n", a, b);
                        expect (a > 0.5 && std::abs (a - b) < 0.001 && d->isMuted() && ! q->isMuted() && q->getPosition().time == d->getPosition().time, "PRINT REC: as long as the dry one, in the same place");
                    }
                    record (6.0, false);                      /* punched out, the song plays on */
                    expect (se.printTrackOf (*t, false) == pt && takes (pt) == 2, "PRINT REC: the second take lands on the same track");
                    se.setPrinting (*t, false);
                    record (12.0, true);
                    expect (takes (t) == 3 && takes (pt) == 2 && ! t->getClips().getLast()->isMuted(), "PRINT REC: PRINT off, the take stays dry");
                    se.setPrinting (*t, true);
                    tr.stop (false, false); wait (200);
                    tr.setLoopRange ({ te::TimePosition::fromSeconds (20.0), te::TimeDuration::fromSeconds (4.0) }); tr.looping = true;
                    record (20.0, true);
                    double end = 0; for (auto* c : pt->getClips()) end = jmax (end, c->getPosition().getEnd().inSeconds());
                    expect (takes (pt) >= 3 && end > 20.4, "PRINT REC: a take in the loop is printed too");
                    std::printf ("printrec: ok, %d takes, %d printed\n", takes (t), takes (pt));
                }
            }
            if (args.contains ("finish"))   /* F1N1SH: every form, with clips that repeat, clips that don't, and audio; what plays where; one undo brings the loop back */
            {
                auto wait = [] (int ms) { MessageManager::getInstance()->runDispatchLoopUntil (ms); };
                auto& se = v.session;
                auto shotOf = [] (Component& c, const String& name) {
                    Image img (Image::RGB, c.getWidth(), c.getHeight(), true);
                    Graphics g (img); c.paintEntireComponent (g, true);
                    FileOutputStream os (File::getCurrentWorkingDirectory().getChildFile (name)); os.setPosition (0); os.truncate();
                    PNGImageFormat().writeImageToStream (img, os);
                };
                auto& ts = se.edit->tempoSequence;
                auto beat = [&] (te::TimePosition t) { return ts.toBeats (t).inBeats(); };
                auto range = [&] (double a, double b) { return te::TimeRange (ts.toTime (te::BeatPosition::fromBeats (a)), ts.toTime (te::BeatPosition::fromBeats (b))); };
                /* a bass in two clips (one starts late), a drum track of notes, a recording of two bars */
                auto* bass = se.addTrack (nullptr); bass->setName ("SUB BASS");
                for (auto [a, b] : { std::pair (0.0, 8.0), std::pair (10.0, 16.0) })
                    if (auto mc = bass->insertMIDIClip ("bass", range (a, b), nullptr)) for (double x = 0; x < b - a; x += 1.0) mc->getSequence().addNote (36, te::BeatPosition::fromBeats (x), te::BeatDuration::fromBeats (0.5), 100, 0, nullptr);
                auto* perc = se.addTrack (nullptr); perc->setName ("DRUM NOTES");
                if (auto mc = perc->insertMIDIClip ("gm", range (0, 16), nullptr)) for (int i = 0; i < 16; ++i) mc->getSequence().addNote (i % 4 == 0 ? 36 : i % 4 == 2 ? 38 : 42, te::BeatPosition::fromBeats (i), te::BeatDuration::fromBeats (0.25), 100, 0, nullptr);
                auto wavFile = File::createTempFile (".wav");
                {
                    AudioBuffer<float> b (1, 44100 * 4); for (int i = 0; i < b.getNumSamples(); ++i) b.setSample (0, i, 0.1f * (float) std::sin (i * 0.05));
                    if (auto* os = wavFile.createOutputStream().release()) if (std::unique_ptr<AudioFormatWriter> w { WavAudioFormat().createWriterFor (os, 44100, 1, 16, {}, 0) }) w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
                }
                auto* rec = se.addAudioTrack(); rec->setName ("TAKE");
                rec->insertWaveClip ("take", wavFile, { range (4, 12), te::TimeDuration() }, false);
                auto dump = [&] {
                    String o;
                    for (auto* t : se.tracks()) { o << t->getName() << ":"; for (auto* c : t->getClips()) { o << " " << String (beat (c->getPosition().getStart()), 2) << "-" << String (beat (c->getPosition().getEnd()), 2);
                        if (auto* mc = dynamic_cast<te::MidiClip*> (c)) o << "n" << mc->getSequence().getNumNotes();
                        if (auto* sc = dynamic_cast<te::StepClip*> (c)) { int n = 0; for (auto pat : sc->getPatterns()) for (int ch = 0; ch < sc->getChannels().size(); ++ch) n += pat.getChannel (ch).countNumberOfSetBits(); o << "s" << n; } } o << "\n"; }
                    return o + String (se.sections().size());
                };
                wait (300);
                const auto before = dump();
                auto loop = se.finishLoop();
                expect (loop.bars == 4 && loop.start == 0.0 && loop.tracks.size() == 5 && ! loop.more, "F1N1SH: four bars, five tracks");
                for (auto& t : loop.tracks) std::printf ("finish: %s = %s, lanes %d\n", t.name.c_str(), finish::roleName (t.role), t.lanes);
                {
                    FinishWindow w (se); w.open (v);
                    shotOf (w, "finish1.png");
                    w.form = finish::song; w.version = 1; w.think(); shotOf (w, "finish2.png");
                    w.form = finish::club; w.version = 0; w.think();
                    const int was = w.plan.blocks[0].on[0]; w.clickCell (0, 0); expect (w.plan.blocks[0].on[0] == 0 && was != 0, "F1N1SH: a click switches a field off");
                }
                for (int form = 0; form < finish::numForms; ++form)
                {
                    const auto plan = finish::plan (form, loop.bars, loop.tracks, 0);
                    expect (se.finishSong (loop, plan), "F1N1SH: written");
                    const double end = plan.bars() * 4.0;
                    std::vector<double> starts; double at = 0; for (auto& b : plan.blocks) { starts.push_back (at); at += b.bars * 4.0; }
                    int wrong = 0, clips = 0;
                    for (size_t i = 0; i < loop.tracks.size(); ++i)
                    {
                        auto* t = dynamic_cast<te::AudioTrack*> (te::findTrackForID (*se.edit, loop.ids[(int) i]));
                        for (auto* c : t->getClips())
                        {
                            ++clips;
                            const double a = beat (c->getPosition().getStart()), b = beat (c->getPosition().getEnd());
                            if (a < -0.01 || b > end + 0.01) ++wrong;
                            for (size_t k = 0; k < plan.blocks.size(); ++k)   /* never a clip where the plan says silence */
                                if (plan.blocks[k].on[i] == 0 && a < starts[k] + plan.blocks[k].bars * 4.0 - 0.01 && b > starts[k] + 0.01) ++wrong;
                        }
                        for (size_t k = 0; k < plan.blocks.size(); ++k)       /* and something where it says there is */
                        {
                            bool any = false;
                            for (auto* c : t->getClips()) any |= beat (c->getPosition().getStart()) < starts[k] + 13.0 && beat (c->getPosition().getEnd()) > starts[k] + 0.01;
                            if (any != (plan.blocks[k].on[i] != 0)) ++wrong;
                        }
                    }
                    expect (wrong == 0, ("F1N1SH: " + String (finish::formName (form)) + " plays what the plan says (" + String (wrong) + " wrong)").toRawUTF8());
                    expect (! se.sections().isEmpty() && std::abs (beat (se.sections().getLast()->getPosition().getEnd()) - end) < 0.01, "F1N1SH: the parts are named to the end");
                    std::printf ("finish: %s %d bars, %d clips, %d parts\n", finish::formName (form), plan.bars(), clips, se.sections().size());
                    if (form == finish::club)
                    {
                        for (auto* c : bass->getClips()) if (auto* mc = dynamic_cast<te::MidiClip*> (c)) expect (mc->getSequence().getNumNotes() > 0, "F1N1SH: the bass has its notes");
                        int hits = 0; if (auto* mc = dynamic_cast<te::MidiClip*> (perc->getClips()[0])) hits = mc->getSequence().getNumNotes();
                        expect (hits == 4, "F1N1SH: the intro keeps only the kick of the drum notes");
                        /* what you hear: intro thinner than the drop; the same bar of the drop twice is the same music */
                        auto level = [&] (double a, double b) {
                            File f = File::createTempFile (".wav");
                            se.renderPiece (f, range (a, b), [] (const File&) {});
                            for (int i = 0; i < 600 && se.exporting(); ++i) wait (25);
                            AudioFormatManager fm; fm.registerBasicFormats(); std::unique_ptr<AudioFormatReader> r (fm.createReaderFor (f)); double sum = 0;
                            if (r != nullptr) { AudioBuffer<float> x (2, (int) r->lengthInSamples); r->read (&x, 0, x.getNumSamples(), 0, true, true); for (int i = 0; i < x.getNumSamples(); ++i) sum += x.getSample (0, i) * x.getSample (0, i); sum /= jmax (1, x.getNumSamples()); }
                            r.reset(); f.deleteFile();
                            return 10.0 * std::log10 (sum + 1.0e-10);
                        };
                        const auto written = dump();
                        se.stepBack(); expect (dump() == before, "F1N1SH: one undo, and the loop is back");
                        se.stepBack (true); expect (dump() == written, "F1N1SH: redo, and the song is back");
                        const double intro = level (0, 16), gap = level (125, 128), drop = level (128, 144), later = level (144, 160), over = level (end + 8, end + 12);
                        std::printf ("finish: intro %.1f, gap %.1f, drop %.1f, next loop %.1f, after the end %.1f dB\n", intro, gap, drop, later, over);
                        expect (intro < drop - 0.3 && gap < drop - 3.0 && std::abs (drop - later) < 1.0 && over < -60.0, "F1N1SH: you can hear the shape");
                        v.arrangement().fitSong(); wait (400);
                        { Image img (Image::RGB, v.getWidth(), v.getHeight(), true); Graphics g (img); v.paintEntireComponent (g, true); FileOutputStream os (File::getCurrentWorkingDirectory().getChildFile ("finish3.png")); os.setPosition (0); os.truncate(); PNGImageFormat().writeImageToStream (img, os); }
                    }
                    se.stepBack();
                    for (int i = 0; form == finish::club && i < 6 && dump() != before; ++i) se.stepBack();   /* the renders above left steps of their own */
                    const auto back = dump();
                    if (back != before) std::printf ("before:\n%s\nafter undo:\n%s\n", before.toRawUTF8(), back.toRawUTF8());
                    expect (back == before, "F1N1SH: one undo, and the loop is back");
                }
                /* only one bar, taken with LOOP out of the middle */
                se.edit->getTransport().setLoopRange (range (4, 8)); se.edit->getTransport().looping = true;
                loop = se.finishLoop();
                expect (loop.bars == 1 && loop.start == 4.0 && loop.more && loop.fromLoop, "F1N1SH: LOOP decides");
                expect (se.finishSong (loop, finish::plan (finish::brief, loop.bars, loop.tracks, 0)), "F1N1SH: from one bar");
                expect (std::abs (beat (se.edit->getLength().inSeconds() > 0 ? te::toPosition (se.edit->getLength()) : te::TimePosition()) - 160.0) < 0.1, "F1N1SH: 40 bars");
                se.stepBack();
                expect (dump() == before, "F1N1SH: and back again");
                wavFile.deleteFile();
                std::printf ("finish: ok\n");
            }
            if (args.contains ("blind"))   /* BL1ND: only one mix, two versions of the song, equal loudness, six rounds, the song unchanged; two files; closed half way */
            {
                auto wait = [] (int ms) { MessageManager::getInstance()->runDispatchLoopUntil (ms); };
                auto& se = v.session;
                auto shotOf = [] (Component& c, const String& name) {
                    Image img (Image::RGB, c.getWidth(), c.getHeight(), true);
                    Graphics g (img); c.paintEntireComponent (g, true);
                    FileOutputStream os (File::getCurrentWorkingDirectory().getChildFile (name)); os.setPosition (0); os.truncate();
                    PNGImageFormat().writeImageToStream (img, os);
                };
                {
                    BlindWindow w (se); w.open (v); w.compareVersions();
                    expect (w.phase == BlindWindow::idle && w.note.contains ("only one mix"), "BL1ND: one mix is not enough");
                    shotOf (w, "blind0.png");
                }
                te::AudioTrack* loudest = nullptr;
                for (auto* t : se.tracks()) if (! t->getClips().isEmpty()) { loudest = t; break; }
                expect (loudest != nullptr, "BL1ND: the test song has a clip");
                if (loudest != nullptr)
                {
                    auto* vol = loudest->getVolumePlugin();
                    const float was = vol->getVolumeDb();
                    se.selectMixVersion (1); vol->setVolumeDb (was - 9.0f); se.selectMixVersion (0);
                    auto w = std::make_unique<BlindWindow> (se);
                    w->open (v); w->compareVersions();
                    for (int i = 0; i < 600 && w->phase == BlindWindow::working; ++i) wait (50);
                    std::printf ("blind: %s, clips %d at %.1f s, song %.1f s, A %.2f B %.2f LUFS\n", loudest->getName().toRawUTF8(), loudest->getClips().size(), loudest->getClips()[0]->getPosition().getStart().inSeconds(), se.edit->getLength().inSeconds(), w->loudness[0], w->loudness[1]);
                    expect (w->phase == BlindWindow::play, ("BL1ND: rendered (" + w->note + ")").toRawUTF8());
                    expect (se.mixVersion() == 0 && std::abs (vol->getVolumeDb() - was) < 0.05f, "BL1ND: the song has its mix back");
                    if (w->phase == BlindWindow::play)
                    {
                        float after[2];
                        for (int i = 0; i < 2; ++i)
                        {
                            LoudnessMeter lm; lm.prepare (w->player.rate);
                            lm.process (w->player.mix[i].getReadPointer (0), w->player.mix[i].getReadPointer (1), w->player.length());
                            after[i] = lm.integrated();
                        }
                        std::printf ("blind: A %.1f B %.1f LUFS, after %.1f / %.1f\n", w->loudness[0], w->loudness[1], after[0], after[1]);
                        expect (w->loudness[0] > w->loudness[1] + 0.3f, "BL1ND: A was louder");
                        expect (std::abs (after[0] - after[1]) < 0.2f, "BL1ND: now both are equally loud");
                        w->keyPressed (KeyPress (KeyPress::returnKey));
                        expect (w->game.round() == 0, "BL1ND: no vote before both were heard");
                        while (! w->game.over() && w->phase == BlindWindow::play)
                        {
                            const int r = w->game.round();
                            w->keyPressed (KeyPress ('1', 0, '1')); wait (950); w->keyPressed (KeyPress (KeyPress::spaceKey)); wait (950);
                            if (r == 0) shotOf (*w, "blind1.png");
                            if (w->game.behind (1) != 0) w->keyPressed (KeyPress (KeyPress::leftKey));   /* always the one with A behind it */
                            w->keyPressed (KeyPress (KeyPress::returnKey));
                            if (w->game.round() == r) { expect (false, "BL1ND: the vote counts"); break; }
                        }
                        expect (w->phase == BlindWindow::result && w->game.votes[0] == 6 && w->game.clear(), "BL1ND: A wins 6 : 0");
                        shotOf (*w, "blind2.png");
                    }
                    w.reset();
                    /* closed in the middle of the second mix: back to the version it was, no matter which one that is */
                    se.selectMixVersion (1);
                    {
                        BlindWindow q (se); q.open (v); q.compareVersions();
                        for (int i = 0; i < 400 && q.phase == BlindWindow::working && se.mixVersion() == 1; ++i) wait (10);
                        q.keyPressed (KeyPress (KeyPress::escapeKey));
                    }
                    for (int i = 0; i < 100 && se.exporting(); ++i) wait (50);
                    expect (se.mixVersion() == 1 && ! se.exporting(), "BL1ND: closed half way, and nothing has changed");
                    se.selectMixVersion (0);
                }
                {   /* two files with different rates, one is 6 dB louder; then the same one twice */
                    auto dir = File::createTempFile ("bl1nd"); dir.createDirectory();
                    auto write = [&] (const String& n, double sr, float gain, double hz) {
                        AudioBuffer<float> b (2, (int) (sr * 3)); for (int c = 0; c < 2; ++c) for (int i = 0; i < b.getNumSamples(); ++i) b.setSample (c, i, gain * (float) std::sin (i * hz * MathConstants<double>::twoPi / sr));
                        auto f = dir.getChildFile (n);
                        if (auto* os = f.createOutputStream().release()) if (std::unique_ptr<AudioFormatWriter> wr { WavAudioFormat().createWriterFor (os, sr, 2, 24, {}, 0) }) wr->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
                        return f;
                    };
                    const auto a = write ("one.wav", 44100, 0.2f, 440), b = write ("two.wav", 96000, 0.4f, 660);
                    BlindWindow w (se); w.open (v);
                    w.compareFiles (a, b);
                    expect (w.phase == BlindWindow::play && std::abs (w.loudness[1] - w.loudness[0] - 6.0f) < 1.0f && std::abs (w.player.length() - 3 * 44100) < 50, "BL1ND: two files of different rates");
                    {   /* switching and going round again: no click (a sine's own step is the limit), never out of bounds, never louder */
                        auto& pl = w.player;
                        pl.prepareToPlay (512, 48000);
                        AudioBuffer<float> o (2, 512);
                        float last = 0, jump = 0, top = 0;
                        for (int k = 0; k < 48000 * 8 / 512; ++k)
                        {
                            if (k % 37 == 0) pl.hear = 1 - pl.hear.load();
                            pl.getNextAudioBlock (AudioSourceChannelInfo (o));
                            for (int i = 0; i < 512; ++i) { const float x = o.getSample (0, i); jump = jmax (jump, std::abs (x - last)); top = jmax (top, std::abs (x)); last = x; }
                        }
                        std::printf ("blind: biggest step %.4f, peak %.3f\n", jump, top);
                        expect (jump < 0.03f && top > 0.1f && top < 0.3f, "BL1ND: switching doesn't click");
                    }
                    w.compareFiles (a, a);
                    expect (w.phase == BlindWindow::idle && w.note.contains ("exactly the same"), "BL1ND: the same file twice");
                    w.compareFiles (a, dir.getChildFile ("gone.wav"));
                    expect (w.phase == BlindWindow::idle && w.note.contains ("can't be read"), "BL1ND: a missing file");
                    dir.deleteRecursively();
                }
                std::printf ("blind: ok\n");
            }
            if (args.contains ("digger"))   /* D1GG3R: badly named samples find their own kind; close, folder, search, a sample without sound */
            {
                auto wait = [] (int ms) { MessageManager::getInstance()->runDispatchLoopUntil (ms); };
                auto dir = d4wnHome().getChildFile ("Samples").getChildFile ("d1gg3r test");
                dir.deleteRecursively(); dir.createDirectory();
                Random rnd (7);
                auto write = [&] (const String& name, int kind, double v)
                {
                    AudioBuffer<float> b (1, 22050); b.clear();
                    double ph = 0; float last = 0;
                    for (int i = 0; kind < 3 && i < 22050; ++i)
                    {
                        const double t = i / 44100.0; const float n = rnd.nextFloat() * 2 - 1;
                        ph += MathConstants<double>::twoPi * (kind == 0 ? 50 * v + 150 * std::exp (-t * 35) : 190 * v) / 44100.0;
                        const double y = kind == 0 ? std::sin (ph) * std::exp (-t * 9) : kind == 1 ? 0.4 * std::sin (ph) * std::exp (-t * 22) + 0.6 * n * std::exp (-t * 16 / v) : 0.6 * (n - last) * std::exp (-t * 45 / v);
                        last = n; b.setSample (0, i, (float) (y * 0.7));
                    }
                    WavAudioFormat wav;
                    if (auto* os = dir.getChildFile (name).createOutputStream().release())
                        if (std::unique_ptr<AudioFormatWriter> w { wav.createWriterFor (os, 44100, 1, 16, {}, 0) }) w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
                };
                for (int i = 0; i < 4; ++i) for (int k = 0; k < 3; ++k) write ("untitled " + String (i * 3 + k + 1) + "-" + "xyz"[k] + ".wav", k, 0.9 + 0.07 * i);
                write ("empty.wav", 3, 1);
                SampleBrowser b (v.session);
                b.setSize (1180, 420);
                auto idle = [&] { for (int i = 0; i < 200 && b.busy(); ++i) wait (50); wait (900); };
                idle();
                const int all = b.names().size();
                for (int k = 0; k < 3; ++k)
                {
                    b.dig (b.find ("untitled " + String (k + 1) + "-" + "xyz"[k] + ".wav"));
                    idle();
                    auto n = b.names();
                    expect (n.size() >= 12 && n[0] == "untitled " + String (k + 1) + "-" + "xyz"[k] + ".wav", "D1GG3R: the sample itself is on top");
                    for (int i = 0; i < 4; ++i) expect (n[i].contains (String ("-") + "xyz"[k]), (String ("D1GG3R: its own kind comes first (") + n[i] + ")").toRawUTF8());
                    expect (! n.contains ("empty.wav"), "D1GG3R: a silent file is no match");
                }
                {
                    Image img (Image::RGB, b.getWidth(), b.getHeight(), true);
                    Graphics g (img); b.paintEntireComponent (g, true);
                    FileOutputStream os (File::getCurrentWorkingDirectory().getChildFile ("digger.png")); os.setPosition (0); os.truncate();
                    PNGImageFormat().writeImageToStream (img, os);
                }
                expect (b.keyPressed (KeyPress (KeyPress::escapeKey)) && b.names().size() == all, "D1GG3R: ESC, and the list is as before");
                expect (d4wnHome().getChildFile ("sample-ears.bin").getSize() > 1000, "D1GG3R: it remembers what it heard");
                {   /* a second browser knows them already; looking again in the middle of a search is safe */
                    SampleBrowser c (v.session);
                    c.setSize (700, 300);
                    for (int i = 0; i < 100 && c.busy(); ++i) wait (50);
                    c.dig (c.find ("untitled 1-x.wav")); c.lookAgain();
                    for (int i = 0; i < 100 && c.busy(); ++i) wait (50);
                    c.dig (c.find ("untitled 1-x.wav"));
                }
                dir.deleteRecursively();
                std::printf ("digger: ok\n");
            }
            if (args.contains ("rows"))   /* the channel's lines: every one switches, moves and comes back; what a channel does not have is not there */
            {
                auto& se = v.session;
                auto* au = se.addAudioTrack(); au->setName ("VOICE");
                auto* sy = se.addTrack (nullptr); sy->setName ("PAD");
                auto yes = [] { return true; };
                for (auto* t : { au, sy, se.beatTrack() })
                {
                    ChannelRows r (se), snd (se);
                    r.setSize (110, 80); snd.setSize (110, 40);
                    r.channel ([t] { return t; }, yes, false, false); snd.sends ([t] { return t; }, yes, true);
                    expect (r.rows.size() == 4 && r.wanted() == 80, "ROWS: the same height on every channel");
                    expect (r.rows[ChannelRows::gateRow].live == (t == au) && r.rows[ChannelRows::pumpRow].live == (t != se.beatTrack()), "ROWS: GATE only where a mic is, PUMP not on the drums");
                    for (auto* list : { &r, &snd })
                        for (int i = 0; i < (int) list->rows.size(); ++i)
                        {
                            auto& row = list->rows[(size_t) i];
                            if (! row.live) continue;
                            expect (! row.on(), "ROWS: off at first");
                            list->toggle (i); expect (row.on(), "ROWS: a click switches it on");
                            row.set (0.6f); expect (std::abs (row.get() - 0.6f) < 0.02f && row.on(), "ROWS: dragging sets it");
                            row.set (0.35f); expect (std::abs (row.get() - 0.35f) < 0.02f, "ROWS: and sets it back");
                            list->toggle (i); expect (! row.on(), "ROWS: a click switches it off");
                            expect (row.value().isNotEmpty() && row.tip.isNotEmpty(), "ROWS: it has a value and a tip");
                        }
                }
                ChannelRows m (se); m.channel ([] { return (te::AudioTrack*) nullptr; }, yes, true, true);
                expect (m.rows.size() == 1 && m.rows[0].name == "COMP", "ROWS: the master has its compressor");
                ChannelRows gone (se); gone.channel ([au] { return au; }, [] { return false; }, false, false);
                for (auto& row : gone.rows) if (row.live) { row.setOn (true); row.set (0.5f); ignoreUnused (row.get(), row.value(), row.on()); }
                expect (se.lowCutOf (*au) <= 0, "ROWS: a deleted track is not touched");
                /* the picture: a voice at work */
                se.setLowCut (*au, 100.0f);
                if (auto* g = se.ensureGate (*au)) g->setEnabled (true);
                if (auto* c = se.compOf (au)) { Session::setComp (*c, 3, 0.55f); c->setEnabled (true); }
                se.setSendLevel (*au, 0, 0.3f); se.setPrinting (*au, true);
                if (auto* pp = se.ensurePump (*sy)) pp->setEnabled (true);
                se.setSendLevel (*sy, 1, 0.4f);
                if (auto* c = se.compOf (se.beatTrack())) c->setEnabled (true);
                se.selectTrack (au);
            }
            if (args.contains ("follow"))   /* FOLLOW: the EQ band is on the second note too, and gone where there is none */
            {
                auto& se = v.session;
                auto& um = se.edit->getUndoManager();
                auto* t = se.addAudioTrack(); t->setName ("BASS");
                auto* eq = se.eqOf (t);
                expect (! eq->follows(), "FOLLOW: off at first");
                um.beginNewTransaction(); eq->toggleFollow(); um.beginNewTransaction();
                expect (eq->followOf (1) == 1 && eq->followOf (2) == 0 && eq->isEnabled() && eq->midGain1->getCurrentValue() > 2.9f, "FOLLOW: one click, and it is heard");
                eq->toggleFollow();
                expect (! eq->follows() && std::abs (eq->midGain1->getCurrentValue()) < 0.01f, "FOLLOW: off, and the band is flat as before");
                eq->setFollow (2, 3); eq->toggleFollow(); eq->toggleFollow();
                expect (eq->followOf (1) == 0 && eq->followOf (2) == 3, "FOLLOW: comes back as it was");
                eq->setFollow (2, 0);
                /* half a bass on A2, half on E3, then the same with noise: what does the band do in the second half? */
                const double sr = 48000.0;
                auto file = [&] (const char* name, bool noise) {
                    auto f = File::getCurrentWorkingDirectory().getChildFile (name); f.deleteFile();
                    AudioBuffer<float> b (1, 96000); Random rnd (7);
                    for (int i = 0; i < 96000; ++i)
                    {
                        const double w = i * MathConstants<double>::twoPi * (i < 48000 ? 110.0 : 165.0) / sr;
                        b.setSample (0, i, noise ? 0.4f * rnd.nextFloat() - 0.2f : (float) (0.15 * std::sin (w) + 0.07 * std::sin (2 * w) + 0.05 * std::sin (3 * w)));
                    }
                    if (std::unique_ptr<AudioFormatWriter> w (WavAudioFormat().createWriterFor (f.createOutputStream().release(), sr, 1, 24, {}, 0)); w != nullptr) w->writeFromAudioSampleBuffer (b, 0, 96000);
                    return f;
                };
                auto level = [&] (const File& f, double hz) {     /* 0.5 s near the end; 0 Hz: everything */
                    AudioFormatManager fm; fm.registerBasicFormats();
                    std::unique_ptr<AudioFormatReader> r (fm.createReaderFor (f));
                    if (r == nullptr) return 1.0e-9;
                    AudioBuffer<float> x (2, 24000); r->read (&x, 0, 24000, 72000, true, true);
                    double re = 0, im = 0, all = 0;
                    for (int i = 0; i < 24000; ++i) { const double s0 = x.getSample (0, i), w = i * MathConstants<double>::twoPi * hz / sr; re += s0 * std::cos (w); im += s0 * std::sin (w); all += s0 * s0; }
                    return hz > 0 ? std::sqrt (re * re + im * im) : std::sqrt (all);
                };
                String what;
                eq->setFollow (1, 1); eq->midGain1->setParameter (6.0f, sendNotification);
                const auto bass = file ("follow-bass.wav", false), hiss = file ("follow-hiss.wav", true);
                const auto bassOut = se.printedFile (*t, bass, what), hissOut = se.printedFile (*t, hiss, what);
                const double note = 20 * std::log10 (level (bassOut, 165) / level (bass, 165)), noise = 20 * std::log10 (level (hissOut, 0) / level (hiss, 0));
                eq->setFollow (1, 2);
                const auto second = se.printedFile (*t, bass, what);
                const double h1 = 20 * std::log10 (level (second, 165) / level (bass, 165)), h2 = 20 * std::log10 (level (second, 330) / level (bass, 330));
                eq->setFollow (1, 0); eq->midGain1->setParameter (6.0f, sendNotification);
                const auto still = se.printedFile (*t, bass, what);
                const double fixed = 20 * std::log10 (level (still, 165) / level (bass, 165));
                std::printf ("follow: note %.2f dB, noise %.2f dB, 2nd harmonic: note %.2f / 2nd %.2f dB, FOLLOW off: %.2f dB\n", note, noise, h1, h2, fixed);
                expect (std::abs (note - 6.0) < 0.3, "FOLLOW: the second note has its 6 dB");
                expect (std::abs (noise) < 0.3, "FOLLOW: nothing happens to a sound without a note");
                expect (std::abs (h2 - 6.0) < 0.4 && h1 < 3.0, "FOLLOW: the 2nd harmonic, not the note");
                expect (fixed < 3.0, "FOLLOW off: the band stays at its own frequency");
                /* ASSIST does not take a following band away; undo does */
                eq->setFollow (1, 1);
                expect (eq->followOf (1) == 1, "FOLLOW: on again");
                eq->pretend (1, 110.0f, 1.0f);
                eq->midGain1->setParameter (7.0f, sendNotification); eq->hiGain->setParameter (-4.0f, sendNotification);
                auto* t2 = se.addAudioTrack(); t2->setName ("LEAD");
                if (auto* e2 = se.eqOf (t2)) { e2->toggleFollow(); e2->setFollow (2, 3); e2->pretend (1, 330.0f, 0.0f); e2->pretend (2, 990.0f, 0.0f); }
                for (auto& f : { bass, hiss, bassOut, hissOut, second, still }) f.deleteFile();
                se.selectTrack (t);
            }
            if (args.contains ("merge"))   /* MERGE: audio clips of a track become one that sounds the same; the button, UNDO, two tracks at once */
            {
                auto& se = v.session;
                auto wait = [] (int ms) { MessageManager::getInstance()->runDispatchLoopUntil (ms); };
                auto here = File::getCurrentWorkingDirectory();
                auto write = [&] (const char* name, double sr, int ch, double hz) {
                    auto f = here.getChildFile (name); f.deleteFile();
                    AudioBuffer<float> b (ch, (int) (sr * 3));
                    for (int c = 0; c < ch; ++c) for (int i = 0; i < b.getNumSamples(); ++i) b.setSample (c, i, 0.25f * (float) std::sin (i * MathConstants<double>::twoPi * hz * (1 + c) / sr));
                    if (std::unique_ptr<AudioFormatWriter> w (WavAudioFormat().createWriterFor (f.createOutputStream().release(), sr, (unsigned) ch, 24, {}, 0)); w != nullptr) w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
                    return f; };
                const auto fa = write ("merge-a.wav", 48000, 2, 220.0), fb = write ("merge-b.wav", 48000, 1, 500.0), fc = write ("merge-c.wav", 44100, 1, 500.0);
                auto* t = se.addAudioTrack(); t->setName ("GUITAR");
                if (auto* vp = t->getVolumePlugin()) { vp->setVolumeDb (-4.0f); vp->setPan (0.4f); }
                auto sec = [] (double x) { return te::TimePosition::fromSeconds (x); };
                auto len = [] (double x) { return te::TimeDuration::fromSeconds (x); };
                auto put = [&] (te::AudioTrack& on, const File& f, double at, double l, double off) { return on.insertWaveClip (f.getFileNameWithoutExtension(), f, { { sec (at), len (l) }, len (off) }, false); };
                auto done = [&] { for (int i = 0; i < 800 && se.exporting(); ++i) wait (25); wait (50); };
                auto heard = [&] (te::AudioTrack& tr, const char* name) {      /* the track with its channel, 0 to 8 s */
                    auto p = se.renderParamsFor (here.getChildFile (name), false, &tr);
                    p.time = { sec (0), sec (8) }; p.endAllowance = {}; p.destFile.deleteFile();
                    {
                        te::Edit::ScopedRenderStatus hold (*se.edit, true);
                        std::atomic<bool> over { false };
                        auto h = te::EditRenderer::render (p, [&over] (auto r) { if (! r.has_value()) std::fprintf (stderr, "heard: %s\n", r.error().c_str()); over = true; });
                        for (int i = 0; i < 800 && ! over; ++i) wait (25);
                        h.reset(); wait (50);
                    }
                    AudioBuffer<float> x (2, 0); AudioFormatManager fm; fm.registerBasicFormats();
                    if (std::unique_ptr<AudioFormatReader> r (fm.createReaderFor (p.destFile)); r != nullptr) { x.setSize (2, (int) r->lengthInSamples); r->read (&x, 0, x.getNumSamples(), 0, true, true); }
                    return x; };
                auto apart = [] (const AudioBuffer<float>& x, const AudioBuffer<float>& y) {   /* the difference, loudest tenth of a second (the engine starts a clip up to one sample early or late for its first block), and how loud it is at all */
                    float d = 0; const int n = jmin (x.getNumSamples(), y.getNumSamples(), (int) (4.99 * 44100));
                    AudioBuffer<float> z (2, n); for (int c = 0; c < 2; ++c) { z.copyFrom (c, 0, x, c, 0, n); z.addFrom (c, 0, y, c, 0, n, -1.0f); }
                    for (int c = 0; c < 2; ++c) for (int i = 0; i + 4410 <= n; i += 4410) d = jmax (d, z.getRMSLevel (c, i, 4410));
                    return std::pair (d, x.getMagnitude (0, x.getNumSamples())); };

                /* fades and gain, a gap, two that overlap, one with an effect of its own, one muted */
                auto c1 = put (*t, fa, 1.0, 1.5, 0.3), c2 = put (*t, fb, 3.0, 1.2, 0.0), c3 = put (*t, fa, 4.0, 1.0, 1.0), quiet = put (*t, fb, 2.6, 0.3, 0.0);
                c1->setFadeIn (len (0.2)); c1->setFadeOut (len (0.4)); c1->setGainDB (-5.0f);
                c2->setGainDB (3.0f); quiet->setMuted (true);
                if (auto* list = c3->getPluginList()) if (auto fx = se.edit->getPluginCache().createNewPlugin (te::LowPassPlugin::xmlTypeName, {})) { list->insertPlugin (fx, 0, nullptr); if (auto* lp = dynamic_cast<te::LowPassPlugin*> (fx.get())) lp->frequency->setParameter (300.0f, sendNotification); }
                expect (c3->getPluginList() != nullptr && c3->getPluginList()->size() == 1, "MERGE: a clip with an effect on it");
                const auto before = heard (*t, "merge-before.wav");
                se.selectOnly (c1.get());
                expect (se.mergeable() == 0, "MERGE: one clip, no button");
                se.setClipSelection ({ c1.get(), c2.get(), c3.get(), quiet.get() });
                expect (se.mergeable() == 3, "MERGE: three clips, the button is there");
                wait (100);
                { auto img = v.createComponentSnapshot (v.getLocalBounds(), true, 1.0f); FileOutputStream os (here.getChildFile ("merge1.png")); os.setPosition (0); os.truncate(); PNGImageFormat().writeImageToStream (img, os); }
                se.glueClips(); done();
                auto clips = [&] (te::AudioTrack& tr) { int n = 0; for (auto* c : tr.getClips()) n += ! c->isMuted(); return n; };
                expect (clips (*t) == 1 && t->getClips().size() == 2, "MERGE: one clip, the muted one is left alone");
                auto* one = se.selectedClips().getFirst();
                expect (one != nullptr && std::abs (one->getPosition().getStart().inSeconds() - 1.0) < 1.0e-6 && std::abs (one->getPosition().getEnd().inSeconds() - 5.0) < 1.0e-6, "MERGE: from the first start to the last end");
                expect (one != nullptr && one->getName() == "merge-a" && one->getSourceFileReference().getFile().getParentDirectory().getFileName() == "Bounces", "MERGE: it keeps the name, its file is in the song's folder");
                const auto after = heard (*t, "merge-after.wav");
                const auto [diff, loud] = apart (before, after);
                std::printf ("merge: loudest %.3f, difference %.5f\n", loud, diff);
                expect (loud > 0.1f && diff < 0.01f, "MERGE: it sounds exactly as before");
                { auto img = v.createComponentSnapshot (v.getLocalBounds(), true, 1.0f); FileOutputStream os (here.getChildFile ("merge2.png")); os.setPosition (0); os.truncate(); PNGImageFormat().writeImageToStream (img, os); }
                se.edit->getUndoManager().undo(); wait (50);
                expect (clips (*t) == 3, "MERGE: one UNDO brings the three back");
                expect (apart (before, heard (*t, "merge-undo.wav")).first < 1.0e-4f, "MERGE: and they sound as before");

                /* a cut heals without a new file; two tracks at once: one clip on each; the glue tool; the song plays on */
                for (int i = t->getClips().size(); --i >= 0;) t->getClips()[i]->removeFromParent();
                auto* u = se.addAudioTrack();
                auto w1 = put (*t, fa, 1.0, 2.0, 0.0); se.splitClipsAt (se.edit->tempoSequence.toBeats (sec (2.0)).inBeats(), w1.get());
                put (*u, fa, 1.0, 1.0, 0.0); put (*u, fb, 2.5, 1.0, 0.0);
                Array<te::Clip*> all; for (auto* tr : { t, u }) for (auto* c : tr->getClips()) all.add (c);
                se.setClipSelection (all);
                expect (all.size() == 4 && se.mergeable() == 4, "MERGE: two tracks at once");
                /* (the sound card may still be starting: wait until the song plays by itself for a second and a half) */
                auto& tr = se.edit->getTransport();
                for (int i = 0; i < 4; ++i) { tr.play (false); wait (1500); if (tr.isPlaying()) break; }
                const bool plays = tr.isPlaying();
                se.glueClips();
                done();
                expect (tr.isPlaying() == plays, "MERGE: the song plays on meanwhile");
                std::printf ("merge: %s\n", plays ? "it played" : "no playback on this machine");
                se.edit->getTransport().stop (false, false);
                expect (clips (*t) == 1 && clips (*u) == 1, "MERGE: one clip on each track");
                expect (t->getClips()[0]->getSourceFileReference().getFile() == fa, "MERGE: two halves of one cut need no new file");
                put (*u, fa, 4.0, 1.0, 0.0);
                expect (se.glueToNext (*u->getClips()[0]), "GLUE tool: two audio clips"); done();
                expect (clips (*u) == 1 && std::abs (u->getClips()[0]->getPosition().getEnd().inSeconds() - 5.0) < 1.0e-6, "GLUE tool: they are one");

                /* stretched clips, and clips moved while it works: they stay */
                for (int i = u->getClips().size(); --i >= 0;) u->getClips()[i]->removeFromParent();
                auto s1 = put (*u, fa, 0.5, 1.0, 0.0), s2 = put (*u, fb, 2.0, 1.0, 0.0);
                se.stretchClip (*s1, s1->getLengthInBeats().inBeats() * 1.25); wait (1500);
                const auto sBefore = heard (*u, "merge-s1.wav");
                se.setClipSelection ({ s1.get(), s2.get() }); se.glueClips(); s2->setStart (sec (3.0), false, true); done();
                expect (clips (*u) == 2 && ! se.exporting(), "MERGE: a clip moved meanwhile, both stay");
                s2->setStart (sec (2.0), false, true);
                se.setClipSelection ({ s1.get(), s2.get() }); se.glueClips(); done();
                const auto [sd, sl] = apart (sBefore, heard (*u, "merge-s2.wav"));
                std::printf ("merge, stretched: loudest %.3f, difference %.5f\n", sl, sd);
                expect (clips (*u) == 1 && sl > 0.1f && sd < 0.01f, "MERGE: a stretched clip sounds as before");

                /* files of different sample rates: the better one wins, the loudness stays */
                for (int i = u->getClips().size(); --i >= 0;) u->getClips()[i]->removeFromParent();
                auto m1 = put (*u, fa, 0.5, 1.0, 0.0), m2 = put (*u, fc, 2.0, 1.0, 0.0);
                const auto mBefore = heard (*u, "merge-m1.wav");
                se.setClipSelection ({ m1.get(), m2.get() }); se.glueClips(); done();
                const auto mAfter = heard (*u, "merge-m2.wav");
                bool same = clips (*u) == 1 && te::AudioFile (se.engine, u->getClips()[0]->getSourceFileReference().getFile()).getSampleRate() == 48000.0;
                for (int k = 0; k < 35; ++k) same = same && mAfter.getNumSamples() > (k + 1) * 4410 && std::abs (mBefore.getRMSLevel (0, k * 4410, 4410) - mAfter.getRMSLevel (0, k * 4410, 4410)) < 0.003f;
                expect (same, "MERGE: files of two sample rates, as loud as before");
            }
            if (args.contains ("print"))   /* LOW CUT and PRINT: a take with a rumble is printed without it, the dry one stays */
            {
                auto& se = v.session;
                auto* t = se.addAudioTrack();
                t->setName ("VOICE");
                const double sr = 48000.0;
                auto wav = File::getCurrentWorkingDirectory().getChildFile ("print-dry.wav");
                wav.deleteFile();
                AudioBuffer<float> b (1, 96000);
                for (int i = 0; i < 96000; ++i) b.setSample (0, i, 0.3f * (float) std::sin (i * MathConstants<double>::twoPi * 30.0 / sr) + 0.2f * (float) std::sin (i * MathConstants<double>::twoPi * 1000.0 / sr));
                { auto os = wav.createOutputStream(); if (std::unique_ptr<AudioFormatWriter> w (WavAudioFormat().createWriterFor (os.release(), sr, 1, 24, {}, 0)); w != nullptr) w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples()); }
                MemoryBlock dryBytes, nowBytes; wav.loadFileAsData (dryBytes);
                auto tone = [&] (const File& f, double hz) {      /* how loud one frequency is, second half of the file */
                    AudioFormatManager fm; fm.registerBasicFormats();
                    std::unique_ptr<AudioFormatReader> r (fm.createReaderFor (f));
                    if (r == nullptr || r->lengthInSamples < 96000) return -1.0;
                    AudioBuffer<float> x (2, 48000); r->read (&x, 0, 48000, 48000, true, true);
                    double re = 0, im = 0;
                    for (int i = 0; i < 48000; ++i) { const double w = i * MathConstants<double>::twoPi * hz / sr; re += x.getSample (0, i) * std::cos (w); im += x.getSample (0, i) * std::sin (w); }
                    return 2.0 * std::sqrt (re * re + im * im) / 48000.0;
                };
                auto take = [&] (double at, double len) {
                    return t->insertWaveClip ("Take", wav, { { te::TimePosition::fromSeconds (at), te::TimeDuration::fromSeconds (len) }, te::TimeDuration::fromSeconds (0.25) }, false); };
                expect (se.canPrint (*t) && ! se.canPrint (*se.addTrack (nullptr)), "PRINT: only on tracks that record audio");
                expect (se.lowCutOf (*t) <= 0, "LOW CUT: off at first");
                /* PRINT with nothing switched on leaves the take alone */
                se.setPrinting (*t, true);
                auto c0 = take (0.0, 1.0);
                expect (! se.printClip (*c0) && ! c0->isMuted() && se.printTrackOf (*t, false) == nullptr, "PRINT: nothing to print, nothing happens");
                c0->removeFromParent();
                se.setLowCut (*t, 120.0f); se.toggleLowCut (*t);
                expect (se.lowCutOf (*t) <= 0, "LOW CUT: the button switches it off");
                se.toggleLowCut (*t);
                expect (std::abs (se.lowCutOf (*t) - 120.0f) < 0.5f, "LOW CUT: on again at its frequency");
                const int before = se.tracks().size();
                /* PRINT off: a new take stays as it is */
                se.setPrinting (*t, false);
                auto cOff = take (0.0, 1.5);
                se.printTakes();
                expect (se.tracks().size() == before && ! cOff->isMuted(), "PRINT off: the take is dry and plays");
                cOff->removeFromParent();
                se.setPrinting (*t, true);
                auto c1 = take (0.0, 1.5);
                se.printTakes();
                auto* pt = se.printTrackOf (*t, false);
                expect (pt != nullptr && pt->getClips().size() == 1 && se.tracks().size() == before + 1, "PRINT: the take is on a track of its own");
                if (pt != nullptr && pt->getClips().size() == 1)
                {
                    auto* pc = dynamic_cast<te::WaveAudioClip*> (pt->getClips()[0]);
                    const auto f = pc->getCurrentSourceFile();
                    const double low = tone (f, 30.0) / tone (wav, 30.0), mid = tone (f, 1000.0) / tone (wav, 1000.0);
                    std::printf ("print: 30 Hz %.1f dB, 1 kHz %.2f dB\n", 20.0 * std::log10 (low), 20.0 * std::log10 (mid));
                    expect (low < 0.1 && std::abs (mid - 1.0) < 0.03, "PRINT: the rumble is gone, the voice is not touched");
                    wav.loadFileAsData (nowBytes);
                    expect (c1->isMuted() && nowBytes == dryBytes, "PRINT: the dry take is kept, muted");
                    expect (pc->getPosition().getOffset() == c1->getPosition().getOffset() && pc->getPosition().time == c1->getPosition().time, "PRINT: it sits exactly where the dry one is");
                    expect (! se.eqOf (pt)->isEnabled() && se.eqOf (t)->isEnabled() && se.eqOf (pt)->hpFreq->getCurrentValue() < 20.5f, "PRINT: the sound is not heard twice");
                    expect (! se.canPrint (*pt) && se.inputOf (*pt).isEmpty(), "PRINT: its track does not record");
                    se.printTakes();
                    expect (pt->getClips().size() == 1, "PRINT: every take only once");
                    take (0.5, 0.5);                              /* a punch in the middle */
                    se.printTakes();
                    double sum = 0; for (auto* c : pt->getClips()) sum += c->getPosition().getLength().inSeconds();
                    expect (se.printTrackOf (*t, false) == pt && se.tracks().size() == before + 1 && pt->getClips().size() == 3 && std::abs (sum - 1.5) < 0.01, "PRINT: a punch replaces only its part");
                }
                se.selectTrack (t);
            }
            if (args.contains ("assist"))   /* ASSIST: a rumbling channel with level jumps is heard, set, switched, undone */
            {
                auto& se = v.session;
                auto wait = [] (int ms) { MessageManager::getInstance()->runDispatchLoopUntil (ms); };
                v.setView (1);
                auto* t = se.addTrack (nullptr);
                t->setName ("Vocals");
                auto* eq = se.eqOf (t); auto* comp = se.compOf (t);
                expect (eq != nullptr && comp != nullptr, "assist: the channel has its strip");
                eq->midGain1->setParameter (3.0f, sendNotification); eq->setEnabled (false);
                auto shot = [&] (const char* f) {
                    wait (300);
                    auto img = v.createComponentSnapshot (v.getLocalBounds(), true, 1.0f);
                    PNGImageFormat png; FileOutputStream os { File (f) };
                    if (os.openedOk()) { os.setPosition (0); os.truncate(); png.writeImageToStream (img, os); }
                };
                /* what the audio thread would do: a few seconds of a made-up voice */
                auto feed = [&] (double secs) {
                    const double sr = eq->listen.sampleRate();
                    std::vector<float> d (512);
                    Random rnd (5); double ph = 0; float br = 0;
                    for (int i = 0; i < (int) (secs * sr) && ! eq->listen.done; i += 512)
                    {
                        for (int k = 0; k < 512; ++k)
                        {
                            const double tm = (i + k) / sr, x = std::fmod (tm, 0.8);
                            const int w = (int) (tm / 0.8);
                            const double f = 180.0 + 23.0 * (w * 5 % 7); ph += f / sr;
                            double y = 0;
                            for (int h = 1; h < 40; ++h) y += std::sin (MathConstants<double>::twoPi * h * ph + h * h) / std::pow (h, 1.3);
                            const float n = rnd.nextFloat() - 0.5f; br += (n - br) * 0.3f;
                            d[(size_t) k] = (float) (0.1 * (y + 0.3 * (n - br)) * (x < 0.6 ? 1.0 : 0.0) * (w % 2 ? 0.2 : 1.0) + 0.04 * std::sin (MathConstants<double>::twoPi * 35.0 * tm) + 0.001 * n);
                        }
                        eq->listen.push (d.data(), d.data(), 512, sr);
                    }
                };
                v.openAssist (*t);
                wait (200);
                auto& card = v.assistCard();
                expect (card.isVisible() && card.page() == AssistCard::Page::ask, "assist: the card opens and asks");
                shot ("/tmp/assist1.png");
                card.press ("LISTEN"); wait (150);
                expect (card.page() == AssistCard::Page::listening, "assist: listening");
                feed (5.0);
                shot ("/tmp/assist2.png");
                expect (std::abs (eq->midGain1->getCurrentValue() - 3.0f) < 0.01f, "assist: nothing is touched while it listens");
                feed (60.0);
                for (int i = 0; i < 200 && card.page() != AssistCard::Page::result; ++i) wait (100);
                shot ("/tmp/assist3.png");
                expect (card.page() == AssistCard::Page::result && Assistant::isOn (*t), "assist: the result is there and on");
                const float hp = eq->hpFreq->getCurrentValue(), thr = comp->thresholdGain.getCurrentValue();
                std::printf ("assist: low cut %.0f, comp %d at %.1f dB, out %.1f, gate %d\n", hp, comp->isEnabled(), Decibels::gainToDecibels (thr), comp->outputDb.getCurrentValue(), se.gateOf (t) != nullptr && se.gateOf (t)->isEnabled());
                expect (eq->isEnabled() && hp > 60.0f && comp->isEnabled() && thr < 0.95f, "assist: low cut and compressor are set");
                card.press ("BEFORE"); wait (100);
                expect (! eq->isEnabled() && ! comp->isEnabled() && std::abs (eq->midGain1->getCurrentValue() - 3.0f) < 0.01f && eq->hpFreq->getCurrentValue() < 20.5f, "assist: BEFORE is the channel as it was");
                card.press ("AFTER"); wait (100);
                expect (eq->isEnabled() && std::abs (eq->hpFreq->getCurrentValue() - hp) < 0.5f && std::abs (comp->thresholdGain.getCurrentValue() - thr) < 0.001f, "assist: AFTER brings it back");
                se.assist->setAmount (*t, 0.0f, true); wait (50);
                expect (! eq->isEnabled() && ! comp->isEnabled(), "assist: AMOUNT 0 does nothing");
                se.assist->setAmount (*t, 1.0f, true); wait (50);
                expect (comp->thresholdGain.getCurrentValue() < thr, "assist: AMOUNT 100 does more");
                se.stepBack(); se.stepBack(); wait (200);
                expect (std::abs (comp->thresholdGain.getCurrentValue() - thr) < 0.01f && std::abs (Assistant::amount (*t) - 0.5f) < 0.01f && eq->isEnabled(), "assist: undo takes AMOUNT back");
                se.stepBack(); se.stepBack(); se.stepBack(); wait (200);
                expect (! Assistant::used (*t) && ! eq->isEnabled() && ! comp->isEnabled() && std::abs (eq->midGain1->getCurrentValue() - 3.0f) < 0.01f, "assist: undo takes all of it back");
                se.stepBack (true); wait (200);
                expect (std::abs (comp->thresholdGain.getCurrentValue() - thr) < 0.01f && Assistant::isOn (*t) && eq->isEnabled() && comp->isEnabled(), "assist: redo");
                /* MIX: the button switches, on a channel never used it opens the card */
                se.assist->setOn (*t, false);
                expect (! Assistant::isOn (*t) && Assistant::used (*t) && ! eq->isEnabled(), "assist: OFF");
                se.assist->setOn (*t, true);
                v.setView (2); shot ("/tmp/assist4.png");
                v.openAssist (*se.beatTrack()); wait (200);
                expect (card.isVisible() && card.track() == se.beatTrack(), "assist: opens for the BEAT track");
                /* a new song while it listens, then while it thinks */
                card.press ("LISTEN"); wait (100);
                se.newSong(); wait (300);
                expect (se.assist->state() == Assistant::State::idle && ! card.isVisible(), "assist: a new song lets go");
                auto* n = se.addTrack (nullptr); eq = se.eqOf (n);
                se.assist->listen (*n, 0); feed (60.0); wait (120);
                se.newSong(); wait (1500);
                expect (se.assist->state() == Assistant::State::idle, "assist: a new song while it thinks");
                n = se.addTrack (nullptr); se.assist->listen (*n, 0); n->edit.deleteTrack (n); wait (200);
                expect (se.assist->state() == Assistant::State::idle, "assist: the channel is deleted while it listens");
                std::printf ("assist: ok\n");
            }
            if (args.contains ("matching")) testMatch (v, [this] (bool ok, const char* what) { expect (ok, what); });   /* MATCH */
            if (args.contains ("autogainlive")) testAutoGainLive (v, [this] (bool ok, const char* what) { expect (ok, what); });
            if (args.contains ("bars")) BarsTest::run (v, [this] (bool ok, const char* what) { expect (ok, what); });      /* time signatures (TestBars.h) */
            if (args.contains ("autogain")) testAutoGain (v, [this] (bool ok, const char* what) { expect (ok, what); });   /* AUTO GAIN (TestGain.h) */
            if (args.contains ("voicetune"))   /* STIMMBRUCH: added, its key from the song, its panel, heard, undone, saved, exported in time */
            {
                bool voiceClick (Component&, const String&);
                auto& se = v.session;
                auto wait = [] (int ms) { MessageManager::getInstance()->runDispatchLoopUntil (ms); };
                v.setView (1);
                auto* t = se.addAudioTrack();
                const auto d = Session::voiceTuneDesc();
                bool listed = false; for (auto& x : se.swtdEffects()) listed = listed || Session::isVoiceTune (x);
                expect (listed, "voicetune: it is in the effect list");
                bool builtin = false;
                auto* dragged = InstrumentZone::fromDragId (se.engine, "fx:" + d.createIdentifierString(), builtin);
                expect (dragged != nullptr && Session::isVoiceTune (*dragged), "voicetune: it can be dragged onto a track");
                se.addEffect (*t, d);
                auto find = [&se] { VoiceTunePlugin* f = nullptr; for (auto* x : se.tracks()) for (auto* q : x->pluginList.getPlugins()) if (auto* z = dynamic_cast<VoiceTunePlugin*> (q)) f = z; return f; };
                auto* p = find();
                expect (p != nullptr, "voicetune: on the track");
                /* the song says D minor */
                se.setChords ({ Session::Chord { 0, 4, 2, 1 }, Session::Chord { 4, 4, 10, 0 }, Session::Chord { 8, 4, 5, 0 }, Session::Chord { 12, 4, 0, 0 } });
                se.feedVoices();
                int from = 0; const int key = p->usedKey (&from);
                expect (from == 1 && (key == 14 || key == 5), "voicetune: the key comes from the song");   /* D minor, or F major: the same notes */
                openPluginWindow (*p); wait (400);
                expect (voiceClick (v, "E") && p->getKey() == 4 && voiceClick (v, "MINOR") && p->usedKey() == 16, "voicetune: a key by hand");
                expect (voiceClick (v, "FULL") && p->getStep (0) == 2 && p->getStep (3) == -7, "voicetune: four voices");
                wait (500); se.stepBack(); wait (150);
                expect (p->getStep (3) == voice::OFF || p->getKey() == 4, "voicetune: undo");
                for (const char* b : { "HARD", "CHOIR", "NATURAL", "DUET", "POP", "LIVE", "STUDIO", "FOLLOW CHORDS", "FOLLOW CHORDS", "EVERY NOTE", "AUTO", "MAJOR", "AUTO" }) { expect (voiceClick (v, b), "voicetune: button"); wait (30); }
                /* a voice a third of a semitone flat (A3 is not quite there) comes out right and in time */
                voiceClick (v, "HARD"); p->setKey (9); p->setScale (voice::MAJOR);
                const double sr = 44100, f0 = 220.0 * std::pow (2.0, -0.33 / 12.0);
                AudioBuffer<float> b (1, (int) sr * 3); b.clear();
                for (int i = (int) (sr * 0.5); i < (int) (sr * 2.5); ++i) for (int h = 1; h < 12; ++h) b.addSample (0, i, 0.12f / (float) h * (float) std::sin (MathConstants<double>::twoPi * f0 * h * i / sr));
                const File wav = File::getSpecialLocation (File::tempDirectory).getChildFile ("d4wn-voice.wav"), out = wav.getSiblingFile ("d4wn-voice-out.wav"), song = wav.getSiblingFile ("d4wn-voice.d4wn");
                wav.deleteFile(); out.deleteFile(); song.deleteFile();
                { auto os = wav.createOutputStream(); if (std::unique_ptr<AudioFormatWriter> w (WavAudioFormat().createWriterFor (os.release(), sr, 1, 24, {}, 0)); w != nullptr) w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples()); }
                expect (se.importAudio ({ wav }, t, 0) > 0, "voicetune: a recording on the track");
                wait (200);
                t->setSolo (true);
                se.saveTo (song); wait (200);
                expect (se.load (song), "voicetune: opened again"); wait (400);
                p = find();
                expect (p != nullptr && p->getKey() == 9 && p->par[0]->getCurrentValue() > 0.99f, "voicetune: it is in the song");
                { auto rp = se.renderParamsFor (out, false, dynamic_cast<te::AudioTrack*> (p->getOwnerTrack())); std::atomic<bool> done { false }; te::Edit::ScopedRenderStatus rs (*se.edit, true);
                  auto h = te::EditRenderer::render (rp, [&done] (tl::expected<File, std::string> r2) { if (! r2.has_value()) std::printf ("voicetune: %s\n", r2.error().c_str()); done = true; });
                  for (int i = 0; i < 200 && ! done; ++i) wait (50); }
                AudioFormatManager fm; fm.registerBasicFormats();
                std::unique_ptr<AudioFormatReader> r (fm.createReaderFor (out));
                expect (r != nullptr, "voicetune: rendered");
                if (r == nullptr) r.reset (fm.createReaderFor (wav));
                AudioBuffer<float> o (2, (int) r->lengthInSamples); r->read (&o, 0, o.getNumSamples(), 0, true, true);
                int first = -1; for (int i = 0; i < o.getNumSamples() && first < 0; ++i) if (std::abs (o.getSample (0, i)) > 0.02f) first = i;
                auto power = [&] (double hz) { double a = 0, c = 0; for (int i = (int) sr; i < (int) (sr * 2); ++i) { const double w = MathConstants<double>::twoPi * hz * i / sr, x = o.getSample (0, i); a += x * std::cos (w); c += x * std::sin (w); } return a * a + c * c; };
                std::printf ("voicetune: begins at %.1f ms, tuned %.1f dB over flat\n", first / sr * 1000.0, 10.0 * std::log10 (power (220.0) / (power (f0) + 1.0e-9)));
                expect (std::abs (first / sr - 0.5) < 0.02, "voicetune: in time, its delay is made good");
                expect (power (220.0) > power (f0) * 10.0, "voicetune: A3 is A3");
                {   /* BEND: heard in the export, saved with the song, and the same every time */
                    p->par[8]->setParameter (0.9f, sendNotification); wait (100); se.saveTo (song); wait (100);
                    expect (se.load (song), "voicetune: opened with BEND"); wait (300); p = find();
                    expect (p != nullptr && std::abs (p->par[8]->getCurrentValue() - 0.9f) < 0.01f, "voicetune: BEND is in the song");
                    AudioBuffer<float> take[2];
                    for (int n = 0; n < 2; ++n)
                    {
                        const File f = wav.getSiblingFile ("d4wn-voice-bend" + String (n) + ".wav"); f.deleteFile();
                        auto rp = se.renderParamsFor (f, false, dynamic_cast<te::AudioTrack*> (p->getOwnerTrack())); std::atomic<bool> done { false }; te::Edit::ScopedRenderStatus rs (*se.edit, true);
                        auto h = te::EditRenderer::render (rp, [&done] (tl::expected<File, std::string>) { done = true; });
                        for (int i = 0; i < 200 && ! done; ++i) wait (50);
                        if (std::unique_ptr<AudioFormatReader> q (fm.createReaderFor (f)); q != nullptr) { take[n].setSize (2, (int) q->lengthInSamples); q->read (&take[n], 0, (int) q->lengthInSamples, 0, true, true); }
                        f.deleteFile();
                    }
                    double all = 0, bent = 0, apart = 0;
                    for (int i = 0; i < jmin (o.getNumSamples(), take[0].getNumSamples(), take[1].getNumSamples()); ++i) { all += std::abs (o.getSample (0, i)); bent += std::abs (o.getSample (0, i) - take[0].getSample (0, i)); apart += std::abs (take[1].getSample (0, i) - take[0].getSample (0, i)); }
                    std::printf ("voicetune: BEND changes %.2f of the voice, two exports differ by %.5f\n", bent / (all + 1.0e-9), apart / (all + 1.0e-9));
                    expect (all > 1 && bent > 0.3 * all && apart < 0.001 * all, "voicetune: BEND in the export, twice the same");
                }
                wav.deleteFile(); out.deleteFile(); song.deleteFile();
                /* a loop that goes from C major to E flat major after eight bars: nobody plays it once first, the change comes on its beat */
                {
                    se.newSong(); wait (200); se.setBpm (120);
                    for (auto* x : se.tracks()) for (auto* c : x->getClips()) c->removeFromParent();   /* only the loop speaks */
                    const File loop = wav.getSiblingFile ("d4wn-voice-loop.wav"); loop.deleteFile();   /* (another name: the engine remembers a file's length) */
                    auto same = [] (int a, int b) { return a == b || (a >= 0 && b >= 0 && voice::maskOf (a % 12, a / 12) == voice::maskOf (b % 12, b / 12)); };
                    AudioBuffer<float> m (1, (int) sr * 32); m.clear();
                    for (int bar = 0; bar < 16; ++bar)
                    {
                        static const int chord[4][3] = { { 0, 4, 7 }, { 7, 11, 14 }, { 9, 12, 16 }, { 5, 9, 12 } };
                        for (int n : chord[bar % 4]) for (int h = 1; h < 8; ++h)
                        {
                            const double w = MathConstants<double>::twoPi * 440.0 * std::pow (2.0, (48 + n + (bar >= 8 ? 3 : 0) - 69) / 12.0) * h / sr;
                            for (int i = 0; i < (int) (sr * 2); ++i) m.addSample (0, bar * (int) (sr * 2) + i, 0.08f / (float) h * (float) std::sin (w * i) * (float) jmin (1.0, i / 400.0, (sr * 2 - i) / 400.0));
                        }
                    }
                    { auto os = loop.createOutputStream(); if (std::unique_ptr<AudioFormatWriter> w (WavAudioFormat().createWriterFor (os.release(), sr, 1, 24, {}, 0)); w != nullptr) w->writeFromAudioSampleBuffer (m, 0, m.getNumSamples()); }
                    auto* sings = se.addAudioTrack(); auto* beat = se.addAudioTrack();
                    se.addEffect (*sings, d); p = find();
                    expect (se.importAudio ({ loop }, beat, 0) > 0, "voicetune: a loop beside the voice");
                    for (int i = 0; i < 200 && p->songKeyAt (4) < 0; ++i) wait (50);
                    auto where = [&] { int b = 1; while (b < 200 && same (p->songKeyAt (b), p->songKeyAt (0))) ++b; return b; };
                    int src = 0; (void) p->usedKey (&src);
                    std::printf ("voicetune: the loop is in %s, from beat %d in %s\n", VoiceTunePlugin::keyName (p->songKeyAt (0)).toRawUTF8(), where(), VoiceTunePlugin::keyName (p->songKeyAt (40)).toRawUTF8());
                    expect (src == 1 && same (p->songKeyAt (0), 0) && same (p->songKeyAt (40), 3) && where() == 32 && p->changes() == 1, "voicetune: the loop's keys, and the change on its beat");
                    if (auto to = SystemStats::getEnvironmentVariable ("D4WN_VOICESHOT", {}); to.isNotEmpty())   /* a picture of the panel with the song's key */
                    {
                        openPluginWindow (*p); wait (300); voiceClick (v, "POP"); voiceClick (v, "TRIO"); wait (100);
                        {   /* somebody sings a line */
                            auto& en = p->engine; en.prepare (sr, false); auto& q = en.set; q.retune = 0.45f; q.key = 0; q.scale = voice::MAJOR; q.steps[0] = 2; q.steps[1] = -3; q.steps[2] = q.steps[3] = voice::OFF;
                            const float line[] = { 64, 64, 67, 69, 72, 69, 67, 64 }; double ph = 0; float note = 63.6f; AudioBuffer<float> x (2, 441);
                            for (int bl = 0; bl < 700; ++bl)
                            {
                                const double at = bl * 0.01; const float want = line[jlimit (0, 7, (int) (at / 0.88))] + 0.35f * (float) std::sin (at * 1.9);
                                for (int i = 0; i < 441; ++i) { note += (want - note) * 0.0006f; const double hz = 440.0 * std::pow (2.0, (note + 0.35 * std::sin (MathConstants<double>::twoPi * 5.4 * (at + i / sr)) - 69) / 12.0); ph += MathConstants<double>::twoPi * hz / sr;
                                    float y = 0; for (int h = 1; h < 14; ++h) y += 0.12f / (float) h * (float) std::sin (ph * h); x.setSample (0, i, y); x.setSample (1, i, y); }
                                en.process (x.getWritePointer (0), x.getWritePointer (1), 441);
                            }
                        }
                        wait (900);
                        const auto img = v.createComponentSnapshot (v.getLocalBounds(), true, 1.0f); FileOutputStream os { File (to) }; if (os.openedOk()) { os.setPosition (0); os.truncate(); PNGImageFormat().writeImageToStream (img, os); }
                    }
                    auto* clip = dynamic_cast<te::AudioClipBase*> (beat->getClips().getFirst());
                    expect (clip != nullptr, "voicetune: the loop's clip");
                    /* begun in its middle and moved: two bars of C, then the other key */
                    clip->setStart (te::TimePosition::fromSeconds (4.0), false, true); clip->setOffset (te::TimeDuration::fromSeconds (12.0)); se.feedVoices();
                    std::printf ("voicetune: cut and moved, it changes at beat %d\n", where());
                    expect (where() == 16 && same (p->songKeyAt (9), 0) && same (p->songKeyAt (20), 3), "voicetune: a clip that is cut and moved");
                    /* faster: what the file sounds like then is what D4WN thinks it is */
                    clip->setOffset ({}); clip->setStart (te::TimePosition(), false, true); clip->setSpeedRatio (1.5); se.feedVoices(); wait (300);
                    auto rp = se.renderParamsFor (out, false, beat); std::atomic<bool> done { false };
                    { te::Edit::ScopedRenderStatus rs (*se.edit, true); auto h = te::EditRenderer::render (rp, [&done] (tl::expected<File, std::string>) { done = true; }); for (int i = 0; i < 400 && ! done; ++i) wait (50); }
                    int heard = -1; { std::unique_ptr<AudioFormatReader> q (fm.createReaderFor (out)); if (q != nullptr) { AudioBuffer<float> z (2, (int) jmin (q->lengthInSamples, (int64) (q->sampleRate * 10))); q->read (&z, 0, z.getNumSamples(), 0, true, true); auto ear = std::make_unique<voice::KeyEar>(); ear->prepare (q->sampleRate); ear->process (z.getReadPointer (0), z.getReadPointer (1), z.getNumSamples()); heard = ear->key; } }
                    std::printf ("voicetune: at speed 1.5 it sounds like %s, D4WN says %s, change at beat %d\n", VoiceTunePlugin::keyName (heard).toRawUTF8(), VoiceTunePlugin::keyName (p->songKeyAt (4)).toRawUTF8(), where());
                    expect (heard >= 0 && same (heard, p->songKeyAt (4)) && std::abs (where() - 21) <= 1, "voicetune: a clip at another speed");
                    beat->setMute (true); se.feedVoices(); expect (p->songKeyAt (4) < 0, "voicetune: a muted track says nothing");
                    /* HEARS: a guide track of its own, muted or not; undone; gone with the track */
                    expect (p->canHear().contains (beat) && ! p->canHear().contains (sings), "voicetune: HEARS offers the other tracks");
                    p->setHears (beat); expect (p->hearsTrack() == beat && same (p->songKeyAt (4), heard), "voicetune: HEARS a muted guide track");
                    beat->setMute (false);
                    auto* bass = se.addAudioTrack(); bass->setName ("BASS");
                    if (auto mc = bass->insertMIDIClip ("b", { te::TimePosition(), te::TimePosition::fromSeconds (16.0) }, nullptr)) for (int i = 0; i < 32; ++i) { static const int n[8] = { 52, 54, 56, 57, 59, 61, 63, 64 }; mc->getSequence().addNote (n[i % 8], te::BeatPosition::fromBeats (i), te::BeatDuration::fromBeats (1), 100, 0, nullptr); }
                    p->setHears (bass); int fromB = 0; const int kb = p->usedKey (&fromB);
                    std::printf ("voicetune: HEARS BASS: %s\n", VoiceTunePlugin::keyName (kb).toRawUTF8());
                    expect (fromB == 1 && same (p->songKeyAt (6), 4), "voicetune: HEARS one track, E major, whatever the others play");
                    p->setHears (nullptr); expect (p->hearsTrack() == nullptr && ! same (p->songKeyAt (6), 4), "voicetune: HEARS the whole song again");
                    p->setHears (bass);
                    if (auto to = SystemStats::getEnvironmentVariable ("D4WN_HEARSHOT", {}); to.isNotEmpty())
                    { openPluginWindow (*p); wait (900); const auto img = v.createComponentSnapshot (v.getLocalBounds(), true, 1.0f); File f (to); f.deleteFile(); FileOutputStream os (f); PNGImageFormat().writeImageToStream (img, os); }
                    const File kept = wav.getSiblingFile ("d4wn-hears.d4wn"); kept.deleteFile(); se.saveTo (kept); wait (100);
                    expect (se.load (kept), "voicetune: opened with HEARS"); wait (300); p = find();
                    expect (p != nullptr && p->hearsTrack() != nullptr && p->hearsTrack()->getName() == "BASS" && same (p->songKeyAt (6), 4), "voicetune: HEARS is in the song");
                    if (p != nullptr && p->hearsTrack() != nullptr) { se.edit->deleteTrack (p->hearsTrack()); wait (100); se.feedVoices(); expect (p->hearsTrack() == nullptr && p->songKeyAt (4) >= 0, "voicetune: the track is gone, the song speaks again"); }
                    kept.deleteFile();
                    loop.deleteFile(); out.deleteFile();
                }
                /* the VST3 of the same name is installed too: the list shows STIMMBRUCH once, the one that is built in */
                {
                    auto& kl = se.engine.getPluginManager().knownPluginList;
                    PluginDescription x; x.name = "STIMMBRUCH"; x.manufacturerName = "swtdr34mz"; x.pluginFormatName = "VST3"; x.fileOrIdentifier = "/fake/STIMMBRUCH.vst3"; x.uniqueId = x.deprecatedUid = 77; x.isInstrument = false;
                    kl.addType (x);
                    int n = 0; bool own = false; for (auto& q : se.swtdEffects()) if (q.name == "STIMMBRUCH") { ++n; own = Session::isVoiceTune (q); }
                    kl.removeType (x);
                    expect (n == 1 && own, "voicetune: listed once, the built-in one");
                }
                std::printf ("voicetune: ok\n");
            }
            if (args.contains ("dropfx"))   /* an effect from the shelf on the right, dropped on the list in the inspector and on a mixer channel; the list itself */
            {
                const ScopeGuard opens { [was = openNewInstrument()] { openNewInstrument() = was; } }; openNewInstrument() = false;      /* (that a new one opens is tested in hands; here the mixer stays) */
                auto& se = v.session;
                auto wait = [] (int ms) { MessageManager::getInstance()->runDispatchLoopUntil (ms); };
                v.setView (1); wait (300);
                std::function<Component* (Component&, const std::function<bool (Component&)>&)> seek = [&seek] (Component& c, const std::function<bool (Component&)>& f) -> Component* {
                    if (f (c)) return &c;
                    for (auto* x : c.getChildren()) if (auto* r = seek (*x, f)) return r;
                    return nullptr; };
                auto* t = se.addAudioTrack(); se.selectTrack (t); wait (400);
                /* (no window on a desktop here: looked up by hand) */
                auto up = [&v] (Component& c) { for (auto* q = &c; q != &v; q = q->getParentComponent()) if (q == nullptr || ! q->isVisible()) return false; return true; };
                std::function<Component* (Component&, Point<int>)> under = [&under, &v] (Component& c, Point<int> q) -> Component* {
                    if ((&c != &v && ! c.isVisible()) || ! c.getLocalBounds().contains (q)) return nullptr;
                    for (int i = c.getNumChildComponents(); --i >= 0;) if (auto* r = under (*c.getChildComponent (i), c.getChildComponent (i)->getLocalPoint (&c, q))) return r;
                    bool own = false, kids = false; c.getInterceptsMouseClicks (own, kids);
                    return own ? &c : nullptr; };
                auto* list = dynamic_cast<DeviceList*> (seek (v, [] (Component& c) { return dynamic_cast<DeviceList*> (&c) != nullptr; }));
                expect (list != nullptr && up (*list), "dropfx: the list is there");
                auto gap = [&list] (int i) { return Point<int> (60, list->gapY (i) + 4); };
                /* the same way the mouse finds it: from the whole window, the deepest target under that spot */
                auto drop = [&] (Component& on, Point<int> at) {
                    const auto q = v.getLocalPoint (&on, at);
                    for (auto* c = under (v, q); c != nullptr; c = c->getParentComponent())
                        if (auto* z = dynamic_cast<DragAndDropTarget*> (c))
                        {
                            DragAndDropTarget::SourceDetails d ("fx:" + Session::voiceTuneDesc().createIdentifierString(), &v, c->getLocalPoint (&v, q));
                            if (! z->isInterestedInDragSource (d)) continue;
                            z->itemDragEnter (d); z->itemDragMove (d); wait (30);
                            z->itemDropped (d); wait (400);
                            return true;
                        }
                    return false; };
                auto fx = [&se] (te::AudioTrack& k) { Array<te::Plugin*> o; for (auto* q : k.pluginList.getPlugins()) if (dynamic_cast<VoiceTunePlugin*> (q) != nullptr) o.add (q); return o; };
                expect (list->numRows() == 0 && drop (*list, gap (0)) && fx (*t).size() == 1 && list->numRows() == 1, "dropfx: onto the empty list");
                auto* first = fx (*t)[0];
                expect (drop (*list, gap (0)) && fx (*t).size() == 2 && fx (*t)[1] == first, "dropfx: in front of the first one");
                expect (drop (*list, gap (2)) && fx (*t).size() == 3 && fx (*t)[1] == first, "dropfx: at the end");
                /* a hand on the rows: open, its knobs, on / off, another place, by mouse */
                auto hand = [&] (Point<int> from, Point<int> to) {
                    auto src = Desktop::getInstance().getMainMouseSource(); const auto at = Time::getCurrentTime();
                    auto ev = [&] (Point<int> q, bool moved) { return MouseEvent (src, q.toFloat(), ModifierKeys (ModifierKeys::leftButtonModifier), 0, 0, 0, 0, 0, list, list, at, from.toFloat(), at, 1, moved); };
                    list->mouseDown (ev (from, false)); if (from != to) list->mouseDrag (ev (to, true)); list->mouseUp (ev (to, from != to)); wait (300); };
                expect (list->shownKnobs() == 0, "list: folded in");
                hand (list->rowPoint (1), list->rowPoint (1));
                expect (list->openNow() == first && list->shownKnobs() == 4, "list: a click opens it below, with four knobs here");
                hand (list->rowPoint (1), list->rowPoint (1));
                expect (list->openNow() == first && list->shownKnobs() == 0, "list: once more folds the knobs in");
                hand (list->rowPoint (1).withX (14), list->rowPoint (1).withX (14));
                expect (! first->isEnabled(), "list: the dot switches it off");
                hand (list->rowPoint (1).withX (14), list->rowPoint (1).withX (14));
                expect (first->isEnabled(), "list: and on");
                hand (list->rowPoint (1), Point<int> (60, 1));
                expect (fx (*t)[0] == first && fx (*t).size() == 3 && list->rowPlugin (0) == first, "list: dragged to the top");
                hand (list->rowPoint (0), Point<int> (60, list->gapY (3) + 10));
                expect (fx (*t)[2] == first && list->rowPlugin (2) == first, "list: dragged to the end");
                const auto firstId = first->itemID;
                se.stepBack(); wait (300);
                { String o; for (auto* p : fx (*t)) o << (p->itemID == firstId ? "1" : "."); expect (o == "1..", ("list: undo gives " + o).toRawUTF8()); }
                for (int i = 0; i < 20; ++i) drop (*list, gap (0));
                expect (fx (*t).size() == 23 && list->getParentComponent()->getHeight() < list->getHeight(), ("list: many of them scroll: " + String (fx (*t).size()) + " effects, " + String (list->getParentComponent()->getHeight()) + " of " + String (list->getHeight())).toRawUTF8());
                v.lowerTab (TrackView::mixT); wait (200);
                /* behind an instrument, never in front of it, whatever tab is open above */
                te::AudioTrack* syn = nullptr; for (auto* k : se.tracks()) if (se.isInstrumentTrack (*k) && k != se.beatTrack()) syn = k;
                expect (syn != nullptr, "dropfx: a synth track");
                se.selectTrack (syn); wait (400);
                expect (list->numFx() == 0 && list->numRows() == 1 && drop (*list, Point<int> (60, 1)) && fx (*syn).size() == 1 && syn->pluginList.indexOf (fx (*syn)[0]) > 0, "dropfx: behind the instrument");
                se.stepBack(); wait (200);
                expect (fx (*syn).isEmpty(), "dropfx: undo");
                se.stepBack (true); wait (200);
                expect (fx (*syn).size() == 1, "dropfx: redo");
                /* a mixer channel in the lower zone */
                for (int i = 0; i < 3; ++i) wait (100);
                auto* ch = seek (v, [&up, &v] (Component& c) { return (&c == &v || up (c)) && dynamic_cast<DragAndDropTarget*> (&c) != nullptr && dynamic_cast<Arrange*> (&c) == nullptr && dynamic_cast<Inspector*> (&c) == nullptr && dynamic_cast<TopBar*> (&c) == nullptr
                                                               && dynamic_cast<DragAndDropTarget*> (&c)->isInterestedInDragSource ({ "fx:x", &c, {} }); });
                int all = 0; for (auto* k : se.tracks()) all += fx (*k).size();
                expect (ch != nullptr && drop (*ch, ch->getLocalBounds().getCentre()), "dropfx: a mixer channel takes it");
                int now = 0; for (auto* k : se.tracks()) now += fx (*k).size();
                expect (now == all + 1, "dropfx: on that channel");
                std::printf ("dropfx: ok\n");
                if (args.contains ("dropfxshot")) { list->dragOver (gap (0)); }
            }
            if (args.contains ("listshot"))   /* the inspector's list with a few effects; listfx: the second one open */
            {
                auto& se = v.session;
                auto wait = [] (int ms) { MessageManager::getInstance()->runDispatchLoopUntil (ms); };
                v.setView (1);
                te::AudioTrack* syn = nullptr; for (auto* k : se.tracks()) if (se.isInstrumentTrack (*k) && k != se.beatTrack()) syn = k;
                if (syn != nullptr)
                {
                    se.selectTrack (syn); se.selectClip (nullptr);
                    for (int i = 0; i < 2; ++i) se.addEffect (*syn, Session::voiceTuneDesc());
                    for (auto& d : se.swtdEffects()) if (! Session::isVoiceTune (d)) se.addEffect (*syn, d);
                    wait (500);
                    te::Plugin* open = nullptr; int n = 0;
                    for (auto* p : syn->pluginList.getPlugins()) { if (args.contains ("listfx") ? dynamic_cast<VoiceTunePlugin*> (p) != nullptr && ++n == 2 : p->isSynth()) open = p; }
                    if (open != nullptr) openPluginWindow (*open);
                    wait (900);
                    if (args.contains ("listduck")) { se.duckTo (*syn, PumpPlugin::kick); wait (900); }
                    if (args.contains ("listclip")) { if (syn->getClips().size() > 0) se.selectClip (dynamic_cast<te::MidiClip*> (syn->getClips()[0])); wait (900); }
                    if (args.contains ("listtip")) wait (21500);   /* the tip has had its time */
                }
            }
            if (args.contains ("plocks"))   /* K1T: a step's own knobs - set, kept, copied, undone, saved, freed */
            {
                bool kitTest (Component&, const String&, int, float); float kitTestValue (Component&, int);
                auto& se = v.session;
                auto wait = [] (int ms) { MessageManager::getInstance()->runDispatchLoopUntil (ms); };
                v.setView (1);
                auto* k = se.ensureKit();
                se.beatLane = 0;
                if (k != nullptr) openPluginWindow (*k);
                wait (400);
                expect (kitTest (v, "machine", kit::M_AKICK, 0), "plocks: the panel is open");
                const int note = se.laneNote (0);
                expect ((int) k->flag (note, "machine", 0) == kit::M_AKICK && std::abs (k->knob (note, kit::MCOLOR) - 0.45f) < 0.01f, "plocks: an analog machine starts from its own settings");
                kitTest (v, "right", 6, 0); kitTest (v, "turn", kit::MPITCH, 0.8f);
                expect (se.stepClip()->getPattern (0).getNote (0, 6), "plocks: a step with its own sound plays");
                expect (std::abs (kitTestValue (v, kit::MPITCH) - 0.8f) < 0.001f && std::abs (k->knob (note, kit::MPITCH) - 0.42f) < 0.01f, "plocks: the lane's own knob stays");
                expect (se.kitLocks (0, 6).size() == 1 && se.kitLocks (0, 5).empty() && se.kitLockSteps (0).size() == 1, "plocks: it stands on that step only");
                Thread::sleep (450);
                kitTest (v, "turn", kit::MDECAY, 0.1f);
                expect (se.kitLocks (0, 6).size() == 2, "plocks: a second knob");
                se.stepBack(); wait (150);
                expect (se.kitLocks (0, 6).size() == 1, "plocks: undo takes the last one back");
                se.stepBack (true); wait (150);
                expect (se.kitLocks (0, 6).size() == 2, "plocks: redo");
                se.duplicateLane (0); wait (150);
                expect (se.kitLocks (1, 6).size() == 2, "plocks: a copied lane keeps them");
                kitTest (v, "free", kit::MPITCH, 0);
                expect (se.kitLocks (0, 6).size() == 1 && se.kitLocks (1, 6).size() == 2, "plocks: one knob freed");
                kitTest (v, "right", 6, 0);
                kitTest (v, "turn", kit::MPITCH, 0.3f);
                expect (std::abs (k->knob (note, kit::MPITCH) - 0.3f) < 0.001f && se.kitLocks (0, 6).size() == 1, "plocks: no step chosen: the knob is the lane's");
                se.stepClip()->getPattern (0).setNumNotes (128);
                wait (100);
                se.setKitLock (0, 100, kit::GAIN, 0.2f);
                const File song = File::getSpecialLocation (File::tempDirectory).getChildFile ("d4wn-plocks.d4wn");
                song.deleteFile();
                se.saveTo (song); wait (200); expect (song.existsAsFile(), "plocks: saved");
                expect (se.load (song), "plocks: opened again");
                wait (300);
                expect (se.kitLocks (0, 6).size() == 1 && std::abs (se.kitLocks (0, 100)[kit::GAIN] - 0.2f) < 0.001f && se.kitLocks (1, 6).size() == 2, "plocks: they are in the song");
                song.deleteFile();
                std::printf ("plocks: ok\n");
            }
            if (args.contains ("assistlive"))   /* with a sound card: the drums and the synth really play while ASSIST listens */
            {
                auto& se = v.session;
                auto wait = [] (int ms) { MessageManager::getInstance()->runDispatchLoopUntil (ms); };
                v.setView (1);
                se.edit->getTransport().looping = true;
                wait (4000);                       /* the sound card is looked at once more shortly after the start */
                se.togglePlay(); wait (500);
                int n = 0;
                for (auto* t : se.tracks())
                {
                    if (++n > 2) break;
                    v.openAssist (*t); wait (200);
                    v.assistCard().press ("LISTEN");
                    int ms = 0;
                    while (se.assist->state() != Assistant::State::idle && ms < 40000) { wait (100); ms += 100; if (ms % 2000 == 0) std::printf ("assistlive: %.1f s playing %d heard %.1f state %d pos %.1f\n", ms / 1000.0, (int) se.edit->getTransport().isPlaying(), (double) se.assist->seconds(), (int) se.assist->state(), se.edit->getTransport().getPosition().inSeconds()); if (ms == 5000) { auto img = v.createComponentSnapshot (v.getLocalBounds(), true, 1.0f); PNGImageFormat png; File ("/tmp/live" + String (n) + ".png").deleteFile(); FileOutputStream os { File ("/tmp/live" + String (n) + ".png") }; png.writeImageToStream (img, os); } }
                    const auto r = Assistant::resultOf (*t);
                    std::printf ("assistlive: %s after %.1f s: heard %d kind %s | %s | %s | %s | eq on %d\n", t->getName().toRawUTF8(), ms / 1000.0, r.heard, assist::kindName (r.kind),
                                 assist::eqWords (r).c_str(), assist::compWords (r).c_str(), assist::gateWords (r).c_str(), se.eqOf (t)->isEnabled());
                    expect (r.heard && ms < 20000, "assistlive: it hears the playing channel");
                }
                v.setSize (1280, 720); wait (400);
                { auto img = v.createComponentSnapshot (v.getLocalBounds(), true, 1.0f); PNGImageFormat png; File ("/tmp/live3.png").deleteFile(); FileOutputStream os { File ("/tmp/live3.png") }; png.writeImageToStream (img, os); }
                se.edit->getTransport().stop (false, false);
            }
            if (args.contains ("routing"))   /* the inspector's ROUTING: a track into a group and back to the master */
            {
                auto& se = v.session;
                v.setView (1);
                auto* t = se.addTrack (nullptr);   /* earlier tests may have deleted tracks: a fresh one */
                se.selectTrack (t);
                MessageManager::getInstance()->runDispatchLoopUntil (300);
                expect (v.routingTest() == 0, "routing: OUT shows the group, then MASTER again");
                se.makeGroup ({ t }, "SYNTHS");
                se.selectTrack (t);
                MessageManager::getInstance()->runDispatchLoopUntil (400);
                auto img = v.createComponentSnapshot (v.getLocalBounds(), true, 1.0f);
                PNGImageFormat png;
                FileOutputStream os (File ("/tmp/routing.png"));
                if (os.openedOk()) { os.setPosition (0); os.truncate(); png.writeImageToStream (img, os); }
                std::printf ("routing: ok\n");
            }
            if (args.contains ("tempostress"))   /* the song plays, the tempo is dragged up and down, she keeps dancing */
            {
                auto& tr = v.session.edit->getTransport();
                tr.play (false);
                Hologram::shotPlaying = 1; Hologram::shotEnergy = 3; Hologram::shotInputMs = 0;
                for (int k = 0; k < 3000; ++k)
                {
                    Hologram::clockOverride = 100000.0 + k / 30.0;
                    v.session.setBpm (120.0 + 100.0 * std::sin (k * 0.05) + (k % 7 == 0 ? -80.0 : 0.0));
                    tr.setPosition (te::TimePosition::fromSeconds (std::fmod (k / 30.0, 8.0)));
                    MessageManager::getInstance()->runDispatchLoopUntil (1);
                    v.createComponentSnapshot (v.getLocalBounds().withWidth (300), true, 1.0f);
                }
                std::printf ("tempostress: ok\n");
            }
            if (args.contains ("holofilm"))   /* a film of the window: her day in D4WN, see the timeline below */
            {
                auto& se = v.session;
                auto& tr = se.edit->getTransport();
                File dir ("/tmp/hf"); dir.deleteRecursively(); dir.createDirectory();
                te::StepClip* sc = se.stepClip();
                ValueTree saved = sc != nullptr ? sc->state.createCopy() : ValueTree();
                const double bpm = se.edit->tempoSequence.getTempoAt (te::TimePosition()).getBpm();
                /* seconds: what happens */
                struct Cue { double at; int playing, energy; double input; bool beat; };
                const Cue cues[] = { { 0, 0, 0, 2000, false },      /* she stands, someone is working */
                                     { 6, 0, 0, 60000, false },     /* nobody clicks: an idle scene comes */
                                     { 20, 1, 0, 0, false },        /* play, no drums: she moves */
                                     { 36, 1, 1, 0, true },         /* a few drums: groove */
                                     { 52, 1, 3, 0, true },         /* a busy beat: she dances */
                                     { 76, 0, 3, 0, true },         /* stop: glitch, still */
                                     { 82, 0, 0, 0, true } };
                const double total = std::getenv ("HOLOFILM_SECS") ? atof (std::getenv ("HOLOFILM_SECS")) : 82.0;
                Hologram::shotInputMs = 0;
                double playFrom = 0; bool beatOn = true; int frames = 0;
                for (int k = 0; k < (int) (total * 30.0); ++k)
                {
                    const double t = k / 30.0;
                    const Cue* c = &cues[0];
                    for (auto& q : cues) if (t >= q.at) c = &q;
                    if (sc != nullptr && c->beat != beatOn)
                    {
                        if (! c->beat) for (int p = 0; p < 8; ++p) sc->getPattern (p).clear();
                        else sc->state.copyPropertiesAndChildrenFrom (saved, nullptr);
                        beatOn = c->beat;
                    }
                    if (c->playing && ! tr.isPlaying()) { tr.play (false); playFrom = t; }
                    if (! c->playing && tr.isPlaying()) tr.stop (false, false);
                    if (c->playing) tr.setPosition (te::TimePosition::fromSeconds (std::getenv ("HOLOFILM_LOOP") ? std::fmod (t - playFrom, 8.0) : t - playFrom));
                    Hologram::clockOverride = 100000.0 + t;
                    if (k == 6 * 30) Hologram::idleSoonOnce = true;
                    Hologram::shotPlaying = c->playing;
                    Hologram::shotEnergy = c->energy;
                    Hologram::shotInputMs = c->input > 0 ? c->input + (t - c->at) * 1000.0 : 0;
                    MessageManager::getInstance()->runDispatchLoopUntil (2);
                    auto img = v.createComponentSnapshot (v.getLocalBounds(), true, 1.0f);
                    JPEGImageFormat jpg; jpg.setQuality (0.88f);
                    FileOutputStream os (dir.getChildFile (String (k).paddedLeft ('0', 5) + ".jpg"));
                    if (os.openedOk()) { jpg.writeImageToStream (img, os); ++frames; }
                }
                tr.stop (false, false);
                Hologram::shotPlaying = -1; Hologram::shotEnergy = -1; Hologram::shotInputMs = -1;
                std::printf ("holofilm: %d frames, %.0f BPM\n", frames, bpm);
            }
            if (args.contains ("setup"))   /* the SETUP window: every page in a picture, every switch there and back, the search */
            {
                auto wait = [] (int ms) { MessageManager::getInstance()->runDispatchLoopUntil (ms); };
                File ("/tmp/setup").createDirectory();
                auto picture = [&] (const String& name)
                {
                    auto& w = *v.setup();
                    auto img = v.createComponentSnapshot (v.getLocalBounds(), true, 1.0f);
                    { Graphics g (img); g.drawImageAt (w.createComponentSnapshot (w.getLocalBounds(), true, 1.0f), (v.getWidth() - w.getWidth()) / 2, (v.getHeight() - w.getHeight()) / 2); }
                    PNGImageFormat png;
                    FileOutputStream os (File ("/tmp/setup").getChildFile (name + ".png"));
                    if (os.openedOk()) { os.setPosition (0); os.truncate(); png.writeImageToStream (img, os); }
                };
                const char* names[] = { "1-audio", "2-recording", "3-plugins", "4-controllers", "5-songs", "6-look", "7-hologram" };
                v.openSetup();
                expect (v.setup() != nullptr, "setup: opens");
                {   /* with a controller that was taught: the row that takes it back is there, and nothing touches */
                    auto& sf = surface::Shared::get(); const bool was = sf.active.load(); const auto had = v.session.surfaceName; v.openSetup (setupui::controllers); wait (200); const int rows = v.setup()->rowsShown();
                    sf.active = true; v.session.surfaceName = "Some Box 8"; sf.transportMap[0] = 300; sf.transportMap[2] = 301; v.openSetup (setupui::audio); wait (150); v.openSetup (setupui::controllers); wait (250);
                    expect (v.setup()->rowsShown() >= rows + 3 && v.setup()->overlaps() == 0, "setup: FORGET WHAT YOU TAUGHT has its place"); picture ("4-controllers-taught");
                    v.session.forgetController (-1); sf.active = was; v.session.surfaceName = had;
                }
                for (int i = 0; i < setupui::numPages; ++i)
                {
                    v.openSetup (i);
                    wait (250);
                    expect (v.setup()->page() == i && v.setup()->rowsShown() > 0, "setup: the page is there");
                    expect (v.setup()->overlaps() == 0, "setup: nothing touches or is cut off");
                    picture (names[i]);
                    const bool before = setupui::restartPending();
                    expect (v.setup()->pressAll() >= 0, "setup: every switch goes there and back");
                    wait (100);
                    expect (setupui::restartPending() == before, "setup: nothing stays changed");
                }
                {   /* TIPS AT THE MOUSE: the balloon has the words of the line at the bottom, only while it is switched on */
                    struct Inner : Component {} inner;
                    struct Outer : Component, SettableTooltipClient {} outer;
                    outer.addAndMakeVisible (inner);
                    outer.setTooltip ("MERGE: the selected clips become one  |  Ctrl+J");
                    expect (MainView::tipOf (&inner) == outer.getTooltip() && MainView::tipOf (nullptr).isEmpty(), "tips: a part without words of its own says what its panel says");
                    const bool was = theme::tipsAtMouse();
                    theme::setTipsAtMouse (false);
                    expect (v.balloonFor (inner).isEmpty(), "tips: switched off, no balloon");
                    theme::setTipsAtMouse (true);
                    expect (theme::tipsAtMouse(), "tips: switched on");
                    theme::setTipsAtMouse (was);
                    D4wnLook look;
                    Image all (Image::RGB, 900, 420, true); Graphics g (all); g.fillAll (theme::BG);
                    int y = 10;
                    for (auto* t : { "MERGE: the selected clips become one clip (Ctrl+J)  |  Ctrl+Z brings them back", "Remove", "IDEA: type what you want or pick it - parts to start from, for the track you are on, free and offline (right-click: AGAIN)",
                                     "Click a step: on/off  |  drag across: paint  |  right-click: clear  |  click a name: listen, right-click it: load a sample" })
                    {
                        const Rectangle<int> screen (0, 0, 1000, 700);
                        for (auto m : { Point<int> (5, 5), Point<int> (995, 5), Point<int> (5, 695), Point<int> (995, 695), Point<int> (500, 350) })
                        {
                            const auto b = look.getTooltipBounds (t, m, screen);
                            expect (screen.contains (b) && ! b.contains (m), "tips: the balloon is on the screen and never under the mouse");
                        }
                        const auto b = look.getTooltipBounds (t, { 500, 350 }, screen);
                        Image one (Image::RGB, b.getWidth(), b.getHeight(), true); { Graphics o (one); look.drawTooltip (o, t, b.getWidth(), b.getHeight()); }
                        g.drawImageAt (one, 10, y); y += b.getHeight() + 12;
                    }
                    PNGImageFormat png; FileOutputStream os (File ("/tmp/setup/tips.png"));
                    if (os.openedOk()) { os.setPosition (0); os.truncate(); png.writeImageToStream (all, os); }
                }
                v.setup()->find ("buffer");
                wait (100);
                if (auto* d = v.session.engine.getDeviceManager().deviceManager.getCurrentAudioDevice())   /* the buffer really changes, and back */
                {
                    const int was = d->getCurrentBufferSizeSamples();
                    const int row = v.setup()->pressOther ("Buffer");
                    wait (300);
                    d = v.session.engine.getDeviceManager().deviceManager.getCurrentAudioDevice();
                    expect (row >= 0 && d != nullptr && d->getCurrentBufferSizeSamples() != was, "setup: the buffer changes");
                    v.setup()->pressRow ("Buffer", row);
                    wait (300);
                    d = v.session.engine.getDeviceManager().deviceManager.getCurrentAudioDevice();
                    expect (d != nullptr && d->getCurrentBufferSizeSamples() == was, "setup: and back");
                }
                expect (v.setup()->rowsShown() >= 1 && v.setup()->rowsShown() < 8, "setup: the search finds it");
                expect (v.setup()->overlaps() == 0, "setup: the search page is tidy");
                picture ("8-search");
                v.setup()->find ("xyzzy");
                wait (50);
                expect (v.setup()->rowsShown() == 0, "setup: nothing found is said");
                theme::setGraphite (! theme::graphite());
                expect (setupui::restartPending(), "setup: a restart is asked for");
                theme::setGraphite (theme::graphite());
                expect (! setupui::restartPending(), "setup: and not any more");
                v.setup()->show (0);
                v.setup()->keyPressed (KeyPress (KeyPress::escapeKey));
                wait (150);
                expect (v.setup() == nullptr, "setup: Esc closes it");
                expect (Hologram::clipCount() > 0, "hologram: her dance clips are there");
                std::printf ("setup: ok\n");
            }
            if (args.contains ("synthtip"))   /* D4WN knows which SWTD synth is for what */
            {
                Hologram h (v.session);
                auto* t = v.session.addTrack (nullptr);
                t->setName ("Bass");
                expect (h.synthTip (t->itemID.toString(), "bass"), "synth tip: something for a bass");
                const auto said = h.saying();
                expect (said.contains ("Want it on this track?") || said.contains ("P0RT4L"), "synth tip: LOAD IT or P0RT4L");
                expect (! said.contains ("HERZRASEN"), "synth tip: no drum machine for a bass");
                expect (h.synthTip ({}, "drums") && ! h.saying().contains ("KONSEQUENT"), "synth tip: drums get a drum machine");
                std::printf ("synthtip: %s\n", said.toRawUTF8());
            }
            if (args.contains ("tour"))   /* the tour, step by step: every spot found, a picture of each in /tmp/tour */
            {
                File ("/tmp/tour").createDirectory();
                v.startTour (SystemStats::getEnvironmentVariable ("D4WN_TOUR_FROM", "0").getIntValue());   /* one step on its own */
                auto* t = v.tourComp();
                int spots = 0, steps = 0;
                for (int guard = 0; t->running() && guard < 40; ++guard)
                {
                    MessageManager::getInstance()->runDispatchLoopUntil (SystemStats::getEnvironmentVariable ("D4WN_TOUR_WAIT", "650").getIntValue());
                    if (! t->running()) break;
                    const int i = t->step();
                    ++steps;
                    expect (t->buttonsWork(), "tour: its buttons get their clicks");
                    if (! t->spot().isEmpty()) { ++spots; expect (v.getLocalBounds().contains (t->spot()), "tour: the spot lies inside the window"); }
                    auto img = v.createComponentSnapshot (v.getLocalBounds(), true, 1.0f);
                    PNGImageFormat png;
                    FileOutputStream os (File ("/tmp/tour").getChildFile ("step" + String (i).paddedLeft ('0', 2) + ".png"));
                    if (os.openedOk()) { os.setPosition (0); os.truncate(); png.writeImageToStream (img, os); }
                    std::printf ("tour %d: %s | %s\n", i, t->spot().toString().toRawUTF8(), t->saying().substring (0, 50).toRawUTF8());
                    t->next();
                }
                expect (! t->running(), "tour: it ends");
                {   /* A + and A - in the tour */
                    const bool had = uiSizeFile().existsAsFile(); const auto old = uiSizeFile().loadFileAsString(); const float was = Desktop::getInstance().getGlobalScaleFactor();
                    v.startTour (3);
                    t->changeSize (1); MessageManager::getInstance()->runDispatchLoopUntil (200);
                    const float up = Desktop::getInstance().getGlobalScaleFactor(); const int saved = uiSize();
                    t->changeSize (-1); MessageManager::getInstance()->runDispatchLoopUntil (200);
                    const float back = Desktop::getInstance().getGlobalScaleFactor();
                    std::printf ("tour: size %.2f -> %.2f (kept %d) -> %.2f\n", was, up, saved, back);
                    expect (up > was && saved == roundToInt (up * 100.0f) && std::abs (back - was) < 0.01f && t->running(), "tour: A + and A - change the size and the tour goes on");
                    t->finish (false);
                    if (had) uiSizeFile().replaceWithText (old); else uiSizeFile().deleteFile();
                }
                expect (steps >= 12 && spots >= 9, "tour: the steps light up their spots");
                std::printf ("tour: %d steps, %d spots\n", steps, spots);
            }
            if (args.contains ("holoposes"))   /* the newest seven clips at three moments: /tmp/holo/poses.png */
            {
                Image all (Image::RGB, 21 * 250, 640, true); Graphics ga (all);
                for (int c = 0; c < 7; ++c) for (int k = 0; k < 3; ++k)
                {
                    Hologram h (v.session); h.setBounds (0, 0, 250, 640); h.setVisible (true);
                    Hologram::shotClip = Hologram::clipCount() - 7 + c; Hologram::shotPos = 0.02 + 0.35 * k;
                    ga.drawImageAt (h.createComponentSnapshot (h.getLocalBounds(), true, 1.0f), (c * 3 + k) * 250, 0);
                }
                Hologram::shotClip = -1;
                File ("/tmp/holo").createDirectory(); const File pf ("/tmp/holo/poses.png"); pf.deleteFile();
                FileOutputStream fo (pf); PNGImageFormat().writeImageToStream (all, fo);
            }
            if (args.contains ("holostand"))   /* standing she has the light of her clips: no flash when the music stops (/tmp/holo/stand.png) */
            {
                Image all (Image::RGB, 500, 640, true); Graphics ga (all); double light[2] = {}; std::vector<double> each[2];
                for (int k = 0; k < 2; ++k)
                {
                    Hologram::clockOverride = 999.0; Hologram h (v.session); h.setBounds (0, 0, 250, 640); h.setVisible (true);
                    for (int f = 0; f < 60; ++f)
                    {
                        h.sameChance();
                        Hologram::clockOverride = 1000.0 + f * 0.7;
                        Hologram::shotClip = k == 0 ? -2 : 0; Hologram::shotPos = 0.0;      /* (left to herself she starts to move some time, by chance: another picture, another light) */
                        auto im = h.createComponentSnapshot (h.getLocalBounds(), true, 1.0f);
                        Image::BitmapData d (im, Image::BitmapData::readOnly);
                        for (int y = 40; y < 460; y += 2) for (int x = 0; x < 250; x += 2) light[k] += d.getPixelColour (x, y).getBrightness();
                        each[k].push_back (light[k]); light[k] = 0;
                        if (f == 20) ga.drawImageAt (im, k * 250, 0);
                    }
                }
                Hologram::shotClip = -1; Hologram::clockOverride = -1.0;
                /* the picture in the middle: her light flickers by chance, and a few bright moments moved the sum (0.99 to 1.07) */
                for (int k = 0; k < 2; ++k) { std::nth_element (each[k].begin(), each[k].begin() + 30, each[k].end()); light[k] = each[k][30]; }
                const double r = light[0] / jmax (1.0, light[1]);
                std::printf ("holostand: standing against dancing %.3f\n", r);
                expect (Hologram::clipCount() == 0 || std::abs (r - 1.0) < 0.06, "D4WN: standing she is as bright as in her clips");
                File ("/tmp/holo").createDirectory(); const File pf ("/tmp/holo/stand.png"); pf.deleteFile(); FileOutputStream fo (pf); if (fo.openedOk()) PNGImageFormat().writeImageToStream (all, fo);
            }
            if (args.contains ("holoanim"))   /* frames of the hologram for a preview video: /tmp/holo/frames */
            {
                File dir ("/tmp/holo/frames"); dir.deleteRecursively(); dir.createDirectory();
                Hologram h (v.session);
                h.setBounds (0, 0, 300, 760);
                h.setVisible (true);
                for (int f = 0; f < 24 * 10; ++f)
                {
                    Hologram::clockOverride = 1000.0 + f / 24.0;
                    if (f == 24) h.say ("Those drums slap. Loop it once more - I want to hear that fill again.");
                    auto img = h.createComponentSnapshot (h.getLocalBounds(), true, 2.0f);
                    Image out (Image::RGB, img.getWidth(), img.getHeight(), true);
                    { Graphics g2 (out); g2.fillAll (theme::dark (0xff0d0f12)); g2.drawImageAt (img, 0, 0); }
                    FileOutputStream fo (dir.getChildFile (String::formatted ("f%04d.png", f))); PNGImageFormat().writeImageToStream (out, fo);
                }
                Hologram::clockOverride = -1.0;
            }
            if (args.contains ("flow"))
            {
                v.session.storeSceneMix (0); v.session.storeSceneMix (1);
                v.session.setSceneFlow (0, { 4, -1 }); v.session.setSceneFlow (1, { 8, 0 }); v.session.setSceneFlow (2, { 2, -2 });
                if (auto* pf = v.session.perform()) pf->uiHeld[1] = true;
            }
            if (args.contains ("chordbar")) { v.session.setChordMode (true); chordmode::Shared::get().current = 2; v.showChords(); }
            if (args.contains ("vca"))
            {
                const int id = v.session.addVca();
                for (auto* t : v.session.tracks()) v.session.assignVca (*t, id);
                v.session.setVcaDb (id, -6.0f);
                std::printf ("vca: %d members, %d hidden in inserts\n", v.session.vcaMembers (id), (int) Session::isHiddenPlugin (*v.session.tracks()[0]->pluginList.getPlugins().getLast()));
            }
            if (args.contains ("chords"))
            {
                Array<Session::Chord> cs;
                for (auto c : { Session::Chord { 0, 4, 9, 1 }, Session::Chord { 4, 4, 5, 0 }, Session::Chord { 8, 4, 0, 0 }, Session::Chord { 12, 4, 7, 0 } }) cs.add (c);
                v.session.setChords (cs);
                if (auto* synth = v.session.tracks()[1])
                {
                    v.session.selectOnly (synth->getClips()[0]);
                    v.session.fitClipsToChords();
                    v.session.selectTrack (synth);
                    v.session.chordClip (*synth);
                    if (auto* c = dynamic_cast<te::MidiClip*> (synth->getClips().getLast()))
                    {
                        String notes;
                        for (auto* n : c->getSequence().getNotes()) notes << n->getNoteNumber() << " ";
                        std::printf ("chords: %s | clip at %.1f: %s\n", (Session::chordName (cs[0]) + " " + Session::chordName (cs[1]) + " " + Session::chordName (cs[2]) + " " + Session::chordName (cs[3])).toRawUTF8(),
                                     c->getEditTimeRange().getStart().inSeconds(), notes.toRawUTF8());
                    }
                }
            }
            if (args.contains ("arranger"))
            {
                v.session.addSection (0, 16); v.session.addSection (16, 16); v.session.addSection (32, 32);
                if (auto secs = v.session.sections(); secs.size() == 3)
                {
                    v.session.duplicateSection (*secs[1]);
                    v.session.moveSection (*v.session.sections()[0], true);
                    Logger::writeToLog ("arranger: " + String (v.session.sections().size()) + " sections");
                    for (auto* c : v.session.sections()) Logger::writeToLog ("  " + c->getName() + " @" + String (c->getPosition().getStart().inSeconds(), 2));
                }
            }
            if (args.contains ("sends"))
                if (auto* synth = v.session.tracks()[1]) { v.session.setSendLevel (*synth, 0, 0.7f); v.session.setSendLevel (*synth, 1, 0.5f); if (auto* b = v.session.beatTrack()) v.session.setSidechain (*synth, b); }
            /* self-test: a song goes to another computer. D4WN_MOVE=make:<song> with D4WN_MOVER=<vst3> turns the plugin's knobs, saves a preset-like
               state and the song; D4WN_MOVE=open:<song> (another home, the plugin elsewhere) opens it and compares every knob */
            if (const auto mv = SystemStats::getEnvironmentVariable ("D4WN_MOVE", {}); mv.isNotEmpty())
            {
                auto& se = v.session;
                auto wait = [] (int ms) { MessageManager::getInstance()->runDispatchLoopUntil (ms); };
                const File vst (SystemStats::getEnvironmentVariable ("D4WN_MOVER", {})), song (mv.fromFirstOccurrenceOf (":", false, false)), list = song.withFileExtension ("knobs");
                auto& pm = engine->getPluginManager();
                OwnedArray<PluginDescription> found;
                for (auto* f : pm.pluginFormatManager.getFormats()) if (f->getName() == "VST3") pm.knownPluginList.scanAndAddFile (vst.getFullPathName(), true, found, *f);
                auto instance = [] (Session& ss) -> AudioPluginInstance* { for (auto* t : ss.tracks()) for (auto* p : t->pluginList.getPlugins()) if (auto* e = dynamic_cast<te::ExternalPlugin*> (p)) if (auto* i = e->getAudioPluginInstance()) return i; return nullptr; };
                auto knobs = [&] (AudioPluginInstance& i) { StringArray l; for (auto* q : i.getParameters()) if (! q->getName (60).startsWith ("MIDI CC")) l.add (q->getName (60) + " \"" + q->getText (q->getValue(), 60) + "\" =" + String (q->getValue(), 5)); return l; };
                if (found.isEmpty()) std::printf ("move: nothing found in %s\n", vst.getFullPathName().toRawUTF8());
                else if (mv.startsWith ("load:"))   /* what N of this synth cost: resting, playing chords, resting again (D4WN_MOVE=load:6) */
                {
                    const int n = mv.fromFirstOccurrenceOf (":", false, false).getIntValue();
                    auto cpu = [] { return 1000.0 * (double) std::clock() / CLOCKS_PER_SEC; };
                    auto measure = [&] (const char* what, int ms) {
                        const double c0 = cpu(), t0 = Time::getMillisecondCounterHiRes(); wait (ms);
                        std::printf ("load: %-14s %5.1f %% of a core, audio %4.1f %%\n", what, 100.0 * (cpu() - c0) / (Time::getMillisecondCounterHiRes() - t0), 100.0 * engine->getDeviceManager().getCpuUsage()); std::fflush (stdout); };
                    for (auto* t : se.tracks()) t->setMute (true);
                    wait (1500); measure ("without", 5000);
                    for (int i = 0; i < n; ++i)
                    {
                        se.addTrack (found[0]); auto* t = se.tracks().getLast();
                        if (auto mc = t->insertMIDIClip (se.edit->tempoSequence.toTime (tracktion::BeatRange (te::BeatPosition(), te::BeatDuration::fromBeats (64))), nullptr))
                            for (int b = 0; b < 16; ++b) for (int k : { 48, 55, 60, 64 }) mc->getSequence().addNote (k + i % 3, te::BeatPosition::fromBeats (b * 4), te::BeatDuration::fromBeats (3.5), 100, 0, nullptr);
                    }
                    wait (3000); measure ("fresh, resting", 6000);
                    se.edit->getTransport().setPosition ({}); se.edit->getTransport().play (false); wait (3000); measure ("playing", 8000);
                    se.edit->getTransport().stop (false, false); wait (22000); measure ("resting again", 6000);
                }
                else if (mv.startsWith ("make:"))
                {
                    se.addTrack (found[0]); wait (1500);
                    if (auto* i = instance (se))
                    {
                        Random r (7);
                        std::printf ("move: %s, %d programs, now %d %s, %d knobs\n", found[0]->name.toRawUTF8(), i->getNumPrograms(), i->getCurrentProgram(), i->getProgramName (i->getCurrentProgram()).toRawUTF8(), i->getParameters().size());
                        if (const auto pr = SystemStats::getEnvironmentVariable ("D4WN_PROGRAM", {}); pr.isNotEmpty()) { i->setCurrentProgram (pr.getIntValue()); wait (400); }
                        if (args.contains ("turn")) for (auto* q : i->getParameters()) if (! q->getName (60).containsIgnoreCase ("program") && r.nextFloat() < 0.4f) q->setValueNotifyingHost (r.nextFloat());
                        wait (900);
                        se.saveTo (song); const bool ok = song.existsAsFile();
                        list.replaceWithText (knobs (*i).joinIntoString ("\n"));
                        std::printf ("move: saved %d\n", (int) ok);
                        /* and as a pack, with a recording and a K1T sample that only this computer has */
                        if (args.contains ("pack"))
                        {
                            const File wav = song.getSiblingFile ("only here.wav");
                            { WavAudioFormat w; std::unique_ptr<OutputStream> os (wav.createOutputStream()); AudioBuffer<float> b (1, 48000); for (int q = 0; q < 48000; ++q) b.setSample (0, q, 0.3f * std::sin ((float) q * 0.05f)); if (auto wr = std::unique_ptr<AudioFormatWriter> (w.createWriterFor (os.get(), 48000, 1, 16, {}, 0))) { os.release(); wr->writeFromAudioSampleBuffer (b, 0, 48000); } }
                            auto* at = se.addAudioTrack(); at->insertWaveClip ("only here", wav, { { te::TimePosition(), te::TimePosition::fromSeconds (1.0) }, {} }, false);
                            se.saveTo (song);
                            std::printf ("move: packed %d, %d KB\n", (int) se.packSong (song.withFileExtension ("d4wnpack"), true), (int) (song.withFileExtension ("d4wnpack").getSize() / 1024));
                            wav.deleteFile();
                        }
                    }
                }
                else
                {
                    const bool ok = se.load (args.contains ("pack") ? song.withFileExtension ("d4wnpack") : song); wait (2500);
                    std::printf ("move: opened %s | missing: %s\n", se.file.getFullPathName().toRawUTF8(), se.whatIsMissing().toRawUTF8());
                    for (auto* a : se.audioClips()) std::printf ("move: audio %s %d\n", a->getSourceFileReference().getFile().getFullPathName().toRawUTF8(), (int) a->getSourceFileReference().getFile().existsAsFile());
                    auto* i = instance (se);
                    if (! ok || i == nullptr) std::printf ("move: FAILED to open (%d) or no plugin\n", (int) ok);
                    else
                    {
                        const auto was = StringArray::fromLines (list.loadFileAsString()), now = knobs (*i);
                        int off = 0; for (int k = 0; k < jmin (was.size(), now.size()); ++k)
                            if (was[k].upToLastOccurrenceOf ("=", false, false) != now[k].upToLastOccurrenceOf ("=", false, false) && std::abs (was[k].fromLastOccurrenceOf ("=", false, false).getFloatValue() - now[k].fromLastOccurrenceOf ("=", false, false).getFloatValue()) > 0.004f) { if (++off <= 6) std::printf ("  %s -> %s\n", was[k].toRawUTF8(), now[k].toRawUTF8()); }
                        std::printf ("move: %s %d of %d knobs differ, program %d %s\n", off == 0 && was.size() == now.size() ? "ok," : "FAILED,", off, now.size(), i->getCurrentProgram(), i->getProgramName (i->getCurrentProgram()).toRawUTF8());
                    }
                }
            }
            if (auto kit = SystemStats::getEnvironmentVariable ("D4WN_KIT", {}); kit.isNotEmpty())
            {
                auto& pm = engine->getPluginManager();
                OwnedArray<PluginDescription> found;
                for (auto* f : pm.pluginFormatManager.getFormats())
                    if (f->getName() == "VST3") pm.knownPluginList.scanAndAddFile (kit, true, found, *f);
                if (! found.isEmpty())
                {
                    if (args.contains ("songlink") || args.contains ("beatfresh")) for (int i = 0; i < 8; ++i) v.session.stepClip()->getPattern (0).clearChannel (i);
                    v.session.setBeatInstrument (found[0]);
                    std::printf ("SWTD Link: %d voices", (int) v.session.linkVoices().size());
                    if (v.session.linked()) std::printf (", first %s note %d, %d knobs", v.session.linkVoices()[0].name.toRawUTF8(), v.session.linkVoices()[0].note, v.session.linkVoices()[0].params.size());
                    if (auto* sc = v.session.stepClip()) std::printf (", rack %d lanes: %s/%d, %s/%d", sc->getChannels().size(), sc->getChannels()[0]->name.get().toRawUTF8(), sc->getChannels()[0]->noteNumber.get(), sc->getChannels()[11 % sc->getChannels().size()]->name.get().toRawUTF8(), sc->getChannels()[11 % sc->getChannels().size()]->noteNumber.get());
                    std::printf ("\n");
                    if (args.contains ("rack")) v.showRack();
                    if (args.contains ("songlink"))   /* self-test: a machine with a song (DICHT): laid out, both ways, its switch. Needs a sound card */
                    {
                        auto& se = v.session;
                        auto wait = [] (int ms) { MessageManager::getInstance()->runDispatchLoopUntil (ms); };
                        auto state = [&se] { MemoryBlock mb; dynamic_cast<te::ExternalPlugin*> (se.beatInstrument())->getAudioPluginInstance()->getStateInformation (mb);
                                             auto x = AudioProcessor::getXmlFromBinary (mb.getData(), (int) mb.getSize()); MemoryBlock in; in.fromBase64Encoding (x->getChildByName ("IComponent")->getAllSubText());
                                             return ValueTree::fromXml (*AudioProcessor::getXmlFromBinary (in.getData(), (int) in.getSize())); };
                        auto setProp = [&se, state] (std::function<void (ValueTree&)> f) { auto t = state(); f (t); MemoryBlock d, w; AudioProcessor::copyXmlToBinary (*t.createXml(), d);
                                             auto* pi = dynamic_cast<te::ExternalPlugin*> (se.beatInstrument())->getAudioPluginInstance(); MemoryBlock mb; pi->getStateInformation (mb); auto x = AudioProcessor::getXmlFromBinary (mb.getData(), (int) mb.getSize());
                                             auto* c = x->getChildByName ("IComponent"); c->deleteAllTextElements(); c->addTextElement (d.toBase64Encoding()); AudioProcessor::copyXmlToBinary (*x, w); pi->setStateInformation (w.getData(), (int) w.getSize()); };
                        wait (600);
                        const Identifier sw (swtd::link::dawProperty (state()));
                        if (swtd::link::readParts (state()).empty() && state().hasProperty ("song"))   /* a machine without a song in its INIT: one is written */
                        {
                            setProp ([] (ValueTree& t) { t.setProperty ("song", "0:4,1:2,0:8", nullptr); t.setProperty ("songMode", true, nullptr); });
                            wait (1200); se.layOutLinkSong(); wait (600);
                        }
                        auto clips = se.stepClips();
                        const auto parts = swtd::link::readParts (state());
                        double end = 0; for (auto* c : clips) end = jmax (end, c->getStartBeat().inBeats() + c->getLengthInBeats().inBeats());
                        int bars = 0; for (auto& p : parts) bars += p.bars;
                        std::printf ("songlink: %d parts, %d clips, %d bars, %d sections, mode %s\n", (int) parts.size(), clips.size(), bars, se.sections().size(), state()[sw].toString().toRawUTF8());
                        expect (parts.size() > 1 && (int) parts.size() == clips.size() && std::abs (end - bars * 4.0) < 0.01, "songlink: the song is in BEAT");
                        expect (state()[sw].toString() == "2", "songlink: its own sequencer is quiet");
                        /* a step in BEAT: in the other clips of that pattern and on the machine */
                        auto has = [] (te::StepClip& c) { const auto o = swtd::link::split (c.state["d4wnOff"].toString()); return std::find (o.begin(), o.end(), 38) == o.end(); };
                        te::StepClip* a = nullptr; te::StepClip* b = nullptr;
                        for (auto* x : clips) for (auto* y : clips) if (a == nullptr && x != y && se.clipPattern (*x) == se.clipPattern (*y) && has (*x) && has (*y)) { a = x; b = y; }
                        for (auto* x : clips) if (a == nullptr && has (*x)) a = x;
                        if (b == nullptr)   /* the same part once more at the end: a copy keeps the pattern */
                            if (auto copy = te::duplicateClip (*a)) { copy->setStart (se.edit->tempoSequence.toTime (te::BeatPosition::fromBeats (end)), false, true); b = dynamic_cast<te::StepClip*> (copy.get()); clips = se.stepClips(); }
                        const int n = se.clipPattern (*a);
                        auto machine = [&] (int pat, int note, int st) { for (auto& p : swtd::link::readPatterns (state())) if (p.n == pat) for (auto& r : p.rows) if (r.note == note && st < (int) r.steps.size()) return r.steps[(size_t) st]; return -1; };
                        const bool was = a->getPattern (0).getNote (1, 3);
                        a->getPattern (0).setNote (1, 3, ! was); a->getPattern (0).setVelocity (1, 3, 71);
                        wait (1600);
                        std::printf ("songlink: pattern %d, step on the machine %d, in the other clip %d\n", n + 1, machine (n, 38, 3), b != nullptr ? (int) b->getPattern (0).getNote (1, 3) : -1);
                        auto* ctx = se.edit->getCurrentPlaybackContext();
                        std::printf ("songlink: device %s, context %d, graph %d\n", se.engine.getDeviceManager().deviceManager.getCurrentAudioDevice() != nullptr ? se.engine.getDeviceManager().deviceManager.getCurrentAudioDevice()->getName().toRawUTF8() : "none", ctx != nullptr, ctx != nullptr && ctx->isPlaybackGraphAllocated());
                        expect (machine (n, 38, 3) == (was ? 0 : 71), "songlink: a step in BEAT is on the machine");
                        expect (b == nullptr || b->getPattern (0).getNote (1, 3) != was, "songlink: and in the other parts with this pattern");
                        /* its own pattern: from now on alone, with the machine's details */
                        if (b != nullptr)
                        {
                            se.ownPattern (*b); wait (1000);
                            const int own = se.clipPattern (*b);
                            const bool had = b->getPattern (0).getNote (1, 7); b->getPattern (0).setNote (1, 7, ! had); wait (1500);
                            std::printf ("songlink: own pattern %d: machine %d, the old one %d, the other clip %d\n", own + 1, machine (own, 38, 7), machine (n, 38, 7), (int) a->getPattern (0).getNote (1, 7));
                            expect (own != n && (machine (own, 38, 7) > 0) == ! had && (machine (n, 38, 7) > 0) == had && a->getPattern (0).getNote (1, 7) == had, "songlink: a pattern of its own");
                        }
                        /* it plays: the notes say which pattern */
                        se.edit->getTransport().setPosition (se.edit->tempoSequence.toTime (te::BeatPosition::fromBeats (a->getStartBeat().inBeats()))); se.edit->getTransport().looping = false;
                        se.edit->getTransport().play (false); wait (1500);
                        std::printf ("songlink: playing pattern %d, the machine is in %d, peak %.2f\n", n + 1, (int) state()[state().hasProperty ("curPat") ? "curPat" : "pat"] + 1, 0.0);
                        expect ((int) state()[state().hasProperty ("curPat") ? "curPat" : "pat"] == n, "songlink: the machine follows the parts");
                        se.edit->getTransport().stop (false, false); wait (300);
                        /* its switch */
                        setProp ([sw] (ValueTree& t) { t.setProperty (sw, "0", nullptr); }); wait (1000);
                        expect (! se.rackPlays() && a->isMuted() && state()[sw].toString() == "0", "songlink: DAWLESS - the machine plays itself, BEAT is quiet");
                        setProp ([sw] (ValueTree& t) { t.setProperty (sw, "1", nullptr); }); wait (1000);
                        expect (se.rackPlays() && ! a->isMuted() && state()[sw].toString() == "2", "songlink: DAW - BEAT plays again");
                        expect (se.stepClips().size() == clips.size(), "songlink: and your arrangement is still there");
                        std::printf ("songlink: %s\n", selfTestFails == 0 ? "ok" : "FAILED");
                        if (args.contains ("beatfull")) v.beatGrid().fitSong();
                    }
                    if (args.contains ("beatlink"))   /* self-test for every machine with the link: steps both ways, a pattern of its own, nothing twice, both switches. Needs a sound card */
                    {
                        auto& se = v.session;
                        auto wait = [] (int ms) { MessageManager::getInstance()->runDispatchLoopUntil (ms); };
                        auto ok = [this] (bool good, const String& what) { std::printf ("beatlink: %s %s\n", good ? "ok  " : "FAIL", what.toRawUTF8()); if (! good) ++selfTestFails; };
                        wait (1200);
                        for (int slot = 1; slot < 16 && ! swtd::link::hasDetails (se.linkState()); ++slot)     /* COLLAPSE: its first pattern fits no grid, it plays that itself */
                        {
                            if (slot == 1) std::printf ("beatlink: this pattern fits no grid: BEAT plays %d, %s\n", (int) se.rackPlays(), se.linkState()[Identifier (swtd::link::dawProperty (se.linkState()))].toString().toRawUTF8());
                            se.setLinkState ([slot] (ValueTree& t) {
                                t.setProperty ("slot", slot, nullptr);     /* (the knobs stay: its tracks' lengths too, 13 and 15 among them - they would fit no grid in any slot) */
                                for (auto c : t) if (c["id"].toString().endsWithIgnoreCase ("len")) c.setProperty ("value", 16.0, nullptr); }); se.setRackPlays (true); wait (1200);
                            if (swtd::link::hasDetails (se.linkState())) { se.layOutLinkSong(); wait (800); }
                        }
                        const auto st0 = se.linkState();
                        const Identifier sw (swtd::link::dawProperty (st0));
                        const String lead = swtd::link::dawValue (st0), off = lead.containsOnly ("0123456789") ? "0" : "DAWLESS";
                        auto mode = [&] { return se.linkState()[sw].toString(); };
                        std::printf ("beatlink: %s, %d voices, %d patterns, %d parts, %s = %s (leads: %s)\n", se.beatInstrument()->getName().toRawUTF8(), (int) se.linkVoices().size(), (int) swtd::link::readPatterns (st0).size(), (int) swtd::link::readParts (st0).size(), sw.toString().toRawUTF8(), mode().toRawUTF8(), lead.toRawUTF8());
                        ok (se.linked() && swtd::link::hasDetails (st0), "it speaks the whole link");
                        ok (mode() == lead && se.rackPlays(), "BEAT leads, its own sequencer is quiet");
                        const auto clips = se.stepClips().size();
                        auto* a = se.stepClips().getFirst();
                        for (auto& p : swtd::link::readPatterns (st0)) std::printf ("beatlink:      pattern %d %s: %d steps\n", p.n + 1, p.name.toRawUTF8(), p.length);
                        for (auto* c : se.stepClips()) std::printf ("beatlink:      clip %s: pattern %d, %d steps, %.1f beats\n", c->getName().toRawUTF8(), se.clipPattern (*c) + 1, c->getPattern (0).getNumNotes(), c->getLengthInBeats().inBeats());
                        const int n = a != nullptr ? se.clipPattern (*a) : -1;
                        ok (n >= 0, "the clip knows its pattern");
                        auto machine = [&] (int pat, int note, int s) { for (auto& p : swtd::link::readPatterns (se.linkState())) if (p.n == pat) for (auto& r : p.rows) if (r.note == note && s < (int) r.steps.size()) return r.steps[(size_t) s]; return 0; };
                        if (n >= 0)
                        {
                            const int voices = jmin (16, (int) se.linkVoices().size());
                            auto put = [&] (int ch, int s, bool on, int vel = 100) { a->getPattern (0).setNote (ch, s, on); if (on) a->getPattern (0).setVelocity (ch, s, vel); };
                            for (int ch = 0; ch < voices; ++ch) for (int s = 0; s < a->getPattern (0).getNumNotes(); ++s) put (ch, s, false);
                            wait (1600);
                            /* every voice: a step in BEAT is on the machine, and goes again */
                            String missing, louder;
                            for (int ch = 0; ch < voices; ++ch) put (ch, 1 + ch % 14, true, 71);
                            wait (2000);
                            for (int ch = 0; ch < voices; ++ch)
                            {
                                const auto& vo = se.linkVoices()[(size_t) ch]; const int got = machine (n, vo.note, 1 + ch % 14);
                                if (got <= 0) missing << vo.name << " "; else if (std::abs (got - 71) > 1) louder << vo.name << "=" << got << " ";
                            }
                            ok (missing.isEmpty(), "a step in BEAT is on the machine, every voice " + missing);
                            if (louder.isNotEmpty()) std::printf ("beatlink:      (71 comes back as %s)\n", louder.toRawUTF8());
                            int stay = 0; for (int ch = 0; ch < voices; ++ch) stay += a->getPattern (0).getNote (ch, 1 + ch % 14) ? 1 : 0;
                            ok (stay == voices, "and stays in BEAT");
                            /* the other way: the machine's panel has a step more */
                            const auto with = se.linkState().createCopy(); const int note0 = se.linkVoices()[0].note;
                            for (int ch = 0; ch < voices; ++ch) put (ch, 1 + ch % 14, false);
                            wait (1600);
                            ok (machine (n, note0, 1) == 0, "a step taken out in BEAT is gone on the machine");
                            se.setLinkState ([&] (ValueTree& t) { t = with.createCopy(); }); wait (1600);
                            int back = 0; for (int ch = 0; ch < voices; ++ch) back += a->getPattern (0).getNote (ch, 1 + ch % 14) ? 1 : 0;
                            ok (back == voices, "steps set on its panel are in BEAT (" + String (back) + " of " + String (voices) + ")");
                            for (int ch = 0; ch < voices; ++ch) put (ch, 1 + ch % 14, false);
                            wait (1600);
                            /* sound: nothing in BEAT = nothing to hear (its own sequencer is quiet), four kicks = something */
                            auto peak = [&] (int ms) {
                                te::LevelMeasurer::Client c; auto* m = se.beatTrack()->getLevelMeterPlugin(); if (m == nullptr) return -1.0f;
                                m->measurer.addClient (c);
                                auto& tr = se.edit->getTransport(); tr.setPosition (te::TimePosition()); tr.looping = false; c.getAndClearAudioLevel (0); c.getAndClearAudioLevel (1); tr.play (false);     /* (a null sound card runs faster than time: from the first moment) */
                                float db = -100; for (int i = 0; i < ms / 50; ++i) { wait (50); db = jmax (db, c.getAndClearAudioLevel (0).dB, c.getAndClearAudioLevel (1).dB); }
                                tr.stop (false, false); wait (200); m->measurer.removeClient (c); return db; };
                            for (auto* c : se.stepClips()) for (int ch = 0; ch < c->getChannels().size(); ++ch) c->getPattern (0).clearChannel (ch);     /* (the other parts of its song too) */
                            wait (2500);
                            const float quiet = peak (2500);
                            for (int s = 0; s < a->getPattern (0).getNumNotes(); s += 4) for (int ch = 0; ch < voices; ++ch) put (ch, s, true);
                            wait (1600);
                            const float loud = peak (2500);
                            ok (loud > -40.0f && loud > quiet + 20.0f, "BEAT plays it: " + String (loud, 1) + " dB, empty " + String (quiet, 1) + " dB");
                            /* a pattern of its own */
                            if (auto copy = te::duplicateClip (*a))
                            {
                                auto* b = dynamic_cast<te::StepClip*> (copy.get());
                                b->setStart (te::toTime (te::BeatPosition::fromBeats (a->getStartBeat().inBeats() + a->getLengthInBeats().inBeats()), se.edit->tempoSequence), false, true); wait (800);
                                se.ownPattern (*b); wait (1200);
                                const int own = se.clipPattern (*b);
                                b->getPattern (0).setNote (0, 7, true); b->getPattern (0).setVelocity (0, 7, 100); wait (1600);
                                ok (own != n && own >= 0 && machine (own, note0, 7) > 0 && machine (own, note0, 0) > 0 && machine (n, note0, 7) == 0 && ! a->getPattern (0).getNote (0, 7), "a pattern of its own (" + String (n + 1) + " -> " + String (own + 1) + ")");
                                b->removeFromParent(); wait (500);
                            }
                            /* its switch on the panel */
                            se.setLinkState ([&] (ValueTree& t) { t.setProperty (sw, off, nullptr); }); wait (1500);
                            ok (! se.rackPlays() && a->isMuted() && mode() == off, "DAWLESS on its panel: it plays itself, BEAT is quiet (BEAT plays " + String ((int) se.rackPlays()) + ", " + mode() + ")");
                            se.setRackPlays (true); wait (1500);
                            ok (se.rackPlays() && ! a->isMuted() && mode() == lead, "BEAT takes it back (" + mode() + ")");
                            /* the switch in D4WN */
                            se.setRackPlays (false); wait (2000);
                            ok (! se.rackPlays() && a->isMuted() && mode() == off, "handed to the machine in BEAT, and it stays there (BEAT plays " + String ((int) se.rackPlays()) + ", " + mode() + ")");
                            se.setRackPlays (true); wait (1500);
                            ok (se.rackPlays() && ! a->isMuted() && mode() == lead, "and back");
                            ok (se.stepClips().size() == clips && a->getPattern (0).getNote (0, 0), "nothing got lost in BEAT"); ok (machine (n, note0, 0) > 0, "and nothing on the machine");
                        }
                        std::printf ("beatlink: %s\n", selfTestFails == 0 ? "PASSED" : "FAILED");
                    }
                    if (auto* inst = v.session.beatInstrument())
                    {
                        auto params = inst->getAutomatableParameters();
                        std::printf ("kit %s: %d knobs\n", inst->getName().toRawUTF8(), params.size());
                        if (params.size() > 3)
                        {
                            v.session.setLock (0, 0, params[0]->paramID, 0.9f);
                            v.session.setLock (0, 0, params[2]->paramID, 0.2f);
                            v.session.setLock (1, 4, params[1]->paramID, 0.3f);
                            std::printf ("automation points on knob 1: %d\n", params[0]->getCurve().getNumPoints());
                        }
                    }
                }
            }
            if (args.contains ("live"))
                for (auto* t : v.session.tracks())
                {
                    t->getClipSlotList().ensureNumberOfSlots (8);
                    for (int sc : { 0, 1, 3 })
                        te::insertNewClip (*t->getClipSlotList().getClipSlots()[sc], t == v.session.beatTrack() ? te::TrackItem::Type::step : te::TrackItem::Type::midi,
                                           "Idea " + String (sc + 1), te::EditTimeRange (te::BeatPosition(), te::BeatDuration::fromBeats (16)));
                }
            if (args.contains ("rig"))
            {
                auto lib = JSON::parse (String::createStringFromData (BinaryData::devices_json, BinaryData::devices_jsonSize));
                for (auto id : { "elektron-digitakt-ii", "korg-minilogue-xd", "sequential-take-5" })
                    for (auto& d : *lib.getArray()) if (d["id"].toString() == id) v.session.addHardware (d);
            }
            if (args.contains ("audio"))
                if (auto* t = v.session.addAudioTrack())
                {
                    auto f = Session::songsFolder().getChildFile ("Kit").findChildFiles (File::findFiles, false, "1 *.wav")[0];
                    for (int bar = 0; bar < 4; ++bar)
                        t->insertWaveClip ("Kick " + String (bar + 1), f, { { te::TimePosition::fromSeconds (bar * 1.94), te::TimeDuration::fromSeconds (0.6) }, {} }, false);
                }
            if (args[5] == "mixer" || args[6] == "mixer") v.lowerZone (1);
            for (int i = 0; i < 9; ++i) if (args.contains ("tab" + String (i))) v.lowerZone (i);
            if (args.contains ("fouram") || args.contains ("fourampurple"))   /* 4AM's own panel (skin by the arg) */
            {
                FourAmView::skinFile().getParentDirectory().createDirectory();
                FourAmView::skinFile().replaceWithText (args.contains ("fourampurple") ? "1" : "0");
                for (auto* t : v.session.tracks())
                    for (auto* p : t->pluginList) if (dynamic_cast<FourAmPlugin*> (p) != nullptr) { v.session.selectTrack (t); openPluginWindow (*p); break; }
                if (auto raw = SystemStats::getEnvironmentVariable ("D4WN_4AMRAW", {}); raw.isNotEmpty())   /* the panel alone at its design size */
                    for (auto* t : v.session.tracks())
                        for (auto* p : t->pluginList)
                            if (auto* fa = dynamic_cast<FourAmPlugin*> (p))
                            {
                                if (args.contains ("concrete")) fa->loadFactory (3);
                                if (args.contains ("allon"))   /* every light on */
                                    for (int k : { (int) fouram::GLIDE, (int) fouram::CLIP, (int) fouram::WOBBLE, (int) fouram::CRUSH, (int) fouram::SHIMMER, (int) fouram::HAZE, (int) fouram::CHOP, (int) fouram::GLITCH, (int) fouram::CHORUS, (int) fouram::HALL, (int) fouram::PUMP })
                                        fa->params[k]->setParameter (0.62f, dontSendNotification);
                                if (args.contains ("allon")) { fa->params[fouram::VMODE]->setParameter (2.0f, dontSendNotification); fa->params[fouram::OSCA]->setParameter (3.0f, dontSendNotification); }
                                FourAmView fv (*fa);
                                fv.setSize (1600, 640);
                                { Image to (Image::RGB, 1600, 640, true, SoftwareImageType()); Graphics tg (to); fv.paint (tg); const double t0 = Time::getMillisecondCounterHiRes(); for (int n = 0; n < 20; ++n) fv.paint (tg); std::printf ("4AM: %.1f ms a picture, without a graphics card\n", (Time::getMillisecondCounterHiRes() - t0) / 20.0); }
                                auto im = fv.createComponentSnapshot (fv.getLocalBounds(), true, 1.0f);
                                File (raw).deleteFile();
                                FileOutputStream os (File { raw });
                                PNGImageFormat().writeImageToStream (im, os);
                            }
            }
            if (auto kf = SystemStats::getEnvironmentVariable ("D4WN_LXRKIT", {}); kf.isNotEmpty())   /* self-test: an LXR-02 kit loaded */
                Logger::writeToLog ("LXR kit: " + v.session.importLxrKit (File (kf)));
            if (args.contains ("voicepanel"))   /* STIMMBRUCH's panel; with a wav (D4WN_VOICE) it has just heard that voice */
            {
                auto& se = v.session;
                auto* t = se.addAudioTrack(); t->setName ("VOCALS"); se.selectTrack (t);
                se.addEffect (*t, Session::voiceTuneDesc());
                for (auto* q : t->pluginList.getPlugins())
                    if (auto* p = dynamic_cast<VoiceTunePlugin*> (q))
                    {
                        p->par[0]->setParameter (args.contains ("voicehard") ? 1.0f : 0.6f, sendNotification);
                        p->setKey (4); if (! args.contains ("voicesolo")) { p->setStep (0, 2); p->setStep (1, -3); }
                        openPluginWindow (*p);
                        AudioFormatManager fm; fm.registerBasicFormats();
                        std::unique_ptr<AudioFormatReader> r (fm.createReaderFor (File (SystemStats::getEnvironmentVariable ("D4WN_VOICE", "/none"))));
                        if (r != nullptr)
                        {
                            AudioBuffer<float> b (1, (int) r->lengthInSamples); r->read (&b, 0, b.getNumSamples(), 0, true, false);
                            p->engine.prepare (r->sampleRate, false);
                            p->engine.set.retune = 0.6f; p->engine.set.key = 4; p->engine.set.scale = 0; p->engine.set.steps[0] = 2; p->engine.set.steps[1] = -3;
                            for (int i = 0; i + 256 <= b.getNumSamples(); i += 256) p->engine.process (b.getWritePointer (0, i), nullptr, 256);
                        }
                        MessageManager::getInstance()->runDispatchLoopUntil (900);
                    }
            }
            if (args.contains ("kitpanel") || args.contains ("kiterr") || args.contains ("kitsample"))   /* the K1T's big panel (kiterr: lane 1 on the ERROR KIT's drum) */
                if (auto* k = v.session.ensureKit())
                {
                    if (args.contains ("kitsample")) k->setFlag (v.session.laneNote (0), "machine", 0);
                    if (args.contains ("kiterr")) k->setFlag (v.session.laneNote (0), "machine", (int) kit::M_EDRUM);
                    for (auto& a : args) if (a.startsWith ("sig=")) { v.session.setTimeSig (0, bars::Sig::parse (a.substring (4))); v.session.setPatternLength (*v.session.stepClip(), v.session.barSteps() * 2); }
                    if (args.contains ("kitanalog"))
                    {
                        const float kn[4][6] = { { .42f, .42f, .45f, .3f, .45f, .5f }, { .42f, .4f, .45f, .25f, .4f, .45f }, { .42f, .28f, .45f, .15f, .4f, .35f }, { .55f, .4f, .35f, .2f, .5f, .4f } };
                        const int lanes[4] = { 0, 1, 3, 2 };
                        for (int i = 0; i < 4; ++i)
                        {
                            const int note = v.session.laneNote (lanes[i]);
                            k->setFlag (note, "machine", (int) kit::M_AKICK + i);
                            for (int j = 0; j < 6; ++j) k->setKnob (note, kit::MPITCH + j, kn[i][j]);
                        }
                    }
                    v.session.beatLane = 0;
                    if (args.contains ("kitbus")) { k->master[kit::MA_FILTER]->setParameter (0.30f, sendNotification); k->master[kit::MA_COMP]->setParameter (0.6f, sendNotification); }
                    openPluginWindow (*k);
                    if (args.contains ("kitmaster"))   /* self-test: MASTER (filter, compressor) is part of the kit */
                    {
                        auto wait = [] (int ms) { MessageManager::getInstance()->runDispatchLoopUntil (ms); };
                        auto val = [k] (int i) { return k->master[i]->getCurrentValue(); };
                        String kitMasterTest (Session&);
                        for (int m : { (int) kit::M_AKICK, (int) kit::M_EDRUM }) { k->setFlag (v.session.laneNote (0), "machine", m); wait (100); for (int i = 0; i < kit::NMASTER; ++i) k->master[i]->setParameter (kit::masterDefault (i), sendNotification); const auto bad = kitMasterTest (v.session); expect (bad.isEmpty(), ("K1T MASTER: " + bad).toRawUTF8()); }
                        const String old = [&] { auto x = ValueTree::fromXml (k->kitText()); while (x.getNumProperties() > 0) x.removeProperty (x.getPropertyName (0), nullptr); return x.toXmlString(); }();
                        k->master[kit::MA_FILTER]->setParameter (0.2f, sendNotification); k->master[kit::MA_COMP]->setParameter (0.7f, sendNotification); k->setMasterOn (false); wait (100);
                        const auto text = k->kitText();
                        expect (k->loadKitText (old) && val (kit::MA_FILTER) == 0.5f && val (kit::MA_COMP) == 0.0f && k->masterOn(), "K1T MASTER: a kit from before is neutral");
                        expect (k->loadKitText (text) && std::abs (val (kit::MA_FILTER) - 0.2f) < 1e-4f && std::abs (val (kit::MA_COMP) - 0.7f) < 1e-4f && ! k->masterOn(), "K1T MASTER: the kit file brings it back");
                        wait (100); v.session.stepBack (false); wait (150);
                        expect (val (kit::MA_COMP) == 0.0f, "K1T MASTER: undo takes the knobs back");
                        auto other = v.session.newKit (false); auto* ok2 = dynamic_cast<KitPlugin*> (other.get()); ok2->copyMaster (ValueTree::fromXml (text), nullptr);
                        expect (std::abs (ok2->master[kit::MA_FILTER]->getCurrentValue() - 0.2f) < 1e-4f && ! ok2->masterOn(), "K1T MASTER: a lane on its own track takes it along");
                        KitPlugin::Ptr ag = v.session.edit->getPluginCache().createNewPlugin (ok2->state.createCopy()); expect (dynamic_cast<KitPlugin*> (ag.get()) != nullptr && std::abs (dynamic_cast<KitPlugin*> (ag.get())->master[kit::MA_COMP]->getCurrentValue() - 0.7f) < 1e-4f, "K1T MASTER: the song keeps it");
                        /* what one hears: four kicks through the plugin itself. Neutral and OFF are the same sound, the knobs are another one */
                        {
                            te::PluginInitialisationInfo inf; inf.sampleRate = 48000; inf.blockSizeSamples = 480;
                            auto play = [&] (float fil, float comp, bool on) {
                                auto np = v.session.newKit (false); auto* q = dynamic_cast<KitPlugin*> (np.get()); q->setFlag (36, "machine", (int) kit::M_AKICK);   /* (a new one each time: its voices begin alike) */
                                q->master[kit::MA_FILTER]->setParameter (fil, sendNotification); q->master[kit::MA_COMP]->setParameter (comp, sendNotification); q->setMasterOn (on); q->initialise (inf); q->reset();
                                AudioBuffer<float> all (2, 480 * 200), b (2, 480);
                                for (int i = 0; i < 200; ++i)
                                {
                                    te::MidiMessageArray m; if (i % 50 == 0) m.addMidiMessage (MidiMessage::noteOn (1, 36, 1.0f), 0.0, te::MPESourceID());
                                    q->applyToBuffer (te::PluginRenderContext (&b, 0, 480, &m, 0.0, { te::TimePosition::fromSeconds (i * 0.01), te::TimeDuration::fromSeconds (0.01) }, false, false, true, true));
                                    for (int c = 0; c < 2; ++c) all.copyFrom (c, i * 480, b, c, 0, 480);
                                }
                                return all; };
                            auto apart = [] (const AudioBuffer<float>& x, const AudioBuffer<float>& y) { float d = 0; for (int i = 0; i < x.getNumSamples(); ++i) d = jmax (d, std::abs (x.getSample (0, i) - y.getSample (0, i))); return d; };
                            const auto plain = play (0.5f, 0, true), off = play (0.2f, 0.8f, false), filtered = play (0.15f, 0, true), pressed = play (0.5f, 0.8f, true);
                            expect (plain.getMagnitude (0, 0, plain.getNumSamples()) > 0.1f, "K1T MASTER: the kick plays");
                            expect (apart (plain, off) < 1e-6f, "K1T MASTER: OFF is the plain kit");
                            expect (apart (plain, filtered) > 0.03f && apart (plain, pressed) > 0.05f, "K1T MASTER: one hears the filter and the compressor");
                        }
                        std::printf ("kitmaster: %s\n", selfTestFails == 0 ? "ok" : "FAILED");
                    }
                    if (args.contains ("kit64")) v.session.stepClip()->getPattern (0).setNumNotes (64);
                    if (args.contains ("kitplay"))   /* with a sound card: the light runs under the steps; how much work is it? */
                    {
                        auto cpu = [] { return (double) std::clock() / CLOCKS_PER_SEC; };
                        MessageManager::getInstance()->runDispatchLoopUntil (4000);
                        for (int pass = 0; pass < 2; ++pass)
                        {
                            if (pass == 1) { v.session.togglePlay(); MessageManager::getInstance()->runDispatchLoopUntil (500); }
                            const double c0 = cpu(); MessageManager::getInstance()->runDispatchLoopUntil (4000);
                            std::printf ("kitplay: %s, %.1f %% of a core\n", pass == 0 ? "resting" : "playing", (cpu() - c0) / 4.0 * 100.0);
                        }
                    }
                    if (args.contains ("kitlocks"))
                    {
                        bool kitTest (Component&, const String&, int, float);
                        MessageManager::getInstance()->runDispatchLoopUntil (300);
                        kitTest (v, "right", 11, 0); kitTest (v, "turn", kit::MPITCH, 0.6f); kitTest (v, "right", 11, 0);
                        kitTest (v, "right", 6, 0); kitTest (v, "turn", kit::MPITCH, 0.72f); kitTest (v, "turn", kit::MDECAY, 0.2f); kitTest (v, "turn", kit::MSHAPE, 0.7f);
                        MessageManager::getInstance()->runDispatchLoopUntil (300);
                    }
                }
            if (args.contains ("errshape") || args.contains ("errsound") || args.contains ("errplay"))   /* ERROR KIT: the lane panel of the kick, SHAPE or SOUND page */
            {
                std::function<ChannelRack* (Component*)> find = [&find] (Component* c) -> ChannelRack* {
                    if (auto* r = dynamic_cast<ChannelRack*> (c)) return r;
                    for (auto* ch : c->getChildren()) if (auto* r = find (ch)) return r;
                    return nullptr;
                };
                const int pg = args.contains ("errshape") ? 2 : args.contains ("errplay") ? 3 : 1;
                if (auto* rack = find (&v)) rack->showLaneTab (pg);
                std::function<void (Component*)> pages = [&pages, pg] (Component* c) {
                    if (auto* lp = dynamic_cast<LanePanel*> (c)) { lp->page = pg; lp->update(); }
                    for (auto* ch : c->getChildren()) pages (ch);
                };
                pages (&v);
            }
            if (args.contains ("abmix"))
                if (auto* t1 = v.session.tracks()[1])
                {
                    auto* vol = t1->getVolumePlugin();
                    vol->setVolumeDb (-6.0f);
                    v.session.selectMixVersion (1);             /* B starts as a copy of A */
                    vol->setVolumeDb (-12.0f); t1->setMute (true);
                    v.session.selectMixVersion (0);
                    const float a = vol->getVolumeDb(); const bool am = t1->isMuted (false);
                    v.session.selectMixVersion (1);
                    const float b = vol->getVolumeDb(); const bool bm = t1->isMuted (false);
                    std::printf ("abmix: A %.1f dB %s, B %.1f dB %s\n", a, am ? "muted" : "on", b, bm ? "muted" : "on");
                    if (std::abs (a + 6.0f) > 0.05f || std::abs (b + 12.0f) > 0.05f || am || ! bm) { std::printf ("abmix FAILED\n"); ++selfTestFails; }
                }
            if (args.contains ("scope"))
                if (auto* m = v.session.monitor())
                {
                    /* a wide stereo signal: two detuned saws and a bass in the middle */
                    for (int i = 0; i < MonitorPlugin::fftSize; ++i)
                    {
                        const float b = 0.5f * std::sin (i * 0.013f), a = 0.25f * std::sin (i * 0.071f), d = 0.25f * std::sin (i * 0.0745f + 1.0f);
                        m->ringL[i] = b + a; m->ringR[i] = b + d;
                    }
                    m->ringPos = 0;
                    MessageManager::getInstance()->runDispatchLoopUntil (700);
                    bool on = false;
                    for (auto* p : v.session.edit->getMasterPluginList()) on |= dynamic_cast<MonitorPlugin*> (p) != nullptr;
                    expect (on, "MONITOR sits on the master");
                }
            if (args.contains ("foreign"))   /* other makers' plugins (a file or a folder after the word): found, loaded, window opened, kept by the song */
            {
                auto& se = v.session;
                const File at (args[args.indexOf ("foreign") + 1]);
                auto files = at.isDirectory() && ! Session::isPluginFile (at) ? at.findChildFiles (File::findFilesAndDirectories, false, "*.vst3") : Array<File> { at };
                files.sort();
                auto wait = [] (int ms) { MessageManager::getInstance()->runDispatchLoopUntil (ms); };
                const int step = jmax (1, SystemStats::getEnvironmentVariable ("D4WN_FOREIGN_STEP", "1").getIntValue());   /* of a big collection only every n-th */
                int tried = 0, failed = 0;
                for (auto& f : files)
                {
                    const auto t0 = Time::getMillisecondCounterHiRes();
                    auto found = se.scanPluginFiles ({ f });
                    const double scanMs = Time::getMillisecondCounterHiRes() - t0;
                    if (found.isEmpty()) { ++failed; std::printf ("foreign: %s: NOTHING FOUND\n", f.getFileName().toRawUTF8()); continue; }
                    if (found.size() > 3)
                    {
                        auto* onto = se.addAudioTrack();
                        const int had = onto->pluginList.size();
                        se.usePluginFiles ({ f }, onto);
                        expect (onto->pluginList.size() == had, "a file full of plugins is not loaded as a whole");
                        se.deleteTrack (onto);
                    }
                    for (int k = 0; k < found.size(); k += found.size() > 3 ? step : 1)
                    {
                        const auto d = found[k];
                        ++tried;
                        const auto t1 = Time::getMillisecondCounterHiRes();
                        auto* t = d.isInstrument ? se.addTrack (&d) : se.addAudioTrack();
                        if (! d.isInstrument) se.addEffect (*t, d);
                        wait (60);
                        te::ExternalPlugin* p = nullptr;
                        for (auto* q : t->pluginList) if (auto* x = dynamic_cast<te::ExternalPlugin*> (q)) p = x;
                        const double loadMs = Time::getMillisecondCounterHiRes() - t1;
                        String bad;
                        int w = 0, h = 0, params = 0;
                        if (p == nullptr || p->getAudioPluginInstance() == nullptr) bad = "NOT LOADED";
                        else
                        {
                            auto* inst = p->getAudioPluginInstance();
                            params = inst->getParameters().size();
                            if (inst->hasEditor())
                            {
                                if (auto* ed = inst->createEditorIfNeeded())
                                {
                                    ed->addToDesktop (0); ed->setVisible (true);
                                    wait (120);
                                    w = ed->getWidth(); h = ed->getHeight();
                                    if (w < 20 || h < 20) bad = "EMPTY WINDOW";
                                    std::unique_ptr<Component> gone (ed);
                                }
                                else bad = "NO WINDOW";
                            }
                            /* its settings come back: change some, take the state, change again, put the state back */
                            float want = 0; AudioProcessorParameter* one = nullptr;
                            for (auto* q : inst->getParameters()) if (one == nullptr && q->isAutomatable() && ! q->isBoolean() && ! q->isDiscrete()) one = q;
                            if (one != nullptr && bad.isEmpty())
                            {
                                one->setValueNotifyingHost (0.3f); wait (40); want = one->getValue();
                                MemoryBlock mb; inst->getStateInformation (mb);
                                one->setValueNotifyingHost (0.8f); wait (40);
                                inst->setStateInformation (mb.getData(), (int) mb.getSize()); wait (60);
                                if (std::abs (one->getValue() - want) > 0.02f) bad = "STATE: " + one->getName (20) + " is " + String (one->getValue(), 2) + ", saved " + String (want, 2);
                            }
                        }
                        failed += bad.isNotEmpty();
                        std::printf ("foreign: %-34s %-10s %4d params  %4d x %-4d  scan %4.0f  load %4.0f ms  %s\n", d.name.substring (0, 34).toRawUTF8(), d.isInstrument ? "instrument" : "effect",
                                     params, w, h, scanMs, loadMs, bad.isEmpty() ? "ok" : bad.toRawUTF8());
                        std::fflush (stdout);
                        se.deleteTrack (t);
                        wait (30);
                    }
                }
                std::printf ("foreign: %d plugins, %d failed\n", tried, failed);
            }
            if (args.contains ("plugfile"))
            {
                /* one plugin file, no folder scan: it lands on a new track */
                const File f (args[args.indexOf ("plugfile") + 1]);
                const int before = v.session.tracks().size();
                v.session.usePluginFiles ({ f }, nullptr);
                const int after = v.session.tracks().size();
                auto* t = v.session.tracks().getLast();
                std::printf ("plugfile: %d -> %d tracks, last: %s\n", before, after, t != nullptr ? t->getName().toRawUTF8() : "-");
                expect (after == before + 1, "a dropped plugin file makes a new track");
                auto& kl = v.session.engine.getPluginManager().knownPluginList;
                for (auto& d : kl.getTypes()) if (d.fileOrIdentifier.contains (f.getFileName())) kl.removeType (d);   /* do not keep it in this machine's list */
            }
            if (args.contains ("novice")) { v.session.setMode (Session::Mode::beginner); v.applyMode(); v.setView (args[2].getIntValue()); }
            if (args.contains ("plugdlg"))
            {
                auto& kl = v.session.engine.getPluginManager().knownPluginList;
                const char* fake[][3] = { { "Arturia", "Pigments", "1" }, { "Arturia", "Prophet-5 V", "1" }, { "Arturia", "Rev PLATE-140", "0" },
                                          { "FabFilter", "Pro-Q 3", "0" }, { "FabFilter", "Pro-L 2", "0" }, { "Xfer Records", "Serum", "1" },
                                          { "swtdr34mz", "OBERBUERGERMEISTER", "1" }, { "swtdr34mz", "HERZRASEN", "1" }, { "swtdr34mz", "DRECKSCHLEUDER", "0" } };
                for (auto& f : fake)
                {
                    PluginDescription d; d.manufacturerName = f[0]; d.name = f[1]; d.isInstrument = String (f[2]) == "1";
                    d.pluginFormatName = "VST3"; d.fileOrIdentifier = String ("/fake/") + f[1] + ".vst3"; d.uniqueId = d.deprecatedUid = (int) String (f[1]).hashCode();
                    kl.addType (d);
                }
                auto dlg = makePluginFolders (v.session.engine, File());
                dlg->setSize (760, 560);
                dlg->resized();
                for (auto* c : dlg->getChildren()) if (auto* tv = dynamic_cast<TreeView*> (c)) tv->getRootItem()->getSubItem (0)->setOpen (true);
                Component holder; holder.setSize (760, 560); holder.addAndMakeVisible (*dlg); holder.addToDesktop (0); holder.setVisible (true);
               #if JUCE_MODAL_LOOPS_PERMITTED
                MessageManager::getInstance()->runDispatchLoopUntil (300);
                for (auto* c : dlg->getChildren()) if (auto* tv = dynamic_cast<TreeView*> (c)) tv->getRootItem()->getSubItem (2)->setOpen (true);
                MessageManager::getInstance()->runDispatchLoopUntil (300);
               #endif
                auto img = dlg->createComponentSnapshot (dlg->getLocalBounds(), true, 1.0f);
                PNGImageFormat png; FileOutputStream os (File ("/tmp/plugdlg.png")); os.setPosition (0); os.truncate(); png.writeImageToStream (img, os);
                for (auto& d : kl.getTypes()) if (d.fileOrIdentifier.startsWith ("/fake/")) kl.removeType (d);   /* never keep the test entries */
            }
            if (args.contains ("palette")) v.openPalette();
            if (args.contains ("auto"))
                if (auto* t = v.session.tracks()[1])
                {
                    t->state.setProperty ("d4wnAuto", true, nullptr);
                    if (auto* vp = t->getVolumePlugin())
                    {
                        auto& cv = vp->volParam->getCurve();
                        for (int k = 0; k < 5; ++k)
                            cv.addPoint (v.session.edit->tempoSequence.toTime (te::BeatPosition::fromBeats (k * 4.0)), vp->volParam->valueRange.convertFrom0to1 (k % 2 ? 0.4f : 0.8f), 0.0f, nullptr);
                    }
                }
            if (args.contains ("h4ndpage"))   /* the real H4ND page in a real browser (tools/h4nd_page.py): it finds D4WN and the hand gets here */
            {
                auto wait = [] (int ms) { MessageManager::getInstance()->runDispatchLoopUntil (ms); };
                auto& se = v.session;
                v.setView (1);
                te::AudioTrack* t = nullptr; for (auto* k : se.tracks()) if (se.isInstrumentTrack (*k) && k != se.beatTrack()) t = k;
                if (t != nullptr) se.selectTrack (t);
                wait (300);
                auto* h = t != nullptr ? se.addNoteFx (*t, notefx::HAND) : nullptr;
                expect (h != nullptr && h->movers != nullptr && h->movers->target (0) != nullptr, "h4ndpage: H4ND on a synth");
                if (h != nullptr && h->movers != nullptr && h->movers->target (0) != nullptr)
                {
                    openPluginWindow (*h);
                    auto& hub = **h->hub; auto cut = h->movers->target (0);
                    std::printf ("h4ndpage: waiting\n"); std::fflush (stdout);
                    for (int i = 0; i < 1200 && hub.look().count == 0; ++i) wait (100);
                    expect (hub.linked (notefx::HAND) && hub.look().count > 0, "h4ndpage: the page got through");
                    const auto first = hub.look().count; const double from = Time::getMillisecondCounterHiRes();
                    float lo = 1, hi = 0; int most = 0; std::set<int> chords;
                    for (int i = 0; i < 600; ++i)
                    {
                        wait (33);
                        const float x = cut->getCurrentNormalisedValue(); lo = jmin (lo, x); hi = jmax (hi, x);
                        tracktion::MidiMessageArray m; h->player.render (hub, m, 0, false);
                        if (const int n = h->player.held.load(); n > 0) { most = jmax (most, n); int sum = 0; const auto now = h->player.notesNow(); for (int k = 0; k < now.count; ++k) sum = sum * 128 + now.n[(size_t) k]; chords.insert (sum); }
                    }
                    const double secs = (Time::getMillisecondCounterHiRes() - from) / 1000.0;
                    std::printf ("h4ndpage: %.0f pictures a second, filter %.2f to %.2f, up to %d notes, %d chords\n", (hub.look().count - first) / secs, lo, hi, most, (int) chords.size());
                    expect (hi - lo > 0.2f && most >= 3 && chords.size() > 1, "h4ndpage: the hand turns and plays");
                }
            }
            if (args.contains ("notefx"))   /* self-test: NOTE FX in front of the synth, their order, TO CLIP, undo, another instrument, playing */
            {
                bool noteFxTest (Component&, const String&, int, int);
                auto wait = [] (int ms) { MessageManager::getInstance()->runDispatchLoopUntil (ms); };
                auto& se = v.session;
                v.setView (1);
                te::AudioTrack* t = nullptr; for (auto* k : se.tracks()) if (se.isInstrumentTrack (*k) && k != se.beatTrack()) t = k;
                expect (t != nullptr, "notefx: a synth track");
                se.selectTrack (t); se.selectClip (nullptr); wait (300);
                expect (se.beatTrack() == nullptr || (! se.takesNoteFx (*se.beatTrack()) && se.addNoteFx (*se.beatTrack(), 0) == nullptr), "notefx: BEAT takes none");
                te::MidiClip* clip = nullptr; for (auto* c : t->getClips()) if (auto* m = dynamic_cast<te::MidiClip*> (c)) clip = m;
                expect (clip != nullptr && clip->getSequence().getNumNotes() > 0, "notefx: a clip with chords");
                const int before = clip->getSequence().getNumNotes();
                auto* arp = se.addNoteFx (*t, notefx::ARP); auto* echo = se.addNoteFx (*t, notefx::ECHO);
                auto inst = [&] { for (int i = 0; i < t->pluginList.size(); ++i) if (t->pluginList[i]->isSynth()) return i; return -1; };
                expect (arp != nullptr && echo != nullptr && t->pluginList.indexOf (arp) < t->pluginList.indexOf (echo) && t->pluginList.indexOf (echo) < inst(), "notefx: in front of the synth, in order");
                se.setInstrument (*t, nullptr); wait (300);
                expect (Session::noteFx (*t).size() == 2 && t->pluginList.indexOf (echo) < inst(), "notefx: another instrument goes behind them");
                echo->setEnabled (false);
                /* playing: the arp walks (needs a sound card) */
                if (args.contains ("notefxplay"))
                {
                    wait (6000);
                    auto& tr = se.edit->getTransport(); tr.setPosition (te::TimePosition()); tr.play (false);
                    std::set<int> seen; for (int i = 0; i < 60; ++i) { wait (30); if (arp->heldNow.load() > 0) seen.insert (arp->stepNow.load()); }
                    tr.stop (false, false); wait (400);
                    std::printf ("notefx: %d steps seen while playing, %d keys held after stop\n", (int) seen.size(), arp->heldNow.load());
                    expect (seen.size() > 5 && arp->heldNow.load() == 0, "notefx: plays with the song");
                }
                expect (se.noteFxToClip (*t), "notefx: to clip"); wait (200);
                const int made = clip->getSequence().getNumNotes();
                bool grid = true; for (auto* n : clip->getSequence().getNotes()) { const double b = n->getStartBeat().inBeats() * 4.0; grid = grid && std::abs (b - std::round (b)) < 0.001 && n->getLengthBeats().inBeats() < 0.2; }
                std::printf ("notefx: %d notes in, %d out\n", before, made);
                expect (made >= 50 && grid && ! arp->isEnabled(), "notefx: sixteenths in the clip, the ARP is off");
                se.stepBack(); wait (300);
                expect (clip->getSequence().getNumNotes() == before && arp->isEnabled(), "notefx: one undo brings all of it back");
                auto* tx = se.addNoteFx (*t, notefx::TOXIC);
                openPluginWindow (*tx); wait (400);
                expect (noteFxTest (v, "CLEAR", 0, 0) && ! tx->steps()[0].on, "notefx: T0X1C clear");
                expect (noteFxTest (v, "step", 3, 5) && tx->steps()[3].on && tx->steps()[3].row == 5, "notefx: T0X1C a step by hand");
                expect (noteFxTest (v, "RANDOM", 0, 0) && noteFxTest (v, "MUTATE", 0, 0) && noteFxTest (v, ">", 0, 0), "notefx: T0X1C buttons");
                /* saved and read again */
                auto st = tx->state.createCopy(); const auto steps = tx->steps(); tx->setSteps ({}); tx->restorePluginStateFromValueTree (st);
                expect (tx->steps() == steps, "notefx: its steps are saved");
                {   /* M1CR0: always last, not on drums, survives TO CLIP and another instrument, files */
                    auto* m = se.addNoteFx (*t, notefx::TUNING); auto* late = se.addNoteFx (*t, notefx::SCALE);
                    expect (m != nullptr && late != nullptr && Session::noteFx (*t).getLast() == m && t->pluginList.indexOf (m) < inst(), "m1cr0: the last one, in front of the synth");
                    expect (se.addNoteFx (*t, notefx::TUNING) == m, "m1cr0: only one per track");
                    se.setInstrument (*t, nullptr); wait (200);
                    expect (Session::noteFx (*t).getLast() == m && m->get ("mono") == 0 && t->pluginList.indexOf (m) < inst(), "m1cr0: another instrument goes behind it");
                    openPluginWindow (*m); wait (300);
                    expect (noteFxTest (v, "MONO SYNTH", 0, 0) && m->get ("mono") == 1 && noteFxTest (v, "MPE SYNTH", 0, 0) && m->get ("mono") == 0, "m1cr0: MPE and MONO");
                    m->setLibrary ("31-EDO"); expect (m->scale().size() == 31, "m1cr0: a scale from the library");
                    const File f = File::createTempFile (".scl"); f.replaceWithText ("! x\nfive\n 5\n 240.\n 480.\n 720.\n 960.\n 2/1\n");
                    expect (m->loadFile (f).isEmpty() && m->scale().size() == 5 && std::abs (m->table().semitones (61) - 62.4) < 0.001, "m1cr0: a .scl file");
                    f.replaceWithText ("nothing"); expect (m->loadFile (f).isNotEmpty() && m->scale().size() == 5, "m1cr0: a broken file changes nothing"); f.deleteFile();
                    auto sv = m->state.createCopy(); m->setLibrary ("Just Intonation"); m->restorePluginStateFromValueTree (sv); expect (m->scale().size() == 5, "m1cr0: saved with the song");
                    se.stepBack(); m->deleteFromParent(); late->deleteFromParent(); wait (100);
                }
                {   /* H4ND: a hand comes in over the socket, like from the browser: notes, knobs, a fist, gone */
                    for (auto* n : Session::noteFx (*t)) n->deleteFromParent();
                    auto* h = se.addNoteFx (*t, notefx::HAND);
                    expect (h != nullptr && h->movers != nullptr && h->movers->target (0) != nullptr, "h4nd: HEIGHT has the synth's filter right away");
                    openPluginWindow (*h); wait (300);
                    auto& hub = **h->hub;
                    for (int i = 0; i < 40 && hub.port() == 0; ++i) wait (50);
                    expect (hub.port() > 0, "h4nd: it listens");
                    StreamingSocket sk; expect (sk.connect ("127.0.0.1", hub.port(), 1000), "h4nd: the browser gets through");
                    const String hello = "GET /h4nd HTTP/1.1\r\nHost: x\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nOrigin: https://swtdr34mz-afk.github.io\r\nSec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\nSec-WebSocket-Version: 13\r\n\r\n";
                    sk.write (hello.toRawUTF8(), (int) hello.getNumBytesAsUTF8()); wait (200);
                    char back[2048] {}; if (sk.waitUntilReady (true, 1000) == 1) sk.read (back, 2047, false);
                    expect (String (CharPointer_ASCII (back)).contains ("s3pPLMBiTxaQ9kYGzzhZRbK+xOo=") && hub.linked (notefx::HAND), "h4nd: the handshake");
                    auto hand = [&] (float x, float y, float fist, int fingers, int ms) {
                        for (int k = 0; k * 16 < ms; ++k)
                        {
                            String j = "{\"type\":\"frame\",\"t\":1,\"aspect\":1.7778,\"hands\":[{\"side\":\"R\",\"x\":" + String (x) + ",\"y\":" + String (y) + ",\"dist\":0.6,\"fist\":" + String (fist) + ",\"fingers\":" + String (fingers) + ",\"lm\":[";
                            static const float px[21] = { 0, -.05f, -.09f, -.12f, -.15f, -.035f, -.045f, -.05f, -.055f, 0, 0, 0, 0, .03f, .035f, .04f, .045f, .06f, .075f, .085f, .095f }, py[21] = { .25f, .2f, .13f, .07f, .02f, 0, -.1f, -.17f, -.23f, -.02f, -.13f, -.21f, -.28f, 0, -.1f, -.17f, -.23f, .04f, -.03f, -.08f, -.13f };
                            for (int i = 0; i < 21; ++i) j << (i ? "," : "") << String (0.25f + x * 0.5f + px[i], 3) << "," << String (0.75f - y * 0.4f + py[i] * (fist > 0.5f ? 0.4f : 1.0f), 3);
                            j << "]}]}";
                            const int n = (int) j.getNumBytesAsUTF8(); MemoryOutputStream o; o.writeByte ((char) 0x81);
                            o.writeByte ((char) (0x80 | 126)); o.writeByte ((char) (n >> 8)); o.writeByte ((char) (n & 255)); o.writeInt (0); o.write (j.toRawUTF8(), (size_t) n);
                            sk.write (o.getData(), (int) o.getDataSize()); wait (16);
                        } };
                    auto play = [&] { tracktion::MidiMessageArray m; std::vector<int> pl; h->player.render (hub, m, 0, false, &pl); return pl; };
                    auto cut = h->movers->target (0); const float home = cut->getCurrentNormalisedValue();
                    hand (0.3f, 0.9f, 0, 3, 900); const auto on = play(); const float up = cut->getCurrentNormalisedValue();
                    { Image img (Image::RGB, v.getWidth(), v.getHeight(), true); Graphics g (img); v.paintEntireComponent (g, true); FileOutputStream os (File::getCurrentWorkingDirectory().getChildFile ("h4nd.png")); os.setPosition (0); os.truncate(); PNGImageFormat().writeImageToStream (img, os); }
                    hand (0.3f, 0.1f, 0, 3, 900); const float down = cut->getCurrentNormalisedValue();
                    std::printf ("h4nd: filter %.2f, hand up %.2f, down %.2f, %d notes\n", home, up, down, (int) on.size());
                    expect (std::abs (up - 0.865f) < 0.03f && std::abs (down - 0.185f) < 0.03f, "h4nd: the height turns the filter");
                    const bool audio = h->player.held.load() == 3 || on.size() == 3; expect (audio, "h4nd: three fingers, three notes");
                    hand (0.3f, 0.12f, 1.0f, 0, 250); play(); hand (0.9f, 0.9f, 1.0f, 0, 500); play();
                    expect (std::abs (cut->getCurrentNormalisedValue() - down) < 0.04f && h->player.held.load() == 3, "h4nd: a fist holds everything");
                    wait (1500); play();
                    expect (std::abs (cut->getCurrentNormalisedValue() - home) < 0.01f && h->player.held.load() == 0, "h4nd: hand gone, the knob is back and nothing hangs");
                    expect (noteFxTest (v, "HAND GONE: BACK", 0, 0) && h->get ("stay") == 1, "h4nd: STAYS"); hand (0.5f, 0.7f, 0, 1, 600); wait (700); play();
                    expect (std::abs (cut->getCurrentNormalisedValue() - 0.695f) < 0.03f, "h4nd: it stays");
                    /* TURN THE KNOB */
                    te::AutomatableParameter* other = nullptr; for (auto* q : t->pluginList.getPlugins()) if (q->isSynth()) for (auto* a : q->getAutomatableParameters()) if (a != cut.get()) { other = a; break; }
                    h->movers->listen (2); wait (100); other->setNormalisedParameter (other->getCurrentNormalisedValue() > 0.5f ? 0.1f : 0.9f, sendNotification); wait (200);
                    expect (h->movers->listening < 0 && h->movers->target (2).get() == other, "h4nd: the knob you turn is the one");
                    auto keepState = h->state.createCopy(); h->movers->take (2); expect (h->movers->target (2) == nullptr, "h4nd: turn nothing"); h->restorePluginStateFromValueTree (keepState); expect (h->movers->target (2).get() == other, "h4nd: saved with the song");
                    expect (noteFxTest (v, "fits", 0, 0), "h4nd: every word fits");
                    expect (! se.noteFxToClip (*t) && h->isEnabled(), "h4nd: TO CLIP leaves it alone");
                    /* 3Y3 and T1LT on the same line */
                    auto say = [&] (const String& j) { const int n = (int) j.getNumBytesAsUTF8(); MemoryOutputStream o; o.writeByte ((char) 0x81); o.writeByte ((char) (0x80 | 126)); o.writeByte ((char) (n >> 8)); o.writeByte ((char) (n & 255)); o.writeInt (0); o.write (j.toRawUTF8(), (size_t) n); sk.write (o.getData(), (int) o.getDataSize()); };
                    for (int kd : { (int) notefx::LOOK, (int) notefx::TILT })
                    {
                        const bool eye = kd == notefx::LOOK; const String nm = notefx::kindName (kd);
                        auto need = [&] (bool c, const char* what) { expect (c, (nm + ": " + what).toRawUTF8()); };
                        h->setEnabled (false);
                        auto* x = se.addNoteFx (*t, kd); openPluginWindow (*x); wait (700);
                        need (x->movers->target (0) == cut && ! hub.linked (kd), "the first movement has the filter, nobody is there yet");
                        cut->setNormalisedParameter (0.5f, sendNotification);
                        auto play2 = [&] { tracktion::MidiMessageArray mm; std::vector<int> pl; x->player.render (hub, mm, 0, false, &pl); return pl; };
                        auto send = [&] (const String& more, int ms) { for (int k = 0; k * 33 < ms; ++k) { say (String ("{\"type\":\"") + (eye ? "look" : "tilt") + "\",\"v\":[0.9,0.6,0.7,0.2]" + more + "}"); wait (33); } };
                        send (eye ? ",\"chord\":-1,\"field\":2,\"fill\":0.6" : "", 800); play2();
                        need (hub.linked (kd) && std::abs (cut->getCurrentNormalisedValue() - 0.865f) < 0.03f, "it turns the filter");
                        send (eye ? ",\"chord\":3,\"field\":2,\"fill\":0.6,\"hum\":64" : ",\"pads\":5", 300); play2(); play2();
                        std::printf ("%s: %d notes held\n", nm.toRawUTF8(), x->player.held.load());
                        need (x->player.held.load() >= (eye ? 4 : 2), "it plays");
                        need (JSON::toString (x->words(), true).contains (eye ? "sus" : "notes"), "words for the page");
                        { Image img (Image::RGB, v.getWidth(), v.getHeight(), true); Graphics g (img); v.paintEntireComponent (g, true); FileOutputStream os (File::getCurrentWorkingDirectory().getChildFile (eye ? "3y3.png" : "t1lt.png")); os.setPosition (0); os.truncate(); PNGImageFormat().writeImageToStream (img, os); }
                        send (eye ? ",\"chord\":3,\"freeze\":true" : ",\"pads\":0,\"freeze\":true", 200); play2(); need (x->player.held.load() >= (eye ? 4 : 2), "FREEZE holds");
                        need (noteFxTest (v, "fits", 0, 0), "every word fits");
                        say (String ("{\"type\":\"") + (eye ? "look" : "tilt") + "\",\"on\":false}"); wait (1500); play2(); play2();
                        need (x->player.held.load() == 0 && std::abs (cut->getCurrentNormalisedValue() - 0.5f) < 0.02f, "gone: nothing hangs, the knob is back");
                        x->deleteFromParent(); wait (100);
                    }
                    h->setEnabled (true); openPluginWindow (*h); wait (200);
                    if (args.contains ("h4ndshot")) hand (0.45f, 0.8f, 0, 5, 1500);
                    else { sk.close(); wait (500); expect (! hub.linked (notefx::HAND), "h4nd: the browser is gone"); h->deleteFromParent(); wait (100); }
                }
                std::printf ("notefx: %s\n", selfTestFails == 0 ? "ok" : "FAILED");
                for (int k = 0; k < notefx::numKinds; ++k) if (args.contains ("nfx" + String (k)))
                {
                    for (auto* n : Session::noteFx (*t)) n->deleteFromParent();
                    if (k != 0) se.addNoteFx (*t, 0);
                    auto* n = se.addNoteFx (*t, k);
                    if (k == 4) { auto x = notefx::randomSteps (11); n->setSteps (x); }
                    if (k == notefx::TUNING && args.contains ("nfxmaqam")) n->setLibrary ("Maqam Rast (on C)");
                    if (k == 2) n->par[3]->setParameter (3.0f, sendNotification);
                    openPluginWindow (*n); wait (700);
                    if (args.contains ("nfxlane")) { noteFxTest (v, "VEL", 0, 0); wait (200); }
                }
            }
            if (args.contains ("secondlook"))   /* self-test (a user's report: "not all installed instruments appear"): a plugin that was only cut off gets one more look -
                                                   once per file and D4WN version. D4WN_NEW=<vst3>: put into the VST3 folder while D4WN runs, it must appear by itself */
            {
                auto dir = File::createTempFile ("look"); dir.createDirectory();
                auto a = dir.getChildFile ("A.vst3"), b = dir.getChildFile ("B.vst3"), pedal = dir.getChildFile ("pedal"), rec = dir.getChildFile ("rec");
                a.replaceWithText ("a"); b.replaceWithText ("b");
                KnownPluginList l; l.addToBlacklist (b.getFullPathName());
                pedal.replaceWithText (a.getFullPathName() + "\n");      /* D4WN was closed while it looked at A */
                expect (pluginscan::secondChance (l, pedal, rec, "1") == 2 && l.getBlacklistedFiles().isEmpty() && ! pedal.exists(), "secondlook: cut off and skipped ones come back");
                l.addToBlacklist (a.getFullPathName()); l.addToBlacklist (b.getFullPathName());
                expect (pluginscan::secondChance (l, pedal, rec, "1") == 0 && l.getBlacklistedFiles().size() == 2, "secondlook: only once, not at every start");
                a.setLastModificationTime (Time (2027, 0, 1, 0, 0));
                expect (pluginscan::secondChance (l, pedal, rec, "1") == 1 && ! l.getBlacklistedFiles().contains (a.getFullPathName()), "secondlook: an updated plugin is looked at again");
                expect (pluginscan::secondChance (l, pedal, rec, "2") == 1 && l.getBlacklistedFiles().isEmpty(), "secondlook: a new D4WN looks again");
                l.addToBlacklist (b.getFullPathName()); pluginscan::forgetSkipped (l, pedal, rec);
                expect (l.getBlacklistedFiles().isEmpty() && ! rec.exists(), "secondlook: the button forgets them all");
                dir.deleteRecursively();
                if (const File fresh (SystemStats::getEnvironmentVariable ("D4WN_NEW", "/none")); fresh.exists())
                {
                    auto wait = [] (int ms) { MessageManager::getInstance()->runDispatchLoopUntil (ms); };
                    wait (6000);
                    const auto to = File ("~/.vst3/SWTDR34MZ/SYNTHS").getChildFile (fresh.getFileName());
                    auto there = [&] { for (auto& d : v.session.swtdInstruments()) if (d.fileOrIdentifier.startsWith (to.getFullPathName())) return true; return false; };
                    expect (! there(), "secondlook: not there before");
                    to.getParentDirectory().createDirectory(); fresh.copyDirectoryTo (to);
                    v.backInFront();
                    for (int i = 0; i < 1500 && ! there(); ++i) wait (20);
                    expect (there(), "secondlook: installed while D4WN is open, it appears");
                    auto shelf = [&] { for (auto& d : v.session.swtdInstruments()) if (d.fileOrIdentifier.startsWith (to.getFullPathName())) return icons::shelfOf (d); return String ("-"); };
                    std::printf ("secondlook: on %s at first", shelf().toRawUTF8()); wait (6000); std::printf (", on %s after 6 s\n", shelf().toRawUTF8());
                    to.deleteRecursively();
                }
                if (const File pic (SystemStats::getEnvironmentVariable ("D4WN_PIC", "/none")); pic.getParentDirectory() != File ("/"))   /* the plugin window with two skipped ones */
                {
                    auto& kl = v.session.engine.getPluginManager().knownPluginList;
                    for (auto* n : { "ONE", "TWO" }) { auto f = File::getSpecialLocation (File::tempDirectory).getChildFile (String (n) + ".vst3"); f.create(); kl.addToBlacklist (f.getFullPathName()); }
                    auto w = makePluginFolders (v.session.engine, {}); w->setSize (900, 560);
                    pic.deleteFile(); FileOutputStream o (pic); PNGImageFormat().writeImageToStream (w->createComponentSnapshot (w->getLocalBounds()), o);
                    kl.clearBlacklistedFiles();
                }
                std::printf ("secondlook: %s\n", selfTestFails == 0 ? "ok" : "FAILED");
            }
            if (args.contains ("shelves"))   /* self-test: SYNTH, INSTR, DRUM, FX - who stands where (a few plugins made up) */
            {
                auto& list = v.session.engine.getPluginManager().knownPluginList;
                struct P { const char* name; const char* maker; const char* cat; bool inst; int want; };
                const P ps[] = { { "NACHTEULE", "swtdr34mz", "Instrument|Synth", true, 1 }, { "HEULSUSE", "swtdr34mz", "Instrument|Synth", true, 0 }, { "GRAIN PIANO", "swtdr34mz", "Instrument|Synth", true, 1 },
                                 { "PUSTEKUCHEN", "swtdr34mz", "Instrument|Synth", true, 1 }, { "HEILIGS BLECHLE", "swtdr34mz", "Instrument|Synth", true, 1 }, { "FL\xc3\x9cGELSCHLAG", "swtdr34mz", "Instrument|Synth", true, 1 },
                                 { "FLUEGELSCHLAG", "swtdr34mz", "Instrument|Synth", true, 1 }, { "KLAPPERSCHLANGE", "swtdr34mz", "Instrument|Drum", true, 1 }, { "SAITENSPRUNG", "swtdr34mz", "Instrument|Synth", true, 1 }, { "HEILANDZACK", "swtdr34mz", "Instrument|Synth", true, 1 }, { "HEISSE LUFT", "swtdr34mz", "Instrument|Synth", true, 1 }, { "KAVIAR", "swtdr34mz", "Instrument|Synth", true, 1 }, { "PEQUOD", "swtdr34mz", "Instrument|Synth", true, 1 },
                                 { "WUESTENWIND", "swtdr34mz", "Instrument|Synth", true, 1 }, { "W\xc3\x9cSTENWIND", "swtdr34mz", "Instrument|Synth", true, 1 },
                                 { "OASE", "swtdr34mz", "Instrument|Synth", true, 0 }, { "F1VE", "swtdr34mz", "Instrument|Synth", true, 0 }, { "DICHT", "swtdr34mz", "Instrument|Drum", true, 2 },
                                 { "DICHT", "swtdr34mz", "Synth", true, 2 }, { "HEXER", "swtdr34mz", "Synth", true, 2 }, { "PILSNER-23", "swtdr34mz", "Synth", true, 2 }, { "DAMPF", "swtdr34mz", "Synth", true, 2 },   /* (as Audio Units) */
                                 { "HERZRASEN", "swtdr34mz", "Instrument|Synth", true, 2 }, { "Some Grand", "Else", "Instrument|Piano", true, 1 }, { "Some Bass", "Else", "Instrument|Synth", true, 0 }, { "TIMEZONE", "swtdr34mz", "Fx|Reverb", false, 3 } };
                const char* const names[] = { "SYNTH", "INSTR", "DRUM", "FX" };
                bool ok = true; int uid = 991000;
                for (auto& p : ps)
                {
                    PluginDescription d;
                    d.name = d.descriptiveName = String::fromUTF8 (p.name); d.manufacturerName = p.maker; d.category = p.cat; d.isInstrument = p.inst;
                    d.pluginFormatName = "VST3"; d.fileOrIdentifier = "/none/" + d.name + ".vst3"; d.uniqueId = d.deprecatedUid = ++uid;
                    if (icons::shelfOf (d) != names[p.want]) { ok = false; std::printf ("shelves: %s stands on %s\n", p.name, icons::shelfOf (d).toRawUTF8()); }
                    if (args.contains ("shelfpic")) list.addType (d);
                }
                {   /* a user's report: after a scan of the Audio Units every plugin stood there twice. Ours once (the VST3), somebody else's both, and they say what they are */
                    const auto before = list.createXml();
                    auto put = [&] (const char* name, const char* maker, const char* format, const char* file, bool inst) { PluginDescription d; d.name = d.descriptiveName = name; d.manufacturerName = maker; d.isInstrument = inst; d.pluginFormatName = format; d.fileOrIdentifier = file; d.uniqueId = d.deprecatedUid = ++uid; list.addType (d); return d; };
                    put ("ZZOASE", "swtdr34mz", "AudioUnit", "AudioUnit:Synths/aumu,Zzoa,Swtd", true); const auto v3 = put ("ZZOASE", "swtdr34mz", "VST3", "/none/ZZOASE.vst3", true); put ("ZZOASE", "swtdr34mz", "LV2", "https://swtd/zzoase", true);
                    put ("ZZLONELY", "swtdr34mz", "AudioUnit", "AudioUnit:Synths/aumu,Zzlo,Swtd", true); put ("ZZHALL", "swtdr34mz", "AudioUnit", "AudioUnit:Effects/aufx,Zzha,Swtd", false); put ("ZZHALL", "swtdr34mz", "VST3", "/none/ZZHALL.vst3", false);
                    put ("Zzgrand", "Else", "AudioUnit", "AudioUnit:Synths/aumu,Zzgr,Else", true); put ("Zzgrand", "Else", "VST3", "/none/Zzgrand.vst3", true); put ("Zzbass", "Else", "AudioUnit", "AudioUnit:Synths/aumu,Zzba,Else", true);
                    auto of = [] (const Array<PluginDescription>& l, const String& n) { StringArray f; for (auto& d : l) if (d.name == n) f.add (d.pluginFormatName + ":" + Session::formatIfTwice (l, d)); f.sort (true); return f.joinIntoString (" "); };
                    auto& se = v.session;
                    expect (of (se.swtdInstruments(), "ZZOASE") == "VST3:" && of (se.swtdEffects(), "ZZHALL") == "VST3:" && of (se.swtdInstruments(), "ZZLONELY") == "AudioUnit:", ("shelves: one of ours is listed once, the VST3 if there is one (" + of (se.swtdInstruments(), "ZZOASE") + ")").toRawUTF8());
                    expect (of (se.otherInstruments(), "Zzgrand") == "AudioUnit:AU VST3:VST3" && of (se.otherInstruments(), "Zzbass") == "AudioUnit:", ("shelves: somebody else's twice, with its format (" + of (se.otherInstruments(), "Zzgrand") + ")").toRawUTF8());
                    PluginLibrary::get().setHidden (v3.createIdentifierString(), true); expect (of (se.swtdInstruments(), "ZZOASE") == "AudioUnit:", "shelves: the VST3 hidden by hand: the other one"); PluginLibrary::get().setHidden (v3.createIdentifierString(), false);
                    if (args.contains ("twicepic")) { se.changed(); v.showShelfTab (0); MessageManager::getInstance()->runDispatchLoopUntil (300); } else list.recreateFromXml (*before);
                }
                expect (ok, "shelves"); std::printf ("shelves: %s\n", ok ? "ok" : "FAILED");
                if (args.contains ("shelfpic")) { v.showShelfTab (args.contains ("shelf1") ? 1 : args.contains ("shelf2") ? 2 : args.contains ("shelf3") ? 3 : 0); v.session.changed(); MessageManager::getInstance()->runDispatchLoopUntil (300); }
            }
            if (args.contains ("panels"))   /* self-test: the panel's picture beside a menu and the shelf (PanelPics.h) - a list and pictures of its own, no web */
            {
                auto& se = v.session; auto& list = se.engine.getPluginManager().knownPluginList;
                const auto dir = File::getSpecialLocation (File::tempDirectory).getChildFile ("d4wn-panels-" + String (Random::getSystemRandom().nextInt (1000000)));
                dir.createDirectory();
                PanelPics::folder() = dir.getChildFile ("kept"); PanelPics::source() = dir.getFullPathName().replaceCharacter ('\\', '/') + "/hub.json";   /* (with / on Windows too, as an address) */
                auto wait = [] (auto&& there, int ms) { for (int i = 0; i < ms / 20 && ! there(); ++i) MessageManager::getInstance()->runDispatchLoopUntil (20); return there(); };
                auto picture = [&] (const String& f, int w, int h, Colour c)
                {
                    Image i (Image::RGB, w, h, true, SoftwareImageType()); { Graphics g (i); g.fillAll (c); }
                    dir.getChildFile (f).deleteFile(); FileOutputStream o (dir.getChildFile (f)); JPEGImageFormat().writeImageToStream (i, o);
                };
                auto hub = [&] (const String& v6)
                {
                    const auto at = dir.getFullPathName().replaceCharacter ('\\', '/') + "/";
                    dir.getChildFile ("hub.json").replaceWithText ("{ \"plugins\": ["
                        "{ \"id\": \"PROBLEM-6\", \"name\": \"PROBLEM 6\", \"image\": \"" + at + "six.jpg?v=" + v6 + "\", \"was\": [\"PROPHET-67\"] },"
                        "{ \"id\": \"FLUEGELSCHLAG\", \"name\": \"FL\\u00dcGELSCHLAG\", \"image\": \"" + at + "wing.jpg?v=1\" },"
                        "{ \"id\": \"GARGOYLE-VST\", \"name\": \"GARGOYLE\", \"image\": \"" + at + "none.jpg?v=1\" },"
                        "{ \"id\": \"BAD\", \"name\": \"BAD\", \"image\": \"/elsewhere/six.jpg\" } ], \"tools\": [ { \"id\": \"X\", \"name\": \"PROBLEM 6\", \"image\": \"" + at + "wing.jpg\" } ] }");
                };
                expect (PanelPics::keyOf (String::fromUTF8 ("FL\xc3\x9cGELSCHLAG")) == PanelPics::keyOf ("FLUEGELSCHLAG") && PanelPics::keyOf ("GARGOYLE VST") == PanelPics::keyOf ("Gargoyle")
                        && PanelPics::keyOf ("PROBLEM-6") == PanelPics::keyOf ("Problem 6") && PanelPics::keyOf ("PROBLEM 6") != PanelPics::keyOf ("PROBLEM 12"), "panels: one name, however it is written");
                picture ("six.jpg", 1600, 700, Colours::red); picture ("wing.jpg", 500, 900, Colours::blue); hub ("1");
                auto here = [] (const String& n) { return [n] { return PanelPics::get().of (n).isValid(); }; };
                expect (wait (here ("PROBLEM 6"), 5000) && wait (here ("PROPHET 67"), 5000) && wait (here ("FLUEGELSCHLAG"), 5000), "panels: the pictures come, by the old name too");
                { const auto i = PanelPics::get().of ("PROBLEM 6"); expect (i.getWidth() == 800 && i.getHeight() == 350 && i.getPixelAt (400, 100).getRed() > 200, "panels: small, and the right one"); }
                { const auto i = PanelPics::get().of ("FLUEGELSCHLAG"); expect (i.getHeight() == 540 && i.getWidth() == 300, "panels: a tall one"); }
                expect (! wait (here ("BAD"), 400) && ! wait (here ("GARGOYLE VST"), 400) && ! wait (here ("NOBODY"), 200), "panels: from elsewhere, not there, unknown: no picture");
                /* a new GUI: the next start shows the kept one at once and the new one right after; the old file is gone */
                delete &PanelPics::get(); delete &PanelCard::get();
                picture ("six.jpg", 1600, 700, Colours::lime); hub ("2");
                expect (wait (here ("PROBLEM 6"), 5000), "panels: after a new start");
                expect (wait ([] { return PanelPics::get().of ("PROBLEM 6").getPixelAt (400, 100).getGreen() > 200; }, 5000), "panels: a new GUI brings its new picture");
                expect (PanelPics::folder().getNumberOfChildFiles (File::findFiles, "PROBLEM-6_*") == 1, "panels: the picture before is gone");
                /* no list, no web: what is kept still shows */
                delete &PanelPics::get(); dir.getChildFile ("hub.json").deleteFile();
                expect (wait (here ("PROBLEM 6"), 5000), "panels: offline, from what is kept");
                /* beside it, never over it, never off the screen */
                using R = Rectangle<int>; const R scr (0, 0, 1920, 1040);
                expect (PanelCard::place ({ 300, 100, 200, 600 }, scr, 400, 200, 300) == R (508, 200, 400, 200) && PanelCard::place ({ 1700, 0, 220, 1040 }, scr, 400, 200, 10) == R (1292, 4, 400, 200)
                        && PanelCard::place ({ 300, 100, 200, 900 }, scr, 400, 200, 1030).getBottom() == 1036 && PanelCard::place ({ 100, 0, 1700, 900 }, scr, 400, 200, 100).isEmpty(), "panels: where it stands");
                /* the real menu: lit by the arrow keys, the picture stands beside it; closed: gone */
                int uid = 993000;
                auto known = [&] (const String& name, const String& maker)
                {
                    PluginDescription d; d.name = d.descriptiveName = name; d.manufacturerName = maker; d.category = "Instrument|Synth"; d.isInstrument = true;
                    d.pluginFormatName = "VST3"; d.fileOrIdentifier = dir.getChildFile (name + ".vst3").getFullPathName(); d.uniqueId = d.deprecatedUid = ++uid; list.addType (d); return d;
                };
                const auto six = known ("PROBLEM 6", "swtdr34mz"); const auto theirs = known ("FLUEGELSCHLAG", "Else");
                { const auto i = PanelPics::get().of ("4AM"); expect (i.getWidth() == 800 && i.getHeight() == 320, "panels: 4AM draws its own"); }
                expect (hasPanelPic (six) && ! hasPanelPic (theirs) && ! hasPanelPic (Session::noteFxDesc (0)), "panels: only our plugins have one");
                if (args.contains ("panelspic"))   /* with real pictures: D4WN_PANELS=<a hub.json>; the menu and its picture as a file each */
                {
                    delete &PanelPics::get(); PanelPics::folder() = dir.getChildFile ("real"); PanelPics::source() = SystemStats::getEnvironmentVariable ("D4WN_PANELS", {});
                    for (auto& n : StringArray::fromTokens ("KONSEQUENT 73,DICHT,TRAUERKLOSS,SZPIEG,HEILANDZACK,COLLAPSE", ",", {})) known (n, "swtdr34mz");
                }
                /* a menu stays open only over a program that is in front: a window with the keyboard (no title bar: JUCE on Linux closes menus when such a window is moved) */
                Component front; front.setBounds (20, 20, 120, 60); front.setWantsKeyboardFocus (true); front.addToDesktop (0); front.setVisible (true); front.toFront (true);
                wait ([&] { front.grabKeyboardFocus(); return front.hasKeyboardFocus (false) && Process::isForegroundProcess(); }, 2000);
                if (args.contains ("panelspic")) std::printf ("panels: in front %d, focus %d\n", (int) Process::isForegroundProcess(), (int) front.hasKeyboardFocus (false));
                if (args.contains ("panelspic")) { const auto u = SystemStats::getEnvironmentVariable ("D4WN_WEB", {}); if (u.isNotEmpty()) std::printf ("panels: web %d, %s: %d characters\n", (int) webThere(), u.toRawUTF8(), webThere() ? URL (u).readEntireTextStream().length() : 0); }
                String took;
                v.showInstrumentMenu ([&] (const PluginDescription* d) { took = d != nullptr ? d->name : String ("4AM"); });
                MessageManager::getInstance()->runDispatchLoopUntil (300);
                auto menu = []() -> Component* { auto& d = Desktop::getInstance(); for (int i = d.getNumComponents(); --i >= 0;) if (auto* c = d.getComponent (i); c->getName() == "menu" || dynamic_cast<PopupMenu::CustomComponent*> (c->getChildComponent (0)) != nullptr) return c; return Component::getCurrentlyModalComponent(); };
                Component::SafePointer<Component> m (menu());
                expect (m != nullptr, "panels: the menu is open");
                bool shown = false;
                for (int k = 0; k < 12 && m != nullptr && ! shown; ++k)
                {
                    m->keyPressed (KeyPress (KeyPress::downKey));
                    m->createComponentSnapshot (m->getLocalBounds());   /* (it is painted as on a screen) */
                    if (m != nullptr) shown = wait ([] { return PanelCard::get().showing() == "PROBLEM 6"; }, 700);
                    if (PanelCard::get().showing().isNotEmpty() && args.contains ("panelspic"))
                        for (auto& [c, f] : { std::pair<Component*, String> (m.getComponent(), "menu"), std::pair<Component*, String> (&PanelCard::get(), PanelCard::get().showing()) })
                        { File o ("/tmp/panels-" + f + ".png"); o.deleteFile(); FileOutputStream out (o); PNGImageFormat().writeImageToStream (c->createComponentSnapshot (c->getLocalBounds(), true, 2.0f), out); }
                }
                expect (m != nullptr, "panels: the menu stays open");
                expect (shown, "panels: the lit plugin's picture");
                if (shown)   /* the card really shows the picture (lime), drawn as on the screen and in software */
                {
                    auto& c = PanelCard::get();
                    const auto snap = SoftwareImageType().convert (c.createComponentSnapshot (c.getLocalBounds()));
                    Image soft (Image::RGB, c.getWidth(), c.getHeight(), true, SoftwareImageType()); { Graphics g (soft); c.paintEntireComponent (g, false); }
                    const auto a = snap.getPixelAt (snap.getWidth() / 2, snap.getHeight() / 2), b = soft.getPixelAt (soft.getWidth() / 2, soft.getHeight() / 2);
                    std::printf ("panels: card %dx%d, screen %s, software %s\n", c.getWidth(), c.getHeight(), a.toDisplayString (false).toRawUTF8(), b.toDisplayString (false).toRawUTF8());
                    expect (a.getGreen() > 200 && a.getRed() < 120, "panels: the card shows the picture (as on the screen)");
                    expect (b.getGreen() > 200 && b.getRed() < 120, "panels: the card shows the picture (software)");
                   #if JUCE_WINDOWS   /* and what really stands on the screen: a snapshot was right while the screen stayed empty (up to 11.3) */
                    MessageManager::getInstance()->runDispatchLoopUntil (600);
                    const int real = d4wnColourOnScreen (c.getWindowHandle());
                    std::printf ("panels: on the real screen %06x\n", real);
                    expect (real != -1 && ((real >> 8) & 255) > 200 && (real >> 16) < 120, "panels: the picture is on the real screen");
                   #endif
                }
                if (args.contains ("panelspic")) { File o ("/tmp/panels-screen.txt"); o.replaceWithText ((m != nullptr ? m->getScreenBounds().toString() : String()) + "\n" + PanelCard::get().getScreenBounds().toString()); ChildProcess c; c.start ("import -window root /tmp/panels-screen.png"); c.waitForProcessToFinish (8000); }
                if (shown && m != nullptr) expect (! PanelCard::get().getScreenBounds().intersects (m->getScreenBounds()), "panels: beside the menu, not over it");
                if (m != nullptr) m->keyPressed (KeyPress (KeyPress::returnKey));
                expect (wait ([&] { return took.isNotEmpty(); }, 2000) && took == "PROBLEM 6", ("panels: RETURN takes it: " + took).toRawUTF8());
                expect (wait ([] { return PanelCard::get().showing().isEmpty(); }, 2000), "panels: gone with the menu");
                PanelPics::source().clear();
                std::printf ("panels: %s\n", selfTestFails == 0 ? "ok" : "FAILED");
                dir.deleteRecursively();
            }
            if (args.contains ("cards"))   /* self-test: a plugin says itself what it is (Card.h) - plugins made up, with a card in their bundle */
            {
                auto& se = v.session; auto& list = se.engine.getPluginManager().knownPluginList;
                const auto dir = File::getSpecialLocation (File::tempDirectory).getChildFile ("d4wn-cards-" + String (Random::getSystemRandom().nextInt (1000000)));
                int uid = 992000;
                auto write = [&] (const String& name, const String& json, int64 when = 0)
                {
                    const auto f = dir.getChildFile (name + ".vst3/Contents/Resources/swtd-card.json");
                    f.getParentDirectory().createDirectory(); f.replaceWithText (json);
                    if (when != 0) f.setLastModificationTime (Time (when));
                };
                auto known = [&] (const String& name, bool inst, const String& maker = "swtdr34mz", bool inner = false)
                {
                    PluginDescription d; d.name = d.descriptiveName = name; d.manufacturerName = maker; d.category = inst ? "Instrument|Synth" : "Fx"; d.isInstrument = inst;
                    d.pluginFormatName = "VST3"; d.fileOrIdentifier = dir.getChildFile (name + ".vst3" + (inner ? "/Contents/x86_64-linux/" + name + ".so" : String())).getFullPathName(); d.uniqueId = d.deprecatedUid = ++uid;
                    list.addType (d); return d;
                };
                auto json = [] (const String& shelf, const String& kind, const String& code, const String& pitch, const String& more = {})
                { return "{ \"swtdCard\": 1, \"shelf\": \"" + shelf + "\", \"kind\": \"" + kind + "\", \"tile\": { \"code\": \"" + code + "\", \"name\": \"" + code + " TILE\", \"body\": \"#102030\", \"accent\": \"#a0b0c0\" }, \"pitch\": \"" + pitch + "\"" + more + " }"; };
                write ("TESTFLOETE", json ("INSTR", "wind", "TFL", "mpe-switch", ", \"tip\": { \"roles\": [\"lead\"], \"genres\": [\"weird\"], \"text\": \"TESTFLOETE sings.\" }, \"later\": [1, 2]"));
                write ("TESTCHOR", json ("VOICES", "voice", "CHO", "none"));
                write ("TESTTROMMEL", json ("DRUM", "drums", "TRO", "none", ", \"beat\": true"));
                write ("TESTPEDAL", json ("PEDALS", "effect", "PDL", "none"));
                write ("TESTKAPUTT", "{ \"swtdCard\": 1, \"shelf\": ");
                write ("OASE", json ("INSTR", "pad", "XX", "bend"));         /* a card counts before the old lists */
                write ("FREMD", json ("VOICES", "voice", "FRE", "none"));    /* somebody else's plugin: not ours to read */
                const auto fl = known ("TESTFLOETE", true), ch = known ("TESTCHOR", true, "swtdr34mz", true), tr = known ("TESTTROMMEL", true), pe = known ("TESTPEDAL", false), ka = known ("TESTKAPUTT", true), oa = known ("OASE", true), fr = known ("FREMD", true, "Else"), oh = known ("HERZRASEN", true);
                expect (se.readCards(), "cards: read"); expect (! se.readCards(), "cards: nothing new, nothing to do");
                expect (icons::shelfOf (fl) == "INSTR" && icons::shelfOf (ch) == "VOICES" && icons::shelfOf (tr) == "DRUM" && icons::shelfOf (pe) == "PEDALS", "cards: the shelves");
                expect (icons::shelfOf (ka) == "SYNTH" && card::of ("TESTKAPUTT") == nullptr, "cards: one that cannot be read is no card");
                expect (icons::shelfOf (fr) == "SYNTH" && card::of ("FREMD") == nullptr, "cards: only ours");
                expect (icons::shelfOf (oh) == "DRUM" && icons::code ("HERZRASEN") == "HZR" && Session::isLinkMachine ("HERZRASEN"), "cards: without one it is as before");
                expect (icons::shelfOf (oa) == "INSTR" && icons::code ("OASE") == "XX" && card::fits ("OASE") == microtune::Fits::MONO, "cards: the card counts before the list");
                expect (icons::code ("TESTFLOETE") == "TFL" && icons::shortName ("TESTFLOETE") == "TFL TILE" && icons::lookOf ("TESTFLOETE", false).accent == 0xffa0b0c0u, "cards: the tile");
                expect (card::fits ("TESTFLOETE") == microtune::Fits::SWITCH && card::fits ("TESTCHOR") == microtune::Fits::NOBEND, "cards: the bend");
                expect (Session::isLinkMachine ("TESTTROMMEL") && ! Session::isLinkMachine ("TESTFLOETE"), "cards: the BEAT machine");
                v.showInstruments();      /* (another test may run beside this one, with the same settings, and have the CONTROL ROOM open) */
                se.changed(); MessageManager::getInstance()->runDispatchLoopUntil (300);
                expect (v.shelfTabs() == StringArray ({ "SYNTH", "INSTR", "DRUM", "PEDALS", "VOICES", "FX" }), ("cards: a shelf for what is new: " + v.shelfTabs().joinIntoString (" ")).toRawUTF8());
                {   /* found by SCAN FOR NEW, nobody asks for its card: it stands where it belongs anyway. The second one's card comes later than the plugin */
                    write ("TESTGEIGE", json ("INSTR", "strings", "GEI", "mpe"));
                    const auto ge = known ("TESTGEIGE", true), sp = known ("TESTSPAET", true);
                    MessageManager::getInstance()->runDispatchLoopUntil (900);
                    expect (icons::shelfOf (ge) == "INSTR" && icons::shelfOf (sp) == "SYNTH", "cards: a new plugin's card is read by itself");
                    write ("TESTSPAET", json ("INSTR", "strings", "SPT", "mpe"));
                    MessageManager::getInstance()->runDispatchLoopUntil (2600);
                    expect (icons::shelfOf (sp) == "INSTR", "cards: a card that lands after its plugin");
                }
                /* an update of the plugin: the same file, another card */
                write ("TESTCHOR", json ("INSTR", "voice", "CH2", "mpe"), Time::currentTimeMillis() + 5000);
                expect (se.readCards() && icons::code ("TESTCHOR") == "CH2", "cards: read again after an update");
                MessageManager::getInstance()->runDispatchLoopUntil (300);
                expect (! v.shelfTabs().contains ("VOICES") && v.shelfTabs().contains ("PEDALS"), "cards: an empty shelf goes");
                write ("TESTCHOR", json ("VOICES", "voice", "CHO", "none"), Time::currentTimeMillis() + 9000); se.readCards();
                MessageManager::getInstance()->runDispatchLoopUntil (300); v.showShelfTab (String (args.contains ("cardspic2") ? "INSTR" : "VOICES"));
                if (const auto real = SystemStats::getEnvironmentVariable ("D4WN_CARD", {}); real.isNotEmpty())   /* a real plugin with a card */
                {
                    const auto got = se.scanPluginFiles ({ File (real) });
                    expect (! got.isEmpty() && card::of (got[0].name) != nullptr, "cards: the real plugin has one");
                    if (! got.isEmpty())
                        std::printf ("cards: %s: shelf %s, code %s, pitch %d, %s\n", got[0].name.toRawUTF8(), icons::shelfOf (got[0]).toRawUTF8(), icons::code (got[0].name).toRawUTF8(), (int) card::fits (got[0].name),
                                     card::of (got[0].name) != nullptr ? card::of (got[0].name)->tip.toRawUTF8() : "");
                    MessageManager::getInstance()->runDispatchLoopUntil (500);
                    if (! got.isEmpty()) v.showShelfTab (icons::shelfOf (got[0]));
                }
                std::printf ("cards: %s\n", selfTestFails == 0 ? "ok" : "FAILED");
                dir.deleteRecursively();
            }
            if (args.contains ("zoomhint")) { MainView::hintForced = 2; MessageManager::getInstance()->runDispatchLoopUntil (300); }
            if (args.contains ("autoself"))   /* self-test (a user's report): the machine moves its own knob while the song plays - the automation stays, nothing is
                                                 written, no other lane shows; a hand still wins. D4WN_MOVER=<vst3> */
            {
                auto& se = v.session; auto& ed = *se.edit;
                auto wait = [] (int ms) { MessageManager::getInstance()->runDispatchLoopUntil (ms); };
                OwnedArray<PluginDescription> found; auto& pm = engine->getPluginManager();
                for (auto* f : pm.pluginFormatManager.getFormats()) if (f->getName() == "VST3") pm.knownPluginList.scanAndAddFile (SystemStats::getEnvironmentVariable ("D4WN_MOVER", {}), true, found, *f);
                expect (! found.isEmpty(), "autoself: a plugin");
                if (! found.isEmpty())
                {
                    se.addTrack (found[0]); wait (1500);
                    if (args.contains ("oldway")) te::d4wnHand = nullptr;   /* as it was before: everything counts as a hand */
                    te::AudioTrack* t = nullptr; te::ExternalPlugin* x = nullptr;   /* (a drum machine lands on BEAT) */
                    for (auto* tt : se.tracks()) for (auto* p : tt->pluginList.getPlugins()) if (auto* q = dynamic_cast<te::ExternalPlugin*> (p)) { x = q; t = tt; }
                    struct K { AudioProcessorParameter* q; te::AutomatableParameter* a; };
                    std::vector<K> ks;
                    if (x == nullptr) { std::printf ("autoself: FAILED, no plugin on a track\n"); return; }
                    for (auto* a : x->getAutomatableParameters())
                        for (auto* q : x->getAudioPluginInstance()->getParameters())
                            if (q->getName (1024) == a->getParameterName() && ! q->isDiscrete() && ! q->getName (40).startsWith ("MIDI") && ! q->getName (40).containsIgnoreCase ("bypass")) { ks.push_back ({ q, a }); break; }
                    expect (ks.size() > 4, "autoself: knobs");
                    auto& A = ks[1]; auto& B = ks[3];
                    auto& cv = A.a->getCurve();
                    cv.addPoint (te::TimePosition(), 0.2f, 0.0f, nullptr); cv.addPoint (te::TimePosition::fromSeconds (60.0), 0.25f, 0.0f, nullptr);
                    t->state.setProperty ("d4wnAuto", true, nullptr);
                    t->state.setProperty ("d4wnAutoPlug", x->itemID.toString(), nullptr); t->state.setProperty ("d4wnAutoParam", A.a->paramID, nullptr);
                    bool ok = true; auto check = [&] (bool c, const char* what) { if (! c) { ok = false; std::printf ("autoself: FAILED %s\n", what); } };
                    auto& tr = ed.getTransport(); auto& arm = ed.getAutomationRecordManager();
                    for (bool writing : { false, true })
                    {
                        arm.setWritingAutomation (writing); se.surfaceTick();
                        tr.looping = false; tr.setPosition ({}); tr.play (false); wait (700);
                        for (int i = 0; i < 12; ++i) { A.q->setValueNotifyingHost (0.9f - 0.01f * i); B.q->setValueNotifyingHost (i % 2 ? 0.7f : 0.4f); wait (60); }
                        wait (300);
                        check (! cv.bypass.get(), "the knob's automation is still on");
                        check (std::abs (A.q->getValue() - 0.2f) < 0.03f, "the plugin's knob follows the automation");
                        check (std::abs (B.a->getCurrentNormalisedValue() - 0.7f) < 0.02f, "a knob without automation shows what the plugin did");
                        tr.stop (false, false); wait (500);
                        check (cv.getNumPoints() == 2 && std::abs (cv.getPointValue (0) - 0.2f) < 0.001f, "its points are untouched");
                        check (B.a->getCurve().getNumPoints() == 0, "nothing is written by itself");
                        check (t->state["d4wnAutoParam"].toString() == A.a->paramID, "the lane stays on the knob picked");
                    }
                    auto hand = [&] (K& k, float to) { k.q->beginChangeGesture(); for (int i = 0; i < 10; ++i) { k.q->setValueNotifyingHost (to * (0.5f + 0.05f * (i + 1))); wait (50); } k.q->endChangeGesture(); wait (200); };
                    arm.setWritingAutomation (true); se.surfaceTick(); tr.setPosition ({}); tr.play (false); wait (500); hand (B, 0.8f); tr.stop (false, false); wait (500);
                    check (B.a->getCurve().getNumPoints() > 2, "AUTO on: a hand on the knob is written");
                    arm.setWritingAutomation (false); se.surfaceTick(); hand (A, 0.8f);
                    check (cv.bypass.get() && t->state["d4wnAutoParam"].toString() == A.a->paramID, "AUTO off: a hand on the knob wins over its automation");
                    expect (ok, "autoself"); std::printf ("autoself: %s (%s)\n", ok ? "ok" : "FAILED", found[0]->name.toRawUTF8());
                }
            }
            if (args.contains ("mixer2"))   /* the mixer's channels: fold, width, move, the FX channels by the MASTER; PRE is heard and made only when used */
            {
                auto& se = v.session;
                se.setUiSetting ("mix.pre", 0); se.setUiSetting ("mix.wave", args.contains ("waveasked") ? 2 : 1);
                for (auto& x : v.mixer().selfCheck()) expect (false, ("MIXER: " + x).toRawUTF8());
                auto* t = se.addAudioTrack(); t->setName ("VOICE");
                ChannelRows r (se); r.pre ([t] { return t; }, [] { return true; });
                expect (r.rows.size() == 5 && se.preOf (t) == nullptr, "PRE: nothing is made before it is used");
                for (auto& row : r.rows) { expect (! row.on(), "PRE: off at first"); ignoreUnused (row.value(), row.get()); }
                expect (se.preOf (t) == nullptr, "PRE: looking at it makes nothing");
                r.rows[0].set (0.75f);
                auto* pre = se.preOf (t);
                expect (pre != nullptr && std::abs (pre->par[0]->getCurrentValue() - 12.0f) < 0.1f && Session::isHiddenPlugin (*pre), "PRE: GAIN +12, not among the inserts");
                expect (t->pluginList.indexOf (pre) < t->pluginList.indexOf (se.eqOf (t)), "PRE: in front of the channel's EQ");
                r.toggle (0); expect (! r.rows[0].on(), "PRE: off"); r.toggle (0); expect (std::abs (pre->par[0]->getCurrentValue() - 12.0f) < 0.1f, "PRE: on again where it was");
                const double sr = 48000.0;
                auto wav = File::getCurrentWorkingDirectory().getChildFile ("pre-dry.wav"); wav.deleteFile();
                { AudioBuffer<float> b (1, 48000); for (int i = 0; i < 48000; ++i) b.setSample (0, i, 0.05f * (float) std::sin (i * MathConstants<double>::twoPi * 1000.0 / sr));
                  if (std::unique_ptr<AudioFormatWriter> w (WavAudioFormat().createWriterFor (wav.createOutputStream().release(), sr, 1, 24, {}, 0)); w != nullptr) w->writeFromAudioSampleBuffer (b, 0, 48000); }
                auto rms = [] (const File& f) { AudioFormatManager fm; fm.registerBasicFormats(); std::unique_ptr<AudioFormatReader> rd (fm.createReaderFor (f)); if (rd == nullptr) return 1.0e-9f; AudioBuffer<float> x (2, 24000); rd->read (&x, 0, 24000, 20000, true, true); return x.getRMSLevel (0, 0, 24000); };
                String what;
                auto out = se.printedFile (*t, wav, what); const float up = Decibels::gainToDecibels (rms (out) / rms (wav)); out.deleteFile();
                pre->par[PrePlugin::MID]->setParameter (-6.0f, sendNotification);
                out = se.printedFile (*t, wav, what); const float eqd = Decibels::gainToDecibels (rms (out) / rms (wav)); out.deleteFile();
                pre->par[PrePlugin::GATE]->setParameter (-10.0f, sendNotification);
                out = se.printedFile (*t, wav, what); const float gated = Decibels::gainToDecibels (rms (out) / rms (wav)); out.deleteFile(); wav.deleteFile();
                std::printf ("pre: gain %.2f, with MID -6 %.2f, gated %.1f dB\n", up, eqd, gated);
                expect (std::abs (up - 12.0f) < 0.1f && std::abs (eqd - 6.0f) < 0.2f && gated < -30.0f, "PRE: gain, EQ and gate are heard");
                pre->par[PrePlugin::GATE]->setParameter (PrePlugin::gateOff, sendNotification);
                if (args.contains ("preopen")) se.setUiSetting ("mix.pre", 1);
                                if (args.contains ("foldone")) { se.tracks()[2]->state.setProperty ("d4wnFold", true, nullptr); se.tracks()[1]->state.setProperty ("d4wnWide", 1.5f, nullptr); if (auto* rv = se.returnTrack (1, false)) rv->state.setProperty ("d4wnFold", true, nullptr); }
                se.changed(); MessageManager::getInstance()->runDispatchLoopUntil (300); v.mixer().resized();
                if (args.contains ("addopen")) v.mixer().openAdder();
                v.mixer().demoWave();
            }
            if (args.contains ("city"))   /* the window: whole, and it lives */
            {
                expect (CityWindow::check().isEmpty(), "CITY: the baked pictures");
                if (args.contains ("citysound")) v.mixer().demoMeters();
                if (args.contains ("cityleft")) v.mixer().cityLook (-1, 0, false);
                v.mixer().cityAfter (30.0);
                if (args.contains ("citystorm")) { v.mixer().cityLook (0, 0, true); v.mixer().cityAfter (1.25); }
                if (args.contains ("cityfly")) { v.mixer().cityFly(); v.mixer().cityAfter (4.0); }
                if (args.contains ("citycars"))      /* pictures of eight of them, one after the other */
                    for (int i = 0; i < 8; ++i)
                    {
                        v.mixer().cityFly(); v.mixer().cityAfter (3.0 + i % 3 * 2.5);
                        File f ("/tmp/film/car" + String (i) + ".png"); f.getParentDirectory().createDirectory(); f.deleteFile();
                        PNGImageFormat png; if (auto os = f.createOutputStream()) png.writeImageToStream (v.mixer().createComponentSnapshot (v.mixer().cityArea(), true, 1.0f), *os);
                        v.mixer().cityAfter (75.0);
                    }
                {   /* dark, but a city; and quick to paint (here without a graphics card) */
                    const auto r = v.mixer().cityArea();
                    if (! r.isEmpty() && ! args.contains ("citystorm") && ! args.contains ("citysound"))
                    {
                        const double t0 = Time::getMillisecondCounterHiRes(); Image im;
                        for (int i = 0; i < 10; ++i) im = v.mixer().createComponentSnapshot (r, true, 1.0f);
                        const double ms = (Time::getMillisecondCounterHiRes() - t0) / 10.0; double sum = 0, bright = 0; int n = 0;
                        for (int y = 0; y < im.getHeight(); y += 3) for (int x = 0; x < im.getWidth(); x += 3) { const double b = im.getPixelAt (x, y).getPerceivedBrightness() * 255.0; sum += b; bright += b > 110 ? 1 : 0; ++n; }
                        std::printf ("CITY: %d x %d, brightness %.1f of 255, %.1f %% bright, %.1f ms a picture\n", im.getWidth(), im.getHeight(), sum / n, 100.0 * bright / n, ms);
                        expect (sum / n < 30.0 && bright / n < 0.05, "CITY: it is night out there"); expect (sum / n > 8.0, "CITY: somebody is awake");
                    }
                }
                if (auto* gate = v.mixer().masterGate(); gate != nullptr && args.contains ("gatefilm"))      /* the window into the mastering room: resting, a song, the mouse on it */
                {
                    gate->warm(); double took = 0; int beatAt = 0;
                    for (int i = 0; i < 300; ++i)
                    {
                        if (i >= 110 && i < 260 && (beatAt = (i - 110) % 15) < 15) gate->feed (jmax (0.85f * std::pow (1.0f - (float) beatAt / 15.0f, 2.0f), beatAt == 7 ? 0.55f : 0.25f));
                        gate->hover (i >= 190 && i < 280, 20.0f + 100.0f * (0.5f + 0.5f * (float) std::sin ((i - 190) * 0.07)));
                        gate->step (1.0f / 30.0f);
                        auto im = gate->createComponentSnapshot (gate->getLocalBounds(), true, 2.0f);
                        const double t0 = Time::getMillisecondCounterHiRes(); gate->draw(); took += Time::getMillisecondCounterHiRes() - t0;
                        im = gate->createComponentSnapshot (gate->getLocalBounds(), true, 2.0f);
                        File f ("/tmp/gate/" + String (i).paddedLeft ('0', 4) + ".png"); f.getParentDirectory().createDirectory(); f.deleteFile();
                        if (auto os = f.createOutputStream()) PNGImageFormat().writeImageToStream (im, *os);
                    }
                    std::printf ("gate: %.2f ms a picture\n", took / 300.0);
                }
                if (args.contains ("cityfilm"))      /* a film of the mixer, frame by frame */
                    for (int i = 0; i < 168; ++i)
                    {
                        if (args.contains ("citylook")) v.mixer().cityLook ((float) -std::cos (i * 0.037), 0, i == 84);
                        if (args.contains ("cityfly") && i == 44) v.mixer().cityFly();
                        v.mixer().cityAfter (0.05); v.mixer().cityAfter (0.034);
                        auto im = v.createComponentSnapshot (v.getLocalBounds(), true, 0.668f);
                        File f ("/tmp/film/" + String (i).paddedLeft ('0', 4) + ".jpg"); f.getParentDirectory().createDirectory(); f.deleteFile();
                        JPEGImageFormat j; j.setQuality (0.93f); if (auto os = f.createOutputStream()) j.writeImageToStream (im, *os);
                    }
            }
            if (args.contains ("duel")) { v.demoDuel(); const auto bad = v.checkMastering(); if (bad.isNotEmpty()) std::printf ("mastering: %s\n", bad.toRawUTF8()); expect (bad.isEmpty(), "MASTERING: six lit machines, nothing overlaps in any window"); }
            if (args.contains ("scanstress"))   /* self-test (a user's report): a folder full of plugins that crash, quit, throw or hang while they are looked at.
                                                  D4WN_BAD=<folder>, D4WN_GOOD=<vst3> */
            {
                auto& pm = engine->getPluginManager();
                AudioPluginFormat* fmt = nullptr; for (auto* f : pm.pluginFormatManager.getFormats()) if (f->getName() == "VST3") fmt = f;
                const auto bad = SystemStats::getEnvironmentVariable ("D4WN_BAD", {}), good = SystemStats::getEnvironmentVariable ("D4WN_GOOD", {});
                const auto files = fmt->searchPathsForPlugins (FileSearchPath (bad), true, false);
                pm.knownPluginList.clear(); pm.knownPluginList.clearBlacklistedFiles();
                std::atomic<int> looked { 0 }, goodFound { 0 }; std::atomic<bool> done { false };
                std::thread th ([&] {
                    for (auto& f : files)
                    {
                        OwnedArray<PluginDescription> r; pm.knownPluginList.scanAndAddFile (f, false, r, *fmt); ++looked;
                        if (looked % 4 == 0) { OwnedArray<PluginDescription> g; pm.knownPluginList.scanAndAddFile (good, false, g, *fmt); goodFound += g.isEmpty() ? 0 : 1; }
                    }
                    pm.knownPluginList.scanFinished(); done = true; });
                const auto t0 = Time::getMillisecondCounter();
                while (! done && Time::getMillisecondCounter() - t0 < 240000) MessageManager::getInstance()->runDispatchLoopUntil (50);
                expect (done, "scanstress: the scan came to its end");
                if (done) th.join(); else th.detach();
                expect (goodFound == files.size() / 4, "scanstress: the good plugin was found every time");
                std::printf ("scanstress: %s - %d bad ones looked at, the good one found %d of %d times, %.0f s\n", selfTestFails == 0 ? "ok" : "FAILED", looked.load(), goodFound.load(), files.size() / 4, (Time::getMillisecondCounter() - t0) / 1000.0);
            }
            if (args.contains ("machines"))   /* self-test (a user's report): several drum machines at once. D4WN_MACHINES=<vst3>:<vst3> */
            {
                auto& se = v.session; auto wait = [] (int ms) { MessageManager::getInstance()->runDispatchLoopUntil (ms); };
                OwnedArray<PluginDescription> found; auto& pm = engine->getPluginManager();
                for (auto& f : StringArray::fromTokens (SystemStats::getEnvironmentVariable ("D4WN_MACHINES", {}), ":", ""))
                    for (auto* fm : pm.pluginFormatManager.getFormats()) if (fm->getName() == "VST3") pm.knownPluginList.scanAndAddFile (f, true, found, *fm);
                expect (found.size() >= 2, "machines: two plugins");
                if (found.size() >= 2)
                {
                    auto* kitRack = se.beatTrack();                       /* the self-test's groove is in it: not free */
                    auto* a = se.addTrack (found[0]); wait (1200);
                    auto* b = se.addTrack (found[1]); wait (1200);
                    auto pluginOf = [] (te::AudioTrack* t) { for (auto* p : t->pluginList) if (p->isSynth()) return p->getName(); return String ("-"); };
                    auto steps = [&] (te::AudioTrack* t) { String o; for (auto* c : t->getClips()) if (auto* sc = dynamic_cast<te::StepClip*> (c)) { o << sc->getChannels().size() << "/" << (int) sc->isMuted() << ":";
                                                           for (int ch = 0; ch < sc->getChannels().size(); ++ch) o << sc->getPattern (0).getChannel (ch).toString (16) << ","; } return o; };
                    expect (se.rackCount() == 3 && a != b && a != kitRack && b != kitRack, "machines: each has its own BEAT track, the kit stays");
                    expect (pluginOf (a) == found[0]->name && pluginOf (b) == found[1]->name, "machines: the first one is still there");
                    /* a step of its own in each */
                    auto name0 = [&] { return se.linked() ? se.linkVoices()[0].name : String ("-"); };
                    String voices[2];
                    te::AudioTrack* two[] = { a, b };
                    for (int i = 0; i < 2; ++i) { se.selectTrack (two[i]); wait (900); voices[i] = name0() + " " + String ((int) se.linkVoices().size()); se.stepClip()->getPattern (0).setNote (0, 3 + i, true); se.stepClip()->getPattern (0).setNote (0, 0, true); wait (1500); }
                    const auto sk = steps (kitRack), sa = steps (a), sb = steps (b);
                    for (int i = 0; i < 6; ++i) { se.selectTrack (i % 3 == 0 ? a : i % 3 == 1 ? b : kitRack); wait (1100); if (i % 3 == 2) expect (! se.linked(), "machines: the kit has no link"); }
                    expect (sa.isNotEmpty() && steps (a) == sa && steps (b) == sb && steps (kitRack) == sk, "machines: switching racks changes no pattern");
                    se.selectTrack (a); wait (300); expect (name0() + " " + String ((int) se.linkVoices().size()) == voices[0], "machines: the link goes with the rack");
                    /* all three are heard */
                    struct M { te::LevelMeterPlugin* p; te::LevelMeasurer::Client c; float peak = 0; };
                    std::vector<std::unique_ptr<M>> ms;
                    for (auto* t : { kitRack, a, b }) for (auto* p : t->pluginList) if (auto* m = dynamic_cast<te::LevelMeterPlugin*> (p)) { ms.push_back (std::make_unique<M>()); ms.back()->p = m; m->measurer.addClient (ms.back()->c); break; }
                    auto& tr = se.edit->getTransport(); tr.setPosition ({}); tr.play (false);
                    for (int i = 0; i < 40; ++i) { wait (100); for (auto& m : ms) m->peak = jmax (m->peak, Decibels::decibelsToGain (m->c.getAndClearAudioLevel (0).dB)); }
                    tr.stop (false, false); wait (300);
                    bool heard = ms.size() == 3; String lv; for (auto& m : ms) { heard = heard && m->peak > 0.003f; lv << String (m->peak, 3) << " "; m->p->measurer.removeClient (m->c); }
                    expect (heard, "machines: all are heard at once");
                    /* dragged onto a machine's track: that one is swapped; a free rack is used before a new one is made */
                    se.setInstrument (*b, found[0]); wait (900);
                    expect (se.rackCount() == 3 && pluginOf (b) == found[0]->name && pluginOf (a) == found[0]->name, "machines: dragged onto a track it swaps only that one");
                    se.deleteTrack (b); wait (500); expect (se.rackCount() == 2, "machines: one deleted");
                    auto* fresh = se.newDrumRack(); for (int ch = 0; ch < 8; ++ch) se.stepClip()->getPattern (0).clearChannel (ch);
                    se.selectTrack (a); auto* in = se.addTrack (found[1]); wait (900);
                    expect (in == fresh && se.rackCount() == 3, "machines: a free rack is taken first");
                    std::printf ("machines: %s | voices %s / %s | levels %s\n", selfTestFails == 0 ? "ok" : "FAILED", voices[0].toRawUTF8(), voices[1].toRawUTF8(), lv.toRawUTF8());
                }
            }
            if (args.contains ("loopbutton"))   /* LOOP: there in the simple view too, the key O, four bars when there is no range yet */
            {
                auto& tr = v.session.edit->getTransport();
                v.session.setMode (Session::Mode::beginner); v.applyMode();
                bool there = false; for (auto* b : CapButton::all()) there = there || (b->icon == CapButton::loop && b->isVisible() && b->getWidth() > 20);
                tr.looping = false; tr.setLoopRange ({}); 
                v.keyPressed (KeyPress ('o', 0, 'o'));
                const double beats = v.session.edit->tempoSequence.toBeats (tr.getLoopRange()).getLength().inBeats();
                const bool on = tr.looping.get(); v.keyPressed (KeyPress ('o', 0, 'o'));
                const bool ok = there && on && ! tr.looping.get() && std::abs (beats - 16.0) < 0.01;
                expect (ok, "loopbutton"); std::printf ("loopbutton: %s (there %d, on %d, %.2f beats)\n", ok ? "ok" : "FAILED", (int) there, (int) on, beats);
                tr.looping = true;
            }
            if (args.contains ("touchlane"))   /* self-test: A on, a knob touched - its lane shows; a preset (many knobs) moves nothing */
            {
                auto wait = [] (int ms) { MessageManager::getInstance()->runDispatchLoopUntil (ms); };
                te::AudioTrack* t = nullptr; Array<te::AutomatableParameter*> ps;
                for (auto* x : v.session.tracks())
                    if (t == nullptr) for (auto* p : x->pluginList.getPlugins())
                        if (dynamic_cast<te::VolumeAndPanPlugin*> (p) == nullptr && p->getNumAutomatableParameters() > 6) { t = x; ps = p->getAutomatableParameters(); break; }
                auto turn = [&] (int i) { auto* a = ps[i]; const float n = a->getCurrentNormalisedValue(); a->setNormalisedParameter (n > 0.5f ? 0.2f : 0.8f, sendNotificationSync); };
                auto shown = [&] { return t->state["d4wnAutoParam"].toString(); };
                bool ok = t != nullptr;
                if (ok)
                {
                    wait (300);
                    turn (2); wait (250); const bool off = shown().isEmpty();
                    t->state.setProperty ("d4wnAuto", true, nullptr);
                    turn (3); wait (250); const bool one = shown() == ps[3]->paramID;
                    for (int i = 0; i < 6; ++i) turn (i); wait (250); const bool many = shown() == ps[3]->paramID;
                    turn (1); wait (250); const bool two = shown() == ps[1]->paramID && Session::laneParam (*t) == ps[1];
                    ok = off && one && many && two;
                    std::printf ("touchlane: A off %d, a knob %d, a preset %d, the next knob %d (%s)\n", (int) off, (int) one, (int) many, (int) two, ps[1]->getParameterName().toRawUTF8());
                }
                std::printf ("touchlane: %s\n", ok ? "ok" : "FAILED");
            }
            if (args.contains ("reorder"))
            {
                auto ts = v.session.tracks();
                v.session.moveTrackNextTo (*ts.getLast(), *ts.getFirst(), false);
                MessageManager::getInstance()->runDispatchLoopUntil (100);
                StringArray n; for (auto* t : v.session.tracks()) n.add (t->getName());
                std::printf ("order after moving the last to the front: %s\n", n.joinIntoString (", ").toRawUTF8());
                ts = v.session.tracks();
                v.session.moveTrackNextTo (*ts.getFirst(), *ts.getLast(), true);
                MessageManager::getInstance()->runDispatchLoopUntil (100);
                n.clear(); for (auto* t : v.session.tracks()) n.add (t->getName());
                std::printf ("and the first behind the last: %s\n", n.joinIntoString (", ").toRawUTF8());
            }
            if (args.contains ("slice"))
            {
                /* a made-up loop (8 hits in 2 s), the slicer window as a picture, then sliced into the rack */
                const File wav = File::getSpecialLocation (File::tempDirectory).getChildFile ("d4wn-slice-test.wav");
                {
                    AudioBuffer<float> b (1, 96000);
                    b.clear();
                    for (int hIt = 0; hIt < 8; ++hIt)
                        for (int i = 0; i < 3800; ++i)
                            b.setSample (0, hIt * 12000 + i, 0.8f * std::exp (-i / 700.0f) * std::sin (i * (hIt % 2 ? 0.9f : 0.12f)));
                    wav.deleteFile();
                    WavAudioFormat fmt;
                    std::unique_ptr<AudioFormatWriter> w (fmt.createWriterFor (wav.createOutputStream().release(), 48000, 1, 24, {}, 0));
                    if (w != nullptr) w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
                }
                SliceDialog d (v.session, wav);
                auto img = d.createComponentSnapshot (d.getLocalBounds(), true, 1.0f);
                const File dOut = out.getSiblingFile (out.getFileNameWithoutExtension() + "-slicer.png");
                dOut.deleteFile();
                if (auto os = dOut.createOutputStream()) PNGImageFormat().writeImageToStream (img, *os);
                auto smp = KitPlugin::load (wav);
                std::vector<double> starts;
                for (int at : kit::onsets (smp->buf.getReadPointer (0), smp->buf.getNumSamples(), smp->rate, 0.5f)) starts.push_back (at / smp->rate);
                const bool ok = v.session.sliceLoop (wav, starts, 2.0, 120.0, true);
                auto* c = v.session.stepClip();
                String steps;
                if (c != nullptr) for (int ch = 0; ch < c->getChannels().size(); ++ch) for (int st = 0; st < c->getPattern (0).getNumNotes(); ++st) if (c->getPattern (0).getNote (ch, st)) steps << ch << ":" << st << " ";
                std::printf ("slice: %s, %d lanes, steps %s\n", ok ? "ok" : "FAILED", c != nullptr ? c->getChannels().size() : 0, steps.toRawUTF8());
                /* the round trip: save, open again - lanes, pads, regions and the collected sample must all be back */
                if (auto* k = v.session.kit()) k->setKnob (37, kit::TUNE, 0.6f);
                const File song = File::getSpecialLocation (File::tempDirectory).getChildFile ("d4wn-roundtrip.d4wn");
                v.session.saveTo (song);
                const bool saved = song.existsAsFile();
                v.session.saveTo (song);   /* a second save: the first goes to Backups */
                const bool loaded = v.session.load (song);
                auto* k2 = v.session.kit();
                auto* c2 = v.session.stepClip();
                int pads = 0, sounding = 0;
                if (k2 != nullptr) for (auto ch : k2->state) if (ch.hasType (KitPlugin::padType)) { ++pads; if (k2->sampleOf ((int) ch["note"]) != nullptr) ++sounding; }
                const File inLib = KitPlugin::samplesFolder().getChildFile ("d4wn-slice-test.wav");
                std::printf ("roundtrip: saved %d, loaded %d, lanes %d, pads %d, sounding %d, tune %.2f, sample in D4WN/Samples %d, backups %d\n",
                             saved, loaded, c2 != nullptr ? c2->getChannels().size() : 0, pads, sounding, k2 != nullptr ? k2->knob (37, kit::TUNE) : -1.0f,
                             inLib.existsAsFile(), Session::songsFolder().getChildFile ("Backups").findChildFiles (File::findFiles, false, "d4wn-roundtrip *.d4wn").size());
                expect (ok && c2 != nullptr && c2->getChannels().size() == 8 && pads == 8 && sounding == 8, "slice + save + open: 8 lanes with sound");
                expect (k2 != nullptr && std::abs (k2->knob (37, kit::TUNE) - 0.6f) < 0.01f, "a kit knob survives save + open");
                expect (inLib.existsAsFile(), "the sample is kept in D4WN/Samples");
                /* a track deleted while the mixer and the inspector show it, then the views tick: no crash */
                if (auto* doomed = v.session.tracks()[1]) { v.session.selectTrack (doomed); v.session.deleteTrack (doomed); }
                for (int i = 0; i < 5; ++i) { MessageManager::getInstance()->runDispatchLoopUntil (60); v.session.surfaceTick(); }
                std::printf ("delete: %d tracks left, views alive\n", v.session.tracks().size());
                /* undo: a knob turned, Ctrl+Z, back where it was */
                if (k2 != nullptr)
                {
                    Thread::sleep (450);
                    k2->setKnob (37, kit::TUNE, 0.9f);
                    v.session.stepBack();
                    std::printf ("undo: tune %.2f (was 0.60)\n", k2->knob (37, kit::TUNE));
                    expect (std::abs (k2->knob (37, kit::TUNE) - 0.6f) < 0.01f, "Ctrl+Z undoes a kit knob");
                }
            }
            if (args.contains ("trim"))
                if (auto* mc = dynamic_cast<te::MidiClip*> (v.session.tracks()[1]->getClips()[0]))
                {
                    /* a clip cut one bar from the left: its notes stay where they play */
                    auto& ts = v.session.edit->tempoSequence;
                    mc->setStart (ts.toTime (te::BeatPosition::fromBeats (mc->getStartBeat().inBeats() + 4.0)), true, false);
                    std::printf ("trim: offset %.2f beats\n", mc->getOffsetInBeats().inBeats());
                }
            if (args.contains ("tools"))
            {
                /* the tools 1-8: cut, glue, stretch, colour, draw, range delete with the gap closed */
                auto& se = v.session;
                auto& ts = se.edit->tempoSequence;
                auto* t = se.tracks()[1];
                auto beat = [&] (te::TimePosition p) { return ts.toBeats (p).inBeats(); };
                if (auto* mc = dynamic_cast<te::MidiClip*> (t->getClips()[0]))
                {
                    const double a = beat (mc->getPosition().getStart()), len = beat (mc->getPosition().getEnd()) - a;
                    const int n0 = t->getClips().size(), notes0 = mc->getSequence().getNumNotes();
                    se.splitClipsAt (a + std::floor (len / 2), mc);
                    expect (t->getClips().size() == n0 + 1, "SCISSORS: one clip becomes two");
                    auto* first = t->getClips()[0];
                    expect (se.glueToNext (*first) && t->getClips().size() == n0, "GLUE: the two halves join again");
                    auto* glued = dynamic_cast<te::MidiClip*> (t->getClips()[0]);
                    expect (glued != nullptr && glued->getSequence().getNumNotes() == notes0, "GLUE: no note lost");
                    if (glued != nullptr)
                    {
                        const double n1 = glued->getSequence().getNotes()[1]->getStartBeat().inBeats();
                        se.stretchClip (*glued, len * 2);
                        const double l2 = beat (glued->getPosition().getEnd()) - beat (glued->getPosition().getStart());
                        expect (std::abs (l2 - len * 2) < 1.0e-3 && std::abs (glued->getSequence().getNotes()[1]->getStartBeat().inBeats() - n1 * 2) < 1.0e-3, "STRETCH: twice as long, notes twice as far");
                        se.stretchClip (*glued, len);
                        expect (glued->getOffsetInBeats().inBeats() < 1.0e-6, "STRETCH: back and forth, the clip still starts with its first note");
                        se.selectOnly (glued);
                        se.colourClips (Colour (0xff3c8de8));
                        expect (Session::clipColour (*glued, Colours::red) == theme::lamp (Colour (0xff3c8de8)), "COLOUR: the clip keeps its colour");
                        {   /* CALM LIGHTS: dimmer, less saturated, less blue - and still ten different track colours */
                            const Colour neon (0xff00d4ff), soft = theme::calmed (neon);
                            expect (soft.getSaturation() < 0.6f && soft.getBrightness() < 0.85f && soft.getBlue() <= soft.getGreen() + 12, "CALM LIGHTS: softer and less blue");
                            for (int a = 0; a < 10; ++a) for (int b = 0; b < a; ++b)
                            {
                                const Colour p = theme::calmed (theme::trackColour (a)), q = theme::calmed (theme::trackColour (b));
                                const int d = std::abs (p.getRed() - q.getRed()) + std::abs (p.getGreen() - q.getGreen()) + std::abs (p.getBlue() - q.getBlue());
                                expect (d > 30, ("CALM LIGHTS: track colours " + String (a) + " and " + String (b) + " can be told apart").toRawUTF8());
                            }
                        }
                        se.selectOnly (nullptr);
                    }
                    auto* d1 = se.addClip (*t, te::BeatPosition::fromBeats (64), te::BeatDuration::fromBeats (4));
                    auto* d2 = se.addClip (*t, te::BeatPosition::fromBeats (72), te::BeatDuration::fromBeats (4));
                    expect (d1 != nullptr && d2 != nullptr, "PENCIL: new empty clips");
                    Array<te::AudioTrack*> only; only.add (t);
                    se.rangeDelete (64, 68, only, true);
                    bool moved = false;
                    for (auto* c : t->getClips()) if (std::abs (beat (c->getPosition().getStart()) - 68) < 1.0e-3) moved = true;
                    expect (moved, "RANGE: deleted, the clip after it moved up 4 beats");
                    std::printf ("tools: %d clips on the synth now\n", t->getClips().size());
                    for (auto* c : t->getClips()) if (auto* m = dynamic_cast<te::MidiClip*> (c))
                        std::printf ("  clip %.2f..%.2f off %.2f notes %d\n", beat (c->getPosition().getStart()), beat (c->getPosition().getEnd()), m->getOffsetInBeats().inBeats(), m->getSequence().getNumNotes());
                }
                {
                    /* an audio clip: fades and clip gain (Cubase's handles) */
                    auto wav = File::getSpecialLocation (File::tempDirectory).getChildFile ("d4wn-tools-test.wav");
                    {
                        AudioBuffer<float> b (2, 88200);
                        for (int i = 0; i < b.getNumSamples(); ++i) b.setSample (0, i, 0.4f * std::sin ((float) i * 0.05f)), b.setSample (1, i, b.getSample (0, i));
                        wav.deleteFile();
                        WavAudioFormat fmt;
                        if (auto w = std::unique_ptr<AudioFormatWriter> (fmt.createWriterFor (new FileOutputStream (wav), 44100.0, 2, 16, {}, 0)))
                            w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
                    }
                    auto at = se.edit->insertNewAudioTrack (se.endOfSong(), nullptr);
                    if (at != nullptr)
                        if (auto wc = at->insertWaveClip ("loop", wav, { { te::TimePosition(), te::TimePosition::fromSeconds (2.0) }, te::TimeDuration() }, false))
                        {
                            wc->setFadeIn (te::TimeDuration::fromSeconds (0.4));
                            wc->setFadeOut (te::TimeDuration::fromSeconds (0.6));
                            wc->setGainDB (-6.0f);
                            expect (std::abs (wc->getFadeIn().inSeconds() - 0.4) < 1.0e-3 && std::abs (wc->getGainDB() + 6.0f) < 0.01f, "FADES and CLIP GAIN on an audio clip");
                        }
                }
                v.keyPressed (KeyPress ('3', 0, 0));
            }
            if (args.contains ("listen"))   /* LISTEN AND MASTER, the whole way: a beat with a big kick keeps its bass. D4WN_WAV: listen to this file instead */
            {
                v.setView (2);
                auto wait = [] { MessageManager::getInstance()->runDispatchLoopUntil (300); };
                auto* page = v.masterPageNow(); auto* mp = v.session.masterPlugin();
                expect (page != nullptr && mp != nullptr, "the MASTERING page is there");
                if (page != nullptr && mp != nullptr)
                {
                    AudioBuffer<float> beat (2, (int) (48000 * 16)); beat.clear();
                    const String wav = SystemStats::getEnvironmentVariable ("D4WN_WAV", {});
                    AudioFormatManager fm; fm.registerBasicFormats();
                    if (std::unique_ptr<AudioFormatReader> rd (wav.isNotEmpty() ? fm.createReaderFor (File (wav)) : nullptr); rd != nullptr) rd->read (&beat, 0, beat.getNumSamples(), 0, true, true);
                    else
                    {
                        Random rnd (5);
                        for (int i = 0; i < beat.getNumSamples(); ++i)
                        {
                            const double t = std::fmod (i / 48000.0, 0.5), h = std::fmod (t + 0.25, 0.5);
                            const float x = (float) (0.7 * std::sin (6.2831853 * (50 * t + 6 * (1 - std::exp (-t * 40)))) * std::exp (-t * 9)), n = (rnd.nextFloat() - 0.5f) * 0.3f * (float) std::exp (-h * 60);
                            beat.setSample (0, i, x + n); beat.setSample (1, i, x + 0.8f * n);
                        }
                    }
                    mp->set (MasterPlugin::lowEnd, -6.0f); mp->setActive (false); v.session.edit->getUndoManager().beginNewTransaction();
                    page->listenNow();
                    for (int i = 0; i + 512 <= beat.getNumSamples(); i += 512) mp->hear (beat.getReadPointer (0, i), beat.getReadPointer (1, i), 512);
                    auto until = [page] { for (int k = 0; k < 600 && page->busy(); ++k) MessageManager::getInstance()->runDispatchLoopUntil (100); };
                    until();
                    const auto p = page->found();
                    for (auto& l : page->lines()) std::printf ("   %s\n", l.toRawUTF8());
                    expect (p.ok && mp->isActive() && mp->params.engine.load() == 2, "it listens, thinks and switches the mastering on");
                    if (wav.isEmpty()) expect (p.material == mind::drums, "it knows a beat when it hears one");
                    expect (p.bassChange > -1.5 && mp->params.lowEnd.load() > -3.0f, "the bass is still there");
                    /* the song remembers all of it */
                    auto copy = mp->state.createCopy(); const float in = mp->params.inGain.load(), ref = mp->params.bandRef[0].load(), drive = mp->params.drive.load();
                    mp->params.inGain = 0; mp->params.bandRef[0] = 0; mp->restorePluginStateFromValueTree (copy);
                    expect (std::abs (mp->params.inGain.load() - in) < 0.01f && std::abs (mp->params.bandRef[0].load() - ref) < 0.01f, "the song remembers what was found");
                    v.session.edit->getUndoManager().undo(); wait();
                    expect (std::abs (mp->params.lowEnd.load() + 6.0f) < 0.01f && ! mp->isActive(), "one undo takes it back");
                    v.session.edit->getUndoManager().redo(); wait();
                    expect (std::abs (mp->params.drive.load() - drive) < 0.01f && mp->isActive(), "and redo brings it again");
                    page->thinkAs (3, mind::song); until();
                    expect (page->found().material == mind::song, "told that it is a song, it believes it");
                    MessageManager::getInstance()->runDispatchLoopUntil (wav.isNotEmpty() ? 9000 : 100);
                }
                std::printf ("listen: done\n");
            }
            if (args.contains ("sayit"))   /* SAY IT: a sentence does what its preview says, and one undo takes all of it back */
            {
                auto& se = v.session;
                auto named = [&se] (const char* n) -> te::AudioTrack* { for (auto* t : se.tracks()) if (t->getName() == n) return t; return nullptr; };
                for (auto* n : { "KICK", "SNARE", "HATS", "LEAD VOX", "BACKING VOX" }) se.addAudioTrack()->setName (n);
                for (auto* n : { "BASS", "LEAD", "PAD" }) se.addTrack (nullptr)->setName (n);
                se.changed(); MessageManager::getInstance()->runDispatchLoopUntil (400);
                /* the song as a list of what counts: names, order, groups, mutes, levels, sends, effects, what is on */
                auto facts = [&se] {
                    String o; o << se.bpm() << "\n";
                    for (auto* t : te::getAllTracks (*se.edit)) if (dynamic_cast<te::AudioTrack*> (t) != nullptr || dynamic_cast<te::FolderTrack*> (t) != nullptr)
                    {
                        o << t->getName() << " in " << (t->getParentFolderTrack() != nullptr ? t->getParentFolderTrack()->getName() : String ("-")) << (t->isMuted (false) ? " muted" : "") << (t->isSolo (false) ? " solo" : "");
                        for (auto* p : t->pluginList) { o << " [" << p->getName() << (p->isEnabled() ? "" : " off"); for (auto* a : p->getAutomatableParameters()) o << " " << String (a->getCurrentValue(), 2); o << (p->getSidechainSourceID().isValid() ? " sc]" : "]"); }
                        if (auto* at = dynamic_cast<te::AudioTrack*> (t)) o << " clips " << at->getClips().size();
                        o << "\n";
                    }
                    return o;
                };
                int done = 0;
                auto say = [&] (const char* text, const char* preview, std::function<bool()> ok) {
                    const auto before = facts();
                    v.openPalette(); auto* p = v.commandPalette(); if (p == nullptr) { expect (false, "SAY IT: Ctrl+K opens"); return; }
                    p->type (text);
                    const auto line = p->topLine();
                    if (line != preview) { std::printf ("say: %s\n  want %s\n  got  %s\n", text, preview, line.toRawUTF8()); expect (false, "SAY IT: the preview"); }
                    p->enter(); MessageManager::getInstance()->runDispatchLoopUntil (120);
                    if (! ok()) { std::printf ("say: %s did not do it\n", text); expect (false, "SAY IT: done"); }
                    const auto after = facts();
                    if (after == before) return;      /* nothing happened: nothing to take back */
                    se.stepBack(); MessageManager::getInstance()->runDispatchLoopUntil (120);
                    const auto back = facts();
                    if (back != before)
                    {
                        std::printf ("say: %s: one undo is not enough\n", text);
                        auto x = StringArray::fromLines (before), y = StringArray::fromLines (back); for (int i = 0; i < jmax (x.size(), y.size()); ++i) if (x[i] != y[i]) std::printf ("   was  %s\n   now  %s\n", x[i].toRawUTF8(), y[i].toRawUTF8());
                        expect (false, "SAY IT: one undo takes it back");
                        se.stepBack (true);
                    }
                    else if (after != before) { se.stepBack (true); MessageManager::getInstance()->runDispatchLoopUntil (120); if (! ok()) { std::printf ("say: %s: redo\n", text); expect (false, "SAY IT: redo brings it back"); } se.stepBack(); MessageManager::getInstance()->runDispatchLoopUntil (120); }
                    ++done;
                };
                auto inGroup = [&] (const char* n, const char* g) { auto* t = named (n); return t != nullptr && se.groupOf (*t) != nullptr && se.groupOf (*t)->getName() == g; };
                say ("group kick, snare and hats", "Groups KICK, SNARE, HATS as DRUMS", [&] { return inGroup ("KICK", "DRUMS") && inGroup ("SNARE", "DRUMS") && inGroup ("HATS", "DRUMS"); });
                say ("group vocals as Choir", "Groups LEAD VOX, BACKING VOX as Choir", [&] { return inGroup ("LEAD VOX", "Choir") && inGroup ("BACKING VOX", "Choir"); });
                say ("mute vocals", "Mutes LEAD VOX, BACKING VOX", [&] { return named ("LEAD VOX")->isMuted (false) && named ("BACKING VOX")->isMuted (false) && ! named ("BASS")->isMuted (false); });
                say ("solo bass", "Solos BASS", [&] { return named ("BASS")->isSolo (false); });
                say ("duck bass to snare", "Ducks BASS whenever SNARE plays", [&] { return se.sidechainOf (*named ("BASS")) == named ("SNARE") && se.compOf (named ("BASS"))->isEnabled(); });
                say ("duck pad to the tempo", "Ducks PAD on every beat of the song", [&] { auto* g = se.pumpOf (named ("PAD")); return g != nullptr && g->isEnabled() && g->getSource() == PumpPlugin::tempo; });
                say ("rename pad to Clouds", "Renames PAD to Clouds", [&] { return named ("Clouds") != nullptr && named ("PAD") == nullptr; });
                say ("tempo 128", "Sets the tempo from 120 to 128 BPM", [&] { return std::abs (se.bpm() - 128.0) < 0.01; });
                say ("reverb on the snare", "Sends SNARE to the reverb, 30 %", [&] { return std::abs (se.sendLevel (*named ("SNARE"), Session::busReverb) - 0.3f) < 0.02f && se.returnTrack (Session::busReverb, false) != nullptr; });
                say ("delay 50% on pad", "Sends PAD to the delay, 50 %", [&] { return std::abs (se.sendLevel (*named ("PAD"), Session::busDelay) - 0.5f) < 0.02f; });
                say ("bass 3 db louder", "Turns up BASS by 3 dB (0 dB to +3 dB)", [&] { return std::abs (named ("BASS")->getVolumePlugin()->getVolumeDb() - 3.0f) < 0.1f; });
                say ("drums leiser", "Turns down BEAT, KICK, SNARE, HATS by 2 dB", [&] { return std::abs (named ("HATS")->getVolumePlugin()->getVolumeDb() + 2.0f) < 0.1f; });
                say ("pan hats 40 left", "Pans HATS 40 % to the left", [&] { return std::abs (named ("HATS")->getVolumePlugin()->getPan() + 0.4f) < 0.02f; });
                say ("delete the pad", "Deletes PAD", [&] { return named ("PAD") == nullptr; });
                say ("new audio track called Choir", "Adds an audio track called Choir", [&] { return named ("Choir") != nullptr; });
                const int n0 = se.tracks().size();
                say ("add a synth track called Growl", "Adds a synth track (4AM) called Growl", [&] { return named ("Growl") != nullptr; });
                say ("make a techno bass", ("IDEA writes BASS in the style of " + Session::ideaGenreOf ("techno")).toRawUTF8(), [&] { int clips = 0; for (auto* t : se.tracks()) clips += t->getClips().size(); return se.tracks().size() > n0 || clips > 2; });
                say ("mute drums and solo bass, tempo 90", "Mutes BEAT, KICK, SNARE, HATS, then solos BASS, then sets the tempo from 120 to 90 BPM", [&] { return named ("KICK")->isMuted (false) && named ("BASS")->isSolo (false) && std::abs (se.bpm() - 90.0) < 0.01; });

                /* a question: nothing happens until it is answered, then the right one */
                v.openPalette(); v.commandPalette()->type ("mute the lead");
                expect (v.commandPalette()->numAnswers() == 3, "SAY IT: LEAD or LEAD VOX: it asks");
                v.commandPalette()->next(); v.commandPalette()->enter(); MessageManager::getInstance()->runDispatchLoopUntil (100);
                expect ((named ("LEAD VOX")->isMuted (false)) != (named ("LEAD")->isMuted (false)), "SAY IT: the answer, and only that one");
                se.stepBack();
                v.openPalette(); v.commandPalette()->type ("duck bass to the kick");      /* the kit's kick or the track */
                expect (v.commandPalette()->numAnswers() == 2, "SAY IT: two kicks: it asks");
                v.commandPalette()->enter(); MessageManager::getInstance()->runDispatchLoopUntil (100);
                expect (se.pumpOf (named ("BASS")) != nullptr && se.pumpOf (named ("BASS"))->isEnabled() && se.pumpOf (named ("BASS"))->getSource() == PumpPlugin::kick, "SAY IT: the kit's kick");
                se.stepBack();
                /* a refusal does nothing, and never something else */
                { const auto was = facts(); v.openPalette(); v.commandPalette()->type ("mute trombone"); v.commandPalette()->enter(); expect (v.commandPalette() != nullptr && facts() == was, "SAY IT: unknown track: nothing happens, the field stays"); v.closePalette(); }
                /* the search is what it was */
                v.openPalette(); v.commandPalette()->type ("tap tempo"); expect (v.commandPalette()->topLine().isEmpty(), "SAY IT: the search stays the search"); v.closePalette();
                std::printf ("sayit: %d sentences done and undone\n", done);
                const auto pic = SystemStats::getEnvironmentVariable ("D4WN_SAY", {});
                if (pic.isNotEmpty()) { v.openPalette(); v.commandPalette()->type (pic); }
            }
            if (args.contains ("groups"))
            {
                /* GROUPS: a submix folder - members stay tracks, play through it, close and ungroup */
                auto& se = v.session;
                auto* synth = se.tracks()[1];
                const int n0 = se.tracks().size();
                auto* g1 = se.makeGroup ({ synth }, "SYNTHS");
                expect (g1 != nullptr && se.groupOf (*synth) == g1 && g1->isSubmixFolder(), "GROUP: made, the synth is in it, it has its own channel");
                expect (se.tracks().size() == n0, "GROUP: the tracks stay tracks");
                if (g1 != nullptr)
                {
                    g1->setMute (true);
                    expect (synth->isMuted (true), "GROUP: muting the group mutes its members");
                    g1->setMute (false);
                    se.ungroup (*g1);
                }
                expect (se.groups().isEmpty() && se.groupOf (*synth) == nullptr, "UNGROUP: the group is gone, the synth is back");
                auto* g2 = se.makeGroup ({ synth }, "SYNTHS");
                auto* added = se.addTrack (nullptr);   /* (not tracks().getLast(): with sends the FX returns sit at the end) */
                if (added != nullptr && g2 != nullptr) se.addToGroup (*added, *g2);
                expect (g2 != nullptr && g2->getAllSubTracks (false).size() == 2, "GROUP: a second track joins");
                if (auto* extra = added)
                {
                    auto* inner = se.makeGroup ({ extra }, "INNER");
                    expect (inner != nullptr && se.groupChain (*extra).size() == 2 && se.groupOf (*inner) == g2, "GROUP in a GROUP: the inner one sits in the outer one");
                }
                std::printf ("groups: %d, members %d\n", se.groups().size(), g2 != nullptr ? g2->getAllSubTracks (false).size() : 0);
            }
            if (args.contains ("racks"))
            {
                /* DRUM RACKS: a second rack with its own pattern; a rack split into channels in a group */
                auto& se = v.session;
                auto* first = se.beatTrack();
                auto* second = se.newDrumRack();
                expect (second != nullptr && se.rackCount() == 2 && se.beatTrack() == second && se.stepClip() != nullptr, "RACKS: a second rack, DRUMS shows it");
                se.selectTrack (first);
                expect (se.beatTrack() == first, "RACKS: picking a rack switches DRUMS to it");
                const int lanes = se.stepClip() != nullptr ? se.stepClip()->getChannels().size() : 0;
                const int n0 = se.tracks().size();
                se.rackToChannels();
                expect (se.tracks().size() == n0 + lanes - 1 && first != nullptr && se.groupOf (*first) != nullptr
                        && se.groupOf (*first)->getAllSubTracks (false).size() == lanes, "RACK TO CHANNELS: every drum its own track, all in one group");
                se.selectTrack (second);
                se.setStepExtra (0, 3, true, 1.0f);
                se.setStepExtra (0, 3, false, 0.0f);
                expect (std::abs (se.stepExtra (0, 3, true) - 1.0f) < 1.0e-3 && std::abs (se.stepExtra (0, 3, false)) < 1.0e-3 && std::abs (se.stepExtra (0, 4, true) - 0.5f) < 1.0e-3,
                        "PAN / PITCH per step: stored on the lane, the others stay in the middle");
                std::printf ("racks: %d racks, %d tracks, %d lanes split:", se.rackCount(), se.tracks().size(), lanes);
                for (auto* t : se.tracks()) std::printf (" %s", t->getName().toRawUTF8());
                std::printf ("\n");
            }
            if (args.contains ("presets"))
            {
                /* TRACK PRESETS and the TIME MACHINE */
                auto& se = v.session;
                auto* synth = se.tracks()[1];
                const int n0 = se.tracks().size();
                const bool saved = se.saveTrackPreset (*synth, "d4wn selftest preset");
                auto* back = se.loadTrackPreset (Session::trackPresetFolder().getChildFile ("d4wn selftest preset.d4track"));
                expect (saved && back != nullptr && se.tracks().size() == n0 + 1 && instrumentOf (*back) != nullptr && back->getClips().isEmpty(),
                        "TRACK PRESET: saved and loaded as a new track with its instrument, no clips");
                Session::trackPresetFolder().getChildFile ("d4wn selftest preset.d4track").deleteFile();
                auto dir = File::getSpecialLocation (File::tempDirectory).getChildFile ("d4wn-tm-test");
                dir.deleteRecursively(); dir.createDirectory();
                se.saveTo (dir.getChildFile ("timemachine.d4wn"));
                se.edit->tempoSequence.getTempos()[0]->setBpm (97.0);
                se.save();
                auto versions = se.songVersions();
                expect (! versions.isEmpty(), "TIME MACHINE: saving keeps the version before");
                if (! versions.isEmpty())
                {
                    expect (se.restoreVersion (versions[0]) && se.file.getFileName() == "timemachine.d4wn" && std::abs (se.bpm() - 97.0) > 0.5,
                            "TIME MACHINE: the earlier version is back, the song keeps its own file");
                    for (auto& f : se.songVersions()) f.deleteFile();
                }
                std::printf ("presets: tracks %d, versions %d\n", se.tracks().size(), versions.size());
            }
            if (args.contains ("fold"))
            {
                /* FOLD and STEP INPUT in the key editor */
                auto& se = v.session;
                if (auto* mc = dynamic_cast<te::MidiClip*> (se.tracks()[1]->getClips()[0]))
                {
                    se.selectClip (mc);
                    const int before = mc->getSequence().getNumNotes();
                    const int rowsShown = v.editorSelfTest();
                    expect (rowsShown > 0 && rowsShown < 40, "FOLD: only the pitches the clip uses");
                    expect (mc->getSequence().getNumNotes() == before + 6, "STEP: two chords of three went in, BACKSPACE took the third out");
                    int at0 = 0, at1 = 0, loud = 0;
                    for (auto* n : mc->getSequence().getNotes())
                    {
                        const double b = n->getStartBeat().inBeats();
                        if (std::abs (b) < 1.0e-4 && (n->getNoteNumber() == 60 || n->getNoteNumber() == 64 || n->getNoteNumber() == 67)) ++at0;
                        if (std::abs (b - 1.0) < 1.0e-4 && (n->getNoteNumber() == 65 || n->getNoteNumber() == 69 || n->getNoteNumber() == 72)) { ++at1; if (n->getVelocity() == 100) ++loud; }
                    }
                    expect (at0 >= 3 && at1 == 3, "STEP: the first chord on 1, the second on 2");
                    expect (loud == 3, "STEP: VEL off writes velocity 100");
                    /* CHORD MODE and REC: keys recorded into a clip that was there become chords, the old notes stay; twice (a loop) */
                    if (auto* ct = dynamic_cast<te::AudioTrack*> (mc->getTrack()))
                    {
                        auto& sh = chordmode::Shared::get();
                        se.selectTrack (ct); se.setChordMode (true); se.placeChordMode();
                        auto* rc = se.addClip (*ct, te::BeatPosition::fromBeats (64), te::BeatDuration::fromBeats (8));
                        rc->getSequence().addNote (40, te::BeatPosition::fromBeats (0), te::BeatDuration::fromBeats (1), 90, 0, nullptr);
                        const int key = sh.split.load() - 12, size = (int) chordmode::voice (sh.set().chords[(size_t) chordmode::slotOf (key, sh.split.load())], sh.centre.load(), sh.wide.load(), sh.bass.load()).size();
                        se.chordTakeStart();
                        for (int round = 1; round <= 2; ++round)
                        {
                            rc->getSequence().addNote (key, te::BeatPosition::fromBeats (round), te::BeatDuration::fromBeats (1), 90, 0, nullptr);
                            se.chordTakeDone();
                            expect (rc->getSequence().getNumNotes() == 1 + size * round, "CHORD MODE: a take merged into a clip becomes chords, once");
                        }
                        expect (rc->getSequence().getNotes()[0]->getNoteNumber() == 40, "CHORD MODE: the clip's old notes stay");
                        se.setChordMode (false);
                        rc->removeFromParent();
                        se.selectClip (mc);
                    }
                    /* CLIP FX on a MIDI clip: it moves onto a copy of its track, alone */
                    {
                        auto* from = mc->getTrack();
                        const int nTracks = se.tracks().size(), before = (int) dynamic_cast<te::ClipTrack*> (from)->getClips().size();
                        auto* nt = se.clipOnOwnTrack (*mc);
                        expect (nt != nullptr && se.tracks().size() == nTracks + 1, "CLIP FX: a new track for the clip");
                        expect (nt != nullptr && nt->getClips().size() == 1 && nt->getClips()[0] == mc, "CLIP FX: only that clip on it");
                        expect ((int) dynamic_cast<te::ClipTrack*> (from)->getClips().size() == before - 1, "CLIP FX: gone from its old track");
                    }
                    /* AUTO Q: only the notes of the last take move onto the grid */
                    {
                        se.recNotesBefore.clear();
                        for (auto* n : mc->getSequence().getNotes()) se.recNotesBefore.push_back (n);
                        std::sort (se.recNotesBefore.begin(), se.recNotesBefore.end());
                        const double oldStart = mc->getSequence().getNotes()[0]->getStartBeat().inBeats();
                        mc->getSequence().addNote (50, te::BeatPosition::fromBeats (1.11), te::BeatDuration::fromBeats (0.2), 90, 0, nullptr);
                        se.quantizeLastTake (0.25);
                        bool onGrid = false;
                        for (auto* n : mc->getSequence().getNotes()) if (n->getNoteNumber() == 50) onGrid = std::abs (n->getStartBeat().inBeats() - 1.0) < 1e-6;
                        expect (onGrid, "AUTO Q: the new note moved onto the grid");
                        expect (std::abs (mc->getSequence().getNotes()[0]->getStartBeat().inBeats() - oldStart) < 1e-9, "AUTO Q: older notes stay");
                        se.setMidiTimingExtraMs (20);
                        expect (se.midiTimingMs() >= 20.0, "MIDI timing: the extra counts");
                        se.setMidiTimingExtraMs (0);
                        expect (Session::gridName (0.25) == "1/16" && Session::gridName (1.0 / 3.0) == "1/8T" , "grid names");
                    }
                    {
                        se.selectClip (mc);
                        const String err = v.editorStepTest();
                        expect (err.isEmpty(), ("STEP: " + err).toRawUTF8());
                        std::printf ("steptest: %s\n", err.isEmpty() ? "ok" : err.toRawUTF8());
                    }
                    std::printf ("fold: %d rows, notes %d -> %d\n", rowsShown, before, mc->getSequence().getNumNotes());
                }
            }
            if (args.contains ("ideas"))
            {
                /* IDEA: the words still work; every genre makes every part with notes (racks: hits); all parts with every
                   section; AGAIN cleans up; the choice survives a restart */
                auto& se = v.session;
                int made = 0, empty = 0;
                for (auto* g : { "house", "techno", "synthwave", "dnb", "hip hop", "trap", "trance", "edm" })
                    for (auto* p : { " drums", " bass", " chords", " melody" })
                    {
                        const String name = se.makeIdea (String (g) + p, 0);
                        if (name.isEmpty()) { ++empty; continue; }
                        ++made;
                        for (auto* t : se.tracks())
                            if (t->getName() == name && ! se.isRack (*t))
                                if (auto* mc = dynamic_cast<te::MidiClip*> (t->getClips()[0])) if (mc->getSequence().getNumNotes() == 0) ++empty;
                    }
                expect (made == 32 && empty == 0, "IDEA: words - every genre makes drums, bass, chords and a melody with notes");
                const int G = Session::ideaNames (0).size();
                int parts = 0; empty = 0;
                auto check = [&] {
                    for (auto id : se.ideaTracks)
                        for (auto* t : se.tracks())
                            if (t->itemID == id)
                            {
                                if (se.isRack (*t))
                                {
                                    bool any = false;
                                    if (auto* sc = se.stepClip()) { auto p = sc->getPattern (0); for (int l = 0; l < sc->getChannels().size(); ++l) for (int k = 0; k < p.getNumNotes(); ++k) any |= p.getNote (l, k); }
                                    if (! any) { ++empty; std::printf ("  empty rack %s\n", t->getName().toRawUTF8()); }
                                }
                                else if (auto* mc = dynamic_cast<te::MidiClip*> (t->getClips()[0]); mc == nullptr || mc->getSequence().getNumNotes() == 0)
                                { ++empty; std::printf ("  empty %s\n", t->getName().toRawUTF8()); }
                            }
                };
                for (int g = 0; g < G; ++g)
                    for (int p = 0; p < Session::ipCount; ++p)
                    {
                        Session::IdeaChoice c; c.genre = g; c.parts = 1u << p; c.bars = 2; c.variation = g + p;
                        se.makeIdea (c);
                        parts += se.ideaTracks.size();
                        check();
                        se.undoIdea();
                    }
                const int before = se.tracks().size();
                for (int sec = -1; sec < Session::ideaNames (2).size(); ++sec)
                {
                    Session::IdeaChoice c; c.genre = (sec + 3) % G; c.parts = (1u << Session::ipCount) - 1; c.section = sec; c.bars = 8; c.energy = 2; c.mood = (sec + 1) % 6; c.key = (sec + 2) % 12;
                    se.makeIdea (c);
                    expect (se.ideaTracks.size() == 9, "IDEA: all parts make a rack and eight tracks");
                    check();
                    se.undoIdea();
                }
                expect (se.tracks().size() == before, "IDEA: AGAIN takes the last idea away");
                expect (Session::IdeaChoice::fromText (Session::IdeaChoice().toText()).toText() == Session::IdeaChoice().toText(), "IDEA: the choice survives a restart");
                expect (parts == G * Session::ipCount && empty == 0, "IDEA: every genre makes every part with notes");
                std::printf ("ideas: %d words, %d genres x %d parts, %d empty\n", made, G, (int) Session::ipCount, empty);
                selfTestFails += ideaTest (v);
                auto im = TrackView::ideaMenuPicture (se);
                expect (im.getWidth() > 500 && im.getHeight() > 300, "IDEA: the menu draws");
                if (args.contains ("ideamenu")) { File ("/tmp/ideamenu.png").deleteFile(); FileOutputStream o (File ("/tmp/ideamenu.png")); PNGImageFormat().writeImageToStream (im, o); }
            }
            if (args.contains ("takes"))
            {
                /* TAKES: two overlapping takes, comp the second in for bar 2 only */
                auto& se = v.session;
                auto* t = se.tracks()[1];
                auto* a = se.addClip (*t, te::BeatPosition::fromBeats (16), te::BeatDuration::fromBeats (16));
                auto* b = se.addClip (*t, te::BeatPosition::fromBeats (16), te::BeatDuration::fromBeats (16));
                if (a != nullptr && b != nullptr)
                {
                    a->setName ("take 1"); b->setName ("take 2");
                    se.showTakes (*t, true);
                    se.splitClipsAt (20, b); se.splitClipsAt (24, nullptr);
                    te::Clip* bar2 = nullptr;
                    for (auto* c : t->getClips()) if (c->getName() == "take 2" && std::abs (se.edit->tempoSequence.toBeats (c->getPosition().getStart()).inBeats() - 20) < 1.0e-3) bar2 = c;
                    if (bar2 != nullptr) { if (bar2->getPosition().getEnd() > se.edit->tempoSequence.toTime (te::BeatPosition::fromBeats (24))) t->splitClip (*bar2, se.edit->tempoSequence.toTime (te::BeatPosition::fromBeats (24))); }
                    for (auto* c : t->getClips()) if (c->getName() == "take 2" && std::abs (se.edit->tempoSequence.toBeats (c->getPosition().getStart()).inBeats() - 20) < 1.0e-3) bar2 = c;
                    int playing = 0, ok = 0;
                    if (bar2 != nullptr)
                    {
                        se.compTake (*bar2);
                        /* at beat 22 only take 2 plays, at beat 18 and 26 only take 1 (it was made first, so it plays where take 2 was not chosen) */
                        for (auto* c : t->getClips())
                            if (! c->isMuted() && c->getPosition().time.contains (se.edit->tempoSequence.toTime (te::BeatPosition::fromBeats (22)))) { ++playing; if (c == bar2) ++ok; }
                    }
                    expect (bar2 != nullptr && playing == 1 && ok == 1, "TAKES: comping a take makes only it play for its time");
                    std::printf ("takes: %d clips on the track, %d playing at beat 22\n", t->getClips().size(), playing);
                }
            }
            if (args.contains ("notes"))
            {
                /* four notes of the synth clip selected: the inspector shows NOTES */
                static Array<te::MidiNote*> fake;
                if (auto* mc = dynamic_cast<te::MidiClip*> (v.session.tracks()[1]->getClips()[0]))
                {
                    v.session.selectClip (mc);
                    for (int i = 0; i < jmin (4, mc->getSequence().getNumNotes()); ++i) fake.add (mc->getSequence().getNotes()[i]);
                    v.session.noteSelection = &fake;
                }
            }
            if (args.contains ("playtoggle"))
            {
                /* PLAY twice: plays, then stops - also after a recording was punched out */
                auto& tr = v.session.edit->getTransport();
                v.session.togglePlay(); MessageManager::getInstance()->runDispatchLoopUntil (300);
                const bool p1 = tr.isPlaying();
                v.session.togglePlay(); MessageManager::getInstance()->runDispatchLoopUntil (300);
                const bool p2 = tr.isPlaying();
                v.session.togglePlay(); MessageManager::getInstance()->runDispatchLoopUntil (200);
                v.session.toggleRecord(); MessageManager::getInstance()->runDispatchLoopUntil (300);
                v.session.toggleRecord(); MessageManager::getInstance()->runDispatchLoopUntil (300);
                const bool p3 = tr.isPlaying(), r3 = tr.isRecording();
                v.session.togglePlay(); MessageManager::getInstance()->runDispatchLoopUntil (300);
                const bool p4 = tr.isPlaying();
                std::printf ("playtoggle: %d %d | after punch-out playing %d rec %d | then %d\n", p1, p2, p3, r3, p4);
                expect (p1 && ! p2 && ! p4, "PLAY toggles play and stop, also after REC punched out");
            }
            if (args.contains ("snaptake"))
            {
                /* a counted-in take that started a 16th early: the early note moves onto the 1, the clip starts there */
                auto* tr0 = v.session.tracks()[1];
                auto& ts = v.session.edit->tempoSequence;
                auto clip = tr0->insertMIDIClip ({ ts.toTime (te::BeatPosition::fromBeats (15.75)), ts.toTime (te::BeatPosition::fromBeats (20.0)) }, nullptr);
                clip->getSequence().addNote (36, te::BeatPosition::fromBeats (0.1), te::BeatDuration::fromBeats (0.5), 100, 0, nullptr);
                clip->getSequence().addNote (38, te::BeatPosition::fromBeats (1.25), te::BeatDuration::fromBeats (0.5), 100, 0, nullptr);
                v.session.snapTake (16.0);
                double first = 1e9;
                for (auto* n : clip->getSequence().getNotes()) first = jmin (first, clip->getStartBeat().inBeats() + n->getStartBeat().inBeats() - clip->getOffsetInBeats().inBeats());
                std::printf ("snaptake: clip at %.3f, first note at %.3f\n", clip->getStartBeat().inBeats(), first);
                expect (std::abs (clip->getStartBeat().inBeats() - 16.0) < 0.01 && std::abs (first - 16.0) < 0.01, "count-in take: an early note lands on the 1");
            }
            if (args.contains ("autorec"))
            {
                /* AUTO: the engine only records on tracks that write - AUTO must switch them, and back */
                auto& arm = v.session.edit->getAutomationRecordManager();
                arm.setWritingAutomation (true);
                v.session.surfaceTick();
                bool allWrite = true;
                for (auto* tr : te::getAllTracks (*v.session.edit)) allWrite = allWrite && tr->automationMode.get() == te::AutomationMode::latch;
                arm.setWritingAutomation (false);
                v.session.surfaceTick();
                bool allRead = true;
                for (auto* tr : te::getAllTracks (*v.session.edit)) allRead = allRead && tr->automationMode.get() == te::AutomationMode::read;
                expect (allWrite && allRead, "AUTO: tracks write while AUTO is lit, read when it is off");
            }
            if (args.contains ("autooverride"))
            {
                /* bug #194: a knob with automation, turned by hand while nothing is written, stays where it was put
                   (its automation steps aside); right-click AUTO brings the automation back */
                auto* tr0 = te::getAudioTracks (*v.session.edit).getFirst();
                auto* vol = tr0 != nullptr && tr0->getVolumePlugin() != nullptr ? tr0->getVolumePlugin()->volParam.get() : nullptr;
                bool ok = vol != nullptr;
                if (ok)
                {
                    auto& c = vol->getCurve();
                    c.addPoint (te::TimePosition::fromSeconds (0.0), 0.2f, 0.0f, nullptr);
                    c.addPoint (te::TimePosition::fromSeconds (4.0), 0.2f, 0.0f, nullptr);
                    v.session.edit->getAutomationRecordManager().setWritingAutomation (false);
                    vol->setNormalisedParameter (0.8f, sendNotification);   /* by hand, stopped */
                    ok = c.bypass.get() && std::abs (vol->getCurrentNormalisedValue() - 0.8f) < 0.02f && v.session.overriddenCount() >= 1;
                    v.session.reenableAutomation();
                    ok = ok && ! c.bypass.get() && v.session.overriddenCount() == 0;
                    c.clear (nullptr);
                }
                expect (ok, "automation: a knob turned by hand keeps its place, AUTO's menu brings the automation back");
            }
            if (args.contains ("newwhilerec"))
            {
                /* bug #178: a new song while the old one plays and writes automation - must not crash */
                for (int round = 0; round < 3; ++round)
                {
                    auto& arm = v.session.edit->getAutomationRecordManager();
                    arm.setWritingAutomation (true);
                    v.session.surfaceTick();
                    v.session.edit->getTransport().play (false);
                    MessageManager::getInstance()->runDispatchLoopUntil (400);
                    for (auto* tr : v.session.tracks())
                        for (auto* pl : tr->pluginList.getPlugins())
                            for (auto* prm : pl->getAutomatableParameters())
                            {
                                prm->parameterChangeGestureBegin();
                                prm->setParameter (prm->getCurrentValue() * 0.5f + 0.1f, sendNotification);
                            }
                    MessageManager::getInstance()->runDispatchLoopUntil (400);
                    v.session.newSong();
                    v.session.setupSong (Session::beats | Session::synths, Session::Mode::pro);
                    MessageManager::getInstance()->runDispatchLoopUntil (300);
                }
                std::printf ("newwhilerec: survived\n");
            }
            if (args.contains ("learn"))
            {
                /* LEARN: a knob moved in the plugin + controller knob 3 turned = knob 3 drives that parameter */
                auto& sf = surface::Shared::get();
                sf.active = true;
                auto* synth = v.session.tracks()[1];
                v.session.selectTrack (synth);
                v.session.surfaceTick();
                auto* inst = instrumentOf (*synth);
                auto* target = inst != nullptr ? inst->getAutomatableParameters()[5] : nullptr;
                v.session.startKnobLearn();
                if (target != nullptr) target->setNormalisedParameter (target->getCurrentNormalisedValue() > 0.5f ? 0.1f : 0.9f, sendNotification);
                sf.knobValue[2] = 64;
                v.session.surfaceTick();
                v.session.surfaceTick();
                sf.knobValue[2] = 127;
                v.session.surfaceTick();
                std::printf ("learn: taught %s, knob 3 -> %s, value now %.2f\n", synth->state.getProperty ("d4wnKnob2").toString().toRawUTF8(),
                             target != nullptr ? target->getParameterName().toRawUTF8() : "?", target != nullptr ? target->getCurrentNormalisedValue() : -1.0f);
                expect (target != nullptr && v.session.knobOf (*target) == 2 && v.session.taughtName (2).isNotEmpty() && target->getCurrentNormalisedValue() > 0.99f, "LEARN: knob 3 drives the learned parameter");
                {   /* FORGET, asked for by a user: one knob, the controller's own knobs, PLAY - and still forgotten after a restart */
                    auto& se = v.session; auto& box = Session::controllerSettings(); const String name ("Some Box 8"); const auto had = se.surfaceName; se.surfaceName = name;
                    auto names = [&] { StringArray n; const PopupMenu m = forgetMenu (se); for (PopupMenu::MenuItemIterator it (m); it.next();) if (! it.getItem().isSectionHeader) n.add (it.getItem().text); return n.joinIntoString ("|"); };
                    for (int i = 0; i < 8; ++i) { sf.knobCC[(size_t) i] = -1; sf.knobCC2[(size_t) i] = -1; } for (auto& m : sf.transportMap) m = -1;
                    sf.source[0] = 77u; sf.knobCh = 0; sf.learning = true; box.removeValue ("knobs:" + name); box.removeValue ("transport:" + name);
                    auto turn = [&] (int cc, int val) { const bool taken = sf.knob (77u, 1, cc, val); se.surfaceTick(); return taken; };
                    expect (names().startsWith ("Knob 3:"), ("FORGET: knob 3 is in the menu (" + names() + ")").toRawUTF8()); se.forgetLearnedKnobs (5); expect (se.taughtName (2).isNotEmpty(), "FORGET: another knob changes nothing"); se.forgetLearnedKnobs (2); se.surfaceTick(); expect (se.taughtName (2).isEmpty(), "FORGET: knob 3 is free again");
                    for (int i = 0; i < 8; ++i) turn (70 + i, 30); expect (se.controllerTaught (0) && ! sf.learning.load(), "eight knobs taught");
                    se.teachTransport (1); turn (20, 127); se.teachTransport (3); turn (21, 127); expect (se.controllerTaught (1) && ! se.controllerTaught (2) && se.controllerTaught (3) && names() == "Its knobs|PLAY|REC|All of it", ("FORGET lists what was taught: " + names()).toRawUTF8());
                    se.forgetController (1); expect (! se.controllerTaught (1) && se.controllerTaught (3) && box.getValue ("transport:" + name).startsWith ("-1,-1,") && ! turn (20, 127), ("PLAY forgotten, REC stays, the button is the plugin's (" + box.getValue ("transport:" + name) + ")").toRawUTF8());
                    se.teachTransport (4); se.forgetController (4); turn (22, 127); expect (! se.controllerTaught (4), "forgotten while it waited for a button: nothing is taken any more");
                    se.forgetController (0); expect (! se.controllerTaught (0) && box.getValue ("knobs:" + name) == "off" && ! turn (70, 40) && ! se.controllerTaught (0), "its knobs forgotten: they go to the plugin and are not picked up again");
                    se.forgetController (-1); expect (names() == "Nothing was taught yet" && ! box.containsKey ("transport:" + name), ("all of it: " + names()).toRawUTF8());
                    se.startKnobLearn(); turn (71, 50); expect (sf.knobCC[0].load() == 71, "LEARN still finds a knob afterwards"); se.stopKnobLearn();
                    se.surfaceName = "MPK mini"; for (auto& k : sf.knobCC) k = 3; se.forgetController (0); expect (sf.knobCC[0].load() == 70 && sf.knobCC[7].load() == 77 && ! sf.learning.load(), "a controller D4WN knows gets its own knobs back");
                    box.removeValue ("knobs:" + name); box.removeValue ("transport:" + name); se.surfaceName = had; sf.source[0] = 0u; for (auto& k : sf.knobCC) k = -1; sf.learning = true;
                }
                v.session.forgetLearnedKnobs();   /* (4AM's are kept in the settings) */
                sf.active = false;
            }
            if (args.contains ("icons"))
            {
                /* the instrument tiles side by side: codes and names must all be the same size */
                Image im (Image::RGB, 760, 200, true);
                Graphics g (im);
                g.fillAll (theme::BG);
                const char* names[] = { "HERZRASEN", "F1VE", "4AM", "OBERBUERGERMEISTER", "DROHNE", "MF FRANZBAER", "BA-55", "DAUERWELLE" };
                for (int i = 0; i < 8; ++i) icons::draw (g, Rectangle<float> (10.0f + (float) (i % 4) * 95, 10.0f + (float) (i / 4) * 95, 88, 88), names[i], i == 0 || i == 7, false);
                const File iOut = out.getSiblingFile (out.getFileNameWithoutExtension() + "-icons.png");
                iOut.deleteFile();
                if (auto os = iOut.createOutputStream()) PNGImageFormat().writeImageToStream (im, *os);
            }
            if (args[5] == "beginner") { v.session.setMode (Session::Mode::beginner); v.applyMode(); }
            if (args[5] == "select" || args[6] == "select") v.session.selectClip (dynamic_cast<te::MidiClip*> (v.session.tracks()[1]->getClips()[0]));
            if (args.contains ("showcase"))
                for (int i = v.session.tracks().size(); --i >= 0;)
                    if (auto* c = dynamic_cast<te::MidiClip*> (v.session.tracks()[i]->getClips().getFirst())) { v.session.selectOnly (c); v.session.selectClip (c); break; }
            v.session.edit->getTransport().setPosition (v.session.edit->tempoSequence.toTime (te::BeatPosition::fromBeats (5.5)));
            MessageManager::getInstance()->runDispatchLoopUntil (200);
            if (args.contains ("floatpanel"))   /* a 4AM in a window inside D4WN */
            {
                if (auto* t = v.session.addTrack (nullptr))
                    if (auto* p = instrumentOf (*t)) { if (floatPluginHook()) floatPluginHook() (p); }
                MessageManager::getInstance()->runDispatchLoopUntil (300);
            }
            if (args.contains ("midiuse"))   /* self-test: NOTES | KNOBS | SYNC of a MIDI input, and D4WN behind a clock. Following needs a sound card that runs in real time ("follow") */
            {
                auto wait = [] (int ms) { MessageManager::getInstance()->runDispatchLoopUntil (ms); };
                auto ok = [this] (bool good, const String& what) { std::printf ("midiuse: %s %s\n", good ? "ok  " : "FAIL", what.toRawUTF8()); if (! good) ++selfTestFails; };
                auto& se = v.session;
                /* which switch lets what in */
                struct Ears : te::PhysicalMidiInputDevice::Listener { void handleIncomingMidiMessage (const MidiMessage& x) override { got.add (x.getRawData()[0]); } Array<int> got; } ears;
                MidiDeviceInfo info; info.name = "MPC XL"; info.identifier = "selftest";
                te::PhysicalMidiInputDevice dev (se.engine, info); dev.addListener (&ears);
                auto heard = [&] (int use, const MidiMessage& x) { dev.d4wnUse = use; ears.got.clear(); dev.handleIncomingMidiMessage (x, dev.getMPESourceID()); return ! ears.got.isEmpty(); };
                const auto on = MidiMessage::noteOn (1, 60, (uint8) 100), off = MidiMessage::noteOff (1, 60), cc = MidiMessage::controllerEvent (1, 74, 5), slide = MidiMessage::controllerEvent (3, 74, 5), wheel = MidiMessage::controllerEvent (1, 1, 5);
                ok (heard (3, on) && heard (3, off) && heard (3, cc) && heard (3, wheel), "NOTES + KNOBS: everything, as before");
                ok (heard (1, on) && heard (1, wheel) && heard (1, slide) && ! heard (1, cc) && ! heard (1, MidiMessage::midiMachineControlCommand (MidiMessage::mmc_play)), "NOTES alone: keys, wheel and MPE slide, no knob, no PLAY");
                ok (heard (3, MidiMessage::noteOn (1, 61, (uint8) 100)) && heard (2, MidiMessage::noteOff (1, 61)), "NOTES switched off while a key is down: it still ends");
                ok (! heard (2, on) && ! heard (2, wheel) && ! heard (2, MidiMessage::pitchWheel (1, 9000)) && heard (2, cc), "KNOBS alone: no notes");
                {   /* a keyboard on channel 3 plays and records like one on channel 1, an MPE one keeps its channels (OneChannel.h) */
                    struct Chans : te::PhysicalMidiInputDevice::Listener { void handleIncomingMidiMessage (const MidiMessage& x) override { got << x.getChannel() << " "; } String got; } ch;
                    dev.addListener (&ch);
                    auto play = [&] (const String& port, std::initializer_list<MidiMessage> l) { dev.d4wnUse = 3 | ((midiuse::clockOf (port) + 1) << 8); ch.got.clear(); for (auto& x : l) dev.handleIncomingMidiMessage (x, dev.getMPESourceID()); return ch.got.trim(); };
                    const auto one = play ("KEYS ON THREE", { MidiMessage::noteOn (3, 71, (uint8) 100), MidiMessage::controllerEvent (3, 64, 127), MidiMessage::pitchWheel (3, 9000), MidiMessage::noteOff (3, 71) });
                    ok (one == "1 1 1 1", "a keyboard on channel 3 plays on channel 1: " + one);
                    const auto mpe = play ("SOME MPE KEYS", { MidiMessage::pitchWheel (2, 8192), MidiMessage::noteOn (2, 60, (uint8) 100), MidiMessage::pitchWheel (3, 8192), MidiMessage::noteOn (3, 64, (uint8) 100), MidiMessage::noteOff (2, 60), MidiMessage::noteOff (3, 64) });
                    ok (mpe == "2 2 3 3 2 3", "an MPE keyboard keeps its channels: " + mpe);
                    dev.removeListener (&ch);
                }
                ok (! heard (4, on) && ! heard (4, cc) && ! heard (7, MidiMessage::midiClock()), "SYNC alone: nothing plays, and a clock never goes to a track");
                /* the clock's own arithmetic: 123.4 BPM over a trembling cable */
                {
                    midiuse::Clock c; Random r (5); const uint8 f8 = 0xf8, fa = 0xfa, fc = 0xfc, fb = 0xfb; const double step = 60.0 / 123.4 / 24.0; double t = 100.0; int k = 0;
                    auto tick = [&] (int n) { for (int i = 0; i < n; ++i, ++k) c.message (&f8, 1, t + k * step + r.nextDouble() * 0.003); };
                    tick (60); auto a = c.state (t + (k - 1) * step + 0.002);
                    ok (a.there && ! a.running && std::abs (a.bpm - 123.4) < 0.3, "123.4 BPM is read as " + String (a.bpm, 2));
                    c.message (&fa, 1, t + k * step - 0.001); tick (97); a = c.state (t + (k - 1) * step);
                    ok (a.running && std::abs (a.beat - 4.0) < 0.01, "four beats after START it is on beat " + String (a.beat, 3));
                    c.message (&fc, 1, t); tick (30); a = c.state (t + k * step); ok (! a.running && std::abs (a.beat - 97.0 / 24.0) < 0.001, "STOP: it stands");
                    c.message (&fb, 1, t); tick (24); ok (std::abs (c.state (t + (k - 1) * step).beat - (97.0 + 23.0) / 24.0) < 0.01, "CONTINUE goes on from there");
                    c.message (&fc, 1, t); const uint8 spp[] = { 0xf2, 32, 0 }; c.message (spp, 3, t); c.message (&fb, 1, t); tick (1); ok (std::abs (c.state (t + (k - 1) * step).beat - 8.0) < 0.01, "a song position is taken");
                    ok (! c.state (t + k * step + 2.0).there, "the cable is out: no clock any more");
                }
                if (args.contains ("follow"))
                {
                    const String port ("MPC XL"); dev.d4wnUse = 7 | ((midiuse::clockOf (port) + 1) << 8);
                    se.setPortUse (port, 7); wait (200); ok (se.clockMaster() == port, "SYNC: D4WN follows it");
                    std::atomic<double> step { 60.0 / 97.3 / 24.0 }; std::atomic<int> cmd { 0 }; std::atomic<bool> quit { false }; std::atomic<int> ticks { -1 }; std::atomic<double> tickAt { 0 };
                    std::thread box ([&] {
                        Random r (3); double next = Time::getMillisecondCounterHiRes() * 0.001;
                        while (! quit)
                        {
                            while (Time::getMillisecondCounterHiRes() * 0.001 < next) Thread::sleep (1);
                            if (const int c = cmd.exchange (0); c != 0) { if (c == 0xfa) ticks = -1; dev.handleIncomingMidiMessage (c == 0xfa ? MidiMessage::midiStart() : c == 0xfb ? MidiMessage::midiContinue() : MidiMessage::midiStop(), 0); if (c == 0xfc) ticks = -100000; }
                            ++ticks; tickAt = next;
                            dev.handleIncomingMidiMessage (MidiMessage::midiClock(), 0);
                            next += step.load();
                        }
                    });
                    wait (2500);
                    ok (se.clockLeads() && std::abs (se.bpm() - 97.3) < 0.06, "its tempo: " + String (se.bpm(), 2));
                    se.setBpm (140); ok (std::abs (se.bpm() - 97.3) < 0.06, "BPM by hand: the clock keeps it");
                    auto& tr = se.edit->getTransport(); tr.looping = false;
                    auto offMs = [&] { const double n = Time::getMillisecondCounterHiRes() * 0.001, beat = ticks.load() / 24.0 + (n - tickAt.load()) / step.load() / 24.0;
                                       auto* c = se.edit->getCurrentPlaybackContext(); return c == nullptr ? 9999.0 : (se.edit->tempoSequence.toBeats (c->getAudibleTimelineTime()).inBeats() - beat) * step.load() * 24.0 * 1000.0; };
                    auto worst = [&] (int ms) { double w = 0; for (int i = 0; i < ms / 50; ++i) { wait (50); w = jmax (w, std::abs (offMs())); } return w; };
                    cmd = 0xfa; wait (400); ok (tr.isPlaying(), "START: it plays");
                    for (int i = 0; i < 6; ++i) { std::printf ("midiuse:      %.1f ms off\n", offMs()); wait (400); }
                    const double w1 = worst (8000); ok (w1 < 15.0, "in step for 8 s, never more than " + String (w1, 1) + " ms off");
                    step = 60.0 / 104.0 / 24.0; wait (5000); ok (std::abs (se.bpm() - 104.0) < 0.06, "the box is turned up: " + String (se.bpm(), 2));
                    const double w2 = worst (5000); ok (w2 < 15.0, "and still in step: " + String (w2, 1) + " ms");
                    cmd = 0xfc; wait (400); ok (! tr.isPlaying(), "STOP: it stops");
                    cmd = 0xfa; wait (1000); ok (tr.isPlaying() && se.beatsNow() < 4.0, "START again: from the top");
                    quit = true; box.join(); wait (1200);
                    ok (! se.clockLeads() && tr.isPlaying(), "the cable is out: D4WN plays on");
                    se.setBpm (120); ok (std::abs (se.bpm() - 120) < 0.01, "and the tempo is yours again");
                    se.stop(); se.setPortUse (port, 3); ok (se.clockMaster().isEmpty(), "SYNC off");
                }
                if (args.contains ("midipic"))   /* the page with devices on it: /tmp/midi-setup.png */
                {
                    const StringArray names { "Launchkey Mini MK4 37 MIDI", "Launchkey Mini MK4 37 DAW", "MPC XL MIDI 1" };
                    Session::testKeyboards() = names; Session::testOutputs() = { "Launchkey Mini MK4 37 MIDI", "MPC XL MIDI 1" };
                    for (auto& n : names) { [[maybe_unused]] auto r = se.engine.getDeviceManager().createVirtualMidiDevice (n); }
                    for (int i = 0; i < 12; ++i) { wait (500); if (se.midiPorts().size() > 2) break; }
                    se.enableInputs(); se.setPortUse (names[2], 5);
                    std::atomic<bool> quit { false };
                    std::thread box ([&] { const uint8 f8 = 0xf8; auto& c = midiuse::clock (midiuse::clockOf (names[2])); while (! quit) { c.message (&f8, 1, Time::getMillisecondCounterHiRes() * 0.001); Thread::sleep (20); } });
                    v.openSetup(); wait (300); v.setup()->show (3); wait (1500);
                    ok (v.setup()->overlaps() == 0, "the page: nothing touches or is cut off");
                    for (int part = 0; part < 2; ++part)
                    {
                        if (part == 1) { MouseWheelDetails w; w.deltaX = 0; w.deltaY = -10.0f; w.isReversed = w.isInertial = false; w.isSmooth = true; if (auto* peer = v.setup()->getPeer()) peer->handleMouseWheel (MouseInputSource::InputSourceType::mouse, { 400.0f, 300.0f }, Time::currentTimeMillis(), w); wait (300); }
                        File o ("/tmp/midi-setup" + String (part) + ".png"); o.deleteFile(); FileOutputStream os (o); PNGImageFormat().writeImageToStream (v.setup()->createComponentSnapshot (v.setup()->getLocalBounds(), true, 1.5f), os);
                    }
                    { File o ("/tmp/midi-top.png"); o.deleteFile(); FileOutputStream os (o); PNGImageFormat().writeImageToStream (v.createComponentSnapshot ({ 0, 0, v.getWidth(), 110 }, true, 1.5f), os); }
                    quit = true; box.join(); se.setPortUse (names[2], 3); Session::testOutputs().clear();
                }
                dev.removeListener (&ears);
                std::printf ("midiuse: %s\n", selfTestFails == 0 ? "PASSED" : "FAILED");
            }
            if (args.contains ("startpic")) selfTestFails += testStart (args);   /* the start screen: TestStart.h */
            if (args.contains ("photos")) selfTestFails += photosTest (v, args);      /* photos of somebody else's plugins: TestPhotos.h */
            if (args.contains ("miditake")) selfTestFails += midiTakeTest (v);      /* notes lie where they were played */
            if (args.contains ("panelswap")) selfTestFails += testPanelSwap (v, args);
            if (args.contains ("ideareal")) selfTestFails += ideaReal (v, args);
            if (args.contains ("phonelink")) selfTestFails += PhoneTest { v }.run();      /* PHONE LINK, with a stand-in phone */
            for (auto& x : args) if (x.startsWith ("phoneserve=")) selfTestFails += PhoneTest { v }.serve (x.substring (11).getIntValue());
            if (args.contains ("audiorec")) selfTestFails += AudioRecTest { v }.run();      /* recording a microphone or a synth onto an audio track, and an external synth part by part */
            if (args.contains ("docpics")) selfTestFails += DocPics { v }.run();      /* the pictures of the manual: no test */
            if (args.contains ("handtools")) selfTestFails += ToolsTest { v }.run();      /* HAND, WARP, COLOUR, and MUTE / SOLO / READ / WRITE for every track */
            if (args.contains ("crate")) selfTestFails += CrateTest { v }.run();      /* the CRATE */
            if (args.contains ("dawnhears")) selfTestFails += earsTest (v);      /* Dawn dances to what comes out, not only to PLAY */
            if (args.contains ("mixfaders")) selfTestFails += FadersTest::run (v);      /* the mixer on any controller, LIVE's clips into the arrangement */
            if (args.contains ("fouramtest")) selfTestFails += fourAmTest (v);                    /* 4AM: both sounds, presets, LEARN on a macro, its panel */
            if (args.contains ("notetools")) selfTestFails += NotesTest { v }.run();      /* the note editor: tools, bars, zoom, lanes */
            if (args.contains ("templates")) selfTestFails += templatesTest (v);      /* FILE > Save as template, MINE on the start screen */
            if (args.contains ("zoomcost")) selfTestFails += CrackleTest::zoomCost (v);
            if (args.contains ("zoneplugins")) selfTestFails += CrackleTest::zonePlugins (v, args);
            if (args.contains ("phoneglide")) { PhoneGlideTest t { v }; t.args = args; selfTestFails += t.run(); }      /* a finger on the phone must not scratch */
            if (args.contains ("crackle")) selfTestFails += CrackleTest::run (v, args);   /* clicking around while a song plays: TestCrackle.h */
            if (args.contains ("hands")) selfTestFails += testHands (v, args);   /* takes, Del, a new track, notes from a track: TestTakes.h */
            if (args.contains ("inputs")) selfTestFails += testInputs (v, args);   /* real synths on the sound card's inputs: TestInputs.h */
            if (args.contains ("external")) selfTestFails += testExternal (v, args);   /* an external synth: TestExternal.h */
            if (args.contains ("twokeys"))   /* two keyboards, two tracks (virtual inputs stand in for the hardware): who sounds, who records, one of them gone. Sound needs a sound card */
            {
                auto wait = [] (int ms) { MessageManager::getInstance()->runDispatchLoopUntil (ms); };
                auto ok = [this] (bool good, const String& what) { std::printf ("twokeys: %s %s\n", good ? "ok  " : "FAIL", what.toRawUTF8()); if (! good) ++selfTestFails; };
                auto& se = v.session; auto& dm = se.engine.getDeviceManager();
                const String mini ("Launchkey Mini MK4 37"), big ("Launchkey MK4 61");
                Session::testKeyboards() = { mini, big };
                if (dm.deviceManager.getCurrentAudioDevice() == nullptr) { TestCard::plugIn (se.engine); wait (400); }   /* so the sound is checked everywhere */
                for (auto& n : { mini, big }) { [[maybe_unused]] auto r = dm.createVirtualMidiDevice (n); }
                for (int i = 0; i < 12; ++i) { wait (500); if (dm.getMidiInDevices().size() > 2) break; }   /* (known from the last run: the engine lists its inputs 4 s after the start) */
                se.enableInputs(); wait (300);
                auto device = [&] (const String& n) -> te::MidiInputDevice* { for (auto& d : dm.getMidiInDevices()) if (d != nullptr && d->getName() == n) return d.get(); return nullptr; };
                ok (device (mini) != nullptr && device (big) != nullptr, "two keyboards are there");
                if (device (mini) != nullptr && device (big) != nullptr)
                {
                    auto* a = se.addTrack (nullptr); a->setName ("PEQUOD"); auto* b = se.addTrack (nullptr); b->setName ("HEISSE LUFT"); wait (600);
                    auto plays = [&] (const String& n) { StringArray out; for (auto* in : se.edit->getAllInputDevices()) if (in->getInputDevice().getName() == n) for (auto id : in->getTargets()) for (auto* t : se.tracks()) if (t->itemID == id) out.add (t->getName()); return out.joinIntoString ("+"); };
                    auto is = [&] (const String& m, const String& g, const String& what) { const auto pm = plays (mini), pg = plays (big); ok (pm == m && pg == g, what + " (Mini: " + pm + ", 61: " + pg + ")"); };
                    is ("HEISSE LUFT", "HEISSE LUFT", "nothing chosen: both play the selected track");
                    se.setKeys (*a, mini); is ("PEQUOD", "HEISSE LUFT", "PEQUOD takes the Mini, the 61 stays on HEISSE LUFT");
                    se.selectTrack (a); is ("PEQUOD", "HEISSE LUFT", "PEQUOD selected: the 61 still plays HEISSE LUFT");
                    se.setKeys (*b, big); se.selectTrack (a); is ("PEQUOD", "HEISSE LUFT", "both have their own"); se.selectTrack (b); is ("PEQUOD", "HEISSE LUFT", "whatever is selected");
                    auto* c = se.addTrack (nullptr); c->setName ("THIRD"); is ("PEQUOD", "HEISSE LUFT", "a third track takes neither");
                    /* what sounds */
                    auto loud = [&] (te::AudioTrack& t, const String& n, int note) {
                        te::LevelMeasurer::Client cl; auto* m = t.getLevelMeterPlugin(); if (m == nullptr) return -1.0f; m->measurer.addClient (cl); wait (2500); cl.getAndClearAudioLevel (0); cl.getAndClearAudioLevel (1);
                        auto on = MidiMessage::noteOn (1, note, (uint8) 110); on.setTimeStamp (Time::getMillisecondCounterHiRes() * 0.001); device (n)->handleIncomingMidiMessage (nullptr, on);
                        float db = -100; for (int i = 0; i < 12; ++i) { wait (50); db = jmax (db, cl.getAndClearAudioLevel (0).dB, cl.getAndClearAudioLevel (1).dB); }
                        auto offm = MidiMessage::noteOff (1, note); offm.setTimeStamp (Time::getMillisecondCounterHiRes() * 0.001); device (n)->handleIncomingMidiMessage (nullptr, offm);
                        m->measurer.removeClient (cl); return db; };
                    if (dm.deviceManager.getCurrentAudioDevice() != nullptr)
                    {
                        const float am = loud (*a, mini, 60), ag = loud (*a, big, 60), bm = loud (*b, mini, 60), bg = loud (*b, big, 60);
                        ok (am > -50 && bg > -50 && ag < -65 && bm < -65 /* (the end of the note before may still ring) */, "each hears only its own: PEQUOD " + String (am, 0) + " / " + String (ag, 0) + " dB, HEISSE LUFT " + String (bm, 0) + " / " + String (bg, 0) + " dB (Mini / 61)");
                    }
                    else std::printf ("twokeys: no sound card, the sound was not checked\n");
                    /* layers: one keyboard, two synths (asked for by a user) */
                    if (dm.deviceManager.getCurrentAudioDevice() != nullptr)
                    {
                        wait (1500); const float before = loud (*c, mini, 60);
                        se.setNotesFrom (*c, a); wait (300);
                        const float with = loud (*c, mini, 60), first = loud (*a, mini, 60);
                        se.setNotesFrom (*c, nullptr); wait (1500); const float after = loud (*c, mini, 60);
                        ok (before < -65 && with > -50 && first > -50 && after < -65, "layer: THIRD sounds along with PEQUOD, live (" + String (before, 0) + " / " + String (with, 0) + " / " + String (first, 0) + " / " + String (after, 0) + " dB)");
                    }
                    /* R on both, and both keep it whatever is selected */
                    se.setArmed (*a, true); se.setArmed (*b, true); se.selectTrack (a); se.selectTrack (c); se.selectTrack (b);
                    ok (se.isArmed (*a) && se.isArmed (*b), "both armed, and it stays when you select"); is ("PEQUOD", "HEISSE LUFT", "arming moves nothing");
                    if (dm.deviceManager.getCurrentAudioDevice() != nullptr)
                    {
                        auto notes = [] (te::AudioTrack& t) { int n = 0, sum = 0; for (auto* k : t.getClips()) if (auto* m = dynamic_cast<te::MidiClip*> (k)) for (auto* x : m->getSequence().getNotes()) { ++n; sum += x->getNoteNumber(); } return std::pair (n, sum); };
                        se.edit->getTransport().looping = false; se.edit->getTransport().setPosition ({}); se.edit->getTransport().record (false); wait (300);
                        auto hit = [&] (const String& n, int note) { auto on = MidiMessage::noteOn (1, note, (uint8) 100); on.setTimeStamp (Time::getMillisecondCounterHiRes() * 0.001); device (n)->handleIncomingMidiMessage (nullptr, on); wait (120);
                                                                     auto f = MidiMessage::noteOff (1, note); f.setTimeStamp (Time::getMillisecondCounterHiRes() * 0.001); device (n)->handleIncomingMidiMessage (nullptr, f); wait (80); };
                        hit (mini, 40); hit (big, 80); hit (mini, 41); wait (200);
                        se.edit->getTransport().stopRecording (false); se.edit->getTransport().stop (false, false); wait (900);
                        const auto na = notes (*a), nb = notes (*b);
                        ok (na == std::pair (2, 81) && nb == std::pair (1, 80), "recorded together, each on its own track: " + String (na.first) + " and " + String (nb.first) + " notes");
                    }
                    se.setArmed (*a, false); se.setArmed (*b, false);
                    /* pictures */
                    se.selectTrack (a); wait (700);
                    { Image img (Image::RGB, v.getWidth(), v.getHeight(), true); Graphics g (img); v.paintEntireComponent (g, true); FileOutputStream os (File::getCurrentWorkingDirectory().getChildFile ("twokeys.png")); os.setPosition (0); os.truncate(); PNGImageFormat().writeImageToStream (img, os); }
                    v.openSetup (setupui::controllers); wait (400);
                    ok (v.setup()->overlaps() == 0, "setup: nothing touches or is cut off");
                    { auto& w = *v.setup(); PNGImageFormat png; FileOutputStream os (File::getCurrentWorkingDirectory().getChildFile ("twokeys-setup.png")); os.setPosition (0); os.truncate(); png.writeImageToStream (w.createComponentSnapshot (w.getLocalBounds(), true, 1.0f), os); }
                    ok (v.setup()->pressAll() > 0, "setup: the switches go there and back"); wait (300);
                    /* off, on, saved, gone */
                    se.setPortOn (big, false); wait (500); ok (! device (big)->isEnabled(), "switched off in SETUP"); se.enableInputs(); ok (! device (big)->isEnabled(), "and it stays off");
                    se.selectTrack (b); ok (plays (mini) == "PEQUOD", "its track is not left with somebody else's keyboard");
                    se.setPortOn (big, true); wait (500); is ("PEQUOD", "HEISSE LUFT", "on again: as before");
                    if (auto x = a->state.createCopy(); true) ok (x["d4wnKeyboard"].toString() == mini, "it is in the song");
                    se.deleteTrack (a); wait (300); se.selectTrack (c); is ("THIRD", "HEISSE LUFT", "PEQUOD deleted: the Mini plays the selected track again");
                    se.setKeys (*b, {}); se.selectTrack (b); is ("HEISSE LUFT", "HEISSE LUFT", "back to ALL KEYS");
                }
                std::printf ("twokeys: %s\n", selfTestFails == 0 ? "PASSED" : "FAILED");
            }
            if (args.contains ("keysdev"))   /* KEYS: the computer keyboard's virtual MIDI input exists and takes notes */
            {
                v.session.setComputerKeys (true);
                MessageManager::getInstance()->runDispatchLoopUntil (600);   /* the engine adds the input a moment later */
                bool found = false;
                for (auto& d : v.session.engine.getDeviceManager().getMidiInDevices()) if (d != nullptr && d->getName() == "D4WN KEYS") found = true;
                v.session.keysNote (60, true); v.session.keysNote (60, false);
                for (auto& d : v.session.engine.getDeviceManager().getMidiInDevices()) if (d != nullptr) std::printf ("keys: midi in %s\n", d->getName().toRawUTF8());
                const bool midi = ! v.session.engine.getDeviceManager().getMidiInDevices().empty();   /* a machine without any MIDI system has no inputs at all */
                expect (found || ! midi, "KEYS: the virtual MIDI input D4WN KEYS is there");
                std::printf ("keys: device %s\n", found ? "found" : "missing");
            }
            if (args.contains ("glide"))   /* FOLLOW: the song runs smoothly under a playhead that stands still, in TRACK and in BEAT */
            {
                const String err = glideMathTest();
                expect (err.isEmpty(), ("glide: " + err).toRawUTF8());
                struct Win : DocumentWindow { Win (Component& c) : DocumentWindow ("glide", Colours::black, 0) { setContentNonOwned (&c, true); setVisible (true); } };
                Win win (v);
                auto& se = v.session; auto& tr = se.edit->getTransport(); auto& ts = se.edit->tempoSequence;
                tr.looping = false; se.setFollow (true);
                auto* longClip = se.tracks()[0] != nullptr ? se.addClip (*se.tracks()[0], te::BeatPosition::fromBeats (0), te::BeatDuration::fromBeats (400)) : nullptr;
                if (longClip != nullptr) for (int i = 0; i < 400; ++i) longClip->getSequence().addNote (48 + i % 12, te::BeatPosition::fromBeats (i), te::BeatDuration::fromBeats (0.5), 90, 0, nullptr);
                tr.play (false);
                MessageManager::getInstance()->runDispatchLoopUntil (6000);   /* the engine is up, its devices are looked through */
                if (! tr.isPlaying()) tr.play (false);
                const double e0 = se.beatsNow(); MessageManager::getInstance()->runDispatchLoopUntil (600);
                const bool runs = se.beatsNow() > e0 + 0.2;          /* no sound card (a build machine): nothing plays, only the maths */
                std::printf ("glide: %s\n", runs ? "with sound" : "maths ok, no sound card");
                for (int view : runs ? std::vector<int> { 1, 0 } : std::vector<int>())
                {
                    v.setView (view);
                    if (! tr.isPlaying()) tr.play (false);
                    tr.setPosition (ts.toTime (te::BeatPosition::fromBeats (120.0)));
                    MessageManager::getInstance()->runDispatchLoopUntil (2500);
                    auto left = [&] { return view == 1 ? v.arrangement().viewLeft() : v.beatGrid().viewLeft(); };
                    auto head = [&] { return view == 1 ? v.arrangement().headPlace() : v.beatGrid().headPlace(); };
                    auto strips = [&] { return view == 1 ? v.arrangement().stripsDrawn() : v.beatGrid().stripsDrawn(); };
                    const float h0 = head(); const double l0 = left(), t0 = Time::getMillisecondCounterHiRes(); const int s0 = strips();
                    float off = 0; double was = l0; int moves = 0; bool back = false;
                    while (Time::getMillisecondCounterHiRes() - t0 < 4000)
                    {
                        MessageManager::getInstance()->runDispatchLoopUntil (2);
                        off = jmax (off, std::abs (head() - h0));
                        if (left() < was - 0.06) back = true;   /* a pixel is nothing: it is rounded to them */
                        if (left() != was) { ++moves; was = left(); }
                    }
                    const double secs = (Time::getMillisecondCounterHiRes() - t0) * 0.001;
                    std::printf ("glide: %s playhead at %.1f, moved %.2f px; %.1f beats in %.1f s, %.0f steps a second; %.1f ms a picture, %d strips drawn\n",
                                 view == 1 ? "TRACK" : "BEAT", h0, off, left() - l0, secs, moves / secs, view == 1 ? v.arrangement().paintCost() : v.beatGrid().paintCost(), strips() - s0);
                    expect (tr.isPlaying() && left() > l0 + 2.0, "glide: the song does not move");
                    expect (off < 0.01f, "glide: the playhead does not stand still");
                    expect (! back, "glide: the song runs backwards");
                    if (view == 1 && args.contains ("glidepic"))
                    {
                        auto a = v.createComponentSnapshot (v.getLocalBounds(), true, 1.0f);
                        tr.stop (false, false); MessageManager::getInstance()->runDispatchLoopUntil (300);
                        auto b = v.createComponentSnapshot (v.getLocalBounds(), true, 1.0f);
                        int k = 0; for (auto* im : { &a, &b }) { const File f = out.getSiblingFile (out.getFileNameWithoutExtension() + (k++ == 0 ? "-run.png" : "-stop.png")); f.deleteFile(); if (auto os = f.createOutputStream()) PNGImageFormat().writeImageToStream (*im, *os); }
                    }
                }
                win.clearContentComponent();
            }
            if (args.contains ("timeshown"))   /* the display counts minutes and seconds */
            {
                v.session.setUiSetting ("posTime", 1);
                expect (TopBar::clockText (83.46) == "1:23.4" && TopBar::clockText (3605.0) == "1:00:05.0" && TopBar::clockText (-1.0) == "0:00.0", "TIME: the display's text");
                std::printf ("timeshown: song %s\n", TopBar::clockText (v.session.songSeconds()).toRawUTF8());
                if (! args.contains ("timestay")) v.session.setUiSetting ("posTime", 0);
            }
            if (args.contains ("sololamp"))   /* a song saved with a track on SOLO says so when it opens, and one click in the display hears all of it */
            {
                auto& se = v.session;
                auto wait = [] (int ms) { MessageManager::getInstance()->runDispatchLoopUntil (ms); };
                wait (150);
                expect (se.soloed().isEmpty() && ! v.soloLamp().isVisible(), "SOLO: the lamp is on without a solo");
                const File was = se.file, song = File::getSpecialLocation (File::tempDirectory).getChildFile ("d4wn-solo.d4wn");
                auto* last = se.tracks().getLast(); last->setSolo (true);
                const String name = last->getName();
                se.saveTo (song); last->setSolo (false);
                expect (se.load (song) && se.soloed() == StringArray (name), "SOLO: not kept in the song");
                expect (se.status.contains ("SOLO is on (" + name + ")"), "SOLO: the song opens silent and nothing says why");
                wait (150);
                expect (v.soloLamp().isVisible() && v.soloLamp().getParentComponent()->getLocalBounds().contains (v.soloLamp().getBounds()), "SOLO: no lamp in the display");
                if (! args.contains ("solostay"))
                {
                    const auto mid = v.soloLamp().getLocalBounds().getCentre().toFloat(); const auto now = Time::getCurrentTime();
                    v.soloLamp().mouseUp (MouseEvent (Desktop::getInstance().getMainMouseSource(), mid, {}, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &v.soloLamp(), &v.soloLamp(), now, mid, now, 1, false));
                    wait (150);
                    expect (se.soloed().isEmpty() && ! v.soloLamp().isVisible(), "SOLO: a click on the lamp does not end it");
                }
                std::printf ("sololamp: %s\n", name.toRawUTF8());
                song.deleteFile(); se.file = was;
            }
            if (args.contains ("repeatsteps"))
            {
                const String err = v.session.repeatTest();
                expect (err.isEmpty(), ("REPEAT: " + err).toRawUTF8());
                std::printf ("repeat: %s\n", err.isEmpty() ? "ok" : err.toRawUTF8());
            }
            if (args.contains ("uisize"))   /* 125 %: a window, everything in it bigger, never bigger than the screen */
            {
                const Rectangle<int> hd (1920, 1040), small (1366, 728);
                expect (uiSizeByDpi (184, 1.0) == 150 && uiSizeByDpi (109, 1.0) == 100 && uiSizeByDpi (163, 1.0) == 125 && uiSizeByDpi (220, 2.0) == 100
                        && uiSizeByDpi (0, 1.0) == 100 && uiSizeByDpi (900, 1.0) == 100, "size: by itself, from how fine the screen is");
                expect (uiSizeFor (125, hd) == 125 && uiSizeFor (200, hd) == 150 && uiSizeFor (150, small) == 110, "size: what fits a screen");
                struct Win : DocumentWindow { Win (Component& c) : DocumentWindow ("size", Colours::black, 0) { setContentNonOwned (&c, true); setVisible (true); } };
                Win win (v);
                const auto old = win.getBounds();
                applyUiSize (&win, 125);
                MessageManager::getInstance()->runDispatchLoopUntil (600);
                const auto* d = Desktop::getInstance().getDisplays().getPrimaryDisplay();
                std::printf ("uisize: %s -> %s on %s\n", old.toString().toRawUTF8(), win.getBounds().toString().toRawUTF8(), d->userArea.toString().toRawUTF8());
                expect (d->userArea.contains (win.getBounds()), "size: the window is bigger than the screen");
                applyUiSize (&win, 100);
                MessageManager::getInstance()->runDispatchLoopUntil (300);
                win.clearContentComponent();
            }
            if (args.contains ("clicklit"))   /* CLICK, PRE and REC lit together (the top bar as during a count-in) */
            {
                v.session.edit->clickTrackEnabled = true;
                v.session.edit->setCountInMode (te::Edit::CountIn::twoBar);
            }
            if (args.contains ("desk")) v.demoDesk();   /* the CONTROL ROOM on the right */
            if (args.contains ("meters")) v.demoMeters();
            /* every button asked whether it is lit - hidden ones too (the neon asks them all; a crash here once
               killed the start on Windows: the master's mute asked a track the master doesn't have) */
            { int lit = 0; for (auto* c : CapButton::all()) lit += c->lit() ? 1 : 0; std::printf ("buttons: %d, lit %d\n", CapButton::all().size(), lit); }
            if (args.contains ("scan")) v.demoScan();
            auto img = v.createComponentSnapshot (v.getLocalBounds(), true, 1.0f);
            out.deleteFile();
            if (auto os = out.createOutputStream()) PNGImageFormat().writeImageToStream (img, *os);
        }
        if (selfTestFails > 0) setApplicationReturnValue (1);
        quit();
    }

    /* D4WN --tunetest <plugin.vst3|builtin> [mono] [out folder]: a chord (mono: its E) with M1CR0 off and on (Just Intonation),
       listened to: how many cents each note moved. Fails if it is not what the scale says */
    void tuneTest (const StringArray& args)
    {
        const bool mono = args.contains ("mono");
        bool ok = true;
        std::array<std::array<double, 3>, 2> hz {};
        const int keys[3] = { 60, 64, 67 };
        for (int on = 0; on < 2; ++on)
        {
            Session s (*engine);
            s.setupSong (Session::synths, Session::Mode::pro);
            for (auto* x : s.tracks()) if (Session::isInstrumentTrack (*x)) x->setMute (true);
            const PluginDescription* d = nullptr;
            OwnedArray<PluginDescription> found;
            auto& pm = engine->getPluginManager();
            if (args[1] != "builtin")
            {
                for (auto* f : pm.pluginFormatManager.getFormats()) if (f->getName() == "VST3") pm.knownPluginList.scanAndAddFile (args[1], true, found, *f);
                if (found.isEmpty()) { std::printf ("tunetest: plugin not loaded\n"); setApplicationReturnValue (1); quit(); return; }
                d = found[0];
            }
            auto* t = s.addTrack (d);
            auto* c = t != nullptr ? s.addClip (*t, te::BeatPosition::fromBeats (0), te::BeatDuration::fromBeats (16)) : nullptr;
            if (c == nullptr) { ok = false; break; }
            for (auto* p : t->pluginList.getPlugins()) if (auto* a = dynamic_cast<FourAmPlugin*> (p)) for (int q : { (int) fouram::DETUNE, (int) fouram::MIX }) a->params[q]->setParameter (0.0f, dontSendNotification);
            for (int k : keys) if (! mono || k == 64) c->getSequence().addNote (k, te::BeatPosition::fromBeats (1), te::BeatDuration::fromBeats (14), 100, 0, nullptr);
            if (on != 0) if (auto* m = s.addNoteFx (*t, notefx::TUNING)) { m->put ("root", 0); m->put ("mono", mono ? 1 : 0); }
            MessageManager::getInstance()->runDispatchLoopUntil (300);
            const File out = args[args.size() - 1].endsWith ("/") ? File::getCurrentWorkingDirectory().getChildFile (args[args.size() - 1]).getChildFile (on != 0 ? "on.wav" : "off.wav") : File::createTempFile (".wav");
            out.deleteFile();
            ok = te::Renderer::renderToFile (*s.edit, out, false) && ok;
            AudioFormatManager fm; fm.registerBasicFormats();
            if (std::unique_ptr<AudioFormatReader> rd (fm.createReaderFor (out)); rd != nullptr)
            {
                constexpr int order = 17, N = 1 << order;
                std::vector<float> x ((size_t) N * 2, 0.0f);
                AudioBuffer<float> b ((int) rd->numChannels, N); b.clear();
                rd->read (&b, 0, N, (int64) (rd->sampleRate * 1.5), true, true);
                for (int i = 0; i < N; ++i) x[(size_t) i] = b.getSample (0, i) * (0.5f - 0.5f * std::cos (MathConstants<float>::twoPi * (float) i / (float) N));
                dsp::FFT (order).performFrequencyOnlyForwardTransform (x.data());
                for (int k = 0; k < 3; ++k)
                {
                    const double f0 = MidiMessage::getMidiNoteInHertz (keys[k]), bin = rd->sampleRate / N;
                    int best = 0; float top = 0;
                    for (int i = (int) (f0 * 0.975 / bin); i < (int) (f0 * 1.025 / bin); ++i) if (x[(size_t) i] > top) { top = x[(size_t) i]; best = i; }
                    if (best < 1) continue;
                    const double l = std::log (x[(size_t) best - 1] + 1e-9), m = std::log (top + 1e-9), r = std::log (x[(size_t) best + 1] + 1e-9);
                    hz[(size_t) on][(size_t) k] = (best + 0.5 * (l - r) / (l - 2 * m + r)) * bin;
                }
            }
        }
        const double want[3] = { 0.0, -13.686, 1.955 };
        for (int k = 0; k < 3; ++k)
        {
            if (mono && k != 1) continue;
            const double moved = 1200.0 * std::log2 (jmax (1.0, hz[1][(size_t) k]) / jmax (1.0, hz[0][(size_t) k]));
            std::printf ("tunetest: key %d  %.2f Hz -> %.2f Hz  %+.1f cents (the scale: %+.1f)\n", keys[k], hz[0][(size_t) k], hz[1][(size_t) k], moved, want[k]);
            ok = ok && std::abs (moved - want[k]) < 1.5;
        }
        std::printf ("tunetest: %s\n", ok ? "ok" : "FAILED");
        setApplicationReturnValue (ok ? 0 : 1);
        quit();
    }

    /* D4WN --render <plugin.vst3|builtin> <out.wav>: a song with beats, the 4AM synth and (if given) a plugin
       playing a GM drum pattern, rendered offline through the whole master chain; fails if silent or broken */
    /* --song <song.d4wn> <out.wav> [folder with vst3s] [nosolo]: a song somebody sent. What it lacks here, what is on solo or mute,
       and how loud its export is, ten seconds at a time (tools: for bug reports) */
    int hearSong (const StringArray& args)
    {
        if (args.size() < 3) { std::printf ("song: --song <song.d4wn> <out.wav> [vst3 folder] [nosolo]\n"); return 2; }
        const auto at = [&] (int i) { return File::getCurrentWorkingDirectory().getChildFile (args[i].unquoted()); };
        if (args.size() > 3 && args[3] != "nosolo")
            for (auto& v : at (3).findChildFiles (File::findDirectories, true, "*.vst3"))
            {
                OwnedArray<PluginDescription> found;
                for (auto* f : engine->getPluginManager().pluginFormatManager.getFormats())
                    if (f->getName() == "VST3") engine->getPluginManager().knownPluginList.scanAndAddFile (v.getFullPathName(), true, found, *f);
                std::printf ("song: %s %s\n", v.getFileName().toRawUTF8(), found.isEmpty() ? "NOT LOADED" : "found"); std::fflush (stdout);
            }
        Session s (*engine);
        s.revealExports = false;
        if (! s.load (at (1))) { std::printf ("song: does not open\n"); return 1; }
        std::printf ("song: D4WN says: %s\n", s.status.toRawUTF8());
        MessageManager::getInstance()->runDispatchLoopUntil (2500);
        if (args.contains ("nosolo")) for (auto* t : s.tracks()) t->setSolo (false);
        for (auto* t : s.tracks())
            if (t->isSolo (false) || t->isMuted (false)) std::printf ("song: %s%s%s\n", t->getName().toRawUTF8(), t->isSolo (false) ? " SOLO" : "", t->isMuted (false) ? " MUTE" : "");
        const File out = at (2);
        out.deleteFile();
        s.exportSong (out);
        while (s.exporting()) MessageManager::getInstance()->runDispatchLoopUntil (50);
        AudioFormatManager fm; fm.registerBasicFormats();
        std::unique_ptr<AudioFormatReader> rd (fm.createReaderFor (out));
        if (rd == nullptr) { std::printf ("song: no export\n"); return 1; }
        const auto ten = (int64) (rd->sampleRate * 10.0);
        for (int64 p = 0; p < rd->lengthInSamples; p += ten)
        {
            Range<float> r[2]; rd->readMaxLevels (p, jmin (ten, rd->lengthInSamples - p), r, 2);
            const float peak = jmax (r[0].getEnd(), -r[0].getStart(), r[1].getEnd(), -r[1].getStart());
            std::printf ("song: %4d s  %6.1f dB\n", (int) (p / (int64) rd->sampleRate), Decibels::gainToDecibels (peak, -120.0f));
        }
        return 0;
    }

    void render (const StringArray& args)
    {
        int code = 1;
        {
            Session s (*engine);
            s.setupSong (Session::beats | Session::synths, Session::Mode::pro);
            if (args[1] != "builtin")
            {
                auto& pm = engine->getPluginManager();
                OwnedArray<PluginDescription> found;
                for (auto* f : pm.pluginFormatManager.getFormats())
                    if (f->getName() == "VST3") pm.knownPluginList.scanAndAddFile (args[1], true, found, *f);
                std::printf ("plugin: %s\n", found.isEmpty() ? "NOT LOADED" : found[0]->name.toRawUTF8());
                if (! found.isEmpty())
                    if (auto* t = s.addTrack (found[0]))
                        if (auto* c = s.addClip (*t, te::BeatPosition::fromBeats (0), te::BeatDuration::fromBeats (16)))
                            for (int b = 0; b < 32; ++b)
                            {
                                auto at = te::BeatPosition::fromBeats (b * 0.5);
                                if (b % 2 == 0) c->getSequence().addNote (36, at, te::BeatDuration::fromBeats (0.25), 110, 0, nullptr);
                                if (b % 4 == 2) c->getSequence().addNote (38, at, te::BeatDuration::fromBeats (0.25), 100, 0, nullptr);
                                c->getSequence().addNote (42, at, te::BeatDuration::fromBeats (0.2), 80, 0, nullptr);
                            }
            }
            /* sends and a sidechain in the chain too */
            if (auto* synth = s.tracks()[1])
            {
                s.setSendLevel (*synth, Session::busReverb, 0.7f);
                s.setSendLevel (*synth, Session::busDelay, 0.6f);
                if (auto* beat = s.beatTrack()) s.setSidechain (*synth, beat);
                std::printf ("tracks: %d (FX returns added), synth ducks under %s\n", s.tracks().size(),
                             s.sidechainOf (*synth) != nullptr ? s.sidechainOf (*synth)->getName().toRawUTF8() : "nothing");
            }
            /* an LFO on the synth's volume must move the sound (modulation reaches the export) */
            if (SystemStats::getEnvironmentVariable ("D4WN_MOD", {}).isNotEmpty())
                if (auto* synth = s.tracks()[1])
                    if (auto lfo = synth->getModifierList()->insertModifier (ValueTree (te::IDs::LFO), -1, nullptr))
                        if (auto* vp = synth->getVolumePlugin()) { vp->volParam->addModifier (*lfo, -1.0f); std::printf ("LFO on the synth volume\n"); }
            /* CHORD MODE on the synth must leave its clip as written */
            if (SystemStats::getEnvironmentVariable ("D4WN_CHORDS", {}).isNotEmpty())
                if (auto* synth = s.tracks()[1]) { s.selectTrack (synth); s.setChordMode (true); std::printf ("chord mode on the synth\n"); }
            const File out (File::getCurrentWorkingDirectory().getChildFile (args[2]));
            out.deleteFile();
            const bool ok = te::Renderer::renderToFile (*s.edit, out, false);
            AudioFormatManager fm; fm.registerBasicFormats();
            std::unique_ptr<AudioFormatReader> rd (fm.createReaderFor (out));
            float peak = 0; double sum = 0; bool finite = true;
            if (rd != nullptr)
            {
                AudioBuffer<float> b ((int) rd->numChannels, (int) rd->lengthInSamples);
                rd->read (&b, 0, b.getNumSamples(), 0, true, true);
                for (int c = 0; c < b.getNumChannels(); ++c)
                    for (int i = 0; i < b.getNumSamples(); ++i) { const float v = b.getSample (c, i); finite &= std::isfinite (v); peak = jmax (peak, std::abs (v)); sum += v * v; }
                std::printf ("render: %s, %.1f s, peak %.3f (%.1f dBFS), rms %.4f\n", ok ? "ok" : "FAILED", rd->lengthInSamples / rd->sampleRate,
                             peak, Decibels::gainToDecibels (peak), std::sqrt (sum / (double) jmax ((int64) 1, rd->lengthInSamples * rd->numChannels)));
            }
            code = (ok && rd != nullptr && finite && peak > 0.01f && peak <= 0.97f) ? 0 : 1;   /* an export may reach -1 dBFS */
        }
        setApplicationReturnValue (code);
        quit();
    }

    D4wnLook look;
    std::unique_ptr<te::Engine> engine;
    std::unique_ptr<pluginscan::Worker> scanWorker;
    std::unique_ptr<Window> window;
    std::unique_ptr<StartScreen> startScreen; String startReport { "no start screen" }; int startPictures = 0;
    std::unique_ptr<Robot> theRobot;
    std::unique_ptr<FileLogger> logger;
};

START_JUCE_APPLICATION (D4wnApp)
