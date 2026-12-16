/**
 * @file furi_hal_serial_types.h
 *
 * Part of serial HAL API
 * 
 * Furi Core does NOT depend on this abstraction layer. See `furi_hal_serial.h`
 * for more information.
 */
#pragma once

#include <furi_hal_config.h>

#ifdef FURI_HAL_SERIAL_AVAILABLE

typedef enum {
    FuriHalSerialPinTx,
    FuriHalSerialPinRx,
    FuriHalSerialPinRts,
    FuriHalSerialPinCts,

    FuriHalSerialPinMax,
} FuriHalSerialPin;

typedef enum {
    FuriHalSerialConfigDataBits5,
    FuriHalSerialConfigDataBits6,
    FuriHalSerialConfigDataBits7,
    FuriHalSerialConfigDataBits8,
} FuriHalSerialConfigDataBits;

typedef enum {
    FuriHalSerialConfigParityNone,
    FuriHalSerialConfigParityEven,
    FuriHalSerialConfigParityOdd,
} FuriHalSerialConfigParity;

typedef enum {
    FuriHalSerialConfigStopBits_1,
    FuriHalSerialConfigStopBits_2,
} FuriHalSerialConfigStopBits;

typedef struct FuriHalSerialHandle FuriHalSerialHandle;

#else
#error "This target does not support UART, but someone included this header"
#endif // FURI_HAL_SERIAL_AVAILABLE
