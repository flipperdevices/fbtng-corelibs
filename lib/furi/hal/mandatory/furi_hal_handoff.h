/**
 * @file furi_hal_handoff.h
 * 
 * Pseudo-non-volatile memory HAL API. This memory is not reset when the core is
 * reset, but it does not survive loss of power. It's used for passing small
 * amounts of data in between firmware reboots.
 * 
 * Furi Core depends on this abstraction layer. The target must define an
 * implementation in `targets/fXXX/furi_hal/furi_hal_handoff.c`
 * 
 * Additionally, the target must define `targets/fXXX/config/furi_hal_config.h`
 * with an enum named `FuriHalHandoffBootMode` listing all boot modes of the
 * target.
 */

#pragma once

#include <furi.h>

#include <furi_hal_config.h>

#ifdef __cplusplus
extern "C" {
#endif

static_assert(sizeof(FuriHalHandoffBootMode)); // must be defined in `furi_hal_config.h`

/**
 * @brief Initialize handoff storage
 */
void furi_hal_handoff_init(void);

/**
 * @brief Set the boot mode for the next firmware start.
 * 
 * @param[in] boot_mode Platform-defined boot mode
 */
void furi_hal_handoff_set_boot_mode(FuriHalHandoffBootMode boot_mode);

/**
 * @brief Get boot mode as set by previous firmware start.
 *
 * @return Platform-defined boot mode
 */
FuriHalHandoffBootMode furi_hal_handoff_get_boot_mode(void);

/**
 * @brief Store fault data for the next firmware start.
 *
 * @param[in] value Arbitrary value indicating fault data
 */
void furi_hal_handoff_set_fault_data(uint32_t value);

/**
 * @brief Get fault data as set by previous firmware start.
 *
 * @return Arbitrary value indicating fault data
 */
uint32_t furi_hal_handoff_get_fault_data(void);

#ifdef __cplusplus
}
#endif
