/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
#include "PhoneLink.h"
#include "Bars.h"
#include "KitPlugin.h"
#include "Monitor.h"
#include "PerformPlugin.h"
#include "SayDo.h"
#include "Surface.h"
#include "ui/LiveStage.h"
#include "BinaryData.h"

namespace phone { std::string routedAddress(); }

namespace
{
constexpr int firstPort = 47720, ports = 12, perPage = 8;
String idOf (const te::AudioTrack& t) { return String ((int64) t.itemID.getRawID()); }
String hex (Colour c) { return "#" + c.toDisplayString (false); }
/* a JSON text, short: the moment goes out 25 times a second */
struct Out
{
    String j;
    void num (double v, int places = 3) { j << (std::isfinite (v) ? String (v, places) : String ("0")); }
    static String quote (const String& t) { return JSON::toString (var (t)); }
};
template <class C, class F> String list (const C& c, F f) { String o ("["); bool first = true; for (auto& x : c) { if (! first) o << ","; first = false; o << f (x); } return o + "]"; }
String num (double v, int places = 3) { return std::isfinite (v) ? String (v, places) : String ("0"); }
bool slides (const String& a) { return a == "vol" || a == "pan" || a == "master" || a == "knob" || a == "fx"; }
}

PhoneLink::PhoneLink (Session& se, Live l) : s (se), live (std::move (l))
{
    server.page = [] (const std::string& path, phone::Server::Page& p) {
        auto give = [&p] (const char* type, const char* d, int n) { p.type = type; p.body.assign (d, (size_t) n); return true; };
        if (path == "/" || path == "/index.html") return give ("text/html; charset=utf-8", BinaryData::phone_html, BinaryData::phone_htmlSize);
        if (path == "/font.ttf") return give ("font/ttf", BinaryData::ChakraPetchSemiBold_ttf, BinaryData::ChakraPetchSemiBold_ttfSize);
        if (path == "/icon.png") return give ("image/png", BinaryData::phoneicon_png, BinaryData::phoneicon_pngSize);
        if (path == "/awake.mp4") return give ("video/mp4", BinaryData::awake_mp4, BinaryData::awake_mp4Size);
        return false; };
    /* from the connections' threads: kept in order, a moving finger only with its newest place */
    server.onText = [this] (int who, const char* d, size_t n) {
        if (n > 2048) return;
        const auto m = JSON::parse (String::fromUTF8 (d, (int) n)); const auto a = m["a"].toString();
        if (a.isEmpty() || a == "ping") return;
        const ScopedLock l (inLock);
        In x { who, a, m["t"].toString() + "|" + m["i"].toString(), m };
        bool put = false;
        if (slides (a)) for (auto it = in.rbegin(); it != in.rend(); ++it)
            if (it->who == who && it->a == a && it->id == x.id) { if (a != "fx" || ((int) it->m["on"] != 0 && (int) m["on"] != 0)) { *it = x; put = true; } break; }
        if (! put && in.size() < 2000) in.push_back (x);
        if (! asked.exchange (true)) MessageManager::callAsync ([this, ok = alive] { if (ok->load()) work(); }); };
    server.onGone = [this] (int who) { const ScopedLock l (inLock); left.push_back (who); if (! asked.exchange (true)) MessageManager::callAsync ([this, ok = alive] { if (ok->load()) work(); }); };
    if (Session::controllerSettings().getBoolValue ("phone", false))
        Timer::callAfterDelay (1500, [this, ok = alive] { if (ok->load() && ! isOn()) setOn (true); });      /* (a phone that has the page open finds D4WN again) */
}

PhoneLink::~PhoneLink() { *alive = false; stopTimer(); walker.stopTimer(); ways.clear(); server.stop(); songGoes(); }

String PhoneLink::key() const
{
    auto& f = Session::controllerSettings();
    auto k = f.getValue ("phoneKey");
    if (k.length() != 10) { k = phone::Server::makeKey(); f.setValue ("phoneKey", k); f.saveIfNeeded(); }
    return k;
}

bool PhoneLink::setOn (bool on)
{
    auto& f = Session::controllerSettings();
    if (on == isOn()) return true;
    bool good = true;
    if (on)
    {
        songSeen.clear();
        good = server.start (firstPort, ports, key());
        if (good) startTimerHz (25);
    }
    else { server.stop(); stopTimer(); work(); songGoes(); }
    f.setValue ("phone", on && good); f.saveIfNeeded();
    if (onChange) onChange();
    return good;
}

