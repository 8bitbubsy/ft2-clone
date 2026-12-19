/* Polyphase windowed-sinc LUT generator.
**
** The kernels should be used with linear interpolation between the
** phases when in use, to achieve excellent phase precision at only
** 256 pre-computed phases (low on memory/cache use).
*/
#include <stdint.h>
#include <stdbool.h>
#include <stdlib.h>
#include <math.h>
#include "../ft2_header.h" // MY_PI
#include "../ft2_audio.h" // voice_t
#include "../ft2_config.h" // config.interpolation
#include "../ft2_video.h" // showErrorMsgBox()
#include "ft2_windowed_sinc.h"

typedef struct
{
	double kaiserBeta, sincCutoff;
} sincKernel_t;

/* Designing a low-tap sinc resampling filter with a fixed tap number is never
** going to have a good outcome for high resampling ratios (like seen in a tracker).
** There just aren't any perfect values to use here. It's all just personal tweaking,
** as the low number of taps makes the filter poor for downsampling (pitches above
** audio output rate) anyway.
*/

#define SINC_KERNELS 4

// what sinc kernel to use based on resampling ratio
#define KERNEL1_RATIO_LIMIT 1.1875 /*      if ratio <= x, kernel[0] */
#define KERNEL2_RATIO_LIMIT 1.5000 /* else if ratio <= x, kernel[1] */
#define KERNEL3_RATIO_LIMIT 2.0000 /* else if ratio <= x, kernel[2], else kernel[3] */

static sincKernel_t sincKernelConfig[SINC_KERNELS] =
{
	// kaiser-beta   cutoff
	{    9.6377,     1.0000  }, // kernel #1
	{    8.3378,     0.7639  }, // kernel #2
	{    7.1979,     0.5212  }, // kernel #3
	{    7.0000,     0.3333  }  // kernel #4
};

static float *fSinc8[SINC_KERNELS], *fSinc16[SINC_KERNELS];

// zeroth-order modified Bessel function of the first kind (series approximation)
static inline double besselI0(double z)
{
	double s = 1.0, ds = 1.0, d = 2.0;
	const double zz = z * z;

	do
	{
		ds *= zz / (d * d);
		s += ds;
		d += 2.0;
	}
	while (ds > s*(1E-11));

	return s;
}

static inline double sinc(double x, double cutoff)
{
	if (x == 0.0)
	{
		return cutoff;
	}
	else
	{
		x *= MY_PI;
		return sin(cutoff * x) / x;
	}
}

/* Notes:
** - 'numTaps' must be an even number that is 4 or higher
** - 'sincCutoff' ranges from 0.0 to 1.0 (1.0 = no cutoff)
*/
static bool calcPolyphaseSincLUT(float *fOut, int32_t numTaps, int32_t numPhases, double kaiserBeta, double sincCutoff)
{
	if (numTaps < 4 || (numTaps & 1) || numPhases < 0) // sanity check
		return false;

	if (kaiserBeta < 0.0)
		kaiserBeta = 0.0;

	sincCutoff = CLAMP(sincCutoff, 0.0, 1.0);

	double *tapBuffer = (double *)malloc(numTaps * sizeof (double));
	if (tapBuffer == NULL)
		return false;

	const int32_t centerPoint = (numTaps / 2) - 1;
	const double besselI0BetaMul = 1.0 / besselI0(kaiserBeta);
	const double phaseMul = 1.0 / numPhases;
	const double kaiserXMul = 1.0 / (numTaps / 2);

	float *fOutPtr = fOut;
	for (int32_t i = 0; i < numPhases; i++)
	{
		const double phase = i * phaseMul;

		double tapSum = 0.0;
		for (int32_t j = 0; j < numTaps; j++)
		{
			const double x = (j - centerPoint) - phase;

			// Kaiser-Bessel window
			const double n = x * kaiserXMul;
			const double window = besselI0(kaiserBeta * sqrt(fmax(0.0, 1.0 - n * n))) * besselI0BetaMul;

			const double wsinc = sinc(x, sincCutoff) * window;
			tapBuffer[j] = wsinc;
			tapSum += wsinc;
		}

		// normalize for unity gain before storing taps
		const double tapMul = 1.0 / tapSum;
		for (int32_t j = 0; j < numTaps; j++)
			*fOutPtr++ = (float)(tapBuffer[j] * tapMul);
	}

	free(tapBuffer);

	return true;
}

bool setupWindowedSincTables(void)
{
	sincKernel_t *k = sincKernelConfig;
	for (int32_t i = 0; i < SINC_KERNELS; i++, k++)
	{
		// (+1 comes from the need for an additional phase for interpolation)
		 fSinc8[i] = (float *)malloc((SINC_OVERSAMPLING+1) *  SINC8_TAPS * sizeof (float));
		fSinc16[i] = (float *)malloc((SINC_OVERSAMPLING+1) * SINC16_TAPS * sizeof (float));

		if (fSinc8[i] == NULL || fSinc16[i] == NULL)
			goto outOfMemory;

		if (!calcPolyphaseSincLUT(fSinc8[i], SINC8_TAPS, SINC_OVERSAMPLING, k->kaiserBeta, k->sincCutoff))
			goto outOfMemory;

		if (!calcPolyphaseSincLUT(fSinc16[i], SINC16_TAPS, SINC_OVERSAMPLING, k->kaiserBeta, k->sincCutoff))
			goto outOfMemory;
		
		// store inverted copy of first phase after calculated data (for interpolation wrap-around)

		for (int32_t j = 0; j < SINC8_TAPS; j++)
			fSinc8[i][(SINC_OVERSAMPLING*SINC8_TAPS)+j] = fSinc8[i][(SINC8_TAPS-1)-j];

		for (int32_t j = 0; j < SINC16_TAPS; j++)
			fSinc16[i][(SINC_OVERSAMPLING*SINC16_TAPS)+j] = fSinc16[i][(SINC16_TAPS-1)-j];
	}

	return true;

outOfMemory:
	showErrorMsgBox("Not enough memory!");
	return false; // potentially allocated memory is free'd up later
}

void freeWindowedSincTables(void)
{
	for (int32_t i = 0; i < SINC_KERNELS; i++)
	{
		if (fSinc8[i] != NULL)
		{
			free(fSinc8[i]);
			fSinc8[i] = NULL;
		}

		if (fSinc16[i] != NULL)
		{
			free(fSinc16[i]);
			fSinc16[i] = NULL;
		}
	}
}

void setWindowedSincIntrpTable(voice_t *v)
{
	float **fSincLUT = (config.interpolation == INTERPOLATION_SINC16) ? fSinc16 : fSinc8;

	if (v->delta <= (uint64_t)(KERNEL1_RATIO_LIMIT * MIXER_FRAC_SCALE))
		v->fSincLUT = fSincLUT[0];
	else if (v->delta <= (uint64_t)(KERNEL2_RATIO_LIMIT * MIXER_FRAC_SCALE))
		v->fSincLUT = fSincLUT[1];
	else if (v->delta <= (uint64_t)(KERNEL3_RATIO_LIMIT * MIXER_FRAC_SCALE))
		v->fSincLUT = fSincLUT[2];
	else
		v->fSincLUT = fSincLUT[3];
}
