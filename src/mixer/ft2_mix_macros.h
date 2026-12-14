#pragma once

#include "../ft2_audio.h"
#include "ft2_windowed_sinc.h"

/* ----------------------------------------------------------------------- */
/*                          GENERAL MIXER MACROS                           */
/* ----------------------------------------------------------------------- */

#define GET_VOL \
	const float fVolumeL = v->fCurrVolumeL; \
	const float fVolumeR = v->fCurrVolumeR;

#define GET_VOL_RAMP \
	fVolumeL = v->fCurrVolumeL; \
	fVolumeR = v->fCurrVolumeR;

#define SET_VOL_BACK \
	v->fCurrVolumeL = fVolumeL; \
	v->fCurrVolumeR = fVolumeR;

#define GET_MIXER_VARS \
	const uint64_t delta = v->delta; \
	fMixBufferL = audio.fMixBufferL + bufferPos; \
	fMixBufferR = audio.fMixBufferR + bufferPos; \
	position = v->position; \
	positionFrac = v->positionFrac;

#define GET_MIXER_VARS_RAMP \
	const uint64_t delta = v->delta; \
	fMixBufferL = audio.fMixBufferL + bufferPos; \
	fMixBufferR = audio.fMixBufferR + bufferPos; \
	fVolumeLDelta = v->fVolumeLDelta; \
	fVolumeRDelta = v->fVolumeRDelta; \
	position = v->position; \
	positionFrac = v->positionFrac;

#define PREPARE_TAP_FIX8 \
	const int8_t *loopStartPtr = &v->base8[v->loopStart]; \
	const int8_t *leftEdgePtr = loopStartPtr+MAX_LEFT_TAPS;

#define PREPARE_TAP_FIX16 \
	const int16_t *loopStartPtr = &v->base16[v->loopStart]; \
	const int16_t *leftEdgePtr = loopStartPtr+MAX_LEFT_TAPS;

#define SET_BASE8 \
	base = v->base8; \
	smpPtr = base + position;

#define SET_BASE16 \
	base = v->base16; \
	smpPtr = base + position;

#define SET_BASE8_PINGPONG \
	base = v->base8; \
	revBase = v->revBase8;

#define SET_BASE16_PINGPONG \
	base = v->base16; \
	revBase = v->revBase16;

#define INC_POS \
	positionFrac += delta; \
	smpPtr += positionFrac >> MIXER_FRAC_BITS; \
	positionFrac &= MIXER_FRAC_MASK;

#define INC_POS_PINGPONG \
	positionFrac += deltaLo; \
	smpPtr += positionFrac >> MIXER_FRAC_BITS; \
	smpPtr += deltaHi; \
	positionFrac &= MIXER_FRAC_MASK;

#define SET_BACK_MIXER_POS \
	v->positionFrac = positionFrac; \
	v->position = position;

#define VOLUME_RAMPING \
	fVolumeL += fVolumeLDelta; \
	fVolumeR += fVolumeRDelta;

#define MIX_SAMPLE \
	*fMixBufferL++ += fSample * fVolumeL; \
	*fMixBufferR++ += fSample * fVolumeR;


/* ----------------------------------------------------------------------- */
/*                       SAMPLE INTERPOLATION MACROS                       */
/* ----------------------------------------------------------------------- */
/* Notes:
**  It may look like we are potentially going out of bounds while looking
**  up the sample points and interpolation LUT data, but we have the
**  correct data stored at the correct places for this.
**
**  The _TAP_FIX macros are for special left-edge cases to get proper tap
**  data after one loop cycle. These are only used on looped samples.
*/


/* ----------------------------------------------------------------------- */
/*                            NO INTERPOLATION                             */
/* ----------------------------------------------------------------------- */

#define RENDER_8BIT_SMP \
	fSample = (*smpPtr) * (float)(1.0 / 128.0); \
	MIX_SAMPLE

#define RENDER_16BIT_SMP \
	fSample = (*smpPtr) * (float)(1.0 / 32768.0); \
	MIX_SAMPLE


/* ----------------------------------------------------------------------- */
/*                      2-POINT LINEAR INTERPOLATION                       */
/* ----------------------------------------------------------------------- */