void PhoneLink::newKey()
{
    const bool was = isOn(); setOn (false);
    Session::controllerSettings().setValue ("phoneKey", phone::Server::makeKey());
    if (was) setOn (true); else if (onChange) onChange();
}

StringArray PhoneLink::addresses() const
{
    Array<IPAddress> all; IPAddress::findAllAddresses (all, false);
    std::vector<std::pair<int, String>> v;
    const String out = phone::routedAddress();
    for (auto& a : all)
    {
        const auto t = a.toString(); if (t.startsWith ("127.") || t.startsWith ("169.254.") || t.startsWith ("0.")) continue;
        const auto p = StringArray::fromTokens (t, ".", ""); const int x = p[0].getIntValue(), y = p[1].getIntValue();
        int rank = x == 192 && y == 168 ? 1 : x == 10 ? 2 : x == 172 && y >= 16 && y < 32 ? 3 : 4;
        if (t.startsWith ("192.168.137.") || t.startsWith ("192.168.56.")) rank = 6;       /* Windows' own hotspot, VirtualBox */
        if (t == out && rank < 6) rank = rank == 4 ? 4 : 0;                                  /* (a VPN's odd address leads out as well) */
        v.push_back ({ rank, t });
    }
    std::stable_sort (v.begin(), v.end(), [] (auto& a, auto& b) { return a.first < b.first; });
    StringArray r; for (auto& x : v) r.addIfNotAlreadyThere (x.second);
    return r;
}
String PhoneLink::address() const { const auto all = addresses(); const auto mine = Session::controllerSettings().getValue ("phoneNet"); return all.contains (mine) ? mine : all[0]; }
void PhoneLink::nextAddress()
{
    const auto all = addresses(); if (all.size() < 2) return;
    Session::controllerSettings().setValue ("phoneNet", all[(all.indexOf (address()) + 1) % all.size()]);
    if (onChange) onChange();
}
String PhoneLink::url() const { const auto a = address(); return isOn() && a.isNotEmpty() ? "http://" + a + ":" + String (server.port()) + "/#" + key() : String(); }

/* ------------------------------------------------------------------------------------- hands --- */
void PhoneLink::work()
{
    asked = false;
    std::deque<In> now; std::vector<int> away;
    { const ScopedLock l (inLock); now.swap (in); away.swap (left); }
    for (auto& x : now) handle (x.who, x.m);
    for (int w : away) gone (w);
}

/* the phone is away: nothing it held may sound on */
void PhoneLink::gone (int who)
{
    for (int n : notes[who]) s.keysNote (n, false);
    if (s.edit != nullptr && ! fx[who].empty()) if (auto* pf = s.perform()) for (int i : fx[who]) pf->uiHeld[i] = false;
    notes.erase (who); fx.erase (who); showing.erase (who);
}

te::AudioTrack* PhoneLink::track (const var& id) const
{
    const auto want = id.toString();
    for (auto* t : s.tracks()) if (idOf (*t) == want) return t;
    return nullptr;
}

/* the picked track's instrument: first the knobs that matter, then all the others, eight at a time */
Array<te::AutomatableParameter*> PhoneLink::knobs()
{
    Array<te::AutomatableParameter*> out;
    auto* t = s.selectedTrack(); if (t == nullptr) return out;
    te::Plugin* inst = nullptr;
    for (auto* p : t->pluginList) if (p->isSynth() || dynamic_cast<KitPlugin*> (p) != nullptr) { inst = p; break; }
    if (inst == nullptr) for (auto* p : t->pluginList) if (! Session::isHiddenPlugin (*p) && dynamic_cast<te::VolumeAndPanPlugin*> (p) == nullptr && dynamic_cast<te::LevelMeterPlugin*> (p) == nullptr) { inst = p; break; }      /* a voice: its first effect */
    if (inst == nullptr) return out;
    out = Session::mainKnobs (inst);
    for (auto* a : inst->getAutomatableParameters()) { if (out.size() >= 512) break; const auto n = a->getParameterName().toLowerCase(); if (! n.startsWith ("midi cc") && ! n.startsWith ("cc ")) out.addIfNotAlreadyThere (a); }
    return out;
}

