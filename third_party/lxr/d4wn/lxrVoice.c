/* D4WN ERROR KIT: one voice of the LXR-02 sound engine as its own object.
 * The trigger and render code follows the firmware's DrumVoice.c, Snare.c, CymbalVoice.c and HiHat.c, with the
 * voice state in a struct instead of a global and no front panel faders (D4WN has its own mixer). Each voice has
 * its LFO (lfo.c) and velocity modulation (modulationNode.c) aimed at one of its own parameters. The per-voice
 * sample rate reduction follows mixer.c, the parameter scaling MidiParser.c.
 * Based on the LXR-02 firmware, Copyright (C) 2012-2026 Erica Synths, modified for D4WN (2026).
 * SPDX-License-Identifier: GPL-3.0-only (see NOTICE.md in this folder) */
#include "lxrVoice.h"
#include "Soundengine/DSPAudio/Oscillator.h"
#include "Soundengine/DSPAudio/ResonantFilter.h"
#include "Soundengine/DSPAudio/SlopeEg2.h"
#include "Soundengine/DSPAudio/Decay.h"
#include "Soundengine/DSPAudio/snapEg.h"
#include "Soundengine/DSPAudio/transientGenerator.h"
#include "Soundengine/DSPAudio/transientTables.h"
#include "Soundengine/DSPAudio/distortion.h"
#include "Soundengine/DSPAudio/BufferTools.h"
#include "Soundengine/DSPAudio/wavetable.h"
#include <math.h>

#define FILTER_SHAPER -0.9f

struct LxrVoice
{
	int type;
	OscInfo osc, modOsc, modOsc2, noiseOsc;
	float fmModAmount, fmModAmount2, mix, egPitchModAmount, velo, pwm;
	uint8_t mixOscs, filterType;
	DecayEg pitchEg;
	SlopeEg2 volEg;
	SnapEg snapEg;
	TransientGenerator transGen;
	ResonantFilter filter;
	Distortion distortion;
	double ampFilterInput, lastGain;
	float egValueOscVol;
	float decimRate, decimCnt;
	int16_t decimHold;
	float vol;
	uint8_t volumeMod;
	/* LFO (lfo.c) */
	uint32_t lfoPhase, lfoInc, lfoOffset;
	uint8_t lfoWave, lfoSync, lfoRetrig;
	float lfoFreq, lfoRnd, lfoAmount, bpm;
	int lfoDest;                       /* an LP_, -1: off */
	/* velocity modulation (modulationNode.c) */
	float velAmount;
	int velDest;
	int16_t p[LP_NPARAM];
};

int lxr_voiceSize (void) { return (int) sizeof (LxrVoice); }

static float valueShaperF2F (float val, float shape)
{
	const float k = 2*shape/(1.0001f-shape);
	return ((1+k)*val/(1+k*fabsf(val)));
}
static float calcPitchModAmount (uint8_t data2)
{
	const float val = data2/127.f;
	return val*val*PITCH_AMOUNT_FACTOR;
}
static void oscDefaults (OscInfo* o, uint8_t wave, uint8_t fm)
{
	memset (o, 0, sizeof (OscInfo));
	o->freq = 440;
	o->waveform = wave;
	o->fmMod = fm;
	o->midiFreq = 70<<8 | 64;
	o->pitchMod = 1.0f;
	o->modNodeValue = 1;
	o->baseNote = 60;
}
static void setCoarse (OscInfo* o, int v) { o->midiFreq = (uint16_t) ((o->midiFreq & 0x00ff) | (v << 8)); osc_recalcFreq (o); }
static void setFine (OscInfo* o, int v)   { o->midiFreq = (uint16_t) ((o->midiFreq & 0xff00) | v); osc_recalcFreq (o); }
static uint8_t wave (int v) { return (uint8_t) (v >= NUM_OSC_WAVEFORMS ? NUM_OSC_WAVEFORMS - 1 : v); }

