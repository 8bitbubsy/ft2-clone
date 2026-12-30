#pragma once

#include <stdint.h>
#include "ft2_scopes.h"

#define SCOPE_INTRP_SCALE_BITS 15
#define SCOPE_INTRP_WIDTH 4
#define SCOPE_INTRP_WIDTH_BITS 2 /* log2(SCOPE_INTRP_WIDTH) */
#define SCOPE_INTRP_PHASES 64
#define SCOPE_INTRP_PHASES_BITS 6 /* log2(SCOPE_INTRP_PHASES) */

typedef void (*scopeDrawRoutine)(const scope_t *, uint32_t, uint32_t, uint32_t);

extern const scopeDrawRoutine scopeDrawRoutineTable[12]; // ft2_scopedraw.c