void PhoneLink::handle (int who, const var& m)
{
    if (s.edit == nullptr) return;
    const auto a = m["a"].toString();
    const float v = jlimit (0.0f, 1.0f, (float) (double) m["v"]); const bool on = (int) m["on"] != 0; const int i = (int) m["i"];
    auto& tr = s.edit->getTransport();

    if (a == "play") { s.togglePlay(); return; }
    if (a == "stop") { s.stop(); return; }
    if (a == "rec")  { if (! tr.isRecording() && ! s.countingIn()) recFrom = s.beatsNow(); s.toggleRecord(); return; }
    if (a == "again") { again(); return; }
    if (a == "loop") { s.toggleLoop(); return; }
    if (a == "click") { s.edit->clickTrackEnabled = ! s.edit->clickTrackEnabled.get(); s.changed(); return; }
    if (a == "pre")
    {
        using C = te::Edit::CountIn; const auto c = s.edit->getCountInMode();
        s.edit->setCountInMode (c == C::none ? C::oneBar : c == C::oneBar ? C::twoBar : C::none); s.changed(); return;
    }
    if (a == "undo") { s.stepBack(); s.changed(); s.say ("PHONE: UNDO"); return; }
    if (a == "redo") { s.stepBack (true); s.changed(); s.say ("PHONE: REDO"); return; }
    if (a == "show") { if (on) showing.insert (who); else showing.erase (who); return; }
    if (a == "say" || a == "sayit") { say (who, m["text"].toString().substring (0, 200), a == "sayit"); return; }

    /* ---- the mixer: as a fader of a controller moves it */
    if (a == "master")
    {
        if (auto vp = s.edit->getMasterVolumePlugin()) { const float db = te::volumeFaderPositionToDB (v); if (vp->volParam != nullptr) walk (*vp->volParam, vp->volParam->valueRange.convertTo0to1 (te::decibelsToVolumeFaderPosition (db))); s.say ("MASTER  " + (db < -95.0f ? String ("-inf") : String (db, 1)) + " dB"); }
        return;
    }
    if (a == "vol" || a == "pan" || a == "mute" || a == "solo" || a == "arm" || a == "sel" || a == "cell" || a == "stoptrack")
    {
        auto* t = track (m["t"]); if (t == nullptr) return;
        if (a == "vol") { if (auto* vp = t->getVolumePlugin()) { const float db = te::volumeFaderPositionToDB (v); if (vp->volParam != nullptr) walk (*vp->volParam, vp->volParam->valueRange.convertTo0to1 (te::decibelsToVolumeFaderPosition (db))); s.say (t->getName() + "  " + (db < -95.0f ? String ("-inf") : String (db, 1)) + " dB"); } }
        else if (a == "pan") { if (auto* vp = t->getVolumePlugin()) if (vp->panParam != nullptr) walk (*vp->panParam, vp->panParam->valueRange.convertTo0to1 (std::abs (v - 0.5f) < 0.03f ? 0.0f : v * 2.0f - 1.0f)); }
        else if (a == "mute") { t->setMute (! t->isMuted (false)); s.changed(); }
        else if (a == "solo") { t->setSolo (! t->isSolo (false)); s.changed(); }
        else if (a == "arm") { s.setArmed (*t, ! s.isArmed (*t)); s.changed(); }
        else if (a == "sel") { for (int n : notes[who]) s.keysNote (n, false); notes[who].clear(); s.selectTrack (t); s.changed(); }
        else if (a == "stoptrack") live.stop (*t);
        else if (i >= 0 && i < live.scenes) live.press (*t, i);
        return;
    }
    if (a == "scene") { if (i >= 0 && i < live.scenes) live.scene (i); return; }
    if (a == "stopall") { live.stopAll(); return; }

    /* ---- LIVE's effects, held with a finger that moves */
    if (a == "fx")
    {
        if (i < 0 || i >= PerformPlugin::numFx) return;
        auto* pf = s.perform(); if (pf == nullptr) return;
        if (on)
        {
            const float x = jlimit (0.0f, 1.0f, (float) (double) m["x"]), y = jlimit (0.0f, 1.0f, (float) (double) m["y"]); const te::Plugin::Ptr keep (pf);
            if (! pf->uiHeld[i]) { ways.erase (std::remove_if (ways.begin(), ways.end(), [&] (const Way& w) { return w.id == &pf->uiX[i] || w.id == &pf->uiY[i]; }), ways.end()); pf->uiX[i] = x; pf->uiY[i] = y; }      /* (the finger comes down: right there) */
            else for (auto [at, to] : { std::pair { &pf->uiX[i], x }, std::pair { &pf->uiY[i], y } }) { auto* a = at; walk (a, to, [keep, a] { return a->load(); }, [keep, a] (float f) { a->store (f); }); }
            pf->until[i] = 0; pf->uiHeld[i] = true; fx[who].insert (i);
        }
        else { pf->uiHeld[i] = false; fx[who].erase (i); }
        return;
    }

    /* ---- the synth: its knobs, its keys */
    if (a == "knob")
    {
        auto all = knobs(); const int at = knobPage * perPage + i;
        if (i < 0 || i >= perPage || at >= all.size()) return;
        /* the name has to fit: the track may have been changed here while the finger was still on the knob there */
        if (m["n"].toString().isNotEmpty() && m["n"].toString() != all[at]->getParameterName()) return;
        walk (*all[at], v);
        return;
    }
    if (a == "page") { const int n = jmax (1, (knobs().size() + perPage - 1) / perPage); knobPage = ((knobPage + (i < 0 ? -1 : 1)) % n + n) % n; return; }
    if (a == "note")
    {
        if (i < 0 || i > 127) return;
        s.wantKeysInput();
        if (on) notes[who].insert (i); else notes[who].erase (i);
        s.keysNote (i, on, jlimit (1, 127, (int) m["vel"]));
        return;
    }
}

