/**
 * @file furi_hal_debug.h
 * Debug HAL API.
 * Furi Core depends on this abstraction layer. The target must define an
 * implementation in `targets/fXXX/furi_hal/furi_hal_debug.c`
 */

#pragma once

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/** Enable MCU debug */
void furi_hal_debug_enable(void);

/** Disable MCU debug */
void furi_hal_debug_disable(void);

/** Check if GDB debug session is active */
bool furi_hal_debug_is_gdb_session_active(void);

#ifdef __cplusplus
}
#endif
