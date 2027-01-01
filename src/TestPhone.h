/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* self-test `phonelink`: a stand-in phone on a real socket. Who gets in and who does not, what each finger does to the song, and that nothing
 * sounds on when the phone goes. `phoneserve=90`: a little song plays and a real browser can come for that long (address in phone-url.txt) */
#pragma once
#include "Monitor.h"
#include "PerformPlugin.h"
#include "Session.h"
#include "ui/Views.h"

struct PhoneTest
{
    MainView& v; Session& se = v.session; int fails = 0;
    bool ok (bool good, const String& what) { std::printf ("phone: %s %s\n", good ? "ok  " : "FAIL", what.toRawUTF8()); std::fflush (stdout); if (! good) ++fails; return good; }
    static void wait (int ms) { MessageManager::getInstance()->runDispatchLoopUntil (ms); }
    static bool until (std::function<bool()> f, int most = 4000) { for (int t = 0; t < most; t += 20) { if (f()) return true; wait (20); } return f(); }

    /* as little of a browser as it takes */
    struct Browser : Thread
    {
        Browser() : Thread ("stand-in phone") {}
        ~Browser() override { close(); }
        StreamingSocket sock; CriticalSection lock, out; String song, now, said; std::atomic<int> nows { 0 }, songs { 0 }; std::atomic<bool> over { false };
        static String ask (int port, const String& request)      /* the whole answer as text */
        {
            StreamingSocket c; if (! c.connect ("127.0.0.1", port, 2000)) return "no line";
            c.write (request.toRawUTF8(), (int) request.getNumBytesAsUTF8()); MemoryOutputStream o; char b[4096];
            while (c.waitUntilReady (true, 1500) == 1) { const int n = c.read (b, sizeof b, false); if (n <= 0) break; o.write (b, (size_t) n); if (o.getDataSize() > 20 && o.toUTF8().startsWith ("HTTP/1.1 101")) break; }
            return String::fromUTF8 ((const char*) o.getData(), (int) o.getDataSize());
        }
        static String hello (int port, const String& key, const String& origin) { return "GET /ws?k=" + key + " HTTP/1.1\r\nHost: 127.0.0.1:" + String (port) + "\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nOrigin: " + origin + "\r\nSec-WebSocket-Version: 13\r\nSec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\n\r\n"; }
        bool open (int port, const String& key)
        {
            if (! sock.connect ("127.0.0.1", port, 2000)) return false;
            const auto h = hello (port, key, "http://127.0.0.1:" + String (port)); sock.write (h.toRawUTF8(), (int) h.getNumBytesAsUTF8());
            String head; char c; while (! head.endsWith ("\r\n\r\n")) { if (sock.waitUntilReady (true, 2000) != 1 || sock.read (&c, 1, true) != 1) return false; head << String::charToString ((juce_wchar) c); }
            if (! head.startsWith ("HTTP/1.1 101")) return false;
            startThread(); return true;
        }
        void send (const String& t)
        {
            const ScopedLock l (out); const auto n = t.getNumBytesAsUTF8(); MemoryOutputStream o; o.writeByte ((char) 0x81);
            if (n < 126) o.writeByte ((char) (0x80 | n)); else { o.writeByte ((char) (0x80 | 126)); o.writeByte ((char) (n >> 8)); o.writeByte ((char) n); }
            const uint8 m[4] { 1, 2, 3, 4 }; o.write (m, 4); for (size_t i = 0; i < n; ++i) o.writeByte ((char) ((uint8) t.toRawUTF8()[i] ^ m[i % 4]));
            sock.write (o.getData(), (int) o.getDataSize());
        }
        void close() { signalThreadShouldExit(); sock.close(); stopThread (2000); }
        void run() override
        {
            auto get = [this] (void* d, int n) { int at = 0; while (at < n) { if (threadShouldExit()) return false; const int r = sock.waitUntilReady (true, 100); if (r < 0) return false; if (r == 0) continue; const int k = sock.read (static_cast<char*> (d) + at, n - at, false); if (k <= 0) return false; at += k; } return true; };
            for (auto pinged = Time::getMillisecondCounter();;)
            {
                if (Time::getMillisecondCounter() - pinged > 2000) { pinged = Time::getMillisecondCounter(); send ("{\"a\":\"ping\"}"); }      /* (as the page does: without a word for 7 seconds it counts as gone) */
                uint8 h[2]; if (! get (h, 2)) break;
                int64 n = h[1] & 127; if (n == 126) { uint8 x[2]; if (! get (x, 2)) break; n = x[0] << 8 | x[1]; } else if (n == 127) { uint8 x[8]; if (! get (x, 8)) break; n = 0; for (auto b : x) n = n << 8 | b; }
                MemoryBlock b ((size_t) n); if (n > 0 && ! get (b.getData(), (int) n)) break;
                if ((h[0] & 15) != 1) continue;
                const auto t = String::fromUTF8 ((const char*) b.getData(), (int) n); const ScopedLock l (lock);
                if (t.startsWith ("{\"k\":\"now\"")) { now = t; ++nows; } else if (t.startsWith ("{\"k\":\"song\"")) { song = t; ++songs; } else said = t;
            }
            over = true;
        }
        var get (const char* what) { String t; { const ScopedLock l (lock); t = String (what) == "song" ? song : String (what) == "now" ? now : said; } return JSON::parse (t); }
    };

