/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* T34CH: the lessons. Plain data - a new synth is a new block here, nothing else.
 * Every knob goes by the name its plugin gives it, every value is 0..1 of its way (0.5 = in the middle).
 * A lesson starts from the plugin's own defaults plus 'start', so it always sounds as the words say.
 * The self-test 'teach' checks: every knob exists, no step is solved before it starts, SHOW ME solves every step. */
#pragma once
#include <string>
#include <vector>

namespace lessons
{
    struct Goal { const char* knob; float lo, hi; const char* where; const char* panel = nullptr; };
    /* where: how the panel says it ("1/3", "up", "off"); panel: what is written at the knob, if the plugin's parameter has another name */
    struct Step { const char* todo; std::vector<Goal> goals; const char* why; };
    struct Lesson { const char* title; const char* about; std::vector<std::pair<const char*, float>> start; std::vector<Step> steps; };
    struct Course { const char* plugin; const char* title; const char* phrase; std::vector<Lesson> list; };
    /* phrase: notes D4WN plays round and round ("48 - 55 60"), one per eighth, - is a rest; empty = the synth plays itself */

    /* U-BOOT's dividers: fully right is 1, fully left is 16 */
    constexpr float div (int d) { return (float) (16 - d) / 15.0f; }
    constexpr Goal divider (const char* knob, int d, const char* where) { return { knob, div (d) - 0.02f, div (d) + 0.02f, where }; }

