// [AI-GENERATED: Claude Code]
/* STAND-IN (harness proof only, from MPU_spec.md section 2; the real file is firmware/src/board_axes.h). */
#ifndef BOARD_AXES_H
#define BOARD_AXES_H
#include <stdint.h>

typedef struct { uint8_t src[3]; int8_t sign[3]; } board_axes_t;
#define BOARD_AXES { {0u, 1u, 2u}, {1, 1, 1} }

#endif
// [END AI-GENERATED]