#define LINEAR_INTERPOLATION(s, f, smpBits) \
{ \
	const int32_t frac31 = (uint32_t)f >> (MIXER_FRAC_BITS-31); \
	const float x = (float)frac31 * (float)(1.0 / (1UL << 31)); \
	const float p1 = s[0], p2 = s[1]; \
	\
	fSample = (p1 + ((p2 - p1) * x)) * (float)(1.0 / (1 << (smpBits-1))); \
}

#define RENDER_8BIT_SMP_LINTRP \
	LINEAR_INTERPOLATION(smpPtr, positionFrac, 8) \
	MIX_SAMPLE

#define RENDER_16BIT_SMP_LINTRP \
	LINEAR_INTERPOLATION(smpPtr, positionFrac, 16) \
	MIX_SAMPLE


/* ----------------------------------------------------------------------- */
/*                 3-POINT QUADRATIC SPLINE INTERPOLATION                  */
/* ----------------------------------------------------------------------- */

#define QUADRATIC_SPLINE_INTERPOLATION(s, f, smpBits) \
{ \
	const int32_t frac31 = (uint32_t)f >> (MIXER_FRAC_BITS-31); \
	const float x = (float)frac31 * (float)(1.0 / (1UL << 31)); \
	const float p1 = s[-1], p2 = s[0], p3 = s[1]; \
	\
	const float a = ((p1 + p3) * 0.5f) - p2; \
	const float b = (p3 - p1) * 0.5f; \
	const float c = p2; \
	\
	fSample = ((a * x + b) * x + c) * (float)(1.0 / (1 << (smpBits-1))); \
}

#define RENDER_8BIT_SMP_QINTRP \
	QUADRATIC_SPLINE_INTERPOLATION(smpPtr, positionFrac, 8) \
	MIX_SAMPLE

#define RENDER_16BIT_SMP_QINTRP \
	QUADRATIC_SPLINE_INTERPOLATION(smpPtr, positionFrac, 16) \
	MIX_SAMPLE

#define RENDER_8BIT_SMP_QINTRP_TAP_FIX \
	smpTapPtr = (smpPtr <= leftEdgePtr) ? (int8_t *)&v->leftEdgeTaps8[(int32_t)(smpPtr-loopStartPtr)] : (int8_t *)smpPtr; \
	QUADRATIC_SPLINE_INTERPOLATION(smpTapPtr, positionFrac, 8) \
	MIX_SAMPLE

#define RENDER_16BIT_SMP_QINTRP_TAP_FIX \
	smpTapPtr = (smpPtr <= leftEdgePtr) ? (int16_t *)&v->leftEdgeTaps16[(int32_t)(smpPtr-loopStartPtr)] : (int16_t *)smpPtr; \
	QUADRATIC_SPLINE_INTERPOLATION(smpTapPtr, positionFrac, 16) \
	MIX_SAMPLE


/* ----------------------------------------------------------------------- */
/*            4-POINT CUBIC SPLINE ("Catmull-Rom") INTERPOLATION           */
/* ----------------------------------------------------------------------- */

#define CUBIC_SPLINE_INTERPOLATION(s, f, smpBits) \
{ \
	const int32_t frac31 = (uint32_t)f >> (MIXER_FRAC_BITS-31); \
	const float x = (float)frac31 * (float)(1.0 / (1UL << 31)); \
	const float p1 = s[-1], p2 = s[0], p3 = s[1], p4 = s[2]; \
	\
	const float a = ((p4 - p1) * 0.5f) + ((p2 - p3) * 1.5f); \
	const float b = ((p1 - (p2 * 2.5f)) + (p3 * 2.0f)) - (p4 * 0.5f); \
	const float c = (p3 - p1) * 0.5f; \
	const float d = p2; \
	\
	fSample = (((a * x + b) * x + c) * x + d) * (float)(1.0 / (1 << (smpBits-1))); \
}

#define RENDER_8BIT_SMP_CINTRP \
	CUBIC_SPLINE_INTERPOLATION(smpPtr, positionFrac, 8) \
	MIX_SAMPLE