/* ONCE MORE: the take that is running, or the one that just ended, goes, and it starts again where it began */
void PhoneLink::again()
{
    auto& tr = s.edit->getTransport();
    const bool running = tr.isRecording() || s.countingIn();
    if (s.countingIn()) s.toggleRecord();                                     /* (cancels the count-in) */
    else if (tr.isRecording()) { tr.stopRecording (true); s.stopPlay(); }     /* (thrown away) */
    else if (recTook)
    {
        s.stopPlay();
        /* only the take itself is taken back. Was something else done since (a fader, a note), that stays, and so does the take */
        if (s.edit->getUndoManager().getTimeOfUndoTransaction() <= tookAt + RelativeTime (0.6)) s.stepBack();
        else s.say ("PHONE: the last take stays, something else was changed since");
    }
    recTook = false; recWas = false;
    if (! running && tr.isPlaying()) s.stopPlay();
    tr.setPosition (s.edit->tempoSequence.toTime (te::BeatPosition::fromBeats (recFrom)));
    Timer::callAfterDelay (250, [this, ok = alive] { if (ok->load() && s.edit != nullptr && ! s.edit->getTransport().isRecording() && ! s.countingIn()) s.toggleRecord(); });
}

/* SAY IT, typed or spoken into the phone's keyboard: first what would happen, then it does it */
void PhoneLink::say (int, const String& text, bool doIt)
{
    const auto ans = ::say::understand (text, ::say::look (s), {});
    String kind ("no"), words = ans.text;
    if (ans.state == ::say::Answer::ready) { kind = doIt ? "done" : "ready"; if (doIt) ::say::run (s, ans.actions, ans.text); }
    else if (ans.state == ::say::Answer::choose) words = ans.text + "  (say which one)";
    else if (words.isEmpty()) words = "I did not get that. Try: mute the drums, bass 3 dB down, loop the first four bars";
    server.tell (("{\"k\":\"said\",\"s\":\"" + kind + "\",\"q\":" + Out::quote (text) + ",\"w\":" + Out::quote (words) + "}").toStdString());
}

