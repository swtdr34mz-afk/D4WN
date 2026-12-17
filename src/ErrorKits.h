/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* ERROR KIT: the ready-made kits of the LXR engine, eight lanes each (Kick, Snare, Clap, Closed Hat, Open Hat, Tom,
 * Rim, Bell). Values are the firmware's 0..127 where that is how the sound was set (notes, decays), else 0..1.
 * Starting points from the drum synthesis chapter of the LXR manual: sine kick around note 30-35 with a pitch
 * envelope, snare = noise through a high pass plus a tonal body, clap = noise with 3-4 envelope repeats through a
 * resonant band pass, hats = three high FM oscillators through a high pass, cowbell = two detuned rectangles mixed
 * through a band pass. */
#pragma once
#include "KitDsp.h"
#include <initializer_list>
#include <utility>

namespace kit
{
namespace ek
{
    constexpr float v (int x) { return (float) x / 127.0f; }                 /* a firmware value 0..127 */
    /* the E knob positions of the discrete choices */
    constexpr float SIN = 0.05f, TRI = 0.25f, SAW = 0.40f, REC = 0.55f, NOI = 0.72f, PWM = 0.90f;
    constexpr float T_LP = 0.07f, T_HP = 0.22f, T_BP = 0.36f, T_UBP = 0.50f, T_NOTCH = 0.65f, T_PEAK = 0.79f, T_LP2 = 0.93f;
    constexpr float C_SNAP = 0.03f, C_OFFSET = 0.10f, C_CLICK = 0.17f, C_CLICK2 = 0.24f, C_TICK = 0.31f, C_KICK = 0.38f, C_RIM = 0.45f,
                    C_DRIP = 0.52f, C_HAT = 0.59f, C_CLAP = 0.66f, C_KICK2 = 0.73f, C_SNARE = 0.80f, C_TOM = 0.87f, C_SNAP2 = 0.95f;
    constexpr float FM = 0.0f, MIX = 1.0f;
}

struct ErrorLane { int machine; std::initializer_list<std::pair<int, float>> k; };
struct ErrorKit { const char* name; ErrorLane lanes[8]; };

inline const ErrorKit* errorKits (int& count)
{
    using namespace ek;
    static const ErrorKit kits[] = {
    { "ERROR HOUSE", {
        { M_EDRUM,   { { MPITCH, v (33) }, { MDECAY, v (30) }, { MCOLOR, v (18) }, { MSHAPE, v (57) }, { MSWEEP, v (52) }, { MCONTOUR, v (24) },
                       { EWAVE, SIN }, { EFMWAVE, SIN }, { ESLOPE, v (25) }, { EMODSLOPE, v (22) }, { ECLICK, C_KICK }, { ECLICKVOL, v (70) },
                       { ECLICKFREQ, v (40) }, { EFILTF, 1.0f }, { EFILTTYPE, T_LP }, { EDIST, v (38) }, { GAIN, 0.84f } } },
        { M_ESNARE,  { { MPITCH, v (62) }, { MDECAY, v (34) }, { MCOLOR, v (127) }, { MSHAPE, v (96) }, { MSWEEP, v (40) }, { MCONTOUR, v (18) },
                       { EWAVE, TRI }, { ESLOPE, v (10) }, { EMODSLOPE, v (20) }, { ECLICK, C_SNARE }, { ECLICKVOL, v (55) }, { ECLICKFREQ, v (40) },
                       { EFILTF, v (88) }, { EFILTR, v (40) }, { EFILTTYPE, T_HP }, { EDIST, v (20) }, { GAIN, 0.76f } } },
        { M_ESNARE,  { { MPITCH, v (60) }, { MDECAY, v (40) }, { MCOLOR, v (127) }, { MSHAPE, v (127) }, { MSWEEP, 0 }, { MCONTOUR, 0 },
                       { EREPEAT, v (28) }, { EATTACK, v (6) }, { ESLOPE, v (7) }, { ECLICK, C_CLAP }, { ECLICKVOL, v (40) }, { ECLICKFREQ, v (40) },
                       { EFILTF, v (72) }, { EFILTR, v (96) }, { EFILTTYPE, T_BP }, { EDIST, v (16) }, { GAIN, 0.80f } } },
        { M_EHAT,    { { MPITCH, v (96) }, { MDECAY, v (14) }, { MCOLOR, v (108) }, { MSHAPE, v (110) }, { MSWEEP, v (115) }, { MCONTOUR, v (90) },
                       { EWAVE, REC }, { EFMWAVE, REC }, { EFM2WAVE, NOI }, { ESLOPE, v (6) }, { ECLICK, C_HAT }, { ECLICKVOL, v (30) }, { ECLICKFREQ, v (50) },
                       { EFILTF, v (118) }, { EFILTR, v (30) }, { EFILTTYPE, T_HP }, { GAIN, 0.82f } } },
        { M_EHAT,    { { MPITCH, v (96) }, { MDECAY, v (34) }, { MCOLOR, v (108) }, { MSHAPE, v (110) }, { MSWEEP, v (115) }, { MCONTOUR, v (90) },
                       { EWAVE, REC }, { EFMWAVE, REC }, { EFM2WAVE, NOI }, { ESLOPE, v (14) }, { ECLICK, C_HAT }, { ECLICKVOL, v (20) }, { ECLICKFREQ, v (50) },
                       { EFILTF, v (116) }, { EFILTR, v (36) }, { EFILTTYPE, T_HP }, { GAIN, 0.80f } } },
        { M_EDRUM,   { { MPITCH, v (45) }, { MDECAY, v (32) }, { MCOLOR, v (10) }, { MSHAPE, v (64) }, { MSWEEP, v (36) }, { MCONTOUR, v (26) },
                       { EWAVE, SIN }, { ESLOPE, v (24) }, { EMODSLOPE, v (24) }, { ECLICK, C_TOM }, { ECLICKVOL, v (45) }, { ECLICKFREQ, v (40) },
                       { EFILTF, 1.0f }, { EFILTTYPE, T_LP }, { EDIST, v (20) }, { GAIN, 0.78f } } },
        { M_EDRUM,   { { MPITCH, v (78) }, { MDECAY, v (8) }, { MCOLOR, v (40) }, { MSHAPE, v (90) }, { MSWEEP, v (20) }, { MCONTOUR, v (8) },
                       { EWAVE, TRI }, { EFMWAVE, SIN }, { ESLOPE, v (6) }, { ECLICK, C_RIM }, { ECLICKVOL, v (100) }, { ECLICKFREQ, v (40) },
                       { EFILTF, v (100) }, { EFILTR, v (50) }, { EFILTTYPE, T_BP }, { GAIN, 0.78f } } },
        { M_EDRUM,   { { MPITCH, v (71) }, { MDECAY, v (36) }, { MCOLOR, v (63) }, { MSHAPE, v (78) }, { MSWEEP, 0 }, { MCONTOUR, 0 },
                       { EWAVE, REC }, { EFMWAVE, REC }, { EFMMODE, MIX }, { ESLOPE, v (4) }, { ECLICKVOL, 0 },
                       { EFILTF, v (92) }, { EFILTR, v (70) }, { EFILTTYPE, T_BP }, { GAIN, 0.80f } } } } },

    { "ERROR 808", {
        { M_EDRUM,   { { MPITCH, v (30) }, { MDECAY, v (52) }, { MCOLOR, 0 }, { MSHAPE, v (60) }, { MSWEEP, v (36) }, { MCONTOUR, v (20) },
                       { EWAVE, SIN }, { ESLOPE, v (40) }, { EMODSLOPE, v (18) }, { ECLICK, C_OFFSET }, { ECLICKVOL, v (60) },
                       { EFILTF, 1.0f }, { EFILTTYPE, T_LP }, { EDIST, v (22) }, { GAIN, 0.86f } } },
        { M_ESNARE,  { { MPITCH, v (64) }, { MDECAY, v (26) }, { MCOLOR, v (120) }, { MSHAPE, v (70) }, { MSWEEP, v (28) }, { MCONTOUR, v (16) },
                       { EWAVE, SIN }, { ESLOPE, v (14) }, { EMODSLOPE, v (18) }, { ECLICK, C_SNAP }, { ECLICKVOL, v (60) }, { ECLICKFREQ, v (50) },
                       { EFILTF, v (92) }, { EFILTR, v (30) }, { EFILTTYPE, T_HP }, { GAIN, 0.78f } } },
        { M_ESNARE,  { { MPITCH, v (60) }, { MDECAY, v (44) }, { MCOLOR, v (127) }, { MSHAPE, v (127) }, { MSWEEP, 0 }, { MCONTOUR, 0 },
                       { EREPEAT, v (30) }, { EATTACK, v (8) }, { ESLOPE, v (6) }, { ECLICKVOL, 0 },
                       { EFILTF, v (68) }, { EFILTR, v (100) }, { EFILTTYPE, T_BP }, { GAIN, 0.84f } } },
        { M_EHAT,    { { MPITCH, v (100) }, { MDECAY, v (12) }, { MCOLOR, v (104) }, { MSHAPE, v (100) }, { MSWEEP, v (111) }, { MCONTOUR, v (100) },
                       { EWAVE, REC }, { EFMWAVE, REC }, { EFM2WAVE, REC }, { ESLOPE, v (5) }, { ECLICKVOL, 0 },
                       { EFILTF, v (120) }, { EFILTR, v (40) }, { EFILTTYPE, T_HP }, { GAIN, 0.82f } } },
        { M_EHAT,    { { MPITCH, v (100) }, { MDECAY, v (40) }, { MCOLOR, v (104) }, { MSHAPE, v (100) }, { MSWEEP, v (111) }, { MCONTOUR, v (100) },
                       { EWAVE, REC }, { EFMWAVE, REC }, { EFM2WAVE, REC }, { ESLOPE, v (12) }, { ECLICKVOL, 0 },
                       { EFILTF, v (118) }, { EFILTR, v (40) }, { EFILTTYPE, T_HP }, { GAIN, 0.80f } } },
        { M_EDRUM,   { { MPITCH, v (48) }, { MDECAY, v (40) }, { MCOLOR, 0 }, { MSHAPE, v (64) }, { MSWEEP, v (24) }, { MCONTOUR, v (30) },
                       { EWAVE, SIN }, { ESLOPE, v (30) }, { EMODSLOPE, v (30) }, { ECLICK, C_OFFSET }, { ECLICKVOL, v (50) },
                       { EFILTF, 1.0f }, { EFILTTYPE, T_LP }, { GAIN, 0.80f } } },
        { M_EDRUM,   { { MPITCH, v (84) }, { MDECAY, v (6) }, { MCOLOR, v (60) }, { MSHAPE, v (100) }, { MSWEEP, v (10) }, { MCONTOUR, v (6) },
                       { EWAVE, SIN }, { EFMWAVE, SIN }, { ESLOPE, v (4) }, { ECLICK, C_RIM }, { ECLICKVOL, v (90) },
                       { EFILTF, v (104) }, { EFILTR, v (40) }, { EFILTTYPE, T_BP }, { GAIN, 0.78f } } },
        { M_EDRUM,   { { MPITCH, v (71) }, { MDECAY, v (30) }, { MCOLOR, v (63) }, { MSHAPE, v (78) }, { MSWEEP, 0 }, { MCONTOUR, 0 },
                       { EWAVE, REC }, { EFMWAVE, REC }, { EFMMODE, MIX }, { ESLOPE, v (3) }, { ECLICKVOL, 0 },
                       { EFILTF, v (92) }, { EFILTR, v (70) }, { EFILTTYPE, T_BP }, { GAIN, 0.80f } } } } },

    { "ERROR TECHNO", {
        { M_EDRUM,   { { MPITCH, v (31) }, { MDECAY, v (36) }, { MCOLOR, v (30) }, { MSHAPE, v (52) }, { MSWEEP, v (60) }, { MCONTOUR, v (20) },
                       { EWAVE, SIN }, { EFMWAVE, TRI }, { ESLOPE, v (34) }, { EMODSLOPE, v (16) }, { ECLICK, C_KICK2 }, { ECLICKVOL, v (80) },
                       { ECLICKFREQ, v (36) }, { EFILTF, v (110) }, { EFILTR, v (30) }, { EFILTTYPE, T_LP }, { EFILTDRV, v (40) }, { EDIST, v (70) }, { GAIN, 0.74f } } },
        { M_ESNARE,  { { MPITCH, v (58) }, { MDECAY, v (30) }, { MCOLOR, v (110) }, { MSHAPE, v (104) }, { MSWEEP, v (50) }, { MCONTOUR, v (14) },
                       { EWAVE, TRI }, { ESLOPE, v (8) }, { EMODSLOPE, v (14) }, { ECLICK, C_CLICK2 }, { ECLICKVOL, v (60) },
                       { EFILTF, v (80) }, { EFILTR, v (70) }, { EFILTTYPE, T_BP }, { EDIST, v (50) }, { GAIN, 0.76f } } },
        { M_ESNARE,  { { MPITCH, v (60) }, { MDECAY, v (34) }, { MCOLOR, v (127) }, { MSHAPE, v (127) }, { MSWEEP, 0 }, { MCONTOUR, 0 },
                       { EREPEAT, v (36) }, { EATTACK, v (5) }, { ESLOPE, v (5) }, { ECLICKVOL, 0 },
                       { EFILTF, v (78) }, { EFILTR, v (110) }, { EFILTTYPE, T_BP }, { EDIST, v (30) }, { GAIN, 0.78f } } },
        { M_EHAT,    { { MPITCH, v (108) }, { MDECAY, v (10) }, { MCOLOR, v (115) }, { MSHAPE, v (127) }, { MSWEEP, v (120) }, { MCONTOUR, v (110) },
                       { EWAVE, SAW }, { EFMWAVE, REC }, { EFM2WAVE, NOI }, { ESLOPE, v (4) }, { ECLICK, C_TICK }, { ECLICKVOL, v (40) },
                       { EFILTF, v (122) }, { EFILTR, v (60) }, { EFILTTYPE, T_HP }, { EDIST, v (20) }, { GAIN, 0.76f } } },
        { M_ECYMBAL, { { MPITCH, v (90) }, { MDECAY, v (54) }, { MCOLOR, v (102) }, { MSHAPE, v (110) }, { MSWEEP, v (117) }, { MCONTOUR, v (80) },
                       { EWAVE, REC }, { EFMWAVE, SIN }, { EFM2WAVE, NOI }, { ESLOPE, v (10) }, { ECLICKVOL, 0 },
                       { EFILTF, v (114) }, { EFILTR, v (100) }, { EFILTTYPE, T_BP }, { GAIN, 0.72f } } },
        { M_EDRUM,   { { MPITCH, v (40) }, { MDECAY, v (40) }, { MCOLOR, v (40) }, { MSHAPE, v (47) }, { MSWEEP, v (44) }, { MCONTOUR, v (30) },
                       { EWAVE, SIN }, { EFMWAVE, SIN }, { ESLOPE, v (28) }, { EMODSLOPE, v (26) }, { ECLICK, C_TOM }, { ECLICKVOL, v (40) },
                       { EFILTF, v (100) }, { EFILTR, v (60) }, { EFILTTYPE, T_LP }, { EDIST, v (40) }, { GAIN, 0.72f } } },
        { M_EDRUM,   { { MPITCH, v (90) }, { MDECAY, v (5) }, { MCOLOR, v (90) }, { MSHAPE, v (103) }, { MSWEEP, v (30) }, { MCONTOUR, v (4) },
                       { EWAVE, SIN }, { EFMWAVE, SAW }, { ESLOPE, v (3) }, { ECLICK, C_CLICK }, { ECLICKVOL, v (90) },
                       { EFILTF, v (110) }, { EFILTR, v (80) }, { EFILTTYPE, T_HP }, { EDIST, v (40) }, { GAIN, 0.66f } } },
        { M_ECYMBAL, { { MPITCH, v (76) }, { MDECAY, v (30) }, { MCOLOR, v (83) }, { MSHAPE, v (70) }, { MSWEEP, v (95) }, { MCONTOUR, v (30) },
                       { EWAVE, SIN }, { EFMWAVE, SIN }, { EFM2WAVE, SIN }, { ESLOPE, v (8) }, { ECLICKVOL, 0 },
                       { EFILTF, v (100) }, { EFILTR, v (50) }, { EFILTTYPE, T_BP }, { ECRUSH, v (30) }, { GAIN, 0.76f } } } } },

    { "ERROR ELECTRO", {
        { M_EDRUM,   { { MPITCH, v (34) }, { MDECAY, v (40) }, { MCOLOR, v (50) }, { MSHAPE, v (40) }, { MSWEEP, v (70) }, { MCONTOUR, v (14) },
                       { EWAVE, TRI }, { EFMWAVE, SIN }, { ESLOPE, v (30) }, { EMODSLOPE, v (12) }, { ECLICK, C_CLICK }, { ECLICKVOL, v (60) },
                       { EFILTF, v (100) }, { EFILTR, v (50) }, { EFILTTYPE, T_LP }, { EDIST, v (60) }, { GAIN, 0.80f } } },
        { M_ESNARE,  { { MPITCH, v (66) }, { MDECAY, v (28) }, { MCOLOR, v (100) }, { MSHAPE, v (40) }, { MSWEEP, v (80) }, { MCONTOUR, v (22) },
                       { EWAVE, TRI }, { ESLOPE, v (12) }, { EMODSLOPE, v (10) }, { ECLICK, C_SNAP }, { ECLICKVOL, v (80) }, { ECLICKFREQ, v (60) },
                       { EFILTF, v (96) }, { EFILTR, v (50) }, { EFILTTYPE, T_HP }, { EDIST, v (40) }, { GAIN, 0.72f } } },
        { M_ESNARE,  { { MPITCH, v (60) }, { MDECAY, v (36) }, { MCOLOR, v (127) }, { MSHAPE, v (127) }, { MSWEEP, 0 }, { MCONTOUR, 0 },
                       { EREPEAT, v (24) }, { EATTACK, v (9) }, { ESLOPE, v (8) }, { ECLICKVOL, 0 },
                       { EFILTF, v (64) }, { EFILTR, v (90) }, { EFILTTYPE, T_BP }, { ECRUSH, v (40) }, { GAIN, 0.86f } } },
        { M_EHAT,    { { MPITCH, v (104) }, { MDECAY, v (12) }, { MCOLOR, v (98) }, { MSHAPE, v (110) }, { MSWEEP, v (119) }, { MCONTOUR, v (70) },
                       { EWAVE, REC }, { EFMWAVE, REC }, { EFM2WAVE, NOI }, { ESLOPE, v (5) }, { ECLICKVOL, 0 },
                       { EFILTF, v (121) }, { EFILTR, v (50) }, { EFILTTYPE, T_HP }, { ECRUSH, v (20) }, { GAIN, 0.80f } } },
        { M_EHAT,    { { MPITCH, v (104) }, { MDECAY, v (30) }, { MCOLOR, v (98) }, { MSHAPE, v (110) }, { MSWEEP, v (119) }, { MCONTOUR, v (70) },
                       { EWAVE, REC }, { EFMWAVE, REC }, { EFM2WAVE, NOI }, { ESLOPE, v (12) }, { ECLICKVOL, 0 },
                       { EFILTF, v (119) }, { EFILTR, v (50) }, { EFILTTYPE, T_HP }, { ECRUSH, v (20) }, { GAIN, 0.78f } } },
        { M_EDRUM,   { { MPITCH, v (50) }, { MDECAY, v (36) }, { MCOLOR, v (20) }, { MSHAPE, v (62) }, { MSWEEP, v (64) }, { MCONTOUR, v (18) },
                       { EWAVE, SIN }, { ESLOPE, v (26) }, { EMODSLOPE, v (14) }, { ECLICK, C_SNAP }, { ECLICKVOL, v (60) },
                       { EFILTF, 1.0f }, { EFILTTYPE, T_LP }, { EDIST, v (30) }, { GAIN, 0.72f } } },
        { M_EDRUM,   { { MPITCH, v (88) }, { MDECAY, v (7) }, { MCOLOR, v (80) }, { MSHAPE, v (96) }, { MSWEEP, v (24) }, { MCONTOUR, v (6) },
                       { EWAVE, REC }, { EFMWAVE, SIN }, { ESLOPE, v (4) }, { ECLICK, C_RIM }, { ECLICKVOL, v (100) },
                       { EFILTF, v (106) }, { EFILTR, v (60) }, { EFILTTYPE, T_BP }, { GAIN, 0.74f } } },
        { M_EDRUM,   { { MPITCH, v (69) }, { MDECAY, v (40) }, { MCOLOR, v (63) }, { MSHAPE, v (76) }, { MSWEEP, 0 }, { MCONTOUR, 0 },
                       { EWAVE, REC }, { EFMWAVE, REC }, { EFMMODE, MIX }, { ESLOPE, v (5) }, { ECLICKVOL, 0 },
                       { EFILTF, v (90) }, { EFILTR, v (76) }, { EFILTTYPE, T_BP }, { EDIST, v (30) }, { GAIN, 0.74f } } } } },

    { "ERROR GLITCH", {
        { M_EDRUM,   { { MPITCH, v (36) }, { MDECAY, v (28) }, { MCOLOR, v (70) }, { MSHAPE, v (70) }, { MSWEEP, v (80) }, { MCONTOUR, v (12) },
                       { EWAVE, SIN }, { EFMWAVE, SAW }, { ESLOPE, v (20) }, { EMODSLOPE, v (10) }, { ECLICK, C_DRIP }, { ECLICKVOL, v (80) },
                       { EFILTF, v (106) }, { EFILTR, v (90) }, { EFILTTYPE, T_LP2 }, { EDIST, v (90) }, { ECRUSH, v (40) }, { GAIN, 0.76f } } },
        { M_ESNARE,  { { MPITCH, v (70) }, { MDECAY, v (24) }, { MCOLOR, v (80) }, { MSHAPE, v (80) }, { MSWEEP, v (100) }, { MCONTOUR, v (10) },
                       { EWAVE, PWM }, { EPWM, 0.2f }, { ESLOPE, v (8) }, { EMODSLOPE, v (8) }, { ECLICK, C_SNARE }, { ECLICKVOL, v (70) }, { ECLICKFREQ, v (70) },
                       { EFILTF, v (84) }, { EFILTR, v (110) }, { EFILTTYPE, T_PEAK }, { EDIST, v (70) }, { ECRUSH, v (70) }, { GAIN, 0.70f } } },
        { M_ECYMBAL, { { MPITCH, v (64) }, { MDECAY, v (30) }, { MCOLOR, v (91) }, { MSHAPE, v (127) }, { MSWEEP, v (40) }, { MCONTOUR, v (127) },
                       { EWAVE, NOI }, { EFMWAVE, REC }, { EFM2WAVE, NOI }, { EREPEAT, v (48) }, { EATTACK, v (7) }, { ESLOPE, v (6) }, { ECLICK, C_CLAP }, { ECLICKVOL, v (60) },
                       { EFILTF, v (82) }, { EFILTR, v (100) }, { EFILTTYPE, T_BP }, { ECRUSH, v (60) }, { GAIN, 0.80f } } },
        { M_EHAT,    { { MPITCH, v (112) }, { MDECAY, v (8) }, { MCOLOR, v (120) }, { MSHAPE, v (127) }, { MSWEEP, v (90) }, { MCONTOUR, v (127) },
                       { EWAVE, PWM }, { EPWM, 0.1f }, { EFMWAVE, SAW }, { EFM2WAVE, NOI }, { ESLOPE, v (3) }, { ECLICK, C_TICK }, { ECLICKVOL, v (60) },
                       { EFILTF, v (120) }, { EFILTR, v (90) }, { EFILTTYPE, T_HP }, { ECRUSH, v (80) }, { GAIN, 0.70f } } },
        { M_EHAT,    { { MPITCH, v (112) }, { MDECAY, v (28) }, { MCOLOR, v (120) }, { MSHAPE, v (127) }, { MSWEEP, v (90) }, { MCONTOUR, v (127) },
                       { EWAVE, PWM }, { EPWM, 0.1f }, { EFMWAVE, SAW }, { EFM2WAVE, NOI }, { ESLOPE, v (10) }, { ECLICKVOL, 0 },
                       { EFILTF, v (118) }, { EFILTR, v (90) }, { EFILTTYPE, T_HP }, { ECRUSH, v (80) }, { GAIN, 0.80f } } },
        { M_EDRUM,   { { MPITCH, v (55) }, { MDECAY, v (30) }, { MCOLOR, v (100) }, { MSHAPE, v (82) }, { MSWEEP, v (70) }, { MCONTOUR, v (20) },
                       { EWAVE, SIN }, { EFMWAVE, REC }, { ESLOPE, v (18) }, { EMODSLOPE, v (14) }, { ECLICK, C_DRIP }, { ECLICKVOL, v (60) },
                       { EFILTF, v (96) }, { EFILTR, v (100) }, { EFILTTYPE, T_LP2 }, { EDIST, v (60) }, { ECRUSH, v (90) }, { GAIN, 0.66f } } },
        { M_EDRUM,   { { MPITCH, v (100) }, { MDECAY, v (4) }, { MCOLOR, v (127) }, { MSHAPE, v (110) }, { MSWEEP, v (40) }, { MCONTOUR, v (4) },
                       { EWAVE, NOI }, { EFMWAVE, REC }, { ESLOPE, v (2) }, { ECLICK, C_SNAP2 }, { ECLICKVOL, v (100) },
                       { EFILTF, v (110) }, { EFILTR, v (100) }, { EFILTTYPE, T_PEAK }, { ECRUSH, v (60) }, { GAIN, 0.62f } } },
        { M_ECYMBAL, { { MPITCH, v (80) }, { MDECAY, v (36) }, { MCOLOR, v (87) }, { MSHAPE, v (90) }, { MSWEEP, v (99) }, { MCONTOUR, v (60) },
                       { EWAVE, SIN }, { EFMWAVE, SIN }, { EFM2WAVE, SIN }, { ESLOPE, v (6) }, { ECLICKVOL, 0 },
                       { EFILTF, v (104) }, { EFILTR, v (90) }, { EFILTTYPE, T_BP }, { ECRUSH, v (100) }, { GAIN, 0.62f } } } } },
    };
    count = (int) (sizeof (kits) / sizeof (kits[0]));
    return kits;
}

/* a lane to an ERROR KIT sound: every knob back to its default, then the kit's values */
template <typename SetKnob>
inline void applyErrorLane (const ErrorLane& l, SetKnob&& set)
{
    for (int k = MPITCH; k < NKNOB; ++k) set (k, knobDefault (k));
    for (int k : { (int) GAIN, (int) TUNE, (int) FINE }) set (k, knobDefault (k));
    for (auto [k, val] : l.k) set (k, val);
}
} // namespace kit