void lxr_init (LxrVoice* v, int type)
{
	memset (v, 0, sizeof (LxrVoice));
	v->type = type;
	for (int i = 0; i < LP_NPARAM; ++i) v->p[i] = -1;
	SnapEg_init (&v->snapEg);
	transient_init (&v->transGen);
	DecayEg_init (&v->pitchEg);
	slopeEg2_init (&v->volEg);
	SVF_init (&v->filter);
	setDistortionShape (&v->distortion, 0.f);
	v->egPitchModAmount = 0.5f;
	v->fmModAmount = v->fmModAmount2 = 0.5f;
	v->velo = 1;
	v->decimRate = 1;
	v->vol = 0.8f;
	v->volumeMod = 1;
	v->lfoInc = 1; v->lfoFreq = 1; v->lfoDest = -1; v->velDest = -1; v->bpm = 120;
	switch (type)
	{
		case LXR_DRUM:
			oscDefaults (&v->osc, SINE, 0);
			oscDefaults (&v->modOsc, TRI, 0);
			v->filterType = FILTER_LP;
			v->mixOscs = 0;
			break;
		case LXR_SNARE:
			oscDefaults (&v->osc, TRI, 0);
			oscDefaults (&v->noiseOsc, TRI, 0);
			v->noiseOsc.freq = 22000;
			v->filterType = FILTER_HP;
			break;
		default:   /* CYMBAL and HAT: 3 operator FM */
			oscDefaults (&v->osc, TRI, 1);
			oscDefaults (&v->modOsc, SINE, 0);
			oscDefaults (&v->modOsc2, NOISE, 0);
			v->filterType = type == LXR_HAT ? FILTER_HP : FILTER_BP;
			break;
	}
}

#define LFO_RATE ((float) LXR_RATE / (float) LXR_BLOCK)
static uint32_t lfoPhaseInc (float freq, uint8_t sync, float bpm)   /* lfo.c lfo_calcPhaseInc */
{
	static const float scaler[12] = { 0, 0.25f, 0.5f, 1, 2, 3, 4, 6, 8, 12, 16, 32 };
	if (sync == 0 || sync > 11) return (uint32_t) (freq / LFO_RATE * 4294967295.f);
	const float tempoAsFrequency = bpm > 0 ? bpm / 60.f / 4 : 0.f;
	return (uint32_t) ((tempoAsFrequency * scaler[sync]) / LFO_RATE * 4294967295.f);
}

/* one parameter at its firmware value (MidiParser.c midiParser_ccHandler for this voice) */
static void applyRaw (LxrVoice* v, int param, int value)
{
	const float flt = value / 127.f;
	const int drum = v->type == LXR_DRUM, snare = v->type == LXR_SNARE, metal = v->type >= LXR_CYMBAL;
	switch (param)
	{
		case LP_COARSE: setCoarse (&v->osc, value); break;
		case LP_FINE:   setFine (&v->osc, value); break;
		case LP_WAVE:   v->osc.waveform = wave (value); break;
		case LP_PWM:    v->pwm = flt; break;
		case LP_ATTACK: slopeEg2_setAttack (&v->volEg, (uint8_t) value, 0); break;
		case LP_DECAY:  slopeEg2_setDecay (&v->volEg, (uint8_t) value, 0); break;
		case LP_SLOPE:  slopeEg2_setSlope (&v->volEg, (uint8_t) value); break;
		case LP_REPEAT: if (! drum) v->volEg.repeat = (uint8_t) (value > 15 ? 15 : value); break;
		case LP_MODDECAY: DecayEg_setDecay (&v->pitchEg, (uint8_t) value); break;
		case LP_MODSLOPE: DecayEg_setSlope (&v->pitchEg, (uint8_t) (value > 126 ? 126 : value)); break;
		case LP_MODAMT:   v->egPitchModAmount = calcPitchModAmount ((uint8_t) value); break;
		case LP_FMAMT:  v->fmModAmount = flt; break;
		case LP_FMFREQ: if (drum || metal) setCoarse (&v->modOsc, value); break;
		case LP_FMWAVE: if (drum || metal) v->modOsc.waveform = wave (value); break;
		case LP_FMMODE: v->mixOscs = value != 0; break;
		case LP_FM2AMT:  v->fmModAmount2 = flt; break;
		case LP_FM2FREQ: if (metal) setCoarse (&v->modOsc2, value); break;
		case LP_FM2WAVE: if (metal) v->modOsc2.waveform = wave (value); break;
		case LP_NOISEF: if (snare) v->noiseOsc.freq = flt * 22000; break;
		case LP_MIX:    v->mix = flt; break;
		case LP_CLKWAVE: transient_setWaveform (&v->transGen, (uint8_t) (value > NUM_TRANSIENTS + 1 ? NUM_TRANSIENTS + 1 : value)); break;
		case LP_CLKVOL:  v->transGen.volume = flt; break;
		case LP_CLKFREQ: v->transGen.pitch = 1.f + ((value/33.9f)-0.75f); break;
		case LP_FILTF:   SVF_directSetFilterValue (&v->filter, valueShaperF2F (flt, FILTER_SHAPER)); break;
		case LP_FILTR:   SVF_setReso (&v->filter, flt); break;
		case LP_FILTTYPE: v->filterType = (uint8_t) ((value > 7 ? 7 : value) + 1); break;   /* 7 + 1 = FILTER_OFF */
		case LP_FILTDRV: SVF_setDrive (&v->filter, flt); break;
		case LP_DIST:    setDistortionShape (&v->distortion, flt); break;
		case LP_DECIM:   v->decimRate = valueShaperF2F (flt, -0.7f); break;
		case LP_VOL:     v->vol = flt; break;
		case LP_VELOVOL: v->volumeMod = value != 0; break;
		case LP_LFOFREQ:
		{
			float f = 0.0078125f + flt * (1.f - 0.0078125f);
			v->lfoFreq = f * f * f * 200.f;
			v->lfoInc = lfoPhaseInc (v->lfoFreq, v->lfoSync, v->bpm);
			break;
		}
		case LP_LFOWAVE:   v->lfoWave = (uint8_t) (value > 7 ? 7 : value); break;
		case LP_LFOSYNC:   v->lfoSync = (uint8_t) (value > 11 ? 11 : value); v->lfoInc = lfoPhaseInc (v->lfoFreq, v->lfoSync, v->bpm); break;
		case LP_LFORETRIG: v->lfoRetrig = value != 0; break;
		case LP_LFOOFFSET: v->lfoOffset = (uint32_t) (flt * 4294967295.f); break;
		case LP_LFOAMT:    v->lfoAmount = flt; break;
		case LP_VELAMT:    v->velAmount = flt; break;
		default: break;
	}
}