    te::MidiClip* slotClip (te::AudioTrack& t, int scene, const char* name, std::initializer_list<int> notes)
    {
        auto& l = t.getClipSlotList(); l.ensureNumberOfSlots (scene + 1); auto& ts = se.edit->tempoSequence;
        auto c = te::insertMIDIClip (*l.getClipSlots()[scene], { te::TimePosition(), ts.toTime (te::BeatPosition::fromBeats (4)) }); c->setName (name);
        double at = 0; for (int n : notes) { c->getSequence().addNote (n, te::BeatPosition::fromBeats (at), te::BeatDuration::fromBeats (0.5), 100, 0, nullptr); at += 4.0 / (double) notes.size(); }
        c->setLoopRangeBeats ({ te::BeatPosition(), te::BeatDuration::fromBeats (4) }); return c.get();
    }
    /* a beat, a synth with two clips in LIVE, a voice, sections and chords */
    void song()
    {
        se.newSong(); wait (300); se.setupSong (Session::beats | Session::synths, Session::Mode::pro); wait (400); v.applyMode();
        se.setBpm (124.0);
        if (auto* sc = se.stepClip()) { auto p = sc->getPattern (0); for (int i = 0; i < 16; i += 4) p.setNote (0, i, true); for (int i = 2; i < 16; i += 4) p.setNote (3, i, true); p.setNote (1, 4, true); p.setNote (1, 12, true); }
        lead = se.addTrack (nullptr); lead->setName ("NEON LEAD"); pad = se.addTrack (nullptr); pad->setName ("WARM PAD"); wait (200);
        slotClip (*lead, 0, "hook", { 69, 72, 76, 72, 67, 71, 74, 71 }); slotClip (*lead, 1, "hook 2", { 76, 79, 81, 79 }); slotClip (*pad, 0, "pad", { 57 }); slotClip (*pad, 1, "pad 2", { 53 });
        se.selectTrack (lead); se.changed(); wait (200);
    }
    te::AudioTrack* lead = nullptr; te::AudioTrack* pad = nullptr;

