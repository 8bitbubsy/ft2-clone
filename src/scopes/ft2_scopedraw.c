#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include "../ft2_config.h"
#include "../ft2_video.h"
#include "../ft2_palette.h"
#include "ft2_scopes.h"
#include "ft2_scopedraw.h"
#include "ft2_scope_macros.h"

/* 4-point cubic B-spline interpolation LUT (no overshoot).
** Used on the scopes when using quadratic/cubic/sinc mixing interpolation.
**
** Phases: 64 (+1 for rounded-frac look-up guard)
** Summed tap scale: 32768
** LUT size: 520 bytes (fits nicely in L1 cache)
**
** Every phase sums exactly to 32768 for unity gain.
*/
static const int16_t scopeIntrpLUT[SCOPE_INTRP_WIDTH * (SCOPE_INTRP_PHASES+1)] =
{
	 5462, 21845,  5461,     0,  5209, 21838,  5721,     0,
	 4965, 21814,  5989,     0,  4729, 21775,  6264,     0,
	 4500, 21721,  6545,     2,  4279, 21653,  6833,     3,
	 4065, 21571,  7128,     4,  3858, 21475,  7428,     7,
	 3659, 21365,  7733,    11,  3466, 21243,  8044,    15,
	 3280, 21108,  8359,    21,  3102, 20960,  8678,    28,
	 2929, 20801,  9002,    36,  2763, 20631,  9328,    46,
	 2604, 20449,  9658,    57,  2451, 20256,  9991,    70,
	 2304, 20053, 10326,    85,  2163, 19841, 10662,   102,
	 2028, 19618, 11001,   121,  1898, 19386, 11341,   143,
	 1775, 19145, 11681,   167,  1656, 18896, 12023,   193,
	 1543, 18639, 12364,   222,  1436, 18374, 12705,   253,
	 1333, 18101, 13046,   288,  1236, 17822, 13385,   325,
	 1143, 17536, 13723,   366,  1055, 17244, 14059,   410,
	  972, 16945, 14394,   457,   893, 16642, 14725,   508,
	  819, 16333, 15054,   562,   749, 16019, 15379,   621,
	  683, 15701, 15701,   683,   621, 15379, 16019,   749,
	  562, 15054, 16333,   819,   508, 14725, 16642,   893,
	  457, 14394, 16945,   972,   410, 14059, 17244,  1055,
	  366, 13723, 17536,  1143,   325, 13385, 17822,  1236,
	  288, 13046, 18101,  1333,   253, 12705, 18374,  1436,
	  222, 12364, 18639,  1543,   193, 12023, 18896,  1656,
	  167, 11681, 19145,  1775,   143, 11341, 19386,  1898,
	  121, 11001, 19618,  2028,   102, 10662, 19841,  2163,
	   85, 10326, 20053,  2304,    70,  9991, 20256,  2451,
	   57,  9658, 20449,  2604,    46,  9328, 20631,  2763,
	   36,  9002, 20801,  2929,    28,  8678, 20960,  3102,
	   21,  8359, 21108,  3280,    15,  8044, 21243,  3466,
	   11,  7733, 21365,  3659,     7,  7428, 21475,  3858,
	    4,  7128, 21571,  4065,     3,  6833, 21653,  4279,
	    2,  6545, 21721,  4500,     0,  6264, 21775,  4729,
	    0,  5989, 21814,  4965,     0,  5721, 21838,  5209,
	    0,  5462, 21845,  5461 // one extra phase needed
};