/* a modulation aimed at a parameter: its own value plus amount * (val*2-1), as modNode_updateValue */
static void modulate (LxrVoice* v, int dest, float amount, float val)
{
	if (dest < 0 || dest >= LP_LFOFREQ) return;
	float nv = (v->p[dest] < 0 ? 0 : v->p[dest]) / 127.f + amount * (val * 2.f - 1.f);
	nv = nv < 0 ? 0 : (nv > 1 ? 1 : nv);
	applyRaw (v, dest, (int) (nv * 127.f + 0.5f));
}

void lxr_set (LxrVoice* v, int param, int value)
{
	if (param < 0 || param >= LP_NPARAM) return;
	value = value < 0 ? 0 : (value > 127 ? 127 : value);
	if (v->p[param] == value) return;
	v->p[param] = (int16_t) value;
	if (param == LP_LFODEST || param == LP_VELDEST)
	{
		int* d = param == LP_LFODEST ? &v->lfoDest : &v->velDest;
		const int old = *d;
		*d = (value > 0 && value - 1 < LP_LFOFREQ) ? value - 1 : -1;
		if (old >= 0 && old != *d && v->p[old] >= 0) applyRaw (v, old, v->p[old]);   /* back to its own value */
		return;
	}
	applyRaw (v, param, value);
}

void lxr_setBpm (LxrVoice* v, float bpm)
{
	if (bpm == v->bpm) return;
	v->bpm = bpm;
	if (v->lfoSync) v->lfoInc = lfoPhaseInc (v->lfoFreq, v->lfoSync, v->bpm);
}

static float lfoCalc (LxrVoice* v)   /* lfo.c lfo_calc */
{
	const uint32_t oldPhase = v->lfoPhase;
	v->lfoPhase += v->lfoInc;
	const int overflow = oldPhase > v->lfoPhase;
	const float x = v->lfoPhase / 4294967295.f;
	switch (v->lfoWave)
	{
		case 0: return ((sine_table[(v->lfoPhase>>20)]/32767.f) + 1)/2.f;
		case 1: return 1.f - fabsf (x*2 - 1);
		case 2: return x;
		case 3: return 1.f - x;
		case 4: return v->lfoPhase > 0x7fffffff ? 1.f : 0.f;
		case 5: if (overflow) v->lfoRnd = GetRngValue() / 4294967295.f; return v->lfoRnd;
		case 6: return x*x*x;
		case 7: { const float y = 1.f - x; return y*y*y; }
		default: return 0;
	}
}

void lxr_lfoState (const LxrVoice* v, uint32_t* phase, float* rnd) { *phase = v->lfoPhase; *rnd = v->lfoRnd; }

void lxr_lfoResume (LxrVoice* v, uint32_t phase, float rnd, double blocks)
{
	const double rounds = phase / 4294967296.0 + (blocks > 0 ? blocks : 0) * (v->lfoInc / 4294967296.0);
	v->lfoPhase = (uint32_t) ((rounds - floor (rounds)) * 4294967295.0);
	v->lfoRnd = rounds >= 1.0 ? GetRngValue() / 4294967295.f : rnd;      /* the random wave: a new value in every round */
}