#define RENDER_16BIT_SMP_CINTRP \
	CUBIC_SPLINE_INTERPOLATION(smpPtr, positionFrac, 16) \
	MIX_SAMPLE

#define RENDER_8BIT_SMP_CINTRP_TAP_FIX \
	smpTapPtr = (smpPtr <= leftEdgePtr) ? (int8_t *)&v->leftEdgeTaps8[(int32_t)(smpPtr-loopStartPtr)] : (int8_t *)smpPtr; \
	CUBIC_SPLINE_INTERPOLATION(smpTapPtr, positionFrac, 8) \
	MIX_SAMPLE

#define RENDER_16BIT_SMP_CINTRP_TAP_FIX \
	smpTapPtr = (smpPtr <= leftEdgePtr) ? (int16_t *)&v->leftEdgeTaps16[(int32_t)(smpPtr-loopStartPtr)] : (int16_t *)smpPtr; \
	CUBIC_SPLINE_INTERPOLATION(smpTapPtr, positionFrac, 16) \
	MIX_SAMPLE


/* ----------------------------------------------------------------------- */
/*                       WINDOWED-SINC INTERPOLATION                       */
/* ----------------------------------------------------------------------- */
/* Note:
**  Uses linear interpolation between the phases in the kernels to achieve
**  very good precision at a low pre-computed phase count (256).
*/

#define SINC_PHASE_SHIFT (MIXER_FRAC_BITS-SINC_OVERSAMPLING_BITS)
#define SINC_PHASE_SCALE (1L << SINC_PHASE_SHIFT)
#define SINC_PHASE_MASK (SINC_PHASE_SCALE-1)

#define WSINC_INTRP(NUM_TAPS, NUM_TAPS_BITS, s, f, smpBits) \
{ \
	const uint32_t frac32 = (uint32_t)f; \
	const uint32_t phaseInt = frac32 >> SINC_PHASE_SHIFT; \
	const float fPhaseFrac = (float)(int32_t)(frac32 & SINC_PHASE_MASK) * (float)(1.0 / SINC_PHASE_SCALE); \
	\
	const float *fSinc = v->fSincLUT + (phaseInt << NUM_TAPS_BITS); \
	\
	float fSum = 0.0f; \
	for (int32_t tap = 0; tap < NUM_TAPS; tap++) \
	{ \
		const float fY1 = fSinc[tap]; \
		const float fY2 = fSinc[NUM_TAPS+tap]; /* next phase */ \
		\
		/* do linear interpolation between phases */ \
		fSum += s[tap-((NUM_TAPS/2)-1)] * (fY1 + ((fY2 - fY1) * fPhaseFrac)); \
	} \
	\
	fSample = fSum * (float)(1.0 / (1 << (smpBits-1))); \
}

#define WSINC8_INTERPOLATION(s, f, smpBits) WSINC_INTRP(SINC8_TAPS, SINC8_TAPS_BITS, s, f, smpBits)
#define WSINC16_INTERPOLATION(s, f, smpBits) WSINC_INTRP(SINC16_TAPS, SINC16_TAPS_BITS, s, f, smpBits)

#define RENDER_8BIT_SMP_S8INTRP \
	WSINC8_INTERPOLATION(smpPtr, positionFrac, 8) \
	MIX_SAMPLE

#define RENDER_16BIT_SMP_S8INTRP \
	WSINC8_INTERPOLATION(smpPtr, positionFrac, 16) \
	MIX_SAMPLE

#define RENDER_8BIT_SMP_S8INTRP_TAP_FIX \
	smpTapPtr = (smpPtr <= leftEdgePtr) ? (int8_t *)&v->leftEdgeTaps8[(int32_t)(smpPtr-loopStartPtr)] : (int8_t *)smpPtr; \
	WSINC8_INTERPOLATION(smpTapPtr, positionFrac, 8) \
	MIX_SAMPLE

#define RENDER_16BIT_SMP_S8INTRP_TAP_FIX \
	smpTapPtr = (smpPtr <= leftEdgePtr) ? (int16_t *)&v->leftEdgeTaps16[(int32_t)(smpPtr-loopStartPtr)] : (int16_t *)smpPtr; \
	WSINC8_INTERPOLATION(smpTapPtr, positionFrac, 16) \
	MIX_SAMPLE

