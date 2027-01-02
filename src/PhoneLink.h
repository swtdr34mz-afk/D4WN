/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* PHONE LINK: D4WN on the phone. Scan the code, and the phone is the mixer, LIVE's clips and effects, the synth's knobs and keys, the
 * REC button beside the microphone, and a screen that shows the song. The line is PhoneServer.h, the page res/phone.html, the card with
 * the code ui/PhoneCard.h. Here: what the phone is told (25 times a second, only while one is there) and what its hands do.
 * All of it on the message thread, with the same functions the mouse and a controller use. */
#pragma once
#include "Session.h"
#include "PhoneServer.h"
#include <deque>
#include <set>

class PhoneLink : private Timer
{
public:
    /* LIVE knows its slots: what is in one ('-' nothing, 'c' a clip, 'q' it waits, 'p' it plays, 'r' it records), and a finger on it */
    struct Live
    {
        std::function<char (te::AudioTrack&, int)> state; std::function<String (te::AudioTrack&, int)> name;
        std::function<void (te::AudioTrack&, int)> press; std::function<void (int)> scene; std::function<void (te::AudioTrack&)> stop; std::function<void()> stopAll;
        std::function<int()> playing; int scenes = 8;
    };
    PhoneLink (Session&, Live);
    ~PhoneLink() override;

    bool setOn (bool);                 /* false: no port was free */
    bool isOn() const { return server.isRunning(); }
    int phones() const { return server.phones(); }
    String url() const;
    StringArray addresses() const;     /* this computer's networks, the one that leads out first */
    String address() const;
    void nextAddress();
    void newKey();
    std::function<void()> onChange;    /* on, off, a phone came or went */
    void songGoes();                   /* before the song is freed */

    /* (tests) */
    void handle (int who, const var& message);
    String songJson(); String nowJson();
    int port() const { return server.port(); }
    String key() const;
    void tick() { timerCallback(); }
    static inline bool rawForTest = false;      /* every value as it comes in: what it sounded like before it glided */
    bool gliding() const { return ! ways.empty(); }

private:
    friend struct PhoneGlideTest;
    /* a finger's places come in steps, 15 to 35 ms apart, over a busy Wi-Fi 100 ms and more. Set as they come, a fader, a filter or an effect jumps from one to the
       next, and that scratches. So each value walks to its new place, for as long as the finger took to get there */
    struct Way { const void* id; std::function<float()> get; std::function<void (float)> set; float from = 0, to = 0, last = 0; double start = 0, ms = 0, came = 0, gap = 0; };
    std::vector<Way> ways;
    void walk (const void* id, float to, std::function<float()> get, std::function<void (float)> set);
    void walk (te::AutomatableParameter&, float normalised);
    void step();
    struct Walker : Timer { PhoneLink& o; explicit Walker (PhoneLink& p) : o (p) {} void timerCallback() override { o.step(); } } walker { *this };
    void timerCallback() override;
    void work();                       /* what came in since */
    void gone (int who);
    te::AudioTrack* track (const var& id) const;
    Array<te::AutomatableParameter*> knobs();
    void meters(); void picture();
    void say (int who, const String& text, bool doIt);
    void again();

    Session& s; Live live; phone::Server server;
    std::shared_ptr<std::atomic<bool>> alive = std::make_shared<std::atomic<bool>> (true);
    struct In { int who; String a, id; var m; };
    CriticalSection inLock; std::deque<In> in; std::atomic<bool> asked { false }; std::vector<int> left;
    std::map<int, std::set<int>> notes, fx;          /* what each phone holds */
    std::set<int> showing;                           /* the phones that show the picture */
    struct Meter { te::EditItemID id; te::Plugin::Ptr plug; te::LevelMeasurer* from = nullptr; te::LevelMeasurer::Client client; float level = 0; };
    std::vector<std::unique_ptr<Meter>> ms; Meter master; te::EditPlaybackContext* context = nullptr;
    te::EditItemID inputOfTrack; te::LevelMeasurer::Client inputClient; te::WaveInputDevice* inputDev = nullptr; float inputLevel = 0;
    void listenTo (te::WaveInputDevice*); void noMaster();
    String songSeen; int ticks = 0, phonesSeen = -1, knobPage = 0; te::EditItemID knobTrack;
    std::array<float, 40> bands {}; std::array<float, 96> wave {}; std::unique_ptr<dsp::FFT> fft; float loud = -70.0f;
    double recFrom = 0; bool recWas = false, recTook = false; Time tookAt;
};