/* the firmware's start phases: sine from its peak region, the wavetables at a quarter (offset mode moves them) */
static void startPhase (OscInfo* o, float offset, int sinePlus)
{
	if (o->waveform == SINE)
		o->phase = (uint32_t) ((sinePlus ? 1024 : 0) + ((0x3ff<<20) - (sinePlus ? 1024 : 0))*offset);
	else if (o->waveform > SINE && o->waveform <= REC)
		o->phase = (uint32_t) ((0xff<<22)*offset);
	else
		o->phase = 0;
}

void lxr_trigger (LxrVoice* v, int velocity, int note)
{
	if (note < 0) note = 0;
	if (note > 127) note = 127;
	if (v->lfoRetrig) v->lfoPhase = v->lfoOffset;                          /* lfo_retrigger */
	if (v->velDest >= 0) modulate (v, v->velDest, v->velAmount, velocity / 127.f);
	const float offset = v->transGen.waveform == 1 ? 1.f - v->transGen.volume : 1.f;   /* offset mode */
	switch (v->type)
	{
		case LXR_DRUM:
			startPhase (&v->osc, offset, 1);
			startPhase (&v->modOsc, 1.f, 1);
			osc_setBaseNote (&v->osc, (uint8_t) note);
			osc_setBaseNote (&v->modOsc, (uint8_t) note);
			DecayEg_trigger (&v->pitchEg);
			SVF_reset (&v->filter);
			break;
		case LXR_SNARE:
			startPhase (&v->osc, offset, 0);
			DecayEg_trigger (&v->pitchEg);
			osc_setBaseNote (&v->osc, (uint8_t) note);
			break;
		default:
			startPhase (&v->osc, offset, 0);
			v->modOsc.phase = 0;
			v->modOsc2.phase = 0;
			osc_setBaseNote (&v->osc, (uint8_t) note);
			osc_setBaseNote (&v->modOsc, (uint8_t) note);
			osc_setBaseNote (&v->modOsc2, (uint8_t) note);
			break;
	}
	slopeEg2_trigger (&v->volEg);
	v->velo = velocity / 127.f;
	transient_trigger (&v->transGen);
	SnapEg_trigger (&v->snapEg);
}

/* once per block, like the firmware's calc...Async */
static void calcAsync (LxrVoice* v)
{
	if (v->type == LXR_DRUM || v->type == LXR_SNARE)
	{
		const float egPitchVal = DecayEg_calc (&v->pitchEg);
		v->osc.pitchMod = 1 + egPitchVal*v->egPitchModAmount;
		if (v->transGen.waveform == 0)
			v->osc.pitchMod += SnapEg_calc (&v->snapEg, v->transGen.pitch)*v->transGen.volume;
		if (v->type == LXR_DRUM)
		{
			v->osc.fmMod = v->fmModAmount * egPitchVal;
			if (v->volEg.attack == 1 && (v->volEg.state == EG_A || v->volEg.state == EG_REPEAT))
			{
				v->ampFilterInput = slopeEg2_calc (&v->volEg);   /* attack 0: no interpolation */
				v->lastGain = v->ampFilterInput;
			}
			else
			{
				v->lastGain = v->ampFilterInput;
				v->ampFilterInput = slopeEg2_calc (&v->volEg);
			}
			osc_setFreq (&v->osc);
			osc_setFreq (&v->modOsc);
		}
		else
		{
			v->egValueOscVol = slopeEg2_calc (&v->volEg);
			osc_setFreq (&v->osc);
			osc_setFreq (&v->noiseOsc);
		}
		return;
	}
	v->egValueOscVol = slopeEg2_calc (&v->volEg);
	if (v->transGen.waveform == 0)
		v->osc.pitchMod = 1 + SnapEg_calc (&v->snapEg, v->transGen.pitch)*v->transGen.volume;
	osc_setFreq (&v->osc);
	osc_setFreq (&v->modOsc);
	osc_setFreq (&v->modOsc2);
}

