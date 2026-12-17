/* D4WN: stand-in for the STM32 HAL header, so the LXR sound engine compiles on a computer */
#pragma once
#include <stdint.h>
#include <string.h>
#ifndef _USE_MATH_DEFINES
#define _USE_MATH_DEFINES
#endif
#include <math.h>
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
typedef struct { int unused; } RNG_HandleTypeDef;
/* the ARM saturation intrinsics the engine uses, written out in C */
static inline int32_t __SSAT (int32_t x, uint32_t bits) { const int32_t hi = (1 << (bits - 1)) - 1, lo = -(1 << (bits - 1)); return x > hi ? hi : (x < lo ? lo : x); }
static inline uint32_t __USAT (int32_t x, uint32_t bits) { const int32_t hi = (int32_t) ((1u << bits) - 1); return (uint32_t) (x > hi ? hi : (x < 0 ? 0 : x)); }
static inline uint32_t __CLZ (uint32_t v) { uint32_t n = 0; if (v == 0) return 32u; while (! (v & 0x80000000u)) { v <<= 1; ++n; } return n; }
/* two signed 16-bit halves at once, each saturated */
static inline int32_t __lxr_sat16 (int32_t x) { return x > 32767 ? 32767 : (x < -32768 ? -32768 : x); }
static inline uint32_t __QADD16 (uint32_t a, uint32_t b)
{
	const int32_t lo = __lxr_sat16 ((int16_t) (a & 0xffff) + (int16_t) (b & 0xffff));
	const int32_t hi = __lxr_sat16 ((int16_t) (a >> 16) + (int16_t) (b >> 16));
	return ((uint32_t) (uint16_t) lo) | ((uint32_t) (uint16_t) hi << 16);
}
static inline uint32_t __QSUB16 (uint32_t a, uint32_t b)
{
	const int32_t lo = __lxr_sat16 ((int16_t) (a & 0xffff) - (int16_t) (b & 0xffff));
	const int32_t hi = __lxr_sat16 ((int16_t) (a >> 16) - (int16_t) (b >> 16));
	return ((uint32_t) (uint16_t) lo) | ((uint32_t) (uint16_t) hi << 16);
}
/* dual 16x16 multiply, accumulated into 64 bit */
static inline uint64_t __SMLALD (uint32_t a, uint32_t b, uint64_t acc)
{
	return (uint64_t) ((int64_t) acc + (int64_t) (int16_t) (a & 0xffff) * (int16_t) (b & 0xffff) + (int64_t) (int16_t) (a >> 16) * (int16_t) (b >> 16));
}