/* ------------------------------------------------------------------------------------ gliding --- */
void PhoneLink::walk (te::AutomatableParameter& p, float to)
{
    const te::AutomatableParameter::Ptr keep (&p); auto set = [keep] (float f) { keep->setNormalisedParameter (f, sendNotification); };
    if (p.isDiscrete()) { set (to); return; }      /* (a switch has nothing in between) */
    walk (&p, to, [keep] { return keep->getCurrentNormalisedValue(); }, set);
}
void PhoneLink::walk (const void* id, float to, std::function<float()> get, std::function<void (float)> set)
{
    if (rawForTest) { set (to); return; }
    const double now = Time::getMillisecondCounterHiRes();
    auto it = std::find_if (ways.begin(), ways.end(), [id] (const Way& w) { return w.id == id; });
    if (it == ways.end()) { ways.push_back ({ id, std::move (get), std::move (set) }); it = ways.end() - 1; it->came = now - 20.0; it->last = it->get(); }
    it->from = it->get(); it->to = to; it->start = now; it->gap = jmax (jmin (now - it->came, 110.0), it->gap * 0.8); it->ms = jlimit (15.0, 120.0, it->gap * 1.15); it->came = now;      /* (a busy Wi-Fi: nothing for a while, then several at once - the long way is still to go) */
    if (! walker.isTimerRunning()) walker.startTimer (4);
}
void PhoneLink::step()
{
    const double now = Time::getMillisecondCounterHiRes();
    for (size_t i = 0; i < ways.size();)
    {
        auto& w = ways[i]; const bool there = now >= w.start + w.ms;
        const bool taken = std::abs (w.get() - w.last) > 1.0e-4f && w.from != w.get();      /* somebody else moves it: a hand here, the automation */
        if (! taken) { const float v = there ? w.to : w.from + (w.to - w.from) * (float) ((now - w.start) / w.ms); if (v != w.last) w.set (v); w.last = w.get(); }
        if (taken || (there && now > w.came + 250.0)) ways.erase (ways.begin() + (std::ptrdiff_t) i); else ++i;      /* (kept for a moment: the next place of the same finger knows how long it took) */
    }
    if (ways.empty()) walker.stopTimer();
}

/* ------------------------------------------------------------------------------------ telling --- */
void PhoneLink::songGoes()
{
    for (auto& [who, held] : notes) { for (int n : held) s.keysNote (n, false); held.clear(); }
    if (s.edit != nullptr) for (auto& [who, held] : fx) { if (! held.empty()) if (auto* pf = s.perform()) for (int i : held) pf->uiHeld[i] = false; held.clear(); }
    for (auto& m : ms) if (m->from != nullptr) m->from->removeClient (m->client);
    ms.clear(); noMaster(); ways.clear(); walker.stopTimer();
    listenTo (nullptr); songSeen.clear(); recTook = recWas = false; knobPage = 0;
}

/* only a playback that is still there is touched */
void PhoneLink::noMaster()
{
    if (context != nullptr && s.edit != nullptr && s.edit->getCurrentPlaybackContext() == context) context->masterLevels.removeClient (master.client);
    context = nullptr; master.from = nullptr;
}

void PhoneLink::listenTo (te::WaveInputDevice* d)
{
    if (d == inputDev) return;
    /* an interface that was pulled out took its inputs with it: only one that is still there is touched */
    if (inputDev != nullptr) for (auto* w : s.engine.getDeviceManager().getWaveInputDevices()) if (w == inputDev) w->levelMeasurer.removeClient (inputClient);
    inputDev = d; inputLevel = 0;
    if (d != nullptr) d->levelMeasurer.addClient (inputClient);
}

void PhoneLink::meters()
{
    auto fall = [] (te::LevelMeasurer::Client& c, float& level) {
        const float db = jmax (c.getAndClearAudioLevel (0).dB, c.getAndClearAudioLevel (1).dB);
        level = jmax (jlimit (0.0f, 1.0f, (db + 60.0f) / 66.0f), level - 0.045f); if (level < 0.004f) level = 0; };
    const auto ts = s.mixChannels();
    bool same = (int) ms.size() == ts.size();
    for (int i = 0; same && i < ts.size(); ++i) same = ms[(size_t) i]->id == ts[i]->itemID && ms[(size_t) i]->plug.get() == ts[i]->getLevelMeterPlugin();
    if (! same)
    {
        for (auto& m : ms) if (m->from != nullptr) m->from->removeClient (m->client);
        ms.clear();
        for (auto* t : ts)
        {
            ms.push_back (std::make_unique<Meter>()); auto& m = *ms.back(); m.id = t->itemID;
            if (auto* lm = t->getLevelMeterPlugin()) { m.plug = lm; m.from = &lm->measurer; m.from->addClient (m.client); }
        }
    }
    for (auto& m : ms) if (m->from != nullptr) fall (m->client, m->level);
    /* the master's belongs to the playback: another one, another meter */
    if (auto* ctx = s.edit->getCurrentPlaybackContext(); ctx != context || ticks % 25 == 0) { noMaster(); context = ctx; if (ctx != nullptr) { master.from = &ctx->masterLevels; master.from->addClient (master.client); } }      /* (now and then anew: another one may lie at the same address) */
    if (master.from != nullptr) fall (master.client, master.level); else master.level = 0;
    /* what comes in at the microphone of the picked track */
    te::WaveInputDevice* want = nullptr;
    if (auto* t = s.selectedTrack(); t != nullptr && ! Session::isInstrumentTrack (*t) && ! s.isRack (*t))
        if (const auto n = s.inputOf (*t); n.isNotEmpty()) for (auto* w : s.engine.getDeviceManager().getWaveInputDevices()) if (w->getName() == n) want = w;
    listenTo (want);
    if (inputDev != nullptr) fall (inputClient, inputLevel);
}

