#pragma once

#include <stdint.h>
#include <stdbool.h>
#include "../ft2_audio.h" // voice_t

#define SINC_OVERSAMPLING 256
#define SINC_OVERSAMPLING_BITS 8 /* log2(SINC_OVERSAMPLING) */
#define SINC8_TAPS 8
#define SINC8_TAPS_BITS 3 /* log2(SINC8_TAPS) */
#define SINC16_TAPS 16
#define SINC16_TAPS_BITS 4 /* log2(SINC16_TAPS) */

bool setupWindowedSincTables(void);
void freeWindowedSincTables(void);
void setWindowedSincIntrpTable(voice_t *v);