static inline void scopeLine(int32_t x, int32_t y1, int32_t y2, const uint32_t color)
{
	uint32_t *dst32 = &video.frameBuffer[(y1 * SCREEN_W) + x];
	*dst32 = color; // first pixel

	int32_t dy = y2 - y1;
	if (dy == 0)
	{
		dst32[1] = color;
		return;
	}

	int32_t pitch = SCREEN_W;
	if (dy < 0)
	{
		dy = -dy;
		pitch = -SCREEN_W;
	}

	const int32_t half = dy >> 1;

	// left column
	for (int32_t i = half; i > 0; i--)
	{
		dst32 += pitch;
		*dst32 = color;
	}

	// next x position
	dst32 += pitch+1;
	*dst32 = color;

	// right column
	for (int32_t i = dy - half-1; i > 0; i--)
	{
		dst32 += pitch;
		*dst32 = color;
	}
}

/* ----------------------------------------------------------------------- */
/*                    NON-LINED SCOPE DRAWING ROUTINES                     */
/* ----------------------------------------------------------------------- */

static void scopeDrawNoLoop_8bit(scope_t *s, uint32_t sx, uint32_t lineY, uint32_t w)
{
	SCOPE_INIT

	for (; sx < width; sx++)
	{
		SCOPE_GET_SMP8
		SCOPE_DRAW_SMP
		SCOPE_UPDATE_READPOS
		SCOPE_HANDLE_POS_NO_LOOP
	}
}

static void scopeDrawLoop_8bit(scope_t *s, uint32_t sx, uint32_t lineY, uint32_t w)
{
	SCOPE_INIT

	for (; sx < width; sx++)
	{
		SCOPE_GET_SMP8
		SCOPE_DRAW_SMP
		SCOPE_UPDATE_READPOS
		SCOPE_HANDLE_POS_LOOP
	}
}

static void scopeDrawPingpongLoop_8bit(scope_t *s, uint32_t sx, uint32_t lineY, uint32_t w)
{
	SCOPE_INIT_PINGPONG

	for (; sx < width; sx++)
	{
		SCOPE_GET_SMP8_PINGPONG
		SCOPE_DRAW_SMP
		SCOPE_UPDATE_READPOS
		SCOPE_HANDLE_POS_PINGPONG
	}
}

static void scopeDrawNoLoop_16bit(scope_t *s, uint32_t sx, uint32_t lineY, uint32_t w)
{
	SCOPE_INIT

	for (; sx < width; sx++)
	{
		SCOPE_GET_SMP16
		SCOPE_DRAW_SMP
		SCOPE_UPDATE_READPOS
		SCOPE_HANDLE_POS_NO_LOOP
	}
}

static void scopeDrawLoop_16bit(scope_t *s, uint32_t sx, uint32_t lineY, uint32_t w)
{
	SCOPE_INIT

	for (; sx < width; sx++)
	{
		SCOPE_GET_SMP16
		SCOPE_DRAW_SMP
		SCOPE_UPDATE_READPOS
		SCOPE_HANDLE_POS_LOOP
	}
}

static void scopeDrawPingpongLoop_16bit(scope_t *s, uint32_t sx, uint32_t lineY, uint32_t w)
{
	SCOPE_INIT_PINGPONG

	for (; sx < width; sx++)
	{
		SCOPE_GET_SMP16_PINGPONG
		SCOPE_DRAW_SMP
		SCOPE_UPDATE_READPOS
		SCOPE_HANDLE_POS_PINGPONG
	}
}

/* ----------------------------------------------------------------------- */
/*                       LINED SCOPE DRAWING ROUTINES                      */
/* ----------------------------------------------------------------------- */

static void linedScopeDrawNoLoop_8bit(scope_t *s, uint32_t sx, uint32_t lineY, uint32_t w)
{
	LINED_SCOPE_INIT
	LINED_SCOPE_PREPARE_SMP8
	SCOPE_HANDLE_POS_NO_LOOP

	for (; sx < width; sx++)
	{
		SCOPE_GET_INTERPOLATED_SMP8
		LINED_SCOPE_DRAW_SMP
		SCOPE_UPDATE_READPOS
		SCOPE_HANDLE_POS_NO_LOOP
	}
}