/* SHOW: the spectrum and the wave of what you hear */
void PhoneLink::picture()
{
    MonitorPlugin* mon = nullptr;
    for (auto* p : s.edit->getMasterPluginList().getPlugins()) if (auto* x = dynamic_cast<MonitorPlugin*> (p)) mon = x;
    if (mon == nullptr && ! s.edit->getTransport().isRecording()) mon = s.monitor();       /* (as the MIX room does it; never during a take) */
    constexpr int order = 11, n = 1 << order;
    std::array<float, (size_t) n * 2> x {};
    double rate = jmax (8000.0, s.engine.getDeviceManager().getSampleRate());
    if (mon != nullptr)
    {
        const int w = mon->ringPos.load(), mask = MonitorPlugin::fftSize - 1;
        for (int i = 0; i < n; ++i) { const int at = (w - n + i) & mask; x[(size_t) i] = (mon->ringL[at] + mon->ringR[at]) * 0.5f; }
        loud = mon->loud.shortTerm.load();
    }
    /* the wave stands still: it begins where it goes up through zero */
    int from = n / 4; for (int i = n / 4; i < n / 2; ++i) if (x[(size_t) i - 1] <= 0 && x[(size_t) i] > 0) { from = i; break; }
    for (size_t i = 0; i < wave.size(); ++i) wave[i] = jlimit (-1.0f, 1.0f, x[(size_t) from + i * (size_t) (n / 2 / (int) wave.size())]);
    if (fft == nullptr) fft = std::make_unique<dsp::FFT> (order);
    for (int i = 0; i < n; ++i) x[(size_t) i] *= 0.5f - 0.5f * std::cos (MathConstants<float>::twoPi * (float) i / (float) n);
    fft->performFrequencyOnlyForwardTransform (x.data());
    const int N = (int) bands.size();
    for (int b = 0; b < N; ++b)
    {
        const double lo = 35.0 * std::pow (16000.0 / 35.0, (double) b / N), hi = 35.0 * std::pow (16000.0 / 35.0, (double) (b + 1) / N);
        const int a = jlimit (1, n / 2 - 1, (int) std::floor (lo * n / rate)), z = jlimit (a + 1, n / 2, (int) std::ceil (hi * n / rate));
        float top = 0; for (int k = a; k < z; ++k) top = jmax (top, x[(size_t) k]);
        const float db = Decibels::gainToDecibels (top * 4.0f / (float) n, -120.0f) + (float) b * 0.45f;      /* (music falls towards the top: lifted a little) */
        bands[(size_t) b] = jmax (jlimit (0.0f, 1.0f, (db + 62.0f) / 56.0f), bands[(size_t) b] - 0.07f);
    }
}

