#pragma once

#include <furi.h>

#ifdef __cplusplus
extern "C" {
#endif

#define RECORD_CLI_VCP "cli_vcp"

typedef struct CliVcp CliVcp;

/**
 * @brief Runs the CLI VCP adapter
 * 
 * Creates the `RECORD_CLI_VCP` record and runs the service loop forever.
 * 
 * @param[in] interface Number of the USB interface to use
 */
void FURI_NORETURN cli_vcp_run(uint8_t interface);

/**
 * @brief Enables the CLI VCP adapter
 * 
 * @param[in] cli_uart Instance obtained from the record
 */
void cli_vcp_enable(CliVcp* cli_vcp);

/**
 * @brief Disables the CLI VCP adapter
 * 
 * @param[in] cli_uart Instance obtained from the record
 */
void cli_vcp_disable(CliVcp* cli_vcp);

#ifdef __cplusplus
}
#endif