#define RENDER_8BIT_SMP_S16INTRP \
	WSINC16_INTERPOLATION(smpPtr, positionFrac, 8) \
	MIX_SAMPLE

#define RENDER_16BIT_SMP_S16INTRP \
	WSINC16_INTERPOLATION(smpPtr, positionFrac, 16) \
	MIX_SAMPLE

#define RENDER_8BIT_SMP_S16INTRP_TAP_FIX \
	smpTapPtr = (smpPtr <= leftEdgePtr) ? (int8_t *)&v->leftEdgeTaps8[(int32_t)(smpPtr-loopStartPtr)] : (int8_t *)smpPtr; \
	WSINC16_INTERPOLATION(smpTapPtr, positionFrac, 8) \
	MIX_SAMPLE

#define RENDER_16BIT_SMP_S16INTRP_TAP_FIX \
	smpTapPtr = (smpPtr <= leftEdgePtr) ? (int16_t *)&v->leftEdgeTaps16[(int32_t)(smpPtr-loopStartPtr)] : (int16_t *)smpPtr; \
	WSINC16_INTERPOLATION(smpTapPtr, positionFrac, 16) \
	MIX_SAMPLE


/* ----------------------------------------------------------------------- */
/*                      SAMPLES-TO-MIX LIMITING MACROS                     */
/* ----------------------------------------------------------------------- */

#define LIMIT_MIX_NUM \
	samplesToMix = INT32_MAX; \
	if (v->delta != 0) \
	{ \
		i = (v->sampleEnd - 1) - position; \
		const uint64_t dividend = ((uint64_t)i << MIXER_FRAC_BITS) | ((uint32_t)positionFrac ^ MIXER_FRAC_MASK); \
		samplesToMix = (uint32_t)(dividend / (uint64_t)v->delta) + 1; \
	} \
	\
	if (samplesToMix > samplesLeft) \
		samplesToMix = samplesLeft;

#define START_PINGPONG \
	if (v->samplingBackwards) \
	{ \
		tmpDelta = 0 - delta; \
		position = ~position; \
		smpPtr = revBase + position; \
		positionFrac ^= MIXER_FRAC_MASK; \
	} \
	else \
	{ \
		tmpDelta = delta; \
		smpPtr = base + position; \
	} \
	\
	const int32_t deltaHi = (int64_t)tmpDelta >> MIXER_FRAC_BITS; \
	const uint32_t deltaLo = tmpDelta & MIXER_FRAC_MASK;

#define LIMIT_MIX_NUM_RAMP \
	if (v->volumeRampLength == 0) \
	{ \
		fVolumeLDelta = fVolumeRDelta = 0.0f; \
		if (v->isFadeOutVoice) \
		{ \
			v->active = false; /* fade out done, cut voice */ \
			return; \
		} \
	} \
	else \
	{ \
		if (samplesToMix > v->volumeRampLength) \
			samplesToMix = v->volumeRampLength; \
		\
		v->volumeRampLength -= samplesToMix; \
	}

#define HANDLE_SAMPLE_END \
	position = (int32_t)(smpPtr - base); \
	if (position >= v->sampleEnd) \
	{ \
		v->active = false; \
		return; \
	}

#define WRAP_LOOP \
	position = (int32_t)(smpPtr - base); \
	if (position >= v->sampleEnd) \
	{ \
		do \
		{ \
			position -= v->loopLength; \
		} \
		while (position >= v->sampleEnd); \
		\
		smpPtr = base + position; \
		\
		v->hasLooped = true; \
	}

#define WRAP_PINGPONG_LOOP \
	if (position >= v->sampleEnd) \
	{ \
		do \
		{ \
			position -= v->loopLength; \
			v->samplingBackwards ^= 1; \
		} \
		while (position >= v->sampleEnd); \
		v->hasLooped = true; \
	}

#define END_PINGPONG \
	if (v->samplingBackwards) \
	{ \
		positionFrac ^= MIXER_FRAC_MASK; \
		position = ~(int32_t)(smpPtr - revBase); \
	} \
	else \
	{ \
		position = (int32_t)(smpPtr - base); \
	}