String PhoneLink::songJson()
{
    const auto ts = s.mixChannels(); auto* sel = s.selectedTrack();
    String o ("{\"k\":\"song\",\"name\":");
    o << Out::quote (s.file.getFileNameWithoutExtension()) << ",\"bar\":" << num (s.timeSig().beats(), 2) << ",\"sel\":\"" << (sel != nullptr ? idOf (*sel) : String()) << "\",\"tracks\":";
    o << list (ts, [&] (te::AudioTrack* t) {
        const bool drum = s.isRack (*t), synth = ! drum && Session::isInstrumentTrack (*t);
        return "{\"id\":\"" + idOf (*t) + "\",\"n\":" + Out::quote (t->getName()) + ",\"c\":\"" + hex (s.colourOf (*t)) + "\",\"k\":\"" + (drum ? "drum" : synth ? "synth" : "audio")
             + "\",\"w\":" + Out::quote (drum || synth ? Session::instrumentName (*t) : s.inputOf (*t)) + "}"; });
    int scenes = 0; Array<StringArray> names;
    for (auto* t : ts) { StringArray row; for (int sc = 0; sc < live.scenes; ++sc) { const auto n = live.name (*t, sc); row.add (n); if (n.isNotEmpty()) scenes = jmax (scenes, sc + 1); } names.add (row); }
    scenes = jlimit (jmin (4, live.scenes), live.scenes, scenes + 1);
    o << ",\"scenes\":" << scenes << ",\"cells\":" << list (names, [&] (const StringArray& r) { StringArray q; for (int i = 0; i < scenes; ++i) q.add (Out::quote (r[i])); return "[" + q.joinIntoString (",") + "]"; });
    StringArray f; for (int i = 0; i < PerformPlugin::numFx; ++i) f.add (Out::quote (LiveStage::nameOf (i)));
    o << ",\"fx\":[" << f.joinIntoString (",") << "]";
    /* the picked track's knobs and, on a drum track, its drums */
    if (sel != nullptr && sel->itemID != knobTrack) { knobTrack = sel->itemID; knobPage = 0; }
    const auto all = knobs(); const int pages = jmax (1, (all.size() + perPage - 1) / perPage); knobPage = jlimit (0, pages - 1, knobPage);
    StringArray k; for (int i = knobPage * perPage; i < jmin (all.size(), (knobPage + 1) * perPage); ++i) k.add (Out::quote (all[i]->getParameterName()));
    o << ",\"knobs\":[" << k.joinIntoString (",") << "],\"page\":" << knobPage << ",\"pages\":" << pages;
    StringArray lanes;
    if (sel != nullptr && s.isRack (*sel) && s.beatTrack() == sel)
        if (auto* c = s.stepClip()) for (int i = 0; i < jmin (16, c->getChannels().size()); ++i) lanes.add ("{\"n\":" + Out::quote (c->getChannels()[i]->name.get()) + ",\"i\":" + String (s.laneNote (i)) + "}");
    o << ",\"lanes\":[" << lanes.joinIntoString (",") << "]";
    auto beat = [this] (te::TimePosition t) { return s.edit->tempoSequence.toBeats (t).inBeats(); };
    o << ",\"parts\":" << list (s.sections(), [&] (te::Clip* c) { const auto p = c->getPosition(); return "{\"n\":" + Out::quote (c->getName()) + ",\"c\":\"" + hex (c->getColour()) + "\",\"a\":" + num (beat (p.getStart())) + ",\"b\":" + num (beat (p.getEnd())) + "}"; });
    o << ",\"chords\":" << list (s.chords(), [&] (const Session::Chord& c) { return "{\"n\":" + Out::quote (Session::chordName (c)) + ",\"a\":" + num (c.start) + ",\"b\":" + num (c.start + c.len) + "}"; });
    o << ",\"end\":" << num (beat (te::TimePosition::fromSeconds (s.songSeconds())), 1);
    const auto pre = s.edit->getCountInMode();
    o << ",\"pre\":" << (pre == te::Edit::CountIn::none ? 0 : pre == te::Edit::CountIn::oneBar ? 1 : 2) << ",\"click\":" << (s.edit->clickTrackEnabled.get() ? 1 : 0) << ",\"loop\":" << (s.edit->getTransport().looping.get() ? 1 : 0) << "}";
    return o;
}