static void renderDrum (LxrVoice* v, int16_t* buf)
{
	const uint8_t size = LXR_BLOCK;
	int16_t modBuf[LXR_BLOCK];
	calcNextOscSampleBlock (&v->modOsc, modBuf, size, v->fmModAmount, v->pwm);
	if (v->mixOscs)
	{
		calcNextOscSampleBlock (&v->osc, buf, size, (1.f-v->fmModAmount), v->pwm);
		bufferTool_addBuffersSaturating (buf, modBuf, size);
	}
	else
		calcNextOscSampleFmBlock (&v->osc, modBuf, buf, size, 1.0f, v->pwm);
	transient_calcBlock (&v->transGen, modBuf, size);
	bufferTool_addBuffersSaturating (buf, modBuf, size);
	SVF_calcBlockZDF (&v->filter, v->filterType, buf, size);
	bufferTool_addGainInterpolated (buf, (float) v->ampFilterInput, (float) v->lastGain, size);
	if (v->volumeMod) bufferTool_addGain (buf, v->velo, size);
	calcDistBlock (&v->distortion, buf, size);
	for (int i = 0; i < size; i++) buf[i] *= v->vol;
}

static void renderSnare (LxrVoice* v, int16_t* buf)
{
	const uint8_t size = LXR_BLOCK;
	int16_t transBuf[LXR_BLOCK], oscBuf[LXR_BLOCK];
	calcNoiseBlock (&v->noiseOsc, buf, size, 0.9f);
	SVF_calcBlockZDF (&v->filter, v->filterType, buf, size);
	calcNextOscSampleBlock (&v->osc, oscBuf, size, (1.f-v->mix), v->pwm);
	transient_calcBlock (&v->transGen, transBuf, size);
	const float vol = (v->volumeMod ? v->velo : 1.f) * v->egValueOscVol * v->vol;
	for (int j = 0; j < size; j++)
	{
		float tmp = fmaf (buf[j], v->mix, oscBuf[j]);
		tmp += transBuf[j];
		buf[j] = (int16_t) (vol * tmp);
	}
	calcDistBlock (&v->distortion, buf, size);
}

static void renderMetal (LxrVoice* v, int16_t* buf)
{
	const uint8_t size = LXR_BLOCK;
	int16_t mod[LXR_BLOCK], mod2[LXR_BLOCK];
	calcNextOscSampleBlock (&v->modOsc, mod, size, v->fmModAmount, v->pwm);
	calcNextOscSampleBlock (&v->modOsc2, mod2, size, v->fmModAmount2, v->pwm);
	bufferTool_addBuffersSaturating (mod, mod2, size);
	calcNextOscSampleFmBlock (&v->osc, mod, buf, size, v->type == LXR_HAT ? 0.5f : 1.f, v->pwm);
	SVF_calcBlockZDF (&v->filter, v->filterType, buf, size);
	transient_calcBlock (&v->transGen, mod, size);
	bufferTool_addBuffersSaturating (buf, mod, size);
	const float vol = (v->volumeMod ? v->velo : 1.f) * v->egValueOscVol * v->vol;
	for (int j = 0; j < size; j++) buf[j] *= vol;
	calcDistBlock (&v->distortion, buf, size);
}

int lxr_render (LxrVoice* v, float* out)
{
	int16_t buf[LXR_BLOCK];
	if (v->lfoDest >= 0) modulate (v, v->lfoDest, v->lfoAmount, lfoCalc (v));   /* mixer.c: the LFOs, once a block */
	else lfoCalc (v);
	calcAsync (v);
	switch (v->type)
	{
		case LXR_DRUM:  renderDrum (v, buf); break;
		case LXR_SNARE: renderSnare (v, buf); break;
		default:        renderMetal (v, buf); break;
	}
	/* sample rate reduction, as mixer_decimateBlock */
	for (int i = 0; i < LXR_BLOCK; i++)
	{
		v->decimCnt += v->decimRate;
		if (v->decimCnt >= 1.f) { v->decimCnt -= 1.f; v->decimHold = buf[i]; }
		out[i] = v->decimHold * (1.f / 32768.f);
	}
	/* the envelope ends in its decay stage at 0 (or never started) */
	const int egDone = (v->volEg.state == EG_STOPPED || (v->volEg.state == EG_D && v->volEg.value <= 0))
	                && (v->type == LXR_DRUM ? (v->ampFilterInput <= 0.0001 && v->lastGain <= 0.0001) : v->egValueOscVol <= 0.0001f);
	return ! egDone;
}

const char* lxr_transientName (int w)
{
	static const char* n[NUM_TRANSIENTS + 2] = { "SNAP", "OFFSET", "CLICK", "CLICK 2", "TICK", "KICK", "RIM", "DRIP", "HAT", "CLAP", "KICK 2", "SNARE", "TOM", "SNAP 2" };
	return (w >= 0 && w < NUM_TRANSIENTS + 2) ? n[w] : "";
}
