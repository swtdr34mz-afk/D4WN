/* D4WN ERROR KIT: one voice of the LXR-02 sound engine as its own object, so D4WN can run many of them.
 * The sound code (oscillators, filter, envelopes, transients, distortion) is the LXR-02 firmware's, unchanged
 * apart from what a computer needs; this file wraps one voice of each type the way the firmware's DrumVoice.c,
 * Snare.c, CymbalVoice.c and HiHat.c drive them.
 * Based on the LXR-02 firmware, Copyright (C) 2012-2026 Erica Synths, modified for D4WN (2026).
 * SPDX-License-Identifier: GPL-3.0-only (see NOTICE.md in this folder) */
#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

enum { LXR_DRUM, LXR_SNARE, LXR_CYMBAL, LXR_HAT, LXR_NTYPE };
#define LXR_RATE 44100
#define LXR_BLOCK 64

/* every parameter as the firmware stores it in a kit (.SND): 0..127, discrete ones as their index
 * (waves 0-5, click 0-13, filter type 0-7 (7 = off), repeat 0-15, mode/velocity on 0-1, LFO wave 0-7, sync 0-11) */
enum LxrParam {
	LP_COARSE, LP_FINE, LP_WAVE, LP_PWM,
	LP_ATTACK, LP_DECAY, LP_SLOPE, LP_REPEAT,
	LP_MODDECAY, LP_MODSLOPE, LP_MODAMT,                 /* pitch/mod envelope (DRUM, SNARE) */
	LP_FMAMT, LP_FMFREQ, LP_FMWAVE, LP_FMMODE,           /* DRUM: FM osc; CYMBAL/HAT: mod osc 1 */
	LP_FM2AMT, LP_FM2FREQ, LP_FM2WAVE,                   /* CYMBAL/HAT: mod osc 2 */
	LP_NOISEF, LP_MIX,                                   /* SNARE */
	LP_CLKWAVE, LP_CLKVOL, LP_CLKFREQ,                   /* transient generator */
	LP_FILTF, LP_FILTR, LP_FILTTYPE, LP_FILTDRV,
	LP_DIST, LP_DECIM,                                   /* DECIM: 127 = full rate */
	LP_VOL, LP_VELOVOL,                                  /* the voice's volume; velocity on volume (0/1) */
	LP_LFOFREQ, LP_LFOWAVE, LP_LFOSYNC, LP_LFORETRIG, LP_LFOOFFSET, LP_LFOAMT, LP_LFODEST,   /* DEST: an LP_ + 1, 0 = off */
	LP_VELAMT, LP_VELDEST,                               /* velocity modulation: amount, an LP_ + 1 */
	LP_NPARAM
};
typedef struct LxrVoice LxrVoice;
int  lxr_voiceSize (void);
void lxr_init (LxrVoice* v, int type);
void lxr_set (LxrVoice* v, int param, int value);   /* only does work when the value changes */
void lxr_trigger (LxrVoice* v, int velocity, int note);
void lxr_setBpm (LxrVoice* v, float bpm);          /* for synced LFOs */
/* On the hardware the LFO runs on while the voice is silent. Here a voice is thrown away when it has died, so its LFO is
 * read before that (state) and handed to the next hit (resume, `blocks` of LXR_BLOCK samples later, before lxr_trigger). */
void lxr_lfoState (const LxrVoice* v, uint32_t* phase, float* rnd);
void lxr_lfoResume (LxrVoice* v, uint32_t phase, float rnd, double blocks);
/* the next LXR_BLOCK samples at LXR_RATE, as floats; returns 0 once the voice has died away */
int  lxr_render (LxrVoice* v, float* out);
const char* lxr_transientName (int w);
#ifdef __cplusplus
}
#endif