String PhoneLink::nowJson()
{
    auto& tr = s.edit->getTransport(); const auto ts = s.mixChannels(); const bool anySolo = ! s.soloed().isEmpty();
    const double beat = s.beatsNow(); const auto bar = bars::at (*s.edit, beat);
    String o ("{\"k\":\"now\",\"p\":");
    o << num (beat) << ",\"bar\":" << bar.index + 1 << ",\"in\":" << num (beat - bar.start, 2) << ",\"bpm\":" << num (s.bpm(), 1) << ",\"play\":" << (tr.isPlaying() ? 1 : 0) << ",\"rec\":" << (tr.isRecording() ? 1 : 0)
      << ",\"count\":" << (s.countingIn() ? jmax (1, s.countInBeatsLeft()) : 0) << ",\"took\":" << (recTook ? 1 : 0);
    o << ",\"m\":" << list (ms, [] (const std::unique_ptr<Meter>& m) { return num (m->level, 2); }) << ",\"mm\":" << num (master.level, 2) << ",\"inp\":" << (inputDev != nullptr ? num (inputLevel, 2) : String ("-1"));
    o << ",\"v\":" << list (ts, [] (te::AudioTrack* t) { auto* vp = t->getVolumePlugin(); return num (vp != nullptr ? te::decibelsToVolumeFaderPosition (vp->getVolumeDb()) : 0.0f); })
      << ",\"d\":" << list (ts, [] (te::AudioTrack* t) { auto* vp = t->getVolumePlugin(); return num (vp != nullptr ? jmax (-99.0f, vp->getVolumeDb()) : -99.0f, 1); })
      << ",\"pan\":" << list (ts, [] (te::AudioTrack* t) { auto* vp = t->getVolumePlugin(); return num (vp != nullptr ? (vp->getPan() + 1.0f) * 0.5f : 0.5f, 2); })
      << ",\"f\":" << list (ts, [&] (te::AudioTrack* t) { const bool so = t->isSolo (false); return String ((t->isMuted (false) ? 1 : 0) + (so ? 2 : 0) + (s.isArmed (*t) ? 4 : 0) + (anySolo && ! so ? 8 : 0)); });
    if (auto vp = s.edit->getMasterVolumePlugin()) o << ",\"mv\":" << num (te::decibelsToVolumeFaderPosition (vp->getVolumeDb())) << ",\"md\":" << num (jmax (-99.0f, vp->getVolumeDb()), 1);
    String g; for (auto* t : ts) for (int sc = 0; sc < live.scenes; ++sc) g << String::charToString ((juce_wchar) live.state (*t, sc));
    o << ",\"g\":\"" << g << "\",\"scene\":" << live.playing();
    const auto all = knobs(); StringArray kv, kt;
    for (int i = knobPage * perPage; i < jmin (all.size(), (knobPage + 1) * perPage); ++i) { kv.add (num (all[i]->getCurrentNormalisedValue())); kt.add (Out::quote (all[i]->getCurrentValueAsString().substring (0, 14))); }
    o << ",\"kv\":[" << kv.joinIntoString (",") << "],\"kt\":[" << kt.joinIntoString (",") << "]";
    int held = 0; for (auto* p : s.edit->getMasterPluginList().getPlugins()) if (auto* pf = dynamic_cast<PerformPlugin*> (p)) for (int i = 0; i < PerformPlugin::numFx; ++i) if (pf->uiHeld[i].load() || pf->gridHeld[i].load()) held |= 1 << i;
    o << ",\"held\":" << held;
    if (! showing.empty()) o << ",\"w\":" << list (bands, [] (float x) { return num (x, 2); }) << ",\"o\":" << list (wave, [] (float x) { return num (x, 2); }) << ",\"lu\":" << num (loud, 1);
    return o + "}";
}

void PhoneLink::timerCallback()
{
    const int n = server.phones();
    if (n != phonesSeen)
    {
        if (phonesSeen >= 0 && n > phonesSeen) s.say ("PHONE LINK: a phone is connected");
        phonesSeen = n; if (onChange) onChange();
    }
    if (s.edit == nullptr) return;
    /* a take that landed can be taken back with ONCE MORE */
    const bool rec = s.edit->getTransport().isRecording();
    if (rec && ! recWas) recTook = false;
    if (! rec && recWas) { recTook = true; tookAt = Time::getCurrentTime(); }
    recWas = rec;
    if (n == 0) { if (! ms.empty()) { for (auto& m : ms) if (m->from != nullptr) m->from->removeClient (m->client); ms.clear(); noMaster(); listenTo (nullptr); } return; }
    meters();
    if (! showing.empty()) picture();
    if (ticks++ % 5 == 0) if (const auto j = songJson(); j != songSeen) { songSeen = j; server.setSong (j.toStdString()); }
    server.setNow (nowJson().toStdString());
}
