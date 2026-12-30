#pragma once

#include <stdint.h>
#include "../ft2_header.h"
#include "ft2_scopes.h"

#define SCOPE_INIT \
	const uint32_t color = video.palette[PAL_PATTEXT]; \
	uint32_t width = sx + w; \
	int32_t sample, position = s->position; \
	uint64_t positionFrac = s->positionFrac;

#define SCOPE_INIT_PINGPONG \
	const uint32_t color = video.palette[PAL_PATTEXT]; \
	uint32_t width = sx + w; \
	int32_t sample, actualPos, position = s->position; \
	uint64_t positionFrac = s->positionFrac; \
	bool samplingBackwards = s->samplingBackwards;

#define LINED_SCOPE_INIT \
	SCOPE_INIT \
	int32_t smpY1, smpY2; \
	width--;

#define LINED_SCOPE_INIT_PINGPONG \
	SCOPE_INIT_PINGPONG \
	int32_t smpY1, smpY2; \
	width--;

/* ----------------------------------------------------------------------- */
/*                            NO INTERPOLATION                             */
/* ----------------------------------------------------------------------- */

#define NO_INTERPOLATION8 \
	sample = s8[0] << 8;

#define NO_INTERPOLATION16 \
	sample = s16[0];

/* ----------------------------------------------------------------------- */
/*                      2-POINT LINEAR INTERPOLATION                       */
/* ----------------------------------------------------------------------- */

#define LINEAR_INTERPOLATION8(frac) \
	const int32_t f = (frac) >> (SCOPE_FRAC_BITS-15); \
	sample = (s8[0] << 8) + ((((s8[1] - s8[0]) << 8) * f) >> 15);

#define LINEAR_INTERPOLATION16(frac) \
	const int32_t f = (frac) >> (SCOPE_FRAC_BITS-15); \
	sample = s16[0] + (((s16[1] - s16[0]) * f) >> 15);

/* ----------------------------------------------------------------------- */
/*           4-POINT CUBIC B-SPLINE INTERPOLATION (no overshoot)           */
/* ----------------------------------------------------------------------- */

/* Note: Sample data already has fixed tap samples before and at the end
** of the sample/loop, so that out-of-bounds reads get the correct sample
** tap data.
*/

#define SCOPE_FSHIFT (SCOPE_FRAC_BITS-SCOPE_INTRP_PHASES_BITS)

#define CUBIC_BSPLINE_INTERPOLATION(s, frac, smpBits) \
{ \
	const int32_t roundedFrac = (((frac) >> (SCOPE_FSHIFT-1)) + 1) >> 1; \
	const int16_t *t = scopeIntrpLUT + (roundedFrac << SCOPE_INTRP_WIDTH_BITS); \
	sample = ((s[-1] * t[0]) + \
	          ( s[0] * t[1]) + \
	          ( s[1] * t[2]) + \
	          ( s[2] * t[3])) >> (SCOPE_INTRP_SCALE_BITS-(16-smpBits)); \
}

#define CUBIC_BSPLINE_INTERPOLATION8(frac) \
	CUBIC_BSPLINE_INTERPOLATION(s8, frac, 8)

#define CUBIC_BSPLINE_INTERPOLATION16(frac) \
	CUBIC_BSPLINE_INTERPOLATION(s16, frac, 16)

#define CUBIC_BSPLINE_INTERPOLATION8_LOOP(pos, frac) \
	if (s->hasLooped && pos <= s->loopStart+MAX_LEFT_TAPS) \
		s8 = s->leftEdgeTaps8 + (pos - s->loopStart); \
	\
	CUBIC_BSPLINE_INTERPOLATION(s8, frac, 8)

#define CUBIC_BSPLINE_INTERPOLATION16_LOOP(pos, frac) \
	if (s->hasLooped && pos <= s->loopStart+MAX_LEFT_TAPS) \
		s16 = s->leftEdgeTaps16 + (pos - s->loopStart); \
	\
	CUBIC_BSPLINE_INTERPOLATION(s16, frac, 16)

