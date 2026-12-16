#pragma once

#include <furi.h>
#include <furi_hal_serial.h>

#ifdef __cplusplus
extern "C" {
#endif

#define RECORD_CLI_UART "cli_uart"

typedef struct CliUart CliUart;

/**
 * @brief Runs the CLI UART adapter
 * 
 * Creates the `RECORD_CLI_UART` record and runs the service loop forever.
 * 
 * @param[in] serial ID of the UART interface to use
 * @param[in] baud_rate Baud rate to use
 */
void FURI_NORETURN cli_uart_run(FuriHalSerialId serial, uint32_t baud_rate);

/**
 * @brief Enables the CLI UART adapter
 * 
 * @param[in] cli_uart Instance obtained from the record
 */
void cli_uart_enable(CliUart* cli_uart);

/**
 * @brief Disables the CLI UART adapter
 * 
 * @param[in] cli_uart Instance obtained from the record
 */
void cli_uart_disable(CliUart* cli_uart);

#ifdef __cplusplus
}
#endif
