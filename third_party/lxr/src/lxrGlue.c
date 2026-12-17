/* D4WN: glue for the LXR sound engine on a computer: fine tune (from the LXR MIDI parser) and the globals
 * the modules expect.
 * Copyright (C) 2012-2026 Erica Synths, modified for D4WN (2026)
 * SPDX-License-Identifier: GPL-3.0-only */
#include "Soundengine/MIDI/MidiParser.h"
#include "Soundengine/globals.h"
#define SEMITONE_UP 1.0594630943592952645618252949463f
float midiParser_calcDetune(uint8_t value)
{
	//linear interpolation between 1(no change) and semitone up/down)
	const float frac = (value/127.f -0.5f);
	return 1.f + frac*(SEMITONE_UP - 1);
}