static void linedScopeDrawLoop_8bit(scope_t *s, uint32_t sx, uint32_t lineY, uint32_t w)
{
	LINED_SCOPE_INIT
	LINED_SCOPE_PREPARE_SMP8_LOOP
	SCOPE_HANDLE_POS_LOOP

	for (; sx < width; sx++)
	{
		SCOPE_GET_INTERPOLATED_SMP8_LOOP
		LINED_SCOPE_DRAW_SMP
		SCOPE_UPDATE_READPOS
		SCOPE_HANDLE_POS_LOOP
	}
}

static void linedScopeDrawPingpongLoop_8bit(scope_t *s, uint32_t sx, uint32_t lineY, uint32_t w)
{
	LINED_SCOPE_INIT_PINGPONG
	LINED_SCOPE_PREPARE_SMP8_PINGPONG
	SCOPE_HANDLE_POS_PINGPONG

	for (; sx < width; sx++)
	{
		SCOPE_GET_INTERPOLATED_SMP8_PINGPONG
		LINED_SCOPE_DRAW_SMP
		SCOPE_UPDATE_READPOS
		SCOPE_HANDLE_POS_PINGPONG
	}
}

static void linedScopeDrawNoLoop_16bit(scope_t *s, uint32_t sx, uint32_t lineY, uint32_t w)
{
	LINED_SCOPE_INIT
	LINED_SCOPE_PREPARE_SMP16
	SCOPE_HANDLE_POS_NO_LOOP

	for (; sx < width; sx++)
	{
		SCOPE_GET_INTERPOLATED_SMP16
		LINED_SCOPE_DRAW_SMP
		SCOPE_UPDATE_READPOS
		SCOPE_HANDLE_POS_NO_LOOP
	}
}

static void linedScopeDrawLoop_16bit(scope_t *s, uint32_t sx, uint32_t lineY, uint32_t w)
{
	LINED_SCOPE_INIT
	LINED_SCOPE_PREPARE_SMP16_LOOP
	SCOPE_HANDLE_POS_LOOP

	for (; sx < width; sx++)
	{
		SCOPE_GET_INTERPOLATED_SMP16_LOOP
		LINED_SCOPE_DRAW_SMP
		SCOPE_UPDATE_READPOS
		SCOPE_HANDLE_POS_LOOP
	}
}

static void linedScopeDrawPingpongLoop_16bit(scope_t *s, uint32_t sx, uint32_t lineY, uint32_t w)
{
	LINED_SCOPE_INIT_PINGPONG
	LINED_SCOPE_PREPARE_SMP16_PINGPONG
	SCOPE_HANDLE_POS_PINGPONG

	for (; sx < width; sx++)
	{
		SCOPE_GET_INTERPOLATED_SMP16_PINGPONG
		LINED_SCOPE_DRAW_SMP
		SCOPE_UPDATE_READPOS
		SCOPE_HANDLE_POS_PINGPONG
	}
}

// -----------------------------------------------------------------------

const scopeDrawRoutine scopeDrawRoutineTable[12] =
{
	(scopeDrawRoutine)scopeDrawNoLoop_8bit,
	(scopeDrawRoutine)scopeDrawLoop_8bit,
	(scopeDrawRoutine)scopeDrawPingpongLoop_8bit,
	(scopeDrawRoutine)scopeDrawNoLoop_16bit,
	(scopeDrawRoutine)scopeDrawLoop_16bit,
	(scopeDrawRoutine)scopeDrawPingpongLoop_16bit,
	(scopeDrawRoutine)linedScopeDrawNoLoop_8bit,
	(scopeDrawRoutine)linedScopeDrawLoop_8bit,
	(scopeDrawRoutine)linedScopeDrawPingpongLoop_8bit,
	(scopeDrawRoutine)linedScopeDrawNoLoop_16bit,
	(scopeDrawRoutine)linedScopeDrawLoop_16bit,
	(scopeDrawRoutine)linedScopeDrawPingpongLoop_16bit
};