#define INTERPOLATE_SMP8(pos, frac) \
	const int8_t *s8 = s->base8 + pos; \
	if (config.interpolation == INTERPOLATION_DISABLED) \
	{ \
		NO_INTERPOLATION8 \
	} \
	else if (config.interpolation == INTERPOLATION_LINEAR) \
	{ \
		LINEAR_INTERPOLATION8(frac) \
	} \
	else \
	{ \
		CUBIC_BSPLINE_INTERPOLATION8(frac) \
	} \
	sample = (sample * s->volume) >> (16+SCOPE_EXTRA_VOL_BITS);

#define INTERPOLATE_SMP16(pos, frac) \
	const int16_t *s16 = s->base16 + pos; \
	if (config.interpolation == INTERPOLATION_DISABLED) \
	{ \
		NO_INTERPOLATION16 \
	} \
	else if (config.interpolation == INTERPOLATION_LINEAR) \
	{ \
		LINEAR_INTERPOLATION16(frac) \
	} \
	else \
	{ \
		CUBIC_BSPLINE_INTERPOLATION16(frac) \
	} \
	sample = (sample * s->volume) >> (16+SCOPE_EXTRA_VOL_BITS);

#define INTERPOLATE_SMP8_LOOP(pos, frac) \
	const int8_t *s8 = s->base8 + pos; \
	if (config.interpolation == INTERPOLATION_DISABLED) \
	{ \
		NO_INTERPOLATION8 \
	} \
	else if (config.interpolation == INTERPOLATION_LINEAR) \
	{ \
		LINEAR_INTERPOLATION8(frac) \
	} \
	else \
	{ \
		CUBIC_BSPLINE_INTERPOLATION8_LOOP(pos, frac) \
	} \
	sample = (sample * s->volume) >> (16+SCOPE_EXTRA_VOL_BITS);

#define INTERPOLATE_SMP16_LOOP(pos, frac) \
	const int16_t *s16 = s->base16 + pos; \
	if (config.interpolation == INTERPOLATION_DISABLED) \
	{ \
		NO_INTERPOLATION16 \
	} \
	else if (config.interpolation == INTERPOLATION_LINEAR) \
	{ \
		LINEAR_INTERPOLATION16(frac) \
	} \
	else \
	{ \
		CUBIC_BSPLINE_INTERPOLATION16_LOOP(pos, frac) \
	} \
	sample = (sample * s->volume) >> (16+SCOPE_EXTRA_VOL_BITS);

#define SCOPE_GET_SMP8 \
	if (s->active) \
		sample = (s->base8[position] * s->volume) >> (8+SCOPE_EXTRA_VOL_BITS); \
	else \
		sample = 0;

#define SCOPE_GET_SMP16 \
	if (s->active) \
		sample = (s->base16[position] * s->volume) >> (16+SCOPE_EXTRA_VOL_BITS); \
	else \
		sample = 0;

#define SCOPE_GET_SMP8_PINGPONG \
	if (s->active) \
	{ \
		GET_PINGPONG_POSITION \
		sample = (s->base8[actualPos] * s->volume) >> (8+SCOPE_EXTRA_VOL_BITS); \
	} \
	else \
	{ \
		sample = 0; \
	}

#define SCOPE_GET_SMP16_PINGPONG \
	if (s->active) \
	{ \
		GET_PINGPONG_POSITION \
		sample = (s->base16[actualPos] * s->volume) >> (16+SCOPE_EXTRA_VOL_BITS); \
	} \
	else \
	{ \
		sample = 0; \
	}

#define SCOPE_GET_INTERPOLATED_SMP8 \
	if (s->active) \
	{ \
		INTERPOLATE_SMP8(position, (uint32_t)positionFrac) \
	} \
	else \
	{ \
		sample = 0; \
	}

#define SCOPE_GET_INTERPOLATED_SMP16 \
	if (s->active) \
	{ \
		INTERPOLATE_SMP16(position, (uint32_t)positionFrac) \
	} \
	else \
	{ \
		sample = 0; \
	}

#define SCOPE_GET_INTERPOLATED_SMP8_LOOP \
	if (s->active) \
	{ \
		INTERPOLATE_SMP8_LOOP(position, (uint32_t)positionFrac) \
	} \
	else \
	{ \
		sample = 0; \
	}

#define SCOPE_GET_INTERPOLATED_SMP16_LOOP \
	if (s->active) \
	{ \
		INTERPOLATE_SMP16_LOOP(position, (uint32_t)positionFrac) \
	} \
	else \
	{ \
		sample = 0; \
	}