    inline const std::vector<Course>& courses()
    {
        static const std::vector<Course> c = {
        { "4AM", "HOW A SYNTH WORKS", "48 - 55 60 - 55 63 -", {
            { "The filter", "Bright or dark: the knob every synth is famous for.",
              { { "OSC A", 0.25f }, { "CUTOFF", 0.95f }, { "RESO", 0.0f }, { "ENV AMT", 0.5f }, { "HALL", 0.05f }, { "DELAY", 0.0f } }, {
                { "All of the sound comes through. Turn CUTOFF down until it gets dull.", { { "CUTOFF", 0.28f, 0.48f, "down" } },
                  "The filter only lets the low part of the sound pass. CUTOFF says where it stops." },
                { "Now turn RESO up, right beside it.", { { "RESO", 0.5f, 0.78f, "up" } },
                  "RESO makes the sound louder right at the cutoff. It starts to whistle and to talk." },
                { "Let the filter move by itself: ENV up (in FILTER), then D under FILTER ENV fairly short.", { { "ENV AMT", 0.72f, 0.92f, "up", "ENV" }, { "F.DECAY", 0.2f, 0.38f, "short", "FILTER ENV  D" } },
                  "Every note opens the filter, D (decay) closes it again. That is the pew in thousands of bass lines." },
                { "Your turn: open CUTOFF slowly while it plays, up to the top half.", { { "CUTOFF", 0.62f, 0.9f, "up" } },
                  "This one move, over eight or sixteen bars, is how whole club tracks build up." } } },
            { "The shape of a note", "The same sound as a pad, a stab or a pluck: four knobs decide.",
              { { "OSC A", 0.25f }, { "CUTOFF", 0.6f }, { "ATTACK", 0.02f }, { "DECAY", 0.5f }, { "SUSTAIN", 0.8f }, { "RELEASE", 0.15f }, { "HALL", 0.1f }, { "DELAY", 0.0f } }, {
                { "The notes start at once. Under AMP ENV, turn A up: attack.", { { "ATTACK", 0.35f, 0.6f, "up", "AMP ENV  A" } },
                  "Attack is the time a note needs to get loud. Slow attack: strings and pads." },
                { "Let the notes ring on: R up, release.", { { "RELEASE", 0.5f, 0.75f, "up", "AMP ENV  R" } },
                  "Release is what happens after you let go. Notes now run into each other." },
                { "Now the opposite, a pluck: A to zero, S (sustain) to zero, D (decay) short.", { { "ATTACK", 0.0f, 0.04f, "zero", "AMP ENV  A" }, { "SUSTAIN", 0.0f, 0.08f, "zero", "AMP ENV  S" }, { "DECAY", 0.15f, 0.38f, "short", "AMP ENV  D" } },
                  "No sustain: the note falls silent by itself, however long you hold the key. Decay says how fast." } } },
            { "Width and room", "From a thin line to a wall of sound.",
              { { "OSC A", 0.25f }, { "DETUNE", 0.0f }, { "CHORUS", 0.0f }, { "SPREAD", 0.0f }, { "HALL", 0.0f }, { "DELAY", 0.0f }, { "CUTOFF", 0.7f } }, {
                { "OSC A is the supersaw here: many saws at once. Pull them apart with DETUNE.", { { "DETUNE", 0.4f, 0.68f, "up" } },
                  "Slightly different pitches rub against each other. That is why it sounds big." },
                { "Spread them over both speakers: WIDTH up, in FX.", { { "SPREAD", 0.6f, 1.0f, "up", "WIDTH" } },
                  "Now left and right are different. Check the mix in MONO sometimes, too much width can vanish there." },
                { "Put it in a room: HALL up a little.", { { "HALL", 0.25f, 0.5f, "a little" } },
                  "Less is more: if you notice the hall, it is usually too much. In a full mix it can take a bit more." } } } } },

        { "U-BOOT", "TWO VOICES AND THEIR SHADOWS", "", {
            { "One pitch and its shadows", "What a subharmonic is. You hear a drone, no keys needed.",
              { { "EG", 1.0f }, { "Play", 0.0f }, { "VCO 1 Level", 0.7f }, { "VCO 1 Sub 1 Level", 0.0f }, { "VCO 1 Sub 2 Level", 0.0f }, { "Cutoff", 0.72f }, { "Resonance", 0.1f }, { "VCF EG Amt", 0.5f }, { "Space", 0.15f }, { "Volume", 0.6f } }, {
                { "You hear VCO 1 alone. Bring in its first shadow: VCO 1's SUB 1 LEVEL up.", { { "VCO 1 Sub 1 Level", 0.4f, 0.8f, "up" } },
                  "SUB 1 stands on 1/2: exactly half the pitch, one octave below." },
                { "Turn SUB 1 FREQ from 1/2 to 1/3, one step to the left.", { divider ("VCO 1 Sub 1 Freq", 3, "1/3") },
                  "A third of the pitch: an octave and a fifth below. The knob only knows whole dividers, that is why it always fits." },
                { "Now SUB 2: LEVEL up, FREQ on 1/4.", { { "VCO 1 Sub 2 Level", 0.4f, 0.8f, "up" }, divider ("VCO 1 Sub 2 Freq", 4, "1/4") },
                  "Three notes, one oscillator. A normal synth stacks overtones upwards, this one stacks them downwards." },
                { "Turn VCO 1 FREQ up a bit.", { { "VCO 1 Freq", 0.2f, 0.6f, "up" } },
                  "The whole chord comes along: the shadows always follow their VCO." } } },
            { "Four steps", "The first little sequence.",
              { { "EG", 0.5f }, { "Play", 0.0f }, { "VCO 1 Level", 0.7f }, { "VCO 1 Sub 1 Level", 0.45f }, { "Cutoff", 0.62f }, { "Tempo", 0.56f }, { "VCA Decay", 0.6f }, { "Volume", 0.88f } }, {
                { "Press PLAY.", { { "Play", 0.9f, 1.0f, "on" } },
                  "The red light walks over SEQ 1's four steps. They all have the same pitch, so nothing moves yet." },
                { "Turn SEQ 1 STEP 2 up and STEP 3 down.", { { "SEQ 1 Step 2", 0.62f, 0.95f, "up" }, { "SEQ 1 Step 3", 0.05f, 0.38f, "down" } },
                  "A melody. QUANTIZE is on, so every step lands on a real note." },
                { "Faster: TEMPO up.", { { "Tempo", 0.66f, 0.82f, "up" } },
                  "The clock drives everything here: steps, rhythms and envelopes." },
                { "Make it dry and short: VCA DECAY down.", { { "VCA Decay", 0.3f, 0.48f, "down" } },
                  "Short decay: plucks. Long decay: the steps melt into each other. Try both once more before you go on." } } },
            { "Three against four", "The heart of this machine: rhythms that divide one clock.",
              { { "EG", 0.5f }, { "Play", 1.0f }, { "VCO 1 Level", 0.7f }, { "VCO 1 Sub 1 Level", 0.45f }, { "Cutoff", 0.62f }, { "Tempo", 0.78f }, { "VCA Decay", 0.54f }, { "Volume", 0.88f },
                { "SEQ 1 Step 2", 0.65f }, { "SEQ 1 Step 3", 0.79f }, { "SEQ 1 Step 4", 0.35f }, { "SEQ 2 Step 2", 0.35f }, { "SEQ 2 Step 4", 0.7f } }, {
                { "Every clock pulse is a step. Turn RHYTHM 1 to /3.", { divider ("Rhythm 1", 3, "/3") },
                  "SEQ 1 moves only on every third pulse now." },
                { "Turn RHYTHM 2 to /4 and send it to SEQ 1 with the pad below it.", { divider ("Rhythm 2", 4, "/4"), { "Rhythm 2 > SEQ 1", 0.9f, 1.0f, "on" } },
                  "Three against four on one sequencer. The beat repeats after twelve pulses, the melody needs longer." },
                { "A second voice with its own rhythm: VCO 2 LEVEL up, RHYTHM 3 to /5, its pad to SEQ 2 on.", { { "VCO 2 Level", 0.35f, 0.75f, "up" }, divider ("Rhythm 3", 5, "/5"), { "Rhythm 3 > SEQ 2", 0.9f, 1.0f, "on" } },
                  "Two melodies that hardly ever meet in the same way. Listen for a while." } } },
            { "A melody made of dividers", "The sequencer changes the shadow, not the pitch.",
              { { "EG", 0.5f }, { "Play", 1.0f }, { "VCO 1 Level", 0.5f }, { "VCO 1 Sub 1 Level", 0.7f }, { "Cutoff", 0.62f }, { "Tempo", 0.68f }, { "VCA Decay", 0.5f }, { "Volume", 0.88f }, { "VCO 1 Freq", 0.3f },
                { "SEQ 1 Step 2", 0.62f }, { "SEQ 1 Step 3", 0.74f }, { "SEQ 1 Step 4", 0.4f } }, {
                { "SEQ 1 plays VCO 1's pitch. Switch ASSIGN OSC 1 off.", { { "SEQ 1 Assign Osc 1", 0.0f, 0.1f, "off" } },
                  "The melody is gone, the steps have nothing to move." },
                { "Switch ASSIGN SUB 1 on.", { { "SEQ 1 Assign Sub 1", 0.9f, 1.0f, "on" } },
                  "Every step picks another divider. The VCO holds still, its shadow plays the tune." },
                { "Give the steps more reach: SEQ OCT to the widest, +-5.", { { "Seq Oct", 0.9f, 1.0f, "+-5" } },
                  "Big jumps between dividers. Nobody would play lines like this on a keyboard." } } },
            { "Deep bass", "Everything together, as a sound you can use.",
              { { "EG", 0.5f }, { "Play", 1.0f }, { "VCO 1 Level", 0.7f }, { "VCO 1 Sub 1 Level", 0.2f }, { "VCO 1 Sub 2 Level", 0.0f }, { "Cutoff", 0.7f }, { "VCF EG Amt", 0.5f }, { "VCF Decay", 0.6f }, { "Tempo", 0.7f }, { "Volume", 0.88f },
                { "SEQ 1 Step 3", 0.62f }, { "SEQ 1 Step 4", 0.4f } }, {
                { "The VCO steps back: VCO 1 LEVEL down. SUB 1 LEVEL and SUB 2 LEVEL up.", { { "VCO 1 Level", 0.1f, 0.4f, "down" }, { "VCO 1 Sub 1 Level", 0.55f, 0.85f, "up" }, { "VCO 1 Sub 2 Level", 0.55f, 0.85f, "up" } },
                  "The shadows carry the bass, the VCO only gives it an edge." },
                { "Close the filter: CUTOFF down.", { { "Cutoff", 0.3f, 0.5f, "down" } }, "Dark and round. Now it needs some life." },
                { "Let the envelope open it: VCF EG AMT up, VCF DECAY short.", { { "VCF EG Amt", 0.68f, 0.9f, "up" }, { "VCF Decay", 0.2f, 0.42f, "short" } },
                  "Each step snaps open and closes again. Keep this sound if you like it, it is yours." } } } } },
        };
        return c;
    }
    inline const Course* courseFor (const std::string& plugin)
    {
        for (auto& c : courses()) if (plugin == c.plugin) return &c;
        return nullptr;
    }
}