    int serve (int seconds)
    {
        song(); auto& p = *v.phone(); p.setOn (false); ok (p.setOn (true), "on");
        File::getCurrentWorkingDirectory().getChildFile ("phone-url.txt").replaceWithText ("http://127.0.0.1:" + String (p.port()) + "/#" + p.key());
        const auto stop = File::getCurrentWorkingDirectory().getChildFile ("phone-stop.txt"); stop.deleteFile();
        v.openPhone(); wait (200); picture ("phone-card.png"); v.openPhone();
        const auto end = Time::getMillisecondCounter() + (uint32) seconds * 1000; int n = 0;
        while (Time::getMillisecondCounter() < end && ! stop.existsAsFile())
        {
            wait (250); const auto j = p.nowJson(); auto log = File::getCurrentWorkingDirectory().getChildFile ("phone-now.txt"); log.replaceWithText (p.songJson() + "\n" + j);
            if (++n % 8 == 0) std::printf ("phone: %d there, bar %s\n", p.phones(), JSON::parse (j)["bar"].toString().toRawUTF8()), std::fflush (stdout);
        }
        p.setOn (false); return fails;
    }
    void picture (const char* name) { Image img (Image::RGB, v.getWidth(), v.getHeight(), true); Graphics g (img); v.paintEntireComponent (g, true); FileOutputStream os (File::getCurrentWorkingDirectory().getChildFile (name)); os.setPosition (0); os.truncate(); PNGImageFormat().writeImageToStream (img, os); }

