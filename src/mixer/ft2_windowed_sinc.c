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
	{   10.4000,     0.9700  }, // kernel #1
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
	while (ds > s*(1E-15));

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
** - 'kaiserBeta' ranges from 0.0 (rectangular) to 20.0
** - 'sincCutoff' ranges from >0.0 to 1.0 (1.0 = Nyquist)
*/
static float *generatePolyphaseSincLUT(int32_t numTaps, int32_t numPhases, double kaiserBeta, double sincCutoff)
{
	if (numTaps < 4 || (numTaps & 1) || numPhases <= 0 || sincCutoff <= 0.0) // sanity check
		return NULL;

	kaiserBeta = CLAMP(kaiserBeta, 0.0, 20.0);

	if (sincCutoff > 1.0)
		sincCutoff = 1.0;

	double *tapBuffer = (double *)malloc(numTaps * sizeof (double));
	if (tapBuffer == NULL)
		return NULL;

	float *fOut = (float *)malloc((numPhases+1) * numTaps * sizeof (float));
	if (fOut == NULL)
	{
		free(tapBuffer);
		return NULL;
	}

	const int32_t centerPoint = (numTaps / 2) - 1;
	const double besselI0Beta = besselI0(kaiserBeta);

	float *fOutPtr = fOut;
	for (int32_t i = 0; i <= numPhases; i++) // <= for extra phase (interpolation look-up guard)
	{
		const double phase = i / (double)numPhases;

		double tapSum = 0.0;
		for (int32_t j = 0; j < numTaps; j++)
		{
			const double x = (j - centerPoint) - phase;

			// Kaiser-Bessel window
			const double n = (2.0 * x) / numTaps;
			const double window = (fabs(n) < 1.0) ? (besselI0(kaiserBeta * sqrt(1.0 - n * n)) / besselI0Beta) : 0.0;

			const double wsinc = sinc(x, sincCutoff) * window;
			tapBuffer[j] = wsinc;
			tapSum += wsinc;
		}

		// normalize for unity gain before storing taps
		for (int32_t j = 0; j < numTaps; j++)
			*fOutPtr++ = (float)(tapBuffer[j] / tapSum);
	}

	free(tapBuffer);
	return fOut;
}

bool setupWindowedSincTables(void)
{
	sincKernel_t *k = sincKernelConfig;
	for (int32_t i = 0; i < SINC_KERNELS; i++, k++)
	{
		fSinc8[i]  = generatePolyphaseSincLUT(SINC8_TAPS,  SINC_OVERSAMPLING, k->kaiserBeta, k->sincCutoff);
		fSinc16[i] = generatePolyphaseSincLUT(SINC16_TAPS, SINC_OVERSAMPLING, k->kaiserBeta, k->sincCutoff);

		if (fSinc8[i] == NULL || fSinc16[i] == NULL)
		{
			showErrorMsgBox("Not enough memory!");
			return false; // potentially allocated memory is free'd up later
		}
	}

	return true;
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