#define GET_PINGPONG_POSITION \
	if (samplingBackwards) \
		actualPos = (s->sampleEnd - 1) - (position - s->loopStart); \
	else \
		actualPos = position;

#define SCOPE_GET_INTERPOLATED_SMP8_PINGPONG \
	if (s->active) \
	{ \
		GET_PINGPONG_POSITION \
		INTERPOLATE_SMP8_LOOP(actualPos, samplingBackwards ? ((uint32_t)positionFrac ^ (uint32_t)SCOPE_FRAC_MASK) : (uint32_t)positionFrac) \
	} \
	else \
	{ \
		sample = 0; \
	}

#define SCOPE_GET_INTERPOLATED_SMP16_PINGPONG \
	if (s->active) \
	{ \
		GET_PINGPONG_POSITION \
		INTERPOLATE_SMP16_LOOP(actualPos, samplingBackwards ? ((uint32_t)positionFrac ^ (uint32_t)SCOPE_FRAC_MASK) : (uint32_t)positionFrac) \
	} \
	else \
	{ \
		sample = 0; \
	}

#define SCOPE_UPDATE_READPOS \
	positionFrac += s->drawDelta; \
	position += positionFrac >> SCOPE_FRAC_BITS; \
	positionFrac &= SCOPE_FRAC_MASK;

#define SCOPE_DRAW_SMP \
	video.frameBuffer[((lineY - sample) * SCREEN_W) + sx] = color;

#define LINED_SCOPE_PREPARE_SMP8 \
	SCOPE_GET_INTERPOLATED_SMP8 \
	smpY1 = lineY - sample; \
	SCOPE_UPDATE_READPOS

#define LINED_SCOPE_PREPARE_SMP16 \
	SCOPE_GET_INTERPOLATED_SMP16 \
	smpY1 = lineY - sample; \
	SCOPE_UPDATE_READPOS

#define LINED_SCOPE_PREPARE_SMP8_LOOP \
	SCOPE_GET_INTERPOLATED_SMP8_LOOP \
	smpY1 = lineY - sample; \
	SCOPE_UPDATE_READPOS

#define LINED_SCOPE_PREPARE_SMP16_LOOP \
	SCOPE_GET_INTERPOLATED_SMP16_LOOP \
	smpY1 = lineY - sample; \
	SCOPE_UPDATE_READPOS

#define LINED_SCOPE_PREPARE_SMP8_PINGPONG \
	SCOPE_GET_INTERPOLATED_SMP8_PINGPONG \
	smpY1 = lineY - sample; \
	SCOPE_UPDATE_READPOS

#define LINED_SCOPE_PREPARE_SMP16_PINGPONG \
	SCOPE_GET_INTERPOLATED_SMP16_PINGPONG \
	smpY1 = lineY - sample; \
	SCOPE_UPDATE_READPOS

#define LINED_SCOPE_DRAW_SMP \
	smpY2 = lineY - sample; \
	scopeLine(sx, smpY1, smpY2, color); \
	smpY1 = smpY2;

#define SCOPE_HANDLE_POS_NO_LOOP \
	if (position >= s->sampleEnd) \
		s->active = false;

#define SCOPE_HANDLE_POS_LOOP \
	if (position >= s->sampleEnd) \
	{ \
		if (s->loopLength >= 2) \
			position = s->loopStart + ((uint32_t)(position - s->sampleEnd) % (uint32_t)s->loopLength); \
		else \
			position = s->loopStart; \
		\
		s->hasLooped = true; \
	}

#define SCOPE_HANDLE_POS_PINGPONG \
	if (position >= s->sampleEnd) \
	{ \
		if (s->loopLength >= 2) \
		{ \
			const uint32_t overflow = position - s->sampleEnd; \
			const uint32_t cycles = overflow / (uint32_t)s->loopLength; \
			const uint32_t phase = overflow % (uint32_t)s->loopLength; \
			\
			position = s->loopStart + phase; \
			samplingBackwards ^= !(cycles & 1); \
		} \
		else \
		{ \
			position = s->loopStart; \
		} \
		\
		s->hasLooped = true; \
	}
