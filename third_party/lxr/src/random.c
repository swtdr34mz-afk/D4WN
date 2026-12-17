/* D4WN: the noise source of the LXR sound engine. The hardware reads the STM32 random generator;
 * here a xorshift generator stands in for it.
 * SPDX-License-Identifier: GPL-3.0-only */
#include "Soundengine/DSPAudio/random.h"
RNG_HandleTypeDef hrng;
static uint32_t lxrRngState = 0x9E3779B9u;
void initRng() { lxrRngState = 0x9E3779B9u; }
uint32_t GetRngValue()
{
	uint32_t x = lxrRngState;
	x ^= x << 13; x ^= x >> 17; x ^= x << 5;
	return lxrRngState = x;
}