    int run()
    {
        auto& f = Session::controllerSettings(); const bool wasOn = f.getBoolValue ("phone", false); const auto wasKey = f.getValue ("phoneKey");
        song(); auto& p = *v.phone(); p.setOn (false);
        ok (p.url().isEmpty() && p.port() == 0, "off: no port is open");
        v.openPhone(); ok (p.isOn() && v.phoneCardShown() != nullptr, "PHONE opens the card and the line"); wait (100); picture ("phone-card.png");
        const int port = p.port(); const auto key = p.key(); const auto home = "http://127.0.0.1:" + String (port);
        if (p.address().isNotEmpty()) ok (p.url() == "http://" + p.address() + ":" + String (port) + "/#" + key && v.phoneCardShown()->codeText() == p.url(), "the code says where: " + p.url().upToFirstOccurrenceOf ("#", false, false));
        v.openPhone(); ok (v.phoneCardShown() == nullptr && p.isOn(), "the card closed: the line stays");

        /* who gets in */
        auto get = [&] (const String& path) { return Browser::ask (port, "GET " + path + " HTTP/1.1\r\nHost: 127.0.0.1\r\n\r\n"); };
        ok (get ("/").contains ("200 OK") && get ("/").contains ("text/html") && ! get ("/").contains (key), "the page comes, without the key in it");
        ok (get ("/font.ttf").startsWith ("HTTP/1.1 200") && get ("/icon.png").startsWith ("HTTP/1.1 200") && get ("/awake.mp4").startsWith ("HTTP/1.1 200"), "its font, icon and film");
        ok (get ("/../../etc/passwd").startsWith ("HTTP/1.1 404") && Browser::ask (port, "POST / HTTP/1.1\r\n\r\n").startsWith ("HTTP/1.1 404"), "nothing else");
        ok (Browser::ask (port, Browser::hello (port, "wrongwrong", home)).startsWith ("HTTP/1.1 403") && Browser::ask (port, Browser::hello (port, "", home)).startsWith ("HTTP/1.1 403"), "a wrong key, or none: refused"); ok (get ("/key?k=" + key).startsWith ("HTTP/1.1 200") && get ("/key?k=abc").startsWith ("HTTP/1.1 403"), "the page can ask whether its code is an old one");
        ok (Browser::ask (port, Browser::hello (port, key, "http://evil.example")).startsWith ("HTTP/1.1 403"), "the right key from another website: refused");
        { StreamingSocket quiet; quiet.connect ("127.0.0.1", port, 1000); ok (get ("/").startsWith ("HTTP/1.1 200"), "a connection that says nothing holds nobody up"); }

        {
            Browser b; if (! ok (b.open (port, key), "the phone with the key is in")) return fails;
            ok (until ([&] { return b.songs > 0 && b.nows > 5; }) && p.phones() == 1, "it gets the song and the moment");
            auto sg = b.get ("song"), nw = b.get ("now"); const auto id = [] (te::AudioTrack* t) { return String ((int64) t->itemID.getRawID()); };
            const int N = se.mixChannels().size(), at = se.mixChannels().indexOf (lead);
            ok (sg["tracks"].size() == N && sg["tracks"][at]["n"].toString() == "NEON LEAD" && sg["sel"].toString() == id (lead) && nw["v"].size() == N && nw["m"].size() == N, "every track, its fader and its meter");
            ok (sg["cells"][at][0].toString() == "hook" && sg["cells"][at][1].toString() == "hook 2" && nw["g"].toString().length() == N * 8, "the clips of LIVE");
            ok (sg["fx"].size() == PerformPlugin::numFx && sg["knobs"].size() == 8 && nw["kv"].size() == 8 && (int) sg["pages"] >= 1, "the effects, and eight knobs of " + String ((int) sg["pages"]) + " pages");
            auto tell = [&] (const String& j) { b.send (j); };
            auto one = [&] (const String& a, te::AudioTrack* t, const String& more = {}) { tell ("{\"a\":\"" + a + "\",\"t\":\"" + id (t) + "\"" + more + "}"); };

            /* the mixer */
            auto fader = [&] (te::AudioTrack* t) { return te::decibelsToVolumeFaderPosition (t->getVolumePlugin()->getVolumeDb()); };
            for (int i = 0; i <= 40; ++i) one ("vol", lead, ",\"v\":" + String (0.8 - i * 0.01, 3));
            ok (until ([&] { return std::abs (fader (lead) - 0.4f) < 0.01f; }), "a fader follows the finger to where it stops (" + String (fader (lead), 2) + ")");
            one ("vol", lead, ",\"v\":99"); ok (until ([&] { return fader (lead) > 0.99f; }) && lead->getVolumePlugin()->getVolumeDb() < 6.5f, "no number makes it louder than the top of the fader"); one ("vol", lead, ",\"v\":0.74");
            one ("mute", lead); ok (until ([&] { return lead->isMuted (false); }), "MUTE"); ok (until ([&] { return ((int) b.get ("now")["f"][at] & 1) != 0; }), "and the phone shows it"); one ("mute", lead); ok (until ([&] { return ! lead->isMuted (false); }), "and off");
            one ("solo", pad); ok (until ([&] { return pad->isSolo (false); }), "SOLO"); one ("solo", pad); until ([&] { return ! pad->isSolo (false); });
            tell ("{\"a\":\"master\",\"v\":0.5}"); auto m = se.edit->getMasterVolumePlugin(); ok (until ([&] { return std::abs (te::decibelsToVolumeFaderPosition (m->getVolumeDb()) - 0.5f) < 0.01f; }), "the MASTER"); m->setVolumeDb (0.0f); m = nullptr;      /* (a plugin must not outlive its song) */
            one ("sel", pad); ok (until ([&] { return se.selectedTrack() == pad; }), "a tap on the name picks the track"); one ("sel", lead); until ([&] { return se.selectedTrack() == lead; });
            tell ("{\"a\":\"vol\",\"t\":\"999999\",\"v\":0}"); tell ("{\"a\":\"cell\",\"t\":\"" + id (lead) + "\",\"i\":500}"); tell ("{\"a\":\"fx\",\"i\":-3,\"on\":1}"); tell ("{\"a\":\"note\",\"i\":4000,\"on\":1}"); tell ("{\"a\":\"knob\",\"i\":77,\"v\":1}"); tell ("{\"a\":\"scene\",\"i\":-1}"); tell ("no json {{{"); tell ("[1,2]"); tell ("{\"a\":{\"a\":1}}"); wait (200);
            ok (p.phones() == 1, "nonsense does nothing");

            /* knobs and keys */
            sg = b.get ("song"); const auto kname = sg["knobs"][1].toString(); te::AutomatableParameter* par = nullptr;
            for (auto* pl : lead->pluginList) if (pl->isSynth()) { auto k = Session::mainKnobs (pl); if (k.size() > 1) par = k[1]; }
            if (ok (par != nullptr && par->getParameterName() == kname, "the second knob is " + kname))
            {
                tell ("{\"a\":\"knob\",\"i\":1,\"n\":" + JSON::toString (var (kname)) + ",\"v\":0.9}"); const bool up = until ([&] { return par->getCurrentNormalisedValue() > 0.8f; });
                tell ("{\"a\":\"knob\",\"i\":1,\"n\":" + JSON::toString (var (kname)) + ",\"v\":0.1}"); ok (up && until ([&] { return par->getCurrentNormalisedValue() < 0.2f; }), "it turns");
                tell ("{\"a\":\"knob\",\"i\":1,\"n\":\"something else\",\"v\":0.9}"); wait (200); ok (par->getCurrentNormalisedValue() < 0.2f, "a finger still on another track's knob moves nothing here");
            }
            if ((int) sg["pages"] > 1) { tell ("{\"a\":\"page\",\"i\":1}"); ok (until ([&] { return (int) b.get ("song")["page"] == 1 && b.get ("song")["knobs"][1].toString() != kname; }), "the next eight"); tell ("{\"a\":\"page\",\"i\":-1}"); }
            tell ("{\"a\":\"note\",\"i\":64,\"on\":1,\"vel\":100}"); ok (until ([&] { return se.keysDown[64]; }), "a key goes down"); tell ("{\"a\":\"note\",\"i\":64,\"on\":0}"); ok (until ([&] { return ! se.keysDown[64]; }), "and up");

            /* LIVE */
            one ("cell", lead, ",\"i\":0"); ok (until ([&] { return v.live.phoneState (*lead, 0) == 'p'; }, 8000), "a clip starts"); ok (until ([&] { return b.get ("now")["g"].toString()[at * 8] == 'p'; }), "and the phone shows it playing");
            tell ("{\"a\":\"scene\",\"i\":1}"); ok (until ([&] { return v.live.phoneState (*lead, 1) == 'p' && v.live.phoneState (*pad, 1) == 'p'; }, 9000), "a whole scene");
            one ("stoptrack", pad); ok (until ([&] { return v.live.phoneState (*pad, 1) == 'c'; }, 9000) && v.live.phoneState (*lead, 1) == 'p', "one track stops, the other one goes on");
            ok (until ([&] { return (double) b.get ("now")["mm"] > 0.05; }), "the meters move"); tell ("{\"a\":\"show\",\"on\":1}");
            ok (until ([&] { auto w = b.get ("now")["w"]; double top = 0; for (int i = 0; i < w.size(); ++i) top = jmax (top, (double) w[i]); return w.size() == 40 && b.get ("now")["o"].size() == 96 && top > 0.1; }, 8000), "SHOW: the picture of what you hear (" + String (b.get ("now")["w"].size()) + " bands)");
            tell ("{\"a\":\"show\",\"on\":0}"); ok (until ([&] { return b.get ("now")["w"].size() == 0; }), "and only while it is shown");
            auto* pf = se.perform(); tell ("{\"a\":\"fx\",\"i\":0,\"on\":1,\"x\":0.25,\"y\":0.75}");
            ok (until ([&] { return pf->uiHeld[0].load(); }) && std::abs (pf->uiX[0].load() - 0.25f) < 0.01f && std::abs (pf->uiY[0].load() - 0.75f) < 0.01f, "an effect under the finger"); tell ("{\"a\":\"fx\",\"i\":0,\"on\":0}"); ok (until ([&] { return ! pf->uiHeld[0].load(); }), "let go");
            lead->setName ("RENAMED"); wait (600); const bool meter = se.monitor() != nullptr; for (auto* pl : se.edit->getMasterPluginList().getPlugins()) if (dynamic_cast<MonitorPlugin*> (pl) != nullptr) { pl->deleteFromParent(); break; }
            wait (100); se.edit->getUndoManager().clearUndoHistory(); { auto& um = se.edit->getUndoManager(); um.beginNewTransaction ("mine"); lead->state.setProperty (te::IDs::name, "NEON LEAD", &um); se.monitor(); } std::printf ("phone:      undo steps: %s\n", se.edit->getUndoManager().getUndoDescriptions().joinIntoString ("|").toRawUTF8()); tell ("{\"a\":\"undo\"}"); ok (meter && until ([&] { return lead->getName() == "RENAMED"; }), "UNDO goes past the meter D4WN put in"); lead->setName ("NEON LEAD");
            tell ("{\"a\":\"stopall\"}"); ok (until ([&] { return v.live.phoneState (*lead, 1) == 'c'; }, 9000), "STOP for all"); tell ("{\"a\":\"stop\"}"); ok (until ([&] { return ! se.edit->getTransport().isPlaying(); }), "STOP");
            tell ("{\"a\":\"play\"}"); ok (until ([&] { return se.edit->getTransport().isPlaying(); }) && until ([&] { return (int) b.get ("now")["play"] == 1; }), "PLAY"); tell ("{\"a\":\"stop\"}"); until ([&] { return ! se.edit->getTransport().isPlaying(); });

            /* REC */
            using C = te::Edit::CountIn; se.edit->setCountInMode (C::none); tell ("{\"a\":\"pre\"}"); ok (until ([&] { return se.edit->getCountInMode() == C::oneBar && (int) b.get ("song")["pre"] == 1; }), "COUNT-IN"); se.edit->setCountInMode (C::none);
            const bool cl = se.edit->clickTrackEnabled; tell ("{\"a\":\"click\"}"); ok (until ([&] { return se.edit->clickTrackEnabled.get() != cl; }), "CLICK"); se.edit->clickTrackEnabled = cl;
            auto takes = [&] { int n = 0; for (auto* c : lead->getClips()) { ignoreUnused (c); ++n; } return n; };
            auto& tr = se.edit->getTransport(); se.edit->getTransport().looping = false; tr.setPosition (te::TimePosition()); for (auto* t : se.tracks()) se.setArmed (*t, t == lead); wait (200);
            auto take = [&] { const bool on = until ([&] { return tr.isRecording(); }, 6000); wait (300); for (int n : { 60, 64, 67 }) { tell ("{\"a\":\"note\",\"i\":" + String (n) + ",\"on\":1,\"vel\":100}"); wait (150); tell ("{\"a\":\"note\",\"i\":" + String (n) + ",\"on\":0}"); wait (80); } return on; };
            const int before = takes(); tell ("{\"a\":\"rec\"}"); ok (take(), "REC records"); tell ("{\"a\":\"rec\"}"); ok (until ([&] { return ! tr.isRecording(); }) && until ([&] { return takes() == before + 1; }), "what the phone's keys play is on the track");
            ok (until ([&] { return (int) b.get ("now")["took"] == 1; }), "ONCE MORE has something to take back");
            tell ("{\"a\":\"again\"}"); ok (until ([&] { return tr.isRecording(); }, 6000) && takes() == before && se.beatsNow() < 3.0, "ONCE MORE: the take is gone, it records from where it began"); wait (700);
            tell ("{\"a\":\"again\"}"); wait (200); ok (until ([&] { return tr.isRecording() && se.beatsNow() < 1.5; }, 6000), "in the middle of a take: from the start again"); take(); tell ("{\"a\":\"rec\"}"); ok (until ([&] { return ! tr.isRecording() && takes() == before + 1; }), "the second one stays");
            wait (1200); lead->setName ("LEAD TWO"); wait (700); tell ("{\"a\":\"again\"}"); ok (until ([&] { return tr.isRecording(); }, 6000) && lead->getName() == "LEAD TWO" && takes() >= before + 1, "something else was changed since: ONCE MORE takes neither that nor the take"); lead->setName ("NEON LEAD");
            tell ("{\"a\":\"stop\"}"); ok (until ([&] { return ! tr.isRecording() && ! tr.isPlaying(); }), "STOP ends it"); wait (300);

            /* SAY IT: first what it would do, then it does it */
            tell ("{\"a\":\"say\",\"text\":\"mute the lead\"}"); ok (until ([&] { return b.get ("said")["s"].toString() == "ready"; }) && ! lead->isMuted (false), "SAY IT: it says what it would do"); std::printf ("phone:      %s\n", b.get ("said")["w"].toString().toRawUTF8());
            tell ("{\"a\":\"sayit\",\"text\":\"mute the lead\"}"); ok (until ([&] { return lead->isMuted (false); }), "DO IT"); lead->setMute (false);
            tell ("{\"a\":\"say\",\"text\":\"xyzzy\"}"); ok (until ([&] { return b.get ("said")["s"].toString() == "no" && b.get ("said")["q"].toString() == "xyzzy"; }), "what it does not get, it says");

            /* another song while a key and an effect are held */
            tell ("{\"a\":\"note\",\"i\":50,\"on\":1,\"vel\":90}"); tell ("{\"a\":\"fx\",\"i\":2,\"on\":1,\"x\":0.5,\"y\":0.5}"); until ([&] { return se.keysDown[50] && se.perform()->uiHeld[2].load(); });
            tell ("{\"a\":\"play\"}"); wait (300); song(); ok (until ([&] { return b.get ("song")["sel"].toString() == id (lead); }) && p.phones() == 1 && ! se.keysDown[50] && ! se.perform()->uiHeld[2].load(), "another song: the phone stays, nothing is held over");

            /* the phone is gone in the middle of it */
            tell ("{\"a\":\"note\",\"i\":52,\"on\":1,\"vel\":90}"); tell ("{\"a\":\"fx\",\"i\":1,\"on\":1,\"x\":0.5,\"y\":0.5}"); ok (until ([&] { return se.keysDown[52] && se.perform()->uiHeld[1].load(); }), "a key and an effect are held ...");
            b.signalThreadShouldExit(); wait (500); b.close(); ok (until ([&] { return p.phones() == 0 && ! se.keysDown[52] && ! se.perform()->uiHeld[1].load(); }, 9000), "... the phone is gone: both are let go");
        }

        /* eight at most, and a new code puts them all out */
        {
            OwnedArray<Browser> many; int in = 0; for (int i = 0; i < 10; ++i) in += many.add (new Browser())->open (port, key) ? 1 : 0;
            ok (in == phone::Server::mostPhones, "eight phones, no more (" + String (in) + ")"); p.newKey();
            ok (until ([&] { for (auto* x : many) if (x->isThreadRunning()) return false; return true; }) && p.key() != key && p.isOn(), "a new code: all of them are out");
            Browser old; ok (! old.open (p.port(), key), "the old code opens nothing"); Browser nu; ok (nu.open (p.port(), p.key()), "the new one does");
        }
        /* guessing */
        { const auto h = "http://127.0.0.1:" + String (p.port()); String last; for (int i = 0; i < 25; ++i) last = Browser::ask (p.port(), Browser::hello (p.port(), "guess" + String (i), h)); ok (last.startsWith ("HTTP/1.1 429"), "after twenty wrong keys it has to wait"); }
        bool good = true; for (int i = 0; i < 12; ++i) { p.setOn (false); good = good && p.setOn (true) && p.port() == port; } ok (good, "off and on, twelve times, the same port");
        { StreamingSocket other; p.setOn (false); if (other.createListener (port)) ok (p.setOn (true) && p.port() != port, "the port is taken: the next one"); }
        p.setOn (false); ok (Browser::ask (port, "GET / HTTP/1.1\r\n\r\n") == "no line", "off: nobody answers");
        v.openPhone(); v.openPhone(); p.setOn (false);
        f.setValue ("phone", wasOn); if (wasKey.isNotEmpty()) f.setValue ("phoneKey", wasKey);
        std::printf ("phone: %s\n", fails == 0 ? "ok" : "FAILED"); std::fflush (stdout);
        return fails;
    }
};
